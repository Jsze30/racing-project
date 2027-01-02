#include "Host/NSUpload.h"
#include "Host/NSBackdrop.h"
#include "Drive/NSBayCourse.h"
#include "Async/Async.h"
#include "Async/ParallelFor.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SceneCaptureComponentCube.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/Actor.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/QueuedThreadPool.h"
#include "ProceduralMeshComponent.h"
#include "TextureResource.h"
#include <map>
#include <optional>
#include <tuple>

namespace night::host {
namespace {

constexpr std::size_t MiB = 1024 * 1024;
constexpr int Distant = 2;

// Collisions copy the exact footprint from the immutable city. Motion, age
// and time out of view do not affect the static tile.
auto fixtureKey(const Footprint& f) {
    return std::tuple{f.fixture,f.base.x,f.base.y,f.base.z};
}

float distanceToCell(V2 offset) {
    return len(V2{std::max(0.f, std::abs(offset.x) - CellSize * .5f),
                  std::max(0.f, std::abs(offset.y) - CellSize * .5f)});
}

// How far the lens is from a body of the given length, width and height.
float apart(const Frame& body, V3 size, V3 lens) {
    const V3 gap = lens - body.origin;
    const float up = dot(gap,body.z);
    return len(V3{std::max(0.f, std::abs(dot(gap,body.x)) - size.x * .5f),
                  std::max(0.f, std::abs(dot(gap,body.y)) - size.y * .5f),
                  std::max({0.f, -up, up - size.z})});
}

struct SceneCell;

// Batch distant scenery into 512 m blocks, or 256 m in dense areas.
struct Backdrop {
    std::vector<SceneCell*> members; // Each is a part of the mesh, hidden while its cell is shown closer up.
    UNightspanBackdropComponent* component = nullptr;
    bool stale = false; // A fixture in its silhouettes broke or was restored.
    TFuture<PackedMesh> bake;
};

struct SceneCell {
    const Cell* source;
    Backdrop* backdrop;
    int band = Distant, wanted = Distant, shown = Distant;
    float distance = 0, priority = 0;
    bool warm = false, arriving = false;
    // Replace estimates with the measured cost of each deterministic mesh as it arrives.
    std::array<std::size_t,3> bytes{4 * MiB, MiB / 2, 0};
    std::size_t shownBytes = 0;
    UNightspanBackdropComponent* component = nullptr;
    std::vector<Lamp> lights{};
    std::shared_ptr<const LitTile> lit;
    std::vector<Breakage> broken{}, pending{};
    // Each detail only advances for the fixtures it draws.
    std::array<std::uint64_t,Distant> revision{};
    std::uint64_t publishedRevision = 0;

    bool needsRefresh() const { return shown != Distant && publishedRevision < revision[shown]; }
};

struct TileJob {
    struct Result {
        PackedMesh mesh;
        std::vector<Lamp> lights;
        std::shared_ptr<const LitTile> lit;
    };
    SceneCell* target;
    int detail;
    std::uint64_t revision;
    TFuture<Result> result;
};

// Capture nearby illuminated facades, outside the chase camera's frustum too.
// No shadow pass, distant scenery, vehicle meshes or recursive reflections.
class StreetReflection {
    USceneCaptureComponentCube* camera = nullptr;
    V3 center{};
    float age = 0, share = 0;
    bool valid = false;
    const bool requested = !FParse::Param(FCommandLine::Get(),TEXT("NightNoProbe"));

public:
    void invalidate() { valid = false; }

    void bind(UProceduralMeshComponent* body, Model model) {
        if (!camera) {
            camera = createMirror(body->GetOwner(),TEXT("T_NS_StreetMirror"));
            if (camera) camera->MaxViewDistanceOverride = 13000.f;
        }
        constexpr int32 slot = int32(Surface::Paint);
        if (slot < body->GetNumSections() && !body->GetProcMeshSection(slot)->ProcIndexBuffer.IsEmpty()) {
            auto* paint = Cast<UMaterialInstanceDynamic>(body->GetMaterial(slot));
            if (!paint) paint = body->CreateDynamicMaterialInstance(slot);
            if (paint) paint->SetScalarParameterValue(TEXT("BaseRoughnessOffset"), spec(model).bike ? 0.f : .11f);
        }
        valid = false;
    }

    void update(const std::vector<SceneCell*>& visible, V3 p, bool active, float dt) {
        if (!camera) return;
        active &= requested;
        share = approach(share,active ? 1.f : 0.f,dt / .3f);
        age += dt;
        if (active && !(valid && (age < .085f || (age < 1.5f && len2(p + V3{0,0,1.3f} - center) < .24f*.24f)))) {
            camera->ClearShowOnlyComponents();
            for (const SceneCell* entry : visible)
                if (entry->component && entry->distance < 128.f) camera->ShowOnlyComponent(entry->component);
            center = p + V3{0,0,1.3f};
            camera->SetWorldLocation(FVector(center.x,center.y,center.z)*100);
            camera->CaptureSceneDeferred();
            valid = true;
            age = 0;
        }
        setAround(camera,TEXT("Street"),{center.x*100,center.y*100,center.z*100,share});
    }
};

// The driver can look around independently of the three body-mounted cameras.
class RearCamera {
    USceneCaptureComponent2D* camera = nullptr;
    double next = -1;

    void install(UProceduralMeshComponent* screen,UProceduralMeshComponent* body,bool high,int side) {
        if (!camera) {
            camera = NewObject<USceneCaptureComponent2D>(screen->GetOwner(),NAME_None,RF_Transient);
            camera->SetMobility(EComponentMobility::Movable);
            camera->SetAbsolute(true,true,true);
            camera->bCaptureEveryFrame = false;
            camera->bCaptureOnMovement = false;
            camera->CaptureSource = SCS_SceneColorHDRNoAlpha;
            camera->FOVAngle = side ? SideMirrorFov : MirrorFov;
            camera->SetShowFlagSettings({
                {TEXT("PostProcessing"),false}, {TEXT("DynamicShadows"),false},
                {TEXT("ScreenSpaceReflections"),false}, {TEXT("VolumetricFog"),false}, {TEXT("MotionBlur"),false}
            });
            if (!side) camera->HideComponent(body);
            camera->TextureTarget = NewObject<UTextureRenderTarget2D>(camera,NAME_None,RF_Transient);
            camera->RegisterComponent();
        }
        auto* target = camera->TextureTarget.Get();
        const int32 width = side ? (high ? 256 : 160) : (high ? 640 : 320);
        const int32 height = side ? width*9/16 : width/int32(MirrorAspect);
        if (target->SizeX != width) {
            target->ClearColor = FLinearColor::Black;
            target->InitCustomFormat(width,height,PF_FloatRGBA,true);
            target->UpdateResourceImmediate(true);
        }
        camera->MaxViewDistanceOverride = side ? (high ? 15000.f : 9000.f) : (high ? 22000.f : 13000.f);
        constexpr int32 slot = int32(Surface::Display);
        auto* display = Cast<UMaterialInstanceDynamic>(screen->GetMaterial(slot));
        if (!display) display = screen->CreateDynamicMaterialInstance(slot);
        if (display) {
            display->SetTextureParameterValue(TEXT("DisplayImage"),target);
            if (!screen->IsMeshSectionVisible(slot)) screen->SetMeshSectionVisible(slot,true);
        }
    }

public:
    void invalidate(UProceduralMeshComponent* screen) {
        next = -1;
        constexpr int32 slot = int32(Surface::Display);
        if (screen && screen->GetProcMeshSection(slot) && screen->IsMeshSectionVisible(slot))
            screen->SetMeshSectionVisible(slot,false);
    }
    void refresh() { if (next>=0) next=0; }
    bool due(double time) const { return time + 1.e-5 >= next; }

    void capture(UProceduralMeshComponent* screen,UProceduralMeshComponent* body,
                 const Vehicle& car,Quality quality,double time,int side) {
        const bool high = quality == Quality::High;
        if (next < 0) install(screen,body,high,side);
        const Lens mirror = side ? sideMirrorLens(car,side) : mirrorLens(car);
        const V3 eye = mirror.p;
        const FRotator rotation(degrees(mirror.pitch),degrees(mirror.yaw),degrees(mirror.roll));
        camera->SetWorldLocationAndRotation(FVector(eye.x,eye.y,eye.z)*100.,rotation);
        camera->CaptureSceneDeferred();
        next = time + 1. / (side ? (high ? 15 : 10) : (high ? 30 : 15));
    }
};

class StreamedScene final : public Scene {
    // A game has only four of the engine's workers, and every picture needs them. What the scene builds gets its own.
    TUniquePtr<FQueuedThreadPool> builders{FQueuedThreadPool::Allocate()};
    TUniquePtr<Upload> upload;
    const UCameraComponent* driverCamera;
    std::shared_ptr<const City> city;
    std::vector<Backdrop> skyline;
    std::size_t skylineReserve = 0;
    StreetReflection reflection;
    RearCamera rear;
    std::array<RearCamera,2> sideCameras;
    std::array<UProceduralMeshComponent*,2> mirrors{};
    std::array<std::optional<bool>,2> mirrorIntact{};
    bool sceneryChanged = false, openCabin = false;
    int nextSide = 0;
    double lastSeconds = 0, lastLocalSeconds = 0;
    Weather lastWeather{};
    std::vector<SceneCell> cells;
    std::vector<SceneCell*> visible;
    std::vector<SceneCell*> retiring, arriving;
    std::vector<UNightspanBackdropComponent*> idle;
    std::vector<TileJob> jobs;
    std::vector<std::pair<const Footprint*,SceneCell*>> fixtureOwners;
    std::vector<Breakage> lastHits;
    std::size_t resident = 0;
    Quality quality;
    int current = -1;
    float elapsed = 0;
    V2 travel{}, look{};
    V2 refuge{}; // Where a car that sinks comes back onto the road.
    std::optional<V2> line; // Where a restart leads back to during a race or Chase.
    bool warmed = false;
    bool flying = false;
    int rehearsed = 0;

    UProceduralMeshComponent* body = nullptr;
    UProceduralMeshComponent* cabin = nullptr;
    std::array<UProceduralMeshComponent*,CabinControlCount> controls{};
    std::array<UProceduralMeshComponent*,4> wheels{},rings{},spokes{},smears{}; // Fast spokes give way to their smear.
    std::array<float,4> smearCover{};
    UProceduralMeshComponent* moving = nullptr;
    UProceduralMeshComponent* hardware = nullptr;
    Model model = Model::Kestrel;
    int finish = 0;
    std::shared_ptr<const Mesh> undamaged;
    Mesh rider;
    using RiderComponents = std::array<UProceduralMeshComponent*,Rider::Parts>;
    RiderComponents thrown{};
    UProceduralMeshComponent* seated = nullptr;
    std::array<uint8,4> blown{}; // The tire, and 2 more once the car burnt out.
    uint32 damageRevision = 0;
    Mesh parts;
    Tile motion;
    // Everybody on the walks. The graphics chip moves them, this side only says where they are.
    struct Crowd {
        PosedCrowd posed;
        std::array<PackedMesh,2> meshes;
        bool wet = false;
    };
    TFuture<TUniquePtr<Passersby>> settling;
    TUniquePtr<Passersby> people;
    People met; // Whom this picture shows.
    TFuture<Crowd> dressing;
    Crowd crowd;
    float sheltered = 0; // How far the umbrellas are open.
    std::array<UNightspanBackdropComponent*,2> walkers{};
    TStrongObjectPtr<UTexture2D> whereabouts;
    // The bay around the eye. The material lifts it by the same waves that carry the boats.
    UNightspanBackdropComponent* bay = nullptr;
    TStrongObjectPtr<UMaterialInstanceDynamic> bayFinish;
    TStrongObjectPtr<UTexture2D> bayChart,bayWake;
    TFuture<PackedMesh> baySheet;
    std::optional<Quality> bayQuality;
    bool wakeShown = false;
    std::vector<Passersby::Moving> movers;
    std::vector<float> table;
    // A motorcycle also comes without its rider, who is then in parts.
    struct Racer : FleetMesh {
        Mesh bare;
        std::array<Mesh,Rider::Parts> thrown;
    };
    // Keep the same primitives across frames so temporal reconstruction sees
    // the passing car's velocity. Allocate on demand.
    // What came off a car. A piece is made once, when it flies, and keeps the folds from that hit.
    struct Pieces {
        std::array<UProceduralMeshComponent*,Damage::Parts> parts{};
        std::array<bool,Damage::Parts> made{};
    };
    struct Wreck { Mesh shell,bare,cockpit; LooseParts off; std::array<Mesh,4> wheels; }; // A car after its last hit.
    Pieces shed; // Of the player.
    TFuture<Wreck> wreck;
    uint32 bentRevision = 0;
    TSharedFuture<std::pair<Mesh,Mesh>> openBay; // The player's car without its lid, and the lid.
    struct TrafficComponents {
        bool braking = false;
        uint32 revision = 0;
        bool thin = false;
        Pieces shed;
        UProceduralMeshComponent* shell = nullptr;
        UProceduralMeshComponent* lamps = nullptr;
        std::array<UProceduralMeshComponent*,4> tires{},rings{};
        UProceduralMeshComponent* bare = nullptr;
        RiderComponents thrown{};
        std::optional<Model> racer;
        int paint=0;
        TFuture<Racer> bake;
        TFuture<Wreck> wreck; // The body after its last hit.
        uint32 bent = 0; // Which hit the lamps show.
        bool burnt = false; // The wheels of a racer are black.

        void hide() {
            if (!shell) return;
            for (auto* part : {shell,lamps,bare}) if (part) part->SetVisibility(false);
            for (auto* part : thrown) if (part) part->SetVisibility(false);
            for (auto* part : shed.parts) if (part) part->SetVisibility(false);
            for (auto* tire : tires) tire->SetVisibility(false);
            for (auto* ring : rings) if (ring) ring->SetVisibility(false);
        }
    };
    bool onGrid=false,gridReady=true;
    std::size_t visibleOpponents=0;
    bool chasing=false; // The camera follows the player from behind.
    std::array<TrafficComponents,Race::Field> grid{}; // The last place belongs to the ghost of the best run.
    TStrongObjectPtr<UMaterialInstanceDynamic> ghostPaint;
    // A street car. A builder makes its finished buffers, so that however many come along, none costs a frame.
    struct StreetCar {
        struct Look { PackedMesh shell; LooseParts off; int detail=0; };
        int id=0,style=0,detail=0;
        uint32 color=0;
        bool ready=false; // Until its first look is done nobody sees it.
        bool full=false; // Holds buffers.
        bool braking=false,thin=false,burnt=false;
        float signal=0,spread=0;
        uint32 revision=0;
        uint32 bent=0; // Which hit the body shows, or will once that is done.
        std::array<bool,4> flat{},shown{};
        Pieces shed;
        UNightspanBackdropComponent *shell=nullptr,*lamps=nullptr;
        std::array<UNightspanBackdropComponent*,4> tires{};
        TFuture<Look> look;

        // Another street or another host may use the same number.
        bool is(const TrafficCar& car) const { return id == car.id && style == car.style && color == car.color; }
        void hide() {
            for (auto* part : {shell,lamps}) if (part) part->SetVisibility(false);
            for (auto* tire : tires) if (tire) tire->SetVisibility(false);
            for (auto* part : shed.parts) if (part) part->SetVisibility(false);
        }
        void retire() {
            hide();
            id=0;
            look=TFuture<Look>();
        }
    };
    std::array<StreetCar,Traffic::Capacity+4> passing{}; // Some more for those the lens is inside of.
    bool passingReady=true; // Every street car shows what it should.
    bool passingDressed=true; // Every one that is close has a body to go with its lights.
    std::map<std::pair<int,bool>,PackedMesh> streetTires; // By body and whether it is flat. All cars of one kind share them.
    // One set of rigid parts per flight and airship. The next detail level bakes while the last one stays up.
    struct PlaneComponents {
        int detail=-1,next=-1;
        std::pair<skyport::Craft,int> mounted{},baking{};
        TFuture<std::pair<Aircraft,std::vector<PackedMesh>>> bake;
        std::vector<Aircraft::Leg> legs;
        std::vector<Aircraft::Fan> fans;
        std::vector<Aircraft::Part> hinged;
        std::vector<Aircraft::Prop> props;
        std::vector<UNightspanBackdropComponent*> parts; // Hull, legs, fans, hinged parts, propellers, then the player's cockpit.
    };
    std::vector<PlaneComponents> planes;
    PlaneComponents playerPlane;
    std::array<PlaneComponents,Room::Seats-1> friendPlanes;
    UProceduralMeshComponent* instruments = nullptr;
    Mesh readouts;
    std::optional<View> lastPlaneView;
    bool planesReady=true;
    // A boat: the hull, then every part that moves on it.
    struct BoatComponents {
        std::pair<Vessel,int> mounted{},baking{};
        bool ready=false,waiting=false,thin=false;
        int detail=0,next=0;
        uint32 bent=0,bending=0; // Revisions of her damage.
        TFuture<std::pair<Watercraft,std::vector<PackedMesh>>> bake;
        std::vector<Watercraft::Part> moves;
        std::vector<UNightspanBackdropComponent*> parts;
    } playerBoat;
    std::array<BoatComponents,Room::Seats-1> friendBoats;
    std::vector<UNightspanBackdropComponent*> barricades; // Of the race, by blocks of 512 m.
    const Course* fenced = nullptr;
    std::vector<Lamp> fixtures;
    V3 focus{};
    double lastTime = -1;
    Lens lastLens{};
    float lastDaylight = -1.f;
    bool lastExterior = false;

    void recordHits(std::span<const Breakage> hits) {
        const auto same = [](const Breakage& a, const Breakage& b) {
            return fixtureKey(a.source) == fixtureKey(b.source);
        };
        if (std::equal(hits.begin(),hits.end(),lastHits.begin(),lastHits.end(),same)) return;
        lastHits.assign(hits.begin(),hits.end());
        for (const Breakage& hit : hits) {
            const auto key = fixtureKey(hit.source);
            const auto owner = std::lower_bound(fixtureOwners.begin(),fixtureOwners.end(),key,
                [](const auto& item, const auto& id) { return fixtureKey(*item.first) < id; });
            if (owner != fixtureOwners.end() && fixtureKey(*owner->first) == key)
                owner->second->pending.push_back(hit);
        }

        for (SceneCell& entry : cells) {
            auto& next = entry.pending;
            if (next.empty() && entry.broken.empty()) continue;
            // Canonical order makes a swap-erase elsewhere a no-op here.
            std::sort(next.begin(),next.end(),[](const Breakage& a, const Breakage& b) {
                return fixtureKey(a.source) < fixtureKey(b.source);
            });
            // Find the coarsest detail that shows any fixture broken or restored.
            int reach = -1;
            for (auto was = entry.broken.begin(), now = next.begin(); was != entry.broken.end() || now != next.end();) {
                if (was != entry.broken.end() && now != next.end() && same(*was,*now)) {
                    ++was;
                    ++now;
                    continue;
                }
                const bool restored = now == next.end() ||
                    (was != entry.broken.end() && fixtureKey(was->source) < fixtureKey(now->source));
                reach = std::max(reach,breakaway((restored ? was++ : now++)->source.fixture).detail);
            }
            if (reach >= 0) {
                ++entry.revision[0];
                entry.broken.swap(next);
            }
            next.clear();
            if (reach < 1) continue;
            entry.revision[1] = entry.revision[0];
            if (reach == Distant) entry.backdrop->stale = true;
        }
    }

    // At startup all silhouettes are present. Split only dense blocks, so that
    // most of what they hold is in view when they are drawn.
    void buildSkyline() {
        struct Quarter {
            std::vector<SceneCell*> members;
            std::vector<Mesh> tiles;
            PackedMesh mesh;
        };
        const auto blocks = skyline.size();
        std::vector<std::array<Quarter,4>> built(blocks);
        ParallelFor(int32(blocks),[&](int32 index) {
            std::vector<Mesh> tiles;
            std::size_t bytes = 0;
            for (const SceneCell* entry : skyline[index].members)
                bytes += tiles.emplace_back(buildTile(*city,*entry->source,Distant,entry->broken).mesh).bytes();
            for (std::size_t i = 0; i < tiles.size(); ++i) {
                SceneCell* entry = skyline[index].members[i];
                const Cell& cell = *entry->source;
                Quarter& group = built[index][bytes > MiB ? (cell.x & 2) + ((cell.y & 2) >> 1) : 0];
                group.members.push_back(entry);
                group.tiles.push_back(std::move(tiles[i]));
            }
            for (Quarter& group : built[index]) {
                if (group.members.empty()) continue;
                const Cell& anchor = *group.members.front()->source;
                group.mesh = pack(group.tiles,{cellCenter(anchor.x,anchor.y),0});
                group.tiles = {};
            }
        });
        for (std::size_t i = 0; i < blocks; ++i) {
            skyline[i].members.clear();
            for (Quarter& group : built[i]) {
                if (group.members.empty()) continue;
                Backdrop& block = skyline[i].members.empty() ? skyline[i] : skyline.emplace_back();
                block.members = std::move(group.members);
                for (SceneCell* entry : block.members) entry->backdrop = &block;
                block.stale = false;
                skylineReserve += residentBytes(group.mesh);
                publishSkyline(block,group.mesh);
            }
        }
    }

    void publishSkyline(Backdrop& block, const PackedMesh& mesh) {
        if (!block.component && mesh) block.component = upload->createBackdrop(false);
        if (block.component) upload->set(block.component,mesh);
        coverSkyline(block);
    }

    template<class Work> auto build(Work work, EQueuedWorkPriority urgency = EQueuedWorkPriority::Normal) {
        return AsyncPool(*builders,[work = std::move(work)] {
            // Such a thread has no memory cache of its own, and without one it is much slower.
            FMemory::SetupTLSCachesOnCurrentThread();
            auto result = work();
            FMemory::ClearAndDisableTLSCachesOnCurrentThread();
            return result;
        },{},urgency);
    }

    // A recycled component can still be occluded at its old location for
    // a frame. Leave the distant tile in place through that first draw.
    void coverSkyline(const Backdrop& block) {
        uint32 covered = 0;
        for (std::size_t i = 0; i < block.members.size(); ++i)
            if (block.members[i]->shown != Distant && !block.members[i]->arriving) covered |= 1u << i;
        if (block.component) block.component->Hide(covered);
    }

    void repairSkyline() {
        for (Backdrop& block : skyline) {
            if (block.bake.IsValid() && block.bake.IsReady()) {
                publishSkyline(block,block.bake.Consume());
                sceneryChanged = true;
            }
            if (!block.stale || block.bake.IsValid()) continue;
            block.stale = false;
            std::vector<std::pair<const Cell*,std::vector<Breakage>>> members;
            for (const SceneCell* entry : block.members) members.emplace_back(entry->source,entry->broken);
            block.bake = build([map = city, members = std::move(members)] {
                std::vector<Mesh> tiles;
                for (const auto& [cell,broken] : members) tiles.push_back(buildTile(*map,*cell,Distant,broken).mesh);
                const Cell& anchor = *members.front().first;
                return pack(tiles,{cellCenter(anchor.x,anchor.y),0});
            });
        }
    }

    void plan(const Vehicle& car, const Lens& lens) {
        const bool high = quality == Quality::High;
        const V2 driver = car.p.xy(), eye = lens.p.xy();
        const int x = cellCoord(driver.x), y = cellCoord(driver.y);
        current = cellKey(x,y);
        elapsed = 0;
        look = dir(lens.yaw);
        travel = len2(car.velocity.xy()) > 1.f ? unit(car.velocity.xy())
                                              : dir(car.yaw) * (car.gear < 0 ? -1.f : 1.f);
        const std::array<float,2> radius = high ? std::array{192.f,640.f} : std::array{128.f,384.f};
        // Jets can cross a tile before its close meshes are ready. Read ahead
        // on the flight path and fade the demand for street detail at altitude.
        const V3 lead = car.p + car.velocity * .48f;
        const float height = std::max(0.f,std::min({car.p.z,lens.p.z,lead.z})-85.f);
        visible.clear();
        retiring.clear();
        for (SceneCell& entry : cells) {
            const Cell& cell = *entry.source;
            const V2 center = cellCenter(cell.x,cell.y);
            const V2 delta = center - driver;
            entry.distance = std::min({distanceToCell(delta), distanceToCell(center - eye), distanceToCell(center - refuge)});
            if (flying) {
                const float ground=std::min(entry.distance,distanceToCell(center-lead.xy())+32.f);
                entry.distance=std::sqrt(ground*ground+height*height);
            }
            const V2 direction = unit(delta);
            const float ahead = std::max(0.f, dot(direction, travel));
            const float facing = std::max(0.f, dot(direction, look));
            entry.warm = (std::abs(cell.x - x) <= 1 && std::abs(cell.y - y) <= 1)
                      || (facing > .55f && entry.distance < 2 * CellSize);
            int band = 0;
            while (band < Distant && entry.distance > radius[band] + (warmed && entry.band <= band ? 32.f : 0.f))
                ++band;
            // Keep the streets of the start, so that a restart needs no loading screen.
            if (line && distanceToCell(center - *line) < 2 * CellSize) band = std::min(band,entry.shown);
            entry.band = band;
            entry.wanted = Distant;
            if (band == Distant) {
                if (entry.shown != Distant) retiring.push_back(&entry);
                continue;
            }
            entry.priority = (entry.distance + 64.f) * (1.f - .32f * ahead - .28f * facing);
            if (entry.warm) entry.priority -= 512.f;
            if (cell.x == x && cell.y == y) entry.priority = -1024.f;
            visible.push_back(&entry);
        }
        std::sort(visible.begin(), visible.end(), [](const SceneCell* a, const SceneCell* b) {
            if (a->priority != b->priority) return a->priority < b->priority;
            return cellKey(a->source->x,a->source->y) < cellKey(b->source->x,b->source->y);
        });

        // Reserve the entire skyline, even while some blocks are replaced by close cells.
        const std::size_t budget = (high ? 1440 : 560) * MiB;
        std::size_t freeBytes = budget - std::min(budget, skylineReserve);
        auto promote = [&](SceneCell& entry, int detail) {
            if (entry.wanted <= detail) return;
            const auto available = freeBytes + entry.bytes[entry.wanted];
            if (entry.bytes[detail] > available) return;
            freeBytes = available - entry.bytes[detail];
            entry.wanted = detail;
        };
        for (SceneCell* entry : visible)
            if (entry->warm) promote(*entry, 1);
        // Keep both sides of a cell boundary detailed when the camera trails
        // the car into the next block. Pay for these before the wider streets.
        for (SceneCell* entry : visible)
            if (entry->distance <= 10.f) promote(*entry, 0);
        for (SceneCell* entry : visible)
            if (entry->distance <= 256.f) promote(*entry, 1);
        for (SceneCell* entry : visible)
            if (entry->band == 0) promote(*entry, 0);
        for (SceneCell* entry : visible) {
            if (entry->band == 1) promote(*entry, 1);
            if (entry->wanted == Distant && entry->shown != Distant) retiring.push_back(entry);
        }
        // After a jump, release the old close meshes first. Group neighbors so
        // replacing several cells typically costs just one backdrop upload.
        if (!warmed) {
            std::sort(retiring.begin(), retiring.end(), [](const SceneCell* a, const SceneCell* b) {
                if (a->shown != b->shown) return a->shown > b->shown;
                return a->backdrop < b->backdrop;
            });
        }
    }

    void publish(SceneCell& entry, const TileJob::Result& tile) {
        const bool shadows = entry.wanted == 0;
        if (!entry.component && tile.mesh) {
            if (idle.empty()) entry.component = upload->createBackdrop(shadows);
            else {
                entry.component = idle.back();
                idle.pop_back();
            }
        }
        if (entry.component) {
            entry.component->SetCastShadow(shadows);
            upload->set(entry.component,tile.mesh);
        }
        entry.lights = tile.lights;
        entry.lit = tile.lit;
        if (entry.publishedRevision != entry.revision[0]) {
            sceneryChanged = true;
            reflection.invalidate();
            entry.publishedRevision = entry.revision[0];
        }
        if (warmed && entry.shown == Distant && tile.mesh) {
            entry.arriving = true;
            arriving.push_back(&entry);
        }
        resident -= entry.shownBytes;
        entry.shown = entry.wanted;
        entry.shownBytes = entry.bytes[entry.shown];
        resident += entry.shownBytes;
        if (!entry.arriving) coverSkyline(*entry.backdrop);
    }

    void stream(const Vehicle& car, const Lens& lens, std::span<const Breakage> hits) {
        const bool high = quality == Quality::High;
        // Nobody drives behind the loading screen, so a picture may take longer there.
        const double deadline = FPlatformTime::Seconds() + (!warmed ? .012 : high ? .00075 : .001);
        const std::size_t byteLimit = (high ? 4 : 2) * (warmed ? 1 : 8) * MiB;
        const std::size_t memoryLimit = (high ? 1536 : 600) * MiB;
        const std::size_t maxJobs = (high ? 4 : 2) * (warmed ? 1 : 3);
        std::size_t used = 0;
        recordHits(hits);
        for (SceneCell* entry : arriving) entry->arriving = false;
        for (SceneCell* entry : arriving) coverSkyline(*entry->backdrop);
        arriving.clear();
        auto fits = [&](const SceneCell& entry) {
            const auto incoming = entry.bytes[entry.wanted], outgoing = entry.shownBytes;
            return incoming < outgoing || skylineReserve + resident - outgoing + incoming <= memoryLimit;
        };
        // While loading, allow only destination work and replacements that
        // free room for it. Keep outstanding workers charged until they finish.
        auto needed = [&](const SceneCell& entry) {
            return entry.wanted != Distant && (entry.wanted != entry.shown || entry.needsRefresh()) &&
                (warmed || entry.warm || entry.bytes[entry.wanted] < entry.shownBytes);
        };

        bool replan = false;
        for (auto it = jobs.begin(); it != jobs.end();) {
            if (!it->result.IsReady()) {
                ++it;
                continue;
            }
            SceneCell& entry = *it->target;
            if (it->revision != entry.revision[it->detail]) {
                it = jobs.erase(it);
                continue;
            }
            const TileJob::Result& tile = it->result.Get();
            const auto bytes = residentBytes(tile.mesh);
            if (!warmed && entry.bytes[it->detail] != bytes) replan = true;
            entry.bytes[it->detail] = bytes;
            const bool requested = it->detail == entry.wanted && needed(entry);
            if (requested && !fits(entry)) {
                // Leave worker slots free for cheaper replacements after a preset change.
                replan = true;
            } else if (requested) {
                if (used && (used + bytes > byteLimit || FPlatformTime::Seconds() >= deadline))
                    break;
                publish(entry, tile);
                used += bytes;
            }
            it = jobs.erase(it);
        }
        // Reconcile measured sizes before deciding what is still missing,
        // even with simulation time stopped on the loading screen.
        if (replan) plan(car,lens);
        while (!retiring.empty() && (!warmed || FPlatformTime::Seconds() < deadline)) {
            SceneCell& entry = *retiring.back();
            retiring.pop_back();
            if (entry.component) {
                // Release the buffers immediately and reuse the registered
                // component instead of keeping a whole mesh until the next GC.
                upload->set(entry.component,nullptr);
                idle.push_back(entry.component);
                entry.component = nullptr;
            }
            entry.lights.clear();
            entry.lit.reset();
            if (entry.needsRefresh()) {
                sceneryChanged = true;
                reflection.invalidate();
            }
            resident -= entry.shownBytes;
            entry.shownBytes = 0;
            entry.shown = Distant;
            coverSkyline(*entry.backdrop);
        }
        repairSkyline();
        if (!warmed) {
            warmed = std::all_of(visible.begin(), visible.end(), [](const SceneCell* entry) {
                return !entry->warm || (entry->shown <= entry->wanted && !entry->needsRefresh());
            });
        }

        // A job holds each vertex as the city built it, with room for growth, and
        // converted, about eight times the finished size. Include ready jobs.
        const std::size_t scratchLimit = (high ? 192 : 64) * MiB;
        std::size_t reserved = 0;
        for (const TileJob& job : jobs) reserved += job.target->bytes[job.detail] * 8;
        // Repairs also need priority when the last impact disappears.
        for (bool refresh : {true,false}) {
            for (SceneCell* entry : visible) {
                if (jobs.size() >= maxJobs) break;
                if (entry->needsRefresh() != refresh || !needed(*entry) || !fits(*entry)) continue;
                const auto scratch = entry->bytes[entry->wanted] * 8;
                if (!jobs.empty() && reserved + scratch > scratchLimit) continue;
                if (std::any_of(jobs.begin(), jobs.end(), [entry](const TileJob& job) {
                    return job.target == entry;
                })) continue;
                const int detail = entry->wanted;
                reserved += scratch;
                // A builder can still be busy when the scene goes. Keep the map alive and
                // snapshot only this cell's exclusions before another impact or repair.
                TileJob job{entry, detail, entry->revision[detail], build(
                    [map = city, source = entry->source, detail, broken = entry->broken] {
                        Tile tile = buildTile(*map,*source,detail,broken);
                        const std::size_t closeups = tile.closeups.size();
                        std::vector<Mesh> parts(1+2*closeups);
                        parts[0] = std::move(tile.mesh);
                        for (std::size_t i = 0; i < closeups; ++i) {
                            parts[1+i] = std::move(tile.closeups[i].plain);
                            parts[1+closeups+i] = std::move(tile.closeups[i].full);
                        }
                        auto lit = litTile(std::span(parts).first(1+closeups),tile.lights,source->x,source->y);
                        return TileJob::Result{pack(parts,{cellCenter(source->x,source->y),0},uint32(closeups)),std::move(tile.lights),std::move(lit)};
                    })};
                jobs.insert(refresh ? jobs.begin() : jobs.end(),std::move(job));
            }
        }
    }

    void allocateCar(TrafficComponents& slot) {
        if (slot.shell) return;
        slot.shell=upload->create(false);
        slot.lamps=upload->create(false);
        for (auto& tire:slot.tires) {
            tire=upload->create(false);
            tire->SetRenderCustomDepth(true);
        }
    }

    void mountRider(RiderComponents& limbs,const std::array<Mesh,Rider::Parts>& meshes) {
        for (std::size_t i=0;i<limbs.size();++i) {
            if (!limbs[i]) limbs[i]=upload->create(true);
            limbs[i]->SetVisibility(false);
            upload->set(limbs[i],meshes[i]);
        }
    }

    void placeRider(const RiderComponents& limbs,const Vehicle& on,bool show,bool fromSaddle=false) {
        if (!limbs.front()) return;
        if (!fromSaddle && !(show && on.rider.loose())) {
            if (limbs.front()->IsVisible()) for (auto* limb:limbs) limb->SetVisibility(false);
            return;
        }
        const auto frames=riderFrames(on.rider.off() ? on.rider.at : saddlePose(on));
        for (std::size_t i=0;i<limbs.size();++i) {
            // The cockpit supplies the upper body. Keep the hips and both legs, including the foot put down at a stop.
            const bool visiblePart=!fromSaddle || i==0 || i>=7;
            if (visiblePart) upload->place(limbs[i],frames[i],!limbs[i]->IsVisible());
            limbs[i]->SetVisibility(visiblePart);
        }
    }

    void shedPieces(Pieces& pieces,const LooseParts& off,const Damage& damage) {
        for (int i=0;i<Damage::Parts;++i) {
            if (!damage.detached(i)) pieces.made[i]=false;
            else if (!pieces.made[i] && !off[i].empty()) {
                if (!pieces.parts[i]) pieces.parts[i]=upload->create(false);
                upload->set(pieces.parts[i],off[i]);
                pieces.made[i]=true;
            }
        }
    }

    void placePieces(const Pieces& pieces,const Damage& damage,const Spec& shape,bool show,bool fresh=false) {
        for (int i=0;i<Damage::Parts;++i) {
            if (!pieces.parts[i]) continue;
            const bool lies=show && pieces.made[i] && damage.lying(i);
            pieces.parts[i]->SetVisibility(lies);
            if (lies) upload->place(pieces.parts[i],damage.panel(shape,i),fresh);
        }
    }

    void mountRing(UProceduralMeshComponent*& ring,const Mesh& mesh,bool shadow=false) {
        if (!ring && !mesh.empty()) {
            ring=upload->create(shadow);
            ring->SetRenderCustomDepth(true);
        }
        if (ring) upload->set(ring,mesh);
    }

    // Garage vehicles on the grid of a race and friends on the road.
    // On the road, limit the number of simultaneous model builds and only upload one at a time.
    // The starting clock waits for this pass just as it waits for the local streets.
    // Friends keep their slots between events, and nobody waits for their cars or for one that joins an endless Chase.
    void updateGrid(const Game& game,V3 eye,bool qualityChanged) {
        gridReady=true;
        const bool waits=game.race.active && (!(game.race.event || game.race.endless()) || game.race.elapsed<0);
        if (!game.race.opponents() || (game.race.active && game.race.craft)) {
            if (!onGrid) return;
            for (auto& slot:grid) {
                if (!slot.shell) continue;
                slot.hide();
                slot.shell->ClearAllMeshSections();
                slot.lamps->ClearAllMeshSections();
                for (auto* tire:slot.tires) tire->ClearAllMeshSections();
                for (auto* ring:slot.rings) if (ring) ring->ClearAllMeshSections();
                if (slot.bare) slot.bare->ClearAllMeshSections();
                for (auto* part:slot.thrown) if (part) part->ClearAllMeshSections();
                slot.racer.reset();
                slot.bake=TFuture<Racer>();
                slot.wreck=TFuture<Wreck>();
            }
            onGrid=false;
            return;
        }
        onGrid=true;
        const bool high=quality==Quality::High;
        int busy=0;
        for (auto& slot:grid) {
            if (qualityChanged) slot.racer.reset();
            busy+=slot.bake.IsValid();
        }
        // Computers that change places keep their bodies.
        const auto fits=[&](std::size_t slot,std::size_t rival) {
            const auto& r=game.race.rivals[rival];
            return r.here && grid[slot].racer==r.car.model && grid[slot].paint==r.finish;
        };
        for (std::size_t i=0;i<game.race.rivals.size();++i) for (std::size_t j=0;j<game.race.rivals.size();++j)
            if (!fits(i,i) && fits(j,i) && !fits(j,j)) std::swap(grid[i],grid[j]);
        const int limit=waits ? int(grid.size()) : high ? 3 : 2;
        const double deadline=FPlatformTime::Seconds()+(waits ? .012 : 0.);
        bool uploaded=false;
        for (std::size_t i=0;i<grid.size();++i) {
            auto& slot=grid[i];
            const bool ghost=i==game.race.rivals.size();
            if (ghost ? game.race.ghost.path.empty() : i>=game.race.opponents() || !game.race.rivals[i].here) {
                slot.hide();
                if (slot.bake.IsValid() && slot.bake.IsReady()) {
                    slot.bake=TFuture<Racer>();
                    slot.racer.reset();
                    --busy;
                }
                continue;
            }
            const bool hideUntilReady=!visibleOpponents || (!ghost && game.race.rivals[i].person());
            const Model id=ghost ? game.race.ghost.car.model : game.race.rivals[i].car.model;
            const int paint=ghost ? -1 : game.race.rivals[i].finish;
            if (slot.racer!=id || slot.paint!=paint) {
                if (busy>=limit || (slot.bake.IsValid() && !slot.bake.IsReady())) {
                    if (hideUntilReady) slot.hide();
                    else gridReady=!waits;
                    continue;
                }
                allocateCar(slot);
                slot.racer=id;
                slot.paint=paint;
                slot.revision=0;
                slot.burnt=false;
                slot.wreck=TFuture<Wreck>();
                slot.bake=build([id,paint,high,i] {
                    Racer result{vehicleMesh(id,std::max(0,paint),nullptr,int(i)+1)};
                    const float spacing=high ? .019f : .040f;
                    if (spec(id).bike && paint>=0) {
                        result.bare=result.body;
                        result.bare.append(rivalParts(id,paint,true));
                        result.bare=raceMesh(result.bare,spacing);
                        result.thrown=riderParts(id,paint);
                        for (Mesh& part:result.thrown) part=raceMesh(part,spacing);
                    }
                    result.body.append(result.rider);
                    result.body.append(rivalParts(id,std::max(0,paint)));
                    result.body=raceMesh(result.body,spacing);
                    for (Mesh& tire:result.wheels)
                        if (!tire.empty()) tire=raceMesh(tire,high ? .012f : .023f);
                    if (paint<0) {
                        result.rings={};
                        for (Mesh* part:{&result.body,&result.wheels[0],&result.wheels[1],&result.wheels[2],&result.wheels[3]})
                            for (auto& vertex:part->vertices) vertex.mat.surface=Surface::Paint;
                    }
                    return result;
                });
                ++busy;
            }
            if (slot.bake.IsValid()) {
                if ((uploaded && FPlatformTime::Seconds()>=deadline) || !slot.bake.IsReady()) {
                    if (hideUntilReady) slot.hide();
                    else gridReady=!waits;
                    continue;
                }
                const auto& fleet=slot.bake.Get();
                if (ghost && !ghostPaint) if (auto* flat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Generated/M_NS_Ghost.M_NS_Ghost"))) {
                    ghostPaint.Reset(UMaterialInstanceDynamic::Create(flat,slot.shell));
                    ghostPaint->SetVectorParameterValue(TEXT("GhostColor"),FLinearColor::FromSRGBColor(FColor(0xff000000|GhostColor))*1.8f);
                }
                auto* const coat=ghost ? ghostPaint.Get() : nullptr;
                upload->set(slot.shell,fleet.body,{},coat);
                upload->set(slot.lamps,ghost ? Mesh{} : rivalLamps(id,slot.braking=false));
                slot.bent=0;
                slot.shell->SetCastShadow(high && !ghost);
                for (int j=0;j<4;++j) {
                    slot.tires[j]->SetRenderCustomDepth(!ghost);
                    upload->set(slot.tires[j],fleet.wheels[j],{},coat);
                    mountRing(slot.rings[j],fleet.rings[j]);
                }
                if (!fleet.bare.empty()) {
                    if (!slot.bare) slot.bare=upload->create(false);
                    slot.bare->SetVisibility(false);
                    slot.bare->SetCastShadow(high);
                    upload->set(slot.bare,fleet.bare);
                    mountRider(slot.thrown,fleet.thrown);
                }
                slot.bake=TFuture<Racer>();
                uploaded=true;
                --busy;
            }
            // A hit bends a fresh body on a builder. The last one stays up until that is done.
            const Damage& damage=(ghost ? game.race.ghost.car : game.race.rivals[i].car).damage;
            if (slot.wreck.IsValid() && slot.wreck.IsReady()) {
                const auto& bent=slot.wreck.Get();
                upload->set(slot.shell,bent.shell);
                if (slot.bare && !bent.bare.empty()) upload->set(slot.bare,bent.bare);
                shedPieces(slot.shed,bent.off,damage);
                for (int j=0;j<4;++j) if (!bent.wheels[j].empty()) upload->set(slot.tires[j],bent.wheels[j]);
                slot.wreck=TFuture<Wreck>();
            }
            if (!ghost && !slot.wreck.IsValid() && slot.revision!=damage.revision) {
                slot.revision=damage.revision;
                const bool burnt=std::exchange(slot.burnt,damage.exploded());
                slot.wreck=build([id,paint,high,damage,i,burnt] {
                    Wreck bent;
                    const float spacing=high ? .019f : .040f;
                    FleetMesh fleet=vehicleMesh(id,paint,damage.open() ? &bent.off[Damage::Hood] : nullptr,int(i)+1);
                    if (spec(id).bike) {
                        bent.bare=fleet.body;
                        bent.bare.append(rivalParts(id,paint,true));
                        if (damage.revision) deform(bent.bare,spec(id),damage,nullptr,&bent.off);
                        bent.bare=raceMesh(bent.bare,spacing);
                    }
                    bent.shell=std::move(fleet.body);
                    bent.shell.append(fleet.rider);
                    bent.shell.append(rivalParts(id,paint));
                    if (damage.revision) deform(bent.shell,spec(id),damage,nullptr,&bent.off);
                    bent.shell=raceMesh(bent.shell,spacing);
                    for (Mesh& part:bent.off) part=raceMesh(part,spacing);
                    if (burnt!=damage.exploded()) for (int j=0;j<4;++j) if (!fleet.wheels[j].empty()) {
                        if (!burnt) soot(fleet.wheels[j]);
                        bent.wheels[j]=raceMesh(fleet.wheels[j],high ? .012f : .023f);
                    }
                    return bent;
                },EQueuedWorkPriority::High);
            }
            // Keep friends' models up to date behind the garage menu, ready for the first frame back.
            if (!visibleOpponents) {
                slot.hide();
                continue;
            }
            const Vehicle car=ghost ? game.visibleGhost() : game.visibleRival(int(i));
            const float strength=!ghost ? 1.f : ghostPaint ? game.ghostStrength(car) : 0.f;
            if (ghost && ghostPaint) ghostPaint->SetScalarParameterValue(TEXT("GhostStrength"),.5f*strength);
            const float range=len2(car.p-game.player.p);
            const Spec& shape=spec(id);
            const V3 size{shape.length,shape.width,shape.bike ? shape.eye.z+.16f : shape.height};
            const bool show=strength>0 && car.wreck.drawn() && range<(high ? 1150.f*1150.f : 760.f*760.f) && !covers(car.body(),size,eye,.4f);
            const bool apart=slot.bare && (car.rider.off() || (car.rider.loose() && range<60.f*60.f));
            auto* const shell=apart ? slot.bare : slot.shell;
            if (auto* const other=apart ? slot.shell : slot.bare) other->SetVisibility(false);
            shell->SetVisibility(show);
            if (show) upload->place(shell,car.body());
            placeRider(slot.thrown,car,apart && (show || car.rider.off()) && range<300.f*300.f);
            if (!ghost) fadeClose(slot,car.body(),size,eye);
            const bool lamps=show && !ghost && (car.braking || game.daylight()<.5f) && range<180.f*180.f;
            slot.lamps->SetVisibility(lamps);
            shell->SetCustomPrimitiveDataFloat(1,lamps ? tailLevel(car,game.daylight()<.5f) : 0.f);
            if (lamps) {
                if (slot.braking!=car.braking || slot.bent!=damage.revision) {
                    Mesh lenses=rivalLamps(id,slot.braking=car.braking);
                    slot.bent=damage.revision;
                    if (slot.bent) deform(lenses,shape,damage);
                    upload->set(slot.lamps,lenses);
                }
                upload->place(slot.lamps,car.body());
            }
            placePieces(slot.shed,damage,shape,!ghost);
            for (int j=0;j<4;++j) {
                const int part=Damage::Corner+j;
                const bool wheelVisible=damage.detached(part) ? !ghost && damage.lying(part) : show && (!spec(id).bike || j%2==0);
                slot.tires[j]->SetVisibility(wheelVisible);
                if (wheelVisible) upload->place(slot.tires[j],wheelFrame(car,j));
                if (auto* ring=slot.rings[j]) {
                    ring->SetVisibility(wheelVisible);
                    if (wheelVisible) upload->place(ring,wheelCarrier(car,j));
                }
            }
        }
    }

    // The chase camera rides above whoever follows closely. That car turns to glass until it drops back,
    // but never so far that nobody seems to be there.
    template<class Slot> void fadeClose(Slot& slot, const Frame& frame, V3 size, V3 lens) {
        const float gap = chasing ? apart(frame,size,lens) : 1e9f;
        const bool was = slot.thin;
        slot.thin = gap < (was ? 4.f : 3.f);
        if (!was && !slot.thin) return;
        const float gone = slot.thin ? 1.f - smooth(.4f,.7f,gap) * lerp(.45f,1.f,smooth(1.f,2.f,gap)) : 0.f;
        const auto fade = [&](auto* part) { if (part) upload->fade(part,slot.thin,gone); };
        fade(slot.shell);
        fade(slot.lamps);
        for (auto* tire : slot.tires) fade(tire);
        if constexpr (requires { slot.bare; }) {
            fade(slot.bare);
            for (auto* ring : slot.rings) fade(ring);
        }
    }

    static void refill(UTexture2D* texture, int width, int height, int pixel, uint8* bytes) { // Takes the bytes over.
        auto* region = new FUpdateTextureRegion2D(0,0,0,0,width,height);
        texture->UpdateTextureRegions(0,1,region,width*pixel,pixel,bytes,[](uint8* data, const FUpdateTextureRegion2D* done) {
            FMemory::Free(data);
            delete done;
        });
    }

    static UTexture2D* dataTexture(int width, int height, EPixelFormat format, TConstArrayView64<uint8> data, TextureFilter filter = TF_Nearest) {
        auto* texture = UTexture2D::CreateTransient(width,height,format,NAME_None,data);
        texture->SRGB = false;
        texture->Filter = filter;
        texture->AddressX = texture->AddressY = TA_Clamp;
        texture->NeverStream = true;
        texture->GetPlatformData()->Mips[0].BulkData.SetBulkDataFlags(BULKDATA_SingleUse); // Only the graphics chip needs it.
        texture->UpdateResource();
        return texture;
    }

    void updateSea(const Game& game, V3 eye) {
        constexpr int size = Sea::Patch::Size;
        if (bayQuality != quality && !baySheet.IsValid()) {
            bayQuality = quality;
            baySheet = build([detail = quality == Quality::High ? 0 : 1] {
                seaChart();
                const auto sheet = seaSheet(detail);
                return pack(sheet);
            });
        }
        if (baySheet.IsValid() && baySheet.IsReady()) {
            if (!bay) {
                bay = upload->createBackdrop(false);
                const auto& chart = seaChart().points;
                std::vector<__fp16> packed;
                packed.reserve(chart.size()*2);
                for (const auto& point : chart) packed.insert(packed.end(),{__fp16(point.shore),__fp16(point.open)});
                bayChart.Reset(dataTexture(SeaChart::Size,SeaChart::Size,PF_G16R16F,{reinterpret_cast<const uint8*>(packed.data()),int64(packed.size()*2)},TF_Bilinear));
                bayWake.Reset(dataTexture(size,size,PF_G16R16F,{},TF_Bilinear));
            }
            auto* skin = upload->setSea(bay,baySheet.Consume());
            bayFinish.Reset(skin);
            if (skin) {
                skin->SetTextureParameterValue(TEXT("Chart"),bayChart.Get());
                skin->SetTextureParameterValue(TEXT("Wake"),bayWake.Get());
            }
        }
        if (!bay) return;
        // The fine part only pays where there is water close by. Each look covers its own piece of the square.
        bool dry = true;
        for (int y = -2; dry && y <= 2; ++y) for (int x = -2; dry && x <= 2; ++x) dry = seaChart().at(eye.xy()+V2{float(x),float(y)}*110).shore < -80;
        bay->Hide(dry ? 1u : 0u);
        const V2 middle = V2{std::round(eye.x/SheetStep),std::round(eye.y/SheetStep)}*SheetStep;
        bay->SetWorldLocation(FVector(middle.x,middle.y,0)*100.,false,nullptr,ETeleportType::TeleportPhysics);
        if (!bayFinish) return;
        // The picture shows the boat between its last two steps, and so the water.
        const Sea& sea = game.sea;
        const double late = game.frozen() ? 0. : game.accumulator-FixedDt;
        for (int i = 0; i < Sea::Waves; ++i) {
            static const std::array<FName,Sea::Waves> names{TEXT("Wave0"),TEXT("Wave1"),TEXT("Wave2"),TEXT("Wave3"),TEXT("Wave4"),TEXT("Wave5"),TEXT("Wave6"),TEXT("Wave7")};
            const auto& wave = sea.waves[std::size_t(i)];
            bayFinish->SetVectorParameterValue(names[std::size_t(i)],{wave.k.x,wave.k.y,sea.height(wave),sea.angle(wave,late)});
        }
        bayFinish->SetScalarParameterValue(TEXT("Gale"),sea.gale);
        const bool live = sea.patch.live();
        const V2 corner = sea.patch.corner();
        if (live || wakeShown) bayFinish->SetVectorParameterValue(TEXT("Patch"),{corner.x,corner.y,size*Sea::Patch::Step,live ? 1.f : 0.f});
        wakeShown = live;
        if (!live) return;
        auto* texels = static_cast<__fp16*>(FMemory::Malloc(size*size*4));
        const float ahead = sea.patch.owed+float(late);
        const float *z = sea.patch.z.data(), *rise = sea.patch.rise.data(), *foam = sea.patch.foam.data();
        for (int n = 0; n < size*size; ++n) {
            texels[2*n] = __fp16(z[n]+rise[n]*ahead);
            texels[2*n+1] = __fp16(foam[n]);
        }
        refill(bayWake.Get(),size,size,4,reinterpret_cast<uint8*>(texels));
    }

    void updateCrowd(const Game& game, const Vehicle& car, const Traffic& traffic, const Frame& eye, double time, float dt) {
        if (!people) {
            met.seen.clear(); // Until then the outlines of the vehicles are not ready either.
            if (!settling.IsReady()) return;
            people = settling.Consume();
        }
        // Umbrellas open once it really rains, one after the other.
        const bool rain = game.weather.rain > (crowd.wet ? .08f : .16f);
        const bool first = !walkers[0];
        if (crowd.wet) sheltered = std::clamp(sheltered+(rain ? .25f : -.25f)*dt,0.f,1.f);
        if (dressing.IsValid() && dressing.IsReady()) {
            crowd = dressing.Consume();
            sheltered = first && crowd.wet;
            const auto& poses = crowd.posed.poses;
            auto* pictures = dataTexture(PosedCrowd::Width,int(poses.size()/4)/PosedCrowd::Width,PF_A16B16G16R16,
                {reinterpret_cast<const uint8*>(poses.data()),int64(poses.size()*sizeof(poses[0]))});
            crowd.posed.poses = std::vector<std::uint16_t>(); // Empty braces would keep the memory.
            if (!whereabouts) whereabouts.Reset(dataTexture(PosedCrowd::Texels,PosedCrowd::Slots,PF_A32B32G32R32F,{}));
            for (std::size_t i = 0; i < walkers.size(); ++i) {
                if (!walkers[i]) walkers[i] = upload->createBackdrop(i == 0 && quality == Quality::High);
                upload->set(walkers[i],crowd.meshes[i],whereabouts.Get(),pictures);
            }
        }
        if (!dressing.IsValid() && (!walkers[0] || (rain != crowd.wet && sheltered == 0))) dressing = build([rain] {return dress(rain);});
        if (!walkers[0]) return;
        movers.clear();
        const auto add = [&](V3 p, V3 velocity, float yaw, float turn, V2 half, bool street) {
            if (len2((p-eye.origin).xy()) < 170*170) movers.push_back({p,velocity.xy(),half,yaw,turn,street});
        };
        const auto drive = [&](const Vehicle& other) {
            const Spec& s = spec(other.model);
            add(other.p,other.velocity,other.yaw,other.yawRate,{.5f*s.length,.5f*s.width},false);
        };
        drive(car);
        for (std::size_t i = 0; i < visibleOpponents; ++i) if (game.race.rivals[i].here && !game.race.craft) drive(game.visibleRival(int(i)));
        for (const TrafficCar& other : traffic.cars)
            add(other.p,other.velocity,other.yaw,other.yawRate,{other.halfLength(),other.halfWidth()},other.damage.revision==0);
        people->wet = crowd.wet;
        people->update(*city,eye,time+game.room.ahead,float(game.localSeconds/3600.),game.weather.rain,movers,game.people,game.frozen() ? 0.f : float(game.accumulator-FixedDt),
                       game.race.active && !game.race.craft && !game.race.tag() ? &city->courses[game.race.course] : nullptr,game.race.fenced(*city));
        const V3 anchor{std::round(eye.origin.x/64)*64,std::round(eye.origin.y/64)*64,std::round(eye.origin.z/64)*64};
        people->table(crowd.posed,anchor,sheltered,table);
        met.seen.insert(met.seen.end(),people->seen.begin(),people->seen.end());
        met.homes.insert(met.homes.end(),people->homes.begin(),people->homes.end());
        const auto bytes = table.size()*sizeof(float);
        auto* copy = static_cast<uint8*>(FMemory::Malloc(bytes));
        FMemory::Memcpy(copy,table.data(),bytes);
        refill(whereabouts.Get(),PosedCrowd::Texels,PosedCrowd::Slots,16,copy);
        for (auto* walker : walkers)
            walker->SetWorldLocation(FVector(anchor.x,anchor.y,anchor.z)*100.,false,nullptr,ETeleportType::TeleportPhysics);
    }

    static Crowd dress(bool wet) {
        Crowd made{.posed = poseCrowd(wet),.wet = wet};
        for (std::size_t i = 0; i < made.meshes.size(); ++i) made.meshes[i] = pack({&made.posed.mesh[i],1});
        made.posed.mesh = {};
        return made;
    }

    void updatePlanes(const Game& game, V3 eye, const Airfield::Flight& player, std::optional<View> planeView,float daylight) {
        const std::size_t flights=game.airfield.flights.size();
        planes.resize(flights+Blimps);
        planesReady=true;
        if (instruments && planeView!=View::Cockpit) instruments->SetVisibility(false);
        bool uploaded=false;
        const auto selection=std::pair{player.craft,player.livery};
        // Keep one hangar job in flight and skip any selections passed over while it ran.
        if (playerPlane.next>=0 && (!planeView || playerPlane.baking!=selection) && playerPlane.bake.IsReady()) {
            playerPlane.bake={};
            playerPlane.next=-1;
        }
        const auto draw=[&](PlaneComponents& plane,const Airfield::Flight* flight,int hull,bool company=false) {
            const bool local = &plane == &playerPlane;
            const double late=local || company ? 0. : game.accumulator-FixedDt;
            const auto wears=flight ? std::pair{flight->craft,flight->livery} : std::pair<skyport::Craft,int>{};
            if (company && plane.next>=0 && plane.baking!=wears && plane.bake.IsReady()) {
                plane.bake={};
                plane.next=-1;
            }
            const Frame frame=flight ? flight->frame(late) : blimpFrame(hull,game.airfield.time+late);
            const float range=len(frame.origin-eye)*(quality==Quality::High ? 1.f : 1.5f);
            // A tenth of slack on the way out keeps a plane near a boundary from flickering between levels.
            const auto level=[&](float near,float far) { return range<near ? 0 : range<far ? 1 : 2; };
            int wanted=local ? 0 : level(flight ? 260.f : 340.f,1100.f);
            if (plane.detail>=0 && wanted>plane.detail) wanted=std::max(plane.detail,level(flight ? 290.f : 380.f,1220.f));
            if (plane.next<0 && (wanted!=plane.detail || plane.mounted!=wears)) {
                plane.baking=wears;
                plane.next=wanted;
                plane.bake=build([plan=flight ? *flight : Airfield::Flight{},airship=!flight,hull,wanted,local] {
                    Aircraft fresh=airship ? blimp(hull,wanted) : aircraft(plan.craft,plan.livery,wanted);
                    std::vector<PackedMesh> meshes{pack({&fresh.body,1})};
                    for (auto& leg : fresh.legs) { meshes.push_back(pack({&leg.mesh,1})); leg.mesh={}; }
                    for (auto& fan : fresh.fans) { meshes.push_back(pack({&fan.mesh,1})); fan.mesh={}; }
                    for (auto& hinged : fresh.parts) { meshes.push_back(pack({&hinged.mesh,1})); hinged.mesh={}; }
                    for (auto& prop : fresh.props) { meshes.push_back(pack({&prop.mesh,1})); prop.mesh={}; }
                    if (local) {
                        const Mesh cockpit=planeCockpit(plan.craft,plan.livery);
                        meshes.push_back(pack({&cockpit,1}));
                    }
                    return std::pair{std::move(fresh),std::move(meshes)};
                },local ? EQueuedWorkPriority::High : EQueuedWorkPriority::Normal);
            }
            if (plane.next>=0 && !uploaded && plane.baking==wears && plane.bake.IsReady()) {
                auto [fresh,meshes]=plane.bake.Consume();
                while (plane.parts.size()<meshes.size()) plane.parts.push_back(upload->createBackdrop(true));
                for (std::size_t part=0;part<meshes.size();++part) {
                    upload->set(plane.parts[part],meshes[part]);
                    plane.parts[part]->SetRenderCustomDepth(local);
                    plane.parts[part]->SetCastShadow(plane.next<2 && (!local || part+1<meshes.size()));
                }
                for (std::size_t part=meshes.size();part<plane.parts.size();++part) plane.parts[part]->SetVisibility(false);
                plane.mounted=wears;
                plane.legs=std::move(fresh.legs);
                plane.fans=std::move(fresh.fans);
                plane.hinged=std::move(fresh.parts);
                plane.props=std::move(fresh.props);
                plane.detail=plane.next;
                plane.next=-1;
                uploaded=true;
            }
            // Ducts, control surfaces and propellers, which the pilot sees move as well.
            const auto placeMovable=[&](std::size_t part,bool inside) {
                for (const auto& fan : plane.fans) {
                    const Frame hub=frame.compose(ductFrame(fan,flight->tilt));
                    plane.parts[part]->SetVisibility(true);
                    upload->place(plane.parts[part++],hub);
                    if (local || company) {
                        // In flight the player's blades need the same exposure mask as the duct.
                        const bool maskBlades=local && game.pilot.active && !game.pilot.grounded && !game.paused();
                        rotor({maskBlades ? parts : motion.mesh,hub},fan.radius,std::copysign(1.f,fan.hub.y)*flight->spin);
                    }
                }
                for (const auto& hinged : plane.hinged) {
                    plane.parts[part]->SetVisibility(!inside || hinged.travel.gear==0); // The visor of the Concorde would fill the windscreen.
                    upload->place(plane.parts[part++],frame.compose(partFrame(hinged,*flight)));
                }
                const bool rotating=flight && skyport::rotorcraft(flight->craft) && !inside && flight->power>.08f && range<230.f;
                const V3 light=rotating ? airLight(*city,frame.origin,daylight) : V3{};
                for (const auto& prop : plane.props) {
                    plane.parts[part]->SetVisibility(!prop.blurAtSpeed || propPower(*flight)<.2f);
                    const Frame hub=frame.compose(propFrame(prop,flight->spin));
                    upload->place(plane.parts[part++],hub);
                    if (rotating && range<prop.radius*130) rotorBlur({motion.mesh,hub},prop,flight->power,light);
                }
            };
            if (local) {
                const bool matches=plane.detail>=0 && plane.mounted==wears;
                const std::size_t cockpit=1+plane.legs.size()+plane.fans.size()+plane.hinged.size()+plane.props.size();
                if (!matches || planeView!=View::Chase) {
                    const bool inside=matches && planeView==View::Cockpit;
                    for (std::size_t i=0;i<plane.parts.size();++i) plane.parts[i]->SetVisibility(inside && i==cockpit);
                    if (matches) flightLights(motion.mesh,motion.lights,*city,*flight,frame,eye,game.seconds,false);
                    if (instruments) instruments->SetVisibility(inside);
                    if (inside) {
                        upload->place(plane.parts[cockpit],frame);
                        // Work in the cockpit's own frame, even miles offshore.
                        if (!instruments) {
                            instruments=upload->create(false);
                            instruments->SetRenderCustomDepth(true);
                        }
                        readouts.vertices.clear();
                        readouts.indices.clear();
                        planeInstruments(readouts,*flight,game.pilot);
                        upload->set(instruments,readouts);
                        upload->place(instruments,frame);
                        if (!skyport::rotorcraft(flight->craft)) placeMovable(1+plane.legs.size(),true);
                    }
                    return;
                }
                plane.parts[cockpit]->SetVisibility(false);
            } else if (company) {
                if (plane.mounted!=wears) for (auto* part : plane.parts) part->SetVisibility(false);
                if (plane.mounted!=wears) return;
            } else if (plane.detail<0 || (plane.next==0 && plane.detail>0 && !game.room.together())) planesReady=false;
            if (plane.detail<0) return;
            std::size_t part=0;
            plane.parts[part]->SetVisibility(true);
            upload->place(plane.parts[part++],frame);
            for (const auto& leg : plane.legs) {
                plane.parts[part]->SetVisibility(flight->stow<.995f);
                upload->place(plane.parts[part++],frame.compose(legFrame(leg,flight->stow)));
            }
            placeMovable(part,false);
            if (flight) flightLights(motion.mesh,motion.lights,*city,*flight,frame,eye,game.seconds);
            else blimpLights(motion.mesh,frame,eye,game.seconds);
        };
        if (planeView && !game.pilot.wrecked(*city)) draw(playerPlane,&player,0);
        else if (lastPlaneView) for (auto* part : playerPlane.parts) part->SetVisibility(false);
        lastPlaneView=planeView;
        for (std::size_t i=0;i<friendPlanes.size();++i) {
            const auto& rival=game.race.rivals[i];
            if (i<visibleOpponents && rival.out()==Mode::Plane && !rival.pilot.wrecked(*city)) {
                const auto shown=rival.pilot.shown(sat(float(game.accumulator/FixedDt)));
                draw(friendPlanes[i],&shown,0,true);
            } else for (auto* part : friendPlanes[i].parts) part->SetVisibility(false);
        }
        for (std::size_t i=0;i<flights;++i) draw(planes[i],&game.airfield.flights[i],0);
        for (int hull=0;hull<Blimps;++hull) draw(planes[flights+hull],nullptr,hull);
    }

    void updateBoat(BoatComponents& craft, const Boat* boat, const Game& game, const Frame& eye, float daylight) {
        const bool local=&craft==&playerBoat;
        const auto selection=boat ? std::pair{boat->vessel,boat->livery} : std::pair<Vessel,int>{};
        // One dock job at a time, without any selections passed over while it ran.
        if (craft.waiting && (!boat || craft.baking!=selection) && craft.bake.IsReady()) {
            craft.bake={};
            craft.waiting=false;
        }
        const float range=local || !boat ? 0.f : len(boat->p-eye.origin)*(quality==Quality::High ? 1.f : 1.5f);
        const auto level=[&](float slack) { return range<slack*110 ? 0 : range<slack*450 ? 1 : 2; };
        const int wanted=craft.ready ? std::clamp(craft.detail,level(1.1f),level(1)) : level(1);
        if (boat && !craft.waiting && (!craft.ready || craft.mounted!=selection || craft.detail!=wanted || craft.bent!=boat->damage.revision)) {
            craft.baking=selection;
            craft.next=wanted;
            craft.bending=boat->damage.revision;
            craft.waiting=true;
            craft.bake=build([selection,wanted,damage=boat->damage,local] {
                Watercraft fresh=watercraft(selection.first,selection.second,wanted);
                if (local) addHelmBody(fresh,selection.first);
                deform(fresh.body,hullOf(selection.first),damage);
                std::vector<PackedMesh> meshes{pack({&fresh.body,1})};
                for (auto& part : fresh.parts) { meshes.push_back(pack({&part.mesh,1})); part.mesh={}; }
                return std::pair{std::move(fresh),std::move(meshes)};
            },local ? EQueuedWorkPriority::High : EQueuedWorkPriority::Normal);
        }
        if (boat && craft.waiting && craft.baking==selection && craft.bake.IsReady()) {
            auto [fresh,meshes]=craft.bake.Consume();
            while (craft.parts.size()<meshes.size()) craft.parts.push_back(upload->createBackdrop(true));
            for (std::size_t i=0;i<meshes.size();++i) {
                upload->set(craft.parts[i],meshes[i]);
                craft.parts[i]->SetRenderCustomDepth(local);
                craft.parts[i]->SetCastShadow(craft.next<2);
            }
            craft.moves=std::move(fresh.parts);
            craft.mounted=selection;
            craft.detail=craft.next;
            craft.bent=craft.bending;
            craft.ready=true;
            craft.waiting=false;
        }
        const bool seen=boat && craft.ready && craft.mounted==selection;
        // Looking back moves the camera outside, where the whole skipper is visible.
        const bool helm=local && game.lastView==View::Cockpit && !game.filtered.lookBack &&
                        !game.tripod && !game.gridView() && !game.photoView() && game.screen!=Screen::Garage && !game.setup();
        for (std::size_t i=0;i<craft.parts.size();++i) {
            bool draw=seen && i<=craft.moves.size();
            if (draw && i>0) {
                const auto how=craft.moves[i-1].how;
                if (how==Watercraft::Moves::Crew) draw=!helm;
                if (how==Watercraft::Moves::CrewBody) draw=helm;
            }
            craft.parts[i]->SetVisibility(draw);
        }
        if (!seen) return;
        const Frame frame=boat->frame();
        upload->place(craft.parts[0],frame);
        for (std::size_t i=0;i<craft.moves.size();++i)
            upload->place(craft.parts[i+1],frame.compose(partFrame(craft.moves[i],*boat,game.seconds,helm)));
        boatLights(motion.mesh,motion.lights,*boat,eye,game.seconds,1-daylight);
        if (boat->damage.heat>0) {
            const Hull& hull=hullOf(boat->vessel);
            Spec shape;
            shape.length=hull.bow+hull.stern;
            shape.width=2*hull.halfBeam;
            shape.height=std::min(hull.height,1.3f*hull.halfBeam+.5f);
            engineFire({motion.mesh},*city,shape,boat->damage,frame,boat->velocity,boat->spin.z,eye,game.seconds,quality==Quality::High,false,daylight);
        }
    }

    // Non-contact races can put a long yacht between the camera and the helm.
    // Measure the gap along the view and the keel, so a narrow pass stays solid.
    void fadeClose(BoatComponents& slot,const Boat& rival,const Boat& own,V3 lens,bool racing) {
        if (!racing && !slot.thin) return;
        float gone=0;
        if (racing) {
            const auto& hull=hullOf(own.vessel);
            const float length=hull.bow+hull.stern;
            const V3 size{length,2*hull.halfBeam,std::min(hull.height,.4f*length)};
            Frame otherHull=rival.frame();
            otherHull.origin+=otherHull.x*(.5f*(hull.bow-hull.stern));
            const Frame player=own.frame();
            const V3 helm=player.origin+player.z*(.48f*size.z);
            const float distance=apart(otherHull,size,lens);
            float gap=distance;
            for (int i=0;i<=12;++i) {
                const float t=float(i)/12;
                gap=std::min(gap,apart(otherHull,size,lerp(lens,helm,t)));
                gap=std::min(gap,apart(otherHull,size,helm+player.x*lerp(-hull.stern,hull.bow,t)));
            }
            const float margin=std::max(.6f,hull.halfBeam);
            gone=std::max(1-smooth(0,margin,distance),.84f*(1-smooth(0,1.25f*margin,gap)));
        }
        const bool thin=gone>.001f;
        if (thin || slot.thin) for (auto* part:slot.parts) upload->fade(part,thin,gone);
        slot.thin=thin;
    }

    void updateBoats(const Game& game, const Frame& eye, float daylight) {
        const Boat own=game.showBoat() ? game.visibleBoat() : Boat{};
        updateBoat(playerBoat,game.showBoat() ? &own : nullptr,game,eye,daylight);
        for (std::size_t i=0;i<friendBoats.size();++i) {
            const auto& rival=game.race.rivals[i];
            const bool out=i<visibleOpponents && rival.out()==Mode::Boat;
            if (!out && friendBoats[i].parts.empty()) continue;
            const Boat boat=out ? rival.skipper.shown(sat(float(game.accumulator/FixedDt))) : Boat{};
            updateBoat(friendBoats[i],out ? &boat : nullptr,game,eye,daylight);
            const bool racing=out && game.race.active && game.race.craft && !game.race.tag() && game.skipper.active;
            fadeClose(friendBoats[i],boat,own,eye.origin,racing);
        }
    }

    // They come and go on the cut to and from the grid, so that nobody sees it.
    void updateBarricades(const Game& game) {
        const Course* course = game.race.fenced(*city);
        if (course == fenced) return;
        fenced = course;
        std::unordered_map<int,std::vector<Footprint>> blocks;
        if (course) for (const auto& [key,pieces] : course->barricades) for (const Footprint& piece : pieces)
            blocks[cellKey(cellCoord(piece.base.x*.25f),cellCoord(piece.base.y*.25f))].push_back(piece);
        std::vector<TFuture<PackedMesh>> meshes;
        for (auto& [key,pieces] : blocks) meshes.push_back(build([map = city, block = std::move(pieces)] {
            Mesh mesh;
            barricadeGeometry(mesh,*map,block);
            return pack({&mesh,1},block.front().base);
        }));
        while (barricades.size() < meshes.size()) barricades.push_back(upload->createBackdrop(quality == Quality::High));
        for (std::size_t i = 0; i < barricades.size(); ++i)
            upload->set(barricades[i],i < meshes.size() ? meshes[i].Consume() : nullptr);
    }

    // Each street car owns its parts for as long as it is drawn, near or far, in a race as well.
    auto updatePassing(std::span<std::pair<const TrafficCar*,Frame>> cars, const Traffic& traffic, V3 driver, const Frame& eye, const Sight& sight, bool cut, double time) {
        const bool high = quality == Quality::High;
        std::unordered_map<int,StreetCar*> known;
        for (auto& slot : passing) if (slot.id && !known.emplace(slot.id,&slot).second) slot.retire(); // Two of one number would leave this one standing.
        std::array<StreetCar*,Traffic::Capacity> slots{};
        std::vector<std::pair<float,std::size_t>> order; // The nearest first, whatever there is to do.
        int waiting = 0, building = 0;
        for (std::size_t i=0; i<cars.size(); ++i) {
            order.push_back({len(cars[i].first->p-driver),i});
            if (const auto it = known.find(cars[i].first->id); it != known.end() && it->second->is(*cars[i].first)) {
                slots[i] = it->second;
                known.erase(it);
                building += slots[i]->look.IsValid() && !slots[i]->look.IsReady();
            }
            waiting += !slots[i] || !slots[i]->ready;
        }
        std::ranges::sort(order);
        cut |= std::ranges::none_of(slots,[](const StreetCar* slot) { return slot; });
        // One that the lens is inside of is not drawn, but it may be back in the next picture.
        for (const TrafficCar& car : traffic.cars) if (len2(car.p-eye.origin) < 8*8)
            if (const auto it = known.find(car.id); it != known.end() && it->second->is(car)) {
                it->second->hide();
                known.erase(it);
            }
        for (const auto& [id,slot] : known) slot->retire();
        // Keep the rolling wheels on both presets while their spokes resolve, and the same car until its
        // trim gets finer than a pixel: plainer any sooner pops, any later flickers. A tenth of slack
        // on the way out keeps a car near a boundary from changing back and forth.
        const auto level = [&](float far, float slack) {
            return far < slack*(high ? 46.f : 21.f) ? 0 : far < slack*(high ? 130.f : 85.f) ? 1 : far < slack*500.f ? 2 : 3;
        };
        const auto make = [](const TrafficCar& like, int detail) {
            StreetCar::Look result;
            result.detail = detail;
            Mesh shell;
            trafficBody(shell,result.off,like,detail);
            result.shell = pack({&shell,1});
            return result;
        };
        const auto dress = [&](StreetCar& slot, const TrafficCar& car, const StreetCar::Look& made) {
            upload->set(slot.shell,made.shell);
            slot.full = true;
            shedPieces(slot.shed,made.off,car.damage);
            slot.detail = made.detail;
        };
        // New ones grow out of the horizon or come up where nobody looks. Only after a cut can one stand in the picture already.
        // Then the nearest are made at once and the others in the next few frames.
        constexpr int Share = 4, Most = 4*Share, Jobs = 2*Most; // Of each kind of work in one frame, the same after a cut, and on the builders.
        const int share = std::clamp(waiting,Share,Most);
        passingReady = true;
        std::vector<std::size_t> sudden;
        std::array<bool,Traffic::Capacity> begun{};
        auto spot = passing.begin();
        int grown = 0;
        for (const auto& [far,i] : order) {
            const TrafficCar& car = *cars[i].first;
            if (!slots[i]) {
                const bool now = cut && int(sudden.size()) < Most && far < Traffic::Horizon-40 && sight.sees(car.p+Up*.85f,3.f);
                spot = std::find_if(spot,passing.end(),[](const auto& slot) { return !slot.id; });
                if (spot == passing.end()) break;
                // Parts stay for the next car.
                if (!spot->shell) {
                    if (!now && ++grown > share) {
                        passingReady = false;
                        continue;
                    }
                    spot->shell = upload->createBackdrop(false);
                    spot->lamps = upload->createBackdrop(false);
                }
                slots[i] = &*spot;
                slots[i]->id = car.id;
                slots[i]->style = car.style;
                slots[i]->color = car.color;
                slots[i]->ready = false;
                slots[i]->shed.made = {};
                if (now) {
                    sudden.push_back(i);
                    begun[i] = true;
                    continue;
                }
            }
            // Another distance or a hit makes the body anew. Until that is done the car stays as it is.
            StreetCar& slot = *slots[i];
            const int detail = slot.ready ? std::clamp(slot.detail,level(far,1.1f),level(far,1)) : level(far,1);
            if (slot.look.IsValid() || (slot.ready && slot.bent == car.damage.revision && slot.detail == detail)) continue;
            if (building++ < Jobs) {
                slot.bent = car.damage.revision;
                slot.look = build([like = car,detail,make] { return make(like,detail); },EQueuedWorkPriority::High);
            } else passingReady = false;
        }
        std::vector<StreetCar::Look> looks(sudden.size());
        ParallelFor(int32(sudden.size()),[&](int32 k) {
            const TrafficCar& car = *cars[sudden[k]].first;
            looks[k] = make(car,level(len(car.p-driver),1));
        });
        for (std::size_t k=0; k<sudden.size(); ++k) {
            slots[sudden[k]]->bent = cars[sudden[k]].first->damage.revision;
            dress(*slots[sudden[k]],*cars[sudden[k]].first,looks[k]);
        }
        int bodies = 0, faded = 0;
        for (const auto& [far,i] : order) {
            if (!slots[i]) continue;
            const auto& [seen,frame] = cars[i];
            const TrafficCar& car = *seen;
            StreetCar& slot = *slots[i];
            bool fresh = begun[i];
            if (bodies < share && slot.look.IsValid() && slot.look.IsReady()) {
                fresh = !slot.ready;
                dress(slot,car,slot.look.Get());
                slot.look = TFuture<StreetCar::Look>();
                ++bodies;
                passingReady = false; // It may have been hit again or come nearer meanwhile.
            }
            passingReady &= !slot.look.IsValid();
            slot.ready |= fresh;
            if (!slot.ready) continue;
            slot.shell->SetCastShadow(high && slot.detail < 2); // Shadows end at 100 m.
            const bool struck = slot.revision != car.damage.revision;
            const bool rolling = slot.detail == 0;
            const float signal = trafficSignal(car,time);
            const float spread = std::round(16*smooth(high ? 160.f : 90.f,high ? 510.f : 350.f,far))/16;
            const bool fades = slot.spread != spread;
            if (fresh || struck || slot.braking != car.braking || slot.signal != signal || (fades && faded++ < Share)) {
                Mesh lamps;
                trafficLamps(lamps,car,time,spread);
                upload->set(slot.lamps,pack({&lamps,1}));
                slot.spread = spread;
            } else passingReady &= !fades;
            std::array<Frame,4> axles;
            if (rolling || struck) axles = trafficWheelFrames(car,frame);
            const bool burnt = car.damage.exploded();
            for (int k=0; k<4; ++k) {
                const bool flat = car.flatAtMount(k);
                const int part = Damage::Corner+TrafficCar::corner(k);
                const bool off = car.damage.detached(part), show = off ? car.damage.lying(part) : rolling;
                auto*& tire = slot.tires[k];
                if (show && !tire) {
                    tire = upload->createBackdrop(high);
                    tire->SetRenderCustomDepth(true);
                }
                if (show && (fresh || slot.shown[k] != show || slot.flat[k] != flat || slot.burnt != burnt)) {
                    PackedMesh& shared = streetTires[{car.body(),flat}];
                    if (!shared) shared = pack({&trafficWheel(car,flat),1});
                    if (burnt) {
                        Mesh wheel = trafficWheel(car,flat);
                        soot(wheel);
                        upload->set(tire,pack({&wheel,1}));
                    } else upload->set(tire,shared);
                }
                if (show) tire->SetCastShadow(high);
                slot.flat[k] = flat;
                slot.shown[k] = show;
                if (show) upload->place(tire,off ? car.damage.panel(car.chassis(),part) : axles[k],fresh);
                if (tire) tire->SetVisibility(show);
            }
            slot.burnt = burnt;
            slot.revision = car.damage.revision;
            slot.braking = car.braking;
            slot.signal = signal;
            placePieces(slot.shed,car.damage,car.chassis(),true,fresh);
            for (auto* part : {slot.shell,slot.lamps}) {
                upload->place(part,frame,fresh);
                part->SetVisibility(true);
            }
            fadeClose(slot,frame,{2*car.halfLength(),2*car.halfWidth(),car.height()},eye.origin);
        }
        // Keep the original order for equal-distance lights. A car changing detail keeps its existing body.
        passingDressed = true;
        std::size_t drawn = 0;
        for (std::size_t i=0; i<cars.size(); ++i) {
            if (!slots[i] || !slots[i]->ready) {
                if (len2(cars[i].first->p-driver) < 160*160) passingDressed = false;
                continue;
            }
            if (drawn != i) cars[drawn] = cars[i];
            ++drawn;
        }
        // Whoever is gone gives its buffers back, a few at a time.
        int freed = 0;
        for (auto& slot : passing) if (!slot.id && slot.full && freed++ < Share) {
            for (auto* part : {slot.shell,slot.lamps}) upload->set(part,PackedMesh());
            slot.full = false;
        }
        return cars.first(drawn);
    }

    void invalidateMirrors() {
        rear.invalidate(cabin);
        for (int i=0;i<2;++i) sideCameras[i].invalidate(mirrors[i]);
    }

    bool placeMirrors(const Vehicle& car,bool cockpit) {
        if (!cockpit) {
            for (auto* screen : mirrors) if (screen) screen->SetVisibility(false);
            return false;
        }
        bool flank = false;
        for (int i = 0; i < 2; ++i) {
            const int side = 2*i-1;
            const bool intact = !car.damage.mirrorBroken(spec(model),side);
            auto*& screen = mirrors[i];
            if (mirrorIntact[i]!=intact) {
                if (!screen) {
                    screen = upload->create(false);
                    screen->SetRenderCustomDepth(true);
                    screen->SetHiddenInSceneCapture(true);
                }
                upload->set(screen,sideMirror(model,finish,side,intact));
                // The default display samples a billboard atlas until its first capture.
                sideCameras[i].invalidate(screen);
                mirrorIntact[i]=intact;
            }
            // A broken wing may still have a monitor frame in the dashboard.
            screen->SetVisibility(screen->GetNumSections()>0);
            if (screen->IsVisible()) upload->place(screen,car.body());
            flank |= intact;
        }
        return flank;
    }

    void updateMirrors(const Game& game,const Vehicle& car,const Lens& lens) {
        const bool cockpit = cabin->IsVisible();
        const bool rehearse = !ready() && game.shown()==Mode::Road;
        if (!warmed || spec(model).bike || (!cockpit && !rehearse)) {
            invalidateMirrors();
            return;
        }
        constexpr int32 slot = int32(Surface::Display);
        // UpdateLens holds the horizontal field on narrow windows, exposing more above and below the dash.
        const float wide = driverCamera ? std::tan(radians(.5f*driverCamera->FieldOfView)) : std::tan(radians(.5f*lens.fov))*game.aspect;
        const float aspect = driverCamera ? driverCamera->AspectRatio : game.aspect;
        const Sight view{{pose(lens.p,lens.yaw,lens.pitch,lens.roll),wide,wide/aspect,10.f}};
        const auto visibleGlass = [&](UProceduralMeshComponent* screen,bool warmup=false) {
            if (!screen || (!warmup && !screen->IsVisible())) return false;
            const auto* glass=screen->GetProcMeshSection(slot);
            if (!glass || glass->ProcIndexBuffer.IsEmpty()) return false;
            const FBox& box = glass->SectionLocalBox;
            const FVector local = box.GetCenter()*.01;
            const V3 at = car.body().point({float(local.X),float(local.Y),float(local.Z)});
            const float margin = float(box.GetExtent().Size())*.01f+.12f;
            return warmup || view.sees(at,margin);
        };
        if (!visibleGlass(cabin,rehearse)) rear.invalidate(cabin);
        else if (rear.due(game.seconds)) rear.capture(cabin,body,car,quality,game.seconds,0);
        if (!cockpit) {
            for (int i=0;i<2;++i) sideCameras[i].invalidate(mirrors[i]);
            return;
        }

        // Pad the glass bounds so a quick glance starts the feed just before it enters the frame.
        int draw = -1;
        for (int i : {nextSide,1-nextSide}) {
            auto* screen = mirrors[i];
            if (!mirrorIntact[i].value_or(false) || !visibleGlass(screen)) sideCameras[i].invalidate(screen);
            else if (draw < 0 && sideCameras[i].due(game.seconds)) draw = i;
        }
        // At most one side per frame, even on a cut with both mirrors in view.
        if (draw >= 0) {
            sideCameras[draw].capture(mirrors[draw],body,car,quality,game.seconds,2*draw-1);
            nextSide = 1-draw;
        }
    }

    void updateVehicle(const Game& game, const Vehicle& car, const Lens& lens, bool qualityChanged) {
        const bool showPlane = game.showPlane(), showBoat = game.showBoat(), away = showPlane || showBoat;
        const bool showCar = !away && !lens.hideCar;
        const bool interior = showCar && game.cockpitView();
        const bool exterior = showCar && !interior && car.wreck.drawn();
        const bool fromSaddle = interior && spec(car.model).bike;
        const bool changed = !body || car.model != model || game.finish() != finish;
        const bool newShape = changed || car.damage.revision != damageRevision;
        if (changed || qualityChanged) invalidateMirrors();
        if (changed) {
            model = car.model;
            finish = game.finish();
            FleetMesh fleet = vehicleMesh(model,finish);
            if (!body) {
                body = upload->create(true);
                cabin = upload->create(false);
                moving = upload->create(false);
                hardware = upload->create(true);
                for (auto* part:{body,cabin,hardware}) part->SetRenderCustomDepth(true);
                cabin->SetHiddenInSceneCapture(true);
                hardware->SetHiddenInSceneCapture(true);
            }
            undamaged = std::make_shared<const Mesh>(std::move(fleet.body));
            rider = std::move(fleet.rider);
            if (spec(model).bike) {
                if (!seated) seated = upload->create(true);
                mountRider(thrown,riderParts(model,finish));
                seated->SetRenderCustomDepth(true);
                for (auto* limb:thrown) limb->SetRenderCustomDepth(true);
            }
            wreck = {};
            shed.made = {};
            openBay = {};
            blown.fill(255);
            upload->set(cabin, fleet.cockpit);
            rear.invalidate(cabin);
            openCabin = false;
            mirrorIntact = {};
            if (!spec(model).bike) {
                const auto meshes = cabinControls(model,finish);
                for (std::size_t i = 0; i < controls.size(); ++i) {
                    if (!controls[i]) controls[i] = upload->create(false);
                    controls[i]->SetRenderCustomDepth(true);
                    controls[i]->SetHiddenInSceneCapture(true);
                    upload->set(controls[i],meshes[i]);
                }
            }
            if (spec(model).bike) for (int i : {1,3})
                for (auto* part : {wheels[i],rings[i],spokes[i],smears[i]}) if (part) upload->set(part,{});
        }
        // Browsing the garage should build each model once. Prepare the open
        // hood on departure, or immediately when previewing an existing wreck.
        if (!openBay.IsValid() && (car.damage.open() || (!game.previewing() && !spec(model).bike))) {
            openBay = build([id = model,paint = finish] {
                std::pair<Mesh,Mesh> bay;
                bay.first = vehicleMesh(id,paint,&bay.second).body;
                return bay;
            },EQueuedWorkPriority::High).Share(); // The wreck job waits for this one.
        }
        if (newShape) {
            damageRevision = car.damage.revision;
            const Spec& vehicle = spec(model);
            if (!damageRevision) {
                shed.made={};
                wreck={};
                upload->set(body,*undamaged);
            }
            for (int i=0; i<4; i+=vehicle.bike ? 2 : 1) {
                const uint8 state=uint8(car.damage.failed(i))+2*uint8(car.damage.exploded());
                if (blown[i]==state) continue;
                blown[i]=state;
                Mesh tire,ring,web;
                wheel({tire},vehicle,i<2,i%2==0,car.damage.failed(i),&ring,&web);
                if (car.damage.exploded()) for (Mesh* part:{&tire,&ring,&web}) soot(*part);
                const Smear smear=smeared(web);
                smearCover[i]=smear.cover;
                mountRing(rings[i],ring);
                mountRing(wheels[i],tire,true);
                mountRing(spokes[i],web,true);
                mountRing(smears[i],smear.mesh);
            }
        }
        // Each hit bends a fresh skin on a builder, a few milliseconds late instead of a longer frame.
        const bool bent = wreck.IsValid() && wreck.IsReady();
        if (bent) {
            upload->set(body,wreck.Get().shell);
            shedPieces(shed,wreck.Get().off,car.damage);
            if (car.damage.open() && !wreck.Get().cockpit.empty()) {
                upload->set(cabin,wreck.Get().cockpit);
                rear.invalidate(cabin);
                openCabin=true;
            }
            wreck={};
        }
        if (openCabin && !car.damage.open()) {
            Mesh fixed;
            Spec shape = spec(model);
            shape.color = paintColor(model,finish);
            night::cabin({fixed},shape);
            upload->set(cabin,fixed);
            rear.invalidate(cabin);
            openCabin=false;
        }
        if (interior && (bent || newShape) && game.seconds == lastSeconds)
            for (int i=0;i<2;++i) sideCameras[i].invalidate(mirrors[i]);
        if (damageRevision && !wreck.IsValid() && (newShape || bentRevision != damageRevision)) {
            bentRevision=damageRevision;
            wreck=build([clean=undamaged,bay=openBay,id=model,paint=finish,damage=car.damage] {
                Wreck result;
                result.shell = damage.open() ? bay.Get().first : *clean;
                if (damage.open()) result.off[Damage::Hood] = bay.Get().second;
                deform(result.shell,spec(id),damage,nullptr,&result.off);
                if (damage.open() && !spec(id).bike) {
                    Spec shape = spec(id);
                    shape.color = paintColor(id,paint);
                    night::cabin({result.cockpit},shape,true);
                    if (!damage.detached()) result.cockpit.append(result.off[Damage::Hood]);
                }
                return result;
            },EQueuedWorkPriority::High);
        }
        placePieces(shed,car.damage,spec(model),showCar);
        if (newShape || bent || qualityChanged) {
            reflection.bind(body,model);
            auto* const paint=body->GetMaterial(int32(Surface::Paint));
            if (seated) upload->set(seated,rider,{},paint);
            for (auto* part:thrown) if (part) part->SetMaterial(int32(Surface::Paint),paint);
        }
        const bool cabinChanged = cabin->IsVisible() != interior;
        const bool flank = placeMirrors(car,interior && !spec(model).bike);
        // The side feeds share the damaged shell. Keep it out of the driver's view.
        body->SetVisibleInSceneCaptureOnly(flank);
        body->SetVisibility(exterior || fromSaddle || flank);
        if (body->IsVisible()) upload->place(body,car.body());
        cabin->SetVisibility(interior);
        if (interior) upload->place(cabin,car.body());
        // Keep the controls as rigid parts. Their previous transforms supply
        // the motion vectors used by temporal antialiasing and motion blur.
        if (controls.front()) {
            const bool visibleControls = interior && !spec(model).bike;
            const auto poses = visibleControls ? cabinControlFrames(car) : std::array<Frame,CabinControlCount>{};
            for (std::size_t i = 0; i < controls.size(); ++i) {
                if (visibleControls) upload->place(controls[i],poses[i]);
                controls[i]->SetVisibility(visibleControls);
            }
        }
        body->SetCustomPrimitiveDataFloat(1,tailLevel(car,game.daylight()<.5f));
        placeRider(thrown,car,car.rider.off() ? showCar : exterior,fromSaddle && !car.rider.off());
        if (seated) {
            seated->SetVisibility(exterior && !car.rider.loose());
            upload->place(seated,car.body());
        }
        for (int i = 0; i < 4; ++i) {
            if (!wheels[i]) continue;
            const bool show = (exterior || fromSaddle) && (!spec(model).bike || i % 2 == 0);
            const int part = Damage::Corner+i;
            const bool there = car.damage.detached(part) ? showCar && car.damage.lying(part) : show;
            wheels[i]->SetVisibility(there);
            if (there) upload->place(wheels[i], wheelFrame(car,i));
            // At 60 pictures a second ten spokes seem to stand still at 30 mph. An eye sees them run together long before.
            const float blur = car.damage.detached(part) ? 0.f : smooth(9.f,24.f,std::abs(car.wheels[i].omega));
            if (spokes[i]) {
                spokes[i]->SetVisibility(there);
                if (there) upload->place(spokes[i],wheelFrame(car,i));
                upload->fade(spokes[i],blur>0,blur);
            }
            if (smears[i]) {
                smears[i]->SetVisibility(there && blur>0);
                // It turns before the eye only where the car stands. The picture before would not fit a turning one, and it would show as grain.
                const bool still = len2(car.velocity)<1;
                if (there && blur>0) upload->place(smears[i],still ? wheelFrame(car,i) : wheelCarrier(car,i),still);
                // Its holes would show as a pattern against the smoke of a burnout, so there it is a whole disc.
                upload->fade(smears[i],true,1-blur*lerp(1.f,smearCover[i],smooth(1.f,5.f,len(car.velocity))));
            }
            if (rings[i]) {
                rings[i]->SetVisibility(there);
                if (there) upload->place(rings[i],car.damage.detached(part) ? wheelFrame(car,i) : wheelCarrier(car,i));
            }
        }

        const double sampleTime = game.seconds + (game.frozen() ? FixedDt : game.accumulator);
        // Hangar selections, camera changes and completed bakes can all arrive with time stopped.
        const auto player = showPlane ? game.visiblePlane() : Airfield::Flight{};
        std::optional<View> planeView;
        if (showPlane) {
            if (!lens.hideCar) planeView=View::Chase;
            else if (game.lastView==View::Cockpit && !game.previewing()) planeView=View::Cockpit;
            else planeView=View::Nose;
        }
        const bool planeChanged = planeView!=lastPlaneView || (showPlane &&
            (playerPlane.next>=0 || playerPlane.detail<0 || playerPlane.mounted!=std::pair{player.craft,player.livery}));
        const bool raining = game.weather.rain > .001f;
        const float daylight = game.daylight();
        const auto opponents = game.screen == Screen::Garage ? 0 : game.race.opponents();
        const bool boatChanged = showBoat ? playerBoat.waiting || !playerBoat.ready || playerBoat.mounted!=std::pair{game.visibleBoat().vessel,game.visibleBoat().livery}
                                          : !playerBoat.parts.empty() && playerBoat.parts[0]->IsVisible();
        const bool viewChanged = cabinChanged || opponents != visibleOpponents || planeChanged || boatChanged || ((away || raining || game.photoView()) &&
            (len2(lens.p - lastLens.p) != 0.f || lens.yaw != lastLens.yaw || lens.pitch != lastLens.pitch ||
             lens.roll != lastLens.roll || lens.fov != lastLens.fov));
        if (gridReady && planesReady && passingReady && walkers[0] && !dressing.IsValid() && onGrid==(game.race.opponents()>0 && !(game.race.active && game.race.craft)) && !newShape && !bent && !qualityChanged && !viewChanged && lastTime == sampleTime
            && game.weather.rain == lastWeather.rain && game.weather.wet == lastWeather.wet && daylight == lastDaylight
            && lastExterior == exterior && len2(focus - car.p) == 0.f) return;
        visibleOpponents = opponents;
        motion.mesh.vertices.clear();
        motion.mesh.indices.clear();
        motion.lights.clear();
        parts.vertices.clear();
        parts.indices.clear();
        std::array<std::pair<const TrafficCar*,Frame>,Traffic::Capacity> cars{};
        const Frame eye = pose(lens.p,lens.yaw,lens.pitch,lens.roll);
        const int detail = quality == Quality::High ? 0 : 1;
        const Traffic traffic = game.visibleTraffic();
        met.seen.clear();
        met.homes.clear();
        chasing=game.lastView==View::Chase && !game.photoView();
        const auto placed = streetTraffic(*city,traffic,car.p,eye,cars);
        const auto drawn = updatePassing({cars.data(),placed},traffic,car.p,eye,game.sight(),len2(lens.p-lastLens.p)>30*30,game.seconds);
        movingScene(motion,parts,*city,game.sea,car,traffic,game.seconds,interior,
                    detail,finish,eye,drawn,game.weather.wet,daylight,away,game.people,met,
                    game.frozen() ? 0.f : float(game.accumulator-FixedDt));
        for (std::size_t i=0;i<visibleOpponents;++i)
            if (!game.race.craft && game.race.rivals[i].here && game.race.rivals[i].car.waterTime>=0)
                roadMist(motion.mesh,*city,game.visibleRival(int(i)),game.seconds,detail,&eye,daylight); // Its splash.
        updateGrid(game,eye.origin,qualityChanged);
        for (std::size_t i=0;i<visibleOpponents;++i)
            if (const auto& rival=game.race.rivals[i]; rival.here && !game.race.craft) {
                Vehicle shown=game.visibleRival(int(i));
                const Spec& kind=spec(shown.model);
                const float d2=len2(shown.p-eye.origin);
                if (shown.wreck.drawn()) {
                    if (d2 < 95.f*95.f)
                        contactPatch({motion.mesh,pose(shown.p,shown.yaw)},*city,kind.length,kind.width,&shown);
                    glare({motion.mesh},*city,kind,shown.damage,shown.body(),eye,shown.road,shown.braking,1-daylight,game.weather.wet);
                    nitroJet(motion,shown,eye,game.seconds);
                    if (shown.waterTime < 0 && shown.scrapeSpeed > 7.f && d2 < 95.f*95.f)
                        metalContact({motion.mesh},shown,eye,game.seconds,detail==0 && d2 < 26.f*26.f);
                }
                // roomStep ends the observation when a friend leaves this street.
                // Also wait until the corresponding body is actually visible.
                const bool burning=shown.damage.onFire() && shown.damage.fireTicks>0;
                if (rival.person() && (burning || shown.damage.exploded())) {
                    const auto& slot=grid[i];
                    const bool mounted=(slot.shell && slot.shell->IsVisible()) || (slot.bare && slot.bare->IsVisible());
                    if (!mounted || game.paused() || game.race.active || !rival.solid || rival.feed.menu || shown.overboard) {
                        for (auto& burst:shown.damage.bursts) if (burst.explosion) burst={};
                    } else {
                        const double phase=game.seconds+.37*(i+1);
                        if (burning && d2<110.f*110.f && dot(shown.p-eye.origin,eye.x)>-6.f)
                            engineFire({motion.mesh},*city,kind,shown.damage,shown.body(),shown.velocity,shown.yawRate,
                                       eye,phase,detail==0 && d2<26.f*26.f,false,daylight);
                        if (d2<52.f*52.f || !burning) {
                            Lamp fire=fireLight(kind,shown.damage,shown.body(),phase,false);
                            if (burning) fire.power*=smooth(52.f,30.f,std::sqrt(d2));
                            if (fire.power>0) motion.lights.push_back(fire);
                        }
                    }
                }
                crashDebris({motion.mesh},*city,kind,shown.damage,shown.body(),shown.velocity,paintColor(shown.model,rival.finish),eye,game.seconds,detail==0,daylight);
            }
        updateCrowd(game,car,traffic,eye,sampleTime,float(std::clamp(sampleTime-lastTime,0.,.1)));
        updatePlanes(game,eye.origin,player,planeView,daylight);
        updateBoats(game,eye,daylight);
        bay::bayMotion(motion.mesh,game.sea,game.skipper.boat,car.p,game.seconds,detail);
        game.sea.draw(motion.mesh,*city,eye,game.frozen() ? 0. : game.accumulator-FixedDt,detail,daylight,
                      unit(game.sunward())*(smooth(-.02f,.15f,game.solarHeight())*(1-smooth(.42f,.96f,game.weather.cloud))));
        raceGeometry(motion.mesh,game,eye.origin);
        garageDoors(motion.mesh,game,eye.origin);
        if (game.screen!=Screen::Garage) {
            game.drawCraftGates(motion,eye,detail,daylight);
            game.drawGunfire(motion,eye,detail,daylight);
        }
        if (!away) game.drawTireMarks(motion.mesh,detail);
        else if (showPlane && planeView!=View::Nose && game.screen!=Screen::Garage) game.drawPlaneWake(motion,game.pilot,eye,detail,daylight);
        for (std::size_t i=0;i<friendPlanes.size() && i<visibleOpponents;++i)
            if (const auto& rival=game.race.rivals[i]; rival.out()==Mode::Plane && len2(rival.pilot.plane.p-eye.origin)<2500.f*2500.f)
                game.drawPlaneWake(motion,rival.pilot,eye,1,daylight);
        if (showCar && !interior && game.screen != Screen::Garage && !game.setup()) game.drawTireSmoke(motion.mesh,eye,detail,daylight);
        if (game.screen==Screen::Drive && !away && !game.gridView()) airstream(motion.mesh,*city,car,eye,detail,daylight);
        if (raining)
            rainfall(motion.mesh,*city,car,eye,game.seconds,detail,game.weather.rain,daylight);
        // Use the same reflection as the body on active aero and suspension.
        // Traffic and street furniture never inherit the player's environment.
        if (car.damage.revision && exterior) deform(parts,car,true);
        // Duct blades keep the shadow and reflection settings of the moving scenery.
        if (!parts.empty()) {
            hardware->SetCastShadow(!showPlane);
            hardware->SetHiddenInSceneCapture(!showPlane);
        }
        upload->set(hardware,parts,car.p,body->GetMaterial(int32(Surface::Paint)));
        // Almost everything in here stands still, so its origin does too.
        upload->set(moving,motion.mesh);
        lastTime = sampleTime;
        lastLens = lens;
        lastDaylight = daylight;
        lastExterior = exterior;
    }

public:
    StreamedScene(AActor* owner, const Game& game)
        : upload(createUpload(owner)), driverCamera(owner->FindComponentByClass<UCameraComponent>()), city(game.city), quality(game.quality) {
        verify(builders->Create(FMath::Clamp(FPlatformMisc::NumberOfCores()-4,2,12),0,TPri_SlightlyBelowNormal,TEXT("NightspanBuilders")));
        settling = build([city = city] {return MakeUnique<Passersby>(*city);});
        // At most one backdrop per cell. Neither vector can reallocate once
        // the cells and their owners have taken pointers into one another.
        cells.reserve(city->cells.size());
        skyline.reserve(city->cells.size());
        std::unordered_map<int,Backdrop*> blocks;
        for (const auto& pair : city->cells) {
            const Cell& cell = pair.second;
            Backdrop*& block = blocks[cellKey(int(std::floor(cell.x*.25f)),int(std::floor(cell.y*.25f)))];
            if (!block) block = &skyline.emplace_back();
            cells.push_back({&cell,block});
            block->members.push_back(&cells.back());
            // A span owns its fixtures even when the verge crosses into another cell.
            for (const Footprint& f : cell.fixtures)
                if (f.fixture != Fixture::Solid) fixtureOwners.emplace_back(&f,&cells.back());
        }
        std::sort(fixtureOwners.begin(),fixtureOwners.end(),[](const auto& a, const auto& b) {
            return fixtureKey(*a.first) < fixtureKey(*b.first);
        });
        recordHits(game.traffic.broken);
        upload->setRoadWetness(game.weather.wet);
        buildSkyline();
        jobs.reserve(12);
        update(game,false,0.f);
    }

    void update(const Game& game, bool lit, float dt) override {
        const Vehicle car = game.visible();
        const Lens lens = game.camera();
        const bool qualityChanged = quality != game.quality;
        quality = game.quality;
        upload->setRoadWetness(game.weather.wet);
        // Half a cell in one frame is well beyond normal driving, even at
        // the simulation's 125 ms cap. Garage and photo orbits move only the eye.
        const bool relocated = current != -1 && len2(car.p.xy() - focus.xy()) > .25f * CellSize * CellSize;
        if (relocated) warmed = false;
        flying = game.pilot.active && game.screen!=Screen::Garage;
        refuge = (car.overboard ? game.lastRoad.p : car.p).xy();
        line = game.race.active && !game.race.craft ? std::optional(game.race.line.p.xy()) : std::nullopt;
        elapsed += dt;
        if (relocated || qualityChanged || elapsed >= .1f || current != cellKey(cellCoord(car.p.x),cellCoord(car.p.y))
            || dot(car.velocity.xy(), travel) < -1.f || dot(dir(lens.yaw), look) < .9f)
            plan(car,lens);
        stream(car,lens,game.traffic.broken);
        for (const SceneCell* entry : visible)
            if (entry->component) entry->component->Focus(FVector(lens.p.x,lens.p.y,lens.p.z)*100.);
        updateBarricades(game);
        const float cutDistance = 6.f+len(car.velocity)*clamp(dt,0.f,.125f);
        if (game.seconds < lastSeconds || (game.cockpitView() && (len2(lens.p-lastLens.p) > cutDistance*cutDistance ||
            std::abs(wrapAngle(lens.yaw-lastLens.yaw)) > Pi*.5f))) invalidateMirrors();
        updateSea(game,lens.p);
        updateVehicle(game,car,lens,qualityChanged);
        // Ignore normal clock progression, including midnight, even if the frame was long.
        const double advance = game.timeFixed ? 0. : (game.seconds - lastSeconds) * 24.;
        const bool clockEdited = std::abs(std::remainder(game.localSeconds - lastLocalSeconds - advance,86400.)) > 1.e-5;
        // The weather picker runs with simulation time stopped. Natural fronts keep the normal capture cadence.
        const bool weatherEdited = game.seconds == lastSeconds && (game.weather.cloud != lastWeather.cloud ||
            game.weather.rain != lastWeather.rain || game.weather.wet != lastWeather.wet);
        if (relocated || clockEdited || weatherEdited) {
            invalidateMirrors();
            reflection.invalidate();
        } else if (sceneryChanged && game.seconds==lastSeconds) {
            // The city can finish streaming with the clock paused. In motion
            // the regular capture cadence already picks up each new tile.
            rear.refresh();
            for (auto& camera : sideCameras) camera.refresh();
        }
        sceneryChanged=false;
        lastSeconds = game.seconds;
        lastLocalSeconds = game.localSeconds;
        lastWeather = game.weather;
        // Deferred captures see this frame's lighting, which is set after the scene update.
        updateMirrors(game,car,lens);
        const bool paintVisible = body->IsVisible() && (spec(model).bike || !cabin->IsVisible());
        reflection.update(visible,car.p,warmed && paintVisible && quality == Quality::High,dt);
        focus = car.p;
        // The captures only start with the finished city. Draw them behind the loading screen too.
        // Fresh dents may take a few pictures to show. Only another boat is worth waiting for.
        const bool craftReady = game.showPlane() ? (game.planeMenu() && rehearsed) || (playerPlane.detail>=0 && playerPlane.next<0) :
            game.showBoat() ? (game.craftMenu()==Mode::Boat && rehearsed) || (playerBoat.ready && (!playerBoat.waiting || playerBoat.baking==playerBoat.mounted)) : planesReady;
        rehearsed = warmed && gridReady && craftReady && walkers[0] && (rehearsed || (lit && passingDressed)) ? std::min(rehearsed + 1,3) : 0;
    }

    std::span<const Lamp> vehicleLights() const override { return motion.lights; }

    std::span<const Lamp> streetLights() override {
        fixtures.clear();
        const bool high = quality == Quality::High;
        const float range = high ? 160.f : 112.f;
        for (const SceneCell* entry : visible) {
            if (entry->distance > range + CellSize) continue;
            for (const Lamp& lamp : entry->lights)
                if (len2(lamp.p - focus) <= range * range) fixtures.push_back(lamp);
        }
        const std::size_t limit = high ? 96 : 48;
        if (fixtures.size() > limit) {
            std::nth_element(fixtures.begin(), fixtures.begin() + limit, fixtures.end(),
                [this](const Lamp& a, const Lamp& b) { return len2(a.p - focus) < len2(b.p - focus); });
            fixtures.resize(limit);
        }
        return fixtures;
    }

    std::vector<std::shared_ptr<const LitTile>> surroundings() const override {
        std::vector<std::shared_ptr<const LitTile>> tiles;
        for (const SceneCell* entry : visible)
            if (entry->lit && std::abs(entry->source->x - cellCoord(focus.x)) <= 3 && std::abs(entry->source->y - cellCoord(focus.y)) <= 3)
                tiles.push_back(entry->lit);
        return tiles;
    }

    bool ready() const override { return rehearsed == 3; }
    const People& onFoot() const override { return met; }
};

} // namespace

TUniquePtr<Scene> createScene(AActor* owner, const Game& game) {
    return MakeUnique<StreamedScene>(owner,game);
}

} // namespace night::host

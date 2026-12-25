#include "Host/NSUpload.h"
#include "Host/NSBackdrop.h"
#include "Async/Async.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SceneCaptureComponentCube.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/TextureRenderTargetCube.h"
#include "GameFramework/Actor.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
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

std::size_t residentBytes(const Mesh& mesh) {
    // The procedural component keeps its own vertices alongside the render buffers.
    return mesh.vertices.size() * (sizeof(FProcMeshVertex) + 80)
         + mesh.indices.size() * sizeof(std::uint32_t) * 3 + 8192;
}

std::size_t cachedBytes(const Mesh& mesh) {
    return mesh.vertices.capacity() * sizeof(Vertex) + mesh.indices.capacity() * sizeof(std::uint32_t);
}

struct SceneCell;

// Batch distant scenery into 512 m blocks, or 256 m in dense areas.
struct Backdrop {
    std::vector<SceneCell*> members;
    UNightspanBackdropComponent* component = nullptr;
    std::size_t sourceBytes = 0;
    bool dirty = true;
};

struct SceneCell {
    const Cell* source;
    Backdrop* backdrop;
    int band = Distant, wanted = Distant, shown = Distant;
    float distance = 0, priority = 0;
    bool warm = false;
    // Replace estimates with the measured cost of each deterministic mesh as it arrives.
    std::array<std::size_t,3> bytes{20 * MiB, 2 * MiB, 0};
    std::size_t shownBytes = 0;
    UProceduralMeshComponent* component = nullptr;
    std::vector<Lamp> lights{};
    std::vector<Breakage> broken{}, pending{};
    // Each detail only advances for the fixtures it draws.
    std::array<std::uint64_t,Distant> revision{};
    std::uint64_t publishedRevision = 0;

    bool needsRefresh() const { return shown != Distant && publishedRevision < revision[shown]; }
};

struct TileJob {
    SceneCell* target;
    int detail;
    std::uint64_t revision;
    TFuture<Tile> result;
};

// Capture nearby illuminated facades, outside the chase camera's frustum too.
// No shadow pass, distant scenery, vehicle meshes or recursive reflections.
class StreetReflection {
    USceneCaptureComponentCube* camera = nullptr;
    UMaterialInstanceDynamic* paint = nullptr;
    UMaterialInstanceDynamic* glass = nullptr;
    V3 center{};
    float age = 0;
    bool valid = false;
    bool enabled = false;
    const bool requested = !FParse::Param(FCommandLine::Get(),TEXT("NightNoProbe"));

    void create(AActor* owner) {
        camera = NewObject<USceneCaptureComponentCube>(owner,NAME_None,RF_Transient);
        camera->SetMobility(EComponentMobility::Movable);
        camera->SetAbsolute(true,true,true);
        camera->bCaptureEveryFrame = false;
        camera->bCaptureOnMovement = false;
        camera->CaptureSource = SCS_SceneColorHDRNoAlpha;
        camera->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        camera->MaxViewDistanceOverride = 13000.f;
        // Registration rebuilds ShowFlags from these overrides. Keep street lighting
        // so non-emissive surfaces still reflect in the paint.
        camera->SetShowFlagSettings({
            {TEXT("DynamicShadows"),false}, {TEXT("AmbientOcclusion"),false},
            {TEXT("Translucency"),false}, {TEXT("Fog"),false},
            {TEXT("Atmosphere"),false}, {TEXT("AntiAliasing"),false}
        });
        auto* target = NewObject<UTextureRenderTargetCube>(camera,NAME_None,RF_Transient);
        target->ClearColor = FLinearColor::Black;
        target->bAutoGenerateMips = true;
        target->Init(128,PF_FloatRGBA);
        target->UpdateResourceImmediate(true);
        camera->TextureTarget = target;
        camera->RegisterComponent();
    }

public:
    void invalidate() { valid = false; }

    void bind(UProceduralMeshComponent* body, Quality quality, Model model) {
        const bool capture = requested && quality == Quality::High;
        if (capture && !camera) create(body->GetOwner());
        auto material = [body,this,capture](Surface surface) {
            const int32 slot = int32(surface);
            if (slot >= body->GetNumSections() || body->GetProcMeshSection(slot)->ProcIndexBuffer.IsEmpty())
                return static_cast<UMaterialInstanceDynamic*>(nullptr);
            auto* instance = Cast<UMaterialInstanceDynamic>(body->GetMaterial(slot));
            if (!instance && (capture || surface == Surface::Paint))
                instance = body->CreateDynamicMaterialInstance(slot);
            if (instance) {
                instance->SetScalarParameterValue(TEXT("StreetStrength"), 0.f);
                if (capture) instance->SetTextureParameterValue(TEXT("StreetReflection"), camera->TextureTarget);
            }
            return instance;
        };
        paint = material(Surface::Paint);
        glass = material(Surface::Glass);
        if (paint) paint->SetScalarParameterValue(TEXT("BaseRoughnessOffset"), spec(model).bike ? 0.f : .11f);
        if (!capture) paint = glass = nullptr;
        enabled = valid = false;
    }

    void update(const std::vector<SceneCell*>& visible, V3 p, bool active, float dt) {
        if (!camera || (!paint && !glass)) return;
        if (enabled != active) {
            if (paint) paint->SetScalarParameterValue(TEXT("StreetStrength"),active ? .27f : 0.f);
            if (glass) glass->SetScalarParameterValue(TEXT("StreetStrength"),active ? .46f : 0.f);
            enabled = active;
        }
        if (!active) return;
        age += dt;
        if (valid && (age < .085f || (age < 1.5f && len2(p - center) < .24f*.24f))) return;
        camera->ClearShowOnlyComponents();
        for (const SceneCell* entry : visible)
            if (entry->component && entry->distance < 128.f) camera->ShowOnlyComponent(entry->component);
        camera->SetWorldLocation(FVector(p.x,p.y,p.z + 1.3f)*100);
        camera->CaptureSceneDeferred();
        valid = true;
        age = 0;
        center = p;
    }
};

// The screen is part of the cabin, so leaning and looking around move it
// through the driver's view. Its camera stays fixed to the rear of the car.
class RearCamera {
    USceneCaptureComponent2D* camera = nullptr;
    double next = 0;
    bool active = false;

    void install(UProceduralMeshComponent* cabin, bool high, std::span<UProceduralMeshComponent* const> controls) {
        if (!camera) {
            camera = NewObject<USceneCaptureComponent2D>(cabin->GetOwner(),NAME_None,RF_Transient);
            camera->SetMobility(EComponentMobility::Movable);
            camera->SetAbsolute(true,true,true);
            camera->bCaptureEveryFrame = false;
            camera->bCaptureOnMovement = false;
            camera->CaptureSource = SCS_SceneColorHDRNoAlpha;
            camera->FOVAngle = MirrorFov;
            camera->SetShowFlagSettings({
                {TEXT("PostProcessing"),false}, {TEXT("DynamicShadows"),false},
                {TEXT("ScreenSpaceReflections"),false}, {TEXT("AmbientOcclusion"),false},
                {TEXT("VolumetricFog"),false}, {TEXT("MotionBlur"),false}
            });
            camera->HideComponent(cabin);
            for (auto* control : controls) camera->HideComponent(control);
            camera->TextureTarget = NewObject<UTextureRenderTarget2D>(camera,NAME_None,RF_Transient);
            camera->RegisterComponent();
        }
        auto* target = camera->TextureTarget.Get();
        const int32 width = high ? 640 : 320;
        if (target->SizeX != width) {
            target->ClearColor = FLinearColor::Black;
            target->InitCustomFormat(width,width/int32(MirrorAspect),PF_FloatRGBA,true);
            target->UpdateResourceImmediate(true);
        }
        camera->MaxViewDistanceOverride = high ? 22000.f : 13000.f;
        constexpr int32 slot = int32(Surface::Display);
        auto* display = Cast<UMaterialInstanceDynamic>(cabin->GetMaterial(slot));
        if (!display) display = cabin->CreateDynamicMaterialInstance(slot);
        if (display) display->SetTextureParameterValue(TEXT("DisplayImage"),target);
    }

public:
    void invalidate() { next = 0; }

    void update(UProceduralMeshComponent* cabin,std::span<UProceduralMeshComponent* const> controls,
                const Vehicle& car,Quality quality,double time,bool rebind) {
        const Spec& s = spec(car.model);
        const int32 slot = int32(Surface::Display);
        if (s.bike || !cabin->IsVisible() || slot >= cabin->GetNumSections()
            || cabin->GetProcMeshSection(slot)->ProcIndexBuffer.IsEmpty()) {
            active = false;
            return;
        }
        const bool high = quality == Quality::High;
        if (!active || rebind) install(cabin,high,controls);
        else if (time + 1.e-5 < next) return;
        active = true;
        const Lens mirror = mirrorLens(car);
        const V3 eye = mirror.p;
        const FRotator rotation(degrees(mirror.pitch),degrees(mirror.yaw),degrees(mirror.roll));
        camera->SetWorldLocationAndRotation(FVector(eye.x,eye.y,eye.z)*100.,rotation);
        camera->CaptureSceneDeferred();
        next = time + 1. / (high ? 30 : 15);
    }
};

class StreamedScene final : public Scene {
    TUniquePtr<Upload> upload;
    std::shared_ptr<const City> city;
    std::vector<Backdrop> skyline;
    std::size_t skylineReserve = 0;
    std::vector<std::optional<Mesh>> silhouettes;
    std::size_t silhouetteBytes = 0;
    Mesh horizon;
    StreetReflection reflection;
    RearCamera rear;
    double lastSeconds = 0, lastLocalSeconds = 0;
    Weather lastWeather{};
    std::vector<SceneCell> cells;
    std::vector<SceneCell*> visible;
    std::vector<SceneCell*> retiring;
    std::vector<UProceduralMeshComponent*> idle;
    std::vector<TileJob> jobs;
    std::vector<std::pair<const Footprint*,SceneCell*>> fixtureOwners;
    std::vector<Breakage> lastHits;
    std::size_t resident = 0;
    Quality quality;
    int current = -1;
    float elapsed = 0;
    V2 travel{}, look{};
    bool warmed = false;

    UProceduralMeshComponent* body = nullptr;
    UProceduralMeshComponent* cabin = nullptr;
    std::array<UProceduralMeshComponent*,CabinControlCount> controls{};
    std::array<UProceduralMeshComponent*,4> wheels{},rings{};
    std::pair<V2,Mat> rearOptic{};
    UProceduralMeshComponent* moving = nullptr;
    UProceduralMeshComponent* hardware = nullptr;
    Model model = Model::Kestrel;
    int finish = 0;
    Mesh undamaged, openBay;
    UProceduralMeshComponent* looseHood = nullptr;
    std::array<bool,4> blown{};
    uint32 damageRevision = 0;
    Mesh parts;
    Tile motion;
    // Keep the same primitives across frames so temporal reconstruction sees
    // the passing car's velocity. Allocate on demand.
    struct TrafficComponents {
        int id = 0;
        int detail = 0;
        bool braking = false;
        float signal = 0, spread = 0;
        uint32 revision = 0;
        std::array<bool,4> flat{};
        UProceduralMeshComponent* lid = nullptr;
        UProceduralMeshComponent* shell = nullptr;
        UProceduralMeshComponent* lamps = nullptr;
        std::array<UProceduralMeshComponent*,4> tires{},rings{};
        std::optional<Model> racer;
        int paint=0;
        TFuture<FleetMesh> bake;

        void hide() {
            if (!shell) return;
            for (auto* part : {shell,lamps,lid}) if (part) part->SetVisibility(false);
            for (auto* tire : tires) tire->SetVisibility(false);
            for (auto* ring : rings) if (ring) ring->SetVisibility(false);
        }
    };
    bool onGrid=false,gridReady=true;
    std::array<TrafficComponents,Race::Field-1> grid{};
    std::array<TrafficComponents,Traffic::Capacity> passing{};
    // One set of rigid parts per flight and airship. The next detail level bakes while the last one stays up.
    struct PlaneComponents {
        int detail=-1,next=-1;
        TFuture<Aircraft> bake;
        std::vector<Aircraft::Leg> legs;
        std::vector<Aircraft::Fan> fans;
        std::vector<UProceduralMeshComponent*> parts; // Hull, legs, fans.
    };
    std::vector<PlaneComponents> planes;
    bool planesReady=true;
    std::vector<Lamp> fixtures;
    V3 focus{};
    double lastTime = -1;
    Lens lastLens{};
    float lastDaylight = -1.f;
    bool lastExterior = false;

    void resetSilhouettes() {
        skylineReserve -= silhouetteBytes;
        silhouetteBytes = 0;
        if (quality == Quality::High) {
            silhouettes.resize(cells.size());
            silhouetteBytes = silhouettes.capacity() * sizeof(silhouettes.front());
            skylineReserve += silhouetteBytes;
        } else {
            decltype(silhouettes){}.swap(silhouettes);
        }
    }

    void discardSilhouette(const SceneCell& entry) {
        if (silhouettes.empty()) return;
        auto& cached = silhouettes[&entry - cells.data()];
        if (!cached) return;
        const auto bytes = cachedBytes(*cached);
        silhouetteBytes -= bytes;
        skylineReserve -= bytes;
        cached.reset();
    }

    std::size_t recordHits(std::span<const Breakage> hits) {
        const auto same = [](const Breakage& a, const Breakage& b) {
            return fixtureKey(a.source) == fixtureKey(b.source);
        };
        if (std::equal(hits.begin(),hits.end(),lastHits.begin(),lastHits.end(),same)) return 0;
        lastHits.assign(hits.begin(),hits.end());
        for (const Breakage& hit : hits) {
            const auto key = fixtureKey(hit.source);
            const auto owner = std::lower_bound(fixtureOwners.begin(),fixtureOwners.end(),key,
                [](const auto& item, const auto& id) { return fixtureKey(*item.first) < id; });
            if (owner != fixtureOwners.end() && fixtureKey(*owner->first) == key)
                owner->second->pending.push_back(hit);
        }

        std::size_t uploads = 0;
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
            if (reach < Distant) continue;
            discardSilhouette(entry);
            if (entry.shown == Distant && !entry.backdrop->dirty) {
                entry.backdrop->dirty = true;
                uploads += entry.backdrop->sourceBytes;
                rear.invalidate();
            }
        }
        return uploads;
    }

    void collectSkyline(const Backdrop& block) {
        horizon.vertices.clear();
        horizon.indices.clear();
        for (const SceneCell* entry : block.members) {
            if (entry->shown != Distant) continue;
            if (quality == Quality::Core) {
                horizon.append(buildTile(*city,*entry->source,Distant,entry->broken).mesh);
                continue;
            }
            // Reuse startup work, including empty tiles. After a preset change
            // only populate cells needed by a dirty block.
            auto& cached = silhouettes[entry - cells.data()];
            if (!cached) {
                const Tile tile = buildTile(*city,*entry->source,Distant,entry->broken);
                const Mesh& mesh = cached.emplace(tile.mesh);
                const auto bytes = cachedBytes(mesh);
                silhouetteBytes += bytes;
                skylineReserve += bytes;
            }
            horizon.append(*cached);
        }
    }

    // At startup all silhouettes are present. Split only blocks that
    // would take over half of a Core frame's streaming budget.
    void subdivide(Backdrop& block) {
        Backdrop* quadrants[4]{};
        auto members = std::move(block.members);
        block.members.clear();
        for (auto* entry : members) {
            const Cell& cell = *entry->source;
            Backdrop*& group = quadrants[(cell.x & 2) + ((cell.y & 2) >> 1)];
            if (!group) group = block.members.empty() ? &block : &skyline.emplace_back();
            entry->backdrop = group;
            group->members.push_back(entry);
        }
    }

    void publishSkyline(Backdrop& block, bool initial) {
        block.dirty = false;
        if (!block.component && !horizon.empty()) block.component = upload->createBackdrop();
        const Cell& anchor = *block.members.front()->source;
        if (block.component) upload->set(block.component,horizon,{cellCenter(anchor.x,anchor.y),0});
        if (initial) {
            block.sourceBytes = horizon.bytes();
            // The packed backdrop retains the original vertex stream and
            // a GPU-only 36-byte stream. Leave room for 32-bit index blocks.
            skylineReserve += horizon.bytes() + horizon.vertices.size()*36 +
                              horizon.indices.size()*sizeof(uint32) + 8192;
        }
    }

    void buildCoreBlock(Backdrop& block) {
        // Keep just this block's tiles until we know their final owners.
        std::vector<std::pair<const SceneCell*,Mesh>> tiles;
        tiles.reserve(block.members.size());
        std::size_t bytes = 0;
        for (const SceneCell* entry : block.members) {
            const auto& tile = tiles.emplace_back(entry,buildTile(*city,*entry->source,Distant,entry->broken).mesh);
            bytes += tile.second.bytes();
        }

        const auto firstNew = skyline.size();
        if (bytes > MiB) subdivide(block);
        const auto publish = [&](Backdrop& group) {
            horizon.vertices.clear();
            horizon.indices.clear();
            for (const auto& [entry,mesh] : tiles) {
                if (entry->backdrop == &group) horizon.append(mesh);
            }
            publishSkyline(group,true);
        };
        publish(block);
        for (auto i = firstNew; i < skyline.size(); ++i) publish(skyline[i]);
    }

    void rebuildSkyline(bool initial = false) {
        const auto fullBlocks = skyline.size();
        if (initial && quality == Quality::Core) {
            for (std::size_t i = 0; i < fullBlocks; ++i) buildCoreBlock(skyline[i]);
            return;
        }
        for (std::size_t i = 0; i < skyline.size(); ++i) {
            Backdrop& block = skyline[i];
            if (!block.dirty) continue;
            collectSkyline(block);
            if (initial && i < fullBlocks && horizon.bytes() > MiB) {
                subdivide(block);
                collectSkyline(block);
            }
            publishSkyline(block,initial);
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
        visible.clear();
        retiring.clear();
        for (SceneCell& entry : cells) {
            const Cell& cell = *entry.source;
            const V2 center = cellCenter(cell.x,cell.y);
            const V2 delta = center - driver;
            entry.distance = std::min(distanceToCell(delta), distanceToCell(center - eye));
            const V2 direction = unit(delta);
            const float ahead = std::max(0.f, dot(direction, travel));
            const float facing = std::max(0.f, dot(direction, look));
            entry.warm = (std::abs(cell.x - x) <= 1 && std::abs(cell.y - y) <= 1)
                      || (facing > .55f && entry.distance < 2 * CellSize);
            int band = 0;
            while (band < Distant && entry.distance > radius[band] + (warmed && entry.band <= band ? 32.f : 0.f))
                ++band;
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

    void publish(SceneCell& entry, const Tile& tile) {
        const V3 origin{cellCenter(entry.source->x,entry.source->y), 0};
        const bool shadows = entry.wanted == 0;
        if (!entry.component && !tile.mesh.empty()) {
            if (idle.empty()) entry.component = upload->create(shadows);
            else {
                entry.component = idle.back();
                idle.pop_back();
                entry.component->SetVisibility(true);
            }
        }
        if (entry.component) {
            entry.component->SetCastShadow(shadows);
            upload->set(entry.component, tile.mesh, origin);
        }
        entry.lights = tile.lights;
        if (entry.shown == Distant) entry.backdrop->dirty = true;
        if (entry.publishedRevision != entry.revision[0]) {
            rear.invalidate();
            reflection.invalidate();
            entry.publishedRevision = entry.revision[0];
        }
        resident -= entry.shownBytes;
        entry.shown = entry.wanted;
        entry.shownBytes = entry.bytes[entry.shown];
        resident += entry.shownBytes;
    }

    void stream(const Vehicle& car, const Lens& lens, std::span<const Breakage> hits) {
        const bool high = quality == Quality::High;
        const double deadline = FPlatformTime::Seconds() + (high ? .00075 : .001);
        const std::size_t byteLimit = (high ? 4 : 2) * MiB;
        const std::size_t memoryLimit = (high ? 1536 : 600) * MiB;
        const std::size_t maxJobs = high ? 4 : 2;
        std::size_t used = recordHits(hits);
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
            const Tile& tile = it->result.Get();
            const auto bytes = residentBytes(tile.mesh);
            if (!warmed && entry.bytes[it->detail] != bytes) replan = true;
            entry.bytes[it->detail] = bytes;
            const bool requested = it->detail == entry.wanted && needed(entry);
            if (requested && !fits(entry)) {
                // Leave worker slots free for cheaper replacements after a preset change.
                replan = true;
            } else if (requested) {
                // Replace the silhouette in the same frame to avoid double
                // geometry or holes. Charge each changed block only once.
                const auto cost = tile.mesh.bytes() + (entry.shown == Distant && !entry.backdrop->dirty
                                  ? entry.backdrop->sourceBytes : 0);
                if (used && (used + cost > byteLimit || FPlatformTime::Seconds() >= deadline))
                    break;
                publish(entry, tile);
                used += cost;
            }
            it = jobs.erase(it);
        }
        // Reconcile measured sizes before deciding what is still missing,
        // even with simulation time stopped on the loading screen.
        if (replan) plan(car,lens);
        while (!retiring.empty() && ((!warmed && !used) || FPlatformTime::Seconds() < deadline)) {
            SceneCell& entry = *retiring.back();
            const auto cost = entry.backdrop->dirty ? 0 : entry.backdrop->sourceBytes;
            if (used && used + cost > byteLimit) break;
            used += cost;
            retiring.pop_back();
            if (entry.component) {
                // Release the CPU arrays immediately and reuse the registered
                // component instead of keeping a whole mesh until the next GC.
                entry.component->SetVisibility(false);
                entry.component->ClearAllMeshSections();
                idle.push_back(entry.component);
                entry.component = nullptr;
            }
            entry.lights.clear();
            if (entry.needsRefresh()) {
                rear.invalidate();
                reflection.invalidate();
            }
            resident -= entry.shownBytes;
            entry.shownBytes = 0;
            entry.shown = Distant;
            entry.backdrop->dirty = true;
        }
        rebuildSkyline();
        if (!warmed) {
            warmed = std::all_of(visible.begin(), visible.end(), [](const SceneCell* entry) {
                return !entry->warm || (entry->shown <= entry->wanted && !entry->needsRefresh());
            });
        }

        // Source vertices cost roughly a quarter of their uploaded size. Allow
        // twice that for vector growth and builder scratch, including ready jobs.
        const std::size_t scratchLimit = (high ? 192 : 64) * MiB;
        std::size_t reserved = 0;
        for (const TileJob& job : jobs) reserved += job.target->bytes[job.detail] / 2;
        // Repairs also need priority when the last impact disappears.
        for (bool refresh : {true,false}) {
            for (SceneCell* entry : visible) {
                if (jobs.size() >= maxJobs) break;
                if (entry->needsRefresh() != refresh || !needed(*entry) || !fits(*entry)) continue;
                const auto scratch = entry->bytes[entry->wanted] / 2;
                if (!jobs.empty() && reserved + scratch > scratchLimit) continue;
                if (std::any_of(jobs.begin(), jobs.end(), [entry](const TileJob& job) {
                    return job.target == entry;
                })) continue;
                const int detail = entry->wanted;
                reserved += scratch;
                // Workers can outlive the scene. Keep the map alive and snapshot
                // only this cell's exclusions before another impact or repair.
                TileJob job{entry, detail, entry->revision[detail], Async(EAsyncExecution::ThreadPool,
                    [map = city, source = entry->source, detail, broken = entry->broken] {
                        return buildTile(*map,*source,detail,broken);
                    })};
                jobs.insert(refresh ? jobs.begin() : jobs.end(),std::move(job));
            }
        }
    }

    void allocateCar(TrafficComponents& slot) {
        if (slot.shell) return;
        slot.shell=upload->create(false);
        slot.lamps=upload->create(false);
        for (auto& tire:slot.tires) tire=upload->create(false);
    }

    void mountRing(UProceduralMeshComponent*& ring,const Mesh& mesh) {
        if (!ring && !mesh.empty()) ring=upload->create(false);
        if (ring) upload->set(ring,mesh);
    }

    // Garage vehicles on the grid of a race and friends on the road.
    // Limit the number of simultaneous model builds and only upload one at a time.
    // The starting clock waits for this pass just as it waits for the local streets.
    // Friends keep their slots between events, and nobody waits for a car they change on the way.
    void updateGrid(const Game& game,V3 eye,bool qualityChanged) {
        gridReady=true;
        const bool waits=game.race.active && (!game.race.event || game.race.elapsed<0);
        if (!game.race.opponents()) {
            if (!onGrid) return;
            for (auto& slot:grid) {
                if (!slot.shell) continue;
                slot.hide();
                slot.shell->ClearAllMeshSections();
                slot.lamps->ClearAllMeshSections();
                for (auto* tire:slot.tires) tire->ClearAllMeshSections();
                for (auto* ring:slot.rings) if (ring) ring->ClearAllMeshSections();
                slot.racer.reset();
                slot.bake=TFuture<FleetMesh>();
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
        bool uploaded=false;
        for (std::size_t i=0;i<grid.size();++i) {
            auto& slot=grid[i];
            if (i>=game.race.opponents() || !game.race.rivals[i].here) {
                slot.hide();
                if (slot.bake.IsValid() && slot.bake.IsReady()) {
                    slot.bake=TFuture<FleetMesh>();
                    slot.racer.reset();
                    --busy;
                }
                continue;
            }
            const auto& rival=game.race.rivals[i];
            const Model id=rival.car.model;
            const int paint=rival.finish;
            if (slot.racer!=id || slot.paint!=paint) {
                if (busy>=(high ? 3 : 2) || (slot.bake.IsValid() && !slot.bake.IsReady())) {
                    if (rival.person()) slot.hide();
                    gridReady=!waits;
                    continue;
                }
                allocateCar(slot);
                slot.racer=id;
                slot.paint=paint;
                slot.bake=Async(EAsyncExecution::ThreadPool,[id,paint,high] {
                    FleetMesh result=vehicleMesh(id,paint);
                    result.cockpit={};
                    result.body.append(rivalParts(id,paint));
                    result.body=raceMesh(result.body,high ? .019f : .040f);
                    for (Mesh& tire:result.wheels)
                        if (!tire.empty()) tire=raceMesh(tire,high ? .012f : .023f);
                    return result;
                });
                ++busy;
            }
            if (slot.bake.IsValid()) {
                if (uploaded || !slot.bake.IsReady()) {
                    if (rival.person()) slot.hide();
                    gridReady=!waits;
                    continue;
                }
                const auto& fleet=slot.bake.Get();
                upload->set(slot.shell,fleet.body);
                upload->set(slot.lamps,rivalBrakes(id));
                slot.shell->SetCastShadow(high);
                for (int j=0;j<4;++j) {
                    upload->set(slot.tires[j],fleet.wheels[j]);
                    mountRing(slot.rings[j],fleet.rings[j]);
                }
                slot.bake=TFuture<FleetMesh>();
                uploaded=true;
                --busy;
            }
            const Vehicle car=game.visibleRival(int(i));
            const float range=len2(car.p-game.player.p);
            const Spec& shape=spec(id);
            const V3 size{shape.length,shape.width,shape.bike ? shape.eye.z+.16f : shape.height};
            const bool show=range<(high ? 1150.f*1150.f : 760.f*760.f) && !covers(car.body(),size,eye,.4f);
            slot.shell->SetVisibility(show);
            if (show) upload->place(slot.shell,car.body());
            const bool braking=show && car.braking && range<180.f*180.f;
            slot.lamps->SetVisibility(braking);
            if (braking) upload->place(slot.lamps,car.body());
            for (int j=0;j<4;++j) {
                const bool wheelVisible=show && (!spec(id).bike || j%2==0);
                slot.tires[j]->SetVisibility(wheelVisible);
                if (wheelVisible) upload->place(slot.tires[j],wheelFrame(car,j));
                if (auto* ring=slot.rings[j]) {
                    ring->SetVisibility(wheelVisible);
                    if (wheelVisible) upload->place(ring,wheelCarrier(car,j));
                }
            }
        }
    }

    void updatePlanes(const Game& game, V3 eye) {
        const std::size_t flights=game.airfield.flights.size();
        planes.resize(flights+Blimps);
        planesReady=true;
        bool uploaded=false;
        for (std::size_t i=0;i<planes.size();++i) {
            auto& plane=planes[i];
            const auto* flight=i<flights ? &game.airfield.flights[i] : nullptr;
            const int hull=int(i-flights);
            const double late=game.accumulator-FixedDt;
            const Frame frame=flight ? flight->frame(late) : blimpFrame(hull,game.airfield.time+late);
            const float range=len(frame.origin-eye)*(quality==Quality::High ? 1.f : 1.5f);
            // A tenth of slack on the way out keeps a plane near a boundary from flickering between levels.
            const auto level=[&](float near,float far) { return range<near ? 0 : range<far ? 1 : 2; };
            int wanted=level(flight ? 260.f : 340.f,1100.f);
            if (plane.detail>=0 && wanted>plane.detail) wanted=std::max(plane.detail,level(flight ? 290.f : 380.f,1220.f));
            if (wanted!=plane.detail && plane.next<0) {
                plane.next=wanted;
                plane.bake=Async(EAsyncExecution::ThreadPool,[plan=flight ? *flight : Airfield::Flight{},airship=!flight,hull,wanted] {
                    return airship ? blimp(hull,wanted) : aircraft(plan.craft,plan.livery,wanted);
                });
            }
            if (plane.next>=0 && !uploaded && plane.bake.IsReady()) {
                Aircraft fresh=plane.bake.Get();
                plane.bake=TFuture<Aircraft>();
                const std::size_t count=1+fresh.legs.size()+fresh.fans.size();
                while (plane.parts.size()<count) plane.parts.push_back(upload->create(true));
                std::size_t part=0;
                upload->set(plane.parts[part++],fresh.body);
                for (auto& leg : fresh.legs) { upload->set(plane.parts[part++],leg.mesh); leg.mesh={}; }
                for (auto& fan : fresh.fans) { upload->set(plane.parts[part++],fan.mesh); fan.mesh={}; }
                for (auto* component : plane.parts) component->SetCastShadow(plane.next<2);
                plane.legs=std::move(fresh.legs);
                plane.fans=std::move(fresh.fans);
                plane.detail=plane.next;
                plane.next=-1;
                uploaded=true;
            }
            if (plane.detail<0 || (plane.next==0 && plane.detail>0 && !game.room.together())) planesReady=false; // Friends drive on meanwhile.
            if (plane.detail<0) continue;
            std::size_t part=0;
            upload->place(plane.parts[part++],frame);
            for (const auto& leg : plane.legs) {
                plane.parts[part]->SetVisibility(flight->stow<.995f);
                upload->place(plane.parts[part++],frame.compose(legFrame(leg,flight->stow)));
            }
            for (const auto& fan : plane.fans) upload->place(plane.parts[part++],frame.compose(ductFrame(fan,flight->tilt)));
            if (flight) flightLights(motion.mesh,motion.lights,*flight,frame,eye,game.seconds);
            else blimpLights(motion.mesh,frame,eye,game.seconds);
        }
    }

    // Each street car owns its parts for as long as it is drawn, near or far, in a race as well.
    void updatePassing(std::span<const std::pair<const TrafficCar*,Frame>> cars, V3 driver, double time) {
        const bool high = quality == Quality::High;
        for (auto& slot : passing) {
            if (!slot.id || std::any_of(cars.begin(),cars.end(),[&](const auto& item) {
                return item.first->id == slot.id;
            })) continue;
            slot.hide();
            slot.id = 0;
        }
        for (const auto& [car,frame] : cars) {
            auto it = std::find_if(passing.begin(),passing.end(),[&](const auto& entry) {
                return entry.id == car->id;
            });
            const bool fresh = it == passing.end();
            if (fresh) {
                it = std::find_if(passing.begin(),passing.end(),[](const auto& entry) { return !entry.id; });
                check(it != passing.end());
                it->id = car->id;
                allocateCar(*it);
            }
            const float range = len(car->p-driver);
            // Keep the rolling wheels on both presets while their spokes resolve. A tenth
            // of slack on the way out keeps a car near a boundary from changing back and forth.
            const auto level = [&](float slack) { return range < slack*(high ? 46.f : 21.f) ? 0 : range < slack*500.f ? 1 : 2; };
            const int detail = fresh ? level(1) : std::clamp(it->detail,level(1.1f),level(1));
            const bool rolling = detail == 0;
            const bool struck = it->revision != car->damage.revision;
            if (fresh || struck || it->detail != detail) {
                parts.vertices.clear();
                parts.indices.clear();
                Mesh lid;
                trafficBody(parts,lid,*car,detail);
                if (!lid.empty() && (fresh || !it->lid || !it->lid->IsVisible())) {
                    if (!it->lid) it->lid=upload->create(false);
                    upload->set(it->lid,lid);
                }
                upload->set(it->shell,parts);
            }
            const float signal = trafficSignal(*car,time);
            const float spread = std::round(16*smooth(high ? 160.f : 90.f,high ? 510.f : 350.f,range))/16;
            if (fresh || struck || it->braking != car->braking || it->signal != signal || it->spread != spread) {
                Mesh lamps;
                trafficLamps(lamps,*car,time,spread);
                upload->set(it->lamps,lamps);
            }
            const auto axles = trafficWheelFrames(*car,frame);
            for (int i=0; i<4; ++i) {
                const bool flat = car->flatAtMount(i);
                if (rolling && (fresh || it->detail != detail || it->flat[i] != flat))
                    upload->set(it->tires[i],trafficWheel(car->style,flat));
                it->flat[i] = flat;
                if (rolling) upload->place(it->tires[i],axles[i],fresh);
                it->tires[i]->SetVisibility(rolling);
            }
            it->detail = detail;
            it->revision = car->damage.revision;
            it->braking = car->braking;
            it->signal = signal;
            it->spread = spread;
            if (it->lid) {
                const bool showLid=car->damage.detached() && car->damage.hoodAge<Damage::panelLife;
                it->lid->SetVisibility(showLid);
                if (showLid) upload->place(it->lid,car->damage.hood(car->chassis()),fresh);
            }
            for (auto* part : {it->shell,it->lamps}) {
                upload->place(part,frame,fresh);
                part->SetVisibility(true);
            }
        }
    }

    void updateVehicle(const Game& game, const Vehicle& car, const Lens& lens, bool qualityChanged) {
        const bool interior = game.cockpitView() && !lens.hideCar;
        const bool exterior = !interior && !lens.hideCar;
        const bool changed = !body || car.model != model || game.finish() != finish;
        const bool newShape = changed || car.damage.revision != damageRevision;
        if (changed) {
            model = car.model;
            finish = game.finish();
            FleetMesh fleet = vehicleMesh(model,finish);
            if (!body) {
                body = upload->create(true);
                cabin = upload->create(false);
                moving = upload->create(false);
                hardware = upload->create(true);
            }
            rearOptic = fleet.rearOptic;
            undamaged = std::move(fleet.body);
            openBay = {};
            blown = {};
            upload->set(cabin, fleet.cockpit);
            if (!spec(model).bike) {
                const auto meshes = cabinControls(model,finish);
                for (std::size_t i = 0; i < controls.size(); ++i) {
                    if (!controls[i]) controls[i] = upload->create(false);
                    upload->set(controls[i],meshes[i]);
                }
            }
            for (int i = 0; i < 4; ++i) {
                if (!wheels[i] && !fleet.wheels[i].empty()) wheels[i] = upload->create(true);
                if (wheels[i]) upload->set(wheels[i], fleet.wheels[i]);
                mountRing(rings[i],fleet.rings[i]);
            }
        }
        if (newShape) {
            damageRevision = car.damage.revision;
            const Spec& vehicle = spec(model);
            if (damageRevision) {
                // Evaluate a fresh skin on each major hit. Once released, the
                // lid keeps the folds from this hit as it travels independently.
                if (car.damage.detached() && openBay.empty()) {
                    Mesh lid;
                    openBay = vehicleMesh(model,finish,&lid).body;
                    deform(lid,car);
                    if (!looseHood) looseHood=upload->create(true);
                    upload->set(looseHood,lid);
                }
                Mesh shell = car.damage.detached() ? openBay : undamaged;
                deform(shell,car);
                upload->set(body,shell);
            } else {
                openBay={};
                upload->set(body,undamaged);
            }
            for (int i=0; i<4; i+=vehicle.bike ? 2 : 1) {
                if (blown[i]==car.damage.failed(i)) continue;
                blown[i]=car.damage.failed(i);
                Mesh tire,ring;
                wheel({tire},vehicle,i<2,i%2==0,blown[i],&ring);
                mountRing(rings[i],ring);
                upload->set(wheels[i],tire);
            }
        }
        if (looseHood) {
            const bool show = car.damage.detached() && car.damage.hoodAge<Damage::panelLife && !lens.hideCar;
            looseHood->SetVisibility(show);
            if (show) upload->place(looseHood,car.damage.hood(spec(model)));
        }
        if (newShape || qualityChanged) reflection.bind(body,quality,model);
        body->SetVisibility(exterior);
        cabin->SetVisibility(interior);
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
        if (exterior || interior) upload->place(interior ? cabin : body, car.body());
        for (int i = 0; i < 4; ++i) {
            if (!wheels[i]) continue;
            const bool show = exterior && (!spec(model).bike || i % 2 == 0);
            wheels[i]->SetVisibility(show);
            if (show) upload->place(wheels[i], wheelFrame(car,i));
            if (rings[i]) {
                rings[i]->SetVisibility(show);
                if (show) upload->place(rings[i],wheelCarrier(car,i));
            }
        }

        const double sampleTime = game.seconds + (game.frozen() ? FixedDt : game.accumulator);
        // Photo framing and rain streaks can change while the simulation is frozen.
        const bool raining = game.weather.rain > .001f;
        const float daylight = game.daylight();
        const bool viewChanged = (raining || game.photoView()) &&
            (len2(lens.p - lastLens.p) != 0.f || lens.yaw != lastLens.yaw || lens.pitch != lastLens.pitch ||
             lens.roll != lastLens.roll || lens.fov != lastLens.fov);
        if (gridReady && planesReady && onGrid==(game.race.opponents()>0) && !newShape && !qualityChanged && !viewChanged && lastTime == sampleTime
            && game.weather.rain == lastWeather.rain && game.weather.wet == lastWeather.wet && daylight == lastDaylight
            && lastExterior == exterior && len2(focus - car.p) == 0.f) return;
        motion.mesh.vertices.clear();
        motion.mesh.indices.clear();
        motion.lights.clear();
        parts.vertices.clear();
        parts.indices.clear();
        std::array<std::pair<const TrafficCar*,Frame>,Traffic::Capacity> cars{};
        const Frame eye = pose(lens.p,lens.yaw,lens.pitch,lens.roll);
        const int detail = quality == Quality::High ? 0 : 1;
        const Traffic traffic = game.visibleTraffic();
        const auto placed = movingScene(motion,parts,*city,car,traffic,game.seconds,interior,
                                        detail,finish,eye,cars,game.weather.wet,daylight);
        updateGrid(game,eye.origin,qualityChanged);
        updatePlanes(game,eye.origin);
        raceGeometry(motion.mesh,game,eye.origin);
        if (exterior) rimAfterglow(motion.mesh,car,eye,rearOptic.first,rearOptic.second);
        game.drawTireMarks(motion.mesh,detail);
        if (raining)
            rainfall(motion.mesh,*city,car,eye,game.seconds,detail,game.weather.rain,daylight);
        // Use the same reflection as the body on active aero and suspension.
        // Traffic and street furniture never inherit the player's environment.
        if (car.damage.revision && exterior) deform(parts,car,true);
        upload->set(hardware,parts,car.p,body->GetMaterial(int32(Surface::Paint)));
        // Almost everything in here stands still, so its origin does too.
        upload->set(moving,motion.mesh);
        updatePassing({cars.data(),placed},car.p,game.seconds);
        lastTime = sampleTime;
        lastLens = lens;
        lastDaylight = daylight;
        lastExterior = exterior;
    }

public:
    StreamedScene(AActor* owner, const Game& game)
        : upload(createUpload(owner)), city(game.city), quality(game.quality) {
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
        resetSilhouettes();
        recordHits(game.traffic.broken);
        upload->setRoadWetness(game.weather.wet);
        rebuildSkyline(true);
        jobs.reserve(4);
        update(game,0.f);
    }

    void update(const Game& game, float dt) override {
        const Vehicle car = game.visible();
        const Lens lens = game.camera();
        const bool qualityChanged = quality != game.quality;
        quality = game.quality;
        upload->setRoadWetness(game.weather.wet);
        if (qualityChanged) resetSilhouettes();
        // Half a cell in one frame is well beyond normal driving, even at
        // the simulation's 125 ms cap. Garage and photo orbits move only the eye.
        const bool relocated = current != -1 && len2(car.p.xy() - focus.xy()) > .25f * CellSize * CellSize;
        if (relocated) warmed = false;
        elapsed += dt;
        if (relocated || qualityChanged || elapsed >= .1f || current != cellKey(cellCoord(car.p.x),cellCoord(car.p.y))
            || dot(car.velocity.xy(), travel) < -1.f || dot(dir(lens.yaw), look) < .9f)
            plan(car,lens);
        stream(car,lens,game.traffic.broken);
        const bool newCabin = !cabin || model != car.model || game.finish() != finish;
        updateVehicle(game,car,lens,qualityChanged);
        // Ignore normal clock progression, including midnight, even if the frame was long.
        const double advance = game.timeFixed ? 0. : (game.seconds - lastSeconds) * 24.;
        const bool clockEdited = std::abs(std::remainder(game.localSeconds - lastLocalSeconds - advance,86400.)) > 1.e-5;
        // The weather picker runs with simulation time stopped. Natural fronts keep the normal capture cadence.
        const bool weatherEdited = game.seconds == lastSeconds && (game.weather.cloud != lastWeather.cloud ||
            game.weather.rain != lastWeather.rain || game.weather.wet != lastWeather.wet);
        if (relocated || clockEdited || weatherEdited) {
            rear.invalidate();
            reflection.invalidate();
        }
        lastSeconds = game.seconds;
        lastLocalSeconds = game.localSeconds;
        lastWeather = game.weather;
        // Deferred captures see this frame's lighting, which is set after the scene update.
        if (warmed) rear.update(cabin,controls,car,quality,game.seconds,newCabin || qualityChanged);
        reflection.update(visible,car.p,warmed && body->IsVisible() && quality == Quality::High,dt);
        focus = car.p;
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

    bool ready() const override { return warmed && gridReady && planesReady; }
};

} // namespace

TUniquePtr<Scene> createScene(AActor* owner, const Game& game) {
    return MakeUnique<StreamedScene>(owner,game);
}

} // namespace night::host

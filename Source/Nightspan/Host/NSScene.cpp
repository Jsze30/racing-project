#include "Host/NSUpload.h"
#include "Async/Async.h"
#include "Components/SceneCaptureComponentCube.h"
#include "Engine/TextureRenderTargetCube.h"
#include "GameFramework/Actor.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"

namespace night::host {
namespace {

constexpr std::size_t MiB = 1024 * 1024;
constexpr int Distant = 2;

float distanceToCell(V2 offset) {
    return len(V2{std::max(0.f, std::abs(offset.x) - CellSize * .5f),
                  std::max(0.f, std::abs(offset.y) - CellSize * .5f)});
}

std::size_t residentBytes(const Mesh& mesh) {
    // The procedural component keeps its own vertices alongside the render buffers.
    return mesh.vertices.size() * (sizeof(FProcMeshVertex) + 64)
         + mesh.indices.size() * sizeof(std::uint32_t) * 3 + 8192;
}

struct SceneCell;

// Share a draw per material across a 512 m square of distant scenery.
// Small blocks let each close cell replace its own outline without z-fighting.
struct Backdrop {
    std::vector<SceneCell*> members;
    UProceduralMeshComponent* component = nullptr;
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
    UProceduralMeshComponent* component = nullptr;
    std::vector<Lamp> lights{};
};

struct TileJob {
    SceneCell* target;
    int detail;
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
        camera->ShowFlags.SetPostProcessing(false);
        camera->ShowFlags.SetLighting(false);
        camera->ShowFlags.SetDynamicShadows(false);
        camera->ShowFlags.SetTranslucency(false);
        camera->ShowFlags.SetFog(false);
        camera->ShowFlags.SetAtmosphere(false);
        camera->ShowFlags.SetAntiAliasing(false);
        auto* target = NewObject<UTextureRenderTargetCube>(camera,NAME_None,RF_Transient);
        target->ClearColor = FLinearColor::Black;
        target->bAutoGenerateMips = true;
        target->Init(128,PF_FloatRGBA);
        target->UpdateResourceImmediate(true);
        camera->TextureTarget = target;
        camera->RegisterComponent();
    }

public:
    void bind(UProceduralMeshComponent* body, Quality quality) {
        if (!requested || quality == Quality::Core) {
            if (paint) paint->SetScalarParameterValue(TEXT("StreetStrength"),0.f);
            if (glass) glass->SetScalarParameterValue(TEXT("StreetStrength"),0.f);
            paint = glass = nullptr;
            enabled = valid = false;
            return;
        }
        if (!camera) create(body->GetOwner());
        auto material = [body,this](Surface surface) {
            const int32 slot = int32(surface);
            if (slot >= body->GetNumSections() || body->GetProcMeshSection(slot)->ProcIndexBuffer.IsEmpty())
                return static_cast<UMaterialInstanceDynamic*>(nullptr);
            auto* instance = Cast<UMaterialInstanceDynamic>(body->GetMaterial(slot));
            if (!instance) instance = body->CreateDynamicMaterialInstance(slot);
            if (instance) instance->SetTextureParameterValue(TEXT("StreetReflection"), camera->TextureTarget);
            return instance;
        };
        paint = material(Surface::Paint);
        glass = material(Surface::Glass);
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
        camera->CaptureScene();
        valid = true;
        age = 0;
        center = p;
    }
};

class StreamedScene final : public Scene {
    TUniquePtr<Upload> upload;
    std::shared_ptr<const City> city;
    std::unordered_map<int,Backdrop> skyline;
    std::size_t skylineReserve = 0;
    Mesh horizon;
    StreetReflection reflection;
    std::vector<SceneCell> cells;
    std::vector<SceneCell*> visible;
    std::vector<SceneCell*> retiring;
    std::vector<TileJob> jobs;
    std::size_t resident = 0;
    Quality quality;
    int current = -1;
    float elapsed = 0;
    V2 travel{}, look{};
    bool warmed = false;

    UProceduralMeshComponent* body = nullptr;
    UProceduralMeshComponent* cabin = nullptr;
    std::array<UProceduralMeshComponent*,4> wheels{};
    UProceduralMeshComponent* moving = nullptr;
    Model model = Model::Kestrel;
    Tile motion;
    V3 focus{};
    double lastTime = -1;
    bool lastExterior = false;

    void rebuildSkyline(bool initial = false) {
        for (auto& pair : skyline) {
            Backdrop& block = pair.second;
            if (!block.dirty) continue;
            block.dirty = false;
            horizon.vertices.clear();
            horizon.indices.clear();
            for (const SceneCell* entry : block.members) {
                if (entry->shown != Distant) continue;
                Tile tile = buildTile(*city,*entry->source,Distant);
                horizon.append(tile.mesh);
            }
            if (!block.component && !horizon.empty()) block.component = upload->create(false);
            const Cell& anchor = *block.members.front()->source;
            if (block.component) upload->set(block.component,horizon,{cellCenter(anchor.x,anchor.y),0});
            if (initial) skylineReserve += residentBytes(horizon);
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
            while (band < Distant && entry.distance > radius[band] + (entry.band <= band ? 32.f : 0.f))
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
        if (!visible.empty() && visible.front()->distance == 0.f) promote(*visible.front(), 0);
        for (SceneCell* entry : visible)
            if (entry->distance <= 256.f) promote(*entry, 1);
        for (SceneCell* entry : visible)
            if (entry->band == 0) promote(*entry, 0);
        for (SceneCell* entry : visible) {
            if (entry->band == 1) promote(*entry, 1);
            if (entry->wanted == Distant && entry->shown != Distant) retiring.push_back(entry);
        }
    }

    void publish(SceneCell& entry, const Tile& tile) {
        const V3 origin{cellCenter(entry.source->x,entry.source->y), 0};
        const bool shadows = entry.wanted == 0;
        if (!entry.component && !tile.mesh.empty()) entry.component = upload->create(shadows);
        if (entry.component) {
            entry.component->SetCastShadow(shadows);
            upload->set(entry.component, tile.mesh, origin);
        }
        entry.lights = tile.lights;
        if (entry.shown == Distant) entry.backdrop->dirty = true;
        resident -= entry.bytes[entry.shown];
        entry.shown = entry.wanted;
        resident += entry.bytes[entry.shown];
    }

    void stream(const Vehicle& car, const Lens& lens) {
        const bool high = quality == Quality::High;
        const double deadline = FPlatformTime::Seconds() + (high ? .00075 : .001);
        const std::size_t byteLimit = (high ? 4 : 2) * MiB;
        const std::size_t memoryLimit = (high ? 1536 : 600) * MiB;
        const std::size_t maxJobs = high ? 4 : 2;
        std::size_t used = 0;
        auto fits = [&](const SceneCell& entry) {
            const auto incoming = entry.bytes[entry.wanted], outgoing = entry.bytes[entry.shown];
            return incoming < outgoing || skylineReserve + resident - outgoing + incoming <= memoryLimit;
        };

        for (auto it = jobs.begin(); it != jobs.end();) {
            if (!it->result.IsReady()) {
                ++it;
                continue;
            }
            SceneCell& entry = *it->target;
            const Tile& tile = it->result.Get();
            entry.bytes[it->detail] = residentBytes(tile.mesh);
            if (it->detail == entry.wanted && !fits(entry)) {
                // Leave worker slots free for cheaper replacements after a preset change.
                plan(car,lens);
            } else if (it->detail == entry.wanted) {
                // Upload::set replaces a whole cell. Give an oversized cell its own frame.
                if (used && (used + tile.mesh.bytes() > byteLimit || FPlatformTime::Seconds() >= deadline))
                    break;
                publish(entry, tile);
                used += tile.mesh.bytes();
            }
            it = jobs.erase(it);
        }
        while (!retiring.empty() && FPlatformTime::Seconds() < deadline) {
            SceneCell& entry = *retiring.back();
            retiring.pop_back();
            if (entry.component) entry.component->DestroyComponent();
            entry.component = nullptr;
            entry.lights.clear();
            resident -= entry.bytes[entry.shown];
            entry.shown = Distant;
            entry.backdrop->dirty = true;
        }
        rebuildSkyline();

        // Source vertices cost roughly a quarter of their uploaded size. Allow
        // twice that for vector growth and builder scratch, including ready jobs.
        const std::size_t scratchLimit = (high ? 192 : 64) * MiB;
        std::size_t reserved = 0;
        for (const TileJob& job : jobs) reserved += job.target->bytes[job.detail] / 2;
        for (SceneCell* entry : visible) {
            if (jobs.size() >= maxJobs) break;
            if (entry->wanted == Distant || entry->wanted == entry->shown || !fits(*entry)) continue;
            const auto scratch = entry->bytes[entry->wanted] / 2;
            if (!jobs.empty() && reserved + scratch > scratchLimit) continue;
            if (std::any_of(jobs.begin(), jobs.end(), [entry](const TileJob& job) {
                return job.target == entry;
            })) continue;
            const int detail = entry->wanted;
            reserved += scratch;
            // A future owns the output until publication. The map keeps the source alive
            // even when a world closes with jobs still queued on the engine pool.
            jobs.push_back({entry, detail, Async(EAsyncExecution::ThreadPool,
                [map = city, source = entry->source, detail] { return buildTile(*map,*source,detail); })});
        }
        if (!warmed) {
            warmed = std::all_of(visible.begin(), visible.end(), [](const SceneCell* entry) {
                return !entry->warm || entry->shown <= entry->wanted;
            });
        }
    }

    void updateVehicle(const Game& game, const Vehicle& car, const Lens& lens, bool qualityChanged) {
        const bool interior = game.view == View::Cockpit && game.screen != Screen::Garage
                           && game.screen != Screen::Photo && !lens.hideCar;
        const bool exterior = !interior && !lens.hideCar;
        const bool changed = !body || car.model != model;
        if (changed) {
            model = car.model;
            const FleetMesh fleet = vehicleMesh(model);
            if (!body) {
                body = upload->create(true);
                cabin = upload->create(false);
                moving = upload->create(false);
            }
            upload->set(body, fleet.body);
            upload->set(cabin, fleet.cockpit);
            for (int i = 0; i < 4; ++i) {
                if (!wheels[i] && !fleet.wheels[i].empty()) wheels[i] = upload->create(true);
                if (wheels[i]) upload->set(wheels[i], fleet.wheels[i]);
            }
        }
        if (changed || qualityChanged) reflection.bind(body,quality);
        body->SetVisibility(exterior);
        cabin->SetVisibility(interior);
        if (exterior || interior) upload->place(interior ? cabin : body, car.body());
        for (int i = 0; i < 4; ++i) {
            if (!wheels[i]) continue;
            const bool show = exterior && (!spec(model).bike || i % 2 == 0);
            wheels[i]->SetVisibility(show);
            if (show) upload->place(wheels[i], wheelFrame(car,i));
        }

        const double sampleTime = game.seconds + (game.paused() ? FixedDt : game.accumulator);
        if (!changed && !qualityChanged && lastTime == sampleTime
            && lastExterior == exterior && len2(focus - car.p) == 0.f) return;
        motion.mesh.vertices.clear();
        motion.mesh.indices.clear();
        motion.lights.clear();
        movingScene(motion,*city,car,game.traffic,game.seconds,interior,quality == Quality::High ? 0 : 1);
        upload->set(moving,motion.mesh,car.p);
        lastTime = sampleTime;
        lastExterior = exterior;
    }

public:
    StreamedScene(AActor* owner, const Game& game)
        : upload(createUpload(owner)), city(game.city), quality(game.quality) {
        cells.reserve(city->cells.size());
        for (const auto& pair : city->cells) {
            const Cell& cell = pair.second;
            Backdrop& block = skyline[cellKey(int(std::floor(cell.x*.25f)),int(std::floor(cell.y*.25f)))];
            cells.push_back({&cell,&block});
            block.members.push_back(&cells.back());
        }
        rebuildSkyline(true);
        jobs.reserve(4);
        update(game,0.f);
    }

    void update(const Game& game, float dt) override {
        const Vehicle car = game.visible();
        const Lens lens = game.camera();
        const bool qualityChanged = quality != game.quality;
        quality = game.quality;
        elapsed += dt;
        if (qualityChanged || elapsed >= .1f || current != cellKey(cellCoord(car.p.x),cellCoord(car.p.y))
            || dot(car.velocity.xy(), travel) < -1.f || dot(dir(lens.yaw), look) < .9f)
            plan(car,lens);
        stream(car,lens);
        updateVehicle(game,car,lens,qualityChanged);
        reflection.update(visible,car.p,warmed && body->IsVisible() && quality == Quality::High,dt);
        focus = car.p;
    }

    void lamps(std::vector<Lamp>& result) const override {
        result = motion.lights;
        const bool high = quality == Quality::High;
        const float range = high ? 160.f : 112.f;
        for (const SceneCell* entry : visible) {
            if (entry->distance > range + CellSize) continue;
            for (const Lamp& lamp : entry->lights)
                if (len2(lamp.p - focus) <= range * range) result.push_back(lamp);
        }
        const auto count = std::min(result.size(), motion.lights.size() + (high ? 96 : 48));
        std::partial_sort(result.begin() + motion.lights.size(), result.begin() + count, result.end(),
            [this](const Lamp& a, const Lamp& b) { return len2(a.p - focus) < len2(b.p - focus); });
        result.resize(count);
    }

    bool ready() const override { return warmed; }
};

} // namespace

TUniquePtr<Scene> createScene(AActor* owner, const Game& game) {
    return MakeUnique<StreamedScene>(owner,game);
}

} // namespace night::host

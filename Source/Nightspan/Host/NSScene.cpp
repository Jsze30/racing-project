#include "Host/NSUpload.h"
#include "Async/Async.h"
#include "HAL/PlatformTime.h"
#include "ProceduralMeshComponent.h"

namespace night::host {
namespace {

constexpr std::size_t MiB = 1024 * 1024;
constexpr int Unloaded = 3;

float distanceToCell(V2 offset) {
    return len(V2{std::max(0.f, std::abs(offset.x) - CellSize * .5f),
                  std::max(0.f, std::abs(offset.y) - CellSize * .5f)});
}

bool skyline(const City& city, const Cell& cell) {
    for (int id : cell.lots) {
        const Lot& lot = city.lots[id];
        if (lot.landmark != Landmark::None || lot.height >= 72.f) return true;
    }
    for (Span span : cell.spans) {
        const Deck deck = city.roads[span.road].deck;
        if (deck == Deck::HighBridge || deck == Deck::LowBridge) return true;
    }
    return false;
}

std::size_t residentBytes(const Mesh& mesh) {
    // The procedural component keeps its own vertices alongside the render buffers.
    return mesh.vertices.size() * (sizeof(FProcMeshVertex) + 64)
         + mesh.indices.size() * sizeof(std::uint32_t) * 3 + 8192;
}

struct SceneCell {
    const Cell* source;
    bool horizon;
    int band = Unloaded, wanted = Unloaded, shown = Unloaded;
    float distance = 0, priority = 0;
    bool warm = false;
    // Replace estimates with the measured cost of each deterministic mesh as it arrives.
    std::array<std::size_t,4> bytes{20 * MiB, 2 * MiB, MiB / 8, 0};
    UProceduralMeshComponent* component = nullptr;
    std::vector<Lamp> lights{};
};

struct TileJob {
    SceneCell* target;
    int detail;
    TFuture<Tile> result;
};

class StreamedScene final : public Scene {
    TUniquePtr<Upload> upload;
    std::shared_ptr<const City> city;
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

    void plan(const Vehicle& car, const Lens& lens) {
        const bool high = quality == Quality::High;
        const V2 driver = car.p.xy(), eye = lens.p.xy();
        const int x = cellCoord(driver.x), y = cellCoord(driver.y);
        current = cellKey(x,y);
        elapsed = 0;
        look = dir(lens.yaw);
        travel = len2(car.velocity.xy()) > 1.f ? unit(car.velocity.xy())
                                              : dir(car.yaw) * (car.gear < 0 ? -1.f : 1.f);
        const std::array<float,3> radius = high ? std::array{192.f,640.f,1536.f}
                                                : std::array{128.f,384.f,896.f};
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
            while (band < Unloaded && entry.distance > radius[band] + (entry.band <= band ? 32.f : 0.f))
                ++band;
            entry.band = band;
            entry.wanted = Unloaded;
            if (band == Unloaded && !entry.horizon) {
                if (entry.shown != Unloaded) retiring.push_back(&entry);
                continue;
            }
            entry.priority = (entry.distance + 64.f) * (1.f - .32f * ahead - .28f * facing);
            if (entry.horizon) entry.priority = std::min(entry.priority, 400.f - 180.f * facing);
            if (entry.warm) entry.priority -= 512.f;
            if (cell.x == x && cell.y == y) entry.priority = -1024.f;
            visible.push_back(&entry);
        }
        std::sort(visible.begin(), visible.end(), [](const SceneCell* a, const SceneCell* b) {
            if (a->priority != b->priority) return a->priority < b->priority;
            return cellKey(a->source->x,a->source->y) < cellKey(b->source->x,b->source->y);
        });

        // Reserve continuous coverage before spending the remainder on close facades.
        std::size_t freeBytes = (high ? 1440 : 560) * MiB;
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
        for (SceneCell* entry : visible) promote(*entry, 2);
        for (SceneCell* entry : visible)
            if (entry->distance <= 256.f) promote(*entry, 1);
        for (SceneCell* entry : visible)
            if (entry->band == 0) promote(*entry, 0);
        for (SceneCell* entry : visible) {
            if (entry->band == 1) promote(*entry, 1);
            if (entry->wanted == Unloaded && entry->shown != Unloaded) retiring.push_back(entry);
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
            return incoming < outgoing || resident - outgoing + incoming <= memoryLimit;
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
            entry.shown = Unloaded;
        }

        // Source vertices cost roughly a quarter of their uploaded size. Allow
        // twice that for vector growth and builder scratch, including ready jobs.
        const std::size_t scratchLimit = (high ? 192 : 64) * MiB;
        std::size_t reserved = 0;
        for (const TileJob& job : jobs) reserved += job.target->bytes[job.detail] / 2;
        for (SceneCell* entry : visible) {
            if (jobs.size() >= maxJobs) break;
            if (entry->wanted == Unloaded || entry->wanted == entry->shown || !fits(*entry)) continue;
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
                return !entry->warm || entry->shown <= std::min(2, entry->wanted);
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
        movingScene(motion,*city,car,game.traffic,game.seconds,!exterior,quality == Quality::High ? 0 : 1);
        upload->set(moving,motion.mesh,car.p);
        lastTime = sampleTime;
        lastExterior = exterior;
    }

public:
    StreamedScene(AActor* owner, const Game& game)
        : upload(createUpload(owner)), city(game.city), quality(game.quality) {
        cells.reserve(city->cells.size());
        for (const auto& pair : city->cells)
            cells.push_back({&pair.second,skyline(*city,pair.second)});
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

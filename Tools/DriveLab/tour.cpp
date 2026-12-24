#include "NSTour.h"
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <stdexcept>

using namespace night;

namespace {
void run(const std::shared_ptr<const City>& city, bool kite, std::ofstream& csv) {
    Route route;
    std::vector<float> speed;
    std::vector<int> gates;
    if (!planTour(*city, route, speed, gates)) throw std::runtime_error("Missing or short road in tour");
    const auto& path = route.line;

    Game game(city);
    if (kite) {
        game.action(Action::Pick5);
        game.action(Action::Confirm);
    }
    const Vehicle& v = game.player;
    if (v.model != (kite ? Model::Kite : Model::Kestrel) || len(v.p - city->garage.p) > .1f)
        throw std::runtime_error("NSGame.cpp unexpected West Quay start");

    constexpr int maxTicks = 7200 * 120;
    game.traffic.decisionClock = maxTicks * FixedDt + 1;
    const Spec& vehicle = spec(v.model);
    auto front = [&] { return v.p.xy() + dir(v.yaw) * (.5f * vehicle.length); };
    int at = 0, lastProgress = 0, stopped = 0;
    std::size_t gate = 0;
    double meters = 0;
    float maxOffset = 0;
    std::array<bool, ZoneNames.size()> visited{};
    for (int tick = 0; tick < maxTicks; ++tick) {
        const V3 before = v.p;
        const V2 nose = front();
        const Controls raw = driveTour(v, path, speed, at);
        if (csv.is_open())
            csv << tick << ',' << raw.steer << ',' << raw.throttle << ',' << raw.brake << '\n';
        game.frame(FixedDt, raw);

        auto fail = [&](const char* why) {
            const auto leg = std::min(gate, gates.size()-1);
            std::fprintf(stderr, "%s tick=%d km=%.3f road=%d next=%s to %s (%s)\n"
                "  xyz=(%.3f,%.3f,%.3f) -> (%.3f,%.3f,%.3f) m target=(%.2f,%.2f,%.2f) m\n"
                "  km/h=%.2f yaw=%.1f steer=%.3f throttle=%.3f brake=%.3f loads=%.0f/%.0f/%.0f/%.0f N\n",
                vehicle.name.data(), tick, meters / 1000, v.road, city->nodes[route.nodes[leg]].id.c_str(),
                city->nodes[route.nodes[leg+1]].id.c_str(), city->roads[route.roads[leg]].name.c_str(),
                before.x, before.y, before.z, v.p.x, v.p.y, v.p.z, path[at].x, path[at].y, path[at].z,
                v.kmh(), degrees(v.yaw), raw.steer, raw.throttle, raw.brake,
                v.wheels[0].load, v.wheels[1].load, v.wheels[2].load, v.wheels[3].load);
            throw std::runtime_error(why);
        };
        if (game.paused() || !game.traffic.cars.empty() ||
            std::abs(game.seconds - (tick+1) * double(FixedDt)) > 1.e-6)
            fail("NSGame.cpp unexpected simulation clock, pause or traffic");
        if (!std::isfinite(len2(v.p) + len2(v.velocity) + v.yaw + v.roll + v.pitch + v.yawRate +
                           v.heave + v.rpm + v.impact + len2(game.rig.lens.p)))
            fail("NSGame.cpp nonfinite player or camera");
        const float step = len(v.p - before);
        if (step > 1 || v.parking || v.model != vehicle.model) fail("NSGame.cpp discontinuity or recovery");
        if (v.impact > 0) fail("NSCollision.cpp impact");
        bool grounded = false;
        for (const Wheel& wheel : v.wheels) {
            if (!std::isfinite(wheel.load + wheel.travel + wheel.omega + wheel.slip + wheel.slide))
                fail("NSDynamics.cpp nonfinite wheel");
            grounded |= wheel.contact && wheel.load > 0;
        }
        if (!grounded) fail("NSDynamics.cpp no loaded wheel");
        if (v.road < 0 || v.road >= int(city->roads.size())) fail("NSQueries.cpp no supporting road");
        meters += step;

        const int next = advanceTour(path, at, v.p);
        if (next != at) lastProgress = tick;
        at = next;
        if (tick - lastProgress > 600) fail("No forward progress for five seconds");
        if (len(v.p - path[at]) > 3) fail("Driver left the lane path");
        if (std::abs(v.p.z - path[at].z) > .5f) fail("NSQueries.cpp wrong deck height");

        // Sweep the front bumper through a directed gate on every link.
        // Only test near the gate, since a curve may cross its plane elsewhere.
        if (gate < gates.size() && at >= gates[gate]-6) {
            const int i = gates[gate];
            const V2 axis = unit((path[i+1] - path[i-1]).xy());
            const float from = dot(nose - path[i].xy(), axis);
            const float to = dot(front() - path[i].xy(), axis);
            if (from < 0 && to >= 0) {
                const V2 crossing = lerp(nose, front(), -from / (to - from));
                const float offset = len(crossing - path[i].xy());
                if (v.road != route.roads[gate] || dot(dir(v.yaw), axis) < .9f || offset > 1.5f)
                    fail("NSRoads.cpp missed directed lane checkpoint");
                maxOffset = std::max(maxOffset, offset);
                visited[std::size_t(zoneAt(crossing))] = true;
                ++gate;
            } else if (at > i) {
                fail("Missed front bumper crossing");
            }
        }
        if (at+2 >= int(path.size()) && raw.brake == 1 && v.kmh() < .5f) ++stopped;
        else stopped = 0;
        if (stopped == 60) {
            if (gate != gates.size() || v.road != route.roads.back() || len(v.p - path.back()) > 2 ||
                !std::all_of(visited.begin(), visited.end(), [](bool b) { return b; }))
                fail("Incomplete itinerary");
            std::printf("  %s   %.3f km   %zu checkpoints   %zu districts   %d ticks   "
                        "max checkpoint offset %.2f m   stopped on Ferry Street\n",
                        vehicle.name.data(), meters / 1000, gate, visited.size(), tick+1, maxOffset);
            return;
        }
        if (tick+1 == maxTicks) fail("Tour timed out");
    }
}
} // namespace

// Replay each zero-based row as one analog Game::frame(FixedDt, controls)
// from the same garage selection with recruitment deferred for the full run.
int main(int argc, char** argv) try {
    bool kite = false;
    const char* output = nullptr;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--kite") kite = true;
        else if (arg == "--csv" && i+1 < argc && !output) output = argv[++i];
        else throw std::runtime_error("Usage: tour [--kite] [--csv inputs.csv]");
    }
    std::ofstream csv;
    if (output) {
        csv.exceptions(std::ios::failbit | std::ios::badbit);
        csv.open(output);
        csv << "tick,steer,throttle,brake\n" << std::setprecision(std::numeric_limits<float>::max_digits10);
    }
    run(std::make_shared<City>(makeCity()), kite, csv);
    if (output) csv.close();
} catch (const std::exception& error) {
    std::fprintf(stderr, "Tour failed: %s\n", error.what());
    return 1;
}

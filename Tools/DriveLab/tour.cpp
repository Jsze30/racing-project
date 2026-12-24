#include "NSGame.h"
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <stdexcept>

using namespace night;

namespace {
// Pin the junctions so a change in route costs cannot silently skip a crossing.
// Enter the island from the high bridge and leave over the low span. Return
// west through Northline, climb the pass, cross the bay both ways, then take
// the coasts and westbound spans back to the ferry.
constexpr std::string_view Tour[] = {
    "S(-1088,1100)", "S(-900,1100)", "S(-900,1020)", "S(-1050,1020)", "S(-1200,1020)",
    "S(-1350,1020)", "S(-1500,1020)", "S(-1500,1100)", "QL", "QR", "B.HW", "B.HC",
    "B.HE", "IR", "S(0,1700)", "S(0,1000)", "IL", "IR", "B.LW", "B.LE", "KR", "KL",
    "S(1500,1020)", "S(1500,740)", "S(1500,460)", "S(1500,180)", "M.E", "S(1500,-180)",
    "S(1500,-420)", "S(1500,-660)", "S(1500,-900)", "S(1500,-1150)", "S(1500,-1800)",
    "S(900,-1800)", "S(900,-1150)", "S(900,-900)", "S(900,-660)", "S(900,-420)",
    "S(1200,-420)", "S(1500,-420)", "S(1800,-420)", "S(2100,-420)", "ER", "EL",
    "ERoff", "B.NE", "B.NW", "WRoff", "WR", "P.W", "P.PullIn", "P.View", "P.PullOut",
    "P.E", "EL", "ER", "S(2100,-420)", "S(1800,-420)", "S(1500,-420)", "S(1500,-180)",
    "M.E", "M.PE", "M.PW", "M.W", "S(-1500,-180)", "S(-1500,-420)", "S(-1700,-420)",
    "S(-1900,-420)", "S(-2100,-420)", "S(-2100,-180)", "S(-2100,180)", "S(-2100,320)",
    "S(-2100,460)", "S(-1950,460)", "S(-1800,460)", "S(-1650,460)", "S(-1500,460)",
    "S(-1500,320)", "S(-1500,180)", "M.W", "M.PW", "M.PE", "M.E", "S(1500,180)",
    "S(1500,460)", "S(1500,740)", "S(1500,1020)", "KL", "KR", "S(1500,1700)", "P.E",
    "EL", "ER", "ELoff", "KLoff", "B.LE", "B.LW", "B.HE", "B.HC", "B.HW", "QRoff",
    "WLoff", "WL", "WR", "P.W", "S(-1500,1700)", "QR", "QL", "S(-1500,1100)",
    "S(-1088,1100)", "S(-900,1100)"
};

Route itinerary(const City& city) {
    Route route;
    route.nodes.push_back(city.roads.at(city.garage.road).a);
    for (auto destination : Tour) {
        const int from = route.nodes.back();
        for (int id : city.nodes[from].roads) {
            const Road& r = city.roads[id];
            const int to = from == r.a ? r.b : r.a;
            if ((r.oneWay && from != r.a) || city.nodes[to].id != destination) continue;
            // The two halves of Seawall have the same endpoint pair.
            if (r.name == "Seawall" && r.at(r.length() / 2).x < 0) continue;
            route.nodes.push_back(to);
            route.roads.push_back(id);
            break;
        }
        if (route.nodes.back() == from)
            throw std::runtime_error("NSRoads.cpp missing link " + city.nodes[from].id + " to " + std::string(destination));
    }
    return route;
}

// Sample the actual lane at roughly one metre intervals. Carry the outer lane
// across the shared pavement instead of following the ramp axis into the median.
void plan(const City& city, Route& route, std::vector<float>& speed, std::vector<int>& gates) {
    auto& path = route.line;
    V3 incoming;
    for (int i = 0; i < int(route.roads.size()); ++i) {
        int id = route.roads[i];
        const Road& road = city.roads[id];
        bool forward = road.a == route.nodes[i];
        float sign = forward ? 1.f : -1.f;
        float offset = id == city.garage.road ? 0 : sign * road.laneOffset(road.kind == Street::Express ? 1 : 0);
        auto cut = [&](int neighbor) {
            if (neighbor < 0 || neighbor >= int(route.roads.size())) return 0.f;
            const Road& other = city.roads[route.roads[neighbor]];
            if (road.kind == Street::Ramp && other.kind == Street::Express) return 48.f;
            return std::max(6.f, other.halfWidth + 1.f);
        };
        // Stop at the ferry forecourt, 100 metres short of Shore Street.
        const float start = cut(i - 1);
        const float end = road.length() - (i + 1 == int(route.roads.size()) ? 100.f : cut(i + 1));
        auto station = [&](float d) { return forward ? d : road.length() - d; };
        if (!path.empty()) {
            V3 a = path.back(), b = road.surface(station(start), offset);
            V3 outgoing = road.tangent(station(start)) * sign;
            float chord = len(b - a);
            float arm = chord * lerp(.39f, 1.f / 3, sat(dot(incoming, outgoing)));
            V3 c = a + incoming * arm, d = b - outgoing * arm;
            int steps = int(std::ceil(chord * (dot(incoming, outgoing) < .9f ? 1.1f : 1.f)));
            for (int j = 1; j < steps; ++j) {
                float t = float(j) / steps;
                V3 mid = lerp(c, d, t);
                V3 left = lerp(lerp(a, c, t), mid, t);
                V3 right = lerp(mid, lerp(d, b, t), t);
                path.push_back(lerp(left, right, t));
                speed.push_back(std::min(road.limit, city.roads[route.roads[i - 1]].limit));
            }
        }
        int count = int(std::round(end - start));
        if (count < 2) throw std::runtime_error("NSRoads.cpp short road " + road.name);
        gates.push_back(int(path.size()) + count / 2);
        for (int j = 0; j <= count; ++j) {
            float s = station(lerp(start, end, float(j) / count));
            path.push_back(road.surface(s, offset));
            speed.push_back(road.limit);
        }
        incoming = road.tangent(station(end)) * sign;
    }
    // Reserve grip for steering, then propagate a 2.5 m/s² braking envelope
    // backwards through every approach, including the final ferry stop.
    speed.back() = 0;
    for (int i = int(path.size()) - 2; i >= 0; --i) {
        if (i >= 3 && i+3 < int(path.size())) {
            V2 in = (path[i] - path[i - 3]).xy(), out = (path[i + 3] - path[i]).xy();
            float curvature = 2 * std::abs(cross(unit(in), unit(out))) / len(in + out);
            speed[i] = std::min(speed[i], std::sqrt(2.8f / std::max(.001f, curvature)));
        }
        const float next = speed[i + 1];
        speed[i] = std::min(speed[i], std::sqrt(next * next + 5 * len(path[i + 1] - path[i])));
    }
}

Controls drive(const Vehicle& v, const std::vector<V3>& path, const std::vector<float>& speed, int at) {
    const float wheelbase = spec(v.model).wheelbase;
    const float velocity = v.speed();
    const V2 forward = dir(v.yaw);
    int last = int(path.size()) - 1;
    const bool bike = spec(v.model).bike;
    int look = std::min(last, at + int(3 + (bike ? .86f : .52f) * std::max(0.f, velocity)));
    V2 delta = path[look].xy() - v.p.xy() + forward * (.5f * wheelbase);
    float curvature = 2 * cross(forward, delta) / std::max(1.f, len2(delta));
    float lock = std::min(radians(34), std::atan(10 * wheelbase / std::max(1.f, velocity * velocity)) + .055f);
    // Pure pursuit from the rear axle. Bikes transition from bar angle at
    // parking speed to lean demand proportional to lateral acceleration.
    float turn = bike ? curvature * lerp(wheelbase / .52f, velocity * velocity / 7.f, smooth(3, 7, velocity))
                      : std::atan(wheelbase * curvature) / lock;
    // Approximate the inverse of Game's speed-dependent stick response.
    float steer = clamp(turn / (1 - .4f * sat(velocity / 30) * (1 - sat(turn * turn))), -1, 1);
    float error = speed[std::min(last, at + 1)] - velocity;
    return {.steer = steer, .throttle = sat(.2f * error),
            .brake = at + 1 >= last ? 1.f : sat(-.25f * error), .analog = true};
}

void run(const std::shared_ptr<const City>& city, bool kite, std::ofstream& csv) {
    Route route = itinerary(*city);
    std::vector<float> speed;
    std::vector<int> gates;
    plan(*city, route, speed, gates);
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
        const Controls raw = drive(v, path, speed, at);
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

        // Keep the search local so revisiting a junction cannot skip a loop.
        const int end = std::min(at + 4, int(path.size()) - 1);
        for (int j = at+1; j <= end; ++j) {
            if (len2(v.p - path[j]) >= len2(v.p - path[at])) continue;
            at = j;
            lastProgress = tick;
        }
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

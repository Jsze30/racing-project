#pragma once
#include "NSGame.h"

// Shared by the standalone driving lab and opt-in Unreal development playback.
namespace night {
// Pin the junctions so a change in route costs cannot silently skip a crossing.
// Cross the bay to the Skyport first, over departures, down the loop and back
// along arrivals. Enter the island from the high bridge and leave over the low span. Return
// west through Northline, climb the pass, cross the bay both ways, then take
// the coasts, with a lap around the Speedway, and the westbound spans back to the ferry.
inline constexpr std::string_view Tour[] = {
    "S(-1088,1100)", "S(-900,1100)", "S(-900,1020)", "S(-1050,1020)", "S(-1200,1020)",
    "S(-1350,1020)", "S(-1500,1020)", "S(-1500,1100)", "QL", "QR", "S(-1500,1700)", "S(-2340,2200)",
    "S(-2340,2252)", "S(-2340,2432)", "S(-2340,3032)", "S(-1330,3496)", "S(-460,3619)", "S(660,3619)",
    "S(660,3396)", "S(615,3326)", "S(615,3136)", "SEL", "SER", "S(1000,3651)", "S(-800,3651)", "SWR",
    "S(-450,3496)", "S(650,3496)", "S(1350,3496)", "S(1530,3496)", "S(2340,3032)", "S(2340,2432)",
    "S(2340,2252)", "S(2340,2200)", "S(1500,1700)", "KR", "KL", "B.LE", "B.LW", "B.HE",
    "B.HC", "B.HW", "QL", "QR", "B.HW", "B.HC", "B.HE", "IR", "S(0,1700)", "S(0,1000)", "IL", "IR", "B.LW", "B.LE", "KR", "KL",
    "S(1500,1020)", "S(1500,740)", "S(1500,460)", "S(1500,180)", "M.E", "S(1500,-180)",
    "S(1500,-420)", "S(1500,-660)", "S(1500,-900)", "S(1500,-1150)", "NR", "NL",
    "S(1500,-1800)", "S(1030,-1800)",
    "S(900,-1800)", "S(900,-1525)", "S(900,-1375)", "S(900,-1150)", "S(900,-900)", "S(900,-660)", "S(900,-420)",
    "S(1200,-420)", "S(1500,-420)", "S(1800,-420)", "S(2100,-420)", "S(2430,-420)", "ER", "EL",
    "ERoff", "NLoff", "NRoff", "S(550,-1450)", "B.NE", "B.NW", "WRoff", "WR", "P.W", "S(-2900,-1623)", "S(-2900,-1854)",
    "S(-2293,-1630)", "S(-2037,-1630)", "P.PullIn", "P.View", "P.PullOut",
    "P.E", "S(2740,-420)", "EL", "ER", "S(2430,-420)", "S(2100,-420)", "S(1800,-420)", "S(1500,-420)", "S(1500,-180)",
    "M.E", "M.PE", "M.PW", "M.W", "S(-1500,-180)", "S(-1500,-420)", "S(-1700,-420)",
    "S(-1900,-420)", "S(-2100,-420)", "S(-2100,-180)", "S(-2100,180)", "S(-2100,320)",
    "S(-2100,460)", "S(-1950,460)", "S(-1800,460)", "S(-1650,460)", "S(-1500,460)",
    "S(-1500,320)", "S(-1500,180)", "M.W", "M.PW", "M.PE", "M.E", "S(1500,180)",
    "S(1500,460)", "S(1500,740)", "S(1500,1020)", "KL", "KR", "S(1500,1700)", "S(2340,2200)",
    "S(2650,2200)", "S(2616,2433)", "S(2490,2722)", "S(2490,2816)", "S(2490,3680)", "S(2490,3226)", "S(2490,2816)",
    "S(2490,2722)", "S(2616,2433)", "S(2650,2200)", "S(2900,85)", "P.E",
    "S(2740,-420)", "EL", "ER", "ELoff", "KLoff", "B.LE", "B.LW", "B.HE", "B.HC", "B.HW", "QRoff",
    "WLoff", "WL", "WR", "P.W", "S(-2900,390)", "S(-2900,1610)", "S(-2900,1940)",
    "S(-2340,2200)", "S(-1500,1700)", "QR", "QL", "S(-1500,1100)",
    "S(-1088,1100)", "S(-900,1100)"
};

inline bool tourItinerary(const City& city, Route& route) {
    route = {};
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
        if (route.nodes.back() == from) return false;
    }
    return true;
}

// Sample the actual lane at roughly one metre intervals. Carry the outer lane
// across the shared pavement instead of following the ramp axis into the median.
inline bool planTour(const City& city, Route& route, std::vector<float>& speed, std::vector<int>& gates) {
    if (!tourItinerary(city, route)) return false;
    speed.clear();
    gates.clear();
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
        if (count < 2) return false;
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
    return true;
}

// A driver may pass through a junction several times. Search only the next few metres.
inline int advanceTour(const std::vector<V3>& path, int at, V3 p) {
    const int end = std::min(at + 4, int(path.size()) - 1);
    for (int j = at+1; j <= end; ++j)
        if (len2(p - path[j]) < len2(p - path[at])) at = j;
    return at;
}

inline Controls driveTour(const Vehicle& v, const std::vector<V3>& path, const std::vector<float>& speed, int at) {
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
    // Let the bike unwind its lean before accelerating away from a tight exit.
    const int target = std::min(last, at+1);
    const int first = bike ? std::max(0,target-12) : target;
    const float error = *std::min_element(speed.begin()+first, speed.begin()+target+1) - velocity;
    return {.steer = steer, .throttle = sat(.2f * error),
            .brake = at + 1 >= last ? 1.f : sat(-.25f * error), .analog = true};
}
} // namespace night

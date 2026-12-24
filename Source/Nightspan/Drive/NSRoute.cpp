#include "NSWorld.h"
#include <functional>
#include <queue>
#include <tuple>

namespace night {

static float laneError(const Road& road, float offset, V2 tangent, V2 travel) {
    const float sign = !road.oneWay && dot(tangent, travel) < 0 ? -1.f : 1.f;
    float lateral = std::abs(offset - sign * road.laneOffset());
    for (int lane = 1; lane < road.lanes; ++lane)
        lateral = std::min(lateral, std::abs(offset - sign * road.laneOffset(lane)));
    // Compare heading over a car length as well as position within the lane.
    return lateral + 5.f * len(travel - tangent * sign);
}

// Wheel contact identifies the deck, but a crossing or slip road's centerline
// can be closer than our own. Only consider paved arms of the same junction.
Hit routeMatch(const City& city, V3 p, V2 travel, Hit support) {
    if (!support.valid()) return support;
    const Road& road = city.roads[support.road];
    const int node = support.s < .5f * road.length() ? road.a : road.b;
    if (node < 0) return support;
    const auto bucket = city.nearby.find(cellKey(cellCoord(p.x), cellCoord(p.y)));
    if (bucket == city.nearby.end()) return support;

    Hit best = support;
    float error = laneError(road, support.offset, unit(support.tangent.xy()), travel);
    for (Span span : bucket->second) {
        if (span.road == support.road) continue;
        const Road& arm = city.roads[span.road];
        if (arm.a != node && arm.b != node) continue;
        const int i = span.segment;
        const V2 a = arm.path[i].xy(), delta = arm.path[i + 1].xy() - a;
        const float run = len2(delta);
        const float along = dot(p.xy() - a, delta);
        if (run == 0 || along < 0 || along > run) continue;
        const float t = along / run;
        const V3 center = lerp(arm.path[i], arm.path[i + 1], t);
        const V2 gap = p.xy() - center.xy();
        if (len2(gap) > arm.halfWidth * arm.halfWidth) continue;
        const float s = lerp(arm.arc[i], arm.arc[i + 1], t);
        const V3 tangent = arm.tangent(s);
        const V2 axis = unit(tangent.xy());
        const float offset = cross(axis, gap);
        const float score = laneError(arm, offset, axis, travel);
        if (score >= error) continue;
        const float ground = arm.surface(s, offset).z;
        if (std::abs(ground - support.groundZ) > 1.f || std::abs(ground - p.z) > 1.f) continue;
        error = score;
        best = {span.road, i, center, tangent, s, offset, len(gap), arm.halfWidth, ground, arm.bank(s)};
    }
    return best;
}

static int routeEndpoint(const Road& road, float s) {
    if (s <= 0) return road.a;
    if (s >= road.length()) return road.b;
    return -1;
}

static V2 routeHeading(const Road& road, float s, bool forward) {
    const V2 tangent = unit(road.tangent(s).xy());
    return forward ? tangent : -tangent;
}

static float routeTurnSeconds(const Road& in, const Road& out, V2 approach, V2 departure, bool signal) {
    const float alignment = dot(approach, departure);
    // Opposing carriageways share a graph node at each bypass fork.
    const bool bypass = in.kind == Street::Express || out.kind == Street::Express;
    if (alignment < -0.85f || (bypass && alignment <= 0)) return std::numeric_limits<float>::infinity();
    const float delay = signal ? 5.f : 0.f;
    if (alignment > 0.9f) return delay;
    return delay + (cross(approach, departure) > 0 ? 2.f : 4.f) * (1.f - alignment);
}

static float firstExitSeconds(const City& city, int node, const Road& in, const Road& out,
                              V2 approach, float remaining, float speed, bool changeLane) {
    constexpr float missed = std::numeric_limits<float>::infinity();
    const float available = remaining - junctionSetback(city, in, node);
    const float changeSeconds = changeLane ? 4.f : 0.f;
    if (changeLane && available < changeSeconds * std::max(speed, in.limit)) return missed;

    // Allow one second to react, then brake at 5 m/s². At a T with no
    // through road the driver must still take the turn from their lane.
    const float target = in.kind == Street::Express ? out.limit : 8.f;
    if (speed > target && available < speed + (speed * speed - target * target) / 10.f) {
        for (int id : city.nodes[node].roads) {
            const Road& arm = city.roads[id];
            if (arm.oneWay && arm.a != node) continue;
            if (&arm != &out && dot(approach, arm.outwardAxis(node)) > .9f) return missed;
        }
    }
    return changeSeconds;
}

static void appendRouteSpan(Route& route, const Road& road, float begin, float end) {
    if (begin < end) {
        auto it = std::upper_bound(road.arc.begin(), road.arc.end(), begin);
        for (; it != road.arc.end() && *it < end; ++it)
            route.line.push_back(road.path[it - road.arc.begin()]);
    } else {
        auto it = std::lower_bound(road.arc.begin(), road.arc.end(), begin);
        while (it != road.arc.begin() && *--it > end)
            route.line.push_back(road.path[it - road.arc.begin()]);
    }
    route.line.push_back(road.at(end));
}

Route routeTo(const City& city, V3 from, float yaw, V3 to, float speed) {
    const Hit start = routeMatch(city, from, dir(yaw), city.sample(from));
    Hit goal = city.sample(to);
    if (!start.valid() || !goal.valid()) return {};

    // The pass and its turnout share a fork. Use the same station on the
    // turnout only if it reaches the stop within Navigation's arrival bounds.
    const Road& entry = city.roads[start.road];
    const Road& pass = city.roads[goal.road];
    if (entry.oneWay && entry.deck == Deck::Ground && pass.kind == Street::Ridge &&
        entry.a == pass.a && goal.s < entry.length()) {
        const V3 stop = entry.at(goal.s);
        if (atStop({from.xy(), start.groundZ}, to)) goal = start;
        else if (start.s < goal.s && atStop(stop, to)) goal = city.sample(stop, start.road);
    }

    const int startNode = routeEndpoint(entry, start.s);
    const int goalNode = routeEndpoint(city.roads[goal.road], goal.s);
    if ((start.road == goal.road && start.s == goal.s) || (startNode >= 0 && startNode == goalNode)) {
        Route here;
        here.line.push_back(start.p);
        here.roads.push_back(start.road);
        if (startNode >= 0) here.nodes.push_back(startNode);
        return here;
    }

    float topSpeed = 1.f;
    for (const Road& road : city.roads) topSpeed = std::max(topSpeed, road.limit);

    // Keep the initial approach separate across straight road seams. A later
    // visit from around the block can still reach an initially missed turn.
    struct Arrival {
        double seconds = std::numeric_limits<double>::infinity();
        int previous = -1, road = -1, node = -1;
        float begin = 0, end = 0, run = 0;
    };
    const int partial = 2 * static_cast<int>(city.roads.size());
    const int origin = 2 * partial;
    const int target = origin + 1;
    std::vector<Arrival> arrivals(target + 1);
    using Entry = std::tuple<double, double, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
    arrivals[origin] = {0, -1, -1, startNode};
    open.emplace(0, 0, origin);

    while (!open.empty()) {
        const auto [estimate, elapsed, current] = open.top();
        open.pop();
        if (current == target) break;
        const Arrival& last = arrivals[current];
        if (elapsed != last.seconds) continue;
        const V2 approach = current == origin ? dir(yaw) :
            routeHeading(city.roads[last.road], last.end, last.begin < last.end);

        auto visit = [&](int id, bool forward) {
            const Road& road = city.roads[id];
            if ((!forward && road.oneWay) || road.limit <= 0) return;
            if (id == last.road && forward != (last.begin < last.end)) return;
            const float begin = last.node < 0 ? start.s : (forward ? 0.f : road.length());
            const int exit = forward ? road.b : road.a;
            const bool finishesInside = goalNode < 0 && id == goal.road &&
                                        (forward ? goal.s > begin : goal.s < begin);
            const float end = finishesInside ? goal.s : (forward ? road.length() : 0.f);
            if (begin == end) return;

            const V2 departure = routeHeading(road, begin, forward);
            double seconds = elapsed + std::abs(end - begin) / road.limit;
            bool initial = current >= partial;
            if (current == origin) {
                const float alignment = clamp(dot(approach, departure), -1.f, 1.f);
                if (alignment < -.5f) {
                    // Never replace a missed exit with a U-turn across lanes.
                    // Keep the only way out of a dead end or a wrong-way ramp.
                    const bool forced = city.apron(entry) || (entry.oneWay && startNode < 0);
                    if (!forced && (speed > 3.f || startNode >= 0 || entry.lanes > 1 ||
                                    entry.deck != Deck::Ground)) return;
                    initial = false;
                }
                seconds += 6.f * (1.f - alignment);
            } else {
                const Road& in = city.roads[last.road];
                seconds += routeTurnSeconds(in, road, approach, departure, city.nodes[last.node].signal);
            }
            if (initial && last.node >= 0) {
                const Road& in = current == origin ? entry : city.roads[last.road];
                const float turn = cross(approach, departure);
                const bool fork = in.kind == Street::Express && road.kind == Street::Ramp;
                if (fork || std::abs(turn) > .35f) {
                    // Match traffic's inner left and outer right lanes. A
                    // centerline waypoint gives no evidence of a lane.
                    const bool outer = std::abs(start.offset) >= entry.laneDivider();
                    const bool change = city.nodes[last.node].roads.size() > 2 && in.lanes > 1 &&
                        entry.lanes > 1 && start.offset != 0 && outer != (fork || turn > 0);
                    seconds += firstExitSeconds(city, last.node, in, road, approach, last.run, speed, change);
                    initial = false;
                }
            }

            const bool finished = finishesInside || exit == goalNode;
            const int base = (initial ? partial : 0) + 2 * id;
            const int next = finished ? target : base + !forward;
            if (seconds >= arrivals[next].seconds) return;
            arrivals[next] = {seconds, current, id, finishesInside ? -1 : exit, begin, end,
                              last.run + std::abs(end - begin)};
            const float remaining = finished ? 0.f : len(city.nodes[exit].p - goal.p) / topSpeed;
            open.emplace(seconds + remaining, seconds, next);
        };

        if (last.node < 0) {
            visit(start.road, true);
            visit(start.road, false);
        } else {
            for (int id : city.nodes[last.node].roads) {
                const Road& road = city.roads[id];
                if (road.a == last.node) visit(id, true);
                if (road.b == last.node) visit(id, false);
            }
        }
    }

    if (arrivals[target].previous < 0) return {};
    std::vector<int> steps;
    for (int i = target; i != origin; i = arrivals[i].previous) steps.push_back(i);

    Route route;
    route.line.push_back(start.p);
    if (startNode >= 0) route.nodes.push_back(startNode);
    for (auto it = steps.rbegin(); it != steps.rend(); ++it) {
        const Arrival& step = arrivals[*it];
        route.roads.push_back(step.road);
        if (step.node >= 0) route.nodes.push_back(step.node);
        appendRouteSpan(route, city.roads[step.road], step.begin, step.end);
    }
    route.line.back() = goal.p;
    double meters = 0;
    for (std::size_t i = 1; i < route.line.size(); ++i) meters += len(route.line[i] - route.line[i - 1]);
    route.distance = static_cast<float>(meters);
    return route;
}

Route routeTo(const City& city, V3 from, float yaw, V3 to) {
    return routeTo(city, from, yaw, to, 0.f);
}

} // namespace night

#include "NSGame.h"
#include "NSSkyport.h"
#include "NSSpeedway.h"
#include <iterator>

namespace night {

const std::array<Destination,ZoneNames.size()>& destinations() {
    // Arrival stations are inside road spans so either approach can reach them.
    static const std::array<Destination,ZoneNames.size()> stops{{
        {std::string(zoneName(Zone::Crown)),      {-1410, -420,   6}}, // Exchange plaza
        {std::string(zoneName(Zone::Lantern)),    {-1684,  600,   6}}, // Market stalls
        {std::string(zoneName(Zone::WestQuay)),   {-1002, 1100,   6}}, // Ferry forecourt
        {std::string(zoneName(Zone::Breakwater)), { -195, 1000,   6}}, // Seawall below the radar
        {std::string(zoneName(Zone::Kiln)),       {  961, 1020,   6}}, // Port Road return bay
        {std::string(zoneName(Zone::Helix)),      { 1420, -660,   6}}, // Orbital Road
        {std::string(zoneName(Zone::Northline)),  {  900,-1258,   6}}, // Station entrance
        {std::string(zoneName(Zone::Highbank)),   {-1284,-1330, 108}}, // Beacon beside the turnout
        {std::string(zoneName(Zone::Skyport)),    skyport::placed(100,3520,6)}, // Airfield Road, opposite the empty runways
        {std::string(zoneName(Zone::Speedway)),   {speedway::Start.x,speedway::SouthRoad,6}}, // Grandstand Road, behind the main stand
    }};
    return stops;
}

// No street reaches the dock. From the end of Ferry Street the way goes on along the waterfront, over the open quay.
std::span<const V2> quayLane(const Destination& stop) {
    static constexpr std::array<V2,12> lane{{{-896,1101},{-868,1118},{-852,1134},{-842,1156},{-836,1174},{-822,1180},
                                             {-814,1210},{-786,1232},{-786,1430},{-804,1940},{-802,1974},GaragePads[DockPad].pad.p.xy()}};
    if (stop.seat >= 0 || stop.name != GaragePads[DockPad].name) return {};
    return lane;
}

namespace {

Hit supportedRoad(const City& city, const Vehicle& car) {
    if (std::none_of(car.wheels.begin(), car.wheels.end(), [](const Wheel& wheel) { return wheel.contact; })) return {};
    const Hit support = city.sample(car.p, car.road);
    if (!support.valid() || support.distance > support.halfWidth + .5f ||
        std::abs(car.p.z - support.groundZ) > 1.f) return {};
    return support;
}

// routeTo can include a junction at either endpoint. Only the N-1
// interior nodes join consecutive roads and generate turn instructions.
std::span<const int> routeJoins(const City& city, const Route& route) {
    auto nodes = std::span(route.nodes);
    const auto count = route.roads.size() - 1;
    if (nodes.size() > count && len2(city.nodes[nodes.back()].p - route.line.back()) < .0001f)
        nodes = nodes.first(nodes.size() - 1);
    return nodes.last(count);
}

std::string_view streetName(const City& city, const Route& route, std::size_t leg) {
    // Skip compact interchange IDs such as NRoff, but keep named ramps.
    while (leg < route.roads.size()) {
        const Road& road = city.roads[route.roads[leg++]];
        if (road.kind != Street::Ramp || road.name.find(' ') != std::string::npos) return road.name;
    }
    return {};
}

float maneuver(const Road& in, const Road& out, V2 approach, V2 departure) {
    const float angle = std::atan2(cross(approach, departure), dot(approach, departure));
    // Show the signed turn at a ramp's street entrance. Only the nearly
    // tangent departure from a through lane needs a synthetic fork cue.
    if (out.kind == Street::Ramp && in.kind == Street::Express && std::abs(angle) < radians(20))
        return radians(35);
    return angle;
}

// A detour can approach the destination road from its far end. On the
// original approach, let a lane or speed change end the cooldown.
constexpr float AwaitingExit = std::numeric_limits<float>::infinity();

bool bypassesGoal(const City& city, const Route& route) {
    if (route.roads.size() < 3 || route.roads.front() == route.roads.back() ||
        route.roads[1] == route.roads.back()) return false;
    const int node = routeJoins(city, route).front();
    const Road& out = city.roads[route.roads.back()];
    return out.a == node || (!out.oneWay && out.b == node);
}

bool exitReady(const City& city, const Route& route, const Hit& here, const Vehicle& player) {
    const int node = routeJoins(city, route).front();
    const Road& in = city.roads[here.road];
    const Road& out = city.roads[route.roads.back()];
    const bool forward = in.b == node;
    const float distance = forward ? in.length() - here.s : here.s;
    const float available = distance - junctionSetback(city, in, node);
    if (available <= 0 || dot(player.travelHeading(), here.tangent.xy()) * (forward ? 1.f : -1.f) < .8f) return false;

    // Match firstExitSeconds' lane-change and braking budgets. When too
    // close to change lanes, wait until the car clears the divider.
    const float speed = len(player.velocity.xy());
    const V2 approach = -in.outwardAxis(node);
    if (in.lanes > 1 && available < 4.f * std::max(speed, in.limit)) {
        const float turn = maneuver(in, out, approach, out.outwardAxis(node));
        const float lateral = forward ? here.offset : -here.offset;
        const float clearance = (lateral - in.laneDivider()) * (turn > 0 ? 1.f : -1.f);
        if (lateral <= 0 || clearance < .5f * spec(player.model).width) return false;
    }
    const float target = in.kind == Street::Express ? out.limit : 8.f;
    if (speed <= target || available >= speed + (speed * speed - target * target) / 10.f) return true;
    // At a T with no through lane the driver must turn either way.
    const auto& arms = city.nodes[node].roads;
    return std::none_of(arms.begin(), arms.end(), [&](int id) {
        const Road& arm = city.roads[id];
        return id != route.roads.back() && (!arm.oneWay || arm.a == node) &&
               dot(approach, arm.outwardAxis(node)) > .9f;
    });
}

std::ptrdiff_t goalSegments(const Road& road, float station, bool forward) {
    const auto& arc = road.arc;
    return forward ? std::lower_bound(arc.begin(), arc.end(), station) - arc.begin()
                   : arc.end() - std::upper_bound(arc.begin(), arc.end(), station);
}

// While the runner stays on the last road, move the end of the line with them.
// Only crossing a bend changes which road vertices belong on that line.
bool followRunner(Navigation& nav, const City& city, const Hit& here, const Hit& goal, float station) {
    Route& route = nav.route;
    if (goal.road != route.roads.back()) return false;
    const Road& road = city.roads[goal.road];
    const auto joins = routeJoins(city, route);
    const float begin = joins.empty() ? city.sample(route.line.front(), goal.road).s :
                        road.a == joins.back() ? 0.f : road.length();
    const bool forward = begin < station;
    const auto segments = goalSegments(road, station, forward);
    const auto start = joins.empty() ? 0 : std::ssize(route.line) - 1 - segments;
    if (start < std::ssize(joins) || (forward ? goal.s <= begin : goal.s >= begin)) return false;
    // After passing the runner a one-way street may require a trip around the block.
    if (here.road == goal.road && std::ptrdiff_t(nav.cursor) >= start &&
        (forward ? here.s >= goal.s : here.s <= goal.s)) return false;
    if (len2(route.line.back() - goal.p) == 0) return true;
    if (station <= 0 || station >= road.length() || goal.s <= 0 || goal.s >= road.length()) return false;
    if (segments == goalSegments(road, goal.s, forward)) {
        route.line.back() = goal.p;
    } else {
        route.line.resize(start + 1);
        appendRouteSpan(route, road, begin, goal.s);
    }
    route.distance += forward ? goal.s - station : station - goal.s;
    return true;
}

// routeTo keeps the interior vertices of each road in travel order. Count
// back from the destination to locate the current leg even on a route that
// visits a road twice. The first road can start midway through its path.
std::size_t currentLeg(const City& city, const Navigation& nav, float goalStation,
                       std::ptrdiff_t& start) {
    const Route& route = nav.route;
    const auto joins = routeJoins(city, route);
    start = std::ssize(route.line) - 1;
    for (std::size_t i = joins.size(); ; --i) {
        const Road& road = city.roads[route.roads[i]];
        if (i == joins.size()) {
            const bool forward = i ? road.a == joins.back() :
                city.sample(route.line.front(), route.roads.front()).s < goalStation;
            start -= goalSegments(road, goalStation, forward);
        } else {
            start -= std::ssize(road.path) - 1;
        }
        if (i == 0 || start <= static_cast<std::ptrdiff_t>(nav.cursor)) return i;
    }
}

void upcoming(Navigation& nav, const City& city, std::size_t leg, float distance,
              float goalStation, bool turnBack) {
    const Route& route = nav.route;
    const auto joins = routeJoins(city, route);
    nav.turnAngle = turnBack ? Pi : 0.f;
    nav.turnDistance = 0;
    std::string_view street = streetName(city, route, turnBack ? leg : route.roads.size() - 1);

    for (std::size_t i = leg; i < joins.size(); ++i) {
        const Road& in = city.roads[route.roads[i]];
        const Road& out = city.roads[route.roads[i + 1]];
        if (nav.turnAngle == 0) {
            const float angle = maneuver(in, out, -in.outwardAxis(joins[i]), out.outwardAxis(joins[i]));
            if (std::abs(angle) >= radians(20)) {
                nav.turnAngle = angle;
                nav.turnDistance = std::max(0.f, distance);
                street = streetName(city, route, i + 1);
            }
        }
        if (i + 1 == joins.size())
            distance += out.a == joins[i] ? goalStation : out.length() - goalStation;
        else
            distance += out.length();
    }
    nav.remaining = std::max(0.f, distance);
    if (nav.turnAngle == 0) nav.turnDistance = nav.remaining;
    if (nav.nextStreet != street) nav.nextStreet = street;
}

void directions(Navigation& nav, const City& city, const Hit& here, V2 heading,
                std::size_t leg, std::ptrdiff_t start, float goalStation) {
    const auto joins = routeJoins(city, nav.route);
    const Road& current = city.roads[here.road];
    const bool forward = leg < joins.size() ? current.b == joins[leg] :
                         leg > 0 ? current.a == joins.back() : here.s < goalStation;
    const auto segment = forward ? here.segment : std::ssize(current.path) - 2 - here.segment;
    nav.cursor = std::clamp<std::ptrdiff_t>(start + segment, 0, std::ssize(nav.route.line) - 2);
    const float alignment = dot(heading, unit(here.tangent.xy())) * (forward ? 1.f : -1.f);
    const bool turnBack = !current.oneWay && current.kind != Street::Express &&
                          alignment < (nav.turnAngle == Pi ? -.25f : -.8f);
    const float end = leg == joins.size() ? goalStation : forward ? current.length() : 0.f;
    upcoming(nav, city, leg, forward ? end - here.s : here.s - end, goalStation, turnBack);
}

// On overlapping ground branches keep the route until the driver leaves
// its pavement. A parallel turnout may also reach the same final stop.
Hit branchMatch(const City& city, const Navigation& nav, std::size_t leg, const Hit& here,
                V3 position, V2 travel, float goalStation, V3 target) {
    const Road& actual = city.roads[here.road];
    if (actual.deck != Deck::Ground) return here;
    const auto& roads = nav.route.roads;
    const bool turnout = actual.oneWay && leg + 2 >= roads.size();
    const int id = turnout ? roads.back() : roads[leg];
    const Road& planned = city.roads[id];
    if (id == here.road || planned.deck != Deck::Ground ||
        (!city.branch(planned) && !city.branch(actual))) return here;
    const int node = actual.a == planned.a || actual.a == planned.b ? actual.a : actual.b;
    if (node < 0 || (node != planned.a && node != planned.b) ||
        dot(planned.outwardAxis(node), actual.outwardAxis(node)) < .9f) return here;

    const float distance = actual.a == node ? here.s : actual.length() - here.s;
    if (distance > planned.length()) return here;
    const float s = planned.a == node ? distance : planned.length() - distance;
    const float projection = s + dot(position - planned.at(s), planned.tangent(s));
    const V3 center = planned.at(projection);
    if (std::abs(center.z - here.p.z) > 1.f) return here;
    if (len(position.xy() - center.xy()) > planned.halfWidth) {
        const float end = planned.a == node ? goalStation : planned.length() - goalStation;
        if (!turnout || actual.a != node || dot(travel, here.tangent.xy()) <= 0 ||
            !atStop(actual.at(end), target)) return here;
    }
    const Hit projected = city.sample(center, id);
    return projected.road == id ? projected : here;
}

// An exit can cross the through lanes before the pavement separates. Project
// onto the planned arm without advancing the cursor or clearing the turn cue.
bool trackFork(Navigation& nav, const City& city, std::size_t leg, const Hit& here,
               V3 position, float goalStation) {
    const int node = routeJoins(city, nav.route)[leg];
    const Road& planned = city.roads[nav.route.roads[leg + 1]];
    const Road& actual = city.roads[here.road];
    if (actual.a != node && (actual.b != node || actual.oneWay)) return false;
    if (dot(planned.outwardAxis(node), actual.outwardAxis(node)) < .9f) return false;
    const float distance = actual.a == node ? here.s : actual.length() - here.s;
    if (distance >= planned.length()) return false;
    const bool forward = planned.a == node;
    const float s = forward ? distance : planned.length() - distance;
    const V3 center = planned.at(s);
    if (std::abs(center.z - here.p.z) > 1.f) return false;
    const float correction = dot(position - center, planned.tangent(s));
    const float progress = std::max(0.f, distance + (forward ? correction : -correction));
    upcoming(nav, city, leg, -progress, goalStation, false);
    return len(center.xy() - here.p.xy()) < planned.halfWidth + actual.halfWidth;
}

// False where it is still the streets' turn.
bool alongQuay(Navigation& nav, const Vehicle& player, const Hit& support, bool arrived) {
    const Garage& dock = GaragePads[DockPad];
    const auto lane = quayLane(nav.pin);
    if (lane.empty()) return false;
    const V3 p = player.p;
    if (!arrived && (support.valid() || p.x < -1480 || p.y < 1108 || p.y > 2150 || std::abs(p.z-dock.pad.p.z) > 1.5f)) return false;
    std::size_t leg = 1;
    float nearest = 1e9f;
    for (std::size_t i = 1; i < lane.size(); ++i) {
        const V2 along = lane[i]-lane[i-1], from = p.xy()-lane[i-1];
        const float off = len2(from-along*clamp(dot(from, along)/len2(along), 0, 1));
        if (off < nearest) nearest = off, leg = i;
    }
    // Close to a bend the way on is the next leg.
    if (leg+1 < lane.size() && len2(p.xy()-lane[leg]) < 8.f*8.f) ++leg;
    auto& line = nav.route.line;
    nav.route.roads.clear();
    nav.route.nodes.clear();
    line.assign(1, p);
    for (; leg < lane.size(); ++leg) line.push_back({lane[leg], dock.pad.p.z});
    nav.cursor = 0;
    nav.cooldown = nav.remaining = 0;
    for (std::size_t i = 1; i < line.size(); ++i) nav.remaining += len(line[i]-line[i-1]);
    nav.route.distance = nav.remaining;
    const float off = wrapAngle(heading((line[1]-p).xy())-heading(player.travelHeading()));
    const bool ahead = std::abs(off) < radians(20);
    nav.turnAngle = ahead ? 0.f : off;
    nav.turnDistance = ahead ? nav.remaining : 0.f;
    nav.nextStreet = dock.name;
    return true;
}

} // namespace

float Navigation::quay() const {
    if (destination != Custom || route.roads.empty()) return 0;
    const auto lane = quayLane(pin);
    float length = 0;
    for (std::size_t i = 1; i < lane.size(); ++i) length += len(lane[i]-lane[i-1]);
    return length;
}

const Destination* Navigation::goal() const {
    if (destination == Custom) return &pin;
    const auto index = static_cast<std::size_t>(destination);
    return index < destinations().size() ? &destinations()[index] : nullptr;
}

void Navigation::choose(int index, const City& city, const Vehicle& player) {
    const Destination waypoint = pin;
    *this = {};
    if (index == Custom) pin = waypoint;
    destination = index;
    if (!goal()) {
        destination = -1;
        return;
    }
    update(city, player, 0.f);
}

void Navigation::update(const City& city, const Vehicle& player, float dt, const Vehicle* runner) {
    const Destination* stop = goal();
    if (!stop) return;
    const auto clearRoute = [&] {
        Destination there = std::move(pin);
        *this = {};
        pin = std::move(there);
        if (runner) destination = Custom;
    };
    // A friend can stand anywhere. In a Chase only a tag ends the pursuit.
    if (!runner && stop->seat >= 0 && len2(player.p.xy()-stop->p.xy()) < 20.f*20.f && std::abs(player.p.z-stop->p.z) < 2.f) {
        clearRoute();
        return;
    }
    const Hit support = supportedRoad(city, player);
    Hit escape;
    V3 target = stop->p;
    if (runner) {
        const Hit road = supportedRoad(city, *runner);
        if (!support.valid() || !road.valid() || player.overboard || player.freeMotion() || player.onLoop() ||
            runner->overboard || runner->freeMotion() || runner->onLoop()) {
            if (!route.roads.empty()) clearRoute();
            return;
        }
        // Match the runner's lane and deck before asking the graph for the way there.
        escape = routeMatch(city, runner->p, runner->travelHeading(), road);
        target = escape.p;
    } else {
        if (destination == Custom && pin.name == GaragePads[DockPad].name && len2(player.p-GaragePads[DockPad].pad.p) < 8.f*8.f) {
            clearRoute();
            return;
        }
        if (destination == Custom && alongQuay(*this, player, support, false)) return;
        if (!support.valid()) return;
        // At the same station on divided roads, the far lanes can be more than
        // 12 m apart. Require the same road and a nearby station on that deck.
        bool arrived = atStop({player.p.xy(), support.groundZ}, target);
        if (!arrived && support.halfWidth>6.f && len2(player.p.xy()-target.xy())<26.f*26.f &&
            std::abs(support.groundZ-target.z)<2.f) {
            const Hit there = city.sample(target,support.road);
            arrived = there.road==support.road && there.distance<=there.halfWidth+.5f &&
                      std::abs(support.s-there.s)<12.f && std::abs(there.groundZ-target.z)<1.f;
        }
        if (arrived) {
            if (destination == Custom && alongQuay(*this, player, support, true)) return;
            clearRoute();
            return;
        }
    }

    const V2 travel = player.travelHeading();
    if (cooldown < 0) {
        cooldown = std::min(0.f, cooldown + dt);
        if (cooldown < 0) return;
    }
    Hit here = routeMatch(city, player.p, travel, support);
    std::ptrdiff_t start = 0;
    age += dt;
    const float speed = len(player.velocity.xy());
    float station = route.roads.empty() ? 0.f : city.sample(route.line.back(), route.roads.back()).s;
    bool moved = false;
    if ((runner || stop->seat >= 0) && !route.roads.empty()) {
        const V3 shift = target - route.line.back();
        const bool canRetry = age >= .18f;
        const bool betweenTurns = age > .5f+1.5f*smooth(180,800,remaining) && (speed < 3.f || turnDistance > 4*speed);
        if (!runner) {
            moved = betweenTurns && len2(shift) > 15.f*15.f;
        } else if (len2(shift) > 30.f*30.f || std::abs(shift.z) > 2.f) {
            moved = true; // A reset can put the runner on a different deck.
        } else if (followRunner(*this, city, here, escape, station)) {
            station = escape.s;
            // Drop a trip around the block if the driver turns back toward the runner.
            const bool turnedBack = canRetry && turnAngle == Pi && here.road == escape.road &&
                                    (station - here.s) * dot(travel, here.tangent.xy()) > 0;
            const bool alongStreet = betweenTurns && len2(runner->velocity.xy()) * age * age > 15.f*15.f;
            moved = route.roads.size() > 1 && (turnedBack || alongStreet);
        } else {
            // The two arms of a fork can trade the same strip of pavement for a few frames.
            // After a turn or overtake, refresh even if the current instruction is "Now".
            moved = canRetry && (escape.road == route.roads.back() || len2(shift) > .0001f);
        }
    }
    if (!route.roads.empty() && !moved) {
        std::size_t leg = currentLeg(city, *this, station, start);
        if (here.road != route.roads[leg])
            here = branchMatch(city, *this, leg, here, player.p, travel, station, target);
        if (here.road != route.roads[leg] && leg + 1 < route.roads.size()) {
            if (here.road == route.roads[leg + 1]) {
                start += std::ssize(city.roads[route.roads[leg]].path) - 1;
                ++leg;
            } else if (trackFork(*this, city, leg, here, player.p, station)) {
                cooldown = 0;
                return;
            }
        }
        if (here.road == route.roads[leg]) {
            if (leg != 0 || cooldown != AwaitingExit) {
                cooldown = 0;
            } else if (exitReady(city, route, here, player)) {
                // Consume the retry even if the planner keeps the detour.
                cooldown = 0;
                Route direct = routeTo(city, player.p, heading(travel), target, speed);
                if (direct.roads.size() == 2 && direct.roads.front() == here.road &&
                    direct.roads.back() == route.roads.back()) {
                    route = std::move(direct);
                    cursor = 0;
                    currentLeg(city, *this, station, start);
                }
            }
            directions(*this, city, here, travel, leg, start, station);
            return;
        }
        // A brief crossing of another road's axis must not run A* again.
        if (cooldown == AwaitingExit) cooldown = 0;
        cooldown += dt;
        if (cooldown < (runner ? .15f : .3f)) return;
        const Road& actual = city.roads[here.road];
        if (here.s < junctionSetback(city, actual, actual.a) ||
            actual.length() - here.s < junctionSetback(city, actual, actual.b)) return;
    }

    age = 0;
    // The turn that is already announced stays possible at the speed the driver will have braked to.
    const bool announced = moved && (!runner || (turnAngle != 0 && turnAngle != Pi));
    const float pace = announced ? std::min(speed, std::sqrt(89.f+10.f*std::max(0.f, turnDistance-25.f))-5.f) : speed;
    Route replacement = routeTo(city, player.p, heading(travel), target, pace);
    if (replacement.roads.empty() || replacement.line.size() < 2) {
        if (runner) {
            clearRoute();
            cooldown = -.25f;
        } else if (!moved) cooldown = -1.f;
        return;
    }
    route = std::move(replacement);
    cursor = 0;
    cooldown = 0;
    station = city.sample(route.line.back(), route.roads.back()).s;
    if (here.road == route.roads.front()) {
        currentLeg(city, *this, station, start);
        directions(*this, city, here, travel, 0, start, station);
        if (bypassesGoal(city, route) && !exitReady(city, route, here, player))
            cooldown = AwaitingExit;
    } else {
        // A route chosen on a junction can start directly on the outgoing edge.
        const V2 startHeading = unit((route.line[1] - route.line[0]).xy());
        const Road& first = city.roads[route.roads.front()];
        const float angle = maneuver(city.roads[here.road], first, travel, startHeading);
        if (std::abs(angle) < radians(20)) {
            upcoming(*this, city, 0, route.roads.size() == 1 ? route.distance : first.length(), station, false);
        } else {
            remaining = route.distance;
            turnDistance = 0;
            turnAngle = angle;
            nextStreet = streetName(city, route, 0);
        }
    }
}

} // namespace night

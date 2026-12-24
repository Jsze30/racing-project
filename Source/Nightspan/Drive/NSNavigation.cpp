#include "NSGame.h"
#include <iterator>

namespace night {

const std::array<Destination,8>& destinations() {
    // Arrival stations are inside road spans so either approach can reach them.
    static const std::array<Destination,8> stops{{
        {zoneName(Zone::Crown),      {-1410, -420,   6}}, // Exchange plaza
        {zoneName(Zone::Lantern),    {-1684,  600,   6}}, // Market stalls
        {zoneName(Zone::WestQuay),   {-1002, 1100,   6}}, // Ferry forecourt
        {zoneName(Zone::Breakwater), { -195, 1000,   6}}, // Seawall below the radar
        {zoneName(Zone::Kiln),       {  961, 1020,   6}}, // Port Road return bay
        {zoneName(Zone::Helix),      { 1420, -660,   6}}, // Orbital Road
        {zoneName(Zone::Northline),  {  900,-1258,   6}}, // Station entrance
        {zoneName(Zone::Highbank),   {-1284,-1330, 108}}, // Beacon beside the turnout
    }};
    return stops;
}

namespace {

bool hasContact(const Vehicle& player) {
    return std::any_of(player.wheels.begin(), player.wheels.end(),
                       [](const Wheel& wheel) { return wheel.contact; });
}

V2 travelHeading(const Vehicle& player) {
    if (player.speed() > 3.f) return unit(player.velocity.xy());
    return dir(player.yaw);
}

V2 awayFrom(const Road& road, int node) {
    return road.a == node ? road.tangent(0).xy() : -road.tangent(road.length()).xy();
}

bool insideJunction(const City& city, const Hit& hit) {
    const Road& road = city.roads[hit.road];
    const float edge = std::min(hit.s, road.length() - hit.s);
    if (edge >= 75.f) return false;
    const int node = hit.s < road.length() * .5f ? road.a : road.b;
    const V2 direction = awayFrom(road, node);
    for (int id : city.nodes[node].roads) {
        if (id == hit.road) continue;
        const Road& other = city.roads[id];
        if (edge < other.halfWidth + 2.f) return true;
        // The ramp axis crosses the outer through lane. The garage taper
        // and lookout have shorter shared sections with the same ambiguity.
        const bool ramp = road.kind == Street::Ramp || other.kind == Street::Ramp;
        if ((ramp || edge < 44.f) && dot(direction, awayFrom(other, node)) > .98f) return true;
    }
    return false;
}

std::string_view streetName(const City& city, const Route& route, std::size_t leg) {
    // Ramp names are internal IDs. Name the road they serve.
    if (city.roads[route.roads[leg]].kind == Street::Ramp && leg + 1 < route.roads.size()) ++leg;
    return city.roads[route.roads[leg]].name;
}

float maneuver(const Road& in, const Road& out, int node) {
    // A slip road starts almost tangent to the through lane. Indicate
    // the right fork even when the first sampled segment looks straight.
    if (in.kind == Street::Express && out.kind == Street::Ramp) return radians(35);
    const V2 approach = -awayFrom(in, node);
    const V2 departure = awayFrom(out, node);
    return std::atan2(cross(approach, departure), dot(approach, departure));
}

// routeTo keeps the interior vertices of each road in travel order. Count
// back from the destination to locate the current leg even on a route that
// visits a road twice. The first road can start midway through its path.
std::size_t currentLeg(const City& city, const Navigation& nav, float goalStation,
                       std::ptrdiff_t& start) {
    const Route& route = nav.route;
    const auto joins = std::span(route.nodes).last(route.roads.size() - 1);
    start = std::ssize(route.line) - 1;
    for (std::size_t i = joins.size(); ; --i) {
        const Road& road = city.roads[route.roads[i]];
        if (i == joins.size()) {
            const bool forward = i ? road.a == joins.back() :
                city.sample(route.line.front(), route.roads.front()).s < goalStation;
            const auto& arc = road.arc;
            start -= forward ? std::lower_bound(arc.begin(), arc.end(), goalStation) - arc.begin()
                             : arc.end() - std::upper_bound(arc.begin(), arc.end(), goalStation);
        } else {
            start -= std::ssize(road.path) - 1;
        }
        if (i == 0 || start <= static_cast<std::ptrdiff_t>(nav.cursor)) return i;
    }
}

void directions(Navigation& nav, const City& city, const Hit& here, V2 heading,
                std::size_t leg, std::ptrdiff_t start, float goalStation) {
    const Route& route = nav.route;
    // routeTo includes the start node only for a junction start. All eight
    // destinations are mid-road, so the last N-1 nodes join the N roads.
    const auto joins = std::span(route.nodes).last(route.roads.size() - 1);
    const Road& current = city.roads[route.roads[leg]];
    const bool forward = leg < joins.size() ? current.b == joins[leg] :
                         leg > 0 ? current.a == joins.back() : here.s < goalStation;
    const auto segment = forward ? here.segment : std::ssize(current.path) - 2 - here.segment;
    nav.cursor = std::clamp<std::ptrdiff_t>(start + segment, 0, std::ssize(route.line) - 2);
    const float alignment = dot(heading, unit(here.tangent.xy())) * (forward ? 1.f : -1.f);
    const bool turnBack = !current.oneWay && current.kind != Street::Express &&
                          alignment < (nav.turnAngle == Pi ? -.25f : -.8f);
    nav.turnAngle = turnBack ? Pi : 0.f;
    nav.turnDistance = 0;
    std::string_view street = turnBack ? current.name : city.roads[route.roads.back()].name;

    float distance = forward ? current.length() - here.s : here.s;
    for (std::size_t i = leg; i < joins.size(); ++i) {
        const Road& in = city.roads[route.roads[i]];
        const Road& out = city.roads[route.roads[i + 1]];
        if (nav.turnAngle == 0) {
            const float angle = maneuver(in, out, joins[i]);
            if (std::abs(angle) >= radians(20)) {
                nav.turnAngle = angle;
                nav.turnDistance = distance;
                street = streetName(city, route, i + 1);
            }
        }
        distance += out.length();
    }
    const Road& last = city.roads[route.roads.back()];
    const bool finishForward = joins.empty() ? forward : last.a == joins.back();
    distance -= finishForward ? last.length() - goalStation : goalStation;
    nav.remaining = std::max(0.f, distance);
    if (nav.turnAngle == 0) nav.turnDistance = nav.remaining;
    if (nav.nextStreet != street) nav.nextStreet = street;
}

} // namespace

void Navigation::choose(int index, const City& city, const Vehicle& player) {
    *this = {};
    if (index < 0 || index >= static_cast<int>(destinations().size())) return;
    destination = index;
    update(city, player, 0.f);
}

void Navigation::update(const City& city, const Vehicle& player, float dt) {
    if (destination < 0 || !hasContact(player)) return;
    const Hit here = city.sample(player.p, player.road);
    if (!here.valid() || here.distance > here.halfWidth + .5f ||
        std::abs(player.p.z - here.groundZ) > 1.f) return;

    const V3 target = destinations()[destination].p;
    if (std::abs(here.groundZ - target.z) < 1.f && len2(player.p.xy() - target.xy()) < 12.f * 12.f) {
        *this = {};
        return;
    }

    const V2 travel = travelHeading(player);
    const float station = city.sample(target).s;
    if (cooldown < 0) {
        cooldown = std::min(0.f, cooldown + dt);
        if (cooldown < 0) return;
    }
    std::ptrdiff_t start = 0;
    if (!route.roads.empty()) {
        std::size_t leg = currentLeg(city, *this, station, start);
        if (here.road != route.roads[leg]) {
            const bool next = leg + 1 < route.roads.size() && here.road == route.roads[leg + 1];
            if (insideJunction(city, here) && (!next || city.roads[here.road].kind != Street::Express)) {
                cooldown = 0;
                return;
            }
            if (next) {
                start += std::ssize(city.roads[route.roads[leg]].path) - 1;
                ++leg;
            }
        }
        if (here.road == route.roads[leg]) {
            cooldown = 0;
            directions(*this, city, here, travel, leg, start, station);
            return;
        }
        // A brief crossing of another road's axis must not run A* again.
        cooldown += dt;
        if (cooldown < .3f) return;
    }

    Route replacement = routeTo(city, player.p, heading(travel), target);
    if (replacement.roads.empty() || replacement.line.size() < 2) {
        cooldown = -1.f;
        return;
    }
    route = std::move(replacement);
    cursor = 0;
    cooldown = 0;
    if (here.road == route.roads.front()) {
        currentLeg(city, *this, station, start);
        directions(*this, city, here, travel, 0, start, station);
    } else {
        // A route chosen on a junction can start directly on the outgoing edge.
        remaining = route.distance;
        turnDistance = 0;
        const V2 startHeading = unit((route.line[1] - route.line[0]).xy());
        turnAngle = std::atan2(cross(travel, startHeading), dot(travel, startHeading));
        nextStreet = streetName(city, route, 0);
    }
}

} // namespace night

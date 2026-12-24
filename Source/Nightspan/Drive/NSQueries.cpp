#include "NSWorld.h"

namespace night {

static constexpr float MouthInset = Junction::crossingWidth + Junction::setbackFromBar;

float City::mouth(int node) const {
    if (node<0) return 0;
    const auto& arms=nodes[node].roads;
    if (arms.size()<2) return 0;
    float width=0;
    for (int arm:arms) {
        const Road& r=roads[arm];
        if (r.kind==Street::Express || (branch(r) && r.deck==Deck::Ground)) return 0;
        width=std::max(width,r.halfWidth);
    }
    // Straight changes of deck and merging ramps share a through lane.
    if (arms.size()==2 && dot(roads[arms[0]].outwardAxis(node),roads[arms[1]].outwardAxis(node))<-.999f) return 0;
    return width+MouthInset;
}

float junctionSetback(const City& city,const Road& road,int node) {
    return std::min(road.length()*.35f,city.mouth(node));
}

bool City::forkAlong(const Road& road,int node) const {
    if (node<0) return false;
    for (int arm:nodes[node].roads) {
        const Road& other=roads[arm];
        if (other.oneWay && dot(road.outwardAxis(node),other.outwardAxis(node))>.9f) return true;
    }
    return false;
}

float City::rainExposure(const Road& road, float s) const {
    if (road.deck == Deck::Tunnel) return 0.f;
    const float fromEnd = road.length() - s;
    const float edge = std::min(s, fromEnd);
    if (edge >= 10.f) return 1.f;
    const int node = s < fromEnd ? road.a : road.b;
    if (node >= 0)
        for (int id : nodes[node].roads)
            if (roads[id].deck == Deck::Tunnel) return smooth(4.f, 10.f, edge);
    return 1.f;
}

float City::tunnelDepth(V3 p, int road) const {
    if (std::size_t(road) >= roads.size() || roads[road].deck != Deck::Tunnel) return 0.f;
    // A different road passes above each bore.
    const Hit hit = sample(p, road);
    if (hit.road != road || hit.distance > hit.halfWidth || std::abs(p.z - hit.groundZ) >= 1.f) return 0.f;
    return std::min(hit.s, roads[road].length() - hit.s);
}

bool City::onStripe(const Hit& hit) const {
    const Road& road=roads[hit.road];
    const float s=hit.s;
    // Longitudinal lines end at the stop bar even at an unsignalled T.
    auto beforeBar=[&](int node,float distance) {
        if (distance>=16) return false;
        const float end=junctionSetback(*this,road,node);
        return end>0 && distance<end+.4f;
    };
    if (beforeBar(road.a,s) || beforeBar(road.b,road.length()-s)) return false;
    bool paint=false;
    const float mid=.5f*(road.arc[hit.segment]+road.arc[hit.segment+1]);
    bool clipped=false;
    if (road.kind==Street::Ramp &&
        std::min(road.arc[hit.segment],road.length()-road.arc[hit.segment+1])<=Road::forkReach) {
        const bool fromStart=mid<road.length()*.5f;
        const int node=fromStart ? road.a : road.b;
        if (node>=0 && !nodes[node].signal) {
            for (int id:nodes[node].roads) {
                const Road& through=roads[id];
                if (branch(through)) continue;
                const V2 axis=through.outwardAxis(node);
                if (dot(axis,road.outwardAxis(node))<.9f) continue;
                // The ramp's inside edge turns away from the mainline.
                // Use both ends of the painted span, as in trimBranch.
                for (int index:{hit.segment,hit.segment+1}) {
                    const V2 gap=road.surface(road.arc[index],-road.halfWidth).xy()-nodes[node].p.xy();
                    clipped |= (fromStart ? 1.f : -1.f)*cross(axis,gap)<through.halfWidth;
                }
            }
        }
    }
    stripes(road,mid,clipped,[&](float u,bool,float on,float period) {
        if (std::abs(hit.offset-u)<Road::stripeHalfWidth && (period==0 || std::fmod(s,period)<on)) paint=true;
    });
    return paint;
}

static int segmentAt(const Road& road, float s) {
    const auto& arc = road.arc;
    const auto end = std::upper_bound(arc.begin() + 1, arc.end() - 1, s);
    return static_cast<int>(end - arc.begin()) - 1;
}

static float fractionAt(const Road& road, int i, float s) {
    const float length = road.arc[i + 1] - road.arc[i];
    return length > 0 ? sat((s - road.arc[i]) / length) : 0;
}

V3 Road::at(float s) const {
    if (path.empty()) return {};
    if (s <= 0 || arc.size() < 2) return path.front();
    if (s >= length()) return path.back();
    const int i = segmentAt(*this, s);
    return lerp(path[i], path[i + 1], fractionAt(*this, i, s));
}

// Shared vertex directions keep the two edges of a curved road continuous.
static V3 spanTangent(const Road& road, int i, float t) {
    const auto& path = road.path;
    const V3 axis = unit(path[i + 1] - path[i], V3{1, 0, 0});
    const V3 before = i > 0 ? unit(path[i] - path[i - 1], axis) : axis;
    const V3 after = i + 2 < static_cast<int>(path.size()) ? unit(path[i + 2] - path[i + 1], axis) : axis;
    return unit(lerp(unit(before + axis, axis), unit(axis + after, axis), t), axis);
}

V3 Road::tangent(float s) const {
    if (arc.size() < 2) return {1, 0, 0};
    const int i = segmentAt(*this, s);
    return spanTangent(*this, i, fractionAt(*this, i, s));
}

static constexpr float MaxBankSlope = 0.04f;

static float bankSlope(const Road& road, float s) {
    if (road.kind != Street::Express || s <= 0 || s >= road.length()) return 0;
    // The change in heading over 80 m eases the bank into each 500 m bend.
    const float reach = std::min({40.f, s, road.length() - s});
    const V2 incoming = unit(road.tangent(s - reach).xy());
    const V2 outgoing = unit(road.tangent(s + reach).xy());
    const float turn = cross(incoming, outgoing);
    const float amount = smooth(0, std::sin(80.f / 500.f), std::abs(turn));
    return std::copysign(MaxBankSlope * amount, turn);
}

float Road::bank(float s) const {
    return std::atan(bankSlope(*this, s));
}

float Road::laneOffset(int lane) const {
    const int count = std::max(1, lanes);
    lane = std::clamp(lane, 0, count - 1);
    const float fraction = (lane + 0.5f) / count;
    if (oneWay) return (2 * fraction - 1) * halfWidth;
    if (count == 2 && wide())
        return 1.f + 0.8f + (lane + 0.5f) * 3.66f;
    if (count == 2 && kind == Street::Avenue)
        return 1.6f + (lane == 0 ? 3.05f / 2 : 3.05f + 3.35f / 2);
    return fraction * halfWidth;
}

static float crossSlope(const Road& road, float s, float lateral) {
    const float slope = bankSlope(road, s);
    if (road.oneWay || lateral == 0) return slope;
    if (road.levelShoulder && lateral>0) return slope;
    // Ramp paths stay level for the first 75 m of shared pavement.
    const float edge = std::min(s, road.length() - s);
    const float approach = road.wide() ? smooth(75, 155, edge) : smooth(10, 25, edge);
    const float crown = 0.02f * approach * (1 - std::abs(slope) / MaxBankSlope);
    return slope + std::copysign(crown, lateral);
}

V3 Road::surface(float s, float lateral) const {
    const V2 side = right(unit(tangent(s).xy(), V2{1, 0}));
    return at(s) + V3{side * lateral, -lateral * crossSlope(*this, s, lateral)};
}

static Cell& cityCell(City& city, int x, int y) {
    Cell& cell = city.cells[cellKey(x, y)];
    cell.x = x;
    cell.y = y;
    return cell;
}

static Cell& owner(City& city, V3 p) {
    return cityCell(city, cellCoord(p.x), cellCoord(p.y));
}

static constexpr float QueryMargin = 16.f;

static void indexSpan(City& city, Span span) {
    const Road& road = city.roads[span.road];
    const V3 a = road.path[span.segment], b = road.path[span.segment + 1];
    owner(city, (a + b) * 0.5f).spans.push_back(span);

    // Wheels near a tile edge should usually need only one bucket lookup.
    const float margin = std::max(QueryMargin, road.halfWidth);
    const int x0 = cellCoord(std::min(a.x, b.x) - margin);
    const int x1 = cellCoord(std::max(a.x, b.x) + margin);
    const int y0 = cellCoord(std::min(a.y, b.y) - margin);
    const int y1 = cellCoord(std::max(a.y, b.y) + margin);
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            city.nearby[cellKey(x, y)].push_back(span);
}

float districtRise(V2 p) {
    const float x = std::abs(p.x);
    if (x <= 900 || x >= 2100 || p.y <= 180 || p.y >= 1020) return 0;

    // Keep both approaches level for 24 m on either side of each grid line.
    auto profile = [](float distance, float spacing, const auto& heights) {
        const int i = int(distance / spacing);
        const float t = smooth(24, spacing - 24, distance - i * spacing);
        return lerp(heights[i], heights[i + 1], t);
    };
    if (p.x < 0) {
        static constexpr float lanternX[] = {0, 2.2f, 5.6f, 3.2f, 0, 0, 0, 3.4f, 0};
        static constexpr float lanternY[] = {0, .5f, 1, 1, .65f, .3f, 0};
        return profile(x - 900, 150, lanternX) * profile(p.y - 180, 140, lanternY);
    }
    static constexpr float kilnX[] = {0, 8, 2, 9, 0};
    static constexpr float kilnY[] = {0, 1, .8f, 0};
    return profile(x - 900, 300, kilnX) * profile(p.y - 180, 280, kilnY);
}

void City::indexRoads() {
    // Grade the authored ground paths before measuring any 3D stations.
    for (Road& road : roads) {
        if (road.deck != Deck::Ground || road.path.empty()) continue;
        for (V3& point : road.path) {
            if (point.z == 6) point.z += districtRise(point.xy());
        }
        if (road.a >= 0) nodes[road.a].p.z = road.path.front().z;
        if (road.b >= 0) nodes[road.b].p.z = road.path.back().z;
    }
    cells.clear();
    nearby.clear();
    centerlineMeters = 0;
    for (int y = cellCoord(-2700); y <= cellCoord(2700); ++y)
        for (int x = cellCoord(-3200); x <= cellCoord(3200); ++x)
            cityCell(*this, x, y);

    for (int i = 0; i < static_cast<int>(nodes.size()); ++i) {
        nodes[i].roads.clear();
        owner(*this, nodes[i].p).junctions.push_back(i);
    }
    for (int i = 0; i < static_cast<int>(roads.size()); ++i) {
        Road& road = roads[i];
        if (road.a >= 0) nodes[road.a].roads.push_back(i);
        if (road.b >= 0 && road.b != road.a) nodes[road.b].roads.push_back(i);
        road.arc.assign(road.path.size(), 0.f);
        double meters = 0;
        for (int j = 1; j < static_cast<int>(road.path.size()); ++j) {
            meters += len(road.path[j] - road.path[j - 1]);
            road.arc[j] = static_cast<float>(meters);
            indexSpan(*this, {i, j - 1});
        }
        centerlineMeters += meters;
    }
}

void City::indexLots() {
    for (auto& entry : cells) entry.second.lots.clear();
    for (int i = 0; i < static_cast<int>(lots.size()); ++i)
        owner(*this, lots[i].base).lots.push_back(i);
    // Test secondary sites against the complete street frontage only once.
    for (auto& entry : cells) siteTowers(*this,entry.second);
}

// A ramp and its crossing street share one paved landing, even when the
// closest road (and thus the frame of the reported grade) changes.
static void fitLanding(const City& city, int node, V2 p, Hit& hit) {
    const Junction& j = city.nodes[node];
    for (int id : j.roads) {
        const Road& ramp = city.roads[id];
        if (ramp.kind != Street::Ramp) continue;
        const V2 outward = ramp.outwardAxis(node);
        // A wider ramp's endpoint can win even on the opposite gutter of
        // a T. Keep the through grade there, with no ramp contribution.
        const float run = std::max(0.f, dot(p - j.p.xy(), outward));
        if (run == 0 && (hit.road != id || j.roads.size() != 3)) continue;
        const float cut = junctionSetback(city, ramp, node);
        if (cut <= 0 || run > cut) continue;

        // Project onto the curved approach before feathering the shoulder.
        const float s = ramp.a == node ? run : ramp.length() - run;
        const V3 tangent = ramp.tangent(s);
        const V2 axis = unit(tangent.xy());
        const V2 delta = p - ramp.at(s).xy();
        const float offset = cross(axis, delta);

        // Widen through the crosswalk to meet the full ramp at the cut.
        const float u = sat(1 + (run - cut) / MouthInset);
        const float edge = ramp.halfWidth + .3f + Junction::crossingWidth * smooth(0, 1, u);
        if (std::abs(offset) >= edge + Junction::crossingWidth) continue;
        const float t = sat(.5f + (edge - std::abs(offset)) / (2 * Junction::crossingWidth));
        const float weight = smooth(0, 1, t);

        // Carry the through grade across the landing even when the ramp
        // wins the nearest-span query. Ease it out at the ramp's cut.
        V2 through{};
        for (int arm : j.roads) {
            const Road& road = city.roads[arm];
            if (city.branch(road)) continue;
            const V3 along = road.a == node ? road.tangent(0) : -road.tangent(road.length());
            if (dot(p - j.p.xy(), along.xy()) < 0) continue;
            through = along.xy() * (along.z / len2(along.xy()));
            break;
        }
        const float host = dot(p - j.p.xy(), through);
        const float blend = smooth(0, cut, run);
        const float rise = ramp.at(s + dot(delta, axis)).z - j.p.z - blend * host;
        hit.groundZ = j.p.z + host + weight * rise;

        // Differentiate the taper and the widening edge for the tire normal.
        const float widening = 6 * u * (1 - u) * Junction::crossingWidth / MouthInset;
        const V2 taper = outward * widening - right(axis) * std::copysign(1.f, offset);
        const float fade = 6 * (run / cut) * (1 - run / cut) / cut;
        const V2 grade = through * (1 - weight * blend) - outward * (weight * host * fade)
                       + axis * (weight * tangent.z / len(tangent.xy()))
                       + taper * (rise * 3 * t * (1 - t) / Junction::crossingWidth);
        const V2 forward = unit(hit.tangent.xy());
        hit.tangent = unit(V3{forward, dot(forward, grade)});
        hit.bank = std::atan(-cross(forward, grade));
        return;
    }
}

Hit City::sample(V3 p, int preferred) const {
    Hit hit;
    float best = std::numeric_limits<float>::infinity();
    auto consider = [&](Span span) {
        const Road& road = roads[span.road];
        const int i = span.segment;
        const V3 a = road.path[i], delta = road.path[i + 1] - a;
        const float run2 = len2(delta.xy());
        if (run2 == 0) return;
        // Project vertically onto the road. Wheel height must not shift station on a grade.
        const float projection = dot(p.xy() - a.xy(), delta.xy()) / run2;
        const float t = sat(projection);
        const V3 center = a + delta * t;
        const V2 across = p.xy() - center.xy();
        const float distance2 = len2(across);
        if (distance2 >= best * best) return;

        const float s = lerp(road.arc[i], road.arc[i + 1], t);
        const V3 tangent = spanTangent(road, i, t);
        const float offset = cross(unit(tangent.xy()), across);
        const float lateral = clamp(offset, -road.halfWidth, road.halfWidth);
        const float slope = crossSlope(road, s, lateral);
        const float ground = center.z - lateral * slope;
        // The edge of the mainline can be closer to a ramp's axis than its own.
        // Keep actual pavement under the wheels before comparing centerlines.
        const float dz = std::abs(p.z - ground);
        const float distance = std::sqrt(distance2);
        // A side street's center can be closer than the far lane's edge at
        // a wide intersection. Keep its unsupported arm behind a paved walk.
        const float penalty = dz > 1.f || distance > road.edgeRadius() ? 2.f * QueryMargin
                            : distance > road.halfWidth ? QueryMargin : 0.f;
        // Ignore normal suspension travel when ranking spans on the same slope.
        const float separation = 3.f * std::max(0.f, dz - 0.3f);
        // A clamped span must compete on distance alone. Holding its endpoint
        // past a portal flattens the grade, then drops the wheels onto the next road.
        const float bias = preferred >= 0 && (preferred != span.road || projection != t) ? 0.2f : 0.f;
        const float score = std::sqrt(distance2 + separation * separation) + bias + penalty;
        if (score >= best) return;
        best = score;
        hit = {span.road, i, center, tangent, s, offset, distance,
               road.halfWidth, ground, std::atan(slope)};
    };

    const int x = cellCoord(p.x), y = cellCoord(p.y);
    const V2 local = p.xy() - cellCenter(x, y);
    const float edge = CellSize * 0.5f - std::max(std::abs(local.x), std::abs(local.y));
    auto visit = [&](int cx, int cy) {
        const auto bucket = nearby.find(cellKey(cx, cy));
        if (bucket != nearby.end())
            for (Span span : bucket->second) consider(span);
    };
    visit(x, y);
    // Unvisited centerlines are at least this far away, including the index margin.
    for (int ring = 1; best > edge + QueryMargin + (ring - 1) * CellSize; ++ring) {
        if (ring > 8) {
            for (const auto& entry : cells)
                for (Span span : entry.second.spans) consider(span);
            break;
        }
        for (int dx = -ring; dx <= ring; ++dx) {
            visit(x + dx, y - ring);
            visit(x + dx, y + ring);
        }
        for (int dy = 1 - ring; dy < ring; ++dy) {
            visit(x - ring, y + dy);
            visit(x + ring, y + dy);
        }
    }
    if (hit.valid()) {
        const Road& road = roads[hit.road];
        const float fromEnd = road.length() - hit.s;
        const int node = hit.s < fromEnd ? road.a : road.b;
        if (node >= 0 && std::min(hit.s, fromEnd) < QueryMargin && nodes[node].roads.size() > 2)
            fitLanding(*this, node, p.xy(), hit);
    }
    return hit;
}

// The junction fan continues past both arm widths on a rounded turn.
// Its perimeter is already indexed in reverse winding by the curb pass.
static bool onReturn(const City& city, V3 p, const Hit& hit) {
    const Road& road = city.roads[hit.road];
    if (road.deck != Deck::Viaduct && road.deck != Deck::Ground) return false;
    const float end = road.length() - hit.s;
    if (std::min(hit.s, end) > QueryMargin || hit.distance > QueryMargin) return false;
    const int node = hit.s < end ? road.a : road.b;
    const float cut = city.mouth(node);
    if (!cut) return false;
    const V3 center = city.nodes[node].p;
    const auto cell = city.cells.find(cellKey(cellCoord(center.x), cellCoord(center.y)));
    if (cell == city.cells.end()) return false;
    const float width = cut - MouthInset;
    const float reach2 = cut * cut + width * width;
    const V2 point = (p - center).xy();
    for (const Curb& c : cell->second.curbs) {
        const V2 a = (c.a - center).xy(), b = (c.b - center).xy();
        if (std::abs(c.a.z - hit.groundZ) > 1.f || std::max(len2(a), len2(b)) > reach2 + .01f) continue;
        const V2 from = point - a, to = b - point;
        const float side = cross(b - a, from);
        if (cross(b, point) >= 0 && cross(point, a) >= 0 && side <= 0) return true;
        // The walk meets the mouth squarely, not along a ray from the center.
        if (side >= 0 && cross((c.backA - c.a).xy(), from) <= 0 &&
            cross((c.backB - c.b).xy(), to) <= 0 &&
            cross((c.backB - c.backA).xy(), (p - c.backA).xy()) <= 0) return true;
    }
    return false;
}

// At a splitter the nearest centerline can be the ramp even over the
// mainline flange. Follow the two exposed deck bands from NSStructures.
static bool forkLip(const City& city, V3 p, const Hit& hit, float& height, V2* slope = nullptr) {
    const Road& road = city.roads[hit.road];
    if (road.deck != Deck::Viaduct || (road.kind != Street::Ramp && road.kind != Street::Express)) return false;
    const float end = road.length() - hit.s;
    if (hit.distance > QueryMargin || std::min(hit.s, end) > Road::forkReach) return false;
    const int node = hit.s < end ? road.a : road.b;
    if (node < 0 || city.nodes[node].signal) return false;

    constexpr float lip = Road::flangeWidth;
    auto band = [&](const Road& arm, int i, float side) {
        const float a = arm.arc[i], b = arm.arc[i + 1];
        const V2 u = right(unit(arm.tangent(a).xy())) * side;
        const V2 v = right(unit(arm.tangent(b).xy())) * side;
        const V3 first = arm.surface(a, side * arm.halfWidth);
        const V3 last = arm.surface(b, side * arm.halfWidth);
        const float start = side * cross(p.xy() - first.xy(), u);
        const float finish = side * cross(last.xy() - p.xy(), v);
        if (start < 0 || finish < 0 || start + finish <= 0) return false;
        const V2 outerA = first.xy() + u * lip, outerB = last.xy() + v * lip;
        if (side * cross(outerB - outerA, p.xy() - outerA) > 0) return false;
        const float t = start / (start + finish);
        const float z = lerp(first.z, last.z, t) - arm.flangeDrop();
        if (std::abs(p.z - z) > 1.f) return false;
        height = z;
        if (slope) *slope = right(lerp(u, v, t)) * (side * (first.z - last.z) / (start + finish));
        return true;
    };
    for (int id : city.nodes[node].roads) {
        const Road& other = city.roads[id];
        const Road& ramp = road.kind == Street::Ramp ? road : other;
        const Road& through = road.kind == Street::Express ? road : other;
        if (other.deck != Deck::Viaduct || ramp.kind != Street::Ramp || through.kind != Street::Express) continue;
        const V2 axis = through.outwardAxis(node);
        if (dot(axis, ramp.outwardAxis(node)) < .9f) continue;
        // The mainline is straight through the shared fork, as in trimBranch.
        const V2 delta = p.xy() - city.nodes[node].p.xy();
        const float run = dot(axis, delta);
        const float across = (ramp.a == node ? 1.f : -1.f) * cross(axis, delta);
        if (run < 0 || run > Road::forkReach || across < through.halfWidth) continue;
        const float s = through.a == node ? run : through.length() - run;
        const float side = (through.a == node) == (ramp.a == node) ? 1.f : -1.f;
        if (band(through, segmentAt(through, s), side)) return true;
        if (&road != &ramp) continue;
        // The curved flange can cross the adjacent row before its centerline.
        for (int i : {hit.segment, hit.segment - 1, hit.segment + 1}) {
            if (i < 0 || i + 1 >= int(ramp.arc.size())) continue;
            if ((ramp.a == node ? ramp.arc[i + 1] : ramp.length() - ramp.arc[i]) < Road::rampFlangeStart) continue;
            if (band(ramp, i, std::copysign(1.f, hit.offset))) return true;
        }
    }
    return false;
}

// Roll over the real channel, curb or dropped crossing without moving the
// whole chassis when only one tire has reached the sidewalk.
float City::driveHeight(V3 p, const Hit& hit, V2* slope) const {
    if (!hit.valid() || std::abs(p.z-hit.groundZ)>1.f) return landHeight(p.xy(),slope);
    const Road& road=roads[hit.road];
    const float edge=hit.distance-road.edgeRadius();
    if (edge<=0 || (road.maintenanceWalk(hit.s) && edge<=Road::walkWidth) || onReturn(*this,p,hit)) {
        if (slope) {
            const V2 along=unit(hit.tangent.xy());
            *slope=along*(hit.tangent.z/std::max(.01f,len(hit.tangent.xy())))
                    -right(along)*std::tan(hit.bank);
        }
        return hit.groundZ;
    }
    float lip;
    if (forkLip(*this,p,hit,lip,slope)) return lip;
    const float ground=landHeight(p.xy(),slope);
    // Follow the apron smoothly after crossing the back of a sidewalk.
    // Never extend a bridge, tunnel or cliff across the space beneath it.
    if (road.deck==Deck::Ground && road.kind!=Street::Ridge && std::abs(ground-hit.groundZ)<1.f)
        return lerp(hit.groundZ,ground,smooth(0,1.85f,edge));
    return ground;
}

float City::tireHeight(V3 p, const Hit& road, float radius) const {
    const float ground = road.groundZ;
    if (!road.valid() || std::abs(p.z-ground)>1.f) return landHeight(p.xy());
    const Road& span = roads[road.road];
    if (span.maintenanceWalk(road.s) && road.distance>span.halfWidth &&
        road.distance<=span.halfWidth+Road::walkWidth) return road.p.z+Road::walkRise;
    const bool bare = span.deck!=Deck::Ground || span.kind==Street::Ridge || span.oneWay;
    if (bare && span.kind!=Street::Ramp && road.distance<=span.halfWidth) return ground;
    if (road.distance>QueryMargin) return landHeight(p.xy());
    // The distance circle beyond a T arm and the untrimmed garage apron
    // can cover the opposite sidewalk. Let the curb decide support there.
    if (road.distance <= road.halfWidth && road.s > 0.f && road.s < span.length() && !apron(span))
        return ground;
    const bool supported = road.distance<=(bare ? span.halfWidth : span.edgeRadius()) || onReturn(*this,p,road);
    if (bare && !supported) {
        float lip;
        return forkLip(*this,p,road,lip) ? lip : landHeight(p.xy());
    }
    const int cx=cellCoord(p.x), cy=cellCoord(p.y);
    for (int y=cy-1; y<=cy+1; ++y) {
        for (int x=cx-1; x<=cx+1; ++x) {
            const auto it = cells.find(cellKey(x,y));
            if (it == cells.end()) continue;
            for (const Curb& c : it->second.curbs) {
                const V2 from = (p-c.a).xy(), to = (c.b-p).xy();
                if (dot(from,to) < -25 || std::abs(c.a.z-ground) > 1.f) continue;
                const V2 left=(c.backA-c.a).xy(), rightEdge=(c.backB-c.b).xy();
                const float a = cross(left,from), b = cross(rightEdge,to);
                // Past the focus of an inside bend both side rays reverse.
                // Reject that second wedge before extending the strip.
                if (a>0 || b>0 || a+b>-.0001f) continue;
                const V2 rear=(c.backB-c.backA).xy(), beyond=(p-c.backA).xy();
                const float d=cross(rear,beyond);
                if (d>0 && len2(c.runA)+len2(c.runB)>0) {
                    const V2 spread=c.runB-c.runA;
                    if (cross(rear+spread,beyond-c.runA)>0) continue;
                    // Solve cross(rear+t*spread, beyond-t*runA) == 0.
                    // The two ends can taper independently at a merge.
                    const float k=cross(rear,c.runA)-cross(spread,beyond);
                    const float root=std::sqrt(std::max(0.f,k*k+4*d*cross(spread,c.runA)));
                    if (k+root<=0) continue;
                    const float t=sat(2*d/(k+root));
                    const V2 along=rear+spread*t;
                    const float station=sat(dot(beyond-c.runA*t,along)/std::max(1.e-8f,len2(along)));
                    const float top=lerp(c.backA.z,c.backB.z,station)+Curb::top;
                    return lerp(top,landHeight(p.xy()),smooth(0,1,t));
                }
                // Invert the tapered strip. Its side vectors have different
                // lengths on mixed-width junctions and turn through corners.
                const float taper = cross(rightEdge-left,(c.b-c.a).xy());
                const float linear = a+b-taper;
                const float root = std::sqrt(std::max(0.f,linear*linear+4.f*taper*a));
                const float f = a == 0.f ? 0.f : sat(2.f*a/(linear+std::copysign(root,a)));
                const V3 edge=lerp(c.a,c.b,f), back=lerp(c.backA,c.backB,f);
                const V2 out=(back-edge).xy(), delta=(p-edge).xy();
                const float width=len(out), offset=dot(delta,out)/std::max(.001f,width);
                if (offset < 0 || offset > width+.02f || len2(delta)>=(width+.025f)*(width+.025f)) continue;
                const float lip = lerp(c.heightA,c.heightB,f);
                const float base=edge.z-Curb::depth*sat(offset/Curb::channel);
                // The leading edge of the tire reaches the riser before the axle.
                const float reach=std::sqrt(std::max(0.f,lip*(2*radius-lip)));
                const float up=smooth(Curb::channel-reach,Curb::channel+.015f,offset);
                const float ramp=sat((offset-Curb::channel-Curb::nose)/std::max(.01f,width-Curb::channel-Curb::nose));
                return lerp(base+up*lip,back.z+Curb::top,ramp);
            }
        }
    }
    // The apron has a narrow separator and a pad directly behind the
    // curb. Only the merge beyond station 32 has a full-width shoulder.
    if (apron(span) && road.s<32 && (road.distance>road.halfWidth ||
        (road.s==0 && dot(p-road.p,road.tangent)<0))) return landHeight(p.xy());
    // Keep unsplit junction paving. Beyond the last walk there is no
    // continuation of the road crown.
    return supported ? ground : landHeight(p.xy());
}

Spawn laneSpawn(const City& city, int road, float s, bool forward) {
    if (road < 0 || road >= static_cast<int>(city.roads.size())) return city.garage;
    const Road& r = city.roads[road];
    const float sign = forward || r.oneWay ? 1.f : -1.f;
    return {r.surface(s, sign * r.laneOffset()), heading(r.tangent(s).xy() * sign), road};
}

City makeCity() {
    City city;
    buildRoads(city);
    city.indexRoads();
    buildLots(city);
    city.indexLots();
    indexFixtures(city);
    return city;
}

} // namespace night

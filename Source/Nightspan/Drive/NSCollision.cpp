#include "NSPark.h"
#include "NSGame.h"
#include <span>

namespace night {

// Normal points into the first body. Initial penetration takes priority over
// later impacts. A pair with no contact leaves time at one.
struct Contact {
    float time = 1, depth = 0;
    V2 normal{}, arm{};
    float span = 0, height = .42f;
    bool rail = false;
    const Footprint* prop = nullptr;

    bool precedes(const Contact& other) const {
        return time < other.time || (time == other.time && depth > other.depth);
    }
};

// Whether a rival that slides or attacks can hit the other rivals. Off, they only ever pass through each other.
constexpr bool RivalsMeet = true;

// One unconsumed portion of a fixed step. Positions refer to the axle midpoint,
// velocity to the mass center. A stationary footprint has zero inverse mass.
struct SweepBody {
    V3 start{}, end{};
    V2 first{}, last{}, half{};
    float height = 0, lean = 0, offset = 0;
    float invMass = 0, invYaw = 0;
    V2 velocity{};
    float spin = 0, correction = .10f;
    bool touched = false, out = false; // Out has been caught already.
    float shift = 0;
    TrafficCar* car = nullptr;
    Vehicle* rival = nullptr; // Of the race, for the damage.
    int racer = Wreck::Nobody; // Who drives it: the player, or a place in Race::rivals.
    enum class Driver : std::uint8_t { None, Computer, Friend } driver = Driver::None; // Set in a room only.
    bool ours = true; // Driven on this Mac.
    bool struck = false; // Run into by the player.
    bool loose = false; // A rival whom a hit has thrown off its line.
    int target = Wreck::Nobody; // Whom this rival attacks.
    Knock knock{}; // What that gave it.
    Contact wall{}; // The scenery ahead, known until the body moves or turns aside.
    bool swept = false;

    V2 bias(V2 f) const { return f * shift + right(f) * lean; }
    V2 center() const { return start.xy() + bias(first); }
    V2 finish() const { return end.xy() + bias(last); }

    // Lean expands the rider's clearance, but torque acts on the chassis.
    V2 chassisArm(V2 arm) const {
        if (lean == 0) return arm;
        const float side = cross(first, arm);
        const float width = half.y - std::abs(lean);
        return arm + right(first) * (clamp(side, -width, width) - side);
    }

    void advance(float t) {
        if (t > 0) swept = false;
        start = lerp(start, end, t);
        first = unit(lerp(first, last, t), last);
    }

    void redirect(V2 separation, float seconds) {
        touched = true;
        swept = false;
        correction = std::max(0.f, correction - len(separation));
        start += V3{separation, 0};
        last = rotate(first, spin * seconds);
        const V2 move = velocity * seconds + (first - last) * offset;
        end = {start.xy() + move, end.z};
    }
};

// Each shell is asymmetric about the axle midpoint. Calibrated on the clean
// and fully folded meshes: nose/tail inset from half length, then the lateral
// distances to the load-bearing shoulders of each bumper, all in meters.
static void fitShell(SweepBody& body, const Damage& damage, const Spec& s) {
    if (s.bike) {
        // A touring trunk can extend well beyond the rear axle.
        body.shift=.5f*(s.bumpers[1]-s.bumpers[0]);
        return;
    }
    const auto [frontInset,rearInset,frontShoulder,rearShoulder] = s.bumpers;
    // Both shoulders must yield before the entire bumper recedes. Sample the
    // dent field farther out on the flatter tail than on the rounded nose.
    auto reach = [&](float sign, float rest, float shoulder, float radius) {
        float left = 0, rightSide = 0;
        for (const auto& d : damage.dents) {
            const float depth = -sign * d.inward.x * d.depth;
            if (depth <= 0 || d.radius <= 0) continue;
            auto crush = [&](float y) {
                const float weight = sat(1 - len2(V2{sign * rest, y} - d.center) / (d.radius * d.radius));
                return depth * weight * weight;
            };
            left += crush(-shoulder);
            rightSide += crush(shoulder);
        }
        return std::max(.5f * s.wheelbase + radius, rest - std::min({left, rightSide, .45f}));
    };
    const float nose = reach(1, .5f * s.length - frontInset, frontShoulder, s.frontRadius);
    const float tail = reach(-1, .5f * s.length - rearInset, rearShoulder, s.rearRadius);
    body.half.x = .5f * (nose + tail);
    body.shift = .5f * (nose - tail);
}

static void fitTrafficShell(SweepBody& body, const TrafficCar& car) {
    if (car.damage.revision) fitShell(body, car.damage, car.chassis());
}

// Keep the struck end on the plane as the shell folds. The new footprint
// lies inside the original one, including on resweeps.
static void foldShell(SweepBody& body, const Damage& damage, const Spec& s) {
    const float shift = body.shift;
    fitShell(body, damage, s);
    body.start += V3{body.first * (shift - body.shift) * 2.f, 0};
}

static float projectedRadius(V2 half, V2 forward, V2 axis) {
    return half.x * std::abs(dot(forward, axis)) + half.y * std::abs(cross(forward, axis));
}

// Project only the part of the incident edge touching the reference plane.
// A small contact tolerance lets nearly square bumpers bear across their width.
static std::pair<float,float> bearingEdge(V2 half, V2 forward, V2 toward, V2 tangent, float tolerance) {
    V2 face = forward, along = right(forward);
    if (std::abs(dot(along, toward)) > std::abs(dot(face, toward))) {
        std::swap(face, along);
        std::swap(half.x, half.y);
    }
    const float slope = dot(along, toward);
    const float corner = std::copysign(half.y, slope);
    const float reach = std::min(2 * half.y, tolerance / std::max(.00001f, std::abs(slope)));
    const V2 tip = face * std::copysign(half.x, dot(face, toward)) + along * corner;
    const float a = dot(tip, tangent);
    const float b = a - std::copysign(reach, slope) * dot(along, tangent);
    return {std::min(a,b), std::max(a,b)};
}

// Intersect the intervals on both boxes' separating axes. Allow their projected
// radii to change during the step so a spinning corner can hit at zero road speed.
static void sweepSolid(Contact& hit, const SweepBody& a, const SweepBody& b) {
    const V2 start = a.center() - b.center(), end = a.finish() - b.finish();
    float enter = 0, leave = 1, depth = std::numeric_limits<float>::infinity();
    V2 normal{}, escape{};
    for (V2 axis : {a.first, right(a.first), b.first, right(b.first),
                    a.last, right(a.last), b.last, right(b.last)}) {
        const float r0 = projectedRadius(a.half, a.first, axis) + projectedRadius(b.half, b.first, axis);
        const float r1 = projectedRadius(a.half, a.last, axis) + projectedRadius(b.half, b.last, axis);
        const float d0 = dot(start, axis), d1 = dot(end, axis);
        for (float sign : {-1.f, 1.f}) {
            const float initial = r0 - sign * d0, final = r1 - sign * d1;
            if (initial < depth) {
                depth = initial;
                escape = axis * sign;
            }
            if (initial <= 0) {
                if (final <= 0) return;
                const float near = initial / (initial - final);
                if (near >= enter) {
                    enter = near;
                    normal = axis * sign;
                }
            } else if (final <= 0) {
                leave = std::min(leave, initial / (initial - final));
            }
            if (enter >= leave) return;
        }
    }
    Contact candidate{enter, std::max(0.f, depth), depth > 0 ? escape : normal};
    if (!candidate.precedes(hit)) return;
    const float z = lerp(b.start.z - a.start.z, b.end.z - a.end.z, enter);
    if (z >= a.height || z <= -b.height) return;
    candidate.height = clamp(.42f, std::max(0.f, z), std::min(a.height, z + b.height));
    const V2 n = candidate.normal, tangent = right(n);
    const V2 f = unit(lerp(a.first, a.last, enter)), g = unit(lerp(b.first, b.last, enter));
    // More of a nearly square bumper bears load as the leading corner folds.
    const float tolerance = .016f + .085f * smooth(3.f, 24.f, -dot(a.velocity - b.velocity, n));
    const auto [loA, hiA] = bearingEdge(a.half, f, -n, tangent, tolerance);
    const auto [loB, hiB] = bearingEdge(b.half, g, n, tangent, tolerance);
    const float lateral = -dot(lerp(start, end, enter), tangent);
    const float lo = std::max(loA, lateral + loB), hi = std::min(hiA, lateral + hiB);
    candidate.span = std::max(0.f, hi - lo);
    candidate.arm = a.bias(f) - n * projectedRadius(a.half, f, n)
                  + tangent * clamp(.5f * (lo + hi), loA, hiA);
    hit = candidate;
}

// Everything that stands in a cell of the map: its fixtures, and the barricades of a race.
static std::array<std::span<const Footprint>, 2> standing(const City& city, const Course* fenced, int key) {
    std::array<std::span<const Footprint>, 2> found;
    if (const auto cell = city.cells.find(key); cell != city.cells.end()) found[0] = cell->second.fixtures;
    if (fenced) if (const auto cell = fenced->barricades.find(key); cell != fenced->barricades.end()) found[1] = cell->second;
    return found;
}

// A barrier joint is not a free end. Join flush sections before clipping the
// bearing edge, even if one half would first touch on the next fixed step.
static void joinBarrier(Contact& hit, const City& city, const Course* fenced, const SweepBody& body, const Footprint& rail,
                        V2 axis, float halfLength, float halfWidth) {
    const V2 center = lerp(body.center(), body.finish(), hit.time);
    const float along = dot(center - rail.base.xy(), axis);
    if (std::abs(along) + len(body.half) < halfLength) return;
    if (along < 0) axis = -axis;
    const V2 joint = rail.base.xy() + axis * halfLength;
    const float height = lerp(body.start.z, body.end.z, hit.time) + hit.height;
    const int cx = cellCoord(joint.x), cy = cellCoord(joint.y);
    for (int y = cy - 1; y <= cy + 1; ++y) {
        for (int x = cx - 1; x <= cx + 1; ++x) {
            for (const auto& pieces : standing(city, fenced, cellKey(x, y))) for (const auto& next : pieces) {
                // Adjacent sections can have different base heights on a grade.
                if (&next == &rail || next.fixture != Fixture::Solid ||
                    height < next.base.z || height > next.base.z + next.height) continue;
                const float extent = .5f * std::max(next.size.x, next.size.y);
                if (std::abs(.5f * std::min(next.size.x, next.size.y) - halfWidth) > .003f) continue;
                const V2 f = dir(next.yaw);
                V2 run = next.size.x > next.size.y ? f : right(f);
                if (dot(run, axis) < 0) run = -run;
                if (std::abs(cross(axis, run)) > .0005f || len2(next.base.xy() - joint - axis * extent) > .003f * .003f) {
                    // On a curved wall the sections meet at a slight angle. The end of the next one is
                    // covered, so only its face can be struck.
                    if (dot(run, axis) < .96f || std::abs(dot(hit.normal, axis)) < .7f ||
                        len2(next.base.xy() - run * extent - joint) > .06f * .06f) continue;
                    Contact face;
                    sweepSolid(face, body, {rail.base + V3{axis * extent, 0}, rail.base + V3{axis * extent, 0},
                                            axis, axis, {halfLength + extent, halfWidth}, rail.height});
                    hit = face;
                    return;
                }
                const V3 base = rail.base + V3{axis * extent, 0};
                Contact joined;
                sweepSolid(joined, body, {base, base, axis, axis, {halfLength + extent, halfWidth}, rail.height});
                if (joined.time < 1) hit = joined;
                return;
            }
        }
    }
}

// Along the barricades of a race one wall follows another. Where the end of the next one stands out
// by less than a hand, a car slides on along its face.
static void passLedge(Contact& hit, const City& city, const Course& course, const SweepBody& body, const Footprint& wall) {
    V2 out = dir(wall.yaw), across = right(out), half = wall.size * .5f;
    if (std::abs(dot(across, hit.normal)) > std::abs(dot(out, hit.normal))) {
        std::swap(out, across);
        std::swap(half.x, half.y);
    }
    if (dot(out, hit.normal) < 0) out = -out;
    const V2 struck = lerp(body.start, body.end, hit.time).xy() + hit.arm - wall.base.xy();
    if (dot(across, struck) < 0) across = -across;
    if (half.y - dot(across, struck) > .2f) return;
    const V2 before = wall.base.xy() + out * (half.x + .4f) + across * half.y;
    const auto leads = [&](const Footprint& next) {
        const V2 f = dir(next.yaw), d = before - next.base.xy();
        return next.fixture == Fixture::Solid && std::abs(dot(f, d)) < .5f * next.size.x + .15f && std::abs(cross(f, d)) < .5f * next.size.y + .15f &&
               next.base.z < body.start.z + body.height && next.base.z + next.height > body.start.z && len2(next.base.xy() - wall.base.xy()) > .01f;
    };
    const int cx = cellCoord(before.x), cy = cellCoord(before.y);
    for (int y = cy - 1; y <= cy + 1; ++y) for (int x = cx - 1; x <= cx + 1; ++x) {
        const auto cell = city.cells.find(cellKey(x, y));
        const auto pieces = standing(city, &course, cellKey(x, y));
        if (std::ranges::none_of(pieces, [&](const auto& some) { return std::ranges::any_of(some, leads); }) &&
            (cell == city.cells.end() || std::ranges::none_of(cell->second.lots, [&](int id) {
                return city.lots[id].landmark == Landmark::None && leads(city.lots[id].solid(body.start.z)); }))) continue;
        const V3 base = wall.base + V3{out, 0};
        Contact face;
        sweepSolid(face, body, {base, base, out, out, {half.x + 1, half.y}, wall.height});
        hit = face;
        return;
    }
}

static void sweepScenery(Contact& hit, const City& city, const Course* fenced, const SweepBody& body,
                         const std::vector<Breakage>* broken, float flightZ = 0, const Vehicle* player = nullptr) {
    const int cx = cellCoord(body.start.x), cy = cellCoord(body.start.y);
    const float reach = len(body.half) + len(body.finish() - body.center()) + std::abs(body.lean) + std::abs(body.shift);
    // The deck is accessible from the low end. Sweep the driver against
    // the vertical back and only the portion of a side above the sill.
    if (body.start.z<30.f && body.start.z>4.f) for (const Jump& j:Jumps) {
        if (body.start.z+body.height<j.toe.z) continue;
        const V2 delta=body.start.xy()-j.toe.xy();
        if (len2(delta)>(j.length+reach)*(j.length+reach)) continue;
        const float station=dot(delta,j.direction);
        if (j.over(body.start.xy()) && std::max(body.start.z,flightZ)>=j.toe.z+j.rise(station)-.18f) continue;
        // The axle leaves first. While the airborne shell clears the edge,
        // suspension compression can put its origin below the rising deck.
        if (flightZ>j.toe.z) {
            const float side=cross(j.direction,delta);
            if (station>j.length && dot(j.direction,body.velocity)>0) continue;
            if (std::abs(side)>.5f*j.width && side*cross(j.direction,body.velocity)>0) continue;
        }
        const float threshold=std::max(.18f,body.start.z-j.toe.z+.18f);
        const float start=threshold<.5f*j.grade*j.lead ? std::sqrt(2*threshold*j.lead/j.grade)
                                                     : threshold/j.grade+.5f*j.lead;
        if (start>=j.length) continue;
        const V3 center=j.toe+V3{j.direction*(.5f*(start+j.length)),0};
        sweepSolid(hit,body,{center,center,j.direction,j.direction,{.5f*(j.length-start),.5f*j.width},j.rise(j.length)});
    }
    // The upright faces in a park. Whoever rides on top of a piece or drops off its edge passes its own.
    const StuntPark* park=stuntParkAt(body.start);
    const V3 from=park ? body.start-V3{park->center,Shelf} : V3{};
    if (park) {
        const ParkLayout& layout=parkLayout(*park);
        const float allowance=flightZ!=0 ? .75f : .24f;
        for (const ParkFace& face:layout.faces) {
            const V2 middle=(face.a+face.b)*.5f,along=face.b-face.a;
            const float half=.5f*len(along);
            if (len2(middle-from.xy())>(half+reach)*(half+reach) || from.z+body.height<face.low) continue;
            if (from.z>=face.high-allowance) continue; // A short landing still climbs onto it.
            const V2 off=from.xy()-middle;
            if (dot(off,face.normal)<.05f) continue; // Behind or above it.
            if (flightZ!=0 && dot(face.normal,body.velocity)>0) continue;
            const V2 f=unit(along);
            const V3 base{park->center+middle-face.normal*.3f,Shelf+face.low};
            Contact met;
            sweepSolid(met,body,{base,base,f,f,{half,.3f},face.high-face.low});
            if (met.time<1 && dot(met.normal,face.normal)<.7f) { // It has no ends. A car that brushes one slides along the face.
                met={};
                sweepSolid(met,body,{base,base,f,f,{half+2*reach,.3f},face.high-face.low});
                if (dot(met.normal,face.normal)<.7f) continue; // Never pushed on into it.
            }
            if (met.time>=1) continue;
            // The wall sweep is flat. At a round opening check the banked floor of the car at the actual contact.
            if (face.piece>=0 && player && !player->tumbling) {
                const ParkPiece& piece=layout.pieces[std::size_t(face.piece)];
                const Frame car=player->body();
                const V2 q=piece.local(from.xy()+(body.end-body.start).xy()*met.time+met.arm);
                if (car.z.z>.5f && std::abs(q.y)<piece.bore) {
                    const float sill=piece.base+piece.bore-std::sqrt(piece.bore*piece.bore-q.y*q.y);
                    const float h=car.origin.z-Shelf-dot(car.z.xy(),met.arm)/car.z.z;
                    if (h>=sill-allowance && h<=piece.base+piece.bore) continue;
                }
            }
            met.rail=true; // As smooth as a guard rail.
            if (met.precedes(hit)) hit=met;
        }
    }
    // Lots belong to their center cell and fixtures to their road span.
    // Include overhangs from adjacent cells, but reject other decks.
    const bool netted = park && park->edge(from.xy()) > 0;
    auto sweep = [&](const Footprint& bounds) {
        if (bounds.base.z >= body.start.z + body.height || bounds.base.z + bounds.height <= body.start.z) return;
        if (netted) { // The net catches whoever is inside, before the wall behind it. Only the gate is open.
            const V2 at = bounds.base.xy() - park->center;
            if (park->edge(at) < 0 && (at.x < 0 || std::abs(bounds.base.y - park->entrance.y) > StuntPark::EntranceHalfWidth + 6)) return;
        }
        const V2 extent = bounds.size * .5f;
        const float range = extent.x + extent.y + reach;
        if (len2(bounds.base.xy() - body.start.xy()) > range * range) return;
        const bool breakable = bounds.fixture != Fixture::Solid;
        if (breakable && broken && std::any_of(broken->begin(), broken->end(),
            [&](const Breakage& entry) { return entry.matches(bounds.base); })) return;
        const V2 f = dir(bounds.yaw);
        Contact surface;
        sweepSolid(surface, body, {bounds.base, bounds.base, f, f, extent, bounds.height});
        if (!surface.precedes(hit)) return;
        const float width = std::min(extent.x, extent.y), length = std::max(extent.x, extent.y);
        if (!breakable && length > .3f && width < 1.f)
            joinBarrier(surface, city, fenced, body, bounds, extent.x > extent.y ? f : right(f), length, width);
        if (!breakable && fenced && surface.time < 1) passLedge(surface, city, *fenced, body, bounds);
        surface.rail = !breakable && bounds.height < 1.65f && width < .4f;
        if (breakable) surface.prop = &bounds;
        if (surface.precedes(hit)) hit = surface;
    };
    for (int y = cy - 1; y <= cy + 1; ++y) {
        for (int x = cx - 1; x <= cx + 1; ++x) {
            if (auto it = city.cells.find(cellKey(x, y)); it != city.cells.end()) for (int id : it->second.lots) {
                const Lot& lot = city.lots[id];
                if (lot.landmark == Landmark::None) sweep(lot.solid(body.start.z));
            }
            for (const auto& pieces : standing(city, fenced, cellKey(x, y))) for (const auto& fixture : pieces) sweep(fixture);
        }
    }
}

// Positive pitch lifts the nose and positive roll lowers the right side.
// A bumper below the mass center pitches the nose down on braking.
V2 bodyKick(const Spec& s, V2 f, float height, V2 delta) {
    const float speed = len(delta);
    const float lever = clamp(height, -.25f, .25f) * smooth(.5f, 3.f, speed);
    const float rx = s.bike ? .31f : .38f * s.width;
    const float ry = s.bike ? .35f * s.wheelbase : .26f * s.length;
    const float hard = smooth(5.f, 28.f, speed);
    const float pitchLimit = lerp(.55f, 1.3f, hard), rollLimit = lerp(.7f, 1.3f, hard);
    return {-clamp(lever * dot(f, delta) / (ry * ry), -pitchLimit, pitchLimit),
            clamp(lever * cross(f, delta) / (rx * rx), -rollLimit, rollLimit)};
}

static void loadSuspension(Vehicle& v, const Spec& s, const Contact& hit, V2 delta) {
    const V2 f = dir(v.yaw);
    // The stiff parts behind a bumper sit lower than its middle.
    const float height = hit.height - (s.bike ? 0.f : .06f) - s.cg - v.heave - dot(f, hit.arm) * std::sin(v.pitch)
                       + cross(f, hit.arm) * std::sin(v.roll);
    const V2 kick = bodyKick(s, f, height, delta);
    v.pitchRate += kick.x;
    v.rollRate += kick.y;
    // A hard one turns the car over the wheels on that side, which lifts the others off the road. A crash of many blows
    // lifts it once, and never further than it turns. Otherwise it would rise level when two of them turn it opposite ways.
    const auto over = [&](float pitching, float rolling) { return .5f * (s.wheelbase * std::abs(pitching) + s.track * std::abs(rolling)); };
    const float lift = over(kick.x, kick.y) * smooth(8.f, 19.f, len(delta)) * smooth(.35f, .1f, v.heave); // In the air nothing holds those wheels down.
    v.heaveRate = std::max(v.heaveRate, std::min({v.heaveRate + lift, over(v.pitchRate, v.rollRate), over(1.3f, 1.3f)}));
}

static float inverseAt(const SweepBody& body, V2 arm, V2 axis) {
    const float lever = cross(arm, axis);
    return body.invMass + lever * lever * body.invYaw;
}

// Velocity of the first surface against the second. The arms run from the mass centers to the contact.
static V2 surfaceSpeed(const SweepBody& a, const SweepBody& b, V2 ra, V2 rb) {
    return a.velocity + right(ra) * a.spin - b.velocity - right(rb) * b.spin;
}

void Vehicle::fadeImpact(float dt) {
    impact = approach(impact, 0, 5.f * dt);
    crashAge = std::min(60.f,crashAge+dt);
    crashDelta = std::max(0.f, crashDelta - 105.f * dt);
    scrapeSpeed = std::max(0.f, scrapeSpeed - 90.f * dt);
}

// A driver following the course and one on the tire model leave the same marks on contact.
static void markImpact(Vehicle& v, V2 f, const Contact& hit, float delta, float slide, float dt) {
    const V2 n = hit.normal;
    v.crashDelta = std::max(v.crashDelta, delta);
    if (!hit.prop) {
        const float pressure = smooth(.05f, .65f, delta / (Gravity * dt));
        v.scrapeSpeed = std::max(v.scrapeSpeed, std::min(42.f, std::abs(slide)) * pressure);
    }
    // Keep the largest hit long enough to animate its debris. Sliding
    // refreshes the local contact without restarting the burst each tick.
    const bool impact = delta > .45f && (v.crashAge > .60f || delta > v.crashSpeed);
    if (impact || (!hit.prop && std::abs(slide)>2.f && delta>.015f)) {
        v.contactPoint = {dot(f,hit.arm),cross(f,hit.arm)};
        v.contactNormal = {dot(f,n),cross(f,n)};
    }
    if (impact) {
        v.crashAge = 0;
        v.crashSpeed = delta;
        v.crashSlide = slide;
    }
}

// Everything a blow does to a driver's car besides moving it. Delta is the part of the change along the normal.
static void feel(Vehicle& v, V2 f, const Contact& hit, V2 change, float delta, float closing, float slide, bool live, float dt) {
    const V2 n = hit.normal;
    if (live) {
        markImpact(v, f, hit, delta, slide, dt);
        v.strike(hit.arm, n, closing, delta, slide, hit.span);
    }
    v.impact = std::max(v.impact, smooth(.5f, 6.f, closing));
    if (closing > 1.f) v.parking = false;
    v.clean = 0;
    loadSuspension(v, spec(v.model), hit, change);
}

void Wreck::hit(float delta, float closing, float slide, int who) {
    if (who != Nobody && closing > 1.f) {
        by = who;
        touched = 0;
    }
    // Along a wall, a rail or another car it only scrapes, however fast.
    blow += delta * smooth(.2f, .35f, closing / std::max(.1f, std::hypot(closing, slide)));
}

bool wrecks(const Vehicle& v) {
    if (v.wreck.safe() && !v.overboard && !v.tumbling) return false;
    return v.wreck.blow >= Wreck::Blow || v.tumbling || v.rider.off() || v.overboard || v.heave < -1.55f;
}

bool wreckStep(Vehicle& v, float place, bool crowded, float dt) {
    Wreck& w = v.wreck;
    w.touched = std::min(60.f, w.touched + dt);
    if (w.out()) {
        w.time += dt;
        return w.time >= Wreck::Scene;
    }
    // A crash can take a few steps to show, so remember the speed of a moment ago.
    w.speed = std::max(len(v.velocity.xy()), w.speed - 30.f * dt);
    if (wrecks(v)) {
        w.time = w.shield = 0;
        w.place = place;
        ++w.count;
        if (spec(v.model).bike && !v.freeMotion() && !v.overboard) startTumble(v); // Nobody stays on a motorcycle in that.
        return false;
    }
    // Leaning on something for long never adds up to a crash, and what it hits while it flashes never counts, not even right after.
    w.blow = w.shielded() ? 0.f : std::max(0.f, w.blow - 105.f * dt);
    w.shield = std::max(crowded && w.shield > 0 ? dt : 0.f, w.shield - dt);
    return false;
}

void goOn(Vehicle& v, const Wreck& after, float most) {
    const Spec& s = spec(v.model);
    const float speed = after.carried(most);
    const auto revs = [&] { return speed / s.rearRadius * s.finalDrive * s.ratios[v.gear - 1] * 60 / Tau; };
    while (v.gear < int(s.ratios.size()) && s.ratios[v.gear] > 0 && revs() > .8f * s.redline) ++v.gear;
    for (int i = 0; i < 4; ++i) v.wheels[i].omega = speed / (i < 2 ? s.frontRadius : s.rearRadius);
    v.velocity = {dir(v.yaw) * speed, 0};
    v.wreck = {.shield = Wreck::Shield, .speed = speed, .count = after.count};
}

void takeKnock(Vehicle& v, const Knock& knock) {
    Contact hit;
    hit.normal = knock.normal;
    hit.arm = knock.arm;
    feel(v, dir(v.yaw), hit, knock.velocity, dot(knock.velocity, knock.normal), knock.closing, knock.slide, true, FixedDt);
    v.pushing = .25f;
    v.velocity += V3{knock.velocity, 0};
    v.yawRate += knock.spin;
}

// Solve one accumulated normal and friction impulse. Re-evaluate point speed
// after each change, including the steering recovery limit on collision spin.
// Otherwise a hard corner strike can leave the bumper driving through a post.
static void resolveImpact(SweepBody& a, SweepBody& b, Contact hit, Vehicle& player, bool live, float dt, bool yields = false) {
    const V2 n = hit.normal, t = right(n);
    const V2 armB = b.chassisArm((a.start - b.start).xy() + hit.arm);
    const V2 rb = b.invMass > 0 ? armB - b.first * b.offset : V2{};
    hit.arm = a.chassisArm(hit.arm);
    const V2 ra = hit.arm - a.first * a.offset;
    V2 speed = surfaceSpeed(a, b, ra, rb);
    const float closing = -dot(speed, n), slide = dot(speed, t);
    if (closing <= 0) return;

    // Crush absorbs a larger fraction of the energy at higher closing speeds.
    // Two deformable bodies return less speed than a rigid barrier.
    const float restitution = b.invMass > 0 ? .17f : hit.rail ? .21f : .24f;
    const float rebound = restitution * closing * smooth(.6f, 4.f, closing) / (1.f + closing / 18.f);
    const float friction = hit.rail ? .14f : b.invMass > 0 ? .32f : .40f;
    const float normalMass = 1 / (inverseAt(a, ra, n) + inverseAt(b, rb, n));
    const float tangentMass = 1 / (inverseAt(a, ra, t) + inverseAt(b, rb, t));
    const float spinLimit = 3.3f + 1.5f * smooth(12.f, 38.f, closing);
    const float limitA = std::max(spinLimit, std::abs(a.spin));
    const float limitB = std::max(spinLimit, std::abs(b.spin));
    float jn = 0, jt = 0, spinA = a.spin, spinB = b.spin;
    V2 impulse{};
    auto relative = [&] {
        impulse = n * jn + t * jt;
        spinA = clamp(a.spin + cross(ra, impulse) * a.invYaw, -limitA, limitA);
        spinB = clamp(b.spin - cross(rb, impulse) * b.invYaw, -limitB, limitB);
        return a.velocity - b.velocity + impulse * (a.invMass + b.invMass)
             + right(ra) * spinA - right(rb) * spinB;
    };
    for (int i = 0; i < 20; ++i) {
        const float oldN = jn, oldT = jt;
        jn = std::max(0.f, jn + normalMass * (rebound - dot(speed, n)));
        jt = clamp(jt - tangentMass * dot(relative(), t), -friction * jn, friction * jn);
        speed = relative();
        if (std::abs(jn - oldN) + std::abs(jt - oldT) < .01f) break;
    }
    if (live && player.crashScale > 0) {
        // Use each car's pose and incoming velocity at this contact, including
        // any earlier impulse in the same step. Reversing both relative motion
        // and the normal leaves the signed tangential speed unchanged.
        auto strike = [&](SweepBody& body, V2 arm, V2 inward) {
            const Spec& chassis = body.car ? body.car->chassis() : spec(body.rival->model);
            Damage& damage = body.car ? body.car->damage : body.rival->damage;
            const float pitch = body.car ? body.car->pitch : body.rival->pitch;
            const float climb = body.car ? body.car->velocity.z : body.rival->velocity.z;
            const auto revision = damage.revision;
            damage.strike(chassis, pose(body.start, heading(body.first), pitch), {body.velocity, climb}, arm, inward,
                          closing, jn * body.invMass, slide, hit.span, player.crashScale);
            if (damage.revision != revision) foldShell(body, damage, chassis);
        };
        if (a.rival || (a.car && a.ours)) strike(a, hit.arm, n);
        if (b.rival || (b.car && b.ours)) strike(b, armB, -n);
    }
    const bool driver = a.racer == Wreck::Player;
    if (live && !yields) {
        if (driver) player.wreck.hit(jn * a.invMass, closing, slide, b.racer);
        if (b.rival && b.ours) b.rival->wreck.hit(jn * b.invMass, closing, slide, a.racer);
        if (a.rival && a.ours) {
            a.rival->wreck.hit(jn * a.invMass, closing, slide, b.racer);
            if (b.invMass == 0) markImpact(*a.rival, a.first, hit, jn * a.invMass, slide, dt);
        }
    }
    if (driver && closing > 1.f) b.knock.add({-impulse * b.invMass, armB, -n, spinB - b.spin, closing, slide}); // Not leaning.
    if (a.car && a.ours) a.car->rock += bodyKick(a.car->chassis(), a.first, TrafficCar::Bumper, impulse * a.invMass);
    if (b.car && b.ours) b.car->rock += bodyKick(b.car->chassis(), b.first, TrafficCar::Bumper, impulse * -b.invMass);
    a.velocity += impulse * a.invMass;
    b.velocity -= impulse * b.invMass;
    a.spin = spinA;
    b.spin = spinB;
    if (!driver) return;
    if (b.invMass == 0 && player.pushing <= 0) player.pressed += std::min(3.f, jn * a.invMass); // Not if another car pins it there.

    player.p = a.start;
    player.yaw = heading(a.first);
    const auto revision = player.damage.revision;
    feel(player, a.first, hit, impulse * a.invMass, jn * a.invMass, closing, slide, live, dt);
    if (player.damage.revision != revision) foldShell(a, player.damage, spec(player.model));
}

static void followRoad(V3& position, int& road, const City& city) {
    const Hit h = city.sample(position, road);
    const float support = city.driveHeight(position, h);
    if (std::abs(support - position.z) > 1.f) return;
    if (h.valid() && std::abs(h.groundZ - position.z) < 1.f) road = h.road;
    position.z = support;
}

// Repair expands the shell only along the chassis. Keep the folded footprint
// inside the restored one, so a repair cannot move sideways or cross a post.
bool makeRepairRoom(Vehicle& v, const Vehicle& previous, const City& city, const Traffic& traffic, bool& syncPose, const Course* fenced) {
    syncPose = false;
    const Spec& s = spec(v.model);
    if (s.bike) return true;
    const V2 f = dir(v.yaw);
    SweepBody folded{v.p, v.p, f, f, {0, .5f * s.width}, s.height};
    SweepBody full = folded;
    fitShell(folded, v.damage, s);
    fitShell(full, Damage{}, s);
    const float growth = full.half.x - folded.half.x;
    if (growth <= 0) return true;

    // Traffic stays exactly where it is. No impulses, broken props or lane
    // releases are allowed while looking for room.
    auto clearance = [&](const SweepBody& body) {
        Contact hit;
        sweepScenery(hit, city, fenced, body, &traffic.broken);
        for (const auto& car : traffic.cars) {
            const V2 axis = dir(car.yaw);
            SweepBody other{car.p, car.p, axis, axis, {car.halfLength(), car.halfWidth()}, car.height()};
            fitTrafficShell(other, car);
            sweepSolid(hit, body, other);
        }
        return hit.time;
    };
    if (clearance(full) == 1) {
        // On rebound the current bumper can be clear one tick before the
        // interpolated one. Keep ordinary free-driving interpolation intact.
        full.end = previous.p;
        full.last = dir(previous.yaw);
        syncPose = clearance(full) < 1;
        return true;
    }

    // A sweep of the shorter shell measures how much of the missing length
    // fits at each end. Use the closest allowed position to the original.
    auto space = [&](float sign) {
        const float distance = 2 * growth;
        folded.end = v.p + V3{f * (sign * distance), 0};
        const float t = clearance(folded);
        return t == 1 ? distance : std::max(0.f, t * distance - .002f);
    };
    const float minFront = 2 * growth - space(-1);
    const float maxFront = space(1);
    if (minFront > maxFront) return false;
    const float front = growth + (full.shift - folded.shift);
    const float move = clamp(front, minFront, maxFront) - front;
    V3 p = v.p + V3{f * move, 0};
    const Hit road = city.sample(p, v.road);
    p.z = city.driveHeight(p, road);
    if (std::abs(p.z - v.p.z) > .2f) return false;

    // Check each tire on the actual deck, including over water. A repair
    // must not drop a wheel off the quay or drive it up a curb in one tick.
    for (float x : {.5f * s.wheelbase, -.5f * s.wheelbase}) {
        for (float y : {-.5f * s.track, .5f * s.track}) {
            auto support = [&](V3 center) {
                const V3 tire = center + V3{f * x + right(f) * y, 0};
                return city.tireHeight(tire, city.sample(tire, v.road),
                                       x > 0 ? s.frontRadius : s.rearRadius) - center.z;
            };
            const float height = support(p);
            if (std::abs(height) >= 1.f || std::abs(height - support(v.p)) > .05f) return false;
        }
    }
    full.start = full.end = p;
    if (clearance(full) < 1) return false;
    v.p = p;
    if (road.valid() && std::abs(road.groundZ - p.z) < 1.f) v.road = road.road;
    syncPose = true;
    return true;
}

static void releaseLane(TrafficCar& car, const SweepBody& body, const City& city, float previousZ, float dt) {
    const float hitSpeed = len(body.velocity-car.velocity.xy());
    // Resting bumpers aren't new crashes. Let a driver already merging
    // out of a pileup finish that maneuver while the contact is gentle.
    const bool resting=car.hold<0 && hitSpeed<.3f;
    if (resting && car.arcLength>0) return;
    if (car.hold>=0) car.stance=car.previous.stance=trafficStance(city,car);
    car.p = body.end;
    followRoad(car.p, car.road, city);
    car.yaw = heading(body.last);
    car.yawRate = body.spin;
    car.velocity = {body.velocity, (car.p.z - previousZ) / dt};
    car.speed = len(body.velocity);
    if (!resting) car.hold = std::min(car.hold,-lerp(1.f,6.f,smooth(2.f,12.f,hitSpeed)));
    car.braking = true;
    car.node = car.next = -1;
    car.progress = car.arcLength = car.indicator = 0;
}

static SweepBody vehicleSweep(const Vehicle& v, V3 previous, float previousYaw) {
    const Spec& s = spec(v.model);
    const float lean = s.bike ? .5f * s.height * std::sin(v.roll) : 0.f;
    const float radius = s.bike ? .33f * s.wheelbase : .28f * s.length;
    SweepBody body{previous, v.p, dir(previousYaw), dir(v.yaw),
                   {.5f * s.length, .5f * s.width + std::abs(lean)}, s.height, lean,
                   (s.frontWeight - .5f) * s.wheelbase, 1 / s.mass, 1 / (s.mass * radius * radius),
                   v.velocity.xy(), v.yawRate};
    if (v.freeMotion()) {
        body.end.z+=v.heave;
        if (v.tumbling) {
            // Resolve the rotating footprint against scenery from its low
            // edge. Wheel and roof support are handled by the 3D solver.
            body.end.z=v.p.z;
            body.start.z=v.p.z;
        }
    }
    fitShell(body, v.damage, s);
    if (v.overboard) body.correction=-1;
    return body;
}

// Both dynamics and lane following have predicted the end of the step. Visit
// contacts in time order and resweep the remaining motion after each impulse,
// including cars knocked off their lanes into a second car or a barrier.
static void solveContacts(const City& city, Vehicle& v, V3 previous, float dt,
                          std::span<SweepBody> bodies, std::vector<Breakage>* broken, Race* grid=nullptr,
                          bool guest=false) {
    if (dt <= 0) return;
    const float integratedZ = v.p.z, pitchRate = v.pitchRate, rollRate = v.rollRate;
    v.fadeImpact(dt);
    // Leaning on a rail or wall at speed brakes like the pedal. Otherwise it would carry a car
    // through a bend faster than its tires can. Touching one and steering away stays cheap.
    v.pressed = clamp(v.pressed - 5.f * dt, 0.f, 16.f);
    const float grind = 75.f * smooth(4.f, 12.f, v.pressed) * smooth(20.f, 42.f, v.scrapeSpeed) * dt;
    v.velocity -= V3{v.velocity.xy() * (grind / std::max(1.f, len(v.velocity.xy()))), 0};
    const int count = int(bodies.size());
    SweepBody& player = bodies[0];
    player = vehicleSweep(v, previous, v.yaw - v.yawRate * dt);
    player.racer = Wreck::Player;

    // How far to push two bodies apart now. Jammed street cars part gently and only once a step:
    // pushed all the way in turn, a full row between two rails would rattle.
    const auto parting = [](const SweepBody& a, const SweepBody& b, float depth) {
        const bool jammed = (a.car || b.car) && b.invMass > 0;
        const bool done = jammed ? a.touched && b.touched : a.correction == 0 && (b.invMass == 0 || b.correction == 0);
        if (depth > 0 && done) return 0.f;
        return .002f + (jammed ? std::min(depth, .002f + .2f * depth) : depth);
    };
    // After that an overlap only counts while they press on, so it neither uses up the passes
    // of the others nor holds anyone still.
    const auto open = [&](const SweepBody& a, const SweepBody& b, const Contact& hit) {
        if (parting(a, b, hit.depth) > 0) return true;
        const V2 rb = b.invMass > 0 ? (a.start - b.start).xy() + hit.arm - b.first * b.offset : V2{};
        return dot(surfaceSpeed(a, b, hit.arm - a.first * a.offset, rb), hit.normal) < -.01f;
    };

    // Every crash with a street car is solved once, by the Mac whose player caused it. A friend's own Mac
    // finds out whether they hit one, and what a car they hit runs into next.
    const auto elsewhere = [&](const SweepBody& a, const SweepBody& b) {
        if (!a.car && !b.car) return false;
        if (!a.ours && !b.ours) return true;
        if (a.car && b.car) return !guest && !(a.ours && b.ours);
        return a.car && (b.driver == SweepBody::Driver::Friend || (!guest && !b.ours && b.invMass > 0));
    };

    const Course* fenced = grid ? grid->fenced(city) : nullptr;
    V2 slope;
    bool sloped = false;
    float remaining = dt;
    // Where each body is and how far it can reach in the rest of the step. Most pairs are streets apart, and a body is large.
    std::vector<V3> reach(bodies.size());
    for (int pass = 0; pass < 32; ++pass) {
        for (int i = 0; i < count; ++i) {
            const SweepBody& b = bodies[i];
            reach[i] = {b.start.xy(), 3.01f + len(b.end - b.start) + (b.invMass > 0 ? 0.f : len(b.half))};
        }
        Contact hit;
        int first = -1, second = -1;
        for (int i = 0; i < count; ++i) {
            SweepBody& a = bodies[i];
            if (a.correction < 0) continue;
            // Rival drivers manage their own spacing. The player and ordinary
            // traffic sweep against them, and traffic can also hit one another.
            // In a room a friend can bump them as well, and whoever slides or attacks hits the others.
            if (i != 0 && !a.car && !a.rival) continue;
            // A shove can reach the wall in the remainder of this very step. Keep checking
            // as the driver steers away. Remote drivers resolve scenery on their own Mac.
            const bool pushed = a.rival && a.ours && (a.touched || a.rival->wreck.touched < Wreck::Shoved ||
                                a.rival->scrapeSpeed > 0 || (fenced && (a.loose || a.rival->wreck.out())));
            if (i == 0 || pushed || (a.car && a.ours && (a.touched || a.car->hold < 0))) {
                if (!a.swept) {
                    a.wall = {};
                    const Vehicle* vehicle = i == 0 ? &v : a.rival;
                    const float fromZ = i == 0 ? previous.z : a.start.z;
                    if (!vehicle || !vehicle->onLoop())
                        sweepScenery(a.wall, city, fenced, a, broken, vehicle && vehicle->freeMotion() ? fromZ : 0.f, vehicle);
                    a.swept = true;
                }
                if (a.wall.precedes(hit) && open(a, {}, a.wall)) {
                    hit = a.wall;
                    first = i;
                    second = -1;
                }
            }
            if (i == 0 && v.wreck.shielded()) continue;
            for (int j = i + 1; j < count; ++j) {
                const float near = reach[i].z + reach[j].z;
                if (len2((reach[i] - reach[j]).xy()) > near * near) continue;
                const SweepBody& b = bodies[j];
                if (b.correction < 0) continue;
                const bool meet = RivalsMeet && a.rival && b.rival && (a.loose || b.loose || a.target == b.racer || b.target == a.racer) &&
                                  !a.rival->wreck.safe() && !b.rival->wreck.safe();
                if (i != 0 && !a.car && !meet && (a.driver == b.driver || b.driver == SweepBody::Driver::None)) continue;
                if (elsewhere(a, b)) continue;
                const V3 d = a.start - b.start;
                const V3 move = (a.end - b.end) - d;
                const float range = 6.f + len(move) + (b.invMass > 0 ? 0.f : len(b.half));
                if (len2(d) > range * range) continue;
                Contact pair;
                sweepSolid(pair, a, b);
                if (pair.precedes(hit) && open(a, b, pair)) {
                    hit = pair;
                    first = i;
                    second = j;
                }
            }
        }
        if (first < 0) break;
        for (int i = 0; i < count; ++i) bodies[i].advance(hit.time);
        remaining *= 1.f - hit.time;

        SweepBody wall;
        SweepBody& a = bodies[first];
        SweepBody& b = second < 0 ? wall : bodies[second];
        if (first == 0) b.struck = true;
        if (first == 0 ? b.car != nullptr : guest && a.car && second >= 0 && (b.car || b.ours))
            a.struck = b.struck = a.ours = b.ours = true;
        // Body zero is the player. A wall, plane, prop or civilian never wins a chase,
        // and neither does a touch before the hunter may go. A room's host decides its own.
        if (first==0 && second>0 && !b.car && b.invMass>0 && grid && grid->tag() && !grid->event && !grid->finished() && grid->clock()>0 && !b.out &&
            !v.wreck.safe() && !(b.rival && b.rival->wreck.safe()))
            grid->tagged=true;
        // A breakaway base resists the initial strike, then lets go. Resolve
        // against its free mass and continue sweeping the rest of the step.
        if (broken && hit.prop) {
            const V2 pointSpeed = a.velocity + right(hit.arm - a.first * a.offset) * a.spin;
            const float closing = -dot(pointSpeed, hit.normal);
            const Breakaway& piece = breakaway(hit.prop->fixture);
            if (closing >= piece.hold) {
                wall.start = wall.end = hit.prop->base;
                // A motorcycle is so light that a lamp would stop it. It takes no more speed from one than from a car.
                wall.invMass = (first == 0 && spec(v.model).bike ? 1500.f * a.invMass : 1.f) / piece.mass;
                resolveImpact(a, wall, hit, v, true, dt, true);
                // Light things are dragged along for a moment, so even a cone costs a little. A lamp weighs enough by itself.
                a.velocity += hit.normal * (closing * (std::hypot(piece.mass, 36.f) - piece.mass) / 1700.f);
                broken->push_back({*hit.prop, unit(wall.velocity, -hit.normal), closing, 0});
                for (auto& body : bodies) body.swept = false;
                a.redirect({}, remaining);
                continue;
            }
        }
        if (first == 0) {
            // Bumpers follow the ground, so on a bank the blow lands higher or lower than the axles.
            if (!sloped && !v.freeMotion() && v.p.y > CityEdge) city.driveHeight(v.p, city.sample(v.p, v.road), &slope);
            sloped = true;
            hit.height += dot(slope, hit.arm);
            if (second > 0 && b.invMass > 0) v.pushing = .25f; // Not a bin or a sign on its own.
        }
        resolveImpact(a, b, hit, v, broken != nullptr, dt);
        const float push = parting(a, b, hit.depth) / (a.invMass + b.invMass);
        a.redirect(hit.normal * std::min(a.correction, push * a.invMass), remaining);
        if (second >= 0)
            b.redirect(-hit.normal * std::min(b.correction, push * b.invMass), remaining);
    }

    if (v.overboard) return;
    // Dynamics stores vertical motion as deck motion plus suspension travel.
    // Changing the ground reference after a slide must not launch the body.
    // A landing can bring the ground up by the height of a whole block at once.
    v.p = {player.end.xy(), std::abs(integratedZ - previous.z) < 1.f ? previous.z : integratedZ};
    if (player.touched) {
        v.yaw = heading(player.last);
        v.yawRate = player.spin;
        // Limit the total suspension impulse even if trapped between two cars.
        v.pitchRate = clamp(v.pitchRate, pitchRate - 1.4f, pitchRate + 1.4f);
        v.rollRate = clamp(v.rollRate, rollRate - 1.4f, rollRate + 1.4f);
        // Barriers stand square to the road. A car climbing a bank stops along it instead of hopping on upward.
        v.heaveRate += dot(slope, player.velocity - v.velocity.xy());
        v.velocity = {player.velocity, v.velocity.z};
    }
    // Whoever flies into a wall this hard has lost the car.
    if (v.freeMotion() && !v.tumbling && v.crashAge==0 && v.crashSpeed>11) startTumble(v);
    if (v.freeMotion() || v.onLoop()) {
        v.p.z=integratedZ;
        catchNet(v,previous);
        return;
    }
    catchNet(v,previous);
    followRoad(v.p, v.road, city);
    const float groundSpeed = v.velocity.z + (v.p.z - integratedZ) / dt;
    if (v.p.z != integratedZ) {
        // followRoad accepts a full metre. Keep the body at takeoff height when it steps off a park block.
        if (std::abs(integratedZ - v.p.z) < 1.f || (integratedZ > v.p.z && stuntParkAt(v.p))) v.heave += integratedZ - v.p.z;
        v.heaveRate += v.velocity.z - groundSpeed;
    }
    v.velocity.z = groundSpeed;
}

// How hard an explosion hits something there: 1 beside it, still half at the radius, and beyond that only a gust.
static float blastForce(const City& city, V3 from, V3 to) {
    const float far = len(to-from)/Damage::BlastRadius;
    if (far >= 1.6f) return 0;
    const float force = lerp(1.f,.5f,smooth(.15f,1.f,far))*smooth(1.6f,1.f,far);
    return force > .08f && openLine(city,from+Up*1.5f,to+Up*1.5f) ? force : 0;
}

// What that does to a body with this forward direction. Its top goes over away from the fire.
struct Toss {
    Knock knock{};
    V2 tip{}; // Pitch and roll rates.
    float rise=0;
};
static Toss tossed(V3 from, V3 p, V2 f, V2 half, float mass, float force) {
    const V2 gap = (p-from).xy(), way = unit(gap,f);
    const float light = force*clamp(std::sqrt(1500.f/mass),.55f,1.2f);
    // Never quite square, or a whole queue would only nod.
    const V2 push = rotate(way,.35f*std::sin(p.x+1.7f*p.y));
    const float along = dot(f,push), across = cross(f,push);
    const float edge = std::min(half.x/std::max(.01f,std::abs(dot(f,way))),half.y/std::max(.01f,std::abs(cross(f,way))));
    const float over = 3.6f*light*std::sqrt(force);
    return {{way*(10.5f*light),way*-std::min(edge,len(gap)),way,4.5f*light*along*across},{-.45f*over*along,over*across},7.4f*light};
}

static void throwVehicle(Vehicle& v, V3 from, float force) {
    const Spec& s = spec(v.model);
    const bool close = len(v.body().origin-from) <= Damage::BlastRadius;
    const Toss toss = tossed(from,v.body().origin,dir(v.yaw),{.5f*s.length,.5f*s.width},s.mass,force);
    takeKnock(v,toss.knock);
    v.parking = false;
    v.impact = std::max(v.impact,force);
    if (!close) return;
    v.strike(toss.knock.arm,toss.knock.normal,25.f*force,25.f*force,0,.6f*s.width);
    v.rider.blow += V3{toss.knock.velocity,0}; // It takes the rider along.
    v.pitchRate += toss.tip.x;
    v.rollRate += toss.tip.y;
    v.heaveRate += v.velocity.z+toss.rise;
    v.velocity.z = 0;
    startTumble(v);
}

static void throwCar(TrafficCar& car, const City& city, V3 from, float force, bool ours, float crashScale, float dt) {
    const Toss toss = tossed(from,car.p,dir(car.yaw),{car.halfLength(),car.halfWidth()},car.mass(),force);
    if (ours) {
        SweepBody body;
        body.end = car.p;
        body.last = dir(car.yaw);
        body.velocity = car.velocity.xy()+toss.knock.velocity;
        body.spin = car.yawRate+toss.knock.spin;
        if (len(car.p-from) <= Damage::BlastRadius)
            car.damage.strike(car.chassis(),trafficFrame(city,car),car.velocity,toss.knock.arm,toss.knock.normal,25.f*force,25.f*force,0,car.halfWidth(),crashScale);
        releaseLane(car,body,city,car.p.z,dt);
    }
    // How it turns over is up to every Mac that sees it.
    car.rock += toss.tip;
    if (len(car.p-from) <= Damage::BlastRadius) car.rise = std::max(car.rise,0.f)+toss.rise;
}

static void topple(const City& city, Traffic& traffic, V3 from) {
    constexpr float reach = Damage::BlastRadius;
    for (int y = cellCoord(from.y-reach); y <= cellCoord(from.y+reach); ++y) for (int x = cellCoord(from.x-reach); x <= cellCoord(from.x+reach); ++x) {
        const auto cell = city.cells.find(cellKey(x,y));
        if (cell == city.cells.end()) continue;
        for (const Footprint& prop : cell->second.fixtures) {
            const Breakaway& piece = breakaway(prop.fixture);
            const V3 gap = prop.base-from;
            if (piece.mass <= 0 || len2(gap) > reach*reach || traffic.broken.size() >= 200) continue;
            if (std::ranges::any_of(traffic.broken,[&](const Breakage& hit) { return hit.matches(prop.base); })) continue;
            const V2 way = unit(gap.xy(),{1,0});
            const float speed = 16.f*std::min(1.f,std::sqrt(60.f/piece.mass))*blastForce(city,from,prop.base-V3{way*std::min(len(gap.xy()),.5f*len(prop.size)+.3f),0});
            if (speed >= piece.hold) traffic.broken.push_back({prop,way,speed,0});
        }
    }
}

// All the engines have taken their step before a blast can light a neighbour.
// That gives every new fire its full ten seconds, in any traffic order.
static void resolveFires(const City& city, Traffic& traffic, Vehicle& player, float dt, Race* grid, bool allowLocalSpread) {
    const bool driving = !player.overboard && (!grid || !grid->active);
    const bool held = grid && grid->active && grid->elapsed < grid->launch(); // On the grid nothing moves before GO.
    const auto current = [&](const TrafficCar& car) {
        return car.id >= 0 && (!traffic.seat || (car.id > 0 && traffic.clock-car.link.time <= Traffic::Forgotten));
    };
    const auto due = [](const Damage& d) { return d.fireTicks == Damage::FireTicks && d.onFire(); };
    const auto detonate = [&](Vehicle& car) {
        if (!due(car.damage)) return;
        car.damage.explode(spec(car.model),car.body(),car.velocity+Up*car.heaveRate);
        car.rpm = car.burn = car.exhaustPulse = 0;
    };
    std::vector<std::pair<V3,const Damage*>> blasts;
    const auto collect = [&](Damage& damage, bool counts) {
        for (auto& burst : damage.bursts)
            if (std::exchange(burst.fresh,false) && counts) blasts.push_back({{burst.at.xy(),burst.ground},&damage});
    };
    if (driving) detonate(player);
    collect(player.damage,driving && allowLocalSpread);
    const std::size_t opponents = grid ? grid->opponents() : 0;
    for (std::size_t i = 0; i < opponents; ++i) {
        auto& rival = grid->rivals[i];
        const bool counts = !grid->active && rival.person() && rival.solid && !rival.car.overboard && !rival.feed.menu && rival.feed.time >= 0;
        if (counts) detonate(rival.car);
        collect(rival.car.damage,counts);
    }
    for (auto& car : traffic.cars) {
        const bool counts = current(car);
        if (counts && due(car.damage)) car.damage.explode(car.chassis(),trafficFrame(city,car),car.velocity);
        collect(car.damage,counts);
    }
    player.blast *= std::exp(-dt/.3f);
    // Every Mac throws, dents and lights only the vehicles it drives, and learns from the others what became of theirs.
    for (const auto& [from,source] : blasts) {
        player.blast = std::max(player.blast,smooth(90.f,.5f*Damage::BlastRadius,len(player.p-from)));
        topple(city,traffic,from);
        const auto ignite = [&, at=from](Damage& damage, V3 p, float yaw) {
            if (player.crashScale > 0 && len(p-at) <= .55f*Damage::BlastRadius) damage.ignite(dot((at-p).xy(),dir(yaw)) >= 0 ? 1.f : -1.f);
        };
        if (!player.overboard && !held && !player.wreck.shielded() && &player.damage != source)
            if (const V3 p = player.body().origin; const float force = blastForce(city,from,p)) {
                if (driving) ignite(player.damage,p,player.yaw);
                throwVehicle(player,from,force);
            }
        for (std::size_t i = 0; i < opponents && !held; ++i) {
            auto& rival = grid->rivals[i];
            Vehicle& car = rival.car;
            if (rival.remote() || !rival.here || !rival.solid || car.overboard || car.wreck.shielded()) continue;
            const float force = blastForce(city,from,car.body().origin);
            if (!force) continue;
            throwVehicle(car,from,force);
            rival.speed = std::max(0.f,dot(dir(car.yaw),car.velocity.xy()));
        }
        for (auto& car : traffic.cars) {
            if (&car.damage == source || !current(car)) continue;
            const float force = blastForce(city,from,car.p);
            if (!force) continue;
            const bool ours = car.link.driver == traffic.seat;
            if (ours) ignite(car.damage,car.p,car.yaw);
            throwCar(car,city,from,force,ours,player.crashScale,dt);
        }
    }
}

void Traffic::resolveContacts(const City& city, Vehicle& player, V3 previous, float dt, Race* grid, bool allowLocalSpread) {
    if (dt <= 0) return;
    for (auto& entry : broken) entry.age = std::min(60.f, entry.age + dt);
    const std::size_t count = std::min<std::size_t>(cars.size(), Crowd);
    const std::size_t opponents = grid ? grid->opponents() : 0;
    constexpr std::size_t MoverLimit = 32;
    std::vector<SweepBody> bodies(1 + count + opponents + MoverLimit);
    for (std::size_t i = 0; i < count; ++i) {
        TrafficCar& c = cars[i];
        const float r = c.gyration();
        auto& body = bodies[i + 1];
        body = {c.previous.p, c.p, dir(c.yaw - c.yawRate * dt), dir(c.yaw),
                {c.halfLength(), c.halfWidth()}, c.height(), 0, 0,
                1 / c.mass(), 1 / (c.mass() * r * r), c.velocity.xy(), c.yawRate};
        body.car = &c;
        body.ours = c.link.driver == seat;
        fitTrafficShell(body, c);
    }
    // Keep rivals in grid order after the street cars, then the aircraft.
    for (std::size_t i = 0; i < opponents; ++i) {
        auto& rival = grid->rivals[i];
        auto& body = bodies[count + 1 + i];
        if (!rival.here || !rival.solid || rival.car.wreck.shielded()) {
            body.correction = -1; // Nobody to run into.
            continue;
        }
        body = vehicleSweep(rival.car, rival.previous.freeMotion() ? rival.previous.body().origin : rival.previous.p, rival.previous.yaw);
        body.rival = &rival.car;
        body.racer = int(i);
        body.ours = !rival.remote();
        body.out = rival.progress.finish > 0;
        body.loose = rival.loose > 0;
        if (rival.attack != Race::Rival::Attack::None) body.target = rival.target;
        if (grid->company && rival.driver != Race::Rival::Driver::Host)
            body.driver = rival.remote() ? SweepBody::Driver::Friend : SweepBody::Driver::Computer;
    }
    std::size_t total = count + 1 + opponents;
    for (const auto& [part, velocity] : movers) {
        if (total == bodies.size()) break;
        const V2 f = dir(part.yaw);
        SweepBody& body = bodies[total++];
        body = {part.base - velocity * dt, part.base, f, f, part.size * .5f, part.height};
        body.ours = false;
        body.velocity = velocity.xy();
    }
    solveContacts(city, player, previous, dt, std::span(bodies).first(total), &broken, grid, seat > 0);
    for (std::size_t i = 0; i < count; ++i) {
        const auto& body = bodies[i + 1];
        if (!body.touched || !body.ours) continue;
        auto& link = cars[i].link;
        const double struck = body.struck ? clock : link.struck, heard = link.time;
        link = {};
        link.driver = seat;
        link.struck = struck;
        link.time = heard;
        releaseLane(cars[i], body, city, cars[i].previous.p.z, dt);
    }
    for (std::size_t i = 0; i < opponents; ++i) {
        const auto& body = bodies[count + 1 + i];
        if (!body.touched) continue;
        auto& rival = grid->rivals[i];
        Vehicle& car = rival.car;
        if (rival.remote()) {
            // That Mac solves its own half. Expect the same answer until it arrives.
            rival.touched = true;
            rival.shove += body.velocity - car.velocity.xy();
            if (body.struck) rival.swing += body.spin - car.yawRate; // Between two others that is too much of a guess.
            rival.knock = body.knock;
            continue;
        }
        // The driver rebuilds its pose from distance and offset each step.
        // Carry over the solved displacement so it cannot snap through us.
        // Both follow the course, even when a hit has turned the car across it.
        const V2 forward = dir(car.yaw);
        const V2 shift = body.end.xy() - car.p.xy();
        V2 along = forward;
        if (!grid->tag()) {
            const Course& course = city.courses[grid->course];
            const float s = rival.progress.distance;
            along = unit(course.at(course.circuit && s >= course.length() ? std::fmod(s, course.length()) : s).tangent.xy());
        }
        rival.progress.distance += dot(along, shift);
        rival.offset += cross(along, shift);
        // Keep the lateral impulse for steering recovery, but cap the speed
        // gain from a rear hit so it cannot launch the driver down the course.
        const V2 delta = body.velocity - car.velocity.xy();
        const float before=rival.speed;
        // More of a push to the side, or more of a spin, than tires can hold throws it off its line. From then on it slides, see regain().
        if (!grid->tag() && !city.courses[grid->course].jump && !car.wreck.out() && (std::abs(cross(forward, delta)) > 2.5f || std::abs(body.spin - car.yawRate) > .6f))
            rival.loose = std::max(rival.loose, dt);
        rival.speed = std::max(0.f, before + (rival.loose > 0 ? dot(forward, delta) : std::min(Race::Rival::Shoved, dot(forward, delta))));
        if (before-rival.speed>9.f && rival.speed<1.5f)
            rival.blocked=std::max(rival.blocked,1.75f);
        car.p = car.freeMotion() ? V3{body.end.xy(),car.p.z} : body.end;
        car.yaw = heading(body.last);
        car.yawRate = body.spin;
        car.velocity = {body.velocity, car.velocity.z};
        car.clean = 0;
    }
    resolveFires(city,*this,player,dt,grid,allowLocalSpread);
}

void constrainVehicle(Vehicle& v, const City& city, V3 previous, float dt, std::vector<Breakage>* broken) {
    // Spawn probes need the same footprint correction without recording damage.
    std::array<SweepBody, 1> bodies;
    solveContacts(city, v, previous, dt, bodies, broken);
}

} // namespace night

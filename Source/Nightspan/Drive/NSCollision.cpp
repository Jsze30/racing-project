#include "NSVehicle.h"
#include <span>

namespace night {

// One unconsumed portion of a fixed step. Positions refer to the axle midpoint,
// velocity to the mass center. A stationary footprint has zero inverse mass.
struct SweepBody {
    V3 start{}, end{};
    V2 first{}, last{}, half{};
    float height = 0, lean = 0, offset = 0;
    float invMass = 0, invYaw = 0;
    V2 velocity{};
    float spin = 0, correction = .10f;
    bool touched = false;

    V2 center() const { return start.xy() + right(first) * lean; }
    V2 finish() const { return end.xy() + right(last) * lean; }

    void advance(float t) {
        start = lerp(start, end, t);
        first = unit(lerp(first, last, t), last);
    }

    void redirect(V2 separation, float seconds) {
        touched = true;
        correction -= len(separation);
        start += V3{separation, 0};
        // A deep overlap can exhaust the separation budget. Keep the safe
        // pose until the next step instead of advancing through the obstacle.
        if (correction < .0001f) {
            correction = 0;
            last = first;
            end = start;
            return;
        }
        last = rotate(first, spin * seconds);
        const V2 move = velocity * seconds + (first - last) * offset;
        end = {start.xy() + move, end.z};
    }
};

// Normal points into the first body. Initial penetration takes priority over
// later impacts. A pair with no contact leaves time at one.
struct Contact {
    float time = 1, depth = 0;
    V2 normal{}, arm{};
    float span = 0, height = .42f;
    bool rail = false;

    bool precedes(const Contact& other) const {
        return time < other.time || (time == other.time && depth > other.depth);
    }
};

static float projectedRadius(V2 half, V2 forward, V2 axis) {
    return half.x * std::abs(dot(forward, axis)) + half.y * std::abs(cross(forward, axis));
}

// Project only the part of the incident edge touching the reference plane.
// A small contact tolerance lets nearly square bumpers bear across their width.
static std::pair<float,float> bearingEdge(V2 half, V2 forward, V2 toward, V2 tangent) {
    V2 face = forward, along = right(forward);
    if (std::abs(dot(along, toward)) > std::abs(dot(face, toward))) {
        std::swap(face, along);
        std::swap(half.x, half.y);
    }
    const float slope = dot(along, toward);
    const float corner = std::copysign(half.y, slope);
    const float reach = std::min(2 * half.y, .016f / std::max(.00001f, std::abs(slope)));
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
    const auto [loA, hiA] = bearingEdge(a.half, f, -n, tangent);
    const auto [loB, hiB] = bearingEdge(b.half, g, n, tangent);
    const float lateral = -dot(lerp(start, end, enter), tangent);
    const float lo = std::max(loA, lateral + loB), hi = std::min(hiA, lateral + hiB);
    candidate.span = std::max(0.f, hi - lo);
    candidate.arm = right(f) * a.lean - n * projectedRadius(a.half, f, n)
                  + tangent * clamp(.5f * (lo + hi), loA, hiA);
    hit = candidate;
}

static void sweepScenery(Contact& hit, const City& city, const SweepBody& body) {
    const int cx = cellCoord(body.start.x), cy = cellCoord(body.start.y);
    const float reach = len(body.half) + len(body.finish() - body.center()) + std::abs(body.lean);
    // Lots belong to their center cell and fixtures to their road span.
    // Include overhangs from adjacent cells, but reject other decks.
    auto sweep = [&](const Footprint& bounds) {
        if (bounds.base.z >= body.start.z + body.height || bounds.base.z + bounds.height <= body.start.z) return;
        const V2 extent = bounds.size * .5f;
        const float range = extent.x + extent.y + reach;
        if (len2(bounds.base.xy() - body.start.xy()) > range * range) return;
        const V2 f = dir(bounds.yaw);
        sweepSolid(hit, body, {bounds.base, bounds.base, f, f, extent, bounds.height});
    };
    for (int y = cy - 1; y <= cy + 1; ++y) {
        for (int x = cx - 1; x <= cx + 1; ++x) {
            auto it = city.cells.find(cellKey(x, y));
            if (it == city.cells.end()) continue;
            for (int id : it->second.lots) sweep(city.lots[id]);
            for (const auto& fixture : it->second.fixtures) sweep(fixture);
        }
    }
}

// Each span sweeps a disk out to the rail, or to the back of the paved walk.
// At a junction the driveable area is the union, even where the widths differ.
// The twin vaults share an overhead beam. Their center strip stays open all
// the way through the portals, with raised maintenance walks at halfWidth.

static V2 toSpine(const Road& road, int i, V2 point) {
    const V2 a = road.path[i].xy(), d = road.path[i + 1].xy() - a;
    const V2 ap = point - a;
    return d * sat(dot(ap, d) / len2(d)) - ap;
}

static void sweepEdge(Contact& hit, const City& city, std::span<const Span> spans,
                      V2 point, V2 move, V2 arm, V2 endArm) {
    const V2 end = point + move;
    float time = 0;
    V2 inward{};
    // A segment that contains both endpoints covers the whole sweep. Otherwise
    // walk to its exit and continue only if a neighboring span covers that exit.
    for (std::size_t step = 0; step <= spans.size(); ++step) {
        const V2 p = point + move * time;
        float depth = std::numeric_limits<float>::infinity();
        Span closest;
        V2 correction{};
        for (Span span : spans) {
            const Road& road = city.roads[span.road];
            const float radius = road.edgeRadius();
            const V2 delta = toSpine(road, span.segment, p);
            const float gap = len(delta) - radius;
            if (gap <= 0 && len(toSpine(road, span.segment, end)) <= radius) return;
            if (gap < depth) {
                depth = gap;
                closest = span;
                correction = delta;
            }
        }

        if (depth > 0) {
            if (step == 0) inward = unit(correction);
            Contact sample{time, step == 0 ? depth : 0.f, inward, lerp(arm, endArm, time)};
            sample.rail = true;
            // Keep the extreme samples of one coplanar patch. The first
            // perimeter point visited must not decide the spin of a square hit.
            if (hit.rail && dot(hit.normal, inward) > .9998f &&
                std::abs(hit.depth - sample.depth) + std::abs(hit.time - time) * len(move) < .012f) {
                const V2 tangent = right(hit.normal);
                const float offset = dot(sample.arm - hit.arm, tangent);
                const float lo = std::min(-.5f * hit.span, offset);
                const float hi = std::max(.5f * hit.span, offset);
                hit.arm += tangent * (.5f * (lo + hi));
                hit.span = hi - lo;
                if (sample.precedes(hit)) {
                    hit.depth = sample.depth;
                    hit.time = time;
                    hit.normal = inward;
                }
            } else if (sample.precedes(hit)) {
                hit = sample;
            }
            return;
        }

        const Road& road = city.roads[closest.road];
        const float radius = road.edgeRadius();
        float inside = time, outside = 1;
        for (int i = 0; i < 12; ++i) {
            const float mid = (inside + outside) * .5f;
            if (len(toSpine(road, closest.segment, point + move * mid)) <= radius)
                inside = mid;
            else
                outside = mid;
        }
        time = outside;
        inward = unit(toSpine(road, closest.segment, point + move * time));
    }
}

static void sweepPavement(Contact& hit, const City& city, const SweepBody& body) {
    const V3 start{body.center(), body.start.z};
    const V2 move = body.finish() - body.center(), half = body.half;
    auto it = city.nearby.find(cellKey(cellCoord(start.x), cellCoord(start.y)));
    if (it == city.nearby.end()) return;
    const float reach = len(half) + len(move);
    // Keep ordinary junctions on the stack without truncating a dense fork.
    std::array<Span, 32> local;
    std::size_t count = 0;
    std::vector<Span> overflow;
    for (Span span : it->second) {
        const Road& road = city.roads[span.road];
        const V3 a = road.path[span.segment], b = road.path[span.segment + 1];
        const V2 d = b.xy() - a.xy();
        if (len2(d) == 0) continue;
        const float t = sat(dot(start.xy() - a.xy(), d) / len2(d));
        // Use the supported height before integration. A crossing above or below
        // cannot open a hole in a rail, even if it is closer in plan.
        if (std::abs(lerp(a.z, b.z, t) - start.z) > 1.f) continue;
        const float distance = len(lerp(a.xy(), b.xy(), t) - start.xy());
        const float radius = road.edgeRadius();
        if (distance > radius + reach + 1.f) continue;
        if (distance + reach < radius) return;
        if (count < local.size()) {
            local[count++] = span;
        } else {
            if (overflow.empty()) overflow.assign(local.begin(), local.end());
            overflow.push_back(span);
        }
    }
    if (count == 0) return;
    const std::span<const Span> spans = overflow.empty() ? std::span(local.data(), count) : std::span(overflow);

    // Trace each point between its actual poses, including the overhang swept
    // during rotation. A narrow fork can enter between corners at a junction.
    auto trace = [&](float x, float y) {
        const V2 arm = body.first * x + right(body.first) * (y + body.lean);
        const V2 endArm = body.last * x + right(body.last) * (y + body.lean);
        sweepEdge(hit, city, spans, body.start.xy() + arm,
                  (body.end - body.start).xy() + endArm - arm, arm, endArm);
    };
    const bool junction = spans.front().road != spans.back().road;
    const int across = junction ? 24 : 2;
    const int along = junction ? 48 : 4;
    for (float sign : {-1.f, 1.f}) {
        for (int i = 1; i < across; ++i)
            trace(half.x * sign, half.y * (2.f * i / across - 1));
        for (int i = 0; i <= along; ++i)
            trace(half.x * (2.f * i / along - 1), half.y * sign);
    }
}

// The wheel model integrates positive pitch nose up and positive roll right
// side down. A bumper below the mass center pitches the nose down on braking.
static void loadSuspension(Vehicle& v, const Spec& s, const Contact& hit, V2 delta) {
    const V2 f = dir(v.yaw);
    const float height = hit.height - s.cg - v.heave - dot(f, hit.arm) * std::sin(v.pitch)
                       + cross(f, hit.arm) * std::sin(v.roll);
    const float lever = clamp(height, -.25f, .25f) * smooth(.5f, 3.f, len(delta));
    const float rx = s.bike ? .31f : .38f * s.width;
    const float ry = s.bike ? .35f * s.wheelbase : .26f * s.length;
    v.pitchRate -= clamp(lever * dot(f, delta) / (ry * ry), -.55f, .55f);
    v.rollRate += clamp(lever * cross(f, delta) / (rx * rx), -.7f, .7f);
}

static float inverseAt(const SweepBody& body, V2 arm, V2 axis) {
    const float lever = cross(arm, axis);
    return body.invMass + lever * lever * body.invYaw;
}

// Solve one accumulated normal and friction impulse. Re-evaluate point speed
// after each change, including the steering recovery limit on collision spin.
// Otherwise a hard corner strike can leave the bumper driving through a post.
static void resolveImpact(SweepBody& a, SweepBody& b, Contact hit, Vehicle* player, bool live) {
    const V2 n = hit.normal, t = right(n);
    const V2 rb = b.invMass > 0 ? (a.start - b.start).xy() + hit.arm - b.first * b.offset : V2{};
    // Lean expands the rider's clearance, not the width of the chassis.
    // Map the contact back to the motorcycle before computing its torque.
    if (a.lean != 0) {
        const float side = cross(a.first, hit.arm);
        const float width = a.half.y - std::abs(a.lean);
        hit.arm += right(a.first) * (clamp(side, -width, width) - side);
    }
    const V2 ra = hit.arm - a.first * a.offset;
    const V2 va = a.velocity + right(ra) * a.spin;
    const V2 vb = b.velocity + right(rb) * b.spin;
    const float closing = -dot(va - vb, n), slide = dot(va - vb, t);
    if (closing <= 0) return;

    const float rebound = std::min(3.2f, .15f * closing * smooth(.6f, 4.f, closing));
    const float friction = hit.rail ? .11f : b.invMass > 0 ? .32f : .24f;
    const float normalMass = 1 / (inverseAt(a, ra, n) + inverseAt(b, rb, n));
    const float tangentMass = 1 / (inverseAt(a, ra, t) + inverseAt(b, rb, t));
    const float limitA = std::max(3.3f, std::abs(a.spin));
    const float limitB = std::max(3.3f, std::abs(b.spin));
    float jn = 0, jt = 0, spinA = a.spin, spinB = b.spin;
    V2 impulse{};
    auto relative = [&] {
        impulse = n * jn + t * jt;
        spinA = clamp(a.spin + cross(ra, impulse) * a.invYaw, -limitA, limitA);
        spinB = clamp(b.spin - cross(rb, impulse) * b.invYaw, -limitB, limitB);
        return a.velocity - b.velocity + impulse * (a.invMass + b.invMass)
             + right(ra) * spinA - right(rb) * spinB;
    };
    V2 speed = va - vb;
    for (int i = 0; i < 20; ++i) {
        const float oldN = jn, oldT = jt;
        jn = std::max(0.f, jn + normalMass * (rebound - dot(speed, n)));
        jt = clamp(jt - tangentMass * dot(relative(), t), -friction * jn, friction * jn);
        speed = relative();
        if (std::abs(jn - oldN) + std::abs(jt - oldT) < .01f) break;
    }
    a.velocity += impulse * a.invMass;
    b.velocity -= impulse * b.invMass;
    a.spin = spinA;
    b.spin = spinB;
    if (!player) return;

    player->p = a.start;
    player->yaw = heading(a.first);
    if (live) player->strike(hit.arm, n, closing, jn * a.invMass, slide, hit.span);
    player->impact = std::max(player->impact, smooth(.5f, 6.f, closing));
    if (closing > 1.f) player->parking = false;
    loadSuspension(*player, spec(player->model), hit, impulse * a.invMass);
}

static void followRoad(V3& position, int& road, const City& city) {
    const Hit h = city.sample(position, road);
    if (!h.valid() || std::abs(h.groundZ - position.z) > 1.f || h.distance > city.roads[h.road].edgeRadius()) return;
    road = h.road;
    position.z = h.groundZ;
}

static void releaseLane(TrafficCar& car, const SweepBody& body, const City& city, float previousZ, float dt) {
    car.p = body.end;
    followRoad(car.p, car.road, city);
    car.yaw = heading(body.last);
    car.yawRate = body.spin;
    car.velocity = {body.velocity, (car.p.z - previousZ) / dt};
    car.speed = len(body.velocity);
    car.hold = -1;
    car.braking = true;
    car.node = car.next = -1;
    car.progress = car.arcLength = car.indicator = 0;
}

// Both dynamics and lane following have predicted the end of the step. Visit
// contacts in time order and resweep the remaining motion after each impulse,
// including cars knocked off their lanes into a second car or a barrier.
static void solveContacts(const City& city, Vehicle& v, V3 previous, float dt,
                          std::span<TrafficCar> cars, const V3* previousCars, bool live) {
    if (dt <= 0) return;
    const Spec& s = spec(v.model);
    const float integratedZ = v.p.z, pitchRate = v.pitchRate, rollRate = v.rollRate;
    v.impact = approach(v.impact, 0, 5.f * dt);
    const float lean = s.bike ? .5f * s.height * std::sin(v.roll) : 0.f;
    const float radius = s.bike ? .33f * s.wheelbase : .28f * s.length;
    std::array<SweepBody, Traffic::Capacity + 1> bodies;
    SweepBody& player = bodies[0];
    player = {previous, v.p, dir(v.yaw - v.yawRate * dt), dir(v.yaw),
              {.5f * s.length, .5f * s.width + std::abs(lean)}, s.height, lean,
              (s.frontWeight - .5f) * s.wheelbase, 1 / s.mass, 1 / (s.mass * radius * radius),
              v.velocity.xy(), v.yawRate};
    const int count = 1 + int(cars.size());
    for (int i = 1; i < count; ++i) {
        const TrafficCar& c = cars[i - 1];
        const float r = .56f * c.halfLength();
        bodies[i] = {previousCars[i - 1], c.p, dir(c.yaw - c.yawRate * dt), dir(c.yaw),
                     {c.halfLength(), c.halfWidth()}, c.height(), 0, 0,
                     1 / c.mass(), 1 / (c.mass() * r * r), c.velocity.xy(), c.yawRate};
    }

    float remaining = dt;
    for (int pass = 0; pass < 16; ++pass) {
        Contact hit;
        int first = -1, second = -1;
        for (int i = 0; i < count; ++i) {
            const SweepBody& a = bodies[i];
            if (a.correction <= 0) continue;
            if (i == 0 || a.touched || cars[i - 1].hold < 0) {
                Contact wall;
                sweepScenery(wall, city, a);
                sweepPavement(wall, city, a);
                if (wall.precedes(hit)) {
                    hit = wall;
                    first = i;
                    second = -1;
                }
            }
            for (int j = i + 1; j < count; ++j) {
                const SweepBody& b = bodies[j];
                if (b.correction <= 0) continue;
                const V3 d = a.start - b.start;
                const V3 move = (a.end - b.end) - d;
                const float range = 6.f + len(move);
                if (len2(d) > range * range) continue;
                Contact pair;
                sweepSolid(pair, a, b);
                if (pair.precedes(hit)) {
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
        resolveImpact(a, b, hit, first == 0 ? &v : nullptr, live);
        const float push = (hit.depth + .002f) / (a.invMass + b.invMass);
        a.redirect(hit.normal * std::min(a.correction, push * a.invMass), remaining);
        if (second >= 0)
            b.redirect(-hit.normal * std::min(b.correction, push * b.invMass), remaining);
    }

    for (int i = 1; i < count; ++i)
        if (bodies[i].touched) releaseLane(cars[i - 1], bodies[i], city, previousCars[i - 1].z, dt);

    // Dynamics stores vertical motion as deck motion plus suspension travel.
    // Changing the ground reference after a slide must not launch the body.
    v.p = {player.end.xy(), previous.z};
    if (player.touched) {
        v.yaw = heading(player.last);
        v.yawRate = player.spin;
        // Limit the total suspension impulse even if trapped between two cars.
        v.pitchRate = clamp(v.pitchRate, pitchRate - .65f, pitchRate + .65f);
        v.rollRate = clamp(v.rollRate, rollRate - .85f, rollRate + .85f);
        v.velocity = {player.velocity, v.velocity.z};
    }
    followRoad(v.p, v.road, city);
    const float groundSpeed = (v.p.z - previous.z) / dt;
    if (player.touched && std::abs(integratedZ - v.p.z) < 1.f) {
        v.heave += integratedZ - v.p.z;
        v.heaveRate += v.velocity.z - groundSpeed;
    }
    v.velocity.z = groundSpeed;
}

void Traffic::resolveContacts(const City& city, Vehicle& player, V3 previous, const V3* previousCars, float dt) {
    const std::size_t count = std::min<std::size_t>(cars.size(), Capacity);
    solveContacts(city, player, previous, dt, {cars.data(), count}, previousCars, true);
}

void constrainVehicle(Vehicle& v, const City& city, V3 previous, float dt) {
    // Spawn probes need the same footprint correction without recording damage.
    solveContacts(city, v, previous, dt, {}, nullptr, false);
}

} // namespace night

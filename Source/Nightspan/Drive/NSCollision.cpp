#include "NSVehicle.h"
#include <span>

namespace night {

// Normal points into free space. Initial overlap takes priority over later impacts.
struct WallContact {
    float time = 1, depth = 0;
    V2 normal{};
};

static float projectedRadius(V2 half, V2 forward, V2 axis) {
    return half.x * std::abs(dot(forward, axis)) + half.y * std::abs(cross(forward, axis));
}

// Sweep the full footprint against an oriented solid. Intersect the time intervals
// on all four separating axes, including the moving car's two face normals.
static void sweepSolid(WallContact& hit, V2 start, V2 move, V2 half, V2 forward,
                       V2 center, V2 extent, V2 along) {
    float enter = -std::numeric_limits<float>::infinity(), leave = hit.time;
    float depth = std::numeric_limits<float>::infinity();
    V2 normal{}, escape{};
    for (V2 axis : {along, right(along), forward, right(forward)}) {
        const float radius = projectedRadius(half, forward, axis) + projectedRadius(extent, along, axis);
        const float d = dot(start - center, axis), speed = dot(move, axis);
        const float overlap = radius - std::abs(d);
        if (overlap < depth) {
            depth = overlap;
            escape = d < 0 ? -axis : axis;
        }
        if (std::abs(speed) < 1.e-7f) {
            if (overlap <= 0) return;
            continue;
        }
        const float near = (-std::copysign(radius, speed) - d) / speed;
        const float far = (std::copysign(radius, speed) - d) / speed;
        if (near > enter) {
            enter = near;
            normal = speed > 0 ? -axis : axis;
        }
        leave = std::min(leave, far);
        if (enter >= leave || leave <= 0) return;
    }
    if (depth > 0) {
        if (depth > hit.depth) hit = {0, depth, escape};
    } else if (enter >= 0 && enter < hit.time) {
        hit = {enter, 0, normal};
    }
}

static void sweepBuildings(WallContact& hit, const City& city, V3 start, V2 move,
                           V2 half, V2 forward, float height) {
    const int cx = cellCoord(start.x), cy = cellCoord(start.y);
    const float reach = len(half) + len(move);
    // Lots belong to their center cell, so include overhangs from adjacent cells.
    for (int y = cy - 1; y <= cy + 1; ++y) {
        for (int x = cx - 1; x <= cx + 1; ++x) {
            auto it = city.cells.find(cellKey(x, y));
            if (it == city.cells.end()) continue;
            for (int id : it->second.lots) {
                const Lot& lot = city.lots[id];
                if (lot.base.z >= start.z + height || lot.base.z + lot.height <= start.z) continue;
                const V2 extent = lot.size * .5f;
                const float range = extent.x + extent.y + reach;
                if (len2(lot.base.xy() - start.xy()) > range * range) continue;
                sweepSolid(hit, start.xy(), move, half, forward, lot.base.xy(), extent, dir(lot.yaw));
            }
        }
    }
}

// Each span sweeps a disk out to the rail, or to the back of the paved walk.
// At a junction the driveable area is the union, even where the widths differ.
// The twin vaults share an overhead beam. Their center strip stays open all
// the way through the portals, with raised maintenance walks at halfWidth.
static float edgeRadius(const Road& road) {
    const bool walk = road.deck == Deck::Ground && road.kind != Street::Ridge;
    return road.halfWidth + (walk ? 2.15f : 0.f);
}

static V2 toSpine(const Road& road, int i, V2 point) {
    const V2 a = road.path[i].xy(), d = road.path[i + 1].xy() - a;
    const V2 ap = point - a;
    return d * sat(dot(ap, d) / len2(d)) - ap;
}

static void sweepEdge(WallContact& hit, const City& city, std::span<const Span> spans,
                      V2 point, V2 move) {
    const V2 end = point + move * hit.time;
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
            const float radius = edgeRadius(road);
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
            if (step == 0) {
                if (depth > hit.depth) hit = {0, depth, unit(correction)};
            } else if (time < hit.time) {
                hit = {time, 0, inward};
            }
            return;
        }

        const Road& road = city.roads[closest.road];
        const float radius = edgeRadius(road);
        float inside = time, outside = hit.time;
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

static void sweepPavement(WallContact& hit, const City& city, V3 start, V2 move,
                          V2 half, V2 forward) {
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
        const float radius = edgeRadius(road);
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

    const V2 nose = forward * half.x, side = right(forward) * half.y;
    // A narrowing strip of uncovered ground can enter between two corners at
    // a fork. Trace the perimeter more densely wherever several roads meet.
    const bool junction = spans.front().road != spans.back().road;
    const int across = junction ? 24 : 2;
    const int along = junction ? 48 : 4;
    for (float sign : {-1.f, 1.f}) {
        for (int i = 1; i < across; ++i)
            sweepEdge(hit, city, spans, start.xy() + nose * sign + side * (2.f * i / across - 1), move);
        for (int i = 0; i <= along; ++i)
            sweepEdge(hit, city, spans, start.xy() + side * sign + nose * (2.f * i / along - 1), move);
    }
}

static void resolveWall(Vehicle& v, V2 normal, V2 forward, V2 half) {
    const float closing = std::max(0.f, -dot(v.velocity.xy(), normal));
    const V2 tangent = right(normal);
    const float sliding = dot(v.velocity.xy(), tangent);
    const float rebound = std::min(2.5f, .12f * std::max(0.f, closing - 1.f));
    const float drag = std::min(.08f * closing, std::abs(sliding));
    const V2 velocity = tangent * (sliding - std::copysign(drag, sliding))
                      + normal * (std::max(0.f, dot(v.velocity.xy(), normal)) + rebound);
    v.velocity = {velocity, v.velocity.z};

    // Distribute a flat hit across the face. A glancing blow at a bumper
    // turns the body away, with a bounded kick so steering stays recoverable.
    const float x = dot(normal, forward), y = cross(forward, normal);
    const float lever = half.y * x * clamp(y * 8, -1, 1) - half.x * y * clamp(x * 8, -1, 1);
    const float kick = clamp(.16f * closing * lever / len2(half), -1.2f, 1.2f);
    if (lever * v.yawRate < 0) v.yawRate *= .35f;
    v.yawRate = clamp(v.yawRate + kick, -2.5f, 2.5f);
    v.impact = std::max(v.impact, smooth(.5f, 6.f, closing));
}

static void followRoad(Vehicle& v, const City& city) {
    const Hit h = city.sample(v.p, v.road);
    if (!h.valid() || std::abs(h.groundZ - v.p.z) > 1.f || h.distance > edgeRadius(city.roads[h.road])) return;
    v.road = h.road;
    v.p.z = h.groundZ;
}

void constrainVehicle(Vehicle& v, const City& city, V3 previous, float dt) {
    if (dt <= 0) return;
    const Spec& s = spec(v.model);
    const V3 integrated = v.p;
    v.impact = approach(v.impact, 0, 5.f * dt);

    // The midpoint box expanded by the corner travel encloses both yaw poses
    // and the intervening arc. Lean adds clearance on the rider's low side.
    const float halfTurn = .5f * v.yawRate * dt;
    const V2 forward = dir(v.yaw - halfTurn);
    const float lean = s.bike ? .5f * s.height * std::sin(v.roll) : 0.f;
    const V2 shift = right(forward) * lean;
    const float sweep = std::min(1.f, std::abs(halfTurn));
    const V2 half{.5f * (s.length + s.width * sweep), .5f * (s.width + s.length * sweep) + std::abs(lean)};
    V2 move = v.p.xy() - previous.xy();
    v.p = previous;
    // Keep each sweep local to the query index, even during a long catch-up step.
    const int parts = std::max(1, static_cast<int>(std::ceil(len(move) / 1.5f)));
    move = move / float(parts);
    float correction = .10f;
    int contacts = 0;
    for (int i = 0; i < parts; ++i) {
        V2 remaining = move;
        float time = dt / parts;
        while (contacts < 8) {
            WallContact hit;
            const V3 center = v.p + V3{shift, 0};
            sweepBuildings(hit, city, center, remaining, half, forward, s.height);
            sweepPavement(hit, city, center, remaining, half, forward);
            v.p += V3{remaining * hit.time, 0};
            if (hit.time == 1) break;

            ++contacts;
            resolveWall(v, hit.normal, forward, half);
            const float push = std::min(correction, hit.depth + .002f);
            v.p += V3{hit.normal * push, 0};
            correction -= push;
            if (correction <= 0) break;
            time *= 1.f - hit.time;
            move = v.velocity.xy() * (dt / parts);
            remaining = v.velocity.xy() * time;
        }
        followRoad(v, city);
        if (correction <= 0 || contacts == 8) break;
    }

    // Dynamics stores vertical motion as deck motion plus suspension travel.
    // Changing the ground reference after a slide must not launch the body.
    const float groundSpeed = (v.p.z - previous.z) / dt;
    if (contacts && std::abs(integrated.z - v.p.z) < 1.f) {
        v.heave += integrated.z - v.p.z;
        v.heaveRate += v.velocity.z - groundSpeed;
    }
    v.velocity.z = groundSpeed;
}

} // namespace night

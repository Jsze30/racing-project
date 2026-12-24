#include "NSGame.h"

namespace night {
namespace {

constexpr float probeRadius = .15f;
constexpr float contactGap = .03f;

// Exact critically damped step for a constant target, including the incoming velocity.
void spring(float& value, float& rate, float target, float omega, float dt) {
    const float error = value - target;
    const float impulse = (rate + omega * error) * dt;
    const float decay = std::exp(-omega * dt);
    value = target + (error + impulse) * decay;
    rate = (rate - omega * impulse) * decay;
}

bool slender(const Footprint& object) {
    return std::max(object.size.x, object.size.y) < .6f;
}

void sweep(const Footprint& object, V3 start, V3 ray, float& reach, bool lensOnly) {
    const V3 delta = start - object.base;
    const float range = reach + probeRadius + .5f * (object.size.x + object.size.y);
    if (len2(delta.xy()) > range * range) return;

    float enter = 0, exit = reach;
    auto slab = [&](float origin, float speed, float half) {
        half += probeRadius;
        if (std::abs(speed) < 1.e-6f) return std::abs(origin) <= half;
        float a = (-half - origin) / speed, b = (half - origin) / speed;
        if (a > b) std::swap(a, b);
        enter = std::max(enter, a);
        exit = std::min(exit, b);
        return enter <= exit;
    };
    const V2 axis = dir(object.yaw);
    if (!slab(delta.z - .5f * object.height, ray.z, .5f * object.height)
        || !slab(dot(delta.xy(), axis), dot(ray.xy(), axis), .5f * object.size.x)
        || !slab(cross(axis, delta.xy()), cross(axis, ray.xy()), .5f * object.size.y)) return;
    if (!lensOnly || exit >= reach) reach = std::max(0.f, enter - contactGap);
}

void nearbyCells(const City& city, V3 start, auto visit) {
    const int cx = cellCoord(start.x), cy = cellCoord(start.y);
    // Lots belong to their center tile, including the long station frontage.
    for (int y = cy - 1; y <= cy + 1; ++y) {
        for (int x = cx - 1; x <= cx + 1; ++x) {
            auto cell = city.cells.find(cellKey(x, y));
            if (cell != city.cells.end()) visit(cell->second);
        }
    }
}

bool blocked(const City& city, V3 p, float baseZ, bool chase, float* railGap) {
    // Test the layer occupied by the car even when orbiting up into the roof
    // or passing under a street that is closer to the lens than the tunnel.
    bool onRoad = false, insideLane = false;
    float railTop = -std::numeric_limits<float>::infinity();
    auto bucket = city.nearby.find(cellKey(cellCoord(p.x), cellCoord(p.y)));
    if (bucket != city.nearby.end()) {
        for (Span span : bucket->second) {
            const Road& road = city.roads[span.road];
            const int i = span.segment;
            const V3 a = road.path[i], d = road.path[i + 1] - a;
            const float run2 = len2(d.xy());
            if (run2 < 1.e-6f) continue;
            const V2 offset = p.xy() - a.xy();
            const float along = dot(offset, d.xy());
            const bool bore = road.deck == Deck::Tunnel;
            const float overrun = std::max(-along, along - run2);
            const float margin = bore ? 1.2f : .2f;
            if (overrun > 0 && overrun * overrun > margin * margin * run2) continue;
            const float lateral = cross(d.xy(), offset) / std::sqrt(run2);
            const float edge = std::abs(lateral) - road.halfWidth;
            if (edge > 1.5f) continue;
            const float t = sat(along / run2);
            const float z = a.z + d.z * t;
            const float above = p.z - z;
            const bool bridge = road.deck == Deck::HighBridge || road.deck == Deck::LowBridge;
            const bool elevated = bridge || road.deck == Deck::Viaduct;
            if (std::abs(z - baseZ) > 2.f) {
                // Upper deck soffits can enter a high photo orbit.
                if (elevated && edge <= .5f && above >= -2.4f - probeRadius && above <= probeRadius)
                    return true;
                continue;
            }

            // Beyond the rail cap are lamp posts, stays and truss feet.
            // Keep the same clearance along the portal and maintenance walk.
            constexpr float guideEdge = .35f;
            if (chase && bridge && edge >= guideEdge - probeRadius) return true;
            if (bore || road.deck == Deck::Cutting) {
                if (bore && above >= 5.12f - probeRadius) return true;
                const float wall = chase ? guideEdge : .72f;
                if (edge >= wall - probeRadius && (bore || p.z <= 6.83f + probeRadius)) return true;
                if (edge >= -probeRadius && above <= .17f + probeRadius) return true;
                onRoad = true;
            } else {
                const bool ridge = road.kind == Street::Ridge;
                // Where a ramp shares pavement with the expressway, the
                // painted edge is inside a second lane and the rail is cut back.
                insideLane |= edge < -probeRadius;
                if ((ridge || elevated) && edge >= -probeRadius && edge <= .45f + probeRadius) {
                    const float s = lerp(road.arc[i], road.arc[i + 1], t);
                    const float surface = road.surface(s, lateral).z;
                    if (p.z >= surface - .5f)
                        railTop = std::max(railTop, surface + (ridge ? .85f : 1.2f) + probeRadius);
                }
                onRoad |= edge <= 0;
            }
            if (edge <= probeRadius && above < .8f) {
                const float s = lerp(road.arc[i], road.arc[i + 1], t);
                if (p.z <= road.surface(s, lateral).z + probeRadius) return true;
            }
        }
    }
    if (!onRoad && p.z <= std::max(0.f, terrainAt(p.xy())) + probeRadius) return true;
    if (insideLane) return false;
    // Catch a grazing approach before the coarse samples step over the corner.
    // Only the first chase sweep uses this extra margin to find the rail face.
    const float gap = p.z - railTop;
    if (railGap && gap < probeRadius) {
        *railGap = gap;
        return true;
    }
    return gap <= 0;
}

float clearLength(const City& city, V3 start, V3 ray, float distance, float baseZ,
                  bool chase, float* railGap = nullptr, bool bumper = false) {
    float end = distance;
    nearbyCells(city, start, [&](const Cell& cell) {
        for (int id : cell.lots) sweep(city.lots[id], start, ray, end, false);
        if (bumper)
            for (const auto& f : cell.fixtures) sweep(f, start, ray, end, slender(f));
    });
    auto contact = [&](float at) {
        float gap = probeRadius;
        if (!blocked(city, start + ray * at, baseZ, chase, railGap ? &gap : nullptr)) return false;
        if (railGap) *railGap = gap;
        return true;
    };
    // Overlapping probes catch thin rail walls. Refine only the first contact.
    float safe = 0;
    while (safe < end) {
        float next = std::min(end, safe + 1.8f * probeRadius);
        if (contact(next)) {
            for (int i = 0; i < 7; ++i) {
                const float mid = .5f * (safe + next);
                if (contact(mid)) next = mid;
                else safe = mid;
            }
            return std::max(0.f, safe - contactGap);
        }
        safe = next;
    }
    return end;
}

// Approach a mast across the direction of camera travel. Retain the passing
// side as the driver turns and ease out when the lens has cleared the pole.
constexpr float PostLead = 1.65f;
V2 passPost(const Footprint* post, V2 p, V2 pivot, V2 motion, V2 old, bool parked, float dt) {
    V2 target{}, side{}, delta{};
    float guard = 0;
    if (post) {
        const float radius = .5f * std::max(post->size.x,post->size.y) + probeRadius;
        guard = radius - .5f * probeRadius;
        delta = p - post->base.xy();
        side = len2(motion) < 1.e-6f ? unit(old, unit(delta, unit(pivot-p))) : right(unit(motion));
        if (parked) side = unit(pivot-post->base.xy(),side);
        const float across = dot(side,delta+old);
        if (std::abs(across) < .06f ? dot(side,p-pivot) > 0 : across < 0) side = -side;
        if (dot(side,unit(old)) > .87f) side = unit(old);
        target = side * clamp(radius-dot(side,delta),0.f,radius) * smooth(PostLead,radius,len(delta));
    }
    const float step = .9f * dt + .16f * len(motion);
    V2 shift = old + unit(target-old) * std::min(step,len(target-old));
    // A sudden reversal can outrun the eased offset.
    const V2 offset = delta + shift;
    if (len2(offset) < guard * guard)
        shift = unit(offset+side*.04f,side) * guard - delta;
    return shift;
}

// Keep street furniture in the foreground until it approaches the lens itself.
// Work from the released boom and leave its spring free to extend past a fixture.
void clearFixtures(Rig& rig, const City& city, const Vehicle& v, V3 pivot, bool chase, float dt) {
    V3& p = rig.lens.p;
    const V3 arm = p - pivot;
    // Allow more room to rise on a wide shot than a close-up.
    const float lead = clamp(len(arm) - .5f * spec(v.model).length - .5f, 2 * probeRadius, 1.5f);
    constexpr float margin = probeRadius + contactGap;
    // Keep the same sidestep through a dolly or orbit, including a pause mid-shot.
    const V2 motion = rig.cut ? V2{} : p.xy() - rig.boomEnd;
    const V2 side = unit(rig.postShift, right(unit(motion, unit(arm.xy()))));
    rig.boomEnd = p.xy();
    const Footprint* nearest = nullptr;
    float best = PostLead * PostLead;
    V2 shift{};
    float lift = 0;
    bool nearby = false;
    nearbyCells(city, pivot, [&](const Cell& cell) {
        for (const Footprint& f : cell.fixtures) {
            const V3 delta = p - f.base;
            if (chase) {
                if (!slender(f) || f.height <= 3.f || delta.z < -probeRadius ||
                    delta.z > f.height + probeRadius || len2(delta.xy()) >= best) continue;
                best = len2(delta.xy());
                nearest = &f;
                continue;
            }
            const float range = .5f * (f.size.x + f.size.y) + 2 * (lead + margin);
            if (delta.z < -margin || delta.z >= f.height + margin
                || len2(delta.xy()) > range * range) continue;
            nearby = true;
            if (slender(f) || f.height > 3.f) {
                // Pass a post perpendicular to the incoming motion.
                const float radius = .5f * len(f.size) + margin;
                const float along = std::abs(cross(side, delta.xy()));
                const float across = dot(side, delta.xy());
                const float clearance = radius - std::max(0.f, along - radius);
                if (clearance - std::abs(across) > len(shift)) {
                    const float target = len2(rig.postShift) > 0 ? clearance : std::copysign(clearance, across);
                    shift = side * (target - across);
                }
            } else {
                // Rise over the tallest nearby bench or shelter.
                const V2 axis = dir(f.yaw);
                const float gap = std::max(std::abs(dot(axis, delta.xy())) - .5f * f.size.x,
                                           std::abs(cross(axis, delta.xy())) - .5f * f.size.y);
                lift = std::max(lift, (f.height + margin - delta.z) * sat(1 - (gap - margin) / lead));
            }
        }
    });
    if (chase) {
        shift = passPost(nearest,p.xy(),pivot.xy(),motion,rig.postShift,len2(v.velocity.xy()) < .25f,dt);
        if (len2(shift) < 1.e-8f) shift = {};
        nearby = len2(shift) > 0;
    }
    rig.postShift = shift;
    if (!nearby) return;
    if (lift > 0 || len2(shift) > 0) {
        const V3 candidate = p + V3{shift, lift};
        const V3 moved = candidate - pivot;
        const float reach = len(moved);
        if (clearLength(city, pivot, unit(moved), reach, v.p.z, chase) >= reach) {
            rig.lens.yaw += wrapAngle(heading(moved.xy()) - heading(arm.xy()));
            // Preserve the player's requested tilt when looking around.
            rig.lens.pitch += std::atan2(arm.z,len(arm.xy())) - std::atan2(moved.z,len(moved.xy()));
            p = candidate;
            if (chase) return;
        } else if (chase) rig.postShift = {};
    }

    if (chase && (!nearest || best >= .25f)) return;

    // A wall can prevent the slide. Each inward step clears at least one slab,
    // but may land in another, even one visited earlier in the same cell.
    const V3 ray = unit(p - pivot);
    float length = len(p - pivot);
    while (length > 0) {
        const float before = length;
        nearbyCells(city, pivot, [&](const Cell& cell) {
            for (const auto& f : cell.fixtures) sweep(f, pivot, ray, length, true);
        });
        if (length == before) break;
        p = pivot + ray * length;
    }
}

void placeBoom(Rig& rig, const Vehicle& v, const City& city, V3 pivot, V3 desired, float dt, bool chase = false) {
    V3 arm = desired - pivot;
    const float reach = len(arm);
    float railGap = probeRadius;
    float limit = clearLength(city, pivot, unit(arm), reach, v.p.z, chase, chase ? &railGap : nullptr);
    if (chase && (railGap < probeRadius || rig.lag.x > 0)) {
        // Rotate about the seat, keeping both subject distance and framing.
        // Lift at the near face scales with its fraction of the boom length.
        const float run = len(arm.xy());
        const float angle = std::atan2(arm.z, run);
        const float rise = std::max(0.f, contactGap - railGap) * reach / (limit + contactGap);
        const float required = std::atan2(arm.z + rise, run) - angle;
        float& elevation = rig.lag.x;
        elevation = std::max(required, damp(elevation, 0, 12, dt));
        if (elevation < .0001f) elevation = 0;
        if (elevation > 0) {
            rig.lens.pitch -= elevation;
            arm = V3{unit(arm.xy()) * std::cos(angle + elevation), std::sin(angle + elevation)} * reach;
        }
        // Check the actual path against everything, including overhead decks.
        limit = clearLength(city, pivot, unit(arm), reach, v.p.z, true);
    }
    // Store the clear fraction so unobstructed dolly and suspension changes
    // remain immediate. A fully collapsed arm reaches its stop in 350 ms.
    const float release = rig.cut ? 1.f : damp(rig.camLength, 1.01f, std::log(101.f) / .35f, dt);
    rig.camLength = std::min(release, reach > 0 ? limit / reach : 1.f);
    rig.lens.p = pivot + arm * rig.camLength;
    clearFixtures(rig, city, v, pivot, chase, dt);

    const Spec& s = spec(v.model);
    const Frame body = v.body();
    const V3 relative = rig.lens.p - body.origin;
    const float roof = s.bike ? s.eye.z + .16f : s.height;
    rig.lens.hideCar = std::abs(dot(relative, body.x)) < .5f * s.length + probeRadius
                    && std::abs(dot(relative, body.y)) < .5f * s.width + probeRadius
                    && dot(relative, body.z) < roof + probeRadius;
}

void lookAround(Rig& rig, const Controls& input, float dt) {
    if (input.lookX != 0 || input.lookY != 0) {
        rig.lookTimer = 0;
        rig.orbit = clamp(rig.orbit + radians(150) * input.lookX * dt, -radians(100), radians(100));
        rig.tilt = clamp(rig.tilt + radians(90) * input.lookY * dt, -radians(35), radians(35));
        return;
    }
    // Evaluate the remaining portion of the same smoothstep at any tick rate.
    const float before = smooth(.9f, .6f, rig.lookTimer);
    rig.lookTimer = std::min(.9f, rig.lookTimer + dt);
    const float fraction = before > 0 ? smooth(.9f, .6f, rig.lookTimer) / before : 0;
    rig.orbit *= fraction;
    rig.tilt *= fraction;
}

float trackingYaw(Rig& rig, const Vehicle& v) {
    const float speed = len(v.velocity.xy());
    const float slip = wrapAngle(heading(v.velocity.xy()) - v.yaw);
    // Keep the last stable travel angle separately from smoothed camera yaw.
    // Latch it above 60 degrees until the body realigns or the car slows.
    float& stable = rig.lagRate.x;
    float& holding = rig.lagRate.y;
    if (v.gear < 0 || speed <= 3.f || std::abs(slip) < radians(30)) holding = 0;
    else if (std::abs(slip) > radians(60)) holding = 1;
    if (!holding || rig.cut) stable = speed > 3.f ? v.yaw + slip : v.yaw;
    if (holding) return stable;
    const float blend = v.gear < 0 ? 0.f : smooth(3.f, 18.f, v.speed());
    return v.yaw + clamp(slip, -radians(18), radians(18)) * blend;
}

void chase(Rig& rig, const Vehicle& v, const City& city, float dt) {
    const Spec& s = spec(v.model);
    const float target = trackingYaw(rig, v);
    if (rig.cut) rig.followYaw = target;
    spring(rig.followYaw, rig.yawRate, rig.followYaw + wrapAngle(target - rig.followYaw), 23, dt);
    const float yaw = rig.followYaw + rig.orbit;
    const V2 forward = dir(yaw);
    const Hit road = city.sample(v.p, v.road);
    const V2 along = unit(road.tangent.xy());
    const V2 slope = along * (road.tangent.z / std::max(.01f, len(road.tangent.xy())))
                   - right(along) * std::tan(road.bank);
    const float grade = dot(slope, forward);
    const bool grounded = std::any_of(v.wheels.begin(), v.wheels.end(),
                                     [](const Wheel& wheel) { return wheel.contact; });
    const float base = v.p.z + (grounded ? 0.f : v.heave);
    if (rig.cut) {
        rig.height = base;
        rig.lag.z = grade;
    } else {
        // Follow constant grades at road speed without accumulating vertical lag.
        rig.height += dot(slope, v.velocity.xy()) * dt;
        spring(rig.height, rig.heightRate, base, 22, dt);
        spring(rig.lag.z, rig.lagRate.z, grade, 22, dt);
    }

    // Let the body move in the frame as it takes a set. Moderate the pull
    // at race speeds so perspective changes never hide a corner apex.
    const float pace = smooth(3.f, 67.f, std::abs(v.speed()));
    const float surge = clamp(v.ax/Gravity,-1.f,1.f);
    const float distance = (s.bike ? 4.f : 5.45f) + .16f*surge;
    // Look over the helmet at crossing paint while keeping the rear tire in frame.
    const float rise = s.bike ? 2.20f : 2.05f;
    const float roll = s.bike ? clamp(.15f * v.roll,-radians(6),radians(6))
                              : clamp(.24f * v.roll,-radians(.85f),radians(.85f));
    rig.lens = {{}, yaw, std::atan(rig.lag.z) - radians(s.bike ? 13.f : 8.f) + rig.tilt, roll, 55.f + pace*9.f};
    const V3 desired{v.p.xy() - forward * distance, rig.height + rise - distance * rig.lag.z};
    placeBoom(rig, v, city, V3{v.p.xy(), base + s.height * .55f}, desired, dt, true);
}

void cockpit(Rig& rig, const Vehicle& v, float dt) {
    const Spec& s = spec(v.model);
    const float forward = .03f * sat(-v.ax / Gravity);
    const float outward = -.02f * clamp(v.ay / Gravity, -1, 1);
    rig.lag.x = damp(rig.lag.x, forward, 30, dt);
    rig.lag.y = damp(rig.lag.y, outward, 30, dt);
    // Leave room for the inside grip as the bike leans under the rider.
    const float setback = s.bike ? (s.electric ? .10f : .13f) : 0.f;
    const V3 eye = v.body().point(s.eye + V3{rig.lag.x - setback, rig.lag.y, 0});
    const float pitch = v.pitch - radians(s.bike ? 10.f : 5.f);
    const float roll = s.bike ? clamp(.35f * v.roll, -radians(15), radians(15)) : v.roll;
    rig.lens = {eye, v.yaw + rig.orbit, pitch + rig.tilt, roll, 62};
}

void bumper(Rig& rig, const Vehicle& v, const City& city, bool rear) {
    // Account for the offset of the axle midpoint and the Vesper's splitter.
    constexpr float nose[]{2.16f, 2.34f, 2.38f, 2.40f, 1.01f, 1.125f, 2.36f, 2.41f, 2.62f};
    constexpr float lamp[]{.695f, .80f, .61f, .61f, .93f, .79f, .68f, .67f, .72f};
    static_assert(std::size(nose) == ModelCount && std::size(lamp) == ModelCount);
    const Spec& s = spec(v.model);
    const int i = static_cast<int>(s.model);
    const float reach = rear ? .5f * s.length + .15f : nose[i] + .1f;
    const Frame body = v.body();
    const V3 start = body.point({0, 0, rear ? lamp[i] : .65f});
    const V3 ray = rear ? -body.x : body.x;
    const float distance = clearLength(city, start, ray, reach, v.p.z, false, nullptr, true);
    const V3 p = start + ray * distance;
    if (rear) rig.lens = {p, v.yaw + Pi, -v.pitch, 0, 65, true};
    else rig.lens = {p, v.yaw + rig.orbit, v.pitch + rig.tilt, 0, 56, true};
}

constexpr float garageRate = radians(8);

float garageDistance(const Spec& s) {
    return s.bike ? 4.1f : s.length * 1.72f;
}

void frameGarage(Rig& rig, const Vehicle& v, const City& city) {
    // Plan once for the longest boom so swapping models keeps the same angle.
    rig.yawRate = garageRate;
    constexpr int count = 36;
    constexpr float step = Tau / count;
    std::array<bool, count> obscured{};
    float reach = 0;
    for (int i = 0; i < ModelCount; ++i) reach = std::max(reach, garageDistance(spec(Model(i))));
    const float slope = std::tan(rig.tilt);
    nearbyCells(city, v.p, [&](const Cell& cell) {
        for (const auto& f : cell.fixtures) {
            const V3 d = f.base - v.p;
            const float radius = .5f * len(f.size) + probeRadius;
            const float range = len(d.xy());
            if (range > reach + radius || d.z > 2 || d.z + f.height < .3f + slope * (range - radius)) continue;
            // The silhouette spans about 30% of boom length on each side at the pivot.
            const float width = radius + .3f * std::max(0.f, reach - range);
            const float half = std::asin(sat(width / std::max(.01f, range)));
            const float angle = heading(-d.xy()) - v.yaw;
            for (int i = 0; i < count; ++i)
                if (std::abs(wrapAngle(i * step - angle)) <= half + .5f * step) obscured[i] = true;
        }
    });
    if (std::find(obscured.begin(), obscured.end(), true) == obscured.end()) return;

    // Reject angles where a wall or road would retract the boom.
    const V3 pivot = v.p + Up * .55f;
    for (int i = 0; i < count; ++i) {
        if (obscured[i]) continue;
        const V3 ray = -pose({}, v.yaw + i * step, -rig.tilt).x;
        obscured[i] = clearLength(city, pivot, ray, reach, v.p.z, false) < reach;
    }
    // Scan twice to include arcs crossing zero.
    int longest = 0, end = 0, run = 0;
    for (int i = 0; i < 2 * count; ++i) {
        run = obscured[i % count] ? 0 : run + 1;
        if (run > longest) {
            longest = run;
            end = i;
        }
    }
    // Require at least 90 degrees between reversals.
    if (longest <= count / 4) return;
    rig.followYaw = wrapAngle((end - .5f * (longest - 1)) * step);
    const float extent = .5f * (longest - 1) * step;
    const float start = extent - radians(15);
    rig.orbit = rig.followYaw + clamp(wrapAngle(rig.orbit - rig.followYaw), -start, start);
    rig.lookTimer = extent / garageRate; // Seconds from the midpoint to either end at full speed.
}

float garageTurn(Rig& rig, const Controls& input, float dt) {
    // Once the driver takes over, leave the shot where they put it.
    if (input.lookX != 0 || input.lookY != 0) rig.lookTimer = -1;
    if (rig.lookTimer < 0) return radians(70) * input.lookX;
    if (rig.lookTimer > 0) {
        const float offset = wrapAngle(rig.orbit - rig.followYaw);
        // Brake for one second and accelerate back out along the same arc.
        const bool turning = std::abs(offset) >= (rig.lookTimer - .5f) * garageRate;
        const float target = std::copysign(garageRate, turning ? -offset : rig.yawRate);
        rig.yawRate = approach(rig.yawRate, target, garageRate * dt);
    }
    return rig.yawRate;
}

void showcase(Rig& rig, const Vehicle& v, const City& city, const Controls& input, bool photo, float dt) {
    const Spec& s = spec(v.model);
    if (rig.cut) {
        rig.orbit = radians(photo ? 32.f : 142.f);
        rig.tilt = radians(photo ? 12.f : 8.f);
        rig.zoom = s.bike ? 3.8f : 6.f;
        rig.lens.fov = photo ? 45.f : 39.f;
        if (!photo) frameGarage(rig, v, city);
    }
    const float turn = photo ? radians(150.f * input.lookX) : garageTurn(rig, input, dt);
    rig.orbit = wrapAngle(rig.orbit + turn * dt);
    rig.tilt = clamp(rig.tilt + radians(90) * input.lookY * dt,
                     radians(photo ? -15.f : 4.f), radians(photo ? 80.f : 25.f));
    const float yaw = v.yaw + rig.orbit;
    const V3 axis = -pose({}, yaw, -rig.tilt).x;
    const float height = s.bike ? s.eye.z + .16f : s.height;
    const Frame body = v.body();
    const V3 pivot = body.point({0, 0, height * .5f});
    float distance = garageDistance(s);
    if (photo) {
        // Intersect the orbit ray with the oriented body envelope before dollying.
        const float surface = .5f / std::max({std::abs(dot(axis, body.x)) / s.length,
                                               std::abs(dot(axis, body.y)) / s.width,
                                               std::abs(dot(axis, body.z)) / height});
        rig.zoom = clamp(rig.zoom + 4.f * (input.brake - input.throttle) * dt,
                         surface + .5f, surface + 15.f);
        distance = rig.zoom;
        rig.lens.fov = clamp(rig.lens.fov + 30.f * input.steer * dt, 25.f, 80.f);
    }
    V3 desired = pivot + axis * distance;
    if (photo && desired.z < v.p.z + 2.f) {
        // Slide a low shot along the pavement before sweeping the boom.
        // Retraction alone would pull the camera through the bumper.
        const Hit h = city.sample({desired.xy(), v.p.z}, v.road);
        // Do not lift the lens onto the hill above a tunnel or drop it
        // through the edge of a span. The sweep still clips the wall itself.
        const bool sameDeck = h.valid() && std::abs(h.groundZ - v.p.z) < 1.8f;
        const float floor = sameDeck ? h.groundZ : v.p.z;
        desired.z = std::max(desired.z, floor + probeRadius + contactGap);
    }
    // Reserve space on the left for the garage list.
    rig.lens.yaw = yaw - (photo ? 0.f : radians(10));
    rig.lens.pitch = std::atan2(pivot.z - desired.z, len((desired - pivot).xy()));
    rig.lens.roll = 0;
    placeBoom(rig, v, city, pivot, desired, dt);
}

} // namespace

void Rig::update(const Vehicle& v, const City& city, const Controls& controls, Screen screen, View view, float dt) {
    dt = clamp(dt, 0.f, .05f);
    if (cut) {
        yawRate = heightRate = orbit = tilt = lookTimer = 0;
        lag = lagRate = {};
        postShift = {};
    }
    if (screen == Screen::Garage || screen == Screen::Photo) {
        showcase(*this, v, city, controls, screen == Screen::Photo, dt);
    } else if (screen == Screen::Drive || cut) {
        lookAround(*this, controls, dt);
        switch (view) {
            case View::Chase: chase(*this, v, city, dt); break;
            case View::Cockpit: cockpit(*this, v, dt); break;
            case View::Nose: bumper(*this, v, city, false); break;
        }
        if (controls.lookBack) bumper(*this, v, city, true);
    }
    cut = false;
}

} // namespace night

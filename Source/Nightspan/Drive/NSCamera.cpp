#include "NSGame.h"

namespace night {
namespace {

constexpr float probeRadius = .15f;
constexpr float contactGap = .03f;
constexpr float atStart = 1.2f; // The boom starts at the car. What it leaves that soon is a margin and not a wall.
constexpr float shopDepth = 1.65f; // Windows and canvas awnings project past the lot line.
constexpr float overhead = 100.f; // Stands for the gap below a deck or a roof, where a higher lens does not help.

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

// Tall, broad fixtures include shed walls. Sweep their actual slabs instead
// of sidestepping a circle the size of the whole facade.
bool wall(const Footprint& object, bool chase = false) {
    return object.height > (chase ? 1.5f : 3.f) && !slender(object);
}

// Long and high enough to hide a car, low enough to look over.
bool lowWall(const Footprint& object) {
    return object.height > 1.1f && object.height <= 1.5f && std::max(object.size.x, object.size.y) > 3.f;
}

void sweep(const Footprint& object, V3 start, V3 ray, float& reach, bool lensOnly, float front = 0,
           float margin = probeRadius) {
    const V3 delta = start - object.base;
    const float range = reach + margin + front + .5f * (object.size.x + object.size.y);
    if (len2(delta.xy()) > range * range) return;

    float enter = 0, exit = reach, gap = -margin;
    auto slab = [&](float origin, float speed, float half) {
        gap = std::max(gap, std::abs(origin) - half);
        half += margin;
        if (std::abs(speed) < 1.e-6f) return std::abs(origin) <= half;
        float a = (-half - origin) / speed, b = (half - origin) / speed;
        if (a > b) std::swap(a, b);
        enter = std::max(enter, a);
        exit = std::min(exit, b);
        return enter <= exit;
    };
    const V2 axis = dir(object.yaw);
    if (!slab(delta.z - .5f * object.height, ray.z, .5f * object.height)
        || !slab(dot(delta.xy(), axis) - .5f * front, dot(ray.xy(), axis), .5f * (object.size.x + front))
        || !slab(cross(axis, delta.xy()), cross(axis, ray.xy()), .5f * object.size.y)) return;
    if (enter == 0 && exit < std::min(reach, atStart)) return;
    // Along a wall closer than the margin, keep the distance there is.
    if (enter == 0 && gap > .001f && reach > margin) return sweep(object, start, ray, reach, lensOnly, front, .9f * gap);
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

// Rails are cut back at junctions and left out along a terminal's kerb.
bool railed(const City& city, V3 p) {
    bool found = false;
    nearbyCells(city, p, [&](const Cell& cell) {
        for (const Footprint& f : cell.fixtures) {
            const V3 d = p - f.base;
            const float range = .5f * (f.size.x + f.size.y) + .6f;
            if (found || f.height < .5f || slender(f) || d.z < -1.2f || d.z > f.height + .8f || len2(d.xy()) > range * range) continue;
            const V2 axis = dir(f.yaw);
            found = std::abs(dot(d.xy(), axis)) < .5f * f.size.x + .6f && std::abs(cross(axis, d.xy())) < .5f * f.size.y + .6f;
        }
    });
    return found;
}

bool blocked(const City& city, V3 p, float baseZ, bool chase, float* railGap, float spare = 0) {
    // Test the layer occupied by the car even when orbiting up into the roof
    // or passing under a street that is closer to the lens than the tunnel.
    if (city.garageSlab(p, probeRadius)) {
        if (railGap && p.z > baseZ + 1.5f) *railGap = overhead;
        return true;
    }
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
                // Upper deck soffits can enter a high photo orbit. The girder starts
                // well inside its thin edge, so a car can stand beside a low ramp.
                if (!elevated || edge > Road::flangeWidth + probeRadius || above < -4.f || above > 1.f) continue;
                const float girder = lerp(.53f, road.girder(z), sat((-edge / road.halfWidth - .15f) / .17f));
                const float rim = road.surface(lerp(road.arc[i], road.arc[i + 1], t), std::copysign(road.halfWidth, lateral)).z;
                if (p.z >= rim - girder - probeRadius && p.z <= std::max(z, rim) + probeRadius) {
                    if (railGap && z > baseZ) *railGap = overhead;
                    return true;
                }
                continue;
            }

            // Beyond the rail cap are lamp posts, stays and truss feet.
            // Keep the same clearance along the portal and maintenance walk.
            const float guideEdge = .35f + spare;
            if (chase && bridge && edge >= guideEdge - probeRadius) return true;
            // The cutting wall ends with the walk, before the junction.
            // Extending it across the corner can block every garage angle.
            if (bore || (road.deck == Deck::Cutting && road.maintenanceWalk(lerp(road.arc[i], road.arc[i + 1], t)))) {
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
    if (!onRoad && p.z <= std::max(waterLevel(p.xy()), city.landHeight(p.xy())) + probeRadius) return true;
    if (insideLane) return false;
    // Catch a grazing approach before the coarse samples step over the corner.
    // Only the first chase sweep uses this extra margin to find the rail face.
    const float gap = p.z - railTop;
    if (gap < probeRadius && !railed(city, p)) return false;
    if (railGap && gap < probeRadius) {
        *railGap = gap;
        return true;
    }
    return gap <= 0;
}

float clearLength(const Rig& rig, const City& city, V3 start, V3 ray, float distance, float baseZ,
                  bool chase, float* railGap = nullptr, bool bumper = false, float margin = probeRadius) {
    float end = distance;
    auto solid = [&](const Footprint& object, bool lensOnly, float front = 0) {
        const float before = end;
        sweep(object, start, ray, end, lensOnly, front, margin);
        if (railGap && end < before)
            *railGap = lowWall(object) ? start.z + ray.z * (end + contactGap) - object.base.z - object.height - probeRadius
                     : object.base.z > start.z ? overhead : probeRadius;
    };
    nearbyCells(city, start, [&](const Cell& cell) {
        for (int id : cell.lots) {
            const Lot& lot = city.lots[id];
            // Landmark grounds are driveable. Their solid walls are indexed as fixtures.
            if (lot.landmark != Landmark::None) continue;
            solid(lot, false, chase ? shopDepth : 0.f);
        }
        for (const auto& f : cell.fixtures) {
            const bool hides = chase && (lowWall(f) || (f.base.z > start.z && std::min(f.size.x, f.size.y) > .6f));
            if ((bumper || hides || wall(f, chase)) && !rig.fell(f)) solid(f, slender(f));
        }
        if (chase || bumper) for (const auto& f : cell.roofs) {
            float here = .001f;
            sweep(f, start, ray, here, false);
            if (here > 0) solid(f, false); // A car thrown up into a canopy is not hidden by it.
        }
    });
    // A rider can lean on a tunnel wall past the line the lens keeps to. Let the boom run as close.
    const Hit seat = chase ? city.sample({start.xy(), baseZ}) : Hit{};
    const Deck deck = seat.valid() ? city.roads[seat.road].deck : Deck::Ground;
    const float spare = deck == Deck::Ground || deck == Deck::Viaduct ? 0.f : clamp(seat.distance - seat.halfWidth, 0.f, .37f);
    auto contact = [&](float at) {
        float gap = probeRadius;
        if (!blocked(city, start + ray * at, baseZ, chase, railGap ? &gap : nullptr, spare)) return false;
        if (railGap) *railGap = gap;
        return true;
    };
    float safe = 0;
    if (chase) {
        const float gap = railGap ? *railGap : 0.f;
        while (safe < std::min(end, atStart) && contact(safe)) safe += probeRadius;
        if (safe >= std::min(end, atStart)) return 0;
        if (railGap) *railGap = gap;
    }
    // Overlapping probes catch thin rail walls. Refine only the first contact.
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

} // namespace

float sightRange(const City& city, V3 from, V3 to) {
    const V3 ray = unit(to - from);
    float whole = len(to - from);
    for (float at = 0; at < whole; at += CellSize) {
        const float piece = std::min(CellSize, whole - at);
        float reach = piece;
        const V3 start = from + ray * at;
        nearbyCells(city, start, [&](const Cell& cell) {
            for (int id : cell.lots) if (city.lots[id].landmark == Landmark::None) sweep(city.lots[id], start, ray, reach, false);
            for (const auto& f : cell.fixtures) if (wall(f)) sweep(f, start, ray, reach, false);
            for (const auto& f : cell.roofs) sweep(f, start, ray, reach, false);
        });
        if (reach < piece) {whole=at+reach; break;}
    }
    const auto covered=[&](float at) {return blocked(city, from + ray * at, from.z + ray.z * at - 1.5f, false, nullptr);};
    for (float at=3;at<whole;at+=3) if (covered(at)) {
        float lo=at-3,hi=at;
        for (int i=0;i<6;++i) {
            const float mid=.5f*(lo+hi);
            if (covered(mid)) hi=mid;
            else lo=mid;
        }
        return lo;
    }
    return whole;
}

bool openLine(const City& city, V3 from, V3 to) {
    return sightRange(city,from,to)>=len(to-from);
}

namespace {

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
            if (rig.fell(f)) continue;
            const V3 delta = p - f.base;
            if (chase) {
                if (!slender(f) || f.height <= 3.f || delta.z < -probeRadius ||
                    delta.z > f.height + probeRadius || len2(delta.xy()) >= best) continue;
                best = len2(delta.xy());
                nearest = &f;
                continue;
            }
            if (wall(f)) continue;
            const float range = .5f * (f.size.x + f.size.y) + 2 * (lead + margin);
            if (delta.z < -margin || delta.z >= f.height + margin
                || len2(delta.xy()) > range * range) continue;
            nearby = true;
            if (slender(f)) {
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
        if (clearLength(rig, city, pivot, unit(moved), reach, v.p.z, chase) >= reach) {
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
            for (const auto& f : cell.fixtures)
                if (!rig.fell(f)) sweep(f, pivot, ray, length, true);
        });
        if (length == before) break;
        p = pivot + ray * length;
    }
}

constexpr float swing = radians(230); // The fastest the lens may turn around a car that was hit.

// Walls may only push the lens so hard from the place the chase wants for it. What a jump
// of the boom leaves over runs out as a glide, as far as nothing stands in its way.
void glide(Rig& rig, const Vehicle& v, const City& city, const Lens& wish, float dt) {
    Lens& lens = rig.lens;
    const V3 p = lens.p - wish.p;
    const std::array<float, 5> now{p.x, p.y, wrapAngle(lens.yaw - wish.yaw), p.z, lens.pitch - wish.pitch};
    std::array<float, 5> step{};
    for (int i = 0; i < 5; ++i) step[i] = i == 2 ? wrapAngle(now[i] - rig.beside[i]) : now[i] - rig.beside[i];
    rig.beside = now;
    if (rig.cut) {
        rig.pace = rig.slip = rig.slipRate = {};
        return;
    }
    // Position and aim share one glide, so the car keeps its place in the picture.
    const float change = std::hypot(step[0] - rig.pace[0], step[1] - rig.pace[1], step[3] - rig.pace[3]);
    const float most = 290.f * dt * dt;
    float left = 0;
    for (int i = 0; i < 5; ++i) {
        rig.pace[i] = change > most ? lerp(rig.pace[i], step[i], most / change) : step[i];
        rig.slip[i] += rig.pace[i] - step[i];
        spring(rig.slip[i], rig.slipRate[i], 0, 14, dt);
        left += std::abs(rig.slip[i]) + std::abs(rig.slipRate[i]);
    }
    if (left < .001f) {
        rig.slip = rig.slipRate = {};
        return;
    }
    // Stop at a wall or below a canopy, then go on along it. Closer than the boom,
    // or a wall that it only brushes would end the glide at once.
    V3 at = lens.p;
    auto go = [&](float side, float climb) {
        const V3 rest{rig.slip[0] * side, rig.slip[1] * side, rig.slip[3] * climb};
        const float far = len(rest);
        const float share = far < .001f ? 1.f
            : clearLength(rig, city, at, rest * (1 / far), far, v.p.z, false, nullptr, true, .5f * probeRadius) / far;
        at += rest * share;
        return share;
    };
    float side = go(1, 1), climb = side;
    for (int i = 0; i < 2 && side + climb < 2; ++i) {
        climb += (1 - climb) * go(0, 1 - climb);
        side += (1 - side) * go(1 - side, 0);
    }
    for (int i = 0; i < 5; ++i) {
        rig.slip[i] *= i < 3 ? side : climb;
        rig.slipRate[i] *= i < 3 ? side : climb;
    }
    lens.p += V3{rig.slip[0], rig.slip[1], rig.slip[3]};
    lens.yaw += rig.slip[2];
    lens.pitch += rig.slip[4];
}

void placeBoom(Rig& rig, const Vehicle& v, const City& city, V3 pivot, V3 desired, float dt, bool chase = false) {
    const V2 origin = pivot.xy();
    V3 arm = desired - pivot;
    Lens wish = rig.lens;
    wish.p = desired;
    const float run = len(arm.xy());
    // The seat can lie under an awning. Start the sweep on the street side
    // and allow room to turn past the facade without snapping straight up.
    if (chase) nearbyCells(city, pivot, [&](const Cell& cell) {
        for (int id : cell.lots) {
            const Lot& lot = city.lots[id];
            const V3 d = pivot - lot.base;
            if (lot.landmark != Landmark::None || d.z < -1 || d.z > lot.height) continue;
            const float range = run + .5f * (lot.size.x + lot.size.y);
            if (len2(d.xy()) > range * range) continue;
            const V2 front = dir(lot.yaw);
            const float gap = dot(d.xy(), front) - .5f * lot.size.x;
            if (gap < 0 || gap > shopDepth + .5f * run) continue;
            const float edge = std::abs(cross(front, d.xy())) - .5f * lot.size.y;
            const float inward = -dot(front, arm.xy());
            const float setback = shopDepth + std::max(probeRadius + contactGap,
                                                       .85f + .75f * inward * (1 - inward / run));
            const float push = std::max(0.f, setback - gap) * smooth(shopDepth, probeRadius, edge);
            pivot += V3{front * push, 0};
        }
    });
    const float reach = len(arm);
    float railGap = probeRadius;
    float limit = clearLength(rig, city, pivot, unit(arm), reach, v.p.z, chase, chase ? &railGap : nullptr);
    if (chase && (limit < reach || rig.lag.x > 0)) {
        // Clear low rails by their height. For a wall, trade lost horizontal
        // reach for elevation, easing toward a top-down view at full contact.
        const float angle = std::atan2(arm.z, run);
        const float rise = std::max(0.f, contactGap - railGap) * reach / (limit + contactGap);
        const float remaining = limit / reach;
        const float required = railGap == overhead ? 0.f : railGap < probeRadius ? std::atan2(arm.z + rise, run) - angle
            : (Pi * .5f - angle) * (1 - remaining) * (1 + .25f * remaining);
        float& elevation = rig.lag.x;
        elevation = std::max(required, damp(elevation, 0, 12, dt));
        if (elevation < .0001f) elevation = 0;
        if (elevation > 0) {
            rig.lens.pitch -= elevation;
            arm = V3{unit(arm.xy()) * std::cos(angle + elevation), std::sin(angle + elevation)} * reach;
        }
        // Check the actual path against everything, including overhead decks.
        limit = clearLength(rig, city, pivot, unit(arm), reach, v.p.z, true);
    }
    // Store the clear fraction so unobstructed dolly and suspension changes
    // remain immediate. A fully collapsed arm reaches its stop in 350 ms.
    const float release = rig.cut ? 1.f : damp(rig.camLength, 1.01f, std::log(101.f) / .35f, dt);
    rig.camLength = std::min(release, reach > 0 ? limit / reach : 1.f);
    rig.lens.p = pivot + arm * rig.camLength;
    clearFixtures(rig, city, v, pivot, chase, dt);
    const V2 shift = pivot.xy() - origin;
    if (chase && len2(shift) > 0) {
        const V3 offset = rig.lens.p - pivot;
        const float distance = len(offset.xy());
        const float along = distance - dot(shift, dir(rig.lens.yaw));
        rig.lens.pitch += std::atan2(offset.z, distance) - std::atan2(offset.z, along);
    }
    if (chase) {
        glide(rig, v, city, wish, dt);
        rig.lens.pitch = std::max(rig.lens.pitch, -radians(88));
    }

    const Spec& s = spec(v.model);
    const Frame body = v.body();
    const V3 relative = rig.lens.p - body.origin;
    const float roof = s.bike ? s.eye.z + .16f : s.height;
    rig.lens.hideCar = std::abs(dot(relative, body.x)) < .5f * s.length + probeRadius
                    && std::abs(dot(relative, body.y)) < .5f * s.width + probeRadius
                    && dot(relative, body.z) < roof + probeRadius;
    // An inverted chassis can put a clear lens metres below its local floor.
    if (chase && rig.zoom > 0 && rig.lens.hideCar) {
        float floor = 0;
        for (const Wheel& wheel : v.wheels) floor = std::min(floor, wheel.travel);
        rig.lens.hideCar = dot(relative, body.z) >= floor - probeRadius;
    }
}

// At parking speeds a post can stay between the lens and the vehicle.
// Some supports (including the ferry piers) only index their low plinth.
float rearOrbit(const Rig& rig, const City& city, const Vehicle& v, V2 from, V2 body, float distance, float previous) {
    const float speed = len(v.velocity.xy());
    if (speed >= 6.f) return 0;
    const Spec& s = spec(v.model);
    float turn = 0;
    nearbyCells(city, v.p, [&](const Cell& cell) {
        for (const Footprint& f : cell.fixtures) {
            const V3 d = f.base - V3{from, v.p.z};
            if (f.height < 1.2f || d.z > s.height || d.z + f.height < .5f || rig.fell(f)) continue;
            const float width = std::max(f.size.x, f.size.y);
            if (width > 1.5f || width > f.height) continue;
            const float along = dot(body, d.xy());
            if (along <= 0 || along > distance + .5f * width) continue;
            // Allow for the silhouette narrowing toward the lens.
            const float radius = .5f * len(f.size) + probeRadius + .5f * s.width * sat(1 - along / distance);
            const float across = cross(body, d.xy());
            if (std::abs(across) >= radius) continue;
            const float bearing = std::atan2(across, along);
            const float half = std::asin(sat(radius / len(d.xy())));
            // Keep passing on the same side as the nose swings through a hit.
            const float angle = bearing + std::copysign(half, previous - bearing);
            if (std::abs(angle) > std::abs(turn)) turn = angle;
        }
    });
    return clamp(turn, -radians(22), radians(22)) * smooth(6.f, 4.f, speed);
}

// Overlap city and highway speeds, then keep opening all the way to 200 mph.
float forwardOpening(Rig& rig, const Vehicle& v, float dt, bool seated) {
    const float speed = v.groundSpeed();
    const float target = .66f * smooth(2.f, 29.f, speed) + .67f * smooth(9.f, 45.f, speed)
                       + .47f * smooth(28.f, 110.f, speed) - (seated ? 0.f : .43f * rig.brace);
    // In the cockpit lag.y follows seat sway, so use the idle boom spring instead.
    float& pace = seated ? rig.pull : rig.lag.y;
    float& rate = seated ? rig.pullRate : rig.lagRate.y;
    if (rig.cut) {
        pace = target;
        rate = 0;
    } else spring(pace, rate, target, 13.f, dt);
    // The spring's velocity adds a brief lead under acceleration and settles to zero at cruise.
    return pace + smooth(0.f, .20f, pace) * clamp(.36f * rate, -.09f, .18f);
}

// A slightly uneven road: long swells and shorter bumps, rough in some stretches and nearly smooth in others.
float bumps(float way, std::uint32_t lane) {
    const auto noise = [&](float x, std::uint32_t kind) {
        const float cell = std::floor(x);
        const auto height = [&](float at) { return float(mixBits(std::uint32_t(at) * 8u + 4u * lane + kind) >> 16) / 32767.5f - 1.f; };
        return lerp(height(cell), height(cell + 1.f), smooth(0.f, 1.f, x - cell));
    };
    const float rough = lerp(.25f, 1.5f, smooth(-.4f, .8f, noise(.17f * way, 0)));
    return .6f * noise(.43f * way, 1) + rough * (.7f * noise(way, 2) + .45f * noise(2.3f * way, 3));
}

// What the ride does to the lens on top of where the boom holds it. It only moves and never turns, so the horizon stays calm.
void shake(Rig& rig, const Vehicle& v, const City& city, View view, bool rear, float dt) {
    const bool aloft = !v.onLoop() && (v.freeMotion() ||
        std::none_of(v.wheels.begin(), v.wheels.end(), [](const Wheel& wheel) { return wheel.contact; }));
    if (rig.cut) {
        rig.jolt = rig.joltRate = {};
        rig.fall = rig.rattle = 0;
    }
    if (aloft) rig.fall = -v.velocity.z - v.heaveRate;
    else {
        if (rig.fall > 1.5f) rig.joltRate.z -= .75f * std::min(rig.fall, 9.f);
        rig.fall = 0;
    }
    rig.rattle = damp(rig.rattle, 0, 6, dt);
    if (v.crashAge <= dt && v.crashSpeed > 5.f) {
        // One crash strikes many times. Only a harder blow than the last counts again.
        const float fresh = smooth(3.f, 19.f, v.crashSpeed) - rig.rattle;
        if (fresh > 0) {
            rig.joltRate -= V3{rotate(v.contactNormal, v.yaw), 0} * (4.f * fresh);
            rig.rattle += fresh;
        }
    }
    rig.rattle = std::max(rig.rattle, 1.4f * v.blast); // An explosion shakes everything around it.
    spring(rig.jolt.x, rig.joltRate.x, 0, 14, dt);
    spring(rig.jolt.y, rig.joltRate.y, 0, 14, dt);
    spring(rig.jolt.z, rig.joltRate.z, 0, 14, dt);

    rig.tremble = std::fmod(rig.tremble + dt, 10.f);
    const auto wave = [&](float hertz, float phase) { return std::sin(Tau * hertz * rig.tremble + phase); };
    V3 shift = rig.jolt;
    if (rig.rattle > 0) {
        const float side = .5f * wave(11.3f, 0) + .3f * wave(17.9f, 1);
        const float rise = .6f * wave(13.7f, 2) + .4f * wave(20.9f, 3);
        shift += V3{right(dir(rig.lens.yaw)) * side, rise} * (.030f * rig.rattle);
    }
    // Use filtered speed so steering never starts a shake. The bumps come faster with
    // the speed, up to a pace that 30 fps still shows.
    if (!rear && view != View::Cockpit && v.gear > 0 && !v.onLoop() && !v.rider.off()) {
        const float road = view == View::Chase ? (1.f - rig.zoom) * (1.f - sat(rig.reveal)) * (1.f - rig.meet)
                                              : v.freeMotion() ? 0.f : .5f;
        const float travel = spec(v.model).bike ? .0045f : .006f;
        const float strength = travel * road * (smooth(.035f, .8f, rig.lag.y) + (view == View::Chase ? 2.f * smooth(.5f, 1.8f, rig.lag.y) : 0.f));
        rig.way = std::fmod(rig.way + std::min(v.groundSpeed() / 11.f, 5.f) * dt, 65536.f);
        const float rise = strength * bumps(rig.way, 0), side = .5f * strength * bumps(rig.way, 1);
        shift += V3{right(dir(rig.lens.yaw)) * side, rise};
        // Aim along, so the road trembles and the vehicle stays still in the picture.
        if (view == View::Chase) {
            rig.lens.pitch -= rise / 6.f;
            rig.lens.yaw -= side / 6.f;
        }
    }
    // The driver's head sits closer to everything it sees.
    shift = shift * (rear || view == View::Chase ? 1.f : view == View::Nose ? .6f : .25f);
    // Small shakes stay within the room the lens always keeps.
    if (const float far = len(shift); far > contactGap)
        shift = shift * (clearLength(rig, city, rig.lens.p, shift * (1 / far), far, v.p.z, false, nullptr, true) / far);
    rig.lens.shift = shift;
}

// Where to look over the car so that the other one stands beside it, from the side with more room.
constexpr float aside = radians(17);
// Comes closer before a wall would lift the lens over the car.
float pairYaw(Rig& rig, const Vehicle& v, const City& city, float& distance, float dt) {
    const V2 gap = (rig.other - v.p).xy();
    const float apart = len(gap), turn = aside + std::asin(std::min(1.f, distance * std::sin(aside) / std::max(.1f, apart)));
    const float way = apart > .1f ? heading(gap) : rig.meetYaw;
    const auto error = [&](float side) { return wrapAngle(way + side * turn - rig.meetYaw); };
    if (rig.meet < .05f) rig.side = std::abs(error(1)) < std::abs(error(-1)) ? 1.f : -1.f;
    const auto room = [&](float side) {
        const V3 ray = unit(V3{dir(way + side * turn) * -distance, 2.f});
        return clearLength(rig, city, v.p + Up * (.55f * spec(v.model).height), ray, distance, v.p.z, true);
    };
    if (room(-rig.side) > room(rig.side) + 1.5f) rig.side = -rig.side;
    const float reach = std::clamp(room(rig.side) - .2f, .5f * spec(v.model).length + 2.4f, distance);
    rig.meetReach = rig.cut || rig.meet < .05f ? reach : damp(rig.meetReach, reach, 5, dt);
    distance = std::min(distance, lerp(distance, rig.meetReach, rig.meet));
    if (rig.cut) {
        rig.meetYaw = way + rig.side * turn;
        rig.meetRate = 0;
        return rig.meetYaw;
    }
    const float before = rig.meetYaw;
    spring(rig.meetYaw, rig.meetRate, before + error(rig.side), 2.2f, dt);
    constexpr float most = radians(100);
    if (std::abs(rig.meetYaw - before) > most * dt) {
        rig.meetRate = std::copysign(most, rig.meetYaw - before);
        rig.meetYaw = before + rig.meetRate * dt;
    }
    return rig.meetYaw = wrapAngle(rig.meetYaw);
}

Lens loopLens(const Frame& body, V3 offset, float pan, float tilt, float fov, bool hideCar = false) {
    const Frame eye = body.compose(pose(offset, pan, tilt));
    const V3 angles=frameAngles(eye);
    return {eye.origin,angles.x,angles.y,angles.z,fov,hideCar};

}

void chase(Rig& rig, const Vehicle& v, const City& city, float dt, bool rear) {
    const Spec& s = spec(v.model);
    const float arc = v.onLoop() ? std::acos(clamp(v.body().z.z, -1, 1)) : 0.f;
    const float bend = smooth(0, radians(40), arc);
    // Chase and inspection use separate rigs. Ease the extra framing back
    // out over the landing, even when contact returns for only a few ticks.
    const bool flying = !v.onLoop() && (v.freeMotion() || v.tumbling);
    const float zoom = flying ? 1.f : 0.f;
    rig.zoom = rig.cut ? zoom : approach(rig.zoom, zoom, dt * (flying ? 5.f : 3.f));
    const float air = smooth(0, 1, rig.zoom);
    // Let the nose turn in frame before the horizon follows. The camera
    // trails the path of the rear axle, not the instantaneous steering angle.
    const V2 body = dir(v.yaw);
    const V2 axleVelocity = v.velocity.xy() - right(body) * (v.yawRate * s.wheelbase * s.frontWeight);
    const float path = std::atan2(cross(body,axleVelocity), std::max(1.f,dot(body,axleVelocity)));
    const float tracking = v.yaw + clamp(path,-.22f,.22f) * smooth(2.f,9.f,v.speed());
    if (rig.cut || bend == 1 || (rear && !v.tumbling)) {
        rig.followYaw = v.yaw;
        rig.yawRate = 0;
    } else {
        // Let the vehicle roll through vertical without chasing a yaw reversal.
        // Follow the slide until it slows or bounces back toward the lens.
        float turn = wrapAngle(tracking - rig.followYaw);
        const float tail = v.tail();
        const float loose = v.gear > 0 ? std::max(smooth(0.f,.3f,v.driftTime), smooth(.22f,.5f,std::abs(tail))) : smooth(0.f,.3f,v.driftTime);
        if (v.freeMotion() && !v.tumbling) // A car that spins or flips in the air does not take the view with it.
            turn = lerp(turn, wrapAngle(heading(v.velocity.xy()) - rig.followYaw), smooth(3.f, 9.f, len(v.velocity.xy())));
        else if (loose > 0) {
            // In a slide the nose points far away from the road ahead. Look where the car goes, and a little into the bend.
            // A car that spun round drives off the other way. Come round behind it calmly.
            const float ahead = v.yaw - tail + .25f * std::sin(tail) * (1.f + std::cos(tail));
            turn = clamp(lerp(turn, wrapAngle(ahead - rig.followYaw),
                              loose * smooth(2.f,9.f,len(v.velocity.xy()))), -.5f, .5f);
        }
        if (v.tumbling) {
            const V2 travel = v.velocity.xy();
            const float along = dot(travel, dir(rig.followYaw));
            turn = clamp(wrapAngle(heading(travel) - rig.followYaw), -.32f, .32f) * smooth(2, 9, along);
            // Look at a thrown rider halfway from the side, so the motorcycle does not stand in between.
            if (const V2 blow = v.rider.blow.xy(); v.rider.off() && len2(blow) > 4) {
                const float beside = wrapAngle(rig.followYaw - heading(blow));
                turn += clamp(std::copysign(.8f, beside) - beside, -.13f, .13f) * smooth(.1f, .5f, v.rider.time);
            }
        }
        const float follow = lerp(8.f, 16.f, smooth(radians(12), radians(42), std::abs(turn)));
        const float before = rig.followYaw;
        spring(rig.followYaw, rig.yawRate, rig.followYaw + turn, follow, dt);
        if (rig.shock > 0 && std::abs(rig.followYaw - before) > swing * dt) {
            rig.yawRate = std::copysign(swing, rig.followYaw - before);
            rig.followYaw = before + rig.yawRate * dt;
        }
        rig.followYaw = wrapAngle(rig.followYaw);
    }
    // Outside the coupe and GT wheelbase range, keep the near axle at the
    // same distance. Lift and widen the shot together above a GT roof so
    // the road stays visible over a full-length cargo box in both directions.
    const float axle = s.bike ? 0.f : .5f * (s.wheelbase - clamp(s.wheelbase, 2.60f, 3.02f));
    const float roof = std::max(0.f, s.height - 1.36f);
    // Swing around to the front three quarters, then keep drifting slowly.
    const float reveal = rear ? 0.f : std::min(1.f, rig.reveal) * (1.f - air);
    const float drift = 11.f * (1 - std::cos(.2f * std::max(0.f, rig.reveal - 1)));
    const float orbit = rig.orbit - rig.side * reveal * radians(148.f + drift);
    float distance = (rear ? (s.bike ? 4.5f : 6.f) : (s.bike ? 4.f : 5.45f) + (s.bike ? .7f : .95f) * reveal)
                   + axle + 2.8f * roof + .15f * s.length * air;
    // The car runs ahead of the lens under power and comes back to it on the
    // brakes. The spring is too slow to follow a gear change.
    const float pull = rear || flying ? 0.f : .5f * clamp(v.ax / (2.f * Gravity), -.7f, 1.f) * (1.f - reveal);
    if (rig.cut) rig.pull = rig.pullRate = 0.f;
    else spring(rig.pull, rig.pullRate, pull, 6.f, dt);
    distance += rig.pull + (rear ? 0.f : (.35f * rig.rush - .3f * rig.brace) * (1.f - reveal));
    if (reveal > 0) {
        // Stay over the pavement beside the vehicle.
        const Hit here = city.sample(v.p, v.road);
        const float offset = dot(here.tangent.xy(), body) < 0 ? -here.offset : here.offset;
        const float room = here.halfWidth - rig.side * offset - probeRadius - contactGap;
        const float across = std::max(.01f, std::abs(std::sin(orbit)));
        distance = lerp(distance, clamp(room / across, .5f * s.length + 1.6f, distance), reveal);
    }
    const float meet = rear ? 0.f : rig.meet;
    distance = lerp(distance, (s.bike ? 6.5f : 8.f) + axle + 2.8f * roof, meet);
    const float open = forwardOpening(rig, v, dt, false);
    // Keep the boom's gentler drop independent of the wider lens and its acceleration lead.
    const float speed = v.groundSpeed();
    const float pace = .3f * smooth(3.f, 22.f, speed) + .8f * smooth(20.f, 40.f, speed)
                     + .7f * smooth(38.f, 95.f, speed) - .5f * rig.brace;
    if (rig.cut) {
        rig.chaseDrop = pace;
        rig.chaseDropRate = 0;
    } else spring(rig.chaseDrop, rig.chaseDropRate, pace, 12, dt);
    const float trailing = rear ? 2.4f : (s.bike ? 2.36f : 2.21f - .2f * sat(rig.chaseDrop))
                                      - .14f * smooth(.6f, 1.7f, rig.chaseDrop);
    const float rise = lerp(lerp(trailing + 1.9f * roof, .8f * s.height, reveal), 2.7f + 1.9f * roof, meet);
    const float angle = rear ? (s.bike ? 14.f : 11.f) : (s.bike ? 13.8f : 8.8f);
    const float down = lerp(lerp(angle + 4.f * roof, 1.f, reveal), 7.5f, meet);
    const float pitch = -radians(down) + (rear ? 0.f : rig.tilt);
    const float fov = rear ? 60.f : lerp(lerp(55.f + 14.f * open + 6.5f * rig.rush, 40.f, reveal), 48.f, meet);
    if (v.onLoop()) {
        // Curvature starts abruptly at the joins. Ease the boom into the
        // turn so its tip doesn't dive as the front wheels start to climb.
        Frame mount = v.body();
        const float level = 1 - sat(arc / radians(20));
        if (level > 0) {
            const float turn = 1 - level * level;
            mount = pose(lerp(v.p, mount.origin, turn), v.yaw, wrapAngle(v.pitch) * turn, wrapAngle(v.roll) * turn);
        }
        if (v.track == Vehicle::Cage) {
            // The nose turns in the picture first and the view follows, as it does on the road.
            if (!rig.cut && rig.looped) {
                Frame late = rig.carrier;
                turnBody(late, rotationBetween(late, mount) * (1.f - std::exp(-9.f * dt)));
                late.origin = mount.origin;
                mount = late;
            }
            rig.carrier = mount;
        }
        const float pan = rear ? Pi : orbit + (1 - bend) * wrapAngle(rig.followYaw - v.yaw);
        const V3 offset{-dir(pan) * distance, rise};
        rig.lens = loopLens(mount, offset, pan, pitch + radians(3) * bend, fov + 4 * bend);

        // Hand the street springs a level, unobstructed boom at the exit.
        rig.height = v.p.z;
        rig.heightRate = 0;
        rig.lag.x = rig.lagRate.x = 0;
        rig.lag.z = rig.lagRate.z = 0;
        rig.camLength = 1;
        rig.boomEnd = rig.lens.p.xy();
        rig.postShift = {};
        rig.beside = rig.pace = rig.slip = rig.slipRate = {};
        return;
    }
    // Keep rear clearance separate from the driver's manual orbit. The boom
    // uses lag.x for elevation and leaves the matching damping slot free.
    float& clearance = rig.lagRate.x;
    // Place the rear axle on the optical centerline through a turn. A
    // manual orbit, a rear view or a spin stays centered on the whole vehicle.
    auto anchor = [&] {
        return rear ? 0.f : .5f * s.wheelbase * (1.f - smooth(0.f,.4f,std::abs(orbit + clearance))) * (1.f - air)
                          * smooth(-.7f,.7f,std::cos(v.yaw - rig.followYaw)) * (1.f - meet);
    };
    if (rear || rig.shock > 0 || clearance != 0) {
        const float ahead = anchor(), turn = rear || rig.shock > 0
            ? rearOrbit(rig, city, v, v.p.xy() - body * ahead, dir(rig.followYaw + (rear ? 0.f : orbit + Pi)), distance - ahead, clearance) : 0.f;
        if (rig.cut || std::abs(turn - clearance) < .0001f) clearance = turn;
        else clearance = approach(clearance, damp(clearance, turn, 24.f, dt), radians(150) * dt);
    }
    float yaw = rig.followYaw + (rear ? Pi : orbit) + clearance;
    if (meet > 0) yaw = pairYaw(rig, v, city, distance, dt) + rig.orbit;
    else if (!rear) {
        rig.meetYaw = yaw - rig.orbit;
        rig.meetRate = 0;
    }
    const V2 forward = dir(yaw);
    V2 slope;
    city.driveHeight(v.p, city.sample(v.p, v.road), &slope);
    const float grade = flying ? 0.f : dot(slope, forward);
    const bool grounded = std::any_of(v.wheels.begin(), v.wheels.end(),
                                     [](const Wheel& wheel) { return wheel.contact; });
    const float middle = .5f * (s.bike ? s.eye.z + .31f : s.height);
    const V3 center = flying || air > 0 ? v.body().point({0, 0, middle}) : v.p;
    const float base = flying ? center.z - middle : v.p.z + (grounded ? 0.f : v.heave);
    if (rig.cut) {
        rig.height = base;
        rig.lag.z = grade;
    } else {
        // Follow constant grades at road speed without accumulating vertical lag.
        const float climb = flying ? v.velocity.z + v.heaveRate : dot(slope, v.velocity.xy());
        rig.height += climb * dt;
        spring(rig.height, rig.heightRate, base, 22, dt);
        spring(rig.lag.z, rig.lagRate.z, grade, flying ? 12.f : 22.f, dt);
    }

    rig.lens = {{}, yaw, std::atan(rig.lag.z) + pitch, 0, fov};
    const V2 focus = lerp(v.p.xy(), center.xy(), air);
    const V2 eye = focus - body * anchor() - forward * (distance - anchor());
    // The two of them share the middle.
    const float seen = wrapAngle(heading(rig.other.xy() - eye) - yaw);
    rig.meetAim = damp(rig.meetAim, clamp(seen, -aside, aside) * smooth(radians(150), radians(90), std::abs(seen)), 4, dt);
    rig.lens.yaw += .45f * meet * rig.meetAim;
    V3 desired{eye, rig.height + rise - distance * rig.lag.z};
    float pivot = base + s.height * .55f;
    if (air > 0) {
        // Keep both ends of the probe above the deck even as a roof goes
        // below the quay. The optical target remains free to pass below it.
        const float floor = v.p.z + probeRadius + contactGap;
        pivot = std::max(floor, lerp(pivot, center.z, air));
        desired.z = std::max(floor, desired.z);
    }
    placeBoom(rig, v, city, V3{focus, pivot}, desired, dt, true);
    if (air > 0) {
        // Frame the midpoint 55.5% down the image from the swept lens.
        // A collapsed or vertical boom cannot give a reliable aim vector.
        const V3 delta = center - rig.lens.p;
        const float depth = dot(delta.xy(), dir(rig.lens.yaw));
        const float offset = std::atan(lerp(.11f, .3f, meet) * std::tan(.5f * radians(rig.lens.fov)));
        const float aim = std::atan2(delta.z, std::max(probeRadius, depth)) + offset + (rear ? 0.f : rig.tilt);
        rig.lens.pitch = std::max(-radians(88), lerp(rig.lens.pitch, aim, air * smooth(probeRadius, 1.f, depth)));
    }
}

// A driver's head takes out most of a small lean or bob, but goes along when the vehicle tips over.
float steady(float angle, float share) {
    return angle * lerp(share, 1.f, smooth(radians(10), radians(60), std::abs(angle)));
}

// Yaw and pitch of a calm look from the driver's seat or the nose. The vehicle twitches, bobs and slides underneath.
V2 gaze(Rig& rig, const Vehicle& v, const City& city, float dt) {
    const V2 travel = v.velocity.xy();
    const float slide = len(travel) > 1.f ? wrapAngle(heading(travel) - v.yaw) : 0.f;
    // In a slide look mostly where the vehicle is going.
    const float yaw = v.yaw + .65f * std::sin(slide) * smooth(radians(3), radians(12), std::abs(slide)) * smooth(4.f, 10.f, len(travel));
    V2 slope;
    city.driveHeight(v.p, city.sample(v.p, v.road), &slope);
    const bool grounded = std::any_of(v.wheels.begin(), v.wheels.end(), [](const Wheel& wheel) { return wheel.contact; });
    const float hill = grounded ? std::atan(dot(slope, dir(v.yaw))) : v.pitch;
    if (rig.cut || v.onLoop()) {
        rig.followYaw = yaw;
        rig.lag.z = hill;
        rig.yawRate = rig.lagRate.z = 0;
    } else {
        constexpr float most = radians(3.5f);
        spring(rig.followYaw, rig.yawRate, rig.followYaw + wrapAngle(yaw - rig.followYaw), 14, dt);
        rig.followYaw = yaw - clamp(wrapAngle(yaw - rig.followYaw), -most, most);
        spring(rig.lag.z, rig.lagRate.z, rig.lag.z + wrapAngle(hill - rig.lag.z), 12, dt);
    }
    return {rig.followYaw, rig.lag.z + steady(wrapAngle(v.pitch - rig.lag.z), .25f)};
}

// Follow the bottle's 120 ms onset directly, with a little of the longer tail on release.
float nitroOpening(const Rig& rig, const Vehicle& v) {
    return 6.5f * v.burn + 2.f * rig.rush;
}

void cockpit(Rig& rig, const Vehicle& v, const City& city, float dt) {
    const Spec& s = spec(v.model);
    V3 seat = s.eye;
    if (s.bike) {
        // Leave room for the inside grip at lean.
        const float shift=clamp(v.rider.sway.x,-.20f,.24f);
        seat += V3{(s.electric ? -.10f : -.13f)+.37f*shift,0,.06f-.18f*shift};
    } else {
        // Move in the seat with axle travel. The belt catches a forward lean,
        // while the seat cushion gives a little farther under real boost.
        const auto& w = v.wheels;
        const float front = w[0].travel + w[1].travel, rear = w[2].travel + w[3].travel;
        const float left = w[0].travel + w[2].travel, rightSide = w[1].travel + w[3].travel;
        const float load=w[0].load+w[1].load+w[2].load+w[3].load;
        const bool supported=v.onLoop() || load>.3f*s.mass*Gravity;
        const float boost=supported ? sat(nitroPush(v,s)/Gravity) : 0.f;
        const float press=.058f*boost+.030f*std::max(0.f,boost-rig.rush);
        const float surge=(v.onLoop() ? 0.f : clamp(.16f*(front-rear),-.016f,.016f))-press;
        const float sway=v.onLoop() ? 0.f : clamp(.10f*(rightSide-left),-.018f,.018f);
        if (rig.cut) {
            rig.lag.x = surge;
            rig.lag.y = sway;
            rig.lagRate.x = rig.lagRate.y = 0;
        } else {
            spring(rig.lag.x, rig.lagRate.x, surge, boost>rig.rush ? 32.f : 18.f, dt);
            spring(rig.lag.y, rig.lagRate.y, sway, 21, dt);
        }
        seat += V3{-.047f+rig.lag.x,rig.lag.y,.13f*std::min(0.f,rig.lag.x)};
    }
    const Frame body = v.body();
    // Higher cabs still look at the road about thirteen metres ahead.
    const float down = s.bike ? radians(11) : std::max(radians(5), std::atan2(seat.z, 13.25f));
    const float open = forwardOpening(rig, v, dt, true);
    const float fov = (s.bike ? 62.f + 10.f * open : 67.f + 8.f * open) + nitroOpening(rig, v);
    const V2 look = gaze(rig, v, city, dt);
    if (v.onLoop()) {
        rig.lens = loopLens(body, seat, rig.orbit, rig.tilt - down, fov);
        return;
    }
    const float roll = s.bike ? clamp(.18f * v.roll, -radians(8), radians(8)) : steady(v.roll, .25f);
    rig.lens = {body.point(seat), look.x + rig.orbit, look.y - down + rig.tilt, roll, fov};
}

void bumper(Rig& rig, const Vehicle& v, const City& city, float dt) {
    const Spec& s = spec(v.model);
    const Frame body = v.body();
    // Sweep at the actual lens height as the near road comes into view.
    const float open = forwardOpening(rig, v, dt, false);
    const float low = smooth(0.f, 1.65f, rig.lag.y);
    const float height = lerp(clamp(s.eye.z, .95f, 1.10f), .66f, low);
    const float reach = s.nose + .1f;
    const float tilt = rig.tilt - radians(2.5f);
    const float fov = 56.f + 13.f * open + nitroOpening(rig, v);
    const V2 look = gaze(rig, v, city, dt);
    if (v.onLoop()) {
        rig.lens = loopLens(body, {reach, 0, height}, rig.orbit, tilt, fov, true);
        return;
    }
    const V3 start = body.point({0, 0, height});
    const float distance = clearLength(rig, city, start, body.x, reach, v.p.z, false, nullptr, true);
    rig.lens = {start + body.x * distance, look.x + rig.orbit, look.y + tilt, 0, fov, true};
}

constexpr float garageRate = radians(8);

constexpr float garageReach = 8.502f; // West Quay's clear orbit inside the canopy posts.

void frameGarage(Rig& rig, const Vehicle& v, const City& city) {
    // Plan once for the longest boom so swapping models keeps the same angle.
    rig.yawRate = garageRate;
    constexpr int count = 36;
    constexpr float step = Tau / count;
    std::array<bool, count> obscured{};
    const float slope = std::tan(rig.tilt);
    nearbyCells(city, v.p, [&](const Cell& cell) {
        for (const auto& f : cell.fixtures) {
            if (wall(f)) continue; // Checked as a slab below.
            const V3 d = f.base - v.p;
            const float radius = .5f * len(f.size) + probeRadius;
            const float range = len(d.xy());
            if (range > garageReach + radius || d.z > 2 || d.z + f.height < .3f + slope * (range - radius)) continue;
            // The silhouette spans about 30% of boom length on each side at the pivot.
            const float width = radius + .3f * std::max(0.f, garageReach - range);
            const float half = std::asin(sat(width / std::max(.01f, range)));
            const float angle = heading(-d.xy()) - v.yaw;
            for (int i = 0; i < count; ++i)
                if (std::abs(wrapAngle(i * step - angle)) <= half + .5f * step) obscured[i] = true;
        }
    });
    // Reject angles where a wall or road would retract the boom.
    // Include the low coupes when checking rail clearance on a bank.
    const V3 pivot = v.p + Up * .45f;
    for (int i = 0; i < count; ++i) {
        if (obscured[i]) continue;
        const V3 ray = -pose({}, v.yaw + i * step, -rig.tilt).x;
        obscured[i] = clearLength(rig, city, pivot, ray, garageReach, v.p.z, false) < garageReach;
        // See a car at a shop front from the street, not through the windows and awnings.
        nearbyCells(city, v.p, [&](const Cell& cell) {
            for (int id : cell.lots) for (const float whole : {.5f * garageReach, garageReach}) {
                float reach = whole;
                if (city.lots[id].landmark == Landmark::None) sweep(city.lots[id], pivot, ray, reach, true, shopDepth);
                obscured[i] = obscured[i] || reach < whole;
            }
        });
    }
    if (std::find(obscured.begin(), obscured.end(), true) == obscured.end()) return;

    // Scan twice to include arcs crossing zero.
    int longest = 0, end = 0, run = 0;
    for (int i = 0; i < 2 * count; ++i) {
        run = obscured[i % count] ? 0 : run + 1;
        if (run > longest) {
            longest = run;
            end = i;
        }
    }
    if (!longest) {
        // The silhouette margins can overlap in a tight street. Hold the
        // longest sightline through the actual gaps, favoring the entry angle.
        float best = -1, turn = Tau, angle = rig.orbit;
        for (int i = 0; i < count; ++i) {
            const float yaw = i * step;
            const V3 ray = -pose({}, v.yaw + yaw, -rig.tilt).x;
            float reach = clearLength(rig, city, pivot, ray, garageReach, v.p.z, false);
            nearbyCells(city, v.p, [&](const Cell& cell) {
                for (const auto& f : cell.fixtures)
                    if (!wall(f)) sweep(f, pivot, ray, reach, false);
            });
            const float delta = std::abs(wrapAngle(yaw - rig.orbit));
            if (reach > best || (reach == best && delta < turn)) {
                best = reach;
                turn = delta;
                angle = yaw;
            }
        }
        rig.orbit = wrapAngle(angle);
        rig.lookTimer = -1;
        return;
    }
    rig.followYaw = wrapAngle((end - .5f * (longest - 1)) * step);
    // Hold a short arc at its center until the driver takes over.
    if (longest <= count / 4) {
        rig.orbit = rig.followYaw;
        rig.lookTimer = -1;
        return;
    }
    const float extent = .5f * (longest - 1) * step;
    const float start = extent - radians(15);
    rig.orbit = rig.followYaw + clamp(wrapAngle(rig.orbit - rig.followYaw), -start, start);
    rig.lookTimer = extent / garageRate; // Seconds from the midpoint to either end at full speed.
}

// In a garage the walls and the ceiling stand closer than that. An oval inside of them
// keeps the orbit smooth. Returns 0 outside of a garage.
float roomReach(V3 pivot, V3 axis) {
    for (const Garage& room : Garages) {
        if (!room.inside(pivot)) continue;
        constexpr float margin = probeRadius + contactGap;
        const V2 at = room.local(pivot.xy()), way = rotate(axis.xy(), -room.pad.yaw);
        const V2 half{std::min(room.high.x - at.x, at.x - room.low.x) - margin,
                      std::min(room.high.y - at.y, at.y - room.low.y) - margin};
        const float above = room.pad.p.z + room.ceiling - margin - pivot.z;
        return std::min(1 / len(V2{way.x / half.x, way.y / half.y}), above / std::max(.01f, axis.z));
    }
    return 0;
}

constexpr float strip = .62f; // From the middle of the garage's picture down to the abilities.

// Fit the final, collision-adjusted view. The host leaves at least .95
// viewport heights clear beside the panel, including in narrow windows.
// The strip of abilities takes the lowest part of them, and room is what is left above the middle.
void frameGarage(Lens& lens, const Vehicle& v, float zoom, float room, bool bay) {
    if (lens.hideCar) return;
    const Frame body = bay ? pose(v.p, v.yaw) : v.body();
    const float requested = std::tan(radians(.5f * lens.fov));
    constexpr float wide = .95f;
    for (int pass = 0; pass < 2; ++pass) {
        const Frame eye = pose(lens.p, lens.yaw, lens.pitch);
        V2 low{}, high{};
        auto include = [&](float x, float y, float z) {
            const V3 d = body.point({x, y, z}) - eye.origin;
            const float depth = std::max(.05f, dot(d, eye.x));
            const V2 p{dot(d, eye.y) / depth, dot(d, eye.z) / depth};
            low = {std::min(low.x, p.x), std::min(low.y, p.y)};
            high = {std::max(high.x, p.x), std::max(high.y, p.y)};
        };
        const auto fitModel = [&](const Spec& s) {
            const float halfWidth = .5f * s.width;
            const float tail = s.nose - s.length;
            const float axle = .5f * s.wheelbase;
            for (float side : {-1.f, 1.f}) {
                const float y = halfWidth * side;
                if (s.bike) {
                    // Tire contact patches, tread, fairing and helmet.
                    const float radius = side > 0 ? s.frontRadius : s.rearRadius;
                    const float travel = bay ? 0.f : v.wheels[side > 0 ? 0 : 2].travel;
                    include(side * (axle + .5f * radius), 0, travel);
                    for (float edge : {-.08f, .08f}) {
                        include(side * (axle + radius), edge, travel + .5f * radius);
                        include(side * (axle + radius), edge, travel + 1.5f * radius);
                    }
                    include(tail, .45f * y, s.height);
                    include(axle + .05f, y, s.height);
                    include(.9f * s.nose, .5f * y, .85f * s.height);
                    include(.18f * side, y * .5f, s.eye.z + .31f);
                } else {
                    // Allow for the rear wing without extending the roof over the hood.
                    include(tail, y, 0);
                    include(tail, y, s.height);
                    include(s.nose, y, 0);
                    include(s.nose, y, .65f * s.height);
                    include(axle, y, s.height);
                    include(s.eye.x + .6f, y + side * .16f, .75f * s.height); // Mirrors.
                }
            }
        };
        // A parked display is a comparison. Fit the whole lineup to the
        // same pad, so selecting another model cannot move the background.
        if (bay) {
            for (int i=0;i<ModelCount;++i) fitModel(spec(Model(i)));
        } else fitModel(spec(v.model));
        const float width = std::max(-low.x, high.x) / wide;
        const float height = std::max(-low.y / strip, high.y / room);
        if (pass == 0) {
            // Center only the tight axis so a wide silhouette never pulls the lens down.
            const float horizontal = smooth(.8f, 1.f, width / requested);
            const float vertical = smooth(.8f, 1.f, height / requested);
            if (horizontal == 0 && vertical == 0) return;
            const float pan = .5f * (std::atan(low.x) + std::atan(high.x));
            lens.yaw += horizontal * pan / std::max(.5f, std::cos(lens.pitch));
            lens.pitch += vertical * (room * std::atan(low.y) + strip * std::atan(high.y)) / (room + strip);
        } else {
            // Reserve the last few percent of the available frame for the zoom control.
            const float fit = std::max(width, height) * (1.f + .07f * (1.60f - zoom));
            if (fit > requested) lens.fov = degrees(2.f * std::atan(fit));
        }
    }
}

float garageTurn(Rig& rig, const Controls& input, float dt) {
    // Once the driver takes over, leave the shot where they put it.
    if (input.lookX != 0 || input.lookY != 0 || input.throttle != input.brake) rig.lookTimer = -1;
    if (rig.lookTimer < 0) return radians(150) * input.lookX;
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
    const bool indoors = !photo && std::ranges::any_of(Garages, [&](const Garage& g) { return g.inside(v.p); });
    const bool canopy = !photo && city.garage.road >= 0 && len2((v.p-city.garage.p).xy())<7.f*7.f;
    const bool bay = indoors || canopy;
    if (rig.cut) {
        rig.orbit = radians(photo ? 32.f : 142.f);
        rig.tilt = radians(photo ? 12.f : 8.f);
        rig.zoom = photo ? (s.bike ? 3.8f : 6.f) : 1.f;
        rig.lens.fov = photo ? 45.f : 39.f;
        if (bay) {
            rig.followYaw=rig.orbit;
            rig.height=rig.tilt;
        } else if (!photo) frameGarage(rig, v, city);
    }
    const float turn = bay ? radians(105.f*input.lookX) : photo ? radians(150.f * input.lookX) : garageTurn(rig, input, dt);
    rig.orbit = wrapAngle(rig.orbit + turn * dt);
    rig.tilt = clamp(rig.tilt + radians(bay ? 62.f : 90.f) * input.lookY * dt,
                     radians(photo ? -15.f : 4.f), radians(photo ? 80.f : indoors ? 40.f : 60.f));
    if (bay) {
        // Accumulate every mouse displacement, then damp the short arc
        // towards that target. Crossing the rear of the pad stays continuous.
        rig.followYaw=wrapAngle(rig.followYaw+damp(0,wrapAngle(rig.orbit-rig.followYaw),24.f,dt));
        rig.height=damp(rig.height,rig.tilt,24.f,dt);
    }
    const float yaw = v.yaw + (bay ? rig.followYaw : rig.orbit);
    const V3 axis = -pose({}, yaw, bay ? -rig.height : -rig.tilt).x;
    const float height = s.bike ? s.eye.z + .16f : s.height;
    const Frame body = v.body();
    const V3 pivot = bay ? v.p+Up*.79f : body.point({0, 0, height * .5f});
    float distance;
    if (photo) {
        // Intersect the orbit ray with the oriented body envelope before dollying.
        const float surface = .5f / std::max({std::abs(dot(axis, body.x)) / s.length,
                                               std::abs(dot(axis, body.y)) / s.width,
                                               std::abs(dot(axis, body.z)) / height});
        rig.zoom = clamp(rig.zoom + 4.f * (input.brake - input.throttle) * dt,
                         surface + .5f, surface + 15.f);
        distance = rig.zoom;
        rig.lens.fov = clamp(rig.lens.fov + 30.f * input.steer * dt, 25.f, 80.f);
    } else {
        // Optical zoom leaves the orbit inside its checked clearance.
        rig.zoom = clamp(rig.zoom + (input.throttle - input.brake) * dt, .72f, 1.60f);
        const float framing = bay ? 7.75f : s.bike ? 4.1f : s.length * 1.72f;
        distance = std::min(framing, indoors ? roomReach(pivot, axis) : garageReach);
        // The inspection bay lights hang 6 m above the apron. Only the
        // columns are indexed as fixtures, so allow for the ceiling here.
        if (canopy) {
            const float headroom = city.garage.p.z + 6.f - probeRadius - contactGap - pivot.z;
            if (headroom > 0) distance = std::min(distance, headroom / std::max(.01f,axis.z));
        }
        // Match the near axle's apparent size without carrying a correction
        // into the next selection when switching between long and short cars.
        const float axle = bay ? 1.4f : .5f * s.wheelbase;
        const float zoom = rig.zoom * ((distance - axle) / (framing - axle));
        rig.lens.fov = degrees(2.f * std::atan(std::tan(radians(19.5f)) / zoom));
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
    // The host frames the pivot in the viewport beside the garage menu.
    rig.lens.yaw = yaw;
    rig.lens.pitch = std::atan2(pivot.z - desired.z, len((desired - pivot).xy()));
    rig.lens.roll = 0;
    if (indoors) {
        rig.lens.p = desired;
        rig.lens.hideCar = false;
    } else placeBoom(rig, v, city, pivot, desired, dt);
    if (!photo) frameGarage(rig.lens, v, rig.zoom, rig.headroom, bay);
}

// The low-detail model keeps the swept tips, fins and split noses. Keep just
// its positions across orbits and paint changes, with the gear down.
std::span<const V3> hangarPoints(skyport::Craft craft) {
    static thread_local std::array<std::vector<V3>, skyport::Airframes.size()> shapes;
    auto& points = shapes[std::size_t(craft)];
    if (points.empty()) {
        const Aircraft jet = aircraft(craft, 0, 2);
        std::size_t count = jet.body.vertices.size();
        for (const auto& leg : jet.legs) count += leg.mesh.vertices.size();
        if (skyport::rotorcraft(craft)) for (const auto& prop : jet.props) count += prop.mesh.vertices.size();
        points.reserve(count);
        for (const auto& vertex : jet.body.vertices) points.push_back(vertex.p);
        for (const auto& leg : jet.legs) {
            const Frame down = legFrame(leg, 0);
            for (const auto& vertex : leg.mesh.vertices) points.push_back(down.point(vertex.p));
        }
        // The parked blades can reach well past the nose, especially on a tandem rotor.
        if (skyport::rotorcraft(craft)) for (const auto& prop : jet.props) {
            const Frame parked = propFrame(prop, 0);
            for (const auto& vertex : prop.mesh.vertices) points.push_back(parked.point(vertex.p));
        }
    }
    return points;
}

// Clear of the walls, the roof and the doors of Hangar 3.
constexpr float bayMouth = skyport::Hangars[2].half.y - 3.f;
bool inBay(V3 p) {
    const V3 q = p - skyport::ShowFloor;
    return std::abs(q.x) < skyport::Hangars[2].half.x - 5.f && std::abs(q.y) < bayMouth && q.z < skyport::archAt(q.x) - 4.f;
}

// The hangar holds the lens in. Only the south door lets it out or in.
float bayLength(V3 pivot, V3 ray, float distance) {
    const V3 from = pivot - skyport::ShowFloor;
    const bool inside = from.y < bayMouth;
    const float door = (bayMouth - from.y) / (std::abs(ray.y) > 1.e-4f ? ray.y : 1.e-4f);
    const V3 gate = from + ray * door;
    const bool through = door > 0 && door < distance && std::abs(gate.x) < 48.f && gate.z < 20.f;
    if (inside ? through || !inBay(pivot) : !through) return distance;
    float near = inside ? 0.f : door, far = distance;
    if (inBay(pivot + ray * far)) return far;
    for (int i = 0; i < 12; ++i) (inBay(pivot + ray * (.5f * (near + far))) ? near : far) = .5f * (near + far);
    return near;
}

// Keep the center of a long helicopter nearer its mast than the midpoint
// between the cabin and the tail. Use the same track in the hangar and in flight.
V3 rotorCenter(const skyport::Airframe& size) {
    return {.25f * (size.nose - size.tail), 0, .53f * size.height};
}

Lens frameHangar(skyport::Craft craft, const Frame& body, float yaw, float pitch, float zoom, float aspect) {
    const auto points = hangarPoints(craft);
    // Step back from the big ones as far as the walls and the roof allow.
    const auto& size = skyport::airframe(craft);
    const float radius = std::max(.5f * (size.nose + size.tail), size.halfSpan);
    // Give a drone a close orbit high enough to look down onto its arms.
    const bool rotors = skyport::rotorcraft(craft);
    if (skyport::drone(craft)) pitch *= 1.65f;
    const V3 middle = rotors ? rotorCenter(size)
                             : V3{radius > 14.f ? .5f * (size.nose - size.tail) : 1.7f, 0, std::max(2.1f, .3f * size.height)};
    const float want = rotors ? 2.85f * radius : std::max(30.f, 1.9f * radius);
    const float least = rotors ? 1.9f * radius : std::max(30.f, 1.5f * radius);
    const auto indoors = [&](V3 p) { return inBay(body.point(p)); };
    const auto room = [&](float tilt) {
        const V3 sight = pose({}, yaw, tilt).x;
        if (want <= 30.f || indoors(middle - sight * want)) return want;
        float near = 30.f, far = want;
        for (int i = 0; i < 12; ++i) (indoors(middle - sight * (.5f * (near + far))) ? near : far) = .5f * (near + far);
        return near;
    };
    // The roof stops the lens before it comes so close that a big plane would need a fisheye.
    if (const float flat = -radians(3.f); room(pitch) < least && pitch < flat) {
        float steep = pitch, fine = flat;
        for (int i = 0; i < 12; ++i) (room(.5f * (steep + fine)) < least ? steep : fine) = .5f * (steep + fine);
        pitch = fine;
    }
    const V3 camera = middle - pose({}, yaw, pitch).x * room(pitch);
    V2 low{}, high{};
    for (int pass = 0; pass < 3; ++pass) {
        const Frame eye = pose(camera, yaw, pitch);
        low = high = {};
        for (V3 p : points) {
            const V3 d = p - camera;
            const float depth = std::max(.05f, dot(d, eye.x));
            const V2 projected{dot(d, eye.y) / depth, dot(d, eye.z) / depth};
            low = {std::min(low.x, projected.x), std::min(low.y, projected.y)};
            high = {std::max(high.x, projected.x), std::max(high.y, projected.y)};
        }
        // At steep angles the pan can move a swept tip vertically. Recenter
        // once more if needed, then fit the final silhouette on both axes.
        if (pass == 2 || len2(low + high) < 1.e-7f) break;
        yaw += .5f * (std::atan(low.x) + std::atan(high.x)) / std::cos(pitch);
        pitch += .5f * (std::atan(low.y) + std::atan(high.y));
    }
    // Zoom out freely, but keep both wingtips inside the pane even at full zoom.
    const float close = sat((zoom - 1.f) / .6f);
    const float width = std::max(-low.x, high.x) / (lerp(.86f, .95f, close) * aspect);
    const float tall = lerp(.69f, .76f, close);
    const float height = std::max(-low.y, high.y) / tall;
    const auto lensFor = [&](float open) { return degrees(2.f * std::atan(std::max(width, height) / open)); };
    const float fov = std::max(lensFor(1.f), std::min(82.f, lensFor(std::min(1.f, zoom))));
    pitch -= std::atan((tall - strip) * std::tan(radians(.5f * fov)));
    return {body.point(camera), heading(body.x.xy()) + yaw, pitch, 0, fov};
}

void flightBoom(Rig& rig, const Airfield::Flight& plane, const City& city, Frame& sight,
                V3 pivot, float distance, bool resetArm, float dt) {
    // Slide a low orbit along the surface before shortening the arm. Turn
    // the whole frame with it so the aircraft stays centered even in a bank.
    const V3 end = pivot - sight.x * distance;
    const float floor = flightSurface(city,end.xy()) + (skyport::drone(plane.craft) ? .2f : .45f);
    if (end.z < floor) {
        const float up = clamp((pivot.z - floor) / distance, 0.f, 1.f);
        const V2 bearing = unit(sight.x.xy(), -sight.z.xy());
        const V3 aim{bearing * std::sqrt(1.f - up * up), up};
        const V3 axis = cross(sight.x, aim);
        turnBody(sight, unit(axis) * std::atan2(len(axis), dot(sight.x, aim)));
    }
    const float limit = clearLength(rig, city, pivot, -sight.x, bayLength(pivot, -sight.x, distance), plane.p.z, false, nullptr, true);
    rig.camLength = resetArm ? limit : std::min(limit, damp(rig.camLength, limit, 7, dt));
    sight.origin = pivot - sight.x * rig.camLength;
}

void followRotorcraft(Rig& rig, const Airfield::Flight& plane, const City& city, const Controls& input,
                      View view, float radius, bool begin, float dt) {
    const auto& size = skyport::airframe(plane.craft);
    const bool drone = skyport::drone(plane.craft);
    const bool chase = view == View::Chase || input.lookBack;
    const Frame body = plane.frame();
    // Sideways and backwards flight never take the sight off the heading.
    // Only horizontal speed opens the lens, so lifting off doesn't zoom out.
    const float pace = sat(len(plane.velocity.xy()) / size.top);
    // Skimming the pavement, keep the sight near the horizon. Ease into
    // looking down over the nose as there is room for ground targets.
    const float high = smooth(0, 10.f + radius, plane.p.z - flightSurface(city, plane.p.xy()));
    if (begin) {
        rig.rushRate = 0;
        rig.rush = pace;
        rig.height = high;
        rig.lag = {plane.yaw, plane.pitch, -body.y.z};
    }
    spring(rig.rush, rig.rushRate, pace, drone ? 9.f : 6.f, dt);
    rig.height = damp(rig.height, high, 6, dt);
    const float pan = input.lookBack ? Pi : rig.orbit;
    const float tilt = input.lookBack ? 0.f : rig.tilt;
    const float response = drone ? 32.f : 23.f;
    rig.lag.x = wrapAngle(rig.lag.x + damp(0, wrapAngle(plane.yaw - rig.lag.x), response, dt));
    rig.lag.y = damp(rig.lag.y, plane.pitch, response * .7f, dt);
    rig.lag.z = damp(rig.lag.z, -body.y.z, response * .45f, dt);

    // The FPV lens is wider than the stabilized nose camera. In a cabin,
    // limit how far the pilot's gaze can drift from the instrument panel.
    const float pitch = clamp(rig.lag.y * (drone ? .42f : .58f), -radians(18), radians(18)) * lerp(.22f, 1.f, rig.height);
    const float bank = rig.lag.z;
    if (!chase) {
        const bool fpv = drone && view == View::Cockpit;
        const bool seated = !drone && view == View::Cockpit;
        const float gaze = seated ? plane.pitch + clamp(pitch - plane.pitch, -radians(6), radians(6)) : pitch;
        const float roll = bank * (seated ? .42f : fpv ? .22f : .06f);
        V3 eye;
        if (view == View::Nose) {
            const V3 start = body.point({0, 0, .48f * size.height});
            eye = start + body.x * clearLength(rig, city, start, body.x, size.nose + .1f, plane.p.z, false, nullptr, true);
        } else eye = body.point(pilotEye(plane.craft));
        const float fov = seated ? 68.f : fpv ? 73.f + 5.f * rig.rush : 61.f + 6.f * rig.rush;
        const float down = radians(lerp(seated ? 2.f : 0.f, 4.f, rig.height));
        rig.lens = loopLens(pose(eye, rig.lag.x, gaze, roll), {}, pan, tilt - down, fov, true);
        return;
    }

    // Keep the rotors below the sight. Rise a little on descent to see
    // the landing pad, allowing the tail more room on steep orbits.
    const float descent = smooth(0, .72f * skyport::climbSpeed(plane.craft), -plane.velocity.z);
    // Rise above a sprinting drone's rotor plane so it never goes edge-on.
    const float dive = drone ? smooth(0.f,radians(28),-rig.lag.y) * rig.height : 0.f;
    const float gaze = (pitch-radians(7)*dive) * std::cos(pan) + tilt - radians(2.f + 4.f * rig.height + 5.f * descent);
    const float offset = radians(11.f+3.f*dive);
    const float roll = bank * .11f * std::cos(pan);
    Frame sight = pose({}, rig.lag.x + pan, clamp(gaze, -radians(76), radians(72)), roll).compose(pose({}, 0, -offset));
    const float steep = smooth(.3f, .8f, std::abs(dot(sight.x, body.z)));
    const float distance = radius * ((drone ? 3.60f : 3.35f) + .16f * rig.rush + .6f * steep);
    flightBoom(rig, plane, city, sight, body.point(rotorCenter(size)), distance, begin, dt);
    // A wall can push the lens through the tail. Leave a little room on
    // release so the aircraft doesn't flicker at the edge of the obstruction.
    const bool inside = view == View::Chase && rig.camLength < radius * (rig.lens.hideCar && !begin ? 1.55f : 1.4f);
    rig.lens = loopLens(sight, {}, 0, offset, 60.f + 7.f * rig.rush, inside);
}

// Rough ground, the stall, the sound barrier and a crash. In free air the lens stays still: at speed even a small shake
// makes the plane jitter in the picture. It moves the lens and never turns it.
void buffet(Rig& rig, const Airfield::Pilot& pilot, View view, float dt) {
    const auto& plane = pilot.plane;
    if (pilot.wake.touch <= dt && pilot.wake.count > 1) rig.joltRate.z -= 2.f + 5.f * pilot.wake.force;
    if (pilot.wake.boom <= dt && pilot.wake.count > 1) {
        rig.joltRate -= plane.frame().x * 7.f;
        rig.rattle = 1;
    }
    if (pilot.impact == 1) rig.joltRate += (plane.frame().x * 24.f + Up * 14.f) * pilot.wake.force; // The lens keeps going for a moment.
    rig.rattle = damp(rig.rattle, 0, 3, dt);
    spring(rig.jolt.x, rig.joltRate.x, 0, 11, dt);
    spring(rig.jolt.y, rig.joltRate.y, 0, 11, dt);
    spring(rig.jolt.z, rig.joltRate.z, 0, 11, dt);
    rig.tremble = std::fmod(rig.tremble + dt, 10.f);
    const auto wave = [&](float hertz, float phase) { return std::sin(Tau * hertz * rig.tremble + phase); };
    const float rough = pilot.grounded ? .4f * smooth(5.f, 70.f, plane.speed) : 0.f;
    const float stir = std::min(1.6f, rough + (pilot.stall ? .9f : 0.f) + 1.3f * rig.rattle) + 5.f * pilot.wake.force * smooth(.35f, 1.f, pilot.impact);
    const Frame eye = pose({}, rig.lens.yaw, rig.lens.pitch, rig.lens.roll);
    // From behind, the lens stands farther off a big plane, which hides a shake of the same size.
    const float reach = view == View::Chase ? .035f * (.6f + .05f * rig.camLength) : view == View::Cockpit ? .007f : .02f;
    rig.lens.shift = rig.jolt * (view == View::Cockpit ? .12f : 1.f) +
                     (eye.y * (.55f * wave(9.1f, 0) + .30f * wave(14.3f, 1)) + eye.z * (.6f * wave(11.7f, 2) + .35f * wave(17.3f, 3))) * (reach * stir);
}

} // namespace

void Rig::lookAround(const Controls& input, float dt, View view, V2 rise, float yawLimit, float speed) {
    const bool chaseView = view == View::Chase;
    if (input.lookX != 0 || input.lookY != 0) {
        lookTimer = 0;
        const float yaw = orbit + radians(150) * input.lookX * dt;
        orbit = chaseView || yawLimit >= Pi ? wrapAngle(yaw) : clamp(yaw, -yawLimit, yawLimit);
        tilt = clamp(tilt + radians(90) * input.lookY * dt, rise.x, rise.y);
        return;
    }
    const float hold = chaseView && !input.pad ? 1.5f : .6f;
    const float end = hold + (chaseView ? .8f : .3f);
    if (view == View::Cockpit) {
        // At rest, hold for 2.5 s and ease back over .6 s. Advance the clock
        // faster as we pull away so the view stays continuous.
        const float parked = lookTimer < hold ? hold / 2.5f : .5f;
        dt *= lerp(parked, 1.f, smooth(.5f, 2.f, speed));
    }
    // Evaluate the remaining portion of the same smoothstep at any tick rate.
    const float before = smooth(end, hold, lookTimer);
    lookTimer = std::min(end, lookTimer + dt);
    const float fraction = before > 0 ? smooth(end, hold, lookTimer) / before : 0;
    orbit *= fraction;
    tilt *= fraction;
}

void Rig::followPlane(const Airfield::Flight& plane, const City& city, const Controls& controls,
                      Screen screen, View view, float dt, float previewAspect, const Airfield::Pilot* pilot) {
    dt = clamp(dt, 0.f, .05f);
    const bool begin = cut;
    cut = false;
    const bool garage = screen == Screen::Garage;
    const bool photo = screen == Screen::Photo;
    const Frame body = plane.frame();
    const auto& craft = skyport::airframe(plane.craft);
    const float radius = std::max(.5f * (craft.nose + craft.tail), craft.halfSpan);
    float low = 0;
    if (garage || photo) {
        if (begin) {
            orbit = followYaw = radians(garage ? 132.f : 32.f);
            tilt = height = radians(garage ? 13.f : 16.f);
            zoom = garage ? 1.f : 2.75f * radius;
            lens.fov = 45.f;
        }
        orbit = wrapAngle(orbit + radians(garage ? 105.f : 150.f) * controls.lookX * dt);
        tilt = clamp(tilt + radians(garage ? 62.f : 90.f) * controls.lookY * dt,
                     radians(garage ? 3.f : -75.f), radians(garage ? 40.f : 80.f));
        if (garage) {
            // One fixed track for the whole lineup. Even at full elevation the
            // camera stays below the trusses and inside the ring of work stands.
            followYaw = wrapAngle(followYaw + damp(0, wrapAngle(orbit - followYaw), 24, dt));
            height = damp(height, tilt, 24, dt);
            zoom = clamp(zoom + (controls.throttle - controls.brake) * dt, .72f, 1.6f);
            lens = frameHangar(plane.craft, body, followYaw, -height, zoom, previewAspect);
            return;
        }
        const float dolly = skyport::drone(plane.craft) ? 2.f * radius : 12.f;
        const float closest = skyport::rotorcraft(plane.craft) ? 1.55f * radius : radius + 1.f;
        zoom = clamp(zoom + dolly * (controls.brake - controls.throttle) * dt, closest, radius + 42.f);
        lens.fov = clamp(lens.fov + 30.f * controls.steer * dt, 25.f, 80.f);
    } else {
        if (screen != Screen::Drive && !begin) return;
        const bool rotor = skyport::rotorcraft(plane.craft);
        if (begin) orbit = tilt = lookTimer = 0;
        if (!controls.lookBack) {
            if (view == View::Cockpit && !skyport::drone(plane.craft)) {
                // Interpolate only the pilot's look inside the fixed-wing cockpit.
                if (!rotor) lag = {orbit, tilt, 0};
                lookAround(controls, dt, view, {-radians(75), radians(80)}, radians(145),
                           rotor ? len(plane.velocity) : std::abs(plane.speed));
            } else if (view == View::Chase) {
                lookAround(controls, dt, view, rotor ? V2{-radians(70), radians(85)} : V2{-radians(105), radians(70)});
            } else {
                // A drone's FPV camera has the same travel as its nose camera.
                const float limit = radians(rotor ? 40 : 35);
                lookAround(controls, dt, View::Nose, {-limit, limit});
            }
        }
        if (rotor) return followRotorcraft(*this, plane, city, controls, view, radius, begin, dt);
        const float speed = sat(plane.speed / std::max(1.f, craft.top));
        const float demand = .7f * speed + .3f * sat(plane.power);
        if (begin) {
            rushRate = heightRate = 0;
            rush = demand;
            height = plane.speed;
            jolt = joltRate = {};
            rattle = 0;
        }
        spring(rush, rushRate, demand, 6, dt);
        spring(height, heightRate, plane.speed, 3, dt); // Lags behind the speed by how hard the plane pushes or brakes.
        // The runway rushes past even at a fraction of a jet's top speed.
        const float above = plane.p.z - flightSurface(city, plane.p.xy());
        const float runwaySpeed = .75f * smooth(8.f, 40.f, plane.speed) + .25f * smooth(40.f, 140.f, plane.speed);
        low = smooth(110.f, 12.f, above) * runwaySpeed;
        if (!controls.lookBack && view != View::Chase) {
            // Reserve a separate widening for the afterburner, also at altitude.
            const float boost = pilot && plane.damage < 1 ? pilot->boost : 0.f;
            const float target = (view == View::Cockpit ? 64.f + 11.f * low : 60.f + 8.f * rush + 12.f * low) + 12.f * boost;
            const float fov = begin ? target : damp(lens.fov, target, 13.f, dt);
            if (view == View::Cockpit) {
                lens = loopLens(body, pilotEye(plane.craft), orbit, tilt, fov, true);
                return;
            }
            // The nose camera is stabilized toward the flight path.
            const float flying = smooth(.6f, 1.f, plane.speed / craft.rotate) * smooth(.4f, 0.f, plane.tilt);
            const V3 ahead = unit(lerp(body.x, unit(plane.velocity, body.x), flying * .7f), body.x);
            const V3 off = cross(body.x, ahead);
            Frame head = body;
            turnBody(head, unit(off) * std::atan2(len(off), dot(body.x, ahead)));
            const float level = .85f * smooth(.2f, .7f, len(head.x.xy()));
            turnBody(head, head.x * (-level * head.y.z));
            if (begin) {
                lag = frameAngles(head);
                lagRate = {};
            }
            Frame mount = pose({}, lag.x, lag.y, lag.z);
            const V3 axis = cross(mount.x, head.x);
            const V3 turn = unit(axis) * std::atan2(len(axis), dot(mount.x, head.x));
            V3 step{};
            spring(step.x, lagRate.x, std::atan2(dot(head.y, mount.z), dot(head.y, mount.y)), 7.f, dt);
            spring(step.y, lagRate.y, dot(turn, mount.y), 11.f, dt);
            spring(step.z, lagRate.z, dot(turn, mount.z), 11.f, dt);
            turnBody(mount, mount.x * step.x + mount.y * step.y + mount.z * step.z);
            lag = frameAngles(mount);
            const V3 start = body.point({0, 0, .4f * craft.height});
            mount.origin = start + body.x * clearLength(*this, city, start, body.x, craft.nose + .2f, plane.p.z, false, nullptr, true);
            lens = loopLens(mount, {}, orbit, tilt, fov, true);
            if (pilot) buffet(*this, *pilot, view, dt);
            return;
        }
    }

    const bool resetArm = begin || lens.hideCar || photo;
    // The lens swings after the nose and keeps to the horizon with a slight lean, so that the plane itself rolls in the
    // picture. In a steep climb or dive and over the top of a loop there is no horizon to keep to: it goes round with the plane.
    const auto leaned = [&](V3 ahead, V3 up) {
        const V3 right = unit(cross(Up, ahead), body.y);
        return wrapAngle(-.45f * body.y.z - std::atan2(dot(up, right), dot(up, cross(ahead, right))));
    };
    Frame mount = body;
    if (resetArm) {
        lagRate = {};
        if (!photo) turnBody(mount, body.x * (-leaned(body.x, body.z) * smooth(.2f, .7f, len(body.x.xy()))));
    } else {
        mount = pose({}, lag.x, lag.y, lag.z);
        const float looping = pilot ? smooth(.15f, -.15f, body.z.z) * smooth(.15f, .5f, std::abs(pilot->stick.y)) : 0.f;
        const V3 axis = cross(mount.x, body.x);
        const V3 turn = unit(axis) * std::atan2(len(axis), dot(mount.x, body.x));
        V3 step{};
        spring(step.x, lagRate.x, -leaned(mount.x, mount.z) * smooth(.2f, .7f, len(mount.x.xy())) * (1 - looping), 4, dt);
        spring(step.y, lagRate.y, dot(turn, mount.y), 15, dt);
        spring(step.z, lagRate.z, dot(turn, mount.z), 15, dt);
        turnBody(mount, mount.x * step.x + mount.y * step.y + mount.z * step.z);
    }
    lag = frameAngles(mount);
    const bool rear = !photo && controls.lookBack;
    const float pan = rear ? Pi : orbit;
    // Far enough to see the whole plane roll and loop. A burst of power leaves the lens behind and the brakes bring it up.
    const float distance = photo ? zoom : 16.f + 2.8f * radius + 2.f * rush + clamp(.16f * (plane.speed - height), -3.f, 6.f);
    const V3 pivot = body.point(skyport::rotorcraft(plane.craft) ? rotorCenter(craft)
                                                               : V3{.5f * (craft.nose - craft.tail), 0, .42f * craft.height});
    // Come down toward the runway as speed builds, keeping more height with the gear down.
    float rise = radians(17.f + 2.f * plane.stow - 8.f * low * lerp(.6f, 1.f, plane.stow));
    // Behind a big plane the lens stays low enough to follow it out through the hangar door, and climbs once it is clear.
    const V3 bay = pivot - skyport::ShowFloor;
    const float near = smooth(60.f, 0.f, std::max(bay.y - distance, -bay.y) - bayMouth) * smooth(40.f, 0.f, std::abs(bay.x) - skyport::Hangars[2].half.x) *
                       smooth(30.f, 14.f, bay.z);
    rise = lerp(rise, clamp(std::atan2(18.f - bay.z, distance), 0.f, rise), near);
    // A long, tall tail can fill the entire view against the back wall.
    // Look past its shoulder and ease back in line before reaching the door.
    const float shoulder = photo || rear ? 0.f : near * smooth(12.f, 19.f, craft.height) *
        smooth(bayMouth, 0.f, bay.y) * smooth(radians(45), 0.f, std::abs(pan));
    rise = lerp(rise, radians(14.f), shoulder);
    const float elevation = photo ? tilt : rise + (rear ? 0.f : tilt);
    Frame sight = mount.compose(pose({}, pan - radians(14.f) * shoulder, -elevation));

    flightBoom(*this, plane, city, sight, pivot, distance, resetArm, dt);
    // Leave the aircraft below center with room to see ahead over its nose.
    // Speed opens the view, and most of all close to the ground.
    if (!photo) {
        const float fov = 50.f + 10.f * rush + 15.f * low + 12.f * shoulder;
        lens.fov = resetArm ? fov : damp(lens.fov, fov, 5, dt);
    }
    lens = loopLens(sight, {}, 0, photo ? 0.f : radians(7.f), lens.fov);
    if (pilot && !photo) buffet(*this, *pilot, view, dt);
}

void Rig::followFall(const Vehicle& v,bool begin,bool switchView,float dt) {
    // Clear the 31 cm coping and the fender bands projecting 49 cm out
    // from the wall, including the full lens probe on oblique crossings.
    // A lake has no wall around it.
    const float level=v.splashOrigin.z;
    auto openWater=[level](V2 p) {
        constexpr float margin=.49f+probeRadius+contactGap;
        if (level>0) return true;
        return waterAt(p) && waterAt(p+V2{margin,margin}) && waterAt(p+V2{margin,-margin})
            && waterAt(p+V2{-margin,margin}) && waterAt(p-V2{margin,margin});
    };
    const Spec& s=spec(v.model);
    const float focus=std::max(level+.14f,v.p.z+s.height*.45f);
    cut=begin && (switchView || lens.hideCar);
    if (begin) {
        const V2 velocity=v.velocity.xy();
        // A late tip can leave the whole cabin below the coping before the
        // fall starts. Cut straight to the crane shot in that case.
        const bool tipped=focus<Shelf-.25f && (cut || !openWater(lens.p.xy()));
        cut=cut || tipped;
        if (cut) {
            const V2 travel=unit(velocity,dir(v.yaw));
            if (tipped)
                lens={V3{v.p.xy()-travel*.4f,Shelf+4.5f},heading(travel),-radians(84.f),0,60};
            else
                lens={v.p+V3{-travel*5.4f,2.65f},heading(travel),-radians(17.f),0,60};
        }
        // The chase lens still belongs to the preceding integration step.
        const V2 origin=cut ? v.p.xy() : v.p.xy()-velocity*dt;
        lag={lens.p.xy()-origin,lens.p.z};
        // Plan once along the incoming bearing. Only shorten the boom if
        // it would still be over concrete half a second into the fall.
        const V2 ahead=v.p.xy()+velocity*.5f;
        camLength=tipped ? 1.f : 1.18f;
        if (!tipped && !openWater(ahead+lag.xy()*camLength)) {
            float far=camLength;
            camLength=.07f;
            for (int i=0;i<8;++i) {
                const float mid=.5f*(camLength+far);
                if (openWater(ahead+lag.xy()*mid)) camLength=mid;
                else far=mid;
            }
        }
        lookTimer=heightRate=0;
        height=lens.p.z;
        followYaw=lens.yaw;
        tilt=lens.pitch-std::atan2(focus-height,len(lag.xy()));
    }
    lookTimer+=dt;
    const float crane=1.f-smooth(.07f,1.f,camLength);
    const float progress=smooth(0,lerp(.74f,.6f,crane),lookTimer);
    const V2 arm=lag.xy()*lerp(1.f,camLength,progress);
    const V2 at=v.p.xy()+arm;
    // Trade horizontal reach for height, then ease down only when the
    // whole probe clears the edge. Retain room to frame a full roof.
    const float lift=2.5f*crane;
    const float floor=level+std::max(3.35f,s.length+.6f-len(lag.xy())*camLength-lift);
    const bool clear=openWater(at);
    const float goal=clear ? std::max(floor,v.p.z+2.5f) : lag.z;
    spring(height,heightRate,goal,6.f,dt);
    // A grazing path can meet a second face of the quay.
    constexpr float lip=Shelf+.145f+probeRadius+contactGap;
    lens.p={at,std::max(clear ? level : lip,height+lift*smooth(0,.45f,lookTimer))};
    lens.pitch=std::max(-radians(88.f),std::atan2(focus-lens.p.z,len(arm))+tilt*smooth(.26f,0,lookTimer));
    lens.yaw=followYaw;
    lens.fov=damp(lens.fov,59.f,3.f,dt);
}

void Rig::followWreck(const Vehicle& v,const City& city,std::span<const V3> ahead,std::span<const Footprint> things,bool begin,float dt) {
    const Spec& s=spec(v.model);
    V3 focus=v.body().point({0,0,.45f*s.height});
    float wide=0;
    if (v.rider.off()) { // Both, for as long as they stay together. Then only the motorcycle.
        const float apart=len(v.rider.at[0]-v.body().origin),both=smooth(9,4,apart);
        focus=lerp(focus,v.rider.at[0],.5f*both);
        wide=.5f*apart*both;
    }
    if (v.overboard) focus.z=std::max(focus.z,v.splashOrigin.z+.2f);
    const float far=1.15f*s.length+2.6f+wide;
    const auto toward=[](float yaw,float rise) {return V3{dir(yaw)*std::cos(rise),std::sin(rise)};};
    const auto reach=[&](V3 at,float yaw,float rise) {return clearLength(*this,city,at,toward(yaw,rise),far,v.p.z,true);};
    // Poles, signs, gates and other vehicles do not hold the lens, but it should not look at them.
    std::vector<Footprint> stand(things.begin(),things.end());
    nearbyCells(city,focus,[&](const Cell& cell) {
        for (const Footprint& f:cell.fixtures) if (f.height>.6f && !fell(f) && len2(f.base-focus)<30.f*30.f) stand.push_back(f);
    });
    // The share of the picture that something close to the lens takes. In front of the vehicle it counts in full.
    const auto spoilt=[&](V3 at,float yaw,float rise,float length) {
        const V3 out=toward(yaw,rise),eye=at+out*length,side{right(-out.xy()),0};
        float sum=0;
        for (const float off:{-.66f,-.44f,-.22f,0.f,.22f,.44f,.66f}) {
            const bool middle=std::abs(off)<.3f;
            const float whole=middle ? length-.55f*s.length : .6f*length;
            float clear=whole;
            const V3 ray=unit(side*off-out);
            for (const Footprint& f:stand) sweep(f,eye,ray,clear,false,0,.05f);
            if (clear<whole) sum+=middle ? 1.f/3 : .6f/4;
        }
        return sum;
    };
    // What is wrong with a view on the way ahead, from 0 to 2. What comes soon counts more.
    const auto flaw=[&](float yaw,float rise) {
        float sum=0,weight=0;
        for (std::size_t i=0;i<ahead.size();++i) {
            const float share=1/(1+.5f*float(i)),free=reach(ahead[i],yaw,rise);
            sum+=share*(1-free/far+spoilt(ahead[i],yaw,rise,free));
            weight+=share;
        }
        return sum/weight;
    };
    if (begin) {
        // Ahead of it and to one side. Beside a wall or below a deck the next best place that is free.
        const float course=len2(v.velocity.xy())>4 ? heading(v.velocity.xy()) : v.yaw;
        float least=99;
        int rank=0;
        for (const float rise:{.24f,.75f}) for (const float turn:{.7f,1.15f,1.7f,2.4f}) {
            for (const float to:{1.f,-1.f}) {
                const float cost=flaw(course+to*turn,rise)+.02f*float(rank);
                if (cost>=least-1.e-4f) continue;
                least=cost;
                followYaw=orbit=course+to*turn;
                tilt=rise;
                side=to;
            }
            ++rank;
        }
        yawRate=lookTimer=0;
        camLength=reach(focus,followYaw,tilt);
        // With no room beside it, say below a deck, the lens stays where it was and turns after the car.
        if (camLength<2.4f) camLength=0;
        lens.roll=0;
        lens.hideCar=false;
        lens.shift={};
    }
    if (camLength<=0) {
        const V3 look=focus-lens.p;
        lens.yaw=heading(look.xy());
        lens.pitch=std::atan2(look.z,len(look.xy()));
        cut=false;
        return;
    }
    // Go round what comes into the picture before it does. Looking takes time, so only thirty times a second.
    if ((lookTimer-=dt)<=0) {
        lookTimer=1/30.f;
        if (float least=flaw(orbit,tilt)-.1f; least>0) {
            const float from=orbit;
            for (int i=1;i<=6;++i) for (const float to:{side,-side}) {
                const float yaw=from+to*.25f*float(i),cost=flaw(yaw,tilt)+.05f*float(i);
                if (cost<least) {least=cost;orbit=yaw;}
            }
        }
    }
    orbit+=side*.10f*dt; // A slow drift keeps the picture alive.
    spring(followYaw,yawRate,orbit,5,dt);
    const float free=reach(focus,followYaw,tilt);
    camLength=std::max(.3f,std::min(free,camLength+3.f*dt));
    const V3 out=toward(followYaw,tilt);
    lens={focus+out*camLength,heading(-out.xy()),-tilt,0,50};
    if (v.overboard) lens.p.z=std::max(lens.p.z,v.splashOrigin.z+1.2f);
    cut=false;
}

void Rig::update(const Vehicle& v, const City& city, const Controls& controls, Screen screen, View view, float dt) {
    dt = clamp(dt, 0.f, .05f);
    shock = v.crashAge <= dt && v.crashSpeed > 3.f ? 5.f : std::max(0.f, shock - dt);
    if (cut) {
        yawRate = heightRate = orbit = tilt = lookTimer = 0;
        lag = lagRate = {};
        postShift = {};
    }
    // Every gear under full power throws the car ahead of the lens.
    if (!cut && (view == View::Chase || controls.lookBack) && v.gear > gear && gear > 0 && v.accelDemand > .8f) pullRate += 1.3f;
    gear = v.gear;
    spring(rush, rushRate, v.burn, v.burn > rush ? 8.f : 4.f, dt);
    if (screen == Screen::Garage || screen == Screen::Photo) {
        showcase(*this, v, city, controls, screen == Screen::Photo, dt);
    } else if (screen == Screen::Drive || cut) {
        if (!controls.lookBack) {
            if (view == View::Cockpit) {
                const bool bike = spec(v.model).bike;
                lookAround(controls, dt, view, bike ? V2{-radians(62), radians(65)} : V2{-radians(60), radians(55)},
                           radians(bike ? 135 : 125), v.groundSpeed());
            } else lookAround(controls, dt, view);
        }
        const Frame shown = pose(lens.p, lens.yaw, lens.pitch, lens.roll);
        const V3 car = v.body().origin;
        const bool fresh = cut;
        if (controls.lookBack || view == View::Chase) chase(*this, v, city, dt, controls.lookBack);
        else if (view == View::Cockpit) cockpit(*this, v, city, dt);
        else bumper(*this, v, city, dt);
        // Onto a wall and off it again the view rolls over instead of jumping.
        Frame now = pose(lens.p, lens.yaw, lens.pitch, lens.roll);
        if (fresh) ease = 0;
        else if (looped != v.onLoop()) {
            ease = 1;
            easeTurn = rotationBetween(now, shown);
            easeMove = shown.origin - easeCar - (lens.p - car);
        }
        looped = v.onLoop();
        easeCar = car;
        if (ease > 0) {
            ease = std::max(0.f, ease - dt / .7f);
            const float left = smooth(0, 1, ease);
            turnBody(now, easeTurn * left);
            const V3 angles = frameAngles(now);
            lens.p += easeMove * left;
            lens.yaw = angles.x;
            lens.pitch = angles.y;
            lens.roll = angles.z;
        }
        shake(*this, v, city, view, controls.lookBack, dt);
    }
    cut = false;
}

} // namespace night

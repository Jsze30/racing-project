#include "NSMesh.h"

namespace night {
namespace {

// Spill decodes the sRGB tint once. Only the linear radiance in UV2 fades.
// Two rings put a soft shoulder on each wisp, with zero light at the rim.
void wisp(Geo g, V3 center, V3 across, V3 rise, RGB tintColor, float glow) {
    if (glow < .001f) return;
    constexpr float d = .70710678f;
    constexpr V2 rim[] = {{1,0},{d,d},{0,1},{-d,d},{-1,0},{-d,-d},{0,-1},{d,-d}};
    const V3 normal = unit(cross(across,rise));
    auto vertex = [&](V2 uv, float weight) {
        return g.vertex(center + across*uv.x + rise*uv.y, normal,
                        V2{.5f,.5f} + .5f*uv, {tintColor,.5f,0,glow*weight,Surface::Spill});
    };
    const auto hub = vertex({},1);
    for (V2 p : rim) {
        vertex(.55f*p,.27f);
        vertex(p,0);
    }
    for (unsigned i = 0; i < 8; ++i) {
        const auto a = hub + 1 + 2*i, b = hub + 1 + 2*((i+1)%8);
        g.face(hub,a,b);
        g.face(a,a+1,b+1);
        g.face(a,b+1,b);
    }
}

float cycle(double turns) {
    return float(turns - std::floor(turns));
}

// Keep a bright center with zero energy at both ends and along both edges.
// A drop narrower than a pixel still covers a sample as the camera moves.
void streak(Geo g, V3 center, V3 ray, V3 velocity, float depth, float glow) {
    const V3 normal = -unit(ray);
    const V3 side = cross(normal,velocity);
    const float speed = len(side);
    if (speed < .5f) return;
    const V3 across = side*(.0021f*depth/speed);
    const V3 along = velocity*std::min(.009f,.034f*depth/speed);
    // Spread the same light over a longer trace at speed.
    glow *= smooth(.5f,2.f,speed)*std::sqrt(9.f/std::max(9.f,speed));
    auto vertex = [&](V3 p, float weight) {
        return g.vertex(center+p,normal,{}, {0xc8e1f5,.5f,0,glow*weight,Surface::Spill});
    };
    const auto hub = vertex({},1);
    vertex(along,0);
    vertex(across,0);
    vertex(-along,0);
    vertex(-across,0);
    for (unsigned i = 0; i < 4; ++i)
        g.face(hub,hub+1+i,hub+1+(i+1)%4);
}

// Spans belong to their midpoint cell. Collect only nearby roofs once per
// frame, so a street under a viaduct needs no road queries per raindrop.
int rainCover(const City& city, V3 eye, std::span<Span> roofs) {
    constexpr float reach = 36;
    int count = 0;
    for (int y = cellCoord(eye.y-reach); y <= cellCoord(eye.y+reach); ++y) {
        for (int x = cellCoord(eye.x-reach); x <= cellCoord(eye.x+reach); ++x) {
            const auto cell = city.cells.find(cellKey(x,y));
            if (cell == city.cells.end()) continue;
            for (Span span : cell->second.spans) {
                const Road& road = city.roads[span.road];
                if (road.deck == Deck::Ground || road.deck == Deck::Cutting) continue;
                const int i = span.segment;
                const V3 mid = .5f*(road.path[i]+road.path[i+1]);
                if (len2((mid-eye).xy()) > reach*reach) continue;
                if (std::size_t(count) == roofs.size()) return count;
                roofs[count++] = span;
            }
        }
    }
    return count;
}

bool sheltered(const City& city, std::span<const Span> roofs, V3 p, float margin, float rise) {
    if (city.garage.road >= 0 && len2((p-city.garage.p).xy()) < 21*21) {
        // The inspection shed and the shorter canopy behind the launch bay.
        const V2 apron = rotate((p-city.garage.p).xy(),-city.garage.yaw);
        const float z = p.z-city.garage.p.z;
        if (z <= 7.3f+rise && std::abs(apron.x) <= 6.72f+margin &&
            std::abs(apron.y-2.9f) <= 7.65f+margin) return true;
        if (z <= 6.5f+rise && std::abs(apron.x+13.1f) <= 4.7f+margin &&
            std::abs(apron.y) <= 4.75f+margin) return true;
    }
    for (Span span : roofs) {
        const Road& road = city.roads[span.road];
        const V3 a = road.path[span.segment], d = road.path[span.segment+1]-a;
        const bool tunnel = road.deck == Deck::Tunnel;
        const V2 delta = p.xy()-a.xy();
        const float run2 = len2(d.xy());
        const float t = dot(delta,d.xy())/std::max(.0001f,run2);
        const float edge = std::max(-t,t-1);
        const float end = margin + (tunnel ? 1.2f : .35f);
        if (edge > 0 && edge*edge*run2 > end*end) continue;
        const float top = a.z+d.z*sat(t)+(tunnel ? 7.f : .5f);
        if (p.z > top+rise) continue;
        const float width = road.halfWidth+1.f+margin;
        const float lateral = cross(delta,d.xy());
        if (lateral*lateral <= width*width*run2) return true;
    }
    return false;
}

float exposureToRain(const City& city, const Hit& hit) {
    if (!hit.valid() || hit.distance > hit.halfWidth) return 0;
    return city.rainExposure(city.roads[hit.road], hit.s);
}

V2 contactGrade(const Hit& hit) {
    const V2 axis = unit(hit.tangent.xy());
    return axis*(hit.tangent.z/std::max(.01f,len(hit.tangent.xy()))) - right(axis)*std::tan(hit.bank);
}

RGB sprayColor(bool braking) {
    return braking ? 0xffb2aa : 0xb8d7f5;
}

void tireSmoke(Geo g, V3 contact, V3 trail, V3 across, V3 outward, double time, int count, int i, float heat) {
    // A short wake follows the patch without storing particles between
    // frames. Keep the front wisps low as they pass the cockpit.
    const float height = i < 2 ? .23f : .48f;
    for (int j = 0; j < count; ++j) {
        const float age = cycle(time*2.6 + float(j)/count + .37f*i);
        const float curl = std::sin(5*age + j*2.4f + i);
        const float lift = .065f + height*age*(1.25f-.25f*age);
        const V3 drift = outward*(.06f+.54f*age) + across*(.21f*age*curl);
        const V3 center = contact + trail*age + drift + Up*lift;
        // Cross the wisps so the plume has depth from the side and behind.
        const V3 width = across*(.19f+.43f*age) + trail*((j%2 ? 1.f : -1.f)*(.09f+.08f*age));
        const V3 rise = Up*lift + trail*(.09f+.06f*age) + across*(.12f*curl);
        const float fade = smooth(0,.15f,age)*smooth(1,.29f,age);
        wisp(g,center,width,rise,0xd5d9df,heat*fade*(.72f/count));
    }
}

void tireMist(Geo g, const City& city, const Vehicle& v, double time, int count, float wet) {
    if (v.parking) return;
    const float speed = v.speed();
    const Spec& s = spec(v.model);
    const V2 forward = dir(v.yaw), lateral = right(forward);
    const float force = smooth(6,28,speed);
    for (int i = 0; i < 4; i += s.bike ? 2 : 1) {
        const Wheel& w = v.wheels[i];
        if (!w.contact) continue;
        const bool front = i < 2;
        const bool spray = !front && wet > 0 && force > 0;
        // Require both breakaway and appreciable sliding speed. High road
        // speed alone can produce several m/s of slip under normal power.
        const float scrub = std::max(std::abs(w.slip)/s.slipRatio,
                                     std::abs(w.slide)/(front ? s.frontSlip : s.rearSlip));
        float heat = smooth(1.9f,3.8f,scrub);
        if (!spray && !heat) continue;
        const float side = s.bike ? 0.f : (i%2 ? 1.f : -1.f);
        const float offset = s.bike ? (front ? .06f : .09f)*std::sin(v.roll) : .5f*side*s.track;
        const V2 arm = lateral*offset + forward*((front ? .5f : -.5f)*s.wheelbase);
        const Hit hit = city.sample(v.p + V3{arm,0},v.road);
        if (!hit.valid() || hit.distance > hit.halfWidth) continue;
        const float moisture = wet*city.rainExposure(city.roads[hit.road],hit.s);

        // Follow the contact plane through banking and braking. The wake
        // trails the axle's actual velocity, including yaw and lateral slip.
        const V2 grade = contactGrade(hit);
        auto onRoad = [&](V2 p) { return V3{p,dot(grade,p)}; };
        const V2 velocity = v.velocity.xy()+right(arm)*v.yawRate;
        const V3 across = onRoad(lateral);
        const V3 contact{v.p.xy()+arm,hit.groundZ};
        heat *= smooth(.48f,0,moisture);
        if (heat > 0 && w.load > 0 && std::abs(hit.groundZ-v.p.z) < 1.f) {
            const V2 axis = dir(v.yaw+w.steer);
            const float tread = w.omega*(front ? s.frontRadius : s.rearRadius);
            const float sliding = len(velocity-axis*tread);
            const float load = sat(w.load*(s.bike ? 2.f : 4.f)/(s.mass*Gravity));
            heat *= smooth(4,16,sliding)*load*(2.f-load);
            if (heat > .012f) {
                // Spinning tread carries smoke rearward even at a standstill.
                const V2 wake = -velocity*.19f - axis*clamp(.085f*tread,-1.6f,1.6f);
                const V3 trail = onRoad(wake*(3.8f/std::max(3.8f,len(wake))));
                const V3 span = onRoad(right(unit(-wake,forward)));
                tireSmoke(g,contact,trail,span,across*side,time,count,i,heat);
            }
        }
        if (!spray || !moisture) continue;
        const V3 back = onRoad(-unit(velocity,forward));
        const float reach = std::min(3.3f,.14f*speed);
        const float energy = moisture * force * (.56f/count);
        for (int j = 0; j < count; ++j) {
            const float age = cycle(time*5 + float(j)/count + .37f*i);
            const float curl = std::sin(5*age + j*2.4f + i);
            const float run = .15f + age*reach;
            const float drift = side*(.07f+.16f*run) + .12f*age*curl;
            const float lift = .04f + (.10f+.12f*force)*age*(1.6f-age);
            const V3 center = contact + back*run + across*drift + Up*lift;
            const float width = (s.bike ? .10f : .15f) + .31f*age;
            const V3 rise = Up*lift + back*(.16f+.51f*age) + across*(.08f*curl);
            const float fade = smooth(0,.18f,age)*smooth(1,.43f,age);
            wisp(g,center,across*width,rise,sprayColor(v.braking),energy*fade);
        }
    }
}

// Use the midblock storm grates cut into the curb by roadCurb. A grate
// occupies the middle of its paving span, even on the shorter end spans.
float litGrate(const Road& road, Span span) {
    const float a = road.arc[span.segment], b = road.arc[span.segment+1];
    if (a < 30 || b > road.length()-34 || b-a < 1.6f) return 0;
    const float s = .5f*(a+b);
    for (float side : {-1.f,1.f}) {
        const float phase = side < 0 ? 21.f : 8.f;
        if (phase + 38*std::ceil((a-phase)/38) >= b) continue;

        // Ground lamps alternate every 24 m on local streets and are
        // paired on avenues. Keep steam in the nearest pool of light.
        const int gaps = int(std::floor((road.length()-38)/24));
        const float first = .5f*(road.length()-24*gaps);
        const int k = int(std::round((s-first)/24));
        if (std::abs(s-first-24*k) > 9) continue;
        const float lampSide = (k+mixBits(span.road))%2 == 0 ? 1.f : -1.f;
        if (road.kind == Street::Avenue || side == lampSide) return side;
    }
    return 0;
}

void plume(Geo g, V3 base, V3 focus, double time, int count, float fade) {
    const Zone zone = zoneAt(base.xy());
    const bool market = zone == Zone::Lantern;
    const RGB color = market ? 0xffc69d : zone == Zone::Kiln ? 0xffd69b : 0xb4d9ec;
    const auto x = std::uint32_t(std::lround(base.x*4));
    const auto y = std::uint32_t(std::lround(base.y*4));
    Rng rng{mixBits(x ^ (y*0x9e3779b9u))};
    const float phase = rng.range(0,Tau);
    const float pulse = std::sin(phase + Tau*cycle(time*rng.range(.055f,.105f)));
    const float energy = fade*smooth(market ? -.8f : -.26f,.74f,pulse);
    if (energy < .01f) return;

    // Warm air rises fastest at the drain. As it cools the harbor breeze
    // carries it inland, with the same wind direction on both sidewalks.
    const V3 across{right(unit((base-focus).xy())),0};
    const float height = rng.range(.84f,1.38f);
    const float wind = .37f + .13f*std::sin(Tau*cycle(time*.14));
    const float turns = cycle(time*rng.range(.36f,.54f) + phase);
    // Keep a narrow jet rooted in the grate between successive eddies.
    const float sway = .045f*std::sin(Tau*turns);
    wisp(g,base+Up*.12f,across*.18f,Up*.32f+across*sway,color,.13f*energy);
    const int eddies = count-1;
    for (int j = 0; j < eddies; ++j) {
        const float age = cycle(turns + float(j)/eddies);
        const float curl = std::sin(phase + 6*age + 2.4f*j);
        const float rise = height*age*(1.5f-.5f*age);
        const V3 drift{(.21f+.16f*curl)*age,-wind*age*age,0};
        const V3 center = base + drift + Up*(rise+.035f);
        const float width = (.14f + .50f*age)*(1+.18f*curl);
        const V3 stretch = Up*(.26f+.32f*age) + drift*.38f;
        const float weight = smooth(0,.16f,age)*smooth(1,.24f,age);
        wisp(g,center,across*width,stretch,color,energy*weight*(.85f/eddies));
    }
}

void curbSteam(Geo g, const City& city, V3 focus, double time, bool high) {
    const int limit = high ? 6 : 2;
    const float range = high ? 78.f : 48.f;
    // One spare distance lets a source fade before it loses its slot.
    std::array<std::pair<float,V3>,7> nearest;
    nearest.fill({range,{}});
    const float reach = range + 12;
    for (int y = cellCoord(focus.y-reach); y <= cellCoord(focus.y+reach); ++y) {
        for (int x = cellCoord(focus.x-reach); x <= cellCoord(focus.x+reach); ++x) {
            const auto cell = city.cells.find(cellKey(x,y));
            if (cell == city.cells.end()) continue;
            for (Span span : cell->second.spans) {
                const Road& road = city.roads[span.road];
                if (road.deck != Deck::Ground || road.oneWay || span.road == city.garage.road ||
                    (road.kind != Street::Local && road.kind != Street::Avenue)) continue;
                const int i = span.segment;
                const V3 mid = .5f*(road.path[i]+road.path[i+1]);
                if (len2(mid-focus) > reach*reach || std::abs(mid.z-focus.z) > 4) continue;
                const float side = litGrate(road,span);
                if (!side) continue;
                const float s = .5f*(road.arc[i]+road.arc[i+1]);
                const V2 outward = side*right(unit(road.tangent(s).xy()));
                const V3 base = road.surface(s,side*road.halfWidth) + V3{outward*.175f,-.01f};
                const float distance = len(base-focus);
                int slot = limit;
                if (distance >= nearest[slot].first) continue;
                while (slot > 0 && distance < nearest[slot-1].first) {
                    nearest[slot] = nearest[slot-1];
                    --slot;
                }
                nearest[slot] = {distance,base};
            }
        }
    }
    const float far = nearest[limit].first;
    for (int i = 0; i < limit; ++i) {
        const auto& [distance,base] = nearest[i];
        const float fade = smooth(3,6,distance)*smooth(far,far-14,distance);
        if (fade > 0) plume(g,base,focus,time,high ? 8 : 4,fade);
    }
}

} // namespace

void rainfall(Mesh& out, const City& city, const Vehicle& player, const Frame& eye,
              double time, int detail, float rain, float daylight) {
    if (rain <= 0) return;
    if (std::size_t(player.road) < city.roads.size()) {
        const Road& road = city.roads[player.road];
        // Keep the exterior visible through either portal.
        if (road.deck == Deck::Tunnel && !road.path.empty() &&
            len2(eye.origin-road.path.front()) > 24*24 && len2(eye.origin-road.path.back()) > 24*24) return;
    }
    std::array<Span,96> spans;
    const int count = rainCover(city,eye.origin,spans);
    const auto roofs = std::span(spans).first(count);
    const Spec& vehicle = spec(player.model);
    const Frame body = player.body();
    // Integrate the gust so position and shutter direction agree even when
    // time is paused or replayed. Keep wind in harbor coordinates.
    const double gust = time*.63;
    const V3 wind{.74f,-1.64f-.56f*float(std::sin(gust)),0};
    const double driftY = -1.64*time + (.56/.63)*std::cos(gust);
    const float light = lerp(.18f,.48f,daylight)*std::sqrt(rain);
    const int samples = detail == 0 ? 2048 : 896;
    int budget = detail == 0 ? 480 : 208;
    for (int i = 0; i < samples && budget > 0; ++i) {
        Rng rng{mixBits(i+0x5e41ab39u)};
        const float strength = smooth(0,.14f,rain-.86f*rng.value());
        if (!strength) continue;
        const float fall = rng.range(5.2f,9.1f);
        // Two periodic volumes put more samples near the lens. The camera
        // selects the nearest copy, never the seed or the trajectory.
        const float radius = i%4 ? 11.f : 5.5f;
        const V3 lead = eye.x*(radius*.6f);
        const V3 focus = eye.origin+lead;
        auto wrap = [&](double position) {
            return radius*(2*cycle(position/(2*radius)+rng.value())-1);
        };
        const V3 offset{wrap(.74*time-focus.x),wrap(driftY-focus.y),wrap(-fall*time-focus.z)};
        const float r2 = len2(offset)/(radius*radius);
        if (r2 >= 1) continue;
        const V3 ray = lead+offset;
        const float depth = dot(ray,eye.x);
        if (depth <= 1.2f || std::abs(dot(ray,eye.z)) > .9f*depth ||
            std::abs(dot(ray,eye.y)) > 2.3f*depth) continue;
        const V3 p = eye.origin+ray;
        // Leave room for downhill grades without tipping the rain cutoff
        // with a leaning bike. The depth buffer handles the pavement itself.
        if (p.z < player.p.z-2.5f) continue;
        const V3 velocity = wind-Up*fall-player.velocity;
        const float margin = .009f*len(velocity)+.04f;
        const V3 local = p-body.origin;
        if (!vehicle.bike && dot(local,body.z) <= vehicle.height+margin &&
            std::abs(dot(local,body.x)) <= .5f*vehicle.length+margin &&
            std::abs(dot(local,body.y)) <= .5f*vehicle.width+margin) continue;
        if (sheltered(city,roofs,p,margin,.009f*std::abs(velocity.z)+.04f)) continue;
        const float fade = smooth(1,.36f,r2)*smooth(1.2f,3.5f,depth);
        const float glow = light*strength*fade*rng.range(.32f,1.25f);
        if (glow < .003f) continue;
        streak({out},p,ray,velocity,depth,glow);
        --budget;
    }
}

void trafficSpray(Mesh& out, const City& city, const TrafficCar& car, const Frame& frame, V3 eye, float fade, float wet) {
    fade *= wet;
    if (fade <= 0 || car.speed <= 6 || car.hold < 0 || std::size_t(car.road) >= city.roads.size()) return;
    const Road& road = city.roads[car.road];
    // A car keeps the incoming road ID across a portal connector.
    // Let the rear contact decide when it has emerged from the bore.
    if (car.node < 0 && road.deck == Deck::Tunnel) return;
    const float force = smooth(6,21,car.speed);
    const RGB color = sprayColor(car.braking);
    const auto wheels = trafficWheelFrames(car,{});
    const V2 forward = unit(frame.x.xy());
    const float direction = car.forward ? 1.f : -1.f;
    const float station = car.s + direction*wheels[0].origin.x;
    // Rear mounts precede the fronts on each side. Strip the local tire radius
    // before sampling so pitch under braking cannot lift the spray off the road.
    for (int i : {0,2}) {
        const V3 wheel = frame.point({wheels[i].origin.xy(),0});
        const Hit hit = city.sample(wheel,car.road);
        float ground = hit.groundZ;
        // A turnout can have a nearer centerline even where its pavement
        // was cut away. Stay on the through lane until the connector.
        if (car.node < 0 && hit.valid() && hit.road != car.road && city.branch(city.roads[hit.road]) &&
            station >= 0 && station <= road.length())
            ground = road.surface(station,direction*(road.laneOffset(car.lane)+wheels[i].origin.y)).z;
        const float exposure = exposureToRain(city,hit)*smooth(.14f,.04f,std::abs(wheel.z-ground));
        if (!exposure) continue;
        const V2 grade = contactGrade(hit);
        const V2 side = right(forward)*(i == 0 ? -1.f : 1.f);
        const V3 across{side,dot(grade,side)}, back{-forward,-dot(grade,forward)};
        const V3 contact{wheel.xy(),ground};
        const float flutter = std::sin(Tau*cycle(car.travelMeters/5 + .37*i + .61*car.id));
        const V3 trail = back + across*(.19f+.03f*flutter);
        const V3 root = contact + trail*.68f + Up*.105f;
        const V3 tail = contact + trail*(1.1f+.55f*force+.07f*flutter) + Up*(.14f+.04f*force);
        const float energy = exposure*fade*force*smooth(2.8f,4.3f,len((tail-eye).xy()));
        // Two overlapping fans per tire. Tilt the second across the track
        // so a passing car and a car seen from behind both catch the light.
        wisp({out},root,trail*.55f+Up*.05f,Up*.08f+across*.10f,color,.12f*energy);
        wisp({out},tail,trail*(.64f+.22f*force)+Up*.09f,Up*.105f-across*.26f,color,.08f*energy);
    }
}

void roadMist(Mesh& out, const City& city, const Vehicle& player, double time, int detail, float wet) {
    if (std::size_t(player.road) >= city.roads.size()) return;
    // 24 triangles per wisp, up to four smoking tires, two spray fans
    // and six drains on High or two on Core. Tunnel pavement stays dry.
    tireMist({out},city,player,time,detail == 0 ? 8 : 4,wet);
    if (city.roads[player.road].deck != Deck::Tunnel)
        curbSteam({out},city,player.p,time,detail == 0);
}

} // namespace night

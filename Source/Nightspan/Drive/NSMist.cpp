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

float exposureToRain(const City& city, const Hit& hit) {
    if (!hit.valid() || hit.distance > hit.halfWidth) return 0;
    const Road& road = city.roads[hit.road];
    if (road.deck == Deck::Tunnel) return 0;
    const float edge = std::min(hit.s,road.length()-hit.s);
    if (edge < 10) {
        const int node = hit.s < road.length()*.5f ? road.a : road.b;
        if (node >= 0)
            for (int id : city.nodes[node].roads)
                if (city.roads[id].deck == Deck::Tunnel) return smooth(4,10,edge);
    }
    return 1;
}

V2 contactGrade(const Hit& hit) {
    const V2 axis = unit(hit.tangent.xy());
    return axis*(hit.tangent.z/std::max(.01f,len(hit.tangent.xy()))) - right(axis)*std::tan(hit.bank);
}

RGB sprayColor(bool braking) {
    return braking ? 0xffb2aa : 0xb8d7f5;
}

void spray(Geo g, const City& city, const Vehicle& v, double time, int count) {
    const float speed = v.speed();
    if (v.parking || speed <= 6) return;
    const Spec& s = spec(v.model);
    const V2 forward = dir(v.yaw), lateral = right(forward);
    const float force = smooth(6,28,speed);
    for (int i = 2; i < (s.bike ? 3 : 4); ++i) {
        if (!v.wheels[i].contact) continue;
        const float side = i == 2 ? -1.f : 1.f;
        const float offset = s.bike ? .09f*std::sin(v.roll) : .5f*side*s.track;
        const V2 arm = lateral*offset - forward*(.5f*s.wheelbase);
        const Hit hit = city.sample(v.p + V3{arm,0},v.road);
        const float wet = exposureToRain(city,hit);
        if (!wet) continue;

        // Follow the contact plane through banking and braking. The wake
        // trails the axle's actual velocity, including yaw and lateral slip.
        const V2 grade = contactGrade(hit);
        auto onRoad = [&](V2 p) { return V3{p,dot(grade,p)}; };
        const V3 back = onRoad(-unit(v.velocity.xy()+right(arm)*v.yawRate,forward));
        const V3 across = onRoad(lateral);
        const V3 contact{v.p.xy()+arm,hit.groundZ};
        const float reach = std::min(3.3f,.14f*speed);
        const float spread = s.bike ? 0.f : side;
        const float energy = wet * force * (.56f/count);
        for (int j = 0; j < count; ++j) {
            const float age = cycle(time*5 + float(j)/count + .37f*i);
            const float curl = std::sin(5*age + j*2.4f + i);
            const float run = .15f + age*reach;
            const float drift = spread*(.07f+.16f*run) + .12f*age*curl;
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

void trafficSpray(Mesh& out, const City& city, const TrafficCar& car, const Frame& frame, V3 eye, float fade) {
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
        const float wet = exposureToRain(city,hit)*smooth(.14f,.04f,std::abs(wheel.z-ground));
        if (!wet) continue;
        const V2 grade = contactGrade(hit);
        const V2 side = right(forward)*(i == 0 ? -1.f : 1.f);
        const V3 across{side,dot(grade,side)}, back{-forward,-dot(grade,forward)};
        const V3 contact{wheel.xy(),ground};
        const float flutter = std::sin(Tau*cycle(car.travelMeters/5 + .37*i + .61*car.id));
        const V3 trail = back + across*(.19f+.03f*flutter);
        const V3 root = contact + trail*.68f + Up*.105f;
        const V3 tail = contact + trail*(1.1f+.55f*force+.07f*flutter) + Up*(.14f+.04f*force);
        const float energy = wet*fade*force*smooth(2.8f,4.3f,len((tail-eye).xy()));
        // Two overlapping fans per tire. Tilt the second across the track
        // so a passing car and a car seen from behind both catch the light.
        wisp({out},root,trail*.55f+Up*.05f,Up*.08f+across*.10f,color,.12f*energy);
        wisp({out},tail,trail*(.64f+.22f*force)+Up*.09f,Up*.105f-across*.26f,color,.08f*energy);
    }
}

void roadMist(Mesh& out, const City& city, const Vehicle& player, double time, int detail) {
    if (std::size_t(player.road) >= city.roads.size() ||
        city.roads[player.road].deck == Deck::Tunnel) return;
    // 24 triangles per wisp, at most (2 tires + 6 drains) * 8 on High,
    // or (2 tires + 2 drains) * 4 on Core.
    spray({out},city,player,time,detail == 0 ? 8 : 4);
    curbSteam({out},city,player.p,time,detail == 0);
}

} // namespace night

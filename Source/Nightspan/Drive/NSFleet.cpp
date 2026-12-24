#include "NSMesh.h"

namespace night {
namespace {

Frame wheelMount(const Vehicle& v, const Spec& s, int i) {
    const Wheel& w = v.wheels[i];
    const bool front = i < 2;
    const float x = (front ? .5f : -.5f) * s.wheelbase;
    const float y = (i % 2 ? .5f : -.5f) * s.track;
    const float radius = front ? s.frontRadius : s.rearRadius;
    // The body origin is on the ground. The suspension solver already includes
    // the effect of the rounded tire section in travel when a bike leans.
    return pose({x, y, radius + w.travel}, w.steer);
}

constexpr Mat graphite = steel(0x43494c, .35f);
constexpr Mat alloy = steel(0xd8d2c4, .22f);
constexpr Mat bronze = steel(0xb77b4e, .30f);
constexpr Mat seam{0x13171a, .50f, .11f};
constexpr V3 axle{0,1,0};

// Revolve a straight section (radius, axial offset) around the open wheel center.
void bearingBand(Geo g, V2 a, V2 b, Mat m) {
    constexpr int sides = 48;
    const auto first = static_cast<std::uint32_t>(g.mesh.vertices.size());
    for (int i = 0; i <= sides; ++i) {
        const float u = float(i) / sides;
        const V2 d = i == sides ? V2{1,0} : dir(Tau * u);
        const V3 r{d.x,0,d.y};
        const V3 n = r * (a.y - b.y) + axle * (b.x - a.x);
        g.vertex(r*a.x + axle*a.y, n, {u,0}, m);
        g.vertex(r*b.x + axle*b.y, n, {u,1}, m);
        if (i == 0) continue;
        const auto j = first + 2*(i-1);
        g.face(j, j+2, j+3);
        g.face(j, j+3, j+1);
    }
}

void carrier(Geo g, float radius, float face) {
    // The rotor carrier's inner lip is 50 mm inside the disc edge. Leave
    // another 6 mm between that rotating lip and the stationary bearing.
    const float outer = radius*.62f - .056f;
    const float inner = outer - .029f;
    bearingBand(g, {outer,face}, {outer,-face}, seam);
    bearingBand(g, {inner,-face+.006f}, {inner,face-.006f}, graphite);
    for (float side : {-1.f,1.f}) {
        Geo end = g.local(V3{}, side > 0 ? 0.f : Pi);
        bearingBand(end, {inner,face-.006f}, {inner+.006f,face}, alloy);
        bearingBand(end, {inner+.006f,face}, {outer-.007f,face}, graphite);
        bearingBand(end, {outer-.007f,face}, {outer-.004f,face}, bronze);
        bearingBand(end, {outer-.004f,face}, {outer,face}, seam);
    }
}

void mudguard(Geo g, const Spec& s) {
    constexpr int steps = 24, strips = 10;
    const Mat titanium{s.color,.29f,.74f,0,Surface::Paint};
    // A rounded crown tapers into a short nose and a longer rear skirt.
    auto point = [&](int i, int j, float thickness) {
        const float t = float(i) / steps, v = 2.f*j/strips - 1;
        const float a = lerp(-1.21f + .14f*v*v, 1.27f - .29f*v*v, t);
        const float b = v * lerp(1.34f, .90f, t);
        const V3 radial{std::sin(a),0,std::cos(a)};
        const V3 normal = std::cos(b)*radial + std::sin(b)*axle;
        return std::pair{(s.frontRadius-.060f)*radial + (.075f+thickness)*normal, normal};
    };
    for (bool top : {true, false}) {
        const auto first = static_cast<std::uint32_t>(g.mesh.vertices.size());
        for (int i = 0; i <= steps; ++i) {
            for (int j = 0; j <= strips; ++j) {
                const auto [p,n] = point(i, j, top ? .005f : 0.f);
                g.vertex(p, top ? n : -n, {float(i)/steps,float(j)/strips}, top ? titanium : seam);
                if (!i || !j) continue;
                const auto d = first + i*(strips+1) + j, a = d - strips - 2;
                const auto b = top ? d-1 : a+1, c = top ? a+1 : d-1;
                g.face(a,b,d);
                g.face(a,d,c);
            }
        }
    }
    auto rim = [&](int i, int j, int u, int v) {
        g.quad(point(i,j,0).first, point(u,v,0).first,
               point(u,v,.005f).first, point(i,j,.005f).first, graphite);
    };
    for (int i = 0; i < steps; ++i) {
        rim(i,0,i+1,0);
        rim(i+1,strips,i,strips);
    }
    for (int j = 0; j < strips; ++j) {
        rim(steps,j,steps,j+1);
        rim(0,j+1,0,j);
    }
}

constexpr V3 forkShoulder(float side) {
    return {-.152f,side*.100f,.267f};
}

constexpr V3 rearPin(float side, float branch) {
    return {.120f,side*.138f,.057f*branch};
}

void linkPin(Geo g, V3 center, float side, float face) {
    const V3 out = side*axle;
    g.tube({center.x,side*(face-.003f),center.z}, center+.022f*out, .017f, graphite, 12);
    g.cone(center+.022f*out, center+.026f*out, .017f, .013f, alloy, 12);
    g.tube(center+.026f*out, center+.028f*out, .008f, bronze, 6);
}

// Keep the casts, pins and mudguard rigid in the unspun hub frame. Only
// the two telescoping forks and the swingarm rails change length per frame.
Mesh wraithCarrier(bool front) {
    const Spec& s = spec(Model::Wraith);
    Mesh mesh;
    Geo g{mesh};
    const float face = front ? .050f : .061f;
    carrier(g, front ? s.frontRadius : s.rearRadius, face);
    if (front) mudguard(g,s);
    for (float side : {-1.f,1.f}) {
        if (front) {
            const V3 anchor{-.088f,side*.100f,.085f};
            linkPin(g,anchor,side,face);
            const V3 shoulder = forkShoulder(side);
            g.cone(anchor,shoulder,.024f,.033f,graphite,10);
            g.beam(shoulder,{-.142f,side*.066f,.250f},.024f,.019f,graphite);
            // Caliper brackets stop on the outboard cheek, clear of the discs.
            if (side < 0) g.beam(anchor,{-.165f,-.074f,.060f},.018f,.025f,graphite);
        } else {
            for (float branch : {-1.f,1.f}) linkPin(g,rearPin(side,branch),side,face);
            if (side > 0) g.beam(rearPin(side,1),{.180f,.085f,.069f},.018f,.025f,graphite);
        }
    }
    return mesh;
}

void wraithSuspension(Geo g, const Vehicle& v) {
    static const Mesh front = wraithCarrier(true), rear = wraithCarrier(false);
    const Spec& s = spec(v.model);
    const Frame fork = wheelMount(v,s,0), arm = wheelMount(v,s,2);
    g.mesh.append(front,g.frame.compose(fork));
    g.mesh.append(rear,g.frame.compose(arm));
    for (float side : {-1.f,1.f}) {
        const V3 crown{.587f,side*.096f,.802f};
        const V3 lower = fork.point(forkShoulder(side));
        const V3 shaft = unit(crown-lower);
        const V3 seal = lower + shaft*.078f;
        g.tube(lower,seal,.032f,graphite,12);
        g.tube(seal,seal+.009f*shaft,.034f,bronze,12);
        g.tube(seal+.009f*shaft,crown,.021f,alloy,12,false);

        const V3 pivot{-.365f,side*.143f,.372f};
        for (float branch : {-1.f,1.f}) {
            const V3 pin = arm.point(rearPin(side,branch));
            const V3 end = pivot + Up*(branch*.026f);
            g.cone(pin,end,.018f,.030f,graphite,8);
            const V3 rib = side*axle;
            g.beam(lerp(pin,end,.08f)+rib*.018f,lerp(pin,end,.84f)+rib*.027f,
                   .005f,.011f,branch > 0 ? steel(s.color) : bronze);
        }
    }
}

void playerLights(std::vector<Lamp>& lamps, const Vehicle& v, const Frame& body) {
    // Positive-side optical centers, just beyond the bezels. The switched
    // lens surfaces themselves are part of movingParts.
    constexpr V3 heads[]{
        {2.106f,.621f,.383f}, {2.353f,.734f,.575f}, {2.188f,.652f,.458f},
        {2.359f,.562f,.495f}, {.909f,.114f,.798f}, {.960f,.026f,.783f},
        {2.360f,.690f,.536f}, {2.360f,.775f,.604f}, {2.360f,.728f,.626f}
    };
    constexpr V3 stops[]{
        {-2.320f,.657f,.634f}, {-2.450f,.684f,.719f}, {-2.206f,.756f,.613f},
        {-2.275f,.778f,.611f}, {-1.069f,.051f,.902f}, {-1.095f,0,.773f},
        {-2.256f,.579f,.671f}, {-2.288f,.665f,.657f}, {-2.370f,.655f,.668f}
    };
    static_assert(std::size(heads) == ModelCount && std::size(stops) == ModelCount);
    const Spec& s = spec(v.model);
    const auto index = static_cast<std::size_t>(s.model);
    const auto transmission = [&](V2 lens) {
        float crush=0;
        for (const auto& dent : v.damage.dents) {
            if (dent.radius<=0) continue;
            const float weight=sat(1.f-len2(lens-dent.center)/(dent.radius*dent.radius));
            crush=std::max(crush,dent.depth*weight*weight);
        }
        return 1.f-smooth(.025f,.062f,crush);
    };
    for (float side : {-1.f,1.f}) {
        const V3 head = heads[index];
        // Each 12 degree cone covers 0.137 sr, about 12,000 cd per lamp.
        const V3 aim = unit(body.vector({1,.016f*side,-.029f}));
        lamps.push_back({body.point({head.x,side*head.y,head.z}),0xfff2de,90,1650*transmission({head.x,side*head.y}),aim,12});
    }
    const V3 stop = stops[index];
    if (v.gear > 0 || v.braking) {
        // Wash the pavement below the bumper. The visible lenses already
        // reflect in the road, so soften the spot's second specular image.
        const V3 rearward = unit(-body.x - .601f*body.z);
        const float x = stop.x - (s.model == Model::Halcyon ? .07f : s.model == Model::Wraith ? .055f : 0.f);
        const float power = (s.bike ? 82.f : 135.f) * (v.braking ? 1.f : .21f);
        for (float side : {-1.f,1.f}) {
            lamps.push_back({body.point({x,side*stop.y,stop.z}),0xff1a0c,5,power*transmission({x,side*stop.y}),rearward,58,0,.018f});
            if (stop.y == 0) break;
        }
    }
    if (v.gear < 0 && !s.bike)
        lamps.push_back({body.point({stop.x,0,stop.z}),0xfff6e8,9,285*transmission({stop.x,0}),unit(-body.x-.46f*body.z),49});
}

// Fit the player shadow to the road at each axle. A single tangent
// plane can cut through a changing crown or lift off its far side.
void contactPatch(Geo g, const City& city, float length, float width, const Vehicle* player = nullptr) {
    const Spec* s = player ? &spec(player->model) : nullptr;
    const bool bike = s && s->bike;
    const float outerWidth = width + (bike ? .33f : .63f);
    const float outerLength = length + (bike ? .24f : .45f);
    const float axleX = s ? .5f*s->wheelbase : .25f*outerLength;
    const float axleY = s && !bike ? .5f*s->track : .25f*outerWidth;
    const float lean = bike ? std::sin(player->roll) : 0.f;
    // Rear and front tread centers follow the rounded sections in suspension.
    const float offsets[]{.09f*lean,.06f*lean};
    float heights[2][3]{};
    if (player) {
        for (int i=0; i<2; ++i) {
            for (int j=0; j<3; ++j) {
                const V3 p = g.frame.point({i ? axleX : -axleX,offsets[i] + (j-1)*axleY,0});
                const Hit hit = city.sample(p,player->road);
                if (hit.valid() && std::abs(hit.groundZ-p.z) < 1.f) heights[i][j] = hit.groundZ-p.z;
            }
        }
    }
    auto axleHeight = [&](int i, float y) {
        const float t = (y-offsets[i])/axleY;
        return lerp(heights[i][1],heights[i][t > 0 ? 2 : 0],std::abs(t));
    };
    const float a = axleX/outerLength;
    const float lengths[]{-.5f,-.37f,-a,a,.37f,.5f};
    constexpr float widths[]{-.5f,-.37f,0,.37f,.5f};
    for (int i=0; i<6; ++i) {
        for (int j=0; j<5; ++j) {
            const float x = lengths[i], y = widths[j];
            const float edge = smooth(.5f,.275f,std::abs(y)) * smooth(.5f,.258f,std::abs(x));
            float opacity = edge * (bike ? .74f : .93f);
            V3 p{x*outerLength,y*outerWidth,.018f};
            if (player) {
                // Leave the outer fade clear of reflected lamps.
                if ((i == 2 || i == 3) && j > 0 && j < 4) {
                    p.y = offsets[i-2] + (j-2)*axleY;
                    if (bike) opacity = j == 2 ? .84f : .51f;
                    else opacity = j == 2 ? .93f : .77f;
                }
                p.z += lerp(axleHeight(0,p.y),axleHeight(1,p.y),.5f+.5f*p.x/axleX);
            }
            const auto k = g.vertex(p,Up,{x+.5f,y+.5f},{0x05040c,1,0,opacity,Surface::Shade});
            if (!i || !j) continue;
            g.face(k-6,k-1,k);
            g.face(k-6,k,k-5);
        }
    }
}

const Mesh& cachedShell(const TrafficCar& car, int detail) {
    // Three distances for each paint/style combination. Use a bounded ring
    // so changing the palette cannot grow memory during a long drive.
    using Entry = std::pair<std::uint64_t,Mesh>;
    static thread_local std::array<Entry,64> cache;
    static thread_local std::size_t next = 0;
    const auto key = (std::uint64_t(car.style) << 34) | (std::uint64_t(detail) << 32) | car.color;
    for (const auto& [id,mesh] : cache)
        if (key == id && !mesh.empty()) return mesh;
    auto& [id,mesh] = cache[next];
    next = (next+1) % cache.size();
    id = key;
    mesh.vertices.clear();
    mesh.indices.clear();
    trafficShell({mesh},car.style,car.color,detail);
    return mesh;
}

Frame trafficFrame(const City& city, const TrafficCar& car) {
    float bank = 0;
    if (car.node < 0 && car.road >= 0 && std::size_t(car.road) < city.roads.size())
        bank = city.roads[car.road].bank(car.s) * (car.forward ? 1.f : -1.f);
    return pose(car.p,car.yaw,car.pitch,bank);
}

std::size_t streetTraffic(Tile& out, const City& city, const Traffic& traffic,
                          V3 focus, double time, int detail, const Frame& eye, float horizontalFov,
                          std::span<std::pair<const TrafficCar*,Frame>> nearCars,float wet) {
    std::size_t placed = 0;
    // Budget road beams and brake spill for the closest cars.
    constexpr float range = 65;
    // One extra distance fades the last wake before cars swap rank.
    std::array<std::pair<float,const TrafficCar*>,4> nearest{};
    const int count = detail == 0 ? 3 : 1;
    // Keep the rolling wheels on both presets while their spokes resolve.
    const float close = detail == 0 ? 46.f : 21.f;
    // Pick rigid cars in the output span before batching. Keep traffic order
    // and evict the last of equally distant cars only on overflow.
    std::size_t selected = 0;
    if (!nearCars.empty()) {
        for (const TrafficCar& car : traffic.cars) {
            const float d2 = len2(car.p-focus);
            if (d2 >= close*close) continue;
            if (selected == nearCars.size()) {
                auto distance2 = [&](std::size_t i) { return len2(nearCars[i].first->p-focus); };
                std::size_t drop = 0;
                for (std::size_t i = 1; i < selected; ++i)
                    if (distance2(i) >= distance2(drop)) drop = i;
                if (d2 >= distance2(drop)) continue;
                for (std::size_t i = drop+1; i < selected; ++i)
                    nearCars[i-1].first = nearCars[i].first;
                --selected;
            }
            nearCars[selected++].first = &car;
        }
    }
    // Beyond the last contact shadow, a 4 m sphere encloses even the van
    // with both signals lit. Leave the simulation and all beam candidates intact.
    const float tangent = std::tan(.5f * horizontalFov);
    const float margin = 4.f * std::sqrt(1.f + tangent*tangent);
    for (const TrafficCar& car : traffic.cars) {
        const V3 delta = car.p-focus;
        const float d2 = len2(delta);
        if (horizontalFov > 0 && d2 > 95.f*95.f) {
            const V3 ray = car.p - eye.origin;
            const float depth = dot(ray,eye.x);
            if (depth < -4.f || std::abs(dot(ray,eye.y)) > depth*tangent + margin) continue;
        }
        const Frame frame = trafficFrame(city,car);
        const int level = d2 < close*close ? 0 : d2 < 500*500 ? 1 : 2;
        if (placed < selected && nearCars[placed].first == &car) {
            // The renderer keeps rigid transforms for these cars between frames.
            nearCars[placed++].second = frame;
        } else {
            out.mesh.append(cachedShell(car,level),frame);
            trafficOptics({out.mesh,frame},car,time);
            if (level == 0)
                for (const Frame& wheel : trafficWheelFrames(car,frame))
                    out.mesh.append(trafficWheel(car.style),wheel);
        }
        if (d2 < 95.f*95.f)
            contactPatch({out.mesh,frame},city,car.style == 1 ? 4.8f : 4.1f,1.8f);
        if (d2 >= range*range || std::abs(delta.z) > 4.f + .08f*len(delta.xy())) continue;
        auto candidate = std::pair{d2,&car};
        for (int i = 0; i <= count && candidate.second; ++i)
            if (!nearest[i].second || candidate.first < nearest[i].first)
                std::swap(nearest[i],candidate);
    }
    const float far = nearest[count].second ? std::min(33.f,std::sqrt(nearest[count].first)) : 33.f;
    for (int i = 0; i < count; ++i) {
        const auto& [d2,car] = nearest[i];
        if (!car) break;
        const float distance = std::sqrt(d2);
        const Frame frame = trafficFrame(city,*car);
        trafficLights(out.lights,*car,frame,1-smooth(43,range,distance),detail == 0);
        const float fade = smooth(3.8f,5.8f,distance)*smooth(far,far-8,distance)
                         * smooth(4.f,2.f,std::abs(car->p.z-focus.z));
        trafficSpray(out.mesh,city,*car,frame,eye.origin,fade,wet);
    }
    return placed;
}

} // namespace

RGB paintColor(Model model, int finish) {
    // The motor co-op stocks six enamels beside each factory finish.
    const RGB colors[] = {spec(model).color, 0xf6b42e, 0x3784ed, 0x65d447,
                          0xc33286, model == Model::Alba ? 0xcd291fU : 0xeeeae2U, 0x252a36};
    static_assert(std::size(colors) == FinishCount);
    return colors[finish >= 0 && finish < FinishCount ? finish : 0];
}

FleetMesh vehicleMesh(Model model, int finish, Mesh* hood) {
    FleetMesh result;
    Spec s = spec(model);
    s.color = paintColor(model,finish);
    Geo body{result.body};
    switch (s.model) {
    case Model::Kestrel: kestrel(body,s,hood); break;
    case Model::Alba: alba(body,s,hood); break;
    case Model::Vesper: vesper(body,s,hood); break;
    case Model::Halcyon: halcyon(body,s,hood); break;
    case Model::Kite: kite(body,s); break;
    case Model::Wraith: wraith(body,s); break;
    case Model::P1: p1(body,s,hood); break;
    case Model::MissionS: missionS(body,s,hood); break;
    case Model::SVJ: svj(body,s,hood); break;
    }
    fixedTrim(body,model);
    if (s.bike) rider(body,s);
    cabin({result.cockpit},s);
    for (int i = 0; i < 4; i += s.bike ? 2 : 1)
        wheel({result.wheels[i]},s,i < 2,i % 2 == 0);
    return result;
}

Frame wheelFrame(const Vehicle& v, int wheelIndex) {
    const Frame mount = wheelMount(v,spec(v.model),wheelIndex);
    // Positive forward spin carries the top of the tire toward +X, which
    // is negative pitch. Spin around the steered axle, never the chassis.
    const Frame spin = pose({},0,-v.wheels[wheelIndex].spin);
    return v.body().compose(mount.compose(spin));
}

std::size_t movingScene(Tile& out, Mesh& hardware, const City& city, const Vehicle& player, const Traffic& traffic,
                        double time, bool cockpit, int detail, int finish, const Frame& eye, float horizontalFov,
                        std::span<std::pair<const TrafficCar*,Frame>> nearCars,float wet) {
    const Geo body{hardware,player.body()};
    const Spec& s = spec(player.model);
    contactPatch({out.mesh,pose(player.p,player.yaw)},city,s.length,s.width,&player);
    movingParts(body,player,time);
    if (cockpit || s.bike) liveCabin(body,player,cockpit);
    if (player.model == Model::Kite) kiteSuspension(body,player);
    if (player.model == Model::Wraith) wraithSuspension(body,player);
    // The cached mudguards, cockpit and moving aero use the factory enamel.
    // Refinish the player's copy, leaving the shared parts and traffic untouched.
    if (finish) {
        const RGB color = paintColor(player.model,finish);
        for (auto& vertex : hardware.vertices)
            if (vertex.mat.color == s.color) vertex.mat.color = color;
    }
    playerLights(out.lights,player,body.frame);
    if (player.exhaustPulse>0 && !s.electric) {
        exhaust(body,player,time);
        const V3 tail=body.frame.point(s.bike ? V3{-.89f,.24f,.49f} : V3{-s.length*.5f-.27f,0,.31f});
        out.lights.push_back({tail,0xff7228,2.6f,464*player.exhaustPulse});
    }
    const float fire = smooth(.7f,.95f,player.damage.heat);
    if (fire>0) {
        const V3 flame=body.frame.point({.32f*s.length*player.damage.heatEnd,0,.95f*s.height});
        const float power = 2100 + 290*std::sin(float(time*23)) + 160*std::sin(float(time*37));
        out.lights.push_back({flame,0xff812d,6.8f,power*fire});
    }
    signalGeometry(out.mesh,city,player.p,time);
    cityMotion(out.mesh,city,player.p,time,detail);
    landmarkMotion(out.mesh,city,player.p,time,detail);
    crossingMotion(out.mesh,city,player.p,time,detail);
    streetLife(out.mesh,city,player.p,time,detail);
    for (const Breakage& hit : traffic.broken) {
        const float d = len2(hit.source.base - eye.origin);
        if (d > 160.f * 160.f) continue;
        const int lod = detail || d > 55.f * 55.f;
        if (hit.source.fixture == Fixture::Streetlamp) brokenLamp({out.mesh}, hit, lod);
        if (hit.source.fixture == Fixture::Hydrant) brokenHydrant({out.mesh}, hit, lod);
    }
    roadMist(out.mesh,city,player,time,detail,wet,cockpit ? nullptr : &eye);
    return streetTraffic(out,city,traffic,player.p,time,detail,eye,horizontalFov,nearCars,wet);
}

} // namespace night

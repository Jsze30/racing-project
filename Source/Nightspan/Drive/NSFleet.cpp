#include "NSMesh.h"

namespace night {
namespace {

void playerLights(std::vector<Lamp>& lamps, const Vehicle& v, const Frame& body) {
    // Both low beams share one light ahead of the nose. The material of the beam counts on its height above the road.
    const Spec& s = spec(v.model);
    const V3 head = s.head;
    const float left = v.damage.transmission({head.x,-head.y}), right = v.damage.transmission({head.x,head.y});
    const float shift = head.y*(right-left)/std::max(left+right,.01f); // Toward the lamp that still works.
    lamps.push_back({body.point({.5f*s.length+.05f,shift,1.2f}),0xfff2de,85,110*(left+right),body.x,42});
    const V3 stop = s.stop;
    if (v.gear > 0 || v.braking) {
        // Wash the pavement below the bumper. The visible lenses already
        // reflect in the road, so soften the spot's second specular image.
        const V3 rearward = unit(-body.x - .601f*body.z);
        const float x = stop.x - (s.model == Model::Halcyon ? .07f : s.model == Model::Wraith ? .055f : 0.f);
        const float power = (s.bike ? 82.f : 135.f) * (v.braking ? 1.f : .21f);
        for (float side : {-1.f,1.f}) {
            lamps.push_back({body.point({x,side*stop.y,stop.z}),0xff1a0c,5,power*v.damage.transmission({x,side*stop.y}),rearward,58,0,.018f});
            if (stop.y == 0) break;
        }
    }
    if (v.gear < 0 && !s.bike)
        lamps.push_back({body.point({stop.x,0,stop.z}),0xfff6e8,9,285*v.damage.transmission({stop.x,0}),unit(-body.x-.46f*body.z),49});
}

} // namespace

// What a car keeps the sky from on the ground: nearly all of it between the tires, half of it below the sills, and a
// little around them. Fit it to the road at each axle. A single tangent plane can cut through a changing crown or
// lift off its far side.
void contactPatch(Geo g, const City& city, float length, float width, const Vehicle* car) {
    const Spec* s = car ? &spec(car->model) : nullptr;
    const bool bike = s && s->bike;
    const float axleX = s ? .5f*s->wheelbase : .29f*length;
    const float axleY = s && !bike ? .5f*s->track : .29f*width;
    const float lean = bike ? std::sin(car->roll) : 0.f;
    // Rear and front tread centers follow the rounded sections in suspension.
    const float offsets[]{.09f*lean,.06f*lean};
    float heights[2][3]{};
    float held = 1; // Nothing is left of it below a car that flies.
    if (car) {
        for (int i=0; i<2; ++i) {
            for (int j=0; j<3; ++j) {
                const V3 p = g.frame.point({i ? axleX : -axleX,offsets[i] + (j-1)*axleY,0});
                const Hit hit = city.sample(p,car->road);
                const float gap = hit.valid() ? p.z-hit.groundZ : 0.f;
                if (std::abs(gap) < 1.f) heights[i][j] = -gap;
                held = std::min(held,smooth(.9f,.12f,gap));
            }
        }
    }
    if (held <= 0) return;
    auto axleHeight = [&](int i, float y) {
        const float t = (y-offsets[i])/axleY;
        return lerp(heights[i][1],heights[i][t > 0 ? 2 : 0],std::abs(t));
    };
    // The foot of the bodywork, and how far around it the ground still gets darker.
    const V2 foot = bike ? V2{.5f*length-.12f,.10f} : V2{.5f*length-.10f,.5f*width-.05f};
    const float rim = bike ? .30f : .42f, clearance = bike ? .10f : .15f;
    const float steps[]{rim,.4f*rim,0,-.35f*clearance,-clearance,-2.6f*clearance};
    constexpr int reach = int(std::size(steps)), across = 2*reach+1;
    const auto station = [&](int i, float half, float middle) {
        if (i == reach) return middle;
        const float p = std::max(0.f,half+steps[i < reach ? i : across-1-i]);
        return i < reach ? -p : p;
    };
    for (int i=0; i<across; ++i) {
        for (int j=0; j<across; ++j) {
            const V2 p{station(i,foot.x,0),station(j,foot.y,0)};
            const V2 over{std::abs(p.x)-foot.x,std::abs(p.y)-foot.y};
            const float out = len(V2{std::max(0.f,over.x),std::max(0.f,over.y)}), in = std::max(0.f,-std::max(over.x,over.y));
            const float open = sat(1-out/rim);
            const float opacity = held * (bike ? .80f : .97f) * (out > 0 ? .5f*open*open : .5f+.5f*in/std::sqrt(in*in+clearance*clearance));
            const float t = .5f+.5f*p.x/axleX, y = p.y+lerp(offsets[0],offsets[1],sat(t));
            const auto k = g.vertex({p.x,y,.018f+lerp(axleHeight(0,y),axleHeight(1,y),t)},Up,{},{0x05040c,1,0,opacity,Surface::Shade});
            if (!i || !j) continue;
            g.face(k-across-1,k-1,k);
            g.face(k-across-1,k,k-across);
        }
    }
}

namespace {
std::size_t streetTraffic(Tile& out, const City& city, const Traffic& traffic,
                          const Vehicle& player, double time, int detail, const Frame& eye,
                          std::span<std::pair<const TrafficCar*,Frame>> cars,float wet,float daylight) {
    const V3 focus = player.p;
    std::size_t placed = 0;
    // Budget road beams and brake spill for the closest cars.
    constexpr float range = 65;
    // Search beyond the pool so challengers enter the fade smoothly.
    constexpr float blendRange = 30.f;
    constexpr float searchRange = range + blendRange;
    auto eligible = [](V3 delta) {
        return len2(delta) < searchRange*searchRange && std::abs(delta.z) <= 4.f + .08f*len(delta.xy());
    };
    // A car that reaches the lens would fill the picture from the inside.
    auto atLens = [&](const TrafficCar& car) {
        return len2(car.p-eye.origin) < 36.f && covers(trafficFrame(city,car),
            {2*car.halfLength(),2*car.halfWidth(),car.height()},eye.origin,.4f);
    };
    std::array<std::pair<float,const TrafficCar*>,4> nearest{};
    const int count = detail == 0 ? 3 : 1;
    // With friends there can be more than are drawn. The farthest stay out.
    float reach = 1e12f;
    if (traffic.cars.size() > cars.size()) {
        std::vector<float> ranges;
        ranges.reserve(traffic.cars.size());
        for (const TrafficCar& car : traffic.cars) ranges.push_back(len2(car.p-focus));
        const auto first = ranges.begin()+std::ptrdiff_t(cars.size());
        std::nth_element(ranges.begin(),first,ranges.end());
        reach = *first;
    }
    for (const TrafficCar& car : traffic.cars) {
        if (car.damage.live()) crashDebris({out.mesh},car.chassis(),car.damage,trafficFrame(city,car),car.velocity,car.color,eye,time,detail == 0,daylight);
        if (atLens(car) || placed == cars.size()) continue;
        const V3 delta = car.p-focus;
        const float d2 = len2(delta);
        if (d2 >= reach) continue;
        const float scale = Traffic::scale(std::sqrt(d2));
        if (scale < .01f) continue;
        Frame frame = trafficFrame(city,car);
        for (V3* axis : {&frame.x,&frame.y,&frame.z}) *axis *= scale;
        cars[placed++] = {&car,frame};
        if (car.damage.heat>0 && d2<80.f*80.f) {
            trafficWreck({out.mesh},city,car,frame,eye,time,detail,daylight);
            if (Lamp fire=fireLight(car.chassis(),car.damage,frame,time+car.id,true); d2<52.f*52.f && fire.power>0) {
                fire.power*=smooth(52.f,30.f,std::sqrt(d2));
                out.lights.push_back(fire);
            }
        }
        if (d2 < 95.f*95.f) // The shade stays on the road when a car lies on its side or roof.
            contactPatch({out.mesh,car.rolled() ? pose({car.p.xy(),city.tireHeight(car.p,city.sample(car.p,car.road),0)},car.yaw) : frame},city,car.style == 1 ? 4.8f : 4.1f,1.8f);
        if (!eligible(delta)) continue;
        auto candidate = std::pair{d2,&car};
        for (int i = 0; i <= count && candidate.second; ++i)
            if (!nearest[i].second || candidate.first < nearest[i].first)
                std::swap(nearest[i],candidate);
    }
    const auto& [outside2,outside] = nearest[count];
    const float cutoff = outside ? std::sqrt(outside2) : searchRange;
    const float far = std::min(33.f,cutoff);
    for (int i = 0; i < count; ++i) {
        const auto& [d2,car] = nearest[i];
        if (!car || d2 >= range*range) break;
        const float distance = std::sqrt(d2);
        const Frame frame = trafficFrame(city,*car);
        // Estimate time to a rank swap from the difference in squared
        // distances. Only the contender that fills the last slot matters.
        // Stationary queues retain their lights, even on a distance tie.
        float power = 1-smooth(43,range,distance);
        if (cutoff-distance < blendRange) {
            const float rate = dot(car->p-focus,car->velocity-player.velocity);
            std::array<float,3> margins{1,1,1};
            for (const TrafficCar& other : traffic.cars) {
                const V3 delta = other.p-focus;
                if (&other == car || !eligible(delta)) continue;
                constexpr float blendSeconds = .14f;
                const float lead = len2(delta)-d2;
                const float change = 2*blendSeconds*std::abs(dot(delta,other.velocity-player.velocity)-rate);
                // Limit the fade to the search margin, including at high speed.
                const float width = std::min(change,blendRange*(len(delta)+distance));
                float weight = width > .01f ? sat(lead/width) : float(lead >= 0);
                for (int j = 0; j < count; ++j)
                    if (weight < margins[j]) std::swap(weight,margins[j]);
            }
            power *= smooth(0,1,margins[count-1]);
        }
        trafficLights(out.lights,*car,frame,power,detail == 0);
        const float fade = smooth(3.8f,5.8f,distance)*smooth(far,far-8,distance)
                         * smooth(4.f,2.f,std::abs(car->p.z-focus.z));
        trafficSpray(out.mesh,city,*car,frame,eye,fade,wet,time,daylight);
    }
    return placed;
}

// The floor pan is thin enough to show from behind and above. Black metal reflects nothing, as under a real car.
void darkFloor(Mesh& body) {
    for (Vertex& v : body.vertices)
        if (v.mat.surface == Surface::Plain && v.n.z < -.9f && v.p.z < .25f) v.mat.color = 0, v.mat.metal = 1;
}

// The windows let one see who sits at the wheel, and the painted skin does not run on below them.
// Lamps, mirrors and the lid over an engine keep their dark glass.
void openWindows(Mesh& body,const Spec& s) {
    constexpr float cell=.1f;
    constexpr int side=40;
    const float back=s.model==Model::Caldera ? -.9f : -2.f;
    std::array<std::vector<std::array<V3,3>>,side*side> above;
    const auto at=[](float along) {return std::clamp(int((along+.5f*side*cell)/cell),0,side-1);};
    const auto corners=[&](std::size_t i) {
        return std::array{body.vertices[body.indices[i]].p,body.vertices[body.indices[i+1]].p,body.vertices[body.indices[i+2]].p};
    };
    std::vector<bool> clear(body.vertices.size());
    for (std::size_t i=0;i<clear.size();++i) {
        const V3 p=body.vertices[i].p;
        clear[i]=body.vertices[i].mat.surface==Surface::Glass && p.x>back && p.x<1.35f && p.z>.5f && std::abs(p.y)<.86f;
    }
    // One piece of glass is all clear or all dark.
    for (bool spread=true;spread;) {
        spread=false;
        for (std::size_t i=0;i<body.indices.size();i+=3) {
            const std::array face{body.indices[i],body.indices[i+1],body.indices[i+2]};
            const int seen=clear[face[0]]+clear[face[1]]+clear[face[2]];
            if (seen==0 || seen==3) continue;
            for (auto corner:face) clear[corner]=false;
            spread=true;
        }
    }
    for (std::size_t i=0;i<clear.size();++i) if (clear[i]) {
        body.vertices[i].mat.surface=Surface::Pane;
        body.vertices[i].mat.shelter=92;
    }
    for (std::size_t i=0;i<body.indices.size();i+=3) {
        if (body.vertices[body.indices[i]].mat.surface!=Surface::Pane) continue;
        const auto t=corners(i);
        const auto [x0,x1]=std::minmax({t[0].x,t[1].x,t[2].x});
        const auto [y0,y1]=std::minmax({t[0].y,t[1].y,t[2].y});
        for (int x=at(x0);x<=at(x1);++x) for (int y=at(y0);y<=at(y1);++y) above[x*side+y].push_back(t);
    }
    const auto under=[&](V3 p) {
        for (const auto& t:above[at(p.x)*side+at(p.y)]) {
            const V2 u=(t[1]-t[0]).xy(),v=(t[2]-t[0]).xy(),w=(p-t[0]).xy();
            const float area=cross(u,v);
            if (std::abs(area)<1e-9f) continue;
            const float b=cross(w,v)/area,c=cross(u,w)/area;
            if (b>=0 && c>=0 && b+c<=1 && p.z<t[0].z+b*(t[1].z-t[0].z)+c*(t[2].z-t[0].z)-.012f) return true;
        }
        return false;
    };
    constexpr V3 ahead{.06f,0,0},aside{0,.06f,0}; // Across the frame between two panes.
    const auto covered=[&](V3 p) {
        return under(p) || (under(p+ahead) && under(p-ahead)) || (under(p+aside) && under(p-aside));
    };
    std::size_t kept=0;
    for (std::size_t i=0;i<body.indices.size();i+=3) {
        if (body.vertices[body.indices[i]].mat.surface==Surface::Paint) {
            const auto t=corners(i);
            if (t[0].z>.4f && covered(t[0]) && covered(t[1]) && covered(t[2])) continue;
        }
        for (int k=0;k<3;++k) body.indices[kept++]=body.indices[i+k];
    }
    body.indices.resize(kept);
}

} // namespace

RGB paintColor(Model model, int finish) {
    // The motor co-op stocks six enamels beside each factory finish.
    const RGB colors[] = {spec(model).color, 0xf6b42e, 0x3784ed, 0x65d447,
                          0xc33286, model == Model::Alba ? 0xcd291fU : 0xeeeae2U, 0x252a36};
    static_assert(std::size(colors) == FinishCount);
    return colors[finish >= 0 && finish < FinishCount ? finish : 0];
}

int rivalFinish(Model model,int finish,int pick) {
    // Compare lightness and hue the way the eye does.
    const auto look=[&](int paint) {
        const RGB color=paintColor(model,paint);
        const auto channel=[&](int shift) {return std::pow(float(color>>shift&255)/255.f,2.2f);};
        const float r=channel(16),g=channel(8),b=channel(0);
        const float x=std::cbrt(.434f*r+.376f*g+.190f*b),y=std::cbrt(.2126f*r+.7152f*g+.0722f*b),z=std::cbrt(.018f*r+.109f*g+.873f*b);
        return V3{116*y,500*(x-y),200*(y-z)};
    };
    std::array<int,FinishCount> order{};
    for (int i=0;i<FinishCount;++i) order[i]=i;
    const V3 own=look(finish);
    std::sort(order.begin(),order.end(),[&](int a,int b) {return len2(look(a)-own)>len2(look(b)-own);});
    return order[pick%2];
}

void repaint(Mesh& mesh,RGB from,RGB to) {
    for (auto& vertex:mesh.vertices) {
        Mat& mat=vertex.mat;
        if (mat.color!=from) continue;
        mat.color=to;
        if (mat.surface==Surface::Paint) mat.metal=lacquer(to).metal;
    }
}

FleetMesh vehicleMesh(Model model, int finish, Mesh* hood, int further) {
    FleetMesh result;
    Spec s = spec(model);
    s.color = paintColor(model,finish);
    std::string code(s.registration);
    for (char& c : code) if (c>='0' && c<='9') c=char('0'+(c-'0'+3*further)%10);
    s.registration = code;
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
    case Model::Gannet: gannet(body,s,hood); break;
    case Model::Monarch: monarch(body,s,hood); break;
    case Model::Relay: relay(body,s,hood); break;
    case Model::Peregrine: peregrine(body,s,hood); break;
    case Model::Caldera: caldera(body,s,hood); break;
    case Model::Meridian: meridian(body,s,hood); break;
    case Model::Tern: tern(body,s,hood); break;
    case Model::Parallax: parallax(body,s,hood); break;
    case Model::Marlin: marlin(body,s); break;
    case Model::Aster: aster(body,s); break;
    case Model::Brontide: brontide(body,s); break;
    case Model::Stingray: stingray(body,s,hood); break;
    case Model::GoldWing: goldWing(body,s); break;
    }
    fixedTrim(body,s);
    if (s.bike) {
        saddle(body,s);
        const Geo on{result.rider},legs[]{on,on,on,on,on,on};
        rider(on,on,on,legs,s);
    }
    else {
        darkFloor(result.body);
        openWindows(result.body,s);
        occupied(body,s,finish);
    }
    cabin({result.cockpit},s);
    for (int i = 0; i < 4; i += s.bike ? 2 : 1)
        wheel({result.wheels[i]},s,i < 2,i % 2 == 0,false,&result.rings[i],
              i == 2 ? &result.rearOptic : nullptr);
    return result;
}

Frame wheelCarrier(const Vehicle& v, int i) {
    const Spec& s = spec(v.model);
    const Wheel& w = v.wheels[i];
    const bool front = i < 2;
    const float x = (front ? .5f : -.5f) * s.wheelbase;
    const float y = (i % 2 ? .5f : -.5f) * s.track;
    const float radius = front ? s.frontRadius : s.rearRadius;
    // The body origin is on the ground. The suspension solver already includes
    // the effect of the rounded tire section in travel when a bike leans.
    const Frame hub = pose({x, y, radius + w.travel}, w.steer);
    return v.body().compose(s.bike ? hub : hub.compose(v.damage.lame({x,y},i)));
}

Frame wheelFrame(const Vehicle& v, int wheelIndex) {
    if (const int part = Damage::Corner+wheelIndex; v.damage.detached(part)) return v.damage.panel(spec(v.model),part);
    // Positive forward spin carries the top of the tire toward +X, which
    // is negative pitch. Spin around the steered axle, never the chassis.
    const Frame spin = pose({},0,-v.wheels[wheelIndex].spin);
    return wheelCarrier(v,wheelIndex).compose(spin);
}

std::size_t movingScene(Tile& out, Mesh& hardware, const City& city, const Vehicle& player, const Traffic& traffic,
                        double time, bool cockpit, int detail, int finish, const Frame& eye,
                        std::span<std::pair<const TrafficCar*,Frame>> cars,float wet,float daylight) {
    const Geo body{hardware,player.body()};
    const Spec& s = spec(player.model);
    contactPatch({out.mesh,pose(player.p,player.yaw)},city,s.length,s.width,&player);
    movingParts(body,player,daylight<.5f);
    if (cockpit || s.bike) liveCabin(body,player,cockpit);
    if (player.model == Model::Kite) kiteSuspension(body,player);
    if (player.model == Model::Wraith) wraithSuspension(body,player);
    if (player.model == Model::Marlin) marlinSuspension(body,player);
    if (player.model == Model::Aster) asterSuspension(body,player);
    if (player.model == Model::Brontide) brontideSuspension(body,player);
    if (player.model == Model::GoldWing) goldWingSuspension(body,player);
    // The cached mudguards, cockpit and moving aero use the factory enamel.
    // Refinish the player's copy, leaving the shared parts and traffic untouched.
    if (finish) repaint(hardware,s.color,paintColor(player.model,finish));
    playerLights(out.lights,player,body.frame);
    if (player.exhaustPulse>0 && !s.electric && s.model!=Model::GoldWing && s.model!=Model::Kite &&
        s.model!=Model::Gannet && s.model!=Model::Tern) {
        exhaust(body,player,time);
        const V3 tail=body.frame.point(s.outlet>0 ? V3{s.tailpipe.x-.24f,0,s.tailpipe.z+.04f} :
                                       s.bike ? V3{-.89f,.24f,.49f} : V3{-s.length*.5f-.27f,0,.31f});
        out.lights.push_back({tail,0xff7228,2.6f,170*player.exhaustPulse*(1-player.burn)});
    }
    if (!cockpit) nitroJet(out,player,eye,time);
    crashDebris({out.mesh},s,player.damage,body.frame,player.velocity,paintColor(player.model,finish),eye,time,detail == 0,daylight);
    if (const Lamp fire = fireLight(s,player.damage,body.frame,time,false); fire.power>0) out.lights.push_back(fire);
    signalGeometry(out.mesh,city,player.p,time);
    cityMotion(out.mesh,city,player.p,time,detail);
    landmarkMotion(out.mesh,city,player.p,time,detail);
    crossingMotion(out.mesh,city,player.p,time,detail);
    arenaMotion(out.mesh,player.p,time,detail,daylight);
    westsideMotion(out.mesh,player.p,time,detail);
    eastsideMotion(out.mesh,city,player.p,time,detail,daylight);
    streetLife(out.mesh,city,player.p,time,detail);
    for (const Breakage& hit : traffic.broken) {
        const float d = len2(hit.source.base - eye.origin);
        if (d > 160.f * 160.f) continue;
        const int lod = detail || d > 55.f * 55.f;
        switch (hit.source.fixture) {
            case Fixture::Streetlamp: brokenLamp({out.mesh}, hit, lod); break;
            case Fixture::Hydrant: brokenHydrant({out.mesh}, city, hit, eye, lod, daylight); break;
            case Fixture::StopSign: brokenStopSign({out.mesh}, hit, lod); break;
            default: brokenStreetProp({out.mesh}, city, hit, lod);
        }
    }
    roadMist(out.mesh,city,player,time,detail,wet,cockpit ? nullptr : &eye,daylight);
    return streetTraffic(out,city,traffic,player,time,detail,eye,cars,wet,daylight);
}

} // namespace night

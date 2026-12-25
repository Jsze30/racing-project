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
                // The car already casts a directional shadow. Keep the broad
                // bumper fade faint and concentrate occlusion at the tires.
                if (!bike && (i == 1 || i == 4) && j > 0 && j < 4)
                    opacity = j == 2 ? .20f : .07f;
                if ((i == 2 || i == 3) && j > 0 && j < 4) {
                    p.y = offsets[i-2] + (j-2)*axleY;
                    if (bike) opacity = j == 2 ? .84f : .51f;
                    else opacity = j == 2 ? .53f : .66f;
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
    fixedTrim(body,model);
    if (s.bike) {
        saddle(body,s);
        const Geo on{result.rider},legs[]{on,on,on,on,on,on};
        rider(on,on,on,legs,s);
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
    if (finish) {
        const RGB color = paintColor(player.model,finish);
        for (auto& vertex : hardware.vertices)
            if (vertex.mat.color == s.color) vertex.mat.color = color;
    }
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

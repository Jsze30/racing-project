#include "NSMesh.h"

namespace night {
namespace {

void playerLights(std::vector<Lamp>& lamps, const Vehicle& v, const Frame& body) {
    // Positive-side optical centers, just beyond the bezels. The switched
    // lens surfaces themselves are part of movingParts.
    const Spec& s = spec(v.model);
    for (float side : {-1.f,1.f}) {
        const V3 head = s.head;
        // Each 12 degree cone covers 0.137 sr, about 12,000 cd per lamp.
        const V3 aim = unit(body.vector({1,.016f*side,-.029f}));
        lamps.push_back({body.point({head.x,side*head.y,head.z}),0xfff2de,90,1650*v.damage.transmission({head.x,side*head.y}),aim,12});
    }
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

// Subpixel strips can miss every sample on a distant car. Spread the
// existing bumper lenses in their own plane and soften peak radiance.
// Keep the center stop lamp on the rear glass and leave road beams alone.
void streetOptics(Mesh& mesh, const TrafficCar& car, const Frame& frame, double time, float d2, int detail) {
    const float start = detail ? 90.f : 160.f;
    if (d2 <= start*start) {
        trafficOptics({mesh,frame},car,time);
        return;
    }
    const float fill = smooth(start,detail ? 350.f : 510.f,std::sqrt(d2));
    const float radiance = 1.f/(1.f+fill);
    const auto& s = car.chassis();
    const auto first = mesh.vertices.size();
    trafficOptics({mesh},car,time);
    for (auto& v : std::span(mesh.vertices).subspan(first)) {
        V3 p = v.p;
        if (std::abs(p.x) > .5f*s.length) {
            const V3 socket = p.x > 0 ? s.head : s.stop;
            // Leave room for the indicator and the top of the bumper.
            const float side = p.y > 0 ? 1.f : -1.f;
            p.y += side*fill*clamp(.8f*(std::abs(p.y)-socket.y),-.14f,.02f);
            p.z += fill*clamp(3.f*(p.z-socket.z),-.15f,.02f);
            v.mat.glow *= radiance;
        }
        v.p = frame.point(p);
        v.n = frame.vector(v.n);
    }
}

std::size_t streetTraffic(Tile& out, const City& city, const Traffic& traffic,
                          const Vehicle& player, double time, int detail, const Frame& eye, float horizontalFov,
                          std::span<std::pair<const TrafficCar*,Frame>> nearCars,float wet) {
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
    // Keep the rolling wheels on both presets while their spokes resolve.
    const float close = detail == 0 ? 46.f : 21.f;
    // Pick rigid cars in the output span before batching. Keep traffic order
    // and evict the last of equally distant cars only on overflow.
    std::size_t selected = 0;
    if (!nearCars.empty()) {
        for (const TrafficCar& car : traffic.cars) {
            const float d2 = len2(car.p-focus);
            if (d2 >= close*close || atLens(car)) continue;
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
        if (atLens(car)) continue;
        const Frame frame = trafficFrame(city,car);
        const int level = d2 < close*close ? 0 : d2 < 500*500 ? 1 : 2;
        if (car.damage.heat>0 && d2<80.f*80.f) {
            trafficWreck({out.mesh},car,frame,eye,time,detail);
            const float fire=smooth(.7f,.95f,car.damage.heat)*smooth(52.f,30.f,std::sqrt(d2));
            if (fire>0) {
                const auto& s=car.chassis();
                const V3 flame=frame.point({.32f*s.length*car.damage.heatEnd,0,.95f*s.height});
                out.lights.push_back({flame,0xff812d,6.8f,(2000+350*std::sin(float(time*23)+car.id))*fire});
            }
        }
        if (placed < selected && nearCars[placed].first == &car) {
            // The renderer keeps rigid transforms for these cars between frames.
            nearCars[placed++].second = frame;
        } else {
            if (car.damage.revision) {
                Mesh shell, lid;
                trafficBody(shell,lid,car,time,level);
                out.mesh.append(shell,frame);
                if (!lid.empty() && car.damage.hoodAge<Damage::panelLife)
                    out.mesh.append(lid,car.damage.hood(car.chassis()));
            } else {
                out.mesh.append(cachedShell(car,level),frame);
                streetOptics(out.mesh,car,frame,time,d2,detail);
            }
            if (level == 0) {
                int mount=0;
                for (const Frame& wheel : trafficWheelFrames(car,frame))
                    out.mesh.append(trafficWheel(car.style,car.flatAtMount(mount++)),wheel);
            }
        }
        if (d2 < 95.f*95.f)
            contactPatch({out.mesh,frame},city,car.style == 1 ? 4.8f : 4.1f,1.8f);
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
    if (s.bike) rider(body,s);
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
    return v.body().compose(pose({x, y, radius + w.travel}, w.steer));
}

Frame wheelFrame(const Vehicle& v, int wheelIndex) {
    // Positive forward spin carries the top of the tire toward +X, which
    // is negative pitch. Spin around the steered axle, never the chassis.
    const Frame spin = pose({},0,-v.wheels[wheelIndex].spin);
    return wheelCarrier(v,wheelIndex).compose(spin);
}

std::size_t movingScene(Tile& out, Mesh& hardware, const City& city, const Vehicle& player, const Traffic& traffic,
                        double time, bool cockpit, int detail, int finish, const Frame& eye, float horizontalFov,
                        std::span<std::pair<const TrafficCar*,Frame>> nearCars,float wet,float daylight) {
    const Geo body{hardware,player.body()};
    const Spec& s = spec(player.model);
    contactPatch({out.mesh,pose(player.p,player.yaw)},city,s.length,s.width,&player);
    movingParts(body,player,time);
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
    arenaMotion(out.mesh,player.p,time,detail,daylight);
    streetLife(out.mesh,city,player.p,time,detail);
    for (const Breakage& hit : traffic.broken) {
        const float d = len2(hit.source.base - eye.origin);
        if (d > 160.f * 160.f) continue;
        const int lod = detail || d > 55.f * 55.f;
        switch (hit.source.fixture) {
            case Fixture::Streetlamp: brokenLamp({out.mesh}, hit, lod); break;
            case Fixture::Hydrant: brokenHydrant({out.mesh}, hit, lod); break;
            case Fixture::StopSign: brokenStopSign({out.mesh}, hit, lod); break;
            default: brokenStreetProp({out.mesh}, city, hit, lod);
        }
    }
    roadMist(out.mesh,city,player,time,detail,wet,cockpit ? nullptr : &eye,daylight);
    return streetTraffic(out,city,traffic,player,time,detail,eye,horizontalFov,nearCars,wet);
}

} // namespace night

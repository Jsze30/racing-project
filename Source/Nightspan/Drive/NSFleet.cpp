#include "NSDockLife.h"
#include "NSMesh.h"
#include <map>

namespace night {
namespace {

void playerLights(std::vector<Lamp>& lamps, const Vehicle& v, const Frame& body) {
    // Both low beams share one light ahead of the nose. The material of the beam counts on its height above the road.
    const Spec& s = spec(v.model);
    const V3 head = s.head;
    const float left = v.damage.transmission({head.x,-head.y}), right = v.damage.transmission({head.x,head.y});
    const float shift = head.y*(right-left)/std::max(left+right,.01f); // Toward the lamp that still works.
    // Bias the beam a few degrees toward the path during slip. Keep the mount on the nose even in a drift.
    const float swivel = v.freeMotion() || v.overboard || v.onLoop() ? 0.f
        : -.35f*smooth(3.f,12.f,v.speed())*clamp(v.tail(),-radians(10),radians(10));
    lamps.push_back({body.point({.5f*s.length+.05f,shift,1.2f}),0xfff2de,85,110*(left+right),rotateZ(body.x,swivel),42});
    const V3 stop = s.stop;
    if (v.gear > 0 || v.braking) {
        for (float side : {-1.f,1.f}) {
            lamps.push_back(tailHaze(body,{stop.x,side*stop.y,stop.z},(v.braking ? 1.f : .33f)*v.damage.transmission({stop.x,side*stop.y})));
            if (v.onLoop()) {
                Lamp& haze=lamps.back();
                haze.p+=(body.z-Up)*.5f;
                haze.direction=unit(-body.x-.84f*body.z);
            }
            if (stop.y == 0) break;
        }
    }
    if (v.gear < 0 && !s.bike)
        lamps.push_back({body.point({stop.x,0,stop.z}),0xfff6e8,9,285*v.damage.transmission({stop.x,0}),unit(-body.x-.46f*body.z),49});
}

} // namespace

// The red haze of a tail lamp on the road: it starts below the bumper and fades out over 4 m. From the lens itself it would
// have an edge, so it comes from half a meter above. The lens already mirrors in the road, and this must not do so again.
Lamp tailHaze(const Frame& body, V3 lens, float level) {
    return {body.point(lens)+Up*.5f,0xff1a0c,5.5f,80*level,unit(-body.x-.84f*Up),80,0,.018f};
}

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
                const float gap = p.z-city.tireHeight(p,city.sample(p,car->road),0);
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
            // Above the glowing marks of the garages and race starts, which would shine up to the sills otherwise.
            const auto k = g.vertex({p.x,y,.030f+lerp(axleHeight(0,y),axleHeight(1,y),t)},Up,{},{0x05040c,1,0,opacity,Surface::Shade});
            if (!i || !j) continue;
            g.face(k-across-1,k-1,k);
            g.face(k-across-1,k,k-across);
        }
    }
}

std::size_t streetTraffic(const City& city, const Traffic& traffic, V3 focus, const Frame& eye,
                          std::span<std::pair<const TrafficCar*,Frame>> cars) {
    std::size_t placed = 0;
    // A car that reaches the lens would fill the picture from the inside.
    auto atLens = [&](const TrafficCar& car) {
        return len2(car.p-eye.origin) < 36.f && covers(trafficFrame(city,car),
            {2*car.halfLength(),2*car.halfWidth(),car.height()},eye.origin,.4f);
    };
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
        if (placed == cars.size()) break;
        if (atLens(car)) continue;
        const float d2 = len2(car.p-focus);
        if (d2 >= reach) continue;
        const float scale = Traffic::scale(std::sqrt(d2));
        if (scale < .01f) continue;
        Frame frame = trafficFrame(city,car);
        for (V3* axis : {&frame.x,&frame.y,&frame.z}) *axis *= scale;
        cars[placed++] = {&car,frame};
    }
    return placed;
}

namespace {
void trafficEffects(Tile& out, const City& city, const Vehicle& player, double time, int detail, const Frame& eye,
                    std::span<const std::pair<const TrafficCar*,Frame>> cars, float wet, float daylight) {
    const V3 focus = player.p;
    // Budget road beams and brake spill for the closest cars.
    constexpr float range = 65;
    // Search beyond the pool so challengers enter the fade smoothly.
    constexpr float blendRange = 30.f;
    constexpr float searchRange = range + blendRange;
    auto eligible = [](V3 delta) {
        return len2(delta) < searchRange*searchRange && std::abs(delta.z) <= 4.f + .08f*len(delta.xy());
    };
    std::array<std::pair<float,const TrafficCar*>,4> nearest{};
    const int count = detail == 0 ? 3 : 1;
    for (const auto& [seen,frame] : cars) {
        const TrafficCar& car = *seen;
        const V3 delta = car.p-focus;
        const float d2 = len2(delta);
        if (d2<80.f*80.f && (car.damage.heat>0 || car.damage.exploded())) {
            trafficWreck({out.mesh},city,car,frame,eye,time,detail,daylight);
            if (Lamp fire=fireLight(car.chassis(),car.damage,frame,time+car.id,true); d2<52.f*52.f && fire.power>0 && !car.damage.exploded()) {
                fire.power*=smooth(52.f,30.f,std::sqrt(d2));
                out.lights.push_back(fire);
            }
        }
        if (Lamp flare=fireLight(car.chassis(),car.damage,frame,time,true); car.damage.exploded() && flare.power>0) out.lights.push_back(flare); // Seen from afar.
        if (d2 < 95.f*95.f) // The shade stays on the road when a car lies on its side or roof.
            contactPatch({out.mesh,car.rolled() || car.rise!=0 ? pose({car.p.xy(),city.tireHeight(car.p,city.sample(car.p,car.road),0)},car.yaw) : frame},city,car.style == 1 ? 4.8f : 4.1f,1.8f);
        glare({out.mesh},city,car.chassis(),car.damage,frame,eye,car.road,car.braking,1-daylight,wet);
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
            for (const auto& entry : cars) {
                const TrafficCar& other = *entry.first;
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
}

// The floor pan is thin enough to show from behind and above. Black metal reflects nothing, as under a real car.
void darkFloor(Mesh& body) {
    for (Vertex& v : body.vertices)
        if (v.mat.surface == Surface::Plain && v.n.z < -.9f && v.p.z < .25f) v.mat.color = 0, v.mat.metal = 1;
}

// What one sees of a car on its roof: plates on the floor, the arms of the wheels and what drives them.
// It stays short of the bumpers and a few centimeters below the floor, where nobody sees it on the road.
float underbody(Mesh& body, const Spec& s) {
    // How high the car's lowest face is over a point of the road.
    const auto under = [&](V2 at) {
        float low = 1;
        for (std::size_t i = 0; i < body.indices.size(); i += 3) {
            const V3 a = body.vertices[body.indices[i]].p, b = body.vertices[body.indices[i+1]].p, c = body.vertices[body.indices[i+2]].p;
            if (std::min({a.z,b.z,c.z}) >= low) continue;
            const float area = cross((b-a).xy(),(c-a).xy());
            if (std::abs(area) < 1.e-8f) continue;
            const float u = cross(at-a.xy(),(c-a).xy())/area, v = cross((b-a).xy(),at-a.xy())/area;
            if (u >= 0 && v >= 0 && u+v <= 1) low = std::min(low,a.z+u*(b.z-a.z)+v*(c.z-a.z));
        }
        return low;
    };
    constexpr Mat pan{0x33383d,.62f,.25f}, rib{0x4a5056,.55f,.4f}, cast = steel(0x70757a,.52f), arm = steel(0x4f555b,.5f), pipe = steel(0x85715f,.45f);
    const float axle = .5f*s.wheelbase, floor = std::min(under({0,.01f}),under({0,.2f*s.width}));
    const float from = -axle+s.rearRadius+.10f, to = axle-s.frontRadius-.10f;
    Mesh parts;
    Geo g{parts};
    const bool ahead = s.frontWeight >= .5f; // Where the engine sits.
    for (int i = 0; i < 3; ++i) {
        const float length = (to-from)/3, x = from+(i+.5f)*length;
        for (float side : {-1.f,1.f}) {
            const auto edge = [&](float reach) { return std::array{under({x-.45f*length,side*reach}),under({x,side*reach}),under({x+.45f*length,side*reach})}; };
            float reach = .37f*s.width;
            while (reach > .25f*s.width && std::ranges::max(edge(reach)) > .3f) reach -= .02f; // Within a narrow waist.
            const float wide = reach-.15f*s.width, y = side*(reach-.5f*wide), z = std::min(std::ranges::min(edge(reach-.01f)),under({x,y}))-.004f;
            g.box({x,y,z},{length-.016f,wide,.010f},pan);
            for (float t : {-.25f,.25f}) g.box({x+t*length,y,z-.008f},{.05f,.8f*wide,.008f},rib);
        }
    }
    if (s.electric) {
        // The battery is one flat case. Its coolant and its cables run along the middle.
        g.box({.5f*(from+to),0,floor-.008f},{to-from,.25f*s.width,.016f},cast);
        for (float y : {-.05f,.05f}) g.tube({from,y*s.width,floor-.020f},{to,y*s.width,floor-.020f},.012f,{0xc4662a,.5f},6);
    } else {
        g.box({.5f*(from+to),0,floor-.004f},{to-from,.25f*s.width,.008f},steel(0x5a5f64,.55f));
        const bool single=s.model==Model::Civic || s.model==Model::Vale || s.model==Model::Alder;
        for (float side : {-1.f,1.f}) {
            if (single && side<0) continue;
            const float y=side*.055f*s.width;
            const V3 can{-axle-.22f,side*.16f*s.width,floor+.045f};
            g.tube({everyday(s.model) ? can.x : -axle-.05f,y,floor-.014f},
                   {ahead ? axle-.35f : from+.75f,y,floor-.014f},.030f,pipe,8);
            g.cone(can-V3{0,.13f*s.width,0},can+V3{0,.13f*s.width,0},.085f,.085f,pipe,14);
            if (s.outlet > 0) g.tube(can,{s.tailpipe.x+.10f,side*s.tailpipe.y,s.tailpipe.z},.8f*s.outlet,pipe,8);
        }
        const float x = ahead ? axle-.45f : from+.42f;
        g.box({x,0,floor-.022f},{.62f,.23f*s.width,.044f},cast);
        for (int i = 0; i < 6; ++i) g.box({x-.25f+.1f*i,0,floor-.047f},{.014f,.21f*s.width,.010f},cast);
    }
    for (float end : {-1.f,1.f}) {
        const float x = end*axle, radius = end > 0 ? s.frontRadius : s.rearRadius, z = floor-.014f, share = end > 0 ? s.driveFront : 1-s.driveFront;
        for (float t : {-.21f,.21f}) g.box({x+t,0,z},{.055f,.40f*s.width,.028f},arm);
        for (float side : {-1.f,1.f}) {
            const V3 joint{x,side*(.5f*s.track-.15f),floor+.01f};
            for (float t : {-.21f,.21f}) g.beam({x+t,side*.18f*s.width,z},joint,.038f,.024f,arm);
            g.cone(joint-Up*.03f,joint+Up*.03f,.035f,.028f,cast,8);
            if (end > 0) g.tube({x-.13f,side*.14f*s.width,z-.012f},{x-.10f,side*(.5f*s.track-.14f),z},.011f,cast,6);
            if (share > 0) g.tube({x,side*.2f,radius},{x,side*(.5f*s.track-.12f),radius},.024f,arm,8);
        }
        if (share > 0) g.cone({x,-.17f,floor+.075f},{x,.17f,floor+.075f},.105f,.105f,cast,14);
    }
    // Some floors end behind the axle and let the sky through.
    if (under({-axle-.32f,.05f}) > .4f) g.box({-axle-.30f,0,floor+.14f},{.62f,.46f*s.width,.02f},{0,.9f,1});
    // Through a window above the engine one looks down on their backs, and not between them onto the road.
    const float high = floor+.012f, deep = .25f*s.width;
    g.quad({-axle-.40f,-deep,high},{to,-deep,high},{to,deep,high},{-axle-.40f,deep,high},arm);
    for (Vertex& v : parts.vertices) if (v.n.z > .9f) v.mat.color = 0, v.mat.metal = 1;
    body.append(parts);
    return floor;
}

// The tail lamps redden the bodywork around them. How much of their light reaches a corner lies in its shelter, as a root,
// and the scene says how bright they are.
void lampGlow(Mesh& body, const Spec& s) {
    struct Lens { V3 p{}, n{}; float area = 0; };
    std::map<std::pair<int,int>,Lens> cells;
    const Mesh& lit = rivalLamps(s.model,true);
    for (std::size_t i = 0; i < lit.indices.size(); i += 3) {
        const V3 a = lit.vertices[lit.indices[i]].p, b = lit.vertices[lit.indices[i+1]].p, c = lit.vertices[lit.indices[i+2]].p;
        const V3 across = .5f*cross(b-a,c-a), mid = (a+b+c)/3;
        const float area = len(across);
        Lens& lens = cells[{int(std::round(mid.y/.12f)),int(std::round(mid.z/.10f))}];
        lens.p += mid*area; lens.n += across; lens.area += area;
    }
    for (auto& [cell,lens] : cells) if (lens.area > 0) lens.p = lens.p/lens.area;
    for (Vertex& v : body.vertices) {
        if (v.p.x > 1.2f-.5f*s.length || (v.mat.surface != Surface::Plain && v.mat.surface != Surface::Paint && v.mat.surface != Surface::Rubber)) continue;
        float light = 0;
        for (const auto& [cell,lens] : cells) {
            // A lens is round and lies in a hollow, so it also lights what is beside it.
            const V3 to = lens.p-v.p;
            const float square = len2(to)+.0009f, far = std::sqrt(square);
            light += std::max(0.f,.35f*lens.area-.65f*dot(lens.n,to)/far)*sat((dot(v.n,to)/far+.5f)/1.5f)/(Pi*square);
        }
        v.mat.shelter = std::uint8_t(255*std::sqrt(sat(light/TailGlow))+.5f);
    }
}

// The windows let one see who sits at the wheel, and the painted skin does not run on below them.
// Lamps, mirrors and the lid over an engine keep their dark glass.
void openWindows(Mesh& body,const Spec& s) {
    const float back=s.model==Model::Caldera ? -.9f : -2.f;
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
    // These bodies already have open cabins. Cutting vertically below the
    // glass would remove the recessed door skins and intake surrounds.
    if (s.model==Model::Monarch || s.model==Model::Relay) return;

    constexpr float cell=.1f;
    constexpr int side=40;
    std::array<std::vector<std::array<V3,3>>,side*side> above;
    const auto at=[](float along) {return std::clamp(int((along+.5f*side*cell)/cell),0,side-1);};
    const auto corners=[&](std::size_t i) {
        return std::array{body.vertices[body.indices[i]].p,body.vertices[body.indices[i+1]].p,body.vertices[body.indices[i+2]].p};
    };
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
    const bool pearl = model == Model::Alba || model == Model::Model3;
    const RGB colors[] = {spec(model).color, 0xf6b42e, 0x3784ed, 0x65d447,
                          0xc33286, pearl ? 0xcd291fU : 0xeeeae2U, 0x252a36};
    static_assert(std::size(colors) == FinishCount);
    return colors[finish >= 0 && finish < FinishCount ? finish : 0];
}

int rivalFinish(Model model,int finish,int pick,const std::array<bool,FinishCount>& used) {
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
    // Prefer one of the two most distinct colors, then the best unused one.
    if (pick%2) std::swap(order[0],order[1]);
    for (int paint:order) if (paint!=finish && !used[paint]) return paint;
    return order[0];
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
    case Model::Chiron: chiron(body,s,hood); break;
    case Model::Jesko: jesko(body,s,hood); break;
    case Model::Huayra: huayra(body,s,hood); break;
    case Model::LaFerrari: laFerrari(body,s,hood); break;
    case Model::Nevera: nevera(body,s,hood); break;
    case Model::Valkyrie: valkyrie(body,s,hood); break;
    case Model::AMGOne: amgOne(body,s,hood); break;
    case Model::McLarenF1: mclarenF1(body,s,hood); break;
    case Model::Revuelto: revuelto(body,s,hood); break;
    case Model::FordGT: fordGT(body,s,hood); break;
    case Model::GT3RS: gt3RS(body,s,hood); break;
    case Model::F40: f40(body,s,hood); break;
    case Model::GTR: gtR(body,s,hood); break;
    case Model::LFA: lfa(body,s,hood); break;
    case Model::H2R: h2R(body,s); break;
    case Model::Panigale: panigale(body,s); break;
    case Model::M1000RR: m1000RR(body,s); break;
    case Model::R1M: r1M(body,s); break;
    case Model::Fireblade: fireblade(body,s); break;
    case Model::RSV4: rsv4(body,s); break;
    case Model::GSXR: gsxr(body,s); break;
    case Model::Hayabusa: hayabusa(body,s); break;
    case Model::ZX14: zx14(body,s); break;
    case Model::SuperDuke: superDuke(body,s); break;
    case Model::Streetfighter: streetfighter(body,s); break;
    case Model::SpeedTriple: speedTriple(body,s); break;
    case Model::Brutale: brutale(body,s); break;
    case Model::Ego: ego(body,s); break;
    case Model::Lightning: lightning(body,s); break;
    case Model::H2SX: h2SX(body,s); break;
    case Model::Diavel: diavel(body,s); break;
    case Model::Rocket: rocket(body,s); break;
    case Model::S1000XR: s1000XR(body,s); break;
    case Model::SuperAdventure: superAdventure(body,s); break;
    case Model::Civic: civic(body,s,hood); break;
    case Model::RAV4: rav4(body,s,hood); break;
    case Model::Model3: model3(body,s,hood); break;
    case Model::Vale: vale(body,s,hood); break;
    case Model::Alder: alder(body,s,hood); break;
    case Model::Headland: headland(body,s,hood); break;
    }
    fixedTrim(body,s);
    if (s.bike) {
        saddle(body,s);
        const Geo on{result.rider},legs[]{on,on,on,on,on,on};
        rider(on,on,legs,s);
    }
    else {
        darkFloor(result.body);
        const float floor = underbody(result.body,s);
        // Everyday cars already have open shells and individually tinted panes, including the hatch.
        if (!everyday(model)) openWindows(result.body,s);
        const std::size_t own = result.body.vertices.size();
        occupied(body,s,finish);
        for (std::size_t i = own; i < result.body.vertices.size(); ++i) // A deep seat ends at the floor.
            result.body.vertices[i].p.z = std::max(result.body.vertices[i].p.z,floor+.012f);
    }
    lampGlow(result.body,s);
    // A separate hood is requested only to rebuild a damaged shell.
    if (hood) return result;
    if (!further) cabin({result.cockpit},s);
    for (int i = 0; i < 4; i += s.bike ? 2 : 1)
        wheel({result.wheels[i]},s,i < 2,i % 2 == 0,false,&result.rings[i]);
    return result;
}

float tailLevel(const Vehicle& v, bool dark) {
    const V3 stop = spec(v.model).stop;
    const float whole = .5f*(v.damage.transmission({stop.x,-stop.y})+v.damage.transmission(stop.xy()));
    return whole*(v.braking ? 1.f : dark ? .3f : 0.f);
}

Frame localWheelCarrier(const Vehicle& v, int i) {
    const Spec& s = spec(v.model);
    const Wheel& w = v.wheels[i];
    const bool front = i < 2;
    const float x = (front ? .5f : -.5f) * s.wheelbase;
    const float y = (i % 2 ? .5f : -.5f) * s.track;
    const float radius = front ? s.frontRadius : s.rearRadius;
    // The body origin is on the ground. The suspension solver already includes
    // the effect of the rounded tire section in travel when a bike leans.
    // At speed a few degrees turn a car hard. They are shown larger, so that its wheels are seen to turn.
    const float shown = s.bike ? w.steer : clamp(w.steer * lerp(1.f, 2.4f, smooth(8.f, 38.f, std::abs(v.speed()))), -std::max(.7f, std::abs(w.steer)), std::max(.7f, std::abs(w.steer)));
    const Frame hub = pose({x, y, radius + w.travel}, shown);
    return s.bike ? hub : hub.compose(v.damage.lame({x,y},i));
}

Frame wheelCarrier(const Vehicle& v, int i) {
    return v.body().compose(localWheelCarrier(v,i));
}

Frame wheelFrame(const Vehicle& v, int wheelIndex) {
    if (const int part = Damage::Corner+wheelIndex; v.damage.detached(part)) return v.damage.panel(spec(v.model),part);
    // Positive forward spin carries the top of the tire toward +X, which
    // is negative pitch. Spin around the steered axle, never the chassis.
    const Frame spin = pose({},0,-v.wheels[wheelIndex].spin);
    return wheelCarrier(v,wheelIndex).compose(spin);
}

void movingScene(Tile& out, Mesh& hardware, const City& city, const Sea& sea, const Vehicle& player, const Traffic& traffic,
                 double time, bool cockpit, int detail, int finish, const Frame& eye,
                 std::span<const std::pair<const TrafficCar*,Frame>> cars,float wet,float daylight,bool plane,
                 const People& people,People& met,float late) {
    const Geo body{hardware,player.body()};
    const Spec& s = spec(player.model);
    if (!plane) {
        const bool drawn = cockpit || player.wreck.drawn();
        if (drawn && !player.onLoop()) contactPatch({out.mesh,pose(player.p,player.yaw)},city,s.length,s.width,&player);
        movingParts(body,player,daylight<.5f);
        if (cockpit || s.bike) liveCabin(body,player,cockpit);
        if (s.bike) bikeSuspension(body,player);
        // The cached mudguards, cockpit and moving aero use the factory enamel.
        // Refinish the player's copy, leaving the shared parts and traffic untouched.
        if (finish) repaint(hardware,s.color,paintColor(player.model,finish));
        playerLights(out.lights,player,body.frame);
        if (player.exhaustPulse>0 && !s.electric && s.model!=Model::GoldWing && s.model!=Model::Kite &&
            s.model!=Model::Gannet && s.model!=Model::Tern)
            exhaust(body,player,time);
        if (!drawn) hardware = {}; // Its lamps, mirrors and wings flash with the body.
        if (!cockpit && drawn) nitroJet(out,player,eye,time);
        crashDebris({out.mesh},city,s,player.damage,body.frame,player.velocity,paintColor(player.model,finish),eye,time,detail == 0,daylight);
        if (const Lamp fire = fireLight(s,player.damage,body.frame,time,false); fire.power>0) out.lights.push_back(fire);
    }
    signalGeometry(out.mesh,city,player.p,time);
    cityMotion(out.mesh,city,sea,player.p,time,detail,daylight);
    landmarkMotion(out.mesh,city,player.p,time,detail);
    crossingMotion(out.mesh,city,player.p,time,detail);
    arenaMotion(out.mesh,player.p,time,detail,daylight);
    westsideMotion(out.mesh,player.p,time,detail);
    dock::dockMotion(out.mesh,city,sea,player.p,time,detail,daylight,people,met);
    eastsideMotion(out.mesh,city,player.p,time,detail,daylight);
    streetLife(out.mesh,city,{.p=player.p,.half={.5f*s.length,.5f*s.width},.yaw=player.yaw},time,detail,eye,people,met,late);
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
    if (!plane) roadMist(out.mesh,city,player,time,detail,cockpit ? nullptr : &eye,daylight);
    // Loose debris can be in view even when its car is out of the picture. Only the body can steam or scrape.
    for (const TrafficCar& car : traffic.cars) if (car.damage.live()) {
        const bool drawn = std::ranges::any_of(cars,[&](const auto& entry) { return entry.first == &car; });
        crashDebris({out.mesh},city,car.chassis(),car.damage,trafficFrame(city,car),car.velocity,car.color,eye,time,detail == 0,daylight,drawn);
    }
    trafficEffects(out,city,player,time,detail,eye,cars,wet,daylight);
}

} // namespace night

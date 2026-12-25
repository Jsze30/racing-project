#include "NSMesh.h"
#include "NSSpeedway.h"

namespace night {
namespace {

// Two rings taper radiance (Spill) or opacity (Shade) to zero at the rim.
void wisp(Geo g, V3 center, V3 across, V3 rise, RGB tintColor, float glow, Surface surface=Surface::Spill) {
    if (glow < .001f) return;
    constexpr float d = .70710678f;
    constexpr V2 rim[] = {{1,0},{d,d},{0,1},{-d,d},{-1,0},{-d,-d},{0,-1},{d,-d}};
    const V3 normal = unit(cross(across,rise));
    auto vertex = [&](V2 uv, float weight) {
        return g.vertex(center + across*uv.x + rise*uv.y, normal,
                        V2{.5f,.5f} + .5f*uv, {tintColor,.5f,0,glow*weight,surface});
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

} // namespace

// Project the three radii of a puff onto one eye-facing ellipse. A long
// wake seen end-on still has a cross section, even directly above a wheel.
void vapor(Geo g, const Frame* eye, V3 center, V3 span, V3 trail, V3 lift,
           RGB color, float energy, Surface surface) {
    if (!eye) {
        wisp(g,center,span,lift+trail,color,energy,surface);
        return;
    }
    const V3 offset = center-eye->origin;
    const float depth = dot(offset,eye->x);
    if (depth <= .3f || energy < .001f) return;
    const V3 ray = unit(offset);
    const V3 lateral = unit(cross(eye->z,ray));
    const V3 upright = cross(ray,lateral);
    const V3 x{dot(lateral,span),dot(lateral,trail),dot(lateral,lift)};
    const V3 y{dot(upright,span),dot(upright,trail),dot(upright,lift)};
    // Keep the projected shear on banked roads. Reverse the horizontal
    // axis so the face and normal point back towards the viewer.
    const float width = len(x);
    if (width < .001f) return;
    const float shear = dot(x,y)/width;
    const float height = std::sqrt(std::max(0.f,len2(y)-shear*shear));
    if (height < .001f) return;
    const float radius = std::max(width,len(y));
    energy *= smooth(.3f+.5f*radius,.85f+1.6f*radius,depth);
    wisp(g,center,-lateral*width-upright*shear,upright*height,color,energy,surface);
}

namespace {

float cycle(double turns) {
    return float(turns - std::floor(turns));
}

// Keep a bright center with zero energy at both ends and along both edges.
// A drop narrower than a pixel still covers a sample as the camera moves.
void streak(Geo g, V3 center, V3 ray, V3 velocity, float depth, float glow, RGB color=0xc8e1f5) {
    const V3 normal = -unit(ray);
    const V3 side = cross(normal,velocity);
    const float speed = len(side);
    if (speed < .5f) return;
    const V3 across = side*(.0021f*depth/speed);
    const V3 along = velocity*std::min(.009f,.034f*depth/speed);
    // Spread the same light over a longer trace at speed.
    glow *= smooth(.5f,2.f,speed)*std::sqrt(9.f/std::max(9.f,speed));
    auto vertex = [&](V3 p, float weight) {
        return g.vertex(center+p,normal,{}, {color,.5f,0,glow*weight,Surface::Spill});
    };
    const auto hub = vertex({},1);
    vertex(along,0);
    vertex(across,0);
    vertex(-along,0);
    vertex(-across,0);
    for (unsigned i = 0; i < 4; ++i)
        g.face(hub,hub+1+i,hub+1+(i+1)%4);
}

void spark(Geo g, const Frame& eye, V3 p, V3 velocity, float heat) {
    const V3 ray = p-eye.origin;
    const float depth = dot(ray,eye.x);
    heat *= smooth(.6f,1.35f,depth);
    if (heat < .01f) return;
    const RGB color = mixColor(0xff5413,0xffce74,sat(heat));
    streak(g,p,ray,velocity,std::min(10.f,depth),heat*9.f,color);
}

void metalContact(Geo g, const Vehicle& v, const Frame& eye, double time, bool high) {
    const float hit = v.crashAge < .6f ? smooth(2.f,17.f,v.crashSpeed) : 0.f;
    const float grind = smooth(7.f,26.f,v.scrapeSpeed);
    if (!hit && !grind) return;
    const V3 inward{rotate(v.contactNormal,v.yaw),0};
    const V3 along = cross(Up,inward);
    const V3 arm{rotate(v.contactPoint,v.yaw),0};
    const float height = v.heave + v.body().vector({v.contactPoint,.48f}).z;
    const V3 source = v.p + arm + Up*clamp(height,.28f,.87f);
    const V3 motion = v.velocity + cross(Up,arm)*v.yawRate;
    // In the moving camera frame a chip keeps some of the contact speed.
    // Sweep the rest back down the wall, even when sliding in reverse.
    const float slide = clamp(dot(motion,along),-45.f,45.f);
    const int burst = hit > 0 ? 4 + int((high ? 14 : 6)*hit) : 0;
    const int rubbing = grind > 0 ? (high ? 12 : 6) : 0;
    for (int i = 0; i < burst+rubbing; ++i) {
        const bool scrape = i >= burst;
        const int j = scrape ? i-burst : i;
        Rng rng{mixBits(j + (scrape ? 0xac531u : 0x33bcau))};
        const float life = scrape ? rng.range(.18f,.28f) : rng.range(.16f,.35f);
        const float delay = j%3 ? rng.range(.004f,.028f) : 0.f;
        const float age = scrape ? life*cycle(time/life + rng.value()) : v.crashAge-delay;
        if (age < 0 || age >= life || age > v.crashAge) continue;
        const float strength = scrape ? grind : hit;
        const float sweep = scrape ? slide : clamp(v.crashSlide,-45.f,45.f);
        const float spread = scrape ? 1.8f : 4.f+7.f*hit;
        const float trail = sweep*rng.range(scrape ? .73f : .48f,.96f);
        const float run = rng.range(-spread,spread)-trail;
        const float deflect = rng.range(.05f,scrape ? .84f : 1.6f);
        const V3 velocity = along*run + inward*deflect + Up*rng.range(-.7f,scrape ? 4.8f : 7.f);
        const V3 p = source + along*rng.range(-.21f,.21f) + velocity*age - Up*(.5f*Gravity*age*age);
        const float fade = smooth(life,.36f*life,age)*smooth(.02f,.19f,p.z-v.p.z);
        spark(g,eye,p,velocity-Up*(Gravity*age),fade*std::sqrt(strength)*rng.range(.6f,1.3f));
    }

    if (v.crashSpeed <= 8.f || !hit || v.crashScale <= 0 || !v.damage.revision) return;
    // Two folded faces per piece catch the light as the bumper trim tumbles.
    const int pieces = 2 + int((high ? 6 : 3)*smooth(8,21,v.crashSpeed));
    for (int i = 0; i < pieces; ++i) {
        Rng rng{mixBits(i+0xc4415u)};
        const float age = v.crashAge;
        const float life = rng.range(.41f,.60f);
        const float size = rng.range(.033f,.085f)*smooth(life,life-.11f,age);
        if (size < .003f) continue;
        const float run = rng.range(-7.f,7.f)-.35f*clamp(v.crashSlide,-45.f,45.f);
        const float deflect = rng.range(-.15f,1.7f);
        const V3 velocity = along*run + inward*deflect + Up*rng.range(1.1f,4.6f);
        const V3 p = source + along*rng.range(-.2f,.2f) + velocity*age - Up*(.5f*Gravity*age*age);
        if (p.z < v.p.z+.05f) continue;
        const float yaw = rng.range(0,Tau)+age*12;
        const Frame spin = pose(p,yaw,age*rng.range(-25,25),age*14);
        const V3 a = spin.x*size, b = spin.y*(size*.56f);
        g.tri(p-a,p+a,p+b,i%2 ? steel(0xa5adb3) : rubber(0x302f34));
        g.tri(p+a,p-a,p-b+spin.z*(size*.4f),steel(0x56575a));
    }
}

// The bright root stays on the panel. A wave travels up each tongue,
// narrowing and cooling as it bends into the slipstream.
void flame(Geo g, V3 root, V3 span, V3 rise, float phase, float fire) {
    constexpr float level[] = {0,.18f,.42f,.69f,1};
    constexpr float width[] = {.54f,1.f,.83f,.44f,.06f};
    constexpr float light[] = {0,4.6f,3.f,1.04f,0};
    constexpr RGB color[] = {0xff7214,0xffcc63,0xff861e,0xff4608,0xff2503};
    const V3 normal = unit(cross(span,rise));
    for (unsigned j = 0; j < 5; ++j) {
        const float t = level[j];
        const float bend = std::sin(phase-5*t)*t + .36f*std::sin(phase*2-8*t)*t*t;
        const V3 center = root + rise*t + span*bend;
        const V3 edge = span*(width[j]*(1+.18f*std::cos(phase-7*t)));
        const Mat rim{0xff3905,.5f,0,0,Surface::Spill};
        const auto a = g.vertex(center-edge,normal,{},rim);
        g.vertex(center,normal,{},{color[j],.5f,0,light[j]*fire,Surface::Spill});
        g.vertex(center+edge,normal,{},rim);
        if (!j) continue;
        for (unsigned k = a; k < a+2; ++k) {
            g.face(k-3,k-2,k+1);
            g.face(k-3,k+1,k);
        }
    }
}

constexpr float smokeThreshold = .03f;

void engineSmoke(Geo g, const Spec& s, const Damage& damage, const Frame& body, V3 motion,
                 const Frame& eye, double time, bool high, bool traffic) {
    const float heat = damage.heat;
    const float end = damage.heatEnd;
    float depth = 0, side = 1;
    for (const auto& d : damage.dents) {
        if (d.center.x*end <= 0 || d.depth <= depth) continue;
        depth = d.depth;
        side = std::copysign(1.f,d.center.y);
    }
    // Traffic includes short bonnets and near-vertical rear doors. Vent
    // beyond the glass, at the belt line even on the tallest body.
    V3 vent{end*.32f*s.length,side*.16f*s.width,.65f*s.height};
    if (traffic) {
        vent.x = (end > 0 ? .40f : -.47f)*s.length;
        vent.z = std::min(vent.z,1.02f);
    }
    const V3 base = body.point(vent);
    const float distance2 = len2(base-eye.origin);
    const float proximity = smooth(80*80,55*55,distance2);
    if (!proximity) return;
    const V3 wind = V3{.21f,-.52f,0} - V3{motion.xy(),0};
    const V3 slipstream = wind*(2.3f/(5.f+len(wind)));
    V3 wake = slipstream;
    if (traffic) {
        // Deflect the low part of the plume around the cabin on a skid.
        const float inward = std::max(0.f,-end*dot(wake,body.x));
        wake += (body.x*end + body.y*(side*.35f))*inward;
    }
    const float scale = s.bike ? .67f : 1.f;
    const float soot = smooth(.24f,.94f,heat);
    const float smoke = smooth(smokeThreshold,.23f,heat)*(.26f+.39f*soot);
    const float fire = smooth(.7f,.95f,heat);
    const RGB tintColor = mixColor(0xe3e5e6,0x514d4a,soot);
    // Fade alternate samples without moving the surviving roots or
    // changing their phase. Distant wrecks keep three wisps and flames.
    const float extra = traffic ? smooth(high ? 36*36 : 20*20,high ? 18*18 : 9*9,distance2) : 1.f;
    const int step = extra > 0 ? 1 : 2;
    const int count = traffic ? 6 : (high ? 8 : 5);
    const float plumeHeight = scale*(1.55f+1.24f*soot);
    for (int i = 0; i < count; i += step) {
        const float age = cycle(time*.89 + float(i)/count);
        const float curl = std::sin(7*age+2.4f*i);
        const float width = scale*(.19f+age*(.38f+.35f*soot))*(1+.16f*curl);
        const float clearance = vent.z + age*plumeHeight - s.height;
        const V3 drift = traffic ? lerp(wake,slipstream,smooth(-.18f,.56f,clearance)) : wake;
        const V3 lift = Up*plumeHeight + drift*(.58f+.42f*age);
        const V3 p = base + lift*age + body.y*(age*.21f*curl);
        const float fade = smooth(0,.15f,age)*smooth(1,.48f,age);
        const RGB color = mixColor(tintColor,0xf78d49,fire*smooth(.5f,.05f,age));
        const float weight = i%2 ? extra : 2.f-extra;
        vapor(g,&eye,p,body.y*width,body.x*width,Up*width+lift*.12f,color,
              proximity*smoke*fade*(6.f/count)*weight,Surface::Shade);
    }
    if (!fire) return;
    const int tongues = traffic ? 5 : (high ? 7 : 4);
    const float spread = traffic ? lerp(1.95f,1.32f,extra) : (high ? 1.f : 1.6f);
    const V3 stagger = body.x*(traffic ? end*.05f : .09f);
    for (int i = 0; i < tongues; i += step) {
        const float lane = float(i)/(tongues-1)-.5f;
        const float phase = Tau*cycle(time*(2.6+.27*i)+.38*i);
        const float flicker = .16f*std::sin(phase)+.09f*std::sin(phase*2+1.4f*i);
        const float size = scale*(.52f+.48f*fire)*(1.f-.67f*std::abs(lane)+flicker);
        const V3 root = base + body.y*(lane*s.width*.32f) + (i%2 ? -stagger : stagger) - Up*.1f;
        const V3 offset = root-eye.origin;
        const float fade = smooth(.35f+.65f*size,.9f+1.45f*size,dot(offset,eye.x));
        if (!fade) continue;
        // Keep each root fixed in the bay. Restore just the height lost
        // to foreshortening when the chase camera climbs a wall.
        const V3 ray = unit(offset);
        const V3 across = unit(cross(ray,eye.z));
        const V3 upright = cross(across,ray);
        const float height = i%2 ? 1.13f : .84f;
        V3 rise = Up*height + wake*.42f;
        rise += upright*std::max(0.f,.82f*height-dot(rise,upright));
        const float width = (i%2 ? .15f : .22f)*spread;
        flame(g,root,across*(size*width),rise*size,phase,proximity*fire*fade*(i%2 ? extra : 1.f));
    }
    if (!extra) return;
    const int sparks = traffic ? (high ? 4 : 2) : (high ? 8 : 4);
    for (int i = 0; i < sparks; ++i) {
        const float age = cycle(time*(1.13+.11*i)+.38*i);
        const V3 lift = (Up*(1.32f+.09f*i)+body.y*(.51f*std::sin(4.2f*i))+wake)*scale;
        const V3 p = base + lift*age + body.y*(.2f*std::cos(7*age+i));
        const V3 velocity = (lift-body.y*(1.4f*std::sin(7*age+i)))*(1.13f+.11f*i);
        spark(g,eye,p,velocity,proximity*fire*smooth(0,.18f,age)*smooth(1,.34f,age)*.72f*extra);
    }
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
    if (city.garageCover(p) > 0) return true;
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

void tireSmoke(Geo g, const Frame* eye, V3 contact, V3 trail, V3 across, V3 outward,
               double time, int count, int i, float energy) {
    // A short wake follows the patch without storing particles between
    // frames. Keep the front wisps low as they pass the cockpit.
    const bool rear = i >= 2;
    const float height = rear ? .62f : .23f;
    for (int j = 0; j < count; ++j) {
        const float age = cycle(time*2.6 + float(j)/count + .37f*i);
        const float curl = std::sin(5*age + j*2.4f + i);
        const float lift = .065f + height*age*(1.25f-.25f*age);
        const V3 drift = outward*(.06f+.54f*age) + across*(.21f*age*curl);
        const V3 center = contact + trail*age + drift + Up*lift;
        const V3 width = across*(.19f+(rear ? .62f : .43f)*age);
        const V3 stretch = trail*(.12f+.09f*age) + cross(Up,across)*.11f;
        const V3 rise = Up*lift + across*(.12f*curl);
        const float fade = smooth(0,.15f,age)*smooth(1,.29f,age);
        vapor(g,eye,center,width,stretch,rise,0xd5d9df,energy*fade*((rear ? 1.f : .3f)/count));
    }
}

void tireMist(Geo g, const City& city, const Vehicle& v, double time, int count, float wet, const Frame* eye, float daylight) {
    if (v.parking) return;
    const float proximity = eye ? smooth(60*60,40*40,len2(v.p-eye->origin)) : 1.f;
    if (!proximity) return;
    const float speed = len(v.velocity.xy());
    const Spec& s = spec(v.model);
    const V2 forward = dir(v.yaw), lateral = right(forward);
    const float force = smooth(6,28,speed);
    const bool wading = speedway::lakeDepth(v.p.xy()) > 0;
    if (wading) wet = 1;
    for (int i = 0; i < 4; i += s.bike ? 2 : 1) {
        const Wheel& w = v.wheels[i];
        if (!w.contact) continue;
        const bool front = i < 2;
        const bool spray = !front && wet > 0 && force > 0;
        // Require both breakaway and appreciable sliding speed. High road
        // speed alone can produce several m/s of slip under normal power.
        const float scrub = std::max(std::abs(w.slip)/s.slipRatio,
                                     std::abs(w.slide)/(front ? s.frontSlip : s.rearSlip));
        const float rearSlip=front ? 0.f : s.bike ?
            smooth(.08f,.24f,std::abs(w.slide))*smooth(.01f,.15f,v.driftTime) :
            smooth(.12f,.32f,std::abs(w.slide))*v.accelDemand;
        float heat = smooth(1.9f-.55f*rearSlip,3.8f-.48f*rearSlip,scrub);
        if (!spray && !heat) continue;
        const float side = s.bike ? 0.f : (i%2 ? 1.f : -1.f);
        const float offset = s.bike ? s.bikeSection(front)*std::sin(v.roll) : .5f*side*s.track;
        const V2 arm = lateral*offset + forward*((front ? .5f : -.5f)*s.wheelbase);
        const V3 patch = v.p + V3{arm,0};
        Hit hit = city.sample(patch,v.road);
        const bool paved = hit.valid() && hit.distance <= hit.halfWidth && std::abs(hit.groundZ-patch.z) < 1.f;
        // Runways, aprons and garage decks carry smoke and spray without a road.
        if (!paved && (patch.y <= CityEdge || waterAt(patch.xy()))) continue;
        V2 grade = contactGrade(hit);
        if (!paved) hit.groundZ = city.driveHeight(patch,hit,&grade);
        if (wading) { hit.groundZ = speedway::Paving; grade = {}; } // Off the water, not off the bed.
        const float moisture = wet*(paved ? city.rainExposure(city.roads[hit.road],hit.s) : city.garageCover(patch) > 0 ? 0.f : 1.f);

        // Follow the contact plane through banking and braking. The wake
        // trails the axle's actual velocity, including yaw and lateral slip.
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
                // Smoke has to catch the sun or the street lamps to show against the road.
                tireSmoke(g,eye,contact,trail,span,across*side,time,count,i,heat*proximity*lerp(8.f,36.f,daylight));
            }
        }
        if (!spray || !moisture) continue;
        const V2 direction = unit(velocity,forward);
        const V3 back = onRoad(-direction);
        const V3 fan = onRoad(right(direction));
        const float reach = std::min(3.3f,.14f*speed);
        const float energy = proximity * moisture * force * (.56f/count);
        for (int j = 0; j < count; ++j) {
            const float age = cycle(time*5 + float(j)/count + .37f*i);
            const float curl = std::sin(5*age + j*2.4f + i);
            const float run = .15f + age*reach;
            const float drift = side*(.07f+.16f*run) + .12f*age*curl;
            const float lift = .04f + (.10f+.12f*force)*age*(1.6f-age);
            const V3 center = contact + back*run + across*drift + Up*lift;
            const float width = (s.bike ? .10f : .15f) + .31f*age;
            const V3 rise = Up*lift + fan*(.08f*curl);
            const float fade = smooth(0,.18f,age)*smooth(1,.43f,age);
            vapor(g,eye,center,fan*width,back*(.16f+.51f*age),rise,sprayColor(v.braking),energy*fade);
        }
    }
}

void harborSplash(Geo g, const Vehicle& v, const Frame* eye, bool high) {
    const float t = v.waterTime;
    if (t >= 1) return;
    const Spec& s = spec(v.model);
    const V3 forward{unit(v.entryVelocity.xy(),dir(v.yaw)),0};
    const V3 across = cross(Up,forward);
    const float speed = len(v.entryVelocity.xy());
    const float drive = smooth(0,42,speed);
    const float fall = smooth(0,16,-v.entryVelocity.z);
    const float force = (.32f+.5f*fall+.34f*drive)*(s.bike ? .74f : 1.f);
    const float fade = smooth(1,.74f,t);
    const float spread = (1.9f+3.6f*force)*t/(1+.72f*t);
    const V3 origin = v.splashOrigin+Up*.018f;
    const V3 travel{(v.p-v.splashOrigin).xy(),0};
    auto footprint = [&](V2 d) {
        return forward*(.41f*s.length*d.x)+across*(.49f*s.width*d.y);
    };

    // The stern stays at first contact as the bow follows the sinking car.
    // A low roll travels on after the sheets have folded back into the bay.
    // Ten triangles per sector, 24 per cloud and four per drop.
    // At most 688 on Core and 1424 on High.
    const int sectors = high ? 56 : 28;
    const bool crown = t > 0 && t < .71f+.09f*force;
    const unsigned stride = crown ? 7 : 3;
    const float foam = fade*(1-.54f*t);
    for (int i = 0; i <= sectors; ++i) {
        const int j = i%sectors;
        const V2 d = dir(Tau*j/sectors);
        const V3 outward = forward*d.x+across*d.y;
        Rng rng{mixBits(0x513af7u+j*(high ? 1 : 2))};
        const float chop = rng.range(.82f,1.14f);
        const float front = .5f+.5f*d.x;
        const V3 base = origin+footprint(d)+travel*front;
        const V3 rim = base+outward*(spread*(.65f+.35f*chop)+.09f*chop);
        const float width = (.19f+.29f*force+.21f*t)*rng.range(.45f,1.3f);
        const float froth = foam*rng.range(.31f,.92f);
        const auto k = g.vertex(rim-outward*width,Up,{},{0x70959f,.5f,0,0,Surface::Shade});
        g.vertex(rim+Up*(.085f*froth),Up,{},{0xd3e8e7,.5f,0,froth,Surface::Shade});
        g.vertex(rim+outward*(width*.39f),Up,{},{0xa3cfd4,.5f,0,0,Surface::Shade});
        if (i) for (unsigned a : {k,k+1}) {
            g.face(a-stride,a-stride+1,a);
            g.face(a,a-stride+1,a+1);
        }
        if (!crown) continue;

        // Stagger the collapse around the lip. The higher jets peel away
        // from the darker foot of the sheet before breaking into spray.
        const float life = rng.range(.42f,.71f)+.09f*force;
        const float age = sat(t/life);
        const float lift = 4*age*(1-age);
        const float crest = rng.range(.8f,2.38f)*force*(.69f+.55f*front);
        const float height = crest*lift;
        const float alpha = smooth(0,.045f,t)*smooth(1,.49f,age)*rng.range(.41f,.83f);
        const V3 bend = outward*(spread*.58f*chop)+forward*(drive*t);
        const V3 foot = base+outward*(spread*.41f);
        g.vertex(foot,outward,{},{0x628c9a,.5f,0,alpha*.74f,Surface::Shade});
        g.vertex(foot+bend*.25f+Up*(height*.49f),outward,{},{0x98c4ce,.5f,0,alpha*.63f,Surface::Shade});
        g.vertex(foot+bend*.77f+Up*(height*.86f),outward,{},{0xe0f1f0,.5f,0,alpha,Surface::Shade});
        g.vertex(foot+bend+Up*height,outward,{},{0xd2e9ed,.5f,0,0,Surface::Shade});
        if (!i) continue;
        for (unsigned a : {k+3,k+4,k+5}) {
            g.face(a-stride,a,a-stride+1);
            g.face(a,a+1,a-stride+1);
        }
    }

    // Slow suspended spray drifts above the wake. Use the same projected
    // ellipses as tire mist, with opacity instead of additive light.
    const int clouds = high ? 14 : 7;
    const float haze = force*smooth(0,.13f,t)*smooth(.98f,.34f,t);
    for (int i = 0; i < clouds; ++i) {
        Rng rng{mixBits(i+0xc8d2u)};
        const V2 d = dir(i*2.4f);
        const V3 radial = forward*d.x+across*d.y;
        const float radius = (.39f+.94f*t)*rng.range(.77f,1.29f);
        const V3 p = origin+footprint(d)+travel*(.5f+.46f*d.x)+radial*(spread*.69f)
                   + Up*(.14f+force*rng.range(.68f,1.57f)*smooth(0,.4f,t));
        vapor(g,eye,p,across*radius,forward*(1.44f*radius),Up*radius+radial*(.32f*radius),
              0xd0e5eb,haze*(3.6f/clouds),Surface::Shade);
    }

    // Fixed launch samples keep the same paths on both quality settings.
    // Drag slows horizontal spray while gravity turns the streaks downward.
    if (!eye || !t) return;
    const V3 carry = forward*std::min(speed,55.f);
    const int drops = high ? 132 : 60;
    for (int i = 0; i < drops; ++i) {
        Rng rng{mixBits(i+0x5f160u)};
        const float delay = i%3 ? rng.range(.015f,.26f) : 0.f;
        const float age = t-delay;
        if (age <= 0) continue;
        const V2 d = dir(i*2.4f+rng.range(-.21f,.21f));
        const V3 radial = forward*d.x+across*d.y;
        const float rise = rng.range(2.9f,8.7f)*std::sqrt(force);
        const float z = age*(rise-.5f*Gravity*age);
        if (z <= 0) continue;
        const float outward = force*rng.range(2.4f,8.9f);
        const V3 jet = radial*outward+carry*rng.range(.1f,.38f);
        const float drag = 1/(1+1.35f*age);
        const V3 launch = origin+footprint(d)+carry*(delay/(1+4*delay));
        const V3 p = launch+jet*(age*drag)+Up*z;
        const V3 velocity = jet*(drag*drag)+Up*(rise-Gravity*age);
        const V3 ray = p-eye->origin;
        const float depth = dot(ray,eye->x);
        const float light = fade*smooth(0,.17f,z)*smooth(.7f,2.f,depth)*rng.range(.64f,2.2f);
        if (light > .01f) streak(g,p,ray,velocity,std::min(13.f,depth),light,0xd4efff);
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

// Steam from a tall mouth. It leaves lit from below, leans with the harbor breeze and thins out.
void steamColumn(Geo g, V3 mouth, V3 eye, double time, float radius, float rise, int count, float energy, float daylight) {
    const V2 view = (mouth-eye).xy();
    energy *= smooth(2600,1900,len(view))*lerp(1.f,9.f,daylight);
    if (energy < .001f) return;
    const V3 across{right(unit(view)),0};
    for (int j = 0; j < count; ++j) {
        const float age = cycle(time/34 + double(j)/count);
        const float curl = std::sin(2.4f*j + 5*age);
        const V3 drift{(.12f+.10f*curl)*rise*age,-.62f*rise*age*age,rise*age*(1.35f-.35f*age)};
        const float width = radius*(.8f+.12f*curl) + .30f*rise*age;
        const RGB color = mixColor(mixColor(0xffa765,0x93a4cf,smooth(0,.4f,age)),0xf2f4f6,daylight);
        wisp(g,mouth+drift,across*width,Up*(width*.92f),color,energy*smooth(0,.08f,age)*smooth(1,.3f,age)*lerp(1.f,.42f,age));
    }
}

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

void trafficWreck(Geo g, const TrafficCar& car, const Frame& body, const Frame& eye, double time, int detail) {
    if (car.damage.heat <= smokeThreshold || dot(body.origin-eye.origin,eye.x) < -6.f) return;
    const double phase = mixBits(car.id)*0x1p-32;
    engineSmoke(g,car.chassis(),car.damage,body,car.velocity,eye,time+phase,detail == 0,true);
}

void roadMist(Mesh& out, const City& city, const Vehicle& player, double time, int detail, float wet, const Frame* eye, float daylight) {
    if (player.waterTime >= 0) {
        harborSplash({out},player,eye,detail == 0);
        return;
    }
    if (eye) {
        metalContact({out},player,*eye,time,detail == 0);
        if (player.damage.heat > smokeThreshold)
            engineSmoke({out},spec(player.model),player.damage,player.body(),player.velocity,*eye,time,detail == 0,false);
    }
    if (std::size_t(player.road) >= city.roads.size()) return;
    // 24 triangles per wisp, up to four smoking tires, two spray fans
    // and six drains on High or two on Core. Tunnel pavement stays dry.
    tireMist({out},city,player,time,detail == 0 ? 8 : 4,wet,eye,daylight);
    if (city.roads[player.road].deck != Deck::Tunnel)
        curbSteam({out},city,player.p,time,detail == 0);
}

} // namespace night

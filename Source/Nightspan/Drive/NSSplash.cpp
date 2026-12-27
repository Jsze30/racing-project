#include "NSMesh.h"

namespace night {

// The eight corners hold nothing, the noise in the material tears the straight edges between them.
void puffs(Geo g, const Frame& eye, std::vector<Puff>& cloud) {
    std::sort(cloud.begin(),cloud.end(),[&](const Puff& a, const Puff& b) { return dot(a.p-b.p,eye.x) > 0; });
    static const auto rim = [] { std::array<V2,8> r; for (int i = 0; i < 8; ++i) r[std::size_t(i)] = dir(Tau*i/8); return r; }();
    for (const Puff& puff : cloud) {
        const V3 offset = puff.p-eye.origin;
        const float depth = dot(offset,eye.x);
        const V3 ray = unit(offset), lateral = unit(cross(eye.z,ray)), upright = cross(ray,lateral);
        const V2 reach{dot(puff.reach,lateral),dot(puff.reach,upright)};
        const float length = len(reach);
        const V2 along = length > .01f ? reach/length : V2{0,1};
        // Thin out what would fill the whole picture.
        Mat mat = puff.mat;
        mat.shelter = std::uint8_t(mat.shelter*smooth(.2f+.3f*puff.radius,.7f+1.5f*puff.radius,depth));
        if (depth <= .2f || !mat.shelter) continue;
        const V3 x = lateral*along.x+upright*along.y, y = lateral*-along.y+upright*along.x;
        const float half = puff.radius+length;
        const auto hub = g.vertex(puff.p,-ray,puff.grain,mat);
        const float light = mat.glow;
        mat.rough = 0;
        for (int i = 0; i < 8; ++i) {
            const V2 d = rim[std::size_t(i)];
            mat.glow = light*(1+puff.relief*(x.z*d.x+y.z*d.y));
            g.vertex(puff.p+x*(half*d.x)+y*(puff.radius*d.y),-ray,puff.grain+V2{1.5f*puff.radius*d.y,.6f*half*d.x}*puff.scale,mat);
        }
        for (unsigned i = 0; i < 8; ++i) g.face(hub,hub+1+i,hub+1+(i+1)%8);
    }
}

void sleeve(Geo g, std::span<const std::pair<V2,Mat>> rings, int sides, V2 grain) {
    float run = 0;
    for (std::size_t j = 0; j < rings.size(); ++j) {
        const auto& [at,mat] = rings[j];
        if (j) run += len(at-rings[j-1].first);
        for (int i = 0; i <= sides; ++i) {
            const V3 d{dir(i == sides ? 0.f : Tau*i/sides),0};
            const auto v = g.vertex(d*at.x+Up*at.y,d,{grain.x*i/sides,grain.y*run},mat);
            if (!i || !j) continue;
            const unsigned below = v-unsigned(sides)-1;
            g.face(below-1,below,v);
            g.face(below-1,v,v-1);
        }
    }
}

V3 airLight(const City& city, V3 p, float daylight) {
    V3 sum = lerp(V3{.16f,.19f,.225f},V3{15.f,16.2f,17.4f},daylight);
    if (daylight > .8f) return sum;
    constexpr float reach = 24;
    for (int y = cellCoord(p.y-reach); y <= cellCoord(p.y+reach); ++y) for (int x = cellCoord(p.x-reach); x <= cellCoord(p.x+reach); ++x) {
        const auto cell = city.cells.find(cellKey(x,y));
        if (cell == city.cells.end()) continue;
        for (const Footprint& f : cell->second.fixtures) {
            if (f.fixture != Fixture::Streetlamp) continue;
            const float d2 = len2(f.base+V3{rotate({0,-2.1f},f.yaw),7.9f}-p);
            if (d2 > reach*reach) continue;
            const RGB tint = lampTint(zoneAt(f.base.xy()));
            const float power = 5.2f*(1-daylight)*smooth(reach*reach,0,d2)/(1+d2/45);
            sum += V3{float(tint >> 16),float((tint >> 8)&255),float(tint&255)}*(power/255);
        }
    }
    return sum;
}

Mat torn(V3 light, float opacity, float tear, float body) {
    const float top = std::max({light.x,light.y,light.z,.001f});
    const auto channel = [&](float v) { return RGB(255*std::pow(v/top,1/2.2f)+.5f); };
    return torn(channel(light.x)<<16 | channel(light.y)<<8 | channel(light.z),top,opacity,body,tear);
}

namespace {

constexpr V3 breeze{.35f,-1.1f,0};

// Gravity and drag for everything that flies.
struct Shot {V3 p,velocity;};
Shot fly(V3 from, V3 launch, float age, float drag) {
    const float slow = 1/(1+drag*age);
    return {from+V3{launch.xy()*(age*slow),launch.z*age-.5f*Gravity*age*age},{launch.xy()*(slow*slow),launch.z-Gravity*age}};
}

} // namespace

V3 skylight(const City& city, V3 p, float daylight); // In NSWake.cpp.

// A car hits the harbor. Water it pushes aside stands up around it, the hole it leaves closes behind it and
// throws up a column, and all of that rains down again. Foam, rings and bubbles stay where it went under.
void harborSplash(Geo g, const City& city, const Vehicle& v, const Frame* eye, bool high, float daylight) {
    const float t = v.waterTime;
    if (t <= 0 || !eye) return;
    const Spec& s = spec(v.model);
    const V3 forward{unit(v.entryVelocity.xy(),dir(v.yaw)),0}, across = cross(Up,forward);
    const float speed = len(v.entryVelocity.xy()), drive = smooth(0,42,speed), fall = smooth(0,16,-v.entryVelocity.z);
    const float force = (.55f+.4f*fall+.35f*drive)*(s.bike ? .62f : 1.f);
    const V3 origin = v.splashOrigin, travel{(v.p-v.splashOrigin).xy(),0};
    const float sunk = smooth(0,1,(origin.z-v.p.z)/s.height);
    const V3 low = skylight(city,origin+Up*.5f,daylight), top = skylight(city,origin+Up*5.f,daylight);
    // The car's own lamps still burn, white ahead of it and red behind.
    const float lamps = (1-smooth(.35f,.6f,daylight))*smooth(1.9f,.9f,t);
    const V3 nose = v.body().point({.5f*s.length,0,.5f*s.height}), tail = v.body().point({-.5f*s.length,0,.55f*s.height});
    const auto lit = [&](V3 p) {
        const V3 ahead = p-nose, behind = p-tail;
        const float beam = .25f*smooth(-1.5f,2.5f,dot(ahead,forward))/(1+.08f*len2(ahead)), glow = 1.1f*sat(.4f-dot(behind,forward))/(1+6*len2(behind));
        return lerp(low,top,sat((p.z-origin.z)/5.f))+(V3{1,.95f,.86f}*beam+V3{1,.13f,.03f}*glow)*lamps;
    };
    std::vector<Puff> cloud;
    cloud.reserve(300);

    // Whatever flies between the eye and the hull thins out, so that one sees the car float and go down.
    const V3 aim = v.p+Up*(.5f*s.height)-eye->origin;
    const auto clear = [&](V3 p) {
        const V3 from = p-eye->origin;
        const float along = dot(from,aim)/len2(aim), off = len(from-aim*along)/std::max(.2f,along);
        return lerp(1.f,std::max(smooth(.9f,1.15f,along),lerp(.22f,1.f,smooth(.3f*s.length,.75f*s.length,off))),smooth(.1f,.45f,t));
    };
    // Unbroken water is a clear blue-green sheet. Only where it tears into drops does it turn white. At night all of it
    // has to, or it would stand darker than the sea behind it.
    const auto spray = [&](const Shot& shot, float age, float end, float size, float white, Rng& rng) {
        white = lerp(1.f,white,smooth(0,.6f,daylight));
        const float share = age/end, thick = smooth(0,.05f,age)*smooth(1,.45f,share);
        const V3 p = shot.p, light = lit(p), sheet{.19f*light.x,.40f*light.y,.43f*light.z};
        cloud.push_back({p+Up*(.25f*size),shot.velocity*(.05f*(1-.5f*share)),size,torn(lerp(sheet,light,white)*rng.range(.8f,1.08f),lerp(.34f,.50f,white)*thick*clear(p),lerp(.24f,.38f,share)),
                         {rng.value(),rng.value()-.35f*age},.72f/size,.3f});
    };

    // The wall of water around the hull. It leaves lowest at the tail and highest where the nose goes in.
    // It breaks into jets with air between them, and the fastest water leads each one.
    const int wall = high ? 190 : 76, jets = high ? 14 : 10;
    for (int i = 0; i < wall; ++i) {
        Rng rng{mixBits(i+0x513af7u)}, jet{mixBits(i%jets+0x9d2cu)};
        const float lead = rng.value(), power = jet.range(.55f,1.f);
        const V2 d = dir((i%jets+jet.range(-.3f,.3f)+rng.range(-.34f,.34f))*Tau/jets);
        const float front = .5f+.5f*d.x, age = t-rng.range(0,.16f)-.05f*front;
        if (age <= 0) continue;
        const V3 radial = forward*d.x+across*d.y;
        const float rise = force*lerp(2.2f,9.2f,lead)*power*(.55f+.65f*front), out = force*lerp(1.6f,4.6f,lead)*(.55f+.5f*front);
        const float end = 2*rise/Gravity+.12f;
        if (age >= end) continue;
        const V3 from = origin+forward*(.40f*s.length*d.x)+across*(.46f*s.width*d.y)+travel*(.25f+.5f*front);
        const Shot shot = fly(from,radial*out+forward*(std::min(speed,45.f)*rng.range(.06f,.26f)*front)+Up*rise,age,1.1f);
        spray(shot,age,end,lerp(1.25f,.75f,lead)*(.18f+.58f*std::sqrt(age/end))*(.55f+.6f*force)*rng.range(.6f,1.25f),smooth(.35f,.9f,lead+.35f*age/end),rng);
    }

    // The column stands where the hole closed and falls back on itself.
    const int column = high ? 64 : 26;
    const V3 well = origin+travel*.45f;
    for (int i = 0; i < column; ++i) {
        Rng rng{mixBits(i+0x70d1u)};
        const float age = t-.34f-rng.range(0,.42f);
        if (age <= 0) continue;
        const float rise = std::sqrt(force)*rng.range(3.4f,9.8f);
        const float end = 2*rise/Gravity;
        if (age >= end) continue;
        const V2 d = dir(i*2.39996f);
        const float side = rng.value();
        const Shot shot = fly(well+V3{d*(.75f*side),0},V3{d*(1.7f*side*side),rise*(1-.45f*side)}+forward*(.05f*speed),age,.4f);
        spray(shot,age,end,(.20f+.42f*age)*(.6f+.5f*force)*rng.range(.6f,1.2f),smooth(.1f,.8f,rng.value()*.5f+.7f*age/end),rng);
    }

    // Fine spray hangs in the light and drifts off with the wind.
    const int clouds = high ? 14 : 7;
    for (int i = 0; i < clouds; ++i) {
        Rng rng{mixBits(i+0xc8d2u)};
        const float age = t-rng.range(.08f,.75f);
        if (age <= 0) continue;
        const V2 d = dir(i*2.39996f);
        const float size = (.7f+1.05f*std::sqrt(age))*(.6f+.6f*force)*rng.range(.8f,1.2f);
        const V3 p = origin+travel*rng.range(.1f,.7f)+(forward*d.x+across*d.y)*(force*rng.range(.6f,2.6f)*(1+.5f*age))
                   + breeze*(.6f*age)+Up*(force*rng.range(.7f,3.4f)*smooth(0,.7f,age)-.22f*age*age);
        cloud.push_back({p,{},size,torn(lit(p)*rng.range(.72f,1.08f),.10f*smooth(0,.25f,age)*smooth(3.1f,.9f,age)*clear(p),.15f),{rng.value(),rng.value()-.05f*t},.16f,.3f});
    }

    // Air leaves the cabin for as long as the car goes down.
    if (sunk > .35f) for (int i = 0; i < (high ? 16 : 8); ++i) {
        Rng rng{mixBits(i+0xb0bb1eu)};
        const float turn = t*rng.range(1.5f,2.6f)+rng.value(), age = turn-std::floor(turn);
        Rng spot{mixBits(std::uint32_t(i*977+int(turn)))};
        const V2 d = dir(spot.range(0,Tau))*std::sqrt(spot.value());
        const V3 p = V3{v.p.xy(),origin.z}+forward*(.42f*s.length*d.x)+across*(.55f*s.width*d.y);
        const float size = spot.range(.14f,.38f)*(.5f+age);
        cloud.push_back({p+Up*(.16f*std::sin(Pi*age)),{},size,torn(low,.8f*smooth(.35f,.8f,sunk)*smooth(0,.2f,age)*smooth(1,.5f,age),.5f),{spot.value(),spot.value()},.5f/size,.4f});
    }

    puffs(g,*eye,cloud);

    // Swells run on over a lake after everything else has fallen. The bay carries its own, see Sea::splash.
    const float swell = .30f*force*smooth(.05f,.4f,t)/(1+.9f*t), front = 1.2f+3.4f*t, width = 2.9f+2.f*t;
    const V3 middle = origin+travel*.5f;
    const auto wave = [&](float r) { // Height and slope.
        const float x = clamp((r-front)/width,-1.f,1.f), hull = 1-x*x;
        return V2{swell*hull*hull*(.5f+.5f*std::cos(8.2f*x)),-swell/width*hull*(4.1f*hull*std::sin(8.2f*x)+2*x*(1+std::cos(8.2f*x)))};
    };
    // A torn carpet of foam stays over the wake and thins out, a ragged front runs ahead of it. Both ride on the swells.
    const float spread = force*(1.9f+3.6f*(1-std::exp(-1.1f*t)));
    const auto foam = [&](V3 p) {
        const V3 from = p-origin;
        const float x = dot(from,forward), y = dot(from,across), shift = len(travel)*.5f;
        const float out = len(V2{(x-shift)/(.46f*s.length+shift+.62f*spread),y/(.5f*s.width+.62f*spread)});
        const float ahead = std::abs(len(V2{(x-shift)/(.42f*s.length+shift+spread),y/(.45f*s.width+spread)})-1)*(.8f*s.width+spread)/(.8f+.6f*t);
        return std::max(smooth(1.f,.6f,out)*lerp(.56f,.3f,smooth(.2f,2.4f,t)),smooth(1.f,.2f,ahead)*lerp(.62f,.12f,smooth(0,1.7f,t)))*smooth(0,.1f,t);
    };
    const int sectors = high ? 40 : 24, rings = high ? 16 : 10;
    const Mat pond{0x0d2432,.07f,.3f,0,Surface::Water};
    // Whole repeats less, because the mesh keeps few digits of them this far out.
    const V2 repeats{std::floor(origin.x/12),std::floor(origin.y/12)};
    if (origin.z > 0) for (const bool froth : {false,true}) for (int i = 0; i <= sectors; ++i) {
        const V2 d = i == sectors ? V2{1,0} : dir(Tau*i/sectors);
        std::uint32_t k = 0;
        for (int j = 0; j <= rings; ++j) {
            const float r = std::max(.02f,(front+width)*j/rings);
            const V2 rise = wave(r);
            V3 p = middle+V3{d*r,.008f+rise.x};
            const V3 normal = unit(V3{d*-rise.y,1});
            const auto vertex = froth ? g.vertex(p+Up*.025f,normal,(p-origin).xy()*.31f,torn(lit(p)*.9f,.85f,-.75f,j == rings ? 0.f : foam(p)))
                                      : g.vertex(p,normal,p.xy()/12.f-repeats,pond);
            if (!j) k = vertex;
        }
        if (i) for (unsigned a = k; a < k+rings; ++a) {
            g.face(a-rings-1,a-rings,a);
            g.face(a,a-rings,a+1);
        }
    }

    const int drops = high ? 260 : 90;
    for (int i = 0; i < drops; ++i) {
        Rng rng{mixBits(i+0x5f160u)};
        const bool late = i%3 == 0;
        const float age = t-(late ? rng.range(.36f,.8f) : rng.range(0,.2f));
        if (age <= 0) continue;
        const V2 d = dir(i*2.39996f);
        const V3 radial = forward*d.x+across*d.y;
        const V3 launch = radial*(force*rng.range(1.5f,late ? 3.4f : 8.4f))+forward*(speed*rng.range(.03f,.24f))+Up*(std::sqrt(force)*rng.range(3.2f,late ? 11.6f : 9.6f));
        const Shot shot = fly(late ? well : origin+forward*(.4f*s.length*d.x)+across*(.45f*s.width*d.y),launch,age,1.1f);
        const V3 ray = shot.p-eye->origin;
        const float z = shot.p.z-origin.z, depth = dot(ray,eye->x);
        const float light = smooth(0,.17f,z)*smooth(.7f,2.f,depth)*rng.range(.35f,1.3f)*len(lit(shot.p));
        if (z > 0 && light > .01f) streak(g,shot.p,ray,shot.velocity,std::min(13.f,depth),light,0xe6f3ff);
    }
}

// The main shoots a column out of the broken foot. It widens, breaks at the top and rains down around it.
void hydrantWater(Geo g, const City& city, V2 travel, float age, const Frame& eye, int detail, float daylight) {
    // Initial surge, steady mains pressure, then a small continuous leak.
    const auto speed = [](float at) { return 1.5f+8.6f*smooth(10,4,at)+2.f*smooth(1.4f,0,at); };
    const float pressure = sat((speed(age)-1.5f)/8.6f);
    const V3 foot = g.frame.origin, push = g.frame.x*travel.x+g.frame.y*travel.y;
    const V3 low = airLight(city,foot+Up*.4f,daylight), top = airLight(city,foot+Up*4.f,daylight);
    const auto lit = [&](V3 p) { return lerp(low,top,sat((p.z-foot.z)/4.f)); };

    // Wet stone with a torn edge, the pool on it, and foam that runs outward from the foot.
    const float spread = .15f+.85f*smooth(0,2.8f,age);
    const int sectors = detail ? 14 : 26;
    constexpr Mat wet{0x465d68,.09f,.31f,0,Surface::Water};
    const auto disc = [&](int rings, float size, float lift, float scale, const auto& finish) {
        for (int i = 0; i <= sectors; ++i) {
            const float a = i == sectors ? 0.f : Tau*i/sectors;
            const V2 d = dir(a)*((1+.09f*std::sin(3*a+1.1f)+.05f*std::sin(7*a+4.f)+.03f*std::sin(11*a))*size);
            std::uint32_t k = 0;
            for (int j = 0; j <= rings; ++j) {
                const float u = float(j)/rings;
                const V2 p = V2{1.55f*d.x,.72f*d.y}*(spread*u);
                const auto vertex = g.vertex({p,lift},Up,p*scale,finish(u));
                if (!j) k = vertex;
            }
            if (i) for (unsigned v = k; v < k+unsigned(rings); ++v) {
                g.face(v-rings-1,v-rings,v);
                g.face(v,v-rings,v+1);
            }
        }
    };
    disc(2,1.16f,.006f,.9f,[&](float u) { return torn(0x05070a,1,.5f,u < .9f ? 1.f : 0.f,-.6f); });
    disc(1,1,.008f,.28f,[&](float) { return wet; });
    disc(detail ? 4 : 8,.98f,.013f,.8f,[&](float u) {
        const float wave = .5f+.5f*std::sin(17*u-9*age);
        return torn(low,.8f,-.75f,(.10f+.62f*pressure*smooth(.75f,0,u)+.26f*wave*(.3f+.7f*pressure))*smooth(1,.8f,u));
    });

    // Every puff of the column leaves the foot, tears open on its way up and falls as rain.
    std::vector<Puff> cloud;
    const int jet = int((detail ? 28 : 72)*lerp(.25f,1.f,pressure));
    cloud.reserve(std::size_t(jet)+8);
    for (int i = 0; i < jet; ++i) {
        Rng rng{mixBits(i+0x4d1fu)};
        const float period = .35f+1.65f*pressure, turn = age/period+(i+rng.value())/jet, t = (turn-std::floor(turn))*period;
        if (t > age) continue;
        Rng now{mixBits(std::uint32_t(i*7919+int(turn)))};
        const float v = speed(age-t)*std::sqrt(now.range(.62f,1.f)), stray = now.value();
        const V2 d = dir(now.range(0,Tau));
        const Shot shot = fly(foot+Up*.1f,V3{d*(v*(.012f+.10f*stray*stray)),v}+push*(.05f*v)+breeze*(.12f*t),t,.22f);
        const float share = t/period, size = (.06f+.05f*pressure+.30f*std::pow(t,1.3f)*pressure)*now.range(.75f,1.25f);
        if (shot.p.z < foot.z+.05f) continue;
        cloud.push_back({shot.p,shot.velocity*(.05f*(1-.45f*share)),size,torn(lit(shot.p)*now.range(.75f,1.08f),smooth(0,.03f,t)*lerp(.95f,.42f,share)*smooth(1,.75f,share),lerp(.45f,.93f,std::sqrt(share))),
                         {now.value(),now.value()-.6f*t},.42f/size,.45f});
    }
    // The finest of it hangs over the street and drifts off with the wind.
    if (pressure > 0) for (int i = 0; i < (detail ? 4 : 8); ++i) {
        const float turn = age/2.6f+i/8.f, t = 2.6f*(turn-std::floor(turn));
        if (t > age) continue;
        Rng now{mixBits(std::uint32_t(i*3571+int(turn)))};
        const V3 p = foot+V3{dir(now.range(0,Tau))*(.3f+.35f*t),now.range(1.4f,4.6f)*pressure-.35f*t}+breeze*(.8f*t)+push*.4f;
        const float size = .8f+.45f*t;
        if (p.z > foot.z+.3f) cloud.push_back({p,{},size,torn(lit(p),.20f*pressure*smooth(0,.4f,t)*smooth(2.6f,1.2f,t),.35f),{now.value(),now.value()-.05f*age},.2f,.3f});
    }
    puffs({g.mesh},eye,cloud);

    const int drops = detail ? 40 : age > 12.5f ? 16 : 120;
    for (int i = 0; i < drops; ++i) {
        Rng rng{mixBits(i+0x935u)};
        const bool splash = i%3 == 0; // Off the stone, where the rain comes down.
        const float period = splash ? .42f : 2.1f, turn = age/period+rng.value(), t = (turn-std::floor(turn))*period;
        if (t > age) continue;
        Rng now{mixBits(std::uint32_t(i*6151+int(turn)))};
        const V2 d = dir(now.range(0,Tau));
        const float v = splash ? now.range(.7f,2.f) : speed(age-t)*now.range(.6f,1.02f);
        const V3 from = foot+V3{d*(splash ? now.range(.1f,1.3f)*pressure : 0.f),.05f};
        const Shot shot = fly(from,V3{d*(splash ? .8f : now.range(.2f,1.5f)),v}+push*(.05f*v),t,.2f);
        if (shot.p.z < foot.z+.01f) continue;
        const V3 ray = shot.p-eye.origin;
        streak({g.mesh},shot.p,ray,shot.velocity,std::min(13.f,dot(ray,eye.x)),now.range(.35f,1.2f)*len(lit(shot.p)),0xe6f3ff);
    }
}

} // namespace night

#include "NSMesh.h"

namespace night {
namespace {

// Where the engine vents: over the bay, on the side that took the hardest hit.
V3 firebox(const Spec& s, const Damage& damage, bool traffic) {
    const float end = damage.heatEnd;
    float depth = 0, side = 1;
    for (const auto& d : damage.dents) {
        if (d.center.x*end <= 0 || d.depth <= depth) continue;
        depth = d.depth;
        side = std::copysign(1.f,d.center.y);
    }
    V3 vent{end*.32f*s.length,side*.10f*s.width,.62f*s.height};
    // A motorcycle carries it below the tank, between the wheels.
    if (s.bike) vent = {.02f*s.length,side*.16f*s.width,.34f*s.height};
    // Traffic includes short bonnets and near-vertical rear doors. Vent
    // beyond the glass, at the belt line even on the tallest body.
    if (traffic) {
        vent.x = (end > 0 ? .40f : -.47f)*s.length;
        vent.z = std::min(vent.z,1.02f);
    }
    return vent;
}

// Even a fire that settles just above ignition must show through the smoke.
float flameStrength(const Damage& damage) {
    return damage.onFire() ? std::max(.32f,smooth(Damage::FireHeat,.95f,damage.heat)) : 0.f;
}

} // namespace

// It gutters: seldom steady, never in step with another one.
Lamp fireLight(const Spec& s, const Damage& damage, const Frame& body, double time, bool traffic) {
    // The same lamp flares once at the blast, even if the wreck rolls on, and lights all the ground that it reaches.
    if (damage.exploded()) {
        for (const auto& b : damage.bursts) if (b.explosion && b.age < .8f) {
            const float flare = smooth(.8f,.05f,b.age);
            return {b.at+Up*2.4f,mixColor(0xff5915,0xffce82,flare),1.25f*Damage::BlastRadius,95000.f*flare*flare*flare};
        }
    }
    const float fire = flameStrength(damage);
    if (!fire) return {.power=0};
    const auto wave = [&](double rate, double phase) { return float(std::sin(time*rate+phase)); };
    const float fuse = damage.fuse(); // Before it blows, its light grows to where the blast will reach.
    const float flicker = 1+.17f*wave(11.3,0)*wave(3.1,1)+.13f*wave(23.7,2)+.10f*wave(41.9,4)*wave(7.7,3);
    const V3 at = firebox(s,damage,traffic)+V3{.10f*wave(9.1,1),.14f*wave(12.7,5),.85f+.10f*wave(17.3,2)+.8f*fuse};
    return {body.point(at),mixColor(0xff6a1c,0xff9a40,sat(flicker-.5f)),lerp(9.5f,1.1f*Damage::BlastRadius,fuse),3400*fire*flicker*flicker*(1+5*fuse)};
}

// Smoke from a hot engine, then flames out of every gap of the bay with black smoke over them. Everything is thrown out
// with the speed of the car and then slows down to the wind, so at speed it lies flat and streams back along the road.
void engineFire(Geo g, const City& city, const Spec& s, const Damage& damage, const Frame& body, V3 motion, float yawRate,
                const Frame& eye, double time, bool high, bool traffic, float daylight) {
    const V3 vent = firebox(s,damage,traffic), base = body.point(vent);
    const float away = len(base-eye.origin), near = smooth(110,75,away);
    if (!near) return;
    if (traffic && away > 26) high = false;
    const float heat = damage.heat, soot = smooth(.3f,.8f,heat), fire = flameStrength(damage);
    const float speed = len(motion.xy()), rush = smooth(4.f,32.f,speed), fuse = damage.fuse(), scale = (s.bike ? .62f : 1.f)*(1+.55f*fuse);
    const V3 wind{.35f,-1.1f,0};

    // What left the car so long ago from there, and how it moves against the car now.
    struct Parcel {V3 p,velocity;};
    const auto drift = [&](V3 from, float age, float climb, float drag) {
        const V3 then{rotate(motion.xy(),-yawRate*age),motion.z}, way{rotate(motion.xy(),-.5f*yawRate*age),motion.z};
        const float held = std::exp(-drag*age), carried = (1-held)/drag;
        V3 p = from-way*age+then*carried+wind*(age-carried);
        const V3 rate = then*held+wind*(1-held);
        // Over the bonnet, the screen and the roof, not through them.
        const V3 off = p-body.origin, inside{dot(off,body.x),dot(off,body.y),0};
        const float across = smooth(.62f*s.width,.42f*s.width,std::abs(inside.y));
        const float skin = s.height*lerp(.60f,1.02f,smooth(.27f*s.length,.06f*s.length,inside.x)*smooth(-.50f*s.length,-.30f*s.length,inside.x));
        p += Up*(climb*age);
        const float buried = skin*smooth(.56f*s.length,.44f*s.length,std::abs(inside.x))*across+body.origin.z-p.z;
        if (!s.bike && buried > 0) p += Up*buried;
        return Parcel{p,rate-motion+Up*climb};
    };
    // Even in number and time, and each one new every time around.
    struct Turn {float age,share; Rng rng;};
    const auto turn = [&](int i, int count, float life, std::uint32_t seed) {
        const double turns = time/life+(i+Rng{mixBits(i+seed)}.value()*.8f)/count, whole = std::floor(turns);
        const float share = float(turns-whole);
        return Turn{share*life,share,Rng{mixBits(std::uint32_t(i*7919)+std::uint32_t(std::int64_t(whole))*31u+seed)}};
    };
    std::vector<Puff> cloud;
    cloud.reserve(80);

    // Black where it burns, pale where it only boils. The fire lights it from below.
    const V3 sky = airLight(city,base+Up*2.f,daylight)*lerp(.42f,.022f,soot);
    const float smoke = smooth(.03f,.23f,heat)*(.45f+.50f*soot);
    const int plume = high ? 26 : 12;
    const float hang = lerp(.9f+2.1f*soot,.8f+.35f*soot,rush);
    for (int i = 0; i < plume; ++i) {
        Turn now = turn(i,plume,hang,0x5a0c3u);
        const V3 from = body.point(vent+V3{now.rng.range(-.07f,.07f)*s.length,now.rng.range(-.26f,.26f)*s.width,.08f});
        const float climb = scale*lerp(1.9f+.9f*fire,1.1f,rush)*now.rng.range(.8f,1.15f);
        const Parcel at = drift(from,now.age,climb,lerp(2.2f,5.f,rush));
        const float size = scale*(.22f+(.42f+.34f*soot)*std::pow(now.age,.8f))*now.rng.range(.8f,1.2f);
        const float hot = fire*std::exp(-2.6f*now.age*(1+rush)), swirl = now.age*now.rng.range(-.35f,.35f);
        const V3 light = sky*now.rng.range(.75f,1.2f)+V3{1,.33f,.07f}*(2.6f*hot);
        const float thick = smooth(0,.12f,now.share)*smooth(1,.45f,now.share);
        cloud.push_back({at.p+body.y*swirl,at.velocity*std::min(.10f,.6f*hang/plume),size,
                         torn(light,near*smoke*thick*lerp(1.f,.62f,rush),lerp(.30f,.72f,now.share)),
                         {now.rng.value(),now.rng.value()-.12f*now.age},.26f/size,lerp(.35f,-.5f,sat(2*hot))});
    }

    // Tongues stand on the bay, lick out of the grille and the wheel arches, tear off and go out.
    const int tongues = fire > 0 ? (high ? 34 : 15) : 0;
    const float burn = 1/(1.6f+speed/11);
    for (int i = 0; i < tongues; ++i) {
        Turn now = turn(i,tongues,burn,0xf17e5u);
        const bool gap = i%4 == 3;
        const float lane = now.rng.range(-1.f,1.f);
        const V3 root = gap ? V3{vent.x+damage.heatEnd*.13f*s.length*now.rng.value(),std::copysign((s.bike ? .24f : .47f)*s.width,lane),.42f*s.height}
                            : vent+V3{now.rng.range(-.11f,.10f)*s.length,lane*.32f*s.width,-.06f};
        const float tall = (gap ? .55f : 1.18f-.42f*lane*lane)*now.rng.range(.7f,1.25f);
        const Parcel at = drift(body.point(root),now.age,scale*tall*lerp(3.1f,1.5f,rush),lerp(4.f,9.f,rush));
        const float sway = .10f*scale*std::sin(9*float(now.share)+6*lane)*now.share;
        const float size = scale*(gap ? .13f : .24f)*(.55f+.9f*smooth(0,.35f,now.share))*(1-.45f*now.share)*(.6f+.4f*fire);
        const float cool = sat(now.share+.18f*std::abs(lane)+(gap ? .15f : 0.f));
        const RGB color = cool < .4f ? mixColor(0xffd98c,0xffa23c,cool/.4f) : mixColor(0xffa23c,0xf0480c,(cool-.4f)/.6f);
        Mat mat = torn(color,lerp(15.f,4.2f,cool)*(1+1.1f*daylight),near*fire*smooth(0,.10f,now.share)*smooth(1,.6f,now.share)*lerp(.96f,.72f,rush),1,lerp(.38f,.88f,now.share));
        cloud.push_back({at.p+body.y*sway,(at.velocity+Up*1.2f)*lerp(.07f,.055f,rush),size,mat,{now.rng.value(),now.rng.value()-1.1f*now.age},.34f/size});
    }
    // In the last seconds burning bits pop out of it and land, still aflame, as far out as the blast will reach.
    const int pops = fuse > 0 ? int((high ? 46 : 24)*std::sqrt(fuse)) : 0;
    for (int i = 0; i < pops; ++i) {
        Turn now = turn(i,pops,1.9f,0x90b5u);
        const V2 way = dir(now.rng.range(0,Tau))*(Damage::BlastRadius*std::sqrt(now.rng.range(.06f,1.f)));
        const float flight = now.rng.range(.7f,1.25f), t = std::min(now.age,flight), fall = base.z-body.origin.z-.08f;
        const V3 launch{way*(1/flight),.5f*Gravity*flight-fall/flight};
        const V3 run = now.age < flight ? launch-Up*(Gravity*t) : Up*2.f; // It lies there and burns out.
        const float size = now.rng.range(.09f,.17f)*smooth(1.9f,1.2f,now.age);
        if (size > .01f) cloud.push_back({base+launch*t-Up*(.5f*Gravity*t*t)+Up*(.4f*size),run*.03f,size,
                                          torn(mixColor(0xffa23c,0xf0480c,now.share),12.f*(1+1.1f*daylight),near*sat(2*fuse),1,.5f),{now.rng.value(),now.rng.value()-1.1f*now.age},.34f/size});
    }
    puffs(g,eye,cloud);

    const int embers = fire > 0 ? (high ? 16 : 6) : 0;
    for (int i = 0; i < embers; ++i) {
        Turn now = turn(i,embers,1.25f,0xe3bu);
        const V3 from = body.point(vent+V3{now.rng.range(-.10f,.10f)*s.length,now.rng.range(-.3f,.3f)*s.width,.2f});
        const float phase = now.rng.range(0,Tau), wild = now.rng.range(.15f,.5f);
        const Parcel at = drift(from,now.age,scale*now.rng.range(1.7f,4.2f),3.f);
        const V3 dance{std::sin(5*now.age+phase),std::cos(4*now.age+phase),0}, p = at.p+dance*(wild*now.age), ray = p-eye.origin;
        const float depth = dot(ray,eye.x), glow = near*fire*smooth(.6f,1.35f,depth)*smooth(1,.3f,now.share)*now.rng.range(3.f,10.f);
        if (glow > .05f) streak(g,p,ray,at.velocity+dance*wild,std::min(12.f,depth),glow,mixColor(0xff4a10,0xffc060,1-now.share));
    }
}

} // namespace night

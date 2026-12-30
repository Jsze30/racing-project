#include "NSGame.h"
#include "NSSkyport.h"
#include "NSSpeedway.h"

namespace night {

// Two rings taper radiance (Spill) or opacity (Shade) to zero at the rim.
void wisp(Geo g, V3 center, V3 across, V3 rise, RGB tintColor, float glow, Surface surface) {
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

// Project the three radii of a puff onto one eye-facing ellipse. A long
// wake seen end-on still has a cross section, even directly above a wheel.
void vapor(Geo g, const Frame& eye, V3 center, V3 span, V3 trail, V3 lift,
           RGB color, float energy, Surface surface) {
    const V3 offset = center-eye.origin;
    const float depth = dot(offset,eye.x);
    if (depth <= .3f || energy < .001f) return;
    const V3 ray = unit(offset);
    const V3 lateral = unit(cross(eye.z,ray));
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

} // namespace

// Keep a bright center with zero energy at both ends and along both edges.
// A drop narrower than a pixel still covers a sample as the camera moves.
void streak(Geo g, V3 center, V3 ray, V3 velocity, float depth, float glow, RGB color, float length) {
    const V3 normal = -unit(ray);
    const V3 side = cross(normal,velocity);
    const float speed = len(side);
    if (speed < .5f) return;
    const V3 across = side*(.0021f*depth/speed);
    const V3 along = velocity*(length*std::min(.009f,.034f*depth/speed));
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

void glare(Geo g, const City& city, const Spec& s, const Damage& damage, const Frame& body, const Frame& eye,
           int road, bool braking, float dark, float wet) {
    const V3 way = eye.origin-body.origin;
    const float range = len(way);
    const bool front = dot(way,body.x) > 0;
    const float facing = std::abs(dot(way,unit(body.x)))/std::max(range,.1f);
    // A dipped beam is bright only for whoever stands in it. A tail lamp shines all around.
    const float beam = front ? lerp(.15f,1.f,smooth(.9f,.995f,facing)) : braking ? .9f : .22f;
    // Close by one sees the lens itself and its mirror image in the road.
    const float power = dark*beam*smooth(.05f,.4f,facing)*smooth(420.f,300.f,range)*smooth(11.f,30.f,range);
    if (power < .01f || dot(way,eye.x) > 0) return;
    const V3 lens = front ? s.head : s.stop;
    const RGB color = front ? 0xfff2db : 0xff231b;
    const float halo = .16f+.0035f*range; // Small enough to leave the car and the road beside it in view.

    // On a wet road the streak runs from below the lamp toward the eye, as far as there is road without a break.
    // How bright each place is follows from the slant that a facet needs there to send the lamp to the eye.
    constexpr int count = 8;
    std::array<V3,count> ground{};
    std::array<float,count> shine{},spread{};
    const V3 foot = body.point({lens.x,0,0});
    const V2 run = (eye.origin-foot).xy();
    const float distance = len(run);
    const Hit below = city.sample(foot,road);
    const float reach = front ? 200 : 110;
    if (below.valid() && distance > 4 && range < reach) wet *= city.rainExposure(city.roads[below.road],below.s)*smooth(reach,.7f*reach,range);
    else wet = 0;
    for (int i=0; i<count && wet>.02f; ++i) {
        const float t = .94f*std::pow((i+.35f)/count,1.6f);
        V3 p{foot.xy()+run*t,lerp(foot.z,eye.origin.z-1.2f,t)};
        const Hit hit = city.sample(p,road);
        if (!hit.valid()) break;
        p.z = city.tireHeight(p,hit,0);
        const float height = foot.z+lens.z-p.z, sight = eye.origin.z-p.z;
        if (height < .1f || sight < .1f) break;
        const float in = height/(distance*t), out = sight/(distance*(1-t));
        const float tilt = .5f*(out-in)/.1f, flat = 1/(1+tilt*tilt), mirror = std::pow(std::max(0.f,1-.5f*(in+out)),5.f);
        ground[i] = p+V3{0,0,.03f};
        shine[i] = wet*flat*flat*mirror/(out*(std::pow(distance*t,2.f)+height*height));
        spread[i] = .16f+.14f*lerp(height,sight,t);
        if (i >= 3 && shine[i] <= .001f) break;
    }
    // Both ends run out softly, also where the road breaks off.
    shine[0] = 0;
    for (int i=count; i-- > 0;) if (spread[i] > 0) { shine[i] = 0; break; }
    for (float side : {-1.f,1.f}) {
        const float whole = power*damage.transmission({lens.x,side*lens.y});
        if (whole > .01f) {
            const V3 at = body.point({lens.x,side*lens.y,lens.z})+unit(way)*std::min(.25f,.05f*range);
            const auto disc = [&](float radius, float energy) {
                vapor(g,eye,at,{radius,0,0},{0,radius,0},{0,0,radius},color,energy);
            };
            disc(.4f*halo,3.6f*whole);
            disc(halo,.8f*whole);
            const V3 aside = unit(V3{-run.y,run.x,0});
            unsigned last = 0;
            for (int i=0; i<count && spread[i]>0; ++i) {
                const float t = len((ground[i]-foot).xy())/distance;
                const V3 middle = ground[i]+body.y*(side*lens.y*(1-t));
                // Soft on both sides, like the blur of a rough film of water.
                constexpr V2 bell[]{{-1.4f,0},{-.7f,.28f},{-.3f,.8f},{0,1},{.3f,.8f},{.7f,.28f},{1.4f,0}};
                const auto k = unsigned(g.mesh.vertices.size());
                for (const auto [across,share] : bell)
                    g.vertex(middle+aside*(across*spread[i]),Up,{},{color,.5f,0,4.8f*whole*share*shine[i],Surface::Spill});
                if (i) for (unsigned j=0; j+1<std::size(bell); ++j) {
                    g.face(last+j,k+j+1,last+j+1);
                    g.face(last+j,k+j,k+j+1);
                }
                last = k;
            }
        }
        if (lens.y == 0) break;
    }
}

namespace {

void spark(Geo g, const Frame& eye, V3 p, V3 velocity, float heat) {
    const V3 ray = p-eye.origin;
    const float depth = dot(ray,eye.x);
    heat *= smooth(.6f,1.35f,depth);
    if (heat < .01f) return;
    const RGB color = mixColor(0xff5413,0xffce74,sat(heat));
    streak(g,p,ray,velocity,std::min(10.f,depth),heat*9.f,color);
}

} // namespace

// A single expansion at the wreck. The hottest gas clears first and
// leaves just a few rolling tufts of soot rising above the roof.
void fireball(Geo g, const Damage::Burst& b, const Frame& eye, bool high, float daylight, float scale, float distance) {
    const float near = smooth(1.f,3.4f,distance)*smooth(90.f,62.f,distance);
    if (!near) return;
    const float age = b.age, spread = 1-std::exp(-8.5f*age);
    const V3 center = b.at+Up*(.62f*scale);
    const float flash = smooth(.21f,.035f,age);
    if (flash > 0) {
        const float r = scale*(.95f+1.25f*spread);
        vapor(g,eye,center,{r,0,0},{0,r,0},Up*(.76f*r),0xffca74,near*flash*(8.f+9.f*daylight));
    }
    std::vector<Puff> cloud;
    const int count = high ? 16 : 8;
    cloud.reserve(count);
    for (int i = 0; i < count; ++i) {
        Rng rng{mixBits(b.seed+0x737u*(i+1))};
        const float hot = smooth(rng.range(.31f,.54f),.06f,age);
        const float smoke = i%3 ? 0.f : .62f*smooth(Damage::Burst::ExplosionLife,.42f,age);
        if (!hot && !smoke) continue;
        const V2 outward = dir(2.4f*i+rng.range(-.26f,.26f))*rng.range(.8f,1.95f);
        const V3 push{outward,rng.range(-.21f,1.34f)};
        const V3 p = center+scale*(push*spread+Up*(age*rng.range(.94f,1.68f)));
        const float size = scale*rng.range(.75f,1.2f)*(.27f+.48f*spread+.34f*age);
        const V3 reach = scale*(push*(.32f*(1-spread))+Up*(.14f+.19f*age));
        const RGB flame = mixColor(0xff5210,0xffdf94,hot*hot);
        const float glow = lerp(lerp(.035f,1.12f,daylight),(4.f+12.f*hot)*(1+daylight),hot);
        const Mat mat = torn(mixColor(0x534e4a,flame,hot),glow,near*lerp(smoke,.93f,hot),1,.72f-.35f*hot);
        cloud.push_back({p,reach,size,mat,{rng.value(),rng.value()-.39f*age},.34f/size,.22f-.52f*hot});
    }
    puffs(g,eye,cloud);
}

namespace {

// The front of an explosion runs out over the ground to exactly its radius. It takes the dust along, lets it stand there
// and leaves a burnt patch below the wreck.
void shockwave(Geo g, const City& city, const Damage::Burst& b, const Frame& eye, bool high, float daylight, float distance) {
    constexpr float reach = Damage::BlastRadius, dusty = 3.2f;
    const auto ground = [&](V2 at) {
        const V3 p{at,b.ground+dot(b.slope,at-b.at.xy())};
        if (distance > 50.f) return p;
        const float z = city.tireHeight(p,city.sample(p,-1),0);
        return V3{at,std::abs(z-p.z) < 1.5f ? z : p.z}; // Past the edge of a deck it stays level.
    };
    if (const float burnt = smooth(0,.12f,b.age)*smooth(Damage::Burst::Life,Damage::Burst::Life-6,b.age)*smooth(110.f,80.f,distance); burnt > 0) {
        constexpr int sides = 18;
        constexpr float rings[]{0,.4f,.72f,1}, dark[]{.86f,.80f,.42f,0};
        const auto first = unsigned(g.mesh.vertices.size());
        for (int i = 0; i < sides; ++i) {
            Rng rng{mixBits(b.seed+0x3b1u*unsigned(i+1))};
            const float tongue = i%3 ? rng.range(3.1f,4.4f) : rng.range(5.f,7.6f);
            for (int k = i ? 1 : 0; k < 4; ++k) {
                const V3 p = ground(b.at.xy()+dir(Tau*(float(i)+rng.range(-.3f,.3f))/sides)*(rings[k]*(k == 1 ? 3.4f : tongue)));
                g.vertex(p+Up*(.018f+.0007f*distance),Up,{},{0x050403,1,0,burnt*dark[k]*rng.range(.88f,1.f),Surface::Shade});
            }
        }
        for (unsigned i = 0; i < sides; ++i) {
            const unsigned a = first+1+3*i, c = first+1+3*((i+1)%sides);
            g.face(first,a,c);
            for (unsigned k = 0; k < 2; ++k) {
                g.face(a+k,a+k+1,c+k+1);
                g.face(a+k,c+k+1,c+k);
            }
        }
    }
    const float away = smooth(230.f,170.f,distance);
    if (b.age >= dusty || !away) return;
    const float front = 1-std::pow(1-sat(b.age/.36f),2.f), old = b.age/dusty;
    const V3 light = airLight(city,{b.at.xy(),b.ground+1},daylight)+V3{1.f,.42f,.13f}*(smooth(.9f,.02f,b.age)*(3.2f+7.f*daylight));
    std::vector<Puff> cloud;
    const int wall = high ? 44 : 26, inner = high ? 16 : 8;
    cloud.reserve(std::size_t(wall+inner));
    for (int i = 0; i < wall+inner; ++i) {
        Rng rng{mixBits(b.seed+0x2d7u*unsigned(i+1))};
        const bool rim = i < wall;
        const V2 way = dir(rim ? Tau*(float(i)+rng.range(-.3f,.3f))/float(wall) : 2.4f*float(i));
        const float size = (rim ? .75f+1.1f*std::sqrt(old) : 1.1f+2.2f*std::sqrt(old))*rng.range(.8f,1.2f);
        const float share = rim ? 1.f : std::sqrt(rng.range(.03f,.7f));
        const float out = std::max(0.f,std::min(share,front)*reach-size); // Its outer edge is the radius.
        const V3 p = ground(b.at.xy()+way*out)+Up*(.42f*size+(rim ? 1.1f : 1.9f)*old*rng.range(.5f,1.f));
        const float thick = away*(rim ? .74f : .34f)*smooth(0,.05f,b.age)*smooth(1,.22f,old);
        cloud.push_back({p,V3{way*(size*(.9f*(1-front)+.15f)),0}+V3{right(way)*(.5f*size),0},size,
                         torn(V3{light.x*.62f,light.y*.56f,light.z*.47f},thick,lerp(.35f,.72f,old)),
                         {rng.value(),rng.value()-.08f*b.age},.34f/size,.3f});
    }
    // Burning scraps that come down anywhere inside.
    for (int i = 0; i < (high ? 40 : 22); ++i) {
        Rng rng{mixBits(b.seed+0x6a9u*unsigned(i+1))};
        const float flight = rng.range(.55f,1.5f), t = std::min(b.age,flight), height = std::max(0.f,b.at.z-b.ground);
        const V2 way = dir(rng.range(0,Tau))*(reach*std::sqrt(rng.range(.05f,1.f)));
        const V3 launch{way*(1/flight),.5f*Gravity*flight-height/flight+dot(b.slope,way)/flight};
        const V3 run = b.age < flight ? launch-Up*(Gravity*t) : Up*2.f;
        const float left = smooth(flight+1.1f,flight,b.age), size = rng.range(.12f,.26f)*left;
        if (size > .01f) cloud.push_back({b.at+launch*t-Up*(.5f*Gravity*t*t)+Up*(.4f*size),run*.028f,size,
                                          torn(mixColor(0xf0480c,0xffb04c,left),13.f*(1+1.1f*daylight),away,1,.5f),{rng.value(),rng.value()-b.age},.34f/size});
    }
    puffs(g,eye,cloud);
}

} // namespace

// Steel along a wall or another car, for as long as they touch.
void metalContact(Geo g, const Vehicle& v, const Frame& eye, double time, bool high) {
    const float grind = smooth(7.f,26.f,v.scrapeSpeed);
    if (!grind) return;
    const V3 inward{rotate(v.contactNormal,v.yaw),0};
    const V3 along = cross(Up,inward);
    const V3 arm{rotate(v.contactPoint,v.yaw),0};
    const float height = v.heave + v.body().vector({v.contactPoint,.48f}).z;
    const V3 source = v.p + arm + Up*clamp(height,.28f,.87f);
    const V3 motion = v.velocity + cross(Up,arm)*v.yawRate;
    // In the moving camera frame a chip keeps some of the contact speed.
    // Sweep the rest back down the wall, even when sliding in reverse.
    const float slide = clamp(dot(motion,along),-45.f,45.f);
    const int rubbing = high ? 12 : 6;
    for (int i = 0; i < rubbing; ++i) {
        Rng rng{mixBits(i + 0xac531u)};
        const float life = rng.range(.18f,.28f);
        const float age = life*cycle(time/life + rng.value());
        const float run = rng.range(-1.8f,1.8f)-slide*rng.range(.73f,.96f);
        const V3 velocity = along*run + inward*rng.range(.05f,.84f) + Up*rng.range(-.7f,4.8f);
        const V3 p = source + along*rng.range(-.21f,.21f) + velocity*age - Up*(.5f*Gravity*age*age);
        const float fade = smooth(life,.36f*life,age)*smooth(.02f,.19f,p.z-v.p.z);
        spark(g,eye,p,velocity-Up*(Gravity*age),fade*std::sqrt(grind)*rng.range(.6f,1.3f));
    }
}

namespace {
// Where a loose piece is after so many seconds: a throw, one hop, then a slide to rest.
struct Throw {
    V3 p{};
    float flight=0,rest=0; // When it first lands, and when it lies still.
};
Throw thrown(const Damage::Burst& b, V3 from, V3 velocity, float age, float bounce) {
    const auto above = [&](V3 p) { return p.z-b.ground-dot(b.slope,p.xy()-b.at.xy()); };
    const float height = std::max(.02f,above(from)), climb = velocity.z-dot(b.slope,velocity.xy());
    const float fall = std::sqrt(climb*climb+2*Gravity*height);
    const float land = (climb+fall)/Gravity, hop = 2*bounce*fall/Gravity;
    constexpr float drag = 6.4f; // Plastic and glass on asphalt, m/s2.
    const float speed = .62f*len(velocity.xy()), slide = .8f*speed/drag;
    const float hopping = clamp(age-land,0,hop), sliding = clamp(age-land-hop,0,slide);
    const float run = std::min(age,land)*len(velocity.xy()) + speed*hopping + (.8f*speed-.5f*drag*sliding)*sliding;
    const V2 at = from.xy()+unit(velocity.xy())*run;
    float lift = age < land ? height+climb*age-.5f*Gravity*age*age : bounce*fall*hopping-.5f*Gravity*hopping*hopping;
    return {{at,b.ground+dot(b.slope,at-b.at.xy())+std::max(0.f,lift)},land,land+hop+slide};
}

} // namespace

// What every crash leaves behind, whoever had it. All of it follows from the burst and its age.
// Steam and whatever drags along the road stay with the car.
void crashDebris(Geo g, const City& city, const Spec& s, const Damage& damage, const Frame& body, V3 motion, RGB paint,
                 const Frame& eye, double time, bool high, float daylight, bool bodyVisible) {
    const float speed = len(motion), away = len(body.origin-eye.origin);
    const float grind = smooth(3.f,18.f,speed)*smooth(70.f,40.f,away);
    if (bodyVisible && grind > 0) for (int part = Damage::Nose; part < Damage::Parts; ++part) {
        // A bumper on its last clips, or the bare disc where a wheel was.
        const bool wheel = part >= Damage::Corner;
        const float hang = damage.loose[part].hang;
        if (wheel ? !damage.detached(part) : damage.detached(part) || hang == 0) continue;
        const V3 hub = wheel ? Damage::pivot(s,part) : V3{};
        const V3 end = body.point(wheel ? V3{hub.x,hub.y,.45f*hub.z+.02f} : V3{(part == Damage::Nose ? 1.f : -1.f)*(.5f*s.length-.05f),std::copysign(.46f*s.width,hang),.03f});
        for (int i = 0; i < (high ? 9 : 4); ++i) {
            Rng rng{mixBits(i+0x7be1u*(part+1))};
            const float life = rng.range(.14f,.30f), age = life*cycle(time/life+rng.value());
            const V3 velocity = motion*rng.range(.25f,.62f)+body.y*rng.range(-1.3f,1.3f)+Up*rng.range(.4f,3.4f);
            const V3 p = end+(velocity-motion)*age-Up*(.5f*Gravity*age*age);
            spark(g,eye,p,velocity-motion-Up*(Gravity*age),smooth(life,.36f*life,age)*std::sqrt(grind)*rng.range(.35f,.9f));
        }
    }
    for (const auto& b : damage.bursts) {
        const float distance = len(b.at-eye.origin);
        if (b.age >= Damage::Burst::Life || std::min(distance,away) > (b.explosion ? 230.f : 110.f)) continue;
        const bool detailed = high && (!b.explosion || distance < 32.f);
        if (b.explosion) {
            shockwave(g,city,b,eye,high && distance < 90.f,daylight,distance);
            // A bigger fire rolls more slowly.
            Damage::Burst flames = b;
            flames.age *= .72f;
            const float scale = s.bike ? 1.5f : 1.9f;
            if (flames.age < Damage::Burst::ExplosionLife && dot(b.at-eye.origin,eye.x) > -6.f)
                fireball(g,flames,eye,high && distance < 60.f,daylight,scale,std::max(.38f*distance,std::min(3.4f,distance/scale)));
            if (distance > 90.f) continue;
        }
        const float force = smooth(2.8f,22.f,b.force);
        if (bodyVisible && b.radiator && speed < 24.f)
            steamColumn(g,body.point({.5f*s.length-.55f,0,.86f*s.head.z+.10f}),eye.origin,time*17+b.seed%97,.20f,2.3f,high ? 9 : 5,
                        .26f*smooth(.1f,1.2f,b.age)*smooth(24.f,9.f,b.age)*smooth(24.f,6.f,speed)*force,daylight);
        const V3 out{b.out,0}, along = cross(Up,out);
        const float sweep = clamp(dot(b.velocity,along),-40.f,40.f);
        if (b.age < .55f && b.force > 4.f) {
            const int sparks = 3+int((detailed ? 26 : 12)*smooth(4.f,20.f,b.force));
            for (int i = 0; i < sparks; ++i) {
                Rng rng{mixBits(b.seed+i)};
                const float life = rng.range(.16f,.52f), age = b.age-(i%3 ? rng.range(.004f,.04f) : 0.f);
                if (age < 0 || age >= life) continue;
                const V3 velocity = b.explosion ? V3{dir(rng.range(0,Tau))*rng.range(6.f,16.f),rng.range(.5f,9.f)}
                                  : along*(rng.range(-1.f,1.f)*(3.f+8.f*force)+sweep*rng.range(.5f,1.f))
                                  + out*rng.range(.05f,1.6f+3.f*force) + Up*rng.range(-.7f,7.f);
                const V3 p = b.at + along*rng.range(-.25f,.25f) + velocity*age - Up*(.5f*Gravity*age*age);
                const float fade = smooth(life,.36f*life,age)*smooth(.02f,.19f,p.z-b.ground);
                spark(g,eye,p,velocity-Up*(Gravity*age),fade*std::sqrt(force)*rng.range(.6f,1.3f));
            }
        }
        // Dry dirt from the wheel wells and powdered paint hang in the air for a moment.
        if (!b.explosion && b.age < 1.7f && b.force > 5.f) {
            const int puffs = high ? 7 : 4;
            for (int i = 0; i < puffs; ++i) {
                Rng rng{mixBits(b.seed+0x51u*(i+1))};
                const float life = rng.range(.9f,1.7f), t = b.age/life;
                if (t >= 1) continue;
                const float reach = 1-(1-t)*(1-t), size = (.22f+.95f*reach)*(.55f+.6f*force);
                const V3 drift = (along*(rng.range(-1.5f,1.5f)+.10f*sweep)+out*rng.range(.1f,1.3f)+Up*rng.range(.2f,.9f))*reach;
                const V3 p = V3{b.at.xy(),b.ground+rng.range(.15f,.6f)} + along*rng.range(-.7f,.7f) + drift;
                vapor(g,eye,p,along*size,out*size,Up*(.75f*size),0xcfc4b4,
                      force*smooth(0,.22f,t)*smooth(1,.22f,t)*lerp(.3f,5.f,daylight)/float(puffs)*1.8f);
            }
        }
        // Glass crumbs and splinters of trim. Skip what would be finer than a pixel.
        const int shards = b.explosion ? (detailed ? 24 : 12)
                         : int((high ? 64 : 30)*lerp(.12f,1.f,force)) + (b.window ? (high ? 60 : 26) : 0);
        const float gone = smooth(Damage::Burst::Life,Damage::Burst::Life-1.5f,b.age);
        for (int i = 0; i < shards; ++i) {
            Rng rng{mixBits(b.seed^(0x9e37u*(i+1)))};
            const float kind = rng.value(), grain = rng.value();
            const bool crumb = kind < (b.window ? .74f : b.head || b.stop ? .52f : .15f);
            const bool panel = !crumb && force > .35f && kind > .93f;
            const float size = (crumb ? lerp(.008f,.024f,grain*grain) : panel ? lerp(.06f,.15f,grain) : lerp(.018f,.075f,grain*grain*grain))
                             * gone*smooth(.0005f,.0011f,(crumb ? .024f : panel ? .2f : .05f)/std::max(1.f,distance));
            if (size < .002f) continue;
            const V3 scatter = b.explosion ? V3{dir(rng.range(0,Tau))*rng.range(2.8f,10.5f),rng.range(1.8f,8.f)}
                             : along*(rng.range(-1.f,1.f)*(1.1f+4.5f*force)) + out*(rng.value()*(.6f+3.2f*force))
                             + Up*(rng.range(.1f,1.f)*(1.1f+3.4f*force));
            const V3 velocity = V3{b.velocity.xy()*rng.range(crumb ? .15f : .3f,1.05f),0} + scatter;
            const V3 from = b.at + along*rng.range(-.55f,.55f) + Up*rng.range(-.25f,.2f);
            const Throw now = thrown(b,from,velocity,b.age,rng.range(.12f,panel ? .22f : .36f));
            if (dot(now.p-eye.origin,eye.x) < .4f) continue;
            // It tumbles through the air and lies flat a moment after it lands.
            const float spin = rng.range(6.f,24.f), aloft = std::min(b.age,now.flight);
            const float level = smooth(now.flight+.16f,now.flight,b.age);
            const Frame f = pose(now.p+Up*(.006f+.3f*size*level),rng.range(0,Tau)+.4f*spin*std::min(b.age,now.rest),
                                 wrapAngle(spin*aloft)*level+.12f*(grain-.5f),wrapAngle(.7f*spin*aloft)*level);
            const Mat mat = crumb ? (b.stop && i%3 ? Mat{0xa3161a,.16f,.1f} : i%7 == 0 && b.head ? Mat{0xd0761a,.16f,.1f} : Mat{0xb9d0d3,.10f,.55f})
                          : panel || i%4 == 0 ? lacquer(paint) : i%4 == 1 ? steel(0x9aa1a6,.38f) : Mat{0x1b1c1f,.55f};
            const V3 a = f.x*size, c = f.y*(size*rng.range(panel ? .22f : .4f,panel ? .5f : .8f)), lip = f.z*(size*rng.range(.05f,.3f));
            g.tri(now.p-a+lip*.2f,now.p+a*rng.range(.6f,1.f)-c*.3f,now.p+c+lip,mat);
            if (!crumb) g.tri(now.p-a+lip*.2f,now.p-c+lip*.5f,now.p+a*.8f-c*.3f,panel ? Mat{0x1b1c1f,.6f} : mat);
        }
    }
}

namespace {

constexpr float smokeThreshold = .03f;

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
    if (city.garageCover(p) > 0 || skyport::hangarDepth(p-Up*rise,margin)>0) return true;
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

// Water off a rear tire: a sheet behind the tread that breaks up and hangs over the road as mist.
// In a lake the same wheel throws it out to the side instead.
void wheelSpray(std::vector<Puff>& cloud, V3 contact, V3 back, V3 out, float speed, float energy, float deep,
                V3 light, bool braking, float dark, double time, int count, int seed) {
    const float reach = std::min(7.f,.17f*speed)*(1-.6f*deep), force = smooth(6,34,speed);
    for (int j = 0; j < count; ++j) {
        const double turns = time*2.7+(j+.7*Rng{mixBits(std::uint32_t(j*31+seed))}.value())/count, whole = std::floor(turns);
        const float age = float(turns-whole);
        Rng rng{mixBits(std::uint32_t(std::int64_t(whole))*977u+std::uint32_t(j*131+seed))};
        const float run = .22f+age*reach, height = (.10f+(.22f+.72f*force)*rng.range(.35f,1.f)+1.1f*deep*rng.value())*age*(2.1f-age);
        const float aside = (.06f+.13f*run)*rng.range(-.2f,1.3f)+deep*2.6f*age*rng.range(.5f,1.2f);
        const float size = (.12f+(.32f+.62f*force)*age+.35f*deep*age)*rng.range(.8f,1.25f);
        // The tail lamps shine through it from the front.
        const V3 lamps = V3{1,.10f,.07f}*((braking ? 1.1f : .2f*dark)*rng.range(.6f,1.1f)/(1+.9f*run*run));
        cloud.push_back({contact+back*run+out*aside+Up*(.05f+height),back*(.10f+.055f*reach)+Up*(.10f*(1-age)),size,
                         torn(light*rng.range(.75f,1.08f)+lamps,energy*(1-.35f*dark)*smooth(0,.10f,age)*smooth(1,.35f,age),lerp(.24f,.5f,age)),
                         {rng.value(),rng.value()},.4f/size,.35f});
    }
}

void lakeSpray(Geo g, const City& city, const Vehicle& v, double time, int count, const Frame& eye, float daylight) {
    if (v.parking || speedway::lakeDepth(v.p.xy()) <= 0) return;
    const float speed = len(v.velocity.xy());
    const float energy = .85f*smooth(6,28,speed)*smooth(60*60,40*40,len2(v.p-eye.origin));
    if (!energy) return;
    const Spec& s = spec(v.model);
    const V2 forward = dir(v.yaw), lateral = right(forward);
    const V3 light = airLight(city,v.p+Up*.6f,daylight);
    std::vector<Puff> cloud;
    for (int i = 2; i < 4; i += s.bike ? 2 : 1) {
        if (!v.wheels[i].contact) continue;
        const float side = s.bike ? 0.f : (i%2 ? 1.f : -1.f);
        const float offset = s.bike ? s.bikeSection(false)*std::sin(v.roll) : .5f*side*s.track;
        const V2 arm = lateral*offset - forward*(.5f*s.wheelbase);
        const V3 contact{v.p.xy()+arm,speedway::Paving};
        const V2 direction = unit(v.velocity.xy()+right(arm)*v.yawRate,forward);
        wheelSpray(cloud,contact,{-direction,0},{right(direction)*side,0},speed,energy,1,
                   light,v.braking,1-daylight,time,count,i*57);
    }
    puffs(g,eye,cloud);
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

// Dust and insects that the lamps and the sun catch in the air. From about 50 mph they shoot past on both sides and
// over the roof, more and longer with the speed. The road ahead stays free of them.
void airstream(Mesh& out, const City& city, const Vehicle& player, const Frame& eye, int detail, float daylight) {
    const float speed = len(player.velocity), build = .6f*smooth(20,42,speed)+.4f*smooth(40,85,speed);
    if (build <= 0) return;
    const float indoors = std::size_t(player.road) < city.roads.size() && city.roads[player.road].deck == Deck::Tunnel ? .5f : 1.f;
    const V3 way = player.velocity*(1/speed), ahead = eye.x*7.f;
    constexpr float radius = 14;
    const int count = int((detail == 0 ? 420 : 200)*lerp(.35f,1.f,build));
    for (int i = 0; i < count; ++i) {
        Rng rng{mixBits(i+0x2c71d9e3u)};
        const V3 focus = eye.origin+ahead;
        const auto wrap = [&](float position) {return radius*(2*cycle(position/(2*radius)+rng.value())-1);};
        const V3 offset{wrap(-focus.x),wrap(-focus.y),wrap(-focus.z)};
        const float r2 = len2(offset)/(radius*radius);
        const V3 ray = ahead+offset, p = eye.origin+ray;
        const float depth = dot(ray,eye.x);
        if (r2 >= 1 || depth <= 1.5f || p.z < player.p.z+.25f) continue;
        const V3 off = p-player.p;
        const float aside = len(off-way*dot(off,way)); // From the line the car drives along.
        const float glow = lerp(.16f,.30f,daylight)*indoors*lerp(.45f,1.3f,build)*smooth(2.2f,4.5f,aside)*smooth(1,.4f,r2)*smooth(1.5f,4,depth)*rng.range(.3f,1.2f);
        if (glow > .004f) streak({out},p,ray,-player.velocity,depth,glow,0xe9eef5,lerp(1.5f,5.f,build));
    }
}

void trafficSpray(Mesh& out, const City& city, const TrafficCar& car, const Frame& frame, const Frame& eye, float fade, float wet, double time, float daylight) {
    fade *= wet;
    if (fade <= 0 || car.speed <= 6 || car.hold < 0 || std::size_t(car.road) >= city.roads.size()) return;
    const Road& road = city.roads[car.road];
    // A car keeps the incoming road ID across a portal connector.
    // Let the rear contact decide when it has emerged from the bore.
    if (car.node < 0 && road.deck == Deck::Tunnel) return;
    const float force = smooth(6,21,car.speed);
    const V3 light = airLight(city,car.p+Up*.6f,daylight);
    std::vector<Puff> cloud;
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
            ground = road.surface(station,direction*(car.laneOffset(road)+wheels[i].origin.y)).z;
        const float exposure = exposureToRain(city,hit)*smooth(.14f,.04f,std::abs(wheel.z-ground));
        if (!exposure) continue;
        const V2 grade = contactGrade(hit);
        const V2 side = right(forward)*(i == 0 ? -1.f : 1.f);
        const V3 across{side,dot(grade,side)}, back{-forward,-dot(grade,forward)};
        const V3 contact{wheel.xy(),ground};
        const float energy = exposure*fade*force*smooth(2.8f,4.3f,len((contact+back-eye.origin).xy()));
        wheelSpray(cloud,contact,back,across,car.speed,.14f*energy,0,light,car.braking,1-daylight,time+.37*(car.id%64),4,i*57);
    }
    puffs({out},eye,cloud);
}

void trafficWreck(Geo g, const City& city, const TrafficCar& car, const Frame& body, const Frame& eye, double time, int detail, float daylight) {
    if (car.damage.heat <= smokeThreshold || dot(body.origin-eye.origin,eye.x) < -6.f) return;
    const double phase = mixBits(car.id)*0x1p-32;
    engineFire(g,city,car.chassis(),car.damage,body,car.velocity,0,eye,time+phase,detail == 0,true,daylight);
}

void Game::drawTireSmoke(Mesh& out, const Frame& eye, int detail, float sun) const {
    const std::size_t budget = detail ? 12 : 24;
    std::vector<Puff> cloud;
    V3 light{};
    for (unsigned i = 0; i < tireTrails.size() && cloud.size() < budget; ++i) {
        const auto& smoke = tireTrails[i].smoke;
        for (unsigned j = 0; j < smoke.size() && cloud.size() < budget; j += detail ? 2 : 1) {
            const auto& source = smoke[j];
            if (!source.opacity) continue;
            const float age = float(seconds+accumulator-source.time)/TireTrail::SmokeLife;
            if (age < 0 || age >= 1) continue;
            const float near = smooth(42*42,25*25,len2(source.center-eye.origin));
            const float fade = source.opacity*near*smooth(0,.08f,age)*smooth(1,.31f,age);
            if (fade < .01f) continue;
            if (cloud.empty()) {
                cloud.reserve(budget);
                light = airLight(*city,source.center+Up*.6f,sun)*.78f;
            }
            // The tread throws smoke back along its own heading, then the
            // cloud slows, spreads and rises above the rubber left behind.
            Rng rng{mixBits(std::uint32_t(std::int64_t(source.time/FixedDt))+i*131)};
            const V3 across = unit(source.halfSpan);
            const V3 back{right(across.xy()),0};
            const float outward = spec(player.model).bike ? 0.f : (i%2 ? 1.f : -1.f);
            const float drift = age*(2-age);
            const float run = rng.range(1.f,2.3f)*drift;
            const float aside = (.62f*outward+rng.range(-.35f,.35f))*drift;
            const float rise = .09f+age*rng.range(.8f,1.7f);
            const float size = (.17f+1.05f*drift)*rng.range(.85f,1.15f);
            cloud.push_back({source.center+back*run+across*aside+Up*rise,back*.19f+Up*(.13f*age),size,
                             torn(light,fade*(detail ? .43f : .29f),lerp(.28f,.56f,age)),
                             {rng.value(),rng.value()-.09f*age},.34f/size,.25f});
        }
    }
    if (!cloud.empty()) puffs({out},eye,cloud);
}

void roadMist(Mesh& out, const City& city, const Vehicle& player, double time, int detail, const Frame* eye, float daylight) {
    if (player.waterTime >= 0) {
        harborSplash({out},city,player,eye,detail == 0,daylight);
        return;
    }
    if (eye) {
        metalContact({out},player,*eye,time,detail == 0);
        if (player.damage.heat > smokeThreshold)
            engineFire({out},city,spec(player.model),player.damage,player.body(),player.velocity,player.yawRate,*eye,time,detail == 0,false,daylight);
    }
    if (std::size_t(player.road) >= city.roads.size()) return;
    if (eye) lakeSpray({out},city,player,time,detail == 0 ? 12 : 6,*eye,daylight);
    if (city.roads[player.road].deck != Deck::Tunnel)
        curbSteam({out},city,player.p,time,detail == 0);
}

} // namespace night

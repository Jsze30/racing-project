#include "NSGame.h"

namespace night {
namespace {
using Wake=Airfield::Wake;

// A soft band along a path that faces the eye. Each point brings its width and its opacity.
struct Knot {V3 p; float half,opacity;};
void band(Geo g,const Frame& eye,std::span<const Knot> path,V3 light,float tear) {
    if (path.size()<2) return;
    std::uint32_t last=0;
    float run=0;
    for (std::size_t i=0;i<path.size();++i) {
        const Knot& k=path[i];
        const V3 along=path[std::min(i+1,path.size()-1)].p-path[i ? i-1 : 0].p,ray=unit(k.p-eye.origin);
        const V3 side=unit(cross(along,ray),eye.y)*k.half;
        if (i) run+=len(k.p-path[i-1].p);
        // What passes right by the lens would fill the picture.
        const float near=smooth(.5f+k.half,4.f+3*k.half,len(k.p-eye.origin));
        Mat core=torn(light,k.opacity*near,tear),rim=core;
        rim.rough=0;
        const float u=run*.09f;
        const auto v=g.vertex(k.p-side,-ray,{0,u},rim);
        g.vertex(k.p,-ray,{.5f,u},core);
        g.vertex(k.p+side,-ray,{1,u},rim);
        if (i) for (unsigned j=0;j<2;++j) {
            g.face(last+j,last+j+1,v+j);
            g.face(v+j,last+j+1,v+j+1);
        }
        last=v;
    }
}

// Blades too fast to follow. Each leaves a smear that widens with the power, thicker toward the hub, where they stand closer.
void blur(Geo hub,const Propeller& prop,float spin,float power,V3 light) {
    constexpr int around=72;
    constexpr std::array<float,6> rings{.10f,.24f,.50f,.88f,.93f,1.f};
    const float shown=smooth(.06f,.20f,power),wide=smooth(.16f,.60f,power),white=std::max({light.x,light.y,light.z});
    std::uint32_t last=0;
    for (int i=0;i<=around;++i) {
        const float a=Tau*i/around;
        const V2 d=dir(a);
        const float lobe=.5f+.5f*std::cos(prop.blades*(a-spin));
        const float smear=lerp(.62f*std::pow(lobe,5.f),.13f+.19f*lobe*lobe,wide);
        // The polished faces throw the sky back to either side.
        const float sheen=std::pow(std::abs(std::sin(a+.5f)),12.f)*(prop.turn*std::sin(a+.5f)>0 ? 1.f : .5f);
        std::uint32_t first=0;
        for (std::size_t j=0;j<rings.size();++j) {
            const float r=rings[j],solid=clamp(.42f/r,.5f,1.5f)*(j==0 || j+1==rings.size() ? 0.f : 1.f);
            const RGB color=j>3 ? prop.tip : mixColor(prop.blade,0xc8d2da,.22f*sheen);
            // Any other tear would give the disc noise, and none at all a solid plate.
            const auto v=hub.vertex({(prop.pusher ? -.04f : .04f)*prop.radius*r,d.x*r*prop.radius,d.y*r*prop.radius},{1,0,0},{},
                                    torn(color,(j>3 ? .55f : .42f)*white,shown*std::min(.7f,smear*solid*(1+sheen)),1,-.01f));
            if (!j) first=v;
        }
        if (i) for (unsigned j=0;j+1<rings.size();++j) {
            hub.face(last+j,last+j+1,first+j);
            hub.face(first+j,last+j+1,first+j+1);
        }
        last=first;
    }
}
constexpr float CrashSpeed=100; // Nothing gets worse above it.
constexpr float Blaze=.3f;      // From this share of it on a plane burns, below it only scrapes.
// The two that fly at shows leave smoke in their own color.
constexpr bool showSmoke(skyport::Craft craft) {return craft==skyport::Craft::Extra || craft==skyport::Craft::Jester;}

// Everything a crash throws starts here and follows from its strength and its age. The larger the plane, the larger and slower the fire.
struct Crash {
    V3 at,way;     // Where the plane stopped, and the way it went.
    float force,age,size;
    float ground;  // Below it.
    bool wall;     // It met something upright, so that all of it comes back.
    std::uint32_t seed;
    V3 fly(V3 from,V3 launch,float t,float drag=.5f) const {
        const float slow=1/(1+drag*t);
        const V3 p=from+V3{launch.xy()*(t*slow),launch.z*t-.5f*Gravity*t*t};
        return {p.xy(),std::max(p.z,std::min(from.z,ground+.12f*size))};
    }
};

// Fire, black smoke, sparks and what is left of the hull.
void explode(Tile& out,const Airfield::Flight& plane,const Crash& hit,const Frame& eye,bool high,V3 light,float sun) {
    const auto& type=skyport::airframe(plane.craft);
    Geo g{out.mesh};
    const float age=hit.age,size=hit.size,force=hit.force,blaze=smooth(.8f*Blaze,1.3f*Blaze,force);
    const V3 carry=hit.way*(CrashSpeed*force*(hit.wall ? -.10f : .30f)),aside=cross(Up,hit.way);
    const V3 core{hit.at.xy(),std::max(hit.at.z+.4f*type.height,hit.ground+.5f*size)};
    const float range=len(core-eye.origin);
    const float burst=1-std::exp(-5*age);
    std::vector<Puff> cloud;
    // Dust runs out over the ground, first of all and lowest.
    if (hit.at.z-hit.ground<2*size) for (int i=0;i<(high ? 22 : 12);++i) {
        Rng rng{mixBits(hit.seed+0x311u*unsigned(i+1))};
        const V2 d=dir(Tau*(i+rng.value())/(high ? 22 : 12));
        const float radius=size*(.35f+.9f*burst)*rng.range(.7f,1.2f)*(.5f+.5f*force);
        const V3 p=V3{hit.at.xy()+d*(size*(.6f+3.6f*burst*rng.range(.7f,1.1f))*(.4f+.6f*force)),hit.ground+.45f*radius}+carry*(.4f*burst*rng.value());
        cloud.push_back({p,V3{d*(.6f*radius),0},radius,torn(V3{light.x*.62f,light.y*.55f,light.z*.45f},.62f*lerp(.5f,1.f,blaze)*smooth(0,.08f,age)*smooth(1.1f,.35f,age),.6f),{rng.value(),rng.value()},.36f/radius,.3f});
    }
    if (blaze>0) for (int i=0;i<(high ? 26 : 14);++i) {
        // Soot rolls out of the fire and climbs over it, lit from below for as long as it burns.
        Rng rng{mixBits(hit.seed+0x9d3u*unsigned(i+1))};
        const float born=rng.range(.02f,.30f),t=age-born;
        if (t<=0) continue;
        const V2 d=dir(2.4f*i)*rng.range(.2f,1.7f);
        const float radius=size*(.55f+1.1f*std::sqrt(t))*rng.range(.75f,1.25f);
        const V3 p=core+size*(V3{d,rng.range(-.2f,.9f)}*(1-std::exp(-4*t)))+Up*(size*t*rng.range(1.5f,3.4f))+carry*(.35f*burst*rng.value());
        const float ember=.9f*smooth(.42f,.05f,t);
        const V3 soot=light*rng.range(.03f,.075f)+V3{1.f,.30f,.07f}*(ember*(.6f+2.4f*sun));
        cloud.push_back({p,Up*(.35f*radius),radius,torn(soot,blaze*.94f*smooth(0,.09f,t),.55f),{rng.value(),rng.value()-.25f*age},.36f/radius,.45f});
    }
    puffs(g,eye,cloud);
    cloud.clear();
    if (blaze>0) {
        // One blast at the wreck and two more where fuel is thrown ahead.
        for (int i=0;i<(high ? 4 : 2);++i) {
            Rng rng{mixBits(hit.seed+0x51du*unsigned(i+1))};
            const float t=age-(i ? .05f+.075f*i : 0.f),scale=size*(i ? rng.range(.5f,.75f) : 1.f)*blaze;
            if (t<=0) continue;
            const V3 off=i ? carry*rng.range(.08f,.30f)+aside*(size*rng.range(-2.f,2.f))+Up*(size*rng.range(0,.9f)) : V3{};
            fireball(g,{.at=core+off-Up*(.62f*scale),.ground=hit.ground,.force=24,.age=.8f*t,.seed=hit.seed+unsigned(i),.explosion=true},eye,high,sun,scale,std::max(range/size,3.5f));
        }
        const float flare=smooth(.75f,.03f,age);
        out.lights.push_back({core+Up*(1.2f*size),mixColor(0xff5915,0xffce82,flare),13*size,14500*size*size*blaze*flare*flare});
        // Burning pieces draw arcs of smoke.
        for (int i=0;i<(high ? 10 : 5);++i) {
            Rng rng{mixBits(hit.seed+0xb17u*unsigned(i+1))};
            const float reach=std::sqrt(size)*(.6f+.4f*force);
            const V3 launch=V3{dir(Tau*(i+rng.value())/(high ? 10 : 5))*rng.range(5.f,17.f),rng.range(7.f,19.f)}*reach+carry*rng.range(.1f,.7f);
            for (int k=0;k<9;++k) {
                const float t=age-.035f*k;
                if (t<=0) break;
                const float old=k/9.f,radius=size*(.13f+.26f*old)*(1-.3f*age);
                const float hot=smooth(.34f,0,old)*smooth(1.f,.5f,age);
                const V3 glow=lerp(light*.06f,V3{4.f,1.5f,.30f}*(.7f+1.6f*sun),hot);
                cloud.push_back({hit.fly(core,launch,t),launch*(.012f),radius,torn(glow,blaze*(.9f-.75f*old)*smooth(1.f,.8f,age),lerp(.35f,.7f,old)),{rng.value(),rng.value()},.34f/radius,.2f});
            }
        }
        puffs(g,eye,cloud);
    }
    // Steel on stone.
    for (int i=0;i<int((high ? 90 : 40)*(.25f+.75f*force));++i) {
        Rng rng{mixBits(hit.seed+0x2f1u*unsigned(i+1))};
        const float life=rng.range(.25f,.95f);
        if (age>=life) continue;
        const V3 launch=V3{dir(rng.range(0,Tau))*rng.range(4.f,20.f),rng.range(1.f,17.f)}*(std::sqrt(size)*(.4f+.6f*force))+carry*rng.range(0,1.2f);
        const V3 p=hit.fly(core,launch,age),ray=p-eye.origin;
        const float heat=smooth(life,.3f*life,age)*smooth(1.f,2.5f,dot(ray,eye.x));
        streak(g,p,ray,launch-Up*(Gravity*age),std::min(16.f,dot(ray,eye.x)),heat*(9+7*sun),mixColor(0xff5413,0xffce74,heat));
    }
    // Wings, tail and skin, in the colour of the plane or burnt.
    const RGB paint=planeColor(plane.craft,plane.livery);
    const Frame body=plane.frame();
    const float reach=.5f*(type.nose+type.tail);
    const auto sheet=[&](Frame f,V2 half,Rng& rng,bool burnt) {
        const Mat skin=burnt ? Mat{0x2e2a27,.9f} : lacquer(paint),lining{0x4a4d4e,.6f};
        const auto corner=[&](float x,float y) {return f.point({x*half.x*rng.range(.55f,1.f),y*half.y*rng.range(.7f,1.f),rng.range(-.12f,.12f)*half.x});};
        const V3 a=corner(-1,-1),b=corner(1,-.8f),c=corner(.25f,1),d=corner(-.6f,.75f); // Narrower outward, with a torn edge.
        g.quad(a,b,c,d,skin);
        g.quad(d,c,b,a,lining);
    };
    const auto tumble=[&](V3 from,V3 launch,float spin,Rng& rng) {
        Frame f=body;
        turnBody(f,unit(V3{rng.range(-1.f,1.f),rng.range(-1.f,1.f),rng.range(-.6f,.6f)},Up)*(spin*age));
        f.origin=hit.fly(from,launch,age,.25f);
        return f;
    };
    if (blaze>0) for (float side : {-1.f,1.f}) for (int part=0;part<2;++part) {
        Rng rng{mixBits(hit.seed+0x77u*unsigned(part+1)+(side>0 ? 0x5a1u : 0u))};
        const V3 from=body.point(part ? V3{-.8f*type.tail,side*.12f*type.halfSpan,.7f*type.height} : V3{-.15f*reach,side*.55f*type.halfSpan,.35f*type.height});
        const V3 launch=(aside*(side*rng.range(2.f,6.f))+Up*rng.range(6.f,11.f))*std::sqrt(size)+carry*rng.range(.6f,1.2f);
        sheet(tumble(from,launch,rng.range(3.f,7.f),rng),part ? V2{std::min(.16f*reach,2.2f),std::min(.15f*type.halfSpan,3.f)} : V2{std::min(.26f*reach,3.4f),std::min(.40f*type.halfSpan,6.f)},rng,part==0 && side>0);
    }
    for (int i=0;i<int((high ? 34 : 16)*(.2f+.8f*force));++i) {
        Rng rng{mixBits(hit.seed+0x40fu*unsigned(i+1))};
        const V3 launch=(V3{dir(rng.range(0,Tau))*rng.range(3.f,15.f),rng.range(3.f,17.f)})*(std::sqrt(size)*(.35f+.65f*force))+carry*rng.range(.1f,1.f);
        const V3 from=body.point({rng.range(-.7f,.7f)*reach,rng.range(-.6f,.6f)*type.halfSpan,.4f*type.height});
        const float width=size*lerp(.05f,.26f,std::pow(rng.value(),2.f));
        sheet(tumble(from,launch,rng.range(6.f,19.f),rng),{width,width*rng.range(.4f,1.f)},rng,i%2!=0);
    }
}

// The bay opens, stands up on both sides and falls back, while the plane goes on below it.
void plunge(Tile& out,const Airfield::Flight& plane,const Crash& hit,const Frame& eye,bool high,V3 light) {
    const Geo g{out.mesh};
    const float age=hit.age,size=hit.size,power=.35f+.65f*hit.force;
    const V3 aside=cross(Up,hit.way),run{(plane.p-hit.at).xy(),0},start{hit.at.xy(),hit.ground};
    const V3 deep{.19f*light.x,.40f*light.y,.43f*light.z};
    std::vector<Puff> cloud;
    const auto spray=[&](V3 p,V3 velocity,float radius,float white,float seen,Rng& rng) {
        if (seen>.01f) cloud.push_back({p,velocity*.05f,radius,torn(lerp(deep,light,white)*rng.range(.8f,1.1f),seen,lerp(.4f,.8f,white)),{rng.value(),rng.value()-.3f*age},.40f/radius,.45f});
    };
    // Jets leave low and far to the sides, high in the middle.
    const int jets=high ? 20 : 12,each=high ? 8 : 5;
    for (int i=0;i<jets*each;++i) {
        Rng jet{mixBits(hit.seed+unsigned(i%jets)*0x9d2cu)},rng{mixBits(hit.seed+unsigned(i)*0x513u)};
        const float lead=rng.value(),along=std::sqrt(jet.value()),t=age-.03f*along-rng.range(0,.05f);
        if (t<=0) continue;
        const float side=i%2 ? 1.f : -1.f,strong=jet.range(.6f,1.f)*power*std::sqrt(size);
        const V3 launch=aside*(side*strong*jet.range(1.5f,7.f)*(.6f+.4f*lead))+Up*(strong*lerp(6.f,19.f,lead))+hit.way*(strong*jet.range(0,6.f));
        const float end=2*launch.z/Gravity;
        if (t>=end) continue;
        // It leaves along the whole wing, much faster than it goes on in the air.
        const V3 from=start+run*along+aside*(side*.7f*skyport::airframe(plane.craft).halfSpan*std::pow(jet.value(),1.5f));
        const float slow=1/(1+.6f*t);
        const V3 p=from+V3{launch.xy()*(t*slow),launch.z*t*(1+1.6f*std::exp(-7*t))-.5f*Gravity*t*t};
        spray(p,launch-Up*(Gravity*t),size*(.55f+1.05f*std::sqrt(t))*rng.range(.7f,1.2f)*lerp(1.15f,.8f,lead),smooth(.1f,.7f,lead+.6f*t/end),.92f*smooth(0,.03f,t)*smooth(1,.55f,t/end),rng);
    }
    // White water boils where it went in, and mist hangs over all of it.
    for (int i=0;i<(high ? 26 : 14);++i) {
        Rng rng{mixBits(hit.seed+unsigned(i)*0x70d1u)};
        const float along=std::sqrt(rng.value()),t=age-.03f*along;
        if (t<=0) continue;
        const float radius=size*(.6f+1.5f*std::sqrt(t))*rng.range(.7f,1.2f)*power;
        const V2 d=dir(rng.range(0,Tau))*(size*rng.range(.2f,1.6f)*(.4f+1.6f*std::sqrt(t))*power);
        spray(start+run*along+V3{d,.35f*radius+(i%3 ? 0.f : 1.8f*size*std::sqrt(t))},Up*(4*size*t),radius,.9f,(i%3 ? .85f : .45f)*smooth(0,.08f,t),rng);
    }
    puffs(g,eye,cloud);
    for (int i=0;i<int((high ? 120 : 50)*power);++i) {
        Rng rng{mixBits(hit.seed+unsigned(i)*0x5f1u)};
        const float along=rng.value(),t=age-.08f*along;
        if (t<=0) continue;
        const V3 launch=(V3{dir(rng.range(0,Tau))*rng.range(2.f,10.f),rng.range(6.f,20.f)}+hit.way*rng.range(0,7.f))*(power*std::sqrt(size));
        const V3 p=start+run*along+V3{launch.xy()*t,launch.z*t-.5f*Gravity*t*t},ray=p-eye.origin;
        const float depth=dot(ray,eye.x);
        if (p.z>hit.ground) streak(g,p,ray,launch-Up*(Gravity*t),std::min(18.f,depth),rng.range(.5f,1.4f)*len(light)*smooth(.7f,3.f,depth),0xe6f3ff);
    }
}
} // namespace

void rotorBlur(Geo hub,const Aircraft::Prop& prop,float power,V3 light) {
    const V3 side=prop.axis.x ? V3{0,1,0} : V3{1,0,0};
    const Frame disc{{},prop.axis,side,cross(prop.axis,side)};
    blur(hub.local(disc),prop,prop.phase+.5f*Pi,power,light);
}

bool Airfield::Pilot::wrecked(const City& city) const {return impact>0 && wake.force>=Blaze && !sinking(city);}

bool Airfield::Pilot::sinking(const City& city) const {
    if (impact<=0 || !waterAt(wake.spot.xy())) return false;
    const auto& type=skyport::airframe(plane.craft);
    const Frame body=pose(wake.spot,plane.yaw,plane.pitch,plane.roll);
    const V3 tip=wingTip(plane.craft);
    float low=wake.spot.z-flightSurface(city,wake.spot.xy());
    for (V3 point : {tip,V3{tip.x,-tip.y,tip.z},V3{type.nose,0,type.height*.38f},V3{-type.tail,0,type.height*.42f}}) {
        const V3 at=body.point(point);
        low=std::min(low,at.z-flightSurface(city,at.xy()));
    }
    return low<.4f+.03f*CrashSpeed*wake.force; // As far as it comes in one step.
}

void Wake::follow(const Pilot& pilot,const City& city,float dt) {
    const auto& plane=pilot.plane;
    const auto& type=skyport::airframe(plane.craft);
    boom+=dt;
    touch+=dt;
    if (plane.speed>=Sound && pilot.last.speed<Sound && boom>4) boom=0;
    if (pilot.grounded && !grounded) {
        touch=0;
        force=sat(-pilot.last.velocity.z/5.f);
        spot=plane.p;
    }
    if (pilot.impact==1) {
        force=plane.damage>=1 ? 1.f : sat(len(pilot.last.velocity)/CrashSpeed);
        spot=plane.p;
    }
    grounded=pilot.grounded;
    clock+=dt;
    if (clock<Step && count) return;
    clock=0;
    head=(head+int(marks.size())-1)%int(marks.size());
    count=std::min(count+1,int(marks.size()));
    ++serial;
    const Frame body=plane.frame();
    const V3 tip=wingTip(plane.craft);
    Mark& m=marks[std::size_t(head)];
    m={.p=body.point({tip.x,0,tip.z}),.wing=body.y*tip.y};
    m.floor=flightSurface(city,plane.p.xy());
    const bool water=waterAt(plane.p.xy());
    if (skyport::rotorcraft(plane.craft)) return;
    if (pilot.grounded && touch<.5f && !water) m.smoke=(.6f+.4f*force)*smooth(.35f,.9f,plane.speed/type.rotate);
    if (pilot.grounded && type.floats && water) m.spray=sat(smooth(.25f,1.1f,plane.speed/type.rotate)*(.5f+.5f*smooth(1,0,touch)));
    if (pilot.grounded || pilot.impact>0) return;
    const float height=plane.p.z-m.floor;
    m.vapor=smooth(.46f,.86f,pilot.load/type.pull)*smooth(.9f,1.5f,plane.speed/type.rotate);
    const bool stunt=showSmoke(plane.craft),jet=type.engine==skyport::Engine::Jet || type.engine==skyport::Engine::Fan;
    m.trail=stunt ? smooth(.86f,.98f,plane.power) : jet ? smooth(1000,1500,plane.p.z)*smooth(.15f,.6f,plane.power) : 0.f;
    if (water) m.spray=smooth(14+.6f*type.halfSpan,5,height)*smooth(30,95,plane.speed);
}

void Game::drawPlaneWake(Tile& tile,const Airfield::Pilot& flown,const Frame& eye,int detail,float sun) const {
    if (!flown.active) return;
    Mesh& out=tile.mesh;
    const float ahead=sat(float(accumulator/FixedDt));
    const auto plane=flown.shown(ahead);
    const auto& type=skyport::airframe(plane.craft);
    const auto& fit=fittings(plane.craft);
    const Wake& wake=flown.wake;
    const Frame body=plane.frame();
    const V3 light=airLight(*city,plane.p,sun)*.8f;
    const Geo g{out};
    const auto mark=[&](int i) -> const Wake::Mark& {return wake.marks[std::size_t((wake.head+i)%int(wake.marks.size()))];};

    const float size=type.halfSpan/7;
    // One band from the plane back to where it began to leave a trail.
    std::vector<Knot> path;
    const auto trail=[&](V3 start,float share,float lift,float life,float width,float growth,float strength,float Wake::Mark::* amount,V3 tint,float tear,float forming=0) {
        path.clear();
        const auto flush=[&] {
            band(g,eye,path,tint,tear);
            path.clear();
        };
        if (!wake.count) return;
        const float fresh=mark(0).*amount;
        if (fresh>0) path.push_back({start,width,forming>0 ? 0.f : fresh*strength});
        const int stride=detail ? 2 : 1;
        V3 swing{}; // Where the plane trails off the path of its wings. The band leaves it there and eases back onto the path.
        for (int i=wake.serial%stride;i<wake.count;i+=stride) {
            const float age=wake.clock+i*Wake::Step;
            if (age>=life) break;
            const auto& m=mark(i);
            const V3 at=m.p+m.wing*share;
            if (path.size()<2 && i<5*stride && dot(at-start,body.x)>-.3f) continue; // Still beside the plane, or up to a step ahead of the picture.
            if (path.size()==1 && i+stride<wake.count) {
                const auto& next=mark(i+stride);
                const V3 way=unit(at-next.p-next.wing*share),off=start-at;
                swing=off-way*dot(off,way);
                if (len(swing)>4*size) swing={};
            }
            const float t=age/life,seen=m.*amount*strength*(1-t)*(1-t)*(forming>0 ? smooth(0,forming,age) : 1.f);
            if (seen<.004f) {
                if (path.size()>1) {path.push_back({at,width+growth*age,0}); flush();}
                path.clear();
                continue;
            }
            path.push_back({at+swing*std::exp(-7*age)+Up*(lift-.35f*age),width+growth*age,seen});
        }
        flush();
    };
    for (float side : {-1.f,1.f})
        trail(body.point({fit.tip.x,side*fit.tip.y,fit.tip.z}),side,0,.75f+.35f*size,.035f+.02f*size,.32f,.62f,&Wake::Mark::vapor,light,.12f);
    if (showSmoke(plane.craft)) {
        // Smoke in the colour of the plane, as at a show.
        const RGB color=mixColor(planeColor(plane.craft,plane.livery),0xffffff,.45f);
        const V3 smoke=V3{float(color>>16),float((color>>8)&255),float(color&255)}/255.f*std::max({light.x,light.y,light.z});
        trail(body.point({-type.tail,0,fit.tip.z}),0,0,8,.16f,.42f,.85f,&Wake::Mark::trail,smoke,.42f,.05f);
    } else {
        for (V3 jet : fit.jets) if (jet.x!=0) for (float side : {-1.f,1.f}) if (jet.y!=0 || side>0)
            trail(body.point({jet.x-3,side*jet.y,jet.z}),side*jet.y/fit.tip.y,0,9,.22f*size+.1f,.34f,.5f,&Wake::Mark::trail,light,.35f,.12f); // The vapor needs a moment to freeze.
    }

    if (flown.impact>0) {
        const float ground=flightSurface(*city,wake.spot.xy()),reach=std::max(.5f*(type.nose+type.tail),type.halfSpan);
        const bool wet=flown.sinking(*city);
        const V3 met=flown.grounded ? body.point({.8f*type.nose,0,0}) : wake.spot;
        const Crash hit{.at=wet ? wake.spot : met,.way=unit(V3{body.x.xy(),0},{1,0,0}),.force=wake.force,.age=std::max(0.f,1-flown.impact-(1-ahead)*FixedDt),.size=clamp(.32f*reach,1.8f,9.f),
                        .ground=ground,.wall=!flown.grounded && wake.spot.z-ground>reach,.seed=mixBits(std::uint32_t(wake.spot.x*7.f)^std::uint32_t(wake.spot.y*13.f))};
        if (wet) plunge(tile,plane,hit,eye,detail==0,light);
        else explode(tile,plane,hit,eye,detail==0,light,sun);
        return;
    }

    std::vector<Puff> cloud;
    const float speed=plane.speed,root=std::sqrt(size);
    const auto rush=[&](float turns) {return float(std::remainder(-seconds*turns,1.));}; // Noise that streams aft.
    // Low over the bay the wake tears two walls of spray off the water. They stand below the plane from the first moment.
    if (const float torrent=flown.grounded || !wake.count ? 0.f : mark(0).spray; torrent>.02f) {
        constexpr int steps=14;
        constexpr std::array<V2,4> wall{{{0,.55f},{.34f,1},{.72f,.7f},{1,0}}}; // Height, and how dense it is there.
        const V3 way=unit(V3{plane.velocity.xy(),0},{dir(plane.yaw),0}),aside=cross(Up,way);
        const float reach=(26+.16f*speed)*root,height=(3.f+.028f*speed)*root;
        Geo sheet=g;
        for (float side : {-1.f,1.f}) {
            std::uint32_t last=0;
            for (int i=0;i<=steps;++i) {
                const float u=float(i)/steps,back=u*reach,rise=height*u/(u+.09f);
                const V3 foot=V3{plane.p.xy(),wake.marks[std::size_t(wake.head)].floor}+way*(.6f*type.nose-back)+aside*(side*(.25f+.21f*back)*root);
                const float shown=.85f*torrent*smooth(0,.13f,u)*smooth(1,.45f,u);
                std::uint32_t first=0;
                for (std::size_t j=0;j<wall.size();++j) {
                    const V3 p=foot+Up*(wall[j].x*rise)+aside*(side*wall[j].x*rise*.8f);
                    const auto v=sheet.vertex(p,unit(eye.origin-p),{.16f*wall[j].x*rise+side,.05f*back+rush(1.7f)},torn(light,shown*wall[j].y,lerp(.35f,.8f,wall[j].x),lerp(1.f,.55f,wall[j].x)));
                    if (!j) first=v;
                }
                if (i) for (unsigned j=0;j+1<wall.size();++j) {
                    sheet.face(last+j,last+j+1,first+j);
                    sheet.face(first+j,last+j+1,first+j+1);
                }
                last=first;
            }
        }
    }
    // Drops in the air race past the lens, beside the way ahead and not in it.
    if (const float wet=flown.grounded || !wake.count ? 0.f : mark(0).spray; wet>.02f) {
        const V3 onward{unit(plane.velocity.xy(),dir(plane.yaw)),0},beside=cross(Up,onward);
        Rng drop{mixBits(unsigned(std::int64_t(seconds*120)))};
        for (int i=0;i<(detail ? 24 : 48);++i) {
            const float away=drop.range(5.f,46.f),side=drop.range(2.5f,6+.35f*away);
            const V3 p=eye.origin+onward*away+beside*(i%2 ? side : -side)+Up*drop.range(-6.f,3.f);
            const float shine=drop.range(.2f,.7f);
            if (p.z>mark(0).floor+.2f) streak(g,p,p-eye.origin,-plane.velocity,std::min(14.f,away),shine*wet*len(light),0xe6f3ff);
        }
    }
    const int stride=detail ? 3 : 2;
    const auto lay=[&](float life,float Wake::Mark::* amount,auto&& put) {
        for (int i=wake.serial%stride;i<wake.count;i+=stride) {
            const auto& m=mark(i);
            const float age=wake.clock+i*Wake::Step,t=age/life;
            if (t>=1) break;
            if (m.*amount<=0) continue;
            Rng drops{mixBits(std::uint32_t(m.p.x*7.f)^std::uint32_t(m.p.y*13.f))};
            for (float side : {-1.f,1.f}) put(m,unit(V3{m.wing.xy(),0},{0,1,0}),side,age,t,drops);
        }
    };
    lay(2.1f,&Wake::Mark::spray,[&](const Wake::Mark& m,V3 aside,float side,float age,float t,Rng& drops) {
        const float gone=1/(1+1.5f*age),spread=(1.1f+drops.range(7.f,11.f)*age*gone)*root;
        const float rise=(.3f+drops.range(9.f,15.f)*age*gone-2.6f*age*age)*root,radius=(.9f+4.4f*std::sqrt(t))*root;
        cloud.push_back({V3{m.p.xy(),m.floor}+aside*(side*spread)+Up*std::max(.2f*radius,rise),aside*(side*.5f*radius)+Up*(1.6f*(1-t)*root),radius,
                         torn(light,.62f*m.spray*(1-t)*(1-t)*smooth(0,.05f,t),lerp(.45f,.8f,t)),{drops.value(),drops.value()},.30f/radius,.35f});
    });
    // The tires spin up in smoke that the plane drags along for a moment and then leaves behind on the runway.
    lay(2.2f,&Wake::Mark::smoke,[&](const Wake::Mark& m,V3 aside,float side,float,float t,Rng& roll) {
        const float radius=(.6f+3.6f*std::sqrt(t))*root;
        const V3 way=cross(aside,Up);
        cloud.push_back({V3{m.p.xy(),m.floor}+aside*(side*(fit.main.y+(.6f+3.2f*std::sqrt(t))*root))-way*(fit.tip.x-fit.main.x-.55f*speed*(1-std::exp(-3*t)))+Up*(.7f*radius+1.4f*t),way*(.8f*radius),radius,
                         torn(light*1.25f,m.smoke*(1-t)*(1-t),lerp(.3f,.75f,t)),{roll.value(),roll.value()},.34f/radius,.25f});
    });
    // Standing on its engines a plane blows dust off the ground, or spray off the water, out in a ring.
    const float under=flightSurface(*city,plane.p.xy()),above=plane.p.z-under;
    const float wash=skyport::drone(plane.craft) ? clamp(type.halfSpan*.32f,.14f,.45f) : 1.f;
    const float blow=type.hover && plane.damage<1 ? smooth(.5f,1.3f,plane.tilt)*smooth(16*wash,3*wash,above)*smooth(38,14,speed)*
                     (flown.grounded ? smooth(.1f,.7f,plane.power) : 1.f)*std::sqrt(wash) : 0.f;
    if (blow>.02f) {
        const bool wet=waterAt(plane.p.xy());
        const V3 tone=wet ? light : V3{light.x*.80f,light.y*.72f,light.z*.60f};
        // A low skirt that runs outward, and the gusts that tear off it.
        const float foot=.5f*type.halfSpan,wind=wet ? .8f : .5f;
        const auto ring=[&](float radius,float height,float opacity) {return std::pair{V2{foot+radius*wash,height*wash},torn(tone,wind*blow*opacity,2.5f,opacity)};};
        const std::array<std::pair<V2,Mat>,5> skirt{{ring(0,.15f,0),ring(2.5f,.4f,.8f),ring(6,1.1f,1),ring(10,2.2f,.5f),ring(15,3.6f,0)}};
        sleeve({out,pose({plane.p.xy(),under},0)},skirt,detail ? 18 : 30,{4,.07f});
        const int count=detail ? 16 : 32;
        for (int i=0;i<count;++i) {
            const double turns=seconds*.85+i*.618034;
            const float t=float(turns-std::floor(turns));
            Rng place{mixBits(unsigned(i)*2654435761u+unsigned(std::int64_t(std::floor(turns))))};
            const V3 away{dir(Tau*(i+place.value())/count),0};
            const float reach=.6f*type.halfSpan+wash*(2+11*std::sqrt(t))*(.8f+.4f*place.value()),radius=wash*(1.f+3.4f*t);
            const V2 at=plane.p.xy()+away.xy()*reach;
            cloud.push_back({{at,flightSurface(*city,at)+.35f*radius+wash*2.2f*t*t*place.range(.4f,1.2f)},away*(1.3f*radius*(1-.6f*t)),radius,
                             torn(tone,(wet ? .75f : .5f)*blow*smooth(0,.14f,t)*(1-t)*(1-t),lerp(.35f,.75f,t)),{place.value(),place.value()},.30f/radius,.25f});
        }
    }
    if (!cloud.empty()) puffs(g,eye,cloud);

    // The smears drift slowly round, as they do on film.
    const float drift=float(std::remainder(seconds*5.,double(Tau)));
    const float turning=propPower(plane);
    if (turning>.06f) for (const auto& prop : fit.props) if (prop.radius>0) for (float side : {-1.f,1.f}) if (prop.hub.y!=0 || side>0)
        blur({out,body.compose(pose({prop.hub.x,side*prop.hub.y,prop.hub.z},0))},prop,-prop.turn*drift,turning,light);
}

// Hits resolve on the firing step. Compress the visual flight into the first
// half of the interval so even a long shot has time to show its impact.
void Game::drawGunfire(Tile& tile,const Frame& eye,int detail,float sun) const {
    Geo g{tile.mesh};
    const float glow=4.f+6.f*sun;
    const auto travel=[](float reach){return .012f+.04f*sat(reach/560.f);};
    const auto impact=[&](V3 at,V3 path,float age,std::uint32_t seed,bool hit,bool stopped) {
        const float t=age-travel(len(path)),life=stopped ? .34f : hit ? .12f : .075f;
        if (t<0 || t>=life || dot(at-eye.origin,eye.x)<.4f) return;
        const bool wet=!hit && std::abs(at.z-waterLevel(at.xy()))<.5f && waterAt(at.xy());
        const float phase=t/life,heat=smooth(1,.15f,phase);
        const float size=clamp(.012f*len(at-eye.origin),.34f,3.6f)*(stopped ? 2.f : hit ? 1.f : .7f);
        const V3 back=-unit(path);
        const V3 center=at+back*(.08f*size);
        const RGB tint=wet ? 0xc2eaff : stopped ? 0xff6725 : hit ? 0xffb54e : 0xffdc97;
        const float burst=smooth(.7f,.03f,phase);
        const float radius=size*(.48f+.8f*phase);
        wisp(g,center,-eye.y*radius,eye.z*radius,tint,glow*burst);
        if (stopped && burst>0) {
            tile.lights.push_back({center,tint,4*size,2200*size*size*burst});
            vapor(g,eye,center,eye.y*size*2,back*size,Up*size,0xff4e18,glow*.48f*burst);
        }
        // A narrow fan of spray, a short stone chip or a longer shower of hot metal.
        Rng rng{mixBits(seed)};
        const int count=(detail ? 4 : 7)*(stopped ? 3 : hit ? 2 : 1);
        for (int i=0;i<count;++i) {
            const V3 scatter{dir(Tau*(i+rng.value())/count),rng.range(-.6f,1.25f)};
            const V3 out=unit(scatter+(wet ? Up*1.8f : back*.8f));
            const float run=size*rng.range(.55f,1.7f);
            const V3 p=center+out*(run*(.06f+phase))-Up*(.5f*Gravity*t*t);
            const float width=.055f*size*heat;
            g.cone(p-out*(run*(.12f+.21f*heat)),p,0,width,lit(i%3 ? tint : 0xfff6d9,glow*heat),4);
        }
    };
    const auto shot=[&](const Gun& weapon,const Airfield::Flight& plane) {
        if (weapon.hit>0) {
            const float age=weapon.hitAge();
            // Sparks follow the struck airframe briefly, then fall behind.
            const V3 at=weapon.contact+weapon.carry*(age/(1+1.8f*age));
            impact(at,weapon.impactPath,age,weapon.hitSerial,true,weapon.disabled);
        }
        if (weapon.flash<=0 || len2(weapon.muzzle-eye.origin)>2500*2500) return;
        const V3 path=weapon.end-weapon.muzzle;
        const float reach=len(path),age=Gun::Flash-weapon.flash;
        if (reach<.04f) return;
        const V3 ray=path/reach;
        const Frame body=plane.frame();
        const V3 mount=fittings(plane.craft).gun(weapon.left ? -1.f : 1.f);
        const V3 barrel=body.point(mount);
        const bool drone=skyport::drone(plane.craft),heli=skyport::helicopter(plane.craft);
        const RGB tint=drone ? 0x71ddff : heli ? 0xff852a : 0xffad39;
        const float flash=smooth(.06f,.014f,age);
        if (flash>0) {
            // The white core and broken tongues ride the muzzle, including in a roll.
            Rng rng{mixBits(weapon.serial)};
            const float distance=len(barrel-eye.origin);
            // A drone's FPV lens can sit just a few centimetres behind the muzzle.
            const float room=smooth(.2f,1.35f,distance);
            const float length=(drone ? .48f : heli ? 1.55f : 2.25f)*rng.range(.84f,1.12f)*(.45f+.55f*flash)*lerp(.53f,1.f,room);
            const float width=length*clamp(.007f*distance/length,lerp(.012f,.032f,room),.16f);
            const V3 core=barrel+ray*(.35f*length);
            g.cone(barrel,core,.24f*width,width,lit(0xfff4cc,glow*flash),6);
            g.cone(core,barrel+ray*length,width,0,lit(tint,glow*flash),6);
            const int tongues=drone ? 3 : heli ? 4 : 5;
            const float angle=rng.value()*Tau;
            for (int i=0;i<tongues;++i) {
                const V2 d=dir(angle+Tau*i/tongues);
                const V3 tip=core+(body.y*d.x+body.z*d.y)*(width*rng.range(1.8f,3.4f))+ray*(length*rng.range(.03f,.38f));
                g.cone(core,tip,.58f*width,0,lit(tint,glow*.68f*flash),4,false);
            }
            vapor(g,eye,core,body.y*(4*width),ray*(.72f*length),body.z*(4*width),tint,glow*.54f*flash);
            if (distance<90) tile.lights.push_back({core,tint,3*length,630*length*length*flash});
        }
        // The tracer stays on the fired line even as the camera and wing move.
        const float head=reach*sat((age+.002f)/travel(reach));
        // Keep the first frame connected to the gun even on a 30 Hz display.
        const float sweep=sat((age-.035f)/.05f);
        const float tail=std::max(dot(barrel-weapon.muzzle,ray),head*sweep*sweep*sweep);
        if (head>tail+.03f) {
            const V3 a=weapon.muzzle+ray*tail,b=weapon.muzzle+ray*head;
            const float root=clamp(.00175f*len(a-eye.origin),.0003f,.65f);
            const float tip=clamp(.0026f*len(b-eye.origin),.005f,1.65f);
            const V3 shoulder=lerp(a,b,.8f);
            g.cone(a,shoulder,root,.85f*tip,lit(tint,glow*1.08f),5);
            g.cone(shoulder,b,.85f*tip,tip,lit(0xfff4d7,glow*1.65f),5);
            wisp(g,b,-eye.y*(3*tip),eye.z*(3*tip),tint,glow*.52f);
        }
        if (weapon.impact && !weapon.struck) impact(weapon.end,path,age,weapon.serial,false,false);
    };
    const auto smoke=[&](const Airfield::Flight& plane) {
        if (plane.damage<=.12f || len2(plane.p-eye.origin)>2500*2500) return;
        const auto& size=skyport::airframe(plane.craft);
        const float scale=clamp(.26f*size.halfSpan,.2f,5.f);
        const Frame body=plane.frame();
        const V3 at=body.point({-.22f*size.tail,0,.58f*size.height});
        const V3 light=airLight(*city,plane.p,sun);
        const auto seed=mixBits(unsigned(plane.craft)+unsigned(plane.livery)*39);
        if (plane.wreck>0 && plane.wreck<1.25f) {
            const Crash hit{plane.p,body.x,1,plane.wreck,scale,plane.p.z,false,seed};
            if (waterAt(plane.p.xy())) plunge(tile,plane,hit,eye,detail==0,light);
            else explode(tile,plane,hit,eye,detail==0,light,sun);
        }
        if (plane.wreck>0 && waterAt(plane.p.xy())) return;
        const float loss=smooth(.12f,.96f,plane.damage),fade=smooth(14,10,plane.wreck);
        std::vector<Puff> cloud;
        const int count=detail ? 12 : 23;
        const float life=plane.wreck>0 ? 3.f : 1.2f;
        for (int i=0;i<count;++i) {
            const double turns=seconds/life+double(i)/count;
            const float t=float(turns-std::floor(turns)),age=t*life;
            Rng rng{mixBits(seed+unsigned(i)*723u+unsigned(std::floor(turns)))};
            const float r=scale*(.25f+1.8f*t)*rng.range(.82f,1.22f);
            const V3 drift{rng.range(-.4f,.6f),rng.range(-.45f,.45f),rng.range(1.7f,2.3f)};
            const V3 p=at-plane.velocity*(age/(1+.24f*age))+drift*(age*scale);
            const float ember=plane.damage>=1 ? smooth(.23f,.015f,t) : 0.f;
            const V3 tint=light*lerp(.44f,.045f,loss)+V3{3.8f,1.1f,.22f}*ember;
            cloud.push_back({p,Up*r*.42f-plane.velocity*(life*.47f/count),r,
                             torn(tint,fade*loss*(1-t)*.86f,.54f),{rng.value(),rng.value()},.33f/r,.3f});
        }
        puffs(g,eye,cloud);
    };
    if (pilot.active) {
        const auto plane=pilot.shown(sat(float(accumulator/FixedDt)));
        shot(gun,plane);
        if (pilot.impact<=0 && lastView==View::Chase) smoke(plane);
    }
    for (const auto& r:race.rivals) if (r.out()==Mode::Plane) {
        shot(r.gun,r.pilot.plane);
        if (r.pilot.impact<=0) smoke(r.pilot.plane);
    }
    for (const auto& f:airfield.flights) smoke(f);
    for (const auto& f:airfield.parked) smoke(f);
}
} // namespace night

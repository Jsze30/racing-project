#include "NSMesh.h"
#include <initializer_list>
#include <numbers>

namespace night {
namespace {

float phase(double time, double period) {
    return static_cast<float>(std::remainder(time,period) * (2*std::numbers::pi/period));
}

float flash(double time, double period) {
    return 1-smooth(.06f,.23f,static_cast<float>(std::abs(std::remainder(time,period))));
}

// The longer legs are the fast crossings. Slow down and bank through the turns.
Frame circuit(V3 center, V2 radii, double time, double period, float bankLimit) {
    V2 d=dir(phase(time,period));
    V2 tangent{-radii.x*d.y,radii.y*d.x};
    float omega=Tau/static_cast<float>(period);
    float lateral=omega*omega*radii.x*radii.y/len(tangent);
    float bank=clamp(std::atan(lateral/Gravity),-bankLimit,bankLimit);
    return pose(center+V3{radii.x*d.x,radii.y*d.y,0},heading(tangent),0,bank);
}

void lens(Geo g, V3 p, float radius, Mat m) {
    V3 x{radius,0,0}, y{0,radius,0}, z{0,0,radius};
    for (V3 side : {x,-x}) {
        V3 next=cross(Up,side);
        g.tri(p+side,p+next,p+z,m);
        g.tri(p+next,p-side,p+z,m);
        g.tri(p+next,p+side,p-z,m);
        g.tri(p-side,p+next,p-z,m);
    }
}

Mat runningLight(float side) {
    return lit(side<0 ? 0xff3828 : 0x62e6ae,5);
}

// Transverse sections from stern to bow, with independent rake and tumblehome.
std::array<V3,4> section(float x, float bottom, float top, float halfWidth,
                         float upperWidth, float rake=0) {
    return {{{x,-halfWidth,bottom},{x,halfWidth,bottom},
             {x+rake,upperWidth,top},{x+rake,-upperWidth,top}}};
}

void shell(Geo g, std::initializer_list<std::array<V3,4>> sections, Mat body, Mat roof) {
    const auto& stern=*sections.begin();
    g.quad(stern[3],stern[2],stern[1],stern[0],body);
    for (std::size_t k=1;k<sections.size();++k) {
        const auto& a=sections.begin()[k-1];
        const auto& b=sections.begin()[k];
        for (int i=0;i<4;++i) {
            int j=(i+1)%4;
            g.quad(a[i],a[j],b[j],b[i],i==2 ? roof : body);
        }
    }
    const auto& bow=sections.begin()[sections.size()-1];
    g.quad(bow[0],bow[1],bow[2],bow[3],body);
}

void windows(Geo g, float halfWidth, float start, float end, float sill, float height,
             int count, RGB color) {
    float bay=(end-start)/count;
    for (float side : {-1.f,1.f}) {
        for (int i=0;i<count;++i) {
            V3 center{start+(i+.5f)*bay,side*(halfWidth+.025f),sill};
            V3 edge{side*bay*(count==1 ? .49f : .42f),0,0};
            V3 up=Up*height;
            float glow=count==1 ? 1.25f : (i%4==1 ? .55f : 1.65f);
            g.quad(center+edge,center-edge,center-edge+up,center+edge+up,lit(color,glow));
        }
    }
}

void commuter(Geo world, V3 focus, double time, int detail) {
    // Stay inside the harbor all the way around Breakwater. The old inland
    // crossing at this altitude runs through the Helix skyline.
    Frame route=circuit({0,840,280},{607,1410},time+49,212,.22f);
    Geo train=world.local(route);
    bool close=detail<2 && len2(route.origin-focus)<1100*1100;
    Mat pearl=steel(0xa9bcc5,.27f), keel=steel(0x26364a);
    for (int i=-1;i<=1;++i) {
        Geo car=train.local(V3{22.f*i,0,0});
        float tail=i==-1 ? -8.f : -10.f;
        float nose=i==1 ? 7.f : 10.f;
        shell(car,{section(tail,-1.7f,.8f,1.65f,2.1f),
                   section(nose,-1.7f,.8f,1.65f,2.1f)},keel,pearl);
        shell(car,{section(tail,.7f,2.2f,2.1f,2.1f),
                   section(nose,.7f,2.2f,2.1f,2.1f)},glass(),pearl);
        windows(car,2.1f,tail+.35f,nose-.35f,.92f,1,close ? 7 : 1,0xffd99d);
        if (i<1) car.box({11,0,.15f},{2.2f,3.25f,3.15f},rubber());
        for (float side : {-1.f,1.f}) {
            Geo runner=car.local(V3{0,side*1.8f,-1.15f});
            shell(runner,{section(-7,-.7f,.35f,.32f,.55f,-.6f),
                          section(6,-.7f,.35f,.32f,.55f,1.7f)},pearl,keel);
            if (close) runner.box({-5,0,-.72f},{2.8f,.42f,.08f},lit(0xb1daeb,2));
        }
    }
    shell(train,{section(28.9f,-1.7f,2.2f,1.65f,2.1f),
                 section(34,-1.1f,.6f,1.2f,1.38f,-.65f)},pearl,glass(0x253d50));
    shell(train,{section(-33,-1.35f,.75f,1.3f,1.5f,1),
                 section(-29.9f,-1.7f,2.2f,1.65f,2.1f)},keel,pearl);
    for (float side : {-1.f,1.f}) {
        lens(train,{33.77f,side*.92f,-.5f},.44f,lit(0xe1f4ff,6));
        lens(train,{-32.75f,side*1.1f,-.95f},.39f,lit(0xff4934,4));
    }
    lens(train,{0,0,-1.72f},.46f,lit(0xff402c,.45f+6*flash(time,2.4)));
}

// The broadside is canted down toward the quays. Carry the same light bands
// around the tapered ends so there's still a signature when seen bow-on.
Mesh envelope(bool vesper, bool ribbed) {
    Mesh mesh;
    Geo g{mesh};
    const Mat pearl{0xc7d7de,.38f,.34f,.18f}, keel=steel(0x24344a);
    const Mat ink=lit(vesper ? 0x321632 : 0x072944,.42f);
    const Mat piping=lit(vesper ? 0xff486c : 0x2ceacf,3.7f);
    const Mat cloth=lit(vesper ? 0x942242 : 0x126a82,.58f);
    constexpr V2 stations[]={{-78,0},{-72,.29f},{-56,.69f},{-40,1},
                             {40,1},{57,.89f},{70,.63f},{77,.32f},{79,0}};
    constexpr V2 hoop[]={{0,-23},{12,-21},{18,-16},{20,-13},{20.5f,-11.5f},
                         {23,9},{22.6f,10.4f},{18,17},{10,21},{0,22}};
    const Mat panels[]={keel,cloth,pearl,piping,ink,piping,cloth,pearl,pearl};
    static_assert(std::size(hoop)==std::size(panels)+1);
    for (float side : {-1.f,1.f}) {
        auto point=[side](V2 station,V2 rib) {
            return V3{station.x,side*rib.x*station.y,rib.y*station.y};
        };
        for (std::size_t i=1;i<std::size(stations);++i) {
            for (std::size_t j=0;j<std::size(panels);++j) {
                V2 a=hoop[j], b=hoop[j+1];
                if (side<0) std::swap(a,b);
                V3 p=point(stations[i-1],a), q=point(stations[i-1],b);
                V3 r=point(stations[i],b), s=point(stations[i],a);
                if (i==1) g.tri(p,r,s,panels[j]);
                else if (i+1==std::size(stations)) g.tri(p,q,r,panels[j]);
                else g.quad(p,q,r,s,panels[j]);
            }
        }
        if (ribbed) {
            for (int i=-4;i<=4;++i) {
                V2 station{9.6f*i,1.008f};
                V3 w{.38f*side,0,0};
                for (int j : {0,1,7,8}) {
                    V3 a=point(station,hoop[j]), b=point(station,hoop[j+1]);
                    g.quad(a-w,b-w,b+w,a+w,steel());
                }
            }
            g.box({10,side*5,-29},{26,.55f,.4f},lit(0xffcb87,1.7f));
        }
        V3 rise=unit(V3{0,side*2.5f,20.5f});
        g.text({0,side*22,-1.25f},{side,0,0},rise,vesper ? "VESPER" : "HELIX",
               19.8f,lit(vesper ? 0xffedcc : 0xdcffff,5.4f),vesper ? .65f : .75f);

        // Bifurcated tail with illuminated tips and swept stabilizers.
        Geo fin=g.local({-59,0,0},0,side*Pi*.5f);
        shell(fin,{section(3,-13,14,2,2),section(32,14*side-6,14*side+6,.8f,.8f)},cloth,keel);
        fin.box({32,0,14*side},{1,1.7f,12},piping);
        Geo foil=g.local({-59,side*14,0},side*1.94f);
        shell(foil,{section(-4,-2,2,10,10),section(16,-.4f,.9f,4,4,-1)},keel,cloth);
        lens(foil,{16,0,.2f},.88f,runningLight(side));
        Geo pod=g.local({-28,side*14,-19});
        shell(pod,{section(-11,-2,2,2,2),section(8,-1.6f,2,1.7f,2,3)},keel,pearl);
        pod.box({-11,0,0},{.4f,3.6f,2.9f},piping);
    }
    shell(g,{section(-12,-25,-21,4,6,-5),section(-4,-29,-21,6,6),
             section(24,-29,-21,6,6),section(36,-24,-21,2,3)},keel,pearl);
    windows(g,6,-4,24,-27.5f,3.7f,9,0xffc274);
    return mesh;
}

void airship(Geo world, Frame route, V3 focus, double time, int detail, bool vesper) {
    // Only the seams and cabin fittings drop out at distance.
    static const Mesh west=envelope(true,false), westNear=envelope(true,true);
    static const Mesh south=envelope(false,false), southNear=envelope(false,true);
    float range=detail==0 ? 1180 : detail==1 ? 880 : 600;
    bool close=len2(route.origin-focus)<range*range;
    Geo g=world.local(route);
    g.mesh.append(vesper ? (close ? westNear : west) : (close ? southNear : south),g.frame);
    float pulse=flash(time,2.1);
    lens(g,{-73,0,32.6f},1.25f,lit(0xff3021,.65f+8*pulse));
    lens(g,{9,0,-29},1.1f,lit(0xff4628,.7f+7*pulse));
    lens(g,{79,0,0},.86f,lit(0xfff0cf,3));
}

void courier(Geo world, Frame route, V3 focus, double time, int detail) {
    Geo g=world.local(route);
    Mat ceramic=steel(0xb6c3c5), graphite=steel(0x2d3d4b);
    float distance=len(route.origin-focus);
    lens(g,{-3.15f,0,-.28f},.22f,lit(0xffefe1,.65f+4*flash(time,1.8)));
    if (distance>1150) {
        g.tri({-2,-4,.9f},{-2,4,.9f},{3,0,-.5f},ceramic);
        g.tri({-2,4,.9f},{-2,-4,.9f},{-3.2f,0,-.34f},graphite);
        for (float side : {-1.f,1.f})
            lens(g,{.45f,side*4.4f,.9f},.2f,runningLight(side));
        return;
    }
    shell(g,{section(-3.2f,-.34f,.62f,.56f,.51f,.55f),
             section(.85f,-.85f,1.05f,1.06f,.78f),
             section(3.1f,-.5f,.1f,.65f,.62f,-.3f)},ceramic,glass());
    for (float side : {-1.f,1.f}) {
        Geo wing=g.local(V3{0,0,.33f},side*Pi*.5f);
        shell(wing,{section(.52f,0,.28f,1.2f,1),
                    section(4,.54f,.74f,.52f,.45f)},graphite,ceramic);
        Geo pod=g.local(V3{0,side*4,.9f});
        shell(pod,{section(-1.9f,-.36f,.4f,.38f,.3f),
                   section(1.5f,-.32f,.36f,.5f,.3f,-.55f)},graphite,ceramic);
        lens(pod,{.45f,side*.4f,0},.2f,runningLight(side));
        if (detail<2 && distance<480)
            pod.box({-.45f,0,-.365f},{1.95f,.47f,.045f},lit(0xd3eafa,2));
    }
}

// A low glass canopy over a twin-keel taxi. Keep the running lights and the
// full span of the underbody even when the cabin is down to a single pixel.
void skycar(Geo world, Frame route, V3 focus, int detail, RGB color) {
    Geo g=world.local(route);
    const Mat paint{color,.28f,.42f,.22f}, sill=steel(0x283447);
    float distance=len(route.origin-focus);
    bool close=distance<(detail==0 ? 880 : 680);
    if (close) {
        shell(g,{section(-4.6f,-.38f,.54f,1.33f,1.68f),
                 section(2,-.7f,.5f,1.34f,1.66f),
                 section(4.9f,-.45f,.07f,1,1.24f)},paint,sill);
        shell(g,{section(-3.6f,.5f,1.49f,1.44f,1.07f,1.8f),
                 section(3,.4f,1.44f,1.36f,1,-2.4f)},glass(0x26516a),paint);
    } else {
        V3 a{-4.9f,-2,-.64f}, b{-4.9f,2,-.64f}, c{4.9f,1.46f,-.5f}, d{4.9f,-1.46f,-.5f};
        V3 roof{-1,0,1.5f};
        g.quad(a,b,c,d,sill);
        g.tri(a,d,roof,paint);
        g.tri(d,c,roof,paint);
        g.tri(c,b,roof,paint);
        g.tri(b,a,roof,paint);
    }
    for (float side : {-1.f,1.f}) {
        Geo runner=g.local(V3{0,side*1.65f,-.33f});
        if (close) {
            shell(runner,{section(-4.9f,-.55f,.75f,.55f,.45f),
                          section(3.7f,-.32f,.32f,.28f,.46f,-1)},sill,paint);
        }
        V3 a{-4.3f,0,-.56f}, b{1.7f,0,-.4f}, w{0,.2f,0};
        runner.quad(a-w,a+w,b+w,b-w,lit(0x66d8ff,2.2f));
        V3 edge{0,.39f,0}, up{0,0,.45f};
        V3 tail{-4.95f,0,-.15f}, nose{3.8f,0,-.26f};
        runner.quad(tail+edge,tail-edge,tail-edge+up,tail+edge+up,lit(0xff432e,6));
        runner.quad(nose-edge,nose+edge,nose+edge+up,nose-edge+up,lit(0xd4eeff,7));
    }
}

// Both sides meet the raked stem at the waterline, independent of deck roll.
void bowWash(Geo g, float bow, float side, float drive, float fade, double time, int drops) {
    const float pulse=std::sin(phase(time,1.37)+side*1.4f);
    const float lift=drive*(.47f+.09f*pulse);
    auto point=[&](float aft,float beam,float height) {
        return V3{bow-aft,side*beam,height-.12f*(1-fade)};
    };
    const V3 stem=point(1.65f,.28f,.065f);
    const V3 root=point(4.6f,1.82f,.055f);
    const V3 crest=point(4.6f,2.32f+.59f*drive,.08f+lift);
    const V3 foot=point(4.6f,2.38f+1.07f*drive,.029f);
    const V3 lip=point(6.9f,3.55f+.93f*drive,.06f+lift*.47f);
    const V3 edge=point(6.95f,3.6f+1.42f*drive,.032f);
    const V3 end=point(8.5f+6*drive,3.57f+1.76f*drive,.024f);
    auto facet=[&](V3 a,V3 b,V3 c,Mat m) {
        if (side>0) g.tri(a,b,c,m);
        else g.tri(a,c,b,m);
    };
    const Mat foam{0xc2d8d6,.49f}, face{0x70959f,.21f};
    facet(stem,crest,root,foam);
    facet(root,crest,lip,foam);
    facet(root,lip,end,Mat{0x92b1b7,.4f});
    facet(stem,foot,crest,face);
    facet(crest,foot,edge,face);
    facet(crest,edge,lip,face);
    facet(lip,edge,end,face);

    // Spray peels off the moving lip and falls back under gravity.
    Rng rng{side>0 ? 0x41c7u : 0x9e23u};
    for (int i=0;i<drops;++i) {
        const float fraction=rng.value();
        const V3 source=lerp(crest,lip,fraction);
        const float rise=drive*rng.range(1.15f,2.45f);
        const float life=(rise+std::sqrt(rise*rise+2*Gravity*source.z))/Gravity;
        const double cycle=time/rng.range(.68f,.89f)+i/double(drops);
        const float age=static_cast<float>(cycle-std::floor(cycle))*life;
        const V3 velocity{-drive*rng.range(2.8f,5.3f),side*drive*rng.range(2.1f,3.3f),rise};
        const V3 p=source+velocity*age-Up*(.5f*Gravity*age*age);
        const float size=smooth(0,.055f,age)*smooth(0,.105f,p.z);
        const V3 tail=(velocity-Up*(Gravity*age))*(.022f*size);
        const V3 radius=Up*(drive*size*rng.range(.021f,.048f));
        facet(p-tail+radius,p-tail-radius,p+tail,foam);
    }
}

// Trace the stern at earlier points on the crossing so the wake bends through turns.
void wake(Geo world, Frame route, V3 center, V2 radii, double sailing, double period,
          float length, double time, int detail, float distance) {
    const float range=detail==0 ? 270.f : 175.f;
    const float proximity=smooth(range,range*.62f,distance);
    const float swell=std::sin(phase(time,3.8));
    const float stern=-length*.5f;
    Geo level=world.local(route);
    const double lifetime=length*.85/5;
    double age=lifetime;
    float drive=0;
    Frame middle{}, tip{};
    if (proximity>0) {
        const V2 arm=(route.origin-center).xy();
        const float speed=len(V2{-radii.x*arm.y/radii.y,radii.y*arm.x/radii.x})*Tau/float(period);
        drive=proximity*sat(speed/8.f);
        age=length*.85/std::max(5.f,speed);
        middle=circuit(center,radii,sailing-age*.365,period,0);
        tip=circuit(center,radii,sailing-age,period,0);
    }
    for (float side : {-1.f,1.f}) {
        const V3 a{-length*.43f,side*3.4f,.075f}, b{-length*.81f,side*(5.4f+swell*.25f),.06f};
        const V3 c{-length*1.35f,side*8.7f,.04f};
        const V3 width{0,.68f,0};
        if (proximity==0) {
            level.quad(a+width*.3f,b+width,b-width,a-width*.3f,Mat(0x8ca3ae,.48f));
            level.tri(b-width,b+width,c,Mat(0x566f7f,.46f));
            continue;
        }
        const V3 start=lerp(route.point(a),route.point({stern+.35f,side*3.34f,.095f}),proximity);
        const V3 peak=lerp(route.point(b),middle.point({stern,side*(4.6f+drive+.26f*swell),.06f}),proximity);
        const V3 end=lerp(route.point(c),tip.point({stern,side*(6.3f+3*drive),.028f}),proximity);
        const V3 beam=lerp(route.y,middle.y,proximity)*(.68f+.57f*drive);
        const V3 roll=peak+Up*(drive*(.16f+.045f*side*swell));
        for (float flank : {-1.f,1.f}) {
            const V3 outer=start+route.vector(width)*(flank*(.3f+.41f*drive));
            const V3 shoulder=peak+beam*flank;
            const bool outside=flank==side;
            const Mat m{mixColor(0x8ca3ae,outside ? 0x57818e : 0xabc5c8,proximity),
                        lerp(.48f,outside ? .18f : .45f,proximity)};
            if (flank>0) {
                world.quad(start,outer,shoulder,roll,m);
                world.tri(roll,shoulder,end,Mat{0x566f7f,.46f});
            } else {
                world.quad(outer,start,roll,shoulder,m);
                world.tri(shoulder,roll,end,Mat{0x566f7f,.46f});
            }
        }
        const bool fine=distance<range*.64f;
        bowWash(level,-stern,side,drive,proximity,time,fine ? (detail==0 ? 6 : 3) : 0);
        if (!fine) continue;

        // Detached foam and small slick facets travel aft and taper away.
        const int count=detail==0 ? 7 : 4;
        for (int i=0;i<count;++i) {
            const double cycle=time/lifetime+i/double(count)+side*.13;
            const float u=static_cast<float>((cycle-std::floor(cycle))*lifetime/age);
            if (u>=1) continue;
            const V3 p=lerp(lerp(start,peak,u),lerp(peak,end,u),u);
            const float scale=drive*4*u*(1-u);
            const V3 across=lerp(route.y,tip.y,u);
            const V3 patch{p.xy()+across.xy()*(side*(i%2 ? 1.82f : -1.61f)),.032f};
            const V3 along=lerp(route.x,tip.x,u)*(scale*(.55f+.28f*(i%3)));
            const V3 shard=across*(.21f*scale)-Up*(.055f*scale);
            world.tri(patch-along,patch-shard,patch+along,
                      i%3 ? Mat{0x9db7ba,.43f} : Mat{0x5a8492,.12f});
        }
    }
}

void ferry(Geo world, V3 focus, V3 center, V2 radii, double sailing, double period,
           double time, int detail, float length, RGB stripe) {
    Frame route=circuit(center,radii,sailing,period,0);
    float distance=len(route.origin-focus);
    if (distance>3100) return;
    bool close=detail<2 && distance<(detail==0 ? 560 : 360);
    float wave=std::sin(phase(time,4.3));
    Geo level=world.local(route);
    Geo g=level.local({0,0,.095f*wave},0,.009f*std::sin(phase(time,5.7)),.019f*wave);
    float stern=-length*.5f, bow=length*.5f;
    Mat ivory{0xd8d7cb,.47f}, slate=steel(0x32414d);
    shell(g,{section(stern,-1,2.5f,3.25f,3.8f,-.45f),
             section(bow-7,-1,2.5f,3.4f,3.8f),
             section(bow-2,-1,3.15f,.3f,.44f,2)},Mat(stripe),slate);
    shell(g,{section(stern+2,2.45f,5.4f,3.32f,3.32f,1),
             section(bow-7,2.45f,5.4f,3.32f,3.32f,-1.4f)},ivory,ivory);
    windows(g,3.32f,stern+3.5f,bow-8.7f,3.25f,1.38f,close ? int(length/3) : 1,0xffc782);
    shell(g,{section(stern+5,5.35f,8.1f,1.18f,1,-1),
             section(stern+8,5.35f,8.1f,1.18f,1,-1)},Mat(stripe),slate);
    Geo bridge=g.local(V3{bow-11,0,5.4f});
    shell(bridge,{section(-3,-.05f,2.05f,2.55f,2.9f,-.6f),
                  section(2,-.05f,2.05f,2.55f,2.9f,.68f)},glass(0x334556),ivory);
    bridge.box({-.5f,0,2.13f},{6.8f,6.3f,.23f},ivory);
    bridge.box({-1,0,3.7f},{.24f,.24f,3},slate);
    lens(bridge,{-1,0,5.25f},.25f,lit(0xfff1ce,5));
    for (float side : {-1.f,1.f})
        lens(bridge,{1.9f,side*3.12f,2.24f},.2f,runningLight(side));
    if (close) {
        g.box({-2.5f,0,5.51f},{length-11,7.08f,.27f},slate);
        bridge.box({-1,0,4.31f},{.28f,3.1f,.22f},ivory,phase(time,2.6));
        for (float side : {-1.f,1.f})
            g.box({-3.7f,side*3.81f,2.36f},{length-6.7f,.16f,.22f},rubber());
    }
    if (distance<900 && detail<2)
        wake(world,route,center,radii,sailing,period,length,time,detail,distance);
}

void buoy(Geo world, V3 focus, V2 p, float side, double time) {
    if (len2(p-focus.xy())>1250*1250) return;
    float swell=std::sin(phase(time+side*.3,3.1));
    Geo g=world.local({p,.15f*swell},0,.07f*swell,.05f*std::cos(phase(time,4.1)));
    Mat enamel{side<0 ? 0x17765fU : 0xab3828U,.38f};
    g.cone({0,0,-.45f},{0,0,.87f},1.24f,.85f,enamel,6);
    g.cone({0,0,.84f},{0,0,3.1f},.55f,.22f,steel(0xb3b9b2),5);
    lens(g,{0,0,3.24f},.35f,lit(side<0 ? 0x62e6ae : 0xff3828,.6f+5*flash(time,4)));
}

} // namespace

void cityMotion(Mesh& out, const City&, V3 focus, double time, int detail) {
    Geo world{out};
    commuter(world,focus,time,detail);
    airship(world,circuit({-565,1050,164},{102,595},time-10,380,.04f),focus,time,detail,true);
    airship(world,circuit({0,-84,162},{533,387},time+82,287,.04f),focus,time+.9,detail,false);
    courier(world,circuit({-567,619,67},{108,550},time+6,138,.27f),focus,time,detail);
    courier(world,circuit({461,192,91},{126,555},time+89,157,.27f),focus,time+1,detail);

    // Independent flight levels across the basin. The lower western routes
    // turn back before the stays at High Span. Share phase speed within a lane.
    for (double offset : {7.,31.,48.})
        skycar(world,circuit({0,120,54},{598,610},time+offset,83,.36f),focus,detail,0xff9c34);
    for (double offset : {9.,56.,98.})
        skycar(world,circuit({535,630,80},{93,1000},time+offset,136,.36f),focus,detail,0xbad8ea);
    for (double offset : {13.,29.,62.})
        skycar(world,circuit({-548,531,104},{107,634},time+offset,89,.36f),focus,detail,0xff633e);

    // Keep each service clear of the bridge piers and the island shoreline.
    ferry(world,focus,{-580,1090,0},{126,84},time+34,132,time,detail,28,0x245463);
    ferry(world,focus,{0,75,0},{550,355},time+95,427,time+1,detail,38,0x923a2d);
    ferry(world,focus,{110,2200,0},{825,242},time+301,650,time+2,detail,46,0x233c56);
    for (float side : {-1.f,1.f}) {
        buoy(world,focus,{-580+136*side,1210},side,time);
        buoy(world,focus,{-580+136*side,1620},side,time+1.5);
    }
}

} // namespace night

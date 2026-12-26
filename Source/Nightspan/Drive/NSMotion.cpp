#include "NSPanels.h"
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

// The sky train: three round cars on one hull line, 67 m long, with bellows between them. Its middle floats at the origin.
constexpr RGB Saloon=0xffd99d; // The windows, until somebody knows the hour.
Mesh skyTrain(bool close) {
    Mesh mesh;
    Geo g{mesh};
    const Mat pearl{0xdfe5e6,.30f,.10f,0,Surface::Paint}, keel{0x24384a,.32f,.15f,0,Surface::Paint}, stripe{0xc8552f,.32f,.10f,0,Surface::Paint}, pane{Saloon,.2f,.05f,1.2f};
    // S runs from the nose to the tail, T around the body from its keel to its roof.
    constexpr float Tip=33.8f, Taper=9.5f;
    const auto skin=[&](float at,float t) {
        const float x=Tip-at, u=sat((std::abs(x)-(Tip-Taper))/Taper), k=std::sqrt(std::max(.0004f,1-u*u*u));
        const V2 d=dir(t);
        const float y=2.12f*lerp(1.f,.62f,u*u)*k*std::copysign(std::pow(std::abs(d.y),.62f),d.y), z=-d.x*std::pow(std::abs(d.x)+1.e-4f,-.30f);
        return V3{x,y,lerp(.25f,-.55f,u*u)+k*(z<0 ? 1.92f : 1.98f)*z};
    };
    std::vector<Column> at;
    const auto line=[&](float x) {at.push_back({Tip-x,0});};
    for (int i=0;i<=(close ? 9 : 4);++i) for (float s:{-1.f,1.f}) line(s*(Tip-Taper*std::pow(float(i)/(close ? 9.f : 4.f),1.7f)));
    // The gaps between the cars, and a pillar every 1.9 m.
    for (float x:{-11.f,11.f}) for (float d:{-.55f,.55f}) line(x+d);
    if (close) for (int car=-1;car<=1;++car) for (int k=0;k<9;++k) for (float d:{-.78f,.78f}) line(22.f*float(car)+1.95f*float(k-4)+d);
    std::sort(at.begin(),at.end(),[](const Column& a,const Column& b) {return a.s<b.s;});
    const std::vector<float> rows=close ? std::vector{0.f,.45f,.80f,1.18f,1.36f,1.60f,1.98f,2.30f,2.72f,Pi} : std::vector{0.f,.80f,1.60f,1.98f,Pi};
    const int n=int(rows.size())-1;
    for (float side:{1.f,-1.f}) {
        Mesh half;
        sheet(Geo{half},at,n,[&](const Column&,int j) {return rows[std::size_t(j)];},skin,[&](int i,int j) {
            const float x=Tip-.5f*(at[std::size_t(i)].s+at[std::size_t(i)+1].s), low=rows[std::size_t(j)];
            if (std::abs(std::abs(x)-11)<.5f) return &Hollow;
            const bool band=low>1.55f && low<1.9f;
            if (band && std::abs(x)>Tip-6.5f) return &Black;
            if (band) {
                const float place=std::remainder(x,22.f), bay=std::abs(std::remainder(place,1.95f));
                return !close || (std::abs(place)<8.6f && bay<.78f) ? &pane : &pearl;
            }
            return low<1.1f ? &keel : low<1.5f && close ? (low<1.3f ? &stripe : &pearl) : &pearl;
        });
        if (side<0) {
            for (auto& v:half.vertices) {v.p.y=-v.p.y; v.n.y=-v.n.y;}
            for (std::size_t k=0;k<half.indices.size();k+=3) std::swap(half.indices[k+1],half.indices[k+2]);
        }
        mesh.append(half,{});
        // Runners that carry it, on short struts, with the glow of their field below.
        for (int car=-1;car<=1;++car) {
            const float x=22.f*float(car), y=side*1.75f;
            shell(g.local(V3{0,y,-2.05f}),{section(x-7.4f,-.18f,.18f,.10f,.16f),section(x-6,-.36f,.30f,.30f,.40f),
                                           section(x+6,-.36f,.30f,.30f,.40f),section(x+7.6f,-.10f,.16f,.08f,.12f)},keel,pearl);
            if (!close) continue;
            for (float d:{-4.6f,4.6f}) g.beam({x+d,y,-1.8f},{x+d*.94f,side*1.5f,-1.1f},.5f,.22f,keel);
            g.box({x,y,-2.43f},{9.6f,.34f,.05f},lit(0xb1daeb,2));
            // A door in every car, with its rain rail.
            for (float d:{-9.3f,9.3f}) {
                if (std::abs(x+d)>Tip-Taper) continue;
                g.box({x+d,side*2.10f,.55f},{1.10f,.10f,2.35f},Black);
                g.box({x+d,side*2.13f,.55f},{.98f,.10f,2.23f},pearl);
                g.box({x+d,side*2.17f,1.05f},{.62f,.06f,.95f},pane);
            }
        }
    }
    if (close) for (int car=-1;car<=1;++car) {
        g.box({22.f*float(car)-3,0,2.24f},{3.4f,1.7f,.24f},steel(0xa9b4b8,.4f));
        g.box({22.f*float(car)+3,0,2.24f},{2.2f,1.5f,.20f},steel(0xa9b4b8,.4f));
    }
    return mesh;
}

void commuter(Geo world, V3 focus, double time, int detail, float daylight) {
    // Stay inside the harbor all the way around Breakwater. The old inland
    // crossing at this altitude runs through the Helix skyline.
    Frame route=circuit({0,840,280},{607,1410},time+49,212,.22f);
    Geo train=world.local(route);
    static const std::array<Mesh,2> bodies{skyTrain(false),skyTrain(true)};
    const auto start=world.mesh.vertices.size();
    world.mesh.append(bodies[detail<2 && len2(route.origin-focus)<1100*1100],route);
    if (daylight>.5f) for (auto& v:std::span(world.mesh.vertices).subspan(start)) if (v.mat.color==Saloon) v.mat=Smoke;
    for (float side : {-1.f,1.f}) {
        lens(train,{32.2f,side*.72f,-.95f},.34f,lit(0xe1f4ff,6));
        lens(train,{-32.2f,side*.72f,-.95f},.34f,lit(0xff4934,4));
    }
    lens(train,{0,0,-1.72f},.46f,lit(0xff402c,.45f+6*flash(time,2.4)));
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
           double time, int detail, int size, RGB color, std::string_view name, float daylight) {
    Frame route=circuit(center,radii,sailing,period,0);
    float distance=len(route.origin-focus);
    if (distance>3100) return;
    constexpr float Lengths[]{28,38,46};
    float wave=std::sin(phase(time,4.3));
    Geo level=world.local(route);
    Geo g=level.local({0,0,.095f*wave},0,.009f*std::sin(phase(time,5.7)),.019f*wave);
    const int step=std::max(detail,distance<110 ? 0 : distance<(detail==0 ? 560 : 360) ? 1 : 2);
    ferryBoat(g,size,color,name,daylight,step);
    // The radar turns above the bridge.
    Geo mast=g.local({.21f*Lengths[size]-5.55f,0,11.2f});
    lens(mast,{0,0,.25f},.25f,lit(0xfff1ce,5));
    if (step<2) mast.box({.12f,0,-1.1f},{.28f,3.1f,.22f},{0xd8d7cb,.47f},phase(time,2.6));
    if (distance<900 && detail<2)
        wake(world,route,center,radii,sailing,period,Lengths[size],time,detail,distance);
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

void cityMotion(Mesh& out, const City&, V3 focus, double time, int detail, float daylight) {
    Geo world{out};
    commuter(world,focus,time,detail,daylight);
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
    ferry(world,focus,{-580,1090,0},{126,84},time+34,132,time,detail,0,0x245463,"SANDPIPER",daylight);
    ferry(world,focus,{0,75,0},{550,355},time+95,427,time+1,detail,1,0x923a2d,"CORMORANT",daylight);
    ferry(world,focus,{110,2200,0},{825,242},time+301,650,time+2,detail,2,0x233c56,"GREAT HERON",daylight);
    for (float side : {-1.f,1.f}) {
        buoy(world,focus,{-580+136*side,1210},side,time);
        buoy(world,focus,{-580+136*side,1620},side,time+1.5);
    }
}

} // namespace night

#include "NSDockLife.h"
#include "NSPanels.h"
#include "NSSea.h"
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

// Keep each service clear of the bridge piers and the island shoreline.
struct Service {V3 center; V2 radii; double lead,period; RGB color; std::string_view name;}; // Lead is her start on the round, in seconds.
constexpr Service Services[]{{{-580,1090,0},{126,84},34,132,0x245463,"SANDPIPER"},
                             {{0,75,0},{550,355},95,427,0x923a2d,"CORMORANT"},
                             {{110,2200,0},{825,242},301,650,0x233c56,"GREAT HERON"}};
constexpr float Lengths[]{28,38,46};

// She leaves foam wherever she has been, so it bends through her turns, and it rides on the waves.
void wake(Geo world, const City& city, const Sea& sea, V3 focus, int size, double sailing, int detail, float daylight) {
    const Service& service=Services[size];
    const auto at=[&](double age) {return circuit(service.center,service.radii,sailing-age,service.period,0);};
    const Frame route=at(0);
    const float length=Lengths[size],speed=len(route.origin-at(.1).origin)*10,drive=sat(speed/7);
    const V3 light=airLight(city,{route.origin.xy(),500},daylight);
    const auto corner=[&](V2 p, float lift, float body, float tear) {
        const float far=len(p-focus.xy());
        const float z=far<235 ? sea.at(p).z*smooth(235,150,far) : 0.f; // Further out the sheet of the sea is flat.
        const V2 grain=p/5.3f;
        world.mesh.vertices.push_back({{p,z+lift+.0009f*far},Up,{grain.x-std::round(focus.x/5.3f),grain.y-std::round(focus.y/5.3f)},torn(light*.88f,.85f,tear,body)});
    };
    const auto join=[&](std::uint32_t row, int columns) {
        for (std::uint32_t k=0;k+1<std::uint32_t(columns);++k) {
            const std::uint32_t a=row+k,b=a+std::uint32_t(columns);
            world.mesh.indices.insert(world.mesh.indices.end(),{a,b+1,a+1,a,b,b+1});
        }
    };
    // The wash of the screws astern, and an arm that peels off either side of the stem.
    for (int lane=-1;lane<=1;++lane) {
        const float life=lane ? 9.f : 34.f;
        const int rows=detail==0 ? 26 : 14;
        for (int i=0;i<=rows;++i) {
            const float u=float(i)/float(rows),age=life*u*u;
            const Frame then=at(age);
            const float out=float(lane)*(.8f+3.3f*sat(age*speed/(.22f*length))+.26f*speed*age),half=lane ? .5f+.34f*age : 2.5f+.9f*std::sqrt(age);
            const V2 middle=then.point({lane ? .46f*length : -.47f*length,out,0}).xy();
            const float foam=drive*(lane ? .74f*std::exp(-age/3.6f) : .88f*std::exp(-age/12))*smooth(1,.6f,u);
            for (float side : {-1.f,-.6f,0.f,.6f,1.f})
                corner(middle+then.y.xy()*(side*half),.05f,std::abs(side)==1 ? 0.f : foam,-.75f);
            if (i) join(std::uint32_t(world.mesh.vertices.size())-10,5);
        }
    }
    // Her stem parts the water, which stands up against the plates and rolls over.
    constexpr float stations[][3]={{.485f,.15f,.35f},{.45f,.9f,.8f},{.39f,1.8f,.9f},{.32f,2.7f,.62f},{.24f,3.5f,.34f},{.13f,3.8f,.08f}}; // Along her, half her width there, and height.
    for (float side : {-1.f,1.f}) {
        bool joined=false;
        for (const auto& [along,beam,height] : stations) {
            const auto place=[&](float y) {return route.point({along*length,side*y,0}).xy();};
            const float roll=1+.14f*std::sin(phase(sailing,1.37)+9*along+side),wide=.7f+3.2f*(.485f-along)*2;
            corner(place(beam-.1f),height*drive*.7f*roll,.9f*drive,.7f);
            corner(place(beam+.4f*wide),height*drive*roll,.85f*drive,.7f);
            corner(place(beam+wide),.03f,.1f*drive,.7f);
            if (joined) join(std::uint32_t(world.mesh.vertices.size())-6,3);
            joined=true;
        }
    }
}

void ferry(Geo world, const City& city, const Sea& sea, V3 focus, int size, double time, int detail, float daylight) {
    const auto& [center,radii,lead,period,color,name]=Services[size];
    const double sailing=time+lead;
    time+=size;
    Frame route=circuit(center,radii,sailing,period,0);
    float distance=len(route.origin-focus);
    if (distance>3100) return;
    float wave=std::sin(phase(time,4.3));
    const Swell swell=distance<235 ? sea.at(route.origin.xy()) : Swell{};
    Geo g=world.local(route).local({0,0,.095f*wave+.6f*swell.z*smooth(235,150,distance)},0,.009f*std::sin(phase(time,5.7)),.019f*wave);
    const int step=std::max(detail,distance<110 ? 0 : distance<(detail==0 ? 560 : 360) ? 1 : 2);
    ferryBoat(g,size,color,name,daylight,step);
    // The radar turns above the bridge.
    Geo mast=g.local({.21f*Lengths[size]-5.55f,0,11.2f});
    lens(mast,{0,0,.25f},.25f,lit(0xfff1ce,5));
    if (step<2) mast.box({.12f,0,-1.1f},{.28f,3.1f,.22f},{0xd8d7cb,.47f},phase(time,2.6));
    if (distance<900 && detail<2)
        wake(world,city,sea,focus,size,sailing,detail,daylight);
}

// The sea washes around whatever stands on its bed and leaves a soft collar of foam, in calm water hardly any.
void collars(Geo world, const City& city, const Sea& sea, V3 focus, float daylight) {
    constexpr float reach=150;
    if (seaChart().at(focus.xy()).shore<-reach) return;
    const V3 light=airLight(city,{focus.xy(),500},daylight);
    const int column=cellCoord(focus.x),row=cellCoord(focus.y);
    for (int y=row-1;y<=row+1;++y) for (int x=column-1;x<=column+1;++x) {
        const auto cell=city.cells.find(cellKey(x,y));
        if (cell==city.cells.end()) continue;
        for (const Footprint& f:cell->second.fixtures) {
            const V2 middle=f.base.xy();
            const float far=len(middle-focus.xy());
            // Boats and pontoons reach one metre down and ride the waves. Their boxes are wider than a bow, foam would show that.
            if (far>reach || f.base.z>-1.05f || f.base.z+f.height<1.2f || seaChart().at(middle).shore<1 || waterLevel(middle)!=0) continue;
            const V2 out=dir(f.yaw),side=right(out);
            const auto first=std::uint32_t(world.mesh.vertices.size());
            const float open=seaChart().at(middle).open,shown=smooth(reach,.7f*reach,far)*lerp(.10f,1.f,sat(2*open));
            for (int i=0;i<=12;++i) {
                // Three points round each corner, with the first one again at the end.
                const V2 q=dir(radians(15+30.f*float(i%12)));
                const V2 corner=out*(std::copysign(.5f*f.size.x,q.x))+side*(std::copysign(.5f*f.size.y,q.y)),away=out*q.x+side*q.y;
                const Swell swell=sea.at(middle+corner+away*.5f);
                const float wide=lerp(.5f,1.1f,sat(2*open))+sat(.5f+1.1f*swell.velocity.z)+.35f*std::sin(5.1f*float(i%12)+middle.x);
                for (const float edge:{-.05f,.45f,1.f}) {
                    const V2 p=middle+corner+away*(wide*edge),grain=p/3.1f,near=focus.xy()/3.1f;
                    world.mesh.vertices.push_back({{p,swell.z+.05f+.0009f*far},Up,{grain.x-std::round(near.x),grain.y-std::round(near.y)},
                        torn(light*.70f,.62f,-.42f,shown*(edge==1 ? 0.f : edge>0 ? .5f : .8f))});
                }
                if (i) for (std::uint32_t k=0;k<2;++k) {
                    const std::uint32_t a=first+std::uint32_t(3*i-3)+k,b=a+3;
                    world.mesh.indices.insert(world.mesh.indices.end(),{a,b+1,a+1,a,b,b+1});
                }
            }
        }
    }
}

void buoy(Geo world, const Sea& sea, V3 focus, V2 p, float side, double time) {
    const float far=len(p-focus.xy());
    if (far>1250) return;
    float swell=std::sin(phase(time+side*.3,3.1));
    Geo g=world.local({p,.05f*swell+(far<235 ? sea.at(p).z*smooth(235,150,far) : 0.f)},0,.07f*swell,.05f*std::cos(phase(time,4.1)));
    Mat enamel{side<0 ? 0x17765fU : 0xab3828U,.38f};
    g.cone({0,0,-.45f},{0,0,.87f},1.24f,.85f,enamel,6);
    g.cone({0,0,.84f},{0,0,3.1f},.55f,.22f,steel(0xb3b9b2),5);
    lens(g,{0,0,3.24f},.35f,lit(side<0 ? 0x62e6ae : 0xff3828,.6f+5*flash(time,4)));
}

} // namespace

void ferrySolids(V3 near, double time, std::vector<std::pair<Footprint,V3>>& out) {
    for (int i=0;i<3;++i) {
        const auto& [center,radii,lead,period,color,name]=Services[i];
        const auto at=[&](double ahead) {return circuit(center,radii,time+lead+ahead,period,0);};
        const Frame route=at(0);
        if (len2(route.origin-near)>150*150) continue;
        const V3 velocity=(at(.05).origin-at(-.05).origin)/.1f;
        // Her sides run straight for three quarters of her length and then close to the stem.
        for (V3 part : {V3{-.125f,.75f,7.4f},V3{.33f,.16f,5.2f},V3{.45f,.09f,2.2f}})
            out.push_back({{route.point({part.x*Lengths[i],0,-1.5f}),{part.y*Lengths[i],part.z},heading(route.x.xy()),9},velocity});
    }
    dock::launchSolids(near,time,out);
}

void cityMotion(Mesh& out, const City& city, const Sea& sea, V3 focus, double time, int detail, float daylight) {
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

    collars(world,city,sea,focus,daylight);
    for (int i=0;i<3;++i) ferry(world,city,sea,focus,i,time,detail,daylight);
    for (float side : {-1.f,1.f}) {
        buoy(world,sea,focus,{-580+136*side,1210},side,time);
        buoy(world,sea,focus,{-580+136*side,1620},side,time+1.5);
    }
}

} // namespace night

#include "NSDockLife.h"
#include "NSBoat.h"
#include "NSSea.h"
#include <atomic>
#include <future>
#include <memory>

namespace night::dock {
namespace {

constexpr Mat White{0xeceeea,.5f,0,.06f},Wood{0xa7835c,.72f},Iron{0x35424d,.5f,.4f},Hose{0xd8a02a,.6f};
constexpr float Pier=1.5f,Float=.6f,North=410,South=524; // As NSDock.cpp lays them out.

float wave(double time,double period,float shift=0) {return std::sin(float(std::fmod(time,period)/period)*Tau+shift);}

// ---- People

struct Hand {
    enum Prop {None,Trolley,Lance,Rod};
    V3 p; float yaw; Duty::Task task; float run,seat; unsigned seed; Prop prop=None;
};
const std::vector<Hand>& hands() { // In the dock's own frame. Those who walk do so across the way they face.
    static const std::vector<Hand> all=[] {
        std::vector<Hand> made{
            {{-19.4f,501.6f,Shelf},-.4f,Duty::Idle,0,0,0x12u},
            {{-18.9f,500.7f,Shelf},2.4f,Duty::Idle,0,0,0x77u},
            {{-4.6f,518.4f,Shelf},0,Duty::Catch,8,0,0x2a1u},
            {{-3.1f,470.2f,Shelf},-.2f,Duty::Idle,0,0,0x909u},
            {{-18.4f,417.4f,Shelf},0,Duty::Ticket,0,0,0x71cu},
            {{36,488.9f,Float},-1.4f,Duty::Idle,0,0,0x1b7u},
            {{37.1f,489.1f,Float},-2.2f,Duty::Idle,0,0,0x5d3u},
            {{44,North+.5f,Pier},.9f,Duty::Idle,0,0,0x661u},
            {{71,North-.2f,Pier},.5f*Pi,Duty::Case,22,0,0x3e9u},
            {{105.1f,North+1.5f,Pier},.12f,Duty::Hold,0,0,0x8d1u,Hand::Rod},
            {{52,South,Pier},.5f*Pi,Duty::Push,22,0,0x4f7u,Hand::Trolley},
            {{80,South-.5f,Pier},-1.3f,Duty::Idle,0,0,0x20bu},
            {{102,South-2.8f,Pier},-.3f,Duty::Idle,0,0,0xa13u},
            {{95.8f,513.5f,Float+.1f},-1.2f,Duty::Gauge,0,0,0x51f3u},
            {{-32.9f,542.3f,Shelf},.5f*Pi,Duty::Returns,0,0,0x3341u},
            {{Bench.x,Bench.y-.44f,Shelf},.12f,Duty::Idle,0,.45f,0x3c5u},
            {{Bench.x,Bench.y+.44f,Shelf},-.16f,Duty::Idle,0,.45f,0x2b4u}};
        // Whoever washes the hull on its cradle beside the yard.
        const Frame wash=pose({-33.5f,440,Shelf},.2f).compose(pose({1.2f,4.3f,0},-.5f*Pi));
        made.push_back({wash.origin,heading(wash.x.xy()),Duty::Hold,0,0,0x6d2u,Hand::Lance});
        // On the terrace, at the tables of NSDock.cpp.
        for (V2 seat:{V2{0,-1},V2{0,1},V2{1,-1},V2{2,1},V2{2,-1}}) {
            const Frame at=pose({-18.5f,511+8*(seat.x-1),Shelf},.4f*seat.x).compose(pose({seat.y*.85f,0,0},seat.y>0 ? Pi : 0));
            made.push_back({at.origin,heading(at.x.xy()),seat.x==1 ? Duty::Ticket : Duty::Idle,0,.47f,unsigned(0x1a7+37*int(seat.x)+int(seat.y)*5)});
        }
        return made;
    }();
    return all;
}

void trolley(Geo g) { // In front of whoever pushes it, its handle in their hands.
    for (float s:{-1.f,1.f}) {
        g.beam({.36f,s*.25f,1.10f},{.52f,s*.25f,.26f},.035f,.035f,Iron);
        for (float x:{.62f,1.2f}) g.tube({x,s*.22f,.10f},{x,s*.28f,.10f},.10f,rubber(),8);
    }
    g.beam({.36f,-.3f,1.10f},{.36f,.3f,1.10f},.04f,.04f,Iron);
    g.box({.92f,0,.24f},{.86f,.58f,.06f},Wood);
    g.box({.80f,0,.42f},{.50f,.52f,.28f},{0x2a6fa8,.55f});
    g.box({.80f,.02f,.72f},{.50f,.50f,.28f},{0xe8701f,.55f});
    g.torus({1.2f,0,.33f},Up,.17f,.05f,{0xc4b48c,.85f},10,4);
}

void rod(Geo g,const Sea& sea,double time) { // The float drifts a little and dips now and then.
    const float bite=smooth(.965f,1,wave(time,11.7))*wave(time,.41);
    const V3 grip{.24f,0,1.0f},bend{2.3f,0,2.45f},tip{3.3f,.02f*wave(time,5.1),2.95f-.12f*std::abs(bite)};
    g.cone(grip,bend,.018f,.010f,Iron,5,false);
    g.cone(bend,tip,.010f,.005f,Iron,4,false);
    g.tube({.46f,0,1.16f},{.46f,.09f,1.16f},.045f,Iron,8);
    V3 bob=g.frame.point({6.6f+.25f*wave(time,17),.3f*wave(time,13,2),0});
    bob.z=sea.at(bob.xy()).z+.05f-.12f*std::max(0.f,bite);
    const Geo world{g.mesh};
    Geo at=world.local(bob);
    at.ellipsoid({},{.06f,.06f,.07f},{0xc8281e,.4f,0,.1f},7,4);
    at.box(Up*.10f,{.02f,.02f,.12f},White);
    V3 last=g.frame.point(tip);
    const V3 from=last;
    for (int i=1;i<=4;++i) {
        const float t=float(i)/4;
        const V3 p=lerp(from,bob,t)-Up*(.9f*t*(1-t));
        Geo{g.mesh}.beam(last,p,.010f,.010f,White);
        last=p;
    }
    // A bucket for the catch.
    g.cone({-.35f,.55f,0},{-.35f,.55f,.3f},.12f,.16f,{0x2a6fa8,.5f},9);
}

void lance(Geo g,const City& city,double time,float daylight) { // Water along the hull, to and fro.
    const float aim=.20f*wave(time,7.3),up=.10f+.10f*wave(time,4.9);
    const Frame nozzle=pose({.34f,0,1.10f},aim,up);
    Geo at=g.local(nozzle);
    at.beam({-.18f,0,-.02f},{.62f,0,0},.035f,.035f,Iron);
    V3 last=nozzle.point({-.18f,0,-.02f});
    for (V3 p:{V3{-.02f,.34f,.66f},V3{-.28f,.52f,.06f},V3{-1.3f,.9f,.04f},V3{-2.2f,.2f,.04f},V3{-3.4f,.7f,.04f}}) {
        g.beam(last,p,.035f,.035f,Hose);
        last=p;
    }
    const V3 light=airLight(city,g.frame.origin+Up,daylight)*.55f;
    const V3 mouth=nozzle.point({.62f,0,0});
    const auto jet=[&](float s) {return mouth+nozzle.x*s-Up*(.045f*s*s);};
    constexpr float reach=1.95f; // To the planks.
    for (int i=0;i<4;++i) {
        const V3 a=jet(.58f*float(i)),b=jet(.58f*float(i+1));
        const float w=.010f+.007f*float(i);
        for (V3 side:{V3{0,w,0},V3{0,0,w}}) g.quad(a-side,b-side*1.6f,b+side*1.6f,a+side,torn(light,.6f,.35f));
    }
    const V3 hit=jet(reach);
    for (int i=0;i<7;++i) {
        const float age=float(std::fmod(time*1.9+.31*i,1.)),turn=Tau*float(i)*.382f;
        const V3 p=hit+V3{-.10f-.5f*age,.55f*age*std::cos(turn),.45f*age*std::sin(turn)-.7f*age*age};
        const float w=.10f+.30f*age;
        wisp(g,p,{0,w,0},{0,0,w},0xe6f0f6,lerp(.05f,.7f,daylight)*(1-age));
    }
}

void people(Geo site,const City& city,const Sea& sea,V3 observer,double time,int detail,float daylight,const People& others,People& met) {
    for (const Hand& who:hands()) {
        const Geo g=site.local(who.p,who.yaw);
        const float far=len(g.frame.origin-observer),shown=smooth(106,96,far);
        if (shown<=0) continue;
        const int lod=detail || far>40 ? 2 : far>8 ? 1 : 0;
        Geo sized=g;
        sized.frame.x*=shown; sized.frame.y*=shown; sized.frame.z*=shown;
        bool there=true;
        const Frame at=deckhand(sized,who.task,who.run,who.seat,who.seed,time,lod,others,met,there);
        if (who.prop==Hand::Trolley) trolley(sized.local(at));
        if (far>90) continue;
        if (who.prop==Hand::Rod && there) rod(sized.local(at),sea,time);
        if (who.prop==Hand::Lance && there) lance(sized.local(at),city,time,daylight);
    }
}

// ---- Boats that go slowly round the open water, inside the ferries' tracks and far from the ramps, the gates and the trap

struct Launch {Vessel vessel; int livery; V2 center,radii; double period; float lead;};
constexpr std::array<Launch,3> Launches{{
    {Vessel::Riva,0,{-330,2115},{150,40},138,.60f},
    {Vessel::Gondola,0,{-50,2115},{105,40},166,.35f},
    {Vessel::Rimehook,2,{-400,650},{110,50},163,.10f}}};

Frame course(const Launch& l,double time) {
    const V2 d=dir(float(std::fmod(time/l.period+l.lead,1.))*Tau);
    return pose({l.center+V2{l.radii.x*d.x,l.radii.y*d.y},0},heading(V2{-l.radii.x*d.y,l.radii.y*d.x}));
}

// She leaves foam where she has been, two arms and the wash of her screw.
void wake(Mesh& out,const Launch& l,const City& city,const Sea& sea,V3 focus,double time,float daylight) {
    const Hull& h=hullOf(l.vessel);
    const V3 light=airLight(city,course(l,time).origin,daylight)*.88f;
    const V2 grain{std::round(focus.x/5.3f),std::round(focus.y/5.3f)};
    const float length=h.bow+h.stern,speed=len(course(l,time+.5).origin-course(l,time-.5).origin);
    constexpr int rows=9;
    for (int lane=-1;lane<=1;++lane) for (int i=0;i<=rows;++i) {
        const float u=float(i)/rows,run=(lane ? 2.2f : 2.6f)*length*u*u; // As far as she has gone since.
        const Frame then=course(l,time-run/speed);
        const float side=float(lane)*(.92f*h.halfBeam+.17f*run),half=lane ? .14f+.022f*run : .45f*h.halfBeam+.02f*run;
        const V2 middle=then.point({lane ? .5f*h.bow : -.96f*h.stern,side,0}).xy();
        const float foam=(lane ? .5f : .6f)*std::exp(-2.2f*u)*smooth(1,.6f,u);
        const auto first=std::uint32_t(out.vertices.size());
        for (float s:{-1.f,0.f,1.f}) {
            const V2 p=middle+then.y.xy()*(s*half);
            const float far=len(p-focus.xy());
            out.vertices.push_back({{p,(far<235 ? sea.at(p).z*smooth(235,150,far) : 0.f)+.05f+.0009f*far},Up,p/5.3f-grain,torn(light,.85f,-.75f,s!=0 ? 0.f : foam)});
        }
        if (i) for (std::uint32_t k=0;k<2;++k) {
            const std::uint32_t a=first-3+k,b=a+3;
            out.indices.insert(out.indices.end(),{a,b+1,a+1,a,b,b+1});
        }
    }
}

using Models=std::array<std::array<Watercraft,2>,Launches.size()>;
const Models* models() { // Built on the side at the first call. Nothing until they are ready.
    static std::future<void> work;
    static Models made;
    static std::atomic<bool> ready{false};
    if (!work.valid()) work=std::async(std::launch::async,[] {
        for (std::size_t i=0;i<Launches.size();++i) for (int k=0;k<2;++k) made[i][std::size_t(k)]=watercraft(Launches[i].vessel,Launches[i].livery,k+1);
        ready=true;
    });
    return ready ? &made : nullptr;
}

void launches(Mesh& out,const City& city,const Sea& sea,V3 observer,double time,int detail,float daylight) {
    const Models* all=models();
    if (!all) return;
    for (std::size_t i=0;i<Launches.size();++i) {
        const Launch& l=Launches[i];
        const Hull& h=hullOf(l.vessel);
        const Frame route=course(l,time);
        const float far=len(route.origin-observer);
        if (far>1100) continue;
        Boat boat;
        boat.vessel=l.vessel;
        boat.shaft=float(std::fmod(time*9,double(Tau)));
        boat.rudder=clamp(wrapAngle(heading(course(l,time+1).x.xy())-heading(route.x.xy()))*4,-1.f,1.f);
        const Frame now=afloat(route,h.bow+h.stern,h.halfBeam,sea,time,2.1f*float(i),smooth(290,220,far));
        const Watercraft& craft=(*all)[i][far>70 || detail ? 1 : 0];
        out.append(craft.body,now);
        for (const auto& part:craft.parts) out.append(part.mesh,now.compose(partFrame(part,boat,time)));
        if (far<500) wake(out,l,city,sea,observer,time,daylight);
    }
}

// ---- Gulls, flags, lights and steam

void flying(Geo g,float flap) { // Its beak at +X. Flap lifts the wings, in radians.
    g.ellipsoid({},{.22f,.08f,.075f},{0xf2f3f1,.7f,0,.05f},7,4);
    g.box({.24f,0,-.01f},{.07f,.02f,.022f},{0xe0a02a,.5f});
    g.tri({-.18f,-.03f,0},{-.18f,.03f,0},{-.36f,.09f,.01f},White);
    g.tri({-.18f,-.03f,0},{-.36f,.09f,.01f},{-.36f,-.09f,.01f},White);
    for (float s:{-1.f,1.f}) {
        const float in=.42f*std::cos(flap),rise=.42f*std::sin(flap),out=.40f*std::cos(.5f*flap-.25f),drop=.40f*std::sin(.5f*flap-.25f);
        const V3 a{.10f,s*.05f,.03f},b{-.09f,s*.05f,.03f},c{.13f,s*(.05f+in),.03f+rise},d{-.06f,s*(.05f+in),.03f+rise};
        const V3 e{-.06f,s*(.05f+in+out),.03f+rise+drop};
        const Mat grey{0x8f99a0,.7f,0,.03f},dark{0x2b3036,.7f};
        if (s>0) {g.quad(b,a,c,d,grey); g.tri(d,c,e,dark);}
        else {g.quad(a,b,d,c,grey); g.tri(c,d,e,dark);}
    }
}

void gulls(Geo site,V3 observer,double time) {
    // From its perch each one takes a round over the basin now and then, and lands where it sat.
    struct Perch {V3 p; V2 out; double every;};
    constexpr std::array<Perch,4> perches{{{{-.36f,481.4f,Shelf+1.13f},{1,0},61},{{24,490.15f,3},{0,-1},83},{{61.5f,490.15f,3},{0,-1},71},{{99.2f,519.6f,Float+4.75f},{0,-1},97}}};
    if (len2(observer.xy()-berth().xy())>330.f*330.f) return;
    for (const Perch& perch:perches) {
        constexpr float round=15,radius=14;
        const float t=float(std::fmod(time+7*perch.p.x,perch.every));
        const float yaw=heading(V2{perch.out.y,-perch.out.x});
        if (t>=round) {
            gull(site.local(perch.p,yaw+.5f*wave(time,perch.every)));
            continue;
        }
        const auto at=[&](float s) {
            const float a=Tau*(s/round-.55f*std::sin(Tau*s/round)/Tau);
            const V2 side{perch.out.y,-perch.out.x};
            return perch.p+V3{perch.out*(radius*(1-std::cos(a)))+side*(radius*std::sin(a)),3*(1-std::cos(a))+.16f};
        };
        const V3 way=at(std::min(t+.05f,round))-at(std::max(0.f,t-.05f));
        const float beat=smooth(9.5f,4,t)+smooth(12.5f,14,t);
        flying(site.local(at(t),heading(way.xy()),std::atan2(way.z,len(way.xy())+.01f)*.6f,.35f*smooth(0,3,t)*smooth(round,round-3,t)),.12f+.62f*beat*wave(time,.38));
    }
    for (int i=0;i<3;++i) { // These stay up south of the piers.
        const float a=float(std::fmod(time/(19.+3*i)+.37*i,1.))*Tau,r=13+4.f*float(i);
        const V2 d=dir(a);
        const float beat=smooth(.2f,.7f,wave(time,7.+i,float(i)));
        flying(site.local({V2{78,574}+d*r,16+3.5f*float(i)+wave(time,11.+i)},a+.5f*Pi,0,.38f),.14f+.5f*beat*wave(time,.44));
    }
}

// Streams along +X from its hoist, which stands on Z.
void flag(Geo g,V2 size,Mat cloth,Mat band,double time,float shift) {
    constexpr int parts=6;
    const auto at=[&](int i,float z) {
        const float s=float(i)/parts;
        return V3{size.x*s*.96f,.16f*size.x*s*wave(time,.9,shift-5.4f*s),z-.10f*size.x*s*s+.03f*size.x*s*wave(time,1.3,shift-4*s)};
    };
    for (int i=0;i<parts;++i) {
        const float third=size.y/3;
        for (int k=0;k<3;++k) g.quad(at(i,third*float(k)),at(i+1,third*float(k)),at(i+1,third*float(k+1)),at(i,third*float(k+1)),k==1 ? band : cloth);
    }
}

void trifles(Geo site,V3 observer,double time,int detail,float daylight) {
    const float far=len(observer.xy()-berth().xy());
    // The lights of the entrance and the one on the harbour master's mast.
    if (std::fmod(time,3.)<.8) {
        site.tube({102.6f,North,Pier+6.12f},{102.6f,North,Pier+7.08f},.5f,lit(0xff3828,10),8);
        site.tube({102.6f,South,Pier+6.12f},{102.6f,South,Pier+7.08f},.5f,lit(0x3df09a,10),8);
    }
    if (std::fmod(time+1,2.)<.35) site.box({-22.4f,414.6f,Shelf+12.5f},{.3f,.3f,.3f},lit(0xff3828,12));
    if (far>600) return;
    Geo office=site.local({-24,416,Shelf});
    office.local({-1.4f,1,7.9f},float(std::fmod(time*1.9,double(Tau)))).box({},{.24f,2.4f,.2f},White);
    steamColumn(Geo{site.mesh},site.frame.point({Flue,Shelf+11.6f}),observer,1.7*time,.32f,5.5f,detail ? 5 : 9,.16f,daylight);
    if (far>260) return;
    constexpr float wind=-1.25f; // As the rain drifts.
    flag(office.local({1.6f,-1.4f,11.2f},wind),{2,1.1f},{0x1d3550,.8f,0,.05f},{0xeceeea,.8f,0,.05f},time,0);
    constexpr std::array<RGB,6> paint{0xb5281f,0xf0b02c,0x24507a,0xeceeea,0x1b7a4c,0xe8701f};
    for (int i=0;i<6;++i) for (int side=0;side<2;++side) {
        const Mat m{paint[std::size_t(i+3*side)%6],.8f,0,.05f};
        flag(office.local({1.6f,side ? -.2f : -2.6f,10.6f-.52f*float(i)},wind+.25f),{.62f,.42f},m,m,time,.9f*float(i)+float(side));
    }
}

} // namespace

void dockMotion(Mesh& out,const City& city,const Sea& sea,V3 observer,double time,int detail,float daylight,const People& others,People& met) {
    launches(out,city,sea,observer,time,detail,daylight);
    if (len2(observer.xy()-berth().xy())>1100.f*1100.f) return;
    const Geo site=Geo{out}.local(Site);
    moorings(out,sea,observer,time,detail);
    people(site,city,sea,observer,time,detail,daylight,others,met);
    if (!detail) gulls(site,observer,time);
    trifles(site,observer,time,detail,daylight);
}

void launchSolids(V3 near,double time,std::vector<std::pair<Footprint,V3>>& out) {
    for (const Launch& l:Launches) {
        const Frame route=course(l,time);
        if (len2(route.origin-near)>150*150) continue;
        const Hull& h=hullOf(l.vessel);
        const float length=h.bow+h.stern,top=1.5f+std::min(h.height,.42f*length);
        const V3 velocity=(course(l,time+.05).origin-course(l,time-.05).origin)/.1f;
        // The bow narrows, so two boxes follow the outline.
        out.push_back({{route.point({.5f*(.45f*h.bow-h.stern),0,-1.5f}),{h.stern+.45f*h.bow,2*h.halfBeam},heading(route.x.xy()),top},velocity});
        out.push_back({{route.point({.7f*h.bow,0,-1.5f}),{.5f*h.bow,1.1f*h.halfBeam},heading(route.x.xy()),top},velocity});
    }
}

} // namespace night::dock

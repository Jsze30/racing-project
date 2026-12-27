#include "NSBayCourse.h"
#include "NSBoat.h"
#include "NSSea.h"

namespace night::bay {
namespace {

constexpr Mat Red{0xb5281f,.38f,.05f,.05f},Green{0x1b7a4c,.38f,.05f,.05f},Ivory{0xe6e8e4,.42f,.05f,.06f};
constexpr Mat Galvanized{0x8d9aa2,.42f,.58f,0,Surface::Metal};
constexpr Mat Float{0x232c33,.7f};
constexpr RGB RedLamp=0xff3828,GreenLamp=0x3df09a,Amber=0xffb040;

bool owns(const Cell& cell,V2 p) {return cellCoord(p.x)==cell.x && cellCoord(p.y)==cell.y;}

// Metres up the ramp. A third of it bends up from the water, the rest is straight.
float grade(const Ramp& r) {return (r.height+Sunk)/(r.length-.5f*.36f*r.length);}
float rise(const Ramp& r,float s) {
    const float lead=.36f*r.length;
    return -Sunk+grade(r)*(s<lead ? .5f*s*s/lead : s-.5f*lead);
}

constexpr std::array<V2,4> Channelmarks{{{-716,1210},{-444,1210},{-716,1620},{-444,1620}}}; // Drawn by cityMotion.

void slab(Geo g,const Ramp& r,int detail) {
    const float half=.5f*r.width,side=half+.75f,low=.42f*r.length;
    if (g.mesh.layout) {
        // The running surface belongs to rampAt. These keep a hull from driving in below it.
        for (float s:{-1.f,1.f}) g.fixture({r.length-low,1.1f},1.75f,{.5f*(r.length+low),s*side,-1});
        g.fixture({.5f,r.width},rise(r,r.length)+.4f,{r.length-.5f,0,-1});
        return;
    }
    const int parts=detail==2 ? 3 : detail ? 6 : 12;
    const Mat deck{0x2f3b44,.55f,.1f},stripe{0xf0a52a,.45f,0,.25f};
    for (int i=0;i<parts;++i) {
        const float a=r.length*float(i)/float(parts),b=r.length*float(i+1)/float(parts),za=rise(r,a),zb=rise(r,b);
        g.quad({a,-half,za},{b,-half,zb},{b,half,zb},{a,half,za},i%2 ? deck : Mat{0x3a4852,.55f,.1f});
        if (b>.62f*r.length) g.quad({b,-half,zb-.14f},{a,-half,za-.14f},{a,half,za-.14f},{b,half,zb-.14f},Galvanized);
        // Bright edges, which show the climb from far away.
        for (float s:{-1.f,1.f}) {
            const float in=s*(half-.45f),out=s*half;
            const float l=std::min(in,out),h=std::max(in,out);
            const float up=detail==2 ? .05f : .02f;
            g.quad({a,l,za+up},{b,l,zb+up},{b,h,zb+up},{a,h,za+up},stripe);
            V3 p{a,out,za-.5f},q{b,out,zb-.5f};
            if (s>0) std::swap(p,q);
            g.quad(p,q,q+Up*.5f,p+Up*.5f,stripe);
        }
    }
    // Chevrons point up the middle and glow at night.
    for (int k=0;k<(detail==2 ? 2 : 3);++k) {
        const float tip=r.length*(.52f+.17f*float(k)),arm=.26f*r.width,back=.11f*r.length,wide=.05f*r.length;
        const float lift=detail==2 ? .07f : .03f;
        for (float s:{-1.f,1.f}) {
            const auto at=[&](float x,float y) {return V3{x,y,rise(r,x)+lift};};
            const V3 a=at(tip-back,s*arm),b=at(tip-back+wide,s*arm),c=at(tip+wide,0),d=at(tip,0);
            if (s<0) g.quad(a,b,c,d,lit(0xffffff,1.5f));
            else g.quad(d,c,b,a,lit(0xffffff,1.5f));
        }
    }
    const float lip=rise(r,r.length);
    // The back under the lip, and the floats on both sides that carry it.
    g.quad({r.length-.3f,-half,-.6f},{r.length-.3f,half,-.6f},{r.length,half,lip-.12f},{r.length,-half,lip-.12f},Float);
    g.quad({r.length+.03f,-half,lip-.34f},{r.length+.03f,half,lip-.34f},{r.length+.03f,half,lip-.04f},{r.length+.03f,-half,lip-.04f},lit(RedLamp,2.2f));
    for (float s:{-1.f,1.f}) {
        const float x=.5f*(r.length+low),run=r.length-low;
        if (detail<2) {
            g.tube({low-.6f,s*side,.12f},{r.length+.3f,s*side,.12f},.58f,Float,detail ? 6 : 12);
            for (int i=0;i<4;++i) {
                const float at=low+run*(.1f+.27f*float(i));
                g.tube({at-.12f,s*side,.12f},{at+.12f,s*side,.12f},.62f,stripe,detail ? 6 : 12);
                g.beam({at,s*side,.4f},{at,s*(half-.05f),std::max(.45f,rise(r,at)-.1f)},.16f,.16f,Galvanized);
            }
        } else g.box({x,s*side,.12f},{run,1.1f,1.1f},Float);
        // Posts at the foot tell from afar where it begins, those at the lip where it ends.
        for (float at:{.05f*r.length,r.length-.2f}) {
            const float foot=at<1 ? .0f : rise(r,at)-.3f,head=std::max(foot,.2f)+1.7f;
            const float y=s*(half+.18f);
            if (at<.5f*r.length) g.tube({at,y,-.8f},{at,y,head},.13f,Ivory,detail ? 4 : 8);
            else g.tube({at,y,foot},{at,y,head},.09f,Ivory,detail ? 4 : 8);
            g.box({at,y,head+.18f},{.34f,.34f,.36f},lit(at<.5f*r.length ? 0x62dcff : RedLamp,5));
        }
    }
    if (detail) return;
    // Cross bars and the ladder at the back.
    for (float at=.64f*r.length;at<r.length;at+=2.4f) g.beam({at,-half,rise(r,at)-.26f},{at,half,rise(r,at)-.26f},.16f,.22f,Galvanized);
    for (float z=-.4f;z<lip-.4f;z+=.35f) g.box({r.length+.12f,.3f*r.width,z},{.05f,.5f,.05f},Galvanized);
    for (float y:{-.27f,.27f}) g.beam({r.length+.12f,.3f*r.width+y,-.6f},{r.length+.12f,.3f*r.width+y,lip-.1f},.05f,.05f,Galvanized);
}

// A pile with a lit board, on either side of a way under a bridge.
void mark(Geo g,bool red,int detail) {
    if (g.fixture({1,1},6.4f,{0,0,-1})) return;
    const Mat paint=red ? Red : Green;
    const RGB lamp=red ? RedLamp : GreenLamp;
    g.tube({0,0,-1.2f},{0,0,5},.38f,Galvanized,detail==2 ? 4 : detail ? 6 : 12);
    g.tube({0,0,3},{0,0,4.6f},.44f,paint,detail==2 ? 4 : detail ? 6 : 12);
    g.box({0,0,5.3f},{.5f,.5f,.5f},lit(lamp,7));
    if (detail==2) return;
    for (float s:{-1.f,1.f}) {
        // Square boards to port, pointed ones to starboard, as on every chart.
        const V3 c{s*.5f,0,3.8f};
        const V3 y{0,s*.75f,0};
        g.quad(c-y-Up*.7f,c+y-Up*.7f,c+y+Up*.7f,c-y+Up*.7f,lit(lamp,.7f));
        g.quad(c+V3{s*.02f,0,0}-y*.55f-Up*.45f,c+V3{s*.02f,0,0}+y*.55f-Up*.45f,c+V3{s*.02f,0,0}+y*.55f+Up*.45f,c+V3{s*.02f,0,0}-y*.55f+Up*.45f,Ivory);
    }
    if (detail) return;
    for (float z:{.3f,1.2f}) g.torus({0,0,z},Up,.5f,.12f,rubber(),12,6);
    g.tube({0,0,-.4f},{0,0,.25f},.41f,{0x2e4038,.6f},12,false);
}

// A lattice tower on a float. Its boards face north and south, where the boats come from.
void beacon(Geo g,std::string_view word,int detail) {
    if (g.fixture({3,3},1.9f,{0,0,-1})) {
        g.fixture({1.2f,1.2f},10.4f,{0,0,-1});
        return;
    }
    g.cone({0,0,-.8f},{0,0,.9f},1.6f,1.35f,Float,detail==2 ? 5 : 10);
    if (detail==2) g.box({0,0,4.6f},{.7f,.7f,7.4f},Ivory);
    else {
        const auto leg=[](int i,float z) {const float w=lerp(.95f,.4f,(z-.9f)/7);return V3{(i&1 ? w : -w),(i&2 ? w : -w),z};};
        for (int i:{0,1,3,2}) g.beam(leg(i,.9f),leg(i,7.9f),.12f,.12f,Ivory);
        constexpr std::array<int,5> around{0,1,3,2,0};
        for (int k=0;k<(detail ? 2 : 5);++k) for (int i=0;i<4;++i) {
            const float a=.9f+7*float(k)/(detail ? 2.f : 5.f),b=.9f+7*float(k+1)/(detail ? 2.f : 5.f);
            g.beam(leg(around[std::size_t(i)],a),leg(around[std::size_t(i+1)],b),.07f,.07f,Ivory);
            g.beam(leg(around[std::size_t(i)],b),leg(around[std::size_t(i+1)],b),.07f,.07f,Ivory);
        }
    }
    g.box({0,0,8.1f},{1.2f,1.2f,.3f},Float);
    g.box({0,0,8.75f},{.8f,.8f,1},lit(Amber,6));
    if (detail<2) for (float s:{-1.f,1.f}) {
        Geo face=g.local({0,s*.98f,3.6f},s*.5f*Pi);
        face.box({},{.1f,5.4f,1.9f},Float);
        face.text({.08f,0,.02f},{0,-1,0},Up,word,1.3f,lit(Amber,3),.62f);
    }
}

void drawBuoy(Geo g,bool red,bool shining,int detail) {
    const Mat paint=red ? Red : Green;
    const RGB lamp=red ? RedLamp : GreenLamp;
    const int sides=detail==0 ? 14 : detail==1 ? 8 : 5;
    g.cone({0,0,-.5f},{0,0,.55f},1.02f,1.12f,Float,sides);
    g.cone({0,0,.55f},{0,0,.8f},1.12f,.72f,paint,sides,detail<2);
    // Pointed to starboard, flat to port.
    if (red) g.cone({0,0,.78f},{0,0,2.75f},.66f,.16f,paint,sides);
    else g.tube({0,0,.78f},{0,0,2.6f},.42f,paint,sides);
    if (detail<2) g.tube({0,0,1.5f},{0,0,1.82f},red ? .5f : .44f,Ivory,sides,false);
    g.box({0,0,2.98f},{.34f,.34f,.42f},lit(lamp,shining ? 8.f : 1.1f));
    if (detail) return;
    for (int i=0;i<4;++i) {
        const V2 d=dir((float(i)+.5f)*.5f*Pi);
        g.beam({d*.86f,.6f},{d*.3f,2.72f},.05f,.05f,Galvanized);
    }
    g.torus({0,0,.32f},Up,1.1f,.09f,rubber(),14,5);
    g.torus({.95f,0,.72f},{0,1,0},.13f,.03f,Galvanized,8,4);
}

} // namespace

float rampAt(V2 p,V2* slope) {
    for (const Ramp& r:Ramps) {
        const V2 axis=dir(r.yaw),d=p-r.toe;
        const float s=dot(d,axis);
        if (s<0 || s>r.length || std::abs(cross(axis,d))>.5f*r.width) continue;
        if (slope) *slope=axis*(grade(r)*std::min(1.f,s/(.36f*r.length)));
        return rise(r,s);
    }
    return -1.e4f;
}

float overRamp(V2 p) {
    float top=-1.e4f;
    for (const Ramp& r:Ramps) {
        const V2 axis=dir(r.yaw),d=p-r.toe;
        const float s=dot(d,axis);
        if (s>0 && s<r.length+30 && std::abs(cross(axis,d))<.5f*r.width+1.5f)
            top=std::max(top,rise(r,std::min(s,r.length))-.3f*std::max(0.f,s-r.length));
    }
    return top;
}

void bayGeometry(Tile& out,const Cell& cell,int detail) {
    Geo g{out.mesh};
    const auto part=[&](V2 p,float yaw,auto body) {if (owns(cell,p)) body(g.local(V3{p,0},yaw));};
    for (const Ramp& r:Ramps) part(r.toe,r.yaw,[&](Geo at) {
        slab(at,r,detail);
        if (detail==0 && !out.mesh.layout) out.lights.push_back({at.frame.point({.35f*r.length,0,rise(r,r.length)+6}),0xe4eeff,24,7000,-Up,66});
    });
    for (const Channel& c:Channels) for (float end:{-1.f,1.f}) for (float side:{-1.f,1.f})
        part(c.p+rotate({end*c.reach,side*c.half},c.yaw),c.yaw,[&](Geo at) {mark(at,side>0,detail);});
    for (V2 p:SpeedTrap) part(p,0,[&](Geo at) {beacon(at,"SPEED",detail);});
    // Beside the first gate from either end, clear of the line one takes.
    for (V2 p:{Slalom.front().p-V2{17,0},Slalom.back().p+V2{15,0}}) part(p,0,[&](Geo at) {beacon(at,"SLALOM",detail);});
    for (V2 p:{V2{-572,1758},V2{-515,519}}) part(p,p.x<-560 ? 0 : .5f*Pi,[&](Geo at) {beacon(at,"RAMPS",detail);});
    if (!out.mesh.layout) return;
    for (V2 p:Channelmarks) part(p,0,[&](Geo at) {at.fixture({2.2f,2.2f},4.2f,{0,0,-1});});
}

void bayMotion(Mesh& out,const Sea& sea,const Boat& boat,V3 observer,double time,int detail) {
    Geo g{out};
    for (std::size_t i=0;i<Buoys.size();++i) {
        const Buoy& b=Buoys[i];
        const float away=len(b.p-observer.xy());
        if (away>1100) continue;
        const auto turn=[&](double period) {return float(std::fmod(time+b.beat,period)/period)*Tau;};
        V2 p=b.p,lean{.06f*std::sin(turn(3.3)),.05f*std::cos(turn(4.3))};
        for (const Nudge& k:boat.nudges) if (k.buoy==int(i)) {p+=k.shift;lean+=k.lean;}
        const Swell water=sea.at(p);
        lean-=water.slope*.7f;
        Frame at=pose({p,water.z},b.beat);
        turnBody(at,cross(Up,V3{lean,0}));
        drawBuoy(g.local(at),b.red,std::fmod(time+b.beat,2.6)<.7,std::min(2,detail+(away>260 ? 2 : away>70 ? 1 : 0)));
    }
}

} // namespace night::bay

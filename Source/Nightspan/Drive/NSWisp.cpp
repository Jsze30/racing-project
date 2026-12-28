#include "NSAirwork.h"

namespace night {
namespace {
using namespace airwork;

// The smallest class of the bay races: a needle in a closed diamond of wings. The front pair sweeps back, the rear pair
// sweeps forward, and end plates join their tips, so each braces the other and neither needs a thick root.
constexpr float Axis=.94f,TipY=3.44f;
constexpr Mat Seat{0x1d2126,.84f}, Weave{0x15181c,.4f,.3f}, Bay{0x20262b,.7f};

struct Scheme {RGB second,line,ion; std::string_view number,house;};
constexpr std::array<Scheme,LiveryCount> Schemes{{
    {0x17191d,0xf4f0e2,0x6ee7ff,"7","WISP WORKS"},
    {0xc4262e,0x1c3f94,0x6ee7ff,"23","SALTGLASS RACING"},
    {0xc79a3c,0xc79a3c,0xffb35e,"88","VESPER"},
    {0xf2efe6,0x17191d,0x9fe8ff,"11","RIMEHOOK"},
    {0xe8702a,0x14304a,0x8effd8,"20","HELIX AERO"}
}};

Ring needle(float x) {
    return {section(x,{{-3.3f,.215f},{-2.4f,.33f},{-1,.42f},{.5f,.425f},{1.6f,.34f},{2.8f,.19f},{3.7f,.075f},{4.08f,.028f},{4.2f,.004f}}),
            section(x,{{-3.3f,1.155f},{-2.2f,1.29f},{-.9f,1.34f},{.5f,1.24f},{1.6f,1.12f},{2.8f,1.02f},{3.7f,.945f},{4.08f,.91f},{4.2f,.892f}}),
            section(x,{{-3.3f,Axis},{-1,.90f},{1.6f,.87f},{4.2f,.888f}}),
            section(x,{{-3.3f,.725f},{-2,.58f},{-.4f,.47f},{1,.50f},{2.4f,.65f},{3.7f,.83f},{4.08f,.866f},{4.2f,.884f}}),
            section(x,{{-3.3f,2},{-1,2.3f},{1.6f,2.2f},{4.2f,2}})};
}
float sill(float x) {return section(x,{{-.95f,.01f},{-.7f,.16f},{-.2f,.29f},{.6f,.31f},{1.25f,.24f},{1.62f,.10f},{1.72f,.01f}});}
float roof(float x) {return section(x,{{-.95f,1.34f},{-.55f,1.52f},{-.05f,1.635f},{.35f,1.63f},{.9f,1.47f},{1.4f,1.235f},{1.72f,1.11f}});}

V3 front(float y,float v,float side) {
    const float t=(y-.14f)/(TipY-.14f);
    return airfoil({lerp(2.62f,.34f,t),y,lerp(.80f,.70f,t)},lerp(.80f,.44f,t),lerp(.075f,.042f,t),unit(V2{1,-.03f}),v,side,.56f);
}
V3 rear(float y,float v,float side) {
    const float t=(y-.14f)/(TipY-.14f);
    return airfoil({lerp(-1.62f,.02f,t),y,lerp(1.12f,1.24f,t)},lerp(1.05f,.46f,t),lerp(.085f,.042f,t),unit(V2{1,.036f}),v,side,.56f);
}
V3 plate(float z,float v,float side) { // Joins the tips and carries the number.
    const float lead=section(z,{{.52f,-.02f},{.70f,.40f},{1,.34f},{1.24f,.12f},{1.52f,-.42f},{1.6f,-.62f}});
    const float back=section(z,{{.52f,-.44f},{.70f,-.62f},{1.24f,-.86f},{1.52f,-1.0f},{1.6f,-.98f}});
    return airfoil({lead,TipY+.02f+.05f*(z-1),z},lead-back,.05f,unit(V2{.05f,1}),v,side);
}
V3 dorsal(float z,float v,float side) {
    const float lead=section(z,{{1.1f,-1.55f},{1.35f,-1.95f},{1.6f,-2.34f},{2.1f,-2.86f},{2.2f,-3.02f}});
    const float back=section(z,{{1.1f,-3.2f},{1.6f,-3.28f},{2.1f,-3.38f},{2.2f,-3.36f}});
    return airfoil({lead,0,z},lead-back,.055f*(lead-back)+.012f,{0,1},v,side);
}

// Side pods breathe for the ion drive and hold the wheels.
V3 pod(float x,float a) {
    const float half=section(x,{{-2.3f,.03f},{-1.6f,.14f},{-.6f,.20f},{.4f,.20f},{.95f,.155f}});
    const float high=section(x,{{-2.3f,.05f},{-1.6f,.17f},{-.6f,.225f},{.4f,.225f},{.95f,.20f}});
    const V2 d=dir(Pi*a);
    const auto fold=[](float t){return std::copysign(std::pow(std::abs(t),.62f),t);};
    return {x,section(x,{{-2.3f,.22f},{-1.4f,.36f},{-.7f,.44f}})+half*fold(d.y),.66f+high*fold(d.x)+.05f*smooth(-.6f,-2.3f,x)};
}

void body(Geo g,Geo f,Mat paint,const Scheme& s,int livery,int detail) {
    const auto p=loft(needle);
    const Mat second=enamel(s.second),line=enamel(s.line);
    constexpr std::array<float,16> cuts{-3.3f,-3.16f,-3.08f,-2.0f,-.95f,-.6f,0,.8f,1.3f,1.72f,2.52f,2.6f,3.2f,3.9f,4.08f,4.2f};
    const auto level=[&](int j,float x) {
        const float open=sill(x),edge=x>-.95f && x<1.72f ? open : 0.f;
        const float low=section(x,{{-3.3f,.66f},{-1,.60f},{1.4f,.56f},{4.2f,.42f}});
        const float band=livery==1 ? .10f : livery==3 ? .14f : .045f;
        switch (j) {
            case 0: return 0.f;
            case 1: return edge;
            case 2: return std::max(edge+.02f,low-band);
            case 3: return low;
            case 4: return 1-(x>1.55f && x<2.55f ? .085f/std::max(.1f,needle(x).half)/Pi : 0.f);
            default: return 1.f;
        }
    };
    const Mat ion=lit(s.ion,2.2f);
    constexpr std::array<float,8> far{-3.3f,-3.16f,-3.08f,-.95f,.4f,1.72f,3.9f,4.2f};
    constexpr std::array<int,7> stand{0,1,2,4,8,11,14};
    plates(g,p,detail<2 ? std::span<const float>{cuts} : std::span<const float>{far},5,level,detail==0 ? .11f : detail==1 ? .4f : 5,detail==0 ? 40 : detail==1 ? 16 : 6,[&](int i,int j)->const Mat* {
        if (detail==2) i=stand[std::size_t(i)];
        if (j==0) return i>=4 && i<=8 ? nullptr : &paint;
        if (j==4 && i==9 && detail<2) return nullptr;
        if (i==1) return &ion;
        if (i==0) return &Weave;
        if (i>=13) return &second;
        return j<2 ? &paint : j==2 ? &line : &second;
    });
    bubble(g,p,sill,roof,-.95f,1.72f,{-.32f},detail ? glass(0x20333c,.5f) : clear(92),second,detail);
    if (!detail) tub(g,p,sill,-.95f,1.72f,.72f,Seat,Weave,30);
    // Drive: a carbon shroud, the glowing emitter ring and its grid in the middle.
    const int sides=detail==0 ? 36 : detail==1 ? 16 : 8;
    Geo d=f.local(V3{-3.3f,0,Axis});
    lathe(d,Weave,1,sides,[](float u){return V2{-.0f-.015f*std::sin(Pi*u),lerp(.185f,.215f,u)};});
    lathe(d,Weave,2,sides,[](float u){return V2{.35f*u,.185f-.02f*u};},true);
    lathe(d,ion,1,sides,[](float u){return V2{.10f+.05f*u,.178f-.004f*u};},true);
    lathe(d,Weave,1,sides,[](float u){return V2{.35f,.166f*(1-u)+.001f};},true);
    if (detail<2) {
        lathe(d,Alloy,detail ? 3 : 8,detail ? 8 : 20,[](float u){return V2{.35f-.40f*u,.062f*std::sqrt(sat(1.02f-u*u))+.001f};},true);
        for (int i=0;i<8;++i) {const V2 q=dir(Tau*i/8); d.beam({.22f,.05f*q.x,.05f*q.y},{.22f,.172f*q.x,.172f*q.y},.06f,.008f,i%2 ? ion : Alloy);}
    }
    if (detail==2) return;
    well(g,{1.72f,0,p(2.3f,1).z},{2.52f,.082f,.88f},Bay,1);
    if (detail) return;
    for (float x : {-2.55f,-1.45f,2.05f,3.1f}) seam(g,p,false,{x,x<1.7f ? .02f : .01f},{x,.97f},.008f,Ink,.005f);
    hatch(g,p,false,{-2.35f,.16f},{-1.75f,.34f},.008f);
    for (int i=0;i<5;++i) slab(g,Weave,p,false,{-2.9f+.07f*i,.12f},{-2.86f+.07f*i,.30f},1,4,.012f);
    for (int i=0;i<6;++i) pane(g,p,false,{-2.30f+.1f*i,.175f},{.008f,.008f},Alloy,6,.007f);
    f.tube({4.18f,0,.888f},{4.62f,0,.888f},.006f,Alloy,6); // Pitot.
    seam(g,p,false,{1.8f,.0f},{3.8f,.0f},.05f,line,.005f);
}

void pods(Geo g,Mat paint,const Scheme& s,int detail) {
    const Mat second=enamel(s.second);
    constexpr std::array<float,5> cuts{-2.3f,-.72f,.16f,.86f,.95f};
    const auto line=[](int j,float){return j==0 ? 0.f : j==1 ? .36f : j==2 ? .745f : 1.f;};
    plates(g,pod,cuts,3,line,detail==0 ? .12f : detail==1 ? .5f : 2,detail==0 ? 24 : detail==1 ? 10 : 5,[&](int i,int j)->const Mat* {
        if (i==1 && j==2 && detail<2) return nullptr;
        return i==3 ? &Weave : j==0 ? &paint : j==1 ? &second : &Weave;
    });
    if (detail<2) well(g,{-.72f,.31f,.44f},{.16f,.55f,.84f},Bay,1);
    // Intake: a rolled lip, a throat that glows faintly and three vanes.
    const int n=detail==0 ? 24 : detail==1 ? 10 : 5;
    const auto ring=[](float in,float back,float v) {
        const V3 p=pod(.95f,2*v<=1 ? 2*v : 2-2*v),c{.95f,.44f,.66f};
        V3 q=lerp(p,c,in); if (v>.5f) q.y=.88f-q.y;
        return q-V3{back,0,0};
    };
    skin(g,Weave,2,n,[&](float u,float v){return ring(.18f*u,-.02f*std::sin(Pi*u),v);});
    skin(g,Dark,2,n,[&](float u,float v){return ring(.18f+.1f*u,.5f*u,v);});
    skin(g,Dark,1,n,[&](float u,float v){return ring(lerp(.28f,.99f,u),.5f,v);});
    if (detail) return;
    for (int i=0;i<3;++i) g.box({.86f,.44f,.57f+.09f*i},{.16f,.26f,.010f},Alloy);
    g.box({.50f,.44f,.66f},{.02f,.22f,.03f},lit(s.ion,1.4f));
    seam(g,pod,false,{-1.2f,.02f},{-1.2f,.98f},.008f,Ink,.005f);
    hatch(g,pod,false,{-1.9f,.36f},{-1.35f,.60f},.008f);
}

void wings(Aircraft& plane,Geo g,Geo f,Mat paint,const Scheme& s,int livery,int detail) {
    const Mat second=enamel(s.second),line=enamel(s.line);
    const Mat fore=livery==4 || livery==1 ? second : paint,aft=livery==3 ? second : paint;
    if (detail==2) {
        panelled(g,front,.14f,2.5f,1.f,1,2,fore,second); panelled(g,front,2.5f,TipY,1.f,1,2,line,second);
        panelled(g,rear,.14f,3.02f,1.f,1,2,aft,second); panelled(g,rear,3.02f,TipY,1.f,1,2,line,second);
        panelled(g,plate,.52f,1.6f,1.f,3,2,second,second); panelled(f,dorsal,1.1f,2.02f,1.f,2,2,paint,paint); panelled(f,dorsal,2.02f,2.2f,1.f,1,2,second,second);
        return;
    }
    const int chord=detail ? 5 : 12,n=detail ? 2 : 8,flap=detail ? 2 : 5;
    panelled(g,front,.14f,.62f,1.f,1,chord,fore,second);
    panelled(g,front,.62f,2.5f,.70f,n,chord,fore,second);
    panelled(g,front,2.5f,TipY,1.f,n/2,chord,line,second);
    control(plane,front,.62f,2.5f,.70f,{.elevator=-.28f,.flap=-.5f},n,flap,fore,second); mirrorPart(plane);
    panelled(g,rear,.14f,.52f,1.f,1,chord,aft,second);
    panelled(g,rear,.52f,1.72f,.70f,n,chord,aft,second);
    panelled(g,rear,1.72f,3.02f,.68f,n,chord,aft,second);
    panelled(g,rear,3.02f,TipY,1.f,n/2,chord,line,second);
    control(plane,rear,.52f,1.72f,.70f,{.elevator=.38f,.flap=-.25f},n,flap,aft,second); mirrorPart(plane);
    control(plane,rear,1.72f,3.02f,.68f,{.aileron=.42f},n,flap,line,second); mirrorPart(plane);
    panelled(g,plate,.52f,1.6f,1.f,detail ? 5 : 18,chord,second,second);
    wingtip(g,plate,1.6f,{0,0,.012f},detail ? 4 : 10,second);
    wingtip(g,plate,.52f,{0,0,-.012f},detail ? 4 : 10,second);
    const auto post=[](float z){const float a=dorsal(z,0,0).x,b=dorsal(z,1,0).x; return (a+2.98f+.12f*(z-1.6f))/(a-b);};
    panelled(f,dorsal,1.1f,1.42f,1.f,detail ? 2 : 5,chord,paint,paint);
    panelled(f,dorsal,1.42f,2.02f,post,detail ? 3 : 9,chord,paint,paint);
    panelled(f,dorsal,2.02f,2.2f,1.f,detail ? 2 : 6,chord,second,second);
    wingtip(f,dorsal,2.2f,{0,0,.01f},detail ? 4 : 10,second);
    control(plane,dorsal,1.42f,2.02f,post,{.rudder=.42f},detail ? 3 : 8,flap,second,second);
    if (detail) return;
    // A glowing emitter along the inside of each rear wing, spars, wicks and the bullet at each joint.
    const auto top=[](float y,float v){return rear(y,v,1);};
    const auto low=[](float y,float v){return front(y,v,1);};
    seam(g,top,false,{.6f,chordwise(.10f)},{3.0f,chordwise(.10f)},.022f,lit(s.ion,1.8f),.004f);
    for (float c : {.34f,.60f}) {seam(g,top,false,{.5f,chordwise(c)},{3.2f,chordwise(c)},.006f,Ink,.004f); seam(g,low,false,{.5f,chordwise(c)},{3.2f,chordwise(c)},.006f,Ink,.004f);}
    for (float y : {1.1f,2.2f}) {seam(g,top,false,{y,.12f},{y,.60f},.006f,Ink,.004f); seam(g,low,false,{y,.12f},{y,.60f},.006f,Ink,.004f);}
    for (float z : {.70f,1.243f}) g.ellipsoid({z<1 ? .10f : -.18f,TipY-.005f,z},{.36f,.045f,.036f},second,16,8);
    for (float y : {2.7f,3.0f}) {const V3 p=rear(y,1,1); g.tube(p,p-V3{.13f,0,0},.0035f,rubber(),5);}
}
} // namespace

void wisp(Aircraft& plane,Mat paint,int livery,int detail) {
    const Scheme& s=Schemes[std::size_t(livery)];
    Geo f{plane.body};
    Mesh half;
    Geo g{half};
    body(g,f,paint,s,livery,detail);
    pods(g,paint,s,detail);
    wings(plane,g,f,paint,s,livery,detail);
    mirrorBody(f,half);
    for (float side : {-1.f,1.f}) f.ellipsoid({.30f,side*(TipY+.055f),1.02f},{.07f,.022f,.03f},glass(side>0 ? 0x148367 : 0xb32c26,.36f),detail ? 6 : 14,detail ? 4 : 8);
    if (detail==2) return;
    // Doors of the three bays.
    const auto p=loft(needle);
    const float z0=p(1.73f,1).z,z1=p(2.51f,1).z;
    shutter(plane,{1.73f,.082f,z0+.004f},{.78f,0,z1-z0},{0,-.080f,0},1.5f,Weave,Bay,.012f); mirrorPart(plane);
    shutter(plane,{-.71f,.55f,.446f},{.86f,0,0},{0,-.23f,0},1.45f,Weave,Bay,.012f); mirrorPart(plane);
    // Numbers on the end plates, the nose and the wings.
    const Mat disc{0xf4f1e8,.4f},ink{0x14171b,.4f};
    for (float side : {-1.f,1.f}) {
        const auto face=[&](float z,float c){V3 q=plate(z,chordwise(sat(c)),-1); q.y*=side; return q;};
        const float run=len(face(.98f,0)-face(.98f,1)),mid=.52f;
        if (!detail) for (int i=0;i<28;++i) { // A disc that follows the skin.
            const auto rim=[&](int k){const V2 d=dir(Tau*k/28)*.20f; return V3{face(.98f+d.y,mid+d.x/run)+V3{0,side*.004f,0}};};
            const V3 mid3=face(.98f,mid)+V3{0,side*.004f,0};
            side>0 ? f.tri(mid3,rim(i),rim(i+1),disc) : f.tri(mid3,rim(i+1),rim(i),disc);
        }
        f.text(face(.98f,mid)+V3{0,side*.010f,0},{side,0,0},unit(V3{0,side*.05f,1}),s.number,.24f,ink,.66f);
        const V3 back=rear(1.15f,chordwise(.38f),1)+Up*.006f;
        if (!detail) f.text({back.x,side*back.y,back.z},{0,1,0},{1,0,0},s.number,.34f,livery==0 ? ink : disc,.66f);
    }
    if (detail) return;
    const auto left=[&](float x,float v){V3 q=p(x,v); q.y=-q.y; return q;};
    const Mat name{livery==0 ? 0x17191du : livery==2 ? 0xc79a3cu : livery==1 ? 0x1c3f94u : 0xf4f1e8u,.4f};
    script(f,p,false,{-.72f,.40f},{.085f,0},{0,-.075f},s.house,name,2,.007f);
    script(f,left,true,{-.72f,.40f},{-.085f,0},{0,-.075f},s.house,name,2,.007f);
    script(f,p,false,{2.45f,.30f},{.16f,0},{0,-.26f},s.number,name,3,.007f);
    script(f,left,true,{2.45f,.30f},{-.16f,0},{0,-.26f},s.number,name,3,.007f);
}

constinit const Fittings WispFit{
    .lamp={2.30f,0,.60f},.jets={{{-3.3f,0,Axis}}},.nozzle=.165f,
    .tip={.30f,TipY+.055f,1.02f},.tail={-3.3f,0,1.32f},
    .eye={.12f,0,1.405f},.main={-.02f,.45f,.655f},.noseRadius=.125f,.mainRadius=.165f,.halfWidth=.165f,
    .paint=0xf3c23c,.burner=0x6ee7ff,.draw=wisp,.muzzle={1.58f,2.11f,.74f},
    .nose={2.40f,0,.76f},
    .coats={0xf1f0ea,0x15171b,0xb8232a,0x3fb0b8},
};

} // namespace night

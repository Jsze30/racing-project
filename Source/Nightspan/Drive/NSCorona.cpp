#include "NSAirwork.h"

namespace night {
namespace {
using namespace airwork;

// A slim body in the middle of a closed, flattened wing. The hoop leans back, its foot well ahead of its crown, so its sides
// are swept, and ion emitters all the way round its inner face carry the craft in a hover. Spokes tie the two together.
constexpr float Half=4.9f,Rise=2.32f,Axis=3.3f,PodY=1.35f,PodZ=1.0f;
constexpr Mat Weave{0x16191e,.42f,.35f}, Seat{0x20242a,.84f}, Bay{0x272d33,.7f};

struct Scheme {RGB hoop,second,inner,ion; std::string_view house,number;};
constexpr std::array<Scheme,LiveryCount> Schemes{{
    {0xe9eef0,0x22313d,0x2b3640,0x6ee7ff,"HELIX","C-01"},
    {0x3a1f4a,0xc2405c,0x1c1424,0xff6f9c,"VESPER","C-13"},
    {0xa85a2c,0x2e2620,0x33251c,0xffb45e,"KILN","C-54"},
    {0xf3f0e6,0xc62b27,0x3a1a18,0x9fe8ff,"PORT SABLE AIR SHOW","C-08"},
    {0x0f3b3c,0xd7c98a,0x101d1e,0x8effd8,"SALTGLASS","C-77"}
}};

Ring trunk(float x) {
    return {section(x,{{-4.4f,.30f},{-3,.40f},{-1,.52f},{1.2f,.56f},{2.6f,.46f},{3.9f,.25f},{4.7f,.09f},{4.93f,.035f},{5,.004f}}),
            section(x,{{-4.4f,3.60f},{-3,3.78f},{-1,3.96f},{.6f,3.93f},{2,3.74f},{3.2f,3.53f},{4.4f,3.35f},{4.93f,3.275f},{5,3.248f}}),
            section(x,{{-4.4f,Axis},{0,3.27f},{5,3.243f}}),
            section(x,{{-4.4f,3.0f},{-3,2.87f},{-1,2.70f},{1,2.64f},{2.6f,2.74f},{4,2.98f},{4.7f,3.15f},{4.93f,3.21f},{5,3.238f}}),
            section(x,{{-4.4f,2},{0,2.3f},{3,2.1f},{5,2}})};
}
float sill(float x) {return section(x,{{.1f,.01f},{.4f,.17f},{1,.29f},{1.9f,.30f},{2.6f,.21f},{3.05f,.09f},{3.2f,.01f}});}
float roof(float x) {return section(x,{{.1f,3.955f},{.6f,4.14f},{1.15f,4.26f},{1.6f,4.25f},{2.2f,4.06f},{2.8f,3.76f},{3.2f,3.54f}});}

// u is the angle round the hoop, from the crown (0) over starboard to its foot (Pi). The upper side of the section faces out.
V3 hoop(float a,float v,float side) {
    const V2 d=dir(a);
    const float s=std::abs(d.y);
    const float chord=1.86f-.10f*d.x-.42f*s*s;
    return airfoil({.95f-1.45f*d.x,Half*d.y,Axis+Rise*d.x},chord,.115f*chord,unit(V2{Half*d.x,-Rise*d.y}),v,side,.42f);
}
// The foot of the hoop runs on aft between the pods, one lifting sole for all three of them.
V3 apron(float y,float v,float side) {
    const float lean=std::sqrt(1-y*y/(Half*Half)),rear=-1.05f+.30f*y*y;
    return airfoil({1.08f,y,Axis-Rise*lean},1.08f-rear,.15f,unit(V2{Half*lean,Rise*y/Half}),v,side,.55f);
}
V3 dorsal(float z,float v,float side) {
    const float lead=section(z,{{3.6f,-.9f},{4.2f,-1.2f},{5.2f,-1.05f},{5.62f,-.82f},{5.8f,-1.0f},{6.12f,-1.75f},{6.2f,-2.0f}});
    const float rear=section(z,{{3.6f,-3.3f},{4.2f,-2.75f},{5.2f,-2.72f},{5.62f,-2.86f},{6.12f,-3.02f},{6.2f,-2.95f}});
    return airfoil({lead,0,z},lead-rear,.085f*(lead-rear),{0,1},v,side);
}

struct Pod {float front,bayFore,bayAft,rear;};
constexpr Pod NosePod{2.3f,1.70f,.58f,-1.2f},MainPod{2.2f,.12f,-.92f,-1.9f};
Ring shoe(const Pod& p,float x) {
    const float t=(p.front-x)/(p.front-p.rear);
    const float size=section(t,{{0,.006f},{.05f,.22f},{.17f,.355f},{.82f,.36f},{.94f,.21f},{1,.006f}});
    return {1.35f*size,PodZ+.98f*size,PodZ,PodZ-.98f*size,3};
}

void pod(Geo g,const Pod& p,bool whole,Mat top,Mat low,const Scheme& s,int detail) {
    const auto body=loft([&](float x){return shoe(p,x);});
    const float step=.10f*(p.front-p.rear);
    const std::array<float,7> cuts{p.rear,p.rear+.8f*step,p.bayAft,p.bayFore,p.front-1.3f*step,p.front-.5f*step,p.front};
    const std::array<float,4> far{p.rear,p.bayAft,p.front-1.5f*step,p.front};
    for (float side : {1.f,-1.f}) if (side>0 || whole) {
        const auto half=[&](float x,float v){V3 q=body(x,v); q.y*=side; return q;};
        plates(g,half,detail<2 ? std::span<const float>{cuts} : std::span<const float>{far},3,
               [](int j,float){return j==0 ? 0.f : j==1 ? .52f : j==2 ? .817f : 1.f;},detail==0 ? .12f : detail==1 ? .5f : 5,detail==0 ? 22 : detail==1 ? 9 : 5,
               [&](int i,int j)->const Mat* {return i==2 && j==2 && detail<2 ? nullptr : j ? &low : &top;},side<0);
        if (detail) continue;
        for (float x : {p.bayFore+.12f,p.bayAft-.12f}) seam(g,half,side<0,{x,.02f},{x,.98f},.010f,Ink,.006f);
        // Lift cells under the front of the pod.
        overlay(g,lit(s.ion,1.9f),half,side<0,{p.front-1.9f*step,.86f},{p.front-1.1f*step,.995f},3,2,.006f);
    }
    if (detail<2) well(g,{p.bayAft,whole ? -.30f : 0.f,PodZ-.312f},{p.bayFore,.30f,PodZ+.29f},Bay,detail);
}

void ring(Aircraft& plane,Geo g,Mat paint,const Scheme& s,int livery,int detail) {
    const Mat outer=enamel(s.hoop),second=enamel(s.second),inner=enamel(s.inner),ion=lit(s.ion,2.6f);
    struct Piece {float a,b; Travel travel; bool moves;};
    const std::array<Piece,10> pieces{{
        {0,.14f,{},false},{.14f,.34f,{.elevator=.4f},true},{.34f,.54f,{.elevator=.4f},true},{.54f,.80f,{},false},
        {.80f,1.10f,{.aileron=.42f},true},{1.10f,1.57f,{},false},{1.57f,2.05f,{},false},{2.05f,2.40f,{},false},
        {2.40f,2.70f,{.flap=.45f},true},{2.70f,Pi,{},false}
    }};
    const int chord=detail==0 ? 14 : detail==1 ? 6 : 2;
    const float hinge=.74f;
    for (std::size_t i=0;i<pieces.size();++i) {
        const Piece& p=pieces[i];
        // Every house paints the hoop in its own way.
        const Mat face=livery==3 ? (i%2 ? second : outer) : livery==0 ? (i==5 || i==6 ? second : outer) :
                       livery==1 ? (i<3 ? second : outer) : livery==4 ? (i==4 || i==8 ? second : outer) : (i<4 ? outer : i<6 ? second : outer);
        const int n=std::max(1,int(std::ceil((p.b-p.a)/(detail==0 ? .055f : detail==1 ? .16f : .5f))));
        const bool moves=p.moves && detail<2;
        panelled(g,hoop,p.a,p.b,moves ? hinge : 1.f,n,chord,face,inner);
        if (moves) {
            control(plane,hoop,p.a,p.b,hinge,p.travel,n,detail ? 2 : 5,face,inner,.02f);
            mirrorPart(plane);
        }
        // Emitters: a broad band inside, a fine one outside and the lit leading edge of the foot.
        for (float side : {-1.f,1.f}) {
            const auto skinned=[&](float u,float v){return hoop(u,v,side);};
            const float lo=side<0 ? .50f : .655f,hi=side<0 ? .635f : .675f;
            if (detail<2 || side<0) overlay(g,ion,skinned,side<0,{p.a,chordwise(lo)},{p.b,chordwise(hi)},n,detail ? 1 : 2,detail==2 ? .02f : .007f);
            if (detail) continue;
            if (side<0) for (int k=0;k<=n;++k) seam(g,skinned,true,{lerp(p.a,p.b,float(k)/n),chordwise(.485f)},{lerp(p.a,p.b,float(k)/n),chordwise(.65f)},.022f,Weave,.012f);
            seam(g,skinned,side<0,{p.b,.06f},{p.b,chordwise(.72f)},.009f,Ink,.005f);
            seam(g,skinned,side<0,{p.a,chordwise(.16f)},{p.b,chordwise(.16f)},.007f,Ink,.005f);
        }
    }
    (void)paint;
}

void structure(Aircraft& plane,Geo g,Geo f,Mat paint,const Scheme& s,int detail) {
    const Mat second=enamel(s.second),glowing=lit(s.ion,2.2f);
    const int chord=detail==0 ? 14 : detail==1 ? 6 : 2,sides=detail==0 ? 18 : detail==1 ? 8 : 4;
    // The fin runs through the crown of the hoop. Its rudder sits between hoop and body, in the wash of the drive.
    if (detail==2) {panelled(f,dorsal,3.6f,5.25f,1.f,2,2,paint,paint); panelled(f,dorsal,5.25f,6.2f,1.f,2,2,second,second);}
    else {
        panelled(f,dorsal,3.6f,4.2f,1.f,detail ? 2 : 6,chord,paint,paint);
        panelled(f,dorsal,4.2f,5.25f,.70f,detail ? 2 : 8,chord,paint,paint);
        panelled(f,dorsal,5.25f,6.2f,1.f,detail ? 5 : 14,chord,second,second);
        wingtip(f,dorsal,6.2f,{0,0,.012f},detail ? 4 : 10,second);
        control(plane,dorsal,4.2f,5.25f,.70f,{.rudder=.45f},detail ? 2 : 8,detail ? 2 : 5,second,second);
    }
    // Swept spokes to the sides, legs down to the pods.
    const V3 root{-.55f,.46f,3.32f},rim=(hoop(.5f*Pi,chordwise(.45f),1)+hoop(.5f*Pi,chordwise(.45f),-1))*.5f;
    faired(g,root,rim,.42f,.075f,second,sides);
    faired(g,{.5f,.30f,2.75f},{.55f,PodY-.02f,PodZ+.06f},.95f,.13f,second,sides);
    faired(f,{2.05f,0,2.76f},{1.15f,0,PodZ+.06f},.85f,.12f,second,sides);
    if (detail==2) return;
    faired(g,root-V3{.02f,.1f,0},lerp(root,rim,.07f),.62f,.15f,second,sides);
    faired(g,lerp(root,rim,.955f),rim,.62f,.14f,second,sides);
    g.tube(lerp(root,rim,.08f)+V3{.14f,0,0},lerp(root,rim,.95f)+V3{.14f,0,0},.016f,glowing,detail ? 4 : 8);
    faired(g,{.5f,.26f,2.80f},{.51f,.40f,2.62f},1.3f,.24f,second,sides);
}

void trunkBody(Geo g,Geo f,Mat paint,const Scheme& s,int livery,int detail) {
    const auto p=loft(trunk);
    const Mat second=enamel(s.second),glowing=lit(s.ion,2.2f);
    constexpr std::array<float,13> cuts{-4.4f,-4.2f,-4.1f,-2.4f,-1.2f,.1f,1.1f,2.2f,3.2f,3.9f,4.7f,4.93f,5};
    constexpr std::array<float,7> far{-4.4f,-4.2f,-4.1f,.1f,1.6f,3.2f,5};
    constexpr std::array<int,6> stand{0,1,3,6,7,9};
    const auto line=[&](int j,float x) {
        const float open=x>.1f && x<3.2f ? sill(x) : 0.f;
        const float low=section(x,{{-4.4f,.60f},{-1,.55f},{2,.58f},{5,.44f}});
        return j==0 ? 0.f : j==1 ? open : j==2 ? std::max(open+.01f,low-(livery==3 ? .16f : .035f)) : j==3 ? low : 1.f;
    };
    plates(g,p,detail<2 ? std::span<const float>{cuts} : std::span<const float>{far},4,line,detail==0 ? .13f : detail==1 ? .45f : 6,detail==0 ? 40 : detail==1 ? 16 : 6,[&](int i,int j)->const Mat* {
        if (detail==2) i=stand[std::size_t(i)];
        if (j==0) return i>=5 && i<=7 ? nullptr : &paint;
        if (i==1) return &glowing;
        if (i==0 || i>=10) return &Weave;
        return j==1 ? &paint : j==2 ? (livery==3 ? &second : &glowing) : &second;
    });
    bubble(g,p,sill,roof,.1f,3.2f,{.62f},detail ? glass(0x223844,.55f) : clear(92),second,detail);
    if (!detail) tub(g,p,sill,.1f,3.2f,3.28f,Seat,Weave,30);
    // Drive in the tail: petals, the lit ring inside and its cone.
    const int sides=detail==0 ? 36 : detail==1 ? 16 : 8;
    Geo d=f.local(V3{-4.4f,0,Axis});
    lathe(d,Weave,2,sides,[](float u){return V2{-.02f*std::sin(Pi*u),lerp(.255f,.30f,u)};});
    lathe(d,Hot,2,sides,[](float u){return V2{.5f*u,.255f-.03f*u};},true);
    lathe(d,glowing,1,sides,[](float u){return V2{.14f+.08f*u,.245f-.006f*u};},true);
    lathe(d,Weave,1,sides,[](float u){return V2{.5f,.226f*(1-u)+.001f};},true);
    if (detail==2) return;
    lathe(d,Alloy,detail ? 3 : 10,detail ? 8 : 22,[](float u){return V2{.5f-.58f*u,.09f*std::sqrt(sat(1.02f-u*u))+.001f};},true);
    if (detail) return;
    for (int i=0;i<10;++i) {const V2 q=dir(Tau*i/10); d.beam({.32f,.07f*q.x,.07f*q.y},{.32f,.235f*q.x,.235f*q.y},.09f,.010f,Alloy);}
    for (float x : {-3.6f,-1.8f,-.6f,3.55f,4.3f}) seam(g,p,false,{x,x<0 ? .03f : .01f},{x,.98f},.009f,Ink,.006f);
    for (int i=0;i<9;++i) slab(g,Weave,p,false,{-3.4f+.10f*i,.16f},{-3.35f+.10f*i,.38f},1,5,.014f);
    hatch(g,p,false,{-1.65f,.20f},{-.75f,.40f},.009f); hatch(g,p,false,{3.65f,.20f},{4.15f,.36f},.008f);
    // Slot intakes behind the canopy, cut into raised ears.
    slab(g,Weave,p,false,{-.55f,.10f},{.0f,.24f},4,4,.035f);
    overlay(g,glowing,p,false,{-.02f,.12f},{.02f,.22f},1,4,.036f);
    f.tube({4.97f,0,3.243f},{5.35f,0,3.243f},.007f,Alloy,6);
    f.beam({-.35f,0,3.94f},{-.45f,0,4.12f},.14f,.016f,Weave);
}

void gear(Aircraft& plane,int detail) {
    const auto legged=[&](V3 pivot) {
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{pivot,-.5f*Pi,{}});
        Geo g{leg.mesh};
        const float r=.29f;
        const V3 hub{0,0,r-pivot.z};
        const int n=detail==0 ? 14 : detail==1 ? 7 : 4;
        g.tube({0,0,.06f},hub+Up*.24f,.055f,Weave,n);
        if (detail==2) {g.tube(hub-V3{0,.09f,0},hub+V3{0,.09f,0},r,rubber(),7); return;}
        g.tube({0,-.18f,0},{0,.18f,0},.04f,Alloy,n);
        for (float t : {-1.f,1.f}) {
            g.beam(hub+V3{0,t*.115f,.30f},hub+V3{0,t*.115f,-.03f},.07f,.035f,Alloy);
            if (!detail) g.tube({-.14f,t*.09f,.02f},hub+V3{-.03f,t*.07f,.40f},.018f,Pale,8);
        }
        g.beam(hub+V3{0,-.13f,.28f},hub+V3{0,.13f,.28f},.08f,.05f,Alloy);
        tire(g,hub,r,.17f,detail);
    };
    legged(CoronaFit.nose);
    legged({CoronaFit.main.x,-CoronaFit.main.y,CoronaFit.main.z}); legged(CoronaFit.main);
}
} // namespace

void corona(Aircraft& plane,Mat paint,int livery,int detail) {
    const Scheme& s=Schemes[std::size_t(livery)];
    Geo f{plane.body};
    Mesh half;
    Geo g{half};
    trunkBody(g,f,paint,s,livery,detail);
    ring(plane,g,paint,s,livery,detail);
    structure(plane,g,f,paint,s,detail);
    const Mat top=enamel(s.inner),low=enamel(s.hoop); // The pods are swellings of the hoop, in its own two colours.
    panelled(g,apron,0,PodY,1.f,detail==0 ? 10 : detail==1 ? 3 : 1,detail==0 ? 16 : detail==1 ? 6 : 2,top,low);
    if (!detail) for (float x : {.35f,-.25f}) seam(g,[](float y,float v){return apron(y,v,1);},false,{.05f,chordwise((1.08f-x)/2.13f)},{PodY-.45f,chordwise((1.08f-x)/2.0f)},.010f,Ink,.006f);
    pod(g,NosePod,false,top,low,s,detail);
    pod(g.local(V3{0,PodY,0}),MainPod,true,top,low,s,detail);
    mirrorBody(f,half);
    gear(plane,detail);
    for (float side : {-1.f,1.f}) f.ellipsoid({.62f,side*4.965f,Axis},{.11f,.03f,.04f},glass(side>0 ? 0x148367 : 0xb32c26,.36f),detail ? 6 : 14,detail ? 4 : 8);
    if (detail==2) return;
    const float sole=PodZ-.318f;
    shutter(plane,{.59f,.31f,sole},{1.10f,0,0},{0,-.308f,0},1.5f,low,Bay); mirrorPart(plane);
    shutter(plane,{-.91f,PodY+.31f,sole},{1.02f,0,0},{0,-.309f,0},1.5f,low,Bay); mirrorPart(plane);
    shutter(plane,{-.91f,PodY-.31f,sole},{1.02f,0,0},{0,.309f,0},1.5f,low,Bay); mirrorPart(plane);
    // The house on the crown of the hoop, the number on fin and flanks.
    const Mat ink{livery==0 ? 0x22313du : livery==3 ? 0x2a1412u : 0xf3efe2u,.4f};
    const auto shell=[](float a,float v){return hoop(a,v,1);};
    for (float side : {-1.f,1.f}) {
        const auto face=[&](float z,float v){return dorsal(z,v,-side);};
        const V3 at=face(5.85f,chordwise(.55f))+V3{0,side*.006f,0};
        f.text(at,{side,0,0},Up,s.number.substr(2),.26f,Mat{0xf3efe2,.4f},.62f);
    }
    if (detail) return;
    const float step=.036f;
    script(f,shell,false,{0,chordwise(.30f)},{step,0},{-.0f,-.115f},s.house,ink,2,.008f);
    const auto p=loft(trunk);
    const auto left=[&](float x,float v){V3 q=p(x,v); q.y=-q.y; return q;};
    const Mat name{livery==0 ? 0x22313du : 0xf3efe2u,.4f};
    script(f,p,false,{-1.7f,.45f},{.12f,0},{0,-.075f},s.number,name,2,.008f);
    script(f,left,true,{-1.7f,.45f},{-.12f,0},{0,-.075f},s.number,name,2,.008f);
}

constinit const Fittings CoronaFit{
    .lamp={2.15f,0,.80f},.jets={{{-4.4f,0,Axis}}},.nozzle=.235f,
    .tip={.62f,4.965f,Axis},.tail={-4.4f,0,3.62f},
    .eye={1.42f,0,4.02f},.main={0,PodY,PodZ-.02f},.noseRadius=.29f,.mainRadius=.29f,.halfWidth=.235f,
    .paint=0xcfd6dc,.burner=0x6ee7ff,.draw=corona,.muzzle={2.52f,2.50f,1.31f},
    .nose={1.60f,0,PodZ-.02f},
    .coats={0x6a3f7e,0xc98a4e,0xd8342c,0x1c6f6b},
};

} // namespace night

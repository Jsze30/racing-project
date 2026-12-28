#include "NSAirliner.h"

namespace night {
namespace {
using namespace airwork;

// C-130H: 29.79 m long, 40.41 m across, 11.7 m high. Distances count from the tip of the nose.
constexpr float Nose=13.1f;
constexpr float at(float fromNose) {return Nose-fromNose;}

struct Colours {
    std::string_view name,number;
    RGB crown,band,belly,radome,fin,mark,letters,tip,tank;
};
constexpr std::array<Colours,LiveryCount> Coats{{
    {"","PS-130",0x5c665d,0x5c665d,0x8a938c,0x2a2f2f,0x5c665d,0x2f3633,0x262c2a,0x5c665d,0x5c665d},
    {"RESCUE","PS-133",0xf0f0ec,0xe2571f,0xf0f0ec,0x23282d,0xe2571f,0xf0f0ec,0x1c3354,0xe2571f,0xe2571f},
    {"VESPER","PS-137",0x2b1d3a,0xd2506e,0x2b1d3a,0x1b1426,0x2b1d3a,0xd2506e,0xf3dfe4,0xd2506e,0x2b1d3a},
    {"KILN FREIGHT","PS-136",0xe0932a,0x343b42,0x9da4a8,0x343b42,0xe0932a,0x343b42,0x343b42,0x343b42,0x343b42},
    {"SALTGLASS","PS-138",0xe9e4d6,0x8fd6bf,0x1d5a58,0xe9e4d6,0x1d5a58,0x8fd6bf,0x1d5a58,0x1d5a58,0xe9e4d6}
}};

Ring bodyRing(float x) {
    const float n=Nose-x,round=blunt(n,1.3f);
    return {.004f+round*section(n,{{0,.98f},{1.35f,1.33f},{2.4f,1.72f},{3.7f,2.05f},{5.2f,2.17f},{18.5f,2.17f},{21,1.98f},{24,1.42f},{27,.74f},{29,.32f},{29.79f,.06f}}),
            lerp(2.105f,section(n,{{0,2.74f},{1.35f,2.96f},{1.5f,3.08f},{2.4f,4.12f},{3,4.45f},{3.7f,4.68f},{4.8f,4.80f},{27,4.82f},{29.79f,4.70f}}),round),
            section(n,{{0,2.1f},{1.35f,2.16f},{3,2.45f},{5,2.75f},{17,2.75f},{20.3f,3.35f},{24.6f,4.32f},{29.79f,4.66f}}),
            lerp(2.095f,section(n,{{0,1.42f},{1.35f,1.10f},{2.4f,.86f},{3.7f,.69f},{5,.62f},{16.4f,.62f},{17.6f,.95f},{20.3f,2.08f},{24.6f,3.86f},{26.5f,4.25f},{29.79f,4.61f}}),round),
            section(n,{{0,2},{5,2.12f},{17,2.12f},{20,2.7f},{25,2.7f},{29,2}})};
}
// Sponsons on the flanks hold the main gear. The section is a full ring about its own middle.
constexpr float SponsonMid=1.52f;
Ring sponsonRing(float x) {
    const float n=Nose-x,t=sat((n-8.55f)/3.1f),e=sat((17.1f-n)/3.f);
    const float full=std::pow(sat(1-(1-t)*(1-t)),.62f)*std::pow(sat(1-(1-e)*(1-e)),.8f);
    return {.03f+1.12f*full,lerp(1.55f,2.62f,full),1.5f,lerp(1.42f,.575f,full),lerp(2.f,3.6f,smooth(.3f,1,full))};
}
V3 sponson(float x,float v) {V3 p=loft(sponsonRing)(x,v); p.y+=SponsonMid; return p;}

V3 hercWing(float y,float v,float side) {
    const float lead=at(section(y,{{0,10.05f},{5.1f,10.07f},{20.2f,10.75f}})),rear=at(section(y,{{0,14.93f},{5.1f,14.93f},{20.2f,13.33f}}));
    V3 p=airfoil({lead,y,section(y,{{0,4.58f},{5.1f,4.63f},{20.2f,5.17f}})},lead-rear,section(y,{{0,.90f},{5.1f,.86f},{20.2f,.31f}}),{1,0},v,side,.55f);
    p.z+=.045f*(p.x-lerp(rear,lead,.6f));
    return p;
}
V3 hercTail(float y,float v,float side) {
    const float t=y/8.02f,lead=at(lerp(23.95f,25.95f,t)),rear=at(lerp(28.25f,27.75f,t));
    return airfoil({lead,y,4.56f},lead-rear,lerp(.56f,.20f,t),{1,0},v,side);
}
V3 hercFin(float z,float v,float side) {
    const float lead=at(section(z,{{4.6f,16.9f},{5.05f,19.2f},{5.83f,22.55f},{6.1f,22.95f},{11.3f,25.98f},{11.6f,26.35f}})),rear=at(lerp(29.02f,27.72f,(z-4.8f)/6.8f));
    V3 p=airfoil({lead,0,z},lead-rear,section(z,{{4.6f,.46f},{6.1f,.62f},{11.6f,.26f}}),{0,1},v,side);
    return p;
}

// Two engines a side, with the intake under the spinner.
struct Engine {float y,z;};
constexpr std::array<Engine,2> Engines{{{5.08f,4.02f},{10.24f,4.22f}}};
constexpr float Face=9.05f; // Behind the spinner.
Ring nacelleRing(float x) { // About the axis of the propeller.
    const float n=Nose-x;
    return {section(n,{{9.05f,.43f},{9.5f,.53f},{10.6f,.60f},{12.2f,.54f},{13.4f,.34f},{14.1f,.20f}}),section(n,{{9.05f,.44f},{9.5f,.55f},{10.6f,.60f},{12.2f,.42f},{14.1f,.18f}}),
            section(n,{{9.05f,-.08f},{12,-.08f},{14.1f,.0f}}),section(n,{{9.05f,-.50f},{9.5f,-.72f},{10.4f,-.84f},{11.4f,-.80f},{12.6f,-.56f},{14.1f,-.18f}}),2.3f};
}

V2 bodyLines(int livery,float n) { // Heights of the upper and lower edge of the band.
    switch (livery) {
        case 1: {const float s=section(n,{{4.9f,0},{5.3f,1},{6.5f,1},{6.9f,0}}); return {lerp(3.02f,5.f,s),lerp(2.72f,0.f,s)};} // A ring behind the flight deck.
        case 2: {const float z=section(n,{{0,2.2f},{9,1.95f},{17,2.1f},{24,3.9f},{29.8f,4.6f}}); return {z+.17f,z-.17f};}
        case 3: return {section(n,{{0,3.0f},{8,2.62f},{17,2.62f},{24,4.2f},{29.8f,4.9f}}),section(n,{{0,2.2f},{8,2.05f},{17,2.05f},{24,3.9f},{29.8f,4.8f}})};
        case 4: {const float z=section(n,{{0,1.75f},{10,1.7f},{16,2.1f},{21,3.6f},{25,4.75f},{29.8f,5.2f}}); return {z+.34f,z};}
        default: {const float z=section(n,{{0,1.9f},{4,1.35f},{17,1.35f},{24,4.05f},{29.8f,4.65f}}); return {z+.2f,z};}
    }
}

V3 noseDoor(float u,float v) {
    const float x=lerp(at(4.01f),at(1.94f),u),y=lerp(.525f,.002f,v);
    const Ring r=bodyRing(x);
    return loft(bodyRing)(x,1-std::asin(std::pow(sat(y/r.half),.5f*r.square))/Pi);
}
float sponsonTurn(float x,float y) {const Ring r=sponsonRing(x); return 1-std::asin(std::pow(sat((y-SponsonMid)/r.half),.5f*r.square))/Pi;}
constexpr float BayFore=11.52f,BayAft=14.66f,BayOut=2.45f,BayIn=1.84f;
V3 mainDoor(float u,float v) {const float x=lerp(at(BayAft),at(BayFore),u); return sponson(x,sponsonTurn(x,lerp(BayOut,BayIn,v)));}

void hercBody(Aircraft& plane,Geo g,int livery,int detail) {
    const Colours& c=Coats[std::size_t(livery)];
    const auto hull=loft(bodyRing);
    const std::array<Mat,4> mats{enamel(c.crown),enamel(c.band),enamel(c.belly),Mat{c.radome,.6f,.1f,0,Surface::Paint}};
    const auto turn=[](float n,float z){return girth(bodyRing(at(n)),z);};
    const auto low=[](float x){const Ring r=bodyRing(x); return 1-std::asin(std::pow(sat(.53f/std::max(.6f,r.half)),.5f*r.square))/Pi;};
    // From afar only the stations that carry the shape.
    const auto cuts=detail==2 ? std::vector<float>{at(29.77f),at(24),at(17.6f),at(9),at(4),at(2.4f),at(1.35f),at(.3f),Nose} : stations(at(29.77f),Nose,detail==0 ? 56 : 17,.35f,.85f,{at(1.35f),at(1.5f),at(1.93f),at(4.02f),at(4.9f),at(5.3f),at(6.5f),at(6.9f),at(17.6f)});
    plates(g,hull,cuts,4,[&](int j,float x) {
        const V2 z=bodyLines(livery,Nose-x);
        return j<=0 ? 0.f : j>=4 ? 1.f : j==3 ? low(x) : clamp(girth(bodyRing(x),j==1 ? z.x : z.y),.004f*j,low(x)-.004f*(3-j)); // Never two on one another.
    },100,detail==0 ? 34 : detail==1 ? 14 : 5,[&](int i,int j) -> const Mat* {
        const float n=Nose-.5f*(cuts[std::size_t(i)]+cuts[std::size_t(i)+1]);
        if (j==3 && !detail && n>1.93f && n<4.02f) return nullptr;
        return &mats[n<1.35f ? 3u : std::size_t(std::min(j,2))];
    });
    // Sponson, open under the wheels.
    const auto along=detail==2 ? std::vector<float>{at(17.08f),at(15),at(10.6f),at(8.56f)} : stations(at(17.08f),at(8.56f),detail==0 ? 22 : detail==1 ? 10 : 3,.8f,.8f,{at(BayAft),at(BayFore)});
    const Mat pod=enamel(livery==1 || livery==3 ? c.band : livery==4 ? c.belly : c.crown);
    plates(g,sponson,along,4,[&](int j,float x){return j<=0 ? 0.f : j==1 ? .45f : j==2 ? std::min(sponsonTurn(x,BayOut),sponsonTurn(x,BayIn)-.01f) : j==3 ? sponsonTurn(x,BayIn) : 1.f;},100,detail==0 ? 22 : detail==1 ? 8 : 3,[&](int i,int j) -> const Mat* {
        const float n=Nose-.5f*(along[std::size_t(i)]+along[std::size_t(i)+1]);
        return j==2 && !detail && n>BayFore && n<BayAft ? nullptr : &pod;
    });
    skin(g,pod,detail==0 ? 18 : detail==1 ? 8 : 3,detail==0 ? 8 : detail==1 ? 3 : 1,[&](float u,float v){V3 p=sponson(lerp(at(17.08f),at(8.56f),u),1-.5f*v); p.y=2*SponsonMid-p.y; return p;}); // Under the belly, on the inner side.

    // Glazing: four large panes a side in a band around the brow and two at the pilots' feet.
    const Mat dark=glass(0x0d1820,.6f);
    struct Rail {V2 rear,front;};
    constexpr std::array<Rail,5> rails{{{{2.36f,.0f},{1.53f,.0f}},{{2.38f,.125f},{1.57f,.17f}},{{2.52f,.215f},{1.80f,.31f}},{{2.98f,.25f},{2.44f,.365f}},{{3.52f,.262f},{3.16f,.365f}}}};
    if (detail==2) {
        patch(g,hull,false,{V2{at(2.36f),0},{at(1.53f),0},{at(2.44f),.365f},{at(2.98f),.25f}},dark,2,3,.05f);
        return;
    }
    const int gu=detail ? 2 : 4;
    for (std::size_t i=0;i<4;++i) {
        const auto edge=[&](V2 a,V2 b,float t){const V2 q=lerp(a,b,t); return V2{at(q.x),q.y};};
        const float s=i==0 ? .06f : .07f;
        const Rail a=rails[i],b=rails[i+1];
        const V2 r0=edge(a.rear,b.rear,s),f0=edge(a.front,b.front,s),f1=edge(a.front,b.front,1-s),r1=edge(a.rear,b.rear,1-s);
        window(g,hull,{r0,f0,f1,r1},dark,gu,gu,.035f,.035f);
    }
    const auto spot=[&](float n,float z){return V2{at(n),turn(n,z)};};
    window(g,hull,{spot(2.08f,2.86f),spot(1.68f,2.80f),spot(1.62f,2.42f),spot(2.08f,2.40f)},dark,gu,gu,.03f);
    window(g,hull,{spot(2.62f,2.90f),spot(2.18f,2.87f),spot(2.18f,2.40f),spot(2.62f,2.40f)},dark,gu,gu,.03f);
    if (!detail) { // From afar the bays stay shut.
        bay(g,noseDoor,1.98f,true);
        bayLeaf(plane,noseDoor,1.62f,mats[2],7,2,.04f); mirrorPart(plane);
        bay(g,mainDoor,2.36f);
        bayLeaf(plane,mainDoor,2.05f,pod,5,3,.05f); mirrorPart(plane);
    }
    int i=0;
    for (float n : {6.15f,7.75f,16.05f,17.4f}) { // Round windows in the hold.
        const V2 p=spot(n,2.72f);
        pane(g,hull,false,p,{.21f,.21f},Ink,detail ? 6 : 14,.012f);
        pane(g,hull,false,p,{.155f,.155f},++i%2 ? lit(0xffdcac,1.5f) : glass(0x16232d,.4f),detail ? 6 : 14,.022f);
    }
    if (detail) return;
    const Mat joint{tint(c.crown,livery==2 ? 1.45f : .76f),.5f},lower{tint(c.belly,livery==2 ? 1.45f : .78f),.5f};
    for (float n : {4.05f,5.4f,7.f,8.7f,15.2f,17.6f,19.4f,21.4f,23.4f,25.2f}) seam(g,hull,false,{at(n),0},{at(n),low(at(n))},.022f,joint,.012f);
    for (float z : {3.85f,1.7f}) for (float n=4.05f;n<17;n+=4.4f) seam(g,hull,false,spot(n+4.35f,z),spot(n+.05f,z),.02f,joint,.012f);
    hatch(g,hull,false,spot(17.15f,3.05f),spot(16.15f,1.25f),.045f); // Door for the jumpers.
    // Ramp and cargo door in the upswept tail.
    const auto edge=[&](float n){const Ring r=bodyRing(at(n)); return V2{at(n),1-std::asin(std::pow(sat(std::min(1.5f,.80f*r.half)/r.half),.5f*r.square))/Pi};};
    for (float n=17.f;n<24.4f;n+=1.25f) seam(g,hull,false,edge(n+1.25f),edge(n),.05f,Ink,.016f);
    for (float n : {17.f,20.4f,24.5f}) seam(g,hull,false,edge(n),{at(n),1},.05f,Ink,.016f);
    for (float n : {18.1f,19.3f,21.6f,22.9f}) seam(g,hull,false,edge(n),{at(n),1},.025f,lower,.014f);
    // Strakes under the tail.
    const auto strake=[&](float n){const V2 q=edge(n+.0f); return hull(q.x,q.y-.03f);};
    for (float n=20.6f;n<24.6f;n+=1.f) {
        const V3 a=strake(n),b=strake(n+1),d{0,.10f,-.24f};
        const float s=n<20.7f ? 0.f : 1.f,e=n>23.5f ? 0.f : 1.f;
        g.quad(a,b,b+d*e,a+d*s,mats[2]); g.quad(a+d*s+V3{0,.012f,0},b+d*e+V3{0,.012f,0},b+V3{0,.012f,0},a+V3{0,.012f,0},mats[2]);
    }
    const auto shell=[](float x,float v){return sponson(x,v);};
    for (float n : {10.2f,11.35f,14.85f,15.8f}) seam(g,shell,false,{at(n),.12f},{at(n),.8f},.022f,Mat{tint(pod.color,livery==2 ? 1.45f : .72f),.5f},.012f);
    pane(g,shell,false,{at(10.1f),.42f},{.19f,.24f},Mat{0x3a4246,.6f,.2f},12,.016f); // Air for the cooling packs.
}

void hercEngine(Geo g,const Colours& c,int livery,int detail) { // The axis of the propeller at y=0, z=0.
    const Mat coat=enamel(livery==2 ? c.crown : livery==1 ? 0xf0f0ec : livery==4 ? 0xe9e4d6 : c.crown);
    const auto half=loft(nacelleRing);
    const auto full=[&](float x,float v){V3 p=half(x,v<.5f ? 2*v : 2-2*v); if (v>.5f) p.y=-p.y; return p;};
    const int around=detail==0 ? 30 : detail==1 ? 14 : 6;
    skin(g,coat,detail==0 ? 16 : detail==1 ? 6 : 2,around,[&](float u,float v){return detail==2 && u==0 ? V3{at(14.1f),0,0} : full(lerp(at(14.1f),at(Face),u),v);}); // From afar it ends in a point.
    skin(g,Dark,1,around,[&](float u,float v){const V3 p=full(at(Face),v); return lerp(p,V3{p.x,0,0},u);});
    // Spinner. The blades turn around it.
    const int n=detail==0 ? 22 : detail==1 ? 10 : 5;
    lathe(g,{0x16191c,.4f,.2f},detail==0 ? 8 : detail==1 ? 3 : 1,n,[&](float u){return V2{at(Face)+.015f+.86f*(1-u),.345f*std::sqrt(sat(u*(2-u)))+.002f};},true);
    if (detail==2) return;
    // Exhaust under the trailing edge.
    lathe(g,Hot,1,detail==0 ? 18 : 7,[&](float u){return V2{lerp(at(13.55f),at(14.45f),u),lerp(.31f,.26f,u)};},true);
    lathe(g,{0x0b0908,.8f},1,detail==0 ? 18 : 7,[&](float u){return V2{lerp(at(14.45f),at(14.05f),u),.255f*(1-u)+.002f};},true);
    // The scoop below the spinner, with a rounded lip and a duct behind it.
    const auto oval=[&](float n0,float r){return [=](float v){const V2 d=dir(Tau*v); return V3{at(n0),.31f*r*d.y,-.50f+.215f*r*d.x+.02f*r};};};
    const auto lap=[&](Mat m,float n0,float r0,float n1,float r1,bool in) {
        skin(g,m,1,detail ? 10 : 22,[&](float u,float v){return lerp(oval(n0,r0)(v),oval(n1,r1)(v),u);},in);
    };
    lap(coat,8.93f,1.f,9.9f,1.28f,true); lap(coat,8.90f,.93f,8.93f,1.f,true); lap(Pale,8.93f,.86f,8.90f,.93f,true);
    lap(Dark,8.93f,.86f,9.45f,.8f,false); lap({0x07090b,.8f},9.45f,.8f,9.451f,.01f,false);
    if (detail) return;
    const Mat joint{tint(coat.color,livery==2 ? 1.45f : .72f),.5f};
    for (float n0 : {9.4f,10.15f,11.1f,12.1f}) for (bool port : {false,true}) {
        const auto side=[&](float x,float v){V3 p=half(x,v); if (port) p.y=-p.y; return p;};
        seam(g,side,port,{at(n0),.03f},{at(n0),.97f},.02f,joint,.012f);
        if (n0<12) seam(g,side,port,{at(n0+.9f),.52f},{at(n0+.05f),.52f},.02f,joint,.012f);
        if (n0==10.15f) pane(g,side,port,{at(10.6f),.70f},{.16f,.09f},Dark,10,.014f);
    }
    g.torus({at(Face)+.03f,0,0},{1,0,0},.36f,.022f,Alloy,22,6);
}

void hercLift(Aircraft& plane,Geo g,int livery,int detail) {
    const Colours& c=Coats[std::size_t(livery)];
    const auto& w=hercWing;
    const Mat top=enamel(livery==1 || livery==4 ? 0xd9dcda : livery==3 ? 0x9da4a8 : c.crown),under=enamel(livery==1 || livery==4 ? 0xced2d0 : livery==2 ? c.crown : c.belly),tip=enamel(c.tip);
    const int nv=detail==0 ? 14 : detail==1 ? 6 : 2;
    const auto n=[&](float length){return std::max(1,int(std::ceil(length/(detail==0 ? 1.5f : 6.f))));};
    constexpr float Flap=.735f,Aileron=.76f;
    if (detail==2) {panelled(g,w,0,5.1f,1.f,1,nv,top,under); panelled(g,w,5.1f,18.4f,1.f,1,nv,top,under);}
    else {
        panelled(g,w,0,2.45f,1.f,2,nv,top,under);
        panelled(g,w,2.45f,5.1f,Flap,n(2.6f),nv,top,under);
        panelled(g,w,5.1f,13.0f,Flap,n(8),nv,top,under);
        panelled(g,w,13.0f,13.2f,1.f,1,nv,top,under);
        panelled(g,w,13.2f,18.4f,Aileron,n(5.2f),nv,top,under);
        panelled(g,w,18.4f,19.6f,Aileron,1,nv,tip,tip);
        for (auto [a,b] : {std::pair{2.45f,5.1f},{5.1f,13.0f}}) { // The flaps run back on their tracks before they droop.
            control(plane,w,a,b,Flap,{.flap=-.62f},n(b-a),detail ? 3 : 7,top,under);
            repivot(plane,slide(V2{-.40f,-.13f},.62f));
            mirrorPart(plane);
        }
        control(plane,w,13.2f,19.6f,Aileron,{.aileron=.38f},n(6.4f),detail ? 3 : 7,top,under);
        mirrorPart(plane);
    }
    panelled(g,w,detail==2 ? 18.4f : 19.6f,20.2f,1.f,1,nv,tip,tip);
    wingtip(g,w,20.2f,{0,.14f,.02f},detail==0 ? 12 : 3,tip);
    for (const Engine& e : Engines) hercEngine(g.local(V3{0,e.y,e.z}),c,livery,detail);

    // The outer tank hangs between the engines.
    const V3 tank{at(12.7f),7.68f,2.98f};
    const auto barrel=[&](float u){const float x=-.1f+4.1f*std::cos(Pi*u); return V2{x,.505f*std::sqrt(sat(1-std::pow(x>1.7f ? (x-1.7f)/2.3f : x<-1.6f ? (-x-1.6f)/2.6f : 0.f,1.8f)))+.002f};};
    lathe(g.local(tank),enamel(c.tank),detail==0 ? 20 : detail==1 ? 8 : 3,detail==0 ? 22 : detail==1 ? 10 : 5,barrel,true);
    fin(g,{{tank.x+2.f,tank.y,tank.z+.44f},{tank.x+1.7f,tank.y,w(7.68f,.45f,-1).z+.12f},2.7f,2.5f,.22f,.24f},detail,top,top);

    const auto& h=hercTail;
    const Mat pale=livery==1 ? enamel(c.fin) : top;
    if (detail==2) panelled(g,h,.2f,8.02f,1.f,1,nv,pale,pale);
    else {
        panelled(g,h,.2f,1.25f,1.f,1,nv,pale,pale);
        panelled(g,h,1.25f,7.55f,.68f,n(6),nv,pale,pale);
        panelled(g,h,7.55f,8.02f,1.f,1,nv,pale,pale);
        control(plane,h,1.25f,7.55f,.68f,{.elevator=.42f},n(6),detail ? 3 : 7,pale,pale);
        mirrorPart(plane);
    }
    wingtip(g,h,8.02f,{0,.10f,.0f},detail==0 ? 10 : 3,pale);
    if (detail) return;
    const Mat joint{tint(top.color,livery==2 ? 1.45f : .74f),.5f};
    const auto deck=[&](float y,float v){return w(y,v,1);};
    const auto low=[&](float y,float v){return w(y,v,-1);};
    for (float share : {.15f,.30f,.45f,.60f}) for (auto [a,b] : {std::pair{0.f,5.1f},{5.1f,19.4f}}) {
        seam(g,deck,false,{a,chordwise(share)},{b,chordwise(share)},.022f,joint,.012f);
        seam(g,low,true,{std::max(a,2.3f),chordwise(share)},{b,chordwise(share)},.022f,joint,.012f);
    }
    for (float y : {2.3f,5.1f,7.7f,10.2f,12.9f,15.6f,18.4f}) {seam(g,deck,false,{y,.02f},{y,chordwise(.72f)},.022f,joint,.012f); seam(g,low,true,{y,.02f},{y,chordwise(.72f)},.022f,joint,.012f);}
    for (float y : {3.7f,6.4f,9.f,11.6f}) canoe(g,under,low(y,chordwise(.58f))+V3{0,0,-.01f},low(y,.97f)+V3{0,0,-.16f},.07f,.14f,10,10,.45f); // Flap tracks.
    for (int i=0;i<6;++i) pane(g,deck,false,{3.6f+2.6f*i,chordwise(.38f)},{.20f,.13f},Mat{tint(top.color,.85f),.5f,.2f},12,.012f);
    for (int i=0;i<6;++i) {const V3 e=w(17.2f+.42f*i,1,1); g.tube(e+V3{.05f,0,0},e-V3{.30f,0,.01f},.010f,Ink,4,false);}
    pane(g,low,true,{13.6f,.16f},{.17f,.26f},lit(0xfff6de,2.2f),12,.018f); // Landing light.
    const auto tail=[&](float y,float v){return h(y,v,1);};
    for (float share : {.14f,.40f}) seam(g,tail,false,{.9f,chordwise(share)},{7.9f,chordwise(share)},.022f,joint,.012f);
}

void hercMark(Geo g,int livery,float side,const Colours& c) {
    const auto face=[&](float z,float v){return hercFin(z,v,side);};
    const Mat ink=enamel(c.mark);
    const auto bar=[&](float z0,float z1,Mat m,float lift){overlay(g,m,face,side<0,{z0,.02f},{z1,chordwise(.645f)},2,12,lift);};
    switch (livery) {
        case 0: bar(9.9f,10.35f,ink,.012f); break;
        case 1: bar(8.4f,8.9f,ink,.012f); bar(9.3f,9.8f,ink,.012f); break;
        case 2: bar(7.f,10.9f,ink,.012f); bar(8.2f,8.6f,enamel(c.crown),.020f); bar(9.2f,9.6f,enamel(c.crown),.020f); break;
        case 3: for (float z : {7.f,8.2f,9.4f}) bar(z,z+.6f,ink,.012f); break;
        default: bar(10.f,10.8f,ink,.012f); bar(9.4f,9.7f,ink,.012f); break;
    }
}
} // namespace

void hercules(Aircraft& plane,Mat,int livery,int detail) {
    const Colours& c=Coats[std::size_t(livery)];
    Mesh half;
    hercBody(plane,{half},livery,detail);
    hercLift(plane,{half},livery,detail);
    mirrorBody({plane.body},half);

    Geo g{plane.body};
    const auto& f=hercFin;
    const Mat fin=enamel(c.fin),crown=enamel(c.crown);
    const auto hinge=[](float z){const float lead=hercFin(z,0,1).x,rear=hercFin(z,1,1).x; return (lead-at(27.38f))/(lead-rear);};
    const int nv=detail==0 ? 16 : detail==1 ? 7 : 2;
    if (detail==2) {panelled(g,f,4.6f,6.1f,1.f,1,nv,crown,crown); panelled(g,f,6.1f,11.6f,1.f,1,nv,fin,fin);}
    else {
        panelled(g,f,4.6f,5.12f,1.f,detail ? 1 : 3,nv,crown,crown);
        panelled(g,f,5.12f,6.1f,hinge,detail ? 2 : 6,nv,crown,crown);
        panelled(g,f,6.1f,11.25f,hinge,detail ? 1 : 5,nv,fin,fin);
        panelled(g,f,11.25f,11.6f,1.f,2,nv,fin,fin);
        control(plane,f,5.12f,11.25f,hinge,{.rudder=.42f},detail ? 2 : 6,detail ? 3 : 7,fin,fin);
        for (float side : {-1.f,1.f}) hercMark(g,livery,side,c);
    }
    wingtip(g,f,11.6f,{-.05f,0,.10f},detail==0 ? 12 : 3,fin);

    if (detail<2) {
        const Mat ink{c.letters,.4f,.05f};
        if (!c.name.empty()) lettering(g,bodyRing,at(livery==1 ? 8.7f : 6.9f),3.75f,.62f,c.name,ink,5);
        lettering(g,bodyRing,at(19.7f),livery==4 ? 4.36f : 3.95f,.56f,c.number,ink,3);
    }
    if (!detail) {
        // The crew climbs in ahead of the port propellers.
        const auto hull=loft(bodyRing);
        const auto port=[&](float x,float v){V3 p=hull(x,v); p.y=-p.y; return p;};
        const auto spot=[&](float n,float z){return V2{at(n),girth(bodyRing(at(n)),z)};};
        hatch(g,port,true,spot(5.05f,2.45f),spot(4.25f,.95f),.045f);
        for (float side : {-1.f,1.f}) {
            const auto face=[&](float z,float v){return f(z,v,side);};
            const Mat joint{tint(c.fin,livery==2 ? 1.45f : .74f),.5f};
            for (float z : {6.1f,7.4f,8.7f,10.5f}) seam(g,face,side<0,{z,.03f},{z,chordwise(hinge(z))-.02f},.020f,joint,.022f);
            g.ellipsoid({at(12.f),side*20.32f,5.18f},{.17f,.06f,.06f},glass(side<0 ? 0xb72e24 : 0x218561,.35f),12,6);
            g.tube({at(1.5f),side*1.42f,2.25f},{at(1.18f),side*1.50f,2.25f},.018f,Alloy,6);
        }
        for (float n : {5.2f,7.6f}) faired(g,{at(n),0,4.76f},{at(n+.3f),0,5.22f},.40f,.05f,crown);
        canoe(g,crown,{at(6.f),0,4.83f},{at(7.1f),0,4.83f},.34f,.17f,12,12,.6f);
        faired(g,{at(7.4f),0,.66f},{at(7.6f),0,.34f},.36f,.05f,enamel(c.belly));
        g.ellipsoid({at(8.8f),0,4.83f},{.15f,.11f,.13f},glass(0xb23222,.3f),12,6);
        g.ellipsoid({at(9.4f),0,.60f},{.15f,.11f,.09f},glass(0xb23222,.3f),12,6);
        g.ellipsoid({at(29.78f),0,4.66f},{.09f,.05f,.05f},lit(0xf4f6ff,1.2f),10,5);
    }

    // Twin nose wheels that fold forward, and two wheels in line on each side that ride straight up into the sponson.
    // A hinge eight metres behind turns the climb of a metre into a few degrees.
    constexpr float far=8;
    plane.legs={{{at(3.45f),0,1.42f},1.52f,{}},{{-far,-2.17f,.71f},.112f,{}},{{-far,2.17f,.71f},.112f,{}}};
    truck({plane.legs[0].mesh},{1.42f,.49f,.33f,1,0,.58f,.09f,0xfff6de},0,detail);
    for (std::size_t i : {1u,2u}) for (float x : {.745f,-.745f}) {
        Geo leg=Geo{plane.legs[i].mesh}.local(V3{far+x,0,0});
        tire(leg,{0,0,0},.71f,.50f,detail);
        const float inside=i==1 ? 1.f : -1.f;
        if (detail==2) continue; // The sponson hides the struts.
        leg.tube({0,inside*.30f,0},{0,inside*.30f,1.5f},.085f,Pale,detail ? 5 : 14,!detail);
        leg.tube({0,inside*.30f,.35f},{0,inside*.30f,1.52f},.12f,Alloy,detail ? 5 : 14,!detail);
        leg.tube({0,inside*.36f,0},{0,-inside*.12f,0},.09f,Alloy,detail ? 5 : 10);
    }
}

constinit const Fittings HerculesFit{
    .lamp={9.8f,0,1.1f},.jets={{}},.nozzle=0,
    .tip={1.1f,20.32f,5.18f},.tail={-16.68f,0,4.66f},
    .eye={10.2f,.0f,3.62f},.main={0,2.17f,1.7f},.noseRadius=.49f,.mainRadius=.71f,.halfWidth=0,
    .paint=0x5c665d,.burner=0,.draw=hercules,.muzzle={2.99f,14.24f,4.99f},
    .nose={9.65f,0,1.42f},
    .props={{{{4.42f,5.08f,4.02f},2.055f,.48f,4},{{4.42f,10.24f,4.22f},2.055f,.48f,4}}},.coats={0xe2571f,0x2b1d3a,0xe0932a,0x1d5a58},.crew=false,
};

} // namespace night

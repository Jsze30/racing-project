#include "NSAirwork.h"

namespace night {
namespace {
using namespace airwork;

// Harbour ferry with a boat for a body. The gull wing lifts both turboprops clear of the spray, floats on tall struts
// steady the tips, and the main wheels swing up into the sides of the hull.
// Afloat the water stands 1.02 m above the bottom of the wheels, at the chine, .47 m up the keel.
constexpr float Step=.15f,TailStep=-3.6f,Shoulder=.62f,Chine=.75f;
constexpr V3 Nacelle{0,2.15f,3.78f};
constexpr float FloatY=7.9f,BayTop=2.0f;
constexpr Mat Seat{0x6d4a35,.8f}, Lining{0x8a8478,.8f}, Shell{0x262b2f,.62f}, Bay{0x6f7d70,.7f};

struct Scheme {RGB bottom,stripe,trim; std::string_view house,mark; RGB ink;};
constexpr std::array<Scheme,LiveryCount> Schemes{{
    {0x1d5a58,0xc4472b,0x1d5a58,"SALTGLASS FERRY","PS-PTL",0x1d5a58},
    {0x1c2f45,0xf2efe6,0xf2efe6,"BAY RESCUE","PS-911",0xf2efe6},
    {0x7d1f28,0xd0a44c,0xd0a44c,"VESPER ISLANDS","PS-VSI",0xe2c37e},
    {0x8e979c,0xb8232a,0xb8232a,"RIMEHOOK","PS-RHK",0x20262b},
    {0xe9dfc4,0xe8842c,0xe8842c,"KILN FREIGHT","PS-KLN",0xe9dfc4}
}};

struct Lines {float beam,crown,widest,chine;};
Lines lines(float x) {
    return {section(x,{{-7.3f,.06f},{-5.5f,.30f},{-3.5f,.58f},{-1.2f,.86f},{.15f,.95f},{2.5f,.95f},{4.2f,.82f},{5.6f,.56f},{6.5f,.27f},{6.88f,.09f},{7,.008f}}),
            section(x,{{-7.3f,2.64f},{-5,2.68f},{-2.6f,2.80f},{-.8f,2.94f},{1.3f,2.99f},{2.3f,2.93f},{3.6f,2.27f},{5,2.0f},{6.2f,1.70f},{6.88f,1.42f},{7,1.355f}}),
            section(x,{{-7.3f,2.42f},{-5,2.24f},{-2.6f,1.90f},{0,1.66f},{3.6f,1.58f},{5.6f,1.52f},{7,1.35f}}),
            section(x,{{-7.3f,2.2f},{-5.5f,1.95f},{-3,1.42f},{-.5f,1.07f},{.15f,1.0f},{2.5f,1.0f},{4.5f,1.12f},{6,1.29f},{7,1.345f}})};
}
float keelLine(float x,bool fore) {
    return fore ? section(x,{{.15f,.55f},{2.5f,.56f},{4.2f,.70f},{5.6f,.97f},{6.5f,1.20f},{7,1.34f}})
                : section(x,{{-7.3f,2.14f},{-5.5f,1.74f},{-3.6f,1.30f},{-2,1.0f},{.15f,.73f}});
}
// v runs from the crown (0) round the shoulder (.62) down the flank to the chine (.75). The bottom has its own skin.
V3 topside(float x,float v) {
    const Lines l=lines(x);
    if (v>=Shoulder) {const float t=(v-Shoulder)/(Chine-Shoulder); return {x,l.beam*lerp(.965f,1.f,t),lerp(l.widest,l.chine,t)};}
    const V2 d=dir(.5f*Pi*v/Shoulder);
    constexpr float fold=2/2.5f;
    return {x,v<=0 ? 0.f : .965f*l.beam*std::pow(std::abs(d.y),fold),l.widest+(l.crown-l.widest)*std::pow(std::abs(d.x),fold)};
}
V3 bottom(float x,float t,bool fore) { // From the chine (0) to the keel (1), hollow like a planing hull.
    const Lines l=lines(x);
    return {x,l.beam*(1-t),lerp(l.chine,keelLine(x,fore),t)+.055f*l.beam*std::sin(Pi*t)};
}
float height(float x,float z) { // The v at which the topsides pass a height.
    const Lines l=lines(x);
    if (z<l.widest) return lerp(Shoulder,Chine,sat((l.widest-z)/(l.widest-l.chine)));
    return Shoulder*std::acos(std::pow(sat((z-l.widest)/(l.crown-l.widest)),1.25f))*2/Pi;
}
float sill(float x) {return 2.31f-.085f*(x-2);}

float lift(float y) {return section(y,{{0,2.93f},{.7f,2.98f},{1.45f,3.24f},{2.15f,3.46f},{3.1f,3.54f},{9.5f,3.74f}});}
V3 wing(float y,float v,float side) {
    const float lead=section(y,{{0,1.25f},{3.2f,1.2f},{8.6f,.86f},{9.2f,.66f},{9.44f,.36f},{9.5f,.12f}});
    const float rear=section(y,{{0,-.68f},{3.2f,-.64f},{8.6f,-.44f},{9.2f,-.42f},{9.44f,-.36f},{9.5f,-.26f}});
    return airfoil({lead,y,lift(y)},lead-rear,.155f*(lead-rear),unit(V2{.1f,lift(y+.05f)-lift(std::max(0.f,y-.05f))}),v,side,.6f);
}
V3 fin(float z,float v,float side) {
    const float lead=section(z,{{2.55f,-3.9f},{2.85f,-4.75f},{3.2f,-5.55f},{4.85f,-6.62f},{5.02f,-6.85f},{5.1f,-7.1f}});
    const float rear=section(z,{{2.55f,-7.28f},{4.85f,-7.72f},{5.02f,-7.72f},{5.1f,-7.62f}});
    return airfoil({lead,0,z},lead-rear,std::min(.24f,.11f*(lead-rear)),{0,1},v,side);
}
V3 tailplane(float y,float v,float side) {
    const float lead=section(y,{{0,-5.72f},{2.7f,-6.2f},{3,-6.36f},{3.12f,-6.6f}}),rear=section(y,{{0,-7.32f},{2.7f,-7.22f},{3,-7.16f},{3.12f,-7.0f}});
    return airfoil({lead,y,3.42f+.06f*y},lead-rear,.10f*(lead-rear),unit(V2{1,.06f}),v,side);
}

// The line of the glass runs out slowly before and behind it, so the skin around the windscreen keeps its curve.
float glassLine(float x) {
    const float at=clamp(x,1.7f,3.5f);
    return height(at,sill(at))*smooth(.45f,1.7f,x)*(1-smooth(3.5f,5,x));
}
float crownLine(float x) {return x>2.44f ? 1-smooth(3.5f,5,x) : 0.f;}

void hull(Geo g,Geo f,Mat paint,const Scheme& s,int livery,int detail) {
    const Mat under=enamel(s.bottom),stripe=enamel(s.stripe),view=detail ? glass() : clear(92);
    constexpr std::array<float,17> cuts{-7.3f,-5.2f,-3.4f,-1.4f,-.45f,-.43f,.43f,.45f,1.75f,2.32f,2.41f,2.46f,3.46f,3.56f,5,6.4f,7};
    constexpr std::array<float,8> far{-7.3f,-3.4f,-.46f,1.75f,2.46f,3.46f,5.4f,7};
    constexpr std::array<int,7> stand{0,2,7,8,11,13,15};
    const auto level=[&](int j,float x) {
        const float glaze=glassLine(x);
        float high=1.66f+.95f*smooth(-1,-7,x),wide=.13f;
        if (livery==0) wide=.08f;
        if (livery==1) {high=1.95f+.6f*smooth(0,-7,x); wide=.30f;}
        if (livery==2) wide=.045f;
        if (livery==3) {high=2.02f+.62f*smooth(0,-7,x)-.25f*smooth(3,7,x); wide=.20f*smooth(-7.5f,2,x)+.03f;}
        const bool at=detail<2 && std::abs(x)<.44f;
        const float a=std::max(height(x,high),glaze+.01f),b=std::min(Chine-.002f,std::max(height(x,high-wide),a+.004f));
        switch (j) {
            case 0: return 0.f;
            case 1: return .022f*crownLine(x);
            case 2: return std::max(glaze,.023f*crownLine(x));
            case 3: return at ? height(x,BayTop) : a;
            case 4: return at ? Chine-.002f : b;
            default: return Chine;
        }
    };
    // The low lines give way to the wheel well amidships, so the stripe is laid over there.
    plates(g,topside,detail<2 ? std::span<const float>{cuts} : std::span<const float>{far},5,level,detail==0 ? .22f : detail==1 ? 1.1f : 6,detail==0 ? 42 : detail==1 ? 16 : 6,[&](int i,int j)->const Mat* {
        if (detail==2) i=stand[std::size_t(i)];
        if (i==4 || i==6) return j<3 ? &paint : &Pale;
        if (i==5) return j==3 ? nullptr : j<3 ? &paint : &under;
        if (j==1 && (i==8 || i==11)) return &view;
        return j<3 ? &paint : j==3 ? &stripe : livery==0 || livery==4 ? &under : &paint;
    });
    const int across=detail==0 ? 7 : detail==1 ? 3 : 1;
    const auto plank=[&](float a,float b,bool fore,float from,float to) {
        const int n=std::max(1,int(std::ceil((b-a)/(detail==0 ? .25f : detail==1 ? .9f : 4.f))));
        skin(g,under,n,across,[&](float u,float v){const float x=lerp(a,b,u); return bottom(x,lerp(from,to,v),fore);});
    };
    plank(-7.3f,TailStep,false,0,1); plank(TailStep,Step,false,0,1); plank(Step,3.2f,true,0,1);
    if (detail<2) skin(g,under,detail ? 2 : 7,across,[&](float u,float v){const float x=lerp(3.2f,4.75f,u); return bottom(x,v*(1-.2f/lines(x).beam),true);});
    else plank(3.2f,4.75f,true,0,1);
    plank(4.75f,7,true,0,1);
    skin(g,under,across,1,[&](float u,float v){return lerp(bottom(Step,u,true),bottom(Step,u,false),v);},true); // Main step.
    for (int i=0;i<(detail ? 4 : 10);++i) { // Blunt stern under the rudder.
        const int n=detail ? 4 : 10;
        g.tri({-7.3f,0,2.4f},topside(-7.3f,Chine*i/n),topside(-7.3f,Chine*(i+1)/n),under);
    }
    g.tri({-7.3f,0,2.4f},bottom(-7.3f,0,false),bottom(-7.3f,1,false),under);
    if (detail==2) {
        overlay(g,lit(0xffd9a0,.7f),topside,false,{-2.5f,height(-1,2.58f)},{1.6f,height(0,2.32f)},2,1,.02f);
        return;
    }
    // Wells: one box for each main wheel, painted like the hull, one under the flight deck for the nose wheel.
    const Mat lined{tint(paint.color,.78f),.6f};
    const auto edge=[&](float x,float v){return topside(x,lerp(height(x,BayTop),Chine-.002f,v));};
    const auto inner=[&](float x,float v){return V3{x,.60f,edge(x,v).z};};
    const int m=detail ? 3 : 8;
    skin(g,lined,m,m,[&](float u,float v){return inner(lerp(-.43f,.43f,u),v);});
    for (float x : {-.43f,.43f}) skin(g,lined,2,m,[&](float u,float v){return lerp(inner(x,v),edge(x,v),u);},x<0);
    skin(g,lined,m,1,[&](float u,float v){const float x=lerp(-.43f,.43f,u); return lerp(inner(x,0),edge(x,0),v);},true);
    skin(g,lined,m,1,[&](float u,float v){const float x=lerp(-.43f,.43f,u); return lerp(inner(x,1),edge(x,1),v);});
    const auto sole=[&](float x,float y){return bottom(x,1-y/lines(x).beam,true).z;}; // The nose bay ends on the skin of the bottom.
    const float x0=3.2f,x1=4.75f,y1=.2f,roof=1.665f;
    g.quad({x0,0,roof},{x0,y1,roof},{x1,y1,roof},{x1,0,roof},Bay);
    g.quad({x0,0,sole(x0,0)},{x0,y1,sole(x0,y1)},{x0,y1,roof},{x0,0,roof},Bay);
    g.quad({x1,y1,sole(x1,y1)},{x1,0,sole(x1,0)},{x1,0,roof},{x1,y1,roof},Bay);
    skin(g,Bay,detail ? 2 : 6,1,[&](float u,float v){const float x=lerp(x0,x1,u); return V3{x,y1,lerp(sole(x,y1),roof,v)};});
    // Round-cornered windows, warm inside.
    for (float x : {1.42f,.80f,-.88f,-1.52f,-2.14f}) {
        const float v=height(x,2.47f);
        pane(g,topside,false,{x,v},{.215f,.235f},Alloy,detail ? 10 : 26,.007f);
        pane(g,topside,false,{x,v},{.182f,.202f},x==-1.52f ? lit(0x6b4e30,.5f) : lit(0xffd9a4,1.2f),detail ? 10 : 26,.013f);
    }
    if (detail) return;
    const Mat cut{0x3a4146,.6f},bar{0x22272b,.5f};
    // Spray rail along the forward chine, both faces, then seams, rivets and hatches.
    for (float lower : {0.f,.006f}) skin(g,Alloy,30,1,[&](float u,float v){const V3 p=bottom(lerp(.3f,6.2f,u),0,true); return p+V3{0,.07f*v,-.045f*v-lower*(1-v)};},lower>0);
    for (float x : {-6.3f,-5.2f,-4.2f,-3.0f,-2.6f,1.9f,3.7f,4.6f,5.6f}) {
        seam(g,topside,false,{x,.01f},{x,Chine-.005f},.009f,cut,.005f);
        for (int i=0;i<20;++i) pane(g,topside,false,{x+.035f,.03f+.034f*i},{.006f,.006f},Alloy,5,.006f);
    }
    for (bool fore : {true,false}) {
        const auto low=[&](float x,float t){return bottom(x,t,fore);};
        for (float x : fore ? std::initializer_list<float>{.9f,1.7f,2.5f,5.1f,5.8f} : std::initializer_list<float>{-.8f,-1.7f,-2.6f,-4.6f}) seam(g,low,false,{x,.03f},{x,.97f},.009f,cut,.005f);
    }
    seam(g,topside,false,{-6.8f,height(-4,2.2f)},{1.7f,height(1,2.2f)},.007f,cut,.005f);
    hatch(g,topside,false,{4.75f,0},{5.45f,.22f},.012f); // Bow hatch, bollard and fender.
    f.tube({5.7f,0,1.84f},{5.7f,0,1.98f},.03f,Alloy,10); f.tube({5.7f,-.12f,1.965f},{5.7f,.12f,1.965f},.02f,Alloy,10);
    f.ellipsoid({6.93f,0,1.36f},{.12f,.11f,.09f},rubber(),16,8);
    // Frames of the windscreen.
    for (float x : {2.46f,2.97f,3.46f}) seam(g,topside,false,{x,.022f},{x,height(x,sill(x))},.034f,bar,.008f);
    seam(g,topside,false,{2.46f,.022f},{3.46f,.022f},.024f,bar,.008f);
    seam(g,topside,false,{2.46f,height(2.46f,sill(2.46f))},{3.46f,height(3.46f,sill(3.46f))},.034f,bar,.008f);
    for (auto [a,b] : {std::pair{V2{1.75f,.0f},V2{2.32f,.0f}}}) {
        const float t0=height(a.x,sill(a.x)),t1=height(b.x,sill(b.x));
        seam(g,topside,false,{a.x,t0},{b.x,t1},.03f,bar,.008f); seam(g,topside,false,{a.x,.24f},{a.x,t0},.03f,bar,.008f);
    }
}

void deck(Geo g,Geo f) {
    // Lining with the same openings, seats, panel and overhead throttles.
    constexpr std::array<float,8> cuts{1.55f,1.75f,2.32f,2.41f,2.46f,3.46f,3.56f,3.9f};
    const auto wall=[](float x,float v){V3 p=topside(x,v); const V3 c{x,0,1.9f}; return p+unit(c-p)*.012f;};
    plates(g,wall,cuts,4,[](int j,float x) {
        const float glaze=glassLine(x);
        return j==0 ? 0.f : j==1 ? .022f*crownLine(x) : j==2 ? std::max(glaze,.023f*crownLine(x)) : Chine;
    },.3f,26,[](int i,int j)->const Mat* {return j==1 && (i==1 || i==4) ? nullptr : &Lining;},true);
    f.quad({1.6f,-.9f,1.68f},{3.9f,-.8f,1.68f},{3.9f,.8f,1.68f},{1.6f,.9f,1.68f},Shell);
    for (int i=0;i<16;++i) { // Bulkheads that fit the hull.
        const float a=Chine*i/16,b=Chine*(i+1)/16;
        g.tri({1.6f,0,1.5f},wall(1.6f,b),wall(1.6f,a),Lining);
        g.tri({3.75f,0,1.5f},wall(3.75f,a),wall(3.75f,b),Shell);
    }
    f.beam({3.10f,0,2.12f},{3.55f,0,2.10f},1.25f,.05f,Ink);
    for (float y : {-.40f,0.f,.40f}) f.box({3.10f,y,1.98f},{.03f,.32f,.20f},lit(y==0 ? 0x3aa27a : 0x2d86a8,.9f));
    f.beam({3.1f,0,1.75f},{2.3f,0,1.72f},.24f,.22f,Shell);
    for (float y : {-.42f,.42f}) {
        chair(f.local(V3{2.28f,y,1.92f}),.44f,Seat,Shell,0); f.box({2.28f,y,1.64f},{.34f,.28f,.1f},Shell);
        f.tube({3.05f,y,1.9f},{2.86f,y,1.98f},.016f,Shell,8); f.torus({2.85f,y,2.0f},unit(V3{1,0,-.3f}),.11f,.012f,rubber(),18,6);
    }
}

void wings(Aircraft& plane,Geo g,Geo f,Mat paint,const Scheme& s,int livery,int detail) {
    const Mat trim=enamel(s.trim),under=paint,tail=livery==0 || livery==4 ? trim : paint;
    const int chord=detail==0 ? 14 : detail==1 ? 6 : 2,flap=detail==0 ? 6 : 2;
    const auto n=[&](float a,float b){return std::max(1,int(std::ceil((b-a)/(detail==0 ? .2f : detail==1 ? .7f : 3.f))));};
    if (detail==2) {
        panelled(g,wing,0,2.15f,1.f,2,2,paint,under); panelled(g,wing,2.15f,8.7f,1.f,1,2,paint,under); panelled(g,wing,8.7f,9.5f,1.f,1,2,trim,trim);
        wingtip(g,wing,9.5f,{0,.012f,0},2,trim);
        panelled(f,fin,2.55f,5.1f,1.f,3,2,tail,tail); panelled(g,tailplane,0,3.12f,1.f,1,2,paint,paint);
        return;
    }
    panelled(g,wing,0,.95f,1.f,n(0,.95f),chord,paint,under);
    panelled(g,wing,.95f,1.75f,1.f,n(.95f,1.75f)+1,chord,paint,under);
    panelled(g,wing,1.75f,2.6f,1.f,n(1.75f,2.6f)+1,chord,paint,under);
    panelled(g,wing,2.6f,5.6f,.72f,n(2.6f,5.6f),chord,paint,under);
    panelled(g,wing,5.6f,8.5f,.74f,n(5.6f,8.5f),chord,paint,under);
    panelled(g,wing,8.5f,9.5f,1.f,detail ? 3 : 10,chord,trim,trim);
    wingtip(g,wing,9.5f,{0,.012f,0},detail ? 4 : 10,trim);
    control(plane,wing,2.6f,5.6f,.72f,{.flap=-.7f},n(2.6f,5.6f),flap,paint,under); mirrorPart(plane);
    control(plane,wing,5.6f,8.5f,.74f,{.aileron=.38f,.flap=-.15f},n(5.6f,8.5f),flap,paint,under); mirrorPart(plane);
    panelled(f,fin,2.55f,3.62f,1.f,detail ? 3 : 10,chord,tail,tail);
    panelled(f,fin,3.62f,4.82f,.62f,detail ? 2 : 8,chord,tail,tail);
    panelled(f,fin,4.82f,5.1f,1.f,detail ? 2 : 6,chord,trim,trim);
    wingtip(f,fin,5.1f,{0,0,.012f},detail ? 4 : 10,trim);
    control(plane,fin,3.62f,4.82f,.62f,{.rudder=.45f},detail ? 2 : 8,flap,tail,tail);
    panelled(g,tailplane,0,.20f,1.f,1,chord,paint,paint);
    panelled(g,tailplane,.20f,2.65f,.60f,n(.2f,2.65f),chord,paint,paint);
    panelled(g,tailplane,2.65f,3.12f,1.f,detail ? 2 : 6,chord,trim,trim);
    wingtip(g,tailplane,3.12f,{0,.012f,0},detail ? 4 : 8,trim);
    control(plane,tailplane,.20f,2.65f,.60f,{.elevator=.42f},n(.2f,2.65f),flap,paint,paint); mirrorPart(plane);
    if (detail) return;
    const Mat cut{0x3a4146,.6f};
    for (float side : {1.f,-1.f}) {
        const auto face=[&](float y,float v){return wing(y,v,side);};
        for (float c : {.14f,.45f}) for (int i=0;i<8;++i) seam(g,face,side<0,{lerp(2.8f,8.6f,i/8.f),chordwise(c)},{lerp(2.8f,8.6f,(i+1)/8.f),chordwise(c)},.008f,cut,.005f);
        for (float y : {3.6f,4.6f,5.6f,6.6f,7.6f}) {
            seam(g,face,side<0,{y,.10f},{y,chordwise(.70f)},.008f,cut,.005f);
            for (int i=0;i<14;++i) pane(g,face,side<0,{y+.035f,lerp(.14f,chordwise(.68f),i/13.f)},{.005f,.005f},Alloy,5,.005f);
        }
        const auto blade=[&](float z,float v){return fin(z,v,side);};
        seam(f,blade,side<0,{3.6f,.24f},{4.8f,.28f},.008f,cut,.005f); seam(f,blade,side<0,{3.62f,.05f},{3.62f,.6f},.008f,cut,.005f);
    }
    const auto top=[](float y,float v){return wing(y,v,1);};
    overlay(g,Mat{0x34393c,.9f},top,false,{.55f,chordwise(.12f)},{1.25f,chordwise(.72f)},5,8,.007f);
    for (float y : {6.4f,7.2f,8.2f}) {const V3 p=wing(y,1,1); g.tube(p,p-V3{.2f,0,0},.005f,Dark,5);}
}

void nacelles(Aircraft& plane,Geo g,Mat paint,const Scheme& s,int livery,int detail) {
    const auto pod=loft([](float x) {
        return Ring{section(x,{{-1.75f,.004f},{-1.1f,.22f},{-.2f,.36f},{1,.385f},{1.7f,.34f},{1.95f,.27f}}),
                    section(x,{{-1.75f,3.564f},{-1,3.92f},{0,4.14f},{1,4.17f},{1.7f,4.10f},{1.95f,4.04f}}),
                    section(x,{{-1.75f,3.56f},{0,3.74f},{1.95f,3.76f}}),
                    section(x,{{-1.75f,3.556f},{-1,3.42f},{0,3.34f},{1,3.32f},{1.7f,3.36f},{1.95f,3.48f}}),2.5f};
    });
    Geo at=g.local(V3{0,Nacelle.y,0});
    const Mat cowl=livery==3 || livery==1 ? enamel(s.trim) : paint;
    const int n=detail==0 ? 18 : detail==1 ? 6 : 3,m=detail==0 ? 16 : detail==1 ? 8 : 4;
    for (float side : {1.f,-1.f}) {
        const auto half=[&](float x,float v){V3 p=pod(x,v); p.y*=side; return p;};
        skin(at,cowl,n,m,[&](float u,float v){return half(lerp(-1.75f,1.95f,u),v);},side<0);
        skin(at,Shell,1,m,[&](float u,float v){return lerp(half(1.95f,v),V3{1.97f,0,3.76f},u);},side<0);
        if (detail==2) continue;
        // Exhaust stub with its burnt lip and soot.
        const V3 e=half(.62f,.42f),out=unit(V3{-.8f,side*.8f,.12f});
        at.tube(e-out*.12f,e+out*.16f,.085f,Hot,detail ? 8 : 18,false);
        at.tube(e+out*.158f,e+out*.10f,.073f,Mat{0x0a0b0c,.9f},detail ? 8 : 18);
        overlay(at,Mat{0x2a2826,.9f},half,side<0,{.36f,.36f},{-.75f,.47f},4,2,.005f);
        if (detail) continue;
        for (float x : {1.62f,.9f,-.5f}) seam(at,half,side<0,{x,.02f},{x,.70f},.009f,Ink,.005f);
        hatch(at,half,side<0,{.98f,.12f},{1.54f,.40f},.010f);
        for (int i=0;i<5;++i) slab(at,Shell,half,side<0,{-.15f-.10f*i,.18f},{-.10f-.10f*i,.32f},1,3,.012f);
    }
    if (detail<2) { // Chin intake for air and oil.
        const int k=detail ? 10 : 24;
        const auto scoop=[&](float x,float a,float r){const V2 d=dir(Tau*a); return V3{x,.21f*r*d.x,3.38f+.10f*r*d.y+.03f*(1.98f-x)};};
        skin(at,cowl,3,k,[&](float u,float v){return scoop(lerp(1.1f,2.0f,u),v,section(u,{{0,.7f},{.5f,1.0f},{1,1}}));},true);
        skin(at,Alloy,2,k,[&](float u,float v){return scoop(2.0f+.02f*std::sin(Pi*u),v,lerp(1.f,.84f,u));},true);
        skin(at,Dark,1,k,[&](float u,float v){return scoop(lerp(2.0f,1.6f,u),v,.84f);},true);
        skin(at,Dark,1,k,[&](float u,float v){return scoop(1.6f,v,.84f*(1-u)+.001f);},true);
    }
    for (float side : {-1.f,1.f}) {
        Propeller p=PetrelFit.props[0];
        auto& prop=plane.props.emplace_back(Aircraft::Prop{{p.hub.x,side*p.hub.y,p.hub.z},side,{}});
        p.turn=side;
        propeller({prop.mesh},p,detail);
        lathe({prop.mesh},enamel(s.stripe),detail==0 ? 14 : detail==1 ? 5 : 2,detail==0 ? 28 : detail==1 ? 12 : 6,[](float u) {
            return V2{lerp(-.15f,.46f,u),section(u,{{0,.255f},{.3f,.25f},{.6f,.185f},{.88f,.075f},{1,.004f}})};
        });
    }
}

void outrigger(Geo g,Mat paint,const Scheme& s,int detail) {
    const Mat under=enamel(s.bottom),stripe=enamel(s.stripe);
    const auto shape=[](float x,float v) { // A small planing hull of its own.
        const float half=section(x,{{-1.25f,.004f},{-.6f,.17f},{.15f,.25f},{.75f,.23f},{1.2f,.10f},{1.32f,.01f}});
        const float up=section(x,{{-1.25f,1.424f},{0,1.60f},{.8f,1.57f},{1.32f,1.44f}}),mid=section(x,{{-1.25f,1.42f},{0,1.36f},{1.32f,1.42f}});
        const float low=section(x,{{-1.25f,1.416f},{-.4f,1.14f},{.2f,1.04f},{.8f,1.10f},{1.32f,1.40f}});
        if (v<.6f) {const V2 d=dir(.5f*Pi*v/.6f); return V3{x,v<=0 ? 0.f : half*std::pow(d.y,.8f),mid+(up-mid)*std::pow(std::max(0.f,d.x),.8f)};}
        const float t=(v-.6f)/.4f;
        return V3{x,half*(1-t),lerp(mid,low,t)+.02f*std::sin(Pi*t)};
    };
    Geo at=g.local(V3{0,FloatY,0});
    constexpr std::array<float,3> cuts{-1.25f,.15f,1.32f};
    for (float side : {1.f,-1.f}) {
        const auto half=[&](float x,float v){V3 p=shape(x,v); p.y*=side; return p;};
        plates(at,half,cuts,4,[&](int j,float){return std::array<float,5>{0,detail ? .6f : .47f,detail ? .6f : .53f,.6f,1}[std::size_t(j)];},detail==0 ? .14f : detail==1 ? .5f : 3,detail==0 ? 18 : detail==1 ? 7 : 3,[&](int,int j)->const Mat* {return j==3 ? &under : detail && j ? nullptr : j==1 ? &stripe : &paint;},side<0);
    }
    const V3 low{0,FloatY,1.52f};
    const int k=detail==0 ? 14 : detail==1 ? 7 : 4;
    const auto lower=[&](float x){return wing(FloatY,chordwise((.90f-x)/1.36f),-1)+Up*.03f;};
    faired(g,low+V3{.45f,0,0},lower(.42f),.17f,.06f,paint,k); faired(g,low+V3{-.42f,0,0},lower(-.12f),.17f,.06f,paint,k);
    if (detail==2) return;
    const V3 brace=wing(FloatY-1.5f,chordwise(.45f),-1)+Up*.03f;
    faired(g,low+V3{.05f,-.05f,.03f},brace,.12f,.045f,paint,k);
    g.tube(low+V3{.45f,0,.05f},lower(-.12f),.006f,Alloy,5); g.tube(low+V3{-.42f,0,.05f},lower(.42f),.006f,Alloy,5);
}

void gear(Aircraft& plane,Mat paint,Mat under,int detail) {
    const int n=detail==0 ? 16 : detail==1 ? 8 : 4;
    const auto wheel=[&](Geo g,V3 at,float r,float w) {
        if (detail==2) g.tube(at-V3{0,.5f*w,0},at+V3{0,.5f*w,0},r,rubber(),7); else tire(g,at,r,w,detail);
    };
    auto& nose=plane.legs.emplace_back(Aircraft::Leg{PetrelFit.nose,-.5f*Pi,{}});
    {
        Geo g{nose.mesh};
        const V3 hub{0,0,PetrelFit.noseRadius-PetrelFit.nose.z};
        g.tube({0,-.17f,0},{0,.17f,0},.04f,Alloy,n); g.tube({0,0,.05f},hub+Up*.33f,.06f,Pale,n);
        g.beam(hub+V3{0,-.10f,.32f},hub+V3{0,.10f,.32f},.08f,.05f,Alloy);
        for (float t : {-1.f,1.f}) g.beam(hub+V3{0,t*.095f,.32f},hub+V3{0,t*.095f,-.03f},.065f,.03f,Alloy);
        if (detail<2) {g.tube({-.42f,0,.05f},hub*.5f,.028f,Pale,n); g.tube({.05f,0,-.42f},{.15f,0,-.42f},.075f,Dark,n); g.tube({.15f,0,-.42f},{.156f,0,-.42f},.062f,lit(0xfff6de,3),n);}
        wheel(g,hub,PetrelFit.noseRadius,.15f);
    }
    for (float s : {-1.f,1.f}) { // Half a turn about a fore and aft hinge puts the wheel flat into the hull's side.
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{{0,s*PetrelFit.main.y,PetrelFit.main.z},-Pi,{},{s,0,0}});
        Geo g{leg.mesh};
        const V3 hub{0,s*.18f,PetrelFit.mainRadius-PetrelFit.main.z};
        g.tube({-.36f,0,0},{.36f,0,0},.045f,Alloy,n);
        g.tube({.26f,0,0},hub+V3{.02f,-s*.13f,.02f},.045f,Pale,n); g.tube({-.26f,0,0},hub+V3{-.02f,-s*.13f,.02f},.045f,Pale,n);
        g.tube(hub-V3{0,s*.18f,0},hub,.05f,Alloy,n);
        wheel(g,hub,PetrelFit.mainRadius,.24f);
        if (detail==2) continue;
        // This cover ends up outside, flush with the topsides.
        const V3 face=hub-V3{0,s*.135f,0};
        g.cone(face,face-V3{0,s*.03f,0},.375f,.34f,paint,detail ? 12 : 30);
        if (!detail) for (int i=0;i<6;++i) {const V2 d=dir(Tau*i/6)*.29f; g.tube(face+V3{d.x,-s*.028f,d.y},face+V3{d.x,-s*.036f,d.y},.014f,Alloy,6);}
    }
    if (detail==2) return;
    const auto z=[](float x){return bottom(x,1-.2f/lines(x).beam,true).z;};
    shutter(plane,{3.21f,.197f,z(3.21f)},{1.53f,0,z(4.74f)-z(3.21f)},{0,-.195f,keelLine(4,true)-z(4)},1.5f,under,Bay); mirrorPart(plane);
}
} // namespace

void petrel(Aircraft& plane,Mat paint,int livery,int detail) {
    const Scheme& s=Schemes[std::size_t(livery)];
    Geo f{plane.body};
    Mesh half;
    Geo g{half};
    hull(g,f,paint,s,livery,detail);
    if (!detail) deck(g,f);
    wings(plane,g,f,paint,s,livery,detail);
    nacelles(plane,g,paint,s,livery,detail);
    outrigger(g,paint,s,detail);
    mirrorBody(f,half);
    gear(plane,paint,enamel(s.bottom),detail);
    for (float side : {-1.f,1.f}) f.ellipsoid({.22f,side*9.49f,3.74f},{.11f,.035f,.04f},glass(side>0 ? 0x148367 : 0xb32c26,.36f),detail ? 6 : 14,detail ? 4 : 8);
    if (detail==2) return;
    const auto left=[](float x,float v){V3 p=topside(x,v); p.y=-p.y; return p;};
    const Mat ink{s.ink,.4f};
    for (int side=0;side<2;++side) {
        const float d=side ? -1.f : 1.f;
        const auto write=[&](V2 at,float along,float rise,std::string_view text,int bands) {
            side ? script(f,left,true,at,{d*along,0},{0,-rise},text,ink,bands,.009f) : script(f,topside,false,at,{d*along,0},{0,-rise},text,ink,bands,.009f);
        };
        write({-3.9f,height(-3.9f,livery==3 ? 2.62f : 2.45f)},.17f,.085f,s.mark,2);
        if (!detail) write({4.45f,height(4.45f,1.80f)},.115f,.055f,s.house,2);
        const V3 at=wing(6.6f,chordwise(.36f),side ? -1.f : 1.f)+Up*(side ? -.012f : .012f);
        f.text({at.x,d*at.y,at.z},{0,d,.03f},{1,0,0},s.mark,.66f,ink,.62f);
    }
    if (detail) return;
    // Boarding hatch on the left, aerials, beacon, pitot and wipers.
    const float a=height(-2.95f,2.62f),b=height(-2.95f,1.72f);
    for (float x : {-3.3f,-2.62f}) seam(f,left,true,{x,a},{x,b},.012f,Ink,.007f);
    for (float v : {a,b}) seam(f,left,true,{-3.3f,v},{-2.62f,v},.012f,Ink,.007f);
    f.beam({-1.6f,0,2.86f},{-1.85f,0,3.24f},.20f,.02f,Pale);
    f.tube({-.2f,0,3.12f},{-6.5f,0,4.82f},.005f,Dark,4,false);
    f.ellipsoid({-.3f,0,3.12f},{.10f,.07f,.07f},lit(0xff3422,1.1f),12,7);
    f.ellipsoid({-7.74f,0,4.7f},{.05f,.03f,.04f},lit(0xf4f6ff,1.2f),10,6);
    f.tube({5.9f,.30f,1.76f},{6.35f,.34f,1.78f},.012f,Alloy,8);
    for (float y : {-.2f,.2f}) f.beam({3.50f,y,2.34f},{3.05f,y+.12f,2.60f},.014f,.014f,Dark);
}

constinit const Fittings PetrelFit{
    .lamp={4.6f,0,.95f},.jets={{}},.nozzle=0,
    .tip={.22f,9.49f,3.74f},.tail={-7.74f,0,4.7f},
    .eye={2.62f,0,2.52f},.main={0,1.0f,.98f},.noseRadius=.27f,.mainRadius=.38f,.halfWidth=0,
    .paint=0xe9e2d0,.burner=0,.draw=petrel,.muzzle={1.42f,5.70f,3.63f},
    .nose={4.6f,0,1.38f},.props={{{{2.10f,Nacelle.y,3.76f},1.38f,.25f,5,1,false,0x1b1e22,0xe8e4d8}}},
    .coats={0xe2601f,0x152238,0xbfc6ca,0x2d6b62},.crew=false,
};

} // namespace night

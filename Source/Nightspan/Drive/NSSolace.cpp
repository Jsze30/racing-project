#include "NSAirwork.h"

namespace night {
namespace {
using namespace airwork;

// Private supersonic jet for eight. An ogee wing under a waisted body, two mixed-flow engines on top of the wing where
// their noise stays above it, and a small tailplane on the tip of the fin, clear of the jets.
// Stations below count from the middle of the drawing. The finished craft moves ahead by Shift to stand on its main wheels.
constexpr float Shift=3.6f;
constexpr V3 Engine{-2.75f,2.08f,3.56f};
constexpr float Length=5.1f,Radius=.70f;
constexpr Mat Leather{0xb59f82,.7f}, Lining{0x55524e,.8f}, Shell{0x23272c,.62f}, Bay{0x9aa49c,.6f};

struct Scheme {RGB belly,line,tail; std::string_view house,mark; RGB ink;};
constexpr std::array<Scheme,LiveryCount> Schemes{{
    {0xc9c6bf,0xa9783c,0xe9e7e2,"SOLACE","PS-SLC",0x2a3440},
    {0x10151f,0xd0a44c,0x18202e,"VESPER PRIVATE","PS-VSP",0xd0a44c},
    {0xf0eee8,0x6b1f2a,0x6b1f2a,"RIMEHOOK","PS-RMH",0x3a1218},
    {0x2a7a78,0x2a7a78,0x2a7a78,"SALTGLASS","PS-SGX",0x174746},
    {0x2c3136,0xd6603a,0x2c3136,"HELIX EXECUTIVE","PS-HLX",0x2c3136}
}};

Ring tube(float x) {
    return {section(x,{{-11,.05f},{-9,.40f},{-6.5f,.78f},{-4.2f,.86f},{-1.5f,1.02f},{2,1.12f},{5.2f,1.08f},{7.6f,.88f},{10.2f,.53f},{12.4f,.24f},{13.6f,.075f},{14,.006f}}),
            section(x,{{-11,3.53f},{-9,3.76f},{-6.5f,3.90f},{-4.2f,3.90f},{-1,4.03f},{2,4.12f},{5,4.11f},{6.4f,4.02f},{8,3.63f},{10.4f,3.20f},{12.5f,2.93f},{13.6f,2.80f},{14,2.735f}}),
            section(x,{{-11,3.47f},{-6.5f,3.16f},{0,3.02f},{5,2.98f},{8,2.86f},{10.4f,2.76f},{14,2.725f}}),
            section(x,{{-11,3.41f},{-9,3.05f},{-6.5f,2.50f},{-4,2.14f},{0,1.93f},{4,1.92f},{8,2.05f},{10.4f,2.29f},{12.5f,2.53f},{13.6f,2.67f},{14,2.715f}}),
            2.12f};
}
float leading(float y) {return section(y,{{.5f,5.0f},{1.1f,2.5f},{2,.2f},{3.2f,-1.95f},{5.5f,-3.95f},{7.7f,-5.6f},{8.15f,-6.05f},{8.4f,-6.65f}});}
float trailing(float y) {return section(y,{{.5f,-7.1f},{3.2f,-6.92f},{5.5f,-6.86f},{7.7f,-7.12f},{8.4f,-7.28f}});}
V3 wing(float y,float v,float side) {
    const float lead=leading(y);
    return airfoil({lead,y,2.36f+.042f*y},lead-trailing(y),section(y,{{.5f,.46f},{2,.40f},{3.2f,.29f},{6,.13f},{8.4f,.035f}}),unit(V2{1,.042f}),v,side,.55f);
}
float chordAt(float y,float x) {const float a=leading(y); return chordwise(sat((a-x)/(a-trailing(y))));}
float hinge(float y) {const float a=leading(y); return (a-section(y,{{1.2f,-5.92f},{3.8f,-5.92f},{7.3f,-6.52f}}))/(a-trailing(y));}

V3 fin(float z,float v,float side) {
    const float lead=section(z,{{3.6f,-5.7f},{4,-7.1f},{4.5f,-8.05f},{6,-9.75f}});
    const float rear=section(z,{{3.6f,-10.3f},{4.5f,-10.62f},{6,-11.12f}});
    return airfoil({lead,0,z},lead-rear,section(z,{{3.6f,.36f},{4.5f,.24f},{6,.15f}}),{0,1},v,side);
}
V3 tailplane(float y,float v,float side) {
    const float lead=section(y,{{0,-9.55f},{2.1f,-10.75f},{2.35f,-11.05f}}),rear=section(y,{{0,-11.25f},{2.1f,-11.55f},{2.35f,-11.62f}});
    return airfoil({lead,y,6.0f-.02f*y},lead-rear,.075f*(lead-rear),unit(V2{1,-.02f}),v,side);
}

float glassSill(float x) {return 3.40f-.12f*(x-7);}
// The line of the glass runs out slowly before and behind it, so the skin around the windscreen keeps its curve.
float runout(float x) {return smooth(4.2f,6.38f,x)*(1-smooth(8.24f,10.4f,x));}
float glassLine(float x) {
    const float at=clamp(x,6.38f,8.24f);
    const Ring r=tube(at);
    return girth(r,std::min(r.top-.02f,glassSill(at)))*runout(x);
}
float bayLine(float x) {return 1-std::asin(std::min(1.f,.25f/tube(x).half))/Pi;}

void body(Geo g,Geo f,Mat paint,const Scheme& s,int livery,int detail) {
    const auto p=loft(tube);
    const Mat belly=enamel(s.belly),line=enamel(s.line),view=detail ? glass(0x141d25,.55f) : clear(92);
    constexpr std::array<float,16> cuts{-11,-9.2f,-7,-4.16f,-3.04f,0,5.52f,6.4f,7.2f,7.29f,8.12f,8.22f,10.4f,12.7f,13.65f,14};
    constexpr std::array<float,9> far{-11,-7,-3.04f,2.5f,6.4f,8.12f,10.4f,12.7f,14};
    constexpr std::array<int,8> stand{0,2,4,5,9,11,12,13};
    const auto level=[&](int j,float x) {
        const Ring r=tube(x);
        const float glaze=glassLine(x);
        float high=2.86f+.75f*smooth(-3,-11,x)-.10f*smooth(6,14,x),low=high-.05f;
        if (livery==1) {high=2.62f+.95f*smooth(-1,-10,x)+.06f*smooth(6,13,x); low=high-.035f;}
        if (livery==2) {high=3.02f+.5f*smooth(-4,-11,x)-.26f*smooth(6,14,x); low=high-.16f*smooth(14,4,x)-.02f;}
        if (livery==3) {high=2.55f+1.12f*smooth(2,-9,x)+.1f*smooth(6,13,x); low=high-.06f;}
        if (livery==4) {high=3.06f+.45f*smooth(-4,-11,x)-.30f*smooth(6,14,x); low=high-.07f;}
        switch (j) {
            case 0: return 0.f;
            case 1: return .022f*runout(x);
            case 2: return std::max(glaze,.023f*runout(x));
            case 3: return std::max(girth(r,high),glaze+.01f);
            case 4: return std::max(girth(r,low),glaze+.02f);
            case 5: return x>5.5f && x<8.2f ? bayLine(x) : x>-4.2f && x<-3 ? girth(r,2.46f) : std::max(.86f,girth(r,low)+.01f);
            default: return 1.f;
        }
    };
    plates(g,p,detail<2 ? std::span<const float>{cuts} : std::span<const float>{far},6,level,detail==0 ? .27f : detail==1 ? 1.3f : 9,detail==0 ? 44 : detail==1 ? 14 : 6,[&](int i,int j)->const Mat* {
        if (detail==2) i=stand[std::size_t(i)];
        if (j==1 && (i==7 || i==9)) return &view;
        if (j==5 && detail<2 && (i==3 || (i>=6 && i<=9))) return nullptr;
        return i>=14 ? &Alloy : j<3 ? &paint : j==3 ? &line : &belly;
    });
    for (int i=0;i<4;++i) g.tri({-11,0,3.47f},p(-11,.25f*i),p(-11,.25f*(i+1)),Dark);
    // Oval cabin windows, each a pressed frame round a lit pane.
    const int windows=9;
    if (detail==2) overlay(g,lit(0xffd9a0,.7f),p,false,{-1.7f,girth(tube(1),3.52f)},{4.9f,girth(tube(1),3.26f)},3,1,.02f);
    else for (int i=0;i<windows;++i) {
        const float x=4.75f-.78f*i,v=girth(tube(x),3.40f);
        pane(g,p,false,{x,v},{.215f,.165f},Alloy,detail ? 10 : 26,.007f);
        pane(g,p,false,{x,v},{.182f,.133f},i==6 ? lit(0x6a5236,.5f) : lit(i%3==1 ? 0xffc98a : 0xffe2b8,1.25f),detail ? 10 : 26,.012f);
        if (detail) continue;
        const V3 n=facing(p,x,v,false),c=p(x,v)+n*.016f; // The shade, some of them half down.
        const V3 rise=unit(p(x,v-.01f)-p(x,v+.01f)),fore{.1f,0,0};
        if (i%4==1) for (int k=0;k<3;++k) {const V3 at=c+n*.004f+rise*(.105f-.035f*k); const float w=1.3f+.17f*k; const V3 deep=rise*.016f; g.quad(at-fore*w-deep,at+fore*w-deep,at+fore*w+deep,at-fore*w+deep,Mat{0xe8dcc4,.7f});}
    }
    if (detail==2) return;
    well(g,{5.52f,0,2.02f},{8.12f,.25f,2.72f},Bay,detail);
    if (detail) return;
    // Flight deck seen through the windscreen.
    constexpr std::array<float,7> inner{5.9f,6.4f,7.2f,7.29f,8.12f,8.22f,8.43f};
    const auto wall=[&](float x,float v){Ring r=tube(x); r.half-=.018f; r.top-=.018f; r.low+=.018f; return loft([&](float){return r;})(x,v);};
    plates(g,wall,inner,4,[&](int j,float x) {
        const float glaze=glassLine(x);
        return j==0 ? 0.f : j==1 ? .022f*runout(x) : j==2 ? std::max(glaze,.023f*runout(x)) : girth(tube(x),2.74f);
    },.3f,24,[&](int i,int j)->const Mat* {return j==1 && (i==1 || i==3) ? nullptr : &Lining;},true);
    f.quad({5.9f,-1,2.74f},{8.7f,-.7f,2.74f},{8.7f,.7f,2.74f},{5.9f,1,2.74f},Shell);
    for (int i=0;i<16;++i) { // Bulkheads that fit the hull.
        const float a=i/16.f,b=(i+1)/16.f;
        g.tri({5.92f,0,3},wall(5.92f,b),wall(5.92f,a),Lining);
        g.tri({8.4f,0,2.9f},wall(8.4f,a),wall(8.4f,b),Shell);
    }
    f.beam({7.62f,0,3.28f},{8.12f,0,3.30f},1.20f,.05f,Ink);
    for (float y : {-.38f,0.f,.38f}) f.box({7.61f,y,3.13f},{.03f,.32f,.21f},lit(y==0 ? 0x3aa27a : 0x2d86a8,.9f));
    f.beam({7.6f,0,2.9f},{6.7f,0,2.86f},.26f,.24f,Shell);
    for (float y : {-.42f,.42f}) {
        chair(f.local(V3{6.62f,y,3.0f}),.44f,Leather,Shell,0);
        f.tube({7.55f,y,3.02f},{7.32f,y,3.05f},.016f,Shell,8);
        f.beam({7.30f,y-.13f,3.10f},{7.30f,y+.13f,3.10f},.03f,.03f,Shell);
    }
    // Frames of the windscreen, door, hatches, seams and rows of fasteners.
    const Mat bar{0x20252a,.5f},cut{0x3a4046,.6f};
    seam(g,p,false,{6.4f,girth(tube(6.4f),glassSill(6.4f))},{8.12f,girth(tube(8.12f),glassSill(8.12f))},.035f,bar,.006f);
    for (float x : {6.4f,7.2f,7.29f,8.12f}) seam(g,p,false,{x,.022f},{x,girth(tube(x),glassSill(x))},.028f,bar,.006f);
    seam(g,p,false,{6.4f,.022f},{8.12f,.022f},.020f,bar,.006f);
    for (float x : {-9.2f,-7.f,-5.4f,-1.6f,5.5f,8.9f,10.4f,12.7f}) seam(g,p,false,{x,.01f},{x,.985f},.010f,cut,.005f);
    for (float v : {.13f,.70f}) seam(g,p,false,{-7,v},{8.8f,v},.007f,cut,.005f);
    hatch(g,p,false,{-1.05f,.62f},{.1f,.72f},.009f); hatch(g,p,false,{9.2f,.55f},{9.9f,.72f},.008f);
    for (float x : {9.0f,10.3f}) for (int i=0;i<14;++i) pane(g,p,false,{x+.08f,.05f+.066f*i},{.007f,.007f},Alloy,6,.006f);
}

void wings(Aircraft& plane,Geo g,Geo f,Mat paint,const Scheme& s,int livery,int detail) {
    const Mat belly=enamel(s.belly),tail=enamel(s.tail),line=enamel(s.line),upper=livery==4 || livery==3 ? paint : paint;
    const int chord=detail==0 ? 20 : detail==1 ? 7 : 2,flap=detail==0 ? 5 : 2;
    const auto n=[&](float a,float b){return std::max(1,int(std::ceil((b-a)/(detail==0 ? .16f : detail==1 ? .6f : 2.5f))));};
    if (detail==2) {
        panelled(g,wing,.6f,8.4f,1.f,4,2,upper,belly);
        panelled(f,fin,3.6f,6,1.f,2,2,tail,tail); panelled(g,tailplane,0,2.35f,1.f,1,2,tail,tail);
        return;
    }
    // The inner lower skin opens over the main wheel, from the body out to the leg.
    const auto under=[](float y,float v){return wing(y,v,-1);};
    skin(g,upper,n(.6f,2.62f),chord,[&](float u,float v) {
        const float x=wing(.7f,v,1).x; // Over the bay it starts further out, below the fillet.
        const float y=lerp(.6f+.2f*smooth(-4.9f,-4.3f,x)*smooth(-2.3f,-2.9f,x),2.62f,u);
        return wing(y,v*(y>1.29f ? chordwise(hinge(y)) : 1.f),1);
    });
    const auto hull=loft(tube);
    skin(g,upper,detail ? 10 : 40,detail ? 3 : 9,[&](float u,float v) { // Fillet from the body down to the wing.
        const float x=lerp(-5.6f,2.2f,u),swell=smooth(-5.6f,-4.8f,x)*smooth(2.2f,-.2f,x);
        const auto on=[&](float y){return wing(y,chordAt(y,x),1);};
        V3 root=on(.7f);
        for (int i=0;i<3;++i) root=on(std::max(.52f,hull(x,girth(tube(x),root.z)).y));
        const V3 high=hull(x,girth(tube(x),lerp(root.z,2.98f,swell))),out=on(lerp(root.y,std::max(1.22f,root.y+.12f),swell));
        return lerp(lerp(high,root,v),lerp(root,out,v),v);
    });
    // Behind the bay the wing runs through below the rising tail.
    for (float side : {1.f,-1.f}) skin(g,side>0 ? upper : belly,detail ? 1 : 3,detail ? 2 : 6,[&](float u,float v) {
        const float y=.6f*u;
        return wing(y,lerp(chordAt(y,-4.7f),1.f,v),side);
    },side<0);
    constexpr std::array<float,4> cuts{.6f,1.3f,2.6f,2.62f};
    plates(g,under,cuts,3,[&](int j,float y){return j==0 ? 0.f : j==1 ? chordAt(y,-3.04f) : j==2 ? chordAt(y,-4.16f) : y>1.31f ? chordwise(hinge(y)) : 1.f;},
           detail ? .7f : .2f,chord,[&](int i,int j)->const Mat* {return j==1 && i<2 ? nullptr : &belly;},true);
    skin(g,Shell,n(1.3f,2.62f),1,[&](float u,float v){const float y=lerp(1.3f,2.62f,u),c=chordwise(hinge(y)); return lerp(wing(y,c,1),wing(y,c,-1),v);});
    skin(g,Shell,2,1,[&](float u,float v){const float c=lerp(chordwise(hinge(1.3f)),1.f,u); return lerp(wing(1.3f,c,1),wing(1.3f,c,-1),v);},true);
    // Bay: roof and four walls down to whatever skin is there.
    const auto skinZ=[&](float y,float x) {
        const float w=under(std::max(.6f,y),chordAt(std::max(.6f,y),x)).z;
        const Ring r=tube(x);
        return y<.98f*r.half ? std::min(w,r.mid-(r.mid-r.low)*std::sqrt(1-(y/r.half)*(y/r.half))) : w;
    };
    // Over the wheels it is as high as the body allows, further out it follows the upper skin.
    const float roof=2.70f,x0=-4.16f,x1=-3.04f,y0=.74f,y1=2.6f;
    const auto lid=[&](float x,float y){return y<y0 ? roof : std::min(2.51f,wing(y,chordAt(y,x),1).z-.02f);};
    const int m=detail ? 2 : 6;
    g.quad({x0,0,roof},{x0,y0,roof},{x1,y0,roof},{x1,0,roof},Bay);
    skin(g,Bay,m,2*m,[&](float u,float v){const float x=lerp(x0,x1,u),y=lerp(y0,y1,v); return V3{x,y,lid(x,y)};},true);
    skin(g,Bay,m,1,[&](float u,float v){const float x=lerp(x0,x1,u); return V3{x,y0,lerp(lid(x,y0),roof,v)};});
    for (float x : {x0,x1}) for (auto [from,to] : {std::pair{0.f,y0-1e-4f},{y0,y1}})
        skin(g,Bay,m,1,[&](float u,float v){const float y=lerp(from,to,u); return V3{x,y,lerp(skinZ(y,x),lid(x,y),v)};},x>-3.5f);
    skin(g,Bay,m,1,[&](float u,float v){const float x=lerp(x0,x1,u); return V3{x,y1,lerp(skinZ(y1,x),lid(x,y1),v)};});

    panelled(g,wing,2.62f,3.72f,hinge,n(2.62f,3.72f),chord,upper,belly);
    panelled(g,wing,3.72f,3.84f,1.f,1,chord,upper,belly);
    panelled(g,wing,3.84f,7.2f,hinge,n(3.84f,7.2f),chord,upper,belly);
    panelled(g,wing,7.2f,8.4f,1.f,n(7.2f,8.4f)+2,chord,livery==0 ? line : tail,belly);
    wingtip(g,wing,8.4f,{0,.012f,0},detail ? 4 : 10,belly);
    control(plane,wing,1.3f,3.72f,hinge,{.flap=-.55f},n(1.3f,3.72f),flap,upper,belly); mirrorPart(plane);
    control(plane,wing,3.84f,7.2f,hinge,{.aileron=.38f},n(3.84f,7.2f),flap,upper,belly); mirrorPart(plane);
    // Fin with its rudder, and the tailplane on its tip behind a slim bullet.
    panelled(f,fin,3.6f,4.35f,1.f,detail ? 3 : 8,chord,paint,paint);
    panelled(f,fin,4.35f,5.75f,.70f,detail ? 3 : 10,chord,tail,tail);
    panelled(f,fin,5.75f,6,1.f,1,chord,tail,tail);
    control(plane,fin,4.35f,5.75f,.70f,{.rudder=.4f},detail ? 3 : 10,flap,tail,tail);
    panelled(g,tailplane,0,.22f,.99f,1,chord,tail,tail);
    panelled(g,tailplane,.22f,2.1f,.60f,detail ? 2 : 8,chord,tail,tail);
    panelled(g,tailplane,2.1f,2.35f,1.f,detail ? 1 : 4,chord,line,line);
    wingtip(g,tailplane,2.35f,{0,.012f,0},detail ? 4 : 8,line);
    control(plane,tailplane,.22f,2.1f,.60f,{.elevator=.42f},detail ? 2 : 8,flap,tail,tail); mirrorPart(plane);
    lathe(f.local(V3{0,0,5.99f}),tail,detail ? 4 : 14,detail ? 8 : 18,[](float u) {
        return V2{lerp(-11.9f,-9.0f,u),section(u,{{0,.01f},{.15f,.10f},{.55f,.16f},{.85f,.09f},{1,.004f}})};
    });
    if (detail) return;
    const Mat cut{0x4a5056,.6f};
    const auto top=[](float y,float v){return wing(y,v,1);};
    for (float x : {-3.3f,-5.0f}) {const float near=1.2f,y2=x<-4 ? 6.4f : 4.4f; for (int i=0;i<8;++i) {const float a=lerp(near,y2,i/8.f),b=lerp(near,y2,(i+1)/8.f); seam(g,top,false,{a,chordAt(a,x)},{b,chordAt(b,x)},.009f,cut,.005f);}}
    for (float y : {2.9f,4.4f,5.8f}) seam(g,top,false,{y,.10f},{y,chordwise(hinge(y))},.009f,cut,.005f);
    for (float y : {2.9f,4.4f,5.8f}) for (int i=0;i<18;++i) pane(g,top,false,{y+.03f,lerp(.14f,chordwise(hinge(y))-.02f,i/17.f)},{.006f,.006f},Alloy,5,.005f);
    overlay(g,Mat{0x6d7276,.85f},top,false,{1.25f,chordAt(1.25f,.8f)},{1.75f,chordAt(1.75f,-2.0f)},3,6,.006f);
    for (float side : {1.f,-1.f}) {
        const auto face=[&](float z,float v){return fin(z,v,side);};
        seam(f,face,side<0,{4.1f,.30f},{5.9f,.34f},.009f,cut,.005f); seam(f,face,side<0,{4.35f,.04f},{4.35f,.72f},.009f,cut,.005f);
    }
    for (float y : {6.1f,6.8f,7.5f}) {const V3 p=wing(y,1,1); g.tube(p,p-V3{.24f,0,0},.006f,Dark,5);}
}

void engines(Geo g,Mat paint,const Scheme& s,int detail) {
    Geo e=g.local(Engine);
    nacelle(e,{Length,Radius,.52f,22,true},s.line,detail,paint);
    // The pylon grows out of the wing and runs under the whole nacelle.
    // It widens into both of them and tapers to a point behind.
    const auto pylon=[](float t,float a) {
        const V2 d=dir(Tau*a);
        const float x=-4.6f+(d.x>0 ? 1.35f : 2.35f)*d.x,taper=d.x>0 ? 1.f : 1-.75f*d.x*d.x;
        const float y=(.17f+.31f*std::pow(std::abs(2*t-1),2.6f))*taper*d.y,r=.965f*Radius;
        const float low=wing(Engine.y+y,chordAt(Engine.y+y,std::max(x,-6.9f)),1).z-.015f,high=Engine.z-std::sqrt(r*r-y*y)+.012f;
        return V3{x,Engine.y+y,lerp(low,high,t)};
    };
    skin(g,paint,detail==0 ? 10 : detail==1 ? 3 : 1,detail==0 ? 40 : detail==1 ? 12 : 5,pylon,true);
    if (detail) return;
    const auto shell=[](float x,float a) {
        const float r=Radius*section(-x/Length,{{0,.80f},{.12f,.94f},{.34f,1},{.6f,.985f},{1,.82f}});
        return V3{x,r*std::sin(a),r*std::cos(a)};
    };
    for (float a : {.35f*Pi,1.65f*Pi}) hatch(e,shell,false,{-3.4f,a-.28f},{-2.35f,a+.28f},.010f);
    for (int i=0;i<16;++i) for (float x : {-2.10f,-3.62f}) pane(e,shell,false,{x,Tau*i/16},{.009f,.009f},Alloy,6,.006f);
}

void gear(Aircraft& plane,Mat belly,int detail) {
    const int n=detail==0 ? 16 : detail==1 ? 8 : 4;
    const auto wheels=[&](Geo g,V3 hub,float r,float w,float gauge) {
        g.tube(hub-V3{0,.5f*gauge,0},hub+V3{0,.5f*gauge,0},.05f,Alloy,n);
        for (float s : {-1.f,1.f}) {
            const V3 at=hub+V3{0,s*.5f*gauge,0};
            if (detail==2) g.tube(at-V3{0,.5f*w,0},at+V3{0,.5f*w,0},r,rubber(),7); else tire(g,at,r,w,detail);
        }
    };
    auto& nose=plane.legs.emplace_back(Aircraft::Leg{{7.9f,0,2.38f},-.5f*Pi,{}});
    {
        Geo g{nose.mesh};
        const V3 hub{0,0,.27f-2.38f};
        g.tube({0,-.20f,0},{0,.20f,0},.05f,Alloy,n);
        g.tube({0,0,.04f},hub*.62f,.075f,Pale,n); g.tube(hub*.6f,hub,.048f,Alloy,n);
        wheels(g,hub,.27f,.15f,.26f);
        if (detail<2) {
            g.tube({-.75f,0,.05f},hub*.5f,.035f,Pale,n);
            if (!detail) g.tube({.03f,-.13f,-.85f},{.03f,.13f,-.85f},.024f,Alloy,10);
            for (float s : {-1.f,1.f}) {g.tube({.02f,s*.13f,-.85f},{.13f,s*.13f,-.85f},.075f,Dark,n); g.tube({.13f,s*.13f,-.85f},{.136f,s*.13f,-.85f},.062f,lit(0xfff6de,3),n);}
        }
        if (!detail) {g.beam(hub*.62f+V3{-.05f,0,0},hub*.80f+V3{-.20f,0,0},.07f,.03f,Alloy); g.beam(hub*.80f+V3{-.20f,0,0},hub+V3{-.03f,0,.10f},.07f,.03f,Alloy);}
    }
    for (float s : {-1.f,1.f}) { // The main legs fold inward and lay their wheels flat under the cabin floor.
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{{-3.6f,s*2.43f,2.42f},.5f*Pi,{},{s,0,0}});
        Geo g{leg.mesh};
        const V3 hub{0,0,.36f-2.42f};
        g.tube({-.42f,0,0},{.42f,0,0},.055f,Alloy,n);
        g.tube({0,0,.04f},hub*.62f,.10f,Pale,n); g.tube(hub*.6f,hub,.065f,Alloy,n);
        wheels(g,hub,.36f,.18f,.30f);
        if (detail==2) continue;
        g.tube({.38f,0,-.02f},hub*.45f,.035f,Pale,n); g.tube({-.38f,0,-.02f},hub*.45f,.035f,Pale,n);
        g.box({0,s*.165f,-.73f},{1.06f,.022f,1.18f},belly); // This door closes the wing.
        if (!detail) {
            g.box({0,s*.150f,-.73f},{.94f,.012f,1.06f},Bay);
            for (float z : {-.3f,-.73f,-1.16f}) g.box({0,s*.140f,z},{.90f,.02f,.035f},Pale);
            for (float x : {-.49f,.49f}) for (int i=0;i<9;++i) g.tube({x,s*.176f,-.2f-.13f*i},{x,s*.179f,-.2f-.13f*i},.009f,Alloy,6);
        }
        for (float z : {-.4f,-1.0f}) g.tube({0,0,z},{0,s*.16f,z},.022f,Alloy,6);
        if (!detail) {g.beam(hub*.60f+V3{-.08f,0,0},hub*.80f+V3{-.24f,0,0},.09f,.035f,Alloy); g.beam(hub*.80f+V3{-.24f,0,0},hub+V3{-.04f,0,.12f},.09f,.035f,Alloy);}
    }
    if (detail==2) return;
    const auto low=[](float x,float y){const Ring r=tube(x); return r.mid-(r.mid-r.low)*std::sqrt(1-y*y/(r.half*r.half));};
    shutter(plane,{5.54f,.245f,low(5.54f,.245f)},{2.56f,0,low(8.1f,.245f)-low(5.54f,.245f)},{0,-.243f,-.03f},1.5f,belly,Bay); mirrorPart(plane);
    shutter(plane,{-4.14f,.03f,low(-3.6f,0)+.006f},{1.08f,0,0},{0,.80f,.24f},1.62f,belly,Bay); mirrorPart(plane);
}
} // namespace

void solace(Aircraft& plane,Mat paint,int livery,int detail) {
    const Scheme& s=Schemes[std::size_t(livery)];
    Geo f{plane.body};
    Mesh half;
    Geo g{half};
    body(g,f,paint,s,livery,detail);
    wings(plane,g,f,paint,s,livery,detail);
    engines(g,livery==3 || livery==4 ? enamel(s.tail) : paint,s,detail);
    mirrorBody(f,half);
    gear(plane,enamel(s.belly),detail);
    for (float side : {-1.f,1.f}) f.ellipsoid({-6.72f,side*8.4f,2.715f},{.13f,.028f,.03f},glass(side>0 ? 0x148367 : 0xb32c26,.36f),detail ? 6 : 14,detail ? 4 : 8);
    if (detail<2) {
        const auto p=loft(tube);
        const auto left=[&](float x,float v){V3 q=p(x,v); q.y=-q.y; return q;};
        const Mat ink{s.ink,.35f,.2f};
        const float v=girth(tube(-6.3f),3.62f);
        for (int side=0;side<2;++side) {
            const float d=side ? -1.f : 1.f;
            const auto write=[&](V2 at,float along,float rise,std::string_view text,int bands) {
                side ? script(f,left,true,at,{d*along,0},{0,-rise},text,ink,bands,.008f) : script(f,p,false,at,{d*along,0},{0,-rise},text,ink,bands,.008f);
            };
            write({-6.3f,v},.21f,.085f,s.mark,2);
            if (!detail) write({7.4f-.09f*s.house.size(),girth(tube(6.6f),3.08f)},.15f,.055f,s.house,2);
        }
        if (!detail) { // The passenger door, on the left only, with its handle and sill light.
            const float top=girth(tube(5.6f),3.86f),low=girth(tube(5.6f),2.42f);
            for (float x : {5.22f,6.12f}) seam(f,left,true,{x,top},{x,low},.014f,Ink,.007f);
            seam(f,left,true,{5.22f,top},{6.12f,top},.014f,Ink,.007f); seam(f,left,true,{5.22f,low},{6.12f,low},.014f,Ink,.007f);
            const V3 h=left(5.4f,girth(tube(5.4f),3.1f)); f.beam(h-V3{0,.02f,0},h-V3{-.16f,.02f,0},.02f,.035f,Alloy);
            f.beam({1.6f,0,4.12f},{1.35f,0,4.42f},.24f,.02f,Pale);
            f.beam({-1.0f,0,1.92f},{-1.2f,0,1.66f},.2f,.02f,Pale);
            f.ellipsoid({-2.2f,0,3.99f},{.12f,.07f,.07f},lit(0xff3422,1.1f),12,7);
            f.tube({13.95f,0,2.727f},{14.9f,0,2.727f},.013f,Alloy,8);
            for (float y : {-1.f,1.f}) f.tube({10.9f,y*.44f,2.62f},{11.25f,y*.50f,2.60f},.012f,Alloy,6);
        }
        f.ellipsoid({-11.92f,0,5.99f},{.07f,.04f,.04f},lit(0xf4f6ff,1.4f),detail ? 6 : 12,detail ? 4 : 6);
    }
    for (auto& v : plane.body.vertices) v.p.x+=Shift;
    for (auto& part : plane.parts) part.pivot.x+=Shift;
    for (auto& leg : plane.legs) leg.pivot.x+=Shift;
}

constinit const Fittings SolaceFit{
    .lamp={11.55f,0,1.75f},.jets={{{Engine.x-Length+Shift,Engine.y,Engine.z}}},.nozzle=.50f,
    .tip={-3.12f,8.4f,2.715f},.tail={-8.3f,0,6.f},
    .eye={10.33f,0,3.72f},.main={0,2.43f,2.42f},.noseRadius=.27f,.mainRadius=.36f,.halfWidth=.50f,
    .paint=0xe9e7e2,.burner=0,.draw=solace,.muzzle={.32f,5.05f,2.57f},
    .nose={11.5f,0,2.38f},
    .coats={0x18202e,0xe6dccb,0xeef0ee,0xb9c0c5},.crew=false,
};

} // namespace night

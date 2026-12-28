#include "NSAirwork.h"

namespace night {
namespace {
using namespace airwork;

// Port Sable gunship. Two ducted fans of 3.9 m on trunnions at the ends of a stub wing, driven by a pair of turbines
// in the shoulders. The hull is folded from flat armour, with a stepped tandem canopy and a cabin with sliding doors.
constexpr V3 Hub{.35f,4.95f,3.05f};
constexpr float Bore=1.95f;
constexpr Mat Bay{0x7d8468,.74f}, Rough{0x1c1f20,.92f}, Gun=steel(0x35393c,.4f);

struct Scheme {RGB under,patch,mark,trim; std::string_view house,number;};
constexpr std::array<Scheme,LiveryCount> Schemes{{
    {0x33372f,0x3a3f36,0xc9cbb8,0xe0a02c,"HELIX","H-07"},
    {0xb7a27c,0x6d5539,0x2b2a26,0x8c2f22,"RIMEHOOK","R-31"},
    {0x15171a,0x26292e,0xd8d9d4,0xc22d25,"VESPER","V-13"},
    {0xd9601f,0xd9601f,0x1b2a3a,0x1b2a3a,"BAY RESCUE","B-02"},
    {0x16243a,0xe7b92e,0xf0ead2,0xe7b92e,"HARBOUR PATROL","P-44"}
}};

// Five flat strips a side: crown, shoulder, flank, bilge and belly, each a fifth of v.
V3 armour(float x,float v) {
    const auto at=[&](int k)->V3 {
        switch (k) {
            case 0: return {x,0,section(x,{{-8,3.28f},{-5.5f,3.46f},{-2.6f,3.64f},{1.4f,3.60f},{2.7f,3.22f},{4,2.80f},{6,2.45f},{7.8f,2.12f},{8.35f,1.93f}})};
            case 1: return {x,section(x,{{-8,.2f},{-5.5f,.36f},{-2.6f,.72f},{2.4f,.74f},{4.5f,.62f},{6.4f,.44f},{7.8f,.24f},{8.35f,.1f}}),
                             section(x,{{-8,3.22f},{-5.5f,3.38f},{-2.6f,3.54f},{1.4f,3.50f},{2.7f,3.14f},{4,2.74f},{6,2.40f},{7.8f,2.08f},{8.35f,1.90f}})};
            case 2: return {x,section(x,{{-8,.32f},{-5.5f,.62f},{-2.6f,1.12f},{2.4f,1.15f},{4.6f,.98f},{6.6f,.72f},{7.8f,.44f},{8.35f,.2f}}),
                             section(x,{{-8,2.96f},{-5.5f,2.74f},{-2.6f,2.32f},{2.4f,2.12f},{5,1.98f},{8.35f,1.76f}})};
            case 3: return {x,section(x,{{-8,.28f},{-5.5f,.52f},{-2.6f,.98f},{2.4f,1.0f},{5,.80f},{7.8f,.36f},{8.35f,.16f}}),
                             section(x,{{-8,2.74f},{-5.5f,2.22f},{-2.6f,1.36f},{2.4f,1.22f},{5,1.26f},{7.8f,1.48f},{8.35f,1.63f}})};
            default: return {x,k==5 ? 0.f : section(x,{{-8,.18f},{-5.5f,.32f},{-2.6f,.62f},{2.4f,.62f},{5,.48f},{7.8f,.2f},{8.35f,.08f}}),
                             section(x,{{-8,2.64f},{-5.5f,1.96f},{-2.6f,1.02f},{2.4f,.92f},{5,1.0f},{7.8f,1.35f},{8.35f,1.58f}})};
        }
    };
    const float t=sat(v)*5;
    const int k=std::min(4,int(t));
    return lerp(at(k),at(k+1),t-k);
}

V3 stub(float y,float v,float side) {
    const float t=(y-.9f)/1.85f;
    return airfoil({lerp(1.95f,1.55f,t),y,Hub.z+.02f},lerp(3.1f,2.5f,t),lerp(.44f,.36f,t),{1,0},v,side,.55f);
}
V3 tailplane(float y,float v,float side) {
    const float t=y/2.35f;
    return airfoil({lerp(-6.15f,-6.55f,t),y,3.18f+.10f*t},lerp(1.65f,1.25f,t),lerp(.17f,.12f,t),{1,.04f},v,side);
}
// Twin fins on the ends of the tailplane, leaning out. The part below it guards the tail on the ground.
V3 fin(float z,float v,float side) {
    const float lead=section(z,{{2.35f,-6.95f},{3.1f,-6.3f},{3.5f,-6.38f},{4.75f,-7.0f},{5,-7.2f}});
    const float rear=section(z,{{2.35f,-7.55f},{3.1f,-7.86f},{4.75f,-8.02f},{5,-7.98f}});
    const float lean=.16f;
    return airfoil({lead,2.35f+lean*(z-3.28f),z},lead-rear,.115f*(lead-rear),unit(V2{lean,1}),v,side);
}

void hull(Geo g,Mat paint,const Scheme& s,int livery,int detail) {
    const Mat under=enamel(s.under),patch=enamel(s.patch);
    // Cuts follow the cockpit, the wheel bays and the doors.
    constexpr std::array<float,13> cuts{-8,-6.6f,-4.6f,-2.45f,-.05f,.35f,2.2f,2.35f,4.05f,5.75f,6.05f,7.4f,8.35f};
    const auto line=[&](int j,float x) {
        if (j<5 || detail==2) return .2f*j;
        return j==5 ? lerp(1.f,.8f,std::min(1.f,.24f/std::max(.05f,armour(x,.8f).y))) : 1.f;
    };
    const Mat dark{tint(paint.color,.82f),paint.rough+.1f,paint.metal,0,Surface::Paint};
    constexpr std::array<float,7> far{-8,-4.6f,-2.45f,2.35f,4.05f,6.05f,8.35f};
    constexpr std::array<int,6> stand{0,2,4,7,8,11};
    const auto pick=[&](int i,int j)->const Mat* {
        if (detail==2) i=stand[std::size_t(i)];
        if (j==0 && i>=7 && i<=8) return nullptr;             // Cockpit.
        if (j==5 && i==8 && detail<2) return nullptr;         // Nose wheel.
        if (livery==3) return j==2 || j==1 || j==0 ? &paint : &under;
        return j<3 ? (j==2 ? &dark : &paint) : &under;
    };
    plates(g,armour,detail<2 ? std::span<const float>{cuts} : std::span<const float>{far},detail<2 ? 6 : 5,line,detail==0 ? .5f : detail==1 ? 1.4f : 9,detail==0 ? 14 : 5,pick);
    for (float x : {-8.f,8.35f}) for (int i=0;i<5;++i) {
        const V3 a=armour(x,.2f*i),b=armour(x,.2f*(i+1)),mid{x,0,x<0 ? 2.95f : 1.76f};
        x<0 ? g.tri(mid,a,b,Gun) : g.tri(mid,b,a,Gun);
    }
    if (detail<2) well(g,{4.05f,0,armour(4.9f,1).z},{5.75f,.24f,1.78f},Bay,detail);
    if (detail==2) return;
    // Camouflage runs across the folds in slanted bands.
    const float lift=detail ? .016f : .008f;
    if (livery==1 || livery==0 || livery==2) for (auto [x,w,slant] : {std::tuple{-6.9f,1.0f,1.6f},{-4.2f,.7f,-1.1f},{-1.2f,1.1f,1.4f},{1.35f,.6f,-1.2f},{5.2f,.8f,1.3f}}) {
        const auto skew=[&](float u,float v){return armour(u+slant*v+.13f*std::sin(9*v),v);};
        for (int k=0;k<3;++k) if (x<4 || k) overlay(g,patch,skew,false,{x-.5f*w,.2f*k+.002f},{x+.5f*w,.2f*k+.198f},2,3,lift);
    }
    if (livery==4 || livery==3) for (int k=1;k<3;++k) { // A broad slash behind the cabin.
        const auto skew=[](float u,float v){return armour(u-1.8f*v,v);};
        overlay(g,enamel(s.trim),skew,false,{-3.5f,.2f*k+.001f},{-2.75f,.2f*k+.199f},2,3,lift);
        overlay(g,enamel(s.mark),skew,false,{-3.8f,.2f*k+.001f},{-3.62f,.2f*k+.199f},2,3,lift);
    }
    if (livery==2) { // Teeth.
        decal(g,armour,false,{{8.2f,.52f},{6.5f,.42f},{5.75f,.50f},{6.5f,.60f},{8.2f,.60f}},enamel(s.trim),.010f);
        for (int i=0;i<6;++i) {
            const float x=8.05f-.32f*i,top=.515f-.011f*i;
            decal(g,armour,false,{{x,top},{x-.28f,top-.012f},{x-.14f,top+.040f}},Mat{0xf2f0e6,.4f},.018f);
            if (i<5) decal(g,armour,false,{{x-.1f,.598f},{x-.36f,.598f},{x-.23f,.560f}},Mat{0xf2f0e6,.4f},.018f);
        }
        decal(g,armour,false,{{7.2f,.29f},{6.75f,.24f},{6.6f,.29f},{6.85f,.33f}},Mat{0xf2f0e6,.4f},.010f);
        decal(g,armour,false,{{6.98f,.292f},{6.82f,.27f},{6.75f,.295f},{6.85f,.315f}},Mat{0x15100e,.4f},.018f);
    }
    // Bolted armour along the cockpit, the sliding door with its rails and window.
    const Mat plate{tint(paint.color,.92f),paint.rough+.06f,paint.metal,0,Surface::Paint};
    slab(g,plate,armour,false,{4.2f,.42f},{5.9f,.585f},detail ? 2 : 5,2,.035f);
    slab(g,plate,armour,false,{2.62f,.42f},{4.1f,.585f},detail ? 2 : 5,2,.035f);
    slab(g,plate,armour,false,{-1.62f,.225f},{.62f,.395f},detail ? 2 : 6,2,.03f);
    slab(g,plate,armour,false,{-1.62f,.405f},{.62f,.585f},detail ? 2 : 6,2,.03f);
    for (float x : {-1.05f,.05f}) {
        slab(g,Gun,armour,false,{x-.36f,.248f},{x+.36f,.372f},2,2,.045f);
        overlay(g,lit(0xb7c9a0,.5f),armour,false,{x-.30f,.262f},{x+.30f,.358f},2,2,.050f);
    }
    if (detail) return;
    for (float v : {.215f,.592f}) slab(g,Gun,armour,false,{-3.9f,v},{.75f,v+.008f},8,1,.045f);
    g.beam(armour(.48f,.44f)+V3{0,.06f,0},armour(.48f,.50f)+V3{0,.06f,0},.05f,.05f,Gun);
    const Mat bolt=steel(0x6f7672,.4f);
    for (auto [a,b] : {std::pair{4.2f,5.9f},{2.62f,4.1f},{-1.62f,.62f}}) for (int i=0;i<8;++i) for (float v : {.43f,.575f})
        pane(g,armour,false,{lerp(a+.08f,b-.08f,i/7.f),v},{.018f,.018f},bolt,6,.040f);
    for (int k=0;k<5;++k) for (float x : {-6.6f,-5.6f,-4.6f,-3.4f,-2.45f,.9f,2.2f,6.35f,7.35f})
        if (!(k==0 && x>2.2f && x<5.8f)) seam(g,armour,false,{x,.2f*k+.004f},{x,.2f*k+.196f},.014f,Ink,.021f);
    for (float x : {-5.4f,-3.2f}) hatch(g,armour,false,{x,.43f},{x+.6f,.56f},.012f);
    for (int i=0;i<7;++i) slab(g,Gun,armour,false,{-6.4f+.14f*i,.25f},{-6.33f+.14f*i,.36f},1,2,.03f); // Cooling slats.
    // Dim formation strips for flying close at night.
    for (auto [x,v] : {std::pair{6.55f,.30f},{-7.3f,.27f},{-4.55f,.555f}}) overlay(g,lit(0xb6df86,.32f),armour,false,{x,v},{x+.46f,v+.013f},2,1,.024f);
    // Step and grab rail for the crew.
    for (float x : {3.1f,4.7f}) g.beam(armour(x,.60f)+V3{-.12f,.02f,-.04f},armour(x,.60f)+V3{.12f,.02f,-.04f},.12f,.03f,Rough);
}

// Stepped canopy: gunner in front and below, pilot behind. Flat panes in a heavy frame.
void canopy(Geo g,Mat paint,int detail) {
    struct Pane {V3 a,b,c,d;}; // Clockwise from the lower front, seen from outside.
    const auto sill=[](float x){V3 p=armour(x,.2f); p.y-=.015f; return p;};
    const V3 n0{6.05f,0,2.46f},n1=sill(6.05f),f1{5.02f,.36f,3.02f},f0{5.02f,0,3.08f},f2{4.35f,.40f,3.12f},f3{4.35f,0,3.18f};
    const V3 r1{3.68f,.42f,3.70f},r0{3.68f,0,3.77f},r2{2.72f,.44f,3.78f},r3{2.72f,0,3.86f},e1{1.6f,.40f,3.62f},e0{1.6f,0,3.70f};
    const V3 s1=sill(5.02f),s2=sill(4.35f),s3=sill(3.68f),s4=sill(2.72f),s5=sill(1.6f);
    const std::array<Pane,7> panes{{{n0,n1,f1,f0},{n1,s1,f1,f1},{f0,f1,f2,f3},{s1,s2,f2,f1},{s2,s3,r1,f2},{f3,f2,r1,r0},{s3,s4,r2,r1}}};
    const Mat view=detail ? glass(0x1a2b26,.5f) : clear(92),frame{tint(paint.color,.7f),.5f,.2f,0,Surface::Paint};
    for (const Pane& p : panes) {
        const V3 mid=(p.a+p.b+p.c+p.d)*.25f;
        const auto in=[&](V3 q){return lerp(q,mid,detail==2 ? 0.f : .075f);};
        g.quad(in(p.a),in(p.b),in(p.c),in(p.d),view);
        if (detail==2) continue;
        const std::array<V3,4> o{p.a,p.b,p.c,p.d};
        for (std::size_t i=0;i<4;++i) if (len2(o[i]-o[(i+1)%4])>1e-6f) {
            g.quad(o[i],o[(i+1)%4],in(o[(i+1)%4]),in(o[i]),frame);
            const V3 back=unit(cross(p.d-p.a,p.b-p.a))*.008f;
            if (!detail) g.quad(in(o[i])+back,in(o[(i+1)%4])+back,o[(i+1)%4]+back,o[i]+back,frame);
        }
        if (!detail) for (std::size_t i=0;i<4;++i) if (len2(o[i]-o[(i+1)%4])>1e-6f && o[i].y+o[(i+1)%4].y>0) g.beam(o[i],o[(i+1)%4],.05f,.035f,frame);
    }
    g.quad(r0,r1,r2,r3,paint); // Armoured roof over the pilot, then the fairing back to the spine.
    g.quad(r3,r2,e1,e0,paint); g.quad(s4,s5,e1,r2,paint);
    g.tri(s5,{1.6f,0,3.45f},e1,paint); g.tri({1.6f,0,3.45f},e0,e1,paint);
    if (detail) {
        if (detail==1) g.quad({2.35f,0,2.75f},{6.0f,0,2.35f},{6.0f,.4f,2.35f},{2.35f,.6f,2.75f},Rough);
        return;
    }
    // Tub, bulkheads and the furniture of the front seat.
    const float floor=2.18f;
    g.quad({2.35f,0,floor},{5.75f,0,floor},{5.75f,.42f,floor},{2.35f,.6f,floor},Rough);
    skin(g,Mat{0x3c433c,.8f},10,1,[&](float u,float v){const float x=lerp(2.35f,5.75f,u); V3 p=sill(x); p.y-=.03f; return lerp(p,V3{x,p.y,floor},v);},true);
    g.quad({2.36f,0,floor},{2.36f,.66f,floor},{2.36f,.66f,3.25f},{2.36f,0,3.32f},Rough);
    g.quad({5.74f,.46f,floor},{5.74f,0,floor},{5.74f,0,2.47f},{5.74f,.46f,2.42f},Rough);
    g.quad({4.28f,0,floor},{4.28f,.56f,floor},{4.28f,.50f,2.98f},{4.28f,0,3.02f},Rough);
    g.quad({4.25f,.56f,floor},{4.25f,0,floor},{4.25f,0,3.02f},{4.25f,.50f,2.98f},Rough);
    g.beam({5.76f,0,2.50f},{5.15f,0,2.62f},.62f,.10f,Ink);
    g.box({5.18f,.13f,2.48f},{.03f,.20f,.15f},Ink);
    g.quad({5.163f,.045f,2.42f},{5.163f,.045f,2.54f},{5.163f,.215f,2.54f},{5.163f,.215f,2.42f},lit(0x4fc08a,.8f));
    g.beam({4.98f,.33f,2.31f},{4.45f,.40f,2.31f},.12f,.28f,Gun);
    g.box({3.05f,0,2.46f},{.40f,.44f,.58f},Gun); // The pilot sits high.
}

void surfaces(Aircraft& plane,Geo g,Mat paint,const Scheme& s,int livery,int detail) {
    const Mat under=enamel(s.under),accent=livery>=2 ? enamel(s.trim) : paint;
    const int chord=detail==0 ? 12 : detail==1 ? 5 : 2,flap=detail==0 ? 5 : 2;
    if (detail==2) {
        panelled(g,stub,.9f,2.75f,1.f,1,2,paint,under);
        panelled(g,tailplane,0,2.33f,1.f,1,2,paint,under);
        panelled(g,fin,2.35f,5,1.f,2,2,accent,accent);
        return;
    }
    panelled(g,stub,.9f,1.24f,1.f,1,chord,paint,under);
    panelled(g,stub,1.24f,2.62f,.72f,detail ? 1 : 4,chord,paint,under);
    panelled(g,stub,2.62f,2.75f,1.f,1,chord,Gun,Gun);
    wingtip(g,stub,2.75f,{0,.02f,0},detail ? 4 : 10,Gun);
    control(plane,stub,1.24f,2.62f,.72f,{.aileron=.35f,.flap=-.6f},detail ? 1 : 4,flap,paint,under);
    mirrorPart(plane);
    panelled(g,tailplane,0,.42f,1.f,1,chord,paint,under);
    panelled(g,tailplane,.42f,2.2f,.64f,detail ? 1 : 5,chord,paint,under);
    panelled(g,tailplane,2.2f,2.35f,1.f,1,chord,paint,under);
    control(plane,tailplane,.42f,2.2f,.64f,{.elevator=.45f},detail ? 1 : 5,flap,paint,under);
    mirrorPart(plane);
    const Mat cap=enamel(s.trim);
    panelled(g,fin,2.35f,3.45f,1.f,detail ? 3 : 8,chord,paint,paint);
    panelled(g,fin,3.45f,4.6f,.66f,detail ? 2 : 6,chord,accent,accent);
    panelled(g,fin,4.6f,5,1.f,detail ? 1 : 4,chord,cap,cap);
    wingtip(g,fin,5,{0,.003f,.02f},detail ? 4 : 10,cap);
    wingtip(g,fin,2.35f,{0,0,-.02f},detail ? 4 : 10,Gun);
    control(plane,fin,3.45f,4.6f,.66f,{.rudder=.45f},detail ? 2 : 6,flap,accent,accent);
    mirrorPart(plane);
    // Collar where the trunnion leaves the wing, swept fillet at the root.
    g.tube({Hub.x,2.45f,Hub.z},{Hub.x,2.80f,Hub.z},.20f,Gun,detail ? 10 : 24);
    if (detail) return;
    const auto top=[](float y,float v){return stub(y,v,1);};
    for (float c : {.12f,.45f}) seam(g,top,false,{1.3f,chordwise(c)},{2.6f,chordwise(c)},.012f,Ink,.008f);
    overlay(g,Rough,top,false,{1.28f,chordwise(.18f)},{1.75f,chordwise(.62f)},2,4,.008f); // Walkway.
    for (float side : {1.f,-1.f}) {
        const auto face=[&](float z,float v){return fin(z,v,side);};
        seam(g,face,side<0,{3.6f,.30f},{4.6f,.34f},.012f,Ink,.008f);
        seam(g,face,side<0,{3.45f,.05f},{3.45f,.70f},.012f,Ink,.008f);
    }
    for (int i=0;i<3;++i) {const V3 p=fin(4.68f+.12f*i,1,1); g.tube(p,p-V3{.22f,0,0},.006f,rubber(),5);}
}

// Turbine on the shoulder: a slotted intake ahead of the wing and a flat, cooled exhaust behind it.
void turbine(Geo g,Mat paint,int detail) {
    const auto pod=loft([](float x) {
        return Ring{section(x,{{-3.7f,.27f},{-2.6f,.36f},{-1,.42f},{.9f,.40f},{1.5f,.36f}}),
                    section(x,{{-3.7f,3.72f},{-2.4f,3.98f},{-.6f,4.1f},{.9f,4.02f},{1.5f,3.9f}}),
                    section(x,{{-3.7f,3.5f},{-1,3.62f},{1.5f,3.6f}}),section(x,{{-3.7f,3.28f},{-1,3.2f},{1.5f,3.3f}}),4.5f};
    });
    Geo at=g.local(V3{0,.82f,0});
    const int n=detail==0 ? 14 : detail==1 ? 5 : 1,m=detail==0 ? 14 : detail==1 ? 7 : 3;
    for (float s : {1.f,-1.f}) {
        const auto half=[&](float x,float v){V3 p=pod(x,v); p.y*=s; return p;};
        skin(at,paint,n,m,[&](float u,float v){return half(lerp(-3.7f,1.5f,u),v);},s<0);
        // Lip, throat and tail pipe.
        const auto mouth=[&](float x,float back,float in,float v){const V3 p=half(x,v),c{x,0,3.6f}; return lerp(p,c,in)+V3{back,0,0};};
        skin(at,Gun,1,m,[&](float u,float v){return mouth(1.5f,.05f*std::sin(Pi*u),.10f*u,v);},s<0);
        if (detail<2) skin(at,Rough,1,m,[&](float u,float v){return mouth(1.5f,-.55f*u,.10f+.12f*u,v);},s<0);
        skin(at,Hot,1,m,[&](float u,float v){return mouth(-3.7f,.02f*u,.12f*u,v);},s>0);
        if (detail<2) skin(at,Hot,1,m,[&](float u,float v){return mouth(-3.7f,.02f+.7f*u,.12f+.08f*u,v);},s>0);
        for (float x : {detail==2 ? 1.5f : .95f,detail==2 ? -3.68f : -3.0f}) for (int i=0;i<m;++i) {
            const V3 a=mouth(x,0,.1f,float(i)/m),b=mouth(x,0,.1f,float(i+1)/m),c{x,0,3.6f};
            (x>0)==(s>0) ? at.tri(c,b,a,Rough) : at.tri(c,a,b,Rough);
        }
        if (detail) continue;
        for (int i=0;i<9;++i) slab(at,Gun,half,s<0,{-3.5f+.13f*i,.10f},{-3.44f+.13f*i,.42f},1,5,.018f);
        seam(at,half,s<0,{-1.9f,.02f},{-1.9f,.7f},.014f); seam(at,half,s<0,{.5f,.02f},{.5f,.7f},.014f);
        hatch(at,half,s<0,{-1.6f,.14f},{.2f,.46f},.012f);
    }
    if (detail) return;
    for (int i=0;i<5;++i) at.box({1.44f,0,3.42f+.1f*i},{.10f,.70f,.018f},Gun);
    for (int i=0;i<4;++i) at.box({-3.6f,0,3.38f+.08f*i},{.14f,.46f,.014f},Hot);
}

// Fairing on the bilge that swallows a main wheel.
void sponson(Geo g,Mat paint,Mat under,int detail) {
    const auto pod=[](float x,float a) { // a runs from the top round the outside to the bottom.
        const float half=section(x,{{-2.75f,.02f},{-2.5f,.22f},{-2.15f,.385f},{-1.9f,.40f},{.3f,.40f},{.95f,.24f},{1.3f,.02f}});
        const float high=section(x,{{-2.75f,.04f},{-2.5f,.26f},{-2.15f,.455f},{-1.9f,.47f},{.3f,.47f},{.95f,.30f},{1.3f,.03f}});
        const V2 d=dir(Pi*a);
        const auto pow4=[](float t){return std::copysign(std::pow(std::abs(t),.5f),t);};
        return V3{x,1.24f+half*pow4(d.y),1.50f+high*pow4(d.x)};
    };
    constexpr std::array<float,7> cuts{-2.75f,-2.3f,-1.98f,-.1f,.06f,.7f,1.3f};
    const auto line=[](int j,float x)->float {return j==0 ? 0.f : j==1 ? .42f : j==2 ? (x>-2.2f && x<.4f ? .745f : .8f) : 1.f;};
    constexpr std::array<float,4> far{-2.75f,-2.1f,.5f,1.3f};
    plates(g,pod,detail<2 ? std::span<const float>{cuts} : std::span<const float>{far},3,line,detail==0 ? .16f : detail==1 ? .6f : 3,detail==0 ? 24 : detail==1 ? 10 : 4,[&](int i,int j)->const Mat* {
        if (j==2 && i==2 && detail<2) return nullptr;
        return j ? &under : &paint;
    });
    if (detail<2) well(g,{-1.98f,1.0f,1.095f},{-.1f,1.56f,1.86f},Bay,detail);
}

void gunnery(Geo g,Geo f,int detail) {
    // Chin turret on the centre line and a pod of rockets under each stub wing.
    f.tube({6.55f,0,1.16f},{6.55f,0,.92f},.30f,Gun,detail==0 ? 24 : detail==1 ? 10 : 6);
    if (detail<2) f.ellipsoid({6.55f,0,.90f},{.32f,.30f,.24f},Gun,detail ? 10 : 20,detail ? 5 : 10);
    for (float s : {-1.f,1.f}) {
        f.tube({6.7f,s*.09f,.86f},{7.85f,s*.09f,.83f},.035f,Gun,detail==0 ? 12 : detail==1 ? 5 : 3);
        if (detail) continue;
        f.tube({6.72f,s*.09f,.86f},{7.15f,s*.09f,.849f},.055f,Alloy,12);
        f.tube({7.68f,s*.09f,.834f},{7.86f,s*.09f,.829f},.05f,Dark,12);
        f.tube({7.861f,s*.09f,.829f},{7.864f,s*.09f,.829f},.022f,Mat{0x050607,.9f},8);
    }
    // Sensor ball at the nose with two lenses.
    if (detail<2) f.tube({8.28f,0,1.77f},{8.37f,0,1.77f},.225f,Gun,detail ? 8 : 24);
    f.ellipsoid({8.32f,0,1.78f},{.24f,.21f,.21f},Rough,detail==0 ? 18 : detail==1 ? 8 : 6,detail==0 ? 10 : detail==1 ? 5 : 3);
    if (detail<2) for (auto [y,r] : {std::pair{-.075f,.075f},{.09f,.05f}}) {
        f.tube({8.46f,y,1.80f},{8.56f,y,1.80f},r,Gun,detail ? 8 : 16);
        f.tube({8.56f,y,1.80f},{8.565f,y,1.80f},.8f*r,glass(0x5a2f6a,.6f),detail ? 8 : 16);
    }
    const V3 at{1.15f,2.05f,2.36f};
    faired(g,at+V3{-.55f,0,.12f},{.45f,2.05f,2.92f},.85f,.09f,Gun,detail ? 5 : 12);
    lathe(g.local(at),Mat{0x3a4038,.6f},detail==0 ? 8 : 2,detail==0 ? 20 : detail==1 ? 9 : 5,[](float u) {
        return V2{lerp(-1.65f,.35f,u),section(u,{{0,.01f},{.12f,.19f},{.9f,.20f},{1,.18f}})};
    });
    if (detail<2) g.tube(at+V3{.349f,0,0},at+V3{.352f,0,0},.18f,Dark,detail ? 8 : 18);
    if (!detail) for (int i=0;i<7;++i) {
        const V2 d=i ? dir(Tau*i/6)*.115f : V2{};
        g.tube(at+V3{.352f,d.x,d.y},at+V3{.36f,d.x,d.y},.043f,Alloy,12);
        g.tube(at+V3{.36f,d.x,d.y},at+V3{.363f,d.x,d.y},.034f,Mat{0x050607,.9f},12);
    }
}

// A fan duct in its own frame, axis along X, for the right side.
void duct(Geo g,Mat paint,const Scheme& s,int livery,int detail) {
    const int sides=detail==0 ? 56 : detail==1 ? 22 : 10;
    const auto outer=[](float u){return V2{lerp(.62f,-.72f,u),Bore+section(u,{{0,.10f},{.08f,.20f},{.3f,.27f},{.62f,.23f},{1,.05f}})};};
    const auto shell=[&](float a,float b,int n,Mat m,float lift=0){lathe(g,m,n,sides,[&](float u){V2 q=outer(lerp(a,b,u)); q.y+=lift; return q;},true);};
    const int n=detail==0 ? 1 : 2;
    const Fin tip{{.52f,Bore+.16f,0},{.12f,2.80f,.04f},1.05f,.62f,.16f,.09f};
    if (detail==2) {
        shell(0,1,2,paint);
        lathe(g,Mat{0x23282a,.7f},1,sides,[](float u){return V2{lerp(.62f,-.72f,u),Bore+.05f};});
        for (float x : {.62f,-.72f}) lathe(g,Gun,1,sides,[&](float u){return V2{x,lerp(Bore+.05f,outer(x>0 ? 0.f : 1.f).y,u)};},x>0);
        lathe(g,Gun,2,6,[](float u){return V2{lerp(-.78f,.72f,u),section(u,{{0,.06f},{.5f,.41f},{1,.01f}})};});
        airwork::fin(g,tip,2,enamel(s.trim),enamel(s.trim));
        return;
    }
    shell(0,.10f,2/n,Gun); shell(.10f,.70f,detail==0 ? 8 : detail==1 ? 3 : 1,paint); shell(.70f,.80f,1,enamel(livery==0 ? s.under : s.trim)); shell(.80f,1,detail==0 ? 3 : 1,paint);
    lathe(g,Gun,detail==0 ? 6 : 1,sides,[](float u){const float a=Pi*(1-u); return V2{.62f+.07f*std::sin(a),Bore+.075f+.025f*std::cos(a)};},true);
    lathe(g,Mat{0x23282a,.7f},detail==0 ? 3 : 1,sides,[](float u){return V2{lerp(.62f,-.72f,u),Bore+.05f*std::pow(std::abs(2*u-1),3.f)};});
    lathe(g,Gun,1,sides,[](float u){return V2{-.72f,lerp(Bore+.05f,Bore+.052f,u)};});
    if (detail<2) for (int i=0;i<24;++i) { // Warning blocks inside the lip.
        const auto rim=[&](float x,float a){const V2 d=dir(a)*(Bore+.018f+.03f*(x-.42f)/.2f-.008f); return V3{x,d.x,d.y};};
        const float a=Tau*i/24,b=a+Tau/24;
        const Mat m=i%2 ? Mat{0xe0a02c,.5f} : Mat{0x141618,.6f};
        const V3 p=rim(.44f,a),q=rim(.44f,b),r=rim(.56f,b),t=rim(.56f,a);
        g.quad(t,r,q,p,m);
    }
    // Hub with its spinner, stators behind the blades and louvres across the outflow.
    lathe(g,Gun,detail==0 ? 14 : 4,detail==0 ? 24 : detail==1 ? 10 : 6,[](float u) {
        return V2{lerp(-.78f,.72f,u),section(u,{{0,.06f},{.25f,.30f},{.5f,.41f},{.68f,.40f},{.88f,.24f},{1,.01f}})};
    });
    const int vanes=detail==2 ? 4 : 7;
    for (int i=0;i<vanes;++i) {
        const V2 a=dir(Tau*(i+.5f)/vanes),t=right(a);
        const auto blade=[&](float r,float x,float w){return V3{x,a.x*r+t.x*w,a.y*r+t.y*w};};
        for (float side : {1.f,-1.f}) {
            const V3 near=blade(.3f,-.26f,side*.045f),low=blade(.3f,-.60f,.05f),far=blade(Bore+.01f,-.60f,.05f),end=blade(Bore+.01f,-.26f,side*.03f);
            dot(cross(low-near,end-near),V3{0,t.x,t.y})*side>0 ? g.quad(near,low,far,end,Alloy) : g.quad(end,far,low,near,Alloy);
        }
        g.quad(blade(.3f,-.26f,-.045f),blade(Bore+.01f,-.26f,-.03f),blade(Bore+.01f,-.26f,.03f),blade(.3f,-.26f,.045f),Alloy);
    }
    if (detail<2) for (float z : {-1.15f,-.58f,.58f,1.15f}) {
        const float w=std::sqrt(Bore*Bore-z*z)+.01f;
        faired(g,{-.66f,-w,z},{-.66f,w,z},.20f,.03f,Dark,detail ? 4 : 8);
    }
    // Trunnion towards the wing, a stub fin on the outside with the lamp in its tip.
    g.tube({0,-(Bore+.40f),0},{0,-(Bore+.12f),0},.17f,Alloy,detail ? 8 : 20);
    faired(g,{0,-(Bore+.24f),0},{0,-(Bore+.10f),0},.9f,.34f,paint,detail ? 6 : 16);
    airwork::fin(g,tip,detail,enamel(s.trim),enamel(s.trim));
    if (detail) return;
    const auto skinned=[&](float x,float a){const V2 q=outer(x); const V2 d=dir(a)*q.y; return V3{q.x,d.x,d.y};};
    for (int i=0;i<8;++i) seam(g,skinned,true,{.11f,Tau*(i+.5f)/8},{.69f,Tau*(i+.5f)/8},.012f,Ink,.006f);
    for (int i=0;i<24;++i) for (float x : {.13f,.66f}) pane(g,skinned,true,{x,Tau*i/24},{.014f,.014f},Alloy,6,.006f);
}

void doors(Aircraft& plane,Mat under,int detail) {
    if (detail==2) return;
    const auto low=[](float x){return armour(x,1).z;};
    shutter(plane,{4.06f,.235f,low(4.06f)+.004f},{1.68f,0,low(5.74f)-low(4.06f)},{0,-.232f,0},1.5f,under,Bay,.03f); mirrorPart(plane);
    shutter(plane,{-1.97f,1.555f,1.085f},{1.86f,0,0},{0,-.27f,-.045f},1.45f,under,Bay,.03f); mirrorPart(plane);
    shutter(plane,{-1.97f,1.005f,1.04f},{1.86f,0,0},{0,.27f,0},1.35f,under,Bay,.03f); mirrorPart(plane);
}
} // namespace

void harrow(Aircraft& plane,Mat paint,int livery,int detail) {
    const Scheme& s=Schemes[std::size_t(livery)];
    if (livery<3) {paint.rough=.5f; paint.metal=.12f;}
    Mat under=enamel(s.under);
    if (livery<3) under.rough=.5f;
    Geo g{plane.body};
    Mesh half;
    Geo r{half};
    hull(r,paint,s,livery,detail);
    canopy(r,paint,detail);
    surfaces(plane,r,paint,s,livery,detail);
    turbine(r,paint,detail);
    sponson(r,paint,under,detail);
    gunnery(r,g,detail);
    mirrorBody(g,half);
    doors(plane,under,detail);
    Mesh right;
    duct({right},paint,s,livery,detail);
    for (float side : {-1.f,1.f}) {
        auto& fan=plane.fans.emplace_back(Aircraft::Fan{{Hub.x,side*Hub.y,Hub.z},Bore,right});
        if (side>0) continue;
        for (auto& v : fan.mesh.vertices) {v.p.y=-v.p.y; v.n.y=-v.n.y;}
        for (std::size_t i=0;i<fan.mesh.indices.size();i+=3) std::swap(fan.mesh.indices[i+1],fan.mesh.indices[i+2]);
    }
    if (detail<2) for (float side : {-1.f,1.f}) g.ellipsoid({-7.95f,side*2.62f,4.95f},{.09f,.03f,.04f},lit(0xf4f6ff,1.2f),detail ? 6 : 12,detail ? 4 : 6);
    if (detail==2) return;
    const auto left=[](float x,float v){V3 p=armour(x,v); p.y=-p.y; return p;};
    const Mat ink{s.mark,.45f};
    script(g,armour,false,{-4.55f,.30f},{.22f,0},{0,-.085f},s.number,ink,2,.022f);
    script(g,left,true,{-4.55f,.30f},{-.22f,0},{0,-.085f},s.number,ink,2,.022f);
    if (detail) return;
    script(g,armour,false,{1.55f,.50f},{.085f,0},{0,-.034f},s.house,ink,2,.022f);
    script(g,left,true,{1.55f,.50f},{-.085f,0},{0,-.034f},s.house,ink,2,.022f);
    script(g,armour,false,{-1.0f,.545f},{.045f,0},{0,-.018f},"DOOR  SLIDE AFT",ink,1,.036f);
    script(g,left,true,{-1.0f,.545f},{-.045f,0},{0,-.018f},"DOOR  SLIDE AFT",ink,1,.036f);
    // Wire cutters, aerials, a beacon and the probe.
    g.beam({6.25f,0,2.42f},{6.02f,0,2.84f},.16f,.025f,Gun);
    g.beam({-3.9f,0,3.55f},{-4.1f,0,4.02f},.26f,.022f,Pale);
    g.tube({-5.3f,.12f,3.4f},{-5.75f,.14f,4.35f},.006f,Dark,5);
    g.ellipsoid({-.8f,0,3.68f},{.09f,.07f,.07f},lit(0xff3422,1.1f),12,7);
    g.tube({7.9f,.33f,2.0f},{8.5f,.36f,2.02f},.014f,Alloy,8);
}

constinit const Fittings HarrowFit{
    .lamp={5.42f,0,1.08f},.jets={{{-3.7f,.82f,3.5f}}},.nozzle=.2f,
    .tip={.35f,7.74f,3.09f},.tail={-7.95f,0,3.2f},
    .eye={3.28f,0,3.36f},.main={-.32f,1.24f,1.48f},.noseRadius=.27f,.mainRadius=.37f,.halfWidth=.24f,
    .paint=0x4a4f45,.burner=0,.draw=harrow,.muzzle={7.864f,.09f,.829f},
    .nose={5.42f,0,1.42f},
    .coats={0xc2a878,0x1d2024,0xe9e8e1,0x27466e},
};

} // namespace night

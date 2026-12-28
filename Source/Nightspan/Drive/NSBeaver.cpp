#include "NSAirwork.h"

namespace night {
namespace {
using namespace airwork;

// De Havilland Canada DHC-2 on amphibious floats: span 14.63 m, 10.1 m from the bows to the rudder, 4.19 m tall on its wheels.
// Afloat the water stands .78 m above the bottom of the wheels, .42 m up the keels.
constexpr float FloatY=1.42f,Deck=1.22f,Thrust=2.48f,Hinge=-5.2f;
constexpr Mat Cloth{0x5b4a38,.86f}, Shell{0x2b3034,.62f}, Lining{0x7d6e58,.82f,0,.14f}, Grip{0x24282b,.93f}, Bay{0x4c5a4a,.7f};

struct Scheme {RGB belly,line,floats,deck; std::string_view house,mark;};
constexpr std::array<Scheme,LiveryCount> Schemes{{
    {0xd9b23a,0x17191c,0xb9c0c4,0x3a3f44,"PORT SABLE AIR","PS-DHB"},
    {0xb23a2a,0x1c2f45,0xe7e5dc,0xb23a2a,"SALTGLASS","PS-614"},
    {0xe9e0c8,0xd0932f,0xe9e0c8,0x2f3b33,"KILN FREIGHT","PS-207"},
    {0xd8d6cc,0xe2571f,0x9ba39f,0xe2571f,"BAY RESCUE","PS-911"},
    {0x24333f,0xf0c33c,0xc9ced0,0x24333f,"RIMEHOOK","PS-350"}
}};

Ring frames(float x) {
    return {section(x,{{-5.17f,.07f},{-4.6f,.16f},{-3,.38f},{-1.7f,.575f},{-.7f,.655f},{.9f,.665f},{1.6f,.645f},{2.12f,.585f}}),
            section(x,{{-5.17f,3.f},{-3,3.09f},{-1.7f,3.24f},{-.72f,3.42f},{.9f,3.45f},{1.02f,3.43f},{1.62f,3.08f},{2.12f,3.05f}}),
            section(x,{{-5.17f,2.86f},{-3,2.68f},{-.7f,2.52f},{1.2f,2.5f},{2.12f,2.48f}}),
            section(x,{{-5.17f,2.68f},{-4.6f,2.55f},{-3,2.21f},{-1.7f,1.95f},{-.7f,1.83f},{.9f,1.8f},{1.6f,1.83f},{2.12f,1.91f}}),
            section(x,{{-5.17f,2},{-3,2.5f},{-1.4f,3.9f},{1,4.1f},{1.7f,2.9f},{2.12f,2.15f}})};
}

V3 mainplane(float y,float v,float side) {
    const float lead=section(y,{{0,.92f},{6.8f,.92f},{7.1f,.85f},{7.26f,.66f},{7.32f,.45f}});
    const float chord=section(y,{{0,1.59f},{6.8f,1.59f},{7.1f,1.44f},{7.26f,1.05f},{7.32f,.7f}});
    return airfoil({lead,y,3.42f+.035f*y},chord,.158f*chord,{1,.035f},v,side,.62f);
}
V3 tailplane(float y,float v,float side) {
    const float lead=section(y,{{0,-4.22f},{2,-4.36f},{2.3f,-4.47f},{2.41f,-4.7f}});
    const float rear=section(y,{{0,-5.62f},{2,-5.58f},{2.3f,-5.44f},{2.41f,-5.2f}});
    return airfoil({lead,y,3.06f},lead-rear,.10f*(lead-rear),{1,0},v,side);
}
V3 upright(float z,float v,float side) {
    const float lead=section(z,{{2.66f,-3.5f},{3.05f,-3.62f},{3.3f,-4.2f},{3.7f,-4.5f},{4,-4.72f},{4.14f,-4.95f},{4.19f,-5.2f}});
    const float rear=section(z,{{2.66f,-5.66f},{3.1f,-5.85f},{3.7f,-5.84f},{4,-5.72f},{4.14f,-5.55f},{4.19f,-5.35f}});
    return airfoil({lead,0,z},lead-rear,std::min(.15f,.10f*(lead-rear)),{0,1},v,side);
}

// One float about its own keel line, right half. v runs from the middle of the deck over gunwale and chine to the keel.
struct FloatLines {float beam,deck,chine,keel;};
FloatLines lines(float x,bool fore) {
    const float beam=section(x,{{-3.35f,.08f},{-2.6f,.24f},{-1.2f,.40f},{.22f,.495f},{2,.495f},{3.1f,.43f},{3.8f,.29f},{4.16f,.14f},{4.28f,.03f}});
    const float deck=section(x,{{-3.35f,1.13f},{-1,1.2f},{2,Deck},{3.3f,1.2f},{4,1.12f},{4.28f,1.0f}});
    if (fore) return {beam,deck,section(x,{{.22f,.56f},{2,.59f},{3.1f,.73f},{3.8f,.87f},{4.28f,.96f}}),
                      section(x,{{.22f,.36f},{2,.37f},{3,.47f},{3.7f,.67f},{4.28f,.94f}})};
    return {beam,deck,section(x,{{-3.35f,1.02f},{-1.5f,.76f},{.22f,.63f}}),section(x,{{-3.35f,.93f},{-1.5f,.64f},{.22f,.48f}})};
}
V3 floatDeck(float x,float v) {const auto f=lines(x,x>.2f); return {x,.93f*f.beam*v,f.deck-.075f*v*v*v};}
V3 floatSide(float x,float v,bool fore) {
    const auto f=lines(x,fore);
    const V3 a=floatDeck(x,1);
    return {x,lerp(a.y,f.beam,std::sqrt(sat(2*v-v*v))),lerp(a.z,f.chine,v)};
}
V3 floatKeel(float x,float v,bool fore) {
    const auto f=lines(x,fore);
    return {x,f.beam*(1-v),lerp(f.chine,f.keel,v)+.035f*std::sin(Pi*v)*f.beam/.5f};
}

void pontoon(Geo g,const Scheme& s,int detail) {
    const Mat skinned=enamel(s.floats),stripe=enamel(s.line);
    const int n=detail==0 ? 1 : detail==1 ? 2 : 5;
    const auto run=[&](float a,float b,bool fore,int count) {
        count=std::max(1,count/n);
        const auto x=[=](float u){return lerp(a,b,u);};
        skin(g,skinned,count,detail==2 ? 1 : 4/n,[&](float u,float v){return floatDeck(x(u),v);});
        skin(g,skinned,count,detail==0 ? 5 : detail==1 ? 2 : 1,[&](float u,float v){return floatSide(x(u),v,fore);});
        // The after bottom stays open over the wheel, between the keel and .36 of the half beam.
        const float shut=!fore && detail<2 && a<-.98f && b>.0f ? .64f : 1.f;
        if (shut==1) skin(g,skinned,count,detail==0 ? 4 : 1,[&](float u,float v){return floatKeel(x(u),v,fore);});
        else {
            for (auto [p,q,w] : {std::tuple{a,-.95f,1.f},{-.95f,.12f,shut},{.12f,b,1.f}})
                skin(g,skinned,std::max(1,int((q-p)/(.2f*n))),4/n,[&](float u,float v){return floatKeel(lerp(p,q,u),v*w,fore);});
        }
    };
    run(-3.35f,-1.6f,false,8); run(-1.6f,.22f,false,8); run(.22f,2,true,6); run(2,4.28f,true,14);
    // Transom, step and the rubber of the bow.
    const auto close=[&](float x,bool fore,bool ahead,Mat m) {
        const auto f=lines(x,fore);
        const V3 mid{x,0,.5f*(f.deck+f.keel)};
        std::array<V3,5> rim{floatDeck(x,0),floatDeck(x,1),floatSide(x,.4f,fore),floatSide(x,1,fore),floatKeel(x,1,fore)};
        for (int i=0;i<4;++i) ahead ? g.tri(mid,rim[i+1],rim[i],m) : g.tri(mid,rim[i],rim[i+1],m);
    };
    close(-3.35f,false,false,skinned); close(4.28f,true,true,rubber());
    const auto a=lines(.22f,true),b=lines(.22f,false);
    g.quad({.22f,0,a.keel},{.22f,0,b.keel},{.22f,b.beam,b.chine},{.22f,a.beam,a.chine},skinned);
    if (detail==2) return;
    const float x0=-.95f,x1=.12f,w=.175f,top=1.16f,lip=.52f;
    const auto lip2=[&](float x){return floatKeel(x,.64f,false).z;};
    g.quad({x0,0,top},{x0,w,top},{x1,w,top},{x1,0,top},Bay);
    g.quad({x0,w,lip2(x0)},{x1,w,lip2(x1)},{x1,w,top},{x0,w,top},Bay);
    g.quad({x0,0,lip},{x0,w,lip2(x0)},{x0,w,top},{x0,0,top},Bay);
    g.quad({x1,w,lip2(x1)},{x1,0,lip-.04f},{x1,0,top},{x1,w,top},Bay);
    // Dark, rough walkway and a painted line under the gunwale.
    overlay(g,Mat{s.deck,.9f},floatDeck,false,{-2.2f,.0f},{3.1f,.72f},detail ? 6 : 18,2,.006f);
    const auto side=[](float x,float v){return floatSide(x,v,x>.22f);};
    overlay(g,stripe,side,false,{-3.1f,.16f},{3.55f,.29f},detail ? 12 : 24,1,detail ? .016f : .006f);
    skin(g,rubber(),6,detail ? 3 : 6,[&](float u,float v) { // Bow bumper.
        const V2 d=dir(Pi*v);
        const float x=4.10f+.24f*std::sin(.5f*Pi*u),f=std::cos(.5f*Pi*u);
        return V3{x,(.17f*f+.004f)*d.y,1.f+.125f*f*d.x};
    });
    if (detail) return;
    // Spray rails, bulkhead seams with their rivets, hatches, cleats and pump cups.
    for (float x : {-2.7f,-1.95f,-1.2f,.95f,1.75f,2.55f,3.2f,3.75f}) {
        seam(g,side,false,{x,.02f},{x,.98f},.010f,Mat{0x7d858a,.5f},.004f);
        const auto bottom=[&](float q,float v){return floatKeel(q,v,x>.22f);};
        seam(g,bottom,false,{x,.03f},{x,.97f},.010f,Mat{0x7d858a,.5f},.004f);
        for (int i=0;i<13;++i) pane(g,side,false,{x+.035f,.05f+.07f*i},{.006f,.006f},Alloy,5,.004f);
    }
    skin(g,Alloy,24,1,[&](float u,float v) {
        V3 p=floatSide(lerp(.3f,4.0f,u),1,true);
        return p+V3{0,.045f*v,-.028f*v};
    });
    skin(g,Alloy,24,1,[&](float u,float v) {
        V3 p=floatSide(lerp(.3f,4.0f,u),1,true);
        return p+V3{0,.045f*v,-.028f*v-.004f};
    },true);
    for (float x : {-1.6f,-.35f,2.1f}) hatch(g,floatDeck,false,{x,.0f},{x+.42f,.5f},.012f);
    for (float x : {-2.5f,-1.0f,.6f,1.5f,2.9f}) pane(g,floatDeck,false,{x,.84f},{.03f,.03f},rubber(),12,.012f);
    for (float x : {3.55f,-2.85f}) {
        const float z=floatDeck(x,0).z;
        g.tube({x,0,z},{x,0,z+.045f},.018f,Alloy,8);
        g.tube({x-.09f,0,z+.05f},{x+.09f,0,z+.05f},.014f,Alloy,8);
    }
}

// Pratt and Whitney R-985: nine cylinders round a crankcase, seen through the open front of the cowling.
void engine(Geo g,Mat cowl,Mat nose,int detail) {
    const int sides=detail==0 ? 40 : detail==1 ? 18 : 10;
    const auto shell=[](float x) {return section(x,{{1.98f,.60f},{2.2f,.645f},{2.55f,.665f},{2.85f,.65f},{2.98f,.615f},{3.03f,.575f}});};
    Geo e=g.local(V3{0,0,Thrust});
    lathe(e,cowl,detail==0 ? 9 : 3,sides,[&](float u){const float x=lerp(1.98f,2.8f,u); return V2{x,shell(x)};});
    lathe(e,nose,detail==0 ? 5 : 2,sides,[&](float u){const float x=lerp(2.8f,3.03f,u); return V2{x,shell(x)};});
    lathe(e,nose,detail==0 ? 5 : 1,sides,[&](float u){const float a=Pi*u; return V2{3.03f+.03f*std::sin(a),.56f+.015f*std::cos(a)};});
    lathe(e,Dark,2,sides,[&](float u){return V2{lerp(3.03f,1.98f,u),lerp(.545f,.585f,u)};});
    lathe(e,Dark,1,sides,[&](float u){return V2{2.0f,lerp(.59f,.05f,u)};}); // Firewall baffle.
    lathe(e,steel(0x6d7479,.42f),detail==0 ? 8 : 3,detail==0 ? 20 : 8,[&](float u) {
        return V2{lerp(2.42f,3.2f,u),section(u,{{0,.25f},{.45f,.25f},{.6f,.19f},{.85f,.15f},{1,.07f}})};
    });
    if (detail==2) return;
    const Mat fins=steel(0x4a4f53,.5f),head=steel(0x8d9499,.4f),rod=steel(0xb9c0c4,.25f);
    for (int i=0;i<9;++i) {
        const V2 d=dir(Tau*i/9);
        const auto at=[&](float r,float x,float side=0){return V3{x,d.x*r-d.y*side,d.y*r+d.x*side};};
        const int n=detail ? 6 : 12;
        e.tube(at(.22f,2.62f),at(.50f,2.62f),.062f,Dark,n);
        if (detail) {e.tube(at(.28f,2.62f),at(.51f,2.62f),.098f,fins,n); continue;}
        for (int k=0;k<9;++k) e.tube(at(.27f+.027f*k,2.62f),at(.281f+.027f*k,2.62f),k>5 ? .108f : .095f,k>5 ? head : fins,n);
        for (float s : {-1.f,1.f}) {
            e.tube(at(.20f,2.78f,.028f*s),at(.50f,2.73f,.06f*s),.011f,rod,6);
            e.ellipsoid(at(.515f,2.70f,.06f*s),{.055f,.035f,.035f},head,8,5);
        }
        e.tube(at(.44f,2.70f,.02f),at(.44f,2.80f,.02f),.012f,Mat{0x9a3a22,.6f},6);
    }
    lathe(e,Dark,2,20,[](float u){return V2{2.80f+.02f*u,lerp(.245f,.2f,u)};});
    e.torus({2.83f,0,0},{1,0,0},.235f,.013f,steel(0x9b7a3c,.4f),24,6); // Ignition ring.
    for (int i=0;i<6;++i) {
        const V2 d=dir(Tau*(i+.5f)/6);
        e.ellipsoid({2.93f,.17f*d.x,.17f*d.y},{.02f,.014f,.014f},rod,6,4);
    }
}

void airframe(Aircraft& plane,Geo g,Geo f,Mat paint,const Scheme& s,int livery,int detail) {
    const Mat belly=enamel(s.belly),line=enamel(s.line);
    const auto body=loft(frames);
    // The windscreen and windows are real openings. Heights in metres set the lines along the body.
    constexpr std::array<float,16> cuts{-5.17f,-4.2f,-3.2f,-2.35f,-1.62f,-1.05f,-.94f,-.06f,.05f,.86f,1.0f,1.06f,1.52f,1.60f,1.8f,2.12f};
    const auto level=[&](int j,float x) {
        const Ring r=frames(x);
        const float t=smooth(-4.8f,1.6f,x);
        float low=2.36f,high=2.45f; // The cheat line.
        if (livery==0) {high=2.43f+.30f*smooth(-1,-4.6f,x); low=high-lerp(.05f,.17f,t);}
        if (livery==1) {high=2.05f+.98f*smooth(1.6f,-4.6f,x); low=high-.09f;}
        if (livery==2) {high=2.62f+.22f*smooth(-1.5f,-5,x); low=high-.07f;}
        if (livery==3) {high=2.30f+.4f*smooth(-1.5f,-5,x); low=high-.20f;}
        if (livery==4) {high=2.58f+.28f*smooth(-1,-5,x); low=high-.14f;}
        switch (j) {
            case 0: return 0.f;
            case 1: return x>1.02f ? .035f : 0.f;
            case 2: return std::max(x>1.02f ? .036f : 0.f,girth(r,3.25f));
            case 3: return girth(r,std::max(2.74f,high+.02f));
            case 4: return girth(r,high);
            case 5: return girth(r,low);
            default: return 1.f;
        }
    };
    const Mat pane1=detail ? glass() : clear(92);
    const auto window=[&](int i,int j) {return (j==2 && (i==4 || i==6 || i==8 || i==11)) || (j==1 && i==11);};
    constexpr std::array<float,6> far{-5.17f,-3.2f,-1.62f,1.0f,1.6f,2.12f};
    constexpr std::array<int,5> stand{0,3,6,11,14}; // The near cell each far one stands for.
    const auto shell=[&](int i,int j)->const Mat* {
        if (detail==2) i=stand[std::size_t(i)];
        if (window(i,j)) return &pane1;
        if (i==11 || i==12 || i==10) if (j<3) return &paint;
        return j<4 ? &paint : j==4 ? &line : &belly;
    };
    plates(g,body,detail<2 ? std::span<const float>{cuts} : std::span<const float>{far},6,level,detail==0 ? .22f : detail==1 ? .7f : 3,detail==0 ? 30 : detail==1 ? 14 : 4,shell);
    // Black antiglare panel ahead of the windscreen.
    if (detail<2) overlay(g,Mat{0x15181b,.85f},body,false,{1.62f,0},{2.12f,.20f},3,detail ? 3 : 6,.006f);
    skin(g,paint,1,detail ? 6 : 14,[&](float u,float v){const V3 p=body(-5.17f,v); return lerp(V3{-5.17f,0,2.84f},p,u);},true);
    const Mat cowl=livery==2 || livery==4 ? belly : paint;
    if (detail<2) for (int i=0;i<2;++i) seam(g.local(V3{0,0,Thrust}),[](float x,float v){return V3{x,.667f*std::sin(Pi*v),.667f*std::cos(Pi*v)};},false,{2.56f,.02f+.5f*i},{2.56f,.48f+.5f*i},.010f);

    // Wing with slotted flaps and drooping ailerons.
    const int span=detail==0 ? 8 : detail==1 ? 3 : 1,chord=detail==0 ? 14 : detail==1 ? 6 : 2;
    const Mat tips=livery==3 ? line : paint,under=paint;
    if (detail==2) {
        panelled(g,mainplane,0,6.9f,1.f,2,2,paint,under);
        panelled(g,mainplane,6.9f,7.32f,1.f,1,2,tips,tips);
        wingtip(g,mainplane,7.32f,{0,.012f,0},2,tips);
    } else {
        panelled(g,mainplane,0,.74f,1.f,1,chord,paint,under);
        panelled(g,mainplane,.74f,3.84f,.69f,span,chord,paint,under);
        panelled(g,mainplane,3.84f,6.7f,.73f,span,chord,paint,under);
        panelled(g,mainplane,6.7f,7.32f,1.f,detail ? 3 : 8,chord,tips,tips);
        wingtip(g,mainplane,7.32f,{0,.012f,0},detail ? 4 : 12,tips);
        // Beads pressed into the skins of all moving surfaces.
        const auto beads=[&](Geo to,const auto& w,float a,float b,float from,float every) {
            if (detail) return;
            Mat ridge=paint; ridge.color=tint(paint.color,1.14f);
            for (float side : {1.f,-1.f}) for (float q=a;q<=b;q+=every)
                seam(to,[&](float u,float v){return w(u,v,side);},side<0,{q,from},{q,.985f},.022f,ridge,.006f);
        };
        Geo flap=control(plane,mainplane,.76f,3.82f,.69f,{.flap=-.75f},span,detail ? 3 : 6,paint,under);
        beads(flap,mainplane,.86f,3.78f,chordwise(.80f),.122f);
        mirrorPart(plane);
        Geo aileron=control(plane,mainplane,3.86f,6.68f,.73f,{.aileron=.38f,.flap=-.22f},span,detail ? 3 : 6,paint,under);
        beads(aileron,mainplane,3.95f,6.64f,chordwise(.82f),.122f);
        mirrorPart(plane);
        Geo elevator=control(plane,tailplane,.13f,2.02f,[](float y){return (tailplane(y,0,0).x+5.02f)/(tailplane(y,0,0).x-tailplane(y,1,0).x);},{.elevator=.42f},span,detail ? 3 : 6,paint,paint);
        beads(elevator,tailplane,.22f,1.98f,.72f,.11f);
        mirrorPart(plane);
    }
    const auto post=[](float y){return (tailplane(y,0,0).x+5.02f)/(tailplane(y,0,0).x-tailplane(y,1,0).x);};
    if (detail==2) panelled(g,tailplane,0,2.41f,1.f,1,2,paint,paint);
    else {
        panelled(g,tailplane,0,.11f,.54f,1,chord,paint,paint);
        panelled(g,tailplane,.11f,2.04f,post,span,chord,paint,paint);
        panelled(g,tailplane,2.04f,2.41f,1.f,detail ? 2 : 6,chord,tips,tips);
        wingtip(g,tailplane,2.41f,{0,.01f,0},detail ? 4 : 10,tips);
    }
    // Lift strut, jury strut and the cuff where it meets the wing.
    const V3 foot{.42f,.62f,1.93f},head=mainplane(3.46f,chordwise(.30f),-1);
    faired(g,foot,head,.21f,.075f,paint,detail==0 ? 16 : detail==1 ? 8 : 4);
    if (detail<2) {
        faired(g,lerp(foot,head,.92f),head+V3{0,.03f,.03f},.34f,.13f,paint,detail ? 6 : 14);
        faired(g,lerp(foot,head,0)-V3{0,.03f,.01f},lerp(foot,head,.05f),.32f,.13f,paint,detail ? 6 : 14);
    }

    // On the centre line: fin, rudder with its water-going lower half and a ventral fin for the floats.
    const auto stern=[](float z){const float a=upright(z,0,0).x; return std::min(.96f,(a-Hinge)/(a-upright(z,1,0).x));};
    const Mat finPaint=livery==3 ? line : livery==1 ? belly : paint;
    if (detail==2) panelled(f,upright,2.9f,4.19f,1.f,3,2,finPaint,finPaint);
    else {
        panelled(f,upright,2.95f,3.96f,stern,detail ? 4 : 12,chord,finPaint,finPaint);
        panelled(f,upright,3.96f,4.19f,1.f,detail ? 3 : 8,chord,finPaint,finPaint);
        wingtip(f,upright,4.19f,{0,0,.012f},detail ? 4 : 10,finPaint);
        Geo r=control(plane,upright,2.70f,3.94f,stern,{.rudder=.45f},detail ? 4 : 10,detail ? 3 : 6,finPaint,finPaint);
        if (!detail) {
            Mat ridge=finPaint; ridge.color=tint(finPaint.color,1.14f);
            for (float side : {1.f,-1.f}) for (float z=2.80f;z<3.92f;z+=.11f)
                seam(r,[&](float u,float v){return upright(u,v,side);},side<0,{z,chordwise(std::min(.97f,stern(z)+.09f))},{z,.985f},.022f,ridge,.006f);
        }
    }
    const Fin keel{{-3.7f,0,2.44f},{-4.35f,0,2.08f},1.15f,.55f,.07f,.05f};
    skin(f,paint,1,detail==0 ? 10 : 2,[&](float u,float v){return keel(u,v,1);});
    skin(f,paint,1,detail==0 ? 10 : 2,[&](float u,float v){return keel(u,v,-1);},true);
    engine(f,cowl,livery==0 ? line : livery==3 ? line : cowl,detail);
}

void cabin(Geo g,Geo f,int detail) {
    // Trim closes the far side, seen from inside through the windows.
    constexpr std::array<float,11> cuts{-1.72f,-1.62f,-1.05f,-.94f,-.06f,.05f,.86f,1.0f,1.06f,1.52f,1.58f};
    const auto wall=[&](float x,float v){const Ring r=frames(x); return loft([&](float){return Ring{r.half-.018f,r.top-.014f,r.mid,r.low+.04f,r.square};})(x,v);};
    const auto level=[](int j,float x) {
        const Ring r=frames(x);
        return j==0 ? 0.f : j==1 ? (x>1.02f ? .035f : 0.f) : j==2 ? std::max(x>1.02f ? .036f : 0.f,girth(r,3.25f)) : j==3 ? girth(r,2.74f) : 1.f;
    };
    plates(g,wall,cuts,4,level,.3f,16,[&](int i,int j)->const Mat* {
        if ((j==2 && (i==1 || i==3 || i==5 || i==8)) || (j==1 && i==8)) return nullptr;
        return j==3 ? &Shell : &Lining;
    },true);
    skin(f,Grip,detail ? 4 : 11,1,[&](float u,float v) { // The floor narrows with the hull.
        const float x=lerp(-1.7f,1.56f,u),half=std::min(.62f,flank(frames(x),1.98f)-.04f);
        return V3{x,lerp(-half,half,v),1.98f};
    });
    const int fan=detail ? 6 : 16;
    for (int i=0;i<fan;++i) { // Bulkheads that fit the hull.
        const float a=float(i)/fan,c=float(i+1)/fan;
        g.tri({-1.7f,0,2.6f},wall(-1.7f,c),wall(-1.7f,a),Lining);
        g.tri({1.57f,0,2.5f},wall(1.57f,a),wall(1.57f,c),Shell);
    }
    // Panel with its round dials, the throw-over yoke and the overhead levers.
    f.box({1.42f,0,2.72f},{.12f,1.10f,.34f},Ink);
    f.beam({1.34f,0,2.90f},{1.58f,0,2.93f},1.16f,.03f,Dark);
    for (int i=0;i<10;++i) {
        const V3 at{1.355f,-.46f+.115f*(i%5)*(i<5 ? 1.f : 1.02f)+(i<5 ? 0.f : .02f),i<5 ? 2.80f : 2.68f};
        f.tube(at,at-V3{.012f,0,0},.047f,Alloy,14);
        f.tube(at-V3{.011f,0,0},at-V3{.014f,0,0},.040f,lit(0x1b2a26,.7f),14);
        f.beam(at-V3{.016f,0,0},at+V3{-.016f,.02f,.024f},.005f,.004f,lit(0xf2e7c4,1.4f));
    }
    f.box({1.34f,.36f,2.74f},{.02f,.26f,.16f},lit(0x2f8fa8,.9f));
    f.tube({1.40f,0,2.60f},{1.02f,-.28f,2.62f},.022f,Alloy,8);
    f.torus({1.0f,-.28f,2.64f},unit(V3{1,0,-.25f}),.13f,.014f,rubber(),20,6);
    f.tube({1.0f,-.41f,2.64f},{1.0f,-.15f,2.64f},.012f,Dark,6);
    for (float s : {-1.f,1.f}) {
        chair(f.local(V3{.42f,s*.30f,2.30f}),.42f,Cloth,Dark,detail);
        chair(f.local(V3{-.62f,s*.30f,2.30f}),.42f,Cloth,Dark,detail);
        for (float x : {.42f,-.62f}) f.box({x,s*.30f,2.01f},{.34f,.26f,.12f},Dark);
    }
    f.beam({-1.55f,0,2.2f},{-1.1f,0,2.2f},.9f,.42f,Mat{0x9a8461,.8f}); // Baggage under a net.
    for (int i=0;i<3;++i) f.tube({1.36f,.03f*(i-1),2.92f},{1.27f,.03f*(i-1),2.98f},.007f,Alloy,5);
}

void rigging(Geo g,Geo f,Mat paint,int detail) {
    const int n=detail==0 ? 12 : detail==1 ? 7 : 4;
    const Mat tube=paint;
    // Two N frames a side, spreader bars between the floats and crossed wires.
    const float inner=FloatY-.22f,z=Deck-.03f;
    const V3 frontTop{1.55f,.46f,1.88f},rearTop{-.55f,.52f,1.86f};
    faired(g,{1.75f,inner,z},frontTop,.13f,.05f,tube,n);
    faired(g,{-.75f,inner,z},rearTop,.13f,.05f,tube,n);
    faired(g,{.55f,inner,z},rearTop+V3{.04f,0,0},.11f,.045f,tube,n);
    faired(g,{1.70f,FloatY+.2f,z},frontTop+V3{-.06f,.05f,0},.10f,.04f,tube,n);
    for (float x : {1.62f,-.66f}) faired(f,{x,-FloatY+.3f,Deck-.10f},{x,FloatY-.3f,Deck-.10f},.15f,.055f,tube,n);
    if (detail==2) return;
    for (float x : {1.62f,-.66f}) f.tube({x,-inner+.1f,z},{x,.46f,1.87f},.007f,Alloy,4,false),f.tube({x,inner-.1f,z},{x,-.46f,1.87f},.007f,Alloy,4,false);
    // Steps up to both doors.
    for (float x : {.30f,.66f}) g.tube({x,1.14f,z},{x,.66f,1.98f},.016f,Alloy,6);
    for (float t : {.28f,.56f,.84f}) {
        const V3 p=lerp(V3{.30f,1.14f,z},V3{.30f,.66f,1.98f},t);
        g.beam(p,p+V3{.36f,0,0},.09f,.022f,Grip);
    }
}

void trim(Geo g,Geo f,const Scheme& s,int detail) {
    const auto body=loft(frames);
    const auto pit=[](float x,float z){return V2{x,girth(frames(x),z)};};
    const Mat metal{0x23272b,.6f};
    // Rubber round every pane, and the posts of the windscreen.
    const float w=detail ? .035f : .026f;
    for (auto [a,b] : {std::pair{.05f,.86f},{-.94f,-.06f},{-1.62f,-1.05f}}) {
        const V2 p0=pit(a,3.25f),p1=pit(b,3.25f),q0=pit(a,2.74f),q1=pit(b,2.74f);
        seam(g,body,false,p0,p1,w,metal,.008f); seam(g,body,false,p1,q1,w,metal,.008f);
        seam(g,body,false,q1,q0,w,metal,.008f); seam(g,body,false,q0,p0,w,metal,.008f);
    }
    seam(g,body,false,{1.06f,.04f},{1.52f,.04f},.022f,metal,.008f);
    seam(g,body,false,pit(1.52f,2.74f),{1.52f,.02f},w,metal,.008f);
    seam(g,body,false,pit(1.06f,2.74f),{1.06f,.02f},w,metal,.008f);
    seam(g,body,false,pit(1.06f,2.74f),pit(1.52f,2.74f),w,metal,.008f);
    const V2 port=pit(-2.02f,2.86f);
    const V3 out=facing(body,port.x,port.y,false),eye=body(port.x,port.y);
    g.tube(eye-out*.03f,eye+out*.012f,.17f,metal,detail ? 10 : 28);
    g.tube(eye,eye+out*.017f,.142f,lit(0xffd9a0,.9f),detail ? 10 : 28);
    if (detail) return;
    // Doors with hinges and handles, frames, stringer laps and their rivets.
    const Mat cut{0x2a2f33,.6f};
    for (auto [a,b] : {std::pair{.0f,.93f},{-1.0f,-.02f}}) {
        const V2 p=pit(a,3.31f),q=pit(b,3.31f),r=pit(b,1.95f),t=pit(a,1.95f);
        for (auto [m,n] : {std::pair{p,q},{q,r},{r,t},{t,p}}) seam(g,body,false,m,n,.010f,cut,.012f);
        const V3 h=body(a+.07f,pit(a+.07f,2.62f).y)+V3{0,.022f,0};
        g.beam(h,h+V3{.13f,0,0},.018f,.026f,Alloy);
        for (float z : {2.2f,3.05f}) {const V3 k=body(b,pit(b,z).y)+V3{0,.008f,0}; g.beam(k-V3{.05f,0,0},k+V3{.05f,0,0},.012f,.035f,Alloy);}
    }
    for (float x : {-4.55f,-3.9f,-3.2f,-2.5f,-1.72f}) {
        seam(g,body,false,{x,.02f},{x,.98f},.008f,cut,.011f);
        for (int i=0;i<26;++i) pane(g,body,false,{x+.03f,.03f+.037f*i},{.005f,.005f},Alloy,5,.012f);
    }
    for (float z : {2.95f,2.72f}) for (int i=0;i<44;++i) {
        const float x=-4.9f+.07f*i;
        const Ring r=frames(x);
        if (z<r.top-.03f) pane(g,body,false,{x,girth(r,z)},{.005f,.005f},Alloy,5,.012f);
    }
    // Wing ribs in rivets, tank caps, tie-down ring, landing light and pitot.
    const auto top=[](float y,float v){return mainplane(y,v,1);};
    for (float c : {.10f,.32f,.66f}) seam(g,top,false,{.8f,chordwise(c)},{6.7f,chordwise(c)},.008f,cut,.005f);
    for (float y=1.1f;y<6.7f;y+=.62f) for (int i=0;i<16;++i) pane(g,top,false,{y,chordwise(.08f+.036f*i)},{.005f,.005f},Alloy,5,.005f);
    pane(g,top,false,{4.4f,chordwise(.3f)},{.045f,.045f},Alloy,14,.008f);
    const auto lead=[](float y,float v){return mainplane(y,v,1);};
    overlay(g,glass(0x9fb6c2,.3f),lead,false,{5.3f,.0f},{5.75f,.20f},4,5,.008f);
    g.tube({.84f,6.1f,3.60f},{1.28f,6.1f,3.58f},.012f,Alloy,8); g.tube({1.0f,6.1f,3.60f},{.8f,6.1f,3.66f},.014f,Alloy,6);
    (void)f; (void)s;
}

void gear(Aircraft& plane,int detail) {
    const auto roller=[&](Geo g,V3 at,float r,float w) {
        if (detail==2) g.tube(at-V3{0,.5f*w,0},at+V3{0,.5f*w,0},r,rubber(),7);
        else tire(g,at,r,w,detail);
    };
    // Bow wheels swing forward until their tires stand ahead of the bows as fenders. The main wheels fold aft into the floats.
    auto& nose=plane.legs.emplace_back(Aircraft::Leg{{3.52f,0,.93f},1.72f,{}});
    for (float s : {-1.f,1.f}) {
        Geo g=Geo{nose.mesh}.local(V3{0,s*FloatY,0});
        const V3 hub{.02f,0,.19f-.93f};
        g.tube({0,0,.03f},hub+V3{0,0,.26f},.036f,Pale,detail==0 ? 12 : 6);
        g.beam(hub+V3{0,-.10f,.26f},hub+V3{0,.10f,.26f},.06f,.04f,Alloy);
        for (float t : {-1.f,1.f}) g.beam(hub+V3{0,t*.09f,.27f},hub+V3{0,t*.09f,-.02f},.022f,.045f,Alloy);
        roller(g,hub,.19f,.14f);
    }
    for (float s : {-1.f,1.f}) {
        auto& main=plane.legs.emplace_back(Aircraft::Leg{{0,s*FloatY,.92f},-.5f*Pi,{}});
        Geo g{main.mesh};
        const V3 hub{0,0,.27f-.92f};
        g.tube({0,-.13f,0},{0,.13f,0},.035f,Alloy,detail==0 ? 12 : 6);
        for (float t : {-1.f,1.f}) g.beam({0,t*.115f,.02f},hub+V3{0,t*.115f,-.03f},.03f,.075f,Pale);
        if (!detail) {
            g.tube({.05f,0,-.02f},{.06f,0,-.33f},.026f,Alloy,10);
            g.beam({.04f,-.11f,-.34f},{.04f,.11f,-.34f},.05f,.04f,Pale);
        }
        roller(g,hub,.27f,.17f);
    }
    if (detail==2) return;
    for (float s : {1.f,-1.f}) { // Doors along both edges of each bay.
        const auto edge=[&](float x,float v){V3 p=floatKeel(x,v,false); p.y=FloatY+s*p.y; return p;};
        const V3 a=edge(-.93f,.645f),b=edge(.10f,.645f);
        Geo g=bayDoor(plane,a,(b-a)*s,1.45f);
        for (float lift : {0.f,.014f}) skin(g,lift>0 ? Bay : enamel(0xb9c0c4),4,1,[&](float u,float v){return edge(lerp(-.93f,.10f,u),lerp(.645f,.985f,v))+Up*lift;},(lift>0)==(s>0));
        mirrorPart(plane);
    }
    Geo r=movingPart(plane,{-3.36f,FloatY,.9f},{0,0,-1},{.rudder=.6f});
    r.tube({-3.38f,FloatY,1.18f},{-3.38f,FloatY,.72f},.018f,Alloy,8);
    r.beam({-3.40f,FloatY,1.02f},{-3.62f,FloatY,1.0f},.016f,.05f,Alloy);
    r.beam({-3.42f,FloatY,.74f},{-3.68f,FloatY,.74f},.014f,.40f,Alloy);
    mirrorPart(plane);
}
} // namespace

void beaver(Aircraft& plane,Mat paint,int livery,int detail) {
    const Scheme& s=Schemes[std::size_t(livery)];
    Geo g{plane.body};
    Mesh half,shoe;
    Geo starboard{half};
    Geo part{shoe};
    pontoon(part,s,detail);
    mirrorBody(starboard.local(V3{0,FloatY,0}),shoe);
    airframe(plane,starboard,g,paint,s,livery,detail);
    rigging(starboard,g,enamel(s.floats),detail);
    if (detail<2) trim(starboard,g,s,detail);
    if (!detail) cabin(starboard,g,detail);
    mirrorBody(g,half);
    gear(plane,detail);
    const auto& blades=BeaverFit.props[0];
    auto& prop=plane.props.emplace_back(Aircraft::Prop{blades.hub,blades.turn,{}});
    propeller({prop.mesh},blades,detail);
    lathe({prop.mesh},Pale,detail==0 ? 10 : 4,detail==0 ? 20 : 8,[](float u) {
        return V2{lerp(-.13f,.24f,u),section(u,{{0,.075f},{.25f,.085f},{.4f,.115f},{.6f,.11f},{.85f,.075f},{1,.004f}})};
    });
    if (detail==2) return;
    // Names, numbers under and over the wing, exhaust, aerials and lamps.
    const auto body=loft(frames);
    const auto left=[&](float x,float v){V3 p=body(x,v); p.y=-p.y; return p;};
    const RGB ink=livery==0 || livery==2 ? 0x17191cu : livery==1 ? 0x1c2f45u : livery==3 ? 0x1d2226u : 0xf0ead6u;
    const Mat letter{ink,.4f};
    const float v=girth(frames(-3.3f),livery==1 ? 2.78f : 2.86f);
    script(g,body,false,{-3.35f,v+.015f},{.155f,0},{0,-.16f},s.mark,letter,3,.013f);
    script(g,left,true,{-3.35f,v+.015f},{-.155f,0},{0,-.16f},s.mark,letter,3,.013f);
    if (!detail) {
        const float t=girth(frames(-.9f),2.14f);
        const Mat name=livery==1 ? Mat{0xf0ead6,.4f} : letter;
        script(g,body,false,{-1.32f,t},{.045f,0},{0,-.040f},s.house,name,2,.013f);
        script(g,left,true,{-.64f,t},{-.045f,0},{0,-.040f},s.house,name,2,.013f);
    }
    for (float side : {-1.f,1.f}) {
        const V3 at=side>0 ? mainplane(4.9f,chordwise(.36f),1)+Up*.012f : mainplane(4.9f,chordwise(.36f),-1)-Up*.016f;
        if (side>0) g.text({at.x,at.y,at.z},{0,1,.035f},{1,0,0},s.mark,.62f,letter,.62f);
        else g.text({at.x,-at.y,at.z},{0,-1,.035f},{1,0,0},s.mark,.62f,letter,.62f);
    }
    g.tube({2.05f,.30f,1.98f},{1.72f,.34f,1.78f},.062f,Hot,detail ? 8 : 16,false);
    g.tube({1.72f,.34f,1.78f},{1.40f,.35f,1.74f},.062f,Hot,detail ? 8 : 16,false);
    g.tube({1.401f,.35f,1.74f},{1.398f,.35f,1.74f},.054f,Mat{0x08090a,.9f},detail ? 8 : 16);
    if (!detail) {
        g.beam({-.2f,0,3.50f},{-.32f,0,3.92f},.10f,.018f,Pale); // Whip and blade aerials.
        g.tube({-1.6f,.18f,3.22f},{-2.0f,.24f,3.75f},.005f,Dark,5);
        g.tube({-.4f,0,3.6f},{-4.98f,0,4.17f},.004f,Dark,4,false);
        g.ellipsoid({-4.95f,0,4.2f},{.05f,.03f,.035f},lit(0xff3422,1.2f),10,6);
        for (float y : {-.16f,.16f}) g.beam({1.62f,y,3.10f},{1.33f,y+.10f,3.27f},.012f,.012f,Dark); // Wipers.
    }
    for (float side : {-1.f,1.f}) {
        const V3 tip{.18f,side*7.31f,3.68f};
        if (detail<2) g.ellipsoid(tip,{.09f,.035f,.035f},glass(side>0 ? 0x148367 : 0xb32c26,.36f),detail ? 6 : 14,detail ? 4 : 8);
    }
}

constinit const Fittings BeaverFit{
    .lamp={.93f,5.52f,3.61f},.jets={{}},.nozzle=0,
    .tip={.18f,7.31f,3.68f},.tail={-5.85f,0,3.3f},
    .eye={.52f,0,2.93f},.main={0,FloatY,.92f},.noseRadius=.19f,.mainRadius=.27f,.halfWidth=0,
    .paint=0xd9b23a,.burner=0,.draw=beaver,.muzzle={1.24f,3.66f,3.55f},
    .nose={3.52f,0,.93f},.props={{{{3.24f,0,Thrust},1.295f,.21f,3,1,false,0x1b1e22,0xe8e4d8}}},
    .coats={0xe9e6dc,0x2d5a4a,0x9aa3a0,0x1f5f8a},.crew=false, // Floats at z=.78.
};

} // namespace night

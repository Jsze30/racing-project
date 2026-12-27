#include "NSOutboard.h"

// Constable, made up: the 11 m interceptor of the Port Sable police in 2096. Folded plates, a knuckle with a foam fender in it,
// a wheelhouse with its screen raked against the sun, a bar of blue light and two big outboards.
namespace night {
namespace {

constexpr Mat white{0xeef1f2,.26f}, dark{0x14181d,.48f}, foam=rubber(0x1a1e23), nonskid{0x3a424a,.84f}, liner{0x59636d,.6f}, alloy=steel(0xb4bdc3,.26f), pit{0x07090b,.85f}, hide{0x20262c,.62f};
constexpr Mat blue=lit(0x2f6bff,3.2f), ice=lit(0xe9f3ff,3);
constexpr float Sole=.42f,Sill=1.38f,Head=2.40f;

constexpr std::array<V3,10> Keel{{{-4.75f,0,-.50f},{-3.2f,0,-.53f},{-1.5f,0,-.55f},{0,0,-.55f},{1.6f,0,-.52f},{3.0f,0,-.42f},{4.0f,0,-.22f},{4.6f,0,0},{5.0f,0,.22f},{5.20f,0,.38f}}};
constexpr std::array<V3,10> Chine{{{-4.75f,1.30f,0},{-3.2f,1.36f,0},{-1.5f,1.38f,.01f},{0,1.37f,.04f},{1.6f,1.26f,.11f},{3.0f,1.0f,.20f},{4.0f,.66f,.29f},{4.62f,.37f,.35f},{5.04f,.14f,.385f},{5.22f,0,.40f}}};
constexpr std::array<V3,10> Knuckle{{{-4.80f,1.54f,.62f},{-3.2f,1.59f,.62f},{-1.5f,1.61f,.64f},{0,1.60f,.68f},{1.65f,1.53f,.76f},{3.15f,1.32f,.89f},{4.30f,.98f,1.02f},{5.02f,.62f,1.12f},{5.52f,.28f,1.19f},{5.76f,0,1.22f}}};
constexpr std::array<V3,10> Rail{{{-4.80f,1.50f,.98f},{-3.2f,1.55f,.98f},{-1.5f,1.57f,1.0f},{0,1.56f,1.06f},{1.65f,1.47f,1.16f},{3.2f,1.24f,1.30f},{4.40f,.90f,1.42f},{5.14f,.56f,1.50f},{5.65f,.25f,1.56f},{5.90f,0,1.58f}}};

V3 bottom(float t,float v) {return lerp(curve(Keel,t),curve(Chine,t),v);}
V3 lower(float t,float v) {V3 p=lerp(curve(Chine,t),curve(Knuckle,t),v); p.y*=1-.05f*std::sin(Pi*v)*smooth(.35f,.75f,t); return p;}
V3 upper(float t,float v) {return lerp(curve(Knuckle,t),curve(Rail,t),v);}
V3 rail(float t) {return curve(Rail,t);}

// The house stands on these corners, half of it: aft, abreast of the helm, the cheek, the middle of the screen.
constexpr std::array<V2,5> Plan{{{-1.30f,1.10f},{-.20f,1.12f},{1.18f,1.08f},{1.86f,.60f},{1.98f,0}}};
V3 post(int i,float z) {
    const V2 p=Plan[std::size_t(i)];
    const float k=sat((z-Sill)/(Head-Sill)),front=smooth(.9f,1.9f,p.x);
    return {p.x+.26f*k*front-.03f*k*(1-front),p.y*(1-.065f*k),z};
}

void hullOfIt(Geo g,Mat paint,int detail) {
    const int n=detail==0 ? 38 : detail==1 ? 18 : 6;
    patch(g,Mat{0x20262c,.6f},n,1,bottom,true);
    patch(g,paint,n,detail==0 ? 5 : detail==1 ? 2 : 1,lower,true);
    patch(g,paint,n,1,upper,true);
    const float lift=detail==2 ? .040f : .010f;
    // White slashes on the shoulders of the bow, as on the cars of the force, and a chequered band aft of them.
    for (int i=0;i<3;++i) {
        const float a=.585f+.030f*float(i);
        patch(g,white,detail==0 ? 6 : detail==1 ? 2 : 1,detail==0 ? 6 : 2,[&](float u,float v) {const float t=a+(i==0 ? .024f : .012f)*u+.055f*v; const Frame f=onHull(lower,t,lerp(.06f,.93f,v)); return f.origin+f.z*lift;},true);
    }
    if (detail<2) for (int row=0;row<2;++row) for (int i=0;i<26;++i) {
        const float a=.045f+.0185f*float(i);
        band(g,(i+row)%2 ? white : Mat{0x2f6bff,.3f,0,.25f},1,1,upper,a,a+.0185f,[&](float) {return .30f+.24f*float(row);},[&](float) {return .54f+.24f*float(row);},.009f);
    }
    // Foam fender along the knuckle with a thread of blue light under it.
    std::vector<Sweep> tube,thread;
    const int s=detail==0 ? 28 : detail==1 ? 14 : 5;
    for (int i=0;i<=s;++i) {
        const float t=lerp(.008f,1.f,float(i)/float(s)); // Its end stands proud of the transom.
        const V3 p=curve(Knuckle,t),o=t<.999f ? unit(onHull(lower,t,.97f).z+onHull(upper,t,.03f).z) : V3{1,0,0};
        tube.push_back({p+o*.020f,.055f,.075f});
        thread.push_back({p+o*.018f-Up*.088f,.012f,.010f});
    }
    sweep(g,tube,foam,detail==0 ? 7 : detail==1 ? 4 : 3,1,.35f);
    if (detail<2) sweep(g,thread,blue,3,1);
    if (detail) return;
    for (float v:{.36f,.70f}) strake(g,Mat{0x20262c,.6f},18,bottom,v,0,.86f,.060f,.038f);
    strake(g,dark,22,lower,.0f,0,.94f,.050f,.034f);
    for (int i=0;i<5;++i) band(g,pit,2,1,lower,.10f+.013f*float(i),.109f+.013f*float(i),[](float) {return .48f;},[](float) {return .80f;},.009f);
}

void deck(Geo g,Mat paint,int detail) {
    const int n=detail==0 ? 21 : detail==1 ? 12 : 3;
    constexpr float From=.045f,To=.575f;
    const auto hull=[](float t,float v) {return v<.6f ? lower(t,v/.6f) : upper(t,(v-.6f)/.4f);};
    tub(g,hull,rail,.15f,Sole,From,To,dark,liner,nonskid,n);
    // Fore deck with a raised spine, and the wall behind it.
    const auto fore=[](float u,float v) {const V3 r=rail(lerp(To,1.f,u)); return V3{r.x,r.y*(1-v),r.z+.09f*smooth(.35f,.62f,v)*smooth(1,.75f,u)};};
    patch(g,paint,detail==0 ? 10 : detail==1 ? 5 : 3,detail==0 ? 6 : 2,fore,true);
    patch(g,liner,1,detail==0 ? 6 : 2,[&](float u,float v) {const V3 p=fore(0,v); const float z=lerp(Sole,p.z,u); return V3{p.x,std::min(p.y,(halfBeam(hull,p.x,z)-.02f)*(1-v)),z};},true);
    // Transom with a step on each side of the engines.
    transom(g,Mat{0x20262c,.6f},1,1,bottom);
    transom(g,paint,detail==0 ? 5 : detail==1 ? 2 : 1,detail==0 ? 3 : 1,lower);
    transom(g,paint,1,detail==0 ? 3 : 1,upper);
    const V3 aft=rail(From);
    patch(g,dark,1,1,[&](float u,float v) {const V3 r=rail(lerp(0.f,From,u)); return V3{r.x,r.y*(1-v),r.z+.004f};},true);
    g.quad({aft.x,0,Sole},{aft.x,aft.y-.14f,Sole},{aft.x,aft.y-.14f,aft.z},{aft.x,0,aft.z},liner);
    if (detail==2) return;
    patch(g,nonskid,detail ? 4 : 10,2,[&](float u,float v) {V3 p=fore(lerp(.06f,.72f,u),lerp(.10f,.36f,v)); p.z+=detail ? .030f : .010f; return p;},true);
    // Side rail on posts, grab lines and cleats.
    std::vector<Sweep> top;
    for (int i=0;i<=12;++i) {const V3 r=rail(lerp(.60f,.975f,float(i)/12)); top.push_back({{r.x-.04f,std::max(.04f,r.y-.09f),r.z+.42f*smooth(0,.12f,float(i)/12)+.02f},.017f,.017f});}
    sweep(g,top,alloy,detail ? 5 : 6,1);
    for (int i=1;i<=12;i+=detail ? 5 : 2) g.tube({top[std::size_t(i)].p.x,top[std::size_t(i)].p.y,top[std::size_t(i)].p.z-.45f},top[std::size_t(i)].p,.014f,alloy,detail ? 4 : 7);
    pipe(g,{{-4.45f,1.42f,.99f},{-4.40f,1.42f,1.40f},{-3.0f,1.46f,1.42f},{-1.72f,1.48f,1.42f},{-1.62f,1.48f,1.01f}},.019f,alloy,detail ? 5 : 6,detail ? 1 : 3);
    if (detail) return;
    for (float x:{-3.7f,-2.6f}) g.tube({x,1.45f,.99f},{x,1.45f,1.42f},.015f,alloy,7);
    for (float t:{.055f,.32f,.90f}) {const V3 r=rail(t); cleat(g,{r.x,r.y-.075f,r.z+.010f},heading((rail(t+.01f)-rail(t-.01f)).xy()),.24f,0);}
    // Benches for a boarding team, with belts, a locker and a rescue ring.
    cushion(g,{-2.45f,1.02f,Sole+.40f},{1.20f,.42f,.12f},.04f,hide,2);
    g.box({-2.45f,1.05f,Sole+.17f},{1.16f,.36f,.33f},liner);
    for (float x:{-2.85f,-2.45f,-2.05f}) g.box({x,1.02f,Sole+.464f},{.045f,.42f,.010f},Mat{0xd24a1e,.7f});
    cushion(g,{-3.65f,1.06f,Sole+.26f},{.72f,.46f,.52f},.03f,white,1);
    g.box({-3.65f,.825f,Sole+.40f},{.12f,.016f,.03f},alloy);
    for (int i=0;i<3;++i) g.box({-4.20f+.12f*float(i),.55f,Sole+.004f},{.05f,.70f,.010f},pit);
}

// A shock seat, its cushion's top at the origin.
void shockSeat(Geo g,int detail) {
    const int soft=detail<2;
    cushion(g,{0,0,-.05f},{.46f,.44f,.12f},.045f,hide,soft);
    Geo back=g.local({-.23f,0,0},0,-.16f);
    cushion(back,{0,0,.34f},{.11f,.44f,.64f},.045f,hide,soft);
    cushion(back,{.01f,0,.74f},{.10f,.26f,.16f},.04f,hide,soft);
    if (detail) return;
    cushion(back,{-.055f,0,.36f},{.04f,.46f,.70f},.018f,alloy,1);
    for (float s:{-1.f,1.f}) {
        cushion(g,{.02f,.25f*s,.17f},{.32f,.045f,.05f},.018f,hide,1);
        back.box({.060f,.10f*s,.36f},{.010f,.040f,.52f},Mat{0xd24a1e,.7f});
    }
    g.cone({-.02f,0,-.12f},{-.02f,0,Sole-1.22f+.02f},.045f,.060f,alloy,12);
    for (int i=0;i<3;++i) g.torus({-.02f,0,-.21f-.11f*float(i)},Up,.066f,.016f,dark,9,3);
    // Seams across the pads, and the plate the column stands on.
    for (float x:{-.09f,.05f}) g.box({x,0,.0105f},{.010f,.40f,.005f},pit);
    for (float z:{.16f,.34f,.52f}) back.box({.0565f,0,z},{.005f,.40f,.010f},pit);
    g.box({-.02f,0,Sole-1.22f+.015f},{.26f,.30f,.030f},alloy);
}

void house(Geo g,int detail) {
    // Half of the walls: solid to the sill, glass above it, and a post at each corner.
    bothSides(g,[&](Geo h) {
        for (int i=0;i<4;++i) {
            const V3 a=post(i,Sole),b=post(i+1,Sole),c=post(i+1,Sill),d=post(i,Sill),e=post(i+1,Head),f=post(i,Head);
            h.quad(d,c,b,a,white);
            const V3 q=post(i+1,Head+.12f),r=post(i,Head+.12f);
            h.quad(r,q,e,f,dark);
            if (detail==2) {h.quad(f,e,c,d,glass(0x101d28)); continue;}
            h.quad(f,e,c,d,clear(i<2 ? 96 : 60));
            const auto in=[](V3 p) {return V3{p.x-.035f,p.y*.970f,p.z};};
            h.quad(in(a),in(b),in(c),in(d),liner);
            h.quad(in(f),in(e),in(q),in(r),dark);
        }
        if (detail==2) return;
        for (int i=0;i<4;++i) h.beam(post(i,Sill-.02f),post(i,Head+.04f),i==0 ? .10f : .060f,.060f,dark);
        for (int i=0;i<4;++i) {
            h.beam(post(i,Sill),post(i+1,Sill),.050f,.055f,dark);
            if (detail==0) h.beam(post(i,Head),post(i+1,Head),.050f,.055f,dark);
        }
        if (detail) return;
        // Sliding door in the first bay with its rail and handle, a vent, a grab bar along the roof.
        const V3 a=post(0,Sole+.06f),b=post(1,Sole+.06f);
        h.quad(lerp(a,b,.12f)+V3{0,.012f,Sill-Sole-.12f},lerp(a,b,.90f)+V3{0,.012f,Sill-Sole-.12f},lerp(a,b,.90f)+V3{0,.012f,0},lerp(a,b,.12f)+V3{0,.012f,0},Mat{0xdde2e4,.3f});
        h.beam({-1.25f,1.135f,Sill-.05f},{.70f,1.140f,Sill-.05f},.020f,.030f,alloy);
        h.box({-1.02f,1.135f,1.10f},{.035f,.030f,.22f},alloy);
        for (int k=0;k<4;++k) h.box({.62f,1.112f,.72f+.05f*float(k)},{.34f,.020f,.022f},pit);
        pipe(h,{{-1.10f,1.03f,Head+.13f},{-1.05f,1.12f,Head+.16f},{.90f,1.10f,Head+.16f},{.95f,1.00f,Head+.13f}},.014f,alloy,7,3);
        // Wiper on the cheek of the screen.
        for (int k=0;k<9;++k) h.box({1.30f+.055f*float(k),.30f,1.358f},{.022f,.34f,.012f},pit); // The slots that clear the pane.
        const V3 s=lerp(post(3,Sill),post(4,Sill),.35f)+V3{.045f,0,.06f},e=lerp(post(3,Head),post(4,Head),.75f)+V3{.040f,0,-.28f};
        h.beam(s,e,.014f,.012f,dark);
    });
    // Roof, a thin slab with a shade over the screen.
    sweep(g,{{{-1.62f,0,Head+.13f},.94f,.020f},{{-1.48f,0,Head+.15f},1.06f,.050f},{{-.2f,0,Head+.17f},1.12f,.060f},{{1.35f,0,Head+.16f},1.05f,.055f},{{2.18f,0,Head+.13f},.66f,.036f},{{2.40f,0,Head+.115f},.46f,.014f}},white,detail==0 ? 16 : detail==1 ? 10 : 6,detail==0 ? 3 : 1,.74f);
    // After wall with its window and open doorway to port.
    const V3 a=post(0,Sole),b=post(0,Head+.12f);
    g.quad({a.x,1.10f,Sole},{a.x,.10f,Sole},{a.x,.10f,Sill},{a.x,1.10f,Sill},white);
    if (detail<2) g.quad({a.x,1.10f,Sill},{a.x,.10f,Sill},{b.x,.10f,Head},{b.x,1.03f,Head},clear(96));
    else g.quad({a.x,1.10f,Sill},{a.x,-.62f,Sill},{b.x,-.62f,Head},{b.x,1.03f,Head},glass(0x101d28));
    g.quad({a.x,-.62f,Sole},{a.x,-1.10f,Sole},{b.x,-1.03f,Head},{b.x,-.62f,Head},white);
    g.quad({b.x+.03f,-.62f,Head},{b.x+.03f,-1.02f,Head},{a.x+.03f,-1.07f,Sole},{a.x+.03f,-.62f,Sole},liner);
    g.quad({a.x+.03f,1.07f,Sill},{a.x+.03f,.10f,Sill},{a.x+.03f,.10f,Sole},{a.x+.03f,1.07f,Sole},liner);
    if (detail==2) {
        g.box({1.0f,0,1.0f},{1.2f,1.9f,.6f},dark);
        return;
    }
    g.beam({a.x-.01f,.10f,Sole},{b.x-.01f,.10f,Head+.04f},.05f,.05f,dark);
    g.beam({a.x-.01f,-.62f,Sole},{b.x-.01f,-.62f,Head+.04f},.05f,.05f,dark);

    // Inside: a wide dash with four screens, wheel to starboard, throttles between two shock seats, two more behind.
    sweep(g,{{{1.24f,0,Sole+.02f},.90f,.26f},{{1.24f,0,1.10f},.90f,.28f},{{1.27f,0,1.42f},.86f,.27f},{{1.29f,0,1.47f},.80f,.20f}},liner,detail==0 ? 14 : 8,detail==0 ? 2 : 1,.7f,{1,0,0});
    const V3 face=unit(V3{-.86f,0,.51f});
    Geo d=g.local(Frame{{.985f,0,1.375f},{0,1,0},unit(cross(face,V3{0,1,0})),face});
    const float down=unit(cross(face,V3{0,1,0})).z<0 ? 1.f : -1.f;
    cushion(d,{0,0,0},{1.62f,.30f,.045f},.015f,dark,1);
    bothSides(g,[&](Geo h) {h.quad({1.20f,0,1.35f},{1.92f,0,1.35f},{1.80f,.56f,1.35f},{1.16f,1.03f,1.35f},liner);}); // Shelf below the screen.
    for (int i=0;i<4;++i) {
        const float x=-.585f+.39f*float(i);
        d.quad({x-.17f,-.115f,.030f},{x+.17f,-.115f,.030f},{x+.17f,.115f,.030f},{x-.17f,.115f,.030f},Mat{i%2 ? 0x0c2a44u : 0x0a3548u,.2f,0,1.1f});
        if (detail) continue;
        if (i==0) for (int k=0;k<3;++k) d.torus({x,0,.040f},{0,0,1},.030f+.030f*float(k),.0022f,lit(0x3df0a0,1.4f),14,3);
        if (i==2) for (int k=0;k<8;++k) d.box({x-.13f+.036f*float(k),down*(.05f-.020f*std::sin(1.3f*float(k))),.040f},{.024f,.007f,.002f},lit(0xffc93a,1.8f));
        if (i==1) for (int k=0;k<8;++k) d.box({x-.13f+.036f*float(k),down*(.075f-.0095f*float(k)),.040f},{.022f,.025f+.019f*float(k),.002f},lit(k<5 ? 0x7ac6ff : 0x1c4658,1.6f));
        if (i==3) for (int k=0;k<5;++k) d.box({x-.02f,down*(.08f-.040f*float(k)),.040f},{.22f-.03f*float(k%3),.012f,.002f},lit(k==1 ? 0xff5a4a : 0x7ac6ff,1.5f));
    }
    helmWheel(g,{.785f,.36f,1.535f},.42f,.175f,dark,detail);
    g.tube({1.03f,.36f,1.425f},{.86f,.36f,1.501f},.034f,dark,detail ? 6 : 12);
    for (float y:{-.42f,.36f}) {
        shockSeat(g.local({.28f,y,1.22f}),detail);
        shockSeat(g.local({-.82f,y,1.10f}),detail);
    }
    if (detail==0) {
        cushion(g,{.62f,-.03f,1.02f},{.34f,.18f,.40f},.03f,dark,1);
        g.box({.64f,-.03f,.63f},{.24f,.13f,.44f},liner);
        for (int i=0;i<3;++i) g.box({.50f+.05f*float(i),-.03f,1.225f},{.026f,.07f,.014f},lit(i ? 0x3df0a0 : 0xff5a4a,1.4f));
        for (float s:{-1.f,1.f}) {
            pipe(g,{{.62f,-.03f+.032f*s,1.22f},{.58f,-.03f+.034f*s,1.33f},{.62f,-.03f+.042f*s,1.40f}},.011f,alloy,7,3);
            g.ellipsoid({.622f,-.03f+.043f*s,1.41f},{.022f,.018f,.026f},hide,8,6);
        }
        for (float y:{-.4f,.4f}) g.tube({-.3f,y,Head+.10f},{-.3f,y,Head+.088f},.05f,lit(0xbfd8ff,1.2f),12);
    }
}

void topworks(Geo g,int detail) {
    const float z=Head+.225f;
    // Light bar: blue in facets from both ends, a white alley lamp in the middle.
    cushion(g,{0,0,z+.030f},{.30f,1.56f,.040f},.012f,dark,detail ? 0 : 1);
    if (detail==2) for (float s:{-1.f,0.f,1.f}) g.box({0,.475f*s,z+.095f},{.24f,s==0 ? .37f : .56f,.09f},s==0 ? ice : blue);
    else for (int i=0;i<8;++i) {
        const float y=-.665f+.190f*float(i);
        cushion(g,{0,y,z+.095f},{.24f,.176f,.090f},.030f,i==3 || i==4 ? ice : blue,detail==0 ? 1 : 0);
    }
    if (detail==2) {
        g.beam({-1.15f,-.75f,z},{-1.15f,-.75f,z+.6f},.08f,.08f,dark);
        g.beam({-1.15f,.75f,z},{-1.15f,.75f,z+.6f},.08f,.08f,dark);
        g.box({-1.15f,0,z+.6f},{.12f,1.5f,.08f},dark);
        return;
    }
    // Arch raked forward over the after end of the roof.
    sweep(g,{{{-1.42f,-.98f,z-.10f},.11f,.045f},{{-1.22f,-.84f,z+.40f},.095f,.040f},{{-1.10f,-.60f,z+.56f},.090f,.036f},{{-1.08f,0,z+.60f},.090f,.036f},{{-1.10f,.60f,z+.56f},.090f,.036f},{{-1.22f,.84f,z+.40f},.095f,.040f},{{-1.42f,.98f,z-.10f},.11f,.045f}},dark,detail==0 ? 6 : 5,detail==0 ? 3 : 1,.4f,{1,0,0});
    for (float s:{-1.f,1.f}) g.cone({-1.12f,.72f*s,z+.52f},{-1.55f,.80f*s,4.35f},.014f,.004f,white,5);
    if (detail) return;
    g.tube({-1.08f,.36f,z+.62f},{-1.08f,.36f,z+.76f},.012f,dark,6);
    g.ellipsoid({-1.08f,.36f,z+.785f},{.030f,.030f,.034f},ice,10,6);
    // Heat camera on its yoke, two search lamps, a siren horn.
    g.tube({1.15f,0,z-.01f},{1.15f,0,z+.06f},.095f,dark,16);
    g.ellipsoid({1.15f,0,z+.155f},{.105f,.105f,.110f},Mat{0x2a3036,.3f,.3f},14,8);
    g.tube({1.235f,.030f,z+.165f},{1.262f,.030f,z+.168f},.040f,glass(0x3b1420,.7f),14);
    g.tube({1.240f,-.045f,z+.165f},{1.256f,-.045f,z+.167f},.022f,glass(0x10303e,.7f),12);
    for (float s:{-1.f,1.f}) {
        g.tube({1.20f,.62f*s,z-.02f},{1.20f,.62f*s,z+.06f},.022f,dark,8);
        g.cone({1.10f,.62f*s,z+.12f},{1.27f,.62f*s,z+.12f},.050f,.078f,dark,12);
        g.tube({1.27f,.62f*s,z+.12f},{1.279f,.62f*s,z+.12f},.066f,ice,12);
        g.cone({.60f,.88f*s,z+.05f},{.78f,.90f*s,z+.05f},.030f,.070f,dark,12);
        cushion(g,{-1.60f,.66f*s,z-.02f},{.05f,.22f,.06f},.014f,dark,1);
        cushion(g,{-1.63f,.66f*s,z-.02f},{.018f,.19f,.040f},.006f,ice,1);
    }
}

} // namespace

void constable(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    bothSides(g,[&](Geo h) {
        hullOfIt(h,paint,detail);
        deck(h,paint,detail);
    });
    house(g,detail);
    topworks(g,detail);
    for (bool port:{false,true}) {
        const float s=port ? -1.f : 1.f;
        lettering(g,lower,.335f,.52f,"POLICE",detail==2 ? .44f : .40f,white,.78f,port,detail==2 ? .045f : .012f);
        if (detail) continue;
        lettering(g,lower,.475f,.36f,"PORT SABLE",.13f,white,.66f,port,.012f);
        g.text({.45f,1.128f*s,1.13f},{s,0,0},Up,"C-21",.26f,Mat{0x15305e,.3f},.62f);
        sideLight(g,{5.40f,.42f*s,1.585f},.6f*s,s>0 ? 0x18e06a : 0xff2a22,0);
    }
    if (detail<2) g.text({-.62f,0,Head+.250f},{0,1,0},{1,0,0},"C21",.62f,Mat{0x15305e,.35f},.72f); // For the helicopter.
    if (detail==0) {
        // Push knees and roller at the bow, tow post aft, ring and fenders.
        for (float y:{-.13f,.13f}) sweep(g,{{{5.66f,y,1.62f},.050f,.040f},{{5.78f,y*.9f,1.35f},.050f,.050f},{{5.62f,y*.6f,1.02f},.045f,.045f}},foam,8,3,.5f,{0,1,0});
        cushion(g,{5.10f,0,1.62f},{.34f,.24f,.16f},.04f,alloy,1);
        g.text({-4.822f,0,.79f},{0,1,0},Up,"C-21",.20f,white,.66f);
        // Bottle against fire and the coiled line beside the door, charge sockets in the after deck.
        g.tube({-1.38f,-.86f,.62f},{-1.38f,-.86f,.98f},.055f,Mat{0xc22318,.4f},12);
        g.cone({-1.38f,-.86f,.98f},{-1.38f,-.86f,1.04f},.055f,.020f,dark,12);
        g.box({-1.34f,-.86f,.80f},{.05f,.14f,.03f},alloy);
        for (int i=0;i<3;++i) g.torus({-4.12f,-.52f,Sole+.022f+.030f*float(i)},Up,.15f-.012f*float(i),.018f,Mat{0xd8d3c2,.9f},15,4);
        g.tube({-4.10f,0,Sole},{-4.10f,0,1.28f},.055f,dark,14);
        g.tube({-4.10f,-.18f,1.16f},{-4.10f,.18f,1.16f},.026f,alloy,10);
        g.torus({-1.365f,.60f,1.02f},{1,0,0},.27f,.055f,Mat{0xe35a1c,.55f},20,6);
        for (int i=0;i<4;++i) {const V2 a=dir(.25f*Pi+.5f*Pi*float(i)); g.torus({-1.365f,.60f+.27f*a.x,1.02f+.27f*a.y},{0,-a.y,a.x},.058f,.008f,white,9,3);}
        for (float s:{-1.f,1.f}) {
            fender(g,{-3.10f,1.71f*s,.98f},.60f,.10f,foam,0);
            for (int i=0;i<3;++i) g.box({-4.94f,1.20f*s,-.10f+.26f*float(i)},{.05f,.30f,.03f},alloy);
            // Trim tab with its ram, the drain of the well and a zinc.
            g.beam({-4.86f,.14f*s,-.425f},{-4.86f,.42f*s,-.318f},.24f,.018f,alloy);
            g.tube({-4.76f,.28f*s,-.12f},{-4.91f,.28f*s,-.355f},.017f,dark,8);
            g.tube({-4.79f,1.02f*s,.40f},{-4.825f,1.02f*s,.40f},.040f,alloy,12);
            g.tube({-4.82f,1.02f*s,.40f},{-4.830f,1.02f*s,.40f},.028f,pit,12);
            for (float dy:{-.15f,.15f}) g.box({-4.83f,1.20f*s+dy,.47f},{.16f,.03f,.04f},alloy);
            for (float dy:{-.15f,.15f}) g.box({-4.90f,1.20f*s+dy,.18f},{.04f,.03f,.72f},alloy);
        }
    }
    for (float s:{-1.f,1.f})
        outboard(out,{.pivot={-4.87f,.62f*s,.44f},.height=1.95f,.side=s,.cowl=paint,.flash=0xeef3f6,.name="600"},detail);
    helmsman(out,{.28f,.36f,1.22f},[] {
        Crew c;
        c.hip={-.02f,0,.10f};
        c.chest={-.07f,0,.585f};
        c.hand={V3{.49f,-.165f,.345f},V3{.49f,.165f,.345f}};
        c.foot={V3{.50f,-.15f,Sole-1.22f+.30f},V3{.50f,.15f,Sole-1.22f+.30f}};
        c.suit=0x14233f;
        c.vest=0x1c2126;
        return c;
    }(),detail);
}

} // namespace night

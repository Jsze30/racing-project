#include "NSOutboard.h"

// Boston Whaler 420 Outrage: 12.95 m over all, 3.96 m wide, centre console below a hardtop with an upper station, four outboards.
namespace night {
namespace {

constexpr Mat gelcoat{0xf0f1ee,.24f}, nonskid{0xb4babb,.80f}, hatch{0xdfe2e0,.45f}, vinyl{0xd3c7af,.64f}, piping{0x7a6f5c,.7f}, dark{0x14181c,.5f}, pit{0x07090b,.85f};
constexpr Mat polished=steel(0xd3dade,.14f), powder{0xf2f3f1,.34f,.1f}, rubstrake{0x1a1e22,.55f};
constexpr float Sole=.45f,Step=.62f,Roof=2.86f,Fore=.655f; // Fore: where the foredeck begins along the rail.

constexpr std::array<V3,10> Keel{{{-5.52f,0,-.64f},{-4.f,0,-.67f},{-2.f,0,-.69f},{0,0,-.70f},{2,0,-.67f},{3.5f,0,-.55f},{4.6f,0,-.32f},{5.3f,0,-.05f},{5.75f,0,.24f},{5.98f,0,.47f}}};
constexpr std::array<V3,10> Chine{{{-5.52f,1.66f,-.03f},{-4.f,1.70f,-.04f},{-2.f,1.72f,-.03f},{0,1.70f,0},{2,1.57f,.07f},{3.5f,1.27f,.17f},{4.6f,.86f,.28f},{5.32f,.49f,.37f},{5.80f,.19f,.44f},{6.f,0,.48f}}};
constexpr std::array<V3,10> Rail{{{-5.60f,1.82f,1.08f},{-4.f,1.92f,1.09f},{-2.f,1.975f,1.12f},{0,1.98f,1.17f},{2,1.92f,1.26f},{3.7f,1.73f,1.38f},{4.95f,1.37f,1.50f},{5.80f,.93f,1.60f},{6.35f,.45f,1.67f},{6.60f,0,1.71f}}};

V3 bottom(float t,float v) {return lerp(curve(Keel,t),curve(Chine,t),v);}
V3 side(float t,float v) {
    V3 p=lerp(curve(Chine,t),curve(Rail,t),v);
    const float s=std::sin(Pi*v);
    p.y+=.035f*s*smooth(.75f,.45f,t);
    p.y*=1-.30f*s*smooth(.40f,.80f,t); // Full aft, then the hollow flare of the bow.
    return p;
}
V3 rail(float t) {return curve(Rail,t);}

void hullOfIt(Geo g,Mat paint,int detail) {
    const int n=detail==0 ? 40 : detail==1 ? 20 : 7,k=detail==0 ? 7 : detail==1 ? 3 : 2;
    const Mat under{0x24323e,.62f};
    patch(g,under,n,detail==0 ? 5 : 1,bottom,true);
    patch(g,paint,n,k,side,true);
    if (detail<2) {
        const float lift=detail ? .025f : .008f;
        band(g,Mat{0x1b2a3a,.3f},detail==0 ? 44 : 20,1,side,0,.985f,[](float) {return .015f;},[](float u) {return .10f+.02f*u;},lift); // Boot top.
        band(g,Mat{0x1b2a3a,.3f},detail==0 ? 44 : 16,1,side,0,.985f,[](float) {return .135f;},[](float) {return .155f;},lift);
    }
    if (detail==0) {
        for (float v:{.30f,.62f}) strake(g,under,26,bottom,v,0,.86f,.075f,.045f);
        strake(g,gelcoat,30,side,.0f,0,.93f,.055f,.035f);
        // Cabin lights in the topsides, a vent and the gills aft.
        for (float t:{.560f,.625f,.690f}) {
            band(g,polished,8,1,side,t-.024f,t+.024f,[](float u) {const float q=2*u-1; return .585f-.075f*std::sqrt(1-q*q);},[](float u) {const float q=2*u-1; return .585f+.075f*std::sqrt(1-q*q);},.010f);
            band(g,glass(0x0d1a24),8,1,side,t-.020f,t+.020f,[](float u) {const float q=2*u-1; return .585f-.058f*std::sqrt(1-q*q);},[](float u) {const float q=2*u-1; return .585f+.058f*std::sqrt(1-q*q);},.019f);
        }
        for (int i=0;i<4;++i) band(g,pit,3,1,side,.105f+.012f*float(i),.113f+.012f*float(i),[](float) {return .58f;},[](float) {return .76f;});
    }
    // Rubbing strake with a steel insert.
    std::vector<Sweep> rub,insert;
    const int s=detail==0 ? 32 : detail==1 ? 16 : 7;
    for (int i=0;i<=s;++i) {
        const float t=float(i)/float(s);
        const Frame f=onHull(side,t,.955f);
        rub.push_back({t<1 ? f.origin+f.z*.012f : side(1,.955f)+V3{.012f,0,0},.040f,.052f});
        insert.push_back({t<1 ? f.origin+f.z*.050f : side(1,.955f)+V3{.050f,0,0},.014f,.018f});
    }
    if (detail<2) sweep(g,rub,rubstrake,detail ? 4 : 8,1,.4f);
    if (detail==0) sweep(g,insert,polished,6,1);
}

// Seat cushion with its piping.
void bench(Geo g,V3 center,V3 size,int detail) {
    cushion(g,center,size,.045f,vinyl,detail==0 ? 2 : detail==1 ? 1 : 0);
    if (detail==0) {
        const float x=.5f*size.x-.012f,y=.5f*size.y-.012f,z=.5f*size.z-.030f;
        for (float s:{-1.f,1.f}) {
            g.tube(center+V3{-x,s*(y+.012f),z},center+V3{x,s*(y+.012f),z},.006f,piping,5,false);
            g.tube(center+V3{s*(x+.012f),-y,z},center+V3{s*(x+.012f),y,z},.006f,piping,5,false);
        }
    }
}

// A trolling rod in its holder, foot at the origin, along +Z.
void rod(Geo g,float length,RGB color,int detail) {
    const Mat gold=steel(0xc79a3a,.2f),blank{0x15181b,.3f,.2f};
    g.cone({0,0,-.10f},{0,0,.42f},.019f,.017f,dark,detail ? 4 : 8);
    g.cone({0,0,.42f},{0,0,length},.0095f,.0030f,blank,detail ? 3 : 6);
    g.tube({.055f,-.050f,.30f},{.055f,.050f,.30f},.052f,gold,detail ? 6 : 14);
    if (detail) return;
    g.tube({.055f,-.036f,.30f},{.055f,.036f,.30f},.0535f,Mat{color,.6f},14);
    pipe(g,{{.055f,.050f,.30f},{.055f,.075f,.30f},{.110f,.080f,.32f}},.005f,gold,5,2);
    for (int i=0;i<5;++i) {
        const float z=lerp(.62f,length-.01f,std::pow(float(i)/4,.8f));
        g.torus({.020f,0,z},Up,.014f-.0018f*float(i),.0025f,polished,6,3);
    }
}

void deck(Geo g,int detail) {
    const int n=detail==0 ? 26 : detail==1 ? 16 : 6;
    // Gunwale, the padded inner side, and the sole. Forward of 4.75 m the deck runs across.
    tub(g,side,rail,.30f,Sole,.085f,Fore,gelcoat,hatch,nonskid,n);
    patch(g,gelcoat,detail==0 ? 12 : 4,detail==0 ? 5 : 1,[](float u,float v) {const V3 r=rail(lerp(Fore,1.f,u)); return V3{r.x,r.y*(1-v),r.z+.055f*std::sin(.5f*Pi*v)};},true);
    patch(g,gelcoat,detail ? 2 : 4,detail ? 1 : 4,[](float u,float v) {const V3 r=rail(Fore); const float z=lerp(Sole,r.z+.055f*std::sin(.5f*Pi*v),u); return V3{r.x,std::min(r.y,halfBeam(side,r.x,z)-.02f)*(1-v),z};},true);
    // Transom: engine well, bench folded against it, and the outer skin.
    transom(g,Mat{0x24323e,.62f},1,1,bottom);
    transom(g,gelcoat,detail==0 ? 8 : detail==1 ? 3 : 2,detail ? 1 : 3,side);
    const float aft=rail(.085f).x;
    patch(g,gelcoat,1,1,[&](float u,float v) {const V3 r=rail(lerp(0.f,.085f,u)); return V3{r.x,r.y*(1-v),r.z+.004f};},true);
    g.quad({aft,0,Sole},{aft,1.62f,Sole},{aft,1.62f,rail(.085f).z},{aft,0,rail(.085f).z},hatch);
    if (detail==2) return;
    patch(g,nonskid,detail ? 2 : 6,1,[&](float u,float v) {const V3 r=rail(lerp(.012f,.078f,u)); return V3{r.x,(r.y-.34f)*(1-v),r.z+.014f};},true);
    cushion(g,{aft+.24f,.70f,Sole+.40f},{.46f,1.32f,.15f},.05f,vinyl,1);
    cushion(g,{aft+.07f,.70f,Sole+.66f},{.13f,1.32f,.42f},.05f,vinyl,1);
    g.box({aft+.20f,.70f,Sole+.17f},{.36f,1.30f,.33f},gelcoat);
    // Coaming bolsters along the cockpit.
    std::vector<Sweep> pad;
    for (int i=0;i<=12;++i) {const V3 r=rail(lerp(.13f,.52f,float(i)/12)); pad.push_back({{r.x,r.y-.325f,r.z-.13f},.032f,.105f});}
    sweep(g,pad,vinyl,detail ? 4 : 8,1,.45f);
    // Bow lounge: a horseshoe of cushions around the well.
    for (int i=0;i<3;++i) {
        const float x=2.60f+.72f*float(i),y=rail(.53f+.085f*float(i)).y-.62f-.10f*float(i);
        cushion(g.local({x+.02f,y,Sole+.42f},-.10f-.11f*float(i)),{},{.69f,.56f,.13f},.045f,vinyl,1);
        cushion(g.local({x+.02f,y+.29f,Sole+.63f},-.10f-.11f*float(i)),{},{.69f,.11f,.34f},.045f,vinyl,1);
        g.local({x+.02f,y,Sole+.17f},-.10f-.11f*float(i)).box({},{.70f,.54f,.36f},gelcoat);
    }
    if (detail) return;
    // Bow rail, low, on its posts.
    std::vector<Sweep> bow;
    for (int i=0;i<=14;++i) {
        const V3 r=rail(lerp(.62f,.985f,float(i)/14));
        const V3 p{r.x-.05f,std::max(.05f,r.y-.13f),r.z+.24f*smooth(0,.16f,float(i)/14)+.03f};
        bow.push_back({p,.016f,.016f});
        if (i%3==1) g.tube({p.x,p.y,r.z},p,.013f,polished,8);
    }
    sweep(g,bow,polished,8,1);
    // Cleats, rod holders and cup holders in the gunwale, hinged lids on the sole.
    for (float t:{.05f,.33f,.60f,.86f}) {const V3 r=rail(t); cleat(g,{r.x,r.y-.15f,r.z+.012f},heading((rail(t+.01f)-rail(t-.01f)).xy()),.26f,0);}
    for (float t:{.115f,.17f,.235f,.41f}) {const V3 r=rail(t); g.tube({r.x,r.y-.17f,r.z-.01f},{r.x,r.y-.17f,r.z+.022f},.036f,polished,12); g.tube({r.x,r.y-.17f,r.z+.022f},{r.x,r.y-.17f,r.z+.027f},.026f,pit,12);}
    for (float x:{-3.75f,-2.75f}) {
        g.box({x,.80f,Sole+.006f},{.80f,1.02f,.014f},hatch);
        g.box({x,.80f,Sole+.004f},{.84f,1.06f,.010f},Mat{0x9ea3a3,.7f});
        g.box({x-.30f,.80f,Sole+.016f},{.10f,.07f,.010f},polished);
    }
    for (int i=0;i<3;++i) g.box({-3.25f,.35f+.42f*float(i),Sole+.004f},{.10f,.16f,.014f},pit); // Drains.
    // Lights under the gunwale and under water.
    for (float t:{.16f,.26f,.36f,.50f,.62f}) {const V3 r=rail(t); g.box({r.x,r.y-.305f,r.z-.045f},{.12f,.012f,.018f},lit(0x7fd2ff,1.8f));}
    for (float y:{.80f,1.42f}) g.tube({-5.53f,y,-.12f},{-5.56f,y,-.12f},.055f,lit(0x3fc6ff,2.6f),12);
}

void console(Geo g,int detail) {
    const int sides=detail==0 ? 18 : detail==1 ? 8 : 6,full=detail==0 ? 1 : 0;
    // Step for the helm, console with the cabin door, sofa on its front.
    cushion(g,{-.92f,0,.5f*(Sole+Step)},{2.30f,1.72f,Step-Sole},.03f,nonskid,detail==0 ? 1 : 0);
    sweep(g,{{{1.05f,0,Sole-.02f},.74f,.86f},{{1.03f,0,1.05f},.74f,.84f},{{.95f,0,1.55f},.71f,.74f},{{.86f,0,1.80f},.66f,.60f}},gelcoat,sides,detail==0 ? 3 : 1,.72f,{1,0,0});
    if (detail==2) return;
    bench(g,{2.10f,0,Sole+.46f},{.62f,1.22f,.16f},detail);
    g.box({2.08f,0,Sole+.19f},{.58f,1.18f,.40f},gelcoat);
    cushion(g.local({1.80f,0,Sole+.82f},0,.28f),{},{.13f,1.22f,.62f},.05f,vinyl,1);
    if (detail==0) for (float y:{-.31f,.31f}) g.tube({1.885f,y,Sole+.60f},{1.815f,y,Sole+1.06f},.006f,piping,5,false);
    // Dash: two wide plotters in a dark panel, wheel, throttles, joystick and switches.
    const V3 face=unit(V3{-.90f,0,.436f});
    const Frame panel{{.200f,0,1.520f},{0,1,0},unit(cross(face,V3{0,1,0})),face};
    Geo d=g.local(panel);
    cushion(d,{0,0,-.115f},{1.16f,.36f,.20f},.05f,gelcoat,1+full);
    cushion(d,{0,0,0},{1.24f,.42f,.050f},.018f,dark,1+full);
    const float down=panel.y.z<0 ? 1.f : -1.f; // Which way the panel's Y runs.
    for (float s:{-1.f,1.f}) {
        d.box({.27f*s,-.045f*down,.022f},{.50f,.30f,.018f},Mat{0x0a0d10,.2f});
        const float x=.27f*s,y=-.045f*down;
        d.quad({x-.235f,y-.135f,.040f},{x+.235f,y-.135f,.040f},{x+.235f,y+.135f,.040f},{x-.235f,y+.135f,.040f},s<0 ? Mat{0x0f4a6d,.2f,0,1.2f} : Mat{0x0a2432,.2f,0,1.f});
        if (detail) continue;
        if (s<0) { // Chart: land, a track and the boat.
            d.quad({x+.06f,y-.135f,.049f},{x+.235f,y-.135f,.049f},{x+.235f,y+.02f,.049f},{x+.11f,y-.03f,.049f},Mat{0xb79a55,.3f,0,1.1f});
            for (int i=0;i<7;++i) d.box({x-.19f+.034f*float(i),y+down*(.09f-.012f*float(i*i)*.32f),.050f},{.020f,.006f,.002f},lit(0xff5a4a,1.8f));
            d.box({x+.02f,y+down*.018f,.051f},{.018f,.018f,.004f},lit(0xffffff,2));
        } else {
            for (int i=0;i<4;++i) {
                const V2 c{x-.17f+.113f*float(i),y+down*.055f};
                for (int k=0;k<7;++k) {const V2 a=dir(Pi+float(k)*Pi/6); d.box({c.x+.042f*a.x,c.y+down*.042f*a.y,.050f},{.009f,.009f,.002f},lit(k<5 ? 0x7be0ff : 0x24404c,k<5 ? 2 : .4f));}
            }
            d.text({x,y-down*.060f,.052f},{1,0,0},{0,-down,0},"38.4",.090f,lit(0xf2fbff,2),.62f);
        }
    }
    if (detail==0) for (int i=0;i<10;++i) d.box({-.50f+.040f*float(i),.168f*down,.030f},{.022f,.036f,.014f},i%4==1 ? lit(0x58ff9a,1.4f) : Mat{0x2a3036,.4f});
    helmWheel(g,{.045f,.30f,1.500f},.38f,.200f,dark,detail);
    g.box({.09f,-.10f,1.42f},{.16f,.20f,.07f},dark);
    if (detail==0) for (float s:{-1.f,1.f}) {
        pipe(g,{{.06f,-.10f+.030f*s,1.45f},{.03f,-.10f+.034f*s,1.54f},{.06f,-.10f+.040f*s,1.61f}},.011f,polished,8,3);
        g.ellipsoid({.064f,-.10f+.041f*s,1.62f},{.022f,.018f,.026f},dark,8,6);
    }
    if (detail==0) {
        // Door of the cabin on the port side and a grab rail around the console.
        g.box({1.10f,-.745f,1.05f},{.66f,.020f,1.08f},hatch);
        g.box({.84f,-.760f,1.08f},{.05f,.014f,.12f},polished);
        g.box({1.12f,-.757f,1.34f},{.38f,.012f,.20f},glass(0x0e1c27));
        bothSides(g,[&](Geo h) {pipe(h,{{.40f,.78f,1.16f},{.42f,.80f,1.50f},{.80f,.80f,1.62f},{1.40f,.78f,1.50f}},.016f,polished,8,4);});
        g.tube({.70f,0,1.80f},{.70f,0,1.90f},.05f,dark,12); // Compass.
        g.ellipsoid({.70f,0,1.90f},{.055f,.055f,.045f},glass(0x20313c),12,6);
    }

    // Three helm chairs on the leaning post, bait station and tackle drawers behind it.
    cushion(g,{-1.02f,0,Step+.34f},{.50f,1.56f,.70f},.05f,gelcoat,1+full);
    for (float y:{-.52f,0.f,.52f}) {
        cushion(g,{-.90f,y,Step+.74f},{.50f,.47f,.15f},.055f,vinyl,1);
        cushion(g.local({-1.13f,y,Step+1.12f},0,-.14f),{},{.14f,.47f,.66f},.055f,vinyl,1);
        if (detail) continue;
        g.box({-1.205f,y,Step+1.10f},{.05f,.44f,.56f},gelcoat);
        for (float s:{-1.f,1.f}) cushion(g,{-.90f,y+.235f*s,Step+.94f},{.36f,.045f,.05f},.018f,dark,1);
        for (float z:{.98f,1.18f}) g.tube({-1.045f-.012f*(z-1.f),y-.20f,Step+z},{-1.045f-.012f*(z-1.f),y+.20f,Step+z},.005f,piping,5,false);
    }
    cushion(g,{-1.72f,0,Sole+.50f},{.80f,1.56f,1.0f},.05f,gelcoat,1+full);
    if (detail==0) {
        g.box({-1.76f,-.36f,Sole+1.004f},{.52f,.60f,.012f},pit); // Livewell, lit blue, under its lid.
        g.box({-1.76f,-.36f,Sole+1.012f},{.46f,.54f,.010f},Mat{0x1d6f9a,.1f,0,.9f});
        cushion(g,{-1.74f,.38f,Sole+1.012f},{.56f,.52f,.030f},.01f,polished,1);
        for (int i=0;i<4;++i) for (float y:{-.40f,.40f}) {
            g.box({-2.123f,y,Sole+.20f+.20f*float(i)},{.014f,.70f,.17f},hatch);
            g.box({-2.134f,y,Sole+.20f+.20f*float(i)},{.014f,.16f,.024f},polished);
        }
    }
}

void hardtop(Geo g,Mat paint,int detail) {
    const int sides=detail==0 ? 8 : detail==1 ? 5 : 3,wide=detail==0 ? 20 : detail==1 ? 10 : 5;
    // The roof is a thin wing with its underside set back.
    sweep(g,{{{-2.36f,0,Roof-.02f},1.02f,.022f},{{-2.20f,0,Roof},1.28f,.045f},{{-.80f,0,Roof+.03f},1.42f,.055f},{{.90f,0,Roof+.02f},1.36f,.052f},{{1.60f,0,Roof-.03f},1.12f,.040f},{{1.78f,0,Roof-.05f},.90f,.018f}},gelcoat,wide,detail==0 ? 4 : 1,.72f);
    if (detail<2) sweep(g,{{{-2.05f,0,Roof-.050f},1.05f,.012f},{{.85f,0,Roof-.050f},1.10f,.012f},{{1.35f,0,Roof-.055f},.90f,.012f}},paint,detail==0 ? 14 : 8,1,.72f);
    bothSides(g,[&](Geo h) {
        const float r=detail==2 ? .050f : .040f;
        pipe(h,{{1.72f,.66f,Sole+.55f},{1.62f,.72f,1.75f},{1.26f,.86f,Roof-.05f}},r,powder,sides,detail==0 ? 4 : 1);
        pipe(h,{{-.62f,.86f,Step-.02f},{-.70f,.90f,1.75f},{-.58f,.98f,Roof-.04f}},r,powder,sides,detail==0 ? 4 : 1);
        pipe(h,{{-1.95f,.80f,Sole},{-2.02f,.86f,1.70f},{-1.84f,.98f,Roof-.04f}},r,powder,sides,detail==0 ? 4 : 1);
        if (detail==2) return;
        pipe(h,{{1.56f,.745f,1.86f},{.45f,.86f,1.92f},{-.69f,.90f,1.86f}},.026f,powder,sides,detail ? 1 : 3);
        // Side glass of the enclosure.
        h.quad({.40f,.876f,1.96f},{1.46f,.785f,1.92f},{1.24f,.866f,Roof-.09f},{.22f,.935f,Roof-.09f},clear(40));
    });
    // One raked windscreen in two panes, with a wiper.
    patch(g,clear(44),detail==0 ? 8 : detail==1 ? 4 : 2,detail==0 ? 5 : detail==1 ? 2 : 1,[](float u,float v) {
        const float w=lerp(-1.f,1.f,u);
        return V3{lerp(1.62f,1.28f,v)+.10f*(1-w*w),lerp(.68f,.80f,v)*w,lerp(1.72f,Roof-.075f,v)};
    });
    if (detail==0) {
        g.beam({1.725f,0,1.72f},{1.385f,0,Roof-.08f},.030f,.020f,powder);
        g.beam({1.735f,.34f,1.74f},{1.56f,.10f,2.22f},.014f,.012f,dark);
        // Lights and speakers in the ceiling, spreader lights fore and aft.
        for (float x:{-1.6f,-.6f,.4f}) for (float y:{-.55f,.55f}) g.tube({x,y,Roof-.061f},{x,y,Roof-.070f},.045f,lit(0xfff0d6,2.f),12);
        for (float s:{-1.f,1.f}) {
            cushion(g,{-2.26f,.70f*s,Roof-.055f},{.06f,.22f,.06f},.015f,dark,1);
            cushion(g,{-2.29f,.70f*s,Roof-.055f},{.02f,.19f,.040f},.006f,lit(0xf4f9ff,3.2f),1);
            cushion(g,{1.66f,.52f*s,Roof+.03f},{.08f,.24f,.07f},.02f,dark,1);
            cushion(g,{1.70f,.52f*s,Roof+.03f},{.02f,.21f,.045f},.006f,lit(0xf4f9ff,3.2f),1);
        }
        for (int i=0;i<6;++i) { // Rocket launchers.
            const float y=-.75f+.30f*float(i);
            Geo r=g.local({-2.30f,y,Roof+.02f},0,.30f);
            r.tube({0,0,-.16f},{0,0,.12f},.030f,polished,10,false);
            if (i%2==0) rod(r,2.15f,i==0 ? 0x2f8fd0 : i==2 ? 0xd8c022 : 0x35a052,0);
        }
    }

    // Upper station: a small console and seat inside a rail, below its own shade.
    cushion(g,{.62f,0,Roof+.38f},{.36f,.86f,.72f},.06f,gelcoat,2-detail);
    cushion(g,{-.42f,0,Roof+.42f},{.44f,.96f,.16f},.05f,vinyl,detail<2 ? 1 : 0);
    cushion(g,{-.64f,0,Roof+.70f},{.12f,.96f,.42f},.05f,vinyl,detail<2 ? 1 : 0);
    if (detail<2) {
        g.box({-.42f,0,Roof+.20f},{.38f,.86f,.32f},gelcoat);
        helmWheel(g,{.36f,0,Roof+.64f},.55f,.18f,dark,detail);
        cushion(g,{.44f,0,Roof+.76f},{.05f,.44f,.22f},.012f,dark,1);
        g.quad({.408f,-.19f,Roof+.85f},{.408f,.19f,Roof+.85f},{.408f,.19f,Roof+.67f},{.408f,-.19f,Roof+.67f},Mat{0x0f4a6d,.2f,0,1.f});
    }
    if (detail<2) pipe(g,{{.92f,-.62f,Roof+.92f},{.98f,0,Roof+.92f},{.92f,.62f,Roof+.92f}},.022f,powder,sides,detail==0 ? 4 : 1);
    bothSides(g,[&](Geo h) {
        if (detail<2) pipe(h,{{.92f,.62f,Roof+.92f},{.10f,.74f,Roof+.92f},{-.96f,.72f,Roof+.92f}},.022f,powder,sides,detail==0 ? 3 : 1);
        pipe(h,{{.72f,.78f,Roof+.03f},{.62f,.72f,Roof+.92f},{.34f,.62f,4.66f}},.026f,powder,sides,detail==0 ? 3 : 1);
        pipe(h,{{-1.12f,.80f,Roof+.03f},{-.98f,.72f,Roof+.92f},{-.72f,.62f,4.66f}},.026f,powder,sides,detail==0 ? 3 : 1);
        if (detail==0) pipe(h,{{.68f,.75f,Roof+.48f},{-.2f,.79f,Roof+.48f},{-1.06f,.76f,Roof+.48f}},.014f,powder,8,3);
    });
    sweep(g,{{{-1.06f,0,4.67f},.62f,.012f},{{-.95f,0,4.69f},.78f,.026f},{{-.2f,0,4.72f},.84f,.034f},{{.55f,0,4.69f},.78f,.026f},{{.66f,0,4.67f},.62f,.012f}},gelcoat,wide,detail==0 ? 3 : 1,.72f);
    if (detail==2) return;
    // Ladder, radar dome, aerials.
    for (float s:{-1.f,1.f}) g.tube({-2.42f,-1.02f+.17f*s,Sole+.02f},{-1.94f,-1.02f+.17f*s,Roof+.75f},.019f,polished,detail ? 5 : 8);
    if (detail==0) for (int i=0;i<9;++i) {const float t=(float(i)+.6f)/9.6f; const V3 p=lerp(V3{-2.42f,-1.02f,Sole},V3{-2.02f,-1.02f,Roof+.55f},t); g.box(p,{.07f,.33f,.022f},Mat{0xb9bfc2,.6f,.3f});}
    sweep(g,{{{-.70f,0,4.75f},.24f,.24f},{{-.70f,0,4.80f},.31f,.31f},{{-.70f,0,4.90f},.31f,.31f},{{-.70f,0,4.98f},.20f,.20f}},gelcoat,detail==0 ? 18 : 8,detail==0 ? 2 : 1,0,{1,0,0});
    for (float s:{-1.f,1.f}) g.cone({-1.70f,1.16f*s,Roof+.02f},{-2.35f,1.24f*s,5.55f},.016f,.005f,Mat{0xf4f5f3,.4f},detail ? 4 : 6);
    if (detail==0) {
        g.tube({.30f,0,4.74f},{.30f,0,4.92f},.012f,dark,6);
        g.ellipsoid({.30f,0,4.95f},{.032f,.032f,.036f},lit(0xf4f7ff,3.4f),10,6);
        // Outriggers, stowed aft along the roof, with their stays.
        for (float s:{-1.f,1.f}) {
            const V3 foot{.62f,1.30f*s,Roof+.10f},tip{-5.10f,1.86f*s,5.30f};
            cushion(g,foot-V3{0,0,.03f},{.20f,.13f,.10f},.03f,polished,1);
            g.cone(foot,lerp(foot,tip,.34f),.026f,.022f,polished,8);
            g.cone(lerp(foot,tip,.34f),lerp(foot,tip,.68f),.018f,.014f,polished,8);
            g.cone(lerp(foot,tip,.68f),tip,.011f,.005f,polished,6);
            for (float f:{.32f,.64f}) {
                const V3 p=lerp(foot,tip,f);
                g.beam(p-V3{0,.10f,0},p+V3{0,.10f,0},.010f,.010f,polished);
                g.beam(foot+V3{0,0,.02f},p+V3{0,.10f,0},.004f,.004f,dark);
                g.beam(p+V3{0,.10f,0},tip,.004f,.004f,dark);
            }
        }
    }
}

} // namespace

void whaler(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    bothSides(g,[&](Geo h) {
        hullOfIt(h,paint,detail);
        deck(h,detail);
    });
    console(g,detail);
    hardtop(g,paint,detail);
    if (detail<2) for (bool port:{false,true}) {
        lettering(g,side,.255f,.50f,"BOSTON WHALER",.30f,Mat{(paint.color>>8&255)>110 ? 0x18283au : 0xeef0eeu,.3f},.66f,port,.012f);
        if (detail==0) lettering(g,side,.800f,.60f,"PS 4207 W",.125f,Mat{(paint.color>>8&255)>110 ? 0x18283au : 0xeef0eeu,.3f},.66f,port,.012f);
        if (detail==0) lettering(g,side,.110f,.38f,"420",.20f,Mat{0x9b2023,.3f},.66f,port,.012f);
    }
    if (detail==0) {
        // Anchor on its roller, windlass, hatch and bow lights.
        g.box({6.20f,0,1.735f},{.95f,.13f,.030f},polished);
        g.tube({6.66f,-.06f,1.745f},{6.66f,.06f,1.745f},.035f,dark,10);
        g.beam({6.62f,0,1.79f},{5.95f,0,1.80f},.05f,.035f,polished);
        for (bool under:{false,true}) patch(g,polished,4,4,[&](float u,float v) {const float w=2*v-1; return V3{lerp(6.88f,6.56f,u)-.10f*w*w,.24f*u*w,lerp(1.40f,1.72f,u)+.05f*w*w-(under ? 0 : .012f*(1-.5f*u))};},under);
        cushion(g,{5.68f,0,1.76f},{.26f,.20f,.18f},.05f,polished,2);
        Geo lid=g.local({5.25f,0,1.592f},0,.12f); // Along the rise of the deck.
        lid.box({},{.46f,.62f,.030f},hatch);
        for (float y:{-.18f,.18f}) lid.box({-.18f,y,.020f},{.06f,.10f,.014f},polished);
        sideLight(g,{6.12f,.50f,1.74f},.7f,0x18e06a,0);
        sideLight(g,{6.12f,-.50f,1.74f},-.7f,0xff2a22,0);
        for (float s:{-1.f,1.f}) {
            // Trim tabs with their rams, tow eyes, and the outlets of the bait wells.
            cushion(g,{-5.72f,1.36f*s,-.105f},{.44f,.52f,.030f},.010f,polished,1);
            g.tube({-5.55f,1.36f*s,.20f},{-5.82f,1.36f*s,-.085f},.018f,polished,8);
            cushion(g,{-5.555f,1.36f*s,.21f},{.05f,.12f,.10f},.015f,dark,0);
            g.torus({-5.60f,1.62f*s,.52f},{0,1,0},.040f,.012f,polished,12,6);
            for (float z:{.62f,.74f}) {
                g.tube({-5.53f,1.70f*s,z},{-5.590f,1.70f*s,z},.028f,polished,10);
                g.tube({-5.590f,1.70f*s,z},{-5.598f,1.70f*s,z},.017f,pit,8);
            }
            // Name on the cheeks of the console.
            g.text({1.10f,s*(s>0 ? .756f : .768f),.93f},{s,0,0},Up,"OUTRAGE",.13f,Mat{0x18283a,.3f},.66f);
        }
        // Tread on the foredeck, hinges of its locker, lifebuoy on the bait station and extinguisher on the leaning post.
        bothSides(g,[](Geo h) {
            for (float t:{.67f,.72f,.77f}) patch(h,nonskid,3,2,[&](float u,float v) {
                const V3 r=rail(lerp(t,t+.042f,u));
                const float y=lerp(r.y-.26f,.36f,v);
                return V3{r.x,y,r.z+.055f*std::sin(.5f*Pi*(1-y/r.y))+.012f};
            },true);
        });
        const V3 buoy{-1.72f,.835f,1.02f};
        g.torus(buoy,{0,1,0},.215f,.056f,Mat{0xe8501c,.55f},22,8);
        for (int i=0;i<4;++i) {const V2 a=dir(Tau*(float(i)+.5f)/4); const V3 c=buoy+V3{.215f*a.x,0,.215f*a.y},along{-.035f*a.y,0,.035f*a.x}; g.tube(c-along,c+along,.066f,Mat{0xf0f1ee,.5f},10,false);}
        g.tube({-1.02f,-.835f,.72f},{-1.02f,-.835f,1.04f},.055f,Mat{0xc4201a,.35f},12);
        g.cone({-1.02f,-.835f,1.04f},{-1.02f,-.835f,1.10f},.050f,.018f,dark,10);
        // Gear: cooler with a cushion on it, gaffs under the gunwale, a net, two fenders on the bow and trolling rods aft.
        cushion(g,{2.92f,0,Sole+.20f},{.44f,.82f,.40f},.05f,Mat{0xf3f3f0,.4f},2);
        cushion(g,{2.92f,0,Sole+.425f},{.46f,.84f,.06f},.02f,Mat{0xe8e8e3,.4f},1);
        for (float s:{-1.f,1.f}) {
            for (int i=0;i<2;++i) g.tube({-4.0f,s*(1.585f-.004f*float(i)),.74f+.09f*float(i)},{-1.7f,s*(1.605f-.004f*float(i)),.75f+.09f*float(i)},.013f,Mat{i ? 0xd9b11fu : 0xe9e9e4u,.4f},7);
            for (float t:{.115f,.17f}) {const V3 r=curve(Rail,t); rod(g.local({r.x,s*(r.y-.17f),r.z+.04f},s*.5f*Pi-s*.5f,-.28f),2.30f,s<0 ? 0xd8c022 : 0x2f8fd0,0);}
        }
        for (float x:{-.35f,.05f}) g.tube({x-1.72f,.12f,Sole+1.05f},{x-1.72f,.12f,Sole+1.14f},.035f,Mat{0xc84a3a,.4f},12);
    }
    for (float y:{-1.23f,-.41f,.41f,1.23f})
        outboard(out,{.pivot={-5.60f,y,.46f},.height=1.95f,.side=y<0 ? -1.f : 1.f,.cowl=Mat{0x101316,.16f,.25f},.flash=0xcfd6da,.name="400"},detail);
    helmsman(out,{-.47f,.30f,Step},[] {
        Crew c;
        c.hip={-.06f,0,.955f};
        c.chest={.02f,0,1.440f};
        c.hand={V3{.500f,-.185f,.965f},V3{.500f,.185f,.965f}};
        c.foot={V3{-.12f,-.17f,0},V3{.05f,.16f,0}};
        c.vest=0x1d5fa8;
        c.suit=0x3c4650;
        return c;
    }(),detail);
}

} // namespace night

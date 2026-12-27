#include "NSOutboard.h"

// MasterCraft X24: 7.4 m of tow boat with a wide pickle fork bow, 2.59 m of beam, a folding tower and room for a crowd.
namespace night {
namespace {

constexpr Mat white{0xf1f2f1,.24f}, black{0x111418,.24f,.2f}, vinyl{0xe9e8e3,.58f}, slate{0x363d44,.62f}, stitch{0x9aa0a4,.7f}, satin{0x1b1f24,.42f,.25f};
constexpr Mat polished=steel(0xd2d9dd,.15f), foam{0x5c6063,.86f}, groove{0x2a2d30,.9f}, pit{0x07090b,.85f}, bronze=steel(0xb39a62,.25f);
constexpr float Sole=.14f;

constexpr std::array<V3,10> Keel{{{-2.98f,0,-.42f},{-2.2f,0,-.45f},{-1.2f,0,-.47f},{0,0,-.48f},{1.2f,0,-.46f},{2.1f,0,-.38f},{2.8f,0,-.22f},{3.2f,0,-.05f},{3.42f,0,.10f},{3.52f,0,.20f}}};
constexpr std::array<V3,10> Chine{{{-2.98f,1.10f,.02f},{-2.2f,1.14f,.01f},{-1.2f,1.16f,0},{0,1.15f,.01f},{1.2f,1.08f,.05f},{2.12f,.93f,.10f},{2.83f,.72f,.16f},{3.24f,.52f,.19f},{3.46f,.30f,.205f},{3.53f,0,.21f}}};
constexpr std::array<V3,10> Rail{{{-3.02f,1.14f,.72f},{-2.2f,1.235f,.84f},{-1.2f,1.285f,.92f},{0,1.295f,.96f},{1.2f,1.265f,.975f},{2.15f,1.17f,.985f},{2.95f,1.01f,1.0f},{3.40f,.80f,1.01f},{3.66f,.48f,1.015f},{3.75f,0,1.02f}}};

V3 bottom(float t,float v) {return lerp(curve(Keel,t),curve(Chine,t),v);}
V3 side(float t,float v) {
    V3 p=lerp(curve(Chine,t),curve(Rail,t),v);
    const float s=std::sin(Pi*v);
    p.y+=.030f*s*smooth(.75f,.45f,t);
    p.y*=1-.07f*s*smooth(.45f,.80f,t);
    return p;
}
V3 rail(float t) {return curve(Rail,t);}
V3 shell(float t,float v) {return v<.3f ? bottom(t,v/.3f) : side(t,(v-.3f)/.7f);} // From keel to rail.
float at(float x) { // The place on the rail abreast of X.
    float a=0,b=1;
    for (int i=0;i<14;++i) {const float m=.5f*(a+b); (rail(m).x<x ? a : b)=m;}
    return .5f*(a+b);
}

void hullOfIt(Geo g,Mat paint,int detail) {
    const int n=detail==0 ? 38 : detail==1 ? 20 : 9;
    patch(g,white,n,detail==0 ? 4 : 1,bottom,true);
    patch(g,paint,n,detail==0 ? 7 : detail==1 ? 3 : 2,side,true);
    transom(g,white,1,1,bottom);
    transom(g,paint,detail==0 ? 6 : 2,detail==0 ? 3 : 1,side);
    if (detail==2) return;
    // The black sweep that climbs toward the stern and fades at the bow, a white line above it, and the spear along the sheer.
    const int m=detail==0 ? 32 : 20;
    const float lift=detail ? .020f : .008f;
    const auto sweepTop=[](float u) {return .012f+(.128f+.50f*std::pow(1-u,3.2f))*smooth(1,.78f,u);};
    band(g,black,m,detail==0 ? 3 : 1,side,0,.965f,[](float) {return .012f;},sweepTop,lift);
    band(g,white,m,1,side,0,.965f,[&](float u) {return sweepTop(u)+.012f;},[&](float u) {return sweepTop(u)+.034f;},lift+.001f);
    band(g,black,m,1,side,.05f,.97f,[](float u) {return .80f-.05f*u;},[](float u) {return .80f-.05f*u+.055f*std::sin(Pi*std::min(1.f,.08f+u));},lift);
    std::vector<Sweep> rub;
    for (int i=0;i<=m;++i) {
        const float t=float(i)/float(m);
        const Frame f=onHull(side,t,.965f);
        rub.push_back({t<1 ? f.origin+f.z*.006f : side(1,.965f)+V3{.006f,0,0},.018f,.022f});
    }
    sweep(g,rub,satin,detail ? 4 : 6,1,.4f);
    if (detail) return;
    for (float v:{.36f,.70f}) strake(g,white,24,bottom,v,0,.84f,.050f,.026f);
    // Surf plates, exhaust, and the drains of the ballast tanks.
    g.box({-3.05f,.86f,.13f},{.05f,.40f,.22f},polished);
    for (float t:{.18f,.215f,.25f}) {const Frame f=onHull(side,t,.36f); g.tube(f.origin,f.origin+f.z*.014f,.024f,polished,10); g.tube(f.origin+f.z*.014f,f.origin+f.z*.019f,.015f,pit,8);}
}

// One length of seat with a backrest against the hull side. X runs along it, the back is at +Y.
void lounge(Geo g,float length,Mat pad,Mat accent,int detail) {
    g.box({0,.02f,.13f},{length,.46f,.26f},slate);
    cushion(g,{0,0,.33f},{length,.50f,.14f},.05f,pad,1);
    Geo back=g.local({0,.255f,.56f},0,0,.12f);
    cushion(back,{},{length,.12f,.36f},.045f,pad,1);
    cushion(back,{0,.005f,.17f},{length,.13f,.07f},.030f,slate,1);
    if (detail) return;
    back.box({0,-.061f,.06f},{length-.08f,.010f,.020f},accent);
    for (int i=1;i<int(length/.42f);++i) {
        const float x=-.5f*length+.42f*float(i);
        g.beam({x,-.21f,.401f},{x,.17f,.401f},.008f,.006f,stitch);
        back.beam({x,-.061f,-.14f},{x,-.061f,.04f},.008f,.006f,stitch);
    }
}

void inside(Geo g,Mat paint,int detail) {
    const int n=detail==0 ? 24 : detail==1 ? 12 : 6;
    const float aft=at(-2.02f),bow=at(3.12f);
    bothSides(g,[&](Geo h) {
        tub(h,shell,rail,.155f,Sole,aft,bow,white,slate,foam,n);
        // The pickle fork: a flat deck across the bow, and the sun deck over the engine.
        const auto fore=[&](float u,float v) {const V3 r=rail(lerp(bow,1.f,u)); return V3{r.x,r.y*(1-v),r.z+.022f*std::sin(.5f*Pi*v)};};
        patch(h,white,detail==0 ? 8 : 3,detail==0 ? 4 : 1,fore,true);
        patch(h,slate,2,1,[&](float u,float v) {const V3 p=fore(0,v); const float z=lerp(Sole,p.z,u); return V3{p.x,std::min(p.y,(halfBeam(shell,p.x,z)-.02f)*(1-v)),z};},true);
        const auto stern=[&](float u,float v) {const V3 r=rail(lerp(0.f,aft,u)); return V3{r.x,r.y*(1-v),r.z+.10f*smooth(0,.25f,v)*smooth(-.1f,.5f,u)};};
        patch(h,paint,detail==0 ? 8 : 3,detail==0 ? 6 : 2,stern,true);
        patch(h,slate,2,detail==0 ? 6 : 2,[&](float u,float v) {const V3 p=stern(1,v); const float z=lerp(Sole,p.z,u); return V3{p.x,std::min(p.y,(halfBeam(shell,p.x,z)-.02f)*(1-v)),z};});
        if (detail==2) return;
        // Pads on the sun deck, left and right of the walkway.
        cushion(h,{-2.50f,.62f,.915f},{.78f,.80f,.10f},.04f,vinyl,1);
        if (detail==0) {
            for (float x:{-2.70f,-2.32f}) h.beam({x,.26f,.966f},{x,.98f,.966f},.008f,.006f,stitch);
            h.box({-2.50f,.15f,.945f},{.90f,.17f,.012f},foam);
            for (float t:{.06f,.44f,.90f}) {const V3 r=rail(t); cleat(h,{r.x,r.y-.075f,r.z+.010f},heading((rail(t+.01f)-rail(t-.01f)).xy()),.17f,0);}
            for (float x:{-1.5f,-.35f,2.2f}) {const V3 r=rail(at(x)); h.tube({x,r.y-.078f,r.z},{x,r.y-.078f,r.z+.016f},.042f,polished,12); h.tube({x,r.y-.078f,r.z+.016f},{x,r.y-.078f,r.z+.021f},.033f,pit,12);}
            for (float x:{-1.7f,-.9f,-.1f,1.9f,2.6f}) {const V3 r=rail(at(x)); h.box({x,r.y-.162f,r.z-.06f},{.10f,.012f,.016f},lit(0x59b8ff,2));}
        }
        // Bow seats run into a common pad at the front.
        for (int i=0;i<2;++i) {
            const float x=1.86f+.68f*float(i);
            lounge(h.local({x,halfBeam(shell,x+.30f,Sole+.10f)-.29f,Sole},-.09f-.14f*float(i)),.68f,vinyl,paint,detail);
        }
        cushion(h,{2.98f,.26f,Sole+.33f},{.30f,.52f,.14f},.05f,vinyl,1);
        h.box({2.98f,.26f,Sole+.13f},{.28f,.52f,.26f},slate);
    });
    if (detail==2) {
        g.box({-.6f,-.82f,.34f},{2.6f,.5f,.4f},vinyl);
        g.box({1.08f,.62f,.55f},{.5f,.9f,.8f},slate);
        g.box({1.08f,-.72f,.55f},{.5f,.7f,.8f},slate);
        return;
    }
    // Cockpit: a wraparound to port and aft, a shorter bench behind the helm.
    for (int i=0;i<2;++i) lounge(g.local(Frame{{-1.28f+1.24f*float(i),-.80f,Sole},{-1,0,0},{0,-1,0},{0,0,1}}),1.22f,vinyl,paint,detail);
    lounge(g.local({-1.17f,.80f,Sole}),1.10f,vinyl,paint,detail);
    lounge(g.local(Frame{{-1.72f,0,Sole},{0,1,0},{-1,0,0},{0,0,1}}),1.10f,vinyl,paint,detail);

    // Consoles left and right of the walkway, and the captain's chair.
    for (float s:{-1.f,1.f}) {
        const float y=.665f*s;
        sweep(g,{{{1.12f,y,Sole-.01f},.44f,.28f},{{1.12f,y,.70f},.44f,.28f},{{1.16f,y,.92f},.42f,.25f},{{1.19f,y,.985f},.38f,.20f}},slate,detail==0 ? 16 : 8,detail==0 ? 2 : 1,.68f,{1,0,0});
    }
    // Toward the bow each console is a backrest for whoever lies there.
    for (float s:{-1.f,1.f}) {
        Geo rest=g.local({1.415f,.665f*s,.66f},0,-.10f);
        cushion(rest,{},{.11f,.66f,.50f},.045f,vinyl,1);
        cushion(rest,{.020f,0,.20f},{.12f,.50f,.13f},.045f,slate,1);
        if (detail) continue;
        rest.box({.056f,0,.09f},{.010f,.62f,.018f},paint);
        for (float y:{-.11f,.11f}) rest.beam({.057f,y,-.21f},{.057f,y,.07f},.007f,.006f,stitch);
        for (float y:{-.28f,.28f}) rest.tube({-.02f,y,-.33f},{-.02f,y,-.27f},.012f,polished,6);
        g.tube({1.02f,s*1.03f,.62f},{1.02f,s*1.03f,.66f},.040f,polished,12); // Drinks.
    }
    const V3 face=unit(V3{-.80f,0,.60f}),across{0,1,0};
    Geo d=g.local(Frame{{.900f,.62f,.905f},across,unit(cross(face,across)),face});
    const float turn=d.frame.y.z<0 ? 1.f : -1.f;
    cushion(d,{0,0,0},{.72f,.25f,.040f},.014f,satin,detail ? 0 : 1);
    d.quad({-.24f,-.090f,.028f},{.24f,-.090f,.028f},{.24f,.090f,.028f},{-.24f,.090f,.028f},Mat{0x0c2230,.18f,0,1.0f});
    if (detail==0) {
        d.text({-.12f,-turn*.012f,.040f},{1,0,0},{0,-turn,0},"23.2",.080f,lit(0xf3fbff,2),.60f);
        for (int i=0;i<8;++i) d.box({.05f+.022f*float(i),turn*(.050f-.006f*float(i)),.038f},{.014f,.020f+.012f*float(i),.002f},lit(i<6 ? 0x39d0ff : 0xff8a3a,1.8f));
        for (int i=0;i<5;++i) d.tube({-.31f+.0f*float(i),turn*(-.08f+.04f*float(i)),.02f},{-.31f,turn*(-.08f+.04f*float(i)),.034f},.012f,polished,8);
    }
    helmWheel(g,{.735f,.52f,.905f+.155f},.62f,.175f,satin,detail);
    cushion(g,{.20f,.52f,.69f},{.50f,.52f,.13f},.05f,vinyl,1);
    Geo back=g.local({-.045f,.52f,1.02f},0,-.12f);
    cushion(back,{},{.12f,.52f,.62f},.05f,vinyl,1);
    cushion(back,{-.050f,0,-.02f},{.05f,.54f,.56f},.02f,slate,1);
    g.tube({.20f,.52f,Sole},{.20f,.52f,.63f},.05f,polished,detail ? 8 : 14);
    g.tube({.20f,.52f,Sole},{.20f,.52f,Sole+.02f},.17f,polished,detail ? 8 : 18);
    if (detail==0) {
        back.box({.061f,0,.14f},{.010f,.40f,.022f},paint);
        for (float s:{-1.f,1.f}) cushion(g,{.18f,.52f+.285f*s,.88f},{.34f,.05f,.05f},.02f,slate,1);
        // Throttle on the side, drinks, a towel, the hatch in the floor and the glove box to port.
        pipe(g,{{.79f,1.14f,.83f},{.76f,1.06f,.93f},{.80f,1.03f,1.02f}},.012f,polished,8,3);
        g.ellipsoid({.805f,1.025f,1.03f},{.024f,.022f,.026f},slate,8,6);
        g.box({-.55f,0,Sole+.004f},{.86f,.50f,.010f},foam);
        for (int i=0;i<4;++i) g.box({-.55f,0,Sole+.010f+.0f*float(i)},{.80f-.18f*float(i),.44f-.10f*float(i),.004f+.003f*float(i)},i%2 ? foam : groove);
        g.box({.838f,-.66f,.62f},{.014f,.52f,.26f},satin);
        g.box({.826f,-.66f,.70f},{.014f,.12f,.022f},polished);
        cushion(g,{-1.75f,-.45f,.575f},{.34f,.42f,.05f},.02f,Mat{0xe06a2a,.9f},1);
    }
}

void screen(Geo g,int detail) {
    // Wraparound glass in five panes with a walkway through the middle one.
    const std::array<V3,5> low{{{.36f,1.170f,.985f},{1.18f,1.085f,.995f},{1.62f,.80f,1.005f},{1.80f,.27f,1.01f},{1.82f,0,1.01f}}};
    const std::array<V3,5> high{{{.10f,1.120f,1.215f},{.82f,1.020f,1.385f},{1.20f,.74f,1.42f},{1.36f,.25f,1.43f},{1.38f,0,1.43f}}};
    bothSides(g,[&](Geo h) {
        for (std::size_t i=0;i<4;++i) {
            if (detail==2) {h.quad(high[i],high[i+1],low[i+1],low[i],glass(0x1c2c38)); continue;}
            h.quad(high[i],high[i+1],low[i+1],low[i],clear(64));
            h.beam(high[i],high[i+1],.022f,.020f,satin);
            h.beam(low[i],low[i+1],.030f,.026f,satin);
        }
        if (detail==2) return;
        for (std::size_t i=0;i<4;++i) h.beam(low[i],high[i],.022f,.022f,satin);
    });
    if (detail) return;
    // Mirror on its arm in the middle of the frame.
    pipe(g,{{1.37f,0,1.43f},{1.34f,0,1.53f},{1.27f,0,1.57f}},.010f,satin,7,2);
    cushion(g,{1.25f,0,1.60f},{.045f,.34f,.12f},.02f,satin,2);
    g.quad({1.219f,-.155f,1.555f},{1.219f,-.155f,1.645f},{1.219f,.155f,1.645f},{1.219f,.155f,1.555f},glass(0x8ea6b5,.85f));
}

// A wakeboard, its length along Z, its top looking along +Y.
void board(Geo g,RGB color,RGB second,int detail) {
    const int n=detail ? 8 : 14;
    const auto deck=[&](float u,float v,float face) {
        const float z=2*u-1,w=2*v-1,k=std::pow(std::abs(z),3.2f);
        const float half=.215f*std::sqrt(std::max(.0f,1-std::pow(std::abs(z),6.f)));
        return V3{half*w,face*.014f*(1-w*w)*(1-std::pow(z,8.f))-.095f*k,.70f*z};
    };
    patch(g,Mat{color,.24f},n,detail ? 2 : 4,[&](float u,float v) {return deck(u,v,1);});
    patch(g,Mat{second,.24f},n,detail ? 2 : 4,[&](float u,float v) {return deck(u,v,-1);},true);
    if (detail) return;
    patch(g,Mat{second,.24f},6,1,[&](float u,float v) {return deck(lerp(.60f,.86f,u),lerp(.30f,.70f,v),1)+V3{0,.009f,0};});
    patch(g,Mat{second,.24f},4,1,[&](float u,float v) {return deck(lerp(.14f,.24f,u),lerp(.12f,.88f,v),1)+V3{0,.009f,0};});
    for (float s:{-1.f,1.f}) { // Boots.
        Geo b=g.local({0,.016f,.27f*s},0,0,0);
        sweep(b,{{{0,0,0},.060f,.135f},{{0,.045f,0},.062f,.135f},{{0,.12f,-.030f},.055f,.075f},{{0,.24f,-.040f},.052f,.070f}},Mat{0x1c2126,.7f},8,1,.25f,{0,0,1});
        for (float z:{.045f,.090f}) b.box({0,.075f,z-.02f},{.13f,.014f,.018f},Mat{second,.6f});
    }
}

void tower(Geo g,Mat paint,int detail) {
    const int sides=detail==0 ? 10 : detail==1 ? 6 : 5,steps=detail==0 ? 2 : 1;
    bothSides(g,[&](Geo h) {
        // Two legs a side, the front one broad, folded together at a hinge.
        sweep(h,{{{.34f,1.200f,.93f},.034f,.150f},{{-.10f,1.175f,1.36f},.032f,.120f},{{-.80f,1.080f,2.06f},.030f,.085f},{{-1.16f,.980f,2.38f},.032f,.075f},{{-1.30f,.700f,2.52f},.040f,.062f},{{-1.34f,0,2.56f},.046f,.060f}},satin,sides,steps,.45f,{0,1,0});
        sweep(h,{{{-.62f,1.205f,.91f},.030f,.105f},{{-.92f,1.165f,1.42f},.028f,.080f},{{-1.26f,1.060f,2.10f},.026f,.060f},{{-1.32f,.960f,2.36f},.030f,.055f}},satin,sides,steps,.45f,{0,1,0});
        if (detail==2) return;
        sweep(h,{{{.21f,1.205f,1.06f},.041f,.075f},{{-.12f,1.186f,1.38f},.039f,.060f},{{-.66f,1.110f,1.92f},.037f,.040f}},paint,sides,detail==0 ? 3 : 1,.45f,{0,1,0});
        for (V3 p:{V3{.34f,1.20f,.955f},V3{-.62f,1.205f,.925f}}) cushion(h,p,{.34f,.11f,.05f},.02f,satin,1);
        // Speakers in pods, with a ring of light.
        for (float x:{-.74f,-.50f}) {
            const float z=1.76f-(x+.50f);
            h.cone({x+.09f,.90f,z},{x-.10f,.90f,z},.070f,.112f,satin,detail==0 ? 18 : 8);
            h.tube({x-.10f,.90f,z},{x-.103f,.90f,z},.094f,pit,detail==0 ? 18 : 8);
            if (detail==0) {h.torus({x-.104f,.90f,z},{1,0,0},.098f,.006f,lit(0x3fb6ff,2.4f),20,4); h.cone({x-.104f,.90f,z},{x-.120f,.90f,z},.030f,.008f,polished,10);}
            h.beam({x,.94f,z+.02f},{x-.02f,1.11f,z+.04f},.05f,.03f,satin);
        }
        // Racks with two boards on each side.
        for (float z:{1.52f,1.90f}) {
            const float x=-.62f-.5f*(z-1.52f);
            pipe(h,{{x-.10f,1.15f,z},{x-.10f,1.30f,z-.02f},{x-.10f,1.46f,z+.01f}},.013f,polished,detail==0 ? 8 : 5,detail==0 ? 3 : 1);
            pipe(h,{{x-.34f,1.12f,z},{x-.34f,1.30f,z-.02f},{x-.34f,1.46f,z+.01f}},.013f,polished,detail==0 ? 8 : 5,detail==0 ? 3 : 1);
        }
    });
    if (detail==2) return;
    struct Rack {float y; RGB color,second; float flip;};
    for (const Rack& r:{Rack{1.245f,0xf2f3f0,0xd9412a,1},Rack{1.390f,0x17191c,0x35c3e8,1},Rack{-1.245f,0xe7b321,0x16181b,-1},Rack{-1.390f,0xf2f3f0,0x3a56c4,-1}}) {
        board(g.local(pose({-.93f,r.y,1.70f},0,-.32f)).local({},r.flip<0 ? Pi : 0),r.color,r.second,detail);
    }
    // Tow point, light bar and rolled shade.
    g.tube({-1.36f,0,2.60f},{-1.36f,0,2.665f},.024f,polished,detail ? 6 : 12);
    g.ellipsoid({-1.36f,0,2.665f},{.040f,.040f,.022f},polished,detail ? 6 : 12,5);
    if (detail) return;
    cushion(g,{-1.245f,0,2.505f},{.05f,1.02f,.040f},.012f,pit,1);
    for (int i=0;i<10;++i) g.box({-1.216f,-.45f+.10f*float(i),2.505f},{.012f,.074f,.024f},lit(0xf1f7ff,3));
    g.tube({-1.03f,-1.00f,2.28f},{-1.03f,1.00f,2.28f},.055f,Mat{0x23282d,.85f},12);
    for (float y:{-.55f,0.f,.55f}) g.torus({-1.03f,y,2.28f},{0,1,0},.056f,.006f,polished,14,4);
    // The rope runs from the tower to its coil and handle on the sun deck.
    pipe(g,{{-1.36f,.02f,2.62f},{-1.72f,.16f,1.80f},{-2.20f,.30f,1.10f},{-2.45f,.42f,.985f}},.0065f,Mat{0xe8f04a,.7f},5,5);
    for (int i=0;i<3;++i) g.torus({-2.52f,.55f,.978f+.012f*float(i)},Up,.13f-.012f*float(i),.0075f,Mat{0xe8f04a,.7f},22,5);
    g.tube({-2.72f,.46f,.985f},{-2.72f,.78f,.985f},.017f,slate,8);
}

void platform(Geo g,int detail) {
    cushion(g,{-3.27f,0,.115f},{.56f,2.02f,.065f},.028f,white,detail<2 ? 1 : 0);
    if (detail==2) return;
    cushion(g,{-3.27f,0,.150f},{.50f,1.94f,.018f},.006f,foam,detail ? 0 : 1);
    for (float s:{-1.f,1.f}) g.beam({-3.0f,.62f*s,-.10f},{-3.40f,.62f*s,.09f},.05f,.03f,polished);
    if (detail) return;
    for (int i=0;i<8;++i) g.box({-3.485f+.061f*float(i),0,.1595f},{.007f,1.88f,.004f},groove);
    for (float s:{-1.f,1.f}) {
        g.tube({-2.970f,.45f*s,-.10f},{-2.995f,.45f*s,-.10f},.045f,lit(0x3fc6ff,2.8f),12);
        g.box({-3.014f,.80f*s,.56f},{.030f,.26f,.045f},lit(0xff3324,2.2f));
    }
    // Registration, garage for the ropes with its hinges, stern eyes and the outlets of the ballast.
    g.box({-3.012f,0,.255f},{.014f,1.02f,.200f},Mat{0x10151b,.3f,.2f});
    g.box({-3.020f,0,.255f},{.014f,.98f,.165f},white);
    for (float y:{-.34f,.34f}) g.tube({-3.032f,y-.05f,.345f},{-3.032f,y+.05f,.345f},.011f,polished,8);
    g.text({-3.036f,0,.255f},{0,1,0},Up,"PS 2404 X",.085f,Mat{0x17283c,.4f},.66f);
    for (float s:{-1.f,1.f}) {
        g.torus({-3.038f,.62f*s,.40f},{0,1,0},.026f,.008f,polished,12,6);
        for (float y:{.90f,.98f}) {g.tube({-3.00f,y*s,.36f},{-3.036f,y*s,.36f},.022f,polished,10); g.tube({-3.036f,y*s,.36f},{-3.044f,y*s,.36f},.014f,pit,8);}
    }
    // Ladder folded into its slot and the lettered step.
    for (float y:{-.86f,-.66f}) g.tube({-3.50f,y,.168f},{-3.12f,y,.168f},.013f,polished,8);
    for (int i=0;i<3;++i) g.tube({-3.46f+.14f*float(i),-.86f,.168f},{-3.46f+.14f*float(i),-.66f,.168f},.011f,polished,8);
}

} // namespace

void masterCraft(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    bothSides(g,[&](Geo h) {hullOfIt(h,paint,detail);});
    inside(g,paint,detail);
    screen(g,detail);
    tower(g,paint,detail);
    platform(g,detail);
    if (detail<2) for (bool port:{false,true}) {
        lettering(g,side,.50f,.50f,"MASTERCRAFT",.235f,Mat{0xf4f5f5,.2f,.2f},.64f,port,.012f);
        if (detail==0) lettering(g,side,.135f,.875f,"X24",.085f,Mat{0xf4f5f5,.2f,.2f},.70f,port,.012f);
    }
    if (detail==0) {
        sideLight(g,{3.42f,.72f,1.030f},.7f,0x18e06a,0);
        sideLight(g,{3.42f,-.72f,1.030f},-.7f,0xff2a22,0);
        g.torus({3.545f,0,.30f},{0,1,0},.030f,.009f,polished,14,6);
        g.text({-3.018f,0,.44f},{0,1,0},Up,"MASTERCRAFT",.15f,Mat{0xf4f5f5,.2f,.2f},.62f);
        g.box({3.44f,0,1.036f},{.30f,.70f,.012f},foam);
    }
    // Shaft, strut and fins below the hull.
    if (detail<2) {
        g.tube({-1.45f,0,-.43f},{-2.58f,0,-.548f},.019f,polished,detail ? 5 : 8);
        g.beam({-2.42f,0,-.42f},{-2.46f,0,-.54f},.11f,.022f,bronze);
        g.tube({-2.38f,0,-.527f},{-2.54f,0,-.544f},.034f,bronze,detail ? 6 : 12);
        for (float x:{-.10f,.25f,.60f}) g.box({x,0,-.53f},{.20f,.014f,.13f},bronze);
    }
    Watercraft::Part screw{Watercraft::Moves::Screw,{-2.60f,0,-.550f},{}};
    propeller({screw.mesh},4,.185f,.78f,.40f,bronze,detail);
    if (detail<2) Geo{screw.mesh}.cone({.05f,0,0},{-.07f,0,0},.036f,.018f,bronze,detail ? 6 : 12);
    out.parts.push_back(std::move(screw));
    Watercraft::Part rudder{Watercraft::Moves::Rudder,{-2.86f,0,-.40f},{}};
    Geo r{rudder.mesh};
    sweep(r,{{{0,0,.02f},.012f,.075f},{{-.01f,0,-.16f},.012f,.105f},{{-.02f,0,-.30f},.007f,.080f}},bronze,detail==0 ? 10 : 4,detail==0 ? 2 : 1,0,{1,0,0});
    out.parts.push_back(std::move(rudder));

    // Somebody keeps an eye on the rider from the port side.
    if (detail<2) {
        Crew c;
        c.hip={0,0,.10f};
        c.chest={-.09f,0,.575f};
        c.hand={V3{.20f,-.24f,.17f},V3{.30f,.10f,.24f}};
        c.foot={V3{.42f,-.13f,-.40f},V3{.46f,.12f,-.40f}};
        c.knees=.12f;
        c.glance=.5f;
        c.suit=0x3b5568;
        c.vest=0xd9b02a;
        crew(g.local({-.42f,-.74f,Sole+.40f},.62f*Pi),c,1+detail);
    }
    helmsman(out,{.22f,.52f,.755f},[] {
        Crew c;
        c.hip={-.02f,0,.10f};
        c.chest={-.06f,0,.585f};
        c.hand={V3{.485f,-.165f,.335f},V3{.485f,.165f,.335f}};
        c.foot={V3{.50f,-.14f,Sole-.755f},V3{.50f,.14f,Sole-.755f}};
        c.suit=0x2a333b;
        c.vest=0x1f6fb0;
        return c;
    }(),detail);
}

} // namespace night

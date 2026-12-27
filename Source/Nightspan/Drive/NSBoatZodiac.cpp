#include "NSOutboard.h"

// Zodiac Milpro FC 470: 4.70 m long, 1.90 m wide, tubes of 51 cm, an aluminium floor and a transom of ply.
namespace night {
namespace {

constexpr Mat hide=rubber(0x15181b), dark{0x1c2024,.7f}, floorMetal{0x9aa2a6,.46f,.62f}, ribMetal{0x7c858a,.40f,.66f}, ply{0xc9ccc8,.5f}, bright=steel(0xc6ced3,.2f);
constexpr Mat webbing{0x30363b,.85f}, vinyl{0x23282c,.68f};
constexpr float Radius=.255f,Floor=.115f,Transom=-1.62f;

// Middle of the tube from the cone at the stern around the bow. T from 0 to 1 is the starboard half.
constexpr std::array<Sweep,10> Tube{{
    {{-2.250f,.745f,.300f},.018f,.018f},{{-2.06f,.745f,.280f},.120f,.120f},{{-1.78f,.745f,.262f},.236f,.236f},{{-1.62f,.745f,.255f},Radius,Radius},{{-.50f,.745f,.250f},Radius,Radius},
    {{.70f,.745f,.258f},Radius,Radius},{{1.42f,.700f,.290f},.252f,.252f},{{1.88f,.510f,.345f},.246f,.246f},{{2.13f,.250f,.392f},.240f,.240f},{{2.205f,0,.408f},.238f,.238f}}};
V3 middle(float t) {
    static const auto spine=[] {std::array<V3,Tube.size()> p; for (std::size_t i=0;i<p.size();++i) p[i]=Tube[i].p; return p;}();
    return curve(spine,t);
}
float girth(float t) {
    static const auto size=[] {std::array<V3,Tube.size()> p; for (std::size_t i=0;i<p.size();++i) p[i]={Tube[i].wide,0,0}; return p;}();
    return curve(size,t).x;
}
// A counts from the outside over the top: 0 outboard, 1 on top, 2 inboard, 3 below.
V3 skinAt(float t,float a) {
    // Starboard of the way forward is outboard. At the bow it meets its mirror image head on.
    const V3 x=t>.999f ? V3{0,-1,0} : unit(middle(std::min(1.f,t+.01f))-middle(std::max(0.f,t-.01f)),{1,0,0}),y=unit(cross(Up,x));
    const float r=girth(t),w=.5f*Pi*a;
    return middle(t)+y*(r*std::cos(w))+cross(x,y)*(r*std::sin(w));
}
float tubeAt(float x) { // T on the straight part and through the shoulder.
    float a=0,b=1;
    for (int i=0;i<14;++i) {const float m=.5f*(a+b); (middle(m).x<x ? a : b)=m;}
    return .5f*(a+b);
}

void tubes(Geo g,Mat cloth,int detail) {
    const int n=detail==0 ? 40 : detail==1 ? 20 : 9,sides=detail==0 ? 18 : detail==1 ? 10 : 6;
    patch(g,cloth,n,sides,[](float t,float v) {return skinAt(t,4*v);},true);
    if (detail==2) return;
    const auto run=[&](float a,float wide,float high,float from,float to,Mat m) {
        std::vector<Sweep> s;
        const int c=detail ? 18 : 30;
        for (int i=0;i<=c;++i) {
            const float t=lerp(from,to,float(i)/float(c));
            const V3 p=skinAt(t,a);
            s.push_back({p,wide,high+(detail ? .014f : 0)});
        }
        sweep(g,s,m,detail ? 4 : 8,1,.4f,unit(skinAt(.5f,a)-middle(.5f)));
    };
    run(0,.046f,.016f,.12f,1,hide);                    // The wide rubbing strake.
    run(-.42f,.022f,.010f,.12f,1,hide);
    run(.98f,.055f,.006f,.30f,.70f,hide);              // Tread on top where one sits and steps.
    if (detail) return;
    // Seams of the five chambers, cones glued on, patches below the handles.
    for (float t:{.222f,.46f,.66f,.86f}) patch(g,Mat{tint(cloth.color,.80f),.7f},1,sides,[&](float u,float v) {
        const V3 p=skinAt(t+.010f*u,4*v);
        return p+unit(p-middle(t+.010f*u))*.004f;
    },true);
    for (float x:{-1.25f,-.45f,.35f,1.02f}) { // Carrying handles.
        const float t=tubeAt(x);
        const V3 a=skinAt(t-.012f,.45f),b=skinAt(t+.012f,.45f),o=unit(skinAt(t,.45f)-middle(t));
        cushion(g,lerp(a,b,.5f)+o*.002f,{.19f,.05f,.05f},.02f,hide,1);
        pipe(g,{a+o*.010f,lerp(a,b,.25f)+o*.045f,lerp(a,b,.75f)+o*.045f,b+o*.010f},.011f,webbing,6,3);
    }
    // Lifeline: it hangs in bights between its eyes, below the strake.
    std::vector<Sweep> line;
    for (int i=0;i<=8;++i) {
        const float t=lerp(.24f,.95f,float(i)/8);
        const V3 p=skinAt(t,.30f),o=unit(p-middle(t));
        g.tube(p-o*.006f,p+o*.012f,.026f,hide,8);
        line.push_back({p+o*.020f,.0075f,.0075f});
        if (i==8) break;
        for (float f:{.25f,.5f,.75f}) {
            const float s=lerp(.24f,.95f,(float(i)+f)/8);
            const V3 q=skinAt(s,.30f-.36f*std::sin(Pi*f)),w=unit(q-middle(s));
            line.push_back({q+w*.022f,.0075f,.0075f});
        }
    }
    sweep(g,line,Mat{0x8d1f1c,.8f},5,2);
    // Valves inside.
    for (float x:{-1.35f,.10f,1.10f}) {
        const float t=tubeAt(x);
        const V3 p=skinAt(t,1.62f),o=unit(p-middle(t));
        g.tube(p-o*.004f,p+o*.010f,.030f,dark,10);
        g.tube(p+o*.010f,p+o*.016f,.016f,hide,8);
    }
}

void bottom(Geo g,Mat cloth,int detail) {
    // The keel is inflated and pulls the cloth into a V.
    const int n=detail==0 ? 22 : detail==1 ? 10 : 5;
    const auto cloths=[](float u,float v) {
        const float x=lerp(Transom,2.12f,u);
        const float t=tubeAt(std::min(x,2.12f));
        const V3 edge=skinAt(t,3.05f);
        const float keel=section(x,{{Transom,-.205f},{.6f,-.215f},{1.35f,-.130f},{1.9f,.040f},{2.12f,.165f}});
        return V3{x,edge.y*v,lerp(keel,edge.z+.010f,std::pow(v,.86f))};
    };
    patch(g,Mat{tint(cloth.color,.72f),.74f},n,detail==0 ? 6 : 2,cloths,true);
    if (detail==0) strake(g,hide,20,cloths,.02f,0,.97f,.030f,.014f);
}

void deck(Geo g,int detail) {
    const auto half=[](float x) {const float t=tubeAt(x); return std::max(.02f,middle(t).y-std::sqrt(std::max(0.f,girth(t)*girth(t)-std::pow(middle(t).z-Floor,2.f)))+.020f);};
    // Aluminium sections, joined by their stringers, and the cloth of the bow locker behind them.
    const std::array<float,6> joint{{Transom,-.93f,-.24f,.45f,1.10f,1.62f}};
    for (std::size_t i=0;i+1<joint.size();++i) {
        const float a=joint[i]+.004f,b=joint[i+1]-.004f;
        patch(g,floorMetal,detail==0 ? 4 : 1,1,[&](float u,float v) {const float x=lerp(a,b,u); return V3{x,half(x)*(1-v),Floor};},true);
        if (detail) continue;
        for (float y=.06f;y<.50f;y+=.075f) { // Raised treads.
            const float wide=std::min(half(a),half(b))-.02f;
            if (y<wide) g.box({.5f*(a+b),y,Floor+.003f},{b-a-.05f,.016f,.012f},ribMetal);
        }
        g.box({b+.004f,.25f,Floor+.002f},{.030f,.5f,.010f},ribMetal);
    }
    patch(g,dark,1,1,[&](float u,float v) {const float x=lerp(Transom,1.66f,u); return V3{x,half(x)*(1-v),Floor-.012f};},true);
    if (detail==0) for (float x:{-1.2f,.1f}) g.tube({x,half(x)-.05f,Floor+.02f},{x+.9f,half(x+.9f)-.05f,Floor+.02f},.018f,ribMetal,8);
    // Bow locker, laced to the tubes.
    patch(g,vinyl,detail==0 ? 10 : 4,detail==0 ? 6 : 2,[&](float u,float v) {
        const float x=lerp(1.50f,2.10f,u);
        const float t=tubeAt(x);
        const V3 e=skinAt(t,1.55f);
        return V3{x,e.y*(1-v),e.z+.045f*(1-(1-v)*(1-v))*std::sin(Pi*(.15f+.7f*u))};
    },true);
    patch(g,vinyl,1,detail==0 ? 6 : 2,[&](float u,float v) {
        const V3 e=skinAt(tubeAt(1.50f),1.55f);
        const float y=e.y*(1-v),top=e.z+.045f*(1-(1-v)*(1-v))*std::sin(Pi*.15f);
        return V3{1.50f+.05f*(1-u),y,lerp(Floor-.01f,top,u)};
    },true);
}

} // namespace

void zodiac(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    const Mat cloth{paint.color,.60f};
    const int sides=detail==0 ? 12 : 6;
    bothSides(g,[&](Geo h) {
        tubes(h,cloth,detail);
        bottom(h,cloth,detail);
        deck(h,detail);
    });
    if (detail<2) for (bool port:{false,true}) {
        const auto wall=[](float t,float v) {return skinAt(t,v);};
        lettering(g,wall,.545f,.66f,"ZODIAC",.135f,Mat{0xf0f2f1,.5f},.92f,port);
        if (detail==0) lettering(g,wall,.745f,.62f,"MILPRO",.070f,Mat{0xf0f2f1,.5f},.80f,port);
    }

    // Transom with its engine pad, knees and drain.
    g.box({Transom-.022f,0,.155f},{.044f,1.13f,.56f},ply);
    g.box({Transom-.024f,0,.44f},{.060f,1.02f,.022f},hide);
    if (detail<2) {
        g.box({Transom-.024f,0,.30f},{.064f,.36f,.27f},Mat{0x3a4146,.5f,.3f});
        for (float s:{-1.f,1.f}) {
            g.beam({Transom+.01f,.44f*s,.40f},{Transom+.26f,.44f*s,.15f},.035f,.045f,ribMetal);
            if (detail==0) {
                g.torus({Transom-.050f,.43f*s,.12f},{1,0,0},.032f,.007f,bright,14,6);
                g.tube({Transom-.050f,.31f*s,-.03f},{Transom-.040f,.31f*s,-.03f},.026f,dark,10);
            }
        }
    }

    // Console and jockey seat to starboard, where the balance is with the tank to port.
    const float y=.20f;
    const Mat grp{0xd9dcd9,.34f};
    sweep(g,{{{.16f,y,Floor},.200f,.165f},{{.15f,y,.50f},.200f,.160f},{{.125f,y,.74f},.205f,.150f},{{.09f,y,.86f},.190f,.115f},{{.075f,y,.885f},.150f,.080f}},grp,detail==0 ? 18 : 8,detail==0 ? 3 : 1,.62f,{1,0,0});
    if (detail<2) {
        const Frame dash{{-.018f,y,.800f},{0,1,0},unit(V3{-.45f,0,-.893f}),unit(V3{-.893f,0,.45f})};
        Geo d=g.local(dash);
        cushion(d,{0,0,0},{.33f,.19f,.030f},.012f,dark,detail ? 0 : 1);
        d.quad({-.150f,-.075f,.0245f},{.010f,-.075f,.0245f},{.010f,.035f,.0245f},{-.150f,.035f,.0245f},Mat{0x0e3a55,.2f,0,1.1f}); // Plotter.
        if (detail==0) {
            d.quad({-.150f,-.075f,.033f},{-.095f,-.075f,.033f},{-.108f,-.030f,.033f},{-.150f,-.012f,.033f},Mat{0xb79a55,.3f,0,1.f});
            d.quad({-.035f,.005f,.033f},{.010f,-.012f,.033f},{.010f,.035f,.033f},{-.050f,.035f,.033f},Mat{0xb79a55,.3f,0,1.f});
            d.box({-.06f,-.05f,.041f},{.010f,.010f,.002f},lit(0xffffff,2.4f));
            d.beam({-.14f,.00f,.034f},{-.06f,-.05f,.034f},.006f,.002f,lit(0xffd35a,2));
            d.beam({-.06f,-.05f,.034f},{0,-.045f,.034f},.006f,.002f,lit(0xffd35a,2));
            for (float x:{.055f,.120f}) gauge(d,{x,-.045f,.020f},{0,0,1},.029f,0xff5a35,detail);
            for (int i=0;i<4;++i) d.box({.045f+.028f*float(i),.045f,.022f},{.014f,.026f,.012f},i==0 ? Mat{0xc22a22,.4f} : hide);
        }
        helmWheel(g,{-.105f,y,.715f},.42f,.155f,hide,detail);
        // Screen with a rail around it.
        patch(g,clear(48),detail ? 4 : 10,1,[&](float u,float v) {const float a=lerp(-1.25f,1.25f,u); return V3{.115f-.04f*v+.105f*std::cos(a),y+.185f*std::sin(a),lerp(.86f,1.10f,v)};});
        if (detail==0) {
            pipe(g,{{.14f,y-.185f,.70f},{.115f,y-.195f,1.06f},{.150f,y-.12f,1.135f},{.150f,y+.12f,1.135f},{.115f,y+.195f,1.06f},{.14f,y+.185f,.70f}},.013f,bright,8,4);
            g.tube({-.03f,y+.215f,.70f},{-.03f,y+.245f,.70f},.030f,dark,10); // Throttle.
            pipe(g,{{-.03f,y+.232f,.70f},{.00f,y+.236f,.80f},{.01f,y+.228f,.85f}},.010f,bright,8,3);
            g.ellipsoid({.012f,y+.228f,.855f},{.020f,.020f,.024f},hide,8,6);
        }
    }
    if (detail==0) {
        // On the front of the console: a locker with hinges and a latch, the emblem, an extinguisher and a grab rail.
        const float nose=.314f;
        cushion(g,{nose+.010f,y,.380f},{.030f,.250f,.300f},.010f,Mat{0xc4c9c7,.4f},1);
        for (float z:{.29f,.47f}) g.tube({nose+.024f,y-.115f,z-.022f},{nose+.024f,y-.115f,z+.022f},.008f,bright,6);
        g.tube({nose+.022f,y+.090f,.380f},{nose+.034f,y+.090f,.380f},.020f,dark,10);
        g.box({nose+.036f,y+.090f,.380f},{.006f,.008f,.028f},bright);
        g.text({.303f,y,.640f},{0,-1,0},Up,"ZODIAC",.050f,Mat{0x18222b,.4f},.80f);
        pipe(g,{{.10f,y-.205f,.30f},{.10f,y-.245f,.32f},{.10f,y-.245f,.62f},{.10f,y-.205f,.64f}},.010f,bright,6,3);
        g.tube({.13f,y+.255f,.200f},{.13f,y+.255f,.430f},.043f,Mat{0xc4201a,.35f},12);
        g.cone({.13f,y+.255f,.430f},{.13f,y+.255f,.462f},.040f,.016f,Mat{0xc4201a,.35f},12);
        cushion(g,{.13f,y+.255f,.485f},{.075f,.026f,.026f},.006f,dark,0);
        for (float z:{.25f,.37f}) g.torus({.13f,y+.255f,z},Up,.044f,.005f,dark,14,4);
        // Lid of the seat box with its latches, seams across the saddle.
        g.box({-.61f,y,.470f},{.306f,.578f,.010f},dark);
        for (float s:{-1.f,1.f}) cushion(g,{-.61f,y+.292f*s,.462f},{.050f,.016f,.050f},.005f,bright,0);
        for (float x:{-.74f,-.60f,-.46f}) pipe(g,{{x,y-.130f,.580f},{x,y-.085f,.625f},{x,y,.638f},{x,y+.085f,.625f},{x,y+.130f,.580f}},.0045f,Mat{0x7d868c,.7f},4,2);
        // Lifebuoy on the arch.
        g.torus({-1.545f,.17f,.86f},{1,0,0},.150f,.042f,Mat{0xe8501c,.55f},22,8);
        for (int i=0;i<4;++i) {const V2 a=dir(Tau*(float(i)+.5f)/4); g.tube({-1.545f,.17f+.150f*a.x-.024f*a.y,.86f+.150f*a.y+.024f*a.x},{-1.545f,.17f+.150f*a.x+.024f*a.y,.86f+.150f*a.y-.024f*a.x},.049f,tape,8,false);}
        g.tube({-1.50f,-.44f,.86f},{-1.50f,.44f,.86f},.011f,bright,6);
        // Her number on the quarters, and trim plates at the foot of the transom.
        for (bool port:{false,true}) lettering(g,[](float t,float v) {return skinAt(t,v);},.408f,.66f,"PS 4470",.062f,Mat{0xf0f2f1,.5f},.66f,port);
        for (float s:{-1.f,1.f}) {
            g.quad({Transom-.050f,.30f*s-.10f,.24f},{Transom-.050f,.30f*s-.10f,.36f},{Transom-.050f,.30f*s+.10f,.36f},{Transom-.050f,.30f*s+.10f,.24f},Mat{0xe2a11c,.5f});
            for (float z:{.02f,.36f}) for (float yy:{.24f,.52f}) g.tube({Transom-.044f,yy*s,z},{Transom-.052f,yy*s,z},.010f,bright,6);
        }
    }
    // Saddle on its box.
    sweep(g,{{{-.61f,y,Floor},.155f,.290f},{{-.61f,y,.36f},.150f,.285f},{{-.61f,y,.52f},.120f,.280f}},grp,detail==0 ? 16 : 8,detail==0 ? 2 : 1,.62f,{1,0,0});
    sweep(g,{{{-.93f,y,.560f},.105f,.040f},{{-.86f,y,.575f},.140f,.066f},{{-.60f,y,.570f},.135f,.064f},{{-.40f,y,.580f},.115f,.064f},{{-.33f,y,.575f},.075f,.036f}},vinyl,detail==0 ? 16 : 8,detail==0 ? 3 : 1,.42f);
    if (detail<2) {
        pipe(g,{{-.90f,y-.13f,.50f},{-.97f,y-.13f,.80f},{-.98f,y,.86f},{-.97f,y+.13f,.80f},{-.90f,y+.13f,.50f}},.016f,bright,sides,detail ? 1 : 4);
        cushion(g,{-.955f,y,.78f},{.055f,.25f,.13f},.022f,vinyl,detail ? 1 : 2);
    }

    // Stern arch with the all round light, aerial and lifebuoy light.
    if (detail<2) {
        pipe(g,{{-1.50f,-.46f,Floor},{-1.50f,-.46f,.90f},{-1.50f,-.36f,1.18f},{-1.50f,0,1.22f},{-1.50f,.36f,1.18f},{-1.50f,.46f,.90f},{-1.50f,.46f,Floor}},.020f,bright,sides,detail ? 2 : 5);
        g.tube({-1.50f,0,1.22f},{-1.50f,0,1.30f},.012f,dark,8);
        g.ellipsoid({-1.50f,0,1.325f},{.024f,.024f,.026f},lit(0xf4f7ff,3.4f),10,6);
        if (detail==0) {
            pipe(g,{{-1.50f,.28f,1.20f},{-1.51f,.28f,1.26f},{-1.56f,.28f,1.35f}},.007f,dark,6,2);
            g.beam({-1.50f,-.44f,.62f},{-1.50f,.44f,.62f},.030f,.030f,bright);
            cushion(g,{-1.47f,-.24f,1.10f},{.07f,.10f,.07f},.015f,dark,1);
            cushion(g,{-1.435f,-.24f,1.10f},{.012f,.08f,.05f},.004f,lit(0xeaf4ff,2.6f),1);
        }
    }
    if (detail==0) {
        // Fuel tank and hose, anchor on its warp, paddles along the tubes, a dry bag.
        cushion(g,{-1.32f,-.24f,.245f},{.36f,.30f,.25f},.045f,Mat{0xb52a22,.5f},2);
        g.tube({-1.36f,-.24f,.37f},{-1.36f,-.24f,.395f},.035f,hide,12);
        pipe(g,{{-1.36f,-.16f,.37f},{-1.46f,-.05f,.44f},{-1.60f,.00f,.50f},{-1.68f,-.03f,.52f}},.009f,hide,6,4);
        for (int i=0;i<4;++i) g.torus({1.22f,-.20f+.004f*float(i%2),Floor+.022f+.022f*float(i)},Up,.115f-.006f*float(i),.011f,Mat{0xd9d5c4,.9f},22,6);
        g.beam({.86f,-.20f,Floor+.03f},{1.16f,-.20f,Floor+.05f},.022f,.022f,bright);
        for (float s:{-1.f,1.f}) g.beam({.90f,-.20f,Floor+.035f},{.98f,-.20f+.13f*s,Floor+.045f},.045f,.012f,bright);
        g.beam({.88f,-.31f,Floor+.028f},{.88f,-.09f,Floor+.028f},.014f,.014f,bright);
        sweep(g,{{{.35f,-.33f,.235f},.05f,.05f},{{.42f,-.33f,.235f},.115f,.115f},{{.78f,-.33f,.235f},.115f,.115f},{{.86f,-.33f,.235f},.06f,.06f}},Mat{0xe2a11c,.55f},14,2);
        for (float s:{-1.f,1.f}) {
            const float py=.475f*s;
            g.tube({-.95f,py,.42f},{.20f,py,.43f},.016f,Mat{0x8f979c,.4f,.6f},8);
            sweep(g,{{{.18f,py,.43f},.012f,.020f},{{.30f,py,.43f},.012f,.080f},{{.56f,py,.43f},.010f,.085f},{{.62f,py,.43f},.006f,.050f}},Mat{0x1e2225,.5f},8,2,.4f);
            for (float x:{-.80f,.05f}) g.box({x,py,.425f},{.035f,.045f,.055f},webbing);
        }
        // Painter from the towing ring on the bow.
        g.torus({2.33f,0,.20f},{0,1,0},.030f,.008f,bright,14,6);
        for (float x:{-1.05f,.95f}) for (float s:{-1.f,1.f}) {
            const V3 p=skinAt(tubeAt(x),1.0f);
            g.torus({p.x,s*p.y,p.z+.014f},{1,0,0},.022f,.006f,bright,12,6);
        }
        sideLight(g,{2.005f,.375f,.600f},.65f,0x18e06a,detail);
        sideLight(g,{2.005f,-.375f,.600f},-.65f,0xff2a22,detail);
    }

    outboard(out,{.pivot={Transom-.050f,0,.420f},.height=1.40f,.side=0,.cowl=Mat{0x17191c,.22f,.2f},.flash=0xd8dde0,.name="60"},detail);

    Crew c;
    c.hip={-.02f,0,.105f};
    c.chest={.035f,0,.590f};
    c.hand={V3{.485f,-.150f,.130f},V3{.485f,.150f,.130f}};
    c.foot={V3{.22f,-.225f,Floor-.635f},V3{.22f,.225f,Floor-.635f}};
    c.knees=.20f;
    c.vest=0xd8431f;
    helmsman(out,{-.60f,y,.635f},c,detail);
}

} // namespace night

#include "NSBoatyard.h"

namespace night {
namespace {
using namespace yard;

constexpr Mat Skin{0x15191e,.24f,.34f,0,Surface::Paint}, Hide{0x20242a,.6f}, Cyan=lit(0x3fe6ff,2.6f), Alloy=steel(0xaeb7bd,.30f);
constexpr float Tail=-4.15f, Tip=4.60f, Aft=-1.62f, Front=.42f, Floor=.18f;

// A needle with an upright stem: narrow at the water, a sharp shoulder above, and a tail cut off square.
float shoulderY(float x) {return section(x,{{Tail,.30f},{-2.8f,.44f},{-1,.52f},{.6f,.48f},{2.4f,.29f},{3.9f,.10f},{Tip,0}});}
float shoulderZ(float x) {return section(x,{{Tail,.50f},{-1.4f,.60f},{.8f,.60f},{3,.50f},{Tip,.40f}});}
V3 shoulder(float x) {return {x,shoulderY(x),shoulderZ(x)};}
V3 chine(float x) {return {x,section(x,{{Tail,.20f},{-1.2f,.33f},{.8f,.29f},{2.8f,.14f},{4,.045f},{Tip,0}}),section(x,{{Tail,.10f},{-1,-.02f},{1.5f,.0f},{3.6f,.06f},{Tip,.12f}})};}
V3 keel(float x) {return {x,0,section(x,{{Tail,.02f},{-1.8f,-.20f},{1.2f,-.22f},{3.4f,-.13f},{4.3f,-.02f},{Tip,.12f}})};}
V3 flank(float x,float v) {
    V3 p=lerp(chine(x),shoulder(x),v);
    p.y-=.05f*std::sin(Pi*v)*smooth(Tip,3.4f,x); // Hollow, so the light breaks on the shoulder.
    return p;
}
float ridge(float x) {return section(x,{{Tail,.60f},{-2.9f,.78f},{-1.7f,.98f},{Aft,.98f},{Front,.86f},{1.4f,.76f},{3,.58f},{Tip,.40f}});}
float deck(float x,float y) {
    const float w=sat(std::abs(y)/std::max(.01f,shoulderY(x)));
    return lerp(ridge(x),shoulderZ(x),std::pow(w,1.55f));
}
float well(float u) {return lerp(Aft,Front,.5f-.5f*std::cos(Pi*u));} // Along the cockpit, closer together at its round ends.
float opening(float x) {
    const float m=(x-.5f*(Aft+Front))/(.5f*(Front-Aft));
    return .335f*std::pow(std::max(0.f,1-m*m*m*m),.5f);
}

void hull(Geo g,Mat paint,int detail) {
    const int n=steps(detail,40,8);
    const auto at=[](float u) {return lerp(Tail,Tip,1-std::pow(1-u,1.2f));};
    plate(g,Skin,n,steps(detail,3),[&](float u,float v) {return lerp(keel(at(u)),chine(at(u)),v);},{0,.4f,-1});
    plate(g,Skin,n,steps(detail,3),[&](float u,float v) {return flank(at(u),.55f*v);},{0,1,0});
    plate(g,paint,n,steps(detail,3),[&](float u,float v) {return flank(at(u),.55f+.45f*v);},{0,1,0});
    // The deck in colour with a dark spine, open where the pilot sits.
    const auto lay=[&](float a,float b,int k,bool open) {
        const auto inner=[&](float x) {return open ? opening(x) : 0.f;};
        plate(g,Skin,k,steps(detail,4,1),[&](float u,float v) {
            const float x=open ? well(u) : lerp(a,b,u),y=lerp(inner(x),std::max(inner(x),.42f*shoulderY(x)),v);
            return V3{x,y,deck(x,y)};
        },Up);
        plate(g,paint,k,steps(detail,5,2),[&](float u,float v) {
            const float x=open ? well(u) : lerp(a,b,u),y=lerp(std::max(inner(x),.42f*shoulderY(x)),shoulderY(x),v);
            return V3{x,y,deck(x,y)};
        },Up);
    };
    lay(Tail,Aft,steps(detail,14,3),false);
    lay(Aft,Front,steps(detail,20,5),true);
    lay(Front,Tip,steps(detail,20,4),false);
    plate(g,Skin,steps(detail,4),steps(detail,6,2),[](float u,float v) {
        const V3 low=lerp(keel(Tail),chine(Tail),u);
        const float y=lerp(low.y,shoulderY(Tail)*u,v);
        return V3{Tail,y,lerp(low.z,deck(Tail,shoulderY(Tail)*u),v)};
    },{-1,0,0});
    // Light in the shoulder from bow to stern, and a second line low on the flank.
    const int sides=detail==0 ? 6 : 3;
    bar(g,[&](float t) {return shoulder(at(lerp(.01f,.985f,t)))+V3{0,.004f,0};},n,detail>1 ? .020f : .011f,.007f,Cyan,sides);
    if (detail<2) bar(g,[&](float t) {const float x=lerp(-3.9f,-.7f,t); return flank(x,.55f-.35f*t)+V3{0,detail ? .011f : .004f,0};},steps(detail,14),.007f,.007f,Cyan,sides);
}

void cockpit(Watercraft& out,Geo half,Geo g,Mat paint,int detail) {
    const int n=steps(detail,20,5);
    plate(half,Hide,n,1,[](float u,float v) {const float x=well(u),y=opening(x); return V3{x,y,lerp(deck(x,y),Floor-.005f,v)};},{0,-1,0});
    plate(half,Dark,n,1,[](float u,float v) {const float x=well(u); return V3{x,opening(x)*v,Floor};},Up);
    if (detail<2) bar(half,[](float t) {const float x=well(t),y=opening(x); return V3{x,y,deck(x,y)+.010f};},n,.022f,.022f,Hide,detail ? 4 : 7);
    bucket(g.local({-.66f,0,.44f}),Carbon,Hide,Mat{paint.color,.5f},detail);
    g.box({-.68f,0,.27f},{.36f,.34f,.18f},Dark);
    helmsman(out,{-.66f,0,.44f},0x1b2026,paint.color,detail);
    // Fairing behind the helmet, ending in a blade.
    const auto fin=[](float u,float a) {
        const float x=lerp(-3.35f,-1.25f,u),w=section(x,{{-3.35f,.012f},{-2.4f,.09f},{-1.6f,.17f},{-1.25f,.17f}}),h=section(x,{{-3.35f,.0f},{-2.5f,.26f},{-1.7f,.52f},{-1.25f,.50f}});
        const float y=-w*std::cos(a);
        return V3{x,y,deck(x,std::min(std::abs(y)+.01f,.4f))-.02f+h*std::pow(std::max(0.f,std::sin(a)),.7f)};
    };
    const int round=steps(detail,12,4);
    plate(g,paint,steps(detail,12,3),round,[&](float u,float v) {return fin(u,Pi*v);},Up);
    plate(g,Hide,1,round,[&](float u,float v) {const V3 p=fin(1,Pi*v),c{-1.25f,0,1.2f}; return lerp(c,p,u);},{1,0,0});
    if (!detail) bar(g,[&](float t) {return fin(lerp(.03f,.97f,t),Pi/2)+Up*.004f;},12,.006f,.006f,Cyan,5);
    // Screen: a low arc in front of the dash.
    const auto foot=[](float t) {const float a=t*Pi/2,x=.12f+.62f*std::cos(a),y=.40f*std::sin(a); return V3{x,y,deck(x,y)-.004f};};
    const auto brow=[&](float t) {const V3 p=foot(t); return V3{p.x-.34f*std::cos(t*Pi/2)-.04f,p.y*.88f,lerp(1.24f,p.z+.05f,std::pow(t,2.2f))};};
    const int m=steps(detail,12,3);
    Mat pane=clear(70);
    pane.color=0x0a2a34;
    plate(half,pane,m,steps(detail,4),[&](float u,float v) {return lerp(foot(u),brow(u),v);},{1,.5f,.4f});
    bar(half,brow,m,detail>1 ? .016f : .009f,.009f,Skin,detail ? 3 : 6);
    if (detail<2) bar(half,foot,m,.010f,.010f,Skin,detail ? 3 : 6);
    // Dash: one wide display and a yoke.
    cushion(g,{.22f,0,.79f},{.20f,.56f,.16f},.05f,Skin,detail ? 0 : 2);
    plotter(g.local({.105f,0,.835f},Pi,.42f),{.36f,.12f},2,detail);
    const V3 hub{-.14f,0,.78f};
    if (detail<2) g.tube(hub,{.18f,0,.74f},.020f,Alloy,detail ? 4 : 8);
    Mesh yoke;
    Geo y{yoke};
    for (float s:{-1.f,1.f}) {
        pipe(y,{{0,s*.03f,-.02f},{0,s*.13f,-.05f},{0,s*.19f,-.03f},{0,s*.195f,.05f}},.015f,Black,detail ? 4 : 8,detail ? 1 : 3);
        if (!detail) y.box({-.017f,s*.19f,.045f},{.008f,.018f,.018f},s<0 ? lit(0xff5a3a,2) : Cyan);
    }
    cushion(y,{0,0,-.01f},{.05f,.15f,.08f},.018f,Carbon,detail ? 0 : 1);
    out.parts.push_back({Watercraft::Moves::Wheel,hub,std::move(yoke)});
    if (detail) return;
    for (float s:{-1.f,1.f}) g.box({-.55f,s*.323f,.62f},{1.3f,.008f,.010f},Cyan);
}

// The two wings below, each on its own strut, and the motor in the bulb of the rear one.
void foils(Watercraft& out,Geo g,Mat paint,int detail) {
    using enum Watercraft::Moves;
    const V3 front{1.55f,0,-.10f},rear{-2.35f,0,-.05f};
    const int sides=detail==0 ? 14 : detail==1 ? 7 : 4;
    const auto wing=[&](Geo at,float x,float span,float z,float chord,float drop) {
        for (float s:{-1.f,1.f}) blade(at,{{{x,0,z},chord,.052f,Up},{{x-.10f*chord,s*.55f*span,z-drop*.35f},.82f*chord,.040f,{0,s*.10f,1}},{{x-.42f*chord,s*.95f*span,z-drop},.46f*chord,.022f,{0,s*.30f,1}},
                                           {{x-.60f*chord,s*span,z-drop+.13f},.26f*chord,.014f,{0,-s,.25f}}},Skin,detail,detail ? 1 : 3);
    };
    Mesh a;
    Geo f{a};
    blade(f,{{{.24f,0,.02f},.52f,.074f,{0,1,0}},{{.14f,0,-.70f},.40f,.056f,{0,1,0}},{{.12f,0,-1.36f},.36f,.050f,{0,1,0}}},Skin,detail,2);
    sweep(f,{{{.42f,0,-1.37f},.008f,.008f},{{.25f,0,-1.37f},.050f,.050f},{{-.05f,0,-1.37f},.060f,.060f},{{-.42f,0,-1.37f},.012f,.012f}},paint,sides,detail ? 1 : 3);
    wing(f,.16f,1.52f,-1.36f,.42f,.05f);
    out.parts.push_back({Foil,front,std::move(a),0});
    Mesh b;
    Geo r{b};
    blade(r,{{{.24f,0,.02f},.50f,.076f,{0,1,0}},{{.16f,0,-.70f},.40f,.058f,{0,1,0}},{{.14f,0,-1.29f},.38f,.052f,{0,1,0}}},Skin,detail,2);
    sweep(r,{{{.46f,0,-1.30f},.010f,.010f},{{.26f,0,-1.30f},.074f,.074f},{{-.10f,0,-1.30f},.086f,.086f},{{-.46f,0,-1.30f},.052f,.052f}},paint,sides,detail ? 1 : 3);
    wing(r,.16f,.92f,-1.30f,.32f,-.04f);
    if (detail<2) r.torus({-.30f,0,-1.30f},{1,0,0},.080f,.007f,Cyan,sides,detail ? 3 : 5);
    out.parts.push_back({Foil,rear,std::move(b),0});
    Mesh prop;
    screw(Geo{prop},.19f,4,Alloy,detail);
    out.parts.push_back({Screw,{-2.90f,0,-1.35f},std::move(prop)});
    // Steps where the struts enter the hull.
    if (detail<2) for (const V3& p:{front,rear}) cushion(g,p+V3{-.03f,0,-.10f},{.66f,.16f,.06f},.028f,Carbon,1);
}

void fittings(Geo half,Geo g,Mat paint,int detail) {
    g.box({Tail-.008f,0,.42f},{.02f,.36f,.018f},lit(0xff3424,2.4f));
    if (detail>1) return;
    // Winglets that catch her when she drops off the foils.
    blade(half,{{{-1.35f,.40f,.40f},1.15f,.080f,{0,.2f,1}},{{-1.75f,.98f,.30f},.70f,.050f,{0,.3f,1}},{{-1.95f,1.16f,.12f},.42f,.028f,{0,1,.5f}}},Skin,detail,2);
    for (float s:{-1.f,1.f}) {
        V3 p=flank(3.55f,.80f);
        p.y=s*(p.y+.008f);
        sideLight(g,p,.15f*s,s<0 ? 0xff3424 : 0x3cf08c,detail);
    }
    if (detail) return;
    for (float s:{-1.f,1.f}) {
        lettering(g,"SELKIE",1.35f,.15f,ink(paint),s,[](float x,float up) {return flank(x,.76f+up/.62f);},.008f);
    }
    for (float s:{-1.f,1.f}) {
        lettering(g,"PS 0046",2.85f,.060f,ink(paint),s,[](float x,float up) {return flank(x,.78f+up/.50f);},.008f,.66f);
        lettering(g,"46",-1.86f,.26f,ink(paint),s,[](float x,float up) { // On the fairing behind the helmet.
            const float w=section(x,{{-3.35f,.012f},{-2.4f,.09f},{-1.6f,.17f},{-1.25f,.17f}}),h=section(x,{{-3.35f,.0f},{-2.5f,.26f},{-1.7f,.52f},{-1.25f,.50f}});
            const float a=std::asin(std::pow(clamp(.50f+up/h,.05f,.98f),1/.7f)),y=w*std::cos(a);
            return V3{x,y,deck(x,std::min(y+.01f,.4f))-.02f+h*std::pow(std::sin(a),.7f)};
        },.010f,.62f);
        // Belts over the seat, switches and a grab handle under the coaming.
        g.beam({-.845f,s*.075f,1.02f},{-.785f,s*.070f,.62f},.038f,.008f,Mat{0xc9ced2,.8f});
        for (int i=0;i<4;++i) g.box({-.10f+.06f*float(i),s*.300f,.70f},{.028f,.030f,.024f},i==1 ? lit(s<0 ? 0xff7a3a : 0x35d0a0,1.8f) : Alloy);
        pipe(g,{{-.42f,s*.325f,.76f},{-.38f,s*.285f,.77f},{-.24f,s*.280f,.77f},{-.20f,s*.315f,.76f}},.010f,Alloy,6,3);
    }
    // Stern: charging port in a lit ring, the outlets that cool the motor and a towing eye.
    g.text({Tail-.012f,0,.335f},{0,1,0},Up,"SELKIE",.070f,Mat{0xc9ced2,.35f},.80f);
    g.tube({Tail+.01f,0,.205f},{Tail-.016f,0,.205f},.050f,Carbon,18);
    g.torus({Tail-.016f,0,.205f},{1,0,0},.043f,.005f,Cyan,20,5);
    g.tube({Tail-.016f,0,.205f},{Tail-.024f,0,.205f},.020f,Alloy,10);
    half.tube({Tail+.01f,.15f,.205f},{Tail-.014f,.15f,.205f},.028f,Alloy,12);
    half.tube({Tail-.014f,.15f,.205f},{Tail-.022f,.15f,.205f},.019f,Dark,10);
    g.torus({4.40f,0,.02f},{0,1,0},.026f,.008f,Alloy,12,6);
    // Tread along the spine ahead of the screen, a hatch with its two locks, seams and screws.
    for (int i=0;i<9;++i) plate(half,Dark,1,2,[&](float u,float v) {
        const float x=1.16f+.150f*float(i)+.10f*u-.05f*v,y=.36f*shoulderY(x)*v;
        return V3{x,y,deck(x,y)+.006f};
    },Up);
    for (float x:{-2.02f,-2.92f}) bar(half,[&](float t) {const float y=lerp(.17f,.96f*shoulderY(x),t); return V3{x,y,deck(x,y)+.001f};},5,.004f,.004f,Dark,4);
    for (float x:{-2.15f,-2.78f}) half.tube({x,.30f,deck(x,.30f)-.004f},{x,.30f,deck(x,.30f)+.007f},.022f,Alloy,10);
    for (float x:{1.05f,2.55f}) for (float w:{.55f,.72f,.89f}) for (float d:{-.045f,.045f}) {
        const float y=w*shoulderY(x),at=x+.10f*w+d;
        half.tube({at,y,deck(at,y)-.003f},{at,y,deck(at,y)+.005f},.008f,Alloy,6);
    }
    // Belly: two rails, the window of the sonar and drains, for whoever sees her fly.
    const auto floor=[](float x,float v) {return lerp(keel(x),chine(x),v);};
    bar(half,[&](float t) {return floor(lerp(Tail+.03f,3.7f,t),.55f)-Up*.003f;},20,.014f,.004f,paint,4);
    cushion(g,{-.45f,0,-.225f},{.42f,.15f,.036f},.014f,Carbon,1);
    g.tube({-.38f,0,-.24f},{-.38f,0,-.249f},.042f,glass(0x103040,.5f),14);
    g.torus({-.38f,0,-.248f},Up,.044f,.004f,Cyan,18,4);
    for (float x:{.35f,-3.3f}) half.tube({x,.10f,floor(x,.3f).z+.02f},{x,.10f,floor(x,.3f).z-.012f},.018f,Alloy,8);
    cleat(g,{3.55f,0,deck(3.55f,0)+.002f},0,.13f,detail);
    for (int i=0;i<5;++i) half.box({-3.25f-.11f*float(i),.20f,deck(-3.25f-.11f*float(i),.20f)+.002f},{.045f,.13f,.012f},Dark);
    for (float x:{1.05f,2.55f}) bar(half,[&](float t) {const float y=.98f*shoulderY(x)*t; return V3{x+.10f*t,y,deck(x+.10f*t,y)+.001f};},8,.004f,.004f,Dark,4);
}

} // namespace

void selkie(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh mesh;
    Geo half{mesh};
    hull(half,paint,detail);
    cockpit(out,half,g,paint,detail);
    fittings(half,g,paint,detail);
    mirrorBody(g,mesh);
    foils(out,g,paint,detail);
}

} // namespace night

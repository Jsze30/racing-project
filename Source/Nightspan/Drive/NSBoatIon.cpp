#include "NSBoatyard.h"

namespace night {
namespace {
using namespace yard;

constexpr Mat Skin{0x171a20,.26f,.36f,0,Surface::Paint}, Hide{0x2a2733,.6f}, Violet=lit(0x7a5cff,3.4f), Blue=lit(0x4f8dff,2.6f), Pale=lit(0xc9c2ff,2.6f),
              Copper=steel(0xc07a4a,.26f), Alloy=steel(0xaeb6bf,.28f);
constexpr float Tail=-4.35f, Tip=5.40f, Aft=-1.55f, Front=1.38f, Floor=.20f;
constexpr V3 Ring{-3.45f,1.44f,.86f};
constexpr float Bore=.60f;

// A flat arrowhead that floats a hand above the water. The rim is a blade all round.
float beam(float x) {return section(x,{{Tail,.40f},{-3.4f,.50f},{-2.2f,.66f},{-1.0f,1.02f},{.2f,1.14f},{1.8f,.98f},{3.6f,.52f},{4.8f,.17f},{Tip,0}});}
float rim(float x) {return section(x,{{Tail,.46f},{-1,.40f},{2,.37f},{Tip,.30f}});}
float belly(float x) {return section(x,{{Tail,.20f},{-3,.09f},{1.5f,.07f},{3.8f,.12f},{Tip,.30f}});}
float ridge(float x) {return section(x,{{Tail,.60f},{-3,.84f},{Aft,.92f},{0,.86f},{Front,.76f},{2.6f,.60f},{4.2f,.44f},{Tip,.30f}});}
float deck(float x,float y) {
    const float w=sat(std::abs(y)/std::max(.01f,beam(x)));
    const float fall=w<.52f ? .30f*std::pow(w/.52f,2.4f) : lerp(.30f,1.f,(w-.52f)/.48f); // Round on top, then a flat facet to the edge.
    return lerp(ridge(x),rim(x),fall);
}
float well(float u) {return lerp(Aft,Front,.5f-.5f*std::cos(Pi*u));} // Along the cockpit, closer together at its round ends.
float opening(float x) {
    const float m=(x-.5f*(Aft+Front))/(.5f*(Front-Aft));
    return .44f*std::pow(std::max(0.f,1-m*m*m*m),.5f);
}

void hull(Geo g,Mat paint,int detail) {
    const auto lay=[&](float a,float b,int k,bool open) {
        const auto at=[&](float x,float w) {
            const float low=open ? opening(x) : 0.f;
            const float y=w<.5f ? lerp(low,std::max(low,.52f*beam(x)),2*w) : lerp(std::max(low,.52f*beam(x)),beam(x),2*w-1);
            return V3{x,y,deck(x,y)};
        };
        plate(g,paint,k,steps(detail,6,2),[&](float u,float v) {return at(open ? well(u) : lerp(a,b,u),.5f*v);},Up);
        plate(g,paint,k,1,[&](float u,float v) {return at(open ? well(u) : lerp(a,b,u),lerp(.5f,.70f,v));},Up);
        plate(g,Skin,k,steps(detail,2),[&](float u,float v) {return at(open ? well(u) : lerp(a,b,u),lerp(.70f,1.f,v));},Up);
    };
    lay(Tail,Aft,steps(detail,16,2),false);
    lay(Aft,Front,steps(detail,20,4),true);
    lay(Front,Tip,steps(detail,20,3),false);
    const int n=steps(detail,44,6);
    // Below: a dark hollow with the lift field behind slats.
    plate(g,Skin,n,steps(detail,4),[&](float u,float v) {const float x=lerp(Tail,Tip,u); return V3{x,beam(x)*v,lerp(belly(x),rim(x),std::pow(v,2.2f))};},{0,.2f,-1});
    plate(g,Skin,steps(detail,4),2,[&](float u,float v) {const float y=beam(Tail)*u; return V3{Tail,y,lerp(lerp(belly(Tail),rim(Tail),std::pow(u,2.2f)),deck(Tail,y),v)};},{-1,0,0});
    for (int i=0;i<(detail==0 ? 5 : detail==1 ? 3 : 1);++i) {
        const float a=-3.2f+1.25f*float(i)*(detail==1 ? 2.f : 1.f),length=detail>1 ? 5.4f : 1.0f;
        plate(g,Violet,detail>1 ? 3 : 4,1,[&](float u,float v) {const float x=lerp(a,a+length,u),y=beam(x)*lerp(.18f,.42f,v); return V3{x,y,lerp(belly(x),rim(x),std::pow(y/beam(x),2.2f))-(detail>1 ? .03f : .012f)};},-Up);
    }
    const int sides=detail==0 ? 4 : 3;
    bar(g,[&](float t) {const float x=lerp(-3.1f,Tip-.02f,t); return V3{x,beam(x)+.004f,rim(x)};},n,detail>1 ? .020f : .012f,.008f,Blue,sides);
    if (detail) return;
    for (float x:{-2.55f,2.05f,3.3f}) bar(g,[&](float t) {const float y=beam(x)*.97f*t,s=x-.22f*t; return V3{s,std::min(y,beam(s)*.985f),deck(s,std::min(y,beam(s)*.985f))+.001f};},12,.004f,.004f,Dark,4);
}

// One drive: a duct with a copper emitter behind a grille, and a comb of blades that the charge leaves from.
void drive(Watercraft& out,Geo g,Mat paint,int detail) {
    const int around=detail==0 ? 36 : detail==1 ? 18 : 8;
    Geo r=g.local(Ring);
    const auto turn=[](float u,float radius,float x) {const V2 d=dir(Tau*u); return V3{x,d.x*radius,d.y*radius};};
    // Profile of the duct, once round from the inner mouth over the lip to the outside and the trailing edge.
    const auto skin=[&](Mat m,int k,const auto& line,V3 out) {
        plate(r,m,around,k,[&](float u,float v) {const V2 p=line(v); return turn(u,p.y,p.x);},out); // At U one half the ring lies at -Y.
    };
    skin(paint,steps(detail,8,2),[](float v) {const float a=lerp(Pi,.28f*Pi,v); return V2{.34f+.14f*std::sin(a),.70f+.10f*std::cos(a)};},{1,0,0});
    skin(paint,steps(detail,5,1),[](float v) {return V2{lerp(.448f,-.30f,v),lerp(.764f,.735f,v)+.030f*std::sin(Pi*v)};},{0,-1,0});
    skin(Skin,steps(detail,2),[](float v) {return V2{lerp(-.30f,-.55f,v),lerp(.735f,.655f,v)};},{0,-1,0});
    skin(Dark,1,[](float v) {return V2{-.55f,lerp(.655f,.625f,v)};},{-1,0,0});
    skin(Skin,steps(detail,2),[](float v) {return V2{lerp(.34f,-.55f,v),lerp(Bore,.625f,v)};},{0,1,0});
    if (detail>1) {
        r.tube({-.46f,0,0},{-.44f,0,0},.61f,lit(0x5a46ff,1.1f),7);
        r.tube({.10f,0,0},{.12f,0,0},.59f,Mat{0x2b2160,.5f,0,.9f},7);
        return;
    }
    // Rings of light in and on the duct.
    const int thick=detail ? 3 : 5;
    r.torus({.02f,0,0},{1,0,0},Bore-.012f,.030f,Copper,around,thick);
    r.torus({-.16f,0,0},{1,0,0},Bore-.004f,.024f,Violet,around,thick);
    r.torus({-.40f,0,0},{1,0,0},Bore+.008f,.018f,Blue,around,thick);
    r.torus({-.555f,0,0},{1,0,0},.640f,.014f,Violet,around,detail ? 3 : 4);
    r.torus({.18f,0,0},{1,0,0},.784f,.011f,Blue,around,detail ? 3 : 4);
    // Grille over the mouth.
    const int spokes=detail ? 6 : 12;
    for (int i=0;i<spokes;++i) {
        const float u=(float(i)+.5f)/float(spokes);
        r.beam(turn(u,.10f,.40f),turn(u,.625f,.355f),.016f,.030f,Skin);
    }
    for (float q:{.24f,.38f,.51f}) if (!detail || q==.38f) r.torus({.385f,0,0},{1,0,0},q,.009f,Alloy,detail ? 14 : 22,detail ? 3 : 4);
    // The hub, drawn out aft into a needle.
    sweep(r,{{{.52f,0,0},.012f,.012f},{{.44f,0,0},.085f,.085f},{{.20f,0,0},.135f,.135f},{{-.15f,0,0},.115f,.115f},{{-.62f,0,0},.010f,.010f}},Skin,detail ? 7 : 16,detail ? 1 : 3);
    r.torus({.06f,0,0},{1,0,0},.128f,.014f,Violet,detail ? 9 : 18,thick);
    // Discharge blades: each a thin fin with a bright edge that points where the charge goes.
    const int blades=detail ? 8 : 20;
    for (int i=0;i<blades;++i) {
        const float u=(float(i)+.5f)/float(blades);
        const V3 a=turn(u,.60f,-.34f),b=turn(u,.40f,-.30f),c=turn(u,.52f,-.68f),n=unit(cross(b-a,c-a))*.006f;
        r.tri(a+n,b+n,c+n,Copper);
        r.tri(a-n,c-n,b-n,Copper);
        if (!detail) r.beam(b,c,.010f,.010f,Pale);
    }
    // Vanes of light that whirl in the bore.
    partners(out,Watercraft::Moves::Fan,Ring+V3{-.07f,0,0},[&](Geo f) {
        const int count=detail ? 3 : 5,k=detail ? 2 : 5;
        for (int i=0;i<count;++i) for (float s:{-1.f,1.f}) plate(f,i%2 ? Blue : Violet,k,1,[&](float u,float v) {
            const float q=lerp(.15f,.555f,u),w=Tau*float(i)/float(count)+1.1f*u+(v-.5f)*.16f*(1.2f-u);
            const V2 d=dir(w);
            return V3{(v-.5f)*.07f+s*.003f,d.x*q,d.y*q};
        },{s,0,0});
    });
}

void pylons(Geo g,Mat paint,int detail) {
    // The duct hangs between an upper and a lower blade.
    blade(g,{{{-2.72f,.40f,.72f},1.10f,.10f,{0,-.25f,1}},{{-2.98f,.74f,1.02f},.78f,.07f,{0,-.6f,1}},{{-3.12f,.98f,1.40f},.55f,.05f,{0,-.8f,.7f}}},paint,detail,detail ? 1 : 3);
    blade(g,{{{-2.60f,.42f,.42f},1.25f,.11f,{0,.05f,1}},{{-2.98f,.86f,.40f},.88f,.07f,{0,.4f,1}}},Skin,detail,2);
    if (detail<2) bar(g,[](float t) {return lerp(V3{-2.72f,.42f,.74f},V3{-3.13f,.985f,1.405f},t)+V3{.012f,-.07f*std::sin(Pi*t),.02f*std::sin(Pi*t)};},steps(detail,8),.010f,.010f,Violet,detail ? 3 : 4);
}

void cockpit(Watercraft& out,Geo half,Geo g,Mat paint,int detail) {
    const int n=steps(detail,20,4);
    plate(half,Hide,n,1,[](float u,float v) {const float x=well(u),y=opening(x); return V3{x,y,lerp(deck(x,y),Floor-.005f,v)};},{0,-1,0});
    plate(half,Dark,n,1,[](float u,float v) {const float x=well(u); return V3{x,opening(x)*v,Floor};},Up);
    if (detail<2) {
        bar(half,[](float t) {const float x=well(t),y=opening(x); return V3{x,y,deck(x,y)+.012f};},n,.026f,.026f,Hide,detail ? 4 : 7);
        bar(half,[](float t) {const float x=lerp(Aft+.12f,Front-.15f,t),y=opening(x)-.006f; return V3{x,y,deck(x,y)-.075f};},n,.007f,.007f,Violet,detail ? 3 : 5);
    }
    const Mat accent{0x7a5cff,.5f,0,.2f};
    bucket(g.local({.24f,0,.42f}),Carbon,Hide,accent,detail);
    bucket(g.local({-.88f,0,.46f}),Carbon,Hide,accent,detail);
    if (detail<2) for (float x:{.22f,-.90f}) g.box({x,0,.27f},{.36f,.34f,.16f},Dark);
    helmsman(out,{.24f,0,.42f},0x1d1c26,0xe9ecf2,detail);
    // Fairing behind the rear seat, with cooling slots over the capacitors.
    const auto hump=[](float u,float a) {
        const float x=lerp(-4.0f,-1.42f,u),w=section(x,{{-4.0f,.06f},{-2.7f,.24f},{-1.42f,.31f}}),h=section(x,{{-4.0f,.0f},{-2.8f,.17f},{-1.9f,.36f},{-1.42f,.36f}});
        const float y=-w*std::cos(a);
        return V3{x,y,deck(x,w*.7f)-.03f+h*std::pow(std::max(0.f,std::sin(a)),.6f)};
    };
    const int round=steps(detail,12,3);
    plate(g,paint,steps(detail,12,3),round,[&](float u,float v) {return hump(u,Pi*v);},Up);
    plate(g,Hide,1,round,[&](float u,float v) {return lerp(V3{-1.42f,0,.92f},hump(1,Pi*v),u);},{1,0,0});
    if (detail<2) for (int i=0;i<(detail ? 3 : 6);++i) {
        const float u=.30f+.075f*float(i)*(detail ? 2.f : 1.f);
        bar(g,[&](float t) {return hump(u,lerp(.22f*Pi,.78f*Pi,t))+Up*.002f;},steps(detail,10),.012f,.012f,i%2 ? Dark : Violet,detail ? 3 : 5);
    }
    // Low screen that sweeps back along the coaming.
    const auto foot=[](float t) {const float a=t*Pi/2,x=.42f+1.12f*std::cos(a),y=.53f*std::pow(std::max(0.f,std::sin(a)),.8f); return V3{x,y,deck(x,y)-.004f};};
    const auto brow=[&](float t) {const V3 p=foot(t); return V3{p.x-.50f*std::cos(t*Pi/2)-.06f,p.y*.88f,lerp(1.22f,p.z+.05f,std::pow(t,2.f))};};
    const int m=steps(detail,14,2);
    Mat pane=clear(84);
    pane.color=0x1a1438;
    plate(half,pane,m,steps(detail,4),[&](float u,float v) {return lerp(foot(u),brow(u),v);},{1,.5f,.4f});
    bar(half,brow,m,detail>1 ? .016f : .009f,.009f,Skin,detail ? 3 : 6);
    if (detail<2) bar(half,foot,m,.011f,.011f,Skin,detail ? 3 : 6);
    if (detail>1) return;
    // Dash with one broad display, a half wheel on a stalk.
    cushion(g,{1.10f,0,.74f},{.24f,.72f,.16f},.05f,Skin,detail ? 0 : 1);
    plotter(g.local({.962f,0,.79f},Pi,.42f),{.50f,.13f},2,detail);
    const V3 hub{.76f,0,.76f};
    g.tube(hub,{1.02f,0,.72f},.022f,Alloy,detail ? 4 : 8);
    Mesh yoke;
    Geo y{yoke};
    for (float s:{-1.f,1.f}) {
        pipe(y,{{0,s*.03f,-.03f},{0,s*.13f,-.07f},{0,s*.195f,-.03f},{0,s*.19f,.07f}},.016f,Black,detail ? 4 : 8,detail ? 1 : 3);
        if (!detail) y.box({-.018f,s*.193f,.05f},{.008f,.02f,.02f},Violet);
    }
    cushion(y,{0,0,-.02f},{.05f,.15f,.09f},.018f,Carbon,detail ? 0 : 1);
    out.parts.push_back({Watercraft::Moves::Wheel,hub,std::move(yoke)});
}

void fittings(Geo half,Geo g,Mat paint,int detail) {
    // Headlight blade in the nose and small forewings with lit tips.
    if (detail<2) {
        blade(half,{{{4.05f,.26f,.36f},.62f,.045f,Up},{{3.62f,.98f,.30f},.34f,.026f,{0,.1f,1}}},Skin,detail,2);
        half.beam({3.61f,.985f,.30f},{3.30f,.985f,.30f},.016f,.040f,Blue);
        band(half,lit(0xf0f4ff,3.f),steps(detail,6),[](float t) {const float x=lerp(4.55f,5.18f,t); return V3{x,beam(x)*.86f,deck(x,beam(x)*.86f)+.010f};},[](float t) {const float x=lerp(4.55f,5.18f,t); return V3{x,beam(x)*.62f,deck(x,beam(x)*.62f)+.010f};},Up);
    }
    g.box({Tail-.010f,0,.46f},{.022f,.56f,.022f},lit(0xff3424,2.6f));
    if (detail) return;
    for (float s:{-1.f,1.f}) {
        const auto top=[&](float x,float y) {return V3{x,s*y,deck(x,y)};};
        const V3 read=unit(top(2.62f+.2f*s,.52f)-top(2.62f-.2f*s,.52f)),up=unit(top(2.62f,.42f)-top(2.62f,.62f));
        g.text(top(2.62f,.52f)+Up*.022f,read,up,"ION 9",.17f,ink(paint));
        cleat(g,{4.35f,s*.10f,deck(4.35f,.10f)+.002f},.2f*s,.12f,detail);
        V3 q{3.95f,s*(beam(3.95f)-.02f),rim(3.95f)+.035f};
        sideLight(g,q,.34f*s,s<0 ? 0xff3424 : 0x3cf08c,detail);
    }
    // Treads beside the cockpit, the socket she is charged at, the eye she is towed by and bolts around the ducts.
    for (int i=0;i<5;++i) {
        const float x=-.95f+.26f*float(i);
        plate(half,Mat{0x3a3d46,.9f},1,2,[&](float u,float v) {const float a=x+.18f*u,y=lerp(.56f,.70f,v); return V3{a,y,deck(a,y)+.010f};},Up);
    }
    const V3 socket{1.92f,.30f,deck(1.92f,.30f)};
    const V3 off=unit(cross(V3{2.02f,.30f,deck(2.02f,.30f)}-socket,V3{1.92f,.40f,deck(1.92f,.40f)}-socket));
    const V3 away=off.z<0 ? off*-1.f : off;
    half.tube(socket-away*.02f,socket+away*.008f,.062f,Skin,18);
    half.torus(socket+away*.008f,away,.058f,.006f,Blue,18,4);
    for (int i=0;i<3;++i) {const V2 d=dir(Tau*float(i)/3)*.026f; const V3 flat{d.x,d.y,0},pin=socket+flat-away*dot(flat,away); half.tube(pin,pin+away*.020f,.009f,Copper,6);}
    g.torus({5.16f,0,.292f},{0,1,0},.034f,.009f,Alloy,12,5);
    for (int i=0;i<10;++i) {const V2 d=dir(Tau*(float(i)+.5f)/10); half.tube(Ring+V3{-.27f,d.x*.715f,d.y*.715f},Ring+V3{-.27f,d.x*.746f,d.y*.746f},.013f,Alloy,8);}
    for (float x:{-1.7f,.8f,3.0f}) half.tube({x,.05f,belly(x)+.01f},{x,.05f,belly(x)-.020f},.020f,Alloy,8);
    // Cables from the hump to the drives.
    pipe(half,{{-2.35f,.16f,.98f},{-2.65f,.40f,1.02f},{-2.95f,.62f,1.10f},{-3.10f,.86f,1.32f}},.020f,Copper,6,3);
    pipe(half,{{-2.55f,.14f,.95f},{-2.85f,.38f,.98f},{-3.12f,.58f,1.04f},{-3.30f,.80f,1.26f}},.020f,rubber(),6,3);
}

} // namespace

void ion(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh mesh;
    Geo half{mesh};
    hull(half,paint,detail);
    pylons(half,paint,detail);
    drive(out,half,paint,detail);
    cockpit(out,half,g,paint,detail);
    fittings(half,g,paint,detail);
    mirrorBody(g,mesh);
}

} // namespace night

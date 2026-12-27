#include "NSBoatyard.h"

namespace night {
namespace {
using namespace yard;

// A mid-engined supercar that happens to float: a wedge for a nose, one seat on the middle line and two haunches that are
// the ducts of her thrusters. What burns in them shows through the mouths, the louvres and the nozzles.
constexpr Mat Coal{0x17191d,.32f,.35f}, Hide{0x22252a,.62f}, Soot{0x08090b,.85f}, Heat=lit(0xff6a1c,2.6f), Core=lit(0xffb45a,3.6f), Hot=lit(0xff4a10,1.1f);
constexpr float Tail=-4.05f, Tip=4.90f, Dash=.80f, Well=-.92f, Floor=.10f, Mouth=-1.05f, Exit=-4.42f;

float along(float u) {return 1-std::pow(1-u,1.4f);}
float beam(float x) {return section(x,{{Tail,1.22f},{-3,1.33f},{-1.4f,1.30f},{.3f,1.18f},{2.2f,1.12f},{3.4f,.90f},{4.3f,.52f},{Tip,.10f}});}
float sheer(float x) {return section(x,{{Tail,.46f},{-1.5f,.50f},{1,.53f},{3,.55f},{Tip,.47f}});}
float spine(float x) {return section(x,{{Tail,.60f},{-2.6f,.84f},{-1,1.07f},{Well,1.07f},{Dash,.90f},{1.5f,.83f},{2.8f,.70f},{4,.56f},{Tip,.47f}});}
float opening(float x) {return section(x,{{Well,.40f},{-.6f,.50f},{0,.55f},{.45f,.54f},{Dash,.47f}});}
V3 keel(float u) {const float x=lerp(Tail,4.40f,along(u)); return {x,0,section(x,{{Tail,-.24f},{-1,-.36f},{1.6f,-.31f},{3.2f,-.08f},{4.40f,.30f}})};}
V3 chine(float u) {
    const float x=lerp(Tail,4.50f,along(u));
    return {x,section(x,{{Tail,1.02f},{-1,1.06f},{1,.94f},{2.6f,.60f},{3.8f,.22f},{4.50f,.02f}}),section(x,{{Tail,-.09f},{-1,-.08f},{1.2f,.0f},{2.8f,.14f},{4.50f,.32f}})};
}
V3 edge(float u) {const float x=lerp(Tail,Tip,along(u)); return {x,beam(x),sheer(x)};}
// Where the dark lower side meets the painted one. It stands out like the sill of a car.
V3 sill(float u) {
    const V3 a=chine(u),b=edge(u);
    return {lerp(a.x,b.x,.62f),lerp(a.y,b.y,.62f)+section(a.x,{{Tail,.02f},{1,.06f},{3.4f,.09f},{4.5f,.01f}}),lerp(a.z,b.z,.54f)};
}
float deck(float x,float y) {
    const float w=sat(y/beam(x)),low=sheer(x);
    // A body along the middle, a hollow beside it and a wing over the shoulder ahead of the cockpit.
    const float wing=section(x,{{-1.2f,0},{.2f,.07f},{2,.17f},{3.1f,.13f},{4.2f,.02f},{Tip,0}});
    return low+(spine(x)-low)*(1-smooth(.16f,.66f,w))+wing*smooth(.42f,.72f,w)*(1-smooth(.80f,1,w));
}
V3 on(float x,float y,float up=.010f) {return {x,y,deck(x,y)+up};}

// The starboard duct. A turns once around it, from the inner side over the top, and its mouth leans forward.
V3 duct(float u,float a,float share) {
    const float x=lerp(Mouth,Exit,u);
    const float w=section(x,{{Exit,.41f},{-3.1f,.50f},{-2,.47f},{Mouth,.37f}}),h=section(x,{{Exit,.41f},{-3.1f,.47f},{-2,.44f},{Mouth,.33f}});
    const float power=lerp(.55f,1.f,smooth(.15f,.85f,u));
    const auto soft=[&](float v) {return std::copysign(std::pow(std::abs(v),power),v);};
    const float c=-soft(std::cos(Tau*a)),s=soft(std::sin(Tau*a));
    return {x+(.42f*s*h*share+.10f*c)*(1-smooth(0,.35f,u)),section(x,{{Exit,.85f},{-3.1f,.94f},{Mouth,1.01f}})+w*c*share,
            section(x,{{Exit,.32f},{-3.1f,.46f},{Mouth,.57f}})+h*s*share};
}

void hullShell(Geo g,Mat paint,int detail) {
    const int n=steps(detail,40,5);
    band(g,Coal,n,[](float u) {return keel(u);},[](float u) {return chine(u);},{0,.3f,-1},steps(detail,3));
    plate(g,Coal,n,steps(detail,4),[](float u,float v) {V3 p=lerp(chine(u),sill(u),v); p.y-=.10f*v*(1-v); return p;},{0,1,0});
    plate(g,paint,n,steps(detail,5),[](float u,float v) {V3 p=lerp(sill(u),edge(u),v); p.y-=.16f*v*(1-v)*smooth(0,.25f,1-u); return p;},{0,1,0});
    // The blunt end of the nose and the stern.
    g.quad(chine(1),V3{chine(1).x,0,chine(1).z},V3{sill(1).x,0,sill(1).z},sill(1),Coal);
    g.tri(keel(1),{chine(1).x,0,chine(1).z},chine(1),Coal);
    g.quad(sill(1),V3{sill(1).x,0,sill(1).z},V3{edge(1).x,0,edge(1).z},edge(1),paint);
    const V3 k=keel(0),c=chine(0),s=sill(0),e=edge(0);
    plate(g,Coal,2,1,[&](float u,float v) {const V3 p=u<.5f ? lerp(k,c,2*u) : lerp(c,s,2*u-1); return V3{Tail,p.y,lerp(p.z,s.z,v)};},{-1,0,0});
    plate(g,Coal,steps(detail,8,2),1,[&](float u,float v) {const float y=e.y*u; return V3{Tail,y,lerp(s.z,deck(Tail,y),v)};},{-1,0,0});
    if (detail>1) return;
    // A blade of light under the crease, spray rails and a skeg.
    bar(g,[](float t) {return sill(lerp(.04f,.93f,t))+V3{0,.006f,-.004f};},steps(detail,30),.010f,.008f,Heat,detail ? 3 : 5);
    for (float t:{.40f,.72f}) bar(g,[&](float s0) {const float u=lerp(.02f,.86f,s0); return lerp(keel(u),chine(u),t)+V3{0,0,-.006f};},steps(detail,20),.022f,.008f,Coal,detail ? 3 : 5);
    blade(g,{{{-3.0f,.42f,-.22f},.75f,.035f,{0,1,0}},{{-3.35f,.42f,-.40f},.34f,.018f,{0,1,0}}},Coal,detail);
    // The splitter under the nose stands clear of it on two stays.
    const auto lip=[](float u,float in) {const float x=lerp(3.15f,4.86f,u); return V3{x-in*.25f,std::max(0.f,beam(x)*1.03f-in),.235f+.05f*u*u};};
    plate(g,Coal,steps(detail,12,3),1,[&](float u,float v) {return lip(u,.24f*v);},Up);
    plate(g,Coal,steps(detail,12,3),1,[&](float u,float v) {return lip(u,.24f*v)-Up*(.022f);},-Up);
    plate(g,paint,steps(detail,12,3),1,[&](float u,float v) {return lip(u,0)-Up*(.022f*v);},{.3f,1,0});
    plate(g,paint,1,1,[&](float u,float v) {V3 p=lip(1,0); p.y*=u; p.z-=.022f*v; return p;},{1,0,0});
    for (float u:{.12f,.52f}) {const V3 p=lip(u,.16f); g.beam(p,{p.x-.05f,p.y-.05f,p.z+.13f},.05f,.012f,Coal);}
}

void decks(Geo g,Mat paint,int detail) {
    const auto lay=[&](float a,float b,bool open,int nu,int nv) {
        plate(g,paint,nu,nv,[&](float u,float v) {
            const float x=a>0 ? lerp(a,b,along(u)) : lerp(a,b,u),y=lerp(open ? opening(x) : 0.f,beam(x),v);
            return V3{x,y,deck(x,y)};
        },Up);
    };
    lay(Dash,Tip,false,steps(detail,28,5),steps(detail,18,3));
    lay(Well,Dash,true,steps(detail,12,2),steps(detail,11,3));
    lay(Tail,Well,false,steps(detail,16,2),steps(detail,16,3));
    const float up=detail>1 ? .040f : .010f;
    // Dark glass around the cockpit and a dark spear down to the nose.
    plate(g,Coal,steps(detail,22,4),steps(detail,3),[&](float u,float v) {const float x=lerp(Dash+.02f,4.62f,u); return on(x,v*lerp(.26f,.05f,u),up);},Up);
    plate(g,Coal,steps(detail,14,3),steps(detail,2),[&](float u,float v) {const float x=lerp(Well,Dash,u); return on(x,opening(x)+.13f*v,up);},Up);
    if (detail>1) return;
    const auto strip=[&](Mat m,int n,V2 a,V2 b,float wide,float lift) { // Between two places on the deck.
        const V2 side=unit(right(b-a))*(.5f*wide);
        plate(g,m,n,1,[&](float u,float v) {const V2 p=lerp(a,b,u)+side*(2*v-1); return on(p.x,std::max(0.f,p.y),lift);},Up);
    };
    // Eyes: a dark socket on each wing with two blades of light in it.
    strip(Coal,detail ? 3 : 16,{3.42f,.74f},{4.36f,.36f},.17f,.026f);
    strip(lit(0xfff1dc,4),detail ? 3 : 14,{3.50f,.765f},{4.26f,.455f},.030f,.042f);
    if (!detail) {
        strip(lit(0xfff1dc,2.2f),12,{3.62f,.655f},{4.14f,.44f},.018f,.042f);
        // Shut lines of the lid over the bow and of the engine cover.
        strip(Soot,14,{1.35f,.30f},{3.30f,.24f},.010f,.011f);
        strip(Soot,8,{1.35f,.30f},{1.10f,.98f},.010f,.011f);
        strip(Soot,14,{1.10f,.98f},{3.25f,.72f},.010f,.011f);
        // Gills over the shoulders let the air out again.
        for (int i=0;i<5;++i) {
            const float x=1.52f+.17f*float(i);
            strip(Soot,6,{x,.70f},{x-.10f,.94f},.075f,.020f);
            strip(Coal,6,{x+.045f,.70f},{x-.055f,.94f},.05f,.040f);
        }
        cushion(g,on(2.62f,.11f,.018f),{.09f,.04f,.02f},.008f,steel(0xcfd4d8,.2f),1);
    }
    // The engine shows between the slats behind the seat.
    const int slats=detail ? 5 : 11;
    strip(Hot,detail ? 4 : 12,{-1.35f,.13f},{-3.55f,.09f},.26f,.012f);
    for (int i=0;i<slats;++i) {
        const float s=(float(i)+.5f)/float(slats),x=lerp(-1.38f,-3.50f,s),w=lerp(.31f,.25f,s);
        plate(g,Hide,1,steps(detail,3),[&](float u,float v) {return on(x-.02f+(u-.5f)*(detail ? .34f : .15f),w*v,.026f+.030f*u);},Up);
    }
    // Trim along the haunches where they grow out of the deck.
    strip(Coal,detail ? 4 : 12,{-1.25f,.40f},{-3.9f,.36f},.05f,.013f);
}

void thruster(Watercraft& out,Geo g,Mat paint,int detail) {
    const int around=detail==0 ? 32 : detail==1 ? 14 : 6,n=steps(detail,16,2);
    plate(g,paint,n,around,[](float u,float v) {return duct(u*.80f,v,1);},{0,1,0});
    plate(g,Coal,steps(detail,5),around,[](float u,float v) {return duct(lerp(.80f,1.f,u),v,1);},{0,1,0});
    if (detail>1) { // From afar the mouth is dark and the fire stands in the nozzle.
        plate(g,Soot,around,1,[](float a,float v) {const V3 p=duct(0,a,1),q=duct(0,a+.5f,1); return lerp(p,(p+q)*.5f,v);},{1,0,0});
        plate(g,Heat,around,1,[](float a,float v) {const V3 p=duct(1,a,1),q=duct(1,a+.5f,1); return lerp(p,(p+q)*.5f,v);},{-1,0,0});
    } else {
        // Lips fore and aft, then the walls inside.
        plate(g,Coal,around,steps(detail,3),[](float a,float v) {return duct(0,a,lerp(1.f,.84f,v))+V3{.05f*std::sin(Pi*v),0,0};},{1,0,0});
        plate(g,Bronze,around,1,[](float a,float v) {return duct(1,a,lerp(1.f,.88f,v));},{-1,0,0});
        plate(g,Coal,steps(detail,4),around,[](float u,float v) {return duct(.24f*u,v,.84f);},{0,-1,0});
        plate(g,Hot,around,1,[](float a,float v) {const V3 p=duct(.24f,a,.84f),q=duct(.24f,a+.5f,.84f); return lerp(p,(p+q)*.5f,v);},{1,0,0});
        plate(g,steel(0x7a5038,.35f),steps(detail,4),around,[](float u,float v) {return duct(lerp(.90f,1.f,u),v,.88f);},{0,-1,0});
        plate(g,Heat,around,1,[](float a,float v) {const V3 p=duct(.90f,a,.88f),q=duct(.90f,a+.5f,.88f); return lerp(p,(p+q)*.5f,v);},{-1,0,0});
        bar(g,[](float t) {return duct(.10f,t,.825f);},around,.014f,.014f,Heat,detail ? 3 : 6);
        bar(g,[](float t) {return duct(.985f,t,.875f);},around,.013f,.013f,Core,detail ? 3 : 6);
        // Guide vanes across the mouth, their edges aglow.
        for (int i=0;i<(detail ? 2 : 4);++i) {
            const float s=lerp(-.62f,.62f,(float(i)+.5f)/(detail ? 2.f : 4.f)),a=std::asin(s)/Tau;
            const V3 p=duct(.05f,a,.80f),q=duct(.05f,.5f-a,.80f);
            g.beam(p-V3{.10f,0,0},q-V3{.10f,0,0},.20f,.012f,Coal);
            g.beam(p+V3{.004f,0,0},q+V3{.004f,0,0},.014f,.016f,Heat);
        }
        bar(g,[](float t) {return duct(lerp(.06f,.80f,t),.36f,1.004f);},n,.010f,.010f,Coal,detail ? 3 : 5);
    }
    if (!detail) {
        // Turning lamp in the shoulder, and a sill of slats low on the haunch.
        for (int i=0;i<6;++i) {
            const float u=.34f+.055f*float(i);
            const V3 a=duct(u,.60f,1.012f),b=duct(u+.03f,.50f,1.012f);
            g.beam(a,b,.05f,.012f,Soot);
        }
    }
    const V3 hub{-4.19f,section(-4.19f,{{Exit,.85f},{-3.1f,.94f}}),section(-4.19f,{{Exit,.32f},{-3.1f,.46f}})};
    partners(out,Watercraft::Moves::Fan,hub,[&](Geo f) {
        f.ellipsoid({-.02f,0,0},{.10f,.08f,.08f},Coal,detail ? 6 : 14,detail ? 3 : 6);
        propeller(f,detail==2 ? 4 : 7,.355f,.27f,.75f,Brushed,detail ? 2 : 1);
    });
    partners(out,Watercraft::Moves::Rudder,{-4.31f,.85f,.32f},[&](Geo f) {
        for (float y:{-.15f,.15f}) blade(f,{{{.03f,y,-.31f},.19f,.026f,{0,1,0}},{{.03f,y,.31f},.19f,.026f,{0,1,0}}},Coal,std::max(1,detail));
        if (detail<2) f.beam({-.02f,-.17f,0},{-.02f,.17f,0},.05f,.02f,Coal);
    });
}

V3 foot(float t) {
    const float a=.5f*Pi*t,x=-.25f+1.62f*std::pow(std::max(0.f,std::cos(a)),.80f),y=.66f*std::pow(std::sin(a),.85f);
    return on(x,y,.014f);
}
V3 brow(float t) {
    const V3 p=foot(t);
    return {p.x-.62f*std::cos(.5f*Pi*t)-.03f,p.y*lerp(.86f,.97f,t),lerp(1.185f,p.z+.05f,std::pow(t,2.4f))};
}

void cockpit(Watercraft& out,Geo half,Geo g,Mat paint,int detail) {
    const int n=steps(detail,16,4);
    plate(half,Hide,n,1,[](float u,float v) {const float x=lerp(Well,Dash,u),y=opening(x); return V3{x,y,lerp(deck(x,y),Floor-.01f,v)};},{0,-1,0});
    plate(half,Soot,n,1,[](float u,float v) {const float x=lerp(Well,Dash,u); return V3{x,opening(x)*v,Floor};},Up);
    for (float x:{Well,Dash}) plate(half,Hide,1,1,[&](float u,float v) {const float y=opening(x)*u; return V3{x,y,lerp(Floor,deck(x,y),v)};},{x<0 ? 1.f : -1.f,0,0});
    Mat pane=clear(70);
    pane.color=0x24120a;
    plate(half,pane,steps(detail,20,4),steps(detail,4),[](float u,float v) {V3 p=lerp(foot(u),brow(u),v); p.x+=.05f*std::sin(Pi*v)*(1-u); return p;},{1,.5f,.3f});
    bar(half,brow,n,detail>1 ? .018f : .011f,detail>1 ? .018f : .011f,Coal,detail==0 ? 8 : 4);
    // Behind the head a fairing runs out into the fin.
    const float back=Well-.02f;
    sweep(g,{{{back+.045f,0,1.10f},.21f,.24f},{{back-.35f,0,1.10f},.19f,.23f},{{back-1.1f,0,1.00f},.10f,.16f},{{back-1.9f,0,.86f},.03f,.06f}},paint,detail==0 ? 18 : detail==1 ? 8 : 6,detail ? 1 : 4,.15f);
    cushion(g,{back+.075f,0,1.17f},{.09f,.27f,.20f},.035f,Hide,detail ? 0 : 1);
    const auto fin=[](float u,float v) {
        const float x=lerp(lerp(-1.55f,-3.45f,u),lerp(-2.70f,-3.60f,u),v),low=deck(lerp(-1.55f,-3.45f,u),0)-.02f;
        return V3{x,0,lerp(low,1.50f-.10f*u,v)};
    };
    cloth(g,paint,steps(detail,8,2),steps(detail,4),fin,{0,1,0},detail>1 ? .05f : .028f);
    if (detail<2) for (int k=0;k<3;++k) bar(g,[&](float t) {return k==0 ? fin(0,t) : k==1 ? fin(t,1) : fin(1,1-t);},steps(detail,8,2),.017f,.017f,k==2 ? Mat{0x17191d,.32f,.35f} : paint,detail ? 4 : 8);
    if (detail<2) bar(g,[&](float t) {return fin(1,lerp(.94f,.10f,t))-V3{.012f,0,0};},4,.010f,.010f,lit(0xff2a14,3.4f),detail ? 3 : 5);
    const V3 seat{-.33f,0,.47f};
    bucket(g.local(seat),Coal,Hide,paint,detail);
    helmsman(out,seat,0x1c1f25,paint.color,detail);
    if (detail>1) return;
    const V3 hub{.215f,0,.815f};
    Mesh wheel;
    helmWheel(Geo{wheel},{},0,.185f,Hide,detail);
    out.parts.push_back({Watercraft::Moves::Wheel,hub,std::move(wheel)});
    g.tube(hub+V3{.075f,0,-.008f},{.62f,0,.74f},.028f,Coal,detail ? 5 : 10);
    // The binnacle hangs under the deck, three screens in one frame.
    plate(half,Hide,steps(detail,6),2,[](float u,float v) {const float y=.46f*u; return V3{lerp(Dash+.01f,.56f,v),y,lerp(deck(Dash,y)-.004f,.87f-.05f*u*u,v)};},Up);
    plate(half,Coal,steps(detail,6),2,[](float u,float v) {const float y=.46f*u; return V3{.56f+.05f*v,y,lerp(.87f-.05f*u*u,.60f,v)};},{-1,0,0});
    if (detail) return;
    plotter(g.local({.545f,0,.765f},Pi,.12f),{.24f,.13f},2,0);
    for (float s:{-1.f,1.f}) {
        plotter(g.local({.535f,s*.27f,.75f},Pi+s*.22f,.12f),{.19f,.12f},s>0 ? 1 : 0,0);
        for (int i=0;i<4;++i) g.box({.558f,s*(.18f+.055f*float(i)),.645f},{.02f,.030f,.022f},i==1 ? Heat : Brushed);
        g.box({-.05f,s*.475f,.44f},{.80f,.16f,.05f},Coal); // Arm rests with the switches on them.
        bar(g,[&](float t) {const float x=lerp(-.75f,.70f,t); return V3{x,s*(opening(x)-.012f),deck(x,opening(x))-.10f};},10,.006f,.006f,Heat,4);
    }
    g.tube({.14f,.43f,.47f},{.18f,.43f,.60f},.010f,Brushed,6);
    g.ellipsoid({.18f,.43f,.61f},{.024f,.024f,.030f},Heat,8,5);
}

void trim(Geo half,Geo g,Mat paint,int detail) {
    // Tail: one bar of light from haunch to haunch over a dark mouth with fins.
    if (detail<2) {
        bar(half,[](float t) {const float y=.40f*t; return V3{Tail-.018f,y,deck(Tail,y)-.045f};},4,.016f,.016f,lit(0xff2a14,3.4f),detail ? 3 : 6);
        for (float y:{.10f,.25f,.40f}) half.box({Tail-.09f,y,.02f},{.20f,.014f,.26f},Coal);
        plate(half,Soot,1,1,[](float u,float v) {return V3{Tail-.012f,.44f*u,lerp(-.08f,.19f,v)};},{-1,0,0});
        cleat(half,on(-3.75f,.40f,0),0,.16f,detail);
        cleat(half,on(3.0f,.98f*beam(3)-.10f,.02f),-.25f,.16f,detail);
        // Mirrors on thin stalks.
        half.beam(on(.62f,.70f,-.01f),{.58f,.84f,.90f},.05f,.014f,Coal);
        cushion(half,{.56f,.90f,.92f},{.07f,.21f,.10f},.03f,paint,detail ? 0 : 1);
        if (!detail) facePanel(half.local({.518f,.90f,.92f},Pi),{},.17f,.07f,steel(0xdfe6ea,.05f));
    }
    if (detail) return;
    // The eye she is towed by, a drain, the flap of her charge socket and bolts along the foot of the fin.
    g.torus({4.44f,0,.36f},{0,1,0},.045f,.012f,Brushed,14,5);
    g.box({4.42f,0,.32f},{.10f,.05f,.05f},Coal);
    half.tube({Tail-.004f,.60f,-.02f},{Tail-.020f,.60f,-.02f},.030f,Brushed,10);
    half.tube({Tail-.018f,.60f,-.02f},{Tail-.024f,.60f,-.02f},.017f,Soot,10);
    for (int i=0;i<18;++i) {
        const V2 a=dir(Tau*float(i)/18)*.085f,b=dir(Tau*float(i+1)/18)*.085f;
        half.quad(on(2.35f+a.x,.47f+a.y,.012f),on(2.35f+1.1f*a.x,.47f+1.1f*a.y,.012f),on(2.35f+1.1f*b.x,.47f+1.1f*b.y,.012f),on(2.35f+b.x,.47f+b.y,.012f),Soot);
    }
    half.box(on(2.35f,.40f,.014f),{.05f,.018f,.014f},Brushed);
    for (float x:{-1.9f,-2.4f,-2.9f}) half.tube(on(x,.045f,.0f),on(x,.045f,.045f),.013f,Brushed,6);
    const bool pale=(paint.color>>8&255)>120;
    const Mat ink=pale ? Mat{0x1b2027,.5f} : Mat{0xf1eee6,.4f};
    g.text({Tail-.022f,0,.285f},{0,1,0},Up,"EMBER",.115f,steel(0xe2e6e9,.15f));
    for (float s:{-1.f,1.f}) {
        lettering(g,"EMBER",1.15f,.15f,ink,s,[](float x,float up) {
            float a=0,b=1;
            for (int i=0;i<20;++i) {const float m=.5f*(a+b); (lerp(sill(m),edge(m),.5f).x<x ? a : b)=m;}
            const float u=.5f*(a+b),v=clamp(.52f+up/(edge(u).z-sill(u).z),0,1);
            V3 p=lerp(sill(u),edge(u),v);
            p.y-=.16f*v*(1-v)*smooth(0,.25f,1-u);
            return p;
        });
        // Her number on the haunch, as large as on a car that races.
        lettering(g,"07",-2.72f,.32f,ink,s,[](float x,float up) {
            const float u=(x-Mouth)/(Exit-Mouth),h=section(x,{{Exit,.41f},{-3.1f,.47f},{-2,.44f},{Mouth,.33f}});
            return duct(u,.5f-std::asin(clamp((up+.10f)/h,-1,1))/Tau,1.006f);
        });
        V3 p=on(2.95f,1.0f*beam(2.95f)-.02f,.0f);
        p.y*=s;
        sideLight(g,p+V3{.02f,s*.012f,-.03f},s*.6f,s<0 ? 0xff3424 : 0x3cf08c,0);
    }
}

} // namespace

void ember(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh right;
    Geo half{right};
    hullShell(half,paint,detail);
    decks(half,paint,detail);
    thruster(out,half,paint,detail);
    cockpit(out,half,g,paint,detail);
    trim(half,g,paint,detail);
    mirrorBody(g,right);
}

} // namespace night

#include "NSBoatyard.h"

namespace night {
namespace {
using namespace yard;

constexpr Mat White{0xeceeec,.20f,.02f,0,Surface::Paint}, Graphite{0x1f2328,.24f,.36f,0,Surface::Paint},
              Alloy=steel(0xb3babf,.36f), Titanium=steel(0xa79c90,.30f), Hot=lit(0xff4a14,1.8f);
constexpr float Tail=-3.45f, Tip=5.30f, Fork=3.05f, Step=-.55f, Tub=.78f, Rim=.075f;
constexpr float Back=-.05f, Dash=1.34f, Edge=.30f;
constexpr V3 Seat{.42f,0,.44f};

// Plan of the deck: narrow behind, broad over the sponsons, two prongs in front.
float outer(float x) {return section(x,{{Tail,.96f},{-2.3f,1.06f},{-1.1f,1.50f},{-.2f,1.98f},{1.1f,2.15f},{3.0f,2.06f},{4.5f,1.76f},{Tip,1.36f}});}
float inner(float x) {return x<Fork ? 0 : section(x,{{Fork,0},{3.22f,.40f},{3.6f,.68f},{4.4f,.98f},{Tip,1.34f}});}
float deck(float x,float y) {
    const float w=sat(std::abs(y)/outer(x));
    return section(x,{{Tail,.60f},{-1,.70f},{1.5f,.76f},{3.6f,.70f},{Tip,.50f}})+.07f*(1-w*w)*smooth(Tip,3,x);
}
// The bottom of a sponson, which rides on its last hand of length, and the wall beside the tunnel.
float ride(float x) {return section(x,{{Step,-.36f},{.9f,-.31f},{2.2f,-.13f},{3.6f,.14f},{4.7f,.36f},{Tip,.47f}});}
float shoe(float x) {return section(x,{{Step,1.90f},{1.1f,2.07f},{3.0f,1.97f},{4.5f,1.68f},{Tip,1.35f}});}
float wall(float x) {return section(x,{{Step,1.22f},{2.6f,1.24f},{4,1.27f},{Tip,1.345f}});}
float belly(float x) {return section(x,{{Tail,-.08f},{-1.5f,.02f},{.8f,.20f},{2.2f,.38f},{Fork,.56f}});}
float under(float x,float y) {return deck(x,y)-Rim;}

void platform(Geo g,Mat paint,int detail) {
    const int n=steps(detail,30,7);
    // Deck in broad arrows: white middle, dark line, colour to the edge.
    struct Stripe {float to; Mat m;};
    const std::array<Stripe,4> stripes{{{.34f,White},{.40f,Graphite},{.88f,paint},{1,White}}};
    const auto lay=[&](float a,float b,int k,bool open=false) {
        float from=0;
        for (const Stripe& s:stripes) {
            const float start=from;
            from=s.to;
            if (detail>1 && s.to==.40f) {from=.34f; continue;}
            const bool centre=detail<2 && start==0 && b<=Fork;
            if (centre && !open) plate(g,White,k,3,[&](float u,float v) {
                const float x=lerp(a,b,u),y=Edge*v;
                return V3{x,y,deck(x,y)};
            },Up);
            plate(g,s.m,k,steps(detail,s.to==.88f ? 5 : 3),[&](float u,float v) {
                const float x=lerp(a,b,u),c=lerp(start,s.to,v);
                const float y=centre ? lerp(Edge,outer(x)*s.to,v) : lerp(inner(x),outer(x),c);
                return V3{x,y,deck(x,y)};
            },Up);
        }
    };
    // The white centre stripe stops at the cockpit. The side stripes continue past it.
    lay(Tail,Back,steps(detail,16,4));
    lay(Back,Dash,steps(detail,8,3),true);
    lay(Dash,Fork,steps(detail,8,2));
    lay(Fork,Tip,steps(detail,14,4));
    // The edge rolls under all round, also inside the fork.
    const auto edge=[&](float a,float b,int k,const auto& line,float out,Mat m) {
        plate(g,m,k,steps(detail,4),[&](float u,float v) {
            const float x=lerp(a,b,u),y=line(x),t=Pi*v;
            return V3{x,y+out*.030f*std::sin(t),deck(x,y)-Rim*(.5f-.5f*std::cos(t))};
        },{0,out,0});
    };
    edge(Tail,Tip,n,outer,1,paint);
    edge(Fork+.0005f,Tip,steps(detail,14,4),inner,-1,paint);
    plate(g,paint,steps(detail,4),steps(detail,4),[](float u,float v) { // Closes the tip of the prong, round both ways.
        const float bulge=.030f*std::sin(Pi*v),y=lerp(inner(Tip),outer(Tip),u);
        return V3{Tip+bulge*4*u*(1-u),lerp(inner(Tip)-bulge,outer(Tip)+bulge,u),deck(Tip,y)-Rim*(.5f-.5f*std::cos(Pi*v))};
    },{1,0,0});
    // Underside of the wing and the tub that hangs in the middle.
    plate(g,Graphite,n,1,[](float u,float v) {const float x=lerp(Tail,Fork,u),y=lerp(Tub,outer(x),v); return V3{x,y,deck(x,y)-Rim};},{0,0,-1});
    plate(g,Graphite,steps(detail,14,4),1,[](float u,float v) {const float x=lerp(Fork,Tip,u),y=lerp(inner(x),outer(x),v); return V3{x,y,deck(x,y)-Rim-.001f};},{0,0,-1});
    plate(g,White,steps(detail,18,4),steps(detail,2),[](float u,float v) {const float x=lerp(Tail,Fork,u); return V3{x,Tub-.05f*(1-v),lerp(belly(x),deck(x,Tub)-Rim,v)};},{0,1,0});
    plate(g,Graphite,steps(detail,18,4),2,[](float u,float v) {const float x=lerp(Tail,Fork,u); return V3{x,(Tub-.05f)*v,belly(x)-.03f*(1-v*v)};},{0,0,-1});
    plate(g,White,steps(detail,5),1,[](float u,float v) {return V3{Tail,(Tub-.05f*(1-v))*u,lerp(belly(Tail)-.03f*(1-u*u),deck(Tail,Tub*u)-Rim,v)};},{-1,0,0});
    plate(g,White,steps(detail,5),steps(detail,4),[](float u,float v) {
        const float y=outer(Tail)*u;
        return V3{Tail,y+.030f*std::sin(Pi*v)*u,deck(Tail,y)-Rim*(.5f-.5f*std::cos(Pi*v))};
    },{-1,0,0});
    // Nose between the prongs, rounded over the tunnel.
    plate(g,White,steps(detail,5),steps(detail,6),[](float u,float v) {const float y=Tub*.9f*u,t=Pi*v; return V3{Fork-.01f+.13f*std::sin(t)*(1-.6f*u*u),y,lerp(deck(Fork,y),belly(Fork)-.02f,.5f-.5f*std::cos(t))};},{1,0,0});
}

void sponsons(Geo g,Mat paint,int detail) {
    const int n=steps(detail,24,6);
    const auto at=[](float u) {return lerp(Step,Tip,u);};
    // Outside: a band of colour over white, where the sponsors go.
    const auto side=[&](Mat m,float a,float b,int k) {
        plate(g,m,n,k,[&](float u,float v) {
            const float x=at(u),t=lerp(a,b,v);
            return V3{x,lerp(shoe(x),outer(x),t)+.03f*std::sin(Pi*t),lerp(ride(x),deck(x,outer(x))-(detail>1 ? .2f*Rim : Rim),t)}; // Far away the two outlines differ a little and have to overlap.
        },{0,1,0});
    };
    side(Graphite,0,.18f,1);
    side(White,.18f,.78f,steps(detail,3));
    side(paint,.78f,1,1);
    plate(g,White,n,steps(detail,2),[&](float u,float v) {const float x=at(u); return V3{x,wall(x),lerp(ride(x)+.10f*smooth(Tip,3,x),under(x,wall(x)),v)};},{0,-1,0});
    plate(g,Graphite,n,2,[&](float u,float v) { // The running surface is flat outside and lifts towards the tunnel.
        const float x=at(u);
        return V3{x,lerp(wall(x),shoe(x),v),ride(x)+.10f*smooth(Tip,3,x)*(1-v)};
    },{0,0,-1});
    plate(g,Graphite,2,2,[&](float u,float v) {
        const float y=lerp(wall(Step),lerp(shoe(Step),outer(Step),v)+.03f*std::sin(Pi*v),u);
        return V3{Step,y,lerp(ride(Step)+.10f*(1-u),under(Step,std::min(y,outer(Step))),v)};
    },{-1,0,0});
}

V3 capsule(float u,float a) {
    const float x=lerp(-.75f,2.35f,u);
    const float w=section(x,{{-.75f,.30f},{0,.40f},{.7f,.41f},{1.5f,.30f},{2.35f,.02f}}),h=section(x,{{-.75f,.52f},{-.1f,.72f},{.45f,.76f},{1.05f,.60f},{1.7f,.28f},{2.35f,.0f}});
    const float y=-w*std::cos(a);
    return {x,y,deck(x,y)-.01f+h*std::pow(std::max(0.f,std::sin(a)),.78f)};
}
V3 cowl(float u,float a) { // Over the turbine, from behind the capsule to the tail.
    const float x=lerp(-3.10f,-.70f,u);
    const float w=section(x,{{-3.10f,.26f},{-2.2f,.42f},{-1.2f,.46f},{-.70f,.42f}}),h=section(x,{{-3.10f,.22f},{-2.3f,.60f},{-1.4f,.74f},{-.70f,.70f}});
    const float y=-w*std::cos(a);
    return {x,y,deck(x,y)-.01f+h*std::pow(std::max(0.f,std::sin(a)),.62f)};
}

void cockpit(Watercraft& out,Geo half,Geo g,Mat paint,int detail) {
    const int n=steps(detail,8,3);
    // The floor rises at the toes to clear the curve of the tub between the sponsons.
    const auto floor=[](float x) {return .25f+.030f*smooth(1.1f,Dash,x);};
    const auto edge=[](float u) {const float x=lerp(Back,Dash,u); return V3{x,Edge,deck(x,Edge)};};
    plate(half,Carbon,n,1,[&](float u,float v) {
        const float x=lerp(Back,Dash,u);
        return V3{x,Edge*v,floor(x)};
    },Up);
    plate(half,Dark,n,1,[&](float u,float v) {
        V3 p=edge(u);
        p.z=lerp(floor(p.x),p.z,v);
        return p;
    },{0,-1,0});
    for (float x:{Back,Dash}) plate(half,Black,3,1,[&](float u,float v) {
        const float y=Edge*u;
        return V3{x,y,lerp(floor(x),deck(x,y),v)};
    },{x==Back ? 1.f : -1.f,0,0});
    // Rubber seal at the canopy, a padded rail inside and a pair of red release handles.
    bar(half,[](float u) {return capsule(lerp(.215f,.75f,u),Pi)+Up*.013f;},2*n,.014f,.014f,Black,detail ? 4 : 8);
    bar(half,edge,n,.024f,.024f,Carbon,detail ? 5 : 10);
    if (!detail) {
        bar(half,[&](float u) {return edge(u)-V3{0,.004f,.046f};},n,.006f,.006f,Alloy,6);
        cushion(half,{.70f,.295f,.66f},{.28f,.038f,.10f},.015f,Carbon,1);
        pipe(half,{{.61f,.28f,.66f},{.62f,.249f,.66f},{.77f,.249f,.66f},{.79f,.28f,.66f}},.010f,Alloy,8,3);
        half.tube({.64f,.249f,.66f},{.75f,.249f,.66f},.015f,Mat{0xe83c21,.35f},10);
        for (float x:{.58f,.82f}) half.tube({x,.28f,.66f},{x,.271f,.66f},.007f,Alloy,6);
        Geo brace=half.local({1.311f,.12f,.367f},0,-.20f);
        cushion(brace,{},{.034f,.14f,.18f},.014f,Alloy,1);
        for (int i=-2;i<=2;++i) brace.box({-.020f,0,.03f*float(i)},{.008f,.105f,.011f},Black);
    }
    g.box({Seat.x,0,.295f},{.38f,.37f,.09f},Carbon);
    bucket(g.local(Seat),Carbon,Black,Mat{paint.color,.5f},detail);

    // A low binnacle below the nose of the canopy, with a dial on each side of the display.
    Geo panel=g.local({1.125f,0,.90f},Pi,.25f);
    cushion(panel,{-.12f,0,0},{.24f,.57f,.355f},.045f,Carbon,detail ? 0 : 2);
    plotter(panel.local({.028f,0,.082f}),{.23f,.115f},2,detail);
    if (!detail) {
        for (float s:{-1.f,1.f}) {
            gauge(panel,{.004f,s*.197f,.08f},{1,0,0},.049f,0xff6835,0);
            for (int i=0;i<3;++i) {
                const float y=s*(.12f+.040f*float(i));
                panel.tube({0,y,-.022f},{.014f,y,-.022f},.014f,Black,10);
                panel.tube({.014f,y,-.022f},{.018f,y,-.022f},.009f,i==2 ? lit(0xff7138,1.2f) : Alloy,10);
            }
        }
        panel.text({.004f,0,-.022f},{0,-1,0},Up,"U-54",.026f,White);
    }
    const V3 hub=Seat+V3{.55f,0,.34f};
    g.cone(hub+V3{.06f,0,0},hub+V3{.20f,0,0},.030f,.055f,Alloy,detail ? 6 : 14);
    Mesh wheel;
    Geo rim{wheel};
    helmWheel(rim.local({},0,0,Pi),{},0,.19f,Black,detail);
    if (!detail) {
        rim.tube({-.030f,-.014f,.19f},{-.030f,.014f,.19f},.017f,White,12);
        rim.tube({-.017f,0,0},{-.020f,0,0},.019f,paint,16);
        for (float s:{-1.f,1.f}) {
            cushion(rim,{-.028f,s*.148f,.075f},{.024f,.055f,.045f},.010f,Carbon,1);
            rim.tube({-.039f,s*.148f,.075f},{-.047f,s*.148f,.075f},.012f,s>0 ? Hot : Alloy,10);
        }
    }
    out.parts.push_back({Watercraft::Moves::Wheel,hub,std::move(wheel)});
}

void body(Watercraft& out,Geo half,Geo g,Mat paint,int detail) {
    const int round=steps(detail,16,5),sides=detail==0 ? 20 : detail==1 ? 9 : 5;
    const auto lid=[&](const auto& p,Mat m,float a,float b,int n) {
        plate(g,m,n,round,[&](float u,float v) {return p(lerp(a,b,u),Pi*v);},Up);
    };
    Mat pane=clear(112);
    if (detail>1) pane=glass(0x14202a,.5f);
    lid(capsule,paint,0,.20f,steps(detail,4));
    lid(capsule,Graphite,.20f,.225f,1);
    lid(capsule,pane,.225f,.74f,steps(detail,14,3));
    lid(capsule,Graphite,.74f,.765f,1);
    lid(capsule,paint,.765f,1,steps(detail,6,2));
    lid(cowl,paint,.0f,.46f,steps(detail,8,2));
    lid(cowl,White,.46f,.56f,1);
    lid(cowl,paint,.56f,1,steps(detail,6,2));
    plate(g,Dark,1,round,[](float u,float v) {const V3 p=cowl(1,Pi*v); return V3{p.x,p.y*u,lerp(deck(p.x,0),p.z,u)};},{1,0,0});
    plate(g,paint,1,round,[](float u,float v) {const V3 p=cowl(0,Pi*v); return V3{p.x,p.y*u,lerp(deck(p.x,0),p.z,u)};},{-1,0,0});
    // Bulkheads behind and ahead of the driver.
    for (float e:{0.f,1.f}) plate(g,Black,1,round,[&](float u,float v) {
        const V3 p=capsule(e ? .745f : .218f,Pi*v)-Up*.006f;
        return V3{p.x,p.y*u,lerp(deck(p.x,0),p.z,u)};
    },{1-2*e,0,0});
    if (!detail) {
        // A gasket and captive fasteners on the inside of the hatch rim.
        const auto seal=[](float u) {
            const V3 p=capsule(.745f,lerp(.5f*Pi,Pi,u));
            return lerp(p,V3{p.x,0,deck(p.x,0)},.05f)-V3{.007f,0,0};
        };
        bar(half,seal,12,.009f,.009f,Carbon,8);
        for (float u:{.17f,.42f,.67f,.92f}) {
            const V3 p=seal(u);
            half.tube(p,p-V3{.012f,0,0},.007f,Alloy,6);
        }
    }
    // The jet pipe leaves through the back of the cowl and points up over the wing's shadow.
    const V3 a{-2.15f,0,1.02f},b{-3.35f,0,1.42f};
    g.cone(a,b,.235f,.265f,Titanium,sides,detail>1);
    if (detail>1) g.tube(lerp(a,b,.98f),b+(b-a)*.035f,.20f,Carbon,sides);
    else plate(g,Titanium,sides,2,[&](float u,float v) {
        const V2 d=dir(Tau*u);
        const V3 run=unit(b-a),up=unit(cross(run,V3{0,1,0}));
        return lerp(a,b,lerp(.45f,1.f,v))+(V3{0,1,0}*d.x+up*d.y)*lerp(.205f,.254f,v);
    },{0,1,0});
    if (detail<2) g.tube(lerp(a,b,.42f),lerp(a,b,.48f),.22f,Hot,sides);
    if (detail<2) {
        g.torus(b,b-a,.260f,.016f,steel(0x6b5a6e,.34f),sides,detail ? 3 : 6);
        // Cheek intakes with their gold screens.
        plate(half,Dark,steps(detail,6),steps(detail,3),[](float u,float v) {const V3 p=cowl(lerp(.70f,.93f,v),lerp(.55f,1.25f,u)); return V3{p.x,-p.y+.013f,p.z+.012f};},{0,1,.3f});
        cockpit(out,half,g,paint,detail);
    }
    if (!detail) for (int i=0;i<6;++i) half.beam([&] {V3 p=cowl(.71f+.040f*float(i),.60f); return V3{p.x,-p.y+.018f,p.z};}(),[&] {V3 p=cowl(.71f+.040f*float(i),1.20f); return V3{p.x,-p.y+.014f,p.z+.012f};}(),.012f,.010f,Bronze);
    helmsman(out,Seat,0x23282d,paint.color,std::max(detail,1));
}

// Two fins, the great wing between them and the small one between the prongs.
void wings(Geo half,Geo g,Mat paint,int detail) {
    blade(half,{{{-2.20f,.88f,.60f},1.35f,.085f,{0,1,0}},{{-2.62f,1.02f,1.55f},1.20f,.070f,{0,1,0}},{{-2.92f,1.12f,2.62f},1.02f,.050f,{0,1,0}}},paint,detail,3);
    blade(g,{{{-2.86f,-1.62f,2.40f},.98f,.085f,Up},{{-2.86f,1.62f,2.40f},.98f,.085f,Up}},White,detail,2);
    for (float s:{-1.f,1.f}) cushion(g,{-3.34f,s*1.63f,2.38f},{1.12f,.032f,.40f},.014f,paint,detail ? 0 : 1);
    blade(g,{{{4.36f,-1.06f,.60f},.42f,.045f,Up},{{4.36f,1.06f,.60f},.42f,.045f,Up}},Graphite,detail,2);
    g.box({-3.840f,0,2.400f},{.030f,1.50f,.024f},lit(0xff3424,2.6f));
    if (detail<2) {
        g.text({-3.28f,0,2.452f},{0,1,0},{1,0,0},"SABLE DOCKS",.33f,Mat{0x1b2430,.35f});
        half.tube({-2.95f,.22f,1.0f},{-3.1f,.22f,2.36f},.012f,Alloy,detail ? 4 : 6);
    }
    if (detail) return;
    // Names of the harbour's own houses on the sponsons and fins.
    const auto side=[](float x,float up) {
        const float z=.20f+up,t=sat((z-ride(x))/(deck(x,outer(x))-Rim-ride(x)));
        return V3{x,lerp(shoe(x),outer(x),t)+.03f*std::sin(Pi*t),z};
    };
    for (float s:{-1.f,1.f}) {
        lettering(g,"FATHOMFOLD",1.05f,.30f,Mat{0x1b2430,.35f},s,side,.012f);
        lettering(g,"KILN RAIL",3.05f,.17f,Mat{0xb3261f,.35f},s,[&](float x,float up) {return side(x,up+.17f);},.012f);
        V3 lamp=side(4.35f,.24f);
        lamp.y=s*(lamp.y+.010f);
        sideLight(g,lamp,.30f*s,s<0 ? 0xff3424 : 0x3cf08c,detail);
        const auto fin=[](float x,float up) {const float z=1.80f+up,t=(z-.60f)/2.02f; return V3{x,lerp(.905f,1.12f,t)+.040f,z};};
        lettering(g,"54",-3.12f,.56f,ink(paint),s,fin,.014f);
        const auto top=[&](float x,float y) {return V3{x,s*y,deck(x,y)+.018f};};
        g.text(top(3.3f,1.45f),unit(top(3.3f,1.45f+.2f*s)-top(3.3f,1.45f-.2f*s)),unit(top(3.5f,1.45f)-top(3.1f,1.45f)),"54",.46f,ink(paint));
        // Lifting eyes and seams of the sponson covers.
        for (float x:{-.1f,2.4f}) half.torus({x,1.05f+.25f*s,deck(x,1.05f+.25f*s)+.030f},{0,1,0},.030f,.008f,Alloy,10,5);
    }
    // Every panel is held by quarter turns, so the crew can lift it off between two heats.
    const auto pin=[&](V3 p,V3 n) {half.tube(p-n*.004f,p+n*.007f,.012f,Alloy,6);};
    for (int i=0;i<22;++i) {
        const float x=-3.25f+.27f*float(i),y=lerp(inner(x),outer(x),.92f);
        if (x<Fork || y<outer(x)) pin({x,y,deck(x,y)},Up);
    }
    for (float x:{.24f,.36f,1.84f,1.96f}) for (int i=0;i<4;++i) {const float y=lerp(1.0f,outer(x)-.22f,float(i)/3); pin({x,y,deck(x,y)},Up);}
    for (float u:{.29f,.985f}) for (int i=0;i<5;++i) {
        const float a=lerp(.5f*Pi+.1f,Pi-.10f,float(i)/4);
        const V3 p=cowl(u,a);
        pin(p,unit(p-V3{p.x,0,deck(p.x,0)}));
    }
    for (float u:{.31f,.62f}) bar(g,[&](float t) {return cowl(u,Pi*t);},22,.006f,.006f,Dark,4);
    for (float x:{.95f,1.60f}) bar(half,[&](float t) {const float y=lerp(1.12f,1.66f,t); return V3{x,y,deck(x,y)+.002f};},4,.006f,.006f,Dark,4);
    for (float y:{1.12f,1.66f}) bar(half,[&](float t) {const float x=lerp(.95f,1.60f,t); return V3{x,y,deck(x,y)+.002f};},4,.006f,.006f,Dark,4);
    half.tube({1.27f,1.39f,deck(1.27f,1.39f)-.004f},{1.27f,1.39f,deck(1.27f,1.39f)+.012f},.050f,Alloy,14);
    half.tube({1.27f,1.39f,deck(1.27f,1.39f)+.012f},{1.27f,1.39f,deck(1.27f,1.39f)+.020f},.026f,Dark,10);
    // Stern: her number, bolts, drains and the brackets that carry the rudder.
    const Mat black{0x1b2430,.35f};
    g.text({Tail-.012f,-.24f,.27f},{0,1,0},Up,"U-54",.27f,Mat{paint.color,.3f},.60f);
    g.text({Tail-.012f,-.24f,.055f},{0,1,0},Up,"PORT SABLE",.085f,black,.66f);
    for (int i=0;i<5;++i) half.tube({Tail+.01f,.07f+.155f*float(i),.485f},{Tail-.010f,.07f+.155f*float(i),.485f},.012f,Alloy,6);
    for (float y:{-.64f,.70f}) {
        g.tube({Tail+.01f,y,.02f},{Tail-.018f,y,.02f},.030f,Alloy,12);
        g.tube({Tail-.018f,y,.02f},{Tail-.026f,y,.02f},.017f,Dark,8);
    }
    for (float z:{.13f,.40f}) cushion(g,{Tail-.085f,.46f,z},{.20f,.15f,.022f},.007f,Alloy,1);
    for (float z:{.13f,.40f}) for (float y:{.405f,.515f}) g.tube({Tail-.15f,y,z-.016f},{Tail-.15f,y,z+.016f},.013f,Graphite,6);
    g.tube({Tail+.0f,.46f,.265f},{Tail-.12f,.46f,.265f},.030f,Graphite,8);
    // Below: the driver's way out when she lies on her back, and rails that keep the air in the tunnel.
    cushion(g,{.45f,0,belly(.45f)-.030f},{.78f,.62f,.030f},.010f,Mat{0xe4581c,.4f},1);
    g.tube({.25f,0,belly(.45f)-.068f},{.65f,0,belly(.45f)-.068f},.013f,Alloy,6);
    for (float x:{.25f,.65f}) g.tube({x,0,belly(.45f)-.068f},{x,0,belly(.45f)-.02f},.011f,Alloy,6);
    bar(half,[&](float t) {const float x=lerp(Tail+.04f,Fork-.3f,t),y=.52f; return V3{x,y,belly(x)-.03f*(1-y*y/.53f)-.004f};},16,.022f,.010f,Graphite,4);
    for (float w:{.35f,.70f}) bar(half,[&](float t) {const float x=lerp(Step+.02f,3.9f,t); return V3{x,lerp(wall(x),shoe(x),w),ride(x)+.10f*smooth(Tip,3,x)*(1-w)-.005f};},14,.026f,.006f,Graphite,4);
    // Arms and rams of the small wing.
    half.tube({Fork-.05f,.34f,.60f},{4.28f,.34f,.600f},.017f,Alloy,8);
    half.tube({Fork-.02f,.34f,.66f},{4.05f,.34f,.628f},.010f,Chrome,6);
    for (float s:{-1.f,1.f}) {
        lettering(g,"RESCUE",-.44f,.080f,ink(paint),s,[](float x,float up) {V3 p=capsule((x+.75f)/3.10f,Pi-.42f-up*1.7f); return p;},.012f,.66f);
        lettering(g,"HELIX",-2.52f,.17f,ink(paint),s,[](float x,float up) {return cowl((x+3.10f)/2.40f,Pi-.24f-up*1.5f);},.014f,.80f);
        g.text({-3.34f,s*1.660f,2.38f},{s,0,0},Up,"WAKEBELL",.17f,ink(paint),.66f);
    }
    // Handle and hinges of the hatch over the driver.
    pipe(half,{capsule(.80f,Pi-.7f),capsule(.80f,Pi-.7f)+V3{.01f,.03f,.02f},capsule(.835f,Pi-.7f)+V3{-.01f,.03f,.02f},capsule(.835f,Pi-.7f)},.008f,Alloy,6,3);
    for (int i=0;i<4;++i) {const V3 p=capsule(.752f,lerp(.5f*Pi+.15f,Pi-.25f,float(i)/3)); pin(p,unit(p-V3{p.x,0,deck(p.x,0)}));}
    for (float x:{.3f,1.9f}) bar(half,[&](float t) {const float y=lerp(.95f,outer(x)-.02f,t); return V3{x,y,deck(x,y)+.002f};},8,.006f,.006f,Dark,4);
}

void below(Watercraft& out,Geo g,int detail) {
    using enum Watercraft::Moves;
    const V3 hub{-3.75f,0,-.30f};
    g.tube({-1.6f,0,-.0f},hub+V3{.08f,0,0},.022f,Alloy,detail ? 4 : 8);
    if (detail<2) blade(g,{{{-3.36f,0,-.06f},.16f,.024f,{0,1,0}},{{-3.48f,0,-.28f},.13f,.020f,{0,1,0}}},Alloy,1);
    Mesh prop;
    screw(Geo{prop},.20f,3,steel(0xd2c8b4,.16f),detail);
    out.parts.push_back({Screw,hub,std::move(prop)});
    // The rudder hangs beside the screw, the skid fin on the inside sponson.
    Mesh steer;
    Geo r{steer};
    cushion(r,{.10f,0,.10f},{.30f,.09f,.10f},.02f,Alloy,detail ? 0 : 1);
    blade(r,{{{.09f,0,.12f},.24f,.030f,{0,1,0}},{{.05f,0,-.64f},.20f,.016f,{0,1,0}}},Alloy,detail);
    out.parts.push_back({Rudder,{-3.68f,.46f,.22f},std::move(steer),0});
    blade(g,{{{-.48f,-1.80f,.14f},.46f,.024f,{0,1,0}},{{-.56f,-1.80f,-.62f},.34f,.012f,{0,1,0}}},Alloy,detail);
    if (detail<2) for (float z:{.06f,-.14f}) g.box({-.66f,-1.80f,z},{.30f,.10f,.035f},Alloy);
}

} // namespace

void hydroplane(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh mesh;
    Geo half{mesh};
    platform(half,paint,detail);
    sponsons(half,paint,detail);
    body(out,half,g,paint,detail);
    wings(half,g,paint,detail);
    mirrorBody(g,mesh);
    below(out,g,detail);
}

} // namespace night

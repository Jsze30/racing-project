#include "NSBoatyard.h"

namespace night {
namespace {
using namespace yard;

// Eighteen feet of welded sheet with a rolled-up bow. An aircraft engine on a stand turns a propeller in a cage over the stern,
// two rudders stand in its wind, and the driver sits high enough to look over the sawgrass.
constexpr Mat Plate=steel(0xa9b1b4,.46f), Floor{0x5c6361,.78f,.25f}, Pipe=steel(0xc4cacd,.26f), Iron{0x25292c,.55f,.35f}, Fins{0x8f979a,.55f,.5f},
              Vinyl{0x20262a,.60f}, Wood{0x8d5a31,.34f}, Copper=steel(0x9a6440,.42f), Rust=steel(0x6b4a3a,.6f), Rope{0xd8cfae,.92f}, Slick{0x20262b,.30f};
constexpr float Stern=-2.62f, Bow=2.72f, Deck=.16f;
constexpr V3 Hub{-1.72f,0,1.95f};
constexpr float Prop=.93f, Cage=1.06f;

float beam(float x) {return section(x,{{Stern,1.06f},{0,1.09f},{1.4f,1.05f},{2.2f,.94f},{Bow,.80f}});}
float gunwale(float x) {return section(x,{{Stern,.50f},{.6f,.52f},{1.8f,.60f},{Bow,.72f}});}
float bottom(float x) {return section(x,{{Stern,-.16f},{.7f,-.16f},{1.5f,-.08f},{2.2f,.16f},{Bow,.58f}});}

void hullShell(Geo g,Mat paint,int detail) {
    const int n=steps(detail,26,4);
    const auto x=[](float u) {return lerp(Stern,Bow,u);};
    const auto low=[&](float u) {const float a=x(u); return V3{a,beam(a)-.10f,bottom(a)};};
    const auto turn=[&](float u) {const float a=x(u); return V3{a,beam(a)-.02f,bottom(a)+.09f*(1-smooth(2.2f,Bow,a))};};
    const auto top=[&](float u) {const float a=x(u); return V3{a,beam(a)+.03f,gunwale(a)};};
    const auto inner=[&](float u) {const float a=x(u); return V3{a,beam(a)-.02f,gunwale(a)};};
    const auto sole=[&](float u) {const float a=x(u); return V3{a,beam(a)-.05f,std::max(Deck,bottom(a)+.03f)};};
    plate(g,Plate,n,steps(detail,3),[&](float u,float v) {const V3 p=low(u); return V3{p.x,p.y*v,p.z};},-Up);
    band(g,Plate,n,low,turn,{0,1,-1});
    band(g,paint,n,turn,top,{0,1,0});
    band(g,Plate,n,top,inner,Up);
    band(g,Plate,n,inner,sole,{0,-1,0});
    plate(g,Floor,n,steps(detail,3),[&](float u,float v) {const V3 p=sole(u); return V3{p.x,p.y*(1-v),p.z};},Up);
    // Transom with a lip, and the bow plate.
    const V3 a=low(0),b=turn(0),c=top(0),d=sole(0);
    plate(g,paint,2,1,[&](float u,float v) {const V3 p=u<.5f ? lerp(V3{Stern,0,a.z},a,2*u) : lerp(a,b,2*u-1); return V3{Stern,lerp(p.y,c.y*p.y/b.y,v),lerp(p.z,c.z,v)};},{-1,0,0});
    g.box({Stern+.02f,.5f*c.y,c.z+.01f},{.07f,c.y,.05f},Pipe);
    plate(g,Plate,1,1,[&](float u,float v) {return V3{Stern+.05f,d.y*u,lerp(d.z,c.z,v)};},{1,0,0});
    const V3 e=low(1),f=top(1);
    plate(g,paint,1,1,[&](float u,float v) {return V3{Bow,lerp(e.y,f.y,v)*u,lerp(e.z,f.z,v)};},{1,0,0});
    plate(g,Plate,1,1,[&](float u,float v) {return V3{Bow-.03f,lerp(sole(1).y,inner(1).y,v)*u,lerp(sole(1).z,f.z,v)};},{-1,0,0});
    g.box({Bow-.01f,.5f*f.y,f.z},{.07f,f.y,.05f},Pipe);
    if (detail>1) return;
    // A pipe along the gunwale, ribs outside, runners below and treads on the floor.
    bar(g,[&](float t) {return top(t)+V3{0,0,.008f};},n,.030f,.030f,Pipe,detail ? 4 : 8);
    for (int i=0;i<(detail ? 4 : 9);++i) {
        const float s=lerp(.05f,.86f,float(i)/(detail ? 3.f : 8.f));
        if (const float at=x(s);((at>-1.12f && at<.05f) || (at>1.2f && at<1.7f)) && !detail) continue; // The name and the number go here.
        g.beam(turn(s)+V3{0,.012f,.02f},top(s)+V3{0,.010f,-.03f},.05f,.035f,paint);
        if (!detail) g.beam(sole(s)+V3{0,.008f,0},inner(s)+V3{0,-.008f,-.03f},.04f,.03f,Plate);
    }
    for (float y:{.22f,.55f,.86f}) bar(g,[&](float t) {const float p=lerp(Stern+.05f,2.35f,t); return V3{p,y,bottom(p)-.018f};},steps(detail,14),.022f,.022f,Pipe,detail ? 3 : 4);
    // A bright stripe on the side in the manner of the park boats.
    const float lift=detail ? .025f : .010f;
    band(g,Mat{0xe9ebe6,.42f},n,[&](float u) {const float s=lerp(.03f,.97f,u); return lerp(turn(s),top(s),.60f)+V3{0,lift,0};},[&](float u) {const float s=lerp(.03f,.97f,u); return lerp(turn(s),top(s),.70f)+V3{0,lift,0};},{0,1,0});
    if (detail) return;
    for (float px=-2.3f;px<1.6f;px+=.22f) for (float y:{.16f,.42f,.68f,.90f}) {
        const float x0=px+(y>.3f && y<.7f ? .06f : -.05f),z=Deck+.010f;
        g.quad({x0,y-.011f,z},{x0+.10f,y-.011f,z},{x0+.10f,y+.011f,z},{x0,y+.011f,z},Mat{0x7d8583,.6f,.3f});
    }
    // The bottom wears a sheet of slick plastic for running over grass and mud, held by rows of flat screws.
    plate(g,Slick,n,2,[&](float u,float v) {const float p=lerp(Stern+.03f,2.30f,u); return V3{p,(beam(p)-.13f)*v,bottom(p)-.010f};},-Up);
    for (float y:{.10f,.385f,.705f,.92f}) for (float p=-2.45f;p<2.2f;p+=.33f) {
        const V3 head{p,y,bottom(p)-.018f};
        g.quad(head+V3{.018f,0,0},head+V3{0,-.018f,0},head-V3{.018f,0,0},head+V3{0,.018f,0},Pipe);
    }
    // Rivets under the gunwale, two plugs in the stern and the ring one winches her onto a trailer with.
    for (float p=-2.5f;p<2.6f;p+=.16f) {
        const float u=(p-Stern)/(Bow-Stern);
        const V3 head=lerp(turn(u),top(u),.90f)+V3{0,.010f,0};
        g.quad(head+V3{.011f,0,0},head+V3{0,0,.011f},head-V3{.011f,0,0},head-V3{0,0,.011f},Pipe);
    }
    g.tube({Stern-.012f,.62f,.02f},{Stern+.01f,.62f,.02f},.040f,Copper,12);
    g.beam({Stern-.028f,.60f,.02f},{Stern-.028f,.64f,.02f},.012f,.028f,Copper);
    for (float px:{-2.35f,2.05f}) cleat(g,{px,beam(px)-.0f,gunwale(px)+.03f},0,.16f,0);
}

void bench(Geo g,V3 p,float wide,Mat trim,int detail) { // P is the middle of its front edge on the floor below, seat .42 m above it.
    const int soft=detail ? 0 : 2;
    cushion(g,p+V3{-.21f,0,.42f},{.44f,wide,.10f},.04f,Vinyl,soft);
    Geo back=g.local(p+V3{-.43f,0,.46f},0,-.16f);
    cushion(back,{0,0,.24f},{.08f,wide,.40f},.035f,Vinyl,soft);
    if (detail>1) return;
    cushion(back,{.002f,0,.46f},{.095f,wide-.02f,.06f},.028f,trim,detail ? 0 : 1);
    if (!detail) for (float y=-.5f*wide+.16f;y<.5f*wide-.08f;y+=.16f) {
        g.box(p+V3{-.21f,y,.4715f},{.38f,.007f,.005f},Mat{0x4a5257,.7f});
        back.box({.0415f,y,.23f},{.005f,.007f,.34f},Mat{0x4a5257,.7f});
    }
}

void stands(Watercraft& out,Geo half,Geo g,Mat paint,int detail) {
    const int s=detail==0 ? 8 : detail==1 ? 4 : 3;
    const float r=detail>1 ? .035f : .020f;
    const auto tube=[&](Geo to,std::initializer_list<V3> way,float radius=0,Mat m=Pipe) {pipe(to,way,radius>0 ? radius : r,m,s,detail ? 1 : 3);};
    // The driver's stand: four legs, a floor for his feet at the edge of the passengers' backs and a seat 2 m up.
    tube(half,{{-.98f,.62f,Deck},{-.94f,.34f,1.60f},{-.94f,.30f,1.92f}});
    tube(half,{{.02f,.62f,Deck},{-.42f,.34f,1.60f},{-.46f,.30f,1.90f}});
    for (float z:{.75f,1.30f}) {
        const float t=(z-Deck)/(1.60f-Deck),y=lerp(.62f,.34f,t);
        half.tube({lerp(-.98f,-.94f,t),y,z},{lerp(.02f,-.42f,t),y,z},.8f*r,Pipe,s);
        if (detail<2) g.tube({lerp(.02f,-.42f,t),-y,z},{lerp(.02f,-.42f,t),y,z},.8f*r,Pipe,s);
    }
    g.box({-.05f,0,1.565f},{.46f,.70f,.035f},Plate);
    half.tube({.14f,.33f,1.56f},{lerp(.02f,-.42f,.42f),.50f,.76f},.8f*r,Pipe,s);
    const V3 seat{-.62f,0,2.02f};
    if (detail<2) {
        g.box({-.70f,0,1.89f},{.50f,.62f,.03f},Iron);
        bucket(g.local(seat),Iron,Vinyl,paint,std::max(detail,0));
        // Belt over the back rail, and a step on either side.
        half.box({-.20f,.54f,.98f},{.26f,.16f,.03f},Plate);
        half.tube({-.33f,.44f,.98f},{-.08f,.60f,.98f},.014f,Pipe,s);
    } else g.box({-.72f,0,2.12f},{.40f,.50f,.50f},Vinyl);
    // Two rows for guests ahead of him.
    bench(g,{1.62f,0,Deck},1.50f,paint,detail);
    bench(g,{.62f,0,Deck+.10f},1.24f,paint,detail);
    if (detail<2) {
        for (float y:{.30f,.68f}) for (float x:{1.22f,1.56f}) half.tube({x,y,Deck},{x,y,Deck+.40f},.018f,Pipe,s);
        for (float x:{.22f,.56f}) half.tube({x,.52f,Deck},{x,.52f,Deck+.50f},.018f,Pipe,s);
        tube(half,{{1.76f,.98f,.60f},{1.72f,.90f,.98f},{1.25f,.90f,.98f},{1.12f,1.03f,.52f}});
        // A grab rail across the bow.
        tube(half,{{2.30f,.86f,.66f},{2.32f,.72f,.98f},{2.32f,0,.98f}});
    }

    // The stick at his left hand moves the rudders, the pedal the throttle.
    helmsman(out,seat,0x39443a,paint.color,detail);
    if (detail<2) {
        const V3 grip=seat+V3{.52f,-.19f,.34f},other=seat+V3{.52f,.19f,.34f};
        tube(g,{{-.02f,-.32f,1.58f},{-.06f,-.30f,1.95f},{grip.x,grip.y,grip.z+.07f}},.017f,Iron);
        g.tube(grip-Up*.05f,grip+Up*.09f,.022f,Vinyl,detail ? 5 : 10);
        tube(g,{{.08f,.30f,1.58f},{.02f,.30f,2.05f},{other.x+.02f,other.y+.02f,other.z},{other.x+.02f,-.02f,other.z}},.016f);
        tube(g,{{-.02f,-.36f,1.60f},{-.40f,-.42f,1.25f},{-1.3f,-.52f,1.05f},{-2.30f,-.46f,1.02f}},.010f,Iron);
        g.beam({.12f,.14f,1.58f},{.17f,.14f,1.70f},.09f,.015f,Iron);
        cushion(g,{.045f,0,2.20f},{.07f,.42f,.15f},.02f,Iron,detail ? 0 : 1);
        g.tube({.06f,0,1.58f},{.06f,0,2.14f},.018f,Pipe,s);
        if (!detail) for (int i=0;i<3;++i) gauge(g,{.009f,-.13f+.13f*float(i),2.20f},{-1,0,.05f},.048f,0xffb35a,0);
    }
}

// Two boxers of three, their cylinders out in the wind.
void engine(Geo half,Geo g,Mat paint,int detail) {
    const int s=detail==0 ? 14 : detail==1 ? 6 : 4;
    const float z=Hub.z;
    // Its stand of pipes, braced to the stern.
    const float r=detail>1 ? .035f : .024f;
    if (detail<2) for (float x:{-1.44f,-.98f}) half.tube({x>-1.2f ? -.98f : -1.95f,.66f,Deck},{x,.20f,z-.18f},r,Pipe,detail ? 4 : 8);
    if (detail<2) {
        half.tube({-1.95f,.66f,Deck},{-.98f,.20f,z-.18f},.8f*r,Pipe,detail ? 4 : 8);
        half.tube({-1.44f,.20f,z-.18f},{-.92f,.20f,z-.18f},r,Pipe,detail ? 4 : 8);
    }
    sweep(g,{{{-1.56f,0,z},.11f,.11f},{{-1.46f,0,z},.15f,.15f},{{-1.38f,0,z},.17f,.17f},{{-1.02f,0,z},.17f,.17f},{{-.92f,0,z},.12f,.12f}},Iron,s,detail ? 1 : 2,.4f);
    if (detail>1) {
        g.box({-1.20f,0,z},{.48f,.86f,.20f},Fins);
        return;
    }
    for (int i=0;i<3;++i) {
        const float x=-1.42f+.20f*float(i);
        half.tube({x,.14f,z},{x,.42f,z},.062f,Fins,s);
        const int fins=detail ? 3 : 7;
        for (int k=0;k<fins;++k) half.tube({x,lerp(.18f,.35f,float(k)/float(fins-1)),z},{x,lerp(.18f,.35f,float(k)/float(fins-1))+(detail ? .02f : .008f),z},.092f,Fins,detail ? s : 10);
        cushion(half,{x,.44f,z},{.165f,.11f,.20f},.03f,paint,detail ? 0 : 1);
        if (detail) continue;
        half.tube({x+.03f,.47f,z+.06f},{x+.03f,.53f,z+.06f},.012f,Brushed,6);
        pipe(half,{{x+.03f,.52f,z+.06f},{x+.05f,.50f,z+.16f},{-.95f,.18f,z+.15f}},.007f,Mat{0xc9612a,.6f},5,3);
        pipe(half,{{x,.42f,z-.09f},{x,.43f,z-.19f},{x-.10f,.40f,z-.25f}},.026f,Copper,8,3);
        half.tube({x-.02f,.15f,z+.11f},{x-.02f,.40f,z+.11f},.012f,Brushed,6);
    }
    // Exhaust runs back below the cage. Intake, magnetos and the tank low in the hull.
    pipe(half,{{-.98f,.40f,z-.25f},{-1.45f,.40f,z-.26f},{-1.62f,.42f,z-.36f},{-1.66f,.44f,z-.62f}},.045f,Rust,detail ? 5 : 10,detail ? 1 : 4);
    cushion(g,{-1.20f,0,z-.23f},{.34f,.18f,.12f},.03f,Brushed,detail ? 0 : 1);
    for (float y:{-.07f,.07f}) g.tube({-.93f,y,z+.05f},{-.83f,y,z+.05f},.042f,Iron,detail ? 5 : 10);
    cushion(g,{-1.22f,0,z+.20f},{.40f,.15f,.07f},.025f,Iron,detail ? 0 : 1);
    cushion(g,{-1.36f,0,Deck+.21f},{.66f,.74f,.34f},.06f,paint,detail ? 0 : 2);
    if (detail) return;
    for (float x:{-1.55f,-1.17f}) g.box({x,0,Deck+.215f},{.04f,.76f,.36f},Iron);
    g.tube({-1.36f,.22f,Deck+.37f},{-1.36f,.22f,Deck+.42f},.05f,Pipe,12);
    pipe(g,{{-1.10f,.10f,Deck+.36f},{-.90f,.12f,.9f},{-1.05f,.08f,z-.26f}},.012f,Iron,6,4);
    cushion(g,{-.62f,-.40f,Deck+.13f},{.30f,.20f,.24f},.02f,Iron,1); // Battery.
    for (float y:{-.33f,-.47f}) g.tube({-.55f,y,Deck+.25f},{-.55f,y,Deck+.28f},.016f,y<-.4f ? Mat{0xa8241c,.5f} : Pipe,8);
    pipe(g,{{-.55f,-.47f,Deck+.28f},{-.62f,-.56f,.62f},{-.94f,-.36f,1.45f},{-1.0f,-.14f,z-.10f}},.012f,Mat{0xa8241c,.6f},6,4);
    pipe(g,{{-.55f,-.33f,Deck+.28f},{-.70f,-.30f,.70f},{-1.05f,-.16f,z-.20f}},.012f,Iron,6,4);
    // An oil cooler in the wind of the propeller, ribbed, with its two hoses.
    g.box({-.90f,0,z-.40f},{.05f,.34f,.22f},Iron);
    for (int i=0;i<9;++i) g.box({-.872f,0,z-.49f+.0225f*float(i)},{.012f,.31f,.008f},Brushed);
    for (float y:{-.12f,.12f}) pipe(g,{{-.92f,y,z-.29f},{-.97f,y,z-.24f},{-1.02f,.6f*y,z-.15f}},.014f,Mat{0x2b5d9a,.4f},6,3);
}

void cage(Watercraft& out,Geo half,Geo g,Mat paint,int detail) {
    const int s=detail==0 ? 6 : 3,round=detail==0 ? 36 : detail==1 ? 20 : 8;
    const float r=detail>1 ? .032f : .019f,front=-1.60f,back=-2.02f;
    // Hoops around the disc, flattened at the foot where they stand on the hull.
    const auto hoop=[&](float x,float radius,float t) {
        const V2 d=dir(Tau*t);
        return V3{x,radius*d.x,std::max(Hub.z+radius*d.y,.88f)};
    };
    for (float x:{front,back}) bar(g,[&](float t) {return hoop(x,Cage,t);},round,r,r,Pipe,s);
    if (detail<2) for (float q:{.33f,.66f}) {
        bar(g,[&](float t) {return hoop(front+.05f*(1-q),Cage*q,t);},steps(detail,34,10),.010f,.010f,Pipe,3);
        bar(g,[&](float t) {return hoop(back-.03f*(1-q),Cage*q,t);},steps(detail,34,10),.010f,.010f,Pipe,3);
    }
    // Finer wire between them keeps hands, hats and birds out of the blades.
    if (!detail) for (float q:{.22f,.50f,.77f,.88f}) {
        bar(g,[&](float t) {return hoop(front+.05f*(1-q),Cage*q,t);},26,.0045f,.0045f,Pipe,3);
        bar(g,[&](float t) {return hoop(back-.03f*(1-q),Cage*q,t);},26,.0045f,.0045f,Pipe,3);
    }
    // Spokes over both faces, bridges between the hoops all round.
    const int spokes=detail==0 ? 24 : detail==1 ? 12 : 4;
    for (int i=0;i<spokes;++i) {
        const float t=(float(i)+.5f)/float(spokes);
        g.tube(hoop(front,Cage,t),hoop(back,Cage,t),detail>1 ? .022f : .011f,Pipe,s,false);
        if (detail>1) continue;
        g.tube(hoop(front,Cage,t),hoop(front+.05f,.20f,t),.0085f,Pipe,detail ? 3 : 4,false);
        g.tube(hoop(back,Cage,t),hoop(back-.03f,.10f,t),.0085f,Pipe,detail ? 3 : 4,false);
    }
    for (float x:{front,back}) half.tube({x,.62f,.90f},{x,.80f,.46f},1.2f*r,Pipe,s);
    if (detail<2) half.tube({back,.62f,.90f},{-1.05f,.78f,.50f},r,Pipe,s);

    // A wide wooden blade pair with bright tips.
    Mesh turning;
    Geo f{turning};
    f.cone({.16f,0,0},{-.10f,0,0},.10f,.10f,Iron,detail==0 ? 16 : 6);
    f.cone({-.10f,0,0},{-.24f,0,0},.10f,.015f,Pipe,detail==0 ? 16 : 6);
    propeller(f,3,Prop,.26f,.95f,Wood,detail);
    if (detail<2) for (int b=0;b<3;++b) {
        const V2 d=dir(Tau*float(b)/3);
        const V3 ray{0,d.x,d.y},turn{0,-d.y,d.x};
        const float twist=std::atan(.95f/(Tau*.86f*Prop));
        const V3 across=turn*std::cos(twist)+V3{std::sin(twist),0,0},n=cross(ray,across);
        for (float side:{-1.f,1.f}) plate(f,Mat{0xf2b51c,.4f},2,1,[&](float u,float v) {return ray*(Prop*lerp(.80f,.90f,u))+across*(.16f*Prop*(v-.5f))+n*(side*.020f);},n*side);
    }
    out.parts.push_back({Watercraft::Moves::Fan,Hub,std::move(turning)});

    // The rudders hang on a gantry behind the cage.
    const float x=-2.24f,y=.46f,high=2.92f,low=1.02f;
    g.tube({x,-y-.12f,high},{x,y+.12f,high},r,Pipe,detail ? 4 : 8);
    g.tube({x,-y-.12f,low},{x,y+.12f,low},r,Pipe,detail ? 4 : 8);
    if (detail<2) half.tube({x,y+.10f,high},{back,.45f,Hub.z+.955f},r,Pipe,detail ? 4 : 8);
    if (detail<2) half.tube({x,y+.10f,low},{back,y+.14f,.90f},r,Pipe,detail ? 4 : 8);
    half.tube({x,y+.10f,low},{Stern+.06f,.72f,.50f},r,Pipe,detail ? 4 : 8);
    partners(out,Watercraft::Moves::Rudder,{x,y,1.97f},[&](Geo to) {
        blade(to,{{{.10f,0,-.90f},.48f,.045f,{0,1,0}},{{.10f,0,.90f},.48f,.045f,{0,1,0}}},paint,detail);
        if (detail>1) return;
        to.tube({0,0,-.96f},{0,0,.96f},.022f,Pipe,detail ? 4 : 8);
        for (float z:{-.55f,0.f,.55f}) for (float side:{-1.f,1.f}) to.box({-.13f,side*.022f,z},{.42f,.010f,.028f},Pipe);
        if (detail) return;
        to.beam({0,0,-.93f},{.02f,-.20f,-.93f},.03f,.015f,Iron);
    });
    // The number is written after the halves are mirrored, so that it reads on either side.
    if (!detail) for (std::size_t i=out.parts.size()-2;i<out.parts.size();++i) {
        const float hand=out.parts[i].side;
        Geo to{out.parts[i].mesh};
        to.text({-.13f,hand*.030f,.28f},{hand,0,0},Up,"AIR",.17f,ink(paint));
        to.text({-.13f,hand*.030f,-.28f},{hand,0,0},Up,"54",.24f,ink(paint));
    }
    if (detail<2) g.tube({x+.02f,-y-.20f,1.045f},{x+.02f,y-.20f,1.045f},.011f,Iron,4);
}

void gear(Geo half,Geo g,Mat paint,int detail) {
    if (detail>1) return;
    // A bar of lamps on the driver's rail and one lamp low in the bow.
    for (float y:{.12f,.34f}) {
        half.tube({2.30f,y,1.02f},{2.38f,y,1.02f},.060f,Iron,detail ? 6 : 14);
        half.tube({2.38f,y,1.02f},{2.392f,y,1.02f},.050f,lit(0xfff3dc,4),detail ? 6 : 14);
    }
    g.tube({-2.02f,0,Hub.z+Cage},{-2.02f,0,3.24f},.012f,Pipe,4);
    g.tube({-2.02f,0,3.22f},{-2.02f,0,3.29f},.028f,lit(0xfff0d0,4),detail ? 4 : 8);
    for (float s:{-1.f,1.f}) sideLight(g,{2.42f,s*(beam(2.42f)+.05f),.60f},s*.7f,s<0 ? 0xff3424 : 0x3cf08c,detail);
    // A pennant on a long whip, so others see her over the reeds.
    const V3 mast{-.98f,-.66f,Deck};
    if (detail) return;
    g.cone(mast,mast+V3{-.10f,0,2.9f},.012f,.005f,Mat{0xe8e8e2,.5f},5);
    cloth(g,Mat{0xf26a1c,.8f},4,2,[&](float u,float v) {return mast+V3{-.095f-.36f*u,.05f*std::sin(5*u)*u,2.86f-.20f*(1-u)*v-.10f*u};},{0,1,0},.003f);
    // Pole and paddle along the side, a cool box, a line, an extinguisher and a ring.
    g.tube({-1.9f,.98f,.60f},{1.55f,1.02f,.64f},.018f,Wood,7);
    for (float x:{-1.6f,-.2f,1.1f}) g.box({x,1.00f,.575f},{.03f,.06f,.07f},Iron);
    cushion(g,{.02f,-.74f,Deck+.17f},{.46f,.30f,.32f},.03f,Mat{0xe7e9e6,.45f},1);
    cushion(g,{.02f,-.74f,Deck+.35f},{.48f,.32f,.06f},.02f,paint,1);
    g.tube({-.38f,.86f,Deck},{-.38f,.86f,Deck+.38f},.06f,Mat{0xc02a1f,.35f},12);
    g.cone({-.38f,.86f,Deck+.38f},{-.38f,.86f,Deck+.45f},.05f,.018f,Iron,10);
    bar(g,[&](float t) {return V3{2.05f+.02f*t,-.42f,.075f+Deck}+V3{dir(4*Tau*t)*lerp(.16f,.08f,t),.03f*t};},40,.013f,.013f,Rope,5);
    // Horn, switches by the driver's knee and his thermos.
    g.cone({.17f,-.24f,1.49f},{.30f,-.24f,1.49f},.022f,.055f,Pipe,12);
    g.box({.03f,.27f,2.05f},{.05f,.05f,.13f},Iron);
    for (int i=0;i<3;++i) g.tube({.004f,.27f,2.01f+.04f*float(i)},{-.016f,.27f,2.012f+.04f*float(i)},.007f,i==2 ? lit(0xff3a22,2) : Pipe,6);
    g.tube({-.16f,-.29f,1.583f},{-.16f,-.29f,1.80f},.040f,Mat{0x2f5d3a,.4f},12);
    g.tube({-.16f,-.29f,1.80f},{-.16f,-.29f,1.85f},.034f,Pipe,12);
    // Name on both sides.
    const bool pale=(paint.color>>8&255)>120;
    const Mat ink=pale ? Mat{0x1b2027,.5f} : Mat{0xf1eee2,.5f};
    for (float s:{-1.f,1.f}) lettering(g,"EVERGLADES",-.55f,.17f,ink,s,[](float x,float up) {
        const float t=clamp(.32f+up/.60f,0,1),z0=bottom(x)+.09f;
        return V3{x,lerp(beam(x)-.02f,beam(x)+.03f,t),lerp(z0,gunwale(x),t)};
    },.012f);
    for (float s:{-1.f,1.f}) lettering(g,"FL 2096 PS",1.42f,.105f,ink,s,[](float x,float up) {
        const float t=clamp(.40f+up/.55f,0,1),z0=bottom(x)+.09f*(1-smooth(2.2f,Bow,x));
        return V3{x,lerp(beam(x)-.02f,beam(x)+.03f,t),lerp(z0,gunwale(x),t)};
    },.012f);
}

} // namespace

void airboat(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh right;
    Geo half{right};
    // Olive drab is dull. The other liveries shine as they come.
    hullShell(half,paint,detail);
    stands(out,half,g,paint,detail);
    engine(half,g,paint,detail);
    cage(out,half,g,paint,detail);
    gear(half,g,paint,detail);
    mirrorBody(g,right);
}

} // namespace night

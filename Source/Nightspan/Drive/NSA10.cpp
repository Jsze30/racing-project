#include "NSAircut.h"

// Stations taken from a three-view drawing. A straight wing, two fans high on the back and a gun the whole hull is built around.
namespace night {
namespace {
using namespace airwork;

constexpr Mat Chalk{0xc6cbc8,.5f,.12f},Chrome=steel(0xdde4e5,.14f),Primer{0xa7ad96,.68f,.1f},Hollow{0x0a0d10,.9f},Gun=steel(0x35393c,.42f);
struct Shape {int d; int operator()(int near,int middle,int far) const {return d==0 ? near : d==1 ? middle : far;}};

// ---- Hull
Ring rib(float x) {
    const float half=section(x,{{-7.92f,.02f},{-7.8f,.20f},{-7.6f,.32f},{-7.15f,.40f},{-6.3f,.45f},{-5,.51f},{-3.4f,.60f},{-1.7f,.66f},{0,.68f},
                                {5.8f,.68f},{6.25f,.67f},{6.67f,.64f},{7.09f,.575f},{7.51f,.465f},{7.8f,.33f},{7.97f,.19f},{8.05f,.03f}});
    const float top=section(x,{{-7.92f,2.44f},{-7.8f,2.60f},{-7.6f,2.69f},{-7.15f,2.79f},{-5.4f,2.92f},{-1.7f,3.12f},{0,3.24f},{1.2f,3.31f},{2.5f,3.38f},
                               {3.43f,3.41f},{4.2f,3.29f},{5.35f,3.12f},{6.1f,2.98f},{6.62f,2.87f},{7.09f,2.72f},{7.51f,2.55f},{7.8f,2.40f},{7.97f,2.26f},{8.05f,2.06f}});
    const float low=section(x,{{-7.92f,2.38f},{-7.8f,2.19f},{-7.6f,2.06f},{-7.15f,1.98f},{-5.47f,1.96f},{-3.8f,1.88f},{-2.12f,1.80f},{0,1.70f},{2.5f,1.62f},
                               {6.25f,1.58f},{7.09f,1.62f},{7.51f,1.69f},{7.8f,1.78f},{7.97f,1.89f},{8.05f,2.03f}});
    return {half,top,lerp(low,top,.50f),low,section(x,{{-7,2.05f},{-4,2.25f},{0,2.75f},{6,2.75f},{7.4f,2.3f},{8,2.f}})};
}
const auto body=loft(rib);

// ---- Wing. s is metres from the centre line.
constexpr float Kink=2.93f,Tip=8.8f;
float lead(float s) {
    const float straight=s<Kink ? 1.38f : lerp(1.32f,.74f,(s-Kink)/5.49f);
    return s<8.3f ? straight : lerp(-.55f,straight,std::sqrt(std::max(0.f,1-(s-8.3f)*(s-8.3f)/.2505f)));
}
float trail(float s) {return s<Kink ? -1.66f : lerp(-1.66f,-1.33f,std::min(1.f,(s-Kink)/5.49f));}
float rise(float s) {return 1.97f+.1228f*std::max(0.f,s-Kink)-.30f*smooth(8.32f,8.82f,s);}
V3 aero(float s,float v,float side) {
    const float depth=s<Kink ? .49f : s<8.3f ? lerp(.47f,.28f,(s-Kink)/5.37f) : .28f*std::sqrt(std::max(.02f,1-(s-8.3f)*(s-8.3f)/.255f));
    return airfoil({lead(s),s,rise(s)},lead(s)-trail(s),depth,{1,0},v,side,.6f);
}
V3 tailplane(float s,float v,float side) {
    return airfoil({-5.83f,s,2.27f},s<2.5f ? 1.90f : 1.90f-.5f*(s-2.5f),.20f,{1,0},v,side);
}
constexpr float FinY=2.87f;
V3 finskin(float z,float v,float side) {
    const float front=-5.58f-.163f*(z-1.98f)-.38f*(1-std::sqrt(1-sat((1.98f-z)/.43f)*sat((1.98f-z)/.43f)*.96f))-.30f*(1-std::sqrt(1-sat((z-4.36f)/.27f)*sat((z-4.36f)/.27f)*.96f));
    const float rear=-7.76f+.17f*(z-2.04f);
    const float cap=std::sqrt(std::max(.02f,1-std::pow(std::max(sat((1.98f-z)/.43f),sat((z-4.36f)/.27f)),2.f)));
    return airfoil({front,FinY,z},front-rear,lerp(.27f,.15f,sat((z-1.98f)/2.4f))*cap,{0,1},v,side);
}

// ---- Pods that take the main wheels, and the engines.
V3 pod(float x,float v) { // v goes all the way round, from the top outward.
    const float half=section(x,{{-1.85f,.01f},{-1.4f,.15f},{-.6f,.27f},{.4f,.33f},{1.4f,.32f},{2.f,.245f},{2.28f,.15f},{2.42f,.01f}});
    const float top=section(x,{{-1.85f,1.93f},{-.6f,2.08f},{1.2f,2.17f},{1.8f,2.06f},{2.2f,1.88f},{2.42f,1.69f}});
    const float low=section(x,{{-1.85f,1.90f},{-1.2f,1.72f},{-.45f,1.56f},{.4f,1.41f},{1.f,1.34f},{1.7f,1.31f},{2.2f,1.45f},{2.42f,1.66f}});
    const V2 d=dir(Tau*v);
    return {x,2.59f+half*d.y,lerp(low,top,.5f)+.5f*(top-low)*d.x};
}
V3 around(float x,float r,float a) {
    const V2 d=dir(Tau*a);
    return {x,1.45f+r*d.y,lerp(3.02f,3.17f,(x+4.7f)/3.33f)+r*d.x};
}
float girthAt(float x) {return section(x,{{-4.72f,.525f},{-4.6f,.565f},{-4.25f,.70f},{-3.8f,.768f},{-2.4f,.772f},{-1.7f,.755f},{-1.45f,.715f},{-1.37f,.665f}});}
V3 cowl(float x,float a) {return around(x,girthAt(x),a);}

// ---- Canopy. v runs from the crown to the sill.
V3 bubble(float x,float v) {
    const float half=section(x,{{3.40f,.30f},{4,.42f},{4.8f,.465f},{5.4f,.46f},{6.1f,.41f},{6.66f,.33f}});
    const float top=section(x,{{3.40f,3.45f},{3.9f,3.62f},{4.5f,3.77f},{5.07f,3.81f},{5.61f,3.73f},{6.1f,3.37f},{6.66f,2.86f}});
    const float sill=section(x,{{3.40f,3.30f},{5.35f,3.02f},{6.66f,2.74f}});
    const float a=.5f*Pi*v;
    return {x,v==0 ? 0.f : half*std::pow(std::sin(a),.88f),sill+(top-sill)*std::pow(std::max(0.f,std::cos(a)),.88f)};
}

void hull(Mesh& half,Mat paint,int detail) {
    const Shape n{detail};
    Geo g{half};
    for (auto [a,b,steps] : {std::tuple{-7.92f,-7.15f,n(9,3,1)},{-7.15f,3.4f,n(18,5,2)},{3.4f,6.6f,n(12,4,1)},{6.6f,8.05f,n(16,6,2)}})
        skin(g,paint,steps,n(26,8,4),[&](float u,float v){return body(lerp(a,b,u),v);});
    skin(g,paint,1,n(26,8,4),[&](float u,float v){const V3 p=body(8.05f,v); return lerp(p,V3{8.06f,0,rib(8.05f).mid},u);});
    if (detail==0) {
        const Mesh deck=carve(half,prism(2,{{3.85f,-.1f},{6.2f,-.1f},{6.2f,.37f},{3.85f,.37f}}),Up);
        bay(g,deck,Up*-.85f,Mat{0x2a3134,.7f},Mat{0x15191c,.8f});
        for (float s : {.27f}) g.box({5.05f,s+.03f,2.72f},{1.5f,.12f,.5f},Mat{0x31383b,.6f,.1f}); // Consoles beside the seat.
        g.quad({5.82f,0,3.06f},{5.82f,.14f,3.06f},{5.66f,.14f,3.44f},{5.66f,0,3.44f},clear(40));
        g.tube({5.84f,.14f,3.05f},{5.66f,.14f,3.44f},.011f,Dark,6);
    }
    Mesh top;
    skin({top},paint,n(30,10,3),n(14,6,2),[&](float u,float v){return bubble(lerp(3.4f,6.66f,u),v);});
    skin({top},paint,1,n(14,6,2),[&](float u,float v){const V3 p=bubble(3.4f,v); return V3{p.x,p.y*u,lerp(3.36f,p.z,u)};});
    const auto window=[&](std::vector<Side> hole) {
        Mesh piece=carve(top,hole,{},painted);
        if (detail==0) eachRim(piece,[&](const Vertex& a,const Vertex& b) {
            const V3 in=a.n*-.025f,wide=unit(cross(a.n,b.p-a.p))*.016f;
            g.quad(a.p+a.n*.004f,b.p+b.n*.004f,b.p+wide+b.n*.004f,a.p+wide+a.n*.004f,Mat{0x2a2c2c,.6f});
            g.quad(a.p,b.p,b.p+in,a.p+in,Ink);
        });
        finish(piece,detail ? glass(0x18242a,.6f) : clear(60));
        half.append(piece);
    };
    if (detail<2) {
        window(prism(2,{{6.52f,-.1f},{5.86f,-.1f},{5.86f,.155f},{6.52f,.155f}}));
        auto side=prism(1,{{5.62f,3.07f},{5.86f,3.70f},{6.52f,2.93f},{6.5f,2.88f}});
        side.push_back({{0,1,0},.205f});
        window(side);
    }
    window(prism(1,{{3.62f,3.36f},{5.44f,3.10f},{5.73f,3.95f},{3.62f,3.95f}}));
    if (detail==0) lining(g,top,.02f,Mat{0x2a2c2c,.6f});
    half.append(top);
    // Shoulder between the hull and each engine.
    const Fin pylon{{-1.72f,.42f,2.86f},{-2.05f,1.12f,3.08f},3.5f,2.5f,.50f,.40f};
    wing(g,pylon,n(8,3,1),n(16,7,3),paint,paint);
    // Roots of the wing.
    if (detail<2) {
        const auto fillet=[&](float side) {
            skin(g,paint,n(18,8,1),n(6,3,1),[&](float u,float v) {
                const float x=lerp(-2.35f,1.62f,u),grow=std::sqrt(std::max(0.f,std::sin(Pi*sat((x+2.35f)/3.97f))));
                const float share=chordwise(sat((1.38f-x)/3.04f));
                const V3 w=aero(.74f+.12f*grow,share,side),h=body(x,girth(rib(x),w.z+side*.22f*grow));
                const V3 c{x,h.y-.01f,w.z};
                const V3 a=h-V3{0,.012f,0},b=w-Up*(side*.006f);
                return lerp(lerp(a,c,v),lerp(c,b,v),v);
            },side<0);
        };
        fillet(1);
        fillet(-1);
    }
    if (detail) return;
    const auto at=[&](float x,float z){return V2{x,girth(rib(x),z)};};
    for (float x : {7.12f,6.68f}) groove(g,body,false,{{x,0},{x,1}},.018f);
    for (float x : {6.2f,5.5f,4.5f,3.9f}) groove(g,body,false,{at(x,2.72f),{x,1}},.018f);
    for (float x : {3.25f,2.1f,1.05f,-.55f,-2.1f,-3.6f,-5.83f,-6.9f}) groove(g,body,false,{{x,0},{x,1}},.018f);
    groove(g,body,false,{at(6.68f,2.62f),at(3.25f,2.64f),at(2.1f,2.64f)},.016f);
    groove(g,body,false,{at(6.2f,2.04f),at(3.25f,2.05f),at(2.1f,2.02f)},.016f);
    groove(g,body,false,{{3.25f,.17f},{-3.6f,.17f},{-5.83f,.2f}},.016f);
    groove(g,body,false,{{6.6f,.88f},{2.1f,.88f},{-5.83f,.86f}},.016f);
    groove(g,body,false,{at(5.5f,2.5f),at(5.1f,2.5f),at(4.75f,2.68f),at(4.5f,2.9f)},.016f);
    for (auto [x,z] : {std::pair{4.4f,2.97f},{3.72f,2.86f},{2.95f,2.78f},{2.35f,3.08f},{2.42f,2.52f},{3.05f,2.33f},{3.85f,2.0f},{4.25f,1.92f},{2.9f,1.95f},{2.45f,1.9f},{5.95f,2.35f},{6.35f,2.2f}}) {
        const V2 c=at(x,z);
        outline(g,body,false,c-V2{.075f,.016f},c+V2{.075f,.016f},.012f);
    }
    for (int i=0;i<5;++i) { // Footholds and vents behind the gun bay.
        const V2 c=at(3.45f,1.92f+.17f*i);
        overlay(g,Ink,body,false,c-V2{.05f,.004f},c+V2{.05f,.004f},1,1,.008f);
    }
    for (float x : {6.63f,3.3f,2.06f,-.6f,-3.55f,-5.88f}) rivets(g,body,false,{x,.02f},{x,.98f},44,.0075f,tone(paint,.72f));
    for (float v : {.19f,.36f}) rivets(g,body,false,{3.2f,v},{-3.5f,v},60,.0075f,tone(paint,.72f));
    for (float u : {.012f,.985f}) rivets(g,bubble,false,{lerp(5.76f,5.9f,u),.05f},{5.62f,.92f},12,.008f,tone(paint,.6f),.006f);
    groove(g,bubble,false,{{3.55f,.95f},{5.5f,.95f}},.016f);
}

void wings(Aircraft& plane,Mesh& half,Mat paint,int detail) {
    const Shape n{detail};
    Geo g{half};
    const int chord=n(14,5,2);
    const Mat inside=detail ? tone(paint,.8f) : Primer;
    constexpr float flap=.655f,ail=.635f;
    if (detail==2) {
        panelled(g,aero,.5f,Kink,1.f,1,3,paint,paint);
        panelled(g,aero,Kink,8.3f,1.f,1,3,paint,paint);
        panelled(g,aero,8.3f,Tip-.002f,1.f,2,3,paint,paint);
    } else {
        panelled(g,aero,.5f,.86f,1.f,1,chord,paint,paint);
        panelled(g,aero,.86f,2.72f,flap,n(3,1,1),chord,paint,paint,inside);
        panelled(g,aero,2.72f,Kink,1.f,1,chord,paint,paint);
        panelled(g,aero,Kink,3.0f,1.f,1,chord,paint,paint);
        panelled(g,aero,3.0f,4.98f,flap,n(3,1,1),chord,paint,paint,inside);
        panelled(g,aero,4.98f,5.13f,1.f,1,chord,paint,paint);
        panelled(g,aero,5.13f,8.f,ail,n(4,1,1),chord,paint,paint,inside);
        panelled(g,aero,8.f,Tip-.002f,1.f,n(11,4,1),chord,paint,paint);
        const auto top=[](float s,float v){return aero(s,v,1);};
        const auto low=[](float s,float v){return aero(s,v,-1);};
        for (auto [a,b] : {std::pair{.86f,2.72f},{3.f,4.98f}}) {
            Geo f=control(plane,aero,a,b,flap,{.flap=-.55f},n(4,1,1),n(8,3,1),paint,paint);
            if (!detail) for (float w : {.78f,.9f}) groove(f,top,false,{{a+.05f,chordwise(w)},{b-.05f,chordwise(w)}},.014f);
            mirrorPart(plane);
        }
        // The ailerons are split along their middle and open like a clam to brake.
        const auto middle=[](float s,float v){return (aero(s,v,1)+aero(s,v,-1))*.5f;};
        for (float side : {1.f,-1.f}) {
            const auto shell=[&](float s,float v,float face){return face==side ? aero(s,v,side) : lerp(middle(s,v),aero(s,v,side),.05f);};
            Geo f=control(plane,shell,5.13f,8.f,ail,{.aileron=.36f,.brake=side*.95f},n(5,1,1),n(8,3,1),side>0 ? paint : inside,side>0 ? inside : paint);
            if (!detail) {
                const auto skinned=[&](float s,float v){return aero(s,v,side);};
                for (float s : {5.9f,6.65f,7.35f}) groove(f,skinned,side<0,{{s,chordwise(.70f)},{s,chordwise(.985f)}},.014f);
                for (int i=0;i<9;++i) { // Ribs on the inner face, seen while it is open.
                    const float s=lerp(5.3f,7.85f,i/8.f);
                    const auto inner=[&](float a,float v){return shell(a,v,-side);};
                    groove(f,inner,side>0,{{s,chordwise(.71f)},{s,chordwise(.97f)}},.03f,Pale,.008f);
                }
            }
            mirrorPart(plane);
        }
        if (!detail) {
            for (float s : {1.5f,2.72f,3.02f,4.2f,5.06f,6.1f,7.1f,8.02f}) {
                groove(g,top,false,{{s,.02f},{s,chordwise(.62f)}},.016f);
                groove(g,low,true,{{s,.02f},{s,chordwise(.62f)}},.016f);
            }
            for (float c : {.12f,.40f}) for (bool under : {false,true}) {
                const auto p=[&](float s,float v){return aero(s,v,under ? -1.f : 1.f);};
                groove(g,p,under,{{.9f,chordwise(c)},{Kink-.03f,chordwise(c)}},.016f);
                groove(g,p,under,{{Kink+.03f,chordwise(c)},{8.02f,chordwise(c)}},.016f);
                rivets(g,p,under,{3.f,chordwise(c+.025f)},{7.9f,chordwise(c+.025f)},52,.0075f,tone(paint,.72f));
            }
            for (float s : {1.75f,3.9f,5.6f,6.8f}) pane(g,top,false,{s,chordwise(.27f)},{.085f,.055f},tone(paint,.62f),14,.007f);
            for (float s : {5.45f,6.3f,7.2f}) { // Fairings over the aileron's jacks.
                const V3 p=aero(s,chordwise(.60f),1);
                lathe(g.local(p+Up*.005f+V3{.25f,0,0}),paint,8,8,[&](float u){return V2{-.5f*u,.045f*std::sqrt(sat(4*u*(1-u)))+.001f};},true);
            }
            for (int i=0;i<4;++i) {
                const V3 e=aero(8.1f+.14f*i,1,1);
                g.tube(e,e-V3{.2f,0,.01f},.006f,Ink,4,false);
            }
        }
    }
    // Wheel pods, open below for the wheel that never goes in all the way.
    Mesh pods;
    skin({pods},paint,n(26,8,3),n(24,9,5),[&](float u,float v){return pod(lerp(-1.85f,2.42f,u),v);});
    if (detail<2) {
        const Mesh mouth=carve(pods,prism(2,{{-.12f,2.41f},{2.02f,2.41f},{2.02f,2.77f},{-.12f,2.77f}}),-Up);
        bay(g,mouth,Up*.44f,Primer,Primer);
    }
    half.append(pods);
    // Pylons, bare except for their hooks.
    if (detail<2) for (auto [s,x,drop] : {std::tuple{1.65f,.95f,.30f},{3.63f,.85f,.30f},{4.82f,.72f,.28f},{5.95f,.6f,.27f}}) {
        const float z=rise(s)-.12f,reach=x-lerp(lead(s),trail(s),.60f)+.1f; // Up into the wing, and clear of the flaps.
        const Fin f{{x,s,z+.07f},{x-.05f,s,z-.14f-drop},reach-.1f,reach,.11f,.10f};
        // Its span runs downward, so the sides trade places.
        wing(g,f,1,n(9,3,1),paint,paint);
        skin(g,tone(paint,.8f),n(9,3,1),1,[&](float c,float t){return lerp(f(1,c,1),f(1,c,-1),t);},true);
        if (!detail) for (float a : {-.27f*reach,-.77f*reach}) for (float side : {-1.f,1.f}) {
            const V3 p{x+a,s,z-.16f-drop};
            g.beam(p,p+V3{0,side*.12f,-.05f},.05f,.03f,Gun);
            g.tube(p+V3{0,side*.12f,-.05f},p+V3{0,side*.12f,-.10f},.014f,Gun,6);
        }
    }
}

void engines(Mesh& half,Mat paint,int detail) {
    const Shape n{detail};
    Geo g{half};
    const int sides=n(36,12,6);
    skin(g,paint,n(18,5,2),sides,[&](float u,float v){return cowl(lerp(-4.72f,-1.37f,u),v);});
    if (detail<2) skin(g,tone(paint,1.12f),n(8,3,1),sides,[&](float u,float v) {
        const float a=Pi*(1-u);
        return around(-1.37f+.075f*std::sin(a),.6175f+.0475f*std::cos(a),v);
    },true);
    const auto inward=[&](float a,float ra,float b,float rb,Mat m,int steps) {
        skin(g,m,steps,sides,[&](float u,float v){return around(lerp(a,b,u),lerp(ra,rb,smooth(0,1,u)),v);},true);
    };
    inward(-2.25f,.51f,-1.37f,detail==2 ? .665f : .57f,Mat{0x59636a,.5f,.2f},n(6,2,1));
    skin(g,Hollow,1,sides,[&](float u,float v){return around(-2.25f,.51f*u+.001f,v);},true);
    if (detail<2) {
        const int blades=n(24,10,0);
        for (int i=0;i<blades;++i) for (int k=0;k<n(3,1,1);++k) {
            const float r0=lerp(.15f,.505f,k/float(n(3,1,1))),r1=lerp(.15f,.505f,(k+1)/float(n(3,1,1)));
            const auto at=[&](float r,float t){const float twist=lerp(.55f,1.05f,(r-.15f)/.355f); return around(-2.22f+.13f*t*std::cos(twist)+.02f,r,(i+t*.95f*std::sin(twist)+(r-.15f)*.25f)/blades);};
            g.quad(at(r0,1),at(r1,1),at(r1,0),at(r0,0),steel(0x4d565d,.3f));
        }
        skin(g,Gun,n(8,3,1),n(20,8,1),[&](float u,float v){return around(-2.12f+.27f*u,.16f*std::sqrt(std::max(0.f,1-u*u))+.001f,v);});
        if (!detail) skin(g,Pale,3,12,[&](float u,float v){return around(-1.96f+.115f*u,.075f*std::sqrt(std::max(0.f,1-u*u))+.001f,v);});
    }
    // Bypass duct around the hot core and its plug.
    inward(-4.72f,.505f,-4.05f,.60f,Gun,n(3,1,1));
    skin(g,steel(0x23272a,.6f),1,sides,[&](float u,float v){return around(-4.72f,lerp(.505f,.525f,u),v);});
    skin(g,Hollow,1,sides,[&](float u,float v){return around(-4.05f,lerp(.60f,0.f,u),v);});
    skin(g,Hot,n(5,2,1),n(28,12,6),[&](float u,float v){return around(lerp(-4.92f,-4.05f,u),lerp(.30f,.44f,u),v);});
    if (detail<2) {
        skin(g,Hollow,2,n(28,12,1),[&](float u,float v){return around(lerp(-4.92f,-4.4f,u),lerp(.28f,.31f,u),v);},true);
        skin(g,Hollow,1,n(28,12,1),[&](float u,float v){return around(-4.4f,lerp(.31f,0.f,u),v);});
        skin(g,Hot,1,n(28,12,1),[&](float u,float v){return around(-4.92f,lerp(.28f,.30f,u),v);});
        skin(g,steel(0x6d6258,.4f),n(8,3,1),n(20,8,1),[&](float u,float v){return around(lerp(-5.12f,-4.4f,u),.17f*std::sqrt(u)+.002f,v);});
    } else skin(g,Hot,1,6,[&](float u,float v){return around(-4.92f,lerp(.30f,0.f,u),v);});
    if (detail) return;
    for (float x : {-1.62f,-1.95f,-2.45f,-3.3f,-3.85f}) groove(g,cowl,false,{{x,0},{x,.5f},{x,1}},.018f);
    for (float a : {.20f,.5f}) groove(g,cowl,false,{{-1.95f,a},{-3.85f,a}},.018f);
    for (float x : {-1.66f,-3.81f}) rivets(g,cowl,false,{x,0},{x,1},48,.0075f,tone(paint,.72f));
    outline(g,cowl,false,{-2.6f,.27f},{-3.1f,.36f},.014f);
    for (float a : {.08f,.32f,.62f}) {
        overlay(g,Hollow,cowl,false,{-3.62f,a-.012f},{-3.45f,a+.012f},1,1,.007f);
        groove(g,cowl,false,{{-3.45f,a-.014f},{-3.45f,a+.014f}},.03f,tone(paint,.8f),.03f);
    }
}

void tail(Aircraft& plane,Mesh& half,Mat paint,int detail) {
    const Shape n{detail};
    Geo g{half};
    const int chord=n(14,6,2);
    constexpr float hinge=.62f,rudder=.69f;
    if (detail==2) {
        panelled(g,tailplane,.2f,2.86f,1.f,1,2,paint,paint);
        panelled(g,finskin,1.56f,4.62f,1.f,3,2,paint,paint);
        return;
    }
    panelled(g,tailplane,.2f,.5f,1.f,1,chord,paint,paint);
    panelled(g,tailplane,.5f,2.72f,hinge,n(4,2,1),chord,paint,paint,Primer);
    panelled(g,tailplane,2.72f,2.88f,1.f,1,chord,paint,paint);
    panelled(g,finskin,1.555f,2.02f,1.f,n(8,4,1),chord,paint,paint);
    panelled(g,finskin,2.02f,4.36f,rudder,n(6,2,1),chord,paint,paint,Primer);
    panelled(g,finskin,4.36f,4.628f,1.f,n(7,3,1),chord,paint,paint);
    const auto top=[](float s,float v){return tailplane(s,v,1);};
    Geo e=control(plane,tailplane,.5f,2.72f,hinge,{.elevator=.42f},n(4,2,1),n(7,3,1),paint,paint);
    if (!detail) {
        groove(e,top,false,{{1.45f,chordwise(.66f)},{1.45f,chordwise(.98f)}},.014f);
        groove(e,top,false,{{1.45f,chordwise(.86f)},{2.6f,chordwise(.86f)}},.014f);
    }
    mirrorPart(plane);
    Geo r=control(plane,finskin,2.02f,4.36f,rudder,{.rudder=.42f},n(5,2,1),n(6,3,1),paint,paint);
    if (!detail) for (float side : {-1.f,1.f}) {
        const auto face=[&](float z,float v){return finskin(z,v,side);};
        for (float z : {2.9f,3.7f}) groove(r,face,side<0,{{z,chordwise(.73f)},{z,chordwise(.985f)}},.014f);
        groove(g,face,side<0,{{2.05f,chordwise(.18f)},{4.36f,chordwise(.18f)}},.016f);
        for (float z : {2.36f,3.f,3.66f,4.36f}) groove(g,face,side<0,{{z,.05f},{z,chordwise(.66f)}},.016f);
        rivets(g,face,side<0,{2.1f,chordwise(.21f)},{4.3f,chordwise(.21f)},30,.0075f,tone(paint,.72f));
        for (float w : {.36f,.62f}) pane(g,face,side<0,{1.98f,chordwise(w)},{.07f,.09f},Ink,8,.008f);
    }
    mirrorPart(plane);
    if (detail) return;
    for (float c : {.16f,.55f}) for (bool low : {false,true}) {
        const auto face=[&](float s,float v){return tailplane(s,v,low ? -1.f : 1.f);};
        groove(g,face,low,{{.5f,chordwise(c)},{2.72f,chordwise(c)}},.016f);
        rivets(g,face,low,{.55f,chordwise(c-.03f)},{2.65f,chordwise(c-.03f)},28,.0075f,tone(paint,.72f));
    }
    for (int i=0;i<3;++i) {
        const V3 e0=finskin(2.3f+i*.8f,1,1);
        g.tube(e0,e0-V3{.02f,0,0},.006f,Ink,4,false);
    }
}

// Seven barrels, their firing one on the centre line, so the cluster sits a little to port.
void cannon(Geo g,int detail) {
    const Shape n{detail};
    const V3 c{0,-.09f,1.70f};
    const auto at=[&](float x){return V3{x,c.y,c.z};};
    lathe(g.local({0,c.y,c.z}),Gun,n(6,3,1),n(24,10,6),[&](float u) {
        const float x=lerp(8.02f,6.9f,u);
        return V2{x,section(x,{{6.9f,.20f},{7.6f,.185f},{8.02f,.165f}})};
    },true);
    g.cone(at(8.02f),at(8.0201f),.165f,.165f,Hollow,n(24,10,6));
    if (detail==2) return g.tube(at(7.9f),at(8.26f),.12f,Gun,6);
    for (int i=0;i<7;++i) {
        const V2 d=dir(Tau*i/7)*.082f;
        const V3 off{0,d.x,d.y};
        g.tube(at(7.9f)+off,at(8.25f)+off,.031f,Gun,n(12,4,3));
        if (!detail) g.cone(at(8.2505f)+off,at(8.251f)+off,.019f,.019f,Hollow,10);
    }
    g.tube(at(7.9f),at(8.2f),.035f,Gun,8);
    if (detail) return;
    g.tube(at(8.15f),at(8.18f),.122f,Gun,24);
    g.tube(at(8.06f),at(8.08f),.118f,Gun,24);
}

void gear(Aircraft& plane,const Fittings& fit,int detail) {
    const Shape n{detail};
    const auto wheel=[&](Geo g,V3 at,float r,float w,float out) {
        if (detail==2) return g.tube(at-V3{0,.5f*w,0},at+V3{0,.5f*w,0},r,rubber(),8);
        tire(g,at,r,w,detail);
        if (detail) return;
        const V3 y{0,out,0};
        g.cone(at+y*(.5f*w),at+y*(.5f*w+.012f),.50f*r,.40f*r,Chalk,20,false);
        for (int i=0;i<8;++i) {
            const V2 d=dir(Tau*i/8)*(.31f*r);
            g.tube(at+y*(.40f*w)+V3{d.x,0,d.y},at+y*(.47f*w)+V3{d.x,0,d.y},.085f*r,Dark,8);
        }
        g.cone(at+y*(.36f*w),at+y*(.6f*w),.19f*r,.13f*r,Pale,12);
    };
    {
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{fit.nose,1.72f,{}});
        Geo g{leg.mesh};
        const V3 hub{0,0,fit.noseRadius-fit.nose.z};
        wheel(g,hub,fit.noseRadius,.2f,1);
        if (detail==2) g.tube(hub,{0,0,.1f},.07f,Chalk,4,false);
        else {
        for (float s : {-1.f,1.f}) g.beam(hub+V3{0,s*.135f,0},{0,s*.135f,.50f*hub.z},.07f,.035f,Chalk);
        g.beam({0,-.155f,.50f*hub.z},{0,.155f,.50f*hub.z},.1f,.07f,Chalk);
        g.tube(hub+V3{0,-.15f,0},hub+V3{0,.15f,0},.03f,Alloy,8);
        g.tube({0,0,.48f*hub.z},{0,0,.30f*hub.z},.05f,Chrome,n(12,6,4));
        g.tube({0,0,.34f*hub.z},{0,0,.1f},.075f,Chalk,n(14,7,4));
        if (detail<2) {
            g.tube({-.75f,0,.05f},{-.04f,0,.35f*hub.z},.035f,Chalk,8);
            g.beam({-.17f,0,.40f*hub.z},{-.05f,0,.30f*hub.z},.09f,.03f,Chalk);
            g.beam({-.17f,0,.40f*hub.z},{-.05f,0,.52f*hub.z},.09f,.03f,Chalk);
            for (auto [y,z] : {std::pair{.13f,.28f},{-.13f,.46f}}) {
                g.cone({.06f,y,z*hub.z},{.14f,y,z*hub.z},.045f,.075f,Dark,12);
                g.cone({.14f,y,z*hub.z},{.145f,y,z*hub.z},.066f,.066f,lit(0xfff6de,3),12);
            }
        }
        }
    }
    for (float side : {-1.f,1.f}) {
        const V3 pivot{.27f,side*fit.main.y,1.75f};
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{pivot,1.563f,{}});
        Geo g{leg.mesh};
        const V3 hub{-.27f,0,fit.mainRadius-pivot.z},in{0,-side*.19f,0};
        wheel(g,hub,fit.mainRadius,.26f,side);
        if (detail==2) {g.tube(hub+in,in*.5f,.085f,Chalk,4,false); continue;}
        const auto shock=[&](float t){return V3{hub.x*t,0,hub.z*t}+in*sat(1.6f*t);};
        g.tube(hub+V3{0,side*.05f,0},hub+in*1.15f,.05f,Alloy,10);
        g.tube(shock(1),shock(.5f),.055f,Chrome,n(14,7,4));
        g.tube(shock(.58f),shock(.05f)+Up*.04f,.085f,Chalk,n(16,8,4));
        g.tube(shock(1)-V3{0,0,.02f},shock(.88f),.085f,Chalk,n(14,7,4));
        g.tube({0,-.17f,0},{0,.17f,0},.06f,Chalk,10);
        g.tube({-.62f,-side*.05f,.02f},shock(.45f),.04f,Chalk,8);
        const V3 knee=shock(.68f)+V3{.21f,0,.05f};
        g.beam(knee,shock(.52f),.10f,.035f,Chalk);
        g.beam(knee,shock(.9f),.10f,.035f,Chalk);
        if (!detail) {
            g.tube(shock(.2f)+V3{.08f,.02f,0},shock(.95f)+V3{.07f,.03f,0},.011f,rubber(),6,false);
            g.tube(shock(.2f)+V3{-.08f,-.02f,0},shock(.95f)+V3{-.07f,-.03f,0},.011f,rubber(),6,false);
        }
        g.beam(shock(.12f)+V3{0,side*.13f,0},shock(.72f)+V3{0,side*.05f,0},.32f,.018f,plane.body.vertices[0].mat); // The leg's own door.
    }
}

float within(float x,float a,float b) {return std::min(x-a,b-x);}

// ---- Schemes. Every pattern is the distance inside it, in metres.
float wave(V3 p,float size,float shift) { // Soft blotches that run over every surface.
    const float a=p.x/size+shift,b=p.y/size*1.15f-shift*.7f,c=p.z/size*1.3f+.4f*shift;
    return size*.38f*(std::sin(1.9f*a+1.3f*std::sin(1.4f*b+c))+std::sin(2.3f*b+.9f*std::sin(1.7f*a)+c*1.2f)*.8f);
}
float oval(float x,float z,float cx,float cz,float a,float b,float tilt) {
    const V2 q=rotate({x-cx,z-cz},-tilt);
    return b*(1-std::sqrt(q.x*q.x/(a*a)+q.y*q.y/(b*b)));
}
float upperLip(float x) {return section(x,{{6.05f,2.20f},{6.5f,2.02f},{7.0f,1.97f},{7.5f,2.02f},{8.06f,2.13f}});}
float lowerLip(float x) {return section(x,{{6.05f,2.20f},{6.35f,1.92f},{6.8f,1.74f},{7.4f,1.70f},{8.06f,1.80f}});}
void sharkMouth(Aircraft& plane,RGB gum,RGB eye,int detail) {
    const float grain=detail==0 ? .10f : detail==1 ? .4f : 1.2f;
    const auto nose=[](V3 p){return p.x>5.8f && std::abs(p.y)<.8f && p.z<2.9f;};
    const Mat black{0x14161a,.5f,.1f,0,Surface::Paint},white{0xf0f0ea,.4f,.05f,0,Surface::Paint};
    const auto teeth=[&](float x,float pitch){const float t=x/pitch; return 1-std::abs(2*(t-std::floor(t))-1);};
    dye(plane.body,black,[&](V3 p,V3){return nose(p) ? std::min({upperLip(p.x)+.035f-p.z,p.z-lowerLip(p.x)+.035f,p.x-6.02f}) : -1.f;},grain);
    dye(plane.body,enamel(gum),[&](V3 p,V3){return nose(p) ? std::min(upperLip(p.x)-p.z,p.z-lowerLip(p.x)) : -1.f;},grain);
    if (detail==2) return;
    if (!detail) dye(plane.body,white,[&](V3 p,V3) {
        if (!nose(p) || p.x<6.2f) return -1.f;
        const float high=upperLip(p.x),low=lowerLip(p.x),gap=high-low,bite=teeth(p.x,.155f);
        const float top=std::min(high-.008f-p.z,p.z-(high-.62f*gap*bite)),floor=std::min(p.z-low-.008f,low+.34f*gap*teeth(p.x+.0775f,.155f)-p.z);
        return .55f*std::max(top,floor);
    },.6f*grain);
    dye(plane.body,black,[&](V3 p,V3){return nose(p) ? oval(p.x,p.z,7.02f,2.47f,.245f,.115f,-.32f) : -1.f;},grain);
    dye(plane.body,white,[&](V3 p,V3){return nose(p) ? oval(p.x,p.z,7.02f,2.47f,.215f,.088f,-.32f) : -1.f;},grain);
    if (detail) return;
    dye(plane.body,enamel(eye),[&](V3 p,V3){return nose(p) ? oval(p.x,p.z,7.06f,2.455f,.075f,.07f,0) : -1.f;},.6f*grain);
    dye(plane.body,black,[&](V3 p,V3){return nose(p) ? oval(p.x,p.z,7.07f,2.455f,.035f,.035f,0) : -1.f;},.5f*grain);
}
void scheme(Aircraft& plane,int livery,int detail) {
    const float grain=detail==0 ? .75f : detail==1 ? 2.2f : 9.f;
    const auto matte=[](RGB c){return Mat{c,.58f,.08f,0,Surface::Paint};};
    const auto finTip=[](float a){return [=](V3 p,V3){return std::abs(p.y)>2.6f && p.x<-5.4f ? p.z-a : -1.f;};};
    if (livery==0) { // Ghost grey with the famous mouth.
        dye(plane,matte(0x77838b),[](V3 p,V3 n) {
            if (n.z<-.25f && p.z<2.9f) return -1.f;
            return std::max(wave(p,3.4f,1.7f)-.2f,std::abs(p.y)<.72f && p.x>3 && p.x<7 && p.z>2.45f ? .3f : -1.f);
        },grain);
        dye(plane,matte(0x59646c),[](V3 p,V3 n){return n.z<-.45f && std::abs(p.y)<.6f && p.x>3.4f ? span(p.x,4.f,6.1f) : Nowhere;},grain);
        dye(plane,enamel(0x1d4f9a),finTip(4.33f),grain);
        sharkMouth(plane,0xa12622,0x15171b,detail);
    } else if (livery==1) { // Woodland greens and charcoal.
        dye(plane,matte(0x47523d),[](V3,V3){return 1.f;},grain);
        dye(plane,matte(0x2c3330),[](V3 p,V3){return wave(p,2.6f,.4f)-.12f;},grain);
        dye(plane,matte(0x6a7052),[](V3 p,V3){return wave(p,2.9f,4.1f)-.62f;},grain);
    } else if (livery==2) { // Kiln Freight's desert rat, mouth of a boar.
        dye(plane,matte(0xb79d72),[](V3,V3){return 1.f;},grain);
        dye(plane,matte(0x8a5f3e),[](V3 p,V3 n){return n.z<-.3f && p.z<2.9f ? -1.f : wave(p,2.9f,2.2f)-.28f;},grain);
        dye(plane,matte(0xd8c7a2),[](V3 p,V3 n){return n.z<-.3f && p.z<2.9f ? .5f : -1.f;},grain);
        dye(plane,enamel(0xe0932a),finTip(4.0f),grain);
        sharkMouth(plane,0x5b1f1a,0xe0a02a,detail);
    } else if (livery==3) { // Vesper night fighter.
        dye(plane,matte(0x24262b),[](V3,V3){return 1.f;},grain);
        const auto red=enamel(0xb3243a);
        dye(plane,red,[](V3 p,V3) {
            const float y=std::abs(p.y);
            if (y>2.6f && p.x<-5.4f) return span(p.z,3.62f,3.98f);
            return y<.75f ? p.x<4 ? span(p.x,-4.6f,-4.2f) : Nowhere : span(y,7.35f,7.75f);
        },grain);
        dye(plane,red,[](V3 p,V3){return len(V2{std::abs(p.y)-1.45f,p.z-3.13f})<.9f ? span(p.x,-1.62f,-1.2f) : Nowhere;},grain);
        sharkMouth(plane,0xb3243a,0xe8b03a,detail);
    } else { // Rimehook rescue: white with orange where it helps to be seen.
        dye(plane,enamel(0xe8e6de),[](V3,V3){return 1.f;},grain);
        dye(plane,enamel(0xdf5a1e),[](V3 p,V3) {
            const float y=std::abs(p.y);
            if (y>2.6f && p.x<-5.4f) return p.z-3.1f;
            if (len(V2{y-1.45f,p.z-3.1f})<.95f && p.x<-1.1f && y>.72f) return p.x+2.4f;
            return std::max(y-6.6f,y<.8f ? std::max(p.x-6.55f,within(p.x,.2f,2.1f)) : -1.f);
        },grain);
        for (float at : {6.4f,2.1f,0.f}) dye(plane,enamel(0x22405e),[=](V3 p,V3){return std::abs(p.y)<.8f ? span(p.x,at,at+.18f) : Nowhere;},grain);
        dye(plane,enamel(0x22405e),[](V3 p,V3) {
            const float y=std::abs(p.y);
            return y>2.6f && p.x<-5.4f ? span(p.z,2.88f,3.1f) : span(y,6.35f,6.6f);
        },grain);
    }
}
void markings(Aircraft& plane,int livery,int detail) {
    constexpr std::array<std::string_view,LiveryCount> number{"78-206","KW 41","KF 906","VN 13","RH 590"};
    const bool light=livery==1 || livery==3;
    const Mat ink=light ? Mat{0xb9bfb8,.6f} : Mat{0x20262a,.6f};
    Geo g{plane.body};
    for (float side : {-1.f,1.f}) for (float face : {-1.f,1.f}) {
        const float z=3.3f;
        V3 p=finskin(z,chordwise(.40f),face);
        p.y=side*p.y;
        const V3 out{0,-face*side,0},read{out.y,0,0};
        g.text(p+out*.012f,read,Up,number[std::size_t(livery)],.30f,ink,.62f);
    }
    if (detail) return;
    for (float side : {-1.f,1.f}) {
        const auto flank=[&](float x,float v){V3 p=body(x,v); p.y*=side; return p;};
        const auto deck=[&](float s,float v){V3 p=aero(s,v,1); p.y*=side; return p;};
        const auto at=[&](float x,float z){return V2{x,girth(rib(x),z)};};
        script(g,flank,side<0,at(2.75f,2.95f),{side*.085f,0},{0,-.045f},"RESCUE",Mat{0xa8352a,.6f},2,.012f);
        script(g,flank,side<0,at(-.9f,2.55f),{side*.15f,0},{0,-.085f},number[std::size_t(livery)].substr(0,2),ink,3,.012f);
        script(g,deck,side<0,{2.05f,chordwise(.16f)},{side*.06f,0},{0,-.03f},"NO STEP",ink,2,.012f);
        script(g,deck,side<0,{4.4f,chordwise(.56f)},{side*.07f,0},{0,-.03f},"NO STEP",ink,2,.012f);
        for (float r : {.115f,.055f}) pane(g,deck,side<0,{1.75f,chordwise(.40f)},{r,r},r>.1f ? Mat{0xa8352a,.6f} : Mat{0xd9d9d2,.6f},18,r>.1f ? .010f : .014f);
    }
    // Slipway for the tanker's boom, on top of the nose.
    for (float side : {-1.f,1.f}) {
        const auto deck=[&](float x,float v){V3 p=body(x,v); p.y*=side; return p;};
        outline(g,deck,side<0,{7.44f,0},{6.98f,.085f},.016f);
        overlay(g,tone(Pale,.8f),deck,side<0,{7.0f,.002f},{7.26f,.075f},3,2,.007f);
        groove(g,deck,side<0,{{7.58f,0},{7.58f,.16f}},.04f,Mat{0xe6e8e4,.5f},.012f);
        groove(g,deck,side<0,{{6.78f,0},{6.78f,.12f}},.04f,Mat{0xe6e8e4,.5f},.012f);
    }
}
void fixtures(Geo g,Mat paint) {
    const auto blade=[&](V3 at,float height,float chord,float sweep) { // Height below zero hangs.
        faired(g,at-Up*(.04f*std::copysign(1.f,height)),at+V3{-sweep,0,height},chord,.025f,Dark,10);
        g.ellipsoid(at+V3{-sweep,0,height},{.42f*chord,.012f,.012f},Dark,8,4);
    };
    blade({1.88f,0,rib(1.88f).top},.22f,.17f,.05f);
    blade({.85f,0,rib(.85f).top},.10f,.12f,.03f);
    blade({3.62f,0,rib(3.62f).low},-.22f,.07f,0);
    blade({-4.15f,0,rib(-4.15f).low},-.42f,.20f,.03f);
    blade({-4.75f,0,rib(-4.75f).low},-.28f,.12f,.16f);
    blade({-5.05f,0,rib(-5.05f).low},-.38f,.12f,.2f);
    for (float side : {-1.f,1.f}) { // Warning receivers in the nose and formation strips.
        for (auto [x,z] : {std::pair{7.72f,1.98f},{7.38f,2.16f}}) {
            const V3 p=body(x,girth(rib(x),z)),n=facing(body,x,girth(rib(x),z),false);
            const V3 q{p.x,side*p.y,p.z},m{n.x,side*n.y,n.z};
            g.cone(q-m*.03f,q+m*.045f,.062f,.05f,paint,16);
            g.cone(q+m*.045f,q+m*.047f,.035f,.035f,Hollow,14);
        }
        const auto flank=[&](float x,float v){V3 p=body(x,v); p.y*=side; return p;};
        const float v=girth(rib(1.f),2.55f);
        overlay(g,lit(0xb8d8a0,.5f),flank,side<0,{.4f,v-.012f},{1.6f,v+.012f},3,1,.012f);
    }
    // Pitot on the starboard tip, a slim boom.
    g.cone({.35f,8.38f,2.57f},{1.05f,8.38f,2.55f},.028f,.016f,Dark,10);
    g.tube({1.05f,8.38f,2.55f},{1.45f,8.38f,2.54f},.009f,Pale,8);
    g.cone({-7.9f,0,2.41f},{-8.02f,0,2.41f},.035f,.03f,Dark,10);
}

} // namespace

void a10(Aircraft& plane,Mat paint,int livery,int detail) {
    Mesh half;
    hull(half,paint,detail);
    wings(plane,half,paint,detail);
    engines(half,paint,detail);
    tail(plane,half,paint,detail);
    Geo g{plane.body};
    mirrorBody(g,half);
    if (detail<2) { // The nose wheel stands to starboard and leaves the middle to the gun.
        auto hole=prism(2,{{4.98f,.17f},{6.98f,.17f},{6.98f,.55f},{4.98f,.55f}});
        hole.push_back({-Up,-2.4f});
        const Mesh lid=carve(plane.body,hole,-Up,painted);
        bay(g,lid,Up*.5f,Primer,Primer,along(hole));
        leaf(bayDoor(plane,{6,.55f,body(6,girth(rib(6),1.6f)).z+.09f},{1,0,0},1.5f),lid,.02f,Chalk);
    }
    scheme(plane,livery,detail);
    if (detail<2) markings(plane,livery,detail);
    cannon(g,detail);
    if (!detail) fixtures(g,paint);
    if (detail<2) for (float side : {-1.f,1.f})
        g.ellipsoid({-.35f,side*(Tip-.035f),rise(8.74f)},{.13f,.035f,.05f},glass(side>0 ? 0x148367 : 0xb32c26,.36f),detail ? 6 : 12,detail ? 3 : 6);
    gear(plane,A10Fit,detail);
}

constinit const Fittings A10Fit{
    .lamp={5.32f,.335f,1.35f},.jets={{{-4.95f,1.45f,3.01f}}},.nozzle=.3f,
    .tip={-.35f,8.80f,2.38f},.tail={-8.02f,0,2.41f},
    .eye={5.0f,0,3.42f},.main={0,2.59f,1.75f},.noseRadius=.345f,.mainRadius=.5f,.halfWidth=.3f,
    .paint=0x98a4aa,.burner=0,.draw=a10,.muzzle={8.26f,0,1.70f},
    .nose={5.18f,.335f,1.75f},
    .coats={0x47523d,0xb79d72,0x24262b,0xe8e6de},
};

} // namespace night

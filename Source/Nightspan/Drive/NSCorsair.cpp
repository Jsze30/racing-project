#include "NSWarbird.h"

namespace night {
namespace {
using namespace warbird;

// F4U-4 from the three-view, 114 pixels to the metre. The origin lies under the main wheels with the tail up.
constexpr float Shaft=2.35f,Spin=1.92f,Firewall=.58f,Bulkhead=-3.08f,Arch=-2.25f,Hinge=-6.30f,Stern=-7.92f;
constexpr V3 Pivot{-.25f,1.88f,1.60f},Eye{-2.66f,0,3.30f};
constexpr float Tyre=.407f,Sweep=1.795f,Stance=12.6f;

Ring hull(float x) {
    return {section(x,{{Stern,.012f},{-7.7f,.082f},{-7.34f,.150f},{-6.32f,.300f},{-5.54f,.408f},{-4.21f,.525f},{-2.98f,.612f},{-1.64f,.675f},{-.48f,.705f},{Firewall,.700f}}),
            section(x,{{Stern,2.70f},{-7.7f,2.83f},{-6.23f,2.99f},{-5.46f,3.05f},{-4.2f,3.13f},{-3.08f,3.20f},{-1.64f,3.205f},{-.48f,3.140f},{Firewall,3.055f}}),
            section(x,{{Stern,2.655f},{-7,2.60f},{-5.5f,2.50f},{-3,2.43f},{-1.6f,2.40f},{Firewall,2.345f}}),
            section(x,{{Stern,2.61f},{-7.75f,2.47f},{-7.46f,2.375f},{-5.54f,2.02f},{-4.21f,1.84f},{-2.98f,1.70f},{-2,1.65f},{Firewall,1.625f}}),2.05f};
}
// Behind the seat the deck rises to the level of the hood and fades out toward the fin.
float hump(float x) {return section(x,{{-7.3f,0},{-6.23f,.075f},{-5.46f,.150f},{-3.77f,.285f},{Bulkhead,.325f}});}
const auto Drum=loft(hull);
V3 spine(float x,float v) {
    V3 p=Drum(x,v);
    if (p.z>2.6f) p.z+=hump(x)*(1-smooth(.02f,section(x,{{-6.3f,.26f},{-3,.47f}}),p.y));
    return p;
}

float mid(float s) {return section(s,{{0,2.27f},{.72f,1.965f},{1.45f,1.645f},{1.86f,1.585f},{2.28f,1.615f},{4.37f,1.955f},{5.5f,2.125f},{6.25f,2.255f}});}
Section wingAt(float s) {
    const float lead=section(s,{{0,.06f},{1.2f,.10f},{2.28f,.11f},{2.87f,.06f},{5.6f,-.12f},{5.85f,-.17f},{6.02f,-.28f},{6.15f,-.45f},{6.22f,-.62f},{6.25f,-.80f}});
    const float trail=section(s,{{0,-2.59f},{2.4f,-2.585f},{3.53f,-2.43f},{5.1f,-2.18f},{5.46f,-2.08f},{5.76f,-1.87f},{6.0f,-1.53f},{6.15f,-1.22f},{6.25f,-.84f}});
    const float slope=(mid(s+.04f)-mid(std::max(0.f,s-.04f)))/(s<.04f ? .04f+s : .08f);
    return {{lead,s,mid(s)},lead-trail,section(s,{{0,.42f},{2.28f,.415f},{4.37f,.275f},{5.5f,.205f},{6.0f,.135f},{6.18f,.07f},{6.25f,.012f}}),
            unit(V2{1,slope}),lerp(.03f,-.01f,sat(s/6)),.54f};
}
const Wing Main{wingAt};
const Wing Tailplane{[](float s) {
    const float lead=section(s,{{0,-6.27f},{2.08f,-6.61f},{2.32f,-6.72f},{2.46f,-6.88f},{2.52f,-7.03f},{2.54f,-7.12f}});
    const float trail=section(s,{{0,-7.73f},{2.0f,-7.50f},{2.25f,-7.43f},{2.45f,-7.27f},{2.54f,-7.14f}});
    return Section{{lead,s,2.81f},lead-trail,section(s,{{0,.165f},{2,.10f},{2.4f,.062f},{2.54f,.008f}})};
}};
const Wing Upright{[](float s) {
    const float lead=section(s,{{2.75f,-5.30f},{3.15f,-5.42f},{3.35f,-5.555f},{4.39f,-5.88f},{4.56f,-5.99f},{4.64f,-6.12f},{4.67f,-6.27f}});
    const float trail=section(s,{{2.75f,-7.72f},{2.90f,-7.50f},{3.0f,-7.27f},{3.08f,-7.175f},{4.19f,-6.96f},{4.42f,-6.84f},{4.58f,-6.63f},{4.67f,-6.36f}});
    return Section{{lead,0,s},lead-trail,section(s,{{2.75f,.18f},{3.3f,.185f},{4.4f,.11f},{4.6f,.06f},{4.67f,.008f}}),{0,1}};
}};

float under(V2 q) {return Main.height(q.y,q.x,-1);}
Path well() {return teardrop({-1.368f,1.88f},.455f,{Pivot.x,1.88f},.115f);}
// The mouths of the oil coolers fill the leading edge between the wheels and the body.
constexpr float In=.80f,Out=1.42f,Lip=.045f;
float mouth(float s) {const Section q=wingAt(s); return q.lead.x-Lip*q.chord;}

constexpr float sill(float x) {return lerp(.425f,.440f,sat((x-Bulkhead)/(Arch-Bulkhead)));}
V3 deckAt(float x,float y) {return {x,y,deck(hull(x),y)};}
V3 hood(float x,float v) {
    const float half=sill(x),foot=deck(hull(x),half)+.004f,a=.5f*Pi*sat(v);
    const float top=section(x,{{Bulkhead,3.530f},{-2.9f,3.590f},{-2.6f,3.650f},{-2.42f,3.655f},{Arch,3.625f}});
    return {x,v<=0 ? 0.f : half*(std::pow(std::sin(a),.88f)+.05f*std::sin(2*a)),foot+(top-foot)*std::pow(std::max(0.f,std::cos(a)),.80f)};
}

struct Look {
    Mat line,under,trim,second,text;
    std::string_view name,number;
};
Look look(int livery) {
    const Mat white=enamel(0xe8e8e2),black{0x15181a,.42f,.05f,0,Surface::Paint};
    switch (livery) {
        case 1: return {{0x27333b,.6f},{0xd5d9d6,.5f,.08f,0,Surface::Paint},enamel(0xeceae0),{0x6d8494,.55f,.08f,0,Surface::Paint},white,"LONG WAY HOME","23"};
        case 2: return {{0x8f8d85,.5f},enamel(0xc9302a),enamel(0xc9302a),enamel(0x1d2430),black,"HOT COPPER","57"};
        case 3: return {{0x7a5a14,.5f},black,black,white,black,"KILN QUEEN","8"};
        case 4: return {{0x130c18,.5f},enamel(0xd8a24a),enamel(0xd8a24a),enamel(0xb8486a),enamel(0xe9dcc4),"VESPERTINE","31"};
        default: return {{0x0e1728,.5f},enamel(0xe9b531),enamel(0xe9b531),white,white,"BENT WING CO","14"};
    }
}

Scheme scheme(const Look& l,int livery,int detail) {
    Scheme s;
    const auto put=[&](Mat m,Fields in){s.push_back({m,std::move(in)});};
    const Mat white=enamel(0xe8e8e2),black{0x15181a,.42f,.05f,0,Surface::Paint};
    const Field top=[](V3 p){return p.z-mid(std::abs(p.y))-.01f;},low=[](V3 p){return mid(std::abs(p.y))+.01f-p.z;};
    const Fields upper{beyond(.70f),top,behind(.6f),ahead(-3),below(2.6f)},lower{beyond(.60f),low,behind(.6f),ahead(-3)};
    const Fields body{within(.80f),[](V3 p){return std::max(p.z-2.05f,p.x-.55f)+.4f*sat(.72f-std::abs(p.y))+.2f;}};
    const Fields cowl{ahead(.56f),within(.9f)},flank{beyond(.05f),within(.82f),above(2.15f)},fin{above(2.95f),behind(-5.2f),within(.2f)};
    if (livery==0) {
        put(l.trim,cowl+Fields{ahead(1.40f)});
        put(l.trim,fin+Fields{above(4.36f)});
        for (const auto& w : {upper,lower}) {put(l.second,w+Fields{beyond(5.05f),within(5.17f)}); put(l.second,w+Fields{beyond(5.27f),within(5.39f)});}
    } else if (livery==1) { // Sea blue over grey over white.
        const auto wave=[](float base,float size){return [=](V3 p){return base+size*std::sin(2.1f*p.x+.4f)-p.z+section(p.x,{{-8,.30f},{-5,.16f},{-2,0},{2,-.05f}});};};
        put(l.second,{wave(2.72f,.05f),within(.8f)});
        put(l.under,{wave(2.16f,.05f),within(.8f)});
        put(l.under,lower);
        put(l.second,fin+Fields{above(3.35f),[](V3 p){return std::sin(1.7f*p.x+2.2f*p.z)+.55f;}});
        put(white,cowl+Fields{ahead(1.02f)});
        s.push_back({black,cowl+Fields{ahead(1.02f)},[](V3 p){return 4+(p.x-1.02f)/.17f;},[](V3 p){return 9+9*std::atan2(std::abs(p.y),p.z-Shaft)/Pi;}});
        put(white,fin+Fields{above(4.05f)});
        s.push_back({black,fin+Fields{above(4.05f)},[](V3 p){return (p.x+9)/.155f;},[](V3 p){return (p.z-4.05f)/.155f;}});
    } else if (livery==2) {
        put(l.trim,cowl);
        put(l.second,cowl+Fields{behind(.66f)});
        for (float g : {.05f,0.f}) if (g<=0 || detail<2) // A swept flash along the body.
            put(g>0 ? l.second : l.trim,flank+outline(aside,{{.62f,2.02f-g},{.62f,2.72f+g},{-3.2f,2.62f+g},{-7.6f,2.80f+.3f*g},{-3.4f,2.36f-g}}));
        for (const auto& w : {upper,lower}) {
            s.push_back({l.trim,w+Fields{beyond(2.34f)},[](V3 p){return 60+std::atan2(std::abs(p.y)-1.6f,p.x+3.1f)*8.5f;}});
            put(l.second,w+Fields{beyond(2.28f),within(2.36f)});
        }
        put(l.trim,fin+Fields{leftOf(aside,{-7.3f,3.35f},{-5.5f,3.85f})});
        put(l.second,fin+Fields{leftOf(aside,{-7.3f,3.35f},{-5.5f,3.85f}),leftOf(aside,{-5.5f,3.95f},{-7.3f,3.45f})});
    } else if (livery==3) {
        put(l.trim,cowl+Fields{ahead(1.36f)});
        s.push_back({l.trim,cowl+Fields{behind(1.36f)},[](V3 p){return 20+(p.x+.5f*(p.z-Shaft))/.20f;}}); // Hazard stripes.
        put(l.trim,body+Fields{leftOf(aside,{.56f,3.02f},{-6.4f,3.00f}),above(2.9f)});
        put(l.trim,fin+Fields{above(4.10f)});
        for (const auto& w : {upper,lower}) {
            put(l.trim,w+Fields{beyond(5.35f)});
            s.push_back({l.trim,w+Fields{beyond(4.55f),within(5.35f)},[](V3 p){return 40+(p.x+.9f*std::abs(p.y))/.26f;}});
        }
    } else {
        for (float g : {.045f,0.f}) {
            if (g>0 && detail==2) continue;
            const Mat m=g>0 ? l.trim : l.second;
            put(m,flank+outline(aside,{{.62f,2.22f-g},{.62f,2.44f+g},{-3.1f,2.60f+g},{-3.1f,2.30f-g}}));
            put(m,flank+outline(aside,{{-3.1f,2.30f-g},{-3.1f,2.60f+g},{-7.4f,2.82f}}));
            put(m,cowl+Fields{ahead(1.36f-g)});
        }
        for (const auto& w : {upper,lower}) for (float g : {.05f,0.f})
            put(g>0 ? l.trim : l.second,w+Fields{leftOf(spread,{-2.5f,5.0f-g},{.4f,3.9f-g}),leftOf(spread,{.4f,4.7f+g},{-2.5f,5.8f+g})});
        put(l.trim,fin+Fields{leftOf(aside,{-7.3f,4.05f},{-5.5f,4.25f})});
    }
    if (detail<2) {
        const int n=detail ? 8 : 24;
        const Mat ring=livery==3 ? black : livery==4 ? l.trim : livery==2 ? l.second : livery==1 ? Mat{0x223a52,.5f,.05f,0,Surface::Paint} : white;
        const Mat field=livery==0 ? enamel(0x1d2f55) : livery==4 ? enamel(0x2c1a36) : white;
        const Fields side{beyond(.03f),within(.75f)};
        const V2 at{-5.02f,2.56f};
        if (livery!=2) emblem(s,aside,at,{0,1},.29f,ring,field,side,n);
        if (livery!=2) emblem(s,plan,{-1.05f,4.10f},{1,0},.48f,ring,field,upper,n);
        for (float hand : {-1.f,1.f}) {
            const float width=l.number.size()>1 ? 1.42f : .6f,size=livery==2 ? .62f : .50f;
            const V2 where=livery==2 ? V2{-4.35f,2.56f} : V2{-3.95f,2.56f};
            if (livery==2) put(white,Fields{onSide(hand),beyond(.03f),within(.75f)}+disc(aside,where,.47f,n));
            figures(s,l.text,aside,{where.x-hand*.5f*width*size,where.y-.5f*size},{hand*size,0},{0,size},l.number,{onSide(hand),beyond(.03f),within(.75f)});
        }
    }
    if (detail) return s;
    s.push_back(shroud({-1.74f,.23f},{Arch,.44f},2.9f,deckAt));
    soot(s,aside,{.20f,1.88f},{-2.9f,2.04f},.44f,{beyond(.3f),within(.76f)},.93f,6);
    for (float y : {2.50f,2.68f,2.86f}) soot(s,spread,{.12f,y},{-.95f,y},.14f,upper,.94f,4);
    constexpr float w=.008f;
    const auto line=[&](Field f,Fields in,float width=w){s.push_back(groove(l.line,std::move(f),width,std::move(in)));};
    const Fields skinOnly{within(.72f),behind(.57f),ahead(-7.9f),below(3.54f)};
    for (float x : {.42f,-.48f,-1.20f}) line(ahead(x),skinOnly+Fields{above(2.35f)});
    for (float x : {-1.75f,-2.98f,-4.21f,-5.54f}) line(ahead(x),skinOnly+Fields{above(1.6f)});
    line(ahead(-3.77f),skinOnly+Fields{above(3.04f)});
    line(ahead(-7.0f),skinOnly+Fields{below(2.95f)});
    line(leftOf(aside,{.57f,2.80f},{-1.75f,2.84f}),skinOnly+Fields{ahead(-1.75f)});
    line(leftOf(aside,{-2.98f,3.02f},{-5.54f,2.88f}),skinOnly+Fields{behind(-2.98f),ahead(-6.3f)});
    line(leftOf(aside,{-5.54f,2.12f},{-7.9f,2.55f}),skinOnly+Fields{behind(-5.54f)});
    frame(s,l.line,aside,{{-1.32f,2.62f},{-1.70f,2.62f},{-1.70f,2.78f},{-1.32f,2.78f}},w,{within(.74f),beyond(.2f)});
    frame(s,l.line,aside,{{-5.58f,2.72f},{-5.78f,2.70f},{-5.78f,2.87f},{-5.58f,2.88f}},w,{within(.6f),beyond(.1f)});
    line(ahead(1.36f),cowl); // The nose ring of the cowl.
    line(within(.28f),{ahead(.80f),behind(1.36f),above(2.4f)});
    line(above(2.22f),{ahead(.80f),behind(1.36f),beyond(.3f)});
    for (const auto& [side,up] : {std::pair{upper,true},{lower,false}}) {
        line(beyond(2.285f),side,.016f);                            // Where the wing folds.
        line(ahead(-.78f),side+Fields{within(6.05f)});
        line(leftOf(spread,{-1.90f,.7f},{-1.90f,2.28f}),side+Fields{within(2.28f)});
        for (float y : {1.50f}) line(beyond(y),side+Fields{ahead(-1.9f),behind(-.2f)});
        for (float y : {4.38f,5.47f}) line(beyond(y),side+Fields{ahead(-.78f)});
        for (int i=0;i<8;++i) line(beyond(3.98f+.25f*i),side+Fields{behind(-.80f),within(5.85f)},.005f); // Ribs under the fabric.
        if (up) {
            frame(s,l.line,spread,{{-.80f,2.46f},{-.80f,3.72f},{-1.42f,3.72f},{-1.42f,2.46f}},w,side);
            for (float y : {2.88f,3.30f}) line(beyond(y),side+Fields{behind(-.80f),ahead(-1.42f)});
            put({0x2a2d2f,.9f},side+outline(spread,{{-1.92f,.74f},{-1.92f,1.10f},{-2.08f,1.10f},{-2.08f,.74f}}));
        } else for (float y : {2.50f,2.68f,2.86f}) put(Dark,side+outline(spread,{{-.98f,y-.03f},{-.98f,y+.03f},{-1.2f,y+.03f},{-1.2f,y-.03f}}));
    }
    for (int i=0;i<4;++i) line(above(3.32f+.27f*i),fin+Fields{behind(Hinge)},.005f);
    line(leftOf(aside,{-5.75f,3.1f},{-6.08f,4.1f}),fin+Fields{above(3.2f),below(4.1f)});
    line(above(4.1f),fin+Fields{ahead(Hinge+.05f)});
    const Fields tail{above(2.7f),below(2.92f),behind(-6.2f),beyond(.32f)};
    line(leftOf(spread,{-6.70f,.3f},{-6.88f,2.1f}),tail);
    for (float y : {.70f,1.10f,1.50f,1.90f}) line(beyond(y),tail+Fields{behind(-7.13f)},.005f);
    return s;
}

// Eighteen cylinders in two rows behind the gear case.
void engine(Geo g,int detail) {
    const Mat fins{0x70767a,.45f,.45f},grey{0x93a0a9,.42f,.2f},black{0x17191b,.55f};
    const Geo e=g.local({0,0,Shaft});
    lathe(e,grey,detail ? 4 : 14,detail ? 12 : 28,[](float u){return V2{section(u,{{0,.80f},{.35f,1.18f},{.6f,1.40f},{.85f,1.66f},{1,1.74f}}),section(u,{{0,.25f},{.35f,.25f},{.6f,.235f},{.85f,.13f},{1,.085f}})};});
    Geo m=e;
    m.cone({.74f,0,0},{.75f,0,0},.71f,.71f,Mat{0x0b0d0f,.9f},detail ? 14 : 32);
    for (int row=0;row<(detail ? 1 : 2);++row) for (int i=0;i<9;++i) {
        const V2 d=dir(Tau*(i+.5f*row)/9+.17f);
        const float x=row ? .90f : 1.22f;
        const auto at=[&](float r,float dx=0){return V3{x+dx,d.x*r,d.y*r};};
        if (detail) {m.tube(at(.22f),at(.60f),.085f,fins,6); continue;}
        m.tube(at(.22f),at(.60f),.070f,fins,10,false);
        for (int k=0;k<(row ? 3 : 5);++k) m.tube(at(.28f+(row ? .120f : .066f)*k),at(.296f+(row ? .120f : .066f)*k),.096f,fins,row ? 7 : 10);
        m.box(at(.615f),{.15f,.11f,.11f},grey);
        if (row) continue;
        const V2 q=right(d)*.045f;
        for (float s : {-1.f,1.f}) m.tube(at(.20f,.10f)+V3{0,q.x*s*.6f,q.y*s*.6f},at(.60f,.10f)+V3{0,q.x*s,q.y*s},.010f,black,6,false);
        m.tube(at(.27f,.16f),at(.50f,.09f),.006f,{0xa06a34,.5f,.4f},5,false); // Ignition lead.
    }
    if (!detail) {
        m.torus({1.39f,0,0},{1,0,0},.262f,.016f,Alloy,36,6);
        for (float s : {-1.f,1.f}) m.tube({1.42f,s*.10f,.14f},{1.58f,s*.10f,.14f},.040f,black,12);
    }
}

void cowling(Geo g,Mat paint,int detail) {
    const Geo e=g.local({0,0,Shaft});
    const int sides=detail==0 ? 24 : detail==1 ? 9 : 5;
    // Half a ring from crown to keel, its front rolled over the engine.
    const auto ring=[&](Mat m,int n,const auto& profile,bool inside=false) {
        skin(e,m,n,sides,[&](float u,float v){const V2 q=profile(u),d=dir(Pi*v); return V3{q.x,v<=0 || v>=1 ? 0.f : q.y*d.y,q.y*d.x};},inside);
    };
    ring(paint,detail==0 ? 13 : detail==1 ? 4 : 2,[](float u){
        const float x=lerp(.80f,1.70f,1-(1-u)*(1-u));
        return V2{x,x<1.36f ? section(x,{{.80f,.735f},{1.1f,.735f},{1.36f,.718f}}) : .555f+.163f*std::sqrt(std::max(0.f,1-(x-1.36f)*(x-1.36f)/(.34f*.34f)))};
    });
    ring(Mat{0x3a4247,.5f,.3f},detail==0 ? 8 : 2,[](float u){return V2{1.70f-.62f*u+.012f*std::sin(Pi*std::min(1.f,3*u)),u<.35f ? .555f-.045f*std::sin(.5f*Pi*u/.35f) : lerp(.51f,.66f,(u-.35f)/.65f)};});
    if (detail==2) ring(Dark,1,[](float u){return V2{1.40f,.60f*(1-u)+.001f};});
    // Cooling flaps, a little open.
    if (detail) ring(paint,1,[](float u){return V2{lerp(.56f,.80f,u),lerp(.752f,.735f,u)};});
    else for (int i=0;i<11;++i) {
        const float a=Pi*(i+.03f)/11,b=Pi*(i+.97f)/11;
        const auto lid=[&](float u,float v,float r){const V2 d=dir(lerp(a,b,v))*(lerp(.775f,.737f,u)+r); return V3{lerp(.565f,.805f,u),d.y,d.x};};
        skin(e,paint,2,3,[&](float u,float v){return lid(u,v,0);});
        skin(e,Alloy,2,3,[&](float u,float v){return lid(u,v,-.010f);},true);
        skin(e,Alloy,1,3,[&](float u,float v){return lid(0,v,-.010f*(1-u));},false);
    }
    // The chin inlet of the dash four.
    const auto chin=loft([](float x){return Ring{section(x,{{.5f,.06f},{.9f,.20f},{1.5f,.255f},{1.70f,.25f}}),1.80f,1.70f,section(x,{{.5f,1.62f},{.9f,1.575f},{1.5f,1.555f},{1.70f,1.575f}}),2.6f};});
    skin(g,paint,detail==0 ? 10 : 3,detail==0 ? 14 : 5,[&](float u,float v){return chin(lerp(.5f,1.70f,u),lerp(.42f,1.f,v));});
    if (detail==2) return;
    const int n=detail ? 5 : 14;
    const V3 c{1.70f,0,1.69f};
    const auto rim=[&](float v,float in,float x){const V3 p=chin(1.70f,v); return V3{x,p.y*(1-in),c.z+(p.z-c.z)*(1-in)};};
    skin(g,paint,detail ? 1 : 3,n,[&](float u,float v){return rim(v,.16f*u,1.70f+.012f*std::sin(Pi*u));});
    skin(g,Mat{0x0f1214,.8f},2,n,[&](float u,float v){return rim(v,.16f+.84f*u*u,1.70f-.45f*u);});
}

void canopy(Geo g,Mat paint,int detail) {
    const Mat glazing=detail ? glass(0x20313a) : clear(92);
    const int nx=detail==0 ? 14 : detail==1 ? 5 : 3,nv=detail==0 ? 14 : detail==1 ? 6 : 3;
    const auto shell=[&](Mat m,float a,float b,float c,float d,int nu,int n,float lift=0) {
        skin(g,m,nu,n,[&](float u,float v){V3 p=hood(lerp(a,b,u),lerp(c,d,v)); p.z+=lift*(1-lerp(c,d,v)); p.y*=1+lift; return p;});
    };
    shell(glazing,Bulkhead+.07f,Arch-.05f,0,.90f,nx,nv);
    shell(paint,Bulkhead+.07f,Arch-.05f,.90f,1,nx,2);
    shell(paint,Arch-.05f,Arch,0,1,1,nv);
    shell(paint,Bulkhead,Bulkhead+.07f,0,1,1,nv);
    if (!detail) { // The frame from the pilot's side.
        const auto lining=[&](float a,float b,float c,int nu,int n){skin(g,Dark,nu,n,[&](float u,float v){const V3 p=hood(lerp(a,b,u),lerp(c,1.f,v)); return V3{p.x,std::max(0.f,p.y-.007f),p.z-.006f*(1-lerp(c,1.f,v))};},true);};
        lining(Bulkhead+.07f,Arch-.05f,.90f,nx,1);
        lining(Arch-.05f,Arch,0,1,nv);
        lining(Bulkhead,Bulkhead+.07f,0,1,nv);
    }
    windscreen(g,{-1.68f,{-1.74f,.23f},Arch,.34f},deckAt,[](float v){return hood(Arch,v);},glazing,paint,detail,.016f);
}

void furniture(Geo g) {
    const Mat green{0x46543f,.62f,.1f},black{0x14171a,.6f};
    office(g,{-2.06f,0,2.93f},.34f,.27f,black);
    g.beam({-3.00f,0,2.62f},{-3.03f,0,3.44f},.46f,.02f,green);
    g.box({-2.995f,0,3.32f},{.06f,.24f,.13f},{0x3a2a20,.8f});
    g.tube({-2.20f,0,3.14f},{-2.20f,0,3.23f},.030f,black,10);
    g.quad({-2.21f,.05f,3.23f},{-2.21f,-.05f,3.23f},{-2.16f,-.05f,3.31f},{-2.16f,.05f,3.31f},glass(0x3b5a48,.3f));
    for (float s : {-1.f,1.f}) g.tube({-2.95f,s*.33f,3.02f},{-2.35f,s*.36f,3.02f},.018f,Alloy,6);
}

void legs(Aircraft& plane,Mat door,int detail) {
    const Mat strut{0x8f999d,.42f,.35f},chrome=steel(0xe2e8ea,.12f);
    {
        const V3 pivot{-5.72f,0,2.14f};
        constexpr float r=.162f;
        const float ground=6.23f*std::tan(radians(Stance));
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{pivot,-1.75f,{}});
        Geo g{leg.mesh};
        const V3 c{-.51f,0,ground+r-pivot.z},yoke=c+V3{.10f,0,.20f};
        warbird::wheel(g,c,r,.12f,detail);
        g.tube({0,0,.04f},yoke,.036f,strut,detail ? 5 : 12);
        if (!detail) g.tube({0,-.09f,0},{0,.09f,0},.024f,strut,8);
        if (detail<2) {
            for (float s : {-1.f,1.f}) g.beam(yoke+V3{0,s*.076f,.01f},c+V3{0,s*.076f,0},.034f,.014f,strut);
            g.box(yoke,{.07f,.17f,.035f},strut);
            g.tube({-.42f,0,.06f},yoke+V3{.02f,0,.04f},.018f,chrome,6);
            // The hook lies along the leg.
            g.tube({-.05f,.0f,-.07f},c+V3{-.22f,0,.12f},.014f,{0x2a2d30,.5f,.4f},6);
        }
    }
    for (float side : {-1.f,1.f}) {
        const Fold f=fold(Sweep,side);
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{{Pivot.x,side*Pivot.y,Pivot.z},f.angle,{},f.axis});
        Mesh half;
        Geo g{half};
        const V3 hub{-Pivot.x,.028f,Tyre-Pivot.z},root{0,.01f,0},knee=hub+V3{-.055f,-.015f,.50f};
        warbird::wheel(g,hub,Tyre,.215f,detail);
        const int n=detail==0 ? 16 : detail==1 ? 6 : 3;
        g.tube(root,lerp(root,knee,.80f),.078f,strut,n);
        g.tube(lerp(root,knee,.80f),knee,.055f,chrome,n);
        for (float s : {-1.f,1.f}) if (detail<2 || s>0) {
            g.tube(knee+V3{0,s*.03f,0},hub+V3{-.02f,s*.119f,.34f},.018f,strut,detail ? 5 : 10);
            g.beam(hub+V3{-.02f,s*.119f,.36f},hub+V3{0,s*.119f,-.02f},.075f,.020f,strut);
        }
        if (detail<2) g.tube(hub+V3{0,-.130f,0},hub+V3{0,.128f,0},.035f,strut,8);
        if (!detail) {
            const V3 a=lerp(root,knee,.76f),b=knee+V3{0,0,.0f},m=(a+b)*.5f+V3{-.17f,0,-.02f};
            g.beam(a,m,.05f,.018f,strut); g.beam(b,m,.05f,.018f,strut);
            g.tube(root+V3{-.02f,-.13f,0},root+V3{-.02f,.13f,0},.060f,strut,12);
            g.tube(root+V3{.075f,.04f,-.05f},hub+V3{-.02f,.16f,.30f},.009f,rubber(),6,false);
            g.torus(lerp(root,knee,.80f),unit(knee-root),.066f,.014f,Alloy,14,6);
        }
        if (detail<2) { // A panel on the leg closes the front of the well.
            const Geo shut=turned(g,{},V3{f.axis.x*side,f.axis.y,f.axis.z*side},f.angle).local(-Pivot);
            plate(shut,clipped(well(),{-.86f,0},{1,0}),under,.014f,door,strut);
        }
        leg.mesh=side<0 ? mirrored(std::move(half)) : std::move(half);
    }
}
} // namespace

void corsair(Aircraft& plane,Mat coat,int livery,int detail) {
    const Look l=look(livery);
    const Mat paint=livery ? coat : enamel(coat.color);
    const Path pit=well();
    const Mat hatch=livery==1 ? l.under : paint;
    Scheme cuts;
    if (detail<2) {
        for (const Path& p : {pit,flipped(pit)}) cuts.push_back({.in=outline(plan,p)+Fields{below(1.60f)},.hole=true});
        cuts.push_back({.in={beyond(In),within(Out),[](V3 p){return p.x-mouth(std::abs(p.y));},below(2.3f)},.hole=true});
        cuts.push_back({.in={within(.085f),ahead(-6.42f),behind(-5.58f),below(2.35f)},.hole=true});
    }
    if (!detail) cuts.push_back({.in={within(.34f),ahead(Bulkhead+.02f),behind(-2.02f),above(2.8f),below(3.24f)},.hole=true});
    {const Scheme coats=scheme(l,livery,detail); cuts.insert(cuts.end(),coats.begin(),coats.end());}

    Mesh half,body;
    Geo r{half},b{body};
    const int nv=detail==0 ? 20 : detail==1 ? 8 : 4;
    skin(r,paint,detail==0 ? 17 : detail==1 ? 5 : 3,nv,[&](float u,float v){return Drum(lerp(Bulkhead,Firewall,u),v);});
    skin(r,paint,detail==0 ? 21 : detail==1 ? 7 : 4,nv,[&](float u,float v){return spine(lerp(Stern,Bulkhead,u),v);});
    if (detail<2) skin(r,{0x46543f,.62f,.1f},1,nv/2,[&](float u,float v){return lerp(spine(Bulkhead,.5f*v),Drum(Bulkhead,.5f*v)-Up*.05f,u);});
    skin(r,Mat{0x0b0d0f,.9f},1,nv,[&](float u,float v){const V3 p=Drum(Firewall,v); return V3{Firewall,p.y*(1-u),lerp(p.z,Shaft,u)};});
    const auto wicks=[&](Geo g){if (!detail) for (float y : {4.4f,5.0f,5.55f}) g.tube(Main(y,1,1)+V3{.02f,0,0},Main(y,1,1)-V3{.13f,0,.004f},.003f,Dark,4,false);};
    lifting(plane,r,Main,{{.30f,.72f,In,1.12f,Out,1.72f,2.0f,2.28f,2.87f,4.37f,5.6f,5.85f,6.02f,6.13f,6.20f,6.235f,6.25f},
        {{.80f,1.56f,{-2.12f,-2.12f},{.flap=-.72f}},{1.60f,2.25f,{-2.12f,-2.12f},{.flap=-.72f}},{2.32f,3.47f,{-2.115f,-1.975f},{.flap=-.72f}},{3.53f,5.62f,{-1.95f,-1.715f},{.aileron=.32f},wicks}},
        detail ? .46f : .40f,12},paint,detail,cuts);
    lifting(plane,r,Tailplane,{{.05f,1.0f,2.0f,2.25f,2.42f,2.50f,2.54f},{{.34f,2.45f,{-7.11f,-7.11f},{.elevator=.42f}}},.34f,10},paint,detail,cuts);
    cowling(r,paint,detail);
    canopy(r,paint,detail);
    if (detail<2) {
        const int n=detail ? 4 : 12;
        // Rolled lips and ducts of the oil coolers.
        const auto edge=[&](float s,float side){return Main(s,chordwise(Lip),side);};
        for (float side : {1.f,-1.f}) {
            const auto lip=[&](float u,float v) {
                const float s=lerp(In,Out,u);
                const V3 e=edge(s,side),c=(edge(s,1)+edge(s,-1))*.5f,in=unit(c-e);
                const float a=Pi*v;
                return e+in*(.018f*(1-std::cos(a)))+V3{.034f*std::sin(a),0,0};
            };
            skin(r,paint,n,detail ? 2 : 6,lip,side>0);
            skin(r,Mat{0x20262a,.6f,.2f},n,2,[&](float u,float v) {
                const V3 p=lip(u,1),c=(edge(lerp(In,Out,u),1)+edge(lerp(In,Out,u),-1))*.5f;
                return p+V3{-.42f*v,0,0}+(c-p)*(.15f*v);
            },side<0);
        }
        for (float s : {In,Out}) r.panel(edge(s,1)+V3{.02f,0,0},edge(s,1)-V3{.42f,0,0},edge(s,-1)-V3{.42f,0,0},edge(s,-1)+V3{.02f,0,0},paint,{},{},{},{}),
            r.panel(edge(s,-1)+V3{.02f,0,0},edge(s,-1)-V3{.42f,0,0},edge(s,1)-V3{.42f,0,0},edge(s,1)+V3{.02f,0,0},paint,{},{},{},{});
        skin(r,Mat{0x0b0d0f,.9f},n,1,[&](float u,float v){const float s=lerp(In,Out,u); return lerp(edge(s,1),edge(s,-1),v)-V3{.38f,0,0};},true);
        if (!detail) for (int i=1;i<7;++i) {
            const float s=lerp(In,Out,i/7.f);
            const V3 a=edge(s,1),c=edge(s,-1);
            r.beam(lerp(a,c,.12f)-V3{.05f,0,0},lerp(a,c,.88f)-V3{.05f,0,0},.008f,.10f,Alloy);
        }
        bay(r,pit,under,[](V2 q){return lerp(under(q),Main.height(q.y,q.x,1),.80f);},{0x6f7a5c,.7f});
        for (float hand : {-1.f,1.f}) { // Two doors under the wheel.
            const Path p=clipped(clipped(pit,{-.864f,0},{-1,0}),{0,1.88f},{0,hand});
            const float y=1.88f+hand*.452f;
            const Geo door=bayDoor(plane,{-1.37f,y,under({-1.37f,y})},{1,0,0},hand*1.45f);
            plate(door,p,under,.014f,hatch,{0x8f999d,.42f,.35f});
            mirrorPart(plane);
        }
        for (int i=0;i<3;++i) { // Stacks behind the cowl flaps.
            const float z=1.98f-.10f*i,x=.56f-.05f*i;
            const V3 a{x+.10f,flank(hull(x),z)-.10f,z};
            const auto path=[&](float t){return bezier(a,a+V3{-.12f,.12f,0},a+V3{-.22f,.17f,-.01f},a+V3{-.46f,.185f,-.035f},t);};
            if (detail) {r.tube(path(0),path(1),.045f,Hot,6); continue;}
            hose(r,Hot,8,10,path,[](float){return V2{.047f,.047f};});
            hose(r,Mat{0x0c0b0a,.9f},2,10,[&](float t){return path(1-.4f*t);},[](float t){return V2{.041f*(1-.95f*t*t),.041f*(1-.95f*t*t)};},true);
        }
    }
    if (!detail) {
        tub(r,Bulkhead+.02f,-2.02f,.34f,[](float x,float y){return deck(hull(x),y)-.002f;},2.55f,Mat{0x46543f,.62f,.1f});
        for (float y : {2.50f,2.68f,2.86f}) {
            const Section q=wingAt(y);
            r.tube({q.lead.x-.14f,y,q.lead.z},{q.lead.x+.012f,y,q.lead.z},.034f,Alloy,14,false);
            r.tube({q.lead.x-.10f,y,q.lead.z},{q.lead.x+.03f,y,q.lead.z},.018f,Dark,12);
        }
        const auto top=[&](float s,float w){return Main(s,w,1);};
        for (float w : {.25f,.53f}) rivets(r,top,false,{2.36f,w},{5.4f,w},44,.0055f,l.line,.0008f);
        for (float y : {2.25f,4.35f}) rivets(r,top,false,{y,.14f},{y,.55f},12,.0055f,l.line,.0008f);
        for (float x : {.38f,-1.24f,-3.02f,-4.25f,-5.58f}) rivets(r,Drum,false,{x,.20f},{x,x>-2 ? .50f : .82f},x>-2 ? 12 : 20,.0055f,l.line,.0008f);
    }
    mirrorBody(b,half);
    if (detail<2) tipLamps(b,{-.62f,6.215f,mid(6.215f)+.002f},{.10f,.030f,.028f},detail);
    if (detail<2) bay(b,{{-6.42f,-.085f},{-5.58f,-.085f},{-5.58f,.085f},{-6.42f,.085f}},[](V2 q){const Ring f=hull(q.x); return 2*f.mid-deck({f.half,2*f.mid-f.low,f.mid,f.low,f.square},q.y);},[](V2){return 2.42f;},{0x6f7a5c,.7f});
    lifting(plane,b,Upright,{{2.75f,2.90f,3.0f,3.10f,3.35f,4.39f,4.52f,4.60f,4.645f,4.67f},{{3.10f,4.655f,{Hinge,Hinge},{.rudder=.42f}}},detail ? .30f : .25f,12,false},paint,detail,cuts);
    dress({plane.body},body,cuts,paint,{},detail);
    Geo g{plane.body};
    if (detail<2) engine(g,detail);
    if (!detail) {
        furniture(g);
        faired(g,{-.48f,.0f,3.12f},{-.52f,0,3.84f},.08f,.026f,Dark);          // Mast and wire.
        g.tube({-.52f,0,3.82f},{-6.05f,0,4.60f},.0028f,Dark,4,false);
        faired(g,{-3.80f,0,3.42f},{-3.84f,0,3.86f},.06f,.02f,Dark);
        faired(g,{-3.55f,0,1.77f},{-3.58f,0,1.48f},.05f,.016f,Dark);
        const float z=Main.height(5.75f,-.3f,-1);
        g.tube({-.30f,-5.75f,z+.05f},{.52f,-5.75f,z+.05f},.013f,Alloy,8);
        const Mat ink{l.text.color,.5f};
        for (float s : {-1.f,1.f}) {
            const auto flat=[&](float x,float v){V3 p=Drum(x,v); p.y*=s; return p;};
            script(g,flat,s<0,{-.55f,.36f},{s*.088f,0},{0,-.060f},l.name,livery==3 ? Mat{0x17191b,.5f} : ink,3,.003f);
            const auto wing=[&](float x,float y){V3 p=Main(y,Main.share(y,x),1); p.y*=s; return p;};
            if (s<0) script(g,wing,true,{-2.02f,1.32f},{0,.042f},{-.062f,0},"NO STEP",ink,2,.003f);
            script(g,flat,s<0,{-3.46f,.36f},{s*.030f,0},{0,-.022f},"OXYGEN",ink,2,.003f);
            script(g,flat,s<0,{-5.95f,.72f},{s*.034f,0},{0,-.036f},"LIFT HERE",ink,2,.003f);
            const auto blade=[&](float w,float h){return Upright(h,w,-s);};
            script(g,blade,s<0,{.60f,livery==2 ? 3.24f : 3.62f},{-s*.075f,0},{0,.22f},"PS-4",livery==1 ? Mat{0xe8e8e2,.5f} : ink,3,.003f);
        }
        g.ellipsoid({-7.93f,0,2.66f},{.035f,.018f,.022f},glass(0xdfe6ea,.2f),10,6);
    }
    legs(plane,hatch,detail);
    const Propeller& p=CorsairFit.props[0];
    auto& prop=plane.props.emplace_back(Aircraft::Prop{p.hub,p.turn,{}});
    Geo hub{prop.mesh};
    blades(hub,p,{.root=.10f,.chord={{.10f,.13f},{.17f,.15f},{.30f,.25f},{.48f,.325f},{.70f,.325f},{.88f,.27f},{.96f,.19f},{1,.08f}},.tip=.95f},detail);
    lathe(hub,Pale,detail==0 ? 16 : 4,detail==0 ? 24 : 7,[](float u){const float x=lerp(-.20f,.40f,u); return V2{x,section(x,{{-.20f,.10f},{-.09f,.13f},{-.06f,.17f},{.08f,.17f},{.11f,.125f},{.30f,.118f},{.37f,.08f},{.40f,.001f}})};});
    if (!detail) for (int i=0;i<4;++i) {
        const V2 d=dir(Tau*i/4);
        hub.tube({0,d.x*.12f,d.y*.12f},{0,d.x*.30f,d.y*.30f},.072f,Alloy,14);
        hub.torus({0,d.x*.22f,d.y*.22f},{0,d.x,d.y},.076f,.013f,Pale,14,6);
    }
}

constinit const Fittings CorsairFit{
    .lamp={-.05f,2.05f,1.60f},.jets={{}},.nozzle=0,
    .tip={-.70f,6.23f,2.25f},.tail={-7.93f,0,2.66f},
    .eye=Eye,.main={0,1.908f,1.60f},.noseRadius=.162f,.mainRadius=Tyre,.halfWidth=0,
    .paint=0x1d2f55,.burner=0,.draw=corsair,.muzzle={.36f,3.12f,1.74f},
    .nose={-6.23f,0,2.14f},
    .props={{{.hub={Spin,0,Shaft},.radius=2.f,.chord=.325f,.blades=4}}},
    .coats={0x2f4a63,0xe9e6da,0xe8a823,0x35203f},
};

} // namespace night

#include "NSWarbird.h"

namespace night {
namespace {
using namespace warbird;

// A canard fighter with its engine behind the pilot, drawn as if the nineteen-forties had never run out of time.
// The origin lies under the main wheels.
constexpr float Shaft=2.05f,Stern=-3.32f,Snout=5.36f,Bow=2.10f,Rear=.12f,Tyre=.36f,Little=.25f;
constexpr V3 Pivot{0,2.38f,1.70f},Front{3.45f,0,1.52f},Eye{1.52f,0,2.90f};
constexpr float TipFin=5.34f;

Ring hull(float x) {
    return {section(x,{{Stern,.345f},{-2.6f,.455f},{-1.6f,.575f},{-.4f,.650f},{.8f,.655f},{2,.595f},{3,.495f},{4,.350f},{4.8f,.200f},{5.2f,.095f},{Snout,.006f}}),
            section(x,{{Stern,2.395f},{-2.6f,2.525f},{-1.6f,2.685f},{-.4f,2.790f},{.8f,2.795f},{2,2.670f},{3,2.470f},{4,2.235f},{4.8f,2.030f},{5.2f,1.905f},{Snout,1.806f}}),
            section(x,{{Stern,2.05f},{-1,2.05f},{1,2.0f},{3,1.92f},{Snout,1.80f}}),
            section(x,{{Stern,1.705f},{-2.6f,1.60f},{-1.6f,1.47f},{-.4f,1.375f},{.8f,1.340f},{2,1.365f},{3,1.450f},{4,1.565f},{4.8f,1.670f},{5.2f,1.735f},{Snout,1.794f}}),2.2f};
}
const auto Hull=loft(hull);
float keel(V2 q) {
    const Ring r=hull(q.x);
    return r.mid-(r.mid-r.low)*std::pow(std::max(0.f,1-std::pow(sat(std::abs(q.y)/r.half),r.square)),1/r.square);
}

constexpr float mid(float s) {return 1.675f+.038f*s;}
Section wingAt(float s) {
    const float lead=section(s,{{0,1.72f},{.7f,1.24f},{1.4f,.80f},{2.4f,.29f},{TipFin,-1.20f}}),trail=section(s,{{0,-1.56f},{.7f,-1.56f},{2.4f,-1.74f},{TipFin,-2.30f}});
    return {{lead,s,mid(s)},lead-trail,section(s,{{0,.41f},{1.1f,.395f},{2.4f,.300f},{TipFin,.115f}}),{1,0},0,.52f,true};
}
V3 fillet(V3 p,float side) {
    const float r=section(p.x,{{-1.56f,.005f},{-1.1f,.12f},{-.3f,.16f},{.6f,.10f},{1.3f,.01f}}),d=std::abs(p.y)-flank(hull(p.x),clamp(p.z,1.5f,2.1f));
    if (side>0 && d<r) {const float q=1-sat(d/r); p.z+=r*(1-std::sqrt(std::max(0.f,1-q*q)));}
    return p;
}
const Wing Main{wingAt,fillet},Bare{wingAt};
const Wing Foreplane{[](float s) {
    const float t=sat((s-1.86f)/.08f),tip=std::sqrt(std::max(0.f,1-t*t)),lead=4.92f-.27f*s-.07f*(1-tip),trail=3.98f+.03f*s+.05f*(1-tip);
    return Section{{lead,s,1.93f+.02f*s},lead-trail,lerp(.110f,.055f,s/1.94f)*std::max(.03f,tip)};
}};
const Wing Outer{[](float z) { // The fins at the wing tips.
    const float lead=section(z,{{1.38f,-1.72f},{1.45f,-1.50f},{1.62f,-1.22f},{1.88f,-1.00f},{2.10f,-1.10f},{2.4f,-1.36f},{3.0f,-1.90f},{3.12f,-2.04f},{3.18f,-2.26f}});
    const float trail=section(z,{{1.38f,-2.14f},{1.45f,-2.32f},{1.62f,-2.44f},{1.88f,-2.52f},{2.4f,-2.63f},{3.0f,-2.75f},{3.12f,-2.72f},{3.18f,-2.50f}});
    return Section{{lead,TipFin,z},lead-trail,section(z,{{1.38f,.006f},{1.45f,.05f},{1.65f,.105f},{1.9f,.135f},{2.2f,.110f},{3.0f,.065f},{3.12f,.045f},{3.18f,.006f}}),{0,1}};
}};

float under(V2 q) {return Main.height(q.y,q.x,-1);}
Path well() {return teardrop({0,1.04f},.405f,{0,2.38f},.115f);}

// The chin intake stands off the belly by a hand's width.
constexpr float Lip=1.80f;
const auto Chin=loft([](float x) {
    return Ring{section(x,{{-1.9f,.02f},{-1.4f,.14f},{-.4f,.27f},{.8f,.330f},{Lip,.300f}}),section(x,{{-1.9f,1.56f},{.6f,1.50f},{1.2f,1.375f},{Lip,1.325f}}),
                section(x,{{-1.9f,1.50f},{-.4f,1.30f},{.8f,1.19f},{Lip,1.19f}}),section(x,{{-1.9f,1.47f},{-1.4f,1.36f},{-.4f,1.13f},{.6f,1.035f},{1.3f,1.02f},{Lip,1.055f}}),2.7f};
});

V3 deckAt(float x,float y) {return {x,y,deck(hull(x),y)};}
V3 hood(float x,float v) {
    const float half=section(x,{{Rear,.006f},{.4f,.150f},{.8f,.290f},{1.3f,.375f},{1.75f,.392f},{Bow,.380f}}),foot=deck(hull(x),half)+.004f,a=.5f*Pi*sat(v);
    const float top=section(x,{{Rear,2.802f},{.45f,2.930f},{.9f,3.070f},{1.35f,3.150f},{1.75f,3.155f},{Bow,3.105f}});
    return {x,v<=0 ? 0.f : half*(std::pow(std::sin(a),.88f)+.06f*std::sin(2*a)),foot+(top-foot)*std::pow(std::max(0.f,std::cos(a)),.82f)};
}

struct Look {
    Mat line,under,trim,second,text;
    std::string_view name,number;
};
Look look(int livery) {
    const Mat white=enamel(0xe9e8e0),black{0x14171a,.40f,.08f,0,Surface::Paint};
    switch (livery) {
        case 1: return {{0x171e18,.6f},{0xb3b9b2,.5f,.08f,0,Surface::Paint},enamel(0xe4b02c),{0x55604a,.5f,.08f,0,Surface::Paint},enamel(0xe4b02c),"THORN","19"};
        case 2: return {{0x0a1020,.5f},enamel(0x16213d),enamel(0xff6a4d),white,white,"RIMEHOOK","6"};
        case 3: return {{0x4a3520,.55f},{0xb9d0d4,.5f,.08f,0,Surface::Paint},{0x7b4b2c,.5f,.08f,0,Surface::Paint},{0x46543a,.5f,.08f,0,Surface::Paint},white,"DUST DEVIL","88"};
        case 4: return {{0x9b978b,.5f},enamel(0x0f7f83),enamel(0x0f7f83),enamel(0xf08a3c),enamel(0x0c4a50),"SALTGLASS","2"};
        default: return {{0x3f484d,.55f},white,black,white,black,"BUTCHER BIRD","40"};
    }
}

Scheme scheme(const Look& l,int livery,int detail) {
    Scheme s;
    const auto put=[&](Mat m,Fields in){s.push_back({m,std::move(in)});};
    const Mat white=enamel(0xe9e8e0),black{0x14171a,.40f,.08f,0,Surface::Paint};
    const Field top=[](V3 p){return p.z-mid(std::abs(p.y));},low=[](V3 p){return mid(std::abs(p.y))-p.z;};
    const Fields upper{beyond(.66f),top,behind(1.5f),ahead(-2.6f),within(TipFin-.07f),below(2.0f)},lower{beyond(.60f),low,behind(1.5f),ahead(-2.6f),within(TipFin-.07f)};
    const Fields body{within(.80f)},fin{beyond(TipFin-.075f)};
    const auto curve=[](std::initializer_list<V2> line){return Field([l=std::vector<V2>(line)](V3 p) { // Below a line along the side.
        std::size_t i=1;
        while (i+1<l.size() && p.x>l[i].x) ++i;
        const float t=sat((p.x-l[i-1].x)/(l[i].x-l[i-1].x));
        return lerp(l[i-1].y,l[i].y,t*t*(3-2*t))-p.z;
    });};
    const auto minus=[](Field f){return Field([=](V3 p){return -f(p);});};
    if (livery==0) { // The bird itself: grey back, white breast and a black mask.
        const Field breast=curve({{-3.4f,2.02f},{-1.5f,1.72f},{1.2f,1.64f},{3,1.72f},{5.4f,1.80f}});
        put(l.under,body+Fields{breast});
        put(l.under,lower);
        const Field brow=curve({{-.35f,2.20f},{1.0f,2.44f},{2.4f,2.40f},{4.0f,2.17f},{4.8f,1.99f},{5.4f,1.86f}}),cheek=curve({{-.35f,2.20f},{1.0f,2.12f},{2.4f,1.96f},{4.0f,1.76f},{4.8f,1.74f},{5.4f,1.72f}});
        put(white,body+Fields{[=](V3 p){return brow(p)+.045f;},minus(cheek),ahead(-.35f)});
        put(l.trim,body+Fields{brow,minus(cheek),ahead(-.35f)});
        put(l.trim,upper+Fields{leftOf(spread,{-3,3.1f},{.8f,2.6f})});
        put(l.trim,lower+Fields{beyond(4.55f)});
        put(white,upper+outline(spread,{{.4f,3.05f},{-1.2f,3.40f},{-1.2f,4.15f},{.4f,3.80f}}));
        put(l.trim,fin);
        put(white,fin+Fields{above(2.72f)});
        put(l.trim,fin+Fields{above(2.86f)});
        put(l.trim,Fields{ahead(3.6f),beyond(1.45f)});
    } else if (livery==1) {
        const Field belly=curve({{-3.4f,1.92f},{-1,1.78f},{2,1.70f},{5.4f,1.76f}});
        put(l.under,body+Fields{belly});
        put(l.under,lower);
        const auto blot=[](float a,float b,float c){return Field([=](V3 p){return std::sin(1.35f*p.x+a)+std::sin(1.1f*std::abs(p.y)*(p.y>0 ? 1.f : 1.25f)+.8f*p.x+b)-c;});};
        put(l.second,upper+Fields{blot(.6f,2.1f,.25f)});
        put(l.second,body+Fields{minus(belly),blot(.6f,2.1f,.25f)});
        put(l.trim,body+Fields{ahead(4.62f)});
        for (const auto& w : {upper,lower}) {
            put(black,w+Fields{beyond(4.42f),within(4.88f)});
            put(l.trim,w+Fields{beyond(4.50f),within(4.80f)});
        }
        put(l.trim,fin+Fields{above(2.55f)});
        put(black,fin+Fields{above(2.70f),below(2.86f)});
        put(black,body+Fields{ahead(-2.30f),behind(-1.86f)});
        put(l.trim,body+Fields{ahead(-2.22f),behind(-1.94f)});
    } else if (livery==2) {
        const Field a=curve({{-3.4f,2.32f},{-1,2.12f},{2,1.86f},{5.4f,1.95f}}),b=curve({{-3.4f,1.88f},{-1,1.86f},{2,1.72f},{5.4f,1.78f}});
        put(l.second,body+Fields{[=](V3 p){return a(p)+.045f;},[=](V3 p){return .045f-b(p);}});
        put(l.trim,body+Fields{a,minus(b)});
        for (const auto& w : {upper,lower}) {
            const auto slash=[&](float from,float to,Mat m){put(m,w+Fields{leftOf(spread,{-2.6f,from},{1,from-1.9f}),leftOf(spread,{1,to-1.9f},{-2.6f,to})});};
            slash(4.05f,4.75f,l.second);
            slash(4.12f,4.68f,l.trim);
            slash(5.0f,5.25f,l.trim);
        }
        put(l.trim,fin);
        put(l.second,fin+Fields{leftOf(aside,{-2.9f,2.42f},{-.9f,1.92f})});
        put(enamel(0x16213d),fin+Fields{leftOf(aside,{-2.9f,2.50f},{-.9f,2.00f})});
        put(l.trim,Fields{ahead(3.6f),beyond(1.30f)});
    } else if (livery==3) { // Splinters over sand.
        const Field belly=curve({{-3.4f,1.92f},{-1,1.76f},{2,1.70f},{5.4f,1.78f}});
        put(l.under,body+Fields{belly});
        put(l.under,lower);
        const auto shard=[&](Mat m,std::initializer_list<V2> p,const Fields& where){put(m,where+outline(plan,p));};
        for (float hand : {-1.f,1.f}) {
            const float d=hand>0 ? 0.f : .45f;
            const Fields w=upper+Fields{onSide(hand)};
            const auto cut=[&](Mat m,V2 a,V2 b,V2 c,V2 e){hand>0 ? shard(m,{a,b,c,e},w) : shard(m,{{e.x,-e.y},{c.x,-c.y},{b.x,-b.y},{a.x,-a.y}},w);};
            cut(l.trim,{1.4f,.5f+d},{.3f,2.1f+d},{-2.0f,1.5f+d},{-1.7f,.5f+d});
            cut(l.second,{.4f,2.4f+d},{-.7f,3.4f+d},{-2.4f,3.1f+d},{-1.5f,2.0f+d});
            cut(l.trim,{-.2f,3.9f+d},{-1.0f,5.3f},{-2.5f,5.3f},{-2.2f,3.9f+d});
        }
        const auto side=[&](Mat m,std::initializer_list<V2> p){put(m,body+Fields{minus(belly)}+outline(aside,p));};
        side(l.trim,{{-3.4f,1.8f},{-2.2f,1.7f},{-1.3f,2.9f},{-3.4f,2.9f}});
        side(l.second,{{-1.2f,1.7f},{.6f,1.6f},{-.2f,2.9f},{-1.05f,2.9f}});
        side(l.trim,{{1.3f,1.6f},{2.9f,1.6f},{1.9f,2.9f},{.7f,2.9f}});
        side(l.second,{{3.5f,1.6f},{4.6f,1.6f},{4.1f,2.6f},{3.0f,2.6f}});
        put(l.trim,fin+Fields{leftOf(aside,{-2.9f,2.9f},{-.9f,1.8f})});
        put(white,body+Fields{ahead(4.72f)});
        put(white,upper+Fields{beyond(5.02f)});
    } else {
        const Field a=curve({{-3.4f,2.10f},{-1,1.88f},{2,1.78f},{4,1.95f},{5.4f,2.10f}});
        put(l.second,body+Fields{[=](V3 p){return a(p)+.055f;}});
        put(l.trim,body+Fields{a});
        for (const auto& w : {upper,lower}) {
            const auto arc=[&](float r){return Field([=](V3 p){return r-len(V2{p.x+3.6f,std::abs(p.y)-5.9f});});};
            put(l.second,w+Fields{arc(2.62f)});
            put(l.trim,w+Fields{arc(2.50f)});
            put(white,w+Fields{arc(1.75f)});
            put(l.trim,w+Fields{arc(1.58f)});
        }
        put(l.trim,fin);
        put(l.second,fin+Fields{above(2.66f)});
        put(white,fin+Fields{above(2.76f)});
        put(l.trim,Fields{ahead(3.6f),beyond(1.38f)});
    }
    if (detail<2) {
        const int n=detail ? 8 : 24;
        for (float hand : {-1.f,1.f}) {
            const Fields side{onSide(hand),beyond(.05f),within(.75f)};
            if (livery==0) { // Its eye.
                const V2 at{4.34f,1.985f};
                put(white,side+disc(aside,at,.082f,n));
                put({0x3a1a10,.2f},side+disc(aside,at,.056f,n));
                put(white,side+disc(aside,at+V2{.018f,.022f},.014f,8));
            }
            const float size=.46f,width=l.number.size()>1 ? 1.42f : .6f;
            const Mat ink=livery==0 ? black : livery==2 ? enamel(0x16213d) : livery==4 ? l.trim : l.text;
            figures(s,ink,aside,{-1.05f-hand*.5f*width*size,livery==2 ? 1.80f : livery==4 ? 2.18f : 1.98f},{hand*(livery==2 ? .3f : size),0},{0,livery==2 ? .3f : size},l.number,side);
        }
        const Mat field=livery==0 ? enamel(0xb5482f) : livery==1 ? enamel(0x2f3b30) : livery==2 ? enamel(0x16213d) : livery==3 ? enamel(0x7b4b2c) : l.trim;
        emblem(s,plan,livery==4 ? V2{-.55f,2.75f} : V2{-.62f,livery==0 ? 2.45f : 3.15f},{1,0},livery==0 ? .34f : .42f,white,field,upper,n);
    }
    if (detail) return s;
    s.push_back(shroud({2.84f,.235f},{Bow,.38f},2.35f,deckAt));
    soot(s,aside,{-1.10f,2.375f},{-3.5f,2.24f},.30f,{beyond(.2f),within(.75f)});
    for (float z : {1.80f,2.00f}) soot(s,aside,{5.02f,z},{3.95f,z-.01f},.11f,{beyond(.05f),within(.5f)},.94f,4);
    constexpr float w=.0075f;
    const auto line=[&](Field f,Fields in,float width=w){s.push_back(groove(l.line,std::move(f),width,std::move(in)));};
    const Fields skinOnly{within(.70f),ahead(Stern),behind(5.0f),above(1.34f),below(2.84f)};
    for (float x : {-2.85f,-1.75f,-.55f,2.72f,3.72f,4.55f}) line(ahead(x),skinOnly);
    line(ahead(.55f),skinOnly+Fields{below(2.4f)});
    line(leftOf(aside,{4.55f,1.98f},{-.55f,2.28f}),skinOnly+Fields{ahead(-.55f),behind(4.55f)});
    line(leftOf(aside,{-.55f,2.42f},{-2.85f,2.30f}),skinOnly+Fields{ahead(-2.85f),behind(-.55f)});
    line(leftOf(aside,{-.55f,1.86f},{-2.85f,1.90f}),skinOnly+Fields{ahead(-2.85f),behind(-.55f)});
    line([](V3 p){return p.y;},{ahead(2.72f),behind(4.55f),above(2.0f)});
    frame(s,l.line,aside,{{3.10f,1.84f},{3.58f,1.80f},{3.58f,2.04f},{3.10f,2.08f}},w,{within(.6f),beyond(.2f)});
    frame(s,l.line,aside,{{.02f,2.02f},{.40f,2.02f},{.40f,2.24f},{.02f,2.24f}},w,{within(.7f),beyond(.4f)});
    for (int i=0;i<7;++i) put(Dark,Fields{within(.6f),beyond(.2f)}+outline(aside,{{-2.94f-.045f*i,1.95f},{-2.916f-.045f*i,1.95f},{-2.936f-.045f*i,2.18f},{-2.96f-.045f*i,2.18f}}));
    for (const auto& [side,up] : {std::pair{upper,true},{lower,false}}) {
        line(leftOf(spread,{.55f,1.2f},{-1.42f,TipFin}),side);
        line(leftOf(spread,{-.62f,.6f},{-1.75f,TipFin}),side);
        for (float y : {1.52f,2.36f,3.24f,4.12f,4.98f}) line(beyond(y),side+Fields{ahead(-1.75f)});
        if (up) {
            frame(s,l.line,spread,{{.05f,2.62f},{.05f,3.06f},{-.42f,3.06f},{-.42f,2.62f}},w,side);
            put({0x2a2d2f,.9f},side+outline(spread,{{.60f,.72f},{.60f,1.02f},{-1.05f,1.02f},{-1.05f,.72f}}));
        }
    }
    line(above(2.10f),fin);
    line(above(2.98f),fin);
    line(leftOf(aside,{-1.42f,2.1f},{-2.06f,2.98f}),fin+Fields{above(2.1f),below(2.98f)});
    line(beyond(.98f),{ahead(3.9f),beyond(.4f),behind(4.8f),above(1.85f),below(2.05f)});
    return s;
}

void canopy(Geo g,Mat paint,int detail) {
    const Mat glazing=detail ? glass(0x20313a) : clear(92);
    const int nx=detail==0 ? 26 : detail==1 ? 7 : 4,nv=detail==0 ? 14 : detail==1 ? 5 : 2;
    const auto shell=[&](Mat m,float a,float b,float c,float d,int nu,int n) {
        skin(g,m,nu,n,[&](float u,float v){return hood(lerp(a,b,u),lerp(c,d,v));});
    };
    shell(glazing,Rear,Bow-.055f,0,.91f,nx,nv);
    shell(paint,Rear,Bow-.055f,.91f,1,nx,detail ? 1 : 2);
    shell(paint,Bow-.055f,Bow,0,1,1,nv);
    if (!detail) { // The frame from the pilot's side.
        const auto lining=[&](float a,float b,float c,int nu,int n){skin(g,Dark,nu,n,[&](float u,float v){const V3 p=hood(lerp(a,b,u),lerp(c,1.f,v)); return V3{p.x,std::max(0.f,p.y-.007f),p.z-.006f*(1-lerp(c,1.f,v))};},true);};
        lining(Rear,Bow-.055f,.91f,nx,1);
        lining(Bow-.055f,Bow,0,1,nv);
    }
    windscreen(g,{2.98f,{2.84f,.235f},Bow,.36f},deckAt,[](float v){return hood(Bow,v);},glazing,paint,detail,.014f);
}

void furniture(Geo g) {
    const Mat grey{0x4a5358,.6f,.1f},black{0x14171a,.6f},hide{0x6b3b26,.75f};
    office(g,{2.16f,0,2.53f},.27f,.24f,black);
    chair(g.local({Eye.x-.02f,0,2.20f}),.44f,hide,grey,0);
    g.box({1.12f,0,2.92f},{.05f,.22f,.13f},hide);
    g.beam({1.10f,0,2.25f},{1.04f,0,2.98f},.40f,.018f,grey);
    g.tube({2.02f,0,2.64f},{2.02f,0,2.72f},.028f,black,10);
    g.quad({2.00f,.05f,2.72f},{2.00f,-.05f,2.72f},{2.05f,-.05f,2.80f},{2.05f,.05f,2.80f},glass(0x3b5a48,.3f));
}

void legs(Aircraft& plane,Mat door,Mat trim,int detail) {
    const Mat strut{0xa3abad,.40f,.35f},chrome=steel(0xe2e8ea,.12f);
    {
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{Front,-1.72f,{}});
        Geo g{leg.mesh};
        const V3 c{0,0,Little-Front.z},yoke=c+V3{.05f,0,.34f};
        warbird::wheel(g,c,Little,.15f,detail,trim);
        g.tube({0,0,.05f},lerp(V3{},yoke,.68f),.052f,strut,detail ? 6 : 14);
        g.tube(lerp(V3{},yoke,.68f),yoke,.036f,chrome,detail ? 6 : 14);
        if (detail<2) for (float s : {-1.f,1.f}) {
            g.beam(yoke+V3{0,s*.095f,.01f},c+V3{0,s*.095f,-.01f},.045f,.018f,strut);
            if (!detail) g.tube(c+V3{0,s*.07f,0},c+V3{0,s*.108f,0},.028f,Alloy,10);
        }
        if (detail<2) g.box(yoke,{.08f,.21f,.045f},strut);
        if (!detail) {
            const V3 a{.075f,0,-.34f},b=yoke+V3{.03f,0,.05f},m=(a+b)*.5f+V3{.15f,0,0};
            g.beam(a,m,.05f,.016f,strut); g.beam(b,m,.05f,.016f,strut);
            g.tube({0,-.10f,0},{0,.10f,0},.030f,Alloy,10);
            for (float s : {-1.f,1.f}) {
                const V3 lamp{.07f,s*.075f,-.42f};
                g.tube(lamp-V3{.07f,0,0},lamp,.048f,strut,14);
                g.cone(lamp,lamp+V3{.012f,0,0},.043f,.036f,lit(0xfff1d0,1.6f),14);
            }
            g.beam({.05f,-.10f,-.42f},{.05f,.10f,-.42f},.03f,.02f,strut);
        }
    }
    for (float side : {-1.f,1.f}) {
        const Fold f=fold(0,side);
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{{Pivot.x,side*Pivot.y,Pivot.z},f.angle,{},f.axis});
        Mesh half;
        Geo g{half};
        const V3 hub{0,0,Tyre-Pivot.z},root{0,-.04f,0},knee=hub+V3{0,-.145f,.42f};
        warbird::wheel(g,hub,Tyre,.21f,detail,trim);
        const int n=detail==0 ? 16 : detail==1 ? 6 : 3;
        g.tube(root,lerp(root,knee,.72f),.068f,strut,n);
        g.tube(lerp(root,knee,.72f),knee,.048f,chrome,n);
        if (detail<2) {
            g.beam(knee+V3{0,0,.03f},hub+V3{0,-.145f,-.02f},.085f,.034f,strut);
            g.tube(hub+V3{0,-.02f,0},hub+V3{0,-.168f,0},.042f,strut,10);
        }
        if (!detail) {
            const V3 a=lerp(root,knee,.66f),m=(a+knee)*.5f+V3{-.15f,0,0};
            g.beam(a,m,.05f,.018f,strut); g.beam(knee,m,.05f,.018f,strut);
            g.tube(root+V3{-.13f,0,0},root+V3{.13f,0,0},.042f,strut,12);
            g.torus(lerp(root,knee,.72f),unit(knee-root),.058f,.013f,Alloy,14,6);
            g.tube(root+V3{.07f,-.02f,-.05f},hub+V3{.05f,-.15f,.10f},.008f,rubber(),6,false);
        }
        if (detail<2) { // The panel on the leg closes the outer part of the well.
            const Geo shut=turned(g,{},V3{f.axis.x*side,f.axis.y,f.axis.z*side},f.angle).local(-Pivot);
            plate(shut,clipped(well(),{0,1.462f},{0,1}),under,.014f,door,strut);
        }
        leg.mesh=side<0 ? mirrored(std::move(half)) : std::move(half);
    }
}
} // namespace

void shrike(Aircraft& plane,Mat coat,int livery,int detail) {
    const Look l=look(livery);
    const Mat paint=livery ? coat : enamel(coat.color),strut{0xa3abad,.40f,.35f},hatch=livery==0 || livery==1 || livery==3 ? l.under : paint;
    const Path pit=well(),slot{{1.86f,-.155f},{3.56f,-.155f},{3.56f,.155f},{1.86f,.155f}};
    Scheme cuts;
    if (detail<2) {
        for (const Path& p : {pit,flipped(pit)}) cuts.push_back({.in=outline(plan,p)+Fields{below(1.71f),beyond(.60f)},.hole=true});
        cuts.push_back({.in=outline(plan,slot)+Fields{below(1.72f)},.hole=true});
    }
    if (!detail) cuts.push_back({.in={within(.29f),ahead(1.02f),behind(2.36f),above(2.4f),below(2.80f)},.hole=true});
    {const Scheme coats=scheme(l,livery,detail); cuts.insert(cuts.end(),coats.begin(),coats.end());}

    Mesh half,body;
    Geo r{half},b{body};
    const int nv=detail==0 ? 22 : detail==1 ? 8 : 5;
    skin(r,paint,detail==0 ? 47 : detail==1 ? 14 : 8,nv,[&](float u,float v) {
        const float t=u>.72f ? .72f+.28f*std::sin(.5f*Pi*(u-.72f)/.28f) : u;
        return Hull(lerp(Stern,Snout,t),v);
    });
    // The air leaves in front of the spinner through a ring of vanes.
    skin(r,Mat{0x0b0d0f,.9f},1,nv,[&](float u,float v){const V3 p=Hull(Stern,v); return V3{Stern+.10f*u,p.y*(1-u),lerp(p.z,Shaft,u)};},true);
    const auto wicks=[&](Geo g){if (!detail) for (float y : {2.6f,3.6f,4.6f}) g.tube(Main(y,1,1)+V3{.02f,0,0},Main(y,1,1)-V3{.13f,0,.004f},.003f,Dark,4,false);};
    lifting(plane,r,Main,{{.30f,.70f,1.2f,1.8f,2.4f,3.2f,4.4f,TipFin},{{.80f,2.28f,{-1.14f,-1.30f},{.flap=-.62f}},{2.36f,5.14f,{-1.36f,-1.94f},{.elevator=.10f,.aileron=.34f},wicks}},
        detail ? .45f : .30f,16},paint,detail,cuts);
    lifting(plane,r,Outer,{{1.38f,1.42f,1.50f,1.65f,1.88f,2.10f,3.0f,3.09f,3.15f,3.18f},{{2.10f,2.98f,{-2.27f,-2.46f},{.rudder=.40f}}},detail ? .4f : .13f,12},paint,detail,cuts);
    lifting(plane,r,Foreplane,{{.05f,.4f,1.2f,1.86f,1.90f,1.93f,1.94f},{{.42f,1.84f,{4.32f,4.27f},{.elevator=-.42f}}},detail ? .4f : .18f,12},paint,detail,cuts);
    canopy(r,paint,detail);
    if (detail<2) {
        const int n=detail ? 6 : 18;
        skin(r,paint,detail ? 6 : 22,n,[&](float u,float v){return Chin(lerp(-1.9f,Lip,u),v);});
        const V3 c{Lip,0,1.19f};
        const auto rim=[&](float v,float in,float x){const V3 p=Chin(Lip,v); return V3{x,p.y*(1-in),c.z+(p.z-c.z)*(1-in)};};
        skin(r,paint,detail ? 1 : 4,n,[&](float u,float v){return rim(v,.05f*(1-std::cos(Pi*u)),Lip+.016f*std::sin(Pi*u));});
        skin(r,Mat{0x15191c,.8f},2,n,[&](float u,float v){return rim(v,.10f,Lip-.5f*u);});
        skin(r,Mat{0x0a0c0e,.9f},1,n,[&](float u,float v){return rim(v,.10f+.90f*u,Lip-.5f);});
        bay(r,pit,under,[](V2 q){return lerp(under(q),Bare.height(q.y,q.x,1),.92f);},{0x7f8a72,.7f});
        {
            const Path p=clipped(pit,{0,1.455f},{0,-1});
            const float y=.638f;
            const Geo door=bayDoor(plane,{0,y,under({0,y})},{1,0,0},-1.42f);
            plate(door,p,under,.014f,hatch,strut);
            mirrorPart(plane);
        }
        {
            const Path p{{1.865f,.004f},{3.555f,.004f},{3.555f,.152f},{1.865f,.152f}};
            const Geo door=bayDoor(plane,{2.7f,.153f,keel({2.7f,.153f})},{1,0,0},1.45f);
            plate(door,p,keel,.012f,livery==4 ? l.trim : hatch,strut,.003f);
            mirrorPart(plane);
        }
        for (int i=0;i<6;++i) { // Six stacks a side.
            const float x=-1.02f-.25f*i,z=2.36f-.012f*i;
            const V3 a{x+.10f,flank(hull(x),z)-.07f,z};
            const auto path=[&](float t){return bezier(a,a+V3{-.07f,.08f,.01f},a+V3{-.13f,.115f,.015f},a+V3{-.27f,.125f,.02f},t);};
            if (detail) {r.tube(path(0),path(1),.038f,Hot,5); continue;}
            hose(r,Hot,8,12,path,[](float){return V2{.032f,.046f};});
            hose(r,Mat{0x0c0b0a,.9f},2,12,[&](float t){return path(1-.4f*t);},[](float t){return V2{.027f*(1-.95f*t*t),.041f*(1-.95f*t*t)};},true);
        }
        for (float z : {1.80f,2.00f}) { // Four guns in the nose.
            const float y=z<1.9f ? .150f : .165f;
            r.tube({4.45f,y,z},{5.02f,y,z},.034f,Alloy,detail ? 6 : 14,false);
            r.tube({4.9f,y,z},{5.30f,y,z},.019f,Dark,detail ? 5 : 12);
            if (!detail) r.cone({5.300f,y,z},{5.301f,y,z},.012f,.012f,Mat{0x050607,.9f},10);
        }
    }
    if (!detail) {
        tub(r,1.02f,2.36f,.29f,[](float x,float y){return deck(hull(x),y)-.002f;},2.10f,Mat{0x4a5358,.62f,.1f});
        for (int i=0;i<12;++i) {
            const V2 d=dir(Pi*(i+.5f)/12);
            r.beam(V3{Stern+.03f,d.y*.30f,Shaft+d.x*.30f},V3{Stern+.03f,d.y*.342f,Shaft+d.x*.342f},.05f,.008f,Alloy);
        }
        const auto top=[&](float s,float w){return Main(s,w,1);};
        for (float w : {.38f,.62f}) rivets(r,top,false,{1.2f,w},{5.1f,w},46,.0055f,l.line,.0008f);
        for (float y : {1.55f,3.27f,4.15f}) rivets(r,top,false,{y,.16f},{y,.62f},13,.0055f,l.line,.0008f);
        for (float x : {-2.81f,-1.79f,-.59f,2.76f,3.76f,4.51f}) rivets(r,Hull,false,{x,.20f},{x,x>0 ? .74f : .52f},x>0 ? 16 : 11,.005f,l.line,.0008f);
        // Strips of light along the fins, for flying in company at night.
        r.box({-1.80f,TipFin+.057f,2.17f},{.30f,.010f,.022f},lit(0xbfe08a,.7f));
    }
    mirrorBody(b,half);
    if (detail<2) tipLamps(b,{-1.04f,TipFin+.012f,1.88f},{.075f,.040f,.045f},detail);
    if (detail<2) bay(b,slot,keel,[](V2){return 1.99f;},{0x7f8a72,.7f});
    dress({plane.body},body,cuts,paint,{},detail);
    Geo g{plane.body};
    if (!detail) {
        furniture(g);
        g.tube({5.30f,0,1.80f},{5.62f,0,1.80f},.014f,Alloy,10);
        g.cone({5.30f,0,1.80f},{5.40f,0,1.80f},.030f,.016f,Alloy,12,false);
        faired(g,{-.72f,0,2.74f},{-.86f,0,3.16f},.10f,.026f,Dark);
        faired(g,{3.95f,0,1.60f},{3.88f,0,1.38f},.07f,.018f,Dark);
        const Mat ink{l.text.color,.5f};
        for (float s : {-1.f,1.f}) {
            const auto flat=[&](float x,float v){V3 p=Hull(x,v); p.y*=s; return p;};
            script(g,flat,s<0,{livery==0 ? 2.05f : 3.05f,livery==0 ? .60f : .36f},{s*.080f,0},{0,-.060f},l.name,ink,3,.003f);
            const auto wing=[&](float x,float y){V3 p=Main(y,Main.share(y,x),1); p.y*=s; return p;};
            if (s>0) script(g,wing,false,{-1.0f,1.55f},{0,-.042f},{-.062f,0},"NO STEP",ink,2,.003f);
            script(g,flat,s<0,{.72f,.36f},{s*.028f,0},{0,-.018f},"RESCUE",ink,2,.003f);
            script(g,flat,s<0,{2.46f,.62f},{s*.032f,0},{0,-.034f},"LIFT HERE",ink,2,.003f);
            const auto blade=[&](float w,float h){return Outer(h,w,-1);};
            if (s>0) script(g,blade,false,{.60f,2.36f},{-.075f,0},{0,.20f},"PS-7",Mat{livery==4 ? RGB(0xe9e8e0) : livery==2 ? RGB(0xe9e8e0) : livery==3 ? RGB(0x2a1f16) : RGB(0xe9e8e0),.5f},3,.003f);
        }
        g.ellipsoid({.30f,0,1.012f},{.05f,.04f,.02f},glass(0x9d2f24,.2f),10,6);
    }
    legs(plane,hatch,livery==0 ? enamel(0xb5482f) : livery==3 ? enamel(0xe9e8e0) : l.trim,detail);
    // Two propellers turn against each other under one long spinner.
    const Mat dome=livery==0 ? enamel(0xb5482f) : livery==1 ? l.trim : livery==2 ? l.trim : livery==3 ? enamel(0xe9e8e0) : l.second;
    const auto shell=[](float x){return section(x,{{-4.38f,.001f},{-4.36f,.045f},{-4.26f,.110f},{-4.10f,.180f},{-3.90f,.240f},{-3.70f,.283f},{-3.45f,.312f},{-3.34f,.318f}});};
    for (int i=0;i<2;++i) {
        const Propeller& p=ShrikeFit.props[std::size_t(i)];
        auto& prop=plane.props.emplace_back(Aircraft::Prop{p.hub,p.turn,{}});
        Geo hub{prop.mesh};
        blades(hub,p,{.root=.18f,.chord={{.18f,.14f},{.30f,.21f},{.50f,.265f},{.72f,.245f},{.88f,.180f},{.96f,.115f},{1,.04f}},.tip=.92f,.end=livery==0 ? enamel(0xe9e8e0) : dome,.sweep=.12f},detail);
        const V2 span=i ? V2{-4.38f,-3.725f} : V2{-3.715f,-3.345f};
        lathe(hub,dome,i ? (detail==0 ? 16 : detail==1 ? 5 : 3) : (detail==0 ? 5 : 1),detail==0 ? 32 : detail==1 ? 12 : 7,[&](float u) {
            const float t=i ? u*u : u,x=lerp(span.x,span.y,t);
            return V2{x-p.hub.x,shell(x)};
        });
        if (detail<2) {
            const float x=span.y-p.hub.x,back=span.x-p.hub.x;
            hub.cone({x,0,0},{x+.0005f,0,0},shell(span.y),shell(span.y),Alloy,detail ? 12 : 32);
            if (!i) hub.cone({back,0,0},{back-.0005f,0,0},shell(span.x),shell(span.x),Alloy,detail ? 12 : 32);
        }
        if (!detail) for (int k=0;k<p.blades;++k) {
            const V2 d=dir(Tau*k/p.blades);
            hub.tube({0,d.x*.20f,d.y*.20f},{0,d.x*.33f,d.y*.33f},.062f,Alloy,14);
        }
    }
    if (detail<2) Geo{plane.body}.tube({Stern+.05f,0,Shaft},{-3.9f,0,Shaft},.09f,Alloy,detail ? 6 : 14);
}

constinit const Fittings ShrikeFit{
    .lamp={3.52f,0,1.10f},.jets={{}},.nozzle=0,
    .tip={-1.02f,5.40f,1.88f},.tail={-2.74f,5.36f,2.95f},
    .eye=Eye,.main=Pivot,.noseRadius=Little,.mainRadius=Tyre,.halfWidth=0,
    .paint=0x7f8b91,.burner=0,.draw=shrike,.muzzle={.45f,2.71f,1.78f},
    .nose=Front,
    .props={{{{-3.54f,0,Shaft},1.35f,.265f,4,1,true},{{-3.90f,0,Shaft},1.35f,.265f,4,-1,true}}},
    .coats={0x323f33,0x16213d,0xc9a068,0xe9e6da},
};

} // namespace night

#include "NSWarbird.h"

namespace night {
namespace {
using namespace warbird;

// An electric stunt biplane: a fat little body, a small upper wing well ahead of the lower one, one hoop a side
// between them and a ring of bare coils behind the propeller. The origin lies under the main wheels, tail up.
constexpr float Shaft=1.28f,Snout=1.30f,Spin=1.76f,Stern=-3.55f,Stance=10,Tyre=.205f;
constexpr V3 Eye{-.72f,0,1.86f};

Ring hull(float x) {
    return {section(x,{{Stern,.055f},{-3,.135f},{-2,.262f},{-1,.362f},{0,.415f},{.8f,.425f},{Snout,.405f}}),
            section(x,{{Stern,1.475f},{-2.8f,1.585f},{-2,1.705f},{-1.4f,1.770f},{-.4f,1.745f},{.4f,1.725f},{Snout,1.685f}}),
            section(x,{{Stern,1.36f},{-2,1.32f},{0,1.27f},{Snout,Shaft}}),
            section(x,{{Stern,1.245f},{-2.5f,1.105f},{-1.2f,.895f},{0,.820f},{.8f,.825f},{Snout,.875f}}),
            section(x,{{Stern,2},{-1.5f,2.3f},{0,2.4f},{Snout,2}})};
}
const auto Hull=loft(hull);

const auto rounded=[](float s,float from,float to){const float t=sat((s-from)/(to-from)); return std::sqrt(std::max(0.f,1-t*t));};
constexpr float mid(float s) {return .985f+.030f*s;}
const Wing Lower{[](float s) {
    const float tip=rounded(s,2.95f,3.40f),lead=.10f-.045f*s-.36f*(1-tip),trail=-1.06f+.055f*s+.34f*(1-tip);
    return Section{{lead,s,mid(s)},lead-trail,lerp(.150f,.100f,s/3.4f)*std::max(.03f,tip)};
},[](V3 p,float side) {
    const float r=section(p.x,{{-1.06f,.01f},{-.8f,.10f},{-.3f,.07f},{.1f,.01f}}),d=std::abs(p.y)-flank(hull(p.x),clamp(p.z,.9f,1.2f));
    if (d<r) {const float q=1-sat(d/r); p.z+=side*r*(1-std::sqrt(std::max(0.f,1-q*q)))*(side>0 ? 1.f : .3f);}
    return p;
}};
const Wing Upper{[](float s) {
    const float tip=rounded(s,2.0f,2.36f),lead=.98f-.05f*s-.27f*(1-tip),trail=.17f+.04f*s+.27f*(1-tip);
    return Section{{lead,s,2.125f+.012f*s},lead-trail,lerp(.098f,.080f,s/2.36f)*std::max(.03f,tip)};
}};
const Wing Tailplane{[](float s) {
    const float tip=rounded(s,1.0f,1.28f),lead=-3.02f-.17f*s-.22f*(1-tip),trail=-3.94f+.06f*s+.20f*(1-tip);
    return Section{{lead,s,1.405f},lead-trail,lerp(.080f,.055f,s/1.28f)*std::max(.03f,tip)};
}};
const Wing Upright{[](float s) {
    const float lead=section(s,{{1.20f,-3.40f},{1.42f,-2.94f},{1.60f,-3.05f},{2.10f,-3.26f},{2.28f,-3.38f},{2.36f,-3.50f},{2.39f,-3.66f}});
    const float trail=section(s,{{1.20f,-3.74f},{1.28f,-3.93f},{1.50f,-4.05f},{1.90f,-4.085f},{2.15f,-4.04f},{2.29f,-3.94f},{2.36f,-3.83f},{2.39f,-3.70f}});
    return Section{{lead,0,s},lead-trail,section(s,{{1.20f,.09f},{1.5f,.092f},{2.1f,.066f},{2.3f,.045f},{2.39f,.006f}}),{0,1}};
}};

constexpr float Fore=.10f,Aft=-1.95f;
V3 dome(float x,float v) {
    const float half=section(x,{{Aft,.006f},{-1.72f,.115f},{-1.35f,.225f},{-.95f,.290f},{-.62f,.302f},{-.30f,.262f},{-.08f,.175f},{.04f,.085f},{Fore,.006f}});
    const float top=section(x,{{Aft,1.715f},{-1.65f,1.835f},{-1.25f,1.985f},{-.90f,2.062f},{-.62f,2.070f},{-.36f,2.010f},{-.10f,1.875f},{Fore,1.737f}});
    const float a=.5f*Pi*sat(v),foot=deck(hull(x),half)+.003f;
    return {x,v<=0 ? 0.f : half*(std::pow(std::sin(a),.9f)+.05f*std::sin(2*a)),foot+(top-foot)*std::pow(std::max(0.f,std::cos(a)),.88f)};
}

struct Look {Mat line,a,b,trim; std::string_view name,number;};
Look look(int livery) {
    const Mat cream=enamel(0xf4ead2),black{0x15161b,.34f,.1f,0,Surface::Paint};
    switch (livery) {
        case 1: return {{0x2b1240,.5f},enamel(0xb6ee3a),cream,enamel(0xb6ee3a),"WHOOPS","7"};
        case 2: return {{0x8a6a10,.5f},black,cream,black,"BUZZ OFF","3"};
        case 3: return {{0x05070a,.5f},enamel(0xff4f8b),enamel(0x3fd3c4),enamel(0xffc53a),"LATE AGAIN","99"};
        case 4: return {{0x0d5a52,.5f},enamel(0xff7a3d),cream,enamel(0xff7a3d),"SPLASH ZONE","15"};
        default: return {{0x7c1c14,.5f},cream,enamel(0x1f4a5c),enamel(0xffc53a),"NO REFUNDS","11"};
    }
}

Scheme scheme(const Look& l,int livery,int detail) {
    Scheme s;
    const auto put=[&](Mat m,Fields in){s.push_back({m,std::move(in)});};
    const Mat cream=enamel(0xf4ead2);
    const Fields low{beyond(.44f),below(1.28f),ahead(-1.2f),behind(.2f)},high{above(2.03f),ahead(.1f),behind(1.05f)};
    const Fields body{within(.46f),below(1.80f)},tail{behind(-2.9f),above(1.56f),within(.1f)},flat{behind(-2.95f),beyond(.14f),above(1.34f),below(1.47f)};
    const Field slim=[](V3 p){return section(p.x,{{Stern,.066f},{-3,.146f},{-2,.275f},{-1,.46f}})-std::abs(p.y);}; // Clear of the tailplane.
    const auto diamonds=[&](Mat m,const Fields& in,V2 size,bool side) {
        s.push_back({m,in,[=](V3 p){return 200+p.x/size.x+(side ? p.z : std::abs(p.y))/size.y;},[=](V3 p){return 200+p.x/size.x-(side ? p.z : std::abs(p.y))/size.y;}});
    };
    const auto wave=[](float base,float size,float rate,float phase){return Field([=](V3 p){return base+size*std::sin(rate*p.x+phase)-p.z;});};
    if (livery==0) { // Harlequin.
        diamonds(l.a,{slim,behind(-1.15f)},{.40f,.62f},true);
        put(l.b,body+Fields{behind(-1.07f),ahead(-1.15f)});
        put(l.trim,body+Fields{ahead(1.02f)});
        put(l.b,body+Fields{ahead(.95f),behind(1.02f)});
        diamonds(l.a,low+Fields{beyond(1.95f)},{.44f,.70f},false);
        put(l.b,low+Fields{beyond(1.88f),within(1.95f)});
        diamonds(l.a,high+Fields{beyond(1.0f)},{.36f,.58f},false);
        put(l.b,high+Fields{beyond(.94f),within(1.0f)});
        put(l.trim,flat+Fields{beyond(.92f)});
        put(l.b,flat+Fields{beyond(.86f),within(.92f)});
    } else if (livery==1) {
        const auto rays=[&](const Fields& in,V2 from,float count,float phase){s.push_back({l.a,in,[=](V3 p){return 60+phase+std::atan2(std::abs(p.y)-from.y,p.x-from.x)*count;}});};
        rays(low+Fields{beyond(.55f)},{-1.5f,-.2f},8.5f,.2f);
        rays(high,{-.3f,-.1f},8.5f,.5f);
        s.push_back({l.a,body+Fields{behind(.2f)},[](V3 p){return 60+std::atan2(p.z-1.33f,.95f-p.x)*9.f+.5f;}});
        put(l.a,body+Fields{ahead(.90f)});
        put(l.b,body+Fields{ahead(.84f),behind(.90f)});
        put(l.a,tail);
        put(l.b,tail+Fields{above(2.08f)});
        rays(flat,{-2.7f,0},7.f,0);
    } else if (livery==2) { // A bee.
        const auto bands=[&](const Fields& in,float size,float at){s.push_back({l.a,in,[=](V3 p){return 40+(p.x-at)/size;}});};
        bands({slim,behind(-1.30f),ahead(-3.10f),[](V3 p){return hull(p.x).top+.012f-p.z;}},.30f,-1.30f);
        put(l.a,body+Fields{ahead(1.0f)});
        for (const auto& w : {low,high}) s.push_back({l.a,w+Fields{beyond(w[0]({0,0,3})>0 ? 1.15f : 2.0f)},[](V3 p){return 20+std::abs(p.y)/.24f;}});
        put(l.a,tail+Fields{above(1.98f)});
        put(l.a,flat+Fields{beyond(.80f)});
    } else if (livery==3) { // Confetti.
        constexpr std::array<V3,22> bits{{{.72f,1.50f,.4f},{.52f,1.10f,1.2f},{.30f,1.42f,2.1f},{.10f,1.12f,.2f},{-.12f,1.50f,1.0f},{-.30f,1.20f,2.6f},{-.52f,1.05f,.7f},{-.70f,1.42f,1.8f},
            {-.95f,1.18f,.1f},{-1.18f,1.50f,2.3f},{-1.35f,1.16f,1.4f},{-1.58f,1.36f,.5f},{-1.80f,1.58f,2.9f},{-1.95f,1.24f,1.1f},{-2.18f,1.44f,2.0f},{-2.42f,1.28f,.3f},{-2.62f,1.50f,1.5f},{-2.86f,1.34f,2.5f},
            {-3.18f,1.70f,.6f},{-3.36f,2.02f,1.9f},{-3.70f,1.74f,1.0f},{-3.82f,2.02f,2.4f}}};
        const std::array<Mat,4> colors{l.a,l.b,l.trim,cream};
        const auto strip=[&](View view,V2 at,float angle,Mat m,const Fields& in,float size){const V2 u=dir(angle)*(.085f*size),v=right(u)*.40f; put(m,in+outline(view,{at-u-v,at+u-v,at+u+v,at-u+v}));};
        for (std::size_t i=0;i<bits.size();++i) strip(aside,{bits[i].x,bits[i].y},bits[i].z,colors[i%4],Fields{within(.46f),beyond(.02f)},1);
        for (const auto& w : {low,high}) {
            const bool up=w[0]({0,0,3})>0;
            for (int i=0;i<(up ? 14 : 24);++i) for (float hand : {-1.f,1.f}) {
                const float y=up ? .22f+.145f*i : .62f+.112f*i,x=up ? .56f+.24f*std::sin(2.4f*i) : -.46f+.36f*std::sin(2.4f*i);
                strip(plan,{x,hand*y},hand*(1.9f*i),colors[std::size_t(i)%4],w,1.25f);
            }
        }
        put(l.a,body+Fields{ahead(1.02f)});
        for (int i=0;i<5;++i) for (float hand : {-1.f,1.f}) strip(plan,{-3.40f-.18f*std::sin(2.4f*i),hand*(.28f+.19f*i)},1.7f*i,colors[std::size_t(i+1)%4],flat,1);
    } else {
        put(l.b,body+Fields{wave(1.44f,.055f,5.2f,.4f)});
        put(l.a,body+Fields{wave(1.31f,.065f,4.3f,1.6f)});
        put(l.a,body+Fields{ahead(1.02f)});
        for (const auto& w : {low,high}) {
            const bool up=w[0]({0,0,3})>0;
            const float y=up ? 1.32f : 2.0f;
            const auto foam=[=](float g){return Field([=](V3 p){return std::abs(p.y)-y-g-.11f*std::sin(6.5f*p.x+.6f);});};
            if (detail<2) put(l.b,w+Fields{foam(0)});
            put(l.a,w+Fields{foam(.16f)});
        }
        put(l.b,tail+Fields{[](V3 p){return .05f*std::sin(6.f*p.x)+p.z-1.90f;}});
        put(l.a,tail+Fields{[](V3 p){return .05f*std::sin(6.f*p.x)+p.z-2.02f;}});
        put(l.b,flat+Fields{beyond(.72f)});
        put(l.a,flat+Fields{beyond(.84f)});
    }
    if (detail<2) for (float hand : {-1.f,1.f}) { // A roundel with the number.
        const Fields side{onSide(hand),beyond(.05f),within(.5f)};
        const V2 at{-.66f,1.375f};
        const int n=detail ? 8 : 28;
        const Mat ring=livery==0 ? l.b : l.a;
        for (const auto& [m,r] : {std::pair{ring,.255f},{cream,.218f}}) s.push_back({.m=m,.in=side+disc(aside,at,r,n),.mark=true});
        const float size=.24f,width=l.number.size()>1 ? 1.42f : .6f;
        figures(s,livery==1 ? enamel(0x4a2372) : livery==4 ? enamel(0x0d5a52) : Mat{0x15161b,.4f},aside,{at.x-hand*.5f*width*size,at.y-.5f*size},{hand*size,0},{0,size},l.number,side);
    }
    if (detail) return s;
    constexpr float w=.0055f;
    const auto line=[&](Field f,Fields in,float width=w){s.push_back(groove(l.line,std::move(f),width,std::move(in)));};
    line(ahead(.48f),body);
    line(ahead(1.16f),body+Fields{above(1.317f)}); // A gap for a word of advice.
    line(ahead(1.16f),body+Fields{below(1.253f)});
    line(ahead(-2.35f),body);
    line(above(1.30f),body+Fields{ahead(.48f),behind(1.16f)});
    line(leftOf(aside,{.48f,1.02f},{-2.35f,1.17f}),body+Fields{ahead(-2.35f),behind(.48f),beyond(.05f)});
    frame(s,l.line,aside,{{.40f,1.42f},{.12f,1.42f},{.12f,1.58f},{.40f,1.58f}},w,body+Fields{beyond(.1f)});
    for (int i=0;i<6;++i) put(Dark,body+Fields{beyond(.1f)}+outline(aside,{{.92f-.07f*i,1.10f},{.945f-.07f*i,1.10f},{.985f-.07f*i,1.21f},{.96f-.07f*i,1.21f}})); // The battery breathes here.
    for (const auto& side : {low,high}) {
        const bool up=side[0]({0,0,3})>0;
        line(up ? leftOf(spread,{.70f,0},{.62f,2.3f}) : leftOf(spread,{-.20f,.4f},{-.32f,3.2f}),side+Fields{within(up ? 2.2f : 3.1f)});
        if (!up) line(beyond(1.0f),side);
    }
    return s;
}

// Eighteen bare coils around the shaft, behind a guard ring.
void motor(Geo g,Mat trim,int detail) {
    const Mat copper{0xd07b3c,.30f,.72f},black{0x15171b,.45f,.3f};
    const Geo e=g.local({0,0,Shaft});
    Geo m=e;
    const int sides=detail==0 ? 36 : detail==1 ? 14 : 7;
    lathe(e,black,detail==2 ? 1 : 3,sides,[](float u){return V2{Snout+.001f,lerp(.17f,.404f,u)};},true);
    m.tube({Snout,0,0},{1.68f,0,0},.175f,black,sides,false);
    if (detail==2) {m.tube({1.32f,0,0},{1.60f,0,0},.35f,copper,sides); return;}
    const int coils=detail ? 9 : 18;
    for (int i=0;i<coils;++i) {
        const V2 d=dir(Tau*i/coils),n=dir(Tau*(i+.5f)/coils);
        const auto at=[](V2 q,float r,float x){return V3{x,q.x*r,q.y*r};};
        if (detail) m.beam(at(d,.17f,1.46f),at(d,.355f,1.46f),.20f,.130f,copper);
        else {
            m.beam(at(d,.17f,1.46f),at(d,.365f,1.46f),.150f,.030f,black);
            for (int k=0;k<5;++k) m.beam(at(d,.195f+.032f*k,1.46f),at(d,.221f+.032f*k,1.46f),.225f,.044f+.006f*k,copper);
            m.beam(at(d,.355f,1.46f),at(d,.372f,1.46f),.21f,.090f,Alloy);
        }
        m.beam(at(n,.18f,1.46f),at(n,.215f,1.46f),.20f,.022f,lit(0x6ee7ff,3.2f)); // The gaps glow.
    }
    m.torus({1.325f,0,0},{1,0,0},.300f,.013f,lit(0x6ee7ff,2.6f),sides,detail ? 4 : 8);
    // The guard ring stands on six stays.
    lathe(e,trim,detail ? 6 : 14,sides,[](float u){const V2 q=dir(Tau*u); return V2{1.635f+.040f*q.x,.388f-.019f*q.y};});
    for (int i=0;i<6;++i) {
        const V2 d=dir(Tau*(i+.5f)/6);
        m.beam({Snout-.02f,d.x*.394f,d.y*.394f},{1.63f,d.x*.394f,d.y*.394f},.014f,.034f,black);
    }
}
} // namespace

void jester(Aircraft& plane,Mat coat,int livery,int detail) {
    const Look l=look(livery);
    const Mat paint=livery ? coat : enamel(coat.color),carbon{0x1b1d20,.34f,.25f};
    Scheme cuts;
    if (!detail) cuts.push_back({.in={within(.225f),ahead(-1.30f),behind(-.25f),above(1.5f),below(1.80f)},.hole=true});
    {const Scheme coats=scheme(l,livery,detail); cuts.insert(cuts.end(),coats.begin(),coats.end());}

    Mesh half,body;
    Geo r{half},b{body};
    const int nv=detail==0 ? 26 : detail==1 ? 8 : 5;
    skin(r,paint,detail==0 ? 50 : detail==1 ? 10 : 7,nv,[&](float u,float v){return Hull(lerp(Stern,Snout,u),v);});
    const auto wicks=[&](Geo g){if (!detail) for (float y : {2.1f,2.5f,2.9f}) g.tube(Lower(y,1,1)+V3{.02f,0,0},Lower(y,1,1)-V3{.11f,0,.003f},.003f,Dark,4,false);};
    lifting(plane,r,Lower,{{.20f,.42f,.7f,1.2f,2.2f,2.95f,3.18f,3.30f,3.365f,3.39f,3.40f},{{1.05f,3.12f,{-.735f,-.645f},{.aileron=.42f},wicks}},detail ? .4f : .17f,16},paint,detail,cuts);
    lifting(plane,r,Upper,{{0,.5f,1.2f,2.0f,2.18f,2.28f,2.33f,2.352f,2.36f},{{.70f,2.12f,{.375f,.415f},{.aileron=.36f}}},detail ? .4f : .17f,14},paint,detail,cuts);
    lifting(plane,r,Tailplane,{{.03f,.5f,1.0f,1.14f,1.22f,1.26f,1.275f,1.28f},{{.16f,1.17f,{-3.50f,-3.50f},{.elevator=.50f}}},detail ? .4f : .16f,12},paint,detail,cuts);
    const Mat glazing=detail ? glass(0x20313a) : clear(92);
    const auto shell=[&](Mat m,float c,float d,int n){skin(r,m,detail==0 ? 30 : detail==1 ? 9 : 5,n,[&](float u,float v){return dome(lerp(Aft,Fore,.5f-.5f*std::cos(Pi*u)),lerp(c,d,v));});};
    shell(glazing,0,.90f,detail==0 ? 14 : detail==1 ? 4 : 2);
    shell(l.trim,.90f,1,detail==0 ? 2 : 1);
    if (!detail) skin(r,carbon,30,1,[&](float u,float v){const V3 p=dome(lerp(Aft,Fore,.5f-.5f*std::cos(Pi*u)),lerp(.90f,1.f,v)); return V3{p.x,std::max(0.f,p.y-.006f),p.z};},true);
    {
        // The hoop meets both wings at once.
        const V3 low=Lower(1.78f,chordwise(.44f),1),high=Upper(1.78f,chordwise(.50f),-1),c=(low+high)*.5f,u=unit(high-low),n=unit(cross(V3{0,1,0},u));
        const float a=.5f*len(high-low)+.030f,h=.375f;
        const auto hoop=[&](Mat m,float in,float out,float thick,int sides) {
            skin(r,m,detail==0 ? 56 : detail==1 ? 14 : 8,sides,[&](float s,float t) {
                const V2 q=dir(Tau*s),k=dir(Tau*t);
                const V3 p=c+u*(a*q.x)+n*(h*q.y),o=unit(u*(q.x/a)+n*(q.y/h));
                return p+o*lerp(in,out,.5f+.5f*k.x)+V3{0,thick*k.y,0};
            });
        };
        hoop(l.trim,-.045f,.020f,.017f,detail==0 ? 12 : detail==1 ? 4 : 3);
        if (detail<2) {
            const auto foot=[&](float x,float y){return V3{x,y,deck(hull(x),y)-.02f};};
            const auto head=[&](float x){return V3{x,.42f,Upper.height(.42f,x,-1)+.02f};};
            const V3 f0=foot(.98f,.27f),f1=foot(.30f,.28f),h0=head(.82f),h1=head(.36f);
            const int n0=detail ? 5 : 14;
            faired(r,f0,h0,.055f,.022f,carbon,n0); faired(r,f1,h1,.055f,.022f,carbon,n0); faired(r,f1,h0,.045f,.020f,carbon,n0);
            // Wires brace the hoops against the body.
            const V3 root{-.10f,.43f,1.03f},top=Upper(1.70f,chordwise(.55f),-1);
            for (float x : {0.f,-.22f}) r.tube(root+V3{x,0,0},top+V3{.4f*x,0,.004f},.0045f,Alloy,detail ? 3 : 6,false);
            r.tube(Upper(.46f,chordwise(.45f),-1),Lower(1.70f,chordwise(.36f),1)-V3{0,0,.004f},.0045f,Alloy,detail ? 3 : 6,false);
        }
    }
    if (!detail) {
        tub(r,-1.30f,-.25f,.225f,[](float x,float y){return deck(hull(x),y)-.002f;},1.07f,carbon);
        for (int i=0;i<12;++i) pane(r,Hull,false,{1.24f,.04f+.083f*i},{.007f,.007f},Alloy,8,.0015f);
        for (int i=0;i<10;++i) pane(r,Hull,false,{.56f+.115f*(i%5),i<5 ? .42f : .70f},{.007f,.007f},Alloy,8,.0015f);
    }
    mirrorBody(b,half);
    if (detail<2) tipLamps(b,{-.40f,3.392f,mid(3.39f)},{.085f,.022f,.024f},detail);
    lifting(plane,b,Upright,{{1.20f,1.28f,1.42f,1.60f,2.10f,2.24f,2.32f,2.365f,2.385f,2.39f},{{1.28f,2.33f,{Stern,Stern},{.rudder=.52f},[&](Geo g){if (!detail) g.ellipsoid({-4.088f,0,1.90f},{.020f,.014f,.018f},glass(0xdfe6ea,.2f),10,6);}}},detail ? .3f : .12f,14,false},paint,detail,cuts);
    dress({plane.body},body,cuts,paint,{},detail);
    Geo g{plane.body};
    motor(g,l.trim,detail);
    if (!detail) {
        office(g,{-.31f,0,1.52f},.20f,.20f,carbon);
        chair(g.local(Frame{{Eye.x+.02f,0,1.11f},{.86f,0,0},{0,.86f,0},{0,0,.86f}}),.44f,livery==3 ? Mat{0xff4f8b,.6f} : livery==1 ? Mat{0x8fbf2c,.6f} : Mat{0xd9a02c,.6f},carbon,0);
        g.tube({-.42f,3.05f,mid(3.05f)-.03f},{.12f,3.05f,mid(3.05f)-.03f},.008f,Alloy,8);
        for (float s : {-1.f,1.f}) {
            const auto flat=[&](float x,float v){V3 p=Hull(x,v); p.y*=s; return p;};
            const bool pale=livery!=2;
            script(g,flat,s<0,{.52f,.33f},{s*.055f,0},{0,-.075f},l.name,Mat{pale ? RGB(0xf4ead2) : RGB(0x15161b),.45f},3,.0025f);
            script(g,flat,s<0,{1.16f,.50f},{s*.021f,0},{0,-.024f},"DO NOT LICK",Mat{livery==2 ? RGB(0xf4ead2) : RGB(0x15161b),.45f},2,.0025f);
            const auto blade=[&](float w,float h){return Upright(h,w,-s);};
            if (livery==1 || livery==4) script(g,blade,s<0,{.42f,1.72f},{-s*.075f,0},{0,.13f},"PS-0",Mat{0x15161b,.45f},3,.0025f);
        }
    }
    {
        const V3 pivot{-3.62f,0,1.15f};
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{pivot,0,{}});
        Geo t{leg.mesh};
        constexpr float small=.080f;
        const V3 c{-.10f,0,3.72f*std::tan(radians(Stance))+small-pivot.z};
        warbird::wheel(t,c,small,.060f,detail,l.trim);
        t.beam(V3{.34f,0,-.045f},c+V3{.07f,0,.128f},.050f,.016f,carbon);
        if (detail<2) t.beam(V3{.02f,0,.10f},lerp(V3{.34f,0,-.045f},c+V3{.07f,0,.128f},.72f),.034f,.014f,carbon);
        if (detail<2) for (float s : {-1.f,1.f}) t.beam(c+V3{.07f,s*.038f,.128f},c+V3{0,s*.038f,-.01f},.026f,.008f,carbon);
        if (!detail) t.tube(c+V3{.07f,0,.10f},c+V3{.07f,0,.155f},.020f,Alloy,10);
    }
    for (float side : {-1.f,1.f}) {
        const V3 pivot{0,side*.86f,.80f};
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{pivot,0,{}});
        Geo t{leg.mesh};
        const V3 hub{0,0,Tyre-pivot.z};
        warbird::wheel(t,hub,Tyre,.175f,detail,l.trim);
        const V3 a{-.02f,-side*.64f,.13f},c=hub+V3{-.02f,-side*.115f,0};
        const auto bend=[&](float u){return bezier(a,a+V3{0,side*.22f,-.06f},c+V3{0,-side*.10f,.22f},c,u);};
        skin(t,paint,detail==0 ? 12 : 3,detail==0 ? 14 : 6,[&](float u,float v) {
            const V3 p=bend(u),d=unit(bend(std::min(1.f,u+.02f))-bend(std::max(0.f,u-.02f))),n=cross(d,V3{1,0,0});
            const V2 e=dir(Tau*v);
            return p+V3{1,0,0}*(lerp(.12f,.070f,u)*e.x*(e.x<0 ? 1.3f : .8f))+n*(lerp(.024f,.016f,u)*e.y);
        },true);
        if (detail<2) t.tube(c+V3{.02f,-side*.02f,0},hub,.034f,Alloy,detail ? 6 : 12);
    }
    const Propeller& p=JesterFit.props[0];
    auto& prop=plane.props.emplace_back(Aircraft::Prop{p.hub,p.turn,{}});
    Geo hub{prop.mesh};
    blades(hub,p,{.root=.14f,.chord={{.14f,.09f},{.26f,.15f},{.46f,.205f},{.66f,.200f},{.85f,.150f},{.95f,.10f},{1,.04f}},.thick=.14f,.tip=.86f,.m={0x17191c,.3f,.2f},.end=livery==2 ? enamel(0xffd23f) : l.trim,.sweep=.09f},detail);
    Mesh cone;
    lathe({cone},paint,detail==0 ? 16 : detail==1 ? 6 : 3,detail==0 ? 32 : detail==1 ? 12 : 6,[](float u){return V2{.255f-.325f*u,.176f*std::pow(std::max(0.f,1-std::pow(1-u,2.f)),.5f)+.0005f};},true);
    Scheme nose{{l.trim}};
    if (detail<2) nose.push_back({livery==2 ? enamel(0xffd23f) : l.a,{},[](V3 q){return 10+5*std::atan2(q.y,q.z)/Pi+2.4f*q.x;}}); // It curls like a sweet.
    dress(hub,cone,nose,paint,{},detail);
    if (detail<2) hub.cone({-.069f,0,0},{-.070f,0,0},.175f,.175f,Alloy,detail ? 12 : 32);
}

constinit const Fittings JesterFit{
    .lamp={.12f,.62f,.98f},.jets={{}},.nozzle=0,
    .tip={-.40f,3.40f,1.09f},.tail={-4.09f,0,1.90f},
    .eye=Eye,.main={0,.86f,.80f},.noseRadius=.080f,.mainRadius=Tyre,.halfWidth=0,
    .paint=0xe3412f,.burner=0x6ee7ff,.draw=jester,.muzzle={1.22f,1.70f,2.15f},
    .nose={-3.62f,0,1.15f},
    .props={{{.hub={Spin,0,Shaft},.radius=.95f,.chord=.205f,.blades=3}}},
    .coats={0x5b2a86,0xffd23f,0x232a3a,0x2fb3a3},
};

} // namespace night

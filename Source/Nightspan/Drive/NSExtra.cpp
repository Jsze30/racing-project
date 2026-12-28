#include "NSWarbird.h"

namespace night {
namespace {
using namespace warbird;

// Extra 330SC: 7.5 m span, 6.67 m long, 9.8 m2 of wing, a 2 m propeller. The origin lies under the main wheels, tail up.
constexpr float Shaft=1.30f,Spin=1.335f,Snout=1.20f,Hinge=-4.42f,Stance=11;
constexpr V3 Eye{-1.43f,0,1.875f};
constexpr float Tyre=.178f;

Ring hull(float x) {
    return {section(x,{{Hinge,.062f},{-4.0f,.125f},{-3,.255f},{-2,.360f},{-1.2f,.405f},{-.4f,.425f},{.3f,.420f},{.75f,.385f},{1.05f,.315f},{Snout,.255f}}),
            section(x,{{Hinge,1.505f},{-3.9f,1.57f},{-3.2f,1.675f},{-2.5f,1.775f},{-1.6f,1.775f},{-.6f,1.755f},{0,1.725f},{.5f,1.665f},{.95f,1.585f},{Snout,1.520f}}),
            section(x,{{Hinge,1.33f},{-3,1.31f},{-1.5f,1.28f},{Snout,1.29f}}),
            section(x,{{Hinge,1.135f},{-4,1.075f},{-3,.945f},{-1.8f,.815f},{-.8f,.775f},{.2f,.80f},{.7f,.89f},{1.05f,1.0f},{Snout,1.070f}}),
            section(x,{{Hinge,2.1f},{-2.5f,2.5f},{-.5f,2.7f},{.7f,2.4f},{Snout,2.1f}})};
}
const auto Hull=loft(hull);

constexpr float mid(float s) {return 1.03f+.018f*s;}
Section wingAt(float s) {
    const float t=sat((s-3.66f)/.09f),tip=std::sqrt(std::max(0.f,1-t*t));
    const float lead=.150f-.075f*s-.05f*(1-tip),trail=-1.650f+.180f*s+.02f*t;
    return {{lead,s,mid(s)},lead-trail,lerp(.265f,.104f,sat(s/3.7f))*std::max(.09f,tip)};
}
V3 fillet(V3 p,float side) {
    const float r=section(p.x,{{-1.64f,.01f},{-1.3f,.11f},{-.8f,.09f},{0,.05f},{.15f,.01f}}),d=std::abs(p.y)-flank(hull(p.x),clamp(p.z,.9f,1.2f));
    if (d<r) {const float q=1-sat(d/r); p.z+=side*r*(1-std::sqrt(std::max(0.f,1-q*q)))*(side>0 ? 1.f : .35f);}
    return p;
}
const Wing Main{wingAt,fillet};
const Wing Tailplane{[](float s) {
    const float t=sat((s-1.52f)/.06f),tip=std::sqrt(std::max(0.f,1-t*t)),lead=-3.70f-.150f*s-.03f*(1-tip),trail=-4.68f+.10f*s;
    return Section{{lead,s,1.43f},lead-trail,lerp(.105f,.062f,s/1.58f)*std::max(.03f,tip)};
}};
const Wing Upright{[](float s) {
    const float lead=section(s,{{1.12f,-4.20f},{1.45f,-3.84f},{1.62f,-3.93f},{2.45f,-4.235f},{2.53f,-4.29f},{2.57f,-4.38f}});
    const float trail=section(s,{{1.12f,-4.66f},{1.20f,-4.83f},{1.40f,-4.93f},{2.0f,-4.95f},{2.45f,-4.935f},{2.54f,-4.90f},{2.57f,-4.80f}});
    return Section{{lead,0,s},lead-trail,section(s,{{1.12f,.105f},{1.5f,.112f},{2.4f,.070f},{2.52f,.050f},{2.57f,.008f}}),{0,1}};
}};

constexpr float Fore=-.56f,Aft=-2.66f;
V3 dome(float x,float v) {
    const float half=section(x,{{Aft,.006f},{-2.45f,.115f},{-2.1f,.225f},{-1.7f,.295f},{-1.35f,.315f},{-1.0f,.285f},{-.75f,.195f},{-.62f,.095f},{Fore,.006f}});
    const float top=section(x,{{Aft,1.780f},{-2.4f,1.885f},{-2.05f,2.000f},{-1.7f,2.075f},{-1.4f,2.095f},{-1.1f,2.045f},{-.82f,1.920f},{Fore,1.760f}});
    const float a=.5f*Pi*sat(v),foot=deck(hull(x),half)+.003f;
    return {x,v<=0 ? 0.f : half*(std::pow(std::sin(a),.9f)+.05f*std::sin(2*a)),foot+(top-foot)*std::pow(std::max(0.f,std::cos(a)),.88f)};
}

struct Look {Mat line,a,b,c,ink; std::string_view name,number;};
Look look(int livery) {
    const Mat white=enamel(0xecebe5),black{0x121417,.35f,.1f,0,Surface::Paint};
    switch (livery) {
        case 1: return {{0x8a6a10,.5f},enamel(0x16264a),enamel(0xf0efe8),enamel(0x2f6fb5),enamel(0x16264a),"SUNNY SIDE","12"};
        case 2: return {{0x05070a,.5f},enamel(0x9adf2c),enamel(0x49545c),white,enamel(0x9adf2c),"ACID TEST","66"};
        case 3: return {{0x7f3410,.5f},enamel(0x0f6d6d),white,black,white,"TANGERINE","27"};
        case 4: return {{0x2b1240,.5f},enamel(0xff4f7d),enamel(0xffc24d),white,white,"VESPER AIR","5"};
        default: return {{0xa9a79f,.5f},enamel(0xd3202c),enamel(0x17305f),black,white,"HELIX AERO","1"};
    }
}

Scheme scheme(const Look& l,int livery,int detail) {
    Scheme s;
    const auto put=[&](Mat m,Fields in){s.push_back({m,std::move(in)});};
    const Mat white=enamel(0xecebe5);
    const Field top=[](V3 p){return p.z-mid(std::abs(p.y));},low=[](V3 p){return mid(std::abs(p.y))-p.z;};
    const Fields upper{beyond(.44f),top,behind(.3f),ahead(-2)},lower{beyond(.40f),low,behind(.3f),ahead(-2)};
    const Fields sides{within(.45f)},tail{behind(-3.6f),above(1.0f)},plane2{behind(-3.6f),beyond(.13f),above(1.33f),below(1.52f)};
    const auto over=[](std::initializer_list<V2> line){return [l=std::vector<V2>(line)](V3 p) { // Above a curve along the side.
        std::size_t i=1;
        while (i+1<l.size() && p.x>l[i].x) ++i;
        const float t=sat((p.x-l[i-1].x)/(l[i].x-l[i-1].x));
        return p.z-lerp(l[i-1].y,l[i].y,t*t*(3-2*t));
    };};
    const auto beneath=[](Field f){return [=](V3 p){return -f(p);};};
    const auto rays=[&](const Fields& side,Mat m,V2 from,float count,float phase) {
        s.push_back({m,side,[=](V3 p){return 40+phase+std::atan2(std::abs(p.y)-from.y,p.x-from.x)*count;}});
    };
    const auto checks=[&](const Fields& side,Mat m,float size) {
        s.push_back({m,side,[=](V3 p){return 20+p.x/size;},[=](V3 p){return 20+std::abs(p.y)/size;}});
    };
    if (livery==0) {
        const Field a=over({{-5,1.62f},{-3,1.46f},{-1,1.22f},{.6f,1.18f},{1.3f,1.30f}}),b=over({{-5,1.50f},{-3,1.34f},{-1,1.06f},{.6f,.98f},{1.3f,1.12f}});
        put(l.b,sides+Fields{beneath(b)});
        put(l.a,sides+Fields{b,beneath(a)});
        put(l.a,sides+Fields{ahead(1.02f)});
        rays(upper+Fields{beyond(1.2f)},l.a,{-1.9f,.35f},8.f,.3f);
        put(l.b,upper+Fields{beyond(3.30f)});
        checks(lower+Fields{beyond(.9f)},l.b,.36f);
        put(l.b,{above(2.22f),behind(-3.6f)});
        put(l.a,{above(2.10f),below(2.22f),behind(-3.6f)});
        put(l.a,plane2+Fields{leftOf(spread,{-4.9f,1.05f},{-3.6f,.75f})});
    } else if (livery==1) {
        const Field a=over({{-5,1.40f},{-3.4f,1.62f},{-1.8f,1.30f},{0,1.02f},{1.3f,1.0f}});
        put(l.b,sides+Fields{[=](V3 p){return .045f-a(p);}});
        put(l.a,sides+Fields{beneath(a)});
        put(l.a,sides+Fields{ahead(.80f)});
        put(l.b,sides+Fields{ahead(.74f),behind(.80f)});
        for (const auto& w : {upper,lower}) {
            const auto edge=[&](float g){return Field([=](V3 p){const float y=std::abs(p.y); return p.x+.42f+.36f*std::sin(1.9f*y+.7f)-.12f*y+g;});};
            put(l.b,w+Fields{edge(.05f)});
            put(l.a,w+Fields{edge(0)});
            put(l.a,w+Fields{beyond(3.42f)});
        }
        put(l.a,tail+Fields{leftOf(aside,{-5,1.95f},{-3.8f,2.35f}),within(.12f)});
        put(l.b,tail+Fields{leftOf(aside,{-3.8f,2.35f},{-5,1.95f}),leftOf(aside,{-5,1.90f},{-3.8f,2.30f}),within(.12f)});
        put(l.a,plane2+Fields{beyond(1.20f)});
    } else if (livery==2) {
        for (int i=0;i<4;++i) { // Shards that run up toward the tail.
            const float x=.95f-1.18f*i;
            put(i%2 ? l.b : l.a,sides+Fields{beyond(.04f)}+outline(aside,{{x,.75f+.10f*i},{x-.16f,1.62f-.02f*i},{x-.98f,.78f+.12f*i}}));
        }
        put(l.a,upper+outline(spread,{{.25f,.9f},{-1.05f,2.05f},{-1.62f,.6f}}));
        put(l.b,upper+outline(spread,{{.20f,1.75f},{-1.0f,3.1f},{-1.2f,2.15f}}));
        put(l.a,upper+outline(spread,{{.2f,2.65f},{-.1f,3.9f},{-1.2f,3.9f},{-.98f,3.2f}}));
        s.push_back({l.a,lower+Fields{beyond(.7f)},[](V3 p){return 20+(p.x+.6f*std::abs(p.y))/.34f;}});
        put(l.b,tail+outline(aside,{{-3.8f,1.62f},{-4.95f,2.62f},{-5.0f,1.75f}})+Fields{within(.12f)});
        put(l.a,tail+Fields{leftOf(aside,{-5,2.30f},{-3.8f,2.42f}),within(.12f)});
        put(l.a,plane2+outline(spread,{{-3.7f,.5f},{-4.05f,1.7f},{-4.8f,1.7f}}));
    } else if (livery==3) {
        const Field a=over({{-5,1.34f},{-3,1.30f},{-1,1.13f},{1.3f,1.10f}});
        put(l.b,sides+Fields{[=](V3 p){return .035f-a(p);}});
        put(l.a,sides+Fields{beneath(a)});
        s.push_back({l.b,sides+Fields{ahead(.62f)},[](V3 p){return 10+(p.x-.62f)/.145f;},[](V3 p){return 6+6*std::atan2(std::abs(p.y),p.z-Shaft)/Pi;}});
        for (const auto& w : {upper,lower}) {
            put(l.a,w+Fields{beyond(2.15f)});
            checks(w+Fields{beyond(2.15f),within(2.90f)},l.b,.25f);
        }
        put(l.a,{above(1.98f),behind(-3.6f)});
        s.push_back({l.b,{above(1.98f),below(2.28f),behind(-3.6f)},[](V3 p){return (p.x+6)/.15f;},[](V3 p){return (p.z-1.98f)/.15f;}});
        put(l.a,plane2+Fields{beyond(.95f)});
    } else {
        const Field a=over({{-5,1.86f},{-3.2f,1.42f},{-1.2f,1.36f},{.2f,1.18f},{1.3f,1.40f}});
        put(l.c,sides+Fields{[=](V3 p){return .040f-a(p);}});
        put(l.a,sides+Fields{beneath(a)});
        put(l.b,sides+Fields{[=](V3 p){return -.20f-a(p);}});
        for (const auto& w : {upper,lower}) {
            const auto arc=[&](float r){return Field([=](V3 p){return len(V2{p.x+2.3f,std::abs(p.y)-.4f})-r;});};
            put(l.a,w+Fields{arc(1.85f)});
            put(l.c,w+Fields{arc(2.35f)});
            put(l.b,w+Fields{arc(2.47f)});
            put(l.a,w+Fields{arc(2.95f)});
        }
        put(l.b,tail+Fields{leftOf(aside,{-5,2.05f},{-3.8f,2.25f}),within(.12f)});
        put(l.a,plane2+Fields{beyond(.80f)});
    }
    if (detail<2) for (float hand : {-1.f,1.f}) { // Numbers for the judges.
        const float size=.30f,width=l.number.size()>1 ? 1.42f : .6f;
        figures(s,livery==3 ? white : livery==0 ? l.a : l.ink,aside,{-4.62f-hand*.5f*width*size,1.66f},{hand*size,0},{0,size},l.number,{onSide(hand),beyond(.004f),within(.10f)});
    }
    if (detail) return s;
    soot(s,spread,{-.08f,.17f},{-1.95f,.19f},.22f,{below(1.0f),within(.45f)});
    constexpr float w=.005f;
    const auto line=[&](Field f,Fields in,float width=w){s.push_back(groove(l.line,std::move(f),width,std::move(in)));};
    line(ahead(.40f),sides);
    line(above(1.31f),sides+Fields{ahead(.40f),behind(Snout)});
    line(ahead(-3.42f),sides+Fields{above(.9f)});
    line(leftOf(aside,{.40f,1.02f},{-3.42f,1.10f}),sides+Fields{ahead(-3.42f),behind(.40f),beyond(.05f)});
    frame(s,l.line,aside,{{.30f,1.44f},{.02f,1.44f},{.02f,1.60f},{.30f,1.60f}},w,sides+Fields{beyond(.1f)});
    for (int i=0;i<5;++i) line(leftOf(aside,{.86f-.055f*i,1.12f},{.80f-.055f*i,1.22f}),sides+Fields{above(1.115f),below(1.225f),beyond(.1f),ahead(.5f),behind(.95f)},.014f);
    for (const auto& side : {upper,lower}) {
        line(beyond(1.10f),side);
        frame(s,l.line,spread,{{-.42f,1.80f},{-.42f,1.95f},{-.57f,1.95f},{-.57f,1.80f}},w,side);
    }
    s.push_back({l.c,upper+disc(plan,{-.30f,.80f},.040f,12)});
    return s;
}
} // namespace

void extra(Aircraft& plane,Mat coat,int livery,int detail) {
    const Look l=look(livery);
    const Mat paint=livery ? coat : enamel(coat.color),carbon{0x1b1d20,.34f,.25f},black{0x121417,.5f};
    Scheme cuts;
    if (detail<2) {
        cuts.push_back({.in=outline(front,teardrop({.150f,1.335f},.062f,{.185f,1.325f},.052f,16))+Fields{ahead(1.0f)},.hole=true});
        cuts.push_back({.in=outline(front,teardrop({-.185f,1.325f},.052f,{-.150f,1.335f},.062f,16))+Fields{ahead(1.0f)},.hole=true});
        cuts.push_back({.in=outline(front,teardrop({-.075f,1.105f},.030f,{.075f,1.105f},.030f,16))+Fields{ahead(1.0f)},.hole=true});
    }
    if (!detail) cuts.push_back({.in={within(.245f),ahead(-1.97f),behind(-.91f),above(1.5f),below(1.80f)},.hole=true});
    {const Scheme coats=scheme(l,livery,detail); cuts.insert(cuts.end(),coats.begin(),coats.end());}

    Mesh half,body;
    Geo r{half},b{body};
    const int nv=detail==0 ? 26 : detail==1 ? 9 : 5;
    skin(r,paint,detail==0 ? 58 : detail==1 ? 14 : 8,nv,[&](float u,float v){return Hull(lerp(Hinge,Snout,u),v);});
    skin(r,paint,detail==0 ? 5 : 1,nv,[&](float u,float v) { // The blunt front of the cowl.
        const V3 a=Hull(Snout,v),c{Snout,.12f*std::sin(Pi*v),Shaft+.12f*std::cos(Pi*v)};
        V3 p=lerp(a,c,1-std::cos(.5f*Pi*u)); p.x=Snout+.040f*std::sin(.5f*Pi*u); return p;
    });
    // Spades hang below the ailerons on arms and take the load off the stick.
    const auto spade=[&](Geo g) {
        const V3 root=Main(2.05f,.82f,-1),foot=root+V3{.44f,0,-.155f};
        g.beam(root+V3{0,0,.02f},root+V3{.03f,0,-.10f},.030f,.012f,carbon);
        g.beam(root+V3{.03f,0,-.10f},foot,.024f,.012f,carbon);
        const auto blade=[&](float u,float v,float side){const float y=2*v-1; return foot+V3{lerp(.13f,-.11f,u)-.05f*std::abs(y)*(1-u),.155f*y*(1-.10f*u),side*.007f*std::sin(Pi*std::min(1.f,u+.05f))-.03f*u};};
        for (float side : {1.f,-1.f}) skin(g,l.a,detail ? 1 : 5,detail ? 1 : 6,[&](float u,float v){return blade(u,v,side);},side>0);
    };
    lifting(plane,r,Main,{{.20f,.41f,.47f,.55f,1.0f,1.4f,2.6f,3.66f,3.71f,3.735f,3.75f},{{1.36f,3.665f,{-.945f,-.715f},{.aileron=.42f},spade}},detail ? .40f : .20f,18},paint,detail,cuts);
    lifting(plane,r,Tailplane,{{.03f,.8f,1.52f,1.56f,1.58f},{{.20f,1.535f,{-4.13f,-4.13f},{.elevator=.50f}}},.20f,12},paint,detail,cuts);
    // One clear shell on a slim carbon frame.
    const Mat glazing=detail ? glass(0x20313a) : clear(92);
    const auto shell=[&](Mat m,float c,float d,int n){skin(r,m,detail==0 ? 34 : detail==1 ? 9 : 5,n,[&](float u,float v){return dome(lerp(Aft,Fore,.5f-.5f*std::cos(Pi*u)),lerp(c,d,v));});};
    shell(glazing,0,.91f,detail==0 ? 14 : detail==1 ? 5 : 2);
    shell(carbon,.91f,1,detail==0 ? 2 : 1);
    if (!detail) skin(r,carbon,34,1,[&](float u,float v){const V3 p=dome(lerp(Aft,Fore,.5f-.5f*std::cos(Pi*u)),lerp(.91f,1.f,v)); return V3{p.x,std::max(0.f,p.y-.006f),p.z};},true);
    if (detail<2) {
        const auto duct=[&](V3 c,float w,float h){hose(r,black,3,16,[=](float t){return c-V3{.34f*t,0,0};},[=](float t){return V2{w*(1-.95f*t*t),h*(1-.95f*t*t)};},true);};
        duct({1.235f,.1675f,1.330f},.080f,.062f);
        duct({1.225f,0,1.105f},.106f,.031f);
        const auto pipe=[](float t){return bezier(V3{.36f,.17f,.92f},V3{.20f,.17f,.78f},V3{.10f,.17f,.735f},V3{-.12f,.17f,.725f},t);};
        hose(r,Hot,detail ? 3 : 12,detail ? 6 : 16,pipe,[](float){return V2{.036f,.036f};});
        if (!detail) hose(r,Mat{0x0c0b0a,.9f},2,16,[&](float t){return pipe(1-.3f*t);},[](float t){return V2{.031f*(1-.95f*t*t),.031f*(1-.95f*t*t)};},true);
    }
    if (!detail) {
        tub(r,-1.97f,-.91f,.245f,[](float x,float y){return deck(hull(x),y)-.002f;},1.10f,carbon);
        for (float x : {.44f,1.12f}) for (int i=0;i<9;++i) pane(r,Hull,false,{x,.12f+.085f*i},{.007f,.007f},Alloy,8,.0015f);
        for (int i=0;i<5;++i) pane(r,Hull,false,{.50f+.13f*i,.487f},{.007f,.007f},Alloy,8,.0015f);
    }
    mirrorBody(b,half);
    if (detail<2) tipLamps(b,{-.24f,3.742f,mid(3.74f)},{.085f,.018f,.020f},detail);
    lifting(plane,b,Upright,{{1.12f,1.2f,1.45f,1.62f,2.45f,2.50f,2.54f,2.57f},{{1.13f,2.55f,{Hinge,Hinge},{.rudder=.52f},[&](Geo g){if (!detail) g.ellipsoid({-4.957f,0,2.20f},{.022f,.014f,.018f},glass(0xdfe6ea,.2f),10,6);}}},detail ? .3f : .13f,14,false},paint,detail,cuts);
    dress({plane.body},body,cuts,paint,{},detail);
    Geo g{plane.body};
    if (!detail) {
        office(g,{-.93f,0,1.52f},.215f,.20f,carbon);
        g.beam({-1.88f,0,1.30f},{-1.95f,0,1.86f},.36f,.03f,carbon);
        // The frame at the left tip shows the pilot his angles.
        const V3 t{-.45f,-3.76f,mid(3.75f)};
        const Mat rod{0x202327,.5f,.3f};
        const std::array<V3,4> sight{t+V3{.30f,-.02f,0},t+V3{-.42f,-.02f,0},t+V3{-.06f,-.03f,.40f},t+V3{-.06f,-.03f,-.40f}};
        g.tube(t+V3{0,.03f,0},t+V3{0,-.03f,0},.010f,rod,6);
        for (int i=0;i<2;++i) for (int j=2;j<4;++j) g.tube(sight[std::size_t(i)],sight[std::size_t(j)],.0055f,rod,6);
        g.tube(sight[0],sight[1],.0055f,rod,6); g.tube(sight[2],sight[3],.0055f,rod,6);
        const float z=mid(3.2f);
        g.tube({-.12f,3.2f,z-.02f},{.22f,3.2f,z-.02f},.008f,Alloy,8);
        for (float s : {-1.f,1.f}) {
            const auto flat=[&](float x,float v){V3 p=Hull(x,v); p.y*=s; return p;};
            script(g,flat,s<0,{-.18f,.36f},{s*.066f,0},{0,-.082f},l.name,livery==0 ? Mat{0x17305f,.45f} : livery==1 ? Mat{0x16264a,.45f} : Mat{l.ink.color,.45f},3,.0025f);
            script(g,flat,s<0,{.16f,.25f},{s*.022f,0},{0,-.022f},"AVGAS",Mat{l.line.color,.5f},2,.0025f);
            script(g,flat,s<0,{-2.32f,.42f},{s*.024f,0},{0,-.026f},"RESCUE",Mat{0xc8202a,.5f},2,.0025f);
            script(g,flat,s<0,{-3.02f,.50f},{s*.050f,0},{0,-.13f},livery==0 ? "PS-331" : livery==1 ? "PS-332" : livery==2 ? "PS-333" : livery==3 ? "PS-334" : "PS-335",Mat{livery==1 ? RGB(0xf0efe8) : RGB(0xecebe5),.45f},3,.0025f);
        }
    }
    // Tail wheel on a steel spring, main wheels in spats on carbon legs. Nothing folds.
    {
        const V3 pivot{-4.60f,0,1.16f};
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{pivot,0,{}});
        Geo t{leg.mesh};
        constexpr float small=.076f;
        const V3 c{0,0,4.60f*std::tan(radians(Stance))+small-pivot.z};
        warbird::wheel(t,c,small,.052f,detail);
        t.beam(V3{.34f,0,-.02f},c+V3{.07f,0,.125f},.045f,.014f,{0x24272b,.45f,.5f});
        if (detail<2) for (float s : {-1.f,1.f}) t.beam(c+V3{.07f,s*.034f,.125f},c+V3{0,s*.034f,-.01f},.026f,.008f,{0x24272b,.45f,.5f});
        if (!detail) t.tube(c+V3{.07f,0,.10f},c+V3{.07f,0,.15f},.020f,Alloy,10);
    }
    for (float side : {-1.f,1.f}) {
        const V3 pivot{0,side*.88f,.80f};
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{pivot,0,{}});
        Mesh raw;
        Geo t{raw};
        const V3 hub{0,0,Tyre-pivot.z};
        warbird::wheel(t,hub,Tyre,.125f,detail);
        // The spat is a drop, open below the axle.
        const auto spat=loft([&](float x){return Ring{section(x,{{-.62f,.004f},{-.45f,.034f},{-.2f,.078f},{0,.098f},{.14f,.096f},{.25f,.066f},{.30f,.004f}}),
            section(x,{{-.62f,.215f},{-.4f,.275f},{-.1f,.375f},{.08f,.392f},{.22f,.335f},{.30f,.235f}}),.215f,
            section(x,{{-.62f,.205f},{-.4f,.155f},{-.2f,.092f},{.05f,.072f},{.2f,.110f},{.30f,.205f}}),2.4f};});
        Mesh shoe;
        Geo q{shoe};
        skin(q,paint,detail==0 ? 26 : detail==1 ? 8 : 4,detail==0 ? 18 : detail==1 ? 6 : 3,[&](float u,float v){return spat(lerp(-.62f,.30f,.5f-.5f*std::cos(Pi*u)),v)-Up*pivot.z;});
        Mesh whole;
        mirrorBody({whole},shoe);
        Scheme trim;
        if (detail<2) trim.push_back({.in={below(.105f),ahead(-.19f),behind(.19f)},.hole=true});
        trim.push_back({l.a,{[](V3 p){return p.z-.23f+.12f*p.x;}}});
        if (detail<2) trim.push_back(groove(enamel(0xecebe5),[](V3 p){return p.z-.23f+.12f*p.x;},.024f));
        dress(t,whole,trim,paint,{0,0,pivot.z},detail);
        // A flat spring leg with a cuff at the body.
        const V3 a{-.02f,-side*.72f,.10f},c{-.02f,-side*.005f,-.425f};
        const auto bend=[&](float u){return bezier(a,a+V3{0,side*.34f,-.06f},c+V3{0,-side*.14f,.13f},c,u);};
        skin(t,paint,detail==0 ? 10 : 3,detail==0 ? 14 : 6,[&](float u,float v) {
            const V3 p=bend(u),d=unit(bend(std::min(1.f,u+.02f))-bend(std::max(0.f,u-.02f))),n=cross(d,V3{1,0,0});
            const V2 e=dir(Tau*v);
            return p+V3{1,0,0}*(lerp(.13f,.085f,u)*e.x*(e.x<0 ? 1.35f : .8f))+n*(lerp(.026f,.017f,u)*e.y);
        },true);
        leg.mesh=std::move(raw);
    }
    // Three broad scimitar blades of dark composite.
    const Propeller& p=ExtraFit.props[0];
    auto& prop=plane.props.emplace_back(Aircraft::Prop{p.hub,p.turn,{}});
    Geo hub{prop.mesh};
    blades(hub,p,{.root=.14f,.chord={{.14f,.10f},{.25f,.155f},{.45f,.215f},{.65f,.215f},{.85f,.165f},{.95f,.11f},{1,.045f}},.thick=.14f,.tip=.90f,.m={0x17191c,.3f,.2f},.end=livery==0 ? enamel(0xd3202c) : l.a.color==0x9adf2c ? enamel(0x9adf2c) : enamel(0xecebe5),.sweep=.06f},detail);
    Mesh cone;
    lathe({cone},paint,detail==0 ? 16 : detail==1 ? 6 : 3,detail==0 ? 32 : detail==1 ? 12 : 6,[](float u){return V2{.385f-.485f*u,.188f*std::pow(std::max(0.f,1-std::pow(1-u,1.9f)),.66f)+.0005f};},true);
    Scheme nose{{livery==3 ? l.c : l.a}};
    if (livery==0) nose.push_back({l.b,{behind(-.02f)}});
    if (livery==4) nose.push_back({l.b,{behind(.12f)}});
    dress(hub,cone,nose,paint,{},detail);
    if (detail<2) hub.cone({-.099f,0,0},{-.10f,0,0},.186f,.186f,Alloy,detail ? 12 : 32);
}

constinit const Fittings ExtraFit{
    .lamp={.02f,.60f,.85f},.jets={{}},.nozzle=0,
    .tip={-.24f,3.75f,1.10f},.tail={-4.96f,0,2.20f},
    .eye=Eye,.main={0,.88f,.80f},.noseRadius=.076f,.mainRadius=Tyre,.halfWidth=0,
    .paint=0xeceae3,.burner=0,.draw=extra,.muzzle={.33f,1.88f,1.06f},
    .nose={-4.60f,0,1.16f},
    .props={{{.hub={Spin,0,Shaft},.radius=1.f,.chord=.215f,.blades=3}}},
    .coats={0xf4c21f,0x14181d,0xee6a1f,0x4d2170},
};

} // namespace night

#include "NSWarbird.h"

namespace night {
namespace {
using namespace warbird;

// P-51D by its three-view, 108 pixels to the metre. The origin lies under the main wheels with the tail up.
constexpr float Shaft=1.965f,Spin=2.22f,Hinge=-6.46f,Stern=-6.46f,Snout=2.10f,Arch=-1.05f;
constexpr V3 Pivot{-.22f,1.90f,1.47f},Eye{-1.62f,0,2.60f};
constexpr float Wheel=.343f,Sweep=.52f;

Ring hull(float x) {
    return {section(x,{{Stern,.066f},{-5.96f,.125f},{-5.1f,.212f},{-4.04f,.290f},{-2.75f,.372f},{-1.1f,.440f},{.4f,.448f},{1.2f,.425f},{1.75f,.388f},{Snout,.348f}}),
            section(x,{{Stern,2.36f},{-5.5f,2.42f},{-4.56f,2.475f},{-3.95f,2.495f},{-2.94f,2.545f},{-1.6f,2.545f},{-.56f,2.54f},{.12f,2.51f},{1.23f,2.425f},{1.8f,2.345f},{Snout,2.300f}}),
            section(x,{{Stern,2.12f},{-5,2.05f},{-3,1.95f},{-1,1.90f},{1.2f,1.90f},{Snout,1.93f}}),
            section(x,{{Stern,1.79f},{-5.44f,1.565f},{-4.6f,1.48f},{-4.05f,1.435f},{-3.45f,1.33f},{-2.9f,1.26f},{-1.8f,1.235f},{-.6f,1.215f},{.3f,1.19f},{1.23f,1.25f},{1.8f,1.345f},{Snout,1.425f}}),
            section(x,{{Stern,2.0f},{-3,2.1f},{-1,2.35f},{1,2.4f},{Snout,2.05f}})};
}
const auto Hull=loft(hull);

constexpr float mid(float s) {return 1.36f+.0925f*(s>.5f ? s-.5f : 0.f);}
Section wingAt(float s) {
    const float t=sat((s-5.25f)/.385f),tip=std::sqrt(std::max(0.f,1-t*t));
    const float lead=section(s,{{0,.17f},{.6f,.07f},{1.28f,-.08f},{3,-.215f},{5.25f,-.395f}})-.46f*(1-tip);
    const float root=sat(1-(s-.44f)/.42f);
    const float trail=-2.68f+.185f*std::min(s,5.25f)+.70f*std::pow(t,1.7f)-.30f*root*root;
    return {{lead,s,mid(s)},std::max(.02f,lead-trail),lerp(.395f,.150f,sat((s-.5f)/4.9f))*std::max(.02f,tip),{.9957f,.0921f},
            lerp(.018f,-.012f,sat(s/5.6f)),.52f,true};
}
// The fillet over the root grows toward the trailing edge.
V3 fillet(V3 p,float side) {
    if (side<0 || p.y>1.f) return p;
    const float r=section(p.x,{{-2.98f,.004f},{-2.72f,.13f},{-2.25f,.22f},{-1.5f,.17f},{-1,.12f},{0,.05f},{.2f,.01f}}),d=p.y-flank(hull(p.x),1.62f);
    if (d<r) {const float q=1-sat(d/r); p.z+=r*(1-std::sqrt(std::max(0.f,1-q*q)));}
    return p;
}
const Wing Main{wingAt,fillet},Bare{wingAt};

const Wing Tailplane{[](float s) {
    const float t=sat((s-1.78f)/.22f),tip=std::sqrt(std::max(0.f,1-t*t));
    const float lead=-5.18f-.182f*s-.26f*(1-tip),trail=-6.49f+.093f*s+.10f*t*t;
    return Section{{lead,s,2.285f},lead-trail,lerp(.15f,.085f,s/2)*std::max(.03f,tip)};
}};
const Wing Upright{[](float s) {
    const float lead=section(s,{{1.80f,-5.35f},{2.40f,-5.37f},{2.60f,-5.52f},{2.80f,-5.665f},{3.48f,-5.94f},{3.59f,-6.03f},{3.65f,-6.17f},{3.67f,-6.36f}});
    const float trail=section(s,{{1.80f,-6.60f},{1.86f,-6.87f},{2.03f,-7.02f},{2.28f,-7.07f},{2.8f,-6.965f},{3.56f,-6.795f},{3.64f,-6.75f},{3.67f,-6.60f}});
    return Section{{lead,0,s},lead-trail,section(s,{{1.8f,.150f},{2.4f,.160f},{3.55f,.100f},{3.67f,.012f}}),{0,1}};
}};
// The dorsal fin that came with the D.
float dorsal(float x) {return section(x,{{-5.9f,2.90f},{-5.62f,2.69f},{-5.35f,2.605f},{-4.95f,2.555f},{-4.45f,2.500f},{-4.25f,2.47f}});}

float sill(float x) {return section(x,{{-3.02f,.012f},{-2.88f,.115f},{-2.6f,.222f},{-2.2f,.302f},{-1.7f,.345f},{Arch,.352f}});}
V3 bubble(float x,float v) {
    const float half=sill(x),foot=deck(hull(x),half)+.004f,a=.5f*Pi*sat(v);
    const float top=section(x,{{-3.02f,2.55f},{-2.94f,2.578f},{-2.6f,2.690f},{-2.29f,2.775f},{-1.92f,2.850f},{-1.5f,2.872f},{Arch,2.815f}});
    return {x,v<=0 ? 0.f : half*(std::pow(std::sin(a),.86f)+.055f*std::sin(2*a)),foot+(top-foot)*std::pow(std::max(0.f,std::cos(a)),.86f)};
}
V3 deckAt(float x,float y) {return {x,y,deck(hull(x),y)};}

float under(V2 q) {return Main.height(q.y,q.x,-1);}
Path well() {return teardrop({-.59f,.81f},.375f,{Pivot.x-.02f,1.94f},.095f);}

struct Look {
    Mat paint,line,trim,second,dark;
    std::string_view name,code;
};
Look look(Mat paint,int livery) {
    switch (livery) {
        case 1: return {paint,{0x2b3026,.6f},enamel(0xe9b72c),enamel(0xe8e9e4),{0x16191b,.45f},"SABLE ROSE","PS-51"};
        case 2: return {paint,{0x5d1a17,.5f},enamel(0xf1efe6),enamel(0xe6ae35),{0x14171a,.4f},"RED SHIFT","44"};
        case 3: return {paint,{0x6c5a41,.7f},{0x77573a,.62f},{0xaec3cc,.6f},{0x1a1d1f,.6f},"DRY DOCK","PS-7"};
        case 4: return {paint,{0x0a1420,.5f},enamel(0xd9a441),enamel(0xd8dde0),{0x0d1117,.4f},"NIGHT FERRY","PS-19"};
        default: return {{0xc6cbcf,.23f,.86f,0,Surface::Paint},{0x5b6368,.4f,.5f},enamel(0x1f5f8f),enamel(0xf0b429),{0x2b3127,.75f},"HARBOR LIGHT","PS-51"};
    }
}

Scheme scheme(const Look& l,int livery,int detail) {
    Scheme s;
    const auto put=[&](Mat m,Fields in){s.push_back({m,std::move(in)});};
    const Fields body{within(.47f),above(1.0f)},sides{beyond(.05f),within(.60f),above(1.30f)};
    const Field top=[](V3 p){return p.z-mid(std::abs(p.y));},low=[](V3 p){return mid(std::abs(p.y))-p.z;};
    const Fields upper{beyond(.50f),top,behind(.6f),ahead(-3.1f),below(2.05f)},lower{beyond(.30f),low,behind(.6f),ahead(-3.1f)};
    const Mat white=enamel(0xe9e9e3),black{0x15181a,.42f,.05f,0,Surface::Paint};
    const auto stripes=[&](Fields in,const Field& along,Mat a,Mat b) {
        s.push_back({a,in});
        s.push_back({b,std::move(in),along});
    };
    if (livery==0) {
        put(l.dark,body+Fields{above(2.20f),ahead(-.62f),leftOf(aside,{-.7f,2.30f},{2.2f,2.215f})}); // No glare for the pilot.
        put(l.trim,body+Fields{ahead(1.72f)});
        put(l.second,body+Fields{ahead(1.62f),behind(1.72f)});
        put(l.trim,{above(3.36f),behind(-5)});
        put(l.second,{above(3.28f),below(3.36f),behind(-5)});
        put(l.trim,{beyond(4.93f)});
        put(l.second,{beyond(4.83f),within(4.93f)});
    } else if (livery==1) {
        put({0x8d979b,.6f,.1f,0,Surface::Paint},{[](V3 p){return section(p.x,{{-6.5f,1.98f},{-4.5f,1.80f},{-2,1.62f},{1,1.62f},{2.2f,1.66f}})-p.z;},within(.5f)});
        put({0x8d979b,.6f,.1f,0,Surface::Paint},lower);
        for (const auto& side : {upper,lower}) stripes(side+Fields{beyond(1.55f),within(2.80f)},[](V3 p){return (std::abs(p.y)-1.55f)/.25f+1;},black,white);
        stripes({within(.6f),ahead(-4.42f),behind(-3.17f),below(2.52f)},[](V3 p){return (p.x+4.42f)/.25f+1;},black,white);
        s.push_back({l.trim,body+Fields{ahead(1.62f)}});
        s.push_back({black,body+Fields{ahead(1.62f)},[](V3 p){return (p.x-1.62f)/.16f;},[](V3 p){return 8+8*std::atan2(std::abs(p.y),p.z-1.93f)/Pi;}});
        put(l.trim,{above(3.30f),behind(-5)});
    } else if (livery==2) {
        const auto bolt=[&](Mat m,float grow) { // One stroke of lightning down the side.
            put(m,sides+outline(aside,{{2.2f,1.80f-grow},{2.2f,2.02f+grow},{-.10f,2.00f+grow},{-.40f,1.78f-grow}}));
            put(m,sides+outline(aside,{{-.55f,1.98f+grow},{-3.0f,2.32f+grow},{-3.0f,2.06f-grow},{-.05f,1.72f-grow}}));
            put(m,sides+outline(aside,{{-2.80f,2.30f+grow},{-5.6f,2.42f+grow*.3f},{-2.62f,2.02f-grow}}));
        };
        bolt(l.second,.045f);
        bolt(l.trim,0);
        put(l.trim,{above(2.6f),behind(-5),leftOf(aside,{-7.2f,2.70f},{-5.4f,3.10f})});
        for (const auto& side : {upper,lower}) {
            put(l.second,side+Fields{leftOf(spread,{-1.9f,5.7f},{-.35f,2.9f}),beyond(.5f)});
            put(l.trim,side+Fields{leftOf(spread,{-1.9f,5.95f},{-.35f,3.15f})});
        }
        for (float side : {-1.f,1.f}) {
            const Fields in{onSide(side),beyond(.02f),within(.6f)};
            s.push_back({l.trim,in+disc(aside,{-3.55f,1.98f},.40f)});
            figures(s,black,aside,{-3.55f-side*.235f,1.80f},{side*.37f,0},{0,.38f},"44",in);
        }
    } else if (livery==3) {
        put(l.second,{[](V3 p){return section(p.x,{{-6.5f,2.02f},{-4.5f,1.86f},{-2,1.66f},{1,1.68f},{2.2f,1.78f}})-p.z;},within(.5f)});
        put(l.second,lower);
        // Soft bands of brown over the sand, kept off the light belly.
        const auto wave=[](float a,float b,float c){return [=](V3 p){return std::sin(a*p.x+b*std::abs(p.y)+.9f*std::sin(1.3f*p.x-c*p.z)+c)-.18f;};};
        put(l.trim,upper+Fields{wave(2.1f,1.7f,.9f)});
        put(l.trim,{within(.5f),behind(1.7f),wave(2.0f,.6f,1.6f),[](V3 p){return p.z-section(p.x,{{-6.5f,2.02f},{-4.5f,1.86f},{-2,1.66f},{1,1.68f},{2.2f,1.78f}});}});
        put(l.trim,{above(2.4f),behind(-5.2f),wave(1.4f,0,2.3f)});
        // Shark mouth under the exhausts, an eye above it.
        const Fields jaw=sides+Fields{ahead(.55f)};
        put(black,jaw+outline(aside,{{2.2f,1.44f},{2.2f,1.86f},{1.45f,1.80f},{.72f,1.52f},{.70f,1.44f},{1.2f,1.36f}}));
        put(enamel(0xb3372d),jaw+outline(aside,{{2.2f,1.52f},{2.2f,1.74f},{1.5f,1.69f},{1.05f,1.53f},{1.2f,1.47f}}));
        for (int i=0;i<8;++i) {
            const float x=2.06f-.165f*i,t=i/7.f;
            put(white,jaw+outline(aside,{{x+.07f,lerp(1.85f,1.60f,t)},{x-.075f,lerp(1.84f,1.565f,t)},{x-.015f,lerp(1.69f,1.52f,t)}}));
            if (i<7) put(white,jaw+outline(aside,{{x+.0f,lerp(1.42f,1.40f,t)},{x+.02f,lerp(1.56f,1.475f,t)},{x-.13f,lerp(1.41f,1.40f,t)}}));
        }
        put(white,sides+disc(aside,{1.86f,2.06f},.085f));
        put(black,sides+disc(aside,{1.875f,2.055f},.042f,12));
    } else {
        const Field waist=[](V3 p){return p.z-section(p.x,{{-6.5f,2.10f},{-3,1.98f},{0,2.00f},{2.2f,1.965f}});};
        s.push_back(groove(l.second,waist,.110f,body));
        s.push_back(groove(l.trim,waist,.060f,body));
        put(l.trim,body+Fields{ahead(1.90f)});
        // Rays from the root across both sides of the wing.
        for (const auto& side : {upper,lower}) s.push_back({l.trim,side+Fields{beyond(.95f)},[](V3 p){return 40+std::atan2(std::abs(p.y)-.2f,p.x+3.4f)*11;}});
        put(l.trim,{above(3.05f),behind(-5),leftOf(aside,{-7.2f,3.02f},{-5.3f,3.22f})});
    }
    // Marks of the club and the code.
    if (livery!=2 && detail<2) {
        const int n=detail ? 8 : 24;
        const Mat field=livery==4 ? l.paint : white,ring=livery==4 ? l.trim : livery==1 ? black : enamel(0x1f4a78);
        if (livery!=1 && livery!=4) emblem(s,aside,{-3.62f,1.96f},{0,1},.31f,ring,field,{beyond(.05f),within(.6f)},n);
        if (livery!=4) emblem(s,plan,{-.98f,3.95f},{1,0},.46f,ring,field,upper,n);
    }
    if (detail) return s;
    if (livery==0) { // Sheets of bare metal never quite match.
        const auto sheet=[&](float shade,Fields in){s.push_back({.in=std::move(in),.shade=shade});};
        sheet(.93f,body+Fields{ahead(-5.2f),behind(-4.56f),above(1.5f)});
        sheet(1.05f,body+Fields{ahead(-3.78f),behind(-3.08f),below(2.26f)});
        sheet(.95f,body+Fields{ahead(-.42f),behind(.52f),below(2.17f),above(1.55f)});
        sheet(.90f,Fields{within(.5f),beyond(.2f)}+outline(aside,{{.64f,1.955f},{1.62f,1.955f},{1.62f,2.150f},{.64f,2.150f}}));
        for (const auto& side : {upper,lower}) {
            sheet(.95f,side+Fields{beyond(1.28f),within(2.62f),ahead(-1.56f),behind(-.70f)});
            sheet(1.05f,side+Fields{beyond(2.62f),within(3.95f),behind(-1.50f)});
            sheet(.93f,side+Fields{beyond(3.95f),within(4.83f),ahead(-1.45f),behind(-.70f)});
        }
    }
    s.push_back(shroud({-.60f,.205f},{Arch,.352f},2.35f,deckAt));
    soot(s,aside,{1.50f,2.06f},{-1.55f,1.94f},.34f,{beyond(.2f),within(.5f)});
    for (float y : {2.05f,2.23f,2.41f}) soot(s,spread,{-.17f,y},{-1.05f,y},.13f,upper,.94f,4);
    // Everything below is a few millimetres wide.
    constexpr float w=.0075f;
    const auto line=[&](Field f,Fields in,float width=w){s.push_back(groove(l.line,std::move(f),width,std::move(in)));};
    const Fields skinOnly{within(.47f),above(1.12f),below(2.56f)};
    for (float x : {1.93f,.52f,-.42f,-3.08f,-3.78f,-4.56f,-5.2f,-5.95f}) line(ahead(x),skinOnly+Fields{above(x>-1 && x<.3f ? 1.55f : 1.2f)});
    line(ahead(1.28f),skinOnly+Fields{below(1.90f)});
    line(leftOf(aside,{1.93f,2.225f},{.52f,2.265f}),skinOnly+Fields{ahead(.52f),behind(1.93f)});
    line(leftOf(aside,{1.93f,1.86f},{.52f,1.80f}),skinOnly+Fields{ahead(.52f),behind(1.93f)});
    line(leftOf(aside,{-3.08f,2.27f},{-5.95f,2.24f}),skinOnly+Fields{ahead(-5.95f),behind(-3.08f)});
    line(leftOf(aside,{-3.08f,1.72f},{-5.95f,1.86f}),skinOnly+Fields{ahead(-5.95f),behind(-3.08f)});
    line(leftOf(aside,{.52f,2.20f},{-3.08f,2.12f}),skinOnly+Fields{ahead(-3.08f),behind(.52f)});
    frame(s,l.line,aside,{{1.70f,1.955f},{1.70f,2.150f},{.64f,2.150f},{.64f,1.955f}},w,{within(.5f),beyond(.2f)}); // Exhaust shroud.
    frame(s,l.line,aside,{{-3.35f,2.05f},{-3.35f,2.22f},{-3.60f,2.22f},{-3.60f,2.05f}},w,{within(.5f),beyond(.1f)});
    frame(s,l.line,aside,{{1.62f,1.52f},{1.62f,1.68f},{1.28f,1.66f},{1.28f,1.50f}},w,{within(.5f),beyond(.2f)});
    for (float x : {1.55f,1.48f,1.41f,1.34f}) line(ahead(x),{beyond(.2f),within(.5f),above(1.545f),below(1.64f)},.018f);
    for (const auto& [side,sign] : {std::pair{upper,1.f},{lower,-1.f}}) {
        line(leftOf(spread,{-.62f,.4f},{-.80f,5.3f}),side+Fields{within(5.25f)});
        line(leftOf(spread,{-1.62f,.4f},{-1.33f,5.3f}),side+Fields{within(5.25f)});
        for (float y : {1.28f,2.62f,3.95f,4.88f}) line(beyond(y),side+Fields{sign>0 ? ahead(-9) : behind(9)});
        line(beyond(3.325f),side+Fields{behind(-1.62f)});
        if (sign>0) {
            frame(s,l.line,spread,{{-.80f,1.92f},{-.80f,2.56f},{-1.50f,2.56f},{-1.50f,1.92f}},w,side); // Gun bay.
            line(beyond(2.24f),side+Fields{ahead(-1.5f),behind(-.8f)});
            frame(s,l.line,spread,{{-1.0f,2.72f},{-1.0f,3.62f},{-1.38f,3.62f},{-1.38f,2.72f}},w,side); // Belts.
            for (const auto& f : {1.05f}) s.push_back({Dark,side+disc(spread,{-1.12f,f},.055f,14)});
            put({0x2a2d2f,.9f},side+outline(spread,{{-1.5f,.62f},{-1.5f,.92f},{-2.35f,.92f},{-2.35f,.62f}})); // Where one may walk.
        } else for (float y : {2.05f,2.23f,2.41f}) put(Dark,side+outline(spread,{{-.98f,y-.03f},{-.98f,y+.03f},{-1.16f,y+.03f},{-1.16f,y-.03f}}));
    }
    for (float z : {2.62f,2.98f,3.30f}) line(above(z),{behind(-5.5f),within(.2f),ahead(Hinge+.10f)});
    line(leftOf(aside,{-5.72f,2.4f},{-6.10f,3.5f}),{behind(-5.5f),above(2.45f),within(.2f)});
    line(ahead(-6.72f),{above(2.62f),below(3.30f),within(.2f)}); // Trim tab.
    for (float z : {2.62f,3.30f}) line(above(z),{behind(-6.72f),within(.2f)});
    line(ahead(-5.62f),{above(2.2f),below(2.4f),beyond(.2f)});
    return s;
}

void canopy(Geo g,const Look& l,Mat frame,int detail) {
    const Mat glazing=detail ? glass(0x20313a) : clear(92);
    const int nx=detail==0 ? 30 : detail==1 ? 10 : 5,nv=detail==0 ? 14 : detail==1 ? 6 : 3;
    const auto shell=[&](Mat m,float a,float b,float c,float d,int nu,int n) {
        skin(g,m,nu,n,[&](float u,float v){return bubble(lerp(a,b,u),lerp(c,d,v));});
    };
    shell(glazing,-3.0f,Arch-.045f,0,.90f,nx,nv);
    shell(frame,-3.02f,Arch-.045f,.90f,1,nx,2);
    shell(frame,Arch-.045f,Arch,0,1,1,nv);
    windscreen(g,{-.56f,{-.60f,.205f},Arch,.30f},deckAt,[](float v){return bubble(Arch,v);},glazing,frame,detail);
    if (detail) return;
    // The frame from the pilot's side.
    const auto lining=[&](float a,float b,float c,int nu,int n){skin(g,Dark,nu,n,[&](float u,float v){const V3 p=bubble(lerp(a,b,u),lerp(c,1.f,v)); return V3{p.x,std::max(0.f,p.y-.007f),p.z-.006f*(1-lerp(c,1.f,v))};},true);};
    lining(-3.02f,Arch-.045f,.90f,nx,1);
    lining(Arch-.045f,Arch,0,1,nv);
    g.box({-1.16f,0,2.40f},{.10f,.10f,.05f},l.dark);
}

void cockpit(Geo g) {
    const Mat green{0x4d5a48,.62f,.1f};
    tub(g,-2.285f,-.87f,.285f,[](float x,float y){return deck(hull(x),y)-.002f;},1.84f,green);
}
void furniture(Geo g) {
    const Mat green{0x4d5a48,.62f,.1f},black{0x14171a,.6f};
    office(g,{-.93f,0,2.24f},.27f,.24f,black);
    g.beam({-2.20f,0,1.95f},{-2.27f,0,2.70f},.42f,.02f,green);  // Armour behind the seat, its headrest and the radio.
    g.box({-2.21f,0,2.62f},{.05f,.22f,.12f},{0x3a2a20,.8f});
    g.box({-2.41f,0,2.595f},{.20f,.26f,.12f},black);
    g.beam({-.93f,0,2.355f},{-1.31f,0,2.425f},.05f,.02f,black);
    g.tube({-1.30f,0,2.41f},{-1.30f,0,2.53f},.028f,black,10);   // Gun sight.
    g.quad({-1.31f,.05f,2.53f},{-1.31f,-.05f,2.53f},{-1.26f,-.05f,2.60f},{-1.26f,.05f,2.60f},glass(0x3b5a48,.3f));
}

// The radiator bath under the belly, its duct and the shutter behind it.
Ring bath(float x) {
    return {section(x,{{-3.5f,.27f},{-2.9f,.345f},{-2.0f,.395f},{-1.45f,.40f},{-1.18f,.385f}}),
            section(x,{{-3.5f,1.36f},{-2.6f,1.30f},{-1.9f,1.26f},{-1.55f,1.165f},{-1.18f,1.108f}}),
            section(x,{{-3.5f,1.27f},{-2.6f,1.13f},{-1.9f,1.09f},{-1.18f,1.05f}}),
            section(x,{{-3.5f,1.175f},{-3.12f,1.04f},{-2.47f,.885f},{-1.92f,.83f},{-1.45f,.838f},{-1.18f,.865f}}),2.7f};
}
void scoop(Aircraft& plane,Geo g,Mat paint,const Scheme& coats,int detail) {
    const auto shell=loft(bath);
    const float cut=-2.98f,back=-3.46f;
    const int nv=detail==0 ? 18 : detail==1 ? 7 : 4;
    const auto lean=[&](float x,float v){V3 p=shell(x,v); p.x-=.16f*sat((x+2.2f)/1.02f)*sat((1.108f-p.z)/.24f); return p;}; // The mouth is raked.
    const float split=.60f;
    skin(g,paint,detail==0 ? 22 : detail==1 ? 6 : 3,nv,[&](float u,float v){return lean(lerp(cut,-1.18f,u),v);});
    skin(g,paint,detail==0 ? 6 : 1,nv/2,[&](float u,float v){return lean(lerp(back,cut,u),split*v);});
    const auto inner=[&](float t,float v,float in) { // The lip rolls into the duct.
        const V3 p=lean(-1.18f,v),c{p.x,0,.985f};
        V3 q=c+(p-c)*(1-in);
        q.x-=t;
        return q;
    };
    if (detail<2) {
        skin(g,paint,detail ? 1 : 4,nv,[&](float u,float v){const float a=Pi*u; return inner(-.018f*std::sin(a),v,.05f*(1-std::cos(a)));});
        skin(g,Mat{0x2a3033,.6f,.3f},detail ? 1 : 5,nv,[&](float u,float v){return inner(.80f*u,v,lerp(.10f,-.02f,u));});
        skin(g,Mat{0x0c0e10,.85f},1,nv,[&](float u,float v){const V3 p=shell(-1.80f,v); return V3{p.x,.98f*p.y*(1-u),lerp(p.z,1.0f,.02f+.98f*u)};});
        if (!detail) for (int i=0;i<9;++i) g.beam({-1.79f,.02f+.04f*i,.86f},{-1.79f,.02f+.04f*i,1.12f},.006f,.006f,Alloy);
    } else skin(g,Dark,1,nv,[&](float u,float v){return inner(.3f*u,v,lerp(0.f,1.f,u));});
    if (detail==2) {
        skin(g,paint,1,2,[&](float u,float v){return lean(lerp(back,cut,u),lerp(split,1.f,v));});
        return;
    }
    skin(g,Mat{0x22282b,.7f,.2f},detail ? 1 : 4,nv/2,[&](float u,float v){const V3 p=lean(lerp(back,cut+.05f,u),split*v); return V3{p.x,.975f*p.y,p.z-.010f};},true); // The roof over the outlet.
    // The shutter hangs from its front edge and opens with the power.
    const V3 pivot{cut,0,bath(cut).low};
    Mesh raw;
    Geo flap{raw};
    Mesh half;
    Geo h{half};
    const auto lid=[&](float u,float v,float in){V3 p=lean(lerp(back,cut-.01f,u),lerp(split+.02f,1.f,v)); p.z+=in; return p;};
    skin(h,paint,detail ? 2 : 6,detail ? 3 : 8,[&](float u,float v){return lid(u,v,0);});
    skin(h,Alloy,detail ? 2 : 6,detail ? 3 : 8,[&](float u,float v){return lid(u,v,.014f);},true);
    skin(h,Alloy,1,detail ? 3 : 8,[&](float u,float v){return lid(0,v,.014f*u);});
    skin(h,Alloy,1,detail ? 2 : 6,[&](float u,float v){return lid(v,0,.014f*u);},true);
    mirrorBody(flap,half);
    dress(movingPart(plane,pivot,{0,1,0},{.power=-.30f}),raw,coats,paint,{},detail);
    skin(g,Mat{0x0e1113,.8f},1,nv/2,[&](float u,float v) { // The dark duct over it.
        const V3 p=lean(cut+.05f,lerp(split*.7f,1.f,v)); return V3{p.x,p.y*(1-u),lerp(p.z+.01f,1.25f,u)};
    },true);
}

void legs(Aircraft& plane,Mat door,int detail) {
    const Mat strut{0xaab2b6,.4f,.35f},chrome=steel(0xe2e8ea,.12f);
    const V3 hub{.22f,.092f,Wheel-Pivot.z};
    // The tail wheel folds forward into the stern.
    {
        const V3 pivot{-4.98f,0,1.60f};
        const float r=.158f,ground=-pivot.x*std::tan(radians(12.f));
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{pivot,-1.75f,{}});
        Geo g{leg.mesh};
        const V3 c{-.14f,0,ground+r-pivot.z-.14f*std::tan(radians(12.f))*-1};
        warbird::wheel(g,c,r,.115f,detail);
        const V3 yoke=c+V3{.10f,0,.175f};
        g.tube({0,0,.05f},yoke,.030f,strut,detail ? 5 : 12);
        if (detail<2) for (float s : {-1.f,1.f}) g.beam(yoke+V3{0,s*.072f,.01f},c+V3{0,s*.072f,0},.030f,.012f,strut);
        if (detail<2) g.box(yoke,{.06f,.16f,.03f},strut);
    }
    for (float side : {-1.f,1.f}) {
        const Fold f=fold(Sweep,side);
        const V3 pivot{Pivot.x,side*Pivot.y,Pivot.z};
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{pivot,f.angle,{},f.axis});
        Mesh half;
        Geo g{half};
        warbird::wheel(g,hub,Wheel,.15f,detail);
        const V3 knee=hub+V3{0,-.107f,.40f},root{0,-.02f,0},end=hub+V3{0,-.107f,0};
        const int n=detail==0 ? 14 : detail==1 ? 6 : 3;
        g.tube(root,lerp(root,knee,.72f),.050f,strut,n);
        g.tube(lerp(root,knee,.72f),knee+V3{0,0,-.06f},.034f,chrome,n);
        g.tube(knee+V3{0,0,-.05f},end,.030f,strut,n);
        g.tube(end+V3{0,-.02f,0},hub,.038f,strut,n);
        if (!detail) {
            const V3 back{-.14f,0,0},a=lerp(root,knee,.70f),b=knee+V3{0,0,-.10f},m=(a+b)*.5f+back;
            for (float s : {-.026f,.026f}) {g.beam(a+V3{0,s,0},m+V3{0,s,0},.014f,.030f,strut); g.beam(b+V3{0,s,0},m+V3{0,s,0},.014f,.030f,strut);}
            g.tube(root+V3{.07f,0,-.05f},end+V3{.06f,0,.14f},.009f,rubber(),6,false);
            g.tube(lerp(root,knee,.66f),lerp(root,knee,.725f),.053f,Alloy,n);
            g.tube(root+V3{-.14f,0,0},root+V3{.03f,0,0},.036f,strut,12);
        }
        // The door on the leg closes the outer half of the well.
        const Path p=clipped(well(),{0,1.0f},{0,1});
        const Geo shut=turned(g,{},V3{f.axis.x*side,f.axis.y,f.axis.z*side},f.angle).local(-Pivot);
        if (detail<2) plate(shut,p,under,.010f,door,Pale);
        leg.mesh=side<0 ? mirrored(std::move(half)) : std::move(half);
    }
}
} // namespace

void mustang(Aircraft& plane,Mat coat,int livery,int detail) {
    const Look l=look(coat,livery);
    const Mat paint=l.paint;
    const Scheme coats=scheme(l,livery,detail);
    const Path pit=well();
    Scheme cuts;
    if (detail<2) {
        cuts.push_back({.in=outline(plan,pit)+Fields{below(1.475f),beyond(.05f)},.hole=true});
        // The well of the port wheel mirrors it.
        cuts.push_back({.in=outline(plan,flipped(pit))+Fields{below(1.475f)},.hole=true});
        cuts.push_back({.in=outline(front,teardrop({-.12f,1.535f},.05f,{.12f,1.535f},.05f,16))+Fields{ahead(2.02f)},.hole=true});
        cuts.push_back({.in={within(.06f),ahead(-5.32f),behind(-4.86f),below(1.75f)},.hole=true});
    }
    if (!detail) cuts.push_back({.in={within(.285f),ahead(-2.285f),behind(-.87f),above(2.2f),below(2.60f)},.hole=true});
    cuts.insert(cuts.end(),coats.begin(),coats.end());

    Mesh half,body;
    Geo r{half},b{body};
    skin(r,paint,detail==0 ? 48 : detail==1 ? 12 : 7,detail==0 ? 20 : detail==1 ? 8 : 4,[&](float u,float v){return Hull(lerp(Stern,Snout,u),v);});
    skin(r,paint,detail ? 1 : 3,detail==0 ? 20 : detail==1 ? 8 : 4,[&](float u,float v) { // The rounded front of the cowl.
        const V3 a=Hull(Snout,v),c{Snout+.018f,.30f*std::sin(Pi*v),Shaft+.30f*std::cos(Pi*v)};
        V3 p=lerp(a,c,u); p.x=Snout+.018f*std::sin(.5f*Pi*u); return p;
    },false);
    const auto wicks=[&](Geo g){if (!detail) for (float y : {3.7f,4.3f,4.9f}) g.tube(Main(y,1,1)+V3{.02f,0,0},Main(y,1,1)-V3{.12f,0,.004f},.003f,Dark,4,false);};
    if (detail<2) lifting(plane,r,Main,{{0,.42f,.46f,.52f,.62f,.78f,1.28f,3.3f,4.9f,5.25f,5.42f,5.53f,5.60f,5.635f},
        {{.50f,3.31f,{-2.03f,-1.735f},{.flap=-.75f}},{3.35f,5.24f,{-1.745f,-1.515f},{.aileron=.32f},wicks}},detail ? .44f : .36f,14},paint,detail,cuts);
    else lifting(plane,r,Main,{{0,.78f,1.28f,3.3f,5.25f,5.53f,5.635f},{}},paint,detail,cuts);
    lifting(plane,r,Tailplane,{{.02f,1.0f,1.78f,1.90f,1.97f,2.0f},{{.16f,1.99f,{-6.01f,-6.01f},{.elevator=.45f}}},.20f,12},paint,detail,cuts);
    scoop(plane,r,paint,cuts,detail);
    canopy(r,l,livery==0 ? Mat{0xaeb6bb,.3f,.7f} : paint,detail);
    if (detail<2) { // Dorsal fin, wells and stacks.
        skin(r,paint,detail ? 5 : 16,detail ? 2 : 5,[&](float u,float v) {
            const float x=lerp(-5.9f,-4.25f,u),foot=deck(hull(x),0)-.03f,z=dorsal(x);
            return V3{x,v<=0 ? 0.f : .075f*sat((-4.25f-x)/.9f)*std::pow(v,.8f)+.004f*v,lerp(z,foot,v*v)};
        });
        bay(r,pit,under,[](V2 q){return lerp(under(q),Bare.height(q.y,q.x,1),.90f);},{0x73805f,.7f});
        if (!detail) for (float y : {.60f,.78f,.96f}) r.beam({-.84f,y,1.495f},{-.48f,y,1.495f},.02f,.03f,{0x73805f,.7f});
        const Path inner=clipped(pit,{0,.995f},{0,-1});
        const Geo door=bayDoor(plane,{0,.437f,under({-.59f,.437f})},{1,0,0},-1.45f);
        plate(door,inner,under,.010f,livery==3 ? l.second : paint,Pale);
        mirrorPart(plane);
        const float side=.040f;
        for (int i=0;i<6;++i) {
            const float x=1.56f-.165f*i,z=2.055f;
            const V3 a{x,flank(hull(x),z)-.03f,z};
            const auto path=[&](float t){return bezier(a,a+V3{0,.075f,0},a+V3{-.05f,.105f,0},a+V3{-.165f,.112f,.004f},t);};
            if (detail) {r.tube(path(.1f),path(1),side,Hot,6); continue;}
            hose(r,Hot,7,10,path,[&](float t){return V2{lerp(.040f,.024f,t),lerp(.038f,.056f,t)};});
            hose(r,Mat{0x0c0b0a,.9f},2,10,[&](float t){return path(1-.5f*t);},[&](float t){return V2{.020f*(1-.9f*t*t),.051f*(1-.9f*t*t)};},true);
        }
        r.quad({1.60f,.05f,1.545f},{1.60f,.05f,1.52f},{1.60f,.0f,1.52f},{1.60f,0,1.545f},Dark);
        hose(r,Mat{0x101315,.7f},3,16,[](float t){return V3{Snout+.015f-.5f*t,0,1.535f};},[](float t){return V2{.17f*(1-t*.3f),.050f*(1-t*.98f)};},true);
    }
    if (!detail) {
        cockpit(r);
        for (float y : {2.05f,2.23f,2.41f}) { // Guns, staggered to feed the belts.
            const V3 p=Main(y,.05f,1);
            const float z=Main.at(y).lead.z,x=Main.at(y).lead.x;
            r.tube({x-.10f,y,z-.002f},{x+.075f,y,z-.002f},.030f,Alloy,14,false);
            r.tube({x-.05f,y,z-.002f},{x+.095f,y,z-.002f},.017f,Dark,12);
            r.cone({x+.074f,y,z-.002f},{x+.075f,y,z-.002f},.030f,.017f,Dark,14,false);
            (void)p;
        }
        const auto top=[&](float s,float w){return Main(s,w,1);};
        for (float w : {.36f,.60f}) rivets(r,top,false,{1.34f,w},{5.2f,w},52,.0055f,l.line,.0008f);
        for (float y : {1.25f,2.65f,3.92f}) rivets(r,top,false,{y,.14f},{y,.70f},16,.0055f,l.line,.0008f);
        for (float v : {.292f,.555f}) rivets(r,Hull,false,{.56f,v},{1.90f,v},22,.005f,l.line,.0008f);
        for (float x : {.56f,1.89f,-3.12f,-3.74f,-4.52f,-5.16f}) rivets(r,Hull,false,{x,.24f},{x,x>0 ? .56f : .80f},x>0 ? 14 : 18,.005f,l.line,.0008f);
    }
    mirrorBody(b,half);
    if (detail<2) tipLamps(b,{-.78f,5.615f,mid(5.6f)+.004f},{.10f,.035f,.030f},detail);
    // Along the centre line.
    lifting(plane,b,Upright,{{1.80f,1.86f,2.03f,2.28f,2.4f,2.6f,2.8f,3.48f,3.56f,3.62f,3.65f,3.67f},{{1.81f,3.655f,{Hinge,Hinge},{.rudder=.45f},[&](Geo g){if (!detail) g.ellipsoid({-7.045f,0,2.36f},{.03f,.018f,.022f},glass(0xdfe6ea,.2f),10,6);}}},detail ? .30f : .16f,14,false},paint,detail,cuts);
    dress({plane.body},body,cuts,paint,{},detail);
    Geo g{plane.body};
    if (!detail) {
        furniture(g);
        g.box({-5.09f,0,1.66f},{.44f,.115f,.004f},Dark);
        for (float s : {-1.f,1.f}) g.quad({-5.32f,s*.06f,1.60f},{-4.86f,s*.06f,1.52f},{-4.86f,s*.06f,1.66f},{-5.32f,s*.06f,1.66f},Dark),
            g.quad({-4.86f,s*.06f,1.52f},{-5.32f,s*.06f,1.60f},{-5.32f,s*.06f,1.66f},{-4.86f,s*.06f,1.66f},Dark);
        faired(g,{-3.95f,0,2.48f},{-4.0f,0,2.99f},.09f,.022f,Dark);
        g.tube({-2.30f,0,2.80f},{-5.98f,0,3.53f},.0028f,Dark,4,false);
        g.tube({-.55f,4.15f,Main.height(4.15f,-.75f,-1)+.02f},{-.50f,4.15f,Main.height(4.15f,-.75f,-1)-.10f},.012f,Alloy,8);
        g.tube({-.62f,4.15f,Main.height(4.15f,-.75f,-1)-.10f},{-.18f,4.15f,Main.height(4.15f,-.75f,-1)-.10f},.011f,Alloy,8);
        const Mat ink{livery==1 || livery==4 ? RGB(0xf0ead8) : RGB(0x1b2226),.5f};
        for (float s : {-1.f,1.f}) {
            const auto flat=[&](float x,float v){V3 p=Hull(x,v); p.y*=s; return p;};
            script(g,flat,s<0,livery==3 ? V2{-1.62f,.36f} : livery==2 ? V2{.9f,.60f} : V2{1.12f,.545f},{s*.090f,0},{0,-.085f},l.name,livery==2 ? Mat{0xf1efe6,.5f} : ink,3,.003f);
            const auto blade=[&](float w,float z){return Upright(z,w,-s);};
            const auto wing=[&](float x,float y){V3 p=Main(y,Main.share(y,x),1); p.y*=s; return p;};
            if (s<0) script(g,wing,true,{-1.62f,1.02f},{0,.040f},{-.060f,0},"NO STEP",ink,2,.003f);
            script(g,flat,s<0,{-3.32f,.40f},{s*.030f,0},{0,-.030f},"OXYGEN",ink,2,.003f);
            script(g,flat,s<0,{-5.55f,.80f},{s*.034f,0},{0,-.040f},"LIFT HERE",ink,2,.003f);
            script(g,blade,s<0,{.62f,livery==2 ? 3.20f : 2.92f},{-s*.085f,0},{0,.22f},livery==2 ? "PS-44" : l.code,livery==3 ? Mat{0xe6dcc0,.5f} : ink,3,.003f);
        }
    }
    legs(plane,livery==3 ? l.second : paint,detail);
    // Four broad blades with cuffs, and a spinner that carries the colours.
    const Propeller& p=MustangFit.props[0];
    auto& prop=plane.props.emplace_back(Aircraft::Prop{p.hub,p.turn,{}});
    const Geo hub{prop.mesh};
    blades(hub,p,{.root=.17f,.chord={{.17f,.24f},{.26f,.285f},{.34f,.27f},{.42f,.255f},{.7f,.285f},{.88f,.27f},{.96f,.20f},{1,.09f}}},detail);
    Mesh cone;
    lathe({cone},paint,detail==0 ? 14 : detail==1 ? 5 : 4,detail==0 ? 32 : detail==1 ? 11 : 8,[](float u) {
        const float t=1-u; // From the tip back.
        return V2{-.112f+.632f*(1-t),.336f*std::pow(std::max(0.f,1-std::pow(1-t,1.9f)),.70f)+.0005f};
    });
    Scheme nose;
    if (livery==1) {
        nose.push_back({l.trim});
        nose.push_back({l.dark,{},[](V3 q){return 8+16*(std::atan2(q.y,q.z)+Pi)/Tau;},[](V3 q){return 4+q.x/.16f;}});
    } else if (livery==2) nose.push_back({l.trim});
    else if (livery==3) nose.push_back({enamel(0xb3372d)});
    else nose.push_back({l.trim});
    if (livery==0) nose.push_back({l.second,{behind(-.05f)}});
    if (!detail) nose.push_back(groove(l.line,ahead(-.055f),.006f));
    dress(hub,cone,nose,paint,{},detail);
}

constinit const Fittings MustangFit{
    .lamp={-.10f,1.60f,1.40f},.jets={{}},.nozzle=0,
    .tip={-.80f,5.63f,1.83f},.tail={-7.07f,0,2.36f},
    .eye=Eye,.main={0,2.f,1.47f},.noseRadius=.158f,.mainRadius=.343f,.halfWidth=0,
    .paint=0xc6cbcf,.burner=0,.draw=mustang,.muzzle={-.06f,2.23f,1.52f},
    .nose={-4.98f,0,1.60f},
    .props={{{.hub={Spin,0,Shaft},.radius=1.70f,.chord=.285f,.blades=4}}},
    .coats={0x4a5138,0xa8241d,0xc2a679,0x16283f},
};

} // namespace night

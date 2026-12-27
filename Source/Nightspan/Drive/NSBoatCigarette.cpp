#include "NSBoatyard.h"

namespace night {
namespace {
using namespace yard;

constexpr Mat Graphite{0x24282d,.24f,.42f,0,Surface::Paint}, White{0xe6e8e6,.22f,.02f,0,Surface::Paint}, Hide{0x24262a,.55f}, Grip{0x33373b,.88f},
              Glow=lit(0xbfe4ff,1.3f);
constexpr float Tail=-6.85f, Tip=8.20f, Fore=7.05f, Aft=-4.95f, Screen=-1.55f, Floor=.46f;

float beam(float x) {return section(x,{{Tail,1.33f},{-3,1.43f},{1,1.41f},{4,1.13f},{6.2f,.68f},{7.4f,.31f},{8,.10f},{Tip,0}});}
float rail(float x) {return section(x,{{Tail,.93f},{-3,1.04f},{2,1.19f},{6,1.27f},{Tip,1.26f}});}
float along(float u) {return 1-std::pow(1-u,1.35f);}
V3 chine(float u) {
    const float x=lerp(Tail-.12f,Fore,along(u));
    return {x,section(x,{{Tail,1.17f},{-2,1.23f},{2,1.11f},{4.5f,.70f},{6.2f,.25f},{Fore,0}}),
              section(x,{{Tail,.10f},{-1,.15f},{3,.37f},{5.5f,.66f},{Fore,.92f}})};
}
// Two steps let air under the bottom. Behind each the keel starts again a hand higher.
constexpr std::array<float,2> Steps{-1.45f,-3.95f};
float ventilated(float x) {
    if (x<Steps[1]) return .085f*smooth(Tail,Steps[1],x);
    if (x<Steps[0]) return .085f*smooth(Steps[1],Steps[0],x);
    return 0;
}
V3 keel(float u) {
    const float x=lerp(Tail-.12f,Fore,along(u));
    return {x,0,section(x,{{Tail,-.52f},{0,-.58f},{3.5f,-.37f},{5.4f,.10f},{6.5f,.60f},{Fore,.92f}})};
}
V3 flank(float u,float v) {
    const V3 a=chine(u);
    const float x=lerp(Tail,Tip,along(u));
    V3 p=lerp(a,V3{x,beam(x),rail(x)},v);
    // A soft knuckle below the rail, hollow under the bow.
    p.y+=4*v*(1-v)*section(x,{{Tail,.035f},{2,.03f},{5,-.03f},{7.6f,-.02f},{Tip,0}})+.02f*smooth(.55f,.72f,v)*smooth(1,.86f,v)*smooth(Tip,5,x);
    return p;
}
float deck(float x,float y) {
    const float w=sat(std::abs(y)/std::max(.02f,beam(x)));
    return rail(x)+(1-w*w*(1.35f-.35f*w))*section(x,{{Tail,.14f},{Aft,.17f},{-3.2f,.05f},{-1.4f,.17f},{.6f,.30f},{4,.19f},{7.4f,.05f},{Tip,0}});
}
float opening(float x) {return section(x,{{Aft,.98f},{-4.3f,1.07f},{-2.4f,1.10f},{Screen,1.0f}});}

void shell(Geo g,Mat paint,int detail) {
    const int n=steps(detail,38,9);
    // Bottom in three lengths, each with its own fair keel.
    const auto split=[](float x) {float a=0,b=1; for (int i=0;i<24;++i) {const float m=.5f*(a+b); (keel(m).x<x ? a : b)=m;} return .5f*(a+b);};
    const auto bottom=[&](float u,float v,float up) {
        V3 p=lerp(keel(u),chine(u),v);
        p.z+=up*(1-.55f*v);
        return p;
    };
    const std::array<float,4> cut{0,split(Steps[1]),split(Steps[0]),1};
    for (std::size_t i=0;i<3;++i) {
        const int k=i==2 ? std::max(2,n/2) : std::max(1,n/7);
        plate(g,Graphite,k,steps(detail,4),[&](float u,float v) {
            const float w=lerp(cut[i],cut[i+1]-(i<2 ? 1.e-4f : 0.f),u);
            return bottom(w,v,ventilated(keel(w).x));
        },{0,.4f,-1});
        if (i && detail<2) plate(g,Dark,1,1,[&](float u,float v) {return bottom(cut[i],v,lerp(0.f,ventilated(Steps[i==1 ? 1 : 0]-.002f),u));},{-1,0,0});
        if (detail) continue;
        for (float v:{.36f,.68f}) bar(g,[&](float t) {
            const float w=lerp(cut[i]+.004f,std::min(cut[i+1]-.004f,.93f),t);
            return bottom(w,v,ventilated(keel(w).x))-V3{0,0,.004f};
        },k,.028f,i==2 ? .004f : .024f,Graphite,4);
    }
    // Dark below, colour above, a white blade between them that climbs towards the bow.
    const auto low=[](float u) {return lerp(.30f,.62f,smooth(.05f,.80f,u))+.18f*smooth(.82f,1,u);};
    const auto wide=[](float u) {return lerp(.05f,.17f,smooth(0,.55f,u))*smooth(1.02f,.70f,u);};
    const auto part=[&](Mat m,int across,const auto& a,const auto& b) {
        plate(g,m,n,across,[&](float u,float v) {return flank(u,lerp(a(u),b(u),v));},{0,1,0});
    };
    const auto high=[&](float u) {return low(u)+wide(u);};
    part(Graphite,steps(detail,5),[](float) {return 0.f;},low);
    part(White,1,low,high);
    part(paint,steps(detail,6),high,[](float) {return 1.f;});
    // Transom, its foot closed down to the keel.
    plate(g,Graphite,steps(detail,6),steps(detail,4),[](float u,float v) {const V3 p=flank(0,v); return V3{p.x,p.y*u,p.z+.14f*(1-u*u)*v};},{-1,0,0});
    plate(g,Graphite,steps(detail,6),1,[](float u,float v) {const V3 c=chine(0),k=keel(0); return V3{c.x,c.y*u,lerp(lerp(k.z,c.z,u),c.z,v)};},{-1,0,0});
    if (detail<2) {
        bar(g,[](float t) {return flank(t,1)+V3{0,.008f,-.022f};},n,.026f,.022f,Black,detail ? 4 : 7);
        bar(g,[](float t) {return chine(lerp(0.f,.96f,t))+V3{0,.008f,0};},n,.020f,.010f,Graphite,detail ? 3 : 4);
    }
}

// Racing stripes run from the engine hatch to the bow and come together there.
void decks(Geo g,Mat paint,int detail) {
    struct Stripe {float to; Mat m;};
    const std::array<Stripe,5> stripes{{{.065f,paint},{.10f,White},{.30f,Graphite},{.335f,White},{1,paint}}};
    const auto lay=[&](float a,float b,int n) {
        float from=0;
        for (const Stripe& s:stripes) {
            const float start=from;
            from=s.to;
            if (detail>1 && s.to==.10f) continue;
            const float lo=detail>1 && s.to==.30f ? .065f : start;
            plate(g,s.m,n,s.to==1 ? steps(detail,7,2) : s.to==.30f ? steps(detail,2) : 1,[&](float u,float v) {
                const float x=a<-4 ? lerp(a,b,u) : lerp(a,b,along(u)),y=beam(x)*lerp(lo,s.to,v);
                return V3{x,y,deck(x,y)};
            },Up);
        }
    };
    lay(Screen,Tip,steps(detail,24,6));
    lay(Tail,Aft,steps(detail,8,2));
    plate(g,paint,steps(detail,14,3),steps(detail,3),[](float u,float v) {
        const float x=lerp(Aft,Screen,u),y=lerp(opening(x),beam(x),v);
        return V3{x,y,deck(x,y)};
    },Up);
}

V3 sill(float t) { // Foot of the screen, from its nose round to the side.
    const float a=t*Pi/2,x=-1.95f+1.35f*std::pow(std::max(0.f,std::cos(a)),.62f),y=1.13f*std::pow(std::max(0.f,std::sin(a)),.74f);
    return {x,y,deck(x,y)+.010f};
}
V3 brow(float t) {
    const V3 p=sill(t);
    return {p.x-.72f*std::cos(t*Pi/2)-.10f,p.y*lerp(.90f,.96f,t),lerp(1.76f,p.z+.13f,std::pow(t,2.4f))};
}

void cockpit(Watercraft& out,Geo half,Geo g,Mat paint,int detail) {
    const int n=steps(detail,14,3);
    const Mat accent{paint.color,.5f};
    plate(half,Hide,n,1,[](float u,float v) {const float x=lerp(Aft,Screen+.35f,u),y=std::min(opening(x),beam(x)-.2f); return V3{x,y,lerp(deck(x,y),Floor-.01f,v)};},{0,-1,0});
    plate(half,Grip,n,1,[](float u,float v) {const float x=lerp(Aft,Screen+.35f,u); return V3{x,std::min(opening(x),beam(x)-.2f)*v,Floor};},Up);
    half.quad({Aft,0,Floor},{Aft,.98f,Floor},{Aft,.98f,deck(Aft,.98f)},{Aft,0,deck(Aft,0)},Hide);
    half.quad({Screen+.34f,0,Floor},{Screen+.34f,1.02f,Floor},{Screen+.34f,1.02f,1.16f},{Screen+.34f,0,1.28f},Dark);
    if (detail<2) {
        bar(half,[](float t) {const float x=lerp(Aft+.05f,-2.0f,t),y=opening(x)-.012f; return V3{x,y,deck(x,y)+.016f};},n,.046f,.040f,Hide,detail ? 5 : 8);
        bar(half,[](float t) {const float x=lerp(Aft+.1f,-2.0f,t),y=opening(x)-.030f; return V3{x,y,deck(x,y)-.085f};},n,.009f,.009f,Glow,detail ? 3 : 5);
        cushion(half,{-3.3f,1.055f,.86f},{2.3f,.05f,.18f},.022f,accent,1);
    }
    // Dashboard under a cowl that carries the screen.
    const auto cowl=[](float y) {return 1.40f-.10f*y*y;};
    plate(half,Carbon,steps(detail,6),steps(detail,4),[&](float u,float v) {
        const float y=1.0f*u,x=lerp(Screen+.02f,-2.28f,v);
        return V3{x,y,lerp(deck(Screen,y)-.004f,cowl(y),std::sin(v*Pi/2))};
    },Up);
    plate(half,Carbon,steps(detail,6),2,[&](float u,float v) {const float y=1.0f*u; return V3{-2.28f-.08f*v,y,lerp(cowl(y),.92f,v)};},{-1,0,.1f});
    plate(half,Dark,1,1,[&](float u,float v) {return V3{lerp(-2.36f,Screen+.34f,v),1.0f*u,.92f};},{0,0,-1});
    plate(half,Carbon,1,steps(detail,4),[&](float u,float v) { // Its cheek.
        return V3{lerp(Screen+.02f,-2.28f,v)-.08f*u*smooth(.7f,1,v),1.0f,lerp(lerp(deck(Screen,1)-.004f,cowl(1),std::sin(v*Pi/2)),.92f,u)};
    },{0,1,0});
    const V3 hub{-2.53f,.42f,1.22f};
    g.tube(hub,{-2.24f,.42f,1.17f},.028f,Brushed,detail ? 5 : 9);
    Mesh wheel;
    if (detail<2) helmWheel(Geo{wheel},{},0,.19f,Black,detail);
    else Geo{wheel}.box({-.03f,0,0},{.02f,.32f,.32f},Black);
    out.parts.push_back({Watercraft::Moves::Wheel,hub,std::move(wheel)});
    if (detail<2) {
        plotter(g.local({-2.325f,.02f,1.19f},Pi,.165f),{.42f,.25f},0,detail);
        plotter(g.local({-2.325f,-.52f,1.19f},Pi,.165f),{.42f,.25f},1,detail);
        for (float y:{.27f,.57f,.72f,.86f}) gauge(g,{-2.325f,y,1.26f},{-1,0,.17f},.050f,0xbfe4ff,detail);
    }
    if (!detail) {
        // Throttles and shifters between the two men in front.
        cushion(g,{-2.62f,0,.80f},{.46f,.26f,.62f},.04f,Carbon,1);
        for (int i=0;i<4;++i) {
            const float y=-.075f+.05f*float(i),lean=i<2 ? .10f : -.02f;
            g.tube({-2.66f+.1f*float(i/2),y,1.10f},{-2.66f+.1f*float(i/2)+lean,y,1.28f},.010f,Chrome,6);
            g.ellipsoid({-2.66f+.1f*float(i/2)+lean,y,1.29f},{.022f,.018f,.022f},i<2 ? Black : Mat{0xb3261f,.3f},8,6);
        }
        for (int i=0;i<8;++i) g.box({-2.335f,-.92f+.045f*float(i),1.02f},{.03f,.018f,.034f},i%3 ? Brushed : lit(0xff8a3a,1.4f));
    }
    // Two stand-up bolsters in front, three seats behind.
    for (float y:{-.42f,.42f}) {
        bucket(g.local({-3.05f,y,.90f}),paint,Hide,accent,detail);
        g.box({-3.08f,y,.64f},{.30f,.30f,.36f},Carbon);
    }
    if (detail>1) g.box({-4.36f,0,.95f},{.30f,1.76f,1.0f},Hide);
    else for (float y:{-.64f,0.f,.64f}) {
        bucket(g.local({-4.28f,y,.86f}),Carbon,Hide,accent,1);
        g.box({-4.30f,y,.63f},{.34f,.40f,.34f},Dark);
    }
}

void screen(Geo g,int detail) {
    const int n=steps(detail,18,4);
    plate(g,clear(118),n,steps(detail,4),[](float u,float v) {return lerp(sill(u),brow(u),v);},{1,.5f,.4f});
    bar(g,brow,n,detail>1 ? .022f : .013f,.013f,Black,detail==0 ? 6 : 4);
    if (detail<2) bar(g,sill,n,.018f,.018f,Black,detail ? 4 : 7);
}

// Everything on the hatch over the engines and on the long bow.
void fittings(Geo half,Geo g,Mat paint,int detail) {
    const auto on=[](float x,float y,float up=0) {return V3{x,y,deck(x,y)+up};};
    const int sides=detail ? 6 : 14;
    // Ram scoops that feed the engines, their mouths open to the wind.
    plate(half,Graphite,steps(detail,10,2),steps(detail,8,2),[&](float u,float v) {
        const float a=Pi*v,x=lerp(-6.35f,-5.15f,u),r=.23f*smooth(-.05f,.55f,u);
        const V3 p=on(x,.62f-r*std::cos(a));
        return p+Up*(.19f*smooth(0,.85f,u)*std::sin(a)-.004f);
    },Up);
    plate(half,Dark,steps(detail,3),steps(detail,8,2),[&](float u,float v) {
        const float a=Pi*v,x=-5.17f-.10f*(1-u);
        const V3 p=on(x,.62f-.225f*u*std::cos(a));
        return p+Up*(.185f*u*std::sin(a)-.002f);
    },{1,0,0});
    if (detail>1) return;
    // Slots in the flank behind the cockpit.
    const auto side=[](float x,float share) {
        float a=0,b=1;
        for (int i=0;i<22;++i) {const float m=.5f*(a+b); (flank(m,.8f).x<x ? a : b)=m;}
        return flank(.5f*(a+b),share);
    };
    for (int i=0;i<4;++i) {
        const float x=-6.15f+.26f*float(i);
        plate(half,Dark,detail ? 1 : 4,1,[&](float u,float v) {return side(x+.16f*v+.14f*u,lerp(.70f,.90f,u))+V3{0,.010f,0};},{0,1,0});
    }
    bar(g,[&](float t) {const float y=lerp(-.9f,.9f,t); return on(-5.02f,y,.004f);},steps(detail,8),.010f,.010f,Dark,4);
    // Forward hatch of smoked glass and the anchor locker.
    plate(g,Black,4,4,[&](float u,float v) {return on(lerp(2.35f,3.05f,u),lerp(-.33f,.33f,v),.022f);},Up);
    plate(g,glass(0x101c24,.45f),4,4,[&](float u,float v) {return on(lerp(2.41f,2.99f,u),lerp(-.27f,.27f,v),.034f);},Up);
    for (float s:{-1.f,1.f}) {
        if (!detail) for (V2 at:{V2{6.55f,.33f},V2{.4f,1.22f},V2{-6.55f,1.10f}}) cleat(g,on(at.x,s*at.y,.004f),at.x>5 ? -.10f*s : 0,.22f,detail);
        V3 p=side(7.05f,.80f);
        p.y=s*(p.y+.012f);
        sideLight(g,p,.28f*s,s<0 ? 0xff3424 : 0x3cf08c,detail);
    }
    if (!detail) {
        bar(g,[&](float t) {return on(5.55f,lerp(-.40f,.40f,t),.003f);},6,.007f,.007f,Dark,4);
        bar(g,[&](float t) {return on(6.25f,lerp(-.27f,.27f,t),.003f);},6,.007f,.007f,Dark,4);
        g.tube(on(-4.98f,-.88f),on(-5.05f,-.88f,1.0f),.006f,Black,5);
        for (float s:{-1.f,1.f}) {
            half.tube(on(-5.35f,1.16f),on(-5.35f,1.16f,.012f),.045f,Brushed,sides);
            lettering(g,"515",1.35f,.25f,ink(paint),s,[&](float x,float up) {return side(x,.79f+up/.70f);});
            lettering(g,"PORT SABLE OFFSHORE",-3.0f,.15f,ink(paint),s,[&](float x,float up) {return side(x,.80f+up/.90f);});
        }
        const auto stern=[](float v) {const V3 p=flank(0,v); return V3{p.x,0,p.z+.14f*v};};
        g.text(stern(.62f)+V3{-.014f,0,0},{0,1,0},unit(stern(.75f)-stern(.5f)),"NIGHT TIDE",.20f,White);
    }
    if (!detail) {
        // Engine hatch: its long seams, hinges, a flush handle and louvres on both sides of the stripes.
        bar(half,[&](float t) {return on(lerp(-6.62f,-5.02f,t),.98f-.03f*t,.003f);},8,.007f,.007f,Dark,4);
        bar(half,[&](float t) {return on(-6.62f,.98f*t,.003f);},5,.007f,.007f,Dark,4);
        half.tube(on(-6.62f,.52f,.012f),on(-6.62f,.66f,.012f),.014f,Brushed,8);
        for (int i=0;i<5;++i) plate(half,Dark,1,1,[&](float u,float v) {return on(-6.02f+.085f*float(i)+.045f*u,lerp(.89f,.965f,v)-.03f*v,.009f);},Up);
        for (float s:{-1.f,1.f}) lettering(g,"PS 5150 N",4.7f,.105f,ink(paint),s,[&](float x,float up) {return side(x,.885f+up/.62f);});
        // Water pickups, drains and tow eyes in the transom, belts on every seat.
        for (float z:{.17f,.26f}) {
            half.tube({flank(0,.1f).x+.01f,1.08f,z},{flank(0,.1f).x-.022f,1.08f,z},.024f,Brushed,10);
            half.tube({flank(0,.1f).x-.022f,1.08f,z},{flank(0,.1f).x-.030f,1.08f,z},.014f,Dark,8);
        }
        half.torus({flank(0,.75f).x-.030f,1.10f,.70f},{0,1,0},.030f,.009f,Chrome,12,6);
        const auto belts=[&](V3 seat) {
            for (float s:{-1.f,1.f}) {
                g.beam(seat+V3{-.185f,s*.075f,.60f},seat+V3{-.128f,s*.070f,.18f},.040f,.008f,Mat{0xd9d6cc,.8f});
                g.beam(seat+V3{-.128f,s*.070f,.18f},seat+V3{.02f,s*.16f,.030f},.040f,.008f,Mat{0xd9d6cc,.8f});
            }
            g.tube(seat+V3{-.108f,0,.16f},seat+V3{-.092f,0,.16f},.028f,Brushed,8);
        };
        belts({-3.05f,-.42f,.90f});
        for (float y:{-.64f,0.f,.64f}) belts({-4.28f,y,.86f});
    }
    // Pipes, trim tabs with their rams, stern light.
    const V3 lip=flank(0,.93f);
    g.box({lip.x-.008f,0,lip.z+.13f},{.030f,.60f,.022f},lit(0xff3424,2.6f));
    for (float y:{.42f,.72f}) {
        half.tube({Tail,y,.42f},{Tail-.30f,y,.40f},.075f,Chrome,sides);
        half.tube({Tail,y,.42f},{Tail-.309f,y,.40f},.063f,Dark,sides);
    }
    cushion(half,{-7.12f,1.00f,.045f},{.50f,.34f,.030f},.010f,Brushed,detail ? 0 : 1);
    half.tube({Tail-.10f,1.00f,.36f},{-7.24f,1.00f,.07f},.017f,Chrome,detail ? 4 : 7);
}

// Stern drive with a cleaver behind it. The leg swings with the helm.
void drives(Watercraft& out,Mat paint,int detail) {
    using enum Watercraft::Moves;
    const V3 yoke{-7.03f,.62f,.12f};
    partners(out,Outboard,yoke,[&](Geo g) {
        const int bevel=detail ? 0 : 1,sides=detail ? 7 : 10;
        cushion(g,{.02f,0,.04f},{.18f,.36f,.42f},.05f,Black,bevel);
        if (detail<2) sweep(g,{{{.06f,0,.12f},.13f,.13f},{{-.16f,0,.12f},.125f,.13f},{{-.33f,0,.09f},.09f,.09f},{{-.40f,0,.08f},.03f,.03f}},Graphite,sides,detail ? 1 : 2,.25f);
        blade(g,{{{.05f,0,.10f},.36f,.17f,{0,1,0}},{{.01f,0,-.25f},.29f,.12f,{0,1,0}},{{.02f,0,-.66f},.30f,.10f,{0,1,0}}},Graphite,detail,2);
        if (detail<2) sweep(g,{{{.13f,0,-.67f},.012f,.012f},{{.03f,0,-.67f},.062f,.062f},{{-.20f,0,-.67f},.072f,.072f},{{-.31f,0,-.67f},.055f,.055f}},Brushed,sides,detail ? 1 : 2);
        blade(g,{{{-.02f,0,-.68f},.25f,.030f,{0,1,0}},{{-.12f,0,-.92f},.13f,.014f,{0,1,0}}},Brushed,detail);
        if (!detail) {
            cushion(g,{-.12f,0,.255f},{.30f,.14f,.03f},.012f,paint,1);
            for (float s:{-1.f,1.f}) g.tube({.08f,s*.16f,-.06f},{-.24f,s*.09f,-.16f},.018f,Chrome,7);
        }
    });
    partners(out,Screw,{-7.36f,.62f,-.55f},[&](Geo g) {screw(g,.21f,5,steel(0xd2c8b4,.18f),detail);},yoke,true);
}

} // namespace

void cigarette(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh inside;
    Geo half{inside};
    shell(half,paint,detail);
    decks(half,paint,detail);
    screen(half,detail);
    cockpit(out,half,g,paint,detail);
    fittings(half,g,paint,detail);
    mirrorBody(g,inside);
    drives(out,paint,detail);
    helmsman(out,{-3.05f,.42f,.905f},detail);
}

} // namespace night

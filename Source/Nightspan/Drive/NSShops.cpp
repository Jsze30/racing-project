#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat anodized = steel(0x384147);
constexpr Mat nickel = steel(0xabb4b4);
constexpr Mat stone{0x686765,.65f,0,0,Surface::Concrete};
constexpr Mat shadow{0x15191d};
constexpr RGB ivory = 0xffe7ba;

void front(Geo g,float x,float y,float z,float width,float height,Mat m) {
    const float l=y-width*.5f, r=y+width*.5f, b=z-height*.5f, t=z+height*.5f;
    g.quad({x,l,b},{x,r,b},{x,r,t},{x,l,t},m);
}

// A viewer looking back at the lot faces -X, so reading right goes toward -Y.
void lettering(Geo g,V3 p,std::string_view copy,float h,Mat ink) {
    g.text(p,{0,-1,0},Up,copy,h,ink);
}

std::string_view tenant(Zone zone) {
    switch (zone) {
    case Zone::Crown: return "Saltglass Hotel";
    case Zone::Lantern:
    case Zone::Helix: return "Three Ladles";
    case Zone::WestQuay: return "Wakebell Ferries";
    case Zone::Breakwater: return "Winchwick Marine";
    case Zone::Kiln: return "Rimehook Ice";
    case Zone::Highbank:
    case Zone::Northline: return "Fathomfold Laundry";
    }
    return {};
}

RGB finish(Zone zone) {
    switch (zone) {
    case Zone::Crown: return 0x343539;
    case Zone::Lantern: return 0xad3932;
    case Zone::WestQuay: return 0x37566d;
    case Zone::Breakwater: return 0x884d3a;
    case Zone::Kiln: return 0x30383e;
    case Zone::Helix: return 0x386965;
    case Zone::Northline: return 0x425887;
    case Zone::Highbank: return 0x564e62;
    }
    return 0x343539;
}

RGB markColor(Zone zone) {
    switch (zone) {
    case Zone::WestQuay: return 0x9ed8ec;
    case Zone::Crown:
    case Zone::Kiln: return 0xdce8ef;
    case Zone::Northline:
    case Zone::Highbank: return 0xd2b8ee;
    default: return ivory;
    }
}

// Marks use a one-unit square in the sign painter's plane, right and up.
void mark(Geo g,V3 center,float size,Zone zone,Mat ink) {
    auto p=[&](V2 v) {return center+V3{0,-v.x*size,v.y*size};};
    auto stroke=[&](V2 a,V2 b,float width) {
        V2 n=right(unit(b-a))*(width*.5f);
        g.quad(p(a+n),p(b+n),p(b-n),p(a-n),ink);
    };
    auto rect=[&](float u,float v,float w,float h) {
        front(g,center.x,center.y-u*size,center.z+v*size,w*size,h*size,ink);
    };
    switch (zone) {
    case Zone::Crown:
        rect(-.21f,.08f,.35f,.80f);
        rect(.21f,-.08f,.35f,.80f);
        break;
    case Zone::Kiln:
        rect(-.12f,0,.62f,.84f);
        rect(.31f,-.13f,.24f,.58f);
        g.tri(p({.19f,.16f}),p({.19f,.42f}),p({.43f,.16f}),ink);
        break;
    case Zone::Northline:
    case Zone::Highbank:
        g.quad(p({-.44f,-.44f}),p({-.44f,.44f}),p({.44f,.44f}),p({.44f,.13f}),ink);
        g.tri(p({-.44f,-.44f}),p({.44f,.13f}),p({-.13f,-.44f}),ink);
        g.tri(p({-.03f,-.44f}),p({.44f,.03f}),p({.44f,-.44f}),ink);
        break;
    case Zone::Lantern:
    case Zone::Helix:
        stroke({.04f,-.16f},{.31f,.43f},.085f);
        stroke({.29f,.41f},{.45f,.41f},.085f);
        stroke({-.46f,-.13f},{.14f,-.13f},.076f);
        for (int i=0;i<6;++i)
            stroke(V2{-.16f,-.13f}+dir(Pi+i*Pi/6)*.25f,
                   V2{-.16f,-.13f}+dir(Pi+(i+1)*Pi/6)*.25f,.085f);
        break;
    case Zone::WestQuay:
        for (float side : {-1.f,1.f}) {
            auto v=[&](float u,float h) {return V2{side*u,h};};
            stroke(v(.04f,.38f),v(.40f,.38f),.09f);
            stroke(v(.20f,.20f),v(.47f,.20f),.09f);
            stroke(v(.24f,.02f),v(.40f,.02f),.09f);
            stroke(v(.31f,-.16f),v(.47f,-.16f),.09f);
        }
        rect(0,-.36f,.78f,.09f);
        break;
    case Zone::Breakwater:
        rect(0,.34f,.58f,.10f);
        rect(0,.02f,.58f,.10f);
        rect(0,.18f,.35f,.22f);
        stroke({-.41f,.02f},{-.30f,-.26f},.10f);
        stroke({-.33f,-.24f},{0,-.40f},.10f);
        stroke({-.02f,-.40f},{.34f,-.24f},.10f);
        stroke({.31f,-.26f},{.40f,.12f},.10f);
        break;
    }
}

// A single tube color carries from the sign cabinet down to the sill.
RGB tubeColor(Zone zone,unsigned seed) {
    switch (zone) {
    case Zone::Lantern: return seed&1 ? 0xff5245 : 0xff4886;
    case Zone::Crown: return seed%3 ? 0xffb259 : 0xff5098;
    case Zone::WestQuay: return seed%3 ? 0x48dbff : 0xff5888;
    case Zone::Kiln: return 0xffac38;
    case Zone::Breakwater: return 0xff7352;
    case Zone::Helix: return seed%3 ? 0x54eada : 0x9380ff;
    case Zone::Northline: return seed&1 ? 0xb586ff : 0x5fbcff;
    case Zone::Highbank: return seed&1 ? 0xe296ff : 0xffbd83;
    }
    return ivory;
}

std::string_view trade(Zone zone,unsigned seed) {
    switch (zone) {
    case Zone::Crown: return seed&1 ? "NIGHT DESK" : "EXCHANGE";
    case Zone::Lantern: return seed&1 ? "HOT BROTH" : "FISH BAR";
    case Zone::WestQuay: return seed&1 ? "PORT PASS" : "TICKETS";
    case Zone::Kiln: return seed&1 ? "COLD STORE" : "DISPATCH";
    case Zone::Breakwater: return seed&1 ? "REPAIRS" : "NET LOFT";
    case Zone::Helix: return seed&1 ? "CANTEEN" : "LAB SUPPER";
    case Zone::Northline: return seed&1 ? "BAG DROP" : "LOCKERS";
    case Zone::Highbank: return seed&1 ? "WASH HOUSE" : "DRY CLEAN";
    }
    return {};
}

void fascia(Geo g,Zone zone,float width,unsigned seed,bool branded,bool closed,RGB tube) {
    const auto name=branded ? tenant(zone) : trade(zone,seed);
    const float inset=branded ? .88f : 0.f;
    const float h=std::min(.65f,(width-inset-.48f)/(.58f*name.size()));
    const bool paper=!closed && !branded && (seed&4);
    const Mat ink=closed ? Mat{0xb1a99d} : paper ? shadow : lit(branded?markColor(zone):tube,8);
    const Mat face=paper ? lit(mixColor(tube,ivory,.55f),2.4f) : lit(finish(zone),closed?.12f:.64f);
    g.box({1.13f,0,3.58f},{.10f,width,.91f},anodized);
    front(g,1.19f,0,3.58f,width-.08f,.83f,face);
    if (branded) mark(g,{1.21f,width*.5f-.53f,3.58f},.72f,zone,ink);
    lettering(g,{1.21f,-inset*.5f,3.58f},name,h,ink);
    if (!closed && !paper) {
        for (float side : {-1.f,1.f})
            front(g,1.20f,side*(width*.5f-.13f),3.58f,.039f,.68f,lit(tube,12));
    }
}

void blade(Geo g,Zone zone,RGB tube,bool branded) {
    // The two faces have their own reading direction, including the chipped corner.
    g.box({1.01f,0,3.14f},{.77f,.105f,1.14f},anodized);
    for (float side : {-1.f,1.f}) {
        Geo face=g.local({1.01f,side*.061f,3.14f},side*Pi*.5f);
        front(face,0,0,0,.71f,1.08f,lit(finish(zone),1.4f));
        if (branded) mark(face,{.012f,0,0},.63f,zone,lit(markColor(zone),7));
        else {
            lettering(face,{.012f,0,.16f},"OPEN",.26f,lit(tube,9));
            front(face,.012f,0,-.14f,.51f,.036f,lit(ivory,4));
        }
    }
    front(g,1.405f,0,3.14f,.065f,1.05f,lit(tube,12));
    for (float z : {2.75f,3.52f})
        g.box({.58f,0,z},{.11f,.05f,.06f},nickel);
}

void entrance(Geo g,Zone zone,bool branded,RGB light,bool closed,RGB tube) {
    // Set the doors 900 mm behind the outer frame. Return the glazing into the reveal.
    g.box({.11f,0,1.56f},{.14f,2.42f,2.56f},anodized);
    g.box({.69f,0,-.18f},{1.29f,2.39f,.68f},stone);
    g.box({.53f,0,.235f},{.97f,2.39f,.15f},stone);
    for (float x : {1.29f,.97f}) {
        float z=x>1 ? .163f : .313f;
        g.quad({x,-1.18f,z},{x+.035f,-1.18f,z},{x+.035f,1.18f,z},{x,1.18f,z},nickel);
    }
    for (float side : {-1.f,1.f}) {
        g.box({.63f,side*1.26f,1.4f},{.90f,.16f,2.90f},anodized);
        Geo reveal=g.local({.63f,side*1.18f,0},-side*Pi*.5f);
        front(reveal,.005f,0,1.53f,.80f,2.18f,glass(0x344251));
        front(reveal,.012f,0,2.49f,.8f,.18f,lit(light,.33f));
        front(g,.19f,side*.56f,1.46f,1.055f,2.18f,closed ? glass() : lit(light,.66f));
        front(g,.20f,side*.56f,2.27f,1.055f,.42f,lit(light,closed?.18f:1.44f));
        front(g,.205f,side*.56f,.49f,1.055f,.24f,steel(0x5e6565));
        front(g,.205f,side*.56f,1.32f,1.055f,.032f,nickel);
        g.box({.25f,side*.115f,1.30f},{.038f,.036f,.64f},nickel);
        for (float z : {1.02f,1.58f})
            g.box({.21f,side*.115f,z},{.06f,.036f,.032f},anodized);
    }
    front(g,.19f,0,2.68f,2.18f,.14f,lit(light,closed?.52f:3.f));
    if (!closed) {
        front(g,.22f,0,2.25f,1.31f,.39f,shadow);
        lettering(g,{.234f,0,2.25f},branded ? "WELCOME" : "OPEN",branded?.28f:.36f,lit(tube,11));
    }
    g.box({.62f,0,2.85f},{.89f,2.40f,.10f},steel(0x655e50));
    g.box({.72f,0,2.785f},{.18f,1.1f,.038f},anodized);
    g.box({.72f,0,2.762f},{.125f,1.04f,.016f},lit(light,closed?.8f:6.f));
    if (!branded) return;
    mark(g,{.20f,.56f,1.81f},.26f,zone,lit(markColor(zone),.78f));
    if (zone==Zone::Lantern) {
        front(g,.20f,-.56f,1.78f,.86f,.17f,lit(ivory,.92f));
        lettering(g,{.207f,-.56f,1.78f},"Counter open till 03:00",.055f,shadow);
    }
}

void canopy(Geo g,float half,Zone zone,RGB light,RGB tube,bool closed) {
    const bool canvas=zone==Zone::Lantern;
    const Mat trim=canvas ? lacquer(finish(zone)) : steel(zone==Zone::Crown ? 0xb18a5a : 0x66727c);
    const float w=half-.16f;
    // Recess both ends so the projecting sign and its anchors clear the fascia.
    front(g,.02f,0,1.15f,2*w,3.40f,shadow);
    g.box({.54f,0,3.49f},{1.08f,2*w,.92f},anodized);
    g.box({.68f,0,2.94f},{1.34f,2*w,.18f},trim);
    g.quad({.35f,w-.1f,2.84f},{1.24f,w-.1f,2.84f},{1.24f,.1f-w,2.84f},
           {.35f,.1f-w,2.84f},lit(light,closed?.14f:1.95f));
    if (canvas) {
        g.quad({1.08f,-w,3.22f},{1.35f,-w,3.03f},{1.35f,w,3.03f},{1.08f,w,3.22f},trim);
        g.tri({1.08f,-w,3.03f},{1.35f,-w,3.03f},{1.08f,-w,3.22f},trim);
        g.tri({1.08f,w,3.03f},{1.08f,w,3.22f},{1.35f,w,3.03f},trim);
        for (int i=-3;i<=3;++i) {
            const float y=i*w*.29f;
            front(g,1.355f,y,2.89f,w*.28f,.22f,trim);
            front(g,1.36f,y,2.82f,w*.28f,.033f,lit(ivory,closed?.25f:3.5f));
        }
    } else {
        front(g,1.355f,0,2.94f,w*2-.10f,.062f,lit(tube,closed?.35f:8.f));
    }
    for (float side : {-1.f,1.f}) {
        float y=side*(w-.067f);
        g.beam({1.28f,y,3.02f},{1.08f,y,3.86f},.035f,.035f,nickel);
        g.box({1.094f,y,3.86f},{.045f,.104f,.105f},trim);
        float post=side*(half-.08f);
        g.box({.265f,post,1.70f},{.53f,.16f,4.50f},trim);
        if (canvas) {
            front(g,.54f,post,1.84f,.16f,.12f,0x386989);
            front(g,.54f,post,2.08f,.11f,.16f,nickel);
            front(g,.55f,post,2.08f,.063f,.073f,shadow);
        }
    }
}

void dockHatch(Geo g,bool freezer,bool branded) {
    // The weigh station and the booking hatch share the weatherproof enclosure.
    g.box({.79f,0,1.36f},{.38f,1.02f,1.14f},steel(0x7c8585,.53f));
    front(g,.99f,0,1.49f,.91f,.72f,anodized);
    front(g,1,0,1.49f,.83f,.63f,lit(0x89c7ca,1.34f));
    g.box({.92f,0,1.97f},{.64f,1.16f,.09f},anodized);
    g.box({1.13f,0,1.91f},{.10f,.82f,.035f},lit(0xffe3aa,5));
    g.box({1.03f,0,1.08f},{.45f,.96f,.08f},nickel);
    if (freezer) {
        front(g,1.01f,0,1.57f,.67f,.20f,shadow);
        for (float y : {-.21f,0.f,.21f})
            front(g,1.02f,y,1.57f,.09f,.021f,lit(0xc7d99d,1.3f));
        for (int i=-3;i<=3;++i)
            front(g,.99f,.10f*i,.91f,.033f,.12f,shadow);
    }
    if (!branded) return;
    front(g,1.01f,0,1.30f,.80f,.17f,lit(ivory,.78f));
    lettering(g,{1.02f,0,1.30f},freezer?"FLAKE ICE":"Hoist bookings",.085f,shadow);
}

void rollerDoor(Geo g,float width,Zone zone,bool branded) {
    const bool freezer=zone==Zone::Kiln;
    const float w=width-.64f;
    g.box({.32f,0,1.38f},{.54f,width-.54f,2.94f},shadow);
    front(g,.60f,0,1.42f,w,2.76f,steel(freezer ? 0x42494a : 0x363e43,.52f));
    for (int i=1;i<16;++i) {
        float z=.17f*i;
        front(g,.61f,0,z,w,.025f,shadow);
        front(g,.61f,0,z+.02f,w,.015f,steel(0x626969));
    }
    g.box({.695f,0,.11f},{.2f,w,.13f},anodized);
    for (float side : {-1.f,1.f}) {
        float y=side*(w*.5f+.06f);
        g.box({.58f,y,1.38f},{.44f,.13f,2.94f},steel(0x636765));
        front(g,.81f,y,1.45f,.055f,2.77f,shadow);
        if (width<4) continue;
        g.box({.89f,y,.44f},{.32f,.24f,.9f},rubber());
        for (float z : {.49f,.70f})
            front(g,1.06f,y,z,.23f,.085f,0xd5a133);
        // High impact glazing between two courses of the sectional door.
        for (float u : {.46f,1.44f}) {
            front(g,.62f,side*u,2.13f,.84f,.40f,shadow);
            front(g,.63f,side*u,2.13f,.77f,.33f,lit(freezer ? 0x98d4e7 : 0xffb56c,1.25f));
            front(g,.64f,side*u,2.25f,.68f,.032f,lit(0xffd6a2,5));
        }
    }
    if (!branded) return;
    front(g,.62f,0,1.28f,2.02f,.78f,finish(zone));
    mark(g,{.635f,.6f,1.28f},.56f,zone,0xe9e8da);
    lettering(g,{.635f,-.33f,1.28f},freezer?"BAY 4":"SHED 6",.218f,0xe9e8da);
}

void counter(Geo g,Zone zone,bool branded) {
    const Mat wood=zone==Zone::Lantern ? lacquer(0x81342a) : steel(0x769c98);
    g.box({.82f,0,.49f},{.55f,2.36f,1.02f},wood);
    for (int i=-6;i<=6;++i)
        front(g,1.10f,i*.17f,.49f,.022f,.84f,shadow);
    g.box({.91f,0,1.01f},{.71f,2.41f,.086f},steel(0xbb9572));
    front(g,1.11f,0,.93f,2.34f,.030f,lit(ivory,1.5f));
    for (float side : {-1.f,1.f}) {
        g.box({.91f,side*1.136f,1.92f},{.34f,.093f,1.75f},wood);
        front(g,1.09f,side*1.136f,1.91f,.025f,1.70f,nickel);
    }
    if (zone==Zone::Helix) {
        for (float y : {.025f,.875f})
            g.box({.71f,y,1.47f},{.054f,.047f,.86f},anodized);
        for (float z : {1.24f,1.55f,1.86f}) {
            g.box({.86f,.45f,z},{.38f,.96f,.035f},nickel);
            g.box({.84f,.55f,z+.106f},{.26f,.55f,.17f},0xc0b79c);
            front(g,.98f,.55f,z+.106f,.096f,.17f,0xe4dbbf);
        }
        if (branded) {
            front(g,1.11f,0,.66f,1.56f,.29f,lit(ivory,.84f));
            lettering(g,{1.12f,0,.66f},"Lab supper pickup",.133f,shadow);
            lettering(g,{1.12f,0,.38f},"Return bowls here",.085f,lit(ivory,1.2f));
        }
        return;
    }
    for (float y : {-.68f,.68f}) {
        g.tube({1.14f,y,2.60f},{1.14f,y,2.87f},.017f,anodized,4,false);
        g.cone({1.14f,y,2.21f},{1.14f,y,2.61f},.148f,.119f,lit(ivory,4.3f),8);
        for (float z : {2.20f,2.61f})
            g.tube({1.14f,y,z},{1.14f,y,z+.024f},.126f,wood,8,false);
    }
    for (float y : {-.42f,-.09f})
        g.cone({.96f,y,1.054f},{.96f,y,1.17f},.065f,.13f,0xe7d6ae,8);
    if (branded) {
        g.box({.72f,.55f,1.45f},{.035f,.62f,.80f},wood);
        front(g,.75f,.55f,1.64f,.60f,.40f,lit(ivory,1.8f));
        front(g,.76f,.55f,1.78f,.49f,.021f,wood);
        lettering(g,{.76f,.55f,1.61f},"Fish broth  $6",.05f,shadow);
    }
}

void lockers(Geo g,Zone zone,bool branded) {
    g.box({.84f,0,1.18f},{.48f,2.19f,2.03f},anodized);
    g.box({.82f,0,-.10f},{.49f,2.12f,.53f},stone);
    for (int i=-2;i<=2;++i) {
        for (float z : {.54f,1.05f,1.56f}) {
            float y=i*.43f;
            front(g,1.09f,y,z,.413f,.494f,lit(i%2?0x9999aa:0xb5b2bb,.51f));
            front(g,1.10f,y+.12f,z,.11f,.042f,shadow);
            for (float h : {.13f,.16f})
                front(g,1.10f,y,z+h,.21f,.013f,anodized);
        }
    }
    front(g,1.09f,0,2,2.13f,.33f,lit(0xffedcd,2.1f));
    if (!branded) {
        lettering(g,{1.10f,0,2},"COLLECTION",.23f,shadow);
        return;
    }
    mark(g,{1.10f,.90f,2},.25f,zone,0x855c99);
    lettering(g,{1.10f,-.15f,2},tenant(zone),.14f,shadow);
    bool station=zone==Zone::Northline;
    front(g,1.11f,0,1.53f,1.34f,.17f,lit(0xdecde8,.78f));
    lettering(g,{1.12f,0,1.53f},station?"Drop before last train":"Collect with shift card",.083f,shadow);
    lettering(g,{1.11f,-.86f,.96f},station?"BAG 18":"Damp gear here",.044f,shadow);
}

// Printed tickets and posters are stationary. The ASCII atlas has no bullet.
void poster(Geo g,Zone zone) {
    if (zone==Zone::Crown) {
        front(g,.74f,0,1.61f,2.10f,.70f,lit(0x355e78,.72f));
        mark(g,{.75f,.75f,1.61f},.48f,Zone::WestQuay,lit(0xaddbf2,1.1f));
        lettering(g,{.75f,-.25f,1.72f},"See Crown from the water",.102f,lit(ivory,1.1f));
        lettering(g,{.75f,-.25f,1.48f},"Wakebell Ferries   West Quay",.075f,lit(ivory,1.f));
        front(g,.75f,-.402f,1.48f,.022f,.022f,ivory);
    } else if (zone==Zone::Helix) {
        front(g,.74f,-.55f,1.65f,.70f,1.05f,lit(ivory,.84f));
        lettering(g,{.75f,-.55f,1.98f},"Off shift?",.10f,shadow);
        mark(g,{.75f,-.55f,1.68f},.40f,Zone::Lantern,0xad3932);
        lettering(g,{.75f,-.55f,1.34f},"Broth till 03:00",.064f,shadow);
        lettering(g,{.75f,-.55f,1.23f},"Lantern",.07f,shadow);
    } else if (zone==Zone::WestQuay) {
        front(g,.74f,0,1.64f,1.18f,1.18f,lit(0xd2b8ee,.72f));
        mark(g,{.75f,0,1.85f},.55f,Zone::Northline,0x594268);
        lettering(g,{.75f,0,1.43f},"Leave it wet",.14f,shadow);
        front(g,.75f,0,1.16f,1.18f,.22f,shadow);
        lettering(g,{.76f,0,1.16f},"Northline lockers",.098f,lit(ivory,1.f));
    }
}

void windowBay(Geo g,Zone zone,RGB light,bool branded,bool campaign) {
    const bool food=zone==Zone::Lantern || zone==Zone::Helix;
    const bool laundry=zone==Zone::Highbank || zone==Zone::Northline;
    front(g,.07f,0,1.53f,2.43f,2.62f,lit(light,food?1.12f:.79f));
    front(g,.09f,0,2.58f,2.33f,.27f,lit(light,3.35f));
    for (float side : {-1.f,1.f}) {
        g.box({.54f,side*1.215f,1.39f},{.96f,.11f,2.90f},anodized);
        front(g,1.03f,side*1.215f,1.92f,.028f,1.78f,lit(light,2));
    }
    g.box({.82f,0,2.38f},{.29f,2.34f,.065f},nickel);
    if (food) {
        for (float y : {-.76f,0.f,.76f}) {
            front(g,.11f,y,1.91f,.68f,.75f,lit(finish(zone),.46f));
            for (int row=0;row<4;++row) {
                float z=2.16f-row*.13f;
                front(g,.13f,y+.07f,z,.34f,.036f,lit(ivory,1.3f));
                front(g,.13f,y-.21f,z,.10f,.036f,lit(ivory,1.3f));
            }
        }
        counter(g,zone,branded);
    } else if (laundry) lockers(g,zone,branded);
    else {
        const Mat rails=zone==Zone::Crown ? steel(0xc39e66) : nickel;
        g.box({.80f,0,.19f},{.47f,2.34f,.47f},stone);
        g.box({.87f,0,.43f},{.47f,2.37f,.068f},rails);
        for (float side : {-1.f,1.f}) {
            g.box({.74f,side*1.10f,1.39f},{.075f,.057f,1.92f},rails);
            g.beam({.77f,side*1.10f,.83f},{1.12f,side*1.10f,.83f},.04f,.04f,rails);
            g.beam({1.12f,side*1.10f,.83f},{1.12f,side*1.10f,.70f},.04f,.04f,rails);
        }
        for (float z : {.83f,.70f})
            g.tube({1.12f,-1.12f,z},{1.12f,1.12f,z},.025f,rails,6);
        if (!campaign) {
            for (float y : {-.71f,0.f,.71f}) {
                front(g,.12f,y,1.88f,.62f,.77f,lit(finish(zone),.56f));
                front(g,.135f,y,2.15f,.49f,.05f,lit(light,2.8f));
                for (int row=0;row<5;++row)
                    front(g,.135f,y,2.03f-row*.09f,.46f,.024f,lit(light,1.3f));
            }
            g.box({.51f,0,.74f},{.41f,2.13f,.61f},anodized);
            g.box({.52f,0,1.08f},{.57f,2.18f,.075f},rails);
            front(g,.82f,0,1.08f,2.10f,.045f,lit(light,4));
            if (branded) {
                std::string_view text=zone==Zone::Crown ? "Night desk inside" : "Foot passengers";
                g.box({.68f,0,1.30f},{.055f,1.72f,.37f},anodized);
                front(g,.72f,0,1.38f,1.68f,.23f,lit(ivory,2));
                lettering(g,{.73f,0,1.38f},text,.14f,shadow);
            }
        }
    }
    if (campaign) {
        float y=food ? -.55f : 0.f;
        const float top=food ? 2.175f : zone==Zone::Crown ? 1.96f : 2.23f;
        for (float side : {-1.f,1.f})
            g.tube({.74f,y+side*.23f,top},{.74f,y+side*.23f,2.38f},.012f,nickel,4,false);
        poster(g,zone);
    }
}

// The renderer uses opaque glass. Leave the opening clear and build from the
// back wall out, so the counter, stock and window bars move past one another.
void shelves(Geo g,RGB light,RGB tube,unsigned seed) {
    Rng stock{seed};
    front(g,.13f,0,1.39f,2.14f,1.83f,lit(light,2.35f));
    for (float side : {-1.f,1.f}) {
        Geo end=g.local({.40f,side*1.08f,0},side*Pi*.5f);
        front(end,0,0,1.36f,.56f,1.92f,anodized);
        front(g,.69f,side*1.08f,1.36f,.048f,1.92f,nickel);
    }
    for (int row=0;row<3;++row) {
        float z=.65f+row*.53f;
        g.box({.40f,0,z},{.56f,2.18f,.065f},anodized);
        front(g,.69f,0,z,2.11f,.025f,lit(light,4));
        const bool bottles=row==1 || (row==2 && (seed&1));
        const int count=bottles ? 8 : 6;
        const int gap=stock.index(count+3);
        const float pitch=2.f/count;
        for (int j=0;j<count;++j) {
            if (j==gap) continue;
            float y=(j+.5f)*pitch-1;
            float h=bottles ? .26f : .31f+.055f*((j/2+row)%2);
            float w=pitch*(bottles?.64f:.88f);
            float x=.54f+.04f*(j%2);
            Mat label=lit((j/3+row)%2 ? tube : ivory,1.48f);
            front(g,x,y,z+.033f+h*.5f,w,h,lit(row==0?0x913a27:0x293945,.37f));
            if (bottles) front(g,x,y,z+h+.09f,w*.43f,.114f,shadow);
            front(g,x+.01f,y,z+.17f,w*.96f,.10f,label);
        }
    }
    for (float y : {-.75f,.56f}) {
        front(g,.71f,y,1.12f,.29f,.13f,lit(ivory,1.8f));
        lettering(g,{.725f,y,1.12f},y<0?"$3":"$2",.11f,shadow);
    }
}

void kiosk(Geo g,RGB tube,int campaign) {
    g.box({.46f,0,1.11f},{.71f,1.96f,2.22f},anodized);
    g.poster({.83f,.44f,1.15f},{0,-1,0},campaign,.92f,1.84f,3.75f);
    front(g,.83f,-.46f,1.53f,.74f,.86f,shadow);
    front(g,.84f,-.46f,1.65f,.65f,.49f,lit(tube,2.8f));
    lettering(g,{.85f,-.46f,1.70f},"TAP",.19f,shadow);
    front(g,.85f,-.46f,1.53f,.38f,.025f,shadow);
    for (float y : {-.65f,-.46f,-.27f})
        front(g,.84f,y,1.25f,.13f,.084f,lit(ivory,2.2f));
    g.box({.89f,-.46f,1.03f},{.18f,.82f,.068f},nickel);
    front(g,.83f,-.46f,.67f,.69f,.26f,rubber());
    front(g,.84f,-.46f,.76f,.56f,.025f,lit(tube,7));
    for (int i=0;i<4;++i)
        front(g,.83f,-.46f,.22f+.052f*i,.58f,.028f,shadow);
}

void displayCase(Geo g,RGB light,RGB tube,unsigned seed,bool machine) {
    front(g,.08f,0,1.42f,2.38f,2.83f,lit(light,.42f));
    for (float side : {-1.f,1.f})
        g.box({.52f,side*1.22f,1.36f},{.93f,.13f,2.96f},anodized);
    if (machine) {
        kiosk(g,tube,(seed>>4)%8);
    } else {
        g.box({.53f,0,.17f},{.98f,2.31f,.86f},stone);
        shelves(g,light,tube,seed);
        g.box({.90f,0,1.49f},{.086f,.047f,1.85f},nickel);
    }
    g.box({.51f,0,2.59f},{.96f,2.34f,.43f},anodized);
    front(g,1,0,2.59f,2.21f,.34f,lit(tube,2.6f));
    lettering(g,{1.015f,0,2.59f},machine?"SELF SERVICE":"COLD DRINKS",.263f,shadow);
}

// Shop wings use only the visible faces of their soffit, reveals and plinth.
void reveal(Geo g,float w,float depth,RGB light) {
    const float half=w*.5f;
    for (float side : {-1.f,1.f}) {
        Geo end=g.local({depth*.5f,side*half,0},-side*Pi*.5f);
        front(end,0,0,1.68f,depth,2.56f,lit(light,.36f));
        front(g.local({depth*.5f,side*(half+.134f),0},side*Pi*.5f),
              0,0,1.42f,depth,3.10f,anodized);
        front(g,depth,side*(half+.067f),1.42f,.134f,3.10f,anodized);
    }
    front(g,depth,0,-.12f,w,1.04f,stone);
    g.quad({.04f,-half,.40f},{depth,-half,.40f},{depth,half,.40f},{.04f,half,.40f},nickel);
    g.quad({.04f,half,2.96f},{depth,half,2.96f},{depth,-half,2.96f},{.04f,-half,2.96f},lit(light,2));
    front(g,depth+.01f,0,2.46f,w,.064f,anodized);
    front(g,depth,0,2.91f,w,.092f,lit(light,4.8f));
}

void lounge(Geo g,float width,RGB light,RGB tube,bool freight) {
    const int panes=std::max(1,int(std::round(width/2.7f)));
    const float pitch=width/panes;
    for (int i=0;i<panes;++i) {
        const float y=(i+.5f)*pitch-width*.5f;
        front(g,.16f,y,1.73f,pitch*.75f,1.68f,lit(light,.49f));
        if (freight) {
            front(g,.31f,y,1.02f,pitch*.78f,1.24f,anodized);
            for (float h : {.72f,1.31f})
                front(g,.32f,y,h,pitch*.77f,.068f,lit(tube,1.3f));
        } else {
            g.tube({.49f,y,2.23f},{.49f,y,2.96f},.018f,anodized,3,false);
            g.cone({.49f,y,2.04f},{.49f,y,2.26f},.26f,.085f,lit(light,4.7f),6,false);
            front(g,.61f,y-.24f,.79f,.43f,.78f,shadow);
            front(g,.63f,y+.29f,.74f,.43f,.68f,shadow);
        }
        if (i) front(g,.86f,y-pitch*.5f,1.68f,.11f,2.56f,anodized);
    }
    front(g,.70f,0,.66f,width,.52f,anodized);
    front(g,.72f,0,.95f,width,.07f,lit(tube,1.7f));
    const float w=width*.5f;
    g.quad({.47f,-w,.985f},{.72f,-w,.985f},{.72f,w,.985f},{.47f,w,.985f},nickel);
}

void serviceBay(Geo g,float w,RGB tube,RGB light,unsigned seed,bool freight) {
    const float top=(seed&1) ? 2.34f : 1.98f;
    front(g,.10f,0,1.33f,w,3.26f,steel(0x4b5359,.61f));
    for (float z=.22f;z<top;z+=.25f)
        front(g,.115f,0,z,w,.037f,shadow);
    const int panes=std::max(1,int(w/1.34f));
    for (int i=0;i<panes;++i) {
        float y=w*((i+.5f)/panes-.5f);
        front(g,.12f,y,(top+2.85f)*.5f,w/panes-.08f,2.85f-top,lit(light,freight?1.65f:.39f));
    }
    for (float side : {-1.f,1.f}) {
        float y=side*(w*.5f-.08f);
        g.box({.24f,y,1.35f},{.4f,.18f,3.2f},anodized);
        for (float z : {.36f,.58f,.80f})
            front(g,.45f,y,z,.16f,.10f,lit(tube,.72f));
    }
    if (freight) {
        front(g,.13f,0,1.35f,1.49f,.52f,shadow);
        lettering(g,{.145f,0,1.35f},seed&2 ? "IN" : "OUT",.43f,lit(ivory,1.4f));
    }
}

constexpr int Shutter=0, Provisions=1, Payment=2, Lounge=3;

std::string_view wingSign(Zone zone,unsigned seed,int kind,bool loading,bool hatch) {
    if (hatch) return zone==Zone::Kiln ? "SCALE" : "BOOKINGS";
    if (loading) return zone==Zone::Kiln ? "PACKING" : "TOOLS";
    if (kind==Provisions) return seed&1 ? "PROVISIONS" : "SUNDRIES";
    return seed&1 ? "PICKUP" : "QUICK PAY";
}

void wingBay(Geo g,float width,Zone zone,unsigned seed,int kind,RGB tube,RGB light,
             bool loading,bool hatch,bool branded,int detail) {
    float w=width-.38f;
    const bool shutter=!hatch && (kind==Shutter || (loading && kind==Payment));
    const float depth=shutter ? .57f : .95f;
    const float signHeight=(seed&8) ? .61f : .84f;
    const float mid=2.96f+signHeight*.5f;
    const float roomPower=hatch ? .43f : kind==Provisions ? 1.56f : 1.06f;
    const RGB accent=(seed&16) ? tube : light;
    const bool panel=hatch || (!shutter && kind!=Lounge);
    const float signWidth=std::min(w-.18f,5.6f);
    const float signY=(w-signWidth)*((seed&32)?.42f:-.42f);
    if (detail) {
        front(g,.34f,0,1.61f,w,2.70f,shutter ? anodized : lit(light,roomPower*.8f));
        front(g,.36f,0,shutter?2.59f:2.81f,w,shutter?.42f:.25f,lit(light,shutter?.82f:2.9f));
        if (panel) front(g,.38f,signY,mid,signWidth,signHeight-.09f,lit(accent,1.37f));
        front(g,.41f,0,1.43f,w,.42f,anodized);
        return;
    }
    g.box({depth*.5f,0,mid},{depth,w+.25f,signHeight},anodized);
    if (shutter) {
        serviceBay(g,w,tube,light,seed,loading);
        front(g,depth+.01f,0,3.08f,w*.39f,.08f,lit(light,2.4f));
        return;
    }
    if (panel) {
        const auto name=wingSign(zone,seed,kind,loading,hatch);
        float height=std::min(signHeight*.82f,(signWidth-.18f)/(.58f*name.size()));
        front(g,depth+.01f,signY,mid,signWidth,signHeight-.09f,lit(accent,2.25f));
        lettering(g,{depth+.024f,signY,mid},name,height,shadow);
    } else {
        front(g,depth+.01f,0,3.15f,w*.91f,.045f,lit(accent,5));
    }
    reveal(g,w,.86f,light);
    front(g,.06f,0,1.68f,w,2.56f,lit(light,roomPower));
    if (hatch) {
        g.box({.31f,0,1.44f},{.58f,1.62f,2.10f},steel(finish(zone)));
        dockHatch(g,zone==Zone::Kiln,branded);
    } else if (kind==Lounge || loading) {
        lounge(g,w,light,tube,loading);
        return;
    } else if (kind==Provisions) {
        shelves(g,light,tube,seed);
    } else {
        kiosk(g.local({0,0,.4f}),tube,(seed>>8)%8);
    }
    for (float side : {-1.f,1.f}) {
        float edge=w*.5f;
        if (edge<1.5f) continue;
        float span=edge-1.17f;
        float y=side*(edge-span*.5f);
        front(g,.86f,side*1.17f,1.43f,.088f,2.06f,anodized);
        front(g,.19f,y,1.62f,span*.85f,1.57f,lit(finish(zone),.65f));
        for (int i=0;i<4;++i)
            front(g,.32f,y,1.03f+i*.36f,span*.84f,.092f,lit(light,1.96f));
        front(g,.57f,y,.73f,span,.66f,anodized);
    }
}

} // namespace

void shopGeometry(Tile& out,const Lot& lot,int detail) {
    if (lot.landmark!=Landmark::None || lot.size.y<6) return;
    const Zone zone=lot.zone;
    const bool loading=zone==Zone::Kiln || zone==Zone::Breakwater;
    const bool market=zone==Zone::Lantern;
    const bool wide=lot.size.y>=9;
    const float half=wide ? 4.5f : 3.f;
    const unsigned layout=mixBits(lot.seed^0xe09a37u);
    const float side=(layout&1) ? -1.f : 1.f;
    const bool endDoor=wide && (loading || (layout&8));
    const float door=wide ? (endDoor ? -3.f*side : 0.f) : -1.5f*side;
    const float display=loading || !wide ? 1.5f*side : 3.f*side;
    const float other=endDoor ? 0.f : -display;
    const float extra=lot.size.y*.5f-half;
    // Keep even the narrow end unit at least one full three-metre bay wide.
    const int spare=int(extra*2/3);
    const int reserve=spare/3;
    const float shift=spare>0 ? 3.f*(reserve+(layout>>8)%(spare-2*reserve+1))-extra : 0.f;
    const bool branded=mixBits(lot.seed^0x9d505u)%(market?3:5)==0;
    const bool closed=!branded && !loading && mixBits(lot.seed^0x93ca1u)%6==0;
    const bool campaign=!closed && (zone==Zone::Crown || zone==Zone::WestQuay || zone==Zone::Helix)
                        && mixBits(lot.seed^0x518c09u)%8==0;
    const RGB light=loading || zone==Zone::Helix ? 0xffecd0 : market ? 0xffb467 : 0xffd096;
    const RGB tube=tubeColor(zone,mixBits(lot.seed^0x1a9703u));
    const float signWidth=wide ? (branded?7.3f:5.8f) : 4.92f;
    const float signY=wide ? side*(branded?.28f:.87f) : 0;
    Frame origin=pose(lot.base,lot.yaw).compose(pose({lot.size.x*.5f,shift,0},0));
    // On the ridge, seat the steps on the street side of the sloping parcel.
    origin.origin.z+=clamp(terrainAt(origin.point({1.3f,door,0}).xy())-lot.base.z,-.8f,.60f);
    Geo g{out.mesh,origin};
    if (detail>=2) {
        if (!closed) {
            front(g,.24f,signY,3.58f,signWidth,.76f,lit(tube,1.82f));
            front(g,.23f,door,1.63f,2.3f,2.36f,lit(light,1.02f));
        }
        return;
    }

    // Preserve the same shop boundaries and lit slots through the distance swap.
    const float hatchSide=shift>0 ? -1.f : 1.f;
    const bool service=closed || (!branded && layout%5==0);
    const bool vending=(layout&16)!=0;
    bool stocked=wide && !service && !vending;
    bool automated=wide && !service && vending;
    for (float sign : {side,-side}) {
        const float width=extra-sign*shift;
        if (width<3) continue;
        const int bays=std::min(4,std::max(1,int(std::round(width/8.5f))));
        const float pitch=width/bays;
        Rng wing{mixBits(lot.seed^(sign<0?0x976f31u:0xad789cu))};
        const int start=wing.index(4);
        for (int i=0;i<bays;++i) {
            float y=sign*(half+pitch*(i+.5f));
            int kind=(start+i)%4;
            // One stocked case and one payment station per address. Extend the
            // seating or loading area into the remaining window slots.
            if (!loading) {
                if (kind==Provisions && stocked) kind=Lounge;
                if (kind==Payment && automated) kind=Shutter;
                stocked|=kind==Provisions;
                automated|=kind==Payment;
            }
            bool hatch=loading && sign==hatchSide && i==0;
            wingBay(g.local({0,y,0}),pitch,zone,wing.next(),kind,tube,light,loading,hatch,branded,detail);
        }
    }

    if (detail) {
        g.box({.54f,0,1.91f},{1.04f,half*2,4.08f},anodized);
        g.box({1.19f,0,2.94f},{.30f,half*2-.32f,.18f},market?lacquer(finish(zone)):nickel);
        front(g,1.345f,0,2.94f,half*2-.46f,.09f,lit(tube,closed?.35f:6.f));
        if (closed) return;
        front(g,1.08f,door,1.54f,2.30f,2.48f,lit(light,.85f));
        front(g,1.09f,door,2.61f,2.22f,.26f,lit(light,3));
        front(g,1.08f,signY,3.58f,signWidth,.81f,lit(branded?markColor(zone):tube,1.62f));
        if (loading) {
            front(g,1.08f,display,2.13f,wide?3.8f:1.8f,.36f,lit(light,1.68f));
        } else {
            front(g,1.08f,display,1.75f,2.34f,1.82f,lit(light,1.03f));
            front(g,1.09f,display,2.55f,2.30f,.33f,lit(light,3));
            if (wide && !service) {
                front(g,1.08f,other,1.41f,2.17f,1.85f,lit(light,1.16f));
                front(g,1.08f,other,2.59f,2.21f,.34f,lit(tube,2.15f));
            }
        }
        return;
    }

    canopy(g,half,zone,light,tube,closed);
    entrance(g.local({0,door,0}),zone,branded,light,closed,tube);
    if (loading) {
        rollerDoor(g.local({0,display,0}),wide?6.f:3.f,zone,branded);
    } else {
        Geo window=g.local({0,display,0});
        if (closed) rollerDoor(window,3,zone,false);
        else windowBay(window,zone,light,branded,campaign);
        if (wide) {
            Geo bay=g.local({0,other,0});
            if (service) rollerDoor(bay,3,zone,false);
            else displayCase(bay,light,tube,layout,vending);
        }
    }
    fascia(g.local({0,signY,0}),zone,signWidth,layout>>5,branded,closed,tube);
    if (closed) return;
    if ((layout&2) && !loading) blade(g.local({0,side*(half-.08f),0}),zone,tube,branded);
    if (branded || (layout&4))
        out.lights.push_back({g.frame.point({.80f,door,2.73f}),light,6,650,
                              g.frame.vector(unit(V3{.64f,0,-1})),33});
}
} // namespace night

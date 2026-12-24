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

void fascia(Geo g,Zone zone) {
    const auto name=tenant(zone);
    const float h=std::min(.31f,2.04f/(.58f*name.size()));
    const Mat ink=lit(markColor(zone),2.4f);
    g.box({1.115f,0,3.53f},{.07f,2.76f,.61f},anodized);
    front(g,1.155f,0,3.53f,2.70f,.55f,lit(finish(zone),.42f));
    mark(g,{1.165f,1.075f,3.53f},.42f,zone,ink);
    lettering(g,{1.165f,-.21f,3.53f},name,h,ink);
}

void blade(Geo g,Zone zone) {
    // The two faces have their own reading direction, including the chipped corner.
    g.box({1.01f,0,3.05f},{.65f,.105f,.90f},anodized);
    for (float side : {-1.f,1.f}) {
        Geo face=g.local({1.01f,side*.055f,3.05f},side*Pi*.5f);
        front(face,0,0,0,.60f,.84f,lit(finish(zone),.48f));
        mark(face,{.008f,0,0},.50f,zone,lit(markColor(zone),.75f));
    }
    for (float z : {2.75f,3.36f}) {
        g.box({.61f,0,z},{.17f,.05f,.06f},nickel);
        g.box({.546f,0,z},{.032f,.18f,.16f},anodized);
        for (float y : {-.064f,.064f}) front(g,.566f,y,z,.023f,.023f,nickel);
    }
    g.beam({.54f,.087f,3.41f},{.54f,.087f,3.7f},.022f,.022f,anodized);
    g.beam({.54f,.087f,3.41f},{.69f,.03f,3.41f},.022f,.022f,anodized);
    front(g,.534f,-.063f,2.62f,.024f,.104f,0x613825);
}

void entrance(Geo g,Zone zone,bool branded,RGB light) {
    // Set the doors 900 mm behind the outer frame. Return the glazing into the reveal.
    g.box({.11f,0,1.56f},{.14f,2.42f,2.56f},anodized);
    g.box({.69f,0,.055f},{1.29f,2.39f,.21f},stone);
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
        front(g,.187f,side*.56f,1.46f,1.055f,2.18f,glass(0x24313a));
        front(g,.193f,side*.56f,.49f,1.055f,.24f,steel(0x5e6565));
        front(g,.193f,side*.56f,1.32f,1.055f,.032f,nickel);
        g.box({.25f,side*.115f,1.30f},{.038f,.036f,.64f},nickel);
        for (float z : {1.02f,1.58f})
            g.box({.21f,side*.115f,z},{.06f,.036f,.032f},anodized);
    }
    front(g,.19f,0,2.68f,2.18f,.14f,lit(light,.65f));
    g.box({.62f,0,2.85f},{.89f,2.40f,.10f},steel(0x655e50));
    g.box({.72f,0,2.785f},{.18f,1.1f,.038f},anodized);
    g.box({.72f,0,2.762f},{.125f,1.04f,.016f},lit(light,3.4f));
    if (!branded) return;
    mark(g,{.20f,.56f,1.81f},.26f,zone,lit(markColor(zone),.78f));
    if (zone==Zone::Lantern) {
        front(g,.20f,-.56f,1.78f,.86f,.17f,lit(ivory,.92f));
        lettering(g,{.207f,-.56f,1.78f},"Counter open till 03:00",.055f,shadow);
    }
}

void canopy(Geo g,float half,Zone zone,RGB light) {
    const bool canvas=zone==Zone::Lantern;
    const Mat trim=canvas ? lacquer(finish(zone)) : steel(zone==Zone::Crown ? 0xb18a5a : 0x66727c);
    const float w=half-.30f;
    // Recess both ends so the projecting sign and its anchors clear the fascia.
    front(g,.02f,0,1.40f,2*w,2.96f,shadow);
    g.box({.54f,0,3.49f},{1.08f,2*w,.92f},anodized);
    g.box({.68f,0,2.94f},{1.34f,2*w,.18f},trim);
    if (canvas) {
        g.quad({1.08f,-w,3.22f},{1.35f,-w,3.03f},{1.35f,w,3.03f},{1.08f,w,3.22f},trim);
        g.tri({1.08f,-w,3.03f},{1.35f,-w,3.03f},{1.08f,-w,3.22f},trim);
        g.tri({1.08f,w,3.03f},{1.08f,w,3.22f},{1.35f,w,3.03f},trim);
        for (int i=-3;i<=3;++i) {
            const float y=i*w*.29f;
            front(g,1.355f,y,2.89f,w*.28f,.22f,trim);
            front(g,1.36f,y,2.82f,w*.28f,.022f,ivory);
        }
    } else {
        front(g,1.355f,0,2.94f,w*2-.10f,.045f,lit(light,1.55f));
    }
    for (float side : {-1.f,1.f}) {
        float y=side*(w-.067f);
        g.beam({1.28f,y,3.02f},{1.08f,y,3.86f},.035f,.035f,nickel);
        g.box({1.094f,y,3.86f},{.045f,.104f,.105f},trim);
        g.box({.265f,side*(half-.15f),1.92f},{.53f,.30f,4.06f},trim);
    }
}

void dockHatch(Geo g,bool freezer,bool branded) {
    // The weigh station and the booking hatch share the weatherproof enclosure.
    g.box({.79f,0,1.36f},{.38f,1.02f,1.14f},steel(0x7c8585,.53f));
    front(g,.99f,0,1.49f,.91f,.72f,anodized);
    front(g,1,0,1.49f,.83f,.63f,glass(0x303f45));
    g.box({.92f,0,1.97f},{.64f,1.16f,.09f},anodized);
    g.box({1.13f,0,1.91f},{.10f,.82f,.035f},lit(0xffe3aa,2));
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
            front(g,.63f,side*u,2.13f,.77f,.33f,glass(0x374954));
            front(g,.64f,side*u,2.25f,.68f,.032f,lit(0xffd6a2,.7f));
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
        g.cone({1.14f,y,2.21f},{1.14f,y,2.61f},.148f,.119f,lit(ivory,1.85f),8);
        for (float z : {2.20f,2.61f})
            g.tube({1.14f,y,z},{1.14f,y,z+.024f},.126f,wood,8,false);
    }
    for (float y : {-.42f,-.09f})
        g.cone({.96f,y,1.054f},{.96f,y,1.17f},.065f,.13f,0xe7d6ae,8);
    if (branded) {
        front(g,.74f,.55f,1.64f,.60f,.40f,lit(ivory,.88f));
        front(g,.75f,.55f,1.78f,.49f,.021f,wood);
        lettering(g,{.75f,.55f,1.61f},"Fish broth  $6",.05f,shadow);
    }
}

void lockers(Geo g,Zone zone,bool branded) {
    g.box({.84f,0,1.18f},{.48f,2.19f,2.03f},anodized);
    for (int i=-2;i<=2;++i) {
        for (float z : {.54f,1.05f,1.56f}) {
            float y=i*.43f;
            front(g,1.09f,y,z,.413f,.494f,steel(i%2?0x9999aa:0xb5b2bb,.47f));
            front(g,1.10f,y+.12f,z,.11f,.042f,shadow);
            for (float h : {.13f,.16f})
                front(g,1.10f,y,z+h,.21f,.013f,anodized);
        }
    }
    if (!branded) return;
    front(g,1.09f,0,2,2.13f,.33f,lit(0xffedcd,.92f));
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
    g.box({.36f,0,1.39f},{.66f,2.55f,2.93f},anodized);
    front(g,.70f,0,1.58f,2.33f,2.33f,glass(0x354858));
    front(g,.71f,0,2.58f,2.33f,.27f,lit(light,.58f));
    for (float side : {-1.f,1.f})
        g.box({.79f,side*1.215f,1.39f},{.44f,.11f,2.92f},anodized);
    g.box({.82f,0,2.38f},{.29f,2.34f,.065f},nickel);
    if (food) counter(g,zone,branded);
    else if (laundry) lockers(g,zone,branded);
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
            for (float y : {-.71f,0.f,.71f})
                front(g,.72f,y,1.97f,.57f,.68f,lit(light,.24f));
            if (branded) {
                std::string_view text=zone==Zone::Crown ? "Night desk inside" : "Foot passengers";
                front(g,.72f,0,1.38f,1.68f,.23f,lit(ivory,.65f));
                lettering(g,{.73f,0,1.38f},text,.14f,shadow);
            }
        }
    }
    if (campaign) poster(g,zone);
}

// Continue the shop module across long podiums without multiplying active tenants.
void infill(Geo g,float width,bool loading,int detail) {
    if (width<1.f) return;
    const float w=width-.40f;
    front(g,.07f,0,1.90f,w,3.80f,loading?steel(0x454a4d,.64f):glass(0x233443));
    front(g,.085f,0,.24f,w,.48f,stone);
    front(g,.085f,0,3.51f,w,.78f,anodized);
    if (detail) return;
    const int bays=std::max(1,int(std::round(width/(loading?6.f:3.f))));
    for (int i=0;i<=bays;++i) {
        float y=(w-.14f)*(float(i)/bays-.5f);
        front(g,.10f,y,1.96f,.14f,3.86f,nickel);
    }
    if (loading) {
        for (int i=1;i<9;++i)
            front(g,.094f,0,.47f+i*.29f,w,.048f,anodized);
    } else {
        front(g,.091f,0,2.83f,w,.54f,glass(0x425363));
        front(g,.094f,0,2.54f,w,.052f,nickel);
    }
}

} // namespace

void shopGeometry(Tile& out,const Lot& lot,int detail) {
    if (detail>=2 || lot.landmark!=Landmark::None || lot.size.y<6) return;
    const Zone zone=lot.zone;
    const bool loading=zone==Zone::Kiln || zone==Zone::Breakwater;
    const bool market=zone==Zone::Lantern;
    const bool wide=lot.size.y>=9;
    const float half=wide ? 4.5f : 3.f;
    const unsigned layout=mixBits(lot.seed^0xe09a37u);
    const float side=(layout&1) ? -1.f : 1.f;
    const float door=wide ? (loading ? -3.f*side : 0.f) : -1.5f*side;
    const float display=wide && !loading ? 3.f*side : 1.5f*side;
    const float fasciaY=wide && !loading ? door : door+side*.33f;
    const float extra=lot.size.y*.5f-half;
    const float shift=extra>=3 ? 3.f*(int(layout%3)-1) : 0;
    const bool branded=mixBits(lot.seed^0x9d505u)%(market?3:5)==0;
    const bool shuttered=!branded && !loading && mixBits(lot.seed^0x93ca1u)%4==0;
    const bool campaign=!shuttered && (zone==Zone::Crown || zone==Zone::WestQuay || zone==Zone::Helix)
                        && mixBits(lot.seed^0x518c09u)%8==0;
    const RGB light=shuttered ? 0x897965 : (loading || zone==Zone::Helix ? 0xffecd0 : 0xffbd77);
    Frame origin=pose(lot.base,lot.yaw).compose(pose({lot.size.x*.5f,shift,0},0));
    // On the ridge, seat the steps on the street side of the sloping parcel.
    origin.origin.z+=clamp(terrainAt(origin.point({1.3f,door,0}).xy())-lot.base.z,-.8f,.8f);
    Geo g{out.mesh,origin};
    for (float sign : {-1.f,1.f}) {
        float width=extra-sign*shift;
        infill(g.local({0,sign*(half+width*.5f),0}),width,loading,detail);
    }

    if (detail) {
        // Two solids and filtered faces only. No letters or individual hardware.
        g.box({.54f,0,1.91f},{1.04f,half*2,4.08f},anodized);
        g.box({1.19f,0,2.94f},{.30f,half*2-.60f,.18f},market?lacquer(finish(zone)):nickel);
        front(g,1.07f,door,1.54f,2.30f,2.48f,glass());
        front(g,1.08f,door,2.67f,2.22f,.20f,lit(light,.81f));
        front(g,1.345f,0,2.94f,half*2-.68f,.048f,market?Mat{ivory}:lit(light,1.5f));
        if (!loading && !shuttered) {
            front(g,1.07f,display,1.56f,2.34f,2.34f,glass(0x384954));
            front(g,1.08f,display,2.54f,2.30f,.33f,lit(light,market?1.02f:.64f));
        }
        if (branded)
            front(g,1.08f,fasciaY,3.53f,2.70f,.55f,lit(mixColor(finish(zone),markColor(zone),.52f),.90f));
        return;
    }

    canopy(g,half,zone,light);
    entrance(g.local({0,door,0}),zone,branded,light);
    if (loading) {
        rollerDoor(g.local({0,display,0}),wide?6.f:3.f,zone,branded);
        // Fit the enclosure to the wider fixed wall, clear of the moving shutter.
        if (extra+std::abs(shift)>=2)
            dockHatch(g.local({-.52f,(shift>0 ? -1 : 1)*(half+1.f),0}),zone==Zone::Kiln,branded);
    } else {
        Geo window=g.local({0,display,0});
        if (shuttered) rollerDoor(window,3,zone,false);
        else windowBay(window,zone,light,branded,campaign);
        if (wide) rollerDoor(g.local({0,-display,0}),3,zone,false);
    }
    if (branded) {
        fascia(g.local({0,fasciaY,0}),zone);
        if ((layout&2) && !loading) blade(g.local({0,side*(half-.15f),0}),zone);
        if (layout&4)
            out.lights.push_back({g.frame.point({.80f,door,2.73f}),light,6,320,
                                  g.frame.vector(unit(V3{.57f,0,-1})),33});
    }
}
} // namespace night

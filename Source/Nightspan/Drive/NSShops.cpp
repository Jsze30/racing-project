#include "NSStreetside.h"

namespace night {
namespace {

// Extrusions and fittings have a continuous finish. Reserve riveted sheet
// for the wide panels, where the fasteners can stay at their actual scale.
constexpr Mat anodized{0x495259,.43f,.63f,.04f};
constexpr Mat nickel{0xabb4b4,.31f,.68f,.07f};
constexpr Mat brass{0xc79c64,.32f,.65f,.14f};
constexpr V3 read{0,-1,0};
constexpr Mat stone=faced(Cover::Block,0x7a7873,.7f);
constexpr Mat shadow{0x15191d};
constexpr RGB ivory = 0xffe7ba;
constexpr Mat tidePaint=lit(0x386989,.58f);

void front(Geo g,float x,float y,float z,float width,float height,Mat m) {
    const float l=y-width*.5f, r=y+width*.5f, b=z-height*.5f, t=z+height*.5f;
    const float tile=m.surface==Surface::Wall ? sheetSize(m) : m.surface==Surface::Metal ? 1.6f : 2.4f;
    g.quad({x,l,b},{x,r,b},{x,r,t},{x,l,t},m,{width/tile,-height/tile},{l/tile,-b/tile});
}

// A folded channel seen from the pavement. The two returns stay visible
// edge-on, where a strip drawn on the glass would disappear.
void stile(Geo g,float back,float face,float y,float width,float low,float high,Mat m) {
    const float z=(low+high)*.5f;
    front(g,face,y,z,width,high-low,m);
    for (float side : {-1.f,1.f}) {
        Geo end=g.local({(face+back)*.5f,y+side*width*.5f,0},side*Pi*.5f);
        front(end,0,0,z,face-back,high-low,m);
    }
}

// Both ends meet the jambs.
void transom(Geo g,float back,float face,float width,float z,Mat m) {
    const float w=width*.5f,lo=z-.035f,hi=z+.035f;
    front(g,face,0,z,width,hi-lo,m);
    g.quad({back,-w,hi},{face,-w,hi},{face,w,hi},{back,w,hi},m);
    g.quad({back,w,lo},{face,w,lo},{face,-w,lo},{back,-w,lo},m);
}

// Only the front, sides and top are visible from the street.
void shopBlock(Geo g,float x,float y,float z,float depth,float width,float height,Mat m) {
    stile(g,x-depth,x,y,width,z,z+height,m);
    const float a=y-width*.5f,b=y+width*.5f;
    g.quad({x-depth,a,z+height},{x,a,z+height},{x,b,z+height},{x-depth,b,z+height},
           m,{depth/2.4f,width/2.4f});
}

// A viewer looking back at the lot faces -X, so reading right goes toward -Y.
void lettering(Geo g,V3 p,std::string_view copy,float h,Mat ink) {
    g.text(p,read,Up,copy,h,ink);
}

std::string_view tenant(Zone zone) {
    switch (zone) {
    case Zone::Crown: return "Saltglass Hotel";
    case Zone::Lantern: return "Three Ladles";
    case Zone::Helix: return "CANTEEN";
    case Zone::WestQuay: return "Wakebell Ferries";
    case Zone::Breakwater: return "Winchwick Marine";
    case Zone::Kiln: return "Rimehook Ice";
    case Zone::Highbank:
    case Zone::Northline: return "Fathomfold Laundry";
    case Zone::Skyport: return "Wakebell Air";
    case Zone::Speedway: return "Rimehook Ice";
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
    case Zone::Skyport: return 0x37566d;
    case Zone::Speedway: return 0x5a3a3a;
    }
    return 0x343539;
}

RGB markColor(Zone zone) {
    switch (zone) {
    case Zone::Skyport:
    case Zone::Speedway:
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
    case Zone::Skyport:
    case Zone::Speedway:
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
RGB tubeColor(Zone zone,int room,unsigned seed) {
    switch (zone) {
    case Zone::Lantern:
        if (room==10) return 0x7adacb;
        if (room==7) return ivory;
        if (room==8) return 0xffab57;  // Broth counters
        if (room==14) return 0x85c6ee; // Marine radio
        if (room==11) return 0xf6acc1; // Alterations
        return seed&1 ? 0xff6951 : 0xff6292;
    case Zone::Crown:
        switch (room) {
        case 0: case 3: return 0xb6daff;
        case 4: return 0xff7383;
        case 7: case 9: return 0x8ce2cf;
        case 11: return 0xe0ceff;
        default: return 0xffb259;
        }
    case Zone::Skyport:
    case Zone::Speedway:
    case Zone::WestQuay: return seed%3 ? 0x48dbff : 0xff5888;
    case Zone::Kiln: return 0xffac38;
    case Zone::Breakwater: return 0xff7352;
    case Zone::Helix: return seed%3 ? 0x54eada : 0x9380ff;
    case Zone::Northline: return seed&1 ? 0xb586ff : 0x5fbcff;
    case Zone::Highbank: return seed&1 ? 0xe296ff : 0xffbd83;
    }
    return ivory;
}

// Keep the street nameplate and the view through the door on the same lease.
std::pair<std::string_view,int> trade(Zone zone,unsigned seed,bool branded) {
    static constexpr std::pair<std::string_view,int> shops[][8]={
        {{"Tide Coffee",6},{"EXCHANGE",0},{"Glasshouse Tea",7},{"Sounding House",3},
         {"Late Grocer",9},{"LOBBY BAR",4},{"Sable Books",2},{"Suit repair",11}},
        {{"Fish bar",10},{"TEA",7},{"NIGHT MARKET",9},{"Hot broth",8},
         {"ALTERATIONS",11},{"DINER",6},{"Fish auction",10},{"Radio repair",14}},
        {{"PORT PASS",3},{"Crew mess",8},{"TICKETS",0},{"Chandlery",9},
         {"NIGHT PARKING",1},{"Baggage",15},{"WAITING ROOM",4},{"Motor works",14}},
        {{"REPAIRS",14},{"NET LOFT",11},{"HOISTS",14},{"Boat fittings",9},
         {"Gate control",1},{"Rigging",14},{"Tide office",3},{"Crew room",5}},
        {{"COLD STORE",10},{"DISPATCH",3},{"Truck service",14},{"Refrigeration",1},
         {"FISH PACKING",10},{"Freight office",0},{"FLAKE ICE",10},{"Tool crib",14}},
        {{"TIDAL LAB",12},{"Sample return",12},{"NIGHT STUDY",2},{"Canteen",6},
         {"FIELD OFFICE",3},{"Tide records",1},{"Reading room",7},{"LAB SUPPER",8}},
        {{"LOCKERS",15},{"Ticket office",3},{"Night train",4},{"BAG DROP",15},
         {"BIKE REPAIR",14},{"Station cafe",8},{"Uniforms",11},{"LATE SHOP",9}},
        {{"Upper Steps Bakery",6},{"DRY CLEAN",15},{"Tea house",7},{"Tailor",11},
         {"RIDGE CAFE",8},{"Market",9},{"WASH HOUSE",15},{"ROOMS",4}},
        {{"Departures Bar",4},{"TICKETS",0},{"Baggage",15},{"Gate coffee",6},
         {"Bay Books",2},{"NOODLES",8},{"Crew room",5},{"LATE SHOP",9}},
        {{"TICKETS",0},{"PIT GRILL",8},{"Tire service",14},{"Race programs",2},
         {"FAN BAR",4},{"Team caps",11},{"Tuning bench",14},{"Dock coffee",6}}
    };
    if (branded) {
        constexpr int rooms[]={13,8,3,14,10,8,15,15,3,10};
        return {tenant(zone),rooms[static_cast<int>(zone)]};
    }
    return shops[static_cast<int>(zone)][seed%8];
}

int adjoiningRoom(int room) {
    // A shop floor opens onto a different room, even in the narrowest units.
    constexpr int next[]={3,12,4,0,7,4,8,2,6,14,9,15,1,2,3,11};
    return next[room];
}

// Keep each frontage on its own district's lease list. Exhaust the unused
// shop floors before taking a back room, then start another run on long lots.
std::pair<std::string_view,int> nextShop(Zone zone,unsigned seed,unsigned& seen,int previous=-1) {
    auto fallback=trade(zone,seed,false);
    for (int i=0;i<8;++i) {
        const auto shop=trade(zone,seed+3*i,false);
        if (fallback.second==previous) fallback=shop;
        if (!(seen & (1u<<shop.second))) {
            seen|=1u<<shop.second;
            return shop;
        }
    }
    for (int i=0;i<8;++i) {
        const int room=adjoiningRoom(trade(zone,seed+i,false).second);
        if (!(seen & (1u<<room))) {
            seen|=1u<<room;
            return {{},room};
        }
    }
    seen=1u<<fallback.second;
    return fallback;
}

RGB shopLight(Zone zone,int room) {
    if (room==10 || room==12 || room==1) return 0xbde5ef;
    if (room==6 || room==8) return 0xffb467;
    if (room==9 || room==3) return 0xd8eeff;
    if (room==7) return 0xffe6ab;
    switch (zone) {
    case Zone::Lantern: return 0xffb467;
    case Zone::Helix:
    case Zone::Breakwater:
    case Zone::Kiln: return 0xffecd0;
    default: return 0xffd096;
    }
}

// Keep long names inside the rim. Give shorter ones wider strokes for
// oblique views along the curb, without stretching a three-letter word across the shop.
float signText(Geo g,V3 center,std::string_view name,float width,float height,Mat ink) {
    const float pitch=width/name.size();
    const float h=std::min(height,pitch/.58f);
    const float advance=std::min(pitch,.72f*h);
    g.text(center,read,Up,name,h,ink,advance/h);
    return advance*name.size();
}

Mat signPaper(RGB tube) {
    return {mixColor(tube,ivory,.58f),.76f,0,.84f};
}

void fascia(Geo g,Zone zone,float width,unsigned seed,bool branded,bool closed,bool paper,RGB tube,
            std::string_view name,RGB paint) {
    const float inset=branded ? .88f : 0.f;
    const float height=branded ? .91f : .72f+.06f*((seed>>3)%4);
    // Keep the shuttered stalls legible in the shade without lighting the
    // entire cabinet. The brighter tubes belong to the open shops.
    const Mat ink=closed ? lit(0xf3e3c5,2.75f) :
                  paper ? shadow : lit(branded?markColor(zone):tube,branded?4.8f:5.4f);
    const Mat face=paper ? signPaper(tube) :
                   Mat{tint(paint,.68f),.57f,.08f,closed?.12f:.32f,Surface::Paint};
    // The folded rim catches daylight above the inset enamel or paper face.
    const Mat rim=zone==Zone::Crown || (seed&32) ? brass : nickel;
    g.box({1.13f,0,0},{.10f,width,height},shadow);
    front(g,1.19f,0,0,width-.10f,height-.10f,face);
    const float w=width*.5f, top=height*.5f;
    for (float side : {-1.f,1.f}) {
        const float y=side*w,z=side*top;
        g.quad({1.18f,-side*w,z},{1.206f,side*(.03f-w),z-side*.03f},
               {1.206f,side*(w-.03f),z-side*.03f},{1.18f,side*w,z},rim);
        g.quad({1.18f,y,-z},{1.18f,y,z},{1.206f,y-side*.03f,z-side*.03f},
               {1.206f,y-side*.03f,-z+side*.03f},rim);
    }
    if (branded) mark(g,{1.21f,width*.5f-.53f,0},.72f,zone,ink);
    const float x=paper ? 1.196f : 1.21f;
    const float span=signText(g,{x,-inset*.5f,0},name,width-inset-.48f,height*.87f,ink);
    // Use the spare space on short market names for a pair of painted rules.
    if (zone==Zone::Lantern && !closed && width-span>1.3f) {
        const float run=(width-span)*.5f-.36f;
        for (float side : {-1.f,1.f})
            front(g,x,side*(w-.18f-run*.5f),0,run,.045f,paper ? shadow : lit(tube,2.2f));
    } else if (!closed && !paper && (seed&2)) {
        for (float side : {-1.f,1.f})
            front(g,1.20f,side*(width*.5f-.13f),0,.039f,height-.23f,lit(tube,3.2f));
    } else {
        for (float side : {-1.f,1.f})
            for (float z : {-.5f,.5f})
                front(g,1.20f,side*(width*.5f-.09f),z*(height-.16f),.034f,.034f,nickel);
    }
}

std::string_view bladeCopy(Zone zone,int room) {
    switch (room) {
    case 0: return zone==Zone::Crown ? "BANK" : "FARE";
    case 1: return zone==Zone::WestQuay ? "PARK" : "DATA";
    case 2: return "BOOKS";
    case 3: return zone==Zone::WestQuay ? "PASS" : "DESK";
    case 4:
        if (zone==Zone::Crown) return "BAR";
        if (zone==Zone::Northline) return "RAIL";
        return zone==Zone::Highbank ? "BEDS" : "OPEN";
    case 6: return zone==Zone::Lantern ? "DINE" : "CAFE";
    case 7: return zone==Zone::Helix ? "READ" : "TEA";
    case 8: return zone==Zone::Lantern ? "SOUP" : "CAFE";
    case 9: return "SHOP";
    case 10: return "FISH";
    case 11: return "SEW";
    case 12: return "LAB";
    case 14: return "FIX";
    case 15: return zone==Zone::Highbank ? "WASH" : "BAGS";
    default: return "OPEN";
    }
}

void blade(Geo g,Zone zone,RGB tube,bool branded,RGB paint,int room,bool paper) {
    // The two faces have their own reading direction, including the chipped corner.
    const float w=branded ? .84f : paper ? 1.09f : 1.23f;
    const float h=branded ? 1.13f : paper ? .71f : .88f;
    // Clear the canopy lip on the broad office pavements. Keep the street
    // edge farther from lamp posts on the narrower market sidewalks.
    const float reach=zone==Zone::Crown || zone==Zone::Helix ? 1.42f : 1.12f;
    const float x=reach+w*.5f;
    const float z=branded ? 3.24f : paper ? 3.45f : 3.19f;
    g.box({x,0,z},{w,.105f,h},anodized);
    for (float side : {-1.f,1.f}) {
        Geo face=g.local({x,side*.061f,z},side*Pi*.5f);
        front(face,0,0,0,w-.064f,h-.064f,paper ? signPaper(tube) : lit(tint(paint,.68f),.32f));
        if (branded) mark(face,{.012f,0,0},.63f,zone,lit(markColor(zone),5.f));
        else {
            const auto copy=bladeCopy(zone,room);
            signText(face,{.012f,0,paper ? 0.f : .044f},copy,w-.15f,.58f,paper ? shadow : lit(tube,5.4f));
            if (!paper) front(face,.012f,0,-.275f,w-.25f,.031f,lit(ivory,3.6f));
        }
    }
    front(g,reach+w+.01f,0,z,.065f,h-.09f,lit(tube,paper ? 1.4f : 5.6f));
    for (float end : {-.34f,.34f})
        g.box({(.53f+reach)*.5f,0,z+h*end},{reach-.53f,.05f,.06f},nickel);
}

void entrance(Geo g,Zone zone,bool branded,RGB light,bool closed,RGB tube,int room,Mat frame) {
    // Set the doors 900 mm behind the outer frame. Return the glazing into the reveal.
    front(g,.18f,0,1.56f,2.42f,2.56f,anodized);
    shopBlock(g,1.335f,0,-.52f,1.29f,2.39f,.68f,stone);
    shopBlock(g,1.015f,0,.16f,.97f,2.39f,.15f,stone);
    const Mat trim=zone==Zone::Crown ? brass : nickel;
    g.quad({.32f,-.91f,.314f},{.94f,-.91f,.314f},{.94f,.91f,.314f},{.32f,.91f,.314f},rubber());
    for (int i=0;i<7;++i) {
        const float x=.35f+i*.09f;
        g.quad({x,-.88f,.318f},{x+.018f,-.88f,.318f},{x+.018f,.88f,.318f},{x,.88f,.318f},anodized);
    }
    if (!closed) g.interior({.19f,0,1.46f},read,adjoiningRoom(room),2.18f,2.18f,1.92f);
    stile(g,.19f,.243f,0,.063f,.31f,2.55f,anodized);
    front(g,.249f,0,1.46f,.013f,2.18f,trim);
    for (float x : {1.29f,.97f}) {
        float z=x>1 ? .163f : .313f;
        g.quad({x,-1.18f,z},{x+.035f,-1.18f,z},{x+.035f,1.18f,z},{x,1.18f,z},nickel);
    }
    for (float side : {-1.f,1.f}) {
        stile(g,.18f,1.08f,side*1.26f,.16f,-.05f,2.85f,frame);
        front(g,1.09f,side*1.205f,1.56f,.028f,2.55f,trim);
        stile(g,.18f,.29f,side*1.13f,.084f,.31f,2.80f,trim);
        front(g,1.09f,side*1.26f,.22f,.16f,.47f,anodized);
        Geo reveal=g.local({.63f,side*1.18f,0},-side*Pi*.5f);
        front(reveal,.005f,0,1.53f,.80f,2.18f,glass(mixColor(0x344251,light,.14f)));
        front(reveal,.012f,0,1.32f,.80f,.032f,trim);
        front(reveal,.012f,0,2.49f,.8f,.18f,lit(light,.33f));
        if (closed) front(g,.19f,side*.56f,1.46f,1.055f,2.18f,glass());
        front(g,.20f,side*.56f,2.46f,1.055f,.18f,glass(0x42505c));
        front(g,.205f,side*.56f,.49f,1.055f,.24f,trim);
        front(g,.205f,side*.56f,1.32f,1.055f,.032f,trim);
        g.box({.25f,side*.115f,1.30f},{.038f,.036f,.64f},trim);
        // Both ends of the pull mounts are buried in the leaf and handle.
        for (float z : {1.02f,1.58f})
            g.tube({.18f,side*.115f,z},{.25f,side*.115f,z},.018f,anodized,4,false);
        if (zone==Zone::Lantern) {
            front(g,1.10f,side*1.26f,1.84f,.16f,.12f,tidePaint);
            front(reveal,.014f,0,1.84f,.90f,.12f,tidePaint);
        }
    }
    Geo latch=g.local({.91f,-1.172f,0},Pi*.5f);
    latch.box({.016f,0,1.24f},{.045f,.17f,.29f},rubber());
    front(latch,.045f,0,1.29f,.119f,.09f,lit(0x86dfce,.85f));
    front(latch,.045f,0,1.17f,.092f,.018f,trim);
    transom(g,.18f,.29f,2.176f,2.58f,anodized);
    front(g,.19f,0,2.68f,2.176f,.12f,lit(light,closed?.52f:3.f));
    if (!closed && zone==Zone::Lantern && (room==6 || room==8)) {
        // Mount the menu on the return, clear of the door and card reader.
        Geo menu=g.local({.68f,1.16f,1.57f},-Pi*.5f);
        front(menu,0,0,0,.52f,.35f,lit(ivory,.95f));
        front(menu,.006f,0,.12f,.48f,.033f,finish(zone));
        lettering(menu,{.008f,0,.035f},room==8 ? "Fish broth" : "Coffee",.073f,shadow);
        lettering(menu,{.008f,0,-.082f},room==8 ? "$6" : "$4",.112f,shadow);
    }
    if (!closed && (branded || room==9 || room==8)) {
        g.box({.26f,0,2.25f},{.05f,1.31f,.39f},shadow);
        lettering(g,{.292f,0,2.25f},branded ? "WELCOME" : "OPEN",branded?.28f:.36f,lit(tube,4.6f));
    }
    // The soffit meets the canopy and both jambs.
    front(g,1.07f,0,2.825f,2.36f,.05f,steel(0x655e50));
    g.quad({.18f,1.18f,2.80f},{1.07f,1.18f,2.80f},{1.07f,-1.18f,2.80f},{.18f,-1.18f,2.80f},steel(0x655e50));
    g.quad({.63f,.55f,2.79f},{.81f,.55f,2.79f},{.81f,-.55f,2.79f},{.63f,-.55f,2.79f},anodized);
    g.quad({.66f,.52f,2.78f},{.78f,.52f,2.78f},{.78f,-.52f,2.78f},{.66f,-.52f,2.78f},lit(light,closed?.8f:6.f));
    if (!branded) return;
    mark(g,{.20f,.56f,1.81f},.26f,zone,lit(markColor(zone),.78f));
}

void canopy(Geo g,float half,Zone zone,RGB light,RGB tube,bool closed,RGB paint,unsigned seed,int detail) {
    const bool market=zone==Zone::Lantern;
    const bool canvas=(market && seed%4!=0) ||
                      ((zone==Zone::Highbank || zone==Zone::Northline) && seed%3==0);
    const Mat trim=market ? lacquer(paint) : zone==Zone::Crown ? brass : nickel;
    const float w=half-.16f;
    const float reach=canvas ? 1.47f+.055f*((seed>>7)%3) : 1.35f;
    const float hem=2.65f+.047f*((seed>>12)%3);
    const Mat cloth{tint(paint,1.32f),.85f,0,.12f};
    if (detail) {
        const float low=canvas ? hem : 2.85f;
        // The rear sits against the main fascia.
        const Mat skin=canvas ? cloth : trim;
        stile(g,1.06f,reach,0,2*w,low,3.03f,skin);
        g.quad({1.06f,w,low},{reach,w,low},{reach,-w,low},{1.06f,-w,low},anodized);
        g.quad({1.06f,-w,3.03f},{reach,-w,3.03f},{reach,w,3.03f},{1.06f,w,3.03f},skin);
        front(g,reach+.01f,0,canvas ? 2.88f : 2.94f,2*w-.14f,canvas ? .03f : .06f,
              lit(canvas ? ivory : tube,closed ? .3f : canvas ? 1.65f : 5.6f));
        return;
    }
    // Recess both ends so the projecting sign and its anchors clear the fascia.
    front(g,.02f,0,1.15f,2*w,3.40f,shadow);
    if (market) front(g,.032f,0,1.84f,2*w,.12f,tidePaint);
    // The soffit below and the building behind close the sign casing.
    shopBlock(g,1.08f,0,canvas ? 2.93f : 3.03f,1.08f,2*w,canvas ? 1.02f : .92f,steel(paint,.47f));
    front(g,1.087f,0,3.49f,2*w,.92f,{paint,.47f,.44f,.09f,Surface::Metal});
    front(g,1.097f,0,3.92f,2*w,.052f,trim);
    g.box({.68f,0,canvas ? 2.89f : 2.94f},{1.34f,2*w,canvas ? .08f : .18f},anodized);
    // Separate recessed diffusers leave dark ribs between the three-metre bays.
    for (float y=1.5f-half;y<half;y+=3.f) {
        const float span=zone==Zone::Crown ? 1.29f : .98f;
        g.quad({.96f,y+span,2.84f},{1.29f,y+span,2.84f},{1.29f,y-span,2.84f},
               {.96f,y-span,2.84f},lit(light,closed?.14f:2.65f));
    }
    if (canvas) {
        const Mat binding{mixColor(paint,ivory,.74f),.83f,0,.23f};
        const int count=half>3 ? 9 : 7;
        const float pitch=w*2/count;
        for (float side : {-1.f,1.f}) {
            const float y=side*w;
            const V3 top{1.09f,y,3.12f}, bottom{1.09f,y,2.91f}, lip{reach,y,2.91f};
            if (side>0) g.tri(top,lip,bottom,cloth);
            else g.tri(top,bottom,lip,cloth);
        }
        if (!(seed&16))
            g.quad({1.09f,-w,3.12f},{reach,-w,2.91f},{reach,w,2.91f},{1.09f,w,3.12f},cloth);
        for (int i=0;i<count;++i) {
            const float y=(i+.5f)*pitch-w;
            const bool stripe=(seed&16) && i%2;
            const Mat panel=stripe ? binding : cloth;
            const float a=y-pitch*.5f,b=y+pitch*.5f;
            if (seed&16) g.quad({1.09f,a,3.12f},{reach,a,2.91f},{reach,b,2.91f},{1.09f,b,3.12f},panel);
            // A shallow fold in each hanging panel breaks up the silhouette.
            g.quad({reach,a,2.91f},{reach,a,hem},{reach+.024f,y,hem-.035f},{reach,y,2.91f},panel);
            g.quad({reach,y,2.91f},{reach+.024f,y,hem-.035f},{reach,b,hem},{reach,b,2.91f},panel);
        }
        front(g,reach+.016f,0,2.88f,2*w,.024f,lit(ivory,closed?.25f:1.65f));
    } else {
        front(g,1.36f,0,3.005f,2*w,.044f,trim);
        front(g,1.36f,0,2.875f,2*w,.044f,trim);
        front(g,1.355f,0,2.94f,w*2-.10f,.045f,lit(tube,closed?.35f:5.6f));
    }
    for (float side : {-1.f,1.f}) {
        float y=side*(w-.067f);
        g.beam({reach-.04f,y,canvas ? 2.93f : 3.02f},{1.10f,y,3.86f},.035f,.035f,nickel);
        shopBlock(g.local({0,y,3.86f},0,0,Pi),1.117f,0,-.053f,.037f,.104f,.106f,trim);
        float post=side*(half-.08f);
        shopBlock(g,.53f,post,-.55f,.53f,.16f,4.50f,trim);
        if (market) {
            stile(g,.01f,.54f,post,.17f,1.78f,1.90f,tidePaint);
            g.box({.564f,post,2.135f},{.072f,.14f,.19f},nickel);
            front(g,.606f,post,2.13f,.087f,.102f,shadow);
            for (float offset : {-.016f,.016f})
                front(g,.612f,post+offset,2.13f,.009f,.036f,nickel);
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

// A wing can be several bays uphill from the public entrance. Span both
// edges of its footprint so a crest between the jambs clears the hardware.
std::pair<float,float> shopGrade(Geo g,const City& city,float back,float face,float width) {
    const int spans=std::max(2,int(std::ceil(width/.5f)));
    float low=std::numeric_limits<float>::max(),high=-low;
    for (int i=0;i<=spans;++i) {
        const float y=width*(float(i)/spans-.5f);
        for (float x : {back,face}) {
            const V3 p=g.frame.point({x,y,0});
            const float z=city.landHeight(p.xy())-p.z;
            low=std::min(low,z);
            high=std::max(high,z);
            // A corner can reach onto the apron beyond the block footprint.
            if (i==0 || i==spans) high=std::max(high,city.driveHeight(p,city.sample(p))-p.z);
        }
    }
    return {low,high};
}

void rollerDoor(Geo g,float width,Zone zone,bool branded,const City* city=nullptr) {
    const bool freezer=zone==Zone::Kiln;
    const float w=width-.64f;
    const auto [low,crest]=city ? shopGrade(g,*city,.595f,.795f,w) : std::pair{0.f,0.f};
    const float high=std::max(0.f,crest);
    // Extend only the backing and jambs downhill. Keep the lintel and
    // glazing fixed while fitting all fifteen folds above the bottom rail.
    const float drop=crest-low>.001f ? std::max(0.f,-low-.06f) : 0.f;
    g.box({.32f,0,1.38f-drop*.5f},{.54f,width-.54f,2.94f+drop},shadow);
    front(g,.60f,0,1.42f,w,2.76f,Mat{freezer ? 0x42494au : 0x363e43u,.52f,.53f,.08f,Surface::Metal});
    for (int i=1;i<16;++i) {
        const float z=.17f*i+high*((16-i)/15.f);
        // The folded seam casts a narrow shadow below its galvanized edge.
        front(g,.61f,0,z,w,.025f,shadow);
        g.quad({.615f,-w*.5f,z+.012f},{.615f,w*.5f,z+.012f},
               {.60f,w*.5f,z+.038f},{.60f,-w*.5f,z+.038f},steel(0x737b7d,.48f));
    }
    g.box({.695f,0,.11f+high},{.2f,w,.13f},anodized);
    for (float side : {-1.f,1.f}) {
        float y=side*(w*.5f+.06f);
        g.box({.58f,y,1.38f-drop*.5f},{.44f,.13f,2.94f+drop},steel(0x636765));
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
    if (!branded) {
        front(g,.62f,0,.91f,.38f,.16f,anodized);
        front(g,.63f,0,.94f,.24f,.059f,shadow);
        front(g,.64f,0,.90f,.24f,.027f,nickel);
        return;
    }
    front(g,.62f,0,1.28f,2.02f,.78f,finish(zone));
    mark(g,{.635f,.6f,1.28f},.56f,zone,0xe9e8da);
    lettering(g,{.635f,-.33f,1.28f},freezer?"BAY 4":"SHED 6",.218f,0xe9e8da);
}

void coffeeBar(Geo g,bool station) {
    // Station orders go straight out. Sit-down cafes warm china on the boiler.
    shopBlock(g,.94f,-.43f,1.055f,.30f,.82f,.45f,steel(0x593b35));
    g.box({.96f,-.43f,1.45f},{.39f,.86f,.16f},nickel);
    shopBlock(g,1.15f,-.43f,1.055f,.22f,.84f,.05f,anodized);
    front(g,1.16f,-.43f,1.46f,.75f,.095f,shadow);
    for (float y : {-.62f,-.24f}) {
        front(g,1.17f,y,1.46f,.19f,.024f,lit(ivory,2));
        g.box({1.06f,y,1.335f},{.13f,.14f,.07f},brass);
        g.cone({1.05f,y,1.105f},{1.05f,y,1.22f},.053f,.077f,ivory,6,false);
        if (!station) g.cone({.91f,y,1.53f},{.91f,y,1.64f},.077f,.053f,ivory,6);
    }
    g.box({.95f,.53f,1.25f},{.09f,.47f,.39f},anodized);
    front(g,1,.53f,1.25f,.42f,.34f,lit(ivory,1.64f));
    lettering(g,{1.01f,.53f,1.31f},"COFFEE",.1f,shadow);
    lettering(g,{1.01f,.53f,1.18f},"$4",.12f,shadow);
}

void counter(Geo g,Zone zone,bool branded,int room) {
    const Mat wood=zone==Zone::Lantern ? lacquer(0x81342a) :
                   zone==Zone::Crown ? lacquer(0x644430) : steel(0x769c98);
    stile(g,.545f,1.095f,0,2.36f,-.02f,1.f,wood);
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
            front(g,1.11f,0,.9f,1.56f,.16f,lit(0x832c25,.78f));
            lettering(g,{1.12f,0,.90f},tenant(Zone::Lantern),.135f,lit(ivory,1.6f));
            front(g,1.11f,0,.66f,1.56f,.29f,lit(ivory,.84f));
            lettering(g,{1.12f,0,.66f},"Lab supper pickup",.133f,shadow);
            lettering(g,{1.12f,0,.38f},"Return bowls here",.085f,lit(ivory,1.2f));
        }
        return;
    }
    if (zone==Zone::Northline) {
        transom(g,.82f,1.09f,2.21f,2.51f,brass);
        front(g,1.10f,0,2.51f,2.06f,.048f,lit(ivory,3.f));
        return coffeeBar(g,true);
    }
    for (float y : {-.68f,.68f}) {
        if (room==6 && y<0) continue;
        g.tube({1.14f,y,2.60f},{1.14f,y,2.87f},.017f,anodized,4,false);
        g.cone({1.14f,y,2.21f},{1.14f,y,2.61f},.148f,.119f,lit(ivory,2.85f),8);
        for (float z : {2.20f,2.61f})
            g.tube({1.14f,y,z},{1.14f,y,z+.024f},.126f,wood,8,false);
    }
    if (zone==Zone::Crown || zone==Zone::Highbank) return coffeeBar(g,false);
    for (float y : {-.42f,-.09f})
        g.cone({.96f,y,1.054f},{.96f,y,1.17f},.065f,.13f,0xe7d6ae,8);
    if (room==8) {
        g.box({.87f,.64f,1.19f},{.16f,.16f,.28f},wood);
        for (int i=-2;i<=2;++i)
            g.tube({.87f,.64f+i*.025f,1.33f},{.88f,.64f+i*.041f,1.48f+.012f*i},.009f,brass,4,false);
    } else {
        for (int i=0;i<3;++i) {
            g.box({.87f,.53f,1.13f+.15f*i},{.33f,.49f,.15f},lit(0xd3a670,.44f),.042f*i);
            front(g,1.05f+.012f*i,.53f,1.13f+.15f*i,.094f,.15f,ivory);
        }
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
    front(g,1.11f,0,1.53f,1.34f,.17f,lit(0xdecde8,.78f));
    lettering(g,{1.12f,0,1.53f},"Collect with shift card",.083f,shadow);
    lettering(g,{1.11f,-.86f,.96f},"Damp gear here",.044f,shadow);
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

// Merchandise stands behind the sash. Vary both the grouping and the depth
// so the spines and labels overlap differently on each approach.
void shelfStock(Geo g,float z,float span,int room,unsigned seed,float depth=.23f) {
    const bool books=room==2 || room==4;
    const int count=books ? 5 : 3;
    const float pitch=span/count;
    Rng rng{seed};
    for (int i=0;i<count;++i) {
        float y=(i+.5f)*pitch-span*.5f;
        float x=.074f+depth*(books ? rng.range(1.32f,1.49f) : rng.range(1.18f,1.84f));
        float h=rng.range(.20f,books ? .32f : .36f);
        float w=pitch*(books ? .95f : .85f);
        RGB dye=(i+seed)%3==0 ? 0xb67346 : books ? 0x486069 : (seed&1) ? 0x973d30 : 0x47737c;
        if (room==7 && depth>.15f) {
            // Lacquer tea tins with slip lids, kept clear of the sash.
            const float r=std::min(.094f,w*.45f);
            const V3 base{x-depth*.5f,y,z};
            g.tube(base,base+Up*(h-.025f),r,lit(dye,.47f),8,false);
            g.tube(base+Up*(h-.025f),base+Up*h,r+.004f,brass,8);
            front(g,base.x+r+.003f,y,z+h*.50f,r*.85f,h*.54f,lit(ivory,.71f));
            continue;
        }
        shopBlock(g,x,y,z,depth,w,h,lit(dye,.56f));
        front(g,x+.007f,y,z+h*.66f,w*.76f,books ? .035f : .083f,lit(ivory,.74f));
    }
}

// Stack the wrapped tea boxes or folios below the open shelf. The stock
// above sits farther back, clear of the two cabinet standards.
void displayRack(Geo g,float base,int room,unsigned seed) {
    const bool tea=room==7;
    const Mat edging=tea ? brass : anodized;
    for (float side : {-1.f,1.f})
        shopBlock(g,.52f,side*.45f,base,.41f,.04f,.825f,edging);
    transom(g,.11f,.515f,.86f,base+.355f,edging);
    transom(g,.11f,.52f,.86f,base+.79f,edging);
    shelfStock(g.local({0,-.058f,0}),base+.39f,tea ? .70f : .45f,room,seed);
    const float rise=tea ? .134f : .082f;
    for (int i=0;i<(tea ? 2 : 3);++i) {
        const float x=.492f-.019f*i,z=base+rise*i;
        const float y=(seed&1 ? .13f : -.13f)+.012f*i;
        shopBlock(g,x,y,z,.315f,.48f,rise,i%2 ? anodized : lit(0x763e32,.47f));
        front(g,x+.006f,y,z+rise*.5f,tea ? .082f : .45f,tea ? rise : .045f,lit(ivory,.61f));
    }
}

void displayStock(Geo g,int room,RGB light,unsigned seed) {
    if (room==10 || room==14) {
        // Return bins with Rimehook's chipped corner and recessed grips.
        const bool catchBin=room==10;
        for (int i=0;i<3;++i) {
            const float y=i ? -.51f : .51f;
            const float z=i==2 ? 1.26f : .95f;
            const float x=i==2 ? .57f : .61f;
            stile(g,x-.24f,x+.24f,y,.87f,z-.15f,z+.12f,lit(catchBin ? 0x547e85 : 0x915f34,.42f));
            shopBlock(g,x+.26f,y,z+.119f,.52f,.91f,.043f,nickel);
            front(g,x+.25f,y+.19f,z+.05f,.21f,.053f,shadow);
            if (catchBin) mark(g,{x+.25f,y-.24f,z},.19f,Zone::Kiln,lit(0xe3ded1,.7f));
        }
    } else if (room==9) {
        for (int row=0;row<2;++row) {
            const float z=.82f+row*.5f;
            if (row) {
                transom(g,.23f,.77f,2.32f,z-.015f,anodized);
                // The concealed task strip lights the row below the shelf.
                g.quad({.58f,.98f,z-.056f},{.71f,.98f,z-.056f},
                       {.71f,-.98f,z-.056f},{.58f,-.98f,z-.056f},lit(light,2.25f));
            } else {
                shopBlock(g,.77f,0,.80f,.54f,2.32f,.04f,anodized);
            }
            for (int i=0;i<7;++i) {
                const float y=(i-3)*.28f;
                if (i==int((seed+row*3)%7)) continue;
                const float h=i%3==1 ? .22f : .32f;
                const float x=.56f+.035f*((seed+i)%3);
                shopBlock(g,x,y,z+.02f,.18f,.23f,h,lit(i<3 ? 0x99584a : 0x466773,.5f));
                front(g,x+.01f,y,z+.12f,.18f,.09f,lit(ivory,.76f));
            }
        }
    } else if (room==11 || room==15) {
        // A rail of hanging garment bags with folded paper collection slips.
        transom(g,.525f,.595f,2.32f,2.22f,nickel);
        for (int i=0;i<4;++i) {
            const float y=i*.43f-.80f;
            const float low=i%2 ? .98f : 1.16f;
            Geo bag=g.local({.56f,y,0},(i==3 ? .67f : .38f));
            const Mat cloth=lit(i==1 ? 0xb8a291 : i==3 ? 0x895463 : 0x4b5162,.42f);
            front(bag,0,0,2.13f,.023f,.16f,brass);
            bag.box({0,0,(low+1.91f)*.5f},{.09f,.4f,1.91f-low},cloth);
            bag.quad({.045f,-.2f,1.91f},{.045f,.2f,1.91f},{0,.045f,2.07f},{0,-.045f,2.07f},cloth);
            bag.quad({-.045f,.20f,1.91f},{-.045f,-.20f,1.91f},{0,-.045f,2.07f},{0,.045f,2.07f},cloth);
            front(bag,.052f,0,1.76f,.12f,.17f,lit(ivory,.89f));
            front(bag,.06f,0,1.79f,.09f,.025f,shadow);
        }
    } else if (room==1 || room==12 || room==3 || room==0) {
        stile(g,.42f,.64f,-.27f,.075f,.80f,1.08f,anodized);
        g.box({.6f,-.27f,1.31f},{.093f,.84f,.55f},rubber());
        front(g,.653f,-.27f,1.31f,.78f,.48f,lit(0x194556,.81f));
        for (int i=0;i<8;++i) {
            const float h=.08f+.036f*((i*3)%7);
            front(g,.662f,.02f-i*.08f,1.15f+h*.5f,.046f,h,lit(i==4?0xff9968:0x76cecf,1.46f));
        }
        shopBlock(g,.725f,.65f,.8f,.39f,.54f,.60f,anodized);
        for (int i=0;i<3;++i) {
            const float z=.90f+i*.20f;
            if (i) front(g,.731f,.65f,z-.10f,.54f,.013f,shadow);
            front(g,.735f,.65f,z,.36f,.057f,shadow);
            front(g,.742f,.46f,z,.028f,.034f,lit(light,1.55f));
        }
    } else if (room==6 || room==8) {
        // The bakery and supper counters pack orders in different sizes.
        const float width=room==6 ? .46f : .61f;
        for (int i=0;i<3;++i) {
            const float x=.67f-.025f*i,z=.80f+.156f*i;
            g.box({x-.18f,.47f,z+.078f},{.36f,width,.156f},lit(0xc58550,.56f));
            front(g,x+.007f,.47f,z+.078f,.085f,.156f,ivory);
            front(g,x+.012f,.47f,z+.121f,width,.012f,shadow);
        }
        for (float y : {-.64f,-.27f}) {
            g.cone({.52f,y,.8f},{.52f,y,.99f},.085f,.135f,lit(ivory,.62f),7);
            g.tube({.52f,y,.97f},{.52f,y,.992f},.14f,lacquer(0x862d24),7,false);
        }
    } else {
        stile(g,.51f,.57f,.52f,.06f,.80f,1.16f,brass);
        g.cone({.54f,.52f,1.15f},{.54f,.52f,1.44f},.24f,.145f,lit(light,2.28f),8);
        if (room==2 || room==7) {
            displayRack(g.local({.14f,-.36f,0}),.8f,room,seed);
            return;
        }
        for (int i=0;i<4;++i) {
            Geo book=g.local({.54f,-.39f,.845f+.085f*i},i%2 ? -.14f : .03f);
            book.box({0,0,0},{.32f,.49f,.084f},i%2 ? Mat{0x783930} : anodized);
            front(book,.164f,0,0,.47f,.051f,lit(0xd5bd98,.51f));
        }
    }
}

// Fold the outer casing back into the display. The bevel and the inset
// pane catch different parts of the street as the driver passes the shop.
void windowFrame(Geo g,Zone zone,Mat frame,Mat rails) {
    for (float side : {-1.f,1.f}) {
        Geo jamb=g.local({.52f,side*1.16f,0},-side*Pi*.5f);
        front(jamb,0,0,1.33f,.94f,3.04f,frame);
        front(jamb,.01f,side*.36f,1.69f,.038f,2.18f,rails);
        front(g.local({.55f,side*1.34f,0},side*Pi*.5f),0,0,1.33f,1.f,3.04f,frame);
        const float inner=side*1.16f, edge=side*1.225f;
        const float a=side<0 ? 2.85f : -.19f, b=side<0 ? -.19f : 2.85f;
        g.quad({.99f,inner,a},{1.05f,edge,a},{1.05f,edge,b},{.99f,inner,b},rails);
        front(g,1.05f,side*1.2825f,1.33f,.115f,3.04f,frame);
        if (zone==Zone::Lantern) {
            front(g,1.06f,side*1.2825f,1.84f,.115f,.12f,tidePaint);
            front(jamb,.015f,0,1.84f,.94f,.12f,tidePaint);
            const float low=side<0 ? 1.90f : 1.78f,high=side<0 ? 1.78f : 1.90f;
            g.quad({1.f,inner,low},{1.06f,edge,low},{1.06f,edge,high},{1.f,inner,high},tidePaint);
        }
    }
}

// Four lift-off leaves fold into the stall, away from the adjacent entrance.
// The joint knuckles and waterline follow the folds rather than bridging air.
void marketGate(Geo g,Mat frame) {
    windowFrame(g,Zone::Lantern,frame,nickel);
    const float slope=.32f;
    const float width=.58f/std::cos(slope);
    const float fold=.12f+width*std::sin(slope);
    for (float side : {-1.f,1.f}) {
        for (float end : {0.f,1.16f}) {
            const float hand=end==0 ? side : -side;
            Geo leaf=g.local({.12f,side*end,0},-hand*slope);
            const float y=hand*width*.5f;
            front(leaf,0,y,1.34f,width,2.86f,steel(0x596d72,.56f));
            front(leaf,.008f,y,1.34f,width-.086f,2.64f,frame);
            front(leaf,.014f,y,1.84f,width,.12f,tidePaint);
            for (float z : {.37f,2.34f})
                front(leaf,.014f,y,z,width,.052f,nickel);
        }
        front(g,fold+.01f,side*.58f,1.84f,.035f,.12f,tidePaint);
        for (float z : {.37f,2.34f})
            stile(g,fold-.01f,fold+.042f,side*.58f,.062f,z-.10f,z+.10f,nickel);
        front(g,.148f,side*.11f,1.18f,.147f,.052f,shadow);
    }
    stile(g,.117f,.164f,0,.047f,.03f,2.77f,nickel);
    front(g,.17f,0,1.84f,.047f,.12f,tidePaint);
}

void iceCounter(Geo g,bool raised=false) {
    // Keep the under-counter rack open. Three bins leave one empty slot.
    const float lift=raised ? .055f : 0;
    for (float z : {.14f+lift,.51f,.88f}) transom(g,.13f,1.02f,2.32f,z,nickel);
    for (float y : {-1.10f,0.f,1.10f}) stile(g,.15f,1.f,y,.061f,raised ? .15f : -.09f,.85f,anodized);
    for (int i=0;i<3;++i) {
        const float y=i==1 ? -.55f : .55f;
        const float z=i==2 ? .545f : .175f;
        const float x=.97f-.073f*i;
        const float inset=i==2 ? 0.f : lift;
        shopBlock(g,x,y,z+inset,.58f,.92f,.28f-inset,lit(0x596d72,.58f));
        front(g,x+.007f,y,z+.25f,.96f,.044f,nickel);
        front(g,x+.007f,y+.11f,z+.16f,.26f,.058f,shadow);
        mark(g,{x+.008f,y-.26f,z+.14f},.19f,Zone::Kiln,lit(0xfff5df,.91f));
    }
    shopBlock(g,1.10f,0,.915f,.97f,2.31f,.16f,steel(0x94a3a1));
    // The sloping beds face the street. Leave the end tray drained.
    shopBlock(g,.31f,0,1.075f,.10f,2.26f,.243f,nickel);
    for (int i=-1;i<=1;++i) {
        Geo tray=g.local({.99f,.73f*i,1.075f},0,-.32f);
        shopBlock(tray,0,0,0,.79f,.69f,.052f,anodized);
        if (i==1) continue;
        shopBlock(tray,-.04f,0,.052f,.70f,.62f,.06f,lit(0xcbe5ed,.92f));
        for (float y : {-.14f,.14f}) {
            Geo fish=tray.local({-.38f,y,.113f},y-.18f*i);
            const V3 head{.26f,0,0},tail{-.18f,0,0},ridge{.085f,0,.086f};
            fish.tri(head,ridge,{.05f,-.084f,0},nickel);
            fish.tri(head,{.05f,.084f,0},ridge,nickel);
            fish.tri(tail,{.05f,-.084f,0},ridge,anodized);
            fish.tri(tail,ridge,{.05f,.084f,0},anodized);
            fish.tri(tail,{-.29f,.069f,.016f},{-.29f,-.069f,.016f},nickel);
        }
    }
    front(g,1.11f,0,1.f,2.25f,.032f,lit(0xcbe5ed,2.1f));
}

float displayRail(int room) {
    return room==11 || room==15 ? .67f : -.77f;
}

// A recessed wash light behind the head rail. Only the underside of the
// diffuser is visible at driving height, with a dark reveal around the lens.
void caseLight(Geo g,float z,RGB light,float run) {
    const Mat lining{mixColor(0x554f47,light,.32f),.62f,.08f,.47f};
    g.quad({.06f,1.16f,z},{.83f,1.16f,z},{.83f,-1.16f,z},{.06f,-1.16f,z},lining);
    const float w=run*.5f;
    g.quad({.45f,w+.04f,z-.008f},{.665f,w+.04f,z-.008f},
           {.665f,-w-.04f,z-.008f},{.45f,-w-.04f,z-.008f},shadow);
    g.quad({.48f,w,z-.059f},{.635f,w,z-.008f},{.635f,-w,z-.008f},{.48f,-w,z-.059f},lit(light,3.8f));
    for (float side : {-1.f,1.f}) {
        const float y=side*w;
        const V3 seam{.48f,y,z-.008f},lip{.48f,y,z-.059f},nose{.635f,y,z-.008f};
        if (side>0) g.tri(seam,nose,lip,anodized);
        else g.tri(seam,lip,nose,anodized);
    }
}

// The marine sets at Lantern's repair shop are on the bench for tuning.
// Leave the covers off the parts tray beside the receiver.
void radioBench(Geo g,unsigned seed) {
    Geo set=g.local({.55f,-.19f,.8f},seed&1 ? .12f : -.09f);
    shopBlock(set,.155f,0,0,.31f,.84f,.39f,lit(0x786c53,.38f));
    front(set,.163f,0,.195f,.795f,.342f,shadow);
    for (int i=0;i<6;++i)
        front(set,.17f,-.20f,.065f+i*.051f,.31f,.022f,anodized);
    front(set,.17f,.175f,.265f,.34f,.105f,lit(0xffba6b,1.84f));
    front(set,.176f,.135f,.265f,.013f,.10f,shadow);
    for (float y : {.071f,.272f}) {
        set.tube({.16f,y,.12f},{.21f,y,.12f},.054f,nickel,8);
        front(set,.216f,y,.145f,.012f,.04f,shadow);
    }
    for (float y : {-.19f,.19f})
        stile(set,-.032f,.032f,y,.032f,.39f,.49f,anodized);
    set.box({0,0,.511f},{.064f,.412f,.042f},rubber());
    shopBlock(g,.76f,.63f,.80f,.44f,.58f,.12f,steel(0x67727a));
    front(g,.77f,.63f,.86f,.18f,.055f,ivory);
    g.quad({.35f,.37f,.925f},{.73f,.37f,.925f},{.73f,.89f,.925f},{.35f,.89f,.925f},shadow);
    for (float y : {.48f,.75f})
        g.tube({.56f,y,.925f},{.56f,y,1.03f},.084f,brass,8);
}

void showWindow(Geo g,Zone zone,int room,RGB light,Mat trim,Mat frame,unsigned seed) {
    const bool paneled=room==11 || room==15 || room==2 || room==7;
    // The plinth meets the jambs and is capped by the display deck.
    stile(g,.99f,1.02f,0,2.32f,-.11f,.728f,paneled ? frame : stone);
    front(g,1.03f,0,.065f,2.32f,.17f,anodized);
    if (paneled) {
        front(g,1.03f,0,.402f,2.13f,.395f,shadow);
        front(g,1.04f,0,.402f,2.075f,.35f,frame);
    } else {
        for (float y : {-.42f,.42f})
            front(g,1.03f,y,.41f,.015f,.52f,shadow);
    }
    const Mat deck{mixColor(0x71665a,light,.26f),.55f,.12f,.31f};
    g.quad({.06f,-1.16f,.80f},{1.04f,-1.16f,.80f},{1.04f,1.16f,.80f},{.06f,1.16f,.80f},deck);
    // Fold the cap over the plinth, leaving a shaded drip under the nose.
    g.quad({1.09f,-1.16f,.78f},{1.09f,1.16f,.78f},{1.04f,1.16f,.80f},{1.04f,-1.16f,.80f},trim);
    front(g,1.09f,0,.754f,2.32f,.052f,trim);
    for (float y : {-1.16f,1.16f}) {
        const V3 heel{.99f,y,.728f},nose{1.09f,y,.728f},lip{1.09f,y,.78f},cap{1.04f,y,.80f},end{.99f,y,.80f};
        if (y>0) {
            g.quad(heel,end,cap,nose,trim);
            g.tri(nose,cap,lip,trim);
        } else {
            g.quad(heel,nose,cap,end,trim);
            g.tri(nose,lip,cap,trim);
        }
    }
    g.quad({1.02f,1.16f,.728f},{1.09f,1.16f,.728f},{1.09f,-1.16f,.728f},{1.02f,-1.16f,.728f},shadow);
    front(g,1.03f,0,.696f,2.32f,.064f,shadow);
    front(g,1.04f,0,.715f,2.23f,.018f,lit(light,1.65f));
    if (zone==Zone::Lantern && room==14) radioBench(g,seed);
    else displayStock(g,room,light,seed);
    const float rail=displayRail(room);
    for (float y : {rail,-rail}) {
        stile(g,.91f,1.005f,y,.046f,.80f,2.85f,trim);
        front(g,1.015f,y,1.77f,.014f,1.93f,shadow);
        if (!paneled) break;
    }
    // Only the narrow fanlight is reflective. Opaque glass across the
    // whole bay would hide the interior and all of the foreground stock.
    front(g,.97f,0,2.59f,2.31f,.33f,glass(mixColor(0x365469,light,.21f)));
    transom(g,.83f,1.025f,2.32f,2.39f,trim);
    caseLight(g,2.355f,light,paneled ? 1.16f : 1.86f);
    front(g,1.033f,0,2.39f,2.30f,.018f,shadow);
    front(g,.99f,0,2.80f,2.32f,.10f,frame);
}

// The night clerk's rail is visible above the ticket slot. The unstaffed
// baggage hatch next door has a roller pulled down to the parcel shelf.
void stationCounter(Geo g,bool laundry) {
    if (laundry) {
        displayStock(g.local({0,0,.10f}),15,ivory,0);
        front(g,.86f,.76f,1.56f,.47f,.61f,anodized);
        front(g,.87f,.76f,1.64f,.41f,.35f,lit(ivory,1.22f));
        lettering(g,{.88f,.76f,1.70f},"NIGHT",.112f,shadow);
        lettering(g,{.88f,.76f,1.57f},"SHIFT",.112f,shadow);
        front(g,.87f,.76f,1.36f,.31f,.042f,shadow);
        front(g,.88f,.76f,1.29f,.18f,.14f,lit(ivory,.79f));
        stile(g,.805f,.845f,.76f,.07f,1.04f,1.38f,nickel);
    } else {
        stile(g,.54f,.65f,0,2.31f,1.66f,2.76f,steel(0x425887,.56f));
        for (int i=1;i<7;++i) front(g,.66f,0,1.66f+i*.15f,2.31f,.023f,anodized);
        transom(g,.54f,.69f,2.31f,1.66f,nickel);
        shopBlock(g,.57f,.54f,1.04f,.38f,.73f,.37f,lit(0xb58a62,.71f));
        front(g,.58f,.54f,1.225f,.112f,.37f,ivory);
        front(g,.59f,.33f,1.31f,.20f,.13f,ivory);
    }
    shopBlock(g,.82f,0,-.19f,.70f,2.31f,1.13f,steel(0x31415b));
    shopBlock(g,1.06f,0,.94f,.96f,2.32f,.10f,nickel);
    front(g,.83f,0,.68f,1.62f,.27f,lit(ivory,1.24f));
    lettering(g,{.84f,0,.68f},laundry ? "PAPER TICKETS" : "PARCELS",.174f,shadow);
}

void windowBay(Geo g,Zone zone,RGB light,bool branded,bool campaign,int room,Mat frame,unsigned choice,unsigned seed) {
    const bool food=room==8 || room==6;
    const Mat rails=zone==Zone::Crown ? brass : nickel;
    g.interior({.07f,0,1.53f},read,room,2.43f,2.62f,2.93f);
    windowFrame(g,zone,frame,rails);
    const bool station=zone==Zone::Northline && (branded || choice==3);
    const bool fish=zone==Zone::Lantern && choice==0;
    const bool collection=room==15 && (branded || zone==Zone::Northline);
    if (!food && !collection && !campaign && !branded && room!=13 && !fish && !station)
        return showWindow(g,zone,room,light,rails,frame,seed);
    caseLight(g,2.80f,light,food ? 1.04f : 1.74f);
    front(g,.83f,0,2.825f,2.32f,.05f,frame);
    if (fish) return iceCounter(g);
    if (station) return stationCounter(g,branded);
    transom(g,.675f,.965f,2.32f,2.38f,rails);
    if (food) {
        counter(g,zone,branded,room);
    } else if (collection) {
        lockers(g,zone,branded);
    } else {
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
        const bool campus=zone==Zone::Helix;
        const float y=campus ? -.55f : 0.f;
        const float top=campus ? 2.175f : zone==Zone::Crown ? 1.96f : 2.23f;
        for (float side : {-1.f,1.f})
            g.tube({.74f,y+side*.23f,top},{.74f,y+side*.23f,2.38f},.012f,nickel,4,false);
        poster(g,zone);
    }
}

// The renderer uses opaque glass. Leave the opening clear and build from the
// back wall out, so the counter, stock and window bars move past one another.
void shelves(Geo g,RGB light,RGB tube,unsigned seed) {
    Rng stock{seed};
    for (float side : {-1.f,1.f}) {
        Geo end=g.local({.40f,side*1.08f,0},side*Pi*.5f);
        front(end,0,0,1.36f,.56f,1.92f,anodized);
        front(g,.69f,side*1.08f,1.36f,.048f,1.92f,nickel);
    }
    for (int row=0;row<3;++row) {
        float z=.65f+row*.53f;
        transom(g,.12f,.68f,2.16f,z,anodized);
        front(g,.69f,0,z,2.11f,.025f,lit(light,1.84f));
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
            Mat label=lit((j/3+row)%2 ? mixColor(tube,ivory,.28f) : ivory,.91f);
            const Mat stockFinish=lit(row==0?0x913a27:0x293945,.37f);
            shopBlock(g,x,y,z+.035f,.15f,w,h,stockFinish);
            if (bottles) {
                const float neck=z+h+.035f;
                shopBlock(g,x-.04f,y,neck,.07f,.07f,.091f,stockFinish);
                front(g,x-.035f,y,neck+.083f,.074f,.026f,brass);
            }
            front(g,x+.006f,y,z+.17f,w*.96f,.10f,label);
        }
    }
    for (float y : {-.75f,.56f}) {
        front(g,.71f,y,1.12f,.29f,.13f,lit(ivory,1.8f));
        lettering(g,{.725f,y,1.12f},y<0?"$3":"$2",.11f,shadow);
    }
}

void kiosk(Geo g,RGB tube) {
    // Count three-metre window bays, including when two leases put their
    // machines right next to each other at the ends of their shopfronts.
    const bool alongX=std::abs(g.frame.y.x)>.5f;
    const V3 center=g.frame.origin;
    const int row=int(std::round((alongX ? center.y : center.x)/64));
    const int facing=2*int(alongX)+int((alongX ? g.frame.x.y : g.frame.x.x)>0);
    const int slot=int(std::floor((alongX ? center.x : center.y)/3));
    const int campaign=campaignAt(mixBits(cellKey(row,facing)),slot);
    g.box({.46f,0,1.11f},{.71f,1.96f,2.22f},anodized);
    g.poster({.83f,.44f,1.15f},read,campaign,.92f,1.84f,1.68f);
    front(g,.83f,-.46f,1.53f,.74f,.86f,shadow);
    front(g,.84f,-.46f,1.65f,.65f,.49f,lit(tube,1.24f));
    lettering(g,{.85f,-.46f,1.70f},"TAP",.19f,shadow);
    front(g,.85f,-.46f,1.53f,.38f,.025f,shadow);
    for (float y : {-.65f,-.46f,-.27f})
        front(g,.84f,y,1.25f,.13f,.084f,lit(ivory,1.16f));
    g.box({.89f,-.46f,1.03f},{.18f,.82f,.068f},nickel);
    front(g,.83f,-.46f,.67f,.69f,.26f,rubber());
    front(g,.84f,-.46f,.76f,.56f,.025f,lit(tube,2.1f));
    for (int i=0;i<4;++i)
        front(g,.83f,-.46f,.22f+.052f*i,.58f,.028f,shadow);
}

void displayCase(Geo g,Zone zone,RGB light,RGB tube,unsigned seed,bool machine,int room,Mat frame) {
    g.interior({.08f,0,1.42f},read,room,2.38f,2.83f,2.53f);
    const Mat rails=zone==Zone::Crown ? brass : nickel;
    windowFrame(g,zone,frame,rails);
    if (!machine && room!=9) {
        showWindow(g,zone,room,light,rails,frame,seed);
        return;
    }
    if (machine) {
        kiosk(g,tube);
    } else {
        shopBlock(g,1.02f,0,-.26f,.98f,2.31f,.86f,stone);
        shelves(g,light,tube,seed);
        stile(g,.857f,.943f,0,.047f,.6f,2.375f,nickel);
    }
    g.box({.51f,0,2.59f},{.96f,2.34f,.43f},anodized);
    front(g,1,0,2.59f,2.21f,.34f,lit(tube,1.46f));
    lettering(g,{1.015f,0,2.59f},machine?"SELF SERVICE":"COLD DRINKS",.263f,shadow);
}

// Shop wings use only the visible faces of their soffit, reveals and plinth.
void reveal(Geo g,float w,float depth,RGB light,unsigned seed) {
    const float half=w*.5f;
    for (float side : {-1.f,1.f}) {
        Geo end=g.local({depth*.5f,side*half,0},-side*Pi*.5f);
        front(end,0,0,1.68f,depth,2.56f,Mat{mixColor(0x594f47,light,.24f),.57f,.22f,.29f,Surface::Metal});
        front(g.local({depth*.5f,side*(half+.134f),0},side*Pi*.5f),
              0,0,1.42f,depth,3.10f,anodized);
        front(g,depth,side*(half+.067f),1.42f,.134f,3.10f,anodized);
    }
    front(g,depth,0,-.12f,w,1.04f,stone);
    g.quad({.04f,-half,.40f},{depth,-half,.40f},{depth,half,.40f},{.04f,half,.40f},nickel);
    // Recess the lamp under a folded hood, behind the transom cap.
    transom(g,depth-.125f,depth+.015f,w,2.46f,anodized);
    front(g,depth+.022f,0,2.48f,w,.013f,nickel);
    front(g,depth-.04f,0,2.875f,w,.17f,shadow);
    front(g,depth+.085f,0,2.95f,w,.042f,anodized);
    g.quad({depth-.04f,half,2.929f},{depth+.085f,half,2.929f},
           {depth+.085f,-half,2.929f},{depth-.04f,-half,2.929f},anodized);
    // A sloped lens faces the walk. The timber soffit behind it picks up
    // the lamp color, even when the canopy hides the source from above.
    const Mat lining{mixColor(0x584a3e,light,.27f),.61f,.07f,.32f};
    g.quad({.06f,half,2.79f},{depth-.04f,half,2.79f},
           {depth-.04f,-half,2.79f},{.06f,-half,2.79f},lining);
    const float run=w*(.38f+.12f*((seed>>2)%5));
    const float offset=(w-run)*(seed&1 ? .39f : -.39f);
    const float a=offset-run*.5f,b=offset+run*.5f;
    g.quad({depth-.037f,b,2.843f},{depth+.038f,b,2.90f},
           {depth+.038f,a,2.90f},{depth-.037f,a,2.843f},lit(light,2.9f+.42f*((seed>>10)%5)));
}

// Keep each atlas sample at the same world position across the LOD swap.
void wingRooms(Geo g,float width,int count,int room,unsigned seed,bool detail,float power,bool cabinet,
               Zone zone,unsigned& seen) {
    const float pitch=width/count;
    for (int i=0;i<count;++i) {
        const float y=(i+.5f)*pitch-width*.5f;
        if (i) {
            const int previous=room;
            room=adjoiningRoom(previous);
            if (seen & (1u<<room)) room=nextShop(zone,seed+i,seen,previous).second;
            else seen|=1u<<room;
        }
        const float level=i ? .52f+.12f*((seed>>(i+4))%5) : 1.f;
        g.interior({.06f,y,1.68f},read,room,pitch,2.56f,power*level);
        if (i) {
            const float edge=y-pitch*.5f;
            const bool behindStock=cabinet && std::abs(edge)<1.17f;
            if (detail || behindStock) front(g,behindStock ? .095f : .84f,edge,1.68f,.126f,2.56f,anodized);
            else stile(g,.06f,.84f,edge,.126f,.40f,2.96f,anodized);
        }
    }
}

// Keep the foliage low and offset from the center of the display.
void windowBox(Geo g,float sill,unsigned seed) {
    const Mat clay{seed&1 ? 0x995940u : 0x677267u,.78f,0,0,Surface::Concrete};
    g.box({.23f,0,sill},{.37f,.96f,.065f},anodized);
    g.box({.235f,0,sill+.135f},{.31f,.86f,.205f},clay);
    front(g,.399f,0,sill+.20f,.88f,.044f,steel(0x624736,.52f));
    for (int i=-1;i<=1;++i) {
        const float h=i ? .17f : .23f;
        g.bough({.23f,i*.27f,sill+.215f+h},{.073f*i,-.24f,0},{.048f,0,h},
                Picture::Shrub+int((seed>>(i+4))&1),0xdbe3b9);
    }
}

void lounge(Geo g,float width,int panes,RGB light,RGB tube,bool freight,unsigned seed,int room,Zone zone) {
    const float pitch=width/panes;
    const float sill=freight ? .97f : .59f+.11f*(seed%4);
    const float w=width*.5f;
    front(g,.70f,0,(sill+.4f)*.5f,width,sill-.4f,anodized);
    const Mat trim=zone==Zone::Crown || zone==Zone::Lantern ? brass : nickel;
    g.quad({.70f,w,sill-.034f},{.757f,w,sill-.034f},{.757f,-w,sill-.034f},{.70f,-w,sill-.034f},shadow);
    front(g,.71f,0,sill-.074f,width,.079f,shadow);
    front(g,.72f,0,sill-.049f,width-.18f,.022f,lit(freight ? tube : light,1.52f));
    g.quad({.757f,-w,sill-.034f},{.757f,w,sill-.034f},{.70f,w,sill},{.70f,-w,sill},trim);
    g.quad({.06f,-w,sill},{.70f,-w,sill},{.70f,w,sill},{.06f,w,sill},
           Mat{mixColor(0x756a5d,light,.24f),.52f,.19f,.28f});
    for (int i=0;i<panes;++i) {
        const float y=(i+.5f)*pitch-w;
        const float offset=(seed&32 ? -.27f : .27f)*pitch;
        Geo bay=g.local({0,y,0});
        const unsigned style=((seed>>15)+i*3)%5;
        const float post=style==4 ? -offset : (style==1 || style==2) ? .09f*pitch : offset;
        stile(bay,.764f,.846f,post,.064f,.40f,2.96f,anodized);
        front(bay,.852f,post,1.68f,.017f,2.56f,trim);
        if (freight) {
            // Reusable totes on the dispatch counter, with inset handholds.
            const Mat tote=lit(zone==Zone::Kiln ? 0x567b89 : 0x935532,.46f);
            for (int j=0;j<2;++j) {
                float u=(j-.5f)*.76f+offset*.33f;
                float x=j ? .61f : .49f;
                float h=j==int((seed>>i)&1) ? .44f : .31f;
                shopBlock(bay,x,u,sill,.37f,.70f,h,tote);
                front(bay,x+.01f,u,sill+h-.11f,.23f,.065f,shadow);
                front(bay,x+.01f,u,sill+h-.023f,.70f,.046f,nickel);
            }
            continue;
        }
        if (style==0) {
            // Half-drawn mechanical blinds, different stops on adjacent windows.
            const int slats=4+(seed>>8)%4;
            for (int j=0;j<slats;++j)
                front(bay,.51f,0,2.78f-j*.135f,pitch-.19f,.087f,lit(0xaa896f,.39f));
            for (float side : {-1.f,1.f})
                front(bay,.52f,side*pitch*.32f,2.89f-.068f*slats,.015f,.14f*slats+.15f,shadow);
            shelfStock(bay.local({0,-offset*.62f,0}),sill,.82f,room,seed+i);
        } else if (style==1) {
            bay.tube({.45f,offset,2.19f},{.45f,offset,2.96f},.016f,anodized,3,false);
            bay.cone({.45f,offset,1.9f},{.45f,offset,2.21f},.19f,.13f,lit(light,2.56f),6,false);
            windowBox(bay.local({.28f,-offset,0}),sill+.033f,seed+i);
        } else if (style==2) {
            shopBlock(bay,.60f,0,sill,.45f,pitch-.3f,.30f,lit(0x66382d,.27f));
            front(bay,.61f,0,sill+.27f,pitch-.3f,.044f,trim);
            const int lamps=pitch>3.5f && (seed&64) ? 2 : 1;
            for (int j=0;j<lamps;++j) {
                const float u=lamps==1 ? offset : (j-.5f)*pitch*.46f;
                bay.tube({.38f,u,sill+.30f},{.38f,u,sill+.62f},.023f,trim,4,false);
                bay.cone({.38f,u,sill+.61f},{.38f,u,sill+.86f},.21f,.135f,lit(light,1.84f),6);
            }
        } else if (style==3) {
            // A narrow frosted band across the meeting room, clear above and below.
            front(bay,.59f,0,1.41f,pitch-.15f,.18f,
                  {mixColor(light,0x537080,.74f),.46f,.12f,.27f,Surface::Glass});
            for (float z : {1.27f,1.55f})
                front(bay,.59f,0,z,pitch-.15f,.021f,lit(light,.64f));
            // A task screen and pedestal set back from the frosted glass.
            stile(bay,.25f,.34f,-offset,.086f,sill,sill+.32f,anodized);
            shopBlock(bay,.37f,-offset,sill+.32f,.14f,.69f,.42f,shadow);
            front(bay,.38f,-offset,sill+.53f,.62f,.35f,lit(mixColor(tube,0x244051,.67f),.86f));
        } else {
            stile(bay,.15f,.64f,offset,.48f,sill,2.96f,anodized);
            for (int j=-2;j<=2;++j)
                front(bay,.66f,offset+j*.091f,(sill+2.96f)*.5f,.034f,2.96f-sill,brass);
            front(bay,.82f,0,1.20f,pitch,.026f,nickel);
            shelfStock(bay.local({0,-offset*.43f,0}),sill,.75f,room,seed+i);
        }
    }
}

void serviceBay(Geo g,float w,RGB tube,RGB light,unsigned seed,bool freight,const City* city=nullptr) {
    const auto [low,crest]=city ? shopGrade(g,*city,.10f,.115f,w) : std::pair{0.f,0.f};
    const float high=std::max(0.f,crest);
    const float drop=low<-.27f ? -low-.22f : 0.f;
    const float top=freight ? 2.34f : (seed&1) ? 1.98f : 1.61f;
    front(g,.10f,0,1.33f-drop*.5f,w,3.26f+drop,Mat{seed&4 ? 0x61727au : 0x675954u,.61f,.52f,.22f,Surface::Metal});
    for (float z=.22f;z<top;z+=.25f)
        front(g,.115f,0,z+high*(1-z/top),w,.037f,shadow);
    const int panes=std::max(1,int(w/1.34f));
    for (int i=0;i<panes;++i) {
        float y=w*((i+.5f)/panes-.5f);
        const bool litPane=i==int(seed%panes) || ((seed>>(i+5))&1);
        front(g,.12f,y,(top+2.85f)*.5f,w/panes-.18f,2.85f-top,
              litPane ? lit(light,freight?1.25f:.52f) : glass());
    }
    for (float side : {-1.f,1.f}) {
        float y=side*(w*.5f-.08f);
        g.box({.24f,y,1.35f-drop*.5f},{.4f,.18f,3.2f+drop},anodized);
        if (freight) {
            for (float z : {.36f,.58f,.80f})
                front(g,.45f,y,z+high,.16f,.10f,lit(tube,.72f));
        } else {
            front(g,.45f,y,1.91f,.05f,1.38f,lit(light,1.65f));
        }
    }
    if (freight) {
        const float sign=std::max(1.35f,high+.36f);
        front(g,.13f,0,sign,1.49f,.52f,shadow);
        lettering(g,{.145f,0,sign},seed&2 ? "IN" : "OUT",.43f,lit(ivory,1.4f));
    } else {
        front(g,.14f,0,top,w-.36f,.064f,nickel);
        front(g,.15f,0,1.46f,.072f,2.92f,anodized);
        front(g,.15f,.19f,1.15f,.18f,.39f,shadow);
        front(g,.16f,.19f,1.24f,.13f,.09f,lit(tube,1.4f));
        for (float side : {-1.f,1.f})
            front(g,.17f,side*.19f,.87f,.26f,.039f,nickel);
    }
}

constexpr int Shutter=0, Provisions=1, Service=2, Lounge=3;

// The old car ferry no longer runs. The cooperative still keeps six sets
// over the repair bench, with one already checked out for the night.
void ferryBench(Geo g,float w) {
    constexpr Mat enamel=lit(0x1c3038,.41f);
    constexpr Mat milk=lit(0xffe7b9,2.32f);
    front(g,.10f,0,1.48f,w,2.96f,enamel);
    front(g,.13f,-.97f,1.86f,2.54f,1.03f,lit(0x78634a,.63f));
    transom(g.local({0,-.97f,0}),.12f,.31f,2.61f,2.27f,brass);
    for (int i=0;i<6;++i) {
        const float y=.055f-i*.41f;
        shopBlock(g,.34f,y,2.08f,.21f,.046f,.057f,brass);
        if (i==2) continue;
        const float z=1.88f-.035f*(i%3);
        front(g,.29f,y,(z+2.12f)*.5f,.027f,2.12f-z,nickel);
        shopBlock(g,.32f,y,z-.11f,.056f,.16f,.17f,i==4 ? lit(0xbd894f,.81f) : milk);
        front(g,.30f,y,z-.21f,.037f,.20f,nickel);
        front(g,.30f,y+.03f,z-.28f,.06f,.045f,nickel);
    }
    shopBlock(g,.68f,0,.40f,.59f,w,.54f,enamel);
    shopBlock(g,.84f,0,.94f,.75f,w,.085f,brass);
    // Exposed stanchions, axle ends and a single steering stem in the clamp.
    Geo fork=g.local({.52f,1.21f,1.025f},0,0,-.15f);
    for (float side : {-1.f,1.f}) {
        const float y=side*.19f;
        fork.tube({0,y,.046f},{0,y,.52f},.077f,anodized,6,false);
        fork.tube({0,y,.52f},{0,y,1.07f},.054f,nickel,6,false);
        front(fork,.082f,y,.12f,.085f,.085f,shadow);
    }
    transom(fork,-.085f,.085f,.55f,1.06f,brass);
    stile(fork,-.045f,.045f,0,.09f,1.09f,1.34f,nickel);
    shopBlock(g,.73f,1.21f,1.025f,.48f,.74f,.14f,anodized);
    front(g,.75f,0,2.73f,w-.42f,.092f,milk);
}

void binWasher(Geo g,float w) {
    constexpr Mat zinc=steel(0x94a3a1,.46f);
    front(g,.05f,0,1.33f,w,3.26f,steel(0x374347,.58f));
    const auto rim=[](int j,float radius,float x) {
        const V2 p=dir(Tau*j/16)*radius;
        return V3{x,p.x,1.52f+p.y};
    };
    for (int i=0;i<16;++i) {
        g.quad(rim(i,1.14f,.18f),rim(i,1.33f,.21f),rim(i+1,1.33f,.21f),rim(i+1,1.14f,.18f),zinc);
        g.tri({.09f,0,1.52f},rim(i,1.14f,.18f),rim(i+1,1.14f,.18f),rubber());
    }
    for (float side : {-1.f,1.f}) {
        const float y=side*1.64f;
        stile(g,.07f,.43f,y,.12f,.06f,2.92f,zinc);
        transom(g.local({0,side*2.57f,0}),.06f,.34f,1.72f,1.01f,zinc);
        g.tube({.23f,side*.76f,1.23f},{.42f,side*.76f,1.23f},.18f,zinc,8);
    }
    Geo tub=g.local({.24f,0,1.51f},0,0,.17f);
    shopBlock(tub,.14f,0,-.36f,.14f,1.28f,.72f,lit(0x596d72,.62f));
    front(tub,.15f,0,-.32f,1.36f,.085f,zinc);
    front(tub,.15f,.26f,-.12f,.38f,.095f,shadow);
    mark(tub,{.15f,-.27f,.06f},.41f,Zone::Kiln,lit(0xfff5df,1.12f));
    for (int i=0;i<3;++i)
        front(tub,.16f,-.44f+.045f*i,-.16f,.017f,.16f+.03f*i,0xc1beb0);
    // Keep the mesh guard in front of both rollers inside the old shutter.
    for (int i=-6;i<=6;++i) front(g,.46f,i*.24f,1.53f,.018f,2.68f,anodized);
    for (int i=0;i<=8;++i) front(g,.47f,0,.19f+i*.335f,3.22f,i%8 ? .016f : .065f,zinc);
    shopBlock(g,.54f,1.51f,1.31f,.12f,.23f,.33f,brass);
    shopBlock(g,.54f,0,.015f,.48f,3.45f,.14f,zinc);
    front(g,.55f,0,.086f,2.89f,.065f,shadow);
}

void firingArch(Geo g,float w) {
    constexpr Mat clay{0x482f29,.81f,0,.18f,Surface::Concrete};
    front(g,.06f,0,1.33f,w,3.26f,clay);
    front(g,.08f,0,.52f,4.32f,1.22f,shadow);
    // Wedge bricks frame the sealed crown, leaving the rails at their old gauge.
    auto arch=[](int i,float radius,float depth) {
        const float a=i*Pi/14;
        return V3{depth,radius*std::cos(a),1.13f+.71f*radius*std::sin(a)};
    };
    for (int i=0;i<14;++i) {
        g.tri({.08f,0,1.13f},arch(i,2.16f,.08f),arch(i+1,2.16f,.08f),shadow);
        g.quad(arch(i,2.16f,.08f),arch(i,2.16f,.36f),arch(i+1,2.16f,.36f),arch(i+1,2.16f,.08f),clay);
        g.quad(arch(i,2.16f,.36f),arch(i,2.56f,.36f),arch(i+1,2.56f,.36f),arch(i+1,2.16f,.36f),
               i%2 ? Mat{0x6c4d3e} : Mat{0x583d34});
    }
    for (float side : {-1.f,1.f}) {
        stile(g,.08f,.36f,side*2.36f,.4f,-.09f,1.13f,clay);
        const float y=side*.72f;
        shopBlock(g,.55f,y,.05f,.46f,.26f,.06f,anodized);
        stile(g,.09f,.55f,y,.084f,.11f,.29f,steel(0x775344));
        shopBlock(g,.55f,y,.29f,.46f,.19f,.075f,nickel);
    }
    for (float y : {1.78f,1.92f}) {
        stile(g,.09f,.17f,y,.061f,.51f,1.68f,nickel);
        transom(g.local({0,(y+.72f)*.5f,0}),.10f,.17f,y-.72f,y-1.27f,nickel);
    }
    shopBlock(g,.50f,.72f,.365f,.39f,.79f,.32f,steel(0x806033));
    front(g,.51f,.72f,.54f,.59f,.17f,shadow);
    for (float y : {.56f,.72f,.88f}) front(g,.52f,y,.54f,.044f,.12f,brass);
}

std::string_view wingSign(Zone zone,unsigned seed,bool loading,bool hatch) {
    if (hatch) return zone==Zone::Kiln ? "SCALE" : "BOOKINGS";
    if (loading) return zone==Zone::Kiln ? "PACKING" : "TOOLS";
    return seed&1 ? "PROVISIONS" : "SUNDRIES";
}

void wingBay(Geo g,const City& city,float width,Zone zone,unsigned seed,int kind,unsigned& seen,
             bool loading,bool hatch,bool branded,int detail) {
    float w=width-.38f;
    const bool shutter=!hatch && (kind==Shutter || (loading && kind==Service));
    const float depth=shutter ? .57f : .95f;
    const float signHeight=(seed&8) ? .61f : .84f;
    const float mid=2.96f+signHeight*.5f;
    int room=3;
    std::string_view name;
    if (kind==Provisions && !loading) {
        room=9;
        seen|=1u<<room;
    } else if (!shutter) {
        const auto shop=nextShop(zone,seed>>10,seen);
        room=shop.second;
        if (kind==Service && (zone!=Zone::Crown || (room!=0 && room!=3))) name=shop.first;
    }
    if (hatch || kind==Provisions) name=wingSign(zone,seed,loading,hatch);
    const RGB light=shopLight(zone,room);
    const RGB tube=tubeColor(zone,room,seed);
    const float roomPower=hatch ? 1.28f : 1.68f+.28f*((seed>>6)%6);
    const RGB accent=(seed&16) ? tube : light;
    const bool panel=!name.empty();
    const bool letters=panel && kind==Service && !loading;
    const int panes=int(std::ceil(w/4.8f));
    const float signWidth=std::min(w-.18f,5.6f);
    const float signY=(w-signWidth)*((seed&32)?.42f:-.42f);
    if (!shutter) wingRooms(g,w,panes,room,seed,detail!=0,roomPower,
                            hatch || (!loading && kind==Provisions),zone,seen);
    if (detail) {
        if (shutter) front(g,.34f,0,1.61f,w,2.70f,anodized);
        else if (w>=8.f) front(g,.86f,0,2.46f,w,.074f,anodized);
        front(g,.36f,0,shutter?2.59f:2.88f,w,shutter?.42f:.11f,lit(light,shutter?.48f:2.9f));
        if (panel) front(g,.38f,signY,mid,signWidth,signHeight-.09f,letters ? lit(accent,.46f) : signPaper(accent));
        front(g,.41f,0,.53f,w,.46f,anodized);
        return;
    }
    g.box({depth*.5f,0,mid},{depth,w+.25f,signHeight},anodized);
    if (shutter) {
        serviceBay(g,w,tube,light,seed,loading,&city);
        front(g,depth+.01f,0,3.08f,w*.39f,.08f,lit(light,2.4f));
        return;
    }
    if (panel) {
        front(g,depth+.01f,signY,mid,signWidth,signHeight-.09f,letters ? shadow : signPaper(accent));
        signText(g,{depth+.024f,signY,mid},name,signWidth-.18f,signHeight*.85f,letters ? lit(accent,4.8f) : shadow);
    } else {
        front(g,depth+.01f,0,3.15f,w*.68f,.035f,seed&1 ? brass : lit(accent,3.8f));
    }
    reveal(g,w,.86f,light,seed);
    if (hatch) {
        g.box({.31f,0,1.45f},{.58f,1.62f,2.10f},steel(finish(zone)));
        dockHatch(g,zone==Zone::Kiln,branded);
    } else if (kind!=Provisions || loading) {
        lounge(g,w,panes,light,tube,loading,seed,room,zone);
        return;
    } else {
        shelves(g,light,tube,seed);
    }
    for (float side : {-1.f,1.f}) {
        float edge=w*.5f;
        if (edge<1.5f) continue;
        float span=edge-1.17f;
        float y=side*(edge-span*.5f);
        front(g,.86f,side*1.17f,1.43f,.088f,2.06f,anodized);
        front(g,.79f,y,1.62f,.058f,1.72f,anodized);
        for (int i=0;i<3;++i)
            front(g,.32f,y,2.77f-i*.15f,span*.94f,.082f,anodized);
        front(g,.57f,y,.73f,span,.66f,anodized);
    }
}

// Keep the lab paving just above the court and below passing shoe shadows.
void campusCorner(Geo shop,const City& city,const Lot& lot,float shift,float half,int detail) {
    constexpr float reach=4.f, rim=.32f;
    constexpr Mat coping{0xbac6c6,.37f,0,0,Surface::Concrete};
    Geo face=shop.local({0,-shift,0});
    const float w=lot.size.y*.5f, back=lot.size.x-.5f;
    auto level=[&](float x,float y) {
        return city.landHeight(face.frame.point({x,y,0}).xy())==6.f;
    };
    const bool raised=level(-.5f,-w+.5f) && level(-.5f,w-.5f) &&
                      level(reach,-w+.5f) && level(reach,w-.5f);
    const float z=raised ? .005f : -.255f;
    Rng rng{lot.seed};
    auto pave=[&](Geo wall,float a,float b,float depth) {
        const float band=depth-rim;
        const int count=detail ? 1 : int(std::round((b-a)/3));
        const float pitch=(b-a)/count;
        for (int i=0;i<count;++i) {
            float y=a+i*pitch, end=y+pitch-(detail ? 0.f : .024f);
            float shade=detail ? 1.f : rng.range(.91f,1.08f);
            Mat slab{tint(0x96a7a9,shade),.46f,0,0,Surface::Concrete};
            wall.quad({-.5f,y,z},{band,y,z},{band,end,z},{-.5f,end,z},slab,
                      V2{band+.5f,end-y}/2.4f,{0,y/2.4f});
        }
    };
    auto edge=[&](Geo wall,float a,float b,float depth) {
        const float band=depth-rim;
        wall.quad({band,a,z},{depth,a,z},{depth,b,z},{band,b,z},coping,{.13f,(b-a)/2.4f});
    };
    // At tight returns, keep the entire coping inside the level block.
    // The front strip extends to the same outer corner as each side.
    auto sideDepth=[&](float side) {
        if (!lot.streetSides[side>0]) return -.5f;
        if (!raised) return reach;
        auto fits=[&](float depth) {
            const float y=side*(w+depth);
            return level(-back,y) && level(reach,y);
        };
        if (fits(reach)) return reach;
        float lo=0,hi=reach;
        while (hi-lo>.01f) {
            const float mid=(lo+hi)*.5f;
            if (fits(mid)) lo=mid;
            else hi=mid;
        }
        return lo;
    };
    const float leftDepth=sideDepth(-1),rightDepth=sideDepth(1);
    pave(face,-w+.5f,w-.5f,reach);
    edge(face,-w-leftDepth,w+rightDepth,reach);
    for (float side : {-1.f,1.f}) {
        if (!lot.streetSides[side>0]) continue;
        Geo flank=face.local({0,side*w,0},side*Pi*.5f);
        const float depth=side>0 ? rightDepth : leftDepth;
        const float band=reach-rim;
        float a=side>0 ? -band : -back, b=side>0 ? back : band;
        pave(flank,a,b,depth);
        edge(flank,a,b,depth);
    }
    if (raised) return;

    // Three short rises from the court to the existing 160 mm door step.
    auto tread=[&](float x,float low,float high,Mat m) {
        shop.quad({0,-half,high},{x,-half,high},{x,half,high},{0,half,high},m,{x/2.4f,half/1.2f});
        front(shop,x,0,(low+high)*.5f,2*half,high-low,stone);
        for (float side : {-1.f,1.f})
            front(shop.local({x*.5f,side*half,0},side*Pi*.5f),0,0,(low+high)*.5f,x,high-low,stone);
    };
    if (detail) return tread(1.88f,-.27f,.02f,stone);
    tread(1.88f,-.27f,-.115f,stone);
    tread(1.61f,-.115f,.02f,coping);
}

// A side hatch can keep trading after the main gates go up. Its canvas
// returns carry the short name for drivers looking along the building.
void marketHatch(Tile& out,const City& city,Geo g,float width,float head,int room,bool closed,unsigned seed,int detail) {
    const bool fish=room==10, fruit=room==9, tea=room==7;
    const RGB light=shopLight(Zone::Lantern,room);
    const unsigned boat=(seed>>4)%4;
    constexpr RGB sail[]={0x18615c,0x274e79,0x87382a,0x365773};
    const RGB dye=fish ? sail[boat] : fruit ? 0x546431 : tea ? 0x8a452c : room==8 ? 0x973222 : 0x4e394f;
    const Mat canvas{dye,.83f,0,.32f};
    const Mat ink=lit(ivory,2.25f);
    const float half=width*.5f, top=head+.12f;
    constexpr float reach=1.68f, hem=2.30f, nose=2.71f;
    g.quad({.30f,-half,top},{reach,-half,nose},{reach,half,nose},{.30f,half,top},canvas);
    front(g,reach,0,(nose+hem)*.5f,width,nose-hem,canvas);
    for (float side : {-1.f,1.f}) {
        const float y=side*half;
        const V3 a{.30f,y,top},b{reach,y,nose},c{reach,y,hem},d{.30f,y,hem};
        if (side>0) g.quad(a,b,c,d,canvas);
        else g.quad(d,c,b,a,canvas);
    }
    // Close the soffit behind the hanging canvas.
    g.quad({.30f,half,nose},{reach,half,nose},{reach,-half,nose},{.30f,-half,nose},
           {mixColor(dye,light,.37f),.74f,0,.47f});
    front(g,reach+.008f,0,hem+.032f,width,.036f,ink);
    if (detail) {
        shopBlock(g,1.28f,0,-.40f,1.15f,2.32f,1.20f,fish ? anodized : canvas);
        front(g,1.29f,0,.78f,2.32f,.05f,lit(light,1.74f));
        front(g,1.12f,0,.96f,2.10f,.32f,lit(fish ? 0xb6d7db : fruit ? 0xd69c42 : 0xb77a54,.78f));
        return;
    }

    constexpr std::string_view catchSigns[]={"HOOK & LINE","DAY BOATS","RED BREAM","WICK CATCH"};
    const std::string_view name=fish ? catchSigns[boat] :
        fruit ? "ORCHARD" : tea ? "LEAF TEA" : room==8 ? "NOODLES" : "STEAM BUNS";
    const std::string_view end=fish ? "ICE" : fruit ? "FRUIT" : tea ? "TEA" : room==8 ? "SOUP" : "BUNS";
    signText(g,{reach+.015f,0,2.52f},name,width-.32f,.33f,ink);
    for (float side : {-1.f,1.f}) {
        Geo cheek=g.local({.99f,side*half,0},side*Pi*.5f);
        signText(cheek,{.012f,0,2.60f},end,1.18f,.39f,ink);
        front(cheek,.008f,0,hem+.032f,1.38f,.036f,ink);
        // The inside of each canvas return is visible from the other end.
        front(cheek.local({},Pi),.004f,0,(hem+nose)*.5f,1.38f,nose-hem,canvas);
        g.tube({.28f,side*(half+.05f),2.12f},{1.58f,side*(half-.05f),nose},.024f,nickel,5,false);
    }
    front(g.local({reach,0,0},Pi),.004f,0,(hem+nose)*.5f,width,nose-hem,canvas);
    // Gated shops have neither an entrance lamp nor a lit plaza.
    g.quad({1.25f,1.06f,2.70f},{1.50f,1.06f,2.70f},{1.50f,-1.06f,2.70f},
           {1.25f,-1.06f,2.70f},lit(light,3.8f));
    if (closed)
        out.lights.push_back({g.frame.point({1.38f,0,2.67f}),light,4.8f,570.f,
                              g.frame.vector(unit(V3{-.19f,0,-1})),49.f});

    const V2 foot=g.frame.point({.72f,0,0}).xy();
    if (fish) {
        // The chipped returns rack stands on a salt-proof kerb. Close its
        // ends here because the wider corner bays have no flanking jambs.
        const auto cell=city.cells.find(cellKey(cellCoord(foot.x),cellCoord(foot.y)));
        const auto [low,crest]=shopGrade(g,city,.13f,1.26f,2.40f);
        const float high=std::max(0.f,crest);
        constexpr float lowLip=-.23f;
        const bool raised=crest>lowLip || (cell!=city.cells.end() && cell->second.onPromenade(foot));
        const float lip=raised ? .01f+high : lowLip;
        const float base=std::min(-.40f,low-.04f);
        shopBlock(g,1.26f,0,base,1.13f,2.40f,lip-base,stone);
        for (float side : {-1.f,1.f})
            stile(g,.35f,1.26f,side*1.18f,.04f,lip,.775f+high,anodized);
        g.frame.origin.z+=high;
        iceCounter(g.local({.24f,0,-.14f}),raised);
        // Clip the lot ticket to the rim of the drained tray.
        front(g,1.352f,.73f,.93f,.54f,.24f,signPaper(light));
        constexpr std::string_view catchTags[]={"COD","HAKE","BREAM","BASS"};
        lettering(g,{1.362f,.73f,.93f},catchTags[boat],.16f,shadow);
        return;
    }
    if (city.landHeight(foot)<g.frame.origin.z) shopBlock(g,1.18f,0,-.4f,1.05f,2.28f,.40f,anodized);
    stile(g,.13f,1.23f,0,2.32f,0,.73f,lacquer(dye));
    for (float y : {-.76f,-.38f,0.f,.38f,.76f}) front(g,1.237f,y,.365f,.021f,.73f,shadow);
    shopBlock(g,1.31f,0,.73f,.97f,2.40f,.07f,nickel);
    shopBlock(g,.39f,0,.80f,.05f,2.32f,.19f,anodized);
    front(g,1.24f,0,.70f,2.28f,.024f,lit(light,1.74f));
    if (fruit) {
        constexpr RGB skin[]={0xda522d,0xe9a334,0x97b648};
        constexpr Mat wood{0xb17949,.71f,0,.38f};
        Rng rng{seed};
        for (int i=-1;i<=1;++i) {
            Geo crate=g.local({1.24f,.76f*i,.80f},0,-.28f);
            shopBlock(g,.64f,.76f*i,.80f,.12f,.69f,.18f,wood);
            shopBlock(crate,0,0,0,.76f,.73f,.14f,wood);
            shopBlock(crate,0,0,.14f,.036f,.73f,.093f,wood);
            front(crate,.007f,0,.084f,.21f,.042f,shadow);
            front(crate,.008f,.22f,.16f,.20f,.13f,signPaper(ivory));
            lettering(crate,{.016f,.22f,.16f},i ? "$3" : "$2",.12f,shadow);
            const RGB peel=skin[(seed%3+unsigned(i+1))%3];
            for (int j=0;j<7;++j) {
                const float y=j<4 ? (j-1.5f)*.16f : (j-5)*.16f;
                const float r=rng.range(.070f,.080f);
                crate.ellipsoid({j<4 ? -.115f : -.26f,y,.14f+r},{r,r,r},
                                {tint(peel,rng.range(.85f,1.13f)),.55f,0,.63f},5,3);
            }
        }
    } else if (room==6) {
        displayStock(g.local({.44f,0,0}),room,light,seed);
    } else {
        // A pair of lidded boilers and a row of tins behind the cups.
        for (float y : {-.81f,-.31f}) {
            const float z=y<-.5f ? 1.33f : 1.21f;
            g.tube({.79f,y,.8f},{.79f,y,z},.216f,tea ? brass : nickel,8,false);
            g.cone({.79f,y,z},{.79f,y,z+.08f},.23f,.13f,anodized,8);
            g.tube({.79f,y,z+.08f},{.79f,y,z+.13f},.056f,shadow,5);
            front(g,1.012f,y,z-.07f,.132f,.038f,lit(ivory,1.6f));
        }
        shelfStock(g.local({.32f,.55f,0}),.80f,.84f,room,seed);
        for (float y : {.32f,.72f})
            g.cone({1.06f,y,.8f},{1.06f,y,.96f},.068f,tea ? .086f : .14f,lit(ivory,.84f),7);
    }
}

// Between the housing piers, the first window turns the street tenant's
// room around the corner. Keep the rear delivery door clear in Lantern.
void cornerShop(Tile& out,const City& city,const Lot& lot,float side,int room,RGB paint,bool closed,unsigned seen,int detail) {
    const bool market=lot.zone==Zone::Lantern;
    const float delivery=market ? 3.f : 0.f;
    const float width=lot.size.x-5-delivery;
    const float half=width*.5f;
    Geo lotFrame{out.mesh,pose(lot.base,lot.yaw)};
    Geo wall=lotFrame.local({delivery*.5f,side*(lot.size.y*.5f-.24f),0},side*Pi*.5f);
    Rng rng{mixBits(lot.seed^(side<0 ? 0xeb42du : 0x1eb93u))};
    const int bays=int(std::ceil(width/rng.range(3.6f,4.8f)));
    const float pitch=width/bays;
    const float sill=rng.range(.57f,.93f);
    const float head=sill+rng.range(2.36f,2.73f);
    const Mat trim=market ? lacquer(paint) : steel(mixColor(paint,0xacaba1,.31f),.45f);
    const RGB light=shopLight(lot.zone,room);
    const float shade=rng.range(.32f,.49f);
    seen|=1u<<room;
    unsigned shown=seen;
    front(wall,.03f,0,(sill+head)*.5f,width,head-sill,shadow);
    front(wall,.13f,0,(sill-.4f)*.5f,width,sill+.4f,stone);
    if (detail) {
        front(wall,shade,0,head+.15f,width,.30f,trim);
    } else {
        wall.box({shade*.5f,0,head+.15f},{shade,width,.30f},trim);
        wall.box({.16f,0,sill},{.32f,width,.085f},nickel);
        front(wall,shade+.01f,0,head+.25f,width-.12f,.028f,brass);
        front(wall,.14f,0,.055f,width,.19f,anodized);
        front(wall,.14f,0,sill-.084f,width,.072f,shadow);
        if (!closed) front(wall,.149f,0,sill-.074f,width-.24f,.018f,lit(light,1.72f));
    }
    for (int i=0;i<bays;++i) {
        const unsigned seed=i ? rng.next() : 0;
        if (i) room=nextShop(lot.zone,seed,seen,room).second;
        // Keep the tenant's fittings. Beyond the corner, show a mix of shop
        // floors and back rooms, favoring provisions behind the fish counters.
        int backdrop=room;
        if (market && i) {
            const int back=adjoiningRoom(room);
            if ((room==10 || !(seed&8)) && !(shown & (1u<<back))) backdrop=back;
            if (shown & (1u<<backdrop)) backdrop=nextShop(lot.zone,seed,shown).second;
            shown|=1u<<backdrop;
        }
        const float y=side*((i+.5f)*pitch-half);
        const float w=pitch-rng.range(.28f,.56f);
        const float power=closed ? .62f : (i ? rng.range(.87f,1.72f) : 2.08f);
        const bool blind=closed || rng.index(4)==0;
        const unsigned decor=mixBits(lot.seed^seed);
        // Give the corner hatch priority on shuttered blocks. Working
        // shops only take a second counter in a wide, shaded first bay.
        const bool hatch=market && i==0 && blind && room>=6 && room<=10 &&
                         w>=(closed ? 2.56f : 3.05f);
        wall.interior({.05f,y,(sill+head)*.5f},read,backdrop,w,head-sill,hatch ? 2.68f : power,!closed);
        if (hatch) marketHatch(out,city,wall.local({0,y,0}),w,head,room,closed,decor,detail);
        const float drop=!closed ? .54f+.13f*((decor>>6)%4) :
                         market ? .81f+.13f*((decor>>6)%6) : 1.46f;
        if (blind && !hatch) front(wall,.075f,y,head-drop*.5f,w,drop,anodized);
        if (detail) continue;
        const float pier=(pitch-w)*.5f;
        for (float hand : {-1.f,1.f}) {
            const float jamb=y+hand*(w+pier)*.5f;
            front(wall,.30f,jamb,(sill+head)*.5f,pier,head-sill,trim);
            // Lantern's flood mark follows the masonry, never the glass.
            if (market) front(wall,.31f,jamb,1.84f,pier,.12f,tidePaint);
            Geo reveal=wall.local({.175f,y+hand*w*.5f,0},-hand*Pi*.5f);
            front(reveal,0,0,(sill+head)*.5f,.25f,head-sill,anodized);
            if ((hand==side && i==bays-1) || (hand==-side && i==0))
                front(wall.local({.15f,hand*half,0},hand*Pi*.5f),0,0,(sill+head)*.5f,.3f,head-sill,trim);
        }
        front(wall,.14f,y,(sill+.10f)*.5f,.018f,sill-.10f,shadow);
        if (hatch) continue;
        const float lintel=head-.32f-.08f*((decor>>11)%3);
        transom(wall.local({0,y,0}),.20f,.284f,w,lintel,anodized);
        if (blind) {
            for (float slat=.13f;slat<drop;slat+=.13f)
                front(wall,.09f,y,head-slat,w,.023f,steel(0x7a8284,.55f));
            front(wall,.11f,y,head-drop,w,.049f,trim);
        } else if (market && (room==6 || room==7 || room==8)) {
            const float u=y-side*w*.28f;
            const float bottom=std::max(2.f,head-1.19f);
            front(wall,.22f,u,(bottom+.5f+head)*.5f,.024f,head-bottom-.5f,shadow);
            wall.cone({.22f,u,bottom},{.22f,u,bottom+.5f},.15f,.12f,lit(ivory,1.93f),6);
            wall.tube({.22f,u,bottom},{.22f,u,bottom+.04f},.155f,trim,6,false);
        } else {
            const float rail=y+side*w*((decor&1) ? .24f : -.16f);
            front(wall,.11f,y,(lintel+head)*.5f,w,head-lintel,glass(mixColor(0x344454,light,.20f)));
            stile(wall,.216f,.296f,rail,.074f,sill,head,anodized);
            front(wall,.303f,rail,lintel+.14f,.024f,.22f,nickel);
            if (!market && w>2.4f && decor%3==0)
                windowBox(wall.local({0,y-std::copysign(w*.25f,rail-y),0}),sill+.075f,decor);
        }
        if (!blind && w>2.f && (market || decor%3!=0))
            shelfStock(wall.local({0,y,0}),sill+.0425f,.71f,room,decor,.088f);
    }
    front(wall,shade+.01f,-side*width*.16f,head+.045f,width*.56f,.046f,lit(light,closed?.32f:2.65f));
}

// The Net Lane end of the auction has a leaping bonito on the old hoist.
// Lay the same catch on its flank in the sloped ice drawers. Only the hoist
// needs a second visible flank, a bright lateral line and a brass eye.
void lanternBonito(Geo g,float length,bool sign,bool near,RGB back) {
    const Mat dorsal{back,.26f,.38f,sign ? .98f : .32f};
    const Mat silver{0xbedde1,.24f,.49f,sign ? 1.36f : .54f};
    const Mat belly=lit(0xfff0ce,sign ? 2.2f : .66f);
    const Mat fin=sign ? lit(0xff582d,3.22f) : steel(0x526773);
    auto p=[&](float x,float y,float z){return V3{x,y,z}*length;};
    // A narrow wrist, a high shoulder just behind the gills and a blunt jaw.
    constexpr float station[]={-.34f,-.13f,.12f,.29f,.42f,.50f};
    constexpr float girth[]={.17f,.66f,1,.87f,.50f,0};
    constexpr float spine[]={.03f,.012f,0,0,-.007f,-.016f};
    auto point=[&](int i,float x,float z) {
        return p(x*girth[i],station[i],spine[i]+z*girth[i]);
    };
    for (float s : {1.f,-1.f}) {
        if (!sign && s<0) break;
        auto plate=[&](V3 a,V3 b,V3 c,Mat m) {
            if (s<0) std::swap(a,b);
            g.tri(a,b,c,m);
        };
        auto band=[&](float x,float top,float w,float bottom,Mat m) {
            for (int i=0;i<5;++i) {
                V3 a=point(i,x*s,top), b=point(i,w*s,bottom);
                V3 c=point(i+1,w*s,bottom), d=point(i+1,x*s,top);
                if (i==4) plate(a,b,c,m);
                else if (s>0) g.quad(a,b,c,d,m);
                else g.quad(b,a,d,c,m);
            }
        };
        if (sign) {
            band(0,.148f,.069f,.064f,dorsal);
            band(.069f,.064f,.079f,.044f,lit(0x50ffed,4.1f));
            band(.079f,.044f,.084f,-.021f,silver);
        } else band(0,.148f,.084f,-.021f,dorsal);
        band(.084f,-.021f,.054f,-.095f,silver);
        band(.054f,-.095f,0,-.135f,belly);
        // Lift the tips off the ice. Close the cut at the root of the tail.
        const float curl=sign ? 0.f : .034f;
        const V3 fork=p(curl*.5f,-.395f,.03f);
        const V3 wrist=point(0,.084f*s,-.021f);
        if (sign) {
            V3 edge=point(0,.079f*s,.044f);
            plate(point(0,0,.148f),edge,point(0,.069f*s,.064f),dorsal);
            plate(point(0,0,.148f),wrist,edge,silver);
        }
        plate(point(0,0,.148f),point(0,0,-.135f),wrist,silver);
        plate(wrist,point(0,0,-.135f),point(0,.054f*s,-.095f),silver);
        plate(point(0,0,.148f),p(curl,-.5f,.217f),fork,fin);
        plate(fork,p(curl,-.48f,-.146f),point(0,0,-.135f),fin);
        plate(point(0,0,-.135f),point(0,0,.148f),fork,fin);
        plate(p(0,.17f,.106f),p(curl,-.031f,.225f),p(0,-.058f,.10f),fin);
        plate(p(.067f*s,.21f,.012f),p(.102f*s,-.048f,-.068f),p(.065f*s,.156f,-.066f),dorsal);
        const V3 eye=p(.038f*s,.366f,.021f);
        if (sign) {
            g.tube(eye,eye+p(.029f*s,0,0),length*.034f,lit(0xffb429,3.4f),near ? 10 : 5);
            if (!near) continue;
            g.tube(eye+p(.029f*s,0,0),eye+p(.034f*s,0,0),length*.021f,shadow,9);
            g.tube(eye+p(.034f*s,.006f,.006f),eye+p(.036f*s,.006f,.006f),length*.007f,belly,6);
            for (float y : {.237f,.27f}) {
                V3 joint=p(.079f*s,y-.028f,-.014f);
                g.beam(p(.046f*s,y,.081f),joint,.028f,.032f,brass);
                g.beam(joint,p(.043f*s,y,-.084f),.028f,.032f,brass);
            }
            g.beam(p(.046f*s,.405f,-.04f),p(.003f*s,.498f,-.017f),.024f,.025f,shadow);
        } else g.tube(eye,eye+p(.028f,0,0),length*.018f,shadow,5);
    }
}

void lanternHoist(Geo g,int detail) {
    // Stand off from the balcony. The foot bolts to the exposed brick course
    // between the sign cabinet and the first floor, clear of the canvas.
    const Mat red=lacquer(0xa52e22);
    Geo jib=g.local({0,2.85f,0});
    jib.box({.17f,0,4.36f},{.41f,.32f,.52f},anodized);
    jib.box({.209f,0,5.42f},{.18f,.18f,2.34f},red);
    jib.box({1.80f,0,6.43f},{3.18f,.16f,.13f},red);
    jib.beam({.21f,0,5.69f},{1.09f,0,6.43f},.09f,.09f,brass);
    if (!detail) {
        for (float s : {-1.f,1.f})
            jib.box({1.89f,s*.082f,6.43f},{2.84f,.018f,.037f},lit(0xff7324,2.6f));
        jib.tube({3.17f,-.108f,6.43f},{3.17f,.108f,6.43f},.142f,brass,10);
    }
    for (float x : {1.27f,2.70f})
        jib.tube({x,0,6.43f},{x,0,5.13f+(x-2.09f)*.29f},.024f,anodized,4,false);
    lanternBonito(jib.local({2.09f,0,5.13f},-Pi*.5f,0,-.28f),3.13f,true,!detail,0x107d94);
}

void lanternFloat(Geo g,RGB color,int detail) {
    // Lacquer collars pinch a luminous, ribbed glass float under its hook.
    const Mat lamp=lit(color,2.65f);
    g.box({-.43f,0,.63f},{1.f,.058f,.072f},anodized);
    g.tube({0,0,.38f},{0,0,.63f},.022f,brass,4,false);
    if (detail) return g.tube({0,0,-.34f},{0,0,.39f},.232f,lamp,6);
    for (float s : {-1.f,1.f}) {
        g.cone({0,0,s*.23f},{0,0,s*.35f},.25f,.14f,lamp,8,false);
        g.tube({0,0,s*.344f},{0,0,s*.405f},.145f,anodized,8);
        g.tube({0,0,s*.217f},{0,0,s*.237f},.258f,brass,8,false);
    }
    g.tube({0,0,-.23f},{0,0,.23f},.25f,lamp,8,false);
    g.tube({0,0,-.041f},{0,0,.041f},.256f,lit(ivory,3.5f),8,false);
}

void lanternIce(Geo g,unsigned seed,std::string_view species,bool whole) {
    // Two insulated totes under the bed, one pulled forward for collection.
    const Mat frost=lit(0x97c2d1,.78f);
    transom(g,.13f,1.09f,2.30f,.13f,nickel);
    transom(g,.13f,1.13f,2.30f,.68f,nickel);
    for (float s : {-1.f,1.f}) {
        stile(g,.12f,1.08f,s*1.102f,.068f,.01f,.68f,anodized);
        float x=(seed&1)==(s>0) ? 1.10f : .88f;
        shopBlock(g,x,s*.53f,.165f,.68f,.956f,.39f,lit(0x596d72,.54f));
        shopBlock(g,x+.021f,s*.53f,.555f,.72f,1.f,.054f,nickel);
        front(g,x+.009f,s*.53f,.46f,.37f,.063f,shadow);
        mark(g,{x+.009f,s*.53f,.30f},.218f,Zone::Kiln,lit(0xfff5df,1.16f));
        shopBlock(g,.42f,s*.542f,.715f,.24f,1.06f,.35f,anodized);
    }
    Geo tray=g.local({1.12f,0,.715f},0,-.44f);
    shopBlock(tray,0,0,0,.98f,2.28f,.115f,nickel);
    shopBlock(tray,-.046f,0,.115f,.88f,2.18f,.087f,frost);
    shopBlock(tray,0,0,.115f,.046f,2.28f,.131f,anodized);
    front(tray,.008f,0,.13f,2.19f,.036f,lit(0x78f4fa,3.4f));
    const bool large=seed&2;
    const int count=whole ? 1 : large ? 2 : 3;
    Rng rng{seed};
    for (int i=0;i<count;++i) {
        float y=(i-.5f*(count-1))*2.1f/count;
        const float size=whole ? 1.61f : large ? .91f : .63f;
        for (int j=0;j<(whole ? 1 : 2);++j) {
            float x=whole ? -.46f : -.282f-.387f*j;
            Geo laid=tray.local({x,y,.202f},rng.range(-.08f,.08f),Pi*.5f,
                                (seed+i)&1 ? Pi : 0.f);
            lanternBonito(laid,size*rng.range(.88f,1.f),false,true,
                          species=="COD" ? 0x3c717c : species=="BREAM" ? 0x995550 : 0x4d5a78);
        }
    }
    // Crushed ice pushed up against the rim and the stamped lot ticket.
    for (int i=0;i<6;++i) {
        float y=rng.range(-1.f,1.f);
        tray.box({i%2 ? -.867f : -.098f,y,.21f},{.073f,.084f,rng.range(.043f,.086f)},lit(0xe2f7ff,1.58f),y);
    }
    const float tab=seed&8 ? -.72f : .72f;
    front(tray,.014f,tab,.122f,.50f,.20f,signPaper(ivory));
    lettering(tray,{.021f,tab,.122f},species,.148f,shadow);
}

void lanternWeighmaster(Geo g) {
    shopBlock(g,1.10f,0,.01f,.54f,2.31f,.91f,lacquer(0x25454b));
    shopBlock(g,1.19f,0,.92f,.63f,2.32f,.083f,nickel);
    front(g,1.11f,0,.82f,2.24f,.045f,brass);
    // A spring balance hangs from the lintel, with the pointer under load.
    Geo scale=g.local({.73f,-.505f,2.08f});
    scale.tube({0,0,-.38f},{0,0,.78f},.024f,brass,5,false);
    scale.tube({-.10f,0,0},{.075f,0,0},.304f,lacquer(0xa22923),16);
    scale.tube({.075f,0,0},{.098f,0,0},.272f,lit(ivory,1.51f),16);
    for (int i=-6;i<=6;++i) {
        Geo dial=scale.local({.106f,0,0},0,0,i*.364f);
        front(dial,0,0,.21f,.018f,i%3 ? .048f : .081f,shadow);
    }
    scale.beam({.121f,-.041f,-.051f},{.121f,.15f,.169f},.021f,.026f,0xb32018);
    scale.tube({.098f,0,0},{.15f,0,0},.037f,brass,8);
    for (float side : {-1.f,1.f})
        scale.tube({0,0,-.36f},{0,side*.44f,-.86f},.013f,nickel,4,false);
    scale.cone({0,0,-.946f},{0,0,-.846f},.32f,.45f,nickel,12);
    lanternBonito(scale.local({0,0,-.846f},0,Pi*.5f),.753f,false,true,0x327895);

    // Under the enamel shade the clerk leans across a carbon ticket book.
    Geo desk=g.local({0,.438f,0});
    desk.tube({.76f,0,2.86f},{.76f,0,2.53f},.023f,anodized,5,false);
    desk.cone({.76f,0,2.35f},{.76f,0,2.56f},.33f,.081f,lacquer(0xb52c20),10);
    desk.tube({.76f,0,2.32f},{.76f,0,2.35f},.31f,lit(ivory,5.f),10);
    const Mat coat=lit(0x276260,.31f),bib=lit(0xe0a751,.62f),skin=lit(0xb2795c,.39f);
    desk.box({.823f,0,1.022f},{.378f,.488f,.038f},signPaper(ivory));
    for (int i=-2;i<=2;++i)
        desk.quad({.728f,i*.072f,1.045f},{.97f,i*.072f,1.045f},
                  {.97f,i*.072f+.009f,1.045f},{.728f,i*.072f+.009f,1.045f},anodized);
    shopBlock(desk,.51f,0,.01f,.39f,.37f,.93f,shadow);
    desk.cone({.27f,0,.91f},{.388f,0,1.41f},.162f,.208f,coat,8);
    desk.quad({.469f,-.175f,.989f},{.469f,.175f,.989f},{.598f,.125f,1.362f},{.598f,-.125f,1.362f},bib);
    for (float s : {-1.f,1.f}) {
        desk.beam({.584f,s*.10f,1.32f},{.42f,s*.122f,1.466f},.047f,.038f,bib);
        V3 elbow{.542f,s*.268f,1.126f}, wrist{.746f,s*.146f,1.088f};
        desk.cone({.379f,s*.168f,1.38f},elbow,.095f,.075f,coat,7);
        desk.cone(elbow,wrist,.079f,.056f,coat,7);
        desk.ellipsoid(wrist+V3{.033f,-s*.038f,0},{.078f,.063f,.049f},bib,6,3);
    }
    desk.tube({.82f,-.052f,1.044f},{.751f,-.131f,1.221f},.012f,0xa42624,5);
    desk.tube({.421f,0,1.38f},{.483f,0,1.525f},.077f,skin,7,false);
    Geo head=desk.local({.512f,0,1.565f},-.13f,-.62f);
    head.ellipsoid({},{.112f,.095f,.131f},skin,8,5);
    head.ellipsoid({-.026f,0,.061f},{.124f,.105f,.092f},shadow,8,4);
    head.ellipsoid({.082f,0,.044f},{.132f,.112f,.016f},coat,8,3);
    head.cone({.091f,0,-.027f},{.126f,0,-.036f},.024f,.014f,skin,5);
    for (float s : {-1.f,1.f})
        front(head,.106f,s*.031f,.003f,.026f,.008f,shadow);
}

bool lanternAuction(Tile& out,const City& city,const Lot& lot,int detail) {
    // Inland windows on Lantern Road, directly opposite the old pier.
    // Leave the sewing blade, the closed returns shop and the alleys alone.
    if (lot.base.x<-1754 || lot.base.x>-1664) return false;
    const V2 facing=dir(lot.yaw);
    const V2 face=lot.base.xy()+facing*(.5f*lot.size.x);
    if (facing.y>-.99f || face.y<606 || face.y>609 ||
        (face.x>-1684 && face.x<-1675) || mixBits(lot.seed^0x93ca1u)%6==0) return false;
    const bool auction=face.x>-1675, ice=face.x>-1695 && !auction;
    const bool rice=face.x<-1695 && face.x>-1706;
    const bool broth=face.x<-1706 && face.x>-1718;
    const bool kitchen=rice || broth;
    const float half=.5f*lot.size.y;
    const unsigned layout=mixBits(lot.seed^0xe09a37u);
    const float side=layout&1 ? -1.f : 1.f;
    // Keep the pedestrian system's original door and three-metre bay grid.
    const float shift=half==6 ? ((layout&256) ? 1.5f : -1.5f) : 0;
    const float door=shift+(half==3 ? -side*1.5f : (layout&8) ? -side*3 : 0);
    const float counterY=side*(half-1.5f);
    const RGB red=finish(Zone::Lantern);
    const RGB paint=auction ? 0x174457 : ice ? 0x206764 : kitchen ? 0x822e22 :
                    half>3 ? 0x243449 : side<0 ? 0x315c64 : 0x74262a;
    const RGB tube=kitchen ? 0xffba62 : ice ? 0x65f2ff : ivory;
    const RGB light=shopLight(Zone::Lantern,10);
    Geo g{out.mesh,pose({face,lot.base.z},lot.yaw)};
    if (detail>=2) {
        front(g,.24f,0,3.59f,2*half-2,.72f,lit(mixColor(paint,tube,.55f),.96f));
        front(g,.23f,door,1.63f,2.3f,2.36f,lit(light,1.02f));
        return true;
    }

    if (auction) {
        lanternHoist(g,detail);
        cornerShop(out,city,lot,1,10,paint,false,(1u<<10)|(1u<<9),detail);
    }
    canopy(g,half,Zone::Lantern,light,tube,false,paint,lot.seed,detail);
    const float lanternY=half-.53f;
    lanternFloat(g.local({1.93f,side*lanternY,2.84f}),kitchen ? ivory : 0xff4325,detail);
    if (auction || half==6)
        lanternFloat(g.local({1.93f,-side*lanternY,2.94f}),auction ? 0xff4325 : 0xffa533,detail);
    const float span=std::min(6.f,2*half-2.f);
    if (detail) {
        shopBlock(g,1.06f,0,-.38f,1.04f,2*half,4.33f,anodized);
        front(g,1.08f,0,3.59f,span,.72f,lit(mixColor(paint,tube,.55f),.96f));
        front(g,1.076f,0,1.84f,2*half,.12f,tidePaint);
    } else {
        const std::string_view name=auction ? "FISH AUCTION" : ice ? "FLAKE ICE" :
            rice ? "BREAM & RICE" : broth ? "FISH BROTH" : half==6 ? "DAY BOATS" :
            side<0 ? "HAKE" : "SABLE COD";
        fascia(g.local({0,0,3.59f}),Zone::Lantern,span,0,false,false,ice || rice,tube,name,paint);
        Geo entry=g.local({0,door,0});
        entrance(entry,Zone::Lantern,false,light,false,tube,10,lacquer(red));
        // The old market apron is a step below the six-metre datum.
        shopBlock(entry,1.46f,0,-.42f,.25f,2.37f,.37f,stone);
    }
    for (float y=1.5f-half;y<half;y+=3.f) {
        Geo bay=g.local({0,y,0});
        const bool stall=y==counterY;
        const bool gate=y!=door && !stall && (ice || (half==6 && y<-3));
        const bool food=kitchen && !stall && !gate && y!=door;
        const int room=food ? (rice ? 6 : 8) : 10;
        if (detail) {
            if (gate) continue;
            bay.interior({1.09f,0,1.51f},read,y==door ? 9 : room,2.32f,2.58f,2.46f);
            if (y!=door) front(bay,1.10f,0,.54f,2.32f,1.25f,stall ? lit(0x84b2ba,.62f) : anodized);
            continue;
        }
        if (y==door) continue;
        shopBlock(bay,1.094f,0,-.42f,1.08f,2.704f,.43f,stone);
        if (gate) marketGate(bay,lacquer(red));
        else if (food) windowBay(bay,Zone::Lantern,light,false,false,room,lacquer(red),1,lot.seed);
        else {
            windowFrame(bay,Zone::Lantern,lacquer(red),nickel);
            bay.interior({.07f,0,1.53f},read,10,2.32f,2.62f,2.86f);
            if (auction && !stall) lanternWeighmaster(bay);
            else {
                const unsigned catchSeed=mixBits(lot.seed+unsigned(y+half));
                const bool cod=half==3 ? side>0 : (catchSeed&4)!=0;
                lanternIce(bay,catchSeed,rice ? "BREAM" : cod ? "COD" : "HAKE",!stall);
            }
        }
    }
    return true;
}

// A blade twists along its raised midrib. The two faces pick up different
// amounts of the grow light, even when seen end-on along Orbital Road.
void helixFronds(Geo g,float height,float spread,unsigned seed,int count) {
    Rng rng{seed};
    for (int i=0;i<count;++i) {
        float hand=i%2 ? -1.f : 1.f;
        float h=height*(i ? rng.range(.38f,.94f) : 1.f);
        float bend=spread*hand*(i ? rng.range(.46f,.92f) : .16f);
        float depth=rng.range(-.36f,.36f)*spread;
        float width=spread*rng.range(.13f,.24f);
        Geo leaf=g.local({0,bend*.12f,0},rng.range(-.54f,.54f));
        V3 knee{depth,bend*.32f,h*.42f},tip{depth*.63f,bend*.87f,h};
        V3 edge{width*.45f,width,h*.06f*hand};
        V3 rib=knee+V3{width*.84f,0,0};
        Mat green=lit(i%3 ? 0x40c98b : 0xafdc62,.58f);
        Mat teal=lit(i%3 ? 0x138b75 : 0x59b36a,.46f);
        leaf.tri({},knee+edge,rib,green);
        leaf.tri({},rib,knee-edge,teal);
        if (height<4) {
            leaf.tri(rib,knee+edge,tip,green);
            leaf.tri(knee-edge,rib,tip,teal);
            continue;
        }
        V3 curl{depth*.25f,bend*.94f,h*.76f};
        V3 fold=curl+V3{width*.53f,0,0};
        V3 lip{-.3f*width,.81f*width,-.032f*h*hand};
        leaf.quad(rib,knee+edge,curl+lip,fold,green);
        leaf.quad(knee-edge,rib,fold,curl-lip,teal);
        leaf.tri(fold,curl+lip,tip,green);
        leaf.tri(curl-lip,fold,tip,teal);
    }
}

// The sea pen is on the viewer's left, as on the archive across the road.
// The second pair of vessels at Orbital Rise houses the kelp collection.
void helixVessel(Geo g,float side,bool gauge,int detail) {
    float top=gauge ? 10.8f : (side>0 ? 12.6f : 8.7f);
    float level=gauge ? (side>0 ? 4.08f : 7.46f) : top*.58f;
    Mat lamp=lit(gauge && side<0 ? 0xff9253 : 0x65fff1,3.6f);
    Mat water=lit(gauge ? 0x107daa : 0x127c71,.77f);
    if (detail==2) {
        g.tube({0,0,0},{0,0,top},1.1f,water,6,false);
        g.tube({0,0,level-.11f},{0,0,level+.11f},1.17f,lamp,6,false);
        return;
    }
    int n=detail ? 8 : 16;
    g.cone({0,0,-.18f},{0,0,.71f},1.19f,1.05f,anodized,n);
    g.cone({0,0,top},{0,0,top+.65f},1.16f,.47f,nickel,n);
    // Reflective bent-glass cheeks and an illuminated rear half-shell.
    // Keep the sight glass open over the counterweight guides.
    for (int i=n/4;i<3*n/4;++i) {
        V3 a{dir(Tau*i/n)*1.04f,.69f},b{dir(Tau*(i+1)/n)*1.04f,.69f};
        V3 rise=Up*(top-.69f);
        g.quad(b,a,a+rise,b+rise,water);
        g.quad(a,b,b+rise,a+rise,glass(0x1c8491));
    }
    for (float hand : {-1.f,1.f}) {
        Geo cheek=g.local({},hand*Pi*.5f);
        V3 a{.89f,-.54f*hand,.69f},b{1.04f,0,.69f},rise=Up*(top-.69f);
        if (hand<0) std::swap(a,b);
        cheek.quad(a,b,b+rise,a+rise,glass(0x46d4db));
        cheek.quad(b,a,a+rise,b+rise,water);
        if (detail) continue;
        cheek.tube({.89f,-.54f*hand,.69f},{.89f,-.54f*hand,top},.049f,nickel,5,false);
        front(cheek,.944f,-.54f*hand,top*.48f,.046f,top*.62f,lit(0x96ffff,1.76f));
        cheek.tube({.88f,.51f*hand,.69f},{.88f,.51f*hand,top},.055f,lit(0x7ffff8,2.4f),5,false);
    }
    for (float z : {.74f,level,top-.08f}) {
        if (!detail) {
            g.cone({0,0,z-.14f},{0,0,z-.06f},1.02f,1.17f,anodized,n,false);
            g.cone({0,0,z+.06f},{0,0,z+.14f},1.17f,1.02f,nickel,n,false);
        }
        g.tube({0,0,z-.06f},{0,0,z+.06f},detail ? 1.06f : 1.17f,lamp,n,false);
    }
    // Tie the tanks back into the laboratory at the transfer floor.
    if (!detail) {
        g.box({-1.16f,0,5.23f},{.74f,1.36f,.38f},anodized);
        g.tube({0,0,5.16f},{0,0,5.3f},1.05f,nickel,n,false);
    }
    if (!gauge) {
        helixFronds(g.local({0,0,.71f}),top-1.14f,.87f,side>0 ? 183u : 226u,detail ? 4 : 10);
        if (detail) return;
        for (float z : {top*.29f,top*.79f})
            g.tube({0,0,z},{0,0,z+.081f},1.065f,nickel,n,false);
        return;
    }
    for (float hand : {-1.f,1.f})
        g.tube({0,hand*.55f,.71f},{0,hand*.55f,top},.065f,nickel,detail?3:6,false);
    g.tube({0,0,level-.85f},{0,0,level+.85f},.61f,
           lit(side>0 ? 0x357dcc : 0xc45431,.79f),n);
    g.tube({0,0,level+.85f},{0,0,top},.043f,brass,5,false);
    if (detail) return;
    for (float z : {level-.78f,level+.66f})
        g.tube({0,0,z},{0,0,z+.12f},.64f,nickel,n,false);
    stile(g,.58f,.80f,side*.79f,.32f,.67f,top,shadow);
    for (int i=0;i<38;++i)
        front(g,.81f,side*.79f,1.f+.25f*i,i%4 ? .14f : .29f,i%4 ? .031f : .072f,lit(ivory,1.6f));
    shopBlock(g,.665f,0,level+.17f,.25f,1.05f,.38f,shadow);
    lettering(g,{.677f,0,level+.36f},side>0 ? "SEA" : "BASIN",.31f,lit(ivory,2.4f));
}

// Specimens sit between the reflective transom and the real sill. Vary
// the growing height and bench spacing with the use of each room.
void helixBench(Geo bay,float width,bool farm,bool supply,unsigned seed,int detail) {
    float w=width-.33f;
    float sill=supply ? .78f : .4f;
    float head=width<=3.f ? 2.41f : farm ? 3.56f : 2.98f;
    Mat light=lit(farm ? 0x7cefc5 : 0x60d9ed,2.3f);
    bay.interior({.056f,0,(sill+head)*.5f},read,supply?1:12,w,head-sill,farm?1.52f:2.23f);
    if (detail) {
        front(bay,1.12f,0,sill*.5f,w,sill,stone);
        front(bay,1.13f,0,head-.07f,w,.14f,light);
        front(bay,1.12f,0,head+.19f,w,.38f,glass());
        if (!supply) {
            for (float s : {-1.f,1.f})
                front(bay,.65f,s*w*.22f,(head+sill)*.5f-.08f,.55f,head-sill-.16f,lit(farm?0x36af73:0x2cabb9,.85f));
        }
        return;
    }
    shopBlock(bay,1.14f,0,-.18f,1.13f,w,sill+.18f,stone);
    front(bay,1.15f,0,sill-.089f,w,.11f,nickel);
    for (float s : {-1.f,1.f})
        stile(bay,.01f,1.16f,s*(w*.5f+.065f),.13f,-.16f,head+.44f,anodized);
    front(bay,1.06f,0,head+.18f,w,.36f,glass(0x297581));
    transom(bay,.97f,1.17f,w,head,nickel);
    bay.box({.58f,0,head+.4f},{1.18f,w,.08f},anodized);
    if (farm && width>3.f) transom(bay,.27f,.91f,w,head-.035f,anodized);
    front(bay,1.18f,0,head-.02f,w*.89f,.044f,light);
    const int count=std::max(2,int(w/(supply ? 1.4f : 1.66f)));
    Rng rng{seed};
    for (int i=0;i<count;++i) {
        float pitch=w/count;
        float y=(i+.5f)*pitch-w*.5f;
        Geo pot=bay.local({.59f,y,sill});
        if (supply) {
            bool flask=(seed+i)%3==0;
            float h=flask ? .66f : rng.range(.64f,1.12f);
            float r=flask ? .34f : rng.range(.13f,.23f);
            float neck=flask ? .088f : r*.69f;
            float top=h+(flask ? .52f : .26f);
            Mat vial=glass(flask ? 0x84dbe4 : 0x489697);
            pot.tube({},{0,0,.24f},r,lit((i+seed)%2 ? 0xd79145 : 0x32d4bd,.84f),8,false);
            pot.cone({0,0,.24f},{0,0,h},r,neck,vial,8,false);
            pot.tube({0,0,h},{0,0,top},neck,vial,8,false);
            pot.tube({0,0,top},{0,0,top+.10f},neck+.018f,brass,6);
            continue;
        }
        if (i && i%2==0) stile(bay,1.06f,1.15f,y-pitch*.5f,.053f,sill,head,nickel);
        float h=rng.range(1.12f,head-sill-.39f);
        float r=std::min(.45f,pitch*.32f);
        pot.cone({},{0,0,.26f},r*.84f,r,anodized,8);
        pot.tube({0,0,.19f},{0,0,.25f},r+.01f,light,8,false);
        if (farm && i%2 && width>3.f) {
            pot.tube({0,0,.26f},{0,0,head-sill},.22f,glass(0x297c75),8,false);
            for (int k=0;k<5;++k) {
                float z=.39f+k*.57f;
                pot.tube({0,0,z},{0,0,z+.15f},.235f,lit(0x9de569,1.13f),8,false);
            }
        } else if (farm || (i+seed)%2) {
            helixFronds(pot.local({0,0,.26f}),h,r*1.28f,rng.next(),6);
        } else {
            pot.tube({0,0,.26f},{0,0,h},r*.79f,glass(0x2ab8cc),8,false);
            pot.cone({0,0,h},{0,0,h+.12f},r*.84f,r*.6f,nickel,8);
            pot.tube({0,0,h-.12f},{0,0,h-.04f},r*.81f,light,8,false);
            for (int k=0;k<6;++k)
                front(pot,r*.8f+.006f,0,.4f+k*.13f,k%3 ? .08f : .19f,.018f,lit(ivory,1.f));
        }
    }
}

bool helixGallery(Tile& out,const City& city,const Lot& lot,int detail) {
    // Only the two blocks around the archive and the broad frontages on
    // the approach to Gauge. Keep the cross streets and branded leases.
    if (lot.use!=Lot::Use::Building || lot.size.y<27 || lot.base.x<1200 || lot.base.x>2100) return false;
    Frame face=pose(lot.base,lot.yaw);
    face.origin+=face.x*(lot.size.x*.5f);
    float x=face.origin.x;
    if (std::abs(face.x.y)<.99f || std::abs(face.origin.y+660)>20 ||
        (x>=1800 && (lot.size.y<42 || face.x.y>0))) return false;
    if (mixBits(lot.seed^0x9d505u)%25==0 || mixBits(lot.seed^0x93ca1u)%6==0) return false;

    // Keep the three-metre grid shared with the walkers and the door step.
    unsigned layout=mixBits(lot.seed^0xe09a37u);
    float extra=(lot.size.y-9)*.5f;
    int spare=int(extra*2/3),reserve=spare/3;
    float shift=3.f*(reserve+(layout>>8)%(spare-2*reserve+1))-extra;
    float hand=(layout&1) ? 1.f : -1.f;
    float door=shift+((layout&8) ? 3*hand : 0.f);
    Geo g=Geo{out.mesh,face}.local({0,door,0});
    bool gauge=x>1320 && x<1400;
    bool house=x>2000;
    bool tall=gauge || house;
    if (tall && (std::abs(door)+6.12f>lot.size.y*.5f || layout%5==0)) return false;
    bool farm=house || (!gauge && (x<1260 || (x>1500 && x<1650 && face.x.y>0)));
    bool supply=!tall && !farm && (face.x.y<0 || x>1710);
    RGB glow=farm ? 0x76edbc : 0x68e6f5;
    if (tall)
        for (float side : {-1.f,1.f})
            helixVessel(g.local({1.35f,side*4.65f,0}),side,gauge,detail);
    if (detail==2) {
        front(g,.24f,0,3.56f,5.8f,.72f,lit(glow,.94f));
        front(g,.23f,0,1.63f,2.3f,2.36f,lit(0xbde5ef,1.f));
        return true;
    }
    if (lot.streetSides[0] || lot.streetSides[1]) campusCorner(g,city,lot,door,1.48f,detail);
    if (!detail) entrance(g,Zone::Helix,false,0xbde5ef,false,glow,12,anodized);
    else {
        g.interior({.19f,0,1.46f},read,1,2.18f,2.18f,1.92f);
        front(g,.25f,0,1.46f,.078f,2.18f,anodized);
        front(g,.20f,0,2.68f,2.18f,.12f,lit(0xbde5ef,3));
    }
    g.box({.88f,0,3.45f},{1.78f,6.42f,1.2f},anodized);
    front(g,1.78f,0,3.51f,6.28f,.89f,supply ? lit(0xbde5ef,1.2f) : shadow);
    if (!detail) {
        std::string_view title=gauge ? "LANTERN FEED" : house ? "KELP HOUSE" :
            farm ? (x<1260 ? "ALGAL BANK" : x<1560 ? "NURSERY" : "SEA GRASS") :
            supply ? (x<1400 ? "LAB GLASS" : x<1650 ? "LAB SUPPLY" : x<1700 ? "REAGENTS" :
                      x<1800 ? "VIALS" : "FIELD LAB") :
            x<1400 ? "SPECIMENS" : "SAMPLE RETURN";
        signText(g,{1.798f,0,3.51f},title,5.91f,.78f,supply ? shadow : lit(glow,3.55f));
        if (tall) {
            for (float side : {-1.f,1.f}) {
                Geo jamb=g.local({0,side*2.29f,0});
                shopBlock(jamb,1.055f,0,-.15f,1.04f,1.9f,.56f,stone);
                front(jamb,.19f,0,1.63f,1.9f,2.44f,glass(0x287384));
                for (int i=-2;i<=2;++i)
                    stile(jamb,.18f,.89f,i*.38f,.061f,.41f,2.85f,nickel);
                front(jamb,1.068f,0,.29f,1.74f,.048f,lit(glow,2.38f));
            }
        }
        if (gauge) {
            // Both sensor leads disappear into the warm market lamp test bar.
            for (float side : {-1.f,1.f}) {
                g.tube({1.56f,side*3.84f,3.01f},{1.56f,side*3.2f,3.01f},.085f,brass,8,false);
                front(g,1.79f,side*2.2f,2.98f,2.f,.059f,lit(side>0?0x65fff1:0xff9253,2.8f));
            }
            for (int j=-1;j<=1;++j) {
                g.box({1.78f,.85f*j,2.98f},{.31f,.77f,.21f},nickel);
                g.box({1.82f,.85f*j,2.92f},{.29f,.63f,.13f},lit(0xffbc79,3.7f));
            }
        } else front(g,1.79f,0,2.96f,5.86f,.053f,lit(ivory,2.2f));
    } else front(g,1.798f,0,3.51f,5.8f,.72f,lit(glow,.94f));

    unsigned seen=(1u<<12)|(1u<<1);
    for (float side : {-1.f,1.f}) {
        if (!tall) {
            Geo window=g.local({0,side*3.f,0});
            if (layout%5==0 && side==((layout&8) ? -hand : hand)) {
                if (detail) front(window,.62f,0,1.42f,2.46f,2.84f,anodized);
                else rollerDoor(window,3,Zone::Helix,false);
            } else helixBench(window,3.f,farm,supply,lot.seed+(side>0),detail);
        }
        float start=tall ? 6.12f : 4.54f;
        float span=lot.size.y*.5f-side*door-start-.67f;
        if (span<3.f) continue;
        int bays=std::max(1,int(std::round(span/7.f)));
        float pitch=span/bays;
        for (int i=0;i<bays;++i) {
            Geo room=g.local({0,side*(start+(i+.5f)*pitch),0});
            unsigned seed=mixBits(lot.seed+2*i+(side>0));
            if ((i+(side>0)+(lot.seed&1))%2)
                wingBay(room,city,pitch,Zone::Helix,seed,Lounge,seen,false,false,false,detail);
            else helixBench(room,pitch,farm,supply,seed,detail);
        }
    }
    return true;
}

// Crown Approach, between the Crest skywalk and the Saltglass entrance.
constexpr Mat boxesWine=lacquer(0x48132c);
constexpr Mat boxesPearl=lit(ivory,4.8f);
constexpr Mat boxesRuby=lit(0xff3159,5.2f);

// The letters face both traffic streams. The spine runs through the stepped
// cap and ties back to the recessed office wall, half a metre behind the shop.
void boxesBlade(Geo g,std::string_view word,float pitch,Mat neon,int detail) {
    const float rise=pitch*word.size(),reach=2.32f*pitch;
    const float mid=rise*.5f;
    for (float z : {.32f*pitch,rise-.32f*pitch})
        g.box({(reach-.56f)*.5f,0,z},{reach+.56f,.21f,.21f},brass);
    Geo blade=g.local({reach,0,0});
    blade.box({0,0,mid},{pitch*1.32f,.42f,rise+.21f},boxesWine);
    for (float side : {-1.f,1.f}) {
        Geo panel=blade.local({0,.217f*side,0},side*Pi*.5f);
        for (unsigned i=0;i<word.size();++i)
            lettering(panel,{.009f,0,rise-(i+.5f)*pitch},word.substr(i,1),pitch*1.06f,boxesPearl);
        front(panel,.008f,side*pitch*.57f,mid,.065f,rise,neon);
        if (!detail) front(panel,.008f,-side*pitch*.57f,mid,.05f,rise,brass);
    }
    front(blade,pitch*.66f+.012f,0,mid,.23f,rise,neon);
    if (detail) {
        blade.box({0,0,rise+.26f*pitch},{pitch,.45f,.54f*pitch},neon);
        return;
    }
    for (int i=0;i<3;++i)
        blade.box({0,0,rise+pitch*(.12f+.23f*i)},{pitch*(1.45f-.48f*i),.5f,.23f*pitch},i==1 ? neon : brass);
}

// The broad cabinet folds back at both ends. Close each facet back to
// the wall so the roof from a skywalk and the lit soffit from a car agree.
void boxesMarquee(Geo g,int detail) {
    constexpr V2 edge[]={{1.32f,-9.55f},{5.12f,-4.58f},{5.12f,4.58f},{1.32f,9.55f}};
    for (int i=0;i<3;++i) {
        V2 a=edge[i],b=edge[i+1];
        float w=len(b-a);
        Geo face=g.local({(a+b)*.5f,0},heading(b-a)-Pi*.5f);
        front(face,0,0,4.14f,w,1.8f,boxesWine);
        g.quad({-.54f,a.y,5.04f},{a,5.04f},{b,5.04f},{-.54f,b.y,5.04f},anodized);
        g.quad({-.02f,b.y,3.24f},{b,3.24f},{a,3.24f},{-.02f,a.y,3.24f},brass);
        signText(face,{.035f,0,4.14f},"SEVEN NIGHTS",w-.48f,1.14f,boxesPearl);
        for (float z : {3.36f,4.92f}) {
            front(face,.014f,0,z,w,.095f,boxesRuby);
            if (detail) continue;
            float line=z<4 ? 3.51f : 4.77f;
            face.box({.025f,0,line},{.105f,w,.115f},brass);
            int count=int(w/.24f);
            for (int j=0;j<count;++j)
                front(face,.085f,((j+.5f)/count-.5f)*w,line,.085f,.085f,boxesPearl);
        }
        if (!detail) for (float t : {.22f,.51f,.8f}) {
            V2 p=lerp(a,b,t);
            g.quad({.98f,p.y+.056f,3.23f},{p.x-.22f,p.y+.056f,3.23f},
                   {p.x-.22f,p.y-.056f,3.23f},{.98f,p.y-.056f,3.23f},boxesPearl);
        }
    }
    for (float s : {-1.f,1.f}) {
        Geo end=g.local({.39f,s*9.55f,0},s*Pi*.5f);
        front(end,0,0,4.14f,1.86f,1.80f,boxesWine);
        for (float z : {3.36f,4.92f}) front(end,.01f,0,z,1.86f,.095f,boxesRuby);
    }
    boxesBlade(g.local({0,0,5.11f}),"CINEMA",1.34f,boxesRuby,detail);
    // A pair of seven-reed fanlights flares out behind the blade.
    for (float s : {-1.f,1.f}) for (int i=0;i<7;++i) {
        float y=s*(.48f+i*.92f),top=12.9f-i*1.04f,x=1.33f-i*.14f;
        if (detail) {
            stile(g,-.54f,x,y,.6f,5.04f,top,i%2 ? boxesRuby : brass);
            continue;
        }
        shopBlock(g,x,y,5.04f,x+.54f,.87f,top-5.04f,boxesWine);
        front(g,x+.012f,y,(top+5.04f)*.5f,.42f,top-5.04f,brass);
        front(g,x+.022f,y,(top+5.04f)*.5f,.125f,top-5.38f,i%2 ? boxesRuby : boxesPearl);
        g.beam({x+.025f,y,top-.16f},{x+.025f,y+s*.38f,top-.60f},.075f,.20f,brass);
    }
}

void boxesTickets(Geo g,int detail) {
    shopBlock(g,1.14f,0,-.15f,1.13f,2.34f,1.19f,boxesWine);
    shopBlock(g,1.31f,0,1.04f,1.30f,2.53f,.10f,brass);
    shopBlock(g,1.24f,0,2.18f,1.23f,2.54f,.59f,boxesWine);
    lettering(g,{1.26f,0,2.48f},"TICKETS",.41f,boxesPearl);
    g.interior({.08f,0,1.66f},read,3,2.31f,1.04f,2.2f);
    for (float s : {-1.f,1.f})
        stile(g,.06f,1.14f,s*1.105f,.13f,1.14f,2.18f,brass);
    if (detail) return;
    transom(g,.1f,1.18f,2.1f,2.12f,boxesPearl);
    for (int i=-4;i<=4;++i) front(g,1.16f,i*.23f,.51f,.031f,.85f,brass);
    for (float s : {-1.f,1.f}) {
        stile(g,.9f,1.03f,s*.56f,.045f,1.14f,2.18f,brass);
        shopBlock(g,.92f,s*.78f,1.14f,.32f,.33f,.21f,shadow);
        front(g,.93f,s*.78f,1.27f,.28f,.09f,boxesRuby);
    }
    // Brass pass-through tray and the last pair of stubs under the glass.
    shopBlock(g,1.28f,0,1.14f,.42f,.78f,.032f,shadow);
    for (float y : {-.13f,.13f}) g.box({1.14f,y,1.178f},{.12f,.21f,.012f},ivory);
}

// Gathered velvet at the outer jambs. The folds open toward the tables.
void boxesSalon(Geo g,float width,RGB lamp,unsigned seed,int detail) {
    // Only the deep apron opposite the hotel has room for the full spill.
    const bool plaza=!detail && g.frame.x.y>.99f;
    const int panes=width>6.f ? 2 : 1;
    for (int i=0;i<panes;++i)
        g.interior({.06f,((i+.5f)/panes-.5f)*width,1.68f},read,i ? 7 : 4,width/panes,2.56f,2.15f,plaza);
    if (detail) {
        front(g,.76f,0,.3f,width,.85f,boxesWine);
        front(g,.81f,0,2.75f,width,.13f,lit(lamp,2.8f));
        return;
    }
    reveal(g,width,.95f,lamp,seed);
    // Use the lounge banquette with individual table lamps beside the curtain.
    lounge(g,width,panes,lamp,lamp,false,(seed&0x7fff)|(2u<<15),4,Zone::Crown);
    for (float s : {-1.f,1.f}) {
        Geo end=g.local({0,s*width*.5f,0});
        for (int i=0;i<6;++i) {
            auto fold=[&](int j,float h,float spread) {
                return V3{j%2 ? .95f : .86f,-s*(.015f+j*spread),h};
            };
            int a=s>0 ? i+1 : i,b=s>0 ? i : i+1;
            end.quad(fold(a,.40f,.098f),fold(b,.40f,.098f),fold(b,2.92f,.156f),fold(a,2.92f,.156f),
                     i%2 ? boxesWine : lit(0xae2043,.46f));
        }
        front(end,.963f,-s*.36f,1.25f,.70f,.063f,brass);
    }
}

void boxesCinema(Geo g,unsigned seed,int detail) {
    if (detail>=2) {
        g.box({2.31f,0,4.14f},{5.62f,10,1.8f},lit(0xc94356,1.25f));
        g.box({3.11f,0,9.5f},{1.77f,.42f,9.f},lit(0xff614c,1.8f));
        return;
    }
    boxesMarquee(g,detail);
    if (detail) {
        front(g,1.14f,0,1.41f,2.34f,2.82f,boxesWine);
        front(g,1.16f,0,1.65f,2.14f,.98f,lit(ivory,1.2f));
    } else boxesTickets(g,detail);
    g.box({.59f,0,3.005f},{1.2f,19.1f,.47f},boxesWine);
    front(g,1.21f,0,3.06f,18.96f,.085f,boxesPearl);
    for (float s : {-1.f,1.f}) {
        Geo door=g.local({0,s*2.96f,0});
        if (!detail) entrance(door,Zone::Crown,false,ivory,false,ivory,4,brass);
        else door.interior({.19f,0,1.46f},read,7,2.18f,2.18f,1.92f);
        boxesSalon(g.local({0,7.05f*s,0}),4.6f,ivory,seed,detail);
        shopBlock(g,1.23f,s*4.47f,-.15f,1.22f,.44f,3.39f,brass);
        front(g,1.25f,s*4.47f,1.65f,.16f,2.54f,boxesRuby);
        shopBlock(g,1.02f,s*1.46f,-.15f,1.f,.3f,2.93f,brass);
        for (int i=0;i<3;++i) {
            float y=s*(9.9f+i*.59f),h=7.34f-i*1.28f,x=1.26f-.31f*i;
            if (detail) {
                front(g,x,y,h*.5f,.38f,h,i==1 ? boxesPearl : boxesRuby);
                continue;
            }
            shopBlock(g,x,y,-.15f,x+.54f,.57f,h+.15f,boxesWine);
            front(g,x+.015f,y,h*.5f,.32f,h-.46f,brass);
            front(g,x+.026f,y,h*.5f,.11f,h-.78f,i==1 ? boxesPearl : boxesRuby);
        }
        if (detail) continue;
        // Carpet runners finish at the first tread. Sag the ropes clear of both leaves.
        door.quad({1.34f,-1.1f,.012f},{2.36f,-1.1f,.012f},{2.36f,1.1f,.012f},
                  {1.34f,1.1f,.012f},rubber(0x811732));
        for (float y : {-1.22f,1.22f}) {
            for (float x : {1.45f,2.26f}) {
                door.cone({x,y,-.05f},{x,y,.09f},.135f,.049f,brass,8,false);
                door.tube({x,y,.08f},{x,y,.94f},.034f,brass,6,false);
                door.cone({x,y,.91f},{x,y,1.01f},.064f,.044f,brass,6);
            }
            for (float x : {1.45f,2.26f})
                door.tube({x,y,.91f},{1.855f,y,.77f},.036f,boxesWine,5,false);
        }
    }
}

// Each fluted ray folds back into its neighbor. The dark returns and the
// lit leading edges trade places as the driver passes the supper club.
void boxesShell(Geo g,Mat neon,int detail) {
    auto rim=[](int i) {
        float angle=i*Pi/18.f;
        return V3{i%2 ? .88f : .27f,3.82f*std::cos(angle),2.73f*std::sin(angle)};
    };
    for (int i=0;i<18;++i) {
        V3 a=rim(i),b=rim(i+1);
        g.tri({},a,b,i%2 ? brass : boxesWine);
        g.quad(a,{-.59f,a.y,a.z},{-.59f,b.y,b.z},b,brass);
        if (i%2 && !detail) g.beam({},a,.053f,.063f,neon);
    }
}

void boxesClub(Geo g,float width,std::string_view name,std::string_view blade,RGB color,
               float offset,unsigned seed,int detail) {
    const float half=width*.5f;
    const bool tickets=name=="BOX OFFICE";
    const bool jazz=blade=="JAZZ";
    const bool supper=name=="TIDE SUPPER CLUB";
    const bool swim=name=="NIGHT SWIM";
    const Mat neon=lit(color,4.6f);
    const Mat enamel=jazz || tickets ? boxesWine : lacquer(mixColor(0x151321,color,.16f));
    const float reach=jazz ? 3.22f : 1.49f+.29f*(seed%4);
    if (detail>=2) {
        front(g,.24f,0,3.64f,width-.36f,.56f,lit(color,1.1f));
        front(g,.22f,offset,1.48f,2.32f,2.48f,lit(ivory,1.25f));
        return;
    }
    Geo door=g.local({0,offset,0});
    if (detail) door.interior({.19f,0,1.46f},read,7,2.18f,2.18f,1.92f);
    else entrance(door,Zone::Crown,false,ivory,false,color,4,enamel);
    g.box({.54f,0,2.92f},{1.11f,width,.28f},enamel);
    g.box({reach*.5f,0,3.16f},{reach,width,.28f},brass);
    const float span=std::min(width-3.16f,5.2f+.52f*name.size());
    g.box({(reach-.1f)*.5f,0,3.88f},{reach-.1f,span,1.2f},enamel);
    signText(g,{reach-.074f,0,3.88f},name,span-.5f,1.01f,neon);
    front(g,reach+.012f,0,3.16f,width,.087f,neon);
    if (supper) boxesShell(g.local({.04f,0,4.47f}),neon,detail);
    if (swim) {
        // A brass porthole carried above the outer bay, readable from both approaches.
        Geo port=g.local({1.51f,half-1.25f,5.55f});
        port.box({-1.01f,0,0},{2.08f,.18f,.21f},brass);
        int sides=detail ? 10 : 20;
        port.tube({0,-.15f,0},{0,.15f,0},1.18f,neon,sides);
        for (float s : {-1.f,1.f}) {
            Geo face=port.local({0,s*.16f,0},s*Pi*.5f);
            for (int i=0;i<sides;++i) {
                V2 a=dir(Tau*i/sides)*1.035f,b=dir(Tau*(i+1)/sides)*1.035f;
                face.tri({},{0,a.x,a.y},{0,b.x,b.y},enamel);
            }
            lettering(face,{.015f,0,0},"BAR",.79f,boxesPearl);
        }
    } else if (!blade.empty()) {
        boxesBlade(g.local({0,-half+.49f,3.34f}),blade,jazz ? 1.19f : .88f,neon,detail);
    }
    for (float s : {-1.f,1.f}) {
        float w=half-s*offset-2.36f;
        Geo wing=g.local({0,offset+s*(1.81f+w*.5f),0});
        if (tickets) {
            if (s>0) boxesTickets(wing,detail);
            else if (!detail) rollerDoor(wing,w,Zone::Crown,false);
            else front(wing,.6f,0,1.4f,w-.64f,2.8f,anodized);
        } else boxesSalon(wing,w,shopLight(Zone::Crown,seed&1 ? 4 : 7),seed+(s>0),detail);
        for (float y : {offset+s*1.54f,s*(half-.21f)}) {
            if (detail) {
                front(g,1.12f,y,1.5f,.23f,3.f,neon);
                continue;
            }
            shopBlock(g,1.12f,y,-.18f,1.11f,.38f,3.20f,enamel);
            front(g,1.14f,y,1.58f,.095f,2.57f,neon);
        }
        if (supper || swim) {
            int bands=swim ? 3 : 2;
            for (int i=0;i<bands;++i) {
                float l=(half-span*.5f)*(.97f-.24f*i);
                float z=3.53f+i*.32f;
                g.box({.62f,s*(span+l)*.5f,z},{1.3f,l,.23f},enamel);
                front(g,1.29f,s*(span+l)*.5f,z,l,.081f,neon);
            }
        }
        const int count=jazz ? 6 : (tickets || blade=="LIVE") ? 1 : (swim || supper) ? 0 : 3;
        for (int i=0;i<count;++i) {
            float t=float(i)/count;
            float y=s*(span*.5f+.24f+t*(half-span*.5f-1.06f));
            float h=jazz ? 3.91f-2.68f*t : count==1 ? 1.42f : .5f+1.47f*t;
            float x=reach-.28f-.62f*t;
            if (detail) {
                front(g,x,y,3.30f+h*.5f,.23f,h,neon);
                continue;
            }
            shopBlock(g,x,y,3.30f,x+.54f,.37f,h,enamel);
            front(g,x+.015f,y,3.30f+h*.5f,.11f,h-.14f,i%2 ? boxesPearl : neon);
        }
        if (!detail) {
            Geo end=g.local({reach*.5f,s*half,3.16f},s*Pi*.5f);
            front(end,.015f,0,0,reach,.087f,neon);
            for (int i=1;i<=4;++i) {
                float y=half*i*.19f;
                g.quad({1.13f,s*y+.065f,3.01f},{reach-.1f,s*y+.065f,3.01f},
                       {reach-.1f,s*y-.065f,3.01f},{1.13f,s*y-.065f,3.01f},boxesPearl);
            }
        }
    }
}

bool boxesFrontage(Tile& out,const City&,const Lot& lot,int detail) {
    if (lot.base.x<-1642 || lot.base.x>-1520 || lot.base.y<-480 || lot.base.y>-370) return false;
    Frame wall=pose(lot.base,lot.yaw).compose(pose({lot.size.x*.5f,0,0},0));
    const float x=wall.origin.x,y=wall.origin.y;
    Geo g{out.mesh,wall};
    // The low line of fifteen-metre shops ends just before the hotel.
    if (wall.x.y<-.99f && y>-408 && y<-406 && x>-1600 && x<-1550 && lot.size.y==15) {
        if (x<-1586) boxesClub(g,13.8f,"CLOSING BELL","LIVE",0xff597e,-1.36f,lot.seed,detail);
        else if (x<-1570) boxesClub(g,13.8f,"BOX OFFICE","",ivory,0,lot.seed,detail);
        else boxesClub(g,13.8f,"NIGHT SWIM","",0x71edee,1.55f,lot.seed,detail);
        return true;
    }
    if (wall.x.y<.99f || y<-438 || y>-434) return false;
    if (lot.size.y==21 && x<-1620)
        boxesClub(g,19.8f,"VELVET CURRENT","JAZZ",0xff5781,1.31f,lot.seed,detail);
    else if (lot.size.y==24 && x>-1585 && x<-1560)
        boxesCinema(g,lot.seed,detail);
    else if (lot.size.y==39 && x>-1550) {
        boxesClub(g.local({0,8.9f,0}),20,"TIDE SUPPER CLUB","",0xffbd64,-1.95f,lot.seed,detail);
        boxesClub(g.local({0,-10.1f,0}),17.6f,"LOW NOTE","BAR",0xcf95ff,2.08f,lot.seed,detail);
    } else return false;
    return true;
}

// Seawall's runners are parked in their split casings for overhaul. The
// raised leading edge sweeps back into a much deeper, cupped copper vane.
void breakwaterRunner(Geo g,float r,float phase,int detail) {
    const int n=detail ? 12 : 32;
    auto rim=[&](float a,float radius,float x) {
        V2 p=dir(a)*(r*radius);
        return V3{x,p.x,p.y};
    };
    constexpr Mat copper{0xde8448,.32f,.52f,.31f};
    constexpr Mat edge{0xffbc70,.32f,.51f,.58f};
    constexpr Mat liner=lit(0x7fe5df,1.65f);
    // The cool inspection light sits behind the blades, inside the bell mouth.
    for (int i=0;i<n;++i) {
        float a=Tau*i/n,b=i+1==n ? 0.f : Tau*(i+1)/n;
        auto band=[&](float outer,float nose,float inner,float back,Mat m) {
            g.quad(rim(a,outer,nose),rim(b,outer,nose),rim(b,inner,back),rim(a,inner,back),m);
        };
        band(.86f,.96f,.81f,.08f,liner);
        if (detail) continue;
        band(1,.91f,.86f,.96f,anodized);
        band(1,.02f,1,.91f,steel(0x374346));
        band(.97f,.932f,.95f,.939f,nickel);
        if (i%4==0) {
            V3 bolt=rim(a,.911f,.925f);
            g.tube(bolt,bolt+V3{.068f,0,0},.051f,brass,6);
        }
    }
    for (int i=0;i<6;++i) {
        const float a=phase+i*Tau/6;
        V3 root=rim(a+.12f,.165f,.64f),heel=rim(a+.92f,.165f,.32f);
        V3 leading=rim(a+.05f,.51f,.87f),trailing=rim(a+.74f,.51f,.32f);
        V3 tip=rim(a-.36f,.765f,.69f),end=rim(a+.17f,.787f,.38f);
        g.quad(root,leading,trailing,heel,copper);
        if (detail) {
            g.quad(leading,tip,end,trailing,edge);
            continue;
        }
        V3 lip=rim(a-.17f,.70f,.8f),back=rim(a+.42f,.746f,.33f);
        g.quad(leading,lip,back,trailing,copper);
        g.quad(lip,tip,end,back,edge);
        V3 drop{.11f,0,0};
        g.quad(root-drop,leading-drop,leading,root,edge);
        g.quad(leading-drop,lip-drop,lip,leading,edge);
        g.quad(lip-drop,tip-drop,tip,lip,brass);
        g.quad(tip-drop,end-drop,end,tip,copper);
    }
    g.cone({.05f,0,0},{.97f,0,0},.265f*r,.19f*r,brass,detail ? 6 : 12);
    if (!detail) {
        g.tube({.96f,0,0},{1.03f,0,0},.148f*r,shadow,12);
        g.cone({1.02f,0,0},{1.12f,0,0},.105f*r,.079f*r,nickel,6);
    }
}

void breakwaterHall(Geo g,float width,bool pair,int detail) {
    const float radius=pair ? 2.45f : 3.14f;
    const float head=radius*2+.67f;
    const float post=width*.5f-.36f;
    const Mat enamel=steel(0x255055,.49f);
    if (detail>=2) {
        front(g,.24f,0,head*.5f,width,head,shadow);
        front(g,.26f,0,head+.4f,width-.5f,.52f,lit(pair ? ivory : 0xe47a45,.92f));
        return;
    }
    shopBlock(g,.08f,0,-.09f,1.01f,width-.19f,head+.09f,shadow);
    for (int i=0;i<(pair ? 2 : 1);++i) {
        float y=pair ? (i ? -2.57f : 2.57f) : 0;
        shopBlock(g,1.04f,y,-.08f,1.04f,radius*1.43f,.62f,stone);
        breakwaterRunner(g.local({0,y,radius+.37f}),radius,i*.44f+.12f,detail);
    }
    for (float side : {-1.f,1.f}) {
        float y=post*side;
        shopBlock(g,1.01f,y,-.07f,1.02f,.38f,head+.07f,enamel);
        if (detail) continue;
        front(g,1.02f,y,head*.48f,.15f,head*.93f,nickel);
        shopBlock(g,1.13f,y,-.08f,1.14f,.63f,1.07f,stone);
        g.beam({.85f,y,head-1.55f},{.85f,y-1.44f*side,head},.23f,.23f,enamel);
        front(g,1.14f,y,.73f,.46f,.11f,lit(ivory,.9f));
    }
    g.box({.16f,0,head+.47f},{2.2f,width-.13f,.94f},pair ? enamel : steel(0xb24b26));
    if (pair) {
        if (!detail) mark(g,{1.28f,4.29f,head+.47f},.78f,Zone::Breakwater,lit(ivory,2));
        lettering(g,{1.28f,0,head+.47f},"WINCHWICK",.82f,lit(ivory,2.45f));
    }
    if (detail) return;
    for (float z : {head+.04f,head+.90f})
        g.box({1.31f,0,z},{.14f,width,.08f},nickel);
    for (float side : {-1.f,1.f})
        front(g,1.275f,side*post,head+.46f,.12f,.6f,lit(0xff7340,3.6f));
    if (pair) return;
    // The traveling lift is parked off the shaft centerline.
    g.box({1.44f,1.35f,head+.42f},{.42f,1.69f,.85f},anodized);
    for (float y : {.93f,1.77f}) {
        g.tube({1.47f,y,head-1.38f},{1.47f,y,head},.035f,nickel,5,false);
        front(g,1.66f,y,head+.42f,.46f,.10f,lit(ivory,3));
    }
    g.box({1.47f,1.35f,head-1.47f},{.36f,1.12f,.29f},brass);
    g.tube({1.46f,1.35f,head-1.56f},{1.46f,1.35f,head-1.9f},.073f,anodized,7);
    g.tube({1.47f,.83f,head-1.89f},{1.47f,1.87f,head-1.89f},.082f,nickel,8);
}

// At the handwheel end of the row a pair of exposed rams still pins the
// shutter. The interlock and its last rejected release share a single hood.
void breakwaterShutter(Geo g,float width,bool locked,unsigned seed,int detail) {
    const float w=width-(locked ? 1.65f : 1.f);
    const float head=locked ? 4.35f : 3.29f+.23f*(seed%4);
    const Mat curtain{locked ? 0xbc4023u : tint(0xc3502d,.72f+.10f*(seed%5)),.51f,.28f,.12f,Surface::Metal};
    const bool open=!locked && seed%3==2;
    const float lift=open ? 1.49f : 0;
    front(g,.16f,0,(head+lift)*.5f,w,head-lift,curtain);
    if (detail>=2) return;
    if (detail) front(g,.17f,0,head+.14f,width-.18f,.31f,anodized);
    else g.box({.4f,0,head+.14f},{.84f,width-.18f,.31f},anodized);
    const int panes=int(w/1.15f);
    if (open) {
        g.interior({.05f,0,lift*.5f},read,14,w,lift,2.28f);
        shopBlock(g,.81f,0,-.04f,.81f,w,.68f,steel(0x435962));
        if (!detail) {
            transom(g,.04f,.86f,w,.67f,nickel);
            shelfStock(g.local({0,w*.26f,0}),.705f,1.25f,14,seed);
            front(g,.82f,0,.47f,w-.25f,.047f,lit(ivory,1.3f));
        }
    } else if (!locked) {
        float z=1.76f+.12f*((seed>>4)%4);
        float pitch=(w-.54f)/panes;
        for (int i=0;i<panes;++i) {
            const float y=(i+.5f-panes*.5f)*pitch;
            if (!detail) front(g,.215f,y,z,pitch-.1f,.49f,shadow);
            front(g,.23f,y,z,pitch-.19f,.35f,lit(seed&2 ? 0xffcb89 : 0xa7dedf,1.33f));
        }
    }
    if (!detail) {
        for (float z=lift+.24f;z<head-.05f;z+=locked ? .53f : .24f) {
            front(g,.171f,0,z,w,.033f,shadow);
            g.quad({.20f,-w*.5f,z+.012f},{.20f,w*.5f,z+.012f},
                   {.16f,w*.5f,z+.052f},{.16f,-w*.5f,z+.052f},brass);
        }
        g.box({.23f,0,lift+.055f},{.24f,w,.19f},rubber());
    }
    for (float side : {-1.f,1.f}) {
        float y=side*(w*.5f+(locked ? .34f : .12f));
        if (detail) {
            front(g,.18f,y,head*.5f,locked ? .69f : .27f,head,anodized);
            continue;
        }
        shopBlock(g,.62f,y,-.06f,.64f,locked ? .69f : .27f,head+.06f,anodized);
        shopBlock(g,.86f,y,-.06f,.88f,locked ? .81f : .53f,1.01f,rubber());
        for (float z : {.55f,.77f}) front(g,.87f,y,z,.43f,.096f,lit(0xffc36e,.88f));
        if (!locked) continue;
        g.tube({.77f,y,.94f},{.77f,y,2.72f},.12f,nickel,8,false);
        g.tube({.77f,y,2.66f},{.77f,y,head},.215f,brass,10);
        for (float z : {2.7f,head-.11f})
            g.tube({.77f,y,z},{.77f,y,z+.10f},.25f,anodized,10);
    }
    if (!locked) return;
    g.box({.42f,0,1.22f},{.46f,w+.48f,.42f},anodized);
    front(g,.67f,0,1.22f,w-.22f,.096f,lit(0xff4c23,1.3f));
    g.box({.54f,0,3.76f},{.85f,3.46f,1.28f},shadow);
    for (float sign : {-1.f,1.f}) {
        float x=1.02f+sign*.006f;
        g.beam({x,.67f,3.76f-sign*.39f},{x,1.45f,3.76f+sign*.39f},.13f,.14f,lit(0xff381b,4.4f));
    }
    lettering(g,{.985f,-.50f,3.88f},"00:29",.55f,lit(ivory,1.94f));
    if (!detail) {
        lettering(g,{.985f,-.5f,3.38f},"RELEASE",.22f,brass);
        g.box({.59f,0,4.43f},{1.23f,3.64f,.1f},nickel);
    }
}

void breakwaterManifold(Geo g,float width,unsigned seed,float mainZ,int detail) {
    int count=std::clamp(int(width/1.82f),2,4);
    float pitch=(width-.67f)/count;
    const Mat pipe=steel(seed&1 ? 0x487879 : 0xac6339,.46f);
    front(g,.013f,0,1.77f,width-.26f,3.14f,shadow);
    if (detail) {
        front(g,.064f,0,.25f,width-.24f,.52f,stone);
        front(g,.064f,0,3.39f,width-.24f,.25f,anodized);
    } else {
        shopBlock(g,.83f,0,-.08f,.84f,width-.24f,.59f,stone);
        g.box({.39f,0,3.39f},{.8f,width-.24f,.25f},anodized);
        for (float y : {-.32f*width,.32f*width}) {
            g.tube({.35f,y,3.49f},{.35f,y,mainZ},.115f,pipe,7,false);
            g.box({.35f,y,3.62f},{.31f,.31f,.12f},brass);
        }
    }
    for (int i=0;i<count;++i) {
        const float y=(i+.5f-count*.5f)*pitch;
        const float z=1.56f+.32f*((seed>>i)&1);
        if (detail) {
            front(g,.042f,y,1.89f,.39f,2.81f,pipe);
            front(g,.055f,y,z,.65f,.36f,brass);
            continue;
        }
        g.tube({.41f,y,.50f},{.41f,y,3.32f},.185f,pipe,8,false);
        for (float h : {z-.32f,z+.24f})
            g.box({.39f,y,h+.04f},{.46f,.48f,.08f},nickel);
        g.cone({.41f,y,z},{.78f,y,z},.29f,.205f,brass,8);
        front(g,.79f,y,z,.25f,.25f,shadow);
        const bool shut=(seed+i)%3==0;
        g.box({.825f,y,z},shut ? V3{.095f,.56f,.08f} : V3{.095f,.08f,.56f},
              shut ? lacquer(0xe44c22) : nickel);
        front(g,.80f,y,3.39f,.32f,.075f,lit(shut ? 0xff632f : 0x80e6d4,2.1f));
    }
}

// One empty peg amongst the wet gear. Rescue jackets hang below the
// dispatch window beside a sealed, quick-release equipment hatch.
void breakwaterWatch(Geo g,float width,unsigned seed,int detail) {
    const float hand=seed&1 ? 1.f : -1.f;
    const float hatch=hand*(width*.5f-1.12f);
    const float span=width-2.42f;
    shopBlock(g,.21f,0,-.08f,.22f,width-.25f,3.46f,anodized);
    g.box({.36f,hatch,1.53f},{.38f,1.65f,2.44f},shadow);
    front(g,.57f,hatch,1.53f,1.51f,2.3f,steel(0xb44827));
    front(g,.58f,hatch,2.18f,1.13f,.42f,lit(ivory,1.34f));
    if (!detail) {
        front(g,.59f,hatch,2.18f,1.01f,.28f,glass());
        g.box({.615f,hatch,1.26f},{.14f,1.26f,.096f},nickel);
        for (float y : {hatch-.7f,hatch+.7f})
            for (float z : {.72f,1.93f}) g.box({.59f,y,z},{.15f,.16f,.19f},brass);
    }
    if (span<1) return;
    Geo bay=g.local({0,-hand*1.04f,0});
    bay.interior({.23f,0,2.76f},read,seed&2 ? 14 : 3,span,.91f,2.25f);
    front(bay,.28f,0,2.75f,.1f,.91f,anodized);
    front(bay,.25f,0,1.25f,span,1.93f,steel(0x273737,.61f));
    if (detail) return;
    transom(bay,.19f,.78f,span,2.27f,nickel);
    transom(bay,.19f,.78f,span,.28f,nickel);
    bay.tube({.42f,-span*.5f,2.13f},{.42f,span*.5f,2.13f},.043f,nickel,6,false);
    for (float side : {-1.f,1.f})
        stile(bay,.2f,.74f,side*span*.5f,.082f,.28f,2.27f,anodized);
    const int hooks=std::clamp(int(span/.78f),1,6);
    front(bay,.26f,0,.75f,span,.056f,nickel);
    for (int i=0;i<hooks;++i) {
        float y=(i+.5f-hooks*.5f)*(span-.32f)/hooks;
        bay.box({.42f,y,2},{.058f,.062f,.3f},brass);
        if (i==int(seed%hooks)) continue;
        Mat shell=lit((seed+i)%3 ? 0xe86524 : 0xe4af39,.46f);
        front(bay,.44f,y,1.72f,.44f,.32f,shell);
        for (float s : {-1.f,1.f}) {
            float panel=y+s*.142f;
            shopBlock(bay,.59f,panel,.99f,.24f,.24f,.84f,shell);
            front(bay,.60f,panel,1.66f,.14f,.19f,lit(ivory,1.16f));
        }
        bay.box({.47f,y,1.19f},{.26f,.55f,.078f},rubber());
    }
}

bool breakwaterWorks(Tile& out,const City& city,const Lot& lot,int detail) {
    // Only the seaward sheds west of Breakwater Avenue, ending at the bend.
    if (lot.base.y>=990 || lot.base.x>=0 || lot.base.x<-280 || lot.size.y<18 ||
        dir(lot.yaw).y<.86f) return false;
    Frame wall=pose(lot.base,lot.yaw);
    wall.origin+=wall.x*(lot.size.x*.5f);
    wall.origin.z=city.landHeight(wall.origin.xy());
    Geo g{out.mesh,wall};
    const bool pair=lot.seed==0x6e3b0fa2u;
    const bool hall=pair || lot.seed==0xf224dd1fu;
    const bool locked=lot.seed==0xb711fdd4u;
    // Match the three-metre entrance grid used by the shift walkers.
    const unsigned layout=mixBits(lot.seed^0xe09a37u);
    const int spare=int((lot.size.y-9)/3),reserve=spare/3;
    const float door=3.f*(reserve+(layout>>8)%(spare-2*reserve+1))-(lot.size.y-9)*.5f+
                     (layout&1 ? 3.f : -3.f);
    const float hand=door>0 ? -1.f : 1.f;
    const float half=lot.size.y*.5f-.72f;
    const float longBay=half+std::abs(door)-1.5f;
    const float shortBay=half-std::abs(door)-1.5f;
    const float machinery=hall ? (pair ? 11.48f : 8.28f) :
                          longBay-(locked ? 7.5f : 5.45f+.25f*(layout%3));
    const float roller=longBay-machinery;
    Geo intake=g.local({0,hand*(half-machinery*.5f),0});
    if (hall) breakwaterHall(intake,machinery,pair,detail);
    breakwaterShutter(g.local({0,door+hand*(1.5f+roller*.5f),0}),roller,locked,lot.seed,detail);
    Geo entry=g.local({0,door,0});
    constexpr RGB light=0xbde5ef;
    if (detail>=2) {
        front(entry,.22f,0,1.48f,2.18f,2.18f,lit(light,1.02f));
        return true;
    }
    Geo side=g.local({0,-hand*(half-shortBay*.5f),0});
    const float mainZ=locked ? 4.81f : 4.43f;
    if (!hall) breakwaterManifold(intake,machinery,lot.seed,mainZ,detail);
    if (shortBay>4 && !pair && (hall || (layout&4)))
        breakwaterManifold(side,shortBay,layout,mainZ,detail);
    else breakwaterWatch(side,shortBay,layout,detail);

    if (detail) {
        shopBlock(entry,.17f,0,-.08f,.18f,2.68f,2.93f,anodized);
        entry.interior({.19f,0,1.46f},read,3,2.18f,2.18f,1.92f);
    } else entrance(entry,lot.zone,false,light,false,0xff7352,14,nickel);
    entry.box({.59f,0,2.96f},{1.22f,2.94f,.22f},anodized);
    front(entry,1.21f,0,2.95f,1.93f,.073f,lit(light,3.6f));
    if (!detail) {
        const float end=hand*(half-(hall ? machinery : 0)-.26f);
        const float start=-hand*(half-.26f);
        g.tube({.35f,start,mainZ},{.35f,end,mainZ},.153f,brass,8,false);
        for (float y : {start,door,end}) {
            g.box({.23f,y,mainZ},{.5f,.25f,.46f},anodized);
            g.box({.45f,y,mainZ},{.18f,.17f,.39f},nickel);
        }
    }
    return true;
}

constexpr Mat glazeClay{0x38282a,.79f,0,.14f,Surface::Concrete};
constexpr Mat glazeAmber=lit(0xffa43e,3.7f);

void glazeRack(Geo g,float width,unsigned seed,int detail) {
    const float run=width-.24f;
    const RGB slip=seed&1 ? 0x35736c : 0x9f512b;
    if (detail) {
        shopBlock(g,.61f,0,-.04f,.59f,width,2.4f,glazeClay);
        front(g,.64f,0,1.62f,run,.49f,lit(slip,.56f));
        return;
    }
    shopBlock(g,.87f,0,-.06f,.82f,width,.25f,stone);
    for (float side:{-1.f,1.f})
        stile(g,.12f,.83f,side*(width-.11f)*.5f,.11f,.19f,2.46f,anodized);
    for (int row=0;row<3;++row) {
        const float z=.225f+row*.72f;
        transom(g,.12f,.83f,run+.03f,z,anodized);
        const int count=int(run/.64f);
        const float step=run/count;
        for (int i=0;i<count;++i) {
            const unsigned batch=mixBits(seed+row*11+i);
            if (row>0 && batch%5==0) continue;
            const float y=step*(i+.5f-count*.5f);
            const RGB color=row==1 ? slip : row==0 ? 0x873322 : 0xc2693b;
            const Mat tile{tint(color,.76f+.09f*(batch%6)),.21f,.09f,.31f};
            const float x=.67f+.025f*((batch>>5)%5);
            const float height=.49f+.044f*((batch>>9)%4);
            shopBlock(g,x,y,z+.035f,.49f,step-.04f,height,tile);
            front(g,x+.008f,y,z+height-.02f,step-.065f,.036f,lit(ivory,.63f));
        }
    }
    transom(g,.12f,.83f,width,2.43f,nickel);
    front(g,.84f,0,2.43f,run*.83f,.05f,glazeAmber);
}

// Slots in the refractory door show the heat between two cast runners.
void glazeFirebox(Geo g,int detail) {
    shopBlock(g,.53f,0,-.05f,.49f,3.89f,2.54f,glazeClay);
    front(g,.55f,0,1.39f,3.56f,1.94f,shadow);
    front(g,.57f,0,1.52f,3.19f,.49f,lit(0xff6123,2.4f));
    if (detail) return;
    for (int i=-4;i<=4;++i) stile(g,.54f,.66f,i*.36f,.106f,1.19f,1.84f,anodized);
    for (float z:{1.21f,1.81f}) transom(g,.52f,.72f,3.49f,z,brass);
    for (float side:{-1.f,1.f}) {
        const float y=side*.78f;
        shopBlock(g,1.16f,y,-.046f,.79f,.31f,.21f,anodized);
        shopBlock(g,1.16f,y,.164f,.79f,.14f,.13f,nickel);
        shopBlock(g,.72f,side*1.84f,.59f,.21f,.18f,1.54f,anodized);
        front(g,.735f,side*1.84f,.83f,.17f,.18f,glazeAmber);
    }
}

// The large fanlight uses the same mould as the firing bays. A folded
// face on each voussoir catches the sun from either end of Port Road.
void glazeArch(Geo g,bool showroom,unsigned seed,int detail) {
    const float spring=showroom ? 3.94f : 2.56f;
    const float bore=showroom ? 4.f : 2.14f;
    const float rim=showroom ? 7.38f : 3.06f;
    const float depth=showroom ? 1.32f : 1.02f;
    const float rise=showroom ? .92f : seed&4 ? .73f : .61f;
    const int count=showroom ? (detail>=2 ? 8 : detail ? 12 : 28) : (detail ? 6 : 12);
    const Mat heat=lit(0xff842e,showroom ? 2.7f : 1.87f);
    const Mat glaze{seed&1 ? 0x235855u : 0x333e4bu,.17f,.13f,.25f};
    const float band=rim-bore;

    front(g,.07f,0,(spring-.06f)*.5f,bore*2,spring+.06f,glazeClay);
    for (float side:{-1.f,1.f}) {
        const float y=side*(rim+bore)*.5f;
        if (detail) {
            front(g,depth,y,spring*.5f,band,spring,glaze);
            continue;
        }
        stile(g,0,depth,y,band,-.07f,spring,glazeClay);
        front(g,depth+.012f,y,spring*.53f,band*.81f,spring*.94f,glaze);
        const int ribs=showroom ? 5 : 2;
        for (int i=0;i<ribs;++i) {
            const float pitch=band/ribs;
            const float offset=side*(bore+pitch*(i+.5f));
            stile(g,depth,depth+.15f,offset,pitch*.54f,.23f,spring-.18f,
                  i%2 ? glaze : Mat{0xb45230,.33f,.09f,.28f});
        }
        shopBlock(g,depth+.19f,y,-.05f,.24f,band,.31f,stone);
        shopBlock(g,depth+.19f,y,spring-.2f,.24f,band,.2f,brass);
    }
    for (int i=0;i<count;++i) {
        const V2 a=dir(Pi*i/count),b=dir(Pi*(i+1)/count);
        auto p=[&](V2 v,float r,float x) {return V3{x,v.x*r,spring+v.y*r*rise};};
        auto course=[&](float inner,float x,float outer,float face,Mat finish) {
            g.quad(p(a,inner,x),p(a,outer,face),p(b,outer,face),p(b,inner,x),finish);
        };
        const RGB brick=i%3==0 ? 0xba6137 : i%3==1 ? 0x8a3925 : 0xaf452b;
        const Mat fired{brick,.32f,.07f,.38f};
        g.tri({.07f,0,spring},p(a,bore,.07f),p(b,bore,.07f),i%2 ? glazeClay : lit(0x75311e,.73f));
        if (detail>=2) {
            course(bore,depth,rim,depth,fired);
            continue;
        }
        if (!detail || showroom) {
            course(bore,.07f,bore,depth,glazeClay);
            course(rim,depth,rim,showroom ? -1.29f : 0.f,glazeClay);
        }
        if (detail) {
            course(bore,depth,bore+band*.21f,depth,heat);
            course(bore+band*.21f,depth,rim,depth,fired);
            continue;
        }
        course(bore*.69f,.085f,bore*.83f,.085f,i%4 ? heat : brass);
        course(bore,depth,bore+.12f,depth,heat);
        const float inner=bore+.12f,outer=rim-.12f;
        const V2 fold=lerp(a,b,.38f);
        const float crest=depth+(showroom ? .41f+.38f*a.y : .24f);
        g.quad(p(a,inner,depth),p(a,outer,depth),p(fold,outer,crest),p(fold,inner,crest),fired);
        g.quad(p(fold,inner,crest),p(fold,outer,crest),p(b,outer,depth),p(b,inner,depth),
               i%4==1 ? glaze : Mat{tint(brick,.68f),.18f,.12f,.37f});
        g.tri(p(a,outer,depth),p(b,outer,depth),p(fold,outer,crest),glazeClay);
        g.tri(p(a,inner,depth),p(fold,inner,crest),p(b,inner,depth),fired);
        course(outer,depth,rim,depth,brass);
        if (showroom) {
            course(bore*.27f,.07f,bore*.62f,.46f,i%2 ? brass : glaze);
            course(bore*.62f,.46f,bore*.65f,.07f,glazeClay);
        }
    }
    if (detail>=2) return;
    if (showroom) {
        for (float side:{-1.f,1.f}) glazeRack(g.local({0,side*2.7f,0}),2.35f,seed,detail);
    } else if (seed&8) glazeFirebox(g,detail);
    else glazeRack(g,3.94f,seed,detail);
}

// The old insulated truck bodies still serve as cold rooms. Keep the
// split seals, locking bars and chipped passenger mark on their doors.
void glazeColdRoom(Geo g,unsigned seed,int detail) {
    constexpr Mat enamel{0x45727a,.34f,.21f,.21f};
    shopBlock(g,.74f,0,-.04f,.72f,3.26f,3.05f,anodized);
    front(g,.76f,0,1.48f,3.05f,2.86f,shadow);
    for (float side:{-1.f,1.f}) {
        const float y=side*.75f;
        front(g,.78f,y,1.49f,1.45f,2.76f,enamel);
        if (detail) continue;
        const float rod=side*.30f;
        stile(g,.78f,.92f,rod,.066f,.11f,2.86f,nickel);
        for (float z:{.32f,1.11f,2.55f}) {
            shopBlock(g,.97f,rod,z,.19f,.20f,.088f,anodized);
            shopBlock(g,.89f,side*1.35f,z,.11f,.46f,.11f,nickel);
        }
        shopBlock(g,.97f,side*.56f,1.08f,.07f,.5f,.065f,nickel);
        for (float z:{.24f,.49f}) front(g,.80f,y,z,.54f,.065f,lit(ivory,.71f));
    }
    mark(g,{.81f,seed&1 ? .84f : -.84f,1.89f},.83f,Zone::Kiln,lit(0xfff5df,.84f));
}

void glazePallets(Geo g,float width,unsigned seed,int detail) {
    const Mat timber{0xb88451,.73f,0,.18f};
    const int stacks=std::min(5,int(width/1.26f));
    for (int i=0;i<stacks;++i) {
        Geo stack=g.local({0,(i+.5f-stacks*.5f)*1.26f,0});
        const int bins=2+int((seed>>(i*3))%5);
        const float height=.18f+.32f*bins;
        const Mat tub=lit(i%2 ? 0x487380 : 0x789996,.48f);
        if (detail) {
            front(stack,1.13f,0,height*.5f,1.12f,height,tub);
            continue;
        }
        for (float y:{-.5f,0.f,.5f}) shopBlock(stack,1.17f,y,-.03f,1.05f,.13f,.16f,timber);
        shopBlock(stack,1.19f,0,.13f,1.09f,1.16f,.05f,timber);
        stile(stack,.14f,1.12f,0,1.08f,.18f,height,tub);
        for (int j=0;j<bins;++j) {
            const float z=height-j*.32f;
            stile(stack,.12f,1.16f,0,1.14f,z-.051f,z,nickel);
            front(stack,1.13f,0,z-.14f,.31f,.07f,shadow);
        }
        Geo rim=stack.local({.64f,0,height});
        for (int j=0;j<4;++j) {
            Geo edge=rim.local({},j*Pi*.5f);
            const float x=j%2 ? .57f : .52f,y=j%2 ? .52f : .57f;
            edge.quad({x,-y,0},{x,y,0},{x-.08f,y-.08f,-.05f},{x-.08f,.08f-y,-.05f},nickel);
        }
        rim.quad({-.44f,-.49f,-.05f},{.44f,-.49f,-.05f},{.44f,.49f,-.05f},{-.44f,.49f,-.05f},shadow);
        mark(stack,{1.14f,-.33f,height-.18f},.22f,Zone::Kiln,lit(ivory,.77f));
    }
}

void glazeLoading(Geo g,float width,unsigned seed,bool returns,bool cooler,int detail) {
    const Mat paint=returns ? steel(0x365560) : glazeClay;
    const float span=width-.2f;
    front(g,.03f,0,1.55f,span,3.2f,paint);
    if (detail) front(g,1.32f,0,3.28f,span,.42f,paint);
    else {
        for (float side:{-1.f,1.f})
            stile(g,.02f,.93f,side*(span-.17f)*.5f,.17f,-.06f,3.09f,anodized);
        g.box({.66f,0,3.28f},{1.32f,span,.42f},paint);
    }
    front(g,1.34f,0,3.22f,span*.51f,.083f,glazeAmber);
    if (cooler) {
        glazeColdRoom(g,seed,detail);
    } else if (returns) {
        g.interior({.055f,0,1.58f},read,10,span-.38f,2.85f,1.61f);
        if (!detail) {
            for (int i=-1;i<=1;++i) stile(g,.02f,.11f,i*span*.24f,.085f,-.04f,3.07f,nickel);
            transom(g,.08f,.21f,span-.37f,2.38f,anodized);
            front(g,.23f,0,2.89f,span-.42f,.082f,lit(0xb2e3e8,2.3f));
        }
        glazePallets(g,span-.44f,seed,detail);
    } else if (detail) {
        front(g,.60f,0,1.43f,span-.64f,2.78f,anodized);
        front(g,.63f,0,2.13f,3.74f,.37f,lit(0x98d4e7,1.25f));
    } else rollerDoor(g,std::min(span-.36f,6.f),Zone::Kiln,false);
    if (detail) return;
    for (float side:{-1.f,1.f}) {
        const float y=side*(span*.5f-.10f);
        g.box({1.02f,y,2.8f},{.22f,.22f,.49f},shadow);
        g.box({1.15f,y,2.9f},{.08f,.15f,.16f},glazeAmber);
        front(g,1.14f,y,2.69f,.13f,.13f,seed&4 ? lit(0x8dddbe,2.2f) : rubber());
    }
}

void glazeEntry(Geo g,bool cold,std::string_view name,float w,int detail) {
    const RGB light=cold ? 0xafdae2 : 0xffc27d;
    if (!detail) entrance(g,Zone::Kiln,false,light,false,ivory,cold ? 3 : 14,cold ? anodized : brass);
    else g.interior({.19f,0,1.46f},read,adjoiningRoom(cold ? 3 : 14),2.18f,2.18f,1.92f);
    if (detail) front(g,1.22f,0,3.33f,w,.96f,glazeClay);
    else g.box({.61f,0,3.33f},{1.22f,w,.96f},cold ? anodized : glazeClay);
    if (!detail) front(g,1.24f,0,3.33f,w-.07f,.87f,shadow);
    if (!detail && !name.empty()) signText(g,{1.26f,0,3.33f},name,w-.21f,.72f,lit(cold ? 0xc5edef : ivory,2.94f));
    else front(g,1.26f,0,3.33f,w-.34f,.09f,glazeAmber);
}

bool glazePortRoad(Tile& out,const City& city,const Lot& lot,int detail) {
    // The first two blocks from Cold Store Way, leaving the original
    // flue, rail gauge and booking hatch together on the middle shed.
    if (lot.base.x<910 || lot.base.x>1470 || lot.seed==0x99a8f4ceu) return false;
    if (lot.size.y!=15 && lot.size.y<23) return false;
    Frame frame=pose(lot.base,lot.yaw).compose(pose({lot.size.x*.5f,0,0},0));
    if (std::abs(frame.x.y)<.99f || std::abs(frame.origin.y-1020)>18) return false;
    frame.origin.z=city.landHeight(frame.point({.85f,0,0}).xy());
    Geo g{out.mesh,frame};
    const unsigned seed=lot.seed;
    const bool cold=lot.base.x>1300;
    const bool showroom=seed==0x66f62575u && lot.size.y>=30;
    const float width=lot.size.y-1.4f;
    const float door=lot.size.y==15 ? (seed&0x400 ? -5.2f : 5.2f) : 0.f;
    if (detail>=2) {
        front(g,.22f,door,1.61f,2.34f,2.42f,lit(cold ? 0xafdae2 : ivory,1.05f));
        if (showroom) glazeArch(g,true,seed,detail);
        else front(g,.24f,0,3.32f,std::min(width*.55f,12.f),.29f,glazeAmber);
        return true;
    }
    if (door!=0) {
        const float side=door<0 ? 1.f : -1.f;
        const std::string_view name=cold ? (seed%7==5 ? "PACK" : seed%7==0 ? "RETURNS" : "") :
                                         (seed%7==3 ? "TILE" : seed%7==2 ? "GLAZE" : "");
        glazeEntry(g.local({0,door,0}),cold,name,3.06f,detail);
        Geo bay=g.local({0,-side*.34f,0});
        Geo rack=g.local({0,side*4.97f,0});
        if (cold) {
            glazeLoading(bay,6.36f,seed,seed%7==4,false,detail);
            if (seed&0x800) glazeColdRoom(rack,seed,detail);
            else glazePallets(rack,3.38f,seed,detail);
        } else {
            glazeArch(bay,false,seed,detail);
            glazeRack(rack,3.32f,seed+1,detail);
        }
        return true;
    }
    const float half=showroom ? 7.72f : 3.9f;
    if (showroom) glazeArch(g,true,seed,detail);
    const std::string_view name=showroom ? "BLACK CLAY" : cold ? (seed&2 ? "RIMEHOOK" : "PALLET RETURN") :
                                lot.base.x<1000 ? "TILE WORKS" : "FIRING HALL";
    glazeEntry(g,cold,name,6.92f,detail);
    if (!showroom) {
        for (float side:{-1.f,1.f}) {
            Geo window=g.local({0,side*2.46f,0});
            window.interior({.06f,0,1.49f},read,cold ? 3 : 14,1.93f,2.71f,1.42f);
            shopBlock(window,.79f,0,-.07f,.76f,1.96f,.79f,anodized);
            if (detail) continue;
            stile(window,.05f,1.05f,side*.97f,.12f,-.07f,2.86f,nickel);
            front(window,.84f,0,.64f,1.94f,.044f,glazeAmber);
            transom(window,.09f,.82f,1.96f,2.56f,anodized);
        }
    }
    const float run=width*.5f-half;
    const int bays=int(run/6.38f);
    const float pitch=run/bays;
    for (float side:{-1.f,1.f}) {
        for (int i=0;i<bays;++i) {
            Geo bay=g.local({0,side*(half+pitch*(i+.5f)),0});
            const unsigned batch=mixBits(seed+2*i+(side>0));
            const bool returns=cold || (lot.base.x<1000 && side>0);
            if (!returns && (i+int(side>0))%3!=2) glazeArch(bay,false,batch,detail);
            else glazeLoading(bay,pitch,batch,returns && i%3==0,returns && i%3==1 && side>0,detail);
        }
    }
    return true;
}

// The folded edge of the claim check grows from a hand-sized print into
// the two eaves over Station Road. Each bend has a deep and a shallow face.
void paperEaves(Geo g,bool hall,int detail) {
    constexpr V3 folds[]={{.43f,-12.6f,.18f},{2.16f,-10.f,1.03f},{.58f,-8.3f,2.5f},
        {2.62f,-6.1f,4.8f},{.75f,-4.9f,2.14f},{1.96f,-1.1f,.27f},{.48f,1.6f,.03f},
        {2.14f,4.8f,1.22f},{.64f,6.3f,2.77f},{2.55f,9.7f,3.52f},{.39f,12.6f,.35f}};
    const float scale=hall ? 1.f : .47f;
    const Mat edge=lit(hall ? 0xffd694 : 0x73cdff,3.6f);
    auto point=[&](V3 p,float h) {
        const float rise=hall ? p.z : 3.75f-.264f*std::abs(p.y);
        return V3{p.x,p.y,4.34f+scale*(rise+h)};
    };
    if (detail>=2) {
        // Carry only the silhouette and broad changes of colour.
        V3 a=point(folds[0],1.94f);
        for (int i:{3,6,9,10}) {
            const V3 b=point(folds[i],1.94f);
            g.quad({.8f,a.y,3.96f},{.8f,b.y,3.96f},b,a,lit(i%2 ? 0x729ce8 : 0x253f9e,.81f));
            a=b;
        }
        return;
    }
    for (std::size_t i=1;i<std::size(folds);++i) {
        const V3 a=folds[i-1],b=folds[i];
        const bool out=b.x>a.x;
        const Mat paper=out ? Mat{0xffedce,.36f,.36f,.85f} : Mat{0x799de4,.32f,.48f,.47f};
        const Mat blue=out ? Mat{0x2554d4,.28f,.43f,.72f} : Mat{0x142f82,.31f,.57f,.35f};
        // A continuous folded return carries the lamps. The crown is
        // pitched back, exposing its underside on the uphill approach.
        const V3 lip{.36f,0,0};
        const V3 u=point(a,0),v=point(b,0),s=point(a,.66f)+lip,t=point(b,.66f)+lip;
        const V3 c=point(a,1.94f),d=point(b,1.94f);
        g.quad(u,v,t,s,blue);
        g.quad(s,t,d,c,paper);
        const V3 back{-.12f,0,0};
        // Accordion pleats radiate from two pin joints above the entrance.
        // The archive has a lower, single fan under the platform landing.
        const V3 pin{.59f,hall ? (i<=5 ? -7.5f : 6.8f) : 0.f,4.24f};
        const Mat pleat=out ? blue : lit(0x172d60,.39f);
        if (hall && i==6) {
            g.quad({.54f,u.y,4.24f},{.54f,v.y,4.24f},v+back,u+back,pleat);
        } else {
            g.tri(pin,v+back,u+back,pleat);
            if (i==1 || (hall && i==7))
                g.tri({.54f,u.y,4.24f},pin,u+back,anodized);
            if (i+1==std::size(folds) || (hall && i==5))
                g.tri(pin,{.54f,v.y,4.24f},v+back,anodized);
            if (!detail && out) {
                const V3 rib=v+back+V3{.02f,0,0};
                g.tri(pin+V3{.02f,0,0},rib,rib+(u-v)*.022f,edge);
            }
        }
        g.quad(u+back,v+back,v,u,edge);
        if (detail) continue;
        const V3 line=(s-c)*.078f+V3{.012f,0,0};
        g.quad(c+line,d+line,d+V3{.012f,0,0},c+V3{.012f,0,0},edge);
        const V3 lower=(s-u)*.14f+V3{.012f,0,0};
        g.quad(u+V3{.012f,0,0},v+V3{.012f,0,0},v+lower,u+lower,edge);
        if (i==1) {
            g.quad(u,s,s+back,u+back,nickel);
            g.quad(s,c,c+back,s+back,nickel);
        }
        if (i+1==std::size(folds)) {
            g.quad(v+back,t+back,t,v,nickel);
            g.quad(t+back,d+back,d,t,nickel);
        }
        g.quad(c,d,d+back,c+back,nickel);
        g.quad(s+back,t+back,v+back,u+back,anodized);
        g.quad(c+back,d+back,t+back,s+back,blue);
        // Keep the dark perforations tight against the sloping sheet.
        const V3 seam=s+(c-s)*.74f+V3{.012f,0,0};
        const int cuts=int(len(t-s)/.36f);
        for (int j=0;j<cuts;++j) {
            V3 p=seam+(t-s)*((j+.16f)/cuts);
            V3 q=p+(t-s)*(.56f/cuts);
            const V3 cut=(c-s)*.057f;
            g.quad(p,q,q+cut,p+cut,blue);
        }
    }
}

// Double-sided station lettering, set across the direction of travel.
void paperBlade(Geo g,bool hall,RGB ink,int detail) {
    const float w=hall ? 2.14f : 1.36f;
    const float h=hall ? 6.36f : 2.86f;
    const float x=.93f+w*.5f,z=3.38f+h*.5f;
    for (float end:{-1.f,1.f}) {
        if (detail) {
            const V3 a{.27f,0,z+end*h*.406f},b=a+V3{.78f,0,0};
            g.quad(a,b,b+Up*.11f,a+Up*.11f,nickel);
            g.quad(b,a,a+Up*.11f,b+Up*.11f,nickel);
        } else g.box({.58f,0,z+end*h*.406f},{1.08f,.12f,.105f},nickel);
    }
    if (!detail) g.box({x,0,z},{w,.22f,h},steel(0x172550));
    else front(g,x+w*.5f,0,z,.22f,h,anodized);
    front(g,x+w*.5f+.01f,0,z,.16f,h-.09f,lit(ink,3.7f));
    for (float side:{-1.f,1.f}) {
        Geo face=g.local({x,.116f*side,z},side*Pi*.5f);
        front(face,0,0,0,w-.1f,h-.12f,lit(0x193fac,.73f));
        front(face,.009f,0,h*.392f,w-.1f,h*.14f,lit(ink,1.8f));
        const std::string_view name=hall ? "HALL" : "INK";
        const float pitch=h*.73f/name.size();
        for (std::size_t i=0;i<name.size();++i)
            lettering(face,{.015f,0,h*.294f-(i+.5f)*pitch},name.substr(i,1),pitch*1.24f,lit(ivory,4.6f));
        if (!detail)
            for (int i=-3;i<=3;++i)
                front(face,.016f,w*.123f*i,h*.32f,w*.055f,.055f,shadow);
    }
}

// Two offset sets of punched paper vanes are pinned through a common hub.
// The nearer set is shorter so the folded backs show between the leaves.
void paperWheel(Geo g,unsigned seed) {
    g.box({.5f,0,.49f},{.76f,1.37f,.18f},steel(0x203261));
    g.box({.37f,0,.98f},{.12f,.085f,.84f},brass);
    g.tube({.32f,0,1.42f},{.95f,0,1.42f},.078f,brass,8);
    const int leaves=5+seed%3;
    for (int layer=0;layer<2;++layer) {
        const float r=layer ? .62f : .92f;
        for (int i=0;i<leaves;++i) {
            const float angle=(i+.46f*layer)*2*Pi/leaves+.29f*(seed%8);
            Geo leaf=g.local({layer ? .75f : .46f,0,1.42f},0,0,angle);
            const Mat ink=lit((i+layer)%3 ? (layer ? 0xff814a : 0xffedc1) : 0x428aff,1.31f);
            const V3 a{0,0,.014f},b{0,-.16f*r,.78f*r},c{.146f,.09f*r,r},d{0,.31f*r,.71f*r};
            leaf.tri(a,c,b,ink);
            leaf.tri(a,d,c,lit(mixColor(ink.color,0x29479e,.5f),.82f));
            leaf.tri(a,b,c,brass);
            leaf.tri(a,c,d,nickel);
            const V3 p=b*.83f,q=p+(c-b)*.78f;
            const V3 lift{.009f,0,0};
            leaf.quad(p+lift,q+lift,q*1.047f+lift,p*1.047f+lift,shadow);
        }
    }
}

// A platen, the ink train and a flywheel against the amber room beyond.
void paperPress(Geo g,RGB enamel) {
    shopBlock(g,.86f,0,.4f,.64f,1.94f,.43f,anodized);
    shopBlock(g,.74f,-.26f,.83f,.42f,1.16f,.76f,lacquer(enamel));
    shopBlock(g,.88f,-.65f,1.19f,.72f,1.33f,.094f,nickel);
    shopBlock(g,.84f,-.97f,1.284f,.56f,.62f,.095f,lit(ivory,.84f));
    for (float y:{-.81f,-.14f})
        g.box({.55f,y,1.66f},{.3f,.11f,.8f},steel(enamel));
    for (float z:{1.65f,1.92f})
        g.tube({.57f,-.78f,z},{.57f,-.17f,z},.115f,z>1.8f ? brass : rubber(),8,false);
    const V3 hub{.852f,.42f,1.46f};
    g.tube(hub-V3{.53f,0,0},hub+V3{.125f,0,0},.095f,brass,8);
    g.beam({.43f,.42f,.81f},{.43f,.42f,1.46f},.18f,.18f,anodized);
    for (int i=0;i<12;++i) {
        const V3 p=hub+V3{0,dir(i*Pi/6).x,dir(i*Pi/6).y}*.53f;
        const V3 q=hub+V3{0,dir((i+1)*Pi/6).x,dir((i+1)*Pi/6).y}*.53f;
        g.beam(p,q,.071f,.09f,brass);
        if (!(i%2)) g.beam(hub,p,.048f,.047f,steel(enamel));
    }
}

// Wet proofs hang from the drying bar. A torn diagonal, a solid
// spot colour and the cut line are registered separately on each sheet.
void paperProofs(Geo g,float width,unsigned seed,RGB ink) {
    const int count=(width>4.3f ? 2 : 1)+int(seed%2);
    const float pitch=(width-.18f)/count;
    g.box({.53f,0,2.31f},{.05f,width,.052f},brass);
    for (int i=0;i<count;++i) {
        Geo sheet=g.local({.53f,(i+.5f-count*.5f)*pitch,2.31f},0,((seed+i)%3-1.f)*.089f);
        const float w=std::min(.58f,pitch*.399f),h=1.12f+.11f*((seed+i)%4);
        const Mat color=lit((i+seed)%2 ? ink : 0xf76635,1.12f);
        const Mat blue=lit(0x2243af,.76f);
        sheet.box({0,0,-h*.5f-.054f},{.021f,w*2,h},lit(ivory,.91f));
        for (float side:{-1.f,1.f})
            sheet.box({0,side*w*.76f,-.058f},{.066f,.043f,.16f},anodized);
        const float top=-.18f,bottom=-h+.06f;
        const float mid=(top+bottom)*.5f;
        switch ((seed+i)%3) {
        case 0:
            sheet.tri({.02f,-w*.82f,bottom},{.02f,w*.82f,bottom},{.02f,w*.82f,top},color);
            sheet.tri({.02f,-w*.82f,bottom+.18f},{.02f,w*.51f,top},{.02f,-w*.82f,top},blue);
            break;
        case 1:
            for (int j=-1;j<=1;++j)
                front(sheet,.02f,j*w*.54f,mid+j*.11f,w*.46f,(top-bottom)*.64f,j ? blue : color);
            break;
        default:
            sheet.quad({.02f,0,bottom},{.02f,w*.81f,mid},{.02f,0,top},{.02f,-w*.81f,mid},blue);
            front(sheet,.028f,0,mid,w*.54f,(top-bottom)*.28f,color);
        }
        front(sheet,.036f,w*.39f,bottom+.06f,w*.64f,.052f,shadow);
    }
}

bool paperQuarter(Tile& out,const City& city,const Lot& lot,int detail) {
    // East side of Station Road opposite the refuge, turning the corner
    // onto both sides of Platform Street up to the public crossing.
    const Frame face=pose(lot.base,lot.yaw).compose(pose({lot.size.x*.5f,0,0},0));
    const V3 p=face.origin;
    const bool station=face.x.x<-.99f && std::abs(p.x-914)<2 && p.y>-1375 && p.y<-1190;
    const bool platform=std::abs(face.x.y)>.99f && std::abs(p.y+1150)<16 && p.x>940 && p.x<1100;
    if ((!station && !platform) || lot.size.y<15 || lot.streetSides[0] || lot.streetSides[1]) return false;
    // Reserve the existing laundry leases, shuttered shops and every wall
    // claimed by Northline's upper-storey campaign signs.
    if (mixBits(lot.seed^0x9d505u)%5==0 || mixBits(lot.seed^0x93ca1u)%6==0 ||
        Rng{mixBits(lot.seed^0x28d17fbu)}.index(100)<53) return false;

    const bool hall=lot.seed==0x207738b9u;
    const bool archive=lot.seed==0x3fd9484eu;
    const bool publicRoom=hall || archive;
    const bool press=station ? p.y<-1320 && p.y>-1350 : p.x<(face.x.y>0 ? 1000 : 1040);
    const bool blade=hall || (press && (station || (face.x.y>0 && p.x>965)));
    const std::string_view name=hall ? "PAPER HALL" : archive ? "CITY ARCHIVE" :
        station ? (press ? "PRINT ROOM" : p.y<-1350 ? "CUT PAPER" : "BOOK ARTS") :
        face.x.y<0 ? (press ? "TYPE FOUNDRY" : "FOLIO") : p.x<965 ? "EDITIONS" : "INK WORKS";
    const RGB ink=hall ? 0xffac59 : archive ? 0x81ccff : press ? 0xff7c49 : 0x719eff;
    const RGB paint=publicRoom ? 0x142b68 : press ? 0x432327 : 0x263760;
    const Mat metal=steel(paint,.38f);
    // Use the same three-metre door grid as the street walkers.
    const unsigned layout=mixBits(lot.seed^0xe09a37u);
    const int spare=int((lot.size.y-9)/3),reserve=spare/3;
    const int slot=1+reserve+int((layout>>8)%(spare-2*reserve+1))+
                   ((layout&8) ? ((layout&1) ? 1 : -1) : 0);
    const float half=lot.size.y*.5f;
    const float door=(slot+.5f)*3-half;
    Frame base=face;
    base.origin.z=city.landHeight(face.point({1.3f,door,0}).xy());
    Geo g{out.mesh,base};
    const float span=lot.size.y-.64f;
    const float top=publicRoom ? 4.32f : 3.97f;
    const float signY=publicRoom ? 0 : door*.69f;
    const float signW=publicRoom ? 9.7f : 6.52f;
    if (publicRoom) paperEaves(g,hall,detail);
    if (detail>=2) {
        front(g,1.06f,signY,(3+top)*.5f,signW,.74f,lit(ink,1.f));
        front(g,.24f,door,1.46f,2.32f,2.39f,lit(ivory,.96f));
        return true;
    }

    // A deep lintel hides track lights and separates the apartments from
    // the workshop. Only the cut-paper gatehouse carries a full height fin.
    if (detail) {
        stile(g,0,1.08f,0,span,2.85f,top,metal);
    } else {
        shopBlock(g,1.08f,0,2.97f,1.08f,span,top-2.97f,metal);
        g.box({.68f,0,2.91f},{1.34f,span,.12f},anodized);
    }
    front(g,detail ? 1.09f : 1.36f,0,2.91f,span-.22f,.051f,lit(ink,3.1f));
    front(g,1.09f,signY,(3+top)*.5f,signW,top-3.11f,lit(paint,.46f));
    lettering(g,{1.105f,signY,(3+top)*.5f},name,publicRoom ? 1.12f : .78f,lit(ivory,4.2f));
    if (blade) {
        Geo mount=g.local({0,.98f-half,0});
        stile(mount,.02f,.38f,0,.24f,top,hall ? 9.61f : 6.12f,metal);
        paperBlade(mount,hall,ink,detail);
    }

    Geo entry=g.local({0,door,0});
    front(g,.018f,0,1.24f,span,3.24f,shadow);
    if (!detail) {
        entrance(entry,lot.zone,false,ivory,false,ink,7,metal);
    } else {
        entry.interior({.19f,0,1.46f},read,2,2.18f,2.18f,1.92f);
        front(entry,.25f,0,1.46f,.078f,2.18f,nickel);
        front(entry,.20f,0,2.68f,2.18f,.12f,lit(ivory,3));
    }
    for (float side:{-1.f,1.f}) {
        const float length=span*.5f-side*door-1.5f;
        const int bays=std::max(1,int(std::round(length/(publicRoom ? 4.65f : 5.35f))));
        const float pitch=length/bays;
        const float w=pitch-.32f;
        for (int i=0;i<bays;++i) {
            const float y=door+side*(1.5f+(i+.5f)*pitch);
            Geo bay=g.local({0,y,0});
            if (layout%5==0 && i==0 && side==((layout&1) ? 1.f : -1.f)) {
                if (!detail) rollerDoor(bay,pitch,lot.zone,false);
                else front(bay,.60f,0,1.42f,w,2.76f,anodized);
                continue;
            }
            const unsigned seed=mixBits(lot.seed+2*i+(side>0));
            const bool mainBay=i==0 && side==(door>0 ? -1.f : 1.f);
            const bool exhibit=hall ? (i+(side>0))%2==0 : !press && mainBay;
            const RGB light=exhibit ? 0x427bff : ivory;
            if (exhibit) front(bay,.07f,0,1.61f,w,2.45f,lit(0x112d84,.92f));
            else bay.interior({.07f,0,1.61f},read,press ? 14 : 2,w,2.45f,1.67f);
            if (detail) {
                front(bay,1.02f,0,.19f,w,.48f,stone);
                front(bay,1.02f,0,2.63f,w,.086f,lit(light,2.3f));
                if (exhibit) {
                    bay.quad({.51f,0,.61f},{.51f,.82f,1.43f},{.51f,0,2.25f},{.51f,-.82f,1.43f},lit(ivory,.89f));
                    front(bay,.48f,0,.58f,.073f,.37f,brass);
                }
                continue;
            }
            reveal(bay,w,1.02f,light,seed);
            front(bay,1.03f,0,.32f,w,.038f,lit(ink,1.65f));
            if (exhibit) paperWheel(bay,seed);
            else if (press && mainBay) paperPress(bay,ink);
            else if ((i==1 && side<0) || (!press && !i && !hall) || (archive && i==2 && side>0)) {
                displayRack(bay.local({.3f,0,0}),.4f,2,seed);
                if (w>3.24f)
                    for (float hand:{-1.f,1.f})
                        shelfStock(bay.local({.31f,hand*w*.31f,0}),.4f,.74f,2,seed+(hand>0));
            } else if (archive && i==2) {
                paperPress(bay,0x3562c7);
            } else paperProofs(bay,w,seed,ink);
        }
    }
    return true;
}

// A gilt-edged albacore built from rolled boat plates. The paired cradles
// carry the belly clear of the auction canopy, even seen along Ferry Street.
void netloftTuna(Geo g,int detail) {
    constexpr Mat back=lit(0x166c8f,.68f), stripe=lit(0x64edff,3.2f);
    constexpr Mat belly{0xb9d4cf,.32f,.58f,.64f};
    for (float y : {-1.34f,1.28f}) {
        g.box({0,y,-.77f},{.15f,.12f,.86f},brass);
        if (!detail) g.beam({-.71f,y,-1.13f},{0,y,-.41f},.069f,.084f,anodized);
    }
    constexpr float stations[]={-2.29f,-1.32f,.12f,1.39f,2.45f,3.17f};
    constexpr float radii[]={.115f,.39f,.71f,.76f,.48f,.065f};
    auto shell=[](float y,float r,int k) {
        V2 v=dir(Pi*.25f*(k%8));
        return V3{.64f*r*v.x,y,r*v.y};
    };
    for (int i=0;i<5;++i) {
        for (int k=0;k<8;++k) {
            auto a=shell(stations[i],radii[i],k), b=shell(stations[i+1],radii[i+1],k);
            auto c=shell(stations[i+1],radii[i+1],k+1), d=shell(stations[i],radii[i],k+1);
            g.quad(a,b,c,d,k<4 ? back : belly);
            if (k==0) {
                const V3 lift{.012f,0,0};
                g.quad(a+lift,b+lift,b+(c-b)*.23f+lift,a+(d-a)*.23f+lift,stripe);
            }
        }
    }
    for (int k=0;k<8;++k) {
        g.tri({0,stations[0],0},shell(stations[0],radii[0],k),shell(stations[0],radii[0],k+1),back);
        g.tri({0,stations[5],0},shell(stations[5],radii[5],k+1),shell(stations[5],radii[5],k),belly);
    }
    // Fold both sides of the tail onto a narrow leading edge.
    auto fin=[&](V3 a,V3 b,V3 c,Mat m) {
        if (cross(b-a,c-a).x<0) std::swap(a,b);
        V3 mid=(a+b+c)/3.f;
        for (float s : {-1.f,1.f}) {
            V3 peak=mid+V3{.09f*s,0,0};
            V3 l=s>0 ? a : b,r=s>0 ? b : a;
            g.tri(l,r,peak,m);
            g.tri(r,c,peak,m);
            g.tri(c,l,peak,m);
        }
    };
    for (float s : {-1.f,1.f}) {
        fin({0,-2.54f,0},{0,-2.02f,0},{0,-3.28f,s*.99f},back);
        g.beam({0,-2.08f,0},{0,-3.28f,s*.99f},.057f,.048f,stripe);
    }
    fin({0,-.38f,.63f},{0,1.04f,.65f},{0,-.31f,1.25f},brass);
    fin({.43f,-.80f,-.47f},{.47f,1.21f,-.13f},{.46f,1.14f,.06f},back);
    g.tube({0,2.46f,.14f},{.35f,2.46f,.14f},.146f,lit(ivory,3.4f),10);
    if (detail) return;
    g.tube({.35f,2.46f,.14f},{.37f,2.46f,.14f},.076f,shadow,8);
    g.beam({.39f,1.87f,.38f},{.45f,1.73f,-.04f},.046f,.052f,brass);
    g.beam({.45f,1.73f,-.04f},{.32f,1.94f,-.45f},.046f,.052f,brass);
    for (int i=0;i<4;++i) {
        float y=-1.95f+.32f*i,z=.17f+.09f*i;
        fin({0,y,z},{0,y+.24f,z},{0,y-.075f,z+.17f},brass);
    }
}

// A salvaged line hauler crowns the loft. Two canted legs carry the axle
// back into the canopy and the two stays run to its outer corners.
void netloftSheave(Geo g,int detail) {
    constexpr Mat rim=lit(0xe7a655,1.72f);
    for (float s : {-1.f,1.f}) {
        g.beam({0,s*1.6f,-1.23f},{0,0,0},.16f,.21f,anodized);
        g.beam({.06f,0,.92f},{.06f,s*4.07f,-1.23f},.059f,.065f,nickel);
    }
    g.tube({-.15f,0,0},{.29f,0,0},.20f,brass,8);
    if (detail) {
        for (int i=0;i<16;++i) {
            V2 a=dir(Tau*i/16),b=dir(Tau*(i+1)/16);
            g.quad({.17f,a.x*.86f,a.y*.86f},{.17f,a.x*1.05f,a.y*1.05f},
                   {.17f,b.x*1.05f,b.y*1.05f},{.17f,b.x*.86f,b.y*.86f},rim);
            if (i%2) continue;
            V2 d=right(a)*.046f;
            g.quad({.14f,-d.x,-d.y},{.14f,a.x-d.x,a.y-d.y},
                   {.14f,a.x+d.x,a.y+d.y},{.14f,d.x,d.y},brass);
        }
        return;
    }
    g.torus({.12f,0,0},{1,0,0},.96f,.098f,rim,20,4);
    for (int i=0;i<8;++i) {
        V2 v=dir(Tau*i/8)*.96f;
        g.beam({.12f,0,0},{.12f,v.x,v.y},.088f,.105f,brass);
    }
}

// Each crew leaves a tally slip at the scales. The dispatch copies carry
// the same chipped mark as the insulated totes on the inland run.
void netloftScales(Geo g,bool dispatch,Mat hull) {
    shopBlock(g,1.02f,0,0,.97f,2.31f,.95f,hull);
    shopBlock(g,1.12f,0,.95f,1.07f,2.32f,.083f,nickel);
    shopBlock(g,.89f,.29f,1.033f,.57f,.98f,.18f,anodized);
    shopBlock(g,.99f,.29f,1.213f,.73f,1.13f,.072f,brass);
    shopBlock(g,.38f,.29f,1.03f,.09f,.08f,.87f,nickel);
    shopBlock(g,.48f,.29f,1.82f,.22f,.81f,.34f,shadow);
    lettering(g,{.49f,.29f,1.99f},dispatch ? "24 KG" : "16 KG",.20f,lit(0x87ebe3,2.f));
    for (int j=0;j<3;++j) {
        Geo docket=g.local({.57f,-.69f,1.033f+.06f*j},.05f-.098f*j);
        shopBlock(docket,.21f,0,0,.42f,.48f,.06f,j==1 ? brass : lit(ivory,.8f));
    }
    if (dispatch) {
        front(g,1.035f,0,.62f,1.95f,.42f,lit(ivory,.98f));
        mark(g,{1.049f,.71f,.62f},.32f,Zone::Kiln,shadow);
        lettering(g,{1.049f,-.195f,.62f},"LANTERN",.255f,shadow);
    }
    caseLight(g,2.80f,ivory,1.63f);
}

// The net rides between two flanged cheeks. Keep the axle ends and the
// ivory lashings visible to drivers looking along the row of sheds.
void netloftDrum(Geo g,float span,unsigned seed) {
    const float r=.32f+.035f*(seed%4),h=.82f;
    const Mat net=lit(seed&4 ? 0x31837f : 0x34617b,.51f);
    g.tube({.69f,-span,h},{.69f,span,h},r,net,12,false);
    for (float s : {-1.f,1.f}) {
        float y=s*span;
        g.tube({.69f,y,h},{.69f,y+s*.08f,h},.54f,steel(0xc27543),12);
        g.tube({.69f,y+s*.05f,h},{.69f,y+s*.32f,h},.118f,nickel,8);
        y+=s*.20f;
        shopBlock(g,1.20f,y,0,1.01f,.24f,.14f,anodized);
        for (float x : {.27f,1.12f}) g.beam({x,y,.10f},{.69f,y,h},.11f,.13f,brass);
        for (float t : {.18f,.80f})
            g.tube({.69f,y*t-.047f,h},{.69f,y*t+.047f,h},r+.019f,lit(ivory,.78f),12,false);
    }
    // Diamond mesh on the unfurled skirt behind the drum.
    for (float s : {-1.f,1.f})
        for (int i=-5;i<=5;++i) {
            const float y=span*.159f*i;
            V3 a{.55f,y,1.f},b{.23f,y+s*span*.20f,2.53f},edge{0,.019f,0};
            g.quad(a-edge,a+edge,b+edge,b-edge,net);
        }
    g.tube({.23f,-span,2.54f},{.23f,span,2.54f},.04f,nickel,6);
    for (float s : {-1.f,1.f}) shopBlock(g,.29f,s*span,2.46f,.26f,.10f,.15f,anodized);
}

void netloftFloatLine(Geo g,float width,unsigned seed) {
    const float sag=.38f+.09f*(seed%4);
    auto knot=[&](int j) {
        float t=j*.25f-1.f;
        return V3{.92f,t*width*.5f,2.91f-sag*(1-t*t)};
    };
    for (int i=1;i<=8;++i) {
        V3 a=knot(i-1),b=knot(i);
        g.tube(a,b,.024f,brass,4,false);
        if (i==8 || i==2+int(seed%5)) continue;
        const Mat cork=lit((i+seed)%3 ? 0xf27735 : ivory,.85f);
        const V3 neck=b-Up*.14f;
        g.cone(neck,b,.119f,.047f,cork,6,false);
        g.cone(neck-Up*.16f,neck,.063f,.119f,cork,6);
    }
}

// Nested tapered fish boxes on a slatted pallet. The unpainted handle and
// chipped white square survive on the crates sent back from Lantern.
void netloftCreels(Geo g,int count,bool cold) {
    for (float y : {-.41f,.41f}) shopBlock(g,1.04f,y,0,.86f,.16f,.12f,anodized);
    shopBlock(g,1.08f,0,.12f,.94f,1.29f,.065f,0x895639);
    for (int j=0;j<count;++j) {
        float z=.185f+j*.24f;
        Mat tub=lit(cold ? (j&1 ? 0x809ba1 : 0xafc4bd) : (j&1 ? 0x457579 : 0x28616c),.52f);
        for (float s : {-1.f,1.f}) {
            V3 a{.61f+s*.34f,-s*.51f,z},b{.61f+s*.34f,s*.51f,z};
            V3 c{.61f+s*.41f,s*.58f,z+.32f},d{.61f+s*.41f,-s*.58f,z+.32f};
            g.quad(a,b,c,d,tub);
            g.quad(b,{.61f-s*.34f,s*.51f,z},{.61f-s*.41f,s*.58f,z+.32f},c,tub);
        }
        shopBlock(g,1.05f,0,z+.29f,.88f,1.22f,.059f,cold ? nickel : brass);
        Geo label=g.local({.96f,0,z},0,-.215f);
        front(label,0,0,.22f,.29f,.063f,shadow);
        mark(label,{0,.37f,.19f},.16f,Zone::Kiln,lit(0xfff5df,.92f));
    }
    const float top=.185f+(count-1)*.24f+.349f;
    g.quad({.22f,-.55f,top+.004f},{1.f,-.55f,top+.004f},{1.f,.55f,top+.004f},{.22f,.55f,top+.004f},shadow);
}

void netloftOilskins(Geo g,unsigned seed) {
    g.tube({.45f,-1.34f,2.35f},{.45f,1.34f,2.35f},.034f,nickel,6);
    for (float s : {-1.f,1.f}) shopBlock(g,.51f,s*1.34f,2.28f,.49f,.093f,.14f,brass);
    for (int i=-1;i<=1;++i) {
        if (i==1 && (seed&8)) break;
        const float y=.83f*i;
        const Mat coat=lit(i==0 ? 0xb84f27 : 0xd59a35,.59f);
        Geo hook=g.local({.45f,y,0});
        hook.tube({0,0,2.35f},{0,0,2.10f},.023f,nickel,4,false);
        hook.cone({0,0,1.04f},{0,0,2.11f},.28f,.19f,coat,6);
        hook.tube({0,0,1.31f},{0,0,1.4f},.274f,nickel,6,false);
        for (float s : {-1.f,1.f})
            hook.beam({0,s*.11f,2.04f},{.05f,s*.32f,1.36f},.144f,.17f,coat);
    }
}

void netloftShutter(Geo g,float width,bool cold,unsigned seed,int detail) {
    const float w=width-.24f;
    const float top=3.39f+.12f*(seed%4);
    const Mat tube=lit(cold ? 0x48dbff : ivory,2.f);
    if (detail) {
        front(g,1.25f,0,3.04f,w,.18f,tube);
        front(g,.60f,0,1.60f,w,3.74f,anodized);
        return;
    }
    g.box({.625f,0,3.04f},{1.25f,w,.18f},anodized);
    front(g,1.26f,0,3.045f,w-.14f,.056f,tube);
    shopBlock(g,1.08f,0,-.36f,1.08f,w-.30f,.36f,stone);
    rollerDoor(g,w-.22f,cold ? Zone::Kiln : Zone::WestQuay,false);
    for (float side : {-1.f,1.f})
        stile(g,.012f,.96f,side*(w*.5f-.074f),.148f,-.34f,2.95f,anodized);
    if (!cold) return;
    shopBlock(g,.86f,0,3.13f,.86f,w-.25f,top-2.98f,steel(0x849698));
    front(g,.88f,0,top-.06f,3.4f,.29f,shadow);
    for (int j=0;j<4;++j) front(g,.90f,0,top-.15f+j*.062f,3.4f,.021f,nickel);
    for (float s : {-1.f,1.f}) {
        float y=s*1.92f;
        g.tube({.86f,y,top-.06f},{.94f,y,top-.06f},.185f,shadow,10);
        for (int i=0;i<3;++i) {
            V2 v=dir(Tau*i/3)*.15f,r=right(v)*.4f;
            V3 hub{.949f,y,top-.06f};
            g.tri(hub,hub+V3{0,v.x,v.y},hub+V3{0,v.x+r.x,v.y+r.y},nickel);
        }
        g.tube({.93f,y,top-.06f},{1.f,y,top-.06f},.053f,anodized,6);
    }
}

void netloftBay(Geo g,float width,bool drum,bool gear,unsigned seed,int detail) {
    const float w=width-.24f;
    const Mat timber{seed&4 ? 0x794d38u : 0x955e3eu,.64f,.05f,.32f};
    constexpr float lip=1.68f;
    const float top=3.31f+.12f*(seed%4);
    g.interior({.042f,0,1.64f},read,drum ? 14 : 10,w-.30f,2.64f,drum ? 1.76f : 2.23f);
    if (detail) {
        front(g,lip,0,3.04f,w,.18f,lit(0xe0ac68,.89f));
        front(g,1.23f,0,.21f,w,1.06f,stone);
        return;
    }
    // The old hull boards have been refitted as deep eaves over each bay.
    g.box({lip*.5f,0,3.04f},{lip,w,.18f},anodized);
    front(g,lip+.012f,0,3.045f,w-.14f,.056f,lit(0xe0ac68,2.f));
    for (float side : {-1.f,1.f})
        stile(g,.012f,.96f,side*(w*.5f-.074f),.148f,-.34f,2.95f,timber);
    shopBlock(g,1.23f,0,-.36f,1.23f,w-.296f,.36f,stone);
    front(g,.061f,0,.18f,w-.30f,.36f,timber);
    front(g,.078f,0,2.61f,w-.30f,.42f,lit(0x2a4349,.41f));
    front(g,.095f,0,2.72f,w*.74f,.084f,lit(ivory,3.4f));
    const float hand=seed&1 ? 1.f : -1.f;
    const float reach=w*.5f-.23f;
    for (float side : {-1.f,1.f}) {
        float y=side*reach;
        g.beam({.38f,y,3.09f},{.03f,y,top+.38f},.11f,.10f,timber);
        g.beam({.04f,y,top+.37f},{lip-.10f,y,3.09f},.038f,.05f,nickel);
        shopBlock(g,1.01f,side*(w*.5f-.074f),-.36f,1.01f,.196f,.91f,anodized);
        front(g,1.025f,side*(w*.5f-.074f),.41f,.19f,.065f,brass);
    }
    for (int i=0;i<3;++i)
        front(g,.10f,0,.44f+.137f*i,w-.31f,.127f,i==1 ? timber : steel(0x497074));
    if (drum) {
        netloftDrum(g.local({0,-hand*.89f,0}),std::min(1.58f,reach-1.17f),seed);
        netloftFloatLine(g,w-.13f,seed);
    } else if (gear) netloftOilskins(g.local({0,-hand*1.02f,0}),seed);
    else {
        iceCounter(g.local({0,-hand*1.15f,0}));
        netloftFloatLine(g,w-.13f,seed);
    }
    netloftCreels(g.local({0,hand*(reach-.78f),0}),3+int((seed>>4)%4),!gear);
    if (w>8.f) netloftCreels(g.local({0,hand*(reach-2.14f),0}),2+int(seed%2),!gear);
}

// The old northlight sheds stand back from Ferry Street. The auction is
// square to approaching cars at the turn, beyond the passenger terminal.
bool netloftShops(Tile& out,const City&,const Lot& lot,int detail) {
    if (lot.size.y<27 || lot.height>10.81f) return false;
    const V2 face=dir(lot.yaw);
    const V2 p=lot.base.xy()+face*(lot.size.x*.5f);
    const bool auction=face.x<-.99f && std::abs(p.x+892)<1 && std::abs(p.y-1070)<1;
    const bool ferry=p.x>-1490 && p.x<-1240 && std::abs(p.y-1100)<16 && std::abs(face.y)>.99f && lot.height<8;
    const bool terminal=p.x>-1460 && p.x<-1260 && std::abs(p.y-1028)<1 && face.y<-.99f &&
                        (lot.height<8 || mixBits(lot.seed^0x92837fu)%5==2);
    if (!auction && !ferry && !terminal) return false;
    const bool loft=ferry && lot.size.y>=45;
    const bool cold=terminal || (ferry && p.x>-1300 && face.y<0);
    const bool gear=ferry && !loft && !cold && (p.x<-1440 || face.y<0);
    const std::string_view name=auction ? "FISH AUCTION" :
        terminal ? (p.x<-1350 ? "RIMEHOOK" : "FLAKE ICE") :
        loft ? "NET LOFT" : cold ? "DISPATCH" : p.x<-1440 ? "CHANDLERY" :
        gear ? "WET GEAR" : "RIGGING";
    Geo g{out.mesh,pose({p,lot.base.z},lot.yaw)};
    constexpr Mat blue=lit(0x55dfff,3.35f);
    const Mat ink=auction || gear ? lit(ivory,3.2f) : blue;
    if (detail>=2) {
        front(g,1.72f,0,3.54f,6.2f,.65f,lit(0x68bbd2,1.1f));
        front(g,.34f,0,1.54f,2.25f,2.26f,lit(ivory,1.2f));
        return true;
    }

    const unsigned seed=mixBits(lot.seed^0x1a9703u);
    const float hand=(seed&1) ? -1.f : 1.f;
    const float wing=(lot.size.y-10.2f)*.5f;
    const bool split=wing>12.f;
    const float pitch=split ? wing*.5f : wing;
    for (float side : {-1.f,1.f}) {
        Geo bay=g.local({0,side*(4.5f+pitch*.5f),0});
        const bool shutter=side==hand;
        if (shutter) netloftShutter(bay,pitch,cold || auction,seed,detail);
        else netloftBay(bay,pitch,!cold && !auction,gear,seed,detail);
        if (!split) continue;
        Geo edge=g.local({0,side*(4.5f+pitch*1.5f),0});
        const unsigned key=mixBits(seed+(shutter ? 1 : 2));
        if (shutter!=cold) netloftBay(edge,pitch,false,true,key,detail);
        else if (detail) front(edge,.13f,0,1.52f,pitch-.3f,3.46f,anodized);
        else {
            shopBlock(edge,.56f,0,-.36f,.56f,pitch-.21f,.46f,stone);
            serviceBay(edge,pitch-.28f,0x89c3d7,ivory,key,false);
            shopBlock(edge,.68f,0,2.94f,.68f,pitch-.22f,.32f,anodized);
        }
    }

    // The long keel is bolted to the returns. Warm lamps sit under its lip.
    const float lip=auction || loft ? 2.06f : 1.78f;
    const Mat hull=lit(gear ? 0x683c2a : cold ? 0x254864 : 0x163944,.48f);
    g.box({lip*.5f,0,2.96f},{lip,9.f,.22f},anodized);
    g.box({lip-.22f,0,3.56f},{.36f,8.8f,1.02f},hull);
    signText(g,{lip-.025f,0,3.57f},name,7.74f,.88f,ink);
    front(g,lip+.013f,0,2.96f,8.65f,.083f,blue);
    if (auction) netloftTuna(g.local({lip-.21f,0,5.16f}),detail);
    if (loft) netloftSheave(g.local({lip-.22f,0,5.28f}),detail);
    for (float s : {-1.f,1.f}) {
        if (detail) {
            front(g,1.12f,4.37f*s,1.25f,.26f,3.2f,hull);
            continue;
        }
        g.beam({.01f,4.21f*s,4.54f},{lip-.15f,4.21f*s,3.01f},.097f,.116f,brass);
        stile(g,.01f,1.12f,4.37f*s,.26f,-.36f,2.85f,hull);
        g.box({lip-.22f,0,3.56f+s*.486f},{.4f,8.84f,.052f},brass);
        g.box({lip-.51f,s*2.68f,2.83f},{.18f,2.48f,.062f},lit(ivory,3.8f));
    }
    // Keep both locker posters in their existing leases.
    const bool campaign=mixBits(lot.seed^0x518c09u)%8==0;
    const int room=cold || auction ? 10 : 14;
    const RGB light=shopLight(Zone::WestQuay,room);
    if (!detail) {
        for (float s : {-1.f,1.f})
            shopBlock(g,1.15f,3*s,-.36f,1.15f,2.8f,.36f,stone);
        entrance(g,Zone::WestQuay,false,light,false,blue.color,3,anodized);
        if (campaign) windowBay(g.local({0,hand*3,0}),Zone::WestQuay,light,false,true,3,anodized,0,seed);
        else serviceBay(g.local({0,hand*3,0}),2.64f,blue.color,ivory,seed,false);
    } else {
        g.interior({.19f,0,1.46f},read,0,2.18f,2.18f,1.92f);
        if (campaign) g.interior({.07f,hand*3,1.53f},read,3,2.43f,2.62f,2.93f);
        else front(g,.13f,hand*3,1.30f,2.64f,3.12f,anodized);
    }
    Geo desk=g.local({0,-hand*3,0});
    desk.interior({.07f,0,1.53f},read,room,2.43f,2.62f,2.93f);
    if (detail) return true;
    windowFrame(desk,Zone::WestQuay,anodized,nickel);
    if (cold || auction) netloftScales(desk,cold,hull);
    else {
        shopBlock(desk,1.04f,0,0,1.f,2.32f,.80f,hull);
        radioBench(desk,seed);
    }
    return true;
}

} // namespace

Shopfront shopfront(const Lot& lot) {
    const Zone zone=lot.zone;
    const bool loading=zone==Zone::Kiln || zone==Zone::Breakwater;
    const bool market=zone==Zone::Lantern;
    const bool wide=lot.size.y>=9;
    const float half=wide ? 4.5f : 3.f;
    const unsigned layout=mixBits(lot.seed^0xe09a37u);
    const float side=(layout&1) ? -1.f : 1.f;
    const bool endDoor=wide && (loading || (layout&8));
    const float door=wide ? (endDoor ? -3.f*side : 0.f) : -1.5f*side;
    const float extra=lot.size.y*.5f-half;
    // Keep even the narrow end unit at least one full three-metre bay wide.
    const int spare=int(extra*2/3);
    const int reserve=spare/3;
    const float shift=spare>0 ? 3.f*(reserve+(layout>>8)%(spare-2*reserve+1))-extra : 0.f;
    // Saltglass and the exchange keep their entrances on the inland-facing
    // side. Sunlit windows across the street are let to cafes and retailers.
    const V2 facing=dir(lot.yaw);
    const bool inland=std::abs(facing.y)>.5f ? facing.y<0 : facing.x<0;
    const bool crown=zone==Zone::Crown;
    const bool branded=!market && (!crown || inland) &&
                       mixBits(lot.seed^0x9d505u)%(zone==Zone::Helix ? 25 : 5)==0;
    const bool closed=!branded && !loading && mixBits(lot.seed^0x93ca1u)%(crown ? 12 : 6)==0;
    const unsigned style=mixBits(lot.seed^0x1a9703u);
    unsigned choice=style>>6;
    if (crown) choice=2*choice+unsigned(inland);
    // The shortest leases are six metres in the market and eighteen including
    // the side yard at the station. Count from the lot centre before door offsets.
    if (market || zone==Zone::Northline) {
        const float along=std::abs(facing.y)>.5f ? lot.base.x : lot.base.y;
        if (market) {
            constexpr unsigned stalls[]={2,4,0,6};
            choice=stalls[unsigned(std::floor(std::abs(along)/6.f))%4]+unsigned(!inland);
        } else {
            constexpr unsigned station[]={5,0,3,2,4,7,1,6};
            choice=station[(unsigned(std::floor(std::abs(along)/18.f))+(inland ? 0 : 4))%8];
        }
    }
    const auto [lease,room]=trade(zone,choice,branded);
    std::string_view name=lease;
    if (market && closed && room==10) name="EMPTY BINS";
    if (zone==Zone::Northline && branded && choice==0) name="Shift pickup";
    return {name,room,half,shift,door,side,choice,inland,branded,closed};
}

void shopGeometry(Tile& out,const City& city,const Lot& lot,int detail) {
    if (out.mesh.layout || lot.landmark!=Landmark::None || lot.use==Lot::Use::Infill || lot.size.y<6) return;
    const Zone zone=lot.zone;
    if (lot.zone==Zone::Lantern && lanternAuction(out,city,lot,detail)) return;
    if (lot.zone==Zone::Helix && helixGallery(out,city,lot,detail)) return;
    if (lot.zone==Zone::Crown && boxesFrontage(out,city,lot,detail)) return;
    if (lot.zone==Zone::Breakwater && breakwaterWorks(out,city,lot,detail)) return;
    if (lot.zone==Zone::Kiln && glazePortRoad(out,city,lot,detail)) return;
    if (lot.zone==Zone::Northline && paperQuarter(out,city,lot,detail)) return;
    if (lot.zone==Zone::WestQuay && netloftShops(out,city,lot,detail)) return;
    const bool loading=zone==Zone::Kiln || zone==Zone::Breakwater;
    const bool market=zone==Zone::Lantern,crown=zone==Zone::Crown;
    const bool wide=lot.size.y>=9;
    const unsigned layout=mixBits(lot.seed^0xe09a37u),style=mixBits(lot.seed^0x1a9703u);
    auto [name,room,half,shift,door,side,choice,inland,branded,closed]=shopfront(lot);
    const float display=loading || !wide ? 1.5f*side : 3.f*side;
    const float other=door!=0 && wide ? 0.f : -display;
    const float extra=lot.size.y*.5f-half;
    const bool campaign=!closed && ((crown && branded) || (zone==Zone::WestQuay && room!=8)
                                    || (zone==Zone::Helix && (room==8 || room==6)))
                        && mixBits(lot.seed^0x518c09u)%8==0;
    const RGB light=shopLight(zone,room);
    const RGB tube=tubeColor(zone,room,style);
    constexpr RGB stallPaint[]={0x762b2c,0x284448,0x583829,0x2e343a,0x92322c,0x444c32};
    const RGB paint=market ? stallPaint[(style>>11)%6] : tint(finish(zone),.75f+.13f*(style%5));
    // Reserve enamel for the diner, broth counter and night market so
    // the printed light boxes don't run together along the street.
    const bool paper=!closed && !branded && (layout&128) &&
                     (!market || room==10 || room==11 || room==14 || room==7);
    // At distance the single face stands in for both the lettering and its ground.
    const Mat distantSign=paper ? signPaper(tube) : lit(mixColor(paint,branded?markColor(zone):tube,.55f),.96f);
    const float signWidth=std::min(2*half-1.f,branded ? 7.3f : 2.36f+.34f*name.size()+.21f*(style%4));
    const float signY=side*(half-signWidth*.5f-.42f)*((style&8) ? .92f : -.55f);
    const float signZ=market ? 3.63f : 3.55f+.03f*((style>>4)%4);
    Frame origin=pose(lot.base,lot.yaw).compose(pose({lot.size.x*.5f,shift,0},0));
    // On the ridge, seat the steps on the street side of the sloping parcel.
    origin.origin.z+=clamp(terrainAt(origin.point({1.3f,door,0}).xy())-lot.base.z,-.8f,.60f);
    Geo g{out.mesh,origin};
    if (detail>=2) {
        if (!closed) {
            front(g,.24f,signY,signZ,signWidth,.76f,distantSign);
            front(g,.23f,door,1.63f,2.3f,2.36f,lit(light,1.02f));
        }
        return;
    }

    if (zone==Zone::Helix && (lot.streetSides[0] || lot.streetSides[1]))
        campusCorner(g,city,lot,shift,half,detail);

    // Preserve the same shop boundaries and lit slots through the distance swap.
    const float hatchSide=shift>0 ? -1.f : 1.f;
    const bool service=closed || (!branded && !crown && layout%5==0);
    const bool vending=!market && (layout&16) && style%6==0;
    unsigned seen=closed ? 0u : (1u<<room) | (1u<<adjoiningRoom(room));
    // Keep hotel guests in the lounge and the trading desks together.
    int sideRoom=0;
    if (wide && !service && !loading) {
        if (crown && room==13) sideRoom=4;
        else if (crown && (room==0 || room==3)) sideRoom=1;
        else sideRoom=nextShop(zone,style>>16,seen).second;
        seen|=1u<<sideRoom;
    }
    bool hasShutter=service;
    bool hasSign=false;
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
            if (!loading) {
                if (kind==Provisions && ((seen & (1u<<9)) || (layout&16)==0 || style%3)) kind=Lounge;
                if (kind==Shutter && (hasShutter || (crown && !inland))) kind=Lounge;
                if (kind==Service && (hasSign || market)) kind=Lounge;
                hasShutter|=kind==Shutter;
                hasSign|=kind==Service;
            }
            bool hatch=loading && sign==hatchSide && i==0;
            const unsigned wingSeed=wing.next();
            Geo bay=g.local({0,y,0});
            // Only replace the selected bays. Leave the booking hatch,
            // primary roller and adjoining tenants in their original positions.
            const bool washer=zone==Zone::Kiln && lot.seed==0x63935ae5u && sign>0 && i==3;
            const bool kiln=zone==Zone::Kiln && lot.seed==0x99a8f4ceu && sign<0 && i==2;
            const bool bench=zone==Zone::WestQuay && lot.seed==0x9e27b222u && sign>0 && i==0;
            if (!detail && ((kind==Shutter && (washer || kiln)) || (kind==Lounge && bench))) {
                const float w=pitch-.38f;
                const float depth=bench ? .95f : .57f;
                shopBlock(bay,depth,0,2.96f,depth,w+.25f,.72f,anodized);
                if (bench) {
                    reveal(bay,w,.86f,light,wingSeed);
                    ferryBench(bay,w);
                } else if (washer) binWasher(bay,w);
                else firingArch(bay,w);
                continue;
            }
            wingBay(bay,city,pitch,zone,wingSeed,kind,seen,loading,hatch,branded,detail);
        }
    }

    if (market || zone==Zone::Northline || zone==Zone::Highbank) {
        for (float sign : {-1.f,1.f})
            if (lot.streetSides[sign>0])
                cornerShop(out,city,lot,sign,room,paint,closed,seen,detail);
    }

    canopy(g,half,zone,light,tube,closed,paint,style,detail);
    if (detail && (market || zone==Zone::Northline)) {
        // Keep the back planes in the same place as the close cutaways.
        // The sill and lintel project almost a metre past the stock.
        front(g,.04f,0,1.91f,2*half,4.08f,anodized);
        for (float edge : {-1.f,1.f})
            front(g.local({.55f,edge*half,0},edge*Pi*.5f),0,0,1.91f,1.02f,4.08f,anodized);
        front(g,1.06f,0,3.46f,2*half,.98f,anodized);
        if (closed) {
            if (market) front(g,.06f,0,1.84f,2*half,.12f,tidePaint);
            return;
        }
        front(g,1.08f,signY,signZ,signWidth,.76f,distantSign);
        g.interior({.19f,door,1.46f},read,adjoiningRoom(room),2.18f,2.18f,1.92f);
        front(g,.25f,door,1.46f,.078f,2.18f,anodized);
        front(g,.20f,door,2.68f,2.18f,.12f,lit(light,3));
        g.interior({.07f,display,1.53f},read,room,2.32f,2.62f,2.82f);
        front(g,1.02f,display,.36f,2.34f,.88f,anodized);
        front(g,1.01f,display,2.70f,2.30f,.11f,lit(light,2.1f));
        if (wide && !service) {
            g.interior({.08f,other,1.42f},read,sideRoom,2.32f,2.83f,2.32f);
            front(g,1.02f,other,.36f,2.34f,.88f,anodized);
        }
        return;
    }
    if (detail) {
        // Spend the hidden rear and underside faces on the door and window bars.
        shopBlock(g,1.06f,0,-.13f,1.04f,half*2,4.08f,anodized);
        if (closed) return;
        g.interior({1.08f,door,1.54f},read,adjoiningRoom(room),2.30f,2.48f,1.92f);
        front(g,1.115f,door,1.39f,.078f,2.18f,anodized);
        front(g,1.09f,door,2.61f,2.22f,.26f,lit(light,3));
        front(g,1.08f,signY,signZ,signWidth,.76f,distantSign);
        if (loading) {
            front(g,1.08f,display,2.13f,wide?3.8f:1.8f,.36f,lit(light,1.68f));
        } else {
            g.interior({1.08f,display,1.75f},read,room,2.34f,1.82f,2.82f);
            if (!branded && !campaign && room!=6 && room!=8)
                front(g,1.12f,display+displayRail(room),1.61f,.072f,1.54f,anodized);
            front(g,1.09f,display,2.55f,2.30f,.33f,lit(light,3));
            if (wide && !service) {
                g.interior({1.08f,other,1.41f},read,sideRoom,2.17f,1.85f,2.32f);
                if (!vending) front(g,1.12f,other+(sideRoom==9 ? 0.f : displayRail(sideRoom)),1.41f,.072f,1.85f,anodized);
                front(g,1.08f,other,2.59f,2.21f,.14f,lit(light,2.15f));
            }
        }
        return;
    }

    const Mat frame=market ? lacquer(tint(paint,1.24f)) : crown ? steel(0x786452,.36f) :
                    (style&128) ? anodized : steel(mixColor(paint,0xbcc2bd,.32f),.44f);
    entrance(g.local({0,door,0}),zone,branded,light,closed,tube,room,frame);
    if (loading) {
        rollerDoor(g.local({0,display,0}),wide?6.f:3.f,zone,branded,&city);
    } else {
        Geo window=g.local({0,display,0});
        if (closed && market) marketGate(window,frame);
        else if (closed) rollerDoor(window,3,zone,false,&city);
        else windowBay(window,zone,light,branded,campaign,room,frame,choice,style);
        if (wide) {
            Geo bay=g.local({0,other,0});
            if (service && market) marketGate(bay,frame);
            else if (service) rollerDoor(bay,3,zone,false,&city);
            else displayCase(bay,zone,shopLight(zone,sideRoom),tube,layout,vending,sideRoom,frame);
        }
    }
    // Keep the lease's original sign cabinet when traders repaint the board.
    const unsigned board=(style>>16)%4;
    if (market && (room==10 || room==9) && board<3) {
        constexpr std::string_view returns[]={"RIMEHOOK","BIN RETURN","CRATE DROP"};
        constexpr std::string_view grocer[]={"Wick Foods","LATE GROCER","PORT CO-OP"};
        constexpr std::string_view bar[]={"Salt cod","Cod & roe","Blue Fin"};
        constexpr std::string_view auction[]={"Trawl sale","Day catch","SABLE ICE"};
        name=room==9 ? grocer[board] : closed ? returns[board] : choice==0 ? bar[board] : auction[board];
    }
    fascia(g.local({0,signY,signZ}),zone,signWidth,layout>>5,branded,closed,paper,tube,name,paint);
    if (closed) return;
    if (!loading && ((crown && !inland) || ((layout&2) && (branded || style%3==0))))
        blade(g.local({0,side*(half-.08f),0}),zone,tube,branded,paint,room,!branded && (style&32));
    if (branded || (layout&4)) {
        const float lumens=branded ? 810.f : 490.f+75.f*((style>>9)%5);
        out.lights.push_back({g.frame.point({.80f,door,2.73f}),light,6,lumens,
                              g.frame.vector(unit(V3{.64f,0,-1})),branded ? 38.f : 33.f});
    }
}
} // namespace night

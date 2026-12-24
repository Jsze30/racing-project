#include "NSMesh.h"

namespace night {
namespace {

// Extrusions and fittings have a continuous finish. Reserve riveted sheet
// for the wide panels, where the fasteners can stay at their actual scale.
constexpr Mat anodized{0x495259,.43f,.63f,.04f};
constexpr Mat nickel{0xabb4b4,.31f,.68f,.07f};
constexpr Mat brass{0xc79c64,.32f,.65f,.14f};
constexpr V3 read{0,-1,0};
constexpr Mat stone{0x686765,.65f,0,0,Surface::Concrete};
constexpr Mat shadow{0x15191d};
constexpr RGB ivory = 0xffe7ba;
constexpr Mat tidePaint=lit(0x386989,.58f);

void front(Geo g,float x,float y,float z,float width,float height,Mat m) {
    const float l=y-width*.5f, r=y+width*.5f, b=z-height*.5f, t=z+height*.5f;
    const float tile=m.surface==Surface::Metal ? 1.6f : 2.4f;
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
         {"RIDGE CAFE",8},{"Market",9},{"WASH HOUSE",15},{"ROOMS",4}}
    };
    if (branded) {
        constexpr int rooms[]={13,8,3,14,10,8,15,15};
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

void rollerDoor(Geo g,float width,Zone zone,bool branded) {
    const bool freezer=zone==Zone::Kiln;
    const float w=width-.64f;
    g.box({.32f,0,1.38f},{.54f,width-.54f,2.94f},shadow);
    front(g,.60f,0,1.42f,w,2.76f,Mat{freezer ? 0x42494au : 0x363e43u,.52f,.53f,.08f,Surface::Metal});
    for (int i=1;i<16;++i) {
        float z=.17f*i;
        // The folded seam casts a narrow shadow below its galvanized edge.
        front(g,.61f,0,z,w,.025f,shadow);
        g.quad({.615f,-w*.5f,z+.012f},{.615f,w*.5f,z+.012f},
               {.60f,w*.5f,z+.038f},{.60f,-w*.5f,z+.038f},steel(0x737b7d,.48f));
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

void kiosk(Geo g,RGB tube,int campaign) {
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
        kiosk(g,tube,(seed>>12)%8);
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
                (seed>>(i+4))&1,0xdbe3b9);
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

void serviceBay(Geo g,float w,RGB tube,RGB light,unsigned seed,bool freight) {
    const float top=freight ? 2.34f : (seed&1) ? 1.98f : 1.61f;
    front(g,.10f,0,1.33f,w,3.26f,Mat{seed&4 ? 0x61727au : 0x675954u,.61f,.52f,.22f,Surface::Metal});
    for (float z=.22f;z<top;z+=.25f)
        front(g,.115f,0,z,w,.037f,shadow);
    const int panes=std::max(1,int(w/1.34f));
    for (int i=0;i<panes;++i) {
        float y=w*((i+.5f)/panes-.5f);
        const bool litPane=i==int(seed%panes) || ((seed>>(i+5))&1);
        front(g,.12f,y,(top+2.85f)*.5f,w/panes-.18f,2.85f-top,
              litPane ? lit(light,freight?1.25f:.52f) : glass());
    }
    for (float side : {-1.f,1.f}) {
        float y=side*(w*.5f-.08f);
        g.box({.24f,y,1.35f},{.4f,.18f,3.2f},anodized);
        if (freight) {
            for (float z : {.36f,.58f,.80f})
                front(g,.45f,y,z,.16f,.10f,lit(tube,.72f));
        } else {
            front(g,.45f,y,1.91f,.05f,1.38f,lit(light,1.65f));
        }
    }
    if (freight) {
        front(g,.13f,0,1.35f,1.49f,.52f,shadow);
        lettering(g,{.145f,0,1.35f},seed&2 ? "IN" : "OUT",.43f,lit(ivory,1.4f));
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

void wingBay(Geo g,float width,Zone zone,unsigned seed,int kind,unsigned& seen,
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
        serviceBay(g,w,tube,light,seed,loading);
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

    const bool raised=city.landHeight(g.frame.point({.72f,0,0}).xy())>=g.frame.origin.z;
    if (fish) {
        // The chipped returns rack stands on a salt-proof kerb. Close its
        // ends here because the wider corner bays have no flanking jambs.
        const float lip=raised ? .01f : -.23f;
        shopBlock(g,1.26f,0,-.40f,1.13f,2.40f,lip+.40f,stone);
        for (float side : {-1.f,1.f})
            stile(g,.35f,1.26f,side*1.18f,.04f,lip,.775f,anodized);
        iceCounter(g.local({.24f,0,-.14f}),raised);
        // Clip the lot ticket to the rim of the drained tray.
        front(g,1.352f,.73f,.93f,.54f,.24f,signPaper(light));
        constexpr std::string_view catchTags[]={"COD","HAKE","BREAM","BASS"};
        lettering(g,{1.362f,.73f,.93f},catchTags[boat],.16f,shadow);
        return;
    }
    if (!raised) shopBlock(g,1.18f,0,-.4f,1.05f,2.28f,.40f,anodized);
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

} // namespace

void shopGeometry(Tile& out,const City& city,const Lot& lot,int detail) {
    if (out.mesh.layout || lot.landmark!=Landmark::None || lot.size.y<6) return;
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
            wingBay(bay,pitch,zone,wingSeed,kind,seen,loading,hatch,branded,detail);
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
        rollerDoor(g.local({0,display,0}),wide?6.f:3.f,zone,branded);
    } else {
        Geo window=g.local({0,display,0});
        if (closed && market) marketGate(window,frame);
        else if (closed) rollerDoor(window,3,zone,false);
        else windowBay(window,zone,light,branded,campaign,room,frame,choice,style);
        if (wide) {
            Geo bay=g.local({0,other,0});
            if (service && market) marketGate(bay,frame);
            else if (service) rollerDoor(bay,3,zone,false);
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

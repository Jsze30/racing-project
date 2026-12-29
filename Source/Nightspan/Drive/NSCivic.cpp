#include "NSPlaces.h"
#include <algorithm>

// The places that make streets a city: fuel, school, clinic, building site, chapel, market hall, coaches and football.
// Each faces its street at +X. The seed mirrors it and picks its finishes, and the light is painted and baked as in NSPlaces.
namespace night::places {
namespace {

struct Site {Kind kind; V2 p,size; float yaw;};
constexpr Site Sites[]{
    // Crown
    {Kind::School,{-1541.0f,-938.4f},{44,60},1.5708f},
    {Kind::Clinic,{-2844.0f,-385.6f},{36,46},-1.5708f},
    {Kind::Chapel,{-3025.1f,-530.5f},{36,28},2.8796f},
    {Kind::Football,{-953.6f,-9.0f},{80,50},-0.0000f},
    {Kind::Fuel,{-779.5f,4.2f},{30,46},0.0000f},
    {Kind::Rising,{-866.5f,12.0f},{40,44},3.1416f},
    {Kind::Coaches,{-141.5f,-820.0f},{36,60},1.2764f},
    // Lantern
    {Kind::Playground,{-2864.0f,362.5f},{28,32},1.5708f},
    {Kind::Skate,{-1025.6f,433.0f},{26,36},3.1416f},
    {Kind::Firehouse,{-1156.0f,850.6f},{36,34},1.5708f},
    {Kind::Fuel,{-2152.0f,768.6f},{30,46},-1.5708f},
    {Kind::Fuel,{-1531.4f,822.0f},{30,46},-0.0000f},
    {Kind::School,{-1538.4f,519.0f},{44,60},-0.0000f},
    {Kind::Clinic,{-1679.5f,631.0f},{36,46},-0.0000f},
    {Kind::Chapel,{-2377.0f,209.5f},{36,28},-1.5708f},
    {Kind::Chapel,{-1167.9f,570.6f},{36,28},1.5708f},
    {Kind::Hall,{-2668.5f,237.7f},{36,50},0.7610f},
    {Kind::Hall,{-1465.6f,353.0f},{36,50},3.1416f},
    {Kind::Coaches,{-2863.5f,215.0f},{36,60},3.1416f},
    // West Quay
    {Kind::Playground,{-1730.0f,1725.5f},{28,32},-1.5708f},
    {Kind::Firehouse,{-1817.2f,2024.5f},{36,34},1.2278f},
    {Kind::Fuel,{-2426.9f,2166.5f},{30,46},1.5708f},
    {Kind::School,{-2861.6f,1753.0f},{44,60},3.1416f},
    {Kind::School,{-1981.5f,2079.0f},{44,60},1.2278f},
    {Kind::Rising,{-2936.4f,1652.0f},{40,44},-0.0000f},
    {Kind::Football,{-1542.4f,1214.0f},{52,80},-0.0000f},
    {Kind::Rising,{-1461.5f,1730.4f},{40,44},-3.1416f},
    {Kind::Clinic,{-2936.5f,1971.0f},{36,46},-0.0000f},
    // Kiln
    {Kind::Fuel,{1468.6f,1138.0f},{30,46},-0.0000f},
    {Kind::Fuel,{2312.1f,1142.6f},{30,46},-0.6781f},
    {Kind::School,{1159.9f,706.6f},{44,60},1.5708f},
    {Kind::Coaches,{887.9f,1427.8f},{36,60},-2.5749f},
    {Kind::Football,{1269.0f,1057.5f},{52,80},-1.5708f},
    {Kind::School,{2108.6f,2124.4f},{44,60},1.9138f},
    {Kind::Football,{2160.8f,1635.7f},{52,80},0.7448f},
    // Helix
    {Kind::Playground,{2125.5f,-615.0f},{28,32},3.1416f},
    {Kind::Skate,{618.0f,-868.5f},{26,36},-1.5708f},
    {Kind::Fuel,{2341.0f,-451.4f},{30,46},1.5708f},
    {Kind::School,{834.5f,-225.0f},{60,50},3.1416f},
    {Kind::Coaches,{1770.6f,-367.0f},{36,60},-0.0000f},
    {Kind::Football,{939.6f,0.0f},{52,80},3.1416f},
    {Kind::Fuel,{819.5f,1.0f},{30,46},3.1416f},
    {Kind::School,{2809.0f,-373.6f},{60,50},-1.5708f},
    // Breakwater
    {Kind::Football,{-339.6f,1246.1f},{52,80},-0.0000f},
    {Kind::Firehouse,{-268.5f,1247.1f},{36,34},3.1416f},
    // Northline
    {Kind::Playground,{920.8f,-1561.0f},{28,32},-3.1416f},
    {Kind::Firehouse,{2282.6f,-1181.6f},{36,34},1.5708f},
    {Kind::Clinic,{2185.6f,-1210.0f},{36,46},2.1650f},
    {Kind::Hall,{1465.6f,-1753.0f},{36,50},0.0000f},
    {Kind::Football,{937.5f,-1315.0f},{52,80},-3.1416f},
};

} // namespace

Lot civicLot(Kind kind,V2 p,V2 size,float yaw) {
    const float height=kind==Kind::Rising ? 45 : kind==Kind::Chapel ? 32 : kind==Kind::Clinic ? 24 : 16;
    Lot lot{{{p,0},size,yaw,height,Fixture::Solid,std::uint8_t(kind)},zoneAt(p)};
    lot.use=Lot::Use::Court;
    lot.seed=mixBits(unsigned(int(p.x)*73856093)^unsigned(int(p.y)*19349663));
    return lot;
}

std::vector<Lot> civicSites() {
    std::vector<Lot> lots;
    for (const Site& s:Sites) lots.push_back(civicLot(s.kind,s.p,s.size,s.yaw));
    return lots;
}

std::vector<Lot> cornerSquares() {
    return {civicLot(Kind::Market,{1234.5f,-679.5f},{20,45},Pi*.5f),civicLot(Kind::Terrace,{1178,-679.5f},{20,18},Pi*.5f)}; // Helix, by Glass Duty.
}

float turnOf(const Lot& lot) {return lot.seed&1 ? 1.f : -1.f;}

std::vector<V2> mouths(Kind kind,V2 h,float m) {
    switch (kind) {
    case Kind::Fuel: return {{h.y-5,7},{5-h.y,7}};
    case Kind::Coaches: return {{h.y-5.5f,8},{5.5f-h.y,8}};
    case Kind::Clinic: return {{m*(h.y-5.4f),7}};
    case Kind::Rising: return {{m*(h.y-9.5f),6.6f}};
    case Kind::Firehouse: return {{4.9f-h.y,5},{16.1f-h.y,5}};
    default: return {};
    }
}

bool atMouth(const City& city,V2 p,float margin) {
    return std::any_of(city.civic.begin(),city.civic.end(),[&](const Lot& lot) {
        const V2 d=rotate(p-lot.base.xy(),-lot.yaw),h=lot.size*.5f;
        if (d.x<h.x || d.x>h.x+20 || std::abs(d.y)>h.y+margin) return false;
        const auto ways=mouths(static_cast<Kind>(lot.variant),h,turnOf(lot));
        return std::any_of(ways.begin(),ways.end(),[&](V2 way) {return std::abs(d.y-way.x)<way.y*.5f+margin;});
    });
}

std::string upper(Zone zone) {
    std::string name{zoneName(zone)};
    for (char& c:name) if (c>='a' && c<='z') c=char(c-32);
    return name;
}

void windows(Geo f,float width,float sill,float storey,int floors,V2 pane,float pitch,const std::array<int,4>& rooms,Mat frame,unsigned seed,int detail) {
    const int n=std::max(1,int(width/pitch));
    const float step=width/float(n);
    for (int row=0;row<floors;++row) {
        const float z=sill+storey*float(row)+pane.y*.5f;
        if (detail>=2) {facePanel(f,{.03f,0,z},width*.94f,pane.y*.75f,lit(0xffcf96,.42f)); continue;}
        for (int i=0;i<n;++i) {
            const float y=step*(float(i)+.5f-.5f*float(n));
            const unsigned v=mixBits(seed+unsigned(row*61+i));
            const bool on=v%8<5;
            if (detail) {facePanel(f,{.03f,y,z},pane.x,pane.y,lit(on ? 0xffcf96 : 0x37464f,on ? .8f : .1f)); continue;}
            f.interior({.03f,y,z},{0,-1,0},rooms[v>>4&3],pane.x,pane.y,on ? 2.2f : .45f);
            f.box({.09f,y,z-.5f*pane.y-.05f},{.24f,pane.x+.24f,.1f},frame);
            facePanel(f,{.07f,y,z+.5f*pane.y+.05f},pane.x+.2f,.12f,frame);
            for (float s:{-1.f,0.f,1.f}) facePanel(f,{.07f,y+s*.5f*pane.x,z},s==0 ? .06f : .10f,pane.y,frame);
            facePanel(f,{.07f,y,z+.18f*pane.y},pane.x,.05f,frame);
        }
    }
}

namespace {

constexpr RGB Warm=0xffd9a0,Daylight=0xeaf6ff;
constexpr std::array<int,4> Shops{8,9,10,11},Halls{12,13,14,15},Offices{0,1,2,3};
constexpr RGB Coats[]{0xede7dc,0x344456,0xbbc6ce,0x983b35,0x38695f,0xb9a991,0x376291,0x565257};

// From the front of a place to the footway of its street.
float verge(const Plot& p) {
    const Hit street=p.city.sample(p.g.frame.point({p.h.x,0,0}));
    return street.valid() ? clamp(street.distance-street.halfWidth-3.25f,0.f,14.f) : 0.f;
}
void approach(const Plot& p,float y,float width,Mat m) { // A lane or a path from the footway.
    const float room=verge(p);
    if (p.detail<2 && room>.3f) p.lay({p.h.x+room*.5f,y},{room,width},m,.012f);
}

void lanes(const Plot& p,Kind kind,float m,Mat surface) {
    for (V2 w:mouths(kind,p.h,m)) approach(p,w.x,w.y,surface);
}

// Letters as large as they may be, on a wall that looks towards +X.
void sign(Geo f,V3 at,std::string_view text,float high,float most,RGB color,int detail,float power=3.2f) {
    const float size=std::min(high,most/(.62f*float(text.size())));
    if (detail<2 || size>1.1f) f.text(at,{0,-1,0},Up,text,size,lit(color,power),.62f);
}

// Walls under a flat roof with its parapet.
void house(Geo g,V2 size,float top,Mat wall,RGB roof,int detail) {
    block(g,{},{size,top},wall);
    flatRoof(g,size,top,roofing(Roofing::Gravel,roof),wall,{0x8f9492,.6f,.2f},false,detail);
}

// A gable roof along X with its two end walls.
void gable(Geo g,V2 size,float eaves,float ridge,float over,Mat roof,Mat wall) {
    const float x=size.x*.5f,y=size.y*.5f,slope=(ridge-eaves)/y,low=eaves-slope*over;
    for (float s:{-1.f,1.f}) {
        Geo f=g.local({},s>0 ? 0 : Pi);
        f.tri({x,-y,eaves},{x,y,eaves},{x,0,ridge},wall);
        f.quad({x+over,-y-over,low},{x+over,0,ridge},{-x-over,0,ridge},{-x-over,-y-over,low},roof,{size.x*.4f,y*.5f});
        f.quad({x+over,0,ridge},{x+over,-y-over,low},{x+over,-y-over,low-.22f},{x+over,0,ridge-.22f},{tint(roof.color,.7f),.7f});
        f.quad({x+over,y+over,low},{x+over,0,ridge},{x+over,0,ridge-.22f},{x+over,y+over,low-.22f},{tint(roof.color,.7f),.7f});
        f.quad({-x-over,-y-over,low-.22f},{x+over,-y-over,low-.22f},{x+over,-y-over,low},{-x-over,-y-over,low},{tint(roof.color,.7f),.7f});
    }
}

// A picture frame of light and a cross that one sees from both ways of the street.
void cross(Geo f,V3 at,float size,RGB color,float power) {
    facePanel(f,at,size,size*.34f,lit(color,power));
    for (float s:{-1.f,1.f}) facePanel(f,at+Up*(s*size*.335f),size*.34f,size*.33f,lit(color,power));
}

void parked(const Plot& p,V2 at,float yaw,Rng& rng,int style=-1,RGB color=0,bool full=false) {
    TrafficCar car;
    const int pick=rng.index(10);
    car.style=style>=0 ? style : pick<6 ? 0 : 3;
    car.color=color ? color : Coats[rng.index(8)];
    if (p.detail<2) parkedCar(p.tilted(at,yaw),p.city,car,p.detail,false,!full);
}

void crowd(const Plot& p,std::initializer_list<V3> spots,Rng& rng) { // Where they stand and their yaw.
    for (const V3& s:spots) person(p.at(s.xy(),s.z+rng.range(-.3f,.3f)),rng.next());
}

void bikes(const Plot& p,V2 at,float yaw,int count) { // Leaning on low hoops, along the rack's own Y.
    constexpr RGB frames[]{0xd9542b,0x2f8fc4,0xe8b23a,0x3fa56e,0xe4e6e2,0x7d5bc0};
    Geo g=p.at(at,yaw);
    if (g.fixture({1.7f,.6f*float(count)},1.05f,{},Fixture::CycleStand) || p.detail>=2) return;
    for (int i=0;i<count;++i) {
        const float y=.6f*(float(i)+.5f-.5f*float(count));
        const Mat m{frames[(i*5+count)%6],.4f,.2f,.03f};
        if (p.detail) {if (i%2) facePanel(g.local({},Pi*.5f),{y,0,.5f},1.5f,.8f,m); continue;}
        for (float x:{-.52f,.52f}) g.torus({x,y,.34f},{0,1,0},.31f,.025f,rubber(),9,3);
        g.beam({-.52f,y,.34f},{-.12f,y,.34f},.04f,.04f,m);
        g.beam({-.12f,y,.34f},{.40f,y,.82f},.05f,.05f,m);
        g.beam({-.22f,y,.82f},{.40f,y,.82f},.04f,.04f,m);
        g.beam({-.12f,y,.34f},{-.24f,y,.92f},.04f,.04f,m);
        g.beam({.52f,y,.34f},{.38f,y,.98f},.04f,.04f,m);
        g.box({-.26f,y,.95f},{.26f,.13f,.06f},dark);
        g.beam({.36f,y-.24f,1.0f},{.36f,y+.24f,1.0f},.035f,.035f,dark);
    }
}

// ---- Fuel ----

struct Brand {std::string_view name; RGB color,light;};
Brand brandOf(Zone zone) {
    switch (zone) {
    case Zone::Lantern: return {"WICK FUEL",0xb12a30,0xff5a3c};
    case Zone::WestQuay: return {"WAKE FUEL",0x1f5f92,0x6fc8ff};
    case Zone::Kiln: return {"RIMEHOOK FUEL",0xd06a1f,0xffa43a};
    case Zone::Helix: return {"ORBIT CHARGE",0x127a80,0x5ff0e0};
    case Zone::Northline: return {"FANLIGHT FUEL",0x6d4a86,0xc9a4ff};
    case Zone::Highbank: return {"REDWATCH FUEL",0x2f6b4c,0x8ff0a8};
    default: return {"SABLE FUEL",0x1f4a43,0xffcf70};
    }
}

void pump(Geo g,const Brand& b,int detail) { // Hoses on both sides, +X and -X.
    if (g.fixture({.6f,1.1f},1.95f)) return;
    g.box({0,0,.95f},{.52f,1.f,1.7f},white);
    g.box({0,0,1.92f},{.6f,1.08f,.26f},{b.color,.4f,.2f,.1f});
    if (detail) return;
    for (float s:{-1.f,1.f}) {
        Geo f=g.local({},s>0 ? 0 : Pi);
        facePanel(f,{.27f,0,1.42f},.62f,.34f,lit(0xbfe8ff,2.2f));
        facePanel(f,{.27f,0,.9f},.86f,.5f,{b.color,.4f,.2f,.06f});
        for (float y:{-.3f,0.f,.3f}) {
            f.box({.33f,y,1.12f},{.12f,.12f,.22f},y==0 ? Mat{0xe8b23a,.5f} : dark);
            f.beam({.38f,y,1.04f},{.42f,y*1.3f,.34f},.04f,.04f,dark);
            f.beam({.42f,y*1.3f,.34f},{.28f,y*1.3f,.62f},.04f,.04f,dark);
        }
    }
}

void priceBoard(Geo g,const Brand& b,unsigned seed,int detail) { // Read from +X and -X.
    constexpr float w=2.6f,top=8.2f;
    if (g.fixture({.5f,w},top)) return;
    g.box({0,0,top*.5f},{.42f,w,top},dark);
    for (float s:{-1.f,1.f}) {
        Geo f=g.local({},s>0 ? 0 : Pi);
        facePanel(f,{.22f,0,top-1.15f},w-.16f,2.1f,lit(b.color,1.5f));
        if (detail>=2) continue;
        // A drop of fuel over the name.
        f.cone({.18f,0,top-1.05f},{.25f,0,top-1.05f},.46f,.46f,lit(0xffffff,2.6f),detail ? 6 : 14);
        f.tri({.255f,-.40f,top-.84f},{.255f,.40f,top-.84f},{.255f,0,top-.22f},lit(0xffffff,2.6f));
        sign(f,{.24f,0,top-1.88f},b.name,.5f,w-.3f,0xffffff,detail);
        constexpr std::string_view kinds[]{"95","98","DIESEL","KWH"};
        for (int i=0;i<4;++i) {
            const float z=top-2.75f-1.02f*float(i);
            const int cents=(i==3 ? 38 : 164+9*i)+int(seed>>(3*i)&7);
            const std::string price{char('0'+cents/100),'.',char('0'+cents/10%10),char('0'+cents%10)};
            f.text({.23f,.75f,z},{0,-1,0},Up,kinds[i],i==2 ? .27f : .44f,lit(0xffffff,2.f),.62f);
            f.text({.23f,-.5f,z},{0,-1,0},Up,price,.58f,lit(i==3 ? 0x62ff9a : 0xffc23a,3.4f),.62f);
        }
    }
}

} // namespace

void fuelStation(const Plot& p,Zone zone,const Look& k,float m,Rng rng) {
    const Brand b=brandOf(zone);
    const int shape=rng.index(3),shopRoom=rng.index(4);
    const unsigned seed=rng.next();
    const bool wash=p.h.y>=22;
    ground(p,k,{0x7d8083,.44f,0,0,Surface::Asphalt},false);
    lanes(p,Kind::Fuel,m,{0x7d8083,.44f,0,0,Surface::Asphalt});
    // Two islands under the roof, cars on both sides of each.
    const float cx=p.h.x-12.4f,cy=-m*(wash ? 5.f : 3.f),roof=5.3f,reach=11;
    const Mat fascia{0xeef0ec,.4f,.05f,.10f};
    for (float x:{-3.7f,3.7f}) {
        kerbs(p,{cx+x,cy},{.75f,7.2f},stone,.14f);
        if (p.near()) p.lay({cx+x,cy},{1.4f,14.2f},stone,.13f);
        for (float y:{-3.6f,3.6f}) pump(p.at({cx+x,cy+y}),b,p.detail);
        for (float y:{-6.4f,6.4f}) {
            Geo leg=p.at({cx+x,cy+y});
            if (leg.fixture({.4f,.4f},roof) || p.detail>=2) continue;
            leg.box({0,0,roof*.5f},{.34f,.34f,roof},fascia);
            if (!p.detail) leg.box({0,0,1.1f},{.4f,.4f,.5f},{b.color,.4f,.2f,.06f});
        }
        if (!p.detail) {
            collectionBin(p.at({cx+x,cy}),b.color,0);
            if (p.draws()) p.at({cx+x,cy+1.1f}).box({0,0,.45f},{.3f,.3f,.6f},{0x2f8fc4,.4f}); // Water for the windscreen.
        }
    }
    parked(p,{cx+6.1f,cy+3.6f},Pi*.5f,rng,-1,0,true);
    parked(p,{cx-1.35f,cy-3.4f},Pi*.5f,rng);
    if (seed%3) parked(p,{cx-6.1f,cy+3.2f},-Pi*.5f,rng,1);
    Geo top=p.at({cx,cy});
    top.roof({0,0,roof+.4f},{13.4f,2*reach,.9f});
    if (p.draws()) {
        const float hx=6.7f;
        if (shape==1) { // Two wings that rise to the sides.
            for (float s:{-1.f,1.f}) {
                Geo wing=top.local({},s>0 ? 0 : Pi);
                const V3 a{0,-reach,roof},c{hx,-reach,roof+1.5f},d{hx,reach,roof+1.5f},e{0,reach,roof},up=Up*.5f;
                wing.quad(a+up,c+up,d+up,e+up,fascia);
                wing.quad(e,d,c,a,{0xe6ecea,.5f,0,.24f});
                wing.quad(c,d,d+up,c+up,{b.color,.4f,.2f,.3f});
                facePanel(wing,{hx+.02f,0,roof+1.42f},2*reach,.14f,lit(b.light,2.6f));
                sign(wing,{hx+.04f,0,roof+1.76f},b.name,.44f,16,0xffffff,p.detail);
                wing.quad(a,c,c+up,a+up,{b.color,.4f,.2f,.2f});
                wing.quad(d,e,e+up,d+up,{b.color,.4f,.2f,.2f});
            }
        } else {
            const float inset=shape==2 ? 1.1f : 0;
            top.box({0,0,roof+.45f},{2*hx,2*reach,.9f},fascia);
            if (shape==2) top.box({0,0,roof+1.15f},{2*(hx-inset),2*(reach-inset),.6f},{b.color,.4f,.2f,.08f});
            for (int i=0;i<4;++i) {
                Geo f=top.local({},float(i)*Pi*.5f);
                const float out=i%2 ? reach : hx,wide=2*(i%2 ? hx : reach);
                facePanel(f,{out+.02f,0,roof+.18f},wide,.26f,lit(b.light,2.8f));
                if (p.detail<2) facePanel(f,{out+.02f,0,roof+.66f},wide,.34f,{b.color,.4f,.2f,.16f});
            }
        }
        for (float s:{-1.f,1.f}) { // The name towards the street, and one to each way along it.
            Geo f=top.local({},s*Pi*.5f);
            if (shape!=1) sign(f,{reach+.05f,0,roof+.64f},b.name,.62f,9.f,0xffffff,p.detail);
        }
        if (shape!=1) sign(top,{hx+.05f,0,roof+.64f},b.name,.7f,16,0xffffff,p.detail);
        if (p.detail<2 && shape!=1) for (float x:{-3.7f,0.f,3.7f}) for (float y:{-7.2f,-2.4f,2.4f,7.2f})
            top.quad({x+.5f,y-.8f,roof-.01f},{x-.5f,y-.8f,roof-.01f},{x-.5f,y+.8f,roof-.01f},{x+.5f,y+.8f,roof-.01f},lit(Daylight,4));
        for (float y:{-6.f,6.f}) p.glow({cx,cy+y},8.5f,Daylight,1.05f,5);
        if (shape==1 && p.detail<2) for (float x:{-3.7f,3.7f}) for (float y:{-7.2f,-2.4f,2.4f,7.2f}) top.box({x,y,roof+.86f},{.8f,1.5f,.1f},lit(Daylight,4));
    }
    // The shop, all glass towards the pumps.
    const V2 shop{8,17};
    const V2 at{-p.h.x+.8f+shop.x*.5f,cy};
    Geo s=p.at(at);
    if (!s.fixture(shop,4.6f) && p.draws()) {
        house(s,shop,4.2f,zone==Zone::Northline || zone==Zone::Kiln ? laid(Cover::Brick,0x9a6146,.85f,.05f) : laid(Cover::Plaster,0xd9d6cc,.8f,.05f),0x7c7f7e,p.detail);
        const float x=shop.x*.5f;
        s.box({x+.35f,0,3.45f},{.9f,shop.y+.4f,.8f},{b.color,.4f,.2f,.12f});
        facePanel(s,{x+.81f,0,3.02f},shop.y+.3f,.09f,lit(b.light,2.6f));
        constexpr std::string_view names[]{"CORNER STOP","NIGHT KIOSK","ROAD PANTRY","COFFEE + BREAD"};
        sign(s,{x+.82f,0,3.5f},names[shopRoom],.56f,11,0xffffff,p.detail);
        if (p.detail>=2) facePanel(s,{x+.03f,0,1.5f},shop.y-1,2.4f,lit(Warm,.8f));
        else for (int i=0;i<6;++i) {
            const float y=2.65f*(float(i)-2.5f);
            if (p.detail) {facePanel(s,{x+.03f,y,1.5f},2.5f,2.6f,lit(Warm,.9f)); continue;}
            s.interior({x+.03f,y,1.5f},{0,-1,0},8+(shopRoom+i/2)%4,2.5f,2.7f,3.f);
            facePanel(s,{x+.05f,y+1.32f,1.5f},.12f,2.8f,frameMetal);
        }
        p.glow(at+V2{x+2,0},7.5f,Warm,.8f,3);
    }
    // Ice, wood and newspapers beside the door.
    if (!p.detail) {
        drinks(p.at(at+V2{shop.x*.5f+.9f,7.4f}),zone,0);
        crates(p.at(at+V2{shop.x*.5f+.9f,-7.2f},.1f),{0x9a6a3a,.75f},3,0);
        crates(p.at(at+V2{shop.x*.5f+.9f,-6.3f},-.1f),{0x9a6a3a,.75f},2,0);
    }
    // Four chargers at the side, or a wash one can drive through.
    const float side=m*(p.h.y-(wash ? 6.f : 3.4f));
    for (int i=0;i<4;++i) {
        const V2 bay{-p.h.x+4.2f+(wash ? 0.f : 1.f),side-m*3.1f*(float(i)+(wash ? 1.7f : 0.f))};
        if (std::abs(bay.y-at.y)<shop.y*.5f+1.8f) break;
        if (p.near()) p.lay(bay,{4.9f,2.8f},{0x1f7a66,.55f,0,.05f,Surface::Concrete},.012f);
        chargePoint(p.tilted(bay-V2{3.f,0}),p.city,p.detail ? 2 : 0,0,false);
        if ((seed>>(4+i))%3) parked(p,bay+V2{.1f,0},(seed>>i)&1 ? 0 : Pi,rng);
    }
    if (wash) {
        Geo w=p.at({-p.h.x+13,m*(p.h.y-4.2f)});
        for (float e:{-1.f,1.f}) w.local({0,e*2.6f,0}).fixture({13,.4f},4.4f);
        w.roof({0,0,4.6f},{13,5.6f,.5f});
        if (p.draws()) {
            const Mat panel{0xdfe6e6,.4f,.1f,.08f};
            for (float e:{-1.f,1.f}) {
                w.box({0,e*2.6f,2.2f},{13,.36f,4.4f},panel);
                if (p.detail<2) for (float z:{1.2f,2.f,2.8f}) facePanel(w.local({},e*Pi*.5f),{2.8f,0,z},12.6f,.3f,lit(z==2.f ? b.light : 0x3fb4ff,1.4f));
            }
            w.box({0,0,4.65f},{13.4f,5.9f,.55f},{b.color,.4f,.2f,.1f});
            for (float e:{0.f,Pi}) {
                Geo f=w.local({},e);
                facePanel(f,{6.72f,0,4.65f},5.6f,.42f,lit(0x3fb4ff,1.2f));
                sign(f,{6.74f,0,4.65f},"WASH",.5f,4,0xffffff,p.detail);
            }
            if (!p.detail) for (float x:{-3.f,.5f,4.f}) for (float e:{-1.f,1.f}) for (int j=0;j<5;++j) // Brushes against the walls.
                w.cone({x,e*2.05f,.4f+.66f*float(j)},{x,e*2.05f,.95f+.66f*float(j)},.36f,.30f,{j%2 ? 0x2f7fd0u : 0xe04a3au,.9f,0,.10f},7,false);
            p.glow({-p.h.x+13,m*(p.h.y-4.2f)},4.5f,0x9fd8ff,.9f,3);
        }
    }
    // A planted island keeps the two mouths apart. The prices stand in it.
    const float half=p.h.y-10;
    if (p.detail<2) p.lay({p.h.x-1.3f,0},{2,2*half},turf,.03f);
    kerbs(p,{p.h.x-1.3f,0},{1.05f,half},stone,.13f);
    priceBoard(p.at({p.h.x-1.3f,-m*(half-2)},Pi*.5f),b,seed,p.detail);
    p.glow({p.h.x-1.3f,-m*(half-2)},5,b.light,.8f,4);
    hedge(p,{p.h.x-1.3f,-m*(half-4.4f)},{p.h.x-1.3f,m*(half-1)},k.leaf,.8f);
    hedge(p,{-p.h.x+.5f,-p.h.y+.8f},{-p.h.x+.5f,p.h.y-.8f},k.leaf,1.5f);
    for (float e:{-1.f,1.f}) hedge(p,{-p.h.x+1.2f,e*(p.h.y-.45f)},{p.h.x-6,e*(p.h.y-.45f)},k.leaf,1.1f);
    crowd(p,{{cx+3.6f+.9f,cy+1.6f,0},{cx-3.7f+.95f,cy-1.4f,Pi},{at.x+shop.x*.5f+1.6f,at.y+1.2f,2.6f},{at.x+shop.x*.5f+2.4f,at.y+1.9f,-.6f}},rng);
}

// ---- School ----

void school(const Plot& p,Zone zone,const Look& k,float m,Rng rng) {
    const int finish=rng.index(3),floors=2+rng.index(2);
    const unsigned seed=rng.next();
    constexpr RGB bright[]{0xe2543f,0x2f8fc4,0xf0b132,0x3fa56e,0x9a5bc0,0xe67fa6};
    const auto color=[&](int i) {return bright[(int(seed%6)+i)%6];};
    ground(p,k,{0x8f9492,.62f,0,0,Surface::Concrete},false);
    const Mat wall=finish==0 ? laid(Cover::Brick,0xb0674a,.85f,.05f) : finish==1 ? laid(Cover::Plaster,0xe2d6b8,.8f,.05f) : laid(Cover::OldBrick,0xc9b48f,.85f,.05f);
    const Mat trim{0xe9e6da,.6f,0,.05f};
    constexpr float storey=3.8f,deep=12;
    const float top=storey*float(floors)+.4f,length=2*p.h.y-2,wing=std::min(20.f,2*p.h.x-deep-10);
    // Classrooms along the back, the hall on one side with its painted wall towards the street.
    const V2 back{-p.h.x+.5f*deep+.6f,0},hall{-p.h.x+deep+.6f+.5f*wing,m*(p.h.y-7.2f)};
    Geo g=p.at(back),w=p.at(hall);
    const bool solid=g.fixture({deep,length},top+.8f);
    w.fixture({wing,13},7.6f);
    if (!solid && p.draws()) {
        house(g,{deep,length},top,wall,0x8a8c86,p.detail);
        house(w,{wing,13},7,wall,0x8a8c86,p.detail);
        const float run=length-14.5f,mid=-m*7;
        windows(g.local({.5f*deep,mid,0}),run,1.f,storey,floors,{2.5f,2.1f},3.2f,Halls,trim,seed,p.detail);
        windows(g.local({-.5f*deep,0,0},Pi),length-3,1.f,storey,floors,{2.5f,2.1f},3.6f,Halls,trim,seed+9,p.detail);
        for (float e:{-1.f,1.f}) windows(g.local({0,e*.5f*length,0},e*Pi*.5f),deep-3,1.f,storey,floors,{2.2f,2.1f},3.6f,Halls,trim,seed+20,p.detail);
        windows(w.local({0,-m*6.5f,0},-m*Pi*.5f),wing-3,2.6f,4,1,{2.6f,3.2f},3.4f,Halls,trim,seed+31,p.detail);
        windows(w.local({0,m*6.5f,0},m*Pi*.5f),wing-3,2.6f,4,1,{2.6f,3.2f},3.4f,Halls,trim,seed+37,p.detail);
        if (p.detail<2) for (int row=0;row<floors;++row) { // A band of colored panels below each row of windows.
            const int n=std::max(1,int(run/3.2f));
            for (int i=0;i<n;++i) facePanel(g,{.5f*deep+.02f,mid+run*((float(i)+.5f)/float(n)-.5f),.5f+storey*float(row)},2.5f,.62f,{color(i+row*2),.6f,0,.07f});
        }
        Geo gableEnd=w.local({.5f*wing+.02f,0,0});
        mural(gableEnd.local({0,0,.3f}),12,6.1f,seed,p.detail);
        // The way in, under a colored roof with the clock over it.
        Geo door=g.local({.5f*deep,-m*(.5f*length-5),0});
        door.box({1.3f,0,3.3f},{2.8f,6.4f,.3f},{color(1),.5f,.1f,.10f});
        facePanel(door,{2.71f,0,3.3f},6.3f,.22f,lit(k.glow,2.4f));
        block(door,{.25f,0,3.45f},{.7f,5.4f,top-1.6f},{color(0),.7f,0,.06f});
        sign(door,{.64f,0,top-.2f},"SCHOOL",.82f,4.8f,0xffffff,p.detail);
        if (p.detail<2) {
            door.cone({.60f,0,top-1.9f},{.66f,0,top-1.9f},1.05f,1.05f,lit(0xfff3d8,1.8f),p.detail ? 8 : 20);
            for (float a:{.5f,2.4f}) door.beam({.7f,0,top-1.9f},{.7f,.75f*std::cos(a),top-1.9f+.75f*std::sin(a)},.05f,.09f,dark);
            if (p.detail) facePanel(door,{.03f,0,1.5f},4.6f,2.8f,lit(Warm,.8f));
            else door.interior({.03f,0,1.5f},{0,-1,0},14,4.6f,2.8f,2.6f);
            p.glow(back+V2{.5f*deep+3,-m*(.5f*length-5)},5,Warm,.8f,3);
        }
        for (float y:{-.5f,.1f}) p.glow({back.x+.5f*deep+3,y*p.h.y},7,Warm,.35f,3);
        sign(g.local({.5f*deep,mid,0}),{.06f,0,top+.42f},upper(zone)+" SCHOOL",.7f,run-3,k.glow,p.detail);
    }
    // The yard: a court beside the hall, play in the other half.
    const float front=p.h.x,x0=back.x+.5f*deep;
    const V2 court{.5f*(x0+front)+.5f,hall.y-m*(6.5f+1.5f+5.2f)},half{std::min(.5f*(front-x0)-4,11.f),4.8f};
    if (p.detail<2) {
        p.lay(court,half*2+V2{1.6f,1.2f},{0x2f6f86,.6f,0,.10f,Surface::Concrete},.012f);
        for (float s:{-1.f,1.f}) p.lay(court+V2{s*(half.x-2),0},{4,3.6f},{0xc8553d,.6f,0,.10f,Surface::Concrete},.016f);
        outline(p,court,half,.10f,paint,.020f);
        line(p,court-V2{0,half.y},court+V2{0,half.y},.10f,paint,.020f);
        if (!p.detail) arc(p,court,1.5f,1.6f,0,Tau,24,paint,.020f);
    }
    for (float s:{-1.f,1.f}) hoop(p.tilted(court+V2{s*(half.x+.2f),0},s>0 ? Pi : 0),k.glow,p.detail);
    const float far=-m*p.h.y;
    const V2 play{court.x-1,far+m*11};
    if (p.draws() && p.detail<2) for (int i=0;i<3;++i)
        arc(p,play+V2{std::array{0.f,3.2f,-3.4f}[i],std::array{0.f,2.6f,1.8f}[i]},0,std::array{4.4f,2.3f,2.f}[i],0,Tau,p.detail ? 10 : 26,{color(i+2),.85f,0,.07f,Surface::Concrete},.014f+.004f*float(i));
    climbingTower(p.at(play,m*Pi*.5f),color(3),color(1),k.glow,p.detail);
    if (!p.detail && p.draws()) for (int i=0;i<8;++i) // Hopscotch.
        outline(p,{court.x+4,court.y-m*(7.4f+.74f*float(i))},{i%3==2 ? .72f : .36f,.36f},.07f,{color(i),.6f,0,.16f,Surface::Marking},.02f);
    for (int i=0;i<4;++i) {
        const V2 at{front-3.2f,far+m*(5+5.2f*float(i)+(i>1 ? 5.f : 0.f))};
        const float tall=rng.range(5.6f,8.4f);
        tree(p.at(at),tall,tint(k.leaf,.9f+.06f*float(i)),seed%3==0,Rng{rng.next()},p.detail);
        if (p.near()) {
            arc(p,at,0,.9f,0,Tau,10,soil,.014f);
            kerbs(p,at,{.95f,.95f});
        }
    }
    for (int i=0;i<2;++i) seat(p.at({play.x+(i ? 5.4f : -5.2f),play.y+m*2},i ? Pi : 0.f),p.city,{0xc98b52,.53f},lit(k.glow,2.2f),p.detail ? 2 : 0);
    // Fence with one gate for people on foot, too narrow for a car.
    const Mat rail=lit(color(2),1.2f);
    const float gateY=-m*(.5f*length-5);
    const auto closed=[&](V2 a,V2 c) {fence(p,a,c,2.2f,rail);};
    closed({front-.4f,-p.h.y+.4f},{front-.4f,gateY-.55f});
    closed({front-.4f,gateY+.55f},{front-.4f,p.h.y-.4f});
    closed({x0,far+m*.4f},{front-.55f,far+m*.4f});
    closed({hall.x+.5f*wing,-far-m*.4f},{front-.55f,-far-m*.4f});
    if (p.near()) p.lay({.5f*(x0+front),gateY},{front-x0,2.2f},{0xc9bfa8,.6f,0,0,Surface::Concrete},.014f);
    approach(p,gateY,2.6f,{0xc9bfa8,.6f,0,0,Surface::Concrete});
    bikes(p,{front-2,gateY+m*4.6f},0,9);
    globe(p,{front-1,gateY-m*1.7f},k.glow);
    globe(p,{front-1,court.y-m*6.4f},k.glow);
    flag(p.at({front-1.4f,gateY-m*3.2f}),9,k.paint,p.detail);
    crowd(p,{{court.x-2,court.y+1.6f,1},{court.x+1.4f,court.y-1.2f,2.6f},{court.x+4.2f,court.y+.6f,Pi},{court.x+5.6f,court.y-2,-2.4f},
             {play.x-2.2f,play.y-m*3.6f,.4f},{play.x-1,play.y-m*4,Pi},{play.x+4,play.y+m*3.4f,-2},{front-6,gateY-m*1.6f,1.2f},{front-6.9f,gateY-m*.9f,-.6f},
             {front+.4f,gateY+m*1.4f,Pi},{front+.6f,gateY+m*2.4f,Pi},{front+.4f,gateY-m*1.6f,Pi}},rng);
    person(p.at({play.x+5.4f,play.y+m*2.5f},Pi),rng.next(),true);
}

// ---- Clinic ----

void clinic(const Plot& p,Zone zone,const Look& k,float m,Rng rng) {
    const int finish=rng.index(3);
    const unsigned seed=rng.next();
    constexpr RGB care=0x18c48f;
    const Mat road{0x7d8083,.46f,0,0,Surface::Asphalt};
    ground(p,k,{k.paving,.6f,0,0,Surface::Concrete},false);
    const Mat wall=finish==0 ? laid(Cover::Plaster,0xeef0ea,.8f,.06f) : finish==1 ? laid(Cover::Tile,0xd9e8e4,.6f,.06f) : laid(Cover::Brick,0xd8c6b2,.85f,.05f);
    const Mat trim{0xdfe6e4,.5f,.05f,.06f},band{finish==1 ? 0x1c7f78u : 0x2a6f9au,.5f,.05f,.10f};
    constexpr float storey=3.7f,deep=14;
    const int floors=3+rng.index(2);
    const float top=storey*float(floors)+.5f,length=2*p.h.y-15;
    const V2 back{-p.h.x+.5f*deep+.6f,-m*(p.h.y-1-.5f*length)};
    Geo g=p.at(back);
    const V2 tower{-p.h.x+4,m*(-p.h.y+1+length+2.6f)}; // Lifts, with the cross that one sees from afar.
    Geo lift=p.at(tower);
    lift.fixture({6,5.2f},top+5);
    if (!g.fixture({deep,length},top+.8f) && p.draws()) {
        house(g,{deep,length},top,wall,0x8e938f,p.detail);
        block(lift,{},{6,5.2f,top+4.6f},band);
        for (int i=0;i<4;++i) {
            Geo f=lift.local({},float(i)*Pi*.5f);
            cross(f,{(i%2 ? 2.6f : 3.f)+.05f,0,top+2.3f},3.4f,care,3.4f);
        }
        lift.box({0,0,top+4.75f},{6.4f,5.6f,.3f},trim);
        Geo f=g.local({.5f*deep,0,0});
        windows(f,length-2,storey+.9f,storey,floors-1,{2.1f,1.9f},2.9f,Offices,trim,seed,p.detail);
        windows(g.local({-.5f*deep,0,0},Pi),length-2,.9f,storey,floors,{2.f,1.8f},3.4f,Offices,trim,seed+5,p.detail);
        for (float e:{-1.f,1.f}) windows(g.local({0,e*.5f*length,0},e*Pi*.5f),deep-3,.9f,storey,floors,{1.9f,1.8f},3.6f,Offices,trim,seed+11,p.detail);
        for (int row=1;row<=floors && p.detail<2;++row) g.box({0,0,storey*float(row)+.12f},{deep+.22f,length+.22f,.26f},trim);
        // A glass hall along the whole ground floor.
        const float lobby=length-4;
        if (p.detail>=2) facePanel(f,{.04f,0,1.8f},lobby,2.8f,lit(0xe9f8ff,.8f));
        else for (int i=0,n=std::max(2,int(lobby/3.1f));i<n;++i) {
            const float y=lobby*((float(i)+.5f)/float(n)-.5f);
            if (p.detail) {facePanel(f,{.04f,y,1.75f},lobby/float(n)-.2f,3.1f,lit(0xe9f8ff,.9f)); continue;}
            f.interior({.04f,y,1.75f},{0,-1,0},Halls[mixBits(seed+unsigned(i))%4],lobby/float(n)-.14f,3.2f,2.8f);
            facePanel(f,{.06f,y+.5f*lobby/float(n),1.8f},.14f,3.4f,trim);
        }
        Geo way=f.local({0,m*.2f*length,0});
        way.box({2.1f,0,3.55f},{4.4f,7.6f,.34f},trim);
        facePanel(way,{4.31f,0,3.55f},7.5f,.24f,lit(care,2.8f));
        way.roof({2.1f,0,3.5f},{4.4f,7.6f,.4f});
        sign(f,{.1f,-m*.12f*length,top+.45f},upper(zone)+" CLINIC",1.15f,length-5,0x9ff5dc,p.detail);
        if (seed%2 && p.detail<2) { // A helicopter can land on the roof.
            Geo pad=g.local({0,-m*.2f*length,top+1.3f});
            pad.cone({0,0,-.4f},{0,0,0},6.4f,6.4f,{0x5a6468,.7f,0,.02f},p.detail ? 8 : 20);
            const Mat mark=lit(0xf4f6f2,1.1f);
            for (float s:{-1.f,1.f}) pad.quad({-2,s*1.6f-.3f,.02f},{2,s*1.6f-.3f,.02f},{2,s*1.6f+.3f,.02f},{-2,s*1.6f+.3f,.02f},mark);
            pad.quad({-.3f,-1.6f,.02f},{.3f,-1.6f,.02f},{.3f,1.6f,.02f},{-.3f,1.6f,.02f},mark);
            if (!p.detail) for (int i=0;i<10;++i) pad.box({dir(Tau*float(i)/10)*6.2f,.1f},{.2f,.2f,.2f},lit(0x62ff9a,3));
        }
        for (float y:{-.5f,0.f,.5f}) p.glow(back+V2{.5f*deep+3,y*length*.7f},6.5f,0xe4f6ff,.7f,3);
    }
    for (float s:{-1.f,1.f}) {
        Geo leg=p.at(back+V2{.5f*deep+4,m*.2f*length+s*3.5f});
        if (!leg.fixture({.24f,.24f},3.4f) && p.detail<2) leg.box({0,0,1.7f},{.2f,.2f,3.4f},trim);
    }
    // Ambulances come in on their own side, under their own roof.
    const float bay=m*(p.h.y-5.4f);
    if (p.detail<2) p.lay({0,bay},{2*p.h.x-1,9.4f},road,.012f);
    lanes(p,Kind::Clinic,m,road);
    const V2 dock{-p.h.x+13.5f,bay};
    Geo cover=p.at(dock);
    cover.roof({0,0,4.3f},{10,9.6f,.5f});
    for (float x:{-4.4f,4.4f}) for (float y:{-4.4f,4.4f}) {
        Geo leg=cover.local({x,y,0});
        if (!leg.fixture({.3f,.3f},4) && p.detail<2) leg.box({0,0,2},{.24f,.24f,4},trim);
    }
    if (p.draws()) {
        cover.box({0,0,4.35f},{10.4f,10,.6f},trim);
        for (int i=0;i<4;++i) facePanel(cover.local({},float(i)*Pi*.5f),{i%2 ? 5.02f : 5.22f,0,4.35f},i%2 ? 10.3f : 9.9f,.5f,lit(0xd8262c,1.5f));
        sign(cover,{5.25f,0,4.35f},"EMERGENCY",.52f,8,0xffffff,p.detail,3.8f);
        if (p.detail<2) for (float y:{-2.4f,2.4f}) cover.quad({3.5f,y-.4f,4.03f},{-3.5f,y-.4f,4.03f},{-3.5f,y+.4f,4.03f},{3.5f,y+.4f,4.03f},lit(Daylight,4));
        p.glow(dock,6.5f,Daylight,1.1f,4);
    }
    for (int i=0;i<2;++i) {
        TrafficCar van;
        van.style=1;
        van.color=0xf2f3ee;
        const V2 at=dock+(i ? V2{-.4f,2.4f} : V2{seed&4 ? 9.f : .3f,-2.4f});
        if (p.detail>=2) continue;
        Geo body=p.tilted(at);
        parkedCar(body,p.city,van,p.detail,false,i>0);
        if (!p.draws()) continue;
        const float w=van.halfWidth(),top_=van.height();
        for (float s:{-1.f,1.f}) {
            Geo f=body.local({-.6f,0,0},s*Pi*.5f);
            facePanel(f,{w+.02f,0,.96f},2*van.halfLength()-1.8f,.24f,lit(0xffb42a,.7f));
            cross(f,{w+.03f,.3f*s,1.5f},.62f,care,1.4f);
            body.box({.7f,s*.42f,top_+.06f},{.34f,.6f,.16f},lit(0x2f6bff,3.4f));
        }
    }
    // Lawn, trees and seats in front, clear of the way in.
    const float x0=back.x+.5f*deep+5.6f,depth=p.h.x-x0-1;
    const float door=back.y+m*.2f*length;
    if (p.near()) p.lay({.5f*(p.h.x+back.x+.5f*deep),door},{p.h.x-back.x-.5f*deep,4.2f},{0xd5cfbf,.6f,0,0,Surface::Concrete},.012f);
    approach(p,door,4.2f,{0xd5cfbf,.6f,0,0,Surface::Concrete});
    for (float s:{-1.f,1.f}) {
        const float edge=s*m>0 ? bay-m*6.2f : -m*(p.h.y-.8f),inner=door+s*3.2f;
        const V2 mid{x0+.5f*depth,.5f*(edge+inner)},half{.5f*depth,.5f*std::abs(edge-inner)};
        if ((edge-inner)*s<3) continue;
        if (p.detail<2) p.lay(mid,half*2,turf,.016f);
        kerbs(p,mid,half);
        hedge(p,mid+V2{half.x-.5f,-half.y+.5f},mid+V2{half.x-.5f,half.y-.5f},k.leaf,.8f);
        const int trees=std::max(1,int(half.y/3.2f));
        for (int i=0;i<trees;++i) {
            const float tall=rng.range(5.4f,7.8f);
            tree(p.at(mid+V2{rng.range(-.3f,.2f)*half.x,2*half.y*((float(i)+.5f)/float(trees)-.5f)}),tall,k.leaf,finish==1,Rng{rng.next()},p.detail);
        }
        seat(p.at({x0-.7f,mid.y},Pi),p.city,{0xc98b52,.53f},lit(k.glow,2.2f),p.detail ? 2 : 0);
        person(p.at({x0-.7f,mid.y+.5f},Pi),rng.next(),true);
        globe(p,{x0-.7f,mid.y-s*2.2f},k.glow);
    }
    crowd(p,{{back.x+.5f*deep+2.4f,door+.9f,2.4f},{back.x+.5f*deep+3.1f,door-.2f,Pi},{dock.x+3,dock.y-.2f,-1.6f},{dock.x-3.4f,dock.y+.3f,1.2f},{p.h.x-2,door-1,0}},rng);
}

// ---- Building site ----

namespace {
void towerCrane(Geo g,float height,float yaw,RGB color,std::string_view name,int detail) { // The jib reaches along its own +X.
    constexpr float reach=27,rear=9;
    const Mat m{color,.45f,.3f,.05f};
    Geo jib=g.local({0,0,height},yaw);
    g.fixture({3.6f,3.6f},1);
    const bool solid=g.local({0,0,1}).fixture({1.9f,1.9f},height-1.2f);
    if (!g.mesh.loose) jib.local({.5f*(reach-rear),0,0}).fixture({reach+rear,1.4f},1.6f);
    if (solid || g.mesh.fixturesOnly()) return;
    if (detail>=2) {
        block(g,{},{1.3f,1.3f,height+5},m);
        for (int i=0;i<4;++i) facePanel(jib.local({.5f*(reach-rear),0,.7f},float(i)*Pi*.5f),{i%2 ? .5f : .5f*(reach+rear),0,0},i%2 ? reach+rear : 1.f,1.f,m);
        return;
    }
    g.box({0,0,.5f},{3.6f,3.6f,1},laid(Cover::Cast,0x9a9a94,.8f));
    const int bays=int(height/(detail ? 6.f : 3.f));
    const float step=height/float(bays);
    for (int i=0;i<4;++i) {
        const V2 a=dir(Pi*(.25f+.5f*float(i)))*1.2f,b=dir(Pi*(.75f+.5f*float(i)))*1.2f;
        g.beam({a,.6f},{a,height},.18f,.18f,m);
        for (int j=0;j<bays;++j) {
            const float z=step*float(j);
            g.tube({j%2 ? a : b,z},{j%2 ? b : a,z+step},.05f,m,3,false);
            if (!detail) g.tube({a,z+step},{b,z+step},.05f,m,3,false);
        }
    }
    // The cab, the peak with its stays, and the jib as a lattice of three booms.
    jib.box({0,0,.2f},{2.2f,2.2f,.5f},frameMetal);
    jib.box({1.1f,1.5f,1.1f},{1.7f,1.2f,1.9f},{0xe6e8e2,.4f,.1f,.05f});
    jib.box({1.98f,1.5f,1.25f},{.05f,1.f,1.2f},lit(0xfff0cf,1.6f));
    const V3 peak{0,0,6};
    for (float s:{-1.f,1.f}) {
        jib.beam({.9f,s*.6f,.4f},peak,.16f,.16f,m);
        jib.beam({-.9f,s*.6f,.4f},peak,.16f,.16f,m);
        jib.beam({-rear,s*.6f,.4f},{reach,s*.6f,.4f},.15f,.15f,m);
    }
    jib.beam({1,0,1.5f},{reach-1,0,1.5f},.15f,.15f,m);
    for (int i=0,n=detail ? 7 : 14;i<n;++i) {
        const float x=1+(reach-2)*float(i)/float(n),next=1+(reach-2)*float(i+1)/float(n);
        for (float s:{-1.f,1.f}) {
            jib.tube({x,s*.6f,.4f},{.5f*(x+next),0,1.5f},.045f,m,3,false);
            jib.tube({.5f*(x+next),0,1.5f},{next,s*.6f,.4f},.045f,m,3,false);
        }
    }
    for (float x:{reach*.4f,reach*.82f}) jib.tube(peak,{x,0,1.5f},.05f,dark,3,false);
    jib.tube(peak,{-rear+1,0,.5f},.06f,dark,3,false);
    jib.box({-rear+1.6f,0,-.6f},{2.6f,1.5f,2.2f},laid(Cover::Cast,0x8f8f8a,.8f));
    for (float s:{-1.f,1.f}) {
        Geo f=jib.local({-rear+4.6f,0,1.2f},s*Pi*.5f);
        facePanel(f,{.7f,0,0},.62f*.9f*float(name.size())+.5f,1.2f,dark);
        f.text({.72f,0,0},{0,-1,0},Up,name,.9f,lit(0xfff0cf,2.6f),.62f);
    }
    const float out=reach*.62f;
    jib.box({out,0,.1f},{1.5f,1.1f,.4f},frameMetal);
    jib.beam({out,0,0},{out,0,-9},.05f,.05f,dark);
    jib.box({out,0,-9.3f},{.4f,.3f,.7f},yellow);
    for (float s:{-1.f,1.f}) jib.beam({out,0,-9.6f},{out,s*1.3f,-11},.04f,.04f,dark);
    for (int i=0;i<3;++i) jib.box({out,0,-11.1f-.14f*float(i)},{.7f,3.4f,.1f},{0x9a6a3a,.8f});
    for (V3 at:{peak+Up*.2f,V3{reach,0,.9f},V3{-rear,0,.9f}}) jib.box(at,{.3f,.3f,.3f},lit(0xff3020,5));
    if (!detail) for (float x:{4.f,10.f,16.f,22.f}) jib.box({x,.6f,.3f},{.4f,.12f,.1f},lit(Daylight,3.4f));
}
} // namespace

void buildingSite(const Plot& p,Zone zone,const Look& k,float m,Rng rng) {
    const bool steelFrame=rng.index(2);
    const unsigned seed=rng.next();
    constexpr RGB nets[]{0x2f8a5c,0x3a7fb4,0xd97a2a};
    constexpr std::string_view firms[]{"HOLLOW + PIKE","TERRACE WORKS","NORTH BANK CO","IONA BUILD"};
    const RGB net=nets[seed%3],board=zone==Zone::Lantern ? 0xa82f2f : zone==Zone::Helix ? 0x1c7a80 : zone==Zone::Northline ? 0x5f4a7c : 0x24506e;
    ground(p,k,{0x7a6c58,.95f,0,0,Surface::Rock},false);
    // The frame: slabs on columns around a core that is always a floor ahead.
    const V2 size{18,std::min(24.f,2*p.h.y-16)},at{-p.h.x+size.x*.5f+2.4f,-m*(p.h.y-size.y*.5f-2.2f)};
    constexpr float storey=3.7f;
    const int floors=4+int(seed>>4)%3;
    const float top=storey*float(floors);
    const Mat concrete=laid(Cover::Cast,0xa8a49a,.82f,.05f),column=steelFrame ? Mat{0x8f3a2a,.6f,.3f,.04f} : concrete;
    Geo g=p.at(at);
    if (!g.fixture(size,top+.4f) && p.draws()) {
        for (int f=0;f<=floors;++f) {
            const float z=storey*float(f)+.12f;
            if (p.detail<2 || f%2==0) g.box({0,0,z},{size,.3f},concrete);
            if (f==floors) break;
            if (p.detail>=2) continue;
            const int nx=p.detail ? 2 : 3,ny=p.detail ? 3 : 4;
            for (int i=0;i<=nx;++i) for (int j=0;j<=ny;++j) {
                if (i && i<nx && j && j<ny) continue; // The dark inside hides the middle ones.
                const V2 c{(size.x-.7f)*(float(i)/float(nx)-.5f),(size.y-.7f)*(float(j)/float(ny)-.5f)};
                block(g,{c,z+.15f},{.42f,.42f,storey-.3f},column);
            }
            // Lamps on the ceilings, props where the concrete is still young.
            if (!p.detail) {
                for (float y:{-.3f,0.f,.3f}) g.box({size.x*.5f-1.3f,y*size.y,z+storey-.5f},{.16f,1.2f,.12f},lit(f<floors-1 ? Warm : Daylight,3));
                if (f>=floors-2) for (int j=0;j<9;++j) g.tube({size.x*.5f-1.f-.9f*float(j%2),size.y*(float(j)/8-.5f)*.9f,z+.15f},{size.x*.5f-1.f-.9f*float(j%2),size.y*(float(j)/8-.5f)*.9f,z+storey-.15f},.05f,{0xc98a2a,.6f,.3f},4,false);
            }
        }
        block(g,{-2.5f,0,.2f},{5.5f,7,top+storey},concrete);
        if (p.detail>=2) block(g,{},{size-V2{3,3},top-.5f},{0x3a3b3a,.9f,0,.1f});
        else block(g,{-1.5f,0,.2f},{size.x-7,size.y-6,top-.4f},{0x2a2b2b,.95f,0,.02f}); // Shade.
        if (!p.detail) {
            for (int i=0;i<=8;++i) for (float s:{-1.f,1.f}) { // Steel waits for the next floor.
                g.tube({(size.x-.8f)*(float(i)/8-.5f),s*(size.y*.5f-.35f),top+.2f},{(size.x-.8f)*(float(i)/8-.5f),s*(size.y*.5f-.35f),top+1.3f},.04f,{0x7a4a2e,.8f,.3f},3,false);
                g.tube({s*(size.x*.5f-.35f),(size.y-.8f)*(float(i)/8-.5f),top+.2f},{s*(size.x*.5f-.35f),(size.y-.8f)*(float(i)/8-.5f),top+1.3f},.04f,{0x7a4a2e,.8f,.3f},3,false);
            }
        }
        // A rail around the edges of the upper floors.
        if (p.detail<2) for (int f=floors-2;f<=floors;++f) for (int i=0;i<4;++i)
            facePanel(g.local({0,0,storey*float(f)+.85f},float(i)*Pi*.5f),{(i%2 ? size.y : size.x)*.5f+.04f,0,0},(i%2 ? size.x : size.y),.9f,{0xe8632a,.9f,0,.07f,Surface::Shade});
        // Scaffold with netting on the street side, a storey behind the frame.
        const float high=storey*float(floors-1);
        Geo face=g.local({size.x*.5f,0,0});
        const int bays=std::max(2,int(size.y/2.6f));
        for (int i=0;i<=bays && p.detail<2;++i) {
            const float y=size.y*(float(i)/float(bays)-.5f);
            for (float x:{.35f,1.35f}) if (!p.detail || i%2==0) face.tube({x,y,0},{x,y,high+1},.045f,brushed,p.detail ? 3 : 4,false);
            if (!i || p.detail) continue;
            const float last=size.y*(float(i-1)/float(bays)-.5f);
            for (int f=0;f<floors;++f) if ((i+f)%3==0) face.tube({1.38f,last,storey*float(f)},{1.38f,y,std::min(high+1,storey*float(f+1))},.04f,brushed,3,false);
        }
        for (int f=1;f<floors && p.detail<2;++f) face.box({.85f,0,storey*float(f)},{1.1f,size.y,.08f},{0xb98f5a,.8f,0,.03f});
        for (int i=0;i<bays && p.detail<2;++i) for (int f=0;f<floors-1;++f) if (mixBits(seed+unsigned(i*7+f))%5)
            facePanel(face,{1.42f,size.y*((float(i)+.5f)/float(bays)-.5f),storey*(float(f)+.5f)+.1f},size.y/float(bays)-.06f,storey-.2f,{net,1,0,.16f,Surface::Shade});
        if (p.detail>=2) facePanel(face,{1.4f,0,high*.5f},size.y,high,{net,.9f,0,.15f});
        Geo banner=face.local({1.5f,m*size.y*.12f,storey*1.75f});
        facePanel(banner,{0,0,0},9.6f,3.3f,{board,.7f,0,.12f});
        sign(banner,{.03f,0,.55f},firms[seed>>8&3],1.05f,9,0xffffff,p.detail);
        constexpr std::string_view wares[]{"HOMES FROM 2097","OFFICES TO LET","72 NEW FLATS","OPENS IN SPRING"};
        sign(banner,{.03f,0,-.85f},wares[seed>>10&3],.7f,9,0xffe2a8,p.detail);
        for (float y:{-.3f,.3f}) p.glow(at+V2{size.x*.5f+4,y*size.y},8,Daylight,.6f,6);
    }
    g.local({size.x*.5f+.85f,0,0}).fixture({1.3f,size.y},storey*float(floors-1));
    towerCrane(p.at({at.x+3,at.y+m*(size.y*.5f+3.2f)}),std::max(26.f,top+9),m*Pi*(-.35f+.12f*float(seed>>12&3)),seed&32 ? 0xe8a21f : 0xd9452a,"PIKE",p.detail);
    // Offices of the site in two boxes, one on the other.
    const float yard=m*(p.h.y-2.2f);
    Geo hut=p.at({-p.h.x+6.4f,yard});
    if (!hut.fixture({7.4f,2.6f},5.5f) && p.draws()) for (int f=0;f<(p.detail>=2 ? 1 : 2);++f) {
        Geo box=hut.local({f ? .5f : 0,0,2.7f*float(f)});
        block(box,{},{7.2f,2.5f,2.6f},{f ? 0xe4e2d8u : net,.6f,.1f,.05f});
        if (p.detail<2) windows(box.local({0,-m*1.25f,0},-m*Pi*.5f),6.6f,1.f,3,1,{1.3f,1.1f},2.2f,Offices,white,seed+unsigned(f),p.detail);
    }
    // Sand, gravel, pipes, blocks and a digger beside the way in.
    heap(p.at({-p.h.x+18,yard-m*1.8f}),2.3f,1.5f,Rng{seed},p.detail);
    cableReel(p.at({p.h.x-9,yard-m*.2f},.4f),p.city,p.detail);
    for (int i=0;i<2;++i) {
        Geo stack=p.at({p.h.x-6-3.2f*float(i),-m*(p.h.y-3.4f)});
        if (stack.fixture({1.3f,2.6f},1.2f) || p.detail>=2) continue;
        if (i) for (int j=0;j<(p.detail ? 2 : 5);++j) stack.tube({.42f*float(j%3)-.42f+.21f*float(j/3),-1.6f,.22f+.36f*float(j/3)},{.42f*float(j%3)-.42f+.21f*float(j/3),1.6f,.22f+.36f*float(j/3)},.2f,{0xc8642c,.7f,0,.03f},p.detail ? 5 : 8,false);
        else for (int j=0;j<3;++j) stack.box({0,0,.2f+.4f*float(j)},{1.1f,2.4f-.3f*float(j),.36f},laid(Cover::Block,0xa9a9a2,.9f,.03f));
    }
    // The hoarding, open at one gate.
    const float x=p.h.x-.5f,gateY=m*(p.h.y-9.5f);
    const auto wall=[&](V2 a,V2 b,bool shown) {
        const float length=len(b-a);
        if (length<1) return;
        Geo f=p.tilted((a+b)*.5f,heading(b-a)-Pi*.5f); // +X looks to the right of a..b.
        if (f.fixture({.16f,length},2.5f) || !p.draws()) return;
        for (float e:{0.f,Pi}) facePanel(f.local({},e),{.05f,0,1.2f},length,2.5f,{board,.7f,0,.05f});
        if (!shown || p.detail>=2) return;
        facePanel(f,{.06f,0,2.36f},length,.16f,lit(k.glow,1.4f));
        facePanel(f,{.06f,0,.16f},length,.3f,{0xe8b23a,.6f,0,.06f});
        for (float y=-length*.5f+5.2f,i=0;y<length*.5f-4;y+=9.4f,++i) {
            if (int(i)%2) mural(f.local({.07f,y,.4f}),5.6f,1.75f,seed+unsigned(i),p.detail);
            else sign(f,{.08f,y,1.3f},firms[seed>>8&3],.85f,7.6f,0xffffff,p.detail,1.6f);
        }
        for (float y=-length*.5f+2;y<length*.5f && !p.detail;y+=6) f.box({.25f,y,2.62f},{.5f,.12f,.12f},lit(0xffe2b0,3));
    };
    wall({x,-p.h.y+.4f},{x,gateY-3.8f},true);
    wall({x,gateY+3.8f},{x,p.h.y-.4f},true);
    for (float s:{-1.f,1.f}) {
        const V2 a{x-.12f,s*(p.h.y-.4f)},b{-p.h.x+.52f,s*(p.h.y-.4f)};
        wall(s>0 ? a : b,s>0 ? b : a,false);
        Geo leaf=p.at({x-2.1f,gateY+s*3.9f}); // The leaves of the gate stand open.
        if (!leaf.fixture({4,.12f},2.3f) && p.detail<2) for (float e:{-1.f,1.f}) facePanel(leaf.local({},e*Pi*.5f),{.06f,0,1.2f},4,2.1f,{0xe8b23a,.5f,.2f,.05f});
    }
    wall({-p.h.x+.4f,p.h.y-.4f},{-p.h.x+.4f,-p.h.y+.4f},false);
    lanes(p,Kind::Rising,m,{0x7a6c58,.95f,0,0,Surface::Rock});
    p.glow({p.h.x-3,gateY},6,Daylight,.8f,6);
    floodlight(p.at({p.h.x-1.4f,gateY-m*5.4f},Pi),8,p.detail);
    for (int i=0;i<3 && !p.detail;++i) apronPiece(p.at({p.h.x+.4f,gateY+m*(4.6f+.8f*float(i))}),Fixture::Cone,0,0);
    crowd(p,{{p.h.x-5,gateY-m*1.4f,2.8f},{p.h.x-6,gateY-m*.6f,-.3f},{at.x+size.x*.5f+3.4f,at.y+2,Pi},{at.x+size.x*.5f+4.4f,at.y+1.1f,2.4f}},rng);
}

// ---- Chapel and temple ----

void chapel(const Plot& p,Zone zone,const Look& k,float m,Rng rng) {
    const int finish=rng.index(3);
    const unsigned seed=rng.next();
    const Mat timber{0xb08050,.6f},light=lit(k.glow,2.2f);
    ground(p,k,turf,false);
    const Mat path{0xc4bba6,.65f,0,0,Surface::Concrete};
    if (p.detail<2) p.lay({p.h.x*.5f+1,0},{p.h.x-2,3.4f},path,.014f);
    approach(p,0,3.4f,path);
    if (zone==Zone::Lantern) { // A temple on its terrace.
        const Mat red{0xa82a28,.45f,.1f,.06f},tiles{0x2e4a45,.5f,.15f,.03f},gold=lit(0xffce7a,2.f),pale=laid(Cover::Plaster,0xe8ddc4,.8f,.06f);
        const V2 at{-p.h.x*.32f,0};
        Geo g=p.at(at);
        const float w=std::min(15.f,2*p.h.y-8),d=11;
        g.fixture({d+4,w+4},.9f);
        const bool solid=g.local({0,0,.9f}).fixture({d,w},8.1f);
        if (!solid && p.draws()) {
            block(g,{},{d+4,w+4,.9f},laid(Cover::Stone,0xb7b0a0,.8f,.04f));
            if (p.detail<2) for (int i=0;i<3;++i) g.box({.5f*d+2.3f+.4f*float(i),0,.38f-.13f*float(i)},{.42f,5,.76f-.26f*float(i)},stone);
            block(g,{0,0,.9f},{d-3,w-3,4.4f},pale);
            Geo f=g.local({.5f*d-1.5f,0,.9f});
            if (p.detail) facePanel(f,{.04f,0,1.8f},w-5,3.2f,lit(Warm,.9f));
            else for (int i=0;i<5;++i) { // Paper doors with a lattice.
                const float y=(w-5)*.2f*(float(i)-2);
                facePanel(f,{.04f,y,1.8f},(w-5)*.2f-.16f,3.3f,lit(0xffc27a,1.3f));
                for (float z:{.9f,1.8f,2.7f}) facePanel(f,{.06f,y,z},(w-5)*.2f-.1f,.06f,red);
                facePanel(f,{.06f,y,1.8f},.06f,3.3f,red);
            }
            for (int i=0;i<4 && p.detail<2;++i) for (float x:{-.5f*d,.5f*d}) if (!p.detail || x>0)
                g.cone({x,(w-1)*(float(i)/3-.5f),.9f},{x,(w-1)*(float(i)/3-.5f),5.3f},.26f,.24f,red,p.detail ? 5 : 10,false);
            // Two roofs, each with eaves that turn up at the corners.
            const auto roof=[&](V2 h,float low,float high,V2 inner) {
                for (int i=0;i<4;++i) {
                    Geo s=g.local({},float(i)*Pi*.5f);
                    const V2 a=i%2 ? V2{h.y,h.x} : h,b=i%2 ? V2{inner.y,inner.x} : inner;
                    const V3 l{a.x,-a.y,low+.7f},r{a.x,a.y,low+.7f},c0{a.x-.15f,-a.y*.6f,low},c1{a.x-.15f,a.y*.6f,low},t0{b.x,-b.y,high},t1{b.x,b.y,high};
                    s.tri(l,c0,t0,tiles);
                    s.quad(c0,c1,t1,t0,tiles,{a.y,2});
                    s.tri(c1,r,t1,tiles);
                    if (p.detail>=2) continue;
                    for (const auto& [q,e]:{std::pair{l,c0},{c0,c1},{c1,r}}) s.beam(q-Up*.1f,e-Up*.1f,.14f,.2f,red);
                    if (!p.detail) s.beam(c0-Up*.24f,c1-Up*.24f,.06f,.07f,gold);
                    s.tri(c0-Up*.05f,l-Up*.05f,{b.x-1,-b.y,low+.3f},{0x5a2420,.8f,0,.10f});
                }
            };
            roof({.5f*d+2,.5f*w+2},5.2f,7.2f,{.5f*d-2,.5f*w-2.2f});
            block(g,{0,0,7},{d-4.4f,w-4.8f,1.6f},pale);
            roof({.5f*d,.5f*w-.4f},8.2f,11,{.3f,.5f*w-3.4f});
            if (p.detail<2) g.box({0,0,11.1f},{.5f,w-6.2f,.45f},red);
            sign(g.local({.5f*d-1.4f,0,0}),{.7f,0,6.5f},"WICK TEMPLE",.8f,7,0xffce7a,p.detail);
            p.glow(at+V2{.5f*d+3,0},8,0xffb060,1.f,3.6f);
        }
        gate(p,{p.h.x-1.4f,0},0,k,"WICK TEMPLE");
        Geo urn=p.at({p.h.x*.42f,0}); // Incense.
        if (!urn.fixture({1.3f,1.3f},1.3f) && p.detail<2) {
            urn.cone({},{0,0,.9f},.4f,.75f,{0x5a5038,.45f,.6f},p.detail ? 5 : 10,false);
            urn.cone({0,0,.9f},{0,0,.92f},.75f,0,lit(0xff8a3a,.9f),p.detail ? 5 : 10,false);
            if (!p.detail) for (int i=0;i<4;++i) urn.beam({dir(Pi*(.25f+.5f*float(i)))*.62f,.8f},{dir(Pi*(.25f+.5f*float(i)))*.62f,2.1f},.08f,.08f,red);
            if (!p.detail) urn.cone({0,0,2.1f},{0,0,2.7f},1.2f,.1f,tiles,6);
        }
        for (float s:{-1.f,1.f}) {
            for (float x:{p.h.x*.18f,p.h.x*.5f}) globe(p,{x,s*2.6f},0xff8a4a,2.4f);
            lights(p.g,p.on({p.h.x-1.8f,s*2.8f},4.6f),p.on({at.x+.5f*d+1.6f,s*4.f},5.f),.8f,6,true,0xff7a3c,p.detail);
        }
    } else {
        const Mat wall=finish==0 ? laid(Cover::Stone,0xc4bba8,.85f,.05f) : finish==1 ? laid(Cover::Brick,0x9a5a44,.85f,.05f) : laid(Cover::Plaster,0xeeeae0,.8f,.07f);
        const Mat slate{finish==2 ? 0x8f4a36u : 0x3e4a52u,.7f,.05f,.01f},trim=laid(Cover::Stone,0xd8d0c0,.8f,.05f);
        constexpr V2 nave{22,11};
        constexpr float eaves=7.4f,ridge=13.6f,mast=5.6f;
        const bool side=seed&1; // The tower stands before the nave or beside it.
        const V2 at{p.h.x-8.5f-nave.x*.5f,0},foot{side ? at.x+nave.x*.5f-mast*.5f-1 : at.x+nave.x*.5f+.6f,side ? m*(.5f*nave.y+.5f*mast) : 0.f};
        const float belfry=side ? 19.f : 21.f;
        Geo g=p.at(at),t=p.at(foot);
        const float under=side ? 0 : 2.2f; // The tower stands over this much of the nave.
        const bool solid=g.fixture({nave.x-under,nave.y},ridge-2,{-.5f*under,0,0});
        t.fixture({mast,mast},belfry);
        t.local({0,0,belfry}).fixture({2.4f,2.4f},7);
        if (!solid && p.draws()) {
            block(g,{},{nave,eaves},wall);
            gable(g,nave,eaves,ridge,.5f,slate,wall);
            constexpr RGB panes[]{0xff9a4a,0x5fb4ff,0xffd24a,0xe0508a,0x6fe0a0};
            for (float s:{-1.f,1.f}) {
                Geo f=g.local({0,s*nave.y*.5f,0},s*Pi*.5f);
                if (p.detail>=2) {facePanel(f,{.04f,0,4},nave.x-5,2.6f,lit(0xffb060,.4f)); continue;}
                for (int i=0;i<5;++i) { // Tall windows of colored glass between buttresses.
                    const float y=3.9f*float(i-2);
                    if (p.detail) {facePanel(f,{.04f,y,4},1.2f,4,lit(panes[i],.8f)); continue;}
                    for (int q=0;q<6;++q) facePanel(f,{.05f,y+(q%2 ? .32f : -.32f),2.7f+1.15f*float(q/2)},.56f,1.06f,lit(panes[(i+q*2)%5],1.5f));
                    f.tri({.05f,y-.62f,5.6f},{.05f,y+.62f,5.6f},{.05f,y,6.7f},lit(panes[(i+3)%5],1.5f));
                    f.box({.1f,y,2.f},{.3f,1.6f,.16f},trim);
                    if (i<4) block(f,{.35f,y+1.95f,0},{.8f,.6f,eaves-1.2f},trim);
                }
                p.glow(at+V2{0,s*(nave.y*.5f+2)},6,0xffb878,.35f,2);
            }
            block(t,{},{mast,mast,belfry},wall);
            if (p.detail<2) for (float z:{belfry-6.2f,belfry-.3f}) t.box({0,0,z},{mast+.5f,mast+.5f,.4f},trim);
            for (int i=0;i<4;++i) { // Bells behind lit openings.
                Geo f=t.local({},float(i)*Pi*.5f);
                facePanel(f,{.5f*mast+.04f,0,belfry-3.2f},2.1f,3.6f,lit(0xffc27a,p.detail ? .8f : 1.5f));
                if (!p.detail) for (int j=0;j<6;++j) f.box({.5f*mast+.08f,0,belfry-4.7f+.6f*float(j)},{.18f,2.2f,.12f},trim);
                f.tri({.5f*mast+.3f,-.5f*mast-.3f,belfry},{.5f*mast+.3f,.5f*mast+.3f,belfry},{0,0,belfry+(finish==1 ? 6.f : 10.5f)},slate);
            }
            const float tip=belfry+(finish==1 ? 6.f : 10.5f);
            const Mat gilt=lit(0xffdf9a,2.8f);
            t.box({0,0,tip+.7f},{.18f,.18f,2},gilt);
            t.box({0,0,tip+1.05f},{.18f,1.1f,.18f},gilt);
            // The door and the round window over it, in the tower or in the gable.
            Geo f=side ? g.local({.5f*nave.x,0,0}) : t.local({.5f*mast,0,0});
            if (p.detail<2) {
                for (int i=0;i<3;++i) f.box({.5f+.45f*float(i),0,.30f-.1f*float(i)},{.5f,4.4f-.2f*float(i),.6f-.2f*float(i)},trim);
                facePanel(f,{.05f,0,1.9f},2.6f,3.2f,{0x5a3420,.6f});
                facePanel(f,{.06f,0,3.9f},2.2f,.7f,lit(Warm,1.6f));
                const float z=side ? 7.8f : 7;
                f.cone({.0f,0,z},{.10f,0,z},1.7f,1.7f,trim,p.detail ? 8 : 20);
                f.cone({.06f,0,z},{.14f,0,z},1.4f,1.4f,lit(panes[seed%5],1.7f),p.detail ? 8 : 20);
                if (!p.detail) for (int i=0;i<4;++i) {
                    const V2 d=dir(Pi*.25f*float(i))*1.4f;
                    f.beam({.17f,-d.x,z-d.y},{.17f,d.x,z+d.y},.05f,.08f,trim);
                }
            }
            p.glow({foot.x+4.6f,0},6,Warm,.9f,3);
        }
        constexpr std::string_view names[]{"SAILORS CHAPEL","ST ELMO","LAST SAILING CHAPEL","HARBOR CHAPEL"};
        Geo notice=p.at({p.h.x-1.6f,m*5.3f});
        if (!notice.fixture({.2f,3.6f},2.1f,{},Fixture::Bench) && p.detail<2) {
            for (float s:{-1.f,1.f}) notice.box({0,s*1.6f,1},{.14f,.14f,2},timber);
            notice.box({0,0,1.5f},{.12f,3.4f,1.1f},{0x1f3a34,.6f});
            sign(notice,{.08f,0,1.62f},names[seed>>3&3],.4f,3.1f,Warm,p.detail);
        }
        // Old stones in the grass on one side.
        for (int i=0;i<10;++i) {
            const V2 spot{at.x-8+3.6f*float(i%5)+rng.range(-.3f,.3f),-m*(.5f*nave.y+4.3f+2.4f*float(i/5))};
            Geo s=p.at(spot,rng.range(-.08f,.08f));
            if (std::abs(spot.y)>p.h.y-3 || s.fixture({.2f,.7f},.9f,{},Fixture::Bench) || p.detail) continue;
            s.box({0,0,.42f},{.14f,.62f,.9f},{i%3 ? 0x8f948fu : 0x6f7672u,.9f,0,0,Surface::Rock});
        }
    }
    // Trees and a low hedge around the yard, benches at the path.
    for (int i=0;i<7;++i) {
        const V2 spot=i<4 ? V2{-p.h.x+2.4f+(2*p.h.x-6)*float(i)/3,(i%2 ? 1.f : -1.f)*(p.h.y-2)} : V2{-p.h.x+2,p.h.y*(.62f*float(i-5))};
        const float tall=rng.range(6.4f,10);
        tree(p.at(spot),tall,tint(k.leaf,.85f+.05f*float(i%4)),zone==Zone::Lantern,Rng{rng.next()},p.detail);
        p.lamp(spot,.4f,8,1.2f);
    }
    for (float s:{-1.f,1.f}) {
        hedge(p,{p.h.x-.5f,s*4.2f},{p.h.x-.5f,s*(p.h.y-.5f)},k.leaf,.9f);
        hedge(p,{-p.h.x+.6f,s*(p.h.y-.5f)},{p.h.x-1.2f,s*(p.h.y-.5f)},k.leaf,.9f);
        seat(p.at({p.h.x-3.5f,s*2.6f},-s*Pi*.5f),p.city,timber,light,p.detail ? 2 : 0);
        globe(p,{p.h.x-1.4f,s*2.3f},k.glow);
    }
    person(p.at({p.h.x-3.5f,2.6f},-Pi*.5f),rng.next(),true);
    crowd(p,{{p.h.x-3.4f,-.8f,2.6f},{p.h.x-4.2f,.1f,-.5f},{p.h.x-6.6f,.7f,Pi}},rng);
}

// ---- Market hall ----

void marketHall(const Plot& p,Zone zone,const Look& k,float ,Rng rng) {
    const unsigned seed=rng.next();
    const int shape=rng.index(3); // One great arch, three gables or a saw.
    constexpr RGB cloths[]{0xb5322f,0xd98a2b,0x1f7a74,0x7b3f86,0x2f5f96,0xc4446a};
    ground(p,k,{k.paving,.6f,0,0,Surface::Concrete},false);
    const Mat iron{zone==Zone::Lantern ? 0x7c2026u : 0x24453fu,.45f,.35f,.05f},glassy{0xbcd8dc,.2f,.1f,.30f},skin{0x5d6a6c,.55f,.3f,.02f};
    const Mat brick=laid(Cover::Brick,zone==Zone::Lantern ? 0x9a4a38 : 0xb09070,.85f,.05f);
    const V2 h{p.h.x-2.6f,p.h.y-2.2f};
    constexpr float eaves=6.2f;
    const int spans=shape==1 ? 3 : shape==2 ? 4 : 1,bays=std::max(3,int(2*h.y/7.5f));
    const float rise=shape ? 3.4f : 5.6f;
    // Columns leave the middle way and the ways between the bays open.
    for (int i=0;i<=bays;++i) for (float s:{-1.f,1.f}) {
        Geo c=p.at({s*h.x,h.y*(2*float(i)/float(bays)-1)});
        if (c.fixture({.5f,.5f},eaves) || p.detail>=2) continue;
        c.cone({},{0,0,eaves},.22f,.17f,iron,p.detail ? 4 : 8,false);
        if (p.detail) continue;
        c.box({0,0,.35f},{.6f,.6f,.7f},stone);
        for (float e:{-1.f,1.f}) c.beam({0,0,eaves-1.4f},{0,e*1.5f,eaves-.1f},.12f,.12f,iron);
        c.beam({0,0,eaves-1.4f},{-s*1.6f,0,eaves+.3f},.12f,.12f,iron);
    }
    Geo g=p.at({});
    g.roof({0,0,eaves+.5f},{2*h.x,2*h.y,1});
    if (p.draws()) {
        // The roof is a row of vaults across the way in. Each has a band of glass at its crown.
        const auto line_=[&](int j,int i,int steps)->V2 { // Along Y and up.
            const float t=float(i)/float(steps),wide=2*h.y/float(spans),y=-h.y+wide*float(j);
            if (shape==0) return {y+wide*t,eaves+rise*std::sin(Pi*t)};
            if (shape==1) return {y+wide*t,eaves+rise*(1-std::abs(2*t-1))};
            return {y+wide*std::min(1.f,t*1.25f),eaves+rise*(t<.8f ? t*1.25f : (1-t)*5)};
        };
        const int steps=shape==0 ? (p.detail>=2 ? 5 : p.detail ? 8 : 14) : shape==1 ? 2 : 5;
        const float x=h.x+1;
        for (int j=0;j<spans;++j) for (int i=0;i<steps;++i) {
            const V2 a=line_(j,i,steps),b=line_(j,i+1,steps);
            const bool open=shape==0 ? i>=steps/2-1 && i<=steps/2 : shape==2 ? i==steps-1 : false;
            if (shape==2 && i>0 && i<steps-1) continue;
            const V2 from=a,to=shape==2 && i==0 ? line_(j,steps-1,steps) : b;
            const Mat m=open ? glassy : skin;
            g.quad({x,from.x,from.y+.2f},{x,to.x,to.y+.2f},{-x,to.x,to.y+.2f},{-x,from.x,from.y+.2f},m,{len(to-from)*.5f,x});
            g.quad({-x,from.x,from.y},{-x,to.x,to.y},{x,to.x,to.y},{x,from.x,from.y},{0xc9b48c,.7f,0,.34f});
            for (float s:{-1.f,1.f}) {
                Geo f=g.local({},s>0 ? 0 : Pi);
                f.quad({x,s*from.x,from.y-.1f},{x,s*to.x,to.y-.1f},{x,s*to.x,to.y+.24f},{x,s*from.x,from.y+.24f},lit(k.glow,s>0 ? 2.6f : 1.2f));
                // The gable is glass between iron bars.
                if (shape!=2) f.quad({h.x-.4f,s*from.x,eaves},{h.x-.4f,s*to.x,eaves},{h.x-.4f,s*to.x,to.y},{h.x-.4f,s*from.x,from.y},lit(0xffcf8e,.55f));
                if (!p.detail && shape==0 && i) f.beam({h.x-.36f,0,eaves},{h.x-.36f,s*from.x,from.y},.09f,.09f,iron);
            }
            if (!p.detail && i%2==0 && shape==0) for (int q=1;q<bays;++q) {
                const float at=x*(2*float(q)/float(bays)-1);
                g.beam({at,from.x,from.y-.12f},{at,to.x,to.y-.12f},.12f,.2f,iron);
            }
        }
        if (p.detail<2) for (float s:{-1.f,1.f}) {
            g.box({s*h.x,0,eaves},{.24f,2*h.y,.34f},iron);
            g.box({0,s*h.y,eaves},{2*h.x,.24f,.34f},iron);
        }
        const std::string_view name=zone==Zone::Lantern ? (seed&1 ? "LADLE HALL" : "FISH MARKET") : (seed&1 ? "MARKET HALL" : "HARVEST HALL");
        for (float s:{-1.f,1.f}) {
            Geo f=g.local({},s>0 ? 0 : Pi);
            facePanel(f,{h.x+1.04f,0,eaves-.4f},.62f*1.5f*float(name.size())+1,1.9f,dark);
            sign(f,{h.x+1.08f,0,eaves-.42f},name,1.5f,2*h.y-6,k.glow,p.detail,3.6f);
        }
        for (float y:{-.6f,0.f,.6f}) for (float q:{-.5f,.5f}) p.glow({q*h.x,y*h.y},8.5f,0xffc88a,.72f,5);
    }
    // Brick rooms close both ends, with the cold stores and the counters of the large stalls.
    for (float s:{-1.f,1.f}) {
        Geo end=p.at({0,s*(h.y-1.4f)});
        if (end.fixture({2*h.x-9,2.8f},3.6f) || !p.draws()) continue;
        block(end,{},{2*h.x-9,2.8f,3.6f},brick);
        Geo f=end.local({0,-s*1.4f,0},-s*Pi*.5f);
        const int n=std::max(1,int((2*h.x-10)/4.2f));
        for (int i=0;i<n && p.detail<2;++i) {
            const float y=4.2f*(float(i)+.5f-.5f*float(n));
            if (p.detail) {facePanel(f,{.04f,y,1.7f},3.4f,2,lit(Warm,.9f)); continue;}
            f.interior({.04f,y,1.7f},{0,-1,0},Shops[(seed>>i)&3],3.4f,2.1f,2.6f);
            f.box({.5f,y,.48f},{.9f,3.5f,.95f},{cloths[(i+int(seed%5))%6],.5f,.1f,.05f});
        }
        windows(end.local({0,s*1.4f,0},s*Pi*.5f),2*h.x-11,1.2f,3,1,{2.2f,1.6f},4.2f,Shops,iron,seed,p.detail);
    }
    // Rows of stalls on both sides of the middle way.
    const float first=Lane*.5f+1.5f,last=h.y-5.4f;
    const int rows=std::max(1,int((last-first)/5.2f)+1),lines=std::max(2,int((2*h.x-3)/3.3f));
    const Mat wood{0x9a6a3a,.75f};
    for (float s:{-1.f,1.f}) for (int r=0;r<rows;++r) {
        const float y=s*(first+(rows>1 ? (last-first)*float(r)/float(rows-1) : 0));
        for (int i=0;i<lines;++i) {
            const unsigned v=rng.next();
            const V2 at{(2*h.x-3)*((float(i)+.5f)/float(lines)-.5f),y};
            if (p.detail>=2 || (p.detail && (i+r)%2)) continue;
            if (v%7==0) crates(p.at(at),wood,2+int(v>>5&1),p.detail);
            else stall(p.at(at,r%2 ? s*Pi*.5f : -s*Pi*.5f),cloths[(v>>8)%6],Warm,Rng{v},p.detail);
        }
        if (r%2==0) lights(p.g,p.on({-h.x+.4f,y+s*1.6f},5.2f),p.on({h.x-.4f,y+s*1.6f},5.2f),.8f,9,zone==Zone::Lantern,k.glow,p.detail);
    }
    if (p.detail>=2) for (float s:{-1.f,1.f}) g.box({0,s*(first+last)*.5f,1.2f},{2*h.x-4,last-first,2.2f},{0x9a5a44,.8f,0,.35f});
    for (float s:{-1.f,1.f}) {
        tableSet(p.at({p.h.x-1.4f,s*(Lane*.5f+2.4f)}),{0xb98a5a,.6f},cloths[seed%6],k.glow,p.detail);
        if (!p.detail) crates(p.at({p.h.x-1.2f,s*(Lane*.5f+5)},.3f),wood,3,0);
        tree(p.at({p.h.x-1.3f,s*(p.h.y-1.6f)}),6.2f,k.leaf,true,Rng{rng.next()},p.detail);
    }
    approach(p,0,Lane,{k.paving,.6f,0,0,Surface::Concrete});
    crowd(p,{{4,4.9f,1.4f},{5,4.8f,1.8f},{-3,-4.9f,-1.5f},{-4.1f,-4.8f,-1.4f},{h.x-2,4.9f,1.6f},{1,-4.8f,-1.7f},{h.x-1,-4.7f,-2},{-h.x+2,4.8f,1.2f},{p.h.x-1,2.4f,.4f}},rng);
}

// ---- Coaches ----

void busStation(const Plot& p,Zone zone,const Look& k,float m,Rng rng) {
    const bool wave=rng.index(2);
    const unsigned seed=rng.next();
    const Mat road{0x7d8083,.46f,0,0,Surface::Asphalt};
    ground(p,k,road,false);
    lanes(p,Kind::Coaches,m,road);
    // Buses stand at an angle along the platform, nose in.
    const float half=p.h.y-11,x0=-p.h.x+9.2f;
    const int bays=std::max(3,int(2*half/5.2f));
    constexpr float turn=.52f;
    if (p.detail<2) p.lay({-p.h.x+5.4f,0},{7.2f,2*half+3},{k.paving,.6f,0,0,Surface::Concrete},.10f);
    kerbs(p,{-p.h.x+5.4f,0},{3.6f,half+1.5f},stone,.11f);
    for (int i=0;i<bays;++i) {
        const float y=2*half*((float(i)+.5f)/float(bays)-.5f);
        const V2 nose{x0+.9f,y};
        const float yaw=Pi-m*turn;
        if (p.near()) for (float s:{-1.f,1.f}) {
            Geo mark=p.tilted(nose+V2{4,m*1.7f+s*2.3f},yaw);
            mark.quad({-4.4f,-.07f,.014f},{4.4f,-.07f,.014f},{4.4f,.07f,.014f},{-4.4f,.07f,.014f},yellow);
        }
        Geo stop=p.at({x0-1.3f,y+m*2.3f});
        if (!stop.fixture({.2f,.8f},3) && p.detail<2) {
            stop.box({0,0,1.5f},{.12f,.12f,3},frameMetal);
            stop.box({0,0,2.7f},{.22f,.9f,.8f},lit(k.paint,1.1f));
            const char number[2]{char('A'+i),0};
            for (float e:{0.f,Pi}) sign(stop.local({},e),{.13f,0,2.7f},number,.7f,1,0xffffff,p.detail);
        }
        const unsigned v=rng.next();
        if (v%4==0) continue;
        Geo bus=p.at(nose,yaw);
        if (!bus.fixture({8.2f,2.5f},v&2 ? 4.25f : 3.05f,{-4.1f,0,0})) nightBus(bus,v,p.detail>=2 ? 3 : p.detail);
    }
    // One long roof over the platform and the noses.
    const float rx=-p.h.x+7,wide=10.4f,high=5.6f,run=2*half+4;
    for (int i=0;i<=bays;++i) {
        Geo leg=p.at({-p.h.x+5.4f,run*(float(i)/float(bays)-.5f)*.94f});
        if (leg.fixture({.36f,.36f},high) || p.detail>=2) continue;
        leg.cone({},{0,0,high-1.2f},.2f,.16f,white,p.detail ? 4 : 8,false);
        for (float s:{-1.f,1.f}) leg.beam({0,0,high-1.3f},{s*3.4f,0,high+.1f},.16f,.2f,white);
    }
    Geo roof=p.at({rx,0});
    roof.roof({0,0,high+.4f},{wide,run,.7f});
    if (p.draws()) {
        const int steps=wave ? (p.detail>=2 ? 6 : p.detail ? 12 : 4*bays) : 1;
        const auto z=[&](int i) {return high+.1f+(wave ? .55f*(1-std::cos(Tau*float(i)/float(steps)*float(p.detail>=2 ? 1 : bays)))*.5f : 0.f);};
        for (int i=0;i<steps;++i) {
            const float a=run*(float(i)/float(steps)-.5f),b=run*(float(i+1)/float(steps)-.5f),x=wide*.5f;
            const V3 up=Up*.4f,p0{-x,a,z(i)+.4f},p1{x,a,z(i)},p2{x,b,z(i+1)},p3{-x,b,z(i+1)+.4f};
            roof.quad(p0+up,p1+up,p2+up,p3+up,{0xe4e6e0,.5f,.1f,.03f},{2,2});
            roof.quad(p3,p2,p1,p0,{0xe9ecea,.6f,0,.5f});
            roof.quad(p1,p2,p2+up,p1+up,lit(k.glow,2.6f));
            roof.quad(p3,p0,p0+up,p3+up,frameMetal);
        }
        for (float s:{-1.f,1.f}) facePanel(roof.local({},s*Pi*.5f),{run*.5f,0,high+.5f},wide,.7f,frameMetal);
        if (p.detail<2) for (int i=0;i<bays;++i) {
            const float y=run*((float(i)+.5f)/float(bays)-.5f);
            roof.quad({2.6f,y-.9f,high+.05f},{2.2f,y-.9f,high+.05f},{2.2f,y+.9f,high+.05f},{2.6f,y+.9f,high+.05f},lit(Daylight,4));
        }
        for (float y:{-.66f,0.f,.66f}) p.glow({rx+1,y*half},8.5f,Daylight,1.3f,5);
        for (float y:{-.8f,-.27f,.27f,.8f}) p.glow({rx+9.5f,y*half},8,Daylight,.9f,6);
    }
    // Tickets, a kiosk and the board of departures at the back.
    Geo office=p.at({-p.h.x+2.1f,-m*(half-4.5f)});
    if (!office.fixture({3,9},3.7f) && p.draws()) {
        block(office,{},{3,9,3.6f},laid(Cover::Tile,k.paint,.6f,.06f));
        office.quad({-1.5f,-4.5f,3.6f},{1.5f,-4.5f,3.6f},{1.5f,4.5f,3.6f},{-1.5f,4.5f,3.6f},{0x6f7674,.8f,0,0,Surface::Concrete});
        for (int i=0;i<3 && p.detail<2;++i) {
            const float y=2.9f*float(i-1);
            if (p.detail) facePanel(office,{1.54f,y,1.6f},2.5f,2,lit(Warm,.9f));
            else office.interior({1.54f,y,1.6f},{0,-1,0},Shops[(seed>>i)&3],2.5f,2,2.8f);
        }
        sign(office,{1.56f,0,3.1f},"TICKETS",.56f,6,Warm,p.detail);
    }
    Geo departures=p.at({-p.h.x+2.2f,m*(half*.3f)});
    for (float s:{-1.f,1.f}) departures.local({0,s*2.8f,0}).fixture({.2f,.2f},4.6f);
    if (p.draws() && p.detail<2) {
        for (float s:{-1.f,1.f}) departures.box({0,s*2.8f,2.3f},{.16f,.16f,4.6f},frameMetal);
        departures.box({0,0,3.5f},{.24f,6.2f,2.3f},dark);
        constexpr std::string_view rows[]{"KILN     00:40  A","HELIX    00:46  C","LANTERN  00:52  B","AIRPORT  01:05  D"};
        for (int i=0;i<4 && !p.detail;++i) departures.text({.14f,0,4.3f-.52f*float(i)},{0,-1,0},Up,rows[(i+int(seed%4))%4],.40f,lit(0xffb22e,2.8f),.62f);
        if (p.detail) facePanel(departures,{.14f,0,3.5f},5.6f,1.6f,lit(0xffb22e,.6f));
    }
    for (int i=0;i<4;++i) {
        const V2 at{-p.h.x+3.4f,half*(.05f+.24f*float(i))*m-m*half*.1f};
        seat(p.at(at),p.city,{0xc98b52,.53f},lit(k.glow,2.2f),p.detail ? 2 : 0);
        if (i%2) person(p.at(at),rng.next(),true);
        if (i==2) collectionBin(p.at(at+V2{0,1.9f*m}),k.paint,p.detail ? 2 : 0);
    }
    for (int i=0;i<5;++i) person(p.at({x0-2.2f-.2f*float(i%2),-m*(half*.2f+.85f*float(i))},m*Pi*.5f),rng.next()); // They queue for one of the buses.
    crowd(p,{{-p.h.x+4.8f,-m*(half-3),Pi},{-p.h.x+5.2f,-m*(half-5.4f),Pi},{-p.h.x+6,m*half*.62f,.2f}},rng);
    // The island between the two mouths carries the sign.
    if (p.detail<2) p.lay({p.h.x-1.4f,0},{2.2f,2*half},turf,.03f);
    kerbs(p,{p.h.x-1.4f,0},{1.15f,half},stone,.13f);
    for (int i=0;i<3;++i) hedge(p,{p.h.x-1.4f,-half+4.2f+half*.6f*float(i)},{p.h.x-1.4f,std::min(-half+1.8f+half*.6f*float(i+1),half-7)},k.leaf,.7f);
    roadSign(p.at({p.h.x-1.4f,half-3.5f},Pi*.5f),"BUS",upper(zone),k.glow,8.6f,p.detail);
    for (int i=0;i<3;++i) {
        const float tall=rng.range(5.2f,6.8f);
        tree(p.at({p.h.x-1.4f,-half+3+half*.6f*float(i)}),tall,k.leaf,false,Rng{rng.next()},p.detail);
    }
}

// ---- Football ----

void footballGround(const Plot& p,Zone zone,const Look& k,float m,Rng rng) {
    const unsigned seed=rng.next();
    ground(p,k,turf,false);
    const Plot pitch=p.part({-1.5f,m*2.5f},{p.h.x-3,p.h.y-6});
    sports(pitch,zone,k,Rng{rng.next()});
    // The club house at the end of the pitch, with the changing rooms and a bar.
    Geo g=p.at({-2,-m*(p.h.y-3.1f)});
    const float length=std::min(24.f,2*p.h.x-8);
    const Mat wall=seed&1 ? laid(Cover::PaintedBrick,0xe6e2d6,.85f,.05f) : laid(Cover::Brick,0x9a5a44,.85f,.05f);
    if (!g.fixture({length,5},4) && p.draws()) {
        house(g,{length,5},3.6f,wall,0x868984,p.detail);
        Geo f=g.local({0,m*2.5f,0},m*Pi*.5f);
        windows(f,length-3,.7f,3,1,{2.3f,1.9f},3.2f,Halls,white,seed,p.detail);
        for (int i=0;i<4 && p.detail<2;++i) facePanel(f,{.03f,0,2.95f+.13f*float(i)},length,.13f,i%2 ? white : Mat{k.paint,.6f,0,.08f});
        constexpr std::string_view clubs[]{"ROVERS","UNITED","ATHLETIC","WANDERERS"};
        const std::string club=upper(zone)+" "+std::string(clubs[seed>>2&3]);
        Geo end=g.local({.5f*length,0,0});
        block(end,{.1f,0,0},{.5f,5.4f,6.4f},{k.paint,.6f,0,.06f});
        sign(end,{.38f,0,5.3f},clubs[seed>>2&3],.9f,4.8f,0xffffff,p.detail);
        if (p.detail<2) end.cone({.34f,0,3.4f},{.42f,0,3.4f},1.2f,1.2f,lit(k.glow,1.4f),p.detail ? 8 : 18);
        sign(f,{.06f,0,4.f},club,.7f,length-4,k.glow,p.detail);
        p.glow({-2,-m*(p.h.y-7)},7,Warm,.7f,3);
    }
    // Hoardings behind the goal towards the street.
    Geo boards=p.at({p.h.x-1.1f,m*3});
    const float wide=2*p.h.y-26;
    if (!boards.fixture({.2f,wide},1.1f) && p.detail<2) {
        constexpr RGB colors[]{0x1f5f92,0xb12a30,0xe8b23a,0x2f6b4c,0x6d4a86};
        constexpr std::string_view names[]{"WAKEBELL","THREE LADLES","RIMEHOOK","FATHOMFOLD","SALTGLASS"};
        const int n=std::max(1,int(wide/5));
        for (int i=0;i<n;++i) for (float e:{0.f,Pi}) {
            Geo f=boards.local({0,wide*((float(i)+.5f)/float(n)-.5f),0},e);
            const int pick=(i+int(seed%5))%5;
            facePanel(f,{.06f,0,.56f},wide/float(n)-.08f,1,{colors[pick],.6f,0,.12f});
            if (!p.detail) sign(f,{.08f,0,.58f},names[pick],.56f,wide/float(n)-.6f,pick==2 ? 0x202020 : 0xffffff,0,1.4f);
        }
    }
    for (int i=0;i<4;++i) {
        const V2 at{p.h.x-1.4f-(i>1 ? 2*p.h.x-3 : 0),m*(p.h.y-2-(i%2 ? 9.f : 0.f))};
        const float tall=rng.range(6,9);
        tree(p.at(at),tall,k.leaf,false,Rng{rng.next()},p.detail);
    }
    const V2 c=V2{-1.5f,m*2.5f};
    for (float x:{-.5f,.5f}) for (float y:{-.5f,.5f}) p.glow(c+V2{x*(p.h.x-3),y*(p.h.y-6)},15,0xe6f1ff,.8f,9);
    for (int i=0;i<11;++i) { // Two teams spread over the grass.
        const V2 at=c+V2{rng.range(-.62f,.62f)*(p.h.x-6),rng.range(-.7f,.7f)*(p.h.y-10)};
        person(p.at(at,heading(c-at)+rng.range(-1.f,1.f)),rng.next());
    }
}

} // namespace night::places

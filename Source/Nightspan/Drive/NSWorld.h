#pragma once
#include "NSMath.h"
#include <unordered_map>

namespace night {
enum class Zone : std::uint8_t { Crown, Lantern, WestQuay, Breakwater, Kiln, Helix, Northline, Highbank, Skyport, Speedway };
inline constexpr std::array<std::string_view,10> ZoneNames{"Crown","Lantern","West Quay","Breakwater","Kiln","Helix","Northline","Highbank","Skyport","Speedway"};
inline std::string_view zoneName(Zone z){return ZoneNames[static_cast<std::size_t>(z)];}
enum class Street : std::uint8_t { Local, Avenue, Express, Ramp, Ridge, Track }; // Tracks are closed to traffic.
enum class Deck : std::uint8_t { Ground, Viaduct, HighBridge, LowBridge, Tunnel, Cutting };
enum class Landmark : std::uint8_t { None, TwinCrown, Market, Ferry, Radar, Crane, Laboratory, Station, Beacon };
enum class Light : std::uint8_t { Uncontrolled, Red, Amber, Green };

struct Road {
    std::string name;
    int a=-1,b=-1;
    Street kind=Street::Local;
    Deck deck=Deck::Ground;
    int lanes=1; // Per direction. One way uses the entire width.
    bool oneWay=false; // One-way paths go from a to b.
    bool levelShoulder=false; // The right half shares pavement with a level turnout or kerb.
    float halfWidth=3.6f, limit=13.89f; // Pavement edge and posted speed in m/s.
    std::vector<V3> path;
    std::vector<float> arc;
    std::vector<float> camber; // Cross slope at each path point of a track, positive down to the right.
    struct Driveway {float s, side, width;};
    std::vector<Driveway> driveways;
    float length() const{return arc.empty()?0:arc.back();}
    // Paved width including any walk, independent of physical barriers.
    static constexpr float walkWidth=.94f, walkRise=.17f;
    float cutSetback() const {return halfWidth+4.4f;}
    bool maintenanceWalk(float s) const {
        return deck==Deck::Tunnel || (deck==Deck::Cutting &&
            (path.front().z>path.back().z ? s : length()-s)>=cutSetback());
    }
    float edgeRadius() const {
        return halfWidth + (deck == Deck::Ground && kind != Street::Ridge && kind != Street::Track ? 2.15f : 0.f);
    }
    V3 at(float s) const;
    V3 tangent(float s) const;
    float bank(float s) const; // Positive = surface descends to the right.
    static constexpr float expressWidth=11.12f, forkReach=105.f;
    static constexpr float flangeWidth=.52f, rampFlangeStart=31.f;
    float girder(float z) const; // Depth of the box under a deck whose surface is at this height.
    float flangeDrop() const { return kind==Street::Ramp ? .05f : deck==Deck::Viaduct ? .025f : 0.f; }
    static constexpr float archStart=1007.f, archEnd=1273.f;
    bool sounding() const {return name=="Sounding Bridge";}
    bool gallery() const {return name=="Crown Gallery";}
    bool wide() const { return kind==Street::Express || (kind==Street::Avenue && halfWidth==expressWidth); }
    float laneOffset(int lane=0) const; // Nonnegative for forward travel, inner lane first.
    float laneDivider() const { return .5f*(laneOffset(0)+laneOffset(1)); }
    V2 outwardAxis(int node) const { return unit((node==a ? tangent(0) : -tangent(length())).xy()); }
    static constexpr float dashPeriod=12.19f, stripeHalfWidth=.075f;
    V3 surface(float s,float lateral) const;
};
struct Junction {
    static constexpr float crossingWidth=2.4f, setbackFromBar=2.f;
    V3 p{};
    std::vector<int> roads;
    bool signal=false;
    float phase=0;
    std::string id;
};
enum class Fixture : std::uint8_t {
    Solid, Streetlamp, Hydrant, StopSign, Meter, CycleStand, Payphone, Cabinet, Drinks, Recycling,
    ServiceCabinet, Bollard, Barrier, Bench, Counter, Charger, Bin, Reel, Scooter,
    Cone, Dolly, Unit
};
// What each fixture takes to knock loose, and how far it goes. Same order as Fixture.
struct Breakaway {
    float mass,hold;      // kg of the free piece, and the m/s its base resists.
    int detail;           // Coarsest tile detail that draws it.
    float carry=0,top=0;  // Share of the closing speed taken up, and its cap in m/s.
};
inline constexpr std::array<Breakaway,22> Breakaways{{
    {0,0,0},               // Solid
    {75,1.7f,2},           // Streetlamp
    {46,1.1f,0},           // Hydrant
    {46,1.1f,1},           // StopSign
    {60,1.1f,0,.50f,7.f},  // Meter
    {45,1.1f,0,.42f,6.f},  // CycleStand
    {130,1.7f,1,.42f,6.f}, // Payphone
    {160,2.4f,1,.34f,5.f}, // Cabinet
    {280,2.4f,1,.34f,5.f}, // Drinks
    {70,1.1f,1,.55f,7.5f}, // Recycling
    {150,2.f,0,.36f,5.5f}, // ServiceCabinet
    {24,1.1f,0,.55f,8.f},  // Bollard
    {38,1.4f,1,.50f,7.f},  // Barrier
    {95,1.4f,1,.42f,5.5f}, // Bench
    {420,3.f,2,.28f,4.f},  // Counter
    {120,1.7f,1,.42f,6.f}, // Charger
    {22,.6f,1,.62f,7.5f},  // Bin
    {48,.8f,1,.58f,8.f},   // Reel
    {15,.4f,1,.66f,7.f},   // Scooter
    {4,.1f,1,.80f,11.f},   // Cone
    {340,1.4f,1,.36f,6.f}, // Dolly, a baggage cart
    {210,1.2f,1,.42f,6.f}  // Unit, an air cargo container
}};
constexpr const Breakaway& breakaway(Fixture kind) {return Breakaways[std::size_t(kind)];}
struct Footprint {
    V3 base{}; // Footprint center at ground level.
    V2 size{}; // X depth and Y frontage in local space, meters.
    float yaw=0, height=0; // Local +X points out onto the street.
    Fixture fixture=Fixture::Solid;
    std::uint8_t variant=0; // Finish picked at placement, so the broken piece matches.
};
inline constexpr float Shelf = 6.f-.26f; // Quayside paving below the road crown and gutter.
struct City;
// Port maintenance launches share one profile for rendering, tire contact and the atlas.
// Distance runs from the level toe to the lip. The lead is a parabolic grade transition.
struct Jump {
    std::string_view name;
    V3 toe;
    V2 direction;
    float length, width, lead, grade;
    V2 entrance; // GPS ends at the street turn, even when a flyover spans the ramp.
    int road;
    float runup=34.f;
    static constexpr float powerStart=-50.f,powerEnd=-3.f;
    float boost=0.f; // Target forward speed on the powered part of the approach, m/s.
    bool extension(const City& city,float s,float& lo,float& hi,float& z,float& slope) const;
    bool compact() const {return length<20.f;}
    V3 start() const {return {at(-runup).xy(),Shelf};}
    V2 marker() const {return at(.5f*length).xy();}
    bool over(V2 point) const {
        const V2 delta=point-toe.xy();
        const float s=dot(delta,direction);
        return s>=0 && s<=length && std::abs(cross(direction,delta))<=.5f*width;
    }
    float rise(float s) const {
        s = clamp(s,0.f,length);
        return grade * (s < lead ? .5f*s*s/lead : s-.5f*lead);
    }
    V3 at(float s,float offset=0) const {
        return toe+V3{direction*s+right(direction)*offset,rise(s)};
    }
};
inline constexpr std::array<Jump,30> Jumps{{
    {"Ballast Cut",{-837.75f,701,5.74f},{0,-1},32,5.2f,12,.14f,{-898.475f,904.000f},162,165.f},
    {"Millrace Transfer",{2033,1366,5.74f},{-1,0},38,5.5f,16,.128f,{2396.525f,1328.000f},311,288.f},
    {"Station Freight",{1552,-1359,5.74f},{-1,0},36,5.2f,16,.135f,{2341.525f,-1335.000f},306,275.f},
    {"Sterling Vault",{-2312.12549f,-997.80408f,5.74f},{0.0279890299f,-0.9996082187f},14,5.5f,8,.12f,{-2330.000f,-426.325f},226,500.f},
    {"Glass Matinee",{-1193.33044f,-1020.04791f,5.74f},{0.9992403984f,0.0389703773f},14,5.5f,8,.12f,{-1496.875f,-876.000f},7,435.f},
    {"Tide Ledger",{-559.09680f,-1006.79785f,5.74f},{0.9997580647f,-0.0219946764f},14,5.5f,8,.12f,{-898.475f,-876.000f},1,400.f},
    {"Lost Pier",{-2498,671,5.74f},{0,1},14,5.5f,8,.12f,{-2612.16f,226.48f},318,424.f,77.f},
    {"Cinder Crates",{-2610,700,5.74f},{0,1},14,5.5f,8,.12f,{-2648.024f,264.136f},318,427.f},
    {"Night Catch",{-3083.42876f,793.11829f,5.74f},{-0.2419218956f,0.9702957263f},14,5.5f,8,.12f,{-2906.325f,363},312,400.f},
    {"Ferry Wake",{-1396.81062f,1974.19908f,5.74f},{-0.5591929035f,0.8290375726f},14,5.5f,8,.12f,{-901.525f,1076},249,1040.f},
    {"Empty Bins",{-2958.02402f,2077.84313f,5.74f},{0.0174524064f,0.9998476952f},14,5.5f,8,.12f,{-2906.325f,1001},229,1030.f},
    {"Gate Watch",{-1824,2304,5.74f},{1,0},14,5.5f,8,.12f,{-2868.471f,2158.198f},356,1003.f,88.f},
    {"Gauge Run",{-133,945,5.74f},{1,0},14,5.5f,8,.12f,{-298.475f,1024},251,232.f},
    {"Pile Driver",{382,1470,5.74f},{0,-1},14,5.5f,8,.12f,{301.525f,1668},252,224.f},
    {"Inland Echo",{-385,1376,5.74f},{0,1},14,5.5f,8,.12f,{-301.525f,1154},251,222.f},
    {"Clay Slip",{700.65f,1261,5.74f},{-0.0139621803f,0.999902524f},14,5.5f,8,.12f,{898.475f,797},205,400.f,74.f},
    {"Rivet Press",{2698,800,5.74f},{0,-1},14,5.5f,8,.12f,{2720,2193.675f},240,1350.f,98.f},
    {"Gate Freight",{2495,2297,5.74f},{1,0},14,5.5f,8,.12f,{1830,2075},338,725.f},
    {"Twin Pens",{746,-116,5.74f},{0,1},14,6.f,8,.135f,{710,-490},299,305.f,75.f},
    {"Flint Relay",{3071,130,5.74f},{0,1},14,5.5f,8,.12f,{2860,-413.675f},239,520.f},
    {"Pressure Lock",{3159,-180,5.74f},{0,-1},14,5.5f,8,.12f,{2906.325f,760},240,870.f},
    {"Ticket Punch",{1823,-1459,5.74f},{1,0},14,5.5f,8,.12f,{1506.325f,-1435},327,300.f},
    {"Sleeper Spur",{560.4503f,-1667.299f,5.74f},{-0.79863551f,-0.6018150232f},14,5.5f,8,.12f,{898.475f,-1486},242,330.f},
    {"Night Edition",{1954.8038f,-1304.9803f,5.74f},{-0.9975640503f,0.0697564737f},14,5.5f,8,.12f,{2338.475f,-1382},306,330.f},
    {"Mint Signal",{-2434.00000f,-1015.00000f,5.74f},{0.0000000000f,-1.0000000000f},14,5.5f,8,.12f,{-2447.000f,-426.325f},332,500.f,80.f},
    {"Bronze Beam",{-1521.39624f,-1106.16223f,5.74f},{-0.9084904194f,-0.4179055989f},14,5.5f,8,.12f,{-1298.475f,-876.000f},5,400.f},
    {"Fir Bend",{-2720.37695f,-1094.67554f,5.74f},{-0.0324828476f,-0.9994723201f},14,5.5f,8,.12f,{-2648.000f,-426.325f},227,615.f},
    {"Tidemark Gap",{-238,-67.65f,17.14f},{1,0},108,13,104,.14f,{-733.175f,-61.15f},297,488.f,65.f},
    {"Lantern Rise",{-2710,1929.5f,5.74f},{1,0},62,6,28,.166f,{-2900,1929.5f},357,174.f,52.f},
    {"Last Ferry",{-800,1098.475f,17},{-1,0},36,6,16,.14f,{-301.525f,1086.475f},251,470.f}
}};

struct Breakage {
    Footprint source;
    V2 direction{}; // horizontal unit of motion
    float speed=0, age=0; // impact m/s and elapsed seconds
    float unseen=0;
    bool matches(V3 base) const {return len2(source.base-base)<.0025f;}
};
struct Lot : Footprint {
    Zone zone=Zone::Crown;
    Landmark landmark=Landmark::None;
    std::uint32_t seed=1;
    std::array<bool,2> streetSides{}; // Cross street visible from the -Y and +Y walls.
    enum class Use : std::uint8_t { Building, Loading, Parking, Court, Alley, Infill };
    Use use=Use::Building;
    // What a car at this height runs into. Shop windows stand a metre out from the wall at street level.
    Footprint solid(float z) const {
        Footprint box=*this;
        if (z<base.z+4) {
            box.size.x+=1;
            box.base+=V3{dir(yaw)*.5f,0};
        }
        return box;
    }
};
struct Hit {
    int road=-1, segment=-1;
    V3 p{}, tangent{1,0,0}; // Closest center point and forward unit vector.
    float s=0, offset=0, distance=1e9f, halfWidth=0, groundZ=6, bank=0;
    bool valid()const{return road>=0;}
};
struct Span {int road=-1,segment=-1;};
// Actual gutter and footway boundaries, including the low ends of crossings.
struct Curb {
    V3 a,b,backA,backB;
    float heightA,heightB;
    static constexpr float channel=.35f, depth=.02f, nose=.21f, rise=.15f, top=rise-depth;
    V2 runA{},runB{};
    bool driveway=false;
    static constexpr float entrance=.025f;
};
struct Cell {
    int x=0,y=0;
    std::vector<Span> spans; // Midpoint ownership, each span appears once.
    std::vector<int> junctions,lots;
    std::vector<Lot> towers; // Skyline sites outside the street frontage.
    std::vector<Lot> yards; // Open spaces between buildings, indexed after street fixtures.
    std::vector<Curb> curbs;
    std::vector<std::array<V3,3>> ground; // Driveable relief triangles. The flat quay needs no storage.
    std::vector<std::array<V3,3>> promenades; // Clipped footprints of closed city blocks.
    bool onPromenade(V2 point) const;
    std::vector<Footprint> fixtures; // Street hardware, independent of streamed visual detail.
    std::vector<Footprint> roofs; // Canopies over open ground, in nobody's way but the camera's.
};
constexpr float CellSize=128.f;
// The surveyed chart, on whole cells. South of the city's own edge lies the outer bay with the Skyport and the Speedway.
// The bay reaches further east than the city, whose own cells end at CityEast.
inline constexpr V2 MapLow{-3200,-2700},MapHigh{4736,4480};
inline constexpr float CityEdge=2432, CityEast=3200; // The city's south shore is clear of its last tower and jump.
inline constexpr float SkyportShift=384; // How far the whole Skyport has moved toward the city from its drawn plan.
// Metres along a cable-stayed span from the middle of its two pylons, which stand 150 m to either side.
inline constexpr float SkyportCrest=CityEdge+300;
inline float fromCrest(V3 p) {return p.y>=CityEdge ? p.y-SkyportCrest : p.x+750;}
inline int cellCoord(float x){return static_cast<int>(std::floor(x/CellSize));}
inline int cellKey(int x,int y){return (y+1024)*2048+(x+1024);}
inline V2 cellCenter(int x,int y){return {(x+0.5f)*CellSize,(y+0.5f)*CellSize};}
struct Spawn {V3 p{-1160,1110,6};float yaw=0;int road=-1;};
struct Route {
    std::vector<int> roads, nodes;
    std::vector<V3> line;
    float distance=0;
};
struct Course {
    std::string_view name{},story{};
    Zone zone=Zone::Crown;
    int laps=1,rating=1; // Track difficulty from 1 to 5.
    bool circuit=false;
    Spawn pad{};
    Route route; // One lap, start to stripe. roads[i] is the road under line[i].
    std::vector<float> arc,width,bank,curvature,pace; // The bank follows the travel, as in Hit.
    std::vector<float> checkpoints; // Ordered distances. The last one is the finish.
    struct Turn {float s,angle,speed; int road;}; // Degrees. Right is positive.
    std::vector<Turn> turns;
    float length()const{return route.distance;}
    bool closed()const; // A race track of its own, wide and without street traffic.
    Hit at(float s)const; // Travel tangent, metres along the lap. Negative on the starting grid.
    float targetSpeed(float s)const;
};
struct City {
    std::vector<Course> courses;
    std::vector<Road> roads;
    std::vector<Junction> nodes;
    std::vector<Lot> lots;
    std::unordered_map<int,Cell> cells;
    std::unordered_map<int,std::vector<Span>> nearby;
    Spawn garage{};
    double centerlineMeters=0;
    bool apron(const Road& r) const { return garage.road>=0 && &roads[garage.road]==&r; }
    bool branch(const Road& r) const { return r.oneWay || apron(r); }
    float landHeight(V2 point,V2* slope=nullptr) const;
    float mouth(int node) const;
    bool forkAlong(const Road& r,int node) const;
    bool onStripe(const Hit& hit) const;
    float rainExposure(const Road& road,float s) const;
    float tunnelDepth(V3 p,int road) const; // Metres from the nearer portal, zero outside.
    // Share the layout between pavement painting and the tire contact model.
    // A period of zero is solid. All distances are measured in metres.
    template<class Emit>
    void stripes(const Road& road,float station,bool clipped,Emit emit) const {
        if (road.kind==Street::Track) return; // The Speedway has its own markings.
        const bool express=road.wide();
        const bool ramp=road.kind==Street::Ramp;
        const bool garageApron=apron(road);
        const bool turnout=road.oneWay && road.deck==Deck::Ground;
        if (!branch(road)) {
            if (express || road.kind==Street::Avenue) {
                for (float side:{-1.f,1.f}) {
                    emit(side*(express ? 1.8f : 1.6f),true,0.f,0.f);
                    emit(side*road.laneDivider(),false,3.05f,Road::dashPeriod);
                }
            } else emit(0.f,true,0.f,0.f);
        }
        if ((road.kind==Street::Local && !garageApron && !turnout) || (ramp && clipped) ||
            (garageApron && station>32) || (turnout && std::min(station,road.length()-station)<18)) return;
        const bool fork=(express || road.kind==Street::Ridge) &&
            ((station<76 && forkAlong(road,road.a)) || (road.length()-station<76 && forkAlong(road,road.b)));
        const float inset=express ? 2.f : ramp ? 1.6f : garageApron ? .37f : .22f;
        for (float side:{-1.f,1.f}) {
            if (turnout && side<0) continue;
            const float edge=side*(road.halfWidth-inset);
            const bool transfer=side<0 && road.name=="Outer Quay Rise" &&
                station>590.254f && station<760.342f;
            if (transfer || (fork && (express || side>0))) emit(edge,false,.91f,3.65f);
            else emit(edge,ramp && side<0,0.f,0.f);
        }
    }
    Hit sample(V3 p,int preferred=-1) const;
    // Chassis reference surface. Individual tires also follow the curbs and raised walks.
    float driveHeight(V3 p,const Hit& road,V2* slope=nullptr) const;
    bool transferHeight(V3 p,float& z,V2* slope=nullptr) const;
    bool garageHeight(V3 p,float& z,V2* slope=nullptr) const; // Decks and ramps of the Skyport garages.
    float garageCover(V3 p) const; // Metres in from the open edge under a garage deck, zero in the open.
    bool garageSlab(V3 p,float margin) const; // Inside a garage deck, or closer to it than the margin.
    float tireHeight(V3 p,const Hit& road,float radius) const;
    void indexRoads();
    void indexLots();
};

// The service decks are outside the traffic network. Use the same longitudinal
// grade and lateral edges for the beams, running surface and wheel queries.
// Station zero is the toe. Return false over open air and beyond either mouth.
inline bool Jump::extension(const City& city,float s,float& lo,float& hi,float& z,float& slope) const {
    const auto approach=[&](float run,float a,float b,float c,float grade) {
        const float up=clamp(run,0,a);
        const float straight=clamp(run-a,0,b);
        const float crest=clamp(run-a-b,0,c);
        z=Shelf+grade*(.5f*up*up/a+straight+crest*(1-.5f*crest/c));
        slope=grade*(up/a-crest/c);
    };
    if (this==&Jumps[27]) {
        if (s>=-492 && s<=0) {
            approach(s+492,22,123,112,.06f);
            hi=lerp(3.1f,7.f,sat((s+474)/80));
        } else if (s>=158 && s<=1001) {
            approach(1001-s,12,100,120,.06f);
            slope=-slope;
            hi=lerp(11.5f,3.1f,sat((s-858)/130));
        } else return false;
        lo=-hi;
        return true;
    }
    if (this==&Jumps[28] && s>=94 && s<=570) {
        const Road& rise=city.roads[363];
        const float station=284.095f+(s-94)*1.0005186f;
        const V3 axis=rise.tangent(station);
        slope=axis.z/axis.x;
        z=rise.at(station).z;
        lo=lerp(-6.5f,6.725f,sat((s-400)/170));
        hi=7.2f;
        return true;
    }
    if (this==&Jumps[29] && s>=-490 && s<=0) {
        approach(s+470,20,85,20,(17.f-Shelf)/105.f);
        hi=4;
        lo=-hi;
        return true;
    }
    return false;
}

// Follow the district grid only where its raised edge changes grade. Both
// the mesh and the contact plane use fractions of the original curb panel.
template<class Emit>
inline void apronSections(const City& city,V3 a,V3 b,V2 runA,V2 runB,Emit emit) {
    const V2 u=a.xy()+runA,v=b.xy()+runB;
    float z=city.landHeight(u);
    const float end=city.landHeight(v);
    V3 start=a;
    float from=0;
    if (len2(runA-runB)==0 && (u.x==v.x || u.y==v.y)) {
        constexpr int steps=16; // Row-major triangle pairs in districtPaving.
        constexpr float step=CellSize/steps;
        const bool row=u.y==v.y;
        const float p=row ? u.x : u.y,q=row ? v.x : v.y;
        const float stride=p<q ? step : -step;
        for (float cut=(std::floor(p/stride)+1)*stride; (cut-q)*stride<0; cut+=stride) {
            const V2 point=row ? V2{cut,u.y} : V2{u.x,cut};
            auto owner=city.cells.find(cellKey(cellCoord(point.x),cellCoord(point.y)));
            if (owner==city.cells.end() || owner->second.ground.size()!=2*steps*steps ||
                !owner->second.onPromenade(point)) continue;
            const float t=(cut-p)/(q-p),height=city.landHeight(point);
            // Compare against the next grid line, or the end of a short panel.
            const float next=std::min(1.f,(cut+stride-p)/(q-p));
            const float nextZ=next==1 ? end : city.landHeight(lerp(u,v,next));
            if (std::abs(height-lerp(z,nextZ,(t-from)/(next-from)))<=.00001f) continue;
            const V3 mid=lerp(a,b,t);
            emit(start,mid,z,height,from,t);
            start=mid;
            z=height;
            from=t;
        }
    }
    emit(start,b,z,end,from,1.f);
}

// Pure map functions. The road author defines the coastline and base terrain.
bool waterAt(V2 p);
float terrainAt(V2 p);
float districtRise(V2 p);
Zone zoneAt(V2 p);
void buildRoads(City& city);
void skyportRoads(City& city);
void speedwayRoads(City& city);
void skyportKerbs(City& city);
void buildLots(City& city);
void buildYards(City& city);
void siteTowers(const City& city,Cell& cell);
void indexFixtures(City& city);
float junctionSetback(const City& city,const Road& r,int node);
void buildCourses(City& city);
City makeCity();
Light signalAt(const City& city,int node,int road,double seconds,bool leftTurn=false);
bool hasLeftTurn(const City& city,int node,int road);
bool stopRequired(const City& city,int node);
Spawn laneSpawn(const City& city,int road,float s,bool forward=true);
// Use the same horizontal and deck tolerances for route previews and arrival.
inline bool atStop(V3 p, V3 target) {
    return std::abs(p.z - target.z) < 1.f && len2(p.xy() - target.xy()) < 12.f * 12.f;
}
Hit routeMatch(const City& city, V3 p, V2 travel, Hit support);
Route routeTo(const City& city, V3 from, float yaw, V3 to);
Route routeTo(const City& city, V3 from, float yaw, V3 to, float speed);
} // namespace night

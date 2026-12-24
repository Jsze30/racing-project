#pragma once
#include "NSMath.h"
#include <unordered_map>

namespace night {
enum class Zone : std::uint8_t { Crown, Lantern, WestQuay, Breakwater, Kiln, Helix, Northline, Highbank };
inline constexpr std::array<std::string_view,8> ZoneNames{"Crown","Lantern","West Quay","Breakwater","Kiln","Helix","Northline","Highbank"};
inline std::string_view zoneName(Zone z){return ZoneNames[static_cast<std::size_t>(z)];}
enum class Street : std::uint8_t { Local, Avenue, Express, Ramp, Ridge };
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
    bool levelShoulder=false; // The right half shares pavement with a level turnout.
    float halfWidth=3.6f, limit=13.89f; // Pavement edge and posted speed in m/s.
    std::vector<V3> path;
    std::vector<float> arc;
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
        return halfWidth + (deck == Deck::Ground && kind != Street::Ridge ? 2.15f : 0.f);
    }
    V3 at(float s) const;
    V3 tangent(float s) const;
    float bank(float s) const; // Positive = surface descends to the right.
    static constexpr float expressWidth=11.12f, forkReach=105.f;
    static constexpr float flangeWidth=.52f, rampFlangeStart=31.f;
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
enum class Fixture : std::uint8_t { Solid, Streetlamp, Hydrant };
struct Footprint {
    V3 base{}; // Footprint center at ground level.
    V2 size{}; // X depth and Y frontage in local space, meters.
    float yaw=0, height=0; // Local +X points out onto the street.
    Fixture fixture=Fixture::Solid;
};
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
    bool compact() const {return length<20.f;}
    V3 start() const {return at(compact() ? -runup : -100.f);}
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
inline constexpr std::array<Jump,27> Jumps{{
    {"Ballast Cut",{-837.75f,701,5.74f},{0,-1},32,5.2f,12,.14f,{-898.475f,904.000f},162},
    {"Millrace Transfer",{2033,1366,5.74f},{-1,0},38,5.5f,16,.128f,{2396.525f,1328.000f},311},
    {"Station Freight",{1552,-1359,5.74f},{-1,0},36,5.2f,16,.135f,{2341.525f,-1335.000f},306},
    {"Sterling Vault",{-2139,-660,5.74f},{-1,0},14,4.4f,8,.12f,{-2076.000f,-661.525f},23,29.f},
    {"Glass Matinee",{-1097,-142,5.74f},{0.065f,0.997885264f},14,4.4f,8,.12f,{-1101.525f,-204.000f},29,29.f},
    {"Tide Ledger",{-839,-670.5f,5.74f},{1,0},14,4.4f,8,.12f,{-898.475f,-646.500f},14},
    {"Lost Pier",{-816,233.69357f,5.74f},{0.5f,0.866025404f},14,4.4f,8,.12f,{-871.000f,186.325f},297},
    {"Cinder Crates",{-2343.5061f,234.09184f,5.74f},{0.258819045f,0.965925826f},14,4.4f,8,.12f,{-2382.000f,181.525f},303},
    {"Night Catch",{-2826,464,5.74f},{1,0},14,4.4f,8,.12f,{-2893.675f,488.000f},229},
    {"Ferry Wake",{-913.5f,1180,5.74f},{-0.148340453f,0.988936353f},14,4.4f,8,.12f,{-901.525f,1076.000f},249},
    {"Empty Bins",{-1580,1099,5.74f},{-1,0},14,4.4f,8,.12f,{-1476.000f,1098.475f},247},
    {"Gate Watch",{-1697.5f,2103,5.74f},{0.707106781f,0.707106781f},14,4.4f,8,.12f,{-1781.864f,2057.382f},356},
    {"Gauge Run",{-232,1093,5.74f},{1,0},14,4.4f,8,.12f,{-298.475f,1117.000f},251},
    {"Pile Driver",{382,1373,5.74f},{0,-1},14,4.4f,8,.12f,{301.525f,1453.000f},252},
    {"Inland Echo",{-167,1492,5.74f},{0.6f,0.8f},14,4.4f,8,.12f,{-298.475f,1444.000f},251},
    {"Clay Slip",{851,842,5.74f},{-0.7071067812f,0.7071067812f},14,4.4f,8,.12f,{898.475f,769.000f},205},
    {"Rivet Press",{2465,470,5.74f},{1,0},14,4.4f,8,.12f,{2400.199f,493.776f},309},
    {"Gate Freight",{1996,1825,5.74f},{0,1},14,4.4f,8,.12f,{2020.000f,1758.475f},311},
    {"Twin Pens",{845,-661.525f,5.74f},{-1,0},14,4.4f,8,.12f,{924.000f,-661.525f},54},
    {"Flint Relay",{1798.475f,-125,5.74f},{0,1},14,4.4f,8,.12f,{1798.475f,-204.000f},70},
    {"Pressure Lock",{1158,-17.5f,5.74f},{1,0},14,4.4f,8,.12f,{901.525f,6.500f},230},
    {"Ticket Punch",{957,-1438,5.74f},{1,0},14,4.4f,8,.12f,{901.525f,-1414.000f},242},
    {"Sleeper Spur",{847.02314f,-1828.16829f,5.74f},{-0.882947593f,-0.469471563f},14,4.4f,8,.12f,{924.000f,-1801.525f},337},
    {"Night Edition",{1562,-1714.5f,5.74f},{1,0},14,4.4f,8,.12f,{1506.325f,-1690.500f},244},
    {"Mint Signal",{-2302,-1220,5.74f},{0,-1},14,4.4f,8,.12f,{-2098.475f,-876.000f},12},
    {"Bronze Beam",{-1655,-1112,5.74f},{-1,0},14,4.4f,8,.12f,{-1496.875f,-876.000f},7},
    {"Fir Bend",{-2670,-1680,5.74f},{1,0},14,4.4f,8,.12f,{-2098.475f,-876.000f},12}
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
};
constexpr float CellSize=128.f;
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
    std::vector<float> arc,width,curvature,pace;
    std::vector<float> checkpoints; // Ordered distances. The last one is the finish.
    struct Turn {float s,angle,speed; int road;}; // Degrees. Right is positive.
    std::vector<Turn> turns;
    float length()const{return route.distance;}
    Hit at(float s)const; // Travel tangent, metres along the lap. Negative on the starting grid.
    float targetSpeed(float s)const;
};
struct City {
    std::array<Course,8> courses{};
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
            if (fork && (express || side>0)) emit(edge,false,.91f,3.65f);
            else emit(edge,ramp && side<0,0.f,0.f);
        }
    }
    Hit sample(V3 p,int preferred=-1) const;
    // Chassis reference surface. Individual tires also follow the curbs and raised walks.
    float driveHeight(V3 p,const Hit& road,V2* slope=nullptr) const;
    float tireHeight(V3 p,const Hit& road,float radius) const;
    void indexRoads();
    void indexLots();
};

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

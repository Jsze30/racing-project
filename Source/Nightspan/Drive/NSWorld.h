#pragma once
#include "NSMath.h"
#include <span>
#include <unordered_map>

namespace night {
enum class Zone : std::uint8_t { Crown, Lantern, WestQuay, Breakwater, Kiln, Helix, Northline, Highbank, Skyport, Speedway };
inline constexpr std::array<std::string_view,10> ZoneNames{"Crown","Lantern","West Quay","Breakwater","Kiln","Helix","Northline","Highbank","Skyport","Speedway"};
inline std::string_view zoneName(Zone z){return ZoneNames[static_cast<std::size_t>(z)];}
enum class Street : std::uint8_t { Local, Avenue, Express, Ramp, Ridge, Track }; // Tracks are closed to traffic.
enum class Deck : std::uint8_t { Ground, Viaduct, HighBridge, LowBridge, Tunnel, Cutting };
enum class Landmark : std::uint8_t { None, TwinCrown, Market, Ferry, Radar, Crane, Laboratory, Station, Beacon, Garage };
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
    struct Driveway {float s, side, width; bool launch=false;};
    std::vector<Driveway> driveways;
    float length() const{return arc.empty()?0:arc.back();}
    // Paved width including any walk, independent of physical barriers.
    static constexpr float walkWidth=.94f, walkRise=.17f, lookoutRise=.12f;
    bool lookout() const {return deck==Deck::Ground && oneWay && kind!=Street::Track;} // Beside the pass, with a paved walk on its right.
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
    bool narrow() const { return !oneWay && halfWidth<3.4f; } // Two lanes and nothing beside them.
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
    {170,4.5f,2},          // Streetlamp
    {46,1.1f,0},           // Hydrant
    {46,2.2f,1},           // StopSign
    {60,1.1f,0,.50f,7.f},  // Meter
    {45,1.1f,0,.42f,6.f},  // CycleStand
    {130,1.7f,1,.42f,6.f}, // Payphone
    {160,2.4f,1,.34f,5.f}, // Cabinet
    {280,2.4f,1,.34f,5.f}, // Drinks
    {70,1.1f,1,.55f,7.5f}, // Recycling
    {150,2.f,0,.36f,5.5f}, // ServiceCabinet
    {24,1.1f,1,.55f,8.f},  // Bollard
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
// The road at the far end of a jump. A direct motorway merge aims a
// measured distance beyond the lip. Bridges have their own approaches.
struct Landing {
    float width,z;
    int road;
    float from=0;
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
    static constexpr float powerStart=-50.f,powerEnd=-3.f;
    float boost=0.f; // Target forward speed on the powered part of the approach, m/s.
    Landing landing{};
    float startZ=Shelf;
    V3 walk(const City& city) const; // Station, half width and height where the Tidemark deck meets the walk of the far street.
    // Decks beside or beyond the ramp: the service bridges and the landing.
    bool extension(const City& city,float s,float& lo,float& hi,float& z,float& slope) const;
    float stripAcceleration(const City& city,V3 p,V2 forward,float speed) const {
        if (speed<0 || speed>=boost) return 0;
        const V2 delta=p.xy()-toe.xy();
        const float s=dot(delta,direction);
        if (s<powerStart || s>powerEnd || std::abs(cross(direction,delta))>.5f*width) return 0;
        float lo,hi,z,slope;
        if (!extension(city,s,lo,hi,z,slope)) z=Shelf;
        if (std::abs(p.z-z)>.4f) return 0;
        const float strip=smooth(powerStart,powerStart+5,s)*smooth(powerEnd,powerEnd-5,s);
        return 22.f*smooth(.92f,.996f,dot(forward,direction))*strip*smooth(0,5,boost-speed);
    }
    V3 start() const {return {at(-runup).xy(),startZ};}
    V2 marker() const {return at(.5f*length).xy();}
    bool over(V2 point) const {
        const V2 delta=point-toe.xy();
        const float s=dot(delta,direction);
        return s>=0 && s<=length && std::abs(cross(direction,delta))<=.5f*width;
    }
    // Lantern shares its corner with the rail of the adjacent overpass.
    float mouthWidth() const {return road==357 ? 12.f : width+14.f;}
    // Reserve the actual street turn and approach. Traffic on the road
    // beneath a flight and on the destination road keeps its own space.
    bool needs(V2 point,float margin=0) const {
        const V2 d=point-toe.xy();
        const float s=dot(d,direction);
        if (s>=-runup-margin && s<=length+margin && std::abs(cross(direction,d))<.5f*width+margin) return true;
        const V2 approach=start().xy()-entrance;
        const float t=sat(dot(point-entrance,approach)/std::max(.01f,len2(approach)));
        const float radius=lerp(.5f*mouthWidth(),.5f*width,t)+margin;
        return len2(point-entrance-approach*t)<radius*radius;
    }
    float rise(float s) const {
        s = clamp(s,0.f,length);
        return grade * (s < lead ? .5f*s*s/lead : s-.5f*lead);
    }
    V3 at(float s,float offset=0) const {
        return toe+V3{direction*s+right(direction)*offset,rise(s)};
    }
};
inline constexpr std::array<Jump,14> Jumps{{
    {"Tidemark Gap",{-238,-67.65f,17.14f},{1,0},108,13,104,.14f,{-746,-67.65f},297,488,65,{23,15.7f,301}},
    {"Lantern Rise",{-2710,1929.5f,Shelf},{1,0},62,10,28,.166f,{-2900,1926.3f},357,174,52,{13,15,363}},
    {"Last Ferry",{-800,1099.475f,17},{-1,0},36,7.36f,16,.08f,{-301.525f,1099.475f},251,470,0,{6,6,248}},
    {"Rivet Drop",{2903,-90,25},{0,-1},36,7.36f,16,.06f,{2841,153},351,34,0,{16,6,315},25},
    {"Capstan Cut",{-2577.836f,17.948f,Shelf},{-.075781f,-.997124f},70,8,32,.255f,{-2565,186.5f},318,156,50,{7,16,275,151}},
    {"Helix Vault",{2617.204f,-494,Shelf},{-.0359767f,-.9993526f},64,6,32,.32f,{2619.76f,-423.125f},238,62,50,{6,16,266,192}},
    {"Low Span Leap",{90,1368.6f,Shelf},{.999119165f,-.041963005f},54,7.4f,30,.39f,{4.57f,1369.5f},254,66,54,{6.5f,16,269,210}},
    {"Station Spur",{975.11334f,-1430.33789f,Shelf},{.99865074f,-.05192984f},84,6.4f,30,.24f,{901.525f,-1426.5f},483,62,52,{6,16,325,160}},
    {"Mint Flight",{-2030.08069f,-798.26f,Shelf},{.998847336f,-.048f},102,6,34,.383f,{-2100,-794.9f},12,60,51,{6,23,477,212}},
    {"Gauge Slip",{2190.52557f,-1470.31937f,Shelf},{-.99816823f,.06049952f},82,6,32,.33f,{2337.87f,-1479.25f},306,130,50,{6,16,265,177}},
    {"Quay Sling",{-1602.1538f,1328.2311f,Shelf},{-.998216396f,.059699475f},88,6.4f,32,.32f,{-1506.325f,1322.5f},224,85,50,{6,16,274,180.325f}},
    {"Millrace Lift",{1904.06818f,1330.225f,Shelf},{-.998749218f,.05f},80,6.4f,32,.37f,{1978.475f,1326.5f},319,66,49,{6,16,268,220}},
    {"Freight Lift",{1672.03053f,104.66850f,Shelf},{-.100689057f,-.994917943f},80,6.4f,32,.31f,{1679.5f,178.475f},190,62,50,{6,22,344,182}},
    {"Survey Split",{1948,-903,23},{-1,0},36,7.36f,16,.07f,{2224,-805},336,46,0,{8,6,51},23}
}};

struct Breakage {
    Footprint source;
    V2 direction{}; // horizontal unit of motion
    float speed=0, age=0; // impact m/s and elapsed seconds
    float unseen=0;
    bool matches(V3 base) const {return len2(source.base-base)<.0025f;}
};
// What stands on a works site, kept in Lot::variant.
enum class Works : std::uint8_t {
    Stacks, Terminal, Trailers, Cars, Bays, Shed, Tank, Sphere, Silos, Heap, Scrap, Panels, Glasshouse,
    Substation, Turbines, Chimney, Cooling, Wagons, Crane, Slipway, Racks, Dish
};
struct Lot : Footprint {
    Zone zone=Zone::Crown;
    Landmark landmark=Landmark::None;
    std::uint32_t seed=1;
    std::array<bool,2> streetSides{}; // Cross street visible from the -Y and +Y walls.
    enum class Use : std::uint8_t { Building, Loading, Parking, Court, Alley, Infill, Green, Works, Streetside }; // Green is planted: woods, parks and gardens. Works are port and industry. Streetside is what stands in front of the houses.
    Use use=Use::Building;
    bool beneath=false; // Under or beside a viaduct. Nothing on it is taller than its height.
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
// Somebody who stays in one place. Seated, the origin lies on the floor below the hips, and the seat is SeatHeight high.
struct Standing {
    static constexpr float SeatHeight=.47f;
    V3 p{};
    float yaw=0,rank=0; // The higher the rank, the busier it has to be before they come out. Below 0 they always do.
    unsigned seed=0;
    int look=0; // Which outfit.
    bool seated=false;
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
    std::vector<Standing> people; // Drawn by the crowd, so a car can hit them.
    std::vector<Footprint> roofs; // Canopies over open ground, clear of road traffic.
    std::vector<std::pair<V3,V3>> stays; // Bridge cables, from the deck to the pylon.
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
// A place to change vehicles. X runs from the pad along the way a car drives in, Y to its right.
struct Garage {
    std::string_view name;
    Spawn pad; // On the floor, facing away from the door. The road is the street in front of it.
    V2 outline; // The building, from the street wall inward and along it.
    float height;
    float apron=0; // How far the floor reaches out of the door, where the land in front lies lower than the street.
    V2 low{-7.5f,-6.8f},high{6,6.8f}; // Open floor around the pad. What furnishes the room stands outside of it, along the walls.
    float ceiling=4.8f; // Clear height over the open floor.
    static constexpr float door=-8.5f; // The outer face of the front wall, and the door in the middle of it.
    static constexpr V2 opening{7.6f,4.3f}; // Width and height of the doorway.
    static constexpr V2 room{9,9.6f}; // The back wall and the two side walls.
    V2 local(V2 p) const {return rotate(p-pad.p.xy(),-pad.yaw);}
    Spawn parked() const {return {pad.p,wrapAngle(pad.yaw+Pi),pad.road};} // On the pad, ready to drive out.
    bool inside(V3 p) const { // On the open floor, behind the door.
        const V2 q=local(p.xy());
        return q.x>low.x && q.x<high.x && q.y>low.y && q.y<high.y && std::abs(p.z-pad.p.z)<ceiling;
    }
    float depth(V2 p) const { // Metres in from the doorway, zero outside.
        const V2 q=p-pad.p.xy();
        if (len2(q)>225) return 0;
        const V2 at=rotate(q,-pad.yaw);
        return at.x<room.x && std::abs(at.y)<room.y ? std::max(0.f,at.x-door) : 0.f;
    }
    bool floor(V2 p) const {
        if (depth(p)>0) return true;
        const V2 at=local(p);
        return at.x<=door && at.x>door-apron && std::abs(at.y)<.5f*opening.x+3.4f;
    }
    // The building with the way in from its street, for whatever grows or stands along it.
    bool keeps(V2 p,float margin=0) const {
        const V2 at=local(p);
        return at.x>door-20 && at.x<door+outline.x+margin && std::abs(at.y)<(at.x<door ? .5f*opening.x+1 : .5f*outline.y)+margin;
    }
    float kerb() const {return opening.x+(apron>0 ? 6.4f : 2.4f);} // Width of the way in where it meets the street.
    Lot lot() const;
    Footprint shutter() const; // The doorway, as a wall.
};
// Phosphor Garage Fill on its 256-unit grid: the corners of the roof, then rectangles from their upper left to their lower right corner.
inline constexpr std::array<V2,3> GarageRoof{{{24,98.67f},{128,29},{232,98.67f}}};
inline constexpr std::array<std::array<V2,2>,9> GarageWalls{{{{{24,98.67f},{232,128}}},
    {{{24,128},{64,152}}},{{{120,128},{136,152}}},{{{192,128},{232,152}}},{{{24,152},{232,168}}},
    {{{24,168},{64,192}}},{{{120,168},{136,192}}},{{{192,168},{232,192}}},{{{8,192},{248,208}}}}};
inline constexpr std::array<Garage,6> Garages{{
    {"Crown Garage",{{-917.2f,-504.5f,6},Pi,14},{24,24},58.5f},
    {"Kiln Garage",{{2483.5f,2225.2f,Shelf},.5f*Pi,452},{18,39},11},
    {"Northline Garage",{{1479.3f,-1582.9f,Shelf},Pi,244},{18,24},12},
    {"Highbank Garage",{{-1254,-1346.5f,107.93f},-.5f*Pi,258},{18,20},8,4.5f},
    {"Skyport Garage",{{210,3160.5f,Shelf},.5f*Pi,440},{18,22},9},
    {"Speedway Garage",{{3339.5f,3375,6},0,476},{18,24},10}
}};
// Keep the original garage and West Quay pad indices. The airfield models the hangar itself, the dock its boathouse.
inline constexpr int HangarPad=int(Garages.size())+1, DockPad=HangarPad+1;
inline constexpr auto GaragePads=[] {
    std::array<Garage,DockPad+1> pads{};
    std::copy(Garages.begin(),Garages.end(),pads.begin());
    pads[Garages.size()].name="West Quay Garage";
    pads[Garages.size()].pad={{-1160,1110,6},Pi,250};
    pads[HangarPad].name="Hangar 3";
    pads[HangarPad].pad={{1450,4093.5f-SkyportShift,Shelf},.5f*Pi,456};
    pads[DockPad].name="West Quay Dock";
    pads[DockPad].pad={{-820.5f,1976.9f,Shelf+.0085f},.0339f,248}; // On the dock's paving, where cars start away from the water. From the east end of Ferry Street the way goes on over the open quay.
    return pads;
}();
// The large pad where a plane or a boat starts and can end, drawn to the size of the one that uses it. X points the way out.
struct CraftPad {
    V3 p;
    float yaw;
    static V2 half(V2 size) {return {std::max(.5f*size.x+2.5f,6.f),std::max(.5f*size.y+2.f,4.5f)};} // Around a craft of this length and width.
    bool holds(V3 at,V2 size) const {
        const V2 q=rotate(at.xy()-p.xy(),-yaw),reach=half(size);
        return std::abs(at.z-p.z)<3 && std::abs(q.x)<reach.x && std::abs(q.y)<reach.y;
    }
};
// Both parks open east onto a street. GPS leads to the street, travel puts
// the driver on the approach, and the atlas marks the centre of the park.
// What stands inside is in NSPark.h.
struct StuntPark {
    std::string_view name;
    V2 center,half,entrance;
    int road;
    float foot=0; // Radius of the bend that leads from the floor up into the wall.
    float avenueHalf=0; // Half width of a street that runs through, under a deck.
    static constexpr float EntranceHalfWidth=13.f;
    static constexpr float Corner=40.f; // Radius of the four corners.
    static constexpr float Deck=6.6f; // Top of the deck over a street.
    static constexpr float NetWall=24.f,NetVault=26.f; // The wall stands straight up to here, then curves in to the roof.
    static constexpr float GateHeight=8.f;
    V2 marker() const {return center;}
    float inset(V2 local) const {
        const float edge=std::min(half.x-std::abs(local.x),half.y-std::abs(local.y));
        return avenueHalf>0 ? std::min(edge,std::abs(local.x)-avenueHalf) : edge;
    }
    bool bridges(V2 local) const {return std::abs(local.x)<avenueHalf && std::abs(local.y)<half.y;}
    // Metres in from the rounded edge, negative outside.
    float edge(V2 local,V2* inward=nullptr) const;
    // Metres in from the cage and the way back in, square to it. It rises from the floor in a bend, stands up straight, curves over
    // and lies flat above the park. The gate counts as open.
    float net(V3 local,V3& inward) const;
    bool bends(V3 local) const {return local.z>NetWall || edge(local.xy())<foot;} // On the cage and not on the floor.
    Frame shell(V3 local,V3 along) const; // The place on the cage next to this one. X is the way along, Z leads in.
    float sill(V2 local,float* grade=nullptr) const; // The floor that the bend starts from. It climbs along X to the deck.
    bool gate(V3 local) const {
        return local.x>half.x-foot && std::abs(local.y+center.y-entrance.y)<EntranceHalfWidth && local.z<GateHeight;
    }
    bool reserves(V2 point,float margin=0) const {
        const V2 d=point-center;
        return (std::abs(d.x)<=half.x+margin && std::abs(d.y)<=half.y+margin)
            || (d.x>=half.x-margin && point.x<=entrance.x+margin
                && std::abs(point.y-entrance.y)<=EntranceHalfWidth+margin);
    }
    Spawn start(const City& city) const;
    float ground(V2 local,V2* slope=nullptr,float z=1e6f) const {return rise(local,slope,z);}
    float rise(V2 local,V2* slope=nullptr,float z=1e6f) const; // Above the shelf, on the deck too. Below a height it finds the floor of a pipe under its mound.
};
inline constexpr std::array<StuntPark,2> StuntParks{{
    {"Breakwater Bowls",{0,1548},{276,112},{300,1542},252,17,14},
    {"Kiln Jump Yard",{2640,1690},{232,410},{2900,1661.5f},240,24}
}};
inline bool launchRoom(V2 point,float margin) {
    for (const Jump& jump:Jumps) if (jump.needs(point,margin)) return true;
    for (const StuntPark& park:StuntParks) if (park.reserves(point,margin)) return true;
    return false;
}
inline const StuntPark* stuntParkAt(V2 p) {
    for (const StuntPark& park:StuntParks) {
        const V2 d=p-park.center;
        if (park.inset(d)>=0) return &park;
    }
    return nullptr;
}
// The same for something at this height, which can be on the deck over the street.
inline const StuntPark* stuntParkAt(V3 p) {
    if (p.z>Shelf+StuntPark::Deck-1.6f)
        for (const StuntPark& park:StuntParks) if (park.bridges(p.xy()-park.center)) return &park;
    if (p.z>Shelf+1) // Up on the rim it still counts while the net stretches.
        for (const StuntPark& park:StuntParks) if (park.edge(p.xy()-park.center)>-3) return &park;
    return stuntParkAt(p.xy());
}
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
    // In a jump sprint the grid is on the run-up. The route across the gap
    // guides the map and progress only. Tire contact comes from the city.
    const Jump* jump=nullptr;
    float jumpLip=0,jumpLand=0,jumpEnd=0; // Course metres to lip, receiving road and end of merge.
    Route route; // One lap, start to stripe. roads[i] is the road under line[i], nodes are the junctions between them.
    std::vector<int> itinerary; // The roads in order. A negative one is driven from its B junction.
    std::vector<float> arc,width,bank,curvature,pace; // The bank follows the travel, as in Hit.
    std::vector<float> checkpoints; // Ordered distances. The last one is the finish.
    // In the air or on water each point of the line is a gate. Width and clearance are radii.
    std::vector<float> clearance;
    float pursuit=0; // A timed chase on this course, in seconds. Zero for a race.
    struct Turn {float s,angle,speed; int road;}; // Degrees. Right is positive.
    std::vector<Turn> turns;
    std::unordered_map<int,std::vector<Footprint>> barricades; // By map cell, like the fixtures. They close every way off the course.
    float length()const{return route.distance;}
    bool closed()const; // A race track of its own, wide and without street traffic.
    std::vector<std::array<bool,2>> shut; // By road and direction, forward second: every way ends at a barricade.
    bool leaves(int node,int road)const; // Whether this road leads away from the course there, behind a barricade.
    Hit at(float s)const; // Travel tangent, metres along the lap. Negative on the starting grid.
    float targetSpeed(float s)const;
};
struct City {
    std::vector<Course> courses;
    std::vector<Road> roads;
    std::vector<Junction> nodes;
    std::vector<Lot> lots;
    std::vector<Lot> civic; // Public places with a front on a street. They claim their land before the lots.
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
                station>490.202f && station<760.342f;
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

// The back of a walk keeps its height at a curb cut. Reach over the cut and both of its wings.
inline V3 Jump::walk(const City& city) const {
    const Road& street=city.roads[landing.road];
    const V3 rim=street.surface(112.35f,street.halfWidth);
    return {dot(rim.xy()-toe.xy(),direction)+street.halfWidth-street.edgeRadius(),5.1f,rim.z+Curb::top};
}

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
    if (this==&Jumps[0]) {
        if (s>=-492 && s<=0) {
            approach(s+492,22,123,112,.06f);
            hi=lerp(3.1f,7.f,sat((s+474)/80));
        } else if (s>=158 && s<=1001) {
            approach(1001-s,12,100,120,.06f);
            slope=-slope;
            hi=lerp(11.5f,3.1f,sat((s-858)/130));
        } else if (s>1001) {
            // Climb evenly across the quay, or the last step up to the walk throws a fast car.
            const V3 end=walk(city);
            if (s>end.x) return false;
            slope=(end.z-Shelf)/(end.x-1001);
            z=Shelf+slope*(s-1001);
            hi=lerp(3.1f,end.y,(s-1001)/(end.x-1001));
        } else return false;
        lo=-hi;
        return true;
    }
    if (this==&Jumps[1] && s>=94 && s<=570) {
        const Road& rise=city.roads[363];
        const float station=284.095f+(s-94)*1.0005186f;
        const V3 axis=rise.tangent(station);
        slope=axis.z/axis.x;
        z=rise.at(station).z;
        lo=lerp(-6.5f,6.725f,sat((s-400)/170));
        hi=7.2f;
        return true;
    }
    if (this==&Jumps[2] && s>=-490 && s<=0) {
        approach(s+485,55,65,130,(17.f-Shelf)/157.5f);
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
float flightSurface(const City& city,V2 point); // Terrain and open water, including the distant coastline.
float waterLevel(V2 p); // Of the lake at that point, or else of the bay.
float terrainAt(V2 p);
float districtRise(V2 p);
Zone zoneAt(V2 p);
void buildRoads(City& city);
void skyportRoads(City& city);
void speedwayRoads(City& city);
void skyportKerbs(City& city);
void garageKerbs(City& city);
void stuntParkKerbs(City& city);
void rivetKerb(City& city);
bool rivetHeight(const City& city,V3 p,float& z,V2* slope);
void surveyKerb(City& city);
bool surveyHeight(const City& city,V3 p,float& z,V2* slope);
void buildLots(City& city);
void buildYards(City& city);
void buildBlocks(City& city,const std::vector<std::vector<V2>>& outlines); // Inner lanes, houses and squares.
// The open land outside the closed blocks, filled last around everything that stands, drives or is looked at.
inline std::uint32_t siteSeed(V2 p) {
    return mixBits(std::uint32_t(std::lround(p.x*4))*73856093u^std::uint32_t(std::lround(p.y*4))*19349663u);
}
struct LandUse {
    Lot::Use use;
    std::uint8_t variant;
    V2 size;
    float height;
    int share; // Percent of its patches of land that take it.
    constexpr LandUse(Works works,V2 size,float height,int share) : LandUse(Lot::Use::Works,std::uint8_t(works),size,height,share) {}
    constexpr LandUse(Lot::Use use,std::uint8_t variant,V2 size,float height,int share)
        : use(use),variant(variant),size(size),height(height),share(share) {}
};
struct LandArea {V2 lo,hi; std::span<const LandUse> mix; float yaw=0,lane=7;}; // Large pieces first, with a lane between them.
struct OpenLand {
    City& city;
    class YardIndex& index;
    float reach;
    void keep(const Footprint& box) const; // Leave this ground to a lane or to something drawn elsewhere.
    bool place(Lot lot,float gap,const Road* entrance=nullptr) const; // Buildings join the lots, everything else the yards.
    bool site(const LandUse& use,V2 p,float yaw,float lane) const;
    void fill(const LandArea& area) const;
    // A street wall on the right of a..b, facing the line. Every third gap lets a car through to the back.
    void frontage(V2 a,V2 b,float setback) const;
    void connect(const Lot& site,Lot way) const; // Lays the way straight from the site to a street, where nothing stands between them.
};
void fillOpenLand(City& city);
void westsideLots(const OpenLand& land);
void eastsideLots(const OpenLand& land);
void outskirtsLots(const OpenLand& land); // The islands of the race track and the airport.
bool yardPaved(const City& city,V2 p); // Whether a site other than planting covers this point.
void viaductLots(const OpenLand& land); // What the raised roads leave free under and beside them.
void settle(const OpenLand& land,V2 lo,V2 hi); // Homes, courts and planting for a stretch of land, by district.
void siteTowers(const City& city,Cell& cell);
void indexFixtures(City& city);
float junctionSetback(const City& city,const Road& r,int node);
void buildCourses(City& city);
void buildBarricades(const City& city,Course& course);
void shutStreets(const City& city,Course& course);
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
void appendRouteSpan(Route& route, const Road& road, float begin, float end);
Route routeTo(const City& city, V3 from, float yaw, V3 to, float speed);
} // namespace night

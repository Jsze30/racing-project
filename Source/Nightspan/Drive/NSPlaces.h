#pragma once
#include "NSMesh.h"

// The parts that open places are furnished with, for every file that builds one.
namespace night::places {

inline constexpr float Lane=6.4f; // Two of these cross every place and stay free of solids.
inline constexpr float Ring=9.4f; // From 30 m on they widen to this radius around a tall thing in the middle.

inline constexpr Mat frameMetal{0x26363e,.39f,.58f,0,Surface::Metal};
inline constexpr Mat brushed{0xa1adae,.32f,.71f,0,Surface::Metal};
inline constexpr Mat stone{0xb7afa0,.64f,0,.02f,Surface::Concrete};
inline constexpr Mat basalt{0x48545a,.47f,0,0,Surface::Concrete};
inline constexpr Mat soil{0x5e4c39,.94f,0,0,Surface::Rock};
inline constexpr Mat turf{0x40582f,.86f,0,0,Surface::Rock};
inline constexpr Mat sand{0x9c8a62,.9f,0,0,Surface::Concrete};
inline constexpr Mat bark{0x62564b,.82f};
inline constexpr Mat dark{0x14191d,.72f};
inline constexpr Mat white{0xdcdfdc,.5f,.05f,.05f};
inline constexpr Mat netting{0x7d8b94,1,0,.09f,Surface::Shade};
inline constexpr Mat water{0x1f6f86,.10f,.27f,.34f,Surface::Water};
inline constexpr Mat paint{0xd9d9c9,.51f,0,.05f,Surface::Marking};
inline constexpr Mat yellow{0xe9b248,.54f,0,.05f,Surface::Marking};
inline constexpr Mat crane{0xe8a21f,.45f,.3f,.06f};

struct Look {RGB paving,paint,glow,leaf;};
Look lookOf(Zone zone);

// A rectangle on the land with its own axes. Corners are turned so that the
// lanes always pass their -X and -Y sides.
struct Plot {
    Geo g;
    const City& city;
    V2 h; // Half size.
    int detail;
    std::vector<Lamp>& lamps; // Only for baking. Their power is a brightness, not lumens.
    float ceiling=1e9f; // Under a viaduct nothing stands taller than this, and no tree grows.
    bool covered() const {return ceiling<1e9f;}
    bool draws() const {return !g.mesh.fixturesOnly();}
    bool near() const {return draws() && !detail;}
    V3 on(V2 p,float up=0) const {
        return {p,city.landHeight(g.frame.point({p,0}).xy())-g.frame.origin.z+up};
    }
    Geo at(V2 p,float yaw=0) const {return g.local(on(p),yaw);}
    Geo tilted(V2 p,float yaw=0) const {return onGrade(g,city,p,yaw);}
    void lay(V2 p,V2 size,Mat m,float lift=.009f,float repeat=2) const {groundPatch(g,city,p,size,m,repeat,lift);}
    void lamp(V2 p,float high,float reach,float power) const {
        if (draws()) lamps.push_back({g.frame.point(on(p,high)),0xffffff,reach,power});
    }
    void glow(V2 p,float radius,RGB color,float power,float high=2.8f) const {
        lamp(p,high,radius*1.4f,power*2.2f);
        if (draws() && detail<2) lightPool(tilted(p),radius,color,power,detail ? 6 : 14);
    }
    Plot turned() const {return {g.local({},Pi*.5f),city,{h.y,h.x},detail,lamps,ceiling};}
    Plot part(V2 center,V2 half) const {return {g.local({center,0}),city,half,detail,lamps,ceiling};}
    float cut() const { // How far the ring reaches into a corner along the lanes.
        return std::min(h.x,h.y)>=15 ? std::sqrt(Ring*Ring-Lane*Lane*.25f)-Lane*.5f : 0;
    }
    Plot corner(int i) const {
        const V2 w=(h-V2{Lane,Lane}*.5f)*.5f;
        const V2 p{(i==0 || i==3 ? 1.f : -1.f)*(Lane*.5f+w.x),(i<2 ? 1.f : -1.f)*(Lane*.5f+w.y)};
        return {g.local({p,0},float(i)*Pi*.5f),city,i%2 ? V2{w.y,w.x} : w,detail,lamps,ceiling};
    }
};

enum class Kind : std::uint8_t {
    Garden,Sports,Market,Basins,Terrace,Containers,Scrap,Playground,Allotments,
    Workshops,Skate,Buses,Sorting,Shade,Path, // Only under a viaduct.
    Camp,Karts,Chargers,Motel,Hoarding,Front,Airside,Firehouse,Taxis, // Only on the northern islands.
    Fuel,School,Clinic,Rising,Chapel,Hall,Coaches,Football // Civic places along the streets, by hand in NSCivic.cpp.
};

// A box without its underside, for shapes that stand on the ground.
void block(Geo g,V3 foot,V3 size,Mat m);
void line(const Plot& p,V2 a,V2 b,float width,Mat m,float lift=.013f);
void outline(const Plot& p,V2 c,V2 h,float width,Mat m,float lift=.013f);
// A flat ribbon along a circle, or a whole disc when it reaches the center.
void arc(const Plot& p,V2 c,float inner,float outer,float from,float to,int steps,Mat m,float lift=.014f);
void kerb(const Plot& p,V2 a,V2 b,Mat m=stone,float rise=.09f);
void kerbs(const Plot& p,V2 c,V2 h,Mat m=stone,float rise=.09f);
// Fill a corner up to the ring, with a kerb all the way round.
void field(const Plot& c,float cut,Mat m,Mat edge=stone);
// A park tree. Only the trunk is solid.
void tree(Geo g,float height,RGB leaf,bool flowers,Rng rng,int detail);
void hedge(const Plot& p,V2 a,V2 b,RGB leaf,float height=.92f);
// A post with a glowing head. It falls like a bench does, in one piece.
void globe(const Plot& p,V2 at,RGB color,float height=3.3f);
void crates(Geo g,Mat wood,int high,int detail);
// A table with stools, and a parasol when it has a color.
void tableSet(Geo g,Mat top,RGB cloth,RGB glow,int detail);
// Bulbs or paper lanterns on a sagging wire.
void lights(Geo g,V3 a,V3 b,float sag,int count,bool lanterns,RGB color,int detail);
void post(Geo g,float height,Mat m,int detail,float radius=.09f);
// Floodlight heads on a mast, +X towards the field.
void floodlight(Geo g,float height,int detail);
void fountain(Geo g,const Look& k,int detail);
void sails(Geo g,const Look& k,Rng rng,int detail);
void centerpiece(const Plot& p,Zone zone,const Look& k,Rng rng);
// Paving, the light lines beside the lanes and the posts at their ends.
void ground(const Plot& p,const Look& k,Mat paving,bool lanes);
void garden(const Plot& p,Zone zone,const Look& k,Rng rng);
void fence(const Plot& p,V2 a,V2 b,float height,Mat rail);
void hoop(Geo g,RGB glow,int detail); // Behind the end line, +X into the court.
void goal(Geo g,float width,int detail); // On the goal line, +X into the pitch.
void stand(Geo g,float length,RGB cloth,RGB glow,int detail); // Rows look towards +X.
void scoreboard(Geo g,RGB glow,Rng rng,int detail); // Read from +X.
void sports(const Plot& whole,Zone zone,const Look& k,Rng rng);
// A cloth roof on four posts over a table of goods. Front at +X.
void stall(Geo g,RGB cloth,RGB glow,Rng rng,int detail);
void gate(const Plot& p,V2 at,float yaw,const Look& k,std::string_view name); // Crosses the lane along local Y.
void market(const Plot& p,const Lot& lot,const Look& k,Rng rng);
void bar(Geo g,const Look& k,std::string_view name,int room,int detail); // Counter towards +X.
// A cloth stretched between three masts.
void shadeSail(const Plot& p,std::array<V2,3> foot,std::array<float,3> height,RGB cloth,RGB glow);
void terrace(const Plot& p,Zone zone,const Look& k,Rng rng);
void climbingTower(Geo g,RGB a,RGB b,RGB glow,int detail); // The slide comes down along +X.
void swings(Geo g,RGB a,RGB glow,int detail); // The beam runs along Y.
void ropePyramid(Geo g,RGB rope,RGB glow,int detail,float reach=3.1f);
void springer(Geo g,RGB color,int detail);
void playground(const Plot& p,const Look& k,Rng rng);
void greenhouse(Geo g,Rng rng,int detail); // The door looks towards +X.
void shed(Geo g,RGB color,RGB glow,int detail); // The door looks towards +X.
void allotments(const Plot& p,const Look& k,Rng rng);
// A quarter pipe that rises towards +X from the origin, with a platform behind its edge.
void quarterPipe(Geo g,float width,float height,unsigned seed,int detail);
void skatePark(const Plot& p,const Look& k,Rng rng);
// Buses rest on both sides of a lane, as their drivers left them.
void busYard(const Plot& p,const Look& k,Rng rng);
void heap(Geo g,float radius,float height,Rng rng,int detail);
void footpath(const Plot& p,const Look& k);
// Ferns, stones and a lit path where it is too dark for lawn.
void shadeGarden(const Plot& whole,const Look& k,Rng rng);
void canopy(const Plot& p,float x0,float x1,float head,float s,const Look& k); // Bays open towards y*s<0.
void carPark(const Plot& whole,Zone zone,const Look& k,Rng rng);
// Two campaigns side by side on a steel frame, for the traffic of both ways. Read from +X and -X.
void billboard(Geo g,Rng ads,int detail);
// A name on two posts, high enough to find from the street. Read from +X and -X.
void roadSign(Geo g,std::string_view name,std::string_view below,RGB color,float height,int detail);
void flag(Geo g,float height,RGB color,int detail);
void tent(Geo g,RGB color,float glow,int detail); // The door looks towards +X.
void foldingChair(Geo g,RGB color); // Faces +X.
// Rows of charging points under one flat roof, with a shop behind them. The street is at +X.
void chargingStation(const Plot& p,const Look& k,Rng rng);
// Four red doors under a hose tower, with two engines on the apron. The street is at +X.
void firehouse(const Plot& p,Zone zone,const Look& k,Rng rng);
// The civic places. The street is at +X.
std::vector<Lot> civicSites();
std::vector<Lot> cornerSquares(); // They replace small yards once everything else has its place.
Lot civicLot(Kind kind,V2 p,V2 size,float yaw);
bool fits(const City& city,Lot& lot); // Whether streets, water, slopes and the kept views leave room. Seats it on the ground.
void kerbs(City& city); // Lowers the kerb where cars drive in.
float turnOf(const Lot& lot); // Which way round a civic place is built, 1 or -1.
std::vector<V2> mouths(Kind kind,V2 h,float mirror); // Where cars drive in, along Y, and how wide.
bool atMouth(const City& city,V2 p,float margin); // Whether p lies between a civic place and its street, where cars drive in.
std::string upper(Zone zone); // The name of the district for a sign.
// Rows of windows on a wall that looks towards +X, with rooms behind them.
void windows(Geo f,float width,float sill,float storey,int floors,V2 pane,float pitch,const std::array<int,4>& rooms,Mat frame,unsigned seed,int detail);
void fuelStation(const Plot& p,Zone zone,const Look& k,float mirror,Rng rng);
void school(const Plot& p,Zone zone,const Look& k,float mirror,Rng rng);
void clinic(const Plot& p,Zone zone,const Look& k,float mirror,Rng rng);
void buildingSite(const Plot& p,Zone zone,const Look& k,float mirror,Rng rng);
void chapel(const Plot& p,Zone zone,const Look& k,float mirror,Rng rng);
void marketHall(const Plot& p,Zone zone,const Look& k,float mirror,Rng rng);
void busStation(const Plot& p,Zone zone,const Look& k,float mirror,Rng rng);
void footballGround(const Plot& p,Zone zone,const Look& k,float mirror,Rng rng);
// Everything a place added from `first` on, but for the paving, the lights and the glass, takes the light of its lamps.
void bake(Mesh& mesh,std::size_t first,const City& city,const std::vector<Lamp>& lamps);

} // namespace night::places

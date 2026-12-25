#pragma once
#include "NSVehicle.h"
#include <span>

namespace night {

// Surface ordinals also select landscape and sign textures in the two render paths.
enum class Surface : std::uint8_t {
    Plain, Asphalt, Concrete, FacadeA, FacadeB, Metal, Marking,
    Glass, Water, Letters, Paint, Rubber, Spill, Sky, Display, Shade, Interior, Foliage, Rock, Count
};
using RGB=std::uint32_t;
struct Mat {
    RGB color=0xffffff;
    float rough=0.6f, metal=0.f, glow=0.f;
    Surface surface=Surface::Plain;
    std::uint8_t shelter=0; // 255 keeps pavement dry even in heavy rain.
    constexpr Mat()=default;
    constexpr Mat(RGB c,float r=.6f,float m=0,float e=0,Surface s=Surface::Plain)
        :color(c),rough(r),metal(m),glow(e),surface(s){}
};
constexpr Mat lit(RGB color,float power=3){return Mat{color,.35f,.05f,power};}
constexpr Mat steel(RGB color=0x657181,float rough=.33f){return Mat{color,rough,.77f};}
constexpr Mat glass(RGB color=0x193042,float metal=.52f){return Mat{color,.12f,metal,0,Surface::Glass};}
constexpr Mat lacquer(RGB color){return Mat{color,.19f,.58f,0,Surface::Paint};}
constexpr Mat rubber(RGB color=0x191c21){return Mat{color,.78f,0,0,Surface::Rubber};}
RGB tint(RGB color,float amount);
RGB mixColor(RGB a,RGB b,float t);

struct Vertex {V3 p,n; V2 uv; Mat mat;};
struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
    // Set only during the one-time walk through the street placement rules.
    Cell* layout=nullptr;
    std::span<const Breakage> broken{}; // Per-cell exclusions during tile construction only.
    bool loose=false; // Draw the broken fixtures alone, leaving out everything around them.
    bool fixturesOnly() const{return layout || loose;}
    bool empty() const{return indices.empty();}
    std::size_t bytes() const{return vertices.size()*sizeof(Vertex)+indices.size()*sizeof(std::uint32_t);}
    void append(const Mesh& src);
    void append(const Mesh& src,const Frame& frame);
};

// Builder transforms positions and normals using its local basis. Boxes take full extents.
// Give quad corners in perimeter order, with cross(b-a,c-a) toward the visible side.
// The material repeats once in the supplied UV rectangle. Normals use the same winding.
struct Geo {
    Mesh& mesh;
    Frame frame{};
    Geo local(Frame f) const{return {mesh,frame.compose(f)};}
    Geo local(V3 origin,float yaw=0,float pitch=0,float roll=0) const{return local(pose(origin,yaw,pitch,roll));}
    bool fixture(V2 size, float height, V3 base={}, Fixture kind=Fixture::Solid, int variant=0) const;
    void roof(V3 center,V3 size) const; // Tells the camera about a canopy. Draws nothing.
    std::uint32_t vertex(V3 p,V3 n,V2 uv,Mat m);
    void face(std::uint32_t a,std::uint32_t b,std::uint32_t c);
    void tri(V3 a,V3 b,V3 c,Mat m);
    void quad(V3 a,V3 b,V3 c,V3 d,Mat m,V2 repeat={1,1},V2 offset={});
    void panel(V3 a,V3 b,V3 c,V3 d,Mat m,V2 uvA,V2 uvB,V2 uvC,V2 uvD);
    void box(V3 center,V3 size,Mat m,float yaw=0);
    void beam(V3 a,V3 b,float width,float height,Mat m);
    void tube(V3 a,V3 b,float radius,Mat m,int sides=10,bool caps=true);
    void cone(V3 a,V3 b,float r0,float r1,Mat m,int sides=12,bool caps=true);
    void ellipsoid(V3 center,V3 radii,Mat m,int sides=16,int rings=8);
    void torus(V3 center,V3 axis,float major,float minor,Mat m,int sides=32,int rings=8);
    // Text centered at center, along normalized horizontal read direction and up axis.
    // Character ink lives in a 16x8 grid of 64x96 px cells in ASCII order (UV origin top left).
    void text(V3 center,V3 read,V3 up,std::string_view value,float height,Mat m,float aspect=.58f);
    // Local read direction runs from the viewer's left to right. Face normal = cross(Up,read).
    // Campaigns in order: Saltglass, Wakebell, Helix, Three Ladles, Rimehook, Vesper, Fathomfold, Kite.
    void poster(V3 center,V3 read,int campaign,float width,float height,float power=5.f);
    // Half extents in the plane of a branch. Atlas quadrants 0/1 are green, 2 blossom, 3 fir.
    void bough(V3 center, V3 across, V3 rise, int image, RGB tone);
    void leafCluster(V3 center, V3 radius, float wind, RGB tintColor, Rng rng, int detail, bool flowering=false);
    // Office, housing, retail and civic room backdrops, four variants per row.
    void interior(V3 center,V3 read,int room,float width,float height,float power=3.f,bool plaza=false);
};
inline void solidBox(Geo g,V3 center,V3 size,Mat finish) {
    if (!g.fixture(size.xy(),size.z,center-Up*(size.z*.5f))) g.box(center,size,finish);
}
struct Lamp {
    V3 p{};
    RGB color=0xffffff;
    float radius=10,power=1200; // m and lumens
    V3 direction{0,0,-1};
    float cone=0; // Outer half angle in degrees, zero for point light.
    float mastHeight=0; // Height above the lane for road lighting, zero for other lights.
    float specular=1;
};
struct Tile {
    Mesh mesh;
    std::vector<Lamp> lights;
};
// Detail 0 is close, 1 is mid-distance, 2 is silhouette. All geometry here is world-space.
Tile buildTile(const City& city,const Cell& cell,int detail,std::span<const Breakage> broken={});
void brokenHydrant(Geo g,const Breakage& hit,int detail);
void brokenLamp(Geo g,const Breakage& hit,int detail);
void brokenStopSign(Geo g,const Breakage& hit,int detail);
void brokenStreetProp(Geo g,const City& city,const Breakage& hit,int detail);
void serviceCabinet(Geo g,Zone zone,bool refit);
void loadingRail(Geo g,bool freight);
void roadGeometry(Tile& out,const City& city,const Cell& cell,int detail);
bool acceptsDriveway(const City& city,const Road& road,float s,float side,float width);
void structureGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void spanGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void streetFurniture(Tile& out,const City& city,const Cell& cell,int detail);
void terrainGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void buildingGeometry(Tile& out,const City& city,const Lot& lot,int detail);
// Local planar coordinates, fitted to the same triangles used for wheel contact.
void groundPatch(Geo g,const City& city,V2 center,V2 size,Mat finish,float repeat=3.f,float lift=.006f);
void reserveWalks(const City& city,std::vector<Footprint>& out);
void reserveForecourts(const City& city,std::vector<Footprint>& out);
void reserveCrossings(const City& city,std::vector<Footprint>& out);
void yardGeometry(Tile& out,const City& city,const Lot& lot,int detail);
void loadingGeometry(Tile& out,const City& city,const Lot& lot,int detail);
void parkingGeometry(Tile& out,const City& city,const Lot& lot,int detail);
void parkedCar(Geo g,const City& city,const TrafficCar& car,int detail,bool coOp=false); // Solid, tires on the paving or deck below.
void courtGeometry(Tile& out,const City& city,const Lot& lot,int detail);
void alleyGeometry(Tile& out,const City& city,const Lot& lot,int detail);
void shopGeometry(Tile& out,const City& city,const Lot& lot,int detail);
void landmarkGeometry(Tile& out,const Lot& lot,int detail);
void campaignGeometry(Tile& out,const Lot& lot,int detail);
void quayGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void ridgeWalkGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void launchGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void transferGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void riseGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void ferryJumpGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void slipGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void freightGeometry(Tile& out,const City& city,const Cell& cell,int detail);
// Returns the number of forecourt fixtures at the start of this placement pass.
std::size_t streetProps(Tile& out,const City& city,const Cell& cell,int detail);
Mat airfieldTurf(V2 p); // Ground color of the Skyport's grass.
float patchy(V2 p,float scale); // Smooth value noise in 0..1, for weathering.
constexpr float TurfGrain=1/2.f; // Texture repeats per metre. A cell holds a whole number.
void airfieldGeometry(Tile& out,const City& city,const Cell& cell,int detail);
// The Skyport. Fixtures added while mesh.layout is set become its solids.
void speedwayGeometry(Tile& out,const Cell& cell,int detail);
void skyportBuildings(Tile& out,const City& city,const Cell& cell,int detail);
void airsideGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void traveller(Geo g,unsigned seed,bool outline,bool luggage=false); // A standing figure, plain for behind glass and far walks.
void apronPiece(Geo g,Fixture kind,int variant,int detail);
void parkedAircraft(Tile& out,const City& city,const Cell& cell,int detail);
void garageGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void arenaGeometry(Tile& out,const City& city,const Cell& cell,int detail); // What rises around the Speedway.
void skylineGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void elevatedTransit(Tile& out,const City& city,const Cell& cell,int detail);
void signalGeometry(Mesh& out,const City& city,V3 focus,double time);
void cityMotion(Mesh& out,const City& city,V3 focus,double time,int detail);
void arenaMotion(Mesh& out,V3 observer,double time,int detail,float daylight);
void landmarkMotion(Mesh& out,const City& city,V3 observer,double time,int detail);
void crossingMotion(Mesh& out,const City& city,V3 observer,double time,int detail);
void streetLife(Mesh& out,const City& city,V3 focus,double time,int detail);
void roadMist(Mesh& out,const City& city,const Vehicle& player,double time,int detail,float wet=1.f,const Frame* eye=nullptr,
              float daylight=0.f);
void rainfall(Mesh& out,const City& city,const Vehicle& player,const Frame& eye,double time,int detail,
              float rain,float daylight);

// Vehicle-local +X forward, +Y right. Wheel center X = +/- wheelbase/2 at rest.
// Body geometry is built once per model. Glass may be omitted for an open cockpit view.
void gannet(Geo g,const Spec& s,Mesh* hood=nullptr);
void gannetLamps(Geo g,Mat brake,bool reversing);
void monarch(Geo g,const Spec& s,Mesh* hood=nullptr);
void monarchLamps(Geo g,Mat brake,bool reversing);
void relay(Geo g,const Spec& s,Mesh* hood=nullptr);
void relayLamps(Geo g,Mat brake,bool reversing);
void peregrine(Geo g,const Spec& s,Mesh* hood=nullptr);
void peregrineLamps(Geo g,Mat brake,bool reversing);
void caldera(Geo g,const Spec& s,Mesh* hood=nullptr);
void calderaLamps(Geo g,Mat brake,bool reversing);
void meridian(Geo g,const Spec& s,Mesh* hood=nullptr);
void meridianLamps(Geo g,Mat brake,bool reversing);
void tern(Geo g,const Spec& s,Mesh* hood=nullptr);
void ternLamps(Geo g,Mat brake,bool reversing);
void parallax(Geo g,const Spec& s,Mesh* hood=nullptr);
void parallaxLamps(Geo g,Mat brake,bool reversing);
void marlin(Geo g,const Spec& s);
void marlinLamps(Geo g,Mat brake,bool reversing);
void marlinSuspension(Geo g,const Vehicle& v);
void aster(Geo g,const Spec& s);
void asterLamps(Geo g,Mat brake,bool reversing);
void asterSuspension(Geo g,const Vehicle& v);
void brontide(Geo g,const Spec& s);
void brontideLamps(Geo g,Mat brake,bool reversing);
void brontideSuspension(Geo g,const Vehicle& v);
void stingray(Geo g,const Spec& s,Mesh* hood=nullptr);
void stingrayLamps(Geo g,Mat brake,bool reversing);
void goldWing(Geo g,const Spec& s);
void goldWingLamps(Geo g,Mat brake,bool reversing);
void goldWingSuspension(Geo g,const Vehicle& v);
void kestrel(Geo g,const Spec& s,Mesh* hood=nullptr);
void alba(Geo g,const Spec& s,Mesh* hood=nullptr);
void vesper(Geo g,const Spec& s,Mesh* hood=nullptr);
void halcyon(Geo g,const Spec& s,Mesh* hood=nullptr);
void kite(Geo g,const Spec& s);
void kiteSuspension(Geo g,const Vehicle& v); // Kite fork, chain and swingarm in body coordinates.
void wraith(Geo g,const Spec& s);
void wraithSuspension(Geo g,const Vehicle& v);
void p1(Geo g,const Spec& s,Mesh* hood=nullptr);
void deform(Mesh& mesh,const Vehicle& car,bool worldSpace=false);
void deform(Mesh& mesh,const Spec& s,const Damage& damage,const Frame* world=nullptr);
void missionS(Geo g,const Spec& s,Mesh* hood=nullptr);
void svj(Geo g,const Spec& s,Mesh* hood=nullptr);
void cabin(Geo g,const Spec& s);
void liveCabin(Geo g,const Vehicle& v,bool cockpit);
// Wheel, left glove and sleeve, right glove and sleeve. Bikes share the bar pose.
constexpr std::size_t CabinControlCount=5;
std::array<Mesh,CabinControlCount> cabinControls(Model model,int finish);
std::array<Frame,CabinControlCount> cabinControlFrames(const Vehicle& v);
void rider(Geo g,const Spec& s);
// Centered at origin, axle is +Y. Split off the stationary rim when requested.
void wheel(Geo g,const Spec& s,bool front,bool left,bool failed=false,
           Mesh* fixed=nullptr,std::pair<V2,Mat>* optic=nullptr);
void rimAfterglow(Mesh& out,const Vehicle& car,const Frame& eye,V2 optic,Mat ribbon);
void fixedTrim(Geo g,Model model);
void exhaust(Geo body,const Vehicle& v,double time);
void movingParts(Geo g,const Vehicle& v,double time); // In body frame.
// In body frame, without the lit lamps. Detail 0 leaves out the wheels, 1 is the same car with them, 2 and 3 are plainer.
void trafficBody(Mesh& shell,Mesh& lid,const TrafficCar& car,int detail);
void trafficLamps(Mesh& out,const TrafficCar& car,double time,float spread); // In body frame. Spread runs from 0 near to 1 far away.
void trafficShell(Geo g,int style,RGB color,int detail,Mesh* hood=nullptr); // Includes fixed wheels at distance.
const Mesh& trafficWheel(int style,bool failed=false);
void trafficWreck(Geo g,const TrafficCar& car,const Frame& body,const Frame& eye,double time,int detail);
std::array<Frame,4> trafficWheelFrames(const TrafficCar& car,const Frame& body);
float trafficSignal(const TrafficCar& car,double time);
void trafficOptics(Geo g,const TrafficCar& car,double time);
void trafficSpray(Mesh& out,const City& city,const TrafficCar& car,const Frame& frame,V3 eye,float fade,float wet=1.f);
void trafficLights(std::vector<Lamp>& lamps,const TrafficCar& car,const Frame& frame,float fade,bool paired);

struct FleetMesh {
    Mesh body,cockpit;
    std::array<Mesh,4> wheels;
    std::array<Mesh,4> rings;
    std::pair<V2,Mat> rearOptic{}; // Ribbon radius, distance from center plane and finish.
};
constexpr int FinishCount=7;
RGB paintColor(Model model,int finish);
// If supplied, return the lifted front lid separately and expose its bay.
FleetMesh vehicleMesh(Model model,int finish=0,Mesh* hood=nullptr);
Frame wheelCarrier(const Vehicle& vehicle,int wheelIndex);
Frame wheelFrame(const Vehicle& vehicle,int wheelIndex);
// Returns the number of street cars to draw this frame. The renderer keeps parts for each,
// and only their shade, smoke, spray and light are added here.
std::size_t movingScene(Tile& out,Mesh& hardware,const City& city,const Vehicle& player,const Traffic& traffic,
                        double time,bool cockpit,int detail,int finish,const Frame& eye,
                        std::span<std::pair<const TrafficCar*,Frame>> cars,float wet=1.f,float daylight=0.f);
Mesh raceMesh(const Mesh& mesh,float spacing);
Mesh rivalParts(Model model,int finish);
const Mesh& rivalBrakes(Model model); // Lit lenses, in body frame.
} // namespace night

#pragma once
#include "NSPeople.h"
#include <functional>
#include <span>

namespace night {

struct Sea;

// Surface ordinals also select landscape and sign textures in the two render paths.
enum class Surface : std::uint8_t {
    Plain, Asphalt, Concrete, FacadeA, FacadeB, Metal, Marking,
    Glass, Water, Letters, Paint, Rubber, Spill, Sky, Display, Shade, Interior, Foliage, Rock,
    Pane, // Glass one can look through, from the outside only. Shelter says how much it darkens what is behind.
    Wall, // A photographed wall. Shelter names its Cover.
    Count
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
constexpr Mat clear(std::uint8_t dark) {
    Mat m{0x0c1412,.05f,0,0,Surface::Pane};
    m.shelter=dark;
    return m;
}
// White and yellow are solid enamel, dark colors carry the most metal flake.
constexpr Mat lacquer(RGB color){
    const float light=(.21f*float(color>>16)+.72f*float(color>>8&255)+.07f*float(color&255))/255;
    return Mat{color,.19f,.89f-.87f*light,0,Surface::Paint};
}
// What a lamp paints on the ground or a wall. Full roughness tells the material that it goes out by day, like the lamps.
constexpr Mat glow(RGB color,float power){return Mat{color,1,0,power,Surface::Spill};}
constexpr Mat rubber(RGB color=0x191c21){return Mat{color,.78f,0,0,Surface::Rubber};}
constexpr Mat tape{0xd5e4d7,.29f,.28f,.48f}; // Reflects the lamps, on clothes.
// Smoke, flames and white water. Body says how much is there, from 1 in the thick of it to 0 at the rim, and tear is
// the share that noise bites off. A negative tear is for what lies flat on a surface. Without one it would melt into it.
// The whole part of tear is how many repeats the noise runs along V in four seconds.
constexpr Mat torn(RGB color,float light,float opacity,float body,float tear) {
    Mat m{color,body,tear,light,Surface::Shade};
    m.shelter=std::uint8_t(255*sat(opacity));
    return m;
}
// What houses are clad with and forecourts are paved with, one layer each in the texture of the walls.
enum class Cover : std::uint8_t {OldBrick, Brick, PaintedBrick, Block, Stone, Tile, Plaster, Cast, Sheet, Setts, Flags, Slabs, Pavers, Count};
struct CoverLook {float size; RGB color;}; // Meters to one picture, and the mean color of what was photographed.
inline constexpr CoverLook CoverLooks[]={{2.4f,0x89715b},{1.2f,0xa17b64},{1.2f,0xddd7d4},{1.8f,0x868686},{3.6f,0xd3cbc3},
                                         {1.8f,0xd2dee1},{3.f,0xbebfbb},{4.8f,0x908c86},{2.4f,0x9a9b9e},
                                         {1.6f,0x9a9c99},{3.5f,0xa19c8e},{2.f,0x80817b},{3.5f,0x797a7d}};
static_assert(std::size(CoverLooks)==std::size_t(Cover::Count));
constexpr Mat faced(Cover cover,RGB color,float rough=.86f,float metal=0) {
    Mat m{color,rough,metal,0,Surface::Wall};
    m.shelter=std::uint8_t(cover);
    return m;
}
// A finish whose picture lies over the world and not between the corners of each box.
constexpr std::uint8_t Laid=16;
constexpr Mat laid(Cover cover,RGB color,float rough,float glow=0) {
    Mat m=faced(cover,color,rough);
    m.glow=glow;
    m.shelter|=Laid;
    return m;
}
// Concrete that lies on the ground tells in its metal what it is: 0 to -1 is the silt of a gutter, -2 the slabs of a
// sidewalk, whose corners count them in UV, and from -3 on every whole number is the paving of a forecourt. Its
// fraction is the dirt that gathers along a wall. Behind the last paving come the boards of a wooden deck, whose UV runs
// 4 m to one along the way one drives and to the right from its middle, then the aprons of an airport with their oil and
// its runways with their rubber in the fraction, and last the yards of the port.
constexpr float Walkway=-2;
constexpr Mat paved(Cover cover,RGB color,float rough) {return {color,rough,-3.f-float(cover),0,Surface::Concrete};}
constexpr Mat planked(RGB color) {return {color,.78f,-3.f-float(Cover::Count),0,Surface::Concrete};}
// From -20 on it is a flat roof, whose corners count along the walls of the house, see Roof.ush.
enum class Roofing : std::uint8_t {Felt, Gravel, Membrane};
constexpr Mat roofing(Roofing kind,RGB color) {
    return {color,kind==Roofing::Gravel ? .94f : kind==Roofing::Felt ? .84f : .7f,-20.f-float(kind),0,Surface::Concrete};
}
Mat forecourt(V2 p,bool raised=false); // What covers the open land around a point.
// How many meters one picture of a finish spans. Four rows of metal sheets make 60 cm each.
constexpr float sheetSize(const Mat& finish) {
    return finish.surface==Surface::Wall ? CoverLooks[finish.shelter%Laid].size : finish.surface==Surface::Metal ? 2.4f : 3.f;
}
// The light around the driver is known on a grid of this many points across and up, this many meters apart.
inline constexpr int LightAcross=128,LightUp=32;
inline constexpr float LightStep=4;
// The engine dims whatever an opaque surface sends out by this share of what the material and the picture say is hidden.
// The materials make up for their own part, so that only what nearly touches in the picture shades the light from the street.
inline constexpr float HiddenShare=.8f;
inline constexpr float TailGlow=.25f; // The most light of the tail lamps that the bodywork around them can store, as a share of their own.
RGB tint(RGB color,float amount);
RGB mixColor(RGB a,RGB b,float t);

struct Vertex {V3 p,n; V2 uv; Mat mat;};
struct Closeup;
// Each square sheet holds four posters across and two down, numbered within the sheet.
inline constexpr int CampaignSheetColumns=4,CampaignSheetRows=2;
inline constexpr int CampaignCount=CampaignSheetColumns*CampaignSheetRows*8;
constexpr int campaignAt(unsigned seed,int slot) {
    // An odd stride visits every campaign once, even for slots left of the origin.
    static_assert((CampaignCount&(CampaignCount-1))==0);
    return int((seed+unsigned(slot)*((seed>>8)|1u))%CampaignCount);
}
// Local (0,0) is the top left of the poster, just inside the printed edges.
constexpr V2 campaignUV(int ad,V2 local) {
    const int sheet=ad/8;
    const int column=(sheet%CampaignSheetColumns)*4+ad%4;
    const int row=(sheet/CampaignSheetColumns)*2+(ad%8)/4;
    // The first sheet has lettering close to the edges.
    const V2 inset=sheet==0 ? V2{.010f,.008f} : V2{.025f,.027f};
    return {(float(column)+lerp(inset.x,1-inset.x,local.x))/(4*CampaignSheetColumns),
            (float(row)+lerp(inset.y,1-inset.y,local.y))/(2*CampaignSheetRows)};
}
// The foliage sheet holds four pictures in a row. The first name starts four sprays, the tufts stand alone and the others are pairs.
namespace Picture {
inline constexpr int Spray=0, Bloom=4, Limb=6, Shrub=8, Tuft=10, Weeds=11, Crown=12, Spruce=14;
}
struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
    // Set only during the one-time walk through the street placement rules.
    Cell* layout=nullptr;
    std::span<const Breakage> broken{}; // Per-cell exclusions during tile construction only.
    bool loose=false; // Draw the broken fixtures alone, leaving out everything around them.
    std::vector<Closeup>* closeups=nullptr; // Set while a tile is built.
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
    // First sheet: Saltglass, Wakebell, Helix, Three Ladles, Rimehook, Vesper, Fathomfold, Kite.
    void poster(V3 center,V3 read,int campaign,float width,float height,float power=5.f);
    // Half extents in the plane of a branch. It grows from the middle of its lower edge, see Picture.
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
// Big vehicles that stand together. The scene shows all their parts only next to the camera.
struct Closeup {
    static constexpr std::size_t Most=15; // In one tile.
    V3 at;
    Mesh plain,full;
};
struct Tile {
    Mesh mesh;
    std::vector<Closeup> closeups;
    std::vector<Lamp> lights;
};
// Detail 0 is close, 1 is mid-distance, 2 is silhouette. All geometry here is world-space.
Tile buildTile(const City& city,const Cell& cell,int detail,std::span<const Breakage> broken={});
void brokenHydrant(Geo g,const City& city,const Breakage& hit,const Frame& eye,int detail,float daylight);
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
void shoreRocks(const City& city,Cell& cell); // Lays out what the coast is drawn with, for the boats.
void buildingGeometry(Tile& out,const City& city,const Lot& lot,int detail);
// A roof behind its parapet, which rises above the facade unless the house ends there.
void flatRoof(Geo g,V2 size,float top,Mat deck,Mat wall,Mat coping,bool ends,int detail);
// Local planar coordinates, fitted to the same triangles used for wheel contact.
void groundPatch(Geo g,const City& city,V2 center,V2 size,Mat finish,float repeat=3.f,float lift=.006f);
void wallFoot(Geo g,const City& city,const Lot& lot);
void reserveWalks(const City& city,std::vector<Footprint>& out);
void reserveForecourts(const City& city,std::vector<Footprint>& out);
void reserveCrossings(const City& city,std::vector<Footprint>& out);
void yardGeometry(Tile& out,const City& city,const Lot& lot,int detail);
void loadingGeometry(Tile& out,const City& city,const Lot& lot,int detail);
void parkingGeometry(Tile& out,const City& city,const Lot& lot,int detail);
void parkedCar(Geo g,const City& city,const TrafficCar& car,int detail,bool coOp=false,bool crowd=false); // Solid, tires on the paving or deck below. One of hundreds gets a plainer body.
void freightBox(Geo g,float visibleSide,RGB color,bool cold,int detail); // A closed 20 ft container, solid.
void collectionBin(Geo g,RGB color,int detail);
void cableReel(Geo g,const City& city,int detail);
void bollard(Geo g);
void drinks(Geo g,Zone zone,int detail);
void recycling(Geo g,Zone zone,int detail);
void courtGeometry(Tile& out,const City& city,const Lot& lot,int detail);
void placeGeometry(Tile& out,const City& city,const Lot& lot,int detail); // Courts and car parks of 16 m and more.
constexpr float PlaceSize=16;
Geo onGrade(Geo g,const City& city,V2 p,float yaw=0); // A frame on the land, tilted with its slope.
void wheelStop(Geo g,int detail,bool industrial);
void chargePoint(Geo g,const City& city,int detail,float shelteredWidth,bool crown);
void seat(Geo g,const City& city,Mat timber,Mat light,int detail);
void counter(Geo g,const City& city,const Lot& lot,Mat enamel,Mat light,Rng rng,bool theatre,int detail);
void facePanel(Geo g,V3 p,float width,float height,Mat finish); // Centered at p, seen from +X.
void lightPool(Geo g,float radius,RGB color,float power,int sides); // Light on the paving, without a lamp.
void alleyGeometry(Tile& out,const City& city,const Lot& lot,int detail);
void shopGeometry(Tile& out,const City& city,const Lot& lot,int detail);
void landmarkGeometry(Tile& out,const City& city,const Lot& lot,int detail);
void garageRoom(Tile& out,const City& city,const Lot& lot,int detail); // Where vehicles are changed.
const Mesh& showCar(std::size_t index); // One of four parked models, thinned out for the back of a room. At its wheels' height.
void campaignGeometry(Tile& out,const Lot& lot,int detail);
void quayGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void ridgeStone(Geo g,float side,int detail); // One of the marker stones on the lookout's walk.
void ridgeWalkGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void rampPanel(Geo face,int detail);
void rampSigns(Tile& out,const City& city,const Cell& cell,int detail);
void bridgeApproach(Geo g,const City& city,const Jump& jump,V3 deck,float stripe,float lineWidth,Mat bed,Mat paint,Mat shoulder,int detail);
void launchGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void stuntParkGeometry(Tile& out,const Cell& cell,int detail);
void parkEntries(Tile& out,const City& city,const Cell& cell,int detail);
void transferGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void riseGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void ferryJumpGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void rivetGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void surveyGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void westsideGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void westsideMotion(Mesh& out,V3 observer,double time,int detail); // The turning wheel, the coaster train and the carousel.
void quayLamp(Geo g,int detail); // The arm reaches out along -Y.
void gardenBench(Geo g,Zone zone,Rng rng,int detail); // 8.4 m along X, planted at both ends. The street's people come and wait here.
// A fir on open ground. The pass asks for its own number of whorls and a root down to the hillside.
void plantSheet(Geo g,V3 foot,V3 peak,V3 across,int image,RGB color); // A whole picture of a plant, upright on its foot.
void fir(Geo g,V3 base,float h,int detail,Rng& source,int passLayers=0,float drop=0);
// Grass or a bush that reaches `size` to every side. Nothing to hit.
void clump(Geo g,V3 foot,float size,int image,Rng& rng,int detail);
void broadleaf(Geo g,float h,Rng rng,int detail,RGB leaf,bool flowering=false); // A park tree, rooted at the origin.
void greenGeometry(Tile& out,const City& city,const Lot& lot,int detail);
void nightBus(Geo g,unsigned seed,int detail); // Its nose at the origin, 8.2 m long and 4.25 m tall at most.
enum class Load : std::uint8_t { Box, Curtain, Cold, Tank, Flat, Open }; // The last one only on rails.
void semiTrailer(Geo g,Load load,RGB color,std::string_view name,unsigned seed,int detail); // From its doors at -9 m to its nose at 4.6 m.
void freightWagon(Geo g,Load load,RGB color,unsigned seed,int detail); // Along X, its middle at the origin, 13.6 m from buffer to buffer.
void sleeperCoach(Geo g,unsigned seed,int detail); // Of the night train, on its rails along X, 19 m to the next one.
void ferryBoat(Geo g,int size,RGB color,std::string_view name,float daylight,int detail); // Of the harbor, 28, 38 or 46 m along X, afloat at the origin.
void motorBoat(Geo g,RGB color,int detail); // 14.6 m along X, her waterline at the origin.
void lifeboat(Geo g,int detail); // Closed, 8.6 m along X, her keel at the origin.
// A steel container of 6.06 or 12.2 m along X, its doors at +X. It draws only the faces in the open, bit by bit: the side at +Y,
// the one at -Y, the doors, the front, the roof. It glows from X at its foot to Y at its top.
void container(Geo g,float length,RGB color,unsigned open,V2 glow,std::string_view name,unsigned seed,int detail);
void truckCab(Geo g,RGB color,unsigned seed,bool coupled,int detail); // From 5.16 m to its nose at 7.34 m, with a tractor's frame and rear wheels when it is coupled.
void motorhome(Geo g,RGB color,unsigned seed,int detail); // From its middle, 7.2 m long, its nose at +X and its door on the right.
// The vehicles of the apron, their noses along +x.
void fuelTruck(Geo g,int detail);
void stairTruck(Geo g,int detail);
void beltLoader(Geo g,int detail);
void generatorCart(Geo g,int detail);
void tug(Geo g,int detail); // Low and electric. Heavy, so a car stops against it.
void mural(Geo g,float width,float height,unsigned seed,int detail); // Painted on a wall, seen from +X, its foot at the origin.
void worksGeometry(Tile& out,const City& city,const Lot& lot,int detail);
void eastsideMotion(Mesh& out,const City& city,V3 observer,double time,int detail,float daylight); // Steam and the yard cranes at work.
void steamColumn(Geo g,V3 mouth,V3 eye,double time,float radius,float rise,int count,float energy,float daylight);
struct Rib {float x,low,high,top;}; // Half breadths at the waterline and at the rail, and the height of the rail.
// Plates between ribs from stern to bow, with a transom and a deck. The same lines serve a liner and a dinghy.
void hull(Geo g,std::span<const Rib> ribs,float keel,Mat paint,Mat deck,int parts=1); // So many plates from one rib to the next.
void quayCrane(Geo g,int index,int detail); // As on the Kiln Lift. The boom reaches 45 m along +Y, raised for index 0.
// Returns the number of forecourt fixtures at the start of this placement pass.
std::size_t streetProps(Tile& out,const City& city,const Cell& cell,int detail);
inline constexpr Mat MownGrass{0x41502f,.86f,0,0,Surface::Rock}; // The ground material adds dry and lush patches.
bool openAirfield(V2 p,float reach); // Whether no runway, building or loop of the Skyport covers this point, this far around it.
bool airfieldGrass(const City& city,V2 p,float reach=0); // Whether the Skyport's grass grows here, this far from any paving.
// Mown grass close to the driver. The turf's own color carries the distance. `grows` tells
// whether there is grass at a point, and the height it stands at.
void grass(Geo g,const Cell& cell,int tufts,const std::function<bool(V2,float&)>& grows);
float patchy(V2 p,float scale); // Smooth value noise in 0..1, for weathering.
constexpr float TurfGrain=1/2.f; // Texture repeats per metre. A cell holds a whole number.
void airfieldGeometry(Tile& out,const City& city,const Cell& cell,int detail);
// The Skyport. Fixtures added while mesh.layout is set become its solids.
void speedwayGeometry(Tile& out,const Cell& cell,int detail);
void skyportBuildings(Tile& out,const City& city,const Cell& cell,int detail);
void airsideGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void traveller(Geo g,unsigned seed,bool outline,bool luggage=false); // A standing figure, plain for behind glass and where no car gets.
// Somebody a car can reach, on their feet or on a seat. Call it in the layout pass. The crowd draws them, this draws nothing.
void person(Geo at,unsigned seed,bool seated=false);
void apronPiece(Geo g,Fixture kind,int variant,int detail);
void parkedAircraft(Tile& out,const City& city,const Cell& cell,int detail);
void garageGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void arenaGeometry(Tile& out,const City& city,const Cell& cell,int detail); // What rises around the Speedway.
void skylineGeometry(Tile& out,const City& city,const Cell& cell,int detail);
void elevatedTransit(Tile& out,const City& city,const Cell& cell,int detail);
void signalGeometry(Mesh& out,const City& city,V3 focus,double time);
void cityMotion(Mesh& out,const City& city,const Sea& sea,V3 focus,double time,int detail,float daylight);
void ferrySolids(V3 near,double time,std::vector<std::pair<Footprint,V3>>& out); // Adds the harbor ferries close by, and their velocities.
void arenaMotion(Mesh& out,V3 observer,double time,int detail,float daylight);
void landmarkMotion(Mesh& out,const City& city,V3 observer,double time,int detail);
void crossingMotion(Mesh& out,const City& city,V3 observer,double time,int detail);
// A mesh with every body the graphics chip can show at once, and what it needs to move them: for each vertex of a body
// its place and normal in every picture of a step, and after those a few for standing.
struct PosedCrowd {
    static constexpr int Seats=16; // Outfits that can also sit. Each has a slot for every distance.
    static constexpr int Slots=248,Standing=Slots-3*Seats,Walk=12,Idle=5,Width=1024,Texels=4;
    struct Body {int look=0,first=0,count=0,shade=0; float neck=0;}; // The vertices of the umbrella come last, from shade on.
    std::array<Mesh,2> mesh; // Those close by, who throw shadows, and all others. U holds the vertex within its body, shelter the slot.
    static constexpr float Spot=2; // Glow of the card on the ground on which the material draws how a body shades it.
    std::vector<Body> bodies;
    std::vector<std::uint16_t> poses; // Four per vertex: X, Y, Z and the normal.
};
PosedCrowd poseCrowd(bool wet);
// Whoever walks along the streets. Place and clock alone say who is where, so friends meet the same people.
class Passersby {
public:
    static constexpr int Looks=40;
    static constexpr std::size_t Crowd=170;
    struct Moving { // A car, as somebody on foot sees it.
        V3 p{};
        V2 velocity{},half{};
        float yaw=0,turn=0;
        bool street=false; // Keeps to its lane by itself.
    };
    explicit Passersby(const City& city);
    void update(const City& city,const Frame& eye,double time,float hour,float rain,std::span<const Moving> cars,const People& people,
                float late,const Course* race,bool fenced=false); // The picture shows a moment late seconds after the last step.
    void table(const PosedCrowd& crowd,V3 origin,float sheltered,std::vector<float>& out) const; // What each slot shows. Umbrellas open from 0 to 1.
    std::vector<Passerby> seen; // Nearest first.
    bool wet=false; // They have umbrellas and hoods up, as posed.
    std::vector<Passerby> homes; // Where those should be by now who are off their way.

private:
    struct File { // People one behind the other on a closed way.
        std::vector<V3> path;
        V2 low{1e9f,1e9f},high{-1e9f,-1e9f};
        float length=0,speed=0,share=0;
        unsigned seed=0;
    };
    struct Crossing {
        static constexpr int Spots=6;
        struct Stop {V3 wait{},rest{}; bool free=false;};
        int node=0,road=0;
        float start=0,share=0; // When the walkers' light turns, in seconds.
        V2 axis{};
        std::array<V3,2> ends{};
        std::array<std::array<Stop,Spots>,2> stops{};
    };
    void react(std::span<const Moving> cars);
    bool raced(V3 p) const;
    const std::vector<Standing>& watching(const City& city,int key);
    std::vector<File> files;
    std::vector<Crossing> crossings;
    std::unordered_map<int,std::vector<Standing>> groups; // By map cell.
    const Course* course=nullptr; // The race whose fences stand right now.
    std::unordered_map<int,std::vector<Standing>> watchers; // Behind these fences, by map cell.
    std::vector<bool> shut; // The files that would run through them.
    // Who is out was settled when they came near, or somebody would vanish in plain sight as it gets late.
    struct Presence {bool out=false; int round=0;};
    std::unordered_map<unsigned,Presence> settled;
    int round=0;
    float lastHour=-1;
    std::array<float,Looks> strides{}; // The length of a whole step, left and right.
};
// Those with work to do, and everybody whom a vehicle has knocked down. Adds whom it draws on their feet to met.seen.
void streetLife(Mesh& out,const City& city,const Passersby::Moving& player,double time,int detail,const Frame& eye,const People& people,People& met,float late);
void fallen(Mesh& out,const Astray& who,int lod,float late); // One of them.
void dropped(Mesh& out,const Astray& a,int lod); // What fell out of their hands.
void roadMist(Mesh& out,const City& city,const Vehicle& player,double time,int detail,const Frame* eye=nullptr,
              float daylight=0.f);
void rainfall(Mesh& out,const City& city,const Vehicle& player,const Frame& eye,double time,int detail,
              float rain,float daylight);
void airstream(Mesh& out,const City& city,const Vehicle& player,const Frame& eye,int detail,float daylight); // Dust that rushes past at speed.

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
void bikeSuspension(Geo g,const Vehicle& v);
void chiron(Geo g,const Spec& s,Mesh* hood=nullptr);
void chironLamps(Geo g,Mat brake,bool reversing);
void jesko(Geo g,const Spec& s,Mesh* hood=nullptr);
void jeskoLamps(Geo g,Mat brake,bool reversing);
void huayra(Geo g,const Spec& s,Mesh* hood=nullptr);
void huayraLamps(Geo g,Mat brake,bool reversing);
void laFerrari(Geo g,const Spec& s,Mesh* hood=nullptr);
void laFerrariLamps(Geo g,Mat brake,bool reversing);
void nevera(Geo g,const Spec& s,Mesh* hood=nullptr);
void neveraLamps(Geo g,Mat brake,bool reversing);
void valkyrie(Geo g,const Spec& s,Mesh* hood=nullptr);
void valkyrieLamps(Geo g,Mat brake,bool reversing);
void amgOne(Geo g,const Spec& s,Mesh* hood=nullptr);
void amgOneLamps(Geo g,Mat brake,bool reversing);
void mclarenF1(Geo g,const Spec& s,Mesh* hood=nullptr);
void mclarenF1Lamps(Geo g,Mat brake,bool reversing);
void revuelto(Geo g,const Spec& s,Mesh* hood=nullptr);
void revueltoLamps(Geo g,Mat brake,bool reversing);
void fordGT(Geo g,const Spec& s,Mesh* hood=nullptr);
void fordGTLamps(Geo g,Mat brake,bool reversing);
void gt3RS(Geo g,const Spec& s,Mesh* hood=nullptr);
void gt3RSLamps(Geo g,Mat brake,bool reversing);
void f40(Geo g,const Spec& s,Mesh* hood=nullptr);
void f40Lamps(Geo g,Mat brake,bool reversing);
void gtR(Geo g,const Spec& s,Mesh* hood=nullptr);
void gtRLamps(Geo g,Mat brake,bool reversing);
void lfa(Geo g,const Spec& s,Mesh* hood=nullptr);
void lfaLamps(Geo g,Mat brake,bool reversing);
void h2R(Geo g,const Spec& s);
void h2RLamps(Geo g,Mat brake,bool reversing);
void panigale(Geo g,const Spec& s);
void panigaleLamps(Geo g,Mat brake,bool reversing);
void m1000RR(Geo g,const Spec& s);
void m1000RRLamps(Geo g,Mat brake,bool reversing);
void r1M(Geo g,const Spec& s);
void r1MLamps(Geo g,Mat brake,bool reversing);
void fireblade(Geo g,const Spec& s);
void firebladeLamps(Geo g,Mat brake,bool reversing);
void rsv4(Geo g,const Spec& s);
void rsv4Lamps(Geo g,Mat brake,bool reversing);
void gsxr(Geo g,const Spec& s);
void gsxrLamps(Geo g,Mat brake,bool reversing);
void hayabusa(Geo g,const Spec& s);
void hayabusaLamps(Geo g,Mat brake,bool reversing);
void zx14(Geo g,const Spec& s);
void zx14Lamps(Geo g,Mat brake,bool reversing);
void superDuke(Geo g,const Spec& s);
void superDukeLamps(Geo g,Mat brake,bool reversing);
void streetfighter(Geo g,const Spec& s);
void streetfighterLamps(Geo g,Mat brake,bool reversing);
void speedTriple(Geo g,const Spec& s);
void speedTripleLamps(Geo g,Mat brake,bool reversing);
void brutale(Geo g,const Spec& s);
void brutaleLamps(Geo g,Mat brake,bool reversing);
void ego(Geo g,const Spec& s);
void egoLamps(Geo g,Mat brake,bool reversing);
void lightning(Geo g,const Spec& s);
void lightningLamps(Geo g,Mat brake,bool reversing);
void h2SX(Geo g,const Spec& s);
void h2SXLamps(Geo g,Mat brake,bool reversing);
void diavel(Geo g,const Spec& s);
void diavelLamps(Geo g,Mat brake,bool reversing);
void rocket(Geo g,const Spec& s);
void rocketLamps(Geo g,Mat brake,bool reversing);
void s1000XR(Geo g,const Spec& s);
void s1000XRLamps(Geo g,Mat brake,bool reversing);
void superAdventure(Geo g,const Spec& s);
void superAdventureLamps(Geo g,Mat brake,bool reversing);
void civic(Geo g,const Spec& s,Mesh* hood=nullptr);
void civicLamps(Geo g,Mat brake,bool reversing);
void rav4(Geo g,const Spec& s,Mesh* hood=nullptr);
void rav4Lamps(Geo g,Mat brake,bool reversing);
void model3(Geo g,const Spec& s,Mesh* hood=nullptr);
void model3Lamps(Geo g,Mat brake,bool reversing);
void vale(Geo g,const Spec& s,Mesh* hood=nullptr);
void valeLamps(Geo g,Mat brake,bool reversing);
void alder(Geo g,const Spec& s,Mesh* hood=nullptr);
void alderLamps(Geo g,Mat brake,bool reversing);
void headland(Geo g,const Spec& s,Mesh* hood=nullptr);
void headlandLamps(Geo g,Mat brake,bool reversing);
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
// With somewhere to put them, parts that have come off are cut out, and what only hangs is bent out of place.
// The lid has to be in there already if the bay is open, still in its place. Edges in a dent get as short as fine, in meters.
using LooseParts=std::array<Mesh,Damage::Parts>;
void deform(Mesh& mesh,const Spec& s,const Damage& damage,const Frame* world=nullptr,LooseParts* off=nullptr,float fine=.085f);
void soot(Mesh& wheel); // Of a car that burnt out.
void missionS(Geo g,const Spec& s,Mesh* hood=nullptr);
void svj(Geo g,const Spec& s,Mesh* hood=nullptr);
void cabin(Geo g,const Spec& s,bool open=false);
Mesh sideMirror(Model model,int finish,int side,bool intact=true); // Broken wings leave the inboard monitor in place.
void occupied(Geo g,const Spec& s,int finish); // The same car as one sees it through the windows, with somebody at the wheel.
void liveCabin(Geo g,const Vehicle& v,bool cockpit);
void steeringGlove(Geo g); // Right hand around a vertical grip at the origin.
// Wheel, left glove and sleeve, right glove and sleeve. Bikes share the bar pose.
constexpr std::size_t CabinControlCount=5;
std::array<Mesh,CabinControlCount> cabinControls(Model model,int finish);
std::array<Frame,CabinControlCount> cabinControlFrames(const Vehicle& v);
void saddle(Geo g,const Spec& s); // What the rider's feet and eyes need of the motorcycle.
void rider(Geo hips,Geo head,std::span<const Geo,6> legs,const Spec& s); // Without jacket and arms. Thighs, shins and boots, left before right.
std::array<Mesh,Rider::Parts> riderParts(Model model,int finish);
// Centered at origin, axle is +Y. Split off the stationary rim and the spokes when requested.
void wheel(Geo g,const Spec& s,bool front,bool left,bool failed=false,
           Mesh* fixed=nullptr,Mesh* spokes=nullptr);
// What the eye makes of spokes too fast to follow, a disc that covers this share of what is behind it.
struct Smear {Mesh mesh; float cover=0;};
Smear smeared(const Mesh& spokes);
void fixedTrim(Geo g,const Spec& s);
void exhaust(Geo body,const Vehicle& v,double time);
void nitroStream(Mesh& out,const Frame& pipe,V2 bore,const Frame& eye,float heat,double time);
void nitroJet(Tile& out,const Vehicle& v,const Frame& eye,double time);
void fireball(Geo g,const Damage::Burst& b,const Frame& eye,bool high,float daylight,float scale,float distance);
void metalContact(Geo g,const Vehicle& v,const Frame& eye,double time,bool high);
void crashDebris(Geo g,const City& city,const Spec& s,const Damage& damage,const Frame& body,V3 motion,RGB paint,
                 const Frame& eye,double time,bool high,float daylight,bool bodyVisible=true);
void wisp(Geo g,V3 center,V3 across,V3 rise,RGB color,float energy,Surface surface=Surface::Spill);
// One soft puff with its three half axes, turned to the eye if there is one.
void vapor(Geo g,const Frame& eye,V3 center,V3 span,V3 trail,V3 lift,RGB color,float energy,Surface surface=Surface::Spill);
void streak(Geo g,V3 center,V3 ray,V3 velocity,float depth,float glow,RGB color=0xc8e1f5,float length=1); // A drop or an ember in flight.
// What a lit lamp does to the eye it shines at: the glare around it, and after dark its long streak on a wet road.
void glare(Geo g,const City& city,const Spec& s,const Damage& damage,const Frame& body,const Frame& eye,int road,bool braking,float dark,float wet);
// A torn puff that faces the eye, drawn out by its reach. Grain picks its place in the noise, and scale is repeats per meter.
// Relief is how much brighter it is on top than below.
struct Puff {
    V3 p{},reach{};
    float radius=0;
    Mat mat{};
    V2 grain{};
    float scale=.5f,relief=0;
};
// Flames or water around +Z that stay where they are, as rings of radius and height in the direction they run.
void sleeve(Geo g,std::span<const std::pair<V2,Mat>> rings,int sides,V2 grain);
void puffs(Geo g,const Frame& eye,std::vector<Puff>& cloud); // From back to front.
// What a white mist sends to the eye there, from the sky and the street lamps around it.
V3 airLight(const City& city,V3 p,float daylight);
RGB lampTint(Zone zone); // Of the street lamps there.
Mat torn(V3 light,float opacity,float tear,float body=1); // White, in that light.
void hydrantWater(Geo g,const City& city,V2 travel,float age,const Frame& eye,int detail,float daylight); // In the frame of its foot.
void harborSplash(Geo g,const City& city,const Vehicle& v,const Frame* eye,bool high,float daylight);
void movingParts(Geo g,const Vehicle& v,bool dark); // In body frame. The tail lamps glow after dark.
// In body frame, without the lit lamps. Detail 0 leaves out the wheels, 1 is the same car with them, 2 and 3 are plainer.
void trafficBody(Mesh& shell,LooseParts& off,const TrafficCar& car,int detail);
void trafficLamps(Mesh& out,const TrafficCar& car,double time,float spread); // In body frame. Spread runs from 0 near to 1 far away.
void trafficShell(Geo g,const TrafficCar& car,int detail); // One that never moves, on its wheels.
const Mesh& trafficWheel(const TrafficCar& car,bool failed=false);
void trafficWreck(Geo g,const City& city,const TrafficCar& car,const Frame& body,const Frame& eye,double time,int detail,float daylight);
Lamp fireLight(const Spec& s,const Damage& damage,const Frame& body,double time,bool traffic);
void engineFire(Geo g,const City& city,const Spec& s,const Damage& damage,const Frame& body,V3 motion,float yawRate,
                const Frame& eye,double time,bool high,bool traffic,float daylight);
std::array<Frame,4> trafficWheelFrames(const TrafficCar& car,const Frame& body);
float trafficSignal(const TrafficCar& car,double time);
void trafficOptics(Geo g,const TrafficCar& car,double time);
void trafficSpray(Mesh& out,const City& city,const TrafficCar& car,const Frame& frame,const Frame& eye,float fade,float wet,double time,float daylight);
Lamp tailHaze(const Frame& body,V3 lens,float level); // On the road behind it, 1 while braking.
void trafficLights(std::vector<Lamp>& lamps,const TrafficCar& car,const Frame& frame,float fade,bool paired);

void repaint(Mesh& mesh,RGB from,RGB to); // In another enamel.
struct FleetMesh {
    Mesh body,cockpit;
    Mesh rider; // On a motorcycle, apart from the jacket and arms that move with the bars.
    std::array<Mesh,4> wheels;
    std::array<Mesh,4> rings;
};
RGB paintColor(Model model,int finish);
int rivalFinish(Model model,int finish,int pick,const std::array<bool,FinishCount>& used={});
// If supplied, return the lifted front lid separately and expose its bay. Every further car of a model has a number of its own.
FleetMesh vehicleMesh(Model model,int finish=0,Mesh* hood=nullptr,int further=0);
Frame localWheelCarrier(const Vehicle& vehicle,int wheelIndex); // Upright in body coordinates, before spin.
Frame wheelCarrier(const Vehicle& vehicle,int wheelIndex);
Frame wheelFrame(const Vehicle& vehicle,int wheelIndex);
void contactPatch(Geo g,const City& city,float length,float width,const Vehicle* car=nullptr); // The shade below it, in level body frame.
// Select street cars for this view. Only those with a body this frame cast shadows or show lights and spray.
std::size_t streetTraffic(const City& city,const Traffic& traffic,V3 focus,const Frame& eye,
                          std::span<std::pair<const TrafficCar*,Frame>> cars);
void movingScene(Tile& out,Mesh& hardware,const City& city,const Sea& sea,const Vehicle& player,const Traffic& traffic,
                 double time,bool cockpit,int detail,int finish,const Frame& eye,
                 std::span<const std::pair<const TrafficCar*,Frame>> cars,float wet,float daylight,bool plane,
                 const People& people,People& met,float late); // How far the picture is ahead of the last step.
Mesh raceMesh(const Mesh& mesh,float spacing);
Mesh rivalParts(Model model,int finish,bool thrown=false); // With or without a rider's upper body.
void barricadeGeometry(Mesh& out,const City& city,std::span<const Footprint> pieces);
const Mesh& rivalLamps(Model model,bool braking); // Tail lenses, in body frame: dim for the night or bright.
float tailLevel(const Vehicle& vehicle,bool dark); // How bright they shine on the bodywork around them, 1 while braking.
} // namespace night

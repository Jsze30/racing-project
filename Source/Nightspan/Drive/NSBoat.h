#pragma once
#include "NSMesh.h"
#include <optional>

// Everything that floats and can be steered. One table of hulls, one builder file per boat, one handling model.
// A boat faces +X with +Y to starboard. Its origin lies amidships on its waterline at rest.
namespace night {

// The classes of the dock's menu, from left to right.
enum class Craftwork : std::uint8_t { Sport, Race, Yacht, Work, Count };
inline constexpr std::array<std::string_view,std::size_t(Craftwork::Count)> CraftworkNames{"Sport","Race","Yacht","Work"};
// How the hull carries its weight at speed.
enum class Ride : std::uint8_t { Plane, Displace, Foil, Hover };
enum class Drive : std::uint8_t { Jet, Screw, Outboard, Air, Sail, Ion };
// The menu lists each class in this order.
enum class Vessel : std::uint8_t {
    RXPX, Midge, Zodiac, MasterCraft, Whaler,
    Cigarette, Mystic, Hydroplane, Selkie,
    Riva, Wally, SableStar,
    AC75, Spindrift,
    Airboat, Damen, Rimehook, Cormorant,
    Response, Constable, Elco, Griffon, Nocturne,
    Ember, Gondola, Ion, Count
};
struct Hull {
    std::string_view name;
    Craftwork kind;
    Ride ride;
    Drive drive;
    bool original;               // Made up for Port Sable, not a real model.
    float bow,stern,halfBeam;    // Metres from the origin, all positive.
    float height,draft;          // Highest solid point above the waterline, deepest one below it.
    float mass;                  // kg
    float top,thrust;            // Level speed in m/s and the pull balancing drag there, m/s^2.
    float launch,stop;           // Standing pull and extra pull when stopping, m/s^2.
    float turn;                  // Yaw rate at full helm in the hull's best range, rad/s.
    float helmLoss;              // Share of full helm lost between docking and fast cruise.
    float grip;                  // How fast a slide dies, 1/s. Low skids, high runs on rails.
    float lean;                  // Bank into a full turn, degrees. Negative rolls outward as a ship does.
    float plane;                 // Speed at which it climbs onto the plane or its foils, m/s. Zero if it never does.
    V3 screw;                    // Where the thrust leaves the hull. With y above zero there is one on either side.
    V3 eye;                      // Of whoever stands at the helm.
    float give() const {return clamp(.30f*halfBeam,.2f,.8f);} // How deep a dent can get. The deepest are holes.
    // Along is relative to the water. Pace is how many times the planing speed the hull is making.
    float waterDrag(float along,float pace) const {
        const float share=std::abs(along)/std::max(1.f,top),climb=(pace-.72f)/.26f;
        return thrust*(.16f*share+.84f*share*share+(ride==Ride::Plane ? .14f*std::exp(-climb*climb) : 0.f));
    }
    float riseAt(float prior,float speed,float afloat,float dt) const {
        if (plane<=0) return ride==Ride::Hover ? approach(prior,afloat,.8f*dt) : 0.f;
        const float lift=smooth(.72f*plane,1.25f*plane,std::max(0.f,speed))*afloat;
        return approach(prior,lift,dt*(ride==Ride::Foil ? (lift<prior ? .85f : 1.15f) : 1.6f));
    }
    float squat(float speed,float rise,float loading) const {
        return radians(ride==Ride::Plane ? 4.f : 1.5f)*loading*std::min(1.f,3/std::sqrt(bow+stern))*
            (plane>0 ? 1-rise : smooth(.65f*top,0,std::abs(speed)));
    }
};
inline constexpr int BoatCount=int(Vessel::Count);
extern const std::array<Hull,BoatCount> Hulls;
inline const Hull& hullOf(Vessel vessel) {return Hulls[std::size_t(vessel)];}

// A buoy the hull has run into: how far it lies from its anchor and leans from upright, and the rates of both.
struct Nudge {int buoy=-1; V2 shift{},rate{},lean{},sway{};};
struct Boat {
    Vessel vessel=Vessel::RXPX;
    int livery=0;
    V3 p{},velocity{};
    float yaw=0,pitch=0,roll=0;
    V3 spin{};                   // World axes, rad/s.
    float power=0,rudder=0;      // Engine demand from -1 astern to 1, and where the helm stands. Both after their own lag.
    float nitro=1,boost=0;       // Charge left in the bottle, and how hard it burns now. Both from 0 to 1.
    bool spent=false;            // Ran dry with the key still held.
    float over=0;                // Seconds it has lain on its side or its roof.
    float wet=1;                 // Share of the hull that touches the water.
    float rise=0;                // How far it has climbed onto the plane or its foils, 0 to 1.
    float air=0;                 // Seconds since it left the water.
    float slam=0;                // Closing speed of the last landing, m/s. Fades within a second.
    float impact=0;              // The same for quays, piers and ships.
    float shaft=0;               // Turn of the screws and fans, radians.
    float boom=0;                // Where the wind holds the sail, radians to starboard.
    std::array<Nudge,4> nudges{};
    bool aground=false,capsized=false;
    Damage damage{};             // Dents in the hull and what the engine has lost, as on a car.
    float flooded=0;             // The water she has taken in through her holes. At 1 it reaches the deck.
    Frame frame(double ahead=0) const {return pose(p+velocity*float(ahead),yaw,pitch,roll);}
    float speed() const {return dot(velocity.xy(),dir(yaw));} // Along the keel, negative astern.
    void throttle(float demand,bool nitroHeld,float dt,float cost=1);
    float brakeDelay() const; // Time lost shutting down and building reverse thrust.
};

// The holes in her hull: how much water they let in, and where they lie, from -1 to 1 along the hull and across it.
struct Breach {float size=0; V2 at{};};
Breach breach(const Boat& boat);
void repair(Boat& boat); // Also pumps her dry.
void deform(Mesh& hull,const Hull& h,const Damage& damage);

// Somebody aboard, given by joints. Hands close around their grips, feet stand flat.
struct Crew {
    V3 hip,chest;                        // Middle of the pelvis and base of the neck.
    std::array<V3,2> hand,foot;          // Port, starboard. Of a foot, the point below the ankle on the floor.
    float knees=.15f;                    // How far the knees point outward, 0 straight ahead.
    float glance=0;                      // Where the head looks, radians.
    bool helmet=false;
    RGB suit=0x1d2329,vest=0xd8431f;
};

// Parts that move apart from the body. The host keeps one mesh for each.
struct Watercraft {
    enum class Moves : std::uint8_t { Rudder, Outboard, Screw, Fan, Radar, Foil, Boom, Wheel, Crew, CrewBody };
    struct Part {
        Moves how;
        V3 pivot;
        Mesh mesh;
        float side=0;      // -1 port, 1 starboard, 0 on the centre line.
        V3 hinge{};        // Where the engine turns that carries this screw,
        bool steers=false; // if it swings with one.
    };
    Mesh body;
    std::vector<Part> parts;
    std::optional<Crew> helmsman; // Custom stance supplied by the builder, in the crew part frame.
};
Watercraft watercraft(Vessel vessel,int livery,int detail);
void addHelmBody(Watercraft& out,Vessel vessel); // Once per player bake, before packing the parts.
Frame partFrame(const Watercraft::Part& part,const Boat& boat,double time,bool helm=false);
// One file each, NSBoat<Name>.cpp. They fill the body and the parts that move, in the frame of the boat.
void plainBoat(Watercraft& out,const Hull& h,Mat paint); // Stands in until a builder is done.
void rxpX(Watercraft& out,Mat paint,int detail);
void midge(Watercraft& out,Mat paint,int detail);
void zodiac(Watercraft& out,Mat paint,int detail);
void masterCraft(Watercraft& out,Mat paint,int detail);
void whaler(Watercraft& out,Mat paint,int detail);
void cigarette(Watercraft& out,Mat paint,int detail);
void mystic(Watercraft& out,Mat paint,int detail);
void hydroplane(Watercraft& out,Mat paint,int detail);
void selkie(Watercraft& out,Mat paint,int detail);
void riva(Watercraft& out,Mat paint,int detail);
void wally(Watercraft& out,Mat paint,int detail);
void sableStar(Watercraft& out,Mat paint,int detail);
void ac75(Watercraft& out,Mat paint,int detail);
void spindrift(Watercraft& out,Mat paint,int detail);
void airboat(Watercraft& out,Mat paint,int detail);
void damen(Watercraft& out,Mat paint,int detail);
void rimehook(Watercraft& out,Mat paint,int detail);
void cormorant(Watercraft& out,Mat paint,int detail);
void response(Watercraft& out,Mat paint,int detail);
void constable(Watercraft& out,Mat paint,int detail);
void elco(Watercraft& out,Mat paint,int detail);
void griffon(Watercraft& out,Mat paint,int detail);
void nocturne(Watercraft& out,Mat paint,int detail);
void ember(Watercraft& out,Mat paint,int detail);
void gondola(Watercraft& out,Mat paint,int detail);
void ion(Watercraft& out,Mat paint,int detail);
void skipper(Geo g,bool seated,int detail); // Whoever has the helm, feet or seat at the origin, both hands ahead at the wheel.
RGB boatColor(Vessel vessel,int livery);
void boatLights(Mesh& out,std::vector<Lamp>& lamps,const Boat& boat,const Frame& eye,double time,float dark);

// Bring the boat one step forward: engine, helm, water, air, ground and everything solid around it. Harm scales what a crash does to her.
struct Sea;
// What a hull does on flat water, for whoever has to plan ahead at her helm.
float bendLimit(const Hull& h); // Sideways pull at fast cruise, m/s^2.
float boatTurn(const Hull& h,float speed,float power=1,bool sliding=false); // Signed full helm rate, rad/s.
float boatPull(Boat& boat,const Sea& sea,float speed,float request,bool nitroHeld,float dt); // Achievable acceleration along a race line.
void helm(Boat& boat,const City& city,const Sea& sea,const Controls& input,std::span<const std::pair<Footprint,V3>> moving,float dt,float harm=1);

// The dock stands south of the yacht harbour. X points out to sea, Y south along the coping, height zero on the water.
namespace dock {
inline const Frame Site=pose({-780.339f,1500,0},std::atan2(40.f,1180.f));
inline constexpr V3 Berth{52,478,0};                // Middle of the boat pad. Boats lie there with their bows out to sea.
inline constexpr V3 CarPad{-24,478,Shelf};          // On the quay by the boathouse, facing the water.
inline V3 berth() {return Site.point(Berth);}
inline V3 carPad() {return Site.point(CarPad);}
inline float heading() {return std::atan2(40.f,1180.f);}
void dockGeometry(Tile& out,const City& city,const Cell& cell,int detail); // Also lays the solids out while mesh.layout is set.
inline V2 berthSize(const Hull& hull) {return {hull.bow+hull.stern+5,2*hull.halfBeam+4};}
}

} // namespace night

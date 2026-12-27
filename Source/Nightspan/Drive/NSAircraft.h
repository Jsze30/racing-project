#pragma once
#include "NSMesh.h"
#include "NSSkyport.h"

namespace night {

// Rigid parts of one airframe, so the host can place them without rebuilding a mesh.
struct Aircraft {
    Mesh body;
    struct Leg {V3 pivot; float stow; Mesh mesh;}; // Folds by this pitch into its bay.
    std::vector<Leg> legs; // Nose, left, right.
    struct Fan {V3 hub; float radius; Mesh mesh;}; // Ducts tilt from forward to lift.
    std::vector<Fan> fans;
};
inline constexpr int LiveryCount=5;
Aircraft aircraft(skyport::Craft craft,int livery,int detail);
// The hangar and the runway share the same model, livery and fittings.
RGB planeColor(skyport::Craft craft,int livery);
V3 pilotEye(skyport::Craft craft);
V3 wingTip(skyport::Craft craft);
V3 gearContact(skyport::Craft craft,float side,float stow);
Mesh planeCockpit(skyport::Craft craft);
void f22(Geo g,Mat paint,int detail);
void f15(Geo g,Mat paint,int detail);
void f16(Geo g,Mat paint,int detail);
void f35(Geo g,Mat paint,int detail);
void scythe(Geo g,Mat paint,int detail);
void nacre(Geo g,Mat paint,int detail);
void sundog(Geo g,Mat paint,int detail);
// Everything in place: gear folded from 0 to 1 and ducts tilted up by an angle.
Frame legFrame(const Aircraft::Leg& leg,float stow);
Frame ductFrame(const Aircraft::Fan& fan,float tilt);
// Solid parts in the frame of the airframe. Those off the centre line stand for both sides.
std::span<const Footprint> solidParts(skyport::Craft craft);
// Turning blades inside a duct, drawn while somebody is near enough to see them.
void rotor(Geo hub,float radius,float angle);

// Every flight runs one closed loop: push back, taxi, take off on runway 3, circle over the harbour, land and return.
struct Airfield {
    enum class Stage : std::uint8_t { Parked, Push, Taxi, Hold, LineUp, Away };
    struct Flight {
        skyport::Craft craft=skyport::Craft::Manta;
        int livery=0;
        Stage stage=Stage::Parked;
        float s=0,speed=0,wait=0; // Station and pace along the loop, seconds left at a stop.
        float limit=0;            // Station it may not pass while something is in the way.
        V3 p{},velocity{};
        float yaw=0,pitch=0,roll=0;
        float stow=0,tilt=0,power=0; // Gear, ducts and engine demand.
        bool climbing=false; // Off the profile after giving up a landing or lifting over an obstacle.
        float climb=0;       // Vertical speed while climbing away, m/s.
        int arounds=0;
        Frame frame(double ahead=0) const {return pose(p+velocity*float(ahead),yaw,pitch,roll);}
        bool airborne() const {return p.z>Shelf+.4f;}
    };
    // This flight responds to controls instead of running on the airport timetable.
    struct Pilot {
        Flight plane{},last{};
        bool active=false,grounded=true,stall=false,bankLimited=false;
        float throttle=0,bankRate=0,pitchRate=0,yawRate=0;
        float brake=0,load=1,outside=0,impact=0;
        static constexpr float Radius=11200,Ceiling=3600,Grace=5;
        static constexpr float MaxBank=radians(81);
        static constexpr V2 Center{600,700};
        bool beyond() const {return len2(plane.p.xy()-Center)>Radius*Radius || plane.p.z>Ceiling;}
    };
    std::vector<Flight> flights;
    float clock=0;
    double time=0; // Seconds it has run, which also place the airships.
    explicit Airfield(bool busy=true); // Otherwise every flight still waits at its stand.
    // Cars are the ones that must never be run over.
    void tick(std::span<const V3> cars,float dt);
    // Keep to the airfield of a room's host, as it was this many seconds ago.
    void follow(Airfield host,std::span<const V3> cars,float age);
    // World solids and their velocities near a point.
    void solids(V3 near,std::vector<std::pair<Footprint,V3>>& out) const;
};
// The two airships, livery 0 and 1, share one long loop from the masts over the bay and the basin, half a round apart.
inline constexpr int Blimps=2;
Aircraft blimp(int livery,int detail);
Frame blimpFrame(int livery,double time);
void blimpLights(Mesh& out,const Frame& frame,V3 eye,double time);
// Livery a stand's aircraft wears, by its index.
int standLivery(const skyport::Stand& stand);
// Strobes, landing lights, spinning blades and exhaust for one flight, drawn into the moving mesh.
void flightLights(Mesh& out,std::vector<Lamp>& lamps,const Airfield::Flight& flight,const Frame& frame,V3 eye,double time,bool exterior=true);
void planeInstruments(Mesh& mesh,const Airfield::Flight& plane,float load);
// Swept contact with scenery and traffic. The flight model handles runway touchdown separately.
bool planeStrike(const City& city,const Airfield& field,const Traffic& traffic,const Airfield::Flight& from,const Airfield::Flight& to);

} // namespace night

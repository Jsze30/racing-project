#pragma once
#include "NSMesh.h"
#include "NSSkyport.h"

namespace night {

inline constexpr int LiveryCount=5;
// A propeller off the centre line stands for both sides.
struct Propeller {
    V3 hub{};
    float radius=0,chord=.2f;
    int blades=3;
    float turn=1; // Seen from behind, 1 turns clockwise.
    bool pusher=false;
    RGB blade=0x1b1e22,tip=0xe3b13a;
};
// Rigid parts of one airframe, so the host can place them without rebuilding a mesh.
// Radians a hinged part turns at full deflection of each control. Positive about an axis that points to starboard
// lifts the trailing edge, and about one that points down swings it to starboard.
struct Travel {float elevator=0,aileron=0,rudder=0,flap=0,brake=0,gear=0,power=0;};
struct Aircraft {
    Mesh body;
    struct Leg {V3 pivot; float stow; Mesh mesh; V3 axis{0,1,0};}; // Folds by this pitch into its bay.
    std::vector<Leg> legs; // Nose, left, right.
    struct Fan {V3 hub; float radius; Mesh mesh;}; // Ducts tilt from forward to lift.
    std::vector<Fan> fans;
    struct Part {V3 pivot,axis; Travel travel; Mesh mesh;}; // Elevators, ailerons, rudders, flaps, airbrakes, gear doors.
    std::vector<Part> parts;
    struct Prop : Propeller {
        Mesh mesh;
        bool blurAtSpeed; // The blur replaces a plane's propeller, but just softens a helicopter's blades.
        V3 axis;
        float phase=0;
        Prop(V3 center,float rate,Mesh surface,bool replace=true,V3 normal={1,0,0})
            :Propeller{.hub=center,.turn=rate},mesh(std::move(surface)),blurAtSpeed(replace),axis(normal) {}
    };
    std::vector<Prop> props; // The spinners follow the blades.
};
// Relative to the pavement between the main wheels. The right side mirrors to port.
// The hangar uses the same sockets for the model, the flight lights and the crew's eye.
struct Fittings {
    V3 lamp;
    std::array<V3,2> jets;
    float nozzle;
    V3 tip,tail;
    V3 eye{},main{};
    float noseRadius=0,mainRadius=0,halfWidth=0;
    RGB paint=0,burner=0; // Without a burner colour an engine only shimmers.
    void (*draw)(Aircraft&,Mat paint,int livery,int detail)=nullptr;
    V3 muzzle{}; // Right barrel, or the firing bore of a centreline gun.
    constexpr V3 gun(float side) const {return {muzzle.x,side*muzzle.y,muzzle.z};}
    V3 nose{}; // Pivot of the nose or tail leg, where the landing lamp does not sit on it.
    std::array<Propeller,2> props{};
    std::array<RGB,LiveryCount-1> coats{}; // Main colours of liveries 1 to 4, else the house colours.
    bool crew=true; // A pilot under a clear canopy.
};
extern const Fittings F22Fit,F15Fit,F16Fit,F35Fit,ScytheFit,NacreFit,SundogFit,A10Fit,SR71Fit,B2Fit,MustangFit,CorsairFit,ExtraFit,BeaverFit,JumboFit,ConcordeFit,HerculesFit,
    ShrikeFit,JesterFit,CumulusFit,UmbraFit,PetrelFit,HarrowFit,SolaceFit,WispFit,CoronaFit;

Aircraft aircraft(skyport::Craft craft,int livery,int detail);
const Fittings& fittings(skyport::Craft craft);
const Fittings& droneFittings(skyport::Craft craft);
const Fittings& helicopterFittings(skyport::Craft craft);
void drawDrone(Aircraft& out,skyport::Craft craft,Mat paint,int livery,int detail);
void drawHelicopter(Aircraft& out,skyport::Craft craft,Mat paint,int livery,int detail);
float propSpeed(skyport::Craft craft,float power);
// The hangar and the runway share the same model, livery and fittings.
RGB planeColor(skyport::Craft craft,int livery);
V3 pilotEye(skyport::Craft craft);
V3 wingTip(skyport::Craft craft);
V3 gearContact(skyport::Craft craft,float side,float stow);
Mesh planeCockpit(skyport::Craft craft,int livery); // With what the pilot sees of the own plane around it.
void f22(Aircraft& plane,Mat paint,int livery,int detail);
void f15(Aircraft& plane,Mat paint,int livery,int detail);
void f16(Aircraft& plane,Mat paint,int livery,int detail);
void f35(Aircraft& plane,Mat paint,int livery,int detail);
void scythe(Aircraft& plane,Mat paint,int livery,int detail);
void nacre(Aircraft& plane,Mat paint,int livery,int detail);
void sundog(Aircraft& plane,Mat paint,int livery,int detail);
void a10(Aircraft& plane,Mat paint,int livery,int detail);
void sr71(Aircraft& plane,Mat paint,int livery,int detail);
void b2(Aircraft& plane,Mat paint,int livery,int detail);
void mustang(Aircraft& plane,Mat paint,int livery,int detail);
void corsair(Aircraft& plane,Mat paint,int livery,int detail);
void extra(Aircraft& plane,Mat paint,int livery,int detail);
void beaver(Aircraft& plane,Mat paint,int livery,int detail);
void jumbo(Aircraft& plane,Mat paint,int livery,int detail);
void concorde(Aircraft& plane,Mat paint,int livery,int detail);
void hercules(Aircraft& plane,Mat paint,int livery,int detail);
void shrike(Aircraft& plane,Mat paint,int livery,int detail);
void jester(Aircraft& plane,Mat paint,int livery,int detail);
void cumulus(Aircraft& plane,Mat paint,int livery,int detail);
void umbra(Aircraft& plane,Mat paint,int livery,int detail);
void petrel(Aircraft& plane,Mat paint,int livery,int detail);
void harrow(Aircraft& plane,Mat paint,int livery,int detail);
void solace(Aircraft& plane,Mat paint,int livery,int detail);
void wisp(Aircraft& plane,Mat paint,int livery,int detail);
void corona(Aircraft& plane,Mat paint,int livery,int detail);
// Everything in place: gear folded from 0 to 1 and ducts tilted up by an angle.
Frame legFrame(const Aircraft::Leg& leg,float stow);
Frame ductFrame(const Aircraft::Fan& fan,float tilt);
Frame propFrame(const Aircraft::Prop& prop,float spin);
void rotorBlur(Geo hub,const Aircraft::Prop& prop,float power,V3 light);
// Work in the frame of the airframe on a part that turns about a hinge. The returned Geo is good until the next part.
Geo movingPart(Aircraft& plane,V3 pivot,V3 axis,Travel travel);
void mirrorPart(Aircraft& plane); // Copies the last part to port, with ailerons and rudders working the right way round.
void propeller(Geo hub,const Propeller& prop,int detail);
// Solid parts in the frame of the airframe. Those off the centre line stand for both sides.
std::span<const Footprint> solidParts(skyport::Craft craft);
// Turning blades inside a duct, drawn while somebody is near enough to see them.
void rotor(Geo hub,float radius,float angle);

// Every flight runs one closed loop: push back, taxi, take off on runway 3, circle over the harbour, land and return.
struct Airfield {
    struct Surfaces {float elevator=0,aileron=0,rudder=0,flap=0,brake=0;}; // Pull, roll right and yaw right are positive.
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
        Surfaces surfaces{};
        float spin=0; // Propeller angle, radians.
        float damage=0; // At one the engines fail and the airframe comes down.
        float wreck=0; // Seconds since a disabled aircraft hit the ground.
        bool climbing=false; // Off the profile after giving up a landing or lifting over an obstacle.
        float climb=0;       // Vertical speed while climbing away, m/s.
        float aside=0;       // To starboard of the line while a player passes, metres.
        int arounds=0;
        Frame frame(double ahead=0) const {return pose(p+velocity*float(ahead),yaw,pitch,roll);}
        bool airborne() const {return p.z>Shelf+.4f;}
    };
    struct Pilot;
    // What the player's plane leaves in the air behind it, for the last ten seconds.
    struct Wake {
        struct Mark {
            V3 p{},wing{};    // Between the wing tips, and from there to the starboard one.
            float vapor=0;    // Off the tips under load.
            float trail=0;    // Behind the engines high up, or the smoke of a stunt plane.
            float spray=0;    // Torn off open water below.
            float smoke=0;    // Off the tires as they spin up.
            float floor=0;
        };
        static constexpr float Step=.06f;
        std::array<Mark,160> marks{}; // A ring, the newest at head.
        int head=0,count=0;
        int serial=0;                // Of the newest mark, so that the same ones are drawn from one picture to the next.
        float clock=0;               // Since the newest mark.
        float boom=60,touch=60;      // Seconds since it broke the sound barrier and since the wheels met the ground.
        float force=0;               // How hard they did, or how hard the plane crashed.
        V3 spot{};                   // Where that was.
        bool grounded=true;
        static constexpr float Sound=340;
        void follow(const Pilot& pilot,const City& city,float dt);
    };
    // This flight responds to controls instead of running on the airport timetable.
    struct Pilot {
        Flight plane{},last{};
        bool active=false,grounded=true,stall=false,bankLimited=false;
        float throttle=0,bankRate=0,pitchRate=0,yawRate=0;
        float nitro=1,boost=0;
        bool spent=false;
        float brake=0,load=1,outside=0,impact=0; // Load is what the crew, the wing and the instruments feel, in g.
        float lift=1;  // What turns the flight path, in g. A game's tight loop at speed asks for far more than a load limit.
        V3 stick{};    // Roll, pitch and yaw as far as the hand has moved them.
        float aloft=0; // Seconds since the wheels left the ground.
        int startPad=-1; // Hold an airborne race start until the pilot flies away or enters.
        float protection=0; // Brief cover on returning from a shootdown. Firing ends it.
        float parked=0; // Seconds the brake has been held at a standstill, which then backs the plane up. Below zero it is still held from the landing.
        bool fresh=true; // The gas was let go since the landing, so a held flare is none.
        bool inReach=false,landing=false; // Lined up with a runway, and brought down onto it for a pilot who lets go.
        Wake wake{};
        static constexpr float Radius=11200,Ceiling=3600,Grace=5;
        static constexpr V2 Center{600,700};
        static float turnBank(const skyport::Airframe& type); // Steepest a full turn holds without a pull.
        static constexpr float PitchShare=.62f, BrakeGrab=5.2f, BrakeDrag=.00049f;
        static constexpr float ApproachPace=1.3f;
        static float airbrake(const skyport::Airframe& type,float ratio) {
            return type.hover ? 1.f : std::sqrt(type.agility)*smooth(ApproachPace,1.2f*ApproachPace,ratio);
        }
        static float pitchLimit(const skyport::Airframe& type,float ratio) {
            return radians(type.pitchRate)*smooth(.4f,1.f,ratio)*lerp(1.f,.8f,smooth(2.5f,5.5f,ratio));
        }
        // Full stick in normal flight. Recovery can draw on the remaining pitch authority.
        static float flightPitch(const skyport::Airframe& type,float ratio) {
            return PitchShare*pitchLimit(type,ratio);
        }
        static float rollLimit(const skyport::Airframe& type,float ratio,float load) {
            const float loaded=smooth(1,type.kind==skyport::Kind::Prop ? 3.f : type.pull,std::abs(load));
            return radians(type.rollRate)*smooth(.20f,.78f,ratio)*(1-type.rollLoss*loaded);
        }
        // On the ground the player's plane drives like a car in Taxi, runs up in LineUp, and rolls out in Away.
        bool taxiing() const {return grounded && plane.stage==Stage::Taxi;}
        bool wrecked(const City& city) const; // Hit something so hard that it burst into flames.
        bool sinking(const City& city) const; // Went into open water, and into nothing else.
        bool beyond() const {return len2(plane.p.xy()-Center)>Radius*Radius || plane.p.z>Ceiling;}
        Flight shown(float f) const; // This far from the last step to the newest.
        V2 stuntAxis{}; // Signed roll or pitch for a single drone rotation.
        float stuntTime=0; // Fraction completed, zero in level flight.
        bool stuntLatched=false; // Release the modifier or centre the stick for another.
        bool highAlpha=false; // The nose is free to pitch away from the flight path.
    };
    static Flight atStand(const skyport::Stand& stand);
    std::vector<Flight> flights,parked; // Scheduled traffic and the aircraft that stay at their gates.
    float clock=0;
    double time=0; // Seconds it has run, which also place the airships.
    explicit Airfield(bool busy=true); // Otherwise every flight still waits at its stand.
    // Cars are the ones that must never be run over.
    void tick(std::span<const V3> cars,float dt,const Flight* guest=nullptr,const City* city=nullptr); // The guest is a player in the air, who has right of way on the runway.
    // Keep to the airfield of a room's host, as it was this many seconds ago.
    void follow(Airfield host,std::span<const V3> cars,float age,const City* city=nullptr);
    // World solids and their velocities near a point.
    void solids(V3 near,std::vector<std::pair<Footprint,V3>>& out) const;
};
// The two airships, livery 0 and 1, share one long loop from the masts over the bay and the basin, half a round apart.
inline constexpr int Blimps=2;
Aircraft blimp(int livery,int detail);
Frame blimpFrame(int livery,double time);
void blimpLights(Mesh& out,const Frame& frame,V3 eye,double time);
Frame partFrame(const Aircraft::Part& part,const Airfield::Flight& flight);
float propPower(const Airfield::Flight& flight); // How hard its propellers seem to work, from the first blades to a full blur.
// Livery a stand's aircraft wears, by its index.
int standLivery(const skyport::Stand& stand);
// Strobes, landing lights, spinning blades and exhaust for one flight, drawn into the moving mesh.
// Lamps are too small to survive distance as geometry, so their glare holds a steady size on screen.
struct Glare {
    Mesh& out;
    const Frame& frame;
    V3 toward,across,rise;
    float range;
    Glare(Mesh& mesh,const Frame& body,V3 eye) : out(mesh),frame(body),toward(unit(eye-body.origin)),
        across(unit(cross(Up,toward),{1,0,0})),rise(cross(toward,across)),range(len(eye-body.origin)) {}
    void operator()(V3 p,float radius,float reach,RGB color,float power) const {
        const float r=std::max(radius,reach*range);
        const V3 center=frame.point(p)+toward*(r+.1f);
        for (int i=0;i<8;++i) {
            const V2 a=dir(Tau*i/8)*r,b=dir(Tau*(i+1)/8)*r;
            Geo{out}.tri(center,center+across*a.x+rise*a.y,center+across*b.x+rise*b.y,lit(color,power));
        }
    }
};
inline float blink(double time,double period) {
    return 1-smooth(.03f,.09f,float(std::abs(std::remainder(time,period))));
}
void flightLights(Mesh& out,std::vector<Lamp>& lamps,const City& city,const Airfield::Flight& flight,const Frame& frame,V3 eye,double time,bool exterior=true);
void planeInstruments(Mesh& mesh,const Airfield::Flight& plane,const Airfield::Pilot& pilot);
// Swept contact with scenery and traffic. The flight model handles runway touchdown separately.
bool planeStrike(const City& city,const Airfield& field,const Traffic& traffic,const Airfield::Flight& from,const Airfield::Flight& to);

} // namespace night

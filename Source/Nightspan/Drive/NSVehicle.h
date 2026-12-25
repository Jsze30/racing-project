#pragma once
#include "NSWorld.h"

namespace night {
constexpr float MetersPerFoot=.3048f;
constexpr float MetersPerMile=5280*MetersPerFoot;

enum class Model : std::uint8_t {
    Kestrel, Alba, Vesper, Halcyon, Kite, Wraith, P1, MissionS, SVJ,
    Gannet, Monarch, Relay, Peregrine, Caldera, Meridian, Tern, Parallax, Marlin, Aster, Brontide,
    Stingray, GoldWing
};
constexpr int ModelCount=int(Model::GoldWing)+1;
struct Spec {
    Model model=Model::Kestrel;
    std::string_view name{},description{};
    std::uint32_t color=0;
    bool bike=false,electric=false;
    float length=0,width=0,height=0,wheelbase=0,track=0,frontRadius=0,rearRadius=0;
    float mass=0,frontWeight=0,cg=0,frontRide=0,rearRide=0,frontBar=0,rearBar=0;
    float mu=0,slipRatio=0,frontSlip=0,rearSlip=0,drag=0,downforce=0;
    float driveFront=0,finalDrive=0,redline=0,idle=0,maxSpeed=0;
    constexpr float bikeSection(bool front) const {
        if (model==Model::GoldWing) return front ? .065f : .100f;
        return front ? .060f : .090f;
    }
    // Nominal front share under 0.7 g braking on level ground.
    constexpr float brakeBias() const {return frontWeight + .7f*cg/wheelbase;}
    std::array<float,9> ratios{}; // Forward gears from index 0, zero terminator if fewer than nine.
    std::array<float,5> torque{}; // Nm at normalized engine speed 0, .25, .5, .75, 1.
    V3 eye{};
    float rise=0, lift=0; // Throttle uptake and off-pedal deceleration.
    float nose=0; // Forward reach from the axle midpoint for the bumper camera.
    std::array<float,4> bumpers{}; // Nose and tail insets, then shoulder distances.
    std::uint32_t caliper=0;
    V3 head{}, stop{}; // Right-hand lamp sockets, mirror for the left side.
    V3 plate{}, tailpipe{};
    float outlet=0;
    std::string_view registration{};
    V3 panelCenter{}, panelHalf{}; // Optional dimensions for a separately modeled front lid.
    std::uint32_t company=0; // As in Handling.
};
const Spec& spec(Model model);
float failedRadius(const Spec& s,bool front);
float engineTorque(const Spec& s,float rpm);
struct Handling {
    static constexpr int Min=0, Max=200, Step=5, Default=100;
    static constexpr int AccelerationRow=0, BrakingRow=1, SteeringRow=2, CrashRow=3,
                         GripRow=4, StabilityRow=5, RollRow=6, Count=7;
    int acceleration=Default, braking=Default, steering=Default, crash=Default;
    int grip=Default, stability=Default, roll=Default;
    std::uint32_t company=0; // Among friends, one bit for each model they drive. Every car then has the best abilities of them all.

    struct Range {
        std::string_view label, key;
        int Handling::*value;
        float low, normal, high;
    };
    // 100 is the tuned road car, as heavy as the real one with more tire, brake
    // and engine to throw it around. The lower end keeps basic maneuverability
    // even at zero. Damage and stability assistance can be switched off.
    static constexpr std::array<Range,Count> ranges{{
        {"Acceleration", "Acceleration", &Handling::acceleration, .5f, 2.f, 3.2f},
        {"Braking", "Braking", &Handling::braking, .50f, 2.5f, 5.f},
        {"Steering", "Steering", &Handling::steering, .20f, 1.60f, 4.f},
        {"Crash damage", "CrashDamage", &Handling::crash, 0.f, 1.f, 4.f},
        {"Tire grip", "TireGrip", &Handling::grip, .72f, 1.f, 1.28f},
        {"Stability assist", "Stability", &Handling::stability, 0.f, 1.f, 2.f},
        {"Body roll", "BodyRoll", &Handling::roll, .35f, 1.f, 1.7f},
    }};
    int& at(int i) { return this->*ranges[i].value; }
    int at(int i) const { return this->*ranges[i].value; }
    float gain(int i) const {
        const auto& r=ranges[i];
        const float t=clamp(at(i)*.01f,0.f,2.f);
        return t<=1 ? lerp(r.low,r.normal,t) : lerp(r.normal,r.high,t-1);
    }
    bool operator==(const Handling&) const = default;
};
struct Controls {
    float steer=0,throttle=0,brake=0;
    bool handbrake=false,nitro=false,analog=false,lookBack=false,reset=false;
    float lookX=0,lookY=0; // Signed normalized camera demand.
    bool directional=false; // Keyboard pedals select direction after stopping.
    bool tilt=false; // Steer is how far a phone is turned, not a share of the car's lock.
    bool stick=false; // Steer is the plain way of a transmitter's stick.
};
struct Wheel {
    float spin=0,omega=0,travel=0,load=0,slip=0,slide=0,steer=0;
    bool contact=true;
};
struct Damage {
    // Local meters, +X forward and +Y to the right. A zero depth slot is unused.
    struct Dent {
        V2 center{},inward{};
        float depth=0,radius=0,scrape=0;
    };
    std::array<Dent,12> dents{};
    // Contact bursts can span many fixed steps and several solver passes.
    float quiet=1, priorLoss=0;
    void strike(const Spec& s,const Frame& body,V3 velocity,V2 arm,V2 inward,
                float closing,float deltaV,float slide,float span,float scale);
    void advance(const Spec& s,const Frame& body,V3 velocity,const City& city,float dt,
                 int road,float yawRate);
    std::array<float,4> wheel{}; // Alignment damage, normalized per corner.
    float powerLoss=0; // Fraction of usable drive torque lost.
    float heat=0, heatEnd=1; // Smoke grows into fire at the damaged end.
    float transmission(V2 lens) const {
        float crush=0;
        for (const auto& dent : dents) {
            if (dent.radius<=0) continue;
            const float weight=sat(1.f-len2(lens-dent.center)/(dent.radius*dent.radius));
            crush=std::max(crush,dent.depth*weight*weight);
        }
        return 1.f-smooth(.025f,.062f,crush);
    }
    bool failed(int i) const { return wheel[i]>=.90f; }
    static constexpr float panelLife=12.f;
    float hoodAge=-1, hoodYaw=0, hoodPitch=0, hoodRoll=0, hoodSpin=0;
    V3 hoodCenter{}, hoodVelocity{};
    bool detached() const { return hoodAge>=0; }
    static V3 hoodPivot(const Spec& s) {
        return s.panelHalf.x>0 ? s.panelCenter : V3{.326f*s.length,0,.526f*s.height};
    }
    Frame hood(const Spec& s) const {
        Frame f=pose(hoodCenter,hoodYaw,hoodPitch,hoodRoll);
        f.origin-=f.vector(hoodPivot(s));
        return f;
    }
    std::uint32_t revision=0;
};
struct Vehicle {
    static constexpr float ShiftHold=.35f; // Seconds locked in the new ratio after torque returns.
    Model model=Model::Kestrel;
    V3 p{},velocity{}; // Ground reference at the axle midpoint, in world axes.
    float yaw=0,pitch=0,roll=0,yawRate=0,pitchRate=0,rollRate=0;
    float heave=0,heaveRate=0,steerAngle=0,ax=0,ay=0;
    float driftTime=0; // The car drifts while this is above 0: from Space letting the tail go until the tires have bitten again. At most .6.
    float nitro=0,burn=0; // Charge left in the bottle, and how hard it burns now. Both from 0 to 1.
    bool spent=false; // The bottle ran dry while the button was held.
    float clean=0; // Seconds since this car last touched anything.
    float pushing=0; // Above 0 while the car leans on another one, and a moment longer.
    struct Earning { float drift=0,wake=0,air=0; } earning{}; // Nitro on its way into the bottle, and seconds in the air.
    float columnAngle=0,columnRate=0; // Filtered rack pose for the driver animation.
    float rpm=0,shiftTime=0,aero=0,skid=0,impact=0,accelDemand=0,brakeDemand=0;
    float crashDelta=0, scrapeSpeed=0; // Recent normal speed lost and tangential rubbing speed, m/s.
    V2 contactPoint{}, contactNormal{}; // Vehicle-local contact for fragments and sparks.
    float crashAge=1, crashSpeed=0, crashSlide=0;
    // Impact with the water starts the one-second immersion. The surface is at splashOrigin.z.
    bool overboard=false;
    float waterTime=-1;
    V3 splashOrigin{}, entryVelocity{};
    float exhaustPulse=0; // Exhaust flame envelope from sustained load, shifts and throttle changes.
    float crashScale=1; // Damage response at the instant of contact. Impulses remain physical.
    float regeneration=0; // Fraction of rated energy recovery delivered by the tires.
    int gear=1,road=-1; // -1 denotes reverse.
    bool parking=true,braking=false;
    std::array<Wheel,4> wheels{}; // Front left, front right, rear left, rear right. Bikes use 0 and 2.
    Damage damage{};
    // World XY arm from axle midpoint, unit normal into the player, m/s and contact width in meters.
    void strike(V2 arm,V2 inward,float closing,float deltaV,float slide,float span);
    bool shifting()const{return shiftTime>ShiftHold;}
    float speed()const{return dot(velocity.xy(),dir(yaw));}
    float kmh()const{return len(velocity.xy())*3.6f;}
    float mph()const{return len(velocity.xy())*(3600.f/MetersPerMile);}
    V2 travelHeading()const{return speed()>3.f ? unit(velocity.xy()) : dir(yaw);}
    // How far the tail hangs out, in radians. Positive when the nose points to the right of the path.
    float tail()const{const V2 nose=dir(yaw),path=velocity.xy(); return std::atan2(cross(path,nose),dot(path,nose));}
    // The ground datum stays on the selected deck while the body moves freely above it.
    float freeTime=-1,restTime=0;
    bool tumbling=false;
    V3 angularMomentum{};
    bool freeMotion() const {return freeTime>=0;}
    Frame body()const{return pose(p+Up*heave,yaw,pitch,roll);}
};
// What a hit by another car does to one: its change in velocity and spin, and how it landed.
struct Knock {
    V2 velocity{},arm{},normal{}; // World axes. The arm from the axle midpoint, the unit normal into the car.
    float spin=0,closing=0,slide=0;
    // One more right after it. The harder one says how they landed.
    void add(const Knock& next) {
        Knock sum=len2(next.velocity)>len2(velocity) ? next : *this;
        sum.velocity=velocity+next.velocity;
        sum.spin=spin+next.spin;
        *this=sum;
    }
};
void takeKnock(Vehicle& v,const Knock& knock); // One that was solved elsewhere.
V3 spinOf(const Vehicle& v); // Angular velocity in world axes.
void turnBody(Frame& b,V3 delta); // Rotate by a small vector of radians in world axes.
void storeAxes(Vehicle& v,const Frame& b,V3 omega);
void beginFlight(Vehicle& v,const Vehicle& previous,const City& city);
void advanceFlight(Vehicle& v,const City& city,const Controls& controls,float dt);
Vehicle spawnVehicle(Model model,const Spawn& where);
// Extra bite in corners once the steering setting passes the real car.
inline float streetBite(float rack) {
    return lerp(1.f,1.45f,sat((rack-1.f)/.6f));
}
constexpr float NitroSeconds=4.f; // How long a full bottle lasts.
float burnNitro(Vehicle& v,const Spec& s,bool held,float dt,bool grounded=true); // One step of the button. Returns the push it gives now.
float nitroPush(const Vehicle& v,const Spec& s); // Of the flame that burns, along the car.
constexpr float LoadFade=-.16f; // Exponent of a tire's friction over its share of the weight.
// Acceleration in m/s² that a grip of so many g on the level holds in a turn whose road falls toward the
// inside by this slope. The bank carries a part of the turn, and the turn presses the tires into the road.
// Downforce adds its own grip, in m/s², but unlike weight it does not pull the car down the bank.
inline float bankedGrip(float grip,float slope,float downforce=0) {
    return ((grip+slope)*Gravity+downforce*std::hypot(1.f,slope))/std::max(.25f,1.f-grip*slope);
}
// The same for a turn driven at the limit, where tires that carry twice the weight no longer grip twice as hard.
inline float bankedCorner(float grip,float slope,float downforce=0) {
    if (slope==0) return grip*Gravity+downforce;
    const float load=(1+slope*bankedGrip(grip,slope,downforce)/Gravity)/std::hypot(1.f,slope);
    const float fade=std::pow(std::max(.3f,load),LoadFade);
    return bankedGrip(grip*fade,slope,downforce*fade);
}
constexpr float WetGrip=.80f; // Share of dry grip left on soaked asphalt.
// What the vehicle can do on level open road in m/s²: held in a corner, on the
// brakes with drag, and at full throttle after drag. A corner can also be banked,
// with the slope falling toward its inside.
float cornerLimit(const Spec& s,const Handling& handling,float speed,float wet,float slope=0);
float leanLimit(const Spec& s,const Handling& handling,float speed,float wet,float slope=0); // The same, but as far as a rider really leans.
float brakeLimit(const Spec& s,const Handling& handling,float speed,float wet);
float driveLimit(const Spec& s,const Handling& handling,float speed,float wet);
float tiltTravel(float turned);
float stickSteer(const Spec& s,float speed,float pushed);
float tiltSteer(const Spec& s,const Handling& handling,float speed,float wet,float turned,float slope=0);
Spec tuned(const Spec& own,const Handling& handling); // The car as it drives with these settings.
void integrateVehicle(Vehicle& v,const Controls& controls,const City& city,float dt,float wet=1.f,const Handling& handling={});
void constrainVehicle(Vehicle& v,const City& city,V3 previous,float dt,std::vector<Breakage>* broken=nullptr); // Everything stands firm without a list.
struct TrafficCar {
    int id=0,road=-1,lane=0,next=-1;
    float s=0,speed=0,desired=0,yaw=0,pitch=0,steer=0,indicator=0,hold=0;
    bool forward=true,braking=false;
    V3 p{},velocity{};
    double travelMeters=0; // Longitudinal travel, continuous across connectors and stops.
    V3 stance{}; // Pitch, roll and height of the body on its springs, only out of the lane.
    struct { V3 p{},stance{}; float yaw=0,pitch=0,steer=0; double travelMeters=0; } previous{}; // Before the last step.
    std::uint32_t color=0;
    int style=0;
    // Connector traversal is owned by the traffic simulation.
    V3 start{},end{},c1{},c2{};
    float progress=0,arcLength=0;
    int node=-1;
    float yawRate=0;
    Damage damage{};
    float unseen=0;
    float yield=0; // Seconds left of giving way at the next junction.
    float pull=0; // Acceleration along the lane, m/s².
    // In a room one Mac drives each car: the host, or whoever ran into it, until it has come to rest.
    struct Link {
        int driver=0;     // That Mac's seat.
        double time=-1;   // Stamp of the newest state from there.
        double struck=-1; // When its driver's own car last hit this one.
        bool backing=false; // Out of its lane, but no longer sliding: on the way back.
        int then=-1;      // The exit after the next one.
        // What is left of the last correction: metres ahead along the lane, and off the pose.
        V3 ahead{},aheadRate{},drift{},driftRate{},twist{},twistRate{};
    } link{};
    static constexpr std::array<std::uint32_t,10> paints{ // The last one is for cabs.
        0xdeddd6,0x2b3741,0x953735,0x949994,0x223c57,0x274846,0xb4aca2,0x494749,0xebe8de,0xf5b32e
    };
    const Spec& chassis()const;
    bool flatAtMount(int mount) const {
        // The chassis model lays out each side rear first, left before right.
        constexpr int corners[]{2,0,3,1};
        return damage.failed(corners[mount]);
    }
    float halfLength()const;
    float halfWidth()const;
    float height()const;
    float mass()const;
    float gyration()const; // Radius of its yaw inertia.
};
V3 trafficStance(const City& city,const TrafficCar& car);
Frame trafficFrame(const City& city,const TrafficCar& car);
struct Race;
// What the last picture showed, through the lens and in a cockpit's mirror. Before the first one that is nothing.
struct Sight {
    struct Window {
        Frame eye{};
        float wide=0,tall=0,range=-1.e6f;
    } lens{},mirror{};
    bool sees(V3 center,float radius) const;
};
struct Traffic {
    static constexpr int Capacity=64; // Around one person.
    static constexpr int Crowd=4*Capacity; // Around everyone in a room.
    // Street cars come and go beyond the horizon and grow out of it. Any nearer, only where nobody looks.
    static constexpr float Horizon=540.f;
    static float scale(float distance) {return smooth(Horizon,Horizon-100,distance);}
    static bool around(const Vehicle& person,V3 p) {return len2(p-person.p)<=840.f*840.f;} // Farther away they are taken out.
    Sight sight{};
    void resolveContacts(const City& city,Vehicle& player,V3 previous,float dt,Race* grid=nullptr);
    std::vector<TrafficCar> cars;
    std::vector<Breakage> broken;
    std::vector<std::pair<Footprint,V3>> movers; // Solid parts of aircraft beside the player and their velocities.
    std::uint32_t seed=21977;
    int nextId=1;
    enum class Density : std::uint8_t { Off, Light, Moderate, Busy };
    Density density=Density::Moderate;
    // Friends whose streets this Mac fills as well, while it hosts a room.
    struct Guest {
        const Vehicle* car=nullptr;
        Sight sight{};
        Density density=Density::Off;
        int limit=0;
        bool fresh=false; // As populateNearby.
        const Course* course=nullptr; // Of the race they drive.
    };
    std::vector<Guest> guests{};
    int seat=0; // This Mac's place in the room. Zero drives the street.
    double clock=0; // The room's.
    int turn=0; // Whose street is next to get a car.
    float decisionClock=0;
    bool populateNearby=false; // A camera cut shows a new street, so cars may stand anywhere in it.
    void tick(const City& city,Vehicle& player,double time,float dt,int limit,V3 previousPlayer,Race* grid=nullptr);
    // The same for a guest, who only drives the cars they ran into.
    void follow(const City& city,Vehicle& player,double time,float dt,V3 previousPlayer,Race* grid);
    void hear(const City& city,TrafficCar state,double stamp); // A car as it was on the Mac that drives it.
    void own(); // Back to driving everything here.
    void clearAt(V3 p,float radius);
    // For a racer who resets: street cars that stand on the course within 60 m go, unless somebody else sees them or is close.
    void clearJam(const Course& course,const Vehicle& player,const Vehicle& racer);
};
bool makeRepairRoom(Vehicle& v, const Vehicle& previous, const City& city, const Traffic& traffic, bool& syncPose);
} // namespace night

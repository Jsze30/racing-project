#pragma once
#include "NSWorld.h"

namespace night {
constexpr float MetersPerFoot=.3048f;
constexpr float MetersPerMile=5280*MetersPerFoot;

enum class Model : std::uint8_t { Kestrel, Alba, Vesper, Halcyon, Kite, Wraith, P1, MissionS, SVJ };
constexpr int ModelCount=int(Model::SVJ)+1;
struct Spec {
    Model model=Model::Kestrel;
    std::string_view name{},description{};
    std::uint32_t color=0;
    bool bike=false,electric=false;
    float length=0,width=0,height=0,wheelbase=0,track=0,frontRadius=0,rearRadius=0;
    float mass=0,frontWeight=0,cg=0,frontRide=0,rearRide=0,frontBar=0,rearBar=0;
    float mu=0,slipRatio=0,frontSlip=0,rearSlip=0,drag=0,downforce=0;
    float driveFront=0,finalDrive=0,redline=0,idle=0,maxSpeed=0,brakeBias=0;
    std::array<float,9> ratios{}; // Forward gears from index 0, zero terminator if fewer than nine.
    std::array<float,5> torque{}; // Nm at normalized engine speed 0, .25, .5, .75, 1.
    V3 eye{};
};
const Spec& spec(Model model);
float failedRadius(const Spec& s,bool front);
struct Handling {
    static constexpr int Min=50, Max=200, Step=10, SteeringRow=2, CrashRow=3, Count=4;
    static constexpr int minimum(int i) { return i==CrashRow ? 0 : i==SteeringRow ? 20 : Min; }
    static constexpr int maximum(int i) { return i==CrashRow || i==SteeringRow ? 400 : Max; }
    static constexpr int step(int i) { return i==CrashRow ? 20 : Step; }
    int acceleration=140, braking=140, steering=140, crash=100;
    bool operator==(const Handling&) const = default;
};
struct Controls {
    float steer=0,throttle=0,brake=0;
    bool handbrake=false,analog=false,lookBack=false,reset=false;
    float lookX=0,lookY=0; // Signed normalized camera demand.
    bool directional=false; // Keyboard pedals select direction after stopping.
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
    std::array<float,4> wheel{}; // Alignment damage, normalized per corner.
    float powerLoss=0; // Fraction of usable drive torque lost.
    float heat=0, heatEnd=1; // Smoke grows into fire at the damaged end.
    bool failed(int i) const { return wheel[i]>=.90f; }
    static constexpr float panelLife=12.f;
    float hoodAge=-1, hoodYaw=0, hoodPitch=0, hoodRoll=0, hoodSpin=0;
    V3 hoodCenter{}, hoodVelocity{};
    bool detached() const { return hoodAge>=0; }
    static V3 hoodPivot(const Spec& s) { return {.326f*s.length, 0, .526f*s.height}; }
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
    float columnAngle=0,columnRate=0; // Filtered rack pose for the driver animation.
    float rpm=0,shiftTime=0,aero=0,skid=0,impact=0,accelDemand=0,brakeDemand=0;
    float crashDelta=0, scrapeSpeed=0; // Recent normal speed lost and tangential rubbing speed, m/s.
    V2 contactPoint{}, contactNormal{}; // Vehicle-local contact for fragments and sparks.
    float crashAge=1, crashSpeed=0, crashSlide=0;
    float exhaustPulse=0; // Brief ignition at the exhaust after a loaded shift or throttle change.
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
    Frame body()const{return pose(p+Up*heave,yaw,pitch,roll);}
};
Vehicle spawnVehicle(Model model,const Spawn& where);
void integrateVehicle(Vehicle& v,const Controls& controls,const City& city,float dt,float wet=1.f,const Handling& handling={});
void constrainVehicle(Vehicle& v,const City& city,V3 previous,float dt);
struct TrafficCar {
    int id=0,road=-1,lane=0,next=-1;
    float s=0,speed=0,desired=0,yaw=0,pitch=0,steer=0,indicator=0,hold=0;
    bool forward=true,braking=false;
    V3 p{},velocity{};
    double travelMeters=0; // Longitudinal travel, continuous across connectors and stops.
    std::uint32_t color=0;
    int style=0;
    // Connector traversal is owned by the traffic simulation.
    V3 start{},end{},c1{},c2{};
    float progress=0,arcLength=0;
    int node=-1;
    float yawRate=0;
    float halfLength()const;
    float halfWidth()const;
    float height()const;
    float mass()const;
};
struct Traffic {
    static constexpr int Capacity=32;
    void resolveContacts(const City& city,Vehicle& player,V3 previous,const V3* previousCars,float dt);
    std::vector<TrafficCar> cars;
    std::vector<Breakage> broken;
    std::uint32_t seed=21977;
    int nextId=1;
    float decisionClock=0;
    void tick(const City& city,Vehicle& player,double time,float dt,int limit,V3 previousPlayer);
    void clearAt(V3 p,float radius);
};
} // namespace night

#pragma once
#include "NSWorld.h"

namespace night {
constexpr float MetersPerFoot=.3048f;
constexpr float MetersPerMile=5280*MetersPerFoot;

enum class Model : std::uint8_t { Kestrel, Alba, Vesper, Halcyon, Kite, Wraith };
constexpr int ModelCount=6;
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
struct Controls {
    float steer=0,throttle=0,brake=0;
    bool handbrake=false,analog=false,lookBack=false,reset=false;
    float lookX=0,lookY=0; // Signed normalized camera demand.
};
struct Wheel {
    float spin=0,omega=0,travel=0,load=0,slip=0,slide=0,steer=0;
    bool contact=true;
};
struct Vehicle {
    static constexpr float ShiftHold=.35f; // Seconds locked in the new ratio after torque returns.
    Model model=Model::Kestrel;
    V3 p{},velocity{}; // Ground reference at the axle midpoint, in world axes.
    float yaw=0,pitch=0,roll=0,yawRate=0,pitchRate=0,rollRate=0;
    float heave=0,heaveRate=0,steerAngle=0,ax=0,ay=0;
    float rpm=0,shiftTime=0,aero=0,skid=0,impact=0,accelDemand=0,brakeDemand=0;
    float regeneration=0; // Fraction of rated energy recovery delivered by the tires.
    int gear=1,road=-1; // -1 denotes reverse.
    bool parking=true,braking=false;
    std::array<Wheel,4> wheels{}; // Front left, front right, rear left, rear right. Bikes use 0 and 2.
    bool shifting()const{return shiftTime>ShiftHold;}
    float speed()const{return dot(velocity.xy(),dir(yaw));}
    float kmh()const{return len(velocity.xy())*3.6f;}
    float mph()const{return len(velocity.xy())*(3600.f/MetersPerMile);}
    V2 travelHeading()const{return speed()>3.f ? unit(velocity.xy()) : dir(yaw);}
    Frame body()const{return pose(p+Up*heave,yaw,pitch,roll);}
};
Vehicle spawnVehicle(Model model,const Spawn& where);
void integrateVehicle(Vehicle& v,const Controls& controls,const City& city,float dt,float wet=1.f);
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
};
struct Traffic {
    std::vector<TrafficCar> cars;
    std::uint32_t seed=21977;
    int nextId=1;
    float decisionClock=0;
    void tick(const City& city,Vehicle& player,double time,float dt,int limit);
    void clearAt(V3 p,float radius);
};
} // namespace night

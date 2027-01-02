#pragma once
#include "NSWorld.h"
#include <span>

namespace night {
constexpr float MetersPerFoot=.3048f;
constexpr float MetersPerMile=5280*MetersPerFoot;

enum class Model : std::uint8_t {
    Kestrel, Alba, Vesper, Halcyon, Kite, Wraith, P1, MissionS, SVJ,
    Gannet, Monarch, Relay, Peregrine, Caldera, Meridian, Tern, Parallax, Marlin, Aster, Brontide,
    Stingray, GoldWing,
    Chiron, Jesko, Huayra, LaFerrari, Nevera, Valkyrie, AMGOne, McLarenF1, Revuelto, FordGT, GT3RS, F40, GTR, LFA,
    H2R, Panigale, M1000RR, R1M, Fireblade, RSV4, GSXR, Hayabusa, ZX14, SuperDuke, Streetfighter, SpeedTriple,
    Brutale, Ego, Lightning, H2SX, Diavel, Rocket, S1000XR, SuperAdventure,
    Civic, RAV4, Model3, Vale, Alder, Headland
};
constexpr int ModelCount=int(Model::Headland)+1;
constexpr int FinishCount=7;
constexpr bool everyday(Model model) {return model>=Model::Civic && model<=Model::Headland;}
struct Spec {
    Model model=Model::Kestrel;
    std::string_view name{},description{},category{};
    bool real=false;
    std::uint32_t color=0;
    bool bike=false,electric=false;
    float length=0,width=0,height=0,wheelbase=0,track=0,frontRadius=0,rearRadius=0;
    float mass=0,frontWeight=0,cg=0,frontRide=0,rearRide=0,frontBar=0,rearBar=0;
    float mu=0,slipRatio=0,frontSlip=0,rearSlip=0,drag=0,downforce=0;
    float driveFront=0,finalDrive=0,redline=0,idle=0,maxSpeed=0;
    float reverseRatio=0,reverseSpeed=0; // Positive reduction, optional speed limit in m/s.
    constexpr bool cvt() const {return model==Model::Civic || model==Model::Vale || model==Model::Alder;}
    constexpr bool gentleReverse(int gear) const {return gear<0 && everyday(model);}
    constexpr float droop(bool front=true) const {
        return bike ? .30f*(front ? bikeTravel.x : bikeTravel.y) : everyday(model) ? .115f : .090f;
    }
    constexpr float compression(bool front=true) const {
        return bike ? .70f*(front ? bikeTravel.x : bikeTravel.y) : everyday(model) ? .115f : .085f;
    }
    constexpr float bikeSection(bool front) const {
        if (seatHeight>0) return .5f*(front ? tireWidths.x : tireWidths.y);
        if (model==Model::GoldWing) return front ? .065f : .100f;
        return front ? .060f : .090f;
    }
    constexpr bool rimBrakes() const {
        return model==Model::Wraith || model==Model::Marlin || model==Model::Aster;
    }
    // The rotating disc and the fixed caliper share this outer radius.
    constexpr float brakeDiscRadius(bool front) const {
        const float radius=front ? frontRadius : rearRadius;
        if (rimBrakes()) return .62f*radius;
        if (bike) return front ? .155f : .115f;
        if (model==Model::McLarenF1) return front ? .166f : .1525f;
        if (model==Model::Civic) return front ? .141f : .130f;
        if (model==Model::RAV4) return front ? .1525f : .1405f;
        if (model==Model::Model3) return front ? .160f : .1675f;
        if (model==Model::Vale) return front ? .153f : .142f;
        if (model==Model::Alder) return front ? .147f : .137f;
        if (model==Model::Headland) return .165f;
        return .56f*radius;
    }
    // Nominal front share under 0.7 g braking on level ground.
    constexpr float brakeBias() const {return frontWeight + .7f*cg/wheelbase;}
    std::array<float,9> ratios{}; // Forward gears from index 0, zero terminator if fewer than nine.
    float gearRatio(int gear) const {
        return gear<0 && reverseRatio>0 ? reverseRatio : ratios[std::max(0,gear-1)];
    }
    float reverseLimit() const {
        if (reverseSpeed>0) return reverseSpeed;
        if (bike) return (electric ? 15.f : 10.f)*MetersPerMile/3600.f;
        if (reverseRatio==0) return (electric ? 25.f : 23.f)*MetersPerMile/3600.f;
        const float wheelRate=driveFront/frontRadius+(1.f-driveFront)/rearRadius;
        return redline*Tau/(60.f*reverseRatio*finalDrive*wheelRate);
    }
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
    float seatHeight=0; // Motorcycle seat above the ground, meters.
    V2 tireWidths{.120f,.180f}; // Front and rear tire sections in meters.
    V2 bikeTravel{}; // Total front and rear suspension stroke in meters, including 30% sag.
    float bikeLean=0,bikeRollRate=0; // Clearance angle and roll rate at road speed, radians and rad/s.
};
const Spec& spec(Model model);
float failedRadius(const Spec& s,bool front);
struct Damage;
float rollingRadius(const Spec& s,const Damage& d,int i); // What a corner stands on: the tire, a flat one, or the bare hub.
float engineTorque(const Spec& s,float rpm);
struct Handling {
    static constexpr int Min=0, Max=200, Step=5, Default=100;
    static constexpr int AccelerationRow=0, BrakingRow=1, SteeringRow=2, CrashRow=3,
                         GripRow=4, StabilityRow=5, RollRow=6, Count=7;
    int acceleration=Default, braking=Default, steering=Default, crash=Default;
    int grip=Default, stability=Default, roll=Default;
    float tread=1; // What worn tires leave of the grip.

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
    float gain(int i, float center) const {
        const auto& r=ranges[i];
        const float t=clamp(at(i)*.01f,0.f,2.f);
        return (t<=1 ? lerp(r.low,center,t) : lerp(center,r.high,t-1))*(i==GripRow ? tread : 1.f);
    }
    float gain(int i) const {return gain(i,ranges[i].normal);}
    float gain(int i, const Spec& s, int gear=1) const {
        // All cars share the road tune. Keep the gentler parking pedals in D.
        if (s.bike && gear<0) return gain(i);
        if (i==AccelerationRow) return gain(i,s.gentleReverse(gear) ? 1.f : 1.4f);
        if (i==BrakingRow) return gain(i,s.gentleReverse(gear) ? 1.f : 1.5f);
        return gain(i);
    }
    bool operator==(const Handling&) const = default;
};

// Keep the rider and the visible race bikes on the same roll response.
constexpr float BikeLeanPace=1.5f;
constexpr float riderPace(float speed) {
    return lerp(1.f,BikeLeanPace,smooth(3.1f,7.5f,speed));
}
inline float bikeTargetRollRate(const Spec& s,float speed,float steering,float error) {
    const float quick=riderPace(speed)*std::sqrt(steering/Handling::ranges[Handling::SteeringRow].normal);
    const float limit=s.bikeRollRate*quick*lerp(1.f,.82f,smooth(20.f,65.f,speed));
    return clamp(12.f*quick*error,-limit,limit);
}

struct Controls {
    float steer=0,throttle=0,brake=0;
    bool handbrake=false,nitro=false,analog=false,lookBack=false,reset=false;
    float lookX=0,lookY=0; // Signed normalized camera demand.
    bool directional=false; // The pedals select direction after stopping.
    bool tilt=false; // Steer is how far a phone is turned, not a share of the car's lock.
    bool stick=false; // Steer is the plain way of a transmitter's stick.
    bool pad=false,pressed=false; // Steer is the way of a controller's stick, and the thumb on it presses it.
    float pitch=0,rudder=0; // Positive to pull up or lean back on a bike. Positive rudder yaws right.
    bool gasTrigger=false,gasStick=false; // Live analog gas sources, including a real sample at rest.
    bool burnout=false; // Both pedals held together near a stop, before release smoothing.
    float launch=0; // Brief 0..1 request from a quick analog stroke.
    bool takeoff=false; // Full power for a plane that taxis.
    bool fire=false;
};
struct Wheel {
    float spin=0,omega=0,travel=0,load=0,slip=0,slide=0,steer=0;
    bool contact=true,rough=false; // Rough is a curb with its walk, grass or gravel.
};
struct Damage {
    // Local meters, +X forward and +Y to the right. A zero depth slot is unused.
    struct Dent {
        V2 center{},inward{};
        float depth=0,radius=0,scrape=0;
    };
    std::array<Dent,12> dents{};
    // What one crash throws about: sparks, dust and shards. They come to rest on the road and lie there for a while.
    struct Burst {
        static constexpr float Life=32.f, ExplosionLife=1.6f; // The flames of an explosion. Its scorch stays as long as the rest.
        V3 at{},velocity{}; // World axes. Where the two met, and the car's speed right after.
        V2 out{},slope{};   // Unit, away from what it hit, and the grade of the road.
        float ground=0,force=0,age=Life; // Force is the speed lost, m/s.
        std::uint32_t seed=0;
        bool head=false,stop=false,window=false; // Whose glass is on the road.
        bool radiator=false; // It boils dry in Life seconds.
        bool explosion=false,fresh=false; // Fresh until it has thrown whatever stands around it.
    };
    // Every vehicle this near to an explosion is thrown, in meters. The dust, the flash and the embers before it reach as far.
    static constexpr float BlastRadius=16.f;
    std::array<Burst,4> bursts{};
    // Contact bursts can span many fixed steps and several solver passes.
    float quiet=1, priorLoss=0;
    bool record(const Dent& hit); // Whether it shows next to the dents there are.
    void strike(const Spec& s,const Frame& body,V3 velocity,V2 arm,V2 inward,
                float closing,float deltaV,float slide,float span,float scale);
    void follow(Damage told,const Spec& s,const Frame& body,V3 velocity); // Takes over what another Mac has solved.
    void advance(const Spec& s,const Frame& body,V3 velocity,const City& city,float dt,
                 int road,float yawRate);
    std::array<float,4> wheel{}; // Alignment damage, normalized per corner.
    float worn=0; // Rubber scrubbed off by burnouts and slides. The first bit of it costs nothing, and at 1 a tire bursts.
    float tread() const { return 1.f-.35f*smooth(.12f,1.f,worn); }
    float powerLoss=0; // Fraction of usable drive torque lost.
    float heat=0, heatEnd=1; // Smoke grows into fire at the damaged end.
    static constexpr float FireHeat=.7f;
    static constexpr std::uint16_t FireTicks=std::uint16_t(10.f/FixedDt+.5f);
    std::uint16_t fireTicks=0;
    float fuse() const { return onFire() ? smooth(float(FireTicks)-4.f/FixedDt,FireTicks,fireTicks) : 0.f; } // The last four seconds, from 0 to 1.
    bool exploded() const { return powerLoss==1.f; } // An impact alone costs at most .9.
    bool onFire() const { return heat>=FireHeat && !exploded(); }
    bool stalled() const { return heat>=.82f || exploded(); }
    void ignite(float end);
    void explode(const Spec& s,const Frame& body,V3 velocity);
    void restoreDrive() {
        wheel={};
        worn=powerLoss=heat=0;
        fireTicks=0;
    }
    static constexpr float WindowDepth=.105f; // Side and rear glass crumbles over a dent this deep.
    static float darkness(float crush) { return smooth(.038f,.085f,crush); } // Of a lamp bent this far.
    float crush(V2 p) const {
        float most=0;
        for (const auto& dent : dents) {
            if (dent.radius<=0) continue;
            const float weight=sat(1.f-len2(p-dent.center)/(dent.radius*dent.radius));
            most=std::max(most,dent.depth*weight*weight);
        }
        return most;
    }
    float transmission(V2 lens) const { return 1.f-darkness(crush(lens)); }
    bool mirrorBroken(const Spec& s,int side) const {
        for (const Dent& dent:dents)
            if (dent.radius>0 && dent.depth>.06f && dent.center.y*side>.3f*s.width && std::abs(dent.center.x)<.38f*s.length) return true;
        return false;
    }
    // How a wheel stands on a bent axle, for the eye: pushed back, toed out, with its top leaning in.
    Frame lame(V2 hub,int i) const {
        const float bend=revision ? std::max(smooth(.05f,.24f,crush(hub)),smooth(.6f,.95f,wheel[i])) : 0.f, side=hub.y>0 ? 1.f : -1.f;
        return pose({-.04f*bend*(hub.x>0 ? 1.f : -1.f),0,0},(hub.x>0 ? .16f : .07f)*side*bend,0,-.17f*side*bend);
    }
    bool failed(int i) const { return wheel[i]>=.90f; }
    bool lost(int i) const { return wheel[i]>=1.f; } // Broken off.
    static constexpr float Lasting=13.9f; // The speed a crash has to take, in m/s, before it costs steering or power.
    void bend(int i,float into,float crashScale); // A wheel that hit a curb sideways this fast.
    // Parts that break off, in the order of the messages. Then each one flies, lands and lies on the road for a while.
    enum Part { Hood, Nose, Tail, Corner, Parts=Corner+4 }; // Nose and tail are the bumpers, and each corner has a wheel.
    struct Loose {
        static constexpr float Life=30.f;
        float hang=0; // Before that: how loose it is, 1 lets go. The sign of a bumper says which end dropped.
        float age=-1,yaw=0,pitch=0,roll=0,spin=0;
        V3 center{},velocity{};
        Frame frame() const { return pose(center,yaw,pitch,roll); } // The axle of a wheel is its Z.
    };
    std::array<Loose,Parts> loose{};
    bool detached(int part=Hood) const { return loose[part].age>=0; }
    bool lying(int part) const { return detached(part) && loose[part].age<Loose::Life; }
    bool open() const { return detached() || loose[Hood].hang!=0; } // The engine bay shows.
    // A bumper is everything ahead of the wheel arch and below the lamps.
    static V2 bumperEdge(const Spec& s,int part) {
        const bool front=part==Nose;
        return {std::min(.5f*s.wheelbase+(front ? s.frontRadius : s.rearRadius),.5f*s.length-.25f),(front ? s.head : s.stop).z-.07f};
    }
    static V3 pivot(const Spec& s,int part) {
        if (part>=Corner) {
            const int i=part-Corner;
            return {(i<2 ? .5f : -.5f)*s.wheelbase,(i%2 ? .5f : -.5f)*s.track,i<2 ? s.frontRadius : s.rearRadius};
        }
        if (part!=Hood) return {(part==Nose ? 1.f : -1.f)*(.5f*s.length-.20f),0,.5f*bumperEdge(s,part).y+.06f};
        return s.panelHalf.x>0 ? s.panelCenter : V3{.326f*s.length,0,.526f*s.height};
    }
    Frame panel(const Spec& s,int part) const {
        Frame f=loose[part].frame();
        if (part>=Corner) return {f.origin,f.x,f.z,-f.y};
        f.origin-=f.vector(pivot(s,part));
        return f;
    }
    std::uint32_t revision=0;
    bool live() const { return revision || std::any_of(bursts.begin(),bursts.end(),[](const Burst& b) { return b.age<Burst::Life; }); }
    void repair() {
        const auto lying=bursts;
        *this={};
        bursts=lying; // Keep shards and the scorch where they are, but stop steam at the restored radiator.
        for (auto& burst:bursts) {
            if (burst.explosion && burst.age<Burst::ExplosionLife) burst={};
            else burst.radiator=false;
        }
    }
};
// Whoever rides a motorcycle, once it has thrown them off. In the saddle it carries them.
struct Rider {
    static constexpr int Joints=15,Parts=13;
    using Pose=std::array<V3,Joints>; // Hips, shoulders, head, elbows, wrists, knees, ankles and toes. Left before right, in the world.
    Pose at{},velocity{};
    V3 blow{}; // Speed that the motorcycle just lost and they have not yet.
    float time=-1,down=-1,rest=0; // Seconds since the throw, since they first touched something, and of lying still.
    float struck=0,landed=0; // The hardest blow so far by a vehicle, and to the trunk or head by anything, in m/s.
    float floor=0; // Height of the ground below.
    int road=-1;
    bool free=false; // The gas was let go since.
    V2 sway{},swayRate{}; // Rider lean and impact response, forward and right in radians.
    float foot=0; // How far one foot is down at a stop, up to 1. The left one is negative.
    bool off()const{return time>=0;}
    bool loose()const{return off() || foot!=0 || len2(sway)>0;} // Not in the usual pose.
    bool done(bool hurry)const{return rest>(hurry ? .3f : .6f) || time>(hurry ? 1.6f : 3.f);} // Time to get back on.
};
// A crash that takes a vehicle out of a race or Chase, by one rule for the player, friends and computer drivers.
// Until then it drives as new: dents only show, and are gone when it is back on the road.
struct Wreck {
    static constexpr float Blow=Damage::Lasting; // The speed one crash has to take from it, in m/s.
    static constexpr float Scene=1.5f;   // Seconds from the crash until it is back on the road.
    static constexpr float Shield=2.f;  // Seconds it flashes there. Nothing hits it, and it hits nothing.
    static constexpr float Carry=.6f;   // How much of its speed before the crash it has again, if the next corner allows that.
    static constexpr float Slow=.4f;   // The pace of the player's own view of it.
    static constexpr float Blame=2.f;   // Seconds in which a touch by another racer still is the cause.
    static constexpr float Curb=6.f;    // The sideways speed into a curb that ends it, in m/s, but only if
    static constexpr float Shoved=1.f;  // another racer pushed it there within so many seconds.
    enum : int { Nobody=-2, Player=-1 }; // Who did it. Every other number is a place in Race::rivals.
    float time=-1;   // Since the crash. Below zero while it drives.
    float shield=0;  // Seconds of flashing left.
    float speed=0;   // Before the crash.
    float place=0;   // The distance on the course where it happened.
    float blow=0;    // The speed that the crash of this moment has taken so far.
    float touched=60;// Seconds since another racer last hit it, and who that was.
    int by=Nobody;
    int count=0;     // In this event.
    bool out() const {return time>=0;}
    bool shielded() const {return shield>0;}
    bool drawn() const {return std::fmod(shield,.25f)<.15f;} // It flashes four times a second.
    bool safe() const {return out() || shielded();} // Cannot be caught, nor wrecked again.
    float back() const {return out() ? Scene-time : 0.f;} // Seconds until it is on the road again.
    int cause() const {return touched<Blame ? by : int(Nobody);}
    void hit(float delta,float closing,float slide,int who); // One contact, on the car that takes it. NSCollision.cpp
    void curb(float into) {if (touched<Shoved && into>=Curb) blow=std::max(blow,Blow);}
    float carried(float most) const {return std::min(Carry*speed,most);} // The speed to go on with, below what the way ahead allows.
};
struct TrafficCar;
// The outside of a vehicle as a map of its upper and lower side, seen from above. Each cell already reaches a hand's
// breadth further than the metal, about as far as the skin lies from a joint.
struct Silhouette {
    static constexpr int Along=34,Across=18;
    V2 half{}; // Of the whole map, around the axle midpoint.
    std::array<std::array<V2,Across>,Along> cells{}; // Bottom and top in meters. Empty where the bottom is above the top.
    bool holds(int i,int j,float z,float room) const {
        if (i<0 || j<0 || i>=Along || j>=Across) return false;
        const V2 c=cells[std::size_t(i)][std::size_t(j)];
        return c.x<=c.y && z>c.x-room && z<c.y+room;
    }
};
const Silhouette& silhouette(Model model); // Both are made once, in some milliseconds. Passersby asks for all of them while the city loads.
const Silhouette& silhouette(const TrafficCar& car);
// A vehicle that bodies can meet during one step, where it is at the end of it.
struct Shell {
    const Silhouette* shape=nullptr;
    Frame at{};
    V3 velocity{},spin{};
    V3 push{}; // What all bodies together gave it, in kg m/s.
    V3 velocityAt(V3 p) const {return velocity+cross(spin,p-at.origin);}
    float meets(V3 p,float radius,V3& out) const; // How deep it lies inside, and the shortest way out in the world.
};
struct Vehicle {
    static constexpr float ShiftHold=.35f; // Seconds locked in the new ratio after torque returns.
    Model model=Model::Kestrel;
    V3 p{},velocity{}; // Ground reference at the axle midpoint, in world axes.
    float yaw=0,pitch=0,roll=0,yawRate=0,pitchRate=0,rollRate=0;
    float heave=0,heaveRate=0,steerAngle=0,ax=0,ay=0;
    float strain=0; // How long the rider has leaned a motorcycle beyond its tires' limit, or the steering that a car's weight has followed so far, -1 to 1.
    float eased=0; // How far a car's weight has settled since the gas was let go, from 0 to 1. It turns tighter then.
    float warmth=0; // Of the driven tires after a burnout, up to 1. They push harder off the line.
    float driftTime=0; // The car drifts while this is above 0: from Space letting the tail go until the tires have bitten again. At most .6.
    float nitro=0,burn=0; // Charge left in the bottle, and how hard it burns now. Both from 0 to 1.
    bool spent=false; // The bottle ran dry while the button was held.
    float clean=0; // Seconds since this car last touched anything.
    float pushing=0; // Above 0 while the car leans on another one, and a moment longer.
    float pressed=0; // How hard the car has leaned on a rail or wall in the last seconds, as the speed that took, m/s.
    struct Earning { float drift=0,wake=0,air=0,rise=0; V3 from{}; int rings=0; } earning{}; // Nitro on its way into the bottle, and the jump so far.
    struct Flown { float time=0,rise=0,distance=0; int rings=0; } flown{}; // The last jump that ended well, for the instruments. Moment::Air says when.
    float columnAngle=0,columnRate=0; // Filtered rack pose for the driver animation.
    float rpm=0,shiftTime=0,aero=0,skid=0,impact=0,accelDemand=0,brakeDemand=0;
    float crashDelta=0, scrapeSpeed=0; // Recent normal speed lost and tangential rubbing speed, m/s.
    V2 contactPoint{}, contactNormal{}; // Vehicle-local contact for fragments and sparks.
    float crashAge=1, crashSpeed=0, crashSlide=0;
    float blast=0; // How hard an explosion nearby shakes the driver, fading from 1.
    // Impact with the water starts the one-second immersion. The surface is at splashOrigin.z.
    bool overboard=false;
    float waterTime=-1;
    V3 splashOrigin{}, entryVelocity{};
    float exhaustPulse=0; // Exhaust flame envelope from sustained load, shifts and throttle changes.
    float crashScale=1; // Damage response at the instant of contact. Impulses remain physical.
    float harm(float closing) const; // The same for a blow this fast. A stunt park forgives touches, not crashes.
    float regeneration=0; // Fraction of rated energy recovery delivered by the tires.
    int gear=1,road=-1; // -1 denotes reverse.
    bool parking=true,braking=false;
    std::array<Wheel,4> wheels{}; // Front left, front right, rear left, rear right. Bikes use 0 and 2.
    Damage damage{};
    // World XY arm from axle midpoint, unit normal into the player, m/s and contact width in meters.
    void strike(V2 arm,V2 inward,float closing,float deltaV,float slide,float span);
    void fadeImpact(float dt);
    bool shifting()const{return shiftTime>ShiftHold;}
    int track=-1; // Which of the park's tracks carries it, metres along that and to the right of its middle.
    static constexpr int Cage=1000; // The walls and the roof of the park do, instead of a track.
    float trackAt=0,trackSide=0,trackLean=0;
    V3 trackTurn{}; float trackGap=0; // What is left of the attitude and the height that it came down with.
    bool onLoop()const{return track>=0;}
    float speed()const{return onLoop() ? dot(velocity,body().x) : dot(velocity.xy(),dir(yaw));}
    float groundSpeed()const{return onLoop() ? len(velocity) : len(velocity.xy());}
    float kmh()const{return groundSpeed()*3.6f;}
    float mph()const{return groundSpeed()*(3600.f/MetersPerMile);}
    V2 travelHeading()const{return speed()>3.f ? unit(velocity.xy()) : dir(yaw);}
    // How far the tail hangs out, in radians. Positive when the nose points to the right of the path.
    float tail()const{if(onLoop())return 0; const V2 nose=dir(yaw),path=velocity.xy(); return std::atan2(cross(path,nose),dot(path,nose));}
    // The ground datum stays on the selected deck while the body moves freely above it.
    float freeTime=-1,restTime=0;
    bool tumbling=false;
    bool netted=false; // Thrown back by the net of a park, until it is down again.
    float barrel=0; // Left of the roll that a twisted ramp has begun, in radians. Positive goes to the right.
    bool turned=false; // The driver has turned it by hand in this flight.
    bool aimedJump=false; // A powered transfer has to reach a fixed stretch of motorway.
    V3 angularMomentum{};
    Wreck wreck{}; // Only in a race or Chase.
    Rider rider{}; // A motorcycle that tumbles or falls into the water has lost them.
    bool spilled() const {return tumbling && !(rider.off() ? rider.done(true) : restTime>.3f || freeTime>5.5f);} // Still sliding or rolling, so nobody can drive on.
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
V2 bodyKick(const Spec& s,V2 f,float height,V2 delta); // What a blow this far above the mass center does to the pitch and roll rates.
// A tire rolls up a curb, but one that slides into it sideways is held at the ground while the body goes on. That takes
// speed, tips the car over the held wheels (a roll rate) and can bend them. Reports whether wheel i is held in this step.
bool catchCurb(const City& city,const Spec& s,V3 p,float yaw,int road,V2 velocity,float yawRate,int i,float dt,Knock& knock,float& tip);
V3 spinOf(const Vehicle& v); // Angular velocity in world axes.
void turnBody(Frame& b,V3 delta); // Rotate by a small vector of radians in world axes.
void storeAxes(Vehicle& v,const Frame& b,V3 omega);
void startTumble(Vehicle& v);
constexpr float JumpGravity=2.4f*Gravity; // Cars and bikes after takeoff, before the wheels carry any load.
void beginFlight(Vehicle& v,const Vehicle& previous,const City& city);
void advanceFlight(Vehicle& v,const City& city,const Controls& controls,float dt);
void catchNet(Vehicle& v,V3 previous); // Nobody leaves a stunt park except through its gate.
bool wreckStep(Vehicle& v,float place,bool crowded,float dt); // Once per step, after the contacts: starts a wreck and counts its times. True when it has to go back on the road. A shield lasts while it is crowded, inside of another car. NSCollision.cpp
void goOn(Vehicle& v,const Wreck& after,float most); // Sets a new vehicle on the road rolling and flashing after that wreck. NSCollision.cpp
bool wrecks(const Vehicle& v); // Whether what has just happened to it takes it out: a hard blow, a roll, a rider thrown off, a fall or the water. NSCollision.cpp
Vehicle spawnVehicle(Model model,const Spawn& where);
V3 elbowPosition(V3 shoulder,V3 wrist,V3 down,float upper,float lower); // Or of a knee. It bends toward down.
Rider::Pose saddlePose(const Vehicle& v); // Of a motorcycle with its rider on it.
// NSRider.cpp. One step after the contacts: whether a blow throws them, and where they are if one has.
void ride(Vehicle& v,const Vehicle& previous,const City& city,std::span<const std::pair<Footprint,V3>> solids,float dt,bool ours=true,float forward=0);
// One step of a body that nothing holds, around the motorcycle that it came off, if any.
void advanceBody(Rider& r,const Rider::Pose& bones,const City& city,std::span<const std::pair<Footprint,V3>> solids,
                 std::span<Shell> shells,const Vehicle* bike,float dt);
std::array<Frame,Rider::Parts> riderFrames(const Rider::Pose& at);
// Extra bite in corners once the steering setting passes the real car.
inline float streetBite(float rack) {
    return lerp(1.f,1.45f,sat((rack-1.f)/.6f));
}
constexpr float NitroMinimum=.05f; // The smallest charge that can start a new burn.
constexpr float NitroSeconds=4.f; // How long a full bottle lasts.
constexpr float NitroRefill=1/16.f; // Boats and planes refill at rest between burns.
bool burnBottle(float& charge,float& burn,bool& spent,bool held,float dt,float cost,float refill=0);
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
float bankedLock(float level,float banked,float slope,float speed);
float brakeLimit(const Spec& s,const Handling& handling,float speed,float wet);
float driveLimit(const Spec& s,const Handling& handling,float speed,float wet);
// How far to turn the wheel for this share of cornerLimit(). All the way asks for more than the tires hold at speed.
float rackShare(const Spec& s,const Handling& handling,float speed,float wet,float share,float slope=0);
float tiltTravel(float turned);
float stickSteer(const Spec& s,float pushed);
float padSteer(float pushed,bool drifting=false);
float tiltSteer(const Spec& s,const Handling& handling,float speed,float wet,float turned,float slope=0);
void integrateVehicle(Vehicle& v,const Controls& controls,const City& city,float dt,float wet=1.f,const Handling& handling={});
void burstTires(Vehicle& v); // Lets worn-out tires go.
void constrainVehicle(Vehicle& v,const City& city,V3 previous,float dt,std::vector<Breakage>* broken=nullptr); // Everything stands firm without a list.
struct TrafficCar {
    int id=0,road=-1,lane=0,next=-1;
    float s=0,speed=0,desired=0,yaw=0,pitch=0,steer=0,indicator=0,hold=0;
    bool forward=true,braking=false;
    V3 p{},velocity{};
    double travelMeters=0; // Longitudinal travel, continuous across connectors and stops.
    V3 stance{}; // Pitch, roll and height of the body on its springs, only out of the lane.
    V2 rock{}; // Pitch and roll rates after a blow, until the springs have calmed down.
    float rise=0; // Upward speed while an explosion has it off the ground, otherwise 0.
    bool stranded() const {return hold<0 && arcLength==0 && !link.backing && damage.revision;} // Stands where a crash left it, with its hazard lights on.
    bool rolled() const {return std::abs(stance.y)>.6f;} // Off its wheels, on the way to its side or its roof.
    static constexpr float Bumper=-.16f; // Where others hit it, from the mass center.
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
    V2 aside{}; // Share of the way over to the curb while a Chase comes by, and how much of it the driver covers in a second.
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
    int body()const; // Which one of streetBodies() it wears, the same on every Mac.
    const Spec& chassis()const;
    static constexpr int corner(int mount) {
        // The chassis model lays out each side rear first, left before right.
        constexpr int corners[]{2,0,3,1};
        return corners[mount];
    }
    bool flatAtMount(int mount) const { return damage.failed(corner(mount)); }
    float laneOffset(const Road& street,float later=0)const; // From the middle of the road, now or that many seconds later.
    float halfLength()const;
    float halfWidth()const;
    float height()const;
    float mass()const;
    float gyration()const; // Radius of its yaw inertia.
};
// Where a street car drives. A driver looks through all of them in every step, and most are streets away.
struct Whereabouts {
    int road,into; // Into: the road that it goes to next.
    bool loose;
    Whereabouts(const TrafficCar& c) : road(c.road),into(c.next),loose(c.hold<0) {}
    bool near(const TrafficCar& driver) const {return loose || road==driver.road || road==driver.next || (into>=0 && into==driver.next);}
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
    static constexpr int Capacity=256; // Around one person.
    static constexpr int Raced=60; // The most in a race. Whoever may have more gets streets as full as those of a real city.
    static constexpr int Crowd=2*Capacity; // Around everyone in a room.
    static constexpr double Forgotten=2.5; // Seconds without a host update before a guest drops a street car.
    // Street cars come and go beyond the horizon and grow out of it. Any nearer, only where nobody looks.
    static constexpr float Horizon=540.f;
    static float scale(float distance) {return smooth(Horizon,Horizon-100,distance);}
    static bool around(const Vehicle& person,V3 p) {return len2(p-person.p)<=840.f*840.f;} // Farther away they are taken out.
    Sight sight{};
    void resolveContacts(const City& city,Vehicle& player,V3 previous,float dt,Race* grid=nullptr,bool allowLocalSpread=true);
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
        bool barricades=false; // Whether it has them.
    };
    std::vector<Guest> guests{};
    int seat=0; // This Mac's place in the room. Zero drives the street.
    double clock=0; // The room's.
    int turn=0; // Whose street is next to get a car.
    float decisionClock=0;
    const Course* fenced=nullptr; // The course whose barricades stand.
    bool populateNearby=false; // A camera cut shows a new street, so cars may stand anywhere in it.
    void tick(const City& city,Vehicle& player,double time,float dt,int limit,V3 previousPlayer,Race* grid=nullptr,bool allowLocalSpread=true);
    // The same for a guest, who only drives the cars they ran into.
    void follow(const City& city,Vehicle& player,double time,float dt,V3 previousPlayer,Race* grid,bool allowLocalSpread=true);
    void hear(const City& city,TrafficCar state,double stamp); // A car as it was on the Mac that drives it.
    void own(); // Back to driving everything here.
    void clearAt(V3 p,float radius);
    // For a racer who resets: street cars that stand on the course within 60 m go, unless somebody else sees them or is close.
    void clearJam(const Course& course,const Vehicle& player,const Vehicle& racer);
};
bool makeRepairRoom(Vehicle& v, const Vehicle& previous, const City& city, const Traffic& traffic, bool& syncPose, const Course* fenced = nullptr);
} // namespace night

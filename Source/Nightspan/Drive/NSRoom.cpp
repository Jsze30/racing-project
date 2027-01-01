#include "NSMessages.h"
#include "NSPark.h"
#include "NSSpeedway.h"
#include <bit>
#include <cctype>

// Friends in the same city. Each Mac drives its own car and tells the others
// where it is. The host also drives the computer rivals and referees events.
// Everything received is untrusted until it has been checked here.
namespace night {
namespace {

using Driver=Race::Rival::Driver;
using Feed=Race::Rival::Feed;
using Mode=Race::Mode;

// A byte names each model and finish. Only people take bits in the room mask.
static_assert(ModelCount<=256 && FinishCount<=256 && Handling::Max<=255);
static_assert(Room::Seats==8 && Race::Field==Room::Seats+1);

enum class Outcome : std::uint8_t { Tagged=1, TimedOut, Abandoned, Caught }; // One is caught while others still run.

constexpr double StateInterval=1./30, WorldInterval=.5;
constexpr double GridTime=5;        // From the start message to GO without the opening shots, enough to load the grid.
constexpr double TagGrace=.8;       // A tag made in time may arrive this much after the limit.
constexpr double Breath=4;          // A race that was waited for leaves the last one home time to see how it ended.
constexpr double Away=15;           // Nobody waits for a driver who has been standing still this long.
constexpr double AnswerTime=10;     // From the call to the start without those who haven't joined.
constexpr double Solid=.5, Shown=1.5; // Seconds of silence before a car can't be hit, then vanishes.
constexpr double Apart=.25;         // This long after the last touch the next one is a new hit.
constexpr float Lean=.3f;           // m/s. Anything softer between two cars is left to each Mac.
constexpr double Alone=.8;          // And before this Mac drives a computer car on by itself. Hiccups of Wi-Fi are shorter.
constexpr float Push=.3f, Ease=.2f; // Nobody brakes or turns the same way for much longer than this.
constexpr float OffCourse=Race::OffCourse;

// Older peers read bit 128 only on the ground, where it marks a loop.
// In the air it marks a free jump. Plain Loose keeps the original transfer arc.
enum Flag : std::uint16_t { Braking=1, Handbrake=2, Loose=4, Tumbling=8, Water=16, Menu=32, Burning=64, Stunt=128, Aboard=256, Wrecked=512, Flashing=1024 };

struct CarState {
    int model=0,paint=0,flags=0,gear=1,road=-1;
    std::uint8_t cuts=0;
    V3 p{},velocity{},spin{};
    float yaw=0,pitch=0,roll=0,heave=0,along=0,across=0,steer=0,throttle=0,brake=0,rpm=0,distance=0,riderLean=0;
    std::array<float,4> travel{};
};

void writeCar(Writer& out,int entrant,const Vehicle& v,int paint,std::uint8_t cuts,V2 push,V2 held,float distance,bool handbrake,bool menu,bool away=false) {
    int flags=away ? Aboard|Menu : 0;
    if (v.braking) flags|=Braking;
    if (handbrake) flags|=Handbrake;
    if (v.freeMotion()) flags|=Loose;
    if (v.tumbling) flags|=Tumbling;
    if (v.overboard) flags|=Water;
    if (menu) flags|=Menu;
    if (!everyday(v.model) && v.burn>.5f) flags|=Burning;
    if (v.wreck.out()) flags|=Wrecked;
    if (v.wreck.shielded()) flags|=Flashing;
    if (v.onLoop()) {
        flags|=Stunt;
        held={}; // A shrinking horizontal speed on the climb isn't a contact.
    } else if (v.freeMotion() && !v.aimedJump && !v.tumbling && !v.overboard) flags|=Stunt;
    out.put(std::uint8_t(entrant));
    out.put(std::uint8_t(v.model));
    out.put(std::uint8_t(paint));
    out.put(std::uint16_t(flags));
    out.put(cuts);
    out.put(std::int8_t(v.gear));
    out.put(std::int16_t(v.road));
    out.put(v.p);
    out.pack<std::int16_t>(v.heave,HeaveScale);
    out.pack<std::int16_t>(v.velocity.x+held.x,SpeedScale);
    out.pack<std::int16_t>(v.velocity.y+held.y,SpeedScale);
    out.pack<std::int16_t>(v.velocity.z+(v.freeMotion() ? v.heaveRate : 0.f),SpeedScale);
    for (float angle:{v.yaw,v.pitch,v.roll}) out.pack<std::int16_t>(wrapAngle(angle),AngleScale);
    const V3 spin=spinOf(v);
    for (float rate:{spin.x,spin.y,spin.z}) out.pack<std::int16_t>(rate,SpinScale);
    out.pack<std::int8_t>(push.x,AccelScale);
    out.pack<std::int8_t>(push.y,AccelScale);
    out.pack<std::int16_t>(v.steerAngle,SteerScale);
    if (spec(v.model).bike) out.pack<std::int8_t>(v.rider.sway.x,256.f);
    out.pack<std::uint8_t>(v.accelDemand,255);
    out.pack<std::uint8_t>(v.brakeDemand,255);
    out.pack<std::uint16_t>(v.rpm,1);
    for (const Wheel& wheel:v.wheels) out.pack<std::int8_t>(wheel.travel,TravelScale);
    out.put(distance);
}

CarState readCar(Reader& in,const City& city) {
    CarState c;
    c.model=in.below(ModelCount);
    const Spec& s=spec(Model(c.model));
    c.paint=in.below(FinishCount);
    c.flags=in.get<std::uint16_t>();
    c.cuts=in.get<std::uint8_t>();
    c.gear=in.get<std::int8_t>();
    c.road=in.get<std::int16_t>();
    c.p=in.point(city);
    c.heave=clamp(in.unpack<std::int16_t>(HeaveScale),-20,100);
    for (float* v:{&c.velocity.x,&c.velocity.y,&c.velocity.z}) *v=in.unpack<std::int16_t>(SpeedScale);
    c.velocity*=std::min(1.f,SpeedLimit/std::max(1.f,len(c.velocity)));
    for (float* angle:{&c.yaw,&c.pitch,&c.roll}) *angle=in.unpack<std::int16_t>(AngleScale);
    for (float* rate:{&c.spin.x,&c.spin.y,&c.spin.z}) *rate=in.unpack<std::int16_t>(SpinScale);
    c.spin*=std::min(1.f,12.f/std::max(1.f,len(c.spin)));
    c.along=in.unpack<std::int8_t>(AccelScale);
    c.across=in.unpack<std::int8_t>(AccelScale);
    c.steer=clamp(in.unpack<std::int16_t>(SteerScale),-1,1);
    if (s.bike) c.riderLean=clamp(in.unpack<std::int8_t>(256.f),-.24f,.45f);
    c.throttle=in.unpack<std::uint8_t>(255);
    c.brake=in.unpack<std::uint8_t>(255);
    c.rpm=std::min(in.unpack<std::uint16_t>(1),1.1f*s.redline);
    for (float& travel:c.travel) travel=in.unpack<std::int8_t>(TravelScale);
    c.distance=clamp(in.get<float>(),OffCourse,1.e6f);
    if (c.road<-1 || c.road>=int(city.roads.size()) ||
        (c.gear!=-1 && (c.gear<1 || c.gear>int(s.ratios.size()) || s.gearRatio(c.gear)<=0))) in.good=false;
    if (everyday(s.model)) c.flags&=~Burning;
    return c;
}

// A plane or boat, after the car that waits for it. The same length for both, so one that this Mac doesn't know can be skipped.
struct CraftState {
    night::Mode mode=night::Mode::Road; // The road for one that can't be shown.
    int index=0,livery=0;               // In the order of its menu.
    bool grounded=false,boosting=false,paused=false;
    V3 p{},velocity{},pull{},spin{};
    float yaw=0,pitch=0,roll=0,power=0;
    float stow=0,tilt=0,damage=0,impact=0,force=0,protection=0; // Of a plane.
    float rudder=0,rise=0;              // Of a boat.
};

constexpr float CraftSpeedScale=30,CraftSpeedLimit=1000,CraftPull=125,CraftReach=16000; // Planes are five times as fast as any car, pull 12 g and leave the map.

void writeCraft(Writer& out,const Game& game) {
    const bool plane=game.mode()==night::Mode::Plane;
    const auto& pilot=game.pilot;
    const auto& skipper=game.skipper;
    const Frame before=plane ? pilot.last.frame() : skipper.last.frame(),now=plane ? pilot.plane.frame() : skipper.boat.frame();
    const V3 was=plane ? pilot.last.velocity : skipper.last.velocity;
    const bool still=game.paused() || pilot.startPad>=0; // It waits in the air or on the water.
    const V3 velocity=still ? V3{} : plane ? pilot.plane.velocity : skipper.boat.velocity;
    const V3 pull=still || len2(velocity-was)>FixedDt*FixedDt*CraftPull*CraftPull ? V3{} : (velocity-was)/FixedDt; // A blow is over by the time it is read.
    out.put(std::uint8_t(game.mode()));
    out.put(std::uint8_t(game.craft(game.mode())));
    out.put(std::uint8_t(plane ? pilot.plane.livery : skipper.boat.livery));
    const int damage=plane ? int(std::lround(sat(pilot.plane.damage)*63)) : 0;
    out.put(std::uint8_t((plane && pilot.grounded)+2*(plane ? still : skipper.boat.boost>.5f)+4*damage));
    out.pack<std::uint8_t>(plane ? pilot.impact : 0.f,255);
    out.pack<std::uint8_t>(plane ? pilot.wake.force : 0.f,255);
    out.pack<std::uint8_t>(plane ? pilot.protection : 0.f,50);
    out.put(now.origin);
    for (float v:{velocity.x,velocity.y,velocity.z}) out.pack<std::int16_t>(v,CraftSpeedScale);
    for (float v:{pull.x,pull.y,pull.z}) out.pack<std::int8_t>(v,1);
    const V3 angles=frameAngles(now),spin=still ? V3{} : rotationBetween(before,now)/FixedDt;
    for (float angle:{angles.x,angles.y,angles.z}) out.pack<std::int16_t>(wrapAngle(angle),AngleScale);
    for (float rate:{spin.x,spin.y,spin.z}) out.pack<std::int16_t>(rate,SpinScale);
    out.pack<std::int8_t>(plane ? pilot.plane.power : skipper.boat.power,127);
    out.pack<std::int8_t>(plane ? pilot.plane.stow : skipper.boat.rudder,127);
    out.pack<std::int8_t>(plane ? .5f*pilot.plane.tilt : skipper.boat.rise,127);
}

CraftState readCraft(Reader& in) {
    CraftState c;
    const int mode=in.get<std::uint8_t>();
    c.index=in.get<std::uint8_t>();
    c.livery=in.get<std::uint8_t>();
    const int flags=in.get<std::uint8_t>();
    c.grounded=(flags&1)!=0;
    c.boosting=mode==int(night::Mode::Boat) && (flags&2);
    c.paused=mode==int(night::Mode::Plane) && (flags&2);
    c.damage=float(flags>>2)/63;
    c.impact=in.unpack<std::uint8_t>(255);
    c.force=in.unpack<std::uint8_t>(255);
    c.protection=in.unpack<std::uint8_t>(50);
    for (float* v:{&c.p.x,&c.p.y,&c.p.z}) *v=in.get<float>();
    for (float* v:{&c.velocity.x,&c.velocity.y,&c.velocity.z}) *v=in.unpack<std::int16_t>(CraftSpeedScale);
    c.velocity*=std::min(1.f,CraftSpeedLimit/std::max(1.f,len(c.velocity)));
    for (float* v:{&c.pull.x,&c.pull.y,&c.pull.z}) *v=in.unpack<std::int8_t>(1);
    for (float* angle:{&c.yaw,&c.pitch,&c.roll}) *angle=in.unpack<std::int16_t>(AngleScale);
    for (float* rate:{&c.spin.x,&c.spin.y,&c.spin.z}) *rate=in.unpack<std::int16_t>(SpinScale);
    c.spin*=std::min(1.f,12.f/std::max(1.f,len(c.spin)));
    c.power=clamp(in.unpack<std::int8_t>(127),-1,1);
    const float first=clamp(in.unpack<std::int8_t>(127),-1,1),second=sat(in.unpack<std::int8_t>(127));
    c.stow=sat(first);
    c.tilt=2*second;
    c.rudder=first;
    c.rise=second;
    if (mode!=int(night::Mode::Plane) && mode!=int(night::Mode::Boat)) return c;
    if (c.index<Game::craftCount(night::Mode(mode)) && c.livery<LiveryCount &&
        std::max(std::abs(c.p.x),std::abs(c.p.y))<CraftReach && c.p.z>-60 && c.p.z<6000) c.mode=night::Mode(mode);
    return c;
}

void writeKnock(Writer& out,const Knock& k) {
    for (float v:{k.velocity.x,k.velocity.y}) out.pack<std::int16_t>(v,SpeedScale);
    out.pack<std::int16_t>(k.spin,SpinScale);
    for (float v:{k.arm.x,k.arm.y}) out.pack<std::int8_t>(v,ArmScale);
    out.pack<std::int16_t>(heading(k.normal),AngleScale);
    out.pack<std::uint8_t>(k.closing,2);
    out.pack<std::int8_t>(k.slide,1);
}

Knock readKnock(Reader& in) {
    Knock k;
    for (float* v:{&k.velocity.x,&k.velocity.y}) *v=in.unpack<std::int16_t>(SpeedScale);
    k.spin=clamp(in.unpack<std::int16_t>(SpinScale),-5,5);
    for (float* v:{&k.arm.x,&k.arm.y}) *v=in.unpack<std::int8_t>(ArmScale);
    k.normal=dir(in.unpack<std::int16_t>(AngleScale));
    k.closing=in.unpack<std::uint8_t>(2);
    k.slide=in.unpack<std::int8_t>(1);
    return k;
}

// Along the path and across it, from the change in velocity since the last state.
V2 pathPush(const Vehicle& v,V2 before,double seconds) {
    if (seconds<=.004 || seconds>.2) return {};
    const V2 way=unit(v.velocity.xy(),dir(v.yaw)),push=(v.velocity.xy()-before)/float(seconds);
    const V2 pull{dot(push,way),cross(way,push)};
    // A knock is over by the time it is read. Don't carry it on. The Speedway's banking alone holds a fast car at 5 g,
    // and the fastest ones brake with 6.
    if (std::abs(pull.x)>70.f || std::abs(pull.y)>70.f) return {};
    // After a touch, count on no more than what tires can do.
    return v.clean<float(seconds)+.5f*FixedDt ? pull*std::min(1.f,12.f/std::max(1.f,len(pull))) : pull;
}

// A contact can hold a car back without changing its velocity. Two cars that
// are holding each other up would otherwise both be expected to drive on.
V2 heldUp(const Vehicle& v,V3 place,V2 before,double seconds) {
    if (seconds<=.004 || seconds>.2) return {};
    const V2 way=unit(v.velocity.xy()),now=v.velocity.xy();
    // After a crash it may have moved at the lower of both speeds all along.
    const V2 off=(v.p-place).xy()-(dot(before,way)<dot(now,way) ? before : now)*float(seconds);
    return len2(off)<4.f ? way*-clamp(-dot(off,way)/float(seconds),0.f,len(v.velocity.xy())) : V2{};
}

// The position already sent locates the car on the loop. Refine the angle for
// a car off centre, since the two ends of the track are in different lanes.
// Which track of the park carries a car that is reported at this point.
void placeOnTrack(Vehicle& car,V3 p) {
    car.track=-1;
    const StuntPark* park=stuntParkAt(p);
    if (!park) return;
    if (V3 up; park->bends(p-V3{park->center,Shelf}) && std::abs(park->net(p-V3{park->center,Shelf},up))<.6f && up.z<.97f) {
        car.track=Vehicle::Cage;
        return;
    }
    const auto& tracks=parkLayout(*park).tracks;
    for (int i=0;i<int(tracks.size());++i) {
        float s=-1,side=0;
        if (!tracks[i].find(p-V3{park->center,Shelf},s,side)) continue;
        car.track=i;
        car.trackAt=s;
        car.trackSide=side;
        return;
    }
}

// Along the wall or the roof of a park. The body keeps its heading on it.
void carryCage(const StuntPark& park,Feed& f,Vehicle& car,float dt) {
    const V3 floor{park.center,Shelf};
    const Frame before=park.shell(f.p-floor,f.velocity),after=park.shell(f.p-floor+f.velocity*dt,f.velocity);
    const V3 turn=cross(before.z,after.z);
    f.p+=after.origin-before.origin;
    const auto along=[&](V3 x) {return x+cross(turn,x)+cross(turn,cross(turn,x))/(1+dot(before.z,after.z));};
    f.velocity=along(f.velocity);
    turnBody(f.axes,turn);
    if (std::abs(dt)>.0001f) f.spin=turn/dt;
    if (after.z.z>.975f || !park.bends(after.origin) || park.gate(after.origin)) car.track=-1;
}

void carryLoop(const ParkTrack& track,Feed& f,Vehicle& car,float dt) {
    const Frame before=track.at(car.trackAt,car.trackSide);
    const float along=dot(f.velocity,before.x),across=dot(f.velocity,before.y);
    const float at=car.trackAt+along*dt;
    car.trackAt=clamp(at,0,track.length());
    car.trackSide=clamp(car.trackSide+across*dt,-track.half,track.half);
    const Frame after=track.at(car.trackAt,car.trackSide);
    f.p+=after.origin-before.origin;
    f.velocity=after.x*along+after.y*across;
    // Keep the received heading and lean relative to the track in either direction.
    const V3 turn=rotationBetween(before,after);
    turnBody(f.axes,turn);
    if (std::abs(dt)>.0001f) f.spin=turn/dt;
    if (at!=car.trackAt) {
        f.p+=after.x*(at-car.trackAt);
        f.along=f.across=0; // The last bend tells us nothing about the flat run out.
        f.spin={};
        car.track=-1;
    }
}

// Carry a car on along its bend, up and down the road, or through the air. A negative step takes it back.
void carry(const City& city,Feed& f,Vehicle& car,float dt,float push=1) {
    if (car.onLoop()) {
        if (const StuntPark* park=stuntParkAt(f.p)) return car.track==Vehicle::Cage ? carryCage(*park,f,car,dt) : carryLoop(parkLayout(*park).tracks[std::size_t(car.track)],f,car,dt);
        car.track=-1;
    }
    int& on=car.road;
    if (f.loose) {
        const float gravity=car.aimedJump || car.tumbling || car.overboard ? Gravity : JumpGravity;
        f.p+=f.velocity*dt-Up*(.5f*gravity*dt*dt);
        f.velocity.z-=gravity*dt;
        if (f.velocity.z<0) {
            const float under=city.driveHeight(f.p,city.sample(f.p,on))-f.p.z;
            if (under>0 && under<1.5f && speedway::lakeDepth(f.p.xy())<=0) { // A lake lets it sink.
                f.p.z+=under;
                f.drift.z-=under+f.velocity.z*dt;
                f.driftRate.z+=std::max(f.velocity.z,-3.f);
                f.velocity.z=0;
            }
        }
    } else {
        const V2 before=f.velocity.xy();
        const float speed=len(before);
        V2 after=before;
        if (speed>.05f) {
            const float turn=clamp(f.across*push/std::max(speed,4.f),-2.5f,2.5f)*dt;
            after=rotate(before*(std::max(0.f,speed+f.along*push*dt)/speed),turn);
        }
        f.velocity={after,f.velocity.z};
        f.p+=V3{(before+after)*.5f,f.velocity.z}*dt;
        V2 slope{};
        const Hit hit=city.sample(f.p,on);
        const float ground=city.driveHeight(f.p,hit,&slope),step=ground-f.p.z;
        // Anything steeper than a ramp is the edge of another surface.
        if (std::abs(step)<.05f+.4f*len(after)*std::abs(dt)) {
            f.p.z=ground;
            // The body follows a kerb or a change of grade as softly as on its own springs.
            const float climb=clamp(dot(slope,after),-.6f*speed,.6f*speed);
            f.drift.z-=step-(climb-f.velocity.z)*dt;
            f.driftRate.z-=climb-f.velocity.z;
            f.velocity.z=climb;
            if (hit.valid() && std::abs(hit.groundZ-ground)<1.f) on=hit.road;
        } else if (step<0) f.velocity.z-=Gravity*dt;
    }
    turnBody(f.axes,f.spin*(push*dt));
}

float pushing(float age) {return age<Push ? 1.f : std::exp((Push-age)/Ease);}

// A real blow of ours that the other Mac never confirmed.
bool unanswered(const Feed::Push& push,double time) {return push.until>push.time && push.until<=time && len2(push.velocity)>1.f;}

Frame bodyAxes(const Vehicle& v) {
    Frame f=v.body();
    f.origin={};
    return f;
}

V3 bodyOrigin(const Feed& f) {return f.loose ? f.p : f.p+Up*f.heave;}

// Write the carried state, with what is left of the correction, into the car everyone sees and hits.
void dress(Race::Rival& r,float dt) {
    Feed& f=r.feed;
    Vehicle& car=r.car;
    const Spec& s=spec(car.model);
    Frame axes=f.axes;
    turnBody(axes,f.twist);
    const V3 at=f.p+f.drift+V3{f.aside,0};
    const bool spatial=f.loose || car.onLoop();
    car.p=spatial ? at : V3{at.xy(),f.p.z};
    car.heave=spatial ? f.heave : f.heave+f.drift.z;
    car.velocity=spatial ? f.velocity : V3{f.velocity.xy(),0};
    car.heaveRate=0;
    storeAxes(car,axes,f.spin);
    car.steerAngle=damp(car.steerAngle,f.steer,25.f,dt);
    car.columnAngle=car.steerAngle;
    car.rpm=damp(car.rpm,f.rpm,18.f,dt);
    car.burn=approach(car.burn,f.burning ? 1.f : 0.f,dt/(f.burning ? .12f : .30f));
    for (int i=0;i<4;i+=s.bike ? 2 : 1) {
        Wheel& wheel=car.wheels[i];
        const bool front=i<2;
        const float y=(i%2 ? .5f : -.5f)*s.track;
        wheel.steer=front ? car.steerAngle : 0.f;
        wheel.contact=!f.loose;
        if (!f.loose) {
            const float speed=car.onLoop() ? dot(car.velocity,axes.x) : dot(car.velocity.xy(),dir(car.yaw))-y*car.yawRate;
            wheel.omega=!front && f.handbrake ? 0.f : speed/(front ? s.frontRadius : s.rearRadius);
        }
        wheel.spin=wrapAngle(wheel.spin+wheel.omega*dt);
        wheel.travel=damp(wheel.travel,f.travel[i],30.f,dt);
    }
}

// The shortest way for a out of b, both seen from above and this far from a to b. Zero when they are clear of each other.
V2 wayOut(const Vehicle& a,const Vehicle& b,V2 gap,float margin) {
    if (std::abs(a.p.z-b.p.z)>2.5f) return {};
    const Spec& s=spec(a.model);
    const Spec& t=spec(b.model);
    const V2 f=dir(a.yaw),g=dir(b.yaw);
    float least=std::numeric_limits<float>::infinity();
    V2 out{};
    for (V2 axis:{f,right(f),g,right(g)}) {
        const float reach=.5f*(s.length*std::abs(dot(f,axis))+s.width*std::abs(cross(f,axis))+
                               t.length*std::abs(dot(g,axis))+t.width*std::abs(cross(g,axis)));
        const float off=dot(gap,axis),depth=reach+margin-std::abs(off);
        if (depth<=0) return {};
        if (depth>=least) continue;
        least=depth;
        out=axis*std::copysign(depth,-off);
    }
    return out;
}

bool overlaps(const Vehicle& a,const Vehicle& b,float margin) {return len2(wayOut(a,b,(b.p-a.p).xy(),margin))>0;}

// Losing sight of a friend's fire ends the local count without repairing their car.
void stopWatchingFire(Damage& damage) {
    if (damage.onFire()) damage.fireTicks=0;
    for (auto& burst:damage.bursts) if (burst.explosion) burst={};
}

// Take a newer state, bring it up to now and hide the difference in the drift.
void hear(const City& city,Race::Rival& r,const CarState& c,double stamp,double now) {
    Feed& f=r.feed;
    const bool cut=!r.here || f.time<0 || c.cuts!=f.cuts || r.car.model!=Model(c.model);
    const V3 shown=r.car.body().origin-V3{f.aside,0},shownVelocity=f.velocity+f.driftRate,shownSpin=f.spin*pushing(float(now-f.time))+f.twistRate;
    const Frame shownAxes=bodyAxes(r.car);
    if (r.car.model!=Model(c.model)) r.car=spawnVehicle(Model(c.model),{c.p,c.yaw,c.road});

    // Has the other Mac answered a knock we already saw?
    const V2 change=c.velocity.xy()-f.heard;
    for (auto& push:f.pushes)
        if (push.until>stamp && dot(change,push.velocity)>.35f*len2(push.velocity)) push.until=push.time;

    // Faster than tires can do it, so the friend has hit something. Show that as hard as it was.
    const float since=float(std::max(0.,stamp-f.time));
    bool crash=len(change)>45.f*std::min(since,.5f)+1.5f;
    // A blow he never felt ends just as suddenly.
    for (const auto& push:f.pushes) crash|=unanswered(push,stamp) && !unanswered(push,f.time);

    r.finish=c.paint;
    f.time=stamp;
    f.until=stamp+Shown;
    f.cuts=c.cuts;
    f.loose=(c.flags&(Loose|Water))!=0;
    f.menu=(c.flags&Menu)!=0;
    f.away=(c.flags&Aboard)!=0;
    f.handbrake=(c.flags&Handbrake)!=0;
    f.burning=(c.flags&Burning)!=0;
    f.heard=c.velocity.xy();
    f.p=f.loose ? c.p+Up*c.heave : c.p;
    f.heave=f.loose ? 0.f : c.heave;
    f.velocity=c.velocity;
    // Without his brakes only something in his way slows him harder, and that is over soon.
    f.along=c.brake>0 || f.handbrake ? c.along : std::max(c.along,-12.f);
    f.across=c.across;
    f.spin=c.spin;
    if (r.driver==Driver::Host) { // Turned by a hit, a computer driver steers back at once.
        const float bend=c.across/std::max(len(c.velocity.xy()),4.f);
        f.spin.z=clamp(f.spin.z,std::min(bend,0.f)-.5f,std::max(bend,0.f)+.5f);
    }
    f.axes=pose({},c.yaw,c.pitch,c.roll);
    f.steer=c.steer;
    f.riderLean=c.riderLean;
    f.rpm=c.rpm;
    f.travel=c.travel;
    Vehicle& car=r.car;
    car.freeTime=f.loose ? 0.f : -1.f;
    car.tumbling=(c.flags&Tumbling)!=0;
    car.overboard=(c.flags&Water)!=0;
    // Its own Mac decides about a wreck. Between two words of it the times run on here.
    if (!(c.flags&Wrecked)) car.wreck.time=-1;
    else if (!car.wreck.out()) car.wreck.time=0;
    if (!(c.flags&Flashing)) car.wreck.shield=0;
    else if (!car.wreck.shielded()) car.wreck.shield=Wreck::Shield;
    car.aimedJump=f.loose && !car.tumbling && !car.overboard && !(c.flags&Stunt);
    car.braking=(c.flags&Braking)!=0;
    car.gear=c.gear;
    car.accelDemand=c.throttle;
    car.brakeDemand=c.brake;
    car.parking=false;
    car.road=c.road;
    car.track=-1;
    if (!f.loose && (c.flags&Stunt)) placeOnTrack(car,c.p);
    if (!f.loose && !car.onLoop()) {
        V2 slope{};
        city.driveHeight(c.p,city.sample(c.p,c.road),&slope);
        f.velocity.z=dot(slope,f.velocity.xy());
    }

    if (cut) { // What was before is over.
        f.pushes={};
        f.given={};
        f.taken={.time=stamp};
    }
    const auto knock=[&](const Feed::Push& push) {
        f.velocity+=V3{push.velocity,0};
        f.spin.z+=push.spin;
    };
    for (const auto& push:f.pushes) if (push.time<=stamp && push.until>stamp) knock(push);
    // An old state is only a guess, so it gets longer steps instead of more of them.
    const double stride=std::max(double(FixedDt),(now-stamp)/18);
    double at=stamp;
    while (at<now) {
        const float step=float(std::min(stride,now-at)),age=float(at-stamp);
        carry(city,f,car,step,pushing(age));
        for (const auto& push:f.pushes) if (push.time>at && push.time<=at+step && push.until>push.time) knock(push);
        at+=step;
    }
    // On a fast connection it can be newer than the step this Mac is at.
    if (now<stamp) carry(city,f,car,float(now-stamp));
    r.progress.distance=c.distance+(car.onLoop() ? len(f.velocity) : len(f.velocity.xy()))*float(std::min(.3,now-stamp));

    f.drift=shown-bodyOrigin(f);
    if (cut || len2(f.drift)>40.f*40.f) {
        stopWatchingFire(car.damage);
        f.drift=f.driftRate=f.twist=f.twistRate={};
        f.aside=f.asideRate={};
        car.yaw=c.yaw; // storeAxes keeps to the side it finds, so facing the other way would count as lying on the roof.
        car.rpm=f.rpm;
        car.steerAngle=f.steer;
        for (int i=0;i<4;++i) car.wheels[i].travel=f.travel[i];
        dress(r,0);
        r.previous=r.car;
        r.solid=false;
        r.here=true;
        return;
    }
    // When both Macs saw the same blow only a little differently, the rest is closed like any other gap.
    const V3 kick=shownVelocity-f.velocity,turn=shownSpin-f.spin;
    f.driftRate=crash && len2(kick)>9 ? V3{} : kick;
    f.twist=rotationBetween(f.axes,shownAxes);
    f.twistRate=crash && len2(turn)>4 ? V3{} : turn;
}

// The same for a plane or a boat. The air and the water have no road to follow, so it only keeps to its own bend.
void carry(Feed& f,float dt,float push=1) {
    f.p+=f.velocity*dt+f.pull*(.5f*push*dt*dt);
    f.velocity+=f.pull*(push*dt);
    const V3 turn=f.spin*(push*dt);
    f.pull+=cross(turn,f.pull); // The lift turns along with the wings.
    turnBody(f.axes,turn);
}

void dressCraft(Race::Rival& r) {
    const Feed& f=r.craft;
    Frame axes=f.axes;
    turnBody(axes,f.twist);
    const V3 angles=frameAngles(axes);
    const auto put=[&](auto& craft) {
        craft.p=f.p+f.drift;
        craft.velocity=f.velocity;
        craft.yaw=angles.x;
        craft.pitch=angles.y;
        craft.roll=angles.z;
    };
    if (r.skipper.active) return put(r.skipper.boat);
    put(r.pilot.plane);
    r.pilot.plane.speed=len(f.velocity);
}

void hearCraft(Race::Rival& r,const CraftState& c,double stamp,double now) {
    Feed& f=r.craft;
    auto& plane=r.pilot.plane;
    auto& boat=r.skipper.boat;
    const bool flies=c.mode==night::Mode::Plane,sails=c.mode==night::Mode::Boat;
    const bool same=flies ? r.pilot.active && plane.craft==skyport::planeAt(c.index) : sails && r.skipper.active && boat.vessel==Vessel(c.index);
    if (!same) {
        r.pilot={};
        r.skipper={};
        r.pilot.active=flies;
        r.skipper.active=sails;
    }
    if (!flies && !sails) return;
    const float push=pushing(float(now-f.time));
    const V3 shown=f.p+f.drift,shownVelocity=f.velocity+f.driftRate,shownSpin=f.spin*push+f.twistRate;
    Frame shownAxes=f.axes;
    turnBody(shownAxes,f.twist);
    const bool lost=!same || stamp-f.time>Shown || (flies && c.impact==0 && r.pilot.impact>0);
    const float reach=12+.35f*std::max(len(shownVelocity),len(c.velocity)); // Ran into something, it slides back to there.
    f.time=stamp;
    f.p=c.p;
    f.velocity=c.velocity;
    f.pull=c.pull;
    f.spin=c.spin;
    f.axes=pose({},c.yaw,c.pitch,c.roll);
    if (flies) {
        plane.craft=skyport::planeAt(c.index);
        plane.livery=c.livery;
        plane.damage=c.damage;
        r.pilot.protection=c.protection;
        r.pilot.impact=c.impact;
        if (c.impact>0) {
            r.pilot.wake.spot=c.p;
            r.pilot.wake.force=c.force;
        }
        f.menu=c.paused;
        plane.stage=c.grounded ? Airfield::Stage::Taxi : Airfield::Stage::Away;
        r.pilot.grounded=c.grounded;
    } else {
        boat.vessel=Vessel(c.index);
        boat.livery=c.livery;
    }
    // What the rest eases to, step by step.
    f.steer=flies ? c.stow : c.rudder;
    f.heave=flies ? c.tilt : c.rise;
    f.along=c.power;
    f.burning=c.boosting;
    const double stride=std::max(double(FixedDt),(now-stamp)/18);
    for (double at=stamp;at<now;at+=stride) carry(f,float(std::min(stride,now-at)),pushing(float(at-stamp)));
    if (now<stamp) carry(f,float(now-stamp));
    f.drift=shown-f.p;
    // Back on its pad, turned round at the edge of the map, or out of sight for too long.
    if (lost || len(f.drift)>reach || dot(shownAxes.x,f.axes.x)<-.8f) {
        f.drift=f.driftRate=f.twist=f.twistRate={};
        if (c.impact==0) r.pilot.wake={};
        plane.power=boat.power=f.along;
        plane.stow=boat.rudder=f.steer;
        plane.tilt=boat.rise=f.heave;
        dressCraft(r);
        r.pilot.last=plane;
        r.skipper.last=boat;
        return;
    }
    const V3 kick=shownVelocity-f.velocity;
    f.driftRate=len2(kick)>15*15 ? V3{} : kick; // Only a crash or a pause stops it that hard, and then it stops here as well.
    f.twist=rotationBetween(f.axes,shownAxes);
    f.twistRate=shownSpin-f.spin;
}

// One fixed step of a friend's plane or boat.
void followCraft(const Game& game,Race::Rival& r) {
    if (r.out()==night::Mode::Road) return;
    Feed& f=r.craft;
    auto& plane=r.pilot.plane;
    auto& boat=r.skipper.boat;
    r.pilot.last=plane;
    r.skipper.last=boat;
    carry(f,FixedDt,pushing(float(game.room.time-f.time)));
    settle(f.drift,f.driftRate,120.f);
    settle(f.twist,f.twistRate,40.f);
    dressCraft(r);
    if (r.pilot.active) {
        plane.power=damp(plane.power,f.along,12.f,FixedDt);
        plane.stow=approach(plane.stow,f.steer,.8f*FixedDt);
        plane.tilt=damp(plane.tilt,f.heave,10.f,FixedDt);
        plane.spin=std::remainder(plane.spin+propSpeed(plane.craft,plane.power)*FixedDt,Tau); // As the pilot's own.
        if (r.pilot.impact>0 && !f.menu) r.pilot.impact=std::max(.001f,r.pilot.impact-FixedDt);
        r.pilot.wake.follow(r.pilot,*game.city,FixedDt);
    } else {
        boat.power=damp(boat.power,f.along,12.f,FixedDt);
        boat.rudder=damp(boat.rudder,f.steer,12.f,FixedDt);
        boat.rise=damp(boat.rise,f.heave,8.f,FixedDt);
        boat.boost=approach(boat.boost,f.burning ? 1.f : 0.f,FixedDt/.2f);
        boat.shaft=wrapAngle(boat.shaft+(boat.speed()*.4f+46*boat.power)*FixedDt);
    }
}

// A friend's Mac says that their car has run into ours since this time. A hit counts on both or on neither, so take what this one has missed.
void struck(Game& game,Race::Rival& r,double time,const Knock& told) {
    Vehicle& car=game.player;
    auto& taken=r.feed.taken;
    if (time<taken.time-.01) return;
    if (time>taken.time+.01) taken={.time=time};
    const float share=spec(r.car.model).mass/spec(car.model).mass;
    V2 got=taken.sum.velocity-r.shove*share;
    for (const auto& push:r.feed.pushes) if (push.time>time-Apart) got-=push.velocity*share;
    Knock rest=told;
    rest.velocity-=got;
    if (dot(got,told.velocity)>.5f*len2(told.velocity) || len2(rest.velocity)<Lean*Lean) return;
    taken.sum.velocity+=rest.velocity;
    if (!r.solid || car.overboard || !overlaps(car,r.car,1.f) || (game.race.active && game.race.elapsed<game.race.launch())) return;
    // No harder than two cars at these speeds can hit each other.
    const float size=len(rest.velocity),hardest=1.5f*len((car.velocity-r.feed.velocity).xy())+2;
    rest.velocity*=std::min(1.f,hardest/size);
    rest.spin*=std::min(1.f,len(rest.velocity)/std::max(len(told.velocity),Lean));
    takeKnock(car,rest);
    car.wreck.hit(dot(rest.velocity,rest.normal),rest.closing,rest.slide,int(&r-game.race.rivals.data()));
}

// One fixed step of a car driven on another Mac.
void follow(const Game& game,Race::Rival& r) {
    if (!r.remote() || !r.here) return;
    Feed& f=r.feed;
    const double now=game.room.time;
    r.previous=r.car;
    const bool told=r.driver==Driver::Friend; // The Mac that drives the computers isn't told of our hits.
    // Something holds him when he did not feel the last blow, so he stays where he says he is until a harder one comes.
    const bool held=std::any_of(f.pushes.begin(),f.pushes.end(),[&](const Feed::Push& push) {
        return unanswered(push,f.time) && now-push.until<.5 && (!told || len2(r.shove)<4*len2(push.velocity));
    });
    if (r.touched && !held) {
        if (len2(r.knock.velocity)>0) {
            if (now-f.given.last>Apart || now-f.given.time>1) f.given={.time=now-FixedDt};
            f.given.last=now;
            f.given.sum.add(r.knock);
        }
        if (r.driver==Driver::Host) {
            const V2 way=dir(r.car.yaw);
            r.shove=way*std::min(Race::Rival::Shoved,dot(way,r.shove));
            r.swing=0;
        }
        auto& last=f.pushes[(f.pushed+f.pushes.size()-1)%f.pushes.size()];
        auto& push=now-last.time<.025 && last.until>last.time && len2(r.shove)<.25f ? last : f.pushes[f.pushed++%f.pushes.size()];
        if (&push!=&last) push={};
        const bool dated=len2(push.velocity)>.25f;
        push.time=now-FixedDt;
        push.velocity+=r.shove;
        push.spin+=r.swing;
        // The other Mac can meet the same bumper a moment later than we did, or learn of it from us.
        if (!dated) push.until=push.time+(len2(push.velocity)<=.25f ? .001 : told ? .10+clamp(float(now-f.time),0.f,.25f) : .10);
        f.velocity+=V3{r.shove,0};
        f.spin.z+=r.swing;
    }
    r.touched=false;
    r.shove={};
    r.swing=0;
    r.knock={};
    if (now>f.until) {
        r.here=r.solid=false;
        return;
    }
    if (f.time<0) return; // On the grid, not heard from yet.
    const float age=float(now-f.time);
    carry(*game.city,f,r.car,FixedDt,pushing(age));
    // Close what is left of a gap no harder than a car can move by itself.
    settle(f.drift,f.driftRate,30.f);
    settle(f.twist,f.twistRate,25.f);
    dress(r,FixedDt);
    Vehicle& car=r.car;
    if (!car.overboard) car.waterTime=-1;
    else if (car.waterTime>=0) car.waterTime+=FixedDt;
    else if (const float level=waterLevel(car.p.xy()); car.p.z<=level) {
        car.splashOrigin={car.p.xy(),level};
        car.entryVelocity=car.velocity;
        car.waterTime=0;
    }
    r.speed=car.onLoop() ? len(f.velocity) : len(f.velocity.xy());
    if (r.progress.distance>OffCourse) r.progress.distance+=r.speed*FixedDt;
    if (car.wreck.out()) car.wreck.time+=FixedDt;
    if (car.wreck.shielded()) car.wreck.shield=std::max(FixedDt,car.wreck.shield-FixedDt);
    if (age>Solid || r.car.overboard) r.solid=false;
    else if (!r.solid) r.solid=!overlaps(game.player,r.car,.12f);
}

// Two friends next to each other are both a guess here, so they can end up in one another though neither of them sees that.
// Draw them as they see it themselves: both make room.
void makeRoom(Race& race) {
    std::array<V2,Race::Field-1> need{};
    for (std::size_t i=1;i<need.size();++i) for (std::size_t j=0;j<i;++j) {
        const auto &a=race.rivals[i],&b=race.rivals[j];
        if (!a.remote() || !b.remote() || !a.here || !b.here) continue;
        const V2 gap=(b.car.p-a.car.p).xy()-b.feed.aside+a.feed.aside;
        if (len2(gap)>100) continue;
        const V2 out=wayOut(a.car,b.car,gap,0)*.5f;
        need[i]+=out;
        need[j]-=out;
    }
    for (std::size_t i=0;i<need.size();++i) {
        Feed& f=race.rivals[i].feed;
        V3 gap{f.aside-need[i],0},rate{f.asideRate,0};
        settle(gap,rate,30.f);
        f.aside=need[i]+gap.xy();
        f.asideRate=rate.xy();
    }
}

// A whole event as it is announced.
struct Lineup {
    std::uint8_t id=0;
    std::uint8_t people=0,driving=0,present=0; // One bit per seat: in the event, not yet across the line, and in the room. The rest are computers.
    std::uint8_t lead=0,by=0; // Who drives the computers, and who asked for it.
    std::int8_t late=Starts; // The seat that joins while it is running, or one of these.
    static constexpr std::int8_t Starts=-1, Runs=-2; // The second for those who are new in the room.
    double go=0;
    Room::Plan plan{};
    Handling rules{};
    // Keep the original performance and racing line even when a different Mac takes over.
    Model pacer=Model::Kestrel;
    float wet=0;
    std::array<std::uint8_t,Race::Field> model{},paint{},grid{};
    std::uint8_t caught=0; // Keep the runners in the plan. Later verdicts include all earlier catches.
    std::array<Spawn,Room::Seats> spots{}; // Chase only.
    std::array<float,Race::Field> along{}; // Course distances in a race that somebody began alone.
};

void writePlan(Writer& out,const Room::Plan& plan) {
    out.put(plan.mode);
    out.put(plan.course);
    out.put(plan.duration);
    out.put(std::uint8_t(plan.skill-Race::Off));
    out.put(plan.model);
    out.put(plan.paint);
    out.put(plan.traffic);
    out.put(plan.runners);
    out.put(plan.asked);
    out.put(std::uint8_t(plan.intro));
    out.put(std::uint8_t(0)); // Once the choice of repairs.
    out.put(std::uint8_t(plan.barricades));
    out.put(std::uint8_t(plan.own));
    out.put(plan.head);
    out.put(plan.origin);
    out.put(plan.request);
}

bool eligible(const City& city,const Room::Plan& plan,std::uint8_t model) {
    return Mode(plan.mode)!=Mode::Circuit ||
           (plan.course<city.courses.size() && Race::canRace(city.courses[plan.course],Model(plan.own ? model : plan.model)));
}

Room::Plan readPlan(Reader& in,const City& city) {
    Room::Plan plan;
    plan.mode=std::uint8_t(in.below(3));
    plan.course=in.get<std::uint8_t>();
    plan.duration=std::uint8_t(in.below(int(Race::minutes.size())));
    plan.skill=std::int8_t(in.below(int(Race::levels.size())-Race::Off)+Race::Off);
    plan.model=std::uint8_t(in.below(ModelCount));
    plan.paint=std::uint8_t(in.below(FinishCount));
    plan.traffic=std::uint8_t(in.below(int(Game::densities.size())));
    plan.runners=in.get<std::uint8_t>();
    plan.asked=in.get<std::uint8_t>();
    plan.intro=in.below(2)!=0;
    in.below(2); // Once the choice of repairs.
    plan.barricades=in.below(2)!=0;
    plan.own=in.below(2)!=0;
    plan.head=in.get<std::uint8_t>();
    plan.origin=in.spawn(city);
    plan.request=in.get<std::uint32_t>();
    if (plan.mode && !std::ranges::count(Race::Heads,plan.head)) in.good=false;
    if (!eligible(city,plan,plan.model) ||
        (Mode(plan.mode)==Mode::Circuit && city.courses[plan.course].checkpoints.empty())) in.good=false;
    // The start has to be somewhere a car can stand.
    if (in.good) {
        const Hit hit=city.sample(plan.origin.p,plan.origin.road);
        if (!hit.valid() || std::abs(city.driveHeight(plan.origin.p,hit)-plan.origin.p.z)>2.f) in.good=false;
    }
    return plan;
}

void writeLineup(Writer& out,const Lineup& line) {
    for (std::uint8_t v:{line.id,line.people,line.driving,line.present,line.lead,line.by}) out.put(v);
    out.put(line.late);
    out.put(line.go);
    writePlan(out,line.plan);
    for (int i=0;i<Handling::Count;++i) out.put(std::uint8_t(line.rules.at(i)));
    out.put(std::uint8_t(line.pacer));
    out.put(line.wet);
    for (const auto& list:{line.model,line.paint,line.grid}) for (std::uint8_t v:list) out.put(v);
    if (line.plan.mode) {
        out.put(line.caught);
        for (const Spawn& spot:line.spots) out.put(spot);
    }
    for (float distance:line.along) out.put(distance);
}

Lineup readLineup(Reader& in,const City& city) {
    Lineup line;
    for (std::uint8_t* v:{&line.id,&line.people,&line.driving,&line.present}) *v=in.get<std::uint8_t>();
    for (std::uint8_t* v:{&line.lead,&line.by}) *v=std::uint8_t(in.below(Room::Seats));
    line.late=in.get<std::int8_t>();
    line.go=in.get<double>();
    line.plan=readPlan(in,city);
    for (int i=0;i<Handling::Count;++i) line.rules.at(i)=in.below(Handling::Max+1);
    line.pacer=Model(in.below(ModelCount));
    line.wet=in.get<float>();
    if (line.wet<0 || line.wet>1) in.good=false;
    for (auto& v:line.model) v=std::uint8_t(in.below(ModelCount));
    for (auto& v:line.paint) v=std::uint8_t(in.below(FinishCount));
    for (int seat=0;seat<Room::Seats;++seat) if ((line.people>>seat)&1) {
        if ((!line.plan.own && line.model[seat]!=line.plan.model) || !eligible(city,line.plan,line.model[seat])) in.good=false;
    }
    unsigned places=0;
    for (auto& v:line.grid) {
        v=std::uint8_t(in.below(Race::Field));
        places|=1u<<v;
    }
    if (places!=(1u<<Race::Field)-1) in.good=false;
    if (line.plan.mode) {
        line.caught=in.get<std::uint8_t>();
        for (Spawn& spot:line.spots) spot=in.spawn(city);
        if ((line.caught&~line.plan.runners) || !(line.people&line.plan.runners&~line.caught) ||
            !(line.people&~line.plan.runners)) in.good=false;
    }
    for (float& distance:line.along) distance=clamp(in.get<float>(),OffCourse,1.e6f);
    if (!line.id || !((line.people>>line.lead)&1) || (line.people&~line.present) || (line.driving&~line.people) ||
        line.late<Lineup::Runs || line.late>=Room::Seats || (line.late>=0 && !((line.people>>line.late)&1))) in.good=false;
    return line;
}

void setVehicleAside(Game& game) {
    const Spawn spot=game.waypoint(game.player.p.xy(),game.player.road);
    if (spot.road>=0) game.setVehicle(game.player.model,spot);
}

// Back to free roam with the car where it stands, or with the player's own one there.
void dismiss(Game& game,std::string notice) {
    if (!game.race.active) return;
    Race next=game.race.fresh();
    game.roomRegroup(next);
    game.race=std::move(next);
    if (game.room.together()) game.clearStreet();
    if (game.player.model!=game.ownModel || game.player.damage.revision) game.swapVehicle(game.ownModel);
    const bool choosing=game.choosing();
    game.eventSelection=game.eventParent=-1;
    game.beforePhone=Screen::Drive;
    if (choosing || game.screen==Screen::Race || game.screen==Screen::Pause || game.screen==Screen::Handling || game.screen==Screen::Controls) {
        game.screen=Screen::Drive;
        game.selection=0;
        game.pauseSelection=-1;
    }
    game.notify(std::move(notice));
}

constexpr std::uint8_t bit(int seat) {return std::uint8_t(1u<<seat);}

// The computer drivers know a place on the road by its distance and offset. Returns how far ahead of that distance the car is.
float locate(const Game& game,Race::Rival& r) {
    const Course& course=game.city->courses[game.race.course];
    const float s=r.progress.distance;
    const Hit axis=course.at(course.circuit && s>=course.length() ? std::fmod(s,course.length()) : s);
    const V2 along=unit(axis.tangent.xy()),gap=(r.car.p-axis.p).xy();
    r.offset=cross(along,gap);
    return dot(along,gap);
}

// Drive a computer car on from where it was seen last.
void takeOver(const Game& game,Race::Rival& r) {
    const Course& course=game.city->courses[game.race.course];
    const bool flying=course.jump && r.car.freeMotion() && !r.car.tumbling && !r.car.overboard &&
        r.progress.distance>=course.jumpLip-3.f && r.progress.distance<course.checkpoints.front();
    r.driver=Driver::Computer;
    r.here=r.solid=true;
    r.previous=r.car;
    r.cuts=r.feed.cuts;
    r.feed={.p=r.car.p,.heard=r.car.velocity.xy(),.heardAt=game.room.time};
    if (!flying) {
        r.car.freeTime=-1;
        r.car.aimedJump=false;
    }
    r.car.tumbling=false;
    r.blocked=0;
    r.remainder=0;
    r.progress.distance+=locate(game,r);
    r.progress.count(course,game.race.elapsed);
    // The wire carries the absolute body position in flight. Restore the
    // launch datum and finish the arc instead of snapping to the chord.
    if (flying) {
        r.car.heave+=r.car.p.z-course.jump->toe.z;
        r.car.p.z=course.jump->toe.z;
        r.previous=r.car;
        r.progress.launched=true;
    }
    locate(game,r);
}

// Another Mac drives it from here. It rolls on until that one is heard.
void handBack(Race::Rival& r,double time) {
    r.driver=Driver::Host;
    r.feed={.time=time,.until=time+Shown,.p=r.car.p,.velocity=r.car.velocity,.spin=spinOf(r.car),.heave=r.car.heave,
            .axes=bodyAxes(r.car),.heard=r.car.velocity.xy(),.cuts=r.cuts,.steer=r.car.steerAngle,.rpm=r.car.rpm};
    for (int i=0;i<4;++i) r.feed.travel[i]=r.car.wheels[i].travel;
}

// The computers drive on the lead's Mac.
void handOver(Game& game) {
    Race& race=game.race;
    const Room& room=game.room;
    if (!race.event || race.event!=room.event.id || race.tag() || race.skill==Race::Off) return;
    const bool ours=room.event.lead==room.self;
    for (auto& r:race.rivals) {
        if (r.driver==Driver::Friend || ours!=r.remote()) continue;
        if (ours) takeOver(game,r);
        else handBack(r,room.time);
    }
}

// Whoever joins a running race comes in behind the last friend who is on the move, in the first gap between the cars.
void closeUp(Game& game) {
    const Room& room=game.room;
    const auto& along=room.event.along;
    const Course& course=game.city->courses[game.race.course];
    const auto speed=[&](int seat) {return len(room.seen[seat].velocity);};
    const auto order=[&](int seat) {return std::pair{speed(seat)<5.f,along[seat]};};
    int last=-1;
    for (int seat=0;seat<Room::Seats;++seat)
        if (seat!=room.self && ((room.event.driving>>seat)&1) && (last<0 || order(seat)<order(last))) last=seat;
    if (last<0) return;
    for (int slot=0;slot<int(game.race.rivals.size());++slot) {
        const int seat=room.seat(slot);
        if (auto& p=game.race.rivals[slot].progress; p.distance>OffCourse || ((room.event.racing>>seat)&1)) p.distance=along[seat];
    }
    const float lap=course.length();
    float at=std::min(along[last],lap*float(course.laps))-12-.5f*speed(last);
    while (at>0 && std::any_of(along.begin(),along.end(),[&](float other) {return std::abs(std::remainder(other-at,lap))<14;})) at-=3;
    if (at>0) game.raceRoll(at,speed(last)); // Or they have hardly left the grid.
}

void quit(Game& game,std::uint8_t event);
void closePicker(Game& game);
void sendOffer(Room& room,std::uint8_t to,std::uint8_t now);

// A race that this Mac runs by itself, which friends can still join.
bool alone(const Race& race) {return race.active && !race.craft && !race.event && !race.tag() && !race.finished();}

// The vehicles that everybody is evened out by.
// The same on the host and on every guest.
void enter(Game& game,const Lineup& line) {
    Room& room=game.room;
    Race& old=game.race;
    const bool tag=line.plan.mode!=0,late=line.late>=0,starts=line.late==Lineup::Starts;
    if (line.id==room.event.id && (!late || room.event.over)) return;
    const bool invited=starts && line.plan.request;
    const bool accepted=room.call.id==line.id && room.call.by==line.by && room.call.plan.request==line.plan.request &&
        (line.by==room.self ? game.called && room.request==line.plan.request : game.joining() && game.awaiting() && game.theirs->event==line.id);
    if (starts && game.theirs && game.theirs->event && (!accepted || !(line.people&bit(room.self)))) {
        closePicker(game);
        game.notify("Too late to join");
    }
    // Whoever comes along asks nobody to something of their own any more.
    const bool told=room.offers[room.self].plan.has_value();
    const int along=late ? bit(line.late) : starts && line.plan.intro ? line.people&~bit(line.by) : 0;
    for (int seat=0;seat<Room::Seats;++seat) if ((along>>seat)&1) {
        room.offers[seat]={};
        room.wishes[seat].reset();
    }
    if (line.id==room.event.id) {
        room.event.racing|=bit(line.late);
        room.event.driving|=bit(line.late);
        if (tag) {
            if (room.event.caught&bit(line.late)) room.event.priorCatch=true;
            room.event.runners=room.plan.runners=line.plan.runners;
            room.event.caught=line.caught;
        }
        room.event.lead=(room.event.racing>>line.lead)&1 ? line.lead : std::countr_zero(room.event.racing);
        handOver(game);
    } else {
        if (!room.guest()) {
            // The host can still be looking at the last race's results when friends start the next one.
            if (game.myStreet==1) game.myStreet=2;
            game.otherStreets[1]={};
        }
        room.plan=line.plan;
        room.event={line.id,tag,false,std::uint8_t(tag ? line.plan.runners : 0),line.lead,line.go,
                    60.f*Race::minutes[line.plan.duration],line.people,line.driving,line.along};
        room.event.caught=line.caught;
        if (invited) room.event.by=line.by;
        if (starts) room.call={};
        for (int seat=0;seat<Room::Seats;++seat) if ((line.people>>seat)&1) room.wishes[seat].reset();
        room.started=room.time;
        if (late && !room.guest() && line.by!=room.self) room.street[line.by]={}; // They have had their own street until now.
        // The player may have left what they had asked friends to.
        const bool here=late ? alone(old) && std::abs(room.time-line.go-old.elapsed)<1
                             : game.called || !line.plan.intro || (old.active && !old.event && old.tag() && !old.finished());
        if (invited && line.plan.intro && (line.people&bit(room.self)) && !accepted) {
            quit(game,line.id); // Cancellation and the start crossed on the wire.
            return;
        }
        if (line.by==room.self && ((line.people>>room.self)&1) && !here) {
            quit(game,line.id);
            sendOffer(room,Room::Everyone,0); // The others take this for what the player has begun.
            return;
        }
        // Their race goes on where it is, for both.
        if (late && line.by==room.self) {
            old.event=line.id;
            old.go=line.go;
            old.rules=line.rules;
            old.pacer=line.pacer;
            old.company=Room::Seats-1;
            old.ghost.path.clear();
            game.myStreet=game.streetOf(room.self);
            // The computers get the seats that they have for everyone.
            const auto rivals=old.rivals;
            const auto grid=old.grid;
            for (int slot=0;slot<int(rivals.size());++slot) for (int from=0;from<int(rivals.size());++from)
                if (grid[from]==line.grid[room.seat(slot)]) {
                    old.rivals[slot]=rivals[from];
                    old.grid[slot]=grid[from];
                }
        }
    }
    if (starts) {
        auto& offer=room.offers[line.by];
        if (line.plan.intro && !offer.plan) offer.since=room.time;
        offer.plan=line.plan;
    }
    // What we said of ours may have crossed this on the way, so say it again.
    if (told!=room.offers[room.self].plan.has_value() || (starts && line.by==room.self)) sendOffer(room,Room::Everyone,0);
    // They haven't heard which computers are home.
    if (late && old.event==line.id && room.event.lead==room.self) for (int slot=0;slot<int(old.rivals.size());++slot)
        if (const auto& r=old.rivals[slot]; !r.remote() && r.progress.finish>0) game.roomFinish(slot,r.progress.finish);
    if (late ? line.late!=room.self : !((line.people>>room.self)&1)) {
        if (!late || old.event!=line.id) return;
        // The one who joins takes over from the computer in their place.
        auto& r=old.rivals[room.slot(line.late)];
        if (r.driver==Driver::Friend) return;
        r={.driver=Driver::Friend,.here=false,.solid=false};
        r.progress.distance=OffCourse;
        return;
    }

    game.called.reset();
    room.waiting=false;
    Race next=old.fresh();
    next.active=true;
    next.event=line.id;
    next.go=line.go;
    next.rules=line.rules;
    next.mode=!tag ? Mode::Circuit : (line.plan.runners&bit(room.self)) ? Mode::Escape : Mode::Chase;
    next.course=tag ? -1 : line.plan.course;
    next.duration=line.plan.duration;
    next.skill=line.plan.skill;
    next.own=line.plan.own;
    next.barricades=line.plan.barricades;
    if (tag) next.head=line.plan.head==next.usualHead() ? 0.f : line.plan.head;
    next.density()=Traffic::Density(line.plan.traffic);
    next.origin=line.plan.origin;
    next.choice=Model(line.model[room.self]);
    next.paint=line.paint[room.self];
    next.pacer=line.pacer;
    next.wet=line.wet;
    next.elapsed=float(room.time-line.go);
    if (!late) next.elapsed=std::min(-FixedDt,next.elapsed);
    next.grid.back()=line.grid[room.self];
    if (const unsigned free=room.event.atLarge(); tag && next.mode==Mode::Chase && free)
        next.foe=room.slot(std::countr_zero(free));
    game.roomRegroup(next);
    for (int slot=0;slot<int(next.rivals.size());++slot) {
        const int entrant=room.seat(slot);
        auto& r=next.rivals[slot];
        next.grid[slot]=line.grid[entrant];
        const auto in=[&](std::uint8_t seats) {return entrant<Room::Seats && ((seats>>entrant)&1);};
        // Whoever isn't in the event drives on, and so do those who raced before we came.
        if (in(line.present) ? late || !in(line.people) : tag) continue;
        r={};
        r.finish=line.paint[entrant];
        r.driver=in(line.people) ? Driver::Friend : line.lead==room.self ? Driver::Computer : Driver::Host;
        r.here=!late;
        r.feed.until=line.go+Shown;
        r.feed.cuts=old.rivals[slot].feed.cuts;
        r.car=spawnVehicle(Model(line.model[entrant]),tag ? line.spots[entrant] : Spawn{});
        r.car.p.z+=tag ? 0.f : 1.e4f; // Out of the way until the grid is set.
    }
    if (tag) {
        next.rivals.back().driver=Driver::Friend;
        next.rivals.back().progress.distance=OffCourse;
    }
    game.eventSelection=game.eventParent=-1;
    // A hunter who joins later comes from where they are or, from far away, from behind another hunter. Until the runner has left they wait like the others.
    Spawn box=tag && !late ? line.spots[room.self] : Spawn{};
    if (tag && late) {
        int mate=-1;
        for (int seat=0;seat<Room::Seats && mate<0;++seat)
            if (seat!=room.self && ((room.event.hunters()>>seat)&1) && room.seen[seat].time>=0) mate=seat;
        const auto& seen=room.seen[std::max(0,mate)];
        if (mate>=0 && len2(seen.p-game.player.p)>300.f*300.f)
            box=placeBehind(game,spawnVehicle(Model(seen.model),{seen.p,seen.yaw,game.city->sample(seen.p).road}));
        else if (next.elapsed<next.headStart()) box=game.waypoint(game.player.p.xy(),game.player.road);
    }
    game.lineUp(std::move(next),box,late);
    if (late && !tag) closeUp(game);
    if (late && !room.guest()) game.traffic.clearAt(game.player.p,10.f);
}

void sendWorld(Game& game,std::uint8_t to) {
    Writer out(Kind::World);
    out.put(game.room.time);
    out.put(game.localSeconds);
    out.put(game.weather.phase);
    out.put(game.seconds+game.room.ahead);
    out.put(std::uint8_t(game.timeFixed+2*game.weather.fixed));
    out.put(game.airfield.time);
    for (const auto& f:game.airfield.flights) {
        out.put(std::uint8_t(int(f.stage)+(f.climbing ? 8 : 0)));
        for (float v:{f.s,f.p.z,f.speed,f.wait,f.climb}) out.put(v);
        for (float angle:{f.pitch,f.roll,f.tilt}) out.pack<std::int16_t>(angle,AngleScale);
        for (float share:{f.stow,f.power}) out.pack<std::uint8_t>(share,255);
        out.pack<std::int16_t>(f.aside,100);
    }
    for (const auto* group:{&game.airfield.flights,&game.airfield.parked}) for (const auto& f:*group) {
        out.pack<std::uint8_t>(f.damage,255);
        out.pack<std::uint16_t>(f.wreck,1000);
    }
    post(game.room,to,false,std::move(out));
}

void hearWorld(Game& game,Reader& in) {
    const double stamp=in.get<double>(),local=in.get<double>(),phase=in.get<double>(),clock=in.get<double>();
    const int flags=in.get<std::uint8_t>();
    Airfield field=game.airfield;
    field.time=in.get<double>();
    for (auto& f:field.flights) {
        const int stage=in.below(16);
        if ((stage&7)>int(Airfield::Stage::Away)) in.good=false;
        f.stage=Airfield::Stage(stage&7);
        f.climbing=stage&8;
        for (float* v:{&f.s,&f.p.z,&f.speed,&f.wait,&f.climb}) *v=clamp(in.get<float>(),-1.e5f,1.e5f);
        for (float* angle:{&f.pitch,&f.roll,&f.tilt}) *angle=in.unpack<std::int16_t>(AngleScale);
        for (float* share:{&f.stow,&f.power}) *share=in.unpack<std::uint8_t>(255);
        f.aside=in.unpack<std::int16_t>(100);
    }
    for (auto* group:{&field.flights,&field.parked}) for (auto& f:*group) {
        f.damage=in.unpack<std::uint8_t>(255);
        f.wreck=in.unpack<std::uint16_t>(1000);
    }
    if (!in.done() || field.time<0 || field.time>1.e9 || std::abs(game.room.time-stamp)>5 || local<0 || local>=86400 ||
        phase<0 || phase>1.e5 || clock<0 || clock>1.e9) return;
    const double since=std::max(0.,game.room.time-stamp);
    if (since<1) game.airfield.follow(std::move(field),game.cars(),float(since),game.city.get());
    game.timeFixed=flags&1;
    game.weather.fixed=flags&2;
    // Small steps would show in the light. Only follow a real change.
    const double hour=std::fmod(local+(game.timeFixed ? 0. : 24*since),86400.);
    if (std::abs(std::remainder(hour-game.localSeconds,86400.))>(game.timeFixed ? .01 : 6.)) game.localSeconds=hour;
    const double front=phase+(game.weather.fixed ? 0. : since);
    if (std::abs(front-game.weather.phase)>.25) game.weather.seek(front);
    // Signals repeat every minute, so this clock never has to run backwards.
    const double signal=std::remainder(clock+since-game.seconds,60.);
    if (std::abs(signal)>.25) game.seconds+=signal<0 ? signal+60 : signal;
    game.room.ahead=60*std::round((clock+since-game.seconds)/60);
}

const Footprint* fixtureAt(const City& city,V3 base) {
    const int cx=cellCoord(base.x),cy=cellCoord(base.y);
    for (int y=cy-2;y<=cy+2;++y) for (int x=cx-2;x<=cx+2;++x) {
        const auto cell=city.cells.find(cellKey(x,y));
        if (cell==city.cells.end()) continue;
        for (const Footprint& f:cell->second.fixtures)
            if (f.fixture!=Fixture::Solid && len2(f.base-base)<.0025f) return &f;
    }
    return nullptr;
}

constexpr std::size_t BreakLimit=200; // Lying about at once.

void hearBreaks(Game& game,int seat,Reader& in) {
    const double stamp=in.get<double>();
    const int count=in.get<std::uint8_t>();
    const bool host=game.room.guest() && seat==0;
    const auto& from=game.room.seen[seat];
    for (int i=0;i<count && in.good;++i) {
        const V3 base=in.point(*game.city);
        V2 way;
        way.x=in.unpack<std::int8_t>(127);
        way.y=in.unpack<std::int8_t>(127);
        const float speed=in.unpack<std::uint8_t>(2),age=in.unpack<std::uint16_t>(100);
        auto& broken=game.traffic.broken;
        if (!in.good || broken.size()>=BreakLimit) return;
        // A guest can only break what is within reach of their car.
        if (!host && (from.time<game.room.time-Shown || len2(from.p-base)>60.f*60.f)) continue;
        if (std::any_of(broken.begin(),broken.end(),[&](const Breakage& hit) {return hit.matches(base);})) continue;
        if (const Footprint* prop=fixtureAt(*game.city,base))
            broken.push_back({*prop,unit(way,{1,0}),speed,
                clamp(age+float(game.room.time-stamp),float(FixedDt),60.f),0});
    }
}

// Somebody is across the line, or out.
void settle(Room& room,int seat,float time=0) {
    if (room.event.driving==bit(seat)) room.event.home=room.time;
    room.event.driving&=std::uint8_t(~bit(seat));
    room.event.times[seat]=time;
}

// An invited grid still needs its organizer, a partner and (for Chase) somebody on each side until GO.
void abandonGrid(Game& game,int seat) {
    Room& room=game.room;
    Room::Event& event=room.event;
    if (event.by<0 || room.clock>=event.go || event.over) return;
    auto drivers=event.racing&room.members;
    for (int who=0;who<Room::Seats;++who) if (room.ping[who]==Room::Silent) drivers&=~bit(who);
    if (room.together() && (drivers&bit(event.by)) && (drivers&~bit(event.by)) &&
        (!event.tag || ((drivers&event.runners) && (drivers&~event.runners)))) return;
    const bool organizer=event.by==room.self;
    for (int who=0;who<Room::Seats;++who)
        if (who==seat || (event.racing&bit(who))) room.offers[who]={};
    event.over=true;
    event.racing=event.driving=0;
    if (seat==room.self || game.race.event!=event.id) return;
    Race next=game.race.anew();
    dismiss(game,"Friend left");
    if (organizer) {
        game.roomRegroup(next);
        game.race=std::move(next);
        game.beforeRace=Screen::Drive;
        game.screen=Screen::Race;
        game.selection=game.race.startRow();
        game.previewRig={};
        game.turnPreview({},0);
    }
}

// Someone is out of the event, on their own request or because they left the room.
void withdraw(Game& game,int seat) {
    Room& room=game.room;
    Race& race=game.race;
    if (!(room.event.racing&bit(seat))) return;
    room.event.racing&=std::uint8_t(~bit(seat));
    abandonGrid(game,seat);
    settle(room,seat);
    if (seat==room.event.lead && room.event.racing) room.event.lead=std::countr_zero(room.event.racing);
    if (!race.event || race.event!=room.event.id || seat==room.self || room.event.over) return;
    if (auto& r=race.rivals[room.slot(seat)]; r.driver==Driver::Friend) r.progress.distance=OffCourse;
    if (!race.finished()) rank(race);
    handOver(game);
}

// The player leaves an event, and needs no second word of it.
void quit(Game& game,std::uint8_t event) {
    Room& room=game.room;
    Writer out(Kind::Quit);
    out.put(event);
    post(room,Room::Everyone,true,std::move(out));
    if (room.event.id!=event) return;
    withdraw(game,room.self);
    for (auto& offer:room.offers) offer.since=-1.e9;
}

void hearCars(Game& game,int seat,Reader& in) {
    Room& room=game.room;
    Race& race=game.race;
    const int event=in.get<std::uint8_t>();
    const double stamp=in.get<double>();
    if (!in.good || stamp>room.time+.5 || stamp<room.time-Shown) return;
    double hit=-1;
    Knock told;
    for (int left=in.below(Room::Seats);left>0;--left) {
        const bool ours=in.below(Room::Seats)==room.self;
        const double began=stamp-in.unpack<std::uint16_t>(BoutScale);
        const Knock knock=readKnock(in);
        if (!in.good) return;
        if (ours) {hit=began;told=knock;}
    }
    for (int i=0;i<Race::Field && !in.bytes.empty();++i) {
        const int entrant=in.below(Race::Field);
        const CarState car=readCar(in,*game.city);
        const CraftState craft=car.flags&Aboard ? readCraft(in) : CraftState{};
        if (!in.good) return;
        if (entrant==room.self) continue; // A computer has our place until we join.
        if (event && event==room.event.id && (entrant==seat || seat==room.event.lead)) room.event.along[entrant]=car.distance;
        auto& r=race.rivals[room.slot(entrant)];
        if (entrant==seat) {
            auto& last=room.seen[seat];
            if (stamp>last.time) {
                last.time=stamp;
                last.p=car.p;
                last.velocity=car.velocity;
                last.yaw=car.yaw;
                last.cuts=car.cuts;
                last.event=std::uint8_t(event);
                if (len2(car.velocity)>4) last.drove=stamp;
                last.model=std::uint8_t(car.model);
                last.paint=std::uint8_t(car.paint);
                // Their word that they left can cross ours that they are in.
                if (event==room.event.id || last.away<0 || !((room.event.racing>>seat)&1)) last.away=stamp;
                else if (stamp-last.away>4) withdraw(game,seat);
            }
            if (r.driver!=Driver::Friend) continue; // A computer took the place before they joined.
            // Old news from before the start.
            const bool racing=race.event && ((room.event.racing>>seat)&1);
            if (racing && event!=race.event) continue;
            if (stamp<=r.feed.time) continue;
            if (hit>=0) struck(game,r,hit,told);
            hear(*game.city,r,car,stamp,room.time);
            hearCraft(r,craft,stamp,room.time);
            if (!race.event || event!=race.event) r.progress.distance=OffCourse;
        } else {
            // A late state must not bring back the rivals of a lead who has left the event.
            if (seat!=room.event.lead || !race.event || event!=race.event || event!=room.event.id || r.driver==Driver::Friend ||
                stamp<=r.feed.time) continue;
            if (!r.remote()) {
                // Ours only for as long as nothing came. That the two differ by now is no crash.
                handBack(r,stamp-StateInterval);
                r.feed.heard=car.velocity.xy();
            }
            hear(*game.city,r,car,stamp,room.time);
        }
    }
}

void end(Game& game,Outcome outcome,std::uint8_t caught,float time,unsigned escaped) {
    Race& race=game.race;
    const Room& room=game.room;
    Room::Event& event=game.room.event;
    const bool here=race.event && race.event==event.id && !race.finished();
    const unsigned fresh=caught&~std::exchange(event.caught,caught);
    for (int seat=0;here && seat<Room::Seats;++seat) if (seat!=room.self && (fresh&bit(seat))) race.rivals[room.slot(seat)].progress.finish=time;
    if (outcome==Outcome::Caught) {
        if (here && fresh) game.notify((fresh&bit(room.self)) ? "Caught. The others are still running" : room.name(std::countr_zero(fresh))+" is caught");
        return;
    }
    event.over=true;
    event.driving=0;
    if (outcome==Outcome::Abandoned) event.racing=0; // Nobody stays for the result.
    if (!here) return;
    if (outcome==Outcome::Abandoned) {
        dismiss(game,"Chase over, a driver left");
        return;
    }
    race.tagged=outcome==Outcome::Tagged || (caught&bit(room.self));
    race.timedOut=!race.tagged;
    if (escaped && race.mode==Mode::Chase)
        race.escaped=std::has_single_bit(escaped) ? room.name(std::countr_zero(escaped)) : std::to_string(std::popcount(escaped));
    race.player.finish=clamp(time,FixedDt,race.limit());
}

void verdict(Game& game,Outcome outcome,std::uint8_t caught,float time) {
    Writer out(Kind::Verdict);
    out.put(game.room.event.id);
    out.put(outcome);
    out.put(caught);
    out.put(time);
    // The host knows who was still running when the clock ran out, even if a Quit crosses the result.
    const auto escaped=outcome==Outcome::TimedOut ? game.room.event.atLarge() : std::uint8_t(0);
    if (outcome==Outcome::TimedOut) out.put(escaped);
    post(game.room,Room::Everyone,true,std::move(out));
    end(game,outcome,caught,time,escaped);
}

// Only the host gets here, with the time on the Chase clock. A tag counts if it was made in time and could have happened.
void judge(Game& game,int seat,int runner,float time) {
    const Room& room=game.room;
    const Room::Event& event=room.event;
    if (!event.tag || event.over || !((event.hunters()>>seat)&1) || !((event.atLarge()>>runner)&1)) return;
    const float elapsed=float(room.time-event.go)-room.plan.head;
    if (time<=0 || time>event.limit || time>elapsed+.1f || time<elapsed-10.f) return;
    const auto place=[&](int who) {return who==room.self ? game.player.p : room.seen[who].p;};
    if (len2(place(seat)-place(runner))>70.f*70.f) return;
    const auto caught=std::uint8_t(event.caught|bit(runner));
    verdict(game,event.atLarge()&~bit(runner) ? Outcome::Caught : Outcome::Tagged,caught,time);
}

// A state that the next one replaces, unlike an event, which has to arrive.
bool fleeting(const Room::Message& message) {
    return !message.bytes.empty() && (message.bytes[0]==std::uint8_t(Kind::Cars) || message.bytes[0]==std::uint8_t(Kind::World));
}

void post(Game& game,std::uint8_t to,const Lineup& line) {
    Writer out(Kind::Start);
    writeLineup(out,line);
    if (to==Room::Everyone) game.room.lineup=out.bytes;
    post(game.room,to,true,std::move(out));
}

// The event as it stands now, for someone who comes later.
Lineup running(const Game& game) {
    Reader in{game.room.lineup};
    in.get<Kind>();
    Lineup line=readLineup(in,*game.city);
    line.people=game.room.event.racing;
    line.driving=game.room.event.driving;
    line.lead=std::uint8_t(game.room.event.lead);
    line.caught=game.room.event.caught;
    line.late=Lineup::Runs;
    return line;
}

std::uint8_t issue(Room& room) {
    do room.issued=std::uint8_t(room.issued==255 ? 1 : room.issued+1); while (room.issued==room.event.id);
    return room.issued;
}

// What the player has set up.
Room::Plan planned(const Game& game) {
    const Race& race=game.race;
    Room::Plan plan;
    plan.mode=std::uint8_t(race.mode);
    plan.course=std::uint8_t(std::max(0,race.course));
    plan.duration=std::uint8_t(std::min(race.duration,Race::Endless-1));
    plan.skill=std::int8_t(race.skill);
    plan.own=race.own;
    plan.barricades=race.barricades;
    plan.head=race.head>0 ? std::uint8_t(race.head) : Race::FriendHead;
    plan.asked=std::uint8_t(race.friends&(game.room.wanted|(game.shared() ? game.room.event.racing : 0)));
    plan.model=std::uint8_t(race.choice);
    plan.paint=std::uint8_t(game.eventPaint(race));
    plan.traffic=std::uint8_t(race.density());
    plan.origin=race.origin;
    plan.origin.road=std::max(0,plan.origin.road);
    if (race.tag()) for (int seat=0;seat<Room::Seats;++seat)
        if (seat==game.room.self || ((plan.asked>>seat)&1)) plan.runners|=game.flees(seat) ? bit(seat) : 0;
    return plan;
}

// The race this Mac runs by itself, as an event that a friend joins.
Lineup opened(const Game& game,int seat,int model,int paint) {
    const Room& room=game.room;
    const Race& race=game.race;
    Lineup line;
    line.id=1; // The host numbers it.
    line.people=line.driving=line.present=bit(room.self)|bit(seat);
    line.lead=line.by=std::uint8_t(room.self);
    line.late=std::int8_t(seat);
    line.go=room.time-race.elapsed;
    line.plan=room.offers[room.self].plan.value_or(planned(game));
    line.rules=game.handling;
    line.pacer=race.choice;
    line.wet=race.wet;
    const auto place=[&](int entrant,int model,int paint,std::uint8_t grid,float along) {
        line.model[entrant]=std::uint8_t(model);
        line.paint[entrant]=std::uint8_t(paint);
        line.grid[entrant]=grid;
        line.along[entrant]=along;
    };
    place(room.self,int(race.choice),game.paint(),race.grid.back(),race.player.distance);
    // Friends take the places of the computers that nobody will miss, on the road the last one behind the player or else the
    // furthest ahead. The others sit where no friend is.
    std::array<int,Race::Field-1> slots{},seats{};
    for (int slot=0;slot<int(slots.size());++slot) slots[slot]=slot,seats[slot]=room.seat(slot);
    std::ranges::stable_sort(slots,{},[&](int slot) {
        const float at=race.rivals[slot].progress.distance;
        return race.elapsed>0 && at>race.player.distance ? 1.e6f-at : at;
    });
    std::ranges::stable_sort(seats,{},[&](int who) {return who==seat ? 0 : who==Room::Seats ? 3 : room.member(who) ? 1 : 2;});
    for (std::size_t i=0;i<slots.size();++i) {
        const auto& r=race.rivals[slots[i]];
        place(seats[i],int(r.car.model),r.finish,race.grid[slots[i]],r.progress.distance);
    }
    place(seat,line.plan.own ? model : line.plan.model,paint,line.grid[seat],line.along[seat]);
    return line;
}

// From now on it is one. Only on the host.
void open(Game& game,Lineup line) {
    line.id=issue(game.room);
    post(game,Room::Everyone,line);
    enter(game,line);
}

// Who flees among those who came. The organizer keeps to their side, and somebody has to be on the other one.
std::uint8_t runnersOf(const Room::Plan& plan,std::uint8_t people,int by) {
    const std::uint8_t runners=plan.runners&people;
    const int other=std::countr_zero(unsigned(people&~bit(by)));
    if (!runners) return Mode(plan.mode)==Mode::Escape ? bit(by) : bit(other);
    if (runners==people) return Mode(plan.mode)==Mode::Escape ? std::uint8_t(people&~bit(other)) : std::uint8_t(people&~bit(by));
    return runners;
}

void start(Game& game) {
    Room& room=game.room;
    Room::Plan plan=room.call.plan;
    const int by=room.call.by;
    Lineup line;
    line.id=room.call.id;
    line.people=line.driving=room.call.joined;
    line.present=room.members;
    line.lead=std::uint8_t(std::countr_zero(line.people));
    line.by=std::uint8_t(by);
    const Mode mode=Mode(plan.mode);

    line.go=room.clock+(plan.intro ? 3+Race::Intro : GridTime);
    line.rules=game.handling;
    line.wet=game.weather.wet;
    std::vector<Model> cars;
    for (int who=0;who<Room::Seats;++who) if ((line.people>>who)&1) {
        line.model[who]=who==by || !plan.own ? plan.model : room.call.model[who];
        line.paint[who]=who==by ? plan.paint : room.call.paint[who];
        cars.push_back(Model(line.model[who]));
    }
    // A Chase goes anywhere, so the first city course stands for all of it.
    const Course& course=game.city->courses[mode==Mode::Circuit ? plan.course : 0];
    line.pacer=quickest(course,cars,line.rules,line.wet);
    if (plan.request && plan.intro) plan.asked&=line.people;
    if (mode==Mode::Circuit) {
        // People share the back rows. The quicker one was last time, the further back. Without a last time they take turns.
        std::vector<int> order;
        for (int who=0;who<Room::Seats;++who) if ((line.people>>who)&1) order.push_back(who);
        std::rotate(order.begin(),order.begin()+line.id%order.size(),order.end());
        const auto last=[&](int who) {const float time=room.event.times[who]; return time>0 ? time : 1.e9f;};
        std::stable_sort(order.begin(),order.end(),[&](int a,int b) {return last(a)>last(b);});
        // The places of friends who aren't in it stay empty behind them. Without computers they get the front.
        const int people=int(order.size()),watching=std::popcount(line.present)-people;
        const int front=plan.skill==Race::Off ? 0 : Race::Field-watching-people;
        const auto field=front ? game.opponents(plan.course,line.pacer,plan.skill) : std::vector<Model>{};
        int watcher=Race::Field-watching,computer=front ? 0 : people;
        std::array<std::array<bool,FinishCount>,ModelCount> used{};
        for (int i=0;i<people;++i) {
            const int who=order[i];
            line.grid[who]=std::uint8_t(front+i);
            used[line.model[who]][line.paint[who]]=true;
        }
        for (int entrant=0;entrant<Race::Field;++entrant) {
            const auto in=[&](std::uint8_t seats) {return entrant<Room::Seats && ((seats>>entrant)&1);};
            if (in(line.people)) continue;
            line.grid[entrant]=std::uint8_t(in(line.present) ? watcher++ : computer++);
            if (in(line.present) || !front) continue;
            const int i=line.grid[entrant];
            line.model[entrant]=std::uint8_t(field[i]);
            line.paint[entrant]=std::uint8_t(gridFinish(field[i],plan.course,i,used[line.model[entrant]]));
        }
    } else {
        for (int i=0;i<Race::Field;++i) line.grid[i]=std::uint8_t(i);
        plan.runners=runnersOf(plan,line.people,by);
        // The runners stand in front, who leave first. On each side whoever asked is the first.
        std::vector<int> order;
        std::vector<Model> models;
        for (int who=0;who<Room::Seats;++who) if ((line.people>>who)&1) order.push_back(who);
        std::ranges::stable_sort(order,{},[&](int who) {return ((plan.runners>>who)&1 ? 0 : 2)+(who!=by);});
        for (std::size_t i=2;i<order.size();++i) models.push_back(Model(line.model[order[i]]));
        const Model first=Model(line.model[order.front()]);
        const Model second=order.size()>1 ? Model(line.model[order[1]]) : first;
        const auto front=game.chaseGrid(plan.origin,first,second);
        // A line ahead of the runner, or whoever waits right beside them could face either way.
        const auto pack=game.chasePack(front,front[0].p+V3(dir(front[0].yaw)*10.f,0),models);
        line.spots.fill(plan.origin);
        for (std::size_t i=0;i<order.size();++i) line.spots[order[i]]=pack[i];
    }
    line.plan=plan;
    post(game,Room::Everyone,line);
    enter(game,line);
}

void sendName(Room& room,std::uint8_t to) {
    Writer out(Kind::Name);
    for (const char byte:room.mine.value_or("")) out.put(byte);
    post(room,to,true,std::move(out));
}

// What the player has begun, for everyone to know. Those who are asked now get a word on the road.
void sendOffer(Room& room,std::uint8_t to,std::uint8_t now) {
    const auto& plan=room.offers[room.self].plan;
    if (plan) for (int seat=0;seat<Room::Seats;++seat) if ((now>>seat)&1) room.seen[seat].asked=room.time;
    Writer out(Kind::Offer);
    out.put(now);
    out.put(std::uint8_t(plan.has_value()));
    if (plan) writePlan(out,*plan);
    post(room,to,true,std::move(out));
}

void hearOffer(Game& game,int seat,Reader& in) {
    Room& room=game.room;
    const std::uint8_t now=in.get<std::uint8_t>();
    std::optional<Room::Plan> plan;
    if (in.below(2)) plan=readPlan(in,*game.city);
    if (!in.done()) return;
    if (plan && plan->request && (!(room.event.racing&bit(seat)) || plan->request!=room.plan.request)) return;
    room.offers[seat].plan=plan;
    if (plan && (now&plan->asked&bit(room.self))) room.offers[seat].since=room.time;
}

void missed(Game& game,std::string notice) {
    game.room.waiting=false;
    if (!game.called) return;
    game.called.reset();
    if (game.setup()) game.selection=game.race.startRow();
    game.notify(std::move(notice));
}

void closePicker(Game& game) {
    if (!game.theirs) return;
    game.theirs->event=0;
    if (game.choosing()) game.raceAction(Action::Back);
    if (game.joining()) game.raceAction(Action::Back);
    else game.theirs.reset();
}

// A refusal goes only to the requester. A cancellation ends the same call on every Mac.
void refuse(Room& room,int by,std::uint32_t request,std::uint8_t to) {
    Writer out(Kind::Call);
    out.put(std::uint8_t(0));
    out.put(std::uint8_t(by));
    out.put(request);
    post(room,to,true,std::move(out));
}

void sendCall(Game& game,std::uint8_t to=Room::Everyone) {
    Room& room=game.room;
    const Room::Call& call=room.call;
    Writer out(Kind::Call);
    out.put(call.id);
    out.put(std::uint8_t(call.by));
    out.put(call.joined);
    out.put(call.until);
    writePlan(out,call.plan);
    post(room,to,true,std::move(out));
}

void callOff(Game& game) {
    Room& room=game.room;
    const Room::Call call=std::exchange(room.call,{});
    if (!room.guest()) refuse(room,call.by,call.plan.request,Room::Everyone);
    if (call.by==room.self && call.plan.request==room.request) missed(game,"Nobody joined");
    if (game.theirs && game.theirs->event==call.id) {
        closePicker(game);
        game.notify("Invite cancelled");
    }
}

void hearCall(Game& game,Reader& in) {
    Room& room=game.room;
    Room::Call call;
    call.id=in.get<std::uint8_t>();
    call.by=in.below(Room::Seats);
    if (!call.id) {
        const auto request=in.get<std::uint32_t>();
        if (!in.done()) return;
        if (room.call.id && room.call.by==call.by && room.call.plan.request==request) callOff(game);
        else if (call.by==room.self && request==room.request) missed(game,"Invite unavailable");
        return;
    }
    call.joined=in.get<std::uint8_t>();
    call.until=in.get<double>();
    call.plan=readPlan(in,*game.city);
    if (!in.done() || call.id==room.event.id || call.until>room.clock+2*AnswerTime || !room.member(call.by)) return;
    if (call.by==room.self && (!game.called || call.plan.request!=room.request)) return;
    if (room.call.id && room.call.id!=call.id) callOff(game);
    if (call.id==room.call.id && game.awaiting() && (call.plan.asked&bit(room.self))) call.joined|=room.call.joined&bit(room.self);
    call.joined&=room.members;
    room.call=call;
    if (call.by==room.self) room.waiting=false;
}

// Only the host closes the roster, after processing all answers and departures in this frame.
void answered(Game& game) {
    Room& room=game.room;
    Room::Call& call=room.call;
    if (!call.id) return;
    const auto caller=bit(call.by);
    call.joined&=room.members;
    for (int seat=0;seat<Room::Seats;++seat) if (room.ping[seat]==Room::Silent) call.joined&=std::uint8_t(~bit(seat));
    const std::uint8_t awaited=(call.plan.intro ? call.plan.asked : room.event.racing)&room.members;
    if (!(call.joined&caller)) callOff(game);
    else if (room.clock<call.until && (awaited&~call.joined)) return;
    else if (!(call.joined&~caller)) callOff(game);
    else start(game);
}

void cancel(Game& game,int seat,int by,std::uint32_t request) {
    Room& room=game.room;
    auto& wish=room.wishes[seat];
    if (by==seat && wish && wish->request==request) wish.reset();
    if (!room.call.id || room.call.by!=by || room.call.plan.request!=request) return;
    if (room.call.by==seat) callOff(game);
    else if (room.call.joined&bit(seat)) {
        room.call.joined&=std::uint8_t(~bit(seat));
        room.call.plan.asked&=std::uint8_t(~bit(seat));
        sendCall(game);
    }
}

// Is anybody but this seat in the middle of the event?
bool busy(const Room& room,int seat) {
    const Room::Event& event=room.event;
    for (int who=0;who<Room::Seats;++who)
        if (who!=seat && ((event.driving>>who)&1) && (event.tag || room.time<std::max(event.go,room.seen[who].drove)+Away)) return true;
    return false;
}

// Into the event that was called, the one that is running, or what this friend began alone.
void join(Game& game,int seat,int by,int id,std::uint8_t model,std::uint8_t paint) {
    Room& room=game.room;
    if (!room.member(seat) || room.ping[seat]==Room::Silent) return;
    if (by<Room::Seats && id) {
        Room::Call& call=room.call;
        if (id!=call.id || by!=call.by || !room.member(by) || room.clock>=call.until ||
            !(call.plan.asked&bit(seat)) || (call.joined&bit(seat))) return;
        if (!eligible(*game.city,call.plan,model)) return;
        call.model[seat]=model;
        call.paint[seat]=paint;
        call.joined|=bit(seat);
        sendCall(game);
        return;
    }
    if (seat!=room.self && room.seen[seat].time<0) return;
    if (by<Room::Seats && game.apart(by)) {
        const Room::Plan& plan=*room.offers[by].plan;
        if (by==seat || room.call.id || !((plan.asked>>seat)&1) || busy(room,seat) || !eligible(*game.city,plan,model)) return;
        if (plan.mode) {
            // Against the friend it starts anew.
            room.call={issue(room),std::uint8_t(bit(by)|bit(seat)),by,room.time,plan};
            room.call.plan.intro=true;
            room.call.model[seat]=model;
            room.call.paint[seat]=paint;
            start(game);
        } else if (by!=room.self) {
            room.seen[seat].into=by;
            Writer out(Kind::Join);
            for (const std::uint8_t byte:{std::uint8_t(seat),std::uint8_t(0),model,paint}) out.put(byte);
            post(room,std::uint8_t(by),true,std::move(out));
        } else if (alone(game.race)) open(game,opened(game,seat,model,paint));
    } else if ((by<Room::Seats ? (room.event.racing>>by)&1 : by==Room::Everyone && id==room.event.id) && game.eventOpen(seat)) {
        bool asked=(room.plan.asked&bit(seat))!=0;
        for (int who=0;who<Room::Seats;++who)
            if ((room.event.racing&bit(who)) && room.offers[who].plan && (room.offers[who].plan->asked&bit(seat))) asked=true;
        if (!asked || !eligible(*game.city,room.plan,model)) return;
        Lineup line=running(game);
        line.late=std::int8_t(seat);
        line.people|=bit(seat);
        line.driving|=bit(seat);
        line.present|=bit(seat);
        // A late hunter can occupy the seat of a runner who left.
        line.plan.runners&=std::uint8_t(~bit(seat));
        line.caught&=std::uint8_t(~bit(seat));
        line.model[seat]=line.plan.own ? model : line.plan.model;
        line.paint[seat]=paint;
        post(game,Room::Everyone,line);
        enter(game,line);
    }
}

// A guest hands over the race they began alone, for the friend who was let in.
void takeIn(Game& game,int seat,const Lineup& line) {
    Room& room=game.room;
    const int late=line.late;
    if (late<0 || !room.member(late) || line.lead!=seat || line.by!=seat || line.plan.mode || line.driving!=line.people ||
        line.people!=(bit(seat)|bit(late)) || std::exchange(room.seen[late].into,-1)!=seat) return;
    if (!game.apart(seat)) join(game,late,seat,0,line.model[late],line.paint[late]); // Another friend was quicker.
    else if (!room.call.id && !busy(room,late)) open(game,line);
}

void hold(Game& game) {
    game.room.waiting=true;
    game.notify(std::string(Room::Held));
}

// Whether what this seat asks for is held until everybody is done.
bool held(const Room& room,const Room::Plan& plan,int seat) {
    // The host, and whoever has asked others into it, can take everyone back to the grid in the middle of a race.
    const bool reset=(!seat || room.offers[seat].plan) && !plan.intro && ((room.event.driving>>seat)&1);
    return (room.call.id && room.call.by!=seat) || (busy(room,seat) && !reset);
}

// Two friends press for another go at once.
bool twice(const Room& room,bool intro) {return !intro && room.time-room.started<2 && room.started>0;}

void consider(Game& game,Room::Plan plan,int seat) {
    Room& room=game.room;
    const auto reject=[&] {
        if (seat==room.self) missed(game,"Invite unavailable");
        else refuse(room,seat,plan.request,std::uint8_t(seat));
    };
    plan.asked&=std::uint8_t(room.members&~bit(seat));
    // A fresh Ask is never an answer to a different call. Only current participants may restart.
    if (!plan.request || room.call.id || !room.member(seat) || room.ping[seat]==Room::Silent ||
        (plan.intro ? !plan.asked : !(room.event.racing&bit(seat)) || !(room.event.racing&room.members&~bit(seat))) ||
        (seat!=room.self && twice(room,plan.intro))) {
        reject();
        return;
    }
    if (held(room,plan,seat)) {
        if (plan.intro) reject();
        else room.wishes[seat]=plan;
        return;
    }
    room.wishes[seat].reset();
    // A friend may have replaced a runner while the rematch was waiting.
    if (!plan.intro && room.event.tag && plan.mode) plan.runners=room.event.runners;
    room.call={issue(room),std::uint8_t(bit(seat)|(plan.intro ? 0 : room.event.racing&room.members)),seat,room.clock+AnswerTime,plan};
    if (!plan.intro) {
        // Rematches keep the agreed grid, even if a driver's latest position packet predates the start.
        const Lineup prior=running(game);
        std::copy_n(prior.model.begin(),Room::Seats,room.call.model.begin());
        std::copy_n(prior.paint.begin(),Room::Seats,room.call.paint.begin());
    }
    if (seat==room.self) room.waiting=false;
    sendCall(game);
}

void hearFinish(Game& game,int seat,Reader& in) {
    Room& room=game.room;
    Race& race=game.race;
    const int event=in.get<std::uint8_t>(),entrant=in.below(Race::Field);
    const float time=in.get<float>();
    if (!in.done() || event!=room.event.id || room.event.tag) return;
    const bool computer=entrant==Race::Field-1 || !((room.event.racing>>entrant)&1);
    if (computer ? seat!=room.event.lead : entrant!=seat) return;
    if (!computer) settle(room,seat,time);
    if (!event || race.event!=event || entrant==room.self) return;
    auto& r=race.rivals[room.slot(entrant)];
    const Course& course=game.city->courses[race.course];
    if (r.progress.finish>0 || (r.driver==Driver::Friend)==computer || time>race.elapsed+.5f ||
        time<course.length()*float(course.laps)/SpeedLimit) return;
    r.progress.finish=time;
}

void hearMessage(Game& game,const Room::Message& message) {
    Room& room=game.room;
    const int seat=message.seat;
    if (seat==room.self || !room.member(seat) || message.bytes.empty() || message.bytes.size()>16384) return;
    Reader in{message.bytes};
    const Kind kind=in.get<Kind>();
    const bool host=room.guest() && seat==0;
    const int street=game.streetOf(seat);
    if (fleeting(message)) {
        if (kind==Kind::Cars) hearCars(game,seat,in);
        else if (kind==Kind::World && host) hearWorld(game,in);
        return;
    }
    // Every one of these can be about other cars.
    if (kind==Kind::Traffic) {
        game.swapStreet(street);
        if (host || !room.guest()) hearStreet(game,seat,in);
        game.swapStreet(street);
        return;
    }
    if (room.budget[seat]<1) return;
    --room.budget[seat];
    switch (kind) {
    case Kind::Break: hearBreaks(game,seat,in); break;
    case Kind::Dents:
        game.swapStreet(street);
        hearDents(game,seat,in);
        game.swapStreet(street);
        break;
    case Kind::Finish: hearFinish(game,seat,in); break;
    case Kind::Ask: {
        const Room::Plan plan=readPlan(in,*game.city);
        if (!room.guest()) {
            if (in.done()) consider(game,plan,seat);
            else if (plan.request) refuse(room,seat,plan.request,std::uint8_t(seat));
        }
        break;
    }
    case Kind::Start: {
        const Lineup line=readLineup(in,*game.city);
        if (!in.done() || line.go<=room.time-3600 || line.go>=room.time+30) break;
        if (!room.guest()) takeIn(game,seat,line);
        else if (host && (line.id!=game.race.event || line.late>=0)) {
            room.known|=line.people; // Whoever has left by now leaves this one as well.
            enter(game,line);
        }
        break;
    }
    case Kind::Call: if (host) hearCall(game,in); break;
    case Kind::Join: {
        const int who=in.get<std::uint8_t>(),id=in.get<std::uint8_t>();
        const std::uint8_t model=std::uint8_t(in.below(ModelCount)),paint=std::uint8_t(in.below(FinishCount));
        if (who<Room::Seats && id && in.get<std::uint32_t>()!=room.call.plan.request) break;
        if (!in.done()) break;
        if (!room.guest()) join(game,seat,who,id,model,paint);
        else if (host && who!=room.self && room.member(who) && alone(game.race) && eligible(*game.city,planned(game),model)) {
            Writer out(Kind::Start);
            writeLineup(out,opened(game,who,model,paint));
            post(room,0,true,std::move(out));
        }
        break;
    }
    case Kind::Offer: hearOffer(game,seat,in); break;
    case Kind::Shot: hearShot(game,seat,in); break;
    case Kind::Tag: {
        const int event=in.get<std::uint8_t>(),runner=in.below(Room::Seats);
        const float time=in.get<float>();
        if (!room.guest() && in.done() && event==room.event.id) judge(game,seat,runner,time);
        break;
    }
    case Kind::Verdict: {
        const int event=in.get<std::uint8_t>();
        const auto outcome=in.get<Outcome>();
        const auto caught=in.get<std::uint8_t>();
        const float time=in.get<float>();
        const unsigned escaped=outcome==Outcome::TimedOut ? in.get<std::uint8_t>() : 0;
        if (host && in.done() && event==room.event.id && room.event.tag && time>=0 && time<=room.event.limit &&
            outcome>=Outcome::Tagged && outcome<=Outcome::Caught && !(caught&escaped) &&
            !((caught|escaped)&~room.event.runners) && (outcome!=Outcome::TimedOut || escaped))
            end(game,outcome,caught,time,escaped);
        break;
    }
    case Kind::Quit: {
        const int event=in.get<std::uint8_t>();
        if (event) {
            if (in.done() && event==room.event.id) withdraw(game,seat);
        } else if (!room.guest()) {
            const int by=in.below(Room::Seats);
            const auto request=in.get<std::uint32_t>();
            if (in.done()) cancel(game,seat,by,request);
        }
        break;
    }
    case Kind::Name: {
        // Nobody has joined, for the others, before they have a name.
        const bool fresh=room.names[seat].empty();
        room.names[seat]=Room::legible({reinterpret_cast<const char*>(in.bytes.data()),in.bytes.size()});
        if (room.names[seat].empty()) room.names[seat]=Room::plain(seat);
        if (fresh) game.notify(room.name(seat)+" joined");
        break;
    }
    default: break;
    }
}

// A guest's own street cars drive on for as long as they are in sight, while the host's come in.
void follow(Game& game) {
    game.traffic.own();
    game.traffic.seat=game.room.self;
    for (TrafficCar& car:game.traffic.cars) car.id=-car.id;
    ++game.room.street[0].round;
}

// Setup and pause each gain a row with friends around. Keep the one in focus.
void meet(Game& game,std::uint8_t friends) {
    Race& race=game.race;
    if (race.craft) return; // Repopulate the invite rows when back in free roam.
    const bool more=friends && !race.friends,less=!friends && race.friends;
    const int start=race.startRow(),settings=race.settingsRow();
    const auto rows=race.setupRows();
    const auto buttons=race.pauseRows();
    race.friends=friends;
    game.evenSides();
    if (!more && !less) return;
    if (game.joining()) return;
    const bool pairing=game.screen==Screen::Phone && game.beforePhone==Screen::Race && !race.active;
    int& row=game.eventSelection>=0 ? game.eventSelection : pairing ? game.phoneSelection : game.selection;
    if (game.setup() || pairing) {
        const auto now=race.setupRows();
        if (row>=start) row=row==settings ? race.settingsRow() : race.startRow();
        else row=int(std::ranges::find(now,rows[row])-now.begin())%int(now.size());
    } else if (game.screen==Screen::Race && !race.finished()) {
        const auto now=race.pauseRows();
        row=int(std::ranges::find(now,buttons[row])-now.begin())%int(now.size());
    }
}

// An open menu gains or loses rows with the room. Keep it on one that is there.
void refocus(Game& game) {
    if (game.eventSelection>=0 && !game.race.active && !game.choosing()) game.eventSelection=game.race.settingsRow();
    if (game.screen==Screen::Race && !game.race.active) game.selection=game.race.startRow();
    if (game.screen==Screen::Phone && game.beforePhone==Screen::Race && !game.race.active) game.phoneSelection=game.race.startRow();
    if (game.screen==Screen::Pause && !game.settingsRow(game.selection)) game.selection=0;
}

void arrive(Game& game) {
    Room& room=game.room;
    game.race.event=0; // Of an earlier room.
    if (game.race.active) game.exitRace();
    if (game.screen==Screen::Time) game.screen=Screen::Drive;
    room.entered=room.session;
    room.own={room.guest(),game.timeFixed,game.weather.fixed,game.localSeconds,game.weather.phase};
    room.known=bit(room.self);
    room.names={};
    room.event={};
    room.call={};
    room.seen={};
    room.offers={};
    room.wanted=255;
    room.waiting=false;
    game.lostInvite=false;
    room.wishes={};
    game.called.reset();
    room.time=room.clock;
    room.sent=room.shared=room.started=room.moved=0;
    room.wrecked=0;
    room.wrecks={};
    room.budget.fill(60);
    game.race.company=Room::Seats-1;
    game.race.skill=std::max(game.race.lowest(),game.race.skill);
    for (auto& r:game.race.rivals) r={};
    game.roomRegroup(game.race);
    room.street={};
    if (room.guest()) follow(game);
    else game.traffic.own();
    refocus(game);
}

void depart(Game& game) {
    Room& room=game.room;
    abandonGrid(game,-1);
    if (game.wanting() && !game.race.active) game.lostInvite=true;
    room.entered=-1;
    room.call={};
    room.offers={};
    room.wishes={};
    room.waiting=false;
    closePicker(game);
    missed(game,"Connection lost");
    // A race goes on without the others, against the computers. Only a Chase needs them.
    const bool shared=!game.race.active || (game.race.event && game.race.tag());
    if (!shared && game.race.event) {
        for (int seat=0;seat<Room::Seats;++seat) if (seat!=room.self) withdraw(game,seat);
        for (auto& r:game.race.rivals) if (r.driver==Driver::Friend) r.here=r.solid=false;
    } else room.event={};
    game.race.company=0;
    game.race.friends=0;
    if (shared) {
        dismiss(game,"");
        for (auto& r:game.race.rivals) r={};
    }
    if (room.phase==Room::Lost) game.notify(room.ping[0]==Room::Silent ? "Connection lost" : "The host left");
    if (room.own.guest) {
        game.timeFixed=room.own.timeFixed;
        game.weather.fixed=room.own.weatherFixed;
        if (game.timeFixed) game.localSeconds=room.own.local;
        if (game.weather.fixed) game.weather.seek(room.own.phase);
    }
    game.otherStreets={};
    game.myStreet=0;
    game.traffic.own();
    game.traffic.decisionClock=0;
    refocus(game);
}

void sendCars(Game& game) {
    Room& room=game.room;
    Race& race=game.race;
    // Whoever flies or sails has their car waiting on its pad.
    const bool away=game.mode()!=night::Mode::Road;
    const Vehicle waiting=away ? game.waitingCar() : Vehicle{};
    const Vehicle& car=away ? waiting : game.player;
    const double since=room.time-room.sent;
    // Tell a knock at once. The other half of it is being solved elsewhere.
    if (since<StateInterval-.004 && !(since>.01 && car.crashAge<=float(since))) return;
    Writer out(Kind::Cars);
    out.put(race.active ? race.event : std::uint8_t(0));
    out.put(room.time);
    // What our car has just given each friend's. Every state repeats it, so a lost one does no harm.
    const auto recent=[&](const Race::Rival& r) {
        return r.person() && room.time-r.feed.given.last<Apart && len2(r.feed.given.sum.velocity)>Lean*Lean;
    };
    out.put(std::uint8_t(std::count_if(race.rivals.begin(),race.rivals.end(),recent)));
    for (int slot=0;slot<int(race.rivals.size());++slot) if (const auto& r=race.rivals[slot]; recent(r)) {
        out.put(std::uint8_t(room.seat(slot)));
        out.pack<std::uint16_t>(float(room.time-r.feed.given.time),BoutScale);
        writeKnock(out,r.feed.given.sum);
    }
    writeCar(out,room.self,car,game.paint(),room.cuts,
             car.crashAge<.06f ? V2{} : pathPush(car,room.sentVelocity,since),
             heldUp(car,room.sentPlace,room.sentVelocity,since),
             race.event ? race.player.distance : OffCourse,!away && game.filtered.handbrake,game.paused(),away);
    if (away) writeCraft(out,game);
    room.sentVelocity=car.velocity.xy();
    room.sentPlace=car.p;
    room.sent=room.time;
    if (len2(car.velocity)>4) room.seen[room.self].drove=room.time;
    if (race.active && race.event && !race.tag() && room.event.lead==room.self) for (int slot=0;slot<int(race.rivals.size());++slot) {
        auto& r=race.rivals[slot];
        if (r.remote() || !r.here) continue;
        writeCar(out,room.seat(slot),r.car,r.finish,r.cuts,pathPush(r.car,r.feed.heard,room.time-r.feed.heardAt),
                 heldUp(r.car,r.feed.p,r.feed.heard,room.time-r.feed.heardAt),
                 r.progress.distance,false,false);
        r.feed.heard=r.car.velocity.xy();
        r.feed.heardAt=room.time;
        r.feed.p=r.car.p;
    }
    post(room,Room::Everyone,false,std::move(out));
}

void referee(Game& game) {
    Room& room=game.room;
    if (room.time-room.shared>=WorldInterval) {
        room.shared=room.time;
        sendWorld(game,Room::Everyone);
    }
    const Room::Event& event=room.event;
    if (event.tag && !event.over) {
        const float clock=float(room.time-event.go)-room.plan.head;
        // The last one at large may leave after the others were caught.
        if (!event.hunters() || !event.atLarge()) {
            const bool won=event.hunters() && (event.caught || event.priorCatch);
            verdict(game,won ? Outcome::Tagged : Outcome::Abandoned,event.caught,clamp(clock,0.f,event.limit));
        } else if (clock>=event.limit+TagGrace) verdict(game,Outcome::TimedOut,event.caught,event.limit);
    }
    answered(game);
    for (int seat=0;seat<Room::Seats;++seat) {
        auto& wish=room.wishes[seat];
        if (!room.member(seat)) wish.reset();
        if (!wish || room.call.id || busy(room,seat) || room.time<event.home+Breath) continue;
        const Room::Plan plan=*wish;
        wish.reset();
        consider(game,plan,seat);
    }
}

} // namespace

// Each axis by itself, or a body rocking on its springs leaves nothing for the heading.
void settle(V3& gap,V3& rate,float hardest) {
    for (float V3::*axis:{&V3::x,&V3::y,&V3::z}) {
        const float size=std::abs(gap.*axis),closing=std::min(12.f*size,std::sqrt(1.2f*hardest*size));
        rate.*axis+=clamp((std::copysign(closing,-(gap.*axis))-rate.*axis)*48.f,-hardest,hardest)*FixedDt;
        gap.*axis+=rate.*axis*FixedDt;
    }
}

std::string Room::legible(std::string_view text,bool typing) {
    // Of the letters past ASCII, up to U+017F, one of the fonts lacks these.
    constexpr std::array missing{0xad,0x114,0x115,0x12c,0x12d,0x132,0x133,0x138,0x13f,0x140,0x149,0x14e,0x14f,0x17f};
    std::string name;
    int letters=0;
    for (std::size_t i=0,bytes;i<text.size() && letters<NameLength;i+=bytes) {
        const auto at=[&](std::size_t k) {return k<text.size() ? int(static_cast<unsigned char>(text[k])) : 0;};
        const bool two=(at(i)&0xe0)==0xc0 && (at(i+1)&0xc0)==0x80;
        const int letter=two ? (at(i)&0x1f)<<6 | (at(i+1)&0x3f) : at(i);
        bytes=two ? 2 : 1;
        if (two ? letter<=0xa0 || letter>0x17f || std::ranges::find(missing,letter)!=missing.end() : letter<' ' || letter>'~') continue;
        if (letter==' ' && name.empty()) continue;
        name.append(text,i,bytes);
        ++letters;
    }
    while (!typing && !name.empty() && name.back()==' ') name.pop_back();
    return name;
}

void Game::rename(std::string_view name) {
    room.mine=Room::legible(name);
    if (room.together()) sendName(room,Room::Everyone);
}

void Game::hostRoom() {
    room.phase=Room::Starting;
    ++room.session;
    room.members=room.direct=0;
    room.code={};
    room.inbox.clear();
    room.outbox.clear();
}

bool Game::joinRoom(std::string_view text) {
    std::array<char,Room::CodeLength> code{};
    std::size_t count=0;
    for (const char c:text) {
        if (std::isspace(static_cast<unsigned char>(c)) || c=='-') continue;
        if (!std::isalnum(static_cast<unsigned char>(c)) || count==code.size()) return false;
        code[count++]=char(std::toupper(static_cast<unsigned char>(c)));
    }
    if (count!=code.size()) return false;
    hostRoom();
    room.phase=Room::Joining;
    room.code=code;
    return true;
}

void Game::leaveRoom() {
    hostRoom();
    room.phase=Room::Alone;
}

bool Game::roomBegin(float delta) {
    if (room.entered>=0 && (!room.together() || room.entered!=room.session)) depart(*this);
    if (!room.together() || room.self<0 || room.self>=Room::Seats || !std::isfinite(room.clock)) {
        room.inbox.clear();
        room.outbox.clear();
        return false;
    }
    if (room.entered<0) arrive(*this);
    for (float& budget:room.budget) budget=std::min(60.f,budget+20.f*std::min(1.f,delta));

    // Steps end at the shared clock, less the part of a step still owed.
    const double due=room.clock-accumulator-std::min(.125f,delta);
    const double late=due-room.time;
    room.time+=std::abs(late)>.05 ? late : .1*late;

    for (int seat=0;seat<Room::Seats;++seat) {
        if (seat==room.self || !((room.known^room.members)&bit(seat))) continue;
        room.known^=bit(seat);
        auto& r=race.rivals[room.slot(seat)];
        if (room.known&bit(seat)) {
            room.budget[seat]=60;
            room.seen[seat]={};
            if (r.driver==Race::Rival::Driver::Friend) {
                r.feed={};
                r.car.damage={};
            }
            room.street[seat]={};
            room.names[seat].clear();
            sendName(room,std::uint8_t(seat));
            if (room.offers[room.self].plan) sendOffer(room,std::uint8_t(seat),0);
            if (!room.guest()) {
                sendWorld(*this,std::uint8_t(seat));
                roomBreaks(std::uint8_t(seat),true);
                if (room.call.id) sendCall(*this,std::uint8_t(seat));
                if (room.event.racing && !room.event.over) post(*this,std::uint8_t(seat),running(*this));
            }
        } else {
            withdraw(*this,seat);
            room.call.joined&=std::uint8_t(~bit(seat));
            room.call.plan.asked&=std::uint8_t(~bit(seat));
            room.plan.asked&=std::uint8_t(~bit(seat));
            for (auto& offer:room.offers) if (offer.plan) offer.plan->asked&=std::uint8_t(~bit(seat));
            for (auto& wish:room.wishes) if (wish) wish->asked&=std::uint8_t(~bit(seat));
            room.wishes[seat].reset();
            for (auto& seen:room.seen) if (seen.into==seat) seen.into=-1;
            room.seen[seat]={};
            room.offers[seat]={};
            if (!race.active && wanting() && !(room.members&race.friends&room.wanted)) lostInvite=true;
            room.wanted&=std::uint8_t(~bit(seat));
            if (r.driver==Race::Rival::Driver::Friend) r.here=r.solid=false;
            if (seat!=0) notify(room.name(seat)+" left");
        }
    }
    // Only the newest states of each friend matter. Events are never skipped here.
    std::array<int,Room::Seats> spare{};
    for (const auto& message:room.inbox) if (fleeting(message)) ++spare[message.seat%Room::Seats];
    for (const auto& message:room.inbox) {
        if (fleeting(message) && spare[message.seat%Room::Seats]-->3) continue;
        hearMessage(*this,message);
    }
    room.inbox.clear();
    abandonGrid(*this,-1);
    meet(*this,room.members&std::uint8_t(~bit(room.self)));
    if (room.call.id && !room.member(room.call.by)) callOff(*this);
    if (room.guest()) {
        if (room.call.id && room.clock>=room.call.until+Shown) callOff(*this);
        if (called && !room.waiting && (!room.call.id || room.call.by!=room.self) && room.clock>=called->go) {
            goOn();
            notify("Invite unavailable");
        }
        if (race.company && !traffic.seat) follow(*this);
    }
    if (theirs && !awaiting()) {
        const auto call=invitation(theirs->joins);
        if (!call || theirs->event!=(call->running ? 0 : room.call.id)) {
            closePicker(*this);
            notify("Too late to join");
        }
    }
    return true;
}

void Game::roomStep() {
    room.time+=FixedDt;
    if (Room::StreetCars && !room.guest()) for (int i=0;i<int(otherStreets.size());++i) if (i!=myStreet) {
        swapStreet(i);
        if (fillStreet(i)) {
            // On the open road they see the host race by, but none of them is in the way.
            Vehicle racer=player;
            racer.overboard=true;
            if (i) racer.p.z+=1.e4f;
            traffic.clock=room.time;
            traffic.tick(*city,racer,seconds,FixedDt,0,racer.p);
            roomBreaks(Room::Everyone,false);
        }
        swapStreet(i);
    }
    traffic.clock=room.time;
    if (race.active && race.craft) return;
    makeRoom(race);
    for (int slot=0;slot<int(race.rivals.size());++slot) {
        auto& r=race.rivals[slot];
        follow(*this,r);
        followCraft(*this,r);
        if (!r.remote() || !r.car.damage.live()) continue;
        Vehicle& car=r.car;
        const bool freeRoam=!race.active && slot<race.company;
        if (freeRoam && r.here)
            car.damage.advance(spec(car.model),car.body(),car.velocity,*city,FixedDt,car.road,car.yawRate);
        const int seat=room.seat(slot);
        if (!freeRoam || !r.person() || !r.solid || r.feed.time<0 || r.feed.menu || paused() ||
            !room.member(seat) || room.ping[seat]==Room::Silent || friendRacing(seat)) stopWatchingFire(car.damage);
    }
    if (mode()!=night::Mode::Boat) friendWakes();
    if (race.active && race.tag()) {
        // Look at whoever is closest on the other side, and stay with them until somebody is clearly closer.
        const unsigned others=race.event ? room.event.others(race.mode==Race::Mode::Chase) : 0;
        const auto gap=[&](int slot) {
            const auto& r=race.rivals[slot];
            return r.here && ((others>>room.seat(slot))&1) ? len2(r.car.p-player.p) : std::numeric_limits<float>::infinity();
        };
        for (int slot=0;others && slot<race.company;++slot) if (gap(slot)<.6f*gap(race.foe)) race.foe=slot;
        return;
    }
    if (race.active) {
        for (auto& r:race.rivals) if (r.remote() && r.racing()) {
            locate(*this,r);
            if (r.driver==Driver::Host && r.feed.time>=0 && room.time-r.feed.time>Alone) takeOver(*this,r);
        }
        return;
    }
    // The later seat makes room on the road or on first meeting at the starting garage.
    // Friends can share every other garage pad, including Hangar 3.
    if (mode()!=night::Mode::Road || room.time-room.moved<1 || len2(player.velocity)>1) return;
    const int pad=nearbyGarage();
    if (pad>=0 && (room.moved>0 || GaragePads[pad].pad.road!=city->garage.road)) return;
    for (int slot=0;slot<race.company && room.seat(slot)<room.self;++slot) {
        const auto& r=race.rivals[slot];
        if (!r.here || r.solid || len2(r.car.velocity)>1 || !overlaps(player,r.car,-.1f)) continue;
        room.moved=room.time;
        setVehicleAside(*this);
        return;
    }
}

// After a silence a friend can come back inside of us. Nobody is hit then, both only slide out of each other.
void Game::slipOut(float dt) {
    if (player.overboard || player.freeMotion() || len2(player.velocity)<1) return;
    for (const auto& r:race.rivals) {
        if (!r.remote() || !r.here || r.solid || r.car.overboard || room.time-r.feed.time>Solid) continue;
        const V2 out=wayOut(player,r.car,(r.car.p-player.p).xy(),.15f);
        player.p+=V3{unit(out)*std::min(len(out),2.5f*dt),0};
    }
}

void Game::roomEnd() {
    sendCars(*this);
    if (Room::StreetCars) sendStreet(*this);
    if (!room.guest()) referee(*this);
    // Nobody can come along once it is over, or once the others have gone on to another event.
    if (auto& plan=room.offers[room.self].plan; plan && (!race.active || race.finished() || (race.event && race.event!=room.event.id))) {
        plan.reset();
        sendOffer(room,Room::Everyone,0);
    }
    // Nobody is taking these away. Keep the events and drop the stale states.
    if (room.outbox.size()>256) std::erase_if(room.outbox,[](const auto& m) {return !m.reliable;});
    if (room.outbox.size()>1024) room.outbox.clear();
}

void Game::roomBreaks(std::uint8_t to,bool all) {
    Writer out(Kind::Break);
    out.put(room.time);
    const auto at=out.bytes.size();
    out.put(std::uint8_t(0));
    for (const Breakage& hit:traffic.broken) {
        // Every step ages the old ones before it adds its own.
        if ((!all && hit.age>0) || out.bytes[at]==BreakLimit) continue;
        ++out.bytes[at];
        out.put(hit.source.base);
        out.pack<std::int8_t>(hit.direction.x,127);
        out.pack<std::int8_t>(hit.direction.y,127);
        out.pack<std::uint8_t>(hit.speed,2);
        out.pack<std::uint16_t>(hit.age,100);
    }
    if (out.bytes[at]) post(room,to,true,std::move(out));
}

bool Game::eventOpen(int seat) const {
    const Room::Event& event=room.event;
    if (!event.id || event.over || !event.racing || ((event.racing>>seat)&1)) return false;
    // A race is open until the first one is home, a Chase while there is time left to catch anybody.
    return event.tag ? event.atLarge() && event.hunters() && room.time<event.go+room.plan.head+event.limit-15
                     : event.driving==event.racing;
}

std::optional<Game::Invitation> Game::invitation(int from) const {
    if (!room.together()) return {};
    const Room::Call& call=room.call;
    const bool joined=(call.joined>>room.self)&1;
    const auto wanted=[&](int seat) {return from<0 || seat==from;};
    if (call.id && room.member(call.by) && wanted(call.by) && (joined || (room.clock<call.until && (call.plan.asked&bit(room.self)))))
        return Invitation{call.by,&call.plan,float(std::max(0.,call.until-room.clock)),joined,false};
    std::optional<Invitation> newest;
    if (wanted(room.event.lead) && eventOpen(room.self) && ((room.plan.asked>>room.self)&1)) newest=Invitation{room.event.lead,&room.plan,-std::numeric_limits<float>::infinity(),false,true};
    for (int seat=0;seat<Room::Seats;++seat) {
        const auto& offer=room.offers[seat];
        if (seat==room.self || !wanted(seat) || !offer.plan || !((offer.plan->asked>>room.self)&1)) continue;
        // There is one event at a time.
        const bool own=apart(seat);
        if (own ? room.call.id || busy(room,room.self) : !eventOpen(room.self)) continue;
        const float left=float(offer.since+Room::Notice-room.time);
        if (!newest || left>newest->wait) newest=Invitation{seat,own ? &*offer.plan : &room.plan,left,false,true};
    }
    return newest;
}

void Game::joinEvent() {
    if (!joining() || awaiting()) return;
    const Race& next=*theirs;
    if (next.needsLaunchCar(*city)) {
        notify("Jump races need class C or higher.");
        return;
    }
    const auto call=invitation(next.joins);
    if (!call || call->joined || next.event!=(call->running ? 0 : room.call.id) ||
        next.tag()!=(call->plan->mode!=0) || (!next.tag() && next.course!=call->plan->course)) {
        closePicker(*this);
        notify("Too late to join");
        return;
    }
    room.offers[call->seat].since=-1.e9;
    const bool own=call->running && apart(call->seat);
    const std::uint8_t who=call->running && !own ? Room::Everyone : std::uint8_t(call->seat);
    const std::uint8_t id=own ? 0 : call->running ? room.event.id : room.call.id;
    const auto model=std::uint8_t(next.choice),color=std::uint8_t(eventPaint(next));
    if (call->running) closePicker(*this);
    if (!room.guest()) {
        join(*this,room.self,who,id,model,color);
        return;
    }
    if (!call->running) room.call.joined|=bit(room.self);
    Writer out(Kind::Join);
    for (const std::uint8_t byte:{who,id,model,color}) out.put(byte);
    if (!call->running) out.put(room.call.plan.request);
    post(room,0,true,std::move(out));
}

void Game::roomRequest(bool again,bool intro) {
    if (awaiting() || !room.together() || room.entered!=room.session || (room.guest() && twice(room,intro))) return;
    if (race.needsLaunchCar(*city)) {
        notify("Jump races need class C or higher.");
        return;
    }
    Room::Plan plan=again && race.event==room.event.id ? room.plan : planned(*this);
    plan.asked&=std::uint8_t(room.members&~bit(room.self));
    if (room.call.id || (intro && !plan.asked)) {
        notify("Invite unavailable");
        return;
    }
    plan.intro=intro;
    plan.model=std::uint8_t(race.choice);
    plan.paint=std::uint8_t(eventPaint(race));
    if (!++room.request) ++room.request;
    plan.request=room.request;
    called=race.anew();
    called->go=room.clock+AnswerTime;
    if (room.guest()) {
        if (!intro && held(room,plan,room.self)) hold(*this);
        Writer out(Kind::Ask);
        writePlan(out,plan);
        post(room,0,true,std::move(out));
    } else {
        consider(*this,plan,room.self);
        if (room.wishes[room.self]) hold(*this);
    }
}

void Game::goOn() {
    if (!awaiting()) return;
    const bool caller=called.has_value();
    const int by=caller ? room.self : room.call.by;
    const auto request=caller ? room.request : room.call.plan.request;
    if (caller) missed(*this,"Invite cancelled");
    if (!room.guest()) cancel(*this,room.self,by,request);
    else {
        if (caller && room.call.by==room.self) room.call={};
        else if (!caller) room.call.joined&=std::uint8_t(~bit(room.self));
        Writer out(Kind::Quit);
        out.put(std::uint8_t(0));
        out.put(std::uint8_t(by));
        out.put(request);
        post(room,0,true,std::move(out));
    }
    if (!caller) closePicker(*this);
}

std::uint8_t Game::invitable() const {
    std::uint8_t seats=0;
    if (race.active && !race.finished()) for (int seat=0;seat<Room::Seats;++seat)
        if (((race.friends>>seat)&1) && (race.event ? race.event==room.event.id && eventOpen(seat) : !busy(room,seat))) seats|=bit(seat);
    return seats;
}

void Game::invite(std::uint8_t seats) {
    auto& plan=room.offers[room.self].plan;
    if (!plan) {
        plan=race.event ? room.plan : planned(*this);
        plan->asked=0;
    }
    plan->asked|=seats;
    sendOffer(room,Room::Everyone,seats);
}

std::vector<int> Game::invitees() const {
    std::vector<int> seats;
    for (int seat=0;seat<Room::Seats;++seat) if ((race.friends>>seat)&1) seats.push_back(seat);
    if (seats.size()>1 && (race.friends&~room.wanted)) seats.push_back(Room::Seats);
    return seats;
}

void Game::want(int seat) {
    lostInvite=false;
    invitee=seat;
    if (seat>=Room::Seats) room.wanted=255;
    else room.wanted^=race.friends&bit(seat);
    evenSides();
}

std::vector<int> Game::team(bool fleeing) const {
    std::vector<int> seats;
    for (int seat=0;seat<Room::Seats;++seat)
        if ((seat==room.self || ((race.friends&room.wanted)>>seat&1)) && flees(seat)==fleeing) seats.push_back(seat);
    return seats;
}

void Game::changeSide(int seat) {
    const auto move=[&](int who) {
        if (who==room.self) race.mode=race.mode==Race::Mode::Chase ? Race::Mode::Escape : Race::Mode::Chase;
        else room.fleeing^=bit(who);
    };
    const auto mine=team(flees(seat)),others=team(!flees(seat));
    if (!std::ranges::count(mine,seat)) return;
    if (mine.size()==1 && others.size()>1) return notify("At least one on each side");
    // Two of them change places.
    if (mine.size()==1 && !others.empty()) move(others.front());
    move(seat);
    mover=seat;
}

void Game::evenSides() {
    if (!race.tag() || !wanting()) return;
    for (const bool fleeing:{false,true}) if (team(fleeing).empty())
        for (int seat:team(!fleeing)) if (seat!=room.self) {room.fleeing^=bit(seat);break;}
}

void Game::roomRegroup(Race& next) const {
    next.company=room.together() ? Room::Seats-1 : 0;
    for (int slot=0;slot<next.company;++slot) {
        auto& r=next.rivals[slot];
        const auto& old=race.rivals[slot];
        r.driver=Race::Rival::Driver::Friend;
        r.here=r.solid=false;
        if (old.driver!=r.driver || !old.here) {
            r.progress.distance=OffCourse;
            // After a solo event keep the friend's expiry, but wait for a newer pose before showing the car.
            if (race.active && !race.company && !next.active) {
                const double stamp=room.seen[room.seat(slot)].time;
                if (stamp>=0) r.feed={.time=stamp,.until=stamp+Shown};
            }
            continue;
        }
        r=old;
        r.progress={};
        r.progress.distance=OffCourse;
    }
    if (next.company) next.rivals.back().here=next.rivals.back().solid=false;
}

void Game::roomQuit() {
    if (awaiting()) goOn();
    if (race.event) quit(*this,race.event);
    if (room.offers[room.self].plan) {
        room.offers[room.self]={};
        sendOffer(room,Room::Everyone,0);
    }
}

void Game::roomFinish(int slot,float time) {
    const int entrant=slot<0 ? room.self : room.seat(slot);
    Writer out(Kind::Finish);
    out.put(race.event);
    out.put(std::uint8_t(entrant));
    out.put(time);
    post(room,Room::Everyone,true,std::move(out));
    if (slot<0) settle(room,room.self,time);
}

void Game::roomTag() {
    const float clock=race.clock();
    if (race.mode!=Race::Mode::Chase || race.finished() || clock<=0 || clock>race.limit() || player.wreck.safe()) return;
    for (int slot=0;slot<race.company;++slot) {
        auto& r=race.rivals[slot];
        const int seat=room.seat(slot);
        if (!r.touched || r.car.wreck.safe() || !((room.event.atLarge()>>seat)&1)) continue;
        if (!room.guest()) {
            judge(*this,room.self,seat,clock);
            continue;
        }
        float& told=r.stalled;
        if (told>0 && clock-told<.5f) continue;
        told=clock; // Once is enough, unless we stay in contact without an answer.
        Writer out(Kind::Tag);
        out.put(race.event);
        out.put(std::uint8_t(seat));
        out.put(clock);
        post(room,0,true,std::move(out));
    }
}

} // namespace night

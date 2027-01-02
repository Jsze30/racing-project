#include "NSGame.h"

namespace night {

float propSpeed(skyport::Craft craft,float power) {
    if (skyport::helicopter(craft))
        return (5+21*power)*lerp(1.f,.68f,smooth(4,16,skyport::airframe(craft).halfSpan));
    if (skyport::drone(craft)) return 27+112*power;
    return 19+120*power;
}

namespace {
using Pilot=Airfield::Pilot;
constexpr float PitchThreshold=.12f;
constexpr float YawLead=.19f; // Seconds the nose leads a rudder turn.
float yawLead(float horizontal2) {return YawLead*smooth(.08f,.86f,horizontal2);}
constexpr float TaxiSpeed=18.f,RolloutSpeed=36.f;
constexpr float TaxiTop=24.f; // As fast as it drives without takeoff power.
constexpr float Dry=.9f; // Full power without the afterburner.
constexpr float SpoolDown=12.f;
constexpr float ApproachPace=Pilot::ApproachPace; // Airbrake fade speed as a share of takeoff speed.
constexpr float NudgeSpeed=14.f; // Slower than this, running into something only pushes a plane back.

using skyport::Airframe;
using skyport::Engine;

const skyport::Runway* stripAt(V2 p,float margin=0) {
    for (const auto& strip:skyport::Runways)
        if (p.x>=strip.a.x && p.x<=strip.b.x && std::abs(p.y-strip.a.y)<skyport::Runway::width*.5f-margin) return &strip;
    return nullptr;
}

// What wheels, floats or a belly would meet here.
struct Footing {float z; bool water;};
Footing footing(const Game& game,V2 p) {
    const float z=flightSurface(*game.city,p),level=waterLevel(p);
    if (z>level+.02f) return {z,false};
    return {game.sea.at(p).z,true};
}

bool propeller(const Airframe& type) {return type.engine==Engine::Piston || type.engine==Engine::Turboprop;}
float availablePower(const Airfield::Flight& plane) {return 1-.48f*plane.damage;}

// Keep the runway roll long enough to feel the airframe's weight. Open up
// the extra climbing power with airspeed, without a step at liftoff.
float thrustAt(const Airframe& type,float speed) {
    const float pace=speed/type.top;
    const bool heavy=type.kind==skyport::Kind::Big;
    if (propeller(type)) {
        const float launch=type.kind==skyport::Kind::Stunt ? .88f : heavy ? .64f : type.floats ? .57f :
                           skyport::warbird(type) ? .36f : .49f;
        const float running=lerp(launch,1.12f,smooth(.92f,1.90f,speed/type.rotate));
        return type.thrust*lerp(running,1.f,smooth(.55f,.94f,pace));
    }
    const float launch=heavy ? .51f : type.engine==Engine::Ion ? 1.02f : type.engine==Engine::Fan ? .70f :
                       lerp(.78f,.5f,smooth(18,33,type.nose+type.tail));
    const float running=lerp(launch,heavy ? 1.08f : 1.32f,smooth(.82f*type.rotate,.55f*type.top,speed));
    return type.thrust*lerp(running,1.f,smooth(.55f,.97f,pace));
}

// What the engine gives of that. The afterburner shoves on past it, and past the level speed.
float shareAt(const Airframe& type,float speed,float power) {
    return std::min(1.f,power/Dry)+smooth(Dry,1.f,power)*lerp(.6f,propeller(type) ? .16f : .32f,smooth(.25f,.95f,speed/type.top));
}

void turnBack(Game& game) {
    if (game.race.active && game.race.craft) return game.recoverCraft();
    auto& pilot=game.pilot;
    auto& plane=pilot.plane;
    const V2 out=unit(plane.p.xy()-Pilot::Center,{0,1});
    // Even when leaving vertically over downtown, resume above the highest roof.
    const float radius=std::min(len(plane.p.xy()-Pilot::Center),Pilot::Radius-1650.f);
    plane.p={Pilot::Center+radius*out,clamp(plane.p.z,radius>7200 ? 500.f : 1120.f,2100.f)};
    plane.pitch=plane.roll=plane.climb=0;
    plane.yaw=heading(-out);
    plane.stow=1;
    const auto& type=skyport::airframe(plane.craft);
    const bool rotor=skyport::rotorcraft(plane.craft);
    const float slow=1.7f*type.rotate;
    plane.speed=rotor ? 0.f : clamp(plane.speed,slow,std::max(slow,.6f*type.top));
    plane.tilt=rotor ? 1.5f : 0.f;
    if (rotor) plane.stage=Airfield::Stage::Away;
    plane.velocity={-plane.speed*out,0};
    pilot.bankRate=pilot.pitchRate=pilot.yawRate=pilot.outside=0;
    pilot.load=pilot.lift=1;
    pilot.stick={};
    pilot.stall=pilot.grounded=false;
    pilot.highAlpha=pilot.stuntLatched=false;
    game.cutToCraft();
    game.notify("Back in the flight area");
}

// Help close to a landing. A pilot who lines up with a runway and lets go is brought down onto it.
struct Approach {
    float bank=0,sink=0;    // Bank toward the centre line and descent for a pilot who lets go.
    float pace=0;           // Speed to hold on the way down, zero for none.
    float limit=1.e6f;      // Fastest sink this close to the ground.
    float clearance=1.e6f;  // Of the main wheels.
    float ground=0;         // Its height below the plane.
};
Approach approaching(Game& game,const Controls& input) {
    auto& pilot=game.pilot;
    const auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    Approach out;
    const Footing below=footing(game,p.p.xy());
    out.ground=below.z;
    const bool held=std::exchange(pilot.landing,false); // On its way down it is not given up so easily.
    pilot.inReach=false;
    if (pilot.highAlpha || (game.race.active && game.race.craft) || p.p.z>Shelf+900) return out;
    const float height=std::max(0.f,p.p.z-below.z);
    const bool alighting=below.water && type.floats && p.speed<1.54f*type.rotate;
    if (p.stow<=.5f || alighting) {
        out.clearance=height;
        if (!below.water || type.floats) out.limit=1.3f+.30f*height;
    }
    const V3 along=unit(p.velocity,{dir(p.yaw),0});
    if (len2(along.xy())<.25f) return out;
    const float course=heading(along.xy()),way=std::cos(course)>0 ? 1.f : -1.f;
    const bool idle=input.throttle<.05f && !input.takeoff && !input.nitro;
    const skyport::Runway* best=nullptr;
    float to=0,aside=0; // Metres to the threshold, and south of the centre line.
    for (const auto& strip:skyport::Runways) {
        const float half=.5f*(strip.b.x-strip.a.x),ahead=-half-way*(p.p.x-.5f*(strip.a.x+strip.b.x)),off=p.p.y-strip.a.y;
        const float left=ahead+2*half; // Of the paving.
        const float axis=std::abs(wrapAngle(course-(way>0 ? 0.f : Pi)));
        // The bridges stand in the way of the two northern ones.
        if (ahead>(strip.planes ? 4200.f : 300.f) || std::abs(off)>(held ? 250 : 70)+(held ? .45f : .3f)*std::max(0.f,ahead) || axis>radians(held ? 65.f : lerp(16.f,42.f,smooth(100,900,ahead)))) continue;
        if (left<(height>15 ? 700.f : 150.f) || height>.13f*(left-600)) continue;
        if (!best || std::abs(off)<std::abs(aside)) {best=&strip; to=ahead; aside=off;}
    }
    if (!best || std::abs(along.z)>.35f) {
        if (idle && alighting && height<25) out.sink=1+.12f*height;
        return out;
    }
    // Straight after takeoff the same runway still lies below.
    pilot.inReach=pilot.aloft>12 || to>0;
    if (!idle || !pilot.inReach) return out;
    pilot.landing=true;
    // Meet the centre line on the arc of an easy turn, and keep the wings level close to the ground.
    const float gap=std::abs(aside),arc=p.speed*p.speed/(.55f*Gravity);
    const float turn=std::copysign(std::min({gap/std::max(200.f,2.2f*p.speed),std::sqrt(2*gap/arc),lerp(.06f,.7f,smooth(12,70,height))}),aside);
    const float error=wrapAngle((way>0 ? -turn : Pi+turn)-course);
    const float steepest=std::min(Pilot::turnBank(type),radians(lerp(8.f,50.f,smooth(15,110,height))));
    out.bank=clamp(std::atan(error*p.speed*.7f/Gravity),-steepest,steepest);
    out.sink=to>0 ? p.speed*std::min(.13f,height/(to+250)) : 1.1f+.20f*height;
    // Not beside it, nor while it still swings across the line: low down it cannot turn back.
    const float astray=std::max(gap,3*std::abs(p.velocity.y));
    if (astray>20 && height<70 && height>10) out.sink=std::max(.01f,out.sink*smooth(60,20,astray));
    if (to>0 || height>10) out.pace=type.rotate*lerp(1.22f,1.5f,smooth(300,2200,to));
    return out;
}

bool handsOffApproach(const Pilot& pilot,const Controls& input) {
    return pilot.landing && !input.stick && !input.takeoff && !input.nitro && !input.handbrake &&
           input.throttle==0 && input.brake==0 && input.pitch==0 && input.steer==0 && input.rudder==0;
}

void spool(Pilot& pilot,const Controls& input,const Approach& help,float dt) {
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    pilot.brake=input.handbrake ? 1.f : sat(input.brake);
    const bool engaged=input.nitro && !pilot.taxiing();
    const bool burning=burnBottle(pilot.nitro,pilot.boost,pilot.spent,engaged,dt,1,NitroRefill);
    const bool gas=input.throttle>0 || input.takeoff || engaged;
    if (pilot.grounded && !pilot.taxiing() && !gas) {
        // Out of the landing it slows down by itself. Nose down is the brake there.
        if (input.pitch<-.5f) pilot.brake=1;
        else if (p.stage==Airfield::Stage::Away && input.pitch<=PitchThreshold && p.speed>TaxiSpeed) pilot.brake=std::max(pilot.brake,.55f);
    }
    const bool braking=pilot.brake>0 && !burning;
    if (help.pace>0) pilot.brake=std::max(pilot.brake,sat((p.speed-1.08f*help.pace)/20));
    pilot.throttle=braking ? 0.f : engaged ? lerp(Dry,1.f,pilot.boost) : input.takeoff ? Dry : Dry*sat(input.throttle);
    // Only a hands-off runway approach can add power. A transmitter's
    // throttle stays authoritative even when the lever is all the way down.
    const bool assist=help.pace>0 && p.tilt<=.75f && handsOffApproach(pilot,input);
    const float target=pilot.taxiing() ? .12f+.26f*pilot.throttle :
                       assist ? .25f*Dry*smooth(help.pace,.84f*help.pace,p.speed) : pilot.throttle;
    const float response=type.engine==Engine::Ion ? 13.f : type.engine==Engine::Piston ? 11.f :
                         type.engine==Engine::Turboprop ? 7.f : 6.5f*type.agility;
    p.power=damp(p.power,target*availablePower(p),burning ? 40.f : p.power<target ? response : SpoolDown,dt);
}

// During a burst, release a digital axis as soon as the key comes up.
// A tap is a small correction and a held key still reaches full travel.
float tapDuringBurst(float at,float to,float rate,float dt,float ramp=0) {
    if (at*to<=0) at=0;
    return approach(at,to,(rate+ramp*std::abs(at))*dt);
}

// How far the hands have moved the stick and the pedals. A key builds up, so that a tap is a small correction.
void hands(Pilot& pilot,const Controls& input,float flying,float dt) {
    const auto follow=[&](float& at,float to,float quick) {
        to=clamp(to,-1,1);
        const bool back=to*at<=0 || std::abs(to)<std::abs(at);
        at=approach(at,to,(back ? 10.f : input.analog ? 14.f : quick)*dt);
    };
    const float pitch=pilot.stick.y;
    if (input.fire && !input.analog) pilot.stick.x=tapDuringBurst(pilot.stick.x,input.steer,5,dt);
    else follow(pilot.stick.x,input.steer,8);
    // A key crosses centre on reversal, even during a burst. Keep the
    // quicker stick response for analog input and deliberate pitch-ups.
    follow(pilot.stick.y,input.pitch,9);
    const float target=clamp(input.pitch,-1,1);
    const bool returning=pitch*(target-pitch)<0;
    const float rate=input.analog || pilot.highAlpha ? (returning ? 6.5f : 3.5f) :
                     pitch*target<0 ? 7.5f : returning ? 6.f : 2.8f;
    pilot.stick.y=lerp(pilot.stick.y,approach(pitch,target,rate*dt),flying);
    if (input.fire && !input.stick) pilot.stick.z=tapDuringBurst(pilot.stick.z,input.rudder,5.5f,dt);
    else follow(pilot.stick.z,input.rudder,8);
}

// Control surfaces, flaps and propellers follow what the pilot and the flight model do.
void actuate(Pilot& pilot,const Controls& input,float dt) {
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    // The fans that hold up a hovering plane work hard, whatever the throttle says.
    const bool rotor=skyport::rotorcraft(p.craft);
    const bool supported=type.hover && !pilot.grounded && p.damage<1 && !rotor;
    const float work=supported ? std::max(p.power,.4f*p.tilt) : p.power;
    p.spin=std::remainder(p.spin+propSpeed(p.craft,work)*dt,Tau);
    if (rotor || p.damage>=1) return;
    const float ratio=p.speed/type.rotate;
    const float rolling=pilot.grounded ? input.steer : .3f*input.steer+pilot.bankRate/radians(type.rollRate);
    auto& s=p.surfaces;
    s.elevator=damp(s.elevator,clamp(input.pitch,-1,1),14,dt);
    s.aileron=damp(s.aileron,clamp(rolling,-1,1),14,dt);
    s.rudder=damp(s.rudder,clamp(input.rudder+(pilot.grounded ? input.steer : .2f*input.steer),-1,1),14,dt);
    s.brake=damp(s.brake,pilot.brake*(pilot.grounded ? smooth(4,TaxiSpeed,p.speed) : 1.f),10,dt);
    const float flap=pilot.grounded ? (p.power>.25f || p.speed>12 ? .5f : 0.f) : 1-smooth(1.2f,1.8f,ratio);
    s.flap=approach(s.flap,flap,.6f*dt);
    if (type.hover) p.tilt=damp(p.tilt,1.5f*(1-smooth(.75f,1.25f,ratio)),4,dt);
}

float airbrakeDrag(float speed,float deployment) {
    return deployment*(Pilot::BrakeGrab+Pilot::BrakeDrag*speed*speed);
}

// Highest nose on the ground that still keeps the tail off it.
float rotation(const Airframe& type) {
    return std::min(radians(10),std::asin(sat((.4f*type.height-.3f)/type.tail)));
}

// Angle of the wing to the air that carries this load.
float incidenceFor(float load,float pressure) {return clamp((load/std::max(.16f,pressure)-.13f)*.136f,-.17f,.225f);}

// Course a plane without steering follows down a strip it is nearly lined up with.
float alongStrip(const skyport::Runway& strip,V2 at,float yaw,float lean) {
    const float off=clamp((at.y-strip.a.y)*.01f,-lean,lean);
    return wrapAngle((std::cos(yaw)>0 ? -off : Pi+off)-yaw);
}

// From driving like a car to the takeoff run, and back after a landing.
void phase(Pilot& pilot,const Controls& input) {
    using Stage=Airfield::Stage;
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    const bool gas=input.throttle>0 || input.takeoff;
    pilot.fresh|=!gas && input.pitch<=PitchThreshold;
    if (p.stage==Stage::Taxi) {
        // A trigger or a lever has no key of its own for the takeoff. Pushed on a runway, or pulled up in a plane that needs none, it is one.
        const bool analog=input.pad || input.tilt || input.stick;
        const auto* strip=stripAt(p.p.xy());
        const bool ready=strip && std::abs(alongStrip(*strip,p.p.xy(),p.yaw,.07f))<radians(12);
        if (input.takeoff || (analog && ((ready && input.throttle>.6f) || (type.hover && input.pitch>.5f)))) p.stage=Stage::LineUp;
        else return;
    }
    if (p.stage==Stage::Away) {
        // A held landing flare still belongs to the flight. Release it before a touch-and-go.
        if (gas && input.pitch<=PitchThreshold) p.stage=Stage::LineUp;
        else if (p.speed<TaxiSpeed) {
            p.stage=Stage::Taxi;
            pilot.fresh=false;
        }
    } else if (!gas && p.speed<TaxiSpeed && (!type.hover || pilot.brake>0)) p.stage=Stage::Taxi;
}

// Taxi, takeoff run and rollout on paving, grass or water. Return false after running into something at speed.
bool roll(Game& game,const Controls& input,float dt) {
    auto& pilot=game.pilot;
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    const Footing here=footing(game,p.p.xy());
    const float steer=clamp(input.rudder+input.steer,-1,1);
    float v=dot(p.velocity.xy(),dir(p.yaw)); // Rolls back a little after nudging something.
    const float speed=std::abs(v),ratio=speed/type.rotate;
    // Nose wheel steering gives way to a smaller rudder correction down the runway. Long planes turn wider.
    const float arc=lerp(8.f,16.f,smooth(20,70,type.nose+type.tail));
    float yaw=steer*v/(arc+speed*speed/6.6f);
    if (const auto* strip=stripAt(p.p.xy()); strip && steer==0) {
        const float error=alongStrip(*strip,p.p.xy(),p.yaw,.07f);
        if (std::abs(error)<radians(18)) yaw+=clamp(error,-.12f,.12f)*smooth(12,30,speed);
    }
    pilot.yawRate=damp(pilot.yawRate,yaw,15,dt);
    p.yaw=wrapAngle(p.yaw+pilot.yawRate*dt);

    const bool grass=!here.water && airfieldGrass(*game.city,p.p.xy());
    const bool taxi=p.stage==Airfield::Stage::Taxi;
    // Dry is a limit on engine power, not on the range of the taxi pedal.
    const float gas=taxi && pilot.fresh ? pilot.throttle/Dry : 0.f;
    // Floats plough at first and then rise onto their steps.
    const float friction=here.water ? .4f+1.5f*smooth(1,9,speed)*(1-.6f*smooth(.45f,.8f,ratio)) :
                         grass ? 1.1f+.02f*speed : taxi && gas==0 ? 1.6f : .20f;
    // Until the wing settles, some weight is still off the wheels. The big transports can also reverse thrust.
    const bool heavy=type.kind==skyport::Kind::Big;
    const float grip=1-.42f*smooth(.55f,1.3f,ratio);
    const float wheels=heavy ? 5.7f : skyport::warbird(type) ? 3.75f : type.stance>0 ? 5.f : 10.f;
    const float reverse=heavy && p.craft!=skyport::Craft::B2 ? (propeller(type) ? 3.2f : 2.f)*smooth(10,35,speed) : 0.f;
    const float wheelBrake=pilot.brake*(here.water ? 3.6f : reverse+grip*(grass ? 5.5f : wheels*lerp(1.f,.75f,game.weather.wet)));
    // Keep the airbrake working on rollout and stow it as the plane slows to taxi speed.
    const float deployed=pilot.brake*smooth(TaxiSpeed,RolloutSpeed,speed);
    const float drag=.00022f*speed*speed+airbrakeDrag(speed,deployed*(propeller(type) ? .38f : heavy ? .46f : .7f));
    const float slowing=(friction+wheelBrake+drag)*dt;
    v=approach(v,0,slowing);
    // The brake backs up a plane that already stands, as in a car. One held since the landing only holds it.
    if (!taxi) pilot.parked=-1;
    else if (pilot.brake==0) pilot.parked=0;
    else if (pilot.parked>=0 && (speed<.3f || v<0)) pilot.parked+=dt;
    if (pilot.parked>.3f) v=std::max(v-(slowing+2.2f*pilot.brake*dt),-4.5f);
    else if (gas>0) v=std::max(v,std::min(v+slowing+5.5f*dt,gas*TaxiTop));
    else if (!taxi) v+=thrustAt(type,speed)*shareAt(type,speed,std::max(0.f,p.power-(pilot.throttle==0 ? .02f : 0.f)))*dt;

    const V2 next=p.p.xy()+dir(p.yaw)*(v*dt);
    const Footing there=footing(game,next);
    const float rise=there.z-here.z;
    if (rise>.3f && rise>.4f*std::abs(v)*dt) { // A wall or a kerb too high to climb.
        if (speed>NudgeSpeed) return false;
        p.velocity={dir(p.yaw)*(v>0 ? -1.3f : .6f),0};
        p.speed=len(p.velocity);
        return true;
    }
    p.velocity={dir(p.yaw)*v,0};
    p.speed=std::abs(v);
    p.climb=0;
    if (rise<-.6f) { // Off the edge of a quay.
        pilot.grounded=false;
        pilot.aloft=0;
        p.stage=Airfield::Stage::Away;
        p.p={next,p.p.z};
        return true;
    }
    p.p={next,damp(p.p.z,there.z,here.water ? 9.f : 30.f,dt)};

    const bool pull=input.pitch>PitchThreshold;
    const bool ready=p.stage==Airfield::Stage::LineUp && pull && pilot.brake==0;
    const bool rotating=ready && !type.hover && ratio>.7f;
    // A tail wheel comes up with the speed. Floats lift their bows until they plane.
    float nose=radians(type.stance)*(1-smooth(.3f,.6f,ratio));
    if (here.water) nose=radians(4.5f)*smooth(.12f,.3f,ratio)*(1-smooth(.5f,.8f,ratio));
    // The nose comes up with the speed, and the wheels leave once the wing carries the plane.
    if (rotating) nose=std::max(nose,rotation(type)*smooth(.7f,1.05f,ratio));
    p.pitch=approach(p.pitch,nose,radians(rotating ? (heavy ? 4.f : 6.f) : 14.f)*dt);
    p.roll=damp(p.roll,0,9,dt);
    p.stow=type.floats && here.water ? approach(p.stow,1,.74f*dt) : 0.f;
    if ((rotating && ratio>=1 && p.pitch>=std::min(incidenceFor(1,ratio*ratio),.9f*rotation(type))) || (ready && type.hover)) {
        p.stage=Airfield::Stage::Away;
        pilot.grounded=false;
        pilot.yawRate=0;
        pilot.aloft=0;
        p.climb=p.velocity.z=.05f;
        p.p.z+=p.velocity.z*dt;
    }
    return true;
}

// Fade to the wing reference only as the horizon passes through a loop.
float horizonAssist(float upright) {return smooth(0,.7f,upright);}

// A push or a climb correction should lower the nose without swinging it out of the turn.
V3 pitchDownAxis(V3 along,V3 normal) {
    const V3 vertical=unit(Up-along*along.z,normal);
    return unit(lerp(normal,vertical,horizonAssist(normal.z)),normal);
}

// Most the wing carries in a steady turn, in g.
float strongest(const Airframe& type,float pressure) {
    return std::min(type.pull,pressure*lerp(1.65f,2.8f,smooth(.76f,1.15f,pressure)));
}

// Drag of the airframe and of the wing at this load.
float dragAt(const Airframe& type,float speed,float density,float load2,float stow) {
    const float pace=speed/type.top,ratio=speed/type.rotate;
    // Warbirds keep what a dive gave them and zoom back up on it.
    const float shape=type.engine==Engine::Piston && pace>1 ? pace : pace*pace;
    // Long wings pay less for their lift, so a flying wing glides far on little power.
    const float slender=clamp(.44f*(type.nose+type.tail)/type.halfSpan,.3f,1.1f);
    const float induced=.68f*slender*load2/std::max(.35f,ratio*ratio*density);
    // Beyond a steady bank the extra pull spends speed even at full power.
    // Soften the loss near rotation speed so the pilot can finish a loop and climb out.
    const float limit=type.thrust*lerp(.45f,1.28f,smooth(1.12f,2.08f,ratio));
    const float effort=smooth(.40f,1.f,load2/(type.pull*type.pull));
    const float liftDrag=lerp(induced/(1+induced/limit),limit,effort);
    return type.thrust*shape*density*(1.8f-.8f*stow)+liftDrag;
}

float densityAt(float z) {return std::exp(-std::max(0.f,z-Shelf)/10100.f);}

float engineAt(const Airframe& type,float speed,float power,float density) {
    return thrustAt(type,speed)*shareAt(type,speed,power)*std::sqrt(density);
}

// Betaflight Actual Rates divided by the full-stick rate. Device dead zones and
// endpoint calibration come first. Zero expo keeps the original fixed-wing curve.
float eased(float stick,float centre=.4f,float expo=0) {
    const float x=clamp(stick,-1,1),square=x*x;
    return x*lerp(centre,1.f,std::abs(x)*lerp(1.f,square*square,expo));
}

// What the crew and the wing feel of a load, in g. It never passes what this plane is built for.
float felt(float lift,float pull) {
    const float easy=.6f*pull,size=std::abs(lift);
    return size<=easy ? lift : std::copysign(easy+.4f*pull*(1-std::exp((easy-size)/(1.6f*pull))),lift);
}

// Read the cut before spool replaces the previous throttle command. A pull
// already in progress on the way round a loop must not become a pitch-up.
bool startHighAlpha(const Game& game,const Controls& input) {
    const auto& pilot=game.pilot;
    const auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    if (skyport::alphaLimit(type)<=0 || p.stow<.7f || p.tilt>.75f || input.nitro) return false;
    const bool brake=input.brake>.5f || input.handbrake;
    if (!brake && (input.takeoff || input.throttle>=.08f)) return false;
    const bool cut=pilot.throttle>.15f || p.power>.04f;
    // A keyboard pilot has time to move from gas to pitch. Use the engine's
    // decay after a dry-power cut as a clock, only for a fresh level pull.
    const float remaining=Dry*availablePower(p)*std::exp(-SpoolDown*.8f);
    const bool freshKey=!input.analog && pilot.stick.y<PitchThreshold && p.power>remaining;
    if (!cut && !brake && !freshKey) return false;
    const Frame body=p.frame();
    const float ratio=p.speed/type.rotate;
    const bool vertical=cut && (skyport::vectoring(type) || type.kind==skyport::Kind::Stunt) &&
                        body.x.z>.92f && body.z.z>-.1f && p.climb>.88f*p.speed && ratio>.45f;
    const bool pitchUp=(skyport::vectoring(type) || type.kind==skyport::Kind::Jet) &&
                       input.pitch>.7f && pilot.stick.y<.7f && body.z.z>.75f &&
                       std::abs(p.climb)<.3f*p.speed && ratio>1.1f && ratio<3.6f;
    return (vertical || pitchUp) && p.p.z-flightSurface(*game.city,p.p.xy())>35.f;
}

// At high incidence the plane's attitude can no longer be reconstructed from
// its velocity. Keep the airframe moving around its own axes, even at zero
// airspeed, and let thrust, drag and weight move the centre of mass.
void highAlpha(Pilot& pilot,const Controls& input,float dt) {
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    const Frame body=p.frame();
    const V3 before=p.velocity,along=unit(before,body.x);
    const float speed=len(before),density=densityAt(p.p.z);
    const float ratio=speed/type.rotate,pressure=ratio*ratio*density;
    const float axial=dot(along,body.x),side=dot(along,body.y);
    const float alpha=std::atan2(-dot(along,body.z),axial);
    const float broadside=1-sat(axial*axial);
    hands(pilot,input,1,dt);
    const float pull=eased(pilot.stick.y);
    const float vector=skyport::vectoring(type) ? sat(p.power/Dry) : 0.f;
    const float flow=smooth(.15f,1.3f,ratio);
    const float wash=propeller(type) ? .28f*sat(p.power/Dry) : 0.f;
    const float tail=std::max(flow,wash);
    const float yaw=eased(pilot.stick.z)*radians(38)*tail;
    const float joining=pilot.stuntLatched ? 0.f : smooth(.6f,.98f,axial)*smooth(.15f,.45f,ratio);
    const float rudder=joining*speed*yaw/Gravity;
    // The wing unloads as the nose comes up. The engine still pushes along
    // the fuselage even when there's no airflow across the controls.
    const float sweep=smooth(radians(59),radians(14),std::abs(alpha));
    const float limit=std::min(2.3f,strongest(type,pressure));
    const float lift=clamp(pressure*(.13f+alpha/.136f),-limit,limit)*sweep;
    pilot.lift=damp(pilot.lift,lift,14,dt);
    pilot.load=felt(pilot.lift,type.pull);
    pilot.stall=pressure<.58f || sweep<.45f;
    const float drag=dragAt(type,speed,density,pilot.lift*pilot.lift+rudder*rudder,p.stow)+
                     density*speed*speed*(.0056f*broadside+.0018f*std::max(0.f,-axial))+
                     airbrakeDrag(speed,pilot.brake)*flow;
    const V3 normal=unit(cross(along,body.y),body.z);
    const V3 span=cross(normal,along);
    const V3 acceleration=body.x*engineAt(type,speed,p.power,density)-Up*Gravity+
                          (normal*pilot.lift+span*rudder)*Gravity-along*drag;
    p.velocity+=acceleration*dt;
    p.p+=(before+p.velocity)*(.5f*dt);
    p.speed=len(p.velocity);
    p.climb=p.velocity.z;

    // A vertical cut coasts up on momentum. Hold the nose near vertical
    // while rising, without using a horizon angle that wraps when inverted.
    const float rising=smooth(.55f,.9f,along.z)*smooth(.65f,.92f,body.x.z);
    if (pilot.throttle>.1f || input.pitch<-.1f || p.climb<-.12f*speed-4.f ||
        (rising<.5f && (input.pitch<.25f || ratio<.8f))) pilot.stuntLatched=false;
    const float hold=pilot.stuntLatched ? rising : 0.f;
    const float target=pilot.stuntLatched ? std::max(0.f,pull)*skyport::alphaLimit(type)*smooth(.65f,1.1f,ratio) : 0.f;
    // Tail first, pick the same nose-down direction on both sides of the
    // atan2 seam. Airspeed, not the sign of a tiny velocity, restores control.
    const float error=axial<0 && alpha<0 && body.x.z>.45f ? -Pi : target-alpha;
    const float aim=lerp(error,body.z.z-.05f,hold);
    const float authority=std::max(tail,vector);
    const float rate=radians(lerp(38.f,110.f,authority))*std::max(smooth(0,12,speed),authority);
    pilot.pitchRate=damp(pilot.pitchRate,clamp(aim*3.6f,-rate,rate),8,dt);
    pilot.bankRate=damp(pilot.bankRate,eased(pilot.stick.x)*Pilot::rollLimit(type,ratio,pilot.load),8,dt);
    // As the wing takes over, steer the path too. A held pedal should
    // settle into a turn instead of keeping a permanent sideslip.
    const float track=dot(acceleration,span)/std::max(1.f,speed);
    const float lead=yawLead(len2(along.xy()))*yaw;
    const float steer=lerp(yaw,track+3.f*lead,joining);
    pilot.yawRate=damp(pilot.yawRate,steer+3.f*side*smooth(0,30,speed),7,dt);
    const V3 angles=frameAngles(body.compose(pose({},pilot.yawRate*dt,pilot.pitchRate*dt,pilot.bankRate*dt)));
    p.yaw=angles.x;
    p.pitch=angles.y;
    p.roll=angles.z;
    // In fly() pitchRate is relative to travel, and yaw has a small lead.
    // Match both before handing control back, including in a roll.
    const float pathRate=dot(acceleration,normal)/std::max(1.f,speed);
    if (!pilot.stuntLatched && axial>.986f && ratio>.45f && std::abs(side+lead)<.035f &&
        std::abs(pilot.pitchRate-pathRate)<.6f) {
        pilot.pitchRate-=pathRate;
        pilot.yawRate=yaw;
        pilot.highAlpha=false;
    }
}

// The stick asks for turn rates, so that a held one goes all the way round in every axis, and the plane flies on
// where it points when the pilot lets go. The path is resolved in the wind frame: the wing turns it, the engine acts
// along the fuselage, and drag and gravity slow a climb.
void fly(Pilot& pilot,const Controls& input,const Approach& help,float dt) {
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    const Frame body=p.frame();
    const float speed=len(p.velocity);
    const V3 along=unit(p.velocity,body.x);
    const V3 span=unit(cross(body.z,along),body.y);
    const V3 normal=cross(along,span);
    const float density=densityAt(p.p.z);
    const float ratio=speed/type.rotate;
    const float pressure=ratio*ratio*density;
    const float flow=smooth(.20f,.78f,ratio);
    const float jets=std::sin(p.tilt); // Share of the weight that tilted engines can carry.
    pilot.stall=jets<.2f && pressure<(pilot.stall ? .76f : .58f);

    const float height=p.p.z-help.ground;
    const float settled=std::max(smooth(6,11,pilot.aloft),smooth(200,420,height));
    const float flying=settled*smooth(.8f,1.5f,pressure);
    // Low airspeed limits lift, not how quickly the pilot releases a key.
    hands(pilot,input,input.analog ? flying : settled,dt);
    const float pitch=pilot.stick.y,rudder=eased(pilot.stick.z);
    const float travel=std::abs(pitch);
    const float key=std::copysign(lerp(travel,smooth(0,1,travel),.65f),pitch);
    const float elevator=lerp(eased(pitch),key,input.analog ? 0.f : settled);
    const bool idle=input.steer==0 && input.rudder==0;
    const float quick=std::sqrt(type.agility);
    const float liftResponse=20*(type.kind==skyport::Kind::Big ? type.agility : quick);
    const float horizontal2=std::max(0.f,1-along.z*along.z);
    const float maximum=std::max(1.6f*jets,strongest(type,pressure));

    const float bank=std::atan2(-span.z,normal.z);
    const float available=Pilot::rollLimit(type,ratio,pilot.load);
    float demand=eased(pilot.stick.x)*available;
    // The plane follows a phone to the bank it is held at. Turned all the way it rolls on. Held level, it lets the landing help steer.
    if (input.tilt && std::abs(input.steer)<.97f)
        demand=clamp(wrapAngle(Pilot::turnBank(type)*input.steer+help.bank*smooth(.3f,.1f,std::abs(input.steer))-bank)*5*quick,-available,available);
    // Without a hand on the stick it keeps its bank, and only a small one levels itself.
    else if (idle && pilot.landing && std::abs(bank)<radians(100)) demand=clamp((help.bank-bank)*2.5f,-std::min(1.f,available),std::min(1.f,available));
    else if (idle) {
        const bool inverted=normal.z<0 && !pilot.landing && jets<.2f && !pilot.stall;
        const float error=inverted ? std::copysign(Pi,bank)-bank : help.bank-bank;
        const float level=inverted ? smooth(45,120,height)*smooth(.85f,.98f,horizontal2)*smooth(.15f,.02f,std::abs(elevator)) :
                                    smooth(.5f,.8f,horizontal2);
        demand=clamp(error*3,-.4f,.4f)*smooth(radians(16),radians(9),std::abs(error))*level;
    }
    // Never put a wing into the ground on the runway.
    const V3 tip=wingTip(p.craft);
    if (help.clearance<1.5f*tip.y) {
        const float safe=std::asin(clamp((help.clearance+tip.z+tip.x*body.x.z-1.5f)/tip.y,.05f,1));
        if (std::abs(bank)>safe && demand*bank>=0) demand=clamp((std::copysign(safe,bank)-bank)*5,-available,available);
    }
    pilot.bankRate=damp(pilot.bankRate,demand,16*type.agility,dt);
    // A burst of throttle twists the plane against its propeller.
    if (propeller(type)) pilot.bankRate-=radians(75)*(p.power-pilot.last.power)*std::max(.4f,1.6f-ratio*.4f);
    const float bankStep=pilot.bankRate*dt;
    const V3 liftAxis=normal*std::cos(bankStep)+span*std::sin(bankStep);
    const V3 side=cross(liftAxis,along);
    const float upright=liftAxis.z;
    const float spinning=smooth(.45f,.9f,std::abs(pilot.bankRate)/std::max(.1f,available)); // In a quick roll the path stays straight.

    // The nose comes round a little slower at the highest speeds, and gently right after takeoff.
    const float rate=Pilot::pitchLimit(type,ratio)*
                     lerp(1.f,.35f,smooth(70,0,height)*smooth(-.1f,.05f,along.z));
    // Ease the manual command at flying speed. Keep the full rate for a dive recovery.
    const float command=elevator*rate*(1+.3f*pilot.brake*smooth(.35f,.8f,elevator));
    float pull=command*lerp(1.f,Pilot::PitchShare,flying);
    // The turn rate that levels out just above the ground. A held loop closes with it, and it saves a pilot who lets go in a dive.
    const float room=std::max(8.f,height-12-.3f*type.halfSpan);
    if (along.z<0 && (elevator>0 || (elevator<0 && normal.z<0))) {
        // Height spent in a circular pull depends on the vertical projections
        // of travel and lift. A bank by itself is not a dive.
        const float vertical=elevator>0 ? normal.z : -normal.z;
        const float closing=speed*(std::hypot(along.z,vertical)-vertical)/room;
        const float recover=std::copysign(clamp(closing,std::abs(pull),3*std::abs(command)),pull);
        pull=lerp(pull,recover,smooth(.12f,.3f,std::abs(elevator)));
    }
    const bool released=input.pitch==0 && help.sink==0 && p.stow>.5f;
    if (released && along.z<0 && upright>.5f*std::sqrt(horizontal2) && rate>0) {
        // Reserve the height lost as the stick returns and the wing loads up.
        const float delay=.05f*std::max(0.f,-elevator)+1/liftResponse;
        const float remaining=std::max(4.f,room+p.velocity.z*delay);
        const float closing=speed*(1-std::sqrt(horizontal2))/remaining;
        const float threshold=rate*lerp(.05f,.4f,smooth(40,300,height));
        const float catchUp=std::min(1.15f*closing,1.5f*rate);
        const float blend=smooth(1.f,.45f,std::abs(elevator))*smooth(.5f*threshold,threshold,closing);
        pull=lerp(pull,std::max(pull,catchUp),blend);
    }

    // Off the runway a held key first gives a steady climb, and the whole stick a few seconds later.
    const float climb=skyport::departure(type)*smooth(.35f,3.f,pilot.aloft)*smooth(1.10f,1.7f,ratio)*smooth(.4f,.78f,p.power);
    const float steep=radians(lerp(lerp(6.f,13.f,smooth(0,4,pilot.aloft)),86.f,climb));
    if (pull>0 && upright>0) pull*=lerp(1-smooth(.5f*steep,steep,std::asin(clamp(along.z,-1,1))),1.f,settled);
    // It leaves the ground with a light pull that grows over the first seconds.
    const float leaving=.15f+.15f*pilot.aloft*pilot.aloft+climb*(type.pull-.5f);
    pull=std::min(pull,leaving*Gravity/std::max(1.f,speed));
    // On the way to a landing a push cannot drive it into the runway.
    if (upright>.8f && pull<0) pull*=smooth(help.limit,.5f*help.limit,-p.velocity.z);

    // Let go, the plane holds its climb or descent. Only a gentle one levels out by itself, as does any climb near the ceiling.
    const float climbing=std::asin(clamp(along.z,-1,1));
    const float settle=help.sink>0 ? 1.f : std::max(1-smooth(radians(5),radians(12),std::abs(climbing)),
                                                    p.climb>0 ? smooth(Pilot::Ceiling-700,Pilot::Ceiling-250,p.p.z) : 0.f);
    const float recovery=p.climb>0 && help.sink==0 ? lerp(.5f,1.12f,smooth(1.3f,2.5f,ratio)) : 1.12f;
    const float strength=std::min(1.f,(type.pull-1)/5);
    // Fresh off the runway under power it keeps a gentle climb until it is clear of the ground.
    const float away=pilot.aloft<20 && pilot.throttle>.5f && help.sink==0 ? 3*smooth(60,30,height) : 0.f;
    // At speed even a level flight path can leave the thrust line pointing
    // slightly down. Trim that steady sink out close to the surface.
    const float thrust=engineAt(type,speed,p.power,density);
    const float sinkBias=released ? std::max(0.f,-body.x.z*thrust)*smooth(70,20,height)*smooth(.5f,.95f,upright) : 0.f;
    const float hold=clamp((away-help.sink-p.velocity.z)*recovery+sinkBias,-26*strength,32*strength)*settle*(1-smooth(.02f,.12f,std::abs(elevator)));
    const float level=Gravity*horizontal2+(pilot.stall ? 0.f : hold);
    // Banks mirrored across 90 degrees carry the same turn load. The wing
    // points down past knife edge, so the pilot still gives up height.
    const float support=std::max(std::cos(Pilot::turnBank(type)),std::abs(upright));
    const float turnLoad=std::min(maximum,horizontal2/support);
    const float stable=smooth(.02f,.35f,horizontal2)*(1-spinning);
    // Ease back to negative lift near inverted level flight. Only an
    // upright wing can use the descent correction to hold altitude.
    const float bankCos=upright/std::sqrt(std::max(.02f,horizontal2));
    // Beyond the sustainable bank, altitude hold would mostly add sideways force.
    const float supported=turnLoad*upright/std::max(.02f,horizontal2);
    const float assist=pilot.landing ? 1.f : smooth(.85f,1.f,supported);
    const float bankLift=lerp(Gravity*turnLoad,level/support,smooth(.04f,.23f,upright)*assist);
    const float trim=lerp(Gravity*upright,bankLift,stable*smooth(-1.f,-.65f,bankCos));
    // At flying speed the wing gives whatever the stick asks for. Near the stall it cannot.
    const float reach=std::max(maximum,pressure*lerp(1.5f,9.f,smooth(.7f,1.35f,pressure)));
    pilot.lift=damp(pilot.lift,clamp((trim+pull*speed)/Gravity,-.8f*reach,reach),liftResponse,dt);
    pilot.load=felt(pilot.lift,type.pull);
    // Keep the bank's level-turn force when unloading. Only correct across
    // the track so pitch, gravity and the return to level keep their vertical response.
    const V3 across=unit(cross(Up,along));
    const float unloaded=std::max(0.f,turnLoad-pilot.lift)*horizonAssist(std::abs(upright))*stable;
    const V3 wing=liftAxis*pilot.lift+across*(dot(liftAxis,across)*unloaded);
    // At speed the flight path already turns quickly. Show only a little of
    // the extra incidence so the nose doesn't whip back when the stick centres.
    const float lead=incidenceFor(pilot.load,pressure)+.08f*elevator*smooth(0,4,pilot.aloft);
    const float alpha=lerp(lead,incidenceFor(1,pressure),.96f*settled)*flow;
    const float down=dot(body.z,along);
    const float incidence=std::atan2(-down,dot(body.z,down>0 ? pitchDownAxis(along,normal) : normal));
    const float swing=lerp(.25f,.45f,smooth(4,9,pilot.aloft)); // Limit motion relative to the path, not the pull itself.
    pilot.pitchRate=damp(pilot.pitchRate,clamp((alpha-incidence)*13*quick,-swing,swing),22*quick,dt);
    const float nextAngle=incidence+pilot.pitchRate*dt;
    const float yawLimit=std::min(.55f*rate*lerp(1.f,.75f,flying),Gravity*type.pull/std::max(1.f,speed));
    pilot.yawRate=damp(pilot.yawRate,rudder*yawLimit,11,dt);

    // Hard turns cost speed, but never so much that a loop cannot be finished.
    const float brake=pilot.landing && input.brake==0 && !input.handbrake ? 1.f : Pilot::airbrake(type,ratio);
    const V3 lift=wing+side*(speed*pilot.yawRate/Gravity);
    const float drag=dragAt(type,speed,density,len2(lift),p.stow)+airbrakeDrag(speed,pilot.brake*brake);
    V3 acceleration=body.x*thrust-along*drag-Up*Gravity+
                    (lift+side*(side.z*spinning))*Gravity;
    // Round out for the pilot.
    if (upright>.8f) acceleration.z+=clamp((-help.limit-p.velocity.z)*5,0,30);
    const V3 before=p.velocity;
    p.velocity+=acceleration*dt;
    p.p+=(before+p.velocity)*(.5f*dt);
    p.speed=len(p.velocity);
    p.climb=p.velocity.z;

    // Parallel transport the wing rather than integrating yaw through the vertical.
    const V3 next=unit(p.velocity,along);
    const V3 rightWing=unit(cross(liftAxis,next),side);
    Frame attitude{p.p,next,rightWing,cross(next,rightWing)};
    // Hold the selected bank even when yawing up or downhill. The horizon
    // reference fades out on a loop, a rapid roll or near-vertical travel.
    const float horizon=lerp(smooth(.35f,.8f,horizontal2),smooth(.02f,.14f,horizontal2),smooth(0,.08f,std::abs(pilot.yawRate)));
    const float steady=(1-spinning)*horizon*smooth(.15f,.02f,std::abs(elevator));
    if (steady>0) {
        const float carried=std::atan2(-rightWing.z,attitude.z.z);
        attitude=attitude.compose(pose({},0,0,wrapAngle(bank+bankStep-carried)*steady));
    }
    if (nextAngle<0) {
        attitude.x=next*std::cos(nextAngle)+pitchDownAxis(next,attitude.z)*std::sin(nextAngle);
        attitude.z=unit(cross(attitude.x,attitude.y),attitude.z);
        attitude.y=cross(attitude.z,attitude.x);
    } else attitude=attitude.compose(pose({},0,nextAngle));
    // Yaw about the pitched plane's up axis. That axis defines the bank
    // on the next step, so a held rudder cannot feed back into roll.
    const auto angles=frameAngles(attitude.compose(pose({},pilot.yawRate*yawLead(len2(next.xy())))));
    p.yaw=angles.x;
    p.pitch=angles.y;
    p.roll=angles.z;
}

// Standing on its engines: the throttle moves it ahead, the stick lifts and turns it, the rudder slides it
// sideways, and letting go stops it in the air.
void hover(Pilot& pilot,const Controls& input,const Approach& help,float dt) {
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    const float steer=clamp(input.steer,-1,1),slide=clamp(input.rudder,-1,1),lift=clamp(input.pitch,-1,1);
    pilot.yawRate=damp(pilot.yawRate,steer*1.15f,9,dt);
    p.yaw=wrapAngle(p.yaw+pilot.yawRate*dt);
    const V2 ahead=dir(p.yaw),aside=right(ahead);
    const float v=dot(p.velocity.xy(),ahead),w=dot(p.velocity.xy(),aside);
    const float push=pilot.brake>0 ? clamp((-9*pilot.brake-v)*1.3f,-12,12) :
                     thrustAt(type,p.speed)*shareAt(type,p.speed,p.power)-clamp(v*.6f,-8,8)*(1-smooth(0,.3f,p.power));
    const float shove=clamp((11*slide-w)*2.2f,-14,14);
    // Carry a moving runway approach through the transition to hover.
    const bool landing=v>TaxiSpeed && p.climb<0 && handsOffApproach(pilot,input);
    const float rate=std::max(-help.limit,landing ? -help.sink : lift*(lift>0 ? 15.f : 12.f));
    const float up=clamp((rate-p.velocity.z)*3.8f,-16,std::min(14.f,2+5*pilot.aloft)); // It rises off its pad gently.
    p.velocity+=V3{ahead*push+aside*shove,up}*dt;
    p.p+=p.velocity*dt;
    p.speed=len(p.velocity);
    p.climb=p.velocity.z;
    pilot.load=pilot.lift=damp(pilot.load,1+up/Gravity,12,dt);
    pilot.stick={};
    pilot.stall=false;
    const float before=p.roll;
    p.pitch=damp(p.pitch,clamp(-.012f*push+.05f*lift,-.2f,.2f),6,dt);
    p.roll=damp(p.roll,clamp(.33f*steer*(.4f+.6f*sat(std::abs(v)/25))+.018f*shove,-.42f,.42f),6,dt);
    pilot.bankRate=(p.roll-before)/dt;
    pilot.pitchRate=0;
}

// Rotate around the drone's centre, not the point on the pad under its feet.
// The same rotation comes off the camera so the horizon stays put in every view.
void rotateDrone(Airfield::Flight& p,V2 angle) {
    const V3 up=p.frame().z;
    p.roll=wrapAngle(p.roll+angle.x);
    p.pitch=wrapAngle(p.pitch+angle.y);
    p.p+=(up-p.frame().z)*(.5f*skyport::airframe(p.craft).height);
}

V2 stuntAngle(const Pilot& pilot) {
    return pilot.stuntAxis*(Tau*smooth(0,1,pilot.stuntTime));
}

void endStunt(Pilot& pilot) {
    pilot.stuntTime=0;
    pilot.stuntAxis={};
}

Airfield::Flight cameraPlane(const Pilot& pilot) {
    auto seen=pilot.plane;
    if (skyport::drone(seen.craft) && (pilot.impact>0 || seen.damage>=1)) rotateDrone(seen,{-seen.roll,-seen.pitch});
    else if (pilot.stuntTime>0) rotateDrone(seen,-stuntAngle(pilot));
    return seen;
}

bool droneStunt(Game& game,float height,float reach,float heave,float dt) {
    auto& pilot=game.pilot;
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    // Recognise the physical gesture before damage or expo reduces the pilot's authority.
    const auto& input=game.filtered;
    const float roll=std::abs(input.steer),pitch=std::abs(input.pitch);
    const bool request=input.nitro && std::max(roll,pitch)>=.68f && !pilot.stuntLatched;
    if (!input.nitro || std::max(roll,pitch)<.22f) pilot.stuntLatched=false;
    if (request) pilot.stuntLatched=true; // No queued repeat, even on a refused attempt.
    if (!request && pilot.stuntTime==0) return false;
    // A sideways key wins a tie so the forward key can stay down through a roll.
    const V2 axis=pilot.stuntTime>0 ? pilot.stuntAxis :
        roll>=pitch ? V2{std::copysign(1.f,input.steer),0} : V2{0,std::copysign(1.f,input.pitch)};
    // At .81 s the smooth turn peaks at 667 degrees/s, within the room's spin limit.
    const float duration=std::max(.81f,.35f+(axis.x ? .62f : .69f)/std::sqrt(type.agility));
    if (pilot.stuntTime==0) {
        const float sink=std::max(0.f,-p.velocity.z);
        if (height<reach+1.5f+sink*(duration+sink/(2*heave))) {
            game.notify(axis.x ? "Climb higher to roll" : "Climb higher to flip");
            return false;
        }
        pilot.stuntAxis=axis;
        if (game.lastView!=View::Chase)
            game.notify(axis.x ? (axis.x>0 ? "Right roll" : "Left roll") : (axis.y>0 ? "Backflip" : "Front flip"));
    }

    // Give it a pop, coast through inverted flight and catch it upright.
    // Integrate a full cycle of thrust so entry velocity survives the manoeuvre.
    const float from=pilot.stuntTime,to=sat(from+dt/duration);
    const V2 impulse=(dir(Tau*to)-dir(Tau*from))*(Gravity*duration/Tau);
    const V3 before=p.velocity;
    p.velocity+=V3{rotate({axis.y,-axis.x},p.yaw)*impulse.x,impulse.y};
    p.p+=(before+p.velocity)*(.5f*dt);
    p.speed=len(p.velocity);
    p.climb=p.velocity.z;
    rotateDrone(p,-stuntAngle(pilot));
    p.roll=damp(p.roll,0,10,dt);
    p.pitch=damp(p.pitch,0,10,dt);
    pilot.stuntTime=to;
    if (to==1) endStunt(pilot);
    else rotateDrone(p,stuntAngle(pilot));
    pilot.bankRate=wrapAngle(p.roll-pilot.last.roll)/dt;
    pilot.pitchRate=wrapAngle(p.pitch-pilot.last.pitch)/dt;
    pilot.yawRate=0;
    pilot.stick={};
    const float load=len((p.velocity-before)/dt+Up*Gravity)/Gravity;
    pilot.load=pilot.lift=damp(pilot.load,load,18,dt);
    p.power=damp(p.power,availablePower(p)*(.35f+.31f*load),20,dt);
    return true;
}

// The collective holds altitude at centre. The cyclic sets the tilt, and the tilt sets
// the travel in body axes. Letting go brakes the drift as the airframe levels out.
void flyRotor(Game& game,const Controls& input,float dt) {
    auto& pilot=game.pilot;
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    const bool drone=skyport::drone(p.craft);
    const float quick=std::sqrt(type.agility);
    const float power=availablePower(p);
    pilot.throttle=sat(input.throttle);
    pilot.brake=sat(input.brake);
    const float collective=eased(pilot.throttle-pilot.brake,.5f,.15f);
    const float climb=skyport::climbSpeed(p.craft);
    const float heave=climb*(drone ? 2.35f : 1.8f)*quick;
    const float height=pilot.grounded ? 0.f : std::max(0.f,p.p.z-footing(game,p.p.xy()).z);
    const float reach=std::max({type.nose,type.tail,type.halfSpan});
    if (!pilot.grounded) pilot.aloft+=dt;
    if (drone && droneStunt(game,height,reach,heave,dt)) return;
    if (pilot.grounded) {
        if (collective<=0) {
            p.power=damp(p.power,0,6,dt);
            p.stow=approach(p.stow,0,dt);
            if (type.floats && waterAt(p.p.xy())) p.p.z=damp(p.p.z,game.sea.at(p.p.xy()).z,9,dt);
            return;
        }
        pilot.grounded=false;
        pilot.aloft=dt;
        p.stage=Airfield::Stage::Away;
    }
    const V3 before=p.velocity;
    // Leave enough lift in reserve to arrest a full descent before settling onto the skids.
    const float sink=std::min(.85f+1.7f*height,std::sqrt(.85f*.85f+1.15f*heave*height));
    const float target=std::max(-sink,collective*climb*power*(collective<0 ? .72f : 1.f));
    const float up=clamp((target-before.z)*(drone ? 13.f : 9.f)*quick,-heave,heave);
    p.climb=before.z+up*dt;
    if (target==0 && std::abs(p.climb)<.01f) p.climb=0;
    p.stow=approach(p.stow,smooth(4,16,height+std::min(0.f,p.climb)),dt*(drone ? 2.f : 1.f));

    // Small corrections near centre, with one shared limit at the corners of a stick.
    V2 cyclic{-eased(input.pitch,.30f,.12f),eased(input.steer,.30f,.12f)};
    cyclic=cyclic/std::max(1.f,len(cyclic));
    if (input.fire && !input.analog) {
        cyclic.x=tapDuringBurst(-pilot.stick.y,cyclic.x,.55f,dt,13);
        cyclic.y=tapDuringBurst(pilot.stick.x,cyclic.y,.55f,dt,13);
    }
    // Yaw comes from keys or shoulder buttons, except on a radio.
    const float pedal=input.fire && !input.stick ?
        tapDuringBurst(pilot.stick.z,input.rudder,3.6f,dt) :
        approach(pilot.stick.z,input.rudder,(pilot.stick.z*input.rudder<=0 ? 22.f : 8.f)*dt);
    pilot.stick={cyclic.y,-cyclic.x,pedal};
    const float room=lerp(.12f,1.f,smooth(0,.55f*reach,height));
    const float nose=radians(drone ? 30.f : 19.f),bank=radians(drone ? 36.f : 27.f);
    const auto lean=[&](float& angle,float to,float rate) {
        const float old=angle;
        angle=approach(old,damp(old,to,(drone ? 23.f : 11.f)*quick,dt),radians(rate)*(drone ? 1.65f : 1.12f)*dt);
        return (angle-old)/dt;
    };
    // Flare against residual motion when the pilot centres the stick.
    const V2 drift=rotate(before.xy(),-p.yaw)/type.top;
    const V2 leanTo=cyclic-drift*(.33f*smooth(.12f,0,len(cyclic)));
    pilot.pitchRate=lean(p.pitch,-leanTo.x*nose*room,type.pitchRate);
    pilot.bankRate=lean(p.roll,leanTo.y*bank*room,type.rollRate);

    // A reversal checks the slide immediately, even while the rotors bank through level.
    const auto drive=[](float stick,float tilt) {return clamp(tilt,std::min(0.f,stick),std::max(0.f,stick));};
    const float ahead=drive(cyclic.x,-p.pitch/nose),aside=drive(cyclic.y,p.roll/bank);

    // In a hover a bank strafes. At speed it brings the nose round with the turn.
    // The pedals take priority so the pilot can hold a sight on a moving target.
    const float turn=smooth(.04f,.35f,drift.x);
    const float yaw=radians(drone ? 156.f : 90.f)*quick;
    const float arc=std::min(.8f*yaw,1.8f*type.thrust/std::max(1.f,drift.x*type.top));
    const float rudder=eased(pedal,.19f,.26f);
    const float rate=yaw*rudder+arc*turn*aside*(1-std::abs(rudder));
    pilot.yawRate=damp(pilot.yawRate,rate,(rate*pilot.yawRate<=0 ? 34.f : 19.f)*quick,dt);
    p.yaw=wrapAngle(p.yaw+pilot.yawRate*dt);

    const V2 demand{ahead*(ahead<0 ? .65f : 1.f),aside*(drone ? .82f : .65f)*(1-.8f*turn)};
    const V2 wanted=rotate(demand,p.yaw)*(type.top*power);
    const V2 change=wanted-before.xy();
    const float gap=len(change);
    const float braking=sat(-dot(change,before.xy())/std::max(1.f,gap*len(before.xy())));
    const float thrust=type.thrust*lerp(power*(drone ? 1.32f : 1.06f),drone ? 4.2f : 3.f,braking);
    const V2 push=change*std::min((drone ? 15.f : 10.f)*quick,thrust/std::max(.001f,gap));
    V2 travel=before.xy()+push*dt;
    if (len2(wanted)==0 && len2(travel)<.0004f) travel={};
    p.velocity={travel,p.climb};
    p.p+=(before+p.velocity)*(.5f*dt);
    p.speed=len(p.velocity);
    const float effort=sat(.54f+.31f*len(cyclic)+.28f*collective+.12f*std::abs(rudder));
    p.power=damp(p.power,power*effort,drone ? 16.f : 8.f,dt);
    pilot.load=pilot.lift=damp(pilot.load,felt(len(V3{push,Gravity+up})/Gravity,type.pull),10,dt);
}

// A disabled craft keeps its momentum but has no lift, trim, or automatic recovery.
void fall(Pilot& pilot,float dt) {
    auto& p=pilot.plane;
    const bool rotor=skyport::rotorcraft(p.craft);
    pilot.stick={};
    pilot.inReach=pilot.landing=pilot.stall=false;
    pilot.load=pilot.lift=pilot.throttle=pilot.brake=0;
    p.power=damp(p.power,0,5,dt);
    p.tilt=damp(p.tilt,0,4,dt);
    const V3 before=p.velocity;
    p.velocity*=std::exp(-(rotor ? .28f : .16f)*dt);
    p.velocity.z=before.z*std::exp(-(before.z>0 ? 2.f : .055f)*dt)-Gravity*dt;
    p.p+=(before+p.velocity)*(.5f*dt);
    p.climb=p.velocity.z;
    p.speed=len(p.velocity);
    const float sign=std::copysign(1.f,pilot.bankRate);
    const float dive=std::atan2(p.climb,std::max(1.f,len(p.velocity.xy())));
    pilot.pitchRate=damp(pilot.pitchRate,clamp((dive*(rotor ? .36f : .9f)-p.pitch)*2,-1,1),6,dt);
    pilot.bankRate=damp(pilot.bankRate,sign*(rotor ? .85f : .54f),4,dt);
    pilot.yawRate=damp(pilot.yawRate,sign*(rotor ? 1.5f : .14f),3,dt);
    p.yaw=wrapAngle(p.yaw+pilot.yawRate*dt);
    p.roll=wrapAngle(p.roll+pilot.bankRate*dt);
    p.pitch+=pilot.pitchRate*dt;
}

void landingGear(Pilot& pilot,float height,bool keepUp,float dt) {
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    // The gear comes out by itself near the ground, over a runway even for a pilot who arrives fast. The afterburner or a climb away keeps it in.
    const float slack=p.stow<.5f ? 1.15f : 1.f,slow=type.rotate*slack*(stripAt(p.p.xy()) && p.climb<0 ? 4.2f : 2.1f);
    const bool leaving=pilot.highAlpha || pilot.throttle>Dry || (pilot.throttle>.5f && p.climb>3);
    const bool lower=!keepUp && !leaving && ((height<120*slack && p.speed<slow) || (pilot.landing && p.speed<2.4f*type.rotate));
    if (lower || height>22.f || p.speed>slow || keepUp)
        p.stow=approach(p.stow,lower ? 0.f : 1.f,dt*.74f);
}

bool touchdown(Game& game,float dt) {
    auto& pilot=game.pilot;
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    const Footing ground=footing(game,p.p.xy());
    const float height=p.p.z-ground.z,sink=-p.climb;
    const bool afloat=ground.water && type.floats,rotor=skyport::rotorcraft(p.craft);
    if (!rotor && p.damage<1) {
        // Skimming a runway or diving under a bridge is part of the course.
        // Keep the gear tucked until the pilot slows for an actual landing.
        const bool flyby=game.race.active && game.race.craft && (ground.water || p.speed>1.1f*ApproachPace*type.rotate);
        landingGear(pilot,height,afloat || flyby,dt);
    }
    if (height>type.nose+type.halfSpan && (!rotor || height>type.tail)) return true;
    const bool gentle=pilot.stuntTime==0 && p.damage<1 && (afloat || p.stow<.5f) && sink<13 && std::abs(p.roll)<radians(32) && p.pitch>radians(-20);
    const auto body=p.frame();
    if (pilot.stuntTime>0) {
        const V3 top=body.point({0,0,type.height});
        if (top.z<=footing(game,top.xy()).z) return false;
    }
    const auto tip=wingTip(p.craft);
    for (V3 point:{tip,V3{tip.x,-tip.y,tip.z},V3{type.nose,0,type.height*.38f},V3{-type.tail,0,type.height*.42f}}) {
        const V3 at=body.point(point);
        const float surface=footing(game,at.xy()).z;
        if (at.z>surface+(rotor ? 0.f : .10f)) continue;
        // On its gear a plane rights itself. Anything else, or a wall, is a crash.
        if (!gentle || surface>ground.z+1.5f) return false;
        if (point.y!=0) p.roll=approach(p.roll,0,radians(150)*dt);
        else p.pitch=approach(p.pitch,0,radians(90)*dt);
    }
    if (height>0) return true;
    if (!gentle || (ground.water && !afloat) || (rotor && (sink>7 || len(p.velocity.xy())>NudgeSpeed))) return false;
    p.p.z=ground.z;
    if (p.climb>0) return true;
    // Springs throw back part of a hard arrival. Water swallows it.
    if (sink>3.4f && !rotor && !afloat && p.speed>.7f*type.rotate) {
        p.climb=p.velocity.z=std::min(2.8f,.3f*sink);
        pilot.load=1+.5f*sink;
        p.speed=len(p.velocity);
        return true;
    }
    if (rotor) {
        p.stage=Airfield::Stage::Taxi;
        p.velocity={};
        pilot.stick={};
        p.pitch=p.roll=0;
    }
    p.velocity.z=p.climb=0;
    if (!type.hover) p.yaw=heading(unit(p.velocity.xy(),dir(p.yaw)));
    p.speed=len(p.velocity);
    pilot.stall=false;
    pilot.grounded=true;
    pilot.highAlpha=pilot.stuntLatched=false;
    pilot.pitchRate=pilot.bankRate=pilot.yawRate=0;
    pilot.load=pilot.lift=1;
    return true;
}
} // namespace

void fallCraft(Airfield::Pilot& pilot,float dt) {fall(pilot,dt);}

float cruisePitch(skyport::Craft craft,float speed,float altitude) {
    const float ratio=speed/skyport::airframe(craft).rotate;
    return incidenceFor(1,ratio*ratio*densityAt(altitude));
}

float planePull(const skyport::Airframe& type,float speed,float altitude,float boost,float load) {
    const float density=densityAt(altitude);
    return engineAt(type,speed,lerp(Dry,1.f,boost),density)-dragAt(type,speed,density,load*load,1);
}

// Every plane keeps the same share of its wing's strength in hand.
float Airfield::Pilot::turnBank(const Airframe& type) {return std::acos(std::min(.6f,1.41f/type.pull));}

void Game::parkPlane(skyport::Craft craft,int livery) {
    if (!skyport::flyable(craft) || (!skyport::RotorcraftEnabled && skyport::rotorcraft(craft))) return;
    if (pilot.active) ++room.cuts;
    gun.flash=gun.hit=gun.cooldown=0;
    const float charge=pilot.active ? pilot.nitro : 1.f;
    pilot={};
    pilot.nitro=charge;
    pilot.active=true;
    departing=true;
    auto& plane=pilot.plane;
    plane.craft=craft;
    plane.livery=livery;
    const auto pad=skyport::rotorcraft(craft) ? skyport::padFor(craft) : CraftPad{skyport::berth(craft),.5f*Pi};
    plane.p=pad.p;
    plane.yaw=pad.yaw;
    plane.pitch=radians(skyport::airframe(craft).stance);
    plane.tilt=skyport::airframe(craft).hover ? 1.5f : 0.f;
    plane.stage=Airfield::Stage::Taxi;
    cutToCraft();
}

void Game::retryPlane() {
    if (race.active && race.craft) return recoverCraft();
    parkPlane(pilot.plane.craft,pilot.plane.livery);
    if (skyport::rotorcraft(pilot.plane.craft)) return;
    // Heading west on the runway outside the hangar, or on the one that only cars use while an airliner needs it.
    const auto busy=[&](const skyport::Runway& strip) {
        return std::ranges::any_of(airfield.flights,[&](const Airfield::Flight& f) {
            return f.stage!=Airfield::Stage::Parked && std::abs(f.p.y-strip.a.y)<45 && f.p.z<Shelf+250 && std::abs(f.p.x)<5000;
        });
    };
    const auto& strip=skyport::Runways[busy(skyport::Runways[2]) ? 1 : 2];
    pilot.plane.p={{skyport::ShowFloor.x,strip.a.y},Shelf};
    pilot.plane.yaw=Pi;
    cutToCraft();
}

void Game::flightStep(Controls input,float dt) {
    auto& p=pilot.plane;
    pilot.protection=std::max(0.f,pilot.protection-dt);
    const bool disabled=p.damage>=1;
    if (!input.reset || disabled) {
        resetTime=0;
        needResetRelease=input.reset;
    } else if (!needResetRelease && (resetTime+=dt)>=1.f-1.e-6f) {
        needResetRelease=true;
        retryPlane();
        return;
    }
    previous=player;
    pilot.last=p;
    lastLens=rig.lens;
    if (pilot.impact>0) {
        pilot.impact=std::max(0.f,pilot.impact-dt);
        if (pilot.impact==0) {
            retryPlane();
            if (disabled) pilot.protection=4;
            return;
        }
        // What is left of the speed carries it on under the water. Anything else stopped it dead, only the lens still settles.
        p.speed*=std::exp(-13*dt);
        if (pilot.sinking(*city)) p.p+=(V3{dir(p.yaw),0}*p.speed-Up*(8+1.4f*skyport::airframe(p.craft).nose))*dt;
        pilot.wake.follow(pilot,*city,dt);
        auto seen=cameraPlane(pilot);
        seen.p.z=pilot.wake.spot.z;
        rig.followPlane(seen,*city,input,Screen::Drive,View::Chase,dt,aspect,&pilot);
        return;
    }

    bool change=rig.cut || input.lookBack!=filtered.lookBack;
    if (input.stick && filtered.stick && input.nitro!=filtered.nitro && skyport::drone(p.craft))
        notify(input.nitro ? "Stunts on    Right stick to roll or flip" : "Stunts off");
    filtered=input;
    if (pilot.startPad>=0) {
        // The start may be hundreds of feet up. Hold the launch trim while
        // looking around or reading the prompt, then fly away on any flight input.
        const float movement=std::max({std::abs(input.steer),std::abs(input.pitch),std::abs(input.rudder),input.throttle,input.brake});
        // A drone's stunt switch can stay armed between flights.
        const bool boost=input.nitro && !skyport::rotorcraft(p.craft);
        if (!disabled && movement<.04f && !input.fire && !input.reset && !boost) {
            p.spin=wrapAngle(p.spin+propSpeed(p.craft,propPower(p))*dt);
            overlook(p.p,dt);
            craftGuide();
            rig.cut=change;
            rig.followPlane(p,*city,input,Screen::Drive,lastView,dt,aspect,&pilot);
            if (change) lastLens=rig.lens;
            return;
        }
        pilot.startPad=-1;
    }
    const float control=1-.45f*p.damage;
    input.steer*=control;
    input.pitch*=control;
    input.rudder*=control;
    bool safe=true;
    if (disabled) {
        endStunt(pilot);
        if (!pilot.grounded) fall(pilot,dt);
        safe=!pilot.grounded && touchdown(*this,dt);
    } else if (skyport::rotorcraft(p.craft)) {
        flyRotor(*this,input,dt);
        safe=pilot.grounded || touchdown(*this,dt);
    } else if (pilot.grounded) {
        pilot.inReach=pilot.landing=false;
        phase(pilot,input);
        spool(pilot,input,{},dt);
        safe=roll(*this,input,dt);
    } else {
        pilot.aloft+=dt;
        if (!pilot.highAlpha && startHighAlpha(*this,input)) pilot.highAlpha=pilot.stuntLatched=true;
        const Approach help=approaching(*this,input);
        spool(pilot,input,help,dt);
        if (pilot.highAlpha) highAlpha(pilot,input,dt);
        else if (p.tilt>.75f) hover(pilot,input,help,dt);
        else fly(pilot,input,help,dt);
        safe=touchdown(*this,dt);
    }
    actuate(pilot,input,dt);
    if (safe && !disabled && pilot.beyond()) {
        pilot.outside+=dt;
        if (pilot.outside>=Airfield::Pilot::Grace-1.e-5f) {
            endStunt(pilot);
            turnBack(*this);
            return;
        }
    } else pilot.outside=0;
    const bool struck=safe && planeStrike(*city,airfield,traffic,pilot.last,p);
    if (struck && !disabled && pilot.stuntTime==0 && (pilot.grounded || p.tilt>.75f) && p.speed<NudgeSpeed) {
        // A nudge while taxiing or hovering only pushes the plane back a little.
        const V3 incoming=p.velocity;
        const float spin=p.spin;
        p=pilot.last;
        if (skyport::rotorcraft(p.craft)) {
            pilot.grounded=p.stage==Airfield::Stage::Taxi;
            p.velocity=pilot.grounded ? V3{} : unit(incoming)*-1.3f;
            p.spin=spin;
        } else p.velocity=unit(p.velocity,{dir(p.yaw),0})*-1.3f;
        p.speed=len(p.velocity);
        p.climb=p.velocity.z;
        pilot.yawRate=0;
    } else if (!safe || struck) {
        endStunt(pilot);
        p=pilot.last;
        pilot.impact=1;
        pilot.outside=0;
        p.power=pilot.throttle=0;
        p.velocity={};
        p.climb=0;
        change|=lastView!=View::Chase; // Seen from outside, wherever the pilot sat.
    }
    pilot.wake.follow(pilot,*city,dt);
    if (disabled && pilot.impact>0) pilot.wake.force=std::max(.4f,pilot.wake.force);
    const auto& type=skyport::airframe(p.craft);
    if (pilot.sinking(*city)) sea.splash(p.p,9*pilot.wake.force,.4f*type.halfSpan);
    // Floats leave a wake, a deeper one where they come down.
    if (type.floats && pilot.grounded && pilot.wake.clock==0 && waterAt(p.p.xy()))
        for (const float side : {-1.f,1.f})
            sea.splash(p.frame().point({-1.5f,side*fittings(p.craft).main.y,0}),std::min(5.f,.2f*p.speed)*(1+pilot.wake.force*smooth(.3f,0,pilot.wake.touch)),.9f);
    locateCraft();
    overlook(previous.p,dt);
    rig.cut=change;
    rig.followPlane(cameraPlane(pilot),*city,input,Screen::Drive,pilot.impact>0 ? View::Chase : lastView,dt,aspect,&pilot);
    if (change) lastLens=rig.lens;
}
} // namespace night

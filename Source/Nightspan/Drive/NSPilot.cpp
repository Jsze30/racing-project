#include "NSGame.h"

namespace night {
namespace {
using Pilot=Airfield::Pilot;
constexpr float PitchThreshold=.12f;
constexpr float TaxiSpeed=18.f,RolloutSpeed=36.f;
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

// Acceleration at full power. A propeller pulls hardest when slow and both end at the same level speed.
float thrustAt(const Airframe& type,float speed) {
    return type.thrust*(propeller(type) ? 1.25f-.25f*sat(speed/type.top) : 1.f);
}

// The driving systems use the player's position for streaming, time of day, the map and ambient life.
// Keep those coordinates in sync without feeding an airframe into the tire or crash solvers.
void locate(Game& game) {
    Vehicle& focus=game.player;
    const auto& plane=game.pilot.plane;
    focus.p=plane.p;
    focus.yaw=plane.yaw;
    focus.pitch=plane.pitch;
    focus.roll=plane.roll;
    focus.velocity=plane.velocity;
}

void cutTo(Game& game) {
    game.pilot.last=game.pilot.plane;
    locate(game);
    game.previous=game.player;
    game.filtered={};
    game.rig={};
    game.rig.followPlane(game.pilot.plane,*game.city,{},Screen::Drive,game.lastView,0,game.aspect);
    game.lastLens=game.rig.lens;
    game.traffic.populateNearby=true;
    game.traffic.decisionClock=0;
    game.resetTime=0;
}

void turnBack(Game& game) {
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
    const float slow=1.7f*type.rotate;
    plane.speed=clamp(plane.speed,slow,std::max(slow,.6f*type.top));
    plane.tilt=0;
    plane.velocity={-plane.speed*out,0};
    pilot.bankRate=pilot.pitchRate=pilot.yawRate=pilot.outside=0;
    pilot.load=1;
    pilot.stall=pilot.bankLimited=pilot.grounded=false;
    cutTo(game);
    game.notify("Back in the flight area");
}

void spool(Pilot& pilot,const Controls& input,float dt) {
    pilot.brake=input.handbrake ? 1.f : sat(input.brake);
    pilot.throttle=pilot.brake>0 ? 0.f : sat(input.throttle);
    auto& plane=pilot.plane;
    // Bring a returning plane onto its pad at taxi speed. Nothing holds one that leaves.
    float target=pilot.throttle;
    const V2 home=skyport::PlanePad.p.xy()-plane.p.xy();
    const float distance=len(home);
    if (pilot.grounded && distance>4 && distance<120 && dot(home,dir(plane.yaw))>.5f*distance)
        target=std::min(target,.45f*(1-smooth(9.f,TaxiSpeed,plane.speed)));
    plane.power=pilot.brake>0 ? 0.f : damp(plane.power,target,plane.power<target ? 9.f : 12.f,dt);
}

// Control surfaces, flaps and propellers follow what the pilot and the flight model do.
void actuate(Pilot& pilot,const Controls& input,float dt) {
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    const float ratio=p.speed/type.rotate;
    const float rolling=pilot.grounded ? input.steer : .3f*input.steer+pilot.bankRate/radians(type.rollRate);
    auto& s=p.surfaces;
    s.elevator=damp(s.elevator,clamp(input.pitch,-1,1),14,dt);
    s.aileron=damp(s.aileron,clamp(rolling,-1,1),14,dt);
    s.rudder=damp(s.rudder,clamp(input.rudder+(pilot.grounded ? input.steer : .2f*input.steer),-1,1),14,dt);
    s.brake=damp(s.brake,pilot.brake*(pilot.grounded ? smooth(4,TaxiSpeed,p.speed) : 1.f),10,dt);
    const float flap=pilot.grounded ? (p.power>.25f || p.speed>12 ? .5f : 0.f) : 1-smooth(1.2f,1.8f,ratio);
    s.flap=approach(s.flap,flap,.6f*dt);
    // The fans that hold up a hovering plane work hard, whatever the throttle says.
    const float work=type.hover && !pilot.grounded ? std::max(p.power,.4f*p.tilt) : p.power;
    p.spin=std::remainder(p.spin+(19+120*work)*dt,Tau); // Three turns a second at idle, slow enough to see the blades.
    if (type.hover) p.tilt=damp(p.tilt,1.5f*(1-smooth(.75f,1.25f,ratio)),4,dt);
}

float airbrakeDrag(float speed,float deployment) {
    return deployment*(5.2f+.00049f*speed*speed);
}

// Highest nose on the ground that still keeps the tail off it.
float rotation(const Airframe& type) {
    return std::min(radians(10),std::asin(sat((.4f*type.height-.3f)/type.tail)));
}

// Course a plane without steering follows down a strip it is nearly lined up with.
float alongStrip(const skyport::Runway& strip,V2 at,float yaw,float lean) {
    const float off=clamp((at.y-strip.a.y)*.01f,-lean,lean);
    return wrapAngle((std::cos(yaw)>0 ? -off : Pi+off)-yaw);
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
    const bool parked=pilot.throttle==0 && len2(p.p.xy()-skyport::PlanePad.p.xy())<14*14;
    // Floats plough at first and then rise onto their steps.
    const float friction=here.water ? .4f+1.5f*smooth(1,9,speed)*(1-.6f*smooth(.45f,.8f,ratio)) :
                         grass ? 1.1f+.02f*speed : parked ? 1.6f : .20f;
    const float wheelBrake=pilot.brake*(here.water ? 3.6f : grass ? 5.5f : lerp(13.f,10.f,game.weather.wet));
    // Keep the airbrake working on rollout and stow it as the plane slows to taxi speed.
    const float drag=.00022f*speed*speed+airbrakeDrag(speed,pilot.brake*smooth(TaxiSpeed,RolloutSpeed,speed));
    const float slowing=(friction+wheelBrake+drag)*dt;
    v=approach(v,0,slowing)+thrustAt(type,speed)*std::max(0.f,p.power-(pilot.throttle==0 ? .02f : 0.f))*dt;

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
        p.stage=Airfield::Stage::Away;
        p.p={next,p.p.z};
        return true;
    }
    p.p={next,damp(p.p.z,there.z,here.water ? 9.f : 30.f,dt)};

    const bool pull=input.pitch>PitchThreshold;
    if (p.stage==Airfield::Stage::Taxi && (pull || p.speed<type.rotate))
        p.stage=Airfield::Stage::LineUp;
    const bool ready=p.stage==Airfield::Stage::LineUp && pull && pilot.brake==0;
    const bool rotating=ready && p.speed>=type.rotate-std::min(4.f,.08f*type.rotate);
    // A tail wheel comes up with the speed. Floats lift their bows until they plane.
    float nose=radians(type.stance)*(1-smooth(.3f,.6f,ratio));
    if (here.water) nose=radians(4.5f)*smooth(.12f,.3f,ratio)*(1-smooth(.5f,.8f,ratio));
    if (rotating) nose=rotation(type);
    p.pitch=approach(p.pitch,nose,radians(rotating ? 29.f : 14.f)*dt);
    p.roll=damp(p.roll,0,9,dt);
    p.stow=type.floats && here.water ? approach(p.stow,1,.74f*dt) : 0.f;
    if ((rotating && p.speed>=type.rotate) || (ready && type.hover)) {
        p.stage=Airfield::Stage::Away;
        pilot.grounded=false;
        pilot.yawRate=0;
        p.climb=p.velocity.z=.75f;
        p.p.z+=p.velocity.z*dt;
    }
    return true;
}

// Fade to the wing reference only as the horizon passes through a loop.
float horizonAssist(float upright) {return smooth(0,.10f,upright);}

// A push or a climb correction should lower the nose without swinging it out of the turn.
V3 pitchDownAxis(V3 along,V3 normal) {
    const V3 vertical=unit(Up-along*along.z,normal);
    return unit(lerp(normal,vertical,horizonAssist(normal.z)),normal);
}

// Quiet help close to a landing: a course along the runway ahead, and a sink rate that suits the height.
struct Approach {
    float bank=0,sink=0;    // Bank toward the centre line and descent for a pilot who lets go.
    float limit=1.e6f;      // Fastest sink this close to the ground.
    float clearance=1.e6f;  // Of the main wheels.
    float ground=0;         // Its height below the plane.
};
Approach approaching(const Game& game) {
    const auto& pilot=game.pilot;
    const auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    Approach out;
    const Footing below=footing(game,p.p.xy());
    out.ground=below.z;
    if (p.p.z>Shelf+200) return out;
    if (p.stow>.5f && !(below.water && type.floats && p.speed<1.54f*type.rotate)) return out;
    const float height=std::max(0.f,p.p.z-below.z);
    out.clearance=height;
    if (below.water && !type.floats) return out;
    out.limit=1.3f+.30f*height;
    const bool idle=p.power<.3f;
    if (below.water) {
        if (idle && height<25) out.sink=1+.12f*height;
        return out;
    }
    const float way=std::cos(p.yaw)>0 ? 1.f : -1.f;
    for (const auto& strip:skyport::Runways) {
        const float half=.5f*(strip.b.x-strip.a.x),to=-half-way*(p.p.x-.5f*(strip.a.x+strip.b.x)); // Metres to the threshold.
        const float error=alongStrip(strip,p.p.xy(),p.yaw,.12f);
        if (std::abs(p.p.y-strip.a.y)>60 || to>1800 || to<-2*half+250 || std::abs(error)>radians(16)) continue;
        out.bank=clamp(std::atan(error*p.speed*.7f/Gravity),-radians(10),radians(10));
        if (idle) out.sink=to>0 ? p.speed*std::min(.085f,height/(to+220)) : 1.1f+.12f*height;
    }
    return out;
}

// Most the wing carries, in g. A tight turn and the way down a loop may ask for more.
float strongest(const Airframe& type,float pressure,float extra) {
    return std::min(type.pull*(1+.35f*extra),pressure*(lerp(1.65f,2.8f,smooth(.76f,1.15f,pressure))+.9f*extra));
}

// What a held pull adds to the trim, in g.
float pulled(const Airframe& type,float elevator,float extra) {
    return elevator*(.7f+.3f*std::abs(elevator))*(type.pull-1)*(elevator>0 ? 1+.35f*extra : .62f);
}

// How much more a loop bites on its way down, so that it closes near the height where it began.
float diving(float rise,float elevator) {return smooth(.15f,.8f,-rise)*smooth(.35f,.8f,elevator);}

// A fast jet pulled through the vertical eases its power too, or its loops outgrow the sky.
float easing(const Airframe& type,float rise,float elevator,float ratio) {
    const float dive=diving(rise,elevator);
    return type.engine==Engine::Piston ? .6f*dive : std::max(dive,.8f*smooth(.25f,.7f,rise)*smooth(.35f,.8f,elevator)*smooth(1.7f,2.4f,ratio));
}

// Drag of the airframe and of the wing at this load.
float dragAt(const Airframe& type,float speed,float density,float load2,float stow) {
    const float pace=speed/type.top,ratio=speed/type.rotate;
    // Warbirds keep what a dive gave them and zoom back up on it.
    const float shape=type.engine==Engine::Piston && pace>1 ? pace : pace*pace;
    // Long wings pay less for their lift, so a flying wing glides far on little power.
    const float slender=clamp(.44f*(type.nose+type.tail)/type.halfSpan,.3f,1.1f);
    return type.thrust*shape*density*(1.8f-.8f*stow)+.68f*slender*load2/std::max(.35f,ratio*ratio*density);
}

float densityAt(float z) {return std::exp(-std::max(0.f,z-Shelf)/10100.f);}

float engineAt(const Airframe& type,float speed,float power,float density) {
    return thrustAt(type,speed)*power*(.81f+.19f*smooth(.81f,1,power))*std::sqrt(density);
}

// Height of the lowest point of the loop that this pull would fly from here, wings level.
float loopFloor(const Pilot& pilot,float elevator,float climb,float speed) {
    constexpr float step=.05f;
    const auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    const float level=std::cos(Pilot::turnBank(type));
    float z=p.p.z;
    for (int i=0;i<1200 && climb<Tau;++i) {
        const float up=std::cos(climb),rise=std::sin(climb),ratio=speed/type.rotate,density=densityAt(z);
        const float pressure=ratio*ratio*density;
        if (pressure<.35f || z<Shelf) return -1.e6f;
        const float dive=diving(rise,elevator);
        const float trim=up>.10f ? up*up/std::max(level,up) : up;
        const float load=std::min(trim+pulled(type,elevator,dive),strongest(type,pressure,dive));
        const float held=type.engine==Engine::Piston ? 0.f : .6f*Gravity*dive*std::max(0.f,-rise);
        const float push=engineAt(type,speed,p.power,density)*(1-easing(type,rise,elevator,ratio));
        speed+=(push-dragAt(type,speed,density,load*load,p.stow)-held-Gravity*rise)*step;
        climb+=(load-up)*Gravity/std::max(speed,1.f)*step;
        z+=speed*rise*step;
    }
    return climb<Tau ? -1.e6f : z;
}

// Resolve acceleration in the wind frame. The banked wing supplies normal force, the engine acts
// along the fuselage, and drag and gravity still slow a climb even at full thrust.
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

    const float steer=clamp(input.steer,-1,1);
    const float elevator=clamp(input.pitch,-1,1);
    const float rudder=clamp(input.rudder,-1,1);
    const bool pulling=std::abs(elevator)>PitchThreshold;
    // Brake and pull together for a tighter turn that burns speed.
    const float dig=pilot.brake*smooth(.35f,.8f,elevator);
    const float extra=std::max(dig,diving(along.z,elevator));
    const float maximum=std::max(1.6f*jets,strongest(type,pressure,extra));
    const float horizontal2=std::max(0.f,1-along.z*along.z);

    // The pilot commands bank angle. Over the top of a loop keep the local horizon continuous.
    const float bank=std::atan2(-span.z,normal.z);
    const float available=radians(type.rollRate)*flow;
    const bool invert=pulling && (normal.z<0 || std::abs(along.z)>.87f);
    // Rudder and stick to the same side roll all the way round.
    const bool barrel=steer*rudder>.3f;
    // A pull leans further and spends itself on the turn rather than on height.
    float widest=lerp(Pilot::turnBank(type),std::acos(std::min(.6f,1.15f/type.pull)),sat(elevator));
    // Never bank past what holds the height at this speed, nor put a wing into the ground.
    widest=std::min(widest,std::max(radians(30),std::acos(clamp(horizontal2/(.94f*std::max(.1f,maximum)),0,1))));
    const V3 tip=wingTip(p.craft);
    widest=std::min(widest,std::asin(clamp((help.clearance+tip.z+tip.x*body.x.z-1.5f)/tip.y,.05f,1)));
    float target=widest*steer*(1.32f-.32f*steer*steer);
    if (steer==0 && rudder==0) target=help.bank;
    const float quick=std::sqrt(type.agility);
    const float demand=invert || barrel ? steer*available : clamp(wrapAngle(target-bank)*9*quick,-available,available);
    pilot.bankRate=damp(pilot.bankRate,demand,26*std::min(1.3f,std::pow(type.agility,.7f)),dt);
    // A burst of throttle twists the plane against its propeller.
    if (propeller(type)) pilot.bankRate-=radians(75)*(p.power-pilot.last.power)*std::max(.4f,1.6f-ratio*.4f);
    const float bankStep=pilot.bankRate*dt;
    const V3 liftAxis=normal*std::cos(bankStep)+span*std::sin(bankStep);
    const V3 side=cross(liftAxis,along);

    // Fly-by-wire trim for a coordinated turn. An elevator command adds normal acceleration,
    // limited by dynamic pressure first and the aircraft's load limit at higher speeds.
    const float upright=liftAxis.z;
    // Let a low-speed pull carry through rotation. Quicken the level-out at cruise and in dives.
    const float recovery=p.climb>0 && help.sink==0 ? lerp(.36f,1.12f,smooth(1.65f,3.f,ratio)) : 1.12f;
    const float strength=std::min(1.f,(type.pull-1)/5);
    const float hold=clamp((-help.sink-p.velocity.z)*recovery,-26*strength,32*strength)*(1-smooth(.06f,.24f,std::abs(elevator)));
    const float level=Gravity*horizontal2+(pilot.stall ? 0.f : hold);
    const float support=std::max(std::cos(Pilot::turnBank(type)),upright);
    const float trim=upright>.10f ? level/support : Gravity*upright;
    const float command=trim+Gravity*pulled(type,elevator,extra);
    // In a steep climb the lift axis is nearly horizontal even with the wings level.
    // Compare bank and available lift against the same flight path used for trim.
    pilot.bankLimited=!pulling && !pilot.stall && jets<.2f && upright>0 && upright<.92f*std::sqrt(horizontal2) &&
                      maximum*upright<horizontal2*(pilot.bankLimited ? 1.08f : 1.f);
    float lift=clamp(command/Gravity,-std::min(.45f*type.pull,1.2f*pressure),maximum);
    // A held pull becomes a loop only with the height and speed to finish one. Until then it settles into the
    // steepest climb the plane can keep, after a short zoom while there is speed to spare.
    if (elevator>PitchThreshold && upright>0 && pilot.brake==0) {
        const float climb=std::asin(clamp(along.z,-1,1));
        const float spare=engineAt(type,speed,p.power,density)-dragAt(type,speed,density,1,p.stow);
        const float zoom=lerp(.03f,.64f,smooth(.9f,1.15f,ratio));
        const float steady=std::asin(clamp((spare+.3f*(speed-1.4f*type.rotate))/Gravity,zoom,.94f));
        const float flat=std::max(.05f,std::cos(climb)),wings=std::max(std::cos(Pilot::turnBank(type)),upright/flat);
        const float follow=(flat+3*(steady-climb)*speed/Gravity)/wings;
        if (follow<lift) {
            const float room=loopFloor(pilot,elevator,climb,speed)-std::max(help.ground,Shelf);
            lift=lerp(std::max(follow,.2f),lift,smooth(25,60,room));
        }
    }
    pilot.load=damp(pilot.load,lift,18*quick,dt);
    // Keep the bank's level-turn force when unloading. Only correct across
    // the track so pitch, gravity and the return to level keep their vertical response.
    const V3 across=unit(cross(Up,along));
    const float turnLoad=std::min(maximum,horizontal2/support);
    const float unloaded=barrel ? 0.f : std::max(0.f,turnLoad-pilot.load)*horizonAssist(upright);
    const V3 wing=liftAxis*pilot.load+across*(dot(liftAxis,across)*unloaded);
    const float alpha=clamp((pilot.load/std::max(.16f,pressure)-.13f)*.136f,-.17f,.225f+.2f*dig*type.agility)*flow;
    const float down=dot(body.z,along);
    const float incidence=down>0 ? std::atan2(-down,dot(body.z,pitchDownAxis(along,normal))) :
        std::asin(clamp(dot(body.x,normal),-1,1));
    pilot.pitchRate=damp(pilot.pitchRate,(alpha-incidence)*13*quick,22*quick,dt);
    const float nextAngle=incidence+pilot.pitchRate*dt;
    const float yaw=barrel ? 0.f : rudder*flow*std::min(.25f*type.agility,16.f/std::max(30.f,speed));
    pilot.yawRate=damp(pilot.yawRate,yaw,11,dt);

    // A tight turn stops braking before it runs out of speed. A loop holds its speed on the way down.
    const float airbrake=airbrakeDrag(speed,pilot.brake)*(1-dig*(1-.45f*smooth(1.3f,2.2f,ratio)));
    const float held=type.engine==Engine::Piston ? 0.f : .6f*Gravity*diving(along.z,elevator)*std::max(0.f,-along.z);
    const float drag=dragAt(type,speed,density,len2(wing)*(1-.4f*dig),p.stow)+airbrake+held;
    const float thrust=engineAt(type,speed,p.power,density)*(1-easing(type,along.z,elevator,ratio));
    V3 acceleration=body.x*thrust-along*drag-Up*Gravity+wing*Gravity+side*(speed*pilot.yawRate);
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
    if (nextAngle<0) {
        attitude.x=next*std::cos(nextAngle)+pitchDownAxis(next,attitude.z)*std::sin(nextAngle);
        attitude.z=unit(cross(attitude.x,rightWing),attitude.z);
        attitude.y=cross(attitude.z,attitude.x);
    }
    const auto angles=frameAngles(attitude.compose(pose({},pilot.yawRate*.19f,std::max(0.f,nextAngle))));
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
                     type.thrust*p.power-clamp(v*.6f,-8,8)*(1-smooth(0,.3f,p.power));
    const float shove=clamp((11*slide-w)*2.2f,-14,14);
    const float rate=std::max(-help.limit,lift*(lift>0 ? 15.f : 12.f));
    const float up=clamp((rate-p.velocity.z)*3.8f,-16,14);
    p.velocity+=V3{ahead*push+aside*shove,up}*dt;
    p.p+=p.velocity*dt;
    p.speed=len(p.velocity);
    p.climb=p.velocity.z;
    pilot.load=damp(pilot.load,1+up/Gravity,12,dt);
    pilot.stall=pilot.bankLimited=false;
    const float before=p.roll;
    p.pitch=damp(p.pitch,clamp(-.012f*push+.05f*lift,-.2f,.2f),6,dt);
    p.roll=damp(p.roll,clamp(.33f*steer*(.4f+.6f*sat(std::abs(v)/25))+.018f*shove,-.42f,.42f),6,dt);
    pilot.bankRate=(p.roll-before)/dt;
    pilot.pitchRate=0;
}

bool touchdown(Game& game,float dt) {
    auto& pilot=game.pilot;
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    const Footing ground=footing(game,p.p.xy());
    const float height=p.p.z-ground.z,sink=-p.climb;
    const bool afloat=ground.water && type.floats;
    // Over a runway the gear also comes down for a pilot who arrives fast.
    const float slow=type.rotate*(stripAt(p.p.xy()) && sink>0 ? 1.95f : 1.54f);
    const bool lower=height<85.f && p.speed<slow && !afloat;
    if (lower || height>22.f || p.speed>type.rotate*2 || afloat)
        p.stow=approach(p.stow,lower ? 0.f : 1.f,dt*.74f);
    if (height>type.nose+type.halfSpan) return true;
    const bool gentle=(afloat || p.stow<.5f) && sink<13 && std::abs(p.roll)<radians(32) && p.pitch>radians(-20);
    const auto body=p.frame();
    const auto tip=wingTip(p.craft);
    for (V3 point:{tip,V3{tip.x,-tip.y,tip.z},V3{type.nose,0,type.height*.38f},V3{-type.tail,0,type.height*.42f}}) {
        const V3 at=body.point(point);
        const float surface=footing(game,at.xy()).z;
        if (at.z>surface+.10f) continue;
        // On its gear a plane rights itself. Anything else, or a wall, is a crash.
        if (!gentle || surface>ground.z+1.5f) return false;
        if (point.y!=0) p.roll=approach(p.roll,0,radians(150)*dt);
        else p.pitch=approach(p.pitch,0,radians(90)*dt);
    }
    if (height>0) return true;
    if (!gentle || (ground.water && !afloat)) return false;
    p.p.z=ground.z;
    if (p.climb>0) return true;
    // Springs throw back part of a hard arrival. Water swallows it.
    if (sink>3.4f && !afloat && p.speed>.7f*type.rotate) {
        p.climb=p.velocity.z=std::min(2.8f,.3f*sink);
        pilot.load=1+.5f*sink;
        p.speed=len(p.velocity);
        return true;
    }
    p.velocity.z=p.climb=0;
    if (!type.hover) p.yaw=heading(unit(p.velocity.xy(),dir(p.yaw)));
    p.speed=len(p.velocity);
    pilot.stall=pilot.bankLimited=false;
    pilot.grounded=true;
    pilot.pitchRate=pilot.bankRate=pilot.yawRate=0;
    pilot.load=1;
    return true;
}
} // namespace

// Every plane keeps the same share of its wing's strength in hand.
float Airfield::Pilot::turnBank(const Airframe& type) {return std::acos(std::min(.6f,1.41f/type.pull));}

void Game::parkPlane(skyport::Craft craft,int livery) {
    pilot={};
    pilot.active=true;
    departing=true;
    auto& plane=pilot.plane;
    plane.craft=craft;
    plane.livery=livery;
    plane.p=skyport::PlanePad.p;
    plane.yaw=skyport::PlanePad.yaw;
    plane.pitch=radians(skyport::airframe(craft).stance);
    plane.tilt=skyport::airframe(craft).hover ? 1.5f : 0.f;
    plane.stage=Airfield::Stage::LineUp;
    cutTo(*this);
}

void Game::flightStep(Controls input,float dt) {
    auto& p=pilot.plane;
    if (!input.reset) {
        resetTime=0;
        needResetRelease=false;
    } else if (!needResetRelease && (resetTime+=dt)>=1.f-1.e-6f) {
        needResetRelease=true;
        parkPlane(p.craft,p.livery);
        return;
    }
    previous=player;
    pilot.last=p;
    lastLens=rig.lens;
    if (pilot.impact>0) {
        pilot.impact=std::max(0.f,pilot.impact-dt);
        if (pilot.impact==0) {
            parkPlane(p.craft,p.livery);
            return;
        }
        // What is left of the speed carries it on under the water. Anything else stopped it dead, only the lens still settles.
        p.speed*=std::exp(-13*dt);
        if (pilot.sinking(*city)) p.p+=(V3{dir(p.yaw),0}*p.speed-Up*(8+1.4f*skyport::airframe(p.craft).nose))*dt;
        pilot.wake.follow(pilot,*city,dt);
        auto seen=p;
        seen.p.z=pilot.wake.spot.z;
        rig.followPlane(seen,*city,input,Screen::Drive,View::Chase,dt,aspect,&pilot);
        return;
    }

    bool change=rig.cut || input.lookBack!=filtered.lookBack;
    filtered=input;
    spool(pilot,input,dt);
    bool safe=true;
    if (pilot.grounded) safe=roll(*this,input,dt);
    else {
        const Approach help=approaching(*this);
        if (p.tilt>.75f) hover(pilot,input,help,dt);
        else fly(pilot,input,help,dt);
        safe=touchdown(*this,dt);
    }
    actuate(pilot,input,dt);
    // A held landing flare still belongs to the flight. Release it before a touch-and-go.
    if (pilot.grounded && p.stage==Airfield::Stage::Away && input.pitch<=PitchThreshold)
        p.stage=Airfield::Stage::Taxi;
    if (safe && pilot.beyond()) {
        pilot.outside+=dt;
        if (pilot.outside>=Airfield::Pilot::Grace-1.e-5f) {
            turnBack(*this);
            return;
        }
    } else pilot.outside=0;
    const bool struck=safe && planeStrike(*city,airfield,traffic,pilot.last,p);
    if (struck && (pilot.grounded || p.tilt>.75f) && p.speed<NudgeSpeed) {
        // A nudge while taxiing or hovering only pushes the plane back a little.
        p=pilot.last;
        p.velocity=unit(p.velocity,{dir(p.yaw),0})*-1.3f;
        p.speed=len(p.velocity);
        p.climb=p.velocity.z;
        pilot.yawRate=0;
    } else if (!safe || struck) {
        p=pilot.last;
        pilot.impact=1;
        pilot.outside=0;
        p.power=pilot.throttle=0;
        p.velocity={};
        p.climb=0;
        change|=lastView!=View::Chase; // Seen from outside, wherever the pilot sat.
    }
    pilot.wake.follow(pilot,*city,dt);
    const auto& type=skyport::airframe(p.craft);
    if (pilot.sinking(*city)) sea.splash(p.p,9*pilot.wake.force,.4f*type.halfSpan);
    // Floats leave a wake, a deeper one where they come down.
    if (type.floats && pilot.grounded && pilot.wake.clock==0 && waterAt(p.p.xy()))
        for (const float side : {-1.f,1.f})
            sea.splash(p.frame().point({-1.5f,side*fittings(p.craft).main.y,0}),std::min(5.f,.2f*p.speed)*(1+pilot.wake.force*smooth(.3f,0,pilot.wake.touch)),.9f);
    locate(*this);
    overlook(previous.p,dt);
    rig.cut=change;
    rig.followPlane(p,*city,input,Screen::Drive,pilot.impact>0 ? View::Chase : lastView,dt,aspect,&pilot);
    if (change) lastLens=rig.lens;
}
} // namespace night

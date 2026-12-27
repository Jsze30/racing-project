#include "NSGame.h"

namespace night {
namespace {
using Pilot=Airfield::Pilot;
constexpr float PitchThreshold=.12f;
constexpr float TaxiSpeed=18.f,ExcursionSpeed=36.f;

bool onStrip(V2 p,float margin=0) {
    for (const auto& strip:skyport::Runways)
        if (p.x>=strip.a.x && p.x<=strip.b.x && std::abs(p.y-strip.a.y)<skyport::Runway::width*.5f-margin) return true;
    return false;
}

bool onPavement(V2 p) {
    return skyport::onDeparture(p) || onStrip(p,2);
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
    game.rig.followPlane(game.pilot.plane,*game.city,{},Screen::Drive,game.lastView,0);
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
    plane.speed=clamp(plane.speed,126,245);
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
    // Limit power through the door and on the inbound taxi lane. The pilot still steers and brakes.
    float target=pilot.throttle;
    const V2 at=plane.p.xy();
    if (pilot.grounded && (skyport::taxiing(at) || skyport::returningToHangar(at,plane.yaw)))
        target=std::min(target,.45f*(1-smooth(9.f,TaxiSpeed,plane.speed)));
    plane.power=pilot.brake>0 ? 0.f : damp(plane.power,target,plane.power<target ? 9.f : 12.f,dt);
}

float airbrakeDrag(float speed,float deployment) {
    return deployment*(5.2f+.00049f*speed*speed);
}

// Return false after a runway excursion at speed or a ground collision.
bool roll(Pilot& pilot,const City& city,const Controls& input,float wet,float dt) {
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    const float steer=clamp(input.rudder+input.steer,-1,1);
    // Nose wheel steering gives way to a smaller rudder correction down the runway.
    const float speed=p.speed;
    const float yaw=steer*speed/(10.f+speed*speed/6.6f);
    pilot.yawRate=damp(pilot.yawRate,yaw,15,dt);
    p.yaw=wrapAngle(p.yaw+pilot.yawRate*dt);
    const float friction=onPavement(p.p.xy()) ? .20f : 1.32f;
    const float wheelBrake=pilot.brake*lerp(13.f,10.f,wet);
    // Keep the airbrake working on rollout and stow it as the jet slows to taxi speed.
    const float drag=.00022f*speed*speed+airbrakeDrag(speed,pilot.brake*smooth(TaxiSpeed,ExcursionSpeed,speed));
    const float acceleration=type.thrust*p.power-friction-wheelBrake-drag;
    p.speed=std::max(0.f,speed+acceleration*dt);
    p.velocity={dir(p.yaw)*p.speed,0};
    p.p+=p.velocity*dt;
    p.p.z=Shelf;
    const float z=flightSurface(city,p.p.xy());
    if (std::abs(z-Shelf)>.5f || (p.speed>ExcursionSpeed && !onPavement(p.p.xy()))) return false;
    const bool pull=input.pitch>PitchThreshold;
    if (p.stage==Airfield::Stage::Taxi && (pull || p.speed<type.rotate))
        p.stage=Airfield::Stage::LineUp;
    const bool rotating=p.stage==Airfield::Stage::LineUp && pull && pilot.brake==0 && p.speed>=type.rotate-4.f;
    p.pitch=approach(p.pitch,rotating ? radians(10) : 0,radians(rotating ? 29.f : 10.f)*dt);
    p.stow=0;
    if (rotating && p.speed>=type.rotate) {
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

// Resolve acceleration in the wind frame. The banked wing supplies normal force, the engine acts
// along the fuselage, and drag and gravity still slow a climb even at full thrust.
void fly(Pilot& pilot,const Controls& input,float dt) {
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    const Frame body=p.frame();
    const float speed=len(p.velocity);
    const V3 along=unit(p.velocity,body.x);
    const V3 span=unit(cross(body.z,along),body.y);
    const V3 normal=cross(along,span);
    const float density=std::exp(-std::max(0.f,p.p.z-Shelf)/10100.f);
    const float ratio=speed/type.rotate;
    const float pressure=ratio*ratio*density;
    const float flow=smooth(.20f,.78f,ratio);
    pilot.stall=pressure<(pilot.stall ? .76f : .58f);

    const float steer=clamp(input.steer,-1,1);
    const float elevator=clamp(input.pitch,-1,1);
    const float rudder=clamp(input.rudder,-1,1);
    // The pilot commands bank angle. Over the top of a loop keep the local horizon continuous.
    const float bank=std::atan2(-span.z,normal.z);
    const float available=radians(type.rollRate)*flow;
    const bool pulling=std::abs(elevator)>PitchThreshold;
    const bool invert=pulling && (normal.z<0 || std::abs(along.z)>.87f);
    const float target=Pilot::MaxBank*steer*(1.32f-.32f*steer*steer);
    const float demand=invert ? steer*available : clamp(wrapAngle(target-bank)*9.f,-available,available);
    pilot.bankRate=damp(pilot.bankRate,demand,26,dt);
    const float bankStep=pilot.bankRate*dt;
    const V3 liftAxis=normal*std::cos(bankStep)+span*std::sin(bankStep);
    const V3 side=cross(liftAxis,along);

    // Fly-by-wire trim for a coordinated turn. An elevator command adds normal acceleration,
    // limited by dynamic pressure first and the aircraft's load limit at higher speeds.
    const float upright=liftAxis.z;
    // Let a low-speed pull carry through rotation. Quicken the level-out at cruise and in dives.
    const float recovery=p.climb>0 ? lerp(.36f,1.12f,smooth(1.65f,3.f,ratio)) : 1.12f;
    const float hold=clamp(-p.velocity.z*recovery,-26,32)*(1-smooth(.06f,.24f,std::abs(elevator)));
    const float horizontal2=std::max(0.f,1-along.z*along.z);
    const float level=Gravity*horizontal2+(pilot.stall ? 0.f : hold);
    const float support=std::max(std::cos(Pilot::MaxBank),upright);
    const float trim=upright>.10f ? level/support : Gravity*upright;
    const float command=trim+Gravity*elevator*(.7f+.3f*std::abs(elevator))*(elevator>0 ? 8.f : 5.f);
    const float authority=smooth(.76f,1.15f,pressure);
    const float maximum=std::min(9.f,pressure*lerp(1.65f,2.8f,authority));
    // In a steep climb the lift axis is nearly horizontal even with the wings level.
    // Compare bank and available lift against the same flight path used for trim.
    pilot.bankLimited=!pulling && !pilot.stall && upright>0 && upright<.92f*std::sqrt(horizontal2) &&
                      maximum*upright<horizontal2*(pilot.bankLimited ? 1.08f : 1.f);
    const float lift=clamp(command/Gravity,-std::min(4.f,1.2f*pressure),maximum);
    pilot.load=damp(pilot.load,lift,18,dt);
    // Keep the bank's level-turn force when unloading. Only correct across
    // the track so pitch, gravity and the return to level keep their vertical response.
    const V3 across=unit(cross(Up,along));
    const float turnLoad=std::min(maximum,horizontal2/support);
    const float unloaded=std::max(0.f,turnLoad-pilot.load)*horizonAssist(upright);
    const V3 wing=liftAxis*pilot.load+across*(dot(liftAxis,across)*unloaded);
    const float alpha=clamp((pilot.load/std::max(.16f,pressure)-.13f)*.136f,-.17f,.225f)*flow;
    const float down=dot(body.z,along);
    const float incidence=down>0 ? std::atan2(-down,dot(body.z,pitchDownAxis(along,normal))) :
        std::asin(clamp(dot(body.x,normal),-1,1));
    pilot.pitchRate=damp(pilot.pitchRate,(alpha-incidence)*13.f,22,dt);
    const float nextAngle=incidence+pilot.pitchRate*dt;
    pilot.yawRate=damp(pilot.yawRate,rudder*flow*std::min(.25f,16.f/std::max(30.f,speed)),11,dt);

    const float wingDrag=.68f*len2(wing)/std::max(.35f,pressure);
    const float gearDrag=.85f*p.stow+1.65f*(1-p.stow);
    const float throttle=p.power*(.81f+.19f*smooth(.81f,1,p.power));
    const float drag=type.thrust*speed*speed/(type.top*type.top)*density*(gearDrag+.15f)+wingDrag+
                     airbrakeDrag(speed,pilot.brake);
    const float thrust=type.thrust*throttle*std::sqrt(density);
    const V3 acceleration=body.x*thrust-along*drag-Up*Gravity+wing*Gravity+side*(speed*pilot.yawRate);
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

bool touchdown(Pilot& pilot,const City& city,float dt) {
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    const float height=p.p.z-flightSurface(city,p.p.xy());
    const bool lower=height<85.f && p.speed<type.rotate*1.54f;
    if (lower || height>22.f || p.speed>type.rotate*1.6f)
        p.stow=approach(p.stow,lower ? 0.f : 1.f,dt*.74f);
    if (height>type.nose+type.halfSpan) return true;
    const auto body=p.frame();
    const auto tip=wingTip(p.craft);
    const auto clear=[&](V3 point) {
        const V3 at=body.point(point);
        return at.z>flightSurface(city,at.xy())+.10f;
    };
    if (!clear(tip) || !clear({tip.x,-tip.y,tip.z}) || !clear({type.nose,0,type.height*.38f}) ||
        !clear({-type.tail,0,type.height*.42f})) return false;
    if (height>0) return true;
    if (!onStrip(p.p.xy(),2) || p.stow>.08f || p.climb< -6.2f || p.climb>0 ||
        std::abs(p.roll)>radians(10) || p.pitch<radians(-6) || p.pitch>radians(14) ||
        std::abs(std::cos(p.yaw))<.968f || p.speed>type.rotate*1.52f) return false;
    p.p.z=Shelf;
    p.stow=p.velocity.z=p.climb=p.roll=0;
    p.speed=len(p.velocity);
    pilot.stall=pilot.bankLimited=false;
    pilot.grounded=true;
    pilot.pitchRate=pilot.bankRate=pilot.yawRate=0;
    pilot.load=1;
    return true;
}
} // namespace

void Game::parkPlane(skyport::Craft craft,int livery) {
    pilot={};
    pilot.active=true;
    departingHangar=true;
    auto& plane=pilot.plane;
    plane.craft=craft;
    plane.livery=livery;
    plane.p=skyport::ShowFloor;
    plane.yaw=.5f*Pi;
    plane.stage=Airfield::Stage::LineUp;
    cutTo(*this);
}

void Game::startFlight() {
    if (!canFly()) return;
    if (!pilot.active || pilot.plane.craft!=planeChoice()) {
        const float charge=player.nitro;
        player=spawnVehicle(ownModel,GaragePads[HangarPad].parked());
        player.nitro=charge;
        breakTireMarks();
        nav={};
        lastView=View::Chase;
    }
    accumulator=0;
    noticeTime=0;
    parkPlane(planeChoice(),liveries[planeIndex]);
}

void Game::leaveFlight() {
    nav={};
    setVehicle(ownModel,GaragePads[HangarPad].parked());
    lastView=view;
    noticeTime=0;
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
        if (pilot.impact==0) parkPlane(p.craft,p.livery);
        return;
    }

    const bool change=rig.cut || input.lookBack!=filtered.lookBack;
    filtered=input;
    spool(pilot,input,dt);
    bool safe=true;
    if (pilot.grounded) safe=roll(pilot,*city,input,weather.wet,dt);
    else {
        fly(pilot,input,dt);
        safe=touchdown(pilot,*city,dt);
    }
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
    if (!safe || planeStrike(*city,airfield,traffic,pilot.last,p)) {
        p=pilot.last;
        pilot.impact=1;
        pilot.outside=0;
        p.power=pilot.throttle=0;
        p.velocity={};
        p.speed=p.climb=0;
    }
    locate(*this);
    // Traffic sees a viewpoint above the street, without a car to collide against.
    if (p.p.z<600 && p.p.x>MapLow.x && p.p.x<MapHigh.x && p.p.y>MapLow.y && p.p.y<MapHigh.y) {
        Vehicle observer=player;
        observer.overboard=true;
        traffic.tick(*city,observer,seconds,dt,trafficTarget(*city,observer,traffic.density),previous.p);
    } else traffic.cars.clear();
    rig.cut=change;
    rig.followPlane(p,*city,input,Screen::Drive,lastView,dt);
    if (change) lastLens=rig.lens;
}
} // namespace night

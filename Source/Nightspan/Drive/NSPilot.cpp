#include "NSGame.h"

namespace night {
namespace {
using Flight=Airfield::Flight;
using Pilot=Airfield::Pilot;

bool onStrip(V2 p,float margin=0) {
    for (const auto& strip:skyport::Runways)
        if (p.x>=strip.a.x && p.x<=strip.b.x && std::abs(p.y-strip.a.y)<skyport::Runway::width*.5f-margin) return true;
    return false;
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

void runway(Game& game,skyport::Craft craft,int livery) {
    auto& pilot=game.pilot;
    pilot={};
    pilot.active=true;
    auto& plane=pilot.plane;
    plane.craft=craft;
    plane.livery=livery;
    plane.p={skyport::Runways.front().a+V2{165,0},Shelf};
    plane.stage=Airfield::Stage::LineUp;
    cutTo(game);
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
    plane.climbing=false;
    plane.speed=clamp(plane.speed,126,245);
    plane.velocity={-plane.speed*out,0};
    plane.power=pilot.throttle=.54f;
    pilot.bankRate=pilot.pitchRate=pilot.yawRate=pilot.brake=pilot.outside=0;
    pilot.load=1;
    pilot.stall=pilot.bankLimited=pilot.grounded=false;
    cutTo(game);
    game.notify("Back in the flight area");
}

void spool(Pilot& pilot,const Controls& input,float dt) {
    // Keys and triggers move a throttle lever. A transmitter has a physical lever of its own.
    pilot.throttle=input.stick ? sat(input.throttle) :
        sat(pilot.throttle+dt*(.82f*input.throttle-1.13f*input.brake));
    auto& plane=pilot.plane;
    plane.power=damp(plane.power,pilot.throttle,plane.power<pilot.throttle ? 2.9f : 4.1f,dt);
    const float demand=input.handbrake ? 1.f : input.brake*smooth(.32f,0,pilot.throttle);
    pilot.brake=damp(pilot.brake,demand,9,dt);
}

// Return false after a runway excursion at speed or a ground collision.
bool roll(Pilot& pilot,const City& city,const Controls& input,float wet,float dt) {
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    const bool paved=onStrip(p.p.xy(),2);
    const float steer=clamp(input.rudder+input.steer,-1,1);
    // Nose wheel steering gives way to a smaller rudder correction down the runway.
    const float speed=p.speed;
    const float yaw=steer*speed/(12.f+speed*speed/5.6f);
    pilot.yawRate=damp(pilot.yawRate,yaw,9,dt);
    p.yaw=wrapAngle(p.yaw+pilot.yawRate*dt);
    const float friction=paved ? .20f : 1.32f;
    const float wheelBrake=pilot.brake*lerp(8.8f,6.4f,wet);
    const float acceleration=type.thrust*p.power-friction-wheelBrake-.00022f*speed*speed;
    p.speed=std::max(0.f,speed+acceleration*dt);
    p.velocity={dir(p.yaw)*p.speed,0};
    p.p+=p.velocity*dt;
    p.p.z=Shelf;
    const float z=flightSurface(city,p.p.xy());
    if (std::abs(z-Shelf)>.5f || (!paved && p.speed>36)) return false;
    // Positive excess thrust can rotate the aircraft even at partial throttle.
    // A deliberate pull is still possible when coasting through rotation speed.
    const bool rotating=paved && input.pitch>-.18f && pilot.brake<.15f && (acceleration>0 || input.pitch>.18f) &&
                        std::abs(std::cos(p.yaw))>.93f && p.speed>=type.rotate-4.f;
    p.pitch=approach(p.pitch,rotating ? radians(10) : 0,radians(rotating ? 17.f : 10.f)*dt);
    p.stow=0;
    if (rotating && p.speed>=type.rotate && p.pitch>=radians(4)) {
        p.stage=Airfield::Stage::Away;
        p.climbing=true;
        pilot.grounded=false;
        pilot.yawRate=0;
        p.velocity.z=.75f;
        p.p.z+=p.velocity.z*dt;
    }
    return true;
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
    if (std::abs(elevator)>.08f || p.p.z>Shelf+100 || pilot.stall) p.climbing=false;
    // The pilot commands bank angle. Over the top of a loop keep the local horizon continuous.
    const float bank=std::atan2(-span.z,normal.z);
    const float available=radians(type.rollRate)*flow;
    const bool pulling=std::abs(elevator)>.12f;
    const bool invert=pulling && (normal.z<0 || std::abs(along.z)>.87f);
    const float demand=invert ? steer*available :
        clamp(wrapAngle(steer*Pilot::MaxBank-bank)*4.2f,-available,available);
    pilot.bankRate=damp(pilot.bankRate,demand,10,dt);
    const float bankStep=pilot.bankRate*dt;
    const V3 liftAxis=normal*std::cos(bankStep)+span*std::sin(bankStep);
    const V3 side=cross(liftAxis,along);

    // Fly-by-wire trim for a coordinated turn. An elevator command adds normal acceleration,
    // limited by dynamic pressure first and the aircraft's load limit at higher speeds.
    const float upright=liftAxis.z;
    const float targetClimb=p.climbing ? lerp(.06f,.18f,smooth(.22f,.62f,p.power)) : 0.f;
    const float hold=clamp((targetClimb-along.z)*speed*(p.climbing ? 1.55f : .64f),-16,18);
    const float horizontal2=std::max(0.f,1-along.z*along.z);
    const float level=Gravity*horizontal2+(pulling || pilot.stall ? 0.f : hold);
    const float trim=upright>.10f ? level/std::max(.22f,upright) : Gravity*upright;
    const float command=trim+Gravity*elevator*(elevator>0 ? 7.8f : 4.6f);
    const float maximum=std::min(9.f,1.65f*pressure);
    // In a steep climb the lift axis is nearly horizontal even with the wings level.
    // Compare bank and available lift against the same flight path used for trim.
    pilot.bankLimited=!pulling && !pilot.stall && upright>0 && upright<.92f*std::sqrt(horizontal2) &&
                      maximum*upright<horizontal2*(pilot.bankLimited ? 1.08f : 1.f);
    const float lift=clamp(command/Gravity,-std::min(4.f,1.05f*pressure),maximum);
    pilot.load=damp(pilot.load,lift,11,dt);
    const float alpha=clamp((pilot.load/std::max(.16f,pressure)-.13f)*.136f,-.17f,.225f)*flow;
    const float incidence=std::asin(clamp(dot(body.x,normal),-1,1));
    pilot.pitchRate=damp(pilot.pitchRate,(alpha-incidence)*10.f,16,dt);
    const float nextAngle=incidence+pilot.pitchRate*dt;
    pilot.yawRate=damp(pilot.yawRate,rudder*flow*std::min(.19f,12.f/std::max(30.f,speed)),7,dt);

    const float wingDrag=.68f*pilot.load*pilot.load/std::max(.35f,pressure);
    const float gearDrag=.85f*p.stow+1.65f*(1-p.stow);
    const float throttle=p.power*(.81f+.19f*smooth(.81f,1,p.power));
    const float drag=type.thrust*speed*speed/(type.top*type.top)*density*(gearDrag+.15f)+wingDrag+
                     pilot.brake*(5.2f+.00049f*speed*speed);
    const float thrust=type.thrust*throttle*std::sqrt(density);
    const V3 acceleration=body.x*thrust-along*drag-Up*Gravity+liftAxis*(Gravity*pilot.load)+side*(speed*pilot.yawRate);
    const V3 before=p.velocity;
    p.velocity+=acceleration*dt;
    p.p+=(before+p.velocity)*(.5f*dt);
    p.speed=len(p.velocity);
    p.climb=p.velocity.z;

    // Parallel transport the wing rather than integrating yaw through the vertical.
    const V3 next=unit(p.velocity,along);
    const V3 rightWing=unit(cross(liftAxis,next),side);
    const auto angles=frameAngles(Frame{p.p,next,rightWing,cross(next,rightWing)}.compose(pose({},pilot.yawRate*.19f,nextAngle)));
    p.yaw=angles.x;
    p.pitch=angles.y;
    p.roll=angles.z;
}

bool touchdown(Pilot& pilot,const City& city,float dt) {
    auto& p=pilot.plane;
    const auto& type=skyport::airframe(p.craft);
    const float height=p.p.z-flightSurface(city,p.p.xy());
    const bool lower=height<85.f && p.speed<type.rotate*1.54f && !p.climbing;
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
    p.stage=Airfield::Stage::LineUp;
    p.p.z=Shelf;
    p.stow=p.velocity.z=p.climb=p.roll=0;
    p.speed=len(p.velocity);
    p.climbing=pilot.stall=pilot.bankLimited=false;
    pilot.grounded=true;
    pilot.pitchRate=pilot.bankRate=pilot.yawRate=0;
    pilot.load=1;
    pilot.throttle=0;
    return true;
}
} // namespace

void Game::startFlight() {
    if (!canFly()) return;
    const float charge=player.nitro;
    player=spawnVehicle(ownModel,GaragePads[HangarPad].parked());
    player.nitro=charge;
    breakTireMarks();
    nav={};
    lastView=View::Chase;
    accumulator=0;
    noticeTime=0;
    runway(*this,planeChoice(),liveries[planeIndex]);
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
        runway(*this,p.craft,p.livery);
        return;
    }
    previous=player;
    pilot.last=p;
    lastLens=rig.lens;
    if (pilot.impact>0) {
        pilot.impact=std::max(0.f,pilot.impact-dt);
        if (pilot.impact==0) runway(*this,p.craft,p.livery);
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
        p.power=0;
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

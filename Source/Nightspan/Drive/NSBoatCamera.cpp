#include "NSBayCourse.h"
#include "NSGame.h"

namespace night {

// The boat works in the waves and the lens does not: it follows the way over the water and only a share of heave and heel.
void Rig::followBoat(const Boat& boat,const City& city,const Sea& sea,const Controls& controls,Screen screen,View view,float dt,float previewAspect) {
    dt=clamp(dt,0.f,.05f);
    const Hull& h=hullOf(boat.vessel);
    const bool begin=std::exchange(cut,false),preview=screen==Screen::Garage || screen==Screen::Photo;
    const float length=h.bow+h.stern,size=std::max(length,1.8f*h.halfBeam),speed=boat.speed(),quick=sat(std::abs(speed)/h.top);
    const Frame body=boat.frame();
    if (begin) {
        followYaw=boat.yaw;
        yawRate=heightRate=rushRate=pullRate=pull=0;
        height=boat.p.z;
        rush=quick;
        orbit=preview ? radians(35.f) : 0;
        tilt=preview ? radians(10.f) : 0;
        zoom=1;
        rattle=0;
        lookTimer=0;
    }
    const V3 middle=V3{body.point({.5f*(h.bow-h.stern),0,0}).xy(),0};
    const auto dry=[&](V3 p,float room) {return std::max(p.z,std::max(sea.at(p.xy()).z,waterAt(p.xy()) ? -1.e3f : city.landHeight(p.xy()))+room);};
    // Over a launch ramp rather than through it.
    const auto clear=[&](V3 p,float room) {return std::max(dry(p,room),bay::overRamp(p.xy())+std::max(.45f,room));};
    if (preview) {
        orbit=wrapAngle(orbit+radians(105.f)*controls.lookX*dt);
        tilt=clamp(tilt+radians(62.f)*controls.lookY*dt,radians(-4.f),radians(70.f));
        zoom=clamp(zoom+(controls.throttle-controls.brake)*dt,.45f,1.9f);
        const float tall=std::min(h.height,.75f*length); // A mast may leave the picture, the hull may not.
        const float away=1.35f*std::max(size/previewAspect,1.2f*tall)/zoom+.5f*size;
        const float yaw=boat.yaw+Pi+orbit,pitch=radians(5.f)+tilt;
        const V3 aim=middle+Up*(boat.p.z+.36f*tall);
        lens.p=aim-pose({},yaw,-pitch).x*away;
        lens.p.z=dry(lens.p,.5f);
        lens.yaw=yaw;
        lens.pitch=std::atan2(aim.z-lens.p.z,len((aim-lens.p).xy()))-(screen==Screen::Garage ? radians(1.5f) : 0.f); // Above the figures.
        lens.roll=0;
        lens.fov=40;
        lens.hideCar=false;
        return;
    }
    if (screen!=Screen::Drive && !begin) return;

    const auto spring=[&](float& x,float& rate,float goal,float w) {
        rate+=((goal-x)*w*w-2*w*rate)*dt;
        x+=rate*dt;
    };
    // Follow the speed on the dial even in a slide. Open early, then ease off above 30 m/s
    // so a racer still has room to build speed. Keep this separate from the nitro spring.
    const float run=len(boat.velocity.xy());
    lag.y=begin ? run : damp(lag.y,run,8.f,dt);
    const float flow=lag.y/std::hypot(lag.y,30.f);
    spring(rush,rushRate,quick+.55f*boat.boost,boat.boost>.5f ? 7.f : 4.5f);
    // Nitro leaves it behind until she has the extra speed.
    const float kick=.45f*boat.boost*smooth(1.25f*h.top+4,h.top,speed);
    spring(pull,pullRate,clamp(.045f*(h.thrust*boat.power*(1-quick))+kick,-.35f,.8f),boat.boost>.5f ? 8.f : 5.f);
    const bool helmed=view==View::Cockpit && !controls.lookBack;
    if (helmed) {
        lookAround(controls,dt,view,{-radians(65),radians(65)},Pi,run);
    } else if (controls.lookX!=0 || controls.lookY!=0) {
        orbit=wrapAngle(orbit+radians(150.f)*controls.lookX*dt);
        tilt=clamp(tilt+radians(62.f)*controls.lookY*dt,radians(-10.f),radians(60.f));
        lookTimer=1.2f;
    } else if ((lookTimer-=dt)<=0 && std::abs(speed)>1) {
        orbit=damp(orbit,0,3,dt);
        tilt=damp(tilt,0,3,dt);
    }
    rattle=std::max(rattle*std::exp(-7*dt),std::max(sat(.055f*(boat.slam-2)),sat(.09f*boat.impact)));
    tremble+=dt;
    if (!helmed) {
        // The hull drums on the water at speed and falls quiet the moment it leaves it.
        const float drum=boat.air>0 || h.ride==Ride::Hover ? 0.f : (.12f*quick*quick+.10f*boat.boost)*sat(3*boat.wet);
        const float jar=std::max({rattle,drum,.14f*boat.boost})*(.05f+.010f*std::min(length,20.f));
        lens.shift=V3{std::sin(61*tremble),std::sin(53*tremble+1.3f),1.5f*std::sin(71*tremble+.6f)}*jar;
    }

    if (!controls.lookBack && view!=View::Chase) {
        if (helmed) {
            // Stay with the wheel through the heave. Only the water or a ramp can lift the eye out of its seat.
            lens.p=body.point(h.eye);
            lens.shift=Up*(clear(lens.p,.25f)-lens.p.z);
            // Follow the heading and free look directly, but soften the bow and beam rising on short waves.
            lag.x=begin ? body.x.z : damp(lag.x,body.x.z,6.f,dt);
            lag.z=begin ? body.y.z : damp(lag.z,body.y.z,6.f,dt);
            lens.yaw=boat.yaw+orbit;
            lens.pitch=.18f*lag.x+tilt-radians(4.f);
            lens.roll=-.12f*lag.z*std::cos(orbit);
        } else {
            lens.p=body.point({.96f*h.bow,0,.10f*length+.75f});
            lens.p.z=clear(lens.p,.25f);
            followYaw=begin ? boat.yaw : wrapAngle(boat.yaw+clamp(wrapAngle(followYaw-boat.yaw)*std::exp(-9*dt),-.12f,.12f));
            lens.yaw=followYaw+orbit;
            lens.pitch=.4f*boat.pitch-tilt-radians(3.f);
            lens.roll=.25f*boat.roll*std::cos(orbit);
        }
        // A runabout opens up sooner than a racer. Follow the bottle's own ramp for the kick.
        lens.fov=62+12*flow+4*sat(lag.y/h.top)+7*boat.boost;
        lens.hideCar=!helmed;
        return;
    }

    // Follow between the bow and the way she really goes, so a slide shows its flank and a turn opens ahead.
    const float skew=std::abs(speed)>3 ? clamp(wrapAngle(heading(boat.velocity.xy())-boat.yaw),-.7f,.7f)*(speed>0 ? 1.f : 0.f) : 0.f;
    const float nimble=clamp(10.f/std::sqrt(length),2.2f,5.5f);
    followYaw=wrapAngle(followYaw+wrapAngle(boat.yaw+.35f*skew-followYaw)*(1-std::exp(-nimble*dt)));
    // Ride over the short waves. On a jump stay below her, so the hull stands against the sky.
    const float slack=1.2f+.1f*length,above=smooth(.15f,.7f,boat.air)*std::min(.5f*std::max(0.f,boat.p.z),slack);
    spring(height,heightRate,boat.p.z-above,boat.air>.15f ? 7.f : 4.2f);
    height=clamp(height,boat.p.z-slack,boat.p.z+slack);
    const bool back=controls.lookBack;
    const float yaw=followYaw+(back ? Pi : orbit);
    // Come down towards the wake and close in as the lens widens to keep the hull in frame.
    const float elevation=radians(lerp(15.f,11.5f,sat(rush))-9*std::max(0.f,pull)-2.5f*flow)+(back ? 0.f : tilt);
    const float tall=std::min(h.height,.32f*length+1);
    const float want=(2.6f+1.22f*size)*(1+.16f*rush+pull*.25f-.32f*flow);
    const V3 sight=pose({},yaw,-elevation).x;
    V3 pivot=middle+Up*(height+.55f*tall);
    pivot.z=clear(pivot,0);
    // Come closer rather than look through a quay, a pier or a bridge.
    float reach=want;
    const auto behind=[&](float far) {V3 p=pivot-sight*far; p.z=clear(p,.7f+.02f*length); return p;};
    while (reach>.45f*size && !openLine(city,pivot,behind(reach))) reach-=.08f*want;
    camLength=begin ? reach : std::min(reach,damp(camLength,reach,3,dt));
    lens.p=behind(camLength);
    lens.yaw=yaw;
    // Room to see ahead over the bow.
    lens.pitch=std::atan2(pivot.z-lens.p.z,len((pivot-lens.p).xy()))+radians(4.5f);
    lens.roll=back ? 0.f : .14f*boat.roll*std::cos(orbit);
    lens.fov=54+11*rush+11*flow;
    lens.hideCar=false;
}

} // namespace night

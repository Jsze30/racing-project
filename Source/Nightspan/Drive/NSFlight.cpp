#include "NSVehicle.h"

namespace night {
namespace {

// Angular momentum is stored per kilogram in world axes. This keeps a car
// rotating through a vertical nose or an inverted roof without an Euler pole.
V3 radiiSquared(const Spec& s) {
    const V3 r=s.bike ? V3{.31f,.35f*s.wheelbase,.33f*s.wheelbase}
                      : V3{.38f*s.width,.26f*s.length,.28f*s.length};
    return {r.x*r.x,r.y*r.y,r.z*r.z};
}

V3 applyInertia(const Frame& b,V3 scale,V3 world) {
    return b.vector({dot(b.x,world)*scale.x,dot(b.y,world)*scale.y,dot(b.z,world)*scale.z});
}

V3 cg(const Spec& s) {
    return {(s.frontWeight-.5f)*s.wheelbase,0,s.cg};
}

void releaseWheels(Vehicle& v) {
    for (Wheel& w:v.wheels) {
        w.contact=false;
        w.slip=w.slide=w.load=0;
    }
    v.skid=v.regeneration=0;
    v.parking=false;
}

void takeLoad(Vehicle& v,const Spec& s,float closing) {
    v.freeTime=-1;
    v.tumbling=false;
    v.angularMomentum={};
    v.restTime=0;
    v.heaveRate=-std::min(s.bike ? 1.6f : 2.4f,closing*.50f);
    v.impact=std::max(v.impact,smooth(3,15,closing)*.26f);
    for (int i=0;i<4;i+=s.bike ? 2 : 1) {
        Wheel& w=v.wheels[i];
        w.travel=clamp(-v.heave-(i<2 ? .5f : -.5f)*s.wheelbase*std::sin(v.pitch)
                       +(i%2 ? .5f : -.5f)*s.track*std::sin(v.roll),s.bike ? -.037f : -.09f,.085f);
        w.contact=true;
        w.load=Gravity*s.mass*(i<2 ? s.frontWeight : 1-s.frontWeight)*(s.bike ? 1.f : .5f);
    }
}

// The lip trims a run onto its deck. A fast car leaves flatter, a slightly slow one higher, and one that
// still cannot reach the deck passes below it. A crooked run lands between the walls, nose along the flight,
// also where a road or a bridge takes the car and nothing trims its height.
void aimFlight(Vehicle& v,const Spec& s,const Jump& jump,float& vertical) {
    const Landing& to=jump.landing;
    const V2 delta=v.p.xy()-jump.toe.xy();
    const float station=dot(delta,jump.direction),offset=cross(jump.direction,delta),lip=v.p.z+v.heave;
    const float forward=dot(v.velocity.xy(),jump.direction),across=cross(jump.direction,v.velocity.xy());
    const float edge=jump.length+to.from-station;
    if (forward<8 || (to.length>0 && edge<=0)) return;
    const float drag=.6125f*s.drag/s.mass;
    const auto time=[&](float distance) {return distance*(1+.5f*drag*distance)/forward;};
    const auto toward=[&](float distance,float z) {
        const float t=time(distance);
        return (z-lip)/t+.5f*Gravity*t;
    };
    float z,slope,t=(vertical+std::sqrt(std::max(0.f,vertical*vertical+2*Gravity*(lip-to.z))))/Gravity;
    if (jump.deck(jump.length+to.from,z,slope)) {
        const float low=toward(edge,z+.6f),high=toward(edge+to.ease+std::min(.5f*to.length,55.f),to.z);
        if (vertical>=low) vertical=std::max(low,std::min(vertical,high));
        else if (low<1.3f*vertical+1) vertical=low;
        else {
            vertical=std::min(vertical,toward(edge,to.z-Landing::slab-s.height-1));
            return;
        }
        for (float run=edge;run<edge+to.end()-to.from;run+=2) {
            t=time(run);
            if (jump.deck(station+run,z,slope) && lip+vertical*t-.5f*Gravity*t*t<=z) break;
        }
    }
    const float room=.5f*(to.width-s.width)-1.6f;
    const float drift=(clamp(offset+across*t,-room,room)-offset)/t;
    v.velocity+=V3{right(jump.direction)*(drift-across),0};
    const float turn=wrapAngle(heading(v.velocity.xy())-v.yaw);
    if (std::abs(turn)<.5f) v.yawRate=turn*.52f/(1-std::exp(-.52f*t)); // The spin fades in flight.
}

void sail(Vehicle& v,const City& city,const Spec& s,float dt) {
    const float vertical=v.velocity.z+v.heaveRate;
    const float speed=len(v.velocity.xy());
    const float drag=.6125f*s.drag*speed/s.mass;
    const V2 travel=v.velocity.xy()*(1.f-drag*dt);
    const float vz=vertical-(Gravity+drag*vertical)*dt;
    const V3 origin=v.body().origin+V3{(v.velocity.xy()+travel)*.5f,(vertical+vz)*.5f}*dt;
    const V3 reference{origin.xy(),v.p.z};
    Hit hit=city.sample(reference,v.road);
    V2 slope{};
    float floor=city.driveHeight(reference,hit,&slope);
    bool supported=std::abs(floor-reference.z)<1.25f;
    // A launch can finish on a higher ramp or the street below it. Only
    // pick up a new deck while descending through the wheel contact band.
    // Never use a distant overhead road as an invisible landing plane.
    if (vz<0 && (!supported || origin.z>floor+1.f)) {
        const Hit landingRoad=city.sample(origin,v.road);
        V2 grade{};
        const float surface=city.driveHeight(origin,landingRoad,&grade);
        if (surface<=origin.z+.35f && surface>=origin.z-1.f) {
            hit=landingRoad;
            floor=surface;
            slope=grade;
            supported=true;
        }
    }
    const float datum=supported ? floor : std::min(reference.z,std::max(Shelf,origin.z-1.f));
    v.p={origin.xy(),datum};
    v.heave=origin.z-datum;
    v.velocity={travel,supported ? dot(travel,slope) : 0.f};
    v.heaveRate=vz-v.velocity.z;
    if (hit.valid() && std::abs(hit.groundZ-datum)<1.f && hit.distance<hit.halfWidth) v.road=hit.road;

    // Let the nose follow the trajectory. The rear wheels load first on a
    // clean takeoff. Dampen pitch oscillation as the ground approaches.
    const V2 axis=dir(v.yaw);
    const float slopePitch=std::atan(dot(axis,slope));
    const float slopeRoll=-std::atan(cross(axis,slope));
    const float remaining=v.heave/std::max(2.f,-vz);
    const float landing=supported && vz<0 ? smooth(.48f,.10f,remaining) : 0.f;
    const float target=lerp(clamp(.64f*std::atan2(vz,std::max(10.f,speed)),-.053f,.14f),slopePitch+.005f,landing);
    const float rate=lerp(4.f,14.f,landing);
    v.pitchRate+=((target-v.pitch)*rate*rate-1.85f*rate*v.pitchRate)*dt;
    v.rollRate+=((slopeRoll*landing-v.roll)*rate*rate-1.8f*rate*v.rollRate)*dt;
    v.yawRate*=std::exp(-.52f*dt);
    v.pitch+=v.pitchRate*dt;
    v.roll+=v.rollRate*dt;
    v.yaw=wrapAngle(v.yaw+v.yawRate*dt);
    if (!supported || vz>=dot(travel,slope)) return;
    const float reach=.5f*(s.wheelbase*std::abs(std::sin(v.pitch-slopePitch))
                         +s.track*std::abs(std::sin(v.roll-slopeRoll)));
    if (v.heave>reach+(s.bike ? .028f : .065f)) return;
    const float closing=dot(travel,slope)-vz;
    // Resolve the fast part of the impact here. Only the damped residual
    // reaches the spring solver, so a bump stop cannot catapult the axle.
    v.heave=reach+(s.bike ? .016f : .033f);
    v.pitchRate*=.25f;
    v.rollRate*=.25f;
    v.velocity.z=dot(travel,slope);
    takeLoad(v,s,closing);
}

void tumble(Vehicle& v,const City& city,const Spec& s,float dt) {
    Frame b=v.body();
    const V3 offset=cg(s),inertia=radiiSquared(s),inverse{1/inertia.x,1/inertia.y,1/inertia.z};
    V3 center=b.point(offset);
    V3 velocity=v.velocity+Up*v.heaveRate;
    V3& momentum=v.angularMomentum;
    auto spin=[&]{return applyInertia(b,inverse,momentum);};
    auto kick=[&](V3 arm,V3 impulse) {
        velocity+=impulse;
        momentum+=cross(arm,impulse);
    };
    auto resistance=[&](V3 arm,V3 axis) {
        const V3 torque=cross(arm,axis);
        return 1+dot(torque,applyInertia(b,inverse,torque));
    };
    // Substep contact against the same deck used by the wheels. Restrict the
    // search to its neighborhood so an underpass cannot catch the roof.
    float datum=v.p.z;
    const int steps=std::clamp(int(std::ceil((len(velocity)+s.length*len(spin()))*dt/.17f)),2,6);
    float strongest=0;
    V3 impactArm{};
    bool touch=false;
    const float h=dt/steps;
    for (int step=0;step<steps;++step) {
        velocity.z-=Gravity*h;
        velocity*=1-.6125f*(s.drag+.7f)*len(velocity)*h/s.mass;
        center+=velocity*h;
        const V3 omega=spin();
        Frame mid=b;
        turnBody(mid,omega*(.5f*h));
        turnBody(b,applyInertia(mid,inverse,momentum)*h);
        b.origin=center-b.vector(offset);
        const V3 reference{b.origin.xy(),datum};
        const Hit hit=city.sample(reference,v.road);
        V2 slope{};
        const float floor=city.driveHeight(reference,hit,&slope);
        if (std::abs(floor-datum)>1.f) continue;
        datum=floor;
        if (hit.valid() && std::abs(hit.groundZ-floor)<1 && hit.distance<hit.halfWidth) v.road=hit.road;
        const V3 normal=unit(V3{-slope,1});
        struct Contact {
            V3 arm;
            float rebound=0,normalImpulse=0;
            V3 dragImpulse{};
        };
        std::array<Contact,24> contacts;
        int count=0;
        float depth=0;
        auto point=[&](V3 local,float radius=0.f) {
            const V3 arm=b.vector(local-offset)-normal*radius;
            const float gap=dot(center+arm-V3{b.origin.xy(),floor},normal);
            if (gap>.004f) return;
            const float speed=-dot(velocity+cross(spin(),arm),normal);
            if (speed>strongest) { strongest=speed;impactArm=arm; }
            contacts[count++]={arm,speed>1.2f ? .115f*speed : 0.f};
            depth=std::max(depth,-gap);
        };
        for (float end:{-1.f,1.f}) {
            const float tire=end>0 ? s.frontRadius : s.rearRadius;
            for (float side:{-1.f,1.f}) {
                if (!s.bike || side<0) {
                    // A tire is a disk with a rounded shoulder. A sphere of the
                    // tire radius would prop a car on its side above the road.
                    const float shoulder=s.bike ? s.bikeSection(end>0) : .105f;
                    const V3 rim=unit(V3{dot(b.x,normal),0,dot(b.z,normal)});
                    point(V3{end*.5f*s.wheelbase,side*.5f*s.track,tire-(s.bike ? .037f : .09f)}
                          -rim*(tire-shoulder),shoulder);
                }
                point({.46f*end*s.length,(s.bike ? .2f : .43f)*side*s.width,.16f},.04f); // A motorcycle is narrow down there.
                point({.40f*end*s.length,.48f*side*s.width,.46f*s.height},.032f);
                if (!s.bike) {
                    point({.245f*end*s.length,.405f*side*s.width,.80f*s.height},.045f);
                    point({(.145f*end-.05f)*s.length,.30f*side*s.width,s.height-.07f},.065f);
                }
            }
        }
        if (s.bike) {
            point({.25f*s.wheelbase,0,s.height-.075f},.075f);
        }
        if (!count) continue;
        touch=true;
        // Accumulate normal impulses before limiting the tire/paint scrape
        // to the friction disk. Reversing the order removes a left/right bias.
        for (int pass=0;pass<5;++pass) for (int j=0;j<count;++j) {
            auto& c=contacts[pass%2 ? count-j-1 : j];
            const V3 a=c.arm;
            const float vn=dot(velocity+cross(spin(),a),normal);
            const float next=std::max(0.f,c.normalImpulse+(c.rebound-vn)/resistance(a,normal));
            kick(a,normal*(next-c.normalImpulse));
            c.normalImpulse=next;
            const V3 speed=velocity+cross(spin(),a);
            const V3 slide=speed-normal*dot(speed,normal);
            const V3 trial=c.dragImpulse-slide/resistance(a,unit(slide));
            const V3 drag=trial*std::min(1.f,.52f*next/std::max(.0001f,len(trial)));
            kick(a,drag-c.dragImpulse);
            c.dragImpulse=drag;
        }
        center+=normal*std::min(.20f,std::max(0.f,depth-.0015f));
        momentum*=std::exp(-.44f*h);
    }
    b.origin=center-b.vector(offset);
    v.p={b.origin.xy(),datum};
    v.heave=b.origin.z-datum;
    v.velocity={velocity.xy(),0};
    v.heaveRate=velocity.z;
    const V3 omega=spin();
    storeAxes(v,b,omega);
    if (strongest>1.6f) {
        v.impact=std::max(v.impact,sat(strongest/9));
        v.crashDelta=std::max(v.crashDelta,.64f*strongest);
        const V2 arm=(impactArm+b.vector(offset)).xy();
        v.strike(arm,unit(-arm,dir(v.yaw)),strongest,.6f*strongest,len(velocity.xy()),.5f);
    }
    if (touch) v.scrapeSpeed=std::max(v.scrapeSpeed,std::min(36.f,len(velocity.xy())));
    if (!s.bike && touch && b.z.z>.97f && len(omega)<2.1f && v.heave<.21f) {
        // Restore the unique wheels-down representation even after a full
        // somersault where pitch and roll could both be close to pi.
        v.yaw=heading(b.x.xy());
        v.pitch=std::asin(clamp(b.x.z,-1,1));
        v.roll=std::atan2(-b.y.z,b.z.z);
        v.rollRate=-dot(omega,b.x);
        v.pitchRate=-dot(omega.xy(),right(dir(v.yaw)));
        takeLoad(v,s,std::max(0.f,-velocity.z));
        return;
    }
    v.restTime=touch && len(velocity)<1.2f && len(omega)<1.1f ? v.restTime+dt : 0;
}

} // namespace

void startTumble(Vehicle& v) {
    v.tumbling=true;
    v.restTime=v.freeTime=0;
    const Frame b=v.body();
    V3 omega=spinOf(v);
    omega*=std::min(1.f,10.f/std::max(.01f,len(omega)));
    v.angularMomentum=applyInertia(b,radiiSquared(spec(v.model)),omega);
    releaseWheels(v);
}

V3 spinOf(const Vehicle& v) {
    return Up*v.yawRate-V3{right(dir(v.yaw)),0}*v.pitchRate-v.body().x*v.rollRate;
}

void turnBody(Frame& b,V3 delta) {
    const float a=len(delta);
    if (a<1.e-7f) return;
    const V3 axis=delta/a;
    const float sn=std::sin(a),cs=std::cos(a);
    const auto turn=[&](V3 x) { return x*cs+axis*((1-cs)*dot(x,axis))+cross(axis,x)*sn; };
    b.x=unit(turn(b.x));
    b.z=unit(cross(b.x,turn(b.y)));
    b.y=cross(b.z,b.x);
}

void storeAxes(Vehicle& v,const Frame& b,V3 omega) {
    float yaw=heading(b.x.xy());
    float pitch=std::atan2(b.x.z,len(b.x.xy()));
    float roll=std::atan2(dot(b.z.xy(),right(dir(yaw))),dot(b.y.xy(),right(dir(yaw))));
    // The equivalent set keeps yaw continuous during an end-over-end roll.
    if (std::abs(wrapAngle(yaw-v.yaw))>.5f*Pi) {
        yaw=wrapAngle(yaw+Pi);
        pitch=wrapAngle(Pi-pitch);
        roll=wrapAngle(roll+Pi);
    }
    v.yaw=yaw; v.pitch=pitch; v.roll=roll;
    v.yawRate=omega.z;
    v.pitchRate=-dot(omega.xy(),right(dir(yaw)));
    v.rollRate=-dot(omega,b.x);
}

void beginFlight(Vehicle& v,const Vehicle& previous,const City& city) {
    if (v.overboard || v.freeMotion()) return;
    const Spec& s=spec(v.model);
    // Lean counts from the road, which can be banked steeply itself.
    float bank=0;
    if (std::abs(v.roll)>.2f && v.p.y>CityEdge) {
        V2 slope;
        city.driveHeight(v.p,city.sample(v.p,v.road),&slope);
        bank=-std::atan(dot(slope,right(dir(v.yaw))));
    }
    // A rider catches a motorcycle at any angle, unless its tail comes round in a drift.
    const bool tipped=s.bike ? v.driftTime>0 && std::abs(v.roll-bank)>radians(68.f)
                             : std::abs(v.pitch)>radians(32.f) || std::abs(v.roll-bank)>radians(31.f);
    if (tipped) {
        startTumble(v);
        return;
    }
    if (previous.p.z<5.2f || previous.p.z>60.f) return;
    const auto leave=[&](float datum,float vertical) {
        v.freeTime=v.restTime=0;
        v.heave+=v.p.z-datum;
        v.p.z=datum;
        v.velocity.z=0;
        v.heaveRate=vertical;
        v.pitchRate=clamp(v.pitchRate,-.12f,.12f);
        v.rollRate=clamp(v.rollRate,-.25f,.25f);
        releaseWheels(v);
    };
    for (const Jump& jump:Jumps) {
        const float actual=v.heaveRate+v.velocity.z;
        const float last=dot(previous.p.xy()-jump.toe.xy(),jump.direction);
        float z,slope;
        // Over the crest behind a deck, or off its open end. Both are a fall to the ground, not a way out of the world.
        if (jump.deck(last,z,slope) && std::abs(previous.p.z-z)<.22f &&
            std::abs(cross(jump.direction,previous.p.xy()-jump.toe.xy()))<=.5f*jump.landing.width) {
            const float ground=city.landHeight(v.p.xy());
            if (jump.deck(dot(v.p.xy()-jump.toe.xy(),jump.direction),z,slope)) {
                if (v.heave>.3f) leave(v.p.z,actual);
            } else if (ground>0 && v.p.z-ground>=1) leave(ground,actual);
            return;
        }
        if (!jump.over(previous.p.xy()) || jump.over(v.p.xy())) continue;
        if (jump.rise(last)<.25f || std::abs(previous.p.z-jump.at(last).z)>.22f) continue;
        const float forward=dot(v.velocity.xy(),jump.direction);
        slope=jump.grade*sat(last/jump.lead);
        float vertical=lerp(actual,forward*slope,.84f);
        leave(jump.toe.z,vertical);
        if (dot(v.p.xy()-jump.toe.xy(),jump.direction)>jump.length) {
            aimFlight(v,s,jump,vertical);
            v.heaveRate=vertical;
        }
        return;
    }
}

void advanceFlight(Vehicle& v,const City& city,const Controls& controls,float dt) {
    const Spec& s=spec(v.model);
    v.freeTime+=dt;
    if (v.damage.revision)
        v.damage.advance(s,v.body(),v.velocity+Up*v.heaveRate,city,dt,v.road,v.yawRate);
    v.shiftTime=std::max(0.f,v.shiftTime-dt);
    v.braking=controls.brake>.05f;
    v.accelDemand=v.tumbling ? 0 : controls.throttle;
    v.exhaustPulse=approach(v.exhaustPulse,0,dt*3.f);
    v.driftTime=0;
    burnNitro(v,s,controls.nitro && !v.tumbling,dt,false);
    v.rpm=damp(v.rpm,lerp(s.idle,s.redline*.96f,v.accelDemand),2.5f,dt);
    for (int i=0;i<4;i+=s.bike ? 2 : 1) {
        Wheel& w=v.wheels[i];
        w.travel=damp(w.travel,s.bike ? -.037f : -.090f,20.f,dt);
        w.omega=approach(w.omega,0,dt*(v.braking ? 240.f : 4.f));
        w.spin=wrapAngle(w.spin+w.omega*dt);
    }
    if (v.tumbling) tumble(v,city,s,dt);
    else sail(v,city,s,dt);
}

} // namespace night

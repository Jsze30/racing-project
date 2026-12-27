#include "NSPark.h"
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

// Ground that rises over a car faster than any slope could under it is a wall. Both places are from the middle of the park,
// `ground` is what carried the car so far.
bool meetsWall(const StuntPark& park,V2 last,V3 now,float ground) {
    if (park.bridges(last) || park.bridges(now.xy()) || now.z>StuntPark::NetWall) return false;
    const float z=std::max(now.z,ground),limit=z+.5f+1.5f*len(now.xy()-last);
    return park.rise(now.xy(),nullptr,z)>limit && park.rise(last,nullptr,z)<=limit;
}

void takeLoad(Vehicle& v,const Spec& s,float closing,float grade=0,float bank=0) {
    v.freeTime=-1;
    v.tumbling=v.netted=false;
    v.aimedJump=false;
    v.angularMomentum={};
    v.restTime=0;
    v.heaveRate=-std::min(s.bike ? 1.6f : 3.15f,closing*.50f);
    v.impact=std::max(v.impact,smooth(3,15,closing)*.26f);
    for (int i=0;i<4;i+=s.bike ? 2 : 1) {
        Wheel& w=v.wheels[i];
        const float travel=-v.heave-(i<2 ? .5f : -.5f)*s.wheelbase*std::sin(v.pitch-grade)
                          +(i%2 ? .5f : -.5f)*s.track*std::sin(v.roll-bank);
        const float droop=s.bike ? .037f : .09f;
        w.travel=clamp(travel,-droop,.085f);
        w.contact=travel>=-droop;
        w.load=w.contact ? Gravity*s.mass*(i<2 ? s.frontWeight : 1-s.frontWeight)*(s.bike ? 1.f : .5f) : 0.f;
    }
}

// Away from the pavement the underfloor loses ground effect. Only a
// fraction of the catalog downforce remains on the body and wings.
float wingLoad(const Spec& s) {
    return s.bike ? 0.f : .6125f*.36f*s.downforce/s.mass;
}

// On narrow motorway entries trim the powered takeoff to stay in the receiving lane.
// A driver who brakes before the lip can still fall short.
void aimFlight(Vehicle& v,const Spec& s,const Jump& jump,float& vertical) {
    const Landing& to=jump.landing;
    const V2 delta=v.p.xy()-jump.toe.xy();
    const float station=dot(delta,jump.direction),offset=cross(jump.direction,delta),lip=v.p.z+v.heave;
    const float forward=dot(v.velocity.xy(),jump.direction),across=cross(jump.direction,v.velocity.xy());
    if (forward<8) return;
    // Keep the same gravity throughout a powered transfer. More pull at
    // fixed range and speed would only force the launch higher.
    v.aimedJump=to.from>0 && forward>=.72f*jump.boost;
    const float gravity=v.aimedJump ? Gravity : JumpGravity;
    if (v.aimedJump) {
        const float range=jump.length+to.from-station;
        const float drag=.6125f*s.drag/s.mass;
        const auto toward=[&](float distance) {
            // Integrate the same drag and wing load as sail over horizontal
            // distance. Expand the small drag term to avoid cancellation.
            const float travel=distance/forward;
            const float x=distance*drag;
            const float fall=gravity*(1+x*(2.f+x)/3.f)+wingLoad(s)*forward*forward;
            return (to.z-lip)/travel+.5f*fall*travel;
        };
        vertical=clamp(vertical,toward(range-10),toward(range+10));
    }
    const float fall=gravity+wingLoad(s)*forward*forward;
    const float t=(vertical+std::sqrt(std::max(0.f,vertical*vertical+2*fall*(lip-to.z))))/fall;
    if (t<.01f) return;
    const float room=.5f*(to.width-s.width)-1.6f;
    const float drift=(clamp(offset+across*t,-room,room)-offset)/t;
    v.velocity+=V3{right(jump.direction)*(drift-across),0};
    const float turn=wrapAngle(heading(v.velocity.xy())-v.yaw);
    if (std::abs(turn)<.5f) v.yawRate=turn*.52f/(1-std::exp(-.52f*t)); // The spin fades in flight.
}

void sail(Vehicle& v,const City& city,const Spec& s,const Controls& controls,float dt) {
    const float vertical=v.velocity.z+v.heaveRate;
    const float speed=len(v.velocity.xy());
    const float drag=.6125f*s.drag*speed/s.mass;
    const StuntPark* park=stuntParkAt(v.p+Up*v.heave);
    // In a park the wheel shifts the car a little to the side. It bends no arc, but it saves a landing.
    const V2 travel=v.velocity.xy()*(1.f-drag*dt)+(park ? right(dir(v.yaw))*(2.4f*controls.steer*dt) : V2{});
    const float gravity=v.aimedJump ? Gravity : JumpGravity;
    const float fall=gravity+wingLoad(s)*speed*speed;
    const float vz=vertical-(fall+drag*vertical)*dt;
    const V3 start=v.body().origin,origin=start+V3{(v.velocity.xy()+travel)*.5f,(vertical+vz)*.5f}*dt;
    const float ground=v.p.z;
    const V3 reference{origin.xy(),ground};
    Hit hit=city.sample(reference,v.road);
    V2 slope{};
    float floor=city.driveHeight(reference,hit,&slope);
    bool supported=std::abs(floor-reference.z)<1.25f;
    if (park) {
        // A high terrace can be crossed in either direction. Resolve the
        // actual surface even when it rises into a still-climbing vehicle.
        floor=Shelf+park->rise(origin.xy()-park->center,&slope,origin.z-Shelf);
        supported=true;
    }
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
    const float climb=dot(travel,slope);
    v.p={origin.xy(),datum};
    v.heave=origin.z-datum;
    v.velocity={travel,supported ? climb : 0.f};
    v.heaveRate=vz-v.velocity.z;
    if (hit.valid() && std::abs(hit.groundZ-datum)<1.f && hit.distance<hit.halfWidth) v.road=hit.road;

    // Keep the attitude at release. At speed the airflow brings the nose
    // around with the arc. Only start bracing in reach of a landing.
    const V2 axis=dir(v.yaw);
    const float slopePitch=std::atan(dot(axis,slope));
    const float slopeRoll=-std::atan(cross(axis,slope));
    // On a drop the datum follows the body. Brace for the lower street
    // before it comes into wheel reach, allowing for the rest of the fall.
    const float closing=climb-vz,clearance=origin.z-floor;
    const float remaining=(std::sqrt(closing*closing+2*fall*std::max(0.f,clearance))-closing)/fall;
    const float landing=closing>0 && (supported || clearance>0) ? smooth(s.bike || park ? .48f : .22f,.035f,remaining) : 0.f;
    const float path=std::atan2(vz,std::max(10.f,speed));
    const float attitude=s.bike ? clamp(.64f*path,-.053f,.14f)-1.2f*v.rider.sway.x
                                : clamp(.80f*path,-.39f,.58f);
    // Gas lifts the nose and the brake drops it, as spinning and stopping wheels do. A pad has its own axis.
    const float lean=park ? clamp((s.bike ? .5f : .28f)*controls.pitch+.13f*(controls.throttle-controls.brake),-.5f,.5f) : 0.f;
    const float target=lerp(attitude+lean,slopePitch,landing);
    // The spin of the takeoff runs on before the nose settles into the arc.
    const float response=(s.bike ? 4.f : lerp(2.5f,5.f,smooth(12.f,82.f,speed)))*(park ? smooth(-.12f,.45f,v.freeTime) : 1.f);
    const float rate=std::sqrt(gravity/Gravity)*lerp(response,s.bike ? 14.f : 9.f,landing);
    v.pitchRate+=((target-v.pitch)*rate*rate-1.85f*rate*v.pitchRate)*dt;
    const float tilt=park ? .16f*controls.steer*(1-landing) : 0.f;
    v.rollRate+=((slopeRoll*landing+tilt-v.roll)*rate*rate-1.8f*rate*v.rollRate)*dt;
    v.yawRate*=std::exp(-.52f*dt);
    if (park && speed>(v.netted ? 1.5f : 5.f)) {
        // It turns as far as the wheel asks and comes back in line with its path before it lands.
        float off=wrapAngle(v.yaw-heading(travel));
        if (v.netted) {
            // Thrown back by the net it turns all the way round, the way the wheel is held.
            if (std::abs(off)>2.6f && controls.steer*off>0) off-=std::copysign(Tau,off);
            v.yawRate+=clamp(8.f*(clamp(-3.f*off,-3.4f,3.4f)-v.yawRate),-16.f,16.f)*dt;
        } else if (std::abs(off)<1.2f) v.yawRate+=clamp(5.f*(clamp(3.f*(.5f*controls.steer-off),-1.3f,1.3f)-v.yawRate),-7.f,7.f)*dt;
    }
    v.pitch+=v.pitchRate*dt;
    v.roll+=v.rollRate*dt;
    v.yaw=wrapAngle(v.yaw+v.yawRate*dt);
    if (!supported || closing<=0 || (park && meetsWall(*park,start.xy()-park->center,origin-V3{park->center,Shelf},ground-Shelf))) return;
    const float reach=.5f*(s.wheelbase*std::abs(std::sin(v.pitch-slopePitch))
                         +s.track*std::abs(std::sin(v.roll-slopeRoll)));
    if (v.heave>reach+(s.bike ? .028f : .065f)) return;
    float blow=closing;
    if (park) {
        // The ground takes the speed into it and no more. A slope down gives speed for height, one that rises costs it.
        const V3 normal=unit(V3{-slope,1});
        V3 pace{travel,vz};
        blow=std::max(0.f,-dot(pace,normal));
        pace+=normal*blow;
        v.velocity={pace.xy(),dot(pace.xy(),slope)};
    }
    // Resolve the fast part of the impact here. Only the damped residual
    // reaches the spring solver, so a bump stop cannot catapult the axle.
    v.heave=reach+(s.bike ? .016f : .033f);
    // The first axle down turns the other toward the road. Do not preload
    // wheels that are still above the limit of their suspension travel.
    const float impulse=std::min(1.5f,closing/s.wheelbase);
    v.pitchRate=v.pitchRate*.25f-impulse*clamp(5.f*(v.pitch-slopePitch),-1.f,1.f);
    // On a bank the lower side has to come down as well, however softly the upper one touched.
    v.rollRate=v.rollRate*.25f-(park ? std::max(2.f,impulse) : impulse)*clamp(4.f*(v.roll-slopeRoll),-1.f,1.f);
    takeLoad(v,s,blow,slopePitch,slopeRoll);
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
        const StuntPark* park=stuntParkAt(b.origin);
        // In a park a roof can slide off a high edge. Beside a block it stays on the lower ground.
        if (park) if (const float under=Shelf+park->rise(b.origin.xy()-park->center,nullptr,b.origin.z-Shelf);under<b.origin.z+1.6f) datum=under;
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
    v.track=-1;
    v.tumbling=true;
    v.aimedJump=false;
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
    auto [yaw,pitch,roll]=frameAngles(b);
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

// Onto a track from beside or above. The surface takes the speed into it.
static void settle(Vehicle& v,int track,float at,float side,const Frame& on,V3 floor) {
    v.track=track;
    v.trackAt=at;
    v.trackSide=side;
    v.trackLean=spec(v.model).bike ? v.roll : 0.f;
    const V3 velocity=v.velocity+Up*v.heaveRate;
    v.velocity=velocity-on.z*dot(velocity,on.z);
    v.p=on.origin+floor;
    v.heave=v.heaveRate=0;
    v.freeTime=-1;
}

void beginFlight(Vehicle& v,const Vehicle& previous,const City& city) {
    if (v.overboard || v.freeMotion() || v.onLoop() || previous.onLoop()) return;
    const Spec& s=spec(v.model);
    const StuntPark* park=stuntParkAt(v.p);
    if (park && std::abs(v.heave)<.35f) {
        // Tracks only take a car at one of their two ends or over an edge that lies on the ground, never from the floor below.
        const V3 floor{park->center,Shelf};
        const auto& tracks=parkLayout(*park).tracks;
        for (int i=0;i<int(tracks.size());++i) {
            const ParkTrack& track=tracks[i];
            float along=-1,side=0;
            if (track.walls || track.foot!=0 || !track.find(v.p-floor,along,side,.6f) || track.curlAt(along)!=0 || along<2 || along>track.length()-2) continue;
            const Frame on=track.at(along,side);
            if (on.origin.z>.5f || dot(v.velocity,on.y)*side>=0) continue;
            settle(v,i,along,side,on,floor);
            return;
        }
        for (int i=0;i<int(tracks.size());++i) for (bool far:{false,true}) {
            const ParkTrack& track=tracks[i];
            const float end=far ? track.length() : 0.f,curl=track.curlAt(end),into=far ? -1.f : 1.f;
            Frame foot=track.middle(end);
            float side=dot(v.p-floor-foot.origin,foot.y);
            if (track.foot!=0) { // On a curled end the place across decides how high and how steep it is.
                side=track.foot+std::atan2(side*curl,1-dot(v.p-floor-foot.origin,foot.z)*curl)/curl;
                foot=track.at(end,side);
            }
            const V3 now=v.p-floor-foot.origin,last=previous.p-floor-foot.origin;
            const float x=dot(now,foot.x)*into;
            if (x<0 || dot(last,foot.x)*into>0 || std::abs(side)>track.half-.5f*s.width || std::abs(dot(now,foot.z))>.4f ||
                dot(v.velocity,foot.x)*into<1) continue;
            v.track=i;
            v.trackAt=far ? track.length()-x : x;
            v.trackSide=side;
            v.trackLean=s.bike ? v.roll : 0.f;
            v.velocity.z=0;
            return;
        }
    }
    const auto leave=[&](float datum,float vertical) {
        v.freeTime=v.restTime=0;
        v.aimedJump=v.netted=false;
        v.heave+=v.p.z-datum;
        v.p.z=datum;
        v.velocity.z=0;
        v.heaveRate=vertical;
        const float spin=park ? (s.bike ? .6f : .9f) : s.bike ? .12f : .36f;
        v.pitchRate=clamp(v.pitchRate,-spin,spin);
        v.rollRate=clamp(v.rollRate,-.25f,.25f);
        releaseWheels(v);
    };
    // Past a lip the ground falls away from the line of the face that led there. Leave along that line,
    // with all of the speed. A slope beyond that points down says nothing about the takeoff.
    if (const StuntPark* before=park ? stuntParkAt(previous.p) : nullptr; before==park && park) {
        V2 face;
        const V2 from=previous.p.xy()-park->center,move=v.p.xy()-previous.p.xy();
        const float z=v.p.z+v.heave-Shelf,low=park->rise(from,&face,z),high=park->rise(from+move,nullptr,z),line=low+dot(face,move);
        if (high<line-.16f && len2(move)>1.e-6f) {
            const float grade=dot(face,unit(v.velocity.xy()));
            const float run=len(v.velocity.xy()),up=std::max(previous.velocity.z+previous.heaveRate,v.velocity.z+v.heaveRate);
            const float vertical=grade>.05f ? lerp(up,run*grade,.8f) : std::min(up,run*grade);
            // The lip turns the speed upward. It adds none.
            const float keep=std::min(1.f,std::hypot(run,up)/std::max(.01f,std::hypot(run,vertical)));
            v.velocity=v.velocity*keep;
            leave(v.p.z,vertical*keep);
            return;
        }
        if (v.p.z>Shelf+high+.4f) { // It came down on an edge and slid off again.
            leave(v.p.z,std::min(0.f,v.heaveRate));
            return;
        }
    }
    if (park && (v.heave<-.9f || (v.heave<-.15f && len2(v.velocity.xy())<4))) {
        // Hung over the edge of a block it slides off to the lower side instead of sinking in or resting there.
        const V2 middle=v.p.xy()-park->center,nose=dir(v.yaw)*(.5f*s.length),side=right(dir(v.yaw))*(.5f*s.width+.3f);
        const auto high=[&](V2 off) {return park->rise(middle+off,nullptr,v.p.z-Shelf);};
        const V2 down=unit(nose*(high(-nose)-high(nose))+side*(high(-side)-high(side)));
        v.velocity+=V3{down*(12*FixedDt),0};
        if (v.heave<-.9f) {
            v.heave=-.9f;
            v.heaveRate=std::max(v.heaveRate,-v.velocity.z);
        }
    }
    // Lean counts from the road, which can be banked steeply itself.
    float bank=0;
    if (park || (std::abs(v.roll)>.2f && v.p.y>CityEdge)) {
        V2 slope;
        city.driveHeight(v.p,city.sample(v.p,v.road),&slope);
        bank=-std::atan(dot(slope,right(dir(v.yaw))));
    }
    // A rider catches a motorcycle at any angle, unless its tail comes round in a drift.
    const bool tipped=s.bike ? v.driftTime>0 && std::abs(v.roll-bank)>radians(68.f)
                             : park ? v.body().z.z<.3f // Over a crest the ground falls away under a car that is only taking off.
                             : std::abs(v.pitch)>radians(32.f) || std::abs(v.roll-bank)>radians(31.f);
    if (tipped) {
        startTumble(v);
        return;
    }
    if (previous.p.z<5.2f || previous.p.z>60.f) return;
    // On a nose-first landing the rear axle is still falling after the
    // front springs take the load. Resolve its impact once, leaving the
    // compression speed the dampers can handle to the suspension.
    if (!park && !s.bike && v.heaveRate<0 && v.pitchRate>0 && v.crashDelta==0 &&
        previous.wheels[0].contact && previous.wheels[1].contact &&
        !previous.wheels[2].contact && !previous.wheels[3].contact &&
        (v.wheels[2].contact || v.wheels[3].contact)) {
        const float arm=s.frontWeight*s.wheelbase*std::cos(v.pitch);
        const float closing=arm*v.pitchRate-v.heaveRate;
        const float response=arm/radiiSquared(s).y;
        const float impulse=std::max(0.f,closing-2.f)/(1.f+arm*response);
        v.heaveRate+=impulse;
        v.pitchRate-=impulse*response;
    }
    // A bowl has a rounded lip that can be crossed in any direction. Carry
    // the actual launch velocity into the same flight as an open-ended ramp.
    if (v.heave>.3f && stuntParkAt(previous.p) &&
        std::none_of(v.wheels.begin(),v.wheels.end(),[](const Wheel& wheel) {return wheel.contact;})) {
        leave(v.p.z,v.heaveRate+v.velocity.z);
        return;
    }
    for (const Jump& jump:Jumps) {
        const float actual=v.heaveRate+v.velocity.z;
        const float last=dot(previous.p.xy()-jump.toe.xy(),jump.direction);
        if (!jump.over(previous.p.xy()) || jump.over(v.p.xy())) continue;
        if (jump.rise(last)<.25f || std::abs(previous.p.z-jump.at(last).z)>.22f) continue;
        const float forward=dot(v.velocity.xy(),jump.direction);
        const float slope=jump.grade*sat(last/jump.lead);
        float vertical=lerp(actual,forward*slope,.84f);
        leave(jump.toe.z,vertical);
        if (dot(v.p.xy()-jump.toe.xy(),jump.direction)>jump.length) {
            aimFlight(v,s,jump,vertical);
            v.heaveRate=vertical;
        }
        return;
    }
}

// The nets around and over a park. They give a little, take the speed that points outward and let a car slide on
// along them and back down. Behind them nothing holds, so a car can only be on the inside or come in by the gate.
void catchNet(Vehicle& v,V3 previous) {
    if (v.overboard || v.onLoop()) return;
    const V3 origin=v.p+Up*v.heave;
    for (const StuntPark& park:StuntParks) {
        const V3 local=origin-V3{park.center,Shelf},last=previous-V3{park.center,Shelf};
        if (std::abs(local.x)>park.half.x+60 || std::abs(local.y)>park.half.y+60) continue;
        const auto stays=[&](V3 now) {
            // Into the side of a block or the wall of a pipe where nothing else stopped it. It stays on this side.
            if (!meetsWall(park,last.xy(),now,last.z)) return false;
            v.p.x=previous.x;
            v.p.y=previous.y;
            v.velocity={v.velocity.xy()*-.2f,v.velocity.z};
            if (v.freeMotion()) {
                v.p.z=Shelf+park.rise(last.xy(),nullptr,local.z);
                v.heave=origin.z-v.p.z;
            }
            return true;
        };
        const auto& tracks=parkLayout(park).tracks;
        if (v.freeMotion() && !v.tumbling) for (int i=0;i<int(tracks.size());++i) {
            // Where a track is still low and nearly level, a car that skipped comes down on it again and not beneath it.
            float s=-1,side=0;
            if (!tracks[i].find(local,s,side,1.6f)) continue;
            const Frame on=tracks[i].at(s,side);
            if (on.origin.z>2.4f || on.z.z<.75f || dot(local-on.origin,on.z)>0 || dot(last-on.origin,on.z)<=0) continue;
            settle(v,i,s,side,on,{park.center,Shelf});
            return;
        }
        if (stays(local)) return;
        if (v.freeMotion()) for (const ParkPiece& piece:parkLayout(park).pieces) {
            // In the air inside a pipe its round wall turns a car back in.
            if (piece.bore<=0) continue;
            const V2 q=piece.local(local.xy()),was=piece.local(last.xy());
            const V2 off{q.y,local.z-piece.base-piece.bore};
            if (q.x<piece.line.front().d || q.x>piece.line.back().d || std::abs(was.y)>piece.bore || off.y>piece.bore || len(off)<piece.bore-1.2f || off.y<-.5f*piece.bore) continue;
            const V2 out=unit(off),side=rotate(V2{0,1},piece.yaw);
            const V3 in{side*-out.x,-out.y},push=in*(len(off)-piece.bore+1.2f);
            V3 velocity=v.velocity+Up*v.heaveRate;
            v.p+=V3{push.xy(),0};
            v.heave+=push.z;
            if (const float away=-dot(velocity,in);away>0) velocity+=in*(1.1f*away);
            v.velocity={velocity.xy(),v.velocity.z};
            v.heaveRate=velocity.z-v.velocity.z;
            return;
        }
        V3 back;
        const bool street=park.avenueHalf>0 && std::abs(last.x)<park.avenueHalf && last.z<StuntPark::Deck-1.6f;
        const bool passed=last.x>park.half.x && std::abs(last.y+park.center.y-park.entrance.y)<StuntPark::EntranceHalfWidth;
        if (street || passed || (!park.gate(last) && park.net(last,back)<-1.5f)) continue; // It never was inside.
        const Spec& s=spec(v.model);
        float in=park.net(local,back);
        if (park.gate(local) && v.freeMotion() && v.heave>.8f) { // The way out is for wheels on the ground.
            in=park.half.x-local.x;
            back={-1,0,0};
        }
        const Frame body=v.body();
        const float room=.5f*(s.length*std::abs(dot(body.x,back))+s.width*std::abs(dot(body.y,back)))+(back.z<-.1f ? s.height*-back.z : 0.f);
        if (in>=room) continue;
        const V3 push=back*(room-in);
        if (stays(local+push)) return; // Beside the gate the net would push it into the rim.
        v.p+=V3{push.xy(),0};
        if (v.freeMotion()) v.heave+=push.z;
        V3 velocity=v.velocity+Up*v.heaveRate;
        const float out=-dot(velocity,back);
        if (out>0) {
            // Straight into it the net throws a car back onto the slope below. Along it a car just slides on.
            velocity+=back*(out+(back.z>-.7f ? clamp(.45f*out,0.f,9.f) : .08f*out));
            v.netted=true;
            v.velocity={velocity.xy(),v.velocity.z};
            v.heaveRate=velocity.z-v.velocity.z;
        }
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
    v.rpm=v.damage.stalled() ? 0.f : damp(v.rpm,lerp(s.idle,s.redline*.96f,v.accelDemand),2.5f,dt);
    for (int i=0;i<4;i+=s.bike ? 2 : 1) {
        Wheel& w=v.wheels[i];
        w.travel=damp(w.travel,s.bike ? -.037f : -.090f,20.f,dt);
        w.omega=approach(w.omega,0,dt*(v.braking ? 240.f : 4.f));
        w.spin=wrapAngle(w.spin+w.omega*dt);
    }
    if (v.tumbling) tumble(v,city,s,dt);
    else sail(v,city,s,controls,dt);
}

} // namespace night

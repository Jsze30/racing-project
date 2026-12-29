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

// Above the avenue a car can be in flight on either side of the deck.
const StuntPark* parkUnderBody(V3 origin) {
    const StuntPark* park=stuntParkAt(origin);
    if (park && park->bridges(origin.xy()-park->center) && origin.z<Shelf+StuntPark::Deck-1.6f) return nullptr;
    return park;
}

V3 bodyShoulder(const Spec& s,float end,float side) {
    return {.40f*end*s.length,.48f*side*s.width,.46f*s.height};
}

// Springs alone cannot lift a fast car up the foot of a steep ramp in time, and a corner that swings round can cut an
// edge. Where a wheel or the body has gone in, a slope lifts it out and an upright side pushes it back. Either takes the speed into it.
void bearOnPark(Vehicle& v,const Spec& s,const StuntPark& park) {
    const V3 floor{park.center,Shelf},scale=radiiSquared(s);
    const auto& layout=parkLayout(park);
    const float half=.5f*s.track,axle=.5f*s.wheelbase;
    const std::array<V3,4> wheels{{{axle,half,.085f},{axle,-half,.085f},{-axle,half,.085f},{-axle,-half,.085f}}};
    Frame b=v.body();
    // A side wall or the sloped hip of a ramp can pass between the wheels.
    const auto overEdge=[&](const ParkPiece& piece) {
        if (piece.shape!=ParkPiece::Shape::Run || piece.rim) return false;
        const V2 p=piece.local(b.point({0,0,.5f*s.height}).xy()-park.center);
        const float reach=.5f*(s.length+s.width);
        if (p.x<piece.line.front().d-reach || p.x>piece.line.back().d+reach) return false;
        const V2 across=right(dir(piece.yaw));
        const float arm=.5f*(s.length*std::abs(dot(b.x.xy(),across))+s.width*std::abs(dot(b.y.xy(),across))
                             +s.height*std::abs(dot(b.z.xy(),across)))+.08f;
        const float in=.5f*piece.width-std::abs(p.y);
        const float hip=!piece.across.empty() && v.freeMotion() && v.velocity.z+v.heaveRate<0 ? piece.across.back().d : 0.f;
        // A bumper can meet the middle of a ramp before the axle lands. A pipe has its own riding surface.
        const bool landing=v.freeMotion() && !v.tumbling && piece.bore==0 && !piece.across.empty();
        return in>=-arm && (in<=arm+hip || landing);
    };
    const bool supportBody=!s.bike && std::any_of(layout.pieces.begin(),layout.pieces.end(),overEdge);
    for (int pass=0;pass<3;++pass) {
        bool touched=false;
        const auto bear=[&](V3 at,bool shell) {
            const V3 world=b.point(at),p=world-floor;
            V2 slope;
            // Keep body points under the same roof as the axle midpoint.
            const float layer=std::min(p.z,b.origin.z-Shelf);
            const float z=park.ground(p.xy(),&slope,layer),deep=z-p.z;
            if (deep<=.002f) return;
            const V2 arm=(world-b.origin).xy();
            const V3 n=unit(V3{-slope,1});
            // Leave airborne wheels to the landing solver. The body itself can strike a hip while the middle clears it.
            bool step=v.freeMotion() && (!shell || v.tumbling || dot(b.z,n)<.35f);
            // Where the ground steps up on the way there from the middle of the car, it is no way up.
            if (!step) {
                const V2 middle=b.origin.xy()-park.center;
                const int parts=std::max(1,int(std::ceil(len(arm)/.3f)));
                float last=park.ground(middle,nullptr,layer);
                for (int i=1;i<=parts && !step;++i) {
                    const float next=i==parts ? z : park.ground(middle+arm*(float(i)/float(parts)),nullptr,layer);
                    step=next-last>.66f;
                    last=next;
                }
            }
            if (step) {
                const ParkFace* wall=nullptr;
                float least=1.2f;
                for (const ParkFace& face:layout.faces) {
                    const V2 off=p.xy()-face.a;
                    const float in=-dot(off,face.normal);
                    if (in<0 || in>=least || p.z<face.low-.3f || dot(arm,face.normal)>0) continue;
                    const float on=dot(off,unit(face.b-face.a));
                    if (on<-.05f || on>len(face.b-face.a)+.05f) continue;
                    // A sloping wall can stand higher here than at the middle of its span.
                    if (p.z>face.high) {
                        const V2 edge=p.xy()+face.normal*in;
                        const float below=park.ground(edge+face.normal*.02f,nullptr,layer);
                        if (park.ground(edge-face.normal*.02f,nullptr,layer)<=std::max(p.z,below+.25f)) continue;
                    }
                    wall=&face;
                    least=in;
                }
                if (!wall) return;
                v.p+=V3{wall->normal*std::min(least+.002f,.25f),0}; // Eased out, never thrown across in one step.
                if (const float into=-dot(v.velocity.xy(),wall->normal);into>0) v.velocity+=V3{wall->normal*into,0};
                b=v.body();
                touched=true;
                return;
            }
            const float x=dot(arm,dir(v.yaw)),y=cross(dir(v.yaw),arm);
            const float share=1/(1+x*x/scale.y+(s.bike ? 0.f : y*y/scale.x)),lift=deep*share;
            v.heave+=lift;
            v.pitch+=lift*x/scale.y;
            if (!s.bike) v.roll-=lift*y/scale.x;
            const V3 speed{v.velocity.xy()+right(arm)*v.yawRate,v.velocity.z+v.heaveRate+x*v.pitchRate-y*v.rollRate};
            if (const float into=-dot(speed,n);into>0) {
                const float blow=into/(1+n.z*n.z*(1/share-1));
                v.velocity+=V3{n.xy()*blow,0};
                v.heaveRate+=n.z*blow;
                v.pitchRate+=n.z*blow*x/scale.y;
                if (!s.bike) v.rollRate-=n.z*blow*y/scale.x;
            }
            b=v.body();
            touched=true;
        };
        for (const V3& at:wheels) bear(at,false);
        // Where only part of a bumper or the floorpan hangs over an edge, the rest still carries the body.
        if (!supportBody) {
            const float side=(s.bike ? .1f : .4f)*s.width;
            for (float x:{.47f,-.47f,0.f}) for (float y:{side,-side}) bear({x*s.length,y,.2f},false);
            bear({0,0,.16f},false);
            if (s.bike && v.freeMotion()) for (float sign:{1.f,-1.f}) bear({-.4f*s.length,sign*.45f*s.width,.19f*s.height},false);
        } else {
            if (v.freeMotion()) for (float end:{1.f,-1.f}) for (float sign:{1.f,-1.f})
                bear({end*.47f*s.length,sign*.46f*s.width,.9f*s.height},false);
            for (float end:{1.f,-1.f}) {
                bear({end*.50f*s.length,0,.08f},true);
                for (float sign:{1.f,-1.f}) {
                    bear({end*.49f*s.length,sign*.22f*s.width,.08f},true);
                    bear({end*.46f*s.length,sign*.49f*s.width,.10f},true);
                    bear({end*.22f*s.length,sign*.49f*s.width,.09f},true);
                    bear({end*.27f*s.length,sign*.20f*s.width,.06f},true);
                    bear({end*.48f*s.length,sign*.39f*s.width,.10f},true);
                }
            }
            for (float side:{0.f,-.24f,.24f}) bear({0,side*s.width,.07f},true);
        }
        for (float end:{1.f,-1.f}) for (float sign:{1.f,-1.f}) bear(bodyShoulder(s,end,sign),true);
        if (!touched) return;
    }
}

void takeLoad(Vehicle& v,const Spec& s,float closing,float grade=0,float bank=0) {
    v.freeTime=-1;
    v.tumbling=v.netted=false;
    v.aimedJump=v.turned=false;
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

// One step of a free turn about the mass center.
void turnTo(Vehicle& v,const Spec& s,Frame b,V3 omega,float dt) {
    const V3 center=b.point(cg(s));
    turnBody(b,omega*dt);
    b.origin=center-b.vector(cg(s));
    storeAxes(v,b,omega);
    if (b.z.z>0 && std::abs(v.pitch)>.5f*Pi) { // The same attitude, said the plain way for the wheels.
        const V3 angles=frameAngles(b);
        v.yaw=angles.x;
        v.pitch=angles.y;
        v.roll=angles.z;
    }
    // Yaw and roll share a part of their axes on a steep nose.
    const float along=dot(omega,b.x),steep=b.x.z;
    v.yawRate=(omega.z-steep*along)/std::max(.1f,1-steep*steep);
    v.rollRate=steep*v.yawRate-along;
    v.pitchRate=-dot(omega.xy(),right(dir(v.yaw)));
    v.p={b.origin.xy(),v.p.z};
    v.heave=b.origin.z-v.p.z;
}

// As on a plane the stick rolls and pitches the body while the rudder yaws it.
// It changes no arc. Hands off, a car that is on its side or its roof comes back onto its wheels by itself, along its path.
// Reports whether it did anything, because a plain jump needs none of this.
bool trick(Vehicle& v,const Spec& s,const Controls& controls,V2 travel,V2 slope,float path,float landing,float remaining,float dt) {
    // A hop over a curb or a crest is over before the hands take hold.
    const float hold=smooth(.18f,.42f,v.freeTime)*smooth(.3f,1.2f,v.heave);
    const float lift=controls.pitch*hold,spin=controls.rudder*hold,roll=controls.steer*hold;
    const bool asked=std::max({std::abs(lift),std::abs(spin),std::abs(roll)})>.02f;
    Frame b=v.body();
    v.turned|=asked || v.barrel!=0;
    if (asked) v.barrel=0; // A deliberate input on any axis takes over from a twisted ramp.
    if (v.barrel!=0) {
        // Once around, and level again a moment before the wheels are down.
        const float rate=clamp(v.barrel/std::max(.05f,remaining-.2f),-9.f,9.f);
        V3 omega=spinOf(v);
        omega+=(cross(b.x,V3{unit(b.x.xy(),dir(v.yaw))*std::cos(path),std::sin(path)})*4.f-b.x*rate-omega)*(1-std::exp(-14.f*dt));
        const float done=-dot(omega,b.x)*dt;
        turnTo(v,s,b,omega,dt);
        v.barrel=(v.barrel-done)*v.barrel>.0004f ? v.barrel-done : 0.f;
        return true;
    }
    if (!v.turned && b.z.z>.35f && std::abs(b.y.z)<.5f) return false;
    // A rider can throw a bike around. Cars need a sustained input and a much longer jump to turn all the way over.
    V3 want=s.bike ? b.z*(2.3f*spin)-b.y*(4.f*lift)-b.x*(6.6f*roll)
                   : b.z*(1.25f*spin)-b.y*(2.05f*lift)-b.x*(2.65f*roll);
    V3 level{};
    if (!asked) {
        // The near end goes first, so a car that turned round lands on its wheels backwards.
        V2 way=len2(travel)>9 ? unit(travel) : unit(b.x.xy(),dir(v.yaw));
        const float end=dot(way,b.x.xy())<0 ? -1.f : 1.f;
        way=way*end;
        level=rotationBetween(b,pose({},heading(way),lerp(end*path,std::atan(dot(way,slope)),landing),-std::atan(cross(way,slope))*landing));
    } else if (std::abs(roll)<=.02f) {
        level=b.x*-std::atan2(b.y.z*(b.z.z<0 ? -1.f : 1.f),std::abs(b.z.z));
    } else if (std::abs(lift)<=.02f && std::abs(spin)<=.02f) {
        // Follow the arc on a plain roll, without fighting a simultaneous pitch or yaw.
        level=cross(b.x,V3{unit(b.x.xy())*std::cos(path),std::sin(path)});
    }
    level*=3.2f;
    want+=level*std::min(1.f,lerp(3.6f,7.f,smooth(.9f,.3f,remaining))/std::max(.01f,len(level)));
    V3 omega=spinOf(v);
    const float response=asked && !s.bike ? 5.f : 9.f;
    omega+=(want-omega)*(1-std::exp(-response*dt));
    turnTo(v,s,b,omega,dt);
    return true;
}

// The two bumpers, the shoulders and the roof. Use the same shape for a landing and for a hit from below.
void bodyPoints(const Spec& s,const auto& visit) {
    for (float end:{-1.f,1.f}) for (float side:{-1.f,1.f})
        for (const V3& at:{V3{.46f*end*s.length,(s.bike ? .2f : .43f)*side*s.width,.12f},bodyShoulder(s,end,side),
                           V3{(s.bike ? .1f : .2f)*end*s.length,(s.bike ? .1f : .36f)*side*s.width,s.height-.04f}})
            visit(at);
}

// How far a body reaches down to a surface from its origin.
float underside(const Vehicle& v,const Spec& s,V3 normal) {
    const Frame b=v.body();
    float most=0;
    bodyPoints(s,[&](V3 at) {most=std::max(most,-dot(b.vector(at),normal));});
    return most;
}

void sail(Vehicle& v,const City& city,const Spec& s,const Controls& controls,float dt) {
    const float vertical=v.velocity.z+v.heaveRate;
    const float speed=len(v.velocity.xy());
    const float drag=.6125f*s.drag*speed/s.mass;
    const StuntPark* park=parkUnderBody(v.p+Up*v.heave);
    // In a park the wheel shifts the car a little to the side. It bends no arc, but it saves a landing.
    const float correction=s.bike ? 2.4f : 1.f;
    const V2 travel=v.velocity.xy()*(1.f-drag*dt)+(park ? right(dir(v.yaw))*(correction*controls.steer*dt) : V2{});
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
    V2 axis=dir(v.yaw);
    float slopePitch=std::atan(dot(axis,slope));
    float slopeRoll=-std::atan(cross(axis,slope));
    // On a drop the datum follows the body. Brace for the lower street
    // before it comes into wheel reach, allowing for the rest of the fall.
    const float closing=climb-vz,clearance=origin.z-floor;
    const float remaining=(std::sqrt(closing*closing+2*fall*std::max(0.f,clearance))-closing)/fall;
    const float landing=closing>0 && (supported || clearance>0) ? smooth(s.bike || park ? .48f : .22f,.035f,remaining) : 0.f;
    const float path=std::atan2(vz,std::max(10.f,speed));
    const float attitude=s.bike ? clamp(.64f*path,-.053f,.14f)-1.2f*v.rider.sway.x
                                : clamp(.80f*path,-.39f,.58f);
    // A pedal held over the lip leaves the arc alone.
    const float lean=park ? (s.bike ? .5f : .28f)*controls.pitch : 0.f;
    const float target=lerp(attitude+lean,slopePitch,landing);
    if (!trick(v,s,controls,travel,slope,clamp(.80f*path,-.39f,.58f),landing,remaining,dt)) {
        // The spin of the takeoff runs on before the nose settles into the arc.
        const float response=(s.bike ? 4.f : lerp(2.5f,5.f,smooth(12.f,82.f,speed)))*(park ? smooth(-.12f,.45f,v.freeTime) : 1.f);
        const float rate=std::sqrt(gravity/Gravity)*lerp(response,s.bike ? 14.f : 9.f,landing);
        v.pitchRate+=((target-v.pitch)*rate*rate-1.85f*rate*v.pitchRate)*dt;
        const float tilt=park ? .16f*controls.steer*(1-landing) : 0.f;
        v.rollRate+=((slopeRoll*landing+tilt-v.roll)*rate*rate-1.8f*rate*v.rollRate)*dt;
        v.yawRate*=std::exp(-.52f*dt);
        if (park && speed>(v.netted ? 1.5f : 5.f)) {
            // A small yaw correction on a short hop comes back in line with the path before landing.
            float off=wrapAngle(v.yaw-heading(travel));
            if (v.netted) {
                // Thrown back by the net it turns all the way round, the way the wheel is held.
                if (std::abs(off)>2.6f && controls.rudder*off>0) off-=std::copysign(Tau,off);
                v.yawRate+=clamp(8.f*(clamp(-3.f*off,-3.4f,3.4f)-v.yawRate),-16.f,16.f)*dt;
            } else if (std::abs(off)<1.2f) v.yawRate+=clamp(5.f*(clamp(3.f*(.5f*controls.rudder-off),-1.3f,1.3f)-v.yawRate),-7.f,7.f)*dt;
        }
        v.pitch+=v.pitchRate*dt;
        v.roll+=v.rollRate*dt;
        v.yaw=wrapAngle(v.yaw+v.yawRate*dt);
    } else {
        axis=dir(v.yaw);
        slopePitch=std::atan(dot(axis,slope));
        slopeRoll=-std::atan(cross(axis,slope));
    }
    if (!supported || closing<=0 || (park && meetsWall(*park,start.xy()-park->center,origin-V3{park->center,Shelf},ground-Shelf))) return;
    if (const V3 normal=unit(V3{-slope,1});dot(v.body().z,normal)<(s.bike ? .35f : .5f)) { // On its side or its roof nothing carries it.
        if (v.heave*normal.z<underside(v,s,normal)+.02f) startTumble(v);
        return;
    }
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
        const StuntPark* park=parkUnderBody(b.origin);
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
                point(bodyShoulder(s,end,side),.032f);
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
    if (!s.bike && touch && b.z.z>.97f && len(omega)<2.1f && v.heave<.21f && v.heaveRate<1.5f) { // Not while a blast lifts it off its wheels.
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

// Onto a track or the cage, wheels first. The surface takes the speed into it, and the body comes down into line with it.
static void settle(Vehicle& v,int track,float at,float side,const Frame& on,V3 floor,const ParkTrack* surface=nullptr) {
    const Frame body=v.body();
    const V3 nose=unit(body.x-on.z*dot(body.x,on.z),on.x);
    v.track=track;
    v.trackAt=at;
    v.trackSide=side;
    v.trackLean=spec(v.model).bike ? std::atan2(-dot(body.y,on.z),dot(body.z,on.z)) : 0.f;
    Frame axes{{},nose,cross(on.z,nose),on.z};
    if (surface) surface->alignAxles(axes,on,at,side,spec(v.model).wheelbase);
    v.trackTurn=rotationBetween(axes.compose(pose({},0,0,v.trackLean)),body);
    v.trackGap=clamp(dot(body.origin-floor-on.origin,on.z),0.f,1.f);
    const V3 velocity=v.velocity+Up*v.heaveRate;
    const float closing=-dot(velocity,on.z);
    if (!v.freeMotion() && track!=Vehicle::Cage) {
        // Rolling over a bank's foot turns ground speed uphill. Only an airborne landing loses its closing speed.
        const V3 travel{velocity.xy(),0};
        v.velocity=travel-(Up+on.z)*(dot(travel,on.z)/(1+on.z.z));
    } else v.velocity=velocity+on.z*closing;
    v.p=on.origin+floor;
    v.heave=v.heaveRate=0;
    if (v.freeMotion()) v.impact=std::max(v.impact,smooth(3,15,closing)*.26f);
    v.freeTime=-1;
    v.barrel=0;
    v.netted=v.turned=v.aimedJump=false;
}

void beginFlight(Vehicle& v,const Vehicle& previous,const City& city) {
    if (v.overboard || v.freeMotion() || v.onLoop() || previous.onLoop()) return;
    const Spec& s=spec(v.model);
    const StuntPark* park=stuntParkAt(v.p);
    if (park && std::abs(v.heave)<.35f) {
        // Tracks only take a car at one of their two ends or over an edge that lies on the ground, never from the floor below.
        const V3 floor{park->center,Shelf};
        // Up the bend at the edge, where that is what carries it.
        if (V3 up; !park->gate(v.p-floor) && park->bends(v.p-floor) && std::abs(park->net(v.p-floor,up))<.3f && up.z<.95f) {
            settle(v,Vehicle::Cage,0,0,park->shell(v.p-floor,v.body().x),floor);
            return;
        }
        const auto& tracks=parkLayout(*park).tracks;
        const float step=len(v.p.xy()-previous.p.xy());
        for (int i=0;i<int(tracks.size());++i) {
            const ParkTrack& track=tracks[i];
            float along=-1,side=0;
            if (!track.find(v.p-floor,along,side,.6f+step) || along<=0 || along>=track.length()) continue;
            const Frame on=track.at(along,side);
            const float across=dot(v.velocity,on.y);
            const float edge=track.foot!=0 && across>0 ? -track.half : std::copysign(track.half,side);
            if (on.z.z<=0 || across*edge>=0) continue;
            // At speed the first point projected onto a steep bank can be well below its surface.
            // Enter a walled track at its flush corner, or use that extra reach on a bank,
            // only when this step actually crossed the low edge from outside.
            if (track.walls || (track.foot!=0 && edge>0) || on.origin.z>.5f || std::abs(dot(v.p-floor-on.origin,on.z))>.6f) {
                const Frame lip=track.at(along,edge);
                const V2 out=lip.y.xy()*edge;
                if (lip.origin.z>.3f || dot((previous.p-floor-lip.origin).xy(),out)<0 ||
                    dot((v.p-floor-lip.origin).xy(),out)>0) continue;
            }
            settle(v,i,along,side,on,floor);
            return;
        }
        for (int i=0;i<int(tracks.size());++i) for (bool far:{false,true}) {
            const ParkTrack& track=tracks[i];
            const float end=far ? track.length() : 0.f,into=far ? -1.f : 1.f;
            const Frame foot=track.middle(end);
            const float side=track.foot+dot(v.p-floor-foot.origin,foot.y);
            const V3 now=v.p-floor-foot.origin,last=previous.p-floor-foot.origin;
            const float x=dot(now,foot.x)*into;
            // The track starts at ground level. The axle can cross with one wheel still outside.
            if (x<0 || dot(last,foot.x)*into>0 || std::abs(side)>track.half || std::abs(dot(now,foot.z))>.4f ||
                dot(v.velocity,foot.x)*into<=0) continue;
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
        v.aimedJump=v.netted=v.turned=false;
        v.barrel=0;
        v.heave+=v.p.z-datum;
        v.p.z=datum;
        v.velocity.z=0;
        v.heaveRate=vertical;
        const float spin=park ? (s.bike ? .6f : .9f) : s.bike ? .12f : .36f;
        v.pitchRate=clamp(v.pitchRate,-spin,spin);
        v.rollRate=clamp(v.rollRate,-.25f,.25f);
        releaseWheels(v);
        if (park) for (const ParkPiece& piece:parkLayout(*park).pieces) {
            // Over the edge of a twisted ramp, with the time to come around before the ground.
            if (piece.twist==0 || dot(v.velocity.xy(),dir(piece.yaw))<4) continue;
            const V2 q=piece.local(previous.p.xy()-park->center);
            const auto crest=std::max_element(piece.line.begin(),piece.line.end(),[](const Knot& a,const Knot& b) {return a.z<b.z;});
            if (q.x<crest->d-3 || q.x>piece.line.back().d || std::abs(q.y)>.5f*piece.width+.5f) continue;
            const float air=(vertical+std::sqrt(std::max(0.f,vertical*vertical+2*JumpGravity*(v.p.z+v.heave-Shelf))))/JumpGravity;
            if (air>.66f) v.barrel=std::copysign(Tau,-piece.twist)-v.roll;
        }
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

// Nose, side or roof first into something of a park that the sweeps along the ground do not know. `inward` leads out of it.
static void slam(Vehicle& v,V3 inward,float closing) {
    if (closing<1.5f) return;
    const Spec& s=spec(v.model);
    const Frame b=v.body();
    const V3 velocity=v.velocity+Up*v.heaveRate;
    const V2 in=len2(inward.xy())>.09f ? unit(inward.xy()) : unit(-velocity.xy(),-dir(v.yaw));
    const V2 nose=dir(v.yaw),side=right(nose);
    const V2 arm=nose*std::copysign(.5f*s.length*smooth(.1f,.5f,std::abs(dot(nose,in))),-dot(nose,in))
                +side*std::copysign(.5f*s.width*smooth(.1f,.5f,std::abs(dot(side,in))),-dot(side,in));
    const float slide=len(velocity+inward*closing);
    v.impact=std::max(v.impact,smooth(.5f,6.f,closing));
    v.crashDelta=std::max(v.crashDelta,closing);
    v.scrapeSpeed=std::max(v.scrapeSpeed,std::min(42.f,slide)*smooth(1.f,6.f,closing));
    if (v.crashAge>.6f || closing>v.crashSpeed) {
        v.contactPoint={dot(nose,arm),dot(side,arm)};
        v.contactNormal={dot(nose,in),dot(side,in)};
        v.crashAge=0;
        v.crashSpeed=closing;
        v.crashSlide=slide;
    }
    v.clean=0;
    v.strike(arm,in,closing,closing,slide,.7f*lerp(s.length,s.width,std::abs(dot(nose,in))));
    if (!v.freeMotion() || v.tumbling || closing<=11) return;
    // It turns over the end that struck.
    startTumble(v);
    v.angularMomentum+=applyInertia(b,radiiSquared(s),cross(V3{arm,0}-b.z*(.5f*s.height),inward)*std::min(2.f,.05f*closing));
}

// Give a wheels-first landing priority over a bumper already straddling the same curved surface.
static bool landTrack(Vehicle& v,const ParkTrack& track,int i,V3 floor,V3 last,V3 local) {
    if (!v.freeMotion() || v.tumbling) return false;
    const Spec& car=spec(v.model);
    const float half=.5f*car.wheelbase;
    const float reach=std::max(1.6f,half+len(local-last)+.1f);
    float s=-1,side=0;
    if (!track.find(local,s,side,reach)) return false;
    const Frame on=track.at(s,side);
    // find clamps to the end station. Once past the lip, stay in flight.
    const float along=s+dot(local-on.origin,on.x),gap=dot(local-on.origin,on.z);
    if (along<0 || along>track.length() || dot(v.body().z,on.z)<.5f || gap>half) return false;
    // A wheel can start exactly on the surface when it unloads. Only catch it if the gap closes.
    float prior=s,across=side;
    const Frame before=track.find(last,prior,across,reach) ? track.at(prior,across) : on;
    const float was=dot(last-before.origin,before.z);
    if (was<-.002f || gap>=was) return false;
    if (gap>0) {
        // Leave a landing within one step to the midpoint. On a steep approach the leading axle can
        // reach the riding face while the midpoint is still well above it.
        if (gap<=was-gap) return false;
        const Frame body=v.body();
        Frame past=body;
        turnBody(past,-spinOf(v)*FixedDt);
        const bool forward=dot(body.x,v.velocity+Up*v.heaveRate)>0;
        const V3 axle{forward ? half : -half,0,forward ? car.frontRadius : car.rearRadius};
        const auto clearance=[&](V3 p,float missing) {
            float station=s,y=side;
            if (!track.find(p,station,y,reach)) return missing;
            const Frame section=track.at(station,y);
            const float x=station+dot(p-section.origin,section.x);
            return x<0 || x>track.length() ? missing : dot(p-section.origin,section.z);
        };
        if (clearance(local+body.vector(axle),1)>0 || clearance(last+past.vector(axle),-1)<=0) return false;
    }
    // While the midpoint is still clear, the leading axle sets the slope used on the next riding step.
    settle(v,i,s,side,on,floor,gap>0 ? &track : nullptr);
    v.trackGap=std::max(gap,0.f);
    v.p+=on.z*v.trackGap;
    return true;
}

// A thin track can pass right through the car in one physics step. Sweep each extremity from the side
// it came from, including the part of the Wave that hangs over its floor and the backs of the banks.
static bool hitTrack(Vehicle& v,const ParkTrack& track,V3 last,V3 local) {
    const Spec& s=spec(v.model);
    const float travel=len(local-last);
    if (!track.near(local,.5f*s.length+s.height+travel+track.thickness)) return false;
    Frame body=v.body();
    body.origin=local;
    Frame before=body;
    before.origin=last;
    if (!v.freeMotion()) before.origin.z+=v.heave;
    turnBody(before,-spinOf(v)*FixedDt);
    float first=1,depth=0;
    V3 normal{};
    const V3 middle{0,0,.5f*s.height};
    const auto sweep=[&](V3 point,bool center=false) {
        const float radius=center ? .25f*std::min(s.height,s.width) : 0;
        const V3 from=before.point(point),to=body.point(point);
        const float reach=track.thickness+len(to-from)+radius+.1f;
        float at=-1,side=0;
        // A point that crossed the underside can already be beyond the edge.
        if (!track.find(to,at,side,reach) && !track.find(from,at,side,reach)) return;
        const Frame on=track.at(at,side);
        // At a flare the surface slopes lengthwise, but the mesh thickness still runs along on.z.
        const V3 along=track.at(at+.1f,side).origin-track.at(at-.1f,side).origin;
        const V3 up=unit(cross(along,on.y),on.z),edge=unit(cross(on.z,along),on.y);
        // Clip the sweep to the ribbon. An end or a high edge can take the blow even on a level flight.
        float enter=-1,leave=1,over=0;
        bool rideable=false;
        V3 n{};
        const auto clip=[&](V3 out,float limit,bool ridingFace=false) {
            const float a=dot(from-on.origin,out)-limit,b=dot(to-on.origin,out)-limit;
            if (a>0 && b>=0) return false;
            if (b>0) leave=std::min(leave,a/(a-b));
            else if (a>=-radius-.04f && b<a) {
                const float t=std::max(0.f,a/(a-b));
                if (t>enter) {enter=t; n=out; over=-b; rideable=ridingFace;}
            }
            return enter<leave && enter<first;
        };
        const bool low=on.origin.z<=.4f;
        if (!clip(up,radius,true) || !clip(-up,track.thickness*dot(up,on.z)+radius) ||
            !clip(-on.x,at,low) || !clip(on.x,track.length()-at,low)) return;
        // A closed pipe has no side edges at the seam.
        if (track.curlAt(at)*track.half<Pi/1.01f &&
            (!clip(-edge,(track.half+side)*dot(edge,on.y),low) || !clip(edge,(track.half-side)*dot(edge,on.y),low))) return;
        if (enter<0) return;
        // A bumper already poking through a curved face cannot pull the car out the other side.
        if (!center && dot(before.point(middle)-from,n)<-.04f) return;
        // Leave the riding face and its ground-level entrances to the wheels.
        if (rideable && !center && !v.tumbling && (dot(body.z,on.z)>=.5f || (!v.freeMotion() && !track.walls && on.z.z>0))) return;
        if (!v.freeMotion() && len(n.xy())<.05f) return;
        first=enter;
        depth=over;
        normal=n;
    };
    // A twisting ribbon can pass between the corners of a tumbling car. Keep its core on the side it came from.
    if (v.freeMotion() || track.walls) sweep(middle,true);
    if (first>=1) bodyPoints(s,sweep);
    if (first>=1) return false;
    // With wheels on the floor a sloping underside stops the car horizontally. In the air keep all three axes.
    if (!v.freeMotion()) {
        const float across=len(normal.xy());
        depth=std::min(travel+.05f,depth/across);
        normal={normal.xy()/across,0};
    }
    const V3 push=normal*(depth+.003f);
    v.p+=V3{push.xy(),0};
    v.heave+=push.z;
    const float closing=-dot(v.velocity+Up*v.heaveRate,normal);
    if (closing>0) {
        const V3 impulse=normal*(1.12f*closing);
        v.velocity+=V3{impulse.xy(),0};
        v.heaveRate+=impulse.z;
        slam(v,normal,closing);
    }
    return true;
}

// The nets around and over a park. They give a little, take the speed that points outward and let a car slide on
// along them and back down. Behind them nothing holds, so a car can only be on the inside or come in by the gate.
void catchNet(Vehicle& v,V3 previous) {
    if (v.overboard || v.onLoop()) return;
    if (const StuntPark* park=parkUnderBody(v.p+Up*v.heave)) bearOnPark(v,spec(v.model),*park);
    const V3 origin=v.p+Up*v.heave;
    for (const StuntPark& park:StuntParks) {
        const V3 local=origin-V3{park.center,Shelf},last=previous-V3{park.center,Shelf};
        if (std::abs(local.x)>park.half.x+60 || std::abs(local.y)>park.half.y+60) continue;
        const auto stays=[&](V3 now) {
            // Into the side of a block or the wall of a pipe where nothing else stopped it. It stays on this side.
            if (!meetsWall(park,last.xy(),now,last.z)) return false;
            v.p.x=previous.x;
            v.p.y=previous.y;
            const V2 pace=v.velocity.xy();
            v.velocity={v.velocity.xy()*-.2f,v.velocity.z};
            if (v.freeMotion()) {
                v.p.z=Shelf+park.rise(last.xy(),nullptr,local.z);
                v.heave=origin.z-v.p.z;
            }
            if (len2(pace)>1) slam(v,V3{-unit(pace),0},len(pace));
            return true;
        };
        const auto& tracks=parkLayout(park).tracks;
        for (int i=0;i<int(tracks.size());++i) {
            const ParkTrack& track=tracks[i];
            if (landTrack(v,track,i,{park.center,Shelf},last,local)) return;
            if (hitTrack(v,track,last,local)) return;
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
            const float away=-dot(velocity,in);
            if (away>0) velocity+=in*(1.1f*away);
            v.velocity={velocity.xy(),v.velocity.z};
            v.heaveRate=velocity.z-v.velocity.z;
            if (dot(v.body().z,in)<.5f) slam(v,in,away); // On its wheels it only comes down.
            return;
        }
        V3 back;
        const bool street=park.avenueHalf>0 && std::abs(last.x)<park.avenueHalf && last.z<StuntPark::Deck-1.6f;
        const bool passed=last.x>park.half.x && std::abs(last.y+park.center.y-park.entrance.y)<StuntPark::EntranceHalfWidth;
        if (street || passed || (!park.gate(last) && park.net(last,back)<-1.5f)) continue; // It never was inside.
        const Spec& s=spec(v.model);
        float in=park.net(local,back);
        const float gap=local.y+park.center.y-park.entrance.y,depth=park.half.x-local.x;
        const bool cheek=depth>0 && depth<park.foot && local.z<StuntPark::GateHeight && (park.gate(last) || park.gate(local)) &&
            local.z<park.foot-std::sqrt(park.foot*park.foot-(park.foot-depth)*(park.foot-depth));
        if (cheek) { // Beside the way out the bend ends in an upright side.
            in=StuntPark::EntranceHalfWidth-std::abs(gap);
            back={0,gap>0 ? -1.f : 1.f,0};
        } else if (!v.freeMotion()) { // The bend carries wheels that are down.
            if (in>-1) continue;
        } else if (!park.gate(local) && local.z<StuntPark::NetWall && park.edge(local.xy())>park.foot*(1-std::sin(RimAngle))) continue; // The solid foot is ground.
        if (!cheek && park.gate(local) && v.freeMotion() && v.heave>.8f) { // The way out is for wheels on the ground.
            in=park.half.x-local.x;
            back={-1,0,0};
        }
        const Frame body=v.body();
        const float room=.5f*(s.length*std::abs(dot(body.x,back))+s.width*std::abs(dot(body.y,back)))+(back.z<-.1f ? s.height*-back.z : 0.f);
        if (const float closing=-dot(v.velocity+Up*v.heaveRate,back); v.freeMotion() && !v.tumbling && !v.rider.off() && !cheek && !park.gate(local) &&
            dot(body.z,back)>(s.bike ? .35f : .5f)) { // Wheels first it lands on a wall and on the roof.
            if (in<.5f*(s.wheelbase*std::abs(dot(body.x,back))+s.track*std::abs(dot(body.y,back)))+.08f && closing>.3f) {
                settle(v,Vehicle::Cage,0,0,park.shell(local,body.x),{park.center,Shelf});
                return;
            }
            continue;
        }
        if (in>=room) continue;
        // A car that turns its nose into the wall is eased off it.
        const V3 push=back*std::min(room-in,std::max(.06f,1.2f*FixedDt*len(v.velocity+Up*v.heaveRate))+std::max(0.f,-in));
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
            if (dot(v.body().z,back)<.5f) slam(v,back,out);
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

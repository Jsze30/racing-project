#include "NSGame.h"

namespace night {
namespace {

// Keep the grid on the approach to the line. Only circuits repeat.
float station(const Course& course,float distance) {
    if (course.circuit && distance>=course.length()) return std::fmod(distance,course.length());
    return distance;
}

Hit axisAt(const City& city,const Course& course,float distance) {
    const float s=station(course,distance);
    if (s<=course.length()) return course.at(s);

    // Beyond a sprint stripe keep rolling on the last stretch of road.
    Hit axis=course.at(course.length());
    const float extra=s-course.length();
    const Hit end=city.sample(axis.p,axis.road);
    if (end.valid()) {
        const Road& road=city.roads[end.road];
        const float sign=dot(end.tangent,axis.tangent)<0 ? -1.f : 1.f;
        const float along=end.s+sign*extra;
        const float here=clamp(along,0.f,road.length());
        axis.p+=road.at(here)-road.at(end.s);
        axis.tangent=road.tangent(here)*sign;
        axis.p+=axis.tangent*std::abs(along-here);
    } else axis.p+=axis.tangent*extra;
    return axis;
}

float room(const Hit& axis,const Spec& s) {
    return std::max(0.f,axis.halfWidth-.5f*s.width-.32f);
}

float driveAcceleration(const Spec& s,float speed,float pace) {
    // Approximate available wheel power from the catalog torque curve.
    float power=0;
    for (std::size_t i=1;i<s.torque.size();++i)
        power=std::max(power,s.torque[i]*float(i)*.25f*s.redline*(Tau/60.f));
    const float thrust=.9f*power/std::max(10.f,speed);
    const float drag=.61f*s.drag*speed*speed;
    const float launch=s.mu*Gravity*(s.bike ? .74f : .68f);
    return std::max(.3f,std::min(launch,(thrust-drag)/s.mass))*pace;
}

// Predict the usable lane and following speed before moving anyone. A car
// already alongside owns its strip of road until both bumpers have cleared.
void plan(const Game& game,const Course& course,const Race::Rival& rival,const Hit& playerAxis,
          float dt,float& speed,float& offset) {
    const Spec& s=spec(rival.car.model);
    const float distance=rival.progress.distance;
    const Hit axis=axisAt(*game.city,course,distance);
    const float v=rival.speed;
    const float pace=rival.pace*std::sqrt(s.mu/1.3f);
    const bool finished=rival.progress.finish>0;
    const float here=std::min(station(course,distance),course.length());
    const float cruise=std::min(.985f*s.maxSpeed,course.targetSpeed(here)*pace);
    float target=finished ? std::min(cruise,18.f) : cruise;
    float brake=std::max(14.f,16.f*pace*pace);
    if (finished && !course.circuit) {
        // All sprint finishes have at least 270 m remaining on the final road.
        // Leave the center clear and stop short of the next intersection.
        const float remaining=course.length()+245.f-distance;
        target=0;
        brake=std::max(2.f,v*v/(2.f*std::max(.25f,remaining)));
    } else if (finished && v>18.f && v<=cruise) brake=4.f;

    const float ahead=std::max(12.f,v*1.15f);
    const auto preview=[&](float reach) {
        const float at=std::min(station(course,distance+reach),course.length());
        return course.at(at);
    };
    const Hit mid=preview(.5f*ahead),far=preview(ahead);
    // Keep parallel lines through the square junctions. On the inside arc
    // the same distance along the course buys less room between bumpers.
    const float bend=smooth(.12f,.52f,std::max(std::abs(cross(axis.tangent.xy(),mid.tangent.xy())),
                                               std::abs(cross(mid.tangent.xy(),far.tangent.xy()))));
    const float limit=std::min({lerp(3.2f,1.45f,bend),room(axis,s),room(mid,s),room(far,s)});
    const float home=std::copysign(std::min(limit,finished ? 2.7f : 1.4f),rival.offset);
    float left=-limit,rightEdge=limit;
    float passGap=1e6f,passLeft=home,passRight=home;
    float clearance=1e6f;
    const auto consider=[&](float gap,float lateral,float otherSpeed,float length,float width) {
        if (course.circuit) gap=std::remainder(gap,course.length());
        const float reach=.5f*(s.length+length)+.65f+.25f*s.length*bend;
        const float space=.5f*(s.width+width)+(s.bike ? .64f : .38f);
        const float dv=v-otherSpeed;
        const float margin=gap-reach;
        const float separation=std::abs(lateral-rival.offset);
        // Reserve space beside us and check the mirrors before pulling out.
        if (gap>=-reach-1.5f-std::max(0.f,-dv)*1.2f &&
            margin<1.5f+.75f*std::max(0.f,dv) && separation>.75f*space) {
            if (lateral>rival.offset) rightEdge=std::min(rightEdge,lateral-space);
            else left=std::max(left,lateral+space);
        }
        const float lead=std::max(0.f,otherSpeed);
        const float stopping=std::max(0.f,v*v-lead*lead)/26.f;
        if (gap<=0 || margin>std::max(12.f,.4f*v+std::max(stopping,2.f*dv))) return;
        if (separation<space-.08f) {
            const float free=std::max(0.f,margin);
            const float safe=std::sqrt(lead*lead+2.f*13.f*free);
            target=std::min({target,safe,std::max(0.f,lead+1.8f*(free-.16f*v))});
            if (v>safe) brake=std::max(brake,15.f);
            clearance=std::min(clearance,free+lead*dt);
        }
        if (finished || margin>=passGap || separation>=space+.22f) return;
        if (bend>.3f && lead>2.f && separation<.4f*space) return;
        if (dv<.35f && (margin>.32f*v+3.f || cruise<otherSpeed-.5f)) return;
        passGap=margin;
        passLeft=lateral-space-.18f;
        passRight=lateral+space+.18f;
    };
    for (const auto& other:game.race.rivals) {
        if (&other==&rival) continue;
        const Spec& shape=spec(other.car.model);
        consider(other.progress.distance-distance,other.offset,other.speed,shape.length,shape.width);
    }
    const Vehicle& player=game.player;
    const V3 delta=player.p-playerAxis.p;
    const V2 forward=unit(playerAxis.tangent.xy());
    if (std::abs(delta.z)<2.5f && std::abs(dot(forward,delta.xy()))<12.f) {
        const Spec& shape=spec(player.model);
        const V2 facing=dir(player.yaw);
        const float sideways=std::abs(cross(forward,facing));
        const float along=std::abs(dot(forward,facing));
        consider(game.race.player.distance-distance+dot(forward,delta.xy()),cross(forward,delta.xy()),
                 dot(forward,player.velocity.xy()),along*shape.length+sideways*shape.width,
                 along*shape.width+sideways*shape.length);
    }

    float goal=home;
    const bool canLeft=passLeft>=left && passLeft<=rightEdge;
    const bool canRight=passRight<=rightEdge && passRight>=left;
    if (canLeft && (!canRight || std::abs(passLeft-rival.offset)<std::abs(passRight-rival.offset)))
        goal=std::min(home,passLeft);
    else if (canRight) goal=std::max(home,passRight);
    if (left<=rightEdge) goal=clamp(goal,left,rightEdge);
    else goal=clamp(rival.offset,-limit,limit);

    const float accel=driveAcceleration(s,v,rival.pace)-Gravity*axis.tangent.z;
    speed=approach(v,target,dt*(target<v ? brake : std::max(.25f,accel)));
    speed=std::min(speed,clearance/dt);
    const float lateralSpeed=dot(rival.car.velocity.xy(),right(unit(axis.tangent.xy())));
    const float sideways=std::min(3.6f,.32f*speed);
    const float desired=clamp(3.2f*(goal-rival.offset),-sideways,sideways);
    const float rate=approach(lateralSpeed,desired,6.5f*dt);
    // A closing gap can cancel a lane change. Limit that step without
    // snapping sideways if another driver has already entered our lane.
    const float next=rival.offset+clamp(rate,-sideways,sideways)*dt;
    offset=clamp(next,std::min(left,rival.offset),std::max(rightEdge,rival.offset));
}

void move(const City& city,const Course& course,Race::Rival& rival,float speed,float offset,float dt) {
    Vehicle& car=rival.car;
    const Spec& s=spec(car.model);
    const float acceleration=(speed-rival.speed)/dt;
    rival.speed=speed;
    rival.progress.distance+=speed*dt;
    const Hit axis=axisAt(city,course,rival.progress.distance);
    const V2 forward=unit(axis.tangent.xy());
    const float edge=room(axis,s);
    const float lane=clamp(offset,-edge,edge);
    const float lateral=clamp((lane-rival.offset)/dt,-3.6f,3.6f);
    rival.offset=lane;
    car.p=axis.p+V3{right(forward)*lane,-std::tan(axis.bank)*lane};
    // Sample the actual pavement under the axle, including road crown and
    // reversed travel. The course still owns the heading through junctions.
    const Hit road=city.sample(car.p,axis.road);
    V2 grade=forward*(axis.tangent.z/std::max(.1f,len(axis.tangent.xy())))-right(forward)*std::tan(axis.bank);
    if (road.valid() && std::abs(road.groundZ-car.p.z)<.8f) {
        car.p.z=road.groundZ;
        const V2 along=unit(road.tangent.xy());
        grade=along*(road.tangent.z/std::max(.1f,len(road.tangent.xy())))-right(along)*std::tan(road.bank);
    }
    car.road=axis.road;
    const float yaw=heading(forward)+std::atan2(lateral,std::max(1.f,speed));
    const float turn=clamp(wrapAngle(yaw-car.yaw)/dt,-2.5f,2.5f);
    car.yaw=wrapAngle(car.yaw+turn*dt);
    car.yawRate=damp(car.yawRate,turn,15.f,dt);
    const V2 velocity=axis.tangent.xy()*speed+right(forward)*lateral;
    car.velocity={velocity,dot(velocity,grade)};
    car.ax=damp(car.ax,clamp(acceleration,-20.f,12.f),11.f,dt);
    car.ay=damp(car.ay,clamp(car.yawRate*speed,-19.f,19.f),12.f,dt);
    car.parking=false;
    car.braking=car.ax<(car.braking ? -.45f : -1.25f) || speed<.15f;
    car.brakeDemand=sat(-car.ax/14.f);
    car.accelDemand=sat(car.ax/8.f);

    const V2 facing=dir(car.yaw);
    const float bank=std::atan(-cross(facing,grade));
    const float slope=std::atan(dot(facing,grade));
    const float roll=s.bike ? clamp(std::atan(car.ay/Gravity),-.86f,.86f) : bank-.003f*car.ay;
    car.rollRate=(damp(car.roll,roll,s.bike ? 9.f : 15.f,dt)-car.roll)/dt;
    car.pitchRate=(damp(car.pitch,slope+.0016f*car.ax,18.f,dt)-car.pitch)/dt;
    car.roll+=dt*car.rollRate;
    car.pitch+=dt*car.pitchRate;
    car.steerAngle=clamp(std::atan2(s.wheelbase*car.yawRate,std::max(2.f,speed)),-.55f,.55f);
    car.columnAngle=car.steerAngle;
    const float wheelSpeed=len(car.velocity);
    const float camber=car.roll-bank;
    for (int i=0;i<4;i+=s.bike ? 2 : 1) {
        Wheel& wheel=car.wheels[i];
        const bool front=i<2;
        const float x=(front ? .5f : -.5f)*s.wheelbase;
        const float y=(i%2 ? .5f : -.5f)*s.track;
        wheel.steer=front ? car.steerAngle : 0.f;
        wheel.omega=(wheelSpeed-y*car.yawRate)/(front ? s.frontRadius : s.rearRadius);
        wheel.spin=wrapAngle(wheel.spin+wheel.omega*dt);
        const float lift=s.bike ? s.bikeSection(front)*(1.f-std::cos(camber)) : y*std::sin(camber);
        wheel.travel=clamp(lift-x*std::sin(car.pitch-slope),-.08f,.085f);
    }
}

} // namespace

void advanceRivals(Game& game,float dt) {
    Race& race=game.race;
    if (!race.active || race.elapsed<0 || dt<=0 || !game.city ||
        race.course<0 || race.course>=int(game.city->courses.size())) return;
    const Course& course=game.city->courses[race.course];
    if (course.length()<=0) return;
    const Hit playerAxis=course.at(station(course,race.player.distance));
    std::array<float,Race::Field-1> speeds{},offsets{};
    for (std::size_t i=0;i<race.rivals.size();++i) {
        const auto& rival=race.rivals[i];
        if (race.elapsed>=rival.reaction)
            plan(game,course,rival,playerAxis,dt,speeds[i],offsets[i]);
    }
    for (std::size_t i=0;i<race.rivals.size();++i) {
        auto& rival=race.rivals[i];
        if (race.elapsed>=rival.reaction)
            move(*game.city,course,rival,speeds[i],offsets[i],dt);
    }
}

} // namespace night

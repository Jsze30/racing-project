#include "NSGame.h"

namespace night {
namespace {

// Choose an exit beyond braking distance, looking through short city blocks.
// A closing player makes a break across their projected path a poor choice.
V3 escapeGoal(const City& city,Hit here,V2 forward,const Vehicle& player,float skill,float elapsed) {
    const Road& start=city.roads[here.road];
    bool along=start.oneWay || dot(here.tangent.xy(),forward)>=0;
    int id=here.road;
    float distance=along ? start.length()-here.s : here.s;
    V3 goal=start.at(along ? start.length() : 0);
    const V3 threat=player.p+player.velocity*lerp(.4f,2.f,skill);
    for (int leg=0;leg<6 && distance<550.f;++leg) {
        const Road& in=city.roads[id];
        const int node=along ? in.b : in.a;
        const V2 approachDir=-in.outwardAxis(node);
        int choice=-1;
        float best=-1e9f;
        for (int arm:city.nodes[node].roads) {
            const Road& road=city.roads[arm];
            if (arm==id || city.apron(road) || (road.oneWay && road.a!=node)) continue;
            const float straight=dot(approachDir,road.outwardAxis(node));
            if (straight<-.85f || ((road.kind==Street::Express || in.kind==Street::Express) && straight<=0)) continue;
            const float run=std::min(180.f,road.length());
            const V3 exit=road.at(road.a==node ? run : road.length()-run);
            const float gain=(len(exit-threat)-len(goal-threat))/run;
            Rng variation{mixBits(unsigned(arm)+4096u*unsigned(elapsed/5.f))};
            const float score=gain+straight*.25f+road.limit*.018f+variation.range(-.48f,.48f);
            if (score>best) { best=score; choice=arm; }
        }
        if (choice<0) break;
        id=choice;
        const Road& out=city.roads[id];
        along=out.a==node;
        distance+=out.length();
        goal=out.at(along ? out.length() : 0);
    }
    return goal;
}

// Project onto the current leg in 3D, so a crossing on another deck cannot
// steal the route. Only walk forward from the last segment we reached.
V3 chaseStation(const std::vector<V3>& line,int& cursor,V3 p) {
    V3 best=line[cursor];
    const int end=std::min(int(line.size())-1,cursor+6);
    for (int i=cursor;i<end;++i) {
        const V3 span=line[i+1]-line[i];
        const float t=sat(dot(p-line[i],span)/std::max(.00001f,len2(span)));
        const V3 point=line[i]+span*t;
        if (len2(point-p)>len2(best-p)) break;
        best=point;
        cursor=i;
    }
    return best;
}

void driveChase(Race& race,const City& city,const Vehicle& player,float wet,float dt) {
    auto& rival=race.rivals[0];
    Vehicle& car=rival.car;
    const Spec& s=spec(car.model);
    const float skill=float(race.skill)/float(Race::levels.size()-1);
    const bool hunting=race.mode==Race::Mode::Escape;
    const float speed=std::max(0.f,car.speed());
    const V2 forward=dir(car.yaw);
    const V3 gap=player.p-car.p;
    const float range=len(gap);
    const Hit here=city.sample(car.p,car.road);
    if (!here.valid()) return;
    const Road& road=city.roads[here.road];
    auto& route=race.pursuit;
    auto& line=route.line;
    int& cursor=rival.progress.next;
    race.reroute-=dt;
    if (race.reroute<=0 && race.stalled>=0) {
        const float cooldown=hunting ? lerp(.94f,.36f,skill)+smooth(180,800,range) : 1.6f;
        race.reroute=cooldown;
        const Hit start=routeMatch(city,car.p,forward,here);
        V3 goal=player.p;
        if (hunting) {
            const Hit target=city.sample(player.p,player.road);
            if (target.valid() && target.distance<target.halfWidth+1) {
                const Road& path=city.roads[target.road];
                const float lead=dot(player.velocity,target.tangent)*std::min(range/35.f,lerp(.45f,1.65f,skill));
                goal=path.at(clamp(target.s+lead,0.f,path.length()));
            }
        } else goal=escapeGoal(city,start,forward,player,skill,race.elapsed);
        // Stay committed through the mouth of a turn. The new street can
        // be closer to the axle before the steering has unwound.
        const bool fork=(road.kind==Street::Ramp || road.kind==Street::Express) &&
                        std::min(here.s,road.length()-here.s)<Road::forkReach;
        const bool committed=(fork || std::abs(car.yawRate)>.32f) &&
                             !line.empty() && len2(line.back()-car.p)>120.f*120.f;
        const bool drifted=!line.empty() && len2(line[cursor]-car.p)>18.f*18.f;
        if (line.empty() || drifted || (!committed && len2(goal-line.back())>25.f)) {
            // routeTo budgets for ordinary traffic braking at 5 m/s².
            // Allow a racing approach but exclude an immediate U-turn.
            Route plan=routeTo(city,start.p,car.yaw,goal,std::max(3.1f,.6f*speed));
            if (!plan.line.empty()) {
                route=std::move(plan);
                cursor=0;
            }
        }
    }

    const float grip=lerp(1.f,.83f,wet);
    const float corner=grip*lerp(4.2f,s.bike ? 7.2f : 10.6f,skill);
    const float braking=grip*lerp(5.f,s.bike ? 8.f : 11.f,skill);
    const float look=3.f+(s.bike ? .85f : .54f)*speed;
    const float preview=look+speed*speed/(2*braking)+16.f;
    const float cruise=std::min(s.maxSpeed,lerp(24.f,68.f,skill));
    float limit=cruise*cruise;
    const bool along=road.oneWay || dot(here.tangent.xy(),forward)>=0;
    V3 aim=road.at(clamp(here.s+(along ? look : -look),0.f,road.length()));
    float distance=0;
    if (!line.empty()) {
        aim=chaseStation(line,cursor,car.p);
        V3 last=aim;
        for (int i=cursor+1;i<int(line.size()) && distance<preview;++i) {
            const V3 span=line[i]-last;
            const float step=len(span);
            if (distance<look && step>.001f) aim=last+span*sat((look-distance)/step);
            distance+=step;
            last=line[i];
            if (i+1>=int(line.size())) break;
            // Preview the full incoming span even as the axle reaches the
            // vertex. Braking starts before the driver has to turn the wheel.
            const V2 a=(line[i]-line[i-1]).xy(),b=(line[i+1]-line[i]).xy();
            const float bend=len(unit(a)-unit(b));
            if (bend<.001f) continue;
            const float radius=std::max(7.f,.5f*(len(a)+len(b))/bend);
            const float run=std::max(0.f,distance-4.f-.18f*speed);
            limit=std::min(limit,corner*radius+2*braking*run);
        }
    }

    // Brake for the actual closing speed before the last bend. A parked
    // player at the far end of a straight can be several lanes across.
    if (hunting && !line.empty() && distance<preview && len2(line.back()-player.p)<100.f*100.f) {
        const float pace=std::max(0.f,dot(player.velocity.xy(),forward));
        limit=std::min(limit,pace*pace+81.f+2*braking*distance);
    }
    const bool nearby=range<48 && std::abs(gap.z)<2.f+.09f*range;
    const bool same=nearby && here.road==player.road;
    const bool close=hunting && nearby && (same || distance<range+5.f || range<10.f);
    const bool behind=close && dot(gap.xy(),forward)<-.45f*range;
    if (close) {
        const float lead=std::min(.55f,range/std::max(10.f,speed))*lerp(.45f,.95f,skill);
        const V3 intercept=player.p+player.velocity*lead;
        aim=behind ? player.p : lerp(aim,intercept,smooth(45.f,8.f,range));
    } else if (!hunting) {
        float dodge=0;
        if (same && dot(forward,gap.xy())<0) {
            const float side=cross(forward,gap.xy())>0 ? -1.f : 1.f;
            const float room=std::min(2.6f,road.halfWidth-s.width*.5f-.65f);
            dodge=side*room*smooth(48,8,range)*skill;
        }
        rival.offset=approach(rival.offset,dodge,dt*2.8f);
        aim+=V3{right(forward)*rival.offset,0};
    }

    // A blocked nose needs room to turn. Back out under power, then ask
    // the graph for a fresh approach once the car can pull away again.
    if (race.stalled<0) {
        race.stalled=std::min(0.f,race.stalled+dt);
        if (race.stalled==0) { route={}; cursor=0; race.reroute=0; }
    } else if (!behind && std::abs(car.speed())<.6f) {
        race.stalled+=dt;
        if (race.stalled>1.3f) race.stalled=s.bike ? -2.5f : -1.15f;
    } else race.stalled=0;
    const bool reverse=behind || race.stalled<0;
    if (reverse!=(car.gear<0) && std::abs(car.speed())<.3f) {
        car.gear=reverse ? -1 : 1;
        car.shiftTime=0;
    }
    // Rear-axle pursuit. At speed the steering input requests lateral
    // acceleration, while at walking pace it sets the front wheel angle.
    const V2 delta=(aim-car.p).xy();
    const V2 axle=delta+forward*(.5f*s.wheelbase);
    const float curvature=2*cross(forward,axle)/std::max(1.f,len2(axle));
    float steer=s.bike ? curvature*lerp(s.wheelbase/.52f,speed*speed/7.f,smooth(3,7,speed))
                       : lerp(std::atan(s.wheelbase*curvature)/.63f,
                              curvature*speed*speed/(1.6f*Gravity*s.mu),smooth(5,14,speed));
    if (dot(unit(delta),forward)<.55f) {
        limit=std::min(limit,25.f);
        steer=std::copysign(1.f,cross(forward,delta));
    }
    if (reverse) steer=behind ? 2*s.wheelbase*cross(forward,delta)/std::max(1.f,len2(delta)) : -steer;
    const float error=reverse ? 4.f+car.speed() : std::sqrt(limit)-speed;
    Controls input{};
    input.steer=clamp(steer,-1.f,1.f);
    if (reverse!=(car.gear<0)) input.brake=1;
    else {
        input.throttle=std::min(lerp(.54f,1.f,skill),sat(.28f*error));
        input.brake=sat(-.38f*error);
    }
    const V3 from=car.p;
    integrateVehicle(car,input,city,dt,wet);
    constrainVehicle(car,city,from,dt);
    rival.speed=len(car.velocity.xy());
    rival.progress.distance+=len(car.p-from);
}

} // namespace

void Game::advanceChase(float dt) {
    if (!city || !race.active || !race.tag() || race.ending() || dt<=0 || race.elapsed<race.rivals[0].reaction) return;
    driveChase(race,*city,player,weather.wet,dt);
}

} // namespace night

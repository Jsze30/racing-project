#include "NSGame.h"
#include "NSMesh.h"
#include "NSSpeedway.h"
#include <map>
#include <set>

namespace night {
bool onAsphalt(const City& city,V3 p,const Hit& street); // In NSQueries.cpp.
namespace {

Spawn gridPoint(const City& city,const Course& course,float station,float offset) {
    const Hit axis=course.at(station);
    V3 p=axis.p+V3{right(unit(axis.tangent.xy()))*offset,-std::tan(axis.bank)*offset};
    const Hit surface=city.sample(p,axis.road);
    if ((!course.jump || station>=course.jumpEnd) && surface.valid() && std::abs(surface.groundZ-p.z)<2.f) p.z=surface.groundZ;
    return {p,heading(axis.tangent.xy()),axis.road};
}

// Just ahead of a car's nose, on the road's centre.
Spawn startLine(const City& city,Model model,const Spawn& box) {
    const Road& road=city.roads[box.road];
    const float nose=spec(model).nose+.8f;
    const Hit here=city.sample(box.p,box.road);
    const float travel=dot(here.tangent.xy(),dir(box.yaw))<0 ? -1.f : 1.f;
    const float at=clamp(here.s+travel*nose,0,road.length());
    return {road.at(at),heading(road.tangent(at).xy()*travel),box.road};
}

// How long the race takes at each pace, both as logarithms, where they are close to a straight line.
// Every answer helps to find the next, as each one takes a drive over the whole course.
struct Paces {
    std::function<float(float)> run;
    std::map<float,float> known{};
    float seconds(float pace) {
        const auto [at,fresh]=known.try_emplace(std::log(pace),0.f);
        if (fresh) at->second=std::log(run(pace));
        return std::exp(at->second);
    }
    float of(float wanted) {
        const float aim=std::log(wanted);
        // Not by the seconds: rounding could leave nobody on one side of the time.
        for (float end:{Race::Perfect,.1f}) seconds(end);
        if (std::prev(known.end())->second>=aim) return Race::Perfect;
        if (known.begin()->second<=aim) return .1f;
        for (int n=0;;++n) {
            const auto quick=std::ranges::find_if(known,[&](const auto& e) {return e.second<=aim;}),slow=std::prev(quick);
            const float pace=lerp(slow->first,quick->first,(slow->second-aim)/(slow->second-quick->second));
            if (n==4 || std::min(slow->second-aim,aim-quick->second)<2e-4f) return std::exp(pace);
            seconds(std::exp(pace));
        }
    }
};

// A stopped rival may be wedged between traffic and a rail. Rejoin on the
// same deck, leaving space for vehicles that will arrive during the launch.
bool clearForRival(const Game& game,const Race::Rival& rival,const Spawn& spawn) {
    const Spec& s=spec(rival.car.model);
    const V2 forward=dir(spawn.yaw);
    const auto clear=[&](V3 p,V3 v,float yaw,float halfLength,float halfWidth) {
        const V3 gap=p-spawn.p;
        if (std::abs(gap.z)>3.f || len2(gap)>130.f*130.f) return true;
        const V2 headingAxis=dir(yaw);
        const float along=std::abs(dot(forward,headingAxis)),across=std::abs(cross(forward,headingAxis));
        const float x=.5f*s.length+along*halfLength+across*halfWidth+1.f;
        const float y=.5f*s.width+along*halfWidth+across*halfLength+.45f;
        const V2 at{dot(forward,gap.xy())/x,cross(forward,gap.xy())/y};
        const V2 rate{dot(forward,v.xy())/x,cross(forward,v.xy())/y};
        const float t=clamp(-dot(at,rate)/std::max(.001f,len2(rate)),0.f,.85f);
        const V2 nearest=at+rate*t;
        return std::abs(nearest.x)>1.f || std::abs(nearest.y)>1.f;
    };
    const auto clearDriver=[&](const Vehicle& v) {
        const Spec& shape=spec(v.model);
        return clear(v.p,v.velocity,v.yaw,.5f*shape.length,.5f*shape.width);
    };
    if (!clearDriver(game.player)) return false;
    for (std::size_t i=0;i<game.race.opponents();++i) {
        const auto& other=game.race.rivals[i];
        if (&other!=&rival && other.here && !clearDriver(other.car)) return false;
    }
    for (const TrafficCar& other:game.traffic.cars)
        if (!clear(other.p,other.velocity,other.yaw,other.halfLength(),other.halfWidth())) return false;
    return true;
}

// Sets a standing vehicle rolling, in the gear for this speed.
void roll(Vehicle& v,float speed) {
    const Spec& s=spec(v.model);
    const auto revs=[&] {return speed/s.rearRadius*s.finalDrive*s.ratios[v.gear-1]*60/Tau;};
    while (v.gear<int(s.ratios.size()) && s.ratios[v.gear]>0 && revs()>.8f*s.redline) ++v.gear;
    for (int i=0;i<4;++i) v.wheels[i].omega=speed/(i<2 ? s.frontRadius : s.rearRadius);
    v.velocity={dir(v.yaw)*speed,0};
}

// After the same crash a car would long be driving again. Whoever gets back on a motorcycle has the speed that it would have by now.
float regained(const Vehicle& v,float most) {return v.rider.off() ? std::min(most,len(v.velocity.xy())+9*v.rider.time) : 0.f;}

// Back from a wreck. In a race at least this much of the bottle is full, for a way back to the others that takes skill.
// It has to be worth less time than the wreck costs, or drivers with an empty one would crash on purpose.
constexpr float Refill=.3f;
void goOn(const Race& race,Vehicle& v,const Wreck& wreck,float most) {
    goOn(v,wreck,most);
    if (!race.tag()) v.nitro=std::max(v.nitro,Refill);
}

// Puts a driver back on the road with the car as new, if there is room. After a wreck it flashes, so it needs none.
bool rejoin(Game& game,Race::Rival& r,const Spawn& spawn,float most=20) {
    const Wreck wreck=r.car.wreck;
    if (!wreck.out() && !clearForRival(game,r,spawn)) return false;
    const float charge=r.car.nitro,speed=wreck.out() ? wreck.carried(most) : regained(r.car,most);
    Damage damage=r.car.damage;
    damage.repair();
    r.car=spawnVehicle(r.car.model,spawn);
    r.car.nitro=charge;
    r.car.damage=damage;
    if (wreck.out()) goOn(game.race,r.car,wreck,most);
    else {
        r.car.wreck.count=wreck.count;
        if (speed>0) roll(r.car,speed);
    }
    ++r.cuts;
    integrateVehicle(r.car,{},*game.city,FixedDt,game.weather.wet);
    r.previous=r.car;
    r.speed=speed;
    r.remainder=0;
    r.blocked=r.loose=0;
    return true;
}

} // namespace

// Puts the opponent of a Chase on the free lane around a place that costs least, never close to the player
// or right ahead of it. A cost below zero rules a lane out. What takes longer to find out is only asked of the best ones.
bool chaseLane(Game& game,Race::Rival& r,V3 middle,int reach,const std::function<float(const Spawn&)>& cost,const std::function<bool(const Spawn&)>& fits) {
    const City& city=*game.city;
    const Vehicle& player=game.player;
    const Spec& s=spec(r.car.model);
    const auto track=[&](int id) {return id>=0 && city.roads[id].kind==Street::Track;};
    // Half the size of a street car seen along a line.
    const auto extent=[](const TrafficCar& other,V2 line) {
        const V2 f=dir(other.yaw);
        return std::abs(dot(f,line))*other.halfLength()+std::abs(cross(f,line))*other.halfWidth();
    };
    const int x=cellCoord(middle.x),y=cellCoord(middle.y);
    std::set<int> roads;
    for (int j=y-reach;j<=y+reach;++j) for (int i=x-reach;i<=x+reach;++i)
        if (const auto near=city.nearby.find(cellKey(i,j)); near!=city.nearby.end()) for (const Span span:near->second) roads.insert(span.road);
    std::vector<const TrafficCar*> standing;
    for (const TrafficCar& other:game.traffic.cars) if (other.speed<3.f) standing.push_back(&other);
    std::vector<std::pair<float,Spawn>> lanes;
    for (const int id:roads) {
        const Road& road=city.roads[id];
        if (track(id)!=track(r.car.road) || city.apron(road)) continue;
        for (float at=6;at<road.length()-6;at+=6) for (const bool along:{true,false}) {
            if (road.oneWay && !along) continue;
            const Spawn lane=laneSpawn(city,id,at,along);
            const V3 there=lane.p-player.p;
            const float far=len(there);
            if (far<20.f || (far<70.f && dot(there.xy(),dir(player.yaw))>.4f*far)) continue;
            // Right behind a standing car it would be stuck again.
            const V2 way=dir(lane.yaw);
            if (std::any_of(standing.begin(),standing.end(),[&](const TrafficCar* other) {
                const V3 d=other->p-lane.p;
                const float ahead=dot(d.xy(),way);
                return ahead>0 && ahead<25.f && std::abs(cross(way,d.xy()))<.5f*s.width+extent(*other,right(way))+.5f && std::abs(d.z)<3.f;
            })) continue;
            if (const float price=cost(lane); price>=0) lanes.push_back({price,lane});
        }
    }
    std::sort(lanes.begin(),lanes.end(),[](const auto& a,const auto& b) {return a.first<b.first;});
    // Places where cars that stand still leave no room to pass, side by side across the whole street.
    std::vector<V3> walls;
    for (const TrafficCar* car:standing) {
        const Hit at=city.sample(car->p,car->road);
        const V2 along=at.tangent.xy(),side=right(along);
        bool open=false;
        for (float shift=.5f*s.width-at.halfWidth;!open && shift<=at.halfWidth-.5f*s.width;shift+=.5f)
            open=std::none_of(standing.begin(),standing.end(),[&](const TrafficCar* other) {
                const V3 d=other->p-at.p-V3{side*shift,0};
                return std::abs(dot(d.xy(),along))<.5f*s.length+extent(*other,along) && std::abs(dot(d.xy(),side))<.5f*s.width+extent(*other,side)+.2f && std::abs(d.z)<3.f;
            });
        if (!open) walls.push_back(at.p);
    }
    const auto walled=[&](const std::vector<V3>& way) {
        float run=0;
        for (std::size_t i=1;i<way.size() && run<120;++i) {
            const V3 span=way[i]-way[i-1];
            const float length=std::max(.01f,len(span));
            for (const V3& wall:walls) {
                const float at=dot(wall-way[i-1],span)/length;
                if (at>0 && at<length && run+at<120 && len2(wall-way[i-1]-span*(at/length))<16.f) return true;
            }
            run+=length;
        }
        return false;
    };
    int asked=0;
    std::set<int> unfit; // Streets, whose other lanes are no better.
    for (const auto& [price,lane]:lanes) {
        if (unfit.contains(lane.road) || walled({lane.p,lane.p+V3{dir(lane.yaw)*120.f,0}})) continue;
        if (fits && !fits(lane)) {
            unfit.insert(lane.road);
            if (unfit.size()>=8) break;
            continue;
        }
        // A hunter has to face the way it will take from there, or it starts by turning round.
        if (game.race.mode==Race::Mode::Escape && ++asked<=24) {
            const Route on=routeTo(city,lane.p,lane.yaw,player.p,4.f),back=routeTo(city,lane.p,lane.yaw+Pi,player.p,4.f);
            if (walled(on.line) || (!city.roads[lane.road].oneWay && !back.line.empty() && (on.line.empty() || on.distance>back.distance+40))) continue;
        }
        if (!rejoin(game,r,lane)) continue;
        r.offset=0;
        r.progress.next=0;
        r.pursuit={};
        r.stalled=r.reroute=0;
        return true;
    }
    return false;
}

namespace {

// Nobody drives a motorcycle that has thrown its rider off.
void slideOn(Game& game,Race::Rival& r,float dt) {
    V3 from=r.car.freeMotion() ? r.car.body().origin : r.car.p;
    if (r.car.freeMotion() || !r.car.wreck.out()) advanceFlight(r.car,*game.city,{},dt);
    else integrateVehicle(r.car,{.brake=.5f,.analog=true},*game.city,dt,game.weather.wet); // A wreck that still stands on its wheels.
    if (!r.car.freeMotion()) from.z=r.car.p.z-r.car.velocity.z*dt;
    constrainVehicle(r.car,*game.city,from,dt,&game.traffic.broken);
}

// Whatever has stopped the opponent in a Chase, it drives on within four seconds. The driver tries first.
// Then the nearest free lane takes it, without a gain for the opponent.
void recoverChaser(Game& game,Race::Rival& r,float dt) {
    Race& race=game.race;
    if (race.ending() || race.elapsed<r.reaction) return;
    // A wreck is over after the same time for everybody. Whoever is only stuck gets out of it as before.
    const bool out=wreckStep(r.car,0,r.car.wreck.shielded() && game.crowded(r.car),dt);
    if (!out && r.car.wreck.out()) r.blocked=0;
    if (!out && (r.car.wreck.out() || r.car.spilled())) return;
    const V3 player=game.player.p;
    const bool hunting=race.mode==Race::Mode::Escape,sunk=r.car.overboard;
    // On its side or on the way down from a deck, no driver can do anything any more. Only the body falls, on its springs.
    const bool lost=!sunk && (r.car.tumbling || !(std::abs(r.car.roll)<1.2f) || r.car.heave<-5.f);
    // Rocking to and fro is no headway, coming round is. Crawling only counts in part.
    if (!out && !sunk && !lost && (len2(r.car.p-r.headway.p)>8.f*8.f || std::abs(wrapAngle(r.car.yaw-r.headway.yaw))>1.f)) {
        r.headway={r.car.p,r.car.yaw,r.car.road};
        r.blocked=std::min(r.blocked,r.car.speed()>5.f ? 0.f : 1.5f);
        if (r.car.speed()>12.f) r.repeats=0;
        return;
    }
    // Whoever rolls on through a slow corner, or back toward a player close by, is not stuck.
    const V2 way=(player-r.car.p).xy();
    const float rolls=std::max(r.car.speed(),hunting && len2(way)<30.f*30.f ? dot(r.car.velocity.xy(),unit(way)) : 0.f);
    r.blocked+=dt*sat(1.2f-.4f*rolls);
    // The water has it for one second, unless the way down took too long already.
    if (!out && r.blocked<2.5f && !lost && !(sunk && r.car.waterTime>=1.f)) return;
    const V3 here=out || lost || sunk ? r.headway.p : r.car.p;
    const float gap=len(here-player);
    // A player who is about to reach a trapped runner gets the tag.
    if (!out && !hunting && !sunk && !lost && gap<25.f && dot(game.player.velocity,here-player)>gap) return;
    if ((out ? r.blocked>dt : !lost) && int(r.blocked*8)==int((r.blocked-dt)*8)) return; // Looking around costs too much to do on every step.
    const bool urgent=out || sunk || lost || r.blocked>2.9f;
    r.repeats+=chaseLane(game,r,here,urgent ? 3+int(r.blocked) : 1,[&](const Spawn& lane) {
        const V3 there=lane.p-player,way=lane.p-here;
        const float far=len(there),gain=hunting ? gap-far : far-gap;
        // Stuck again right after the last time, it has to start from somewhere else.
        if ((!urgent && gain>(hunting ? 3.f : 6.f)) || len(way)<40.f*float(r.repeats)) return -1.f;
        // Another deck counts as a long way off, and so does a lane that leads a runner to the player.
        return len(way.xy())+8*std::abs(way.z)+std::max(0.f,gain)+(!hunting && dot(dir(lane.yaw),there.xy())<0 ? 10.f : 0.f);
    });
}

void recoverRival(Game& game,Race::Rival& r,float dt) {
    Race& race=game.race;
    if (race.tag()) {recoverChaser(game,r,dt);return;}
    if (r.progress.finish>0 || race.ending() || race.elapsed<r.reaction) return;
    const bool back=wreckStep(r.car,r.progress.distance,r.car.wreck.shielded() && game.crowded(r.car),dt);
    if (r.car.wreck.out()) {
        if (!back) return;
        // By the same rule as the player, on the driver's own side of the road.
        const Course& course=game.city->courses[race.course];
        const float lap=float(r.progress.splits.size())*course.length(),at=game.backAt(r.progress,r.car.wreck.place-lap);
        const V2 road=rivalRoom(course,spec(r.car.model).bike,at);
        const float offset=clamp(r.offset,std::max(road.x,-6.f),std::min(road.y,6.f));
        rejoin(game,r,gridPoint(*game.city,course,at,offset),std::max(8.f,course.targetSpeed(at)));
        if (course.jump && r.progress.next==0) r.progress.launched=false;
        r.offset=offset;
        r.progress.distance=r.reset=lap+at;
        return;
    } else {
        // Give the driver time to steer around or reverse out first. Standing counts in full, creeping less,
        // and driving wins the time back.
        const float before=r.blocked;
        r.blocked=std::max(0.f,before+dt*std::min(1.f,1.2f-.4f*r.speed));
        if (r.blocked<3.f || r.speed>1.f || int(4*r.blocked)==int(4*before)) return; // Whoever gets going again needs no help.
        // Whoever only stands in line behind another opponent drives on as soon as the first one is away.
        const V2 forward=dir(r.car.yaw);
        if (r.blocked<5.f && std::any_of(race.rivals.begin(),race.rivals.end(),[&](const Race::Rival& other) {
            const V3 gap=other.car.p-r.car.p;
            const float ahead=dot(forward,gap.xy());
            return !other.person() && other.racing() && other.progress.finish<=0 && other.speed<2.f &&
                ahead>0 && ahead<14.f && std::abs(cross(forward,gap.xy()))<2.2f && std::abs(gap.z)<3.f;
        })) return;
    }
    const City& city=*game.city;
    const auto place=[&](const Spawn& spawn,float offset,float distance) {
        if (!rejoin(game,r,spawn)) return false;
        r.offset=offset;
        r.progress.distance=r.reset=distance;
        return true;
    };
    const Course& course=city.courses[race.course];
    const float start=float(r.progress.splits.size())*course.length();
    const float now=r.progress.distance-start;
    if (course.jump && r.progress.next==0) {
        // Never recover on a flight chord or award a landing for a fall.
        for (float at=std::min(0.f,now);at>=-50.f;at-=8.f)
            if (place(gridPoint(city,course,at,0),0,at)) {
                r.progress.launched=false;
                break;
            }
        return;
    }
    const float side=.5f*spec(r.car.model).width;
    const auto usable=[&](float at) {return rivalRoom(course,spec(r.car.model).bike,at);};
    const auto shared=[&](float at) {return !game.traffic.cars.empty() && !city.roads[course.at(at).road].oneWay;};
    const bool against=shared(now) && r.offset<0;
    // Leave room for the driver to pass the next gate under their own power,
    // even when they have to rejoin behind a blockage.
    struct Body {V3 p;V2 axis,half;};
    std::vector<Body> standing;
    const bool stuck=r.blocked>5.f;
    const int gate=std::min(r.progress.next,int(course.checkpoints.size())-1);
    float ahead=std::min(120.f,course.checkpoints[gate]-now-2.f);
    const auto meet=[&](const Vehicle& car,const Race::Progress& progress,bool person,bool stands) {
        const float lead=progress.distance-r.progress.distance;
        if (stands) standing.push_back({car.p,dir(car.yaw),{.5f*spec(car.model).length,.5f*spec(car.model).width}});
        if (lead>0 && !(stands && (stuck || (person && len2(car.p-r.car.p)<16.f*16.f)))) ahead=std::min(ahead,lead-5.f);
    };
    meet(game.player,race.player,true,len2(game.player.velocity)<4.f);
    for (const auto& other:race.rivals) if (&other!=&r && other.here) // One who was just set down drives off at once.
        meet(other.car,other.progress,other.person(),len2(other.car.velocity)<4.f && (other.remote() || other.blocked>.5f));
    for (const auto& car:game.traffic.cars)
        if (car.speed<2.f && len2(car.p-r.car.p)<150.f*150.f) standing.push_back({car.p,dir(car.yaw),{car.halfLength(),car.halfWidth()}});
    // From there the lane must be free past this place, or the crash just repeats.
    const auto opens=[&](float at,float offset) {
        for (float s=at+2;s<=std::max(at+28,now+16);s+=4) {
            const Hit axis=course.at(s);
            const V2 forward=unit(axis.tangent.xy()),road=usable(s);
            const float lane=clamp(offset,road.x,road.y);
            for (const Body& body:standing) {
                const V3 d=body.p-axis.p;
                const float along=std::abs(dot(body.axis,forward)),turned=std::abs(cross(body.axis,forward));
                if (std::abs(d.z)<3.f && std::abs(dot(forward,d.xy()))<along*body.half.x+turned*body.half.y+2.f &&
                    std::abs(cross(forward,d.xy())-lane)<along*body.half.y+turned*body.half.x+side+.35f) return false;
            }
        }
        return true;
    };
    // Nobody gets a car put in front of the nose, or where the road takes them within two seconds.
    const auto meets=[&](const Vehicle& car,float distance,V3 p,float at,float offset) {
        const float pace=len(car.velocity.xy());
        const auto close=[&](float gap,float aside) {return gap>0 && gap<std::max(14.f,2*pace) && std::abs(aside)<2.6f;};
        const V2 way=pace>2.f ? car.velocity.xy()*(1/pace) : dir(car.yaw),d=(p-car.p).xy();
        if (std::abs(p.z-car.p.z)<3.f && close(dot(way,d),cross(way,d))) return true;
        const Hit axis=course.at(distance-start);
        return pace>2.f && close(start+at-distance,offset-cross(unit(axis.tangent.xy()),(car.p-axis.p).xy()));
    };
    const auto settle=[&](float at,bool queue) {
        // From the middle out. On a street with traffic only our own side is free for this.
        const V2 road=usable(at);
        for (float lane=1.8f;lane<1.8f+std::max(road.y,-road.x);lane+=3.4f)
            for (float offset:{std::min(lane,road.y),std::max(-lane,road.x)}) {
                if (offset<0 && shared(at)) continue;
                const Spawn spawn=gridPoint(city,course,at,offset);
                bool met=meets(game.player,race.player.distance,spawn.p,at,offset);
                for (const auto& other:race.rivals) met|=other.person() && meets(other.car,other.progress.distance,spawn.p,at,offset);
                if (!met && (queue || opens(at,offset)) && place(spawn,offset,start+at)) return true;
            }
        return false;
    };
    // The nearest piece of our own road that is free, behind us only if there is none ahead. If the last reset
    // has not helped, look further away. In the end a car on the wrong side goes back into the queue.
    const float first=std::abs(r.progress.distance-r.reset)<8.f ? 12.f : 0.f;
    for (float step=first;step<=ahead;step+=3.f) if (settle(now+step,false)) return;
    for (float step=first;step<=60.f && now-step>=-44.f;step+=3.f) if (settle(now-step,false)) return;
    if (stuck && against) for (float step=0;step<=60.f && now-step>=-44.f;step+=3.f) if (settle(now-step,true)) return;
}

void completeLap(Race::Progress& progress,const Course& course,float clock) {
    float lap=clock;
    for (float t:progress.splits) lap-=t;
    progress.splits.push_back(lap);
    progress.next=0;
    if (int(progress.splits.size())==course.laps) progress.finish=clock;
}

// Match the local piece between consecutive gates, never the pavement
// upstairs or a nearby leg that comes back through the same intersection.
float projectDriver(const Course& c,V3 p,float low,float high,float& separation,bool flying=false) {
    const auto& line=c.route.line;
    const int begin=std::max(0,int(std::lower_bound(c.arc.begin(),c.arc.end(),low)-c.arc.begin())-1);
    const int end=std::min(int(line.size())-1,int(std::upper_bound(c.arc.begin(),c.arc.end(),high)-c.arc.begin()));
    float best=1.e12f,result=low;
    for (int i=begin;i<end;++i) {
        V3 a=line[i],d=line[i+1]-a;
        if (flying) {a.z=p.z;d.z=0;}
        const float t=clamp(dot(p-a,d)/len2(d),i==0 ? -60.f : 0.f,1);
        const V3 delta=p-a-d*t;
        const float distance=len2(delta)+delta.z*delta.z*3;
        if (distance<best) {
            best=distance;
            result=lerp(c.arc[i],c.arc[i+1],t);
        }
    }
    separation=std::sqrt(best);
    return result;
}

// Where a driver rolls to after the finish, so the field can steer around them.
float runOut(const Course& c,V3 p,float distance) {
    const float total=c.length()*float(c.laps);
    if (c.circuit) {
        float separation;
        const float near=distance-total;
        return total+projectDriver(c,p,std::max(-30.f,near-30.f),near+60.f,separation);
    }
    const Hit end=c.at(c.length());
    return total+std::max(0.f,dot((p-end.p).xy(),unit(end.tangent.xy())));
}

} // namespace

void regain(Game& game,Race::Rival& rival,float dt); // Both in NSRivals.cpp.
float levelSeconds(const Course& course,const Spec& s,const Handling& handling,float wet,float pace,float grid,int level,bool track=false);

float Race::par(int skill,int place) {
    constexpr std::array<float,levels.size()> quickest{1.167f,1.112f,1.072f,1.038f,1.028f,1.019f,1.009f,1.f},spread{.06f,.05f,.04f,.03f,.025f,.02f,.015f,.01f};
    const auto level=std::size_t(std::max(0,skill));
    const float back=float(place)/float(Field-2); // The front half stays close together.
    return quickest[level]+spread[level]*back*back;
}

float Race::pace(int skill,int place,bool closed) {
    using Row=std::array<float,levels.size()>;
    constexpr Row street{.285f,.44f,.565f,.645f,.765f,.94f,1.1f,Perfect},track{.285f,.44f,.535f,.62f,.82f,.97f,1.14f,1.35f};
    const Row& quickest=closed ? track : street;
    const auto level=std::size_t(std::max(0,skill));
    const float back=float(place)/float(Field-2); // The front half stays close together.
    // The last one is nearly as slow as the quickest of the level below.
    const float below=level>0 ? quickest[level-1] : .1f;
    return lerp(quickest[level],below,.8f*back*back);
}

void rank(Race& race) {
    const auto& driver=race.player;
    race.place=1;
    for (const auto& r:race.rivals) {
        const auto& p=r.progress;
        if (driver.finish>0 ? (p.finish>0 && p.finish<driver.finish) :
            p.finish>0 || p.distance>driver.distance) ++race.place;
    }
}

void Race::Progress::count(const Course& track,float clock) {
    launched=track.jump && distance>=track.jumpLand;
    const float driven=std::max(0.f,distance),lap=track.length();
    splits.assign(std::size_t(std::clamp(int(driven/lap),0,track.laps-1)),clock*lap/std::max(driven,lap));
    const auto& gates=track.checkpoints;
    const auto ahead=std::upper_bound(gates.begin(),gates.end(),driven-lap*float(splits.size()));
    next=std::min(int(ahead-gates.begin()),int(gates.size())-1);
}

namespace {

// How far beside the middle of the road a car is still on the course. Going round a gate on a narrow street counts.
float reach(const Course& c,const Hit& axis) {
    if (c.jump && axis.s<c.jumpEnd) return axis.halfWidth+1.f;
    return c.closed() ? axis.halfWidth+5.f : std::max(12.f,axis.halfWidth+4.f);
}

// The flight solver changes the height datum at takeoff. Only a forward
// departure through the actual lip unlocks the first gate on the far side.
bool leftRamp(const Jump& jump,const Vehicle& car) {
    if (!car.freeMotion() || car.tumbling || car.freeTime>.05f) return false;
    const V3 delta=car.body().origin-jump.at(jump.length);
    const float past=dot(delta.xy(),jump.direction);
    return past>=0 && past<5 && std::abs(delta.z)<2 && dot(car.velocity.xy(),jump.direction)>0 &&
        std::abs(cross(jump.direction,delta.xy()))<=.5f*jump.width+.25f;
}

bool onBanking(const Hit& axis,V3 p) {
    const Hit track=speedway::nearest(p.xy());
    // Stay on the piece between gates even when the driver's projection stops at its end.
    if (len2(track.p.xy()-axis.p.xy())>axis.halfWidth*axis.halfWidth) return false;
    if (track.offset < -speedway::Apron || track.offset>speedway::OuterWall) return false;
    const float height=speedway::Paving+speedway::climb(-std::tan(track.bank),track.offset);
    return std::abs(p.z-height)<3.f;
}

bool crossed(const Course& c,const Hit& gate,V3 from,V3 to,float& fraction) {
    const V2 forward=unit(gate.tangent.xy());
    const float a=dot((from-gate.p).xy(),forward),b=dot((to-gate.p).xy(),forward);
    if (a>0 || b<=0) return false;
    fraction=-a/(b-a);
    const V3 crossing=lerp(from,to,fraction);
    if (speedway::onOval(c,gate)) return onBanking(gate,crossing);
    const V3 delta=crossing-gate.p;
    const float aside=cross(forward,delta.xy());
    return std::abs(aside)<reach(c,gate) && std::abs(delta.z+std::tan(gate.bank)*aside)<3.f;
}

// Whether all of a car is beside the road and its kerbs.
bool offRoad(const City& city,const Course& c,const Hit& axis,const Vehicle& car) {
    if (speedway::onOval(c,axis)) return !onBanking(axis,car.p);
    const float half=.5f*spec(car.model).width;
    if (std::abs(cross(unit(axis.tangent.xy()),(car.p-axis.p).xy()))<=axis.halfWidth+half) return false;
    // Whoever turns tightly in a junction is far from the line, but still on its asphalt, which is rounded inside the corner.
    return std::ranges::none_of(std::array{-half,half},[&](float side) {
        const V3 p=car.p+V3{right(dir(car.yaw))*side,0};
        const Hit street=city.sample(p,axis.road);
        if (!onAsphalt(city,p,street)) return false;
        if (std::ranges::any_of(c.itinerary,[&](int id) {return std::abs(id)==street.road;})) return true;
        // In a junction the nearest street can be one that the course does not take.
        const Road& road=city.roads[street.road];
        const float end=road.length()-street.s;
        const int node=street.s<end ? road.a : road.b;
        return std::min(street.s,end)<city.mouth(node) && std::ranges::count(c.route.nodes,node)>0;
    });
}

// Whoever takes a shorter way beside the road, and would gain by it, gets the time back that a good driver needs on the road and a little more.
// Running wide, spinning off or being pushed off takes longer than that anyway, so it costs nothing extra.
void watchCuts(Game& game,const Course& c,float dt) {
    constexpr float Before=1.f,After=1.f,Metres=2.f,Slower=1.06f,Extra=.4f,Least=.3f;
    Race& race=game.race;
    auto& cut=race.cut;
    if (cut.pace.size()<2 || (c.jump && race.player.next==0 && race.player.splits.empty())) return;
    const float at=std::max(0.f,race.player.distance),now=race.elapsed;
    const Hit axis=c.at(c.circuit ? std::fmod(at,c.length()) : std::min(at,c.length()));
    const bool off=offRoad(*game.city,c,axis,game.player),was=cut.open && cut.inside==0;
    if (off || was) cut.saved+=at-cut.at-len((game.player.p-game.previous.p).xy());
    cut.at=at;
    cut.open|=off;
    if (!cut.open) {
        if (now>cut.mark.time+Before) {cut.from=cut.mark;cut.mark={now,at};}
        return;
    }
    cut.inside=off ? 0.f : cut.inside+dt;
    if (cut.inside<After && race.player.finish<=0 && cut.home<=0) return;
    // How long a perfect driver takes for the same piece.
    const auto perfect=[&](float to) {
        const float laps=to/c.length(),x=(laps-std::floor(laps))*float(cut.pace.size()-1);
        const auto i=std::min(std::size_t(x),cut.pace.size()-2);
        return std::floor(laps)*cut.pace.back()+lerp(cut.pace[i],cut.pace[i+1],x-float(i));
    };
    const float added=Slower*(perfect(at)-perfect(cut.from.at))+Extra-(now-cut.from.time);
    if (cut.saved>Metres && added>=Least) {
        cut.total+=added;
        game.moment(Moment::Cut,added);
        race.splitTime=race.splitTime>0 ? .9f*Race::Split : Race::Split;
    }
    cut.open=false;
    cut.inside=cut.saved=0;
    cut.from=cut.mark={now,at};
}

// Columns of the starting grid, metres to either side of the middle.
float gridColumn(const Course& course) {return course.closed() ? 3.5f : 1.46f;}

} // namespace

Model quickest(const Course& course,std::span<const Model> field,const Handling& rules,float wet) {
    return *std::min_element(field.begin(),field.end(),[&](Model a,Model b) {
        return roughSeconds(course,spec(a),rules,wet)<roughSeconds(course,spec(b),rules,wet);
    });
}

int Game::nearbyRace() const {
    if (race.active) return -1;
    if (pilot.active) return pilot.startPad;
    if (len2(player.velocity.xy())>3.f*3.f) return -1;
    if (skipper.active) {
        if (skipper.boat.capsized) return -1;
        const auto courses=craftCourses();
        for (int i=0;i<int(courses.size());++i)
            if (len2(player.p.xy()-courses[i].pad.p.xy())<12.f*12.f) return i;
        return -1;
    }
    if (player.freeMotion() || player.overboard) return -1;
    for (int i=0;i<int(city->courses.size());++i) {
        const Course& c=city->courses[i];
        if (c.pad.road<0) continue;
        const Road& r=city->roads[c.pad.road];
        const V3 delta=player.p-c.pad.p;
        const V2 forward=dir(c.pad.yaw);
        if (std::abs(delta.z)>2.f || std::abs(dot(delta.xy(),forward))>10.f) continue;
        if (std::abs(cross(forward,delta.xy())+r.laneOffset())<=r.halfWidth+.65f) return i;
    }
    return -1;
}

int Game::mapRace() const {
    const auto courses=mapCourses();
    if (movingPin() && mapFriend()<0) for (int i=0;i<int(courses.size());++i)
        if (courses[i].name==mapPin.name) return i;
    return -1;
}

Race Race::fresh() const {
    Race next;
    next.skill=skill;
    next.ghost.on=ghost.on;
    next.own=own;
    next.barricades=barricades;
    next.head=head;
    next.traffic=traffic;
    next.chaseTraffic=chaseTraffic;
    next.duration=duration;
    next.company=company;
    next.friends=friends;
    return next;
}

Race Race::anew() const {
    Race next=fresh();
    next.mode=mode;
    next.craft=craft;
    next.origin=origin;
    next.course=course;
    next.closed=closed;
    next.choice=choice;
    next.paint=paint;
    return next;
}

int Game::courseBeside(int step) const {
    const auto courses=race.craft ? craftCourses() : std::span<const Course>(city->courses);
    std::vector<int> order;
    for (int i=0;i<int(courses.size());++i)
        if (!race.craft || (courses[i].pursuit>0)==race.tag()) order.push_back(i);
    if (order.empty()) return race.course;
    std::ranges::stable_sort(order,{},[&](int i) {return courses[i].rating;});
    const int count=int(order.size()),at=int(std::ranges::find(order,race.course)-order.begin());
    return order[(at+step+count)%count];
}

void Game::nextRace(int course,int skill) {
    if (race.craft) {
        const bool changed=course!=race.course;
        race.course=course;
        race.craft=&craftCourses()[course];
        race.skill=skill;
        return startCraftRace(changed);
    }
    const int here=race.course,level=race.skill;
    const bool track=race.closed;
    race.course=course;
    race.closed=course>=0 && course<int(city->courses.size()) && city->courses[course].closed();
    race.skill=skill;
    if (shared()) roomRequest(false,course!=here);
    else startRace(course!=here);
    // In a room the race on screen may go on until everyone is home.
    if (race.finished()) {
        race.course=here;
        race.closed=track;
        race.skill=level;
    }
}

void Game::restartRace() {
    if (race.craft) return startCraftRace(false);
    if (shared()) roomRequest(true,false);
    else startRace();
}

// Keep a finished vehicle on its road and bring it to a stop behind whatever
// is in the way.
Controls Game::rollOut(const Vehicle& car) const {
    Controls c;
    c.analog=true;
    const Spec& shape=spec(car.model);
    const V2 forward=dir(car.yaw);
    const float speed=std::max(0.f,car.speed());
    const bool aside=race.endless() && !race.finished(); // The hunt goes on, so this one clears the lane.
    float slowing=5.5f;
    const auto yield=[&](V3 p,V3 v,float halfLength,float halfWidth) {
        const V3 gap=p-car.p;
        const float ahead=dot(gap.xy(),forward),room=ahead-halfLength-shape.nose-3.f;
        if (ahead<=0 || ahead>160 || std::abs(gap.z)>3 ||
            std::abs(cross(forward,gap.xy()))>halfWidth+.5f*shape.width+.5f) return;
        const float closing=speed-dot(v.xy(),forward);
        if (closing>0) slowing=std::max(slowing,.5f*closing*closing/std::max(1.f,room));
    };
    if (&car!=&player) yield(player.p,player.velocity,.5f*spec(player.model).length,.5f*spec(player.model).width);
    for (std::size_t i=0;i<race.opponents();++i) {
        const Vehicle& other=race.rivals[i].car;
        if (&other!=&car && race.rivals[i].here) yield(other.p,other.velocity,.5f*spec(other.model).length,.5f*spec(other.model).width);
    }
    for (const TrafficCar& other:traffic.cars) yield(other.p,other.velocity,other.halfLength(),other.halfWidth());
    if (aside && slowing==5.5f) {
        const V2 gap=(player.p-car.p).xy();
        const float behind=-dot(gap,forward);
        if (behind>0 && behind<14 && std::abs(cross(forward,gap))<2) slowing=0; // Not in front of the player's nose.
    }
    c.brake=sat(slowing/(shape.bike ? 10.f : 12.f));

    const Hit here=city->sample(car.p,car.road);
    if (!here.valid() || speed<1) return c;
    const Road& road=city->roads[here.road];
    const float along=dot(forward,here.tangent.xy());
    // A crossing street can briefly be the nearest centerline.
    if (std::abs(along)<.7f) return c;
    // Stop before the road ends at a crossing or a barricade.
    const float left=straightOn(*city,here.road,here.s,along>0,500,nullptr,race.fenced(*city))-shape.nose-12;
    c.brake=std::max(c.brake,sat(.5f*speed*speed/std::max(1.f,left)/(shape.bike ? 10.f : 12.f)));
    const float travel=along>0 ? 1.f : -1.f,reach=8+.6f*speed;
    const float edge=std::max(0.f,road.halfWidth-.5f*shape.width-.6f);
    const float station=here.s+travel*reach,s=clamp(station,0,road.length());
    const V3 aim=road.surface(s,aside ? std::copysign(edge,here.offset) : clamp(here.offset,-edge,edge))+road.tangent(s)*(station-s);
    const float curve=2*cross(forward,(aim-car.p).xy())/(reach*reach);
    c.steer=clamp(curve*(shape.bike ? std::max(3.f,speed*speed/Gravity) : 5+.03f*speed*speed),-1,1);
    return c;
}

void Game::startRace(bool intro) {
    if (race.craft) return startCraftRace(intro);
    if (!race.tag() && (race.course<0 || race.course>=int(city->courses.size()) ||
                        city->courses[race.course].checkpoints.empty())) return;
    // A shared rematch cannot silently turn into a solo run after the last friend leaves.
    if (race.event) {
        notify("Friends left. Exit to set up another event.");
        return;
    }
    if (awaiting()) return;
    if (room.offers[room.self].plan) roomQuit();
    // Preserve setup across restarts, reset the entire simulation and split history.
    Race next=race.anew();
    next.company=0;
    next.active=true;
    next.again=!intro;
    next.elapsed=next.ready()-(intro ? Race::Intro : 0.f);
    lineUp(std::move(next));
    if (room.guest()) traffic.own();
    if (room.together()) invite(0); // Share racing status and keep traffic separate without inviting anyone.
}

// Every car keeps its own performance, so line up the ones closest to this one's pace on the course, each course in
// another order. Whoever can be as quick as the level asks gets the front places.
std::vector<Model> Game::opponents(int course,Model model,int skill) const {
    const auto best=[&](Model car) {return roughSeconds(city->courses[course],spec(car),handling,weather.wet);};
    const float mine=best(model);
    std::vector<std::pair<float,Model>> all,near,left; // Best time over that of this car.
    for (int j=1;j<ModelCount;++j) {
        const auto other=Model((j+int(model))%ModelCount);
        if (spec(other).bike==spec(model).bike) all.push_back({best(other)/mine,other});
    }
    std::ranges::sort(all,{},[](const auto& entry) {return std::abs(entry.first-1);});
    // A much quicker car could not crawl slowly enough for a beginner, a slower one not keep up. With nobody near, this car races its own kind.
    // On a race track whoever cannot hold the pace never comes back.
    const float slowest=city->courses[course].closed() ? std::min(1.12f,Race::par(skill,Race::Field-2)) : 1.12f;
    for (const auto& entry:all) if (near.size()<race.rivals.size() && entry.first>.85f && entry.first<slowest) near.push_back(entry);
    while (near.size()<2) near.push_back({1.f,model});
    for (std::size_t i=0;i<race.rivals.size();++i) left.push_back(near[(std::size_t(course)*3+i)%near.size()]);
    std::vector<Model> grid;
    for (int i=0;!left.empty();++i) {
        auto next=std::ranges::find_if(left,[&](const auto& entry) {return entry.first<=Race::par(skill,i);});
        if (next==left.end()) next=std::ranges::min_element(left);
        grid.push_back(next->second);
        left.erase(next);
    }
    return grid;
}

void Game::lineUp(Race next,const Spawn& box,bool late) {
    if (mode()!=Mode::Road) leaveCraft();
    race=std::move(next);
    theirs.reset();
    player.nitro=0; // Whoever joins later starts with nothing as well.
    moments={};
    screen=Screen::Drive;
    selection=0;
    pauseSelection=-1;
    noticeTime=0;
    // Even a hunter starting in place switches to the event's traffic.
    clearStreet(late);
    tireTrails={};
    const int id=race.course;
    const Model model=race.choice;

    if (race.tag() && race.event) {
        const auto& foe=race.rivals[race.foe];
        const Vehicle& runner=race.mode==Race::Mode::Escape ? player : foe.car;
        const bool running=race.mode==Race::Mode::Chase && foe.feed.time>=0; // The runner is on the move already.
        if (box.road>=0) setVehicle(model,box);
        else if (player.model!=model) swapVehicle(model);
        race.line=startLine(*city,runner.model,running || runner.road<0 ? race.origin : Spawn{runner.p,runner.yaw,runner.road});
        for (auto& r:race.rivals) {
            if (!r.here || r.feed.time>=0) continue;
            integrateVehicle(r.car,{},*city,FixedDt,weather.wet);
            r.previous=r.car;
        }
        return;
    }

    if (race.tag()) {
        auto& rival=race.rivals[0];
        const int seed=std::max(0,race.origin.road)+race.skill;
        // Both sides get the same drivetrain and gearing in a one-on-one.
        rival.finish=rivalFinish(model,finish(),seed);
        rival.reaction=.08f+.06f*std::max(0,3-race.skill)+race.headStart()-race.launch();
        const auto grid=chaseGrid();
        race.line=startLine(*city,model,grid[0]);
        setVehicle(model,grid[0]);
        rival.car=spawnVehicle(model,grid[1]);
        integrateVehicle(rival.car,{},*city,FixedDt,weather.wet);
        rival.previous=rival.car;
        raceMark();
        return;
    }

    const Course& c=city->courses[id];
    race.closed=c.closed();
    race.line=gridPoint(*city,c,0,0);
    const auto place=[&](int i) {
        if (c.jump) return -4.f-5.4f*i; // Leave a car length when the landing narrows.
        return i==Race::Field-1 ? -44.f : -4.f-9.5f*(i/2)-2.f*(i%2);
    };
    const auto lane=[&](int i) {return i==Race::Field-1 && !c.closed() ? 0.f : i%2 ? gridColumn(c) : -gridColumn(c);};
    float narrow=0;
    for (float s=0;s<c.length();s+=10) if (const Hit at=c.at(s);at.road>=0 && city->roads[at.road].narrow()) narrow+=10/c.length();
    // Where nearly all of a short race is narrow, nobody gets past the whole field, so the player starts in the middle of it.
    // A solo grid keeps that spot when friends join. Only races arranged together have a start request.
    const int own=(!race.event || !room.plan.request) && narrow>.75f && c.length()*c.laps<3000 ? 5 : Race::Field-1;
    if (!race.event) {
        for (int slot=0;slot<Race::Field-1;++slot) race.grid[slot]=std::uint8_t(slot+(slot>=own));
        race.grid.back()=std::uint8_t(own);
        race.wet=weather.wet;
    }
    race.player.distance=place(race.grid.back());
    setVehicle(model,gridPoint(*city,c,race.player.distance,lane(race.grid.back())));
    raceMark();
    if (race.skill<=Race::Off) for (auto& r:race.rivals) if (r.driver!=Race::Rival::Driver::Friend) {
        r.here=r.solid=false;
        r.progress.distance=Race::OffCourse;
    }
    const Handling& rules=race.event ? race.rules : handling;
    // Beginners start harder than they can keep up, as far as their car allows, and fade. The time stays the same.
    // So they are caught all the way to the line instead of right after GO. The better a driver, the more even the race.
    const float Fade=.06f*clamp(1-.2f*float(race.skill),0.f,1.f);
    // The whole field plans against the same car it will drive with. Only
    // the body, line, reaction, grid position and skill vary by opponent.
    const Spec mine=race.performance();
    if (!weather.fixed) for (float wet:{0.f,1.f}) limitsOf(mine,rules,wet); // So that nobody has to find them out when the rain comes.
    // From the first box. Those behind it need longer in step with the distance.
    Paces paces{[&](float pace) {return levelSeconds(c,mine,rules,race.wet,pace,place(0),race.skill);}};
    raceSeconds(c,mine,rules,race.wet,Race::Perfect,place(Race::Field-1),&race.cut.pace); // Without nitro, for who takes a short cut.
    const float best=levelSeconds(c,mine,rules,race.wet,Race::Perfect,place(Race::Field-1),race.skill);
    // A level is the time of somebody who loses it in the bends and stays on the gas in between, as people do and as on a race track. How a rival in the streets gets to that time is their own thing.
    // Where most streets are narrow, whoever starts last loses seconds in the queue at the first corner, and there is no room for a mistake. Legend leaves less for one.
    const float spare=race.skill==int(Race::levels.size())-1 ? .04f : .05f;
    const auto share=[&](int i) {
        const float quick=paces.seconds(Race::Perfect),lost=levelSeconds(c,mine,rules,race.wet,Race::pace(race.skill,i,c.closed()),place(0),race.skill,true)/quick-1;
        return 1+lost+smooth(.35f,.65f,narrow)*(2.5f/quick+spare+.6f*lost);
    };
    const float quickest=share(0),slowest=share(Race::Field-2);
    // In a room the host has already chosen.
    const auto entries=race.event || race.skill<=Race::Off ? std::vector<Model>{} : opponents(id,model,race.skill);
    std::array<Race::Rival*,Race::Field> grid{};
    for (int slot=0;slot<int(race.rivals.size());++slot) {
        auto& r=race.rivals[slot];
        if (r.progress.distance>Race::OffCourse) grid[race.grid[slot]]=&r;
    }
    // Paces refines each answer with the preceding ones. Solve in grid order on every Mac,
    // including a rival whose place a friend took partway through the race.
    for (int stand=0;stand<Race::Field;++stand) {
        if (!grid[stand] && (!late || race.skill<=Race::Off || stand==own)) continue;
        const int i=stand-(stand>own);
        // The best are on the gas with the lights, which fills their nitro as it does the player's.
        const float slow=sat(1-float(race.skill)/float(Race::levels.size()-1));
        const float reaction=.02f+.26f*slow*slow+lerp(.004f,.014f,slow)*float((i*3+id)%8);
        const float back=float(i)/float(Race::Field-2),par=lerp(quickest,slowest,back*back);
        const float time=best*par-reaction-(best-paces.seconds(Race::Perfect))*(place(0)-place(stand))/(place(0)-place(Race::Field-1));
        // Near the limit more pace saves hardly any time. Whoever fades from there loses it too late and beats the plan, so only the best may.
        // Where a slow driver loses hardly any time either, the fading ends early in the same way.
        const float fade=clamp(std::min(1-paces.seconds(race.skill>=3 ? Race::Perfect : 1.2f)/time,paces.seconds(.1f)/time-1),0.f,Fade);
        const float pace=paces.of(time*(1-fade)),finish=paces.of(time*(1+fade));
        if (!grid[stand]) continue;
        auto& r=*grid[stand];
        const Model other=race.event ? r.car.model : entries[i];
        if (!race.event) r.finish=(id+i*3+1)%FinishCount;
        r.offset=lane(stand);
        r.progress.distance=place(stand);
        r.reaction=reaction;
        r.pace=pace;
        r.late=finish;
        r.car=spawnVehicle(other,gridPoint(*city,c,r.progress.distance,r.offset));
        integrateVehicle(r.car,{},*city,FixedDt,weather.wet);
        r.previous=r.car;
    }
    rank(race);
}

void Game::exitRace() {
    if (race.craft) return leaveCraftRace();
    Spawn entry=race.tag() || !race.event ? race.origin : city->courses[race.course].pad;
    if (race.event || awaiting() || room.offers[room.self].plan) roomQuit();
    Race next=race.fresh();
    roomRegroup(next);
    race=std::move(next);
    // Friends leaving together must not land on one another.
    if (race.company) if (const Spawn near=waypoint(entry.p.xy(),entry.road); near.road>=0) entry=near;
    clearStreet();
    screen=Screen::Drive;
    selection=0;
    eventSelection=eventParent=-1; // Its settings may be open when a room comes up.
    setVehicle(ownModel,entry);
    noticeTime=0;
}

// Rolling at this speed, or after a wreck at the speed it leaves, but never faster than the most.
static void putBack(Game& game,const Spawn& spawn,float speed,float most) {
    const Wreck wreck=game.player.wreck;
    game.setVehicle(game.player.model,spawn);
    if (wreck.out()) goOn(game.race,game.player,wreck,most);
    else {
        game.player.wreck.count=wreck.count;
        if (speed>0) roll(game.player,speed);
    }
    game.previous=game.player;
}

void Game::chaseRecover() {
    const Spawn local=backOnRoad();
    const float most=race.finished() ? 0.f : 20.f,speed=regained(player,most); // Nobody drives on behind the results.
    // A viaduct overhead can be closer in plan than the street below it.
    putBack(*this,local.road>=0 && std::abs(local.p.z-player.p.z)<8 ? local : lastRoad,speed,most);
    for (auto& r:race.rivals) r.reroute=0;
    race.chaseNav={};
    needResetRelease=true;
}

bool Race::chaseTarget() const {
    if (!active || mode!=Mode::Chase || ending() || finished() || clock()>=limit() ||
        foe<0 || foe>=(event ? company : pack)) return false;
    const Rival& runner=rivals[foe];
    if (!runner.racing() || runner.progress.finish>0) return false;
    return !event || (runner.person() && runner.feed.time>=0 && go+elapsed<=runner.feed.until);
}

void Game::chaseStep(float dt) {
    if (race.event) {
        raceContacts(previous.freeMotion() ? previous.body().origin : previous.p,dt);
        roomTag();
        return;
    }
    if (race.mode==Race::Mode::Escape && race.waited<Race::Grace && race.elapsed<race.waited+1.5f*dt && len2(player.velocity.xy())<.1f) {
        race.waited+=dt;
        race.rivals[0].reaction+=dt;
    }
    for (int i=0;i<race.pack;++i) {
        auto& rival=race.rivals[i];
        if (!rival.here) continue;
        rival.previous=rival.car;
        if (adrift(*city,rival.car)) enterWater(rival.car);
        if (rival.car.overboard) advanceOverboard(rival.car,dt);
        else if (rival.car.tumbling || rival.car.wreck.out()) slideOn(*this,rival,dt);
        else if (race.finished() || rival.progress.finish>0) {
            // Both vehicles keep their solved velocity and angular impulse from
            // the contact, then pull up.
            integrateVehicle(rival.car,rollOut(rival.car),*city,dt,weather.wet);
            constrainVehicle(rival.car,*city,rival.previous.p,dt);
        } else {
            advanceChase(rival,dt);
            rival.car.velocity+=V3{unit(rival.car.velocity.xy())*(slipstream(*this,rival.car)*dt),0};
        }
    }
    raceContacts(previous.freeMotion() ? previous.body().origin : previous.p,dt);
    if (race.finished()) return;
    for (int i=0;i<race.pack;++i) {
        auto& rival=race.rivals[i];
        if (!rival.here || rival.progress.finish>0) continue;
        earnNitro(*this,rival.car,rival.previous,dt);
        recoverRival(*this,rival,dt);
    }
    endlessStep();
    race.timedOut=!race.tagged && race.clock()>=race.limit();
    if (race.ending()) {
        race.player.finish=clamp(race.lasted(),FixedDt,race.limit());
        raceRecord();
    }
}

float Game::backAt(const Race::Progress& driver,float at) const {
    const Course& course=city->courses[race.course];
    const float cleared=driver.next>0 ? course.checkpoints[driver.next-1] : 0;
    const float target=course.checkpoints[std::min(driver.next,int(course.checkpoints.size())-1)];
    // Give a missed gate room to come back into view, but never move a
    // recovering driver forward or let a reset gain a checkpoint.
    float s=std::min({at, std::max(cleared,at-5.f),target-23.f});
    if (driver.distance<0) s=-44;
    if (course.jump && driver.next==0) s=std::min(s,0.f);
    // Never drop a car sideways in the middle of a junction.
    for (const auto& turn:course.turns)
        if (s>=turn.s-9.f && s<turn.s+12.f) s=std::max(0.f,turn.s-19.f);
    return s;
}

bool Game::crowded(const Vehicle& car) const {
    const Spec& s=spec(car.model);
    const V2 nose=dir(car.yaw);
    const auto inside=[&](V3 p,float yaw,float halfLength,float halfWidth) {
        const V3 gap=p-car.p;
        if (std::abs(gap.z)>3.f || len2(gap)>400.f) return false;
        const float along=std::abs(dot(nose,dir(yaw))),across=std::abs(cross(nose,dir(yaw)));
        return std::abs(dot(nose,gap.xy()))<.5f*s.length+along*halfLength+across*halfWidth+.2f &&
               std::abs(cross(nose,gap.xy()))<.5f*s.width+along*halfWidth+across*halfLength+.2f;
    };
    const auto other=[&](const Vehicle& v) {return &v!=&car && inside(v.p,v.yaw,.5f*spec(v.model).length,.5f*spec(v.model).width);};
    if (other(player)) return true;
    for (std::size_t i=0;i<race.opponents();++i) if (race.rivals[i].here && other(race.rivals[i].car)) return true;
    return std::ranges::any_of(traffic.cars,[&](const TrafficCar& v) {return inside(v.p,v.yaw,v.halfLength(),v.halfWidth());});
}

void Game::raceRecover() {
    if (race.tag() || race.finished()) {chaseRecover();return;}
    const Course& course=city->courses[race.course];
    auto& progress=race.player;
    const Wreck wreck=player.wreck;
    const float lapStart=float(progress.splits.size())*course.length();
    float s=backAt(progress,(wreck.out() ? wreck.place : progress.distance)-lapStart);
    if (course.jump && progress.next==0) progress.launched=false;
    for (int step=0;step<10 && !wreck.out();++step) {
        bool occupied=false;
        for (const auto& r:race.rivals)
            if (r.here && len2(course.at(s).p-r.car.p)<10*10) occupied=true;
        if (!occupied) break;
        s-=8;
    }
    progress.distance=lapStart+s;
    // On a race track wait at the bottom of the banking, out of the way of the pack.
    const Hit axis=course.at(s);
    const float speed=regained(player,std::min(35.f,course.targetSpeed(s)));
    putBack(*this,gridPoint(*city,course,s,course.closed() && s>0 ? std::copysign(axis.halfWidth-2.f,axis.bank) : 0.f),speed,std::max(8.f,course.targetSpeed(s)));
    traffic.clearJam(course,player,player);
    if (room.guest()) ++room.street[0].round; // The host clears it too, and tells what is left.
    race.missedTime=0;
    race.offCourse=false;
    needResetRelease=true;
}

void Game::raceRoll(float distance,float speed) {
    const Course& course=city->courses[race.course];
    if (course.jump && distance>0 && distance<course.checkpoints.front()) return; // Keep the assigned grid slot for the jump.
    race.player.distance=distance;
    race.player.count(course,race.elapsed);
    const float s=distance-float(race.player.splits.size())*course.length();
    setVehicle(player.model,gridPoint(*city,course,s,gridColumn(course)));
    roll(player,std::min(speed,course.targetSpeed(s)));
    previous=player;
    rank(race);
}

// Through the next gate, and maybe home.
static void arrive(Game& game,const Course& c,float clock) {
    Race& race=game.race;
    auto& driver=race.player;
    game.raceGate(clock);
    if (++driver.next==int(c.checkpoints.size())) {
        completeLap(driver,c,clock);
        race.splitTime=Race::Split;
    }
    if (driver.finish<=0) return;
    rank(race);
    if (race.event) game.roomFinish(-1,driver.finish);
    else game.raceRecord();
}

void Game::raceStep(float dt) {
    if (race.tag()) {
        const int lastFoe=race.foe;
        chaseStep(dt);
        auto& guide=race.chaseNav;
        if (!race.chaseTarget() || race.elapsed<race.launch()) {
            if (guide.goal()) guide={};
            return;
        }
        // An endless catch can replace the runner in this very step.
        if (lastFoe!=race.foe) guide={};
        const Vehicle& runner=race.rivals[race.foe].car;
        guide.destination=Navigation::Custom;
        guide.pin.seat=race.event ? room.seat(race.foe) : -1;
        guide.pin.name=race.event ? room.name(guide.pin.seat) : "Rival";
        guide.pin.p=runner.p;
        guide.update(*city,player,dt,&runner);
        return;
    }
    const Course& c=city->courses[race.course];
    const float length=c.length();
    auto& driver=race.player;
    race.splitTime=std::max(0.f,race.splitTime-dt);
    race.quietest=std::min(race.quietest,race.density());
    for (auto& r:race.rivals) if (!r.remote()) r.previous=r.car;
    if (race.skill>Race::Off) advanceRivals(*this,dt);
    for (auto& r:race.rivals) if (!r.remote() && r.here && (r.car.freeMotion() || r.car.overboard || r.loose>0 || r.car.wreck.out())) {
        if (adrift(*city,r.car)) enterWater(r.car);
        if (r.car.overboard) {r.loose=0;advanceOverboard(r.car,dt);continue;}
        if (r.loose>0 && !r.car.freeMotion() && !r.car.wreck.out()) {regain(*this,r,dt);continue;}
        slideOn(*this,r,dt);
        auto& at=r.progress.distance;
        if (c.jump && r.progress.launched && !r.car.tumbling && !r.progress.next) {
            float gap;
            at=projectDriver(c,r.car.p,at-10.f,at+10.f,gap,true);
            const Hit axis=c.at(at);
            r.offset=cross(unit(axis.tangent.xy()),(r.car.p-axis.p).xy());
            r.speed=len(r.car.velocity);
            if (!r.car.freeMotion()) {
                // Only the wheels finding the receiving surface ends the flight.
                if (at<c.jumpLand-14.f || std::abs(r.car.p.z-axis.p.z)>1.5f || gap>reach(c,axis)) {
                    r.progress.launched=false;
                    r.speed=0;
                    r.blocked=3.f;
                }
                r.car.heave=r.car.heaveRate=0;
            }
            continue;
        }
        const V2 along=unit(c.at(c.circuit && at>=length ? std::fmod(at,length) : at).tangent.xy()),move=(r.car.p-r.previous.p).xy();
        at+=dot(along,move);
        r.offset+=cross(along,move);
        r.speed=len(r.car.velocity.xy());
    }
    raceContacts(previous.freeMotion() ? previous.body().origin : previous.p,dt);
    raceTrace();
    for (auto& r:race.rivals) {
        if (r.remote() || !r.here) continue;
        if (c.jump && !r.progress.launched && !r.previous.freeMotion() && r.progress.distance>=c.jumpLip) {
            beginFlight(r.car,r.previous,*city);
            r.progress.launched=leftRamp(*c.jump,r.car);
            if (!r.progress.launched) r.speed=0;
        }
        if (race.elapsed>=r.reaction && race.elapsed-dt<r.reaction) r.car.nitro+=startNitro(r.reaction);
        earnNitro(*this,r.car,r.previous,dt);
        recoverRival(*this,r,dt);
        auto& p=r.progress;
        if (p.finish>0) continue;
        if (r.car.wreck.out()) continue; // No gate counts for a wreck that slides through it.
        if (race.event && room.event.lead!=room.self) continue; // Only on loan. The result comes from the lead.
        const float s=p.distance-float(p.splits.size())*length;
        if (c.jump && p.next==0 && (!p.launched || r.car.freeMotion() || r.car.overboard)) continue;
        if (s>=c.checkpoints[p.next] && ++p.next==int(c.checkpoints.size())) {
            const float crossing=race.elapsed-clamp((s-length)/std::max(.1f,r.speed),0,dt);
            completeLap(p,c,crossing);
            if (p.finish>0 && race.event) roomFinish(int(&r-race.rivals.data()),p.finish);
        }
    }
    if (race.cut.home>0 && !race.finished() && race.elapsed>=race.cut.home) arrive(*this,c,race.cut.home);
    if (race.finished()) {
        // In a room the others are still racing.
        if (race.event) {
            driver.distance=runOut(c,player.p,driver.distance);
            rank(race);
        }
        return;
    }
    if (race.cut.home>0) { // Over the line, until the added time is up.
        rank(race);
        return;
    }
    float lapStart=float(driver.splits.size())*length;
    const float next=c.checkpoints[driver.next];
    const float last=driver.next>0 ? c.checkpoints[driver.next-1] : 0;
    const Hit gate=c.at(next);
    float fraction=0;
    if (c.jump && driver.next==0 && leftRamp(*c.jump,previous)) driver.launched=true;
    const bool flight=c.jump && driver.next==0 && player.freeMotion() && !player.tumbling && driver.launched;
    const bool eligible=!c.jump || driver.next>0 || (driver.launched && !player.freeMotion());
    const bool pass=eligible && !player.wreck.out() && !player.overboard && !player.tumbling && crossed(c,gate,previous.p,player.p,fraction);
    if (pass) {
        const float clock=driver.passed=race.elapsed-(1-fraction)*dt;
        driver.distance=lapStart+next;
        const bool lap=driver.next+1==int(c.checkpoints.size()),home=lap && int(driver.splits.size())+1==c.laps;
        if (home) {
            race.cut.home=clock;
            watchCuts(*this,c,dt);
            race.cut.home=clock+race.cut.total;
        }
        if (!home || race.cut.total<=0) arrive(*this,c,clock+race.cut.total);
        race.missedTime=0;
        race.offCourse=false;
    } else if (player.wreck.out()) { // Its place in the race waits where it crashed.
        race.missedTime=0;
        race.offCourse=false;
    } else {
        float distance;
        const float station=projectDriver(c,player.p,std::min(last,driver.distance-lapStart)-45.f,next+25.f,distance,flight);
        const Hit axis=c.at(station);
        const bool outside=speedway::onOval(c,axis) ? !onBanking(axis,player.p) : distance>reach(c,axis);
        const bool missed=outside || station>next+5.f;
        race.missedTime=missed ? race.missedTime+dt : 0.f;
        race.offCourse=race.missedTime>.35f;
        if (!missed) driver.distance=lapStart+std::min(station,next-.001f);
    }
    if (race.cut.home<=0 && !player.wreck.out()) watchCuts(*this,c,dt);
    rank(race);
    raceMoments(dt);
}

} // namespace night

#include "NSGame.h"
#include <set>

namespace night {
namespace {

Spawn gridPoint(const City& city,const Course& course,float station,float offset) {
    const Hit axis=course.at(station);
    V3 p=axis.p+V3{right(unit(axis.tangent.xy()))*offset,-std::tan(axis.bank)*offset};
    const Hit surface=city.sample(p,axis.road);
    if (surface.valid() && std::abs(surface.groundZ-p.z)<2.f) p.z=surface.groundZ;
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

// Time a car needs for one flying lap, held back only by its own tires, brakes
// and engine.
float lapSeconds(const Course& course,const Spec& s,const Handling& handling,float wet) {
    const int count=int(course.arc.size());
    std::vector<float> speed(count,s.maxSpeed>0 ? s.maxSpeed : 125.f);
    for (int i=count-1;i>=0;--i) {
        const float bend=std::abs(course.curvature[i]);
        const float slope=std::copysign(std::tan(course.bank[i]),course.bank[i]*course.curvature[i]);
        for (int n=0;n<3;++n)
            speed[i]=std::min(speed[i],std::sqrt(cornerLimit(s,handling,speed[i],wet,slope)/std::max(.0001f,bend)));
        if (i+1<count) speed[i]=std::min(speed[i],
            std::sqrt(speed[i+1]*speed[i+1]+2*brakeLimit(s,handling,speed[i+1],wet)*(course.arc[i+1]-course.arc[i])));
    }
    float seconds=0;
    for (int i=1;i<count;++i) {
        const float step=course.arc[i]-course.arc[i-1];
        speed[i]=std::min(speed[i],std::sqrt(speed[i-1]*speed[i-1]+2*std::max(0.f,driveLimit(s,handling,speed[i-1],wet))*step));
        seconds+=2*step/(speed[i-1]+speed[i]);
    }
    return seconds;
}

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

// Puts a driver back on the road with the car as new, if there is room.
bool rejoin(Game& game,Race::Rival& r,const Spawn& spawn) {
    if (!clearForRival(game,r,spawn)) return false;
    r.car=spawnVehicle(r.car.model,spawn);
    ++r.cuts;
    integrateVehicle(r.car,{},*game.city,FixedDt,game.weather.wet);
    r.previous=r.car;
    r.speed=r.blocked=0;
    return true;
}

// Puts the opponent of a Chase on the free lane around a place that costs least, never close to the player
// or right ahead of it. A cost below zero rules a lane out.
template<class Cost> bool chaseLane(Game& game,Race::Rival& r,V3 middle,int reach,const Cost& cost) {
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
    for (const auto& [price,lane]:lanes) {
        if (walled({lane.p,lane.p+V3{dir(lane.yaw)*120.f,0}})) continue;
        // A hunter has to face the way it will take from there, or it starts by turning round.
        if (game.race.mode==Race::Mode::Escape && ++asked<=24) {
            const Route on=routeTo(city,lane.p,lane.yaw,player.p,4.f),back=routeTo(city,lane.p,lane.yaw+Pi,player.p,4.f);
            if (walled(on.line) || (!city.roads[lane.road].oneWay && !back.line.empty() && (on.line.empty() || on.distance>back.distance+40))) continue;
        }
        if (!rejoin(game,r,lane)) continue;
        r.offset=0;
        r.progress.next=0;
        game.race.pursuit={};
        game.race.stalled=game.race.reroute=0;
        return true;
    }
    return false;
}

// Whatever has stopped the opponent in a Chase, it drives on within four seconds. The driver tries first.
// Then the nearest free lane takes it, without a gain for the opponent.
void recoverChaser(Game& game,Race::Rival& r,float dt) {
    Race& race=game.race;
    if (race.ending() || race.elapsed<r.reaction) return;
    const V3 player=game.player.p;
    const bool hunting=race.mode==Race::Mode::Escape,sunk=r.car.overboard;
    // On its side or on the way down from a deck, no driver can do anything any more. Only the body falls, on its springs.
    const bool lost=!sunk && (!(std::abs(r.car.roll)<1.2f) || r.car.heave<-5.f);
    // Rocking to and fro is no headway, coming round is. Crawling only counts in part.
    if (!sunk && !lost && (len2(r.car.p-race.headway.p)>8.f*8.f || std::abs(wrapAngle(r.car.yaw-race.headway.yaw))>1.f)) {
        race.headway={r.car.p,r.car.yaw,r.car.road};
        r.blocked=std::min(r.blocked,r.car.speed()>5.f ? 0.f : 1.5f);
        if (r.car.speed()>12.f) race.repeats=0;
        return;
    }
    r.blocked+=dt;
    // The water has it for one second, unless the way down took too long already.
    if (r.blocked<2.5f && !lost && !(sunk && r.car.waterTime>=1.f)) return;
    const V3 here=lost || sunk ? race.headway.p : r.car.p;
    const float gap=len(here-player);
    // A player who is about to reach a trapped runner gets the tag.
    if (!hunting && !sunk && !lost && gap<25.f && dot(game.player.velocity,here-player)>gap) return;
    if (!lost && int(r.blocked*8)==int((r.blocked-dt)*8)) return; // Looking around costs too much to do on every step.
    const bool urgent=sunk || lost || r.blocked>2.9f;
    race.repeats+=chaseLane(game,r,here,urgent ? 3+int(r.blocked) : 1,[&](const Spawn& lane) {
        const V3 there=lane.p-player,way=lane.p-here;
        const float far=len(there),gain=hunting ? gap-far : far-gap;
        // Stuck again right after the last time, it has to start from somewhere else.
        if ((!urgent && gain>(hunting ? 3.f : 6.f)) || len(way)<40.f*float(race.repeats)) return -1.f;
        // Another deck counts as a long way off, and so does a lane that leads a runner to the player.
        return len(way.xy())+8*std::abs(way.z)+std::max(0.f,gain)+(!hunting && dot(dir(lane.yaw),there.xy())<0 ? 10.f : 0.f);
    });
}

void recoverRival(Game& game,Race::Rival& r,float dt) {
    Race& race=game.race;
    if (race.tag()) {recoverChaser(game,r,dt);return;}
    if (r.progress.finish>0 || race.ending() || race.elapsed<r.reaction) return;
    const bool sunk=r.car.overboard;
    if (sunk) {
        // The water has it for one second, as it has the player. With no room on the road, look again in a moment.
        r.blocked=r.car.waterTime<1.f ? 0.f : r.blocked-dt;
        if (r.car.waterTime<1.f || r.blocked>0) return;
        r.blocked=.25f;
    } else {
        // Give the driver time to steer around or reverse out first. Standing counts in full, creeping less,
        // and driving wins the time back.
        const float before=r.blocked;
        r.blocked=std::max(0.f,before+dt*std::min(1.f,1.2f-.4f*r.speed));
        if (r.blocked<3.f || int(4*r.blocked)==int(4*before)) return;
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
    const float side=.5f*spec(r.car.model).width;
    const auto usable=[&](float at) {return rivalRoom(course,spec(r.car.model).bike,at);};
    const auto shared=[&](float at) {return !game.traffic.cars.empty() && !city.roads[course.at(at).road].oneWay;};
    const bool against=shared(now) && r.offset<0;
    // Whatever stands in the way, and how far ahead we may go: not past anybody except a person who stands
    // right here and holds us up. Past the next gate and others who stand only when nothing else has helped.
    struct Body {V3 p;V2 axis,half;};
    std::vector<Body> standing;
    const bool stuck=r.blocked>5.f;
    const int gate=std::min(r.progress.next+int(stuck),int(course.checkpoints.size())-1);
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
float projectDriver(const Course& c,V3 p,float low,float high,float& separation) {
    const auto& line=c.route.line;
    const int begin=std::max(0,int(std::lower_bound(c.arc.begin(),c.arc.end(),low)-c.arc.begin())-1);
    const int end=std::min(int(line.size())-1,int(std::upper_bound(c.arc.begin(),c.arc.end(),high)-c.arc.begin()));
    float best=1.e12f,result=low;
    for (int i=begin;i<end;++i) {
        const V3 a=line[i],d=line[i+1]-a;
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

void rank(Race& race) {
    const auto& driver=race.player;
    race.place=1;
    for (const auto& r:race.rivals) {
        const auto& p=r.progress;
        if (driver.finish>0 ? (p.finish>0 && p.finish<driver.finish) :
            p.finish>0 || p.distance>driver.distance) ++race.place;
    }
}

// How far beside the middle of the road a car is still on the course. Going round a gate on a narrow street counts.
float reach(const Course& c,const Hit& axis) {return c.closed() ? axis.halfWidth+5.f : std::max(12.f,axis.halfWidth+4.f);}

bool crossed(const Hit& gate,V3 from,V3 to,float reach,float& fraction) {
    const V2 forward=unit(gate.tangent.xy());
    const float a=dot((from-gate.p).xy(),forward),b=dot((to-gate.p).xy(),forward);
    if (a>0 || b<=0) return false;
    fraction=-a/(b-a);
    const V3 delta=lerp(from,to,fraction)-gate.p;
    const float aside=cross(forward,delta.xy());
    return std::abs(aside)<reach && std::abs(delta.z+std::tan(gate.bank)*aside)<3.f;
}

// Columns of the starting grid, metres to either side of the middle.
float gridColumn(const Course& course) {return course.closed() ? 3.5f : 1.46f;}

} // namespace

// Air dragged along by a car ahead lets the next one through more easily. It holds for every driver
// alike, so a pass on a fast straight starts in the wake of the car in front. Street races go without it.
float slipstream(const Game& game,const Vehicle& car) {
    const float speed2=len2(car.velocity.xy());
    if (!game.race.closed || speed2<15.f*15.f) return 0;
    const V2 along=unit(car.velocity.xy());
    float calm=0;
    const auto follow=[&](const Vehicle& lead) {
        if (&lead==&car) return;
        const V3 gap=lead.p-car.p;
        const float clear=dot(gap.xy(),along)-.5f*(spec(lead.model).length+spec(car.model).length);
        if (clear<-1.f || clear>80.f || std::abs(gap.z)>3.f || dot(lead.velocity.xy(),along)<15.f) return;
        calm=std::max(calm,smooth(1.7f+.02f*clear,.5f,std::abs(cross(along,gap.xy())))*std::exp(-std::max(0.f,clear)/30.f));
    };
    follow(game.player);
    for (std::size_t i=0;i<game.race.opponents();++i) if (game.race.rivals[i].here) follow(game.race.rivals[i].car);
    const Spec& s=spec(car.model);
    return .36f*calm*.61f*speed2*s.drag/s.mass;
}

int Game::nearbyRace() const {
    if (race.active || player.freeMotion() || player.overboard || len2(player.velocity.xy())>3.f*3.f) return -1;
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
    if (movingPin()) for (int i=0;i<int(city->courses.size());++i)
        if (city->courses[i].name==mapPin.name) return i;
    return -1;
}

Race Race::fresh() const {
    Race next;
    next.skill=skill;
    next.traffic=traffic;
    next.chaseTraffic=chaseTraffic;
    next.duration=duration;
    next.company=company;
    return next;
}

void Game::restartRace() {
    if (room.together() && race.event) roomRequest(true,false);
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
    c.brake=sat(slowing/(shape.bike ? 10.f : 12.f));

    const Hit here=city->sample(car.p,car.road);
    if (!here.valid() || speed<1) return c;
    const Road& road=city->roads[here.road];
    const float along=dot(forward,here.tangent.xy());
    // A crossing street can briefly be the nearest centerline.
    if (std::abs(along)<.7f) return c;
    const float travel=along>0 ? 1.f : -1.f,reach=8+.6f*speed;
    const float edge=std::max(0.f,road.halfWidth-.5f*shape.width-.6f);
    const float station=here.s+travel*reach,s=clamp(station,0,road.length());
    const V3 aim=road.surface(s,clamp(here.offset,-edge,edge))+road.tangent(s)*(station-s);
    const float curve=2*cross(forward,(aim-car.p).xy())/(reach*reach);
    c.steer=clamp(curve*(shape.bike ? std::max(3.f,speed*speed/Gravity) : 5+.03f*speed*speed),-1,1);
    return c;
}

void Game::startRace(bool intro) {
    if (!race.tag() && (race.course<0 || race.course>=int(city->courses.size()) ||
                        city->courses[race.course].checkpoints.empty())) return;
    if (room.together() && room.members!=1u<<room.self) {
        roomRequest(false,intro);
        return;
    }
    // Preserve setup across restarts, reset the entire simulation and split history.
    Race next=race.fresh();
    next.mode=race.mode;
    next.origin=race.origin;
    next.course=race.course;
    next.choice=race.choice;
    next.active=true;
    next.elapsed=next.ready()-(intro ? Race::Intro : 0.f);
    lineUp(std::move(next));
}

// Every car keeps its own performance, so line up the ones closest to this one's pace on the course.
std::vector<Model> Game::opponents(const Course& c,Model model) const {
    const float mine=lapSeconds(c,spec(model),handling,weather.wet);
    std::vector<std::pair<float,Model>> entries;
    for (int j=1;j<ModelCount;++j) {
        const auto other=Model((j+int(model))%ModelCount);
        if (spec(other).bike==spec(model).bike)
            entries.push_back({std::abs(lapSeconds(c,spec(other),handling,weather.wet)-mine),other});
    }
    std::sort(entries.begin(),entries.end());
    std::vector<Model> field;
    for (const auto& [gap,other]:entries) if (field.size()<race.rivals.size()) field.push_back(other);
    return field;
}

void Game::lineUp(Race next,const Spawn& box) {
    race=std::move(next);
    screen=Screen::Drive;
    selection=0;
    pauseSelection=-1;
    noticeTime=0;
    traffic.cars.clear();
    traffic.populateNearby=true;
    traffic.decisionClock=0;
    tireTrails={};
    const int id=race.course;
    const Model model=race.choice;

    if (race.tag() && race.event) {
        const auto& foe=race.rivals[race.foe];
        const Vehicle& runner=race.mode==Race::Mode::Escape ? player : foe.car;
        const bool late=race.mode==Race::Mode::Chase && foe.feed.time>=0; // The runner is on the move already.
        if (box.road>=0) setVehicle(model,box);
        race.line=startLine(*city,runner.model,late ? race.origin : Spawn{runner.p,runner.yaw,runner.road});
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
        rival.finish=(finish()+1+seed%3)%FinishCount;
        rival.reaction=.08f+.108f*(4-race.skill)+race.headStart()-race.launch();
        const auto grid=chaseGrid();
        race.line=startLine(*city,model,grid[0]);
        setVehicle(model,grid[0]);
        rival.car=spawnVehicle(model,grid[1]);
        integrateVehicle(rival.car,{},*city,FixedDt,weather.wet);
        rival.previous=rival.car;
        return;
    }

    const Course& c=city->courses[id];
    race.closed=c.closed();
    race.line=gridPoint(*city,c,0,0);
    const auto place=[](int i) {return i==Race::Field-1 ? -44.f : -4.f-9.5f*(i/2)-2.f*(i%2);};
    const auto lane=[&](int i) {return i==Race::Field-1 && !c.closed() ? 0.f : i%2 ? gridColumn(c) : -gridColumn(c);};
    race.player.distance=place(race.grid.back());
    setVehicle(model,gridPoint(*city,c,race.player.distance,lane(race.grid.back())));
    // In a room the host has already chosen.
    const auto entries=race.event ? std::vector<Model>{} : opponents(c,model);
    constexpr std::array<float,5> pace{.51f,.75f,.99f,1.22f,1.50f};
    for (int slot=0;slot<int(race.rivals.size());++slot) {
        auto& r=race.rivals[slot];
        if (r.progress.distance<=Race::OffCourse) continue; // A friend who stays where they are.
        const int i=race.grid[slot];
        const Model other=race.event ? r.car.model : entries[(id*3+i)%entries.size()];
        if (!race.event) r.finish=(id+i*3+1)%FinishCount;
        r.offset=lane(i);
        r.progress.distance=place(i);
        r.pace=pace[race.skill]*(.94f+.0085f*((id+i*5)%8));
        r.reaction=.08f+.10f*(4-race.skill)+.014f*((i*3+id)%8);
        r.car=spawnVehicle(other,gridPoint(*city,c,r.progress.distance,r.offset));
        integrateVehicle(r.car,{},*city,FixedDt,weather.wet);
        r.previous=r.car;
    }
}

void Game::exitRace() {
    Spawn entry=race.tag()?race.origin:city->courses[race.course].pad;
    if (race.event) roomQuit();
    Race next=race.fresh();
    roomRegroup(next);
    race=std::move(next);
    // Friends leaving together must not land on one another.
    if (race.company) if (const Spawn near=waypoint(entry.p.xy(),entry.road); near.road>=0) entry=near;
    traffic.cars.clear();
    screen=Screen::Drive;
    selection=0;
    traffic.populateNearby=true;
    traffic.decisionClock=0;
    setVehicle(player.model,entry);
    noticeTime=0;
}

void Game::chaseRecover() {
    const Spawn local=waypoint(player.p.xy(),player.road);
    // A viaduct overhead can be closer in plan than the street below it.
    setVehicle(player.model,local.road>=0 && std::abs(local.p.z-player.p.z)<8 ? local : lastRoad);
    race.reroute=0;
    needResetRelease=true;
}

void Game::chaseStep(float dt) {
    if (race.event) {
        raceContacts(previous.freeMotion() ? previous.body().origin : previous.p,dt);
        roomTag();
        return;
    }
    auto& rival=race.rivals[0];
    rival.previous=rival.car;
    if (adrift(*city,rival.car)) enterWater(rival.car);
    if (rival.car.overboard) advanceOverboard(rival.car,dt);
    else if (race.finished()) {
        // Both vehicles keep their solved velocity and angular impulse from
        // the contact, then pull up.
        integrateVehicle(rival.car,rollOut(rival.car),*city,dt,weather.wet);
        constrainVehicle(rival.car,*city,rival.previous.p,dt);
    } else advanceChase(dt);
    raceContacts(previous.freeMotion() ? previous.body().origin : previous.p,dt);
    if (race.finished()) return;
    recoverRival(*this,rival,dt);
    race.timedOut=!race.tagged && race.clock()>=race.limit();
    if (race.ending()) race.player.finish=clamp(race.clock(),FixedDt,race.limit());
}

void Game::raceRecover() {
    if (race.tag() || race.finished()) {chaseRecover();return;}
    const Course& course=city->courses[race.course];
    auto& progress=race.player;
    const float lapStart=float(progress.splits.size())*course.length();
    const float cleared=progress.next>0 ? course.checkpoints[progress.next-1] : 0;
    const float target=course.checkpoints[progress.next];
    // Give a missed gate room to come back into view, but never move a
    // recovering driver forward or let a reset gain a checkpoint.
    const float current=progress.distance-lapStart;
    float s=std::min({current, std::max(cleared,current-5.f),target-23.f});
    if (progress.distance<0) s=-44;
    // Never drop a stationary car sideways in the middle of a junction.
    for (const auto& turn:course.turns)
        if (s>=turn.s-9.f && s<turn.s+12.f) s=std::max(0.f,turn.s-19.f);
    for (int step=0;step<10;++step) {
        bool occupied=false;
        for (const auto& r:race.rivals)
            if (r.here && len2(course.at(s).p-r.car.p)<10*10) occupied=true;
        if (!occupied) break;
        s-=8;
    }
    progress.distance=lapStart+s;
    // On a race track wait at the bottom of the banking, out of the way of the pack.
    const Hit axis=course.at(s);
    setVehicle(player.model,gridPoint(*city,course,s,course.closed() && s>0 ? std::copysign(axis.halfWidth-2.f,axis.bank) : 0.f));
    race.missedTime=0;
    race.offCourse=false;
    needResetRelease=true;
}

void Game::raceStep(float dt) {
    if (race.tag()) { chaseStep(dt); return; }
    const Course& c=city->courses[race.course];
    const float length=c.length();
    auto& driver=race.player;
    race.splitTime=std::max(0.f,race.splitTime-dt);
    if (!player.freeMotion() && !player.overboard) player.velocity+=V3{unit(player.velocity.xy())*(slipstream(*this,player)*dt),0};
    for (auto& r:race.rivals) if (!r.remote()) r.previous=r.car;
    advanceRivals(*this,dt);
    raceContacts(previous.freeMotion() ? previous.body().origin : previous.p,dt);
    for (auto& r:race.rivals) {
        if (r.remote()) continue;
        recoverRival(*this,r,dt);
        auto& p=r.progress;
        if (p.finish>0) continue;
        const float s=p.distance-float(p.splits.size())*length;
        if (s>=c.checkpoints[p.next] && ++p.next==int(c.checkpoints.size())) {
            const float crossing=race.elapsed-clamp((s-length)/std::max(.1f,r.speed),0,dt);
            completeLap(p,c,crossing);
            if (p.finish>0 && race.event) roomFinish(int(&r-race.rivals.data()),p.finish);
        }
    }
    if (race.finished()) {
        // In a room the others are still racing.
        if (race.event) {
            driver.distance=runOut(c,player.p,driver.distance);
            rank(race);
        }
        return;
    }
    float lapStart=float(driver.splits.size())*length;
    const float next=c.checkpoints[driver.next];
    const float last=driver.next>0 ? c.checkpoints[driver.next-1] : 0;
    const Hit gate=c.at(next);
    float fraction=0;
    const bool pass=!player.overboard && !player.tumbling && crossed(gate,previous.p,player.p,reach(c,gate),fraction);
    if (pass) {
        const float clock=driver.passed=race.elapsed-(1-fraction)*dt;
        if (++driver.next==int(c.checkpoints.size())) {
            completeLap(driver,c,clock);
            race.lapStart=clock;
            race.splitTime=2.8f;
        }
        driver.distance=lapStart+next;
        race.missedTime=0;
        race.offCourse=false;
    } else {
        float distance;
        const float station=projectDriver(c,player.p,std::min(last,driver.distance-lapStart)-45.f,next+25.f,distance);
        const Hit axis=c.at(station);
        const bool missed=distance>reach(c,axis) || station>next+5.f;
        race.missedTime=missed ? race.missedTime+dt : 0.f;
        race.offCourse=race.missedTime>.35f;
        if (!missed) driver.distance=lapStart+std::min(station,next-.001f);
    }
    rank(race);
    if (race.event && driver.finish>0) roomFinish(-1,driver.finish);
}

} // namespace night

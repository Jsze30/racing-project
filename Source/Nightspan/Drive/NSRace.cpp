#include "NSGame.h"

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

void recoverRival(Game& game,Race::Rival& r,float dt) {
    Race& race=game.race;
    if (r.progress.finish>0 || race.ending() || race.elapsed<r.reaction) return;
    const bool tag=race.tag();
    const float speed=tag ? len(r.car.velocity.xy()) : r.speed;
    if (speed>3.f) {r.blocked=0;return;}
    // Give the driver time to steer around a queue or reverse out first.
    if (speed<(tag ? 1.5f : .4f)) r.blocked+=dt; // Creeping toward a gap in a jam is still progress.
    else r.blocked=std::max(0.f,r.blocked-dt);
    const float delay=tag ? 5.f : 3.f;
    if (r.blocked<delay) return;
    r.blocked=delay-.25f;
    const City& city=*game.city;
    const auto place=[&](const Spawn& spawn,float offset,float distance) {
        if (!clearForRival(game,r,spawn)) return false;
        r.car=spawnVehicle(r.car.model,spawn);
        ++r.cuts;
        integrateVehicle(r.car,{},city,FixedDt,game.weather.wet);
        r.previous=r.car;
        r.offset=offset;
        r.progress.distance=distance;
        r.speed=r.blocked=0;
        return true;
    };
    if (tag) {
        // Never let a trapped opponent disappear just before a tag.
        if (len2(r.car.p-game.player.p)<25.f*25.f) return;
        const Hit here=city.sample(r.car.p,r.car.road);
        if (!here.valid()) return;
        const Road& road=city.roads[here.road];
        const bool along=road.oneWay || dot(dir(r.car.yaw),here.tangent.xy())>=0;
        for (int i=0;i<=8;++i) {
            const float at=here.s+(along ? -1.f : 1.f)*float(i)*7.f;
            if (at<6 || at>road.length()-6) continue;
            const Spawn spawn=laneSpawn(city,here.road,at,along);
            if (len2(spawn.p-game.player.p)<25.f*25.f || !place(spawn,0,r.progress.distance)) continue;
            race.pursuit={};
            r.progress.next=0;
            race.stalled=race.reroute=0;
            return;
        }
        return;
    }
    const Course& course=city.courses[race.course];
    const float start=float(r.progress.splits.size())*course.length();
    const float now=r.progress.distance-start;
    // If the entire road is blocked, resetting at the tail of the same
    // queue just repeats the crash. Look for the first opening beyond the
    // stopped street vehicle. Never pass a moving competitor or a gate.
    const Hit here=course.at(now);
    const V2 forward=unit(here.tangent.xy());
    // The left lane of a street with traffic belongs to those who come the other way.
    const auto open=[&](float at) {return game.traffic.cars.empty() || city.roads[course.at(at).road].oneWay;};
    float obstruction=0;
    for (const auto& traffic:game.traffic.cars) {
        const V3 d=traffic.p-here.p;
        if (len2(d)>13.f*13.f || std::abs(d.z)>1.5f || traffic.speed>2.f) continue;
        const float x=dot(d.xy(),forward);
        if (x<0 || std::abs(cross(forward,d.xy()))>here.halfWidth+1.f) continue;
        obstruction=std::max(obstruction,x+traffic.halfLength()+.5f*spec(r.car.model).length+1.5f);
    }
    if (obstruction>0 && now>0) {
        float gap=std::min(120.f,course.checkpoints[r.progress.next]-now-2.f); // Past the whole queue.
        const auto stopBefore=[&](const Race::Progress& other) {
            const float lead=other.distance-r.progress.distance;
            if (lead>0) gap=std::min(gap,lead-5.f);
        };
        // A stationary player can pin a wreck across the entire street.
        // Only pass the obstruction if the landing is clear of both cars.
        const bool pinned=len2(game.player.velocity)<.25f && len2(game.player.p-here.p)<16.f*16.f;
        if (!pinned) stopBefore(race.player);
        for (const auto& other:race.rivals) stopBefore(other.progress);
        for (float step=obstruction;step<=gap;step+=2.f) {
            const float at=now+step;
            if (pinned && len2(course.at(at).p-game.player.p)<9.f*9.f) continue;
            const float lane=std::max(0.f,std::min(1.8f,course.at(at).halfWidth-.5f*spec(r.car.model).width-.35f));
            for (float offset:{lane,-lane,0.f})
                if ((offset>=0 || open(at)) && place(gridPoint(city,course,at,offset),offset,start+at)) return;
        }
    }
    // On open pavement try a different lane before backing up.
    for (int i=0;i<21;++i) {
        const float at=now-6.f*i;
        if (at<-44.f) break;
        const Hit axis=course.at(at);
        const float lane=std::max(0.f,std::min(2.25f,axis.halfWidth-.5f*spec(r.car.model).width-.35f));
        const float first=r.offset>0 ? -lane : lane;
        for (float offset:{first,-first,0.f}) {
            if ((i==0 && std::abs(offset-r.offset)<1.f) || (offset<0 && !open(at))) continue;
            if (place(gridPoint(city,course,at,offset),offset,start+at)) return;
        }
    }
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

bool crossed(const Hit& gate,V3 from,V3 to,float margin,float& fraction) {
    const V2 forward=unit(gate.tangent.xy());
    const float a=dot((from-gate.p).xy(),forward),b=dot((to-gate.p).xy(),forward);
    if (a>0 || b<=0) return false;
    fraction=-a/(b-a);
    const V3 delta=lerp(from,to,fraction)-gate.p;
    const float aside=cross(forward,delta.xy());
    return std::abs(aside)<gate.halfWidth+margin && std::abs(delta.z+std::tan(gate.bank)*aside)<3.f;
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
        const Vehicle& runner=race.mode==Race::Mode::Escape ? player : race.rivals[race.foe].car;
        setVehicle(model,box);
        race.line=startLine(*city,runner.model,{runner.p,runner.yaw,runner.road});
        for (auto& r:race.rivals) {
            if (!r.here) continue;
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
    // Every car keeps its own performance, so line up the ones closest to the
    // player's pace on this course.
    const float mine=lapSeconds(c,spec(model),handling,weather.wet);
    std::vector<std::pair<float,Model>> entries;
    for (int j=1;j<ModelCount;++j) {
        const auto other=Model((j+int(model))%ModelCount);
        if (spec(other).bike==spec(model).bike)
            entries.push_back({std::abs(lapSeconds(c,spec(other),handling,weather.wet)-mine),other});
    }
    std::sort(entries.begin(),entries.end());
    entries.resize(std::min(entries.size(),race.rivals.size()));
    constexpr std::array<float,5> pace{.51f,.75f,.99f,1.22f,1.50f};
    for (int slot=0;slot<int(race.rivals.size());++slot) {
        auto& r=race.rivals[slot];
        const int i=race.grid[slot];
        const Model other=r.remote() ? r.car.model : entries[(id*3+i)%entries.size()].second;
        if (!r.remote()) r.finish=(id+i*3+1)%FinishCount;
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
    if (race.finished()) {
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
    if (!race.event || !room.guest()) advanceRivals(*this,dt); // The host drives them for everyone.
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
    // The apron and the run-off count as well on a race track.
    const bool pass=!player.overboard && !player.tumbling && crossed(gate,previous.p,player.p,race.closed ? 5.f : .8f,fraction);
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
        const bool missed=distance>axis.halfWidth+4.f || station>next+5.f;
        race.missedTime=missed ? race.missedTime+dt : 0.f;
        race.offCourse=race.missedTime>.35f;
        if (!missed) driver.distance=lapStart+std::min(station,next-.001f);
    }
    rank(race);
    if (race.event && driver.finish>0) roomFinish(-1,driver.finish);
}

} // namespace night

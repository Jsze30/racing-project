#include "NSGame.h"

namespace night {
namespace {

Spawn gridPoint(const City& city,const Course& course,float station,float offset) {
    const Hit axis=course.at(station);
    V3 p=axis.p+V3{right(unit(axis.tangent.xy()))*offset,0};
    const Hit surface=city.sample(p,axis.road);
    if (surface.valid() && std::abs(surface.groundZ-p.z)<2.f) p.z=surface.groundZ;
    return {p,heading(axis.tangent.xy()),axis.road};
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

bool crossed(const Hit& gate,V3 from,V3 to,float& fraction) {
    const V2 forward=unit(gate.tangent.xy());
    const float a=dot((from-gate.p).xy(),forward),b=dot((to-gate.p).xy(),forward);
    if (a>0 || b<=0) return false;
    fraction=-a/(b-a);
    const V3 delta=lerp(from,to,fraction)-gate.p;
    return std::abs(cross(forward,delta.xy()))<gate.halfWidth+.8f && std::abs(delta.z)<3.f;
}

} // namespace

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

void Game::startRace() {
    if (!race.tag() && (race.course<0 || race.course>=int(city->courses.size()) ||
                        city->courses[race.course].checkpoints.empty())) return;
    // Preserve setup across restarts, reset the entire simulation and split history.
    Race next;
    next.mode=race.mode;
    next.duration=race.duration;
    next.origin=race.origin;
    next.skill=race.skill;
    next.traffic=race.traffic;
    next.course=race.course;
    next.choice=race.choice;
    next.active=true;
    next.elapsed=-3;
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

    // Build one category-specific field for both modes. On a short roster
    // the player's model is the last one repeated.
    std::vector<Model> entries;
    for (int j=1;j<ModelCount;++j) {
        const auto other=Model((j+int(model))%ModelCount);
        if (spec(other).bike==spec(model).bike) entries.push_back(other);
    }
    if (race.tag()) {
        auto& rival=race.rivals[0];
        const int seed=std::max(0,race.origin.road)+race.skill;
        rival.car.model=entries.empty() ? model : entries[seed%entries.size()];
        rival.finish=(finish()+1+seed%3)%FinishCount;
        rival.reaction=.08f+.108f*(4-race.skill);
        setVehicle(model,race.origin);
        rival.car=spawnVehicle(rival.car.model,chaseStart());
        integrateVehicle(rival.car,{},*city,FixedDt,weather.wet);
        rival.previous=rival.car;
        return;
    }

    const Course& c=city->courses[id];
    race.player.distance=-44.f;
    setVehicle(model,gridPoint(*city,c,race.player.distance,0));
    entries.push_back(model);
    constexpr std::array<float,5> pace{.51f,.75f,.99f,1.22f,1.50f};
    for (int i=0;i<int(race.rivals.size());++i) {
        auto& r=race.rivals[i];
        const Model other=entries[(id*3+i)%entries.size()];
        r.finish=(id+i*3+1)%FinishCount;
        if (other==model && r.finish==finish()) r.finish=(r.finish+1)%FinishCount;
        r.offset=i%2 ? 1.46f : -1.46f;
        r.progress.distance=-4.f-9.5f*(i/2)-2.f*(i%2);
        r.pace=pace[race.skill]*(.94f+.0085f*((id+i*5)%8));
        r.reaction=.08f+.10f*(4-race.skill)+.014f*((i*3+id)%8);
        r.car=spawnVehicle(other,gridPoint(*city,c,r.progress.distance,r.offset));
        integrateVehicle(r.car,{},*city,FixedDt,weather.wet);
        r.previous=r.car;
    }
}

void Game::exitRace() {
    const Spawn entry=race.tag()?race.origin:city->courses[race.course].pad;
    Race next;
    next.skill=race.skill;
    next.traffic=race.traffic;
    next.duration=race.duration;
    race=std::move(next);
    traffic.cars.clear();
    screen=Screen::Drive;
    selection=0;
    traffic.populateNearby=true;
    traffic.decisionClock=0;
    setVehicle(player.model,entry);
    noticeTime=0;
}

void Game::chaseRecover() {
    if (race.ending()) return;
    const Spawn local=waypoint(player.p.xy(),player.road);
    setVehicle(player.model,local.road>=0 ? local : lastRoad);
    race.reroute=0;
    needResetRelease=true;
}

void Game::chaseStep(float dt) {
    auto& rival=race.rivals[0];
    rival.previous=rival.car;
    if (race.ending()) {
        // Do not cut away at first contact. Both vehicles keep their solved
        // velocity and angular impulse while the driver releases the pedals.
        integrateVehicle(rival.car,{},*city,dt,weather.wet);
        constrainVehicle(rival.car,*city,rival.previous.p,dt);
    } else advanceChase(dt);
    raceContacts(previous.freeMotion() ? previous.body().origin : previous.p,dt);
    if (!race.tagged && race.elapsed>=race.limit()) {
        race.elapsed=race.limit();
        race.timedOut=true;
    }
    if (!race.ending()) return;
    race.resultDelay+=dt;
    if (race.resultDelay<(race.tagged ? 1.35f : .38f)) return;
    race.player.finish=std::max(FixedDt,race.elapsed);
    screen=Screen::Race;
    selection=0;
    filtered={};
}

void Game::raceRecover() {
    if (race.tag()) {chaseRecover();return;}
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
            if (len2(course.at(s).p-r.car.p)<10*10) occupied=true;
        if (!occupied) break;
        s-=8;
    }
    progress.distance=lapStart+s;
    setVehicle(player.model,gridPoint(*city,course,s,0));
    race.missedTime=0;
    race.wrongWay=race.offCourse=false;
    needResetRelease=true;
}

void Game::raceStep(float dt) {
    if (race.tag()) { chaseStep(dt); return; }
    const Course& c=city->courses[race.course];
    const float length=c.length();
    auto& driver=race.player;
    race.splitTime=std::max(0.f,race.splitTime-dt);
    for (auto& r:race.rivals) r.previous=r.car;
    advanceRivals(*this,dt);
    raceContacts(previous.freeMotion() ? previous.body().origin : previous.p,dt);
    for (auto& r:race.rivals) {
        auto& p=r.progress;
        if (p.finish>0) continue;
        const float s=p.distance-float(p.splits.size())*length;
        if (s>=c.checkpoints[p.next] && ++p.next==int(c.checkpoints.size())) {
            const float crossing=race.elapsed-clamp((s-length)/std::max(.1f,r.speed),0,dt);
            completeLap(p,c,crossing);
        }
    }
    float lapStart=float(driver.splits.size())*length;
    const float next=c.checkpoints[driver.next];
    const float last=driver.next>0 ? c.checkpoints[driver.next-1] : 0;
    const Hit gate=c.at(next);
    float fraction=0;
    const bool pass=!player.overboard && !player.tumbling && crossed(gate,previous.p,player.p,fraction);
    if (pass) {
        if (++driver.next==int(c.checkpoints.size())) {
            const float clock=race.elapsed-(1-fraction)*dt;
            completeLap(driver,c,clock);
            race.lapStart=clock;
            race.splitTime=2.8f;
        }
        driver.distance=lapStart+next;
        race.missedTime=0;
        race.wrongWay=race.offCourse=false;
    } else {
        float distance;
        const float station=projectDriver(c,player.p,std::min(last,driver.distance-lapStart)-45.f,next+25.f,distance);
        const Hit axis=c.at(station);
        const bool missed=distance>axis.halfWidth+4.f || station>next+5.f;
        race.missedTime=missed ? race.missedTime+dt : 0.f;
        race.offCourse=race.missedTime>.35f;
        race.wrongWay=dot(axis.tangent.xy(),player.velocity.xy())<-3.f;
        if (!missed) driver.distance=lapStart+std::min(station,next-.001f);
    }
    race.place=1;
    for (const auto& r:race.rivals) {
        const auto& p=r.progress;
        if (driver.finish>0 ? (p.finish>0 && p.finish<driver.finish) :
            p.finish>0 || p.distance>driver.distance) ++race.place;
    }
    if (driver.finish>0) {
        race.elapsed=driver.finish;
        screen=Screen::Race;
        selection=0;
        filtered={};
    }
}

} // namespace night

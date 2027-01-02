#include "NSGame.h"

namespace night {

Course craftCourse(std::string_view name,std::string_view story,int rating,int laps,float pursuit,
                   std::initializer_list<std::tuple<V3,float,float,float>> gates) {
    Course course;
    course.name=name;
    course.story=story;
    course.rating=rating;
    course.laps=laps;
    course.pursuit=pursuit;
    auto& path=course.route;
    for (const auto& [p,width,clearance,pace]:gates) {
        if (!path.line.empty()) {
            path.distance+=len(p-path.line.back());
            course.checkpoints.push_back(path.distance);
        }
        path.line.push_back(p);
        path.roads.push_back(-1); // Course::at also serves the briefing map.
        course.bank.push_back(0);
        course.arc.push_back(path.distance);
        course.width.push_back(width);
        course.clearance.push_back(clearance);
        course.pace.push_back(pace);
    }
    course.circuit=len2(path.line.front()-path.line.back())<.01f;
    course.pad={path.line[0],heading((path.line[1]-path.line[0]).xy())};
    return course;
}

namespace {
template<void Build(std::vector<Course>&)>
std::span<const Course> coursesFor() {
    static const auto courses=[] {
        std::vector<Course> list;
        Build(list);
        return list;
    }();
    return courses;
}

bool taggedBoat(const Boat& hunter,const Boat& runner) {
    // The bow can catch a stern or come up alongside. Allow for the whole
    // waterline of long boats without giving their beam the same reach.
    const auto& a=hullOf(hunter.vessel);
    const auto& b=hullOf(runner.vessel);
    const V2 bow=hunter.p.xy()+dir(hunter.yaw)*std::max(0.f,a.bow-a.halfBeam);
    const V2 axis=dir(runner.yaw);
    const V2 gap=bow-runner.p.xy();
    const float along=clamp(dot(gap,axis),-std::max(0.f,b.stern-b.halfBeam),std::max(0.f,b.bow-b.halfBeam));
    const float reach=a.halfBeam+b.halfBeam+2.5f;
    return !hunter.capsized && std::abs(hunter.p.z-runner.p.z)<reach && len2(gap-axis*along)<=reach*reach;
}

void finishCraft(Game& game,float time) {
    Race& race=game.race;
    race.player.finish=std::max(FixedDt,time);
    if (race.timedOut) return;
    race.record=race.best<=0 || race.player.finish<race.best;
    if (race.record) game.records.scored(game.craftRecord(),race.skill,race.player.finish,true);
    if (race.won()) game.records.won(*race.craft,race.skill);
    if (race.record) game.moment(Moment::Best,race.player.finish);
}
} // namespace

std::span<const Course> Game::craftCourses() const {
    if (skipper.active) return coursesFor<boatCourses>();
    if (!pilot.active || !skyport::flyable(pilot.plane.craft)) return {};
    if (!skyport::RotorcraftEnabled && skyport::rotorcraft(pilot.plane.craft)) return {};
    if (skyport::drone(pilot.plane.craft)) return coursesFor<droneCourses>();
    if (skyport::helicopter(pilot.plane.craft)) return coursesFor<helicopterCourses>();
    return coursesFor<planeCourses>();
}

std::span<const Course> Game::mapCourses() const {
    return mode()==Mode::Road ? std::span<const Course>(city->courses) : craftCourses();
}

std::string Game::craftRecord() const {
    const auto name=pilot.active ? skyport::airframe(pilot.plane.craft).name : hullOf(skipper.boat.vessel).name;
    return std::string(race.craft->name)+(race.solo() ? " Solo " : " ")+std::string(name);
}

V3 craftGateNormal(const Course& course,int index) {
    const auto& line=course.route.line;
    const int last=int(line.size())-1;
    const V3 incoming=unit(line[index]-line[index-1]);
    if (index==last && !course.circuit) return incoming;
    const V3 outgoing=unit(line[index==last ? 1 : index+1]-line[index]);
    return unit(incoming+outgoing,incoming);
}

V2 Game::craftGateSize(int index) const {
    const Course& c=*race.craft;
    const float factor=race.solo() ? 1.f : 1.16f-.08f*std::min(4.f,4.f/3.f*float(race.skill));
    if (skipper.active) return {std::max(c.width[index]*factor,1.35f*hullOf(skipper.boat.vessel).halfBeam+2),0};
    const auto& type=skyport::airframe(pilot.plane.craft);
    return {std::max(c.width[index]*factor,1.16f*type.halfSpan+1),
            std::max(c.clearance[index]*factor,1.12f*type.height+1)};
}

V3 Game::craftTarget() const {
    const auto& c=*race.craft;
    const auto& other=race.rivals[0];
    if (race.tag()) return pilot.active ? other.pilot.plane.p : other.skipper.boat.p;
    return c.route.line[race.finished() ? int(c.checkpoints.size()) : 1+race.player.next%int(c.checkpoints.size())];
}

void Game::positionCraft(int course,int index,bool fresh) {
    const auto courses=craftCourses();
    if (course<0 || course>=int(courses.size())) return;
    const Course& c=courses[course];
    if (index<0 || index>=int(c.route.line.size())-1 || index>=int(c.pace.size())) return;
    const V3 p=c.route.line[index];
    const V2 forward=unit((c.route.line[index+1]-p).xy());
    const float yaw=heading(forward);
    if (pilot.active) {
        const auto craft=pilot.plane.craft;
        const auto livery=pilot.plane.livery;
        const float charge=pilot.nitro;
        pilot={};
        pilot.active=true;
        pilot.grounded=false;
        pilot.aloft=21;
        if (!fresh || !race.active) pilot.nitro=charge;
        auto& f=pilot.plane;
        f.craft=craft;
        f.livery=livery;
        f.stage=Airfield::Stage::Away;
        f.stow=1;
        f.p=p;
        f.yaw=yaw;
        const auto& type=skyport::airframe(craft);
        const bool rotor=skyport::rotorcraft(craft);
        const float pace=c.pace[index];
        f.speed=rotor ? std::min(.20f*type.top,.60f*pace) :
            std::max(1.48f*type.rotate,std::min(.42f*type.top,.85f*pace));
        if (!race.active) {
            pilot.startPad=course;
            if (rotor) f.speed=0;
        } else if (fresh && race.tag()) {
            // Approach in the next lane, with the runner already visible.
            // A burst straight ahead should need at least one correction.
            const float span=type.halfSpan*(rotor && !skyport::drone(craft) ? .46f : 1.1f);
            const float angle=radians(3.f+1.4f*std::min(4.f,4.f/3.f*float(race.skill))+.75f*(c.rating-1));
            const float stagger=std::min(.72f*c.width[0],span+1.4f*f.speed*std::tan(angle));
            f.p-=V3{right(forward)*stagger,0};
        }
        // On recovery enter a climb or a dive already following its slope.
        // Launches stay trimmed level so the sight is steady at the start.
        const V3 along=fresh || rotor ? V3{forward,0} : unit(c.route.line[index+1]-p);
        f.velocity=along*f.speed;
        f.tilt=rotor ? 1.5f : 0.f;
        f.pitch=rotor ? 0.f : cruisePitch(craft,f.speed,p.z)+std::asin(along.z);
        f.power=rotor ? .5f : .4f;
    } else {
        const auto& old=skipper.boat;
        Boat boat{.vessel=old.vessel,.livery=old.livery,.p={p.xy(),sea.at(p.xy()).z},.yaw=yaw};
        if (!fresh || !race.active) boat.nitro=old.nitro;
        skipper={};
        skipper.active=true;
        skipper.boat=boat;
        skipper.clear.fill({boat.p,yaw});
    }
    ++room.cuts;
    gun.flash=gun.hit=gun.cooldown=0;
    departing=false;
    cutToCraft();
}

void Game::startCraftRace(bool intro) {
    // Each family numbers its courses from zero. A stale briefing can have a valid index in another family.
    const auto courses=craftCourses();
    if (race.course<0 || race.course>=int(courses.size()) || race.craft!=&courses[race.course]) return;
    if (!race.active) {
        returnPilot=pilot;
        returnSkipper=skipper;
    }
    Race next=race.anew();
    next.company=0;
    next.friends=0;
    next.active=true;
    next.again=!intro;
    next.elapsed=next.ready();
    next.line=next.craft->pad;
    next.pack=next.solo() ? 0 : next.tag() ? 1 : 3;
    next.place=next.called=1+next.pack;
    race=std::move(next);
    race.best=records.score(craftRecord(),race.skill);
    screen=Screen::Drive;
    pauseSelection=eventSelection=eventParent=-1;
    selection=0;
    moments={};
    accumulator=noticeTime=0;
    positionCraft(race.course,0,true);
    lineUpCraftRivals();
}

void Game::leaveCraftRace() {
    Race next=race.fresh();
    roomRegroup(next);
    race=std::move(next);
    pilot=std::exchange(returnPilot,{});
    skipper=std::exchange(returnSkipper,{});
    if (pilot.active && !skyport::RotorcraftEnabled && skyport::rotorcraft(pilot.plane.craft)) pilot={};
    screen=Screen::Drive;
    selection=0;
    pauseSelection=eventSelection=eventParent=-1;
    noticeTime=0;
    accumulator=0;
    gun.flash=gun.hit=gun.cooldown=0;
    ++room.cuts;
    cutToCraft();
}

void Game::recoverCraft() {
    const auto courses=craftCourses();
    if (race.course<0 || race.course>=int(courses.size()) || race.craft!=&courses[race.course]) return;
    const Course& c=*race.craft;
    const int count=int(c.checkpoints.size());
    if (count<=0 || count>=int(c.route.line.size())) return;
    int index=race.player.next%count;
    if (race.tag()) {
        // Rejoin the loop near the crash, never teleport to the runner.
        for (int i=1;i<count;++i)
            if (len2(c.route.line[i]-player.p)<len2(c.route.line[index]-player.p)) index=i;
    }
    race.missedTime=0;
    race.offCourse=false;
    positionCraft(race.course,index,false);
    needResetRelease=true;
}

bool Game::craftCountdown(float dt) {
    // The player's time is locked at the line. Keep the others racing
    // through the results so their splits reflect when they actually finish.
    const bool done=race.finished();
    const bool running=!done || (!race.tag() && std::ranges::any_of(race.rivals,[](const Race::Rival& r) {
        return r.racing() && !r.progress.finish;
    }));
    const float was=race.elapsed;
    if (running) {
        const double now=race.elapsed+race.elapsedRest+(loading && was<0 ? 0. : dt);
        race.elapsed=float(now);
        race.elapsedRest=now-race.elapsed;
    }
    if (done || race.elapsed<0) {
        // Keep every rotor turning while the grid holds for the start.
        const auto idle=[dt](Airfield::Pilot& waiting) {
            if (!waiting.active) return;
            auto& f=waiting.plane;
            f.spin=wrapAngle(f.spin+propSpeed(f.craft,propPower(f))*dt);
        };
        if (done && (running || (race.tagged && pilot.active))) {
            moveCraftRivals(dt);
            if (skipper.active) friendWakes();
        } else {
            for (int i=0;i<race.pack;++i) {
                auto& r=race.rivals[i];
                r.pilot.last=r.pilot.plane;
                r.skipper.last=r.skipper.boat;
                idle(r.pilot);
            }
        }
        // A view change takes effect while the grid is still holding the craft.
        if (!done && rig.cut) {
            if (pilot.active) rig.followPlane(pilot.plane,*city,{},Screen::Drive,lastView,0,aspect,&pilot);
            else rig.followBoat(skipper.boat,*city,sea,{},Screen::Drive,lastView,0);
        }
        craftIdle();
        idle(pilot);
        return true;
    }
    if (was<0) moment(Moment::Start);
    return false;
}

void Game::craftProgress(float dt) {
    moveCraftRivals(dt);
    if (race.tag()) {
        const auto& runner=race.rivals[0];
        race.tagged=pilot.active ? runner.pilot.plane.damage>=1 : taggedBoat(skipper.boat,runner.skipper.boat);
        race.timedOut=!race.tagged && race.elapsed>=race.limit();
        if (race.ending()) finishCraft(*this,std::min(race.elapsed,race.limit()));
        return;
    }
    const Course& c=*race.craft;
    auto& run=race.player;
    const int count=int(c.checkpoints.size()),lap=run.next/count,index=1+run.next%count;
    const V3 gate=c.route.line[index],start=c.route.line[index-1];
    const V3 normal=craftGateNormal(c,index);
    const float from=dot(previous.p-gate,normal),to=dot(player.p-gate,normal);
    float clock=0;
    // Score the intersection of the swept path with the same ellipse as the
    // illuminated ring. A fast jet can travel several metres in one tick.
    if (from<=0 && to>0 && pilot.impact<=0 && !skipper.boat.capsized) {
        const float t=from/(from-to);
        const V3 crossing=lerp(previous.p,player.p,t)-gate;
        const V3 side=unit(cross(Up,normal),V3{0,1,0});
        const V2 size=craftGateSize(index);
        const float x=dot(crossing,side)/size.x,y=skipper.active ? 0.f : dot(crossing,cross(normal,side))/size.y;
        if (x*x+y*y<=1) {
            clock=std::max(dt,race.elapsed-(1-t)*dt);
            run.passed=race.elapsed;
            ++run.next;
            race.missedTime=0;
            race.offCourse=false;
            moment(Moment::Split);
            if (index==count) {
                run.splits.push_back(clock-race.lapStart);
                race.lapStart=clock;
            }
        }
    }
    if (!clock && to>0 && pilot.impact<=0) {
        // A clean return through the gate is possible. A fly-by never grants
        // progress, and the clock runs throughout the trip back to the line.
        race.offCourse=true;
        race.missedTime+=dt;
        if (race.missedTime>1.6f) recoverCraft();
    } else {
        race.offCourse=false;
        race.missedTime=0;
    }
    const float segment=c.arc[index]-c.arc[index-1];
    const float along=clock ? segment : clamp(dot(player.p-start,unit(gate-start)),0.f,segment-.01f);
    run.distance=lap*c.length()+c.arc[index-1]+along;
    race.place=1;
    for (int i=0;i<race.pack;++i) {
        const auto& opponent=race.rivals[i].progress;
        if (opponent.finish>0 ? !clock || index!=count || lap+1<c.laps || opponent.finish<clock :
            opponent.distance>run.distance) ++race.place;
    }
    raceMoments(dt);
    if (clock && index==count && lap+1==c.laps) finishCraft(*this,clock);
}
} // namespace night

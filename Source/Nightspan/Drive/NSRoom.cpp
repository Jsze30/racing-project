#include "NSGame.h"
#include <bit>
#include <cctype>
#include <cstring>

// Friends in the same city. Each Mac drives its own car and tells the others
// where it is. The host also drives the computer rivals and referees events.
// Everything received is untrusted until it has been checked here.
namespace night {
namespace {

using Driver=Race::Rival::Driver;
using Feed=Race::Rival::Feed;
using Mode=Race::Mode;

enum class Kind : std::uint8_t {
    Cars=1, // Everyone, unreliable: where the cars this Mac drives are.
    World,  // Host, unreliable: time of day, weather, signals, planes and airships.
    Break,  // Everyone: street furniture that was knocked over.
    Ask,    // Guest to host: start an event.
    Start,  // Host: an event for everyone.
    Finish, // Everyone: a car this Mac drives is across the line.
    Tag,    // Hunter to host.
    Verdict,// Host: how a Chase ended.
    Quit,   // Everyone: left the event.
    Traffic // Reserved for the host's street traffic.
};
enum class Outcome : std::uint8_t { Tagged=1, TimedOut, Abandoned };

constexpr double StateInterval=1./30, WorldInterval=.5;
constexpr double GridTime=5;        // From the start message to GO without the opening shots, enough to load the grid.
constexpr double TagGrace=.8;       // A tag made in time may arrive this much after the limit.
constexpr double Solid=.5, Shown=1.5; // Seconds of silence before a car can't be hit, then vanishes.
constexpr float Trust=.9f, Fade=.25f; // Predict this far in full, then coast to a stop.
constexpr float Push=.3f, Ease=.2f; // Nobody brakes or turns the same way for much longer than this.
constexpr float MapLimit=8000, SpeedLimit=160, OffCourse=Race::OffCourse;

// Every Mac that can run the game is little endian.
static_assert(std::endian::native==std::endian::little);

struct Writer {
    std::vector<std::uint8_t> bytes;
    explicit Writer(Kind kind) {put(kind);}
    template<class T> void put(T value) {
        static_assert(std::is_trivially_copyable_v<T> && !std::is_class_v<T>);
        const auto at=bytes.size();
        bytes.resize(at+sizeof(T));
        std::memcpy(bytes.data()+at,&value,sizeof(T));
    }
    template<class T> void pack(float value,float scale) {
        using Limit=std::numeric_limits<T>;
        put(T(std::lround(clamp(value*scale,float(Limit::min()),float(Limit::max())))));
    }
    void put(V3 p) {put(p.x);put(p.y);put(p.z);}
    void put(const Spawn& s) {put(s.p);put(s.yaw);put(std::int16_t(s.road));}
};

// The ground far from every road takes a search of the whole city to find, on every step.
bool reachable(const City& city,V3 p) {
    if (std::max(std::abs(p.x),std::abs(p.y))>=MapLimit || p.z<=-60 || p.z>=300) return false;
    const int cx=cellCoord(p.x),cy=cellCoord(p.y);
    for (int y=cy-4;y<=cy+4;++y) for (int x=cx-4;x<=cx+4;++x) if (city.nearby.contains(cellKey(x,y))) return true;
    return false;
}

struct Reader {
    std::span<const std::uint8_t> bytes;
    bool good=true;
    template<class T> T get() {
        T value{};
        if (bytes.size()<sizeof(T)) {good=false;bytes={};return value;}
        std::memcpy(&value,bytes.data(),sizeof(T));
        bytes=bytes.subspan(sizeof(T));
        if constexpr (std::is_floating_point_v<T>) if (!std::isfinite(value)) {good=false;value=0;}
        return value;
    }
    template<class T> float unpack(float scale) {return float(get<T>())/scale;}
    int below(int count) {
        const int value=get<std::uint8_t>();
        if (value<count) return value;
        good=false;
        return 0;
    }
    V3 point(const City& city) {
        V3 p;
        p.x=get<float>();p.y=get<float>();p.z=get<float>();
        if (reachable(city,p)) return p;
        good=false;
        return {};
    }
    Spawn spawn(const City& city) {
        Spawn s;
        s.p=point(city);
        s.yaw=wrapAngle(get<float>());
        s.road=get<std::int16_t>();
        if (s.road<0 || s.road>=int(city.roads.size())) {good=false;s.road=0;}
        return s;
    }
    bool done() const {return good && bytes.empty();}
};

void post(Room& room,std::uint8_t to,bool reliable,Writer&& message) {
    room.outbox.push_back({to,reliable,std::move(message.bytes)});
}

constexpr float AngleScale=32767/Pi, SpinScale=1000, SpeedScale=100, HeaveScale=300,
                AccelScale=1.8f, SteerScale=10000, TravelScale=1000;
enum Flag : std::uint8_t { Braking=1, Handbrake=2, Loose=4, Tumbling=8, Water=16, Menu=32 };

struct CarState {
    int model=0,paint=0,flags=0,gear=1,road=-1;
    std::uint8_t cuts=0;
    V3 p{},velocity{},spin{};
    float yaw=0,pitch=0,roll=0,heave=0,along=0,across=0,steer=0,throttle=0,brake=0,rpm=0,distance=0;
    std::array<float,4> travel{};
};

void writeCar(Writer& out,int entrant,const Vehicle& v,int paint,std::uint8_t cuts,V2 push,V2 held,float distance,bool handbrake,bool menu) {
    int flags=0;
    if (v.braking) flags|=Braking;
    if (handbrake) flags|=Handbrake;
    if (v.freeMotion()) flags|=Loose;
    if (v.tumbling) flags|=Tumbling;
    if (v.overboard) flags|=Water;
    if (menu) flags|=Menu;
    out.put(std::uint8_t(entrant));
    out.put(std::uint8_t(v.model));
    out.put(std::uint8_t(paint));
    out.put(std::uint8_t(flags));
    out.put(cuts);
    out.put(std::int8_t(v.gear));
    out.put(std::int16_t(v.road));
    out.put(v.p);
    out.pack<std::int16_t>(v.heave,HeaveScale);
    out.pack<std::int16_t>(v.velocity.x+held.x,SpeedScale);
    out.pack<std::int16_t>(v.velocity.y+held.y,SpeedScale);
    out.pack<std::int16_t>(v.velocity.z+(v.freeMotion() ? v.heaveRate : 0.f),SpeedScale);
    for (float angle:{v.yaw,v.pitch,v.roll}) out.pack<std::int16_t>(wrapAngle(angle),AngleScale);
    const V3 spin=spinOf(v);
    for (float rate:{spin.x,spin.y,spin.z}) out.pack<std::int16_t>(rate,SpinScale);
    out.pack<std::int8_t>(push.x,AccelScale);
    out.pack<std::int8_t>(push.y,AccelScale);
    out.pack<std::int16_t>(v.steerAngle,SteerScale);
    out.pack<std::uint8_t>(v.accelDemand,255);
    out.pack<std::uint8_t>(v.brakeDemand,255);
    out.pack<std::uint16_t>(v.rpm,1);
    for (const Wheel& wheel:v.wheels) out.pack<std::int8_t>(wheel.travel,TravelScale);
    out.put(distance);
}

CarState readCar(Reader& in,const City& city) {
    CarState c;
    c.model=in.below(ModelCount);
    c.paint=in.below(FinishCount);
    c.flags=in.get<std::uint8_t>();
    c.cuts=in.get<std::uint8_t>();
    c.gear=in.get<std::int8_t>();
    c.road=in.get<std::int16_t>();
    c.p=in.point(city);
    c.heave=clamp(in.unpack<std::int16_t>(HeaveScale),-20,100);
    for (float* v:{&c.velocity.x,&c.velocity.y,&c.velocity.z}) *v=in.unpack<std::int16_t>(SpeedScale);
    c.velocity*=std::min(1.f,SpeedLimit/std::max(1.f,len(c.velocity)));
    for (float* angle:{&c.yaw,&c.pitch,&c.roll}) *angle=in.unpack<std::int16_t>(AngleScale);
    for (float* rate:{&c.spin.x,&c.spin.y,&c.spin.z}) *rate=in.unpack<std::int16_t>(SpinScale);
    c.spin*=std::min(1.f,12.f/std::max(1.f,len(c.spin)));
    c.along=in.unpack<std::int8_t>(AccelScale);
    c.across=in.unpack<std::int8_t>(AccelScale);
    c.steer=clamp(in.unpack<std::int16_t>(SteerScale),-1,1);
    c.throttle=in.unpack<std::uint8_t>(255);
    c.brake=in.unpack<std::uint8_t>(255);
    c.rpm=std::min(in.unpack<std::uint16_t>(1),1.1f*spec(Model(c.model)).redline);
    for (float& travel:c.travel) travel=in.unpack<std::int8_t>(TravelScale);
    c.distance=clamp(in.get<float>(),OffCourse,1.e6f);
    if (c.road<-1 || c.road>=int(city.roads.size()) || std::abs(c.gear)>9) in.good=false;
    return c;
}

// Along the path and across it, from the change in velocity since the last state.
V2 pathPush(const Vehicle& v,V2 before,double seconds) {
    if (seconds<=.004 || seconds>.2) return {};
    const V2 way=unit(v.velocity.xy(),dir(v.yaw)),push=(v.velocity.xy()-before)/float(seconds);
    const V2 pull{dot(push,way),cross(way,push)};
    // A knock is over by the time it is read. Don't carry it on. The Speedway's banking alone holds a fast car at 5 g.
    return std::abs(pull.x)>45.f || std::abs(pull.y)>70.f ? V2{} : pull;
}

// A contact can hold a car back without changing its velocity. Two cars that
// are holding each other up would otherwise both be expected to drive on.
V2 heldUp(const Vehicle& v,V3 place,V2 before,double seconds) {
    if (seconds<=.004 || seconds>.2) return {};
    const V2 off=(v.p-place).xy()-(v.velocity.xy()+before)*(.5f*float(seconds));
    const V2 way=unit(v.velocity.xy());
    return len2(off)<4.f ? way*-clamp(-dot(off,way)/float(seconds),0.f,len(v.velocity.xy())) : V2{};
}

// Carry a car on along its bend, up and down the road, or through the air. A negative step takes it back.
void carry(const City& city,Feed& f,int& on,float dt,float push=1) {
    if (f.loose) {
        f.p+=f.velocity*dt-Up*(.5f*Gravity*dt*dt);
        f.velocity.z-=Gravity*dt;
        if (f.velocity.z<0) {
            const float under=city.driveHeight(f.p,city.sample(f.p,on))-f.p.z;
            if (under>0 && under<1.5f) {
                f.p.z+=under;
                f.drift.z-=under+f.velocity.z*dt;
                f.driftRate.z+=std::max(f.velocity.z,-3.f);
                f.velocity.z=0;
            }
        }
    } else {
        const V2 before=f.velocity.xy();
        const float speed=len(before);
        V2 after=before;
        if (speed>.05f) {
            const float turn=clamp(f.across*push/std::max(speed,4.f),-2.5f,2.5f)*dt;
            after=rotate(before*(std::max(0.f,speed+f.along*push*dt)/speed),turn);
        }
        f.velocity={after,f.velocity.z};
        f.p+=V3{(before+after)*.5f,f.velocity.z}*dt;
        V2 slope{};
        const Hit hit=city.sample(f.p,on);
        const float ground=city.driveHeight(f.p,hit,&slope),step=ground-f.p.z;
        // Anything steeper than a ramp is the edge of another surface.
        if (std::abs(step)<.05f+.4f*len(after)*std::abs(dt)) {
            f.p.z=ground;
            // The body follows a kerb or a change of grade as softly as on its own springs.
            const float climb=clamp(dot(slope,after),-.6f*speed,.6f*speed);
            f.drift.z-=step-(climb-f.velocity.z)*dt;
            f.driftRate.z-=climb-f.velocity.z;
            f.velocity.z=climb;
            if (hit.valid() && std::abs(hit.groundZ-ground)<1.f) on=hit.road;
        } else if (step<0) f.velocity.z-=Gravity*dt;
    }
    turnBody(f.axes,f.spin*(push*dt));
}

// The longer the silence, the less a guess is worth.
float trust(float age) {return age<Trust ? 1.f : std::exp((Trust-age)/Fade);}
float pushing(float age) {return age<Push ? 1.f : std::exp((Push-age)/Ease);}

Frame bodyAxes(const Vehicle& v) {
    Frame f=v.body();
    f.origin={};
    return f;
}

// The turn from one frame to another, as an axis times its angle.
V3 between(const Frame& from,const Frame& to) {
    const V3 turn=(cross(from.x,to.x)+cross(from.y,to.y)+cross(from.z,to.z))*.5f;
    const float sine=len(turn),cosine=.5f*(dot(from.x,to.x)+dot(from.y,to.y)+dot(from.z,to.z)-1);
    if (sine>1.e-3f) return turn*(std::atan2(sine,cosine)/sine);
    return cosine>0 ? turn : V3{0,0,Pi};
}

V3 bodyOrigin(const Feed& f) {return f.loose ? f.p : f.p+Up*f.heave;}

// Write the carried state, with what is left of the correction, into the car everyone sees and hits.
void dress(Race::Rival& r,float dt) {
    Feed& f=r.feed;
    Vehicle& car=r.car;
    const Spec& s=spec(car.model);
    Frame axes=f.axes;
    turnBody(axes,f.twist);
    const V3 at=f.p+f.drift;
    car.p=f.loose ? at : V3{at.xy(),f.p.z};
    car.heave=f.loose ? 0.f : f.heave+f.drift.z;
    car.velocity=f.loose ? f.velocity : V3{f.velocity.xy(),0};
    car.heaveRate=0;
    storeAxes(car,axes,f.spin);
    car.steerAngle=damp(car.steerAngle,f.steer,25.f,dt);
    car.columnAngle=car.steerAngle;
    car.rpm=damp(car.rpm,f.rpm,18.f,dt);
    for (int i=0;i<4;i+=s.bike ? 2 : 1) {
        Wheel& wheel=car.wheels[i];
        const bool front=i<2;
        const float y=(i%2 ? .5f : -.5f)*s.track;
        wheel.steer=front ? car.steerAngle : 0.f;
        wheel.contact=!f.loose;
        if (!f.loose) wheel.omega=!front && f.handbrake ? 0.f
            : (dot(car.velocity.xy(),dir(car.yaw))-y*car.yawRate)/(front ? s.frontRadius : s.rearRadius);
        wheel.spin=wrapAngle(wheel.spin+wheel.omega*dt);
        wheel.travel=damp(wheel.travel,f.travel[i],30.f,dt);
    }
}

// Two parked shapes, seen from above.
bool overlaps(const Vehicle& a,const Vehicle& b,float margin) {
    if (std::abs(a.p.z-b.p.z)>2.5f) return false;
    const Spec& s=spec(a.model);
    const Spec& t=spec(b.model);
    const V2 gap=(b.p-a.p).xy(),f=dir(a.yaw),g=dir(b.yaw);
    for (V2 axis:{f,right(f),g,right(g)}) {
        const float reach=.5f*(s.length*std::abs(dot(f,axis))+s.width*std::abs(cross(f,axis))+
                               t.length*std::abs(dot(g,axis))+t.width*std::abs(cross(g,axis)));
        if (std::abs(dot(gap,axis))>reach+margin) return false;
    }
    return true;
}

// Take a newer state, bring it up to now and hide the difference in the drift.
void hear(const City& city,Race::Rival& r,const CarState& c,double stamp,double now) {
    Feed& f=r.feed;
    const bool cut=!r.here || f.time<0 || c.cuts!=f.cuts || r.car.model!=Model(c.model);
    const V3 shown=r.car.body().origin,shownVelocity=f.velocity+f.driftRate,shownSpin=f.spin+f.twistRate;
    const Frame shownAxes=bodyAxes(r.car);
    if (r.car.model!=Model(c.model)) r.car=spawnVehicle(Model(c.model),{c.p,c.yaw,c.road});

    // Has the other Mac answered a knock we already saw?
    const V2 change=c.velocity.xy()-f.heard;
    for (auto& push:f.pushes)
        if (push.until>stamp && dot(change,push.velocity)>.35f*len2(push.velocity)) push.until=push.time;

    // Faster than tires can do it, so the friend has hit something. Show that as hard as it was.
    const float since=float(std::max(0.,stamp-f.time));
    const bool crash=len(change)>45.f*since+1.5f;

    r.finish=c.paint;
    f.time=stamp;
    f.until=stamp+Shown;
    f.cuts=c.cuts;
    f.loose=(c.flags&(Loose|Water))!=0;
    f.menu=(c.flags&Menu)!=0;
    f.handbrake=(c.flags&Handbrake)!=0;
    f.heard=c.velocity.xy();
    f.p=f.loose ? c.p+Up*c.heave : c.p;
    f.heave=f.loose ? 0.f : c.heave;
    f.velocity=c.velocity;
    f.along=c.along;
    f.across=c.across;
    f.spin=c.spin;
    f.axes=pose({},c.yaw,c.pitch,c.roll);
    f.steer=c.steer;
    f.rpm=c.rpm;
    f.travel=c.travel;
    Vehicle& car=r.car;
    car.freeTime=f.loose ? 0.f : -1.f;
    car.tumbling=(c.flags&Tumbling)!=0;
    car.overboard=(c.flags&Water)!=0;
    car.braking=(c.flags&Braking)!=0;
    car.gear=c.gear;
    car.accelDemand=c.throttle;
    car.brakeDemand=c.brake;
    car.parking=false;
    car.road=c.road;
    if (!f.loose) {
        V2 slope{};
        city.driveHeight(c.p,city.sample(c.p,c.road),&slope);
        f.velocity.z=dot(slope,f.velocity.xy());
    }

    if (cut) for (auto& push:f.pushes) push={};
    const auto knock=[&](const Feed::Push& push) {
        f.velocity+=V3{push.velocity,0};
        f.spin.z+=push.spin;
    };
    for (const auto& push:f.pushes) if (push.time<=stamp && push.until>stamp) knock(push);
    // An old state is only a guess, so it gets longer steps instead of more of them.
    const double stride=std::max(double(FixedDt),(now-stamp)/18);
    double at=stamp;
    while (at<now) {
        const float step=float(std::min(stride,now-at)),age=float(at-stamp);
        if (age>Trust+8*Fade) break;
        carry(city,f,car.road,step*trust(age),pushing(age));
        for (const auto& push:f.pushes) if (push.time>at && push.time<=at+step) knock(push);
        at+=step;
    }
    // On a fast connection it can be newer than the step this Mac is at.
    if (now<stamp) carry(city,f,car.road,float(now-stamp));
    r.progress.distance=c.distance+len(f.velocity.xy())*float(std::min(.3,now-stamp));

    f.drift=shown-bodyOrigin(f);
    if (cut || len2(f.drift)>40.f*40.f) {
        f.drift=f.driftRate=f.twist=f.twistRate={};
        car.rpm=f.rpm;
        car.steerAngle=f.steer;
        for (int i=0;i<4;++i) car.wheels[i].travel=f.travel[i];
        dress(r,0);
        r.previous=r.car;
        r.solid=false;
        r.here=true;
        return;
    }
    f.driftRate=crash ? V3{} : shownVelocity-f.velocity;
    f.twist=between(f.axes,shownAxes);
    f.twistRate=crash ? V3{} : shownSpin-f.spin;
}

// One fixed step of a car driven on another Mac.
void follow(const Game& game,Race::Rival& r) {
    if (!r.remote() || !r.here) return;
    Feed& f=r.feed;
    const double now=game.room.time;
    r.previous=r.car;
    if (r.touched) {
        auto& last=f.pushes[(f.pushed+f.pushes.size()-1)%f.pushes.size()];
        auto& push=now-last.time<.025 && last.until>=last.time && len2(r.shove)<.25f ? last : f.pushes[f.pushed++%f.pushes.size()];
        if (&push!=&last) push={};
        push.time=now-FixedDt;
        push.velocity+=r.shove;
        push.spin+=r.swing;
        // The other Mac can meet the same bumper a moment later than we did.
        push.until=std::max(push.until,push.time+(len2(push.velocity)>.25f ? .10 : .001));
        f.velocity+=V3{r.shove,0};
        f.spin.z+=r.swing;
        r.touched=false;
        r.shove={};
        r.swing=0;
    }
    if (now>f.until) {
        r.here=r.solid=false;
        return;
    }
    if (f.time<0) return; // On the grid, not heard from yet.
    const float age=float(now-f.time);
    carry(*game.city,f,r.car.road,FixedDt*trust(age),pushing(age));
    // Close what is left of a gap no harder than a car can move by itself.
    const auto settle=[](V3& gap,V3& rate,float hardest) {
        const float size=len(gap),closing=std::min(12.f*size,std::sqrt(1.2f*hardest*size));
        V3 pull=(gap*(-closing/std::max(1.e-6f,size))-rate)*48.f;
        pull*=std::min(1.f,hardest/std::max(1.e-6f,len(pull)));
        rate+=pull*FixedDt;
        gap+=rate*FixedDt;
    };
    settle(f.drift,f.driftRate,30.f);
    settle(f.twist,f.twistRate,15.f);
    dress(r,FixedDt);
    r.speed=len(f.velocity.xy());
    if (r.progress.distance>OffCourse) r.progress.distance+=r.speed*FixedDt*trust(age);
    if (age>Solid || r.car.overboard) r.solid=false;
    else if (!r.solid) r.solid=!overlaps(game.player,r.car,.12f);
}

// A whole event as it is announced.
struct Lineup {
    std::uint8_t id=0,people=0; // People as one bit per seat. Everyone else is a computer.
    double go=0;
    Room::Plan plan{};
    Handling rules{};
    std::array<std::uint8_t,Race::Field> model{},paint{},grid{};
    std::array<Spawn,Room::Seats> spots{}; // Chase only.
};

void writePlan(Writer& out,const Room::Plan& plan) {
    out.put(plan.mode);
    out.put(plan.course);
    out.put(plan.duration);
    out.put(plan.skill);
    out.put(plan.model);
    out.put(plan.runner);
    out.put(std::uint8_t(plan.intro));
    out.put(plan.origin);
}

Room::Plan readPlan(Reader& in,const City& city) {
    Room::Plan plan;
    plan.mode=std::uint8_t(in.below(3));
    plan.course=in.get<std::uint8_t>();
    plan.duration=std::uint8_t(in.below(int(Race::minutes.size())));
    plan.skill=std::uint8_t(in.below(int(Race::levels.size())));
    plan.model=std::uint8_t(in.below(ModelCount));
    plan.runner=in.get<std::int8_t>();
    plan.intro=in.below(2)!=0;
    plan.origin=in.spawn(city);
    if (plan.runner<-1 || plan.runner>=Room::Seats) in.good=false;
    if (Mode(plan.mode)==Mode::Circuit &&
        (plan.course>=city.courses.size() || city.courses[plan.course].checkpoints.empty())) in.good=false;
    // The start has to be somewhere a car can stand.
    if (in.good) {
        const Hit hit=city.sample(plan.origin.p,plan.origin.road);
        if (!hit.valid() || std::abs(city.driveHeight(plan.origin.p,hit)-plan.origin.p.z)>2.f) in.good=false;
    }
    return plan;
}

void writeLineup(Writer& out,const Lineup& line) {
    out.put(line.id);
    out.put(line.people);
    out.put(line.go);
    writePlan(out,line.plan);
    for (int i=0;i<Handling::Count;++i) out.put(std::uint8_t(line.rules.at(i)));
    for (const auto& list:{line.model,line.paint,line.grid}) for (std::uint8_t v:list) out.put(v);
    if (line.plan.mode) for (const Spawn& spot:line.spots) out.put(spot);
}

Lineup readLineup(Reader& in,const City& city) {
    Lineup line;
    line.id=in.get<std::uint8_t>();
    line.people=in.get<std::uint8_t>();
    line.go=in.get<double>();
    line.plan=readPlan(in,city);
    for (int i=0;i<Handling::Count;++i) line.rules.at(i)=in.below(Handling::Max+1);
    for (auto& v:line.model) v=std::uint8_t(in.below(ModelCount));
    for (auto& v:line.paint) v=std::uint8_t(in.below(FinishCount));
    unsigned places=0;
    for (auto& v:line.grid) {
        v=std::uint8_t(in.below(Race::Field));
        places|=1u<<v;
    }
    if (places!=(1u<<Race::Field)-1) in.good=false;
    if (line.plan.mode) {
        for (Spawn& spot:line.spots) spot=in.spawn(city);
        if (!in.good || line.plan.runner<0 || !((line.people>>line.plan.runner)&1)) in.good=false;
    }
    if (!line.id) in.good=false;
    return line;
}

void setVehicleAside(Game& game) {
    const Spawn spot=game.waypoint(game.player.p.xy(),game.player.road);
    if (spot.road>=0) game.setVehicle(game.player.model,spot);
}

// Back to free roam with the car where it stands.
void dismiss(Game& game,std::string notice) {
    if (!game.race.active) return;
    Race next=game.race.fresh();
    game.roomRegroup(next);
    game.race=std::move(next);
    game.eventSelection=game.eventParent=-1;
    game.beforePhone=Screen::Drive;
    if (game.screen==Screen::Race || game.screen==Screen::Pause || game.screen==Screen::Handling) {
        game.screen=Screen::Drive;
        game.selection=0;
        game.pauseSelection=-1;
    }
    game.notify(std::move(notice));
}

// The same on the host and on every guest.
void enter(Game& game,const Lineup& line) {
    Room& room=game.room;
    const Race& old=game.race;
    const Mode asked=Mode(line.plan.mode);
    const bool tag=asked!=Mode::Circuit;
    room.plan=line.plan;
    room.event={line.id,tag,false,tag ? line.plan.runner : -1,line.go,
                60.f*Race::minutes[line.plan.duration],line.people,line.people};
    room.wish.reset();
    if (!((line.people>>room.self)&1)) return;

    Race next=old.fresh();
    next.active=true;
    next.event=line.id;
    next.go=line.go;
    next.rules=line.rules;
    next.mode=!tag ? Mode::Circuit : line.plan.runner==room.self ? Mode::Escape : Mode::Chase;
    next.course=tag ? -1 : line.plan.course;
    next.duration=line.plan.duration;
    next.skill=line.plan.skill;
    next.origin=line.plan.origin;
    next.choice=Model(line.model[room.self]);
    next.elapsed=std::min(-FixedDt,float(room.time-line.go));
    next.grid.back()=line.grid[room.self];
    if (tag && line.plan.runner!=room.self) next.foe=room.slot(line.plan.runner);
    for (int slot=0;slot<int(next.rivals.size());++slot) {
        const int entrant=room.seat(slot);
        auto& r=next.rivals[slot];
        const bool person=entrant<Room::Seats && ((line.people>>entrant)&1);
        next.grid[slot]=line.grid[entrant];
        r.finish=line.paint[entrant];
        r.driver=person || tag ? Driver::Friend : room.guest() ? Driver::Host : Driver::Computer;
        r.here=person || !tag;
        r.feed.until=line.go+Shown;
        r.feed.cuts=old.rivals[slot].feed.cuts;
        if (!r.here) continue;
        r.car=spawnVehicle(Model(line.model[entrant]),tag && person ? line.spots[entrant] : Spawn{});
        r.car.p.z+=tag ? 0.f : 1.e4f; // Out of the way until the grid is set.
    }
    game.eventSelection=game.eventParent=-1;
    game.lineUp(std::move(next),tag ? line.spots[room.self] : Spawn{});
}

int friendSeat(const Room& room) {
    for (int seat=0;seat<Room::Seats;++seat) if (seat!=room.self && room.member(seat)) return seat;
    return -1;
}

void sendWorld(Game& game,std::uint8_t to) {
    Writer out(Kind::World);
    out.put(game.room.time);
    out.put(game.localSeconds);
    out.put(game.weather.phase);
    out.put(game.seconds);
    out.put(std::uint8_t(game.timeFixed+2*game.weather.fixed));
    out.put(game.airfield.time);
    for (const auto& f:game.airfield.flights) {
        out.put(std::uint8_t(int(f.stage)+(f.climbing ? 8 : 0)));
        for (float v:{f.s,f.p.z,f.speed,f.wait,f.climb}) out.put(v);
        for (float angle:{f.pitch,f.roll,f.tilt}) out.pack<std::int16_t>(angle,AngleScale);
        for (float share:{f.stow,f.power}) out.pack<std::uint8_t>(share,255);
    }
    post(game.room,to,false,std::move(out));
}

void hearWorld(Game& game,Reader& in) {
    const double stamp=in.get<double>(),local=in.get<double>(),phase=in.get<double>(),clock=in.get<double>();
    const int flags=in.get<std::uint8_t>();
    Airfield field=game.airfield;
    field.time=in.get<double>();
    for (auto& f:field.flights) {
        const int stage=in.below(16);
        if ((stage&7)>int(Airfield::Stage::Away)) in.good=false;
        f.stage=Airfield::Stage(stage&7);
        f.climbing=stage&8;
        for (float* v:{&f.s,&f.p.z,&f.speed,&f.wait,&f.climb}) *v=clamp(in.get<float>(),-1.e5f,1.e5f);
        for (float* angle:{&f.pitch,&f.roll,&f.tilt}) *angle=in.unpack<std::int16_t>(AngleScale);
        for (float* share:{&f.stow,&f.power}) *share=in.unpack<std::uint8_t>(255);
    }
    if (!in.done() || field.time<0 || field.time>1.e9 || std::abs(game.room.time-stamp)>5 || local<0 || local>=86400 ||
        phase<0 || phase>1.e5 || clock<0 || clock>1.e9) return;
    const double since=std::max(0.,game.room.time-stamp);
    if (since<1) game.airfield.follow(std::move(field),game.cars(),float(since));
    game.timeFixed=flags&1;
    game.weather.fixed=flags&2;
    // Small steps would show in the light. Only follow a real change.
    const double hour=std::fmod(local+(game.timeFixed ? 0. : 24*since),86400.);
    if (std::abs(std::remainder(hour-game.localSeconds,86400.))>(game.timeFixed ? .01 : 6.)) game.localSeconds=hour;
    const double front=phase+(game.weather.fixed ? 0. : since);
    if (std::abs(front-game.weather.phase)>.25) game.weather.seek(front);
    // Signals repeat every minute, so this clock never has to run backwards.
    const double signal=std::remainder(clock+since-game.seconds,60.);
    if (std::abs(signal)>.25) game.seconds+=signal<0 ? signal+60 : signal;
}

const Footprint* fixtureAt(const City& city,V3 base) {
    const int cx=cellCoord(base.x),cy=cellCoord(base.y);
    for (int y=cy-2;y<=cy+2;++y) for (int x=cx-2;x<=cx+2;++x) {
        const auto cell=city.cells.find(cellKey(x,y));
        if (cell==city.cells.end()) continue;
        for (const Footprint& f:cell->second.fixtures)
            if (f.fixture!=Fixture::Solid && len2(f.base-base)<.0025f) return &f;
    }
    return nullptr;
}

constexpr std::size_t BreakLimit=200; // Lying about at once.

void hearBreaks(Game& game,int seat,Reader& in) {
    const double stamp=in.get<double>();
    const int count=in.get<std::uint8_t>();
    const bool host=game.room.guest() && seat==0;
    const auto& from=game.race.rivals[game.room.slot(seat)];
    for (int i=0;i<count && in.good;++i) {
        const V3 base=in.point(*game.city);
        V2 way;
        way.x=in.unpack<std::int8_t>(127);
        way.y=in.unpack<std::int8_t>(127);
        const float speed=in.unpack<std::uint8_t>(2),age=in.unpack<std::uint16_t>(100);
        auto& broken=game.traffic.broken;
        if (!in.good || broken.size()>=BreakLimit) return;
        // A guest can only break what is within reach of their car.
        if (!host && (!from.here || len2(from.car.p-base)>60.f*60.f)) continue;
        if (std::any_of(broken.begin(),broken.end(),[&](const Breakage& hit) {return hit.matches(base);})) continue;
        if (const Footprint* prop=fixtureAt(*game.city,base))
            broken.push_back({*prop,unit(way,{1,0}),speed,
                clamp(age+float(game.room.time-stamp),float(FixedDt),60.f),0});
    }
}

void hearCars(Game& game,int seat,Reader& in) {
    Room& room=game.room;
    Race& race=game.race;
    const int event=in.get<std::uint8_t>();
    const double stamp=in.get<double>();
    if (!in.good || stamp>room.time+.5 || stamp<room.time-Shown) return;
    const bool host=room.guest() && seat==0;
    for (int i=0;i<Race::Field && !in.bytes.empty();++i) {
        const int entrant=in.below(Race::Field);
        const CarState car=readCar(in,*game.city);
        if (!in.good || entrant==room.self) return;
        auto& r=race.rivals[room.slot(entrant)];
        if (entrant==seat) {
            if (r.driver!=Driver::Friend) continue; // A computer took the place before they joined.
            // Old news from before the start.
            const bool racing=race.event && ((room.event.racing>>seat)&1);
            if (racing && event!=race.event) continue;
            if (stamp<=r.feed.time) continue;
            hear(*game.city,r,car,stamp,room.time);
            if (!race.event || event!=race.event) r.progress.distance=OffCourse;
        } else {
            // A late state must not bring back the rivals of a host who has left the event.
            if (!host || !race.event || event!=race.event || !(room.event.racing&1) || r.driver!=Driver::Host ||
                stamp<=r.feed.time) continue;
            hear(*game.city,r,car,stamp,room.time);
        }
    }
}

void end(Game& game,Outcome outcome,float time) {
    Race& race=game.race;
    Room::Event& event=game.room.event;
    event.over=true;
    event.driving=0;
    if (!race.event || race.event!=event.id || race.finished()) return;
    if (outcome==Outcome::Abandoned) {
        dismiss(game,"Chase over, a driver left");
        return;
    }
    race.tagged=outcome==Outcome::Tagged;
    race.timedOut=!race.tagged;
    race.player.finish=clamp(time,FixedDt,race.limit());
}

void verdict(Game& game,Outcome outcome,float time) {
    Writer out(Kind::Verdict);
    out.put(game.room.event.id);
    out.put(outcome);
    out.put(time);
    post(game.room,Room::Everyone,true,std::move(out));
    end(game,outcome,time);
}

// Only the host gets here, with the time on the Chase clock. A tag counts if it was made in time and could have happened.
void judge(Game& game,int seat,float time) {
    const Room& room=game.room;
    const Room::Event& event=room.event;
    if (!event.tag || event.over || seat==event.runner || !((event.racing>>seat)&1)) return;
    const float elapsed=float(room.time-event.go)-Race::HeadStart;
    if (time<=0 || time>event.limit || time>elapsed+.1f || time<elapsed-10.f) return;
    const auto place=[&](int who) {return who==room.self ? game.player.p : game.race.rivals[room.slot(who)].car.p;};
    if (len2(place(seat)-place(event.runner))>70.f*70.f) return;
    verdict(game,Outcome::Tagged,time);
}

// A state that the next one replaces, unlike an event, which has to arrive.
bool fleeting(const Room::Message& message) {
    return !message.bytes.empty() && (message.bytes[0]==std::uint8_t(Kind::Cars) || message.bytes[0]==std::uint8_t(Kind::World));
}

// Someone is out of the event, on their own request or because they left the room.
void withdraw(Game& game,int seat) {
    Room& room=game.room;
    Race& race=game.race;
    const std::uint8_t others=std::uint8_t(~(1u<<seat));
    room.event.racing&=others;
    room.event.driving&=others;
    if (!race.event || seat==room.self) return;
    race.rivals[room.slot(seat)].progress.distance=OffCourse;
    // Nobody drives the computer rivals any more. Those that finished keep their place.
    if (seat==0) for (auto& r:race.rivals) if (r.driver==Driver::Host) {
        r.here=r.solid=false;
        r.progress.distance=OffCourse;
    }
}

void start(Game& game,Room::Plan plan,int seat) {
    Room& room=game.room;
    Race& race=game.race;
    Lineup line;
    // Someone who has only just joined and hasn't said what they drive sits this one out.
    line.people=std::uint8_t(1u<<room.self);
    for (int other=0;other<Room::Seats;++other)
        if (other!=room.self && room.member(other) && (race.rivals[room.slot(other)].feed.time>=0 || other==seat))
            line.people|=std::uint8_t(1u<<other);
    const Mode mode=Mode(plan.mode);
    if (std::has_single_bit(line.people)) return;

    room.started=room.time;
    line.id=std::uint8_t(room.event.id==255 ? 1 : room.event.id+1);
    line.go=room.time+(plan.intro ? 3+Race::Intro : GridTime);
    line.rules=game.handling;
    for (int who=0;who<Room::Seats;++who) if ((line.people>>who)&1) {
        const auto* friendly=who==room.self ? nullptr : &race.rivals[room.slot(who)];
        line.model[who]=who==seat ? plan.model : std::uint8_t(friendly ? friendly->car.model : game.player.model);
        line.paint[who]=std::uint8_t(friendly ? friendly->finish : game.finishes[line.model[who]]);
    }
    if (mode==Mode::Circuit) {
        plan.runner=-1;
        // People share the back rows and move up a place every race.
        const int people=std::popcount(line.people),front=Race::Field-people;
        int person=line.id,computer=0;
        for (int entrant=0;entrant<Race::Field;++entrant) {
            const bool human=entrant<Room::Seats && ((line.people>>entrant)&1);
            line.grid[entrant]=std::uint8_t(human ? front+person++%people : computer++);
        }
    } else {
        for (int i=0;i<Race::Field;++i) line.grid[i]=std::uint8_t(i);
        if (plan.runner<0 || !((line.people>>plan.runner)&1)) {
            plan.runner=std::int8_t(seat);
            if (mode==Mode::Chase) for (int who=Room::Seats-1;who>=0;--who)
                if (who!=seat && ((line.people>>who)&1)) plan.runner=std::int8_t(who);
        }
        // The runner and one hunter share the line, whoever asked first among the rest.
        std::vector<int> hunters;
        std::vector<Model> models;
        for (int who=0;who<Room::Seats;++who) if (who!=plan.runner && ((line.people>>who)&1)) hunters.push_back(who);
        if (const auto first=std::find(hunters.begin(),hunters.end(),seat); first!=hunters.end()) std::iter_swap(hunters.begin(),first);
        for (std::size_t i=1;i<hunters.size();++i) models.push_back(Model(line.model[hunters[i]]));
        race.origin=plan.origin;
        race.choice=Model(line.model[plan.runner]);
        const auto front=game.chaseGrid();
        const auto pack=game.chasePack(front,front[0].p,models);
        line.spots.fill(plan.origin);
        line.spots[plan.runner]=pack[0];
        for (std::size_t i=0;i<hunters.size();++i) line.spots[hunters[i]]=pack[i+1];
    }
    line.plan=plan;
    enter(game,line);
    if (mode==Mode::Circuit) for (int slot=0;slot<int(race.rivals.size());++slot) {
        const auto& r=race.rivals[slot];
        if (r.remote()) continue;
        line.model[room.seat(slot)]=std::uint8_t(r.car.model);
        line.paint[room.seat(slot)]=std::uint8_t(r.finish);
    }
    Writer out(Kind::Start);
    writeLineup(out,line);
    post(room,Room::Everyone,true,std::move(out));
}

// Is anybody but this seat in the middle of something?
bool busy(const Game& game,int seat) {
    const Room& room=game.room;
    if (room.event.driving&~(1u<<seat)) return true;
    return !room.guest() && seat!=room.self && game.race.active && !game.race.event && !game.race.finished();
}

void consider(Game& game,const Room::Plan& plan,int seat) {
    Room& room=game.room;
    if (seat!=room.self) {
        if (room.time-room.started<2 && room.started>0) return;
        if (busy(game,seat)) {
            room.wish=plan;
            room.wishSeat=seat;
            return;
        }
    }
    start(game,plan,seat);
}

void hearFinish(Game& game,int seat,Reader& in) {
    Room& room=game.room;
    Race& race=game.race;
    const int event=in.get<std::uint8_t>(),entrant=in.below(Race::Field);
    const float time=in.get<float>();
    if (!in.done() || event!=room.event.id || room.event.tag) return;
    const bool computer=entrant==Race::Field-1 || !((room.event.racing>>entrant)&1);
    if (computer ? !room.guest() || seat!=0 : entrant!=seat) return;
    if (!computer) room.event.driving&=std::uint8_t(~(1u<<seat));
    if (!event || race.event!=event || entrant==room.self) return;
    auto& r=race.rivals[room.slot(entrant)];
    const Course& course=game.city->courses[race.course];
    if (r.progress.finish>0 || r.driver!=(computer ? Driver::Host : Driver::Friend) || time>race.elapsed+.5f ||
        time<course.length()*float(course.laps)/SpeedLimit) return;
    r.progress.finish=time;
}

void hearMessage(Game& game,const Room::Message& message) {
    Room& room=game.room;
    const int seat=message.seat;
    if (seat==room.self || !room.member(seat) || message.bytes.empty() || message.bytes.size()>16384) return;
    Reader in{message.bytes};
    const Kind kind=in.get<Kind>();
    const bool host=room.guest() && seat==0;
    if (fleeting(message)) {
        if (kind==Kind::Cars) hearCars(game,seat,in);
        else if (kind==Kind::World && host) hearWorld(game,in);
        return;
    }
    if (room.budget[seat]<1) return;
    --room.budget[seat];
    switch (kind) {
    case Kind::Break: hearBreaks(game,seat,in); break;
    case Kind::Finish: hearFinish(game,seat,in); break;
    case Kind::Ask: {
        const Room::Plan plan=readPlan(in,*game.city);
        if (!room.guest() && in.done()) consider(game,plan,seat);
        break;
    }
    case Kind::Start: {
        const Lineup line=readLineup(in,*game.city);
        if (host && in.done() && line.id!=room.event.id && line.id!=game.race.event && line.go>room.time-60 && line.go<room.time+30) enter(game,line);
        break;
    }
    case Kind::Tag: {
        const int event=in.get<std::uint8_t>();
        const float time=in.get<float>();
        if (!room.guest() && in.done() && event==room.event.id) judge(game,seat,time);
        break;
    }
    case Kind::Verdict: {
        const int event=in.get<std::uint8_t>();
        const auto outcome=in.get<Outcome>();
        const float time=in.get<float>();
        if (host && in.done() && event==room.event.id && room.event.tag && time>=0 && time<=room.event.limit &&
            outcome>=Outcome::Tagged && outcome<=Outcome::Abandoned) end(game,outcome,time);
        break;
    }
    case Kind::Quit: {
        const int event=in.get<std::uint8_t>();
        if (in.done() && event==room.event.id) withdraw(game,seat);
        break;
    }
    default: break;
    }
}

// An open menu gains or loses rows with the room. Keep it on one that is there.
void refocus(Game& game) {
    if (game.eventSelection>=0 && !game.race.active) game.eventSelection=game.race.settingsRow();
    if (game.screen==Screen::Race && !game.race.active) game.selection=game.race.startRow();
    if (game.screen==Screen::Pause && !game.settingsRow(game.selection)) game.selection=0;
}

void arrive(Game& game) {
    Room& room=game.room;
    if (game.race.active) game.exitRace();
    if (game.screen==Screen::Time) game.screen=Screen::Drive;
    room.entered=room.session;
    room.own={room.guest(),game.timeFixed,game.weather.fixed,game.localSeconds,game.weather.phase};
    room.known=std::uint8_t(1u<<room.self);
    room.event={};
    room.wish.reset();
    room.time=room.clock;
    room.sent=room.shared=room.started=room.moved=0;
    room.budget.fill(60);
    game.race.company=Room::Seats-1;
    for (auto& r:game.race.rivals) r={};
    game.roomRegroup(game.race);
    game.traffic.cars.clear();
    refocus(game);
}

void depart(Game& game) {
    Room& room=game.room;
    room.entered=-1;
    room.event={};
    room.wish.reset();
    // Racing alone against the computer goes on.
    const bool shared=!game.race.active || game.race.event;
    game.race.company=0;
    if (shared) {
        dismiss(game,"");
        for (auto& r:game.race.rivals) r={};
    }
    if (room.phase==Room::Lost) game.notify(room.ping[0]==Room::Silent ? "Connection lost" : "The host left");
    if (room.own.guest) {
        game.timeFixed=room.own.timeFixed;
        game.weather.fixed=room.own.weatherFixed;
        if (game.timeFixed) game.localSeconds=room.own.local;
        if (game.weather.fixed) game.weather.seek(room.own.phase);
    }
    game.traffic.decisionClock=0;
    refocus(game);
}

void sendCars(Game& game) {
    Room& room=game.room;
    Race& race=game.race;
    const Vehicle& car=game.player;
    const double since=room.time-room.sent;
    // Tell a knock at once. The other half of it is being solved elsewhere.
    if (since<StateInterval-.004 && !(since>.01 && car.crashAge<=float(since))) return;
    Writer out(Kind::Cars);
    out.put(race.active ? race.event : std::uint8_t(0));
    out.put(room.time);
    writeCar(out,room.self,car,game.finishes[int(car.model)],room.cuts,
             car.crashAge<.06f ? V2{} : pathPush(car,room.sentVelocity,since),
             heldUp(car,room.sentPlace,room.sentVelocity,since),
             race.event ? race.player.distance : OffCourse,game.filtered.handbrake,game.paused());
    room.sentVelocity=car.velocity.xy();
    room.sentPlace=car.p;
    room.sent=room.time;
    if (!room.guest() && race.active && race.event && !race.tag()) for (int slot=0;slot<int(race.rivals.size());++slot) {
        auto& r=race.rivals[slot];
        if (r.remote()) continue;
        writeCar(out,room.seat(slot),r.car,r.finish,r.cuts,pathPush(r.car,r.feed.heard,room.time-r.feed.heardAt),
                 heldUp(r.car,r.feed.p,r.feed.heard,room.time-r.feed.heardAt),
                 r.progress.distance,false,false);
        r.feed.heard=r.car.velocity.xy();
        r.feed.heardAt=room.time;
        r.feed.p=r.car.p;
    }
    post(room,Room::Everyone,false,std::move(out));
}

void referee(Game& game) {
    Room& room=game.room;
    if (room.time-room.shared>=WorldInterval) {
        room.shared=room.time;
        sendWorld(game,Room::Everyone);
    }
    const Room::Event& event=room.event;
    if (event.tag && !event.over) {
        const std::uint8_t runner=std::uint8_t(1u<<event.runner);
        if (!(event.racing&runner) || event.racing==runner) verdict(game,Outcome::Abandoned,0);
        else if (room.time-event.go-Race::HeadStart>=event.limit+TagGrace) verdict(game,Outcome::TimedOut,event.limit);
    }
    if (room.wish && !room.member(room.wishSeat)) room.wish.reset();
    if (room.wish && !busy(game,room.wishSeat)) {
        const Room::Plan plan=*room.wish;
        room.wish.reset();
        start(game,plan,room.wishSeat);
    }
}

} // namespace

void Game::hostRoom() {
    room.phase=Room::Starting;
    ++room.session;
    room.members=room.direct=0;
    room.code={};
    room.inbox.clear();
    room.outbox.clear();
}

bool Game::joinRoom(std::string_view text) {
    std::array<char,Room::CodeLength> code{};
    std::size_t count=0;
    for (const char c:text) {
        if (std::isspace(static_cast<unsigned char>(c)) || c=='-') continue;
        if (!std::isalnum(static_cast<unsigned char>(c)) || count==code.size()) return false;
        code[count++]=char(std::toupper(static_cast<unsigned char>(c)));
    }
    if (count!=code.size()) return false;
    hostRoom();
    room.phase=Room::Joining;
    room.code=code;
    return true;
}

void Game::leaveRoom() {
    hostRoom();
    room.phase=Room::Alone;
}

bool Game::roomBegin(float delta) {
    if (room.entered>=0 && (!room.together() || room.entered!=room.session)) depart(*this);
    if (!room.together() || room.self<0 || room.self>=Room::Seats || !std::isfinite(room.clock)) {
        room.inbox.clear();
        room.outbox.clear();
        return false;
    }
    if (room.entered<0) arrive(*this);
    for (float& budget:room.budget) budget=std::min(60.f,budget+20.f*std::min(1.f,delta));

    // Steps end at the shared clock, less the part of a step still owed.
    const double due=room.clock-accumulator-std::min(.125f,delta);
    const double late=due-room.time;
    room.time+=std::abs(late)>.05 ? late : .1*late;

    for (int seat=0;seat<Room::Seats;++seat) {
        const std::uint8_t bit=std::uint8_t(1u<<seat);
        if (seat==room.self || !((room.known^room.members)&bit)) continue;
        room.known^=bit;
        auto& r=race.rivals[room.slot(seat)];
        if (room.known&bit) {
            room.budget[seat]=60;
            if (r.driver==Race::Rival::Driver::Friend) r.feed={};
            if (!room.guest()) {
                sendWorld(*this,std::uint8_t(seat));
                roomBreaks(std::uint8_t(seat),true);
            }
            notify(Room::name(seat)+" joined");
        } else {
            withdraw(*this,seat);
            if (r.driver==Race::Rival::Driver::Friend) r.here=r.solid=false;
            if (seat!=0) notify(Room::name(seat)+" left");
        }
    }
    // Only the newest states of each friend matter. Events are never skipped here.
    std::array<int,Room::Seats> spare{};
    for (const auto& message:room.inbox) if (fleeting(message)) ++spare[message.seat%Room::Seats];
    for (const auto& message:room.inbox) {
        if (fleeting(message) && spare[message.seat%Room::Seats]-->3) continue;
        hearMessage(*this,message);
    }
    room.inbox.clear();
    return true;
}

void Game::roomStep() {
    room.time+=FixedDt;
    for (auto& r:race.rivals) follow(*this,r);
    if (race.active && race.tag()) {
        // The runner watches whoever is closest.
        float nearest=std::numeric_limits<float>::infinity();
        if (race.event && race.mode==Race::Mode::Escape) for (int slot=0;slot<race.company;++slot) {
            const auto& r=race.rivals[slot];
            const float gap=len2(r.car.p-player.p);
            if (!r.here || !((room.event.racing>>room.seat(slot))&1) || gap>=nearest) continue;
            nearest=gap;
            race.foe=slot;
        }
        return;
    }
    if (race.active) {
        // The computer drivers know a place on the road by its distance and offset.
        if (!room.guest()) for (auto& r:race.rivals) if (r.remote() && r.here && r.progress.distance>OffCourse) {
            const Course& course=city->courses[race.course];
            const float s=r.progress.distance;
            const Hit axis=course.at(course.circuit && s>=course.length() ? std::fmod(s,course.length()) : s);
            r.offset=cross(unit(axis.tangent.xy()),(r.car.p-axis.p).xy());
        }
        return;
    }
    // Two cars left on one spot: the later seat makes room.
    if (room.time-room.moved<1 || len2(player.velocity)>1) return;
    for (int slot=0;slot<race.company && room.seat(slot)<room.self;++slot) {
        const auto& r=race.rivals[slot];
        if (!r.here || r.solid || len2(r.car.velocity)>1 || !overlaps(player,r.car,-.1f)) continue;
        room.moved=room.time;
        setVehicleAside(*this);
        return;
    }
}

void Game::roomEnd() {
    sendCars(*this);
    if (!room.guest()) referee(*this);
    // Nobody is taking these away. Keep the events and drop the stale states.
    if (room.outbox.size()>256) std::erase_if(room.outbox,[](const auto& m) {return !m.reliable;});
    if (room.outbox.size()>1024) room.outbox.clear();
}

void Game::roomBreaks(std::uint8_t to,bool all) {
    Writer out(Kind::Break);
    out.put(room.time);
    const auto at=out.bytes.size();
    out.put(std::uint8_t(0));
    for (const Breakage& hit:traffic.broken) {
        // Every step ages the old ones before it adds its own.
        if ((!all && hit.age>0) || out.bytes[at]==BreakLimit) continue;
        ++out.bytes[at];
        out.put(hit.source.base);
        out.pack<std::int8_t>(hit.direction.x,127);
        out.pack<std::int8_t>(hit.direction.y,127);
        out.pack<std::uint8_t>(hit.speed,2);
        out.pack<std::uint16_t>(hit.age,100);
    }
    if (out.bytes[at]) post(room,to,true,std::move(out));
}

void Game::roomRequest(bool again,bool intro) {
    Room::Plan plan;
    if (again) plan=room.plan;
    else {
        plan.mode=std::uint8_t(race.mode);
        plan.course=std::uint8_t(std::max(0,race.course));
        plan.duration=std::uint8_t(race.duration);
        plan.skill=std::uint8_t(race.skill);
        plan.origin=race.origin;
        if (race.mode==Race::Mode::Chase) plan.runner=std::int8_t(friendSeat(room));
        if (race.mode==Race::Mode::Escape) plan.runner=std::int8_t(room.self);
    }
    plan.intro=intro;
    plan.origin.road=std::max(0,plan.origin.road);
    plan.model=std::uint8_t(race.choice);
    if (busy(*this,room.self) && room.guest()) notify("Starts when everyone is done");
    if (!room.guest()) {
        consider(*this,plan,room.self);
        return;
    }
    Writer out(Kind::Ask);
    writePlan(out,plan);
    post(room,0,true,std::move(out));
    // Nothing to set up any more. Drive on until it starts.
    if (setup()) {
        pauseSelection=-1;
        action(Action::Back);
    }
}

void Game::roomRegroup(Race& next) const {
    for (int slot=0;slot<next.company;++slot) {
        auto& r=next.rivals[slot];
        const auto& old=race.rivals[slot];
        r.driver=Race::Rival::Driver::Friend;
        r.here=r.solid=false;
        if (old.driver!=r.driver || !old.here) continue;
        r=old;
        r.progress={};
        r.progress.distance=OffCourse;
    }
    if (next.company) next.rivals.back().here=next.rivals.back().solid=false;
}

void Game::roomQuit() {
    Writer out(Kind::Quit);
    out.put(race.event);
    post(room,Room::Everyone,true,std::move(out));
    if (room.event.id==race.event) withdraw(*this,room.self);
}

void Game::roomFinish(int slot,float time) {
    const int entrant=slot<0 ? room.self : room.seat(slot);
    Writer out(Kind::Finish);
    out.put(race.event);
    out.put(std::uint8_t(entrant));
    out.put(time);
    post(room,Room::Everyone,true,std::move(out));
    if (slot<0) room.event.driving&=std::uint8_t(~(1u<<room.self));
}

void Game::roomTag() {
    const float clock=race.clock();
    if (race.mode!=Race::Mode::Chase || race.finished() || !race.rivals[race.foe].touched || clock<=0 || clock>race.limit()) return;
    if (!room.guest()) {
        judge(*this,room.self,clock);
        return;
    }
    if (race.stalled>0 && clock-race.stalled<.5f) return;
    race.stalled=clock; // Once is enough, unless we stay in contact without an answer.
    Writer out(Kind::Tag);
    out.put(race.event);
    out.put(clock);
    post(room,0,true,std::move(out));
}

} // namespace night

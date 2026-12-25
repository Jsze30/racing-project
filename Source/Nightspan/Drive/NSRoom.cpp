#include "NSGame.h"
#include "NSSpeedway.h"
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
    Ask,    // Guest to host: call an event.
    Start,  // Host: an event starts, or one more driver joins it.
    Finish, // Everyone: a car this Mac drives is across the line.
    Tag,    // Hunter to host.
    Verdict,// Host: how a Chase ended.
    Quit,   // Everyone: left the event.
    Traffic,// Reserved for the host's street traffic.
    Call,   // Host: an event somebody wants to start, and who has joined.
    Join    // Guest to host: in the event that was called, or in the one that is running.
};
enum class Outcome : std::uint8_t { Tagged=1, TimedOut, Abandoned };

constexpr double StateInterval=1./30, WorldInterval=.5;
constexpr double GridTime=5;        // From the start message to GO without the opening shots, enough to load the grid.
constexpr double TagGrace=.8;       // A tag made in time may arrive this much after the limit.
constexpr double AnswerTime=10;     // From the call to the start without those who haven't joined.
constexpr double Solid=.5, Shown=1.5; // Seconds of silence before a car can't be hit, then vanishes.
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
    // A knock is over by the time it is read. Don't carry it on. The Speedway's banking alone holds a fast car at 5 g,
    // and the fastest ones brake with 6.
    return std::abs(pull.x)>70.f || std::abs(pull.y)>70.f ? V2{} : pull;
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
            if (under>0 && under<1.5f && speedway::lakeDepth(f.p.xy())<=0) { // A lake lets it sink.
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

float pushing(float age) {return age<Push ? 1.f : std::exp((Push-age)/Ease);}

// A real blow of ours that the other Mac never confirmed.
bool unanswered(const Feed::Push& push,double time) {return push.until>push.time && push.until<=time && len2(push.velocity)>1.f;}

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
    bool crash=len(change)>45.f*std::min(since,.5f)+1.5f;
    // A blow he never felt ends just as suddenly.
    for (const auto& push:f.pushes) crash|=unanswered(push,stamp) && !unanswered(push,f.time);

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
    // Without his brakes only something in his way slows him harder, and that is over soon.
    f.along=c.brake>0 || f.handbrake ? c.along : std::max(c.along,-12.f);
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
        carry(city,f,car.road,step,pushing(age));
        for (const auto& push:f.pushes) if (push.time>at && push.time<=at+step && push.until>push.time) knock(push);
        at+=step;
    }
    // On a fast connection it can be newer than the step this Mac is at.
    if (now<stamp) carry(city,f,car.road,float(now-stamp));
    r.progress.distance=c.distance+len(f.velocity.xy())*float(std::min(.3,now-stamp));

    f.drift=shown-bodyOrigin(f);
    if (cut || len2(f.drift)>40.f*40.f) {
        f.drift=f.driftRate=f.twist=f.twistRate={};
        car.yaw=c.yaw; // storeAxes keeps to the side it finds, so facing the other way would count as lying on the roof.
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
    // Something holds him when he did not feel the last blow, so he stays where he says he is.
    const bool held=std::any_of(f.pushes.begin(),f.pushes.end(),[&](const Feed::Push& push) {return unanswered(push,f.time) && now-push.until<.5;});
    if (r.touched && !held) {
        auto& last=f.pushes[(f.pushed+f.pushes.size()-1)%f.pushes.size()];
        auto& push=now-last.time<.025 && last.until>last.time && len2(r.shove)<.25f ? last : f.pushes[f.pushed++%f.pushes.size()];
        if (&push!=&last) push={};
        const bool dated=len2(push.velocity)>.25f;
        push.time=now-FixedDt;
        push.velocity+=r.shove;
        push.spin+=r.swing;
        // The other Mac can meet the same bumper a moment later than we did.
        if (!dated) push.until=push.time+(len2(push.velocity)>.25f ? .10 : .001);
        f.velocity+=V3{r.shove,0};
        f.spin.z+=r.swing;
    }
    r.touched=false;
    r.shove={};
    r.swing=0;
    if (now>f.until) {
        r.here=r.solid=false;
        return;
    }
    if (f.time<0) return; // On the grid, not heard from yet.
    const float age=float(now-f.time);
    carry(*game.city,f,r.car.road,FixedDt,pushing(age));
    // Close what is left of a gap no harder than a car can move by itself.
    // Each axis by itself, or a body rocking on its springs leaves nothing for the heading.
    const auto settle=[](V3& gap,V3& rate,float hardest) {
        for (float V3::*axis:{&V3::x,&V3::y,&V3::z}) {
            const float size=std::abs(gap.*axis),closing=std::min(12.f*size,std::sqrt(1.2f*hardest*size));
            rate.*axis+=clamp((std::copysign(closing,-(gap.*axis))-rate.*axis)*48.f,-hardest,hardest)*FixedDt;
            gap.*axis+=rate.*axis*FixedDt;
        }
    };
    settle(f.drift,f.driftRate,30.f);
    settle(f.twist,f.twistRate,25.f);
    dress(r,FixedDt);
    Vehicle& car=r.car;
    if (!car.overboard) car.waterTime=-1;
    else if (car.waterTime>=0) car.waterTime+=FixedDt;
    else if (const float level=waterLevel(car.p.xy()); car.p.z<=level) {
        car.splashOrigin={car.p.xy(),level};
        car.entryVelocity=car.velocity;
        car.waterTime=0;
    }
    r.speed=len(f.velocity.xy());
    if (r.progress.distance>OffCourse) r.progress.distance+=r.speed*FixedDt;
    if (age>Solid || r.car.overboard) r.solid=false;
    else if (!r.solid) r.solid=!overlaps(game.player,r.car,.12f);
}

// A whole event as it is announced.
struct Lineup {
    std::uint8_t id=0;
    std::uint8_t people=0,driving=0,present=0; // One bit per seat: in the event, not yet across the line, and in the room. The rest are computers.
    std::uint8_t lead=0; // Drives the computers.
    std::int8_t late=-1; // The seat that joins while it is running.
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
    for (std::uint8_t v:{line.id,line.people,line.driving,line.present,line.lead}) out.put(v);
    out.put(line.late);
    out.put(line.go);
    writePlan(out,line.plan);
    for (int i=0;i<Handling::Count;++i) out.put(std::uint8_t(line.rules.at(i)));
    for (const auto& list:{line.model,line.paint,line.grid}) for (std::uint8_t v:list) out.put(v);
    if (line.plan.mode) for (const Spawn& spot:line.spots) out.put(spot);
}

Lineup readLineup(Reader& in,const City& city) {
    Lineup line;
    for (std::uint8_t* v:{&line.id,&line.people,&line.driving,&line.present}) *v=in.get<std::uint8_t>();
    line.lead=std::uint8_t(in.below(Room::Seats));
    line.late=in.get<std::int8_t>();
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
    if (!line.id || !((line.people>>line.lead)&1) || (line.people&~line.present) || (line.driving&~line.people) ||
        line.late<-1 || line.late>=Room::Seats || (line.late>=0 && !((line.people>>line.late)&1))) in.good=false;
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

constexpr std::uint8_t bit(int seat) {return std::uint8_t(1u<<seat);}

// The computers drive on the lead's Mac. A new lead takes them on from where they were seen last.
void handOver(Game& game) {
    Race& race=game.race;
    const Room& room=game.room;
    if (!race.event || race.event!=room.event.id || race.tag()) return;
    const bool ours=room.event.lead==room.self;
    const Course& course=game.city->courses[race.course];
    for (auto& r:race.rivals) {
        if (r.driver==Driver::Friend || ours!=r.remote()) continue;
        r.driver=ours ? Driver::Computer : Driver::Host;
        r.here=true;
        r.solid=ours;
        r.previous=r.car;
        if (!ours) {
            r.feed={.until=room.time+Shown,.cuts=r.cuts};
            continue;
        }
        r.cuts=r.feed.cuts;
        r.feed={.p=r.car.p,.heard=r.car.velocity.xy(),.heardAt=room.time};
        r.car.freeTime=-1;
        r.car.tumbling=false;
        r.blocked=0;
        auto& p=r.progress;
        const float at=std::max(0.f,p.distance),lap=course.length();
        p.splits.assign(std::size_t(std::clamp(int(at/lap),0,course.laps-1)),0.f);
        const float s=at-lap*float(p.splits.size());
        const auto& gates=course.checkpoints;
        p.next=std::min(int(std::upper_bound(gates.begin(),gates.end(),s)-gates.begin()),int(gates.size())-1);
        const Hit axis=course.at(std::min(s,lap));
        r.offset=cross(unit(axis.tangent.xy()),(r.car.p-axis.p).xy());
    }
}

// The same on the host and on every guest.
void enter(Game& game,const Lineup& line) {
    Room& room=game.room;
    const Race& old=game.race;
    const Mode asked=Mode(line.plan.mode);
    const bool tag=asked!=Mode::Circuit,late=line.id==room.event.id;
    if (late) {
        if (line.late<0 || room.event.over) return;
        room.event.racing|=bit(line.late);
        room.event.driving|=bit(line.late);
        room.event.lead=(room.event.racing>>line.lead)&1 ? line.lead : std::countr_zero(room.event.racing);
        handOver(game);
    } else {
        room.plan=line.plan;
        room.event={line.id,tag,false,tag ? line.plan.runner : -1,line.lead,line.go,
                    60.f*Race::minutes[line.plan.duration],line.people,line.driving,false};
        room.call={};
        room.wish.reset();
    }
    if (late ? line.late!=room.self : !((line.people>>room.self)&1)) {
        if (!late || old.event!=line.id) return;
        // The one who joins takes over from the computer in their place.
        auto& r=game.race.rivals[room.slot(line.late)];
        if (r.driver==Driver::Friend) return;
        r={.driver=Driver::Friend,.here=false,.solid=false};
        r.progress.distance=OffCourse;
        return;
    }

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
    next.elapsed=float(room.time-line.go);
    if (!late) next.elapsed=std::min(-FixedDt,next.elapsed);
    next.grid.back()=line.grid[room.self];
    if (tag && line.plan.runner!=room.self) next.foe=room.slot(line.plan.runner);
    game.roomRegroup(next);
    for (int slot=0;slot<int(next.rivals.size());++slot) {
        const int entrant=room.seat(slot);
        auto& r=next.rivals[slot];
        next.grid[slot]=line.grid[entrant];
        const auto in=[&](std::uint8_t seats) {return entrant<Room::Seats && ((seats>>entrant)&1);};
        // Whoever isn't in the event drives on, and so do those who raced before we came.
        if (in(line.present) ? late || !in(line.people) : tag) continue;
        r={};
        r.finish=line.paint[entrant];
        r.driver=in(line.people) ? Driver::Friend : line.lead==room.self ? Driver::Computer : Driver::Host;
        r.here=!late;
        r.feed.until=line.go+Shown;
        r.feed.cuts=old.rivals[slot].feed.cuts;
        r.car=spawnVehicle(Model(line.model[entrant]),tag ? line.spots[entrant] : Spawn{});
        r.car.p.z+=tag ? 0.f : 1.e4f; // Out of the way until the grid is set.
    }
    if (tag) next.rivals.back().driver=Driver::Friend;
    game.eventSelection=game.eventParent=-1;
    // A hunter who joins later comes from wherever they are, but waits like the others until the runner has left.
    const Spawn box=!tag ? Spawn{} : !late ? line.spots[room.self] :
        next.elapsed<Race::HeadStart ? game.waypoint(game.player.p.xy(),game.player.road) : Spawn{};
    game.lineUp(std::move(next),box);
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
    const auto& from=game.room.seen[seat];
    for (int i=0;i<count && in.good;++i) {
        const V3 base=in.point(*game.city);
        V2 way;
        way.x=in.unpack<std::int8_t>(127);
        way.y=in.unpack<std::int8_t>(127);
        const float speed=in.unpack<std::uint8_t>(2),age=in.unpack<std::uint16_t>(100);
        auto& broken=game.traffic.broken;
        if (!in.good || broken.size()>=BreakLimit) return;
        // A guest can only break what is within reach of their car.
        if (!host && (from.time<game.room.time-Shown || len2(from.p-base)>60.f*60.f)) continue;
        if (std::any_of(broken.begin(),broken.end(),[&](const Breakage& hit) {return hit.matches(base);})) continue;
        if (const Footprint* prop=fixtureAt(*game.city,base))
            broken.push_back({*prop,unit(way,{1,0}),speed,
                clamp(age+float(game.room.time-stamp),float(FixedDt),60.f),0});
    }
}

// Someone is out of the event, on their own request or because they left the room.
void withdraw(Game& game,int seat) {
    Room& room=game.room;
    Race& race=game.race;
    room.event.racing&=std::uint8_t(~bit(seat));
    room.event.driving&=std::uint8_t(~bit(seat));
    if (seat==room.event.lead && room.event.racing) room.event.lead=std::countr_zero(room.event.racing);
    if (!race.event || race.event!=room.event.id || seat==room.self) return;
    if (auto& r=race.rivals[room.slot(seat)]; r.driver==Driver::Friend) r.progress.distance=OffCourse;
    handOver(game);
}

void hearCars(Game& game,int seat,Reader& in) {
    Room& room=game.room;
    Race& race=game.race;
    const int event=in.get<std::uint8_t>();
    const double stamp=in.get<double>();
    if (!in.good || stamp>room.time+.5 || stamp<room.time-Shown) return;
    for (int i=0;i<Race::Field && !in.bytes.empty();++i) {
        const int entrant=in.below(Race::Field);
        const CarState car=readCar(in,*game.city);
        if (!in.good || entrant==room.self) return;
        auto& r=race.rivals[room.slot(entrant)];
        if (entrant==seat) {
            auto& last=room.seen[seat];
            if (stamp>last.time) {
                last.time=stamp;
                last.p=car.p;
                last.model=std::uint8_t(car.model);
                last.paint=std::uint8_t(car.paint);
                // Their word that they left can cross ours that they are in.
                if (event==room.event.id || last.away<0 || !((room.event.racing>>seat)&1)) last.away=stamp;
                else if (stamp-last.away>4) withdraw(game,seat);
            }
            if (r.driver!=Driver::Friend) continue; // A computer took the place before they joined.
            // Old news from before the start.
            const bool racing=race.event && ((room.event.racing>>seat)&1);
            if (racing && event!=race.event) continue;
            if (stamp<=r.feed.time) continue;
            hear(*game.city,r,car,stamp,room.time);
            if (!race.event || event!=race.event) r.progress.distance=OffCourse;
        } else {
            // A late state must not bring back the rivals of a lead who has left the event.
            if (seat!=room.event.lead || !race.event || event!=race.event || event!=room.event.id || r.driver!=Driver::Host ||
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
    const auto place=[&](int who) {return who==room.self ? game.player.p : room.seen[who].p;};
    if (len2(place(seat)-place(event.runner))>70.f*70.f) return;
    verdict(game,Outcome::Tagged,time);
}

// A state that the next one replaces, unlike an event, which has to arrive.
bool fleeting(const Room::Message& message) {
    return !message.bytes.empty() && (message.bytes[0]==std::uint8_t(Kind::Cars) || message.bytes[0]==std::uint8_t(Kind::World));
}

void post(Game& game,std::uint8_t to,const Lineup& line) {
    Writer out(Kind::Start);
    writeLineup(out,line);
    if (to==Room::Everyone) game.room.lineup=out.bytes;
    post(game.room,to,true,std::move(out));
}

// The event as it stands now, for someone who comes later.
Lineup running(const Game& game) {
    Reader in{game.room.lineup};
    in.get<Kind>();
    Lineup line=readLineup(in,*game.city);
    line.people=game.room.event.racing;
    line.driving=game.room.event.driving;
    line.lead=std::uint8_t(game.room.event.lead);
    line.late=-1;
    return line;
}

void start(Game& game) {
    Room& room=game.room;
    Race& race=game.race;
    Room::Plan plan=room.call.plan;
    const int by=room.call.by;
    Lineup line;
    line.id=room.call.id;
    line.people=line.driving=room.call.joined;
    line.present=room.members;
    line.lead=std::uint8_t(std::countr_zero(line.people));
    const Mode mode=Mode(plan.mode);

    room.started=room.time;
    line.go=room.time+(plan.intro ? 3+Race::Intro : GridTime);
    line.rules=game.handling;
    for (int who=0;who<Room::Seats;++who) if ((line.people>>who)&1) {
        const bool you=who==room.self;
        line.model[who]=who==by ? plan.model : you ? std::uint8_t(game.player.model) : room.seen[who].model;
        line.paint[who]=you ? std::uint8_t(game.finishes[line.model[who]]) : room.seen[who].paint;
    }
    if (mode==Mode::Circuit) {
        plan.runner=-1;
        // People share the back rows and move up a place every race. The places of friends who aren't in it stay empty behind them.
        const int people=std::popcount(line.people),watching=std::popcount(line.present)-people,front=Race::Field-watching-people;
        const auto field=game.opponents(game.city->courses[plan.course],Model(line.model[line.lead]));
        int person=line.id,watcher=Race::Field-watching,computer=0;
        for (int entrant=0;entrant<Race::Field;++entrant) {
            const auto in=[&](std::uint8_t seats) {return entrant<Room::Seats && ((seats>>entrant)&1);};
            line.grid[entrant]=std::uint8_t(in(line.people) ? front+person++%people : in(line.present) ? watcher++ : computer++);
            if (in(line.present)) continue;
            const int i=line.grid[entrant];
            line.model[entrant]=std::uint8_t(field[(plan.course*3+i)%field.size()]);
            line.paint[entrant]=std::uint8_t((plan.course+i*3+1)%FinishCount);
        }
    } else {
        for (int i=0;i<Race::Field;++i) line.grid[i]=std::uint8_t(i);
        if (plan.runner<0 || !((line.people>>plan.runner)&1)) {
            plan.runner=std::int8_t(by);
            if (mode==Mode::Chase) for (int who=Room::Seats-1;who>=0;--who)
                if (who!=by && ((line.people>>who)&1)) plan.runner=std::int8_t(who);
        }
        // The runner and one hunter share the line, whoever asked first among the rest.
        std::vector<int> hunters;
        std::vector<Model> models;
        for (int who=0;who<Room::Seats;++who) if (who!=plan.runner && ((line.people>>who)&1)) hunters.push_back(who);
        if (const auto first=std::find(hunters.begin(),hunters.end(),by); first!=hunters.end()) std::iter_swap(hunters.begin(),first);
        for (std::size_t i=1;i<hunters.size();++i) models.push_back(Model(line.model[hunters[i]]));
        // The host may be in a race of their own.
        const auto mine=std::pair{race.origin,race.choice};
        race.origin=plan.origin;
        race.choice=Model(line.model[plan.runner]);
        const auto front=game.chaseGrid();
        const auto pack=game.chasePack(front,front[0].p,models);
        std::tie(race.origin,race.choice)=mine;
        line.spots.fill(plan.origin);
        line.spots[plan.runner]=pack[0];
        for (std::size_t i=0;i<hunters.size();++i) line.spots[hunters[i]]=pack[i+1];
    }
    line.plan=plan;
    enter(game,line);
    post(game,Room::Everyone,line);
}

// Everyone hears of a call, of who has joined it, and when it is off.
void sendCall(Game& game,std::uint8_t to=Room::Everyone) {
    const Room::Call& call=game.room.call;
    Writer out(Kind::Call);
    out.put(call.id);
    if (call.id) {
        out.put(call.joined);
        out.put(std::uint8_t(call.by));
        out.put(call.until);
        writePlan(out,call.plan);
    }
    post(game.room,to,true,std::move(out));
}

void callOff(Game& game) {
    if (game.room.call.by==game.room.self) game.notify("Nobody joined");
    game.room.call={};
    sendCall(game);
}

void hearCall(Game& game,Reader& in) {
    Room& room=game.room;
    Room::Call call;
    call.id=in.get<std::uint8_t>();
    if (call.id) {
        call.joined=in.get<std::uint8_t>();
        call.by=in.below(Room::Seats);
        call.until=in.get<double>();
        call.plan=readPlan(in,*game.city);
    }
    if (!in.done() || (call.id && call.id==room.event.id) || call.until>room.time+2*AnswerTime) return;
    if (call.id && call.id==room.call.id) call.joined|=room.call.joined&bit(room.self); // Our answer may still be on its way.
    if (!call.id && room.call.id && room.call.by==room.self) game.notify("Nobody joined");
    room.call=call;
}

// Go as soon as nobody is missing. Only those who raced last time have to agree to another go.
void answered(Game& game) {
    Room& room=game.room;
    Room::Call& call=room.call;
    if (!call.id) return;
    call.joined&=room.members;
    const std::uint8_t awaited=call.plan.intro ? room.members : std::uint8_t(room.event.racing&room.members);
    if (!((call.joined>>call.by)&1)) callOff(game);
    else if (room.time<call.until && (awaited&~call.joined)) return;
    else if (call.plan.mode && std::has_single_bit(call.joined)) callOff(game); // A Chase takes two.
    else start(game);
}

// Into the event that was called, or the one that is running.
void join(Game& game,int seat,int id) {
    Room& room=game.room;
    if (room.call.id && id==room.call.id) {
        if ((room.call.joined>>seat)&1) return;
        room.call.joined|=bit(seat);
        sendCall(game);
        answered(game);
    } else if (id==room.event.id && game.eventOpen(seat) && (seat==room.self || room.seen[seat].time>=0)) {
        Lineup line=running(game);
        line.late=std::int8_t(seat);
        line.people|=bit(seat);
        line.driving|=bit(seat);
        line.present|=bit(seat);
        line.model[seat]=seat==room.self ? std::uint8_t(game.player.model) : room.seen[seat].model;
        line.paint[seat]=seat==room.self ? std::uint8_t(game.finishes[line.model[seat]]) : room.seen[seat].paint;
        enter(game,line);
        post(game,Room::Everyone,line);
    }
}

// Is anybody but this seat in the middle of the event?
bool busy(const Room& room,int seat) {return (room.event.driving&~bit(seat))!=0;}

void consider(Game& game,const Room::Plan& plan,int seat) {
    Room& room=game.room;
    if (seat!=room.self && room.time-room.started<2 && room.started>0) return;
    if (room.call.id) {
        // Two friends with the same idea.
        const Room::Plan& other=room.call.plan;
        if (plan.mode ? other.mode!=0 : !other.mode && plan.course==other.course) join(game,seat,room.call.id);
        return;
    }
    // The host can take everyone back to the grid in the middle of a race.
    const bool reset=seat==room.self && !plan.intro && ((room.event.driving>>seat)&1);
    if (busy(room,seat) && !reset) {
        room.wish=plan;
        room.wishSeat=seat;
        return;
    }
    room.issued=std::uint8_t(room.issued==255 ? 1 : room.issued+1);
    room.call={room.issued,reset ? std::uint8_t(room.event.racing&room.members) : bit(seat),seat,room.time+AnswerTime,plan};
    answered(game);
    if (room.call.id) sendCall(game);
}

void hearFinish(Game& game,int seat,Reader& in) {
    Room& room=game.room;
    Race& race=game.race;
    const int event=in.get<std::uint8_t>(),entrant=in.below(Race::Field);
    const float time=in.get<float>();
    if (!in.done() || event!=room.event.id || room.event.tag) return;
    const bool computer=entrant==Race::Field-1 || !((room.event.racing>>entrant)&1);
    if (computer ? seat!=room.event.lead : entrant!=seat) return;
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
        if (host && in.done() && (line.id!=game.race.event || line.late>=0) && line.go>room.time-3600 && line.go<room.time+30) enter(game,line);
        break;
    }
    case Kind::Call: if (host) hearCall(game,in); break;
    case Kind::Join: {
        const int id=in.get<std::uint8_t>();
        if (!room.guest() && in.done()) join(game,seat,id);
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
    room.known=bit(room.self);
    room.event={};
    room.call={};
    room.seen={};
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
    room.call={};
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
    if (race.active && race.event && !race.tag()) for (int slot=0;slot<int(race.rivals.size());++slot) {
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
    answered(game);
    if (room.wish && !room.member(room.wishSeat)) room.wish.reset();
    if (room.wish && !room.call.id && !busy(room,room.wishSeat)) {
        const Room::Plan plan=*room.wish;
        room.wish.reset();
        consider(game,plan,room.wishSeat);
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
        if (seat==room.self || !((room.known^room.members)&bit(seat))) continue;
        room.known^=bit(seat);
        auto& r=race.rivals[room.slot(seat)];
        if (room.known&bit(seat)) {
            room.budget[seat]=60;
            room.seen[seat]={};
            if (r.driver==Race::Rival::Driver::Friend) r.feed={};
            if (!room.guest()) {
                sendWorld(*this,std::uint8_t(seat));
                roomBreaks(std::uint8_t(seat),true);
                if (room.call.id) sendCall(*this,std::uint8_t(seat));
                if (room.event.racing && !room.event.over) post(*this,std::uint8_t(seat),running(*this));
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
        if (!race.event || room.event.lead==room.self) for (auto& r:race.rivals) if (r.remote() && r.here && r.progress.distance>OffCourse) {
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

bool Game::eventOpen(int seat) const {
    const Room::Event& event=room.event;
    if (!event.id || event.over || !event.racing || ((event.racing>>seat)&1)) return false;
    // A race is open until the first one is home, a Chase while there is time left to catch anybody.
    return event.tag ? room.time<event.go+Race::HeadStart+event.limit-15 : event.driving==event.racing;
}

std::optional<Game::Invitation> Game::invitation() const {
    if (!room.together()) return {};
    const Room::Call& call=room.call;
    if (call.id) return Invitation{call.by,&call.plan,float(std::max(0.,call.until-room.time)),((call.joined>>room.self)&1)!=0,false};
    if (!eventOpen(room.self)) return {};
    return Invitation{room.event.lead,&room.plan,0,false,true};
}

void Game::joinEvent() {
    const auto call=invitation();
    if (!call || call->joined) return;
    const std::uint8_t id=call->running ? room.event.id : room.call.id;
    if (!room.guest()) {
        join(*this,room.self,id);
        return;
    }
    if (!call->running) room.call.joined|=bit(room.self);
    Writer out(Kind::Join);
    out.put(id);
    post(room,0,true,std::move(out));
}

void Game::roomRequest(bool again,bool intro) {
    Room::Plan plan;
    if (again && race.event==room.event.id) plan=room.plan;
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
    if (room.guest()) {
        if (busy(room,room.self)) notify("Starts when everyone is done");
        Writer out(Kind::Ask);
        writePlan(out,plan);
        post(room,0,true,std::move(out));
    } else {
        consider(*this,plan,room.self);
        if (room.wish && room.wishSeat==room.self) notify("Starts when everyone is done");
    }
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
    if (room.event.id!=race.event) return;
    withdraw(*this,room.self);
    room.event.left=true;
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

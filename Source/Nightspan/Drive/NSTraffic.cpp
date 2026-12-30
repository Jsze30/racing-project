#include "NSGame.h"

namespace night {

float TrafficCar::mass() const { return style==1 ? 1700.f : 1300.f; }
float TrafficCar::gyration() const { return .56f*halfLength(); }
static float signOfTravel(const TrafficCar& c) { return c.forward ? 1.f : -1.f; }

// Metres a car can move over to the curb without touching it. The inner lanes have none.
static float shoulder(const Road& r,const TrafficCar& c) {
    return c.lane+1<r.lanes ? 0.f : clamp(r.halfWidth-r.laneOffset(c.lane)-c.halfWidth()-.2f,0.f,1.2f);
}

float TrafficCar::laneOffset(const Road& street,float later) const {
    return street.laneOffset(lane)+(aside.x>0 || aside.y>0 ? smooth(0,1,aside.x+aside.y*later)*shoulder(street,*this) : 0.f);
}

// The player first, then every rival during a race and every friend in a room.
struct Racer {
    const Vehicle* car=nullptr;
    Hit road{};
    const Sight* sight=nullptr; // A person, even when driving in another event.
    int limit=0,nearby=0,inRange=0; // Only drivers on this street count towards its population.
    bool withinHorizon(V3 p) const {return len2(p-car->p)<=Traffic::Horizon*Traffic::Horizon;}
    bool hasRoom(V3 p,const TrafficCar* replace=nullptr) const {
        return limit<=0 || nearby<limit || !Traffic::around(*car,p) || (replace && Traffic::around(*car,replace->p));
    }
    void count(V3 p,int change) {
        if (Traffic::around(*car,p)) nearby+=change;
        if (withinHorizon(p)) inRange+=change;
    }
};
using Racers=std::span<const Racer>;

static float setback(const City& city,int node,const Road& r);

// Pitch, roll and height that set the wheels on the ground. An even lane needs no samples.
V3 trafficStance(const City& city,const TrafficCar& car) {
    float bank=city.roads[car.road].bank(car.s)*signOfTravel(car);
    if (car.node>=0 && car.progress>0) {
        // The connector eases one road's bank into the next.
        const Road& out=city.roads[car.next];
        const float entry=setback(city,car.node,out);
        const float exit=out.a==car.node ? out.bank(entry) : -out.bank(out.length()-entry);
        bank=lerp(bank,exit,car.progress);
    }
    const V3 level{car.pitch,bank,0};
    // A car on its way back stands like the others by the time it reaches its lane.
    const float loose=car.hold>=0 ? 0.f : car.desired>0 ? smooth(1.f,.6f,car.progress) : 1.f;
    const float fit=lerp(smooth(.01f,.035f,std::max(std::abs(car.pitch),std::abs(bank))),1.f,loose);
    if (fit==0) return level;

    // A skid can leave one side on the sidewalk. Fit the rendered shell and
    // its wheel mounts together without moving the collision sweep off the road.
    const Frame lane=pose(car.p,car.yaw,car.pitch,bank);
    const Spec& s=car.chassis();
    float rise=0,fore=0,across=0;
    for (int i=0;i<4;++i) {
        const bool front=i%2!=0;
        const float x=front ? .5f : -.5f, y=i<2 ? -.5f : .5f;
        const V3 contact=lane.point({x*s.wheelbase,y*s.track,0});
        const Hit hit=city.sample(contact,car.road);
        const float radius=rollingRadius(s,car.damage,TrafficCar::corner(i));
        const float z=city.tireHeight(contact,hit,radius)-car.p.z;
        if (std::abs(z)>.6f) return level; // A lower deck cannot support this wheel.
        rise+=.25f*z;
        fore+=x*z;
        across-=y*z;
    }
    const float pitch=std::asin(clamp(fore/s.wheelbase,-1.f,1.f));
    const float roll=std::asin(clamp(across/(s.track*std::cos(pitch)),-1.f,1.f));
    return lerp(level,{pitch,roll,rise},fit);
}

Frame trafficFrame(const City& city,const TrafficCar& car) {
    if (car.road<0 || std::size_t(car.road)>=city.roads.size()) return pose(car.p,car.yaw,car.pitch);
    const V3 stance=car.hold<0 ? car.stance : trafficStance(city,car);
    return pose(car.p+Up*stance.z,car.yaw,stance.x,stance.y);
}

static int destination(const Road& r,bool forward) { return forward ? r.b : r.a; }
static float stationFrom(const Road& r,int node,float distance) {
    return r.a==node ? distance : r.length()-distance;
}
static V3 outward(const Road& r,int node) {
    return r.a==node ? r.tangent(0) : -r.tangent(r.length());
}

// Reserve the garage apron, Highbank's one-way lookout and the race track for the player.
// The first two taper into a through lane before the junction center.
static bool pullout(const City& city,int road) {
    const Road& r=city.roads[road];
    return road==city.garage.road || r.kind==Street::Track || (r.kind==Street::Local && r.oneWay);
}

static int priority(const Road& r) {
    if (r.kind==Street::Express) return 3;
    if (r.kind==Street::Avenue) return 2;
    if (r.kind==Street::Ramp) return 1;
    return 0;
}

static bool arterial(const City& city,int node,int road) {
    // At a crossing of two avenues keep the quay spine on the coordinated phase.
    const Junction& j=city.nodes[node];
    int major=road;
    for (int i:j.roads) {
        int rank=priority(city.roads[i]), best=priority(city.roads[major]);
        if (rank>best || (rank==best && std::abs(outward(city.roads[i],node).y)>
                                        std::abs(outward(city.roads[major],node).y))) major=i;
    }
    return std::abs(dot(outward(city.roads[road],node),outward(city.roads[major],node)))>.7f;
}

static int phaseTick(const Junction& j,double seconds) {
    auto tick=std::llround(seconds*120)-std::llround(j.phase*120.);
    return static_cast<int>((tick%7200+7200)%7200);
}

static int greenStart(bool major,bool leftTurn) {
    return (leftTurn ? (major ? 24 : 50) : (major ? 0 : 34))*120;
}

static int greenEnd(bool major,bool leftTurn) {
    return greenStart(major,leftTurn)+(leftTurn ? 6 : (major ? 20 : 12))*120;
}

static bool majorPhase(const City& city,int node,int road,int tick) {
    const Junction& j=city.nodes[node];
    // A one-way exit off a through road brings no cross traffic. Its two
    // opposing approaches can use both halves of the signal cycle.
    if (j.roads.size()==3) {
        for (int i=0;i<3;++i) {
            const Road& arm=city.roads[j.roads[i]];
            if (!arm.oneWay || arm.a!=node) continue;
            const Road& a=city.roads[j.roads[(i+1)%3]];
            const Road& b=city.roads[j.roads[(i+2)%3]];
            if (!a.oneWay && !b.oneWay && dot(outward(a,node),outward(b,node))<-.9f)
                return tick<greenStart(false,false);
        }
    }
    return arterial(city,node,road);
}

Light signalAt(const City& city,int node,int road,double seconds,bool leftTurn) {
    if (node<0 || node>=static_cast<int>(city.nodes.size()) || road<0 ||
        road>=static_cast<int>(city.roads.size()) || !city.nodes[node].signal)
        return Light::Uncontrolled;
    // The circular head and the protected arrow never grant the same
    // approach green together. Drivers and lamp faces use the same clock.
    const int phase=phaseTick(city.nodes[node],seconds);
    const bool major=majorPhase(city,node,road,phase);
    if (phase<greenStart(major,leftTurn)) return Light::Red;
    const int end=greenEnd(major,leftTurn);
    if (phase<end) return Light::Green;
    if (phase<end+3*120) return Light::Amber;
    return Light::Red;
}

// A gradual slip road can still overlap the outer lane 48 m from the
// fork. Start its curve farther out so it never cuts into the inner lane.
static float forkSetback(const Road& ramp,const Road& express,int node) {
    V2 delta=(ramp.at(stationFrom(ramp,node,48))-ramp.at(stationFrom(ramp,node,0))).xy();
    float offset=std::abs(cross(express.outwardAxis(node),delta));
    return offset<express.laneOffset(express.lanes-1)+3.f ? 80.f : 48.f;
}

// The connector starts at the upstream edge of the painted bar. Merges
// without a pavement cut still need room to reserve the shared lane.
static float setback(const City& city,int node,const Road& r) {
    float cut=junctionSetback(city,r,node);
    if (cut>0) return cut+.4f;
    float width=0;
    for (int i:city.nodes[node].roads) {
        const Road& arm=city.roads[i];
        // Reserve the merge from where the ramp is still separate. Otherwise
        // a merging car can run into a through car waiting nearer the node.
        if (r.kind==Street::Ramp && arm.kind==Street::Express)
            return std::min(r.length()*.35f,forkSetback(r,arm,node));
        if (r.kind==Street::Express && arm.kind==Street::Ramp && arm.b==node &&
            dot(outward(r,node),outward(arm,node))>.8f)
            return std::min(r.length()*.35f,forkSetback(arm,r,node));
        width=std::max(width,arm.halfWidth);
    }
    return std::min(r.length()*.35f,width+2.4f+2.4f);
}

static float toEntry(const City& city,const TrafficCar& c) {
    const Road& r=city.roads[c.road];
    return (c.forward ? r.length()-c.s : c.s)-setback(city,destination(r,c.forward),r);
}

static float fromExit(const City& city,const TrafficCar& c,int node) {
    const Road& r=city.roads[c.road];
    return (c.forward ? c.s : r.length()-c.s)-setback(city,node,r);
}

static int turnDirection(V3 incoming,V3 outgoing) {
    const float turn=cross(incoming.xy(),outgoing.xy());
    return turn>.35f ? 1 : turn<-.35f ? -1 : 0;
}

static int turnDirection(const City& city,const TrafficCar& c) {
    if (c.next<0) return 0;
    const Road& r=city.roads[c.road];
    int node=destination(r,c.forward);
    return turnDirection(-outward(r,node),outward(city.roads[c.next],node));
}

static int exitLane(const City& city,const TrafficCar& c) {
    int outer=city.roads[c.next].lanes-1;
    const Road& in=city.roads[c.road];
    if (in.lanes==outer+1 && city.nodes[destination(in,c.forward)].roads.size()==2) return c.lane;
    if (turnDirection(city,c)>0 || (in.kind==Street::Ramp && city.roads[c.next].kind==Street::Express)) return outer;
    return std::min(c.lane,outer);
}

static V3 curve(const TrafficCar& c,float t) {
    V3 a=lerp(c.start,c.c1,t), b=lerp(c.c1,c.c2,t), d=lerp(c.c2,c.end,t);
    return lerp(lerp(a,b,t),lerp(b,d,t),t);
}

static V3 derivative(const TrafficCar& c,float t) {
    V3 a=c.c1-c.start,b=c.c2-c.c1,d=c.end-c.c2;
    return 3.f*lerp(lerp(a,b,t),lerp(b,d,t),t);
}

// The unsteered rear axle follows the curve even in reverse. Sweep the
// whole body about that axle so the opposite overhang can swing clear.
static V3 recoveryCenter(const TrafficCar& c,float t) {
    const float offset=(c.desired<0 ? -.5f : .5f)*c.chassis().wheelbase;
    return curve(c,t)+V3{unit(derivative(c,t).xy())*offset,0};
}

static constexpr float steeringLock=.62f;

static float recoveryCurvature(const TrafficCar& c,float t,V2 tangent) {
    const V3 second=6.f*lerp((c.c2-c.c1)-(c.c1-c.start),(c.end-c.c2)-(c.c2-c.c1),t);
    return cross(tangent,second.xy())/std::max(.001f,len2(tangent)*len(tangent));
}

// Midpoint integration in arc length keeps speed continuous across the cut.
static float advanceCurve(TrafficCar& c,float travel) {
    float t=c.progress;
    float mid=std::min(1.f,t+.5f*travel/std::max(.01f,len(derivative(c,t))));
    float scale=std::max(.01f,len(derivative(c,mid)));
    c.progress=t+travel/scale;
    return scale;
}

// The lamp installer and the traffic planner must agree on legal exits.
static void forEachExit(const City& city,int node,int road,int lane,auto visit) {
    const Road& r=city.roads[road];
    const V3 incoming=-outward(r,node);
    for (int i:city.nodes[node].roads) {
        const Road& out=city.roads[i];
        if (i==road || (out.oneWay && out.a!=node) || out.length()<2) continue;
        if (pullout(city,i)) continue;
        const V3 outgoing=outward(out,node);
        const float alignment=dot(incoming,outgoing);
        const int turn=turnDirection(incoming,outgoing);
        if (alignment<-.85f || ((r.kind==Street::Express || out.kind==Street::Express) && alignment<=0)) continue;
        if (city.nodes[node].roads.size()>2) {
            if (turn<0 && lane!=0) continue;
            const bool fork=r.kind==Street::Express && out.kind==Street::Ramp;
            if ((turn>0 || fork) && lane!=r.lanes-1) continue;
        }
        visit(i,turn,alignment);
    }
}

// Whether street cars leave out this way from a junction, because of the barricades of a race.
static bool barred(const City& city,const Course* fenced,int node,int road) {
    return fenced && (fenced->leaves(node,road) || fenced->shut[road][city.roads[road].a==node]);
}

// On the way to a barricade, or where one may reach into the street behind it.
static bool shutIn(const City& city,const Course* fenced,const TrafficCar& c) {
    if (!fenced || c.road<0) return false;
    const Road& r=city.roads[c.road];
    return fenced->shut[c.road][c.forward] ||
        (fenced->leaves(destination(r,!c.forward),c.road) && (c.forward ? c.s : r.length()-c.s)<100);
}

void shutStreets(const City& city,Course& course) {
    if (course.closed()) return;
    course.shut.resize(city.roads.size());
    for (bool more=true;more;) {
        more=false;
        for (int id=0;id<int(city.roads.size());++id) for (int forward=city.roads[id].oneWay ? 1 : 0;forward<2;++forward) {
            const Road& road=city.roads[id];
            const int node=destination(road,forward);
            bool any=false,free=false;
            for (int lane=0;lane<road.lanes;++lane) forEachExit(city,node,id,lane,[&](int exit,int,float) {
                any=true;
                free|=!barred(city,&course,node,exit);
            });
            if (course.shut[id][forward] || (!course.leaves(node,id) && (!any || free))) continue;
            course.shut[id][forward]=more=true;
        }
    }
}

bool hasLeftTurn(const City& city,int node,int road) {
    if (node<0 || node>=int(city.nodes.size()) || road<0 || road>=int(city.roads.size())) return false;
    const Road& r=city.roads[road];
    if (node!=r.b && (node!=r.a || r.oneWay)) return false;
    bool left=false;
    forEachExit(city,node,road,0,[&](int,int turn,float){ left |= turn<0; });
    return left;
}

static bool sameApproach(const TrafficCar& c,const TrafficCar& other) {
    return c.road==other.road && c.forward==other.forward && c.lane==other.lane;
}

// A shared lane has no way past a driver waiting for the arrow. At the
// route choice, prefer the earlier through green if it would serve a queue.
static bool throughFirst(const City& city,const TrafficCar& c,int node,double time,
                         const std::vector<TrafficCar>& cars) {
    const Road& r=city.roads[c.road];
    const double arrival=time+toEntry(city,c)/r.limit;
    const int phase=phaseTick(city.nodes[node],arrival);
    const bool major=majorPhase(city,node,c.road,phase);
    if (phase>=greenEnd(major,false) && phase<greenEnd(major,true)) return false;
    if (r.lanes==1) return true;
    const int origin=destination(r,!c.forward);
    for (const TrafficCar& other:cars) {
        if (other.hold<0 || other.next<0) continue;
        if (sameApproach(c,other) && (other.s-c.s)*signOfTravel(c)<0 && turnDirection(city,other)==0)
            return true;
        if (other.next==c.road && destination(city.roads[other.road],other.forward)==origin &&
            exitLane(city,other)==c.lane) return true;
    }
    return false;
}

// The curve across the junction to the next road.
static void connect(const City& city,TrafficCar& c) {
    c.progress=c.arcLength=0;
    if (c.next<0) return;
    const Road& r=city.roads[c.road];
    const int node=destination(r,c.forward);
    const Road& out=city.roads[c.next];
    float s=stationFrom(r,node,setback(city,node,r));
    float e=stationFrom(out,node,setback(city,node,out));
    float sign=out.a==node ? 1.f : -1.f;
    c.start=r.surface(s,signOfTravel(c)*c.laneOffset(r));
    c.end=out.surface(e,sign*out.laneOffset(exitLane(city,c)));
    V3 f=r.tangent(s)*signOfTravel(c), g=out.tangent(e)*sign;
    float chord=len(c.end-c.start);
    float arm=chord*lerp(.39f,1.f/3.f,sat(dot(f,g)));
    c.c1=c.start+f*arm;
    c.c2=c.end-g*arm;
    V3 prev=c.start;
    int steps=std::max(16,static_cast<int>(std::ceil(2.f*(arm*2+len(c.c2-c.c1)))));
    for (int i=1;i<=steps;++i) {
        V3 p=curve(c,float(i)/steps);
        c.arcLength+=len(p-prev);
        prev=p;
    }
}

// Seconds at a bar without a light. After that the others let a driver in, and one who wants to turn left
// goes another way if there is one.
static constexpr float patience=8.f;

// A narrow street lets one car out every few seconds at best, and so does a slip road onto a full expressway. More than a few on
// their way would fill it from end to end.
// With one lane each way nobody gets past where two meet. So on the course of a race everyone goes the way the race does,
// nobody turns into a ramp of it that is one lane wide, and in a Chase, which can go anywhere, nobody turns into a narrow street.
// Nor does anyone drive up to a barricade.
static bool crowded(const City& city,int road,bool forward,const std::vector<TrafficCar>& cars,bool full,const Course* race,const Course* fenced) {
    const Road& r=city.roads[road];
    if (fenced && fenced->shut[road][forward]) return true;
    if (race && r.lanes==1 && std::ranges::count(race->itinerary,forward && !r.oneWay ? -road : road)) return true;
    if (!r.narrow() && !(full && r.kind==Street::Ramp && r.lanes==1)) return false;
    if (race && race->itinerary.empty()) return true;
    int coming=0;
    for (const TrafficCar& c:cars)
        coming+=c.node<0 && c.road==road ? c.forward==forward
                                         : c.next==road && destination(city.roads[c.road],c.forward)==destination(r,!forward);
    return coming>2+int(r.length()/400.f);
}

static void planMovement(const City& city,TrafficCar& c,Rng& rng,double time,
                         const std::vector<TrafficCar>& cars,bool full,const Course* race=nullptr,const Course* fenced=nullptr,bool spawning=false,int blocked=-1) {
    const Road& r=city.roads[c.road];
    const int node=destination(r,c.forward);
    c.next=-1;
    c.progress=c.arcLength=0;
    float total=0;
    int through=-1,landing=-1;
    const auto choose=[&](int lane) {forEachExit(city,node,c.road,lane,[&](int i,int turn,float alignment) {
        if (barred(city,fenced,node,i)) return;
        // Route around a jump's receiving road. A car already moving with
        // no other exit must carry on instead of stopping in the junction.
        if (race && race->jump && i==race->jump->landing.road) {
            landing=i;
            return;
        }
        if (turn==0 && alignment>.8f) through=i;
        const float weight=(turn<0 && c.hold>patience) || i==blocked || crowded(city,i,city.roads[i].a==node,cars,full,race,fenced) ? 1e-6f
                                                          : alignment>.8f && city.roads[i].kind==r.kind ? 5.f : 1.f;
        total+=weight;
        if (rng.value()*total<weight) c.next=i;
    });};
    choose(c.lane);
    // Between barricades the only way left may start from another lane.
    if (fenced || landing>=0) for (int lane=0;lane<r.lanes && c.next<0;++lane) choose(lane);
    if (!spawning && c.next<0) c.next=landing;
    if (c.next<0) return;
    const bool shared=city.nodes[node].signal && through>=0 && c.lane==0;
    if (shared && turnDirection(city,c)<0 && throughFirst(city,c,node,time,cars)) c.next=through;
    // Only choose a different lane before the car appears. Its final
    // pose still has to pass the normal headway and player checks.
    if (spawning && shared && r.lanes>1 && c.next==through) {
        for (const TrafficCar& other:cars) {
            if (!sameApproach(c,other) || other.hold<0 || other.node>=0 ||
                (other.s-c.s)*signOfTravel(c)<=0 || turnDirection(city,other)>=0) continue;
            forEachExit(city,node,c.road,r.lanes-1,[&](int i,int,float) {
                if (i==through) c.lane=r.lanes-1;
            });
            break;
        }
    }
    connect(city,c);
}

static constexpr float Slow=4.f; // m/s. Below that a car moves over less and less.

static void lanePose(const Road& r,TrafficCar& c) {
    V3 f=r.tangent(c.s)*signOfTravel(c);
    c.p=r.surface(c.s,signOfTravel(c)*c.laneOffset(r));
    c.yaw=heading(f.xy());
    if (c.aside.x>0) c.yaw+=6*c.aside.x*(1-c.aside.x)*c.aside.y*shoulder(r,c)/std::max(Slow,c.speed);
    c.pitch=std::atan2(f.z,len(f.xy()));
    c.velocity=f*c.speed;
}

// Reports the arrival on another road, where the driver has to choose the next exit.
static bool advance(const City& city,TrafficCar& c,float travel) {
    const Road& road=city.roads[c.road];
    if (c.progress==0) {
        float remaining=std::max(0.f,toEntry(city,c));
        // The bumper claims the junction. The axle midpoint stays on the
        // approach until it reaches the start of the connector.
        if (c.node<0 && c.next>=0 && travel>0 && travel>remaining-c.halfLength()) {
            c.node=destination(road,c.forward);
            c.hold=0;
        }
        if (travel<=remaining || c.next<0) {
            c.s+=signOfTravel(c)*std::min(travel,remaining);
            lanePose(road,c);
            return false;
        }
        c.s=stationFrom(road,c.node,setback(city,c.node,road));
        travel-=remaining;
        if (c.aside.x>0) connect(city,c); // From where it is, back into its lane.
        c.aside={};
    }
    float scale=advanceCurve(c,travel);
    if (c.progress<1) {
        V3 f=unit(derivative(c,c.progress));
        c.p=curve(c,c.progress);
        // A curve between two grades passes over a crest and through a dip.
        c.p.z=city.driveHeight(c.p,city.sample(c.p,c.road));
        c.yaw=heading(f.xy());
        c.pitch=std::atan2(f.z,len(f.xy()));
        c.velocity=f*c.speed;
        return false;
    }
    const Road& out=city.roads[c.next];
    c.lane=exitLane(city,c);
    c.road=c.next;
    c.forward=out.a==c.node;
    c.s=stationFrom(out,c.node,setback(city,c.node,out)+(c.progress-1)*scale);
    c.node=-1;
    c.indicator=0;
    lanePose(out,c);
    return true;
}

// The same with the body and the front wheels.
static bool roll(const City& city,TrafficCar& c,float travel,float accel,float dt) {
    const float previous=c.yaw,pitch=c.pitch;
    const bool arrived=advance(city,c,travel);
    const float turn=wrapAngle(c.yaw-previous);
    c.yawRate=clamp(turn/dt,-3.f,3.f);
    const float steer=std::atan(c.chassis().wheelbase*turn/std::max(.01f,travel));
    c.steer=damp(c.steer,clamp(steer,-steeringLock,steeringLock),9,dt);
    c.pitch=damp(pitch,c.pitch+accel*.004f,9,dt);
    return arrived;
}

static constexpr float standstillGap=2.f;
static constexpr float Berth=5.f; // More room behind a wreck, enough to pull out around it.
static constexpr float Merge=3.f,Aside=2.5f,Reverse=-1.6f; // m/s on the way back into a lane. Only the first one ends there.

// Keep the lane controller's steering path, but limit what the tires and
// motor can deliver. A flat on the undriven axle still costs corner speed.
struct DriveLimits {
    float acceleration=1.5f, braking=4.f, pace=1.f, scrub=6.5f;
};

static DriveLimits driveLimits(const Damage& d,const Spec& s) {
    auto grip=[&](int i) { return d.failed(i) ? .36f : 1.f-.31f*d.wheel[i]; };
    const float front=.5f*(grip(0)+grip(1)), rear=.5f*(grip(2)+grip(3));
    const float flats=.5f*lerp(float(d.failed(2)+d.failed(3)),float(d.failed(0)+d.failed(1)),s.frontWeight);
    const float drag=.16f*Gravity*flats;
    const float power=(1.f-d.powerLoss)*(1.f-smooth(.55f,.82f,d.heat));
    DriveLimits limits;
    const float drive=power*lerp(rear,front,s.driveFront);
    limits.acceleration*=drive/(1.f+drag/limits.acceleration);
    // Preserve the 2 m/s² planned stop, losing emergency reserve first.
    limits.braking=lerp(2.f,limits.braking,lerp(rear,front,s.brakeBias()));
    const bool wreck=d.lost(0) || d.lost(1) || d.lost(2) || d.lost(3); // Nobody drives on without a wheel.
    limits.pace=wreck ? 0.f : std::sqrt(power*std::min(front,rear));
    limits.scrub=limits.scrub*lerp(rear,front,s.frontWeight)+drag;
    return limits;
}

// Brake at 2 m/s² to leave the usual following gap before the bar.
static float stoppingSpeedSquared(float bumperGap) {
    return 4*std::max(0.f,bumperGap-standstillGap);
}

// At 60 km/h the three-second amber covers 50 m, roughly the
// distance to react and brake at 3 m/s².
static constexpr float signalSpeed=60/3.6f;

// On full streets some are in a hurry, some are not, and the inner lane is the fast one.
static float cruiseSpeed(const City& city,const TrafficCar& c,bool varied) {
    const Road& r=city.roads[c.road];
    float pace=.9f+.1f*(mixBits(c.id)%101)/100.f;
    if (varied) pace=2.8f*pace-1.7f+(r.lanes<2 ? 0.f : c.lane==0 ? .06f : -.04f);
    float limit=(varied && c.progress>0 && r.kind==Street::Ramp ? std::max(r.limit,city.roads[c.next].limit) : r.limit)*pace;
    float target=limit*limit;
    float entry=c.progress==0 ? toEntry(city,c) : 0.f;
    float horizon=.25f*target+2*limit;
    V3 prev=r.tangent(c.s);
    for (float d=0;d<entry && d<horizon;d+=8) {
        float step=std::min(8.f,entry-d);
        V3 tangent=r.tangent(c.s+signOfTravel(c)*(d+step));
        float bend=std::abs(cross(prev.xy(),tangent.xy()));
        if (bend>.001f) target=std::min(target,2.5f*step/bend+4*d);
        prev=tangent;
    }
    if (entry<horizon && c.next>=0) {
        const Road& out=city.roads[c.next];
        target=std::min(target,out.limit*out.limit*std::max(1.f,pace*pace)+4*std::max(0.f,entry));
        if (city.nodes[destination(r,c.forward)].signal) {
            // Allow two seconds for the lane controller to settle at the
            // crossing speed before it needs to brake for the signal or turn.
            const float stop=stoppingSpeedSquared(entry-c.halfLength()-2*signalSpeed);
            target=std::min(target,std::max(signalSpeed*signalSpeed,stop));
        }
        if (r.kind==Street::Express && out.kind==Street::Avenue && out.wide()) {
            // Both lanes turn at the far signal. Keep enough braking room
            // through the straight connector until the turn is planned.
            const int seam=destination(r,c.forward), node=destination(out,out.a==seam);
            if (city.nodes[node].signal) {
                const float approach=out.length()-setback(city,seam,out)-setback(city,node,out);
                const float gap=entry+(1-c.progress)*c.arcLength+approach-c.halfLength();
                target=std::min(target,stoppingSpeedSquared(gap));
            }
        }
        for (int i=0;i<=10;++i) {
            float t=lerp(c.progress,1.f,i*.1f);
            V3 f=derivative(c,t);
            V3 a=6.f*lerp((c.c2-c.c1)-(c.c1-c.start),(c.end-c.c2)-(c.c2-c.c1),t);
            float bend=std::abs(cross(f.xy(),a.xy()));
            float d=std::max(0.f,entry)+(t-c.progress)*c.arcLength;
            if (bend>.001f) target=std::min(target,2.5f*len2(f)*len(f)/bend+4*d);
        }
    }
    return std::sqrt(std::max(1.f,target));
}

bool stopRequired(const City& city,int node) {
    const Junction& j=city.nodes[node];
    if (j.signal || j.roads.size()<3) return false;
    for (int i:j.roads) if (pullout(city,i) || priority(city.roads[i])>0) return false;
    return true;
}

static bool permitted(const City& city,const TrafficCar& c,int node,float gap,double time) {
    if (c.next<0) return false;
    const Junction& j=city.nodes[node];
    if (!j.signal) return !stopRequired(city,node) || c.hold>=.45f;
    const int turn=turnDirection(city,c);
    Light light=signalAt(city,node,c.road,time,turn<0);
    if (light!=Light::Amber) return light==Light::Green;
    constexpr float reaction=.25f;
    if (gap>=reaction*c.speed+c.speed*c.speed/6) return false;
    // A through driver may still be slowing to the crossing speed.
    // For turns, use the 2 m/s² profile after the reaction interval.
    const float speed=turn ? c.speed : std::min(c.speed,signalSpeed);
    float eta=gap/std::max(.1f,speed);
    if (turn && eta>reaction) {
        float target=std::sqrt(std::max(0.f,c.desired*c.desired-4*gap));
        eta=reaction+2*(gap-reaction*c.speed)/(c.speed+std::min(c.speed,target));
    }
    return signalAt(city,node,c.road,time+eta,turn<0)==Light::Amber;
}

// Use remaining swept paths, allowing independent through lanes to discharge
// together. The same outgoing lane always requires an exclusive receiving gap.
static bool conflict(const City& city,const TrafficCar& c,const TrafficCar& other) {
    if (c.next>=0 && c.next==other.next && exitLane(city,c)==exitLane(city,other)) return true;
    for (int i=0;i<=10;++i) {
        V3 p=curve(c,i*.1f);
        for (int k=0;k<=10;++k) {
            float t=lerp(other.progress,1.f,k*.1f);
            V3 q=other.hold<0 ? recoveryCenter(other,t) : curve(other,t);
            if (len2(p-q)<2.7f*2.7f) return true;
        }
    }
    return false;
}

static bool playerCrossing(const City& city,int node,const TrafficCar& c,const Vehicle& player,float lookahead) {
    // Look at least two seconds past arrival at the bar when deciding whether to
    // brake. At the braking point, time to the bar at current speed is v/6.
    float entry=len(c.p-c.start);
    float horizon=lookahead+std::min(c.speed/6,entry/std::max(1.f,c.speed));
    V2 along=dir(c.yaw), facing=dir(player.yaw);
    // Whoever overtakes or comes the other way stays out of a lane that runs
    // straight on. Only a ramp ends in a lane that may already be taken.
    if (city.roads[c.road].kind!=Street::Ramp && turnDirection(city,c)==0 &&
        std::abs(dot(along,facing))>.94f) return false;
    if (!city.nodes[node].signal && city.nodes[node].roads.size()>2 &&
        dot(along,facing)<-.7f && dot(along,player.velocity.xy())<0 && turnDirection(city,c)<0) {
        // On an unprotected left, look until our rear clears the opposing lane.
        // Approximate the turn as a quarter circle at cruiseSpeed's bend limit.
        float speed=std::sqrt(std::max(1.f,2.5f*c.arcLength/(Pi*.5f)));
        float beyond=std::abs(cross(facing,(c.end-player.p).xy()));
        float distance=c.arcLength-beyond+c.halfLength()+spec(player.model).width*.5f+.3f;
        float approachTime=std::min(3.f,entry/std::max(speed,c.speed));
        // Allow half the time to accelerate to turn speed at 1.5 m/s².
        float launch=std::max(0.f,speed-c.speed)/3;
        horizon=std::max(horizon,approachTime+distance/speed+launch);
    }
    // A field leaving the grid covers far more ground than its speed suggests.
    V2 velocity=player.velocity.xy();
    if (lookahead>2) velocity+=facing*(.5f*horizon*std::max(0.f,player.ax));
    float reach=c.arcLength+6+horizon*std::max(len(velocity),len(player.velocity));
    if (len2(player.p-c.start)>reach*reach) return false;
    // Reject a straight pass wide of the junction before sweeping it.
    const V2 toward=(c.start-player.p).xy(), run=velocity*horizon;
    const float wide=c.arcLength+6+.5f*std::abs(player.yawRate)*horizon*len(run);
    if (len2(toward-run*sat(dot(toward,run)/std::max(.01f,len2(run))))>wide*wide) return false;
    const Spec& s=spec(player.model);
    // A driver following in our lane will reach the same pavement later.
    // Braking in front of them would only close the gap.
    V2 offset=(player.p-c.p).xy();
    if (dot(along,offset)<-c.halfLength()-s.length*.5f && std::abs(cross(along,offset))<2.f &&
        dot(along,facing)>.98f && std::abs(player.yawRate)<.1f &&
        std::abs(cross(along,player.velocity.xy()))<1.5f) return false;
    V3 p=player.p;
    int samples=std::max(8,int(std::ceil(.5f*horizon*len(velocity))));
    float dt=horizon/samples;
    int steps=std::max(10,int(std::ceil(c.arcLength/2)));
    // Reuse the same path for every predicted player pose. Longer connectors
    // keep the same sampling density beyond the fixed scratch space.
    std::array<V3,64> path;
    int cached=std::min(steps+1,int(path.size()));
    for (int k=0;k<cached;++k) path[k]=curve(c,float(k)/steps);
    for (int i=0;i<=samples;++i) {
        V2 f=dir(player.yaw+player.yawRate*(i*dt));
        for (int k=0;k<=steps;++k) {
            V3 d=(k<cached ? path[k] : curve(c,float(k)/steps))-p;
            if (std::abs(d.z)<1.6f && std::abs(cross(f,d.xy()))<s.width*.5f+1.3f &&
                std::abs(dot(f,d.xy()))<s.length*.5f+1.5f) return true;
        }
        p+=V3{rotate(velocity,.5f*dt*player.yawRate),player.velocity.z}*dt;
        velocity=rotate(velocity,dt*player.yawRate);
    }
    return false;
}

static bool hasPriority(const City& city,const TrafficCar& c,const TrafficCar& other,int node,
                        float gap,double time) {
    float theirs=toEntry(city,other)-other.halfLength();
    // Fast through traffic can pass its braking point more than three
    // seconds out. Give it time to respond before claiming the merge.
    float braking=other.speed*other.speed/6;
    float lookahead=std::max({3.f,other.speed*3,braking+.5f*other.speed});
    if (theirs>lookahead || !permitted(city,other,node,theirs,time)) return true;
    // A longer-waiting driver can regain a clear exit after another car
    // has already passed its braking point.
    bool committed=gap<c.speed*c.speed/6;
    bool rivalCommitted=theirs<braking;
    if (committed!=rivalCommitted) return committed;
    int rank=priority(city.roads[c.road]), rival=priority(city.roads[other.road]);
    // Whoever stopped first at a stop sign goes first. Elsewhere only a long wait counts, longer still against a bigger road.
    if (other.hold!=c.hold && (stopRequired(city,node) || std::max(c.hold,other.hold)>patience*(1+std::abs(rank-rival))))
        return c.hold>other.hold;
    float eta=gap/std::max(1.f,c.speed), rivalEta=theirs/std::max(1.f,other.speed);
    if (committed && eta!=rivalEta) return eta<rivalEta;
    if (rank!=rival) return rank>rival;
    bool left=turnDirection(city,c)<0, rivalLeft=turnDirection(city,other)<0;
    if (left!=rivalLeft) return rivalLeft;
    return eta!=rivalEta ? eta<rivalEta : c.id<other.id;
}

// What is left of the way to where it leaves the junction.
static float toExit(const City& city,const TrafficCar& c) {
    return (c.progress==0 ? std::max(0.f,toEntry(city,c)) : 0.f)+(1-c.progress)*c.arcLength;
}

// A slip road and the lane beside it become one.
static bool merging(const City& city,const TrafficCar& c,const TrafficCar& other) {
    return c.next>=0 && c.next==other.next && c.road!=other.road && city.roads[c.next].kind==Street::Express &&
           (city.roads[c.road].kind==Street::Ramp)!=(city.roads[other.road].kind==Street::Ramp) && exitLane(city,c)==exitLane(city,other);
}

// What a driver likes to keep to the car ahead.
static float likedGap(float speed,float leader,float braking) {
    return standstillGap+std::max(0.f,1.5f*speed+speed*(speed-leader)/std::sqrt(3.f*braking));
}

// Where the two become one lane, drivers accept half the usual distance for a moment, and whoever is behind counts on the car from
// the slip road speeding up as far as there is room for it. Returns the gap and the speed to drive by. Both fade to the real ones along the junction.
static std::pair<float,float> joining(const City& city,const TrafficCar& c,const TrafficCar& ahead,float gap) {
    const bool slip=city.roads[c.road].kind==Street::Ramp;
    const float left=1-(slip ? c : ahead).progress;
    return {gap+.8f*c.speed*left,ahead.speed+(slip ? 0.f : 8*left*sat(gap/40))};
}

// Where the streets are full nobody waits for the whole junction to empty. Both sides measure to its end as if they were in one
// lane already, and whoever comes from the slip road goes when the one behind him there hardly has to brake, or a bit more after
// a long wait. In slow traffic the others let him in after that, and he goes.
static bool fitsIn(const City& city,const TrafficCar& c,const TrafficCar& other) {
    const float bar=c.progress==0 ? std::max(0.f,toEntry(city,c)-c.halfLength()) : 0.f;
    if (city.roads[c.road].kind!=Street::Ramp) return other.hold<=2*patience || c.speed>4 || bar<c.speed*c.speed/6;
    const float lead=toExit(city,other)-toExit(city,c)-(other.speed-c.speed)*bar/std::max(3.f,c.speed);
    const float room=std::abs(lead)-c.halfLength()-other.halfLength();
    if (other.node<0 && !fitsIn(city,other,c)) return true;
    const TrafficCar &first=lead>0 ? c : other,&second=lead>0 ? other : c;
    if (room<standstillGap+.4f*second.speed) return false;
    const auto [gap,speed]=joining(city,second,first,room);
    return gap>likedGap(second.speed,speed,DriveLimits{}.braking)*(c.hold>2*patience ? .65f : .8f);
}

static float projectedExtent(V2 axis,V2 forward,float longitudinal,float lateral) {
    return std::abs(dot(axis,forward))*longitudinal+std::abs(cross(axis,forward))*lateral;
}

static bool overlapsLane(const TrafficCar& c,V2 along,float offset,V2 axis,float length,float width) {
    // Leave more space around a car angled across the lane.
    float clearance=.2f+.6f*std::abs(cross(along,axis));
    return std::abs(offset)<c.halfWidth()+projectedExtent(right(along),axis,length,width)+clearance;
}

// From nose at entry to tail clear of the exit, accelerating at 1.5 m/s².
static float clearingTime(const TrafficCar& c) {
    const float run=c.arcLength+2*c.halfLength();
    return 2*run/(c.speed+std::sqrt(c.speed*c.speed+3*run));
}

// A person's damaged car, left standing on a crossing or too far from the bar to be waiting there.
static bool abandoned(const City& city,const Racer& racer) {
    const Vehicle& car=*racer.car;
    if (!racer.sight || !car.damage.revision || len2(car.velocity)>.1f || !racer.road.valid()) return false;
    const Road& r=city.roads[racer.road.road];
    const bool forward=r.oneWay || dot(dir(car.yaw),racer.road.tangent.xy())>=0;
    const float entry=(forward ? r.length()-racer.road.s : racer.road.s)-setback(city,destination(r,forward),r);
    return entry<0 || entry>15;
}

// Everything that stands in the way for good.
static void forEachWreck(const City& city,const TrafficCar& c,const std::vector<TrafficCar>& cars,Racers racers,auto visit) {
    for (const TrafficCar& other:cars)
        if (&other!=&c && other.stranded()) visit(other.p,dir(other.yaw),other.halfLength(),other.halfWidth());
    for (const Racer& racer:racers) if (abandoned(city,racer)) {
        const Spec& s=spec(racer.car->model);
        visit(racer.car->p,dir(racer.car->yaw),s.length*.5f,s.width*.5f);
    }
}

static bool racersClear(const City& city,const TrafficCar& c,int node,Racers racers,bool around=false) {
    // They can sweep up on a car already too close to stop before its turn.
    if (len(c.p-c.start)<c.speed*c.speed/16) return true;
    // A race arrives too fast to brake for a car still crossing. Leave the
    // same two seconds after the whole movement has finished.
    const float lookahead=racers.size()>1 ? 2+clearingTime(c) : 2.f;
    for (const Racer& racer:racers)
        if (!(around && abandoned(city,racer)) && playerCrossing(city,node,c,*racer.car,lookahead)) return false;
    return true;
}

// Check physical obstructions and existing reservations independently of
// priority. Only drivers with a clear path and receiving gap can compete.
// A driver whose turn is next also counts while the last cars still clear the junction.
// Whoever is ready to steer around a wreck asks without it.
static bool movementClear(const City& city,const TrafficCar& c,int node,
                          const std::vector<TrafficCar>& cars,Racers racers,bool full,bool next=false,bool around=false) {
    if (!racersClear(city,c,node,racers,around)) return false;
    const bool controlled=city.nodes[node].signal || stopRequired(city,node);
    const V2 along=unit((c.end-c.c2).xy());
    const float horizon=controlled ? clearingTime(c) : std::min(2.f,c.arcLength/std::max(1.f,c.speed));
    const int lane=controlled ? exitLane(city,c) : -1;
    const bool far=full && !controlled && city.roads[c.next].kind==Street::Express; // Whoever is slow at its end is a car to follow.
    float required=2*c.halfLength()+standstillGap;
    float room=1e6f;
    for (const Racer& racer:racers) {
        const Vehicle& car=*racer.car;
        const V2 delta=(car.p-c.end).xy(), axis=dir(car.yaw);
        // In a race, whoever comes at us in that lane has to get by first, and so has whoever is stuck in a narrow street.
        // Only the computers have no view of their own. Friends who just drive around don't make it a race.
        const bool against=!racers.back().sight && dot(along,axis)<-.5f;
        if ((!controlled && !against) || std::abs(car.p.z-c.end.z)>=1.6f || (around && abandoned(city,racer))) continue;
        const Spec& body=spec(car.model);
        const float speed=dot(along,car.velocity.xy());
        const bool stuck=against && speed>-4 && racer.road.road==c.next && city.roads[c.next].narrow();
        if (dot(along,delta)>0 && (stuck || overlapsLane(c,along,cross(along,delta),axis,body.length*.5f,body.width*.5f)))
            room=std::min(room,dot(along,delta)+(against ? (horizon+4)*std::min(speed,-6.f) : horizon*speed)-
                 projectedExtent(along,axis,body.length*.5f,body.width*.5f));
    }
    for (const TrafficCar& other:cars) {
        if (&other==&c || (around && other.stranded())) continue;
        // Cars already crossing from our lane need space beyond the bar too.
        if (other.hold>=0 && sameApproach(c,other)) {
            if (controlled && other.node==node && other.next==c.next)
                required+=2*other.halfLength()+standstillGap;
            continue;
        }
        const V3 offset=other.p-c.end;
        const bool receiving=controlled && other.road==c.next && other.lane==lane &&
                             other.forward==(city.roads[c.next].a==node) && other.hold>=0;
        if (receiving || (len2(offset)<7.f*7.f && dot(dir(other.yaw),along)>.6f &&
                          std::abs(cross(along,offset.xy()))<2.3f)) {
            // Predict the gap while crossing. Measure queued cars along
            // their lane even if the road bends just beyond the mouth.
            float speed=receiving ? other.speed : std::max(0.f,dot(other.velocity.xy(),along));
            float t=other.braking ? std::min(horizon,speed/4) : horizon;
            float advance=t*(speed-(other.braking ? 2*t : 0));
            if (receiving) room=std::min(room,fromExit(city,other,node)+advance-other.halfLength());
            else if (!far && dot(along,offset.xy())+advance<7) return false;
        }
        if (other.hold<0) {
            if (other.arcLength>0 && conflict(city,c,other)) return false;
            if (len2(other.p-c.start)<(c.arcLength+4)*(c.arcLength+4)) {
                int steps=std::max(12,int(std::ceil(c.arcLength/2)));
                for (int i=0;i<=steps;++i) if (len2(curve(c,float(i)/steps)-other.p)<16) return false;
            }
            continue;
        }
        if (other.node!=node) continue;
        if (full && merging(city,c,other) ? !fitsIn(city,c,other) : !(next && other.speed>1) && conflict(city,c,other)) return false;
    }
    return room>=required;
}

static bool canEnter(const City& city,const TrafficCar& c,const std::vector<TrafficCar>& cars,
                     Racers racers,float gap,double time,bool full,bool around=false) {
    int node=destination(city.roads[c.road],c.forward);
    if (!permitted(city,c,node,gap,time) || !movementClear(city,c,node,cars,racers,full,false,around)) return false;
    for (const TrafficCar& other:cars) {
        if (other.node>=0 || other.next<0 || sameApproach(c,other) ||
            (other.speed==0 && other.damage.stalled()) ||
            destination(city.roads[other.road],other.forward)!=node) continue;
        if (full && merging(city,c,other)) {
            if (!fitsIn(city,c,other)) return false;
            continue;
        }
        if (!hasPriority(city,c,other,node,gap,time) && conflict(city,c,other) &&
            movementClear(city,other,node,cars,racers,full,other.hold>patience)) return false;
    }
    return true;
}

static void planRecovery(const City& city,TrafficCar& c,const Hit& hit,const Traffic& traffic,
                         Racers racers,const DriveLimits& limits,double time,bool released=false,bool beside=false);

// Out of the lane from a stop, to look for a way around.
static void leaveLane(const City& city,TrafficCar& c) {
    c.speed=0;
    c.stance=c.previous.stance=trafficStance(city,c);
    c.hold=-.35f;
    c.node=c.next=-1;
    c.arcLength=c.progress=c.indicator=c.yawRate=0;
    c.velocity={};
}

static void drive(const City& city,TrafficCar& c,const Traffic& traffic,std::span<const Whereabouts> places,
                  Racers racers,double time,float dt,Rng& rng,
                  const DriveLimits& limits,const Course* race=nullptr,const Course* fenced=nullptr,bool full=false) {
    // Fire can strand a car in its lane without a collision to release it.
    if (c.speed==0 && c.damage.stalled()) return leaveLane(city,c);
    const std::vector<TrafficCar>& cars=traffic.cars;
    const Road& r=city.roads[c.road];
    float entry=c.progress==0 ? toEntry(city,c) : 0;
    int period=entry<100 || len2(c.p-racers[0].car->p)<120*120 ? 6 : 24;
    if (c.desired<=0 || (std::llround(time*120)+c.id)%period==0) c.desired=cruiseSpeed(city,c,full)*lerp(1.f,.75f,c.aside.x);
    float gap=1e6f, leaderSpeed=0, freeSpace=1e6f, wreck=0;
    auto follow=[&](float distance,float speed,bool physical=false) {
        if (!physical) freeSpace=std::min(freeSpace,distance);
        if (distance<gap) {gap=distance;leaderSpeed=std::max(speed,0.f);}
    };
    V2 f=dir(c.yaw);
    auto obstacle=[&](V3 position,float yaw,V3 velocity,float length,float width,float berth=0) {
        V3 d=position-c.p;
        if (std::abs(d.z)>1.6f || dot(d.xy(),f)<=0) return;
        V2 axis=dir(yaw);
        if (!overlapsLane(c,f,cross(f,d.xy()),axis,length,width)) return;
        float distance=dot(d.xy(),f)-c.halfLength()-projectedExtent(f,axis,length,width);
        // Once footprints overlap the sweep must see the full closing velocity.
        if (distance>0) follow(std::max(distance-berth,std::min(distance,.3f)),dot(velocity.xy(),f),true);
    };
    const float barGap=entry-c.halfLength();
    // On a junction only what stands on the way through counts, not what is straight ahead.
    const auto beside=[&](V3 position,V2 axis,float length,float width) {
        if (c.next<0 || barGap>12 || (c.progress==0 && dot((position-c.p).xy(),f)<barGap+c.halfLength()+length)) return false;
        for (int i=0;i<=11;++i) {
            const float t=lerp(c.progress,1.f,std::min(1.f,i*.125f));
            const V2 along=unit(derivative(c,t).xy());
            const V2 d=(position-curve(c,t)).xy()-along*(2.f*std::max(0,i-8));
            if (std::abs(dot(d,along))<c.halfLength()+projectedExtent(along,axis,length,width) &&
                overlapsLane(c,along,cross(along,d),axis,length,width)) return false;
        }
        return true;
    };
    for (const Racer& racer:racers) {
        const Vehicle& player=*racer.car;
        const Hit& support=racer.road;
        const Spec& s=spec(player.model);
        const float before=gap;
        const bool left=abandoned(city,racer);
        if (left && beside(player.p,dir(player.yaw),s.length*.5f,s.width*.5f)) continue;
        obstacle(player.p,player.yaw,player.velocity,s.length*.5f,s.width*.5f,left && c.progress==0 ? Berth : 0.f);
        // A straight sight line loses a queued player around a bend or on a
        // grade long before there is room to brake. Measure along the lane too.
        if ((support.road==c.road || support.road==c.next) && support.valid() &&
            std::abs(support.groundZ-player.p.z)<1.6f) {
            bool outgoing=support.road==c.next;
            const Road& path=city.roads[support.road];
            int node=destination(r,c.forward);
            float sign=outgoing ? (path.a==node ? 1.f : -1.f) : signOfTravel(c);
            int lane=outgoing ? exitLane(city,c) : c.lane;
            V2 along=unit(support.tangent.xy())*sign, axis=dir(player.yaw);
            float lateral=support.offset*sign-(outgoing ? path.laneOffset(lane) : c.laneOffset(path));
            if (overlapsLane(c,along,lateral,axis,s.length*.5f,s.width*.5f)) {
                float distance=(support.s-c.s)*sign-c.progress*c.arcLength; // Whoever follows us across the junction isn't ahead.
                if (outgoing) distance=entry+c.arcLength*(1-c.progress)+
                    (support.s-stationFrom(path,node,setback(city,node,path)))*sign;
                distance-=c.halfLength()+projectedExtent(along,axis,s.length*.5f,s.width*.5f);
                if (distance>0) follow(distance,dot(player.velocity.xy(),along),true);
            }
        }
        if (left && gap<before) wreck=gap;
    }
    for (std::size_t i=0;i<cars.size();++i) {
        if (!places[i].near(c)) continue;
        const TrafficCar& other=cars[i];
        if (&other==&c) continue;
        if (other.hold<0) {
            const float before=gap;
            const bool stranded=other.stranded();
            if (other.arcLength==0 && other.speed<.1f && beside(other.p,dir(other.yaw),other.halfLength(),other.halfWidth())) continue;
            // Whoever comes toward us on our side needs room to get back to his own.
            const float berth=c.progress>0 ? 0.f : stranded ? Berth : dot(dir(other.yaw),f)<-.5f ? 12.f : 0.f;
            obstacle(other.p,other.yaw,other.velocity,other.halfLength(),other.halfWidth(),berth);
            if (stranded && gap<before) wreck=gap;
            // Give a merging driver room even before its nose enters our lane.
            if (other.arcLength>0 && sameApproach(c,other)) {
                float ahead=(other.s-c.s)*signOfTravel(c);
                if (ahead>0) follow(ahead-c.halfLength()-other.halfLength(),0,true);
            }
            continue;
        }
        float space=c.halfLength()+other.halfLength();
        if (sameApproach(c,other)) {
            float distance=(other.s-c.s)*signOfTravel(c)+other.progress*other.arcLength-c.progress*c.arcLength;
            if (distance>0 && (c.next==other.next || other.progress==0 ||
                overlapsLane(c,f,cross(f,(other.p-c.p).xy()),dir(other.yaw),other.halfLength(),other.halfWidth())))
                follow(distance-space,other.speed);
        }
        if (c.next==other.road && other.forward==(city.roads[other.road].a==destination(r,c.forward))
            && other.lane==exitLane(city,c)) {
            float ahead=fromExit(city,other,destination(r,c.forward));
            follow(entry+c.arcLength*(1-c.progress)+ahead-space,other.speed);
        }
        // From the bar of the slip road on they drive as if in one lane.
        if (full && (r.kind==Street::Ramp ? c : other).node>=0 && merging(city,c,other))
            if (const float ahead=toExit(city,c)-toExit(city,other);ahead>0) {
                const auto [distance,speed]=joining(city,c,other,std::max(.3f,ahead-space));
                follow(distance,speed,true);
            }
    }
    if ((c.progress==0 && barGap>=2.6f) || (wreck>0 && c.node>=0)) {
        // Whoever has stood behind a wreck for a moment looks for a way around it.
        c.hold=c.speed<.1f && gap==wreck ? c.hold+dt : 0.f;
        if (c.hold>2) {
            leaveLane(city,c);
            return;
        }
    }
    float braking=limits.braking;
    bool holdBrake=false;
    int node=destination(r,c.forward);
    // Nothing crosses where a road only runs on as the next one.
    const bool seam=c.next>=0 && city.nodes[node].roads.size()==2;
    if (c.progress==0 && !seam && barGap<.25f*c.speed*c.speed+3*c.speed+12) {
        // A driver released once goes. One who braked too late waits there.
        const bool over=c.node>=0;
        const bool atBar=barGap<2.6f;
        if (!over && !city.nodes[node].signal && atBar && (c.speed==0 || c.hold>0)) {
            c.hold+=dt;
            if (c.hold>patience && turnDirection(city,c)<0) planMovement(city,c,rng,time,cars,full,race,fenced);
        }
        // Where the streets are full, whoever has a green light but no room behind the junction goes another way before the whole lane waits.
        if (full && !over && city.nodes[node].signal && atBar && c.speed==0 && permitted(city,c,node,barGap,time) &&
            !movementClear(city,c,node,cars,{},full) && (c.hold+=dt)>3) {
            c.hold=0;
            planMovement(city,c,rng,time,cars,full,race,fenced,false,c.next);
        }
        // The forecast of a weaving racer changes from step to step. Keep giving
        // way until the junction has looked clear for a moment.
        if (over ? c.braking && !racersClear(city,c,node,racers) : !canEnter(city,c,cars,racers,barGap,time,full)) c.yield=.6f;
        else c.yield-=dt;
        // Only a wreck keeps him at the bar.
        if (!over && atBar && c.yield==.6f && c.speed<.1f && (std::llround(time*120)+c.id)%24==0 &&
            canEnter(city,c,cars,racers,barGap,time,full,true)) {
            const TrafficCar before=c;
            leaveLane(city,c);
            planRecovery(city,c,city.sample(c.p,c.road),traffic,racers,limits,time,true);
            if (c.arcLength>0) return;
            c=before;
        }
        if (c.yield>0) {
            follow(barGap,0,true);
            // The answer can change late. Brake up to twice as hard for it, and
            // rather stand with the nose over the bar than stop dead.
            braking*=clamp(c.speed*c.speed/std::max(.1f,2*barGap*braking),1.f,2.f);
            holdBrake=atBar && c.speed<.24f;
        }
    }
    if (entry<std::max(25.f,c.speed*3) && c.next>=0) {
        // Tangent forks are straight for routing, but drivers still signal
        // right to leave the expressway and left to join the outer lane.
        const Street out=city.roads[c.next].kind;
        if (r.kind==Street::Express && out==Street::Ramp) c.indicator=1;
        else if (r.kind==Street::Ramp && out==Street::Express) c.indicator=-1;
        else c.indicator=float(turnDirection(city,c));
    }
    float v=c.speed, ratio=limits.pace>0 ? v/(c.desired*limits.pace) : 0.f;
    float desiredGap=likedGap(v,leaderSpeed,limits.braking);
    float pressure=desiredGap/std::max(.1f,gap);
    float accel=clamp(1.5f*(1-ratio*ratio*ratio*ratio-pressure*pressure),-braking,limits.acceleration);
    // Following pressure fades to zero as the bumper approaches the gap.
    // Finish braking and stay still until the movement is released.
    if (holdBrake) accel=v>0 ? std::min(accel,-.5f) : 0.f;
    if (limits.pace==0) accel=v>0 ? -limits.braking : 0.f;
    float next=std::max(0.f,v+accel*dt);
    float travel=.5f*(v+next)*dt;
    if (travel>freeSpace) {travel=std::max(0.f,freeSpace);next=0;}
    c.speed=next;
    c.braking=accel<(c.braking ? -.1f : -.35f) || next<.25f;
    c.pull=(next-v)/dt;
    if (roll(city,c,travel,accel,dt)) planMovement(city,c,rng,time,cars,full,race,fenced);
}

// Whoever hears a Chase coming from behind or ahead moves over to the curb and eases off. Not in front of a junction, and never into
// somebody who passes there. Afterwards it takes its time to come back.
static void makeWay(const City& city,TrafficCar& c,Racers racers,float dt) {
    const V2 f=dir(c.yaw);
    const bool room=c.progress==0 && shoulder(city.roads[c.road],c)>.2f && toEntry(city,c)>c.halfLength()+10+2*c.speed;
    bool heard=false,passing=false;
    for (const Racer& racer:racers) {
        const Vehicle& car=*racer.car;
        const V3 d=car.p-c.p;
        const float range=len(d.xy()),ahead=std::abs(dot(d.xy(),f));
        if (std::abs(d.z)>2.f+.09f*range) continue;
        const float closing=dot((c.velocity-car.velocity).xy(),unit(d.xy()));
        heard|=closing>10 && range<std::min(200.f,4*closing) && ahead>.8f*range;
        const Spec& s=spec(car.model);
        if (ahead>c.halfLength()+.5f*s.length+1+.5f*std::max(0.f,closing)) continue;
        // Beside it, it stays put.
        passing|=std::abs(cross(f,d.xy()))<c.halfWidth()+.5f*s.width+1.5f;
    }
    const float before=c.aside.x,want=!room ? -.8f : passing ? 0.f : heard ? .8f : -.4f,rolling=std::min(1.f,.1f*c.speed);
    c.aside.y=approach(c.aside.y,want*rolling,1.5f*rolling*dt);
    c.aside.x=sat(before+c.aside.y*std::min(1.f,c.speed/Slow)*dt);
    if (c.aside.x==(c.aside.y>0 ? 1.f : 0.f)) c.aside.y=0;
    if (before>0) c.indicator=c.aside.x==0 ? 0.f : c.aside.y<0 ? -1.f : 1.f;
}

// The garage is a closed apron beside the through lanes. Follow its merge
// back onto the inbound street so traffic can pass the doors in both directions.
static Hit streetOrigin(const City& city,Hit root) {
    if (root.road!=city.garage.road) return root;
    const Road& apron=city.roads[root.road];
    int merge=apron.b;
    for (int i:city.nodes[merge].roads) {
        const Road& arm=city.roads[i];
        if (i==root.road || dot(outward(arm,merge),outward(apron,merge))<.8f) continue;
        float offset=dot(root.p-city.nodes[merge].p,outward(arm,merge));
        float s=stationFrom(arm,merge,clamp(offset,0,arm.length()));
        return city.sample(arm.at(s),i);
    }
    return root;
}

// Follow the most continuous route for through traffic. The rest fan out
// along reachable branches, never jumping across water or between decks.
static bool candidate(const City& city,const Hit& root,const Vehicle& player,TrafficCar& c,
                      float distance,bool through,bool approaching,Rng& rng) {
    c.road=root.road;
    c.s=root.s;
    c.forward=dot(root.tangent.xy(),dir(player.yaw))>=0;
    if (!through && rng.value()<.45f) c.forward=!c.forward;
    for (int hop=0;hop<12;++hop) {
        const Road& road=city.roads[c.road];
        float remaining=c.forward ? road.length()-c.s : c.s;
        int node=destination(road,c.forward);
        float end=remaining-setback(city,node,road)-6;
        if (through && approaching && hop==0 && end>=20 && distance<remaining)
            distance=std::min(distance,end);
        // Leave room for the player to accelerate before the first all-way
        // stop. Start a potential queue leader on the far side instead.
        bool wouldQueue=through && !approaching && distance>0 && end-distance<6*road.limit &&
                        stopRequired(city,node);
        if (distance<=end && !wouldQueue) {
            if (pullout(city,c.road)) return false;
            int origin=destination(road,!c.forward);
            float start=remaining-road.length()+setback(city,origin,road)+6;
            if (start>end) return false;
            c.s+=signOfTravel(c)*std::max(start,distance);
            if (road.oneWay) {
                if (through && approaching) return false;
                c.forward=true;
            } else if (approaching) c.forward=!c.forward;
            c.lane=through && !approaching ? road.lanes-1 : rng.index(road.lanes);
            return true;
        }
        // Carry a point in a stop box across to the first clear lane segment.
        distance=std::max(0.f,distance-remaining);
        int next=-1;
        float best=-2;
        for (int i:city.nodes[node].roads) {
            if (i==c.road || pullout(city,i)) continue;
            const Road& out=city.roads[i];
            if (out.oneWay && out.a!=node) continue;
            float alignment=dot(-outward(road,node),outward(out,node));
            if (alignment<-.85f) continue;
            float score=through ? alignment : rng.value();
            if (score>best) {next=i;best=score;}
        }
        if (next<0) return false;
        c.road=next;
        c.forward=city.roads[next].a==node;
        c.s=stationFrom(city.roads[next],node,0);
    }
    return false;
}

// At 115 m/s against a 130 km/h express lane the four-second safety
// check needs over 615 m. Start beyond the 500 m shell transition and
// leave room for tail lamps to recede beyond the recruitment band.
static constexpr float initialRadius=450.f;
static constexpr float spawnRadius=660.f;
static constexpr float forwardCone=.35f;
// Busy can afford to keep side and trailing traffic through a camera pan.
static constexpr float busyRadius=420.f;
// In free driving the streets are full this far around from Moderate up, and beyond that where they lie ahead in plain sight.
static constexpr float fullRadius=260.f;
// Nobody looks behind a house or off the picture, so there new cars may come this close.
static constexpr float hiddenRadius=160.f;

static bool receding(V3 delta,V3 relative,V2 forward,bool initial=false) {
    if (len2(delta)<285*285 || dot(delta,relative)<=0) return false;
    float along=dot(forward,delta.xy());
    // Preserve the original opening cast before the first draw.
    if (initial) return std::abs(along)<.5f*len(delta) || along<-initialRadius;
    // The mirror only reaches 220 m. Reuse trailing slots before the
    // next bend, but allow for chase camera lag on the forward side.
    return along<forwardCone*len(delta);
}

// Keep arrivals off the course around the grid until the field has left.
static bool nearGrid(const Race& race,V3 p) {
    constexpr float launchTime=6.f,reach=360.f;
    return race.elapsed<race.launch()+launchTime && len2(p-race.line.p)<reach*reach;
}

// Cars per kilometre of lane at an ordinary hour and in the rush. On the expressway that is level of service B, then D to E.
// In the city the signals take most of the time, so the same number there makes a street twice as full.
static float usual(Street kind,Traffic::Density density) {
    constexpr float Fullness=1.f; // Of all of them.
    const bool busy=density==Traffic::Density::Busy;
    switch (kind) {
    case Street::Express: return Fullness*(busy ? 21.f : 9.f);
    case Street::Avenue: return Fullness*(busy ? 18.f : 9.f);
    case Street::Ramp: return Fullness*(busy ? 9.f : 5.f);
    case Street::Ridge: return Fullness*(busy ? 11.f : 6.f);
    default: return Fullness*(busy ? 10.f : 5.f);
    }
}

// Whether another car fits into this lane before it is as full as usual. Some streets are busier than others.
static bool sparse(const City& city,const TrafficCar& c,const std::vector<TrafficCar>& cars,Traffic::Density density) {
    constexpr float stretch=150.f;
    const Road& r=city.roads[c.road];
    const float from=std::max(0.f,c.s-stretch),to=std::min(r.length(),c.s+stretch);
    int here=0;
    for (const TrafficCar& other:cars) here+=sameApproach(c,other) && other.s>from && other.s<to;
    const auto odds=mixBits(std::uint32_t(8*c.road+2*c.lane+c.forward));
    return float(here)+float(odds%101)/101.f<usual(r.kind,density)*lerp(.7f,1.3f,float(odds>>8&255)/255.f)*(to-from)/1000.f;
}

// Whether that place is one of those that have to be full.
static bool inReach(const City& city,const Vehicle& player,V3 p) {
    const V3 d=p-player.p;
    const float range=len(d),ahead=dot(dir(player.yaw),d.xy());
    if (range<fullRadius) return true;
    if (range>spawnRadius || ahead<forwardCone*range) return false;
    return (player.speed()>20 && ahead>.9f*range) || openLine(city,player.p+Up*1.5f,p+Up*1.5f);
}

// Any lane this far away and at most that far to the side of a direction, on whatever deck.
static bool somewhere(const City& city,V3 from,float way,float aside,float near,float far,TrafficCar& c,Rng& rng) {
    const V2 p=from.xy()+dir(way+rng.range(-aside,aside))*std::sqrt(rng.range(near*near,far*far));
    const auto cell=city.cells.find(cellKey(cellCoord(p.x),cellCoord(p.y)));
    if (cell==city.cells.end()) return false;
    const auto run=[&](const Span& span) {
        const auto& arc=city.roads[span.road].arc;
        return arc[span.segment+1]-arc[span.segment];
    };
    float all=0;
    for (const Span& span:cell->second.spans) all+=run(span);
    all*=rng.value();
    for (const Span& span:cell->second.spans) if ((all-=run(span))<=0) {
        const Road& r=city.roads[span.road];
        if (pullout(city,span.road)) return false;
        c.road=span.road;
        c.s=r.arc[span.segment+1]+std::max(all,-run(span));
        c.forward=r.oneWay || rng.value()<.5f;
        c.lane=rng.index(r.lanes);
        // Between the bars at both ends.
        return c.s>setback(city,r.a,r)+6 && r.length()-c.s>setback(city,r.b,r)+6;
    }
    return false;
}

// Leave a rival three seconds of closing distance plus a fixed margin.
static bool nearRival(const TrafficCar& c,const Vehicle& rival) {
    const V3 d=c.p-rival.p;
    const float distance=len(d);
    const float closing=-dot(d,c.velocity-rival.velocity)/std::max(.01f,distance);
    return distance<60+3*std::max(0.f,closing);
}

// Nobody should watch a car come or go.
static bool watched(Racers racers,V3 p) {
    return std::any_of(racers.begin(),racers.end(),[&](const Racer& r) {
        return r.sight && len2(p-r.car->p)<Traffic::Horizon*Traffic::Horizon && r.sight->sees(p+Up*.85f,3.f);
    });
}

// The same with the houses in the way.
static bool seen(const City& city,Racers racers,const TrafficCar& c) {
    return std::any_of(racers.begin(),racers.end(),[&](const Racer& r) {
        if (!watched({&r,1},c.p)) return false;
        const V3 end{dir(c.yaw)*(c.halfLength()+1),1.5f},eye=r.sight->lens.eye.origin;
        return openLine(city,eye,c.p+end) || openLine(city,eye,c.p-V3{end.xy(),-end.z});
    });
}

static bool prepareSpawn(const Traffic& traffic,Traffic::Density density,bool full,const City& city,Racers racers,const Race* grid,
                         const Course* race,TrafficCar& c,bool initial,Rng& rng,double time,const TrafficCar* replace,bool sharing=false) {
    const Vehicle& player=*racers[0].car;
    const float close=full ? hiddenRadius : 240.f;
    V3 d;
    auto place=[&] {
        lanePose(city.roads[c.road],c);
        if (full ? seen(city,racers,c) : watched(racers,c.p)) return false;
        // A friend's street may be full, or this may be right behind them.
        for (const Racer& other:racers.subspan(1)) {
            if (other.limit>0 && len2(c.p-other.car->p)<close*close) return false;
            if (!sharing && !other.hasRoom(c.p,replace)) return false;
        }
        d=c.p-player.p;
        float radius=len(d);
        float longitudinal=dot(dir(player.yaw),d.xy());
        if (initial) return radius>=20 && (full || radius>=100 || longitudinal>=.8f*radius);
        if (full) return radius>=close && radius<=spawnRadius;
        return radius>=(density==Traffic::Density::Busy ? busyRadius : 240.f) && radius<=spawnRadius &&
               (radius>=Traffic::Horizon || longitudinal<=forwardCone*radius) &&
               (radius>=405 || longitudinal>=-.5f*radius);
    };
    if (!place() || (grid && nearGrid(*grid,c.p)) ||
        shutIn(city,traffic.fenced,c) || crowded(city,c.road,c.forward,traffic.cars,full,race,traffic.fenced)) return false;
    // All three jumps merge in the road's forward direction. Keep cars
    // already heading away beyond the first 60 m of runout eligible.
    if (race && race->jump && c.road==race->jump->landing.road) {
        const Hit merge=city.sample(race->at(race->jumpEnd).p,c.road);
        if (!c.forward || c.s<merge.s+60.f) return false;
    }
    const int lane=c.lane;
    c.id=traffic.nextId;
    static constexpr int styles[]{0,0,0,1,2,3,3,3};
    do {
        c.style=styles[rng.index(8)];
        c.color=c.style==2 ? TrafficCar::paints.back() : TrafficCar::paints[rng.index(int(TrafficCar::paints.size())-1)];
        // One look rarely stands next to the same one.
    } while (full && rng.value()<.8f && std::any_of(traffic.cars.begin(),traffic.cars.end(),[&](const TrafficCar& other) {
        return other.style==c.style && other.color==c.color && len2(other.p-c.p)<80*80;
    }));
    planMovement(city,c,rng,time,traffic.cars,full,race,traffic.fenced,true);
    if (c.next<0 || (c.lane!=lane && !place())) return false;
    c.desired=cruiseSpeed(city,c,full);
    c.speed=std::min(c.desired,std::sqrt(stoppingSpeedSquared(toEntry(city,c)-c.halfLength())));
    if (full) c.speed=std::min(c.speed,(1000/usual(city.roads[c.road].kind,density)-7)/1.5f); // As fast as this many can go.
    for (const TrafficCar& other:traffic.cars) {
        if (len2(other.p-c.p)<9*9) return false;
        // Two side by side would close a race's course. Whoever joins it leaves room to weave through.
        if (race && c.road==other.road && c.forward==other.forward && c.lane!=other.lane && std::abs(c.s-other.s)<45 &&
            std::ranges::count(race->itinerary,c.forward ? c.road : -c.road)) return false;
        if (full && c.road==other.road && c.forward==other.forward && c.lane!=other.lane && std::abs(c.s-other.s)<15) return false;
        if (!sameApproach(c,other)) continue;
        float ahead=(other.s-c.s)*signOfTravel(c);
        // Don't spend the fleet on a growing queue behind a stopped player.
        V3 offset=other.p-player.p;
        if (ahead>0 && other.speed<.5f && len2(offset)<50*50 &&
            dot(offset.xy(),dir(other.yaw))<0) return false;
        float follower=ahead>0 ? c.speed : other.speed;
        float leader=ahead>0 ? other.speed : c.speed;
        float closing=std::max(0.f,follower-leader);
        if (std::abs(ahead)<7+1.5f*follower+closing*closing*.25f) return false;
        if (ahead>0 && ahead<60) c.speed=std::min(c.speed,leader);
    }
    c.velocity=city.roads[c.road].tangent(c.s)*(signOfTravel(c)*c.speed);
    for (const Racer& rival:racers.subspan(1)) if (nearRival(c,*rival.car)) return false;
    V3 relative=c.velocity-player.velocity;
    // Spend distant slots on cars that will come closer. In particular,
    // avoid materializing tail lamps ahead of a stationary observer.
    if (!initial && ((!full && dot(d,relative)>0) || receding(d+relative*.5f,relative,dir(player.yaw)))) return false;
    float closest=clamp(-dot(d,relative)/std::max(.01f,len2(relative)),0,4);
    if (len2(d+relative*closest)<12*12) {
        // A driver starting from rest can already see the opposing lane.
        // Keep the full encounter buffer for paths that could overlap.
        V2 along=dir(c.yaw);
        const Spec& body=spec(player.model);
        if (!initial || len2(player.velocity)>1 || dot(along,dir(player.yaw))>-.98f ||
            overlapsLane(c,along,cross(along,d.xy()),dir(player.yaw),body.length*.5f,body.width*.5f))
            return false;
    }
    return true;
}

// Still of use to a friend.
static bool needed(Racers racers,const TrafficCar& car) {
    return std::any_of(racers.begin()+1,racers.end(),[&](const Racer& r) {
        if (r.limit<=0 || !Traffic::around(*r.car,car.p)) return false;
        const V3 d=car.p-r.car->p;
        return (r.limit>Traffic::Raced && len2(d)<=(fullRadius+60)*(fullRadius+60)) ||
               !receding(d,car.velocity-r.car->velocity,dir(r.car->yaw));
    });
}

static void refreshApproaches(Traffic& traffic,Traffic::Density density,bool full,const City& city,Racers racers,bool initial) {
    const Vehicle& player=*racers[0].car;
    V2 forward=dir(player.yaw);
    std::erase_if(traffic.cars,[&](const TrafficCar& car) {
        const V3 d=car.p-player.p,relative=car.velocity-player.velocity;
        if (car.node>=0 || car.hold<0) return false;
        if (full) return dot(d,relative)>0 && len(d)>fullRadius+60 && !inReach(city,player,car.p) && !needed(racers,car) && !seen(city,racers,car);
        if (!initial && density==Traffic::Density::Busy && len2(d)<busyRadius*busyRadius) return false;
        return receding(d,relative,forward,initial) && !watched(racers,car.p) && !needed(racers,car);
    });
}

// Friends are told in 16 bits, and zero is nobody. After a round some of the numbers are still in use.
static void nextNumber(Traffic& traffic) {
    do traffic.nextId=traffic.nextId%65535+1;
    while (std::ranges::count(traffic.cars,traffic.nextId,&TrafficCar::id));
}

// When the room fills, a driver arriving elsewhere still gets a share of the street cars.
// Try the farthest cars first. A car shared by several drivers counts for every one of them.
static std::vector<std::pair<float,int>> surplus(const Traffic& traffic,const City& city,Racers racers) {
    std::vector<std::pair<float,int>> candidates;
    candidates.reserve(traffic.cars.size());
    for (int i=0;i<int(traffic.cars.size());++i) {
        const TrafficCar& c=traffic.cars[i];
        if (c.node>=0 || c.hold<0 || c.damage.revision || c.link.driver || racers[0].withinHorizon(c.p)) continue;
        float nearest=1e12f;
        for (const Racer& r:racers.subspan(1)) {
            // After a camera cut the next view may still be on its way.
            if (r.limit>0 && r.sight->lens.range<0 && r.withinHorizon(c.p)) {nearest=0;break;}
            nearest=std::min(nearest,len2(c.p-r.car->p));
        }
        if (nearest>hiddenRadius*hiddenRadius && !seen(city,racers,c)) candidates.emplace_back(nearest,i);
    }
    std::ranges::sort(candidates);
    return candidates;
}

static void populate(Traffic& traffic,Traffic::Density density,const City& city,std::span<Racer> racers,const Race* grid,
                     const Course* race,bool initial,Rng& rng,double time) {
    const Vehicle& player=*racers[0].car;
    const int limit=racers[0].limit;
    const Hit& support=racers[0].road;
    if (!support.valid() || support.distance>support.halfWidth+12) return;
    const Hit root=streetOrigin(city,support);
    const Road& road=city.roads[root.road];
    const bool light=density==Traffic::Density::Light;
    const bool busy=density==Traffic::Density::Busy,full=limit>Traffic::Raced;
    int target=limit;
    // Preserve the original Moderate cap where the sampled road crosses a zone boundary.
    if (density==Traffic::Density::Moderate && !full)
        target=std::min(limit,road.kind==Street::Ridge ? 12 : road.kind==Street::Express ? 18 : 24);
    // Reuse receding slots before considering any other car on a camera cut.
    refreshApproaches(traffic,density,full,city,racers,initial);
    auto& cars=traffic.cars;
    // The counter travels between free drive and events. After wrapping, check the destination too.
    if (std::ranges::find(cars,traffic.nextId,&TrafficCar::id)!=cars.end()) nextNumber(traffic);
    int drivers=0;
    for (Racer& r:racers) if (r.limit>0) {
        ++drivers;
        r.nearby=r.inRange=0;
        for (const TrafficCar& c:cars) r.count(c.p,1);
    }
    const auto near=[&](const TrafficCar& car) {return Traffic::around(player,car.p);};
    const int& count=racers[0].nearby;
    const auto add=[&](const TrafficCar& c,TrafficCar* replace=nullptr) {
        for (Racer& r:racers) if (r.limit>0) {
            if (replace) r.count(replace->p,-1);
            r.count(c.p,1);
        }
        if (replace) *replace=c;
        else cars.push_back(c);
        nextNumber(traffic);
    };
    if (full) {
        // Every lane in reach fills up to its usual number of cars, the nearest first after a cut. At speed it takes several a decision.
        const int tries=initial ? 40*limit : 80;
        const int share=drivers>2 ? std::min(limit,Traffic::Crowd/drivers) : 0;
        // Cars retained beyond the horizon still use slots, but may never reach this guest.
        const int free=std::max(0,std::min(limit-count,Traffic::Crowd-int(cars.size())));
        int room=std::min(std::max(free,share-racers[0].inRange),initial ? limit : 6);
        std::optional<std::vector<std::pair<float,int>>> spare;
        for (int i=0;i<tries && room>0;++i) {
            const bool sharing=racers[0].inRange<share;
            const bool atLimit=cars.size()>=Traffic::Crowd || count>=limit;
            if (atLimit && !sharing) break;
            TrafficCar c;
            const bool around=initial || i%2;
            const float far=initial ? lerp(120.f,spawnRadius,float(i)/float(tries)) : around ? fullRadius+40 : spawnRadius;
            if (!somewhere(city,player.p,player.yaw,around ? Pi : 1.2f,initial ? 20.f : hiddenRadius,far,c,rng) ||
                !inReach(city,player,city.roads[c.road].at(c.s)) || !sparse(city,c,cars,density) ||
                !prepareSpawn(traffic,density,full,city,racers,grid,race,c,initial,rng,time,nullptr,sharing)) continue;
            TrafficCar* replace=nullptr;
            if (atLimit || (sharing && std::ranges::any_of(racers,[&](const Racer& r) {return !r.hasRoom(c.p);}))) {
                if (!racers[0].withinHorizon(c.p)) continue;
                if (!spare) spare=surplus(traffic,city,racers);
                // Select after the lane is known. A full neighbour needs a slot freed on their own street.
                for (auto it=spare->rbegin();it!=spare->rend();++it) {
                    TrafficCar& other=cars[it->second];
                    if (std::ranges::any_of(racers,[&](const Racer& r) {
                        return !r.hasRoom(c.p,&other) || (r.limit>0 && r.inRange<=share &&
                               r.withinHorizon(other.p) && !r.withinHorizon(c.p));
                    })) continue;
                    replace=&other;
                    spare->erase(std::next(it).base());
                    break;
                }
                if (!replace) {
                    if (atLimit && spare->empty()) break;
                    continue;
                }
            }
            add(c,replace);
            --room;
        }
        return;
    }
    if (!initial && count>=target) return;
    auto recruit=[&](float distance,bool through,bool approaching) {
        // On a short camera cut the old fleet can still fill every slot.
        // Replace only distant free drivers, and only for a safe close arrival.
        TrafficCar* replace=nullptr;
        if (count>=target) {
            if (!initial || distance>150) return false;
            float farthest=240*240;
            for (TrafficCar& other:cars) {
                if (other.node>=0 || other.hold<0 || !near(other) || watched(racers,other.p) || needed(racers,other)) continue;
                float d=len2(other.p-player.p);
                if (d>farthest) {farthest=d;replace=&other;}
            }
            if (!replace) return false;
        } else if (cars.size()>=Traffic::Crowd) return false;
        TrafficCar c;
        if (!candidate(city,root,player,c,distance,through,approaching,rng) ||
            !prepareSpawn(traffic,density,full,city,racers,grid,race,c,initial,rng,time,replace)) return false;
        add(c,replace);
        return true;
    };
    if (initial) {
        // Establish a passing car, a receding set of tail lamps and a second
        // approach before the first frame. Leave the fast lane open.
        recruit(rng.range(28,44),true,true);
        float lead=road.lanes>1 ? 48.f : 68.f;
        recruit(rng.range(lead,lead+20),true,false);
        if (!light) {
            recruit(rng.range(85,104),true,true);
            if (busy) {
                recruit(rng.range(123,150),true,true);
                recruit(rng.range(115,138),true,false);
                recruit(rng.range(235,270),true,true);
            }
            recruit(rng.range(176,236),true,true);
            if (road.lanes>1) recruit(rng.range(150,195),true,false);
        }
        recruit(rng.range(275,345),true,true);
        if (busy) {
            // Fill gaps between the opening groups and feed the nearest
            // intersection from its side streets before the first draw.
            recruit(rng.range(60,72),true,true);
            recruit(rng.range(85,100),true,false);
            recruit(rng.range(167,200),true,false);
            for (int i=0;i<target/2 && count<target;++i)
                recruit(rng.range(100,230),false,true);
        }
        for (int i=0;i<5*target && count<target;++i) {
            float distance=busy ? rng.range(120.f,Traffic::Horizon) : rng.range(230.f,initialRadius);
            recruit(distance,false,rng.value()<.5f);
        }
        refreshApproaches(traffic,density,full,city,racers,true);
        return;
    }
    // Count both streams by station on bends. Across a junction count
    // only cars aligned with the continuation of the current street.
    int incoming=0,leading=0;
    const V2 forward=dir(player.yaw);
    const bool onward=dot(root.tangent.xy(),forward)>=0;
    for (const TrafficCar& car:traffic.cars) {
        if (!near(car)) continue;
        if (car.road==root.road) {
            if (onward ? car.s<=root.s : car.s>=root.s) continue;
            if (car.forward==onward) ++leading;
            else ++incoming;
            continue;
        }
        V2 delta=(car.p-player.p).xy();
        float distance=dot(forward,delta);
        if (distance<=0 || std::abs(cross(forward,delta))>=16+.12f*distance) continue;
        float alignment=dot(forward,dir(car.yaw));
        if (alignment<-.65f) ++incoming;
        if (alignment>.65f) ++leading;
    }
    const bool fast=player.speed()>road.limit;
    const int baseTarget=light ? 1 : busy ? target/5 : 3;
    const int incomingTarget=road.oneWay ? 0 : baseTarget+(fast && road.lanes>1 ? 2 : 0);
    const int leadingTarget=fast ? baseTarget : 0;
    // Recruit the stream with the smaller share of its target first.
    const bool prioritize=incoming<incomingTarget || leading<leadingTarget;
    const bool approaching=incoming<incomingTarget && incoming*leadingTarget<=leading*incomingTarget;
    // Give branches first choice every third vacancy. Keep the same total
    // attempt budget even if no side street is reachable.
    const int first=traffic.nextId%3==0 ? 4 : 0;
    const float branchStart=busy ? busyRadius : 240.f;
    for (int i=0;i<12;++i) {
        bool through=prioritize && i>=first && i<first+6;
        float distance=rng.range(through ? Traffic::Horizon : branchStart,spawnRadius);
        if (recruit(distance,through,through ? approaching : rng.value()<.5f)) return;
    }
    // On a bend, the same radial distance may be farther along the road.
    for (int i=0;i<4;++i)
        if (recruit(rng.range(spawnRadius,1.5f*spawnRadius),false,true)) return;
}

static bool recoveryClear(const TrafficCar& c,const DriveLimits& limits,V3 base,V2 axis,float length,float width,float height,
                          V3 velocity={},float buffer=.12f) {
    float run=len(recoveryCenter(c,1)-c.p);
    float reach=length+width+4+run+len(velocity)*3;
    if (len2(base-c.p)>reach*reach) return true;
    float distance=0,margin=0,eta=0;
    V3 prev=c.p;
    V2 previousAxis=dir(c.yaw);
    int steps=std::max(4,int(std::ceil(3*run)));
    for (int i=1;i<=steps;++i) {
        float t=lerp(c.progress,1.f,float(i)/steps);
        V3 p=recoveryCenter(c,t);
        distance+=len(p-prev);
        V2 f=unit(derivative(c,t).xy());
        // Allow pulling away from touching bumpers. Leave a buffer as soon
        // as there is room and check incoming traffic before entering its lane.
        float nextMargin=buffer*smooth(0,3,distance);
        float nextEta=std::min(3.f,2*distance/(c.speed+std::min(std::abs(c.desired)*limits.pace,
                             std::sqrt(c.speed*c.speed+2*limits.acceleration*distance))+.001f));
        // Require a common separating axis across the whole step. Testing
        // only sample poses can miss the first few cm of a corner strike.
        bool clear=base.z>=std::max(p.z,prev.z)+c.height() || base.z+height<=std::min(p.z,prev.z);
        for (V2 n:{axis,right(axis),previousAxis,right(previousAxis),f,right(f)}) {
            float other=projectedExtent(n,axis,length,width);
            float start=projectedExtent(n,previousAxis,c.halfLength(),c.halfWidth())+other+margin;
            float end=projectedExtent(n,f,c.halfLength(),c.halfWidth())+other+nextMargin;
            float a=dot((base-prev).xy(),n),b=dot((base-p).xy(),n),v=dot(velocity.xy(),n);
            if ((a+std::min(0.f,v*eta)>=start && b+std::min(0.f,v*nextEta)>=end) ||
                (a+std::max(0.f,v*eta)<=-start && b+std::max(0.f,v*nextEta)<=-end)) {
                clear=true;
                break;
            }
        }
        if (!clear) return false;
        prev=p;
        previousAxis=f;
        margin=nextMargin;
        eta=nextEta;
    }
    return true;
}

static bool trafficClear(const TrafficCar& c,const DriveLimits& limits,
                         const std::vector<TrafficCar>& cars,Racers racers) {
    for (const Racer& racer:racers) {
        const Vehicle& player=*racer.car;
        const Spec& s=spec(player.model);
        // Don't pull across the player's reversing path after a sideswipe.
        const bool rival=!racer.sight;
        if (!rival && c.desired<0 && len2(c.p-player.p)<10*10 &&
            !recoveryClear(c,limits,player.p,dir(player.yaw),s.length*.5f,s.width*.5f,s.height,
                           V3{dir(player.yaw)*-3.f,0},.45f)) return false;
        // A waiting rival will yield while the driver clears the lane.
        const bool waiting=rival && len2(player.velocity)<1.f;
        if (!recoveryClear(c,limits,player.p,dir(player.yaw),s.length*.5f,s.width*.5f,s.height,
                           waiting ? V3{} : player.velocity,waiting ? .12f : .45f))
            return false;
    }
    for (const auto& other:cars) {
        if (&other==&c) continue;
        if (!recoveryClear(c,limits,other.p,dir(other.yaw),other.halfLength(),other.halfWidth(),
                           other.height(),other.velocity,.45f)) return false;
    }
    return true;
}

// All four wheels on the street, none on a sidewalk or beside it.
static bool onStreet(const City& city,const TrafficCar& c,V3 p,V2 facing) {
    for (float x:{.5f,-.5f}) for (float y:{.85f,-.85f}) {
        const V3 wheel=p+V3{facing*(x*c.chassis().wheelbase)+right(facing)*(y*c.halfWidth()),0};
        const Hit h=city.sample(wheel,c.road);
        if (!h.valid() || std::abs(city.tireHeight(wheel,h,0)-h.groundZ)>=.05f) return false;
    }
    return true;
}

// The cheapest checks first: a driver looks for his way several times a second.
static bool recoveryPath(const City& city,TrafficCar& c,const Traffic& traffic,Racers racers,const DriveLimits& limits) {
    std::array<V3,33> track;
    float distance=0;
    const float lock=std::tan(steeringLock)/c.chassis().wheelbase;
    for (int i=0;i<=32;++i) {
        float t=i/32.f;
        const V2 tangent=derivative(c,t).xy();
        // Reject a cusp or a turn tighter than full steering lock.
        if (len2(tangent)<.01f || std::abs(recoveryCurvature(c,t,tangent))>lock) return false;
        track[i]=recoveryCenter(c,t);
        distance+=len(track[i]-(i ? track[i-1] : c.p));
    }
    if (!trafficClear(c,limits,traffic.cars,racers)) return false;
    // An existing junction reservation takes precedence over a new merge.
    for (const auto& other:traffic.cars)
        if (other.node>=0 && other.speed>.25f && conflict(city,other,c)) return false;
    for (V3 p:track) {
        Hit h=city.sample(p,c.road);
        if (!h.valid() || std::abs(city.driveHeight(p,h)-p.z)>.6f) return false;
    }
    const int cx=cellCoord(c.p.x),cy=cellCoord(c.p.y);
    const float body=c.halfLength()+c.halfWidth()+distance/64+.2f;
    auto clear=[&](const Footprint& box) {
        const float reach=body+.5f*(box.size.x+box.size.y);
        if (len2((box.base-c.p).xy())>(reach+distance)*(reach+distance) ||
            std::none_of(track.begin(),track.end(),[&](V3 p) {return len2((box.base-p).xy())<reach*reach;})) return true;
        if (box.fixture!=Fixture::Solid && std::any_of(traffic.broken.begin(),traffic.broken.end(),
            [&](const Breakage& entry){return entry.matches(box.base);})) return true;
        return recoveryClear(c,limits,box.base,dir(box.yaw),box.size.x*.5f,box.size.y*.5f,box.height);
    };
    for (int y=cy-1;y<=cy+1;++y) for (int x=cx-1;x<=cx+1;++x) {
        if (traffic.fenced) if (auto it=traffic.fenced->barricades.find(cellKey(x,y)); it!=traffic.fenced->barricades.end())
            for (const auto& box:it->second) if (!clear(box)) return false;
        auto it=city.cells.find(cellKey(x,y));
        if (it==city.cells.end()) continue;
        for (int id:it->second.lots)
            if (city.lots[id].landmark==Landmark::None && !clear(city.lots[id].solid(c.p.z))) return false;
        for (const auto& box:it->second.fixtures) if (!clear(box)) return false;
    }
    // Whoever stands on a sidewalk drives down from it, and nobody goes up on one.
    bool down=c.desired<0;
    if (!down) for (int i=0;i<=16;++i) {
        const float t=i/16.f;
        V3 p=recoveryCenter(c,t);
        p.z=city.driveHeight(p,city.sample(p,c.road));
        const bool street=onStreet(city,c,p,unit(derivative(c,t).xy()));
        if (down && !street) return false;
        down|=street;
    }
    c.arcLength=distance;
    return true;
}

// Finish on a lane upstream of the bar. Only a car already inside the
// junction can clear it onto a legal exit. It never acquires a green light
// or stop credit by waiting for the skid to finish. A driver released at the bar
// or held up there by a wreck may steer around it. Beside it, only ways ahead count.
static void planRecovery(const City& city,TrafficCar& c,const Hit& hit,const Traffic& traffic,
                         Racers racers,const DriveLimits& limits,double time,bool released,bool beside) {
    const Vehicle& player=*racers[0].car;
    const Road& road=city.roads[hit.road];
    V2 facing=dir(c.yaw);
    // A broadside car has little directional preference. Keep it on its
    // own side of the centre line instead of crossing opposing lanes.
    float alignment=dot(facing,hit.tangent.xy());
    c.forward=road.oneWay || (std::abs(alignment)<.4f && std::abs(hit.offset)>.5f ?
                              hit.offset>0 : alignment>=0);
    float sign=signOfTravel(c);
    int node=destination(road,c.forward);
    float entry=toEntry(city,c);
    const float pivot=.5f*c.chassis().wheelbase;
    auto join=[&](int id,bool forward,float station,int lane,bool reverse,float late=1) { // More than 1 turns in late.
        const Road& r=city.roads[id];
        float direction=forward ? 1.f : -1.f;
        float remaining=forward ? r.length()-station : station;
        if ((traffic.fenced && traffic.fenced->shut[id][forward]) ||
            remaining<setback(city,destination(r,forward),r)+c.halfLength()+2 ||
            r.length()-remaining<setback(city,destination(r,!forward),r)) return false;
        bool valid=false;
        forEachExit(city,destination(r,forward),id,lane,[&](int,int,float){valid=true;});
        if (!valid) return false;
        V3 center=r.surface(station,direction*r.laneOffset(lane));
        V3 along=r.tangent(station)*direction;
        c.start=c.p-V3{facing*pivot,0};
        c.end=center-V3{unit(along.xy())*pivot,0};
        float distance=len(c.end-c.start);
        float bend=1-sat(dot(along.xy(),facing));
        float arm=distance*(reverse ? -1.f : 1.f);
        c.c1=c.start+V3{facing,0}*(arm*late*lerp(.37f,.59f,bend));
        c.c2=c.end-along*(arm*(2-late)*lerp(.33f,.25f,bend));
        c.desired=reverse ? Reverse : Merge;
        if (!recoveryPath(city,c,traffic,racers,limits)) return false;
        c.road=id;
        c.forward=forward;
        c.lane=lane;
        c.s=station;
        float shift=cross(unit(along.xy()),(center-c.p).xy());
        c.indicator=id!=hit.road ? float(turnDirection({facing,0},outward(r,destination(r,!forward)))) :
                    std::abs(shift)>.6f ? std::copysign(1.f,shift) : 0.f;
        return true;
    };
    float offset=sign*hit.offset;
    int lane=0;
    for (int i=1;i<road.lanes;++i)
        if (std::abs(offset-road.laneOffset(i))<std::abs(offset-road.laneOffset(lane))) lane=i;
    const V2 along=unit(hit.tangent.xy())*sign;
    // How far away the rear of a wreck in this lane is, or a lot. A lane with one in it leads nowhere.
    const auto space=[&](float center) {
        float room=1e6f;
        forEachWreck(city,c,traffic.cars,racers,[&](V3 p,V2 axis,float length,float width) {
            const V3 d=p-c.p;
            const float far=dot(d.xy(),along)-c.halfLength()-projectedExtent(along,axis,length,width);
            if (far>0 && far<25 && std::abs(d.z)<1.6f && overlapsLane(c,along,offset+cross(along,d.xy())-center,axis,length,width))
                room=std::min(room,far);
        });
        return room;
    };
    const float nose=entry-c.halfLength();
    const float fromStart=road.length()-entry-setback(city,node,road);
    const int origin=destination(road,!c.forward);
    if (entry>=0 && nose<Berth+3 && (!city.nodes[node].signal || signalAt(city,node,hit.road,time)==Light::Green))
        forEachWreck(city,c,traffic.cars,racers,[&](V3 p,V2,float,float) {
            released|=std::min(len2(p-city.nodes[node].p),len2(p-c.p))<15*15;
        });
    released&=nose<Berth+3; // Already past the junction, the next one is far away.
    const int inside=entry<0 || released ? node : fromStart<setback(city,origin,road) ? origin : -1;
    // Trying every way at once takes milliseconds. Each look tries the next few.
    const int look=int(time*3)+c.id;
    // Nobody gets around what stands straight ahead in one bend. Pull up beside it first, if there is a way on from there.
    const auto pullAside=[&] {
        const V2 ahead=inside>=0 ? facing : along;
        V3 place{};
        float far=30,half=0;
        forEachWreck(city,c,traffic.cars,racers,[&](V3 p,V2 axis,float length,float width) {
            const V3 d=p-c.p;
            const float distance=dot(d.xy(),ahead);
            if (distance<=0 || distance>=far || std::abs(d.z)>1.6f || !overlapsLane(c,ahead,cross(ahead,d.xy()),axis,length,width)) return;
            far=distance;
            place=d;
            half=projectedExtent(right(ahead),axis,length,width);
        });
        if (far==30) return false;
        // Whoever is racing along here goes first.
        for (const Racer& racer:racers) {
            const V3 d=c.p-racer.car->p;
            const float distance=len(d);
            if (std::abs(d.z)<6 && distance<7*std::min(dot(racer.car->velocity,d)/std::max(1.f,distance),40.f)) return false;
        }
        const TrafficCar before=c;
        const float across=cross(ahead,place.xy());
        const float near=across>0 ? -1.f : 1.f;
        const float gap=look%4<2 ? .6f : 1.4f, side=look%2 ? -near : near;
        for (float on:{0.f,-3.f,3.f,6.f}) {
            c=before;
            const V3 spot=c.p+V3{ahead*(far+on)+right(ahead)*(across+side*(half+c.halfWidth()+gap)),0};
            const Hit there=city.sample(spot,hit.road);
            if (!there.valid()) continue;
            const V2 end=inside>=0 ? facing : unit(there.tangent.xy())*sign;
            if (!onStreet(city,c,{spot.xy(),there.groundZ},end)) continue;
            // On the other side only while nobody comes.
            if (inside<0 && !road.oneWay && sign*there.offset<c.halfWidth() &&
                std::any_of(traffic.cars.begin(),traffic.cars.end(),[&](const TrafficCar& other) {
                    if (other.hold<0 || other.road!=hit.road || other.forward==c.forward) return false;
                    const float distance=(other.s-hit.s)*sign;
                    return distance>-10 && distance<far+(other.speed>.5f ? 55 : 14);
                })) continue;
            c.start=c.p-V3{facing*pivot,0};
            c.end=V3{spot.xy()-end*pivot,there.groundZ};
            const float arm=.45f*len(c.end-c.start);
            c.c1=c.start+V3{facing*arm,0};
            c.c2=c.end-V3{end*arm,0};
            c.desired=Aside;
            if (!recoveryPath(city,c,traffic,racers,limits)) continue;
            c.road=there.road;
            c.forward=city.roads[there.road].oneWay || dot(end,there.tangent.xy())>=0;
            c.s=there.s;
            c.indicator=side;
            const TrafficCar path=c;
            c.p={spot.xy(),there.groundZ};
            c.yaw=heading(end);
            c.arcLength=0;
            planRecovery(city,c,there,traffic,racers,limits,time,released,true);
            const bool onward=c.arcLength>0;
            c=path;
            if (onward) return true;
        }
        c=before;
        return false;
    };
    // The straightest way out of a junction first, and rather around a wreck than off to the side.
    const auto leave=[&](float from,float to) {
        std::vector<std::pair<float,int>> exits;
        for (int i:city.nodes[inside].roads) {
            const Road& out=city.roads[i];
            const float turn=dot(facing,outward(out,inside).xy());
            if (turn>from && turn<=to && !(out.oneWay && out.a!=inside) && !pullout(city,i) && !barred(city,traffic.fenced,inside,i))
                exits.push_back({-turn,i});
        }
        std::ranges::sort(exits);
        for (const auto& [turn,i]:exits) {
            const Road& out=city.roads[i];
            const float mouth=setback(city,inside,out);
            for (int k=0;k<out.lanes;++k) for (float extra:{2.f,8.f,14.f})
                if (join(i,out.a==inside,stationFrom(out,inside,mouth+extra),(std::min(lane,out.lanes-1)+k)%out.lanes,false,
                         look%3==0 ? 1.f : look%3==1 ? 1.4f : .6f)) return true;
        }
        return false;
    };
    if (inside>=0 && (leave(.7f,1.1f) || (!beside && pullAside()) || leave(-.3f,.7f))) return;
    const float room=space(road.laneOffset(lane));
    for (bool reverse:{false,true}) {
        if (reverse && (beside || (inside<0 && road.lanes==1 && pullAside()))) return;
        if (reverse && room>.8f*Berth && room<1e6f) return; // Enough to pull out, as soon as the next lane lets him.
        for (int i=0;i<road.lanes;++i) {
            int target=(lane+i)%road.lanes;
            if (space(road.laneOffset(target))<1e6f) continue;
            for (float distance:{3.f,7.f,11.f,15.f,19.f}) {
                if (reverse && distance>11) break;
                float run=reverse ? -distance : std::min(distance,entry-c.halfLength()-2);
                if (!reverse && run<.5f) break;
                if (join(hit.road,c.forward,hit.s+sign*run,target,reverse)) return;
                if (!reverse && run<distance) break;
            }
        }
    }
    // No direct merge. Back up, stop, then plan again from the new pose.
    auto backUp=[&](V2 end,V2 delta,float startArm,float endArm) {
        float station=hit.s+dot(delta+(end-facing)*pivot,hit.tangent.xy());
        float fromStart=c.forward ? station : road.length()-station;
        if (fromStart<setback(city,destination(road,!c.forward),road)+c.halfLength()) return false;
        c.start=c.p-V3{facing*pivot,0};
        c.end=c.start+V3{delta,road.at(station).z-hit.p.z};
        c.c1=c.start-V3{facing,0}*startArm;
        c.c2=c.end+V3{end,0}*endArm;
        c.desired=Reverse;
        if (!recoveryPath(city,c,traffic,racers,limits)) return false;
        c.s=station;
        c.lane=lane;
        return true;
    };
    float error=wrapAngle(heading(along)-c.yaw);
    if (std::abs(error)<radians(15)) {
        // Beside a wall the nose cannot swing out. Straighten early and
        // reverse parallel to the curb to make room to pass the player.
        if (std::abs(offset-road.laneOffset(lane))<.6f || dot((player.p-c.p).xy(),along)<0 ||
            len2(c.p-player.p)>12*12) return;
        for (float run:{7.f,4.f})
            if (backUp(along,-along*run,.125f*run,.5f*run)) return;
        return;
    }
    // Turn a broadside car through part of a circle.
    for (float limit:{.9f,.55f,.3f}) {
        float turn=clamp(error,-limit,limit);
        V2 end=rotate(facing,turn);
        float radius=4.5f;
        V2 delta=right(end-facing)*std::copysign(radius,turn);
        float arm=4.f/3*radius*std::tan(std::abs(turn)*.25f);
        if (backUp(end,delta,arm,arm)) return;
    }
}

static void rejoin(const City& city,TrafficCar& c,const std::vector<TrafficCar>& cars,
                   Racers racers,float dt,const DriveLimits& limits) {
    const float sign=c.desired<0 ? -1.f : 1.f;
    const float wheelbase=c.chassis().wheelbase;
    if (c.progress==0) {
        // Set the wheels before rolling so tire direction never trails the curve.
        const float steer=std::atan(sign*wheelbase*recoveryCurvature(c,0,derivative(c,0).xy()));
        c.steer=approach(c.steer,steer,3.f*dt);
        if (std::abs(c.steer-steer)>.001f) return;
    }
    float speed=c.speed;
    float target=std::abs(c.desired)*limits.pace;
    if (c.desired<Merge || toEntry(city,c)<c.halfLength()+5)
        target=std::min(target,std::sqrt(4*len(c.p-recoveryCenter(c,1))));
    if (target>0 && !trafficClear(c,limits,cars,racers)) target=0;
    c.speed=approach(speed,target,(target<speed ? limits.braking : limits.acceleration)*dt);
    c.braking=c.speed<speed || c.speed<.2f;
    float travel=.5f*(speed+c.speed)*dt;
    if (travel==0) {
        c.hold=-.35f;
        c.arcLength=c.progress=c.indicator=c.yawRate=0;
        c.velocity={};
        return;
    }
    advanceCurve(c,travel);
    c.progress=std::min(1.f,c.progress);
    c.p=recoveryCenter(c,c.progress);
    c.p.z=city.driveHeight(c.p,city.sample(c.p,c.road));
    const V3 tangent=derivative(c,c.progress);
    const V3 f=unit(tangent);
    const V2 facing=unit(f.xy())*sign;
    const float curvature=recoveryCurvature(c,c.progress,tangent.xy());
    c.yaw=heading(facing);
    c.yawRate=curvature*len(f.xy())*c.speed;
    c.velocity=f*c.speed+V3{right(facing)*(.5f*wheelbase*c.yawRate),0};
    c.pitch=damp(c.pitch,sign*std::atan2(f.z,len(f.xy())),9,dt);
    c.steer=std::atan(sign*wheelbase*curvature);
}

constexpr float Scrape=.5f*Gravity; // Sheet metal on the road.

// A negative hold releases the lane controller. Both axles still stand on their tires, which grip against
// the way they slip. That slows the slide and the spin together, and a rolling car follows its nose.
// Reports when it stands on a road again.
static bool slide(const City& city,TrafficCar& c,float dt,const DriveLimits& limits,Hit& hit) {
    c.steer=damp(c.steer,0,3,dt);
    const V2 f=dir(c.yaw);
    const V2 speed{dot(c.velocity.xy(),f),dot(c.velocity.xy(),right(f))};
    const bool rolled=c.rolled(); // Then sheet metal scrapes along, equally in every direction.
    const float grip=(c.rise!=0 ? 0.f : rolled ? Scrape : limits.scrub)*dt,arm=.5f*c.chassis().wheelbase,radius=c.gyration();
    V2 slowed{};
    float turned=0;
    bool still=true;
    for (float x:{arm,-arm}) {
        // Braked wheels slip an eighth of the way they roll and lock at a walking pace.
        const V2 slip{speed.x/(rolled ? 1.f : clamp(std::abs(speed.x),1.f,8.f)),speed.y+c.yawRate*x};
        const V2 pull=slip*(.5f*std::min(1.f,grip/std::max(.001f,len(slip))));
        slowed+=pull;
        turned+=x*pull.y/(radius*radius);
        still&=len(slip)<=grip;
    }
    c.velocity=still ? V3{} : V3{c.velocity.xy()-f*slowed.x-right(f)*slowed.y,0};
    c.yawRate=still ? 0 : c.yawRate-turned;
    for (int i=0;i<4 && !rolled && c.rise==0;++i) {
        Knock knock;
        float tip=0;
        if (!catchCurb(city,c.chassis(),c.p,c.yaw,c.road,c.velocity.xy(),c.yawRate,i,dt,knock,tip)) continue;
        c.velocity+=V3{knock.velocity,0};
        c.yawRate+=knock.spin;
        c.rock.y+=tip;
        c.damage.bend(i,knock.closing,1);
    }
    c.speed=len(c.velocity);
    c.yaw=wrapAngle(c.yaw+c.yawRate*dt);
    c.p+=c.velocity*dt;
    hit=city.sample(c.p,c.road);
    if (!hit.valid()) return false;
    float ground=city.driveHeight(c.p,hit);
    if (std::abs(ground-c.p.z)>1.f) return false;
    c.p.z=ground;
    c.road=hit.road;
    c.s=hit.s;
    return still;
}

static void skid(const City& city,TrafficCar& c,const Traffic& traffic,
                 Racers racers,double time,float dt,const DriveLimits& limits) {
    if (c.rolled() && !c.damage.revision) { // Repaired while nobody looked.
        c.rock={};
        c.stance=c.previous.stance=trafficStance(city,c);
    }
    Hit hit;
    if (!slide(city,c,dt,limits,hit) || pullout(city,c.road) || limits.pace==0 || c.rolled()) return;
    c.hold+=dt;
    if (c.hold<0) return;
    c.hold=-.35f;
    planRecovery(city,c,hit,traffic,racers,limits,time);
}

void Traffic::clearAt(V3 p,float radius) {
    std::erase_if(cars,[&](const TrafficCar& c){return len2(c.p-p)<=radius*radius;});
}

void Traffic::clearJam(const Course& course,const Vehicle& player,const Vehicle& racer) {
    const auto minds=[&](const Vehicle& person,const Sight& eye,V3 p) {
        const Racer other{&person,{},&eye};
        return &person!=&racer && (len2(p-person.p)<18*18 || watched(Racers(&other,1),p));
    };
    std::erase_if(cars,[&](const TrafficCar& c) {
        return len2(c.velocity)<5*5 && len2(c.p-racer.p)<60*60 &&
               std::ranges::any_of(course.route.line,[&](V3 p) {return len2(c.p-p)<10*10;}) &&
               !minds(player,sight,c.p) &&
               std::ranges::none_of(guests,[&](const Guest& g) {return minds(*g.car,g.sight,c.p);});
    });
}

static constexpr double Lap=655.36; // Metres travelled start over after this many on the way to another Mac.

static DriveLimits startStep(const City& city,TrafficCar& c,float dt) {
    c.previous={c.p,c.stance,c.yaw,c.pitch,c.steer,c.travelMeters};
    if (!c.damage.live()) return {};
    const Spec& chassis=c.chassis();
    c.damage.advance(chassis,pose(c.p,c.yaw,c.pitch),c.velocity,city,dt,c.road,c.yawRate);
    return driveLimits(c.damage,chassis);
}

// The lowest edge of the body at this roll, to the right and up from the mass center.
static V2 lowestEdge(const Spec& s,float roll) {
    const V2 outline[]{{.5f*s.track,0},{.48f*s.width,.46f*s.height},{.405f*s.width,.8f*s.height},{.3f*s.width,s.height}};
    V2 lowest{0,1.e6f};
    for (V2 p:outline) for (float side:{-1.f,1.f}) {
        const V2 at=rotate({side*p.x,p.y-s.cg},-roll);
        if (at.y<lowest.y) lowest=at;
    }
    return lowest;
}

// Thrown up by an explosion it turns freely until a wheel or an edge of the body is down again.
static void soar(TrafficCar& c,V3 rest,float dt) {
    const Spec& s=c.chassis();
    c.rise-=Gravity*dt;
    const float next=c.stance.y+c.rock.y*dt,pitch=clamp(c.stance.x+c.rock.x*dt,rest.x-.16f,rest.x+.16f);
    c.previous.stance.y+=wrapAngle(next)-next;
    const float roll=wrapAngle(next)-rest.y;
    const float ground=rest.z-lowestEdge(s,roll).y-s.cg*std::cos(roll)+.5f*s.wheelbase*std::abs(std::sin(pitch-rest.x));
    c.stance={pitch,wrapAngle(next),c.stance.z+c.previous.p.z-c.p.z+c.rise*dt};
    if (c.stance.z>ground) return;
    c.stance.z=ground;
    if (c.rise<0) c.rise=c.rise<-3 ? -.2f*c.rise : 0.f;
}

// A car that has been tipped off its springs rolls over the edges of its body: gravity pulls it down past the edge it
// stands on, sliding along drives it on, and every edge it falls onto takes speed away. It ends on its wheels, side or roof.
static void rollOver(TrafficCar& c,V3 rest,float dt) {
    const Spec& s=c.chassis();
    if (!c.damage.revision) ++c.damage.revision; // It stays there until it is repaired.
    const float inertia=.1444f*s.width*s.width,roll=c.stance.y-rest.y;
    const V2 on=lowestEdge(s,roll);
    const float load=std::max(0.f,Gravity+c.rock.y*c.rock.y*on.y);
    const float slip=dot(c.velocity.xy(),right(dir(c.yaw)))+c.rock.y*on.y;
    c.rock.y-=load*(on.x+clamp(slip,-1.f,1.f)*Scrape/Gravity*on.y)/(inertia+on.x*on.x)*dt;
    const float next=roll+c.rock.y*dt;
    const V2 onto=lowestEdge(s,next);
    if (len2(onto-on)>.01f) c.rock.y*=std::max(0.f,(inertia+on.x*onto.x)/(inertia+onto.x*onto.x));
    c.previous.stance.y+=wrapAngle(next)-next; // Upside down, the angle starts over from the other end.
    c.stance={damp(c.stance.x,rest.x,4,dt),rest.y+wrapAngle(next),rest.z-onto.y-s.cg*std::cos(next)};
}

static void settleBody(const City& city,TrafficCar& c,float dt) {
    c.travelMeters+=dot(c.p-c.previous.p,pose({},c.yaw,c.pitch).x);
    if (c.hold>=0) {
        // Its driver on another Mac has not said yet that the blast moved it.
        c.rise=std::max(0.f,c.rise-Gravity*dt);
        if (c.rise==0) c.rock={};
        return;
    }
    if (c.rise!=0) return soar(c,trafficStance(city,c),dt);
    // The body glides along its own plane and settles on the ground below it through its springs.
    // Neither a curb nor the first knock out of the lane can jolt it.
    const V3 up=pose({},c.yaw,c.stance.x,c.stance.y).z;
    c.stance.z-=dot(c.p-c.previous.p,up)/up.z;
    const V3 rest=trafficStance(city,c);
    const V2 off=(c.stance-rest).xy();
    if (std::abs(off.y)>.15f && !(std::abs(off.y)<.2f && off.y*c.rock.y<0)) return rollOver(c,rest,dt);
    if (len2(c.rock)>.0004f || (len2(c.rock)>0 && len2(off)>.00003f)) {
        // A blow rocks it over the wheels on that side.
        c.rock-=(off*60+c.rock*6)*dt;
        const Spec& s=c.chassis();
        const auto lift=[&](V2 angle) {return .5f*(s.wheelbase*std::abs(std::sin(angle.x))+s.track*std::abs(std::sin(angle.y)));};
        const V2 lean{clamp(off.x+c.rock.x*dt,-.16f,.16f),clamp(off.y+c.rock.y*dt,-.16f,.16f)};
        c.stance=rest+V3{lean,(c.stance.z-rest.z-lift(off))*std::exp(-12*dt)+lift(lean)};
        return;
    }
    c.rock={};
    c.stance=lerp(c.stance,rest,1-std::exp(-12*dt));
}

// How a car that another Mac drives goes on, in place of its driver. Reports the arrival on another road.
static bool carry(const City& city,TrafficCar& c,float age,float dt,const DriveLimits& limits={},float extra=0) {
    if (c.hold>=0) {
        // Nobody brakes or pulls away the same way for much longer than a second.
        const float next=std::max(0.f,c.speed+c.pull*dt*(age<1 ? 1.f : std::exp(3*(1-age))));
        const float travel=std::max(0.f,.5f*(c.speed+next)*dt+extra);
        c.speed=next;
        return roll(city,c,travel,c.pull,dt);
    }
    if (!c.link.backing) {
        Hit hit;
        slide(city,c,dt,limits,hit);
        return false;
    }
    c.yaw=wrapAngle(c.yaw+c.yawRate*dt);
    c.velocity={rotate(c.velocity.xy(),c.yawRate*dt),0};
    c.p+=c.velocity*dt;
    const Hit hit=city.sample(c.p,c.road);
    if (const float ground=city.driveHeight(c.p,hit); std::abs(ground-c.p.z)<1.f) c.p.z=ground;
    return false;
}

static void follow(const City& city,TrafficCar& c,double now,float dt,const DriveLimits& limits) {
    TrafficCar::Link& l=c.link;
    c.p-=l.drift;
    c.yaw=wrapAngle(c.yaw-l.twist.z);
    float extra=0;
    if (c.hold>=0) {
        // Close a gap in the lane by driving a little faster or slower, never backward.
        const float before=l.ahead.x;
        settle(l.ahead,l.aheadRate,6.f);
        extra=l.ahead.x-before;
        const float least=-.5f*(c.speed+std::max(0.f,c.speed+c.pull*dt))*dt;
        if (extra<least) {
            l.ahead.x=before+least;
            l.aheadRate={};
        }
    }
    if (carry(city,c,float(now-l.time),dt,limits,extra)) {
        c.next=std::exchange(l.then,-1);
        connect(city,c);
    }
    settle(l.drift,l.driftRate,30.f);
    settle(l.twist,l.twistRate,15.f);
    c.p+=l.drift;
    c.yaw=wrapAngle(c.yaw+l.twist.z);
}

void Traffic::hear(const City& city,TrafficCar state,double stamp) {
    const auto known=std::find_if(cars.begin(),cars.end(),[&](const TrafficCar& c) {return c.id==state.id;});
    if (known!=cars.end()) {
        auto& l=known->link;
        if (stamp<=l.time) return;
        // The others learn a moment later that it was hit here.
        if (l.driver==seat && (state.link.driver==seat || stamp<l.struck+.35)) {
            l.time=stamp;
            return;
        }
    } else if (cars.size()>=Crowd) return;

    // Bring it up to now.
    const float age=clamp(float(clock-stamp),0.f,1.f);
    const DriveLimits limits=known!=cars.end() && known->damage.revision ? driveLimits(known->damage,known->chassis()) : DriveLimits{};
    if (state.hold>=0) {
        const float progress=state.progress;
        connect(city,state);
        state.progress=progress;
        advance(city,state,0);
    }
    const int strides=int(std::ceil(age/(state.hold<0 ? .017f : .034f)));
    for (int i=0;i<strides;++i) {
        const V3 from=state.p;
        if (carry(city,state,age*i/strides,age/strides,limits)) {
            state.next=-1;
            connect(city,state);
        }
        state.travelMeters+=dot(state.p-from,pose({},state.yaw,state.pitch).x);
    }
    state.link.time=stamp;
    const auto anew=[&](TrafficCar& c) {
        c=state;
        c.stance=c.hold<0 ? trafficStance(city,c) : V3{};
        c.previous={c.p,c.stance,c.yaw,c.pitch,c.steer,c.travelMeters};
    };
    if (known==cars.end()) {
        // The host's cars show up in the street this Mac had before it joined. From now on only theirs count.
        if (sight.sees(state.p+Up*.85f,3.f) && len2(state.p-sight.lens.eye.origin)<Horizon*Horizon)
            std::erase_if(cars,[](const TrafficCar& c) {return c.id<0;});
        anew(cars.emplace_back());
        return;
    }
    TrafficCar& c=*known;
    TrafficCar::Link& l=c.link;
    if (c.hold>=0 && state.hold>=0) {
        // It keeps to its own way through the streets, which can be a junction ahead or behind.
        const bool here=c.road==state.road && c.forward==state.forward && c.lane==state.lane &&
                        (c.progress==0 || state.next<0 || c.next==state.next);
        const bool before=!here && c.next==state.road;
        const bool past=!here && state.next==c.road;
        if (state.next>=0 && here && c.next!=state.next) {
            c.next=state.next;
            connect(city,c);
        } else if (state.next>=0 && before) l.then=state.next;
        float ahead=float(std::remainder(c.travelMeters-state.travelMeters,Lap));
        if (here && c.progress==0 && state.progress==0) {
            ahead=(c.s-state.s)*signOfTravel(c);
            const double shift=state.travelMeters+ahead-c.travelMeters;
            c.travelMeters+=shift;
            c.previous.travelMeters+=shift;
        }
        if ((here || before || past) && std::abs(ahead)<40) {
            l.aheadRate.x+=c.speed-state.speed;
            l.ahead.x=ahead;
            l.time=stamp;
            l.driver=state.link.driver;
            c.speed=state.speed;
            c.pull=state.pull;
            c.braking=state.braking;
            c.indicator=state.indicator;
            return;
        }
    }
    // Out of its lane, or back in it. Fade from what was shown.
    V3 drift=c.p-state.p;
    const float twist=wrapAngle(c.yaw-state.yaw);
    state.damage=c.damage;
    state.unseen=c.unseen;
    state.link.struck=std::max(state.link.struck,l.struck);
    if (len2(drift)>15.f*15.f) {
        anew(c);
        return;
    }
    if (state.hold>=0) drift.z=0;
    const V2 change=c.velocity.xy()+l.driftRate.xy()-state.velocity.xy();
    // Quicker than its tires can do it, so it was hit.
    const bool crash=c.hold>=0 || len2(change)>9.f;
    state.link.drift=drift;
    state.link.twist={0,0,twist};
    state.rock=c.rock;
    state.rise=c.rise;
    if (crash) state.rock+=bodyKick(c.chassis(),dir(c.yaw),TrafficCar::Bumper,-change);
    else {
        state.link.driftRate={change,0};
        state.link.twistRate={0,0,c.yawRate+l.twistRate.z-state.yawRate};
    }
    state.p+=drift;
    state.yaw=wrapAngle(state.yaw+twist);
    state.previous=c.previous;
    if (c.hold<0 && !(state.link.backing && c.rolled())) state.stance=c.stance;
    else state.stance=state.previous.stance=trafficStance(city,c);
    if (state.hold>=0) {
        state.pitch=c.pitch;
        state.steer=c.steer;
    } else {
        state.travelMeters=c.travelMeters;
        state.pitch=c.pitch;
    }
    c=state;
}

void Traffic::own() {
    for (const TrafficCar& c:cars) nextId=std::max(nextId,c.id+1);
    if (nextId>65535) nextNumber(*this);
    for (TrafficCar& c:cars) {
        c.link={};
        if (c.id>=0) continue;
        c.id=nextId;
        nextNumber(*this);
    }
    guests.clear();
    seat=0;
}

void Traffic::follow(const City& city,Vehicle& player,double time,float dt,V3 previousPlayer,Race* grid,bool allowLocalSpread) {
    populateNearby=false;
    // Whatever the host no longer mentions is far away, or was taken out where nobody looked.
    // What is left of this Mac's own street goes as soon as nobody looks, or one of the host's cars is in the way.
    for (TrafficCar& c:cars) if (c.id<0 && std::any_of(cars.begin(),cars.end(),[&](const TrafficCar& other) {
        const V2 d=rotate((other.p-c.p).xy(),-c.yaw);
        return other.id>0 && std::abs(d.x)<5 && std::abs(d.y)<1.8f;
    })) c.id=0;
    double newest=-1;
    for (const TrafficCar& c:cars) newest=std::max(newest,c.link.time);
    const Racer me{&player,city.sample(player.p,player.road),&sight};
    const Racers racers(&me,1);
    std::erase_if(cars,[&](const TrafficCar& c) {return !c.id || ((c.id<0 || c.link.time<newest-Forgotten) && !watched(racers,c.p));});
    Rng rng{seed};
    std::vector<Whereabouts> places(cars.begin(),cars.end());
    for (std::size_t i=0;i<cars.size();++i) {
        TrafficCar& c=cars[i];
        const DriveLimits limits=startStep(city,c,dt);
        // The host echoes even cars we hit. A vanished wreck may still be in view here.
        if (c.id>0 && clock-c.link.time>Forgotten && c.damage.onFire()) c.damage.fireTicks=0;
        Hit hit;
        if (c.link.driver==seat || (c.id<0 && c.hold<0)) slide(city,c,dt,limits,hit);
        else if (c.id>0) night::follow(city,c,clock,dt,limits);
        else {
            if (c.arcLength<=0) planMovement(city,c,rng,time,cars,false);
            drive(city,c,*this,places,racers,time,dt,rng,limits);
        }
        places[i]=c;
    }
    seed=rng.seed;
    resolveContacts(city,player,previousPlayer,dt,grid,allowLocalSpread);
    for (TrafficCar& c:cars) settleBody(city,c,dt);
}

void Traffic::tick(const City& city,Vehicle& player,double time,float dt,int limit,V3 previousPlayer,Race* grid,bool allowLocalSpread) {
    if (dt<=0) return;
    // A race has its own setting. Free roam keeps the driver's preference.
    const Density level=grid && grid->active ? grid->density() : density;
    static const Course anywhere{}; // Of a Chase.
    const Course* race=!grid || !grid->active ? nullptr : grid->tag() ? &anywhere : &city.courses[grid->course];
    const Course* stood=std::exchange(fenced,grid ? grid->fenced(city) : nullptr);
    for (const Guest& g:guests) if (g.course) {
        race=g.course;
        fenced=g.barricades && !race->closed() ? race : nullptr;
    }
    // The barricades of a race go up behind a camera cut, and whoever is on the way to one goes.
    if (fenced && fenced!=stood) std::erase_if(cars,[&](const TrafficCar& c) {
        return shutIn(city,fenced,c) || (c.next>=0 && barred(city,fenced,destination(city.roads[c.road],c.forward),c.next));
    });
    const bool filled=level!=Density::Off && limit>0;
    if ((!filled && std::none_of(guests.begin(),guests.end(),[](const Guest& g) {return g.limit>0;})) || city.roads.empty()) {
        cars.clear();
        resolveContacts(city,player,previousPlayer,dt,grid,allowLocalSpread);
        return;
    }
    if (cars.capacity()<Crowd) cars.reserve(Crowd);
    std::erase_if(cars,[&](const TrafficCar& c){
        return c.road<0 || c.road>=int(city.roads.size()) ||
               ((!filled || !Traffic::around(player,c.p)) &&
                std::none_of(guests.begin(),guests.end(),[&](const Guest& g) {return g.limit>0 && Traffic::around(*g.car,c.p);}));
    });
    Rng rng{seed};
    // The player, then the friends, then the computer drivers.
    // A driver on another street is visible, but their empty traffic budget must not block spawns here.
    const Sight blind{};
    std::array<Racer,Room::Seats+Race::Field-1> field{{{&player,city.sample(player.p,player.road),filled ? &sight : &blind,filled ? std::min(limit,Capacity) : 0}}};
    std::array<Density,Room::Seats> levels{level};
    std::size_t entries=1;
    for (const Guest& g:guests) {
        levels[entries]=g.density;
        field[entries++]={g.car,city.sample(g.car->p,g.car->road),g.limit>0 ? &g.sight : &blind,std::min(g.limit,Capacity)};
    }
    const int people=int(entries);
    if (grid) for (std::size_t i=0;i<grid->opponents();++i) {
        const auto& rival=grid->rivals[i];
        if (!rival.here || rival.driver==Race::Rival::Driver::Friend) continue;
        field[entries++]={&rival.car,city.sample(rival.car.p,rival.car.road)};
    }
    const std::span<Racer> racers=std::span(field).first(entries);
    decisionClock-=dt;
    const bool decide=decisionClock<=0;
    if (decide) turn=(turn+1)%people;
    for (int i=0;i<people;++i) {
        bool& cut=i ? guests[i-1].fresh : populateNearby;
        // A camera cut may come at any time for a friend, but only counts for the player at a decision.
        if (!(decide && (i==turn || cut)) && !(i && cut)) continue;
        const bool nearby=std::exchange(cut,false);
        if (field[i].limit<=0) continue;
        if (nearby && !i) field[0].sight=&blind;
        std::swap(field[0],field[i]);
        populate(*this,levels[i],city,racers,grid && grid->active ? grid : nullptr,race,nearby || cars.empty(),rng,time);
        std::swap(field[0],field[i]);
        if (nearby && !i) field[0].sight=&sight;
    }
    // At speed, check again after about 20 m of travel.
    if (decide) {
        const Vehicle& next=*field[(turn+1)%people].car;
        decisionClock=std::min(levels[(turn+1)%people]==Density::Busy || field[(turn+1)%people].limit>Raced ? .2f : .5f,
                               20.f/clamp(next.speed(),1.f,80.f))/float(people);
    }
    // Only where everyone around has full streets. A racer meets the drivers he knows.
    const auto full=[&](const TrafficCar& c) {
        bool any=false;
        for (int i=0;i<people;++i) if (field[i].limit>0 && (people==1 || Traffic::around(*field[i].car,c.p))) {
            if (field[i].limit<=Raced) return false;
            any=true;
        }
        return any;
    };
    const bool chase=grid && grid->active && grid->tag() && !grid->event && guests.empty();
    const int count=int(cars.size());
    std::vector<Whereabouts> places(cars.begin(),cars.end());
    for (int i=0;i<count;++i) {
        TrafficCar& c=cars[i];
        const DriveLimits limits=startStep(city,c,dt);
        if (c.link.driver!=seat) {
            // The friend who hit it is done with it, or has gone silent.
            if (clock>c.link.time+.3) c.link={};
            else {
                night::follow(city,c,clock,dt,limits);
                places[i]=c;
                continue;
            }
        }
        if (c.hold<0 && c.arcLength>0) rejoin(city,c,cars,racers,dt,limits);
        else if (c.hold<0) skid(city,c,*this,racers,time,dt,limits);
        else {
            if (c.arcLength<=0) planMovement(city,c,rng,time,cars,full(c),race,fenced);
            if (chase || c.aside.x>0) makeWay(city,c,chase ? racers : Racers{},dt);
            drive(city,c,*this,places,racers,time,dt,rng,limits,race,fenced,full(c));
        }
        places[i]=c;
    }
    resolveContacts(city,player,previousPlayer,dt,grid,allowLocalSpread);
    // A side impact can move a stopped car without turning its wheels.
    // Hand off only after the sweep. A fresh impact cancels the connector.
    for (int i=0;i<count;++i) {
        TrafficCar& c=cars[i];
        settleBody(city,c,dt);
        if (c.hold<0 && c.progress>=1) {
            if (c.desired<Merge) {
                c.speed=0;
                c.velocity={};
                c.hold=-.45f;
                c.arcLength=c.progress=c.indicator=c.yawRate=0;
                continue;
            }
            c.indicator=c.hold=c.desired=0;
            c.aside={};
            planMovement(city,c,rng,time,cars,full(c),race,fenced);
        }
    }
    seed=rng.seed;
}

} // namespace night

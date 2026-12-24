#include "NSVehicle.h"

namespace night {

static float halfLength(const TrafficCar& c) { return c.style==1 ? 2.4f : 2.05f; }
static float halfWidth(const TrafficCar& c) { return c.style==1 ? .95f : .9f; }
static float mass(const TrafficCar& c) { return c.style==1 ? 1700.f : 1300.f; }
static float signOfTravel(const TrafficCar& c) { return c.forward ? 1.f : -1.f; }
static int destination(const Road& r,bool forward) { return forward ? r.b : r.a; }
static float stationFrom(const Road& r,int node,float distance) {
    return r.a==node ? distance : r.length()-distance;
}
static V3 outward(const Road& r,int node) {
    return r.a==node ? r.tangent(0) : -r.tangent(r.length());
}

// Reserve the garage apron and Highbank's one-way lookout for the player.
// Both taper into a through lane before the junction center.
static bool pullout(const City& city,int road) {
    const Road& r=city.roads[road];
    return road==city.garage.road || (r.kind==Street::Local && r.oneWay);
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

Light signalAt(const City& city,int node,int road,double seconds,bool leftTurn) {
    if (node<0 || node>=static_cast<int>(city.nodes.size()) || road<0 ||
        road>=static_cast<int>(city.roads.size()) || !city.nodes[node].signal)
        return Light::Uncontrolled;
    // The circular head and the protected arrow never grant the same
    // approach green together. Drivers and lamp faces use the same clock.
    const bool major=arterial(city,node,road);
    const int start=leftTurn ? (major ? 24 : 50) : (major ? 0 : 34);
    const int duration=leftTurn ? 6 : (major ? 20 : 12);
    const int elapsed=phaseTick(city.nodes[node],seconds)-start*120;
    if (elapsed<0) return Light::Red;
    if (elapsed<duration*120) return Light::Green;
    if (elapsed<(duration+3)*120) return Light::Amber;
    return Light::Red;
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
        if (r.kind==Street::Ramp && arm.kind==Street::Express) return std::min(r.length()*.35f,48.f);
        if (r.kind==Street::Express && arm.kind==Street::Ramp && arm.b==node &&
            dot(outward(r,node),outward(arm,node))>.8f) return std::min(r.length()*.35f,48.f);
        width=std::max(width,arm.halfWidth);
    }
    return std::min(r.length()*.35f,width+2.4f+2.4f);
}

static float toEntry(const City& city,const TrafficCar& c) {
    const Road& r=city.roads[c.road];
    return (c.forward ? r.length()-c.s : c.s)-setback(city,destination(r,c.forward),r);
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
            if ((turn>0 || out.kind==Street::Ramp) && lane!=r.lanes-1) continue;
        }
        visit(i,turn,alignment);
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

static void planMovement(const City& city,TrafficCar& c,Rng& rng) {
    const Road& r=city.roads[c.road];
    const int node=destination(r,c.forward);
    c.next=-1;
    c.progress=c.arcLength=0;
    float total=0;
    forEachExit(city,node,c.road,c.lane,[&](int i,int,float alignment) {
        const float weight=alignment>.8f && city.roads[i].kind==r.kind ? 5.f : 1.f;
        total+=weight;
        if (rng.value()*total<weight) c.next=i;
    });
    if (c.next<0) return;
    const Road& out=city.roads[c.next];
    float s=stationFrom(r,node,setback(city,node,r));
    float e=stationFrom(out,node,setback(city,node,out));
    float sign=out.a==node ? 1.f : -1.f;
    c.start=r.surface(s,signOfTravel(c)*r.laneOffset(c.lane));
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

static void lanePose(const Road& r,TrafficCar& c) {
    V3 f=r.tangent(c.s)*signOfTravel(c);
    c.p=r.surface(c.s,signOfTravel(c)*r.laneOffset(c.lane));
    c.yaw=heading(f.xy());
    c.pitch=std::atan2(f.z,len(f.xy()));
    c.velocity=f*c.speed;
}

static void advance(const City& city,TrafficCar& c,float travel,Rng& rng) {
    const Road& road=city.roads[c.road];
    if (c.progress==0) {
        float remaining=std::max(0.f,toEntry(city,c));
        // The bumper claims the junction. The axle midpoint stays on the
        // approach until it reaches the start of the connector.
        if (c.node<0 && c.next>=0 && travel>0 && travel>remaining-halfLength(c)) {
            c.node=destination(road,c.forward);
            c.hold=0;
        }
        if (travel<=remaining || c.next<0) {
            c.s+=signOfTravel(c)*std::min(travel,remaining);
            lanePose(road,c);
            return;
        }
        c.s=stationFrom(road,c.node,setback(city,c.node,road));
        travel-=remaining;
    }
    // Midpoint integration in arc length keeps speed continuous across the cut.
    float t=c.progress;
    float mid=std::min(1.f,t+.5f*travel/std::max(.01f,len(derivative(c,t))));
    float scale=std::max(.01f,len(derivative(c,mid)));
    c.progress=t+travel/scale;
    if (c.progress<1) {
        V3 f=unit(derivative(c,c.progress));
        c.p=curve(c,c.progress);
        c.yaw=heading(f.xy());
        c.pitch=std::atan2(f.z,len(f.xy()));
        c.velocity=f*c.speed;
        return;
    }
    const Road& out=city.roads[c.next];
    c.lane=exitLane(city,c);
    c.road=c.next;
    c.forward=out.a==c.node;
    c.s=stationFrom(out,c.node,setback(city,c.node,out)+(c.progress-1)*scale);
    c.node=-1;
    c.indicator=0;
    lanePose(out,c);
    planMovement(city,c,rng);
}

static float cruiseSpeed(const City& city,const TrafficCar& c) {
    const Road& r=city.roads[c.road];
    float limit=r.limit*(.9f+.1f*(mixBits(c.id)%101)/100.f);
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
        float exit=city.roads[c.next].limit;
        target=std::min(target,exit*exit+4*std::max(0.f,entry));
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
    // Estimate arrival after the reaction interval using the speed at the
    // bar implied by cruiseSpeed's 2 m/s² braking profile for the turn.
    float eta=gap/std::max(.1f,c.speed);
    if (turn && eta>reaction) {
        float target=std::sqrt(std::max(0.f,c.desired*c.desired-4*gap));
        eta=reaction+2*(gap-reaction*c.speed)/(c.speed+std::min(c.speed,target));
    }
    return signalAt(city,node,c.road,time+eta,turn<0)==Light::Amber;
}

// Use remaining swept paths, allowing independent through lanes to discharge
// together. The same outgoing lane always requires an exclusive receiving gap.
static bool conflict(const City& city,const TrafficCar& c,const TrafficCar& other) {
    if (c.next==other.next && exitLane(city,c)==exitLane(city,other)) return true;
    for (int i=0;i<=10;++i) {
        V3 p=curve(c,i*.1f);
        for (int k=0;k<=10;++k) {
            V3 q=curve(other,lerp(other.progress,1.f,k*.1f));
            if (len2(p-q)<2.7f*2.7f) return true;
        }
    }
    return false;
}

static bool playerCrossing(const City& city,int node,const TrafficCar& c,const Vehicle& player) {
    // Look two seconds past arrival at the bar when deciding whether to
    // brake. At the braking point, time to the bar at current speed is v/6.
    float entry=len(c.p-c.start);
    float horizon=2+std::min(c.speed/6,entry/std::max(1.f,c.speed));
    V2 along=dir(c.yaw), facing=dir(player.yaw);
    if (!city.nodes[node].signal && city.nodes[node].roads.size()>2 &&
        dot(along,facing)<-.7f && dot(along,player.velocity.xy())<0 && turnDirection(city,c)<0) {
        // On an unprotected left, look until our rear clears the opposing lane.
        // Approximate the turn as a quarter circle at cruiseSpeed's bend limit.
        float speed=std::sqrt(std::max(1.f,2.5f*c.arcLength/(Pi*.5f)));
        float beyond=std::abs(cross(facing,(c.end-player.p).xy()));
        float distance=c.arcLength-beyond+halfLength(c)+spec(player.model).width*.5f+.3f;
        float approachTime=std::min(3.f,entry/std::max(speed,c.speed));
        // Allow half the time to accelerate to turn speed at 1.5 m/s².
        float launch=std::max(0.f,speed-c.speed)/3;
        horizon=std::max(horizon,approachTime+distance/speed+launch);
    }
    float reach=c.arcLength+6+horizon*len(player.velocity);
    if (len2(player.p-c.start)>reach*reach) return false;
    const Spec& s=spec(player.model);
    // A driver following in our lane will reach the same pavement later.
    // Braking in front of them would only close the gap.
    V2 offset=(player.p-c.p).xy();
    if (dot(along,offset)<-halfLength(c)-s.length*.5f && std::abs(cross(along,offset))<2.f &&
        dot(along,facing)>.98f && std::abs(player.yawRate)<.1f &&
        std::abs(cross(along,player.velocity.xy()))<1.5f) return false;
    V3 p=player.p;
    V2 velocity=player.velocity.xy();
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
    float theirs=toEntry(city,other)-halfLength(other);
    if (theirs>std::max(3.f,other.speed*3) || !permitted(city,other,node,theirs,time)) return true;
    // A longer-waiting driver can regain a clear exit after another car
    // has already passed its braking point.
    bool committed=gap<c.speed*c.speed/6;
    bool rivalCommitted=theirs<other.speed*other.speed/6;
    if (committed!=rivalCommitted) return committed;
    if (other.hold!=c.hold) return c.hold>other.hold;
    float eta=gap/std::max(1.f,c.speed), rivalEta=theirs/std::max(1.f,other.speed);
    if (committed && eta!=rivalEta) return eta<rivalEta;
    int rank=priority(city.roads[c.road]), rival=priority(city.roads[other.road]);
    if (rank!=rival) return rank>rival;
    bool left=turnDirection(city,c)<0, rivalLeft=turnDirection(city,other)<0;
    if (left!=rivalLeft) return rivalLeft;
    return eta!=rivalEta ? eta<rivalEta : c.id<other.id;
}

static bool sameApproach(const TrafficCar& c,const TrafficCar& other) {
    return c.road==other.road && c.forward==other.forward && c.lane==other.lane;
}

// Check physical obstructions and existing reservations independently of
// priority. Only drivers with a clear path and receiving gap can compete.
static bool movementClear(const City& city,const TrafficCar& c,int node,
                          const std::vector<TrafficCar>& cars,const Vehicle& player) {
    if (playerCrossing(city,node,c,player)) return false;
    for (const TrafficCar& other:cars) {
        if (&other==&c) continue;
        // Drivers leaving the same lane follow each other until they split.
        if (other.hold>=0 && sameApproach(c,other)) continue;
        if (len2(other.p-c.end)<7.f*7.f) {
            V2 along=unit((c.end-c.c2).xy());
            V2 delta=(other.p-c.end).xy();
            float speed=std::max(0.f,dot(other.velocity.xy(),along));
            // Predict the receiving gap while crossing. A leader changing
            // road IDs at the exit should not suddenly close the stop bar.
            float horizon=std::min(2.f,c.arcLength/std::max(1.f,c.speed));
            if (other.braking) horizon=std::min(horizon,speed/4);
            float advance=horizon*(speed-(other.braking ? 2*horizon : 0));
            if (dot(dir(other.yaw),along)>.6f && std::abs(cross(along,delta))<2.3f &&
                dot(along,delta)+advance<7) return false;
        }
        if (other.hold<0) {
            if (len2(other.p-c.start)<40*40)
                for (int i=0;i<=12;++i) if (len2(curve(c,i/12.f)-other.p)<16) return false;
            continue;
        }
        if (other.node==node && conflict(city,c,other)) return false;
    }
    return true;
}

static bool canEnter(const City& city,const TrafficCar& c,const std::vector<TrafficCar>& cars,
                     const Vehicle& player,float gap,double time) {
    int node=destination(city.roads[c.road],c.forward);
    if (!permitted(city,c,node,gap,time) || !movementClear(city,c,node,cars,player)) return false;
    for (const TrafficCar& other:cars) {
        if (other.node>=0 || other.next<0 || sameApproach(c,other) ||
            destination(city.roads[other.road],other.forward)!=node) continue;
        if (!hasPriority(city,c,other,node,gap,time) && conflict(city,c,other) &&
            movementClear(city,other,node,cars,player)) return false;
    }
    return true;
}

static float projectedExtent(V2 axis,V2 forward,float longitudinal,float lateral) {
    return std::abs(dot(axis,forward))*longitudinal+std::abs(cross(axis,forward))*lateral;
}

static bool overlapsLane(const TrafficCar& c,V2 along,float offset,V2 axis,float length,float width) {
    // Leave more space around a car angled across the lane.
    float clearance=.2f+.6f*std::abs(cross(along,axis));
    return std::abs(offset)<halfWidth(c)+projectedExtent(right(along),axis,length,width)+clearance;
}

static void drive(const City& city,TrafficCar& c,const std::vector<TrafficCar>& cars,
                  const Vehicle& player,const Hit& support,double time,float dt,Rng& rng) {
    const Road& r=city.roads[c.road];
    float entry=c.progress==0 ? toEntry(city,c) : 0;
    int period=entry<100 || len2(c.p-player.p)<120*120 ? 6 : 24;
    if (c.desired<=0 || (std::llround(time*120)+c.id)%period==0) c.desired=cruiseSpeed(city,c);
    float gap=1e6f, leaderSpeed=0, freeSpace=1e6f;
    auto follow=[&](float distance,float speed,bool physical=false) {
        if (!physical) freeSpace=std::min(freeSpace,distance);
        if (distance<gap) {gap=distance;leaderSpeed=std::max(speed,0.f);}
    };
    V2 f=dir(c.yaw);
    auto obstacle=[&](V3 position,float yaw,V3 velocity,float length,float width) {
        V3 d=position-c.p;
        if (std::abs(d.z)>1.6f || dot(d.xy(),f)<=0) return;
        V2 axis=dir(yaw);
        if (!overlapsLane(c,f,cross(f,d.xy()),axis,length,width)) return;
        float distance=dot(d.xy(),f)-halfLength(c)-projectedExtent(f,axis,length,width);
        // Once footprints overlap the sweep must see the full closing velocity.
        if (distance>0) follow(distance,dot(velocity.xy(),f),true);
    };
    const Spec& s=spec(player.model);
    obstacle(player.p,player.yaw,player.velocity,s.length*.5f,s.width*.5f);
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
        float lateral=support.offset*sign-path.laneOffset(lane);
        if (overlapsLane(c,along,lateral,axis,s.length*.5f,s.width*.5f)) {
            float distance=(support.s-c.s)*sign;
            if (outgoing) distance=entry+c.arcLength*(1-c.progress)+
                (support.s-stationFrom(path,node,setback(city,node,path)))*sign;
            distance-=halfLength(c)+projectedExtent(along,axis,s.length*.5f,s.width*.5f);
            if (distance>0) follow(distance,dot(player.velocity.xy(),along),true);
        }
    }
    for (const TrafficCar& other:cars) {
        if (&other==&c) continue;
        if (other.hold<0) {
            obstacle(other.p,other.yaw,other.velocity,halfLength(other),halfWidth(other));
            continue;
        }
        float space=halfLength(c)+halfLength(other);
        if (sameApproach(c,other)) {
            float distance=(other.s-c.s)*signOfTravel(c)+other.progress*other.arcLength-c.progress*c.arcLength;
            if (distance>0 && (c.next==other.next || other.progress==0 ||
                overlapsLane(c,f,cross(f,(other.p-c.p).xy()),dir(other.yaw),halfLength(other),halfWidth(other))))
                follow(distance-space,other.speed);
        }
        if (c.next==other.road && other.forward==(city.roads[other.road].a==destination(r,c.forward))
            && other.lane==exitLane(city,c)) {
            const Road& out=city.roads[c.next];
            float fromExit=(other.forward ? other.s : out.length()-other.s)-setback(city,destination(r,c.forward),out);
            follow(entry+c.arcLength*(1-c.progress)+fromExit-space,other.speed);
        }
    }
    float barGap=entry-halfLength(c);
    if (c.node<0 && barGap<.25f*c.speed*c.speed+3*c.speed+12) {
        int node=destination(r,c.forward);
        if (stopRequired(city,node) && barGap<2.6f && (c.speed<.24f || c.hold>0)) c.hold+=dt;
        if (!canEnter(city,c,cars,player,barGap,time)) follow(barGap,0);
    }
    if (entry<std::max(25.f,c.speed*3)) c.indicator=float(turnDirection(city,c));
    float v=c.speed, ratio=v/c.desired;
    float desiredGap=2+std::max(0.f,1.5f*v+v*(v-leaderSpeed)/std::sqrt(12.f));
    float pressure=desiredGap/std::max(.1f,gap);
    float accel=clamp(1.5f*(1-ratio*ratio*ratio*ratio-pressure*pressure),-4,1.5f);
    float next=std::max(0.f,v+accel*dt);
    float travel=.5f*(v+next)*dt;
    if (travel>freeSpace) {travel=std::max(0.f,freeSpace);next=0;}
    c.speed=next;
    c.braking=accel<-.35f || next<.25f;
    float previous=c.yaw, pitch=c.pitch;
    advance(city,c,travel,rng);
    float steer=std::atan(2.65f*wrapAngle(c.yaw-previous)/std::max(.01f,travel));
    c.steer=damp(c.steer,clamp(steer,-.62f,.62f),9,dt);
    c.pitch=damp(pitch,c.pitch+accel*.004f,9,dt);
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

static constexpr float spawnRadius=450.f;

static bool receding(V3 delta,V3 relative,V2 forward) {
    if (len2(delta)<285*285 || dot(delta,relative)<=0) return false;
    float along=dot(forward,delta.xy());
    return std::abs(along)<.5f*len(delta) || along<-spawnRadius;
}

static bool spawnCar(Traffic& traffic,const City& city,const Vehicle& player,
                     TrafficCar& c,bool initial,Rng& rng) {
    lanePose(city.roads[c.road],c);
    V3 d=c.p-player.p;
    float radius=len(d);
    float longitudinal=dot(dir(player.yaw),d.xy());
    if (initial) {
        if (radius<20 || (radius<100 && longitudinal<.8f*radius)) return false;
    } else if (radius<180 || radius>spawnRadius || (radius<405 && std::abs(longitudinal)>.5f*radius)) return false;
    static constexpr std::uint32_t paints[]{
        0xdeddd6,0x2b3741,0x953735,0x949994,0x223c57,0x274846,0xb4aca2,0x494749,0xebe8de
    };
    c.id=traffic.nextId;
    static constexpr int styles[]{0,0,0,1,2,3,3,3};
    c.style=styles[rng.index(8)];
    c.color=c.style==2 ? 0xf5b32e : paints[rng.index(int(std::size(paints)))];
    planMovement(city,c,rng);
    if (c.next<0) return false;
    c.desired=cruiseSpeed(city,c);
    c.speed=std::min(c.desired,std::sqrt(4*std::max(0.f,toEntry(city,c)-halfLength(c)-2)));
    for (const TrafficCar& other:traffic.cars) {
        if (len2(other.p-c.p)<9*9) return false;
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
    V3 relative=c.velocity-player.velocity;
    // Don't recruit a side-street car that the next refresh would retire.
    if (!initial && receding(d+relative*.5f,relative,dir(player.yaw))) return false;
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
    traffic.cars.push_back(c);
    ++traffic.nextId;
    return true;
}

static int refreshApproaches(Traffic& traffic,const Vehicle& player) {
    V2 forward=dir(player.yaw);
    // Free slots from receding side streets and distant trailing traffic.
    // Keep the road ahead, approaching traffic and active movements resident.
    std::erase_if(traffic.cars,[&](const TrafficCar& car) {
        return car.node<0 && car.hold>=0 && receding(car.p-player.p,car.velocity-player.velocity,forward);
    });
    int incoming=0;
    for (const TrafficCar& car:traffic.cars) {
        V2 delta=(car.p-player.p).xy();
        float distance=dot(forward,delta);
        if (distance>0 && std::abs(cross(forward,delta))<16+.12f*distance &&
            dot(forward,dir(car.yaw))<-.65f) ++incoming;
    }
    return incoming;
}

static void populate(Traffic& traffic,const City& city,const Vehicle& player,const Hit& support,
                     int limit,bool initial,Rng& rng) {
    if (!support.valid() || support.distance>support.halfWidth+12) return;
    const Hit root=streetOrigin(city,support);
    const Road& road=city.roads[root.road];
    int target=road.kind==Street::Ridge ? 12 : road.kind==Street::Express ? 18 : 24;
    target=std::min(target,limit);
    int incoming=refreshApproaches(traffic,player);
    if (int(traffic.cars.size())>=target) return;
    auto recruit=[&](float distance,bool through,bool approaching) {
        TrafficCar c;
        return int(traffic.cars.size())<target &&
               candidate(city,root,player,c,distance,through,approaching,rng) &&
               spawnCar(traffic,city,player,c,initial,rng);
    };
    if (initial) {
        // Establish a passing car, a receding set of tail lamps and a second
        // approach before the first frame. Leave the fast lane open.
        recruit(rng.range(28,44),true,true);
        float lead=road.lanes>1 ? 48.f : 68.f;
        recruit(rng.range(lead,lead+20),true,false);
        recruit(rng.range(85,104),true,true);
        recruit(rng.range(176,236),true,true);
        if (road.lanes>1) recruit(rng.range(150,195),true,false);
        recruit(rng.range(275,345),true,true);
    }
    int attempts=initial ? 5*target : 12;
    for (int i=0;i<attempts && int(traffic.cars.size())<target;++i) {
        bool through=!initial && i<6 && incoming<3;
        float distance=rng.range(through ? 415.f : 230.f,spawnRadius);
        if (recruit(distance,through,through || rng.value()<.5f) && !initial) return;
    }
    if (initial) {
        // Keep the seeded starting lineup stable, then prune before first draw.
        refreshApproaches(traffic,player);
        return;
    }
    // A bend can keep the first 450 m of road too close to the player.
    // Search farther along incoming branches without expanding the spawn radius.
    for (int i=0;i<4;++i)
        if (recruit(rng.range(spawnRadius,1.5f*spawnRadius),false,true)) return;
}

// A negative hold releases the lane controller. Preserve world momentum and
// steering slip while the car skids, with the same wall sweeps as the player.
static void skid(const City& city,TrafficCar& c,float dt,Rng& rng) {
    V3 previous=c.p;
    if (c.speed>.01f) {
        Vehicle body;
        body.road=c.road;
        body.p=c.p+c.velocity*dt;
        body.velocity=c.velocity;
        body.yawRate=clamp(c.speed*std::tan(c.steer)/2.65f,-4,4);
        body.yaw=c.yaw+body.yawRate*dt;
        body.parking=false;
        constrainVehicle(body,city,previous,dt);
        c.p=body.p;
        c.yaw=body.yaw;
        c.steer=damp(c.steer,0,3,dt);
        c.velocity=body.velocity;
        float speed=len(c.velocity.xy());
        c.velocity*=std::max(0.f,1-6.5f*dt/std::max(.01f,speed));
        c.speed=len(c.velocity.xy());
    }
    Hit hit=city.sample(c.p,c.road);
    if (!hit.valid() || std::abs(hit.groundZ-c.p.z)>1.5f) return;
    c.p.z=hit.groundZ;
    c.road=hit.road;
    const Road& r=city.roads[c.road];
    c.s=hit.s;
    c.forward=dot(dir(c.yaw),hit.tangent.xy())>=0;
    if (c.speed>.1f || (!c.forward && r.oneWay) || c.road==city.garage.road) return;
    c.velocity={};
    c.speed=0;
    float offset=hit.offset*signOfTravel(c);
    c.lane=0;
    for (int i=1;i<r.lanes;++i)
        if (std::abs(offset-r.laneOffset(i))<std::abs(offset-r.laneOffset(c.lane))) c.lane=i;
    V3 center=r.surface(c.s,signOfTravel(c)*r.laneOffset(c.lane));
    float yawError=wrapAngle(heading(hit.tangent.xy()*signOfTravel(c))-c.yaw);
    if (len2(center-c.p)>.3f*.3f || std::abs(yawError)>radians(8) || toEntry(city,c)<0) return;
    c.p=lerp(c.p,center,1-std::exp(-5*dt));
    c.yaw+=yawError*(1-std::exp(-5*dt));
    c.hold+=dt;
    if (c.hold>=0) {
        c.hold=c.desired=c.steer=0;
        planMovement(city,c,rng);
    }
}

static void releaseLane(TrafficCar& c,float yawRate) {
    c.speed=len(c.velocity.xy());
    c.steer=clamp(std::atan(2.65f*yawRate/std::max(3.f,c.speed)),-.65f,.65f);
    c.hold=-1;
    c.braking=true;
    c.node=c.next=-1;
    c.progress=c.arcLength=c.indicator=0;
}

// Both bodies have already advanced. Sweep their relative translation and
// apply the change of velocity only over the time remaining after first touch.
static void collide(Vehicle& player,TrafficCar* a,TrafficCar& b,V3 startA,V3 startB,float dt) {
    V3& p=a ? a->p : player.p;
    V3& velocity=a ? a->velocity : player.velocity;
    V3 d=startB-startA, move=b.p-p-d;
    float range=6+len(move);
    if (len2(d)>range*range) return;
    const Spec& s=spec(player.model);
    V2 f=dir(a ? a->yaw : player.yaw), g=dir(b.yaw);
    float length=a ? halfLength(*a) : .5f*s.length;
    float width=a ? halfWidth(*a) : .5f*s.width;
    float enter=0,leave=1,depth=1e6f;
    V2 normal{},separate{};
    for (V2 axis:{f,right(f),g,right(g)}) {
        float extent=projectedExtent(axis,f,length,width)+projectedExtent(axis,g,halfLength(b),halfWidth(b));
        float offset=dot(d.xy(),axis), rate=dot(move.xy(),axis);
        float overlap=extent-std::abs(offset);
        if (overlap<depth) {depth=overlap;separate=offset<0 ? -axis : axis;}
        if (std::abs(rate)<1e-7f) {
            if (overlap<=0) return;
            continue;
        }
        float near=(-std::copysign(extent,rate)-offset)/rate;
        float far=(std::copysign(extent,rate)-offset)/rate;
        if (near>enter) {enter=near;normal=rate>0 ? -axis : axis;}
        leave=std::min(leave,far);
        if (enter>leave) return;
    }
    if (depth>=0) normal=separate;
    V3 delta=d+move*enter;
    if (delta.z>=(a ? 1.5f : s.height) || delta.z<=-1.5f) return;
    V2 tangent=right(normal);
    float ra=projectedExtent(tangent,f,length,width), rb=projectedExtent(tangent,g,halfLength(b),halfWidth(b));
    float lateral=dot(delta.xy(),tangent);
    float contact=.5f*(std::max(-ra,lateral-rb)+std::min(ra,lateral+rb));
    float armA=-contact, armB=lateral-contact;
    float invA=1/(a ? mass(*a) : s.mass), invB=1/mass(b);
    float inertiaA=3*invA/(length*length+width*width);
    float inertiaB=3*invB/(halfLength(b)*halfLength(b)+halfWidth(b)*halfWidth(b));
    float spinA=a ? a->speed*std::tan(a->steer)/2.65f : player.yawRate;
    float spinB=b.speed*std::tan(b.steer)/2.65f;
    V2 relative=velocity.xy()-b.velocity.xy();
    float closing=dot(relative,normal)+spinA*armA-spinB*armB;
    if (closing<=0 && depth<=.001f) return;
    float impulse=1.12f*std::max(0.f,closing)/(invA+invB+armA*armA*inertiaA+armB*armB*inertiaB);
    float friction=clamp(dot(relative,tangent)/(invA+invB),-.28f*impulse,.28f*impulse);
    V3 change{normal*impulse+tangent*friction,0};
    V3 correction=change*(dt*(1-enter))+V3{normal,0}*(clamp(depth,0,.08f)/(invA+invB));
    p-=correction*invA;
    b.p+=correction*invB;
    velocity-=change*invA;
    b.velocity+=change*invB;
    releaseLane(b,spinB+armB*impulse*inertiaB);
    if (a) releaseLane(*a,spinA-armA*impulse*inertiaA);
    else {
        player.yawRate=clamp(spinA-armA*impulse*inertiaA,-5,5);
        player.impact=std::max(player.impact,smooth(.5f,6.f,closing));
        if (closing>1) player.parking=false;
    }
}

void Traffic::clearAt(V3 p,float radius) {
    std::erase_if(cars,[&](const TrafficCar& c){return len2(c.p-p)<=radius*radius;});
}

void Traffic::tick(const City& city,Vehicle& player,double time,float dt,int limit) {
    if (dt<=0) return;
    constexpr int capacity=32;
    if (limit<=0 || city.roads.empty()) {cars.clear();return;}
    limit=std::min(limit,capacity);
    if (cars.capacity()<capacity) cars.reserve(capacity);
    std::erase_if(cars,[&](const TrafficCar& c){
        return c.road<0 || c.road>=int(city.roads.size()) || len2(c.p-player.p)>550*550;
    });
    Rng rng{seed};
    const Hit support=city.sample(player.p,player.road);
    decisionClock-=dt;
    if (decisionClock<=0) {
        populate(*this,city,player,support,limit,time<=FixedDt && nextId==1 && cars.empty(),rng);
        decisionClock=.5f;
    }
    std::array<V3,capacity> previous;
    int count=std::min(capacity,int(cars.size()));
    for (int i=0;i<count;++i) {
        TrafficCar& c=cars[i];
        previous[i]=c.p;
        if (c.hold<0) skid(city,c,dt,rng);
        else {
            if (c.arcLength<=0) planMovement(city,c,rng);
            drive(city,c,cars,player,support,time,dt,rng);
        }
    }
    V3 playerStart=player.p-player.velocity*dt;
    for (int i=0;i<count;++i) {
        collide(player,nullptr,cars[i],playerStart,previous[i],dt);
        for (int j=0;j<i;++j)
            collide(player,&cars[j],cars[i],previous[j],previous[i],dt);
    }
    // A side impact can move a stopped car without turning its wheels.
    for (int i=0;i<count;++i) {
        TrafficCar& c=cars[i];
        c.travelMeters+=dot(c.p-previous[i],pose({},c.yaw,c.pitch).x);
    }
    seed=rng.seed;
}

} // namespace night

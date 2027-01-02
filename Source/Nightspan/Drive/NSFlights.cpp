#include "NSAircraft.h"

namespace night {
namespace {
using skyport::Craft;
using Flight=Airfield::Flight;
using Stage=Airfield::Stage;

struct Performance {
    float thrust,rotate,approach,climb; // m/s2, m/s, m/s and the climb slope.
    float alpha; // Nose above the flight path at approach speed.
};
constexpr std::array<Performance,4> Performances{{
    {2.3f,78,72,.125f,radians(6)},{3.3f,92,84,.17f,radians(8)},{2.9f,46,50,.14f,radians(3)},{2.0f,72,68,.10f,radians(5)}
}};
constexpr float LineX=-1590,TouchX=-1290,Cruise=104,Ceiling=460;
constexpr float Glide=.0524f; // Three degrees.
const float Centre=skyport::Runways[2].a.y;

// One flight's whole journey as a dense line. Stations grow in the direction of travel, push back included.
struct Circuit {
    struct Node {V2 p,nose; float s,curve,pace,z;}; // Push back moves tail first, so its nose looks back.
    std::vector<Node> nodes;
    float push=0,hold=0,line=0,lift=0,touch=0,gate=0,end=0; // Arrivals wait at the gate until their stand can be reached.

    std::size_t before(float s) const {
        const auto it=std::upper_bound(nodes.begin(),nodes.end(),s,[](float v,const Node& n){return v<n.s;});
        return std::size_t(clamp(float(it-nodes.begin())-1,0,float(nodes.size()-2)));
    }
    Node at(float s) const {
        const std::size_t i=before(s);
        const Node &a=nodes[i],&b=nodes[i+1];
        const float t=sat((s-a.s)/(b.s-a.s));
        return {lerp(a.p,b.p,t),unit(lerp(a.nose,b.nose,t),a.nose),s,lerp(a.curve,b.curve,t),lerp(a.pace,b.pace,t),lerp(a.z,b.z,t)};
    }
    // Lay straight runs joined by arcs. Each corner carries its radius.
    void route(std::initializer_list<V3> corners,float step) {
        std::vector<V3> c(corners);
        V2 from=c.front().xy();
        const auto emit=[&](V2 p,V2 along,float curve) {
            const float s=nodes.empty() ? 0.f : nodes.back().s+len(p-nodes.back().p);
            if (nodes.empty() || s>nodes.back().s+.01f) nodes.push_back({p,along,s,curve,0,0});
        };
        const auto straight=[&](V2 to) {
            const V2 d=unit(to-from);
            const float run=len(to-from);
            const int n=std::max(1,int(std::ceil(run/step)));
            for (int i=0;i<=n;++i) emit(from+d*(run*i/n),d,0);
            from=to;
        };
        for (std::size_t i=1;i+1<c.size();++i) {
            const V2 in=unit(c[i].xy()-c[i-1].xy()),out=unit(c[i+1].xy()-c[i].xy());
            const float turn=std::atan2(cross(in,out),dot(in,out)),r=c[i].z;
            const float cut=r*std::tan(.5f*std::abs(turn));
            straight(c[i].xy()-in*cut);
            const V2 centre=from+right(in)*std::copysign(r,turn);
            const int n=std::max(2,int(std::ceil(r*std::abs(turn)/std::min(step,.12f*r))));
            const V2 arm=from-centre;
            for (int k=1;k<=n;++k) {
                const float a=turn*k/n;
                emit(centre+rotate(arm,a),rotate(in,a),turn/std::abs(turn)/r);
            }
            from=c[i].xy()+out*cut;
        }
        straight(c.back().xy());
    }
    float station(float x,float from) const { // Along the runway, eastbound.
        for (std::size_t i=before(from);i+1<nodes.size();++i)
            if (nodes[i+1].p.x>=x && nodes[i].p.x<=x && std::abs(nodes[i].p.y-Centre)<.1f)
                return nodes[i].s+x-nodes[i].p.x;
        return from;
    }
};

Circuit plan(const skyport::Stand& stand) {
    const auto& body=skyport::airframe(stand.craft);
    const Performance& perf=Performances[std::size_t(stand.craft)];
    const float x=stand.nose.x,home=stand.nose.y+body.nose,lane=skyport::ApronLane,taxi=skyport::Taxiway;
    const float exit=&stand==&skyport::Bays[1] ? skyport::RunwayLinks[4] : std::max(x+200.f,640.f); // Exit west of bay 2 to keep Hangar 3 clear.
    Circuit c;
    c.route({{x,home,0},{x,lane,38},{x+76,lane,0}},2);
    c.push=c.nodes.back().s;
    for (auto& n : c.nodes) n.nose=-n.nose;
    c.route({{x+76,lane,0},{-560,lane,70},{-650,taxi,70},{-1650,taxi,45},{-1650,Centre,45},{LineX,Centre,0}},3);
    c.line=c.nodes.back().s;
    // The legs over the city run between its towers, so the turns at both ends take up the distance to the runway.
    constexpr float inland=1560,basin=900;
    const float east=.5f*(Centre-inland),west=.5f*(Centre-basin);
    c.route({{LineX,Centre,0},{4550,Centre,east},{4550,inland,east},{900,inland,5000},{-1700,basin,5000},{-8200,basin,west},
             {-8200,Centre,west},{TouchX,Centre,0}},14);
    c.touch=c.nodes.back().s;
    c.route({{TouchX,Centre,0},{exit,Centre,45},{exit,taxi,45},{x,taxi,38},{x,home,0}},3);
    c.end=c.nodes.back().s;
    c.lift=c.line+1.07f*perf.rotate*perf.rotate/(2*perf.thrust);
    for (std::size_t i=1;i<c.nodes.size();++i) // Hold short on the taxiway, before the turn to the runway.
        if (c.nodes[i].s<c.line && c.nodes[i].p.x<=-1575 && c.nodes[i-1].p.x>-1575) c.hold=c.nodes[i].s;

    c.gate=c.end-(taxi-home)-.57f*38-30;

    const float brake=(perf.approach*perf.approach-60)/(2*(exit-TouchX-140));
    for (auto& n : c.nodes) {
        const float up=n.s-c.lift,down=c.touch-n.s;
        if (up>0 && down>0) {
            // Climb and glide slopes blend out of the runway and into one another.
            const float a=perf.climb*(std::sqrt(up*up+350*350.f)-350),b=Glide*(std::sqrt(down*down+160*160.f)-160);
            const float high=Ceiling*std::tanh(a/Ceiling),m=std::min(high,b);
            n.z=std::max(0.f,m-26*std::log(std::exp((m-high)/26)+std::exp((m-b)/26))*sat(m/60));
            n.pace=lerp(perf.approach,Cruise,smooth(900,6500,down));
        } else if (n.s>c.line && down>0) n.pace=Cruise;
        else if (n.s<=c.push) n.pace=2.4f;
        else n.pace=down<=0 && std::abs(n.p.y-Centre)<.1f ? perf.approach
                  : n.curve ? std::sqrt(1.2f/std::abs(n.curve)) : 15.f;
    }
    // Slow down ahead of every bend.
    for (std::size_t i=c.nodes.size()-1;i-->0;) {
        auto& n=c.nodes[i];
        const auto& next=c.nodes[i+1];
        const float b=n.s>c.touch && std::abs(n.p.y-Centre)<.1f ? brake : n.z>1 ? .7f : .8f;
        if (n.s<c.line || n.s>c.touch-9000) n.pace=std::min(n.pace,std::sqrt(next.pace*next.pace+2*b*(next.s-n.s)));
    }
    // Ease the bank in and out over a few seconds.
    std::vector<float> bank(c.nodes.size());
    for (std::size_t i=0;i<c.nodes.size();++i) {
        const float s=c.nodes[i].s;
        if (s<c.line || s>c.touch) {bank[i]=c.nodes[i].curve; continue;}
        for (int k=-6;k<=6;++k) bank[i]+=c.nodes[c.before(clamp(s+k*45.f,c.line,c.touch))].curve/13;
    }
    for (std::size_t i=0;i<c.nodes.size();++i) c.nodes[i].curve=bank[i];
    return c;
}

std::vector<const skyport::Stand*> homes() {
    std::vector<const skyport::Stand*> out;
    for (const auto& stand : skyport::Stands) if (stand.flies) out.push_back(&stand);
    for (const auto& stand : skyport::Bays) if (stand.flies) out.push_back(&stand);
    return out;
}

const std::vector<Circuit>& circuits() {
    static const std::vector<Circuit> all=[] {
        std::vector<Circuit> v;
        for (const auto* stand : homes()) v.push_back(plan(*stand));
        return v;
    }();
    return all;
}

float reach(const Flight& f) {
    const auto& body=skyport::airframe(f.craft);
    return std::max(body.halfSpan,.5f*(body.nose+body.tail));
}
V2 middle(const Flight& f,V2 p,V2 nose) {
    const auto& body=skyport::airframe(f.craft);
    return p+nose*(.5f*(body.nose-body.tail));
}
bool onRunway(V3 p,float margin) {
    return std::abs(p.y-Centre)<.5f*skyport::Runway::width+margin && std::abs(p.x)<1700+margin && p.z<Shelf+40;
}

// How soon a guest may want the runway: near it at a landing height, or on the way down to it.
struct Claim {bool near=false,final=false;};
Claim claim(const Airfield::Flight* guest) {
    if (!guest) return {};
    const V2 to=V2{clamp(guest->p.x,-1700,1700),Centre}-guest->p.xy(),v=guest->velocity.xy();
    const float away=len(to),speed=len(v),height=guest->p.z-Shelf;
    const bool closing=dot(to,v)>.5f*away*speed;
    return {(away<4000 && height<500) || (closing && away<60*speed && height<150+.25f*away),
            away<300 ? height<120 : closing && away<40*speed && height<80+.2f*away && std::abs(v.y)<.6f*speed};
}

// Room for a guest that a flight in the air would meet within 25 seconds: the height that clears it, and the side to
// step to over the runway. One that comes up towards the flight, or is too close to climb over, is left to pass above.
struct Evasion {float height=0,side=0;};
Evasion evade(const Flight& f,const Flight* guest) {
    if (!guest || !f.airborne()) return {};
    const V3 to=guest->p-f.p,v=guest->velocity-f.velocity;
    const float t=clamp(-dot(to,v)/std::max(1.f,dot(v,v)),0,25);
    const V3 miss=to+v*t;
    if (len(miss.xy())>reach(f)+reach(*guest)+70 || std::min(to.z,miss.z)>60 || std::max(to.z,miss.z)<-60) return {};
    Evasion out;
    if (std::abs(f.p.y-f.aside-Centre)<.1f) {
        const float beside=dot(miss.xy(),right(dir(f.yaw)));
        out.side=std::abs(f.aside)>5 ? std::copysign(1.f,f.aside) : beside>0 ? -1.f : 1.f;
    }
    const bool rising=dot(guest->velocity.xy(),f.velocity.xy())<0 && guest->velocity.z>3;
    if (!rising && (to.z<=0 || to.z+75<7*t)) out.height=guest->p.z-Shelf+75;
    return out;
}

// Pushing back or crossing the apron to a stand, which nobody may cut into.
bool sweeping(const Flight& f,const Circuit& c) {
    return f.stage==Stage::Push || (f.stage==Stage::Away && f.s>c.gate-25 && (f.s>c.gate+2 || f.limit>c.gate+2));
}

// Distance the flight can roll before it would meet a car or another aircraft. Starting a sweep asks for a wider berth.
float clearRun(const std::vector<Flight>& flights,std::size_t self,std::span<const V3> cars,float look,bool start=false) {
    const Flight& f=flights[self];
    const Circuit& c=circuits()[self];
    const auto& body=skyport::airframe(f.craft);
    const float step=f.speed>25 ? 30.f : 8.f;
    const auto meets=[&](const Flight& g,const Circuit& path,float ahead,const Flight& other,const Circuit& its) {
        const float gap=reach(g)+reach(other)+(start && (other.stage!=Stage::Away || sweeping(other,its)) ? 45.f : 3.f);
        std::array<V2,5> there;
        there.fill(middle(other,other.p.xy(),dir(other.yaw)));
        if (sweeping(other,its)) for (std::size_t k=1;k<there.size();++k) {
            const auto n=its.at(lerp(other.s,other.stage==Stage::Push ? its.push : its.end,.25f*float(k)));
            there[k]=middle(other,n.p,n.nose);
        }
        for (float d=0;d<=ahead;d+=8) {
            const auto n=path.at(std::min(g.s+d,path.end));
            const V2 way=g.s+d<path.push ? -n.nose : n.nose;
            // Closing in only. One that is already beside or behind can be left there.
            for (V2 q : there) if (len2(middle(g,n.p,n.nose)-q)<gap*gap && dot(q-middle(g,g.p.xy(),dir(g.yaw)),way)>-.3f*gap) return d;
        }
        return -1.f;
    };
    float free=look;
    for (std::size_t i=0;i<flights.size();++i) {
        const Flight& g=flights[i];
        if (i==self || g.airborne() || g.stage==Stage::Parked) continue;
        if (len2(g.p-f.p)>(look+260)*(look+260)) continue;
        const float d=meets(f,c,look,g,circuits()[i]);
        if (d<0) continue;
        // When each stands in the other's way, a sweep goes first, then arrivals, then the lower number.
        const auto rank=[&](const Flight& q,std::size_t k) {
            return (sweeping(q,circuits()[k]) ? 0 : q.stage==Stage::Away ? 10 : 20)+int(k);
        };
        if (!start && rank(f,self)<rank(g,i) && meets(g,circuits()[i],90,f,c)>=0) continue;
        free=std::min(free,std::max(0.f,d-6));
    }
    for (V3 car : cars) {
        if (car.z>Shelf+body.height || len2(car.xy()-f.p.xy())>(look+90)*(look+90)) continue;
        for (float d=0;d<free;d+=step) {
            const auto n=c.at(std::min(f.s+d,c.end));
            const V2 to=car.xy()-n.p;
            const float x=dot(to,n.nose),y=cross(n.nose,to);
            if (std::abs(y)<body.halfSpan+4 && x<body.nose+9 && x>-body.tail-6) free=std::max(0.f,d-step-4);
        }
    }
    return free;
}
} // namespace

Airfield::Airfield(bool busy) {
    for (const auto& stand:skyport::Stands) if (!stand.flies) parked.push_back(atStand(stand));
    for (const auto& stand:skyport::Bays) if (!stand.flies) parked.push_back(atStand(stand));
    if (busy) {
        // Run the field in, so that a new drive finds it busy.
        static const std::vector<Flight> settled=[] {
            Airfield a(false);
            for (int i=0;i<900*20;++i) a.tick({},.05f);
            return a.flights;
        }();
        flights=settled;
        return;
    }
    for (const auto* stand : homes()) {
        Flight f=atStand(*stand);
        f.wait=62.f*float(flights.size());
        flights.push_back(f);
    }
}

void Airfield::tick(std::span<const V3> cars,float dt,const Flight* guest,const City* city) {
    constexpr float ClearAfter=14;
    for (Flight& f:parked) if (f.damage>=1 && (f.wreck+=dt)>ClearAfter) f.wreck=f.damage=0;
    time+=dt;
    clock+=dt;
    const bool decide=clock>=.1f;
    if (decide) clock=0;
    const Claim claimed=claim(guest);
    const auto carOnRunway=[&]{return std::any_of(cars.begin(),cars.end(),[](V3 p){return onRunway(p,8);});};
    for (std::size_t i=0;i<flights.size();++i) {
        Flight& f=flights[i];
        const Circuit& c=circuits()[i];
        if (f.damage>=1) {
            f.power=approach(f.power,0,dt*2);
            if (f.wreck>0) {
                if ((f.wreck+=dt)>ClearAfter) {
                    f=atStand(*homes()[i]);
                    f.wait=35;
                }
                continue;
            }
            // Keep the same station on every Mac, but let the unpowered aircraft sink away from its approach.
            if (f.airborne() || f.climbing) {
                if (!f.climbing) f.climb=f.velocity.z;
                f.climbing=true;
                f.climb=std::max(-112.f,f.climb-9.81f*dt);
                f.speed=std::max(0.f,f.speed-2.2f*dt);
                f.s=std::min(c.end,f.s+f.speed*dt);
                const auto n=c.at(f.s);
                const V2 at=n.p+right(n.nose)*f.aside;
                const float z=f.p.z+f.climb*dt;
                const float ground=city ? flightSurface(*city,at) : Shelf;
                f.velocity={n.nose*f.speed,f.climb};
                f.p={at,std::max(z,ground)};
                f.yaw=heading(n.nose);
                f.roll=approach(f.roll,i%2 ? .78f : -.78f,.32f*dt);
                f.pitch=approach(f.pitch,std::atan2(f.climb,std::max(20.f,f.speed)),.5f*dt);
                if (z>ground) continue;
            }
            f.climbing=false;
            f.wreck=dt;
            f.velocity={};
            f.speed=f.climb=0;
            f.roll=f.pitch=0;
            continue;
        }
        const Performance& perf=Performances[std::size_t(f.craft)];
        f.wait=std::max(0.f,f.wait-dt);
        const auto [over,side]=evade(f,guest);

        if (decide) {
            const float stop=f.speed*f.speed/8;
            const bool crossing=f.stage==Stage::Away && sweeping(f,c);
            const bool stopping=f.limit<=f.s;
            f.limit=f.airborne() || f.stage==Stage::Parked ? 1e9f
                  : f.s+clearRun(flights,i,cars,f.stage==Stage::Push ? c.push-f.s+60 : std::max(70.f,stop+f.speed+50));
            if (f.stage==Stage::Away && f.s>c.gate-60 && !crossing &&
                (f.s<c.gate-25 || clearRun(flights,i,cars,c.end-f.s+20,true)<c.end-f.s+10)) f.limit=std::min(f.limit,c.gate);
            // Braking can carry the nose over the edge. Keep yielding while clear of the
            // guest's path, but let a departure already on the centre line get away.
            if (f.stage==Stage::LineUp && claimed.near) {
                const bool outside=f.p.y+skyport::airframe(f.craft).nose<Centre-.5f*skyport::Runway::width;
                const float gap=Centre-middle(f,f.p.xy(),dir(f.yaw)).y;
                if (outside || (stopping && gap>reach(f)+reach(*guest)+3)) f.limit=f.s;
                else f.wait=0;
            }
            const bool landing=f.stage==Stage::Away && f.s>c.lift;
            const float down=c.touch-f.s;
            if ((over>0 || side!=0) && !f.climbing) {f.climbing=true; f.climb=f.velocity.z; f.arounds+=down>0 && down<9000;}
            if (landing && !f.climbing && down>0 && f.p.z>Shelf+9 && down<1500) {
                const bool taken=std::any_of(flights.begin(),flights.end(),[&](const Flight& g) {
                    // One about to turn off at the far end will be gone in time.
                    return &g!=&f && !g.airborne() && onRunway(g.p,0) && !(g.p.x>300 && g.s>circuits()[std::size_t(&g-flights.data())].touch);
                });
                if (carOnRunway() || claimed.final || (taken && down<700)) {f.climbing=true; f.climb=f.velocity.z; ++f.arounds;}
            }
            const bool rolling=f.stage==Stage::Away && !f.airborne() && std::abs(f.p.y-Centre)<.1f;
            if (rolling && f.limit<f.s+stop+20 && f.speed>.72f*perf.rotate && f.p.x<700) {
                f.climbing=true; f.climb=0; ++f.arounds; // Too fast to stop: lift off over it.
            } else if (rolling && f.s<c.lift && f.speed>4 && f.p.x>TouchX+30 && f.limit<f.s+stop+80) {
                f.s=c.touch+f.p.x-TouchX; // Give up the take off and leave the runway like an arrival.
                f.limit=0;
            }
        }

        switch (f.stage) {
            case Stage::Parked:
                if (f.wait>0) break;
                f.s=0; f.speed=0;
                if (decide && clearRun(flights,i,cars,c.push+60,true)>c.push+50) f.stage=Stage::Push;
                break;
            case Stage::Push:
                if (f.s<c.push-.05f) break;
                f.stage=Stage::Taxi; f.speed=0; f.wait=7;
                break;
            case Stage::Taxi:
                if (f.s>=c.hold-.5f) f.stage=Stage::Hold;
                break;
            case Stage::Hold: {
                bool clear=!carOnRunway() && !claimed.near;
                for (std::size_t j=0;j<flights.size();++j) {
                    const Flight& g=flights[j];
                    const Circuit& o=circuits()[j];
                    if (j==i) continue;
                    if (g.stage==Stage::LineUp) clear=false;
                    if (g.stage!=Stage::Away) continue;
                    if (g.climbing && g.p.x>-7000 && std::abs(g.p.y-Centre)<1500) clear=false;
                    if (g.s<o.lift+1100 || (g.s<o.touch && o.touch-g.s<8500)) clear=false;
                    if (!g.airborne() && onRunway(g.p,10)) clear=false;
                }
                if (clear && f.speed<.3f) {f.stage=Stage::LineUp; f.wait=0;}
                break;
            }
            case Stage::LineUp:
                if (f.s<c.line-.3f) {f.wait=claimed.near ? 0.f : 4.f; break;}
                if (f.wait<=0 && !carOnRunway()) f.stage=Stage::Away;
                break;
            case Stage::Away:
                if (f.s>=c.end-.05f) {
                    f.stage=Stage::Parked; f.s=0; f.speed=0;
                    f.wait=55+7*float(i%4);
                }
                break;
        }

        const bool moves=f.stage!=Stage::Parked && !(f.stage==Stage::Taxi && f.wait>0);
        const float marker=f.stage==Stage::Push ? c.push : f.stage==Stage::Taxi || f.stage==Stage::Hold ? c.hold
                          : f.stage==Stage::LineUp ? c.line : c.end;
        const auto here=c.at(f.s);
        const float room=std::max(0.f,std::min(marker,f.limit)-f.s);
        const bool blocked=f.limit<marker;
        const float brake=blocked ? 4.f : .8f;
        float target=std::min(here.pace,std::sqrt(2*brake*room));
        if (f.climbing) target=Cruise;
        else if (f.airborne() && f.s>c.lift+4000 && f.s<c.touch-7000) // Hang back to leave the one ahead time to land.
            for (std::size_t j=0;j<flights.size();++j) {
                const float gap=c.touch-f.s-(circuits()[j].touch-flights[j].s);
                if (j!=i && flights[j].airborne() && gap>0 && gap<7500) target=std::min(target,76.f);
            }
        if (!moves) target=0;
        const bool roll=f.stage==Stage::Away && f.s<c.lift+2500;
        const float gain=roll || f.climbing ? perf.thrust*(f.speed<20 ? lerp(.35f,1.f,f.speed/20) : lerp(1.f,.55f,smooth(perf.rotate,Cruise,f.speed)))
                       : f.airborne() ? 1.2f : .6f;
        const float old=f.speed;
        f.speed=approach(f.speed,target,dt*(target>f.speed ? gain : blocked ? 4.8f : f.stage==Stage::Away ? 3.f : 1.4f));
        f.s=std::min(f.s+.5f*(old+f.speed)*dt,marker);

        auto n=c.at(f.s);
        const V2 before=f.p.xy();
        float z=Shelf+n.z;
        if (f.climbing) {
            // Over the field the climb picks up the departure at the same place on the runway.
            if (f.s>c.lift+4000 && f.p.x>LineX+20 && std::abs(f.p.y-f.aside-Centre)<.1f) {
                f.s=c.line+f.p.x-LineX;
                n=c.at(f.s);
            }
            const bool joined=f.s<c.touch-9000;
            const float profile=joined ? n.z : 0;
            const float slope=joined ? (c.at(f.s+20).z-n.z)/20*f.speed : 0;
            const float height=f.p.z-Shelf;
            float want=profile>85 ? slope+.22f*(profile-height) : clamp(.22f*(90-height),-2,9);
            if (over>0) want=std::max(want,std::min(9.f,.4f*(over-height)));
            else if (side!=0) want=std::min(want,0.f);
            f.climb=approach(f.climb,want,2.6f*dt);
            z=std::max(Shelf,f.p.z+f.climb*dt);
            if (over==0 && side==0 && profile>85 && std::abs(profile-height)<.12f && std::abs(slope-f.climb)<.1f) f.climbing=false;
        }
        // Step aside smoothly and come back once the guest has passed.
        const V2 beam=right(n.nose);
        const float drift=f.aside==0 ? 0.f : dot(f.velocity.xy(),beam);
        const float slide=side==0 && f.aside==0 ? 0.f : approach(drift,clamp(.3f*(170*side-f.aside),-16,16),4.5f*dt);
        const float sway=dt>0 ? (slide-drift)/dt : 0;
        f.aside+=slide*dt;
        if (side==0 && std::abs(f.aside)<.5f && std::abs(slide)<.5f) f.aside=0;
        const V3 next{n.p+beam*f.aside,z};
        f.velocity=dt>0 && len2(next.xy()-before)<400 ? (next-f.p)/dt : V3{};
        f.p=next;
        f.yaw=heading(n.nose+beam*(slide/std::max(f.speed,40.f)));

        const float height=f.p.z-Shelf;
        const bool up=f.airborne();
        const float path=f.speed>20 ? std::atan2(f.velocity.z,f.speed) : 0;
        const bool rotating=f.stage==Stage::Away && (f.s<c.lift+400 || f.climbing) && f.speed>.9f*perf.rotate;
        float pitch=up ? path+perf.alpha*lerp(1.f,.42f,smooth(perf.approach,Cruise,f.speed)) : rotating ? radians(5) : 0;
        pitch=std::min(pitch,radians(lerp(5.f,16.f,smooth(1.5f,14,height))));
        f.pitch=damp(f.pitch,pitch,up ? .9f : .8f,dt);
        const float bank=clamp(std::atan((f.speed*f.speed*n.curve+sway)/Gravity),-.66f,.66f)*smooth(20,90,height);
        f.roll=damp(f.roll,bank,1.2f,dt);
        const bool dirty=!up || height<32 || (f.s>c.lift+4000 && c.touch-f.s<6200 && !f.climbing);
        f.stow=approach(f.stow,dirty ? 0.f : 1.f,dt/7);
        f.tilt=f.craft==Craft::Swift ? damp(f.tilt,1.5f*(1-smooth(18,88,f.speed)),.8f,dt) : 0;
        const float power=f.stage==Stage::Parked ? 0 : f.stage==Stage::Away && f.s<c.lift+3200 ? 1
                        : f.climbing ? 1 : up ? (f.s>c.touch-6500 ? .4f : .55f) : f.stage==Stage::Push ? .08f : .2f;
        f.power=damp(f.power,power,.7f,dt);
    }
}

void Airfield::follow(Airfield host,std::span<const V3> cars,float age,const City* city) {
    for (std::size_t i=0;i<flights.size();++i) {
        Flight& f=host.flights[i];
        const Circuit& c=circuits()[i];
        f.craft=flights[i].craft;
        f.livery=flights[i].livery;
        f.s=clamp(f.s,0,c.end);
        f.speed=clamp(f.speed,0,Cruise);
        const auto n=c.at(f.s);
        f.p={n.p+right(n.nose)*f.aside,clamp(f.p.z,-30.f,Shelf+2*Ceiling)};
        f.yaw=heading(n.nose);
    }
    host.clock=1; // Look out for cars first.
    do {
        const float step=clamp(age,FixedDt,.05f);
        host.tick(cars,step,nullptr,city);
        age-=step;
    } while (age>0);
    parked=std::move(host.parked);
    if (std::abs(time-host.time)>.25) time=host.time;
    // Small steps would show. Only follow a real change.
    for (std::size_t i=0;i<flights.size();++i) {
        const Flight& f=host.flights[i];
        Flight& mine=flights[i];
        if (mine.damage!=f.damage || (mine.wreck>0)!=(f.wreck>0) || mine.stage!=f.stage || mine.climbing!=f.climbing || std::abs(mine.s-f.s)>.3f+.05f*f.speed ||
            std::abs(mine.p.z-f.p.z)>1.f || std::abs(mine.wait-f.wait)>.5f) mine=f;
    }
}

void Airfield::solids(V3 near,std::vector<std::pair<Footprint,V3>>& out) const {
    out.clear();
    for (const Flight& f : flights) {
        if (len2(f.p-near)>70*70) continue;
        const Frame frame=f.frame();
        for (const Footprint& part : solidParts(f.craft)) for (float side : {-1.f,1.f}) {
            if (part.base.y==0 && side<0) continue;
            Footprint box=part;
            box.base=frame.point({part.base.x,side*part.base.y,part.base.z});
            box.yaw=f.yaw;
            const float range=16+.5f*len(box.size);
            if (len2(box.base.xy()-near.xy())<range*range) out.push_back({box,f.velocity});
        }
    }
}

Frame blimpFrame(int livery,double time) {
    // Lift off the mast tail first, cruise the loop, then settle back onto the coupling the same way.
    constexpr float nose=79,back=60,rise=95,cruise=17,gain=.2f,moored=330,lift=75;
    static const std::array<Circuit,Blimps> loops=[] {
        std::array<Circuit,Blimps> all;
        for (std::size_t i=0;i<all.size();++i) {
            const V2 home=skyport::Masts[i]+V2{nose+back,0};
            Circuit& c=all[i];
            c.route({{home.x,home.y,0},{-1720,home.y,300},skyport::placed(-1720,2650,380),skyport::placed(-520,1850,420),{-520,-190,330},{420,-190,330},
                     skyport::placed(420,1700,420),skyport::placed(-250,2750,420),{-250,home.y,300},{home.x,home.y,0}},8);
            c.end=c.nodes.back().s;
            // Clear the bridges and the stay cables by 40 m on the way across the basin.
            for (Circuit::Node& n : c.nodes)
                n.z=skyport::MastTop+rise+85*smooth(300,2300,n.s)*smooth(300,2300,c.end-n.s);
            std::vector<float> bank(c.nodes.size());
            for (std::size_t k=0;k<bank.size();++k) for (int j=-6;j<=6;++j)
                bank[k]+=c.nodes[c.before(clamp(c.nodes[k].s+j*22.f,0,c.end))].curve/13;
            for (std::size_t k=0;k<bank.size();++k) c.nodes[k].curve=bank[k];
        }
        return all;
    }();
    const Circuit& c=loops[std::size_t(livery)];
    const float ramp=cruise/gain,run=c.end/cruise+ramp;
    const double round=moored+2*lift+loops[0].end/cruise+ramp;
    float t=float(std::fmod(time+moored*.55+livery*.58*round,round));
    const V3 mast{skyport::Masts[std::size_t(livery)],Shelf+skyport::MastTop};
    const auto hover=[&](float e) {
        // It rides a little on the wind while the nose is held.
        const float slack=float(std::sin(time*.11))*(1-e);
        const V3 at=mast+V3{back*smooth(.08f,1,e),0,rise*smooth(0,.92f,e)};
        const Frame f=pose(at,Pi+.012f*slack,radians(2.5f)*std::sin(Pi*e)+.006f*slack);
        return pose(at-f.x*nose,heading(f.x.xy()),std::asin(f.x.z));
    };
    if (t<moored) return hover(0);
    t-=moored;
    if (t<lift) return hover(t/lift);
    t-=lift;
    if (t>=run) return hover(std::max(0.f,1-(t-run)/lift));
    const float left=run-t;
    const float s=t<ramp ? .5f*gain*t*t : left<ramp ? c.end-.5f*gain*left*left : .5f*cruise*ramp+cruise*(t-ramp);
    const auto n=c.at(s),ahead=c.at(std::min(c.end,s+30));
    const float speed=std::min({cruise,gain*t,gain*left});
    // A long hull swings its nose with the smoothed curve rather than node by node.
    return pose({n.p,Shelf+n.z},heading(n.nose),std::atan2(ahead.z-n.z,30.f)*.8f,1.2f*speed*speed*n.curve/Gravity);
}

} // namespace night

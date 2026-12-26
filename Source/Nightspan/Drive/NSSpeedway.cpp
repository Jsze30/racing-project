#include "NSSpeedway.h"
#include "NSMesh.h"
#include "NSRoads.h"
#include "NSSkyport.h"

namespace night::speedway {
namespace {

constexpr float Step=4; // Target length of one chord of the middle line.

struct Line {
    std::vector<Hit> at; // Evenly spaced from the start line, without repeating it at the end.
    float step=0,turnOne=0,turnTwo=0;
};

// Share of the full bend after s metres of an easing. Its slope is a trapezoid, so the banking lifts a car gently.
float eased(float s,float length) {
    const float t=sat(s/length);
    if (t<.25f) return t*t*8/3;
    if (t>.75f) return 1-(1-t)*(1-t)*8/3;
    return (t-.125f)*4/3;
}

constexpr float HalfBow=.5f*(2*radians(Oval::bow)*Oval::bowRadius-Oval::bowEase); // Steady part, to one side of the line.
constexpr float Entry=HalfBow+Oval::bowEase+Oval::leg;
constexpr float TurnLength=(Pi-radians(Oval::bow))*Oval::radius+Oval::ease;

// Shares of the bow and of the turn at a distance s from the start line, on either side. The turn can begin some metres early.
V2 shares(float s,float lead=0) {
    const float turn=s-Entry+lead,length=Oval::ease+lead;
    return {1-eased(s-HalfBow,Oval::bowEase),
            turn<0 ? 0 : std::min(eased(turn,length),eased(TurnLength+2*lead-turn,length))};
}

float bend(float s) {
    const V2 share=shares(s);
    return share.x/Oval::bowRadius+share.y/Oval::radius;
}

float slope(float s) {
    const V2 share=shares(s,Oval::lead);
    return Oval::straightSlope+share.x*(Oval::bowSlope-Oval::straightSlope)
                              +share.y*(Oval::turnSlope-Oval::straightSlope);
}

const Line& line() {
    static const Line result=[] {
        Line out;
        out.turnOne=Entry;
        out.turnTwo=Entry+TurnLength;
        // Follow the bends to the back stretch. From there it runs straight back over the middle.
        constexpr float fine=.25f;
        const int count=int(std::ceil(out.turnTwo/fine));
        const double ds=double(out.turnTwo)/count;
        std::vector<std::array<double,3>> half{{0,0,0}};
        for (int i=0;i<count;++i) {
            auto [x,y,h]=half.back();
            const double k=bend(float((i+.5)*ds)),mid=h+.5*k*ds;
            half.push_back({x+std::cos(mid)*ds,y-std::sin(mid)*ds,h+k*ds});
        }
        const double back=out.turnTwo+half.back()[0];
        const int steps=2*int(std::ceil(back/Step));
        out.step=float(2*back/steps);
        out.at.resize(std::size_t(steps));
        for (int i=0;i<=steps/2;++i) {
            const double s=i*back/(steps/2);
            double x,y,h;
            if (s>=out.turnTwo) {
                x=half.back()[0]-(s-out.turnTwo);
                y=half.back()[1];
                h=Pi;
            } else {
                const int j=std::min(count-1,int(s/ds));
                const double t=s/ds-j;
                x=std::lerp(half[j][0],half[j+1][0],t);
                y=std::lerp(half[j][1],half[j+1][1],t);
                h=std::lerp(half[j][2],half[j+1][2],t);
            }
            const float bank=slope(float(s));
            for (int side:{1,-1}) {
                Hit& hit=out.at[std::size_t(side>0 ? i : (steps-i)%steps)];
                hit.s=float(side>0 ? s : 2*back-s);
                hit.p={Start.x+float(side*x),Start.y+float(y),Paving+Oval::halfWidth*bank};
                hit.tangent={float(std::cos(h)),float(-side*std::sin(h)),0};
                hit.halfWidth=Oval::halfWidth;
                hit.groundZ=hit.p.z;
                hit.bank=-std::atan(bank); // The surface climbs to the right.
                hit.distance=0;
            }
        }
        out.at.front().s=0;
        return out;
    }();
    return result;
}

} // namespace

float lap() {return line().step*float(line().at.size());}
float turnOne() {return line().turnOne;}
float turnTwo() {return line().turnTwo;}

Hit oval(float s) {
    const Line& l=line();
    const float full=lap();
    s-=full*std::floor(s/full);
    const int count=int(l.at.size()),i=std::min(count-1,int(s/l.step));
    const auto at=[&](int j)->const Hit& {return l.at[std::size_t((j+count)%count)];};
    const Hit &a=at(i-1),&b=at(i),&c=at(i+1),&d=at(i+2);
    const float t=sat(s/l.step-float(i));
    // Curved between the points. At speed every corner of a chain of chords would shake the car.
    const auto curved=[t](auto p,auto q,auto r,auto e) {
        p=p-q; r=r-q; e=e-q; // Far from the origin only the differences are exact.
        return q+(r-p+(p*2.f+r*4.f-e+(e-p-r*3.f)*t)*t)*(.5f*t);
    };
    Hit out=b;
    out.s=s;
    out.p=curved(a.p,b.p,c.p,d.p);
    out.tangent=unit(lerp(b.tangent,c.tangent,t));
    out.bank=curved(a.bank,b.bank,c.bank,d.bank);
    out.groundZ=out.p.z;
    return out;
}

float curve(float s) {
    const float full=lap();
    s-=full*std::floor(s/full);
    return bend(std::min(s,full-s));
}

Hit nearest(V2 p) {
    const Line& l=line();
    const int count=int(l.at.size());
    float best=std::numeric_limits<float>::infinity();
    int index=0;
    auto search=[&](int from,int to,int stride) {
        for (int i=from;i<to;i+=stride) {
            const int j=(i+count)%count;
            const float d=len2(p-l.at[std::size_t(j)].p.xy());
            if (d<best) {best=d; index=j;}
        }
    };
    search(0,count,8);
    const int coarse=index;
    search(coarse-7,coarse+8,1);
    float s=float(index)*l.step;
    for (int pass=0;pass<3;++pass) {
        const Hit h=oval(s);
        const V2 delta=p-h.p.xy();
        // Left of the line the stations are packed tighter than on it.
        s+=dot(delta,h.tangent.xy())/std::max(.1f,1+curve(s)*cross(h.tangent.xy(),delta));
    }
    Hit out=oval(s);
    out.offset=cross(out.tangent.xy(),p-out.p.xy());
    out.distance=std::abs(out.offset);
    return out;
}

float climb(float slope,float u) {
    const float in=u+Oval::halfWidth+Oval::foot; // Metres from where the round foot begins.
    return slope*(in<=0 ? 0 : in<2*Oval::foot ? in*in/(4*Oval::foot) : in-Oval::foot);
}

float incline(float slope,float u) {
    return slope*sat((u+Oval::halfWidth+Oval::foot)/(2*Oval::foot));
}

bool cut(V2 p) {
    return std::abs(p.y-TunnelRoad)<TunnelHalf && ((p.x>WestRoad+18 && p.x<Portals.from) || (p.x>Portals.to && p.x<TunnelEnd));
}

float infield(V2 p) {
    return Paving+Hill::height*(1-smooth(Hill::top,Hill::foot,len(p-Hill::center)));
}

float lakeWidth(float s) {
    for (const Lake& lake:Lakes) {
        const float t=(s-lake.s.from)/(lake.s.to-lake.s.from);
        if (t>0 && t<1) return lake.width*std::pow(4*t*(1-t),.6f); // A crescent.
    }
    return 0;
}

static float lakeDepth(const Hit& h) {
    const float ashore=std::min(LakeBank-h.offset,h.offset-LakeBank+lakeWidth(h.s)); // Metres from the nearer bank.
    return 1.6f*smooth(0,12,ashore);
}

float lakeDepth(V2 p) {
    return p.x<Low.x || p.x>High.x || p.y<Low.y || p.y>High.y ? 0 : lakeDepth(nearest(p));
}

float rise(V2 p) {
    if (p.x<Low.x || p.x>High.x || p.y<Low.y || p.y>High.y) return 0;
    const Hit h=nearest(p);
    const float bank=std::tan(-h.bank),u=h.offset,outer=Oval::halfWidth;
    if (u<-Apron) return infield(p)-lakeDepth(h)-Shelf;
    const float edge=Paving-Shelf+climb(bank,outer);
    if (u<=outer+.8f) return Paving-Shelf+climb(bank,std::min(u,outer));
    return std::max(0.f,edge-.55f*(u-outer-.8f)); // A mown bank behind the wall.
}

std::vector<V3> circuit() {
    const V2 first=oval(LeaveCircuit).p.xy(),last=oval(JoinCircuit).p.xy();
    std::vector<V2> path{first};
    auto straight=[&](V2 end) {
        const V2 start=path.back();
        const int steps=std::max(1,int(std::ceil(len(end-start)/Step)));
        for (int i=1;i<=steps;++i) path.push_back(lerp(start,end,float(i)/float(steps)));
    };
    for (std::size_t i=0;i<Corners.size();++i) {
        const auto [p,radius]=Corners[i];
        const V2 in=unit(p-(i ? Corners[i-1].p : first)),out=unit((i+1<Corners.size() ? Corners[i+1].p : last)-p);
        const float turn=std::atan2(cross(in,out),dot(in,out)),trim=radius*std::tan(.5f*std::abs(turn));
        const V2 entry=p-in*trim,center=entry+right(in)*std::copysign(radius,turn);
        straight(entry);
        const int steps=std::max(2,int(std::ceil(radius*std::abs(turn)/std::min(Step,.12f*radius))));
        for (int k=1;k<=steps;++k) path.push_back(center+rotate(entry-center,turn*float(k)/float(steps)));
    }
    straight(last);
    std::vector<V3> out;
    for (V2 p:path) out.push_back({p,Shelf+rise(p)});
    return out;
}

const std::vector<Shoulder>& shoulders() {
    static const std::vector<Shoulder> rows=[] {
        const std::vector<V3> path=circuit();
        const int n=int(path.size());
        std::vector<Shoulder> out;
        for (int i=0;i<n;++i) {
            const V2 axis=unit((path[std::min(i+1,n-1)]-path[std::max(i-1,0)]).xy());
            out.push_back({path[i],right(axis),i ? out[i-1].s+len((path[i]-path[i-1]).xy()) : 0,0,{},{},{}});
        }
        for (int i=1;i+1<n;++i)
            out[i].bend=2*cross(unit((path[i]-path[i-1]).xy()),unit((path[i+1]-path[i]).xy()))/(out[i+1].s-out[i-1].s);
        // Cars leave the road on the outside, from the start of a corner until well past its end.
        for (Shoulder& row:out) for (const Shoulder& corner:out) {
            const float past=row.s-corner.s;
            if (past<-15 || past>75 || corner.bend==0) continue;
            const float tight=std::abs(corner.bend);
            const int inside=corner.bend>0,outside=1-inside;
            const float need=smooth(1/170.f,1/50.f,tight)*(past<0 ? smooth(-15,0,past) : smooth(75,25,past));
            row.runoff[outside]=std::max(row.runoff[outside],9*need);
            row.gravel[outside]=std::max(row.gravel[outside],11*smooth(.35f,.8f,need));
            const float edge=1.1f*smooth(1/260.f,1/130.f,tight);
            row.kerb[inside]=std::max(row.kerb[inside],edge*smooth(9,3,std::abs(past)));
            row.kerb[outside]=std::max(row.kerb[outside],edge*smooth(1/130.f,1/80.f,tight)*(past<0 ? smooth(-12,-6,past) : smooth(30,20,past)));
        }
        return out;
    }();
    return rows;
}

float laneOffset(float s) {
    // Ease in and out like a slip road, so the fork leaves the racing surface along its own heading.
    return Pit::center*std::min(smooth(PitIn,Pit::lane.from,s),1-smooth(Pit::lane.to,PitOut,s));
}

V3 pitLane(float s) {return trackside(s,laneOffset(s));}

float grip(V2 p,bool* kerb) {
    auto on=[&](const Site& site,float margin=0.f) {
        return std::abs(p.x-site.center.x)<=site.half.x+margin && std::abs(p.y-site.center.y)<=site.half.y+margin;
    };
    if (on(Paddock) || on(Tower,6) || on(Parking[0]) || on(Parking[1]) ||
        std::any_of(Grounds.begin(),Grounds.end(),[&](const Site& site) {return on(site);}) || len2(p-Hologram)<62*62) return 1;
    for (std::size_t i=0;i<Gates.size();++i) {
        // From each lowered kerb to the paving behind it.
        const Site link=i<2 ? Site{Gates[i]+V2{0,21},{7,21}} : Site{Gates[i]+V2{22,0},{24,7}};
        if (on(link)) return 1;
    }
    const Hit h=nearest(p);
    const float u=h.offset,s=h.s>lap()*.5f ? h.s-lap() : h.s;
    if (u>=-Apron) return u<=OuterWall || (std::abs(s)<=MainStand.s.to && Shelf+rise(p)<=Shelf && p.y<SouthRoad) ? 1.f : TurfGrip;
    if (s>PitIn && s<PitOut && std::abs(u-laneOffset(s))<=Pit::halfWidth) return 1;
    if (s>=Pit::walls.from && s<=Pit::walls.to && u>=-41 && u<=Pit::wall) return 1;
    if (s>=PitApron.s.from && s<=PitApron.s.to && u>=PitApron.u.to && u<=-41) return 1;
    const auto& rows=shoulders();
    const int count=int(rows.size());
    float best=std::numeric_limits<float>::infinity();
    int index=0;
    auto search=[&](int from,int to,int stride) {
        for (int i=std::max(0,from);i<std::min(count,to);i+=stride) {
            const float d=len2(p-rows[std::size_t(i)].p.xy());
            if (d<best) {best=d; index=i;}
        }
    };
    search(0,count,4);
    const int coarse=index;
    search(coarse-4,coarse+5,1);
    const Shoulder& row=rows[std::size_t(index)];
    const float across=dot(p-row.p.xy(),row.side),beyond=std::abs(across)-CircuitHalfWidth;
    const std::size_t which=across>0;
    const float paved=std::max(row.kerb[which],row.runoff[which]);
    if (kerb) *kerb=beyond>0 && beyond<=row.kerb[which];
    return beyond<=paved ? 1 : beyond<=paved+row.gravel[which] ? GravelGrip : TurfGrip;
}

V3 trackside(float s,float u) {
    const Hit h=oval(s);
    const V2 p=h.p.xy()+right(h.tangent.xy())*u;
    if (std::abs(u)<=Oval::halfWidth) return {p,Paving+climb(std::tan(-h.bank),u)};
    return {p,Shelf+rise(p)};
}

} // namespace night::speedway

namespace night {
namespace {
using namespace speedway;

constexpr std::string_view ApproachName="Speedway Approach";

void landRoads(City& city) {
    // Both crossings hump over the shipping lane. The first and last spans stand on dry land.
    auto cross=[&](std::string_view name,std::vector<V3> path,float rise,auto wet) {
        const V3 end=path.back();
        liftPath(path,[=,length=float(horizontalLength(path))](float s) {
            const float run=.44f*length,ease=.15f*length,flat=.024f*length;
            return rise*(gradeFraction(s-flat,run,ease)-gradeFraction(s-length+run+flat,run,ease));
        });
        path.back()=end;
        const auto from=std::find_if(path.begin(),path.end(),wet);
        const auto to=std::find_if_not(from,path.end(),wet);
        addRoad(city,name,Street::Avenue,Deck::Viaduct,{path.begin(),from+1}).limit=80/3.6f;
        addRoad(city,name,Street::Avenue,Deck::LowBridge,{from,to+1}).limit=80/3.6f;
        addRoad(city,name,Street::Avenue,Deck::Viaduct,{to,path.end()}).limit=80/3.6f;
    };
    greenWave(splitStreet(city,{LandFall,Paving}),0);
    const float bay=NorthRoad-LandFall.y,turn=std::min(420.f,.5f*bay);
    cross("Gantline Bridge",fillets({LandFall,{LandFall.x,LandFall.y+.3f*bay},{WestRoad,LandFall.y+.7f*bay},{WestRoad,NorthRoad}},turn),
          .014f*bay,[](V3 p) {return p.y>=CityEdge && p.y<Low.y+10;});

    const V2 west{1930,Start.y+270},landing{WestRoad,west.y}; // On the Skyport's Perimeter Road.
    splitStreet(city,{west,Paving});
    cross("Fairlead Causeway",fillets({west,landing},400),.0087f*(landing.x-west.x),
          [](V3 p) {return p.x>=skyport::High.x+10 && p.x<Low.x-10;});

    street(city,{WestRoad,NorthRoad},{WestRoad,TunnelRoad},ApproachName,Street::Avenue).limit=70/3.6f;
    street(city,{WestRoad,TunnelRoad},{WestRoad,SouthRoad},ApproachName,Street::Avenue).limit=70/3.6f;
    street(city,{WestRoad,SouthRoad},landing,ApproachName,Street::Avenue).limit=70/3.6f;
    constexpr float east=Start.x+852;
    addRoad(city,"Grandstand Road",Street::Avenue,Deck::Ground,
            fillets({{WestRoad,NorthRoad},{east,NorthRoad},{east,SouthRoad},{WestRoad,SouthRoad}},431.9f)).limit=80/3.6f;
    for (float y:{NorthRoad,SouthRoad}) greenWave(city.nodes[roadNode(city,{WestRoad,y,Paving})],0);
}

// Roads inside the oval stand above the grass like city streets, or it would cover the edges of their crown.
constexpr float Raised=Paving+(Paving-Shelf);

void infieldRoads(City& city) {
    // Down below the banking and back up. The floor is level between the portals.
    auto level=[](float x) {
        constexpr float run=170,ease=60;
        return TunnelFloor+(Paving-TunnelFloor)*(1-gradeFraction(x-WestRoad-22,run,ease))
                          +(Raised-TunnelFloor)*gradeFraction(x-(TunnelEnd-192),run,ease);
    };
    auto section=[&](float a,float b,Deck deck) {
        std::vector<V3> path;
        const int steps=int(std::ceil((b-a)/2));
        for (int i=0;i<=steps;++i) {
            const float x=lerp(a,b,float(i)/steps);
            path.push_back({x,TunnelRoad,level(x)});
        }
        addRoad(city,"Bowsprit Tunnel",Street::Avenue,deck,std::move(path)).limit=60/3.6f;
    };
    section(WestRoad,Portals.from,Deck::Cutting);
    section(Portals.from,Portals.to,Deck::Tunnel);
    section(Portals.to,TunnelEnd,Deck::Cutting);

    constexpr float ring=75;
    const V2 gate=Hologram-V2{ring,0},south=Hologram+V2{0,ring};
    addRoad(city,"Bowsprit Tunnel",Street::Avenue,Deck::Ground,{{TunnelEnd,TunnelRoad,level(TunnelEnd)},{gate,Raised}}).limit=60/3.6f;
    auto arc=[&](float a,float b,V2 first,V2 last) {
        std::vector<V3> path;
        const int steps=int(std::ceil(std::abs(b-a)*ring/3.2f));
        for (int i=0;i<=steps;++i) path.emplace_back(Hologram+dir(lerp(a,b,float(i)/steps))*ring,Raised);
        path.front()={first,Raised};
        path.back()={last,Raised};
        addRoad(city,"Plaza Row",Street::Local,Deck::Ground,std::move(path)).halfWidth=4;
    };
    arc(Pi,Pi*.5f,gate,south);
    arc(Pi*.5f,-Pi,south,gate);
}

// The oval, pit lane and infield circuit, all one way in the racing direction.
void raceTrack(City& city) {
    auto track=[&](std::string_view name,std::vector<V3> path,float halfWidth) {
        for (V3& p:path) p.z=Shelf+rise(p.xy());
        Road& road=addRoad(city,name,Street::Track,Deck::Ground,std::move(path));
        road.halfWidth=halfWidth;
        // Fit the plane of each cross section to the finished ground. The lower half of the oval is round.
        for (std::size_t i=0;i<road.path.size();++i) {
            const V2 axis=unit((road.path[std::min(i+1,road.path.size()-1)]-road.path[i ? i-1 : 0]).xy());
            const V2 reach=right(axis)*(halfWidth-.05f);
            const V2 high=road.path[i].xy()+reach,low=halfWidth==Oval::halfWidth ? road.path[i].xy() : high-reach*2;
            road.camber.push_back((rise(low)-rise(high))/len(high-low));
        }
    };
    auto stations=[](float from,float to) {
        if (to<from) to+=lap();
        std::vector<float> out;
        const int steps=std::max(1,int(std::ceil((to-from)/Step)));
        for (int i=0;i<=steps;++i) out.push_back(lerp(from,to,float(i)/steps));
        return out;
    };
    auto along=[&](float from,float to) {
        std::vector<V3> path;
        for (float s:stations(from,to)) path.push_back(oval(s).p);
        path.front()=oval(from).p;
        path.back()=oval(to).p;
        return path;
    };
    constexpr std::string_view name="Sable Speedway";
    track(name,along(PitIn,PitOut),Oval::halfWidth);
    track(name,along(LeaveCircuit,JoinCircuit),Oval::halfWidth);
    track(name,along(JoinCircuit,PitIn),Oval::halfWidth);
    track("Infield Circuit",circuit(),CircuitHalfWidth);

    const V3 gate=pitLane(PitGate);
    auto pits=[&](float from,float to) {
        std::vector<V3> path;
        for (float s:stations(from,to)) path.push_back(pitLane(s));
        path.front()=from==PitIn ? oval(from).p : gate;
        path.back()=to==PitOut ? oval(to).p : gate;
        track("Pit Lane",std::move(path),Pit::halfWidth);
        city.roads.back().limit=60/3.6f;
    };
    pits(PitIn,PitGate);
    pits(PitGate,PitOut);
    const V3 gatepost{gate.xy(),city.nodes[city.roads.back().a].p.z};
    auto service=fillets({Hologram+V2{0,75},{Hologram.x,gate.y-60},gatepost.xy()},60);
    for (V3& p:service) p.z=lerp(Paving,Raised,sat((len(p.xy()-gate.xy())-Pit::halfWidth-1)/9));
    service.front().z=Raised;
    service.back()=gatepost;
    addRoad(city,"Paddock Road",Street::Local,Deck::Ground,std::move(service)).halfWidth=4;
}
} // namespace

void speedwayRoads(City& city) {
    landRoads(city);
    infieldRoads(city);
    raceTrack(city);
}

} // namespace night

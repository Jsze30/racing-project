#include "NSGame.h"
#include "NSMesh.h"
#include "NSSpeedway.h"
#include "NSWestside.h"
#include <queue>

namespace night {

// The land round a chase as wheels and bumpers meet it, read from the city itself one square at a time.
struct Ground {
    static constexpr float Step=2,Far=6; // Metres between two spots, and how far around it looks for obstacles.
    static constexpr int Side=int(CellSize/Step);
    struct Spot { float z=0,room=Far; bool street=false,lawn=false; }; // Room is the way to the nearest thing that stands firm.
    // Grip on open ground against that of a street. Grass has less than other ground.
    static float share(const Spot* spot,float soft) {return spot && spot->lawn ? soft*(speedway::TurfGrip/.82f) : soft;}
    using Square=std::array<Spot,std::size_t(Side*Side)>;
    std::unordered_map<int,Square> squares;
    static constexpr int Bands=8; // The hills take five milliseconds a square, so each step reads only one band of it.
    Square draft;
    int column=0,row=0,band=0; // The square under way, and how much of it is read.
    std::vector<V3> bends; // Reuse the full braking horizon across drivers and steps.
    std::vector<V3> trail; // The way the player's car took from the street. Another one of its kind fits through there, too.
    V3 stuck{}; // Where a car last had to back out.

    static std::size_t index(V2 p) {
        const auto cell=[](float x) {return std::clamp(int((x-float(cellCoord(x))*CellSize)/Step),0,Side-1);};
        return std::size_t(cell(p.y)*Side+cell(p.x));
    }
    static int key(V2 p) {return cellKey(cellCoord(p.x),cellCoord(p.y));}
    const Spot* at(V2 p) const {
        const auto square=squares.find(key(p));
        return square==squares.end() ? nullptr : &square->second[index(p)];
    }
    // Share of a street's grip to count on here, less where something stands close.
    float hold(V2 p,float soft) const {
        const Spot* spot=at(p);
        return share(spot,soft)*lerp(.55f,1.f,smooth(2.f,5.f,spot ? spot->room : 0.f));
    }
    // Free on both sides all the way from one place to another.
    bool open(V3 a,V3 b,float need) const {
        const int steps=int(len((b-a).xy())/1.5f)+1;
        float z=a.z;
        for (int i=0;i<=steps;++i) {
            const Spot* spot=at(lerp(a,b,float(i)/float(steps)).xy());
            if (!spot || spot->room<need || std::abs(spot->z-z)>1.f) return false;
            z=spot->z;
        }
        return std::abs(b.z-z)<1.f;
    }
    // Something does stand here after all.
    void bar(V2 p) {
        for (float y=-Far;y<=Far;y+=Step) for (float x=-Far;x<=Far;x+=Step)
            if (const auto square=squares.find(key(p+V2{x,y})); square!=squares.end()) {
                float& room=square->second[index(p+V2{x,y})].room;
                room=std::min(room,std::max(0.f,len(V2{x,y})-.5f*Step));
            }
    }
    void follow(const City& city,const Vehicle& player) {
        if (player.freeMotion() || player.overboard) return;
        const Hit here=city.sample(player.p,player.road);
        if (here.distance<here.halfWidth && std::abs(here.groundZ-player.p.z)<1.f) trail.clear();
        else if (trail.size()>1 && len2(trail[trail.size()-2]-player.p)<2.f) trail.back()=player.p; // Close enough to touch the spot before.
        else trail.push_back(player.p);
        if (trail.size()>160) trail.erase(trail.begin());
    }
    // The nearest square first.
    void learn(const City& city,V2 p) {
        if (!(len2(p)<1e12f)) return;
        if (band==0) {
            float nearest=1e9f;
            for (int j=cellCoord(p.y-CellSize);j<=cellCoord(p.y+CellSize);++j) for (int i=cellCoord(p.x-CellSize);i<=cellCoord(p.x+CellSize);++i)
                if (const float range=len2(cellCenter(i,j)-p); range<nearest && !squares.contains(cellKey(i,j))) { nearest=range; column=i; row=j; }
            if (nearest==1e9f) return;
        }
        read(city);
        if (++band<Bands) return;
        band=0;
        if (squares.size()>=160) squares.clear();
        squares[cellKey(column,row)]=draft;
    }
    void read(const City& city);
};

void Ground::read(const City& city) {
    const int x=column,y=row;
    constexpr int Rim=3,Row=Side+2*Rim,Rows=Side/Bands,Lines=Rows+2*Rim;
    constexpr float Absent=-10,Tall=1.5f;
    const V2 corner=V2{float(x),float(y)}*CellSize+V2{0,float(band*Rows)*Step}+V2{1,1}*(Step*(.5f-float(Rim)));
    std::vector<Spot> spots(std::size_t(Row*Lines));
    const auto cover=[&](V2 middle,V2 half,auto visit) { // Every spot in a box.
        const V2 a=(middle-half-corner)/Step,b=(middle+half-corner)/Step;
        for (int j=std::max(0,int(std::ceil(a.y)));j<=std::min(Lines-1,int(std::floor(b.y)));++j)
            for (int i=std::max(0,int(std::ceil(a.x)));i<=std::min(Row-1,int(std::floor(b.x)));++i)
                visit(spots[std::size_t(j*Row+i)],corner+V2{float(i),float(j)}*Step);
    };
    const V2 all{2*CellSize,2*CellSize};
    cover(cellCenter(x,y),all,[&](Spot& spot,V2 p) {
        spot.z=city.landHeight(p);
        if (p.y<=CityEdge) return;
        if (city.garageCover({p,spot.z})>0) spot.z=Absent;
        const Zone zone=zoneAt(p);
        spot.lawn=zone==Zone::Speedway ? speedway::grip(p)==speedway::TurfGrip : zone!=Zone::Skyport && westside::lawn(p);
    });
    if (const auto near=city.nearby.find(cellKey(x,y)); near!=city.nearby.end()) for (const Span span:near->second) {
        const Road& road=city.roads[std::size_t(span.road)];
        const V3 a=road.path[std::size_t(span.segment)],run=road.path[std::size_t(span.segment)+1]-a;
        const float edge=road.edgeRadius(),reach=edge+1.85f;
        cover((a+run*.5f).xy(),V2{std::abs(run.x)*.5f+reach,std::abs(run.y)*.5f+reach},[&](Spot& spot,V2 p) {
            const V3 on=a+run*sat(dot(p-a.xy(),run.xy())/std::max(.01f,len2(run.xy())));
            const float away=len(p-on.xy()),above=on.z-spot.z;
            if (away>reach || (spot.street && away>road.halfWidth)) return;
            // Beside a street the land eases up to it.
            if (away>road.halfWidth) { if (road.deck==Deck::Ground && std::abs(above)<1) spot.z=lerp(on.z,spot.z,smooth(edge,reach,away)); }
            else if (road.deck==Deck::Ground || std::abs(above)<1) { spot.z=on.z; spot.street=true; spot.lawn=false; }
            // No way through an open cutting, nor under the low end of a deck.
            else if (road.deck==Deck::Cutting ? above<0 : above>0 && above-road.girder(on.z)<2.2f) spot.z=Absent;
        });
    }
    // Asking for the grass of the Skyport is slow, so one answer does for four spots.
    for (int j=Rim;j<Rim+Rows;j+=2) for (int i=Rim;i<Rim+Side;i+=2) {
        const V2 p=corner+V2{float(i)+.5f,float(j)+.5f}*Step;
        if (p.y<=CityEdge || zoneAt(p)!=Zone::Skyport || !airfieldGrass(city,p)) continue;
        for (int k=0;k<4;++k) if (Spot& spot=spots[std::size_t((j+k/2)*Row+i+k%2)]; !spot.street) spot.lawn=true;
    }
    // The same footprints that stop a bumper, without the light things that break right away.
    const auto stand=[&](const Footprint& box) {
        const V2 f=dir(box.yaw),half=box.size*.5f;
        cover(box.base.xy(),{std::abs(f.x)*half.x+std::abs(f.y)*half.y+Far,std::abs(f.y)*half.x+std::abs(f.x)*half.y+Far},[&](Spot& spot,V2 p) {
            if (box.base.z>=spot.z+Tall || box.base.z+box.height<=spot.z) return;
            const V2 d=p-box.base.xy(),off{std::abs(dot(f,d))-half.x,std::abs(cross(f,d))-half.y};
            spot.room=std::min(spot.room,len(V2{std::max(0.f,off.x),std::max(0.f,off.y)}));
        });
    };
    for (int j=y-1;j<=y+1;++j) for (int i=x-1;i<=x+1;++i) if (const auto cell=city.cells.find(cellKey(i,j)); cell!=city.cells.end()) {
        for (const int id:cell->second.lots) if (const Lot& lot=city.lots[std::size_t(id)]; lot.landmark==Landmark::None) stand(lot.solid(lot.base.z));
        for (const Footprint& fixture:cell->second.fixtures) if (fixture.fixture==Fixture::Solid || breakaway(fixture.fixture).mass>=100) stand(fixture);
    }
    for (const Jump& jump:Jumps) stand({{jump.at(.5f*jump.length).xy(),jump.toe.z},{jump.length,jump.width},heading(jump.direction),jump.rise(jump.length)});
    // Water, drops, steps and steep banks.
    for (int j=0;j<Lines;++j) for (int i=0;i<Row;++i) {
        Spot& here=spots[std::size_t(j*Row+i)];
        const bool land=here.z>.5f*Absent;
        bool brink=false;
        const auto look=[&](int u,int v) {
            if (u<0 || v<0 || u>=Row || v>=Lines) return;
            const float z=spots[std::size_t(v*Row+u)].z;
            brink|=land ? std::abs(z-here.z)>.36f : z>.5f*Absent;
        };
        look(i-1,j); look(i+1,j); look(i,j-1); look(i,j+1);
        if (!land) here.room=0;
        if (brink) cover(corner+V2{float(i),float(j)}*Step,{Far,Far},[&](Spot& spot,V2 p) {
            spot.room=std::min(spot.room,std::max(0.f,len(p-corner-V2{float(i),float(j)}*Step)-.5f*Step));
        });
    }
    for (int j=0;j<Rows;++j) std::copy_n(spots.begin()+(j+Rim)*Row+Rim,Side,draft.begin()+(band*Rows+j)*Side);
}

namespace {

// What this driver is willing to ask of the vehicle, in m/s², read off once per step.
struct Limits {
    static constexpr float Every=5.f;
    std::array<float,25> corners{},pulls{}; // By speed.
    float braking=0; // Over a whole stop from the current speed.
    const Spec& car;
    Limits(const Spec& s,const Handling& handling,float speed,float wet,float corner,float brake) : car(s) {
        const CarLimits& real=limitsOf(s,handling,wet);
        for (int i=0;i<int(corners.size());++i) {
            // Even a careful driver turns the wheel at walking pace, or a tight corner takes so long that it counts as being stuck.
            corners[i]=lerp(std::max(corner,.38f),corner,sat(float(i)/3))*real.turning(Every*float(i));
            pulls[i]=std::max(0.f,real.pulling(s,handling,Every*float(i),wet));
        }
        // Distance adds up as speed over braking, so weigh it that way.
        float run=0,energy=0;
        for (int i=0;i<4;++i) {
            const float v=std::max(8.f,speed)*(.25f*float(i)+.125f);
            run+=v/real.stopping(v);
            energy+=v;
        }
        braking=brake*energy/run;
    }
    static float at(const std::array<float,25>& table,float speed) {
        const float u=clamp(speed/Every,0.f,float(table.size())-1.001f);
        return lerp(table[int(u)],table[int(u)+1],u-float(int(u)));
    }
    float corner(float speed) const {return at(corners,speed);}
    float pull(float speed) const {return at(pulls,speed);}
    float carry(float radius) const { // Speed squared through a bend.
        float square=corner(30)*radius;
        for (int i=0;i<4;++i) square=corner(std::sqrt(square))*radius;
        // Where grip drops with speed the estimates can alternate. Never take
        // the fast answer without checking that the tires can actually hold it.
        if (square<=corner(std::sqrt(square))*radius) return square;
        float low=0,high=square;
        for (int i=0;i<10;++i) {
            const float mid=.5f*(low+high);
            (mid<=corner(std::sqrt(mid))*radius ? low : high)=mid;
        }
        return low;
    }
    // How far ahead to steer at, and how long the tires take to answer the wheel.
    static float reach(float speed) {return 4.f+.45f*speed;}
    static constexpr float Answer=.15f;
    // Room to see a dead end, decide and slow right down for it.
    float sight(float speed) const {return 250.f+2.f*speed+speed*speed/(2*braking);}
};

// How well a driver sees what is coming. The eye reads the road and the other car, and is complete from Sport on.
// Only wits above that weigh several ways on against each other. The art is the last bit of the car: later
// brakes, less margin in a bend, and the way of the other car read before it is taken.
struct Mind { float eye=0,wits=0,art=0; };

// A corner on the way: how far off, and the speed squared that it takes.
struct Corner { float distance,carried; };

// Honest time to the last of these corners, starting this far behind here. Whoever dives there brakes for all but the last.
float timeTo(const std::vector<Corner>& corners,float behind,float speed,const Limits& limits,float nitro,bool dive) {
    constexpr float Step=20;
    thread_local Vehicle flame;
    flame.model=limits.car.model;
    flame.burn=1;
    flame.yaw=0;
    std::array<float,16> caps;
    const int n=std::min(int(corners.size()),int(caps.size()));
    for (int i=n-1;i>=0;--i) {
        caps[i]=dive && i==n-1 ? 1e6f : corners[i].carried;
        if (i+1<n) caps[i]=std::min(caps[i],caps[i+1]+2*limits.braking*(corners[i+1].distance-corners[i].distance));
    }
    float at=-behind,v=std::max(1.f,speed),seconds=0;
    for (int i=0;i<n;++i) for (int part=0;part<1000 && at<corners[i].distance;++part) {
        float step=std::min(Step,corners[i].distance-at);
        flame.velocity={v,0,0};
        const float boost=nitro>0 ? nitroPush(flame,limits.car) : 0.f;
        const float push=limits.pull(v)+boost;
        // End a step when the bottle runs out. Starting from low speed the
        // distance it covers includes the acceleration during the burn.
        if (boost>0) {
            const float burn=nitro*NitroSeconds;
            step=std::min(step,(v+.5f*push*burn)*burn);
        }
        const float rest=corners[i].distance-at-step;
        const float next=std::sqrt(std::min(v*v+2*push*step,std::max(1.f,caps[i]+2*limits.braking*rest)));
        const float took=2*step/(v+next);
        seconds+=took;
        nitro=nitro*NitroSeconds<=took+1.e-5f ? 0.f : nitro-took/NitroSeconds;
        v=next;
        at+=step;
    }
    return seconds;
}

// Choose the way to an exit beyond braking distance, looking through short city blocks.
// A closing player makes a break across their projected path a poor choice.
// A sharp corner is a trap: whoever follows can keep the foot down there and hit a car that has to brake. So the best
// drivers follow several ways to their ends, and take the one where that comes closest to never working.
// The habit is the street they meant to turn into next, which only a clearly better one replaces.
Route escapeRoute(const City& city,Hit here,V2 forward,float speed,Limits limits,const Vehicle& player,float skill,Mind mind,float nitro,float wait,int habit) {
    struct Arm {float carried,clear;};
    struct Way {int id=-1;bool along=false;float distance=0,score=0,margin=1.5f,value=0;std::vector<int> arms;std::vector<Corner> corners;bool done=false;};
    std::unordered_map<int,Arm> known;
    const Road& start=city.roads[here.road];
    Way first;
    first.id=here.road;
    first.along=start.oneWay || dot(here.tangent.xy(),forward)>=0;
    first.distance=first.along ? start.length()-here.s : here.s;
    const float lead=dot(here.p.xy()-player.p.xy(),forward);
    const float behind=lead>0 ? len(here.p-player.p) : 1e6f;
    // Projecting the hunter alone can put them ahead even while both cars run at the same speed.
    const float pursuit=dot(player.velocity.xy(),forward);
    const float following=behind<1e6f && pursuit>.8f*len(player.velocity.xy()) ? mind.eye : 0.f;
    const float closing=following*std::max(0.f,pursuit-speed);
    const V3 threat=player.p+player.velocity*(lerp(.4f,2.f,skill)*(1-following));
    const float sight=limits.sight(speed);
    const float still=lerp(.9f,1.01f,mind.eye); // Straighter than this is no turn at all.
    const auto alignment=[&](const Road& from,int join,V2 way,const Road& to) {
        if (&from==&to || city.apron(to) || (to.oneWay && to.a!=join)) return -1.f;
        const float turn=dot(way,to.outwardAxis(join));
        return (to.kind==Street::Express || from.kind==Street::Express) && turn<=0 ? -1.f : turn;
    };
    // A straight exit can hide a tight ramp or a compulsory turn a few blocks away.
    const auto look=[&](int arm,int node) -> const Arm& {
        const Road& road=city.roads[arm];
        const bool outbound=road.a==node;
        const auto [entry,fresh]=known.try_emplace(2*arm+outbound,Arm{1e6f,0});
        if (!fresh) return entry->second;
        const int far=outbound ? road.b : road.a;
        const V2 arrival=-road.outwardAxis(far);
        const auto& exits=city.nodes[far].roads;
        const bool dead=std::none_of(exits.begin(),exits.end(),[&](int next) {
            return alignment(road,far,arrival,city.roads[next])>=-.85f;
        });
        entry->second.clear=dead ? -5.f : straightOn(city,arm,outbound ? 0.f : road.length(),outbound,sight)/sight;
        const float end=std::min(road.length(),sight);
        V2 axis=road.outwardAxis(node);
        for (float s=0;s<end;) {
            const float next=std::min(s+30.f,end);
            const V2 way=unit((outbound ? road.tangent(next) : -road.tangent(road.length()-next)).xy());
            // Work back from each bend to the speed we can carry into this street.
            const float turn=len(way-axis);
            if (turn>.01f) entry->second.carried=std::min(entry->second.carried,limits.carry((next-s)/turn)+2*limits.braking*s);
            axis=way;
            s=next;
        }
        return entry->second;
    };
    const std::size_t width=1+std::size_t(11*mind.wits+.5f);
    std::vector<Way> ways{first},next;
    for (int leg=0;leg<14;++leg) {
        next.clear();
        bool moved=false;
        for (Way& way:ways) {
            if (way.done || way.distance>=sight+450.f+500.f*mind.wits) { way.done=true; next.push_back(way); continue; }
            const Road& in=city.roads[way.id];
            const int node=way.along ? in.b : in.a;
            const V2 approachDir=-in.outwardAxis(node);
            const V3 goal=city.nodes[node].p;
            const float lost=closing*std::min(3.f,way.distance/std::max(1.f,speed));
            bool stuck=true;
            for (int arm:city.nodes[node].roads) {
                const Road& road=city.roads[arm];
                const float straight=alignment(in,node,approachDir,road);
                if (straight<-.85f) continue;
                stuck=false;
                moved=true;
                // Widest arc through the junction from curb to curb.
                const float wide=std::min(in.halfWidth,road.halfWidth)-1.5f;
                const float radius=2.f*wide/std::max(.001f,1.f-std::sqrt(.5f+.5f*straight));
                float carried=limits.carry(std::min(lerp(400.f,4000.f,mind.eye),radius)),clearRun=0;
                if (mind.eye>0) {
                    const Arm& seen=look(arm,node);
                    clearRun=seen.clear;
                    carried=lerp(carried,std::min(carried,seen.carried),mind.eye);
                }
                // Too late to brake for this one, unless there is no other way out.
                const bool late=straight<still && speed*speed>carried+2*limits.braking*std::max(0.f,way.distance-.3f*speed);
                // Whoever brakes for a sharp turn right in front of the player gets rammed there.
                const float slower=std::max(0.f,speed-std::sqrt(carried));
                const bool pressed=straight<still && slower>0 && behind<12.f+slower*slower/(2*limits.braking)+lost;
                const float run=std::min(180.f,road.length());
                const V3 exit=road.at(road.a==node ? run : road.length()-run);
                const float gain=(len(exit-threat)-len(goal-threat))/run;
                Way on=way;
                on.score+=gain+std::min(1.f,std::sqrt(carried)/45.f)*lerp(.25f,1.f,skill)+road.limit*.018f-(late ? 10.f : pressed ? 3.f*std::max(0.f,skill) : 0.f)
                          +mind.eye*(clearRun-slower/limits.braking);
                on.id=arm;
                on.along=road.a==node;
                on.arms.push_back(arm);
                on.corners.push_back({way.distance,std::max(9.f,carried)});
                if (mind.wits>0 && lead>-8.f && on.corners.size()<16) {
                    const float mine=timeTo(on.corners,0,speed,limits,nitro,false);
                    const float charge=everyday(player.model) ? 0.f : player.nitro+(wait>0 ? startNitro(0) : 0.f);
                    const float theirs=wait+timeTo(on.corners,std::max(0.f,lead),std::max(0.f,pursuit),limits,charge,true);
                    on.margin=std::min(on.margin,theirs-mine-5.f/std::sqrt(on.corners.back().carried));
                }
                on.distance+=road.length();
                on.value=on.score/float(on.arms.size())+6.f*mind.wits*on.margin+(on.arms.front()==habit ? 1.5f : 0.f);
                next.push_back(std::move(on));
            }
            if (stuck) {
                way.done=true;
                way.value-=6.f*mind.wits;
                next.push_back(way);
            }
        }
        std::stable_sort(next.begin(),next.end(),[](const Way& a,const Way& b) {return a.value>b.value;});
        if (next.size()>width) next.resize(width);
        ways.swap(next);
        if (!moved) break;
    }
    Route route;
    route.line.push_back(here.p);
    route.nodes=ways.front().arms; // Of a runner these are the streets of its way.
    appendRouteSpan(route,start,here.s,first.along ? start.length() : 0.f);
    int node=first.along ? start.b : start.a;
    for (const int arm:ways.front().arms) {
        const Road& out=city.roads[arm];
        const bool along=out.a==node;
        appendRouteSpan(route,out,along ? 0.f : out.length(),along ? out.length() : 0.f);
        node=along ? out.b : out.a;
    }
    return route;
}

// Curvature at a point of the line, positive for a turn to the right.
float bendAt(const std::vector<V3>& line,int i,float span=0) { // Seen over at least this many metres each way.
    int from=i-1,to=i+1;
    while (from>0 && len2((line[i]-line[from]).xy())<span*span) --from;
    while (to+1<int(line.size()) && len2((line[to]-line[i]).xy())<span*span) ++to;
    const V2 a=(line[i]-line[from]).xy(),b=(line[to]-line[i]).xy();
    return 2.f*cross(a,b)/std::max(.01f,len(a)*len(b)*len(a+b));
}

// Project onto the current leg in 3D, so a crossing on another deck cannot
// steal the route. Only walk forward from the last segment we reached.
V3 chaseStation(const std::vector<V3>& line,int& cursor,V3 p) {
    V3 best=line[cursor];
    const int end=std::min(int(line.size())-1,cursor+6);
    for (int i=cursor;i<end;++i) {
        const V3 span=line[i+1]-line[i];
        const float t=sat(dot(p-line[i],span)/std::max(.00001f,len2(span)));
        const V3 point=line[i]+span*t;
        if (len2(point-p)>len2(best-p)) break;
        best=point;
        cursor=i;
    }
    return best;
}

// Piers stand along the middle of the long wide avenues, so each direction keeps to its own half.
// This is how far the middle of that half is from the centerline, easing in from both ends.
float ownHalf(const Road& road,float s) {
    if (road.kind!=Street::Avenue || !road.wide() || road.oneWay || road.length()<500) return 0;
    return std::min(.5f*road.halfWidth+.45f,.1f*std::min(s,road.length()-s));
}

// Bend the street centerlines into the line a driver would take: wide on the
// way in, clipping the inside, then wide on the way out. The first points stay
// put, so a new plan never tugs the wheel.
void raceLine(const City& city,const Ground& ground,const Vehicle& car,float skill,const std::vector<V3>& current,Route& plan) {
    auto& line=plan.line;
    constexpr float Step=3.f,Reach=1500.f;
    constexpr int Window=6;
    struct Axis {V3 p;float room,paved;int road;};
    std::vector<Axis> axis;
    const float margin=(spec(car.model).bike ? .9f : .4f)+.5f*spec(car.model).width+.3f; // A leaning rider hangs over the inside.
    const auto beside=[&](V3 p) { // Room to what stands nearest, with some to spare for the corners of the car.
        const Ground::Spot* spot=ground.at(p.xy());
        return spot && std::abs(spot->z-p.z)<1.5f ? std::max(0.f,spot->room-margin-.4f) : 0.f;
    };
    int road=car.road,tail=int(line.size());
    float carry=0,covered=0;
    for (int i=0;i+1<int(line.size());++i) {
        if (covered>Reach) { tail=i; break; }
        const V3 span=line[i+1]-line[i];
        const float run=len(span);
        for (;carry<run && axis.size()<4000;carry+=Step) {
            V3 p=line[i]+span*(carry/run);
            if (plan.roads[i]<0) {
                if (const Ground::Spot* spot=ground.at(p.xy())) p.z=spot->z;
                axis.push_back({p,beside(p),beside(p),-1});
                continue;
            }
            const Hit hit=city.sample(p,road);
            road=hit.road;
            const float aside=ownHalf(city.roads[road],hit.s);
            const float paved=std::max(0.f,hit.halfWidth-aside-margin);
            axis.push_back({p+V3{right(unit(span.xy()))*aside,0},paved*lerp(.25f,1.f,skill),paved,road});
        }
        carry-=run;
        covered+=run;
    }
    const int n=int(axis.size());
    if (n<8) return;
    // Where the way leaves the street or comes back to it, mind what stands at the kerb too.
    for (int i=0;i<n;++i) if (axis[i].road<0) for (int j=std::max(0,i-10);j<std::min(n,i+11);++j)
        if (axis[j].road>=0) axis[j].room=axis[j].paved=std::min(axis[j].paved,beside(axis[j].p)+.6f);
    // Funnel early into a narrow street instead of at its mouth, and drift
    // across from the current lane instead of darting to the line.
    for (int i=n-2;i>0;--i)
        if (dot(unit((axis[i].p-axis[i-1].p).xy()),unit((axis[i+1].p-axis[i].p).xy()))>.8f)
            axis[i].room=std::min(axis[i].room,axis[i+1].room+.11f*Step);
    const float wide=std::min(len(car.p.xy()-axis[0].p.xy()),axis[0].paved);
    for (int i=0;i<n;++i) axis[i].room=std::max({axis[i].room,std::min(wide-.05f*Step*float(i),axis[i].paved),wide-.3f*Step*float(i)});
    std::vector<V3> path(n);
    for (int i=0;i<n;++i) path[i]=axis[i].p;
    // Carry on along the line already being driven, or from where a slide left the car.
    int fixed=2;
    if (current.size()>=2 && len2(current[0].xy()-car.p.xy())<9.f) {
        fixed=4;
        path[0]={current[0].xy(),axis[0].p.z};
        for (int i=1,at=1;i<fixed;++i) {
            float left=Step;
            V2 p=path[i-1].xy();
            for (;at<int(current.size());++at) {
                const V2 span=current[at].xy()-p;
                if (len(span)>=left) { p+=unit(span)*left; break; }
                left-=len(span);
                p=current[at].xy();
            }
            path[i]={p,axis[i].p.z};
        }
    } else {
        path[0]={car.p.xy(),axis[0].p.z};
        path[1]={car.p.xy()+dir(car.yaw)*Step,axis[1].p.z};
        // From a crawl the wheel can point straight back at the road.
        if (std::abs(car.speed())<8.f) fixed=1;
    }
    const auto hold=[&](int i) {
        V3 best=axis[i].p;
        float room=axis[i].room,nearest=1e12f;
        for (int j=std::max(0,i-Window),end=std::min(n-1,i+Window);j<end;++j) {
            const V2 a=axis[j].p.xy(),span=axis[j+1].p.xy()-a;
            const float t=sat(dot(path[i].xy()-a,span)/std::max(.0001f,len2(span)));
            const float gap=len2(path[i].xy()-a-span*t);
            if (gap>=nearest) continue;
            nearest=gap;
            best=lerp(axis[j].p,axis[j+1].p,t);
            room=lerp(axis[j].room,axis[j+1].room,t);
        }
        const V2 off=path[i].xy()-best.xy();
        path[i]={best.xy()+off*std::min(1.f,room/std::max(.001f,std::sqrt(nearest))),best.z};
    };
    // Extend both ends straight on, so the bend eases in from the current heading.
    const V2 entry=path[1].xy()-path[0].xy(),exit=axis[n-1].p.xy()-axis[n-2].p.xy();
    const auto at=[&](int j) {
        return j<0 ? path[0].xy()+entry*float(j) : j<n ? path[j].xy() : path[n-1].xy()+exit*float(j-n+1);
    };
    // Relax from the longest wavelength down to one step.
    for (int stride=8;stride>0;stride/=2) {
        for (int pass=0;pass<24;++pass) for (int i=stride;i<n-1;i+=stride) {
            if (i<fixed) continue;
            path[i]={(4.f*(at(i-stride)+at(i+stride))-at(i-2*stride)-at(i+2*stride))/6.f,path[i].z};
            hold(i);
        }
        if (stride>1) for (int i=0;i+stride<n;i+=stride) for (int j=1;j<stride;++j) if (i+j>=fixed) {
            path[i+j]=lerp(path[i],path[i+stride],float(j)/float(stride));
            hold(i+j);
        }
    }
    plan.roads.clear();
    for (const Axis& a:axis) plan.roads.push_back(a.road);
    for (int i=tail;i<int(line.size());++i) {
        const Hit hit=city.sample(line[i],road);
        road=hit.road;
        plan.roads.push_back(road);
        path.push_back(line[i]+V3{right(unit((line[i]-line[i-1]).xy()))*ownHalf(city.roads[road],hit.s),0});
    }
    line=std::move(path);
}

// Speed squared round a corner with this much room to swing out in on either side.
float cornered(const Limits& limits,V2 in,V2 out,float room) {
    return limits.carry(std::min(900.f,2*room/std::max(.001f,1.f-std::sqrt(std::max(0.f,.5f+.5f*dot(in,out))))));
}

// Honest time to drive a route: full power between the corners, braking for each.
// Open ground holds less, by this share. Also notes the time at every point.
float journey(const Ground& ground,const Route& plan,float speed,const Limits& limits,float topSpeed,float soft,std::vector<float>* clock=nullptr) {
    constexpr float Longest=60;
    struct Leg {float length,carried,hold;bool point;};
    std::vector<Leg> legs; // All the way there, or a way with more points in it looks shorter than it is.
    const auto& line=plan.line;
    const float top=topSpeed*topSpeed;
    legs.reserve(2*line.size());
    for (int i=0;i+1<int(line.size());++i) {
        const V2 leg=(line[i+1]-line[i]).xy();
        float carried=top;
        if (i+2<int(line.size())) {
            const bool off=plan.roads[i]<0 || plan.roads[i+1]<0;
            const Ground::Spot* spot=off ? ground.at(line[i+1].xy()) : nullptr;
            carried=std::min(carried,(off ? ground.hold(line[i+1].xy(),soft) : 1.f)*cornered(limits,unit(leg),unit((line[i+2]-line[i+1]).xy()),
                                                                 off ? clamp((spot ? spot->room : 0.f)-1.5f,.5f,4.f) : 4.f));
        }
        const int parts=1+int(len(leg)/Longest);
        for (int part=1;part<=parts;++part)
            legs.push_back({len(leg)/float(parts),part<parts ? top : carried,plan.roads[i]<0 ? Ground::share(ground.at(line[i+1].xy()),soft) : 1.f,part==parts});
    }
    const int n=int(legs.size());
    for (int i=n-1;i>0;--i) legs[i-1].carried=std::min(legs[i-1].carried,legs[i].carried+2*limits.braking*legs[i].hold*legs[i].length);
    float seconds=0,v=speed;
    if (clock) clock->assign(1,0.f);
    for (int i=0;i<n;++i) {
        const float pull=.9f*limits.pull(v)*legs[i].hold;
        const float next=std::sqrt(std::min(legs[i].carried,v*v+2*pull*legs[i].length));
        seconds+=2*legs[i].length/std::max(2.f,v+next);
        v=next;
        if (clock && legs[i].point) clock->push_back(seconds);
    }
    return seconds;
}

// Leave the streets wherever the way across open ground is quicker. Works backwards from the
// goal, and from every place further down the street line, to all the free spots around the car.
// Then tries each place where it could still turn off, and splices the best way into the line.
// Says whether it found one. Without anything to save, any way will do, even the narrow one the player came.
bool crossCountry(const Ground& ground,const Vehicle& car,const Limits& limits,const Spec& s,float soft,bool street,V3 goal,float saving,float spare,Route& plan) {
    constexpr int Side=128;
    constexpr float Step=Ground::Step,Never=1e9f;
    struct Cell {float room=0,z=0,cost=Never,seen=Never;int next=-1;bool street=false,lawn=false;};
    const auto& line=plan.line;
    const float need=.5f*s.width+(s.bike ? .5f : 0.f)+spare,speed=std::max(0.f,car.speed());
    // Places along the street line, and how long it takes from there by street.
    std::vector<float> clock;
    const float total=journey(ground,plan,speed,limits,s.maxSpeed,soft,&clock);
    struct Turnoff {V3 p;float s,left;int leg;};
    std::vector<Turnoff> turnoffs;
    float covered=0,carry=0;
    for (int i=0;i+1<int(clock.size()) && covered<400;++i) {
        const V3 span=line[i+1]-line[i];
        const float run=len(span);
        for (;carry<run && turnoffs.size()<4000;carry+=4) turnoffs.push_back({line[i]+span*(carry/run),covered+carry,total-lerp(clock[i],clock[i+1],carry/run),i});
        carry-=run;
        covered+=run;
    }
    const float pace=std::max(30.f,covered/std::max(.1f,clock[std::min(clock.size()-1,std::size_t(turnoffs.empty() ? 0 : turnoffs.back().leg+1))]));

    // Along a straight street there is nothing to cut.
    const bool further=len2((goal-line.back()).xy())>16.f;
    const bool straight=street && std::none_of(turnoffs.begin(),turnoffs.end(),[&](const Turnoff& t) {return total-t.left-len(t.p-car.p)/pace>saving;});
    if (straight && !further) return false;

    const V2 middle=car.p.xy()+dir(car.yaw)*48.f;
    const int left=int(std::floor(middle.x/Step))-Side/2,low=int(std::floor(middle.y/Step))-Side/2;
    std::vector<Cell> cells(std::size_t(Side*Side));
    for (int y=cellCoord(float(low)*Step);y<=cellCoord(float(low+Side-1)*Step);++y) for (int x=cellCoord(float(left)*Step);x<=cellCoord(float(left+Side-1)*Step);++x) {
        const auto square=ground.squares.find(cellKey(x,y));
        if (square==ground.squares.end()) continue;
        const int i0=x*Ground::Side-left,j0=y*Ground::Side-low;
        for (int j=std::max(0,j0);j<std::min(Side,j0+Ground::Side);++j) for (int i=std::max(0,i0);i<std::min(Side,i0+Ground::Side);++i) {
            const Ground::Spot& spot=square->second[std::size_t((j-j0)*Ground::Side+i-i0)];
            cells[j*Side+i]={spot.room,spot.z,Never,Never,-1,spot.street,spot.lawn};
        }
    }
    const auto index=[&](V2 p) {
        const int i=int(std::floor(p.x/Step))-left,j=int(std::floor(p.y/Step))-low;
        return i<0 || j<0 || i>=Side || j>=Side ? -1 : j*Side+i;
    };
    std::unordered_map<int,V3> tracks;
    if (saving<0) for (const V3& p:ground.trail) if (const int c=index(p.xy()); c>=0 && (cells[c].room<need || tracks.contains(c))) {
        cells[c].room=need;
        cells[c].z=p.z;
        tracks[c]=p;
    }
    const auto place=[&](int c) {
        const auto track=tracks.find(c);
        return track!=tracks.end() ? track->second : V3{(float(left+c%Side)+.5f)*Step,(float(low+c/Side)+.5f)*Step,cells[c].z};
    };
    const auto free=[&](V3 p) {
        const int c=index(p.xy());
        return c>=0 && cells[c].room>=need && std::abs(cells[c].z-p.z)<1.f ? c : -1;
    };

    // Spots wait on shelves by their time to the goal, a tenth of a second each. That is far quicker than sorting them.
    std::array<std::vector<int>,400> shelves;
    int shelf=0;
    const auto offer=[&](int c,float cost,int next) {
        if (c<0 || !(cost<cells[c].cost)) return;
        cells[c].cost=cost;
        cells[c].next=next;
        if (const int at=int(cost*10); at<int(shelves.size())) shelves[std::max(shelf,at)].push_back(c);
    };
    // A goal off the streets is reached from the end of the street line, or straight from here.
    const int aim=free(goal),end=free(line.back());
    const bool astray=further && aim>=0;
    if (straight && !astray) return false;
    bool joined=!astray;
    const auto join=[&](float cost) {for (int k=0;k<int(turnoffs.size());++k) offer(free(turnoffs[k].p),cost+turnoffs[k].left,-2-k);};
    if (astray) offer(aim,0,-1); else join(0);
    const float street0=total+(astray ? len(goal-line.back())/4.f : 0.f)+(street ? 0.f : len(car.p-line.front())/6.f);
    float quickest=street0-saving;
    int budget=16*Side*Side; // Far more than a search ever takes.
    for (;shelf<int(shelves.size()) && float(shelf)*.1f<=std::max(street0,quickest);++shelf) for (std::size_t k=0;k<shelves[shelf].size() && budget>0;++k,--budget) {
        const int c=shelves[shelf][k];
        const float cost=cells[c].cost;
        if (cost>=cells[c].seen) continue;
        cells[c].seen=cost;
        if (!joined && c==end) { joined=true; join(cost); }
        for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {
            const int i=c%Side+dx,j=c/Side+dy;
            if ((!dx && !dy) || i<0 || j<0 || i>=Side || j>=Side) continue;
            const Cell& to=cells[j*Side+i];
            if (to.room<need) continue;
            // Rather with room to spare on both sides.
            offer(j*Side+i,cost+Step*(dx && dy ? 1.4142f : 1.f)/(pace*(to.street ? 1.f : to.lawn ? soft*(speedway::TurfGrip/.82f) : soft)*lerp(.5f,1.f,sat((to.room-need)/1.5f))),c);
        }
    }
    const float rest=astray ? (end>=0 ? cells[end].cost : Never) : 0.f;

    const auto clear=[&](V2 a,V2 b,float want) {
        const int steps=int(len(b-a)/1.5f)+1;
        for (int i=0;i<=steps;++i) if (const int c=index(lerp(a,b,float(i)/float(steps))); c<0 || cells[c].room<want) return false;
        return true;
    };
    Route best;
    const auto attempt=[&](V3 from,int c,float s0,int leg,V2 in) {
        Route trial;
        const auto add=[&](V3 p,int road) {
            if (!trial.line.empty() && len2((p-trial.line.back()).xy())<.25f) { trial.roads.back()=road; return; }
            trial.line.push_back(p);
            trial.roads.push_back(road);
        };
        for (int i=0;i<=leg;++i) add(line[i],0);
        add(from,-1);
        const int start=int(trial.line.size())-1;
        const float around=cells[c].room;
        std::vector<int> way;
        for (;c>=0;c=cells[c].next) way.push_back(c);
        const V3 finish=c==-1 ? goal : turnoffs[-2-c].p;
        // Pull the way straight round the corners it really goes round.
        V3 anchor=from;
        float tight=Ground::Far;
        for (int k=1;k<=int(way.size());++k) {
            const V3 next=k<int(way.size()) ? place(way[k]) : finish;
            tight=std::min(tight,cells[way[std::min(k,int(way.size())-1)]].room);
            if ((k==1 || !tracks.contains(way[k-1])) && clear(anchor.xy(),next.xy(),std::max(need-.2f,std::min(need+.8f,tight)-.4f))) continue;
            anchor=place(way[k-1]);
            tight=cells[way[k-1]].room;
            add(anchor,-1);
        }
        add(finish,0);
        if (c<-1) for (int i=turnoffs[-2-c].leg+1;i<int(line.size());++i) add(line[i],0);
        if (int(trial.line.size())<start+2) return;
        // Too fast to turn off here any more.
        const V2 out=unit((trial.line[start+1]-trial.line[start]).xy());
        if (speed*speed>25.f+cornered(limits,in,out,3.f)+1.7f*limits.braking*std::max(0.f,s0-.3f*speed)) return;
        // Between walls there is no room to come right round in one go.
        V2 later=trial.line[start+1].xy()-from.xy();
        for (int i=start+1;i+1<int(trial.line.size()) && len2(later)<100.f;++i) later=trial.line[i+1].xy()-from.xy();
        if (saving>=0 && dot(in,later)<0 && around<6.5f) return;
        const float seconds=journey(ground,trial,speed,limits,s.maxSpeed,soft);
        if (seconds<quickest) { quickest=seconds; best=std::move(trial); }
    };
    if (!street) {
        int c=-1;
        for (float y=-4;y<=4;y+=Step) for (float x=-4;x<=4;x+=Step)
            if (const int near=free(car.p+V3{x,y,0}); near>=0 && cells[near].cost+.05f*(std::abs(x)+std::abs(y))<(c<0 ? Never : cells[c].cost)) c=near;
        if (c>=0) attempt(car.p,c,0,-1,dir(car.yaw));
    } else {
        std::vector<int> promising;
        for (int k=0;k<int(turnoffs.size()) && turnoffs[k].s<200;++k) {
            const int c=free(turnoffs[k].p);
            if (c>=0 && cells[c].next>-2 && cells[c].cost<Never && rest+turnoffs[k].left-cells[c].cost>.5f*saving) promising.push_back(k);
        }
        const int stride=1+int(promising.size())/12;
        for (int i=int(promising.size())-1;i>=0;i-=stride) {
            const Turnoff& off=turnoffs[promising[i]];
            attempt(off.p,free(off.p),off.s,off.leg,unit((line[off.leg+1]-line[off.leg]).xy()));
        }
    }
    if (best.line.empty()) return false;
    plan=std::move(best);
    return true;
}

// What a street car is about to do: how far it rolls over the next few
// seconds, following its lane, its turn, its skid or its way back to the lane.
struct Movement {
    static constexpr float Tick=.2f;
    const TrafficCar* car=nullptr;
    std::array<float,34> travel{};
    float entry=1e6f; // Distance to the turn it has planned.

    Movement() = default;
    Movement(const City& city,const TrafficCar& c,const Traffic& traffic,const Vehicle& player,double time) : car(&c) {
        const Road& road=city.roads[c.road];
        const float sign=c.forward ? 1.f : -1.f,end=c.forward ? road.length() : 0.f;
        const bool loose=c.hold<0,turning=c.progress>0;
        if (!loose && !turning && c.next>=0 && c.arcLength>0)
            entry=std::max(0.f,sign*(end-c.s)-len(road.at(end)-c.start));
        // The nearest thing in its way, and how fast that is moving.
        float gap=1e6f,lead=0;
        const V2 f=dir(c.yaw);
        const auto follow=[&](float distance,float speed) {
            if (distance<gap) { gap=distance; lead=std::max(0.f,speed); }
        };
        const auto obstacle=[&](V3 p,V3 velocity,float length,float width) {
            const V3 d=p-c.p;
            const float ahead=dot(d.xy(),f)-c.halfLength()-length;
            if (std::abs(d.z)<1.6f && ahead>-1.f && std::abs(cross(f,d.xy()))<c.halfWidth()+width+.2f) follow(std::max(.1f,ahead),dot(velocity.xy(),f));
        };
        if (!loose) {
            const Spec& s=spec(player.model);
            obstacle(player.p,player.velocity,.5f*s.length,.5f*s.width);
            for (const TrafficCar& o:traffic.cars) if (&o!=&c && len2(o.p-c.p)<100.f*100.f) {
                if (o.hold>=0 && o.road==c.road && o.forward==c.forward && o.lane==c.lane && !turning) {
                    const float ahead=(o.s-c.s)*sign+o.progress*o.arcLength;
                    if (ahead>0) follow(ahead-c.halfLength()-o.halfLength(),o.speed);
                } else obstacle(o.p,o.velocity,o.halfLength(),o.halfWidth());
            }
            const float bar=entry-c.halfLength();
            const int node=c.forward ? road.b : road.a;
            if (c.node<0 && bar<.25f*c.speed*c.speed+3*c.speed+12 &&
                (c.braking || (city.nodes[node].signal && signalAt(city,node,c.road,time)!=Light::Green))) follow(bar,0);
        }
        float v=loose && c.arcLength<=0 ? len(c.velocity.xy()) : c.speed;
        for (std::size_t i=1;i<travel.size();++i) {
            float accel;
            if (loose) accel=c.arcLength<=0 ? -6.5f : v<std::abs(c.desired) ? 1.5f : 0.f;
            else {
                const float ratio=v/std::max(1.f,c.desired),room=2.f+std::max(0.f,1.5f*v+v*(v-lead)/3.46f);
                const float pressure=room/std::max(.1f,gap);
                accel=clamp(1.5f*(1-ratio*ratio*ratio*ratio-pressure*pressure),-4.f,1.5f);
            }
            const float next=std::max(0.f,v+accel*Tick),step=.5f*(v+next)*Tick;
            travel[i]=travel[i-1]+step;
            gap+=lead*Tick-step;
            v=next;
        }
    }
    float rolled(float t) const {
        const float u=clamp(t/Tick,0.f,float(travel.size())-1.001f);
        const int i=int(u);
        return lerp(travel[i],travel[i+1],u-float(i));
    }
    // Position after t seconds, and which way the car points by then.
    V3 at(const City& city,float t,V2& facing) const {
        const TrafficCar& c=*car;
        const float run=rolled(t);
        facing=dir(c.yaw);
        const auto curve=[&](float u) {
            const float k=std::min(u,1.f),r=1-k;
            const V3 along=(c.c1-c.start)*(3*r*r)+(c.c2-c.c1)*(6*r*k)+(c.end-c.c2)*(3*k*k);
            const float way=c.hold<0 && c.desired<0 ? -1.f : 1.f;
            facing=unit(along.xy(),facing*way)*way;
            const V3 p=c.start*(r*r*r)+c.c1*(3*r*r*k)+c.c2*(3*r*k*k)+c.end*(k*k*k)+unit(along)*(std::max(0.f,u-1)*c.arcLength);
            return c.hold<0 ? p+V3{facing*(.5f*c.chassis().wheelbase),0} : p;
        };
        if (c.hold<0) {
            if (c.arcLength>0) return curve(c.progress+run/c.arcLength);
            facing=dir(c.yaw+c.yawRate*std::min(t,.8f));
            return c.p+unit(c.velocity)*run;
        }
        if (c.progress>0) return curve(c.progress+run/std::max(1.f,c.arcLength));
        if (run>entry) return curve((run-entry)/std::max(1.f,c.arcLength));
        const Road& road=city.roads[c.road];
        const float sign=c.forward ? 1.f : -1.f,s=c.s+sign*run,on=clamp(s,0.f,road.length());
        const V3 along=road.tangent(on);
        facing=unit(along.xy(),facing)*sign;
        return road.surface(on,sign*c.laneOffset(road,t))+along*(s-on);
    }
};

// A vehicle that stands still close in front of the nose.
bool queued(const Traffic& traffic,const Vehicle& car,float reach) {
    const V2 f=dir(car.yaw);
    return std::any_of(traffic.cars.begin(),traffic.cars.end(),[&](const TrafficCar& other) {
        const V3 d=other.p-car.p;
        const float nose=dot(f,d.xy());
        return other.speed<1.f && std::abs(d.z)<2 && nose>0 && nose<.5f*spec(car.model).length+other.halfLength()+reach && std::abs(cross(f,d.xy()))<2.2f;
    });
}

// Bend the planned line through moving traffic. Look a few seconds ahead for
// a sideways path the tires can really follow past where every car will be,
// at the fastest pace that has one. Never commit to a gap without a way out:
// if nothing is open, slow down until something is, or stop behind it.
// Going straight for the player, the path is the way to them, not the route.
void threadTraffic(Game& game,Race::Rival& rival,const Limits& limits,float skill,float soft,float look,bool straightAtPlayer,V3 lineAim,V3& aim,float& limit,float& held,float dt) {
    constexpr int Steps=22,Cells=101,Drifts=13,Marks=44;
    constexpr float Tick=Movement::Tick,Cell=.2f;
    const City& city=*game.city;
    const std::vector<V3> none;
    const auto& line=straightAtPlayer ? none : rival.pursuit.line;
    const Vehicle& car=rival.car;
    const Spec& s=spec(car.model);
    if (straightAtPlayer) lineAim=aim;
    held=std::min(held+120.f*dt,200.f);
    // The view of the road is renewed 30 times a second. In between, hold the course and pace.
    float& swerve=rival.pursuit.distance;
    if (int(game.race.elapsed/dt+.5f)%4) {
        limit=std::min(limit,held*held);
        const V2 to=unit((aim-car.p).xy(),dir(car.yaw));
        if (swerve!=0) aim=(straightAtPlayer ? car.p+V3{to*look,0} : aim)+V3{right(to)*swerve,0};
        return;
    }
    swerve=0;
    const float speed=std::max(0.f,car.speed()),half=.5f*s.width+(s.bike ? .15f : 0.f);
    const int steps=int(lerp(11.f,float(Steps),skill)+.5f);
    const float vision=Tick*float(steps);
    const float reach=speed*vision+.5f*limits.pull(speed)*vision*vision;
    std::array<Movement,Traffic::Capacity> others;
    int count=0;
    for (const TrafficCar& other:game.traffic.cars) {
        const V3 d=other.p-car.p;
        const float range=len(d);
        if (other.road>=0 && range<reach+vision*other.speed+10.f && std::abs(d.z)<2.f+.08f*range && count<Traffic::Capacity)
            others[count++]=Movement(city,other,game.traffic,game.player,game.seconds);
    }
    if (!count) return;

    // The road ahead along the line.
    struct Mark {V3 p;V2 along;float bend,low,high,carry;bool kerb;};
    std::array<Mark,Marks> marks;
    const float gap=std::max(2.5f,reach/float(Marks-2));
    int cursor=rival.progress.next,road=car.road;
    V3 at=car.p;
    V2 along=straightAtPlayer ? unit((aim-car.p).xy(),dir(car.yaw)) : dir(car.yaw);
    if (!line.empty()) {
        at=chaseStation(line,cursor,car.p);
        if (cursor+1<int(line.size())) along=unit((line[cursor+1]-line[cursor]).xy(),along);
    }
    const float curb=half+.25f;
    for (int j=0;j<Marks;++j) {
        float bend=0;
        if (j) for (float left=gap;left>0;) {
            if (cursor+1>=int(line.size())) { at+=V3{along*left,0}; break; }
            const V3 span=line[cursor+1]-at;
            const float run=len(span);
            if (run>left) { at+=span*(left/run); break; }
            left-=run;
            at=line[++cursor];
            if (cursor+1<int(line.size())) {
                if (const float next=bendAt(line,cursor); std::abs(next)>std::abs(bend)) bend=next;
                along=unit((line[cursor+1]-at).xy(),along);
            }
        }
        const Hit hit=city.sample(at,road);
        road=hit.road;
        const float aside=cross(along,(at-hit.p).xy()),width=std::max(.2f,hit.halfWidth-curb);
        const bool straight=std::abs(dot(along,hit.tangent.xy()))>.8f;
        const float own=ownHalf(city.roads[road],hit.s),inner=own>0 ? 2*own-hit.halfWidth+.6f+curb : -width;
        marks[j]={at,along,bend,straight ? std::min(0.f,inner-aside) : -2.4f,straight ? std::max(0.f,width-aside) : 2.4f,
                  limits.carry(1.f/std::max(.0002f,std::abs(bend))),straight};
        // Off the streets there is room up to whatever stands nearest.
        if (const Ground::Spot* spot=hit.distance>hit.halfWidth ? game.race.ground->at(at.xy()) : nullptr; spot && std::abs(spot->z-at.z)<1.f) {
            marks[j].high=std::max(.2f,spot->room-curb-.6f);
            marks[j].low=-marks[j].high;
            marks[j].carry*=Ground::share(spot,soft);
            marks[j].kerb=true;
        }
    }
    // Stuck behind something that stands still, use the verge wherever the car fits.
    if (skill>0 && speed<4.f && queued(game.traffic,car,9.f)) {
        Vehicle probe=car;
        for (int j=0;j<Marks && float(j)*gap<22.f;++j) for (float way:{-1.f,1.f}) {
            float& edge=way<0 ? marks[j].low : marks[j].high;
            const V3 kerb=marks[j].p+V3{right(marks[j].along)*edge,0},out=kerb+V3{right(marks[j].along)*(way*2.6f),0};
            probe.p=out;
            probe.yaw=heading(marks[j].along);
            probe.yawRate=0;
            probe.velocity={};
            constrainVehicle(probe,city,kerb,dt);
            if (len2((probe.p-out).xy())<.01f) edge+=way*2.6f;
        }
    }
    for (int j=Marks-1;j>0;--j) marks[j-1].carry=std::min(marks[j-1].carry,marks[j].carry+1.6f*limits.braking*gap);

    const V2 side=right(marks[0].along);
    const float start=dot(side,(car.p-marks[0].p).xy()),drift=dot(side,car.velocity.xy());
    const float base=start-Cell*float(Cells/2);
    const float wish=clamp(dot(right(marks[std::min(Marks-1,int(look/gap+.5f))].along),(aim-lineAim).xy()),base+1.f,base+Cell*float(Cells)-1.f);

    // Where every car will be, once for all paces.
    struct Spot {V3 p;V2 facing;};
    std::array<std::array<Spot,Steps+1>,Traffic::Capacity> spots;
    for (int k=0;k<count;++k) for (int j=0;j<=steps;++j) spots[k][j].p=others[k].at(city,Tick*float(j),spots[k][j].facing);

    struct Layer {V3 p;V2 along;float s,speed,bend,low,high,lean;};
    std::array<Layer,Steps+1> layers;
    struct Block {float low,high;int layer;bool oncoming;};
    std::vector<Block> blocks;
    blocks.reserve(64);
    std::array<std::array<float,Cells>,Steps+1> toll;
    std::array<float,Steps+1> plan;
    // Somebody who stands still often has a queue behind them, and the way there goes past it at an angle.
    // The box around a car that stands askew is up to a metre wider than the car, so count only the part that is beside this one.
    const bool pass=straightAtPlayer && len2(game.player.velocity.xy())<1;
    const auto beside=[](V2 p,V2 nose,V2 flank,float reach,float& low,float& high) {
        const std::array<V2,4> corners{p+nose+flank,p+nose-flank,p-nose-flank,p-nose+flank};
        for (int i=0;i<4;++i) {
            const V2 a=corners[i],way=corners[(i+1)%4]-a;
            float from=0,to=1;
            if (std::abs(way.x)>.001f) {
                const float u=(-reach-a.x)/way.x,w=(reach-a.x)/way.x;
                from=std::max(from,std::min(u,w));
                to=std::min(to,std::max(u,w));
            } else if (std::abs(a.x)>reach) continue;
            if (from>to) continue;
            low=std::min({low,a.y+way.y*from,a.y+way.y*to});
            high=std::max({high,a.y+way.y*from,a.y+way.y*to});
        }
    };
    // Nor must one that is this close already pin it down.
    std::array<bool,Traffic::Capacity> tight{};
    for (int k=0;pass && k<count;++k) for (const V2 axis:{marks[0].along,dir(car.yaw)}) {
        const TrafficCar& other=*others[k].car;
        const V2 d=(spots[k][0].p-car.p).xy(),f=spots[k][0].facing,nose{dot(axis,f),cross(axis,f)};
        float low=1e6f,high=-1e6f;
        beside({dot(axis,d),cross(axis,d)},nose*other.halfLength(),right(nose)*other.halfWidth(),.5f*s.length+.4f,low,high);
        tight[k]=tight[k] || (low<half+.25f && high>-half-.25f);
    }
    int last=steps; // Nothing past the moment of catching the player from behind matters.
    const auto spare=[&](int j) {return lerp(.7f,.4f,skill)+.03f*float(j);};
    // Drive down the line at this pace, or at the present one until later, and mark what is in the way, and when.
    const float pace=std::sqrt(std::min(limit,held*held));
    const float leanLimit=s.bike ? std::tan(s.bikeLean) : 0.f;
    const auto forecast=[&](float wanted,float later=0) {
        float run=0,v=speed;
        for (int j=0;j<=steps;++j) {
            if (j) for (int part=0;part<4;++part) {
                const float top=std::min(Tick*(float(j-1)+.25f*float(part))<later ? pace : wanted,std::sqrt(marks[std::min(Marks-1,int(run/gap))].carry));
                v=v>top ? std::max(top,v-limits.braking*Tick*.25f) : std::min(top,v+limits.pull(v)*Tick*.25f);
                run+=v*Tick*.25f;
            }
            const float u=std::min(run/gap,float(Marks)-1.001f);
            const int m=int(u);
            const Mark &from=marks[m],&to=marks[m+1];
            const float t=u-float(m),load=s.bike ? clamp(v*v*to.bend/Gravity,-leanLimit,leanLimit) : 0.f;
            // A bike's shoulders hang well inside its wheels in a bend.
            layers[j]={lerp(from.p,to.p,t),unit(from.along*(1-t)+to.along*t,from.along),run,v,to.bend,
                       lerp(from.low,to.low,t),lerp(from.high,to.high,t),s.height*load/std::sqrt(1+load*load)};
            layers[j].low=std::min(0.f,layers[j].low+std::max(0.f,-layers[j].lean-.5f));
            layers[j].high=std::max(0.f,layers[j].high-std::max(0.f,layers[j].lean-.5f));
        }
        last=steps;
        if (straightAtPlayer && dot(game.player.velocity.xy(),marks[0].along)>-3.f) while (last>1 && layers[last].s+3.f>len(game.player.p+game.player.velocity*(Tick*float(last))-car.p)) --last;
        for (int j=0;j<=steps;++j) toll[j].fill(0);
        blocks.clear();
        for (int k=0;k<count;++k) {
            const TrafficCar& other=*others[k].car;
            for (int j=0;j<last;++j) {
                const Layer &here=layers[j],&then=layers[j+1];
                const V3 a=spots[k][j].p-here.p,b=spots[k][j+1].p-then.p;
                if (std::min(std::abs(a.z),std::abs(b.z))>2.5f) continue;
                const float a1=dot(here.along,a.xy()),b1=dot(then.along,b.xy());
                const float c=std::abs(dot(spots[k][j+1].facing,then.along)),q=std::sqrt(std::max(0.f,1-c*c));
                const float length=c*other.halfLength()+q*other.halfWidth()+.5f*s.length+.4f;
                if (std::min(a1,b1)>length || std::max(a1,b1)<-length) continue;
                const float a2=cross(here.along,a.xy()),b2=cross(then.along,b.xy());
                const float width=c*other.halfWidth()+q*other.halfLength()+half+.2f+.01f*float(j);
                // Only the part of this moment where the bodies overlap lengthwise.
                const bool oncoming=dot(spots[k][j].facing,here.along)<-.7f;
                const float slope=b1-a1;
                float from=0,to=1;
                if (std::abs(slope)>.01f) {
                    const float u=(-length-a1)/slope,w=(length-a1)/slope;
                    from=sat(std::min(u,w));
                    to=sat(std::max(u,w));
                }
                const float l=lerp(a2,b2,from),h=lerp(a2,b2,to);
                const float lean=std::abs(here.lean)>std::abs(then.lean) ? here.lean : then.lean;
                float low=std::min(l,h)-width-std::max(0.f,lean),high=std::max(l,h)+width+std::max(0.f,-lean);
                if (pass) {
                    const V2 f=spots[k][j+1].facing,nose=V2{dot(then.along,f),cross(then.along,f)};
                    float least=1e6f,most=-1e6f;
                    for (float u:{0.f,.25f,.5f,.75f,1.f}) beside({lerp(a1,b1,u),lerp(a2,b2,u)},nose*other.halfLength(),right(nose)*other.halfWidth(),.5f*s.length+.4f,least,most);
                    if (least>most) continue;
                    const float room=tight[k] ? half+.05f : half+.2f+.01f*float(j);
                    low=least-room-std::max(0.f,lean);
                    high=most+room+std::max(0.f,-lean);
                }
                if (from<.75f) blocks.push_back({low,high,j,oncoming});
                if (to>.25f) blocks.push_back({low,high,j+1,oncoming});
            }
        }
        for (const Block& block:blocks) {
            const float room=spare(block.layer);
            const int end=std::min(Cells-1,int(std::floor((block.high+room-base)/Cell)));
            for (int i=std::max(0,int(std::ceil((block.low-room-base)/Cell)));i<=end;++i) {
                const float x=base+Cell*float(i),near=std::max(block.low-x,x-block.high);
                toll[block.layer][i]+=near<0 ? 80.f-20.f*near : 5.f*(1-near/room)*(1-near/room);
            }
            // Everyone keeps right, so passing an oncoming car on its other side is asking for it.
            if (block.oncoming) for (int i=0;i<Cells && base+Cell*float(i)<block.low;++i) toll[block.layer][i]+=12.f;
        }
    };
    // Cheapest path over sideways position and sideways speed. Returns the
    // moment it first touches something, or one past the end if it is clear.
    const auto search=[&] {
        using Grid=std::array<std::array<float,Drifts>,Cells>;
        constexpr float Never=1e9f;
        std::array<Grid,2> cost;
        std::array<std::array<std::array<std::int8_t,Drifts>,Cells>,Steps+1> from;
        for (auto& row:cost[0]) row.fill(Never);
        const int still=Drifts/2;
        cost[0][Cells/2][std::clamp(still+int(std::lround(drift*Tick/Cell)),0,Drifts-1)]=0;
        int low=Cells/2,high=Cells/2;
        for (int j=1;j<=steps;++j) {
            const Grid& before=cost[(j-1)&1];
            Grid& now=cost[j&1];
            for (auto& row:now) row.fill(Never);
            const Layer& layer=layers[j];
            const float corner=.9f*limits.corner(layer.speed);
            const float used=layer.speed*layer.speed*std::abs(layer.bend)/corner;
            const float bite=.65f*corner*std::sqrt(std::max(.1f,1-used*used));
            // Steering at a crawl swings the nose only as fast as the car rolls.
            const int turn=std::clamp(int(std::min(bite,.25f*layer.speed*layer.speed)*Tick*Tick/Cell+.5f),layer.speed>1.f ? 1 : 0,3);
            const int fastest=std::clamp(int(lerp(.8f,.35f,smooth(3,9,layer.speed))*layer.speed*Tick/Cell+.5f),0,still);
            int lowest=Cells,highest=0;
            // Nothing past the kerb is worth a look, unless that is where the car already is.
            const int left=std::max(0,int((std::min(layer.low-.8f,start-.4f)-base)/Cell)),right=std::min(Cells-1,int((std::max(layer.high+.8f,start+.4f)-base)/Cell)+1);
            for (int i=low;i<=high;++i) for (int u=0;u<Drifts;++u) {
                const float so=before[i][u];
                if (so>=Never) continue;
                for (int d=-turn;d<=turn;++d) {
                    int w=u+d;
                    if (w<0 || w>=Drifts) continue;
                    if (std::abs(w-still)>fastest) { if (d || std::abs(u-still)<=fastest) continue; w=still+std::copysign(float(fastest),float(u-still)); }
                    const int k=i+w-still;
                    if (k<left || k>right) continue;
                    const float x=base+Cell*float(k),edge=std::max({0.f,layer.low-x,x-layer.high});
                    const float total=so+toll[j][k]+30.f*edge+.005f*(x-wish)*(x-wish)+.01f*float((w-still)*(w-still))+
                                      .03f*float(d*d)*(1+.15f*float(j));
                    if (total<now[k][w]) {
                        now[k][w]=total;
                        from[j][k][w]=std::int8_t(u);
                        lowest=std::min(lowest,k);
                        highest=std::max(highest,k);
                    }
                }
            }
            if (lowest>highest) { plan.fill(start); return 0; }
            low=lowest;
            high=highest;
        }
        int cell=Cells/2,sway=still;
        float best=Never;
        for (int i=low;i<=high;++i) for (int u=0;u<Drifts;++u) {
            const float total=cost[steps&1][i][u]+.1f*float((u-still)*(u-still));
            if (total<best) { best=total; cell=i; sway=u; }
        }
        if (best>=Never) { plan.fill(start); return 0; }
        for (int j=steps;j>=0;--j) {
            plan[j]=base+Cell*float(cell);
            if (j) { const int u=from[j][cell][sway]; cell-=sway-still; sway=u; }
        }
        // The curb counts too, once there has been time to steer back inside it.
        int first=steps+1;
        for (int j=last;j>4;--j) if (plan[j]<layers[j].low-.2f || plan[j]>layers[j].high+.2f) first=j;
        for (const Block& block:blocks)
            if (block.layer<first && plan[block.layer]>block.low && plan[block.layer]<block.high) first=block.layer;
        return first;
    };

    // Drive the plan with the same pursuit steering. A tight bend or a heavy
    // machine cuts or swings wide of what was planned.
    const auto rehearse=[&](bool kerbs) {
        constexpr float Dt=.1f;
        const float lag=s.bike ? .35f : .22f,lock=(s.bike ? .5f : .7f)/s.wheelbase;
        V2 p=car.p.xy(),f=unit(car.velocity.xy()*.5f+dir(car.yaw)*(1+.5f*speed));
        float turn=car.yawRate;
        int at=0;
        for (int i=1;i<=2*last;++i) {
            const int j=(i+1)/2;
            const float v=i&1 ? .5f*(layers[j-1].speed+layers[j].speed) : layers[j].speed;
            while (at+2<Marks && dot(p-marks[at+1].p.xy(),marks[at+1].along)>0) ++at;
            const float along=dot(p-marks[at].p.xy(),marks[at].along);
            const float sight=float(at)*gap+along+Limits::reach(v);
            const float u=clamp(sight/gap,0.f,float(Marks)-1.001f);
            const int m=int(u);
            int n=0;
            while (n+1<steps && layers[n+1].s<sight) ++n;
            const float side=lerp(plan[n],plan[n+1],sat((sight-layers[n].s)/std::max(.01f,layers[n+1].s-layers[n].s)));
            const V2 goal=lerp(marks[m].p,marks[m+1].p,u-float(m)).xy()+right(unit(marks[m].along*(1-u+float(m))+marks[m+1].along*(u-float(m))))*side;
            const V2 nose=unit(f+right(f)*(turn*Limits::Answer)),d=goal-p-f*(v*Limits::Answer)+nose*(.5f*s.wheelbase);
            const float most=std::min(lock*v,.9f*limits.corner(v)/std::max(1.f,v));
            turn+=(clamp(2*cross(nose,d)/std::max(1.f,len2(d))*v,-most,most)-turn)*Dt/(lag+Dt);
            const float swing=turn*Dt;
            f=unit(f+right(f)*swing);
            p+=f*(v*Dt);
            const Mark& mark=marks[at];
            const float off=cross(mark.along,p-mark.p.xy());
            if (kerbs && i>4 && mark.kerb && v>20.f && (off<std::min(mark.low-.3f,start-.2f) || off>std::max(mark.high+.3f,start+.2f))) return j;
            for (int k=0;k<count;++k) {
                const Spot &a=spots[k][j-1],&b=spots[k][j];
                const V3 q=i&1 ? (a.p+b.p)*.5f : b.p;
                const V2 e=q.xy()-p,g=b.facing;
                if (len2(e)>100.f || std::abs(q.z-layers[j].p.z)>2.5f) continue;
                const TrafficCar& other=*others[k].car;
                const float c=std::abs(dot(f,g)),w=std::sqrt(std::max(0.f,1-c*c)),l=.5f*s.length+(tight[k] ? .05f : .15f),h=half+(tight[k] ? .05f : .1f+.005f*std::max(0.f,v-15.f));
                if (std::abs(dot(e,f))<l+c*other.halfLength()+w*other.halfWidth() && std::abs(cross(f,e))<h+c*other.halfWidth()+w*other.halfLength() &&
                    std::abs(dot(e,g))<other.halfLength()+c*l+w*h && std::abs(cross(g,e))<other.halfWidth()+c*h+w*l) return j;
            }
        }
        return steps+1;
    };

    // Stand by a decision to slow down for a moment, so the pedals never flutter.
    const auto settle=[&] {limit=std::min(limit,held*held);};
    // Start from the pace that worked a moment ago.
    forecast(pace);
    // Leave the line alone unless something will be in the way of it.
    bool open=true;
    for (const Block& block:blocks) {
        const float x=lerp(start,wish,sat(layers[block.layer].s/look)),room=spare(block.layer);
        open=open && (x<block.low-room || x>block.high+room);
    }
    if (open) {
        for (int j=0;j<=steps;++j) plan[j]=lerp(start,wish,sat(layers[j].s/look));
        if (rehearse(false)>steps) { settle(); return; } // The line itself may use the kerbs, as on an empty road.
    }
    const auto attempt=[&] {return std::min(search(),rehearse(true));};
    int touch=attempt(),longest=touch;
    // Nothing is clear all the way: take what stays clear the longest, and brake.
    auto best=plan;
    auto bestLayers=layers;
    settle();
    // A car far down the road only calls for less throttle, a close one for the brakes.
    for (float ease:{1.3f,1.f,.8f,.6f,.35f,0.f}) {
        if (touch>steps) break;
        const float slower=ease*std::max(speed,10.f);
        if (slower>=pace) continue;
        forecast(slower);
        touch=attempt();
        if (touch>longest) { longest=touch; best=plan; bestLayers=layers; }
        // Stay on the gas while there is still time to brake in a moment. The better the driver, the later.
        if (touch>steps) {
            forecast(slower,lerp(1.2f,.3f,skill));
            if (attempt()>steps) break;
            plan=best;
            layers=bestLayers;
        }
        limit=std::min(limit,slower*slower);
        held=std::min(held,slower);
    }
    if (touch<=steps) {
        plan=best;
        layers=bestLayers;
    }
    int j=0;
    while (j+1<steps && layers[j+1].s<look) ++j;
    const float t=sat((look-layers[j].s)/std::max(.01f,layers[j+1].s-layers[j].s));
    const float across=lerp(plan[j],plan[j+1],t);
    // Straight at the player the aim is further off than the plan was made for, which steers too little.
    if (straightAtPlayer) aim=lerp(layers[j].p,layers[j+1].p,t)+V3{right(layers[j].along)*across,0};
    else aim+=V3{right(layers[j].along)*(across-wish),0};
    swerve=straightAtPlayer ? across : across-wish;
}

// The traffic near a vehicle that is feeling its way round at walking pace.
struct Neighbours {
    struct Other { Movement path; float ahead,beside; }; // Clearance to keep at the ends and at the sides.
    std::array<Other,24> cars;
    int count=0;
    const Game& game;
    const Spec& s;

    Neighbours(const Game& world,const Vehicle& car,float reach,float seconds,float ahead,float beside) : game(world),s(spec(car.model)) {
        for (const TrafficCar& other:game.traffic.cars) {
            const V3 d=other.p-car.p;
            if (other.road<0 || std::abs(d.z)>2.5f || len(d)>reach+seconds*other.speed || count==int(cars.size())) continue;
            cars[count]={Movement(*game.city,other,game.traffic,game.player,game.seconds),ahead,beside};
            // One that is this close already must not pin it down.
            if (meets(cars[count],car.p.xy(),dir(car.yaw),0)) cars[count].ahead=cars[count].beside=.05f;
            ++count;
        }
    }
    bool meets(const Other& o,V2 p,V2 f,float t) const {
        V2 g;
        const V2 e=o.path.at(*game.city,t,g).xy()-p;
        const TrafficCar& other=*o.path.car;
        const float c=std::abs(dot(f,g)),w=std::sqrt(std::max(0.f,1-c*c)),l=.5f*s.length+o.ahead,h=.5f*s.width+o.beside;
        return std::abs(dot(e,f))<l+c*other.halfLength()+w*other.halfWidth() && std::abs(cross(f,e))<h+c*other.halfWidth()+w*other.halfLength() &&
               std::abs(dot(e,g))<other.halfLength()+c*l+w*h && std::abs(cross(g,e))<other.halfWidth()+c*h+w*l;
    }
    bool blocked(V2 p,V2 f,float t) const {
        for (int i=0;i<count;++i) if (meets(cars[i],p,f,t)) return true;
        return false;
    }
};

// Turning round on the spot with the wheel on full lock, reversing where the street is too narrow.
struct Turnabout { float room=9,total=99; }; // Seconds until the first obstacle, and until it is done.
Turnabout turnabout(const Game& game,const Vehicle& car,float side,V2 back,float sight=9) {
    constexpr float Dt=.1f;
    const Spec& s=spec(car.model);
    const Neighbours near(game,car,18,4,.4f,.25f);
    Vehicle probe=car;
    V2 f=dir(car.yaw);
    float v=std::max(0.f,car.speed()),t=0,done=0,leg=0;
    int way=1,stuck=0;
    Turnabout result;
    while (t<sight) {
        t+=Dt;
        const float left=std::acos(clamp(dot(f,back),-1.f,1.f));
        const V2 was=f;
        if (way>0 && left<.35f) {
            f=unit(f+back*.4f);
            v+=7.f*Dt;
            if (done==0) done=t;
            if (t>done+.8f) { result.total=done; return result; }
        } else {
            const float top=way>0 ? 4.5f : 3.f;
            v=v>top ? std::max(top,v-5.f*Dt) : std::min(top,v+6.f*Dt);
            f=unit(f+right(f)*(side*std::min(s.bike ? 2.f : 1.4f,(s.bike ? .42f : .3f)*v)*Dt));
        }
        const V3 from=probe.p;
        const V3 next=from+V3{f*(v*Dt*float(way)),0};
        probe.p=next;
        probe.yaw=heading(f);
        probe.yawRate=0;
        probe.velocity={};
        // The carriageway itself is clear of walls and posts.
        const Hit hit=game.city->sample(next,probe.road);
        probe.road=hit.road;
        const float c=std::abs(dot(f,hit.tangent.xy())),reach=.5f*(s.width*c+s.length*std::sqrt(std::max(0.f,1-c*c)));
        if (!hit.valid() || hit.distance+reach>hit.halfWidth) constrainVehicle(probe,*game.city,from,Dt);
        leg+=v*Dt;
        const bool wall=len2((probe.p-next).xy())>.0025f;
        if (!wall && !near.blocked(probe.p.xy(),f,t) && !(way<0 && leg>4.f)) continue;
        if (result.room>8) result.room=t;
        if (sight<9) return result;
        stuck=leg<.5f ? stuck+1 : 0;
        if (stuck>1) return result;
        probe.p=from;
        f=was;
        way=-way;
        t+=v/8.f+.2f;
        v=leg=done=0;
    }
    return result;
}

// A walking rider steers by fork angle. At speed the same input asks for
// a share of the available lateral force, as in steerWheels.
float bikeTurnRadius(const Spec& s,float speed,float grip) {
    const float lock=radians(lerp(41.f,36.f,smooth(3.5f,7.f,speed)));
    return std::max(s.wheelbase/std::tan(lock),speed*speed/grip);
}

// Seconds until the nose meets traffic at town speed with the wheel held here.
// Tries the asked steering first, then easing off, and keeps the first that is clear.
float arcClear(const Game& game,const Vehicle& car,float grip,float enough,float& steer) {
    constexpr float Dt=.1f;
    const Spec& s=spec(car.model);
    const Neighbours near(game,car,9.f+1.5f*car.speed(),1.5f,.3f,.2f);
    float longest=0;
    const float v=std::max(2.f,car.speed()),rack=rackShare(s,game.tuning(),car.speed(),game.weather.wet,1);
    const float asked=steer,limit=s.bike ? lerp(1.f,rack,smooth(4.4f,9.f,v)) : rack;
    const float yaw=s.bike ? v/bikeTurnRadius(s,v,grip) : std::min(grip/v,.6f*v/s.wheelbase);
    for (float share:{1.f,.6f,.2f,-.3f,-1.f}) {
        V2 p=car.p.xy(),f=dir(car.yaw);
        const float want=clamp(asked*share/limit,-1.f,1.f)*yaw;
        float turn=car.yawRate,t=Dt;
        for (int part=0;part<1000 && t<enough;++part,t+=Dt) {
            turn+=(want-turn)*.4f;
            f=unit(f+right(f)*(turn*Dt));
            p+=f*(v*Dt);
            if (near.blocked(p,f,t)) break;
        }
        if (t>longest+.15f) { longest=t; steer=asked*share; }
        if (t>=enough) return 9;
    }
    return longest;
}

// Something close enough behind to reverse into.
bool blockedBehind(const City& city,const Traffic& traffic,const Vehicle& car,float dt) {
    const Spec& s=spec(car.model);
    const V2 f=dir(car.yaw);
    Vehicle probe=car;
    probe.p-=V3{f*(.4f+.35f*std::max(0.f,-car.speed())),0};
    const V3 there=probe.p;
    auto broken=traffic.broken;
    constrainVehicle(probe,city,car.p,dt,&broken);
    // Brushing along a rail is fine, backing into it is not.
    if (dot(f,(probe.p-there).xy())>.1f) return true;
    return std::any_of(traffic.cars.begin(),traffic.cars.end(),[&](const TrafficCar& other) {
        const V3 d=other.p-car.p;
        const float back=-dot(f,d.xy()),c=std::abs(dot(f,dir(other.yaw))),q=std::sqrt(std::max(0.f,1-c*c));
        return std::abs(d.z)<2 && back>0 && back<.5f*s.length+c*other.halfLength()+q*other.halfWidth()+.8f+.6f*std::max(0.f,-car.speed()) &&
               std::abs(cross(f,d.xy()))<.5f*s.width+c*other.halfWidth()+q*other.halfLength()+.15f;
    });
}

// Each level sets driving skill for ordinary cars and high-powered bikes.
// Negative skill means braking for every bend like a careful driver in town.
// The more a vehicle pulls compared to what it holds in a bend, the more whoever follows gains at every corner.
// So the levels feel the same in every vehicle, wild is what they master on a sport bike.
// The gas says how much of the engine they dare to use on the way out of a corner or off the line.
// The eye watches the road ahead and the player, the wits plan several streets on.
struct Rank { float craft,wild,gas,eye=1,wits=1,art=0; };
constexpr std::array<std::array<Rank,Race::levels.size()>,2> Ranks{{
    {{{-.2f,-.1f,.7f,0,0},{.15f,.2f,.75f,.5f,0},{.75f,.75f,.9f,1,0},{1,1,1},{1,1,1,1,1,.25f},{1,1,1,1,1,.5f},{1,1,1,1,1,.75f},{1,1,1,1,1,1}}}, // Fleeing.
    {{{-.2f,-.3f,.2f,0,0},{.3f,.25f,.6f,.5f,0},{.95f,.9f,.9f,1,0},{1,1,1},{1,1,1,1,1,.25f},{1,1,1,1,1,.5f},{1,1,1,1,1,.75f},{1,1,1,1,1,1}}}, // Hunting.
}};

// Each new opponent in an endless Chase gains half a level, up to full driving skill.
float levelOf(const Race& race,int before) {return std::min(float(Race::levels.size()-1),float(std::max(0,race.skill))+.5f*float(before));}
Rank ranked(float level,bool hunting) {
    const auto& table=Ranks[hunting];
    const std::size_t low=std::min(std::size_t(level),table.size()-2);
    const float t=level-float(low);
    const Rank &a=table[low],&b=table[low+1];
    return {lerp(a.craft,b.craft,t),lerp(a.wild,b.wild,t),lerp(a.gas,b.gas,t),lerp(a.eye,b.eye,t),lerp(a.wits,b.wits,t),lerp(a.art,b.art,t)};
}

constexpr float Dive=.9f; // Seconds before the touch from which a hunter keeps its foot down.

// Several hunters work together. The closest one stays on the player's tail, and each of the others makes for a crossing
// of its own that the player may come to next, along a road that neither the player nor another hunter is on.
std::optional<V3> cutOff(const Game& game,const Race::Rival& rival,const Hit& there,bool sure) {
    const City& city=*game.city;
    const Race& race=game.race;
    const Vehicle& player=game.player;
    const Vehicle& car=rival.car;
    const float pace=std::max(14.f,len(player.velocity.xy())),mine=std::max(28.f,car.speed());
    // Every way on from here with the time to each crossing. A driver rather goes straight on than turning off.
    struct Way {int road; bool along; float time,chance;};
    const V2 heads=len(player.velocity.xy())>4 ? player.velocity.xy() : dir(player.yaw);
    const Road& on=city.roads[there.road];
    const bool onward=on.oneWay || dot(there.tangent.xy(),heads)>=0;
    std::vector<Way> ways{{there.road,onward,(onward ? on.length()-there.s : there.s)/pace,1}};
    struct Crossing {V3 p; float score;};
    std::vector<Crossing> crossings;
    for (std::size_t i=0;i<ways.size() && ways.size()<128;++i) {
        const Way way=ways[i];
        const Road& road=city.roads[way.road];
        const int node=way.along ? road.b : road.a;
        const V2 ahead=-road.outwardAxis(node);
        const V3 p=way.along ? road.path.back() : road.path.front();
        std::vector<std::pair<int,float>> arms;
        float sum=0;
        for (const int arm:city.nodes[node].roads) {
            const Road& next=city.roads[arm];
            if (arm==way.road || (next.oneWay && next.a!=node)) continue;
            const float weight=1.2f+dot(ahead,next.outwardAxis(node));
            if (weight<.25f) continue;
            arms.push_back({arm,weight*weight});
            sum+=weight*weight;
        }
        const float off=len(p-car.p),early=way.time-1.3f*off/mine;
        // Whoever is there already turns toward the player instead.
        if ((sure ? way.chance>.4f && early>.5f : arms.size()>1 && early>-5) && way.time>1.5f && off>std::max(45.f,1.6f*mine)) {
            const V3 goal=rival.pursuit.line.empty() ? car.p : rival.pursuit.line.back();
            crossings.push_back({p,way.chance+.2f*clamp(early,-5.f,2.f)-.02f*way.time+(len2(goal-p)<30*30 ? .25f : 0.f)});
        }
        if (way.time<18) for (const auto& [arm,weight]:arms) {
            const bool out=city.roads[arm].a==node;
            ways.push_back({arm,out,way.time+city.roads[arm].length()/pace+(weight<1.4f ? 1.5f : 0.f),way.chance*weight/sum});
        }
    }
    std::sort(crossings.begin(),crossings.end(),[](const Crossing& a,const Crossing& b) {return a.score>b.score;});
    int asked=0;
    for (const Crossing& to:crossings) {
        const auto used=[&](const auto& near) {
            for (int i=0;i<race.pack;++i)
                if (const auto& other=race.rivals[i]; &other!=&rival && i!=race.foe && other.here && !other.pursuit.line.empty() && near(other.pursuit.line)) return true;
            return false;
        };
        if (used([&](const std::vector<V3>& line) {return len2(line.back()-to.p)<70*70;})) continue;
        if (++asked>3) break;
        const Route way=routeTo(city,car.p,car.yaw,to.p,car.speed());
        if (way.line.size()<2) continue;
        const auto along=[&](V3 p,float reach) {
            for (std::size_t k=1;k<way.line.size();++k) {
                const V3 a=way.line[k-1],span=way.line[k]-a;
                if (len2(a+span*sat(dot(p-a,span)/std::max(.01f,len2(span)))-p)<reach*reach) return true;
            }
            return false;
        };
        // Not past the player, which is the way of the one behind, and not after another hunter.
        if (along(player.p,20) || used([&](const std::vector<V3>& line) {return along(line[line.size()/2],15);})) continue;
        return to.p;
    }
    return {};
}

// The shortest way by any street, against the arrows as well: for whoever is so near that the legal way round is no chase.
Route anyWay(const City& city,const Hit& from,const Hit& to,float most,bool& against) {
    struct Stop {float run;int road;};
    std::unordered_map<int,Stop> known; // The nodes on the way, and the street that leads there.
    std::priority_queue<std::pair<float,int>,std::vector<std::pair<float,int>>,std::greater<>> open;
    const auto reach=[&](int node,float run,int road) {
        if (node<0 || !(run<=most)) return;
        const auto [at,fresh]=known.try_emplace(node,Stop{run,road});
        if (!fresh && at->second.run<=run) return;
        at->second={run,road};
        open.emplace(run,node);
    };
    const Road& start=city.roads[from.road];
    const Road& last=city.roads[to.road];
    reach(start.a,from.s,from.road);
    reach(start.b,start.length()-from.s,from.road);
    const bool same=from.road==to.road;
    float best=same ? std::abs(to.s-from.s) : most;
    int end=-1;
    for (int budget=100000;budget>0 && !open.empty();--budget) {
        const auto [run,node]=open.top();
        open.pop();
        if (run>=best) break;
        if (run>known.at(node).run) continue;
        if (last.a==node && run+to.s<best) { best=run+to.s; end=node; }
        if (last.b==node && run+last.length()-to.s<best) { best=run+last.length()-to.s; end=node; }
        for (const int arm:city.nodes[node].roads) if (const Road& road=city.roads[arm]; !city.apron(road))
            reach(road.a==node ? road.b : road.a,run+road.length(),arm);
    }
    Route route;
    if (end<0 && !same) return route;
    std::vector<std::pair<int,int>> legs; // From the last back to the first: the street and the node it leads to.
    for (int node=end;node>=0 && legs.size()<=known.size();) {
        const int id=known.at(node).road;
        const Road& road=city.roads[id];
        const float run=known.at(node).run;
        legs.emplace_back(id,node);
        const int before=road.a==node ? road.b : road.a;
        if (id==from.road && run<=(road.a==node ? from.s : road.length()-from.s)) break;
        node=before;
    }
    route.line.push_back(from.p);
    for (auto leg=legs.rbegin();leg!=legs.rend();++leg) {
        const Road& road=city.roads[leg->first];
        const float whole=road.length();
        const bool along=road.b==leg->second;
        against|=road.oneWay && !along;
        appendRouteSpan(route,road,leg==legs.rbegin() ? from.s : along ? 0.f : whole,along ? whole : 0.f);
    }
    const float in=end<0 ? from.s : last.a==end ? 0.f : last.length();
    against|=last.oneWay && to.s<in;
    appendRouteSpan(route,last,in,to.s);
    return route;
}

// Where another car will be this far down the road, as whoever follows it reads it: from the way it turns, from the side
// of the street it swings out to and from the brakes. Without a sign, or too fast for the turn, it goes straight on.
V3 bound(const City& city,const Hit& on,const Vehicle& car,V3 before,const Limits& limits,float far,float dt) {
    const V2 way=unit(car.velocity.xy());
    const float pace=len(car.velocity.xy()),slowing=clamp(-dot((car.velocity-before).xy(),way)/dt,0.f,14.f);
    int road=on.road;
    float s=on.s,run=0;
    bool along=dot(on.tangent.xy(),way)>=0;
    for (int leg=0;;++leg) {
        const Road& street=city.roads[road];
        const float left=along ? street.length()-s : s;
        if (run+left>=far || leg>8) return street.at(clamp(along ? s+far-run : s-far+run,0.f,street.length()));
        const int node=along ? street.b : street.a;
        const V2 in=-street.outwardAxis(node);
        const bool soon=leg==0 && left<2.5f*pace;
        const V2 to=soon ? rotate(in,clamp(wrapAngle(heading(way)-heading(in)),-.8f,.8f)+clamp(.8f*car.yawRate,-1.3f,1.3f)) : in;
        const float aside=soon ? cross(in,(car.p-on.p).xy())/std::max(1.f,on.halfWidth) : 0.f;
        float best=-9;
        int next=-1;
        for (const int arm:city.nodes[node].roads) {
            const Road& out=city.roads[arm];
            if (arm==road || city.apron(out) || (out.oneWay && out.a!=node)) continue;
            const V2 axis=out.outwardAxis(node);
            const float straight=dot(in,axis);
            const bool fork=straight>.8f; // Nobody swings out for the exit of an expressway.
            const float radius=9.f/std::max(.001f,1-std::sqrt(.5f*std::max(0.f,1+straight))); // The widest line through a turn like this.
            const bool late=!fork && pace*pace-2*limits.braking*(run+left)>1.2f*limits.carry(radius);
            const float fits=dot(to,axis)-(late ? 4.f : 0.f)-(soon ? slowing/14.f*std::max(0.f,straight)+(fork ? 0.f : .3f*aside*cross(in,axis)) : 0.f);
            if (straight>-.85f && fits>best) { best=fits; next=arm; }
        }
        if (next<0) return city.nodes[node].p;
        run+=left;
        road=next;
        along=city.roads[next].a==node;
        s=along ? 0.f : city.roads[next].length();
    }
}

void driveChase(Game& game,Race::Rival& rival,float dt) {
    Race& race=game.race;
    const City& city=*game.city;
    const Vehicle& player=game.player;
    const float wet=game.weather.wet;
    Vehicle& car=rival.car;
    const bool hunting=race.mode==Race::Mode::Escape;
    const float level=levelOf(race,hunting ? int(&rival-race.rivals.data()) : race.caught);
    const Rank rank=ranked(level,hunting);
    const Mind mind{rank.eye,rank.wits,rank.art};
    const Handling& tuning=game.tuning();
    const Spec& s=spec(car.model);
    const bool equipped=!everyday(s.model);
    const float skill=lerp(rank.craft,rank.wild,sat(driveLimit(s,tuning,50,wet)/cornerLimit(s,tuning,20,wet)-.5f));
    const float speed=std::max(0.f,car.speed());
    const V2 forward=dir(car.yaw);
    const V3 gap=player.p-car.p;
    const float range=len(gap);
    const Hit here=city.sample(car.p,car.road);
    if (!here.valid()) return;
    const Road& road=city.roads[here.road];
    Ground& ground=*race.ground;
    // Several hunters take turns to look around and to plan, one a step.
    const bool mine=int(std::lround(race.elapsed/FixedDt))%race.pack==int(&rival-race.rivals.data());
    if (mine) ground.learn(city,car.p.xy()+forward*48.f);
    // The player stands or creeps somewhere off the streets, maybe under a deck.
    const Hit refuge=city.sample(player.p,player.road);
    const bool below=refuge.groundZ>player.p.z+2;
    const bool waits=hunting && len2(player.velocity.xy())<64.f && (below || refuge.distance>refuge.halfWidth+2),parked=waits && range<150;
    const bool onStreet=here.distance<=here.halfWidth+1.f && std::abs(here.groundZ-car.p.z)<1.f;
    const float soft=lerp(.82f,.68f,wet)/lerp(1.f,WetGrip,wet); // Share of the grip of a street that open ground leaves.
    const float passage=.5f*s.width+.35f; // Room to pass between two things.
    // Share of the vehicle's measured limit that this driver dares to use.
    const float nerve=lerp(.3f,lerp(.86f,.97f,mind.art),skill);
    const Limits limits(s,tuning,speed,wet,nerve,lerp(.45f,lerp(.86f,.97f,mind.art),skill));
    const float full=std::max(1.f,limitsOf(s,tuning,wet).turning(speed)); // Right now.
    auto& route=rival.pursuit;
    auto& line=route.line;
    int& cursor=rival.progress.next;
    const auto leaves=[&](int i) {return i>=0 && i<int(route.roads.size()) && route.roads[i]<0;}; // The way from here leaves the streets.
    rival.reroute-=dt;
    // While hunting, rival.offset is the turn on the spot: 0 none, 1 slowing down for it,
    // +2 or -2 swinging round to that side.
    float& swing=rival.offset;
    // A bump from a street car adds how far it moved us, which is no wish to turn.
    swing=hunting ? clamp(std::round(swing),-2.f,2.f) : clamp(swing,-3.f,3.f);
    // No way round here: the street is full or too narrow, so take the next corner instead.
    bool jammed=false;
    if (hunting && std::abs(swing)>1.5f && rival.reroute<-7.f) {
        jammed=true;
        rival.stalled=swing=0;
    } else if (hunting && std::abs(swing)==1.f && rival.reroute<=0 && speed<9.f && !line.empty()) {
        const V2 back=unit((line[1]-line[0]).xy());
        jammed=std::min(turnabout(game,car,1,back).total,turnabout(game,car,-1,back).total)>6.f;
    }
    // A visible change of branch is stronger evidence than the old extrapolation.
    // React while there is still room to choose a lane at the split.
    const bool changedArm=hunting && range<150*mind.eye && !below && player.road!=game.previous.road
        && refuge.valid() && refuge.road==player.road && refuge.distance<refuge.halfWidth
        && dot(forward,gap.xy())>0 && (road.kind==Street::Express || road.kind==Street::Ramp);
    if (changedArm && !swing) rival.reroute=0;
    if (mine && rival.reroute<=0 && rival.stalled>=0 && !(hunting && std::abs(swing)>1.5f)) {
        const float cooldown=!hunting ? lerp(1.6f,.6f,skill) : jammed ? 2.5f : lerp(.94f,.36f,skill)+smooth(180,800,range);
        rival.reroute=jammed ? cooldown : lerp(cooldown,std::min(cooldown,lerp(.23f,.78f,smooth(130,550,range))),mind.eye);
        const Hit start=routeMatch(city,car.p,forward,here);
        V3 goal=player.p;
        if (hunting) {
            const bool tail=&rival==&race.rivals[race.foe];
            const float lead=std::min(range/35.f,lerp(.45f,1.65f,skill))*(tail ? 1.f : 1+.6f*float(&rival-race.rivals.data()));
            const bool street=refuge.valid() && !below && refuge.distance<refuge.halfWidth+1;
            // The one on the tail only leaves it for a crossing that the player will most likely come to, and later than it.
            const float runs=len(player.velocity.xy()); // Somebody who stands does not come to any crossing.
            const bool far=mind.art>0 && range>120.f && runs>8.f && range>2.5f*runs;
            const auto crossing=street && !waits && (tail ? far : range>70) ? cutOff(game,rival,refuge,tail) : std::nullopt;
            if (crossing) goal=*crossing;
            else if (street) {
                const Road& path=city.roads[refuge.road];
                goal=path.at(clamp(refuge.s+dot(player.velocity,refuge.tangent)*lead,0.f,path.length()));
                // The best plan their way through a corner past the player, so it ends out wide and with the foot down.
                if (tail && mind.art>0 && len2(player.velocity.xy())>64.f) goal=bound(city,refuge,player,game.previous.velocity,limits,std::max(len(goal-refuge.p),150*mind.art),dt);
            } else if (const V3 there=player.p+player.velocity*lead; ground.open(player.p,there,passage)) goal=there;
        }
        // Stay committed through the mouth of a turn. The new street can
        // be closer to the axle before the steering has unwound.
        const bool fork=(road.kind==Street::Ramp || road.kind==Street::Express) &&
                        std::min(here.s,road.length()-here.s)<Road::forkReach;
        // From the first touch of the brakes for a turn until it is behind us, too.
        float bend=0;
        bool braking=false;
        for (int i=cursor+1;(hunting || mind.art>0) && i+1<int(line.size()) && bend<speed*speed/limits.braking+20.f;++i) {
            bend+=len(line[i]-(i==cursor+1 ? car.p : line[i-1]));
            const float carried=limits.carry(1.f/std::max(.0001f,std::abs(bendAt(line,i))));
            if (carried<.8f*speed*speed && bend<20.f+1.35f*(speed*speed-carried)/(2*limits.braking)) braking=true;
        }
        // A guess where the player turns off is over once it went another way.
        bool fooled=false;
        if (hunting && mind.art>0 && refuge.valid() && !below && line.size()>1) {
            float nearest=1e9f;
            int by=0;
            for (int i=std::max(1,cursor);i<int(line.size());++i) {
                const V3 span=line[i]-line[i-1];
                const float off=len2(line[i-1]+span*sat(dot(player.p-line[i-1],span)/std::max(.01f,len2(span)))-player.p);
                if (off<nearest) { nearest=off; by=i; }
            }
            fooled=nearest>15*15 && by+1<int(line.size());
        }
        const bool committed=((!fooled && ((fork && !changedArm) || braking)) || std::abs(car.yawRate)>.32f) &&
                             !line.empty() && len2(line.back()-car.p)>120.f*120.f;
        const bool drifted=!line.empty() && len2(line[cursor]-car.p)>18.f*18.f;
        // A runner sticks with an exit until the plan runs short or the player cuts it off.
        float left=0;
        const float sight=limits.sight(speed);
        for (int i=cursor;i+1<int(line.size()) && left<sight+300*mind.wits;++i) left+=len(line[i+1]-line[i]);
        // Once on a short cut, see it through: from the footway another way to the same exit can lead through a wall.
        const bool crossing=std::any_of(route.roads.begin()+std::min(cursor,int(route.roads.size())),route.roads.end(),[](int id) {return id<0;});
        bool keep=!hunting && !drifted && left>=sight+300*mind.wits && !(range<150.f && dot(gap.xy(),forward)>0);
        // With somebody close behind, the best think their next turn over all the time.
        const auto at=std::ranges::find(route.nodes,car.road);
        const int next=line.empty() || route.nodes.empty() ? -1 : at==route.nodes.end() ? route.nodes.front() : at+1==route.nodes.end() ? -1 : *(at+1);
        const bool pressed=keep && next>=0 && mind.art>0 && dot(gap.xy(),forward)<0 && range<20.f+2.5f*len(player.velocity.xy());
        Route plan;
        if (!hunting && (!keep || pressed)) plan=escapeRoute(city,start,forward,speed,limits,player,skill,mind,equipped ? car.nitro : 0.f,std::max(0.f,race.headStart()-race.elapsed),next);
        if (pressed) keep=plan.nodes.empty() || plan.nodes.front()==next;
        if (!hunting) goal=keep ? line.back() : plan.line.back();
        const auto streets=keep ? route.nodes : plan.nodes;
        if (line.empty() || drifted || swing!=0 || (!committed && ((keep && !crossing) || (hunting && (range>60.f || changedArm)) || len2(goal-line.back())>25.f))) {
            // routeTo budgets for ordinary traffic: a second to react, then 5 m/s².
            // Ask with the speed whose budget is this driver's own braking distance.
            const float need=std::max(0.f,speed*speed-limits.carry(20.f))/(2*limits.braking)+.15f*speed;
            const float pace=hunting ? std::max(3.1f,std::sqrt(89.f+10.f*need)-5.f) : std::max(3.1f,.6f*speed);
            const V3 door=(waits || (hunting && below)) && !ground.trail.empty() ? ground.trail.front() : goal; // There the player left the streets.
            const auto ask=[&](V3 from,float yaw,float budget) {
                Route r=routeTo(city,from,yaw,door,budget);
                r.roads.assign(r.line.size(),0);
                return r;
            };
            if (hunting || keep) plan=ask(start.p,car.yaw,pace);
            plan.roads.assign(plan.line.size(),0);
            if (hunting) {
                // It turns off from any lane, so ask from the outer one as well.
                const auto time=[&](const Route& r) {return r.line.empty() ? 1e6f : journey(ground,r,speed,limits,s.maxSpeed,soft);};
                float ahead=time(plan);
                Route outer=ask(start.p+V3{right(forward)*(road.laneDivider()+.2f),0},car.yaw,pace);
                if (const float t=time(outer); t<ahead) { ahead=t; plan=std::move(outer); }
                swing=0;
                // Or turn round on the spot, when that is quicker than the way round.
                // A narrow street takes a reverse in the middle of it.
                const auto round=[&](Route way,float extra) {
                    if (way.line.size()<2) return;
                    const bool back=dot((way.line[1]-way.line[0]).xy(),forward)<0;
                    const float seconds=extra+(back ? speed/limits.braking+lerp(6.f,3.f,skill)+(road.halfWidth<3.6f ? 2.f : 0.f)+speed*speed/(2*limits.braking)/25.f+.5f+12.f*(1-skill)*(1-skill) : 0.f)+
                                        journey(ground,way,back ? 4.f : speed,limits,s.maxSpeed,soft);
                    if (seconds>=ahead) return;
                    ahead=seconds;
                    swing=back;
                    plan=std::move(way);
                };
                if (!jammed && range>12.f && skill>.4f) {
                    if (!road.oneWay && road.kind!=Street::Express && road.kind!=Street::Ramp) round(ask(start.p,car.yaw+Pi,0.f),0);
                    // Near the player no detour round a red light is worth it, and even the arrows count for little,
                    // or a wrong turn on the expressway would end the chase.
                    if (const Hit there=city.sample(door,player.road); range<500.f && there.valid()) {
                        bool against=false;
                        Route any=anyWay(city,here,there,1400.f,against);
                        any.roads.assign(any.line.size(),0);
                        round(std::move(any),std::max(against ? 2.f : 0.f,4.f*(1-mind.art)));
                    }
                }
            }
            // Fewer short cuts are worth it to a weaker driver.
            // Leave room for the corners of the car, and squeeze only where there is no other way to them.
            bool cut=false;
            if (swing==0 && plan.line.size()>1) for (float spare:{1.1f,.35f}) {
                if (cut || (spare<1 && onStreet && len2((goal-plan.line.back()).xy())<16.f)) break;
                cut=crossCountry(ground,car,limits,s,soft,onStreet,goal,parked || (hunting && below) ? -20.f : crossing ? 0.f : .3f+5.f*(1-skill)*(1-skill),spare,plan);
            }
            // To somebody who waits it goes from right here as well, in any direction.
            if (parked && !cut) {
                Route direct;
                direct.line={car.p};
                direct.roads={0};
                cut=crossCountry(ground,car,limits,s,soft,false,goal,-20.f,.35f,direct);
                if (cut) { plan=std::move(direct); swing=0; }
            }
            if (!plan.line.empty() && (!keep || cut)) {
                std::vector<V3> current;
                if (!line.empty() && !drifted) {
                    current.push_back(chaseStation(line,cursor,car.p));
                    current.insert(current.end(),line.begin()+cursor+1,line.end());
                }
                if (!hunting || swing==0) raceLine(city,ground,car,skill,current,plan);
                plan.distance=route.distance; // The swerve under way goes on.
                route=std::move(plan);
                route.nodes=streets;
                cursor=0;
            }
        }
    }

    const float look=Limits::reach(speed);
    const float preview=look+speed*speed/(2*limits.braking)+16.f;
    // Keep throttle fully open through the drivetrain's own rev and speed limiter.
    const float cruise=std::max(s.maxSpeed,speed)+4.f;
    float limit=cruise*cruise;
    const bool along=dot(here.tangent.xy(),forward)>=0;
    V3 aim=road.at(clamp(here.s+(along ? look : -look),0.f,road.length()));
    float distance=0,abreast=-1,nearest=20.f*20.f; // How far along the line the player is.
    V2 passes=forward;
    bool off=!onStreet; // Out on open ground, or about to be.
    // A hypercar can need more than 400 metres to stop. A fixed sample
    // count used to look like a dead end on a perfectly open straight.
    auto& bends=ground.bends;
    bends.clear();
    if (!line.empty()) {
        float sight=look; // Never past a gap that is hardly wider than the car before it is there.
        aim=chaseStation(line,cursor,car.p);
        V3 last=aim;
        for (int i=cursor+1;i<int(line.size()) && distance<preview;++i) {
            const V3 span=line[i]-last;
            const float step=len(span);
            if (distance<sight && step>.001f) aim=last+span*sat((sight-distance)/step);
            off|=distance<look && leaves(i-1);
            distance+=step;
            last=line[i];
            if (const float near=len2(last-player.p); near<nearest) { nearest=near; abreast=distance; passes=unit(span.xy(),passes); }
            // A new plan has a tiny kink where it joins the last one, and a hunter's ends at a guess of where the player
            // will be. Neither is a bend to brake for, so the faster it goes, the wider it looks.
            if (i+1>=int(line.size())-(hunting && !parked)) break;
            const float hold=leaves(i) ? ground.hold(line[i].xy(),soft) : 1.f;
            // Up to somebody who waits, go no faster than the gaps allow.
            const Ground::Spot* spot=parked && leaves(i) ? ground.at(line[i].xy()) : nullptr;
            const float careful=spot ? 2+2*spot->room : 1e3f;
            if (spot && spot->room<passage+.3f) sight=std::min(sight,std::max(1.2f*s.length,distance));
            const float bend=std::abs(bendAt(line,i,.25f*speed));
            bends.push_back({distance,std::min(careful*careful,hold*limits.carry(1.f/std::max(.0001f,bend))),hold});
        }
        // Work back from the furthest bend. Tires already busy cornering have less left to brake with.
        for (int i=int(bends.size())-1;i>=0;--i) {
            limit=std::min(limit,bends[i].y);
            const float used=sat(nerve*limit/bends[i].y);
            // Braking is over before the driver has to turn the wheel.
            const float lead=1.f+.3f*speed,run=std::max(0.f,bends[i].x-lead)-(i ? std::max(0.f,bends[i-1].x-lead) : 0.f);
            limit+=2*limits.braking*bends[i].z*std::sqrt(1-used*used)*run;
        }
    }

    // Nothing is planned beyond the end of the line, so never arrive there flat out.
    if (!hunting && !line.empty() && distance<preview) limit=std::min(limit,limits.carry(15.f)+2*limits.braking*distance);

    // Rolling past the end of the route, keep looking as far ahead as ever: an aim right under the nose is full lock.
    if (hunting && speed>8.f && line.size()>1 && distance<look)
        aim+=V3{unit((line.back()-line[line.size()-2]).xy(),forward)*(look-distance),0};
    // After running wide the line can still lead past the mouth of the next street. Steer into it.
    if (const Hit there=city.sample(aim,car.road); !off && line.size()>1 && there.valid() && (there.road!=car.road || here.distance<here.halfWidth)) {
        const float room=std::max(.3f,there.halfWidth-.5f*s.width-.4f);
        if (there.distance>room && there.distance<there.halfWidth+6) aim=there.p+(aim-there.p)*(room/there.distance);
    }
    const V3 lineAim=aim;
    // Halfway round a corner, only go as fast as still fits between here and the far kerb.
    if (!off && line.size()>1 && speed>6.f) {
        const Hit exit=city.sample(lineAim,car.road);
        const V2 heading=unit(car.velocity.xy(),forward),street=exit.tangent.xy()*(dot(exit.tangent.xy(),(lineAim-car.p).xy())<0 ? -1.f : 1.f);
        const float facing=dot(heading,street);
        if (exit.valid() && facing>.2f && facing<.97f) {
            const float wide=cross(street,heading)>0 ? 1.f : -1.f;
            const float room=exit.halfWidth-.5f*s.width-.3f-wide*cross(street,(car.p-exit.p).xy());
            // The nose swings wider than the middle of the car.
            const float nose=.25f*s.length*std::sqrt(1-facing*facing);
            limit=std::min(limit,std::max(25.f,.9f*full*(room-nose)/(1-facing)));
        }
        // Coming out of a wide road beside the mouth of a narrow one, leave time to get across to it.
        if (exit.valid() && exit.halfWidth<here.halfWidth-2) for (float d=2;d<std::min(look,500.f);d+=2) {
            const Hit edge=city.sample(car.p+V3{heading*d,0},here.road);
            const float over=edge.distance-edge.halfWidth+.5f*s.width+.4f;
            if (over<=0) continue;
            limit=std::min(limit,std::max(25.f,.6f*full*d*d/(2*over)));
            break;
        }
    }
    bool direct=false;

    // Brake for the actual closing speed before the last bend. A parked
    // player at the far end of a straight can be several lanes across.
    if (hunting && !line.empty() && distance<preview && len2(line.back()-player.p)<100.f*100.f) {
        const float pace=std::max(0.f,dot(player.velocity.xy(),forward))+9.f;
        if (abreast<0 || mind.art<=0) limit=std::min(limit,pace*pace+2*limits.braking*distance);
    }
    // Round the corner the player is on the way out already, and only as slow as they are along that way.
    if (hunting && mind.art>0 && abreast>=0) {
        const float pace=std::max(0.f,lerp(dot(player.velocity.xy(),forward),dot(player.velocity.xy(),passes),mind.art))+9.f;
        limit=std::min(limit,pace*pace+2*limits.braking*abreast);
    }
    // Wait beside a player parked where no way leads, instead of circling.
    const bool overland=line.size()>1 && leaves(int(line.size())-2);
    const bool hiding=parked && !overland && range>9 && (below || refuge.distance>refuge.halfWidth+4) && !line.empty() && len(line.back()-car.p)<14+refuge.halfWidth;
    if (hiding) { swing=rival.blocked=0; rival.stalled=std::max(0.f,rival.stalled); limit=0; }
    else if (parked && overland) rival.blocked=std::max(0.f,rival.blocked-(car.speed()>1 ? 1.2f : .6f)*dt); // Nobody gets away while it tries a narrow way again.
    // The player can stop or turn where the street ends. Be ready to do the same.
    if (hunting && !overland && line.size()>1 && distance<preview) {
        const V2 way=unit((line.back()-line[line.size()-2]).xy(),forward);
        const Hit end=city.sample(line.back(),car.road);
        const float run=distance+straightOn(city,end.road,end.s,dot(way,end.tangent.xy())>=0,preview-distance);
        const float radius=lerp(9.f,std::max(9.f,2*(end.halfWidth-1.5f)/.293f),mind.art); // The widest turn there.
        if (run<preview) limit=std::min(limit,limits.carry(radius)+2*limits.braking*std::max(0.f,run-.3f*speed));
    }
    // Nobody can catch a player who has wrecked until the flashing is over. Follow at a distance, so that the chase goes on with a gap.
    const float apart=20.f+.5f*len(player.velocity.xy());
    const bool spared=hunting && player.wreck.safe(),waiting=spared && range<apart+10.f;
    if (spared) {
        const float pace=std::max(0.f,dot(player.velocity.xy(),unit(gap.xy(),forward)));
        limit=std::min(limit,pace*pace+2*limits.braking*std::max(0.f,range-apart));
        if (waiting) rival.blocked=0; // It stands there on purpose.
    }
    const bool jam=hunting && speed<4.f && range>7.f && queued(game.traffic,car,9.f);
    const bool nearby=range<48 && std::abs(gap.z)<2.f+.09f*range;
    const bool same=nearby && here.road==player.road;
    const bool close=hunting && !spared && nearby && (same || distance<range+5.f || range<10.f);
    // Shot past somebody who hardly moves: straight back at them is quicker than turning round.
    const bool backing=mind.art>0 && std::abs(swing)<1.5f && close && speed<12.f && range<20+25*mind.art && len2(player.velocity.xy())<36.f && dot(gap.xy(),forward)<-.93f*range;
    if (backing) swing=0;
    const bool behind=!hiding && !(hunting && std::abs(swing)>1.5f) && close && (backing || (range<20 && dot(gap.xy(),forward)<-.45f*range));
    if (close) {
        const float closing=dot((car.velocity-player.velocity).xy(),unit(gap.xy()));
        // Estimate time to bumper contact from closing speed, keeping the same short horizon.
        const float lead=lerp(std::min(.55f,range/std::max(10.f,speed))*lerp(.45f,.95f,skill),
                              clamp((range-.5f*(s.length+spec(player.model).length))/std::max(1.f,closing),0.f,.55f),mind.eye);
        V3 intercept=player.p+player.velocity*lead;
        if (mind.eye>0) {
            // Follow a bend only as far as the change in travel direction agrees with the body's turn.
            const V2 sideways=right(unit(player.velocity.xy()));
            const float across=dot(sideways,(player.velocity-game.previous.velocity).xy())/dt;
            const float turn=clamp(player.yawRate*len(player.velocity.xy()),-full,full);
            const float bend=clamp(across,std::min(0.f,turn),std::max(0.f,turn));
            intercept+=V3{sideways*(.5f*mind.eye*bend*lead*lead),0};
        }
        // On its bumper at speed, look past the player instead of twitching at a point under the nose.
        if (const float near=look-len((intercept-car.p).xy()); near>0 && speed>12.f && dot(player.velocity.xy(),forward)>.7f*speed)
            intercept+=unit(lerp(player.velocity,car.velocity,mind.eye))*near;
        // Don't lunge across the footway at a corner.
        const V3 middle=(car.p+intercept)*.5f;
        const Hit verge=city.sample(middle,car.road);
        // Nor through what stands round a parked player.
        const bool paved=(!(parked && overland) && (range<9.f || verge.distance<verge.halfWidth-.5f*s.width)) || ground.open(car.p,intercept,passage);
        // Too fast to turn that sharply: stay on the street and brake for the corner.
        const V2 to=(intercept-car.p).xy();
        const bool reachable=2*std::abs(cross(unit(car.velocity.xy(),forward),to))*speed*speed<full*len2(to);
        // In a jam, first find a way past the cars.
        direct=paved && reachable && range<26.f+14*mind.wits && !jam;
        // The first touch ends the chase, so nobody brakes for the next corner right before it. A miss runs wide.
        // The best see it coming when the player has to brake for a corner.
        const float dive=Dive*lerp(.3f,1.f,skill)*(1+.4f*mind.wits);
        const float slowing=mind.wits*clamp(-dot((player.velocity-game.previous.velocity).xy(),unit(gap.xy()))/dt,0.f,14.f);
        // Nor do they let themselves be lured past a corner: what they cannot reach before it, they brake for.
        const float touch=speed*std::max(0.f,range-4.f)/std::max(1.f,closing+.5f*slowing*dive);
        const bool lured=mind.art>0 && std::any_of(bends.begin(),bends.end(),[&](V3 b) {return b.x<touch+10.f && b.y<lerp(.1f,.6f,mind.art)*speed*speed;});
        if (direct && !lured && range-4.f<dive*(closing+.5f*slowing*dive)) limit=cruise*cruise;
        aim=behind ? player.p : lerp(aim,intercept,paved && reachable && (direct || range>=26.f) ? smooth(45.f,8.f,range) : 0.f);
    } else if (!hunting) {
        float dodge=0;
        const bool following=mind.eye>0 && range<48*mind.eye && nearby && refuge.valid() && dot(player.velocity.xy(),forward)>0
            && std::abs(dot(here.tangent.xy(),refuge.tangent.xy()))>.98f && std::abs(cross(forward,gap.xy()))<here.halfWidth;
        if ((same || following) && !off && dot(forward,gap.xy())<0) {
            const V2 relative=(player.velocity-car.velocity).xy();
            const float soon=mind.eye*clamp((range-s.length)/std::max(1.f,dot(forward,relative)),0.f,.38f);
            const float side=cross(forward,gap.xy()+relative*soon)>0 ? -1.f : 1.f;
            const float room=std::min(2.6f,road.halfWidth-s.width*.5f-.65f);
            // Only a player on the move is worth dodging, and never into the kerb.
            const float across=dot(right(forward),(aim-here.p).xy());
            dodge=side*clamp(std::min(room-side*across,ownHalf(road,here.s)>0 && side<0 ? across-.5f*s.width-1.4f : room),0.f,room)*smooth(48,8,range)*smooth(5,15,player.speed())*std::max(0.f,skill);
        }
        rival.offset=approach(rival.offset,dodge,dt*lerp(2.8f,4.f,mind.eye));
        aim+=V3{right(forward)*rival.offset,0};
    }

    if (hunting && line.size()<2) swing=0;
    const bool turning=hunting && swing!=0;
    // Rolling across a side street, straight on is still where the nose points.
    const V2 ahead=std::abs(dot(here.tangent.xy(),forward))>.6f ? here.tangent.xy()*(along ? 1.f : -1.f) : forward;
    float room=9;
    if (turning) {
        const float entry=s.bike ? 6.f : 7.5f;
        // Slow down in lane until one side is free the whole way round.
        aim=car.p+V3{ahead*look,0};
        limit=std::min(limit,entry*entry);
        direct=true;
        // Looking all the way round costs too much to do on every tick.
        const bool beat=int(race.elapsed*15)!=int((race.elapsed-dt)*15);
        if (std::abs(swing)<1.5f && speed<entry+1.f && beat) {
            const float lean=here.offset>0 == along ? -1.f : 1.f; // More road on this side.
            const float wide=turnabout(game,car,lean,-ahead).total,tight=turnabout(game,car,-lean,-ahead).total;
            if (std::min(wide,tight)<6.f) {
                swing=wide<tight+.3f ? 2*lean : -2*lean;
                route.line={car.p,car.p-V3{ahead*50,0}};
                route.roads.assign(2,here.road);
                route.distance=-1;
                cursor=0;
                rival.reroute=0;
            }
        }
        if (std::abs(swing)>1.5f) {
            route.distance-=dt;
            if (beat || route.distance<0) route.distance=turnabout(game,car,swing>0 ? 1.f : -1.f,unit((line.back()-line.front()).xy()),2.f).room;
            room=route.distance;
        }
    }
    // Still rolling after the player slipped past: stop, but not into a car.
    const bool stopping=behind && speed>2.5f && !turning;
    if (stopping) { aim=car.p+V3{ahead*look,0}; limit=1; direct=true; }
    if ((!behind || stopping) && !(turning && std::abs(swing)>1.5f)) threadTraffic(game,rival,limits,skill,soft,look,direct,lineAim,aim,limit,rival.pace,dt);

    // Behind another hunter hang back a little and look past it.
    for (int i=0;hunting && i<race.pack;++i) {
        const Vehicle& other=race.rivals[i].car;
        const V3 way=other.p-car.p;
        const float front=dot(way.xy(),forward),aside=cross(forward,way.xy());
        if (&other==&car || !race.rivals[i].here || front<=0 || front>6+.6f*speed || std::abs(aside)>2.4f || std::abs(way.z)>2) continue;
        const float pace=std::max(0.f,dot(other.velocity.xy(),forward));
        limit=std::min(limit,pace*pace+2*limits.braking*std::max(0.f,front-s.length-1.5f));
        aim+=V3{right(forward)*std::copysign(2.4f-std::abs(aside),-aside),0};
    }

    // A blocked nose needs room to turn. Back out under power, then ask
    // the graph for a fresh approach once the car can pull away again. If
    // something blocks the way back to a player behind, drive off and turn.
    const bool wedged=turning && std::abs(swing)>1.5f && room<1.f;
    if (rival.stalled<0) {
        rival.stalled=turning && room>3.f ? 0.f : std::min(0.f,rival.stalled+dt);
        // Halfway through a turn on the spot, carry on round. Otherwise plan afresh.
        if (rival.stalled==0 && !turning) { route={}; cursor=0; rival.reroute=0; }
    } else if (hiding || waiting) rival.stalled=0;
    else if (std::abs(car.speed())<.6f || (wedged && std::abs(car.yawRate)<.2f)) {
        rival.stalled+=dt;
        if (rival.stalled>(wedged ? .1f : hunting ? lerp(1.3f,.5f,skill) : 1.3f)) {
            // Whatever holds it up out here is on no map, so go another way.
            if (off && !queued(game.traffic,car,3.f)) ground.bar(car.p.xy()+forward*(.5f*s.length+.6f));
            // Steering round a car that stands still takes a longer run at it.
            // Stuck in the same place again, a longer way back gives the next plan something to work with.
            const bool again=mind.wits>0 && len2(ground.stuck-car.p)<20*20;
            ground.stuck=car.p;
            rival.stalled=again ? -4.f : queued(game.traffic,car,3.f) ? -3.f : s.bike ? -2.5f : -1.5f;
        }
    } else rival.stalled=0;
    // Never back into a car. Pull forward again instead, or wait for a way out.
    const bool boxed=behind!=(rival.stalled<0) && blockedBehind(city,game.traffic,car,dt);
    if (boxed) rival.stalled=behind ? -1.5f : 0.f;
    const bool reverse=behind!=(rival.stalled<0);
    if (reverse!=(car.gear<0) && std::abs(car.speed())<.3f) {
        car.gear=reverse ? -1 : 1;
        car.shiftTime=0;
    }
    // An aim point that is already beside or behind at speed is stale. Slow down in lane, never yank the wheel.
    if (!reverse && speed>12.f && dot(unit((aim-car.p).xy()),forward)<.55f) {
        aim=car.p+V3{ahead*look,0};
        limit=std::min(limit,25.f);
    }
    // Rear-axle pursuit. At speed the steering input requests lateral
    // acceleration, while at walking pace it sets the front wheel angle.
    const V2 delta=(aim-car.p).xy();
    // Grip takes a moment to build, so steer from where the car will be by then.
    const float settle=Limits::Answer*smooth(3,9,speed),swung=car.yawRate*settle;
    const V2 axle=delta-car.velocity.xy()*settle+dir(car.yaw+swung)*(.5f*s.wheelbase);
    // Tires slip a little in a fast bend, so aim from where the car is going.
    const float slip=clamp(std::atan2(cross(forward,car.velocity.xy()),std::max(1.f,speed)),-.06f,.06f)*smooth(8,16,speed);
    const float curvature=2*cross(dir(car.yaw+slip+swung),axle)/std::max(1.f,len2(axle));
    // Undo each vehicle's own steering response, so the wheel asks for the
    // cornering force the line needs and no more.
    const float force=std::min(1.f,std::abs(curvature)*speed*speed/full);
    const float turn=rackShare(s,tuning,speed,wet,force*full/std::max(1.f,cornerLimit(s,tuning,speed,wet)));
    float steer=s.bike ? lerp(clamp(curvature*bikeTurnRadius(s,speed,full),-1.f,1.f),std::copysign(turn,curvature),smooth(4.4f,9.f,speed))
                       : lerp(std::atan(s.wheelbase*curvature)/.63f,std::copysign(turn,curvature),smooth(5,14,speed));
    if (dot(unit(delta),forward)<.55f) {
        limit=std::min(limit,25.f);
        steer=std::copysign(1.f,cross(forward,delta));
    }
    if (reverse && !stopping) steer=rival.stalled>=0 ? 2*s.wheelbase*cross(forward,delta)/std::max(1.f,len2(delta)) : -steer;
    Controls input{};
    if (turning && std::abs(swing)>1.5f && reverse) {
        // The middle leg of a three-point turn keeps the nose coming round.
        steer=-std::copysign(1.f,swing);
    } else if (turning && std::abs(swing)>1.5f) {
        const V2 back=unit((line.back()-line.front()).xy());
        const float left=std::acos(clamp(dot(forward,back),-1.f,1.f));
        steer=std::copysign(1.f,swing);
        limit=room<.35f+.1f*speed ? 0.f : 25.f;
        input.handbrake=left>1.2f && speed>3.5f && limit>0;
        if (left<.5f) { swing=0; route={}; cursor=0; rival.reroute=0; }
    }
    if (!reverse && !(turning && std::abs(swing)>1.5f) && speed<14.f) {
        const float stop=.35f+speed/(1.4f*limits.braking); // Time to cover the stopping distance.
        if (arcClear(game,car,full,stop,steer)<stop) limit=0;
    }
    const float error=reverse ? (backing ? std::max(4.f,std::min(12.f,.6f*range)) : behind ? 4.f : lerp(4.f,9.f,mind.wits))+car.speed() : std::sqrt(limit)-speed;
    input.steer=clamp(steer,-1.f,1.f);
    if (reverse!=(car.gear<0)) input.brake=1;
    else {
        // Tires busy cornering have less left to pull with.
        input.throttle=input.handbrake ? 0.f : std::min(sat(.28f*error),std::max(.25f,std::sqrt(1-force*force)*lerp(std::min(1.f,full/std::max(1.f,limits.pull(speed))),1.f,rank.gas)));
        input.brake=sat(-.38f*error);
    }
    // The first press releases the parking brake. Count the time off the gas
    // from the countdown and judge the press against this driver's own GO.
    if (equipped && !race.event && car.parking && input.throttle>.5f) {
        const float go=hunting ? race.headStart() : 0.f;
        car.nitro=std::min(1.f,car.nitro+startNitro(race.elapsed-go));
    }
    // Nitro where the way stays open for a while. The better the driver, the less it waits for a full bottle.
    const bool charged=car.nitro>=lerp(range<50.f ? .1f : lerp(1.f,.3f,skill),NitroMinimum,mind.eye);
    input.nitro=equipped && !reverse && input.throttle>.95f && std::abs(input.steer)<.35f &&
                (limit>=cruise*cruise || error>(car.burn>0 ? 4.f : 14.f)) && (car.burn>0 || charged);
    const V3 from=car.p;
    integrateVehicle(car,input,city,dt,wet,tuning);
    constrainVehicle(car,city,from,dt,&game.traffic.broken); // Light things break for them as well.
    rival.speed=len(car.velocity.xy());
    rival.progress.distance+=len(car.p-from);
}

} // namespace

float straightOn(const City& city,int road,float s,bool along,float most,Spawn* end,const Course* fenced) {
    float run=along ? city.roads[road].length()-s : s;
    for (int leg=0;run<most;++leg) {
        const int from=road,node=along ? city.roads[from].b : city.roads[from].a;
        const V2 way=-city.roads[from].outwardAxis(node);
        float straight=.8f;
        road=-1;
        for (int arm:city.nodes[node].roads) if (arm!=from && !(city.roads[arm].oneWay && city.roads[arm].a!=node) && !(fenced && fenced->leaves(node,arm)))
            if (const float t=dot(way,city.roads[arm].outwardAxis(node)); t>straight) { straight=t; road=arm; }
        if (road<0 || leg>400) return run;
        along=city.roads[road].a==node;
        run+=city.roads[road].length();
    }
    if (end) *end=laneSpawn(city,road,along ? city.roads[road].length()-(run-most) : run-most,along);
    return most;
}

float Race::usualHead() const {
    if (event) return FriendHead;
    return duration>0 && duration<Endless ? float(minutes[duration]) : 1.25f;
}

void Game::advanceChase(Race::Rival& rival,float dt) {
    if (!city || !race.active || !race.tag() || race.ending() || dt<=0) return;
    if (!race.ground) race.ground=std::make_shared<Ground>();
    if (race.mode==Race::Mode::Escape) race.ground->follow(*city,player);
    if (race.elapsed<rival.reaction) return;
    driveChase(*this,rival,dt);
}

} // namespace night

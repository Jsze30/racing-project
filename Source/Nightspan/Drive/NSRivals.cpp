#include "NSGame.h"

namespace night {
namespace {

// Keep the grid on the approach to the line. Only circuits repeat.
float station(const Course& course,float distance) {
    if (course.circuit && distance>=course.length()) return std::fmod(distance,course.length());
    return distance;
}

Hit axisAt(const City& city,const Course& course,float distance) {
    const float s=station(course,distance);
    if (s<=course.length()) return course.at(s);

    // Beyond a sprint stripe keep rolling on the last stretch of road.
    Hit axis=course.at(course.length());
    const float extra=s-course.length();
    const Hit end=city.sample(axis.p,axis.road);
    if (end.valid()) {
        const Road& road=city.roads[end.road];
        const float sign=dot(end.tangent,axis.tangent)<0 ? -1.f : 1.f;
        const float along=end.s+sign*extra;
        const float here=clamp(along,0.f,road.length());
        axis.p+=road.at(here)-road.at(end.s);
        axis.tangent=road.tangent(here)*sign;
        axis.p+=axis.tangent*std::abs(along-here);
    } else axis.p+=axis.tangent*extra;
    return axis;
}

float room(const Hit& axis,const Spec& s) {
    return std::max(0.f,axis.halfWidth-.5f*s.width-.32f);
}

// The quickest line one vehicle wide, shared by the whole grid. Uniform
// stations keep the look-ahead cheap.
struct Groove {
    static constexpr float Step=2.f;
    struct Point {
        V3 axis;
        V2 side;
        float low,high; // Usable road for the vehicle's center, short of the inside of a tight bend.
        float offset,turn,bend,run; // Signed curvature of the axis and of the line, then metres driven.
    };
    std::vector<Point> points;
    const V3* source=nullptr;
    float length=0,step=Step;
    bool bike=false,circuit=false;

    int index(int i) const {
        const int n=int(points.size())-1;
        return circuit ? (i%n+n)%n : std::clamp(i,0,n);
    }
    // The grid behind the stripe lines up with the first metre of the lap.
    float cell(float s,int& i) const {
        if (circuit && s>=length) s=std::fmod(s,length);
        const float x=clamp(s/step,0.f,float(points.size()-1)-.001f);
        i=int(x);
        return x-float(i);
    }
    float offset(float s) const {
        int i;
        const float t=cell(s,i);
        const float a=points[index(i-1)].offset,b=points[i].offset,c=points[index(i+1)].offset,d=points[index(i+2)].offset;
        return b+.5f*t*(c-a+t*(2*a-5*b+4*c-d+t*(3*(b-c)+d-a)));
    }
    float run(float s) const {
        if (s<0) return s;
        int i;
        const float t=cell(s,i);
        const float laps=circuit ? std::floor(s/length) : 0.f;
        return laps*points.back().run+lerp(points[i].run,points[i+1].run,t)+(circuit ? 0.f : std::max(0.f,s-length));
    }
    void build(const Course& course,bool rider) {
        source=course.route.line.data();
        length=course.length();
        bike=rider;
        circuit=course.circuit;
        const int n=std::max(8,int(length/Step));
        step=length/float(n);
        points.assign(n+1,{});
        for (int i=0;i<=n;++i) {
            const Hit axis=course.at(std::min(length,float(i)*step));
            const float room=std::max(0.f,axis.halfWidth-(bike ? .82f : 1.38f));
            points[i]={axis.p,right(unit(axis.tangent.xy())),-room,room,0,0,0,0};
        }
        const auto curvature=[&](int i,float scale) {
            const auto at=[&](int j) {const Point& p=points[index(j)];return p.axis.xy()+p.side*(p.offset*scale);};
            const V2 a=at(i)-at(i-1),b=at(i+1)-at(i);
            return 2.f*cross(a,b)/std::max(.01f,len(a)*len(b)*len(a+b));
        };
        for (int i=0;i<=n;++i) points[i].turn=curvature(i,0);
        for (int i=0;i<=n;++i) for (int j=-2;j<=2;++j) {
            const float turn=points[index(i+j)].turn;
            if (turn>.02f) points[i].high=std::min(points[i].high,.55f/turn);
            if (turn<-.02f) points[i].low=std::max(points[i].low,.55f/turn);
        }
        // Funnel early into a narrow street instead of at its mouth.
        const float taper=.11f*step;
        for (int lap=0;lap<2;++lap) {
            for (int i=n-1;i>=0;--i) {
                points[i].high=std::min(points[i].high,points[i+1].high+taper);
                points[i].low=std::max(points[i].low,points[i+1].low-taper);
            }
            if (!circuit) break;
            points[n].high=std::min(points[n].high,points[0].high);
            points[n].low=std::max(points[n].low,points[0].low);
        }
        // Relax the bends from the longest wavelength down to one step.
        const int last=circuit ? n-1 : n;
        for (int stride=32;stride>0;stride/=2) {
            for (int pass=0;pass<std::max(24,8*stride);++pass) for (int i=0;i<=last;i+=stride) {
                if (!circuit && (i==0 || i+stride>last)) continue;
                const auto at=[&](int j) {const Point& p=points[index(j)];return p.axis.xy()+p.side*p.offset;};
                Point& p=points[i];
                const V2 smooth4=(4.f*(at(i-stride)+at(i+stride))-at(i-2*stride)-at(i+2*stride))/6.f;
                p.offset=clamp(dot(smooth4-p.axis.xy(),p.side),p.low,p.high);
            }
            if (stride>1) for (int i=0;i<=last;i+=stride) {
                const float a=points[i].offset,b=points[index(i+stride)].offset;
                for (int j=1;j<stride && i+j<=last;++j) {
                    Point& p=points[i+j];
                    p.offset=clamp(lerp(a,b,float(j)/float(stride)),p.low,p.high);
                }
            }
        }
        if (circuit) points[n].offset=points[0].offset;
        for (int i=0;i<=n;++i) {
            points[i].bend=curvature(i,1);
            if (i) points[i].run=points[i-1].run+len(points[i].axis+V3{points[i].side*points[i].offset,0}-
                                                  points[i-1].axis-V3{points[i-1].side*points[i-1].offset,0});
        }
    }
};

const Groove& grooveFor(const Course& course,bool bike) {
    thread_local Groove groove;
    if (groove.source!=course.route.line.data() || groove.length!=course.length() || groove.bike!=bike)
        groove.build(course,bike);
    return groove;
}

// Rookies hold a lane. Experts use the whole road.
float commitment(const Race::Rival& rival) {
    return rival.progress.finish>0 ? 0.f : smooth(.6f,1.32f,rival.pace);
}

// City cars near the course, in the same station and offset frame as the grid.
struct Hazard {float gap,lateral,along,across,length,width;};

void scan(const Game& game,const Groove& groove,const Race::Rival& rival,std::vector<Hazard>& out) {
    out.clear();
    const float reach=60.f+3.5f*rival.speed;
    int first;
    groove.cell(rival.progress.distance,first);
    const auto offRoad=[&](int i,V3 p) {
        const V3 delta=p-groove.points[groove.index(i)].axis;
        return len2(delta)+3.f*delta.z*delta.z;
    };
    for (const TrafficCar& car:game.traffic.cars) {
        if (len2(car.p-rival.car.p)>reach*reach) continue;
        const int behind=first-15,ahead=first+int(1.3f*reach/groove.step);
        int nearest=behind;
        float best=1e9f;
        const auto test=[&](int i) {
            const float d=offRoad(i,car.p);
            if (d<best) {best=d;nearest=i;}
        };
        for (int i=behind;i<=ahead;i+=4) test(i);
        for (int i=nearest-3,end=nearest+3;i<=end;++i) test(i);
        const auto& point=groove.points[groove.index(nearest)];
        const V2 delta=(car.p-point.axis).xy(),forward{point.side.y,-point.side.x},facing=dir(car.yaw);
        const float lateral=dot(delta,point.side),station=dot(delta,forward);
        if (std::abs(car.p.z-point.axis.z)>2.f || std::abs(lateral)>11.f || std::abs(station)>6.f) continue;
        const float straight=std::abs(dot(facing,forward)),turned=std::abs(dot(facing,point.side));
        int cellHere;
        const float within=groove.cell(rival.progress.distance,cellHere)+std::max(0.f,-rival.progress.distance/groove.step);
        out.push_back({(float(nearest-first)-(rival.progress.distance<0 ? -within : within))*groove.step+station,lateral,
                       dot(car.velocity.xy(),forward),dot(car.velocity.xy(),point.side),
                       straight*car.halfLength()+turned*car.halfWidth(),straight*car.halfWidth()+turned*car.halfLength()});
    }
}

// Drivers wheel to wheel both keep to a lane. The line returns with the gap.
float solitude(const Game& game,const Course& course,const Race::Rival& rival,const std::vector<Hazard>& hazards) {
    float result=1;
    const auto near=[&](float distance,V3 p,float speed,float length) {
        float gap=std::abs(distance-rival.progress.distance);
        if (course.circuit) gap=std::abs(std::remainder(gap,course.length()));
        if (gap>200.f || std::abs(p.z-rival.car.p.z)>2.5f) return;
        const float aside=std::abs(cross(dir(rival.car.yaw),(p-rival.car.p).xy()));
        // Settle into a lane well before catching a slower car.
        const float closing=std::abs(speed-rival.speed);
        const float clear=gap-.5f*(spec(rival.car.model).length+length);
        result=std::min(result,std::max(smooth(1.5f+1.2f*closing,8.f+2.5f*closing,clear),
            smooth(1.6f,.5f,aside)*smooth(.2f,1.5f,clear)*smooth(6.f,2.f,closing)));
    };
    for (const auto& other:game.race.rivals)
        if (&other!=&rival) near(other.progress.distance,other.car.p,other.speed,spec(other.car.model).length);
    near(game.race.player.distance,game.player.p,len(game.player.velocity.xy()),spec(game.player.model).length);
    for (const Hazard& car:hazards) {
        const float closing=std::min(60.f,std::abs(car.along-rival.speed));
        const float clear=std::abs(car.gap)-.5f*spec(rival.car.model).length-car.length;
        result=std::min(result,smooth(1.5f+1.2f*closing,8.f+2.5f*closing,clear));
    }
    return result;
}

// Share of the vehicle's real limit that this driver can use.
float nerve(const Race::Rival& rival) {
    return clamp(.985f-.5f*(1.5f-rival.pace),.3f,1.f);
}

float cornerGrip(const Spec& s) {
    // Sustained cornering measured from the player's own vehicles.
    return s.mu*Gravity*(s.model==Model::GoldWing ? .96f : s.bike ? 1.5f : 1.38f);
}

struct Step {float speed=0,offset=0,station=0,line=0;};

// Both axles stay on the path, so their chord gives heading and metres
// driven per metre of course.
V2 axleChord(const City& city,const Course& course,const Groove& groove,float s,float offset,float line,float reach) {
    const float here=groove.offset(s);
    const auto at=[&](float x) {
        const Hit axis=axisAt(city,course,x);
        return axis.p.xy()+right(unit(axis.tangent.xy()))*(offset+line*(groove.offset(x)-here));
    };
    return at(s+reach)-at(s-reach);
}

// Match the field to the chosen vehicle's straight-line performance. The
// drivers still have their own chassis, racing line, reaction and braking.
float driveAcceleration(const Game& game,float speed,float skill) {
    const Spec& s=spec(game.race.choice);
    const float rate=s.finalDrive*lerp(1.f/s.rearRadius,1.f/s.frontRadius,s.driveFront);
    float thrust=0;
    for (float ratio:s.ratios) {
        if (!ratio) break;
        const float rpm=std::max(s.idle,speed*rate*ratio*(60.f/Tau));
        if (rpm>=s.redline) continue;
        const float torque=engineTorque(s,rpm)*(1.f-smooth(.967f*s.redline,s.redline,rpm));
        thrust=std::max(thrust,torque*ratio*rate*.93f);
    }
    const float pressure=.61f*speed*speed;
    const float grip=s.mu*game.handling.gain(Handling::GripRow)*lerp(1.f,.86f,game.weather.wet);
    const float driven=s.bike ? .78f : std::min(1.f,1.f-s.frontWeight+.09f+s.driveFront);
    const float traction=grip*driven*(Gravity*s.mass+pressure*s.downforce);
    const float pedal=lerp(lerp(.48f,1.f,skill),1.f,smooth(12.f,36.f,speed));
    const float force=pedal*game.handling.gain(Handling::AccelerationRow)*std::min(thrust,traction);
    return (force-pressure*s.drag)/s.mass;
}

// Predict the usable lane and following speed before moving anyone. A car
// already alongside owns its strip of road until both bumpers have cleared.
Step plan(const Game& game,const Course& course,const Groove& groove,const Race::Rival& rival,
          const std::vector<Hazard>& hazards,const Hit& playerAxis,float dt) {
    const Spec& s=spec(rival.car.model);
    const float distance=rival.progress.distance;
    const Hit axis=axisAt(*game.city,course,distance);
    const float v=rival.speed;
    const bool finished=rival.progress.finish>0;
    const float line=commitment(rival)*solitude(game,course,rival,hazards),skill=nerve(rival);
    const float lineHere=groove.offset(distance),runHere=groove.run(distance);
    const auto shift=[&](float gap) {return line*(groove.offset(distance+gap)-lineHere);};
    // Look far enough ahead to brake for every bend within stopping range.
    const float grip=cornerGrip(s)*skill*skill,slowing=.92f*s.mu*Gravity*skill;
    float limit2=spec(game.race.choice).maxSpeed;
    limit2*=limit2;
    int cellHere;
    groove.cell(distance,cellHere);
    const float horizon=v*v/(2.f*slowing)+.2f*v+6.f;
    for (int i=0;float(i)*groove.step<horizon+40.f;++i) {
        const auto& point=groove.points[groove.index(cellHere+i)];
        const float bent=std::abs(lerp(point.turn,point.bend,line));
        const float run=std::max(0.f,groove.run(std::max(0.f,distance)+float(i)*groove.step)-std::max(0.f,runHere)-.1f*v);
        if (run>horizon) break;
        limit2=std::min(limit2,grip/std::max(.0001f,bent)+2.f*slowing*run);
        if (!course.circuit && cellHere+i>=int(groove.points.size())) break;
    }
    const float cruise=std::sqrt(limit2);
    float target=finished ? std::min(cruise,18.f) : cruise;
    float brake=14.f;
    if (finished && !course.circuit) {
        // All sprint finishes have at least 270 m remaining on the final road.
        // Leave the center clear and stop short of the next intersection.
        const float remaining=course.length()+245.f-distance;
        target=0;
        brake=std::max(2.f,v*v/(2.f*std::max(.25f,remaining)));
    } else if (finished && v>18.f && v<=cruise) brake=4.f;

    const float ahead=std::max(12.f,v*1.15f);
    const auto preview=[&](float reach) {
        const float at=std::min(station(course,distance+reach),course.length());
        return course.at(at);
    };
    const Hit mid=preview(.5f*ahead),far=preview(ahead);
    // Keep parallel lines through the square junctions. On the inside arc
    // the same distance along the course buys less room between bumpers.
    const float bend=smooth(.12f,.52f,std::max(std::abs(cross(axis.tangent.xy(),mid.tangent.xy())),
                                               std::abs(cross(mid.tangent.xy(),far.tangent.xy()))));
    const float inside=cross(axis.tangent.xy(),far.tangent.xy())*rival.offset;
    const float turnGap=bend*smooth(0.f,.5f,inside)*(s.bike ? 1.65f : 2.95f);
    const float limit=std::min({lerp(3.2f,1.65f,bend),room(axis,s),room(mid,s),room(far,s)});
    // Limits ahead move with the line, so nobody is squeezed at the apex.
    float low=-1e6f,high=1e6f;
    for (int i=0;float(i)*groove.step<=std::max(4.f,1.15f*v);i+=2) {
        const auto& point=groove.points[groove.index(cellHere+i)];
        const float drift=line*(point.offset-lineHere);
        low=std::max(low,lerp(-limit,point.low,line)-drift);
        high=std::min(high,lerp(limit,point.high,line)-drift);
    }
    if (low>high) low=high=.5f*(low+high);
    struct Block {float low,high,time;};
    std::vector<Block> blocks;
    // Half the width a pack will have through the next few seconds of road.
    float tight=1e6f;
    for (int i=0;float(i)*groove.step<std::max(18.f,1.8f*v);i+=2) {
        const auto& point=groove.points[groove.index(cellHere+i)];
        tight=std::min({tight,std::abs(point.turn)>.04f ? 1.65f : 3.4f,point.high,-point.low});
    }
    const float lane=std::min(limit,s.bike ? 1.4f : 1.62f);
    float side=rival.offset; // Sign of the lane to hold in company.
    float left=-1e6f,rightEdge=1e6f; // Set by whoever is alongside.
    float passLow=-lane,passHigh=lane,beside=1e6f;
    float passGap=1e6f,passLeft=1e6f,passRight=-1e6f;
    float clearance=1e6f;
    const auto gapTo=[&](float other) {
        float gap=other-distance;
        if (course.circuit) gap=std::remainder(gap,course.length());
        const float base=course.circuit ? std::max(0.f,distance)+course.length() : distance;
        return distance<0 || other<0 ? gap : groove.run(base+gap)-groove.run(base);
    };
    const auto consider=[&](float gap,float place,float otherSpeed,float length,float width,bool driver) {
        const float lateral=place-shift(gap),merged=clamp(place,-tight,tight)-shift(gap);
        const float reach=.5f*(s.length+length)+.75f+turnGap;
        const float space=.5f*(s.width+width)+(s.bike ? (driver ? .9f : 1.35f) : .46f);
        const float dv=v-otherSpeed;
        const float margin=gap-reach;
        float separation=std::abs(lateral-rival.offset);
        // Reserve space beside us and check the mirrors before pulling out.
        // In a jam the car in front merges first.
        const float mirror=v<4.f ? -.75f*reach : -reach-1.5f-std::max(0.f,-dv)*1.2f;
        if (gap>=mirror &&
            margin<1.5f+.75f*std::max(0.f,dv) && separation>.75f*space) {
            if (lateral>rival.offset) rightEdge=std::min(rightEdge,lateral-space);
            else left=std::max(left,lateral+space);
            if (gap>0 && std::max(std::abs(place),std::abs(rival.offset))>tight+.25f) beside=std::min(beside,otherSpeed);
            if (!finished) side=rival.offset-lateral;
        }
        const float lead=std::max(0.f,otherSpeed);
        const float stopping=std::max(0.f,v*v-lead*lead)/26.f;
        if (!hazards.empty() && gap>0 && margin<std::max(12.f,4.f*dv))
            blocks.push_back({lateral-space,lateral+space,std::max(0.f,margin)/std::max(1.f,dv)});
        // Follow a car that has to move over ahead of a narrow street.
        if (margin>0) separation=std::min(separation,std::abs(merged-rival.offset));
        if (gap<=0 || margin>std::max(12.f,.4f*v+std::max(stopping,2.f*dv))) return;
        if (separation<space-.08f) {
            const float free=std::max(0.f,margin);
            const float safe=std::sqrt(lead*lead+2.f*13.f*free);
            target=std::min({target,safe,std::max(0.f,lead+1.8f*(free-.16f*v))});
            if (v>safe) brake=std::max(brake,15.f);
            const float contact=.5f*(s.width+width);
            if (separation<lerp(contact,space,lerp(.35f,.8f,bend))) clearance=std::min(clearance,free+lead*dt);
            else target=std::max(target,std::min(cruise,3.5f));
        }
        if (finished || margin>=passGap || separation>=space+.22f) return;
        if (bend>.3f && lead>2.f && separation<.4f*space) return;
        if (dv<.35f && (margin>.48f*v+4.f || cruise<otherSpeed-.5f)) return;
        passGap=margin;
        // Keep the pack two abreast through junctions. A third line
        // outside a rival disappears as the road tightens.
        passLow=driver ? low : lerp(-lane,low,line);
        passHigh=driver ? high : lerp(lane,high,line);
        passLeft=lateral-space-.18f;
        passRight=lateral+space+.18f;
    };
    const Vehicle& player=game.player;
    const V3 delta=player.p-playerAxis.p;
    const V2 forward=unit(playerAxis.tangent.xy());
    if (std::abs(delta.z)<2.5f && std::abs(dot(forward,delta.xy()))<12.f) {
        const Spec& shape=spec(player.model);
        const V2 facing=dir(player.yaw);
        const float sideways=std::abs(cross(forward,facing));
        const float along=std::abs(dot(forward,facing));
        const float gap=gapTo(game.race.player.distance+dot(forward,delta.xy()));
        const float lateral=cross(forward,delta.xy());
        const float width=along*shape.width+sideways*shape.length;
        const float contact=.5f*(s.width+width);
        // If a stopped driver blocks both normal lines on a straight, slow
        // down and use the gutter up to the outer tire's centerline.
        const float shoulder=std::min(playerAxis.halfWidth,axis.halfWidth)-.5f*s.track;
        const float available=shoulder+std::abs(lateral)-contact;
        if (!s.bike && len2(player.velocity)<4.f && bend<.1f && available>=.07f &&
            gap>=-7.f && gap<std::max(24.f,v*v/24.f+12.f) && contact+.56f>limit+std::abs(lateral)) {
            const float space=contact+std::min(.14f,available);
            const bool goRight=lateral-space < -shoulder ||
                (lateral+space<=shoulder && rival.offset>lateral);
            left=goRight ? lateral+space : -shoulder;
            rightEdge=goRight ? shoulder : lateral-space;
            low=std::min(low,-shoulder);
            high=std::max(high,shoulder);
            tight=shoulder;
            target=std::min(target,std::sqrt(144.f+24.f*std::max(0.f,gap-7.f)));
        } else {
            consider(gap,lateral,dot(forward,player.velocity.xy()),along*shape.length+sideways*shape.width,width,true);
        }
    }
    for (const auto& other:game.race.rivals) {
        if (&other==&rival) continue;
        const Spec& shape=spec(other.car.model);
        consider(gapTo(other.progress.distance),other.offset,other.speed,shape.length,shape.width,false);
    }

    const float home=clamp(lerp(std::copysign(finished ? std::min(limit,2.7f) : lane,side),lineHere,line),low,high);
    float goal=home;
    const bool canLeft=passLeft>=std::max({left,low,passLow}) && passLeft<=rightEdge;
    const bool canRight=passRight<=std::min({rightEdge,high,passHigh}) && passRight>=left;
    if (canLeft && (!canRight || std::abs(passLeft-rival.offset)<std::abs(passRight-rival.offset)))
        goal=std::min(home,passLeft);
    else if (canRight) goal=std::max(home,passRight);
    if (std::max(left,low)<=std::min(rightEdge,high)) goal=clamp(goal,std::max(left,low),std::min(rightEdge,high));
    else goal=clamp(rival.offset,low,high);
    // Whoever is behind gives way when the road ahead is too narrow for both.
    if (beside<1e5f) target=std::min(target,std::max(2.f,beside-3.f));

    // Choose the clearest gap through city traffic, then brake only if there
    // is no time left to reach it.
    bool boxed=false;
    float bumper=1e6f;
    if (!hazards.empty()) {
        float roadLow=-1e6f,roadHigh=1e6f;
        for (int i=0;float(i)*groove.step<=std::max(4.f,1.15f*v);i+=2) {
            const auto& point=groove.points[groove.index(cellHere+i)];
            const float drift=line*(point.offset-lineHere),shoulder=v<4.f ? .5f : 0.f;
            roadLow=std::max(roadLow,point.low-shoulder-drift);
            roadHigh=std::min(roadHigh,point.high+shoulder-drift);
        }
        const float vision=lerp(2.6f,4.4f,commitment(rival));
        const float gapSide=v<4.f ? .28f : s.bike ? .62f : .42f;
        const auto facing=[&](const Hazard& car) {
            const float margin=car.gap-.5f*s.length-car.length-.7f,dv=v-car.along;
            const float time=std::max(0.f,margin)/std::max(1.f,dv);
            // Cars in a lane stay there. Turning and sliding cars keep moving.
            const float lateral=car.lateral+(std::abs(car.across)>.8f ? car.across*std::min(1.5f,time) : 0.f)-shift(car.gap);
            const float need=.5f*s.width+car.width+gapSide+std::min(.6f,.12f*std::abs(car.across));
            return std::pair{margin,Block{lateral-need,lateral+need,time}};
        };
        bool civilian=false;
        for (const Hazard& car:hazards) {
            const auto [margin,block]=facing(car);
            const float dv=v-car.along,rear=.5f*s.length+car.length+.7f;
            if (car.gap<-rear-std::max(0.f,-dv)*.7f) continue;
            const float beam=car.lateral-shift(car.gap);
            // Only a car we already overlap can close off a side.
            if (margin<.3f && std::abs(beam-rival.offset)>.72f*(.5f*(block.high-block.low))) {
                if (beam>rival.offset) rightEdge=std::min(rightEdge,block.low+.02f);
                else left=std::max(left,block.high-.02f);
            } else if (car.gap>0 && (block.time<vision || margin<.5f*v+6.f)) {
                blocks.push_back(block);
                civilian=true;
            }
        }
        roadLow=std::max(roadLow,left);
        roadHigh=std::min(roadHigh,rightEdge);
        if (civilian && roadLow<=roadHigh) {
            const float wanted=clamp(goal,roadLow,roadHigh);
            float best=1e9f;
            const auto weigh=[&](float path) {
                if (path<roadLow || path>roadHigh) return;
                float cost=.22f*std::abs(path-rival.offset)+.12f*std::abs(path-wanted);
                for (const Block& block:blocks) {
                    const bool inside=path>block.low && path<block.high;
                    const bool crossing=std::min(path,rival.offset)<block.high && std::max(path,rival.offset)>block.low;
                    if (inside) cost+=14.f/(.35f+block.time);
                    else if (crossing && block.time<.3f+std::abs(path-rival.offset)/3.6f) cost+=7.f/(.35f+block.time);
                }
                if (cost<best) {best=cost;goal=path;}
            };
            weigh(wanted);
            weigh(clamp(rival.offset,roadLow,roadHigh));
            weigh(roadLow);
            weigh(roadHigh);
            for (const Block& block:blocks) {
                weigh(block.low-.04f);
                weigh(block.high+.04f);
            }
        } else if (roadLow<=roadHigh) goal=clamp(goal,roadLow,roadHigh);
        for (const Hazard& car:hazards) {
            const auto [margin,block]=facing(car);
            if (car.gap<=0 || rival.offset<=block.low+.06f || rival.offset>=block.high-.06f) continue;
            const float free=std::max(0.f,margin),lead=std::max(0.f,car.along);
            const bool open=goal<=block.low+.06f || goal>=block.high-.06f;
            const float escape=goal<rival.offset ? rival.offset-block.low : block.high-rival.offset;
            if (open && block.time>.35f+1.15f*escape/std::min(3.6f,.05f+.32f*v*sat(v/20.f))) continue;
            const float room2=2.f*11.f*free*(car.along<-1.f ? v/(v-car.along) : 1.f);
            const float safe=std::sqrt(lead*lead+room2);
            target=std::min({target,safe,std::max(open && v<4.f ? .8f : 0.f,lead+1.8f*(free-.16f*v))});
            if (v>safe) brake=std::max(brake,15.f);
            boxed|=free<3.f;
            if (std::abs(.5f*(block.low+block.high)-rival.offset)<.5f*s.width+car.width+.08f)
                bumper=std::min(bumper,free+.4f+lead*dt);
        }
    }

    const float accel=driveAcceleration(game,v,skill)-Gravity*axis.tangent.z;
    float speed=target<v ? approach(v,target,dt*brake) : clamp(v+dt*accel,0.f,target);
    speed=std::min({speed,clearance/dt,std::max(bumper/dt,v-28.f*dt)});
    const V2 chord=axleChord(*game.city,course,groove,distance,rival.offset,line,.5f*s.wheelbase);
    const float lateralSpeed=cross(unit(chord),rival.car.velocity.xy());
    // Even a boxed-in driver can creep around a parked car.
    const float creep=v<4.f && (clearance<1.5f || boxed) ? .7f : 0.f;
    const float sideways=std::min(lerp(3.6f,4.8f,line),std::max(creep,.32f*speed*sat(speed/20.f)));
    const float desired=clamp(lerp(3.2f,4.6f,line)*(goal-rival.offset),-sideways,sideways);
    const float rate=approach(lateralSpeed,desired,lerp(6.5f,9.f,line)*dt);
    // A closing gap can cancel a lane change. Limit that step without
    // snapping sideways if another driver has already entered our lane.
    const float next=rival.offset+clamp(rate,-sideways,sideways)*dt;
    const float offset=clamp(next,std::min(left,rival.offset),std::max(rightEdge,rival.offset));
    const float advance=speed*dt/std::max(.25f,len(chord)/s.wheelbase);
    return {speed,offset+line*(groove.offset(distance+advance)-lineHere),advance,line};
}

void move(const City& city,const Course& course,const Groove& groove,Race::Rival& rival,Step step,float dt) {
    Vehicle& car=rival.car;
    const Spec& s=spec(car.model);
    const float speed=step.speed,line=step.line;
    const float acceleration=(speed-rival.speed)/dt;
    const float drift=line*(groove.offset(rival.progress.distance+step.station)-groove.offset(rival.progress.distance));
    const float lateral=clamp((step.offset-rival.offset-drift)/dt,-4.8f,4.8f);
    rival.speed=speed;
    rival.progress.distance+=step.station;
    const Hit axis=axisAt(city,course,rival.progress.distance);
    const V2 forward=unit(axis.tangent.xy());
    // Steer in from a wider street instead of jumping to its new edge.
    const float edge=std::max(s.bike ? room(axis,s) : axis.halfWidth-.5f*s.track,std::abs(rival.offset)-5.f*dt);
    const float lane=clamp(step.offset,-edge,edge);
    rival.offset=lane;
    car.p=axis.p+V3{right(forward)*lane,-std::tan(axis.bank)*lane};
    // Sample the actual pavement under the axle, including road crown and
    // reversed travel. The course still owns the heading through junctions.
    const Hit road=city.sample(car.p,axis.road);
    V2 grade=forward*(axis.tangent.z/std::max(.1f,len(axis.tangent.xy())))-right(forward)*std::tan(axis.bank);
    if (road.valid() && std::abs(road.groundZ-car.p.z)<.8f) {
        car.p.z=road.groundZ;
        const V2 along=unit(road.tangent.xy());
        grade=along*(road.tangent.z/std::max(.1f,len(road.tangent.xy())))-right(along)*std::tan(road.bank);
    }
    car.road=axis.road;
    const V2 chord=axleChord(city,course,groove,rival.progress.distance,lane,line,.5f*s.wheelbase);
    const float yaw=heading(chord)+std::atan2(lateral,std::max(1.f,speed));
    const float turn=clamp(wrapAngle(yaw-car.yaw)/dt,-2.5f,2.5f);
    car.yaw=wrapAngle(car.yaw+turn*dt);
    car.yawRate=damp(car.yawRate,turn,15.f,dt);
    const V2 velocity=unit(chord)*(speed*len(axis.tangent.xy()))+right(unit(chord))*lateral;
    car.velocity={velocity,dot(velocity,grade)};
    car.ax=damp(car.ax,clamp(acceleration,-20.f,12.f),11.f,dt);
    car.ay=damp(car.ay,clamp(car.yawRate*speed,-19.f,19.f),12.f,dt);
    car.parking=false;
    car.braking=car.ax<(car.braking ? -.45f : -1.25f) || speed<.15f;
    car.brakeDemand=sat(-car.ax/14.f);
    car.accelDemand=sat(car.ax/8.f);

    const V2 facing=dir(car.yaw);
    const float bank=std::atan(-cross(facing,grade));
    const float slope=std::atan(dot(facing,grade));
    const float roll=s.bike ? clamp(std::atan(car.ay/Gravity),-1.f,1.f) : bank-.003f*car.ay;
    car.rollRate=(damp(car.roll,roll,s.bike ? 9.f : 15.f,dt)-car.roll)/dt;
    car.pitchRate=(damp(car.pitch,slope+.0016f*car.ax,18.f,dt)-car.pitch)/dt;
    car.roll+=dt*car.rollRate;
    car.pitch+=dt*car.pitchRate;
    car.steerAngle=clamp(std::atan2(s.wheelbase*car.yawRate,std::max(2.f,speed)),-.55f,.55f);
    car.columnAngle=car.steerAngle;
    const float wheelSpeed=len(car.velocity);
    const float camber=car.roll-bank;
    for (int i=0;i<4;i+=s.bike ? 2 : 1) {
        Wheel& wheel=car.wheels[i];
        const bool front=i<2;
        const float x=(front ? .5f : -.5f)*s.wheelbase;
        const float y=(i%2 ? .5f : -.5f)*s.track;
        wheel.steer=front ? car.steerAngle : 0.f;
        wheel.omega=(wheelSpeed-y*car.yawRate)/(front ? s.frontRadius : s.rearRadius);
        wheel.spin=wrapAngle(wheel.spin+wheel.omega*dt);
        const float lift=s.bike ? s.bikeSection(front)*(1.f-std::cos(camber)) : y*std::sin(camber);
        wheel.travel=clamp(lift-x*std::sin(car.pitch-slope),-.08f,.085f);
    }
}

} // namespace

void advanceRivals(Game& game,float dt) {
    Race& race=game.race;
    if (!race.active || race.elapsed<0 || dt<=0 || !game.city ||
        race.course<0 || race.course>=int(game.city->courses.size())) return;
    const Course& course=game.city->courses[race.course];
    if (course.length()<=0) return;
    const Hit playerAxis=course.at(station(course,race.player.distance));
    const Groove& groove=grooveFor(course,spec(race.rivals[0].car.model).bike);
    std::array<Step,Race::Field-1> steps{};
    std::vector<Hazard> hazards;
    for (std::size_t i=0;i<race.rivals.size();++i) {
        const auto& rival=race.rivals[i];
        if (race.elapsed>=rival.reaction) {
            scan(game,groove,rival,hazards);
            steps[i]=plan(game,course,groove,rival,hazards,playerAxis,dt);
        }
    }
    for (std::size_t i=0;i<race.rivals.size();++i) {
        auto& rival=race.rivals[i];
        if (race.elapsed>=rival.reaction)
            move(*game.city,course,groove,rival,steps[i],dt);
    }
}

} // namespace night

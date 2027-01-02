#include "NSGame.h"
#include "NSSpeedway.h"
#include <numeric>

namespace night {

// One level, uncrowned stretch for both garage measurements and rival calibration.
const City& trialPad() {
    static const City pad=[] {
        City city;
        Road road;
        road.oneWay=true; // Without a crown.
        road.halfWidth=900;
        for (float x:{6000.f,18000.f}) {
            road.path.push_back({x,-9000,0});
            road.arc.push_back(x-6000);
        }
        city.roads.push_back(road);
        for (int x=cellCoord(6000);x<=cellCoord(18000);++x) for (int y=cellCoord(-9900);y<=cellCoord(-8100);++y)
            city.nearby[cellKey(x,y)].push_back({0,0});
        return city;
    }();
    return pad;
}

namespace {

// Keep the grid on the approach to the line. Only circuits repeat.
float station(const Course& course,float distance) {
    if (course.circuit && distance>=course.length()) return std::fmod(distance,course.length());
    return distance;
}

// Beyond a sprint stripe keep rolling on the last stretch of road.
struct Runout {
    const City& city;
    Hit stripe,end; // The same place, on the course and on its road.

    Runout(const City& c,const Course& course) : city(c),stripe(course.at(course.length())),end(c.sample(stripe.p,stripe.road)) {}
    Hit at(float extra) const {
        Hit axis=stripe;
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
};

Hit axisAt(const City& city,const Course& course,float distance) {
    const float s=station(course,distance);
    return s<=course.length() ? course.at(s) : Runout(city,course).at(s-course.length());
}

// Progress stops counting at a missed gate and at the player's finish, but the car rolls on.
float distanceOf(const City& city,const Course& course,const Race::Progress& progress,const Vehicle& car) {
    const float line=progress.distance;
    if (const Hit axis=axisAt(city,course,line); progress.finish<=0 && std::abs(dot(axis.tangent,car.p-axis.p))<12.f) return line;
    float at=line;
    for (int i=0;i<6;++i) {
        const Hit axis=axisAt(city,course,at);
        at=clamp(at+dot(axis.tangent,car.p-axis.p),line-20.f,line+600.f);
    }
    return at;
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
        float slope; // Cross fall, positive where the road falls to the right.
        bool oval; // The lower half of its banking is round.
        float crest=0; // How sharply the road falls away here, 1/m. That takes weight off the wheels.
        float pace=0; // Speed on this line at the limit, m/s. Zero where nobody has worked it out.
        float rest=1e6f,lap=1e6f; // Seconds of this lap from here on, and of a whole one, in which nitro gains more than it does here.
        float fall(float at) const {return oval ? speedway::incline(slope,std::max(at,low)) : slope;} // Nobody leaves the road at its foot.
    };
    std::vector<Point> points;
    // Only on the line for the inside: the slow bends with room for it. From where it is open, where everybody turns in, the middle of the bend and its end,
    // to which side, and how many seconds this way round costs.
    struct Dive {int from,in,apex,out;float way,cost=0;};
    std::vector<Dive> dives;
    const V3* source=nullptr;
    std::uint64_t revision=0; // A freshly timed line can replace a different one at the same address.
    float length=0,step=Step;
    float straight=0,opened=0; // Metres from the line to the first bend, and to the end of it.
    float around=0; // Seconds of a lap at the speeds that the line was made for.
    bool bike=false,circuit=false;
    bool foot=false; // Round the foot of the banking.

    int index(int i) const {
        const int n=int(points.size())-1;
        return circuit ? (i%n+n)%n : std::clamp(i,0,n);
    }
    // The grid behind the stripe lines up with the first metre of the lap.
    float cell(float s,int& i) const {
        if (circuit && s>=length) s=std::fmod(s,length);
        const float x=clamp(s/step,0.f,float(points.size()-1));
        i=std::min(int(x),int(points.size())-2);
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
    float curvature(int i,float scale) const {
        const auto at=[&](int j) {const Point& p=points[index(j)];return p.axis.xy()+p.side*(p.offset*scale);};
        const V2 a=at(i)-at(i-1),b=at(i+1)-at(i);
        return 2.f*cross(a,b)/std::max(.01f,len(a)*len(b)*len(a+b));
    }
    // The line that costs the least time for a drive at these speeds. A bend counts for as much as the road before and
    // after it that is driven at its pace, so one before a long straight gets the room. The length counts for the rest.
    // The square of each bend and each length bounds the time from above and touches it at the present line.
    void hone(const std::vector<float>& speed,const std::vector<float>& busy) {
        const int n=int(points.size())-1,pad=circuit ? 256 : 0,count=(circuit ? n : n+1)+2*pad;
        std::vector<double> weight(n+1),pace(n+1);
        for (int i=0;i<=n;++i) pace[i]=double(step)/(2*std::pow(std::max(4.,double(speed[i])),3));
        std::vector<double> after(pace),before(pace); // Seconds for each m²/s² at this place.
        for (int lap=0;lap<(circuit ? 2 : 1);++lap) {
            for (int i=n-1;i>=0;--i) after[i]=pace[i]+(speed[i+1]>speed[i]+.002f ? after[i+1] : 0.);
            for (int i=1;i<=n;++i) before[i]=pace[i]+(speed[i-1]>speed[i]+.002f ? before[i-1] : 0.);
            if (circuit) {after[n]=after[0];before[0]=before[n];}
        }
        for (int i=0;i<=n;++i) {
            const double bend=std::max(4e-4,double(std::abs(points[i].bend))),v=speed[i];
            weight[i]=(after[i]+before[i]-pace[i])*v*v/(2*bend*bend)*std::pow(std::min(1.,double(busy[i])),8)+1e-3;
        }
        // Five diagonals: H x = g, with the edges of the road kept by turns.
        std::vector<std::array<double,3>> h(count);
        std::vector<double> g(count),low(count),high(count),x(count),z(count),u(count);
        const auto cellOf=[&](int k) {return index(k-pad);};
        for (int k=0;k<count;++k) {
            const Point& here=points[cellOf(k)];
            low[k]=here.low;high[k]=here.high;x[k]=z[k]=here.offset;
        }
        const auto add=[&](int i,int j,double a) {if (i<=j) h[i][std::size_t(j-i)]+=a;};
        for (int k=0;k+1<count;++k) {
            const Point& a=points[cellOf(k)];const Point& b=points[cellOf(k+1)];
            const V2 gap=(b.axis-a.axis).xy();
            const double c=1./(double(std::max(4.f,speed[cellOf(k)]))*std::max(.3f,len(gap+b.side*b.offset-a.side*a.offset))),d=dot(a.side,b.side);
            add(k,k,c);add(k+1,k+1,c);add(k,k+1,-c*d);
            g[k]+=c*dot(gap,a.side);g[k+1]-=c*dot(gap,b.side);
            if (k==0) continue;
            const Point& o=points[cellOf(k-1)];
            const V2 bow=(b.axis-a.axis).xy()-(a.axis-o.axis).xy(),line=(b.axis-o.axis).xy()+b.side*b.offset-o.side*o.offset;
            const double run=std::max(.3f,.5f*len(line)),w=2*weight[cellOf(k)]/(run*run*run*run);
            const V2 across=right(unit(line));
            const double fixed=dot(bow,across);
            const std::array<double,3> part{dot(o.side,across),-2.*dot(a.side,across),dot(b.side,across)};
            for (int i=0;i<3;++i) {
                g[k-1+i]-=w*fixed*part[std::size_t(i)];
                for (int j=i;j<3;++j) add(k-1+i,k-1+j,w*part[std::size_t(i)]*part[std::size_t(j)]);
            }
        }
        double scale=0;
        for (const auto& row:h) scale+=row[0];
        // Both ends of a sprint stay in the middle of the road.
        if (!circuit) h[0][0]+=2e4*scale/count,h[count-1][0]+=20*scale/count;
        // LDL' of the band. Each place is held to the road in step with its own weight, or the tight bends would not get there in time and be left with a kink.
        const auto hold=[&](int i) {return .5*h[i][0];};
        std::vector<std::array<double,3>> l(count);
        for (int i=0;i<count;++i) {
            if (i>1) l[i-2][2]=h[i-2][2]/l[i-2][0];
            if (i>0) l[i-1][1]=(h[i-1][1]-(i>1 ? l[i-2][2]*l[i-2][0]*l[i-2][1] : 0.))/l[i-1][0];
            l[i][0]=h[i][0]+hold(i)-(i>0 ? l[i-1][1]*l[i-1][1]*l[i-1][0] : 0.)-(i>1 ? l[i-2][2]*l[i-2][2]*l[i-2][0] : 0.);
        }
        for (int turn=0;turn<15;++turn) {
            for (int i=0;i<count;++i) x[i]=g[i]+hold(i)*(z[i]-u[i])-(i>0 ? l[i-1][1]*x[i-1] : 0.)-(i>1 ? l[i-2][2]*x[i-2] : 0.);
            for (int i=count-1;i>=0;--i) x[i]=x[i]/l[i][0]-(i+1<count ? l[i][1]*x[i+1] : 0.)-(i+2<count ? l[i][2]*x[i+2] : 0.);
            for (int i=0;i<count;++i) {
                z[i]=std::clamp(x[i]+u[i],low[i],std::max(low[i],high[i]));
                u[i]+=x[i]-z[i];
            }
        }
        for (int i=0;i<(circuit ? n : n+1);++i) points[i].offset=float(z[i+pad]);
        settle();
    }
    // A push saves time until the next braking point, so it is worth the most early on a long straight.
    void rate(const std::vector<float>& speed,float top) {
        const int n=int(points.size())-1;
        std::vector<float> left(n+1),worth(n+1);
        for (int lap=0;lap<(circuit ? 2 : 1);++lap) {
            if (circuit) left[n]=left[0];
            for (int i=n-1;i>=0;--i) {
                const float v=std::max(4.f,speed[i]);
                left[i]=speed[i+1]<speed[i]-.05f ? 0.f : step/(v*v*v)+left[i+1]*std::exp(-step*lerp(.0006f,.006f,smooth(.8f*top,top,v)));
            }
        }
        // The best places first. Those still to come in this lap are the ones already counted further along.
        std::vector<int> order(n);
        for (int i=0;i<=n;++i) {
            points[i].pace=speed[i];
            worth[i]=speed[i]*left[i];
        }
        std::iota(order.begin(),order.end(),0);
        std::ranges::sort(order,std::greater{},[&](int i) {return worth[i];});
        std::vector<float> counted(n+1);
        float all=0;
        for (const int i:order) {
            float before=0;
            for (int k=i+1;k>0;k&=k-1) before+=counted[k];
            points[i].lap=all;
            points[i].rest=all-before;
            const float seconds=step/std::max(4.f,speed[i]);
            all+=seconds;
            for (int k=i+1;k<=n;k+=k&-k) counted[k]+=seconds;
        }
        points[n].rest=0;
        around=all;
        points[n].lap=circuit ? points[0].lap : all;
    }
    void build(const Course& course,bool rider,bool low) {
        source=course.route.line.data();
        length=course.length();
        bike=rider;
        circuit=course.circuit;
        foot=low;
        const int n=std::max(8,int(length/Step));
        step=length/float(n);
        points.assign(n+1,{});
        for (int i=0;i<=n;++i) {
            Hit axis=course.at(std::min(length,float(i)*step));
            const bool oval=speedway::onOval(course,axis);
            if (oval) axis=speedway::nearest(axis.p.xy()); // Its real bend. The course has corners every 4 m, and nobody should brake for those.
            const float room=std::max(0.f,axis.halfWidth-(bike ? .75f : course.closed() ? 1.35f : 1.05f)); // Walls stand right beside a race track.
            points[i]={axis.p,right(unit(axis.tangent.xy())),-room,room,0,0,0,0,std::tan(axis.bank),oval};
        }
        for (int i=0;i<=n;++i) points[i].turn=curvature(i,0);
        // Over a car length each way, because the road is made of short straight pieces. The sharpest place nearby counts.
        // Not on the Speedway's banking, where the hold is measured as a whole.
        constexpr int Hump=3;
        for (int i=0;i<=n;++i) for (int j=i-Hump;j<=i+Hump && !points[i].oval;++j) if (circuit || (j>=Hump && j+Hump<=n)) {
            const float metres=float(Hump)*step;
            points[i].crest=std::max(points[i].crest,(2.f*points[index(j)].axis.z-points[index(j-Hump)].axis.z-points[index(j+Hump)].axis.z)/(metres*metres));
        }
        const auto first=std::find_if(points.begin(),points.end(),[](const Point& p) {return std::abs(p.turn)>.004f;});
        straight=float(first-points.begin())*step;
        const auto after=std::search_n(first,points.end(),10,.004f,[](const Point& p,float most) {return std::abs(p.turn)<=most;});
        opened=std::min(float(after-points.begin())*step,straight+400.f);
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
        // Below its middle the Speedway's banking is flatter and carries less speed, but the way round its foot is short.
        const auto inner=[&](const Point& p) {return p.oval && !foot ? std::max(p.low,0.f) : p.low;};
        // Relax the bends from the longest wavelength down to one step.
        const int last=circuit ? n-1 : n;
        for (int stride=32;stride>0;stride/=2) {
            for (int pass=0;pass<std::max(24,8*stride);++pass) for (int i=0;i<=last;i+=stride) {
                if (!circuit && (i==0 || i+stride>last)) continue;
                const auto at=[&](int j) {const Point& p=points[index(j)];return p.axis.xy()+p.side*p.offset;};
                Point& p=points[i];
                const V2 smooth4=(4.f*(at(i-stride)+at(i+stride))-at(i-2*stride)-at(i+2*stride))/6.f;
                p.offset=clamp(dot(smooth4-p.axis.xy(),p.side),inner(p),p.high);
            }
            if (stride>1) for (int i=0;i<=last;i+=stride) {
                const float a=points[i].offset,b=points[index(i+stride)].offset;
                for (int j=1;j<stride && i+j<=last;++j) {
                    Point& p=points[i+j];
                    p.offset=clamp(lerp(a,b,float(j)/float(stride)),inner(p),p.high);
                }
            }
        }
        settle();
    }
    // How the line bends and how long it is, once its offsets are known.
    void settle() {
        const int n=int(points.size())-1;
        if (circuit) points[n].offset=points[0].offset;
        for (int i=0;i<=n;++i) {
            points[i].bend=curvature(i,1);
            if (i) points[i].run=points[i-1].run+len(points[i].axis+V3{points[i].side*points[i].offset,0}-
                                                  points[i-1].axis-V3{points[i-1].side*points[i-1].offset,0});
        }
        // The road is made of short straight pieces. A car rolls over their corners, so a wide bend is as tight as its average.
        const std::vector<Point> rough=points;
        for (int i=0;i<=n;++i) {
            float sum=rough[i].bend;
            int reach=0;
            while (reach<3) {
                const float a=rough[index(i-reach-1)].bend,b=rough[index(i+reach+1)].bend;
                if (float(reach+1)*step*std::max(std::abs(a),std::abs(b))>.05f) break;
                sum+=a+b;
                ++reach;
            }
            points[i].bend=sum/float(2*reach+1);
        }
    }
};

const Groove& grooveFor(const Course& course,bool bike) {
    thread_local std::array<Groove,2> grooves;
    Groove& groove=grooves[bike];
    if (groove.source!=course.route.line.data() || groove.length!=course.length()) groove.build(course,bike,bike);
    return groove;
}

// Rookies hold a lane, experts use the whole road. A race track has no lanes.
float commitment(const Course& course,float pace) {
    return course.closed() ? 1.f : smooth(.6f,1.32f,pace);
}
// The pace of a driver at this point of the race.
float form(const Race::Rival& rival,const Course& course) {
    return lerp(rival.pace,rival.late,sat(rival.progress.distance/(course.length()*float(course.laps))));
}
float commitment(const Race::Rival& rival,const Course& course) {
    return rival.progress.finish>0 ? 0.f : commitment(course,form(rival,course));
}

// Off the grid everybody goes straight ahead in their own column.
// The racing line comes in gently once the field has stretched, or sooner when the first bend needs it.
float settled(const Groove& groove,float distance) {
    const float hold=clamp(groove.straight-130.f,20.f,150.f);
    return smooth(hold,clamp(groove.straight-10.f,hold+60.f,hold+130.f),distance);
}

// City cars near the course, in the same station and offset frame as the grid.
constexpr float FinishLens=1.f; // Half the room kept clear around the finish camera.

struct Hazard {float gap,lateral,along,across,length,width;bool against,crashed;}; // Against: it faces us.

void scan(const Game& game,const Groove& groove,const Runout& runout,const Race::Rival& rival,std::vector<Hazard>& out) {
    out.clear();
    const float reach=std::max(140.f,4.6f*(rival.speed+22.f)); // Someone comes the other way.
    int first;
    const float within=groove.cell(rival.progress.distance,first);
    const float own=groove.circuit && rival.progress.distance>0 ? (float(first)+within)*groove.step : rival.progress.distance;
    // Only circuits repeat.
    const int stripe=groove.circuit ? 1<<30 : int(groove.points.size())-1;
    const int behind=std::max(groove.circuit ? -15 : 0,first-15),ahead=std::min(stripe,first+int(1.3f*reach/groove.step));
    const bool narrow=rival.car.road>=0 && game.city->roads[rival.car.road].narrow();
    const auto offRoad=[&](int i,V3 p) {
        const V3 delta=p-groove.points[groove.index(i)].axis;
        return len2(delta)+3.f*delta.z*delta.z;
    };
    const auto add=[&](const auto& car,float halfLength,float halfWidth,bool crashed=false) {
        if (len2(car.p-rival.car.p)>reach*reach) return;
        int nearest=behind;
        float best=1e9f;
        const auto test=[&](int i) {
            const float d=offRoad(i,car.p);
            if (d<best) {best=d;nearest=i;}
        };
        for (int i=behind;i<=ahead;i+=4) test(i);
        for (int i=std::max(behind,nearest-3),end=std::min(ahead,nearest+3);i<=end;++i) test(i);
        const auto& point=groove.points[groove.index(nearest)];
        V3 axis=point.axis;
        V2 side=point.side,forward{side.y,-side.x};
        float place=float(nearest)*groove.step,station=dot((car.p-axis).xy(),forward);
        if (nearest==stripe && station>0) for (int i=0;i<2;++i) {
            place+=station;
            const Hit road=runout.at(place-groove.length);
            axis=road.p;
            forward=unit(road.tangent.xy());
            side=right(forward);
            station=dot((car.p-axis).xy(),forward);
        }
        const V2 facing=dir(car.yaw);
        const float lateral=dot((car.p-axis).xy(),side);
        if (std::abs(car.p.z-axis.z)>2.f || std::abs(lateral)>11.f || std::abs(station)>6.f) return;
        const float straight=std::abs(dot(facing,forward)),turned=std::abs(dot(facing,side));
        out.push_back({place+station-own,lateral,
                       dot(car.velocity.xy(),forward),dot(car.velocity.xy(),side),
                       straight*halfLength+turned*halfWidth,straight*halfWidth+turned*halfLength,dot(facing,forward)<-.7f,crashed});
    };
    for (const TrafficCar& car:game.traffic.cars) {
        add(car,car.halfLength(),car.halfWidth(),car.hold<0);
        // Whoever is about to turn in against us counts from the place where it joins our road.
        // Out of a narrow street they let us go first, if we stand there or use their lane.
        const bool waits=car.next==rival.car.road && narrow && (rival.speed<4.f || rival.offset<-.5f);
        if (car.hold<0 || car.arcLength<=0 || car.progress>=1 || (car.node<0 && (waits || car.speed<1.f || len2(car.start-car.p)>400.f))) continue;
        const V3 way=unit(car.end-car.c2)*std::max(6.f,car.speed);
        const struct {V3 p,velocity;float yaw;} joining{car.end,way,heading(way.xy())};
        const std::size_t known=out.size();
        add(joining,car.halfLength(),car.halfWidth());
        if (out.size()==known) continue;
        if (out.back().against && out.back().gap>0) out.back().gap+=car.arcLength*(1.f-car.progress)+(car.node<0 ? len(car.start-car.p) : 0.f);
        else out.pop_back();
    }
    if (game.race.finished()) {
        struct {V3 p,velocity{};float yaw=0;} lens{game.rig.lens.p-V3{0,0,1.f}};
        add(lens,FinishLens,FinishLens);
    }
}

// How sure the drivers of a level are in company, from 0 to 1. The best follow close and keep their line until somebody is beside them.
float craft(const Race& race) {
    return smooth(2.f,float(Race::levels.size()-1),float(race.skill));
}

// Drivers wheel to wheel both keep to a lane. The line returns with the gap.
float solitude(const Game& game,const Course& course,const Groove& groove,const Race::Rival& rival,const std::vector<Hazard>& hazards,const Hit& playerAxis,float playerAt) {
    float result=1;
    const Spec& s=spec(rival.car.model);
    // Measured from the racing line, so two who follow it aren't beside each other in a bend.
    const auto beside=[&](float distance,float offset) {return offset-commitment(rival,course)*groove.offset(distance);};
    const float own=beside(rival.progress.distance,rival.offset);
    const auto near=[&](float distance,float offset,const Vehicle& car,float speed,bool driver) {
        float ahead=distance-rival.progress.distance;
        if (course.circuit) ahead=std::remainder(ahead,course.length());
        const float gap=std::abs(ahead);
        const V3 p=car.p;
        const float aside=std::abs(beside(distance,offset)-own);
        // Another deck lies right above or below. A car further up a banked turn stands beside us.
        if (gap>200.f || std::abs(p.z-rival.car.p.z)>2.5f+.5f*aside) return;
        // Settle into a lane well before catching a slower car. One braking for the same corner a moment earlier isn't slower.
        // Whoever is in front keeps the line until somebody is about to come alongside.
        // Another rival in the bend already isn't slower either: what counts is the speed that the one behind will have there.
        const float dv=ahead>0 ? rival.speed-speed : speed-rival.speed,behind=ahead>0 ? rival.speed : speed;
        const auto pace=[&](float at) {int i;groove.cell(at,i);return groove.points[std::size_t(i)].pace;};
        const float first=pace(ahead>0 ? rival.progress.distance : distance),then=pace(ahead>0 ? distance : rival.progress.distance);
        const float there=!driver && first>0 ? behind*std::min(1.f,then/first)-(ahead>0 ? speed : rival.speed) : dv;
        const float closing=std::max(0.f,std::min({dv,there,dv+(ahead>0 ? car : rival.car).ax*gap/std::max(8.f,rival.speed)}));
        const float sure=craft(game.race);
        const float clear=(gap-.5f*(spec(rival.car.model).length+spec(car.model).length))*(ahead>0 ? 1.f : lerp(2.5f,8.f,sure));
        result=std::min(result,std::max(smooth(lerp(1.5f,.3f,sure)+1.2f*closing,lerp(8.f,2.f,sure)+2.5f*closing,clear),
            smooth(1.6f,.5f,aside)*smooth(.2f,1.5f,clear)*smooth(6.f,2.f,closing)));
    };
    const auto offset=[](const Vehicle& car,const Hit& at) {return cross(unit(at.tangent.xy()),(car.p-at.p).xy());};
    for (const auto& other:game.race.rivals) if (&other!=&rival && other.racing()) {
        const float at=other.progress.distance;
        if (other.loose>0 && std::abs(other.offset)-.5f*spec(other.car.model).width>axisAt(*game.city,course,at).halfWidth) continue; // Thrown off the road, in nobody's way.
        near(at,other.remote() ? offset(other.car,axisAt(*game.city,course,at)) : other.offset,other.car,other.speed,other.remote());
    }
    near(playerAt,offset(game.player,playerAxis),game.player,len(game.player.velocity.xy()),true);
    for (const Hazard& car:hazards) {
        const float closing=std::min(60.f,std::abs(car.along-rival.speed)),dv=rival.speed-car.along;
        const float clear=std::abs(car.gap)-.5f*s.length-car.length;
        // The line has the whole road as long as it is clear of this car where we meet it.
        float apart=std::abs(car.across)<.8f ? 1e6f : 0.f;
        if (dv>2.f) for (float end:{-1.f,0.f,1.f}) {
            const float place=groove.offset(rival.progress.distance+std::max(0.f,car.gap+end*(.5f*s.length+car.length+4.f))*rival.speed/dv);
            apart=std::min(apart,std::abs(place-car.lateral)-.5f*s.width-car.width);
        } else if (car.gap>0) apart=0;
        result=std::min(result,std::max(smooth(1.5f+1.2f*closing,8.f+2.5f*closing,clear),smooth(.5f,1.f,apart)));
    }
    return result;
}

// Share of the vehicle's real limit that this driver can use.
float nerve(float pace) {
    return std::min({.3f+.57f*pace,.91f+.06f*pace,1.f});
}

// Top speed a driver dares. In the streets it falls with the nerve as much as the speed in a corner does. A race track is wide and empty, there even beginners stay on the gas for most of it, only the slowest lift on the long bends.
float daring(bool track,const Spec& s,float skill) {
    return s.maxSpeed*(track ? 1.f-.25f*std::pow(1.f-skill,2.5f)-.025f*smooth(.55f,.46f,skill) : std::sqrt(skill));
}

// 1 for whoever brakes late and then loses their time in the bend, 0 for whoever is a little slower everywhere. On a race track the lower levels are of the first kind,
// or they would coast to a bend from far away, and whoever drives the same lap in another way would run into them.
float abruptness(int level) {
    constexpr std::array<float,Race::levels.size()> levels{1,1,1,.5f,0,0,0,0};
    return levels[std::size_t(std::max(0,level))];
}

// Share of the brakes that a driver uses before a bend, and of the grip in it.
float braking(float abrupt,float skill) {
    return .97f*lerp(skill,lerp(.7f,1.f,skill),abrupt);
}
float slowness(float abrupt) {return 1.f+.8f*abrupt;}
float cornering(float abrupt,float skill) {
    return .98f*std::pow(skill,slowness(abrupt));
}

// Seconds by which a driver brakes too early.
float early(float skill) {
    return std::min(.1f,1.04f-skill);
}

// What the hands of a very good driver still get wrong, by level. The same in every car.
struct Hand {
    float gas=0; // Seconds late on it after a slow bend.
    float brake=0; // Seconds early on it, beyond early().
    float apex=0; // Share of the way from the middle of the road to the line that they miss.
    float line=1; // Share of the way from the plain line to the best one that they know.
    float foot=0; // Share of the extra high-speed braking force the driver dares to use.
    float late(float speed) const {return gas*smooth(30.f,20.f,speed)*speed;} // In metres.
};
constexpr std::array<Hand,Race::levels.size()> hands{{{.line=0},{.line=.1f},{.line=.2f},{.line=.3f},{.line=.45f,.foot=.25f},{.line=.55f,.foot=.5f},{.line=.65f,.foot=.75f},{.line=.75f,.foot=1}}};

// How tight a bend is for a car this far from the middle. The inside is tighter.
float curve(const Groove::Point& point,float line,float offset) {
    return lerp(point.turn/std::max(.3f,1.f-point.turn*offset),point.bend,line);
}

float read(std::span<const float> table,float speed,float interval) {
    const float at=clamp(speed/interval,0.f,float(table.size()-1)-.001f);
    const int i=int(at);
    return lerp(table[i],table[i+1],at-float(i));
}

// Measure how much of cornerLimit(), brakeLimit() and driveLimit() the car really gives
// at each speed, with the same physics as in the player's hands.
struct Trial {
    static constexpr float Every=CarLimits::Every;
    std::array<float,13> corner{},brake{},gas{},lean{};
    float dive=0,squat=0; // Body angles per m/s² on the flat pad.
    float top=1,spin=1; // As in CarLimits.

    Trial(const Spec& s,const Handling& rules,float wet) {
        const City& pad=trialPad();
        const auto step=[&](Vehicle& v,float steer,float gas,float brake) {
            Controls c;
            c.analog=true;
            c.steer=steer;c.throttle=gas;c.brake=brake;
            integrateVehicle(v,c,pad,FixedDt,wet,rules);
            v.damage=Damage{};
            return len(v.velocity.xy());
        };
        const float air=.61f*s.drag/s.mass;
        const auto rolling=[&](float speed,float revs=.8f) {
            Vehicle v=spawnVehicle(s.model,{{7000,-9000,0},0,0});
            v.velocity={speed,0,0};
            v.parking=false;
            while (v.gear<int(s.ratios.size()) && s.ratios[v.gear]>0 && speed/s.rearRadius*s.finalDrive*s.ratios[v.gear-1]*60/Tau>revs*s.redline) ++v.gear;
            for (int i=0;i<4;++i) v.wheels[i].omega=speed/(i<2 ? s.frontRadius : s.rearRadius);
            return v;
        };
        const float fast=.95f*(s.maxSpeed>0 ? s.maxSpeed : 105.f);
        // The means of what came out at each speed.
        const auto collect=[](std::array<float,13>& table,const std::array<V2,13>& sums) {
            float last=0;
            for (std::size_t i=0;i<table.size();++i) if (sums[i].y>0 && last==0) last=sums[i].x/sums[i].y;
            for (std::size_t i=0;i<table.size();++i) last=table[i]=sums[i].y>0 ? sums[i].x/sums[i].y : last;
        };
        const auto cell=[](float speed) {return std::min<std::size_t>(12,std::size_t(speed/Every+.5f));};
        std::array<V2,13> sums{},roll{};
        // The best steady turn over the way of the wheel. Past it the front tires only scrub.
        for (std::size_t i=1;i<corner.size() && float(i)*Every<=fast;++i) {
            const float speed=float(i)*Every;
            for (float steer:{.7f,.85f,1.f}) {
                Vehicle v=rolling(speed);
                float turned=0,tail=0;
                V2 tilt{};
                const int settle=s.bike ? 130 : 60,held=40;
                for (int n=0;n<settle+held;++n) {
                    const float way=heading(v.velocity.xy()),now=step(v,steer,sat(.25f+.6f*(speed-len(v.velocity.xy()))),0);
                    tail=std::max(tail,std::abs(v.tail()));
                    if (n<settle) continue;
                    const float lateral=std::abs(wrapAngle(heading(v.velocity.xy())-way))/FixedDt*now;
                    turned+=lateral/cornerLimit(s,rules,now,wet);
                    tilt+=V2{std::abs(v.roll),lateral};
                }
                if (tail<.35f && turned/float(held)>sums[i].x) {
                    sums[i]={turned/float(held),1};
                    roll[i]=tilt;
                }
            }
        }
        collect(corner,sums);
        collect(lean,roll);
        // Sample pitch after the springs settle and below highway speeds, where
        // downforce contributes little. Hard braking and full power load different links.
        V2 braking{},launch{};
        sums={};
        Vehicle v=rolling(fast);
        for (int n=0;n<int(60/FixedDt);++n) { // Brakes that hold nothing would never get there.
            const float before=len(v.velocity.xy()),now=step(v,0,0,1);
            if (now<4) break;
            sums[cell(now)]+=V2{(before-now)/FixedDt/brakeLimit(s,rules,now,wet),1};
            if (n*FixedDt>.3f && now<36.f) braking+=V2{-v.pitch,-v.ax};
        }
        collect(brake,sums);
        sums={};
        v=rolling(0);
        for (int n=0;n<int(25/FixedDt) && len(v.velocity.xy())<fast;++n) {
            const float before=len(v.velocity.xy()),now=step(v,0,1,0);
            if (n*FixedDt>.3f && now<27.f) launch+=V2{v.pitch,v.ax};
            const float drag=air*now*now;
            if (everyday(s.model) || n>=12) sums[cell(now)]+=V2{now-before+FixedDt*drag,FixedDt*(driveLimit(s,rules,now,wet)+drag)}; // Include the full launch for everyday cars.
        }
        collect(gas,sums);
        dive=braking.x/std::max(1.f,braking.y);
        squat=launch.x/std::max(1.f,launch.y);
        // The last bit up to full speed takes minutes, so start where the formula ends and see what push is left there.
        top=s.maxSpeed>0 ? s.maxSpeed : 150;
        while (top>1 && driveLimit(s,rules,top,wet)<0) top-=.1f;
        v=rolling(top,.96f);
        for (int n=0;n<200;++n) step(v,0,1,0);
        const float before=len(v.velocity.xy());
        for (int n=0;n<40;++n) top=step(v,0,1,0);
        const float push=(top-before)/(40*FixedDt)+air*top*top,share=read(gas,top,Every);
        float low=.94f,high=1.06f;
        for (int n=0;n<16;++n) {
            const float middle=.5f*(low+high),speed=middle*top;
            (share*(driveLimit(s,rules,speed,wet)+air*speed*speed)>push ? low : high)=middle;
        }
        spin=.5f*(low+high);
    }
};

const Trial& trialOf(const Spec& s,const Handling& rules,bool wet) {
    struct Entry {Model model;Handling rules;bool wet;Trial trial;};
    thread_local std::vector<std::unique_ptr<Entry>> known;
    for (const auto& e:known) if (e->model==s.model && e->wet==wet && e->rules==rules) return e->trial;
    if (known.size()>=24) known.erase(known.begin());
    known.push_back(std::make_unique<Entry>(Entry{s.model,rules,wet,Trial(s,rules,wet ? 1.f : 0.f)}));
    return known.back()->trial;
}

} // namespace

CarLimits::CarLimits(const Spec& s,const Handling& rules,float wet,bool rough) : bike(s.bike),lift(.61f*s.downforce/s.mass),air(.61f*s.drag/s.mass) {
    const auto real=[&](std::array<float,13> Trial::* what,float speed) {
        if (rough) return 1.f;
        const float dry=read(trialOf(s,rules,false).*what,speed,Every);
        return wet>0 ? lerp(dry,read(trialOf(s,rules,true).*what,speed,Every),wet) : dry;
    };
    for (std::size_t i=0;i<(bike ? brakes.size() : corner.size());++i) {
        const float speed=float(i)*(bike ? Interval : CarInterval);
        corner[i]=real(&Trial::corner,speed)*cornerLimit(s,rules,speed,wet);
    }
    for (std::size_t i=0;i<brakes.size();++i) brakes[i]=real(&Trial::brake,float(i)*Interval)*brakeLimit(s,rules,float(i)*Interval,wet);
    for (std::size_t i=0;i<gas.size();++i) gas[i]=real(&Trial::gas,float(i)*Every);
    if (rough) return;
    const Trial& dry=trialOf(s,rules,false);
    top=dry.top;spin=dry.spin;
    if (wet>0) {
        const Trial& soaked=trialOf(s,rules,true);
        top=lerp(top,soaked.top,wet);spin=lerp(spin,soaked.spin,wet);
    }
}
float CarLimits::turning(float speed)const {return read({corner.data(),bike ? brakes.size() : corner.size()},speed,bike ? Interval : CarInterval);}
float CarLimits::stopping(float speed)const {return read(brakes,speed,Interval);}
// The engine gives a share of its push, and the air takes all of its own. The driven tires slip, so the engine is at its limit before the road says so.
float CarLimits::pulling(const Spec& s,const Handling& rules,float speed,float wet)const {
    const float wheels=speed*lerp(1.f,spin,smooth(.9f*top,top,speed));
    return read(gas,speed,Every)*(driveLimit(s,rules,wheels,wet)+air*wheels*wheels)-air*speed*speed;
}

const CarLimits& limitsOf(const Spec& s,const Handling& rules,float wet,bool rough) {
    wet=std::round(20.f*wet)/20.f; // A road dries a little with every step.
    struct Entry {Model model;Handling rules;float wet;bool rough;CarLimits limits;};
    thread_local std::vector<std::unique_ptr<Entry>> known;
    for (const auto& e:known) if (e->model==s.model && e->wet==wet && e->rough==rough && e->rules==rules) return e->limits;
    if (known.size()>=2*Race::Field) known.erase(known.begin());
    known.push_back(std::make_unique<Entry>(Entry{s.model,rules,wet,rough,CarLimits(s,rules,wet,rough)}));
    return known.back()->limits;
}

namespace {

constexpr int Farthest=4000; // Cells of the groove. No search goes on for longer, whatever the numbers say.

// Staying on the gas in a turn is worth many seconds to a fast car, but a beginner lifts there. Every level does it more than the one below.
float boldness(int level) {
    return sat(float(level)/float(Race::levels.size()-1));
}

// Those limits in the hands of one driver.
struct Grip {
    CarLimits car; // A passing forecast may look up another car and evict the cached entry.
    bool bike;
    float ease=0; // Hardest braking before a bend.
    float calm=0,soft=1; // In a steep turn the slow ones dare less, at most this much, and a share of what the car can do.
    float slow=1; // See slowness().
    float air,drive; // Drag per squared speed, and traction for each m/s² that presses the tires on the road.
    float bold=1; // 1 for whoever uses all of the gas that a turn leaves, 0 for whoever lifts there.
    Grip(const Spec& s,const Handling& handling,float water,float skill,float abrupt,float foot,bool rough=false) : car(limitsOf(s,handling,water,rough)),bike(s.bike),
        air(car.air),drive(driveLimit(s,handling,0,water)/Gravity) {
        const float base=car.stopping(20.f);
        const float most=lerp(base,std::max(base,std::ranges::max(car.brakes)),foot);
        const float firm=std::min(20.f,base);
        calm=lerp(lerp(std::min(12.f,firm),firm,abrupt),most,smooth(.7f,1.f,skill));
        ease=lerp(calm,lerp(firm,most,smooth(.35f,.9f,skill)),abrupt);
        soft=lerp(1.f,skill/lerp(.7f,1.f,skill),abrupt);
        slow=slowness(abrupt);
    }
    float stopping(float speed) const {return car.stopping(speed);}
    float brakes(float able,float slope) const {return lerp(std::min(ease,able),soft*std::min({calm,ease,able}),smooth(.03f,.1f,std::abs(slope)));}
    // Share of the weight that stays on the wheels over a crest.
    float weight(float speed,float crest) const {return crest>0 ? std::max(.1f,1.f-speed*speed*crest/(Gravity+car.lift*speed*speed)) : 1.f;}
    // Held in a turn that falls toward its inside by this slope, with a share of the grip.
    float held(float speed,float inward,float share,float crest) const {
        const float level=share*car.turning(speed)*weight(speed,crest);
        if (!bike && inward==0) return std::max(.5f,level);
        const float bite=level/(Gravity+car.lift*speed*speed);
        const float banked=bankedCorner(bite,inward,level-bite*Gravity);
        // Measured in the turns of the Speedway, this is what is left there of the formulas. Fast cars come closest.
        const float steep=bike ? .36f : lerp(.8f,.91f,smooth(55.f,90.f,speed))+.04f*smooth(95.f,110.f,speed);
        const float real=lerp(1.f,steep,sat(inward/speedway::Oval::turnSlope));
        return std::max(.5f,real*(bike ? banked : bankedLock(level,banked,inward,speed)));
    }
    // Share of the grip that a signed bend takes, per squared speed.
    float busy(float speed,float bend,float slope,float crest) const {return bend==0 ? 0 : std::abs(bend)/held(speed,std::copysign(slope,slope*bend),1.f,crest);}
    // What a bend leaves of the push of the engine, m/s². Measured on a level pad and in the turns of the Speedway.
    float driven(float push,float speed,float bend,float slope,float crest) const {
        const float left=weight(speed,crest);
        if (push>0) push*=left;
        if (bend==0) return push;
        const float speed2=speed*speed,aside=speed2*std::abs(bend),used=std::min(1.f,speed2*busy(speed,bend,slope,crest));
        if (bike) {
            if (push<=0.f) return push;
            // Full cornering asks for at most 90% of tire grip. At a minimum
            // the tire can deliver the straight-line thrust measured here.
            const float side=.90f*used,drag=air*speed2;
            const float grip=std::max(push+drag,drive*(Gravity+car.lift*speed2)*left);
            return std::min(push,std::max(0.f,grip*std::sqrt(1.f-side*side)-drag));
        }
        // A bank helps to turn, not to pull. Near the limit the tires scrub off speed as well, and more of it in a steep turn at full speed.
        const float level=std::min(1.f,aside/(car.turning(speed)*left));
        const float dry=(push>0 ? push*std::sqrt(1.f-level*level) : push)-lerp(.1f,.22f,sat(std::abs(slope)/.3f)*smooth(70.f,90.f,speed))*aside*used*used*used*used;
        const float inward=std::copysign(slope,slope*bend),flat=std::hypot(1.f,inward);
        // That is what a careful driver keeps to. The car can do more, except out of a slow bend. As in integrateVehicle: the closer the tires are to what they hold on the level,
        // the less gas they get, the driven ones share their grip with the turn, which an engine feels early that is nearly as strong as they are, and all of them scrub off a little speed.
        // Measured with thirty cars on a level pad, and with six in the turns of the Speedway.
        const float load=Gravity+car.lift*speed2,force=std::max(0.f,push+air*speed2);
        // A bank presses the tires on and carries part of the turn. Only the rest pushes them sideways, and leaves the outer ones less to carry.
        const float pressed=std::max(.3f,1.f+((Gravity+aside*inward)/flat-Gravity)/load),sideways=std::max(0.f,(aside-Gravity*inward)/flat);
        const float share=aside/(car.turning(speed)*std::pow(pressed,LoadFade))*lerp(.84f,1.f,std::min(1.f,sideways/std::max(.01f,pressed*aside)));
        const float engine=1.f-.8f*smooth(.55f,.95f,lerp(.97f,.925f,smooth(25.f,50.f,speed))*share);
        const float taken=std::min(1.f,sideways/(car.turning(speed)*left*std::pow(pressed,1.f+LoadFade))),most=std::min(.965f,taken),turn=std::sqrt(1.f-most*most);
        const float tires=lerp(1.f,turn,smooth(.65f,1.2f,force/(std::max(force,drive*load*pressed*left)*turn)));
        const float able=force*std::min(engine,tires)-air*speed2-sideways*(.015f+.04f*taken*taken*taken*taken);
        return lerp(std::min(dry,able),able,bold);
    }
    // What a signed bend leaves for crossing the road, to the right for 1 and to the left for -1. Below 0 for who is too fast for it and runs wide.
    float spare(float way,float speed,float bend,float slope,float crest) const {
        const float aside=way*speed*speed*bend,hold=held(speed,std::abs(slope)<.06f ? 0.f : std::copysign(slope,slope*bend),1.f,crest);
        // Whoever pushes down a bank takes weight off the tires.
        const float down=std::max(0.f,way*slope)/std::hypot(1.f,slope),load=Gravity/std::hypot(1.f,slope)+std::max(0.f,aside)*down+car.lift*speed*speed;
        return clamp((hold-aside)/(1.f+hold*down/load),-hold,2.f*hold);
    }
    // Square of the speed some metres before a point that is passed at speed2.
    // Tires still busy with the bend have less left to brake with.
    float before(float speed2,float bend,float slope,float crest,float metres,float share) const {
        const float v=std::sqrt(speed2),used=std::min(1.f,speed2*busy(v,bend,slope,crest));
        return speed2+2.f*metres*share*brakes(stopping(v)*weight(v,crest),slope)*std::sqrt(1.f-used*used);
    }
    // Square of the speed that carries a signed bend, with a share of the grip.
    float carry(float bend,float slope,float crest,float share,float bound2) const {
        bound2=std::min(200.f*200.f,bound2); // Faster than anything drives. Some ask without any bound, and the search below comes down from here.
        const float inward=std::copysign(slope,slope*bend);
        // A long steep turn is easy to hold, so every driver gets close to the limit there, much closer than in a street corner.
        const float all=.98f,steep=smooth(.06f,.3f,inward),brave=lerp(all,std::sqrt(all),steep);
        const float brisk=std::pow(std::min(1.f,share/all),1.f/slow); // The skill again.
        share=lerp(lerp(share,std::max(share,all*brisk),smooth(.03f,.1f,inward)),std::sqrt(all)*std::pow(brisk,.1f),steep);
        if (bike && crest==0) {
            const float radius=1.f/std::max(.0001f,std::abs(bend));
            float speed2=held(20.f,inward,share,0)*radius;
            for (int i=0;i<2;++i) speed2=held(std::sqrt(speed2),inward,share,0)*radius;
            return std::min(bound2,speed2);
        }
        // Grip can fall as the car speeds up, so feeding the last estimate back can alternate between too fast and too slow.
        // Close in from both sides instead. What the grip has left over is nearly a straight line in the squared speed.
        const float curvature=std::abs(bend);
        struct End {float speed2,left;};
        const auto at=[&](float speed2) {return End{speed2,held(std::sqrt(speed2),inward,share,crest)-speed2*curvature};};
        End high=at(bound2);
        if (high.left>=0) return bound2;
        // There it holds better again beyond 200 mph. Whoever dares less goes a little slower than the best, not all the way back to where their share holds.
        if (inward>.06f && share<brave) return std::min(bound2,carry(bend,slope,crest,all,std::max(bound2,130.f*130.f))*share/brave);
        End low=at(0);
        // A steep bank holds better again beyond 200 mph. Come down from the top to the fastest speed that holds.
        if (inward>.06f) for (float speed=std::sqrt(bound2)-5.f,tries=40;tries>0 && speed>60.f && low.speed2==0;speed-=5.f,--tries) {
            const End next=at(speed*speed);
            (next.left>=0 ? low : high)=next;
        }
        int stuck=0; // An end that stays for a second step counts half, or the other one would creep up to it.
        for (int i=0;i<10;++i) {
            const End next=at(lerp(low.speed2,high.speed2,low.left/(low.left-high.left)));
            if (std::abs(next.left)<.005f*next.speed2*curvature) return next.speed2;
            const int side=next.left>0 ? 1 : -1;
            if (side==stuck) (side>0 ? high : low).left*=.5f;
            (side>0 ? low : high)=next;
            stuck=side;
        }
        return low.speed2;
    }
};

// Everyone can hold the gas down, but beginners are a little slow on it out of a corner.
float pull(const Spec& s,const Handling& handling,float wet,float speed,float skill,bool rough=false) {
    return lerp(lerp(.9f,1.f,skill),1.f,smooth(12.f,36.f,speed))*limitsOf(s,handling,wet,rough).pulling(s,handling,speed,wet);
}

constexpr float Income=.03f; // Seconds of nitro that a driver counts on earning in each second of the race.

// The best know the course, so they keep the bottle for the places where it gains the most, for as long as such places are still to come.
bool worthNitro(const Groove::Point& here,int lapsLeft,float charge,float seconds,bool burning) {
    return here.rest+here.lap*float(lapsLeft)<NitroSeconds*charge+Income*seconds+(burning ? .25f : 0.f);
}

// Where a street car will be over the next few seconds, from the junction arc
// or lane it is really following rather than from its heading alone.
struct Forecast {
    static constexpr int Beats=32;
    static constexpr float Beat=.15f;
    std::array<V2,Beats+1> p{},facing{};
    std::array<float,Beats+1> z{};
    float halfLength=0,halfWidth=0;
};

// Sideways speed that full lock gives while threading past a car.
float squeeze(float speed) {
    return std::min(2.4f,lerp(.65f,.35f,smooth(3.f,7.f,speed))*speed);
}

// How fast the front wheels can bring the body round. At walking pace that takes metres, not moments.
float swingRate(const Spec& s,float speed) {
    return std::min(4.f,.95f*std::abs(speed)/s.wheelbase);
}

// Where the body points a moment from now, as sideways metres per metre
// ahead, on the way to a place this far across the road.
float steer(const Spec& s,float lean,float away,float speed,float eager,float most,float quick,float dt) {
    const float pace=std::max(.5f,speed);
    const float want=std::min(std::min(eager*std::abs(away),most)/pace,std::sqrt(1.5f*std::abs(away)/s.wheelbase));
    return approach(lean,std::copysign(want,away),std::min(quick/pace,swingRate(s,speed))*dt);
}

struct Step {
    float speed=0,offset=0,station=0,line=0;
    // Metres travelled and place across the road at each beat, for the others.
    std::array<V2,Forecast::Beats+1> path{};
    bool planned=false,waits=false;
};

// How fast each civilian will drive over those seconds: behind the car in
// front, up to a closed light, and slowing for the turn it has planned.
using Pace=std::array<float,Forecast::Beats+1>;
void trafficPace(const City& city,const std::vector<TrafficCar>& cars,const Race& race,double time,std::vector<Pace>& out) {
    struct Driver {float gap=1e6f,bar=1e6f,travelled=0,cruise=0,exit=0,ahead=1e6f;int leader=-1,node=-1;float leaderSpeed=0;bool left=false,waits=false,goes=false;};
    const auto effort=[](float v,float desired,float gap,float leading) {
        const float ratio=v/desired,want=2.f+std::max(0.f,1.5f*v+v*(v-leading)/std::sqrt(12.f)),pressure=want/std::max(.1f,gap);
        return clamp(1.5f*(1.f-ratio*ratio*ratio*ratio-pressure*pressure),-4.f,1.5f);
    };
    thread_local std::vector<Driver> drivers;
    drivers.assign(cars.size(),{});
    out.resize(cars.size());
    const std::vector<Whereabouts> places(cars.begin(),cars.end());
    for (std::size_t i=0;i<cars.size();++i) {
        const TrafficCar& c=cars[i];
        Driver& d=drivers[i];
        out[i].fill(c.speed);
        if (c.hold<0) continue;
        const V2 f=dir(c.yaw);
        const bool planned=c.next>=0 && c.arcLength>0;
        const float entry=c.node>=0 ? 0.f : planned ? len((c.start-c.p).xy()) : 1e6f;
        const float arc=planned ? c.arcLength*(1.f-(c.node>=0 ? c.progress : 0.f)) : 0.f;
        const V2 leaving=unit((c.end-c.c2).xy());
        const auto follow=[&](float gap,int leader,float speed) {
            if (gap<=-2.f || gap>=d.gap) return;
            d.gap=gap;d.leader=leader;d.leaderSpeed=speed;
        };
        for (std::size_t j=0;j<cars.size();++j) {
            if (!places[j].near(c)) continue;
            const TrafficCar& o=cars[j];
            if (j==i || std::abs(o.p.z-c.p.z)>4.f) continue;
            const float space=c.halfLength()+o.halfLength();
            const V2 toward=(o.p-c.p).xy();
            if (o.hold<0) {
                if (dot(toward,f)>0 && std::abs(cross(f,toward))<c.halfWidth()+o.halfWidth()+.3f) follow(dot(toward,f)-space,int(j),dot(o.velocity.xy(),f));
            } else if (o.road==c.road && o.forward==c.forward && o.lane==c.lane) {
                const float gap=(o.s-c.s)*(c.forward ? 1.f : -1.f)+(o.node>=0 ? o.progress*o.arcLength : 0.f)-(c.node>=0 ? c.progress*c.arcLength : 0.f);
                if (gap>0 && (o.node<0 || o.next==c.next || o.progress*o.arcLength<space)) follow(gap-space,int(j),o.speed);
            } else if (planned && o.road==c.next && o.node!=c.node) {
                const V2 past=(o.p-c.end).xy();
                if (dot(dir(o.yaw),leaving)>.6f && std::abs(cross(leaving,past))<2.f && dot(past,leaving)>-4.f) follow(entry+arc+dot(past,leaving)-space,int(j),o.speed);
            }
        }
        for (const auto& rival:race.rivals) {
            const V2 toward=(rival.car.p-c.p).xy();
            const Spec& s=spec(rival.car.model);
            if (std::abs(rival.car.p.z-c.p.z)<2.f && dot(toward,f)>0 && std::abs(cross(f,toward))<c.halfWidth()+.5f*s.width)
                follow(dot(toward,f)-c.halfLength()-.5f*s.length,-1,std::max(0.f,dot(rival.car.velocity.xy(),f)));
        }
        d.cruise=d.exit=c.desired;
        const Road& road=city.roads[c.road];
        if (c.node<0 && planned) {
            d.node=c.forward ? road.b : road.a;
            d.left=cross(f,leaving)<-.5f;
            const bool signal=city.nodes[d.node].signal;
            d.bar=entry-c.halfLength();
            const float bend=std::acos(clamp(dot(f,leaving),-1.f,1.f));
            d.exit=std::min(bend>.2f ? std::sqrt(2.5f*c.arcLength/bend) : signal ? 60.f/3.6f : c.desired,c.desired);
            d.ahead=entry;
            // Its brake lights show whether it means to stop for the junction.
            const float v=c.speed,desired=std::max(1.f,std::min(d.cruise,std::sqrt(d.exit*d.exit+4.f*entry)));
            const auto brakes=[&](float gap,float leading) {return effort(v,desired,gap,leading)<-.35f;};
            const bool open=!signal || signalAt(city,d.node,c.road,time,d.left)==Light::Green;
            if (d.bar<.25f*v*v+3.f*v+12.f && (v<.3f || brakes(d.bar,0))) {
                const bool other=d.gap<1e5f && brakes(d.gap,d.leader>=0 ? cars[d.leader].speed : d.leaderSpeed);
                d.goes=!c.braking;
                d.waits=open && c.braking && !other;
            }
            if (!signal && !d.waits && (d.goes || !stopRequired(city,d.node))) d.bar=1e6f;
        }
    }
    constexpr float dt=Forecast::Beat;
    for (int k=1;k<=Forecast::Beats;++k) for (std::size_t i=0;i<cars.size();++i) {
        Driver& d=drivers[i];
        const float v=out[i][k-1];
        if (cars[i].hold<0) continue;
        float gap=d.gap-d.travelled,leading=d.leaderSpeed;
        if (d.leader>=0) {gap+=drivers[d.leader].travelled;leading=out[d.leader][k-1];}
        else if (d.gap<1e5f) gap+=leading*float(k)*dt;
        const float bar=d.bar-d.travelled;
        if (bar>-1.f && bar<gap && bar<.25f*v*v+3.f*v+12.f &&
            (d.waits || !city.nodes[d.node].signal || (!d.goes && signalAt(city,d.node,cars[i].road,time+k*dt,d.left)!=Light::Green && bar>=.25f*v+v*v/6.f))) {gap=bar;leading=0;}
        const float left=d.ahead-d.travelled;
        const float desired=std::max(1.f,left>0 ? std::min(d.cruise,std::sqrt(d.exit*d.exit+4.f*left)) : d.ahead<1e5f ? d.exit : d.cruise);
        const float next=std::max(0.f,v+dt*effort(v,desired,gap,leading));
        d.travelled+=.5f*(v+next)*dt;
        out[i][k]=next;
    }
}

Forecast forecast(const City& city,const TrafficCar& car,const Pace& pace) {
    Forecast out;
    out.z.fill(car.p.z);
    const float climb=std::tan(car.pitch);
    out.halfLength=car.halfLength();
    out.halfWidth=car.halfWidth();
    out.p[0]=car.p.xy();
    out.facing[0]=dir(car.yaw);
    constexpr float dt=Forecast::Beat;
    const bool loose=car.hold<0,merging=loose && car.arcLength>0;
    V2 p=car.p.xy(),velocity=car.velocity.xy();
    float yaw=car.yaw,spin=car.yawRate,speed=car.speed,along=car.progress;
    bool turning=(car.node>=0 || merging) && car.progress<1.f;
    // Lanes bend and end in a planned turn, so follow them where they do.
    const Road* lane=car.node<0 && !loose && car.road>=0 && speed>.5f ? &city.roads[car.road] : nullptr;
    float sign=car.forward ? 1.f : -1.f,offset=lane ? sign*lane->laneOffset(car.lane) : 0.f,post=car.s;
    bool planned=car.next>=0;
    if (lane) {
        spin=0;
        velocity=dir(yaw)*speed;
        const float span=speed*Forecast::Beat*float(Forecast::Beats);
        if (dot(lane->tangent(clamp(post,0.f,lane->length())),lane->tangent(clamp(post+sign*span,0.f,lane->length())))>.9999f &&
            (car.next<0 || len((car.start-car.p).xy())>span+2.f)) lane=nullptr;
    }
    for (int k=1;k<=Forecast::Beats;++k) {
        if (!loose) {
            speed=.5f*(pace[k-1]+pace[k]);
            velocity=dir(yaw)*speed;
        }
        if (lane) {
            const float gap=dot((car.start.xy()-p),dir(yaw));
            const float next=post+sign*speed*dt;
            if ((planned && gap<speed*dt && len2(car.start.xy()-p)<900.f) || next<0 || next>lane->length()) {
                turning=planned;
                along=0;
                lane=nullptr;
            } else {
                post=next;
                const V2 forward=unit(lane->tangent(post).xy());
                const V3 middle=lane->at(post);
                p=middle.xy()+right(forward)*offset;
                out.z[k]=middle.z;
                yaw=heading(forward*sign);
                velocity=forward*(sign*speed);
                out.p[k]=p;
                out.facing[k]=dir(yaw);
                continue;
            }
        }
        if (turning) {
            const float limit=merging ? std::abs(car.desired) : car.desired;
            if (loose && speed<limit && !car.braking) speed=std::min(limit,speed+1.5f*dt);
            const V2 a=(car.c1-car.start).xy(),b=(car.c2-car.c1).xy(),c=(car.end-car.c2).xy();
            const auto slope=[&](float x) {return 3.f*lerp(lerp(a,b,x),lerp(b,c,x),x);};
            const float middle=std::min(1.f,along+.5f*speed*dt/std::max(.5f,len(slope(along))));
            const V2 tangent=slope(middle);
            along+=speed*dt/std::max(.5f,len(tangent));
            const V2 forward=unit(tangent);
            yaw=heading(forward)+(merging && car.desired<0 ? Pi : 0.f);
            p+=forward*(speed*dt);
            if (along>=1.f) {
                turning=planned=false;
                velocity=dir(yaw)*(merging && car.desired<0 ? 0.f : speed);
                spin=0;
                if (!loose) { // On along the road it turned into.
                    const int node=car.node>=0 ? car.node : car.forward ? city.roads[car.road].b : city.roads[car.road].a;
                    lane=&city.roads[car.next];
                    sign=lane->a==node ? 1.f : -1.f;
                    post=dot(p-city.nodes[node].p.xy(),lane->outwardAxis(node));
                    if (sign<0) post=lane->length()-post;
                    offset=dot(car.end.xy()-lane->at(post).xy(),right(unit(lane->tangent(post).xy())));
                }
            }
        } else if (loose && !merging) {
            const float v=len(velocity),slower=std::max(0.f,v-6.5f*dt);
            p+=velocity*(.5f*(v+slower)/std::max(.01f,v)*dt);
            velocity*=slower/std::max(.01f,v);
            yaw+=spin*dt;
            spin*=std::max(0.f,1.f-1.2f*dt);
        } else {
            // Lanes bend gently, so the car keeps turning as it does now.
            const float turn=spin*dt,s=std::sin(turn),c=std::cos(turn);
            velocity={velocity.x*c-velocity.y*s,velocity.x*s+velocity.y*c};
            yaw+=turn;
            p+=velocity*dt;
        }
        out.z[k]=out.z[k-1]+climb*len(p-out.p[k-1]);
        out.p[k]=p;
        out.facing[k]=dir(yaw);
    }
    return out;
}

// Gap between two boxes that both move in a straight line for one beat.
// Negative once they touch at any moment of it.
float sweptGap(V2 a0,V2 a1,V2 facing,float length,float width,V2 b0,V2 b1,V2 other,float otherLength,float otherWidth) {
    const V2 d0=b0-a0,d1=b1-a1;
    float gap=-1e6f;
    const auto test=[&](V2 axis) {
        const float from=dot(d0,axis),to=dot(d1,axis);
        const float apart=std::max(std::min(from,to),-std::max(from,to));
        gap=std::max(gap,apart-length*std::abs(dot(facing,axis))-width*std::abs(cross(facing,axis))-
                         otherLength*std::abs(dot(other,axis))-otherWidth*std::abs(cross(other,axis)));
    };
    test(facing);
    test(right(facing));
    test(other);
    test(right(other));
    const V2 travel=d1-d0;
    if (len2(travel)>.01f) test(right(unit(travel)));
    return gap;
}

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

// How the drivers of a level go for another car: the seconds they leave everybody alone after it, and how full the bottle has to be to pass somebody
// with it out of their slipstream, 2 for those who never do.
constexpr bool Feud=true; // Whether rivals also go for each other.
struct Temper {float rest,bottle;};
constexpr std::array<Temper,Race::levels.size()> tempers{{{0,2},{18,2},{14,2},{11,.8f},{9,.5f},{7,.3f},{6,.12f},{5,.12f}}};
constexpr std::size_t Closes=Race::levels.size(); // The first level that shuts the door on whoever comes past. Nobody yet, it costs them more places than it keeps.
constexpr float Around=1.2f; // The seconds it costs somebody to go round a car that has moved in front of them.
constexpr std::size_t Dives=3; // The first level that dives to the inside of a slow bend.
constexpr float Apart=.5f; // Metres between them and us on the way there.
constexpr float Costs=.3f; // Seconds that the way round the inside may cost.
constexpr float Level=2.f; // Level is who has their middle no more than so many metres ahead. With less they turn in on us, and both stand.
constexpr float Early=4.f; // Seconds before they turn in, at most. Begun sooner, they have the time to shut the door.
constexpr float Shown=1.f,Beside=.5f,Ahead=.4f; // Seconds in which they can see it coming before they turn in, and in which we have to be level by then, or we stay behind. And how far ahead of them the next one has to be, so that there is a place to win.

bool onInside(const Race::Rival& rival) {return rival.attack==Race::Rival::Attack::Dive;}

// Predict the usable lane and following speed before moving anyone. A car
// already alongside owns its strip of road until both bumpers have cleared.
Step plan(const Game& game,const Course& course,const Groove& groove,const Groove* innerLine,const Runout& runout,Race::Rival& rival,
          const Spec& performance,const Handling& rules,const std::vector<Hazard>& hazards,const std::vector<Forecast>& street,const std::array<Step,Race::Field-1>& decided,const Hit& playerAxis,float playerAt,float dt) {
    const Spec& s=spec(rival.car.model);
    const float distance=rival.progress.distance;
    const Hit axis=axisAt(*game.city,course,distance);
    const float v=rival.speed;
    const bool finished=rival.progress.finish>0,closed=course.closed(),equipped=!everyday(s.model);
    // Every street car they are about to meet makes them lift a little, so it costs them the time that it costs people.
    float wary=0;
    for (const Hazard& car:hazards) if (car.gap>0) wary+=std::max(0.f,1.f-car.gap/(3.f*std::max(1.f,v-car.along)));
    const float stretched=settled(groove,distance);
    // Until then nobody pulls out to pass or makes room for the player. Later they may go round somebody who never left.
    const bool launching=stretched<1 && game.race.elapsed<rival.reaction+7.f;
    // How well a driver handles street cars and nitro comes with the level, whatever pace the car needs for its time.
    constexpr std::array<float,Race::levels.size()> cares{0.f,.35f,.73f,1.f,1.f,1.f,1.f,1.f},lifts{.08f,.065f,.045f,.01f,.01f,.01f,.01f,.01f};
    const auto level=std::size_t(std::max(0,game.race.skill));
    const float care=cares[level],headway=lerp(.16f,.08f,craft(game.race)); // Seconds behind another opponent or the player.
    const Hand& hand=hands[level];
    const bool diving=onInside(rival); // Then the groove is the line for the inside, and they drive it whoever is near.
    const float alone=stretched*commitment(rival,course)*(1.f-hand.apex),line=diving ? stretched : alone*solitude(game,course,groove,rival,hazards,playerAxis,playerAt);
    const float talent=nerve(form(rival,course)),lifted=1.f-std::min(.4f,lifts[level]*wary),skill=talent*lifted;
    const float lineHere=groove.offset(distance);
    const auto shift=[&](float gap) {return line*(groove.offset(distance+gap)-lineHere);};
    // Look far enough ahead to brake for every bend within stopping range.
    // Racing leaves a little in hand. The hardest stop is kept for traffic.
    const float abrupt=closed ? abruptness(game.race.skill) : 0.f;
    Grip grip(performance,rules,game.weather.wet,skill,abrupt,hand.foot);
    grip.bold=boldness(game.race.skill);
    // Leave room to drop in behind traffic even on cold or wet tires.
    const float stoppingPower=std::min({grip.stopping(v),grip.stopping(.5f*v),grip.stopping(0)});
    for (const Hazard& car:hazards) if (car.gap>0 && car.gap<v*v/(2.f*std::min(12.f,stoppingPower))) grip.ease=std::min(grip.ease,18.f);
    const float share=cornering(abrupt,talent)*lifted,slowing=braking(abrupt,talent)*lifted;
    const float hardest=std::min(15.f,.94f*stoppingPower),firm=.87f*hardest;
    const float racing=slowing*std::min(grip.ease,stoppingPower); // As for a bend, and no harder than the car still can when it is slower.
    const float dodge=.6f*grip.car.turning(v);
    // Nitro and calm air may carry the car beyond its own top speed. Afterwards it rolls out instead of braking.
    const float draft=equipped ? slipstream(game,rival.car) : 0.f;
    float limit2=equipped && (rival.car.burn>0 || draft>0) ? 1.2f*performance.maxSpeed : std::max(daring(closed,performance,skill),v-2.f*dt);
    limit2*=limit2;
    int cellHere;
    groove.cell(distance,cellHere);
    // Work back from the far end of the braking distance to the car.
    const float at=groove.cell(distance,cellHere)+(early(skill)+hand.brake)*v/groove.step;
    const int first=int(at);
    int last=first+2+int(std::min(float(Farthest),(v*v/(1.8f*slowing*grip.brakes(stoppingPower,1))+6.f)/groove.step));
    // Rookies press the button as soon as they can. The best save it for a road that takes the speed for a while.
    const bool wise=care>=1 && !course.jump;
    const Groove::Point& now=groove.points[groove.index(cellHere)];
    // Tires that hold a bend or a light car have less left to brake with, whoever is in front.
    const float held=std::min(1.f,v*v*grip.busy(v,curve(now,line,rival.offset),now.fall(rival.offset),now.crest));
    const float brakes=grip.stopping(v)*grip.weight(v,now.crest)*std::sqrt(std::max(.1f,1.f-held*held));
    // The next driver in front, until we are clear of them. Behind them the air is calm. That counts near top speed, where the engine has little left to give.
    struct {const Vehicle* car=nullptr;float gap=1e6f,speed=0,halves=0;} front;
    const float bottle=tempers[level].bottle;
    const auto sight=[&](const Vehicle& car,float where) {
        float gap=where-distance;
        if (course.circuit) gap=std::remainder(gap,course.length());
        const float halves=.5f*(s.length+spec(car.model).length);
        if (gap>-halves-2.f && gap<front.gap && gap<v+10.f && std::abs(car.p.z-rival.car.p.z)<6.f) front={&car,gap,len(car.velocity.xy()),halves};
    };
    if (equipped && bottle<=1.f && v>.75f*performance.maxSpeed && hazards.empty() && !finished && !launching && (!course.jump || rival.progress.launched)) {
        if (game.race.player.finish<=0) sight(game.player,playerAt);
        for (const auto& other:game.race.rivals) if (&other!=&rival && other.racing() && other.loose<=0 && other.progress.finish<=0) sight(other.car,other.progress.distance);
    }
    const bool worth=worthNitro(now,std::max(0,course.laps-1-int(rival.progress.splits.size())),rival.car.nitro,
                                (course.length()*float(course.laps)-distance)/std::max(20.f,v),rival.car.burn>0);
    // Behind others the bottle fills by itself. What no longer fits in is lost, so then every good place will do.
    const bool brimming=(draft>0 || front.car) && rival.car.nitro>(rival.car.burn>0 ? .6f : .8f) && now.lap<.6f*groove.around;
    const bool charged=equipped && !finished && v>12.f && (wise ? (brimming || worth) && rival.car.nitro>(rival.car.burn>0 ? 0.f : NitroMinimum) :
                                               rival.car.nitro>(rival.car.burn>0 ? 0.f : .3f));
    const float rush=(wise ? .5f : 1.2f*care)*v/groove.step,gain=14.f*groove.step/std::max(1.f,v); // Cells in that time, and what each of them adds.
    if (charged) last+=int(std::min(float(Farthest),1.5f*rush));
    if (front.car) last+=int(std::min(float(Farthest),3.f*v/groove.step));
    if (!course.circuit) last=std::min(last,int(groove.points.size())-1-cellHere);
    float flat=front.car ? groove.step*float(last-first) : 0.f,steady=flat; // Metres until the next bend asks for the brakes, for somebody who goes flat out from here and at this speed.
    const float top2=limit2;
    const V2 chord=axleChord(*game.city,course,groove,distance,rival.offset,line,.5f*s.wheelbase);
    float lean=clamp(std::tan(wrapAngle(rival.car.yaw-heading(chord))),-1.5f,1.5f); // Sideways metres per metre ahead.
    // After a contact they go on with the sideways speed that it left them. Only their tires bring back what it took, and no hit is undone for nothing.
    if (const V2 along=unit(chord),travel=rival.car.velocity.xy(); rival.car.clean<1.5f*dt) lean=clamp(cross(along,travel)/std::max(.5f,dot(along,travel)),-1.5f,1.5f);
    float bound=top2,beyond=top2,rightward=0,leftward=0; // How much tighter than the line to turn from here on, to stay on the road all the way.
    bool runway=charged;
    for (int i=last;i>=0;--i) {
        const auto& point=groove.points[groove.index(cellHere+i)];
        const float reach=std::max(float(i)*groove.step,.35f*v+1.f);
        float place=rival.offset+line*(point.offset-lineHere)+lean*reach;
        if (diving) place=lerp(place,clamp(point.offset,point.low,point.high),std::min(1.f,reach/(1.2f*v))); // They are back on it when they turn in.
        rightward=std::max(rightward,2.f*(point.low-place)/(reach*reach));
        leftward=std::max(leftward,2.f*(place-point.high)/(reach*reach));
        const float free=curve(point,line,rival.offset),bent=std::abs(free+rightward)>std::abs(free-leftward) ? free+rightward : free-leftward,fall=point.fall(rival.offset+line*(point.offset-lineHere));
        const float metres=std::max(.5f*groove.step,groove.points[groove.index(cellHere+i+1)].run-point.run);
        bound=grip.carry(bent,fall,point.crest,share,i<last ? grip.before(bound,bent,fall,point.crest,metres,slowing) : top2);
        if (i==first) limit2=std::min(top2,lerp(bound,beyond,at-float(first)));
        if (const float faster=v+gain*float(i-first); i>first && float(i-first)<rush) runway&=bound>=std::min(top2,faster*faster);
        if (const float faster=std::min(v+8.f*groove.step/std::max(1.f,v)*float(i-first),1.1f*performance.maxSpeed); front.car && i>first && bound<std::min(top2,faster*faster)) flat=groove.step*float(i-first);
        if (front.car && i>first && bound<.94f*v*v) steady=groove.step*float(i-first);
        beyond=bound;
    }
    limit2=std::min(limit2,bound);
    if (const float late=hand.late(v);late>0) { // Still the least that the bend allowed since then.
        int then;
        const float part=groove.cell(distance-late,then);
        const auto limit=[&](int i) {const auto& point=groove.points[groove.index(i)];return grip.carry(curve(point,line,rival.offset),point.fall(line*point.offset),point.crest,share,top2);};
        limit2=std::min(limit2,lerp(limit(then),limit(then+1),part));
        for (int cells=int(part+late/groove.step),k=1;k<=cells;++k) limit2=std::min(limit2,limit(then+k));
    }
    // Is the road long enough to get past somebody who goes on as now? In the wind beside them, with the speed from the tow, and with the bottle or without.
    const auto gains=[&](float need,bool flame) {
        thread_local Vehicle push;
        push.model=performance.model;push.yaw=0;push.burn=1;
        constexpr float beat=.25f;
        const float haste=clamp(front.car->ax,0.f,12.f);
        float mine=v,theirs=front.speed,charge=rival.car.nitro,run=0;
        for (int i=0;i<18;++i) {
            // Beside them the road bends as it does, without a line of our own through it. That costs speed.
            const auto& point=groove.points[groove.index(cellHere+first+int(run/groove.step))];
            float faster=grip.driven(pull(performance,rules,game.weather.wet,mine,skill),mine,curve(point,0,rival.offset),point.fall(rival.offset),point.crest)-Gravity*axis.tangent.z;
            if (flame) {
                push.velocity={mine,0,0};
                faster+=nitroPush(push,performance);
                if ((charge-=beat/NitroSeconds)<0) return false;
            }
            const float next=mine+faster*beat;
            theirs=std::max(theirs,std::min(performance.maxSpeed,theirs+haste*beat));
            run+=.5f*(mine+next)*beat;
            need-=(.5f*(mine+next)-theirs)*beat;
            mine=next;
            if (run+std::max(0.f,mine*mine-top2)/(1.8f*brakes)>flat) return false;
            if (need<=0) return true;
        }
        return false;
    };
    bool tow=false,strike=false,flame=false; // Stay in the calm air, pull out and go past, and the bottle for it.
    if (front.car) {
        const float need=front.gap+front.halves+lerp(9.f,2.f,craft(game.race)); // The best see a chance that is just long enough.
        const bool ready=equipped && rival.car.nitro>(rival.car.burn>0 ? .02f : bottle);
        strike=gains(need,false);
        // Whoever burns already and gets closer sees it through.
        if (!strike && ready) strike=flame=(rival.car.burn>0 && v>front.speed+1.f) || gains(need,true);
        tow=steady>3.f*v; // Closer to the brakes go beside them, as anywhere else.
        // About to lose the calm air: hold on with the bottle.
        const float clear=front.gap-front.halves;
        if (!strike && tow && ready && front.speed>v+.5f && clear+front.speed-v>22.f) flame=true;
    }
    const float cruise=std::sqrt(limit2);
    const float parade=closed ? 32.f : 18.f; // A fast track needs room to slow down in front of those still racing.
    float target=finished ? std::min(cruise,parade) : cruise;
    float brake=brakes;
    if (finished && !course.circuit) {
        // All sprint finishes have at least 270 m remaining on the final road.
        // Leave the center clear and stop short of the next intersection.
        // Roll on that far even after crossing the line in a crowd.
        const float remaining=course.length()+245.f-distance;
        target=std::min(8.f,std::sqrt(4.f*std::max(0.f,remaining)));
        brake=std::max(2.f,v*v/(2.f*std::max(.25f,remaining)));
    } else if (finished && game.race.finished()) {
        // Everyone home: pull up. Until then keep rolling, clear of a lapped player.
        target=0;
        brake=5.f;
    } else if (finished && v>parade && v<=cruise) brake=closed ? 2.5f : 4.f;

    // Whoever sets our pace does so only for as long as we are behind them, in this strip of road.
    const float unhindered=target;
    // What the next bends allow on the racing line, for a driver who left it for company.
    float freed=top2;
    if (line<.9f*alone) for (int i=last;i>=0;--i) {
        const auto& point=groove.points[groove.index(cellHere+i)];
        const float bent=curve(point,alone,rival.offset),fall=point.fall(rival.offset+alone*(point.offset-lineHere));
        const float metres=std::max(.5f*groove.step,groove.points[groove.index(cellHere+i+1)].run-point.run);
        freed=grip.carry(bent,fall,point.crest,share,i<last ? grip.before(freed,bent,fall,point.crest,metres,slowing) : top2);
    }
    const bool costly=line<.9f*alone && std::sqrt(freed)>1.03f*cruise;
    float slowLow=1e6f,slowHigh=-1e6f;
    const auto behind=[&](float low,float high) {slowLow=std::min(slowLow,low);slowHigh=std::max(slowHigh,high);};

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
    const float paved=std::min({room(axis,s),room(mid,s),room(far,s)});
    const float limit=closed ? std::min(lerp(1e2f,2.6f,smooth(.1f,.5f,bend)),paved) : lerp(paved,std::min(1.65f,paved),bend);
    // Careful drivers keep to the right, where others come the other way.
    const bool shared=!closed && !game.city->roads[axis.road].oneWay && !game.traffic.cars.empty();
    const float brave=shared ? smooth(0.f,.3f,commitment(rival,course)) : 1.f;
    const float lane=std::min(limit,s.bike ? 1.4f : 1.62f);
    // Limits ahead move with the line, so nobody is squeezed at the apex.
    float low=-1e6f,high=1e6f,lowest=-1e6f,highest=1e6f; // And the road itself.
    for (int i=0;i<Farthest && float(i)*groove.step<=std::max(4.f,1.15f*v);i+=2) {
        const auto& point=groove.points[groove.index(cellHere+i)];
        lowest=std::max(lowest,point.low);
        highest=std::min(highest,point.high);
        const float drift=diving ? 0.f : line*(point.offset-lineHere); // Beside somebody they have the whole inside.
        low=std::max(low,lerp(-lerp(lane,limit,brave),point.low,line)-drift);
        high=std::min(high,lerp(limit,point.high,line)-drift);
    }
    if (low>high) low=high=.5f*(low+high);
    struct Block {float low,high,time;bool oncoming=false;};
    std::vector<Block> blocks;
    // Half the width a pack will have through the next few seconds of road.
    float tight=1e6f;
    for (int i=0;i<Farthest && float(i)*groove.step<std::max(18.f,1.8f*v);i+=2) {
        const auto& point=groove.points[groove.index(cellHere+i)];
        tight=std::min({tight,closed ? (std::abs(point.turn)>.02f ? 2.6f : 1e2f) : std::abs(point.turn)>.04f ? 1.65f : 1e2f,point.high,-point.low});
    }
    // The lane to hold in company. On a race track stay where we are, but not low on a bank, and file in twos before a tight corner.
    const bool wide=closed && tight>2.6f;
    const auto file=[&](float toward) {return wide ? (finished ? low : now.oval && !s.bike ? std::max(0.f,rival.offset) : rival.offset) : std::copysign(finished ? std::min(limit,2.7f) : lane,toward);};
    float side=lerp(1.f,rival.offset,brave); // Sign of that lane.
    float left=-1e6f,rightEdge=1e6f; // Set by whoever is alongside.
    float touchLeft=-1e6f,touchRight=1e6f; // The same for a car right beside us, up to its body.
    float passLow=-lane,passHigh=lane,beside=1e6f;
    float passGap=1e6f,passLeft=1e6f,passRight=-1e6f;
    bool passStopped=false;
    float clearance=1e6f;
    // The lane this driver is about to settle into, before anyone is close.
    const float resting=clamp(lerp(wide ? rival.offset : std::copysign(lane,side),lineHere,line),low,high);
    const auto gapTo=[&](float other) {
        float gap=other-distance;
        if (course.circuit) gap=std::remainder(gap,course.length());
        const float base=course.circuit ? std::max(0.f,distance)+course.length() : distance;
        return distance<0 || other<0 ? gap : groove.run(base+gap)-groove.run(base);
    };
    // On a narrow street, who comes the other way next: how far away and how fast.
    float meet=1e6f,coming=0;
    if (shared && tight<3.4f) for (const Hazard& car:hazards) if (car.against && car.gap>0 && car.gap<meet) {
        meet=car.gap;
        coming=std::max(0.f,-car.along);
    }
    struct Racer {float gap,place,speed,length,width,body,slide=0;const Step* step=nullptr;}; // Body: how near our middle may come to theirs.
    thread_local std::vector<Racer> company;
    company.clear();
    // Go for whoever is about to take our place, or whose place we want, but only where that keeps it or wins it.
    using Attack=Race::Rival::Attack;
    const Temper& temper=tempers[level];
    struct Prey {int who=Race::Rival::Nobody;const Vehicle* car=nullptr;float gap=0,place=0,along=0,slide=0,halves=0,widths=0,low=0,high=0;} prey; // Slide: how fast they move to the side. Low and high: the road where they are.
    float inward=0; // To which side the inside of the bend is that we dive for.
    bool through=false,running=false; // They have turned in, and we are beside them. Before that, whether we still have to get there. That takes the bottle.
    rival.rest=std::max(0.f,rival.rest-dt);
    const auto leave=[&] {rival.attack=Attack::None;rival.attacking=rival.level=rival.pushing=0;rival.rest=temper.rest*(1.f+.03f*float(&rival-game.race.rivals.data()));}; // The target stays known until then.
    const auto across=[&](const Prey& other) {return other.place-shift(other.gap)-rival.offset;};
    bool able=level>=std::min(Closes,Dives) && !finished && !launching && !s.bike && rival.loose<=0 && !rival.car.wreck.safe() && distance>groove.opened && !course.jump &&
        (rival.attack!=Attack::None || (rival.rest<=0 && v>15.f));
    if (able) {
        for (const Hazard& danger:hazards) able=able && (danger.gap<-15.f || danger.gap>20.f+2.5f*std::max(5.f,v-danger.along));
        // Four at a time in the whole field.
        able=able && std::count_if(game.race.rivals.begin(),game.race.rivals.end(),[&](const auto& other) {return &other!=&rival && other.racing() && other.loose<=0 && other.attack!=Attack::None;})<4;
    }
    // Everybody else in reach, by one rule for the player, friends and rivals, and by what a driver can see. Leave alone who has crashed, slides, is off the road,
    // out of the race or not through the first bend, or was in somebody's way just now.
    const auto look=[&](int who) {
        Prey out;
        const bool player=who==Race::Rival::Player;
        const Race::Rival* other=player ? nullptr : &game.race.rivals[std::size_t(who)];
        if (other==&rival || (other && (!other->racing() || other->loose>0))) return out;
        const bool person=player || other->remote();
        const Vehicle& car=player ? game.player : other->car;
        const float where=player ? playerAt : person ? distanceOf(*game.city,course,other->progress,car) : other->progress.distance;
        if (std::abs(where-distance)>40.f || where<groove.opened || std::abs(car.p.z-rival.car.p.z)>2.f) return out;
        const Spec& shape=spec(car.model);
        const V2 travel=car.velocity.xy();
        if ((player ? game.race.player.finish : other->progress.finish)>0 || shape.bike || car.wreck.safe() || car.overboard || car.freeMotion() ||
            (rival.attack==Attack::None && (car.clean<2.f || len(travel)<12.f)) || len(travel)<4.f || dot(unit(travel),dir(car.yaw))<.94f) return out;
        for (const auto& third:game.race.rivals) // One at a time, and then some peace.
            if (&third!=&rival && third.target==who && third.loose<=0 && third.racing() && (third.attack!=Attack::None || third.rest>.6f*temper.rest)) return out;
        int cell;
        groove.cell(where,cell);
        const auto& spot=groove.points[groove.index(cell)];
        Prey seen{who,&car,gapTo(where),0,0,0,.5f*(s.length+shape.length),.5f*(s.width+shape.width),spot.low,spot.high};
        if (person) {
            const Hit at=player ? playerAxis : axisAt(*game.city,course,where);
            const V2 forward=unit(at.tangent.xy()),delta=(car.p-at.p).xy();
            seen.gap=gapTo(where+dot(forward,delta));seen.place=cross(forward,delta);seen.along=dot(forward,travel);seen.slide=cross(forward,travel);
        } else {seen.place=other->offset;seen.along=other->speed;seen.slide=dot(travel,spot.side);}
        return std::abs(seen.place)<axis.halfWidth ? seen : out;
    };
    if (able) {
        // Seconds until somebody has to brake for a bend, or is home.
        float until=(course.length()*float(course.laps)-distance)/std::max(5.f,v),slowest=.9f*v;
        for (int i=0;i<Farthest && float(i)*groove.step<3.5f*v;++i) {
            const auto& point=groove.points[groove.index(cellHere+i)];
            if (point.pace>slowest+1.f && slowest<.9f*v) break; // Out of the bend again.
            if (point.pace<=0 || point.pace>slowest) continue;
            slowest=point.pace;
            until=(float(i)*groove.step-(v*v-slowest*slowest)/(2.f*racing))/std::max(5.f,v);
        }
        // The next slow bend with room on the inside, all in metres from here.
        struct {float from=1e6f,in=1e6f,apex=1e6f,out=1e6f;const Groove::Dive* dive=nullptr;} door;
        if (innerLine) for (const auto& dive:innerLine->dives) {
            float out=float(dive.out)*innerLine->step-distance;
            if (course.circuit) out-=course.length()*std::floor(out/course.length());
            const auto to=[&](int i) {return out-float(dive.out-i)*innerLine->step;};
            if (out>0 && out<door.out) door={to(dive.from),to(dive.in),to(dive.apex),out,&dive};
        }
        // To look ahead: both go flat out from now on, and nobody counts on a mistake of the other.
        constexpr float Beat=.1f;
        thread_local std::vector<float> ourRoad,theirRoad;
        // Predict the other driver's best effort on their own tires and engine.
        const auto brakesOf=[&](const Groove& road,std::vector<float>& most,float far,const Grip& tires,float ceiling) {
            most.resize(std::size_t(far/road.step)+2);
            float bound=ceiling;
            for (int i=int(most.size())-1;i>=0;--i) {
                const auto& point=road.points[road.index(cellHere+i)];
                const float bent=curve(point,1,0),fall=point.fall(point.offset),metres=std::max(.5f*road.step,road.points[road.index(cellHere+i+1)].run-point.run);
                bound=tires.carry(bent,fall,point.crest,share,i+1<int(most.size()) ? tires.before(bound,bent,fall,point.crest,metres,slowing) : ceiling);
                most[std::size_t(i)]=std::sqrt(bound);
            }
            return [&,step=road.step](float metres,float speed) {return most[std::min(most.size()-1,std::size_t(std::max(0.f,metres+(early(skill)+hand.brake)*speed)/step))];};
        };
        const auto next=[&](const Spec& engine,float speed,float most) {return std::min(speed+pull(engine,rules,game.weather.wet,speed,skill)*Beat,most);};
        const auto burnt=[&](float speed) {
            thread_local Vehicle push;
            push.model=performance.model;push.yaw=0;push.burn=1;push.velocity={speed,0,0};
            return nitroPush(push,performance)*Beat;
        };
        // Would we be level with them in time, with the bottle until the brakes or without, and is there a place in front of them?
        const auto reaches=[&](const Prey& seen,float room,bool flame) {
            const Spec& other=everyday(seen.car->model) ? spec(seen.car->model) : performance;
            const Grip tires(other,rules,game.weather.wet,skill,abrupt,hand.foot);
            const float ceiling=everyday(other.model) ? other.maxSpeed*other.maxSpeed : top2;
            const auto ourMost=brakesOf(*innerLine,ourRoad,door.apex,grip,top2);
            const auto theirMost=brakesOf(groove,theirRoad,door.apex,tires,ceiling);
            float charge=flame ? rival.car.nitro : 0.f,mine=0,his=seen.gap,ours=v,theirs=seen.along,fastest=0,near=0,time=0;
            for (;his<door.in && time<=Early;time+=Beat) {
                if (charge>0) {
                    ours+=burnt(ours);
                    charge-=Beat/NitroSeconds;
                }
                if (ourMost(mine,ours)<std::min(ours,theirMost(mine,ours))-4.f) return false; // This way round has a bend of its own.
                ours=next(performance,ours,ourMost(mine,ours));
                theirs=next(other,theirs,theirMost(his,theirs));
                fastest=std::max(fastest,theirs);
                mine+=ours*Beat;
                his+=theirs*Beat;
                near=his<mine ? near+Beat : 0.f; // All the way, since it never goes quite as planned.
            }
            return time<=Early && near>=Beside && room>Ahead*fastest && time>=Shown+.3f+std::abs(innerLine->offset(distance)-rival.offset)/3.f;
        };
        // The seconds until their bumper is at ours, and until they are past, if that is before the next bend. Whose nitro burns has it all the way.
        const auto comes=[&](const Prey& seen) {
            struct {float here=1e6f,past=1e6f;} at;
            const float far=std::min(6.f,until)*v;
            const auto most=brakesOf(groove,ourRoad,far+50.f,grip,top2);
            float mine=0,his=seen.gap,ours=v,theirs=seen.along;
            for (float time=Beat;mine<far && at.past>1e5f;time+=Beat) {
                ours=next(performance,ours,most(mine,ours));
                theirs=next(everyday(seen.car->model) ? spec(seen.car->model) : performance,theirs+(seen.car->burn>0 ? burnt(theirs) : 0.f),most(his,theirs));
                mine+=ours*Beat;
                his+=theirs*Beat;
                if (at.here>1e5f && his-mine>-seen.halves) at.here=time;
                if (his>mine) at.past=time;
            }
            return at;
        };
        // The metres to the next one in front, without the one we go for.
        const auto others=[&](int but) {
            struct {float behind=1e6f,ahead=1e6f;} near;
            for (int who=Race::Rival::Player;who<int(game.race.rivals.size());++who) {
                const Race::Rival* other=who<0 ? nullptr : &game.race.rivals[std::size_t(who)];
                if (who==but || other==&rival || (other && !other->racing())) continue;
                if (const float gap=gapTo(other ? other->progress.distance : playerAt);gap<0) near.behind=std::min(near.behind,-gap/std::max(5.f,v));
                else near.ahead=std::min(near.ahead,gap);
            }
            return near;
        };
        const bool going=rival.attack!=Attack::None;
        float nearest=1e6f;
        for (int who=Race::Rival::Player;who<int(game.race.rivals.size());++who) {
            if (going ? who!=rival.target : !Feud && who>=0 && !game.race.rivals[std::size_t(who)].remote()) continue;
            const Prey seen=look(who);
            if (!seen.car) continue;
            const float away=across(seen),apart=std::abs(away),closing=seen.along-v,bumper=std::abs(seen.gap)-seen.halves;
            const bool hit=rival.car.wreck.by==who && rival.car.wreck.touched<rival.attacking;
            if (going) {
                prey=seen;
                rival.attacking+=dt;
                if (diving) {
                    through=door.from<=0 && seen.gap>=door.in;
                    inward=door.dive ? door.dive->way : 0.f;
                    if (!through) rival.level=seen.gap<Level ? rival.level+dt : 0.f;
                    if (hit) rival.pushing+=dt;
                    running=!through && seen.gap>.5f*Level;
                    // Over when one is past the other, at the end of the bend, or as soon as we would not be beside them in time.
                    if (door.from>0 || seen.gap<-1.1f*seen.halves || (through && seen.gap>1.1f*seen.halves) || rival.pushing>1.f ||
                        rival.level+std::max(0.f,door.in-seen.gap)/std::max(5.f,seen.along)<Beside-dt) leave();
                    break;
                }
                // Over once they are beside us, give it up or have gone to the other side. We move over once, not twice.
                if (rival.attacking>3.5f || seen.gap>-.8f*seen.halves || bumper>30.f || (rival.attacking>.6f && closing<-1.f) || (rival.attacking>1.2f && apart>.6f*seen.widths) || hit) leave();
                break;
            }
            const auto go=[&](Attack kind) {nearest=bumper;rival.attack=kind;rival.target=who;prey=seen;};
            // They come up beside our line and would be past before the next bend. Shut the door while they still see it for a second,
            // and only if there is no time left for them to go round us.
            if (level>=Closes && seen.gap<0 && bumper<25.f && closing>.3f && apart>1.2f && apart<seen.widths+2.2f && bumper<nearest &&
                (away>0 ? rival.offset-now.low : now.high-rival.offset)>.4f && grip.spare(std::copysign(1.f,away),v,curve(now,line,rival.offset),now.fall(rival.offset),now.crest)>3.f)
                if (const auto [here,past]=comes(seen);here>Shown && past<1e5f && past+Around>until && apart<3.f*here-.5f) go(Attack::Close);
            // Close behind them before a slow bend, and they leave the inside open: dive in there. Not yet at friends, whose cars we see late.
            if (level>=Dives && door.from<=0 && door.in>seen.gap && seen.gap>1.f && bumper<30.f && bumper<nearest && !(who>=0 && game.race.rivals[std::size_t(who)].remote()) &&
                (door.dive->way>0 ? highest-seen.place : seen.place-lowest)>seen.widths+Apart && door.dive->cost<Costs) if (const float room=others(who).ahead-seen.gap; reaches(seen,room,false) || (equipped && rival.car.nitro>std::max(NitroMinimum,bottle) && reaches(seen,room,true))) {go(Attack::Dive);inward=door.dive->way;}
        }
    }
    flame|=equipped && running;
    if (rival.attack!=Attack::None && !prey.car) leave();
    else if (rival.attack==Attack::None && rival.rest<=0) rival.target=Race::Rival::Nobody;
    const bool hunting=rival.attack!=Attack::None;
    const Vehicle* met=nullptr; // Whose car consider() looks at.
    struct {float room=1e6f,aside=0,lead=0,heeled=1e6f;} pressing; // On the way out of somebody's lane to get past: metres to their bumper and to the side, their speed, and ours if we stayed.
    float wake=1e6f,crowd=1e6f; // Where the calm air is, across the road, and how fast whoever is too close to get in behind them drives.
    // At full speed with the road clear ahead, going off the gas is enough to get the distance back or to file in. Nobody behind expects brakes there.
    const float coast=tow ? v-4.f*dt : 0.f;
    const auto lift=[&](float lead) {return std::max({0.f,lead-2.5f,coast});};
    const auto consider=[&](float gap,float place,float otherSpeed,float length,float width,bool driver,bool stopped=false,bool thrown=false) {
        // Whoever was thrown off the line does not file in with the others, so all that counts is where they are.
        const float lateral=place-shift(gap),merged=thrown ? lateral : clamp(place,-tight,tight)-shift(gap);
        const float reach=.5f*(s.length+length)+.75f+turnGap;
        const float space=.5f*(s.width+width)+(s.bike ? (driver ? .9f : 1.35f) : .46f);
        const float dv=v-otherSpeed;
        const float margin=gap-reach;
        const float body=driver ? space : .5f*(s.width+width)+.12f; // A person gets the whole margin.
        if (std::abs(gap)<60.f) company.push_back({gap,place,otherSpeed,.5f*(s.length+length)+.4f,.5f*(s.width+width)+.12f,body});
        float separation=std::abs(lateral-rival.offset);
        if (std::abs(gap)<.5f*(s.length+length)+.5f) {
            if (lateral>rival.offset) touchRight=std::min(touchRight,lateral-body);
            else touchLeft=std::max(touchLeft,lateral+body);
        }
        // Reserve space beside us and check the mirrors before pulling out.
        // In a jam the car in front merges first.
        // Let in who has to get back from the other side before they meet that car.
        const bool lets=!driver && place<-.5f && rival.offset>.2f && gap<meet && meet-gap<3.5f*(std::max(0.f,otherSpeed)+coming)+10.f;
        // Whoever comes up from behind has the lane if they would be beside us in 1.5 s, also with the speed that they gain meanwhile.
        const float mirror=v<4.f ? -.75f*reach : -reach-1.5f-std::max(0.f,1.125f*clamp(met->ax-rival.car.ax,0.f,10.f)-1.5f*dv);
        if (!(launching && driver) && gap>=mirror &&
            margin<1.5f+.75f*std::max(0.f,dv) && separation>.75f*space) {
            if (lateral>rival.offset) rightEdge=std::min(rightEdge,lateral-space);
            else left=std::max(left,lateral+space);
            // File in where the road ahead is too narrow for two, or for two and those who come the other way.
            const bool squeezed=std::max(std::abs(place),std::abs(rival.offset))>tight+.25f &&
                (tight<3.4f || std::abs(clamp(place,-tight,tight)-clamp(rival.offset,-tight,tight))<space);
            // Two locked side by side through a bend would both be slow. Whoever is behind tucks in, unless they are about to be past, or know that the road is long enough for it.
            // In town not in front of a tight corner: two rows get through it sooner than one, and tucking in there stops everybody behind.
            const bool locked=costly && (closed || tight>=3.4f) && !driver && gap>1.2f*dv && !(strike && tow && met==front.car);
            // On a race track that takes no brakes until the bend itself asks for them.
            const bool narrow=(closed && !wide) || squeezed,gently=closed && cruise>=v;
            if (!thrown && gap>0 && otherSpeed>2.f) {
                if (lets || (narrow && !gently) || (locked && !gently && !tow)) beside=std::min(beside,otherSpeed);
                else if (narrow || locked) target=std::min(target,std::max(otherSpeed-2.5f,v-4.f*dt));
            }
            if (!finished) side=rival.offset-lateral;
        }
        const float lead=std::max(0.f,otherSpeed);
        const float slowdown=driver ? firm : std::max(firm,std::min(racing,brakes)); // Enough even if they brake to a standstill as hard as we can. People get more room.
        const float stopping=std::max(0.f,v*v-lead*lead)/(2.f*slowdown);
        if (!hazards.empty() && gap>0 && margin<std::max(12.f,4.f*dv))
            blocks.push_back({lateral-space,lateral+space,std::max(0.f,margin)/std::max(1.f,dv),false});
        // Follow a car that has to move over ahead of a narrow street.
        if (margin>0) separation=lets ? 0.f : std::min(separation,std::abs(merged-rival.offset));
        if (gap<=0 || margin>std::max(12.f,.4f*v+std::max(stopping,2.f*dv))) return;
        if (separation<space-.08f) {
            const float free=std::max(0.f,margin),slack=std::max(0.f,margin-2.f*smooth(2.5f,0.f,lead));
            const float safe=std::max(margin<0 ? coast : 0.f,std::sqrt(lead*lead+2.f*slowdown*slack)); // Beside them there is still the way out to the side.
            const float heeled=std::max(tow ? lift(lead) : 0.f,lead+1.8f*(slack-headway*v));
            const bool pulls=strike && tow && met==front.car && margin>1.5f;
            // On a race track whoever pulls out of the slipstream counts on half the way to stop: they are beside that car long before it stands.
            target=std::min(target,pulls && closed ? std::sqrt(lead*lead+4.f*slowdown*slack) : safe);
            if (pulls) pressing={margin-1.5f,space-separation,lead,heeled};
            else target=std::min(target,heeled);
            behind(lateral-space,lateral+space);
            // Beyond the finish line everybody stops in the same place, so brake as hard as it takes.
            if (v>safe) brake=std::max({brake,hardest,finished ? .5f*(v*v-lead*lead)/std::max(.25f,slack) : 0.f});
            const float contact=.5f*(s.width+width);
            if (separation<lerp(contact,space,lerp(.35f,.8f,bend))) clearance=std::min(clearance,free+lead*dt);
            else target=std::max(target,std::min(cruise,3.5f));
        }
        // Go round a much slower car even if only the lane ahead leads into it.
        if (dv>6.f) separation=std::min(separation,std::abs(lateral-resting));
        if (finished || launching) return;
        if (tow && !thrown && lead>15.f && margin>1.5f) { // The nearest calm air with enough room behind the bumper. A wreck or a slow car gives none, so go round it.
            if (margin<.7f*headway*v) crowd=std::min(crowd,lead);
            else if (std::abs(lateral-rival.offset)<std::abs(wake-rival.offset)) wake=lateral;
            if (!strike) return;
        }
        if (margin>=passGap || separation>=space+.22f) return;
        if (!thrown && bend>.3f && lead>2.f && separation<.4f*space) return;
        if ((met!=front.car || !tow) && dv<.35f && (margin>.48f*v+4.f || cruise<otherSpeed-.5f)) return;
        passGap=margin;
        passStopped=stopped;
        // Keep the pack two abreast through junctions. A third line
        // outside a rival disappears as the road tightens.
        const bool open=driver || wide || (!closed && tight>3.4f);
        passLow=open ? low : lerp(-lane,low,line);
        passHigh=open ? high : lerp(lane,high,line);
        passLeft=lateral-space-.18f;
        passRight=lateral+space+.18f;
    };
    // People stop where they like, here or on another Mac.
    bool followed=false;
    float parked=1e6f; // The nearest one who stands ahead.
    struct {float room=1e6f,place=0,width=0;} stander; // Someone right ahead who leaves only one side of the road open, and how close.
    const auto person=[&](const Vehicle& player,float where,const Hit& at) {
        const V3 delta=player.p-at.p;
        met=&player;
        followed|=len2(delta)<100.f && gapTo(where)<0;
        const V2 forward=unit(at.tangent.xy());
        if (std::abs(delta.z+std::tan(at.bank)*cross(forward,delta.xy()))>=2.5f || std::abs(dot(forward,delta.xy()))>=12.f) return;
        const Spec& shape=spec(player.model);
        const V2 facing=dir(player.yaw);
        const float sideways=std::abs(cross(forward,facing));
        const float along=std::abs(dot(forward,facing));
        const float gap=gapTo(where+dot(forward,delta.xy()));
        const bool stopped=len2(player.velocity)<4.f;
        if (gap>0 && stopped) parked=std::min(parked,gap);
        const float lateral=cross(forward,delta.xy());
        const float width=along*shape.width+sideways*shape.length;
        const float contact=.5f*(s.width+width);
        // If a stopped driver blocks both normal lines on a straight, slow
        // down and use the gutter up to the outer tire's centerline.
        const float shoulder=std::min(at.halfWidth,axis.halfWidth)-.5f*s.track;
        const float available=shoulder+std::abs(lateral)-contact;
        if (!s.bike && stopped && bend<.1f && available>=.07f &&
            gap>=-7.f && gap<std::max(24.f,v*v/(1.6f*hardest)+12.f) && contact+.56f>limit+std::abs(lateral)) {
            const float space=contact+std::min(.14f,available);
            const bool goRight=lateral-space < -shoulder ||
                (lateral+space<=shoulder && rival.offset>lateral);
            left=goRight ? lateral+space : -shoulder;
            rightEdge=goRight ? shoulder : lateral-space;
            low=std::min(low,-shoulder);
            high=std::max(high,shoulder);
            tight=shoulder;
            target=std::min(target,std::sqrt(144.f+1.6f*hardest*std::max(0.f,gap-7.f)));
            const float free=gap-.5f*(s.length+along*shape.length+sideways*shape.width);
            if (gap>0 && free<stander.room) stander={free,lateral,contact};
        } else {
            if (hunting && &player==prey.car) return; // No distance to keep from the one we go for.
            const std::size_t known=company.size();
            consider(gap,lateral,dot(forward,player.velocity.xy()),along*shape.length+sideways*shape.width,width,true,stopped);
            if (company.size()>known) company.back().slide=cross(forward,player.velocity.xy());
        }
    };
    person(game.player,playerAt,playerAxis);
    if (hunting && through && std::abs(prey.gap)<prey.halves+.5f) { // Room for them, all the way round the bend.
        const float theirs=prey.place-shift(prey.gap);
        if (theirs>rival.offset) touchRight=rightEdge=std::min(rightEdge,theirs-prey.widths-.2f);
        else touchLeft=left=std::max(left,theirs+prey.widths+.2f);
    }
    for (const auto& other:game.race.rivals) {
        if (&other==&rival || !other.racing()) continue;
        if (other.remote()) {
            const float where=distanceOf(*game.city,course,other.progress,other.car);
            person(other.car,where,axisAt(*game.city,course,where));
            continue;
        }
        if (hunting && &other.car==prey.car) continue;
        const Spec& shape=spec(other.car.model);
        const std::size_t known=company.size();
        met=&other.car;
        consider(gapTo(other.progress.distance),other.offset,other.speed,shape.length,shape.width,false,other.loose>0 && other.speed<8.f,other.loose>0);
        if (company.size()>known) {
            int cell;
            groove.cell(other.progress.distance,cell);
            const Step& step=decided[std::size_t(&other-game.race.rivals.data())];
            if (step.planned) company.back().step=&step;
            company.back().slide=dot(other.car.velocity.xy(),groove.points[groove.index(cell)].side);
        }
    }

    const float home=clamp(lerp(launching ? rival.offset : file(side),lineHere,line),low,high);
    float goal=home;
    const bool canLeft=passLeft>=std::max({left,low,passLow}) && passLeft<=rightEdge;
    const bool canRight=passRight<=std::min({rightEdge,high,passHigh}) && passRight>=left;
    if (canLeft && (!canRight || std::abs(passLeft-rival.offset)<std::abs(passRight-rival.offset)))
        goal=std::min(home,passLeft);
    else if (canRight) goal=std::max(home,passRight);
    // Into the calm air, and drop back a little for it, unless there is somebody to get past and a side to do it on.
    if (strike ? passGap<1e5f && !canLeft && !canRight : passGap>1e5f) {
        if (wake<1e5f) goal=wake;
        else if (crowd<1e5f) target=std::min(target,lift(crowd));
    }
    if (std::max(left,low)<=std::min(rightEdge,high)) goal=clamp(goal,std::max(left,low),std::min(rightEdge,high));
    else goal=clamp(rival.offset,low,high);
    if (stretched<=0 && launching) goal=clamp(rival.offset,low,high);
    if (hunting && diving) {
        // Up to the bend beside their lane, wherever that is and will be in a moment. Once we are there the place is ours. Before that they may shut the door, or somebody else may be there.
        const float from=std::max(left,low),to=std::min(rightEdge,high),theirs=rival.offset+across(prey);
        const auto aim=[&](float place) {place+=inward*(prey.widths+Apart);return through ? home : inward>0 ? std::max({home,rival.offset,place}) : std::min({home,rival.offset,place});};
        if (std::abs(theirs-rival.offset)<prey.widths+.1f && prey.gap>0) // Not out of their lane yet, so be able to stay behind them.
            target=std::min(target,std::sqrt(prey.along*prey.along+2.f*firm*std::max(0.f,prey.gap-prey.halves-.5f)));
        if (prey.gap>prey.halves && (from>to || (!through && (inward>0 ? prey.high-prey.place : prey.place-prey.low)<prey.widths+.1f))) leave();
        else goal=from<=to ? clamp(aim(theirs+inward*std::max(0.f,.6f*inward*prey.slide)),from,to) : inward>0 ? high : low;
    } else if (hunting && rival.attack==Attack::Close) {
        // In front of them. Not if somebody else is there, or the road ends.
        const float theirs=rival.offset+across(prey),from=std::max(left,low),to=std::min(rightEdge,high);
        if (from>to || std::abs(clamp(theirs,from,to)-theirs)>.8f*prey.widths) leave();
        else goal=clamp(theirs,from,to);
    }
    // Whoever is behind gives way when the road ahead is too narrow for both.
    if (beside<1e5f && !diving) target=std::min(target,std::max(2.f,beside-std::min(3.f,.25f*beside)));
    // Until we are clear of someone who stands there, be able to stop. Wait while another car holds the open side.
    if (std::abs(rival.offset-stander.place)<stander.width) {
        const float safe=std::sqrt(2.f*firm*std::max(0.f,stander.room-.4f));
        target=std::min(target,std::max(left<=rightEdge && stander.room>.4f ? 2.6f : 0.f,safe));
        if (v>safe) brake=std::max(brake,hardest);
    }

    // Choose the clearest gap through city traffic, then brake only if there
    // is no time left to reach it.
    bool evading=false;
    float bumper=1e6f;
    struct {float end=0,speed=0,place=0;} passed; // The cars we leave beside us, up to the first gap with room to get back in.
    Step decision;
    const float swerve=lerp(3.8f,5.6f,care);
    // Keep enough steering at walking pace to clear a stopped driver, just as for a parked street car.
    const bool pullOut=!s.bike && passStopped && (canLeft || canRight);
    const auto sidewaysLimit=[&](float pace,float weight,bool hurry) {
        const float most=std::max(.32f*pace*sat(pace/20.f),hurry || pullOut ? squeeze(pace) : 0.f);
        return std::min(hurry ? swerve : lerp(3.6f,4.8f,weight),most);
    };
    // Whoever crosses the road in a bend has only the grip that the bend leaves, positive to the right. Too fast for the bend, they run wide.
    const auto spare=[&](const Groove::Point& at,float place,float weight,float pace,float way) {
        return grip.spare(way,pace,curve(at,weight,place),at.fall(place),at.crest);
    };
    // So they cross no faster than they can stop again, with the least that is left for it on the way there.
    const auto veer=[&](float lean,float away,float pace,const Groove::Point& at,float place,float weight,bool hurry,float time,float least=1e6f) {
        const float most=sidewaysLimit(pace,weight,hurry),quick=std::min(dodge,hurry ? 2.2f*swerve : lerp(6.5f,9.f,weight)),eager=lerp(3.2f,4.6f,weight);
        const float left=spare(at,place,weight,pace,-1),right=spare(at,place,weight,pace,1),step=time/std::max(.5f,pace);
        const float stop=std::max(.5f,std::min(least,away>0 ? left : right));
        // The tires hold no more in an emergency.
        return clamp(steer(s,lean,away,pace,eager,hurry ? most : std::min(most,std::sqrt(2.f*stop*std::abs(away))),quick,time),lean-left*step,lean+right*step);
    };
    // Whoever pulls out may come closer by as much as they can be out of the lane again before the bumper.
    if (pressing.heeled<1e5f) {
        const float grips=clamp(spare(now,rival.offset,line,v,goal>rival.offset ? 1.f : -1.f),.5f,4.6f);
        target=std::min(target,canLeft || canRight ? std::max(pressing.heeled,pressing.lead+pressing.room/(2.f*std::sqrt(pressing.aside/grips))) : pressing.heeled);
    }
    if (!hazards.empty()) {
        float roadLow=-1e6f,roadHigh=1e6f;
        for (int i=0;i<Farthest && float(i)*groove.step<=std::max(4.f,3.4f*v);i+=2) {
            const auto& point=groove.points[groove.index(cellHere+i)];
            // A narrower road ahead leaves time to finish a pass before moving in.
            // From the left we are back early, because others come out of it.
            const float later=swerve*std::max(0.f,float(i)*groove.step/std::max(4.f,v)-.2f);
            const float drift=line*(point.offset-lineHere),shoulder=v<4.f ? .5f : 0.f;
            roadLow=std::max(roadLow,point.low-.4f*later-shoulder-drift);
            roadHigh=std::min(roadHigh,point.high+later+shoulder-drift);
        }
        const float vision=lerp(2.6f,4.4f,care);
        const float gapSide=lerp(.28f,s.bike ? .62f : .42f,smooth(3.f,9.f,v)); // Room to spare grows with speed.
        const auto facing=[&](const Hazard& car) {
            const float margin=car.gap-.5f*s.length-car.length-.7f,dv=v-car.along;
            const float time=std::max(0.f,margin)/std::max(1.f,dv);
            // The racing line fades out before a car in its way is reached, so
            // only the part driven until then moves us across the road.
            const float drift=shift(clamp(car.gap,0.f,v*std::max(0.f,time-1.85f*(1.f-line))));
            // Cars in a lane stay there. Turning and sliding cars keep moving.
            const float lateral=car.lateral+(std::abs(car.across)>.8f ? car.across*std::min(1.5f,time) : 0.f)-drift;
            const float need=.5f*s.width+car.width+gapSide+std::min(.6f,.12f*std::abs(car.across));
            return std::pair{margin,Block{lateral-need,lateral+need,time,car.along<.5f}};
        };
        // Where the slow queue before us leaves room to get back in.
        float queue=0,queueSpeed=0;
        bool more=true;
        for (std::size_t tries=hazards.size()+company.size()+1;more && tries>0;--tries) { // Every turn takes in another car.
            more=false;
            const auto count=[&](float gap,float speed,float half) {
                if (gap<=0 || speed>3.f || gap-half>queue+s.length+2.f || gap+half<=queue) return;
                queue=gap+half;
                queueSpeed=std::max(0.f,speed);
                more=true;
            };
            for (const Hazard& car:hazards) if (!car.against && std::abs(car.across)<.8f) count(car.gap,car.along,car.length);
            for (const Racer& other:company) if (other.place>0) count(other.gap,other.speed,other.length-.5f*s.length);
        }
        // A slow car starting from rest needs a longer gap in oncoming traffic.
        // Count the time to get up to passing speed, then to clear the last bumper.
        float passing=0;
        if (queue>0) {
            const float pace=std::max(0.f,v),cruisePast=std::max(14.f,pace);
            const float push=std::max(.1f,std::min(pull(performance,rules,game.weather.wet,pace,skill),
                                                   pull(performance,rules,game.weather.wet,cruisePast,skill))-Gravity*axis.tangent.z);
            // Close on the last moving bumper in its own frame of reference.
            // A standing start can have negative relative speed at first.
            const float relative=pace-queueSpeed,top=cruisePast-queueSpeed;
            const float run=std::min(queue+s.length,(top*top-relative*relative)/(2.f*push));
            passing=(std::sqrt(relative*relative+2.f*push*run)-relative)/push+(queue+s.length-run)/top;
        }
        bool civilian=false,wreck=parked<queue+s.length; // No use waiting for those to move on.
        for (const Hazard& car:hazards) wreck|=car.crashed && car.gap>0 && car.gap<queue+s.length;
        for (const Hazard& car:hazards) {
            const auto [margin,block]=facing(car);
            // Pulling out to pass a queue ends nose to nose if someone comes the other way before that.
            if (queue>0 && car.against && car.gap>0 && std::abs(car.lateral-rival.offset)>.72f*(.5f*(block.high-block.low)) &&
                car.gap-car.length-(std::max(0.f,-car.along)+queueSpeed)*passing<queue+s.length) {
                if (car.lateral>rival.offset) rightEdge=std::min(rightEdge,block.low+.02f);
                else left=std::max(left,block.high-.02f);
                decision.waits|=car.along<-1.f && !wreck; // The gap comes once they are past.
            }
            const float dv=v-car.along,rear=.5f*s.length+car.length+.7f;
            if (car.gap<-rear-std::max(0.f,-dv)*.7f) continue;
            const float beam=car.lateral;
            // Only a car we already overlap can close off a side.
            if (margin<.3f && std::abs(beam-rival.offset)>.72f*(.5f*(block.high-block.low))) {
                if (beam>rival.offset) touchRight=rightEdge=std::min(rightEdge,block.low+.02f);
                else touchLeft=left=std::max(left,block.high-.02f);
            } else if (car.gap>0 && (block.time<(block.oncoming ? std::min(vision,3.2f) : vision) || margin<.5f*v+6.f)) {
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
                    const float inside=std::min(path-block.low,block.high-path); // The last hand's width is only for comfort.
                    const bool crossing=std::min(path,rival.offset)<block.high && std::max(path,rival.offset)>block.low;
                    // We can settle in behind a slower car, but never behind an oncoming one.
                    const float travel=path>rival.offset ? block.high-rival.offset : rival.offset-block.low;
                    if (inside>0) cost+=smooth(0.f,.3f,inside)*(block.oncoming ? 42.f : 14.f)/(.35f+block.time);
                    else if (crossing && block.time<.3f+travel/swerve) cost+=7.f/(.35f+block.time);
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
            if (car.gap<=0) continue;
            const bool under=rival.offset<=block.low+.15f,over=rival.offset>=block.high-.15f;
            // Stop where there is still room to steer out behind a standing car.
            const float lead=std::max(0.f,car.along),free=std::max(0.f,margin-3.f*smooth(3.f,0.f,lead));
            const bool open=goal<=block.low+.15f || goal>=block.high-.15f;
            evading|=open && !under && !over && (block.time<1.6f || (v<4.f && margin<6.f));
            const float escape=std::max(0.f,goal<rival.offset ? rival.offset-block.low : block.high-rival.offset);
            // Stay beside a car until it is behind us instead of cutting across.
            if (((under || over) && block.time>3.2f) || (under && goal<=block.low+.15f) || (over && goal>=block.high-.15f)) continue;
            const float turnout=.35f+std::max(std::sqrt(2.f*escape/std::max(.5f,dodge)),
                1.15f*escape/std::min(swerve,.05f+std::max(.32f*v*sat(v/20.f),squeeze(v))));
            if (open && block.time>turnout) { // Pull out first, then pull away.
                target=std::min(target,lead+std::max(1.f,margin/turnout));
                behind(block.low,block.high);
                continue;
            }
            if (under || over) {
                goal=under ? std::max(roadLow,std::min(goal,block.low)) : std::min(roadHigh,std::max(goal,block.high));
                if (under ? goal<=block.low+.15f : goal>=block.high-.15f) continue;
            }
            const float room2=1.47f*hardest*free*(car.along<-1.f ? std::max(4.f,v)/(std::max(4.f,v)-car.along) : 1.f);
            const float safe=std::sqrt(lead*lead+room2);
            // A free gap beside the car is a way out, so roll towards it instead of waiting.
            const float out=open && v<4.f ? 2.4f : 0.f;
            target=std::min(target,std::max(out,std::min(safe,lead+1.8f*(free-.16f*v))));
            behind(block.low,block.high);
            if (v>safe) brake=std::max(brake,hardest);
            if (std::abs(.5f*(block.low+block.high)-rival.offset)<.5f*s.width+car.width+.08f)
                bumper=std::min(bumper,free+.4f+lead*dt);
        }
        more=true;
        for (std::size_t tries=hazards.size()+company.size()+1;more && tries>0;--tries) { // Every turn takes in another car.
            more=false;
            const auto count=[&](float gap,float speed,float place,float half,float width) {
                if (std::abs(place-goal)<width || gap+half<(passed.end>0 ? passed.end+.1f : -.5f*s.length) ||
                    gap-half>(passed.end>0 ? passed.end+s.length+3.f+.3f*v : 10.f+1.2f*v)) return;
                passed={std::max(.1f,gap+half),std::max(0.f,speed),place};
                more=true;
            };
            for (const Hazard& car:hazards) if (!car.against && std::abs(car.across)<.8f) count(car.gap,car.along,car.lateral,car.length,.5f*s.width+car.width+.1f);
            for (const Racer& other:company) count(other.gap,other.speed,other.place,other.length-.5f*s.length,other.width);
        }
    }

    // Nose against something that will not move: back up a few metres to get
    // the room to steer round it, as long as nobody is close behind. From
    // nose to nose with oncoming traffic, back out to behind the queue beside us.
    if (rival.blocked>.8f && rival.blocked<2.1f && v<.5f && !finished) {
        bool nose=false,tail=followed;
        const auto touch=[&](float gap,float place,float speed,float length,float width,bool against) {
            if (std::abs(place-rival.offset)>width) return;
            if (gap>0) nose|=gap<length+(against ? 7.f : 2.4f) && (against || speed<1.f);
            else tail|=gap>-length-2.4f-2.f*std::max(0.f,speed);
        };
        for (const Racer& other:company) touch(other.gap,other.place,other.speed,other.length,other.width,false);
        for (const Hazard& car:hazards)
            touch(car.gap,car.lateral+car.across,car.along,.5f*s.length+car.length+.4f,.5f*s.width+car.width+.3f+std::abs(car.across),
                  car.against && (rightEdge<1e5f || left>-1e5f));
        if (nose && !tail) {
            Step back;
            burnNitro(rival.car,performance,false,dt);
            const float reverse=equipped ? 5.f : pull(performance,rules,game.weather.wet,0,skill);
            back.speed=approach(v,performance.bike ? -1.5f : -3.f,std::min(reverse,brakes)*dt);
            back.offset=rival.offset+lean*back.speed*dt;
            back.station=back.speed*dt;
            return back;
        }
    }

    const auto& spot=groove.points[groove.index(cellHere)];
    const float strip=equipped && course.jump && distance<course.jumpLip ?
        course.jump->stripAcceleration(*game.city,rival.car.p,dir(rival.car.yaw),v) : 0;
    const float unboosted=grip.driven(pull(performance,rules,game.weather.wet,v,skill),v,curve(spot,line,rival.offset),spot.fall(rival.offset),spot.crest)+strip+draft-Gravity*axis.tangent.z;
    const float accel=unboosted+nitroPush(rival.car,performance);

    // Drive the intended move ahead against every nearby car. If they would
    // touch, take the closest move that stays clear, or the softest one.
    const int beats=int(float(Forecast::Beats)*care);
    constexpr float Crawl=2.6f; // Slow enough to steer round a standing car.
    constexpr float Go=-2.f;    // The pedal that keeps pulling past a car alongside.
    float kept=line;
    if (beats>0) {
        thread_local std::vector<std::pair<const Forecast*,float>> near;
        near.clear();
        // Squeezing past at walking pace needs less room than at speed.
        const auto aside=[&](float pace) {return (s.bike ? .4f : .24f)*lerp(.4f,1.f,smooth(3.f,10.f,pace));};
        const V2 here=rival.car.p.xy(),ahead2=dir(rival.car.yaw);
        for (const Forecast& car:street) {
            const V2 toward=car.p[0]-here;
            const float reach=(v+len(car.p[1]-car.p[0])/Forecast::Beat)*float(beats)*Forecast::Beat+12.f;
            if (len2(toward)>reach*reach) continue;
            // Someone following us in our lane has to brake for us.
            if (dot(toward,ahead2)<-.5f*s.length-.7f*car.halfLength && dot(car.facing[0],ahead2)>.7f && std::abs(cross(ahead2,toward))<2.2f) continue;
            // Room already given up beside a car cannot be asked for again,
            // but never plan to touch it.
            const float gap=sweptGap(here,here,ahead2,.5f*s.length+.3f,.5f*s.width+aside(v),car.p[0],car.p[0],car.facing[0],car.halfLength,car.halfWidth);
            near.push_back({&car,clamp(gap-.02f,-.6f*aside(0),0.f)});
        }
        if (!near.empty()) {
            // Corner speeds ahead, so arrival times hold through a braking zone.
            thread_local std::vector<float> corner;
            const int cells=int(std::min(float(Farthest),v*float(beats)*Forecast::Beat*1.25f/groove.step))+24;
            corner.assign(cells+1,0);
            // Edges of the road, drawn in early enough to steer inside them.
            const float kerb=s.bike ? 0.f : (1.05f-.5f*s.track)*(1.f-smooth(4.f,12.f,v)); // Squeezing by may use the gutter.
            thread_local std::vector<std::array<float,2>> verge;
            verge.assign(cells+1,{});
            const float taper=.7f*std::min(swerve,.32f*v+1.f)/std::max(12.f,v)*groove.step;
            for (int i=cells;i>=0;--i) {
                const auto& point=groove.points[groove.index(cellHere+i)];
                verge[i]={std::min(0.f,point.low)-kerb,std::max(0.f,point.high)+kerb};
                if (i<cells) verge[i]={std::max(verge[i][0],verge[i+1][0]-taper),std::min(verge[i][1],verge[i+1][1]+taper)};
            }
            const auto survey=[&](float weight) {
                const float end2=grip.bike ? std::numeric_limits<float>::max() : top2;
                for (int i=cells;i>=0;--i) {
                    const auto& point=groove.points[groove.index(cellHere+i)];
                    const float bent=curve(point,weight,rival.offset),fall=point.fall(rival.offset+weight*(point.offset-lineHere));
                    const float entry2=i<cells ? grip.before(corner[i+1],bent,fall,point.crest,groove.step,slowing) : end2;
                    corner[i]=grip.carry(bent,fall,point.crest,share,entry2);
                }
            };
            const float within=groove.cell(distance,cellHere)-std::max(0.f,-distance/groove.step);
            const float gentle=.53f*hardest,full=.97f*grip.stopping(v); // All the brakes, when nothing else is left.
            struct Outcome {float cost;bool clean;float blocked;};

            const auto drive=[&](float place,float weight,float drift,float ease,bool hurry,int wait=0,float floor=0,int inch=99,Step* keep=nullptr,bool in=false) {
                float x=0,y=rival.offset,aim=place,lean1=drift,pace=v,line0=lineHere,stopped=1e6f;
                V2 from{},heading0{};
                std::array<V2,Forecast::Beats+1> path{};
                Outcome out{0,true,0};
                for (int k=0;k<=beats;++k) {
                    const float cell=std::max(0.f,within+x/groove.step);
                    const int i=int(cell);
                    const auto& a=groove.points[groove.index(cellHere+i)];
                    const auto& b=groove.points[groove.index(cellHere+i+1)];
                    const float part=cell-float(i);
                    V2 side=unit(lerp(a.side,b.side,part));
                    V3 middle=lerp(a.axis,b.axis,part);
                    if (const float over=distance+x-course.length(); over>0 && !course.circuit) {
                        const Hit road=runout.at(over);
                        middle=road.p;
                        side=right(unit(road.tangent.xy()));
                    }
                    V2 at=middle.xy()+side*y;
                    if (within+x/groove.step<0) at+=V2{side.y,-side.x}*(within*groove.step+x);
                    at-=side*(.5f*a.turn*part*(1.f-part)*groove.step*groove.step); // A bend bulges out between two points.
                    const V2 facing=unit(V2{side.y,-side.x}+side*lean1);
                    path[k]={x,y};
                    if (k==0) {from=at;heading0=facing;}
                    else for (const auto& [car,allowed]:near) {
                        // Closer than this is fine only if we are already there.
                        const V2 c0=car->p[k-1],c1=car->p[k];
                        if (std::abs(car->z[k]-(middle.z-a.slope*y))>2.5f) continue;
                        if (len2(c1-at)>900.f+(pace*pace+len2(c1-c0)*44.f)*.05f) continue;
                        const float time=float(k)*Forecast::Beat;
                        // Corners swing out while either car is turning.
                        const float swing=.25f*(s.length*std::abs(cross(heading0,facing))+2.f*car->halfLength*std::abs(cross(car->facing[k-1],car->facing[k])));
                        const float gap=sweptGap(from,at,facing,.5f*s.length+.3f+.15f*time,.5f*s.width+aside(pace)+swing,c0,c1,
                                                 car->facing[k],car->halfLength,car->halfWidth);
                        if (gap>=allowed) continue;
                        const V2 ours=(at-from)*(1.f/Forecast::Beat),theirs=(c1-c0)*(1.f/Forecast::Beat);
                        // Once we stand still the other driver stops too, given the room.
                        if (pace<.1f && time-stopped>=len(theirs)/8.f) {out.cost+=.4f;continue;}
                        out.clean=false;
                        out.blocked=std::max(0.f,dot(theirs,facing));
                        out.cost+=1000.f+12.f*len(ours-theirs)-200.f*time+20.f*(allowed-gap);
                        if (keep) {
                            for (int rest=k+1;rest<=beats;++rest) path[rest]={x+pace*float(rest-k)*Forecast::Beat,y};
                            keep->path=path;
                            keep->planned=true;
                        }
                        return out;
                    }
                    // Never plan a move into the road another driver is about to use.
                    if (k>0) for (const auto& racer:company) {
                        if (std::abs(racer.place-rival.offset)<racer.width) continue;
                        const float time=float(k)*Forecast::Beat,eased=racer.gap<0 ? 1.5f*time*time : 0.f; // Whoever is behind can ease off.
                        const float gap=racer.gap+(racer.step ? racer.step->path[k].x : racer.speed*time)-eased-x;
                        const float theirs=racer.step ? racer.step->path[k].y : racer.place+racer.slide*std::min(time,.7f);
                        if (std::abs(gap)>=racer.length || std::abs(y-theirs)>=racer.width) continue;
                        out.clean=false;
                        out.cost+=60.f;
                    }
                    // Stopping nose to nose with oncoming traffic only locks up the street.
                    if (k==beats && pace<Crawl+1.f) for (const auto& [car,allowed]:near) {
                        const V2 toward=car->p[k]-at;
                        const float lead=dot(facing,toward)-.5f*s.length-car->halfLength;
                        if (dot(car->facing[k],facing)>-.5f || lead<-1.f || lead>8.f || std::abs(cross(facing,toward))>.5f*s.width+car->halfWidth) continue;
                        out.clean=false;
                        out.cost+=40.f;
                    }
                    from=at;
                    heading0=facing;
                    const float held=std::sqrt(corner[std::min(cells,int(cell+pace*Forecast::Beat/groove.step))]);
                    float next=pace;
                    if (pace<.1f) stopped=std::min(stopped,float(k)*Forecast::Beat);
                    const float target1=y<slowLow+.1f || y>slowHigh-.1f ? unhindered : target;
                    if (k<wait) next=std::min(target1>v ? 1e3f : std::max(target1,pace-brake*Forecast::Beat),pace+std::max(0.f,accel)*Forecast::Beat);
                    else if (ease==Go) next=pace+std::max(0.f,accel)*Forecast::Beat;
                    else if (ease<0 && k<inch) next=std::min(pace+2.f*Forecast::Beat,std::max(Crawl,pace-gentle*Forecast::Beat));
                    else if (ease!=0) next=std::max(std::min(pace,floor),pace-(ease<0 ? gentle : ease)*Forecast::Beat);
                    else if (target1<pace) next=std::max(target1,pace-brake*Forecast::Beat);
                    else next=std::min(target1>v+1.f || target1>=cruise-.5f ? 1e3f : target1,pace+std::max(0.f,accel)*Forecast::Beat);
                    next=std::min(next,std::max(held,pace-grip.stopping(pace)*Forecast::Beat));
                    const auto& road=verge[std::min(cells,i+1)];
                    if (in && x>passed.end+passed.speed*float(k)*Forecast::Beat+.5f*s.length+1.f) { // Back in, behind whoever is next.
                        aim=passed.place;
                        in=false;
                        ease=firm;
                        floor=std::min(passed.speed,target);
                    }
                    lean1=veer(lean1,clamp(aim,road[0],road[1])-y,pace,a,y,weight,hurry,Forecast::Beat);
                    const float metres=.5f*(pace+next)*Forecast::Beat/std::max(.3f,1.f-a.turn*y);
                    const float line1=weight>0 ? groove.offset(distance+x+metres) : line0;
                    y+=lean1*.5f*(pace+next)*Forecast::Beat+weight*(line1-line0);
                    aim+=weight*(line1-line0);
                    line0=line1;
                    // Kerbs are the limit even in an emergency.
                    const float edge=std::max(0.f,b.high),inner=std::min(0.f,b.low);
                    y=clamp(y,std::min(y+5.f*Forecast::Beat,inner-.3f-kerb),std::max(y-5.f*Forecast::Beat,edge+.3f+kerb));
                    x+=metres;
                    pace=next;
                }
                if (keep) {keep->path=path;keep->planned=true;}
                return out;
            };
            survey(line);
            // Carry on while braking a moment from now would still be enough.
            const Outcome intended=drive(goal,line,lean,0,evading,0,0,99,&decision);
            if (!intended.clean && !(passed.end>0 && drive(goal,line,lean,0,evading,0,0,99,&decision,true).clean) &&
                !drive(goal,line,lean,firm,evading,3,intended.blocked-2.f).clean &&
                !drive(goal,line,lean,firm,evading,3).clean) {
                const int i=groove.index(cellHere);
                const float pull=line*(groove.points[groove.index(i+1)].offset-groove.points[i].offset)/groove.step;
                const float inner=std::max(groove.points[i].low-std::max(.25f,kerb),std::min(left,rival.offset));
                const float outer=std::min(groove.points[i].high+std::max(.25f,kerb),std::max(rightEdge,rival.offset));
                survey(0);
                float best=1e9f,choice=rival.offset,ease=0,slowest=0;
                int creep=99;
                bool back=false;
                const auto weigh=[&](float place) {
                    if (place<inner-.01f || place>outer+.01f) return;
                    // Carry on, pull clear, hold the speed, creep, drop in behind whoever is in the way, or stop.
                    struct Pedal {float ease;bool follow;int inch=99;bool in=false;};
                    float blocked=0,wrong=0;
                    for (const Hazard& car:hazards) // Better our own side of the road than waiting nose to nose.
                        if (car.against && car.gap>0 && v<8.f && std::abs(car.lateral-place)<.5f*s.width+car.width+.2f) wrong=8;
                    for (const auto [pedal,follow,inch,in]:{Pedal{0,false},Pedal{0,false,99,true},Pedal{Go,false},Pedal{Go,false,99,true},Pedal{.01f,false},Pedal{-1.f,false},Pedal{-1.f,false,3},Pedal{gentle,true},Pedal{hardest,true},Pedal{full,true},Pedal{gentle,false},Pedal{hardest,false},Pedal{full,false}}) {
                        if (pedal==Go ? v<8.f || target>cruise-.5f : pedal<0 ? v>8.f : pedal==.01f && v<Crawl) continue; // Nobody holds a crawl. Roll on or stop.
                        if ((follow && (blocked<4.f || blocked>v)) || (in && passed.end<=0)) continue;
                        const float floor=follow ? blocked-2.f : 0.f;
                        const Outcome result=drive(place,0,lean+pull,pedal,true,0,floor,inch,nullptr,in);
                        if (pedal==0 && !in) blocked=result.blocked;
                        const float cost=result.cost+(result.clean ? .6f*(std::abs(pedal)+(pedal>0 && target>v ? std::max(0.f,accel) : 0.f)) : 0.f)+.5f*std::abs(place-rival.offset)+.25f*std::abs(place-goal)+wrong;
                        if (cost<best) {best=cost;choice=place;ease=pedal;slowest=floor;creep=inch;back=in;}
                        if (result.clean) break;
                    }
                };
                weigh(clamp(goal,inner,outer));
                weigh(clamp(rival.offset,inner,outer));
                for (int n=0;n<=8;++n) weigh(lerp(inner,outer,float(n)/8.f));
                drive(choice,0,lean+pull,ease,true,0,slowest,creep,&decision,back);
                goal=choice;
                lean+=pull;
                kept=0;
                evading=true;
                if (ease==Go) target=std::max(target,cruise);
                else if (ease<0) {
                    target=std::min(target,std::max(Crawl,v-gentle*dt));
                    brake=std::max(brake,gentle);
                } else if (ease>0) {
                    target=std::min(target,std::max(std::min(v,slowest),v-ease*dt));
                    brake=std::max(brake,ease);
                }
            }
        }
    }

    // Forecast with the current flame, then apply the same button response as the player on this step.
    const bool nitro=equipped && !evading && ((runway && target>=cruise && (v<cruise || limit2>=top2)) || (flame && (target>v+.5f || (target>=cruise && limit2>=top2))));
    const float push=unboosted+burnNitro(rival.car,performance,nitro,dt);
    const float desired=std::min({target,clearance/dt,bumper/dt});
    const float speed=std::max(std::min(0.f,v),std::max(v-dt*std::min(brake,brakes),std::min(desired,v+dt*push)));
    float least=1e6f;
    for (int i=2;!evading && i<Farthest && float(i)*groove.step<1.2f*speed;i+=2) {
        const auto& point=groove.points[groove.index(cellHere+i)];
        const float slowed=std::min(speed*speed,grip.carry(curve(point,kept,rival.offset),point.fall(rival.offset),point.crest,share,top2));
        least=std::min(least,spare(point,rival.offset,kept,std::sqrt(slowed),goal>rival.offset ? -1.f : 1.f));
    }
    const float before=lean;
    lean=veer(lean,goal-rival.offset,speed,now,rival.offset,kept,evading,dt,least);
    const auto turned=[&](float way,float tighter) {return std::min(tighter*speed,spare(now,rival.offset,kept,speed,way)/std::max(.5f,speed))*dt;};
    if (!evading && rightward>leftward) lean=std::max(lean,before+turned(1,rightward));
    else if (!evading && leftward>0) lean=std::min(lean,before-turned(-1,leftward));
    const float run=std::max(.25f,len(chord)/s.wheelbase),straight=speed*dt/run;
    // Cross the road no faster than we can stop beside whoever is there, or will be by then. The other one needs room to stop too.
    const float drawn=kept*(groove.offset(distance+straight)-lineHere)/dt,pace=std::max(.5f,speed);
    for (const Racer& other:company) {
        const float way=other.place>rival.offset ? 1.f : -1.f,free=std::abs(other.place-rival.offset)-other.body;
        const float meets=std::max(0.f,std::abs(other.gap)-other.length)/std::max(.1f,other.gap>0 ? speed-other.speed : other.speed-speed);
        if (free<0 && meets>0) continue; // We follow this one, or it follows us.
        const float hold=std::max(1.f,spare(now,rival.offset,kept,speed,-way)),crossing=way*(lean*speed+drawn),theirs=std::max(0.f,-way*other.slide);
        if (meets>crossing/hold+.1f) continue;
        lean-=way*std::max(0.f,crossing-std::sqrt(2.f*hold*std::max(0.f,free-theirs*theirs/(2.f*hold))))/pace;
    }
    lean=clamp(lean,before-spare(now,rival.offset,kept,speed,-1)*dt/pace,before+spare(now,rival.offset,kept,speed,1)*dt/pace);
    // A closing gap can cancel a lane change. Limit that step without
    // snapping sideways if another driver has already entered our lane.
    const float next=rival.offset+(lean*speed+drawn)*dt;
    const float offset=clamp(next,std::min(touchLeft,rival.offset),std::max(touchRight,rival.offset));
    // Whoever crosses against the drift of the line gets further along the course at the same speed, and whoever crosses with it less far.
    const float advance=straight-cross(unit(axis.tangent.xy()),unit(chord))*(offset-rival.offset-drawn*dt)/run;
    decision.speed=speed;
    decision.offset=offset+kept*(groove.offset(distance+advance)-groove.offset(distance+straight)); // move() takes the line at the same place.
    decision.station=advance;
    decision.line=kept;
    if (course.jump && distance<course.jumpLip) {
        // Hold the grid lanes over the strip. Sideways speed at takeoff
        // would carry a passing driver across the other lane in midair.
        decision.line=0;
        decision.offset=rival.offset;
        decision.station=speed*dt;
    }
    return decision;
}

// How much higher than its middle the road is that far to the side.
float climbTo(const Course& course,const Hit& axis,float lane) {
    const float tilt=std::tan(axis.bank);
    return speedway::onOval(course,axis) ? speedway::climb(tilt,0)-speedway::climb(tilt,lane) : -tilt*lane;
}

void move(const City& city,const Course& course,const Groove& groove,Race::Rival& rival,Step step,const Handling& rules,float dt) {
    Vehicle& car=rival.car;
    const Spec& s=spec(car.model);
    car.fadeImpact(dt);
    const float speed=step.speed,line=step.line;
    const float acceleration=(speed-rival.speed)/dt;
    const float drift=line*(groove.offset(rival.progress.distance+step.station)-groove.offset(rival.progress.distance));
    const float lateral=clamp((step.offset-rival.offset-drift)/dt,-5.6f,5.6f);
    rival.speed=speed;
    const float from=rival.progress.distance;
    const float advance=step.station+rival.remainder;
    rival.progress.distance=from+advance;
    rival.remainder=advance-(rival.progress.distance-from);
    Hit axis=axisAt(city,course,rival.progress.distance);
    if (course.jump && from<course.jumpLip) {
        // The chord to the receiving deck is only for navigation. Cross
        // the last fraction of a step on the actual tangent of the lip.
        const Jump& j=*course.jump;
        const V3 lip=j.at(j.length);
        const float run=dot((axis.p-j.toe).xy(),j.direction);
        axis.tangent=unit(V3{j.direction,j.grade*sat(run/j.lead)});
        if (rival.progress.distance>=course.jumpLip)
            axis.p=lip+axis.tangent*(rival.progress.distance-course.jumpLip);
        else axis.p=j.at(run);
    }
    const V2 forward=unit(axis.tangent.xy());
    // Steer in from a wider street instead of jumping to its new edge.
    const float edge=std::max(s.bike || course.closed() ? room(axis,s) : axis.halfWidth-.5f*s.track,std::abs(rival.offset)-5.f*dt);
    const float lane=clamp(step.offset,-edge,edge);
    rival.offset=lane;
    const float tilt=std::tan(axis.bank);
    car.p=axis.p+V3{right(forward)*lane,climbTo(course,axis,lane)};
    // Sample the actual pavement under the axle, including road crown and
    // reversed travel. The course still owns the heading through junctions.
    const Hit road=city.sample(car.p,axis.road);
    V2 grade=forward*(axis.tangent.z/std::max(.1f,len(axis.tangent.xy())))-right(forward)*tilt;
    if ((!course.jump || from>=course.jumpEnd) && road.valid() && std::abs(road.groundZ-car.p.z)<.8f) {
        car.p.z=road.groundZ;
        const V2 along=unit(road.tangent.xy());
        grade=along*(road.tangent.z/std::max(.1f,len(road.tangent.xy())))-right(along)*std::tan(road.bank);
    }
    car.road=axis.road;
    const V2 chord=axleChord(city,course,groove,rival.progress.distance,lane,line,.5f*s.wheelbase);
    const float yaw=heading(chord)+std::atan(lateral/std::copysign(std::max(.3f,std::abs(speed)),speed));
    const float swing=swingRate(s,speed);
    const float turn=clamp(wrapAngle(yaw-car.yaw)/dt,-swing,swing);
    car.yaw=wrapAngle(car.yaw+turn*dt);
    car.yawRate=damp(car.yawRate,turn,15.f,dt);
    const V2 velocity=unit(chord)*(speed*len(axis.tangent.xy()))+right(unit(chord))*lateral;
    car.velocity={velocity,dot(velocity,grade)};
    car.ax=damp(car.ax,s.bike ? clamp(acceleration,-20.f,12.f) : acceleration,11.f,dt);
    car.parking=false;
    car.braking=car.ax<(car.braking ? -.45f : -1.25f)-.0002f*speed*speed || speed<.15f; // The air alone slows a fast car.
    car.brakeDemand=sat(-car.ax/14.f);
    car.accelDemand=sat(car.ax/8.f);

    const V2 facing=dir(car.yaw);
    const float bank=std::atan(-cross(facing,grade));
    const float slope=std::atan(dot(facing,grade));
    if (s.bike) {
        // Pace belongs to the race model. Pose the visible bike against its own
        // dry limit, without running extra pad trials for the grid.
        const float v=std::abs(speed),full=cornerLimit(s,{},v,0.f);
        car.ay=damp(car.ay,clamp(car.yawRate*speed,-full,full),12.f,dt);
        const float balance=lerp(.62f*smooth(3.1f,7.5f,v),1.f,smooth(4.4f,9.f,v));
        const float lean=balance*std::atan(car.ay*std::tan(s.bikeLean)/full);
        const float roll=clamp(lean,bank-s.bikeLean,bank+s.bikeLean);
        const float quick=std::sqrt(rules.gain(Handling::SteeringRow)/Handling::ranges[Handling::SteeringRow].normal);
        const float rate=s.bikeRollRate*quick*lerp(1.f,.82f,smooth(20.f,65.f,v));
        car.rollRate=clamp(12.f*quick*(roll-car.roll),-rate,rate);
        // Translate load transfer into spring travel at each end. The links
        // carry part of the moment, especially on the Gold Wing's wishbones.
        const float antiDive=s.model==Model::GoldWing ? .60f : s.model==Model::SuperAdventure ? .23f : .06f;
        const float transfer=clamp(car.ax*s.cg/s.wheelbase,-.86f*Gravity*(1.f-s.frontWeight),.86f*Gravity*s.frontWeight);
        const float shift=transfer*(car.ax<0.f ? 1.f-antiDive : .70f);
        const float front=Tau*s.frontRide,rear=Tau*s.rearRide;
        const float fork=clamp(-shift/(s.frontWeight*front*front),-s.droop(true),s.compression(true));
        const float shock=clamp(shift/((1.f-s.frontWeight)*rear*rear),-s.droop(false),s.compression(false));
        // Match the axle midpoint and pitch to both tires as they roll
        // onto their shoulders. Unequal strokes also move the midpoint.
        const float shoulder=1.f-std::cos(car.roll-bank);
        const float nose=s.bikeSection(true)*shoulder-fork,tail=s.bikeSection(false)*shoulder-shock;
        const float frequency=.5f*(front+rear);
        car.pitchRate=(damp(car.pitch,slope+std::asin((nose-tail)/s.wheelbase),frequency,dt)-car.pitch)/dt;
        car.heaveRate=(damp(car.heave,.5f*(nose+tail),frequency,dt)-car.heave)/dt;
        car.heave+=dt*car.heaveRate;
    } else {
        // The road carries part of the lateral load on a bank. Only the rest
        // rolls the body. The measured response already includes the roll slider.
        const Trial& body=trialOf(s,rules,false);
        car.ay=damp(car.ay,car.yawRate*speed,12.f,dt);
        const float across=car.ay*std::cos(bank)-Gravity*std::sin(bank);
        const float lean=across*read(body.lean,std::abs(speed),Trial::Every);
        const float pitch=car.ax*(car.ax<0 ? body.dive : body.squat);
        // Share the available wheel travel between lean and dive on a combined input.
        const float travel=.5f*(s.track*std::abs(lean)+s.wheelbase*std::abs(pitch));
        const float limit=std::min(s.compression(),s.droop());
        const float scale=limit/std::max(limit,travel);
        const float frequency=.5f*Tau*(s.frontRide+s.rearRide);
        car.rollRate=(damp(car.roll,bank-scale*lean,frequency,dt)-car.roll)/dt;
        car.pitchRate=(damp(car.pitch,slope+scale*pitch,frequency,dt)-car.pitch)/dt;
    }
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
        const float lift=s.bike ? s.bikeSection(front)*(1.f-std::cos(camber))-car.heave : y*std::sin(camber);
        wheel.travel=clamp(lift-x*std::sin(car.pitch-slope),-s.droop(front),s.compression(front));
    }
}

// Seconds that a driver of this pace needs for the race on this line. With nitro where the line knows its best places. The speed and the share of the grip in use at each place of the last lap on request.
float lapSeconds(const Course& course,const Groove& groove,const Spec& s,const Handling& handling,float wet,float pace,float grid,
                 bool rough,std::vector<float>* speeds=nullptr,std::vector<float>* shares=nullptr,int level=int(Race::levels.size())-1,const Hand& hand={},bool track=false) {
    const float abrupt=course.closed() ? abruptness(level) : track ? 1.f : 0.f;
    track|=course.closed();
    const float wide=track ? 1.f : commitment(course,pace),line=wide*(1.f-hand.apex),skill=nerve(pace),share=cornering(abrupt,skill),slowing=braking(abrupt,skill);
    Grip grip(s,handling,wet,skill,abrupt,hand.foot,rough);
    grip.bold=boldness(level);
    const float top=daring(track,s,skill),most=everyday(s.model) ? s.maxSpeed : 1.2f*s.maxSpeed,top2=most*most; // Only nitro goes beyond the first.
    float slowest=1e6f;
    for (float v=0;v<most;v+=CarLimits::Interval) slowest=std::min(slowest,grip.car.turning(v));
    const float gentle=.4f*share*slowest/top2; // A bend for full speed.
    std::array<float,96> gas{};
    constexpr float Interval=2.f;
    for (std::size_t i=0;i<gas.size() && float(i)*Interval<most+Interval;++i) gas[i]=pull(s,handling,wet,float(i)*Interval,skill,rough);
    const int n=int(groove.points.size())-1;
    thread_local std::vector<float> limit2;
    limit2.assign(n+1,top2);
    const auto metres=[&](int i) {return lerp(groove.step,std::max(.5f*groove.step,groove.points[i+1].run-groove.points[i].run),line);};
    for (int lap=0;lap<(course.circuit ? 2 : 1);++lap) {
        if (lap) limit2[n]=limit2[0];
        for (int i=n;i>=0;--i) {
            const auto& point=groove.points[i];
            float bent=curve(point,line,0);
            if (std::abs(bent)<=gentle) bent=0;
            const float known=limit2[i],fall=point.fall(line*point.offset);
            if (i<n && limit2[i+1]<top2) limit2[i]=std::min(limit2[i],grip.before(limit2[i+1],bent,fall,point.crest,metres(i),slowing));
            if (bent!=0) limit2[i]=grip.carry(bent,fall,point.crest,share,limit2[i]);
            if (lap && i<n && limit2[i]==known) break; // The next lap changes nothing before here.
        }
    }
    const float whole=course.length()*float(course.laps);
    float speed=0,seconds=0,driven=0,charge=everyday(s.model) ? 0.f : startNitro(0)*wide;
    bool burning=false;
    Vehicle flame;
    flame.yaw=0;
    flame.model=s.model;
    flame.burn=1;
    const auto drive=[&](float distance,float bound2,float bend,float slope,float crest,float climb,bool nitro) {
        const float at=std::min(speed/Interval,float(gas.size()-1)-.001f);
        const float push=lerp(gas[std::size_t(at)],gas[std::size_t(at)+1],at-std::floor(at));
        const float left=grip.driven(push,speed,bend,slope,crest);
        const float calm=(!everyday(s.model) && speed<top ? std::max(.1f,push-Gravity*climb) : push-Gravity*climb)+left-push,boost=nitro ? (flame.velocity={speed,0,0},nitroPush(flame,s)) : 0.f;
        const float fastest=nitro ? most : std::max(top,speed-2.f*distance/std::max(1.f,speed)); // After it they roll out to the speed they dare, as in plan().
        const float next=std::sqrt(clamp(speed*speed+2.f*(calm+boost)*distance,.01f,std::min(bound2,fastest*fastest)));
        const float dt=2.f*distance/std::max(.1f,speed+next);
        seconds+=dt;
        if (nitro) charge=std::max(0.f,charge-dt/NitroSeconds); // Alone on the road nobody earns any.
        speed=next;
        driven+=distance;
    };
    for (float left=-grid;left>0;left-=groove.step) drive(std::min(left,groove.step),limit2[0],0,0,0,0,false);
    float lapsed=0;
    for (int lap=0;lap<std::min(2,course.laps);++lap) {
        lapsed=-seconds;
        for (int i=0;i<n;++i) {
            const auto& point=groove.points[i];
            const float bent=curve(point,line,0);
            const float turn=std::abs(bent)>gentle ? bent : 0.f,fall=point.fall(line*point.offset);
            const float at=float(i+1)+(early(skill)+hand.brake)*speed/groove.step,ago=float(i)-hand.late(speed)/groove.step;
            const auto limit=[&](float place) {const int k=int(std::floor(place));return lerp(limit2[groove.index(k)],limit2[groove.index(k+1)],place-float(k));};
            const float ahead=limit(at);
            float behind=limit(ago); // Who is late on the gas keeps to the least that the bend allowed since then.
            for (int k=int(std::ceil(ago));k<i;++k) behind=std::min(behind,limit2[groove.index(k)]);
            burning=charge>(burning ? 0.f : NitroMinimum) && speed>12.f && worthNitro(point,course.laps-1-lap,charge,(whole-driven)/std::max(20.f,speed),burning);
            if (speeds) {(*speeds)[i]=speed;(*shares)[i]=std::min(.98f,speed*speed*grip.busy(speed,turn,fall,point.crest))/share;}
            drive(metres(i),std::min({limit2[i],limit2[i+1],ahead,behind}),turn,fall,point.crest,(groove.points[i+1].axis.z-point.axis.z)/groove.step,burning);
        }
        if (speeds) {speeds->back()=course.circuit ? speeds->front() : speed;shares->back()=course.circuit ? shares->front() : 0;}
        lapsed+=seconds;
    }
    return seconds+lapsed*float(std::max(0,course.laps-2)); // From the second lap on they are all the same.
}

// Planning and movement are separate passes. Keep each everyday car's line alive
// while the other drivers plan, including their own inside lines.
constexpr std::size_t LineSets=1+ModelCount-int(Model::Civic);
std::size_t lineSet(Model model) {return everyday(model) ? 1+int(model)-int(Model::Civic) : 0;}

// The line for this car, or a share of the way to it from the plain one in the same lane. Every round starts from the times of the last one.
const Groove& honedFor(const Course& course,const Spec& s,const Handling& rules,float wet,float known=1) {
    enum class Road {Dry,Damp,Wet};
    struct Entry {const V3* source=nullptr;float length=0;Model model{};Handling rules;Road road{};float known=1;Groove groove;};
    thread_local std::array<std::array<Entry,3>,LineSets> sets;
    thread_local std::array<std::size_t,LineSets> nextEntry{};
    auto& entries=sets[lineSet(s.model)];
    auto& oldest=nextEntry[lineSet(s.model)];
    if (course.jump) return grooveFor(course,s.bike);
    if (!course.closed()) known=0; // On the streets everybody still drives the plain line.
    const Road road=wet>.5f ? Road::Wet : wet>0 ? Road::Damp : Road::Dry;
    for (const Entry& e:entries) if (e.source==course.route.line.data() && e.length==course.length() && e.model==s.model && e.road==road && e.known==known && e.rules==rules) return e.groove;
    Groove found=known<1 && course.closed() ? honedFor(course,s,rules,wet) : grooveFor(course,s.bike);
    std::vector<float> speeds(found.points.size()),shares(speeds);
    const auto time=[&](const Groove& groove) {return lapSeconds(course,groove,s,rules,road==Road::Wet ? 1.f : 0.f,Race::Perfect,0,false,&speeds,&shares);};
    if (known<1) {
        Groove plain=grooveFor(course,s.bike);
        if (found.foot && !plain.foot) plain.build(course,s.bike,true);
        for (std::size_t i=0;i<found.points.size();++i) found.points[i].offset=lerp(plain.points[i].offset,found.points[i].offset,known);
        found.settle();
    } else {
        // Only a race track has two ways round a turn: high, where the banking holds the most, and low, where it is short.
        // On a damp road the weather is about to change, and the high one is good in any.
        if (!s.bike && course.closed() && road!=Road::Damp) {
            Groove low=found;
            low.build(course,s.bike,true);
            if (time(low)<time(found)) found=std::move(low);
        }
        float best=time(found),part=.3f;
        Groove aim=found;
        aim.hone(speeds,shares);
        // All the way is too far: other places reach their limit on the way there. Go as far as it saves time.
        for (int round=0;round<12 && part>.05f;++round) {
            Groove next=found;
            for (std::size_t i=0;i<next.points.size();++i) next.points[i].offset=lerp(found.points[i].offset,aim.points[i].offset,part);
            next.settle();
            if (const float now=time(next);now<best) {
                best=now;
                found=aim=next;
                aim.hone(speeds,shares);
                part=std::min(1.f,1.5f*part);
            } else part*=.3f;
        }
    }
    time(found);
    found.rate(speeds,s.maxSpeed);
    thread_local std::uint64_t revision=0;
    found.revision=++revision;
    Entry& e=entries[oldest];
    oldest=(oldest+1)%entries.size();
    e={course.route.line.data(),course.length(),s.model,rules,road,known,std::move(found)};
    return e.groove;
}

// The line for whoever passes on the inside of a slow bend: a car's width inside the usual one until everybody turns in, then to the same middle of the bend, and out of it
// with the whole road. Everywhere else it is the usual one.
const Groove& insideFor(const Course& course,const Spec& s,const Handling& rules,float wet,const Groove& usual) {
    struct Entry {Groove line;float wet=0;};
    thread_local std::array<Entry,LineSets> sets;
    Entry& known=sets[lineSet(s.model)];
    // The usual line is shared across wet roads, the inside line uses exact wetness.
    if (known.line.revision==usual.revision && known.line.source==usual.source && known.wet==wet) return known.line;
    known={usual,wet};
    Groove& line=known.line;
    constexpr float Open=6.f,Least=1.6f; // Seconds before the bend that the inside is open, and how many it takes.
    const float apart=s.width+.3f;
    const int n=int(usual.points.size())-1;
    const auto at=[&](int i) -> const Groove::Point& {return usual.points[usual.index(i)];};
    const auto force=[&](int i) {return at(i).bend*at(i).pace*at(i).pace;};
    const auto road=[&](int i) { // How hard the road itself bends there at that speed, positive to the right.
        float sum=0;
        for (int k=-3;k<=3;++k) sum+=at(i+k).turn;
        return sum/7.f*at(i).pace*at(i).pace;
    };
    int past=0; // The end of the last one.
    for (int apex=1;apex<n;++apex) {
        const float pace=at(apex).pace,way=std::copysign(1.f,at(apex).bend),most=std::abs(force(apex));
        if (pace<8.f || pace>70.f || most<8.f) continue;
        bool lowest=true;
        for (int k=1;k<=15;++k) lowest&=pace<at(apex-k).pace && pace<=at(apex+k).pace;
        if (!lowest) continue;
        int in=apex,out=apex;
        while (in>past && way*force(in-1)>=.5f*most) --in;
        while (out<apex+100 && way*force(out)>=.2f*most) ++out;
        const auto room=[&](int i) {return way>0 ? at(i).high-at(i).offset : at(i).offset-at(i).low;};
        if (in<=past || room(in)<apart) continue; // Everybody drives in there on the inside anyway.
        float open=0,fastest=0;
        int from=in;
        while (from-1>past && open<Open && room(from-1)>=apart && (from>in-8 || way*road(from-1)>-.4f*most)) {
            --from;
            open+=usual.step/std::max(5.f,at(from).pace);
            fastest=std::max(fastest,at(from).pace);
        }
        if (open<Least || pace>.88f*fastest) continue;
        for (int i=from;i<=apex;++i) {
            Groove::Point& p=line.points[line.index(i)];
            const float inside=at(i).offset+way*apart*(i<in ? 1.f : float(apex-i)/float(apex-in));
            if (way>0) p.low=clamp(inside,p.low,p.high);
            else p.high=clamp(inside,p.low,p.high);
        }
        line.dives.push_back({from,in,apex,out,way});
        past=out;
    }
    std::vector<float> speeds(usual.points.size()),shares(speeds);
    const auto time=[&] {lapSeconds(course,line,s,rules,wet,Race::Perfect,0,false,&speeds,&shares);};
    if (!line.dives.empty()) time();
    for (int round=0;round<4 && !line.dives.empty();++round) {
        const std::vector<Groove::Point> before=line.points;
        line.hone(speeds,shares);
        if (round>0) { // Halfway each time, or it would swing to and fro.
            for (std::size_t i=0;i<before.size();++i) line.points[i].offset=.5f*(line.points[i].offset+before[i].offset);
            line.settle();
        }
        time();
    }
    const std::vector<Groove::Point> solved=line.points;
    for (std::size_t i=0;i<line.points.size();++i) {
        float share=0;
        for (const auto& dive:line.dives) { // Over and back in 2.5 s, or that would be a bend of its own.
            const auto reach=[&](int i) {return 2.5f*at(i).pace/usual.step;};
            for (const int cell:{int(i),int(i)+(course.circuit ? n : 0),int(i)-(course.circuit ? n : 0)}) // Also across the start of a lap.
                share=std::max(share,std::min(smooth(float(dive.from)-reach(dive.from),float(dive.from),float(cell)),smooth(float(dive.out)+reach(dive.out),float(dive.out),float(cell))));
        }
        line.points[i]=usual.points[i];
        line.points[i].offset=lerp(usual.points[i].offset,solved[i].offset,share);
    }
    line.settle();
    if (line.dives.empty()) return line;
    time();
    for (std::size_t i=0;i<line.points.size();++i) line.points[i].pace=speeds[i];
    for (auto& dive:line.dives) for (int i=dive.in;i<dive.out+100;++i) {
        const auto seconds=[&](const Groove& road) {
            const Groove::Point& a=road.points[road.index(i)];const Groove::Point& b=road.points[road.index(i+1)];
            return std::max(0.f,b.run-a.run)/std::max(5.f,.5f*(a.pace+b.pace));
        };
        dive.cost+=seconds(line)-seconds(usual);
    }
    return line;
}

} // namespace

// A car that a hit has thrown off its line slides like the player's own. Its driver only brakes and steers against it,
// and takes up the race again from wherever the car points along the road.
void regain(Game& game,Race::Rival& rival,float dt) {
    constexpr float Longest=4;
    const City& city=*game.city;
    const Course& course=city.courses[game.race.course];
    Vehicle& car=rival.car;
    const Spec& s=spec(car.model);
    const V3 from=car.p;
    Hit axis=axisAt(city,course,rival.progress.distance);
    const auto away=[&](float aside) {return wrapAngle(heading(axis.tangent.xy())+aside-car.yaw);};
    const float edge=.7f*room(axis,s),speed=car.speed();
    const float turn=away(clamp(std::max(.05f,2.f/std::max(8.f,speed))*(clamp(rival.offset,-edge,edge)-rival.offset),-.3f,.3f));
    Controls controls;
    controls.steer=clamp(2.f*turn-.4f*car.yawRate,-1.f,1.f);
    const bool across=std::abs(turn)>.3f;
    // Too fast for the bends in front of it, with nearly all of its brakes?
    const Spec& performance=everyday(s.model) ? s : game.race.performance();
    const Handling& rules=game.race.event ? game.race.rules : game.handling;
    const Groove& line=honedFor(course,performance,rules,game.race.wet,hands[std::size_t(std::max(0,game.race.skill))].line);
    const Grip grip(performance,rules,game.weather.wet,1,0,1);
    const float stops=.9f*std::min({grip.stopping(speed),grip.stopping(.5f*speed),grip.stopping(0)});
    bool late=false;
    int cell;
    line.cell(rival.progress.distance,cell);
    for (float left=speed*speed;left>0 && !late;left-=2.f*stops*line.step,++cell) {
        const auto& point=line.points[line.index(cell)];
        late=left*grip.busy(std::sqrt(left),point.bend,point.fall(point.offset),point.crest)>1.f;
    }
    // With the nose against a wall, back away from it for a second.
    if (rival.stalled<0) rival.stalled=std::min(0.f,rival.stalled+dt);
    else rival.stalled=across && std::abs(speed)<.5f ? rival.stalled+dt : 0;
    if (rival.stalled>.4f) rival.stalled=-1;
    const bool back=rival.stalled<0;
    if (back!=(car.gear<0) && std::abs(speed)<.5f) car.gear=back ? -1 : 1;
    if (car.gear<0) {
        controls.steer=-controls.steer;
        if (back) controls.throttle=.6f;
        else controls.brake=.7f;
    } else if (across || std::abs(rival.offset)>axis.halfWidth) {
        if (std::abs(speed)<(across ? 4.f : 8.f)) controls.throttle=.6f; // Come round, and back to the road.
        else controls.brake=.7f;
    } else if (late) controls.brake=1; // Else lifting is enough, and leaves the tires for steering.
    integrateVehicle(car,controls,city,dt,game.weather.wet,rules);
    constrainVehicle(car,city,from,dt,&game.traffic.broken);
    for (int i=0;i<3;++i) {
        rival.progress.distance+=clamp(dot(unit(axis.tangent.xy()),(car.p-axis.p).xy()),-5.f,5.f);
        axis=axisAt(city,course,rival.progress.distance);
    }
    const V2 along=unit(axis.tangent.xy());
    rival.offset=cross(along,(car.p-axis.p).xy());
    rival.speed=std::max(0.f,dot(along,car.velocity.xy()));
    rival.remainder=0;
    rival.loose+=dt;
    if (car.freeMotion() || car.overboard) return;
    const bool inside=std::abs(rival.offset)<axis.halfWidth && std::abs(car.p.z-axis.p.z-climbTo(course,axis,rival.offset))<3.f;
    // plan() takes over a slow car at any angle that it could have in a bend, as long as it goes where it points.
    const float quick=smooth(6.f,20.f,rival.speed);
    const bool steady=std::abs(away(0))<lerp(.5f,.15f,quick) && std::abs(car.yawRate)<lerp(1.5f,.6f,quick) && std::abs(cross(lerp(dir(car.yaw),along,quick),car.velocity.xy()))<1.5f;
    if (inside && rival.loose>.2f && (steady || (rival.loose>Longest && std::abs(away(0))<.5f)) && car.gear>0) rival.loose=rival.stalled=0;
    else if (rival.loose>Longest) { // recoverRival() looks for a free place on the road at once, and then every quarter of a second.
        rival.speed=0;
        rival.blocked=std::max(rival.blocked,3.f-.5f*dt);
    }
}

// How far left and right of the middle the computer drivers use the road there.
V2 rivalRoom(const Course& course,bool bike,float distance) {
    const Groove& groove=grooveFor(course,bike);
    int i;
    groove.cell(std::max(0.f,station(course,distance)),i);
    return {groove.points[std::size_t(i)].low,groove.points[std::size_t(i)].high};
}

// By the same limits as the drive itself.
float raceSeconds(const Course& course,const Spec& s,const Handling& handling,float wet,float pace,float grid) {
    return lapSeconds(course,honedFor(course,s,handling,wet),s,handling,wet,pace,grid,false);
}

// The same for the drivers of a level.
float levelSeconds(const Course& course,const Spec& s,const Handling& handling,float wet,float pace,float grid,int level,bool track) {
    const Hand& hand=hands[std::size_t(std::max(0,level))];
    return lapSeconds(course,honedFor(course,s,handling,wet,hand.line),s,handling,wet,pace,grid,false,nullptr,nullptr,level,hand,track);
}

// To compare many cars, on the plain line and with their numbers taken on trust.
float roughSeconds(const Course& course,const Spec& s,const Handling& handling,float wet) {
    return lapSeconds(course,grooveFor(course,s.bike),s,handling,wet,Race::Perfect,0,true);
}

void advanceRivals(Game& game,float dt) {
    Race& race=game.race;
    if (!race.active || race.elapsed<0 || dt<=0 || !game.city ||
        race.course<0 || race.course>=int(game.city->courses.size())) return;
    const Course& course=game.city->courses[race.course];
    if (course.length()<=0) return;
    // In a room another Mac may drive them.
    const auto ours=std::find_if(race.rivals.begin(),race.rivals.end(),[](const Race::Rival& r) {return !r.remote();});
    if (ours==race.rivals.end()) return;
    const float playerAt=distanceOf(*game.city,course,race.player,game.player);
    const Hit playerAxis=axisAt(*game.city,course,playerAt);
    const Handling& rules=game.tuning();
    const auto level=std::size_t(std::max(0,race.skill));
    std::array<const Groove*,LineSets> usual{},inside{};
    std::array<const Groove*,Race::Field-1> lines{}; // Which one each of them drives in this step.
    const Runout runout(*game.city,course);
    std::array<Step,Race::Field-1> steps{};
    std::vector<Hazard> hazards;
    std::vector<Forecast> street;
    thread_local std::vector<Pace> paces;
    trafficPace(*game.city,game.traffic.cars,race,game.seconds,paces);
    for (std::size_t i=0;i<game.traffic.cars.size();++i) street.push_back(forecast(*game.city,game.traffic.cars[i],paces[i]));
    const auto park=[&](V3 p,V3 velocity,float yaw,float halfLength,float halfWidth) {
        Forecast out;
        out.halfLength=halfLength;
        out.halfWidth=halfWidth;
        const float speed=std::max(.1f,len(velocity));
        for (int k=0;k<=Forecast::Beats;++k) {
            const float time=std::min(float(k)*Forecast::Beat,speed/5.5f);
            const V3 at=p+velocity*(time*(1.f-2.75f*time/speed));
            out.p[k]=at.xy();
            out.z[k]=at.z;
            out.facing[k]=dir(yaw);
        }
        street.push_back(out);
    };
    const auto parkCar=[&](const Vehicle& car) {
        const Spec& body=spec(car.model);
        park(car.p,car.velocity,car.yaw,.5f*body.length,.5f*body.width);
    };
    if (race.finished()) {
        parkCar(game.player);
        park(game.rig.lens.p-V3{0,0,1.f},{},0,FinishLens,FinishLens);
    }
    for (const auto& rival:race.rivals)
        if (rival.remote() && rival.here && (rival.progress.finish>0 || !rival.racing())) parkCar(rival.car); // Home, or not in the race at all.
    const auto driving=[&](const Race::Rival& r) {
        return r.here && !r.remote() && !r.car.freeMotion() && !r.car.overboard && r.loose<=0 && !r.car.wreck.out() && race.elapsed>=r.reaction &&
            (!course.jump || r.progress.distance<course.jumpLip || r.progress.launched);
    };
    for (std::size_t i=0;i<race.rivals.size();++i) {
        auto& rival=race.rivals[i];
        if (driving(rival)) {
            const Spec& performance=everyday(rival.car.model) ? spec(rival.car.model) : race.performance();
            const auto set=lineSet(performance.model);
            if (!usual[set]) {
                usual[set]=&honedFor(course,performance,rules,race.wet,hands[level].line);
                if (level>=Dives && !performance.bike && !course.jump) inside[set]=&insideFor(course,performance,rules,race.wet,*usual[set]);
            }
            const Groove* inner=inside[set];
            lines[i]=inner && onInside(rival) ? inner : usual[set];
            scan(game,*lines[i],runout,rival,hazards);
            steps[i]=plan(game,course,*lines[i],inner,runout,rival,performance,rules,hazards,street,steps,playerAxis,playerAt,dt);
        }
    }
    for (std::size_t i=0;i<race.rivals.size();++i) {
        auto& rival=race.rivals[i];
        if (driving(rival)) {
            move(*game.city,course,*lines[i],rival,steps[i],rules,dt);
            if (steps[i].waits) rival.blocked=std::max(0.f,rival.blocked-.7f*dt); // Patient behind a queue while others come the other way.
        }
    }
}

} // namespace night

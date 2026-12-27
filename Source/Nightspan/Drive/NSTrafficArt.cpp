#include "NSStreetBody.h"
#include <numbers>

namespace night {
namespace {
constexpr int Compact=0, Van=1, Sedan=3;

const StreetChassis& frameOf(const TrafficCar& car) {return streetChassis[std::clamp(car.style,Compact,Sedan)];}

// A number of its own for every street car. One on show has only its paint.
std::uint32_t marks(const TrafficCar& car) {return mixBits(car.id ? std::uint32_t(std::abs(car.id)) : car.color);}

struct Coat {Mat paint; float dust=0;};
Coat coat(const TrafficCar& car) {
    const auto& b=streetBodies()[std::size_t(car.body())];
    const auto bits=mixBits(marks(car)^0x5bd1e995u);
    const float shade=float(bits&255)/255-.5f, wear=float(bits>>8&255)/255;
    const bool old=b.rim==Rim::Steel && b.style!=Van;
    Mat m=lacquer(mixColor(car.color,shade>0 ? 0xffffff : 0x000000,.22f*std::abs(shade)));
    // Every other one is a plain enamel. Years in the sun take the shine and some of the color.
    m.metal=bits>>16&1 ? .34f : .06f;
    if (old) {
        m.color=mixColor(m.color,0x8d8c86,.05f+.14f*wear);
        m.rough=lerp(.24f,.42f,wear);
        m.metal*=.6f;
    }
    return {m,lerp(.25f,1.f,wear)};
}

Mat throughLens(Mat lamp,float transmission) {
    if (transmission==1) return lamp;
    lamp.glow*=transmission;
    lamp.color=mixColor(0x20252b,lamp.color,transmission);
    lamp.rough=lerp(.65f,lamp.rough,transmission);
    return lamp;
}

// Without wheels.
void skin(Geo g,const TrafficCar& car,int detail,Mesh* hood=nullptr) {
    const int body=car.body();
    const auto [paint,dust]=coat(car);
    const auto wear=[&](Mesh& mesh,std::size_t start) {
        constexpr RGB dirt=0x6d665b;
        for (auto& v:std::span(mesh.vertices).subspan(start)) {
            if (v.mat.surface!=Surface::Paint) continue;
            const float clean=1-dust*(1-v.uv.x);
            if (v.mat.color==0xffffff) v.mat=paint;
            // A gap is thinner than a pixel most of the time. Nearly black it would break into dots.
            else if (v.mat.color==Gap.color) v.mat.color=mixColor(paint.color,Gap.color,.6f);
            v.mat.color=mixColor(dirt,v.mat.color,clean);
            v.mat.rough=lerp(.8f,v.mat.rough,clean);
            v.mat.metal*=clean;
        }
    };
    const auto start=g.mesh.vertices.size();
    g.mesh.append(streetShell(body,detail,hood),g.frame);
    wear(g.mesh,start);
    if (detail<2) {
        constexpr std::string_view letters="BCDFGHJKLMNPRSTVWXZ";
        const auto n=mixBits(marks(car)^0x2c1b3c6du);
        const char number[]{letters[n%19],letters[(n>>5)%19],' ',char('1'+(n>>10)%9),char('0'+(n>>14)%10),char('0'+(n>>18)%10)};
        for (float s:{1.f,-1.f}) {
            const V3 p=streetLamps(body).plates[s<0];
            g.text(p+V3{s*.006f,0,0},{0,-s,0},Up,{number,sizeof number},.081f,Mat{0x182936});
        }
    }
    if (!hood) return;
    hood->append(streetLid(body));
    wear(*hood,0);
}
void wheels(Geo g,const TrafficCar& car,int detail) {
    const auto& c=frameOf(car);
    const Mesh& wheel=streetWheel(car.body(),detail);
    for (float x:{-c.axle,c.axle}) for (float side:{-1.f,1.f})
        g.mesh.append(wheel,g.local({x,side*c.halfTrack(),c.radius},side>0 ? 0 : Pi).frame);
}
} // namespace

int TrafficCar::body() const {
    // The common ones come up more often.
    static constexpr std::uint8_t wear[][8]{{0,0,0,1,1,1,2,3},{4,4,4,5,5,6,6,7},{8,8,8,8,8,9,9,9},{10,10,10,11,12,12,13,13}};
    return wear[std::clamp(style,Compact,Sedan)][marks(*this)&7];
}

void trafficShell(Geo g,const TrafficCar& car,int detail) {
    skin(g,car,detail);
    wheels(g,car,detail);
}

void trafficBody(Mesh& shell,LooseParts& off,const TrafficCar& car,int detail) {
    // Work in chassis space so a crease crosses the loose panel without
    // moving another car that shares this paint and style.
    skin({shell},car,detail,car.damage.open() ? &off[Damage::Hood] : nullptr);
    if (car.damage.revision) deform(shell,car.chassis(),car.damage,nullptr,&off,detail<2 ? .085f : .22f);
    if (detail<2) shell.append(streetDriver(car.body(),int(marks(car)>>3&3)));
    if (!detail) return;
    TrafficCar ahead=car;
    ahead.steer=0; // The wheels stay like this until the next build, so a turn must not stick.
    const auto axles=trafficWheelFrames(ahead,{});
    for (int i=0;i<4;++i)
        if (!car.damage.detached(Damage::Corner+TrafficCar::corner(i))) {
            Mesh wheel=streetWheel(car.body(),detail,car.flatAtMount(i));
            if (car.damage.exploded()) soot(wheel);
            shell.append(wheel,axles[i]);
        }
}

// Subpixel strips can miss every sample on a distant car. Spread the
// lenses in their own plane, bring them out of their housings and soften peak radiance.
// Keep the center stop lamp on the rear glass and leave road beams alone.
void trafficLamps(Mesh& out,const TrafficCar& car,double time,float spread) {
    trafficOptics({out},car,time);
    const Spec& s=car.chassis();
    if (spread>0) for (auto& v:out.vertices) {
        const V3 socket=v.p.x>0 ? s.head : s.stop;
        if (std::abs(v.p.x)<.5f*s.length-.5f || v.p.z>socket.z+.22f) continue;
        // Leave room for the indicator and the top of the bumper.
        const float side=v.p.y>0 ? 1.f : -1.f;
        v.p.x+=std::copysign(.06f*spread,v.p.x);
        v.p.y+=side*spread*clamp(.8f*(std::abs(v.p.y)-std::abs(socket.y)),-.14f,.02f);
        v.p.z+=spread*clamp(3.f*(v.p.z-socket.z),-.15f,.02f);
        v.mat.glow/=1.f+spread;
    }
    if (car.damage.revision) deform(out,s,car.damage);
}

const Mesh& trafficWheel(const TrafficCar& car,bool failed) {return streetWheel(car.body(),0,failed);}

const Spec& TrafficCar::chassis() const {
    static const auto specs=[] {
        std::vector<Spec> result;
        for (int i=0;const auto& b:streetBodies()) {
            const auto& c=streetChassis[b.style];
            const auto& lamps=streetLamps(i++);
            // Only the lamps and the lid belong to the body. All that drives and crashes comes with the style.
            const V2 back=b.hood.front(), nose=b.hood.back();
            result.push_back({
                .length=2*c.length,.width=2*c.width,.height=c.roof,
                .wheelbase=2*c.axle,.track=2*c.halfTrack(),.frontRadius=c.radius,.rearRadius=c.radius,
                .mass=TrafficCar{.style=b.style}.mass(),.frontWeight=b.style==Van ? .54f : .58f,
                .cg=b.style==Van ? .72f : .51f,.driveFront=b.style==Van ? 0.f : 1.f,.nose=c.length,
                .bumpers={0,0,c.shoulder(),c.shoulder()},.head=lamps.head.at(.42f,.5f,0),.stop=lamps.stop.at(.45f,.5f,0),
                .panelCenter={.5f*(back.x+nose.x),0,.5f*(back.y+nose.y)-.03f},
                .panelHalf={.5f*(nose.x-back.x),c.width-.172f,.072f}
            });
        }
        return result;
    }();
    return specs[std::size_t(body())];
}

float TrafficCar::halfLength() const { return frameOf(*this).length; }
float TrafficCar::halfWidth() const { return frameOf(*this).width; }
float TrafficCar::height() const { return frameOf(*this).roof; }

std::array<Frame,4> trafficWheelFrames(const TrafficCar& car,const Frame& body) {
    std::array<Frame,4> frames;
    int i=0;
    const auto& c=frameOf(car);
    const float halfTrack=c.halfTrack();
    auto rotation=[&](float radius) {
        return pose({},0,float(std::remainder(-car.travelMeters/radius,2*std::numbers::pi)));
    };
    const Frame roll=rotation(c.radius);
    const float turn=std::tan(car.steer);
    for (float side:{-1.f,1.f}) {
        const float steer=std::atan(turn/(1-side*halfTrack*turn/(2*c.axle)));
        const auto orient=[&](Frame spin) {return side>0 ? spin : spin.compose(pose({},Pi));};
        const Frame spin=orient(roll);
        for (float x:{-c.axle,c.axle}) {
            const bool failed=car.flatAtMount(i);
            const float radius=failed ? failedRadius(car.chassis(),x>0) : c.radius;
            const Frame mount=pose({x,side*halfTrack,radius},x>0 ? steer : 0).compose(car.damage.lame({x,side*halfTrack},(x>0 ? 0 : 2)+(side>0 ? 1 : 0)));
            frames[i++]=body.compose(mount.compose(failed ? orient(rotation(radius)) : spin));
        }
    }
    return frames;
}

float trafficSignal(const TrafficCar& car,double time) {
    if (std::fmod(time,2./3.)>=1./3.) return 0;
    return car.stranded() ? 2.f : car.indicator; // Both sides at once.
}

void trafficOptics(Geo g,const TrafficCar& car,double time) {
    const auto& b=streetBodies()[std::size_t(car.body())];
    const auto& lamps=streetLamps(car.body());
    const Spec& s=car.chassis();
    const bool flash=trafficSignal(car,time)!=0;
    for (float side:{-1.f,1.f}) {
        const auto passed=[&](V3 lens) {return car.damage.transmission({lens.x,side*lens.y});};
        const auto shine=[&](V3 center,V3 half,Mat m) {
            const V3 rise{0,0,half.z}, along{half.x,half.y,0};
            const V3 a=center-along-rise,d=center+along-rise,c=center+along+rise,e=center-along+rise;
            const auto at=[&](V3 p) {return V3{p.x,side*p.y,p.z};};
            if (side>0) g.quad(at(d),at(a),at(e),at(c),m);
            else g.quad(at(a),at(d),at(c),at(e),m);
        };
        streetOptic(g,lamps.head,b.head,false,side,1,.040f,throughLens(lit(0xfff2db,8.f),passed(s.head)));
        streetOptic(g,lamps.stop,b.back,true,side,1,-.004f,throughLens(lit(0xff231b,car.braking ? 6.f : 1.5f),passed(s.stop)));
        if (!flash || !(car.stranded() || side*car.indicator>0)) continue;
        for (bool rear:{false,true}) {
            const auto& socket=rear ? lamps.stop : lamps.head;
            // The hazard lights still shine through a crushed lens.
            const float signal=car.stranded() ? 1.f : passed(socket.at(.91f,.5f,0));
            if (signal<=0) continue;
            const Mat amber=throughLens(lit(0xff9219,5),signal);
            streetBlinker(g,socket,side,rear ? -.004f : .030f,amber);
            // A fender repeater stays visible as a turning car crosses the driver's view.
            if (!rear) shine(lamps.repeater+V3{0,.004f,0},{.045f,0,.013f},amber);
        }
    }
    if (car.braking) {
        const V3 half=lamps.highUp, across{0,lamps.highHalf,0};
        g.quad(lamps.high+across-half,lamps.high-across-half,lamps.high-across+half,lamps.high+across+half,
               throughLens(lit(0xff251e,6),car.damage.transmission(lamps.high.xy())));
    }
}

void trafficLights(std::vector<Lamp>& lamps,const TrafficCar& car,const Frame& frame,float fade,bool paired) {
    const Spec& s=car.chassis();
    const float nose=frameOf(car).length+.05f;
    // When the two lenses share a light, move its center toward the survivor.
    auto pair=[&](V3 lens,bool separate,auto emit) {
        const float left=car.damage.transmission({lens.x,-lens.y});
        const float rightPower=car.damage.transmission(lens.xy());
        if (separate) {
            if (left>0) emit(-lens.y,left);
            if (rightPower>0) emit(lens.y,rightPower);
        } else if (left+rightPower>0) {
            emit(lens.y*(rightPower-left)/(left+rightPower),left+rightPower);
        }
    };
    pair(s.head,paired,[&](float y,float flux) {
        const V3 source=frame.point({nose,y,s.head.z});
        lamps.push_back({source,0xfff2db,36,460.f*flux*fade,
                         unit(frame.x-.055f*frame.z),19,0,paired ? .04f : .02f});
    });
    if (car.braking) pair(s.stop,false,[&](float y,float flux) {
        lamps.push_back(tailHaze(frame,{-nose,y,s.stop.z},.6f*flux*fade));
    });
}
} // namespace night

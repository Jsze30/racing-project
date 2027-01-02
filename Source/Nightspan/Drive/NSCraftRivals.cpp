#include "NSGame.h"

namespace night {
namespace {
using Rival=Race::Rival;
constexpr float MinFlightPace=1.24f; // Multiple of rotation speed kept even at the apex.

// Station always measures distance on the original gate polygon, including through a shortcut.
// The personal line can therefore be longer or shorter without changing what counts as a lap.
float station(const Course& c,float distance) {
    return c.circuit ? std::fmod(distance,c.length()) : distance;
}

int leg(const Course& c,float s) {
    return std::min(int(c.arc.size())-2,int(std::upper_bound(c.arc.begin(),c.arc.end(),s)-c.arc.begin())-1);
}

// Change in tangent across a corner and how far before and after the gate to turn.
// The integrated smoothstep below cuts at most 3/16 of trim times this change off the corner.
std::pair<V3,float> bend(const Course& c,const Rival& r,int i) {
    const int end=int(c.arc.size())-1;
    if (!c.circuit && (i==0 || i==end)) return {};
    const int a=i==0 ? end : i,b=i==end ? 0 : i;
    const auto& p=r.pursuit.line;
    const float before=c.arc[a]-c.arc[a-1],after=c.arc[b+1]-c.arc[b];
    const V3 change=(p[b+1]-p[b])/after-(p[a]-p[a-1])/before;
    float trim=std::min(.46f*std::min(before,after),2.f*c.width[b]/std::max(.01f,len(change.xy())));
    if (r.pilot.active) trim=std::min(trim,2.f*c.clearance[b]/std::max(.01f,std::abs(change.z)));
    return {change,trim};
}

// Sideways pull the craft can hold in a turn, m/s^2.
float sideways(const Rival& r) {
    const auto& hull=hullOf(r.skipper.boat.vessel);
    // A ship that pushes through the water is slow to swing, the longer the slower.
    if (r.skipper.active) return bendLimit(hull)*(hull.ride==Ride::Displace ? std::min(1.f,2.6f/std::sqrt(hull.bow+hull.stern)) : 1.f);
    const auto& air=skyport::airframe(r.pilot.plane.craft);
    return skyport::rotorcraft(r.pilot.plane.craft) ? air.thrust : Gravity*std::tan(Airfield::Pilot::turnBank(air));
}

// At the estimated apex speed a hull may run out of helm, or a plane out
// of elevator, before reaching its steady lateral limit.
float turnLimit(const Rival& r,float speed) {
    if (r.skipper.active) return boatTurn(hullOf(r.skipper.boat.vessel),speed);
    const auto craft=r.pilot.plane.craft;
    if (skyport::rotorcraft(craft)) return radians(skyport::drone(craft) ? 135.f : 80.f);
    const auto& air=skyport::airframe(craft);
    return Airfield::Pilot::flightPitch(air,std::max(MinFlightPace,speed/air.rotate));
}

// Position and its derivative with respect to station. Both agree at the lap seam.
// The first departure goes straight down the start lane, even on a closed course.
std::pair<V3,V3> lineAt(const Course& c,const Rival& r,float distance) {
    const float s=station(c,distance);
    const int i=leg(c,s);
    const float span=c.arc[i+1]-c.arc[i],u=(s-c.arc[i])/span;
    const auto& line=r.pursuit.line;
    V3 tangent=(line[i+1]-line[i])/span;
    V3 p=line[i]+tangent*(s-c.arc[i]);
    const int gate=u<.5f ? i : i+1;
    if (gate!=0 || distance>=c.length()) {
        const auto [change,trim]=bend(c,r,gate);
        const float gap=c.arc[gate]-s;
        if (std::abs(gap)<trim) {
            const float t=.5f*(1-std::abs(gap)/trim);
            p+=change*(trim*t*t*t*(2-t));
            tangent+=change*std::copysign(smooth(0,1,t),u<.5f ? -1.f : 1.f);
        }
    }
    if (!c.circuit && s>c.length() && r.pilot.active) {
        // Fly out of the finish even if the last gate was at the bottom of a dive.
        const float beyond=s-c.length(),run=std::max(12.f,c.pace.back());
        const float climb=skyport::rotorcraft(r.pilot.plane.craft) ? .05f : .16f;
        const float pull=std::max(0.f,climb-tangent.z);
        p.z+=pull*(beyond-run*(1-std::exp(-beyond/run)));
        tangent.z+=pull*(1-std::exp(-beyond/run));
    }
    if (c.pursuit>0) {
        // Break once per leg, then hold steady through the gate. Leave a longer opening
        // sight picture on the easy settings, where a single measured burst can be enough.
        const bool start=distance<c.arc[1];
        const float from=start ? lerp(.44f,.21f,smooth(.68f,1.24f,r.pace)) : .08f;
        const float t=sat((u-from)/(.91f-from));
        const float pulse=16*t*t*(1-t)*(1-t),rate=32*t*(1-t)*(1-2*t)/((.91f-from)*span);
        const V2 side=right(unit((line[i+1]-line[i]).xy()));
        const float room=std::min({c.width[i],c.width[i+1],span*.16f});
        // At the pace of the level the break takes a third of what the craft can turn, and the bend at the gate the rest.
        const float top=r.skipper.active ? hullOf(r.skipper.boat.vessel).top : skyport::airframe(r.pilot.plane.craft).top;
        const float length=(.91f-from)*span,pace=top*(.22f+.60f*r.pace);
        const float most=.35f*std::min(sideways(r),pace*turnLimit(r,pace))*length*length/(32*pace*pace);
        const float swing=std::min({room*.34f,r.offset,most})*(i%2 ? -1.f : 1.f);
        const V3 dodge{side*swing,r.pilot.active ? -.18f*std::abs(swing) : 0.f};
        p+=dodge*pulse;
        tangent+=dodge*rate;
        if (start && r.pilot.active) {
            // Ease off the launch gun line in time to join the first bend.
            const float v=sat((u-from)/(.75f-from));
            const float slope=6*v*(1-v)/((.75f-from)*span);
            tangent.z=tangent.z*smooth(0,1,v)+(p.z-r.headway.p.z)*slope;
            p.z=lerp(r.headway.p.z,p.z,smooth(0,1,v));
        }
    }
    return {p,tangent};
}

// Up to Sport the levels differ in pace. From there each one comes closer to what the craft can do in the player's hands,
// to its limit at one, by the line, the brakes and the bottle.
float mastery(const Race& race) {return sat(float(race.skill-3)/float(Race::levels.size()-4));}

// Brakes and airbrake hold with a constant pull, and drag adds to it with the square of the speed.
struct Brakes {
    float grab,drag;
    float at(float speed) const {return grab+drag*speed*speed;}
    // The speed from which they still get down to this one over that distance.
    float before(float speed,float room) const {
        const float share=drag>0 ? grab/drag : 0.f;
        return std::sqrt(drag>0 ? (speed*speed+share)*std::exp(2*drag*room)-share : speed*speed+2*grab*room);
    }
};

float targetSpeed(const Course& c,const Rival& r,const Brakes& brakes,float master) {
    const float s=station(c,r.progress.distance);
    const int i=leg(c,s);
    const float span=c.arc[i+1]-c.arc[i],u=sat((s-c.arc[i])/span);
    const bool boat=r.skipper.active;
    const auto craft=r.pilot.plane.craft;
    const auto& air=skyport::airframe(craft);
    const auto& hull=hullOf(r.skipper.boat.vessel);
    const bool rotor=!boat && skyport::rotorcraft(craft);
    const float top=boat ? hull.top : air.top;
    const float effort=lerp(r.pace,r.late,sat(r.progress.distance/(c.length()*c.laps)));
    const float cruise=top*(.22f+.60f*effort);
    const float scale=clamp(std::sqrt(top/(boat ? 36.f : rotor ? 85.f : 220.f)),.72f,1.46f);
    const float pace=lerp(c.pace[i],c.pace[i+1],smooth(0,1,u))*scale*effort;
    float speed=std::min(cruise,pace),best=boat ? 1.1f*top+2.5f : rotor ? top : 1.05f*top; // What the bottle keeps up over a whole race.
    const float grade=(r.pursuit.line[i+1].z-r.pursuit.line[i].z)/span;
    if (rotor) speed=std::min(speed,skyport::climbSpeed(craft)*(grade<0 ? .69f : .95f)/std::max(.01f,std::abs(grade)));
    else if (!boat) speed*=clamp(1-.75f*grade,.78f,1.08f);

    // Start braking before a tight turn. Respect both the helm or stick rate and
    // the sideways acceleration the hull, rotor disc or wing can sustain.
    const float pull=sideways(r);
    const float delay=boat ? r.speed*r.skipper.boat.brakeDelay() : 0.f;
    const auto cornerSpeed=[&](float radius) {
        const float at=std::sqrt(pull*radius);
        return std::min(at,turnLimit(r,at)*radius);
    };
    for (int k=i;k<=i+1;++k) {
        if (k==0 && r.progress.distance<c.length()) continue;
        const auto [change,trim]=bend(c,r,k);
        if (trim<=0 || len2(change)<.0001f) continue;
        const V3 mid=(r.pursuit.line[i+1]-r.pursuit.line[i])/span+change*(k==i ? .5f : -.5f);
        const float radius=trim*len2(mid)/(.75f*len(change));
        const float apex=cornerSpeed(radius)*(.65f+.35f*r.pace);
        const float room=std::max(0.f,std::abs(c.arc[k]-s)-.2f*trim-delay);
        speed=std::min(speed,std::sqrt(apex*apex+2*brakes.at(r.speed)*room));
    }
    // The best slow down for every bend within reach of the brakes, not only for the next.
    // Their line takes the true tangent at the gate. The easier levels are tuned to the one above.
    const int end=int(c.arc.size())-1;
    for (int step=0;step<6 && i+step<=(c.circuit ? 2*end : end);++step) {
        const int k=i+step>end ? i+step-end : i+step;
        if (k==0 && r.progress.distance<c.length()) continue;
        const auto [change,trim]=bend(c,r,k);
        if (trim<=0 || len2(change)<.0001f) continue;
        const int a=k==0 ? end : k;
        const V3 middle=(r.pursuit.line[a]-r.pursuit.line[a-1])/(c.arc[a]-c.arc[a-1])+change*.5f;
        const float arc=trim*len2(middle)/(.75f*len(change));
        // A runner keeps some grip for the break.
        const float held=(c.pursuit>0 ? .80f : .93f)*cornerSpeed(arc);
        // The bend is tightest at the gate. Every point of it that still lies ahead has to be within reach of the brakes.
        const float gap=std::abs(c.arc[k]-s+(i+step>end ? c.length() : 0.f)),within=std::min(gap,trim),tight=len(middle);
        const auto way=[&](float x) {return x*(tight+(1-tight)*.5f*x/trim);}; // The bend cuts the corner, so it is shorter than the course line.
        for (int j=step==0 ? 4 : 0;j<=4;++j) {
            const float at=.25f*j*within,share=1-at*at/(trim*trim);
            const float room=std::max(0.f,gap-within+way(within)-way(at)-delay);
            best=std::min(best,brakes.before(held/std::sqrt(std::max(.001f,share)),room));
        }
    }
    if (rotor) best=std::min(best,skyport::climbSpeed(craft)*(grade<0 ? .69f : .97f)/std::max(.01f,std::abs(grade)));
    // Nobody passes the limit of the craft, and each level comes the same share closer to it. A faultless player still finds a little more.
    best*=boat ? .98f : rotor ? .965f : .985f;
    speed=std::min(speed,best);
    speed*=std::pow(best/speed,master);
    if (c.pursuit>0) speed*=lerp(.89f,.93f,master)-.18f*r.pilot.plane.damage;
    return speed;
}

// If two lanes converge, tuck in behind the other rival until there is room to pass.
// Judge closing speed against the other craft alone. The player's lead never changes the pace.
float followPack(const Race& race,const Rival& r,float speed,float length,float beam) {
    const auto& c=*race.craft;
    for (int i=0;i<race.pack;++i) {
        const auto& other=race.rivals[i];
        if (&r==&other || !other.here) continue;
        float gap=other.progress.distance-r.progress.distance;
        if (c.circuit) gap=std::remainder(gap,c.length());
        const float spacing=1.2f*length+.12f*r.speed;
        if (gap<=0 || gap>spacing+1.4f*r.speed) continue;
        const float ahead=r.progress.distance+gap+.6f*r.speed;
        if (len2(lineAt(c,r,ahead).first-lineAt(c,other,ahead).first)>5*beam*beam) continue;
        speed=std::min(speed,std::max(0.f,other.speed+.95f*(gap-spacing)));
    }
    return speed;
}

// The race line owns horizontal travel. The local wave field still carries the hull.
void floatHull(Skipper& skipper,const Sea& sea,V3 p,V3 velocity,float yaw,float turn,float dt) {
    auto& b=skipper.boat;
    const auto& h=hullOf(b.vessel);
    const V2 ahead=dir(yaw),side=right(ahead);
    const Swell water=sea.at(p.xy());
    const float speed=len(velocity.xy()),pace=speed/h.top;
    const bool foil=h.ride==Ride::Foil,cushion=h.ride==Ride::Hover;
    b.rudder=damp(b.rudder,clamp(turn/std::max(.01f,boatTurn(h,speed)),-1,1),7,dt);
    b.shaft=wrapAngle(b.shaft+(.4f*speed+46*b.power)*dt);
    b.rise=h.riseAt(b.rise,speed,1,dt);
    const float lift=foil ? .62f*h.draft : cushion ? .30f+.05f*h.halfBeam : .35f*h.draft;
    const float level=water.z+lift*b.rise;
    const float response=clamp(23/std::sqrt(h.bow+h.stern),4,12);
    const float vz=b.velocity.z+clamp((level-b.p.z)*response*response-1.55f*response*b.velocity.z,-Gravity,4*Gravity)*dt;
    b.p={p.xy(),b.p.z+vz*dt};
    b.velocity={velocity.xy(),vz};
    b.wet=smooth(.25f+h.draft,.08f,b.p.z-level)*(1-b.rise*(foil || cushion ? .83f : .35f));
    const float slope=(1-.7f*b.rise)*std::min(1.f,response/8);
    const float trim=radians((h.drive==Drive::Sail ? -1.f : 1.5f)*b.rise)+h.squat(speed,b.rise,b.power);
    float lean=radians(h.lean)*b.rudder*smooth(.1f,.45f,pace);
    if (h.drive==Drive::Sail) {
        const V2 wind=unit(sea.waves[0].k);
        const float across=dot(wind,side);
        b.boom=damp(b.boom,std::copysign(lerp(.2f,foil ? .34f : 1.15f,.5f+.5f*dot(wind,ahead)),across),2.6f,dt);
        lean+=radians(foil ? -5.f : 13.f)*across;
    }
    b.yaw=yaw;
    b.pitch=damp(b.pitch,trim+slope*std::atan(dot(water.slope,ahead)),response,dt);
    b.roll=damp(b.roll,lean-slope*std::atan(dot(water.slope,side)),response,dt);
    b.spin=rotationBetween(skipper.last.frame(),b.frame())/dt;
}

// A pilot who takes a hit can pull up once, then settle back onto the route.
// Keep the start and end tangent to the flight path, including on a climb.
void breakAway(Rival& r,float elapsed,V3& p,V3& velocity) {
    const auto& air=skyport::airframe(r.pilot.plane.craft);
    const float effort=smooth(.68f,1.1f,r.pace)*smooth(2.4f,4.2f,air.height);
    if (effort<=0) return;
    if (r.reaction==0) r.reaction=elapsed;
    const float rise=effort*std::min(32.f,.45f*air.rotate);
    const float pull=effort*Gravity*std::min(3.f,.78f*(air.pull-1));
    const float rate=std::sqrt(2*pull/rise);
    const float angle=(elapsed-r.reaction)*rate;
    if (angle>=Tau) return;
    p.z+=.5f*rise*(1-std::cos(angle));
    velocity.z+=.5f*rise*rate*std::sin(angle);
}

void flyLine(Airfield::Pilot& pilot,const City& city,V3 p,V3 velocity,float turn,float power,float dt) {
    auto& f=pilot.plane;
    const auto& type=skyport::airframe(f.craft);
    const bool rotor=skyport::rotorcraft(f.craft),drone=skyport::drone(f.craft);
    const float height=p.z-flightSurface(city,p.xy());
    const float speed=len(velocity),pace=speed/type.top,ratio=speed/type.rotate;
    const float lateral=turn*speed;
    const float bank=rotor ? radians(drone ? 36.f : 27.f)*clamp(lateral/type.thrust,-1,1) :
        std::atan2(lateral,Gravity);
    const float limit=std::min(Airfield::Pilot::turnBank(type),std::asin(clamp((height-.5f)/type.halfSpan,.05f,1)));
    const float pitch=rotor ? -radians(drone ? 30.f : 19.f)*pace :
        std::atan2(velocity.z,len(velocity.xy()))+cruisePitch(f.craft,speed,p.z);
    const float rollRate=rotor ? radians(type.rollRate) : Airfield::Pilot::rollLimit(type,ratio,pilot.load);
    const float pitchRate=rotor ? radians(type.pitchRate) : Airfield::Pilot::flightPitch(type,ratio);
    const float response=rotor ? 1.f : type.agility;
    f.roll=approach(f.roll,damp(f.roll,clamp(bank,-limit,limit),5*response,dt),rollRate*dt);
    f.pitch=approach(f.pitch,damp(f.pitch,pitch,9*std::sqrt(response),dt),pitchRate*dt);
    f.yaw=heading(velocity.xy());
    f.p=p;
    f.velocity=velocity;
    f.climb=velocity.z;
    f.speed=speed;
    pilot.yawRate=wrapAngle(f.yaw-pilot.last.yaw)/dt;
    pilot.bankRate=(f.roll-pilot.last.roll)/dt;
    pilot.pitchRate=(f.pitch-pilot.last.pitch)/dt;
    pilot.aloft+=dt;
    // The lift bill includes a vertical pullout even when the heading stays straight.
    // Smooth the bank and instruments, not the force spent following the path.
    const V3 direction=unit(velocity,V3{dir(f.yaw),0});
    const V3 force=(direction-unit(pilot.last.velocity,direction))*(speed/dt)+Up*Gravity;
    pilot.lift=std::min(type.pull,len(force-direction*dot(force,direction))/Gravity);
    pilot.load=damp(pilot.load,pilot.lift,7,dt);
    pilot.throttle=rotor ? .5f+.45f*power : power;
    f.power=damp(f.power,pilot.throttle*(1-.35f*f.damage),7,dt);
    f.spin=wrapAngle(f.spin+propSpeed(f.craft,propPower(f))*dt);
    if (type.hover) f.tilt=damp(f.tilt,rotor ? 1.5f : 1.5f*smooth(1.25f,.75f,ratio),4,dt);
    const float retract=rotor ? smooth(4,16,height+std::min(0.f,f.climb)) :
        std::max(smooth(6,25,height),smooth(1.25f,1.6f,ratio));
    f.stow=approach(f.stow,retract,(drone ? 2.f : rotor ? 1.f : .74f)*dt);
    if (!rotor) {
        auto& s=f.surfaces;
        s.aileron=damp(s.aileron,clamp(pilot.bankRate/radians(type.rollRate),-1,1),12,dt);
        s.elevator=damp(s.elevator,clamp(pilot.pitchRate/radians(type.pitchRate)+.45f*std::abs(bank),-1,1),12,dt);
        s.rudder=damp(s.rudder,clamp(turn*.6f,-1,1),9,dt);
        s.flap=approach(s.flap,smooth(1.8f,1.2f,ratio),.6f*dt);
        s.brake=damp(s.brake,smooth(.2f,0,power),9,dt);
    }
    pilot.wake.follow(pilot,city,dt);
}

void disabled(Game& game,Airfield::Pilot& pilot,float dt) {
    auto& f=pilot.plane;
    if (f.wreck>0) {
        f.wreck+=dt;
        pilot.wake.follow(pilot,*game.city,dt);
        return;
    }
    fallCraft(pilot,dt);
    f.spin=wrapAngle(f.spin+propSpeed(f.craft,f.power)*dt);
    const float floor=flightSurface(*game.city,f.p.xy());
    if (f.p.z<=floor || planeStrike(*game.city,game.airfield,game.traffic,pilot.last,f)) {
        if (f.p.z<=floor) f.p.z=floor;
        if (waterAt(f.p.xy()) && f.p.z<=floor+.5f)
            game.sea.splash(f.p,9,.4f*skyport::airframe(f.craft).halfSpan);
        f.wreck=dt;
        f.speed=f.climb=f.power=0;
        f.velocity={};
    }
    pilot.wake.follow(pilot,*game.city,dt);
}

void advanceProgress(Rival& r,const Course& c,float travel,float clock,float dt) {
    auto& run=r.progress;
    const float before=run.distance;
    const float step=travel+r.remainder;
    run.distance+=step;
    r.remainder=step-(run.distance-before);
    const int gates=int(c.checkpoints.size());
    while (!run.finish) {
        const int lap=run.next/gates;
        const float gate=c.length()*lap+c.checkpoints[run.next%gates];
        if (run.distance<gate) break;
        run.passed=clock-dt*sat((run.distance-gate)/std::max(.001f,run.distance-before));
        if (++run.next%gates==0 && !c.pursuit) {
            float previous=0;
            for (float split:run.splits) previous+=split;
            run.splits.push_back(run.passed-previous);
            if (lap+1==c.laps) run.finish=run.passed;
        }
    }
}
} // namespace

void Game::lineUpCraftRivals() {
    const auto& c=*race.craft;
    const bool boat=skipper.active,chase=race.tag();
    const auto& hull=hullOf(skipper.boat.vessel);
    const auto& f=pilot.plane;
    const auto& air=skyport::airframe(f.craft);
    const float length=boat ? hull.bow+hull.stern : air.nose+air.tail;
    const float beam=boat ? hull.halfBeam : air.halfSpan;
    const float speed=boat ? 0.f : f.speed;
    const float skill=std::min(4.f,4.f/3.f*float(std::max(0,race.skill))); // Sport has the pace and the gates of all levels above it.
    const float width=std::min(c.width[0],c.width[1]);
    const float step=std::max(1.28f*length,.65f*(boat ? hull.top : speed));
    const bool paired=.49f*width>1.25f*beam;
    for (int i=0;i<int(race.rivals.size());++i) {
        auto& r=race.rivals[i];
        r.pilot={};
        r.skipper={};
        r.here=i<race.pack;
        if (!r.here) {
            r.progress.distance=Race::OffCourse;
            continue;
        }
        r.progress={};
        r.pilot.active=!boat;
        r.skipper.active=boat;
        r.remainder=0;
        r.speed=speed;
        r.pace=(.68f+.14f*skill)*(1-.038f*i);
        // One saves power for the run home, another pushes hardest early.
        r.late=r.pace*(chase ? 1.f : i==1 ? 1.08f : i==0 ? .98f : 1.03f);
        r.reaction=boat && !chase ? .09f+.05f*(4-skill)+.04f*i : 0.f;
        r.pursuit.line=c.route.line;
        r.pursuit.distance=c.length();
        if (chase) {
            const bool rotor=!boat && skyport::rotorcraft(f.craft);
            // A longer straight gives a fast jet room for a pass. On water
            // the harder routes put the boat farther into the first bend.
            const float lead=boat ? 1.25f*length+hull.top*(.72f+.24f*skill+.32f*(c.rating-1)) :
                1.5f*length+speed*((rotor ? 1.4f : 2.05f)+.16f*skill);
            r.progress.distance=std::min(lead,(boat ? .85f : rotor ? .20f : .32f)*c.arc[1]);
            // A heavy lifter fills the sight at a light aircraft's distance.
            // Let it reach the break before we catch it, with the same damage per hit.
            if (!boat) {
                const float spacing=std::min((rotor ? .40f : .52f)*c.arc[1],24.f*air.height);
                r.progress.distance=std::max(r.progress.distance,spacing);
            }
            if (boat) r.speed=std::min(hull.top*(.12f+.08f*c.rating),.65f*c.pace.front());
            r.offset=(.48f+.25f*skill)*std::max(beam,.15f*(boat ? hull.top : speed));
            if (!boat) {
                const V3 bore=f.frame().point(fittings(f.craft).gun(0));
                r.headway.p=bore+f.frame().x*(r.progress.distance-fittings(f.craft).muzzle.x)-Up*air.bodyCenter().z;
                // Rotorcraft dip their noses to move forward. Give the
                // runner a lower line to chase and climb out of the shot.
                if (rotor) r.headway.p.z-=std::min(.68f*c.clearance[0],air.height*(.82f+.23f*skill+.12f*c.rating));
                else r.headway.p.z+=air.height*smooth(7,16,air.height)*(.38f+.17f*skill);
            }
        } else {
            // A leader and two staggered lanes. Fall into single file where wings would overlap.
            const float side=i%2 ? -1.f : 1.f,master=mastery(race);
            // The better they drive, the less of a head start they need.
            const float row=std::max(1.28f*length,step*lerp(1.f,.4f,master)),interval=paired ? .58f*row : row;
            const float lead=std::min(.84f*c.arc[1],.75f*row+interval*(race.pack-1));
            r.progress.distance=std::max(0.f,lead-interval*i);
            r.offset=side*std::max(2.4f*beam,std::min(width*.45f,step*(i==0 ? .33f : .58f)));
            auto& line=r.pursuit.line;
            for (int j=0;j<int(line.size());++j) {
                const auto axis=j==0 ? unit(line[1]-line[0]) : craftGateNormal(c,j);
                const float roomLeft=std::max(.05f*c.width[j],c.width[j]-1.1f*beam);
                const float space=j==0 && !c.circuit ? .85f*c.width[j] : std::min(.49f*c.width[j],roomLeft);
                const V3 across=unit(cross(Up,axis));
                float offset=clamp(r.offset,-space,space);
                if (const int end=int(line.size())-1; j>0 && (j<end || c.circuit)) {
                    // The best cut every gate on the inside, one a little deeper than the other.
                    const auto& gate=c.route.line;
                    const float turn=dot(unit(gate[j==end ? 1 : j+1]-gate[j])-unit(gate[j]-gate[j-1]),across);
                    offset=lerp(offset,clamp(4*turn,-1,1)*std::min(space,(.32f-.07f*i)*c.width[j]),master);
                }
                line[j]+=across*offset;
            }
            if (c.circuit) line.back()=line.front();
        }
        const int own=boat ? skipper.boat.livery : f.livery;
        int coat=(own+1+i%(LiveryCount-1))%LiveryCount;
        if (chase) {
            // Prefer red or orange against sky and water, including custom airframe palettes.
            const auto contrast=[&](int livery) {
                const RGB color=boat ? boatColor(skipper.boat.vessel,livery) : planeColor(f.craft,livery);
                return 2*int(color>>16)-int(color>>8&255)-int(color&255);
            };
            for (int k=0;k<LiveryCount;++k) if (k!=own && contrast(k)>contrast(coat)) coat=k;
        }
        const auto [p,tangent]=lineAt(c,r,r.progress.distance);
        const float yaw=heading(tangent.xy());
        if (boat) {
            auto& crew=r.skipper;
            crew.boat=Boat{.vessel=skipper.boat.vessel,.livery=coat,.p={p.xy(),sea.at(p.xy()).z},.yaw=yaw};
            crew.last=crew.boat;
        } else {
            auto& other=r.pilot;
            other.grounded=other.wake.grounded=false;
            other.plane=f;
            other.plane.livery=coat;
            other.plane.p=p;
            other.plane.velocity=unit(tangent)*speed;
            other.plane.yaw=yaw;
            other.plane.spin=wrapAngle(f.spin+(i+1)*1.7f);
            other.last=other.plane;
        }
    }
}

void Game::moveCraftRivals(float dt) {
    const auto& c=*race.craft;
    for (int i=0;i<race.pack;++i) {
        auto& r=race.rivals[i];
        if (!r.here) continue;
        // A finished aircraft flies off the end of an open course. Retain
        // its time on the board without extrapolating it beyond the world.
        if (r.pilot.active && r.progress.finish>0 && !c.circuit && r.progress.distance>c.length()+2500) {
            r.here=false;
            continue;
        }
        if (r.skipper.active) r.skipper.last=r.skipper.boat;
        else {
            r.pilot.last=r.pilot.plane;
            if (r.pilot.plane.damage>=1) {
                disabled(*this,r.pilot,dt);
                continue;
            }
        }
        const bool boat=r.skipper.active;
        const auto& hull=hullOf(r.skipper.boat.vessel);
        const auto& air=skyport::airframe(r.pilot.plane.craft);
        const bool rotor=!boat && skyport::rotorcraft(r.pilot.plane.craft);
        const float top=boat ? hull.top : air.top;
        const float push=boat ? hull.launch : rotor ? air.thrust : planePull(air,0,Shelf,0,0);
        const float deployment=boat || rotor ? 0.f : Airfield::Pilot::airbrake(air,r.speed/air.rotate);
        const Brakes brakes=boat ? Brakes{hull.stop,hull.thrust/(top*top)} :
            rotor ? Brakes{2.6f*air.thrust,0} :
            Brakes{Airfield::Pilot::BrakeGrab*deployment,Airfield::Pilot::BrakeDrag*deployment+air.thrust/(top*top)};
        const float master=mastery(race);
        float goal=targetSpeed(c,r,brakes,master);
        if (race.pack>1) goal=followPack(race,r,goal,boat ? hull.bow+hull.stern : air.nose+air.tail,boat ? hull.halfBeam : air.halfSpan);
        if (!boat && !rotor) goal=std::max(goal,MinFlightPace*air.rotate);
        if (boat && r.progress.finish>0 && !c.circuit) {
            // Clear the stripe before idling so a long hull behind can still finish.
            const float length=hull.bow+hull.stern;
            goal=std::min(goal,.32f*top*smooth(1.8f*length,1.4f*length,r.progress.distance-c.length()));
        }
        if (race.elapsed<r.reaction) goal=0;
        const float old=r.speed;
        // The player's engine, drag and bottle are the limit of every level.
        float gain=push;
        const float next=goal<old ? goal : damp(old,goal,rotor ? 4.f : 2.f+3*master,dt);
        if (!rotor) {
            const float charge=boat ? r.skipper.boat.nitro : r.pilot.nitro;
            const float flame=boat ? r.skipper.boat.boost : r.pilot.boost;
            const bool nitro=master>0 && goal>1.04f*old && charge>(flame>0 ? .02f : lerp(.9f,.2f,master));
            if (boat) gain=boatPull(r.skipper.boat,sea,old,(next-old)/dt,nitro,dt);
            else {
                auto& other=r.pilot;
                burnBottle(other.nitro,other.boost,other.spent,nitro,dt,1,NitroRefill);
                gain=planePull(air,old,other.plane.p.z,other.boost,other.lift)-Gravity*other.plane.velocity.z/std::max(1.f,old);
            }
            if (master==0) gain=std::min(gain,push);
            else gain-=(boat ? .05f : .12f)*master*std::max(0.f,gain); // Jets gain speed all the way to the finish, so a faultless player needs a little of it to pass.
        }
        r.speed=boat ? std::max(0.f,old+dt*gain) : std::max(old-dt*brakes.at(old),std::min(next,old+dt*gain));
        const float demand=sat(r.speed*r.speed/(top*top)+(r.speed-old)/(dt*push));
        const float travel=.5f*(old+r.speed)*dt;
        const auto mid=lineAt(c,r,r.progress.distance+.5f*travel);
        advanceProgress(r,c,travel/std::max(.4f,len(mid.second)),race.elapsed,dt);
        auto [p,tangent]=lineAt(c,r,r.progress.distance);
        V3 velocity=unit(tangent)*r.speed;
        if (race.tag() && !boat && !rotor && r.pilot.plane.damage>0) breakAway(r,race.elapsed,p,velocity);
        const float yaw=heading(tangent.xy());
        const float look=boat ? .28f : rotor ? .18f : .44f;
        const auto ahead=lineAt(c,r,r.progress.distance+r.speed*look);
        const float turn=wrapAngle(heading(ahead.second.xy())-yaw)/look;
        if (boat) floatHull(r.skipper,sea,p,velocity,yaw,turn,dt);
        else flyLine(r.pilot,*city,p,velocity,turn,demand,dt);
    }
}
} // namespace night

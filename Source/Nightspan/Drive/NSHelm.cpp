#include "NSBayCourse.h"
#include "NSBoat.h"
#include "NSSea.h"
#include "NSVehicle.h"

// What a boat does beyond floating: engine, helm, lean, foils and cushion, and everything hard it can run into.
// All forces are per kilogram. The sea's own come from hydrodynamics().
namespace night {
namespace {

constexpr float AirPull=1.5f; // Gravity off a crest or a ramp. Less of it feels like floating.
constexpr float NitroPush=10,NitroShare=.35f;  // Base push in m/s^2 and a share of cruise thrust.
constexpr float NitroTop=1.20f,NitroLead=7;    // How far past the top speed it carries: a share, and m/s that count most for the slow.

V3 inertia(const Hull& h) { // Radii of gyration squared about the boat's own axes.
    const float length=h.bow+h.stern,beam=2*h.halfBeam;
    return {.115f*(beam*beam+.25f*h.height*h.height),.068f*length*length,.073f*length*length};
}

bool racing(const Hull& h) {return h.kind==Craftwork::Race && h.ride==Ride::Plane;}
float briskness(const Hull& h) {return clamp(9.5f/std::sqrt(h.bow+h.stern),1.3f,6.f)*(racing(h) ? 1.7f : 1.f);} // How quickly a hull this size answers.
float nitroPush(const Hull& h,float speed) {
    const float kick=std::min(NitroPush+NitroShare*h.thrust,2.2f*h.launch);
    return kick*smooth(NitroTop*h.top+NitroLead,h.top,speed);
}

// Gross pull at the propulsor. A jet ski hits hardest off the line, a tall-geared racer once clear of its bow wave.
float fullAhead(const Hull& h,float speed) {
    const float pace=speed/h.top;
    const float running=smooth(.12f,.58f,pace);
    float push=lerp(h.launch,h.thrust,running);
    const float extra=racing(h) ? .40f : h.ride==Ride::Displace ? .06f : .16f;
    push+=extra*h.thrust*running*smooth(1.f,.70f,pace);
    if (h.ride==Ride::Hover && h.drive==Drive::Air) {
        const float wave=(speed-6.3f)/2.4f; // Griffon's cushion climbs over its wave before it runs free.
        push*=1-.17f*std::exp(-wave*wave);
    }
    return push;
}

float fullBend(const Hull& h) {
    // What only skims over the water turns its nose first and slides after it.
    const float drift=h.drive==Drive::Air ? .8f : h.drive==Drive::Ion ? .5f : h.ride==Ride::Foil ? .20f : .19f+.02f*briskness(h);
    return drift*h.grip*h.top;
}

// What the helm holds, before the water has its say.
struct Motion {
    Frame b;
    V3 velocity,spin,k;
    V3 at(V3 arm) const {return velocity+cross(spin,arm);}
    V3 turned(V3 torque) const {return b.vector({dot(b.x,torque)/k.x,dot(b.y,torque)/k.y,dot(b.z,torque)/k.z});}
    void kick(V3 arm,V3 impulse) {
        velocity+=impulse;
        spin+=turned(cross(arm,impulse));
    }
    // Stop what closes in along the normal, with friction along the face. Returns the closing speed.
    float stop(V3 arm,V3 normal,V3 moving,float rebound,float friction) {
        const V3 slide=at(arm)-moving;
        const float closing=-dot(slide,normal);
        if (closing<=0) return 0;
        const auto weight=[&](V3 axis) {return 1+dot(cross(arm,axis),turned(cross(arm,axis)));};
        const float push=closing*(1+rebound)/weight(normal);
        kick(arm,normal*push);
        const V3 along=slide+normal*closing;
        const float rub=len(along);
        if (rub>.01f) kick(arm,along*(-std::min(friction*push,rub/weight(along/rub))/rub));
        return closing;
    }
};

// The waterline from above: a pointed bow, full shoulders and a square stern. Clockwise.
std::array<V2,8> outline(const Hull& h) {
    const float w=h.halfBeam;
    if (h.kind==Craftwork::Race && h.ride==Ride::Plane && w>1.7f) // Twin bows.
        return {{{h.bow,.7f*w},{.5f*h.bow,w},{-.4f*h.stern,w},{-h.stern,.9f*w},{-h.stern,-.9f*w},{-.4f*h.stern,-w},{.5f*h.bow,-w},{h.bow,-.7f*w}}};
    return {{{h.bow,.10f*w},{.52f*h.bow,.78f*w},{-.2f*h.stern,w},{-h.stern,.86f*w},{-h.stern,-.86f*w},{-.2f*h.stern,-w},{.52f*h.bow,-.78f*w},{h.bow,-.10f*w}}};
}

// A blow at this point of the outline. A touch at a berth leaves no mark. From about 10 mph the hull dents, and from about 25
// it breaks open. Ships are built of steel.
void strike(Boat& boat,const Hull& h,V2 at,V2 inward,float load,float slide,float harm) {
    if (harm<=0) return;
    const float severity=load*std::sqrt(harm)*lerp(1.f,.6f,smooth(8000.f,80000.f,h.mass));
    const float crush=sat((severity-2.5f)/14),scrape=std::max(.9f*smooth(2.f,13.f,severity),smooth(2.f,30.f,std::abs(slide)*std::min(severity,2.f)));
    if (crush<.02f && scrape<.08f) return;
    Damage& d=boat.damage;
    // The steps that one contact takes count as one blow.
    if (d.quiet>=.16f) d.priorLoss=d.powerLoss;
    d.quiet=0;
    bool changed=d.record({at,inward,std::max(.004f,h.give()*crush),clamp(h.halfBeam,.6f,3.2f)*lerp(.7f,1.15f,crush),scrape});
    // The engine sits aft, but a hard stop shakes it off its mounts from anywhere.
    const float hit=.85f*smooth(8.f,22.f,severity)*lerp(.45f,1.f,smooth(.3f*h.bow,-.7f*h.stern,at.x));
    const float loss=std::min(.85f,std::max(d.priorLoss,hit)+.35f*std::min(d.priorLoss,hit));
    if (loss>d.powerLoss+.01f) {
        d.powerLoss=loss;
        d.heatEnd=-1;
        changed=true;
    }
    if (changed) ++d.revision;
}

struct Touch {V2 normal{}; float depth=0; V2 point{};};

// Separating axes between the hull from above and a box. The normal points at the hull.
bool overlap(std::span<const V2> hull,const Footprint& box,Touch& out) {
    const V2 f=dir(box.yaw),r=right(f),half=box.size*.5f,c=box.base.xy();
    out.depth=1.e9f;
    const auto axis=[&](V2 n) {
        float low=1.e9f,high=-1.e9f;
        for (V2 p:hull) {const float d=dot(p-c,n); low=std::min(low,d); high=std::max(high,d);}
        const float reach=half.x*std::abs(dot(f,n))+half.y*std::abs(dot(r,n));
        const float ahead=reach-low,behind=high+reach;
        if (ahead<=0 || behind<=0) return false;
        const float depth=std::min(ahead,behind);
        if (depth<out.depth) {out.depth=depth; out.normal=ahead<behind ? n : -n;}
        return true;
    };
    if (!axis(f) || !axis(r)) return false;
    for (std::size_t i=0;i<hull.size();++i) if (!axis(unit(right(hull[(i+1)%hull.size()]-hull[i])))) return false;
    // Halfway along what the two share across the normal.
    const V2 t=right(out.normal);
    const auto run=[&](auto each,float sign) {
        float best=1.e9f,low=1.e9f,high=-1.e9f;
        each([&](V2 p) {best=std::min(best,sign*dot(p,out.normal));});
        each([&](V2 p) {if (sign*dot(p,out.normal)<best+out.depth+.05f) {low=std::min(low,dot(p,t)); high=std::max(high,dot(p,t));}});
        return V2{low,high};
    };
    const V2 a=run([&](auto see) {for (V2 p:hull) see(p);},1);
    const V2 b=run([&](auto see) {for (float x:{-1.f,1.f}) for (float y:{-1.f,1.f}) see(c+f*(x*half.x)+r*(y*half.y));},-1);
    const float along=.5f*(std::max(a.x,b.x)+std::min(a.y,b.y));
    float face=1.e9f;
    for (V2 p:hull) face=std::min(face,dot(p,out.normal));
    out.point=t*along+out.normal*face;
    return true;
}

// Which way the water lies from a point on or near the shore.
V2 seaward(V2 p) {
    constexpr float e=5;
    V2 way{};
    for (int i=0;i<16;++i) {
        const V2 d=dir(i*Tau/16);
        for (float r:{.35f*e,e,2.5f*e}) if (waterAt(p+d*r)) way+=d;
    }
    return unit(way,{});
}

void collide(Boat& boat,Motion& m,const Hull& h,const City& city,std::span<const std::pair<Footprint,V3>> moving,float dt,float harm) {
    std::array<V2,8> shape=outline(h);
    const V2 center=m.b.origin.xy();
    for (V2& p:shape) p=m.b.point({p,0}).xy();
    const float keel=m.b.origin.z-.6f*h.draft,rail=m.b.origin.z+std::max(.5f,.28f*std::min(h.height,.5f*(h.bow+h.stern)));
    const float reach=std::hypot(std::max(h.bow,h.stern),h.halfBeam);
    const V2 ahead=unit(m.b.x.xy()),abeam=right(ahead);
    float hardest=0;
    const auto shove=[&](V2 normal,float depth,V2 point,V3 speed,bool hull=true) {
        const V3 arm{point-center,.12f*(rail-m.b.origin.z)},was=m.velocity;
        const float slide=cross(normal,(m.at(arm)-speed).xy()),closing=m.stop(arm,{normal,0},speed,.22f,.16f);
        hardest=std::max(hardest,closing);
        // What she is hurt by is the speed it takes from her.
        if (hull) strike(boat,h,{dot(arm.xy(),ahead),dot(arm.xy(),abeam)},{dot(normal,ahead),dot(normal,abeam)},std::min(closing,1.3f*len(m.velocity-was)),slide,harm);
        m.b.origin+=V3{normal*std::min(depth,8*dt+.5f*depth),0};
    };
    const auto solid=[&](const Footprint& f,V3 speed) {
        if (f.base.z>rail || f.base.z+f.height<keel) return;
        const float room=reach+.5f*(f.size.x+f.size.y);
        Touch touch;
        if (len2(f.base.xy()-center)<room*room && overlap(shape,f,touch)) shove(touch.normal,touch.depth,touch.point,speed);
    };
    // Fast hulls run up the ramps, ships only bump into them.
    const std::array<V2,8> own=outline(h);
    bool climbing=false;
    if (h.ride!=Ride::Displace) for (float x:{.85f*h.bow,.2f*h.bow,-.9f*h.stern}) for (float y:{-.6f*h.halfBeam,.6f*h.halfBeam}) {
        const V3 low=m.b.point({x,y,-.5f*std::min(h.draft,.5f)});
        V2 slope{};
        const float into=bay::rampAt(low.xy(),&slope)-low.z;
        if (into<-3 || into>1.3f) continue;
        climbing=true;
        if (into<=0) continue;
        m.stop(low-m.b.origin,unit(V3{-slope,1}),{},0,.02f);
        m.b.origin.z+=std::min(into,4*dt+.35f*into);
        boat.air=0;
    }
    const int column=cellCoord(center.x),row=cellCoord(center.y);
    for (int y=row-1;y<=row+1;++y) for (int x=column-1;x<=column+1;++x)
        if (const auto cell=city.cells.find(cellKey(x,y)); cell!=city.cells.end())
            if (!climbing) for (const Footprint& f:cell->second.fixtures) solid(f,{});
    for (const auto& [f,speed]:moving) solid(f,speed);
    // Buoys give way: the hull throws them aside, they lie over and swing back on their chains.
    for (Nudge& k:boat.nudges) if (k.buoy>=0) {
        k.rate-=(k.shift*2.2f+k.rate*1.1f)*dt;
        k.shift+=k.rate*dt;
        k.sway-=(k.lean*16+k.sway*1.5f)*dt;
        k.lean+=k.sway*dt;
        if (const float far=len(k.lean); far>1.3f) k.lean*=1.3f/far;
        if (len2(k.shift)+len2(k.rate)+len2(k.lean)+len2(k.sway)<1.e-4f) k={};
    }
    for (std::size_t i=0;i<bay::Buoys.size();++i) {
        const V2 anchor=bay::Buoys[i].p;
        if (len2(anchor-center)>(reach+9)*(reach+9)) continue;
        Nudge* k=std::ranges::find(boat.nudges,int(i),&Nudge::buoy);
        const bool fresh=k==boat.nudges.end();
        const V2 off=anchor+(fresh ? V2{} : k->shift)-center;
        const float x=dot(off,ahead),y=dot(off,abeam),bow=sat(x/h.bow),past=std::max({0.f,x-h.bow,-h.stern-x});
        if (past>=1.1f || m.b.point({x,0,-.5f*h.draft}).z>2.6f) continue;
        const float depth=h.halfBeam*lerp(1.f,.1f,bow*bow)+std::sqrt(1.21f-past*past)-std::abs(y);
        if (depth<=0) continue;
        if (fresh) {
            k=std::ranges::min_element(boat.nudges,{},[](const Nudge& old) {return old.buoy<0 ? -1.f : len2(old.shift);});
            *k={.buoy=int(i)};
        }
        const V2 out=abeam*(y<0 ? -1.f : 1.f),normal=unit(out+ahead*(.4f*bow));
        const V3 arm{off,0};
        const float closing=dot(m.at(arm).xy()-k->rate,normal);
        k->shift+=out*std::min(depth,30*dt);
        if (closing<=0) continue;
        k->rate+=normal*(1.25f*closing);
        k->sway+=normal*std::min(.5f*closing,7.f);
        m.kick(arm*.3f,{normal*(-1.25f*closing*60/(60+h.mass)),0}); // Little of it turns the boat, or a dinghy would spin.
        hardest=std::max(hardest,std::min(.35f*closing,6.f));
    }
    // Whatever stands too tall for a bridge stops at its deck. A foiler stands higher the faster she goes, so her masthead may brush it.
    const float mast=(h.ride==Ride::Foil && h.drive==Drive::Sail ? .9f : 1.f)*h.height;
    if (const auto over=city.nearby.find(cellKey(column,row)); over!=city.nearby.end()) for (Span span:over->second) {
        const Road& road=city.roads[std::size_t(span.road)];
        if (road.deck!=Deck::HighBridge && road.deck!=Deck::LowBridge && road.deck!=Deck::Viaduct) continue;
        const V3 a=road.path[std::size_t(span.segment)],d=road.path[std::size_t(span.segment)+1]-a;
        const float run=len(d.xy());
        if (run<.01f) continue;
        const V2 axis=d.xy()/run,offset=center-a.xy();
        const float along=dot(offset,axis),aside=cross(axis,offset),z=a.z+d.z*sat(along/run);
        const float depth=road.halfWidth+.12f*(h.bow+h.stern)-std::abs(aside);
        if (along<0 || along>run || depth<=0 || z<rail || z-road.girder(z)>m.b.origin.z+mast) continue;
        const V2 out=right(axis)*(aside<0 ? -1.f : 1.f);
        shove(out,depth,center+out*(-.12f*(h.bow+h.stern)),{},false);
    }

    // Quays drop straight into the water. Whoever clears the coping comes down on the paving instead.
    boat.aground=false;
    for (std::size_t i=0;i<shape.size();++i) {
        const V2 p=shape[i];
        if (waterAt(p)) continue;
        const float land=std::max(city.landHeight(p),waterLevel(p));
        const V3 low=m.b.point({own[i],-.5f*std::min(h.draft,.5f)});
        if (low.z<land-1.1f) {
            const V2 out=seaward(p);
            if (len2(out)==0) continue;
            float depth=0;
            while (depth<6 && !waterAt(p+out*depth)) depth+=.1f;
            shove(out,depth,p,{});
        } else if (low.z<land) {
            boat.aground=true;
            const float closing=m.stop(low-m.b.origin,Up,{},.05f,.55f);
            hardest=std::max(hardest,.4f*closing);
            strike(boat,h,own[i],unit(-own[i]),.8f*closing,0,harm);
            m.b.origin.z+=std::min(land-low.z,2*dt);
        }
    }
    boat.impact=std::max(boat.impact,hardest);
}

} // namespace

Breach breach(const Boat& boat) {
    const Hull& h=hullOf(boat.vessel);
    Breach out;
    for (const auto& d:boat.damage.dents) {
        const float open=smooth(.5f,1.f,d.depth/h.give());
        out.size+=open;
        out.at+=V2{d.center.x/(d.center.x>0 ? h.bow : h.stern),d.center.y/h.halfBeam}*open;
    }
    if (out.size>0) out.at*=1/out.size;
    return out;
}

void repair(Boat& boat) {
    const auto revision=boat.damage.revision;
    boat.damage={};
    if (revision) boat.damage.revision=revision+1; // The hull has to be drawn again.
    boat.flooded=0;
}

float bendLimit(const Hull& h) {
    return fullBend(h)*(1-h.helmLoss);
}

float boatTurn(const Hull& h,float speed,float power,bool sliding) {
    const float run=std::abs(speed),wash=std::abs(power);
    const float bend=fullBend(h);
    float most=std::min(h.turn,bend/std::max(4.f,run));
    if (h.ride!=Ride::Displace && !sliding) {
        const float cruise=h.drive==Drive::Air || h.drive==Drive::Ion ? .4f*h.top : std::min(.7f*h.top,30.f);
        most=std::min(most,std::min(h.turn,bend/cruise)*lerp(.5f+.25f*wash,1.f,sat(run/cruise)));
    }
    // Apply the cut after both caps so the propwash at the berth stays intact even on a ship limited by rudder rate.
    const float fast=smooth(2.f,std::min(.55f*h.top,26.f),run);
    most*=1-h.helmLoss*fast;
    const float coast=h.drive==Drive::Jet ? .43f : h.drive==Drive::Air ? .58f : h.drive==Drive::Outboard ? .14f : .07f;
    most*=1-coast*fast*(1-smooth(0,.7f,wash));
    const float flow=speed+5*std::max(0.f,power)*smooth(-1,0,speed)+3*std::min(0.f,power)*smooth(2,0,speed);
    return most*clamp(flow/(1.6f+.09f*(h.bow+h.stern)),-1,1);
}

namespace {
constexpr float CloseRate=7.f;
float reverseRate(const Hull& h) {
    return h.drive==Drive::Jet ? lerp(9.f,1.9f,smooth(3,16,h.bow+h.stern)) : 1.55f*briskness(h);
}
float aheadPull(const Boat& boat,const Hull& h,const Sea& sea,V2 bearing,float speed) {
    float push=fullAhead(h,speed);
    const float helm=boat.rudder*boat.rudder;
    if (h.drive==Drive::Jet) push*=1-.12f*helm*boat.rise;
    if (h.drive==Drive::Sail) {
        const float headwind=smooth(.55f,1.f,-dot(unit(sea.waves[0].k),bearing));
        push*=1-(.22f*headwind+.15f*helm)*smooth(1,5,speed);
    }
    return push;
}
float idleDrag(const Hull& h,float speed,float power) {
    if (h.ride!=Ride::Plane || h.drive==Drive::Air) return 0;
    const float idle=power<0 ? 1+power : 1-smooth(0,.45f,power);
    return (h.drive==Drive::Jet ? .13f : .08f)*h.thrust*smooth(.5f,h.plane,speed)*idle;
}
}

float Boat::brakeDelay() const {
    const float left=1+std::min(0.f,power);
    return std::max(0.f,power)/CloseRate+.5f*left*left/reverseRate(hullOf(vessel));
}

void Boat::throttle(float demand,bool nitroHeld,float dt,float cost) {
    const Hull& h=hullOf(vessel);
    const bool turbine=vessel==Vessel::Mystic || vessel==Vessel::Hydroplane || vessel==Vessel::Wally;
    const float spool=turbine ? 2.4f : (h.ride==Ride::Displace ? 1.6f : 2.2f)*briskness(h);
    const float rate=power*demand<0 || std::abs(demand)<std::abs(power) ? CloseRate : demand<0 ? reverseRate(h) : spool;
    power=approach(power,demand,dt*rate);
    // A reversing bucket must never leave the forward boost pushing through it.
    if (demand<0 || power<0 || capsized) {
        boost=0;
        nitroHeld=false;
    }
    burnBottle(nitro,boost,spent,nitroHeld,dt,cost,NitroRefill);
}

float boatPull(Boat& boat,const Sea& sea,float speed,float request,bool nitroHeld,float dt) {
    const Hull& h=hullOf(boat.vessel);
    // The player's hull already feels this drag through hydrodynamics() or the cushion.
    const float pace=h.plane>0 ? std::abs(speed)/h.plane : 0.f;
    const float drag=h.ride==Ride::Hover ? h.thrust*speed*speed/(h.top*h.top) : h.waterDrag(speed,pace);
    const float ahead=aheadPull(boat,h,sea,dir(boat.yaw),speed);
    const float need=request+drag;
    boat.throttle(clamp(need/(need>0 ? ahead : h.stop),-1,1),nitroHeld,dt);
    return boat.power*(boat.power>0 ? ahead : h.stop)-drag-idleDrag(h,speed,boat.power)+nitroPush(h,speed)*boat.boost;
}

void helm(Boat& boat,const City& city,const Sea& sea,const Controls& input,std::span<const std::pair<Footprint,V3>> moving,float dt,float harm) {
    const Hull& h=hullOf(boat.vessel);
    const bool racer=racing(h);
    const float brisk=briskness(h);
    const float speed=boat.speed();

    // Water comes in through every hole, and her pump only keeps up with a crack. Once it reaches the engine, that dies.
    Damage& damage=boat.damage;
    damage.quiet=std::min(1.f,damage.quiet+dt);
    if (const float hole=std::min(breach(boat).size,2.5f); hole>.15f && boat.wet>0) boat.flooded=std::min(1.f,boat.flooded+hole/32*dt);
    const float dry=smooth(.95f,.7f,boat.flooded);
    if (damage.powerLoss>.30f) damage.heat=approach(damage.heat,dry*(.12f+.5f*smooth(.30f,.85f,damage.powerLoss)),(dry>.5f ? .06f : .2f)*dt);

    // The throttle closes quickly. Turbines take time to spool back up and big buckets take time to swing astern.
    const float gas=sat(input.throttle),brake=sat(input.brake);
    const float demand=(brake>0 ? -brake : gas)*dry;
    // Foils and cushions keep the hull dry and a racer skips from crest to crest, so only a real jump takes the push away.
    const bool aloft=h.drive==Drive::Air || h.drive==Drive::Ion || h.drive==Drive::Sail;
    const float jet=aloft ? 1.f : smooth(.5f,.2f,boat.air);
    boat.throttle(demand,input.nitro && brake==0,dt,jet);
    boat.rudder=damp(boat.rudder,clamp(input.steer,-1,1),3*brisk+5,dt);
    boat.shaft=wrapAngle(boat.shaft+(speed*.4f+46*boat.power)*dt);

    Motion m{boat.frame(),boat.velocity,boat.spin,inertia(h)};
    const Hydro water=hydrodynamics(boat,h,sea,dt);
    const Swell under=sea.at(boat.p.xy());
    const bool rides=h.ride==Ride::Foil || h.ride==Ride::Hover;
    const float upright=m.b.z.z;
    const float afloat=smooth(.5f,.1f,boat.flooded); // The water in her weighs more than foils or a cushion can lift.
    // Foils bite only while they are still under the surface.
    const float clearance=boat.p.z-under.z,deep=h.ride==Ride::Foil ? .62f*h.draft : .30f+.05f*h.halfBeam;
    boat.rise=h.riseAt(boat.rise,speed,afloat,dt);
    const float carried=rides && upright>.3f ? boat.rise*smooth(1.35f*deep+.5f,1.02f*deep,clearance) : 0.f;
    const float grip=std::max(sat(water.wet*1.6f),carried); // Of the water on the hull, or on what carries it.
    boat.wet=water.wet;
    boat.air=grip<.02f ? boat.air+dt : 0.f;

    const V3 ahead=m.b.x;
    const V2 bearing=unit(ahead.xy(),dir(boat.yaw)),side=right(bearing);
    V3 force=water.force-Up*(Gravity*lerp(1.f,AirPull,smooth(.02f,.12f,boat.air)));
    V3 torque=water.torque;

    // Thrust leaves the screw, so it dies when the stern comes out of the water. Fans push anywhere.
    // The screws of a racer are made to run half out of it.
    const float bite=aloft ? 1.f : smooth(0,racer ? .04f : .15f,grip);
    const float rudder=std::abs(boat.rudder);
    float push=aheadPull(boat,h,sea,bearing,speed)*std::max(0.f,boat.power);
    // A reversing bucket or screw arrests forward travel first, then drives astern.
    // The tug's azimuth drives and the double-ended ferry can work nearly as hard either way.
    const bool twoWay=boat.vessel==Vessel::Damen || boat.vessel==Vessel::Cormorant;
    const float astern=twoWay ? .95f*fullAhead(h,-speed) : std::min(.8f*h.stop,.48f*h.launch);
    push+=std::min(0.f,boat.power)*lerp(astern,h.stop,smooth(0,4,speed));
    push*=1-damage.powerLoss;
    const float boost=nitroPush(h,speed)*boat.boost*dry;
    // Bow up runs free and fast, bow down digs in and turns.
    const float trim=clamp(input.pitch,-1,1);
    if (push>0) push*=1+.06f*trim*smooth(.5f*h.top,.9f*h.top,speed);
    const float drive=push*bite+boost*jet;
    force+=V3{bearing*drive,ahead.z*drive*.3f};
    // A square stern pushes a wall of water.
    if (speed<0 && !twoWay) force+=V3{bearing*(astern*std::pow(-speed/std::min(9.f,.4f*h.top),2.f)),0}*grip;
    // Full of water she wallows and never gets onto the plane.
    if (boat.flooded>0) force-=V3{bearing*(1.1f*h.thrust*boat.flooded*clamp(speed/std::max(3.f,.4f*(h.plane>0 ? h.plane : h.top)),-1,1)),0}*grip;
    // With the throttle shut a planer's stern settles, while a displacement hull or a cushion carries on.
    force-=V3{bearing*idleDrag(h,speed,boat.power),0}*grip;
    if (carried>0) {
        // Hold the height over the averaged surface, and slide less than a hull because the struts do not.
        const float target=under.z+deep*boat.rise;
        const float lift=clamp(Gravity+(target-boat.p.z)*30-(boat.velocity.z-.6f*under.velocity.z)*8,0,4*Gravity);
        force+=Up*(lift*carried);
        const float free=1-sat(water.wet*1.6f);
        force-=V3{side*(h.grip*dot(boat.velocity.xy(),side)*carried*free),0};
        force-=V3{bearing*((h.ride==Ride::Foil ? .5f : 1.f)*h.thrust*speed*std::abs(speed)/(h.top*h.top)*carried*free),0}; // The struts of a foiler take the rest.
    }
    const float skid=dot(boat.velocity.xy(),side);
    // Half of what a slide takes comes back along the keel, so a carved turn keeps its pace. In the air only the wind holds it.
    force+=V3{bearing*std::copysign(std::min(.55f*h.grip*skid*skid/std::max(4.f,std::abs(speed)),.5f*h.thrust),speed),0}*(input.handbrake ? 0.f : grip);
    force-=V3{bearing*((h.ride==Ride::Plane && !aloft ? .35f : .6f)*h.thrust*speed*std::abs(speed)/(h.top*h.top)*(1-grip)),0};
    // The handbrake lets the stern go.
    const float loose=input.handbrake ? .55f : 0.f;
    if (loose>0) {
        force+=V3{side*(h.grip*skid*grip*loose),0};
        force-=V3{bearing*(.10f*speed),0}*grip;
    }
    // What skates before a fan runs wide at speed while the helm is over. Slowly, or once it is let go, it catches itself.
    if (h.drive==Drive::Air && !input.handbrake)
        force-=V3{side*(1.6f*std::max(1-rudder,smooth(.75f*h.top,.35f*h.top,len(boat.velocity.xy())))*skid*grip),0};
    // Left alone it settles where it lies, so a boat stands on its berth.
    const float settle=1-smooth(0,.18f,boat.power*clamp(speed*4,-1,1));
    force-=V3{boat.velocity.xy()*(.9f*grip*settle*smooth(2,.3f,std::abs(speed))),0};

    // The helm asks for a yaw rate. Low down it comes from the wash over the rudder, at speed from the grip of the hull.
    const float most=boatTurn(h,speed,boat.power,input.handbrake);
    const float swing=most*(1+(h.drive==Drive::Air ? 2.2f : .5f)*loose-.16f*trim);
    // A bent bow drags her round to its side.
    float bent=0;
    for (const auto& d:damage.dents) bent+=d.depth/h.give()*d.center.y/h.halfBeam*(d.center.x>0 ? 1.f : .4f);
    const float want=boat.rudder*swing*(1-.5f*boat.flooded)+.16f*std::abs(most)*clamp(bent,-1.5f,1.5f)*smooth(2,12,speed);
    const float hold=lerp(.12f,1.f,grip); // A little body English in the air.
    const float yawRate=dot(boat.spin,m.b.z);
    const float answerYaw=(1.5f+2.4f*brisk)*(h.ride==Ride::Displace ? 1-.32f*smooth(2,6,std::abs(speed)) : 1.f);
    torque+=m.b.z*(clamp((want-yawRate)*answerYaw,-15,15)*hold);

    // Lean into the turn, and hold the bow where the pilot wants it. The water still moves both.
    float lean=radians(h.lean)*boat.rudder*smooth(.10f*h.top,.45f*h.top,std::abs(speed))*sat(upright*2);
    if (h.ride==Ride::Foil) lean*=lerp(.4f,1.f,carried);
    if (h.drive==Drive::Jet || h.drive==Drive::Air) lean*=lerp(.55f,1.f,smooth(0,.7f,std::abs(boat.power)));
    if (h.drive==Drive::Sail) {
        // The wind runs with the longest wave. It lays the boat over and holds the sail out on the lee side, tight against it
        // and wide before it, and through the wind the sail swings across. A foiler makes so much wind of its own that hers stays tight.
        const V2 wind=unit(sea.waves[0].k);
        const float across=dot(wind,side),along=dot(wind,bearing);
        const float gust=1+.22f*float(std::sin(std::fmod(sea.time*.70,double(Tau))))+.12f*float(std::sin(std::fmod(sea.time*1.90,double(Tau))));
        const float lee=std::abs(across)>.08f ? across : boat.boom,wide=h.ride==Ride::Foil ? lerp(.16f,.34f,sat(.5f+.5f*along)) : lerp(.20f,1.15f,sat(.5f+.5f*along));
        boat.boom=damp(boat.boom,std::copysign(wide,lee),2.6f,dt);
        lean+=radians(h.ride==Ride::Foil ? -3.f : 13.f)*across*gust*lerp(.35f,1.f,std::abs(boat.power))*(1-.5f*rudder)*sat(upright*2);
    }
    const V2 slope=under.slope*(boat.air>0 ? 0.f : 1.f);
    const float bank=std::atan2(-m.b.y.z,m.b.z.z),nose=std::asin(clamp(ahead.z,-1,1));
    const float level=-std::atan(dot(slope,side))*(rides ? .25f : 1.f);
    // On the plane and on foils the helm owns the roll. The slope under the hull still comes through it.
    const float quick=1.2f+1.5f*brisk,owned=(rides ? carried : .9f*smooth(.10f*h.top,.35f*h.top,std::abs(speed))*grip)*smooth(.1f,.45f,upright);
    const float firm=std::max(owned,boat.air>0 ? .2f*smooth(.1f,.45f,upright) : 0.f)*quick*quick;
    torque-=m.b.x*(dot(water.torque,m.b.x)*owned)+m.b.z*(dot(water.torque,m.b.z)*.8f*owned); // Most of the yaw too, or she hesitates and then snaps round.
    torque-=m.b.x*((level+lean-bank)*firm+dot(boat.spin,m.b.x)*1.5f*std::sqrt(firm));
    float rake=(rides ? .25f*std::atan(dot(slope,bearing))+radians(h.drive==Drive::Sail ? -1.f : 1.5f) : 0.f)+trim*radians(boat.air>0 ? 24.f : 5.f);
    if (boat.air>.05f) rake+=.55f*std::atan2(boat.velocity.z,std::max(8.f,std::abs(speed)));
    // The water already lifts the bow over its own wave. Engine squat fades as the stern climbs out.
    const float squat=h.squat(speed,boat.rise,sat(drive/h.launch));
    if (rides) rake+=squat*carried;
    torque-=m.b.y*(squat*1.3f*Gravity/std::max(.25f,h.draft)*grip*(1-carried));
    if (h.ride==Ride::Plane) torque-=m.b.y*(dot(boat.spin,m.b.y)*grip*boat.rise*1.4f);
    const float steady=boat.air>0 ? 9.f : rides ? 26.f*carried : 5.f*std::abs(trim)*grip;
    torque-=m.b.y*(((rake-nose)*steady+dot(boat.spin,m.b.y)*steady*.16f)*sat(brisk/3)*smooth(.05f,.4f,upright));

    // At the very top of its speed a racer flies on its own deck. With nitro or the bow held up it goes over backwards,
    // otherwise the crew trims it down again, or every big wave would throw it over.
    if (racer) {
        const float pace=std::max(0.f,speed)/h.top,angle=nose+std::atan2(-boat.velocity.z,std::max(20.f,speed));
        torque-=m.b.y*(lerp(-14*pace,46*pace*pace*pace,std::max(boat.boost,sat(trim)))*clamp(angle-radians(9.f),0,.5f));
        force+=Up*(26*pace*pace*clamp(angle-radians(3.f),0,.3f));
    }
    // A boat on its side or its roof rolls back up by itself after a moment.
    boat.capsized=upright<.25f;
    boat.over=boat.capsized ? boat.over+dt : 0.f;
    if (boat.over>.9f) torque-=m.b.x*((bank>0 ? -1.f : 1.f)*20+dot(boat.spin,m.b.x)*3);

    m.velocity+=force*dt;
    m.spin+=torque*dt;
    const float spinning=len(m.spin);
    if (spinning>9) m.spin*=9/spinning;
    m.b.origin+=m.velocity*dt;
    turnBody(m.b,m.spin*dt);
    boat.slam=std::max(water.slam,boat.slam-std::max(4.f,2.5f*boat.slam)*dt);
    boat.impact=std::max(0.f,boat.impact-std::max(6.f,3*boat.impact)*dt);
    collide(boat,m,h,city,moving,dt,harm);

    const V3 angles=frameAngles(m.b);
    boat.p=m.b.origin;
    boat.velocity=m.velocity;
    boat.spin=m.spin;
    boat.yaw=angles.x;
    boat.pitch=angles.y;
    boat.roll=angles.z;
}

} // namespace night

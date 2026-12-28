#include "NSMessages.h"

namespace night {
namespace {
using Flight=Airfield::Flight;
// The room protocol ends at Pilot. Only a local chase can supply an Escaper.
enum class Target : std::uint8_t { Miss, World, Street, Flight, Gate, Driver, Pilot, Escaper };

float roundDamage(skyport::Craft craft) {
    return skyport::drone(craft) ? .205f : skyport::helicopter(craft) ? .13f : skyport::flyable(craft) ? .105f : .085f;
}

void strikePlane(Gun& gun,Flight& plane,bool owner=true) {
    if (plane.damage>=1) return;
    const float damage=std::min(1.f,plane.damage+roundDamage(plane.craft));
    gun.confirm(plane.velocity,damage>=1);
    if (owner) plane.damage=damage;
}

// Guns use the same dents, glass, loss of drive, fire and repair as a collision.
constexpr float RoundLoss=.11f;
void strikeCar(Gun& gun,Damage& damage,const Spec& s,const Frame& body,V3 velocity,bool owner=true) {
    if (damage.stalled()) return;
    const float loss=damage.powerLoss+RoundLoss;
    if (!owner) return gun.confirm(velocity,loss>=.84f);
    const V2 inward=unit((gun.end-gun.muzzle).xy(),dir(0));
    const V2 arm=(gun.end-body.origin).xy();
    const float end=dot(body.x.xy(),arm)>0 ? 1.f : -1.f;
    damage.strike(s,body,velocity,arm,inward,7.f,5.5f,1.f,.16f,1);
    if (loss>=.84f) damage.ignite(end);
    else {
        damage.powerLoss=std::max(loss,damage.powerLoss);
        damage.heat=std::max(damage.heat,.57f*loss);
        damage.heatEnd=end;
        ++damage.revision;
    }
    gun.confirm(velocity,damage.stalled());
}

V3 muzzleOf(const Flight& plane,bool left) {
    return plane.frame().point(fittings(plane.craft).gun(left ? -1.f : 1.f));
}

// The zero is measured from the midpoint between the bores, even in a roll.
V3 aimPoint(const Flight& plane,int metres) {
    const Frame body=plane.frame();
    return body.point(fittings(plane.craft).gun(0))+body.x*float(metres);
}

// Intersect the body in its own axes. Only the distance down the ray can change.
struct Aim {
    V3 from,ray;
    float reach;
    Target target=Target::Miss;
    int id=0;
    void box(Target kind,int which,const Frame& body,V3 center,V3 half) {
        const V3 delta=body.point(center)-from;
        const float at=clamp(dot(delta,ray),0,reach);
        if (len2(delta-ray*at)>len2(half)) return;
        float enter=0,leave=reach;
        const auto axis=[&](V3 n,float extent) {
            const float d=dot(delta,n),v=dot(ray,n);
            if (std::abs(v)<1.e-6f) {
                if (std::abs(d)>extent) leave=-1;
            } else {
                const float a=(d-extent)/v,b=(d+extent)/v;
                enter=std::max(enter,std::min(a,b));
                leave=std::min(leave,std::max(a,b));
            }
        };
        axis(body.x,half.x);
        axis(body.y,half.y);
        axis(body.z,half.z);
        if (enter<=leave && enter>.01f) {
            reach=enter;
            target=kind;
            id=which;
        }
    }
    void aircraft(Target kind,int which,const Flight& plane) {
        const Frame body=plane.frame();
        if (!skyport::flyable(plane.craft)) {
            for (const auto& part:solidParts(plane.craft)) for (float side:{-1.f,1.f}) {
                if (!part.base.y && side<0) continue;
                box(kind,which,body,{part.base.x,side*part.base.y,part.base.z+.5f*part.height},
                    {.5f*part.size,.5f*part.height});
            }
            return;
        }
        const auto& size=skyport::airframe(plane.craft);
        const bool rotor=skyport::rotorcraft(plane.craft);
        const bool drone=skyport::drone(plane.craft);
        // Size the transport's cabin independently of its wings and fin.
        const float cabin=.75f+.16f*size.height;
        const float width=rotor ? size.halfSpan*(drone ? .77f : .19f) : std::min(.21f*size.halfSpan,cabin);
        const float height=rotor ? .4f*size.height : std::min(.4f*size.height,cabin);
        // A distant chase drone or the edge of a stunt wing can be thinner
        // than a pixel. Give the narrow axes a small margin on AI runners only.
        const float range=kind==Target::Escaper ? len(plane.p-from) : 0.f;
        const float pad=rotor ? (drone ? clamp(.007f*range-height,0,.86f) : 0.f) :
                              clamp(.009f*range-std::max(width,height),0,.9f);
        const V3 center=size.bodyCenter();
        box(kind,which,body,center,{.5f*(size.nose+size.tail),width+pad,height+pad});
        if (!rotor) {
            const float edge=std::min(1.f,.11f*size.height);
            const float wing=clamp(.004f*range,edge,edge+.5f);
            box(kind,which,body,{0,0,center.z},{size.nose*.29f,size.halfSpan,wing});
        }
    }
};

void apply(Game& game,Target kind,int id,std::uint8_t cuts,Gun& gun,float age) {
    const bool remote=&gun!=&game.gun;
    const auto near=[&](V3 p,V3 velocity,float reach) {
        const float tolerance=reach+std::min(30.f,.08f*len(velocity));
        return len2(gun.end-(p-velocity*age))<tolerance*tolerance;
    };
    auto& field=game.airfield;
    if (kind==Target::Escaper) {
        strikePlane(gun,game.race.rivals[0].pilot.plane);
    } else if (kind==Target::Flight || kind==Target::Gate) {
        auto& group=kind==Target::Flight ? field.flights : field.parked;
        if (id<0 || id>=int(group.size())) return;
        auto& plane=group[id];
        const auto& size=skyport::airframe(plane.craft);
        if (!near(plane.p,plane.velocity,std::max({size.nose,size.tail,size.halfSpan})+5)) return;
        strikePlane(gun,plane,!game.room.guest());
    } else if (kind==Target::Street) {
        for (auto& car:game.traffic.cars) if (car.id==id && near(car.p,car.velocity,car.halfLength()+2)) {
            strikeCar(gun,car.damage,car.chassis(),trafficFrame(*game.city,car),car.velocity,
                      !game.room.together() || game.room.self==car.link.driver);
            return;
        }
    } else if (kind==Target::Pilot || kind==Target::Driver) {
        if (!game.room.member(id)) return;
        if (id!=game.room.self) {
            auto& other=game.race.rivals[game.room.slot(id)];
            if (kind==Target::Pilot) strikePlane(gun,other.pilot.plane,false);
            else strikeCar(gun,other.car.damage,spec(other.car.model),other.car.body(),other.car.velocity,false);
            return;
        }
        if (!remote || game.paused() || game.race.active || game.room.cuts!=cuts) return;
        if (kind==Target::Pilot && game.pilot.active && game.pilot.impact<=0 && game.pilot.protection<=0) {
            auto& plane=game.pilot.plane;
            const auto& size=skyport::airframe(plane.craft);
            if (near(plane.p,plane.velocity,std::max({size.nose,size.tail,size.halfSpan})+2)) strikePlane(gun,plane);
        } else if (kind==Target::Driver && game.mode()==Mode::Road && !game.player.overboard) {
            auto& car=game.player;
            const auto& s=spec(car.model);
            if (near(car.p,car.velocity,s.length*.5f+2)) strikeCar(gun,car.damage,s,car.body(),car.velocity);
        }
    }
}
} // namespace

std::optional<V2> Game::gunSight(V2 viewport) const {
    if (!pilot.active || filtered.lookBack || pilot.impact>0 || pilot.plane.damage>=1 || viewport.x<=0 || viewport.y<=0)
        return std::nullopt;
    const Lens lens=camera();
    const Frame eye=pose(lens.p,lens.yaw,lens.pitch,lens.roll);
    const V3 to=aimPoint(visiblePlane(),convergence)-eye.origin;
    const float depth=dot(to,eye.x);
    if (depth<=.01f) return std::nullopt;
    // Match the host's horizontal field of view, including the narrow-window limit.
    const float scale=.5f*viewport.x/(std::tan(.5f*radians(lens.fov))*std::max(1.25f,viewport.x/viewport.y));
    const V2 offset=V2{dot(to,eye.y),-dot(to,eye.z)}*(scale/depth);
    if (std::abs(offset.x)>=.5f*viewport.x || std::abs(offset.y)>=.5f*viewport.y) return std::nullopt;
    return offset;
}

void Game::fireGun() {
    pilot.protection=0;
    const auto& aircraft=pilot.plane;
    gun.left=(gun.serial&1)!=0;
    const V3 muzzle=muzzleOf(aircraft,gun.left);
    const V3 path=aimPoint(aircraft,convergence)-muzzle;
    Aim aim{muzzle,unit(path),std::max(Gun::Range,len(path))};
    const bool event=race.active && race.craft;
    if (event && race.mode==Race::Mode::Chase && !race.finished() && race.elapsed>=0) {
        const auto& runner=race.rivals[0];
        if (runner.here && runner.pilot.active) aim.aircraft(Target::Escaper,0,runner.pilot.plane);
    }
    for (const auto& car:traffic.cars) if (len2(car.p-muzzle)<Traffic::Horizon*Traffic::Horizon) {
        const float h=.5f*car.height();
        aim.box(Target::Street,car.id,trafficFrame(*city,car),{0,0,h},{car.halfLength(),car.halfWidth(),h});
    }
    for (std::size_t i=0;i<airfield.flights.size();++i) aim.aircraft(Target::Flight,int(i),airfield.flights[i]);
    for (std::size_t i=0;i<airfield.parked.size();++i) aim.aircraft(Target::Gate,int(i),airfield.parked[i]);
    if (!event && room.together()) for (int seat=0;seat<Room::Seats;++seat) if (room.member(seat) && seat!=room.self) {
        const auto& r=race.rivals[room.slot(seat)];
        if (!r.person() || r.racing() || apart(seat)) continue;
        if (r.out()==Mode::Plane && !r.craft.menu && r.pilot.impact<=0 && r.pilot.protection<=0)
            aim.aircraft(Target::Pilot,seat,r.pilot.plane);
        else if (r.out()==Mode::Road && !r.feed.away && !r.feed.menu && !r.car.overboard) {
            const auto& s=spec(r.car.model);
            aim.box(Target::Driver,seat,r.car.body(),{0,0,.5f*s.height},{.5f*s.length,.5f*s.width,.5f*s.height});
        }
    }
    gun.cooldown=Gun::Interval;
    gun.flash=Gun::Flash;
    ++gun.serial;
    gun.muzzle=muzzle;
    gun.end=muzzle+aim.ray*aim.reach;
    // The first wall, hill or deck on this barrel's line stops the shot.
    const float reach=sightRange(*city,muzzle,gun.end);
    if (reach<len(gun.end-muzzle)) {
        aim.target=Target::World;
        gun.end=muzzle+aim.ray*reach;
    }
    gun.struck=false;
    gun.impact=aim.target!=Target::Miss;
    const auto cuts=std::uint8_t(aim.target==Target::Driver || aim.target==Target::Pilot ? race.rivals[room.slot(aim.id)].feed.cuts : 0);
    if (aim.target>Target::World && (!event || !room.together() || aim.target==Target::Escaper))
        apply(*this,aim.target,aim.id,cuts,gun,0);
    if (!event && room.together()) {
        Writer out(Kind::Shot);
        out.put(room.time);
        out.put(gun.muzzle);
        out.put(gun.end);
        out.put(aim.target);
        out.put(std::int32_t(aim.id));
        out.put(cuts);
        post(room,Room::Everyone,true,std::move(out));
    }
}

void hearShot(Game& game,int seat,Reader& in) {
    auto& room=game.room;
    auto& r=game.race.rivals[room.slot(seat)];
    auto& gun=r.gun;
    const double stamp=in.get<double>();
    const V3 muzzle{in.get<float>(),in.get<float>(),in.get<float>()};
    const V3 end{in.get<float>(),in.get<float>(),in.get<float>()};
    const auto kind=Target(in.below(int(Target::Pilot)+1));
    const int id=in.get<std::int32_t>();
    const auto cuts=in.get<std::uint8_t>();
    const float age=float(room.time-stamp);
    if (!in.done() || (game.race.active && game.race.craft) || age<-.2f || age>.65f || stamp-gun.stamp<Gun::Interval*.8f || !r.person() ||
        r.out()!=Mode::Plane || r.craft.menu || r.pilot.plane.damage>=1 || game.apart(seat) ||
        len2(end-muzzle)>(Gun::Range+1)*(Gun::Range+1)) return;
    const auto& p=r.pilot.plane;
    // Packet loss can skip a barrel. Check against both mounts, even on wide airliners.
    const V3 at=muzzle+p.velocity*age;
    const float tolerance=9+.15f*len(p.velocity);
    const float left=len2(at-muzzleOf(p,true)),right=len2(at-muzzleOf(p,false));
    if (std::min(left,right)>tolerance*tolerance) return;
    gun.left=left<right;
    gun.stamp=stamp;
    gun.muzzle=muzzle;
    gun.end=end;
    gun.flash=Gun::Flash;
    ++gun.serial;
    gun.impact=kind!=Target::Miss;
    gun.struck=false;
    if (kind>Target::World) {
        const float reach=sightRange(*game.city,muzzle,end);
        if (reach<len(end-muzzle)) gun.end=muzzle+unit(end-muzzle)*reach;
        else apply(game,kind,id,cuts,gun,std::max(age,0.f));
    }
}
} // namespace night

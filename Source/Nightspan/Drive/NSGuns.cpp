#include "NSMessages.h"

namespace night {
namespace {
using Flight=Airfield::Flight;
enum class Target : std::uint8_t { Miss, World, Street, Flight, Gate, Driver, Pilot };

float roundDamage(skyport::Craft craft) {
    return skyport::drone(craft) ? .205f : skyport::helicopter(craft) ? .13f : skyport::flyable(craft) ? .105f : .085f;
}

void strikePlane(Flight& plane) {
    if (plane.damage>=1) return;
    plane.damage=std::min(1.f,plane.damage+roundDamage(plane.craft));
}

// Guns use the same dents, glass, loss of drive, fire and repair as a collision.
constexpr float RoundLoss=.11f;
void strikeCar(const Gun& gun,Damage& damage,const Spec& s,const Frame& body,V3 velocity) {
    if (damage.stalled()) return;
    const V2 inward=unit((gun.end-gun.muzzle).xy(),dir(0));
    const V2 arm=(gun.end-body.origin).xy();
    const float end=dot(body.x.xy(),arm)>0 ? 1.f : -1.f;
    const float loss=damage.powerLoss+RoundLoss;
    damage.strike(s,body,velocity,arm,inward,7.f,5.5f,1.f,.16f,1);
    if (loss>=.84f) damage.ignite(end);
    else {
        damage.powerLoss=std::max(loss,damage.powerLoss);
        damage.heat=std::max(damage.heat,.57f*loss);
        damage.heatEnd=end;
        ++damage.revision;
    }
}

V3 muzzleOf(const Flight& plane,bool left) {
    return plane.frame().point(fittings(plane.craft).gun(left ? -1.f : 1.f));
}

// Intersect the body in its own axes, including when it banks or rolls.
// A near miss can snap to the closest point on a visible body, within a
// small cone around the sight. An actual intersection always wins.
struct Aim {
    V3 from,ray,muzzle;
    Target target=Target::Miss;
    int id=0;
    float score=1e9f;
    V3 point{};
    void box(Target kind,int which,const Frame& body,V3 center,V3 half) {
        const V3 delta=body.point(center)-from;
        const float at=dot(delta,ray);
        if (at<1 || at>Gun::Range+50 || len2(delta-ray*at)>2*len2(half)+260) return;
        float enter=0,leave=Gun::Range;
        V3 closest=body.point(center);
        const auto axis=[&](V3 n,float extent) {
            const float d=dot(delta,n),v=dot(ray,n);
            closest+=n*clamp(at*v-d,-extent,extent);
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
        const bool direct=enter<=leave;
        const V3 hit=direct ? from+ray*enter : closest;
        if (dot(hit-muzzle,ray)<.05f || len2(hit-muzzle)>Gun::Range*Gun::Range) return;
        const float margin=std::min(10.f,.22f+.027f*at);
        const float miss=len(hit-(from+ray*dot(hit-from,ray)));
        if (!direct && miss>margin) return;
        const float rank=direct ? enter : Gun::Range+at*.25f+miss/margin*Gun::Range;
        if (rank<score) {
            score=rank;
            point=hit;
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
        const float width=skyport::drone(plane.craft) ? .77f : rotor ? .19f : .21f;
        box(kind,which,body,{.5f*(size.nose-size.tail),0,.44f*size.height},
            {.5f*(size.nose+size.tail),width*size.halfSpan,.4f*size.height});
        if (!rotor) box(kind,which,body,{0,0,.44f*size.height},{size.nose*.29f,size.halfSpan,.11f*size.height});
    }
};

void apply(Game& game,Target kind,int id,std::uint8_t cuts,Gun& gun,float age) {
    const bool remote=&gun!=&game.gun;
    const auto near=[&](V3 p,V3 velocity,float reach) {
        const float tolerance=reach+std::min(30.f,.08f*len(velocity));
        return len2(gun.end-(p-velocity*age))<tolerance*tolerance;
    };
    auto& field=game.airfield;
    if (kind==Target::Flight || kind==Target::Gate) {
        auto& group=kind==Target::Flight ? field.flights : field.parked;
        if (id<0 || id>=int(group.size())) return;
        auto& plane=group[id];
        const auto& size=skyport::airframe(plane.craft);
        if (!near(plane.p,plane.velocity,std::max({size.nose,size.tail,size.halfSpan})+5)) return;
        gun.disabled=plane.damage+roundDamage(plane.craft)>=1;
        if (!game.room.guest()) strikePlane(plane);
    } else if (kind==Target::Street) {
        for (auto& car:game.traffic.cars) if (car.id==id && near(car.p,car.velocity,car.halfLength()+2)) {
            gun.disabled=car.damage.powerLoss+RoundLoss>=.84f;
            if (!game.room.together() || game.room.self==car.link.driver)
                strikeCar(gun,car.damage,car.chassis(),trafficFrame(*game.city,car),car.velocity);
            return;
        }
    } else if (kind==Target::Pilot || kind==Target::Driver) {
        if (!game.room.member(id)) return;
        if (id!=game.room.self) {
            const auto& other=game.race.rivals[game.room.slot(id)];
            const auto& plane=other.pilot.plane;
            gun.disabled=kind==Target::Pilot ? plane.damage+roundDamage(plane.craft)>=1 : other.car.damage.powerLoss+RoundLoss>=.84f;
            return;
        }
        if (!remote || game.paused() || game.race.active || game.room.cuts!=cuts) return;
        if (kind==Target::Pilot && game.pilot.active && game.pilot.impact<=0 && game.pilot.protection<=0) {
            auto& plane=game.pilot.plane;
            const auto& size=skyport::airframe(plane.craft);
            if (near(plane.p,plane.velocity,std::max({size.nose,size.tail,size.halfSpan})+2)) strikePlane(plane);
        } else if (kind==Target::Driver && game.mode()==Mode::Road && !game.player.overboard) {
            auto& car=game.player;
            const auto& s=spec(car.model);
            if (near(car.p,car.velocity,s.length*.5f+2)) strikeCar(gun,car.damage,s,car.body(),car.velocity);
        }
    }
}
} // namespace

float Game::sightY() const {
    return lastView==View::Chase ? .445f : .5f;
}

void Game::fireGun() {
    pilot.protection=0;
    const Lens& lens=rig.lens;
    const Frame eye=pose(lens.p+lens.shift,lens.yaw,lens.pitch,lens.roll);
    const V3 ray=unit(eye.x+eye.z*((1-2*sightY())*std::tan(.5f*radians(lens.fov))));
    const auto& aircraft=pilot.plane;
    const V3 muzzle=muzzleOf(aircraft,(gun.serial&1)!=0);
    Aim aim{eye.origin,ray,muzzle};
    for (const auto& car:traffic.cars) if (len2(car.p-eye.origin)<Traffic::Horizon*Traffic::Horizon) {
        const float h=.5f*car.height();
        aim.box(Target::Street,car.id,trafficFrame(*city,car),{0,0,h},{car.halfLength(),car.halfWidth(),h});
    }
    for (std::size_t i=0;i<airfield.flights.size();++i) aim.aircraft(Target::Flight,int(i),airfield.flights[i]);
    for (std::size_t i=0;i<airfield.parked.size();++i) aim.aircraft(Target::Gate,int(i),airfield.parked[i]);
    if (room.together()) for (int seat=0;seat<Room::Seats;++seat) if (room.member(seat) && seat!=room.self) {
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
    if (aim.target==Target::Miss) {
        // Converge both barrels on the surface under the sight. Start level
        // with the muzzle so the chase camera cannot aim behind the aircraft.
        const V3 start=eye.origin+ray*std::max(0.f,dot(muzzle-eye.origin,ray));
        const float distance=sightRange(*city,start,start+ray*Gun::Range);
        aim.point=start+ray*distance;
        if (distance<Gun::Range-.01f && len2(aim.point-muzzle)<=Gun::Range*Gun::Range) aim.target=Target::World;
    }
    // A wing can still be behind cover even when the camera has a clear view.
    V3 path=aim.point-muzzle;
    if (aim.target==Target::Miss) path=unit(path,ray)*Gun::Range;
    const float reach=sightRange(*city,muzzle,muzzle+path);
    if (reach+.65f<len(path)) aim.target=Target::World;
    gun.end=aim.target==Target::World ? muzzle+unit(path)*reach : muzzle+path;
    gun.struck=aim.target>Target::World;
    gun.impact=aim.target!=Target::Miss;
    const auto cuts=std::uint8_t(aim.target==Target::Driver || aim.target==Target::Pilot ? race.rivals[room.slot(aim.id)].feed.cuts : 0);
    if (gun.struck) {
        gun.hit=.16f;
        gun.disabled=false;
        apply(*this,aim.target,aim.id,cuts,gun,0);
    }
    if (room.together()) {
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
    if (!in.done() || age<-.2f || age>.65f || stamp-gun.stamp<Gun::Interval*.8f || !r.person() ||
        r.out()!=Mode::Plane || r.craft.menu || r.pilot.plane.damage>=1 || game.apart(seat) ||
        len2(end-muzzle)>(Gun::Range+1)*(Gun::Range+1)) return;
    const auto& p=r.pilot.plane;
    // Packet loss can skip a barrel. Check against both mounts, even on wide airliners.
    const V3 at=muzzle+p.velocity*age;
    const float tolerance=9+.15f*len(p.velocity);
    if (std::min(len2(at-muzzleOf(p,false)),len2(at-muzzleOf(p,true)))>tolerance*tolerance) return;
    gun.stamp=stamp;
    gun.muzzle=muzzle;
    gun.end=end;
    gun.flash=Gun::Flash;
    ++gun.serial;
    gun.impact=kind!=Target::Miss;
    gun.struck=kind>Target::World;
    if (gun.struck && sightRange(*game.city,muzzle,end)+.65f>=len(end-muzzle)) apply(game,kind,id,cuts,gun,std::max(age,0.f));
}
} // namespace night

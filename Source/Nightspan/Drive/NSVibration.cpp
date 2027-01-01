#include "NSGame.h"

namespace night {
// Once per step, so nothing short is lost between two pictures.
void Game::Vibration::feel(const Vehicle& v,const Vehicle& before) {
    const Spec& s=spec(v.model);
    const int stride=s.bike ? 2 : 1;
    const auto aloft=[&](const Vehicle& car) {return car.freeMotion() || !(car.wheels[0].contact || car.wheels[2].contact || (!s.bike && (car.wheels[1].contact || car.wheels[3].contact)));};
    const bool flying=aloft(v);
    const float speed=len(v.velocity.xy()), fall=!flying && aloft(before) ? -before.velocity.z-before.heaveRate : 0.f;
    std::array<float,2> rough{}, scrub{};
    for (float& side:thump) side=std::max(approach(side,0,4*FixedDt),fall>1.5f ? lerp(.3f,1.f,smooth(1.5f,9.f,fall)) : 0.f);
    for (int i=0;i<4 && !flying;i+=stride) {
        const Wheel& wheel=v.wheels[i];
        if (!wheel.contact) continue;
        const float bump=(wheel.travel-before.wheels[i].travel)/FixedDt;
        const float knock=speed>2 && before.wheels[i].contact && bump>1.2f ? lerp(.2f,.5f,smooth(1.2f,5.f,bump)) : 0.f;
        // Every turn of the wheel rattles a little differently.
        const float rattle=wheel.rough ? .28f*smooth(1.f,25.f,speed)*(.7f+.3f*std::sin(3*wheel.spin)) : 0.f;
        // A loaded tire warns its own hand before a slide reaches both hands.
        if (!s.bike && !wheel.rough && wheel.load>0.f && !v.damage.failed(i)) {
            const float slip=std::hypot(wheel.slip/s.slipRatio,wheel.slide/(i<2 ? s.frontSlip : s.rearSlip));
            const float weight=smooth(.04f,.30f,wheel.load/(s.mass*Gravity));
            scrub[i%2]=std::max(scrub[i%2],.22f*weight*smooth(4.f,12.f,speed)*smooth(.52f,.96f,slip));
        }
        for (int side=0;side<2;++side) if (s.bike || side==i%2) {
            thump[side]=std::max(thump[side],knock);
            rough[side]=std::max(rough[side],rattle);
        }
    }
    push=damp(push,v.burn,3,FixedDt);
    const float nitro=std::max(.16f*v.burn,.65f*(v.burn-push));
    const float grip=flying ? 0.f : .14f*smooth(.04f,.16f,v.skid)+.28f*sat((v.skid-.16f)/.84f);
    const float rub=.5f*smooth(1.f,19.f,v.scrapeSpeed);
    const float length=lerp(.04f,.26f,smooth(1.f,14.f,v.crashSpeed));
    const float crash=lerp(.3f,1.f,smooth(.45f,13.f,v.crashSpeed))*smooth(length+.12f,length,v.crashAge);
    // From which side it came, left to right. Head on, both hands feel nearly the same.
    const float lean=clamp(v.contactPoint.y/(.5f*s.width),-1.f,1.f)*lerp(.25f,1.f,std::abs(v.contactNormal.y));
    for (int side=0;side<2;++side) {
        const float away=std::max(0.f,side ? -lean : lean);
        const float blow=std::max({thump[side],crash*(1-.65f*away),v.blast}), touch=rub*(1-.8f*away);
        const float low=std::max({touch,rough[side],nitro}), high=std::max({.7f*touch,grip,scrub[side]});
        // A blow comes on top of all the rest, but never beyond what there is.
        const V2 all{blow>0 ? blow+(1-blow)*std::max(low,high) : low,std::max(.5f*blow,high)};
        const float share=.01f*float(strength);
        now[side]={sat(all.x*share),sat(all.y*share)};
    }
}

// Waves that slap the hull, quays, the ground under the keel, a slide and the nitro.
void Game::Vibration::feel(const Boat& boat) {
    const V2 along=dir(boat.yaw), way=boat.velocity.xy();
    const float slap=.9f*std::pow(sat(boat.slam/12),1.2f);
    const float crash=boat.impact>.45f ? lerp(.3f,1.f,smooth(.45f,13.f,boat.impact)) : 0.f;
    const float scrape=boat.aground ? .5f*smooth(.5f,12.f,len(way)) : 0.f;
    const float slide=.35f*smooth(2.f,9.f,std::abs(dot(way,right(along))))*boat.wet;
    const float low=std::max({slap,crash,scrape,.16f*boat.boost}), high=std::max({.5f*slap,.6f*crash,.7f*scrape,slide});
    now.fill({sat(low*.01f*float(strength)),sat(high*.01f*float(strength))});
}

// The wheels, the air over a loaded wing, the burner and whatever the plane meets.
void Game::Vibration::feel(const Airfield::Pilot& flown,const Gun& weapon) {
    const auto& plane=flown.plane;
    const auto& type=skyport::airframe(plane.craft);
    const float roll=flown.grounded ? .16f*smooth(4,60,plane.speed) : 0.f;
    const float strain=flown.grounded ? 0.f : smooth(.6f,1.f,flown.load/type.pull);
    const float touch=lerp(.25f,.9f,flown.wake.force)*smooth(.28f,.05f,flown.wake.touch);
    const float boom=smooth(.45f,.05f,flown.wake.boom);
    const float crash=flown.impact>0 ? lerp(.35f,1.f,flown.wake.force)*smooth(.6f,1.f,flown.impact) : 0.f;
    const float burner=type.engine==skyport::Engine::Jet ? .10f*smooth(.92f,1.f,plane.power) : 0.f;
    const float rotor=skyport::rotorcraft(plane.craft) ? smooth(.6f,1.f,plane.power)*.074f : 0.f;
    // A short crack in the firing hand, then the deeper kick through the airframe.
    const float crack=smooth(.041f,.012f,Gun::Flash-weapon.flash);
    const float weight=skyport::drone(plane.craft) ? .25f : skyport::helicopter(plane.craft) ? .35f : .42f;
    const float stop=weapon.disabled ? smooth(.22f,.055f,weapon.hitAge()) : 0.f;
    const float low=std::max({roll,touch,.8f*boom,crash,burner,flown.stall ? .35f : 0.f,rotor,.58f*stop});
    const float high=std::max({.34f*strain,.5f*touch,.7f*crash,.5f*roll,flown.stall ? .3f : 0.f,.34f*stop});
    const float share=.01f*float(strength);
    for (int side=0;side<2;++side) {
        const float force=fittings(plane.craft).muzzle.y==0 ? .86f : weapon.left==(side==0) ? 1.f : .62f;
        now[side]={sat(std::max(low,weight*weapon.recoil()*force)*share),sat(std::max(high,.58f*crack*force)*share)};
    }
}
} // namespace night

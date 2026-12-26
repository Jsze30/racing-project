#include "NSGame.h"

namespace night {
// Once per step, so nothing short is lost between two pictures.
void Game::Vibration::feel(const Vehicle& v,const Vehicle& before) {
    const Spec& s=spec(v.model);
    const int stride=s.bike ? 2 : 1;
    const auto aloft=[&](const Vehicle& car) {return car.freeMotion() || !(car.wheels[0].contact || car.wheels[2].contact || (!s.bike && (car.wheels[1].contact || car.wheels[3].contact)));};
    const bool flying=aloft(v);
    const float speed=len(v.velocity.xy()), fall=!flying && aloft(before) ? -before.velocity.z-before.heaveRate : 0.f;
    std::array<float,2> rough{};
    for (float& side:thump) side=std::max(approach(side,0,4*FixedDt),fall>1.5f ? lerp(.3f,1.f,smooth(1.5f,9.f,fall)) : 0.f);
    for (int i=0;i<4 && !flying;i+=stride) {
        const Wheel& wheel=v.wheels[i];
        if (!wheel.contact) continue;
        const float bump=(wheel.travel-before.wheels[i].travel)/FixedDt;
        const float knock=speed>2 && before.wheels[i].contact && bump>1.2f ? lerp(.2f,.5f,smooth(1.2f,5.f,bump)) : 0.f;
        // Every turn of the wheel rattles a little differently.
        const float rattle=wheel.rough ? .28f*smooth(1.f,25.f,speed)*(.7f+.3f*std::sin(3*wheel.spin)) : 0.f;
        for (int side=0;side<2;++side) if (s.bike || side==i%2) {
            thump[side]=std::max(thump[side],knock);
            rough[side]=std::max(rough[side],rattle);
        }
    }
    push=damp(push,v.burn,3,FixedDt);
    const float nitro=std::max(.16f*v.burn,.65f*(v.burn-push));
    // The tires slide from about a third of this on. Less is the road they still hold.
    const float grip=!flying && v.skid>.12f ? lerp(.14f,.42f,(v.skid-.12f)/.88f) : 0.f;
    const float rub=.5f*smooth(1.f,19.f,v.scrapeSpeed);
    const float length=lerp(.04f,.26f,smooth(1.f,14.f,v.crashSpeed));
    const float crash=lerp(.3f,1.f,smooth(.45f,13.f,v.crashSpeed))*smooth(length+.12f,length,v.crashAge);
    // From which side it came, left to right. Head on, both hands feel nearly the same.
    const float lean=clamp(v.contactPoint.y/(.5f*s.width),-1.f,1.f)*lerp(.25f,1.f,std::abs(v.contactNormal.y));
    for (int side=0;side<2;++side) {
        const float away=std::max(0.f,side ? -lean : lean);
        const float blow=std::max(thump[side],crash*(1-.65f*away)), touch=rub*(1-.8f*away);
        const float low=std::max({touch,rough[side],nitro}), high=std::max(.7f*touch,grip);
        // A blow comes on top of all the rest, but never beyond what there is.
        const V2 all{blow>0 ? blow+(1-blow)*std::max(low,high) : low,std::max(.5f*blow,high)};
        const float share=.01f*float(strength);
        now[side]={sat(all.x*share),sat(all.y*share)};
    }
}
} // namespace night

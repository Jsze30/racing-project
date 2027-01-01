#include "NSGame.h"
#include "NSPark.h"

// Nitro: how it is earned and how it burns. The same rules for everybody, people and computers.
namespace night {
namespace {

constexpr float Push=10.f;                     // Along the chassis, m/s². It pulls at full strength up to the top
constexpr float Reach=1.20f;                   // speed and is gone at this many times that.
constexpr float Quick=15.f;                    // Slower than this nothing is worth a reward, m/s.
constexpr float DriftPay=.36f, WakePay=.30f;   // Bottles a second.
constexpr float AirPay=.20f, RingPay=.15f, FreePay=.022f;
constexpr float WakeShare=.25f;                // The slipstream pays in portions this large.
constexpr float MissRoom=1.f;                  // Metres between the bodies that still count as a near miss.
constexpr float StartRoom=.13f;                // Seconds around GO that count as a perfect start.

void pay(Game& game,Vehicle& car,Moment::Kind kind,float amount,float side=0) {
    car.nitro=std::min(1.f,car.nitro+amount);
    if (&car==&game.player) game.moment(kind,amount,side);
}

// A hunter already starts in position to draft.
bool canDraft(const Game& game) {
    return !game.race.active || !game.race.tag();
}

// The bottle fills on clear ground. Ease it back in as the last street car leaves.
float freeRefill(const Game& game,const Vehicle& car) {
    const Traffic& traffic=game.traffic;
    if (traffic.density==Traffic::Density::Off || traffic.cars.empty()) return FreePay;
    if (stuntParkAt(car.p) || (car.road>=0 && game.city->roads[car.road].kind==Street::Track)) return FreePay;

    constexpr float nearRange=120.f,clearRange=180.f;
    float clear=1.f;
    for (const TrafficCar& other:traffic.cars) {
        const V3 gap=other.p-car.p;
        const float range2=len2(gap.xy());
        if (range2>=clearRange*clearRange || other.stranded() || other.damage.exploded()) continue;
        // Traffic up the same hill counts, but a street on another deck does not.
        const float height=car.road>=0 && other.road==car.road ? 0.f : std::abs(gap.z);
        const float distanceFade=smooth(nearRange*nearRange,clearRange*clearRange,range2);
        clear=std::min(clear,std::max(distanceFade,smooth(3.f,5.f,height)));
        if (clear==0) break;
    }
    // The Skyport's perimeter streets run beside the open runways and apron.
    if (clear<1 && car.p.y>CityEdge && zoneAt(car.p.xy())==Zone::Skyport) {
        const Hit road=game.city->sample(car.p,car.road);
        clear=std::max(clear,smooth(12.f,28.f,road.distance-road.halfWidth));
    }
    return FreePay*clear;
}

// How calm the air is behind the others, from 0 to 1.
float wake(const Game& game,const Vehicle& car) {
    if (len2(car.velocity.xy())<Quick*Quick) return 0;
    const V2 along=unit(car.velocity.xy());
    const float half=.5f*spec(car.model).length;
    float calm=0;
    const auto follow=[&](V3 p,V3 velocity,float halfLength) {
        const V3 gap=p-car.p;
        const float clear=dot(gap.xy(),along)-halfLength-half;
        if (clear<-1.f || clear>80.f || std::abs(gap.z)>3.f || dot(velocity.xy(),along)<Quick) return;
        calm=std::max(calm,smooth(1.7f+.02f*clear,.5f,std::abs(cross(along,gap.xy())))*std::exp(-std::max(0.f,clear)/30.f));
    };
    const auto driver=[&](const Vehicle& lead) {if (&lead!=&car) follow(lead.p,lead.velocity,.5f*spec(lead.model).length);};
    driver(game.player);
    for (std::size_t i=0;i<game.race.opponents();++i) if (game.race.rivals[i].here) driver(game.race.rivals[i].car);
    for (const TrafficCar& lead:game.traffic.cars) follow(lead.p,lead.velocity,lead.halfLength());
    return calm;
}

// Everyone this car has just got past without much room. Seen along the way the two move against each
// other, so overtaking, oncoming and crossing cars all count, once the whole car is behind.
void nearMisses(Game& game,Vehicle& car,const Vehicle& before) {
    const V2 path=unit(car.velocity.xy());
    const Spec& s=spec(car.model);
    const auto reach=[](V2 way,float yaw,float halfLength,float halfWidth) {
        const V2 nose=dir(yaw);
        return V2{halfLength*std::abs(dot(nose,way))+halfWidth*std::abs(cross(nose,way)),
                  halfLength*std::abs(cross(nose,way))+halfWidth*std::abs(dot(nose,way))};
    };
    const auto pass=[&](V3 was,V3 p,V3 velocity,float yaw,float halfLength,float halfWidth,float slowest) {
        const V3 gap=p-car.p;
        if (len2(gap.xy())>12.f*12.f || std::abs(gap.z)>2.5f) return;
        const V2 closing=(car.velocity-velocity).xy();
        const float pace=len(closing);
        if (pace<slowest || dot(closing,path)<.5f*pace) return;
        const V2 way=closing/pace;
        const V2 size=reach(way,yaw,halfLength,halfWidth)+reach(way,car.yaw,.5f*s.length,.5f*s.width);
        if (dot(gap.xy(),way)>=-size.x || dot((was-before.p).xy(),way)<-size.x) return;
        const float side=cross(way,gap.xy()),room=std::max(0.f,std::abs(side)-size.y);
        if (room<MissRoom) pay(game,car,Moment::NearMiss,lerp(.20f,.10f,room/MissRoom)*lerp(1.f,1.5f,smooth(20.f,60.f,pace)),
                               std::copysign(1.f,side));
    };
    const auto driver=[&](const Vehicle& other,const Vehicle& was) {
        if (&other!=&car) pass(was.p,other.p,other.velocity,other.yaw,.5f*spec(other.model).length,.5f*spec(other.model).width,2.5f);
    };
    driver(game.player,game.previous);
    for (std::size_t i=0;i<game.race.opponents();++i) if (const auto& r=game.race.rivals[i]; r.here) driver(r.car,r.previous);
    for (const TrafficCar& other:game.traffic.cars)
        pass(other.previous.p,other.p,other.velocity,other.yaw,other.halfLength(),other.halfWidth(),8.f);
}

} // namespace

// Air dragged along by a car ahead lets the next one through more easily.
float slipstream(const Game& game,const Vehicle& car) {
    if (everyday(car.model) || !canDraft(game)) return 0;
    const float calm=wake(game,car);
    if (calm==0) return 0;
    const Spec s=game.race.active ? game.race.performance() : spec(car.model);
    return .36f*calm*.61f*len2(car.velocity.xy())*s.drag/s.mass;
}

// The flame is one stream for as long as the button is held, over crests and jumps too, where it costs nothing.
// Once the bottle is dry it stays off until there is enough for another long one, or the button is pressed again.
bool burnBottle(float& charge,float& burn,bool& spent,bool held,float dt,float cost,float refill) {
    spent=held && charge<.35f && (spent || (burn==0 && charge<NitroMinimum));
    const bool lit=held && !spent;
    burn=approach(burn,lit ? 1.f : 0.f,dt/(lit ? .12f : .30f));
    if (cost>0) {
        charge=std::max(0.f,charge-burn*cost*dt/NitroSeconds);
        if (charge==0) spent=held;
    }
    if (!lit && refill>0) charge=std::min(1.f,charge+refill*dt);
    return lit;
}

float burnNitro(Vehicle& v,const Spec& s,bool held,float dt,bool grounded) {
    if (everyday(v.model)) {
        v.nitro=v.burn=0;
        v.spent=false;
        return 0;
    }
    if (v.damage.exploded()) {
        v.burn=0;
        return 0;
    }
    burnBottle(v.nitro,v.burn,v.spent,held,dt,grounded ? 1.f : 0.f);
    return grounded ? nitroPush(v,s) : 0.f;
}

float nitroPush(const Vehicle& v,const Spec& s) {
    if (everyday(v.model)) return 0;
    const float top=s.maxSpeed>0 ? s.maxSpeed : 105.f;
    return Push*v.burn*smooth(Reach*top,top,v.speed());
}

float startNitro(float late) {
    return std::abs(late)<StartRoom ? lerp(.40f,.20f,std::abs(late)/StartRoom) : 0.f;
}

void earnNitro(Game& game,Vehicle& car,const Vehicle& before,float dt) {
    auto& owed=car.earning;
    const bool touched=car.clean==0;
    car.clean=std::min(60.f,car.clean+dt);
    const bool equipped=!everyday(car.model);
    if (equipped && !game.race.active && car.nitro<1) car.nitro=std::min(1.f,car.nitro+freeRefill(game,car)*dt);
    if (car.overboard || car.tumbling) {
        owed={};
        return;
    }
    const float speed=len(car.velocity.xy()),hang=std::abs(car.tail());

    // A drift counts from the handbrake letting the tail go until the tires bite. A touch or a spin costs all of it.
    if (!equipped) owed.drift=0;
    else if (car.driftTime>0) {
        if (touched || hang>1.4f) owed.drift=-1;
        else if (owed.drift>=0 && hang>.25f && hang<1.2f)
            owed.drift=std::min(1.f,owed.drift+dt*DriftPay*lerp(.6f,1.3f,smooth(.25f,.9f,hang))*smooth(.6f*Quick,1.4f*Quick,speed));
    } else {
        if (owed.drift>.03f) pay(game,car,Moment::Drift,owed.drift);
        owed.drift=0;
    }

    if (!equipped || touched || !canDraft(game)) owed.wake=0;
    else {
        const float calm=wake(game,car);
        if (calm>.3f) owed.wake+=dt*calm*WakePay*smooth(1.5f*Quick,5*Quick,speed);
        if (owed.wake>=WakeShare || calm<=.3f) {
            if (owed.wake>.03f) pay(game,car,Moment::Slipstream,owed.wake);
            owed.wake=0;
        }
    }

    // Down again on the wheels, straight and without hitting anything.
    if (std::none_of(car.wheels.begin(),car.wheels.end(),[](const Wheel& w) {return w.contact;})) {
        const V3 now=car.body().origin;
        if (owed.air==0) owed.from=before.body().origin;
        owed.rise=std::max(owed.rise,now.z-owed.from.z);
        owed.air+=dt;
        if (const StuntPark* park=stuntParkAt(now)) for (const ParkRing& ring:parkLayout(*park).rings) {
            const V3 middle{park->center+ring.at.xy(),Shelf+ring.at.z},was=before.body().origin;
            owed.rings+=dot((now-middle).xy(),ring.way)*dot((was-middle).xy(),ring.way)<0 && len(now-middle)<ring.radius;
        }
    } else {
        if (owed.air>.35f && !touched && hang<.3f) {
            car.flown={owed.air,owed.rise,len((car.p-owed.from).xy()),owed.rings};
            if (equipped) pay(game,car,Moment::Air,std::min(.4f,AirPay*owed.air)+RingPay*owed.rings);
            else if (&car==&game.player) game.moment(Moment::Air);
        }
        owed.air=owed.rise=0;
        owed.rings=0;
    }

    if (equipped && speed>Quick && car.clean>.5f) nearMisses(game,car,before);
}

// Press the gas just as the lights go green, after having let go of it.
void Game::watchStart(float gas,float dt) {
    if (everyday(player.model)) return;
    auto& start=race.start;
    const float late=race.elapsed-race.launch();
    if (late>StartRoom) return;
    const bool down=gas>.5f;
    if (down && !start.down) start.at=start.rest>.4f ? late : -1.e3f;
    start.rest=down ? 0.f : start.rest+dt;
    start.down=down;
    if (!down || late<0) return;
    if (const float won=startNitro(start.at); won>0) pay(*this,player,Moment::Start,won);
    start.at=-1.e3f;
}

} // namespace night

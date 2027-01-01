#include "NSGame.h"
#include "NSMesh.h"

// Chase without a time limit, for the player alone. Whoever flees sees one more hunter join every so often,
// and the time lasted counts. Whoever hunts gets more time with every catch, and a better runner to go after.
// A runner out of reach for too long has got away. Another one, no better, takes its place.
namespace night {
namespace {

constexpr float Waiting=1.e6f; // The reaction of a runner who has not noticed the player yet.

// From here on a car is too small to be seen coming.
constexpr float Distant=400;

// The lane this far off that a driver reaches by going straight on, without a road if they first have to turn.
Spawn laneAhead(const City& city,const Vehicle& car,float far) {
    const Hit here=routeMatch(city,car.p,dir(car.yaw),city.sample(car.p,car.road));
    if (!here.valid()) return {};
    const bool along=dot(here.tangent.xy(),dir(car.yaw))>0;
    Spawn lane;
    for (float way=far;way<1.5f*far && straightOn(city,here.road,here.s,along,way,&lane)>=way;way+=10)
        if (len2(lane.p-car.p)>=far*far) return lane;
    return {};
}

// Brings an opponent onto a street where nobody looks, rather ahead of the player than behind.
// Far away it takes the road of a player who is too fast to turn round.
bool deploy(Game& game,Race::Rival& r,float far) {
    const Race& race=game.race;
    const Vehicle& player=game.player;
    const bool hunting=race.mode==Race::Mode::Escape,ahead=far>=Distant;
    const V2 nose=dir(player.yaw);
    const Spawn on=ahead ? laneAhead(*game.city,player,far) : Spawn{player.p,player.yaw,player.road};
    if (ahead && on.road<0) return false;
    const Sight shown=game.sight();
    r.car={};
    r.car.model=race.choice;
    r.car.road=player.road; // On a race track or off it, like the player.
    std::array<bool,FinishCount> used{};
    for (const auto& other:race.rivals)
        if (&other!=&r && other.here && other.car.model==r.car.model) used[other.finish]=true;
    r.finish=rivalFinish(r.car.model,game.eventPaint(race),int(&r-race.rivals.data()),used);
    r.progress={};
    r.here=r.solid=true;
    r.reaction=hunting ? race.elapsed+.4f : Waiting;
    const bool placed=chaseLane(game,r,on.p,ahead ? 1 : 2,[&](const Spawn& lane) {
        const V3 there=lane.p-player.p;
        const float off=len(there);
        if (ahead) return off<far || dot(dir(lane.yaw),dir(on.yaw))<.7f ? -1.f : len(lane.p-on.p)+8*std::abs(lane.p.z-on.p.z);
        if (off<.7f*far || shown.sees(lane.p+Up*.85f,3.f)) return -1.f;
        const float facing=dot(dir(lane.yaw),there.xy())*(hunting ? -1.f : 1.f);
        return std::abs(off-far)+8*std::abs(there.z)+(facing<0 ? 60.f : 0.f)-.5f*dot(there.xy(),nose);
    },[&](const Spawn& lane) {
        // The player must not have a long way round to a runner.
        const auto way=[&](float yaw) {
            const Route r=routeTo(*game.city,player.p,yaw,lane.p,0);
            return r.line.empty() ? 1.e6f : r.distance;
        };
        return hunting || ahead || std::min(way(player.yaw),way(player.yaw+Pi))<2*far;
    });
    r.here=r.solid=placed;
    return placed;
}

} // namespace

void Game::endlessStep() {
    if (!race.endless()) return;
    const bool look=int(race.elapsed*2)!=int((race.elapsed-FixedDt)*2); // Looking for a street costs too much to do on every step.
    if (race.mode==Race::Mode::Escape) {
        if (race.clock()>0 && !player.wreck.out() && len2(player.velocity.xy())<Race::Idle*Race::Idle) race.still+=FixedDt; // Nobody sits the time out in a corner.
        if (look && race.pack<int(race.rivals.size()) && race.clock()>=Race::Relief*float(race.pack)) race.pack+=deploy(*this,race.rivals[race.pack],230);
        const auto near=[&](const Race::Rival& r) {return r.here ? len2(r.car.p-player.p) : 1.e12f;};
        // The instruments follow the closest hunter, and stay with it until another one is clearly closer.
        for (int i=0;i<race.pack;++i) if (near(race.rivals[i])<.6f*near(race.rivals[race.foe])) race.foe=i;
        return;
    }
    race.pack=3; // The runner, and the last ones, who are still pulling over or driving off.
    auto& runner=race.rivals[race.foe];
    const V3 gap=runner.car.p-player.p;
    const float range=len(gap),closing=std::max(0.f,dot(player.velocity,gap)/std::max(1.f,range));
    // The next one stands there until the player comes, and leaves in time to be about as fast when they meet.
    if (runner.reaction==Waiting && range<20+closing*closing/16) runner.reaction=race.elapsed;
    auto* hit=&runner;
    int next=-1;
    for (int i=0;i<race.pack;++i) {
        auto& other=race.rivals[i];
        if (i==race.foe) continue;
        const float off=len(other.car.p-player.p);
        if (other.here && other.progress.finish<=0 && (hit->progress.finish>0 || off<len(hit->car.p-player.p))) hit=&other;
        if (other.here && (off>Traffic::Horizon || (off>40 && !sight().sees(other.car.p+Up*.85f,3.f)))) other.here=other.solid=false;
        if (!other.here) next=i;
    }
    if (race.tagged) {
        race.tagged=false;
        ++race.caught;
        hit->progress.finish=race.clock();
    }
    const bool gaining=range<3*Race::Reach && dot(runner.car.velocity-player.velocity,gap)<-range*range/15; // Back in reach within 15 s.
    if (race.slipping<0 || (range>Race::Reach && !gaining)) race.slipping+=FixedDt;
    else race.slipping=range>Race::Reach ? std::max(0.f,race.slipping-FixedDt) : 0;
    const bool away=race.slipping>=Race::Patience;
    if (!look || next<0 || (!away && runner.progress.finish<=0)) return;
    auto& fresh=race.rivals[next];
    if ((len2(player.velocity.xy())>25.f*25.f && deploy(*this,fresh,Distant)) || deploy(*this,fresh,130)) {
        race.foe=next;
        race.slipping=away && runner.progress.finish<=0 ? -2.f : 0.f;
    }
}

} // namespace night

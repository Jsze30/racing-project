#include "NSGame.h"

// Chase without a time limit, for the player alone. Whoever flees sees one more hunter join every so often,
// and the time lasted counts. Whoever hunts gets more time with every catch, and a better runner to go after.
// A runner out of reach for too long has got away. Another one, no better, takes its place.
namespace night {
namespace {

constexpr float Waiting=1.e6f; // The reaction of a runner who has not noticed the player yet.

// Brings an opponent onto a street where nobody looks, rather ahead of the player than behind.
bool deploy(Game& game,Race::Rival& r,float far) {
    const Race& race=game.race;
    const Vehicle& player=game.player;
    const bool hunting=race.mode==Race::Mode::Escape;
    const V2 nose=dir(player.yaw);
    const Sight shown=game.sight();
    r.car={};
    r.car.model=race.choice;
    r.car.road=player.road; // On a race track or off it, like the player.
    r.finish=(game.finish()+1+int(&r-race.rivals.data()))%FinishCount;
    r.progress={};
    r.here=r.solid=true;
    r.reaction=hunting ? race.elapsed+.4f : Waiting;
    const bool placed=chaseLane(game,r,player.p,2,[&](const Spawn& lane) {
        const V3 there=lane.p-player.p;
        const float off=len(there);
        if (off<.7f*far || shown.sees(lane.p+Up*.85f,3.f)) return -1.f;
        const float facing=dot(dir(lane.yaw),there.xy())*(hunting ? -1.f : 1.f);
        return std::abs(off-far)+8*std::abs(there.z)+(facing<0 ? 60.f : 0.f)-.5f*dot(there.xy(),nose);
    },[&](const Spawn& lane) {
        // The player must not have a long way round to a runner.
        const auto way=[&](float yaw) {
            const Route r=routeTo(*game.city,player.p,yaw,lane.p,0);
            return r.line.empty() ? 1.e6f : r.distance;
        };
        return hunting || std::min(way(player.yaw),way(player.yaw+Pi))<2*far;
    });
    r.here=r.solid=placed;
    return placed;
}

} // namespace

void Game::endlessStep() {
    if (!race.endless()) return;
    const bool look=int(race.elapsed*2)!=int((race.elapsed-FixedDt)*2); // Looking for a street costs too much to do on every step.
    if (race.mode==Race::Mode::Escape) {
        if (race.clock()>0 && len2(player.velocity.xy())<Race::Idle*Race::Idle) race.still+=FixedDt; // Nobody sits the time out in a corner.
        if (look && race.pack<int(race.rivals.size()) && race.clock()>=Race::Relief*float(race.pack)) race.pack+=deploy(*this,race.rivals[race.pack],230);
        const auto near=[&](const Race::Rival& r) {return r.here ? len2(r.car.p-player.p) : 1.e12f;};
        // The instruments follow the closest hunter, and stay with it until another one is clearly closer.
        for (int i=0;i<race.pack;++i) if (near(race.rivals[i])<.6f*near(race.rivals[race.foe])) race.foe=i;
        return;
    }
    race.pack=2; // The runner, and the last one, who is still pulling over or driving off.
    // The next one stands there until the player is close. The better it is, the sooner it leaves.
    if (auto& next=race.rivals[race.foe]; next.reaction==Waiting && len(next.car.p-player.p)<60+10*float(2*race.skill+race.caught)) next.reaction=race.elapsed;
    auto& runner=race.rivals[race.foe];
    auto& other=race.rivals[1-race.foe];
    const V3 gap=runner.car.p-player.p;
    const float range=len(gap),off=len(other.car.p-player.p);
    if (race.tagged) {
        race.tagged=false;
        ++race.caught;
        (other.here && other.progress.finish<=0 && off<range ? other : runner).progress.finish=race.clock();
    }
    const bool gaining=range<2*Race::Reach && dot(runner.car.velocity-player.velocity,gap)<-3*range;
    if (race.slipping<0 || (range>Race::Reach && !gaining)) race.slipping+=FixedDt;
    else race.slipping=range>Race::Reach ? std::max(0.f,race.slipping-FixedDt) : 0;
    if (other.here && (off>Traffic::Horizon || (off>40 && !sight().sees(other.car.p+Up*.85f,3.f)))) other.here=other.solid=false;
    const bool away=race.slipping>=Race::Patience;
    if (look && (away || runner.progress.finish>0) && !other.here && deploy(*this,other,130)) {
        race.foe=1-race.foe;
        race.slipping=away && runner.progress.finish<=0 ? -2.f : 0.f;
    }
}

} // namespace night

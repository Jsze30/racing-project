#include "NSGame.h"

namespace night {
// Two cars side by side trade places many times a second. Only a place that holds is called out.
void Game::raceMoments(float dt) {
    if (race.finished()) return;
    if (!race.called) race.called=race.place;
    race.holding=race.place==race.called ? 0.f : race.holding+dt;
    if (race.holding>.25f) {
        moment(race.place<race.called ? Moment::Pass : Moment::Passed);
        race.called=race.place;
    }
    const int laps=race.craft ? race.craft->laps : city->courses[race.course].laps;
    if (laps>1 && int(race.player.splits.size())+1==laps && !moments[Moment::FinalLap].count) moment(Moment::FinalLap);
}
} // namespace night

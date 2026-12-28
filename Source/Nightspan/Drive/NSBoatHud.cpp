#include "NSBayCourse.h"
#include "NSGame.h"

namespace night {
bool onPhone(const Game& game);
void craftMessage(Canvas& c,V2 top,std::string_view message,RGB color);
std::string garageHint(const Game& game);
void turnBackCard(Canvas& c,V2 top,float left,float grace,V2 home,float yaw);

namespace {
constexpr RGB White=0xf8fbff, Silver=0xccd4de, Mint=0x8cf4ec, Amber=0xffb567;
constexpr V2 Panel{230,154};

void instruments(Canvas& c,V2 at,const Boat& boat,float time) {
    c.glass(at,Panel,21,.68f);
    const bool astern=boat.power<0;
    const float power=sat(std::abs(boat.power));
    const RGB color=astern ? Amber : Mint;
    // The motor trace crests over the speed and curls up at the bow.
    std::array<V2,61> wave;
    for (int i=0;i<=60;++i) {
        const float t=i/60.f, lead=1-sat(t/.28f);
        wave[i]=at+V2{16+199*t-12*lead*(1-lead),21+57*lead*lead+17*smooth(.30f,.74f,t)-20*smooth(.74f,1.f,t)};
    }
    c.sweep(wave,power,color,20);
    const auto speed=std::to_string(std::lround(len(boat.velocity.xy())*(3600.f/MetersPerMile)));
    c.text(at+V2{76,35},speed,54,White,Align::Center,1,Typeface::Display);
    c.text(at+V2{76,88},"mph",16,Silver,Align::Center,1,Typeface::Emphasis);
    c.text(at+V2{173,53},astern ? "Astern" : "Power",16,Silver,Align::Center,1,Typeface::Emphasis);
    c.text(at+V2{173,72},std::to_string(std::lround(100*power))+"%",28,color,Align::Center,1,Typeface::Display);

    // Two tapered wakes grow outwards from the bottle reading.
    const float charge=sat(boat.nitro);
    const RGB water=boat.spent ? Silver : boat.boost>0 ? Mint : 0x69dfff;
    const V2 middle=at+V2{115,127};
    c.text(middle-V2{0,9},"Nitro  "+std::to_string(std::lround(100*charge))+"%",16,water,Align::Center,1,Typeface::Emphasis);
    for (int i=0;i<9;++i) {
        const float fill=sat(charge*9-i);
        const float flash=boat.boost*smooth(3,0,std::abs(std::fmod(time*17,12.f)-i));
        for (float side:{-1.f,1.f}) {
            const V2 start=middle+V2{side*(48+6*i),7.f};
            const V2 end=start+V2{side*4,-15.f+i};
            c.line(start,end,3.5f,Silver,.24f);
            if (fill>0) c.line(start,end,3.5f,mixColor(water,White,flash),fill);
        }
    }
}

std::string startHint(const Game& game) {
    const auto key=[&](Action action) {return std::string(game.key(action,Keys::Road));};
    if (game.filtered.stick) return "Left stick  Ahead / astern      Right stick  Steer      "+garageHint(game);
    if (onPhone(game)) return "Gas  Ahead      Brake  Astern      Tilt or slide  Steer";
    return key(Action::Prev)+"  Ahead      "+key(Action::Next)+"  Astern      "+
           (game.gamepad ? "Left stick" : key(Action::Left)+" / "+key(Action::Right))+"  Steer      Hold "+key(Action::Nitro)+"  Nitro      "+garageHint(game);
}
} // namespace

void boatHud(Canvas& c,const Game& game) {
    const Boat boat=game.visibleBoat();
    const Skipper& skipper=game.skipper;
    const bool home=!game.race.active && game.nearbyGarage()==DockPad;
    if (home) c.offer(Action::Garage,-1,"Garage",{},true);
    const V2 top{c.width*.5f,c.height*.05f};
    const auto reset=[&] {return onPhone(game) ? std::string("Hold the reset button") : "Hold "+std::string(game.key(Action::Reset,Keys::Road))+" to reset";};
    if (skipper.outside>0) turnBackCard(c,top,Skipper::Grace-skipper.outside,Skipper::Grace,Skipper::landward(boat.p.xy()),boat.yaw);
    else if (game.resetTime>0) {
    } else if (boat.over>.4f) craftMessage(c,top,"Capsized      "+reset(),Amber); // It may still roll back up by itself.
    else if (boat.aground && len2(boat.velocity)<9) craftMessage(c,top,"Aground      "+reset(),Amber);
    else if (home && game.hud && game.noticeTime<=0) craftMessage(c,top,game.departing ? startHint(game) : garageHint(game),game.departing ? White : Mint);
    else if (!game.race.active && skipper.slalom.passed>0 && game.hud && game.noticeTime<=0) {
        const auto& run=skipper.slalom;
        craftMessage(c,top,"Slalom   "+raceTime(run.time)+"   Gate "+std::to_string(run.passed+1)+" / "+std::to_string(bay::Slalom.size())+
            (run.missed ? "   +"+std::to_string(int(Skipper::Penalty)*run.missed)+" s" : ""),run.missed ? Amber : White);
    }
    if (!game.hud) return;
    instruments(c,V2{c.width,c.height}*.95f-Panel,boat,float(game.seconds));
}
} // namespace night

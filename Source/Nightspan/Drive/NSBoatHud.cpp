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

// The outside sweep reads the bottle. The lever on the right reads the propeller.
void instruments(Canvas& c,V2 at,const Boat& boat,float time) {
    c.glass(at,Panel,21,.68f);
    const V2 pivot=at+V2{78,78};
    const float charge=sat(boat.nitro);
    const RGB water=boat.spent ? Silver : boat.boost>0 ? Mint : 0x69dfff;
    const auto radial=[](float f) {return dir(radians(144+252*f));};
    for (int i=0;i<=40;++i) {
        const V2 d=radial(i/40.f);
        const bool mark=i%5==0;
        const float filled=sat(charge*41-i);
        const float flash=boat.boost*smooth(6,0,std::abs(std::fmod(time*38,50.f)-i));
        const V2 start=pivot+d*(mark ? 49.f : 53.f), end=pivot+d*63;
        c.line(start,end,mark ? 3.6f : 3.f,Silver,.22f);
        if (filled>0) c.line(start,end,mark ? 3.6f : 3.f,mixColor(water,White,flash),filled);
    }
    const V2 hand=radial(charge);
    c.tri(pivot+hand*57,pivot+hand*46+right(hand)*4,pivot+hand*46-right(hand)*4,White);
    c.text(pivot-V2{0,33},std::to_string(std::lround(len(boat.velocity.xy())*(3600.f/MetersPerMile))),43,White,Align::Center,1,Typeface::Display);
    c.text(pivot+V2{0,11},"mph",16,Silver,Align::Center,1,Typeface::Emphasis);
    c.text(pivot+V2{0,42},"Nitro  "+std::to_string(std::lround(100*charge))+"%",16,water,Align::Center,1,Typeface::Emphasis);
    const bool astern=boat.power<0;
    const RGB color=astern ? Amber : Mint;
    const float power=sat(std::abs(boat.power));
    const V2 lever=at+V2{186,15};
    c.text(lever,astern ? "Astern" : "Power",16,Silver,Align::Center,1,Typeface::Emphasis);
    for (int i=0;i<10;++i) {
        const float value=sat(power*10-i);
        const V2 p=lever+V2{-17,96.f-i*8};
        c.rect(p,{34,5},Silver,.22f);
        if (value>0) c.rect(p,{34,5},color,value);
    }
    c.text(lever+V2{0,105},std::to_string(std::lround(power*100))+"%",16,color,Align::Center,1,Typeface::Emphasis);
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

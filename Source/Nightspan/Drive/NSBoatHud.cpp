#include "NSBayCourse.h"
#include "NSGame.h"

namespace night {
bool onPhone(const Game& game);
void craftMessage(Canvas& c,V2 top,std::string_view message,RGB color);
std::string garageHint(const Game& game);
void turnBackCard(Canvas& c,V2 top,float left,float grace,V2 home,float yaw);

namespace {
constexpr RGB White=0xf8fbff, Silver=0xccd4de, Mint=0x8cf4ec, Amber=0xffb567, Blue=0x6fa8ff;
constexpr V2 Panel{230,130};

void bar(Canvas& c,V2 at,std::string_view label,float amount,RGB color) {
    constexpr V2 size{124,5};
    c.text(at,label,16,White,Align::Left,1,Typeface::Emphasis);
    c.rect(at+V2{70,7},size,Silver,.26f,2);
    c.rect(at+V2{70,7},{size.x*sat(amount),size.y},color,1,2);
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
    const bool home=game.nearbyGarage()==DockPad;
    if (home) c.offer(Action::Garage,-1,"Garage",{},true);
    const V2 top{c.width*.5f,c.height*.05f};
    const auto reset=[&] {return onPhone(game) ? std::string("Hold the reset button") : "Hold "+std::string(game.key(Action::Reset,Keys::Road))+" to reset";};
    if (skipper.outside>0) turnBackCard(c,top,Skipper::Grace-skipper.outside,Skipper::Grace,Skipper::landward(boat.p.xy()),boat.yaw);
    else if (game.resetTime>0) {
    } else if (boat.over>.4f) craftMessage(c,top,"Capsized      "+reset(),Amber); // It may still roll back up by itself.
    else if (boat.aground && len2(boat.velocity)<9) craftMessage(c,top,"Aground      "+reset(),Amber);
    else if (home && game.hud && game.noticeTime<=0) craftMessage(c,top,game.departing ? startHint(game) : garageHint(game),game.departing ? White : Mint);
    else if (skipper.slalom.passed>0 && game.hud && game.noticeTime<=0) {
        const auto& run=skipper.slalom;
        craftMessage(c,top,"Slalom   "+raceTime(run.time)+"   Gate "+std::to_string(run.passed+1)+" / "+std::to_string(bay::Slalom.size())+
            (run.missed ? "   +"+std::to_string(int(Skipper::Penalty)*run.missed)+" s" : ""),run.missed ? Amber : White);
    }
    if (!game.hud) return;
    const V2 at=V2{c.width,c.height}*.95f-Panel;
    c.glass(at,Panel,21,.68f);
    c.text(at+V2{Panel.x*.5f,5},std::to_string(std::lround(len(boat.velocity.xy())*(3600.f/MetersPerMile))),50,White,Align::Center,1,Typeface::Display);
    c.text(at+V2{Panel.x*.5f,57},"mph",17,Silver,Align::Center,1,Typeface::Emphasis);
    const bool astern=boat.power<0;
    bar(c,at+V2{18,80},astern ? "Astern" : "Power",std::abs(boat.power),astern ? Amber : Mint);
    bar(c,at+V2{18,102},"Nitro",boat.nitro,boat.boost>0 ? 0xd6e8ff : Blue);
}
} // namespace night

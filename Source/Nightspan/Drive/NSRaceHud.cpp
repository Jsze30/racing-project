#include "NSGame.h"

namespace night {
namespace {
constexpr RGB RaceWhite=0xf8fbff, RaceSilver=0xccd4de, RaceYellow=0xffdc58;
constexpr RGB RaceMint=0x8cf4ec, RaceRed=0xff856e;

std::string raceDistance(float metres) {
    if (metres < MetersPerMile*.2f)
        return std::to_string(int(std::round(std::max(0.f,metres)/MetersPerFoot)))+" ft";
    const int tenths=int(std::round(metres*10/MetersPerMile));
    return std::to_string(tenths/10)+"."+std::to_string(tenths%10)+" mi";
}

std::string stopwatch(float seconds) {
    const int ticks=int(std::round(std::max(0.f,seconds)*100));
    const auto two=[](int n) {return (n<10 ? "0" : "")+std::to_string(n);};
    return two(ticks/6000)+":"+two(ticks/100%60)+"."+two(ticks%100);
}

void raceEntry(Canvas& c,const Course& course,V2 at,bool pad) {
    c.glass(at,{350,80},18,.76f);
    c.text(at+V2{17,10},course.name,25,RaceWhite,Align::Left,1,Typeface::Display);
    const auto length=raceDistance(course.length()*course.laps);
    c.text(at+V2{17,46},length+"   /   "+std::to_string(course.laps)+(course.laps==1 ? " lap" : " laps"),
           17,RaceSilver);
    c.text(at+V2{333,45},pad ? "A   Enter race" : "Space   Enter race",18,RaceYellow,
           Align::Right,1,Typeface::Emphasis);
}

void standings(Canvas& c,const Game& game,V2 at,int lap,int laps) {
    const Race& race=game.race;
    c.glass(at,{286,78},18,.76f);
    const auto counter=[&](float x,std::string_view label,int value,int total,RGB color) {
        c.text(at+V2{x-11,4},std::to_string(value),39,color,Align::Center,1,Typeface::Display);
        c.text(at+V2{x+3,21},"/ "+std::to_string(total),20,RaceSilver,Align::Left,1,Typeface::Display);
        c.text(at+V2{x,47},label,16,RaceSilver,Align::Center);
    };
    counter(41,"Position",race.place,Race::Field,RaceYellow);
    counter(113,"Lap",lap,laps,RaceWhite);
    c.rect(at+V2{151,14},{1,50},RaceWhite,.2f);
    c.text(at+V2{218,13},stopwatch(race.elapsed),27,RaceWhite,Align::Center,1,Typeface::Display);
    c.text(at+V2{218,47},game.gamepad ? "Menu   Race" : "Esc   Race menu",16,RaceSilver,Align::Center);

    if (race.splitTime>0 && !race.player.splits.empty()) {
        const float alpha=smooth(0,.3f,race.splitTime);
        const V2 split=at+V2{97,86};
        c.glass(split,{189,43},13,.76f*alpha);
        c.text(split+V2{15,11},"Lap "+std::to_string(race.player.splits.size()),18,RaceWhite,Align::Left,alpha);
        c.text(split+V2{174,7},stopwatch(race.player.splits.back()),24,RaceMint,Align::Right,alpha,Typeface::Display);
    }
}

// Phosphor Bold arrow geometry, mirrored about the centre for left turns.
void raceArrow(Canvas& c,V2 centre,float angle,float size,RGB color) {
    const auto point=[&](V2 p) {
        if (angle<0) p.x=256-p.x;
        return centre+(p-V2{128,128})*(size/256);
    };
    const auto stroke=[&](V2 a,V2 b) {c.line(point(a),point(b),size*.1f,color);};
    if (angle==0) {
        stroke({128,216},{128,40});
        stroke({56,112},{128,40});
        stroke({128,40},{200,112});
    } else if (std::abs(angle)<50) {
        stroke({64,192},{192,64});
        stroke({88,64},{192,64});
        stroke({192,64},{192,168});
    } else {
        V2 previous{32,200};
        for (int i=1;i<=8;++i) {
            const V2 next=V2{128,200}+dir(Pi+Pi*i/16)*96;
            stroke(previous,next);
            previous=next;
        }
        stroke({128,104},{224,104});
        stroke({176,56},{224,104});
        stroke({224,104},{176,152});
    }
}

float brakeDistance(const Game& game,const Course& course,float station,float speed,float target) {
    const Spec& car=spec(game.player.model);
    const float grip=car.mu*game.handling.gain(Handling::GripRow)*lerp(1.f,.86f,game.weather.wet);
    const float brakes=(car.bike ? 1.23f : 1.47f)*game.handling.gain(Handling::BrakingRow);
    const float grade=course.at(station).tangent.z;
    const float decel=Gravity*std::max(.3f,.8f*std::min(grip,brakes)+grade);
    // Reserve time for the driver to react and release the brakes before turn-in.
    return 10+.55f*speed+std::max(0.f,speed*speed-target*target)/(2*decel);
}

void raceGuidance(Canvas& c,const Game& game,const Course& course,V2 at,int lap) {
    const Race& race=game.race;
    c.glass(at,{246,78},18,.76f);
    const bool holding=game.resetTime>0 && !game.needResetRelease;
    if (race.wrongWay || race.offCourse || holding) {
        const auto warning=race.wrongWay ? "Wrong way" : race.offCourse ? "Off course" : "Reset vehicle";
        c.text(at+V2{16,8},warning,26,RaceRed,Align::Left,1,Typeface::Display);
        c.text(at+V2{16,41},game.gamepad ? "Hold D-pad left to reset" : "Hold Backspace to reset",18,RaceWhite);
        if (holding) c.rect(at+V2{16,67},{214*sat(game.resetTime),3},RaceYellow);
        return;
    }

    // Splits advance only at a validated stripe. Keep the negative grid offset
    // and preview the first corner across the stripe on non-final laps.
    const float station=race.player.distance-(lap-1)*course.length();
    const bool finalLap=lap==course.laps;
    const int gate=std::max(0,race.player.next);
    const bool stripe=gate+1>=int(course.checkpoints.size());
    const float gateDistance=(stripe ? course.length() : course.checkpoints[gate])-station;
    const std::string gateName=stripe ? (finalLap ? "Finish" : "Lap line") : "Checkpoint "+std::to_string(gate+1);
    const auto& turns=course.turns;
    auto turn=std::find_if(turns.begin(),turns.end(),[&](const Course::Turn& t) {return t.s>=station;});
    float offset=0;
    if (turn==turns.end() && !finalLap) {
        turn=turns.begin();
        offset=course.length();
    }
    const float speed=std::max(0.f,game.player.speed());
    const float distance=turn==turns.end() ? 0 : turn->s+offset-station;
    const float braking=turn==turns.end() ? 0 : brakeDistance(game,course,station,speed,turn->speed);
    const bool corner=turn!=turns.end() && distance<=std::max({175.f,5.f*speed,braking+2.f*speed});
    const bool brake=corner && race.elapsed>=0 && speed>turn->speed+1.5f && distance<=braking;
    const float angle=corner ? turn->angle : 0.f;
    const RGB accent=brake ? RaceRed : RaceYellow;
    raceArrow(c,at+V2{30,26},angle,40,accent);
    const float cueDistance=corner ? distance : gateDistance;
    c.text(at+V2{230,9},cueDistance<3 ? "Now" : raceDistance(cueDistance),28,RaceWhite,Align::Right,1,Typeface::Display);
    if (corner && !brake && turn+1!=turns.end() && (turn+1)->s-turn->s<=200) {
        c.text(at+V2{56,15},"Then",18,RaceSilver);
        raceArrow(c,at+V2{111,26},(turn+1)->angle,25,RaceSilver);
    } else {
        const auto action=brake ? "Brake" : angle<0 ? "Left" : angle>0 ? "Right" : "Ahead";
        c.text(at+V2{55,12},action,23,accent,Align::Left,1,Typeface::Emphasis);
    }
    c.text(at+V2{16,47},gateName,17,RaceSilver);
    if (corner) {
        c.text(at+V2{230,47},raceDistance(gateDistance),17,RaceSilver,Align::Right);
    } else if (!stripe) {
        const float remaining=course.laps*course.length()-race.player.distance;
        c.text(at+V2{230,47},raceDistance(remaining)+" left",17,RaceSilver,Align::Right);
    }
}
}

void raceHud(Canvas& c,const Game& game) {
    if (game.screen!=Screen::Drive || !game.city) return;
    const Race& race=game.race;
    const int index=race.active ? race.course : game.nearbyRace();
    if (index<0 || index>=int(game.city->courses.size())) return;
    const Course& course=game.city->courses[index];
    const V2 inset{c.width*.05f,c.height*.05f};
    if (!race.active) {
        raceEntry(c,course,inset,game.gamepad);
        return;
    }

    const int lap=std::min(course.laps,int(race.player.splits.size())+1);
    standings(c,game,{c.width-inset.x-286,inset.y},lap,course.laps);
    raceGuidance(c,game,course,inset,lap);
    if (race.elapsed<.9f) {
        const bool go=race.elapsed>=0;
        const float alpha=1-smooth(.55f,.9f,race.elapsed);
        const float y=inset.y+(c.width<800 ? 92.f : 0.f);
        const V2 centre{c.width*.5f,y};
        c.glass(centre-V2{55,0},{110,86},18,.78f*alpha);
        c.text(centre+V2{0,3},go ? "GO" : std::to_string(int(std::ceil(-race.elapsed))),
               68,go ? RaceMint : RaceYellow,Align::Center,alpha,Typeface::Display);
    }
}
} // namespace night

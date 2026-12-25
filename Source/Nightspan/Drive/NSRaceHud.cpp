#include "NSGame.h"

namespace night {
std::string raceTime(float seconds) {
    const int ticks=int(std::round(std::max(0.f,seconds)*100));
    const auto two=[](int n) {return (n<10 ? "0" : "")+std::to_string(n);};
    return std::to_string(ticks/6000)+":"+two(ticks/100%60)+"."+two(ticks%100);
}

// The headline of the finish banner and of the results.
std::string raceResult(const Race& race) {
    if (!race.tag()) {
        constexpr std::string_view endings[]{"th","st","nd","rd"};
        return std::to_string(race.place)+std::string(endings[race.place<4 ? race.place : 0]);
    }
    if (race.mode==Race::Mode::Chase) return race.tagged ? "Rival tagged" : "Rival escaped";
    return race.tagged ? "You were tagged" : "You escaped";
}

namespace {
constexpr RGB RaceInk=0x0d1219, RaceWhite=0xf8fbff, RaceSilver=0xccd4de, RaceYellow=0xffdc58;
constexpr RGB RaceMint=0x8cf4ec, RaceRed=0xff856e;
constexpr float PaneHeight=84, Margin=18;
#include "NSGlyphs.inl"

float advance(std::string_view text,float size,Typeface face) {
    int units=0;
    for (const char ch:text) units+=GlyphAdvance[int(face)][ch-32];
    return size*.00079f*units;
}

// All three packaged faces sit on the same baseline, 77.5% down their line box.
void label(Canvas& c,V2 base,std::string_view text,float size,RGB color,Align align=Align::Left,
           float alpha=1,Typeface face=Typeface::Label) {
    c.text(base-V2{0,.775f*size},text,size,color,align,alpha,face);
}

// Set each figure in its own cell from the right, so a changing digit never
// moves its neighbours. Returns the left edge.
float figures(Canvas& c,V2 base,std::string_view text,float size,RGB color,float alpha=1) {
    for (std::size_t i=text.size();i-->0;) {
        const auto glyph=text.substr(i,1);
        const bool digit=glyph[0]>='0' && glyph[0]<='9';
        const float cell=digit ? .485f*size : advance(glyph,size,Typeface::Emphasis);
        label(c,base-V2{cell*.5f,0},glyph,size,color,Align::Center,alpha,Typeface::Emphasis);
        base.x-=cell;
    }
    return base.x;
}

struct Distance {std::string value; std::string_view unit;};

// Coarse steps can be read at speed, where single feet only flicker.
Distance raceDistance(float metres) {
    if (metres<MetersPerMile*.2f) {
        const float feet=std::max(0.f,metres)/MetersPerFoot, step=feet<100 ? 5.f : 10.f;
        return {std::to_string(int(std::round(feet/step)*step)),"ft"};
    }
    const int tenths=int(std::round(metres*10/MetersPerMile));
    return {std::to_string(tenths/10)+"."+std::to_string(tenths%10),"mi"};
}

void distanceLabel(Canvas& c,V2 base,float metres,float size,float unitSize,RGB color,
                   std::string_view suffix={}) {
    const auto [value,unit]=raceDistance(metres);
    const std::string tail=std::string(unit)+std::string(suffix);
    label(c,base,tail,unitSize,RaceSilver,Align::Right);
    figures(c,base-V2{advance(tail,unitSize,Typeface::Label)+.12f*size,0},value,size,color);
}

void raceEntry(Canvas& c,const Course& course,V2 at,bool pad) {
    c.glass(at,{350,PaneHeight},18,.76f);
    label(c,at+V2{Margin,38},course.name,30,RaceWhite,Align::Left,1,Typeface::Display);
    const auto [length,unit]=raceDistance(course.length()*course.laps);
    label(c,at+V2{Margin,68},length+" "+std::string(unit)+"   /   "+std::to_string(course.laps)+
          (course.laps==1 ? " lap" : " laps"),18,RaceSilver);
    label(c,at+V2{350-Margin,68},pad ? "A   Enter race" : "Space   Enter race",18,RaceYellow,
          Align::Right,1,Typeface::Emphasis);
}

constexpr float StandingsWidth=264;

void standings(Canvas& c,const Game& game,V2 at,int lap,int laps) {
    const Race& race=game.race;
    // Only four panes can be frosted. Open this one for a split instead of adding another.
    const float open=race.player.splits.empty() || race.finished() ? 0.f :
        smooth(0,.3f,race.splitTime)*(1-smooth(2.55f,2.8f,race.splitTime));
    c.glass(at,{StandingsWidth,PaneHeight+36*open},18,.76f);
    const V2 edge=at+V2{StandingsWidth-Margin,0};

    figures(c,at+V2{61,67},std::to_string(race.place),92,RaceYellow);
    label(c,at+V2{63,67},"/"+std::to_string(Race::Field),28,RaceSilver,Align::Left,1,Typeface::Emphasis);
    figures(c,edge+V2{0,43},raceTime(race.finished() ? race.player.finish : race.elapsed),46,RaceWhite);
    if (race.elapsed<0) {
        label(c,edge+V2{0,68},game.gamepad ? "Menu   Race" : "Esc   Race menu",18,RaceSilver,Align::Right);
    } else {
        const float left=figures(c,edge+V2{0,68},std::to_string(lap)+"/"+std::to_string(laps),22,RaceWhite);
        label(c,{left-7,at.y+68},"Lap",18,RaceSilver,Align::Right);
    }

    const float alpha=smooth(.6f,1,open);
    if (alpha<=0) return;
    label(c,at+V2{Margin,103},"Lap "+std::to_string(race.player.splits.size()),20,RaceMint,
          Align::Left,alpha,Typeface::Emphasis);
    figures(c,edge+V2{0,103},raceTime(race.player.splits.back()),28,RaceMint,alpha);
}

// Phosphor ArrowUp Bold, rotated into the screen-space bearing.
void straightArrow(Canvas& c,V2 centre,V2 forward,float size,RGB color) {
    const V2 shaft=forward*(88*size/256);
    const V2 tip=centre+shaft;
    c.line(centre-shaft,tip,size*.1f,color);
    c.line(tip,tip+(right(forward)-forward)*(72*size/256),size*.1f,color);
    c.line(tip,tip-(right(forward)+forward)*(72*size/256),size*.1f,color);
}

// Phosphor Bold arrow geometry, mirrored about the centre for left turns.
void raceArrow(Canvas& c,V2 centre,float angle,float size,RGB color) {
    const auto point=[&](V2 p) {
        if (angle<0) p.x=256-p.x;
        return centre+(p-V2{128,128})*(size/256);
    };
    const auto stroke=[&](V2 a,V2 b) {c.line(point(a),point(b),size*.1f,color);};
    if (angle==0) {
        straightArrow(c,centre,{0,-1},size,color);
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

// Large type set straight on the world, with an ink edge that holds on any scene.
void poster(Canvas& c,V2 at,std::string_view text,float size,RGB color,Align align,float alpha,
            Typeface face=Typeface::Display) {
    const float edge=std::max(1.5f,size*.018f);
    // The copies overlap, so a linear fade would show a dark slab before the letters.
    const float ink=alpha*alpha*alpha*alpha;
    for (int i=0;i<8;++i) c.text(at+dir(Tau*i/8)*edge,text,size,RaceInk,align,ink,face);
    c.text(at,text,size,color,align,alpha,face);
}

float easeOut(float t) {
    const float rest=1-sat(t);
    return 1-rest*rest*rest;
}

float fitWidth(std::string_view text,float size,float width) {
    return std::min(size,width/std::max(1.f,1.06f*advance(text,1,Typeface::Display)));
}

// Counts the last whole seconds before the player may go.
void raceCountdown(Canvas& c,const Race& race,float top) {
    const float t=race.elapsed-race.launch();
    if (t<-std::max(3.f,race.launch()) || t>=.9f) return;
    const bool go=t>=0;
    const int count=int(std::ceil(-t));
    const float beat=go ? t : float(count)+t;
    const float leave=go ? smooth(.55f,.9f,beat) : smooth(.84f,1,beat);
    const float alpha=smooth(-.06f,.08f,beat)*(1-leave);
    // Glide at a fixed size. Scaling the type would rasterize new glyphs every frame.
    const V2 at{c.width*.5f,top+60+28*(1-easeOut(beat/.32f))-14*leave};
    poster(c,at,go ? "GO" : std::to_string(count),168,go ? RaceMint : RaceWhite,Align::Center,alpha,Typeface::Emphasis);
}

// The event's name over the grid, clear of the HUD that follows it.
void raceTitle(Canvas& c,std::string_view name,V2 inset,float t) {
    constexpr float in=.3f, out=Race::Intro-.9f;
    if (t<in || t>out+.35f) return;
    const float leave=smooth(out,out+.35f,t);
    const float size=fitWidth(name,84,c.width-2*inset.x);
    const V2 at{inset.x-48*(1-easeOut((t-in)/.6f))+20*leave,c.height-inset.y-size*1.05f};
    poster(c,at,name,size,RaceWhite,Align::Left,smooth(in,in+.35f,t)*(1-leave));
}

void finishBanner(Canvas& c,const Race& race) {
    const float t=race.over, leave=smooth(Race::Results-.45f,Race::Results-.1f,t);
    if (leave>=1) return;
    const std::string result=raceResult(race);
    const float size=race.tag() ? fitWidth(result,120,c.width*.86f) : 200;
    const float top=c.height*.12f-18*leave;
    const auto rise=[&](float start){return 34*(1-easeOut((t-start)/.5f));};
    poster(c,{c.width*.5f,top+rise(.05f)},result,size,race.won() ? RaceYellow : RaceWhite,Align::Center,
           smooth(.05f,.3f,t)*(1-leave));
    if (!race.tag())
        poster(c,{c.width*.5f,top+size*.92f+rise(.2f)},raceTime(race.player.finish),52,RaceWhite,Align::Center,
               smooth(.2f,.45f,t)*(1-leave));
}

void chaseHud(Canvas& c,const Game& game,V2 inset) {
    const Race& race=game.race;
    const bool chase=race.mode==Race::Mode::Chase;
    const RGB accent=chase ? RaceYellow : RaceRed;
    const V3 gap=race.rivals[0].car.p-game.player.p;
    const V2 local=unit(rotate(gap.xy(),-game.player.yaw),{1,0});
    constexpr float width=236, clockWidth=160;
    c.glass(inset,{width,PaneHeight},18,.76f);
    straightArrow(c,inset+V2{44,42},{local.y,-local.x},60,accent);
    distanceLabel(c,inset+V2{width-Margin,45},len(gap),56,22,RaceWhite);
    label(c,inset+V2{width-Margin,69},chase ? "1v1 Chase" : "1v1 Escape",18,accent,
          Align::Right,1,Typeface::Emphasis);

    // While the player runs alone, the clock counts down the hunter instead.
    const bool alone=!chase && race.elapsed<race.headStart() && !race.finished();
    const float remaining=alone ? race.headStart()-std::max(0.f,race.elapsed) : std::max(0.f,race.limit()-race.clock());
    const V2 clock{c.width-inset.x-clockWidth,inset.y};
    c.glass(clock,{clockWidth,PaneHeight},18,.76f);
    const std::string time=raceTime(std::ceil(remaining));
    const V2 edge=clock+V2{clockWidth-Margin,0};
    figures(c,edge+V2{0,45},std::string_view(time).substr(0,time.size()-3),56,
            alone ? RaceYellow : remaining<=10 ? RaceRed : RaceWhite);
    label(c,edge+V2{0,69},alone ? "Rival starts in" : "Time left",18,RaceSilver,Align::Right);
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
    constexpr float width=276;
    c.glass(at,{width,PaneHeight},18,.76f);
    const V2 edge=at+V2{width-Margin,0};
    const bool holding=game.resetTime>0 && !game.needResetRelease;
    if (race.wrongWay || race.offCourse || holding) {
        const auto warning=race.wrongWay ? "Wrong way" : race.offCourse ? "Off course" : "Reset vehicle";
        label(c,at+V2{Margin,40},warning,32,RaceRed,Align::Left,1,Typeface::Display);
        label(c,at+V2{Margin,65},game.gamepad ? "Hold D-pad left to reset" : "Hold Backspace to reset",18,RaceWhite);
        if (holding) c.rect(at+V2{Margin,74},{(width-2*Margin)*sat(game.resetTime),3},RaceYellow);
        return;
    }

    // Splits advance only at a validated stripe. Keep the negative grid offset
    // and preview the first corner across the stripe on non-final laps.
    const float station=race.player.distance-(lap-1)*course.length();
    const bool finalLap=lap==course.laps;
    const int gate=std::max(0,race.player.next);
    const bool stripe=race.finished() || gate+1>=int(course.checkpoints.size());
    const float gateDistance=(stripe ? course.length() : course.checkpoints[gate])-station;
    const std::string gateName=stripe ? (finalLap ? "Finish" : "Lap line") : "Checkpoint "+std::to_string(gate+1);
    const auto& turns=course.turns;
    auto turn=std::find_if(turns.begin(),turns.end(),[&](const Course::Turn& t) {return t.s>=station;});
    const auto previous=turn==turns.begin() ? turns.end() : turn-1;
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
    float angle=corner ? turn->angle : 0.f;
    // A sweeping bend's cue lies inside the curve. Hold its arrow until the
    // road straightens, unless the next instruction is already due.
    if (!corner && previous!=turns.end()) {
        const V2 here=course.at(station-4).tangent.xy();
        const V2 ahead=course.at(station+20).tangent.xy();
        const float bend=degrees(std::atan2(cross(here,ahead),dot(here,ahead)));
        if (std::abs(bend)>=4 && bend*previous->angle>0) angle=previous->angle;
    }
    const RGB accent=brake ? RaceRed : RaceYellow;
    raceArrow(c,at+V2{43,33},angle,54,accent);
    const float cueDistance=corner ? distance : angle!=0 ? 0.f : gateDistance;
    if (cueDistance<3) label(c,edge+V2{0,43},"Now",38,RaceWhite,Align::Right,1,Typeface::Emphasis);
    else distanceLabel(c,edge+V2{0,43},cueDistance,46,20,RaceWhite);
    if (corner && !brake && turn+1!=turns.end() && (turn+1)->s-turn->s<=200) {
        label(c,at+V2{78,43},"Then",18,RaceSilver);
        raceArrow(c,at+V2{132,36},(turn+1)->angle,25,RaceSilver);
    } else {
        const auto action=brake ? "Brake" : angle<0 ? "Left" : angle>0 ? "Right" : "Ahead";
        label(c,at+V2{78,43},action,24,accent,Align::Left,1,Typeface::Emphasis);
    }
    label(c,at+V2{Margin,69},gateName,18,RaceSilver);
    if (angle!=0) {
        distanceLabel(c,edge+V2{0,69},gateDistance,20,18,RaceSilver);
    } else if (!stripe) {
        const float remaining=course.laps*course.length()-race.player.distance;
        distanceLabel(c,edge+V2{0,69},remaining,20,18,RaceSilver," left");
    }
}
}

// Runs after the map and speedometer, so one pass fades the whole HUD.
void raceHud(Canvas& c,const Game& game) {
    if (game.screen!=Screen::Drive || !game.city) return;
    const Race& race=game.race;
    const V2 inset{c.width*.05f,c.height*.05f};
    const int index=race.active ? race.course : game.nearbyRace();
    const bool listed=index>=0 && index<int(game.city->courses.size());
    if (!race.active) {
        if (listed) raceEntry(c,game.city->courses[index],inset,game.gamepad);
        return;
    }
    if (!race.tag() && !listed) return;
    const Course* course=race.tag() ? nullptr : &game.city->courses[index];

    const float fade=smooth(race.ready()-.5f,race.ready(),race.elapsed)*(race.finished() ? 1-smooth(0,.33f,race.over) : 1.f);
    if (fade<=0) c.items.clear();
    else {
        if (course) {
            const int lap=std::min(course->laps,int(race.player.splits.size())+1);
            standings(c,game,{c.width-inset.x-StandingsWidth,inset.y},lap,course->laps);
            raceGuidance(c,game,*course,inset,lap);
        } else chaseHud(c,game,inset);
        for (Draw& item:c.items) item.alpha*=fade;
    }
    if (race.finished()) finishBanner(c,race);
    else if (race.intro()) {
        const float t=race.elapsed-race.ready()+Race::Intro;
        raceTitle(c,course ? std::string_view(course->name) : race.mode==Race::Mode::Chase ? "Chase" : "Escape",inset,t);
        c.rect({},{c.width,c.height},0x000000,1-smooth(0,.25f,t));
    } else raceCountdown(c,race,inset.y);
}
} // namespace night

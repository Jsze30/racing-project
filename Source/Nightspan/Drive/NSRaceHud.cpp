#include "NSGame.h"

namespace night {
std::string raceTime(float seconds) {
    const int ticks=int(std::round(clamp(seconds,0.f,1.e6f)*100));
    const auto two=[](int n) {return (n<10 ? "0" : "")+std::to_string(n);};
    return std::to_string(ticks/6000)+":"+two(ticks/100%60)+"."+two(ticks%100);
}

// How far behind another time, or ahead of it.
std::string raceSplit(float seconds) {
    const float gap=std::abs(seconds);
    const std::string text=raceTime(gap);
    return (seconds<0 ? "-" : "+")+text.substr(gap<59.995f ? gap<9.995f ? 3 : 2 : 0);
}

std::string ordinal(int place) {
    constexpr std::string_view endings[]{"th","st","nd","rd"};
    return std::to_string(place)+std::string(endings[place<4 ? place : 0]);
}

// The headline of the finish banner and of the results.
std::string raceResult(const Game& game) {
    const Race& race=game.race;
    if (race.solo()) return raceTime(race.player.finish);
    if (!race.tag()) return ordinal(race.place);
    if (race.endless()) return race.mode==Race::Mode::Chase ? std::to_string(race.caught)+" caught" : raceTime(race.player.finish);
    if (race.mode==Race::Mode::Chase)
        return (race.event ? Room::name(game.room.seat(race.foe)) : "Rival")+(race.tagged ? " tagged" : " escaped");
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
    const float feet=std::max(0.f,metres)/MetersPerFoot;
    if (feet<975) {
        const float step=feet<200 ? 10.f : 50.f;
        return {std::to_string(int(std::round(feet/step)*step)),"ft"};
    }
    const int tenths=int(std::round(metres*10/MetersPerMile));
    return {std::to_string(tenths/10)+"."+std::to_string(tenths%10),"mi"};
}

void distanceLabel(Canvas& c,V2 base,float metres,float size,float unitSize,RGB color) {
    const auto [value,unit]=raceDistance(metres);
    label(c,base,unit,unitSize,RaceSilver,Align::Right);
    figures(c,base-V2{advance(unit,unitSize,Typeface::Label)+.12f*size,0},value,size,color);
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

float easeOut(float t) {
    const float rest=1-sat(t);
    return 1-rest*rest*rest;
}

constexpr float StandingsWidth=264, ClockWidth=184;

RGB splitColor(float seconds) {return seconds<=0 ? RaceMint : RaceRed;}

float standingsWidth(const Race& race) {return race.solo() ? ClockWidth : StandingsWidth;}

// The seconds between the player and whoever is nearest to taking or losing a place, ahead of them or behind.
struct Gap {float seconds=std::numeric_limits<float>::infinity(); bool ahead=false;};

Gap raceGap(const Game& game) {
    const Race& race=game.race;
    Gap gap;
    for (const auto& r:race.rivals) {
        if (!r.racing() || r.progress.finish>0) continue;
        const float lead=race.player.distance-r.progress.distance;
        if ((race.place==1)!=(lead>=0)) continue;
        const float seconds=std::abs(lead)/std::max(15.f,game.player.speed());
        if (seconds<gap.seconds) gap={seconds,lead>=0};
    }
    return gap;
}

// A gap of less than ten seconds, without its minutes.
std::string shortTime(float time,int decimals) {
    const std::string text=raceTime(time);
    return text.substr(text.size()-4,2+decimals);
}

void standings(Canvas& c,const Game& game,const Course& course,V2 at,int lap) {
    const Race& race=game.race;
    const int laps=course.laps;
    // Only four panes can be frosted. Open this one for a split instead of adding another.
    const float open=race.finished() ? 0.f :
        smooth(0,.3f,race.splitTime)*(1-smooth(.9f*Race::Split,Race::Split,race.splitTime));
    const float width=standingsWidth(race);
    c.glass(at,{width,PaneHeight+36*open},18,.76f);
    const V2 edge=at+V2{width-Margin,0};

    if (!race.solo()) {
        // A new place rolls in the way it went, and wears for a moment what it means.
        const Moment& won=game.moments[Moment::Pass],&lost=game.moments[Moment::Passed];
        const bool gained=won.time>lost.time;
        const float since=race.finished() ? 9.f : float(game.seconds-std::max(won.time,lost.time));
        const float roll=1-easeOut(since/.35f);
        figures(c,at+V2{61,67+(gained ? 16 : -16)*roll},std::to_string(race.finished() || !race.called ? race.place : race.called),92,
                mixColor(gained ? RaceMint : RaceRed,RaceYellow,smooth(.7f,1.3f,since)),1-roll);
        label(c,at+V2{63,67},"/"+std::to_string(race.field()),28,RaceSilver,Align::Left,1,Typeface::Emphasis);
    }
    // On the last few hundred metres of a close race the gap is all that counts.
    const float left=course.length()*laps-race.player.distance;
    const Gap gap=raceGap(game);
    const float close=race.finished() || left>450 ? 0.f : smooth(1.5f,1.1f,gap.seconds)*smooth(450,400,left);
    // A single lap needs no count, so the clock takes the middle while nothing stands below it.
    const float down=laps>1 ? 0.f : 15*smooth(0,.3f,race.elapsed)*(1-close);
    figures(c,edge+V2{0,43+down},raceTime(race.finished() ? race.player.finish : race.elapsed),46,RaceWhite);
    if (race.elapsed<0) {
        label(c,edge+V2{0,68},game.gamepad ? "Menu   Race" : "Esc   Race menu",18,RaceSilver,Align::Right);
    } else {
        const RGB tone=gap.ahead ? RaceMint : RaceRed;
        if (close>0) {
            label(c,edge+V2{0,68},gap.ahead ? "ahead" : "behind",18,tone,Align::Right,close);
            figures(c,edge+V2{-5-advance(gap.ahead ? "ahead" : "behind",18,Typeface::Label),68},shortTime(gap.seconds,1),22,tone,close);
        }
        if (close<1 && laps>1) {
            const float edgeOfLap=figures(c,edge+V2{0,68},std::to_string(lap)+"/"+std::to_string(laps),22,RaceWhite,1-close);
            label(c,{edgeOfLap-7,at.y+68},"Lap",18,RaceSilver,Align::Right,1-close);
        }
    }

    const float alpha=smooth(.6f,1,open);
    if (alpha<=0) return;
    const auto& split=game.moments[Moment::Split];
    const bool compared=split.time>game.seconds-Race::Split, lapped=race.player.next==0;
    if (compared) figures(c,edge+V2{0,103},raceSplit(split.value),28,splitColor(split.value),alpha);
    if (!lapped || race.player.splits.empty()) return;
    const std::string time=raceTime(race.player.splits.back());
    if (compared) label(c,at+V2{Margin,103},time,20,RaceWhite,Align::Left,alpha,Typeface::Emphasis);
    else {
        label(c,at+V2{Margin,103},"Lap "+std::to_string(race.player.splits.size()),20,RaceMint,
              Align::Left,alpha,Typeface::Emphasis);
        figures(c,edge+V2{0,103},time,28,RaceMint,alpha);
    }
}

// Phosphor ArrowUp Bold, rotated into the screen-space bearing.
void straightArrow(Canvas& c,V2 centre,V2 forward,float size,RGB color) {
    const V2 shaft=forward*(88*size/256);
    const V2 tip=centre+shaft;
    c.line(centre-shaft,tip,size*.1f,color);
    c.line(tip,tip+(right(forward)-forward)*(72*size/256),size*.1f,color);
    c.line(tip,tip-(right(forward)+forward)*(72*size/256),size*.1f,color);
}

// The road as seen from above: in at the bottom, out at the angle of the turn.
// A fast bend is drawn as a wide curve, a junction as a tight one.
void raceArrow(Canvas& c,V2 centre,float angle,float speed,float size,RGB color) {
    const float turn=radians(clamp(std::abs(angle),40.f,180.f)), side=angle<0 ? -1.f : 1.f;
    const float radius=std::max(lerp(.1f,.42f,smooth(12,40,speed)),.23f*smooth(radians(110),Pi,turn));
    constexpr int Steps=12;
    std::array<V2,Steps+5> path;
    path[0]={0,.36f};
    for (int i=0;i<=Steps;++i) {
        const float a=turn*i/Steps;
        path[i+1]={side*radius*(1-std::cos(a)),-radius*std::sin(a)};
    }
    const V2 out{side*std::sin(turn),-std::cos(turn)}, tip=path[Steps+1]+out*.36f;
    path[Steps+2]=tip;
    path[Steps+3]=tip+(right(out)-out)*.25f;
    path[Steps+4]=tip-(right(out)+out)*.25f;
    V2 low=path[0],high=low;
    for (V2 p:path) {
        low={std::min(low.x,p.x),std::min(low.y,p.y)};
        high={std::max(high.x,p.x),std::max(high.y,p.y)};
    }
    const V2 extent=high-low;
    const float scale=.84f*size/std::max(extent.x,extent.y);
    for (V2& p:path) p=centre+(p-(low+high)*.5f)*scale;
    for (int i=0;i<=Steps+1;++i) c.line(path[i],path[i+1],size*.12f,color);
    for (int i:{3,4}) c.line(path[Steps+2],path[Steps+i],size*.12f,color);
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

float fitWidth(std::string_view text,float size,float width) {
    return std::min(size,width/std::max(1.f,1.06f*advance(text,1,Typeface::Display)));
}

// Counts down to the moment the player may go.
void raceCountdown(Canvas& c,const Race& race,float top) {
    const float after=race.elapsed-race.launch(), t=after<0 ? after/race.beat() : after;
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

// Called once over the road, where the countdown stood.
void raceCall(Canvas& c,std::string_view text,float t,float top) {
    if (t<0 || t>2.2f) return;
    const float leave=smooth(1.8f,2.2f,t);
    poster(c,{c.width*.5f,top+60+28*(1-easeOut(t/.32f))-14*leave},text,84,RaceWhite,Align::Center,smooth(0,.12f,t)*(1-leave));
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

constexpr float CloseFinish=.5f; // Seconds. A gap below that says more than the race time.

// The gap to the next driver across the line for a winner, else to the one just ahead. Infinite until there is one.
float finishGap(const Race& race) {
    float gap=std::numeric_limits<float>::infinity();
    for (const auto& r:race.rivals) {
        const float behind=r.progress.finish-race.player.finish;
        if (r.progress.finish>0 && (behind>=0)==(race.place==1)) gap=std::min(gap,std::abs(behind));
    }
    return gap;
}

void finishBanner(Canvas& c,const Game& game) {
    const Race& race=game.race;
    const float t=race.over, leave=smooth(Race::Results-.45f,Race::Results-.1f,t);
    if (leave>=1) return;
    const std::string result=raceResult(game);
    const float size=race.tag() ? fitWidth(result,120,c.width*.86f) : race.solo() ? 160 : 200;
    const float top=c.height*.12f-18*leave;
    const auto rise=[&](float start){return 34*(1-easeOut((t-start)/.5f));};
    poster(c,{c.width*.5f,top+rise(.05f)},result,size,race.won() ? RaceYellow : RaceWhite,Align::Center,
           smooth(.05f,.3f,t)*(1-leave));
    if (race.tag() || (race.solo() && race.best<=0)) return;
    const float gap=finishGap(race),since=race.elapsed-race.player.finish,best=race.player.finish-race.best;
    const bool close=gap<CloseFinish;
    // The winner's gap is only known once the next one is home. Wait for it as long as it can still be close.
    const float settled=close || race.place>1 ? 1.f : smooth(CloseFinish,CloseFinish+.05f,since+raceGap(game).seconds);
    if (settled<=0) return;
    const std::string line=race.solo() ? raceSplit(best) : !close ? raceTime(race.player.finish) :
        race.place==1 ? "Won by "+shortTime(gap,2) : shortTime(gap,2)+" behind "+ordinal(race.place-1);
    // The world runs slower than the banner, so count a gap in the world's time from the moment it is known.
    const float shown=std::min(t-.2f,close && race.place==1 ? 2*(since-gap) : t);
    poster(c,{c.width*.5f,top+size*.92f+34*(1-easeOut(shown/.5f))},line,52,race.solo() ? splitColor(best) : RaceWhite,Align::Center,
           smooth(0,.25f,shown)*settled*(1-leave));
}

void chaseHud(Canvas& c,const Game& game,V2 inset) {
    const Race& race=game.race;
    const bool chase=race.mode==Race::Mode::Chase;
    const RGB accent=chase ? RaceYellow : RaceRed;
    const V3 gap=race.rivals[race.foe].car.p-game.player.p;
    const V2 local=unit(rotate(gap.xy(),-game.player.yaw),{1,0});
    constexpr float width=236, clockWidth=160;
    c.glass(inset,{width,PaneHeight},18,.76f);
    straightArrow(c,inset+V2{44,42},{local.y,-local.x},60,accent);
    distanceLabel(c,inset+V2{width-Margin,45},len(gap),56,22,RaceWhite);
    const std::string mode=chase ? "Chase" : "Escape";
    label(c,inset+V2{width-Margin,69},race.event ? mode+" "+Room::name(game.room.seat(race.foe)) : !race.endless() ? "1v1 "+mode : race.slipping<0 ? "Rival escaped" :
              chase ? std::to_string(race.caught)+" caught" : std::to_string(race.pack)+(race.pack>1 ? " hunters" : " hunter"),18,
          chase && race.endless() && race.best>0 && float(race.caught)>race.best ? RaceMint : accent,Align::Right,1,Typeface::Emphasis);

    // While the player runs alone, the clock counts down the hunter instead.
    const bool alone=!chase && race.elapsed<race.headStart() && !race.finished();
    const bool lasting=!chase && !alone && race.endless(); // Counts up.
    const bool idle=lasting && !race.ending() && len2(game.player.velocity.xy())<Race::Idle*Race::Idle;
    const float remaining=alone ? race.headStart()-std::max(0.f,race.elapsed) : lasting ? race.lasted() : std::max(0.f,race.limit()-race.clock());
    const V2 clock{c.width-inset.x-clockWidth,inset.y};
    c.glass(clock,{clockWidth,PaneHeight},18,.76f);
    const std::string time=raceTime(lasting ? std::floor(remaining) : std::ceil(remaining));
    const V2 edge=clock+V2{clockWidth-Margin,0};
    figures(c,edge+V2{0,45},std::string_view(time).substr(0,time.size()-3),56,
            alone ? RaceYellow : lasting ? (race.best>0 && remaining>race.best ? RaceMint : RaceWhite) : remaining<=10 ? RaceRed : RaceWhite);
    // For two seconds, what the last catch was worth.
    const bool gained=!race.finished() && std::any_of(race.rivals.begin(),race.rivals.end(),[&](const Race::Rival& r) {
        return race.endless() && r.progress.finish>0 && race.clock()<r.progress.finish+2;
    });
    label(c,edge+V2{0,69},alone ? (race.event ? "Hunt starts in" : "Rival starts in") : idle ? "Keep moving" : lasting ? "Time" : gained ? "+"+std::to_string(int(Race::Reward))+" s" : "Time left",18,
          gained ? RaceMint : RaceSilver,Align::Right);
}

// The next turn to steer for, or nothing while the road just goes on.
struct Cue {
    float distance=0,angle=0,speed=0; // Road metres to the turn, its signed degrees and its speed.
    bool due=false;
};

Cue nextTurn(const Game& game,const Course& course,float station,bool finalLap,const Cue& shown) {
    const auto& turns=course.turns;
    const float reach=std::max(180.f,5.5f*game.player.speed());
    const auto turn=std::find_if(turns.begin(),turns.end(),[&](const auto& t) {return t.s>=station;});
    const bool again=turn==turns.end() && !finalLap && !turns.empty();
    if (turn!=turns.end() || again) {
        const auto& next=again ? turns.front() : *turn;
        const float distance=next.s+(again ? course.length() : 0.f)-station;
        // Slowing down for a turn must not take its call away again.
        const bool same=std::abs(shown.distance-distance)<30;
        if (distance<=reach+(same ? 100.f : 0.f))
            return {distance,next.angle,next.speed,true};
    }
    // A long bend keeps its call until the road straightens, unless the next one or the finish is due.
    if (turn!=turns.begin() && !(finalLap && course.length()-station<=reach)) {
        const auto& last=*(turn-1);
        const V2 here=course.at(station-4).tangent.xy(),ahead=course.at(station+20).tangent.xy();
        const float bend=degrees(std::atan2(cross(here,ahead),dot(here,ahead)));
        if (std::abs(bend)>=(shown.due ? 2.f : 4.f) && bend*last.angle>0) return {0,last.angle,last.speed,true};
    }
    return {};
}

// Narrow enough for the standings to fit between it and the cockpit mirror.
constexpr float CueWidth=216;

void raceWarning(Canvas& c,const Game& game,V2 at) {
    const Race& race=game.race;
    const float middle=at.x+.5f*CueWidth;
    label(c,{middle,at.y+40},race.offCourse ? "Off course" : "Reset vehicle",
          32,RaceRed,Align::Center,1,Typeface::Display);
    label(c,{middle,at.y+64},game.gamepad ? "Hold D-pad left to reset" : "Hold Backspace to reset",18,RaceWhite,Align::Center);
    if (game.resetTime>0 && !game.needResetRelease)
        c.rect(at+V2{Margin,74},{(CueWidth-2*Margin)*sat(game.resetTime),3},RaceYellow);
}

void gateSign(Canvas& c,V2 centre) {
    c.rect(centre-V2{27,22},{54,11},RaceYellow);
    for (const float x:{-27.f,22.f}) c.rect(centre+V2{x,-22},{5,46},RaceYellow);
}

void stripeFlag(Canvas& c,V2 centre) {
    constexpr float cell=11;
    const V2 corner=centre-V2{24,24};
    c.rect(corner,{4,48},RaceWhite);
    for (int i=0;i<12;++i)
        if ((i/4+i%4)%2==0) c.rect(corner+V2{4+i%4*cell,i/4*cell},{cell,cell},RaceWhite);
}

// One thing at a time: a warning, the next turn, or the way to the next gate.
void raceGuidance(Canvas& c,const Game& game,const Course& course,V2 at,int lap) {
    static Cue cue;
    const Race& race=game.race;
    c.glass(at,{CueWidth,PaneHeight},18,.76f);
    if (race.offCourse || (game.resetTime>0 && !game.needResetRelease)) return raceWarning(c,game,at);

    // Splits advance only at a validated stripe. Keep the negative grid offset.
    const float station=race.player.distance-(lap-1)*course.length();
    cue=nextTurn(game,course,station,lap==course.laps,cue);
    const V2 sign=at+V2{52,PaneHeight*.5f}, edge=at+V2{CueWidth-Margin,61};
    if (cue.due) {
        raceArrow(c,sign,cue.angle,cue.speed,76,RaceYellow);
        if (cue.distance<3) label(c,edge,"Now",50,RaceWhite,Align::Right,1,Typeface::Emphasis);
        else distanceLabel(c,edge,cue.distance,56,22,RaceWhite);
        return;
    }
    const int gate=std::max(0,race.player.next);
    const bool stripe=race.finished() || gate+1>=int(course.checkpoints.size());
    if (stripe) stripeFlag(c,sign);
    else gateSign(c,sign);
    distanceLabel(c,edge,(stripe ? course.length() : course.checkpoints[gate])-station,56,22,RaceWhite);
}
}

// A name for each friend and an arrow to them: down onto their car, or from the edge of the view toward it.
void friendTags(Canvas& c,const Game& game) {
    // The countdown has the view to itself. The names come as it goes.
    const float fade=game.race.active ? smooth(.9f,1.2f,game.race.elapsed-game.race.launch()) : 1.f;
    if (!game.race.company || game.race.finished() || fade<=0) return;
    constexpr auto face=Typeface::Emphasis;
    constexpr float size=17, row=19, nib=9, gap=12;
    const Lens lens=game.camera();
    const Frame eye=pose(lens.p,lens.yaw,lens.pitch,lens.roll);
    // The host widens the view the same way on narrow windows.
    const float aspect=c.width/c.height, scale=.5f*c.width/(std::tan(.5f*radians(lens.fov))*std::max(1.25f,aspect));
    const V2 middle{.5f*c.width,.5f*c.height};
    // One width for every distance, so a name stays put while the figures change.
    const V2 half{.5f*advance("Player 8   888 ft",size,face),.5f*row}, stem=half+V2{nib+4,nib+4}, around=stem+V2{nib,nib};

    // How far from the middle a name can go: to the margins and every pane.
    // Panes fill the corners. One that comes close to the middle closes that side for its whole width.
    const float side=.9f*middle.x-around.x, full=.9f*middle.y-around.y;
    float above=full, open=full;
    std::vector<V2> corners;
    for (const Draw& item:c.items) if (item.kind==Glyph::Glass) {
        const V2 centre=item.a+item.b*.5f-middle, reach=item.b*.5f+around+V2{gap,gap};
        const V2 corner{std::copysign(std::abs(centre.x)-reach.x,centre.x),std::copysign(std::abs(centre.y)-reach.y,centre.y)};
        if (std::abs(centre.x)-reach.x>40) corners.push_back(corner);
        else if (centre.y<0) above=std::min(above,-corner.y);
        else open=std::min(open,corner.y);
    }
    // Notices come and go at the bottom, so the names there glide out of the way.
    // After a jump or a break they start at their places.
    static float raised=0, before=0;
    static std::uint8_t cuts=0;
    const float since=game.uiTime-std::exchange(before,game.uiTime);
    const bool anew=std::exchange(cuts,game.room.cuts)!=game.room.cuts || since>.1f;
    const float ease=anew ? 1.f : 1-std::exp(-10*std::max(0.f,since));
    raised=lerp(raised,full-open,ease);
    const float below=full-raised;
    const auto limit=[&](V2 d) {
        const auto until=[](float distance,float speed) {return speed>0 ? distance/speed : 1.e9f;};
        float t=std::min({until(side,std::abs(d.x)),until(above,-d.y),until(below,d.y)});
        for (V2 corner:corners) if (d.x*corner.x>0 && d.y*corner.y>0) t=std::min(t,std::max(corner.x/d.x,corner.y/d.y));
        return t;
    };
    const auto held=[&](V2 at) {return at*std::min(1.f,limit(at));};

    struct Tag {float distance=std::numeric_limits<float>::infinity(),alpha=1; V2 at,aim;};
    std::array<Tag,Room::Seats> tags;
    for (int i=0;i<game.race.company;++i) {
        if (!game.race.rivals[i].person()) continue;
        const Vehicle car=game.visibleRival(i);
        const Spec& shape=spec(car.model);
        const V3 ray=car.body().point({0,0,(shape.bike ? shape.eye.z+.16f : shape.height)+.25f})-eye.origin;
        const float depth=dot(ray,eye.x), distance=len(car.p-game.player.p);
        if (!game.friendArrows && (depth<2.f || distance>170.f)) continue;
        // Behind the view the arrow goes on round the edge, down to the middle for a car straight behind.
        const V2 aim=V2{dot(ray,eye.y),-dot(ray,eye.z)-std::min(0.f,depth)}*(scale/std::max(.01f,depth));
        const V2 rest=aim-V2{0,stem.y+nib}, at=held(rest);
        // Without its arrow a name leaves the view with the car.
        tags[game.room.seat(i)]={distance,fade*(game.friendArrows ? 1.f : smooth(170.f,80.f,distance)*smooth(1.f,1.2f,limit(rest))),
                                 at,aim};
    }

    // Names that would cross step up, or down where a pane is above, the nearest friend's last. They glide, so nothing jumps.
    static std::array<int,Room::Seats> order{0,1,2,3,4,5,6,7};
    static std::array<V2,Room::Seats> shift{}; // How far the arrow is in front of the name, and how far the name has stepped.
    for (int i=1;i<Room::Seats;++i)
        for (int j=i;j>0 && tags[order[j]].distance<.85f*tags[order[j-1]].distance;--j) std::swap(order[j],order[j-1]);
    struct Place {V2 at; float top,bottom;};
    std::vector<Place> taken;
    for (const int seat:order) {
        const Tag& tag=tags[seat];
        if (!std::isfinite(tag.distance)) continue;
        // The arrow is on the side of the name that faces the friend, or in front of a name that made room.
        const V2 toward=unit(tag.aim-tag.at,{0,1});
        const V2 facing=toward*std::min(stem.x/std::max(.001f,std::abs(toward.x)),stem.y/std::max(.001f,std::abs(toward.y)));
        Place place{tag.at,std::min(-half.y,facing.y-nib),std::max(half.y,facing.y+nib)};
        bool moved=false,up=true;
        for (std::size_t i=0;i<taken.size();++i) {
            const Place& other=taken[i];
            const float y=place.at.y-other.at.y;
            if (std::abs(place.at.x-other.at.x)>=2*around.x || y+place.bottom<other.top+.5f || y+place.top>other.bottom-.5f) continue;
            place={{tag.at.x,other.at.y+(up ? other.top-half.y : other.bottom+half.y)},-half.y,half.y};
            if (up && limit(place.at)<1) {
                place.at=tag.at;
                up=false;
            }
            moved=true;
            i=std::size_t(-1);
        }
        taken.push_back(place);
        shift[seat]=lerp(shift[seat],V2{moved ? 1.f : 0.f,place.at.y-tag.at.y},ease);
        const V2 name=held(tag.at+V2{0,shift[seat].y}), text=middle+name-V2{0,.54f*size};
        const RGB color=Room::colors[seat];
        if (!game.friendArrows) {
            poster(c,text,Room::name(seat),size,color,Align::Center,tag.alpha,face);
            continue;
        }
        const Distance far=raceDistance(tag.distance);
        poster(c,text-V2{half.x,0},Room::name(seat)+"   "+far.value+" "+std::string(far.unit),size,color,Align::Left,tag.alpha,face);
        const V2 centre=lerp(tag.at+facing,name-V2{stem.x,0},shift[seat].x);
        const V2 way=unit(lerp(toward,unit(tag.aim-centre,toward),shift[seat].x),toward), wing=night::right(way)*7, p=middle+centre;
        const std::array<V2,4> head{p+way*nib,p-way*7+wing,p-way*3.5f,p-way*7-wing};
        // Lines give the edges the feather that triangles lack.
        for (const auto [edge,ink]:{std::pair{5.f,RaceInk},std::pair{1.5f,color}}) {
            c.tri(head[0],head[1],head[2],ink,tag.alpha);
            c.tri(head[0],head[2],head[3],ink,tag.alpha);
            for (int k=0;k<4;++k) c.line(head[k],head[(k+1)%4],edge,ink,tag.alpha);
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
            // The cockpit mirror hangs right of the middle. Keep both panes to its left.
            const bool mirror=game.shownView()==View::Cockpit && !spec(game.player.model).bike;
            const float side=mirror ? inset.x+CueWidth+12 : c.width-inset.x-standingsWidth(race);
            raceGuidance(c,game,*course,inset,lap);
            standings(c,game,*course,{side,inset.y},lap);
        } else chaseHud(c,game,inset);
        for (Draw& item:c.items) item.alpha*=fade;
    }
    if (race.finished()) finishBanner(c,game);
    else if (race.intro()) {
        const float t=race.elapsed-race.ready()+Race::Intro;
        raceTitle(c,course ? std::string_view(course->name) : race.mode==Race::Mode::Chase ? "Chase" : "Escape",inset,t);
        c.rect({},{c.width,c.height},0x000000,1-smooth(0,.25f,t));
    } else {
        raceCountdown(c,race,inset.y);
        // Between the two panes, or below them where they stand closer together.
        const bool room=game.shownView()!=View::Cockpit && c.width>2*(inset.x+StandingsWidth)+300;
        raceCall(c,"Final lap",float(game.seconds-game.moments[Moment::FinalLap].time),inset.y+(room ? 0 : 48));
    }
}
} // namespace night

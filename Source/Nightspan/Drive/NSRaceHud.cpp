#include "NSGame.h"

namespace night {
namespace {
int hundredths(float seconds) {return int(std::round(clamp(seconds,0.f,1.e6f)*100));}

std::string clockText(int ticks) {
    const auto two=[](int n) {return (n<10 ? "0" : "")+std::to_string(n);};
    return std::to_string(ticks/6000)+":"+two(ticks/100%60)+"."+two(ticks%100);
}

std::string splitText(int ticks,bool negative) {
    const std::string text=clockText(ticks);
    return (negative ? "-" : "+")+text.substr(ticks<6000 ? ticks<1000 ? 3 : 2 : 0);
}
} // namespace

std::string raceTime(float seconds) {return clockText(hundredths(seconds));}

// How far behind another time, or ahead of it.
std::string raceSplit(float seconds) {
    return splitText(hundredths(std::abs(seconds)),seconds<0);
}

// Subtract the displayed hundredths, but keep the actual order in a photo finish.
std::string raceSplit(float finish,float reference) {
    const int gap=hundredths(finish)-hundredths(reference);
    return splitText(std::abs(gap),finish<reference);
}

// The next place up, or the runner-up for a winner. Zero until they finish.
float nearestFinish(const Race& race) {
    float nearest=0;
    for (const auto& r:race.rivals) {
        const float time=r.progress.finish;
        if (race.place==1) {
            if (time>=race.player.finish && (!nearest || time<nearest)) nearest=time;
        } else if (time<race.player.finish) nearest=std::max(nearest,time);
    }
    return nearest;
}

std::string ordinal(int place) {
    constexpr std::string_view endings[]{"th","st","nd","rd"};
    return std::to_string(place)+std::string(endings[place<4 ? place : 0]);
}

// What the race came to, in one or two words.
std::string raceResult(const Game& game) {
    const Race& race=game.race;
    if (race.solo()) return raceTime(race.player.finish);
    if (race.craft && race.tagged) return game.pilot.active ? "Shot down" : "Tagged";
    if (!race.tag()) return ordinal(race.place);
    const bool chase=race.mode==Race::Mode::Chase;
    if (chase && race.endless()) return std::to_string(race.caught)+" caught";
    if (const int free=std::popcount(unsigned(game.room.event.runners&~game.room.event.caught));chase && !race.tagged && race.event && free>1)
        return std::to_string(free)+" escaped";
    if (chase && !race.tagged) return (race.event ? game.room.name(game.room.seat(race.foe)) : "Rival")+" escaped";
    return race.tagged ? "Caught" : "Escaped";
}

// A solid plate for results and player tags.
void plate(Canvas& c,V2 at,V2 size,RGB color,float alpha=1) {
    const V2 lean{.16f*size.y,0}, a=at+lean, b=a+V2{size.x,0}, d=at+V2{0,size.y}-lean, e=d+V2{size.x,0};
    c.tri(a,b,e,color,alpha);
    c.tri(a,e,d,color,alpha);
    // Lines give the slanted ends the feather that triangles lack.
    const V2 cap=unit(d-a)*.75f;
    c.line(a+cap,d-cap,1.5f,color,alpha);
    c.line(b+cap,e-cap,1.5f,color,alpha);
}

namespace {
constexpr RGB RaceInk=0x0d1219, RaceWhite=0xf8fbff, RaceSilver=0xccd4de, RaceYellow=0xffdc58;
constexpr RGB RaceMint=0x8cf4ec, RaceRed=0xff856e;
constexpr float PaneHeight=84, Margin=18;
constexpr float MarkFrom=25; // Nearer than this one sees the rival well enough.
#include "NSGlyphs.inl"

float advance(std::string_view text,float size,Typeface face) {
    int units=0;
    for (const unsigned char ch:text) if ((ch&0xc0)!=0x80) units+=ch<127 ? GlyphAdvance[int(face)][ch-32] : 800;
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
Distance raceDistance(float metres,float fine=200) {
    const float feet=std::max(0.f,metres)/MetersPerFoot;
    if (feet<975) {
        const float step=feet<fine ? 10.f : 50.f;
        return {std::to_string(int(std::round(feet/step)*step)),"ft"};
    }
    const int tenths=int(std::round(metres*10/MetersPerMile));
    return {std::to_string(tenths/10)+"."+std::to_string(tenths%10),"mi"};
}

void distanceLabel(Canvas& c,V2 base,float metres,float size,float unitSize,RGB color,RGB unitColor=RaceSilver,float fine=200) {
    const auto [value,unit]=raceDistance(metres,fine);
    label(c,base,unit,unitSize,unitColor,Align::Right);
    figures(c,base-V2{advance(unit,unitSize,Typeface::Label)+.12f*size,0},value,size,color);
}

void padEntry(Canvas& c,std::string_view name,std::string_view detail,std::string_view action,V2 at,const Game& game) {
    c.glass(at,{350,PaneHeight},18,.76f);
    label(c,at+V2{Margin,38},name,30,RaceWhite,Align::Left,1,Typeface::Display);
    label(c,at+V2{Margin,68},detail,18,RaceSilver);
    const auto select=game.key(Action::Confirm,Keys::Menu);
    // A nearby start or garage must not advertise the button currently used to join a friend.
    if (game.gamepad && select==game.key(Action::JoinEvent) && !game.awaiting()) {
        const auto call=game.invitation();
        if (call && !call->joined && (!call->running || call->wait>0)) return;
    }
    label(c,at+V2{350-Margin,68},std::string(select)+"   "+std::string(action),18,RaceYellow,
          Align::Right,1,Typeface::Emphasis);
}

void raceEntry(Canvas& c,const Course& course,V2 at,const Game& game) {
    if (course.pursuit>0) {
        padEntry(c,course.name,game.pilot.active ? "Shoot down" : "Intercept","Enter chase",at,game);
        c.offer(Action::EnterRace,-1,"Chase",{},true);
        return;
    }
    const auto [length,unit]=raceDistance(course.length()*course.laps);
    padEntry(c,course.name,length+" "+std::string(unit)+"   /   "+std::to_string(course.laps)+
             (course.laps==1 ? " lap" : " laps"),"Enter race",at,game);
    c.offer(Action::EnterRace,-1,"Race",{},true);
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
    figures(c,edge+V2{0,43+down},raceTime(race.time()),46,RaceWhite);
    if (race.elapsed<0) {
        label(c,edge+V2{0,68},std::string(game.key(Action::Pause))+(game.gamepad ? "   Race" : "   Race menu"),18,RaceSilver,Align::Right);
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
    if (const auto& cut=game.moments[Moment::Cut]; cut.time>game.seconds-Race::Split) {
        label(c,at+V2{Margin,103},"Cut",20,RaceWhite,Align::Left,alpha,Typeface::Emphasis);
        figures(c,edge+V2{0,103},raceSplit(cut.value),28,RaceRed,alpha);
        return;
    }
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

float fitWidth(std::string_view text,float size,float width) {
    return std::min(size,width/std::max(1.f,1.06f*advance(text,1,Typeface::Display)));
}

// A close shadow keeps white letters readable against the sky and track lights.
void call(Canvas& c,V2 at,std::string_view text,float size,float alpha,Align align=Align::Center) {
    const V2 base=at+V2{0,.27f*size};
    for (V2 offset:{V2{-1,1},V2{1,1},V2{0,-1},V2{0,2}})
        label(c,base+offset,text,size,RaceInk,align,.32f*alpha,Typeface::Display);
    label(c,base,text,size,RaceWhite,align,alpha,Typeface::Display);
}

// Counts down to the moment the player may go.
void raceCountdown(Canvas& c,const Race& race,V2 centre) {
    const float after=race.elapsed-race.launch(), t=after<0 ? after/race.beat() : after;
    if (t<-std::max(3.f,race.launch()) || t>=.9f) return;
    const bool go=t>=0;
    const int count=int(std::ceil(-t));
    const float beat=go ? t : float(count)+t;
    const float leave=go ? smooth(.55f,.9f,beat) : smooth(.84f,1,beat);
    call(c,centre,go ? "GO" : std::to_string(count),96,smooth(0,.08f,beat+.06f)*(1-leave));
}

// The event's name over the grid, clear of the HUD that follows it.
void raceTitle(Canvas& c,std::string_view name,V2 inset,float t) {
    constexpr float in=.3f, out=Race::Intro-.9f;
    if (t<in || t>out+.35f) return;
    const float size=fitWidth(name,60,c.width-2*inset.x);
    const float alpha=smooth(in,in+.5f,t)*(1-smooth(out,out+.35f,t));
    call(c,{inset.x,c.height-inset.y-.5f*size},name,size,alpha,Align::Left);
}

constexpr float CloseFinish=.5f; // Seconds. A gap below that says more than the race time.

void chaseHud(Canvas& c,const Game& game,V2 inset) {
    const Race& race=game.race;
    const bool chase=race.mode==Race::Mode::Chase;
    const bool target=race.chaseTarget();
    const bool directions=target && game.hud && race.elapsed>=race.launch();
    constexpr float clockWidth=160;
    // While the player runs alone, the clock counts down the hunter instead.
    const bool alone=!chase && race.elapsed<race.headStart() && !race.finished();
    const int seat=race.event && race.foe>=0 && race.foe<race.company ? game.room.seat(race.foe) : -1;
    const std::string line=seat>=0 ? "Chase "+std::string(game.room.name(seat)) : !race.endless() ? "1v1 Chase" : race.slipping<0 ? "Rival escaped" :
        std::to_string(race.caught)+" caught";
    const bool record=race.endless() && race.best>0 && float(race.caught)>race.best;
    const RGB runner=seat>=0 ? Room::colors[seat] : record ? RaceMint : RaceYellow;
    const Navigation& nav=race.chaseNav;
    if (directions && !nav.route.line.empty() && (nav.turnAngle!=0 || nav.remaining>=3.f)) {
        guidance(c,nav,inset,line,runner);
    } else if (directions || (chase && !target)) {
        // No road to follow. The tag still points to a live runner, even off the streets.
        c.glass(inset,{advance(line,18,Typeface::Emphasis)+2*Margin,42},14,.76f);
        label(c,inset+V2{Margin,26},line,18,runner,Align::Left,1,Typeface::Emphasis);
    } else if (chase) {
        // On the grid or with instruments hidden there is no runner tag.
        const V3 gap=race.rivals[race.foe].car.p-game.player.p;
        const V2 local=unit(rotate(gap.xy(),-game.player.yaw),{1,0});
        constexpr float width=236;
        c.glass(inset,{width,PaneHeight},18,.76f);
        straightArrow(c,inset+V2{44,42},{local.y,-local.x},60,RaceYellow);
        distanceLabel(c,inset+V2{width-Margin,45},len(gap),56,22,RaceWhite,RaceSilver,1000);
        label(c,inset+V2{width-Margin,69},line,std::min(18.f,(width-Margin-78)/advance(line,1,Typeface::Emphasis)),
              record ? RaceMint : RaceYellow,Align::Right,1,Typeface::Emphasis);
    }

    const bool lasting=!chase && !alone && race.endless(); // Counts up.
    const bool idle=lasting && !race.ending() && len2(game.player.velocity.xy())<Race::Idle*Race::Idle;
    const float remaining=alone ? race.headStart()-std::max(0.f,race.elapsed) : lasting ? race.lasted() : std::max(0.f,race.limit()-race.clock());
    const V2 clock{c.width-inset.x-clockWidth,inset.y};
    c.glass(clock,{clockWidth,PaneHeight},18,.76f);
    // A hunter who waits for the player is a step ahead of the clock, which must not show a second more.
    const std::string time=raceTime(lasting ? std::floor(remaining) : std::ceil(remaining-.02f));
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
    label(c,{middle,at.y+64},"Hold "+std::string(game.key(Action::Reset,Keys::Road))+" to reset",18,RaceWhite,Align::Center);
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

// The result on a band that sweeps in over the world, then folds into the head of the results.
// Their pane hangs from it by the given height. Returns the lower edge of the band.
float raceBand(Canvas& c,const Game& game,V2 head,float pane) {
    const Race& race=game.race;
    // The type hands over to its small size before the band closes in on it.
    const float t=race.over, small=smooth(0,.09f,t-Race::Results), fold=smooth(.05f,.42f,t-Race::Results);
    // After a catch the view belongs to the two vehicles until time runs almost as usual again.
    const float seen=t-(race.tagged ? .85f : 0.f);
    const auto away=[&](float start) {const float rest=1-sat((seen-start)/.55f); return rest*rest*rest*rest;};
    const RGB ground=race.won() ? RaceYellow : RaceInk, ink=race.won() ? RaceInk : RaceWhite;
    const std::string result=raceResult(game);
    // Keep the time from the craft HUD as it moves into the banner.
    // Road races count up. Time trials compare with the previous best.
    const float roll=race.craft ? 1.f : easeOut((seen-.2f)/.5f);
    const std::string time=!race.solo() ? raceTime(race.player.finish*roll) : race.best>0 ? raceSplit(race.player.finish,race.best) : "";
    const float from=head.x+22, end=.485f*64*float(time.size());
    // Only words reach below the line.
    const float size=fitWidth(result,race.tag() ? 168 : 210,c.width-from-end-100), drop=(race.tag() ? .21f : .27f)*size;
    const V2 wide{std::max(.64f*c.width,from+advance(result,size,Typeface::Display)+end+70),150}, narrow{head.x+RaceWidth+10,ResultHead};
    const V2 extent=lerp(wide,narrow,fold);
    const float top=lerp((race.tagged ? .16f : .3f)*c.height,head.y,fold), low=top+extent.y;
    const float left=-(wide.x+wide.y)*away(.05f);

    c.rect({},{c.width,c.height},0x000000,.32f*(1-away(.05f))*(1-fold));
    // A gap that says more than the time follows on a step of its own.
    const float other=nearestFinish(race),gap=std::abs(other-race.player.finish);
    if (!race.tag() && !race.solo() && other>0 && gap<CloseFinish) {
        const std::string margin=raceSplit(race.player.finish,other).substr(1);
        const std::string line=hundredths(other)==hundredths(race.player.finish) ? "Photo finish" :
            race.place==1 ? "Won by "+margin : margin+" behind "+ordinal(race.place-1);
        // The world runs slower than the band, so count a gap in the world's time from the moment it is known.
        const float shown=std::min(t-.45f,race.place==1 ? 2*(race.elapsed-race.player.finish-gap) : t);
        const float width=from+advance(line,34,Typeface::Display)+34;
        const float x=-(width+60)*(1-easeOut(shown/.4f)*(1-smooth(0,.4f,fold)));
        plate(c,{x-60,low},{width+60,54},race.won() ? RaceInk : RaceWhite);
        label(c,{x+from,low+36},line,34,race.won() ? RaceWhite : RaceInk,Align::Left,1,Typeface::Display);
    }
    if (pane>0) c.glass({head.x,top},{RaceWidth,extent.y+pane},23,.78f);
    plate(c,{left-extent.y,top},extent+V2{extent.y,0},ground);
    const float large=1-small, middle=top+.5f*extent.y;
    if (large>0) {
        label(c,{left+from-240*away(.16f),middle+drop},result,size,ink,Align::Left,large,Typeface::Display); // A moment behind the band.
        figures(c,{left+extent.x-34,middle+17},time,64,ink,large);
    }
    if (small<=0) return low;
    // A Chase in a room has no computer driver, so it has no level.
    const std::string_view caption=race.craft ? race.craft->name : !race.tag() ? std::string_view(game.city->courses[race.course].name) : race.event ? "" : Race::levels[race.skill];
    const float right=head.x+RaceWidth-22, full=RaceWidth-44;
    // A long result has the first line to itself.
    const bool lines=advance(result,96,Typeface::Display)>.55f*full;
    const float title=fitWidth(result,lines ? 60 : 96,full);
    label(c,{from,lines ? top+58 : middle+.27f*title},result,title,ink,Align::Left,small,Typeface::Display);
    label(c,{lines ? from : right,top+(lines ? 94 : 40)},caption,18,ink,lines ? Align::Left : Align::Right,small,Typeface::Emphasis);
    if (!race.solo()) label(c,{right,top+(lines ? 96 : 84)},time,lines ? 34 : 44,ink,Align::Right,small,Typeface::Emphasis);
    return low;
}

constexpr float ArrowTip=9;
void arrowHead(Canvas& c,V2 p,V2 way,RGB color,float alpha) {
    const V2 wing=right(way)*7;
    const std::array<V2,4> head{p+way*ArrowTip,p-way*7+wing,p-way*3.5f,p-way*7-wing};
    c.tri(head[0],head[1],head[2],color,alpha);
    c.tri(head[0],head[2],head[3],color,alpha);
    for (int k=0;k<4;++k) c.line(head[k],head[(k+1)%4],1.5f,color,alpha);
}

namespace {
bool rivalInSight(const Game& game,V3 eye,V3 top) {
    static bool open=false;
    static float checked=-1;
    static int foe=-1;
    if (foe!=game.race.foe || std::abs(game.uiTime-checked)>=.1f) {
        foe=game.race.foe;
        checked=game.uiTime;
        open=openLine(*game.city,eye,top);
    }
    return open;
}
}

// A name and an arrow down onto the car, or from the edge of the view toward it. In Escape every hunter has one.
void friendTags(Canvas& c,const Game& game) {
    // The countdown has the view to itself. The names come as it goes.
    const Race& race=game.race;
    const float fade=race.active ? smooth(.9f,1.2f,race.elapsed-race.launch()) : 1.f;
    const bool target=race.chaseTarget(), hunted=race.active && race.mode==Race::Mode::Escape, solo=(target || hunted) && !race.event;
    const bool airTarget=solo && target && race.craft && game.pilot.active;
    if ((!race.company && !solo) || race.finished() || (fade<=0 && !airTarget)) return;
    const unsigned others=race.event ? game.room.event.others(target) : 0; // Everyone on the other side keeps an arrow.
    // The driver's own slot is always free in the label layout.
    const int runner=!target ? -1 : solo ? game.room.self : game.room.seat(race.foe);
    const auto arrows=[&](int seat) {return seat==runner || (solo && hunted) || ((others>>seat)&1) || game.friendArrows;};
    const auto nameOf=[&](int seat) -> std::string_view {
        if (solo) return hunted ? "Hunter" : "Rival";
        return game.room.name(seat);
    };
    constexpr auto face=Typeface::Emphasis;
    constexpr float size=17, row=23, nib=ArrowTip, gap=12;
    const Lens lens=game.camera();
    const Frame eye=pose(lens.p,lens.yaw,lens.pitch,lens.roll);
    // The host widens the view the same way on narrow windows.
    const float aspect=c.width/c.height, scale=.5f*c.width/(std::tan(.5f*radians(lens.fov))*std::max(1.25f,aspect));
    const V2 middle{.5f*c.width,.5f*c.height};
    // One width for every distance, so a name stays put while the figures change. The longest name sets how close to the edge all of them go.
    const float figuresWidth=advance("   888 ft",size,face);
    const auto extent=[&](int seat) {return V2{.5f*(advance(nameOf(seat),size,face)+figuresWidth)+9,.5f*row};};
    const V2 border{2*nib+4,2*nib+4};
    V2 around{solo ? extent(runner).x : 0.f,0};
    for (int i=0;i<race.company;++i) if (race.rivals[i].person()) around.x=std::max(around.x,extent(game.room.seat(i)).x);
    around+=border+V2{0,.5f*row};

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

    const auto sight=game.gunSight({c.width,c.height});
    struct Tag {float distance=std::numeric_limits<float>::infinity(),alpha=1,danger=0; V2 at,aim;};
    std::array<Tag,Room::Seats> tags;
    const auto placeTag=[&](int i,int seat) {
        const auto [at,top]=game.sightOf(i);
        const V3 ray=top-eye.origin;
        const float depth=dot(ray,eye.x), distance=len(at-game.player.p);
        const float reach=race.rivals[i].out()==night::Mode::Road ? 170.f : 1400.f; // Out there nothing else tells who it is.
        if (!arrows(seat) && (depth<2.f || distance>reach)) return;
        // Behind the view the arrow goes on round the edge, down to the middle for a car straight behind.
        V2 aim=V2{dot(ray,eye.y),-dot(ray,eye.z)-std::min(0.f,depth)}*(scale/std::max(.01f,depth));
        // Behind the lens or hidden by a building, give the bearing from the driver at the edge.
        const bool inView=std::abs(aim.x)<middle.x && std::abs(aim.y)<middle.y;
        const bool bearing=seat==runner && (depth<=0 || (solo && inView && !rivalInSight(game,eye.origin,top)));
        if (bearing) {
            const V2 local=unit(rotate((at-game.player.p).xy(),-lens.yaw),{1,0});
            aim=V2{local.y,-local.x}*(c.width+c.height);
        }
        // Frame a distant aircraft from the countdown onward. Keep the centre
        // clear for the sight and fall back to the bearing at the screen edges.
        if (airTarget && seat==runner && !bearing && inView && depth>1) {
            const auto& size=skyport::airframe(race.rivals[i].pilot.plane.craft);
            const V3 delta=at-eye.origin;
            const float pixels=scale/std::max(1.f,dot(delta,eye.x));
            const V2 center=V2{dot(delta,eye.y),-dot(delta,eye.z)}*pixels;
            const V2 box{clamp(7+pixels*size.halfSpan,16.f,68.f),clamp(7+.6f*pixels*size.height,15.f,48.f)};
            if (limit(center)>=1) {
                for (float x:{-1.f,1.f}) for (float y:{-1.f,1.f}) {
                    const V2 tip=center+V2{x*box.x,y*box.y};
                    const float arm=clamp(.38f*box.x,6.f,11.f);
                    const float alpha=sight ? lerp(.24f,1.f,smooth(5,20,len(tip-*sight))) : 1.f;
                    for (V2 edge:{V2{x*arm,0},V2{0,y*arm}}) {
                        c.line(middle+tip,middle+tip-edge,4,RaceInk,.77f*alpha);
                        c.line(middle+tip,middle+tip-edge,2,RaceYellow,alpha);
                    }
                }
                return;
            }
        }
        const float lift=seat==runner ? 32*smooth(MarkFrom,5.f,distance) : 0.f;
        V2 rest=bearing ? aim : aim-V2{0,around.y+lift};
        // The label and its arrow must never cover the aircraft's sight.
        if (sight && !bearing) {
            const float center=smooth(around.x+50,around.x,std::abs(rest.x-sight->x));
            const float near=smooth(100,38,std::abs(rest.y-sight->y));
            rest.y-=center*near*std::max(0.f,rest.y-sight->y+around.y+24);
        }
        // A hunter less than two seconds behind turns red.
        const Vehicle& car=race.rivals[i].car;
        const float behind=(distance-spec(car.model).length)/std::max(6.f,len(car.velocity.xy()));
        const float danger=hunted && (solo || ((others>>seat)&1)) && race.elapsed>=race.headStart() ? smooth(2.3f,1.9f,behind) : 0.f;
        // Without its arrow a name leaves the view with the car.
        tags[seat]={distance,fade*(arrows(seat) ? 1.f : smooth(reach,.47f*reach,distance)*smooth(1.f,1.2f,limit(rest))),
                    danger,held(rest),aim};
    };
    if (solo && target) placeTag(race.foe,runner);
    // Alone no friend needs a slot, so every hunter has one.
    for (int i=0;solo && hunted && i<race.pack;++i)
        if (race.rivals[i].here && race.rivals[i].progress.finish<=0) placeTag(i,i);
    for (int i=0;i<race.company;++i) {
        if (race.active && race.mode==Race::Mode::Chase && i==race.foe && !target) continue;
        if (race.rivals[i].person()) placeTag(i,game.room.seat(i));
    }

    // Names that would cross step up, or down where a pane is above, the nearest friend's last. They glide, so nothing jumps.
    static std::array<int,Room::Seats> order{0,1,2,3,4,5,6,7};
    static std::array<V2,Room::Seats> shift{}; // How far the arrow is in front of the name, and how far the name has stepped.
    for (int i=1;i<Room::Seats;++i)
        for (int j=i;j>0 && tags[order[j]].distance<.85f*tags[order[j-1]].distance;--j) std::swap(order[j],order[j-1]);
    // Keep the runner directly over their car when other hunters crowd it.
    auto layout=order;
    if (runner>=0) {
        const auto first=std::find(layout.begin(),layout.end(),runner);
        std::rotate(layout.begin(),first,first+1);
    }
    struct Place {V2 at; float top,bottom,reach;};
    std::vector<Place> taken;
    for (const int seat:layout) {
        const Tag& tag=tags[seat];
        if (!std::isfinite(tag.distance)) continue;
        // The arrow is on the side of the name that faces the friend, or in front of a name that made room.
        const V2 half=extent(seat), stem=half+V2{nib+4,nib+4}, toward=unit(tag.aim-tag.at,{0,1});
        const V2 facing=toward*std::min(stem.x/std::max(.001f,std::abs(toward.x)),stem.y/std::max(.001f,std::abs(toward.y)));
        Place place{tag.at,std::min(-half.y,facing.y-nib),std::max(half.y,facing.y+nib),half.x+border.x};
        bool moved=false,up=true;
        for (std::size_t i=0;i<taken.size();++i) {
            const Place& other=taken[i];
            const float y=place.at.y-other.at.y;
            if (std::abs(place.at.x-other.at.x)>=place.reach+other.reach || y+place.bottom<other.top+.5f || y+place.top>other.bottom-.5f) continue;
            place={{tag.at.x,other.at.y+(up ? other.top-half.y : other.bottom+half.y)},-half.y,half.y,place.reach};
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
        const RGB color=!solo ? Room::colors[seat] : hunted ? RaceRed : RaceYellow, ink=tag.danger>.5f ? RaceInk : color;
        if (!arrows(seat)) {
            const float width=advance(nameOf(seat),size,face)+18;
            plate(c,middle+name-V2{.5f*width,half.y-1},{width,row-2},RaceInk,.8f*tag.alpha);
            c.text(text,nameOf(seat),size,color,Align::Center,tag.alpha,face);
            continue;
        }
        const Distance far=raceDistance(tag.distance,seat==runner || (solo && hunted) || ((others>>seat)&1) ? 1000.f : 200.f);
        plate(c,middle+name-half+V2{0,1},{2*half.x,row-2},RaceInk,.8f*tag.alpha*(1-tag.danger));
        if (tag.danger>0) plate(c,middle+name-half+V2{0,1},{2*half.x,row-2},RaceRed,.95f*tag.alpha*tag.danger);
        c.text(text-V2{half.x-9,0},nameOf(seat),size,ink,Align::Left,tag.alpha,face);
        c.text(text+V2{half.x-9,0},far.value+" "+std::string(far.unit),size,ink,Align::Right,tag.alpha,face);
        const V2 centre=lerp(tag.at+facing,name-V2{stem.x,0},shift[seat].x);
        arrowHead(c,middle+centre,unit(lerp(toward,unit(tag.aim-centre,toward),shift[seat].x),toward),color,tag.alpha);
    }
}

// Runs after the map and speedometer, so one pass fades the whole HUD.
void craftRaceHud(Canvas& c,const Game& game) {
    if (game.screen!=Screen::Drive) return;
    const Race& race=game.race;
    const Course& course=*race.craft;
    if (race.finished()) {
        if (race.over>.3f) c.offer(Action::Confirm,-1,"Skip",{},true);
        raceBand(c,game,{garageInset(c.width),0},0);
        return;
    }
    const V2 inset{c.width*.05f,c.height*.05f};
    const V2 centre{.5f*c.width,.255f*c.height};
    const bool flight=game.pilot.active;
    const bool chase=race.tag();
    const int count=int(course.checkpoints.size());
    const int gate=1+race.player.next%count;
    const int lap=1+race.player.next/count;
    const bool final=lap==course.laps && gate==count;
    const float left=std::max(0.f,race.limit()-race.clock());
    const auto fraction=[](int i,int n) {return std::to_string(i)+" / "+std::to_string(n);};
    if (game.hud) {
        constexpr auto bold=Typeface::Emphasis;
        constexpr auto display=Typeface::Display;
        const bool narrow=c.width<858;
        const V2 span{narrow ? 163.f : 204.f,78};
        const V2 a=inset+V2{0,flight && narrow ? 60.f : 0.f},b{c.width-inset.x-span.x,a.y};
        c.glass(a,span,16,.74f);
        c.glass(b,span,16,.74f);
        const auto top=a+V2{15,10};
        if (chase) {
            c.text(top,flight ? "Shoot down" : "Tag the boat",18,RaceWhite,Align::Left,1,bold);
            if (flight) {
                const float hull=sat(1-race.rivals[0].pilot.plane.damage);
                const float step=(span.x-30)/10;
                for (int i=0;i<10;++i) {
                    const V2 at=top+V2{i*step,35};
                    c.rect(at,{step-3,12},RaceSilver,.25f);
                    if (hull*10>i) c.rect(at,{(step-3)*sat(hull*10-i),12},hull>.3f ? RaceYellow : RaceRed);
                }
            } else c.text(top+V2{0,24},distanceLabel(len(game.craftTarget()-game.player.p)),28,RaceYellow,Align::Left,1,display);
        } else {
            const auto position=race.solo() ? std::string("Time trial") : ordinal(race.called)+" of "+std::to_string(race.field());
            c.text(top,position,17,RaceSilver,Align::Left,1,bold);
            if (course.laps>1) {
                const auto laps="Lap "+std::to_string(lap)+"/"+std::to_string(course.laps);
                c.text(a+V2{span.x-14,10},laps,narrow ? 15 : 17,RaceMint,Align::Right,1,bold);
            }
            const auto next=final ? "Finish" : "Gate  "+fraction(gate,count);
            const float flash=smooth(.55f,0,race.elapsed-race.player.passed);
            c.text(a+V2{14,32},next,fitWidth(next,28,span.x-27),mixColor(RaceYellow,RaceMint,flash),Align::Left,1,display);
        }
        c.text(b+V2{15,10},chase ? "Time left" : "Race time",17,RaceSilver,Align::Left,1,bold);
        c.text(b+V2{14,31},raceTime(chase ? left : race.clock()),narrow ? 27 : 31,chase && left<10 ? RaceRed : RaceWhite,Align::Left,1,display);
        if (!chase && !race.offCourse) {
            // World hoops give the line in view. When one slips off screen,
            // guide toward it in the camera frame, even during a free look.
            const Lens lens=game.camera();
            const Frame eye=pose(lens.p,lens.yaw,lens.pitch,lens.roll);
            const V3 ray=game.craftTarget()-eye.origin;
            const float depth=dot(ray,eye.x);
            const float focal=.5f*c.width/(std::tan(.5f*radians(lens.fov))*std::max(1.25f,c.width/c.height));
            const V2 delta{dot(ray,eye.y),-dot(ray,eye.z)};
            const V2 edge{.42f*c.width,.245f*c.height};
            const float reach=std::max(std::abs(delta.x)/edge.x,std::abs(delta.y)/edge.y);
            if (depth<0 || reach*focal>depth) {
                const V2 aim=depth<0 ? V2{delta.x,std::max(.5f*std::abs(delta.x),-depth)} : delta;
                const float scale=std::max(std::abs(aim.x)/edge.x,std::abs(aim.y)/edge.y);
                const V2 at=V2{c.width,c.height}*.5f+aim/std::max(.0001f,scale);
                c.rect(at-V2{16,16},{32,32},RaceInk,.82f,16);
                arrowHead(c,at,unit(aim),RaceYellow,1);
            }
        }
    }
    raceCountdown(c,race,centre);
    if (race.offCourse) call(c,centre,"Missed gate",38,1);
    else if (!chase && lap==course.laps && lap>1 && race.elapsed-race.lapStart<1.7f)
        call(c,centre,"Final lap",39,smooth(1.7f,1.2f,race.elapsed-race.lapStart));
}

void raceHud(Canvas& c,const Game& game) {
    if (game.screen!=Screen::Drive || !game.city) return;
    const Race& race=game.race;
    const V2 inset{c.width*.05f,c.height*.05f};
    const int index=race.active ? race.course : game.nearbyRace();
    if (!race.active) {
        const auto courses=game.mapCourses();
        if (index>=0 && index<int(courses.size())) {
            const bool narrow=game.pilot.active && game.hud && inset.x+350>c.width*.5f-166;
            raceEntry(c,courses[index],inset+V2{0,narrow ? 60.f : 0.f},game);
        }
        else if (const int i=game.nearbyGarage(); i>=0) {
            padEntry(c,GaragePads[i].name,{},"Garage",inset,game);
            c.offer(Action::Garage,-1,"Garage",{},true);
        }
        return;
    }
    if (!race.tag() && (index<0 || index>=int(game.city->courses.size()))) return;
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
    // Friends all watch the same opening, and a key pressed at the line doesn't count.
    if (race.finished() ? race.over>.3f : race.intro() && !race.event) c.offer(Action::Confirm,-1,"Skip",{},true);
    if (race.finished()) raceBand(c,game,{garageInset(c.width),0},0);
    else if (race.intro()) {
        const float t=race.elapsed-race.ready()+Race::Intro;
        raceTitle(c,course ? std::string_view(course->name) : race.mode==Race::Mode::Chase ? "Chase" : "Escape",inset,t);
        c.rect({},{c.width,c.height},0x000000,1-smooth(0,.25f,t));
    } else {
        // Clear the starting gantry and leave room below the panes on narrow views.
        const bool room=game.shownView()!=View::Cockpit && c.width>2*(inset.x+StandingsWidth)+300;
        const V2 centre{.5f*c.width,std::max(.25f*c.height,inset.y+(room ? 0 : PaneHeight+48))};
        raceCountdown(c,race,centre);
        const float lap=float(game.seconds-game.moments[Moment::FinalLap].time);
        if (lap>=0 && lap<2.2f) call(c,centre,"Final lap",48,smooth(0,.08f,lap)*(1-smooth(1.9f,2.2f,lap)));
    }
}
} // namespace night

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
        const float feet=std::max(0.f,metres)/MetersPerFoot, step=feet<200 ? 10.f : 50.f;
        return {std::to_string(int(std::round(feet/step)*step)),"ft"};
    }
    const int tenths=int(std::round(metres*10/MetersPerMile));
    return {std::to_string(tenths/10)+"."+std::to_string(tenths%10),"mi"};
}

void distanceLabel(Canvas& c,V2 base,float metres,float size,float unitSize,RGB color,RGB unitColor=RaceSilver) {
    const auto [value,unit]=raceDistance(metres);
    label(c,base,unit,unitSize,unitColor,Align::Right);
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
void straightArrow(Canvas& c,V2 centre,V2 forward,float size,RGB color,float weight=.1f) {
    const V2 shaft=forward*(88*size/256);
    const V2 tip=centre+shaft;
    c.line(centre-shaft,tip,size*weight,color);
    c.line(tip,tip+(right(forward)-forward)*(72*size/256),size*weight,color);
    c.line(tip,tip-(right(forward)+forward)*(72*size/256),size*weight,color);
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

// The next thing to steer for. A bend without a call of its own only counts when it needs the brakes.
struct Cue {
    float distance=0,angle=0,speed=0;
    float then=0,thenSpeed=0; // Quick second turn, or zero.
    bool due=false,brake=false;
};

Cue nextTurn(const Game& game,const Course& course,float station,bool finalLap,bool braking) {
    constexpr float Notice=5.5f,Step=8;
    const auto& turns=course.turns;
    const float speed=std::max(0.f,game.player.speed()), notice=std::max(180.f,Notice*speed);
    const auto pace=racePace(game,course,station,station+notice+280,Step);
    Cue cue;
    if (pace.empty()) return cue;
    // Hold the call a little below the limit, so it cannot flicker there.
    cue.brake=speed>pace[0]-(braking ? 1.f : 0.f);

    const auto turn=std::find_if(turns.begin(),turns.end(),[&](const auto& t) {return t.s>=station;});
    const bool again=turn==turns.end() && !finalLap && !turns.empty();
    if (turn!=turns.end() || again) {
        const auto& next=again ? turns.front() : *turn;
        cue.distance=next.s+(again ? course.length() : 0.f)-station;
        cue.angle=next.angle;
        cue.speed=next.speed;
        cue.due=cue.distance<=notice;
        const auto after=(again ? turns.begin() : turn)+1;
        if (after!=turns.end() && after->s-next.s<=200) {
            cue.then=after->angle;
            cue.thenSpeed=after->speed;
        }
    }

    // A long bend keeps its own call until the road straightens, unless the next one is due.
    float inside=0;
    if (turn!=turns.begin()) {
        const V2 here=course.at(station-4).tangent.xy(),ahead=course.at(station+20).tangent.xy();
        const float bend=degrees(std::atan2(cross(here,ahead),dot(here,ahead)));
        if (std::abs(bend)>=4 && bend*(turn-1)->angle>0) inside=(turn-1)->angle;
    }

    const auto limit=std::find_if(pace.begin(),pace.end(),[&](float v) {return speed>v;});
    if ((limit-pace.begin())*Step<=notice) {
        auto slowest=limit;
        while (slowest+1!=pace.end() && slowest[1]<=slowest[0]) ++slowest;
        const float bend=float(slowest-pace.begin())*Step;
        if (cue.angle==0 || bend+70<cue.distance) {
            const auto at=[&](float s) {return course.at(finalLap ? std::min(s,course.length()) : std::fmod(s,course.length())).tangent.xy();};
            const V2 in=at(std::max(0.f,station+bend-30)),out=at(std::max(0.f,station+bend)+50);
            const float angle=degrees(std::atan2(cross(in,out),dot(in,out)));
            cue={bend,angle*inside>0 ? inside : angle,*slowest,0,0,true,cue.brake};
        } else cue.due=true;
    }
    if (!cue.due && inside!=0) cue={0,inside,(turn-1)->speed,0,0,true,false};
    return cue;
}

constexpr float CueHeight=104;

// Room holds the left and right limit beside the standings.
void turnCue(Canvas& c,const Cue& cue,V2 room,float top,float shown,float brake) {
    if (shown<=0) return;
    const bool then=cue.then!=0 && room.y-room.x>=330;
    const float width=then ? 330.f : 274.f;
    const V2 at{std::min((c.width-width)*.5f,room.y-width),top};
    const std::size_t first=c.items.size();
    c.glass(at,{width,CueHeight},18,.76f);
    c.rect(at,{width,CueHeight},RaceRed,brake,18);
    const RGB ink=mixColor(RaceWhite,RaceInk,brake), quiet=mixColor(RaceSilver,RaceInk,brake);
    raceArrow(c,at+V2{60,CueHeight*.5f},cue.angle,cue.speed,88,mixColor(RaceYellow,RaceInk,brake));
    const V2 edge=at+V2{274-Margin,0};
    if (brake>.5f) {
        label(c,edge+V2{0,51},"Brake",44,ink,Align::Right,1,Typeface::Display);
        if (cue.distance<3) label(c,edge+V2{0,84},"Now",28,ink,Align::Right,1,Typeface::Emphasis);
        else distanceLabel(c,edge+V2{0,84},cue.distance,30,20,ink,quiet);
    } else if (cue.distance<3) label(c,edge+V2{0,71},"Now",54,ink,Align::Right,1,Typeface::Emphasis);
    else distanceLabel(c,edge+V2{0,73},cue.distance,62,24,ink,quiet);
    if (then) raceArrow(c,at+V2{274+18,CueHeight*.5f},cue.then,cue.thenSpeed,40,quiet);
    for (std::size_t i=first;i<c.items.size();++i) c.items[i].alpha*=shown;
}

void raceWarning(Canvas& c,const Game& game,V2 room,float top) {
    const Race& race=game.race;
    constexpr float width=274;
    const V2 at{std::min((c.width-width)*.5f,room.y-width),top};
    c.glass(at,{width,CueHeight},18,.76f);
    const float middle=at.x+.5f*width;
    label(c,{middle,top+50},race.wrongWay ? "Wrong way" : race.offCourse ? "Off course" : "Reset vehicle",
          38,RaceRed,Align::Center,1,Typeface::Display);
    label(c,{middle,top+80},game.gamepad ? "Hold D-pad left to reset" : "Hold Backspace to reset",19,RaceWhite,Align::Center);
    if (game.resetTime>0 && !game.needResetRelease)
        c.rect({at.x+Margin,top+91},{(width-2*Margin)*sat(game.resetTime),3},RaceYellow);
}

void gateMark(Canvas& c,V2 at,float size,RGB color,float alpha=1) {
    // A line as wide as it is long is a square on its corner.
    const V2 axis{.007f,.007f};
    c.line(at-axis,at+axis,size+8,RaceInk,alpha);
    c.line(at-axis,at+axis,size,color,alpha);
}

// Sits on the gate itself, seen through everything. Out of view it slides
// along the free middle of the screen and points the way. Returns its place on the screen.
V2 gateMarker(Canvas& c,const Game& game,const Hit& gate,float distance,bool stripe,V2 inset,float alpha) {
    const Lens lens=game.camera();
    const Frame eye=pose(lens.p,lens.yaw,lens.pitch,lens.roll);
    const V3 gap=gate.p+Up*7.f-lens.p;
    const float depth=dot(gap,eye.x);
    const V2 offset{dot(gap,eye.y),-dot(gap,eye.z)};
    const float focal=.5f*c.width/(std::tan(radians(lens.fov*.5f))*std::max(1.25f,c.width/c.height));

    // The panes are above this area. The car, the map and the gauge are below.
    const V2 low{inset.x+46,inset.y+CueHeight+42},high{c.width-inset.x-46,c.height*.5f};
    const V2 middle=(low+high)*.5f,half=(high-low)*.5f;
    V2 at=V2{c.width,c.height}*.5f+offset*(focal/std::max(depth,.1f))-V2{0,50};
    // A gate close ahead rises above the area. It keeps its mark there instead of pointing at the sky.
    if (depth>.1f) at.y=std::max(at.y,low.y);
    const V2 way=depth>.1f ? at-middle : offset;
    const float over=std::max(std::abs(way.x)/half.x,std::abs(way.y)/half.y);
    const bool away=depth<=.1f || over>1;
    if (away) at=middle+way/std::max(over,.001f);
    // Overhead or in plain sight, the gate speaks for itself.
    const float nearest=std::max(distance,len(gap));
    alpha*=depth>.1f && std::abs(way.x)<half.x ? smooth(22,50,nearest) : smooth(18,34,nearest);
    if (alpha<=0) return at;

    const std::size_t first=c.items.size();
    if (away) {
        const V2 forward=unit(way,{0,1});
        straightArrow(c,at,forward,44,RaceInk,.24f);
        straightArrow(c,at,forward,44,RaceYellow,.13f);
    } else if (stripe) {
        constexpr float cell=6;
        const V2 corner=at-V2{11,17};
        c.rect(corner-V2{5,2},{4*cell+7,3*cell+4},RaceInk);
        c.rect(corner-V2{5,2},{7,36},RaceInk);
        c.rect(corner-V2{3,0},{3,32},RaceWhite);
        for (int i=0;i<12;++i)
            if ((i/4+i%4)%2==0) c.rect(corner+V2{i%4*cell,i/4*cell},{cell,cell},RaceWhite);
    } else gateMark(c,at,18,RaceYellow);
    const auto [value,unit]=raceDistance(distance);
    poster(c,at+V2{0,20},value+" "+std::string(unit),28,RaceWhite,Align::Center,1,Typeface::Emphasis);
    for (std::size_t i=first;i<c.items.size();++i) c.items[i].alpha*=alpha;
    return at;
}

// Eases the guidance between frames. Only the picture depends on it.
struct Guide {
    float elapsed=0,shown=0,brake=0,marker=0;
    V2 mark{}; // The marker's last place, where a passed gate answers.
    bool braking=false;
    Cue cue;
};

void raceGuidance(Canvas& c,const Game& game,const Course& course,V2 inset,V2 room,int lap) {
    static Guide guide;
    const Race& race=game.race;
    const float dt=race.elapsed-guide.elapsed;
    if (dt<0 || dt>.25f) guide={};
    guide.elapsed=race.elapsed;
    // Straight fades that end. A pane that lingers near zero still blurs the view behind it.
    const float step=clamp(dt,0.f,.25f)*5;

    // Splits advance only at a validated stripe. Keep the negative grid offset.
    const float station=race.player.distance-(lap-1)*course.length();
    const bool finalLap=lap==course.laps;
    const int gate=std::max(0,race.player.next);
    const bool stripe=race.finished() || gate+1>=int(course.checkpoints.size());
    const float target=stripe ? course.length() : course.checkpoints[gate];
    const float passed=race.elapsed-race.player.passed;
    if (passed<.55f) gateMark(c,guide.mark,lerp(20.f,40.f,easeOut(passed/.55f)),RaceMint,1-smooth(.15f,.55f,passed));
    guide.marker=passed<.4f ? 0.f : approach(guide.marker,1.f,step);
    if (!race.finished()) {
        const V2 at=gateMarker(c,game,course.at(target),target-station,stripe,inset,guide.marker);
        if (passed>=.55f) guide.mark=at;
    }

    if (race.wrongWay || race.offCourse || (game.resetTime>0 && !game.needResetRelease)) {
        guide.shown=0;
        raceWarning(c,game,room,inset.y);
        return;
    }
    // The countdown has this place until it has faded.
    const Cue cue=race.elapsed<.9f || race.finished() ? Cue{} : nextTurn(game,course,station,finalLap,guide.braking);
    guide.braking=cue.brake;
    if (cue.due) {
        // The next turn must not inherit the brake call of the last one.
        if (cue.distance>guide.cue.distance+30) guide.brake=0;
        guide.cue=cue;
    }
    guide.brake=approach(guide.brake,cue.due && cue.brake ? 1.f : 0.f,1.6f*step);
    guide.shown=approach(guide.shown,cue.due ? 1.f : 0.f,step);
    turnCue(c,guide.cue,room,inset.y,guide.shown,guide.brake);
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
            // The mirror hangs at the same place in every cabin. Keep both panes to its left.
            const bool mirror=game.shownView()==View::Cockpit && !spec(game.player.model).bike;
            const float side=mirror ? inset.x : c.width-inset.x-StandingsWidth;
            const V2 room=mirror ? V2{side+StandingsWidth+12,c.width*.5f+78} : V2{inset.x,side-12};
            standings(c,game,{side,inset.y},lap,course->laps);
            raceGuidance(c,game,*course,inset,room,lap);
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

#include "NSGame.h"
#include <cstdio>

namespace night {
namespace {
constexpr RGB Ink=0x0d1219, Paper=0xf8fbff, Silver=0xccd4de, Cyan=0x8cf4ec, Yellow=0xffdc58, Coral=0xff8064;
constexpr auto Bold=Typeface::Emphasis, Display=Typeface::Display;
#include "NSGlyphs.inl"

float textWidth(std::string_view text,float size,Typeface face) {
    int advance=0;
    for (unsigned char ch:text)
        if ((ch&0xc0)!=0x80) advance+=ch>=32 && ch<127 ? GlyphAdvance[int(face)][ch-32] : 800;
    return .00084f*advance*size;
}

float fit(std::string_view text,float size,float width,Typeface face) {
    return std::min(size,width/std::max(.001f,textWidth(text,1,face)));
}

// Reduce the street network and the course at their actual display scale.
void trace(std::span<const V3> path,float tolerance,std::vector<V2>& points) {
    const V2 a=path.front().xy(), d=path.back().xy()-a;
    const float inverse=1/std::max(len2(d),.00001f);
    float error=tolerance*tolerance;
    std::size_t split=0;
    for (std::size_t i=1;i+1<path.size();++i) {
        const V2 p=path[i].xy()-a;
        const float deviation=len2(p-d*sat(dot(p,d)*inverse));
        if (deviation>error) {
            error=deviation;
            split=i;
        }
    }
    if (split) {
        trace(path.first(split+1),tolerance,points);
        trace(path.subspan(split),tolerance,points);
    } else points.push_back(path.back().xy());
}

void street(Canvas& c,V2 a,V2 b,V2 low,V2 high,bool major) {
    const V2 d=b-a;
    float first=0,last=1;
    auto clip=[&](float start,float step,float lo,float hi) {
        if (std::abs(step)<.0001f) return start>=lo && start<=hi;
        const float l=(lo-start)/step, r=(hi-start)/step;
        first=std::max(first,std::min(l,r));
        last=std::min(last,std::max(l,r));
        return first<last;
    };
    if (clip(a.x,d.x,low.x,high.x) && clip(a.y,d.y,low.y,high.y))
        c.line(a+d*first,a+d*last,major ? 2.f : 1.2f,major ? 0x2f4353 : 0x223340);
}

void chevron(Canvas& c,V2 center,V2 axis,float radius,float weight,RGB color) {
    const V2 tip=center+axis*(radius*.5f), base=center-axis*(radius*.5f);
    for (float sign:{-1.f,1.f}) c.line(base+right(axis)*(radius*sign),tip,weight,color);
}

// Canvas lines overrun both ends by half their width. Trim them to the joint and
// round it, so street corners stay clean at any resolution.
void ribbon(Canvas& c,std::span<const V2> points,float width,RGB color) {
    const float radius=.5f*width;
    for (std::size_t i=1;i<points.size();++i) {
        const V2 a=points[i-1],d=points[i]-a,axis=unit(d);
        const float length=len(d);
        if (length>width) c.line(a+axis*radius,points[i]-axis*radius,width,color);
        else {
            const V2 half=right(axis)*(.5f*(width-length));
            c.line(a+d*.5f-half,a+d*.5f+half,length,color);
        }
        if (i+1<points.size() && dot(axis,unit(points[i+1]-points[i]))<.998f)
            c.rect(points[i]-V2{radius,radius},{width,width},color,1,radius);
    }
}

// The briefing faces north. The live view keeps every mark in the driver's frame.
struct Track {
    const Course& course;
    V2 low{},high{},center{},east{1,0};
    float scale=1;

    Track(const Course& c,V2 box):course(c) {
        low=high=c.route.line.front().xy();
        for (const V3 v:c.route.line) {
            low={std::min(low.x,v.x),std::min(low.y,v.y)};
            high={std::max(high.x,v.x),std::max(high.y,v.y)};
        }
        scale=std::min(box.x/std::max(1.f,high.x-low.x),box.y/std::max(1.f,high.y-low.y));
    }
    V2 orient(V2 v)const{return east*v.x+right(east)*v.y;}
    V2 project(V2 world)const{return center+orient(world-(low+high)*.5f)*scale;}
    void faceDriver(float yaw,float diameter) {
        east=dir(-yaw-Pi*.5f);
        // Fit the route once for every heading. A changing bounding box causes
        // a distracting pulse in both the track and the pack on every turn.
        const V2 mid=(low+high)*.5f;
        float radius2=1;
        for (const auto& p:course.route.line) radius2=std::max(radius2,len2(p.xy()-mid));
        scale=.5f*diameter/std::sqrt(radius2);
    }
    // Stations wrap on a circuit and run on past both ends of a sprint.
    Hit at(float s)const{return course.at(course.circuit ? s-std::floor(s/course.length())*course.length() : s);}

    void stroke(Canvas& c,float from,float to,float width,RGB color)const {
        const float length=course.length();
        if (course.circuit && (from<0 || to>length)) {
            stroke(c,from<0 ? from+length : from,length,width,color);
            stroke(c,0,from<0 ? to : to-length,width,color);
            return;
        }
        if (to<=from) return;
        const auto& arc=course.arc;
        const auto first=std::upper_bound(arc.begin(),arc.end(),from)-arc.begin();
        const auto last=std::max(first,std::lower_bound(arc.begin(),arc.end(),to)-arc.begin());
        std::vector<V3> line{course.at(from).p};
        line.insert(line.end(),course.route.line.begin()+first,course.route.line.begin()+last);
        line.push_back(course.at(to).p);
        std::vector<V2> points{line.front().xy()};
        trace(line,.35f/scale,points);
        for (V2& point:points) point=project(point);
        ribbon(c,points,width,color);
    }
    // A chequered stripe across the road. Short lines keep rotated checks feathered.
    void stripe(Canvas& c,float s,float cell)const {
        const Hit hit=course.at(s);
        const V2 p=project(hit.p.xy()),f=orient(unit(hit.tangent.xy())),r=right(f);
        c.line(p-r*cell,p+r*cell,2*cell+3,Ink);
        c.line(p-r*(1.5f*cell),p+r*(1.5f*cell),2*cell+3,Ink);
        for (int row=0;row<4;++row) {
            const V2 at=p+r*((row-1.5f)*cell)+f*((row%2 ? .5f : -.5f)*cell);
            c.line(at-r*.01f,at+r*.01f,cell,Paper);
        }
    }
    void gate(Canvas& c,float s)const {
        const Hit hit=at(s);
        const V2 p=project(hit.p.xy()),r=right(orient(unit(hit.tangent.xy())));
        for (auto [weight,color]:{std::pair{5.f,Ink},std::pair{2.5f,Paper}})
            for (float sign:{-1.f,1.f}) c.line(p+r*(5*sign),p+r*(8*sign),weight,color);
    }
};

void preview(Canvas& c,const City& city,const Course& course,V2 p,V2 size) {
    c.rect(p,size,0x111c26,1,14);
    if (course.route.line.size()<2) return;
    Track track(course,size-V2{72,72});
    track.center=p+size*.5f;
    const V2 inset{8,8};
    std::vector<V2> points;
    for (const Road& road:city.roads) {
        if (road.path.size()<2) continue;
        points.clear();
        points.push_back(road.path.front().xy());
        trace(road.path,.8f/track.scale,points);
        for (std::size_t i=1;i<points.size();++i)
            street(c,track.project(points[i-1]),track.project(points[i]),p+inset,p+size-inset,
                   road.kind==Street::Express || road.kind==Street::Avenue);
    }
    const float length=course.length();
    track.stroke(c,0,length,12,Ink);
    track.stroke(c,0,length,6,Yellow);

    // Space arrows along the travel axis, leaving both ends clear for the markers.
    const V2 start=track.project(course.route.line.front().xy()),finish=track.project(course.route.line.back().xy());
    const int count=std::clamp(int(length*track.scale/150),2,6);
    V2 previous=start;
    for (int i=0;i<count;++i) {
        // Move a chevron along its section if it would straddle a hairpin or a marker.
        for (float fraction:{.5f,.7f,.3f}) {
            const float s=length*(i+fraction)/count;
            const Hit sample=course.at(s);
            const V2 at=track.project(sample.p.xy());
            if (len(at-start)<30 || len(at-finish)<30 || len(at-previous)<42) continue;
            const V2 before=course.at(s-8/track.scale).tangent.xy(),after=course.at(s+8/track.scale).tangent.xy();
            if (dot(before,after)<.82f) continue;
            const V2 axis=unit(sample.tangent.xy());
            chevron(c,at,axis,7,8,Ink);
            chevron(c,at,axis,7,3.2f,Yellow);
            previous=at;
            break;
        }
    }
    if (!course.circuit) {
        c.rect(start-V2{10,10},{20,20},Ink,1,10);
        c.rect(start-V2{7,7},{14,14},Cyan,1,7);
    }
    track.stripe(c,length,5);
}

// Hold every rival in physical order along the course. The pack closes up two
// abreast, the least it can move, and files around the player's arrow.
void contacts(Canvas& c,const Track& track,const Race& race,V2 car,V2 low,V2 high) {
    constexpr int Count=Race::Field-1;
    constexpr float Pitch=4.7f,Clear=9.2f,Touch=7.2f,Reach=13;
    const float lap=track.course.length()*track.scale;
    struct Contact {float x=0,shown=0,side=0; int id=-1;}; // x in pixels along the course.
    std::array<Contact,Race::Field> all;
    std::array<int,Count> rank;
    for (int i=0;i<Count;++i) rank[i]=i;
    std::sort(rank.begin(),rank.end(),[&](int a,int b) {
        const float da=race.rivals[a].progress.distance,db=race.rivals[b].progress.distance;
        return da!=db ? da>db : a<b;
    });
    // Passing swaps neighbors, so two identical dots trade slots without a jump.
    for (int i=0;i<Count;++i)
        all[i]={race.rivals[rank[i]].progress.distance*track.scale,0,i%2 ? 1.f : -1.f,rank[i]};
    all.back().x=race.player.distance*track.scale;
    if (track.course.circuit) for (auto& a:all) a.x-=std::floor(a.x/lap)*lap;
    const auto behind=[](const Contact& a,const Contact& b){return a.x!=b.x ? a.x<b.x : a.id>b.id;};
    std::sort(all.begin(),all.end(),behind);
    if (track.course.circuit) {
        // Open the lap at its widest gap so the pack stays whole across the stripe.
        std::size_t cut=0;
        float widest=all.front().x+lap-all.back().x;
        for (std::size_t i=1;i<all.size();++i) if (all[i].x-all[i-1].x>widest) {
            widest=all[i].x-all[i-1].x;
            cut=i;
        }
        for (std::size_t i=0;i<cut;++i) all[i].x+=lap;
        std::rotate(all.begin(),all.begin()+cut,all.end());
    }
    const int player=int(std::find_if(all.begin(),all.end(),[](const Contact& a){return a.id<0;})-all.begin());
    const float here=all[player].x;
    all[player].shown=here;
    const float astray=len(car-track.project(track.at(here/track.scale).p.xy()));
    const float reach=std::max(0.f,Reach-astray);
    for (int step:{1,-1}) {
        // Least-squares spacing in order: merge neighbors until their means ascend.
        struct Block {float sum; int count;};
        std::array<Block,Count> blocks;
        std::array<float,Count> offsets;
        int n=0,used=0;
        for (int i=player+step;i>=0 && i<=Count;i+=step,++n) {
            const float gap=(all[i].x-here)*step;
            const float near=reach*smooth(0,12*track.scale,gap);
            const float pitch=n && all[i].side==all[i-step].side ? Clear : Pitch;
            offsets[n]=n ? std::max(offsets[n-1]+pitch,near) : near;
            blocks[used++]={gap-offsets[n],1};
            while (used>1 && blocks[used-2].sum*blocks[used-1].count>blocks[used-1].sum*blocks[used-2].count) {
                blocks[used-2].sum+=blocks[used-1].sum;
                blocks[used-2].count+=blocks[used-1].count;
                --used;
            }
        }
        // Sprint finishers roll to a stop past the stripe. Queue them back from there.
        const bool finish=n && step>0 && !track.course.circuit;
        const float room=finish ? lap+std::min(10.f,245*track.scale)-here-offsets[n-1] : 1e6f;
        for (int b=0,i=0;b<used;++b)
            for (int j=0;j<blocks[b].count;++j,++i)
                all[player+step*(i+1)].shown=here+step*(std::min(room,std::max(0.f,blocks[b].sum/blocks[b].count))+offsets[i]);
    }
    std::array<V2,Count> dots;
    int count=0;
    for (int i=0;i<=Count;++i) {
        const Contact& a=all[i];
        if (a.id<0) continue;
        float gap=Clear;
        for (int j:{i-1,i+1}) {
            if (j==player) j+=j-i;
            if (j>=0 && j<=Count) gap=std::min(gap,std::abs(all[j].shown-a.shown));
        }
        const float along=a.shown-here;
        const float side=std::max(.5f*std::sqrt(Clear*Clear-gap*gap),
                                  std::sqrt(std::max(0.f,reach*reach-along*along)));
        const Hit slot=track.at(a.shown/track.scale);
        const V2 shift=track.orient((slot.p-track.at(a.x/track.scale).p).xy())*track.scale;
        // Average the axis over the pack's width so a tight bend turns it gradually.
        const float reachOut=Clear/track.scale;
        const V2 axis=track.orient(unit((track.at(slot.s+reachOut).p-track.at(slot.s-reachOut).p).xy()));
        const V2 p=track.project(race.rivals[a.id].car.p.xy())+shift+right(axis)*(side*a.side);
        dots[count++]={clamp(p.x,low.x,high.x),clamp(p.y,low.y,high.y)};
    }
    // Ease apart dots that tight bends, nearby legs or the panel edge still squeeze.
    for (int pass=0;pass<10;++pass) {
        for (int i=0;i<Count;++i) {
            for (int j=0;j<i;++j) {
                const V2 d=dots[i]-dots[j];
                const float overlap=Touch-len(d);
                if (overlap<=0) continue;
                const V2 push=unit(d,dir(float(i)))*(.5f*overlap);
                dots[i]+=push;
                dots[j]-=push;
            }
            const V2 d=dots[i]-car;
            dots[i]+=unit(d,dir(float(i)))*std::max(0.f,Reach-2-len(d));
        }
        for (V2& p:dots) p={clamp(p.x,low.x,high.x),clamp(p.y,low.y,high.y)};
    }
    for (V2 p:dots) c.rect(p-V2{4.6f,4.6f},{9.2f,9.2f},Ink,1,4.6f);
    for (V2 p:dots) c.rect(p-V2{3.3f,3.3f},{6.6f,6.6f},Coral,1,3.3f);
}

void actionButton(Canvas& c,const Game& game,V2 p,float width,int index,Action command,
                  std::string_view name,std::string_view key={}) {
    const bool focus=index>=0 && game.selection==index;
    const V2 size{width,48};
    if (focus) {
        c.buttons.push_back({p,size,command,index});
        c.rect(p,size,command==Action::StartRace ? Yellow : Paper,
               c.buttons.back().contains(c.pointer) ? 1.f : .93f,11);
    } else c.button(p,size,command,index);
    const RGB ink=focus ? Ink : command==Action::StartRace ? Yellow : Paper;
    c.text(p+V2{15,13},name,20,ink,Align::Left,1,Bold);
    if (!key.empty()) {
        const float w=key.size()>3 ? 54.f : 38.f;
        const V2 badge=p+V2{width-w-11,11};
        c.rect(badge,{w,26},ink,.12f,6);
        c.text(badge+V2{w*.5f,5},key,15,ink,Align::Center,1,Bold);
    }
}

constexpr float SetupRow=50;

void selector(Canvas& c,const Game& game,V2 p,float width,int index,std::string_view title,
              std::string_view value,bool first=false,bool last=false) {
    const bool focus=game.selection==index;
    const RGB color=focus ? Ink : Paper;
    if (focus) c.rect(p,{width,SetupRow},Paper,.93f,11);
    c.text(p+V2{15,SetupRow*.5f-10},title,18,focus ? Ink : Silver,Align::Left,1,focus ? Bold : Typeface::Label);
    const float left=width*.36f,room=width-left;
    for (int i=0;i<2;++i) {
        const V2 half=p+V2{left+room*.5f*i,0};
        c.buttons.push_back({half,{room*.5f,SetupRow},i ? Action::Right : Action::Left,index});
        const V2 arrow=p+V2{i ? width-24 : left+24,SetupRow*.5f};
        const bool end=i ? last : first;
        if (!end && c.buttons.back().contains(c.pointer)) c.rect(arrow-V2{17,17},{34,34},color,.13f,8);
        chevron(c,arrow,{i ? 1.f : -1.f,0},6,2.3f,end ? (focus ? 0xa9b0b8 : 0x4b5662) : color);
    }
    const float size=fit(value,20,room-92,Bold);
    c.text(p+V2{left+room*.5f,SetupRow*.5f-size*.54f},value,size,color,Align::Center,1,Bold);
}

struct Stat {std::string_view label; std::string value; RGB color=Paper;};

// Share the leftover width between columns so both edges stay flush.
void statRow(Canvas& c,V2 p,float width,float size,std::initializer_list<Stat> stats) {
    const auto extent=[](const Stat& s,float height) {
        return std::max(textWidth(s.label,16,Typeface::Label),textWidth(s.value,height,Display));
    };
    const auto total=[&](float height) {
        float sum=0;
        for (const Stat& s:stats) sum+=extent(s,height);
        return sum;
    };
    while (size>16 && total(size)+18*(stats.size()-1)>width) --size;
    const float gap=(width-total(size))/float(std::max<std::size_t>(1,stats.size()-1)),edge=p.x+width;
    std::size_t i=0;
    for (const Stat& s:stats) {
        const bool end=++i==stats.size() && i>1;
        const V2 at{end ? edge : p.x,p.y};
        c.text(at,s.label,16,Silver,end ? Align::Right : Align::Left);
        c.text(at+V2{0,20},s.value,size,s.color,end ? Align::Right : Align::Left,1,Display);
        p.x+=extent(s,size)+gap;
    }
}

std::string_view role(const Race& race) {
    return race.mode==Race::Mode::Chase ? "Chase" : "Escape";
}

float setupHeight(int rows) {return rows*SetupRow+100;}

void setup(Canvas& c,const Game& game,V2 p,float width) {
    const Race& race=game.race;
    const bool tag=race.tag();
    const int top=int(Race::levels.size())-1,skill=std::clamp(race.skill,0,top);
    int index=0;
    c.rect(p,{width,race.startRow()*SetupRow},Paper,.07f,11);
    auto row=[&](std::string_view title,std::string_view value,bool first=false,bool last=false) {
        // The focused row covers the hairlines on both of its edges.
        if (index && game.selection!=index && game.selection!=index-1)
            c.rect(p+V2{15,0},{width-30,1},Paper,.12f);
        selector(c,game,p,width,index++,title,value,first,last);
        p.y+=SetupRow;
    };
    if (tag) row("Role",role(race));
    row("Vehicle",spec(race.choice).name);
    row("Rival skill",Race::levels[skill],skill==0,skill==top);
    if (tag) {
        const int minutes=Race::minutes[race.duration];
        row("Time limit",std::to_string(minutes)+(minutes==1 ? " minute" : " minutes"));
    }
    row("Traffic",Game::densities[int(race.density())]);
    p.y+=14;
    c.text(p,game.gamepad ? "D-pad   Move / adjust" : "W / S   Move       A / D   Adjust",15,Silver);
    c.text(p+V2{width,0},game.gamepad ? "B   Back" : "Esc   Back",15,Silver,Align::Right);
    c.buttons.push_back({p+V2{width-90,-9},{90,32},Action::Back,-1});
    p.y+=38;
    const auto key=game.gamepad ? "A" : "Space";
    const float split=width*.54f;
    actionButton(c,game,p,split-5,index,Action::StartRace,tag ? "Start chase" : "Start race",game.selection==index ? key : "");
    actionButton(c,game,p+V2{split+5,0},width-split-5,race.settingsRow(),Action::Settings,"Settings",
                 game.selection==race.settingsRow() ? key : "");
}

void chaseBriefing(Canvas& c,const Game& game) {
    constexpr float width=416;
    const V2 size{width+56,56+102+setupHeight(game.race.startRow())};
    const V2 origin=(V2{c.width,c.height}-size)*.5f;
    c.glass(origin,size,23,.78f);
    const V2 p=origin+V2{28,28};
    const std::string_view rule=game.race.mode==Race::Mode::Chase
        ? "Touch your rival before time runs out." : "Avoid contact with your rival until time runs out.";
    c.text(p-V2{0,5},"Chase",44,Paper,Align::Left,1,Display);
    c.text(p+V2{0,54},rule,fit(rule,18,width,Typeface::Label),Silver);
    setup(c,game,p+V2{0,102},width);
}

void briefing(Canvas& c,const Game& game,const Course& course) {
    const bool stacked=c.height>=900 && c.width<c.height;
    const float width=stacked ? std::min(620.f,c.width-120) : std::min(400.f,c.width*.42f);
    // Break a long note once, at the word nearest its middle.
    std::string_view first=course.story,second;
    if (textWidth(first,18,Typeface::Label)>width) {
        const auto middle=first.size()/2,after=first.find(' ',middle),before=first.rfind(' ',middle);
        const auto split=after==first.npos || (before!=first.npos && middle-before<after-middle) ? before : after;
        if (split!=first.npos) {
            second=first.substr(split+1);
            first=first.substr(0,split);
        }
    }
    const float facts=first.empty() ? 86.f : second.empty() ? 122.f : 146.f;
    const float height=facts+68+setupHeight(game.race.startRow());
    const V2 mapSize=stacked ? V2{width,std::min(width,c.height-height-148)}
                             : V2{std::min(540.f,c.width-width-148),height};
    const V2 size=stacked ? V2{width+56,height+mapSize.y+84} : V2{width+mapSize.x+84,height+56};
    const V2 origin=(V2{c.width,c.height}-size)*.5f;
    c.glass(origin,size,23,.78f);
    const V2 map=origin+V2{28,28};
    preview(c,*game.city,course,map,mapSize);
    const V2 p=map+(stacked ? V2{0,mapSize.y+28} : V2{mapSize.x+28,0});
    c.text(p-V2{0,3},std::string(zoneName(course.zone))+(course.circuit ? "   /   Circuit" : "   /   Sprint"),
           17,Cyan,Align::Left,1,Bold);
    c.text(p+V2{0,20},course.name,fit(course.name,44,width,Display),Paper,Align::Left,1,Display);
    const float note=fit(second,fit(first,18,width,Typeface::Label),width,Typeface::Label);
    c.text(p+V2{0,78},first,note,Silver);
    c.text(p+V2{0,102},second,note,Silver);
    char miles[32];
    std::snprintf(miles,sizeof(miles),"%.2f mi",course.length()*course.laps/MetersPerMile);
    constexpr std::string_view ratings[]{"Easy","Moderate","Challenging","Hard","Expert"};
    statRow(c,p+V2{0,facts},width,23,{{"Distance",miles},{"Laps",std::to_string(course.laps)},
        {"Grid",std::to_string(Race::Field)+(spec(game.race.choice).bike ? " bikes" : " cars")},
        {"Difficulty",std::string(ratings[std::clamp(course.rating,1,5)-1])}});
    setup(c,game,p+V2{0,facts+68},width);
}

void raceBreak(Canvas& c,const Game& game,const Course* course) {
    const Race& race=game.race;
    const bool finished=race.finished(),tag=race.tag();
    const auto& laps=race.player.splits;
    // One lap is already the total time.
    const int count=finished && !tag && laps.size()>1 ? int(laps.size()) : 0;
    constexpr float width=400,lapRow=36;
    const float table=count ? count*lapRow+18 : 0.f;
    const V2 size{width+56,56+162+table+(finished ? 106.f : 222.f)};
    const V2 origin=(V2{c.width,c.height}-size)*.5f;
    c.glass(origin,size,23,.78f);
    V2 p=origin+V2{28,28};
    const std::string_view event=tag ? role(race) : course->name;
    const std::string_view caption=finished ? event : (tag ? "Chase paused" : "Race paused");
    const std::string_view title=finished ? (race.won() ? "You win" : "You lose")
                                          : (tag ? spec(race.choice).name : event);
    c.text(p-V2{0,3},caption,fit(caption,17,width,Bold),Cyan,Align::Left,1,Bold);
    c.text(p+V2{0,20},title,fit(title,44,width,Display),Paper,Align::Left,1,Display);
    p.y+=86;
    const float elapsed=std::max(0.f,race.elapsed);
    if (!tag) {
        const std::string place=std::to_string(race.place)+" / "+std::to_string(Race::Field);
        if (finished) statRow(c,p,width,38,{{"Position",place,Yellow},{"Total time",raceTime(race.player.finish)}});
        else {
            const int lap=std::min(course->laps,int(laps.size())+1);
            statRow(c,p,width,32,{{"Position",place,Yellow},
                {"Lap",std::to_string(lap)+" / "+std::to_string(course->laps)},{"Race time",raceTime(elapsed)}});
        }
    } else if (finished) {
        const bool chasing=race.mode==Race::Mode::Chase;
        const auto outcome=race.tagged ? (chasing ? "Rival tagged" : "You were tagged")
                                       : (chasing ? "Rival escaped" : "You escaped");
        statRow(c,p,width,30,{{"Outcome",outcome,Yellow},{"Time used",raceTime(race.player.finish)}});
    } else {
        statRow(c,p,width,32,{{"Your role",std::string(role(race))},
            {"Time left",raceTime(std::max(0.f,race.limit()-elapsed))}});
    }
    p.y+=76;
    const auto best=std::min_element(laps.begin(),laps.end());
    for (int i=0;i<count;++i) {
        const bool fastest=best==laps.begin()+i;
        const RGB color=fastest ? Cyan : Paper;
        c.rect(p,{width,1},Paper,.14f);
        c.text(p+V2{0,8},"Lap "+std::to_string(i+1),18,fastest ? Cyan : Silver,Align::Left,1,fastest ? Bold : Typeface::Label);
        if (fastest) c.text(p+V2{width*.5f,8},"Best lap",18,Cyan,Align::Center,1,Bold);
        c.text(p+V2{width,7},raceTime(laps[i]),21,color,Align::Right,1,Display);
        p.y+=lapRow;
    }
    if (count) p.y+=18;
    int index=0;
    auto button=[&](Action command,std::string_view name) {
        const bool focus=game.selection==index;
        actionButton(c,game,p,width,index++,command,name,focus ? (game.gamepad ? "A" : "Space") : "");
        p.y+=58;
    };
    if (!finished) {
        button(Action::Back,"Resume");
        button(Action::Settings,"Settings");
    }
    button(Action::RestartRace,tag ? "Restart chase" : "Restart race");
    button(Action::ExitRace,tag ? "Exit chase" : "Exit race");
}
} // namespace

V2 raceMap(Canvas& c,const Game& game,V2 bottomLeft) {
    const Race& race=game.race;
    if (!game.city || race.tag() || race.course<0 || race.course>=int(game.city->courses.size())) return {};
    const Course& course=game.city->courses[race.course];
    const float length=course.length();
    if (course.route.line.size()<2 || length<=0 || race.player.next<0 ||
        race.player.next>=int(course.checkpoints.size())) return {};
    const Vehicle driver=game.visible();
    const float side=224.f*clamp(std::min(c.width/1280,c.height/720),.8f,1.f);
    const V2 size{side,side};
    Track track(course,size);
    track.faceDriver(driver.yaw,side-36.f);
    const V2 origin=bottomLeft-V2{0,size.y};
    track.center=origin+size*.5f;
    c.glass(origin,size,20,.29f);

    track.stroke(c,0,length,8,Ink);
    constexpr RGB Road=0xd1dfe7;
    track.stroke(c,0,length,4,Road);
    if (!course.circuit) {
        const Hit start=course.at(0);
        const V2 p=track.project(start.p.xy()),stripe=right(track.orient(unit(start.tangent.xy())))*4;
        c.line(p-stripe,p+stripe,4,Road);
    }
    // Light the road through the next gate and far enough to read its exit.
    const int lap=std::min(course.laps-1,int(race.player.splits.size()));
    const float here=std::min(length,race.player.distance-lap*length);
    const float next=course.checkpoints[race.player.next];
    const bool finalLap=lap+1==course.laps;
    float ahead=std::max(next+16/track.scale,here+60/track.scale);
    if (finalLap) ahead=std::min(ahead,length);
    track.stroke(c,here,ahead,8,Ink);
    track.stroke(c,here,ahead,4.5f,Yellow);
    track.stripe(c,length,3);
    if (next<length) track.gate(c,next);
    if (ahead<length || !finalLap) {
        const Hit tip=track.at(ahead);
        const V2 at=track.project(tip.p.xy()),axis=track.orient(unit(tip.tangent.xy()));
        chevron(c,at,axis,5,6,Ink);
        chevron(c,at,axis,5,2.8f,Yellow);
    }

    const V2 rim{8,8},low=origin+rim,high=origin+size-rim;
    V2 car=track.project(driver.p.xy());
    car={clamp(car.x,low.x+4,high.x-4),clamp(car.y,low.y+4,high.y-4)};
    contacts(c,track,race,car,low,high);
    c.playerMark(car,{0,-1},1.06f);
    return size;
}

void raceMenu(Canvas& c,const Game& game) {
    if (game.race.tag()) {
        if (game.race.active) raceBreak(c,game,nullptr);
        else chaseBriefing(c,game);
        return;
    }
    const int index=game.race.course;
    if (!game.city || index<0 || index>=int(game.city->courses.size())) return;
    const Course& course=game.city->courses[index];
    if (game.race.active) raceBreak(c,game,&course);
    else briefing(c,game,course);
}
} // namespace night

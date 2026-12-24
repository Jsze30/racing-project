#include "NSGame.h"
#include <cstdio>

namespace night {
namespace {
constexpr RGB Ink=0x0d1219, Paper=0xf8fbff, Silver=0xccd4de, Cyan=0x8cf4ec, Yellow=0xffdc58;
constexpr auto Bold=Typeface::Emphasis, Display=Typeface::Display;
#include "NSGlyphs.inl"

float fit(std::string_view text,float size,float width,Typeface face) {
    int advance=0;
    for (unsigned char ch:text)
        if ((ch&0xc0)!=0x80) advance+=ch>=32 && ch<127 ? GlyphAdvance[int(face)][ch-32] : 800;
    return std::min(size,width/std::max(.001f,.00084f*advance));
}

std::string duration(float seconds) {
    const int ticks=int(std::round(seconds*100));
    char time[32];
    std::snprintf(time,sizeof(time),"%02d:%02d.%02d",ticks/6000,ticks/100%60,ticks%100);
    return time;
}

// Reduce the street network and the racing line at their actual display scale.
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
        c.line(a+d*first,a+d*last,major ? 2.5f : 1.5f,major ? 0x385163 : 0x2c4050);
}

void chevron(Canvas& c,V2 center,V2 axis,float radius,float weight,RGB color) {
    const V2 tip=center+axis*(radius*.5f), base=center-axis*(radius*.5f);
    for (float sign:{-1.f,1.f}) c.line(base+right(axis)*(radius*sign),tip,weight,color);
}

// Keep the checks clear of the stripe, including when a circuit starts northbound.
V2 flagPosition(std::span<const V2> line) {
    V2 best{};
    float clearance=-1;
    for (float y:{-22.f,22.f}) {
        for (float x:{19.f,-19.f}) {
            const V2 point=line.back()+V2{x,y};
            float nearest=len2(point-line.front());
            for (std::size_t i=1;i<line.size();++i) {
                const V2 v=line[i]-line[i-1], d=point-line[i-1];
                nearest=std::min(nearest,len2(d-v*sat(dot(d,v)/std::max(.0001f,len2(v)))));
            }
            if (nearest>clearance) {
                best=point;
                clearance=nearest;
            }
        }
    }
    return best;
}

void preview(Canvas& c,const City& city,const Course& course,V2 p,V2 size) {
    c.rect(p,size,0x394c5c,1,15);
    c.rect(p+V2{1,1},size-V2{2,2},0x121e29,1,14);
    const auto& line=course.route.line;
    if (line.size()<2) return;
    V2 low=line.front().xy(), high=low;
    for (const V3 v:line) {
        low={std::min(low.x,v.x),std::min(low.y,v.y)};
        high={std::max(high.x,v.x),std::max(high.y,v.y)};
    }
    const V2 span=high-low;
    const float scale=std::min((size.x-80)/std::max(1.f,span.x),(size.y-76)/std::max(1.f,span.y));
    const V2 center=p+size*.5f;
    auto project=[&](V2 world){return center+(world-(low+high)*.5f)*scale;};
    const V2 inset{10,10};
    for (const Lot& lot:city.lots) {
        const V2 extent=lot.size*(scale*.5f);
        if (std::min(extent.x,extent.y)<1.6f) continue;
        const V2 at=project(lot.base.xy()), offset=at-center;
        const float rim=10+len(extent);
        if (std::abs(offset.x)+rim>size.x*.5f || std::abs(offset.y)+rim>size.y*.5f) continue;
        const V2 axis=dir(lot.yaw), u=axis*extent.x, v=right(axis)*extent.y;
        const RGB roof=lot.landmark==Landmark::None ? 0x1d2d3b : 0x25424d;
        c.tri(at-u-v,at+u-v,at+u+v,roof);
        c.tri(at-u-v,at+u+v,at-u+v,roof);
    }
    std::vector<V2> points;
    for (const Road& road:city.roads) {
        if (road.path.size()<2) continue;
        points.clear();
        points.push_back(road.path.front().xy());
        trace(road.path,.8f/scale,points);
        for (std::size_t i=1;i<points.size();++i)
            street(c,project(points[i-1]),project(points[i]),p+inset,p+size-inset,
                   road.kind==Street::Express || road.kind==Street::Avenue);
    }
    points.clear();
    points.push_back(line.front().xy());
    trace(line,.35f/scale,points);
    for (auto& point:points) point=project(point);
    auto stroke=[&](float width,RGB color,float alpha) {
        for (std::size_t i=1;i<points.size();++i) c.line(points[i-1],points[i],width,color,alpha);
    };
    stroke(13,0xffc425,.12f);
    stroke(8,Ink,1);
    stroke(5,Yellow,1);

    // Space arrows along the travel axis, leaving both ends clear for the markers.
    const V2 start=points.front(), finish=points.back(), flag=flagPosition(points);
    const int count=std::clamp(int(course.length()*scale/122),2,7);
    V2 previous=start;
    for (int i=0;i<count;++i) {
        // Move a chevron along its section if it would straddle a hairpin or a marker.
        for (float fraction:{.5f,.7f,.3f}) {
            const float s=course.length()*(i+fraction)/count;
            const Hit sample=course.at(s);
            const V2 at=project(sample.p.xy());
            if (len(at-start)<30 || len(at-finish)<24 || len(at-flag)<27 || len(at-previous)<42) continue;
            const V2 before=course.at(s-8/scale).tangent.xy(), after=course.at(s+8/scale).tangent.xy();
            if (dot(before,after)<.82f) continue;
            const V2 axis=unit(sample.tangent.xy());
            chevron(c,at,axis,5,6,Ink);
            chevron(c,at,axis,5,2.8f,Yellow);
            previous=at;
            break;
        }
    }
    c.line(finish,flag,5,Ink);
    c.line(finish,flag,2,Paper);
    c.rect(flag-V2{12,10},{24,20},Ink);
    for (int y=0;y<3;++y)
        for (int x=0;x<4;++x)
            if ((x+y)%2==0) c.rect(flag+V2{x*5.f-10,y*5.f-7.5f},{5,5},Paper);
    if (!course.circuit) {
        c.rect(finish-V2{6,6},{12,12},Ink,1,6);
        c.rect(finish-V2{3,3},{6,6},Paper,1,3);
    }
    c.rect(start-V2{12,12},{24,24},Ink,1,12);
    c.rect(start-V2{9,9},{18,18},Cyan,1,9);
    const V2 forward=unit(course.at(0).tangent.xy()),side=right(forward);
    c.tri(start+forward*6,start-forward*4+side*5,start-forward*4-side*5,Ink);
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

void selector(Canvas& c,const Game& game,V2 p,float width,int index,std::string_view title,
              std::string_view value,std::string_view detail) {
    const bool focus=game.selection==index;
    const RGB color=focus ? Ink : Paper;
    c.text(p,title,17,Silver,Align::Left,1,Bold);
    c.text(p+V2{width,0},detail,17,Silver,Align::Right);
    p.y+=25;
    c.rect(p,{width,48},Paper,focus ? .93f : .09f,11);
    for (int i=0;i<2;++i) {
        const V2 half=p+V2{width*.5f*i,0};
        c.buttons.push_back({half,{width*.5f,48},i ? Action::Right : Action::Left,index});
        const V2 arrow=p+V2{i ? width-24 : 24,24};
        if (c.buttons.back().contains(c.pointer)) c.rect(arrow-V2{19,19},{38,38},color,.13f,8);
        chevron(c,arrow,{i ? 1.f : -1.f,0},6,2.3f,color);
    }
    const float size=fit(value,22,width-98,Bold);
    c.text(p+V2{width*.5f,24-size*.54f},value,size,color,Align::Center,1,Bold);
}

void briefing(Canvas& c,const Game& game,const Course& course) {
    const bool stacked=c.width<880;
    const bool story=!course.story.empty() && (!stacked || c.height>=800);
    const float width=stacked ? std::min(620.f,c.width-96) : 384.f;
    const float height=story ? 472.f : 416.f;
    const V2 mapSize=stacked ? V2{width,std::min(444.f,c.height-height-112)}
                             : V2{std::min(544.f,c.width-width-128),height};
    const V2 size=stacked ? V2{width+48,height+mapSize.y+68}
                         : V2{width+mapSize.x+76,height+48};
    const V2 origin=(V2{c.width,c.height}-size)*.5f;
    c.glass(origin,size,23,.74f);
    const V2 map=origin+V2{24,24};
    preview(c,*game.city,course,map,mapSize);
    V2 p=map+(stacked ? V2{0,mapSize.y+20} : V2{mapSize.x+28,0});
    c.text(p,std::string(zoneName(course.zone))+(course.circuit ? "   /   Circuit" : "   /   Sprint"),
           18,Cyan,Align::Left,1,Bold);
    c.text(p+V2{0,23},course.name,fit(course.name,39,width,Display),Paper,Align::Left,1,Display);
    if (story) {
        std::string_view copy=course.story;
        std::size_t split=copy.size();
        if (fit(copy,18,width,Typeface::Label)<18) {
            split=copy.find(' ',copy.size()/2);
            if (split==copy.npos) split=copy.size();
        }
        const auto first=copy.substr(0,split),second=copy.substr(std::min(copy.size(),split+1));
        const float font=fit(first,fit(second,18,width,Typeface::Label),width,Typeface::Label);
        c.text(p+V2{0,second.empty() ? 83.f : 74.f},first,font,Silver);
        c.text(p+V2{0,96},second,font,Silver);
    } else p.y-=56;
    c.rect(p+V2{0,132},{width,1},Paper,.17f);
    char miles[32];
    std::snprintf(miles,sizeof(miles),"%.2f mi",course.length()*course.laps/MetersPerMile);
    constexpr std::string_view ratings[]{"Easy","Moderate","Challenging","Hard","Expert"};
    auto stat=[&](float x,std::string_view label,std::string_view value) {
        c.text(p+V2{x,145},label,16,Silver);
        c.text(p+V2{x,165},value,22,Paper,Align::Left,1,Display);
    };
    stat(0,"Distance",miles);
    stat(width*.38f,"Laps",std::to_string(course.laps));
    stat(width*.62f,"Track difficulty",ratings[std::clamp(course.rating,1,5)-1]);
    c.rect(p+V2{0,202},{width,1},Paper,.17f);
    const Race& race=game.race;
    const Spec& car=spec(race.choice);
    selector(c,game,p+V2{0,218},width,0,"Vehicle",car.name,
             std::to_string(Race::Field)+(car.bike ? " bikes on grid" : " cars on grid"));
    const int skill=std::clamp(race.skill,0,int(Race::levels.size())-1);
    selector(c,game,p+V2{0,304},width,1,"Rival skill",Race::levels[skill],
             std::to_string(skill+1)+" / "+std::to_string(Race::levels.size()));
    c.text(p+V2{0,390},game.gamepad ? "D-pad up/down   Move" : "W / S   Move",16,Silver);
    c.text(p+V2{width,390},game.gamepad ? "D-pad left/right   Adjust" : "A / D   Adjust",16,Silver,Align::Right);
    actionButton(c,game,p+V2{0,424},width*.6f-5,2,Action::StartRace,"Start race",game.gamepad ? "A" : "Space");
    actionButton(c,game,p+V2{width*.6f+5,424},width*.4f-5,-1,Action::Back,"Back",game.gamepad ? "B" : "Esc");
}

void raceBreak(Canvas& c,const Game& game,const Course& course) {
    const Race& race=game.race;
    const bool finished=race.finished();
    const auto& laps=race.player.splits;
    const int count=int(laps.size());
    constexpr float width=390;
    const float times=finished ? 78.f+count*34 : 0.f;
    const V2 size{width+48,256+times+(finished ? 104 : 160)};
    const V2 origin=(V2{c.width,c.height}-size)*.5f;
    c.glass(origin,size,23,.75f);
    V2 p=origin+V2{24,22};
    c.text(p,finished ? "Race results" : "Race paused",18,Cyan,Align::Left,1,Bold);
    c.text(p+V2{0,24},course.name,fit(course.name,36,width,Display),Paper,Align::Left,1,Display);
    c.rect(p+V2{0,82},{width,1},Paper,.17f);
    c.text(p+V2{0,100},"Position",17,Silver);
    c.text(p+V2{width,100},finished ? "Total time" : "Race time",17,Silver,Align::Right);
    const std::string place=std::to_string(race.place)+" / "+std::to_string(Race::Field);
    c.text(p+V2{0,121},place,36,finished ? Yellow : Paper,Align::Left,1,Display);
    c.text(p+V2{width,121},duration(finished ? race.player.finish : std::max(0.f,race.elapsed)),
           36,Paper,Align::Right,1,Display);
    p.y+=178;
    if (finished) {
        c.rect(p,{width,1},Paper,.17f);
        p.y+=15;
        for (int i=0;i<count;++i) {
            c.text(p,"Lap "+std::to_string(i+1),20,Silver);
            c.text(p+V2{width,0},duration(laps[i]),20,Paper,Align::Right,1,Display);
            p.y+=34;
        }
        const float best=laps.empty() ? race.player.finish : *std::min_element(laps.begin(),laps.end());
        c.text(p,"Best lap",20,Cyan,Align::Left,1,Bold);
        c.text(p+V2{width,0},duration(best),20,Cyan,Align::Right,1,Display);
        p.y+=42;
        c.rect(p,{width,1},Paper,.17f);
        p.y+=21;
    }
    c.text(p,game.gamepad ? "D-pad up/down   Move" : "W / S   Move",16,Silver);
    c.text(p+V2{width,0},game.gamepad ? "A   Select" : "Space   Select",16,Silver,Align::Right);
    p.y+=32;
    if (!finished) {
        actionButton(c,game,p,width,0,Action::Back,"Resume",game.gamepad ? "B" : "Esc");
        p.y+=56;
    }
    actionButton(c,game,p,width,finished ? 0 : 1,Action::RestartRace,"Restart race");
    actionButton(c,game,p+V2{0,56},width,finished ? 1 : 2,Action::ExitRace,"Exit race");
}
} // namespace

void raceMenu(Canvas& c,const Game& game) {
    const int index=game.race.course;
    if (!game.city || index<0 || index>=int(game.city->courses.size())) return;
    const Course& course=game.city->courses[index];
    if (game.race.active) raceBreak(c,game,course);
    else briefing(c,game,course);
}
} // namespace night

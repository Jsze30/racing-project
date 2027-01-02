#include "NSGame.h"
#include <bit>
#include <functional>
#include <cstdio>

namespace night {
// NSRaceHud.cpp, shared with the finish.
float raceBand(Canvas& c,const Game& game,V2 head,float pane);
std::string raceResult(const Game& game);
void plate(Canvas& c,V2 at,V2 size,RGB color,float alpha);
std::string ordinal(int place);
std::string raceSplit(float finish,float reference);
float nearestFinish(const Race& race);

namespace {
constexpr RGB Ink=0x0d1219, Paper=0xf8fbff, Silver=0xccd4de, Cyan=0x8cf4ec, Yellow=0xffdc58, Coral=0xff8064, Amber=0xffb567;
constexpr auto Bold=Typeface::Emphasis, Display=Typeface::Display;
#include "NSGlyphs.inl"

float textWidth(std::string_view text,float size,Typeface face,int fallback=800) {
    int advance=0;
    for (unsigned char ch:text)
        if ((ch&0xc0)!=0x80) advance+=ch>=32 && ch<127 ? GlyphAdvance[int(face)][ch-32] : fallback;
    return .00084f*advance*size;
}

float fit(std::string_view text,float size,float width,Typeface face,int fallback=800) {
    return std::min(size,width/std::max(.001f,textWidth(text,1,face,fallback)));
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

} // namespace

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

namespace {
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
};

void preview(Canvas& c,const City& city,const Course& course,V2 p,V2 size,bool panel=true) {
    if (panel) c.glass(p,size,23,.78f);
    if (course.route.line.size()<2) return;
    Track track(course,size-V2{64,56});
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
void contacts(Canvas& c,const Track& track,const Game& game,V2 car,V2 low,V2 high) {
    const Race& race=game.race;
    constexpr int Most=Race::Field-1;
    constexpr float Pitch=4.7f,Clear=9.2f,Touch=7.2f,Reach=13;
    const float lap=track.course.length()*track.scale;
    struct Contact {float x=0,shown=0,side=0; int id=-1;}; // x in pixels along the course.
    std::array<int,Most> rank;
    int Count=0;
    for (int i=0;i<Most;++i) if (race.rivals[i].racing()) rank[Count++]=i;
    std::array<Contact,Race::Field> field;
    const auto all=std::span(field).first(Count+1);
    std::sort(rank.begin(),rank.begin()+Count,[&](int a,int b) {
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
        std::array<Block,Most> blocks;
        std::array<float,Most> offsets;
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
    std::array<V2,Most> places;
    std::array<int,Most> ids;
    int count=0;
    const auto dots=std::span(places).first(Count);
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
        ids[count]=a.id;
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
    for (int i=0;i<Count;++i) {
        const auto& r=race.rivals[ids[i]];
        c.rect(dots[i]-V2{3.3f,3.3f},{6.6f,6.6f},r.person() ? Room::colors[game.room.seat(ids[i])] : Coral,r.feed.menu ? .45f : 1.f,3.3f);
    }
}

void keyBadge(Canvas& c,V2 edge,std::string_view key,RGB ink) {
    const float size=std::min(15.f,15*46/keyWidth(key,15)), w=keyWidth(key,15)>30 ? 54.f : 38.f;
    const V2 p=edge-V2{w,13};
    c.rect(p,{w,26},ink,.12f,6);
    keyMark(c,p+V2{w*.5f,13},key,size,ink);
}

void actionButton(Canvas& c,const Game& game,V2 p,float width,int index,Action command,
                  std::string_view name,std::string_view key={},bool main=false) {
    const bool focus=index>=0 && game.selection==index;
    const bool go=command==Action::StartRace || command==Action::JoinEvent;
    const V2 size{width,48};
    if (focus) {
        c.buttons.push_back({p,size,command,index});
        c.rect(p,size,go ? Yellow : Paper,c.buttons.back().contains(c.pointer) ? 1.f : .93f,11);
    } else c.button(p,size,command,index);
    c.describe(name,{},main || go);
    const RGB ink=focus ? Ink : go ? Yellow : Paper;
    c.text(p+V2{15,13},name,20,ink,Align::Left,1,Bold);
    if (!key.empty()) keyBadge(c,p+V2{width-11,24},key,ink);
}

std::string timeLeft(const Game::Invitation& call) {
    return std::to_string(int(std::ceil(call.wait)))+"s";
}

constexpr float SetupRow=40, PlacesRow=56; // The second one also has the best place on every level.

// The way to the next and the previous choice, over the last button.
void arrow(Canvas& c,V2 at,bool next,bool focus,bool end=false) {
    const RGB color=focus ? Ink : Paper;
    if (!end && c.buttons.back().contains(c.pointer)) c.rect(at-V2{17,17},{34,34},color,.13f,8);
    chevron(c,at,{next ? 1.f : -1.f,0},6,2.3f,end ? (focus ? 0xa9b0b8 : 0x4b5662) : color);
}

void rowTitle(Canvas& c,V2 p,V2 size,std::string_view title,float room,bool focus) {
    const auto face=focus ? Bold : Typeface::Label;
    const float letters=fit(title,18,room,face);
    if (focus) c.rect(p,size,Paper,.93f,11);
    c.text(p+V2{15,size.y*.5f-letters/1.8f},title,letters,focus ? Ink : Silver,Align::Left,1,face);
}

void selector(Canvas& c,const Game& game,V2 p,V2 row,int index,std::string_view title,
              std::string_view value,bool first=false,bool last=false,float lift=0) {
    const bool focus=game.selection==index;
    const float left=row.x*.36f,room=row.x-left;
    rowTitle(c,p,row,title,left-15,focus);
    for (int i=0;i<2;++i) {
        const V2 half=p+V2{left+room*.5f*i,0};
        c.buttons.push_back({half,{room*.5f,row.y},i ? Action::Right : Action::Left,index});
        c.describe(title,value).off=i ? last : first;
        if (!first || !last) arrow(c,p+V2{i ? row.x-24 : left+24,row.y*.5f-lift},i,focus,i ? last : first);
    }
    const float size=fit(value,20,room-92,Bold);
    c.text(p+V2{left+room*.5f,row.y*.5f-size*.54f-lift},value,size,focus ? Ink : Paper,Align::Center,1,Bold);
}

// How far a level's name moves up to make room for the places below it.
float placesLift(const Game& game,const Course& course) {
    for (int i=0;i<int(Race::levels.size());++i) if (game.records.place(course,i)) return 9;
    return 0;
}

// The best place on each level already finished, below the level's name. A Chase has a check (Phosphor Check Bold) instead.
void bestPlaces(Canvas& c,V2 centre,const Game& game,const Course& course,bool focus) {
    constexpr float pitch=26,size=14;
    for (int i=0;i<int(Race::levels.size());++i) {
        const V2 at=centre+V2{pitch*(i-.5f*(Race::levels.size()-1)),0};
        const int place=game.records.place(course,i);
        if (!place) continue;
        const float strength=i==game.race.skill ? 1.f : .5f;
        const RGB color=focus ? Ink : place==1 ? Yellow : Paper;
        if (course.pursuit>0) {
            c.line(at+V2{-4,.3f},at+V2{-1.2f,3},2,color);
            c.line(at+V2{-1.2f,3},at+V2{4.2f,-2.8f},2,color);
        } else c.text(at-V2{0,.54f*size},ordinal(place),size,color,Align::Center,strength,Bold);
    }
}

// What the player drives. It leads to the garage.
void vehicleCard(Canvas& c,const Game& game,V2 p,V2 row,int index) {
    const bool focus=game.selection==index;
    const float left=row.x*.36f,room=row.x-left;
    const std::string_view name=spec(game.page().choice).name;
    c.buttons.push_back({p,row,Action::Garage,index});
    c.describe("Vehicle",name);
    const bool hover=c.buttons.back().contains(c.pointer);
    if (hover && !focus) c.rect(p,row,Paper,.13f,11);
    rowTitle(c,p,row,!focus && !hover ? "Vehicle" : game.page().given() ? "Choose color" : "Choose vehicle",left-15,focus);
    const float size=fit(name,20,room-30,Bold);
    c.text(p+V2{left+room*.5f,row.y*.5f-size*.54f},name,size,focus ? Ink : Paper,Align::Center,1,Bold);
}

// The friends to ask, those who are left out dimmed and crossed out. The hint below names the one in focus.
void guests(Canvas& c,const Game& game,V2 p,V2 row,bool focus) {
    constexpr float size=17,mark=18,gap=6;
    const auto seats=game.invitees();
    const int chosen=game.chosen();
    float names=0;
    for (int seat:seats) if (seat<Room::Seats) names+=gap+textWidth(game.room.name(seat),size,Bold);
    // Laid out as if everyone could be chosen, so that nothing moves when they can.
    const float room=row.x-88;
    const auto total=[&](bool named,float pad,std::string_view all) {
        return std::popcount(game.race.friends)*(mark+2*pad)+names*named+2*pad+textWidth(all,size,Bold);
    };
    const bool named=total(true,7,"All")<=room;
    const float pad=named ? 7.f : 4.f;
    const std::string_view all=named && total(true,pad,"Everyone")<=room ? "Everyone" : "All";
    float x=std::min(.36f*row.x,row.x-8-total(named,pad,all));
    std::string title="Invite";
    if (!named) {
        const int invited=std::popcount(unsigned(game.race.friends&game.room.wanted));
        title+=" "+std::to_string(invited)+"/"+std::to_string(std::popcount(game.race.friends));
    }
    rowTitle(c,p,row,title,x-20,focus);
    for (int seat:seats) {
        const bool person=seat<Room::Seats,on=!person || ((game.room.wanted>>seat)&1);
        const std::string name=!person ? std::string(all) : named ? game.room.name(seat) : "";
        const float letters=textWidth(name,size,Bold),before=pad+(person ? mark+gap*named : 0.f);
        const Canvas::Button cell{p+V2{x,5},{before+letters+pad,row.y-10},Action(int(Action::Pick1)+seat),game.race.startRow()-1};
        c.buttons.push_back(cell);
        c.describe("Invite "+(person ? Room::plain(seat) : "everyone"),!person ? "" : on ? "On" : "Off"); // Their names stay on the Mac.
        if ((focus && seat==chosen) || cell.contains(c.pointer)) c.rect(cell.p,cell.size,focus ? Ink : Paper,.16f,8);
        const RGB ink=on ? (focus ? Ink : Paper) : focus ? 0x8b939c : 0x7c8794;
        if (person) c.friendMark(p+V2{x+pad+9,.5f*row.y},seat,!on);
        c.text(p+V2{x+before,.5f*row.y-.54f*size},name,size,ink,Align::Left,1,Bold);
        // The letters themselves are narrower than the space that is kept for them.
        if (!on) c.line(p+V2{x+pad-1,.5f*row.y+1},p+V2{x+before+.87f*letters+1,.5f*row.y+1},2,ink);
        x+=cell.size.x;
    }
}

// Who is on this side of a Chase. A click sends them to the other one.
void side(Canvas& c,const Game& game,V2 p,V2 row,int index,std::string_view title,bool fleeing) {
    constexpr float size=17,mark=18,gap=6,pad=7;
    const bool focus=game.selection==index;
    const auto seats=game.team(fleeing);
    const auto nameOf=[&](int seat) {return seat==game.room.self ? std::string("You") : game.room.name(seat);};
    const float left=.36f*row.x;
    float names=0;
    for (int seat:seats) names+=mark+gap+2*pad+textWidth(nameOf(seat),size,Bold);
    const bool named=names<=row.x-left-8;
    rowTitle(c,p,row,title,left-15,focus);
    float x=left+(named ? 0.f : std::min(0.f,row.x-left-8-seats.size()*(mark+2*pad)));
    for (int seat:seats) {
        const std::string name=named ? nameOf(seat) : "";
        const float before=pad+mark+gap*named;
        const Canvas::Button cell{p+V2{x,5},{before+textWidth(name,size,Bold)+pad,row.y-10},Action(int(Action::Pick1)+seat),index};
        c.buttons.push_back(cell);
        c.describe(std::string(title)+": "+(seat==game.room.self ? "You" : Room::plain(seat))); // Their names stay on the Mac.
        if ((focus && seat==game.moving(fleeing)) || cell.contains(c.pointer)) c.rect(cell.p,cell.size,focus ? Ink : Paper,.16f,8);
        c.friendMark(p+V2{x+pad+9,.5f*row.y},seat);
        c.text(p+V2{x+before,.5f*row.y-.54f*size},name,size,focus ? Ink : Paper,Align::Left,1,Bold);
        x+=cell.size.x;
    }
}

// Phosphor Gear Six Bold.
void gear(Canvas& c,V2 centre,float size,RGB color) {
    const auto at=[&](float degrees,float radius) {return centre+dir(degrees*Pi/180)*(radius*size/256);};
    const auto stroke=[&](V2 a,V2 b) {c.line(a,b,size*.09f,color);};
    for (int i=0;i<6;++i) {
        const float notch=60.f*i-90;
        stroke(at(notch,80),at(notch+19,102));
        stroke(at(notch+19,102),at(notch+41,102));
        stroke(at(notch+41,102),at(notch+60,80));
    }
    for (int i=0;i<12;++i) stroke(at(30.f*i,40),at(30.f*(i+1),40));
}

// Settings as a square, for beside another button.
void settingsButton(Canvas& c,const Game& game,V2 p,float size) {
    const int row=game.race.settingsRow();
    actionButton(c,game,p,size,row,Action::Settings,"");
    c.describe("Settings");
    gear(c,p+V2{.5f*size,24},25,game.selection==row ? Ink : Paper);
}

// Default handling on dry pavement, without nitro.
struct Figures {
    float top=0,sprint=0,stop=0,corner=0; // To 60 mph, back to rest and in a turn at 60 mph.
    std::array<float,4> shares(bool bike) const;
};

const Figures& figures(Model model) {
    static std::array<Figures,ModelCount> known{};
    Figures& f=known[int(model)];
    if (f.top>0) return f;
    const Spec& s=spec(model);
    const City& city=trialPad();
    const auto drive=[&](Vehicle& v,const Controls& controls) {integrateVehicle(v,controls,city,FixedDt,0);};
    constexpr float sixty=60.f*MetersPerMile/3600.f;
    Vehicle v=spawnVehicle(model,{city.roads.front().at(1000),0,0});
    for (int i=0;i<24;++i) drive(v,{.brake=1});
    for (;v.speed()<sixty && f.sprint<20;f.sprint+=FixedDt) drive(v,{.throttle=1});
    Vehicle turning=v;
    const float limit=rackShare(s,{},sixty,0,1);
    const V3 from=v.p;
    for (int i=0;i<1200 && v.speed()>.2f;++i) drive(v,{.brake=1});
    f.stop=len(v.p-from);
    // Let the chassis settle after launch and hold speed through the turn.
    const int settle=s.bike ? 24 : 60,held=s.bike ? 36 : 40;
    for (int i=0;i<settle+held;++i) {
        const V2 before=turning.velocity.xy();
        const float gas=s.bike ? .5f : sat(.25f+.6f*(sixty-len(before)));
        drive(turning,{.steer=-limit,.throttle=gas});
        if (i>=settle) f.corner+=std::abs(cross(unit(before),turning.velocity.xy()-before))/(held*FixedDt*Gravity);
    }
    for (f.top=s.maxSpeed;f.top>1 && driveLimit(s,{},f.top,0)<=0;) f.top-=.2f;
    return f;
}

std::array<float,4> Figures::shares(bool bike) const {
    // Compare each discipline with the best measured result on the same number of wheels.
    const auto fastest=[](bool bikes) {
        Figures peak=figures(bikes ? Model::Kite : Model::Kestrel);
        for (int i=0;i<ModelCount;++i) {
            if (spec(Model(i)).bike!=bikes || everyday(Model(i))) continue;
            const Figures& f=figures(Model(i));
            peak.top=std::max(peak.top,f.top);
            peak.sprint=std::min(peak.sprint,f.sprint);
            peak.stop=std::min(peak.stop,f.stop);
            peak.corner=std::max(peak.corner,f.corner);
        }
        return peak;
    };
    static const Figures cars=fastest(false),bikes=fastest(true);
    const Figures& best=bike ? bikes : cars;
    return {top/best.top,sprint>0 ? best.sprint/sprint : 0,stop>0 ? best.stop/stop : 0,corner/best.corner};
}

struct Stat {std::string label; std::string value; RGB color=Paper;};

// Share the leftover width between columns so both edges stay flush.
void statRow(Canvas& c,V2 p,float width,float size,std::vector<Stat> stats) {
    const auto extent=[](const Stat& s,float height) {
        return std::max(textWidth(s.label,18,Typeface::Label),textWidth(s.value,height,Display));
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
        c.text(at,s.label,18,Silver,end ? Align::Right : Align::Left);
        c.text(at+V2{0,22},s.value,size,s.color,end ? Align::Right : Align::Left,1,Display);
        p.x+=extent(s,size)+gap;
    }
}

std::string_view role(const Race& race) {
    return race.mode==Race::Mode::Chase ? "Chase" : "Escape";
}

float setupHeight(int rows) {return rows*SetupRow+100;} // Without the course.

void setup(Canvas& c,const Game& game,V2 p,float width) {
    const Race& race=game.page();
    const int top=int(Race::levels.size())-1,lowest=race.lowest(),skill=std::clamp(race.skill,lowest,top);
    const int heading=race.tag() || race.joins>=0 ? 0 : 1; // The course has its place above the rows.
    int index=heading;
    const bool places=race.setupRows().size()>1 && !race.tag();
    c.rect(p,{width,(race.startRow()-heading)*SetupRow+(places ? PlacesRow-SetupRow : 0)},Paper,.07f,11);
    // The focused row covers the hairlines on both of its edges.
    const auto edge=[&] {if (index>heading && game.selection!=index && game.selection!=index-1) c.rect(p+V2{15,0},{width-30,1},Paper,.12f);};
    auto row=[&](std::string_view title,std::string_view value,bool first=false,bool last=false,float height=SetupRow,float lift=0) {
        edge();
        selector(c,game,p,{width,height},index++,title,value,first,last,lift);
        p.y+=height;
    };
    // A Chase with friends always ends, and its usual head start is another.
    const bool together=game.wanting();
    const int longest=together ? Race::Endless-1 : Race::Endless,limit=std::min(race.duration,longest);
    for (const auto setting:race.setupRows()) switch (setting) {
    case Race::Setup::Course: break;
    case Race::Setup::Role: row("Role",role(race)); break;
    case Race::Setup::Vehicle:
        edge();
        vehicleCard(c,game,p,{width,SetupRow},index++);
        p.y+=SetupRow;
        break;
    case Race::Setup::Skill: {
        const bool fixed=together && race.tag(),showPlaces=!race.tag() && !together;
        const Course* course=showPlaces ? &game.city->courses[race.course] : nullptr;
        const auto value=fixed || (together && skill==Race::Off) ? "Friends only" : skill==Race::Off ? "Off" : Race::levels[skill];
        row(together ? "Rivals" : "Rival skill",value,fixed || skill==lowest,fixed || skill==top,
            places ? PlacesRow : SetupRow,course ? placesLift(game,*course) : 0);
        if (course) bestPlaces(c,p+V2{.68f*width,-14},game,*course,game.selection==index-1);
        break;
    }
    case Race::Setup::Ghost: {
        const Course& course=game.city->courses[race.course];
        const auto* earlier=game.records.earlier(course,race.choice,race.density());
        const auto* best=game.records.best(course,race.choice,race.density());
        if (together) row("Your ghost","Off",true,true);
        else if (!race.ghost.on) row("Your ghost","Off");
        else if (earlier && race.ghost.earlier) row("Your ghost","Earlier  "+raceTime(earlier->time));
        else row("Your ghost",best ? "On" : earlier ? "New runs" : "No run yet");
        break;
    }
    case Race::Setup::Barricades: row("Barricades",race.barricades ? "On" : "Off"); break;
    case Race::Setup::Limit:
        row("Time limit",limit==Race::Endless ? "Endless" : std::to_string(Race::minutes[limit])+(Race::minutes[limit]==1 ? " minute" : " minutes"),
            limit<=0,limit==longest);
        break;
    case Race::Setup::Head: {
        const float head=together ? (race.head>0 ? race.head : Race::FriendHead) : race.headStart();
        char seconds[24];
        if (!together && race.head<=0) std::snprintf(seconds,sizeof(seconds),"Auto (%g s)",head);
        else std::snprintf(seconds,sizeof(seconds),"%g second%s",head,head==1 ? "" : "s");
        row("Head start",seconds,together ? head<=Race::Heads.front() : race.head<=0,head>=Race::Heads.back());
        break;
    }
    case Race::Setup::Traffic: row("Traffic",Game::densities[int(race.density())]); break;
    case Race::Setup::Friends: row("Friends drive",race.own ? "Their own" : "Your vehicle"); break;
    case Race::Setup::Hunters: case Race::Setup::Runners: {
        const bool fleeing=setting==Race::Setup::Runners;
        edge();
        side(c,game,p,{width,SetupRow},index++,fleeing ? "Escape" : "Chase",fleeing);
        p.y+=SetupRow;
        break;
    }
    case Race::Setup::Invite:
        if (std::has_single_bit(race.friends)) {
            row("Invite "+game.room.name(game.chosen()),game.wanting() ? "On" : "Off");
            for (auto b=c.buttons.end()-2;b!=c.buttons.end();++b) b->label="Invite "+Room::plain(game.chosen());
        } else {
            edge();
            guests(c,game,p,{width,SetupRow},game.selection==index++);
            p.y+=SetupRow;
        }
        break;
    }
    p.y+=14;
    const auto both=[&](Action first,Action second) {return std::string(game.key(first))+" / "+std::string(game.key(second));};
    std::string keys=game.gamepad ? "D-pad   Move / adjust" : both(Action::Prev,Action::Next)+"   Move       "+both(Action::Left,Action::Right)+"   Adjust";
    if (race.joins>=0) keys=(game.gamepad ? "D-pad" : both(Action::Prev,Action::Next))+"   Move";
    if (!together && game.lostInvite && race.joins<0) keys=race.friends ? "Choose another friend" : "Go back and reopen setup";
    if (std::popcount(race.friends)>1 && game.selection==race.startRow()-1) {
        const int seat=game.chosen();
        const auto toggle=seat==Room::Seats ? "Invite all" : (((game.room.wanted>>seat)&1) ? "Remove " : "Invite ")+game.room.name(seat);
        keys=(game.gamepad ? "D-pad" : both(Action::Left,Action::Right))+"       "+std::string(game.key(Action::Confirm))+"   "+toggle;
    }
    if (race.joins<0 && race.tag() && race.friends && game.selection<race.startRow()-1 && game.selection>=race.startRow()-3) {
        const bool fleeing=game.selection==race.startRow()-2;
        const int seat=game.moving(fleeing);
        if (seat>=0) keys=(game.gamepad ? "D-pad" : both(Action::Left,Action::Right))+"       "+std::string(game.key(Action::Confirm))+"   "+
            (seat==game.room.self ? "You" : game.room.name(seat))+" to "+(fleeing ? "Chase" : "Escape");
    }
    const bool launchCar=race.needsLaunchCar(*game.city);
    if (launchCar) keys="Jump races need class C or higher.";
    c.text(p,keys,fit(keys,15,width-90,Typeface::Label),launchCar ? Yellow : Silver);
    c.text(p+V2{width,0},std::string(game.key(Action::Back))+"   Back",15,Silver,Align::Right);
    c.buttons.push_back({p+V2{width-90,-9},{90,32},Action::Back,-1});
    c.describe("Back");
    p.y+=38;
    if (race.joins>=0) {
        actionButton(c,game,p,width,index,Action::JoinEvent,launchCar ? "Garage" : race.tag() ? "Join Chase" : "Join race",
                     game.selection==index ? game.key(Action::Confirm) : "");
        return;
    }
    const auto key=game.key(Action::Confirm);
    if (race.friends || game.lostInvite) {
        const bool blocked=!together && game.lostInvite;
        const float small=48;
        const auto first=c.items.size();
        actionButton(c,game,p,width-small-10,index,Action::StartRace,
                     launchCar ? "Garage" : together ? "Invite & wait" : blocked ? "Friend left" : "Start solo",!blocked && game.selection==index ? key : "");
        if (blocked) {
            c.buttons.back().off=true;
            for (auto i=first;i<c.items.size();++i) c.items[i].alpha*=.55f;
        }
        settingsButton(c,game,p+V2{width-small,0},small);
        return;
    }
    const float split=width*.54f;
    actionButton(c,game,p,split-5,index,Action::StartRace,launchCar ? "Garage" : "Start",game.selection==index ? key : "");
    actionButton(c,game,p+V2{split+5,0},width-split-5,race.settingsRow(),Action::Settings,"Settings",
                 game.selection==race.settingsRow() ? key : "");
}

constexpr float Inset=22, PanelWidth=RaceWidth-2*Inset;

// Where the free view beside a panel begins, and how wide it is.
V2 beside(const Canvas& c,const Game& game) {
    const float left=game.panelEdge(c.width)+26;
    return {left,c.width-garageInset(c.width)-left};
}

void courseMap(Canvas& c,const Game& game,const Course& course) {
    const V2 view=beside(c,game),size{std::min(view.y,330.f),206};
    preview(c,*game.city,course,{view.x+(view.y-size.x)*.5f,28},size);
}

} // namespace

int Game::garageClass(int row) const {
    if (planeMenu()) return listing(Mode::Plane,row).kind%skyport::ClassesPerFamily;
    if (craftMenu()==Mode::Boat) return listing(Mode::Boat,row).kind;
    // Grade cars and bikes independently on the four displayed measurements.
    // Speed and launch carry most of the weight, with braking and grip counting on tighter streets.
    static const auto grades=[] {
        std::array<int,ModelCount> result{};
        std::array<float,ModelCount> score{};
        for (bool bike:{false,true}) {
            std::vector<int> order;
            for (int i=0;i<ModelCount;++i) {
                if (spec(Model(i)).bike!=bike || everyday(Model(i))) continue;
                const auto [speed,launch,braking,grip]=figures(Model(i)).shares(bike);
                score[i]=.40f*speed+.25f*launch+.15f*braking+.20f*grip;
                order.push_back(i);
            }
            std::stable_sort(order.begin(),order.end(),[&](int a,int b) {return score[a]<score[b];});
            const int first=bike ? 0 : 1; // Cars reserve index zero for D.
            for (std::size_t i=0;i<order.size();++i) result[order[i]]=first+int(i*RankedClasses.size()/order.size());
        }
        return result;
    }();
    return grades[std::size_t(row)];
}

namespace {
struct Ability {std::string_view label; std::string value; float share;};

std::string figure(const char* format,float value) {
    char number[16];
    std::snprintf(number,sizeof(number),format,value);
    return number;
}

void abilities(Canvas& c,const Game& game,const std::array<Ability,4>& list) {
    constexpr float gap=26,row=58;
    const auto [left,room]=beside(c,game);
    const float width=std::min(room,640.f);
    const int columns=width<430 ? 2 : 4;
    const V2 size{width,2*Inset+row*float(4/columns)-10};
    const V2 origin{left+(room-width)*.5f,c.height-34-size.y};
    const float each=(width-2*Inset-gap*float(columns-1))/float(columns);
    float label=18,value=22; // One size for all four.
    for (const Ability& a:list) {
        label=fit(a.label,label,each,Typeface::Label);
        value=fit(a.value,value,each,Display);
    }
    c.glass(origin,size,23,.78f);
    for (int i=0;i<4;++i) {
        const V2 at=origin+V2{Inset+(each+gap)*float(i%columns),Inset-5+row*float(i/columns)};
        c.text(at,list[i].label,label,Silver);
        c.text(at+V2{0,21},list[i].value,value,Paper,Align::Left,1,Display);
        c.rect(at+V2{0,49},{each,4},Paper,.16f,2);
        c.rect(at+V2{0,49},{each*clamp(list[i].share,.05f,1.f),4},Cyan,1,2);
    }
}
} // namespace

void abilities(Canvas& c,const Game& game,Model model) {
    const Figures& f=figures(model);
    const auto shares=f.shares(spec(model).bike);
    abilities(c,game,{{{"Top speed",figure("%.0f mph",f.top*3600/MetersPerMile),shares[0]},
        {"0-60 mph",figure("%.1f s",f.sprint),shares[1]},{"60-0 mph",figure("%.0f ft",f.stop/MetersPerFoot),shares[2]},
        {"Cornering",figure(everyday(model) ? "%.2f g" : "%.1f g",f.corner),shares[3]}}});
}

// The best of each family fills a bar.
void abilities(Canvas& c,const Game& game,Mode craft,int index) {
    const auto rate=[](auto& fleet,const auto& own,std::string_view label,const char* format,float unit,auto member) {
        const float best=std::invoke(member,std::ranges::max(fleet,{},member));
        const float value=std::invoke(member,own);
        return Ability{label,figure(format,value*unit),value/best};
    };
    constexpr float mph=3600/MetersPerMile;
    if (craft==Mode::Plane) {
        if (index<0 || index>=Game::craftCount(craft)) return;
        using skyport::Airframe;
        using Pilot=Airfield::Pilot;
        const auto model=skyport::planeAt(index);
        const auto family=skyport::family(model);
        auto all=skyport::familyAirframes(family);
        const Airframe& own=skyport::airframe(model);
        // Compare ordinary full-stick rates at 1 g, before high speed reduces pitch authority.
        const auto pitch=[](const Airframe& type){return degrees(Pilot::flightPitch(type,Pilot::ApproachPace));};
        const auto roll=[](const Airframe& type){return degrees(Pilot::rollLimit(type,Pilot::ApproachPace,1));};
        const bool rotor=skyport::rotorcraft(model);
        abilities(c,game,{{rate(all,own,"Top speed","%.0f mph",mph,&Airframe::top),
            rotor ? rate(all,own,"Acceleration","%.1f g",1/Gravity,&Airframe::thrust) :
                rate(all,own,"Acceleration","%.1f g",1/Gravity,[](const Airframe& type){return planePull(type,0,Shelf,0,0);}),
            rotor ? rate(all,own,"Climb","%.0f ft/s",1/MetersPerFoot,[](const Airframe& type){return skyport::climbSpeed(type);}) :
                rate(all,own,"Pitch","%.0f deg/s",1,pitch),
            rotor ? rate(all,own,"Roll","%.0f deg/s",1,&Airframe::rollRate) : rate(all,own,"Roll","%.0f deg/s",1,roll)}});
        return;
    }
    const Hull& own=Hulls[std::size_t(index)];
    auto weight=own.mass<20000 ? rate(Hulls,own,"Weight","%.0f lb",1/.45359237f,&Hull::mass) : rate(Hulls,own,"Weight","%.0f tons",1/907.18474f,&Hull::mass);
    weight.share=std::cbrt(weight.share); // From a jet ski to a ship, as their lengths compare.
    abilities(c,game,{{rate(Hulls,own,"Top speed","%.0f mph",mph,&Hull::top),
        rate(Hulls,own,"Acceleration","%.1f g",1/Gravity,&Hull::launch),
        rate(Hulls,own,"Cruise turn","%.0f deg/s",degrees(1.f),[](const Hull& h){return boatTurn(h,.7f*h.top);}),weight}});
}

namespace {

// Setup and results share one place on the left, so the car keeps the rest of the view.
V2 panelOrigin(const Canvas& c,float height,float below) {return {garageInset(c.width),(c.height-height-below)*.5f};}

V2 sidePanel(Canvas& c,float height,float below=0) {
    const V2 origin=panelOrigin(c,height,below);
    c.glass(origin,{RaceWidth,height},23,.78f);
    return origin+V2{Inset,Inset};
}

void heading(Canvas& c,V2 p,float width,std::string_view caption,std::string_view title,float size=44,RGB color=Paper,RGB accent=Cyan) {
    c.text(p-V2{0,3},caption,fit(caption,17,width,Bold),accent,Align::Left,1,Bold);
    c.text(p+V2{0,20},title,fit(title,size,width,Display),color,Align::Left,1,Display);
}

void chaseBriefing(Canvas& c,const Game& game) {
    constexpr float rules=88;
    const float height=2*Inset+rules+setupHeight(game.race.startRow());
    const V2 p=sidePanel(c,height);
    if (game.room.together()) menuNotice(c,game,p-V2{Inset,Inset},{RaceWidth,height});
    const bool chase=game.race.mode==Race::Mode::Chase;
    const bool endless=game.race.endless() && !game.wanting();
    const float best=game.wanting() ? 0.f : game.chaseBest();
    const float earlier=game.wanting() ? 0.f : game.chaseBest(true);
    const auto score=[&](float value) {return endless && chase ? std::to_string(int(value)) : raceTime(value);};
    std::string rule=endless ? (chase ? "Every catch adds "+std::to_string(int(Race::Reward)) : "Another hunter every "+std::to_string(int(Race::Relief)))+" seconds."
        : chase ? game.team(true).size()>1 ? "Tag everyone who escapes. They leave first." : "Tag your rival, who leaves first." : "Stay untagged. You leave first.";
    if (best>0) rule+="   Best "+score(best);
    if (earlier>0) rule+="   Earlier "+score(earlier);
    c.title=role(game.race);
    c.text(p-V2{0,5},c.title,44,Paper,Align::Left,1,Display);
    c.text(p+V2{0,50},rule,fit(rule,17,PanelWidth,Typeface::Label),Silver);
    setup(c,game,p+V2{0,rules},PanelWidth);
    abilities(c,game,game.race.choice);
}

// Keep the same deadline in view while the guest picks a car and color.
void joining(Canvas& c,const Game& game) {
    constexpr float title=112;
    const Race& race=game.page();
    const float height=2*Inset+title+setupHeight(race.startRow());
    const V2 p=sidePanel(c,height);
    c.title=race.tag() ? "Chase" : std::string(game.city->courses[race.course].name);
    const auto call=game.invitation(race.joins);
    if (call && !call->running) {
        c.note=timeLeft(*call);
        c.text(p+V2{PanelWidth,-6},c.note,22,Yellow,Align::Right,1,Display);
    } else if (game.noticeTime>0) menuNotice(c,game,p-V2{Inset,Inset},{RaceWidth,height});
    heading(c,p,PanelWidth,game.room.name(race.joins),c.title,38,Paper,Room::colors[race.joins]);
    std::string rules;
    if (race.tag()) {
        rules=std::string(race.mode==Race::Mode::Chase ? "You chase" : "You escape")+"   /   "+std::to_string(Race::minutes[race.duration])+" min   /   "+std::to_string(int(race.head))+"s head start";
    } else {
        rules=race.skill==Race::Off ? "Friends only" : std::string(Race::levels[race.skill])+" rivals";
        if (!race.closed) {
            rules+="   /   Traffic "+std::string(Game::densities[int(race.density())]);
            if (race.barricades) rules+="   /   Barricades";
        }
    }
    c.text(p+V2{0,73},rules,fit(rules,17,PanelWidth,Typeface::Label),Silver);
    setup(c,game,p+V2{0,title},PanelWidth);
    if (!race.tag()) courseMap(c,game,game.city->courses[race.course]);
    abilities(c,game,race.choice);
}

std::string difficulty(const Course& course) {
    constexpr std::string_view ratings[]{"Easy","Moderate","Challenging","Hard","Expert"};
    return std::string(ratings[std::clamp(course.rating,1,int(std::size(ratings)))-1]);
}

void briefing(Canvas& c,const Game& game,const Course& course) {
    const Race& race=game.race;
    constexpr float facts=82, stats=60;
    const int rows=race.startRow()-1,most=int(race.setupRows(false).size())-1;
    const float below=game.room.together() ? 40.f : 0.f,height=2*Inset+facts+stats+setupHeight(rows)+PlacesRow-SetupRow;
    // Race tracks have no traffic. The arrows stay where they are when the panel gets shorter for one.
    V2 p=sidePanel(c,height,below+(most-rows)*SetupRow);
    if (below>0) menuNotice(c,game,p-V2{Inset,Inset},{RaceWidth,height});
    const bool focus=game.selection==0;
    c.title="Race";
    if (focus) c.rect(p-V2{12,11},{PanelWidth+24,facts-3},Paper,.93f,11);
    for (int i=0;i<2;++i) {
        const V2 at=p+V2{PanelWidth-(i ? 10.f : 50.f),5};
        c.buttons.push_back({at-V2{20,16},{40,32},i ? Action::Right : Action::Left,0});
        c.describe("Course",course.name);
        arrow(c,at,i,focus);
    }
    heading(c,p,PanelWidth,std::string(zoneName(course.zone))+(course.circuit ? "   /   Circuit" : "   /   Sprint"),course.name,38,
            focus ? Ink : Paper,focus ? Ink : Cyan);
    char miles[32];
    std::snprintf(miles,sizeof(miles),"%.2f mi",course.length()*course.laps/MetersPerMile);
    p.y+=facts;
    const auto* best=game.records.best(course,race.choice,race.density());
    const auto* earlier=game.records.earlier(course,race.choice,race.density());
    std::vector<Stat> factsRow{{"Distance",miles},{"Laps",std::to_string(course.laps)},{"Difficulty",difficulty(course)}};
    if (earlier) factsRow.push_back({"Earlier best",raceTime(earlier->time)});
    if (best) factsRow.push_back({"Your best",raceTime(best->time)});
    else if (!earlier) factsRow.push_back({"Your best","-:--.--",Silver});
    statRow(c,p,PanelWidth,22,std::move(factsRow));
    setup(c,game,p+V2{0,stats},PanelWidth);
    courseMap(c,game,course);
    abilities(c,game,game.race.choice);
}

void craftBriefing(Canvas& c,const Game& game) {
    const Race& race=game.race;
    const Course& course=*race.craft;
    const bool flight=game.pilot.active,chase=race.tag();
    const auto craft=game.pilot.plane.craft;
    const std::string type=!flight ? "Boat" : skyport::drone(craft) ? "Drone" :
                           skyport::helicopter(craft) ? "Helicopter" : "Plane";
    c.title=type+(chase ? " chase" : " race");
    const auto model=flight ? skyport::airframe(craft).name : hullOf(game.skipper.boat.vessel).name;
    const float width=std::min(470.f,c.width-104);
    const V2 size{width+2*Inset,std::min(c.height-60,626.f)},origin=(V2{c.width,c.height}-size)*.5f;
    c.glass(origin,size,23,.82f);
    V2 p=origin+V2{Inset,Inset};
    const auto key=game.key(Action::Back);
    c.text(p,c.title,18,chase ? Coral : Cyan,Align::Left,1,Bold);
    c.text(p+V2{width,0},std::string(key)+"   Back",16,Silver,Align::Right);
    c.buttons.push_back({p+V2{width-88,-8},{88,32},Action::Back,-1});
    c.describe("Back");
    p.y+=34;
    const bool focus=game.selection==0;
    if (focus) c.rect(p,{width,52},Paper,.95f,11);
    for (int i=0;i<2;++i) {
        c.buttons.push_back({p+V2{i*.5f*width,0},{width*.5f,52},i ? Action::Right : Action::Left,0});
        c.describe("Course",course.name);
        arrow(c,p+V2{i ? width-23 : 23,26},i,focus);
    }
    const float title=fit(course.name,34,width-84,Display);
    c.text(p+V2{width*.5f,26-.55f*title},course.name,title,focus ? Ink : Paper,Align::Center,1,Display);
    p.y+=60;
    const float height=size.y-398;
    c.rect(p,{width,height},Ink,.6f,12);
    preview(c,*game.city,course,p,{width,height},false);
    p.y+=height+14;
    const float best=game.records.score(game.craftRecord(),race.skill);
    statRow(c,p,width,23,{{"Difficulty",difficulty(course)},
        chase ? Stat{"Time limit",raceTime(course.pursuit),Coral} : Stat{"Distance",distanceLabel(course.length()*course.laps)},
        chase ? Stat{"Objective",flight ? "Shoot down" : "Tag",Cyan} : Stat{"Gates",std::to_string(course.checkpoints.size()*course.laps),Cyan},
        {"Your best",best>0 ? raceTime(best) : "-:--.--",best>0 ? Paper : Silver}});
    p.y+=59;
    const auto story=course.story;
    const bool wrap=textWidth(story,17,Typeface::Label)>width;
    auto split=wrap ? story.find(' ',story.size()/2) : story.npos;
    if (wrap && split==story.npos) split=story.rfind(' ');
    const auto line=story.substr(0,split),rest=split==story.npos ? std::string_view{} : story.substr(split+1);
    const float textSize=std::min(fit(line,17,width,Typeface::Label),fit(rest,17,width,Typeface::Label));
    c.text(p,line,textSize,Paper);
    if (!rest.empty()) c.text(p+V2{0,21},rest,textSize,Paper);
    p.y+=53;
    c.text(p,"Vehicle",17,Silver);
    c.text(p+V2{width,0},model,fit(model,18,width-100,Bold),Paper,Align::Right,1,Bold);
    p.y+=31;
    const auto level=race.solo() ? std::string_view("Time trial") : Race::levels[race.skill];
    selector(c,game,p,{width,PlacesRow},1,chase ? "Target skill" : "Rival skill",level,
             race.skill==race.lowest(),race.skill+1==int(Race::levels.size()),race.solo() ? 0 : placesLift(game,course));
    if (!race.solo()) bestPlaces(c,p+V2{.68f*width,PlacesRow-14},game,course,game.selection==1);
    p.y+=67;
    const int start=race.startRow(),settings=race.settingsRow();
    actionButton(c,game,p,width*.57f-5,start,Action::StartRace,chase ? "Start chase" : "Start race",
                 game.selection==start ? game.key(Action::Confirm) : "");
    actionButton(c,game,p+V2{width*.57f+5,0},width*.43f-5,settings,Action::Settings,"Settings",
                 game.selection==settings ? game.key(Action::Confirm) : "");
}

void pausePanel(Canvas& c,const Game& game,const Course* course) {
    const Race& race=game.race;
    const bool tag=race.tag();
    constexpr float width=400;
    const V2 size{width+56,56+162+164+(race.friends ? 58.f : 0.f)};
    const V2 origin=(V2{c.width,c.height}-size)*.5f;
    c.glass(origin,size,23,.78f);
    V2 p=origin+V2{28,28};
    c.title=race.friends ? (tag ? "Chase" : "Race") : tag ? "Chase paused" : "Race paused";
    heading(c,p,width,c.title,course ? course->name : spec(race.choice).name);
    p.y+=86;
    if (tag) {
        statRow(c,p,width,32,{{race.craft ? "Objective" : "Your role",race.craft ? game.pilot.active ? "Shoot down" : "Tag" : std::string(role(race))},
            race.endless() && race.mode==Race::Mode::Escape ? Stat{"Time",raceTime(race.lasted())} : Stat{"Time left",raceTime(std::max(0.f,race.limit()-race.clock()))}});
    } else {
        const int lap=std::min(course->laps,int(race.player.splits.size())+1);
        std::vector<Stat> stats{{"Position",std::to_string(race.place)+" / "+std::to_string(race.field()),Yellow}};
        if (course->laps>1) stats.push_back({"Lap",std::to_string(lap)+" / "+std::to_string(course->laps)});
        stats.push_back({"Race time",raceTime(std::max(0.f,race.time()))});
        statRow(c,p,width,32,stats);
    }
    p.y+=76;
    const auto rows=race.pauseRows();
    for (int i=0;i<int(rows.size());++i) {
        constexpr float small=48;
        if (rows[i]==Action::Settings) {
            settingsButton(c,game,p+V2{width-small,-58},small);
            continue;
        }
        const std::string_view name=rows[i]==Action::Back ? "Resume" : rows[i]==Action::PlayTogether ? "Play together" :
            rows[i]==Action::ExitRace ? (tag ? "Exit chase" : "Exit race") :
            game.shared() ? "Restart for everyone" : tag ? "Restart chase" : "Restart race";
        actionButton(c,game,p,i ? width : width-small-10,i,rows[i],name,game.selection==i ? game.key(Action::Confirm) : "",!i);
        p.y+=58;
    }
    if (race.event || game.invitation()) menuNotice(c,game,origin,size);
}

// The finishing order, eased between frames so cars still racing trade rows smoothly.
// Only the picture depends on it. A new result or a long gap starts it at rest.
struct Board {
    static constexpr int Player=Race::Field-1;
    std::array<int,Race::Field> order{};
    std::array<float,Race::Field> row{},home{},clear{};
    float over=0;

    void update(const Race& race) {
        const auto progress=[&](int id)->const Race::Progress& {
            return id==Player ? race.player : race.rivals[id].progress;
        };
        const float dt=race.over-over;
        const bool reset=dt<0 || dt>.25f;
        over=race.over;
        if (reset) for (int i=0;i<Race::Field;++i) order[i]=i;
        // Two cars side by side on the road must not swap rows every frame.
        const float margin=reset ? 0.f : 4.f;
        const auto ahead=[&](int a,int b) {
            // Whoever has left the race drops out at the bottom.
            const bool in=a==Player || race.rivals[a].placed();
            if (in!=(b==Player || race.rivals[b].placed())) return in;
            const auto& p=progress(a);
            const auto& q=progress(b);
            // Only a strictly quicker time beats the player, as in rank().
            if (p.finish>0) return q.finish<=0 || (a==Player ? p.finish<=q.finish : p.finish<q.finish);
            return q.finish<=0 && p.distance>q.distance+margin;
        };
        for (int i=1;i<Race::Field;++i)
            for (int j=i;j>0 && ahead(order[j],order[j-1]);--j) std::swap(order[j],order[j-1]);
        for (int i=0;i<Race::Field;++i) {
            const int id=order[i];
            const float done=progress(id).finish>0 ? 1.f : 0.f;
            home[id]=reset ? done : lerp(home[id],done,1-std::exp(-7*dt));
            // Ease in from the old direction, leaving a full line between approaching rows.
            constexpr float travel=.16f;
            const float shift=reset ? 0.f : clamp(row[id]-i,-travel,travel)*std::exp(-12*dt);
            row[id]=float(i)+shift;
            clear[id]=1-std::abs(shift)/travel;
        }
    }
};

void finishers(Canvas& c,const Game& game,V2 p,float height) {
    const Race& race=game.race;
    static Board board;
    board.update(race);
    constexpr float nameLeft=32,timeRight=PanelWidth-68,splitLeft=timeRight+10;
    const auto top=[&](float size) {return .5f*height+4-.775f*size;}; // A common baseline.
    const auto strength=[&](int id){return lerp(.5f,1.f,board.home[id]);};
    for (int i=0;i<race.field();++i) {
        const int id=board.order[i];
        const bool you=id==Board::Player;
        const bool friendly=!you && race.rivals[id].driver==Race::Rival::Driver::Friend;
        const auto& progress=you ? race.player : race.rivals[id].progress;
        const std::string name=race.craft ? (you ? "You" : "Rival "+std::to_string(id+1)) :
            friendly ? game.room.name(game.room.seat(id)) : you && race.event ? "You" :
            std::string(spec(you ? race.choice : race.rivals[id].car.model).name);
        const RGB color=you ? Ink : friendly ? Room::colors[game.room.seat(id)] : Paper;
        const auto face=you ? Bold : Typeface::Label;
        const V2 at=p+V2{0,board.row[id]*height};
        const float alpha=strength(id)*board.clear[id];
        if (you) plate(c,at-V2{Inset,0},{RaceWidth,height},Yellow,1);
        c.text(p+V2{18,i*height+top(18)},std::to_string(i+1),18,you ? Ink : Silver,Align::Right,strength(id),Display);
        const std::string time=raceTime(progress.finish);
        // Allow for the widest letter in a friend's name (Œ), outside the ASCII advances.
        const float size=fit(name,18,timeRight-nameLeft-12-textWidth(time,18,Display),face,1120);
        c.text(at+V2{nameLeft,top(size)},name,size,color,Align::Left,alpha,face);
        if (progress.finish>0) {
            const float fade=board.home[id]*board.clear[id];
            c.text(at+V2{timeRight,top(18)},time,18,color,Align::Right,fade,Display);
            if (!you) {
                const std::string split=raceSplit(progress.finish,race.player.finish);
                const float small=fit(split,14,PanelWidth-splitLeft,Display);
                c.text(at+V2{splitLeft,top(small)},split,small,friendly ? color : Silver,Align::Left,fade,Display);
            }
        } else if (race.craft) {
            const float left=race.craft->length()*race.craft->laps-progress.distance;
            c.text(at+V2{PanelWidth-14,top(17)},distanceLabel(left)+" left",17,color,Align::Right,alpha,face);
        }
    }
}

void results(Canvas& c,const Game& game) {
    const Race& race=game.race;
    const bool tag=race.tag(), alone=race.solo();
    constexpr float rowHeight=28, button=58;
    const auto rows=race.resultRows();
    // The way on and the way out share the last line.
    const bool split=!tag || race.craft;
    const float buttons=button*float(rows.size()-split)-10;
    const float table=tag || alone ? 0.f : race.field()*rowHeight+18;
    const float finish=race.player.finish;
    // The name of a friend who escaped stays on the Mac.
    c.title=race.mode==Race::Mode::Chase && !race.tagged && !race.endless() ? "Escaped" : raceResult(game);
    if (!race.solo()) c.note=raceTime(finish);
    std::vector<Stat> list;
    if (!tag && !alone && race.place>1) {
        const float above=nearestFinish(race);
        if (above>0) list.push_back({race.place==2 ? "To the win" : "To "+ordinal(race.place-1),raceSplit(finish,above),Coral});
    }
    if (race.endless() && race.mode==Race::Mode::Escape) list.push_back({"Hunters",std::to_string(race.pack)});
    if (const auto& laps=race.player.splits; !tag && laps.size()>1)
        list.push_back({"Best lap",raceTime(*std::min_element(laps.begin(),laps.end()))});
    const auto count=[&](float score) {return race.endless() && race.mode==Race::Mode::Chase ? std::to_string(int(score)) : raceTime(score);};
    // Nothing is kept with friends. An escape is over at the time limit, which leaves nothing to beat.
    const bool kept=!race.event && (race.endless() || !tag || race.tagged);
    const bool better=race.record && race.best>0 && kept;
    const std::string gain=!better ? "" : race.endless() && race.mode==Race::Mode::Chase ? "+"+std::to_string(race.caught-int(race.best)) : raceSplit(finish,race.best);
    const bool lost=race.mode==Race::Mode::Chase && !race.tagged;
    if (race.best>0 && !race.record && (kept || lost))
        // Longer is better on the run, where a minus would read like a gain.
        list.push_back(lost || race.endless() || race.mode==Race::Mode::Escape ? Stat{"Your best",count(race.best)} : Stat{"To your best",raceSplit(finish,race.best),Coral});
    else if (race.record && kept && !better) list.push_back({"Your best","New",Cyan});
    const float stats=list.empty() && !better ? 0.f : 66.f;
    const V2 size{RaceWidth,ResultHead+16+stats+table+buttons+Inset};
    const V2 origin=panelOrigin(c,size.y,race.event || game.room.together() ? 40.f : 0.f); // With room for the notice.
    const float t=race.over-Race::Results, rest=1-sat((t-.12f)/.38f), open=1-rest*rest*rest;
    if (race.event || game.invitation()) menuNotice(c,game,origin,size);
    for (Draw& item:c.items) item.alpha*=open;
    const float pane=(size.y-ResultHead)*open, low=raceBand(c,game,origin,pane);
    const auto first=c.items.size();
    V2 p{origin.x+Inset,low+16};
    const float beaten=better ? std::max(textWidth("New best",18,Bold),textWidth(gain,28,Display))+36 : 0.f;
    statRow(c,p,PanelWidth-beaten,28,list);
    if (better) {
        const float in=1-std::pow(1-sat((t-.45f)/.35f),3.f);
        const V2 at{p.x+PanelWidth+Inset-beaten*in,p.y-4};
        plate(c,at,{beaten,54},Cyan,in);
        c.text(at+V2{18,3},"New best",18,Ink,Align::Left,in,Bold);
        c.text(at+V2{18,22},gain,28,Ink,Align::Left,in,Display);
    }
    p.y+=stats;
    if (table>0) finishers(c,game,p,rowHeight);
    p.y+=table;
    for (int i=0;i<int(rows.size());++i) {
        const std::string name=rows[i]==Action::RestartRace ? (game.shared() ? "Restart for everyone" : "Restart") :
            rows[i]==Action::NextLevel ? "Move up to "+std::string(Race::levels[race.skill+1]) : rows[i]==Action::NextRace ? tag ? "Next chase" : "Next race" : "Exit";
        const bool exit=split && rows[i]==Action::ExitRace, half=exit || rows[i]==Action::NextRace;
        const float left=.54f*PanelWidth;
        actionButton(c,game,p+V2{exit ? left+5 : 0.f,0},!half ? PanelWidth : exit ? PanelWidth-left-5 : left-5,i,rows[i],name,
                     game.selection!=i ? "" : game.key(Action::Confirm),!i);
        if (!half || exit) p.y+=button;
    }
    // Each line comes in once the pane is behind all of it.
    for (auto i=first;i<c.items.size();++i) {
        Draw& item=c.items[i];
        const bool corners=item.kind==Glyph::Triangle || item.kind==Glyph::Line;
        const float foot=corners ? std::max({item.a.y,item.b.y,item.c.y}) : item.a.y+(item.kind==Glyph::Text ? item.size : item.b.y);
        const float in=sat((low+pane-foot)/20);
        item.alpha*=in;
        item.a.x-=16*(1-in);
        if (corners) item.b.x-=16*(1-in),item.c.x-=16*(1-in);
    }
}

// Phosphor Backspace Bold.
void backspace(Canvas& c,V2 centre,float size,RGB color) {
    const auto stroke=[&](V2 a,V2 b) {c.line(centre+(a-V2{124,128})*(size/256),centre+(b-V2{124,128})*(size/256),size*.09f,color);};
    constexpr V2 outline[]{{224,48},{68,48},{20,128},{68,208},{224,208}};
    for (std::size_t i=0;i<std::size(outline);++i) stroke(outline[i],outline[(i+1)%std::size(outline)]);
    stroke({114,106},{158,150});
    stroke({158,106},{114,150});
}

constexpr float CodeHeight=68, KeyStride=45, PlayerRow=34;

void waiting(Canvas& c,const Game& game) {
    const Room& room=game.room;
    const Race& race=game.called ? *game.called : game.page();
    const auto call=game.invitation();
    const bool live=call && !call->running && call->joined;
    const int organizer=live ? call->seat : room.self;
    const unsigned invited=(live ? room.call.plan.asked : race.friends&room.wanted)&room.members&~(1u<<organizer);
    const int count=std::popcount(invited);
    const int joined=live ? std::popcount(invited&room.call.joined) : 0;
    const float header=82,footer=70;
    V2 p=sidePanel(c,2*Inset+header+(count+1)*PlayerRow+footer);
    c.note=live ? timeLeft(*call) : room.waiting ? "Queued" : "Sending";
    const std::string progress=live ? std::to_string(joined)+" of "+std::to_string(count)+" joined" :
                               room.waiting ? std::string(Room::Held) : "Sending invites";
    c.title=live ? progress : "Waiting";
    const std::string_view event=race.tag() ? "Chase" : game.city->courses[race.course].name;
    heading(c,p,PanelWidth,event,progress,32);
    if (live) c.text(p+V2{PanelWidth,20},c.note,32,Yellow,Align::Right,1,Display);
    p.y+=header;
    const auto player=[&](int seat) {
        const bool accepted=live && ((room.call.joined>>seat)&1);
        const auto status=seat==organizer ? "Organizer" : accepted ? "Joined" : "Waiting";
        const std::string name=room.name(seat)+(seat==room.self ? " (you)" : "");
        const float size=fit(name,18,PanelWidth-134,Bold);
        const float middle=p.y+.5f*PlayerRow;
        c.friendMark({p.x+9,middle},seat);
        c.text({p.x+29,middle-.54f*size},name,size,Paper,Align::Left,1,Bold);
        c.text({p.x+PanelWidth,middle-.54f*17},status,17,seat==organizer ? Paper : accepted ? Cyan : Silver,Align::Right,1,Bold);
        p.y+=PlayerRow;
    };
    player(organizer);
    for (int seat=0;seat<Room::Seats;++seat) if ((invited>>seat)&1) player(seat);
    actionButton(c,game,p+V2{0,footer-48},PanelWidth,-1,Action::Back,organizer==room.self ? "Cancel invites" : "Leave event",game.key(Action::Back),true);
}

// One cell for each character, whether it is being typed or passed on.
void codeCells(Canvas& c,V2 p,float width,std::string_view code) {
    constexpr float gap=8;
    const float cell=(width+gap)/Room::CodeLength-gap;
    for (std::size_t i=0;i<Room::CodeLength;++i) {
        const V2 at=p+V2{i*(cell+gap),0};
        c.rect(at,{cell,CodeHeight},Paper,i==code.size() ? .2f : .07f,11);
        if (i<code.size()) c.text(at+V2{.5f*cell,.5f*CodeHeight-.54f*46},code.substr(i,1),46,Paper,Align::Center,1,Display);
    }
}

void codeEntry(Canvas& c,const Game& game,V2 p,float width) {
    constexpr V2 key{KeyStride-5,KeyStride-5};
    c.note=*game.codeEntry+std::string(Room::CodeLength-game.codeEntry->size(),'_');
    codeCells(c,p,width,*game.codeEntry);
    p.y+=CodeHeight+18;
    for (int i=0;i<CodeJoin;++i) {
        const V2 at=p+V2{float(i%CodeColumns),float(i/CodeColumns)}*KeyStride;
        c.buttons.push_back({at,key,Action::Select,i});
        c.describe(i<int(Room::Alphabet.size()) ? Room::Alphabet.substr(i,1) : "Delete");
        const bool focus=game.selection==i;
        c.rect(at,key,Paper,focus ? .93f : c.buttons.back().contains(c.pointer) ? .2f : .07f,9);
        const V2 middle=at+key*.5f;
        const RGB ink=focus ? Ink : Paper;
        if (i<int(Room::Alphabet.size())) c.text(middle-V2{0,.54f*20},Room::Alphabet.substr(i,1),20,ink,Align::Center,1,Bold);
        else backspace(c,middle,23,ink);
    }
    p.y+=CodeJoin/CodeColumns*KeyStride+9;
    c.text(p,game.gamepad ? std::string(Keys::name("Gamepad_FaceButton_Left",game.playstation))+"   Delete" : "Type or paste the code",15,Silver);
    c.text(p+V2{width,0},std::string(game.key(Action::Back))+"   Back",15,Silver,Align::Right);
    c.buttons.push_back({p+V2{width-90,-9},{90,32},Action::Back,-1});
    c.describe("Back");
    p.y+=32;
    const auto confirm=Keys::name(game.gamepad ? "Gamepad_FaceButton_Bottom" : "SpaceBar",game.playstation); // While typing, every key stays what it is.
    const float split=width*.54f;
    const auto first=c.items.size();
    actionButton(c,game,p,split-5,CodeJoin,Action::Select,"Join",game.selection==CodeJoin ? confirm : "",true);
    c.buttons.back().off=game.codeEntry->size()<Room::CodeLength;
    if (c.buttons.back().off) for (auto i=first;i<c.items.size();++i) c.items[i].alpha*=.45f;
    actionButton(c,game,p+V2{split+5,0},width-split-5,CodePaste,Action::Select,"Paste",game.selection==CodePaste ? confirm : "");
    c.buttons.back().label.clear(); // From the clipboard of the Mac.
}

// Behind the name that is being typed, as a letter, so it stands where the next one will.
std::string_view cursor(const Game& game) {return game.nameEntry && std::fmod(game.uiTime,1.f)<.5f ? "|" : "";}

void players(Canvas& c,const Game& game,V2 p,float width) {
    const Room& room=game.room;
    const int rows=int(game.roomRows().size());
    float column=77;
    for (int seat=0;seat<Room::Seats;++seat) if (room.member(seat)) column=clamp(textWidth(room.name(seat),18,Bold),column,130.f);
    for (int seat=0;seat<Room::Seats;++seat) {
        if (!room.member(seat)) continue;
        const bool you=seat==room.self;
        const int ping=room.ping[seat];
        const bool open=!you && game.friendRow(seat),guest=open && game.race.active;
        // Above a fifth of a second there and back, a friend's car starts to jump.
        const auto [state,color]=you ? std::pair{"You",Silver} : ping==Room::Silent ? std::pair{"Reconnecting",Coral} :
            guest ? (game.invited(seat) ? std::pair{"Invited",Silver} : std::pair{"Invite",Yellow}) : game.friendRacing(seat) ? std::pair{"Racing",Silver} :
            ping>200 ? std::pair{"Weak",Yellow} : std::pair{"Good",Silver};
        const float middle=p.y+.5f*PlayerRow;
        const bool typing=you && game.nameEntry,focus=typing || game.selection==rows+seat;
        if (you || open) {
            const Canvas::Button row{{p.x-10,p.y},{width+20,PlayerRow},Action::Select,rows+seat};
            if (!typing) { // A click into the name goes on with it.
                c.buttons.push_back(row);
                if (!you) c.describe(Room::plain(seat),guest ? state : ""); // Their names stay on the Mac.
            }
            if (focus || row.contains(c.pointer)) c.rect(row.p,row.size,Paper,focus ? .93f : .07f,9);
        }
        c.friendMark({p.x+9,middle},seat);
        const std::string called=typing ? *game.nameEntry+std::string(cursor(game)) : room.name(seat);
        const float letters=typing ? 18.f : fit(called,18,column,Bold);
        c.text({p.x+29,middle-.54f*letters},called,letters,focus ? Ink : Paper,Align::Left,1,Bold);
        if (!typing && (you || room.seen[seat].time>=0)) {
            const auto name=spec(you ? game.player.model : Model(room.seen[seat].model)).name;
            const float size=fit(name,16,width-column-149,Typeface::Label);
            c.text({p.x+41+column,middle-.54f*size},name,size,focus ? Ink : Silver);
        }
        if (focus) {
            if (!typing) c.text({p.x+width-62,middle-.54f*16},you ? "Name" : guest ? state : "Map",16,Ink,Align::Right,1,Bold);
            keyBadge(c,{p.x+width,middle},typing ? Keys::name(game.gamepad ? "Gamepad_FaceButton_Bottom" : "Enter",game.playstation) : game.key(Action::Confirm),Ink);
        } else c.text({p.x+width,middle-.54f*16},state,16,color,Align::Right,1,Bold);
        p.y+=PlayerRow;
    }
}

std::string_view roomStatus(const Game& game) {
    const Room& room=game.room;
    switch (room.phase) {
    case Room::Starting: return "Opening a room...";
    case Room::Joining: return "Looking for your friend...";
    case Room::NotFound: return "No game has that code.";
    case Room::Full: return "That game is full.";
    case Room::Outdated: return game.updateAvailable ? "Choose Update available in the menu to join." : "Download the latest build on every Mac to play together.";
    case Room::Lost: return room.ping[0]==Room::Silent ? "The connection was lost." : "The host left.";
    case Room::NoNetwork: return "This Mac has no internet connection.";
    case Room::Failed: return "That didn't work, please try again.";
    default: return {};
    }
}

} // namespace

float invitationWidth(const Game& game) {return game.awaiting() || game.invitation() ? RaceWidth : 0;}

void invitation(Canvas& c,const Game& game,V2 p,float height,float alpha,float maxWidth) {
    const auto call=game.invitation();
    const bool cancel=game.awaiting();
    if (!call && !cancel) return;
    const float width=std::min(RaceWidth,maxWidth);
    const V2 size{width,height};
    c.glass(p,size,.33f*height,alpha);
    const Action action=cancel ? Action::Back : Action::JoinEvent;
    const auto label=cancel ? "Cancel" : "Join";
    const bool active=cancel || !call->joined;
    if (active) {
        c.buttons.push_back({p,size,action,-1});
        c.describe(label,{},!game.setup());
        if (c.buttons.back().contains(c.pointer)) c.rect(p,size,Paper,.1f,.33f*height);
    }
    // With little space between the instruments, stack the two lines in the same strip.
    const bool compact=width<RaceWidth && height>=48;
    const float middle=p.y+.5f*height,top=middle-(compact ? 10.f : 0.f),bottom=middle+(compact ? 10.f : 0.f);
    const float left=p.x+12,right=p.x+width-12,font=compact ? 15.f : 17.f;
    const auto shortcut=cancel && !game.paused() ? Action::Pause : action;
    const auto command=active ? std::string(game.key(shortcut))+"   "+label : "Joined";
    const float key=fit(command,font,compact ? width*.47f : 98.f,Bold);
    c.text({right,bottom-.54f*key},command,key,Yellow,Align::Right,1,Bold);
    float edge=right-textWidth(command,key,Bold)-12;
    if (!call || (cancel && !call->joined)) {
        const auto status=game.room.waiting ? "Queued" : "Sending";
        c.text({left,bottom-.54f*font},status,font,Paper,Align::Left,1,Bold);
        return;
    }
    const bool timed=!call->running;
    if (timed) {
        c.text({compact ? right : edge,top-.54f*font},timeLeft(*call),font,Cyan,Align::Right,1,Bold);
        if (!compact) edge-=textWidth("10s",font,Bold)+12;
    }
    c.friendMark({left+9,top},call->seat);
    const auto& name=game.room.name(call->seat);
    const float column=compact ? width-(timed ? 92 : 56) : (edge-left-38)*.42f;
    const float letters=fit(name,font,column,Bold);
    c.text({left+26,top-.54f*letters},name,letters,Room::colors[call->seat],Align::Left,1,Bold);
    const float x=compact ? left : left+38+textWidth(name,letters,Bold);
    std::string_view event=call->plan->mode ? "Chase" : game.city->courses[call->plan->course].name;
    if (!call->plan->mode && textWidth(event,13,Typeface::Label)>edge-x) event="Race";
    const float title=fit(event,font,edge-x,Typeface::Label);
    c.text({x,bottom-.54f*title},event,title,Paper);
}

void roomMenu(Canvas& c,const Game& game) {
    const Room& room=game.room;
    constexpr float inset=28, width=400, title=66, button=58;
    const bool coded=room.coded();
    const auto rows=game.roomRows();
    const auto status=coded ? std::string_view{} : roomStatus(game);
    const int people=coded && room.together() ? std::popcount(room.members) : 0;
    const bool named=!coded && !room.opening(); // In a room, the list of friends has the name.
    float height=title;
    if (game.codeEntry) height+=CodeHeight+18+CodeJoin/CodeColumns*KeyStride+9+32+48;
    else height+=named*button+(coded ? CodeHeight+18 : 0)+(people ? people*PlayerRow+14 : 0)+(status.empty() ? 0 : 42)+(rows.size()-coded)*button-10;
    const V2 size{width+2*inset,height+2*inset}, origin=(V2{c.width,c.height}-size)*.5f;
    c.glass(origin,size,23,.78f);
    V2 p=origin+V2{inset,inset};
    c.title=game.codeEntry ? "Join a friend" : "Play together";
    c.text(p-V2{0,5},c.title,44,Paper,Align::Left,1,Display);
    // Eight friends leave no space below the panel.
    if (game.noticeTime>0) c.text(p+V2{width,15},game.notice,fit(game.notice,17,width-240,Bold),Amber,Align::Right,1,Bold);
    p.y+=title;
    if (game.codeEntry) {
        codeEntry(c,game,p,width);
        return;
    }
    c.note=coded ? std::string_view(room.code.data(),room.code.size()) : status;
    if (coded) {
        codeCells(c,p,width,c.note);
        p.y+=CodeHeight+18;
    }
    if (people) {
        players(c,game,p,width);
        p.y+=people*PlayerRow+14;
    }
    if (!status.empty()) {
        c.text(p,status,fit(status,19,width,Typeface::Label),room.opening() ? Silver : Yellow);
        p.y+=42;
    }
    if (named) {
        const int row=game.nameRow();
        const bool focus=game.nameEntry || game.selection==row;
        actionButton(c,game,p,width,row,Action::Select,"Name",!focus ? "" : game.nameEntry ? Keys::name(game.gamepad ? "Gamepad_FaceButton_Bottom" : "Enter",game.playstation) : game.key(Action::Confirm));
        const V2 end=p+V2{width-(focus ? 77.f : 15.f),13};
        c.text(end,game.nameEntry ? *game.nameEntry : room.mine.value_or(""),20,focus ? Ink : Silver,Align::Right);
        c.text(end,cursor(game),20,Ink);
        if (game.nameEntry) c.buttons.pop_back(); // A click into the name goes on with it.
        p.y+=button;
    }
    const auto call=game.invitation();
    const std::string joining=call ? "Join "+(call->plan->mode ? "Chase" : std::string(game.city->courses[call->plan->course].name)) : "";
    for (int i=0;i<int(rows.size());++i) {
        const auto name=[&]()->std::string_view {
            switch (rows[i]) {
            case Action::JoinEvent: return joining;
            case Action::HostRoom: return "Host a game";
            case Action::EnterCode: return "Join a friend";
            case Action::InviteFriends: return "Invite everyone";
            case Action::CopyCode: return "Copy code";
            case Action::FriendArrows: return "Friend arrows";
            case Action::LeaveRoom: return coded ? "Leave" : "Cancel";
            default: return room.together() ? "Drive" : "Back";
            }
        }();
        const bool focus=game.selection==i;
        // The way out and the way back share a line.
        const float split=.54f*width;
        const bool leave=coded && rows[i]==Action::LeaveRoom,half=leave || (coded && rows[i]==Action::Back);
        actionButton(c,game,p+V2{leave ? split+5 : 0,0},!half ? width : leave ? width-split-5 : split-5,i,rows[i],name,
                     !focus ? "" : game.key(Action::Confirm),rows[i]==(rows[0]==Action::CopyCode ? Action::Back : rows[0]));
        if (rows[i]==Action::JoinEvent && call && !call->running) {
            c.text(p+V2{width-(focus ? 77.f : 15.f),14},timeLeft(*call),18,focus ? Ink : Cyan,Align::Right,1,Bold);
        }
        if (rows[i]==Action::FriendArrows) {
            const std::string& value=c.buttons.back().value=game.friendArrows ? "On" : "Off";
            c.text(p+V2{width-(focus ? 77.f : 15.f),13},value,20,focus ? Ink : Silver,Align::Right);
        }
        if (!half || leave) p.y+=button;
    }
}

float raceMapSide(const Canvas& c) {return 224.f*clamp(std::min(c.width/1280,c.height/720),.8f,1.f);}

V2 raceMap(Canvas& c,const Game& game,V2 bottomLeft) {
    const Race& race=game.race;
    if (!game.city || race.tag() || race.course<0 || race.course>=int(game.city->courses.size())) return {};
    const Course& course=game.city->courses[race.course];
    const float length=course.length();
    if (course.route.line.size()<2 || length<=0 || race.player.next<0 ||
        race.player.next>=int(course.checkpoints.size())) return {};
    const Vehicle driver=game.visible();
    const float side=raceMapSide(c);
    const V2 size{side,side};
    Track track(course,size);
    track.faceDriver(driver.yaw,side-36.f);
    const V2 origin=bottomLeft-V2{0,size.y};
    track.center=origin+size*.5f;
    c.glass(origin,size,20,.29f);

    track.stroke(c,0,length,8,Ink);
    constexpr RGB Road=0x8296a2;
    track.stroke(c,0,length,4,Road);
    if (!course.circuit) {
        const Hit start=course.at(0);
        const V2 p=track.project(start.p.xy()),stripe=right(track.orient(unit(start.tangent.xy())))*4;
        c.line(p-stripe,p+stripe,4,Road);
    }
    const int lap=std::min(course.laps-1,int(race.player.splits.size()));
    const float here=std::min(length,race.player.distance-lap*length);
    const float next=course.checkpoints[race.player.next];
    track.stroke(c,here,next,9,Ink);
    track.stroke(c,here,next,5.5f,Yellow);
    track.stripe(c,length,3);
    for (int i=0;i+1<int(course.checkpoints.size());++i) {
        const bool passed=i<race.player.next || race.finished();
        const float radius=passed ? 3.f : 2.f;
        const V2 p=track.project(course.at(course.checkpoints[i]).p.xy())-V2{radius,radius};
        c.rect(p-V2{1.5f,1.5f},{2*radius+3,2*radius+3},Ink,1,radius+1.5f);
        c.rect(p,{2*radius,2*radius},passed ? Cyan : Paper,1,radius);
    }

    const V2 rim{8,8},low=origin+rim,high=origin+size-rim;
    V2 car=track.project(driver.p.xy());
    car={clamp(car.x,low.x+4,high.x-4),clamp(car.y,low.y+4,high.y-4)};
    if (!race.ghost.path.empty() && race.elapsed<Records::Beat*float(race.ghost.path.size()-1)) {
        V2 p=track.project(game.visibleGhost().p.xy());
        p={clamp(p.x,low.x+4,high.x-4),clamp(p.y,low.y+4,high.y-4)};
        c.rect(p-V2{4.6f,4.6f},{9.2f,9.2f},Ink,1,4.6f);
        c.rect(p-V2{3.3f,3.3f},{6.6f,6.6f},GhostColor,1,3.3f);
    }
    contacts(c,track,game,car,low,high);
    if (next<length && !race.finished()) {
        const V2 p=track.project(course.at(next).p.xy()),axis{.007f,.007f};
        c.line(p-axis,p+axis,15,Ink);
        c.line(p-axis,p+axis,10,Yellow);
    } else track.stripe(c,length,3);
    c.playerMark(car,{0,-1},1.06f);
    return size;
}

void raceMenu(Canvas& c,const Game& game) {
    if (game.awaiting()) return waiting(c,game);
    if (game.joining()) return joining(c,game);
    const Race& race=game.race;
    if (race.craft && !race.active) return craftBriefing(c,game);
    const Course* course=race.craft;
    if (!course && !race.tag()) {
        if (!game.city || race.course<0 || race.course>=int(game.city->courses.size())) return;
        course=&game.city->courses[race.course];
    }
    if (race.finished()) results(c,game);
    else if (race.active) pausePanel(c,game,course);
    else if (course) briefing(c,game,*course);
    else chaseBriefing(c,game);
}
} // namespace night

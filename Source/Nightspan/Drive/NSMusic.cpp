#include "NSGame.h"

namespace night {
namespace {
constexpr RGB Ink=0x0d1219, Paper=0xf8fbff, Silver=0xccd4de, SeaGlass=0xa8e1e0, Cyan=0x8cf4ec;
constexpr auto Bold=Typeface::Emphasis;
#include "NSGlyphs.inl"

float textWidth(std::string_view text,float size,Typeface face=Typeface::Label) {
    int advance=0;
    for (const unsigned char ch:text) // Chinese, Japanese and Korean letters fill a square.
        if ((ch&0xc0)!=0x80) advance+=ch>=32 && ch<127 ? GlyphAdvance[int(face)][ch-32] : ch>=0xe3 ? 1080 : 800;
    return .00084f*advance*size;
}

// As many letters as there is room for.
std::string shorten(std::string_view text,float size,float room,Typeface face) {
    if (textWidth(text,size,face)<=room) return std::string(text);
    while (!text.empty() && textWidth(text,size,face)+textWidth("...",size,face)>room) {
        while (text.size()>1 && (text.back()&0xc0)==0x80) text.remove_suffix(1);
        text.remove_suffix(1);
    }
    while (!text.empty() && text.back()==' ') text.remove_suffix(1);
    return std::string(text)+"...";
}

struct Note {std::string_view title,detail;};
Note noteOf(Music::Phase phase) {
    switch (phase) {
        case Music::Missing: return {"Spotify is not installed",{}};
        case Music::Closed: return {"Open Spotify",{}};
        case Music::Opening: return {"Opening Spotify",{}};
        case Music::Asking: return {"Allow The Racing Project to control Spotify",{}};
        case Music::Refused: return {"Turn on Spotify for The Racing Project","System Settings > Privacy & Security > Automation"};
        default: return {};
    }
}
std::string_view playKey(const Game& game) {
    if (game.gamepad && !game.paused()) return game.key(Action::MusicPlay);
    return game.keys.name(Action::MusicPlay,Keys::Keyboard,Keys::All);
}
float badgeWidth(std::string_view key) {return std::max(20.f,keyWidth(key,12)+10);}

// The song goes between the cover and the sound bars, which the three buttons follow.
constexpr float Edge=11, Face=28, Pitch=28, Thick=2, Space=2, Strip=Music::Bars*(Thick+Space)-Space;
constexpr float Before=Edge+Face+8, After=14+Strip+4+3*Pitch+4, Longest=165;
constexpr float Drawn=.875f; // textWidth leaves a little to spare, which would be a hole here.
struct Words {std::string title,artist; float width;};
Words wordsOf(const Music::Song& song,float room) {
    room=std::min(room,Longest)/Drawn;
    const bool named=!song.title.empty();
    Words words{shorten(named ? std::string_view(song.title) : "Nothing playing",14,room,named ? Bold : Typeface::Label),
                named ? shorten(song.artist,12,room,Typeface::Label) : std::string{},0};
    words.width=Drawn*std::max(textWidth(words.title,14,named ? Bold : Typeface::Label),textWidth(words.artist,12));
    return words;
}

// Without the real sound: slow waves that never repeat, clearly not the song.
float calm(int bar,float time) {return .38f+.17f*std::sin(1.9f*time+.4f*bar)+.10f*std::sin(3.1f*time-.9f*bar);}

// The fill icons of Phosphor on its 256-unit grid. Corners and edges come from a feathered outline, as bare triangles are ragged.
struct Icon {
    Canvas& c;
    V2 middle;
    float scale;
    RGB color;
    V2 at(V2 p) const {return middle+(p-V2{128,128})*scale;}
    void fill(std::initializer_list<V2> corners,float radius) const {
        std::vector<V2> path;
        for (const V2 p:corners) path.push_back(at(p));
        for (std::size_t i=2;i<path.size();++i) c.tri(path[0],path[i-1],path[i],color);
        path.push_back(path[0]);
        path.push_back(path[1]);
        ribbon(c,path,2*radius*scale,color);
    }
    void bar(float x,float top,float bottom) const {
        c.rect(at({x-8,top}),V2{16,bottom-top}*scale,color,1,8*scale);
    }
};
void playMark(const Icon& icon,float pause) { // From a triangle to two bars.
    const auto mix=[&](V2 play,V2 stop) {return lerp(play,stop,sat(pause));};
    icon.fill({mix({80,42},{56,48}),mix({153,85},{96,48}),mix({153,171},{96,208}),mix({80,214},{56,208})},16);
    icon.fill({mix({152,85},{160,48}),mix({224,128},{200,48}),mix({224,128},{200,208}),mix({152,171},{160,208})},16);
}
void skipMark(const Icon& icon,bool next) {
    const auto side=[&](float x) {return next ? x : 256-x;};
    icon.fill({{side(60),50},{side(182),128},{side(60),206}},12);
    icon.bar(side(200),36,220);
}
void noteMark(const Icon& icon) {
    icon.c.rect(icon.at({40,136}),V2{96,96}*icon.scale,icon.color,1,48*icon.scale);
    icon.bar(128,36,186);
    icon.fill({{128,42},{206,65},{206,110},{128,87}},8);
}
void carMark(const Icon& icon) {
    const std::array frame{icon.at({37,108}),icon.at({69,40}),icon.at({187,40}),icon.at({219,108})};
    ribbon(icon.c,frame,16*icon.scale,icon.color);
    const auto box=[&](V2 from,V2 size,float radius,RGB color) {icon.c.rect(icon.at(from),size*icon.scale,color,1,radius*icon.scale);};
    box({8,104},{240,16},8,icon.color);
    box({24,104},{208,88},8,icon.color);
    for (const float x:{24.f,176.f}) box({x,150},{56,66},16,icon.color);
    for (const float x:{48.f,168.f}) box({x,136},{40,16},8,Ink);
}
} // namespace

float musicNote(const Game& game,Music::Phase phase) {
    const auto [title,detail]=noteOf(phase);
    if (!detail.empty()) return textWidth(detail,12)+44;
    return textWidth(title,14,Bold)+(phase==Music::Closed ? badgeWidth(playKey(game))+9 : 0)+40;
}

bool Music::welcome(const Game& game) {
    return fits(game.screen) && (game.paused() || (!game.race.intro() && !game.race.finished()));
}

void Music::action(Action command,Screen screen) {
    if (phase==None || (command==Action::MusicBar && !fits(screen))) return;
    if (command==Action::MusicBar) {
        shown=!shown;
        met|=shown;
        pressed[3].v=-5;
    } else if (command>=Action::MusicQuieter) {
        // To the next whole step of five.
        const bool own=command>=Action::CarsQuieter, louder=command==Action::MusicLouder || command==Action::CarsLouder;
        const float now=20*(own ? cars : volume);
        turn(own ? Action::CarsVolume : Action::MusicVolume,(louder ? std::floor(now+.1f)+1 : std::ceil(now-.1f)-1)/20);
    } else if (phase!=Ready) {
        // The bar says what is missing. Only then does the same key open Spotify.
        if (!shown) {
            if (fits(screen)) shown=met=true;
        }
        else if (phase==Closed && command==Action::MusicPlay) {
            phase=Opening;
            wishes.push_back(command);
        }
    } else {
        const int part=command==Action::MusicPlay ? Play : command==Action::MusicPrev ? Prev : Next;
        if (pressed[part].x>.93f) pressed[part].v=-6;
        if (part==Play) {
            playing=!playing;
            sincePlay=0;
        } else {
            way=part==Next ? 1 : -1;
            skipping=1.9f; // Back to the start of the same song is no news to Spotify.
        }
        wishes.push_back(command);
    }
}

void Music::turn(Action slider,float to) {
    if (slider==Action::CarsVolume) cars=sat(to);
    else if (phase!=Ready) return;
    else {
        volume=sat(to);
        sinceVolume=0;
    }
    lingering=1.5f;
}

void Music::hear(const News& news) {
    if (news.phase) {
        // Whatever was playing went with the app.
        if (*news.phase!=Ready) {
            playing=false;
            song={};
            levels.reset();
            skipping=0;
        }
        phase=*news.phase;
    }
    started|=news.started;
    // An echo from before a press must not undo it.
    if (news.playing && (news.sure || sincePlay>1.2f)) playing=*news.playing;
    if (news.song && (news.sure || skipping<=0 || *news.song!=song)) {
        song=*news.song;
        skipping=0;
    }
    // Spotify rounds what it is given down by one.
    if (news.volume && sinceVolume>1 && std::abs(*news.volume-volume)>.015f) volume=*news.volume;
}

void Music::update(const Game& game,float dt) {
    const bool here=welcome(game), open=this->open(game);
    sincePlay+=dt;
    sinceVolume+=dt;
    skipping=std::max(0.f,skipping-dt);
    for (int i=0;i<2;++i) {
        turned[i]=turning[i] ? turned[i]+dt : 0;
        if (turned[i]>.35f) turn(i ? Action::CarsVolume : Action::MusicVolume,(i ? cars : volume)+turning[i]*.5f*dt);
    }

    // The volumes show themselves while they are wanted, with or without the bar.
    if (hovered || (held && slides(*held))) lingering=1.5f;
    lingering=here ? std::max(0.f,lingering-dt) : 0;
    const bool louder=lingering>0;
    swell.step(louder,louder ? 19 : 13,louder ? .7f : 1,dt);

    // First the bar, then what is on it from the middle outwards. The way back is the same and quicker.
    const bool filling=open && seen==phase;
    stage=approach(stage,filling && grow.x>.45f ? 1 : 0,dt/(filling ? .30f : .12f));
    if (open || stage<.3f) grow.step(open,open ? 17 : 27,open ? .72f : 1,dt);
    constexpr std::array<float,Parts> order{.4f,.2f,.6f,.3f,0,.5f};
    bool empty=true;
    for (int i=0;i<Parts;++i) {
        const bool out=stage>order[i];
        parts[i].step(out,out ? 23 : 40,out ? .62f : 1,dt);
        empty&=!out && std::abs(parts[i].x)<.03f;
    }
    const bool closed=grow.x<.02f;
    if ((empty || closed) && seen!=phase) {
        seen=phase;
        sung=song;
        ink=1;
        drift=0;
    }
    const float words=musicNote(game,seen), full=Before+After+std::max(56.f,wordsOf(sung,Longest).width);
    if (closed) {
        player.rest(seen==Ready);
        note.rest(words);
        fit.rest(full);
    } else {
        player.step(seen==Ready,20,.8f,dt);
        note.step(words,20,.8f,dt);
        fit.step(full,20,.8f,dt);
    }
    // It leaves a page from where it was.
    if (here && closed) dock.rest(game.paused());
    else if (here) dock.step(game.paused(),20,1,dt);

    for (int i=0;i<4;++i) {
        const Action button=std::array{Action::MusicPlay,Action::MusicPrev,Action::MusicNext,Action::MusicBar}[i];
        pressed[i].step(held==button ? .82f : 1,held==button ? 40 : 24,held==button ? 1 : .42f,dt);
    }
    morph.step(playing,28,.8f,dt);
    for (int i=0;i<2;++i) {
        const bool grabbed=held==(i ? Action::CarsVolume : Action::MusicVolume);
        const float level=i ? cars : volume;
        grip[i].step(grabbed,28,.55f,dt);
        fill[i]=grabbed || turning[i] ? level : damp(fill[i],level,20,dt);
    }

    // The old name leaves at once, even before Spotify tells the new one.
    const bool leaving=skipping>0 || sung!=song;
    ink=approach(ink,!leaving,dt/(leaving ? .10f : .20f));
    drift=damp(drift,leaving ? -way : 0,13,dt);
    if (leaving && ink<=0 && skipping<=0) {
        sung=song;
        drift=way;
        way=1;
    }
    developed=approach(developed,1,dt/.25f);
    if (developed>=1) pictures[0]=false;
    for (int i=0;i<Bars;++i) {
        const float level=!playing ? 0 : levels ? (*levels)[i] : calm(i,game.uiTime);
        bars[i]=damp(bars[i],level,level>bars[i] ? 30 : 8,dt);
    }
}

constexpr float Veil=.6f; // Lighter than the panels, and without their edge.

// The music on the left and the cars on the right. Side is 0 where the cars are alone.
static void volumeBar(Canvas& c,const Music& m,V2 middle,bool cars,int side) {
    const float open=m.swell.x;
    if (open<=.05f) return;
    const float tall=Music::Slider.y*std::min(1.f,3*open);
    const V2 size{std::max(tall,Music::Slider.x*open),tall}, p=middle+V2{.5f*side*(size.x+Music::Gap),0}-size*.5f;
    c.rect(p,size,Ink,Veil,.5f*tall);
    const float inset=29, span=size.x-inset-13, strength=smooth(.45f,.9f,open);
    if (span<=0 || strength<=0) return;
    const Icon icon{c,p+V2{15,.5f*tall},13*strength/256,Silver};
    if (cars) carMark(icon);
    else noteMark(icon);
    // Every slider button ends this far beyond its track.
    const float beyond=tall*6/28;
    c.buttons.push_back({p+V2{inset-beyond,0},{span+2*beyond,tall},cars ? Action::CarsVolume : Action::MusicVolume,-1});
    const bool hover=c.buttons.back().contains(c.pointer);
    const V2 track=p+V2{inset,.5f*tall-1.5f};
    const float grip=m.grip[cars].x, fill=span*m.fill[cars], knob=10*(1+.3f*grip);
    c.rect(track,{span,3},Paper,.22f*strength,1.5f);
    c.rect(track,{fill,3},SeaGlass,strength,1.5f);
    c.rect(track+V2{fill-.5f*knob,1.5f-.5f*knob},{knob,knob},hover || grip>.1f ? Paper : 0xe6ebf2,strength,.5f*knob);
}

void musicBar(Canvas& c,const Game& game,V2 middle,float width) {
    const Music& m=game.music;
    const float open=m.grow.x;
    const auto over=[&](V2 p,V2 size) {
        const V2 offset=c.pointer-p;
        c.overMusic|=offset.x>=0 && offset.y>=0 && offset.x<size.x && offset.y<size.y;
    };
    if (m.swell.x>.02f) {
        const V2 at=middle-V2{0,.5f*(Music::Height+Music::Slider.y)+Music::Gap};
        const bool both=m.phase==Music::Ready;
        if (both) volumeBar(c,m,at,false,-1);
        volumeBar(c,m,at,true,both);
        const V2 extent{Music::Slider.x*(1+both)+Music::Gap*both,Music::Slider.y};
        over(at-extent*.5f,extent+V2{0,Music::Gap});
    }
    if (open<=.02f) return;
    const bool offer=m.seen==Music::Closed;
    const float give=offer ? .5f+.5f*m.pressed[0].x : 1; // The whole bar is the button then.
    const float own=std::min(width,m.fit.x), wide=lerp(m.note.x,own,m.player.x);
    // It stretches a little on its way out.
    const float tall=Music::Height*std::min(1.f,3*open)*(1-clamp(.009f*m.grow.v,-.04f,.09f))*give;
    const V2 size{std::max(tall,wide*open*give),tall};
    c.rect(middle-size*.5f,size,Ink,Veil,.5f*tall);
    over(middle-size*.5f,size);

    // Nothing sticks out of the bar while it is still short.
    const auto shown=[&](Music::Part part,float offset,float half) {
        return std::max(0.f,m.parts[part].x)*sat((.5f*size.x-6-std::abs(offset*open)-half)/12+1);
    };
    const auto place=[&](float x) {return middle+V2{x*open,0};};
    const auto button=[&](V2 at,V2 extent,Action action) {
        c.buttons.push_back({at,extent,action,-1});
        return c.buttons.back().contains(c.pointer);
    };
    const auto words=[&](V2 at,std::string_view text,float height,RGB color,float strength,Typeface face,Align align=Align::Left) {
        c.text(at-V2{0,.54f*height},text,height,color,align,sat(strength),face);
    };

    if (m.seen!=Music::Ready) {
        const auto [title,detail]=noteOf(m.seen);
        const float strength=smooth(.2f,.8f,shown(Music::Levels,0,.5f*wide-24)), rise=6*(1-sat(m.parts[Music::Levels].x));
        if (strength>0) {
            const auto key=offer ? playKey(game) : std::string_view{};
            const float badge=key.empty() ? 0 : badgeWidth(key)+9;
            if (offer && button(middle-size*.5f,size,Action::MusicPlay)) c.rect(middle-size*.5f,size,Paper,.08f,.5f*tall);
            words(middle+V2{-.5f*badge,rise-(detail.empty() ? 0 : 7.5f)},title,14,Paper,strength,Bold,Align::Center);
            words(middle+V2{0,rise+8},detail,12,Silver,strength,Typeface::Label,Align::Center);
            if (!key.empty()) {
                const V2 at=middle+V2{.5f*(wide-40)-badge+9,rise};
                c.rect(at-V2{0,10},{badge-9,20},Paper,.12f*sat(strength),5);
                keyMark(c,at+V2{.5f*(badge-9),0},key,12,Paper,.9f*sat(strength));
            }
        }
    } else {
        const float half=.5f*own, play=half-4-1.5f*Pitch;
        const auto control=[&](Music::Part part,Action action,int side,float grid,auto draw) {
            const float x=play+side*Pitch;
            const V2 at=place(x)-V2{Pitch,Music::Height}*.5f;
            const bool hover=m.stage>.9f && button(at,{Pitch,Music::Height},action);
            const float push=m.pressed[part].x, scale=shown(part,x,.4f*Pitch)*push*(hover ? 1.08f : 1)*grid/256;
            if (scale>.01f) draw(Icon{c,place(x)+V2{14*side*(1-push),0},scale,part==Music::Play || hover ? Paper : Silver});
        };
        control(Music::Play,Action::MusicPlay,0,20,[&](const Icon& icon) {playMark(icon,m.morph.x);});
        control(Music::Prev,Action::MusicPrev,-1,17,[&](const Icon& icon) {skipMark(icon,false);});
        control(Music::Next,Action::MusicNext,1,17,[&](const Icon& icon) {skipMark(icon,true);});

        const float from=play-1.5f*Pitch-4-Strip;
        for (int i=0;i<Music::Bars;++i) {
            const float x=from+i*(Thick+Space);
            const float height=(Thick+16*sat(m.bars[i]))*std::min(1.f,shown(Music::Levels,x+.5f*Thick,2));
            if (height>1) c.rect(place(x)+V2{0,9-height},{Thick,height},mixColor(Silver,Cyan,sat(8*m.bars[i])),.72f,.5f*Thick);
        }

        const float edge=Edge-half, pop=shown(Music::Cover,edge+.5f*Face,.5f*Face-4);
        if (pop>.05f) {
            const V2 at=place(edge+.5f*Face), extent=V2{Face,Face}*pop;
            c.rect(at-extent*.5f,extent,Paper,.10f,5*pop);
            noteMark({c,at,16*pop/256,Silver});
            const auto cover=[&](int which,float strength) {
                if (m.pictures[which] && strength>0) c.items.push_back({Glyph::Cover,at-extent*.5f,extent,{},RGB(which),strength,5*pop,{}});
            };
            cover(0,m.pictures[1] ? 1 : 1-m.developed);
            cover(1,m.developed);
        }

        // A longer name waits until the bar has made room for it.
        const auto [title,artist,length]=wordsOf(m.sung,width-Before-After);
        const float start=Before-half, room=own-Before-After;
        const float strength=smooth(.2f,.8f,shown(Music::Title,start+20,0))*m.ink*sat((room-length)/16+1.3f);
        const V2 name=place(start)+V2{12*m.drift+10*(1-sat(m.parts[Music::Title].x)),0};
        const bool named=!m.sung.title.empty();
        words(name+V2{0,artist.empty() ? 0 : -7.5f},title,14,named ? Paper : Silver,strength,named ? Bold : Typeface::Label);
        words(name+V2{0,8},artist,12,Paper,.8f*strength,Typeface::Label);
    }
}

void musicButton(Canvas& c,const Game& game,V2 topLeft,V2 size) {
    if (game.music.phase==Music::None) return;
    c.button(topLeft,size,Action::MusicBar);
    noteMark({c,topLeft+size*.5f,21*game.music.pressed[3].x/256,game.music.shown ? Cyan : Paper});
}
} // namespace night

#include "NSGame.h"
#include <charconv>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <unistd.h>

namespace night {
// NSRaceHud.cpp
std::string raceSplit(float seconds);
std::string raceSplit(float finish,float reference);

namespace {
constexpr std::string_view Title="Nightspan records 1", Won="Won", Place="Place", Catch="Catch", Escape="Escape", Caught="Endless chase", Lasted="Endless escape";
constexpr std::string_view Scored="Score", Former="Mark";
// One handling generation across releases. Older builds keep the extra field as an unknown row.
constexpr std::string_view RoadHandling="Road 2";

// The five levels of a Former row and the ones as hard today, where the same names can mean another level.
constexpr std::pair<std::string_view,int> FormerLevels[]{{"Rookie",0},{"Club",1},{"Sport",2},{"Expert",2},{"Elite",3}};

// Joined by tabs, which no name contains. Names outlive the numbers of courses and cars.
template<class... Part> std::string row(const Part&... part) {
    std::string out;
    ((out+=part,out+='\t'),...);
    out.pop_back();
    return out;
}

std::string originalKey(const Course& course,Model car,Traffic::Density traffic) {
    return row(course.name,spec(car).name,Game::densities[int(traffic)]);
}

// The same key names the splits, lap and ghost. Bikes still use their original files.
std::string runKey(const Course& course,Model car,Traffic::Density traffic) {
    const auto key=originalKey(course,car,traffic);
    return spec(car).bike ? key : row(key,RoadHandling);
}

std::string markKey(std::string_view name,int level) {return row(name,Race::levels[std::clamp(level,0,int(Race::levels.size())-1)]);}

// Seconds are kept as whole tenths of a millisecond, the same in every language and region.
constexpr float Ticks=1.e4f;
std::string ticks(float seconds) {return std::to_string(std::lround(seconds*Ticks));}

bool seconds(std::string_view text,float& out) {
    int value=0;
    const auto [end,error]=std::from_chars(text.data(),text.data()+text.size(),value);
    out=float(value)/Ticks;
    return error==std::errc{} && end==text.data()+text.size() && value>=0;
}

std::vector<std::string_view> split(std::string_view text,char at) {
    std::vector<std::string_view> parts;
    for (std::size_t end;(end=text.find(at))!=text.npos;text.remove_prefix(end+1)) parts.push_back(text.substr(0,end));
    parts.push_back(text);
    return parts;
}

// FNV-1a. Tells a damaged line from one that a newer version wrote.
std::string checksum(std::string_view text) {
    std::uint32_t sum=2166136261u;
    for (const unsigned char c:text) sum=(sum^c)*16777619u;
    return std::to_string(sum);
}

// The old file stays whole until the new one is safely on the disk.
bool replaceFile(const std::string& path,std::string_view content) {
    const std::string fresh=path+".new";
    std::FILE* file=std::fopen(fresh.c_str(),"wb");
    if (!file) return false;
    bool good=std::fwrite(content.data(),1,content.size(),file)==content.size();
    good=std::fflush(file)==0 && fsync(fileno(file))==0 && good;
    good=std::fclose(file)==0 && good;
    return good && std::rename(fresh.c_str(),path.c_str())==0;
}

std::string readFile(const std::string& path) {
    std::ifstream in(path,std::ios::binary);
    return {std::istreambuf_iterator<char>(in),{}};
}

// A missing file can be started from scratch. A partial read must never replace the original.
bool readForUpdate(const std::string& path,std::string& text) {
    std::error_code error;
    const auto size=std::filesystem::file_size(path,error);
    if (error) return error==std::errc::no_such_file_or_directory;
    text=readFile(path);
    return text.size()==size;
}

// The path of a run takes a byte or two for each number: how much its change has changed since the last beat,
// in steps of 5 mm and a thousandth of a radian.
constexpr std::string_view PathTitle="Nightspan path 1\n";
constexpr std::size_t Longest=18001; // Both endpoints of half an hour at 10 Hz.
constexpr std::array<float,7> Steps{200,200,200,1000,1000,1000,100};

template<class Pose> auto values(Pose& p) {return std::array{&p.p.x,&p.p.y,&p.p.z,&p.yaw,&p.pitch,&p.roll,&p.steer};}

std::string pathFile(const std::string& folder,std::string key) {
    for (char& c:key) if (c=='\t') c=' '; else if (c=='/' || c==':') c='-';
    return folder+"/"+key+".path";
}

std::string writePath(const Records::Path& path,float time) {
    std::string out{PathTitle};
    const auto put=[&](std::int64_t value) {
        // Small numbers of either sign come first, seven bits to a byte.
        for (std::uint64_t left=std::uint64_t(value)<<1^std::uint64_t(value>>63);;left>>=7) {
            out+=char((left&127)|(left>127 ? 128 : 0));
            if (left<128) return;
        }
    };
    put(std::lround(time*Ticks));
    put(std::int64_t(path.size()));
    std::array<std::int64_t,7> last{},change{};
    for (const auto& pose:path) {
        const auto from=values(pose);
        for (std::size_t i=0;i<from.size();++i) {
            const std::int64_t now=std::llround(double(*from[i])*Steps[i]);
            put(now-last[i]-change[i]);
            change[i]=now-last[i];
            last[i]=now;
        }
        put(pose.cut);
    }
    out+=checksum(out);
    return out;
}

Records::Path readPath(std::string_view text,float time) {
    std::size_t at=PathTitle.size();
    if (!text.starts_with(PathTitle)) return {};
    const auto get=[&](std::int64_t& value) {
        std::uint64_t whole=0;
        for (int shift=0;shift<63 && at<text.size();shift+=7) {
            const auto byte=std::uint8_t(text[at++]);
            whole|=std::uint64_t(byte&127)<<shift;
            if (byte>=128) continue;
            value=std::int64_t(whole>>1)^-std::int64_t(whole&1);
            return std::abs(value)<(std::int64_t(1)<<31);
        }
        return false;
    };
    std::int64_t stamp=0,count=0,cut=0;
    if (!get(stamp) || !get(count) || stamp!=std::lround(time*Ticks) || count<2 || count>std::int64_t(Longest)) return {};
    Records::Path path(std::size_t(count),Records::Pose{});
    std::array<std::int64_t,7> last{},change{};
    for (auto& pose:path) {
        const auto to=values(pose);
        for (std::size_t i=0;i<to.size();++i) {
            std::int64_t bend=0;
            if (!get(bend)) return {};
            change[i]+=bend;
            last[i]+=change[i];
            if (std::abs(last[i])>(std::int64_t(1)<<31)) return {};
            *to[i]=float(double(last[i])/Steps[i]);
        }
        if (!get(cut)) return {};
        pose.cut=cut!=0;
    }
    if (checksum(text.substr(0,at))!=text.substr(at)) return {};
    return path;
}

Records::Pose poseOf(const Vehicle& v) {return {v.p+Up*v.heave,v.yaw,v.pitch,v.roll,v.steerAngle,false};}

// A smooth line through the poses on either side. A car that was reset waits for its new place.
Records::Pose poseAt(const Records::Path& path,float clock) {
    const float beat=std::max(0.f,clock/Records::Beat);
    if (beat>=float(path.size()-1)) return path.back();
    const auto i=std::size_t(beat);
    const float t=beat-float(i);
    Records::Pose here=path[i],next=path[i+1];
    if (next.cut) return here;
    Records::Pose before=here,beyond=next;
    const bool led=i>0 && !here.cut,leads=i+2<path.size() && !path[i+2].cut;
    if (led) before=path[i-1];
    if (leads) beyond=path[i+2];
    const auto at=values(here),to=values(next),past=values(before),far=values(beyond);
    for (std::size_t k=0;k<at.size();++k) {
        const auto from=[&](float value) {return k>=3 ? wrapAngle(value-*at[k]) : value-*at[k];};
        const float step=from(*to[k]),in=led ? .5f*(step-from(*past[k])) : step,out=leads ? .5f*from(*far[k]) : step;
        *at[k]+=t*t*(3-2*t)*step+t*(1-t)*((1-t)*in-t*out);
    }
    return here;
}

bool better(float value,float old,bool least) {return old<=0 || (least ? value<old : value>old);}

// Escapes, the count of an endless Chase, jumps and speeds are better when they are higher. Everything else is a time to beat.
bool fewer(std::string_view name) {
    return std::ranges::none_of(std::array{Escape,Caught,Lasted,std::string_view("Jump "),std::string_view("Speed trap ")},
                                [&](std::string_view most) {return name.starts_with(most);});
}

// A time over another number of laps, from before the course got shorter or longer, says nothing.
bool whole(const Course& course,const Records::Run& run) {
    return run.gates.empty() || std::lround(float(run.gates.size())/float(course.checkpoints.size()))==course.laps;
}
} // namespace

const Records::Run* Records::best(const Course& course,Model car,Traffic::Density traffic) const {
    const auto run=runs.find(runKey(course,car,traffic));
    return run==runs.end() || !whole(course,run->second) ? nullptr : &run->second;
}

const Records::Run* Records::earlier(const Course& course,Model car,Traffic::Density traffic) const {
    if (spec(car).bike) return nullptr;
    const auto run=runs.find(originalKey(course,car,traffic));
    return run==runs.end() || !whole(course,run->second) ? nullptr : &run->second;
}

int Records::place(const Course& course,int level) const {
    return marks.contains(row(Won,course.name,Race::levels[level])) ? 1 : int(score(row(Place,course.name),level));
}

float Records::score(std::string_view name,int level) const {
    const auto mark=marks.find(markKey(name,level));
    return mark==marks.end() ? 0.f : mark->second;
}

void Records::finished(const Course& course,Model car,Traffic::Density traffic,const Run& run) {
    const auto key=runKey(course,car,traffic);
    Run& kept=runs[key];
    if (!whole(course,kept)) kept.time=0;
    const bool lap=run.lap>0 && better(run.lap,kept.lap,true),time=better(run.time,kept.time,true);
    if (!lap && !time) return;
    const float quickest=lap ? run.lap : kept.lap;
    if (time) {
        if (!folder.empty()) replaceFile(pathFile(folder,key),writePath(run.path,run.time));
        kept.time=run.time;
        kept.gates=run.gates;
    }
    kept.lap=quickest;
    save();
}

Records::Path Records::ghost(const Course& course,Model car,Traffic::Density traffic) const {
    const Run* run=best(course,car,traffic);
    if (!run || folder.empty()) return {};
    return readPath(readFile(pathFile(folder,runKey(course,car,traffic))),run->time);
}

Records::Path Records::earlierGhost(const Course& course,Model car,Traffic::Density traffic) const {
    const Run* run=earlier(course,car,traffic);
    if (!run || folder.empty()) return {};
    return readPath(readFile(pathFile(folder,originalKey(course,car,traffic))),run->time);
}

void Records::won(const Course& course,int level) {
    if (level<0 || level>=int(Race::levels.size()) || !marks.emplace(row(Won,course.name,Race::levels[level]),1.f).second) return;
    save();
}

// A win keeps the row that older versions know.
void Records::placed(const Course& course,int level,int place) {
    if (level<0) return;
    if (place==1) won(course,level);
    else scored(row(Place,course.name),level,float(place),true);
}

void Records::scored(std::string_view name,int level,float value,bool least) {
    float& kept=marks[markKey(name,level)];
    if (!better(value,kept,least)) return;
    kept=value;
    save();
}

void Records::log(std::string& entry,std::string line) const {
    constexpr std::string_view columns="Date\tVersion\tCourse\tVehicle\tHandling\tTraffic\tLevel\tWeather\tClock\tWet\tBarricades\tRepairs\tResets\tGrid\tPlace\tTime\tCut\tGap\tRivals\n";
    line+='\n';
    if (folder.empty() || line==entry) return;
    const std::string path=folder+"/Races.txt";
    std::string text;
    if (!readForUpdate(path,text)) return;
    if (text.empty()) text=columns;
    if (text.back()!='\n') text+='\n';
    if (!entry.empty() && text.ends_with(entry)) text.resize(text.size()-entry.size());
    text+=line;
    const auto oldest=text.find('\n')+1;
    auto kept=oldest;
    for (auto extra=std::ranges::count(text,'\n')-1-Logged;extra>0;--extra) kept=text.find('\n',kept)+1;
    text.erase(oldest,kept-oldest);
    if (replaceFile(path,text)) entry=std::move(line);
}

void Records::drove(const std::string& date,const Run& run) const {
    namespace fs=std::filesystem;
    if (folder.empty()) return;
    const std::string place=folder+"/Races";
    std::error_code error;
    fs::create_directories(place,error);
    if (error || !replaceFile(pathFile(place,date),writePath(run.path,run.time))) return;
    std::vector<fs::path> paths; // By date, the way they are named.
    for (const auto& file:fs::directory_iterator(place,error)) if (file.path().extension()==".path") paths.push_back(file.path());
    std::ranges::sort(paths);
    for (std::size_t i=0;i+Driven<paths.size();++i) fs::remove(paths[i],error);
}

void Records::open(const std::string& place) {
    runs.clear();
    marks.clear();
    later.clear();
    std::error_code error;
    std::filesystem::create_directories(place,error);
    folder=error ? std::string{} : place;
    if (!folder.empty()) load();
}

bool Records::read(std::string_view line) {
    const auto end=line.rfind('\t');
    if (end==line.npos || checksum(line.substr(0,end))!=line.substr(end+1)) return false;
    line=line.substr(0,end);
    const auto parts=split(line,'\t');
    const bool road=parts.size()==8 && parts[4]==RoadHandling;
    if (parts[0]=="Run" && (parts.size()==7 || road)) {
        Run run;
        const auto result=std::span{parts}.last<3>();
        if (!seconds(result[0],run.time) || !seconds(result[1],run.lap) || run.time<=0) return false;
        if (!result[2].empty()) for (const auto gate:split(result[2],' ')) {
            float at=0;
            if (!seconds(gate,at)) return false;
            run.gates.push_back(at);
        }
        const auto key=row(parts[1],parts[2],parts[3]);
        Run& kept=runs[road ? row(key,RoadHandling) : key];
        const float lap=run.lap>0 && better(run.lap,kept.lap,true) ? run.lap : kept.lap;
        if (better(run.time,kept.time,true)) kept=std::move(run);
        kept.lap=lap;
    } else if (float value=0; parts.size()>=4 && (parts[0]==Scored || parts[0]==Former) && seconds(parts.back(),value)) {
        const auto key=line.substr(parts[0].size()+1,line.size()-parts[0].size()-parts.back().size()-2);
        const auto name=key.substr(0,key.rfind('\t'));
        const auto keep=[&](const std::string& mark) {
            float& kept=marks[mark];
            if (better(value,kept,fewer(name))) kept=value;
        };
        if (parts[0]==Scored) keep(std::string(key));
        else {
            // An older version still reads this row and may write a better one, so it stays in the file as it is.
            later.emplace(line);
            for (const auto& [level,now]:FormerLevels) if (level==parts[parts.size()-2]) keep(markKey(name,now));
        }
    } else later.emplace(line);
    return true;
}

void Records::load() {
    std::string text;
    if (!readForUpdate(file(),text)) return folder.clear();
    if (text.empty()) return;
    const auto lines=split(text,'\n');
    if (lines.front()!=Title) return folder.clear();
    bool whole=true;
    for (const auto line:std::span{lines}.subspan(1)) if (!line.empty() && !read(line)) whole=false;
    if (!whole) {
        // Keep the original before saving recovered rows, even if an older backup is still here.
        std::error_code error;
        std::string backup=file()+".damaged";
        if (std::filesystem::exists(backup,error)) {
            if (readFile(backup)==text) return;
            backup+="."+checksum(text);
        }
        if (!std::filesystem::copy_file(file(),backup,error) && readFile(backup)!=text) folder.clear();
    }
}

void Records::save() {
    if (folder.empty()) return;
    std::string out{Title};
    const auto add=[&](const std::string& line) {out+='\n'+line+'\t'+checksum(line);};
    for (const auto& [key,run]:runs) {
        std::string gates;
        for (const float at:run.gates) gates+=(gates.empty() ? "" : " ")+ticks(at);
        add(row("Run",key,ticks(run.time),ticks(run.lap),gates));
    }
    for (const auto& [key,value]:marks) add(row(Scored,key,ticks(value)));
    for (const auto& line:later) add(line);
    replaceFile(file(),out+'\n');
}

// What a Chase is measured by.
static std::string score(const Race& race,bool earlier=false) {
    const bool chase=race.mode==Race::Mode::Chase;
    std::string name{race.endless() ? (chase ? Caught : Lasted) : chase ? Catch : Escape};
    const float head=race.head>0 ? race.head : race.usualHead();
    // Keep the original default and whole-second keys readable by older builds.
    if (head!=1.25f) name+=" "+(head!=int(head) ? std::to_string(std::lround(head*1000))+"ms" : std::to_string(int(head)));
    // Legacy scores did not say whether the driver used a bike or a car.
    // Do not overwrite them, even when the motorcycle physics is unchanged.
    if (earlier) return name;
    return row(name,spec(race.choice).bike ? "Bikes" : everyday(race.choice) ? "Everyday" : RoadHandling);
}

float Game::chaseBest(bool earlier) const {return records.score(score(race,earlier),race.skill);}

void Game::raceMark() {
    race.quietest=race.density();
    race.best=0;
    race.cuts=room.cuts;
    if (race.event) return;
    if (race.tag()) {
        race.best=chaseBest();
        return;
    }
    const Course& course=city->courses[race.course];
    if (const auto* run=records.best(course,race.choice,race.quietest)) race.best=run->time;
    auto& ghost=race.ghost;
    if (!ghost.on) return;
    ghost.earlier=ghost.earlier && records.earlier(course,race.choice,race.quietest);
    ghost.path=ghost.earlier ? records.earlierGhost(course,race.choice,race.quietest)
                             : records.ghost(course,race.choice,race.quietest);
    ghost.car=ghost.previous=player;
}

void Game::raceTrace() {
    auto& ghost=race.ghost;
    if (!ghost.path.empty()) {
        const Spec& s=spec(ghost.car.model);
        ghost.previous=ghost.car;
        const Records::Pose pose=poseAt(ghost.path,race.elapsed);
        Vehicle& car=ghost.car;
        const float rolled=dot(pose.p-car.p,car.body().x);
        // Placed by the body, with its wheels where they stand at rest.
        car.p=pose.p;
        car.heave=0;
        car.yaw=pose.yaw;
        car.pitch=pose.pitch;
        car.roll=pose.roll;
        for (int i=0;i<4;++i) {
            car.wheels[i].spin=wrapAngle(car.wheels[i].spin+rolled/(i<2 ? s.frontRadius : s.rearRadius));
            car.wheels[i].steer=i<2 ? pose.steer : 0.f;
        }
        if (len2(car.p-ghost.previous.p)>9.f) ghost.previous=car; // Reset.
    }
    auto& path=race.run.path;
    if (race.event || race.finished()) return;
    for (float late;path.size()<Longest && (late=race.elapsed-Records::Beat*float(path.size()))>=0;) {
        path.push_back(poseOf(interpolateCar(previous,player,sat(1-late/FixedDt))));
        path.back().cut=std::exchange(race.cuts,room.cuts)!=room.cuts;
    }
}

Vehicle Game::visibleGhost() const {return interpolateCar(race.ghost.previous,race.ghost.car,sat(float(accumulator/FixedDt)));}

float Game::ghostStrength(const Vehicle& car) const {
    const auto& path=race.ghost.path;
    if (path.empty()) return 0;
    return smooth(3.f,8.f,std::min(len(car.p-player.p),len(car.p-camera().p)))*
           smooth(0,.6f,Records::Beat*float(path.size()-1)-race.elapsed);
}

void Game::raceGate(float clock) {
    auto& gates=race.run.gates;
    gates.push_back(clock);
    if (race.event) return;
    const Course& course=city->courses[race.course];
    const std::size_t all=course.checkpoints.size()*std::size_t(course.laps);
    const auto* run=race.ghost.earlier ? records.earlier(course,race.choice,race.quietest)
                                       : records.best(course,race.choice,race.quietest);
    if (!run || run->gates.size()!=all || gates.size()>=all) return; // The result speaks for the finish.
    moment(Moment::Split,clock-run->gates[gates.size()-1]);
    race.splitTime=race.splitTime>0 ? .9f*Race::Split : Race::Split; // Already open when gates come quickly.
}

void Game::raceRecord() {
    if (race.event) return;
    const float time=race.player.finish;
    if (race.tag()) {
        const bool chase=race.mode==Race::Mode::Chase,least=chase && !race.endless();
        if (chase ? !race.tagged && !race.caught : time<Race::Grace) return;
        const float value=chase && race.endless() ? float(race.caught) : time;
        race.record=better(value,race.best,least);
        records.scored(score(race),race.skill,value,least);
    } else {
        const Course& course=city->courses[race.course];
        const auto* old=records.best(course,race.choice,race.quietest);
        race.best=old ? old->time : 0.f;
        race.record=better(time,race.best,true);
        const auto& laps=race.player.splits;
        race.run.time=time;
        // Carry the path past the line, to the beat after it.
        Records::Pose last=poseOf(player);
        last.p+=player.velocity*(Records::Beat*float(race.run.path.size())-race.elapsed);
        if (race.run.path.size()<Longest) race.run.path.push_back(last);
        if (laps.size()>1) race.run.lap=*std::min_element(laps.begin(),laps.end());
        records.finished(course,race.choice,race.quietest,race.run);
    }
    if (race.record) moment(Moment::Best,race.best>0 ? time-race.best : 0.f);
}

void Game::raceLog(bool leaving) {
    if (race.tag() || race.event) return;
    const int home=int(std::ranges::count_if(race.rivals,[](const Race::Rival& r) {return r.progress.finish>0;}));
    if (home==race.home && !leaving) return;
    const std::string_view none="-";
    const auto vehicle=[&](const Vehicle& car,const Airfield::Pilot& flown,const Skipper& sailed) {
        return flown.active ? skyport::airframe(flown.plane.craft).name : sailed.active ? hullOf(sailed.boat.vessel).name : spec(car.model).name;
    };
    const float time=race.player.finish;
    if (race.home<0) {
        const Course& course=race.craft ? *race.craft : city->courses[race.course];
        records.placed(course,race.skill,race.place);
        const std::time_t now=std::time(nullptr);
        std::tm local{};
        char date[24];
        std::strftime(date,sizeof(date),"%Y-%m-%d %H:%M:%S",localtime_r(&now,&local));
        if (!race.craft) records.drove(date,race.run);
        std::string settings;
        for (int i=0;i<Handling::Count;++i) settings+=(i ? "/" : "")+std::to_string(handling.at(i));
        const auto wet=[](const Weather& w) {return std::to_string(std::lround(100*w.wet))+"%";};
        race.facts=row(date,records.version,course.name,vehicle(player,pilot,skipper),race.craft ? std::string(none) : settings,
            race.craft ? none : densities[int(race.quietest)],race.solo() ? "Off" : Race::levels[race.skill],
            race.weather.name(),race.weather.fixed ? "fixed" : std::to_string(int(race.weather.phase)),wet(race.weather)+">"+wet(weather),
            race.craft || race.closed ? none : race.barricades ? "On" : "Off",race.craft ? std::to_string(race.repairs) : "Off",
            race.craft ? std::string(none) : std::to_string(std::ranges::count_if(race.run.path,&Records::Pose::cut)),
            std::to_string(race.craft ? race.field() : race.grid.back()+1),std::to_string(race.place)+" of "+std::to_string(race.field()),
            raceTime(time),raceSplit(0.f)); // Keep the Cut column aligned with older races in the same log.
    }
    race.home=home;

    // In the order of the results. Whoever is still driving has no time there either.
    std::vector<const Race::Rival*> field;
    for (const auto& r:race.rivals) if (r.placed()) field.push_back(&r);
    std::ranges::stable_sort(field,[](const auto* a,const auto* b) {
        const auto& p=a->progress;
        const auto& q=b->progress;
        return p.finish>0 ? q.finish<=0 || p.finish<q.finish : q.finish<=0 && p.distance>q.distance;
    });
    const float first=field.empty() ? 0.f : field.front()->progress.finish;
    std::string line=row(race.facts,first>0 ? raceSplit(time,first) : std::string(none));
    for (int place=1;const auto* r:field) {
        place+=place==race.place;
        line+='\t'+std::to_string(place++)+' '+std::string(vehicle(r->car,r->pilot,r->skipper))+' '+(r->progress.finish>0 ? raceTime(r->progress.finish) : std::string(none));
    }
    records.log(race.entry,std::move(line));
}
} // namespace night

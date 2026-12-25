#pragma once
#include "NSAircraft.h"
#include <map>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <span>

namespace night {
enum class View : std::uint8_t { Chase, Cockpit, Nose };
enum class Screen : std::uint8_t { Drive, Garage, Routes, Pause, Photo, Atlas, Time, Handling, Phone, Race, Room, Transmitter };
enum class Quality : std::uint8_t { Core, High };
enum class Action : std::uint8_t {
    Garage, Routes, Pause, Photo, Reverse, Camera, Hud, QualitySwitch,
    Prev, Next, Confirm, Back, Pick1, Pick2, Pick3, Pick4, Pick5, Pick6, Pick7, Pick8, Pick9, Atlas,
    Left, Right, Time, Weather, Select, Teleport, Pin, Level, ZoomIn, ZoomOut, Fit, Repair, Paint, Adjust,
    SetRoute, ClearRoute, Areas, EnterRace, StartRace, RestartRace, ExitRace, MapJump, MapRace, EnterChase, Settings, PairPhone,
    NextLevel, NextRace,
    PlayTogether, HostRoom, EnterCode, EraseCode, PasteCode, JoinRoom, CopyCode, LeaveRoom, FriendArrows, MapFriend, JoinEvent
};
// The icons of the city atlas: a course, a ramp or a friend by its index.
constexpr bool mapEvent(Action kind) {return kind==Action::MapRace || kind==Action::MapJump || kind==Action::MapFriend;}
constexpr float GarageWidth=348.f, RaceWidth=400.f, ResultHead=112.f;
constexpr float garageInset(float width) { return .04f*width; }
constexpr int GarageShortcuts = int(Action::Pick9) - int(Action::Pick1) + 1;
struct Lens {
    V3 p{};
    float yaw=0,pitch=0,roll=0,fov=58; // Vertical FOV in degrees, rotation in radians.
    bool hideCar=false;
    V3 shift{}; // How far the ride shakes the lens out of that place, only for the picture.
};
inline constexpr float MirrorFov=86.f, MirrorAspect=4.f;
inline Lens mirrorLens(const Vehicle& car) {
    const Spec& s=spec(car.model);
    const float vertical=2*std::atan(std::tan(.5f*radians(MirrorFov))/MirrorAspect);
    return {car.body().point({-.48f*s.length,0,.8f*s.height}),car.yaw+Pi,-car.pitch-radians(3.f),
            -car.roll,degrees(vertical)};
}
struct Rig {
    Lens lens{};
    float followYaw=0,yawRate=0,height=0,heightRate=0,camLength=0,orbit=0,tilt=0,zoom=0,lookTimer=0;
    // 0 follows behind the vehicle, 1 shows its front from the given side.
    // Beyond that the shot drifts by the second.
    float reveal=0,side=1;
    V3 lag{},lagRate{};
    float pull=0,pullRate=0; // How far the car has run ahead of the lens under power, or back toward it on the brakes.
    float rush=0,rushRate=0; // Follows the nitro, which opens the view and leaves the lens further behind.
    float brace=0; // Draws the view in toward GO, from 0 to 1.
    V3 jolt{},joltRate{}; // What a landing or a hard hit left over.
    float fall=0,rattle=0,tremble=0; // Speed toward the ground while in the air, how hard the last hit still shakes, and the clock of the shaking.
    V2 boomEnd{},postShift{};
    float shock=0,rise=0; // Seconds left after a hard hit, while the car can still spin, slide or roll back, and the speed of the lift in them.
    std::array<float,5> beside{},pace{},slip{},slipRate{}; // Where the boom held the lens beside the car a step ago (position, yaw, height, pitch), its pace without jumps, and what a jump left over.
    bool cut=true;
    std::vector<V3> fallen{}; // Bases of broken fixtures, which no longer block the lens.
    bool fell(const Footprint& f) const {
        return f.fixture!=Fixture::Solid && std::any_of(fallen.begin(),fallen.end(),[&](V3 p) { return len2(f.base-p)<.0025f; });
    }
    void update(const Vehicle& v,const City& city,const Controls& controls,Screen screen,View view,float dt);
    void followFall(const Vehicle& v,bool begin,bool switchView,float dt);
};
struct Destination {std::string name; V3 p; int seat=-1; /* Of the friend it stays with. */};
const std::array<Destination,ZoneNames.size()>& destinations();
struct Navigation {
    static constexpr int Custom=int(ZoneNames.size())+1; // After the districts and the row that clears the active route.
    Destination pin{"Waypoint",{}};
    const Destination* goal() const;
    Route route;
    int destination=-1;
    float remaining=0,turnDistance=0,turnAngle=0,cooldown=0;
    float age=0; // Seconds since the route was planned.
    std::string nextStreet;
    std::size_t cursor=0;
    void choose(int index,const City& city,const Vehicle& player);
    void update(const City& city,const Vehicle& player,float dt);
};
struct Weather {
    static constexpr int Count = 5;
    float cloud = .22f, rain = 0, wet = 1;
    double phase = 0;
    bool fixed = false;
    int preset() const;
    std::string_view name() const;
    void choose(int index);
    void seek(double seconds);
    void tick(float dt);
};
struct Phone {
    // Status codes shared with the Mac controller transport. The QR is only
    // present while waiting for a phone, never serialized with preferences.
    enum Phase : std::uint8_t { Starting, Pairing, Paired, Disconnected, Expired, NoNetwork, Failed };
    Phase phase=Starting;
    static constexpr int MaxSide=65;
    int side=0;
    std::vector<std::uint8_t> modules;
};
struct Game;
// A radio control transmitter, plugged in or paired as a joystick. The Mac side fills in name, axes and now before each
// frame. What each stick and switch is for is guessed from the usual layout until the driver shows it.
struct Transmitter {
    enum Use : std::uint8_t { Steering, Gas, Brake, Handbrake, Nitro, Reset, Camera, Count };
    static constexpr std::array<std::string_view,Count> names{"Steering","Gas","Brake","Handbrake","Nitro","Recover","Camera"};
    struct Input {
        int index=-1; // Into now, or none.
        float rest=0, full=1, left=0; // Where it lies untouched, all the way and, for the steering, all the way left.
        bool operator==(const Input&) const = default;
        bool valid(bool both) const;
    };
    using Layout=std::array<Input,Count>;
    std::string name; // Empty while there is none.
    int axes=0; // The first ones of now, the others are switches.
    std::vector<float> now; // 0 to 1 over the range of each.
    Layout layout{};
    int learning=-1; // The use being shown.
    // An axis from the report. One pushed past its end comes round as a huge number.
    static float scaled(long value,long low,long high,int bits);
    // The layout every radio has from the factory. False for any other joystick.
    bool guess(std::span<const int> usages);
    float amount(int use) const; // 0 to 1, the steering from -1.
    void learn(int use,bool everything);
    void skip();
    void cancel();
    void listen(float dt);
    void drive(Game& game,Controls& input,bool focused,float silence);
    void lost(Game& game,Controls& input);
private:
    bool everything=false,active=false,switched=false,told=false;
    std::array<bool,2> live{}; // The pedals, once they were seen at rest.
    Layout before{};
    std::vector<float> from,low,high;
    float anchor=0,settled=0;
    int moving=-1,side=0;
};
// Friends in the same city. Status codes shared with the Mac's room transport.
// The Mac side sets phase, clock, self, members, direct, ping, code and inbox
// before each frame, and sends then clears outbox after it.
struct Room {
    enum Phase : std::uint8_t { Starting, Open, Joining, Joined, NotFound, Full, Outdated, Lost, NoNetwork, Failed, Alone };
    static constexpr int Seats=8, CodeLength=6, NameLength=12;
    static constexpr bool StreetCars=true; // False keeps the streets empty while friends are here.
    static constexpr std::uint8_t Everyone=255;
    static constexpr std::uint32_t Version=7; // Raise whenever a message, a road or a course changes. Only equal versions meet.
    static constexpr std::string_view Alphabet="346789ACDEFGHJKMNPQRTUVWXY"; // Codes leave out what is easily misread.
    static constexpr std::uint16_t Silent=65535; // The ping of a friend who has stopped answering.
    // One per seat, clear of the yellow, coral and cyan the instruments already use.
    static constexpr std::array<RGB,Seats> colors{0x5a9cff,0xff6fb5,0x5fd96a,0xb48cff,0xff9a3c,0xcdea4e,0x3bcbe0,0xff5450};
    // Whoever gave no name, and everyone where names don't belong, such as the phone.
    static const std::string& plain(int seat) {
        static const std::array<std::string,Seats> names{"Player 1","Player 2","Player 3","Player 4","Player 5","Player 6","Player 7","Player 8"};
        return names[seat];
    }
    std::optional<std::string> mine{}; // The player's own name, kept in the settings. None before the first time they were asked.
    std::array<std::string,Seats> names{}; // What friends call themselves, empty until they have told.
    const std::string& name(int seat) const {
        const std::string& given=seat==self && mine ? *mine : names[seat];
        return given.empty() ? plain(seat) : given;
    }
    static std::string legible(std::string_view text,bool typing=false); // What every font here has of it, in the length of a name.
    Phase phase=Alone;
    int session=0; // Changes with every host, join and leave, so the Mac side knows to reconnect.
    double clock=0; // Seconds, the same on every Mac.
    int self=0;
    std::uint8_t members=0,direct=0; // One bit per seat.
    std::array<std::uint16_t,Seats> ping{};
    std::array<char,CodeLength> code{};
    struct Message { std::uint8_t seat=0; bool reliable=false; /* Only when sending. */ std::vector<std::uint8_t> bytes{}; };
    std::vector<Message> inbox,outbox; // The Mac side fills and drains these once per frame.
    bool together() const {return phase==Open || phase==Joined;}
    bool guest() const {return phase==Joined;}
    bool opening() const {return phase==Starting || phase==Joining;}
    bool coded() const {return code[0] && (phase==Starting || together());} // There is a code to pass on.
    bool member(int seat) const {return seat>=0 && seat<Seats && ((members>>seat)&1);}
    // Everyone else has a fixed place in Race::rivals, taken or not.
    int slot(int seat) const {return seat<self ? seat : seat-1;}
    int seat(int slot) const {return slot<self ? slot : slot+1;}

    // The rest belongs to the game. What a race or Chase starts from.
    struct Plan {
        std::uint8_t mode=0,course=0,duration=0,model=0,traffic=0;
        std::uint8_t head=0; // Head start of a Chase in seconds.
        std::int8_t skill=0;
        std::int8_t runner=-1; // Seat that everyone else hunts.
        bool intro=true,repair=true;
        Spawn origin{};
    };
    // The event the host started last, kept even by a Mac that has left it.
    struct Event {
        std::uint8_t id=0; // Zero before the first one.
        bool tag=false,over=true;
        int runner=-1,lead=0; // The lead is the racer whose Mac drives the computers.
        double go=0;
        float limit=0;
        std::uint8_t racing=0,driving=0; // Seats still in it, and those not yet across the line.
        bool left=false; // By the player, who needs no second invitation.
        std::array<float,Seats+1> along{}; // Course distance of each entrant when last heard, also for those who only look on.
        std::array<float,Seats> times{}; // Of those across the line.
        double home=0; // When the last one was.
    } event{};
    Plan plan{}; // Of that event, for another go.
    std::optional<Plan> wish{}; // A guest's request, held by the host until nobody is mid-race.
    bool waiting=false; // The player's own request is held.
    static constexpr std::string_view Held="Starts when everyone is done";
    int wishSeat=-1,entered=-1; // The session this game has taken its seat in.
    // An event that a friend wants to start. It begins once everyone has joined, or with those who have when the time is up.
    struct Call {
        std::uint8_t id=0,joined=0; // Of the coming event, zero without one, and a bit per seat.
        int by=0; // Seat.
        double until=0;
        Plan plan{};
    } call{};
    std::uint8_t issued=0; // The host's last event number.
    std::vector<std::uint8_t> lineup{}; // The host's last start message, for whoever joins later.
    // The last state of each friend and when each seat last drove, also while a computer has their place here.
    struct Seen {double time=-1,away=-1,drove=-1; V3 p{},velocity{}; float yaw=0; std::uint8_t model=0,paint=0,cuts=0;};
    std::array<Seen,Seats> seen{};
    double time=0; // The shared clock at the last fixed step.
    double sent=0,shared=0,started=0,moved=0; // When the car state, the world and a parked car last went out, and an event was first heard of.
    V2 sentVelocity{};
    V3 sentPlace{};
    std::uint8_t known=0,cuts=0; // Seats already greeted, and how often this car has jumped.
    std::array<float,Seats> budget{}; // Reliable messages each seat may still send.
    // The street cars as another Mac has them: every guest's for the host, the host's for a guest. NSRoomTraffic.cpp.
    struct Street {
        struct Told {
            int id=0,road=-1,next=-1,look=0,again=0; // Again: how often to repeat it, in case it got lost.
            std::uint32_t dents=0;
            double time=0,travel=0;
            float speed=0,pull=0;
            V3 p{},velocity{};
        };
        std::vector<Told> told{};
        double sent=0,dented=0; // When cars and damage last went out.
        double heard=-1;
        Sight sight{};
        Vehicle car{}; // The guest's, on no road before it is known.
        std::uint8_t round=0,cuts=0; // The round goes up when a guest has emptied its street.
        bool fresh=false;
    };
    std::array<Street,Seats> street{};
    struct Own { bool guest=false,timeFixed=false,weatherFixed=false; double local=0,phase=0; } own{}; // Put back when a guest leaves.
};
// Below the characters of a code and the key that takes the last one back.
constexpr int CodeColumns=9, CodeJoin=27, CodePaste=28;
constexpr int PhoneRow=8, TransmitterRow=9, TrafficRow=10, RaceRow=11, ChaseRow=12, TogetherRow=13, UpdateRow=14, PauseRows=16;
inline constexpr RGB GhostColor=0x9d8bff; // The player's best run, on the road and on the map.
// The player's own results in races and Chase, kept on this Mac. NSRecords.cpp.
struct Records {
    // The car at one beat of a run.
    struct Pose {V3 p{}; float yaw=0,pitch=0,roll=0,steer=0; bool cut=false; /* Set down here by a reset. */};
    using Path=std::vector<Pose>;
    static constexpr float Beat=.1f; // Seconds from one pose to the next, from GO on.
    struct Run {
        float time=0;
        float lap=0; // The quickest lap of all runs, zero on a sprint.
        std::vector<float> gates; // Race clock at every gate, lap after lap.
        Path path; // Only of the run being driven. That of the best is on disk.
    };
    // Every vehicle and traffic level has its own best, so each car is worth coming back for.
    const Run* best(const Course& course,Model car,Traffic::Density traffic)const; // Null before the first finish.
    int beaten(const Course& course)const; // The highest level won there, or -1.
    Path ghost(const Course& course,Model car,Traffic::Density traffic)const; // How the best run was driven, if it is known.
    float score(std::string_view name,int level)const; // Of Chase, say the quickest catch. Zero before the first.
    // Better results replace what is there and are on disk when these return.
    void finished(const Course& course,Model car,Traffic::Density traffic,const Run& run);
    void won(const Course& course,int level);
    void scored(std::string_view name,int level,float value,bool least);
    void open(const std::string& folder); // Without one nothing is kept.
private:
    std::string folder;
    std::string file()const {return folder+"/Records.txt";}
    std::map<std::string,Run,std::less<>> runs; // By the names of the course, the car and the traffic.
    std::map<std::string,float,std::less<>> marks; // Levels won and scores.
    std::set<std::string,std::less<>> later; // What only a newer version understands stays in the file.
    bool read(std::string_view line);
    void load();
    void save();
};
struct Ground; // What the computer driver in a Chase knows of the land around, see NSChase.
struct Race {
    static constexpr int Field=9;
    enum class Mode { Circuit, Chase, Escape };
    Mode mode=Mode::Circuit;
    bool tag()const{return mode!=Mode::Circuit;}
    // Slots other drivers can take, all seven other seats while in a room. Skip any that is not here.
    int company=0;
    std::size_t opponents()const{return active && !tag() ? rivals.size() : company ? company : active ? pack : 0;}
    // A room's shared event. Zero when this Mac runs it alone.
    std::uint8_t event=0;
    double go=0; // Shared time of GO.
    Handling rules{}; // The host's, used by everyone during the event.
    Handling even{}; // The same with the best abilities of all friends' cars.
    int foe=0; // Rival the Chase instruments point at.
    std::array<std::uint8_t,Field> grid{0,1,2,3,4,5,6,7,8}; // Starting place of each rival, then the player's.
    static constexpr std::array<int,4> minutes{1,3,5,10};
    int duration=0;
    static constexpr int Endless=int(minutes.size()); // No time limit, alone against the computer.
    bool endless()const{return tag() && !company && !event && duration==Endless;}
    int pack=1,caught=0; // Opponents on the road in a Chase, and runners the player has caught in an endless one.
    static constexpr float Reward=30,Relief=45; // Seconds that a catch adds there, and until the next hunter joins.
    Traffic::Density traffic=Traffic::Density::Off, chaseTraffic=Traffic::Density::Off;
    bool closed=false; // The course is a race track of its own, which street traffic cannot enter.
    Traffic::Density& density() {return tag() ? chaseTraffic : traffic;}
    Traffic::Density density() const {return tag() ? chaseTraffic : closed ? Traffic::Density::Off : traffic;}
    float limit()const{return !endless() ? 60.f*minutes[std::min(duration,Endless-1)] : mode==Mode::Chase ? 120+Reward*float(caught) : 1.e6f;}
    Spawn origin{}; // Where it was called, and where leaving it returns to.
    Spawn line{};   // Start line, on the road's centre.
    bool tagged=false,timedOut=false;
    bool ending()const{return tagged||timedOut;}
    bool solo()const{return skill<=Off && !tag() && !event;} // Only the clock to beat.
    bool won()const{return endless() ? record : tag() ? (mode==Mode::Chase ? tagged : timedOut) : solo() ? record : place==1;}
    std::shared_ptr<Ground> ground{};
    static constexpr std::array<std::string_view,5> levels{"Rookie","Club","Sport","Expert","Elite"};
    static constexpr int Off=-1; // Leaves only people on the grid.
    int lowest()const{return tag() ? 0 : Off;}
    static constexpr float Perfect=1.5f; // The pace of a driver who uses all that the car has.
    // How long the opponent from this place on the grid takes, as a share of the best that the player's own car can do.
    // The quickest one starts in front, so they are met one after the other. Drivers lose their time in bends, so what
    // counts is how much of the best time the bends of the course take. Beginners need some seconds to get past them all.
    static float par(int skill,int place,float best,float bends) {
        constexpr std::array<float,5> always{1.2f,1.07f,1.02f,1.02f,1.01f},bent{.53f,.46f,.4f,.22f,.15f},crowd{8.f,4.f};
        const auto level=std::size_t(std::max(0,skill));
        float quickest=always[level]+bent[level]*bends+crowd[level]/best;
        quickest=std::max(quickest,1.08f-.01f*float(level)); // Without any bend each level is still quicker than the one below.
        if (level==4) quickest=std::min(quickest,1.02f+5.f/std::max(90.f,best)); // The best lose a few seconds, however long the course is.
        return quickest+(skill>0 ? .02f : .04f)*float(place)/float(Field-2);
    }
    struct Progress {
        float distance=0; // Cumulative metres. Negative behind the stripe on the grid.
        int next=0;
        float finish=0;
        float passed=-60; // Race clock when the player crossed the last gate.
        std::vector<float> splits; // Elapsed time of each completed lap, in seconds.
        void count(const Course& track,float clock); // Counts every gate and lap behind the distance as driven.
    };
    static constexpr float OffCourse=-200; // The distance of a driver who isn't in the event.
    struct Rival {
        Vehicle car{},previous{};
        int finish=0; // Paint option.
        Progress progress{};
        float offset=0,speed=0,pace=1,late=1,reaction=0,blocked=0; // The pace goes from that of the start to the late one of the finish.
        // Of a computer driver in a Chase: its plan, where it last got on, and how often in a row it was put back without getting away.
        Route pursuit{};
        float reroute=0,stalled=0;
        Spawn headway{};
        int repeats=0;
        float reset=OffCourse; // The distance at which the last reset put it.
        // A computer driver on this Mac, one that another Mac drives, or a friend.
        enum class Driver : std::uint8_t { Computer, Host, Friend };
        Driver driver=Driver::Computer;
        bool here=true,solid=true; // Drawn, and able to be hit.
        bool touched=false; // Hit during the last step, with the change in speed and spin that gave it.
        V2 shove{};
        float swing=0;
        Knock knock{}; // The player's part of it.
        static constexpr float Shoved=3; // The most speed one hit gives a computer driver, who stays on their line.
        std::uint8_t cuts=0; // Counts placements that must not be smoothed over.
        bool remote()const{return driver!=Driver::Computer;}
        bool person()const{return here && driver==Driver::Friend;}
        bool racing()const{return here && progress.distance>OffCourse;}
        bool placed()const{return progress.distance>OffCourse || progress.finish>0;} // Has a line in the results.
        // The newest state from another Mac, carried forward to the present.
        struct Feed {
            double time=-1,until=0; // Stamp of that state, and when to stop showing it.
            V3 p{},velocity{},spin{}; // Spin is the angular velocity in world axes.
            float heave=0,along=0,across=0; // Acceleration along and across the path.
            Frame axes{};
            bool loose=false,menu=false;
            V2 heard{}; // Velocity as sent. For a computer driver of ours p, heard and heardAt hold what went out last.
            double heardAt=0;
            std::uint8_t cuts=0;
            float steer=0,rpm=0;
            bool handbrake=false,burning=false;
            std::array<float,4> travel{};
            // What is left of the last correction, faded out instead of jumping.
            V3 drift{},driftRate{},twist{},twistRate{};
            // Contacts solved here that the other Mac's states may not show yet.
            struct Push { double time=-1,until=-1; V2 velocity{}; float spin=0; };
            std::array<Push,16> pushes{};
            int pushed=0;
            // One run-in of the two cars, touch after touch: what the player's gave this one,
            // and what the player has taken of what this one gave, by the word of the other Mac.
            struct Bout { double time=-1,last=-1; Knock sum{}; } given{},taken{};
        } feed{};
    };
    std::array<Rival,Field-1> rivals{};
    Progress player{};
    Records::Run run{}; // The player's, so far.
    float best=0; // What the player has to beat here, or zero without an earlier result.
    bool record=false; // This result did.
    struct {
        bool on=true; // Chosen in the setup.
        Records::Path path; // Of the best run, empty without one or with anybody else on the course.
        Vehicle car{},previous{};
    } ghost{};
    std::uint8_t cuts=0; // Those of the player when the last pose was noted.
    Traffic::Density quietest=Traffic::Density::Busy; // Traffic turned down on the way counts for the whole run.
    int course=-1,skill=2,place=Field;
    bool repair=true; // Damage only shows and can be mended. Otherwise it counts to the end.
    Model choice=Model::Kestrel;
    bool active=false,offCourse=false;
    Model pacer=Model::Kestrel; // The quickest car of all friends in an event.
    static constexpr float Split=2.8f; // How long a split or a lap time stays in view.
    float elapsed=0,lapStart=0,splitTime=0,missedTime=0;
    struct { bool down=false; float rest=0,at=-1.e3f; } start{}; // The gas before GO: how long it was up, and when it went down.
    double elapsedRest=0; // What a float could not hold of it.
    bool finished()const{return player.finish>0;}
    Race fresh()const; // Same settings, no event.
    // Both cars start on the same line. The runner leaves first, and the
    // clock only starts once the hunter may go.
    static constexpr float Intro=3.8f,Swing=2.f,Leave=.55f,Results=2.8f;
    static constexpr std::array<std::uint8_t,4> Heads{3,5,10,15};
    float head=0; // Seconds the runner leaves earlier, as chosen. Zero for the usual.
    float usualHead()const; // Depends on the level against the computer.
    std::set<float> heads()const {std::set<float> all(Heads.begin(),Heads.end()); all.insert(usualHead()); return all;} // To choose from.
    float headStart()const{return !tag() ? 0.f : waited+(head>0 ? head : usualHead());}
    static constexpr float Grace=3; // Seconds a hunter of the computer waits at most for a player who still stands on the line. Caught within as many more is no result.
    float waited=0; // How long it did.
    float launch()const{return mode==Mode::Chase ? headStart() : 0.f;} // When the player may go.
    bool again=false; // Another go at the same event, with a shorter wait. Friends keep the full count.
    float beat()const{return again && launch()<=0 ? .6f : 1.f;} // Seconds for each count. A head start is always in real ones.
    float ready()const{return event || launch()<=0 ? -3*beat() : again ? 0.f : -1.f;} // The countdown follows the intro, at one moment for all friends.
    bool intro()const{return active && elapsed<ready();}
    float clock()const{return std::max(0.f,elapsed-headStart());}
    static constexpr float Idle=3; // Metres a second. Any slower, and the clock of an endless escape stops.
    float still=0; // Seconds of it in which the player of an endless escape only stood there.
    float lasted()const{return std::max(0.f,clock()-still);}
    static constexpr float Reach=200,Patience=10; // In an endless chase, metres to a runner and seconds beyond them until it has got away.
    float slipping=0; // Seconds out of reach. They run back while the player gains on the runner from less than three times as far. Below zero, one has just got away.
    int called=0; // The place the instruments show. It follows once another one has held for a moment.
    float holding=0;
    float over=0; // Seconds since the player finished. The world runs on behind the results.
    int field()const{return 1+int(std::count_if(rivals.begin(),rivals.end(),[](const Rival& r) {return r.placed();}));}
    // A Chase in a room has no computer driver.
    enum class Setup : std::uint8_t { Role, Course, Vehicle, Color, Skill, Ghost, Limit, Head, Repair, Traffic };
    std::vector<Setup> setupRows()const{
        std::vector rows{tag() ? Setup::Role : Setup::Course,Setup::Vehicle,Setup::Color};
        if (!company || !tag()) rows.push_back(Setup::Skill);
        if (!company && !tag()) rows.push_back(Setup::Ghost);
        if (tag()) rows.insert(rows.end(),{Setup::Limit,Setup::Head});
        rows.push_back(Setup::Repair);
        if ((tag() || !closed) && (!company || Room::StreetCars)) rows.push_back(Setup::Traffic);
        return rows;
    }
    int startRow()const{return int(setupRows().size());}
    int settingsRow()const{return active ? 1 : startRow()+1;}
    // The buttons of the results. The next level is there for the taking after a win, but not after the first few seconds of an endless
    // Chase, which are a record as well.
    std::vector<Action> resultRows()const{
        std::vector rows{Action::RestartRace};
        if (won() && (!endless() || pack>1 || caught) && skill>Off && skill+1<int(levels.size()) && (!company || !tag()))
            rows.push_back(Action::NextLevel);
        if (!tag()) rows.push_back(Action::NextRace);
        rows.push_back(Action::ExitRace);
        return rows;
    }
    int lastRow()const{return active ? (finished() ? int(resultRows().size())-1 : 3) : settingsRow();}
};
// What just happened on the road, for the instruments, the sound and the lens. Only the last one of each kind.
struct Moment {
    enum Kind : std::uint8_t { NearMiss, Slipstream, Drift, Air, Start, Pass, Passed, Split, FinalLap, Best, Count };
    double time=-1.e9; // Game::seconds when it happened.
    float value=0; // Nitro earned, or seconds behind the best time.
    float side=0; // From -1 on the left to 1 on the right.
    int count=0; // How often in this event.
};
struct Game {
    Records records{};
    std::array<Moment,Moment::Count> moments{};
    void moment(Moment::Kind kind,float value=0,float side=0) {auto& m=moments[kind]; m={seconds,value,side,m.count+1};}
    Race race{};
    int nearbyRace()const; // Entry pad under a stopped player, or -1.
    int mapRace()const; // Pad selected in the atlas, or -1.
    int courseBeside(int step)const; // From the chosen course, from the easiest to the hardest and round again.
    void nextRace(int course,int skill); // From the results straight into another one.
    int mapFriend()const {return movingPin() ? mapPin.seat : -1;}
    // Friends. The menu calls these and startRace, and reads room.phase and room.code.
    Room room{};
    void hostRoom();
    bool joinRoom(std::string_view code); // False if it can't be a code.
    void leaveRoom();
    void rename(std::string_view name); // Tells friends too.
    const Vehicle* friendCar(int seat)const; // Null for the player and for a seat nobody drives in.
    bool friendRacing(int seat)const {return !room.event.over && ((room.event.racing>>seat)&1);}
    // What friends are about to start or already in, as long as the player can still join.
    struct Invitation {int seat=0; const Room::Plan* plan=nullptr; float wait=0; bool joined=false,running=false;};
    std::optional<Invitation> invitation()const;
    bool eventOpen(int seat)const; // Whether this seat can join the event that is running.
    void joinEvent();
    void followFriends();
    bool friendArrows=true; // Point to every friend while driving, not only name the cars close by.
    std::optional<std::string> codeEntry{}; // The code being typed, while there is one.
    std::optional<std::string> nameEntry{}; // The player's name while it is being typed.
    int nameRow()const {return int(roomRows().size())+room.self;} // Among the rows of friends, which follow the buttons.
    bool requestCopy=false,requestPaste=false;
    void typeCode(std::string_view text); // Adds what belongs in a code.
    void typeName(std::string_view text); // A backspace takes the last letter back.
    void paste(std::string_view text);
    std::vector<Action> roomRows()const; // What the buttons of the Play together screen do now.
    void roomAction(Action command);
    void startRace(bool intro=false); // In a room, starts it for everyone.
    void restartRace();
    const Handling& tuning()const{return race.active && race.event ? race.even : handling;} // Of the player's car.
    void lineUp(Race next,const Spawn& box={});
    std::vector<Model> opponents(int course,Model mine,int skill)const; // For each place on the grid.
    void advanceChase(Race::Rival& rival,float dt);
    void chaseStep(float dt);
    void chaseRecover();
    void endlessStep(); // NSEndless.cpp
    std::array<Spawn,2> chaseGrid()const;
    std::vector<Spawn> chasePack(const std::array<Spawn,2>& front,V3 line,std::span<const Model> models)const;
    Controls rollOut(const Vehicle& car)const;
    void exitRace();
    bool raceAction(Action command);
    void raceStep(float dt);
    void raceRecover();
    void raceRoll(float distance,float speed); // Into a race that is running, on the move.
    void raceMoments(float dt); // Finds out about places won and lost and the final lap.
    // NSRecords.cpp. Nothing is kept or compared in a room, where the cars are evened out.
    void raceMark(); // What the player has to beat.
    float chaseBest()const; // The best result so far in a Chase like the one set up.
    void raceGate(float clock); // One gate further.
    void raceTrace(); // One step further, for the player's path and the ghost.
    void raceRecord(); // The result.
    Vehicle visibleGhost()const;
    float ghostStrength(const Vehicle& car)const; // Zero where it would block the view, and at the end of its run.
    void raceContacts(V3 from,float dt);
    void watchStart(float gas,float dt);
    Vehicle visibleRival(int index)const;
    Traffic visibleTraffic()const;
    Phone phone{};
    Transmitter transmitter{};
    std::shared_ptr<const City> city;
    Vehicle player{},previous{};
    struct TireTrail {
        struct Sample {
            V3 center,halfSpan;
            double time;
            float opacity;
            bool start;
        };
        static constexpr int Capacity=1024;
        std::vector<Sample> samples;
        int next=0;
        float pressure=0;
        V3 advance{}; // Current contact motion for the interpolated render pose.
        Span span{};
        std::vector<std::array<V3,3>> pavement;
        float height(const City& streets,V3 point,const Hit& hit,V2& grade);
    };
    std::array<TireTrail,4> tireTrails{};
    void recordTireMarks();
    void breakTireMarks();
    void drawTireMarks(Mesh& out,int detail) const;
    Spawn lastRoad{};
    Traffic traffic{};
    Airfield airfield{};
    std::vector<V3> cars()const; // Everyone the planes have to look out for.
    void flyPlanes(float dt);
    using Density = Traffic::Density;
    static constexpr std::array<std::string_view,4> densities{"Off","Light","Moderate","Busy"};
    float aspect=16.f/9.f;
    void setTraffic(Density preset);
    void restoreScenery(float dt);
    Sight sight()const;
    Controls filtered{};
    Handling handling{};
    Navigation nav{};
    Destination mapPin{"Waypoint",{}};
    std::vector<Spawn> mapLevels;
    int mapLevel=0;
    V2 mapCenter{}, mapCursor{}; // World meters. The cursor moves freely between drivable lanes.
    V2 pointer{-1,-1}; // Normalized viewport coordinates.
    float mapZoom=1, directionHold=0;
    bool mapMoved=false;
    void panMap(V2 world);
    void zoomMap(float factor,V2 anchor);
    Rig rig{},previewRig{};
    Lens lastLens{};
    std::optional<Lens> tripod{}; // Fixed development view, away from the car.
    Screen screen=Screen::Drive;
    View view=View::Chase,lastView=View::Chase; // The chosen view, and the one the lens was last placed for.
    Quality quality=Quality::High;
    double seconds=0,accumulator=0;
    // Port Sable's civil clock can be edited without moving traffic or rewinding the simulation.
    double localSeconds=40*60;
    bool timeFixed=false,timeInPhoto=false,weatherMenu=false;
    Weather weather{};
    float solarHeight() const {return -.85f*std::cos(float((localSeconds/86400.)*Tau));}
    float daylight() const {return smooth(-.20f,.16f,solarHeight());}
    float resetTime=0,uiTime=0,noticeTime=0;
    int selection=0,pauseSelection=-1,emergencyResets=0;
    Screen beforePhone=Screen::Drive, beforeRace=Screen::Drive;
    int phoneSelection=0, eventSelection=-1, eventParent=-1;
    bool settingsRow(int row)const {
        if (row==TrafficRow && eventSelection>=0 && race.closed && !race.tag()) return false;
        if (((row==TrafficRow && eventSelection<0) || row==5) && room.guest()) return false; // The host's.
        if (row==TrafficRow && room.together() && !Room::StreetCars) return false;
        if (row==TransmitterRow) return !transmitter.name.empty();
        if (eventSelection<0) return row!=UpdateRow || updateAvailable;
        return row==0 || row==3 || row==4 || row==5 ||
               row==7 || row==PhoneRow || row==TrafficRow;
    }
    Density& trafficSetting() {return eventSelection<0 ? traffic.density : race.density();}
    Density trafficSetting()const {return eventSelection<0 ? traffic.density : race.density();}
    bool hud=true,needResetRelease=false,requestPhoto=false,requestQuit=false;
    bool updateAvailable=false,requestUpdate=false;
    bool gamepad=false;
    std::string notice;
    std::array<int,ModelCount> finishes{};
    int previewFinish=0;
    explicit Game(std::shared_ptr<const City> map,Quality preset=Quality::High);
    int minuteOfDay() const {return int(localSeconds/60);}
    void setMinuteOfDay(int minute);
    void frame(float delta,Controls raw);
    void advance(float delta,Controls raw);
    // The rest is NSRoom.cpp, called from the frame and the events.
    bool roomBegin(float delta); // False when alone.
    void roomStep();
    void roomEnd();
    void roomBreaks(std::uint8_t to,bool all); // Props broken in this step, or every one lying about.
    void roomRequest(bool again,bool intro);
    void roomRegroup(Race& next)const; // Friends keep their places when an event starts or ends.
    void roomQuit();
    void roomFinish(int slot,float time); // Slot -1 is the player.
    void roomTag();
    void clearStreet(); // For a camera cut to another place. NSRoomTraffic.cpp.
    void fillStreets(); // Tells the traffic whose streets to fill, on the host.
    void action(Action command,const Controls* pedals=nullptr);
    void recover();
    Spawn waypoint(V2 target, int preferRoad=-1) const;
    bool inMap() const {return screen==Screen::Atlas || screen==Screen::Routes;}
    bool movingPin() const { return inMap() && selection == Navigation::Custom; }
    const Destination* mapGoal() const;
    void select(int index);
    void pinAt(V2 world, int preferRoad=-1, bool nudge=false);
    void pinEvent(Action kind, int index); // By its icon.
    const Jump* mapJump() const;
    void selectLevel(int level);
    void setVehicle(Model model,Spawn spawn);
    void notify(std::string text);
    int finish()const{return screen==Screen::Garage ? previewFinish : finishes[int(setup() ? race.choice : player.model)];}
    Vehicle visible() const;
    Lens camera() const;
    bool paused()const{return screen!=Screen::Drive;}
    // The world runs on behind the results. Every other menu holds it still.
    bool results()const{return screen==Screen::Race && race.finished();}
    // A finish to savor: first against others, or better than an earlier run. Alone on the road the first place is no win.
    bool triumph()const{return race.finished() && ((race.won() && race.field()>1) || moments[Moment::Best].value!=0);}
    bool frozen()const{return paused() && !results() && !room.together();}
    bool setup()const{return !race.active && (screen==Screen::Race || eventSelection>=0);}
    float panelEdge(float width)const; // Canvas width taken by the menu beside the vehicle.
    bool gridView()const{return race.intro() && race.elapsed<race.ready()-Race::Swing;} // Opening shot of the start line.
    // The driver's view is only shown between the start and the finish.
    View shownView()const{return player.tumbling || race.intro() || race.over>Race::Leave ? View::Chase : view;}
    bool photoView()const{return screen==Screen::Photo || (screen==Screen::Time && timeInPhoto);}
    bool cockpitView()const{return lastView==View::Cockpit && !player.overboard && !filtered.lookBack && screen!=Screen::Garage && !photoView() && !setup();}
    bool previewing()const{return screen==Screen::Photo || screen==Screen::Garage || setup();}
};

// Commands use pixels from the top-left; all colors are sRGB 0xRRGGBB.
enum class Glyph : std::uint8_t { Text, Line, Rect, Triangle, Glass };
enum class Typeface : std::uint8_t { Label, Emphasis, Display };
enum class Align : std::uint8_t { Left, Center, Right };
struct Draw {
    Glyph kind=Glyph::Text;
    V2 a{},b{},c{};
    RGB color=0xffffff;
    float alpha=1, size=1;
    std::string text;
    Align align=Align::Left;
    Typeface face=Typeface::Label;
};
struct Canvas {
    float width=0,height=0;
    std::vector<Draw> items;
    struct Button {
        V2 p,size;
        Action action;
        int index;
        bool contains(V2 pixel) const {
            const V2 offset=pixel-p;
            return offset.x>=0 && offset.y>=0 && offset.x<size.x && offset.y<size.y;
        }
    };
    std::vector<Button> buttons{};
    V2 pointer{-1,-1},mapOrigin{},mapSize{},mapCenter{};
    float mapScale=0,mapZoom=1;
    V2 worldAt(V2 pixel) const {return mapCenter+(pixel-mapOrigin-mapSize*.5f)/mapScale;}
    V2 pixelAt(V2 world) const {return mapOrigin+mapSize*.5f+(world-mapCenter)*mapScale;}
    bool overMap(V2 pixel) const;
    const Button* buttonAt(V2 pixel) const;
    void button(V2 p,V2 size,Action command,int index=-1,bool selected=false);
    void text(V2 p,std::string_view s,float height,RGB color=0xffffff,Align anchor=Align::Left,
              float alpha=1,Typeface face=Typeface::Label);
    void line(V2 a,V2 b,float thickness,RGB color,float alpha=1);
    void rect(V2 topLeft,V2 extent,RGB color,float alpha=1,float radius=0);
    void glass(V2 topLeft,V2 extent,float radius,float alpha=.57f);
    void playerMark(V2 at,V2 forward,float scale=1);
    void friendMark(V2 at,int seat,bool dimmed=false);
    void tri(V2 a,V2 b,V2 c,RGB color,float alpha=1);
};
void raceMenu(Canvas& canvas,const Game& game);
void roomMenu(Canvas& canvas,const Game& game);
void menuNotice(Canvas& canvas,const Game& game,V2 origin,V2 size); // Below a panel.
float invitationWidth(const Game& game); // Zero when there is nothing to show.
void invitation(Canvas& canvas,const Game& game,V2 topLeft,float height,float alpha=.68f);
void friendTags(Canvas& canvas,const Game& game); // Clear of every pane already on the canvas.
std::string raceTime(float seconds);
Model quickest(const Course& course,std::span<const Model> field,const Handling& rules,float wet);
std::string raceSplit(float seconds); // With its sign.
V2 raceMap(Canvas& canvas,const Game& game,V2 bottomLeft);
void raceHud(Canvas& canvas,const Game& game);
void raceGeometry(Mesh& out,const Game& game,V3 eye);
Spawn placeBehind(Game& game,const Vehicle& car); // Right behind a friend, facing the way they do.
void advanceRivals(Game& game,float dt);
void settle(V3& gap,V3& rate,float hardest); // One step of closing a gap no harder than this, in m/s².
int trafficTarget(const City& city,const Vehicle& player,Traffic::Density density);
void rank(Race& race); // Finds out the place of the player.
bool chaseLane(Game& game,Race::Rival& r,V3 middle,int reach,const std::function<float(const Spawn&)>& cost,const std::function<bool(const Spawn&)>& fits={});
V2 rivalRoom(const Course& course,bool bike,float distance);
float straightOn(const City& city,int road,float s,bool along,float most,Spawn* end=nullptr); // Metres before everybody has to turn off, up to this many. Also the lane there.
// Seconds from this place on the grid to the finish, for a driver of this pace alone on the road.
float raceSeconds(const Course& course,const Spec& s,const Handling& handling,float wet,float pace=Race::Perfect,float grid=0,
                  decltype(&cornerLimit) corner=cornerLimit);
bool adrift(const City& city,const Vehicle& v); // Whether a car has left the quay, or gone so far into a lake that it floats.
void enterWater(Vehicle& v);
void advanceOverboard(Vehicle& v,float dt);
Vehicle interpolateCar(const Vehicle& previous,const Vehicle& now,float f);
float slipstream(const Game& game,const Vehicle& car); // Acceleration gained in the wake of the cars ahead, m/s².
void earnNitro(Game& game,Vehicle& car,const Vehicle& before,float dt); // Once a step for every driver, after the contacts.
float startNitro(float late); // What pressing the gas this many seconds after GO is worth.
Canvas drawInterface(const Game& game,float width,float height);
struct StorySite { Zone zone; V3 p; std::string_view name,story; };
std::span<const StorySite> stories();
void storyGeometry(Tile& out,const City& city,const Cell& cell,int detail);
} // namespace night

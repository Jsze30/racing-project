#pragma once
#include "NSAircraft.h"
#include <memory>
#include <optional>
#include <span>

namespace night {
enum class View : std::uint8_t { Chase, Cockpit, Nose };
enum class Screen : std::uint8_t { Drive, Garage, Routes, Pause, Photo, Atlas, Time, Handling, Phone, Race, Room };
enum class Quality : std::uint8_t { Core, High };
enum class Action : std::uint8_t {
    Garage, Routes, Pause, Photo, Reverse, Camera, Hud, QualitySwitch,
    Prev, Next, Confirm, Back, Pick1, Pick2, Pick3, Pick4, Pick5, Pick6, Pick7, Pick8, Pick9, Atlas,
    Left, Right, Time, Weather, Select, Teleport, Pin, Level, ZoomIn, ZoomOut, Fit, Repair, Paint, Adjust,
    SetRoute, ClearRoute, Areas, EnterRace, StartRace, RestartRace, ExitRace, MapJump, MapRace, EnterChase, Settings, PairPhone,
    PlayTogether, HostRoom, EnterCode, EraseCode, PasteCode, JoinRoom, CopyCode, LeaveRoom, FriendArrows, MapFriend, JoinEvent
};
// The icons of the city atlas: a course, a ramp or a friend by its index.
constexpr bool mapEvent(Action kind) {return kind==Action::MapRace || kind==Action::MapJump || kind==Action::MapFriend;}
constexpr float GarageWidth=348.f, RaceWidth=400.f;
constexpr float garageInset(float width) { return .04f*width; }
constexpr int GarageShortcuts = int(Action::Pick9) - int(Action::Pick1) + 1;
struct Lens {
    V3 p{};
    float yaw=0,pitch=0,roll=0,fov=58; // Vertical FOV in degrees, rotation in radians.
    bool hideCar=false;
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
struct Destination {std::string_view name; V3 p; int seat=-1; /* Of the friend it stays with. */};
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
// Friends in the same city. Status codes shared with the Mac's room transport.
// The Mac side sets phase, clock, self, members, direct, ping, code and inbox
// before each frame, and sends then clears outbox after it.
struct Room {
    enum Phase : std::uint8_t { Starting, Open, Joining, Joined, NotFound, Full, Outdated, Lost, NoNetwork, Failed, Alone };
    static constexpr int Seats=8, CodeLength=6;
    static constexpr std::uint8_t Everyone=255;
    static constexpr std::uint32_t Version=4; // Raise whenever a message, a road or a course changes. Only equal versions meet.
    static constexpr std::string_view Alphabet="346789ACDEFGHJKMNPQRTUVWXY"; // Codes leave out what is easily misread.
    static constexpr std::uint16_t Silent=65535; // The ping of a friend who has stopped answering.
    // One per seat, clear of the yellow, coral and cyan the instruments already use.
    static constexpr std::array<RGB,Seats> colors{0x5a9cff,0xff6fb5,0x5fd96a,0xb48cff,0xff9a3c,0xcdea4e,0x3bcbe0,0xff5450};
    static const std::string& name(int seat) {
        static const std::array<std::string,Seats> names{"Player 1","Player 2","Player 3","Player 4","Player 5","Player 6","Player 7","Player 8"};
        return names[seat];
    }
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
        std::uint8_t mode=0,course=0,duration=0,skill=0,model=0;
        std::int8_t runner=-1; // Seat that everyone else hunts.
        bool intro=true;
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
    } event{};
    Plan plan{}; // Of that event, for another go.
    std::optional<Plan> wish{}; // A guest's request, held by the host until nobody is mid-race.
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
    // The last state of each friend, also while a computer has their place here.
    struct Seen {double time=-1,away=-1; V3 p{}; std::uint8_t model=0,paint=0;};
    std::array<Seen,Seats> seen{};
    double time=0; // The shared clock at the last fixed step.
    double sent=0,shared=0,started=0,moved=0; // When the car state, the world, an event and a parked car last went out.
    V2 sentVelocity{};
    V3 sentPlace{};
    std::uint8_t known=0,cuts=0; // Seats already greeted, and how often this car has jumped.
    std::array<float,Seats> budget{}; // Reliable messages each seat may still send.
    struct Own { bool guest=false,timeFixed=false,weatherFixed=false; double local=0,phase=0; } own{}; // Put back when a guest leaves.
};
// Below the characters of a code and the key that takes the last one back.
constexpr int CodeColumns=9, CodeJoin=27, CodePaste=28;
constexpr int PhoneRow=8, TrafficRow=9, ChaseRow=10, TogetherRow=11, UpdateRow=12, PauseRows=14;
struct Ground; // What the computer driver in a Chase knows of the land around, see NSChase.
struct Race {
    static constexpr int Field=9;
    enum class Mode { Circuit, Chase, Escape };
    Mode mode=Mode::Circuit;
    bool tag()const{return mode!=Mode::Circuit;}
    // Slots other drivers can take, all seven other seats while in a room. Skip any that is not here.
    int company=0;
    std::size_t opponents()const{return active && !tag() ? rivals.size() : company ? company : active ? 1 : 0;}
    // A room's shared event. Zero when this Mac runs it alone.
    std::uint8_t event=0;
    double go=0; // Shared time of GO.
    Handling rules{}; // The host's, used by everyone during the event.
    int foe=0; // Rival the Chase instruments point at.
    std::array<std::uint8_t,Field> grid{0,1,2,3,4,5,6,7,8}; // Starting place of each rival, then the player's.
    static constexpr std::array<int,3> minutes{1,5,10};
    int duration=0;
    Traffic::Density traffic=Traffic::Density::Off, chaseTraffic=Traffic::Density::Off;
    bool closed=false; // The course is a race track of its own, which street traffic cannot enter.
    Traffic::Density& density() {return tag() ? chaseTraffic : traffic;}
    Traffic::Density density() const {return tag() ? chaseTraffic : closed ? Traffic::Density::Off : traffic;}
    float limit()const{return 60.f*minutes[duration];}
    Spawn origin{}; // Where a chase was called, and where leaving it returns to.
    Spawn line{};   // Start line, on the road's centre.
    bool tagged=false,timedOut=false;
    bool ending()const{return tagged||timedOut;}
    bool won()const{return tag() ? (mode==Mode::Chase ? tagged : timedOut) : place==1;}
    Route pursuit{};
    std::shared_ptr<Ground> ground{};
    float reroute=0,stalled=0;
    Spawn headway{}; // Where the opponent in a Chase last got on.
    int repeats=0; // How often in a row it was put back without getting away.
    static constexpr std::array<std::string_view,5> levels{"Rookie","Club","Sport","Expert","Elite"};
    struct Progress {
        float distance=0; // Cumulative metres. Negative behind the stripe on the grid.
        int next=0;
        float finish=0;
        float passed=-60; // Race clock when the player crossed the last gate.
        std::vector<float> splits; // Elapsed time of each completed lap, in seconds.
    };
    static constexpr float OffCourse=-200; // The distance of a driver who isn't in the event.
    struct Rival {
        Vehicle car{},previous{};
        int finish=0; // Paint option.
        Progress progress{};
        float offset=0,speed=0,pace=1,reaction=0,blocked=0;
        float reset=OffCourse; // The distance at which the last reset put it.
        // A computer driver on this Mac, one that another Mac drives, or a friend.
        enum class Driver : std::uint8_t { Computer, Host, Friend };
        Driver driver=Driver::Computer;
        bool here=true,solid=true; // Drawn, and able to be hit.
        bool touched=false; // Hit during the last step, with the change in speed and spin that gave it.
        V2 shove{};
        float swing=0;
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
            bool handbrake=false;
            std::array<float,4> travel{};
            // What is left of the last correction, faded out instead of jumping.
            V3 drift{},driftRate{},twist{},twistRate{};
            // Contacts solved here that the other Mac's states may not show yet.
            struct Push { double time=-1,until=-1; V2 velocity{}; float spin=0; };
            std::array<Push,16> pushes{};
            int pushed=0;
        } feed{};
    };
    std::array<Rival,Field-1> rivals{};
    Progress player{};
    int course=-1,skill=2,place=Field;
    Model choice=Model::Kestrel;
    bool active=false,offCourse=false;
    float elapsed=0,lapStart=0,splitTime=0,missedTime=0;
    bool finished()const{return player.finish>0;}
    Race fresh()const; // Same settings, no event.
    // Both cars start on the same line. The runner leaves first, and the
    // clock only starts once the hunter may go.
    static constexpr float HeadStart=5,Intro=3.8f,Swing=2.f,Leave=.55f,Results=2.8f;
    float headStart()const; // Depends on the level against the computer.
    float launch()const{return mode==Mode::Chase ? headStart() : 0.f;} // When the player may go.
    float ready()const{return launch()>0 && !event ? -1.f : -3.f;} // The countdown follows the intro, at one moment for all friends.
    bool intro()const{return active && elapsed<ready();}
    float clock()const{return std::max(0.f,elapsed-headStart());}
    float over=0; // Seconds since the player finished. The world runs on behind the results.
    int field()const{return 1+int(std::count_if(rivals.begin(),rivals.end(),[](const Rival& r) {return r.placed();}));}
    // A room has no street traffic, and a Chase in one no computer driver.
    enum class Setup : std::uint8_t { Role, Vehicle, Color, Skill, Limit, Traffic };
    std::vector<Setup> setupRows()const{
        std::vector rows{Setup::Vehicle,Setup::Color};
        if (tag()) rows.insert(rows.begin(),Setup::Role);
        if (!company || !tag()) rows.push_back(Setup::Skill);
        if (tag()) rows.push_back(Setup::Limit);
        if (!company && (tag() || !closed)) rows.push_back(Setup::Traffic);
        return rows;
    }
    int startRow()const{return int(setupRows().size());}
    int settingsRow()const{return active ? 1 : startRow()+1;}
    int lastRow()const{return active ? (finished()?1:3) : settingsRow();}
};
struct Game {
    Race race{};
    int nearbyRace()const; // Entry pad under a stopped player, or -1.
    int mapRace()const; // Pad selected in the atlas, or -1.
    int mapFriend()const {return movingPin() ? mapPin.seat : -1;}
    // Friends. The menu calls these and startRace, and reads room.phase and room.code.
    Room room{};
    void hostRoom();
    bool joinRoom(std::string_view code); // False if it can't be a code.
    void leaveRoom();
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
    bool requestCopy=false,requestPaste=false;
    void typeCode(std::string_view text); // Adds what belongs in a code.
    void pasteCode(std::string_view text);
    std::vector<Action> roomRows()const; // What the buttons of the Play together screen do now.
    void roomAction(Action command);
    void startRace(bool intro=false); // In a room, starts it for everyone.
    void restartRace();
    void lineUp(Race next,const Spawn& box={});
    std::vector<Model> opponents(const Course& course,Model mine)const; // The closest in pace first.
    void advanceChase(float dt);
    void chaseStep(float dt);
    void chaseRecover();
    std::array<Spawn,2> chaseGrid()const;
    std::vector<Spawn> chasePack(const std::array<Spawn,2>& front,V3 line,std::span<const Model> models)const;
    Controls rollOut(const Vehicle& car)const;
    void exitRace();
    bool raceAction(Action command);
    void raceStep(float dt);
    void raceRecover();
    void raceContacts(V3 from,float dt);
    Vehicle visibleRival(int index)const;
    Traffic visibleTraffic()const;
    Phone phone{};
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
    Screen beforePhone=Screen::Drive;
    int phoneSelection=0, eventSelection=-1, eventParent=-1;
    bool settingsRow(int row)const {
        if (row==TrafficRow && eventSelection>=0 && race.closed && !race.tag()) return false;
        if ((row==TrafficRow && room.together()) || (row==5 && room.guest())) return false; // Off, and the host's.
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
V2 raceMap(Canvas& canvas,const Game& game,V2 bottomLeft);
void raceHud(Canvas& canvas,const Game& game);
void raceGeometry(Mesh& out,const Game& game,V3 eye);
void advanceRivals(Game& game,float dt);
V2 rivalRoom(const Course& course,bool bike,float distance);
bool adrift(const City& city,const Vehicle& v); // Whether a car has left the quay, or gone so far into a lake that it floats.
void enterWater(Vehicle& v);
void advanceOverboard(Vehicle& v,float dt);
float slipstream(const Game& game,const Vehicle& car); // Acceleration gained in the wake of the cars ahead, m/s².
Canvas drawInterface(const Game& game,float width,float height);
struct StorySite { Zone zone; V3 p; std::string_view name,story; };
std::span<const StorySite> stories();
void storyGeometry(Tile& out,const City& city,const Cell& cell,int detail);
} // namespace night

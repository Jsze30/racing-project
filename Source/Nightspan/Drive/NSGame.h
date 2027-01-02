#pragma once
#include "NSAircraft.h"
#include "NSBoat.h"
#include "NSPeople.h"
#include "NSSea.h"
#include <map>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <tuple>

namespace night {
enum class View : std::uint8_t { Chase, Cockpit, Nose };
enum class Mode : std::uint8_t { Road, Plane, Boat }; // What the player steers. The road vehicle waits for them in the other two.
enum class Screen : std::uint8_t { Drive, Garage, Routes, Pause, Photo, Atlas, Time, Handling, Phone, Race, Room, Transmitter, Controls, QuickTP, AppIcon };
enum class Quality : std::uint8_t { Core, High };
enum class Action : std::uint8_t {
    Garage, Routes, Pause, Photo, Camera, Hud, QualitySwitch,
    Prev, Next, Confirm, Back, Pick1, Pick2, Pick3, Pick4, Pick5, Pick6, Pick7, Pick8, Pick9, Atlas,
    Left, Right, Time, Weather, Select, Teleport, Pin, Level, ZoomIn, ZoomOut, Fit, Repair, Paint, Adjust,
    SetRoute, ClearRoute, Areas, EnterRace, StartRace, CallFriends, RestartRace, ExitRace, MapJump, MapRace, EnterChase, Settings, PairPhone,
    NextLevel, NextRace,
    PlayTogether, HostRoom, EnterCode, EraseCode, PasteCode, JoinRoom, CopyCode, LeaveRoom, FriendArrows, MapFriend, JoinEvent, InviteFriends, MapGarage,
    Handbrake, Nitro, LookBack, Reset, ShowPhoto, MapPark,
    SetClass, Cars, Bikes, NextType, PrevClass, NextClass, Craft,
    MusicBar, MusicPrev, MusicPlay, MusicNext, MusicQuieter, MusicLouder, MusicVolume, CarsQuieter, CarsLouder, CarsVolume,
    Drones, Helicopters
};
// Atlas icons carry the index of the place or friend they represent.
constexpr bool mapEvent(Action kind) {
    return kind==Action::MapRace || kind==Action::MapJump || kind==Action::MapPark || kind==Action::MapFriend || kind==Action::MapGarage;
}
constexpr float GarageWidth=348.f, RaceWidth=400.f, ResultHead=112.f;
constexpr float garageInset(float width) { return .04f*width; }
constexpr int GarageShortcuts = int(Action::Pick9) - int(Action::Pick1) + 1;
constexpr std::array<std::string_view,5> GarageClasses{"D","C","B","A","S"};
constexpr auto RankedClasses=std::span{GarageClasses}.subspan<1>();
// The key of every action on the keyboard and on the gamepad. The host, the menus and the instruments all ask here. NSKeys.cpp.
struct Keys {
    enum Device : std::uint8_t { Keyboard, Gamepad };
    static constexpr std::string_view FireKey="K", FireButton="Gamepad_FaceButton_Right";
    // Where a key counts. The same one can do something else in another place.
    enum Place : std::uint8_t { Road=1, Menu=2, Photo=4, Clock=8, Map=16, Pin=32 /* While it is being moved. */, Garage=64,
                                Atlas=Map|Pin, Paused=Menu|Photo|Clock|Atlas|Garage, All=Road|Paused };
    struct Use {
        std::string_view key{}; // By Unreal's name, empty without one.
        int places=0,spare=0; // The spare ones only as long as no other action has the key there.
    };
    struct Row {
        Action action;
        std::string_view label,setting; // Without a label it stays what it is. The setting is its name on disk.
        int group=0;
        std::array<Use,2> standard{};
    };
    static constexpr int Count=44;
    static constexpr int VibrationRow=Count, TransmitterRow=Count+1, ResetRow=Count+2, BackRow=Count+3, Rows=Count+4; // On the page.
    static constexpr std::array<std::string_view,5> groups{"Driving","View","Menus","Map","Music"};
    static std::span<const Row> rows(); // First those that can be changed.
    static std::string_view name(std::string_view key,bool playstation=false); // As the player reads it. Empty for a key that no action can have.
    std::array<std::array<std::string_view,Count>,2> now{};
    Keys();
    struct Bound { Action action; Device device; std::string_view key; int places; };
    std::vector<Bound> bound()const; // Everything that has a key at the moment.
    Keys forJump()const;
    Keys forFlight()const;
    std::string_view name(Action action,Device device,int place,bool playstation=false)const;
    bool bind(int row,Device device,std::string_view key); // The actions that had it take the old one. False where a fixed key is in the way.
    void load(Device device,const std::array<std::string_view,Count>& saved); // Empty where nothing is.
    bool operator==(const Keys&)const=default;
};
struct Lens {
    V3 p{};
    float yaw=0,pitch=0,roll=0,fov=58; // Vertical FOV in degrees, rotation in radians.
    bool hideCar=false;
    V3 shift{}; // How far the ride shakes the lens out of that place, only for the picture.
};
inline constexpr float MirrorFov=86.f, MirrorAspect=4.f;
inline constexpr float SideMirrorFov=54.f, SideMirrorAngle=20.f;
inline Lens mirrorLens(const Vehicle& car) {
    const Spec& s=spec(car.model);
    const float vertical=2*std::atan(std::tan(.5f*radians(MirrorFov))/MirrorAspect);
    return {car.body().point({-.48f*s.length,0,.8f*s.height}),car.yaw+Pi,-car.pitch-radians(3.f),
            -car.roll,degrees(vertical)};
}
// Each glass looks back along its own flank, with the car at the inboard edge.
// Compose in the car frame to keep both horizons aligned even on a bank.
inline Lens sideMirrorLens(const Vehicle& car,int side) {
    const Spec& s=spec(car.model);
    const V3 mount{s.eye.x+.12f,side*(.5f*s.width+.135f),s.eye.z-.075f};
    const Frame lens=car.body().compose(pose(mount,Pi-side*radians(SideMirrorAngle),-radians(4)));
    const V3 angles=frameAngles(lens);
    const float vertical=2*std::atan(std::tan(.5f*radians(SideMirrorFov))*9.f/16.f);
    return {lens.origin,angles.x,angles.y,angles.z,degrees(vertical)};
}
struct Rig {
    Lens lens{};
    float followYaw=0,yawRate=0,height=0,heightRate=0,camLength=0,orbit=0,tilt=0,zoom=0,lookTimer=0;
    // 0 follows behind the vehicle, 1 shows its front from the given side.
    // Beyond that the shot drifts by the second.
    float reveal=0,side=1;
    // After a catch the lens comes round, from 0 to 1, until the other vehicle is in the picture as well.
    V3 other{};
    float meet=0,meetYaw=0,meetRate=0,meetReach=0,meetAim=0;
    V3 lag{},lagRate{};
    float chaseDrop=0,chaseDropRate=0; // Speed response of the chase boom, independent of lens widening.
    float pull=0,pullRate=0; // How far the car has run ahead of the lens under power, or back toward it on the brakes.
    float rush=0,rushRate=0; // Follows the nitro, which opens the view and leaves the lens further behind.
    float brace=0; // Draws the view in toward GO, from 0 to 1.
    int gear=0; // Of the last step, to feel a shift.
    V3 jolt{},joltRate{}; // What a landing or a hard hit left over.
    float fall=0,rattle=0,tremble=0,way=0; // Speed toward the ground while in the air, how hard the last hit still shakes, the clock of the shaking, and how far along the bumps of the road.
    V2 boomEnd{},postShift{};
    float shock=0; // Seconds left after a hard hit, while the car can still spin, slide or roll back.
    std::array<float,5> beside{},pace{},slip{},slipRate{}; // How far walls held the lens from its place a step ago (position, yaw, height, pitch), the pace of that without jumps, and what a jump left over.
    bool cut=true;
    float ease=0; V3 easeTurn{},easeMove{},easeCar{}; bool looped=false; // From a wall back to a level view and the other way round, from 1 to 0.
    Frame carrier{}; // Follows a car along a wall or over a roof, a little behind its turns.
    std::vector<V3> fallen{}; // Bases of broken fixtures, which no longer block the lens.
    float headroom=.95f; // How much of the upper half of the picture a vehicle on show may take.
    bool fell(const Footprint& f) const {
        return f.fixture!=Fixture::Solid && std::any_of(fallen.begin(),fallen.end(),[&](V3 p) { return len2(f.base-p)<.0025f; });
    }
    void lookAround(const Controls& input,float dt,View view,V2 rise={-radians(35),radians(35)},
                    float yawLimit=radians(100),float speed=0);
    void update(const Vehicle& v,const City& city,const Controls& controls,Screen screen,View view,float dt);
    void followPlane(const Airfield::Flight& plane,const City& city,const Controls& controls,Screen screen,View view,float dt,
                     float previewAspect=.95f,const Airfield::Pilot* pilot=nullptr); // The pilot's load and wake shake the lens.
    void followBoat(const Boat& boat,const City& city,const Sea& sea,const Controls& controls,Screen screen,View view,float dt,
                    float previewAspect=.95f); // NSBoatCamera.cpp
    void followFall(const Vehicle& v,bool begin,bool switchView,float dt);
    // From beside the way it goes, where the view is free and stays so. The way ahead are the places it is about to pass, and things are what stands or drives there besides the city.
    void followWreck(const Vehicle& v,const City& city,std::span<const V3> ahead,std::span<const Footprint> things,bool begin,float dt);
};
float sightRange(const City& city,V3 from,V3 to);
bool openLine(const City& city,V3 from,V3 to); // No house, hill or deck in between.
struct Destination {std::string name; V3 p; int seat=-1; /* Of the friend it stays with. */};
const std::array<Destination,ZoneNames.size()>& destinations();
std::span<const V2> quayLane(const Destination& stop); // On from the last street to the dock, empty for every other stop.
struct Navigation {
    static constexpr int Custom=int(ZoneNames.size())+1; // After the districts and the row that clears the active route.
    Destination pin{"Waypoint",{}};
    const Destination* goal() const;
    float quay() const; // Metres from the end of the route to the dock, over the open quay.
    Route route;
    int destination=-1;
    float remaining=0,turnDistance=0,turnAngle=0,cooldown=0;
    float age=0; // Seconds since the route was planned.
    std::string nextStreet;
    std::size_t cursor=0;
    void choose(int index,const City& city,const Vehicle& player);
    void update(const City& city,const Vehicle& player,float dt,const Vehicle* runner=nullptr);
};
// Whoever steers a boat, as Airfield::Pilot does for a plane.
struct Skipper {
    Boat boat{},last{};
    bool active=false;
    float outside=0; // Seconds beyond the bay.
    static constexpr float Penalty=5; // Seconds for a gate of the slalom that was missed.
    static constexpr float Offshore=1500,Grace=5; // Metres past the edge of the map, and the seconds to turn round.
    static V2 landward(V2 p) {return V2{clamp(p.x,MapLow.x,MapHigh.x),clamp(p.y,MapLow.y,MapHigh.y)}-p;}
    bool beyond() const {return len2(landward(boat.p.xy()))>Offshore*Offshore;}
    Boat shown(float f) const; // This far from the last step to the newest.
    std::array<Spawn,2> clear{}; // Where it last lay in open water, the older one first.
    // A run through the slalom, from either end. Nothing is timed while passed is zero.
    struct Slalom {int passed=0,missed=0; bool south=false; float time=0;} slalom{};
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
// The player's Spotify app. The Mac side tells what it plays and carries out the wishes, see NSSpotify. Friends and phones never hear of it.
struct Music {
    enum Phase : std::uint8_t { None /* Not on this system. */, Missing, Closed, Opening, Asking, Refused, Ready };
    struct Song {
        std::string title,artist;
        bool operator==(const Song&) const = default;
    };
    struct News { // As much of it as is known.
        std::optional<Phase> phase{};
        std::optional<bool> playing{};
        std::optional<Song> song{};
        std::optional<float> volume{};
        bool started=false; // The first playlist plays.
        bool sure=false; // Asked for well after the last wish. Anything else may still be from before it.
    };
    static constexpr int Bars=15;
    static constexpr float Height=42,Margin=14; // Of the bar, and below it in the pause menu.
    static constexpr V2 Slider{150,20}; // For either volume, above the bar.
    static constexpr float Gap=5;
    Phase phase=None;
    Song song{}; // Empty while there is none.
    bool playing=false;
    float volume=.5f; // Of Spotify, never of the Mac.
    float cars=1; // How loud the game itself is beside it.
    std::optional<std::array<float,Bars>> levels{}; // Heard in the song itself, where macOS allows it.
    std::vector<Action> wishes{};
    bool shown=false,met=false; // Whether the bar is open, and whether it ever was. macOS is asked for nothing before that.
    bool started=false; // Whether it has put on its own playlist, which it does once.
    std::optional<Action> held{}; // Under the finger.
    std::array<int,2> turning{}; // Which way a volume key is held, for the music and the cars.
    bool hovered=false; // The mouse is on the bar.
    static constexpr bool owns(Action command) {return command>=Action::MusicBar && command<=Action::CarsVolume;}
    static constexpr bool slides(Action command) {return command==Action::MusicVolume || command==Action::CarsVolume;}
    static constexpr bool fits(Screen screen) {return screen==Screen::Drive || screen==Screen::Pause;} // Every other page has the window to itself.
    static bool welcome(const Game& game); // Also not before a start and after a finish.
    bool open(const Game& game) const {return shown && phase!=None && welcome(game);}
    void action(Action command,Screen screen);
    void turn(Action slider,float to);
    void hear(const News& news);
    void picture(bool has) {pictures={pictures[1],has}; developed=0;} // Of the song. The Mac side holds the last one and this one.
    void update(const Game& game,float dt);
    float room() const {return (Height+Margin+18)*sat(grow.x);} // What the pause menu leaves free below it.
    float lift() const {return sat(2.5f*grow.x)*(Height+10+(Slider.y+Gap)*sat(5*swell.x));} // And a message on the road.

    // What there is to see of it, all on its way to the state above.
    enum Part : std::uint8_t { Play, Prev, Next, Title, Levels, Cover, Parts };
    Phase seen=None;
    Spring grow{},swell{},player{},note{},fit{},dock{},morph{}; // Open, the volumes too, controls instead of a note, the width of either, in the pause menu, a pause sign.
    std::array<Spring,2> grip{}; // The knobs.
    std::array<Spring,Parts> parts{};
    std::array<Spring,4> pressed{{{1},{1},{1},{1}}}; // The three buttons and the one that opens the bar.
    float stage=0;
    std::array<float,2> fill{.5f,1};
    Song sung{};
    float ink=1,drift=0;
    int way=1;
    std::array<bool,2> pictures{};
    float developed=1;
    std::array<float,Bars> bars{};
private:
    float sincePlay=9,sinceVolume=9,skipping=0,lingering=0;
    std::array<float,2> turned{};
};
// A radio control transmitter, plugged in or paired as a joystick. The Mac side fills in name, axes and now before each
// frame. What each stick and switch is for is guessed from the usual layout until the driver shows it.
struct Transmitter {
    enum Use : std::uint8_t { Steering, Gas, Brake, Handbrake, Nitro, LookBack, Reset, Camera, Repair, Count };
    static constexpr std::array<std::string_view,Count> names{"Steering","Gas","Brake","Handbrake","Nitro","Rear view","Recover","Camera","Repair"};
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
    bool automatic=false; // Learned assignments always take precedence.
    int learning=-1; // The use being shown.
    // An axis from the report. One pushed past its end comes round as a huge number.
    static float scaled(long value,long low,long high,int bits);
    // The sticks as every radio sends them and the switches on channels 5 to 8. False for any other joystick.
    bool guess(std::span<const int> usages);
    void syncSwitches();
    bool flightBrake() const;
    // Hold a press across display frames, exactly until the next physics tick.
    bool takeBrakeTap() {return std::exchange(tapped,false);}
    void receive(int index,float value);
    // Upgrade a setup without Repair. Only the oldest ones also lack rear view.
    void adopt(const Layout& saved,std::span<const int> usages,bool beforeRearView=true);
    float amount(int use) const; // 0 to 1, the steering from -1.
    void learn(int use,bool everything);
    void skip();
    void cancel();
    void listen(float dt);
    void drive(Game& game,Controls& input,bool focused,float silence);
    void lost(Game& game,Controls& input);
private:
    void switches();
    bool flightSwitch(Use use) const;
    bool everything=false,active=false,told=false;
    // AETR axes are independent of a saved two-stick driving layout.
    std::array<int,4> flightAxes{-1,-1,-1,-1};
    float flightLever=-1; // Arm at idle, then use CH3 movement to detect radio takeover.
    int pocketButton=-1, alternateSD=-1, pocketSA=-1;
    bool alternateHigh=false, armBrake=true, tapped=false, cameraTap=false, repairTap=false;
    std::array<bool,Count> down{},on{}; // Where each switch is, and what a press of one that stays down turned on.
    std::array<bool,2> live{}; // The pedals, once they were seen at rest.
    bool inJump=false;
    std::uint16_t heldAcrossJump=0; // Road bindings sharing a flight axis, until that stick returns to center.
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
    static constexpr double Notice=30; // Seconds that the word of a running race stays on the road.
    static constexpr std::uint32_t Version=27; // Match messages, roads, courses and vehicle physics across the room.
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
        std::uint8_t mode=0,course=0,duration=0,model=0,paint=0,traffic=0;
        std::uint8_t head=0; // Head start of a Chase in seconds.
        std::int8_t skill=0;
        std::uint8_t runners=0; // Who flees in a Chase, a bit per seat. Everyone else hunts them.
        std::uint8_t asked=255; // Whom it is open to, a bit per seat.
        bool intro=true,barricades=true;
        bool own=true; // Friends keep their own vehicles instead of driving the organizer's.
        std::uint32_t request=0; // Matches an Ask to its reply, even across an immediate retry.
        Spawn origin{};
    };
    // The event the host started last, kept even by a Mac that has left it.
    struct Event {
        std::uint8_t id=0; // Zero before the first one.
        bool tag=false,over=true;
        std::uint8_t runners=0; // As in the plan.
        int lead=0; // The racer whose Mac drives the computers.
        double go=0;
        float limit=0;
        std::uint8_t racing=0,driving=0; // Seats still in it, and those not yet across the line.
        std::array<float,Seats+1> along{}; // Course distance of each entrant when last heard, also for those who only look on.
        std::array<float,Seats> times{}; // Of those across the line.
        double home=0; // When the last one was.
        int by=-1; // Organizer of an invited start until GO.
        std::uint8_t caught=0; // Of the runners.
        bool priorCatch=false; // The host remembers a catch even if a new hunter takes that seat.
        std::uint8_t atLarge()const {return racing&runners&~caught;}
        std::uint8_t hunters()const {return racing&~runners;}
        std::uint8_t others(bool hunting)const {return !tag ? 0 : hunting ? atLarge() : hunters();} // Whom one side has to look out for.
    } event{};
    Plan plan{}; // Of that event, for another go.
    std::array<std::optional<Plan>,Seats> wishes{}; // What each seat has asked for, held by the host until nobody is mid-race.
    std::uint32_t request=0; // Last request made here.
    bool waiting=false; // The player's own request is held.
    static constexpr std::string_view Held="Starts when everyone is done";
    int entered=-1; // The session this game has taken its seat in.
    // An event that a friend wants to start. It begins once everyone has joined, or with those who have when the time is up.
    struct Call {
        std::uint8_t id=0,joined=0; // Of the coming event, zero without one, and a bit per seat.
        int by=0; // Seat.
        double until=0;
        Plan plan{};
        std::array<std::uint8_t,Seats> model{},paint{}; // What those who come along have picked.
    } call{};
    // What somebody has begun, alone or as an event, for as long as others can still come along.
    struct Offer {
        std::optional<Plan> plan{};
        double since=-1.e9; // When they last asked the player.
    };
    std::array<Offer,Seats> offers{}; // The player's own as well.
    std::uint8_t fleeing=0; // Friends who flee in the Chase that the player sets up, a bit per seat.
    std::uint8_t wanted=255; // Whom the player asks to the next one, a bit per seat. Whoever comes later is among them.
    std::uint8_t issued=0; // The host's last event number.
    std::vector<std::uint8_t> lineup{}; // The host's last start message, for whoever joins later.
    // The last state of each friend and when each seat last drove, also while a computer has their place here.
    struct Seen {
        double time=-1,away=-1,drove=-1;
        double asked=-1.e9; // When the player last asked them along.
        int into=-1; // Whose race the host has let them into, until that Mac hands it over.
        V3 p{},velocity{};
        float yaw=0;
        std::uint8_t model=0,paint=0,cuts=0,event=0;
    };
    std::array<Seen,Seats> seen{};
    double time=0; // The shared clock at the last fixed step.
    double ahead=0; // Whole minutes that the host's city is older than this one. Everybody meets the same people on the walks.
    double wrecked=0; // When the damage of the cars this Mac drives last went out, and which.
    std::array<std::uint32_t,9> wrecks{};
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
        std::uint8_t in=0; // Event of the last street filled around this driver, zero for free drive.
    };
    std::array<Street,Seats> street{};
    struct Own { bool guest=false,timeFixed=false,weatherFixed=false; double local=0,phase=0; } own{}; // Put back when a guest leaves.
};
// Below the characters of a code and the key that takes the last one back.
constexpr int CodeColumns=9, CodeJoin=27, CodePaste=28;
constexpr int ControlsRow=8, PhoneRow=9, TrafficRow=10, RaceRow=11, ChaseRow=12, TogetherRow=13, UpdateRow=14, PauseRows=16;
constexpr int QuickTPRow=PauseRows; // A room-only row shared by the menu and atlas. Keep solo row numbers intact.
static_assert(QuickTPRow>Navigation::Custom);
constexpr int AppIconRow=QuickTPRow+1;
inline constexpr std::array AppIconNumbers{53,1,21,29,32,46,54};
inline constexpr int AppIconColumns=4;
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
    int place(const Course& course,int level)const; // The best one there, or zero before the first finish.
    Path ghost(const Course& course,Model car,Traffic::Density traffic)const; // How the best run was driven, if it is known.
    const Run* earlier(const Course& course,Model car,Traffic::Density traffic)const;
    Path earlierGhost(const Course& course,Model car,Traffic::Density traffic)const;
    float score(std::string_view name,int level)const; // Of Chase, say the quickest catch. Zero before the first.
    // Better results replace what is there and are on disk when these return.
    void finished(const Course& course,Model car,Traffic::Density traffic,const Run& run);
    void won(const Course& course,int level);
    void placed(const Course& course,int level,int place);
    void scored(std::string_view name,int level,float value,bool least);
    static constexpr int Logged=1000,Driven=20; // Races that Races.txt keeps, and those with a path of their own.
    std::string version; // Of the game, for the log.
    void log(std::string& entry,std::string line)const; // One race. The entry is its line so far, which this one replaces.
    void drove(const std::string& date,const Run& run)const; // How that race was driven, in the folder Races.
    void open(const std::string& folder); // Without one nothing is kept.
private:
    std::string folder;
    std::string file()const {return folder+"/Records.txt";}
    std::map<std::string,Run,std::less<>> runs; // By the names of the course, the car and the traffic.
    std::map<std::string,float,std::less<>> marks; // Levels won, best places and scores.
    std::set<std::string,std::less<>> later; // Rows that only another version uses stay in the file.
    bool read(std::string_view line);
    void load();
    void save();
};
struct Ground; // What the computer driver in a Chase knows of the land around, see NSChase.
struct Gun {
    static constexpr float Interval=.10f, Flash=.092f, Range=1200.f;
    static constexpr float Hit=.17f, Disable=.55f;
    float flash=0,hit=0,cooldown=0;
    std::uint32_t serial=0,hitSerial=0;
    V3 muzzle{},end{};
    bool left=false,struck=false,disabled=false,impact=false;
    // A burst can miss after a hit. Keep the last contact until its sparks fade.
    V3 contact{},carry{},impactPath{};
    double stamp=-1;
    float recoil() const {return smooth(.067f,.008f,Flash-flash);}
    float hitAge() const {return (disabled ? Disable : Hit)-hit;}
    void confirm(V3 velocity,bool stopped) {
        ++hitSerial;
        struck=true;
        contact=end;
        impactPath=end-muzzle;
        carry=velocity;
        disabled=stopped;
        hit=stopped ? Disable : Hit;
    }
    void tick(float dt) {
        cooldown=std::max(0.f,cooldown-dt);
        flash=std::max(0.f,flash-dt);
        hit=std::max(0.f,hit-dt);
    }
};
// Each entry is the gate centre, horizontal and vertical radii, and the local pace in m/s.
Course craftCourse(std::string_view name,std::string_view story,int rating,int laps,float pursuit,
                   std::initializer_list<std::tuple<V3,float,float,float>> gates);
void boatCourses(std::vector<Course>& out);
void planeCourses(std::vector<Course>& out);
void droneCourses(std::vector<Course>& out);
void helicopterCourses(std::vector<Course>& out);
V3 craftGateNormal(const Course& course,int index);
void fallCraft(Airfield::Pilot& pilot,float dt);
float cruisePitch(skyport::Craft craft,float speed,float altitude);
float planePull(const skyport::Airframe& type,float speed,float altitude,float boost,float load); // Gain in speed in level flight at full gas, m/s^2, with the afterburner this far open and the wing carrying this many g.

struct Race {
    static constexpr int Field=9;
    enum class Mode { Circuit, Chase, Escape };
    Mode mode=Mode::Circuit;
    const Course* craft=nullptr; // Selected from the current craft's courses, which live for the whole game.
    bool tag()const{return mode!=Mode::Circuit;}
    // These three start grids end in an open gap. Everyday drivetrains
    // cannot use the induction strip needed to reach the receiving road.
    static bool canRace(const Course& track,Model model) {return !track.jump || !everyday(model);}
    bool needsLaunchCar(const City& city)const {
        return !craft && !tag() && course>=0 && course<int(city.courses.size()) && !canRace(city.courses[course],choice);
    }
    // Slots other drivers can take, all seven other seats while in a room. Skip any that is not here.
    // None in a race of the player's own, which is the same as without a room.
    int company=0;
    std::uint8_t friends=0; // Who else is in the room, a bit per seat.
    std::size_t opponents()const{return active && craft ? pack : active && !tag() ? rivals.size() : company ? company : active ? pack : 0;}
    // A room's shared event. Zero when this Mac runs it alone.
    std::uint8_t event=0;
    double go=0; // Shared time of GO.
    Handling rules{}; // The host's, used by everyone during the event.
    int foe=0; // Rival the Chase instruments point at.
    Navigation chaseNav{}; // The route to the runner lasts only for this event.
    bool chaseTarget()const;
    std::array<std::uint8_t,Field> grid{0,1,2,3,4,5,6,7,8}; // Starting place of each rival, then the player's.
    static constexpr std::array<int,4> minutes{1,3,5,10};
    int duration=0;
    static constexpr int Endless=int(minutes.size()); // No time limit, alone against the computer.
    bool endless()const{return tag() && !craft && !event && duration==Endless;}
    int pack=1,caught=0; // Opponents on the road in a Chase, and runners the player has caught in an endless one.
    static constexpr float Reward=30,Relief=45; // Seconds that a catch adds there, and until the next hunter joins.
    Traffic::Density traffic=Traffic::Density::Off, chaseTraffic=Traffic::Density::Off;
    bool closed=false; // The course is a race track of its own, which street traffic cannot enter.
    float wet=0; // Of the road at the start. The opponents keep the line for it when the weather changes.
    Traffic::Density& density() {return tag() ? chaseTraffic : traffic;}
    Traffic::Density density() const {return tag() ? chaseTraffic : closed ? Traffic::Density::Off : traffic;}
    float limit()const{return craft ? craft->pursuit : !endless() ? 60.f*minutes[std::min(duration,Endless-1)] : mode==Mode::Chase ? 120+Reward*float(caught) : 1.e6f;}
    Spawn origin{}; // Where it was called, and where leaving it returns to.
    Spawn line{};   // Start line, on the road's centre.
    bool tagged=false,timedOut=false;
    std::string escaped; // Runner's name or number of runners at the end of a shared Chase. The room can change after that.
    bool ending()const{return tagged||timedOut;}
    bool solo()const{return skill<=Off && !tag() && !event;} // Only the clock to beat.
    bool won()const{return endless() ? record : tag() ? (mode==Mode::Chase ? tagged : timedOut) : solo() ? record : place==1;}
    std::shared_ptr<Ground> ground{};
    static constexpr std::array<std::string_view,8> levels{"Rookie","Amateur","Club","Sport","Expert","Elite","Master","Legend"};
    static constexpr int Off=-1; // Leaves only people on the grid.
    int lowest()const{return tag() ? 0 : Off;}
    static constexpr float Perfect=1.5f; // The pace of a driver who uses all that the car has.
    // How much of the car the opponent from this place on the grid uses. The same in every street and in every car, so a tight course leaves the slower ones further behind.
    // The quickest one starts in front, so they are met one after the other.
    static float pace(int skill,int place,bool closed);
    static float par(int skill,int place); // How much slower than the player's own car the one for this place may look, as a share of its best time.
    struct Progress {
        float distance=0; // Cumulative metres. Negative behind the stripe on the grid.
        int next=0;
        float finish=0;
        float passed=-60; // Race clock when the player crossed the last gate.
        bool launched=false; // Crossed this sprint's lip under power or coasting.
        std::vector<float> splits; // Elapsed time of each completed lap, in seconds.
        void count(const Course& track,float clock); // Counts every gate and lap behind the distance as driven.
    };
    static constexpr float OffCourse=-200; // The distance of a driver who isn't in the event.
    struct Rival {
        Vehicle car{},previous{};
        Gun gun{};
        int finish=0; // Paint option.
        Progress progress{};
        float offset=0,speed=0,pace=1,late=1,reaction=0,blocked=0; // The pace goes from that of the start to the late one of the finish.
        float remainder=0; // Sub-centimetre travel lost to float rounding in a long race.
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
        float loose=0; // Seconds since a hit threw the car off its line, 0 while its driver has it in hand. Until then it slides as any car does.
        // A computer driver who goes for another car: how, for how long already, whom (a slot, Player, or nobody), and how long to leave everybody alone after it.
        enum class Attack : std::uint8_t { None, Close, Dive }; // Shut the door on a pass, or dive to the inside of a slow corner.
        static constexpr int Nobody=-2,Player=-1;
        Attack attack=Attack::None;
        int target=Nobody;
        float attacking=0,rest=0;
        float level=0,pushing=0; // Of a dive: seconds with its nose beside them before they turned in, and since the first touch.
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
            V3 pull{}; // That of a plane or boat, in world axes.
            Frame axes{};
            bool loose=false,menu=false;
            bool away=false; // In a plane or a boat, while the car seen here waits on its pad.
            V2 heard{}; // Velocity as sent. For a computer driver of ours p, heard and heardAt hold what went out last.
            double heardAt=0;
            std::uint8_t cuts=0;
            float steer=0,rpm=0,riderLean=0;
            bool handbrake=false,burning=false;
            std::array<float,4> travel{};
            // What is left of the last correction, faded out instead of jumping.
            V3 drift{},driftRate{},twist{},twistRate{};
            V2 aside{},asideRate{}; // And drawn this far beside that, out of another friend.
            // Contacts solved here that the other Mac's states may not show yet.
            struct Push { double time=-1,until=-1; V2 velocity{}; float spin=0; };
            std::array<Push,16> pushes{};
            int pushed=0;
            // One run-in of the two cars, touch after touch: what the player's gave this one,
            // and what the player has taken of what this one gave, by the word of the other Mac.
            struct Bout { double time=-1,last=-1; Knock sum{}; } given{},taken{};
        } feed{};
        // What a friend is out in while their car waits on its pad.
        Airfield::Pilot pilot{};
        Skipper skipper{};
        Feed craft{};
        night::Mode out()const {return !here ? night::Mode::Road : pilot.active ? night::Mode::Plane : skipper.active ? night::Mode::Boat : night::Mode::Road;}
    };
    std::array<Rival,Field-1> rivals{};
    Progress player{};
    Records::Run run{}; // The player's, so far.
    float best=0; // What the player has to beat here, or zero without an earlier result.
    bool record=false; // This result did.
    int repairs=0; // Of a boat. Nothing on wheels can be mended in an event.
    Weather weather{}; // At GO.
    int home=-1; // Rivals across the line when the log was last written.
    std::string facts{},entry{}; // What the log says of the player, and the whole line.
    struct {
        bool on=true,earlier=false; // The previous handling is an optional reference only.
        Records::Path path; // Of the best run, empty without one or with anybody else on the course.
        Vehicle car{},previous{};
    } ghost{};
    std::uint8_t cuts=0; // Those of the player when the last pose was noted.
    Traffic::Density quietest=Traffic::Density::Busy; // Traffic turned down on the way counts for the whole run.
    int course=-1,skill=2,place=Field;
    bool own=true; // Friends keep their own vehicles instead of driving the organizer's.
    bool barricades=true; // They close every way off a street course.
    const Course* fenced(const City& city)const {return active && !craft && barricades && !tag() && !closed ? &city.courses[course] : nullptr;}
    Model choice=Model::Kestrel;
    int paint=-1; // Of the choice, for this event alone. Below zero it is the one from the garage.
    bool active=false,offCourse=false;
    Model pacer=Model::Kestrel; // The quickest car on the original grid, or the solo car if friends joined later.
    // One limit for the computer field, from qualifying pace through the last nitro burn.
    const Spec& performance()const{return spec(event ? pacer : choice);}
    static constexpr float Split=2.8f; // How long a split or a lap time stays in view.
    float elapsed=0,lapStart=0,splitTime=0,missedTime=0;
    float time()const{return finished() ? player.finish : elapsed;}
    struct { bool down=false; float rest=0,at=-1.e3f; } start{}; // The gas before GO: how long it was up, and when it went down.
    double elapsedRest=0; // What a float could not hold of it.
    bool finished()const{return player.finish>0;}
    bool caughtOut()const{return finished() && tagged && !event;} // Both vehicles stay as they are behind the results.
    Race fresh()const; // Same settings, no event.
    Race anew()const; // And the same course, car and place.
    // Both cars start on the same line. The runner leaves first, and the
    // clock only starts once the hunter may go.
    static constexpr float Intro=3.8f,Swing=2.f,Leave=.55f,Results=2.8f;
    static constexpr std::array<std::uint8_t,5> Heads{1,3,5,10,15};
    static constexpr std::uint8_t FriendHead=5; // The usual one with friends.
    float head=0; // Seconds the runner leaves earlier, as chosen. Zero for the usual.
    float usualHead()const; // The runner gets the same lead in either role.
    float headStart()const{return !tag() || craft ? 0.f : waited+(head>0 ? head : usualHead());}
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
    enum class Setup : std::uint8_t { Role, Course, Vehicle, Skill, Ghost, Limit, Head, Barricades, Traffic, Friends, Hunters, Runners, Invite };
    std::vector<Setup> setupRows()const{return setupRows(closed);}
    std::vector<Setup> setupRows(bool track)const{
        if (joins>=0) return {Setup::Vehicle};
        if (craft) return {Setup::Course,Setup::Skill};
        std::vector rows{Setup::Vehicle,Setup::Skill};
        if (!tag()) rows.insert(rows.begin(),Setup::Course);
        else if (!friends) rows.insert(rows.begin(),Setup::Role); // With friends the teams say it.
        if (!tag()) rows.push_back(Setup::Ghost);
        if (tag()) rows.insert(rows.end(),{Setup::Limit,Setup::Head});
        if (!tag() && !track) rows.push_back(Setup::Barricades);
        if ((tag() || !track) && (!company || Room::StreetCars)) rows.push_back(Setup::Traffic);
        if (friends) rows.push_back(Setup::Friends);
        if (friends && tag()) rows.insert(rows.end(),{Setup::Hunters,Setup::Runners});
        if (friends) rows.push_back(Setup::Invite);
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
        if (!tag() || craft) rows.push_back(Action::NextRace);
        rows.push_back(Action::ExitRace);
        return rows;
    }
    // The buttons of the pause screen. Settings is beside Resume, all others are below each other.
    std::vector<Action> pauseRows()const{
        std::vector rows{Action::Back,Action::Settings,Action::RestartRace};
        if (friends) rows.push_back(Action::PlayTogether);
        rows.push_back(Action::ExitRace);
        return rows;
    }
    int lastRow()const{return active ? int((finished() ? resultRows() : pauseRows()).size())-1 : joins>=0 ? startRow() : settingsRow();}
    int joins=-1; // On the page for the event of a friend: their seat.
    bool given()const{return joins>=0 && !own;} // In the organizer's vehicle only the color is left to pick.
};
// What just happened on the road, for the instruments, the sound and the lens. Only the last one of each kind.
struct Moment {
    enum Kind : std::uint8_t { NearMiss, Slipstream, Drift, Air, Start, Pass, Passed, Split, FinalLap, Best, Count };
    double time=-1.e9; // Game::seconds when it happened.
    float value=0; // Nitro earned or seconds behind the best time.
    float side=0; // From -1 on the left to 1 on the right.
    int count=0; // How often in this event.
};
struct Game {
    Records records{};
    std::array<Moment,Moment::Count> moments{};
    void moment(Moment::Kind kind,float value=0,float side=0) {auto& m=moments[kind]; m={seconds,value,side,m.count+1};}
    Race race{};
    // A local event borrows the current craft. Leaving returns to the same flight or voyage.
    Airfield::Pilot returnPilot{};
    Skipper returnSkipper{};
    std::span<const Course> craftCourses()const;
    std::span<const Course> mapCourses()const;
    std::string craftRecord()const;
    void startCraftRace(bool intro);
    void leaveCraftRace();
    void recoverCraft();
    void positionCraft(int course,int index,bool fresh);
    void locateCraft();
    void cutToCraft();
    bool craftCountdown(float dt);
    void craftProgress(float dt);
    V2 craftGateSize(int index)const;
    V3 craftTarget()const;
    void drawCraftGates(Tile& tile,const Frame& eye,int detail,float daylight)const;
    void lineUpCraftRivals();
    void moveCraftRivals(float dt);
    int nearbyRace()const; // Entry pad under a stopped player, or -1.
    int mapRace()const; // Pad selected in the atlas, or -1.
    int nearbyGarage()const; // The same for the garages.
    int mapGarage()const;
    void park(); // On the pad of the garage around the player.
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
    bool friendRow(int seat)const {return race.active ? (invitable()>>seat)&1 : friendCar(seat)!=nullptr;} // Can be picked on the Play together page.
    bool friendRacing(int seat)const {return (!room.event.over && ((room.event.racing>>seat)&1)) || apart(seat);}
    bool showQuickTP()const {return room.together() && !race.active && eventSelection<0;}
    V3 friendGoal(int seat)const; // Where the way to a friend ends: at their car, and from the air or the water at their plane or boat.
    std::string_view travelBlock(int seat)const; // Empty if we can teleport to this friend now.
    std::uint8_t teleportTargets()const;
    std::pair<Screen,int> beforeQuickTP{Screen::Drive,0};
    bool apart(int seat)const {return room.offers[seat].plan && !((room.event.racing>>seat)&1);} // In a race of their own.
    bool shared()const {return race.event && race.event==room.event.id && room.together() && (room.event.racing&~(1u<<room.self));} // With a friend in it.
    // What friends are about to start or already in, as long as the player can still join and was asked.
    struct Invitation {
        int seat=0;
        const Room::Plan* plan=nullptr;
        float wait=0; // Seconds until it starts, or until the word of a running one goes from the road.
        bool joined=false,running=false;
    };
    std::optional<Invitation> invitation(int from=-1)const; // The newest one, or the one of this friend.
    std::optional<Race> called{}; // What the player set up and waits with for friends.
    std::optional<Race> theirs{}; // The event of a friend, while the player picks what to drive in it.
    bool choosing()const{return screen==Screen::Garage && eventSelection>=0;} // The garage was opened from a setup page and leads back to it.
    bool joining()const{return theirs && (screen==Screen::Race || choosing());}
    const Race& page()const{return joining() ? *theirs : race;} // What the setup page is about.
    int invitee=Room::Seats; // The friend in focus among those to invite, or everyone.
    std::vector<int> invitees()const; // Every friend, and everyone at once while somebody is left out.
    int chosen()const {const auto seats=invitees(); return std::ranges::count(seats,invitee) ? invitee : seats.front();} // Among them.
    void want(int seat); // Turns a friend in the setup on or off, or everyone on.
    bool flees(int seat)const {return seat==room.self ? race.mode==Race::Mode::Escape : ((room.fleeing>>seat)&1)!=0;} // In the setup.
    std::vector<int> team(bool fleeing)const; // The player and everyone invited on that side.
    int mover=0; // The seat in focus among those on a side.
    int moving(bool fleeing)const {const auto seats=team(fleeing); return seats.empty() ? -1 : std::ranges::count(seats,mover) ? mover : seats.front();}
    void changeSide(int seat); // There is always somebody left on each.
    void evenSides(); // Somebody on each, after the guests have changed.
    bool lostInvite=false; // Everyone selected left while setup was open.
    bool awaiting()const {return called || (joining() && theirs->event && theirs->event==room.call.id && ((room.call.joined>>room.self)&1));}
    void goOn(); // Cancel a request or withdraw an answer.
    bool wanting()const {return (race.friends&room.wanted)!=0;} // Whether there is anybody to wait for.
    std::uint8_t invitable()const; // Who could be asked into what the player is in, a bit per seat.
    bool invited(int seat)const {return room.time<room.seen[seat].asked+Room::Notice;} // A moment ago.
    void invite(std::uint8_t seats);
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
    void startRace(bool intro=false); // Alone. Friends can come along.
    void restartRace(); // With everyone who is in it.
    const Handling& tuning()const{return race.active && race.event ? race.rules : handling;} // Of the player's car.
    Handling grounded()const{Handling now=tuning(); now.tread=player.damage.tread(); return now;} // The same on its tires as they are.
    void lineUp(Race next,const Spawn& box={},bool late=false);
    std::vector<Model> opponents(int course,Model mine,int skill)const; // For each place on the grid.
    void advanceChase(Race::Rival& rival,float dt);
    void chaseStep(float dt);
    void chaseRecover();
    void endlessStep(); // NSEndless.cpp
    std::array<Spawn,2> chaseGrid(const Spawn& origin,Model first,Model second)const;
    std::vector<Spawn> chasePack(const std::array<Spawn,2>& front,V3 line,std::span<const Model> models)const;
    Controls rollOut(const Vehicle& car)const;
    void exitRace();
    bool raceAction(Action command);
    void raceStep(float dt);
    void raceRecover();
    float backAt(const Race::Progress& driver,float at)const; // Where on the lap a driver goes back on the road who was at this place of it. Never a gain.
    bool crowded(const Vehicle& car)const; // Inside of any other one.
    void raceRoll(float distance,float speed); // Into a race that is running, on the move.
    void raceMoments(float dt); // Finds out about places won and lost and the final lap.
    // NSRecords.cpp. Nothing is kept or compared in an event with friends, where the cars are evened out.
    void raceMark(); // What the player has to beat.
    float chaseBest(bool earlier=false)const; // Earlier results covered both cars and bikes.
    void raceGate(float clock); // One gate further.
    void raceTrace(); // One step further, for the player's path and the ghost.
    void raceRecord(); // The result.
    void raceLog(bool leaving=false); // The best place, and the whole result again whenever another rival is home.
    Vehicle visibleGhost()const;
    float ghostStrength(const Vehicle& car)const; // Zero where it would block the view, and at the end of its run.
    void raceContacts(V3 from,float dt);
    People people{}; // On foot around the player. The picture says who stands or walks there, the steps what vehicles do to them.
    void meetPeople(float dt); // NSPeople.cpp. Before the riders, since a hit takes speed from a motorcycle too.
    void solidsNear(V3 at,float reach,std::vector<std::pair<Footprint,V3>>& out)const; // Walls, fixtures and fences.
    void rideOn(float dt); // NSRider.cpp. Everyone's riders, after the contacts of a step.
    void watchStart(float gas,float dt);
    Vehicle visibleRival(int index)const;
    std::pair<V3,V3> sightOf(int index)const; // Where a rival or friend is, in their car, plane or boat, and the top of it.
    Traffic visibleTraffic()const;
    Phone phone{};
    Transmitter transmitter{};
    Music music{};
    std::shared_ptr<const City> city;
    Vehicle player{},previous{};
    // The player's own wreck, noted step by step and shown slower than it happens. The race itself never waits for it.
    struct Reel {
        struct Step {
            Vehicle player{};
            std::array<Vehicle,Race::Field-1> rivals{};
            std::vector<TrafficCar> cars{}; // Those close by.
        };
        static constexpr float Near=120.f; // Metres.
        std::vector<Step> steps{};
        std::vector<Footprint> posts{}; // Of the gates, which are only drawn.
        V3 middle{};
        const Step* at(float since,float& part)const; // The step after that moment, and how far it is on the way there from the one before.
    } reel{};
    void film(); // One more step of it.
    void watchWreck(); // The lens goes with it.
    const Reel::Step* scene(float& part)const; // What the screen shows of it now. Null while there is no wreck.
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
        // Keep the last few hot contacts in world space as the vehicle pulls away.
        static constexpr float SmokeLife=1.7f;
        std::array<Sample,12> smoke{};
        float heat=0;
        V3 advance{}; // Current contact motion for the interpolated render pose.
        Span span{};
        std::vector<std::array<V3,3>> pavement;
        float height(const City& streets,V3 point,const Hit& hit,V2& grade);
    };
    std::array<TireTrail,4> tireTrails{};
    void recordTireMarks();
    void breakTireMarks();
    void drawTireMarks(Mesh& out,int detail) const;
    void drawTireSmoke(Mesh& out,const Frame& eye,int detail,float daylight) const;
    void drawPlaneWake(Tile& out,const Airfield::Pilot& flown,const Frame& eye,int detail,float daylight) const; // Vapor, trails, spray, turning propellers and crashes. NSContrail.cpp
    Spawn lastRoad{};
    float bearing=0; // The way the player was last driving, which a spin or a crash doesn't change.
    Traffic traffic{};
    // The host keeps separate traffic for free drive, the shared event and the host's solo race.
    // Each has street cars of its own, so nobody sees any come or go when a friend joins. The player's is in traffic.
    std::array<Traffic,3> otherStreets{};
    int myStreet=0;
    Airfield airfield{};
    Airfield::Pilot pilot{};
    Gun gun{};
    int convergence=300; // Metres ahead along the aircraft's nose.
    std::optional<V2> gunSight(V2 viewport) const; // Offset from the centre of the canvas, when visible.
    void fireGun();
    void drawGunfire(Tile& out,const Frame& eye,int detail,float daylight) const;
    Skipper skipper{};
    Sea sea{};
    // NSCraft.cpp: the change between the road vehicle, a plane and a boat. Each has a home among the garage pads.
    Mode mode()const {return pilot.active ? Mode::Plane : skipper.active ? Mode::Boat : Mode::Road;}
    bool jumping()const {return mode()==Mode::Road && player.freeMotion() && !player.tumbling;}
    bool departing=false; // The hints say how to leave until the plane is in the air or the boat has left its pad.
    Mode tab=Mode::Road; // Of the garage menu.
    static constexpr int MostCraft=std::max(skyport::PlaneCount,BoatCount);
    std::array<int,3> craftIndex{}; // The last choice of each mode, in the order of its menu.
    std::array<std::array<int,MostCraft>,3> liveries{};
    static constexpr int craftCount(Mode mode) {return mode==Mode::Plane ? skyport::PlayablePlaneCount : mode==Mode::Boat ? BoatCount : 0;}
    static constexpr int homePad(Mode mode) {return mode==Mode::Plane ? HangarPad : mode==Mode::Boat ? DockPad : -1;}
    static constexpr Mode craftAt(int pad) {return pad==HangarPad ? Mode::Plane : pad==DockPad ? Mode::Boat : Mode::Road;}
    static CraftPad craftPad(Mode mode) {return mode==Mode::Boat ? CraftPad{dock::berth(),dock::heading()} : skyport::PlanePad;}
    CraftPad craftPad()const {return pilot.active ? skyport::padFor(pilot.plane.craft) : craftPad(mode());}
    // What the menus say about a plane or boat.
    struct Listing {std::string_view name; int kind; bool original; float length,width;};
    static Listing listing(Mode mode,int index);
    int craft(Mode mode)const; // The one that is out, or else the last choice.
    V2 craftSize(Mode mode)const {const auto it=listing(mode,craft(mode)); return {it.length,it.width};}
    Mode offers()const; // What this place has besides cars and bikes.
    Mode craftMenu()const {return tab!=Mode::Road && tab==offers() ? tab : Mode::Road;}
    Mode shown()const {return screen==Screen::Garage ? craftMenu() : mode();}
    bool planeMenu()const {return craftMenu()==Mode::Plane;}
    bool showPlane()const {return shown()==Mode::Plane;}
    bool showBoat()const {return shown()==Mode::Boat;}
    skyport::Craft planeChoice()const {return skyport::planeAt(craftIndex[int(Mode::Plane)]);}
    Boat visibleBoat()const;
    void startCraft(); // From the menu.
    void parkCraft(); // Back on its pad.
    void leaveCraft(); // Into the road vehicle beside it.
    void launchBoat(Vessel vessel,int livery);
    void boatStep(Controls input,float dt);
    Vehicle waitingCar()const; // The road vehicle on its pad, for friends, while the player flies or sails.
    void overlook(V3 from,float dt); // Street cars under a plane or beside a boat, with nobody on the road to run into.
    void craftIdle(); // Behind a menu in a room. The city goes on, the plane or boat waits.
    void bayCourse(float dt); // The speed trap, the slalom and jumps.
    void friendWakes(); // Of friends' boats close by. Whoever steers a boat here stirs the water first.
    void craftGuide(); // Friends and the goal on the map, after each step.
    Airfield::Flight visiblePlane()const;
    void parkPlane(skyport::Craft craft,int livery); // In the hangar.
    void retryPlane(); // At the start of a free runway.
    void flightStep(Controls input,float dt);
    std::vector<V3> cars()const; // Everyone the planes have to look out for.
    void flyPlanes(float dt);
    std::array<float,Garages.size()> doors{}; // How far the door of each garage is open.
    void moveDoors(float dt);
    using Density = Traffic::Density;
    static constexpr std::array<std::string_view,4> densities{"Off","Light","Moderate","Busy"};
    float aspect=16.f/9.f;
    void setTraffic(Density preset);
    void restoreScenery(float dt);
    Sight sight()const;
    Controls filtered{};
    float pedalTime=0; // Seconds into the analog gas stroke or its launch pulse.
    Handling handling{};
    Navigation nav{};
    Destination mapPin{"Waypoint",{}};
    std::vector<Spawn> mapLevels;
    int mapLevel=0;
    V2 mapCenter{}, mapCursor{}; // World meters. The cursor moves freely between drivable lanes.
    V2 pointer{-1,-1}; // Normalized viewport coordinates.
    float mapZoom=1, directionHold=0;
    bool heldGas=false, heldBrake=false, heldHandbrake=false; // Pedals held through takeoff and a handbrake held through landing.
    bool mapMoved=false, mapList=false; // The selected pin and the control with focus can differ.
    void panMap(V2 world);
    void zoomMap(float factor,V2 anchor);
    Rig rig{},previewRig{};
    Lens lastLens{};
    std::optional<Lens> tripod{}; // Fixed development view, away from the car.
    Screen screen=Screen::Drive;
    View view=View::Chase,lastView=View::Chase; // The chosen view, and the one the lens was last placed for.
    Quality quality=Quality::High;
    int appIcon=AppIconNumbers.front(); // Gallery number. Only the chooser's focus uses an index.
    int appIconIndex()const;
    double seconds=0,accumulator=0;
    // Port Sable's civil clock can be edited without moving traffic or rewinding the simulation.
    double localSeconds=40*60;
    bool timeFixed=false,timeInPhoto=false,weatherMenu=false;
    Weather weather{};
    float solarHeight() const {return -.85f*std::cos(float((localSeconds/86400.)*Tau));}
    float daylight() const {return smooth(-.20f,.16f,solarHeight());}
    V3 sunward() const {return {std::sin(float((localSeconds/86400.)*Tau)),solarHeight()*(.5267827f/.85f),solarHeight()};}
    float resetTime=0,uiTime=0,noticeTime=0;
    int selection=0,pauseSelection=-1,emergencyResets=0;
    Screen beforePhone=Screen::Drive, beforeRace=Screen::Drive;
    int phoneSelection=0, eventSelection=-1, eventParent=-1;
    std::vector<int> pauseRows()const;
    bool settingsRow(int row)const {
        if (row==QuickTPRow) return showQuickTP();
        if (row==AppIconRow) return true;
        if (row<0 || row>=PauseRows) return false;
        if (mode()!=Mode::Road && row==6) return nearbyGarage()>=0;
        if (row==7 && mode()==Mode::Boat) return false;
        if (row==TrafficRow && race.craft) return false;
        if (row==TrafficRow && eventSelection>=0 && race.closed && !race.tag()) return false;
        if (((row==TrafficRow && eventSelection<0) || row==5) && room.guest()) return false; // The host's.
        if (row==TrafficRow && room.together() && !Room::StreetCars) return false;
        if (eventSelection<0) return row!=UpdateRow || updateAvailable;
        return row==0 || row==3 || row==4 || row==5 ||
               row==7 || row==ControlsRow || row==PhoneRow || row==TrafficRow;
    }
    Density& trafficSetting() {return eventSelection<0 ? traffic.density : race.density();}
    Density trafficSetting()const {return eventSelection<0 ? traffic.density : race.density();}
    bool hud=true,needResetRelease=false,requestPhoto=false,requestQuit=false;
    bool loading=false; // Friends drive on while the streets around the player are not there yet.
    bool updateAvailable=false,requestUpdate=false;
    // The thumb that presses the left stick tilts it as well. The wheels wait a moment and go on from where they were.
    struct Thumb {
        std::array<float,10> past{}; // The newest first, one per tick.
        float slip=0;
        int wait=0;
        bool down=false;
        float steady(float x,bool pressed);
    } thumb;
    // What a controller lets the hands feel, from what the car does.
    struct Vibration {
        static constexpr int Most=150,Step=25;
        int strength=100; // The player's setting, in percent.
        std::array<V2,2> now{}; // The left and the right handle: a heavy push and a fine buzz, each up to 1.
        std::array<float,2> thump{}; // What a curb or a landing left over.
        float push=0; // Follows the nitro late, so only its start is a kick.
        void feel(const Vehicle& v,const Vehicle& before);
        void feel(const Boat& boat);
        void feel(const Airfield::Pilot& pilot,const Gun& weapon);
    } vibration;
    bool gamepad=false,playstation=false; // The controller used last is one of those, with other names on its buttons.
    Keys keys{};
    bool binding=false; // The next key pressed belongs to the selected action.
    int place()const; // Of Keys.
    std::string_view key(Action command,int where=0)const; // On the device in use.
    std::optional<V2> controlsRow(int row)const; // Its column and line on the Controls page, none while it isn't there.
    void bindKey(std::string_view key,bool pad);
    std::string notice;
    Model ownModel=Model::Kestrel; // The player's vehicle outside of events, which only a garage changes.
    std::array<int,ModelCount> finishes{};
    int previewFinish=0;
    int everydayPick=-1,everydayFinish=0; // Restore the preview when returning from a tab without D.
    // The garage menu. Rows are models on the road, else planes or boats by their place in the menu.
    int garagePick()const {return craftMenu()!=Mode::Road ? craftIndex[int(craftMenu())] : selection;}
    Model garageModel()const {return choosing() ? page().choice : player.model;} // The one that is out, or in the setup.
    int garagePaint(int model)const {return choosing() && Model(model)==page().choice ? eventPaint(page()) : finishes[model];}
    int garageRows()const {return craftMenu()!=Mode::Road ? craftCount(craftMenu()) : ModelCount;}
    std::span<const std::string_view> garageClasses()const;
    int garageClass(int row)const;
    bool garageType(int row)const;
    bool garageIncludes(int row)const; // In the class of the current pick.
    void filterGarage(Action command,int index=-1);
    explicit Game(std::shared_ptr<const City> map,Quality preset=Quality::High);
    int minuteOfDay() const {return int(localSeconds/60);}
    void setMinuteOfDay(int minute);
    void frame(float delta,Controls raw);
    void advance(float delta,Controls raw);
    // The rest is NSRoom.cpp, called from the frame and the events.
    bool roomBegin(float delta); // False when alone.
    void roomStep();
    void slipOut(float dt);
    void roomEnd();
    void roomBreaks(std::uint8_t to,bool all); // Props broken in this step, or every one lying about.
    void roomRequest(bool again,bool intro); // Starts it with friends.
    void roomRegroup(Race& next)const; // Friends keep their places when an event starts or ends.
    void roomQuit();
    void roomFinish(int slot,float time); // Slot -1 is the player.
    void roomTag();
    void clearStreet(bool late=false); // For a camera cut to another place. Late, those who race already keep theirs. NSRoomTraffic.cpp.
    int streetOf(int seat)const;
    bool fillStreet(int which); // Tells the traffic who is there, on the host. False while it stays empty.
    void swapStreet(int which); // Puts it in the place of the player's, or back.
    void action(Action command);
    void recover();
    Spawn waypoint(V2 target, int preferRoad=-1) const;
    Spawn backOnRoad() const; // The closest free lane of the last road that leads the way the player was going.
    bool inMap() const {return screen==Screen::Atlas || screen==Screen::Routes;}
    bool movingPin() const { return inMap() && selection == Navigation::Custom; }
    bool onList() const {return !inMap() || mapList;}
    const Destination* mapGoal() const;
    bool mapRouteSelected() const {
        if (selection != nav.destination || !nav.goal()) return false;
        if (selection != Navigation::Custom) return true;
        if (mapPin.seat >= 0 || nav.pin.seat >= 0) return mapPin.seat == nav.pin.seat;
        return len2(mapPin.p - nav.pin.p) < 1.f;
    }
    void select(int index);
    void pinAt(V2 world, int preferRoad=-1, bool nudge=false);
    void pinEvent(Action kind, int index); // By its icon.
    const Jump* mapJump() const;
    int mapPark() const;
    void selectLevel(int level);
    void setVehicle(Model model,Spawn spawn);
    void swapVehicle(Model model); // Takes the place of the old one wherever it fits.
    void notify(std::string text);
    int eventPaint(const Race& r)const{return r.paint>=0 ? r.paint : finishes[int(r.choice)];}
    int paint()const{return race.active && player.model==race.choice ? eventPaint(race) : finishes[int(player.model)];} // Of the vehicle on the road.
    int finish()const{return screen==Screen::Garage && craftMenu()==Mode::Road ? previewFinish : setup() ? eventPaint(page()) : paint();}
    Vehicle visible() const;
    Lens camera() const;
    void turnPreview(const Controls& input,float dt); // Around the vehicle beside a menu.
    bool paused()const{return screen!=Screen::Drive;}
    // The world runs on behind the results. Every other menu holds it still.
    bool results()const{return screen==Screen::Race && race.finished();}
    // A finish to savor: first against others, or better than an earlier run. Alone on the road the first place is no win.
    bool triumph()const{return race.finished() && ((race.won() && race.field()>1) || moments[Moment::Best].value!=0);}
    bool frozen()const{return paused() && !results() && !room.together();}
    bool setup()const{return joining() || (!race.craft && !race.active && (screen==Screen::Race || eventSelection>=0));}
    float panelEdge(float width)const; // Canvas width taken by the menu beside the vehicle.
    bool gridView()const{return race.intro() && race.elapsed<race.ready()-Race::Swing;} // Opening shot of the start line.
    // The driver's view is only shown between the start and the finish.
    View shownView()const{return player.tumbling || player.wreck.out() || race.intro() || race.over>Race::Leave ? View::Chase : view;}
    bool photoView()const{return screen==Screen::Photo || (screen==Screen::Time && timeInPhoto);}
    bool cockpitView()const{return mode()==Mode::Road && lastView==View::Cockpit && !player.overboard && !filtered.lookBack && screen!=Screen::Garage && !photoView() && !setup();}
    bool previewing()const{return screen==Screen::Photo || screen==Screen::Garage || setup();}
};

// Commands use pixels from the top-left; all colors are sRGB 0xRRGGBB.
enum class Glyph : std::uint8_t { Text, Line, Rect, Triangle, Glass, Cover, AppIcon };
enum class Typeface : std::uint8_t { Label, Emphasis, Display };
enum class Align : std::uint8_t { Left, Center, Right };
struct Draw {
    Glyph kind=Glyph::Text;
    V2 a{},b{},c{};
    RGB color=0xffffff; // For Cover and AppIcon, the song or gallery number. a is the top left, b the size.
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
        // What a phone shows of it. Without a label it stays on the Mac.
        std::string label{},value{};
        bool main=false,off=false; // What most people came for, and what can't be done now.
        bool contains(V2 pixel) const {
            const V2 offset=pixel-p;
            return offset.x>=0 && offset.y>=0 && offset.x<size.x && offset.y<size.y;
        }
    };
    std::vector<Button> buttons{};
    Screen screen=Screen::Drive;
    std::string title{},note{}; // Of a menu, for a phone as well.
    bool overMusic=false; // The pointer is on the music bar or its volume.
    V2 pointer{-1,-1},mapOrigin{},mapSize{},mapCenter{};
    float mapScale=0,mapZoom=1;
    V2 worldAt(V2 pixel) const {return mapCenter+(pixel-mapOrigin-mapSize*.5f)/mapScale;}
    V2 pixelAt(V2 world) const {return mapOrigin+mapSize*.5f+(world-mapCenter)*mapScale;}
    bool overMap(V2 pixel) const;
    const Button* buttonAt(V2 pixel) const;
    void button(V2 p,V2 size,Action command,int index=-1,bool selected=false);
    Button& describe(std::string_view label,std::string_view value={},bool main=false); // The last button.
    Button& offer(Action command,int index,std::string_view label,std::string_view value={},bool main=false); // Only to a phone.
    void text(V2 p,std::string_view s,float height,RGB color=0xffffff,Align anchor=Align::Left,
              float alpha=1,Typeface face=Typeface::Label);
    void line(V2 a,V2 b,float thickness,RGB color,float alpha=1);
    void sweep(std::span<const V2> path,float power,RGB color,int divisions);
    void rect(V2 topLeft,V2 extent,RGB color,float alpha=1,float radius=0);
    void glass(V2 topLeft,V2 extent,float radius,float alpha=.57f);
    void playerMark(V2 at,V2 forward,float scale=1);
    void friendMark(V2 at,int seat,bool dimmed=false);
    void tri(V2 a,V2 b,V2 c,RGB color,float alpha=1);
};
void press(Game& game,const Canvas& seen,const Canvas::Button& button,float place=0); // With the mouse or on a phone, and how far along a slider.
void movePin(Game& game,const Canvas& seen,V2 travel); // Over the map, in shares of its shorter side.
void drag(Game& game,const Canvas& seen,V2 travel,float zoom); // With the fingers on a phone: the same shares, and doublings.
void raceMenu(Canvas& canvas,const Game& game);
void abilities(Canvas& canvas,const Game& game,Model model); // In a strip below the vehicle beside a menu.
void abilities(Canvas& canvas,const Game& game,Mode craft,int index); // The same for a plane or boat.
void roomMenu(Canvas& canvas,const Game& game);
void menuNotice(Canvas& canvas,const Game& game,V2 origin,V2 size); // Below a panel.
// Pixels of a window per canvas unit, 720 on the shorter side, with room left at the bottom.
void musicBar(Canvas& canvas,const Game& game,V2 middle,float width); // At most as wide as this.
void musicButton(Canvas& canvas,const Game& game,V2 topLeft,V2 size);
float musicNote(const Game& game,Music::Phase phase); // How wide the bar is with only words in it.
void ribbon(Canvas& canvas,std::span<const V2> points,float width,RGB color); // A line with rounded joints.
float keyWidth(std::string_view key,float height);
void keyMark(Canvas& canvas,V2 middle,std::string_view key,float height,RGB color,float alpha=1); // On a badge: its name, or the shape on a PlayStation controller.
float invitationWidth(const Game& game); // Zero when there is nothing to show.
void invitation(Canvas& canvas,const Game& game,V2 topLeft,float height,float alpha=.68f,float maxWidth=RaceWidth);
void friendTags(Canvas& canvas,const Game& game); // Clear of every pane already on the canvas.
std::string raceTime(float seconds);
std::string distanceLabel(float meters);
Model quickest(const Course& course,std::span<const Model> field,const Handling& rules,float wet);
std::string raceSplit(float seconds); // With its sign.
float raceMapSide(const Canvas& canvas);
V2 raceMap(Canvas& canvas,const Game& game,V2 bottomLeft);
void guidance(Canvas& canvas,const Navigation& nav,V2 at,std::string_view caption={},RGB color=0xccd4de);
void raceHud(Canvas& canvas,const Game& game);
void craftRaceHud(Canvas& canvas,const Game& game);
void raceGeometry(Mesh& out,const Game& game,V3 eye);
std::vector<Footprint> gatePosts(const City& city,const Course& course,V3 near,float range); // And the signs beside them.
void garageDoors(Mesh& out,const Game& game,V3 eye);
std::string flightRadioBrake(const Game& game);
std::string garageTap(const Game& game);
void flightHud(Canvas& c,const Game& game);
void boatHud(Canvas& c,const Game& game);
Spawn placeBehind(Game& game,const Vehicle& car); // Right behind a friend, facing the way they do.
void advanceRivals(Game& game,float dt);
void settle(V3& gap,V3& rate,float hardest); // One step of closing a gap no harder than this, in m/s².
int trafficTarget(const City& city,const Vehicle& player,Traffic::Density density,bool racing);
void rank(Race& race); // Finds out the place of the player.
bool chaseLane(Game& game,Race::Rival& r,V3 middle,int reach,const std::function<float(const Spawn&)>& cost,const std::function<bool(const Spawn&)>& fits={});
V2 rivalRoom(const Course& course,bool bike,float distance);
float straightOn(const City& city,int road,float s,bool along,float most,Spawn* end=nullptr,const Course* fenced=nullptr); // Metres before everybody has to turn off, or a barricade of that course stands, up to this many. Also the lane there.
const City& trialPad(); // The garage and the computer drivers measure on the same level pavement.
int gridFinish(Model model,int course,int place,std::array<bool,FinishCount>& used);
// What a car really does, so that the computer drivers use all of it and no more. cornerLimit() and the like are estimates,
// so it goes round an empty pad once, with the same physics as in the player's hands.
struct CarLimits {
    static constexpr float Every=10.f,Interval=8.f,CarInterval=2.f; // Metres per second between the entries.
    std::array<float,85> corner{}; // Resolves the drop in car grip above 20 m/s and the fastest car on nitro.
    std::array<float,13> brakes{},gas{};
    bool bike=false;
    float lift=0,air=0; // Downforce and drag per squared speed.
    float top=1,spin=1; // Full speed on a level road, and how much faster than the road the driven wheels turn there.
    CarLimits(const Spec& s,const Handling& rules,float wet,bool rough);
    float turning(float speed)const;  // Sideways on level ground, m/s².
    float stopping(float speed)const; // m/s².
    float pulling(const Spec& s,const Handling& rules,float speed,float wet)const; // At full gas on a level straight, m/s².
};
const CarLimits& limitsOf(const Spec& s,const Handling& rules,float wet,bool rough=false); // Rough: on trust, without the pad. Valid until the next call.
// Seconds from this place on the grid to the finish, for a driver of this pace alone on the road.
float raceSeconds(const Course& course,const Spec& s,const Handling& handling,float wet,float pace=Race::Perfect,float grid=0);
float roughSeconds(const Course& course,const Spec& s,const Handling& handling,float wet); // To compare many cars.
bool adrift(const City& city,const Vehicle& v); // Whether a car has left the quay, or gone so far into a lake that it floats.
void enterWater(Vehicle& v);
// In an event a car is back on the road after one second in the water.
inline constexpr float Sinking=2.6f;
void advanceOverboard(Vehicle& v,float dt,float sinking=1);
Vehicle interpolateCar(const Vehicle& previous,const Vehicle& now,float f);
float slipstream(const Game& game,const Vehicle& car); // Acceleration gained in the wake of the cars ahead, m/s².
void earnNitro(Game& game,Vehicle& car,const Vehicle& before,float dt); // Once a step for every driver, after the contacts.
float startNitro(float late); // What pressing the gas this many seconds after GO is worth.
Canvas drawInterface(const Game& game,float width,float height);
struct StorySite { Zone zone; V3 p; std::string_view name,story; };
std::span<const StorySite> stories();
void storyGeometry(Tile& out,const City& city,const Cell& cell,int detail);
} // namespace night

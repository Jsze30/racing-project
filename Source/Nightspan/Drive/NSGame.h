#pragma once
#include "NSAircraft.h"
#include <optional>
#include <memory>

namespace night {
enum class View : std::uint8_t { Chase, Cockpit, Nose };
enum class Screen : std::uint8_t { Drive, Garage, Routes, Pause, Photo, Atlas, Time, Handling, Phone, Race };
enum class Quality : std::uint8_t { Core, High };
enum class Action : std::uint8_t {
    Garage, Routes, Pause, Photo, Reverse, Camera, Hud, QualitySwitch,
    Prev, Next, Confirm, Back, Pick1, Pick2, Pick3, Pick4, Pick5, Pick6, Pick7, Pick8, Pick9, Atlas,
    Left, Right, Time, Weather, Select, Teleport, Pin, Level, ZoomIn, ZoomOut, Fit, Repair, Paint, Adjust,
    SetRoute, ClearRoute, Areas, EnterRace, StartRace, RestartRace, ExitRace, MapJump, MapRace, EnterChase, Settings, PairPhone
};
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
    bool cut=true;
    std::vector<V3> fallen{}; // Bases of broken fixtures, which no longer block the lens.
    bool fell(const Footprint& f) const {
        return f.fixture!=Fixture::Solid && std::any_of(fallen.begin(),fallen.end(),[&](V3 p) { return len2(f.base-p)<.0025f; });
    }
    void update(const Vehicle& v,const City& city,const Controls& controls,Screen screen,View view,float dt);
    void followFall(const Vehicle& v,bool begin,bool switchView,float dt);
};
struct Destination {std::string_view name; V3 p;};
const std::array<Destination,ZoneNames.size()>& destinations();
struct Navigation {
    static constexpr int Custom=int(ZoneNames.size())+1; // After the districts and the row that clears the active route.
    Destination pin{"Waypoint",{}};
    const Destination* goal() const;
    Route route;
    int destination=-1;
    float remaining=0,turnDistance=0,turnAngle=0,cooldown=0;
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
constexpr int PhoneRow=8, TrafficRow=9, ChaseRow=10, UpdateRow=11, PauseRows=13;
struct Race {
    static constexpr int Field=9;
    enum class Mode { Circuit, Chase, Escape };
    Mode mode=Mode::Circuit;
    bool tag()const{return mode!=Mode::Circuit;}
    std::size_t opponents()const{return tag()?1:rivals.size();}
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
    float reroute=0,stalled=0;
    static constexpr std::array<std::string_view,5> levels{"Rookie","Club","Sport","Expert","Elite"};
    struct Progress {
        float distance=0; // Cumulative metres. Negative behind the stripe on the grid.
        int next=0;
        float finish=0;
        float passed=-60; // Race clock when the player crossed the last gate.
        std::vector<float> splits; // Elapsed time of each completed lap, in seconds.
    };
    struct Rival {
        Vehicle car{},previous{};
        int finish=0; // Paint option.
        Progress progress{};
        float offset=0,speed=0,pace=1,reaction=0,blocked=0;
    };
    std::array<Rival,Field-1> rivals{};
    Progress player{};
    int course=-1,skill=2,place=Field;
    Model choice=Model::Kestrel;
    bool active=false,offCourse=false,wrongWay=false;
    float elapsed=0,lapStart=0,splitTime=0,missedTime=0;
    bool finished()const{return player.finish>0;}
    // Both cars start on the same line. The runner leaves first, and the
    // clock only starts once the hunter may go.
    static constexpr float HeadStart=5,Intro=3.8f,Swing=2.f,Leave=.55f,Results=2.8f;
    float headStart()const{return tag() ? HeadStart : 0.f;}
    float launch()const{return mode==Mode::Chase ? HeadStart : 0.f;} // When the player may go.
    float ready()const{return launch()>0 ? -1.f : -3.f;} // The countdown follows the intro.
    bool intro()const{return active && elapsed<ready();}
    float clock()const{return std::max(0.f,elapsed-headStart());}
    float over=0; // Seconds since the player finished. The world runs on behind the results.
    int startRow()const{return tag()?5:closed?2:3;}
    int settingsRow()const{return active ? 1 : startRow()+1;}
    int lastRow()const{return active ? (finished()?1:3) : settingsRow();}
};
struct Game {
    Race race{};
    int nearbyRace()const; // Entry pad under a stopped player, or -1.
    int mapRace()const; // Pad selected in the atlas, or -1.
    void startRace(bool intro=false);
    void advanceChase(float dt);
    void chaseStep(float dt);
    void chaseRecover();
    std::array<Spawn,2> chaseGrid()const;
    Controls rollOut(const Vehicle& car)const;
    void exitRace();
    bool raceAction(Action command);
    void raceStep(float dt);
    void raceRecover();
    void raceContacts(V3 from,float dt);
    Vehicle visibleRival(int index)const;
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
    void flyPlanes(float dt);
    using Density = Traffic::Density;
    static constexpr std::array<std::string_view,4> densities{"Off","Light","Moderate","Busy"};
    float aspect=16.f/9.f;
    void setTraffic(Density preset);
    void restoreScenery(float dt);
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
    float resetTime=0,wrongWayTime=0,uiTime=0,noticeTime=0;
    int selection=0,pauseSelection=-1,emergencyResets=0;
    Screen beforePhone=Screen::Drive;
    int phoneSelection=0, eventSelection=-1, eventParent=-1;
    bool settingsRow(int row)const {
        if (row==TrafficRow && eventSelection>=0 && race.closed && !race.tag()) return false;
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
    void action(Action command,const Controls* pedals=nullptr);
    void recover();
    Spawn waypoint(V2 target, int preferRoad=-1) const;
    bool inMap() const {return screen==Screen::Atlas || screen==Screen::Routes;}
    bool movingPin() const { return inMap() && selection == Navigation::Custom; }
    const Destination* mapGoal() const;
    void select(int index);
    void pinAt(V2 world, int preferRoad=-1, bool nudge=false);
    void pinEvent(Action kind, int index); // A race pad or a ramp, by its icon.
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
    bool frozen()const{return paused() && !results();}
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
    void tri(V2 a,V2 b,V2 c,RGB color,float alpha=1);
};
void raceMenu(Canvas& canvas,const Game& game);
std::string raceTime(float seconds);
V2 raceMap(Canvas& canvas,const Game& game,V2 bottomLeft);
void raceHud(Canvas& canvas,const Game& game);
void raceGeometry(Mesh& out,const Game& game,V3 eye);
void advanceRivals(Game& game,float dt);
float slipstream(const Game& game,const Vehicle& car); // Acceleration gained in the wake of the cars ahead, m/s².
Canvas drawInterface(const Game& game,float width,float height);
struct StorySite { Zone zone; V3 p; std::string_view name,story; };
std::span<const StorySite> stories();
void storyGeometry(Tile& out,const City& city,const Cell& cell,int detail);
} // namespace night

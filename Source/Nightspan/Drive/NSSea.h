#pragma once
#include "NSMesh.h"

// The bay. One wave field that physics and drawing share: swell in the open, and around whoever drives a boat a patch of
// water that is simulated, where wakes and splashes run as real waves.
namespace night {

struct Boat;
struct Hull;

struct Swell {float z=0; V2 slope{}; V3 velocity{};}; // Height of the surface, its gradient, and how the water itself moves.

// How open the water is. Both the material and the physics read this chart, with the same filter between its points.
struct SeaChart {
    static constexpr int Size=512;
    static constexpr float Step=16,Reach=128; // It measures no further from the shore than this.
    static constexpr V2 Low{-3456,-1024}; // Corner of the first texel. Everything beyond the rim is open water.
    struct Point {float shore=0,open=0;};  // Metres to the nearest shore, negative on land, and the share of the open sea's swell.
    std::vector<Point> points;
    Point at(V2 p) const;
};
const SeaChart& seaChart(); // Made once, on first use.

struct Sea {
    // The material repeats this sum, wave by wave. Lengths have no common measure, so the sea never repeats.
    struct Wave {V2 k; float height=0,rate=0,phase=0;}; // Radians per metre, metres, radians per second, radians.
    static constexpr int Waves=8;
    static constexpr float Crest=.22f; // Share of the second harmonic, which sharpens crests and flattens troughs.
    std::array<Wave,Waves> waves{};
    double time=0;
    float gale=0; // 0 on a clear day to 1 in a storm.

    // The simulated patch, row by row. It moves along in steps with whoever stirs it.
    struct Patch {
        static constexpr int Size=320,Stride=32,Rim=24; // Points along an edge, how many it moves at once, and how many fade out.
        static constexpr float Step=.5f,Speed=5.f;     // Metres between points, and how fast its waves run.
        int x=0,y=0;                                   // World index of the first point.
        std::vector<float> z,rise,press,foam,open;     // Height, its rate, weight on the water, foam, and 0 on land.
        std::array<bool,Size> busy{};                  // Rows with something going on.
        float quiet=1.e9f;                             // Seconds since something stirred it.
        float owed=0;                                  // Time not simulated yet.
        bool live() const {return quiet<30;}
        V2 corner() const {return V2{float(x),float(y)}*Step;}
    } patch;

    // Where whoever leads the patch has been, sixteen times a second. The newest runs along with her until the next one is due.
    struct Hullmark {V3 p{}; V2 ahead{1,0},velocity{}; float rise=0,power=0,boost=0,wet=0,roll=0,turn=0,dig=0,level=0,slam=0; int hull=0; double time=-1.e9;};
    struct Landing {V3 p{}; V2 ahead{1,0},velocity{}; float speed=0; int hull=0; double time=-1.e9;};
    std::array<Hullmark,512> marks{};
    std::array<Landing,8> landings{};
    std::size_t marked=0,landed=0; // Of all time.

    Sea();
    void tick(double seconds,float cloud,float rain,float dt); // Every fixed step in all modes.
    float height(const Wave& wave) const;                      // In open water, in today's weather.
    float angle(const Wave& wave,double ahead=0) const;        // What the wave has run through by now at the origin, wrapped.
    Swell at(V2 p) const;                                      // Waves and wakes together, over waterLevel(p).
    float foamAt(V2 p) const;
    void stir(const Boat& boat,float dt);                      // After each step of a moving hull.
    void splash(V3 p,float speed,float radius);                // Something falls in.
    void draw(Mesh& out,const City& city,const Frame& eye,double ahead,int detail,float daylight,V3 sun={}) const; // Ahead as for angle(). The sun is as long as it is bright.

private:
    void mark(const Boat& boat);
    struct Moment {float height=0,angle=0;};
    std::array<Moment,Waves> moments{}; // Of every wave, for at(). Tick keeps it up to date.
    bool led=false;           // Somebody has moved the patch in this step.
    std::vector<float> spare;
    void center(V2 p);
    void advance(float dt);
};

// The surface as one mesh around the origin: fine close by, and the rest of it out to the horizon. It follows the eye in
// steps of SheetStep, and its material lifts it.
inline constexpr float SheetStep=8;
std::array<Mesh,2> seaSheet(int detail);

// World axes, per kilogram, so in m/s^2 and rad/s^2. Gravity, thrust and steering are the helm's.
struct Hydro {V3 force{},torque{}; float wet=0,slam=0; V3 slamAt{};};
Hydro hydrodynamics(const Boat& boat,const Hull& hull,const Sea& sea,float dt);

} // namespace night

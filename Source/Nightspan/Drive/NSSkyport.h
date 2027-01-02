#pragma once
#include "NSWorld.h"
#include <ranges>

// Site plan of the Skyport, a flat island in the outer bay. World metres, +x east, +y south, north faces the city.
// Every y in this plan and its comments is a drawn one. placed() moves the whole site toward the city as one piece.
namespace night::skyport {
constexpr float placed(float y) {return y-SkyportShift;}
constexpr V2 placed(float x,float y) {return {x,placed(y)};}
constexpr V3 placed(float x,float y,float z) {return {x,placed(y),z};}

inline constexpr V2 Low=placed(-2040,3040), High=placed(2040,4680); // Shoreline before its corners are cut.
// The landing for the bridges and the perimeter road runs between the loops and the sea, x 1935..2030 on either side.

struct Runway {
    V2 a,b;
    bool planes; // The two northern runways stay empty for driving.
    static constexpr float width=60;
};
inline constexpr std::array<Runway,3> Runways{{
    {placed(-1700,3180),placed(1700,3180),false},
    {placed(-1700,3400),placed(1700,3400),false},
    {placed(-1700,4500),placed(1700,4500),true}
}};
inline constexpr float Taxiway=placed(4390), ApronLane=placed(4300); // Both run east to west, south of the terminal.
inline constexpr float NorthLane=placed(3465); // Service lane between runway 2 and the garage band, x -1000..1100.
// Crossing lanes, given by the x of their centre lines.
inline constexpr std::array<float,3> NorthLinks{-860,100,900};                      // Runway 2 to the service lane.
inline constexpr std::array<float,3> InfieldLinks{-900,0,900};                      // Runway 1 to runway 2.

// Runways 1 and 2 meet in a banked loop at either end. The four quarters are mirror images: each flares
// outward on a wide radius, then holds one circle. Stations start at the flare, offsets grow toward the rim.
struct Loop {
    static constexpr float middle=placed(3290),center=1700,radius=185,flare=300,half=30;
    static constexpr float height=4.8f,verge=14; // Outer rim above the infield, and the width of the bank behind it.
    static float turn(); // Heading at the end of the flare, radians.
    static float length() {return flare*turn()+radius*(Pi*.5f+turn());}
    static V2 point(float s,float u,V2 quarter); // The signs of a quarter are its x and its side of the middle line.
};
// Paving above the flat island, zero away from the loops.
float rise(V2 p);

// Buildings: centre, half size.
struct Site {V2 center,half;};
inline constexpr Site Terminal{placed(100,4060),{470,34}};   // Gates open south, departures and arrivals run along the north face.
inline constexpr Site Tower{placed(100,3700),{16,16}};
inline constexpr std::array<Site,2> Garages{{{placed(-330,3690),{62,42}},{placed(530,3690),{62,42}}}};
// Two-way openings in the garages' south walls, driven north to enter, level with the paving. Side roads end at y 3744 on
// these centre lines and the garages pave the last 12 m. The first gate of each pair leads straight to the way up.
inline constexpr float GateWidth=14;
inline constexpr std::array<std::array<V2,2>,2> GarageGates{{{{placed(-382.5f,3732),placed(-277.5f,3732)}},{{placed(529,3732),placed(475.6f,3732)}}}};
// The freighter leaves hangar 1, so its south door is at least 72 m wide and 19 m high.
inline constexpr std::array<Site,3> Hangars{{{placed(1090,4140),{70,55}},{placed(1270,4140),{70,55}},{placed(1450,4140),{70,55}}}};
inline constexpr float HangarEave=9, HangarCrest=31;
inline float archAt(float x) {
    const float t=x/Hangars[0].half.x;
    return HangarEave+(HangarCrest-HangarEave)*std::sqrt(std::max(0.f,1-t*t));
}
inline constexpr Site AirshipHangar{placed(-1450,4110),{150,48}};
inline constexpr std::array<V2,2> Masts{{placed(-1330,3690),placed(-1000,3690)}}; // Blimps moor nose to mast, swinging through a 160 m circle.
inline constexpr float MastTop=34; // Nose coupling above the paving. The hull hangs 11 m to 57 m up, its cabin down to 5 m.

// The two crossings outside Hangar 3 line up with its south door all the way to runway 3.
inline constexpr float LinkHalf=16;
inline constexpr std::array<float,6> ApronLinks{-1450,-640,100,740,1270,Hangars[2].center.x};
inline constexpr std::array<float,7> RunwayLinks{-1660,-1100,-450,450,1100,Hangars[2].center.x,1660};

// The two kerb roads are stacked along the terminal's north face. Centre line, half width and running surface.
// Between their edge and the glass (y 4015 to 4026) the terminal draws its own forecourts, level with a raised walk.
struct Kerb {float y,halfWidth,z;};
inline constexpr Kerb Departures{placed(4003),11.12f,13.5f}, Arrivals{placed(4003),11.12f,6.f};

// Roads, built in NSSkyportRoads.cpp and mirrored about x 100. Ground avenues are 16 m wide plus a 2.15 m walk on each side.
// Expressway: y 3880, level 21.5, 29.5 in front of the terminal. Soffit 1.65 m lower, piers every 38 m.
// West and East Concourse: x -800 and 1000, y 3805 to 4035, on the ground below it. Arrivals and the Perimeter Road leave from y 4035.
// Airfield Road: y 3520 on the ground, between runway 2 and the garages, joining both concourses.
// Garage Row: an 8 m street round each garage, x -415 and -245 (615 and 445 in the east), y 3520 to 3750.
// Skyport Loop: from either end of departures (x -460 and 660, level 13.5) north below the expressway, once round and down to
// Garage Row at y 3710. The loops cover x -604 to -415 and 615 to 804, y 3566 to 3718.
// Flyovers between the expressway and departures: y 4003 beyond the terminal and y 3780, level 13.5 to 21.5.
// Perimeter Road: y 4035 out to x -1870 and 1930, then down both sides and along y 4600, south of runway 3.

// Kerbs lowered flush with the paving, for driving on and off the field. Each point lies just outside the road it opens.
struct Opening {V2 p; float width;};
inline constexpr std::array<Opening,19> Openings{{
    {placed(-620,3505),36},{placed(-60,3505),36},{placed(260,3505),36},{placed(820,3505),36},   // Airfield Road to runway 2.
    {placed(-815,3690),30},{placed(1015,3690),30},                                  // The airship field, and the eastern grass.
    {placed(-1532.5f,4050),16},{placed(-1382.5f,4050),16},                          // The gates through the airship hangar.
    {placed(1090,4050),26},{placed(1270,4050),26},{placed(1450,4050),26},                 // The hangars' forecourts.
    {placed(-1855,4345),60},{placed(1915,4345),60},{placed(-1855,4500),50},{placed(1915,4500),50}, // Taxiway and runway 3 from the Perimeter Road.
    {placed(-1200,4585),40},{placed(-400,4585),40},{placed(400,4585),40},{placed(1200,4585),40}
}};

// Places for gantry boards: the road's centre and the way the traffic they face is heading.
struct Board {V3 road; float yaw; std::string_view label;};
inline constexpr std::array<Board,10> Boards{{
    {placed(-700,4003,14.5f),0,"Departures"},{placed(880,3780,14.5f),Pi,"Departures"},
    {placed(-690,4035,6),0,"Arrivals"},{placed(890,4035,6),Pi,"Arrivals"},
    {placed(-800,3720,6),-.5f*Pi,"Parking"},{placed(1000,3720,6),-.5f*Pi,"Parking"},
    {placed(-560,3520,6),0,"Parking"},{placed(760,3520,6),Pi,"Parking"},
    {placed(590,4003,13.5f),0,"City"},{placed(-390,4003,13.5f),Pi,"City"}
}};

// Aircraft face +X with the origin on the paving between the main wheels.
enum class Craft : std::uint8_t { Manta, Lance, Swift, Drover, F22, F15, F16, F35, Scythe, Nacre, Sundog,
    A10, SR71, B2, Mustang, Corsair, Extra, Beaver, Jumbo, Concorde, Hercules,
    Shrike, Jester, Cumulus, Umbra, Petrel, Harrow, Solace, Wisp, Corona,
    Redshift, Razorfish, Helior, Crossbolt, Firetail, Ionwing,
    Kickflip, Pinwheel, Sidewinder, Tumbler, Spinel, Jackknife,
    Glasswing, Aperture, Nightjar, Periscope, Farsight, Echolot,
    Portage, Trestle, Windlass, Cistern, Boxcar, Mammoth,
    Bell47, MD500, Bell206, Cabri, Pika, Tanager,
    H130, A109, S97, Katana, Sailfin, Razorwing,
    H145, Dolphin, Jayhawk, AW139, Ka32, Puffin,
    Chinook, KingStallion, Skycrane, Mi26, Ironclad, Crossbill,
    Avata2, Mavic3Pro, Inspire3, DJIFPV, Mark5, FlyCart30, Count };
enum class Engine : std::uint8_t { Jet, Fan, Piston, Turboprop, Ion, Electric, Turbine }; // A jet has an afterburner, a fan has none.
// The classes of the hangar's menu, from left to right.
enum class Family : std::uint8_t { Plane, Drone, Helicopter };
enum class Kind : std::uint8_t { Jet, Stunt, Prop, Big, Sprint, Freestyle, Scout, Hauler, Light, Sport, Rescue, Heavy, Count };
inline constexpr std::array<std::string_view,std::size_t(Kind::Count)> KindNames{
    "Jets","Stunt","Props","Big", "Sprint","Freestyle","Scout","Hauler", "Light","Sport","Rescue","Heavy"
};
inline constexpr int ClassesPerFamily=4;
constexpr std::string_view familyName(Family family) {
    constexpr std::string_view names[]{"Planes","Drones","Helicopters"};
    return names[int(family)];
}
struct Airframe {
    float nose,tail,halfSpan,height;
    V3 door; // Sill of the forward left entry, where a jet bridge meets the hull.
    // Aircraft available at the hangar also carry a flight envelope. Speeds are m/s.
    std::string_view name{};
    float rotate=0,top=0,thrust=0,rollRate=0,pitchRate=0; // Rotation (used by climbSpeed for rotors), level speed, acceleration, roll and pitch in degrees/s.
    bool original=false;
    Kind kind=Kind::Jet;
    Engine engine=Engine::Jet;
    float pull=9,agility=1; // Load limit in g, and how quickly roll and pitch build next to a fighter.
    float stance=0;         // Nose up on a tail wheel, degrees.
    bool hover=false,floats=false; // Lands upright on its lift, or on open water.

    // Game tuning for a powered departure and a pitch-up at idle.
    float steepClimb=0,freeAlpha=0; // Share of a vertical climb, then degrees of nose travel above the flight path.
    bool thrustVectoring=false;
    float rollLoss=kind==Kind::Prop ? .18f : kind==Kind::Jet ? .12f : 0.f; // Fraction lost at 3 g for props or full load for jets.

    // The tall fin of a transport stands well above the passenger deck.
    constexpr V3 bodyCenter() const {
        return {.5f*(nose-tail),0,(kind==Kind::Big && height>8 ? .36f : .44f)*height};
    }
};
constexpr float departure(const Airframe& type) {return type.steepClimb;}
constexpr float alphaLimit(const Airframe& type) {return radians(type.freeAlpha);}
constexpr bool vectoring(const Airframe& type) {return type.thrustVectoring;}
constexpr bool warbird(const Airframe& type) {return type.kind==Kind::Prop && !type.original && !type.floats;}

inline constexpr std::array<Airframe,std::size_t(Craft::Count)> Airframes{{
    {27,19,34,12.5f,{17.5f,-6.f,4.1f}},
    {34,28,13.5f,11.f,{22.f,-1.75f,4.3f}},
    {11.5f,10.5f,14,7.5f,{6.5f,-1.5f,1.4f}},
    {28,28,30,17,{20.f,-2.9f,2.6f}},
    {11.4f,7.5f,6.8f,5.1f,{},"F-22 Raptor",71,385,21.f,150,66,false,Kind::Jet,Engine::Jet,9,1.04f,0,false,false,1,80,true},
    {11.9f,7.54f,6.5f,5.6f,{},"F-15 Eagle",75,413,20.f,128,56,false,Kind::Jet,Engine::Jet,9,.92f,0,false,false,.91f},
    {9.5f,5.56f,4.98f,4.9f,{},"F-16 Fighting Falcon",65,350,18.7f,170,66,false,Kind::Jet,Engine::Jet,9,1.08f,0,false,false,.88f},
    {9.4f,6.3f,5.35f,4.38f,{},"F-35A Lightning II",73,325,17.8f,135,60,false,Kind::Jet,Engine::Jet,9,.97f,0,false,false,.8f,42},
    {10.1f,6.5f,7.9f,3.9f,{},"Scythe",68,398,20.4f,182,69,true,Kind::Jet,Engine::Ion,9,1.12f,0,false,false,.96f,68,true},
    {7.4f,5.4f,9.4f,4.8f,{},"Nacre",55,292,16.9f,98,46,true,Kind::Jet,Engine::Ion,7,.88f,0,false,false,.42f},
    {8.65f,6.15f,6.4f,4.5f,{},"Sundog",81,440,23.5f,138,58,true,Kind::Jet,Engine::Ion,9,.96f,0,false,false,.93f},
    {8.3f,8.05f,8.8f,4.65f,{},"A-10 Thunderbolt II",56,215,13.5f,92,50,false,Kind::Jet,Engine::Fan,7.33f,.84f,0,false,false,.4f},
    {22.9f,9.9f,8.47f,5.65f,{},"SR-71 Blackbird",88,560,24,60,32,false,Kind::Jet,Engine::Jet,4,.68f,0,false,false,.22f},
    {10.8f,10.23f,26.2f,5.1f,{},"B-2 Spirit",62,270,11.5f,40,27,false,Kind::Big,Engine::Fan,4,.58f},
    {2.74f,7.09f,5.64f,3.67f,{},"P-51D Mustang",42,195,14,94,52,false,Kind::Prop,Engine::Piston,8,.86f,12,false,false,.32f,0,false,.26f},
    {2.33f,7.95f,6.25f,4.67f,{},"F4U Corsair",40,190,15,102,58,false,Kind::Prop,Engine::Piston,8,.95f,12.6f,false,false,.38f,0,false,.31f},
    {1.72f,4.97f,3.75f,2.57f,{},"Extra 330SC",30,118,17,405,108,false,Kind::Stunt,Engine::Piston,10,1.45f,11,false,false,.94f,32},
    {4.3f,5.86f,7.32f,4.2f,{},"DHC-2 Beaver",24,72,8,54,40,false,Kind::Prop,Engine::Piston,4.5f,.78f,0,false,true,.1f},
    {33.35f,37.25f,32.4f,19.5f,{},"747-400",72,265,11,28,21,false,Kind::Big,Engine::Fan,3.5f,.5f},
    {38.5f,23.4f,12.8f,12.3f,{},"Concorde",82,440,17,46,30,false,Kind::Big,Engine::Jet,4,.6f},
    {13.1f,16.7f,20.35f,11.7f,{},"C-130 Hercules",48,175,11,38,26,false,Kind::Big,Engine::Turboprop,4,.69f},
    {5.62f,4.38f,5.42f,3.4f,{},"Shrike",45,225,17,140,64,true,Kind::Prop,Engine::Piston,8.5f,1.05f,0,false,false,.53f},
    {2.02f,4.09f,3.4f,2.39f,{},"Jester",26,105,16,430,116,true,Kind::Stunt,Engine::Ion,10,1.5f,10,false,false,1,50},
    {26,21.8f,38.1f,14.1f,{},"Cumulus",58,240,12,36,25,true,Kind::Big,Engine::Ion,3.5f,.58f},
    {17.45f,11,6.6f,4.9f,{},"Umbra",85,640,28,85,40,true,Kind::Jet,Engine::Jet,5,.75f,0,false,false,.48f},
    {7,7.75f,9.5f,5.12f,{},"Petrel",32,120,11,75,46,true,Kind::Prop,Engine::Turboprop,5.5f,.9f,0,false,true,.17f},
    {8.55f,8.02f,7.8f,5.02f,{},"Harrow",45,190,15,90,50,true,Kind::Jet,Engine::Fan,6.5f,.85f,0,true,false,.57f},
    {17.6f,8.3f,8.42f,6.15f,{},"Solace",56,360,15,82,44,true,Kind::Jet,Engine::Fan,6,.8f,0,false,false,.25f},
    {4.2f,3.4f,3.52f,2.21f,{},"Wisp",48,320,26,320,101,true,Kind::Stunt,Engine::Ion,10,1.35f,0,false,false,1,75,true},
    {5,4.42f,5,6.21f,{},"Corona",40,300,20,260,88,true,Kind::Stunt,Engine::Ion,9,1.2f,0,true,false,.96f,60,true},
    {1.06f,1.06f,.86f,.46f,{},"Redshift",52,131,77,225,180,true,Kind::Sprint,Engine::Electric,11,1.48f,0,true},
    {.87f,1.08f,1.13f,.48f,{},"Razorfish",49,121,71,245,188,true,Kind::Sprint,Engine::Electric,10,1.55f,0,true},
    {1.39f,1.39f,.63f,.52f,{},"Helior",44,114,58,198,164,true,Kind::Sprint,Engine::Electric,10,1.32f,0,true},
    {1.12f,1.12f,1.01f,.44f,{},"Crossbolt",55,135,74,215,175,true,Kind::Sprint,Engine::Electric,11,1.41f,0,true},
    {.95f,1.28f,1.13f,.54f,{},"Firetail",47,126,69,235,186,true,Kind::Sprint,Engine::Electric,10,1.51f,0,true},
    {1.16f,1.04f,1.39f,.58f,{},"Ionwing",42,105,56,182,156,true,Kind::Sprint,Engine::Electric,9,1.25f,0,true},
    {.71f,.71f,.71f,.47f,{},"Kickflip",51,102,76,310,242,true,Kind::Freestyle,Engine::Electric,12,1.84f,0,true},
    {.79f,.79f,.79f,.45f,{},"Pinwheel",43,85,61,282,232,true,Kind::Freestyle,Engine::Electric,11,1.69f,0,true},
    {.99f,.99f,.89f,.5f,{},"Sidewinder",50,110,72,288,216,true,Kind::Freestyle,Engine::Electric,11,1.73f,0,true},
    {.86f,.86f,.93f,.51f,{},"Tumbler",46,96,70,305,254,true,Kind::Freestyle,Engine::Electric,12,1.88f,0,true},
    {.98f,.98f,1.08f,.57f,{},"Spinel",39,78,49,253,205,true,Kind::Freestyle,Engine::Electric,10,1.6f,0,true},
    {.85f,1.03f,1.11f,.49f,{},"Jackknife",48,106,68,298,225,true,Kind::Freestyle,Engine::Electric,11,1.77f,0,true},
    {1.12f,1.1f,1.37f,.75f,{},"Glasswing",37,90,46,158,126,true,Kind::Scout,Engine::Electric,8,1.17f,0,true},
    {1.31f,1.31f,1.46f,1.05f,{},"Aperture",31,72,35,130,105,true,Kind::Scout,Engine::Electric,7,1.03f,0,true},
    {1.17f,1.4f,1.75f,.8f,{},"Nightjar",41,95,51,170,142,true,Kind::Scout,Engine::Electric,9,1.28f,0,true},
    {1.02f,1.02f,1.07f,1.24f,{},"Periscope",30,68,33,133,101,true,Kind::Scout,Engine::Electric,7,.98f,0,true},
    {1.55f,1.55f,1.4f,.91f,{},"Farsight",35,84,40,142,112,true,Kind::Scout,Engine::Electric,8,1.11f,0,true},
    {1.12f,1.48f,1.34f,.97f,{},"Echolot",32,76,39,152,122,true,Kind::Scout,Engine::Electric,8,1.14f,0,true},
    {1.33f,1.33f,1.48f,1.18f,{},"Portage",34,78,34,120,96,true,Kind::Hauler,Engine::Electric,7,1.05f,0,true},
    {2.21f,2.21f,1.86f,1.58f,{},"Trestle",26,61,25,93,74,true,Kind::Hauler,Engine::Electric,6,.89f,0,true},
    {1.81f,1.81f,1.99f,1.72f,{},"Windlass",29,69,28,110,86,true,Kind::Hauler,Engine::Electric,6,.95f,0,true},
    {1.98f,1.98f,2.15f,1.55f,{},"Cistern",23,54,21,84,71,true,Kind::Hauler,Engine::Electric,5,.82f,0,true},
    {2.06f,2.06f,1.72f,1.41f,{},"Boxcar",27,65,27,98,81,true,Kind::Hauler,Engine::Electric,6,.91f,0,true},
    {2.43f,2.43f,2.43f,1.91f,{},"Mammoth",20,48,18,76,65,true,Kind::Hauler,Engine::Electric,5,.76f,0,true},
    {2.35f,9.1f,5.65f,2.95f,{},"Bell 47G",15,75,21,95,73,false,Kind::Light,Engine::Turbine,5,1.07f,0,true},
    {2.55f,7.05f,4.02f,2.83f,{},"MD 500E",22,89,28,135,92,false,Kind::Light,Engine::Turbine,7,1.31f,0,true},
    {3.35f,8.75f,5.08f,3.52f,{},"Bell 206 JetRanger",18,83,23,111,81,false,Kind::Light,Engine::Turbine,6,1.14f,0,true},
    {2.33f,6.7f,3.6f,2.57f,{},"Cabri G2",17,79,25,128,89,false,Kind::Light,Engine::Turbine,6,1.24f,0,true},
    {1.98f,3.85f,3.42f,3.38f,{},"Pika",24,86,30,145,106,true,Kind::Light,Engine::Turbine,7,1.42f,0,true},
    {3.24f,8.08f,4.77f,3.57f,{},"Tanager",20,92,26,118,85,true,Kind::Light,Engine::Turbine,6,1.21f,0,true,true},
    {3.65f,9.2f,5.35f,3.68f,{},"Airbus H130",21,94,28,129,94,false,Kind::Sport,Engine::Turbine,7,1.27f,0,true},
    {4.42f,9.73f,5.5f,3.62f,{},"A109 Power",22,101,30,135,96,false,Kind::Sport,Engine::Turbine,7,1.32f,0,true},
    {4.8f,7.65f,5.18f,4.47f,{},"S-97 Raider",26,113,36,151,107,false,Kind::Sport,Engine::Turbine,8,1.48f,0,true},
    {4.92f,7.3f,5.02f,3.82f,{},"Katana",27,115,38,157,112,true,Kind::Sport,Engine::Turbine,8,1.5f,0,true},
    {3.52f,7.96f,4.38f,3.24f,{},"Sailfin",24,104,32,143,99,true,Kind::Sport,Engine::Turbine,7,1.37f,0,true},
    {3.84f,8.12f,4.56f,3.08f,{},"Razorwing",25,109,34,163,114,true,Kind::Sport,Engine::Turbine,8,1.52f,0,true},
    {3.96f,8.98f,5.4f,3.95f,{},"Airbus H145",20,83,24,105,78,false,Kind::Rescue,Engine::Turbine,6,1.12f,0,true},
    {4.67f,10.1f,5.97f,4.1f,{},"MH-65 Dolphin",19,88,26,110,81,false,Kind::Rescue,Engine::Turbine,6,1.17f,0,true},
    {5.86f,12.45f,8.18f,5.23f,{},"MH-60T Jayhawk",18,91,25,96,70,false,Kind::Rescue,Engine::Turbine,6,1.05f,0,true},
    {5.25f,11.24f,6.9f,4.96f,{},"AW139",21,93,27,101,75,false,Kind::Rescue,Engine::Turbine,6,1.1f,0,true},
    {4.75f,7.8f,7.95f,5.62f,{},"Ka-32",17,76,22,91,68,false,Kind::Rescue,Engine::Turbine,5,1.02f,0,true},
    {5.42f,11.6f,7.02f,5.16f,{},"Puffin",16,79,21,87,66,true,Kind::Rescue,Engine::Turbine,5,.98f,0,true},
    {7.95f,15.12f,9.15f,5.88f,{},"CH-47 Chinook",16,83,22,85,63,false,Kind::Heavy,Engine::Turbine,5,.97f,0,true},
    {7.63f,18.65f,12.04f,8.52f,{},"CH-53K King Stallion",15,81,21,79,59,false,Kind::Heavy,Engine::Turbine,5,.93f,0,true},
    {6.36f,17.2f,10.98f,5.96f,{},"S-64 Skycrane",13,69,19,73,55,false,Kind::Heavy,Engine::Turbine,4,.88f,0,true},
    {8.95f,25.3f,16,8.32f,{},"Mi-26 Halo",11,65,17,65,51,false,Kind::Heavy,Engine::Turbine,4,.82f,0,true},
    {6.92f,11.8f,10.4f,7.8f,{},"Ironclad",18,85,24,88,67,true,Kind::Heavy,Engine::Turbine,5,1.01f,0,true},
    {7.11f,13.8f,7.85f,6.48f,{},"Crossbill",14,73,20,77,58,true,Kind::Heavy,Engine::Turbine,4,.91f,0,true},
    // Include spinning blades in each envelope. Scale the small quads up to the size of their hangar peers.
    {.66f,.66f,.77f,.46f,{},"DJI Avata 2",44,89,63,285,228,false,Kind::Freestyle,Engine::Electric,11,1.72f,0,true},
    {1.11f,1.11f,1.21f,.50f,{},"DJI Mavic 3 Pro",34,75,41,158,125,false,Kind::Scout,Engine::Electric,8,1.21f,0,true},
    {1.48f,1.48f,1.68f,1.10f,{},"DJI Inspire 3",38,88,49,167,138,false,Kind::Scout,Engine::Electric,9,1.26f,0,true},
    {.88f,.88f,1.06f,.82f,{},"DJI FPV",49,116,72,252,197,false,Kind::Sprint,Engine::Electric,11,1.58f,0,true},
    {.72f,.72f,.79f,.51f,{},"GEPRC MARK5",53,113,78,318,256,false,Kind::Freestyle,Engine::Electric,12,1.89f,0,true},
    {1.40f,1.40f,1.54f,.95f,{},"DJI FlyCart 30",28,62,29,107,87,false,Kind::Hauler,Engine::Electric,6,.97f,0,true},
}};
constexpr const Airframe& airframe(Craft craft) {return Airframes[std::size_t(craft)];}
constexpr bool flyable(Craft craft) {return craft>=Craft::F22 && craft<Craft::Count;}
constexpr Family family(Craft craft) {return Family(int(airframe(craft).kind)/ClassesPerFamily);}
constexpr bool drone(Craft craft) {return family(craft)==Family::Drone;}
constexpr bool helicopter(Craft craft) {return family(craft)==Family::Helicopter;}
constexpr bool rotorcraft(Craft craft) {return family(craft)!=Family::Plane;}
constexpr float climbSpeed(const Airframe& type) {
    const Family group=Family(int(type.kind)/ClassesPerFamily);
    return group==Family::Drone ? 5+.20f*type.rotate : group==Family::Helicopter ? 4+.30f*type.rotate : 0.f;
}
constexpr float climbSpeed(Craft craft) {return climbSpeed(airframe(craft));}
constexpr int firstIndex(Family family) {
    constexpr Craft first[]{Craft::F22,Craft::Redshift,Craft::Bell47};
    return int(first[int(family)])-int(Craft::F22);
}
// The player's fleet. The menu lists each class in this order.
inline constexpr int PlaneCount=int(Airframes.size())-int(Craft::F22);
inline constexpr auto Fleet=[] {
    // Keep the original indices on the wire. Append new craft even when their family already exists.
    std::array<Craft,PlaneCount> fleet{
    Craft::F22,Craft::F35,Craft::F15,Craft::F16,Craft::Scythe,Craft::Sundog,Craft::A10,Craft::Harrow,
    Craft::B2,Craft::Nacre,Craft::SR71,Craft::Umbra,Craft::Mustang,Craft::Corsair,Craft::Shrike,Craft::Extra,Craft::Jester,
    Craft::Wisp,Craft::Corona,Craft::Beaver,Craft::Petrel,Craft::Solace,Craft::Concorde,Craft::Jumbo,Craft::Hercules,Craft::Cumulus
    };
    for (int i=firstIndex(Family::Drone);i<PlaneCount;++i) fleet[i]=Craft(int(Craft::F22)+i);
    return fleet;
}();
constexpr Craft planeAt(int index) {return Fleet[std::size_t(index)];}
constexpr int familySize(Family group) {return int(std::ranges::count(Fleet,group,family));}
// Keep every model and its original slot. Only the leading fixed-wing slots are in play while rotors are parked.
inline constexpr bool RotorcraftEnabled=false;
inline constexpr int PlayablePlaneCount=RotorcraftEnabled ? PlaneCount : familySize(Family::Plane);
static_assert(std::is_partitioned(Fleet.begin(),Fleet.end(),[](Craft craft){return !rotorcraft(craft);}));
inline auto familyAirframes(Family group) {
    return Fleet | std::views::take(PlayablePlaneCount)
                 | std::views::filter([group](Craft craft){return family(craft)==group;})
                 | std::views::transform(airframe);
}
constexpr int planeIndex(Craft craft) {
    for (int i=0;i<PlaneCount;++i) if (Fleet[std::size_t(i)]==craft) return i;
    return 0;
}
inline constexpr V3 ShowFloor{Hangars[2].center,Shelf};
// Where a plane of the player stands in the hangar, nose to the south door. The long ones have their middle in the middle of the bay.
constexpr V3 berth(Craft craft) {
    const auto& size=airframe(craft);
    const bool large=size.nose+size.tail>28 || size.halfSpan>14;
    return {ShowFloor.x,ShowFloor.y-(large ? .5f*(size.nose-size.tail) : 0.f),ShowFloor.z};
}
// The way back to the hangar's menu. The apron from x 1400 to 1500 stays clear of the airport's own.
inline constexpr CraftPad PlanePad{placed(1450,4262,Shelf),radians(170)};
inline constexpr CraftPad Helipad{placed(1550,4240,Shelf),.5f*Pi};
inline constexpr CraftPad DronePad{placed(1508,4240,Shelf),.5f*Pi};
constexpr CraftPad padFor(Craft craft) {return drone(craft) ? DronePad : helicopter(craft) ? Helipad : PlanePad;}
// Light sources just under the two suspended fittings, relative to the display floor.
inline constexpr V3 HangarKey{-8,15,26.6f}, HangarFill{8,-16.5f,26.6f};

inline float hangarDepth(V3 p,float margin=0) {
    const V3 local=p-ShowFloor;
    constexpr V2 half=Hangars[2].half;
    const float inset=std::min(half.x-std::abs(local.x),half.y-std::abs(local.y))+margin;
    return inset>0 && local.z<archAt(local.x) ? inset : 0.f;
}

// Planes park nose north on the south side of the terminal. Those that fly leave their stand empty while they are away.
struct Stand {V2 nose; float yaw; Craft craft; bool flies=false;};
inline constexpr std::array<Stand,10> Stands{{
    {placed(-325,4112),-.5f*Pi,Craft::Manta},{placed(-230,4112),-.5f*Pi,Craft::Lance,true},{placed(-135,4112),-.5f*Pi,Craft::Manta},
    {placed(-40,4112),-.5f*Pi,Craft::Manta,true},{placed(55,4112),-.5f*Pi,Craft::Swift},{placed(150,4112),-.5f*Pi,Craft::Manta,true},
    {placed(245,4112),-.5f*Pi,Craft::Lance,true},{placed(340,4112),-.5f*Pi,Craft::Manta},{placed(435,4112),-.5f*Pi,Craft::Swift,true},
    {placed(530,4112),-.5f*Pi,Craft::Lance}
}};
// Hangar 3 is the player's. Leave the apron between it and the runway clear.
inline constexpr std::array<Stand,3> Bays{{
    {placed(1090,4098),-.5f*Pi,Craft::Lance},{placed(1270,4100),-.5f*Pi,Craft::Drover,true},
    {placed(800,4116),-.5f*Pi,Craft::Drover}
}};
} // namespace night::skyport

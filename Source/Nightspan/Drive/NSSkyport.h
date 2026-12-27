#pragma once
#include "NSWorld.h"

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
enum class Craft : std::uint8_t { Manta, Lance, Swift, Drover, F22, F15, F16, F35, Scythe, Nacre, Sundog };
struct Airframe {
    float nose,tail,halfSpan,height;
    V3 door; // Sill of the forward left entry, where a jet bridge meets the hull.
    // Aircraft available at the hangar also carry a flight envelope. Speeds are m/s.
    std::string_view name{};
    float rotate=0,top=0,thrust=0,rollRate=0; // Rotation, level speed, static acceleration and roll rate in degrees/s.
    bool original=false;
};
inline constexpr std::array<Airframe,11> Airframes{{
    {27,19,34,12.5f,{17.5f,-6.f,4.1f}},
    {34,28,13.5f,11.f,{22.f,-1.75f,4.3f}},
    {11.5f,10.5f,14,7.5f,{6.5f,-1.5f,1.4f}},
    {28,28,30,17,{20.f,-2.9f,2.6f}},
    {11.4f,7.5f,6.8f,5.1f,{},"F-22 Raptor",71,385,21.f,270},
    {11.9f,7.54f,6.5f,5.6f,{},"F-15 Eagle",75,413,20.f,235},
    {9.5f,5.56f,4.98f,4.9f,{},"F-16 Fighting Falcon",65,350,18.7f,320},
    {9.4f,6.3f,5.35f,4.38f,{},"F-35A Lightning II",73,325,17.8f,225},
    {10.1f,6.5f,7.9f,3.9f,{},"Scythe",68,398,20.4f,340,true},
    {7.4f,5.4f,9.4f,4.8f,{},"Nacre",55,292,16.9f,190,true},
    {8.65f,6.15f,6.4f,4.5f,{},"Sundog",81,440,23.5f,255,true}
}};
constexpr const Airframe& airframe(Craft craft) {return Airframes[std::size_t(craft)];}
inline constexpr int PlaneCount=int(Airframes.size())-int(Craft::F22);
constexpr Craft planeAt(int index) {return Craft(int(Craft::F22)+index);}
constexpr bool flyable(Craft craft) {return craft>=Craft::F22;}
inline constexpr V3 ShowFloor{Hangars[2].center,Shelf};
// Light sources just under the two suspended fittings, relative to the display floor.
inline constexpr V3 HangarKey{-8,15,26.6f}, HangarFill{8,-16.5f,26.6f};

inline float hangarDepth(V3 p,float margin=0) {
    const V3 local=p-ShowFloor;
    constexpr V2 half=Hangars[2].half;
    const float inset=std::min(half.x-std::abs(local.x),half.y-std::abs(local.y))+margin;
    return inset>0 && local.z<archAt(local.x) ? inset : 0.f;
}

// Allow the longest tail to clear the door before applying full thrust.
inline constexpr float HangarExit=ShowFloor.y+Hangars[2].half.y+9.f;

constexpr bool taxiing(V2 p) {
    constexpr V2 half=Hangars[2].half;
    return p.y>=ShowFloor.y-half.y && p.y<HangarExit && p.x>=ShowFloor.x-half.x && p.x<=ShowFloor.x+half.x;
}

constexpr bool onDeparture(V2 p) {
    constexpr float half=LinkHalf-3.f; // Keep the main wheels on the pavement.
    return p.y>=ShowFloor.y && p.y<=Runways[2].a.y && p.x>ShowFloor.x-half && p.x<ShowFloor.x+half;
}

inline bool returningToHangar(V2 p,float yaw) {
    return (taxiing(p) || onDeparture(p)) && std::sin(yaw)<-.5f;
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

#pragma once
#include "NSCoachwork.h"

namespace night {

constexpr Mat Gap{0x07080a,.85f,0,0,Surface::Paint}; // Between two panels.

// What a style fixes: how a street car drives, crashes and stands. Every body on it stays inside.
struct StreetChassis {
    float length,width,axle,radius,roof; // Half extents, half wheelbase, tire and full height.
    float halfTrack() const {return width-.129f;}
    float shoulder() const {return width-.124f;}
};
inline constexpr StreetChassis streetChassis[]{
    {2.05f,.90f,1.30f,.315f,1.50f}, // Compact
    {2.40f,.95f,1.51f,.350f,2.06f}, // Van
    {2.05f,.90f,1.32f,.325f,1.62f}, // Taxi
    {2.05f,.90f,1.24f,.310f,1.41f}  // Sedan
};

enum class Nose : std::uint8_t { Plain, Grille, Bars };              // Between the headlamps.
enum class Optic : std::uint8_t { Slim, Round, Square, Stack, Bar }; // How the lamps are laid out.
enum class Rim : std::uint8_t { Five, Twin, Vane, Disc, Steel };
enum class Tail : std::uint8_t { Hatch, Boot, Doors, Bed, Box };     // What closes the rear.
enum class Bumper : std::uint8_t { Paint, Plastic, Chrome };
enum class Extra : std::uint8_t { None, Rails, Cab, Livery, Rack, Shuttle };

// One body of a street car. Heights and stations in meters, X forward from the middle of the wheelbase.
struct StreetBody {
    int style;
    float square;                       // How boxy the plan of the ends is.
    std::array<V2,6> front,rear;        // Height and setback of the end faces, from the floor to the top edge.
    std::array<V2,5> rail;              // Station and height of the top edge of the side, tail to nose.
    std::array<V2,4> hood;              // Center line of the lid ahead of the windshield, back to front.
    std::array<V2,3> deck;              // The same behind the rear window, tail to front.
    float sill,tuck,waist;              // Lower edge, how far it tucks in, and the height of the widest line.
    std::array<float,6> nose,flank,tail; // Heights of the seams: floor, duct below and above, bumper, lamp below and above.
    float middle;                       // Station where the cabin is widest.
    V2 screen,rearScreen;               // Station at the foot and at the head, on the center line.
    V2 house;                           // Half width of the cabin at the foot and at the head.
    std::array<V2,3> roof;              // Station and height of the roof on the center line, tail to nose.
    float crown,round;                  // Rise of the roof across, and how boxy the plan of the cabin is.
    std::array<float,4> posts;          // Side glass, as stations: rear end, door post, front end, and a second post or 0.
    V2 lamp,stop;                       // Inner edge and outer station of the lamps.
    Optic head,back;
    Nose face;
    V2 openings;                        // Half widths of the grille and of the duct below.
    Rim rim;
    Tail end;
    Bumper bumper;
    Extra extra;
    bool clad,twoTone;
    float plate;                        // Height of the rear plate.
    std::string_view name;              // On its lid.
};
std::span<const StreetBody> streetBodies();

// Without wheels and lit lamps. A vertex in clean enamel is white and holds its share of paint in U.
// Detail 0 is close, 1 is a parked car or one down the street, 2 is far away and 3 a speck. An open one shows the engine bay.
const Mesh& streetShell(int body,int detail,bool open=false);
const Mesh& streetLid(int body);
const Mesh& streetDriver(int body,int look); // One of four.
const Mesh& streetWheel(int body,int detail,bool failed=false);
// A point behind a lamp glass. U runs outward and V up, both from 0 to 1. Below 0, U reaches toward the center line.
struct StreetSocket {
    std::array<std::array<V3,3>,13> skin; // U from -1 to 1 in twelve steps. At -1 it is on the center line.
    V3 inward{};
    float height=0;
    V3 at(float u,float v,float depth) const;
};
struct StreetLamps {
    StreetSocket head,stop;
    V3 high{},highUp{},repeater{}; // The stop lamp on the rear window, half its height, and the blinker on the side.
    float highHalf=0;
    std::array<V3,2> plates{}; // The middle of the front and the rear one.
};
const StreetLamps& streetLamps(int body);
// The lit shapes behind one lamp glass on the side of Y. Grown a little they are the bowls around them.
void streetOptic(Geo g,const StreetSocket& socket,Optic kind,bool rear,float side,float grow,float depth,Mat m);
void streetBlinker(Geo g,const StreetSocket& socket,float side,float depth,Mat m);
} // namespace night

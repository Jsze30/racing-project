#pragma once
#include "NSWorld.h"
#include <span>
#include <vector>

// What a stunt park is made of. The same data carries the wheels, stops the bumpers and builds the meshes.
// Pieces stand on the ground and have one height at each point. The highest one carries a wheel, so they may overlap.
// Tracks are ribbons that a car can follow over its head: loops, corkscrews, pipes and wall rides.
// All positions are metres from the middle of the park, heights are above its floor.
namespace night {

// One point of a height profile. The slopes before and behind it may differ, which makes a crease.
// Two points at the same distance make a vertical face.
struct Knot {
    float d=0,z=0,in=0,out=0;
    constexpr Knot()=default;
    constexpr Knot(float at,float height):d(at),z(height){}
    constexpr Knot(float at,float height,float slope):d(at),z(height),in(slope),out(slope){}
    constexpr Knot(float at,float height,float before,float behind):d(at),z(height),in(before),out(behind){}
};
using Profile=std::vector<Knot>;
float profileHeight(const Profile& line,float d,float* slope=nullptr); // Constant beyond both ends.
// Joins two profiles, the second one starting where the first one ends.
Profile operator+(Profile a,const Profile& b);
// Straight pieces between points, with a crease at each of them.
Profile straight(std::initializer_list<V2> points);
// A circular transition from level up to a slope, or from that slope back to level. The radius is in metres.
Profile curveUp(float radius,float slope);
Profile curveOver(float radius,float slope);
Profile reversed(const Profile& line); // The same shape from the other side.
Profile lip(float length,float height,float slope); // A kicker with a steep back that can be ridden up as well.
Profile kicker(float length,float height,float slope); // Level at its toe, this steep at its lip.
Profile quarter(float radius,float slope,float deck); // A transition with a flat deck behind its coping.
Profile climb(float height,float slope,float radius); // From level to level, with both bends of this radius.

enum class Skin : std::uint8_t {Concrete, Timber, Steel, Painted, Container, Stairs, Asphalt};

struct ParkPiece {
    enum class Shape : std::uint8_t {
        Run, // A profile along +X from the origin, `width` wide. Its sides are vertical, or as `across` says.
        Ring // A profile over the distance out from the outline of the lobes. Within its first knot the height stays.
    };
    struct Lobe {V2 at{},core{}; float corner=0,yaw=0;}; // A rounded box. Without a core it is a circle.
    Shape shape=Shape::Run;
    V2 at{};
    float yaw=0;
    Profile line;
    float width=0;
    Profile across; // Height limit over the distance in from each long side, for hips and pyramids. Empty for walls.
    std::vector<Lobe> lobes;
    float blend=0;      // Rounds the hips between lobes.
    float sweep=Pi;     // Half of the angle that a ring covers, around +X. Pi is all of it.
    float fade=0;       // Metres over which an open ring falls to nothing at its two ends. Zero cuts it off.
    float base=0;       // What it stands on.
    float twist=0;      // Share by which its right side stands higher than the middle and its left side lower. Throws a car into a roll.
    float bore=0;       // Radius of a pipe that runs through a mound along X. Its mouths stay open.
    bool rim=false;     // The foot of the cage. Whatever goes on up from its upper end is drawn with that.
    Profile floor;      // What it stands on may climb along its width, from left to right.
    Skin skin=Skin::Concrete;
    std::uint32_t accent=0; // Color of its edges. Zero takes the park's own.
    std::string_view label{}; // Painted large on its flanks or its top.

    V2 local(V2 p) const {return rotate(p-at,-yaw);}
    V2 world(V2 p) const {return at+rotate(p,yaw);}
    float under(float y) const {return base+(floor.empty() ? 0.f : profileHeight(floor,y+.5f*width));}
    float tilt(float y) const {return 1+2*twist*y/std::max(.01f,width);}
    float outline(V2 local) const; // Distance out from the lobes.
    int nearest(V2 local) const; // The lobe that is closest.
    bool height(V2 p,float& z,V2* slope=nullptr) const; // Whether it covers this point, and how high.
    float reach() const; // No part of it lies farther than this from its origin.
};

// A vertical face that stops a car. Its solid side lies behind the normal.
struct ParkFace {V2 a,b; float low,high; V2 normal; int piece=-1;}; // A pipe mouth keeps its owning piece.

struct ParkTrack {
    std::vector<Frame> line; // A frame each `step` metres. X runs along, Y to the right and Z out of the surface.
    std::vector<float> curl; // Curvature across, 1/m. Positive bends both edges up, until the ribbon is a pipe.
    float half=8.5f;         // Along the surface, from the middle to each edge.
    float step=1;
    float foot=0;            // Side coordinate of the centreline. A wave has a flat apron to its left.
    float thickness=.44f;    // Metres from the riding surface to the underside.
    Skin skin=Skin::Asphalt;
    std::uint32_t accent=0;
    static constexpr float CurbHeight=.34f, CurbRun=6.f;
    bool walls=false;        // Curbs hold a car on it instead of letting it off at the sides.
    std::string_view label{};
    float length() const {return step*float(line.size()-1);}
    Frame middle(float s) const;
    Frame at(float s,float side) const; // On the surface.
    void alignAxles(Frame& axes,const Frame& on,float s,float side,float wheelbase) const;
    float curlAt(float s) const;
    bool near(V3 p,float reach) const;
    // The nearest point of the surface, if it lies within reach. Pass a guess of the station, or a negative one for none.
    bool find(V3 p,float& s,float& side,float reach=1.5f) const;
    V3 low{},high{}; // Bounds, set by the maker.
};
// Tracks start at a place on level ground and head for its yaw.
ParkTrack loopTrack(V2 at,float yaw,float radius,float shift,float half); // Leaves `shift` metres to the right of where it came in.
ParkTrack corkscrew(V2 at,float yaw,float length,float radius,float half,float turns=1); // Rolls to the right around a level axis.
ParkTrack pipe(std::span<const V3> path,float radius,float flare); // A full pipe along the path. Its mouths unroll to level ground.
ParkTrack wave(V2 at,float yaw,float length,float radius,float turn); // A tunnel that is open to the left and breaks over the car from the right. `at` is on its floor.
ParkTrack spiral(V2 middle,float yaw,float radius,float turns,float run,float height,float half,float bank); // Turns right round a tower on a banked climb and ends in the air. `yaw` is its first way.
ParkTrack wallRide(std::span<const V2> path,float half,float bank,float ease); // Banks in (radians, positive leans to the right) and out again.

// A hoop of light in the air. It touches nobody, and a jump through it pays.
struct ParkRing {V3 at; float radius; V2 way{1,0};};

struct ParkLayout {
    std::vector<ParkPiece> pieces;
    std::vector<ParkTrack> tracks;
    std::vector<ParkRing> rings;
    std::vector<ParkFace> faces; // Filled in by parkLayout.
    std::vector<std::vector<int>> index; // Pieces by square, filled in by parkLayout.
    void add(ParkPiece piece) {pieces.push_back(std::move(piece));}
    void add(ParkTrack track) {tracks.push_back(std::move(track));}
};
const ParkLayout& parkLayout(const StuntPark& park);

// The usual obstacles. `at` is the middle of the foot that a car meets first when it heads for `yaw`, or the middle of round ones.
ParkPiece runPiece(V2 at,float yaw,float width,Profile line,Skin skin=Skin::Concrete);
ParkPiece block(V2 middle,float yaw,V2 size,float height,Skin skin=Skin::Concrete);
ParkPiece barrelRamp(V2 at,float yaw,float way,std::uint32_t accent); // Rolls a car once around, to the right with a positive `way`.
ParkPiece hipped(ParkPiece piece,float slope,float height); // Slopes on both long sides instead of walls.
ParkPiece ledge(V2 middle,float yaw,V2 top,float height,float slope,Skin skin,std::uint32_t accent=0); // Flat on top with a slope on all four sides, so nobody is stopped by it.
Profile table(float up,float height,float slope,float top,float down); // Kicker, flat top and a landing with the slope `down`.
Profile box(float length,float height,float radius,float slope); // Flat on top, with curved faces that a short jump can still roll up.
Profile spine(float radius,float slope,float top); // Two transitions back to back.
Profile rollers(int count,float pitch,float height);
ParkPiece bowl(V2 at,std::vector<ParkPiece::Lobe> lobes,float radius,float slope,float deck,float outer); // Raised, so its deck is reached over a slope all round.
ParkPiece volcano(V2 at,float height,float slope,float top,float crater);
ParkPiece mound(V2 at,float height,float slope,float top); // A round hill, or a flat round table if its top is wide.
ParkPiece donut(V2 at,float radius,float height,float slope); // A round ridge with level ground inside.
ParkPiece berm(V2 middle,float yaw,float radius,float sweep,float width,float height); // A banked corner around `middle`.
Profile deckRamp(); // The way up to a deck over a street.
// The edge of a park, all the way round and open at the gate: the lower part of the bend that leads up into the cage. Adds its pieces.
void parkRim(ParkLayout& to,const StuntPark& park);
constexpr float RimAngle=.84f; // How steep it is where the cage goes on, in radians.
void breakwaterLayout(ParkLayout& to,const StuntPark& park);
void kilnLayout(ParkLayout& to,const StuntPark& park);

} // namespace night

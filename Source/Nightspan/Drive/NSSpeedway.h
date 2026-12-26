#pragma once
#include "NSWorld.h"

// Site plan of Sable Speedway, a flat island in the outer bay east of the Skyport. World metres, +x east, +y south.
// Everything is placed from the start line, so moving Start moves the whole island with its roads.
// The oval runs along x and is driven counter-clockwise as seen from above, always turning left. The front stretch
// lies on the south side and bows outward, so the main grandstand looks north over the infield to the city.
//
// Stations s count metres in the driving direction from the start line, and wrap after one lap.
// Offsets u count metres to the driver's right, so the outer wall and the grandstands have u>0 and the infield u<0.
namespace night::speedway {
inline constexpr V2 Start{3590,3940-SkyportShift};   // Middle of the start line, crossed heading east.
constexpr V2 from(float x,float y) {return Start+V2{x,y};}
inline constexpr V2 Low=from(-1150,-844), High=from(962,464); // Shoreline before its corners are cut.
inline constexpr float Paving=6;                     // Level of roads, pit lane and the inner edge of the oval.

struct Oval {
    static constexpr float halfWidth=10;
    // Turns 1-2 and 3-4, then the bow of the front stretch: radius of the middle lane, length of the easing at each end.
    static constexpr float radius=270,ease=260, bowRadius=820,bowEase=200, bow=13; // The bow bends 13 degrees each way.
    static constexpr float leg=170; // Straight between the bow and the first easing.
    // Cross slope of the upper half, rising to the right. The lower half rounds down into the level apron at Paving.
    static constexpr float turnSlope=.445f,bowSlope=.194f,straightSlope=.044f; // 24, 11 and 2.5 degrees.
    static constexpr float lead=100;     // It starts to rise this far before the bend does, and is level again as far behind it.
    static constexpr float foot=10; // The slope grows evenly from nothing this far inside the lower edge to all of it this far above.
};
inline bool onOval(const Course& course,const Hit& axis) {
    return course.closed() && axis.halfWidth==Oval::halfWidth;
}
float climb(float slope,float u);   // Height over the apron at an offset, for this slope of the upper half.
float incline(float slope,float u); // Cross slope at an offset.
float lap();                       // Length of one lap, about 3.77 km.
Hit oval(float s);                 // Middle of the track: p, tangent, bank, halfWidth, groundZ. The road field stays -1.
Hit nearest(V2 p);                 // The same for the closest station, with offset and distance filled in.
V3 trackside(float s,float u);     // Paving inside the walls, otherwise the finished ground: apron, verge and the bank behind the wall.
float curve(float s);              // Curvature of the middle lane, 1/m, never negative (always left).
bool cut(V2 p);                    // In the open trench of the tunnel road, where there is no ground at all.
float rise(V2 p);                  // Finished ground above Shelf. The infield is level at Paving, the land outside the oval at Shelf.

// Easings of the turns start and end here. Turns 1-2 cover TurnOne..TurnTwo, turns 3-4 the same stations before the line.
float turnOne();
float turnTwo();

// Walls. Offsets of the face that cars touch, heights above the paving at that face.
inline constexpr float OuterWall=10.35f, WallHeight=1.15f, WallDepth=.45f; // All around, no gaps. The catch fence stands on its top.
inline constexpr float Apron=Oval::halfWidth+Oval::foot; // Asphalt inside the yellow line reaches u=-Apron, where the ground is level.
inline constexpr float InnerWall=-27;      // Along the back stretch only, from turnTwo()+40 to JoinCircuit-190.
struct Reach {float from,to;};
// Pit lane. It leaves the oval at PitIn, runs parallel to it at Pit::center, and joins it again at PitOut.
struct Pit {
    static constexpr float center=-34,halfWidth=6;
    static constexpr float wall=-20;       // Pit wall, 1.1 m high and .4 m thick, faces both ways.
    static constexpr Reach walls{-270,180};// Stations covered by the pit wall.
    static constexpr Reach lane{-270,180}; // Stations where the lane is parallel. Paving runs from the wall to u=-41.
    static constexpr Reach boxes{-126,126};// Pit boxes between the wall and the lane, 5.6 m deep.
    static constexpr float boxPitch=14;
};
V3 pitLane(float s);                                      // Middle line of the whole lane, PitIn to PitOut.
inline constexpr float PitGate=-262;                      // Paddock Road meets the lane here.
inline constexpr float PitIn=-440, PitOut=312;            // Nodes on the oval, where the lanes fork.
inline constexpr float LeaveCircuit=PitOut;               // The infield circuit leaves the front stretch here,
inline constexpr float JoinCircuit=-1600;                 // and joins the back stretch here, before turn 3.

// The infield circuit is 12 m wide. Its own part runs from LeaveCircuit through these corners to JoinCircuit, then the
// lap goes on through turns 3 and 4 of the oval. It climbs over the hill in the infield.
struct Corner {V2 p; float radius;};
inline constexpr float CircuitHalfWidth=6;
inline constexpr std::array<Corner,14> Corners{{
    {from(365,-61.5f),260},{from(460,-104),34},{from(432,-250),62},   // Off the front stretch, hard left, then a fast right.
    {from(622,-350),19},{from(600,-390),19},                        // Hairpin.
    {from(470,-410),110},{from(380,-476),95},{from(285,-442),90},{from(195,-498),90},{from(110,-468),75}, // Esses over the hill.
    {from(38,-522),26},{from(8,-578),26},                        // Chicane.
    {from(-75,-608),160},{from(-180,-655.5229f),300}
}};
std::vector<V3> circuit(); // Middle line at the paving, from node to node.
struct Hill {static constexpr V2 center=from(280,-460); static constexpr float height=5.5f,top=15,foot=165;};
float infield(V2 p); // World level of the ground inside the oval.

// Mirror lakes follow the turns, 30 m inside the apron. The tunnel road comes up between the last two.
// The water stands level with the grass, over a bed that falls away softly from both banks.
struct Lake {Reach s; float width;};
inline constexpr std::array<Lake,3> Lakes{{{{730,1440},40},{{2240,2860},40},{{2905,3325},32}}};
inline constexpr float LakeBank=-46; // Offset of the bank toward the track.
float lakeWidth(float s);            // From that bank to the far one, zero where there is no lake.
float lakeDepth(V2 p);               // From the water down to the bed, zero ashore.

// The circuit with what lies beside it. Index 0 is the driver's left, 1 the right. Widths start at the paving's edge:
// kerb, then paved run-off, which begins under the kerb, then gravel.
struct Shoulder {
    V3 p;
    V2 side; // Unit vector to the driver's right.
    float s,bend; // Metres from the circuit's start, and curvature, positive to the right.
    std::array<float,2> kerb,runoff,gravel;
};
const std::vector<Shoulder>& shoulders();
float laneOffset(float s); // Offset of the pit lane's middle line.
// Dry grip of the ground beside the roads: paving, grass or gravel.
inline constexpr float TurfGrip=.82f, GravelGrip=.55f;
float grip(V2 p,bool* kerb=nullptr); // And whether it is a painted kerb of the circuit.

// Ground for the arena, as stations and offsets. City::landHeight and rise() give its level.
struct Band {Reach s,u;};
inline constexpr Band PitBuilding{{-130,130},{-42,-56}};   // Garages face the pit lane, back doors face the paddock.
inline constexpr Band PitApron{{-150,175},{-41,-72}};     // Paved under and behind the pit building, up to the paddock.
inline constexpr Band MainStand{{-300,300},{23,68}};       // The ground behind the front wall is a promenade 12 m wide.
inline constexpr Band TurnOneStand{{520,840},{30,58}};     // Behind the grass bank, which falls from the wall top to u=28.
inline constexpr Band TurnFourStand{{-840,-520},{30,58}};
inline constexpr Band BackStand{{1610,2150},{23,53}};      // Back stretch, seen from the city side.

// Paved areas: centre, half size.
struct Site {V2 center,half;};
inline constexpr Site Paddock{from(-30,-114),{190,38}};       // Trucks and motorhomes, behind the pit building.
inline constexpr Site Tower{from(-162,-68),{13,13}};          // Race control, at the pit entry end of the building.
inline constexpr V2 Hologram=from(-270,-330);              // Middle of the infield plaza, free for 60 m around, a street circles it.
inline constexpr std::array<Site,2> Parking{{{from(0,286),{440,104}},{from(-980,-540),{84,130}}}}; // South of the ring road, and inside the west gate.
// Paved ground for what stands around the track, from corner to corner. The sites on it are laid out by outskirtsLots.
constexpr Site between(V2 lo,V2 hi) {return {(lo+hi)*.5f,(hi-lo)*.5f};}
inline constexpr std::array<Site,9> Grounds{{
    between({2502,2829},{2696,2884}),between({2698,2944},{2776,3148}),between({2502,3148},{2776,3212}), // Beside the approach, north of the tunnel road.
    between({2502,3638},{3010,3667}),between({3010,3548},{3254,3667}),between({3926,3548},{4078,3667}), // Behind the stands.
    between({3150,3692},{4030,3738}),between({2502,3692},{3144,3737}),between({4036,3704},{4400,3900})}}; // South of Grandstand Road.
inline constexpr std::array<Site,2> Campgrounds{between({2946,3004},{3238,3196}),between({2946,3258},{3238,3386})}; // Fans live between the western lakes and the plaza.
// Lowered kerbs, just off the road: two for the big car park, one for the small one, and the paddock's from Paddock Road.
inline constexpr std::array<V2,4> Gates{from(-350,140),from(350,140),from(-1084,-536.5f),from(-264,-114)};
inline constexpr float GateWidth=14;

// Roads, built in NSSpeedway.cpp. Avenues are 16 m wide plus a 2.15 m walk on each side.
// Gantline Bridge: from Kiln Coast Road at LandFall south to the island, meeting the approach at its north end.
// Fairlead Causeway: from the Skyport's Perimeter Road east to the approach's south end.
// Speedway Approach: along WestRoad, joins both.
// Grandstand Road: from the approach along NorthRoad behind the back stretch, around turns 1 and 2 on a 432 m radius, and back along SouthRoad.
// Bowsprit Tunnel: from the approach along TunnelRoad, under the banking of turns 3 and 4, and up again before the plaza.
// Plaza Row: the street around the hologram, 75 m from its middle. Paddock Road runs from it due south to the pit lane.
inline constexpr float WestRoad=Start.x-1100, NorthRoad=Start.y-740, SouthRoad=Start.y+124, TunnelRoad=Start.y-330;
inline constexpr V2 LandFall{2650,2200};
inline constexpr Reach Portals{Start.x-882,Start.x-718}; // The tunnel's portals, by x. Open trenches lead down to both.
inline constexpr float TunnelEnd=Start.x-526, TunnelFloor=-1.4f, TunnelHalf=9; // Head of the infield trench, road level inside, half width of the trench.
} // namespace night::speedway

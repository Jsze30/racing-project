#pragma once
#include "NSMesh.h"

// The playground for boats: floating launch ramps, a slalom, a speed trap and the lit ways under the bridges.
namespace night {struct Boat; struct Sea;}
namespace night::bay {

// It starts Sunk below the water, so a hull glides on, and ends at the lip.
struct Ramp {V2 toe; float yaw,length,width,height;}; // Middle of the low edge, the way one jumps, metres, lip over the water.
inline constexpr float Sunk=.45f;
inline constexpr std::array<Ramp,5> Ramps{{
    {{-560,1752},-.5f*Pi,10,7,1.5f},   // Two in the west channel, just outside the dock.
    {{-560,1610},-.5f*Pi,15,8.5f,2.4f},
    {{-500,505},0,20,10,3.4f},         // Two eastbound across the middle basin.
    {{-20,505},0,27,12,4.8f},
    {{330,655},Pi,38,15,7.2f},         // The big one brings you back west.
}};
// Height and gradient of the ramp at a point, below -1000 where there is none.
float rampAt(V2 p,V2* slope=nullptr);
float overRamp(V2 p); // The same for the lens, which comes down gently behind the lip.

// Gates in the order they are taken, from the dock northwards. Red stands to the east as everywhere in the bay: to starboard, coming in from the sea.
struct Gate {V2 p; float half;}; // The buoys stand this far to the west and the east of p.
inline constexpr std::array<Gate,10> Slalom{{
    {{-662,1790},9},{{-638,1750},9},{{-662,1710},8.5f},{{-638,1670},8.5f},{{-662,1630},8},
    {{-638,1590},8},{{-662,1550},7.5f},{{-638,1510},7.5f},{{-662,1470},7},{{-638,1430},7}}};
struct Buoy {V2 p; bool red; float beat;}; // Beat shifts its flash.
// The way out of the dock, the four that have always stood in the west channel, and the gates. A hull knocks them aside.
inline constexpr auto Buoys=[] {
    std::array<Buoy,4+2*Slalom.size()> all{};
    std::size_t n=0;
    for (Buoy b:{Buoy{{-640,1952},true,0},{{-640,2004},false,0},{{-603,1949},true,.7f},{{-575,2004},false,.7f}}) all[n++]=b;
    for (std::size_t i=0;i<Slalom.size();++i) for (float side:{-1.f,1.f})
        all[n++]={Slalom[i].p+V2{side*Slalom[i].half,0},side>0,.25f*float(i)};
    return all;
}();
// Timed where a boat crosses the line between the two beacons, in the middle of 600 m of open water.
inline constexpr std::array<V2,2> SpeedTrap{{{-514,1500},{-470,1500}}};

// The openings one can take under the low decks: the middle of the water between two piers, the way through and half the clear width.
struct Channel {V2 p; float yaw,half,reach;}; // Reach is how far the marks stand before and behind the middle.
inline constexpr std::array<Channel,8> Channels{{
    {{-577.3f,1930},-.5f*Pi,16,9},     // Sluice Rise, from the dock to the west channel.
    {{-671,1330},-.5f*Pi,42,28},       // High Bridge, west and east of its pylon.
    {{-505,1334},-.5f*Pi,75,28},
    {{-512.5f,1099.5f},-.5f*Pi,18,9},  // The Last Ferry.
    {{-602.5f,1099.5f},-.5f*Pi,18,9},
    {{542,1350},-.5f*Pi,13.5f,16},     // Low Span.
    {{-61.5f,2237},-.5f*Pi,16,12},     // Gate Aqueduct.
    {{-97,748},-.5f*Pi,110,30},        // Sounding Bridge.
}};

void bayGeometry(Tile& out,const Cell& cell,int detail); // Also lays the solids out while mesh.layout is set.
void bayMotion(Mesh& out,const Sea& sea,const Boat& boat,V3 observer,double time,int detail); // Buoys ride the waves, flash and give way.
} // namespace night::bay

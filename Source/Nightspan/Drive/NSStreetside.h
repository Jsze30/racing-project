#pragma once
#include "NSMesh.h"

namespace night {

// The shop at the street, on the axes of its house. Room numbers are those of Geo::interior.
struct Shopfront {
    std::string_view name;
    int room;
    float half,shift,door,side; // Half its width, its middle on the house, its door from there and the hand it opens to.
    unsigned choice;
    bool inland,branded,closed;
};
Shopfront shopfront(const Lot& lot);
void streetsideLots(City& city); // Lays out the strip between the walks and the houses, after everything else stands.
void streetsideGeometry(Tile& out,const City& city,const Lot& lot,int detail);

void pallets(Geo g,unsigned seed,int detail);
struct Species {float height,crown,rise; RGB leaf; bool blossom;}; // Half the width of the crown, and half its height.
// The first two are hardy enough for the port, and only the last one blossoms.
inline constexpr std::array<Species,5> StreetTrees{{{6.4f,1.75f,1.75f,0x5f8f4e,false},{7.0f,1.15f,2.5f,0x4f7f52,false},{6.2f,1.65f,1.7f,0xb08a3a,false},{5.8f,1.8f,1.5f,0x7f9f5a,false},{5.2f,1.8f,1.35f,0xe9b7c4,true}}};
void streetTree(Geo g,const Species& kind,unsigned seed,int detail); // Young enough for a car to snap.

} // namespace night

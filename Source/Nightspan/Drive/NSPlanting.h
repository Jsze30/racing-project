#pragma once
#include "NSMesh.h"

// Trees of several kinds, and the lawns and low places along the harbor side of Tidemark Drive.
namespace night {

enum class Crown : std::uint8_t {Round,Column,Broad,Birch};
void parkTree(Geo g,float h,Rng rng,int detail,RGB leaf,bool flowering,Crown form); // Like broadleaf, which is a round one.

void promenadeLots(const OpenLand& land);
void promenadeGeometry(Tile& out,const City& city,const Cell& cell,int detail); // The walk and the rail at the water.
bool gradedDistrict(const Cell& cell); // Its ground climbs, folded on a grid of 8 m.
void openGroundGeometry(Tile& out,const City& city,const Cell& cell,int detail); // What grows and lies on the free land between the houses.
void promenadeLot(Tile& out,const City& city,const Lot& lot,int detail);

} // namespace night

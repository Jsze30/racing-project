#pragma once
#include "NSMesh.h"

// What moves at West Quay Dock: the boats on their lines, the people, the launches out in the bay, gulls and flags. Place and
// clock alone say where everything is.
namespace night {
// What somebody has in both hands. Push and Hold leave them empty, .35 m ahead and 1.11 m up, for what the caller draws there.
struct Duty {enum Task {Idle,Catch,Returns,Linen,Case,Gauge,Ticket,Nap,Push,Hold};};
// One of the street's people on a deck of their own, on their feet or on a seat of that height. With a run they walk to and
// fro along Y, the origin in the middle. Returns where they are in g.
Frame deckhand(Geo g,Duty::Task task,float run,float seat,unsigned seed,double time,int lod);

namespace dock {
void dockMotion(Mesh& out,const City& city,const Sea& sea,V3 observer,double time,int detail,float daylight);
void moorings(Mesh& out,const Sea& sea,V3 observer,double time,int detail); // The part of NSDock.cpp: boats and fingers afloat.
inline constexpr V2 Bench{-2.5f,493.6f},Flue{-25,506}; // On the quay with its back to the lane, and over the kitchen of the boathouse.
void gull(Geo g); // At rest, its beak at +X.
// Where a hull of this length and half beam lies now that rests in this frame of the world: on the water under both ends and
// both sides, with a slow roll of its own. Share goes to 0 where nothing should move, turn tells neighbors apart.
Frame afloat(const Frame& rest,float length,float half,const Sea& sea,double time,float turn,float share);
void launchSolids(V3 near,double time,std::vector<std::pair<Footprint,V3>>& out); // Adds the launches close by, as ferrySolids does.
} // namespace dock
} // namespace night

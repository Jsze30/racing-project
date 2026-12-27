#pragma once
#include "NSOutboard.h"
#include "NSPanels.h"
#include <initializer_list>

// Hull lines, houses and deck gear shared by the larger boats. Everything made in halves is the starboard half.
namespace night::ship {

constexpr Mat Alu=steel(0xb4babd,.42f), Teak{0xa07a50,.70f}, Caulk{0x241c16,.85f}, Red{0x6a2320,.72f}, White{0xe9ebe8,.38f},
              Grip{0x4a4f52,.90f}, Tyre=rubber(0x1a1b1d), Bronze=steel(0xa98545,.35f), Rope{0xc9bb95,.92f}, Orange{0xe2571e,.55f},
              Leather{0x3a2b22,.62f}, Panel{0xc9cbc6,.70f}, Ceiling{0xdadbd6,.80f}, Floor{0x3b3f42,.85f},
              Saloon{0xffc98a,.22f,.05f,.75f}; // A window with somebody at home behind it.
constexpr Mat Port=lit(0xff3424,4), Starboard=lit(0x3cf08c,4), Masthead=lit(0xfff0d0,4);

// A smooth line through its knots, stern first. The lines of one hull share their stations.
struct Line {
    std::vector<V3> knots;
    V3 operator()(float u) const;
};

// A patch that looks out of the starboard half, with U forward and V from the keel over the rail to the middle of the deck.
template<class P>
void loft(Geo g,Mat m,int nu,int nv,const P& p) {patch(g,m,nu,nv,p,true);}

struct Coat {float top; Mat m;}; // Up to this height.
// A hull with a chine. T runs from the keel at 0 over the chine at 1 to the rail at 2.
struct Lines {
    Line keel,chine,rail;
    float belly=0,flare=0; // How far the sides swell aft and hollow out under the bow, in metres.
    V3 point(float u,float t) const;
    float level(float u,float z) const; // T at a height.
    float station(float x,float z) const; // U where the side has this length and height.
    V3 side(float x,float z) const {const float u=station(x,z); return point(u,level(u,z));}
    V3 inside(V3 rim,float z,float inset) const { // Behind the plating, below a point of the rail. The stem rakes aft under it.
        const V3 p=side(rim.x,z);
        return {p.x<rim.x-.01f ? p.x-.5f*inset : rim.x,std::max(0.f,std::min(rim.y,p.y)-inset),z};
    }
};
void shell(Geo half,const Lines& h,std::initializer_list<Coat> coats,int nu,int nv); // Bottom, sides, transom and stem.
// The cap of the bulwark, its inside and the deck between two stations. The deck stands at level(u).
template<class Level>
void decking(Geo half,const Lines& h,float u0,float u1,float inset,Mat cap,Mat inner,Mat deck,int nu,Level level) {
    const auto rim=[&](float u) {return h.rail(lerp(u0,u1,u));};
    const auto in=[&](float u) {const V3 p=rim(u); return V3{p.x,std::max(0.f,p.y-inset),p.z};};
    const auto foot=[&](float u,float v) {const V3 p=in(u); return h.inside(rim(u),lerp(p.z,level(lerp(u0,u1,u)),v),inset);};
    loft(half,cap,nu,1,[&](float u,float v) {return lerp(rim(u),in(u),v);});
    loft(half,inner,nu,nu>8 ? 3 : 2,foot);
    loft(half,deck,nu,1,[&](float u,float v) {const V3 p=foot(u,1); return V3{p.x,p.y*(1-v),p.z};});
}
void stern(Geo half,const Lines& h,float u,float level,float inset,Mat cap,Mat inner); // The bulwark across the transom. The decking starts at U.
// A patch on the side of a hull with corners in length and height, seen from outside: aft low, fore low, fore high, aft high.
void decal(Geo half,const Lines& h,Mat m,V2 a,V2 b,V2 c,V2 d,int nu,int nv,float lift=.010f);
void fender(Geo half,const Lines& h,float u0,float u1,float below,float radius,Mat m,int nu,int around); // A roll along the rail.
void nameHull(Geo g,const Lines& h,float x,float z,std::string_view name,float height,Mat m,float lift=.018f); // On both sides, centred there.

// Closed bodies. A profile of length and height drawn out from y0 to y1, and a half plan from the middle of the front
// over starboard to the middle of the back that changes from its foot to its eave.
void extrude(Geo g,std::initializer_list<V2> profile,float y0,float y1,Mat m);
void prism(Geo half,std::span<const V3> foot,std::span<const V3> eave,Mat side,Mat top,Mat under);
void slab(Geo half,std::span<const V3> plan,float thick,Mat side,Mat top,Mat under);
void block(Geo g,V3 center,V3 size,float bevel,Mat m);
void bore(Geo g,V3 a,V3 b,float r0,float r1,Mat m,int sides); // The inside of an open pipe.

// A wall with windows. From A to B along its foot and up to C over B, as a half plan runs, it looks outward. Panes are
// shares of its length, the row is a share of its height. Up close they are open holes with glass one looks through,
// which takes its darkness from the shelter of PANE.
struct Wall {V3 a,b,c,d;};
void wall(Geo g,const Wall& w,std::span<const V2> panes,V2 row,Mat skin,Mat inside,int detail,float thick=.07f,Mat pane=glass(0x16242e,.35f));
struct Side {std::vector<V2> panes; V2 row{.4f,.88f};};
// Walls around a half plan, one entry of sides for each.
void house(Geo half,std::span<const V3> foot,std::span<const V3> eave,std::span<const Side> sides,Mat skin,Mat inside,int detail,float thick=.07f,Mat pane=glass(0x16242e,.35f));

// Deck gear. Everything stands on p.
void rail(Geo g,std::span<const V3> way,float height,int wires,float spacing,Mat m,int detail,float radius=.019f);
void tyreFender(Geo g,V3 p,V3 out,float radius,int detail);
void lifeRing(Geo g,V3 p,V3 out,int detail);
void raft(Geo g,V3 p,float yaw,int detail); // In its cradle, 1.1 m long.
void bitts(Geo g,V3 p,float yaw,float size,int detail);
void cleat(Geo g,V3 p,float yaw,int detail);
void coil(Geo g,V3 p,float radius,int detail);
void winch(Geo g,V3 p,float radius,float width,Mat frame,Mat line,int detail); // Its drum lies across.
void anchor(Geo g,V3 p,V3 out,float size,int detail); // In its pocket on the bow.
void ladder(Geo g,V3 foot,V3 top,V3 out,Mat m,int detail);
void stairs(Geo g,V3 foot,V3 top,float width,Mat tread,Mat side,int detail);
void hatch(Geo g,V3 p,V2 size,Mat m,int detail,float yaw=0);
void vent(Geo g,V3 p,float height,Mat m,int detail); // A cowl that looks ahead.
void louvre(Geo g,V3 p,V3 out,V2 size,int slats,Mat frame);
void door(Geo g,V3 foot,V3 out,V2 size,Mat m,int detail);
void porthole(Geo g,V3 p,V3 out,float radius,int detail,bool lights=true);
void whip(Geo g,V3 p,float height,int detail);
void dome(Geo g,V3 p,float radius,Mat m,int detail); // Of a satellite dish or a closed radar.
void floodlight(Geo g,V3 p,V3 out,int detail);
void searchlight(Geo g,V3 p,int detail);
void horns(Geo g,V3 p,int detail);
void sideLights(Geo g,V3 starboard,int detail); // Green here and red over there.
void lamp(Geo g,V3 p,Mat m,int detail,float radius=.06f);
void flag(Geo g,V3 foot,float height,V2 size,Mat m,int detail);

// Inside a wheelhouse.
void console(Geo g,V3 p,float width,int screens,Mat body,int detail,float throttles=.34f); // P is on the floor under its aft edge.
void chair(Geo g,V3 p,Mat cloth,int detail);
void screen(Geo face,V2 size,int kind); // Radar, chart or engines, seen from +X.

// Moving parts.
void helmsman(Watercraft& out,V3 at,int detail,bool seated=false); // On his feet or his seat, .06 m behind his eyes. The wheel is .52 m ahead of him.
void helmWheel(Watercraft& out,V3 pivot,float radius,Mat rim,int detail);
void radar(Watercraft& out,V3 foot,float width,Mat m,int detail);
void propeller(Watercraft& out,V3 pivot,float radius,int blades,float side,Mat m,int detail,Watercraft::Moves how=Watercraft::Moves::Screw,float chord=.62f);
void rudder(Watercraft& out,V3 pivot,float chord,float depth,Mat m,float side=0);
void jet(Watercraft& out,V3 mouth,float radius,float side,int detail); // A nozzle and its bucket that steer.

} // namespace night::ship

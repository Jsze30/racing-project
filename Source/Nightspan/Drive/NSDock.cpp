#include "NSBayCourse.h"
#include "NSBoat.h"
#include "NSDockLife.h"
#include "NSSea.h"
#include "NSWestside.h"
#include <atomic>
#include <mutex>

// The marina south of the yacht harbour, in front of the park: two timber piers around a basin, the berth where boats are
// taken over, and the boathouse, the shed with its slipway and the working quay behind them. Everything is laid out in Site.
namespace night::dock {
namespace {

constexpr Mat Planks{0xa7835c,.7f},PlanksDark{0x8d6d4c,.74f},Timber{0x5b4a3a,.82f},Tar{0x2c2a28,.8f};
constexpr Mat White{0xeceeea,.4f,.04f,.1f},Pearl{0xdfe3e4,.4f,.06f,.05f},Zinc{0x8d9aa2,.42f,.58f,0,Surface::Metal};
constexpr Mat Slate=steel(0x35424d,.45f),Stone{0x8f908a,.72f,0,0,Surface::Concrete},WetStone{0x46544f,.4f,0,0,Surface::Concrete};
constexpr Mat Rope{0xc4b48c,.85f},RedPaint{0xb5281f,.4f,.05f,.05f},GreenPaint{0x1b7a4c,.4f,.05f,.05f},Buoyant{0xe8701f,.6f,0,.12f};
constexpr Mat Crane{0xe0a02a,.42f,.12f,.05f};
constexpr Mat Warm=lit(0xffc27a,2.6f),Cyan=lit(0x62dcff,2.6f),RedLamp=lit(0xff3828,6);
constexpr float DeckTop=1.5f,Afloat=.6f;             // Of the piers on their piles, and of what floats.
constexpr float NorthPier=410,SouthPier=524,Reach=98; // Their middle lines, and how far they run out.
constexpr float Walkway=488.6f,Slip=545;

bool owns(const Cell& cell,V2 p) {return cellCoord(p.x)==cell.x && cellCoord(p.y)==cell.y;}

struct Look {
    Tile& out;
    int detail;
    bool draws() const {return !out.mesh.layout;}
    void lamp(Geo g,V3 p,float radius,float power,RGB color=0xffd3a0) const {
        if (draws() && detail<2) out.lights.push_back({g.frame.point(p),color,radius,power,-Up,68});
    }
};

// What stands in the water reaches a metre below the surface, so that no wave lifts a hull over it.
bool wet(Geo g,V2 size,float top,V2 at={}) {return g.fixture(size,top+1,{at,-1});}

void rope(Geo g,V3 a,V3 b,float slack,int detail) {
    if (detail) return;
    V3 last=a;
    for (int i=1;i<=4;++i) {
        const float t=float(i)/4;
        const V3 p=lerp(a,b,t)-Up*(4*slack*t*(1-t));
        g.beam(last,p,.045f,.045f,Rope);
        last=p;
    }
}

void cleat(Geo g,V3 p) {
    g.box(p+Up*.05f,{.12f,.1f,.1f},Zinc);
    g.box(p+Up*.13f,{.36f,.07f,.06f},Zinc);
}

void lifebuoy(Geo g,V3 p,V3 axis,int detail) {
    if (detail) return;
    g.torus(p,axis,.29f,.075f,Buoyant,14,6);
}

// Boards across the way one walks, with a dark joint between them close by.
void boards(Geo g,V2 a,V2 b,float z,int detail) {
    const float length=b.x-a.x;
    const int n=detail==0 ? std::max(1,int(length/.62f)) : detail==1 ? std::max(1,int(length/5)) : 1;
    Rng rng{siteSeed(g.frame.point({a,0}).xy())};
    for (int i=0;i<n;++i) {
        const float x=a.x+length*float(i)/float(n),y=a.x+length*float(i+1)/float(n)-(detail ? 0.f : .035f);
        const Mat m{mixColor(PlanksDark.color,Planks.color,rng.value()),.72f};
        g.quad({x,a.y,z},{y,a.y,z},{y,b.y,z},{x,b.y,z},m,{.2f,1});
    }
}

// A deck afloat or on piles: boards on top, dark beams around it.
void deck(Geo g,V2 a,V2 b,float top,float depth,int detail) {
    boards(g,a,b,top,detail);
    const V2 mid=(a+b)*.5f,size=b-a;
    const float z=top-(detail ? .05f : .02f)-depth*.5f;
    g.box({mid,z},{size.x,size.y,depth},detail==2 ? PlanksDark : Tar);
    if (detail==2) return;
    for (float y:{a.y+.09f,b.y-.09f}) g.box({mid.x,y,top+.05f},{size.x,.16f,.12f},Timber);
}

void post(Geo g,V3 p,float height,Mat light,int detail) { // A low lamp at the edge of a deck.
    if (detail==2) return;
    g.box(p+Up*(.5f*height),{.13f,.13f,height},Slate);
    g.box(p+Up*(height+.08f),{.19f,.19f,.16f},light);
    if (!detail) lightPool(g.local(p),1.9f,light.color,.34f,8);
}

void pile(Geo g,V2 p,float top,int detail) {
    if (detail==2) return;
    g.tube({p,-1.4f},{p,top},.2f,Timber,detail ? 4 : 8,false);
    if (detail) return;
    g.tube({p,-.5f},{p,.45f},.215f,{0x2e4038,.6f},8,false);
    g.cone({p,top},{p,top+.2f},.23f,.02f,White,8);
}

void lampMast(Geo g,Look look,float height,int detail) { // Over the piers. Two arms along X.
    g.cone({},Up*height,.1f,.06f,Slate,detail ? 4 : 7,false);
    for (float s:{-1.f,1.f}) {
        g.beam({0,0,height-.1f},{s*.9f,0,height},.06f,.06f,Slate);
        g.box({s*.9f,0,height-.06f},{.6f,.24f,.08f},Slate);
        g.box({s*.9f,0,height-.13f},{.5f,.18f,.05f},lit(0xffd3a0,6));
    }
    if (detail<2) lightPool(g,6.5f,0xffc98c,.42f,detail ? 8 : 14);
    look.lamp(g,{0,0,height-.3f},26,11000);
}

// ---- Boats

// The big ones lie alongside: the Sable Star on the quiet side, the working boats next to the yard. No wave in here moves them.
struct Ship {Vessel vessel; int livery; V2 at;};
const std::array<Ship,3>& ships() {
    using enum Vessel;
    static const std::array<Ship,3> all{{
        {SableStar,0,{56,NorthPier-1.7f-.9f-hullOf(SableStar).halfBeam}},
        {Rimehook,0,{20.5f,SouthPier+1.7f+.7f+hullOf(Rimehook).halfBeam}},
        {Damen,0,{58,SouthPier+1.7f+.8f+hullOf(Damen).halfBeam}}}};
    return all;
}
bool turning(Vessel vessel) {return std::any_of(ships().begin(),ships().end(),[&](const Ship& s) {return s.vessel==vessel;});}

float freeboard(const Hull& h) {return std::max(.5f,std::min(.35f*h.height,.11f*(h.bow+h.stern)));}

void solid(Geo g,const Hull& h) {
    // The bow narrows, so two boxes follow the outline.
    const float aft=h.stern+.45f*h.bow;
    const bool rigged=h.drive==Drive::Sail;
    const float top=rigged ? freeboard(h)+1 : std::min(h.height,.42f*(h.bow+h.stern));
    wet(g,{aft,2*h.halfBeam},top,{.5f*aft-h.stern,0});
    wet(g,{.5f*h.bow,1.1f*h.halfBeam},top,{.7f*h.bow,0});
    if (rigged) wet(g,{.5f,.5f},h.height,{.1f*h.bow,0});
}

void moored(Geo g,Vessel vessel,int livery,int detail) {
    const Hull& h=hullOf(vessel);
    if (g.mesh.layout) return solid(g,h);
    if (detail==2 && h.bow+h.stern<9) {
        // From across the bay a small one is a bright chip on the water.
        g.box({0,0,.35f*h.height},{h.bow+h.stern-.5f,1.7f*h.halfBeam,.7f*h.height},lacquer(boatColor(vessel,livery)));
        return;
    }
    const Watercraft craft=watercraft(vessel,livery,std::min(2,detail+1));
    g.mesh.append(craft.body,g.frame);
    Boat still;
    still.vessel=vessel;
    for (const auto& part:craft.parts) {
        if (part.how==Watercraft::Moves::Crew) continue; // Nobody steers at the pier.
        if (detail<2 && turning(vessel) && part.how==Watercraft::Moves::Radar) continue; // Drawn by moorings.
        g.mesh.append(part.mesh,g.frame.compose(partFrame(part,still,0)));
    }
}

// Fingers out from a pier with a boat on either side of each, all afloat. The solids and the view from afar show them at rest,
// close by moorings lets them ride on the waves. Frames are of the world. +Y of a finger points away from its pier.
struct Finger {Frame at; bool warm=false;};
struct Moored {
    Frame at;
    int craft=0,livery=0;   // A craft below zero is one of the yachts of the harbour.
    Rng rng{0};             // Of that yacht.
    int finger=-1;          // None for the one at the fuel pontoon.
    float side=0,reach=0;   // Of the finger she lies on, and how far along it her middle is.
    float length=0,half=0;
};
struct Basin {std::vector<Finger> fingers; std::vector<Moored> boats;};

struct Slot {int craft; int livery;}; // 99 is an empty berth.
constexpr int Yacht=-1,Empty=99;

const Basin& basin() {
    static const Basin all=[] {
        using enum Vessel;
        constexpr std::array<Slot,14> north{{{int(Whaler),1},{Yacht,0},{Yacht,1},{int(Riva),0},{int(Response),0},{Yacht,2},{Yacht,0},{int(Zodiac),2},
            {int(Constable),0},{Yacht,1},{Yacht,2},{int(MasterCraft),3},{Yacht,1},{Empty,0}}};
        constexpr std::array<Slot,12> south{{{int(Gondola),0},{Yacht,1},{int(Riva),4},{int(Cigarette),0},{Yacht,0},{int(Ember),0},{int(Mystic),0},{Yacht,2},
            {int(MasterCraft),0},{int(Selkie),0},{int(Whaler),0},{Yacht,1}}};
        Basin made;
        const auto berths=[&](std::span<const Slot> slots,V2 first,float yaw,bool crowded) {
            for (std::size_t i=0;i<slots.size();++i) {
                const float side=i%2 ? 1.f : -1.f;
                const Frame finger=Site.compose(pose({first.x+11.6f*float(i/2),first.y,0},0)).compose(pose({},yaw));
                if (i%2==0) made.fingers.push_back({finger,i%4!=0});
                const Slot& slot=slots[i];
                if (slot.craft==Empty) continue;
                Moored boat{.craft=slot.craft,.livery=slot.livery,.finger=int(made.fingers.size())-1,.side=side};
                const float bow=(slot.livery+int(i%2))%3 ? 1.f : -1.f; // Some back in.
                float gap;
                if (slot.craft==Yacht) {
                    Rng rng{siteSeed(finger.point({0,side,0}).xy())+unsigned(i%2)};
                    // The harbour's yachts are up to 15 m long. Under the viaduct only the shorter ones fit.
                    for (int k=0;k<12;++k) {Rng peek=rng; if (peek.range(7,15)<(crowded ? 10.f : 12.5f)) break; rng.next();}
                    boat.rng=rng;
                    boat.length=rng.range(7,15);
                    boat.half=.5f*boat.length*rng.range(.26f,.32f);
                    gap=.7f;
                    boat.reach=gap+.5f*boat.length;
                } else {
                    const Hull& h=hullOf(Vessel(slot.craft));
                    boat.length=h.bow+h.stern;
                    boat.half=h.halfBeam;
                    gap=.8f;
                    boat.reach=gap+(bow>0 ? h.stern : h.bow);
                }
                boat.at=finger.compose(pose({side*(.95f+boat.half),boat.reach,0},bow*.5f*Pi));
                made.boats.push_back(boat);
            }
        };
        berths(north,{15,NorthPier+1.9f},0,true);
        berths(south,{18,SouthPier-1.9f},Pi,false);
        const Hull& patrol=hullOf(Constable);
        made.boats.push_back({.at=Site.compose(pose({98,509,0},0)),.craft=int(Constable),.livery=3,.length=patrol.bow+patrol.stern,.half=patrol.halfBeam});
        return made;
    }();
    return all;
}

void finger(Geo g,bool warm,int detail) {
    deck(g.local({0,-.2f,0},.5f*Pi),{0,-.55f},{9.6f,.55f},Afloat,.45f,detail);
    if (!detail) for (float y:{2.2f,7.6f}) for (float s:{-.42f,.42f}) cleat(g,{s,y,Afloat});
    // Water and power for the boats on both sides.
    if (detail==2) return;
    g.box({0,.5f,Afloat+.5f},{.24f,.24f,1},White);
    g.box({0,.5f,Afloat+1.06f},{.28f,.28f,.14f},warm ? Warm : Cyan);
}

void moored(Geo g,const Moored& boat,int detail) {
    if (boat.craft==Yacht) yacht(g,boat.rng,detail);
    else moored(g,Vessel(boat.craft),boat.livery,detail);
}

// Built once by whoever makes the first tile that leaves them out, never while a picture waits for them.
struct Fleet {
    std::vector<std::array<Mesh,3>> fingers,boats; // In the order of basin.
    struct Dish {Frame ship; Watercraft::Part part;};
    std::vector<Dish> dishes;
};
std::atomic<const Fleet*> launched{nullptr};
void launch() {
    static std::once_flag made;
    std::call_once(made,[] {
        static Fleet all;
        for (const Finger& f:basin().fingers) for (std::size_t d=0;auto& mesh:all.fingers.emplace_back()) finger({mesh},f.warm,int(d++));
        for (const Moored& boat:basin().boats) for (std::size_t d=0;auto& mesh:all.boats.emplace_back()) {
            Geo g{mesh};
            moored(g,boat,int(d));
            if (d++ || boat.finger<0) continue;
            // Fenders over the rail on the side of the finger.
            const float out=boat.side*dot(boat.at.y,basin().fingers[std::size_t(boat.finger)].at.x)>0 ? -1.f : 1.f;
            for (float x:{-.16f,.14f}) {
                const V3 p{x*boat.length,out*(boat.half+.13f),.42f};
                g.ellipsoid(p,{.13f,.13f,.34f},x<0 ? White : Mat{0x24507a,.5f},7,5);
                g.beam(p+Up*.3f,p+V3{0,-out*.16f,.7f},.025f,.025f,Rope);
            }
        }
        for (const Ship& ship:ships()) for (auto& part:watercraft(ship.vessel,ship.livery,1).parts)
            if (part.how==Watercraft::Moves::Radar) all.dishes.push_back({Site.compose(pose({ship.at,0},0)),std::move(part)});
        launched.store(&all,std::memory_order_release);
    });
}

// ---- Piers. The origin is on the coping, X runs out to sea.

void pier(Geo g,const Look& look,bool red,std::string_view name) {
    const int detail=look.detail;
    constexpr float from=14,half=1.7f;
    if (g.mesh.layout) {
        wet(g,{Reach-from,2*half},DeckTop,{.5f*(Reach+from),0});
        wet(g,{from,2.4f},3,{.5f*from,0}); // Below the way down.
        wet(g,{8,8},DeckTop,{Reach+4,0});
        wet(g,{2.6f,2.6f},DeckTop+8.4f,{Reach+4.6f,0});
        return;
    }
    deck(g,{from,-half},{Reach,half},DeckTop,.34f,detail);
    deck(g,{Reach,-4},{Reach+8,4},DeckTop,.34f,detail);
    // The way down from the quay, with handrails.
    const V3 high{-.7f,0,Shelf+.2f},low{from+.3f,0,DeckTop+.05f};
    g.beam(high,low,2.3f,.16f,Zinc);
    for (float s:{-1.f,1.f}) {
        const V3 side{0,s*1.1f,0};
        g.beam(high+side+Up*1.05f,low+side+Up*1.05f,.07f,.07f,White);
        if (detail==2) continue;
        g.beam(high+side+Up*.55f,low+side+Up*.55f,.05f,.05f,White);
        for (int i=0;i<=(detail ? 4 : 8);++i) {
            const V3 p=lerp(high,low,float(i)/(detail ? 4.f : 8.f))+side;
            g.beam(p,p+Up*1.05f,.05f,.05f,White);
        }
    }
    const int bays=detail ? 6 : 12;
    for (int i=0;i<=bays;++i) for (float s:{-1.f,1.f}) {
        const float x=lerp(from+.6f,Reach-.6f,float(i)/float(bays));
        pile(g,{x,s*(half+.02f)},DeckTop+(i%3==0 ? 1.1f : .28f),detail);
        if (!detail && i%3==1) lifebuoy(g,{x+1.4f,s*(half+.1f),DeckTop-.1f},{0,1,0},detail);
        if (!detail && i<bays) g.beam({x,s*half,.2f},{x+6.6f,s*half,DeckTop-.35f},.12f,.12f,Timber);
    }
    for (int i=0;i<8;++i) post(g,{from+4+10.4f*float(i),(i%2 ? 1.f : -1.f)*(half-.28f),DeckTop},.72f,i%3==2 ? Cyan : Warm,detail);
    for (float x:{30.f,58.f,86.f}) lampMast(g.local({x,-half+.25f,DeckTop}),look,5.4f,detail);
    // The head carries the light of the entrance.
    Geo head=g.local({Reach+4.6f,0,DeckTop});
    const Mat paint=red ? RedPaint : GreenPaint;
    const int sides=detail==2 ? 6 : detail ? 8 : 16;
    head.tube({},Up*.5f,1.3f,Stone,sides);
    for (int i=0;i<4;++i) head.cone(Up*(.5f+1.35f*float(i)),Up*(.5f+1.35f*float(i+1)),1.f-.09f*float(i),1.f-.09f*float(i+1),i%2 ? White : paint,sides,false);
    head.tube(Up*5.9f,Up*6.1f,1.05f,Slate,sides);
    head.tube(Up*6.1f,Up*7.1f,.46f,lit(red ? 0xff3828 : 0x3df09a,2.4f),sides); // Its flash is in NSDockLife.cpp.
    head.cone(Up*7.1f,Up*7.75f,.72f,.05f,paint,sides);
    if (detail<2) lightPool(head,5,red ? 0xff3828 : 0x3df09a,.5f,12);
    if (!detail) {
        for (int i=0;i<8;++i) {
            const V2 d=dir(float(i)*Tau/8)*.98f,e=dir(float(i+1)*Tau/8)*.98f;
            head.beam({d,6.1f},{d,6.75f},.04f,.04f,White);
            head.beam({d,6.75f},{e,6.75f},.04f,.04f,White);
        }
        head.box({-1.02f,0,1.25f},{.1f,.75f,1.6f},Slate);
        for (float s:{-1.f,1.f}) {
            for (float x:{Reach+1.f,Reach+7.4f}) {
                g.tube({x,s*3.4f,DeckTop},{x,s*3.4f,DeckTop+.5f},.17f,Slate,8);
                g.tube({x-.28f,s*3.4f,DeckTop+.42f},{x+.28f,s*3.4f,DeckTop+.42f},.08f,Slate,6);
            }
            for (float x:{Reach+2.4f,Reach+4.f,Reach+5.6f}) g.torus({x,s*4.1f,.8f},{0,1,0},.42f,.16f,rubber(),12,6);
        }
    }
    // A board at the top says which one it is.
    if (detail==2) return;
    Geo board=g.local({-1.1f,2.1f,Shelf});
    for (float y:{-.9f,.9f}) board.box({0,y,1.1f},{.12f,.12f,2.2f},Timber);
    board.box({0,0,1.75f},{.12f,2.5f,.7f},Slate);
    board.text({-.08f,0,1.75f},{0,1,0},Up,name,.42f,Warm,.62f);
}

// ---- The berth, with a stone stair and a gangway down from the quay

void landing(Geo g,const Look& look) { // On the coping at the foot of the berth. Y runs south.
    const int detail=look.detail;
    constexpr float y=Walkway-Berth.y,near=y-1.3f,far=y+1.3f,end=62,bridge=19;
    constexpr float foot=y-1.6f,top=y+12; // The stair runs along the wall and arrives at its southern end.
    if (g.mesh.layout) {
        wet(g,{bridge-3,2.6f},3.2f,{.5f*(bridge+3),y});
        wet(g,{end-bridge,2.6f},Afloat,{.5f*(end+bridge),y});
        wet(g,{2.6f,8},3,{1.3f,foot+4});
        wet(g,{2.6f,top-foot-8},Shelf-.3f,{1.3f,.5f*(top+foot+8)});
        for (float x:{24.f,43.f,61.5f}) wet(g,{.5f,.5f},2.8f,{x,far+.25f});
        return;
    }
    // Cut stone, 17 steps and a landing just over the water.
    constexpr int steps=17;
    constexpr float rest=y+3.2f,low=.72f;
    g.box({1.3f,.5f*(foot+rest),.5f*(low-1.4f)},{2.6f,rest-foot,low+1.4f},Stone);
    if (detail==2) {
        g.quad({0,rest,low},{2.6f,rest,low},{2.6f,top,Shelf},{0,top,Shelf},Stone);
        g.quad({2.6f,rest,-1},{2.6f,top,-1},{2.6f,top,Shelf},{2.6f,rest,low},Stone);
    } else for (int i=0;i<steps;++i) {
        const float a=lerp(rest,top,float(i)/steps),b=lerp(rest,top,float(i+1)/steps),z=lerp(low,Shelf,float(i+1)/steps);
        g.box({1.3f,.5f*(a+b),.5f*(z-1.2f)},{2.6f,b-a,z+1.2f},i%2 ? Stone : Mat{0x9a9a92,.7f,0,0,Surface::Concrete});
        if (!detail) g.box({1.3f,a+.04f,z+.012f},{2.5f,.07f,.02f},lit(0xffc27a,.55f));
    }
    g.box({2.63f,.5f*(foot+top),-.1f},{.04f,top-foot-.1f,1.1f},WetStone);
    for (int i=0;i<=4;++i) if (detail<2) {
        const float t=float(i)/4;
        const V3 p{2.45f,lerp(rest,top,t),lerp(low,Shelf,t)};
        g.beam(p,p+Up*1,.06f,.06f,Slate);
        if (i<4) {
            const float u=float(i+1)/4;
            g.beam(p+Up*1,V3{2.45f,lerp(rest,top,u),lerp(low,Shelf,u)+1},.07f,.07f,Slate);
        }
    }
    // The gangway comes down over the first part of the walkway and rolls on it with the tide.
    deck(g,{3,near},{end,far},Afloat,.5f,detail);
    g.box({2.8f,y,Afloat+.03f},{1,2,.06f},Zinc);
    const V3 high{-.6f,y,Shelf+.22f},down{bridge,y,Afloat+.16f};
    g.beam(high,down,1.7f,.12f,Zinc);
    for (float s:{-1.f,1.f}) {
        const V3 side{0,s*.86f,0};
        g.beam(high+side+Up*1.05f,down+side+Up*1.05f,.08f,.08f,White);
        g.beam(high+side,down+side,.08f,.2f,White);
        if (detail==2) continue;
        const int bays=detail ? 5 : 10;
        for (int i=0;i<=bays;++i) {
            const V3 p=lerp(high,down,float(i)/float(bays))+side;
            g.beam(p,p+Up*1.05f,.05f,.05f,White);
            if (i<bays) g.beam(p,lerp(high,down,float(i+1)/float(bays))+side+Up*1.05f,.04f,.04f,White);
        }
        if (!detail) g.beam(high+side+V3{0,-s*.12f,.14f},down+side+V3{0,-s*.12f,.14f},.04f,.03f,Cyan);
    }
    for (float x:{24.f,43.f,61.5f}) pile(g,{x,far+.25f},2.8f,detail);
    for (int i=0;i<5;++i) post(g,{22+9.6f*float(i),far-.3f,Afloat},.72f,i%2 ? Warm : Cyan,detail);
    if (detail) return;
    for (int i=0;i<8;++i) {
        cleat(g,{16+6.2f*float(i),near+.22f,Afloat});
        // Round fenders keep the hulls off.
        const float x=13+6.2f*float(i);
        g.ellipsoid({x,near-.2f,Afloat-.2f},{.17f,.17f,.36f},i%2 ? White : Mat{0x24507a,.5f},8,5);
    }
    g.box({57,far-.45f,Afloat+.55f},{.3f,.12f,1.1f},White);
    lifebuoy(g,{57,far-.55f,Afloat+1.f},{0,1,0},detail);
    for (float x:{30.f,52.f}) {
        g.torus({x,y+.5f,Afloat+.06f},Up,.3f,.055f,Rope,14,4);
        g.torus({x,y+.5f,Afloat+.13f},Up,.2f,.05f,Rope,12,4);
    }
}

// A solid rail along the coping where a car could roll off its pad into the basin.
void rail(Geo g,float length,int detail) { // Y runs along it from the origin.
    if (g.fixture({.18f,length},1.1f,{0,.5f*length,Shelf})) return;
    for (float z:{.62f,1.08f}) g.box({0,.5f*length,Shelf+z},{.09f,length,.09f},White);
    if (detail==2) return;
    const int n=std::max(1,int(length/2.4f));
    for (int i=0;i<=n;++i) {
        const float y=length*float(i)/float(n);
        g.box({0,y,Shelf+.55f},{.12f,.12f,1.1f},Slate);
        if (!detail && i%2) g.box({0,y,Shelf+1.2f},{.16f,.16f,.14f},Warm);
    }
}

// ---- Fuel

void fuel(Geo g,const Look& look) {
    const int detail=look.detail;
    if (wet(g,{14,7},Afloat+.1f)) {
        for (float x:{-3.f,3.f}) wet(g,{.9f,.7f},Afloat+1.9f,{x,.4f});
        wet(g,{.4f,.4f},Afloat+4.4f,{0,2.4f});
        return;
    }
    deck(g,{-7,-3.5f},{7,3.5f},Afloat+.1f,.6f,detail);
    const float z=Afloat+.1f;
    g.box({0,.6f,z+3.9f},{9.4f,5,.42f},White);
    for (float s:{-1.f,1.f}) g.box({0,.6f+s*2.52f,z+3.9f},{9.5f,.06f,.2f},lit(0xff8a2a,3));
    g.box({0,.6f,z+3.67f},{8.4f,4.2f,.05f},lit(0xfff0d8,2.6f));
    for (float x:{-3.4f,3.4f}) g.box({x,2.4f,z+1.9f},{.22f,.22f,3.8f},Slate);
    g.beam({0,3.2f,z+.06f},{0,8,DeckTop+.06f},1.4f,.12f,Zinc); // Up to the pier.
    look.lamp(g,{0,0,z+3.5f},20,9000,0xfff0d8);
    if (detail==2) return;
    lightPool(g.local({0,0,z}),6,0xfff0d8,.5f,12);
    for (float x:{-3.f,3.f}) {
        g.box({x,.4f,z+.8f},{.8f,.55f,1.6f},x<0 ? Mat{0xd8452a,.4f,.1f} : Mat{0xf0b02c,.4f,.1f});
        for (float s:{-1.f,1.f}) g.box({x,.4f+s*.29f,z+1.25f},{.56f,.03f,.32f},lit(0x9fe9ff,1.8f));
        if (detail) continue;
        for (int i=0;i<4;++i) g.beam({x+.42f,.3f,z+1.3f-.3f*float(i)},{x+.55f,.3f,z+1.05f-.3f*float(i)},.05f,.05f,rubber());
        g.torus({x+.5f,.3f,z+.62f},{1,0,0},.3f,.04f,rubber(),12,4);
    }
    for (float s:{-1.f,1.f}) g.text({0,.6f+s*.08f,z+4.75f},{s<0 ? -1.f : 1.f,0,0},Up,"FUEL",1.05f,lit(0xff8a2a,3.4f),.7f);
    g.box({0,.6f,z+4.75f},{4,.1f,1.2f},Slate);
    if (detail) return;
    for (int i=0;i<4;++i) g.torus({-5.1f+3.4f*float(i),-3.6f,.3f},{0,1,0},.38f,.14f,rubber(),10,5);
}

// ---- Boats out of the water

// A keel on a steel cradle with rubber wheels, under any hull. Its bow at +X.
void cradle(Geo g,float length,float width,int detail) {
    for (float s:{-1.f,1.f}) {
        g.box({0,s*width*.42f,.42f},{length,.26f,.26f},Crane);
        if (detail==2) continue;
        for (float t:{-.4f,0.f,.4f}) {
            g.beam({length*t,s*width*.42f,.5f},{length*t,s*width*.5f,1.5f},.16f,.16f,Crane);
            g.tube({length*t,s*width*.42f-.14f,.24f},{length*t,s*width*.42f+.14f,.24f},.24f,rubber(),detail ? 6 : 10);
        }
    }
    if (detail<2) for (float t:{-.4f,.4f}) g.box({length*t,0,.42f},{.26f,width*.84f,.26f},Crane);
}

// The hull under repair: red lead below the waterline and white above, seams and all. Its keel stands at the origin.
void drydocked(Geo g,RGB color,int detail) {
    constexpr float l=5.6f,half=1.6f;
    const std::array<Rib,5> dry{{{-l,1.25f,1.35f,1.5f},{-1,1.5f,half,1.55f},{2.6f,1.15f,1.4f,1.75f},{4.6f,.45f,.8f,2.f},{l,.05f,.09f,2.2f}}};
    const std::array<Rib,5> below{{{-l,.3f,1.25f,.72f},{-1,.35f,1.5f,.72f},{2.6f,.2f,1.15f,.72f},{4.6f,.08f,.45f,.72f},{l-.25f,.02f,.05f,.72f}}};
    hull(g,below,0,{0x8e2f22,.62f},{0x8e2f22,.62f},detail ? 1 : 3);
    hull(g,dry,.72f,{color,.3f,.1f},Planks,detail ? 1 : 3);
    if (detail==2) return;
    g.box({-.6f,0,2.05f},{3.6f,1.9f,1},Pearl);
    g.box({-.6f,0,2.2f},{3.64f,1.94f,.4f},glass(0x20404f));
    g.tube({-l-.15f,0,.28f},{-l+.4f,0,.34f},.07f,steel(0xb89a50),6);
    if (!detail) for (int i=0;i<2;++i) g.local({-l-.16f,0,.28f},0,0,.5f*Pi*float(i)).box({},{.03f,.14f,.62f},steel(0xb89a50));
}

// The way into the water. From the coping it falls 6.9 m over 30 m, between low walls, with rails for the cradle.
void slipway(Geo g,const Look& look) {
    const int detail=look.detail;
    constexpr float run=30,half=3.5f,fall=(Shelf+1.2f)/run;
    const auto z=[&](float x) {return Shelf-fall*x;};
    if (g.mesh.layout) {
        for (float x=0;x<26;x+=5) wet(g,{5,2*half+1},z(x+5)+.6f,{x+2.5f,0});
        wet(g,{11,3.2f},z(8.5f)+1.4f,{14,0}); // The boat halfway down.
        g.fixture({.2f,2*half},1.1f,{-.75f,0,Shelf}); // The barrier at the top.
        return;
    }
    const int parts=detail==2 ? 1 : 6;
    for (int i=0;i<parts;++i) {
        const float a=run*float(i)/float(parts),b=run*float(i+1)/float(parts);
        const Mat m=z(b)<1 ? WetStone : i%2 ? Stone : Mat{0x9a9a92,.7f,0,0,Surface::Concrete};
        g.quad({a,-half,z(a)},{b,-half,z(b)},{b,half,z(b)},{a,half,z(a)},m,{(b-a)/4,2});
    }
    for (float s:{-1.f,1.f}) {
        V3 a{0,s*(half+.4f),-1.4f},b{run,s*(half+.4f),-1.4f},c{run,s*(half+.4f),z(run)+.4f},d{0,s*(half+.4f),Shelf+.1f};
        if (s<0) g.quad(a,b,c,d,Stone,{6,1});
        else g.quad(b,a,d,c,Stone,{6,1});
        g.beam({0,s*(half+.2f),Shelf-.1f},{run,s*(half+.2f),z(run)+.2f},.4f,.5f,Stone);
        g.beam({0,s*1.1f,Shelf+.05f},{run,s*1.1f,z(run)+.05f},.12f,.14f,steel(0x8a7a68,.5f));
        if (detail==2) continue;
        for (int i=0;i<4;++i) {
            const float x=2+6.4f*float(i);
            g.box({x,s*(half+.2f),z(x)+.45f},{.14f,.14f,.6f},Slate);
            g.box({x,s*(half+.2f),z(x)+.82f},{.2f,.2f,.14f},i%2 ? Cyan : Warm);
        }
    }
    Geo boat=g.local({14,0,z(14)+.12f},Pi,std::atan(fall)); // Her bow uphill.
    cradle(boat,8,3.2f,detail);
    drydocked(boat.local({0,0,.56f}),0x1d3550,detail);
    if (!detail) g.beam({0,0,Shelf+.2f},{9.8f,0,z(9.8f)+.55f},.04f,.04f,Slate); // The winch wire.
    // A striped bar keeps cars off it.
    for (int i=0;i<7;++i) g.box({-.75f,-3+float(i),Shelf+1},{.12f,1,.16f},i%2 ? White : RedPaint);
    for (float s:{-1.f,1.f}) g.box({-.75f,s*3.5f,Shelf+.6f},{.26f,.26f,1.2f},Slate);
}

// ---- Buildings on the quay

// Upright boards on a wall that faces -Y in its frame, from the origin along X.
void cladding(Geo g,float length,float low,float high,Mat paint,int detail) {
    g.quad({0,0,low},{length,0,low},{length,0,high},{0,0,high},paint,{length/2.4f,(high-low)/2.4f});
    if (detail) return;
    const Mat batten{tint(paint.color,.82f),paint.rough};
    for (float x=.3f;x<length;x+=.6f) g.box({x,-.02f,.5f*(low+high)},{.07f,.05f,high-low},batten);
}

void window(Geo g,V3 p,V2 size,bool lights,int detail) { // On a wall that faces -Y.
    const Mat pane=lights ? lit(0xffcf8e,1.7f) : glass(0x24414f);
    g.quad({p.x-.5f*size.x,-.045f,p.z-.5f*size.y},{p.x+.5f*size.x,-.045f,p.z-.5f*size.y},
           {p.x+.5f*size.x,-.045f,p.z+.5f*size.y},{p.x-.5f*size.x,-.045f,p.z+.5f*size.y},pane);
    if (detail) return;
    for (float s:{-1.f,1.f}) {
        g.box({p.x+s*.5f*size.x,-.06f,p.z},{.12f,.12f,size.y+.12f},White);
        g.box({p.x,-.06f,p.z+s*.5f*size.y},{size.x+.12f,.12f,.12f},White);
    }
    g.box({p.x,-.055f,p.z},{.06f,.08f,size.y},White);
    g.box({p.x,-.055f,p.z},{size.x,.08f,.06f},White);
}

// A gabled roof over a house centred at the origin, its ridge along X.
void gable(Geo g,V2 size,float eaves,float ridge,Mat roof,Mat wall,Mat trim,int detail) {
    const V2 h=size*.5f;
    const float over=.8f,drop=over*(ridge-eaves)/h.y,l=h.x+over;
    for (float s:{-1.f,1.f}) {
        V3 a{-l,s*(h.y+over),eaves-drop+.22f},b{l,s*(h.y+over),eaves-drop+.22f},c{l,0,ridge+.22f},d{-l,0,ridge+.22f};
        if (s<0) g.quad(a,b,c,d,roof,{2*l/2.4f,len(V2{h.y+over,ridge-eaves+drop})/2.4f});
        else g.quad(b,a,d,c,roof,{2*l/2.4f,len(V2{h.y+over,ridge-eaves+drop})/2.4f});
        const V3 low=Up*.2f;
        if (s<0) g.quad(d-low,c-low,b-low,a-low,trim);
        else g.quad(c-low,d-low,a-low,b-low,trim);
        for (float x:{-l,l}) g.beam({x,s*(h.y+over),eaves-drop+.1f},{x,0,ridge+.1f},.16f,.34f,trim);
        g.beam({-l,s*(h.y+over),eaves-drop+.1f},{l,s*(h.y+over),eaves-drop+.1f},.16f,.26f,trim);
        g.tri({s*h.x,-s*h.y,eaves},{s*h.x,s*h.y,eaves},{s*h.x,0,ridge},wall);
    }
    if (detail<2) g.box({0,0,ridge+.28f},{2*l,.34f,.16f},trim);
}

// Four walls that stand on the quay, each in its own frame: 0 to the north, 1 to the sea, 2 to the south, 3 to the park.
Geo wallOf(Geo g,V2 size,int side) {
    const V2 h=size*.5f;
    switch (side) {
    case 0: return g.local({-h.x,-h.y,0});
    case 1: return g.local({h.x,-h.y,0},.5f*Pi);
    case 2: return g.local({h.x,h.y,0},Pi);
    default: return g.local({-h.x,h.y,0},-.5f*Pi);
    }
}

// Behind each of the wide doors, 4.4 m across and 4.5 m deep, into +Y. One stores small boats, the other is for woodwork.
void workroom(Geo g,bool boats,int detail) {
    const Mat board{0xa8794c,.7f,0,.16f},shade{0x74502f,.8f,0,.1f};
    g.box({0,4.55f,1.9f},{4.6f,.1f,3.8f},board);
    for (float s:{-1.f,1.f}) g.box({s*2.25f,2.25f,1.9f},{.1f,4.5f,3.8f},shade);
    g.box({0,2.25f,.01f},{4.4f,4.5f,.04f},shade);
    g.box({0,2.25f,3.83f},{4.5f,4.5f,.1f},shade);
    g.box({0,2.2f,3.72f},{3,.2f,.08f},lit(0xffd9a0,5));
    constexpr std::array<RGB,4> paint{0xb5281f,0xeceeea,0x24507a,0xe0a02a};
    const auto dinghy=[&](V3 at,float yaw,RGB color) { // 3.4 m, clinker built.
        const std::array<Rib,4> ribs{{{-1.6f,.5f,.62f,.5f},{0,.56f,.7f,.5f},{1.1f,.32f,.46f,.58f},{1.75f,.03f,.05f,.68f}}};
        hull(g.local(at,yaw),ribs,0,{color,.35f,.05f,.08f},{0x8a5f38,.6f,0,.08f},detail ? 1 : 3);
    };
    if (boats) {
        for (int i=0;i<3;++i) {
            const float z=.35f+1.1f*float(i);
            dinghy({-.9f,2.4f,z},.5f*Pi,paint[std::size_t(i)]);
            for (float y:{1.2f,3.6f}) g.box({-.95f,y,z-.05f},{1.9f,.12f,.1f},Slate);
        }
        for (float y:{1.2f,3.6f}) g.box({.05f,y,1.8f},{.1f,.12f,3.5f},Slate);
        if (!detail) for (int i=0;i<6;++i) { // Oars against the back wall.
            const float x=.5f+.26f*float(i);
            g.beam({x,4.25f,.1f},{x,4.44f,2.5f},.05f,.05f,Planks);
            g.box({x,4.4f,2.35f},{.17f,.04f,.6f},{paint[std::size_t(i)%4],.5f,0,.1f});
        }
        return;
    }
    // A new boat on trestles under the lamp, and the bench at the back.
    for (float x:{-.9f,.9f}) g.box({x,1.9f,.35f},{.12f,1.3f,.7f},Planks);
    dinghy({0,1.9f,.7f},0,0xc89a62);
    g.box({0,4.05f,.9f},{4,.8f,.1f},Planks);
    for (float x:{-1.9f,1.9f}) g.box({x,4.05f,.45f},{.1f,.7f,.85f},Timber);
    if (detail) return;
    for (int i=0;i<12;++i) g.box({-1.7f+.31f*float(i),4.44f,1.75f+.12f*float(i%3)},{.07f,.05f,.3f+.13f*float(i%4)},i%3 ? steel(0xaab2b6) : Mat{0xb5281f,.5f,0,.1f});
    for (int i=0;i<5;++i) g.tube({-1.5f+.4f*float(i),4.1f,.95f},{-1.5f+.4f*float(i),4.1f,1.15f+.04f*float(i%2)},.09f,{paint[std::size_t(i)%4],.4f,.1f,.08f},8);
}

void boathouse(Geo g,const Look& look) {
    const int detail=look.detail;
    constexpr V2 size{17,20};
    constexpr float eaves=5.6f,ridge=11.4f;
    if (g.fixture(size,eaves+2)) return;
    const Mat wall{0x7c2f28,.72f,0,.03f},roof=faced(Cover::Sheet,0x3a4a52,.6f);
    g.box({0,0,.2f},{size.x+.5f,size.y+.5f,.42f},Stone);
    for (int side=0;side<4;++side) {
        Geo w=wallOf(g,size,side);
        const float length=side%2 ? size.y : size.x;
        if (side!=1 || detail==2) cladding(w,length,.4f,eaves,wall,detail);
        else {
            for (V2 run:{V2{0,3.2f},V2{7.6f,12.4f},V2{16.8f,20}}) cladding(w.local({run.x,0,0}),run.y-run.x,.4f,4.2f,wall,detail);
            cladding(w,length,4.2f,eaves,wall,detail);
        }
        for (float x:{0.f,length}) w.box({x,0,.5f*eaves+.2f},{.3f,.3f,eaves-.4f},White);
        w.box({.5f*length,-.04f,eaves-.1f},{length,.14f,.3f},White);
        if (side==1) {
            // Two wide doors to the water, light behind them.
            for (float x:{5.4f,length-5.4f}) {
                if (detail==2) {
                    w.quad({x-2.2f,-.05f,.42f},{x+2.2f,-.05f,.42f},{x+2.2f,-.05f,4.2f},{x-2.2f,-.05f,4.2f},lit(0xffb765,.9f));
                    continue;
                }
                workroom(w.local({x,0,.42f}),x>10,detail);
                for (float s:{-1.f,1.f}) {
                    w.box({x+s*3.35f,-.16f,2.3f},{2.2f,.12f,3.9f},White);
                    if (!detail) {
                        w.beam({x+s*3.35f-1,-.24f,.6f},{x+s*3.35f+1,-.24f,4},.14f,.04f,wall);
                        w.beam({x+s*3.35f+1,-.24f,.6f},{x+s*3.35f-1,-.24f,4},.14f,.04f,wall);
                    }
                }
                w.box({x,-.18f,4.36f},{9,.12f,.18f},Slate);
            }
        } else if (detail<2) for (int i=0;i<(side%2 ? 4 : 3);++i) {
            const float x=length*(float(i)+.5f)/(side%2 ? 4.f : 3.f);
            window(w,{x,0,2.9f},{1.5f,1.7f},(i+side)%4!=1,detail);
        }
        // Lanterns under the eaves.
        if (detail<2) for (float t:{.02f,.5f,.98f}) if (side==1 || side==0) {
            w.box({length*t,-.35f,4.75f},{.24f,.24f,.36f},Warm);
            if (!detail) lightPool(w.local({length*t,-1.2f,0}),3.4f,0xffc27a,.4f,10);
        }
    }
    gable(g,size,eaves,ridge,roof,wall,White,detail);
    // A lookout on the ridge with its weather vane.
    g.box({0,0,ridge+.9f},{2.4f,2.4f,2},White);
    g.box({0,0,ridge+1.1f},{2.46f,2.46f,.9f},lit(0xffcf8e,1.9f));
    g.cone({0,0,ridge+1.9f},{0,0,ridge+3.3f},1.9f,.04f,roof,4,false);
    if (!detail) {
        g.tube({0,0,ridge+3.2f},{0,0,ridge+4.5f},.035f,Slate,5);
        g.beam({-.7f,0,ridge+4.1f},{.8f,0,ridge+4.1f},.03f,.05f,Slate);
        g.tri({.45f,0,ridge+3.9f},{.95f,0,ridge+4.1f},{.45f,0,ridge+4.3f},Slate);
        g.tri({.45f,0,ridge+4.3f},{.95f,0,ridge+4.1f},{.45f,0,ridge+3.9f},Slate);
    }
    if (detail<2) {
        g.tube({Flue-V2{-29,511},ridge-3.6f},{Flue-V2{-29,511},ridge+.1f},.2f,Zinc,detail ? 5 : 9);
        g.cone({Flue-V2{-29,511},ridge+.2f},{Flue-V2{-29,511},ridge+.42f},.34f,.04f,Slate,detail ? 5 : 9);
    }
    // The name of the place, over the doors and towards the pad.
    Geo front=g.local({.5f*size.x+.12f,0,6.45f});
    front.box({.02f,0,0},{.12f,12.6f,1.6f},{0x16242c,.5f});
    Geo flank=g.local({0,-.5f*size.y-.95f,eaves-.62f},-.5f*Pi);
    flank.box({0,0,0},{.12f,12.8f,1.5f},{0x16242c,.5f});
    if (detail<2) {
        front.text({.1f,0,0},{0,-1,0},Up,"WEST QUAY DOCK",1.25f,Warm,.66f);
        flank.text({.08f,0,0},{0,-1,0},Up,"WEST QUAY DOCK",1.1f,Warm,.72f);
        for (float z:{-.85f,.85f}) front.box({.08f,0,z},{.08f,12.7f,.07f},Cyan);
    } else front.box({.1f,0,0},{.06f,10.6f,.7f},Warm);
    look.lamp(g,{.5f*size.x+2,0,5.4f},17,5200);
    look.lamp(g,{0,-.5f*size.y-2,5},15,4200);
    if (detail) return;
    // What leans and hangs on the front.
    for (float y:{-.7f,.7f}) lifebuoy(g,{.5f*size.x+.16f,y,2.6f},{1,0,0},detail);
    for (int i=0;i<4;++i) {
        const float y=-.55f+.36f*float(i);
        g.beam({.5f*size.x+.55f,y,.4f},{.5f*size.x+.12f,y,1.95f+.1f*float(i%2)},.06f,.05f,Planks);
        g.box({.5f*size.x+.5f,y,.62f},{.05f,.18f,.55f},i%2 ? White : RedPaint);
    }
}

// Open to the sea, with rails that lead from the cradle inside across the lane to the slipway.
void shed(Geo g,const Look& look) {
    const int detail=look.detail;
    constexpr V2 size{25,13};
    constexpr float eaves=6.6f,ridge=9.6f,thick=.35f;
    const V2 h=size*.5f;
    if (g.mesh.layout) {
        for (float s:{-1.f,1.f}) {
            g.fixture({size.x,thick},eaves,{0,s*(h.y-.5f*thick),0});
            g.fixture({thick,2.2f},eaves,{h.x-.5f*thick,s*(h.y-1.1f),0});
        }
        g.fixture({thick,size.y},eaves,{-h.x+.5f*thick,0,0});
        g.fixture({12,3.2f},2.6f,{-3.6f,0,0});
        g.fixture({5,.9f},1,{-6,-h.y+1,0});
        g.roof({0,0,.5f*(eaves+ridge)},{size.x,size.y,ridge-eaves});
        return;
    }
    const Mat wall=faced(Cover::Sheet,0x4c7480,.58f),inside=faced(Cover::Sheet,0x9aa6a8,.7f),roof=faced(Cover::Sheet,0x5f6a6e,.6f);
    const auto panel=[&](Geo w,float a,float b,float low,float high) {
        w.quad({a,0,low},{b,0,low},{b,0,high},{a,0,high},wall,{(b-a)/2.4f,(high-low)/2.4f});
        w.quad({b,thick,low},{a,thick,low},{a,thick,high},{b,thick,high},inside,{(b-a)/2.4f,(high-low)/2.4f});
    };
    for (int side=0;side<4;++side) {
        Geo w=wallOf(g,size,side);
        const float length=side%2 ? size.y : size.x;
        if (side!=1) panel(w,0,length,0,eaves);
        else {
            panel(w,0,2.2f,0,eaves);
            panel(w,length-2.2f,length,0,eaves);
            panel(w,2.2f,length-2.2f,5.7f,eaves);
            for (float x:{2.2f,length-2.2f}) w.box({x,.18f,2.9f},{.24f,.44f,5.8f},Crane);
            w.box({.5f*length,.18f,5.7f},{length-4.2f,.44f,.24f},Crane);
        }
        if (side!=1) w.box({.5f*length,-.03f,.25f},{length,.12f,.5f},Stone);
    }
    gable(g,size,eaves,ridge,roof,wall,Mat{0x2d3b42,.6f},detail);
    if (detail<2) {
        g.text({h.x+.1f,0,7.5f},{0,-1,0},Up,"BOATYARD",1.05f,Cyan,.72f);
        for (float x:{-7.f,0.f,7.f}) {
            g.box({x,0,eaves-.1f},{.18f,size.y-.7f,.24f},Slate);
            g.box({x,0,eaves-.32f},{1.3f,.3f,.1f},lit(0xfff0d8,5));
        }
        lightPool(g.local({2,0,.01f}),8.5f,0xfff0d8,.55f,14);
        // A bench with a vice, tins and a board of tools behind it.
        g.box({-6,-h.y+1,.92f},{5,.85f,.1f},Planks);
        for (float x:{-8.3f,-3.7f}) g.box({x,-h.y+1,.45f},{.12f,.7f,.86f},Timber);
        cradle(g.local({-3.6f,0,0}),8,3.2f,detail);
        drydocked(g.local({-3.6f,0,.56f}),0xdfe3e4,detail);
    }
    look.lamp(g,{3,0,eaves-.6f},17,6400,0xfff0d8);
    // Flush rails in the paving, over the lane to the coping.
    constexpr float coping=29.5f; // The shed stands this far in from the water.
    for (float y:{-1.1f,1.1f}) g.quad({-h.x+1,y-.09f,.024f},{coping-1,y-.09f,.024f},{coping-1,y+.09f,.024f},{-h.x+1,y+.09f,.024f},steel(0x8f8a80,.4f));
    if (detail) return;
    Rng rng{0x5eedu};
    for (int i=0;i<9;++i) g.tube({-8.1f+.5f*float(i),-h.y+.95f,.97f},{-8.1f+.5f*float(i),-h.y+.95f,1.12f+.1f*rng.value()},.09f,
                                 {std::array{0xb5281fu,0xe0a02au,0x24507au,0xdfe3e4u}[std::size_t(rng.index(4))],.4f,.2f},8);
    for (int i=0;i<10;++i) g.box({-8.f+.45f*float(i),-h.y+.42f,1.9f},{.08f,.04f,.3f+.25f*rng.value()},steel(0x9aa3a8));
}

void harbourMaster(Geo g,const Look& look) {
    const int detail=look.detail;
    constexpr V2 low{8,7},high{6,5.4f};
    if (g.fixture(low,8)) return;
    const Mat wall{0xe4e2d8,.62f,0,.05f},band{0x20506a,.5f};
    g.box({0,0,.2f},{low.x+.4f,low.y+.4f,.42f},Stone);
    for (int side=0;side<4;++side) {
        Geo w=wallOf(g,low,side);
        const float length=side%2 ? low.y : low.x;
        cladding(w,length,.4f,4,wall,detail);
        if (detail==2) continue;
        if (side==1) facePanel(g,{.5f*low.x+.04f,-1.7f,1.5f},1.1f,2.2f,band);
        window(w,{side==1 ? length-2 : .5f*length,0,2.3f},{side==1 ? 2.1f : 3,1.4f},side!=3,detail);
    }
    g.box({0,0,4.15f},{low.x+1,low.y+1,.5f},band);
    // The lookout, glass all around, with its light left on.
    g.box({0,0,4.8f},{high.x,high.y,1},wall);
    g.box({0,0,6.05f},{high.x+.1f,high.y+.1f,1.5f},glass(0x2a5668));
    if (detail<2) g.box({0,0,6.72f},{high.x+.14f,high.y+.14f,.1f},Warm);
    g.box({0,0,7.05f},{high.x+1.3f,high.y+1.3f,.34f},band);
    if (detail<2) for (float x:{-1.f,1.f}) for (float y:{-1.f,1.f}) g.box({x*.5f*high.x,y*.5f*high.y,6.05f},{.2f,.2f,1.6f},White);
    g.tube({1.6f,-1.4f,7.2f},{1.6f,-1.4f,12.4f},.07f,White,detail ? 4 : 7);
    g.box({1.6f,-1.4f,12.5f},{.24f,.24f,.24f},RedLamp);
    if (detail==2) g.box({-1.4f,1,7.9f},{.24f,2.4f,.2f},White); // Close by it turns.
    g.tube({-1.4f,1,7.2f},{-1.4f,1,7.8f},.1f,Slate,6);
    look.lamp(g,{.5f*low.x+1.6f,0,3.6f},13,3000);
    if (detail==2) return;
    g.text({.5f*low.x+.57f,0,4.15f},{0,-1,0},Up,"HARBOUR MASTER",.4f,Warm,.7f);
    lightPool(g.local({.5f*low.x+1.6f,0,0}),4.5f,0xffc98c,.4f,10);
    if (detail) return;
    // The yard for the signal flags.
    g.beam({1.6f,-2.7f,11},{1.6f,-.1f,11},.05f,.05f,White);
    for (float s:{-1.f,1.f}) {
        g.beam({s*3.4f,-3.1f,4.3f},{s*3.4f,3.1f,4.3f},.06f,.06f,White);
        g.beam({s*3.4f,-3.1f,5.2f},{s*3.4f,3.1f,5.2f},.06f,.06f,White);
    }
}

// ---- Cranes

// A travel lift: a gantry on wheels that carries a boat in two slings along its runways over the water.
void travelLift(Geo g,const Look& look) { // From the coping, the slot in the middle.
    const int detail=look.detail;
    constexpr float reach=22,half=4.6f,top=11.5f,x=11.5f;
    if (g.mesh.layout) {
        for (float s:{-1.f,1.f}) {
            wet(g,{reach,1.7f},3.2f,{.5f*reach,s*half});
            for (float d:{-4.f,4.f}) wet(g,{.8f,.8f},top,{x+d,s*half});
        }
        g.fixture({11,3.2f},3.4f,{x,0,2.6f});
        return;
    }
    const float floor=3.2f;
    for (float s:{-1.f,1.f}) {
        g.box({.5f*reach,s*half,floor-.35f},{reach,1.7f,.7f},Stone);
        g.beam({-.4f,s*half,Shelf-.1f},{5.4f,s*half,floor+.02f},1.68f,.2f,Stone);
        if (detail<2) for (int i=0;i<4;++i) g.box({2.5f+5.8f*float(i),s*half,1},{1,1.3f,4.4f},i%2 ? Stone : WetStone);
        for (float d:{-4.f,4.f}) {
            g.beam({x+d,s*half,floor+1.1f},{x+d,s*half,top},.55f,.55f,Crane);
            if (detail==2) continue;
            for (float w:{-.7f,.7f}) g.tube({x+d+w,s*half-.22f,floor+.55f},{x+d+w,s*half+.22f,floor+.55f},.55f,rubber(),detail ? 7 : 14);
            g.box({x+d,s*half,floor+1.1f},{2.2f,.6f,.35f},Crane);
        }
        g.box({x,s*half,top},{9.4f,.6f,.7f},Crane);
        if (detail<2) for (float d:{-4.f,4.f}) g.beam({x+d,s*half,top-1.8f},{x+.42f*d,s*half,top-.2f},.3f,.3f,Crane);
    }
    g.box({x-4,0,top+.1f},{.6f,2*half+.5f,.8f},Crane);
    if (detail<2) {
        g.box({x,-half,floor+2.6f},{2.6f,1.1f,1.5f},Crane);
        for (float d:{-2.4f,2.4f}) {
            for (float s:{-1.f,1.f}) {
                g.beam({x+d,s*half*.94f,top-.2f},{x+d,s*1.75f,4.6f},.24f,.05f,{0xd8c23a,.8f});
                g.beam({x+d,s*1.75f,4.6f},{x+d,s*.3f,2.86f},.3f,.05f,{0xd8c23a,.8f});
            }
            g.box({x+d,0,2.84f},{.3f,.8f,.05f},{0xd8c23a,.8f});
        }
        g.box({x-4,0,top+.75f},{.4f,.4f,.4f},lit(0xffb040,6));
        for (float s:{-1.f,1.f}) g.box({x+4.4f,s*half,top-.55f},{.2f,.5f,.3f},lit(0xe4eeff,5));
    }
    drydocked(g.local({x,0,2.9f}),0xd9a83a,detail);
    look.lamp(g,{x+4,0,top-.6f},18,5200,0xe4eeff);
}

// A slewing crane on the edge of the quay with a net full of fish boxes over the trawler.
void yardCrane(Geo g,int detail) {
    if (g.fixture({1.8f,1.8f},10)) return;
    const int sides=detail==2 ? 5 : detail ? 8 : 14;
    g.tube({},Up*.5f,1.1f,Stone,sides);
    g.cone(Up*.5f,Up*8,.55f,.42f,Crane,sides,false);
    g.box({0,0,8.4f},{1.5f,1.3f,.9f},Slate);
    const V3 foot{.3f,0,8.7f},tip{11.6f,0,13.2f},head{-.4f,0,12.6f};
    g.beam({-.3f,0,8.8f},head,.4f,.4f,Crane);
    g.beam(head,tip,.07f,.07f,Slate);
    g.beam(head,{-3.4f,0,9},.09f,.09f,Slate);
    g.box({-2.7f,0,8.8f},{2.2f,1.3f,1},Slate);
    if (detail==2) {
        g.beam(foot,tip,.6f,.6f,Crane);
        return;
    }
    for (float y:{-.32f,.32f}) for (float z:{-.3f,.3f}) g.beam(foot+V3{0,y,z},tip+V3{0,y*.4f,z*.4f},.09f,.09f,Crane);
    const int n=detail ? 5 : 12;
    for (int i=0;i<n;++i) for (float y:{-.32f,.32f}) {
        const auto at=[&](int k,float z) {const float t=float(k)/float(n),s=1-.6f*t;return lerp(foot,tip,t)+V3{0,y*s,z*s};};
        g.beam(at(i,i%2 ? .3f : -.3f),at(i+1,i%2 ? -.3f : .3f),.05f,.05f,Crane);
    }
    g.beam(tip,{tip.x,0,9.4f},.04f,.04f,Slate);
    g.box({tip.x,0,9.2f},{.3f,.22f,.5f},Crane);
    g.ellipsoid({tip.x,0,7.7f},{.95f,.95f,1.05f},{0x2f6f62,.9f},detail ? 6 : 10,detail ? 4 : 6);
    for (int i=0;i<4;++i) {const V2 d=dir((float(i)+.5f)*.5f*Pi)*.8f;g.beam({tip.x+d.x,d.y,8.1f},{tip.x,0,9},.04f,.04f,Rope);}
    g.box(tip+Up*.35f,{.3f,.3f,.3f},RedLamp);
}

// ---- What lies about on a working quay

// Tables in front of the boathouse with a parasol, under bulbs that hang from its eaves to four posts.
void terrace(Geo g,const Look& look) { // On the paving at the middle of the front, X to the water.
    const int detail=look.detail;
    constexpr std::array<float,4> posts{-9.6f,-3.2f,3.2f,9.6f};
    for (float y:posts) if (!g.fixture({.2f,.2f},4.3f,{3.6f,y,0}) && detail<2) {
        g.tube({3.6f,y,0},{3.6f,y,4.3f},.06f,Slate,detail ? 4 : 7);
        g.cone({3.6f,y,0},{3.6f,y,.3f},.22f,.08f,Slate,detail ? 4 : 8,false);
    }
    for (int i=0;i<3;++i) {
        const float y=8*float(i-1);
        if (g.fixture({1.5f,1.5f},1.1f,{2,y,0}) || detail==2) continue;
        Geo at=g.local({2,y,0},.4f*float(i));
        const Mat cloth{i%2 ? 0x24507au : 0xb5281fu,.8f,0,.08f};
        at.tube({},Up*2.55f,.03f,White,detail ? 4 : 6,false);
        const int sides=detail ? 4 : 8;
        for (int k=0;k<sides;++k) {
            const V2 a=dir(Tau*float(k)/float(sides))*1.35f,b=dir(Tau*float(k+1)/float(sides))*1.35f;
            at.tri({a,2.1f},{b,2.1f},{0,0,2.62f},k%2 ? cloth : Mat{0xefe6d4,.8f,0,.08f});
        }
        at.cone({0,0,.7f},{0,0,.75f},.44f,.46f,Planks,detail ? 6 : 14);
        if (detail) continue;
        for (float s:{-1.f,1.f}) {
            at.box({s*.85f,0,.44f},{.36f,1.1f,.06f},Planks);
            for (float t:{-.45f,.45f}) at.box({s*.85f,t,.21f},{.3f,.06f,.42f},Slate);
        }
        at.tube({.16f,.1f,.75f},{.16f,.1f,.88f},.04f,White,6);
        at.tube({-.14f,-.12f,.75f},{-.14f,-.12f,.86f},.04f,Cyan,6);
    }
    if (!look.draws() || detail==2) return;
    const auto bulbs=[&](V3 a,V3 b) {
        const int n=std::max(3,int(len(b-a)/(detail ? 1.6f : .8f)));
        V3 last=a;
        for (int i=1;i<=n;++i) {
            const float t=float(i)/float(n);
            const V3 p=lerp(a,b,t)-Up*(1.5f*t*(1-t));
            if (!detail) g.beam(last,p,.02f,.02f,Slate);
            if (i<n) g.box(p-Up*.08f,{.09f,.09f,.12f},lit(0xffc27a,5));
            last=p;
        }
    };
    for (std::size_t i=0;i<posts.size();++i) {
        const V3 top{3.6f,posts[i],4.25f};
        if (i+1<posts.size()) {
            const V3 eaves{.1f,.5f*(posts[i]+posts[i+1]),5};
            bulbs(top,eaves);
            bulbs(eaves,{3.6f,posts[i+1],4.25f});
        }
    }
    lightPool(g.local({2.2f,0,0}),6.5f,0xffc27a,.35f,14);
    look.lamp(g,{2.4f,-5,4},11,2600,0xffc27a);
    look.lamp(g,{2.4f,5,4},11,2600,0xffc27a);
}

void forklift(Geo g,int detail) { // Forks towards +X, with a pallet up.
    if (g.fixture({3.6f,1.3f},2.2f)) return;
    g.box({-.35f,0,.72f},{1.9f,1.15f,.7f},Crane);
    g.box({-1.25f,0,.75f},{.4f,1.1f,.95f},Slate);
    if (detail==2) return;
    const int sides=detail ? 7 : 14;
    for (float s:{-1.f,1.f}) {
        g.tube({.4f,s*.42f,.33f},{.4f,s*.66f,.33f},.33f,rubber(),sides);
        g.tube({-1.05f,s*.42f,.26f},{-1.05f,s*.62f,.26f},.26f,rubber(),sides);
        g.beam({.45f,s*.5f,1.05f},{.2f,s*.48f,2.1f},.07f,.07f,Slate);
        g.beam({-1.1f,s*.5f,1.05f},{-.95f,s*.48f,2.1f},.07f,.07f,Slate);
        g.box({.72f,s*.32f,1.25f},{.12f,.1f,2.4f},Slate);
        g.box({1.4f,s*.28f,.55f},{1.2f,.12f,.05f},Slate);
        g.box({.62f,s*.4f,1.18f},{.1f,.16f,.12f},lit(0xfff0d8,4));
    }
    g.box({-.38f,0,2.13f},{1.4f,1.1f,.07f},Slate);
    g.box({-.7f,0,2.24f},{.14f,.14f,.14f},lit(0xffa030,6));
    g.box({-.62f,0,1.2f},{.5f,.55f,.14f},rubber());
    g.box({-.88f,0,1.5f},{.12f,.55f,.5f},rubber());
    g.box({1.42f,0,.65f},{1.1f,1.1f,.14f},Planks);
    g.box({1.42f,0,1.02f},{.95f,.95f,.6f},{0x2a6fa8,.55f});
}

void rack(Geo g,int detail) { // Kayaks on arms, three high on both sides. 5 m along X.
    if (g.fixture({4.6f,2.2f},2.6f)) return;
    for (float x:{-1.3f,1.3f}) {
        g.box({x,0,1.3f},{.12f,.12f,2.6f},Slate);
        g.box({x,0,.06f},{.16f,2.1f,.12f},Slate);
        if (detail<2) for (int i=0;i<3;++i) g.box({x,0,.5f+.8f*float(i)},{.08f,2,.07f},Slate);
    }
    constexpr std::array<RGB,6> paint{0xe8701f,0x1b7a8c,0xb5281f,0xe0c02a,0x24507a,0x3f8f5a};
    for (int i=0;i<6;++i) {
        const V3 p{(i%2 ? .2f : -.15f),(i%2 ? .6f : -.6f),.72f+.8f*float(i/2)};
        const Mat m{paint[std::size_t(i)],.35f,.02f,.03f};
        if (detail==2) g.box(p,{4,.6f,.3f},m);
        else {
            g.ellipsoid(p,{2.3f,.32f,.19f},m,detail ? 8 : 14,detail ? 4 : 6);
            if (!detail) g.ellipsoid(p+V3{-.15f,0,.13f},{.45f,.22f,.1f},Tar,10,4);
        }
    }
}

void fishBoxes(Geo g,Rng rng,int detail) { // Stacks on a pallet, 2.6 by 1.4 m.
    if (g.fixture({2.6f,1.4f},1.7f) || detail==2) return;
    g.box({0,0,.08f},{2.6f,1.4f,.14f},Planks);
    constexpr std::array<RGB,4> plastic{0x2a6fa8,0xe8701f,0xd8dad4,0x2f8f6a};
    for (int i=0;i<3;++i) {
        const int high=2+rng.index(4);
        const RGB color=plastic[std::size_t(rng.index(4))];
        for (int k=0;k<(detail ? 1 : high);++k) {
            const float tall=detail ? .3f*float(high) : .28f;
            g.box({-.85f+.85f*float(i),rng.range(-.05f,.05f),.16f+tall*.5f+.3f*float(k)},{.78f,1.2f,tall},{color,.55f},detail ? 0 : rng.range(-.05f,.05f));
        }
    }
}

void bench(Geo g,int detail) { // Seen from the water, which it faces at +X.
    if (g.fixture({.6f,1.9f},.85f) || detail==2) return;
    for (float s:{-1.f,1.f}) {
        g.box({0,s*.72f,.21f},{.46f,.08f,.42f},Slate);
        g.beam({-.2f,s*.72f,.42f},{-.31f,s*.72f,.86f},.06f,.07f,Slate);
    }
    for (int i=0;i<3;++i) g.box({-.16f+.16f*float(i),0,.43f},{.13f,1.9f,.04f},Planks);
    for (int i=0;i<2;++i) g.box({-.25f-.045f*float(i),0,.60f+.17f*float(i)},{.04f,1.9f,.13f},Planks);
}

void nets(Geo g,RGB color,int detail) { // A heap with its floats, 3 m across.
    if (g.fixture({2.6f,1.8f},.8f)) return;
    g.ellipsoid({0,0,.1f},{1.5f,1.05f,.62f},{color,.95f},detail==2 ? 6 : 12,detail==2 ? 3 : 6);
    g.ellipsoid({1,.35f,.05f},{.85f,.8f,.42f},{tint(color,.85f),.95f},detail==2 ? 5 : 10,detail==2 ? 3 : 5);
    if (detail) return;
    for (int i=0;i<11;++i) {
        const float a=float(i)*.62f;
        g.ellipsoid({1.15f*std::cos(a),.72f*std::sin(a),.46f+.05f*float(i%3)},{.12f,.12f,.12f},Buoyant,6,4);
    }
    g.torus({-.9f,-.55f,.3f},{.3f,.2f,1},.42f,.06f,Rope,14,4);
}

void pots(Geo g,int detail) { // Lobster pots, two high.
    if (g.fixture({2.6f,1.6f},1.2f) || detail==2) return;
    for (int i=0;i<5;++i) {
        const V3 p{-.85f+.85f*float(i<3 ? i : i-3)+(i<3 ? 0.f : .42f),0,i<3 ? .3f : .86f};
        g.box(p,{.76f,1.2f,.05f},Planks);
        for (float s:{-1.f,1.f}) for (int k=0;k<(detail ? 2 : 4);++k) g.box(p+V3{s*.36f,(-.5f+float(k)/(detail ? 1.f : 3.f)),.02f},{.04f,.04f,.54f},Planks);
        g.box(p+Up*.02f,{.66f,1.1f,.46f},{0x3f6a4c,.9f});
    }
}

void drums(Geo g,int detail) {
    if (g.fixture({1.4f,1.4f},.95f) || detail==2) return;
    constexpr std::array<RGB,3> paint{0x24507a,0xb5281f,0x3f6a4c};
    for (int i=0;i<3;++i) g.tube({dir(float(i)*Tau/3)*.38f,0},{dir(float(i)*Tau/3)*.38f,.9f},.3f,{paint[std::size_t(i)],.45f,.3f},detail ? 6 : 12);
}

void anchor(Geo g,int detail) { // The old one that marks the entrance, upright on a plinth.
    if (g.fixture({1.6f,3},2.8f)) return;
    g.box({0,0,.25f},{1.6f,3,.5f},Stone);
    g.beam({0,0,.7f},{0,0,3.3f},.22f,.22f,Tar);
    g.beam({0,-.8f,3},{0,.8f,3},.14f,.14f,Tar);
    for (float s:{-1.f,1.f}) {
        g.beam({0,0,.7f},{0,s*.95f,1.15f},.22f,.24f,Tar);
        g.beam({0,s*.95f,1.15f},{0,s*1.2f,1.75f},.2f,.2f,Tar);
    }
    if (detail<2) g.torus({0,0,3.5f},{1,0,0},.24f,.06f,Tar,12,5);
}

// ---- Paving

void ground(Geo g,const Cell& cell,int detail) { // In world space, square by square, so every cell paves its own.
    constexpr float tile=8,Verge=-15; // The lane along the water lies over the edge of the paving.
    const Mat stone=paved(Cover::Pavers,0x8d8b82,.62f),dark=paved(Cover::Setts,0x6d6c68,.66f);
    const auto lay=[&](V2 lo,V2 hi,float lift,Mat m) {
        for (float y=lo.y;y<hi.y;y+=tile) for (float x=lo.x;x<hi.x;x+=tile) {
            const V2 a{x,y},b{std::min(hi.x,x+tile),std::min(hi.y,y+tile)};
            if (!owns(cell,Site.point({(a+b)*.5f,0}).xy())) continue;
            const float z=Shelf+lift;
            g.quad({a,z},{b.x,a.y,z},{b,z},{a.x,b.y,z},m,(b-a)/6,a/6-V2{std::floor(a.x/6),std::floor(a.y/6)});
        }
    };
    using westside::DockYard;
    lay(DockYard.lo,DockYard.hi,.0045f,stone);
    lay({CarPad.x-11,CarPad.y-9},{Verge+.4f,CarPad.y+9},.0085f,dark);
    if (detail==2) return;
    const auto line=[&](V2 a,V2 b,float half,float lift,Mat m) {
        if (!owns(cell,Site.point({(a+b)*.5f,0}).xy())) return;
        const V2 side=right(unit(b-a))*half;
        const float z=Shelf+lift;
        g.quad({a-side,z},{b-side,z},{b+side,z},{a+side,z},m);
    };
    // A line of light around the forecourt of the pad, open to the lane.
    const V2 lo{CarPad.x-10.6f,CarPad.y-8.6f},hi{Verge,CarPad.y+8.6f};
    for (float x=lo.x;x<hi.x-1;x+=3) for (float y:{lo.y,hi.y}) line({x+.4f,y},{std::min(hi.x,x+2.6f),y},.05f,.016f,Cyan);
    for (float y=lo.y;y<hi.y-1;y+=3) line({lo.x,y+.4f},{lo.x,std::min(hi.y,y+2.6f)},.05f,.016f,Cyan);
    for (float y=DockYard.lo.y;y<DockYard.hi.y-1;y+=6) line({DockYard.lo.x+.2f,y},{DockYard.lo.x+.2f,y+6},.2f,.012f,Stone);
}

} // namespace

void gull(Geo g) {
    g.ellipsoid({0,0,.17f},{.2f,.085f,.085f},{0xf2f3f1,.7f,0,.05f},8,5);
    g.ellipsoid({-.06f,0,.2f},{.2f,.095f,.06f},{0x8f99a0,.7f},8,4);
    g.ellipsoid({.16f,0,.27f},{.062f,.05f,.055f},{0xf6f7f5,.7f,0,.05f},7,4);
    g.box({.235f,0,.262f},{.07f,.02f,.022f},Crane);
    g.box({-.27f,0,.18f},{.14f,.07f,.025f},Tar);
    for (float s:{-1.f,1.f}) g.box({.02f,s*.03f,.045f},{.012f,.012f,.09f},Crane);
}

void dockGeometry(Tile& out,const City&,const Cell& cell,int detail) {
    bay::bayGeometry(out,cell,detail);
    // Everything lies within this far of the berth.
    if (len(cellCenter(cell.x,cell.y)-berth().xy())>230) return;
    const Look look{out,detail};
    const Geo site=Geo{out.mesh}.local(Site);
    const auto part=[&](V3 at,float yaw,auto body) {
        Geo g=site.local(at,yaw);
        if (owns(cell,g.frame.origin.xy())) body(g);
    };
    if (look.draws() && !out.mesh.loose) ground(site,cell,detail);

    part({0,NorthPier,0},0,[&](Geo g) {pier(g,look,true,"PIER NORTH");});
    part({0,SouthPier,0},0,[&](Geo g) {pier(g,look,false,"PIER SOUTH");});
    part({0,Berth.y,0},0,[&](Geo g) {landing(g,look);});
    for (V2 run:{V2{458,487.4f},V2{489.9f,498.6f},V2{501.4f,519.6f}}) part({-.36f,run.x,0},0,[&](Geo g) {rail(g,run.y-run.x,detail);});

    // Both piers have their fingers on the side of the basin. What floats there moves by itself close by.
    const bool still=out.mesh.layout || detail==2;
    const Geo world{out.mesh};
    if (!still) launch();
    for (std::size_t i=0;i<basin().fingers.size();++i) {
        const Finger& f=basin().fingers[i];
        if (!owns(cell,f.at.origin.xy())) continue;
        Geo g=world.local(f.at);
        if (!wet(g,{1.1f,9.6f},Afloat,{0,4.6f})) {
            pile(g,{0,9.7f},2.4f,detail);
            if (still) finger(g,f.warm,detail);
        }
        if (still) for (const Moored& boat:basin().boats) if (boat.finger==int(i)) moored(world.local(boat.at),boat,detail);
    }
    if (still) for (const Moored& boat:basin().boats) if (boat.finger<0 && owns(cell,boat.at.origin.xy())) moored(world.local(boat.at),boat,detail);
    for (const Ship& ship:ships()) part({ship.at,0},0,[&](Geo g) {moored(g,ship.vessel,ship.livery,detail);});
    if (look.draws() && !detail) {
        part({28,NorthPier-1.6f,0},0,[&](Geo g) {
            for (float x:{0.f,18.f,37.f,56.f}) rope(g,{x,0,DeckTop+.2f},{x+(x<20 ? 5.f : -5.f),-1.3f,4.2f},.25f,0);
            g.beam({30,.2f,DeckTop+.1f},{30,-1.7f,3.6f},.9f,.08f,Planks);
        });
        part({16,SouthPier+1.6f,0},0,[&](Geo g) {
            for (float x:{0.f,17.f,30.f,54.f}) rope(g,{x,0,DeckTop+.2f},{x+3,1.1f,2.7f},.2f,0);
            for (int i=0;i<14;++i) g.torus({1.5f+4*float(i),.28f,.75f},{0,1,0},.42f,.17f,rubber(),10,5);
        });
    }
    part({97,514.4f,0},0,[&](Geo g) {fuel(g,look);});
    part({0,Slip,0},0,[&](Geo g) {slipway(g,look);});
    part({0,450,0},0,[&](Geo g) {travelLift(g,look);});

    // The quay between the lane along the water and the park.
    part({-29,511,Shelf},0,[&](Geo g) {boathouse(g,look);});
    part({-29.5f,Slip,Shelf},0,[&](Geo g) {shed(g,look);});
    part({-24,416,Shelf},0,[&](Geo g) {harbourMaster(g,look);});
    part({-1.6f,532.4f,Shelf},-.2f,[&](Geo g) {yardCrane(g,detail);});
    part({Bench,Shelf},0,[&](Geo g) {bench(g,detail);});
    part({-17.4f,464.4f,Shelf},0,[&](Geo g) {anchor(g,detail);});
    part({-20.5f,511,Shelf},0,[&](Geo g) {terrace(g,look);});
    part({-24.2f,534.4f,Shelf},.35f,[&](Geo g) {forklift(g,detail);});
    part({-37.6f,459.5f,Shelf},.5f*Pi,[&](Geo g) {rack(g,detail);});
    if (look.draws() && !detail) for (V3 p:{V3{24,NorthPier+1.72f,2.8f},V3{75.3f,NorthPier-1.72f,2.8f},V3{54.4f,SouthPier-1.72f,2.8f},
             V3{-.36f,466.2f,Shelf+1.13f},V3{-.36f,508.7f,Shelf+1.13f},V3{103.6f,520.7f,DeckTop+.02f}})
        part(p,p.x+p.y,[&](Geo g) {gull(g);});
    for (V3 p:{V3{-17.6f,530,0},V3{-21.2f,530.6f,.2f},V3{-36.5f,524.6f,.1f},V3{-3.2f,526.6f,1.5f}})
        part({p.x,p.y,Shelf},p.z,[&](Geo g) {fishBoxes(g,Rng{siteSeed({p.x*8,p.y*8})},detail);});
    for (V3 p:{V3{-26.4f,529.6f,.4f},V3{-3.4f,540.4f,1.2f},V3{-37.5f,434.5f,.8f}})
        part({p.x,p.y,Shelf},p.z,[&](Geo g) {nets(g,p.y<500 ? 0x2a5f86 : 0x2f6f62,detail);});
    for (V3 p:{V3{-30.8f,529.4f,.1f},V3{-34.6f,529.8f,-.2f},V3{-3.f,416.5f,1.6f}}) part({p.x,p.y,Shelf},p.z,[&](Geo g) {pots(g,detail);});
    for (V2 p:{V2{-40.6f,530},V2{-16.8f,534.6f},V2{-38,427}}) part({p,Shelf},0,[&](Geo g) {drums(g,detail);});
    part({-33.5f,440,Shelf},.2f,[&](Geo g) {
        if (g.fixture({11.4f,3.2f},3)) return;
        cradle(g,8,3.2f,detail);
        drydocked(g.local({0,0,.56f}),0x7f2730,detail);
    });
    for (float y:{407.f,432.f,458.5f,497.6f,522.8f,552.f}) part({-13.2f-.0205f*(y-380),y,Shelf},.5f*Pi,[&](Geo g) {quayLamp(g,detail);});
    // Around the pad low posts mark the corners, wide enough for any car.
    for (V2 p:{V2{-34.2f,469.6f},V2{-34.2f,486.4f},V2{-15.2f,486.4f}}) part({p,Shelf},0,[&](Geo g) {bollard(g);});

    if (!out.mesh.layout && detail<2 && owns(cell,Site.point({40,Berth.y,0}).xy()))
        out.lights.push_back({Site.point({46,Walkway,9}),0xffe0b4,30,9000,unit(V3{0,-.25f,-1}),66});
}

Frame afloat(const Frame& rest,float length,float half,const Sea& sea,double time,float turn,float share) {
    if (share<=0) return rest;
    const auto wave=[&](double period,float shift) {return std::sin(float(std::fmod(time,period)/period)*Tau+shift);};
    const auto z=[&](float x,float y) {return sea.at(rest.point({x,y,0}).xy()).z;};
    const float run=.36f*length,arm=.8f*half,light=clamp(9/length,.55f,1.15f); // Heavy ones answer less.
    const float bow=z(run,0),stern=z(-run,0),port=z(0,-arm),starboard=z(0,arm);
    const float heave=.25f*(bow+stern+port+starboard)+.018f*wave(4.1,turn)+.012f*wave(2.7,2*turn);
    const float pitch=(bow-stern)/(2*run)+.007f*wave(3.3,turn+1)*light;
    const float roll=(port-starboard)/(2*arm)+(.020f*wave(2.2+.12*length,turn)+.008f*wave(6.3,turn+2))*light;
    return rest.compose(pose(Up*(share*clamp(heave,-.8f,.9f)),0,share*clamp(light*pitch,-.10f,.10f),share*clamp(light*roll,-.13f,.13f)));
}

void moorings(Mesh& out,const Sea& sea,V3 observer,double time,int detail) {
    const Fleet* fleet=launched.load(std::memory_order_acquire);
    if (!fleet || len2(observer.xy()-berth().xy())>1100.f*1100.f) return; // From there on the skyline shows them.
    const Geo world{out};
    const auto wave=[&](double period,float shift) {return std::sin(float(std::fmod(time,period)/period)*Tau+shift);};
    const auto calm=[](float far) {return smooth(290,220,far);}; // Beyond that the tiles may show the same boats, at rest.
    std::vector<Frame> fingers;
    for (std::size_t i=0;i<basin().fingers.size();++i) {
        // Hinged at the pier. The far end rises and falls along its pile.
        const Frame& rest=basin().fingers[i].at;
        const float far=len(rest.point({0,5,0}).xy()-observer.xy());
        const float lift=far<290 ? calm(far)*clamp(.85f*sea.at(rest.point({0,8,0}).xy()).z+.022f*wave(3.7,1.9f*float(i)),-.5f,.6f) : 0.f;
        fingers.push_back(rest.compose(pose({},0,0,-lift/9.6f)));
        out.append(fleet->fingers[i][far>150 ? 2 : far>40 || detail ? 1 : 0],fingers.back());
    }
    // Only the two closest models show all their parts.
    std::array<float,2> close{28,28};
    for (const Moored& boat:basin().boats) if (boat.craft!=Yacht)
        if (const float far=len(boat.at.origin.xy()-observer.xy()); far<close[1]) close=far<close[0] ? std::array{far,close[0]} : std::array{close[0],far};
    for (std::size_t i=0;i<basin().boats.size();++i) {
        const Moored& boat=basin().boats[i];
        const float far=len(boat.at.origin.xy()-observer.xy()),share=calm(far);
        const Frame now=afloat(boat.at,boat.length,boat.half,sea,time,1.7f*float(i),share);
        out.append(fleet->boats[i][far>150 ? 2 : detail || (boat.craft==Yacht ? far>36 : far>close[1] || far>=28 || (far>close[0] && far>11)) ? 1 : 0],now);
        if (far>60 || detail || boat.finger<0) continue;
        // Her lines run from the cleats of the finger to her rail and give with her.
        const float rail=boat.craft==Yacht ? .09f*boat.length+.3f : freeboard(hullOf(Vessel(boat.craft)))+.1f;
        const V3 inward=basin().fingers[std::size_t(boat.finger)].at.x*boat.side;
        const float in=dot(boat.at.y,inward)>0 ? -1.f : 1.f;
        for (float y:{2.2f,7.6f}) {
            const float along=clamp((y<4 ? 3.4f : 6.6f)-boat.reach,-.33f*boat.length,.33f*boat.length);
            const float x=dot(boat.at.x,basin().fingers[std::size_t(boat.finger)].at.y)>0 ? along : -along;
            rope(world,fingers[std::size_t(boat.finger)].point({boat.side*.42f,y,Afloat+.12f}),now.point({x,in*.86f*boat.half,rail}),.12f,0);
        }
    }
    if (detail<2) for (const auto& dish:fleet->dishes) if (len2(dish.ship.origin.xy()-observer.xy())<1000.f*1000.f)
        out.append(dish.part.mesh,dish.ship.compose(partFrame(dish.part,{},time)));
}

} // namespace night::dock

#include "NSMesh.h"
#include "NSSkyport.h"
#include <span>
#include <string>

// The Skyport's two garages: six floors and an open roof each, all level except the ways up.
// Garage 1 climbs along its long walls, eastbound on the north side and westbound on the south, two floors a lap.
// Garage 2 winds around a planted well, one floor a turn. Every ramp starts and ends level, so no wheel meets an edge.
namespace night {
namespace {

using skyport::Garages;
constexpr int Roof=6;
constexpr float Paving=6; // The street block around each garage is filled level with its walks.
constexpr float Storey=3.6f, Slab=.34f, Guard=1.1f, Half=.12f; // Guard walls: height and half thickness.
constexpr V2 Reach=Garages[0].half, Wall=Reach-V2{.5f,.5f};    // Deck edge and the centre line of its walls.
constexpr float BayEdge=30, RampHalf=38, RampEase=15;          // Garage 1: ramps run between BayEdge and the wall.
constexpr V2 Hub{31,0};                                        // Garage 2: centre of the helix, where its floors end,
constexpr float FloorEnd=7, Inner=16, Outer=30;                // and the driving width of the ring.
constexpr float Landing=radians(40), Turn=Tau-2*Landing, TurnEase=radians(48);

// One storey over the run, with parabolic grades at both ends.
float climb(float s,float run,float ease,float* grade=nullptr) {
    const float steep=Storey/(run-ease),left=run-s;
    if (grade) *grade=steep*sat(std::min(s,left)/ease);
    if (s<ease) return .5f*steep*s*s/ease;
    if (left<ease) return Storey-.5f*steep*left*left/ease;
    return steep*(s-.5f*ease);
}

// Angle around the hub from the middle of the landing, in the direction of the climb.
float around(V2 d) {
    const float a=heading(d)-Pi;
    return a<0 ? a+Tau : a;
}

// Every slab over a point, in metres above the paving. The floor under the foot of a ramp is only a ceiling.
template<class Emit>
void slabs(int garage,V2 p,Emit emit) {
    if (std::abs(p.x)>Reach.x || std::abs(p.y)>Reach.y) return;
    if (garage==0) {
        const bool bay=std::abs(p.y)>BayEdge && std::abs(p.x)<RampHalf;
        if (bay) {
            const float east=p.y<0 ? 1.f : -1.f;
            float grade;
            const float rise=climb(RampHalf+east*p.x,2*RampHalf,RampEase,&grade);
            for (int k=p.y<0 ? 0 : 1;k<Roof;k+=2) emit(k*Storey+rise,V2{east*grade,0},true);
        }
        for (int k=bay && p.y<0 ? 1 : 0;k<=Roof;++k)
            if (!bay || !k || (k%2==0)==(p.y<0)) emit(k*Storey,V2{},!bay || !k || k==Roof);
        return;
    }
    const V2 d=p-Hub;
    const float r=len(d),a=around(d);
    if (p.x>FloorEnd && (r<Inner-2*Half || r>Outer+2*Half)) return;
    if (p.x<=FloorEnd || a<=Landing || a>=Tau-Landing) {
        for (int k=0;k<=Roof;++k) emit(k*Storey,V2{},true);
        return;
    }
    float grade;
    const float rise=climb(a-Landing,Turn,TurnEase,&grade);
    for (int k=0;k<Roof;++k) emit(k*Storey+rise,right(d)*(grade/(r*r)),true);
}

template<class Emit>
void decks(V3 p,Emit emit) {
    for (int i=0;i<int(Garages.size());++i) {
        const V2 local=p.xy()-Garages[i].center;
        slabs(i,local,[&](float z,V2 slope,bool open) {emit(i,local,Paving+z,slope,open);});
    }
}

} // namespace

bool City::garageHeight(V3 p,float& z,V2* slope) const {
    float best=1;
    decks(p,[&](int,V2,float deck,V2 grade,bool open) {
        const float gap=std::abs(deck-p.z);
        if (!open || gap>best) return;
        best=gap;
        z=deck;
        if (slope) *slope=grade;
    });
    return best<1;
}

float City::garageCover(V3 p) const {
    float depth=0;
    for (const Garage& room:night::Garages)
        if (depth=room.depth(p.xy()); depth>0) return std::abs(p.z-room.pad.p.z)<5 ? depth : 0;
    decks(p,[&](int garage,V2 local,float deck,V2,bool) {
        if (deck<p.z+.5f) return;
        const V2 in=Reach-V2{std::abs(local.x),std::abs(local.y)};
        const float r=len(local-Hub);
        depth=garage && local.x>FloorEnd ? std::min(r-Inner,Outer-r) : garage && local.x>0 ? in.y : std::min(in.x,in.y);
        depth=std::max(.1f,depth);
    });
    return depth;
}

bool City::garageSlab(V3 p,float margin) const {
    bool inside=false;
    decks(p,[&](int,V2,float deck,V2,bool) {inside|=p.z<deck+margin && p.z>deck-Slab-margin;});
    return inside;
}

namespace {

// Straight wall from a to b, solid from its lower foot to the height above its upper one.
void barrier(Geo g,V3 a,V3 b,float height=Guard,float thick=2*Half) {
    const V3 low{((a+b)*.5f).xy(),std::min(a.z,b.z)};
    const V2 run=(b-a).xy();
    g.local(low,heading(run)).fixture({len(run),thick},height+std::abs(b.z-a.z));
}

// Upper floors stand behind a full height screen. The roof keeps its low wall.
void edge(Geo g,V2 a,V2 b) {
    barrier(g,V3{a,Storey},V3{b,Storey},(Roof-1)*Storey-Slab);
    barrier(g,V3{a,Roof*Storey},V3{b,Roof*Storey});
}

void groundWall(Geo g,int garage,float y,float from,float to) {
    float x=from;
    if (y>0) {
        std::array<float,2> gates;
        for (int i=0;i<2;++i) gates[i]=skyport::GarageGates[garage][i].x-Garages[garage].center.x;
        std::sort(gates.begin(),gates.end());
        for (float gate:gates) {
            barrier(g,{x,y,0},{gate-.5f*skyport::GateWidth,y,0});
            x=gate+.5f*skyport::GateWidth;
        }
    }
    barrier(g,{x,y,0},{to,y,0});
}

void rampSolids(Geo g) {
    constexpr int parts=18;
    constexpr float step=2*RampHalf/parts;
    for (float side:{-1.f,1.f}) {
        const auto at=[&](float s,float y,float base) {
            return V3{-side*(s-RampHalf),side*y,base+climb(s,2*RampHalf,RampEase)};
        };
        for (int k=side<0 ? 0 : 1;k<Roof;k+=2) {
            const float base=k*Storey;
            for (int i=0;i<parts;++i) {
                const float s=i*step;
                barrier(g,at(s,BayEdge,base),at(s+step,BayEdge,base));
                barrier(g,at(s,Wall.y,base),at(s+step,Wall.y,base));
                // Close the wedge below the ramp towards the bays.
                const float under=at(s,0,0).z;
                if (under>.3f) barrier(g,{at(s,BayEdge,0).xy(),base},{at(s+step,BayEdge,0).xy(),base},under);
            }
            const float top=-side*RampHalf;
            barrier(g,{top,side*BayEdge,base},{top,side*Wall.y,base},Storey-Slab);
            // Around the opening in the floor above.
            barrier(g,{-top,side*BayEdge,base+Storey},{-top,side*Wall.y,base+Storey});
            barrier(g,{-RampHalf,side*BayEdge,base+Storey},{RampHalf,side*BayEdge,base+Storey});
        }
    }
}

// Panels around the ring: the climb, then the level landing that opens onto the floors.
constexpr int Arcs=36, LandingArcs=9;
const float Mouth=std::acos((Hub.x-FloorEnd)/Outer); // The outer wall stops where the ring meets the floors.
V3 ring(float a,float r,float z) {return V3{Hub+dir(Pi+a)*r,z};}
float arc(int i) {return Landing+Turn*float(i)/Arcs;}
float lift(int i) {return climb(Turn*float(i)/Arcs,Turn,TurnEase);}

void ringSolids(Geo g) {
    for (int k=0;k<=Roof;++k) {
        const float base=k*Storey;
        for (int i=0;i<Arcs && k<Roof;++i) for (float r:{Inner-Half,Outer+Half}) {
            const V3 from=ring(arc(i),r,base+lift(i)),to=ring(arc(i+1),r,base+lift(i+1));
            barrier(g,from,to);
            // Only the lens can pass over the outer wall. Outside stand the blades.
            if (r>Outer) g.local((from+to)*.5f,heading((to-from).xy())).roof({0,0,.5f*(Guard+Storey-Slab)},{len(to-from),2*Half,Storey-Slab-Guard});
            if (k==0 && lift(i)>.3f) barrier(g,ring(arc(i),r,0),ring(arc(i+1),r,0),lift(i));
        }
        for (int i=0;i<LandingArcs;++i)
            barrier(g,ring(lerp(-Landing,Landing,float(i)/LandingArcs),Inner-Half,base),
                    ring(lerp(-Landing,Landing,float(i+1)/LandingArcs),Inner-Half,base));
        for (float side:{-1.f,1.f}) barrier(g,ring(side*Mouth,Outer+Half,base),ring(side*Landing,Outer+Half,base));
    }
    // The ring ends at a wall under its first turn and above its last.
    barrier(g,ring(-Landing,Inner,0),ring(-Landing,Outer,0),Storey-Slab);
    barrier(g,ring(Landing,Inner,Roof*Storey),ring(Landing,Outer,Roof*Storey));
}

void solids(Geo g,int garage) {
    const float end=garage ? FloorEnd-Half : Wall.x;
    for (float side:{-1.f,1.f}) {
        const float y=side*Wall.y;
        groundWall(g,garage,y,-Wall.x,end);
        if (garage) edge(g,{-Wall.x,y},{end,y});
        else for (float wing:{-1.f,1.f}) edge(g,{wing*RampHalf,y},{wing*Wall.x,y});
    }
    barrier(g,{-Wall.x,-Wall.y,0},{-Wall.x,Wall.y,0});
    edge(g,{-Wall.x,-Wall.y},{-Wall.x,Wall.y});
    if (garage) {
        const float mouth=std::sqrt(Outer*Outer-(Hub.x-FloorEnd)*(Hub.x-FloorEnd));
        for (float side:{-1.f,1.f}) {
            barrier(g,{end,side*mouth,0},{end,side*Wall.y,0});
            edge(g,{end,side*mouth},{end,side*Wall.y});
        }
        ringSolids(g);
    } else {
        barrier(g,{Wall.x,-Wall.y,0},{Wall.x,Wall.y,0});
        edge(g,{Wall.x,-Wall.y},{Wall.x,Wall.y});
        barrier(g,{-RampHalf,-Wall.y,Roof*Storey},{RampHalf,-Wall.y,Roof*Storey});
        // A clear lane passes behind the bays where no ramp fills it.
        barrier(g,{-RampHalf,BayEdge,0},{RampHalf,BayEdge,0});
        barrier(g,{-RampHalf,-BayEdge,Roof*Storey},{RampHalf,-BayEdge,Roof*Storey});
        rampSolids(g);
    }
}

// Finishes. Interiors carry some glow of their own, as if lit by the ceilings.
constexpr Mat dry(RGB color,float rough,float glow) {
    Mat m{color,rough,0,glow,Surface::Concrete};
    m.shelter=255;
    return m;
}
constexpr Mat resin=dry(0x59626b,.27f,.26f), lane=dry(0x2f363e,.22f,.26f), plaster=dry(0xa4adb2,.62f,.34f), ceilingCoat=dry(0x7d878e,.74f,.60f);
constexpr Mat paving{0x60686e,.55f,0,0,Surface::Concrete}, tarmac{0x868b92,.46f,0,0,Surface::Asphalt};
constexpr Mat shell{0xc3ccd0,.34f,.12f,.05f}, shellShade{0x4e5a63,.42f,.3f}, metal=steel(0x8f9ca5,.34f), dark=steel(0x222a33,.5f);
constexpr Mat paint{0xe4e6da,.45f,0,.10f,Surface::Marking}, amber{0xf0ad35,.45f,0,.14f,Surface::Marking};
constexpr RGB tube=0xe6f1ff;
constexpr std::array<RGB,2> Neon{0x35d6ff,0xff3f8e};                                                        // One colour per garage,
constexpr std::array<RGB,Roof+1> Tone{0x35d6ff,0x5dff9b,0xffd23f,0xff8038,0xff4668,0xb574ff,0xf1f6ff};       // one per level.

void sheet(Geo g,V2 lo,V2 hi,float z,Mat m,float repeat=4) {
    if (hi.x<=lo.x || hi.y<=lo.y) return;
    g.quad({lo,z},{hi.x,lo.y,z},{hi,z},{lo.x,hi.y,z},m,(hi-lo)/repeat,lo/repeat);
}
void underside(Geo g,V2 lo,V2 hi,float z,Mat m,float repeat=4) {
    if (hi.x<=lo.x || hi.y<=lo.y) return;
    g.quad({lo.x,hi.y,z},{hi,z},{hi.x,lo.y,z},{lo,z},m,(hi-lo)/repeat,lo/repeat);
}
// Upright panel between two edges, seen from the left of a to b.
void upright(Geo g,V3 a,V3 b,V2 below,float above,Mat m) {
    const float run=len((b-a).xy());
    g.quad(a-Up*below.x,b-Up*below.y,b+Up*above,a+Up*above,m,{run/3,(above+below.x)/3});
}

struct ParkingDecks {
    Tile& out;
    const City& city;
    Geo g;
    int index,detail;
    RGB neon() {return Neon[index];}
    bool near() {return !detail;}

    void lamp(V3 p,float power,float radius=11,float height=3.1f,RGB color=tube) {
        out.lights.push_back({g.frame.point(p),color,radius,power,-Up,78,height});
    }

    // Low wall with its face on the driving side, a handrail, and a line of light at the foot and under the outer lip.
    // The normals point to the driving side at either end. The drop is how far the outer face hangs below the deck.
    void parapet(V3 a,V3 b,V2 na,V2 nb,V2 drop,RGB tone,Mat back=shell,bool lip=true) {
        if (cross((b-a).xy(),na)>0) {std::swap(a,b); std::swap(na,nb); std::swap(drop.x,drop.y);}
        const V3 u{na*Half,0},v{nb*Half,0};
        upright(g,b-v,a-u,{drop.y,drop.x},Guard,back);
        if (detail==2) return;
        upright(g,a+u,b+v,{},Guard,plaster);
        g.quad(a+u+Up*Guard,b+v+Up*Guard,b-v+Up*Guard,a-u+Up*Guard,near() ? shell : plaster);
        const auto line=[&](V3 p,V3 q,V3 across,float z,float height,float power) {
            g.quad(p+across+Up*z,q+across+Up*z,q+across+Up*(z+height),p+across+Up*(z+height),lit(tone,power));
        };
        if (near()) line(a+u,b+v,V3{na*.012f,0},.16f,.055f,2.6f);
        if (lip) g.quad(b-v-V3{nb*.02f,drop.y-.05f},a-u-V3{na*.02f,drop.x-.05f},
                        a-u-V3{na*.02f,drop.x-.17f},b-v-V3{nb*.02f,drop.y-.17f},lit(neon(),3.4f));
        if (!near()) return;
        const V3 rail=Up*(Guard+.13f);
        g.tube(a+rail,b+rail,.03f,metal,4,false);
    }
    void parapet(V2 a,V2 b,V2 inward,float z,RGB tone,Mat back=shell,bool lip=true) {
        parapet({a,z},{b,z},inward,inward,{Slab,Slab},tone,back,lip);
    }

    // Ceiling tube with its pool of light on the deck below.
    void strip(V3 a,V3 b,V2 headroom,float half=3.4f) {
        if (detail==2) return;
        const V3 along=unit(b-a);
        const V3 side{right(unit(along.xy())),0};
        const V3 w=side*.075f;
        if (near()) g.beam(a,b,.26f,.09f,dark);
        const V3 low=Up*.055f;
        g.quad(a+w-low,b+w-low,b-w-low,a-w-low,lit(tube,7.5f));
        if (!near()) return;
        constexpr float across[]{-1,-.45f,.45f,1},length[]{0,.12f,.88f,1};
        const auto start=std::uint32_t(g.mesh.vertices.size());
        for (int i=0;i<4;++i) for (int j=0;j<4;++j) {
            const bool rim=i%3==0 || j%3==0;
            g.vertex(lerp(a,b,length[i])+side*(across[j]*half)-Up*(lerp(headroom.x,headroom.y,length[i])-.022f),Up,{length[i],across[j]},
                     {tube,.5f,0,rim ? 0.f : .15f,Surface::Spill});
            if (!i || !j) continue;
            const auto k=start+4*i+j;
            g.face(k-5,k-1,k);
            g.face(k-5,k,k-4);
        }
    }

    void floorText(V2 p,V2 ahead,std::string_view text,float height,Mat m,float z) {
        g.text({p,z+.02f},{right(ahead),0},{ahead,0},text,height,m,.62f);
    }
    // Slim arrow along a grade. The point is its tail.
    void arrow(V3 p,V3 ahead,float length,Mat m,float lean=0) {
        const V3 side{right(unit(ahead.xy())),0},tip=p+ahead*length+side*lean;
        const V3 neck=p+ahead*(length*.55f)+side*(lean*.35f);
        const V3 rise=Up*.018f;
        p+=rise;
        g.quad(p-side*.09f,neck-side*.09f+rise,neck+side*.09f+rise,p+side*.09f,m);
        g.tri(neck-side*.36f+rise,tip+rise,neck+side*.36f+rise,m);
    }

    void column(V2 p,int k,float top) {
        const float z=k*Storey;
        const int sides=near() ? 8 : 4;
        g.cone({p,z},{p,z+top-.55f},.24f,.24f,plaster,sides,false);
        g.cone({p,z+top-.55f},{p,z+top},.24f,near() ? .74f : .3f,plaster,sides,false);
        if (near()) g.cone({p,z+1.42f},{p,z+1.72f},.255f,.255f,lit(Tone[k],1.5f),sides,false);
    }

    // Glazed lift lobby on every floor, with a lantern on the roof.
    void lifts(V2 p,V2 half) {
        const float top=Roof*Storey+3.5f;
        if (detail==2) {
            g.box({p,top*.5f},{2*half.x,2*half.y,top},{0x9fb6c2,.3f,.2f,.35f});
            return;
        }
        for (int k=0;k<=Roof;++k) {
            const float z=k*Storey,clear=k==Roof ? 3.3f : Storey-Slab;
            for (int side=0;side<4;++side) {
                const V2 out2=dir(side*.5f*Pi);
                const float reach=side%2 ? half.y : half.x,width=side%2 ? half.x : half.y;
                Geo wall=g.local({p+out2*reach,z},side*.5f*Pi);
                // Local +X leaves the wall, +Y runs to its right.
                const V3 read{0,-1,0};
                wall.quad({0,-width,clear-.52f},{0,width,clear-.52f},{0,width,clear},{0,-width,clear},dark);
                wall.interior({.01f,0,.5f*(clear-.42f)},read,side%2 ? 12+(k+side)%4 : 8+(k+side)%4,2*width-.3f,clear-.62f,2.6f);
                if (!near()) continue;
                wall.box({.03f,0,.05f},{.1f,2*width,.1f},dark);
                for (float y:{-width,-.33f*width,.33f*width}) wall.box({.05f,y+.04f,.5f*clear},{.09f,.075f,clear},metal);
                wall.text({.03f,0,clear-.25f},read,Up,k==Roof ? "LIFTS  ROOF" : k ? "LIFTS  L"+std::to_string(k) : "LIFTS  G",.34f,lit(Tone[k],3.2f));
            }
        }
        g.box({p,top},{2*half.x+1.4f,2*half.y+1.4f,.3f},shell);
        for (float side:{-1.f,1.f}) {
            const V3 y{0,side*(half.y+.71f),0},x{side*(half.x+.71f),0,0};
            g.box(V3{p,top}+y,{2*half.x+1.44f,.03f,.09f},lit(neon(),3.6f));
            g.box(V3{p,top}+x,{.03f,2*half.y+1.44f,.09f},lit(neon(),3.6f));
        }
    }

    // Blades stand on the deck edges and lean in and out like a swell. Every third carries a light on its leading edge.
    void blade(V2 foot,V2 outward,float phase,int i) {
        const float low=Storey-Slab,top=Roof*Storey+Guard+1.7f+1.1f*std::sin(.31f*phase);
        const V3 n{outward,0},t{right(outward)*.045f,0};
        const auto depth=[&](float z) {return .72f+.44f*std::sin(.55f*phase+.17f*z);};
        const int parts=detail ? 1 : 3;
        const Mat skin{0xb3bfc6,.31f,.62f,.04f};
        const bool bright=i%3==0;
        for (int j=0;j<parts;++j) {
            const float z0=lerp(low,top,float(j)/parts),z1=lerp(low,top,float(j+1)/parts);
            const V3 a=V3{foot,z0},b=V3{foot,z1},c=b+n*depth(z1),d=a+n*depth(z0);
            g.quad(d+t,a+t,b+t,c+t,skin);
            g.quad(a-t,d-t,c-t,b-t,skin);
            g.quad(d-t,d+t,c+t,c-t,bright ? lit(neon(),2.1f) : skin);
            g.quad(a+t,a-t,b-t,b+t,skin);
            if (j+1==parts) g.quad(b-t,c-t,c+t,b+t,skin);
        }
    }
    void blades(V2 a,V2 b,V2 outward,float& phase) {
        if (detail==2) return;
        const float run=len(b-a);
        const int count=std::max(1,int(run/(detail ? 4.2f : 2.1f)));
        for (int i=0;i<count;++i) blade(lerp(a,b,(i+.5f)/count),outward,phase+run*(i+.5f)/count*.12f,detail ? 0 : i);
        phase+=run*.12f;
    }

    // The name in tubes on a dark board, readable from the road on that side.
    void sign(V2 p,float side) {
        const float yaw=side*.5f*Pi;
        Geo board=g.local({p,Storey*2+4.2f},yaw);
        const V3 read{0,-1,0};
        board.box({-.2f,0,0},{.4f,11,7.2f},dark);
        const Mat glow=lit(neon(),5.f);
        board.text({.03f,0,.75f},read,Up,index ? "P2" : "P1",5.6f,glow,.8f);
        board.text({.03f,0,-2.75f},read,Up,"SKYPORT PARKING",.86f,lit(0xf4f8ff,3.6f),.72f);
        for (float z:{-3.45f,3.45f}) board.box({.03f,0,z},{.06f,10.7f,.09f},glow);
        for (float y:{-5.35f,5.35f}) board.box({.03f,y,0},{.06f,.09f,6.99f},glow);
    }

    // Decks, soffits and low walls. A bay over an arriving ramp stays open.
    bool open(int k,float side) {return !index && k && (k%2==1)==(side<0) && (side>0 || k<Roof);}
    void floors() {
        const float end=index ? FloorEnd : Reach.x;
        for (int k=0;k<=Roof;++k) {
            const float z=k*Storey+(k ? 0.f : .012f);
            Mat top=k==Roof ? paving : resin;
            const auto plate=[&](V2 lo,V2 hi) {
                sheet(g,lo,hi,z,top);
                if (k) underside(g,lo,hi,z-Slab,ceilingCoat);
            };
            if (index) plate({-Reach.x,-Reach.y},{end,Reach.y});
            else {
                plate({-Reach.x,-BayEdge},{Reach.x,BayEdge});
                for (float side:{-1.f,1.f}) {
                    const float lo=side<0 ? -Reach.y : BayEdge,hi=side<0 ? -BayEdge : Reach.y;
                    if (open(k,side) || (!k && side<0)) {
                        plate({-Reach.x,lo},{-RampHalf,hi});
                        plate({RampHalf,lo},{Reach.x,hi});
                    } else plate({-Reach.x,lo},{Reach.x,hi});
                }
            }
            // Low walls on the edges, with the ground floor wall broken at the gates.
            for (float side:{-1.f,1.f}) {
                const V2 in{0,-side};
                const float y=side*Wall.y;
                if (!k && side>0) {
                    float x=-Wall.x;
                    std::array<float,2> gates;
                    for (int i=0;i<2;++i) gates[i]=gate(i);
                    std::sort(gates.begin(),gates.end());
                    for (float at:gates) {
                        parapet(V2{x,y},V2{at-.5f*skyport::GateWidth,y},in,0,Tone[0],shellShade,false);
                        x=at+.5f*skyport::GateWidth;
                    }
                    parapet(V2{x,y},V2{index ? end-Half : Wall.x,y},in,0,Tone[0],shellShade,false);
                } else if (!index && (open(k,side) || open(k+1,side))) {
                    for (float wing:{-1.f,1.f}) parapet(V2{wing*RampHalf,y},V2{wing*Wall.x,y},in,z,Tone[k],k ? shell : shellShade,k>0);
                } else parapet(V2{-Wall.x,y},V2{index ? end-Half : Wall.x,y},in,z,Tone[k],k ? shell : shellShade,k>0);
            }
            parapet(V2{-Wall.x,-Wall.y},V2{-Wall.x,Wall.y},{1,0},z,Tone[k],k ? shell : shellShade,k>0);
            if (index) {
                const float mouth=Outer*std::sin(Mouth);
                for (float side:{-1.f,1.f}) parapet(V2{end-Half,side*mouth},V2{end-Half,side*Wall.y},{-1,0},z,Tone[k],k ? shell : shellShade,k>0);
            } else parapet(V2{Wall.x,-Wall.y},V2{Wall.x,Wall.y},{-1,0},z,Tone[k],k ? shell : shellShade,k>0);
        }
    }

    // Garage 1. Ramps climb behind a solid wall that carries the number of the floor they leave.
    void ramps() {
        constexpr std::array<float,11> cuts{0,3.75f,7.5f,11.25f,RampEase,38,61,64.75f,68.5f,72.25f,76};
        for (float side:{-1.f,1.f}) for (int k=side<0 ? 0 : 1;k<Roof;k+=2) {
            const float base=k*Storey;
            const V2 in{0,-side};
            const auto at=[&](float s,float y) {return V3{-side*(s-RampHalf),side*y,base+climb(s,2*RampHalf,RampEase)};};
            for (std::size_t i=0;i+1<cuts.size();++i) {
                const float s=cuts[i],e=cuts[i+1];
                const V3 a=at(s,BayEdge),b=at(e,BayEdge),c=at(e,Reach.y),d=at(s,Reach.y);
                const Mat top=k+1==Roof ? tarmac : lane;
                const V2 repeat{(e-s)/4,(Reach.y-BayEdge)/4},shift{s/4,0};
                const V3 low=Up*Slab;
                g.quad(d,c,b,a,top,repeat,shift);
                if (k) g.quad(a-low,b-low,c-low,d-low,ceilingCoat,repeat,shift);
                parapet(at(s,Wall.y),at(e,Wall.y),in,in,{Slab,Slab},Tone[k]);
                parapet(at(s,BayEdge),at(e,BayEdge),-in,-in,{a.z-base,b.z-base},Tone[k],plaster,false);
            }
            const float top=-side*RampHalf;
            const V3 p{top,side*BayEdge,base},q{top,side*Reach.y,base};
            // The closed end under the top of the ramp faces the turning lane.
            upright(g,q,p,{},Storey-Slab,plaster);
            parapet(V2{-top,side*BayEdge},V2{-top,side*Wall.y},{side,0},base+Storey,Tone[k+1],plaster,false);
            parapet(V2{-RampHalf,side*BayEdge},V2{RampHalf,side*BayEdge},in,base+Storey,Tone[k+1],plaster,false);
            if (detail==2) continue;
            const V3 read{0,side,0};
            const std::string name=k ? "L"+std::to_string(k) : "G";
            g.text({top-side*.03f,side*36,base+1.85f},read,Up,name,2.1f,lit(Tone[k],3.2f),.7f);
            g.box({top-side*.03f,side*36,base+.52f},{.05f,9.4f,.09f},lit(Tone[k],3.2f));
            // The wall towards the bays, high enough for a figure only at the top of the climb.
            g.text({-side*27.f,side*(BayEdge-Half-.03f),base+2.f},{-side,0,0},Up,name,1.7f,lit(Tone[k],2.6f),.7f);
            if (k+1<Roof) for (int i=0;i<5;++i) {
                const V3 a=at(6+i*13.f,36),b=at(16+i*13.f,36);
                const float ceiling=base+2*Storey-Slab-.1f;
                strip({a.xy(),ceiling},{b.xy(),ceiling},{ceiling-a.z,ceiling-b.z});
            }
            if (k+1<Roof) for (float s:{18.f,56.f}) {
                const V3 deck=at(s,36);
                lamp({deck.xy(),base+2*Storey-Slab-.2f},7000,18,2*Storey-Slab-.2f-(deck.z-base));
            }
            for (int i=0;i<3;++i) {
                const float s=14+i*22.f;
                const V3 ahead=unit(at(s+.5f,36)-at(s-.5f,36));
                arrow(at(s,33.2f),ahead,3.2f,paint);
                arrow(at(s+4,38.6f),-ahead,3.2f,paint);
            }
            if (near()) for (float s=3;s<73;s+=6) {
                V3 a=at(s,35.92f)+Up*.016f,b=at(s+3,35.92f)+Up*.016f;
                const V3 w{0,.16f,0};
                if (side<0) std::swap(a,b);
                g.quad(a,a+w,b+w,b,amber);
            }
        }
    }

    // Garage 2. One turn of the ring for every floor, around the open well.
    void helix() {
        const int step=detail==2 ? 4 : detail+1,part=detail ? 3 : 1;
        for (int k=0;k<=Roof;++k) {
            const float base=k*Storey+(k ? 0.f : .012f);
            // The landing continues the floor up to the well.
            for (int i=0;i<LandingArcs;i+=part) {
                const float a=lerp(-Landing,Landing,float(i)/LandingArcs),b=lerp(-Landing,Landing,float(i+part)/LandingArcs);
                const auto rim=[&](float t) {return clamp((Hub.x-FloorEnd)/std::cos(t),Inner,Outer+2*Half);};
                const V3 p=ring(a,Inner-Half,base),q=ring(b,Inner-Half,base),u=ring(b,rim(b),base),v=ring(a,rim(a),base);
                const Mat top=k==Roof ? paving : resin;
                g.quad(p,v,u,q,top,{2,2});
                if (k) g.quad(q-Up*Slab,u-Up*Slab,v-Up*Slab,p-Up*Slab,ceilingCoat,{2,2});
                if (detail<2) parapet(p,q,dir(Pi+a),dir(Pi+b),{Slab,Slab},Tone[k]);
            }
            for (float side:{-1.f,1.f}) parapet(ring(side*Mouth,Outer+Half,base),ring(side*Landing,Outer+Half,base),
                                                -dir(Pi+side*Mouth),-dir(Pi+side*Landing),{Slab,Slab},Tone[k]);
            if (k==Roof) break;
            const bool covered=k+1<Roof;
            if (covered && detail<2) for (int i=4;i<Arcs;i+=9) lamp(ring(arc(i),23,base+lift(i)+Storey-Slab-.15f),6000,17);
            for (int i=0;i<Arcs;i+=step) {
                const int e=i+step;
                const float a=arc(i),b=arc(e);
                const V2 na=dir(Pi+a),nb=dir(Pi+b);
                const V3 p=ring(a,Inner-Half,base+lift(i)),q=ring(b,Inner-Half,base+lift(e));
                const V3 u=ring(b,Outer+Half,base+lift(e)),v=ring(a,Outer+Half,base+lift(i)),low=Up*Slab;
                const float turn=3.4f*step;
                g.quad(p,v,u,q,covered ? lane : tarmac,{3.5f,turn/4},{0,i*turn/4/step});
                if (k) g.quad(q-low,u-low,v-low,p-low,ceilingCoat,{3.5f,turn/4},{0,i*turn/4/step});
                const V2 foot=k ? V2{Slab,Slab} : V2{lift(i),lift(e)};
                if (detail<2) parapet(p,q,na,nb,foot,Tone[k],shell,k>0);
                parapet(v,u,-na,-nb,foot,Tone[k],shell,k>0);
                if (detail==2) continue;
                if (covered) {
                    // Two unbroken light lines follow the ceiling, over the middle of each lane.
                    const V3 up=Up*(Storey-Slab-.02f);
                    for (float radius:{19.4f,26.4f})
                        g.quad(ring(b,radius-.07f,base+lift(e))+up,ring(b,radius+.07f,base+lift(e))+up,
                               ring(a,radius+.07f,base+lift(i))+up,ring(a,radius-.07f,base+lift(i))+up,lit(tube,6.5f));
                    if (near()) for (float radius:{19.4f,26.4f}) {
                        const V3 rise=Up*.02f;
                        const auto start=std::uint32_t(g.mesh.vertices.size());
                        for (int j=0;j<2;++j) for (int n=0;n<4;++n)
                            g.vertex(ring(j ? b : a,radius+(n-1.5f)*1.9f,base+lift(j ? e : i))+rise,Up,{},{tube,.5f,0,n%3 ? .14f : 0.f,Surface::Spill});
                        for (std::uint32_t n=0;n<3;++n) {
                            g.face(start+n,start+n+1,start+n+5);
                            g.face(start+n,start+n+5,start+n+4);
                        }
                    }
                }
                const V3 rise=Up*.018f;
                if (near() && i%2==0) g.quad(ring(a,22.92f,base+lift(i))+rise,ring(a,23.08f,base+lift(i))+rise,
                                             ring(b,23.08f,base+lift(e))+rise,ring(b,22.92f,base+lift(e))+rise,amber);
                if (near() && i%9==4) {
                    const V3 way=unit(V3{right(na),climbGrade(a)/19.5f});
                    arrow(ring(a,19.5f,base+lift(i)),way,2.8f,paint,.18f);
                    arrow(ring(b,26.5f,base+lift(e)),-unit(V3{right(nb),climbGrade(b)/26.5f}),2.8f,paint,-.14f);
                }
            }
            if (detail==2) continue;
            // Numbers face the driver across the landing.
            const std::string name=k ? "L"+std::to_string(k) : "G";
            const V3 board=ring(0,Inner-Half,base+2.1f);
            g.box(board,{.12f,3.3f,1.5f},dark);
            for (float y:{-1.4f,1.4f}) g.tube(V3{board.xy(),base}+V3{0,y,0},board+V3{0,y,0},.05f,metal,6,false);
            g.text(board-V3{.08f,0,0},{0,1,0},Up,name,1.35f,lit(Tone[k],3.4f),.7f);
        }
        if (detail==2) return;
        // Closed ends below the first turn and above the last.
        const V3 a=ring(-Landing,Inner,0),b=ring(-Landing,Outer,0);
        upright(g,b,a,{},Storey-Slab,plaster);
        parapet(ring(Landing,Inner,Roof*Storey),ring(Landing,Outer,Roof*Storey),-right(dir(Pi+Landing)),-right(dir(Pi+Landing)),{Slab,Slab},Tone[Roof]);
    }
    static float climbGrade(float a) {
        float grade;
        climb(clamp(a-Landing,0,Turn),Turn,TurnEase,&grade);
        return grade;
    }

    void wellTrees() {
        Rng rng{0x51a7u};
        for (int i=0;i<9;++i) {
            const V2 p=Hub+dir(Tau*(i+rng.range(-.2f,.2f))/9)*rng.range(8.8f,12.2f);
            const float height=rng.range(3.2f,5.6f);
            if (g.fixture({.26f,.26f},height,{p,0})) continue;
            g.cone({p,0},{p,height},.13f,.06f,{0x5b4a3d,.85f,0,.03f},6,false);
            g.leafCluster({p,height+.7f},{1.9f,1.9f,1.7f},0,0x6fae6e,rng,detail,i%3==0);
        }
    }

    // The well: planting at the bottom and two ribbons of light winding up through all six turns.
    void well() {
        constexpr int sides=24;
        for (int i=0;i<sides;++i) {
            const V2 a=dir(Tau*i/sides)*(Inner-2*Half),b=dir(Tau*(i+1)/sides)*(Inner-2*Half);
            g.tri({Hub,.02f},{Hub+a,.02f},{Hub+b,.02f},{0x24382c,.9f,0,.02f});
        }
        const float top=Roof*Storey+4;
        g.cone({Hub,0},{Hub,top+2},.42f,.10f,metal,near() ? 10 : 5,false);
        const int parts=near() ? 66 : 28;
        for (int ribbon=0;ribbon<2;++ribbon) {
            const auto at=[&](int i) {
                const float t=float(i)/parts;
                return V3{Hub+dir(ribbon*Pi+t*2.5f*Tau)*lerp(6.4f,2.f,t),1.2f+t*(top-1.2f)};
            };
            for (int i=0;i<parts;++i) g.tube(at(i),at(i+1),.085f,lit(ribbon ? RGB{0x55d8ff} : neon(),4.6f),near() ? 4 : 3,false);
        }
        if (near()) for (int k=1;k<=Roof;++k) for (int i=0;i<2;++i) {
            const V2 d=dir(k*1.3f+i*Pi);
            const float t=(k*Storey-1.2f)/(top-1.2f);
            g.tube({Hub,k*Storey},{Hub+d*lerp(6.4f,2.f,t),k*Storey},.03f,metal,4,false);
        }
        wellTrees();
        out.lights.push_back({g.frame.point({Hub,2.4f}),neon(),17,5200});
        out.lights.push_back({g.frame.point({Hub,12}),0x55d8ff,18,4200});
    }

    float gate(int i) {return skyport::GarageGates[index][i].x-Garages[index].center.x;}

    // Lit frame, board and raised barriers at each opening.
    void entrance(int i) {
        const float x=gate(i),half=.5f*skyport::GateWidth,y=Reach.y;
        Geo at=g.local(V3{x,y,0});
        for (float side:{-1.f,1.f}) solidBox(at,{side*(half+.3f),.45f,1.95f},{.6f,1.9f,3.9f},shell);
        if (!g.mesh.layout) {
            at.box({0,.45f,3.72f},{2*half+1.2f,1.9f,.92f},shell);
            const Mat tubeLight=lit(neon(),5.f);
            at.box({0,1.42f,3.24f},{2*half+.1f,.05f,.09f},tubeLight);
            for (float side:{-1.f,1.f}) at.box({side*(half+.04f),1.42f,1.62f},{.09f,.05f,3.24f},tubeLight);
        }
        Geo island=at.local({0,6.5f,0});
        if (!island.fixture({1.f,3.2f},1.35f) && detail<2) {
            island.box({0,0,.08f},{1.1f,3.4f,.16f},paint);
            for (float side:{-1.f,1.f}) {
                Geo post=island.local({side*.28f,side*.8f,.16f});
                post.box({0,0,.62f},{.36f,.62f,1.24f},shell);
                post.box({0,.32f,.92f},{.26f,.03f,.3f},lit(0x7fe9ff,2.2f));
                post.box({0,-.32f,.92f},{.26f,.03f,.3f},lit(0x7fe9ff,2.2f));
                post.box({0,0,1.27f},{.40f,.66f,.06f},lit(0x5dff9b,2.4f));
                // The arm stands nearly upright.
                const V3 foot{side*.24f,0,.95f},arm{side*std::sin(.14f),0,std::cos(.14f)};
                for (int n=0;n<6;++n) {
                    const V3 a=foot+arm*(n*.95f),b=foot+arm*((n+1)*.95f);
                    post.beam(a,b,.06f,.13f,n%2 ? lit(0xff2f35,2.2f) : Mat{0xf2f4f2,.4f,0,.16f});
                }
            }
        }
        if (g.mesh.layout || detail==2) return;
        at.text({3.6f,1.44f,3.72f},{1,0,0},Up,"IN",.62f,lit(0x5dff9b,4.2f),.72f);
        at.text({0,1.44f,3.72f},{1,0,0},Up,i ? "LEVELS G-R" : "ALL LEVELS",.42f,lit(0xf4f8ff,2.8f),.68f);
        at.text({-3.6f,1.44f,3.72f},{1,0,0},Up,"OUT",.62f,lit(0xff4a45,4.2f),.72f);
        // Tarmac out to the lowered kerb, with a painted lane each way. Traffic keeps to the right.
        constexpr float street=12;
        sheet(at,{-half,-.4f},{half,street},.016f,tarmac);
        for (float s:{1.2f,9.2f}) sheet(at,{-.08f,s},{.08f,s+2.2f},.026f,amber,1);
        for (float side:{-1.f,1.f}) sheet(at,{side*(half-.35f)-.06f,1.6f},{side*(half-.35f)+.06f,street-.2f},.026f,paint,1);
        arrow(V3{x+3.4f,y+10.5f,.01f},{0,-1,0},3.4f,paint);
        arrow(V3{x-3.4f,y+7.1f,.01f},{0,1,0},3.4f,paint);
        lamp({x,y-1,3.1f},3800,12);
        out.lights.push_back({at.frame.point({0,3,4.4f}),neon(),13,2600});
    }

    // Rows run east to west. Each stands with its back to a wall, a column line or the next row.
    struct Row {float back,sign;};
    static constexpr float BayWidth=2.7f, BayDepth=5.2f;
    template<class Emit>
    void rows(Emit emit) {
        if (index) for (float side:{-1.f,1.f}) for (Row row:{Row{0,1},Row{20.7f,-1},Row{20.7f,1},Row{41.3f,-1}}) emit(side*row.back,side*row.sign);
        else for (Row row:{Row{-30,1},Row{-10,-1},Row{-10,1},Row{10,-1},Row{10,1},Row{30,-1}}) emit(row.back,row.sign);
    }
    float firstBay() {return index ? -50.5f : -40.5f;}
    int bays() {return index ? 15 : 30;}
    V2 liftCenter() {return index ? V2{firstBay()+7.5f*BayWidth,0} : V2{0,-10};}
    static constexpr V2 liftHalf{3.9f,4.9f};
    bool atLifts(V2 p) {
        const V2 d=p-liftCenter();
        return std::abs(d.x)<liftHalf.x+1 && std::abs(d.y)<liftHalf.y+.5f;
    }

    // The gate at the corner opens onto the end of a row.
    bool atGate(int k,V2 p) {return !k && p.y>Reach.y-BayDepth && std::abs(p.x-gate(1))<.5f*skyport::GateWidth-.5f;}

    void parking() {
        const float x0=firstBay(),x1=x0+bays()*BayWidth;
        for (int k=0;k<=Roof;++k) {
            Geo deck=g.local({0,0,k*Storey});
            int line=0;
            rows([&](float back,float sign) {
                Rng rng{mixBits(std::uint32_t(index*977+k*131+line++)*2654435761u)};
                const float mid=back+sign*(.5f*BayDepth+.15f);
                // Drivers fill the bays closest to the lifts first, floor by floor.
                for (int i=0;i<bays();++i) {
                    const V2 p{x0+(i+.5f)*BayWidth,mid};
                    const float pull=smooth(48,6,len(p-liftCenter()));
                    const bool taken=rng.value()<lerp(.045f,.235f,pull)*(k==Roof ? .8f : 1.15f-.07f*k);
                    TrafficCar car;
                    const int type=rng.index(12);
                    car.style=type<5 ? 0 : type<10 ? 3 : type<11 ? 1 : 2;
                    constexpr RGB colors[]{0xe9e6de,0x2a3038,0xb4bec5,0x8f2f2c,0x2f6158,0x2f5f94,0x55585c,0xc9a24a,0x16181c};
                    car.color=car.style==2 ? 0xf5b32e : tint(colors[rng.index(std::size(colors))],rng.range(.86f,1.05f));
                    const float yaw=(rng.index(3) ? sign : -sign)*.5f*Pi+rng.range(-.03f,.03f);
                    const V2 nudge{rng.range(-.12f,.12f),rng.range(-.1f,.14f)};
                    if (taken && !atLifts(p) && !atGate(k,p) && (detail<2 || k==Roof)) parkedCar(deck.local(V3{p+nudge,0},yaw),city,car,detail ? 2 : 0);
                }
                if (g.mesh.layout || detail) return;
                const float mouth=back+sign*(BayDepth+.1f),lift=k ? .014f : .028f;
                for (int i=0;i<=bays();++i) {
                    const float x=x0+i*BayWidth;
                    if (atGate(k,{x,mid})) continue;
                    if (atLifts({x,mid}) && atLifts({x+.6f,mid}) && atLifts({x-.6f,mid})) continue;
                    sheet(deck,{x-.05f,std::min(back+sign*.2f,mouth)},{x+.05f,std::max(back+sign*.2f,mouth)},lift,paint,1);
                }
            });
            if (g.mesh.layout || detail==2) continue;
            // Darker lanes between the rows, arrows, and the ceiling above them.
            constexpr std::array<float,3> lanes0{-20,0,20};
            constexpr std::array<float,4> lanes1{-31.05f,-10.35f,10.35f,31.05f};
            const std::span<const float> lanes=index ? std::span<const float>(lanes1) : std::span<const float>(lanes0);
            const float ground=k ? 0.f : .012f;
            const Mat drive=k==Roof ? tarmac : lane;
            for (std::size_t n=0;n<lanes.size();++n) {
                const float y=lanes[n];
                sheet(deck,{x0,y-4.6f},{x1,y+4.6f},ground+.007f,drive);
                const float way=n%2 ? -1.f : 1.f;
                for (float x=x0+8;x<x1-6;x+=24) arrow({x,y,k*Storey+ground+.012f},{way,0,0},3,paint);
                if (k==Roof) continue;
                const float run=(x1-x0)/(index ? 4 : 8);
                for (float x=x0;x<x1-1;x+=run) strip({x+.7f,y,(k+1)*Storey-Slab-.1f},{x+run-.7f,y,(k+1)*Storey-Slab-.1f},V2{1,1}*(Storey-Slab-.11f-ground));
                if (!near()) continue;
                // Sprinkler main and cable tray beside the lights.
                const float z=(k+1)*Storey-Slab-.13f;
                g.tube({x0,y+2.2f,z},{x1,y+2.2f,z},.05f,Mat{0xb4352e,.42f,.2f,.05f},5,false);
                g.box({.5f*(x0+x1),y-2.4f,z},{x1-x0,.34f,.09f},shellShade);
            }
            ends(deck,k,ground);
            if (k==Roof) continue;
            for (V2 p:index ? std::span<const V2>(lamps1) : std::span<const V2>(lamps0)) lamp({p,(k+1)*Storey-Slab-.2f},6000,18);
            for (float y:index ? std::span<const float>(lines1) : std::span<const float>(lines0))
                for (float x=x0;x<x1+.1f;x+=3*BayWidth)
                    if (!atLifts({x,y})) column({x,y},k,Storey-Slab);
        }
    }
    static constexpr std::array<float,2> lines0{-10,10};
    static constexpr std::array<float,3> lines1{-20.7f,0,20.7f};
    // A few wide lamps over the lanes of each floor. The glowing ceiling strips fill in between.
    static constexpr std::array<V2,7> lamps0{{{-51.5f,0},{-22,-20},{-22,20},{0,0},{22,-20},{22,20},{51.5f,0}}};
    static constexpr std::array<V2,5> lamps1{{{-42,-31.05f},{-20,-10.35f},{-42,10.35f},{-20,31.05f},{-1,0}}};

    // Turning lanes at either end.
    void ends(Geo deck,int k,float ground) {
        const Mat drive=k==Roof ? tarmac : lane;
        const auto turn=[&](float lo,float hi,float reach) {
            sheet(deck,{lo,-reach},{hi,reach},ground+.007f,drive);
            if (k==Roof) return;
            const float x=.5f*(lo+hi),z=Storey-Slab-.1f;
            for (float y:{-24.f,-8.f,8.f,24.f}) {
                strip({x,y-6,k*Storey+z},{x,y+6,k*Storey+z},V2{1,1}*(z-ground-.01f),4.2f);
            }
        };
        const float high=Wall.y-Half;
        const std::string name=k==Roof ? "R" : k ? "L"+std::to_string(k) : "G";
        const Mat tone{Tone[k],.4f,0,.55f,Surface::Marking};
        if (index) {
            turn(-Wall.x+Half,-51,high);
            turn(-9.4f,FloorEnd-2*Half,high);
            floorText({-1.f,24},{0,-1},name,3.4f,tone,k*Storey+ground);
        } else for (float side:{-1.f,1.f}) {
            turn(side<0 ? -Wall.x+Half : 41.2f,side<0 ? -41.2f : Wall.x-Half,high);
            const float clockwise=side<0 ? -1.f : 1.f;
            for (float y:{-14.f,14.f}) {
                arrow({side*48,y,k*Storey+ground+.012f},{0,clockwise,0},3.2f,paint);
                arrow({side*55,y,k*Storey+ground+.012f},{0,-clockwise,0},3.2f,paint);
            }
            floorText({side*51.5f,0},{0,clockwise},name,3.4f,tone,k*Storey+ground);
        }
    }

    // Slim masts light the open top.
    void roofMasts() {
        const float x0=firstBay();
        for (float y:index ? std::span<const float>(lines1) : std::span<const float>(lines0))
            for (int i=1;i<(index ? 5 : 10);i+=3) {
                const V2 p{x0+3*BayWidth*i,y};
                if (atLifts(p)) continue;
                Geo mast=g.local({p,Roof*Storey});
                if (mast.fixture({.24f,.24f},6.2f)) continue;
                if (detail<2) mast.cone({0,0,0},{0,0,6.2f},.11f,.06f,metal,near() ? 8 : 4,false);
                if (detail<2) for (float side:{-1.f,1.f}) {
                    mast.beam({0,0,6.1f},{0,side*1.7f,6.3f},.09f,.07f,metal);
                    mast.quad({.16f,side*1.7f-.5f,6.24f},{-.16f,side*1.7f-.5f,6.24f},{-.16f,side*1.7f+.5f,6.24f},{.16f,side*1.7f+.5f,6.24f},lit(0xfff0d8,8));
                    if (near()) mast.box({0,side*1.7f,6.29f},{.36f,1.04f,.07f},shell);
                }
                lamp({p,Roof*Storey+6.1f},9000,19,6.1f,0xfff0d8);
            }
    }

    void skin() {
        float phase=index*7.f;
        const float end=index ? FloorEnd : Reach.x;
        blades({-Reach.x,Reach.y},{-Reach.x,-Reach.y},{-1,0},phase);
        blades({-Reach.x,-Reach.y},{end,-Reach.y},{0,-1},phase);
        if (index) {
            const int count=detail ? 36 : 72;
            for (int i=0;i<count;++i) {
                const V2 d=dir(Pi+lerp(Mouth+.04f,Tau-Mouth-.04f,(i+.5f)/count));
                blade(Hub+d*(Outer+2*Half),d,phase+i*18.f/count,detail ? 0 : i);
            }
            phase+=18;
        } else blades({Reach.x,-Reach.y},{Reach.x,Reach.y},{1,0},phase);
        blades({end,Reach.y},{-Reach.x,Reach.y},{0,1},phase);
        for (float side:{-1.f,1.f}) sign({gate(0),side*(Reach.y+1.6f)},side);
    }
};

} // namespace

void garageGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    for (int i=0;i<int(skyport::Garages.size());++i) {
        const V2 center=skyport::Garages[i].center;
        if (cellCoord(center.x)!=cell.x || cellCoord(center.y)!=cell.y) continue;
        ParkingDecks garage{out,city,{out.mesh,pose({center,Paving},0)},i,detail};
        const V2 lobby=garage.liftCenter();
        if (out.mesh.layout) {
            solids(garage.g,i);
            if (i) garage.wellTrees();
            garage.g.fixture({2*ParkingDecks::liftHalf.x,2*ParkingDecks::liftHalf.y},Roof*Storey+3.5f,{lobby,0});
            for (float y:i ? std::span<const float>(ParkingDecks::lines1) : std::span<const float>(ParkingDecks::lines0))
                for (int n=0;n<=garage.bays()/3;++n) {
                    const V2 p{garage.firstBay()+3*ParkingDecks::BayWidth*n,y};
                    if (!garage.atLifts(p)) garage.g.fixture({.52f,.52f},Roof*Storey-Slab,{p,0});
                }
        } else {
            garage.floors();
            if (i) {garage.helix(); garage.well();} else garage.ramps();
            garage.lifts(lobby,ParkingDecks::liftHalf);
            garage.skin();
        }
        garage.parking();
        garage.roofMasts();
        for (int n:{0,1}) garage.entrance(n);
    }
}
} // namespace night

#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat frameMetal{0x26363e,.39f,.58f,0,Surface::Metal};
constexpr Mat brushed{0xa1adae,.32f,.71f,0,Surface::Metal};
constexpr Mat stone{0xb7afa0,.64f,0,0,Surface::Concrete};
constexpr Mat soil{0x3d3128,.94f,0,0,Surface::Rock};
constexpr Mat recess{0x14191d,.72f};

void facePanel(Geo g,V3 p,float width,float height,Mat finish) {
    const V3 w{0,width*.5f,0},h=Up*(height*.5f);
    g.quad(p-w-h,p+w-h,p+w+h,p-w+h,finish,{width,height});
}

// The foundation extends through the low edge of sloping paving. Collision
// starts at the surveyed grade even where the stonework is buried.
void footing(Geo g,const City& city,V2 size,float top,Mat finish,int detail) {
    constexpr float embed=.095f;
    g.box({0,0,(top-embed)*.5f},{size,top+embed},finish);
    if (!detail)
        groundPatch(g,city,{},size+V2{.16f,.16f},{0x080811,1,0,.54f,Surface::Shade},1,.014f);
}

void seat(Geo g,const City& city,Mat timber,Mat light,int detail) {
    constexpr V2 size{.60f,2.46f};
    if (g.fixture(size,.47f) || detail>=2) return;
    if (detail) return footing(g,city,size,.47f,timber,detail);
    footing(g,city,{.53f,2.38f},.35f,stone,detail);
    g.box({0,0,.37f},{.49f,2.31f,.04f},frameMetal);
    facePanel(g,{.25f,0,.37f},2.18f,.027f,light);
    for (int i=-1;i<=1;++i)
        g.box({.204f*i,0,.43f},{.192f,size.y,.08f},timber);
}

void shrubBed(Geo g,const City& city,Mat finish,Rng rng,bool flowers,int detail) {
    constexpr V2 size{.94f,2.34f};
    if (g.fixture(size,.50f) || detail>=2) return;
    footing(g,city,size,.50f,finish,detail);
    if (detail) {
        g.leafCluster({0,0,.77f},{.54f,1.12f,.41f},0,0x638451,rng,detail,flowers);
        return;
    }
    g.quad({-.39f,-1.08f,.505f},{.39f,-1.08f,.505f},{.39f,1.08f,.505f},{-.39f,1.08f,.505f},soil);
    for (int i=-1;i<=1;++i) {
        const float h=rng.range(.24f,.43f);
        g.leafCluster({0,.68f*i,.46f+h},{.49f,.52f,h},0,0x659358,Rng{rng.next()},1,flowers && i!=0);
    }
}

// A low spreading tree trained over a stone seat. Only the trunk and
// retaining wall are rigid. Keep the crown below the three metre envelope.
void garden(Geo g,const City& city,Mat timber,Mat light,Rng rng,bool flowers,int detail) {
    constexpr V2 size{1.72f,2.72f};
    const float lean=rng.range(-.20f,.20f);
    const V3 top{-.12f,lean,rng.range(2.03f,2.19f)};
    g.fixture(size,.48f);
    if (g.fixture({.18f,.18f},top.z)) return;
    constexpr Mat bark{0x70513b,.82f};
    const RGB leaf=mixColor(0x42765e,0xb6bc73,rng.value());
    if (detail>=2) {
        g.cone({0,0,-.02f},top,.12f,.04f,bark,3,false);
        g.bough(top,{1.23f,0,0},{0,.17f,.63f},flowers ? 2 : 0,0xe6f3dd);
        g.bough(top,{0,1.31f,0},{.17f,0,.63f},flowers ? 2 : 1,0xe6f3dd);
        return;
    }
    footing(g,city,size,detail ? .48f : .37f,stone,detail);
    if (detail) {
        g.cone({0,0,.45f},top,.12f,.04f,bark,4,false);
        g.leafCluster(top,{1.14f,1.22f,.62f},0,leaf,rng,detail,flowers);
        return;
    }
    g.quad({-.74f,-1.24f,.41f},{.41f,-1.24f,.41f},{.41f,1.24f,.41f},{-.74f,1.24f,.41f},soil);
    g.box({-.80f,0,.425f},{.12f,2.72f,.11f},frameMetal);
    for (float side:{-1.f,1.f}) {
        g.box({-.17f,side*1.30f,.425f},{1.14f,.12f,.11f},frameMetal);
        g.leafCluster({-.21f,side*.79f,.61f},{.48f,.48f,.26f},0,leaf,Rng{rng.next()},1);
    }
    for (int i=0;i<3;++i)
        g.box({.48f+.152f*i,0,.425f},{.141f,2.72f,.11f},timber);
    facePanel(g,{.866f,0,.29f},2.38f,.036f,light);
    const V3 fork{-.04f,lean*.28f,1.36f};
    g.cone({0,0,.40f},fork,.116f,.078f,bark,6,false);
    g.cone(fork-Up*.04f,top,.079f,.022f,bark,5,false);
    const float phase=rng.range(0,Tau);
    for (int i=0;i<4;++i) {
        const V2 d=dir(phase+2.4f*i);
        const V3 start=lerp(fork,top,.13f*i);
        const V3 end{d*.75f,1.78f+.13f*i};
        const V3 knee=start+V3{d*.41f,.12f};
        g.cone(start,knee,.056f,.033f,bark,4,false);
        g.cone(knee-Up*.023f,end,.038f,.014f,bark,3,false);
        g.leafCluster(end,{.63f,.69f,.49f},lean,leaf,Rng{rng.next()},i%2,flowers && i%2);
    }
    g.leafCluster(top,{.83f,.88f,.62f},lean,leaf,rng,0,flowers);
}

void parcels(Geo g,const City& city,Mat enamel,Mat light,Rng rng,int detail) {
    constexpr V2 size{.88f,2.68f};
    if (g.fixture(size,2.22f)) return;
    if (detail>=2) return footing(g,city,size,2.22f,enamel,detail);
    footing(g,city,size,detail ? 2.22f : .18f,detail ? enamel : frameMetal,detail);
    // A deep folded rain hood covers the collection terminal.
    g.box({.28f,0,2.28f},{1.54f,2.90f,.12f},frameMetal);
    facePanel(g,{1.056f,0,2.28f},2.78f,.057f,light);
    if (detail) {
        facePanel(g,{.446f,0,1.22f},.49f,1.94f,frameMetal);
        return;
    }
    g.box({-.034f,0,1.20f},{.812f,2.68f,2.04f},frameMetal);
    for (float side:{-1.f,1.f}) {
        g.beam({.35f,side*1.306f,1.86f},{.92f,side*1.306f,2.23f},.061f,.061f,brushed);
        g.box({.40f,side*1.306f,1.20f},{.08f,.068f,2.04f},enamel);
    }
    for (int col:{-2,-1,1,2}) {
        const float y=.505f*col;
        const int rows=rng.index(2)+2;
        const float pitch=1.94f/rows;
        for (int i=0;i<rows;++i) {
            const float z=.23f+pitch*(i+.5f);
            g.box({.406f,y,z},{.068f,.482f,pitch-.024f},rng.index(4) ? enamel : brushed);
            facePanel(g,{.445f,y+.135f,z},.134f,.058f,recess);
            facePanel(g,{.446f,y-.16f,z+pitch*.34f},.069f,.034f,rng.index(5) ? stone : light);
        }
    }
    g.box({.423f,0,1.30f},{.102f,.47f,.86f},brushed);
    facePanel(g,{.48f,0,1.42f},.405f,.43f,glass());
    facePanel(g,{.486f,0,1.46f},.333f,.26f,lit(0x85dbd7,1.45f));
    g.box({.514f,0,1.06f},{.08f,.31f,.12f},frameMetal);
    facePanel(g,{.56f,0,1.07f},.21f,.025f,light);
}

void counter(Geo g,const City& city,Mat enamel,Mat light,Rng rng,int detail) {
    constexpr V2 size{1.56f,2.78f};
    if (g.fixture(size,2.48f)) return;
    if (detail>=2) return footing(g,city,size,2.48f,enamel,detail);
    if (detail) footing(g,city,size,.96f,enamel,detail);
    else {
        footing(g,city,{1.46f,2.68f},.14f,frameMetal,detail);
        g.box({0,0,.55f},{size,.82f},enamel);
    }
    g.box({-.72f,0,1.66f},{.12f,2.78f,1.40f},frameMetal);
    for (float side:{-1.f,1.f})
        g.box({.06f,side*1.32f,1.66f},{1.44f,.14f,1.40f},enamel);
    g.box({0,0,2.42f},{1.74f,3,.12f},frameMetal);
    facePanel(g,{.79f,0,2.33f},2.50f,.06f,light);
    if (detail) {
        g.quad({.87f,-1.44f,2.46f},{1.45f,-1.44f,2.24f},
               {1.45f,1.44f,2.24f},{.87f,1.44f,2.46f},enamel);
        return;
    }

    // Fold the striped canvas over a projecting spar, leaving an open
    // service hatch with a shelf of tins and a pair of insulated urns.
    for (int i=0;i<9;++i) {
        const float a=-1.44f+.32f*i,b=a+.32f;
        const Mat cloth=i%2 ? Mat{0xffe3b2,.84f} : Mat{enamel.color,.78f};
        g.quad({.87f,a,2.46f},{1.45f,a,2.24f},{1.45f,b,2.24f},{.87f,b,2.46f},cloth);
        facePanel(g,{1.45f,(a+b)*.5f,2.18f},.32f,.12f,cloth);
    }
    g.quad({.79f,-1.25f,2.30f},{.67f,-1.25f,2.30f},{.67f,1.25f,2.30f},{.79f,1.25f,2.30f},light);
    for (float side:{-1.f,1.f}) {
        g.tube({.74f,side*1.32f,1.85f},{1.45f,side*1.32f,2.24f},.022f,brushed,4,false);
        Geo vent=g.local({-.28f,side*1.39f,1.96f},side*Pi*.5f);
        for (int i=-1;i<=1;++i)
            facePanel(vent,{.006f,0,.08f*i},.55f,.036f,recess);
    }
    g.box({.55f,0,1.01f},{.94f,2.50f,.10f},brushed);
    g.box({-.47f,0,1.60f},{.38f,2.50f,.065f},brushed);
    facePanel(g,{-.654f,0,1.25f},2.46f,.58f,{0xdf9c5f,.62f,0,.34f});
    for (int i=-2;i<=2;++i) {
        const float h=rng.range(.21f,.40f);
        const Mat tin=i%2 ? enamel : stone;
        g.box({-.45f,i*.39f,1.6325f+.5f*h},{.23f,.30f,h},tin);
        facePanel(g,{-.33f,i*.39f,1.74f},.16f,.07f,i%2 ? stone : frameMetal);
    }
    for (float y:{-.85f,-.43f}) {
        g.tube({.42f,y,1.06f},{.42f,y,1.54f},.17f,brushed,6,false);
        g.cone({.42f,y,1.54f},{.42f,y,1.61f},.18f,.12f,frameMetal,6);
        g.box({.63f,y,1.22f},{.13f,.065f,.076f},frameMetal);
    }
    g.box({.62f,.85f,1.16f},{.38f,.50f,.20f},frameMetal);
    facePanel(g,{.816f,.85f,1.18f},.32f,.068f,light);
    g.cone({.77f,.28f,1.06f},{.77f,.28f,1.31f},.064f,.087f,stone,6);
}

} // namespace

void courtGeometry(Tile& out,const City& city,const Lot& lot,int detail) {
    Geo court{out.mesh,pose(lot.base,lot.yaw)};
    const auto key=[](float v) { return std::uint32_t(std::lround(v*4)); };
    Rng rng{mixBits(lot.seed ^ key(lot.base.x)*73856093u ^ key(lot.base.y)*19349663u)};
    const bool lab=lot.zone==Zone::Helix;
    const bool market=lot.zone==Zone::Lantern;
    const bool freight=lot.zone==Zone::Kiln || lot.zone==Zone::Breakwater || lot.zone==Zone::Northline;
    const bool quay=lot.zone==Zone::WestQuay;
    const RGB paint=market ? 0xaa3439 : lab ? 0x16757e : lot.zone==Zone::Northline ? 0x826486 :
                    lot.zone==Zone::Breakwater ? 0xba8c37 : freight ? 0xbc5c28 : quay ? 0x326187 : 0x325349;
    const Mat enamel{mixColor(paint,0x182834,rng.range(0,.48f)),.35f,.28f,0,Surface::Metal};
    const Mat timber{tint(market ? 0xa95734 : 0xc98b52,rng.range(.8f,1.1f)),.53f};
    const Mat light=lit(lab ? 0x7bf3e7 : quay ? 0x9cdfff : market ? 0xffac72 : 0xffda96,2.6f);
    const int use=rng.index(100);
    const bool planted=use<(freight ? 18 : market ? 25 : quay ? 31 : 52);
    const bool lockers=use>=(freight ? 41 : market ? 88 : lab ? 74 : 81);
    const float side=rng.index(2) ? 1.f : -1.f;
    const bool inward=rng.index(3)==0;
    const auto anchor=[&](V2 at,float yaw) {
        Geo item=court.local({at,0},yaw);
        item.frame.origin.z=city.landHeight(item.frame.origin.xy());
        return item;
    };
    // A 7 x 11 m site has two furnishing strips flanking a clear 4 m path.
    Geo main=anchor({rng.range(-1.48f,.32f),side*rng.range(3.61f,3.84f)},inward ? -side*Pi*.5f : 0);
    Geo other=anchor({rng.range(-.72f,1.70f),-side*rng.range(3.12f,4.39f)},side*Pi*.5f);
    const bool flowers=(market || lab || lot.zone==Zone::Crown) && rng.index(3)==0;
    const Rng stock{rng.next()};
    if (planted) garden(main,city,timber,light,stock,flowers,detail);
    else if (lockers) parcels(main,city,enamel,light,stock,detail);
    else counter(main,city,enamel,light,stock,detail);
    if (planted || rng.index(2)) seat(other,city,timber,light,detail);
    else shrubBed(other,city,enamel,rng,flowers,detail);

    if (out.mesh.layout || detail>=2) return;
    const RGB paving=lab ? 0x869c9d : market ? 0xaf8470 : freight ? 0x827e72 : 0xada597;
    const V2 pad=lot.size-V2{.04f,.04f};
    groundPatch(court,city,{},pad,{paving,.62f,0,0,Surface::Concrete});
    if (detail) return;
    constexpr Mat basalt{0x48545a,.47f,0,0,Surface::Concrete};
    for (float edge:{-1.f,1.f}) {
        groundPatch(court,city,{0,edge*1.94f},{pad.x,.16f},basalt,2,.010f);
        groundPatch(court,city,{0,edge*1.78f},{pad.x,.046f},stone,2,.010f);
    }
    for (int i=-2;i<=2;++i)
        groundPatch(court,city,{i*1.32f,0},{.028f,3.51f},basalt,2,.010f);
}

} // namespace night

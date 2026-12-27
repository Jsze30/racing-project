#include "NSPark.h"
#include "NSMesh.h"

namespace night {

void parkPieces(Tile& out,const Cell& cell,const StuntPark& park,RGB color,int detail);
void parkFloor(Geo g,const StuntPark& park,int detail);
void parkStands(Tile& out,const Cell& cell,const StuntPark& park,RGB color,int detail); // Columns under the tracks.

namespace {

void floodlights(Tile& out,const Cell& cell,const StuntPark& park,RGB color,bool marine,int detail) {
    constexpr Mat zinc=steel(0x79848a,.42f),housing=steel(0x343e47,.53f);
    const float height=marine ? 22.f : 38.f;
    auto place=[&](V2 edge,V2 inward) {
        // Put the mast behind the catch fence. The tile on the riding side
        // owns it even when the fence follows a tile seam.
        const V2 fence=park.center+edge,owner=fence+inward*.5f;
        if (cell.x!=cellCoord(owner.x) || cell.y!=cellCoord(owner.y)) return;
        Geo g{out.mesh,pose({fence-inward*1.5f,Shelf},heading(inward))};
        if (g.fixture({1,1},height)) return;
        g.box({0,0,.64f},{1,1,1.28f},laid(Cover::Cast,0x838481,.77f));
        g.cone({0,0,1.24f},{0,0,height},.27f,.11f,zinc,8);
        g.box({0,0,1.3f},{1.02f,1.02f,.12f},lit(color,1.1f));
        g.box({0,0,height-.3f},{.24f,4.6f,.23f},housing);
        for (int i=-1;i<=1;++i) {
            Geo head=g.local({.23f,1.55f*i,height-.2f},i*.25f,-.72f);
            head.box({},{.35f,1.4f,.94f},housing);
            head.box({.18f,0,0},{.04f,1.28f,.82f},lit(0xfff5df,4.6f));
        }
        if (detail<2) out.lights.push_back({g.frame.point({1,0,height-.5f}),0xfff4e3,
            marine ? 168.f : 240.f,marine ? 110000.f : 250000.f,
            unit(g.frame.x-Up*.88f),54,height-.5f,.4f});
    };
    // Leave the ends of the jumps and the two loop lanes open for runout.
    for (float side:{-1.f,1.f}) {
        if (marine) {
            for (float x:{-262.f,-162.f,-62.f,18.f,174.f,262.f})
                place({x,side*park.half.y},{-x*.002f,-side});
        } else {
            for (float x:{-154.f,-52.f,52.f,154.f})
                place({x,side*park.half.y},{-x*.002f,-side});
            for (float y:{-394.f,-232.f,-76.f,44.f,202.f,310.f,396.f})
                place({side*park.half.x,y},{-side,-y*.0008f});
        }
    }
    // The even light comes from above. Only the lamps close to the car are real ones, so they hang all over the park, on the net.
    if (out.mesh.fixturesOnly()) return;
    constexpr float roof=StuntPark::NetWall+StuntPark::NetVault,apart=80;
    const V2 reach=park.half-V2{StuntPark::NetVault+8,StuntPark::NetVault+8};
    const int across=int(std::ceil(2*reach.x/apart)),along=int(std::ceil(2*reach.y/apart));
    for (int j=0;j<=along;++j) for (int i=0;i<=across;++i) {
        const V2 at{reach.x*(2*float(i)/float(across)-1),reach.y*(2*float(j)/float(along)-1)},p=park.center+at;
        if (park.edge(at)<StuntPark::NetVault+4) continue; // The net bends down around the corners.
        if (cell.x!=cellCoord(p.x) || cell.y!=cellCoord(p.y)) continue;
        Geo g{out.mesh,pose({p,Shelf+roof},0)};
        g.box({0,0,.42f},{1.5f,1.5f,.6f},housing);
        if (detail<2) g.box({0,0,.2f},{.16f,10,.16f},housing); // Lies across the cables, which are less than that apart.
        g.quad({.65f,-.65f,.1f},{-.65f,-.65f,.1f},{-.65f,.65f,.1f},{.65f,.65f,.1f},lit(0xfff5df,3.4f));
        if (detail<2) out.lights.push_back({g.frame.point({0,0,-.2f}),0xfff4e3,120,375000,-Up,78,roof,.25f});
    }
}

} // namespace

void stuntParkGeometry(Tile& out,const Cell& cell,int detail) {
    const V2 origin{cell.x*CellSize,cell.y*CellSize};
    for (const StuntPark& park:StuntParks) {
        const V2 low=origin-park.center;
        if (low.x>=park.half.x+64 || low.y>=park.half.y+64 ||
            low.x+CellSize<=-park.half.x-64 || low.y+CellSize<=-park.half.y-64) continue;
        const bool marine=park.avenueHalf>0;
        const RGB color=marine ? 0x51e5df : 0xff9042;
        floodlights(out,cell,park,color,marine,detail);
        parkStands(out,cell,park,color,detail);
        if (out.mesh.fixturesOnly()) continue;
        parkFloor({out.mesh,pose({origin,Shelf},0)},park,detail);
        parkPieces(out,cell,park,color,detail);
    }
}

} // namespace night

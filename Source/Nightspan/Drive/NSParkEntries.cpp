#include "NSMesh.h"

namespace night {
namespace {

void parkSign(Geo gate,std::string_view name,Mat enamel,RGB color,int detail) {
    constexpr float clear=10.4f;
    constexpr V3 board{0,0,clear+1.2f},size{1.04f,14.6f,2.4f};
    constexpr Mat steelwork=steel(0x46535b,.48f),zinc=steel(0x99a5a5,.41f);
    constexpr Mat concrete=laid(Cover::Cast,0x858784,.81f);
    const Mat lens=lit(color,1.65f);

    // The crosshead only stops the camera. The concrete feet stay outside the drive.
    gate.roof(board,size);
    for (float side:{-1.f,1.f}) {
        Geo post=gate.local({0,side*6.72f,0});
        if (post.fixture({1.24f,1.f},clear)) continue;
        post.box({0,0,.6f},{1.24f,1.f,1.2f},concrete);
        post.box({0,0,(clear+1.2f)*.5f},{.84f,.70f,clear-1.2f},enamel);
        post.box({0,-side*.35f,2.7f},{.88f,.08f,2.35f},lens);
        if (detail==2) continue;
        post.box({0,0,1.26f},{1.12f,.89f,.12f},steelwork);
        post.box({0,0,clear-.16f},{1.04f,.93f,.32f},steelwork);
        for (float face:{-1.f,1.f}) {
            post.box({face*.44f,0,5.7f},{.06f,.82f,8.76f},steelwork);
            post.box({face*.48f,-side*.28f,2.7f},{.04f,.15f,2.35f},lens);
        }
    }
    if (gate.mesh.fixturesOnly()) return;

    Geo sign=gate.local(board);
    sign.box({},{.92f,size.y,size.z},enamel);
    sign.text({.49f,0,0},{0,-1,0},Up,name,1.56f,lit(color,2.15f),.53f);
    for (float side:{-1.f,1.f}) {
        sign.box({0,side*7.09f,0},{1.f,.15f,2.22f},lens);
        if (detail==2) continue;
        sign.box({0,0,side*1.14f},{size.x,size.y,.12f},steelwork);
        if (!detail) sign.box({.51f,0,side*1.075f},{.02f,14.f,.035f},zinc);
    }
    // Exposed stiffeners on the yard side of the sign cabinet.
    if (!detail) for (int i=-3;i<=3;++i)
        sign.box({-.49f,i*2.24f,0},{.06f,.095f,2.16f},steelwork);
}

} // namespace

void parkEntries(Tile& out,const City& city,const Cell& cell,int detail) {
    for (const StuntPark& park:StuntParks) {
        // Keep the sign back from the street, but leave six metres beyond the posts before the yard.
        const float yard=park.center.x+park.half.x;
        const V2 gate{std::max(yard+6,park.entrance.x-64),park.entrance.y};
        if (cell.x!=cellCoord(gate.x) || cell.y!=cellCoord(gate.y)) continue;
        const bool marine=zoneAt(park.center)==Zone::Breakwater;
        const RGB color=marine ? 0x51e5df : 0xff9042;
        const Mat enamel{marine ? 0x103e44u : 0x322f30u,.43f,.33f,0,Surface::Metal};
        Geo g{out.mesh,pose({gate,Shelf},0)};
        parkSign(g,park.name,enamel,color,detail);
        if (out.mesh.fixturesOnly()) continue;

        // Both drives lie flat on the quay. Sampling the terrain grid across the
        // seam would pull the Kiln apron up to the first rise inside the yard.
        const float west=yard-gate.x;
        const float east=park.entrance.x-city.roads[park.road].edgeRadius()-gate.x;
        constexpr Mat asphalt{0x53595c,.56f,0,0,Surface::Asphalt};
        g.quad({west,-6,.006f},{east,-6,.006f},{east,6,.006f},{west,6,.006f},asphalt,{(east-west)/5,2.4f});

        const Mat stripe{color,.48f,0,.22f,Surface::Marking};
        const float to=east-2.4f; // Keep the paint off the sidewalk slope.
        constexpr float paint=.017f;
        for (float side:{-1.f,1.f}) {
            const float y=side*5.52f;
            g.quad({west,y-.09f,paint},{to,y-.09f,paint},{to,y+.09f,paint},{west,y+.09f,paint},stripe,{(to-west)/3,.06f});
            if (detail==2) continue;
            // Paired diagonal strokes point west at the mouth and again at the yard.
            for (float x:{to-2.f,west+4.f}) for (float offset:{0.f,1.15f}) {
                Geo mark=g.local({x-offset,side*4.56f,paint},side*.72f);
                mark.quad({-.9f,-.16f,0},{.9f,-.16f,0},{.9f,.16f,0},{-.9f,.16f,0},stripe,{.9f,.16f});
            }
        }
    }
}

} // namespace night

#include "NSMesh.h"

namespace night {
namespace {

void parkSign(Geo gate,std::string_view name,Mat enamel,RGB color,int detail) {
    constexpr float clear=12.4f;
    constexpr float half=StuntPark::EntranceHalfWidth;
    constexpr V3 size{1.04f,2*half,3.2f},board{0,0,clear+size.z*.5f};
    constexpr Mat steelwork=steel(0x46535b,.48f),zinc=steel(0x99a5a5,.41f);
    constexpr Mat concrete=laid(Cover::Cast,0x858784,.81f);
    const Mat lens=lit(color,1.65f);

    // The crosshead only stops the camera. Keep the feet at the outer edges of the apron.
    gate.roof(board,size);
    for (float side:{-1.f,1.f}) {
        Geo post=gate.local({0,side*(half-.75f),0});
        if (post.fixture({1.24f,1.f},clear)) continue;
        post.box({0,0,.6f},{1.24f,1.f,1.2f},concrete);
        post.box({0,0,(clear+1.2f)*.5f},{.84f,.70f,clear-1.2f},enamel);
        post.box({0,-side*.35f,2.7f},{.88f,.08f,2.35f},lens);
        if (detail==2) continue;
        post.box({0,0,1.26f},{1.12f,.89f,.12f},steelwork);
        post.box({0,0,clear-.16f},{1.04f,.93f,.32f},steelwork);
        constexpr float bottom=1.32f,top=clear-.32f;
        for (float face:{-1.f,1.f}) {
            post.box({face*.44f,0,(bottom+top)*.5f},{.06f,.82f,top-bottom},steelwork);
            post.box({face*.48f,-side*.28f,2.7f},{.04f,.15f,2.35f},lens);
        }
    }
    if (gate.mesh.fixturesOnly()) return;

    Geo sign=gate.local(board);
    sign.box({},{.92f,size.y,size.z},enamel);
    for (float face:{-1.f,1.f})
        sign.text({face*.49f,0,0},{0,-face,0},Up,name,2.24f,lit(color,2.15f),.60f);
    for (float side:{-1.f,1.f}) {
        sign.box({0,side*(half-.25f),0},{1.f,.15f,size.z-.24f},lens);
        if (detail==2) continue;
        sign.box({0,0,side*(size.z*.5f-.06f)},{size.x,size.y,.12f},steelwork);
        if (!detail) for (float face:{-1.f,1.f})
            sign.box({face*.47f,0,side*(size.z*.5f-.14f)},{.02f,size.y-.8f,.04f},zinc);
    }
}

} // namespace

void parkEntries(Tile& out,const City& city,const Cell& cell,int detail) {
    for (const StuntPark& park:StuntParks) {
        // Split the apron evenly between the street turn and the yard approach.
        const float yard=park.center.x+park.half.x;
        const float street=park.entrance.x-city.roads[park.road].edgeRadius();
        const V2 gate{(yard+street)*.5f,park.entrance.y};
        if (cell.x!=cellCoord(gate.x) || cell.y!=cellCoord(gate.y)) continue;
        const bool marine=zoneAt(park.center)==Zone::Breakwater;
        const RGB color=marine ? 0x51e5df : 0xff9042;
        const Mat enamel{marine ? 0x103e44u : 0x322f30u,.43f,.33f,0,Surface::Metal};
        Geo g{out.mesh,pose({gate,Shelf},0)};
        parkSign(g,park.name,enamel,color,detail);
        if (out.mesh.fixturesOnly()) continue;

        // Both drives lie flat on the quay. Sampling the terrain grid across the
        // seam would pull the Kiln apron up to the first rise inside the yard.
        const float west=yard-gate.x,east=street-gate.x;
        constexpr float half=StuntPark::EntranceHalfWidth;
        constexpr Mat asphalt{0x53595c,.56f,0,0,Surface::Asphalt};
        g.quad({west,-half,.006f},{east,-half,.006f},{east,half,.006f},{west,half,.006f},
               asphalt,{(east-west)/5,2*half/5});

        const Mat stripe{color,.51f,0,.54f,Surface::Marking};
        constexpr Mat white{0xe7e7d9,.56f,0,.17f,Surface::Marking};
        const float to=east-2.4f; // Keep the paint off the sidewalk slope.
        constexpr float paint=.032f; // Match the yard stripes at the seam.
        for (float side:{-1.f,1.f}) {
            const auto guide=[&](float offset,float width,Mat finish) {
                const float y=side*(StuntPark::LoopHalfWidth-offset),r=width*.5f;
                g.quad({west,y-r,paint},{to,y-r,paint},{to,y+r,paint},{west,y+r,paint},finish,{(to-west)/3,width/3});
            };
            guide(.5f,.52f,stripe);
            guide(1.1f,.20f,white);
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

#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat frameSteel{0x263541,.48f,.51f,0,Surface::Metal};
constexpr Mat zinc{0xa6b3b5,.35f,.63f,0,Surface::Metal};
constexpr Mat caution{0xe5ac39,.52f,.14f,.13f,Surface::Marking};
constexpr Mat seal=rubber(0x131d23);
constexpr Mat pine{0xb3895a,.73f};
constexpr Mat amberLens=lit(0xffa637,4.1f);

Geo atGrade(Geo yard,const City& city,V2 center,float yaw=0) {
    Geo g=yard.local({center,0},yaw);
    g.frame.origin.z=city.landHeight(g.frame.origin.xy());
    return g;
}

// Local +X is the visible face. Use the same two-metre texture scale on
// the folds in the sheet metal and on the flat panels between them.
void facing(Geo g,float x,float y,float z,float width,float height,Mat m) {
    V3 a{x,y-.5f*width,z-.5f*height},u{0,width,0},v=Up*height;
    g.quad(a,a+u,a+u+v,a+v,m,{width*.5f,height*.5f});
}

// A level, open-bottom shell. The skirt clears the downhill edge at the
// maximum permitted yard slope while the contact starts at local grade.
void casing(Geo g,V2 size,float top,Mat m) {
    const float x=size.x*.5f,y=size.y*.5f,low=-.025f*len(size);
    const V3 a{-x,-y,top},b{x,-y,top},c{x,y,top},d{-x,y,top};
    g.quad(a,b,c,d,m,size*.5f);
    auto wall=[&](V3 p,V3 q,float width) {
        V3 drop=Up*(top-low);
        g.quad(p-drop,q-drop,q,p,m,{width*.5f,drop.z*.5f});
    };
    wall(a,b,size.x);
    wall(b,c,size.y);
    wall(c,d,size.x);
    wall(d,a,size.y);
}

void freightBox(Geo g,float visibleSide,RGB color,bool cold,int detail) {
    constexpr V2 size{6.06f,2.44f};
    if (g.fixture(size,2.59f)) return;
    const Mat enamel{color,.46f,.32f,.065f,Surface::Metal};
    casing(g,size,2.59f,enamel);
    if (detail==2) return;

    Geo flank=g.local({0,visibleSide*1.22f,0},visibleSide*Pi*.5f);
    const Mat rim{tint(color,.61f),.46f,.38f,0,Surface::Metal};
    for (float z:{.165f,2.49f}) facing(flank,.009f,0,z,6.06f,.15f,rim);
    facing(g,3.038f,0,1.32f,2.26f,2.34f,seal);
    for (float s:{-1.f,1.f}) {
        facing(g,3.047f,s*.555f,1.32f,1.07f,2.26f,enamel);
        if (detail) {
            facing(g,3.056f,s*.71f,1.32f,.065f,2.29f,zinc);
            continue;
        }
        g.box({3.076f,s*.71f,1.32f},{.065f,.057f,2.36f},zinc);
        g.box({3.107f,s*.53f,.91f},{.046f,.44f,.062f},frameSteel);
        for (float z:{.42f,1.32f,2.22f}) facing(g,3.059f,s*1.084f,z,.24f,.078f,zinc);
        g.box({2.966f*s,visibleSide*1.227f,1.32f},{.12f,.114f,2.52f},rim);
    }
    if (detail) return;
    facing(g,3.06f,.33f,1.87f,.39f,.21f,caution);
    facing(g,3.06f,-.32f,1.79f,.31f,.46f,{0xdddcd1});

    // Fold the sheet on the working side and pick out the grooves in
    // paint on the less exposed back, visible from the adjacent plots.
    Geo back=g.local({0,-visibleSide*1.22f,0},-visibleSide*Pi*.5f);
    for (float z:{.165f,2.49f}) facing(back,.009f,0,z,6.06f,.15f,rim);
    for (int i=0;i<12;++i) {
        const float y=(i-5.5f)*.47f;
        facing(back,.009f,y,1.328f,.074f,2.16f,rim);
        V3 a{0,y-.144f,.248f},b{.053f,y-.091f,.248f};
        V3 c{.053f,y+.091f,.248f},d{0,y+.144f,.248f},rise=Up*2.16f;
        flank.quad(a,b,b+rise,a+rise,enamel,{.038f,1.08f});
        flank.quad(b,c,c+rise,b+rise,enamel,{.091f,1.08f});
        flank.quad(c,d,d+rise,c+rise,enamel,{.038f,1.08f});
        flank.quad(a+rise,b+rise,c+rise,d+rise,rim,{.04f,.14f});
    }
    if (cold) {
        flank.box({.076f,0,1.43f},{.078f,4.24f,.81f},frameSteel);
        flank.text({.124f,0,1.43f},{0,-1,0},Up,"RIMEHOOK ICE",.52f,lit(0xcaeff2,1.08f));
    }
}

void powerPack(Geo g,RGB color,int detail) {
    constexpr V2 size{1.62f,3.28f};
    if (g.mesh.layout || detail<2)
        solidBox(g,{0,-.38f,1.955f},{.94f,1.84f,.29f},frameSteel);
    if (g.fixture(size,1.81f)) return;
    const Mat housing{color,.51f,.29f,.055f,Surface::Metal};
    casing(g,size,1.81f,housing);
    if (detail==2) return;
    facing(g,.818f,-.49f,1.01f,1.99f,1.27f,seal);
    facing(g,.82f,1.06f,1.14f,.49f,.108f,lit(0x6aefe4,3.1f));
    if (detail) return;
    for (int i=0;i<7;++i) {
        const float z=.48f+i*.168f;
        g.quad({.902f,-1.44f,z},{.902f,.46f,z},{.818f,.46f,z+.09f},{.818f,-1.44f,z+.09f},
               zinc,{.95f,.062f});
    }
    for (float s:{-1.f,1.f}) {
        Geo end=g.local({0,s*1.64f,0},s*Pi*.5f);
        facing(end,.009f,0,.917f,1.34f,1.33f,frameSteel);
        for (int i=0;i<5;++i) facing(end,.017f,0,.43f+i*.24f,1.27f,.13f,housing);
    }
    facing(g,.815f,1.06f,1.03f,.76f,.91f,frameSteel);
    facing(g,.824f,1.06f,.81f,.32f,.098f,caution);
    facing(g,.818f,0,.15f,3.28f,.19f,frameSteel);
    for (int i=0;i<4;++i) facing(g,.477f,-.38f,1.865f+.061f*i,1.72f,.027f,zinc);
}

void skid(Geo g,float height,RGB color,int detail,bool onDeck=false) {
    constexpr V2 size{1.17f,1.14f};
    if (g.fixture(size,height) || detail==2) return;
    const Mat wrap{color,.61f,.04f};
    if (detail) {
        casing(g,size,height,wrap);
        return;
    }
    // Actual fork pockets between three timber runners.
    const float bottom=onDeck ? 0 : -.044f;
    for (float y:{-.506f,0.f,.506f})
        g.box({0,y,(.13f+bottom)*.5f},{1.17f,.128f,.13f-bottom},pine);
    g.box({0,0,.155f},{1.17f,1.14f,.05f},pine);
    g.box({0,0,(height+.18f)*.5f},{1.136f,1.11f,height-.18f},wrap);
    for (float s:{-1.f,1.f}) {
        const float y=s*.348f;
        facing(g,.575f,y,(height+.18f)*.5f,.041f,height-.18f,frameSteel);
        g.quad({-.568f,y-.02f,height+.006f},{.568f,y-.02f,height+.006f},
               {.568f,y+.02f,height+.006f},{-.568f,y+.02f,height+.006f},frameSteel);
    }
    facing(g,.576f,-.07f,height-.19f,.29f,.188f,{0xe9e8d6});
}

void dock(Geo g,float side,RGB color,int detail) {
    constexpr V2 size{2.6f,5.38f};
    skid(g.local({-.28f,side*1.55f,1.08f}),1.39f,color,detail,true);
    if (g.fixture(size,1.08f) || detail==2) return;
    casing(g,size,1.08f,{0x747672,.68f,0,0,Surface::Concrete});
    facing(g,1.309f,0,.955f,5.38f,.18f,caution);
    for (float s:{-1.f,1.f}) {
        if (detail) facing(g,1.317f,s*1.43f,.71f,.29f,.66f,seal);
        else g.box({1.346f,s*1.43f,.71f},{.109f,.29f,.66f},seal);
    }
    if (detail) return;
    facing(g,1.318f,0,.67f,2.29f,.71f,frameSteel);
    facing(g,1.327f,0,.91f,2.13f,.19f,zinc);
    for (float s:{-1.f,1.f}) {
        for (int i=0;i<3;++i) {
            const float y=s*(1.77f+i*.295f);
            g.quad({1.32f,y-.12f,.865f},{1.32f,y,.865f},{1.32f,y+.12f,1.045f},{1.32f,y,1.045f},seal);
        }
        facing(g,1.32f,s*2.38f,.69f,.22f,.094f,amberLens);
    }
}

void openGate(Geo g,int detail) {
    constexpr V2 size{.46f,.42f};
    if (g.mesh.layout || detail<2)
        solidBox(g,{0,0,1.99f},{.105f,.127f,1.68f},zinc);
    if (g.fixture(size,1.15f) || detail==2) return;
    casing(g,size,1.15f,caution);
    facing(g,.239f,0,.96f,.345f,.095f,amberLens);
    if (detail) return;
    facing(g,.239f,0,.52f,.322f,.57f,frameSteel);
    for (float s:{-1.f,1.f}) {
        Geo face=g.local(V3{},s>0 ? 0 : Pi);
        for (int i=0;i<4;++i) facing(face,.06f,0,1.39f+i*.424f,.127f,.207f,{0xc33f2e,.49f});
    }
    g.tube({-.249f,0,.93f},{-.216f,0,.93f},.124f,frameSteel,6);
}

} // namespace

void loadingGeometry(Tile& out,const City& city,const Lot& lot,int detail) {
    Geo yard{out.mesh,pose(lot.base,lot.yaw)};
    const auto block=cellKey(cellCoord(lot.base.x),cellCoord(lot.base.y));
    Rng rng{mixBits(lot.seed^mixBits(unsigned(block)))};
    const bool kiln=lot.zone==Zone::Kiln;
    const bool cold=lot.zone==Zone::Breakwater || rng.index(kiln ? 4 : 2)==0;
    const float side=rng.index(2) ? 1.f : -1.f;
    const int use=rng.index(10);
    const bool crosswise=use<(kiln ? 3 : 5);
    const bool freight=use<(kiln ? 7 : 8);
    constexpr RGB paint[]{0x9f5140,0xcb863f,0x3c6877,0x516075,0x627862};
    const RGB enamel=cold ? mixColor(0x668ba0,0xc2cabe,rng.value()) : paint[rng.index(5)];
    const RGB wrap=cold ? 0xa9bfcb : mixColor(0x946843,0xe1c691,rng.value());

    // The rear stop occupies the last three metres. Keep the central
    // 5.3 m approach clear between the two equipment strips.
    if (crosswise) {
        freightBox(atGrade(yard,city,{-6.16f,side*rng.range(.2f,2.22f)},side*Pi*.5f),
                   -side,enamel,cold,detail);
    } else {
        dock(atGrade(yard,city,{-6.17f,0}),-side,wrap,detail);
        if (freight)
            freightBox(atGrade(yard,city,{rng.range(-1.35f,1.92f),4.26f*side}),-side,enamel,cold,detail);
    }
    if (crosswise || !freight)
        powerPack(atGrade(yard,city,{rng.range(-2.75f,2.9f),-4.47f*side},side*Pi*.5f),
                  cold ? 0x9eb5b5 : 0x65767a,detail);
    if (crosswise || !freight || rng.index(3)==0) {
        const float y=(crosswise || !freight) ? side : -side;
        const V2 center{rng.range(-2.9f,3.61f),4.04f*y};
        Geo stack=atGrade(yard,city,center,rng.range(-.23f,.23f));
        skid(stack,rng.range(.79f,1.61f),wrap,detail);
    }
    if (rng.index(5)<3)
        openGate(atGrade(yard,city,{rng.range(5.7f,7.21f),side*3.06f}),detail);

    if (out.mesh.layout || detail) return;
    const Mat slab{kiln ? 0x74716au : 0x687076u,.69f,0,0,Surface::Concrete};
    const Mat stripe{kiln ? 0xcfa04eu : 0xc2c1abu,.59f,0,.05f,Surface::Marking};
    groundPatch(yard,city,{0,0},{15.84f,11.76f},slab);
    for (float s:{-1.f,1.f}) {
        const float y=s*(crosswise ? 2.32f : 1.72f);
        groundPatch(yard,city,{-.68f,y},{7.08f,.113f},stripe,2.f,.012f);
        groundPatch(yard,city,{5.44f,y},{2.86f,.113f},stripe,2.f,.012f);
    }
    groundPatch(yard,city,{-4.15f,0},{.14f,crosswise ? 4.48f : 3.26f},stripe,2.f,.012f);
    if (kiln && !crosswise && rng.index(2)) {
        // Recessed guide rails end short of the line at the dock face.
        for (float s:{-1.f,1.f}) {
            const V2 rail{1.28f,s*.76f};
            groundPatch(yard,city,rail,{10.42f,.19f},frameSteel,1.6f,.009f);
            groundPatch(yard,city,rail,{10.42f,.078f},zinc,1.6f,.014f);
        }
    } else if (cold) {
        groundPatch(yard,city,{3.45f,0},{.27f,4.96f},frameSteel,1.f,.009f);
        for (int i=-4;i<=4;++i)
            groundPatch(yard,city,{3.45f,.54f*i},{.087f,.43f},seal,1.f,.014f);
    }
}

} // namespace night

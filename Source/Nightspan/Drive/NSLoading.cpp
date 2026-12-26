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

// The reefer intake and the service end of the power pack use the same
// axial fan. Keep the guard in front of the blades, inside the end frame.
void intake(Geo g) {
    // Only the mouth of the recessed duct is visible.
    auto point=[](V2 p,float depth) { return V3{depth,p.x,p.y}; };
    for (int i=0;i<6;++i) {
        const float angle=i*Tau/6;
        const V2 a=dir(angle),b=dir((i+1)*Tau/6);
        g.quad({.006f,0,0},point(a*.322f,.006f),point(dir(angle+Tau/12)*.322f,.006f),
               point(b*.322f,.006f),seal);
        const V2 tip=a*.28f,root=dir(angle+.32f)*.062f;
        g.quad(point(root,.014f),point(tip,.014f),point(tip+right(tip)*.44f,.014f),
               point(root+right(root)*.76f,.014f),zinc);
        g.tri({.022f,0,0},point(a*.098f,.022f),point(b*.098f,.022f),frameSteel);
    }
    for (float z:{-.16f,0.f,.16f}) facing(g,.03f,0,z,.66f,.026f,frameSteel);
}

} // namespace

void freightBox(Geo g,float visibleSide,RGB color,bool cold,int detail) {
    constexpr V2 size{6.06f,2.44f};
    if (g.fixture(size,2.59f)) return;
    if (detail==2) return casing(g,size,2.59f,{color,.46f,.32f,.065f,Surface::Metal});
    const V3 p=g.frame.origin;
    casing(g,size-V2{.16f,.16f},.05f,seal); // Closes the gap on the downhill side.
    container(g,size.x,color,31,{.06f,.03f},{},mixBits(color^unsigned(std::lround(p.x*4))*73856093u^unsigned(std::lround(p.y*4+p.z))*19349663u),detail);
    if (cold && !detail) {
        Geo flank=g.local({0,visibleSide*1.22f,0},visibleSide*Pi*.5f);
        flank.box({.076f,0,1.43f},{.078f,4.24f,.81f},frameSteel);
        flank.text({.124f,0,1.43f},{0,-1,0},Up,"RIMEHOOK ICE",.52f,lit(0xcaeff2,1.08f));
        Geo cooler=flank.local({.106f,visibleSide*2.52f,0});
        cooler.box({-.033f,0,1.325f},{.066f,.748f,2.15f},zinc);
        intake(cooler.local({0,0,1.93f}));
        facing(cooler,.008f,0,1.06f,.61f,.88f,seal);
        for (int i=0;i<5;++i) facing(cooler,.018f,0,.73f+i*.158f,.61f,.055f,frameSteel);
        facing(cooler,.008f,0,.44f,.32f,.09f,caution);
    }
}

namespace {

void powerPack(Geo g,float streetEnd,RGB color,int detail) {
    constexpr V2 size{1.62f,3.28f};
    if (g.mesh.layout || detail<2)
        solidBox(g,{0,-.38f,1.955f},{.94f,1.84f,.29f},frameSteel);
    if (g.fixture(size,1.81f)) return;
    const Mat housing{color,.51f,.29f,.055f,Surface::Metal};
    casing(g,size,1.81f,housing);
    if (detail==2) return;
    if (!detail) {
        // It stands on a skid, between posts and under a lid. Three doors behind, a silencer and eyes for the crane on top.
        for (float s:{-1.f,1.f}) {
            g.box({s*.74f,0,.06f},{.18f,3.34f,.20f},frameSteel);
            for (float y:{-1.61f,1.61f}) {
                g.box({s*.78f,y,.98f},{.09f,.09f,1.66f},frameSteel);
                g.box({s*.62f,y*.90f,1.875f},{.03f,.14f,.10f},zinc);
            }
        }
        g.box({0,0,1.825f},{1.68f,3.34f,.05f},housing);
        Geo back=g.local({-.81f,0,0},Pi);
        const Mat leaf{tint(color,.90f),.51f,.29f,.03f,Surface::Metal};
        for (int i=-1;i<2;++i) {
            const float y=1.03f*float(i);
            facing(back,.004f,y,.98f,.97f,1.45f,seal);
            back.box({.014f,y,.98f},{.028f,.93f,1.41f},leaf);
            back.box({.052f,y+.36f,1.02f},{.045f,.035f,.22f},zinc);
            for (float z:{.48f,1.48f}) back.box({.022f,y-.47f,z},{.05f,.06f,.12f},frameSteel);
            if (i) for (int k=0;k<6;++k) facing(back,.031f,y,.50f+.07f*float(k),.60f,.034f,seal);
        }
        facing(back,.031f,-.12f,1.42f,.36f,.22f,caution);
        back.text({.031f,0,.74f},{0,-1,0},Up,"400 V",.20f,{0xe8e6dc,.6f});
        g.tube({-.50f,1.18f,1.84f},{-.50f,1.18f,2.36f},.065f,zinc,8,false);
        g.cone({-.50f,1.18f,2.39f},{-.50f,1.18f,2.47f},.12f,.015f,frameSteel,8);
    }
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
        if (s==streetEnd) intake(end.local({.016f,0,1.14f}));
        const int rows=s==streetEnd ? 2 : 5;
        for (int i=0;i<rows;++i) facing(end,.017f,0,.43f+i*.24f,1.27f,.13f,housing);
    }
    facing(g,.815f,1.06f,1.03f,.76f,.91f,frameSteel);
    facing(g,.824f,1.06f,.81f,.32f,.098f,caution);
    facing(g,.818f,0,.15f,3.28f,.19f,frameSteel);
    for (int i=0;i<4;++i) facing(g,.477f,-.38f,1.865f+.061f*i,1.72f,.027f,zinc);
}

// Nested returns from the Lantern stalls. Leave the top tub open and
// repeat the chipped corner and handholds from the market counters.
void returnBins(Geo g,float height,Mat tub) {
    constexpr Mat paint{0xe3ded1,.59f};
    const int count=int(std::round((height-.18f)/.3f));
    const float pitch=(height-.18f)/count;
    // Fold the upper lip back into the shadowed well.
    for (int i=0;i<4;++i) {
        Geo wall=g.local({0,0,height},i*Pi*.5f);
        facing(wall,.54f,0,(.18f-height)*.5f,1.08f,height-.18f,tub);
        wall.quad({.54f,-.54f,0},{.54f,.54f,0},{.48f,.48f,0},{.48f,-.48f,0},zinc);
        wall.quad({.48f,-.48f,0},{.48f,.48f,0},{.48f,.48f,-.18f},{.48f,-.48f,-.18f},tub);
    }
    const float floor=height-.18f;
    g.quad({-.48f,-.48f,floor},{.48f,-.48f,floor},{.48f,.48f,floor},{-.48f,.48f,floor},frameSteel);
    for (int i=0;i<count;++i) {
        const float top=height-i*pitch;
        if (i) g.box({0,0,top-.026f},{1.14f,1.14f,.052f},zinc);
        facing(g,.548f,0,top-.111f,.28f,.061f,seal);
    }
    const V3 p{.548f,-.32f,height-.143f};
    facing(g,p.x,p.y+.023f,p.z,.108f,.15f,paint);
    facing(g,p.x,p.y-.054f,p.z-.023f,.046f,.104f,paint);
    g.tri(p+V3{0,-.077f,.029f},p+V3{0,-.031f,.029f},p+V3{0,-.031f,.075f},paint);
}

void skid(Geo g,float height,RGB color,bool returns,int detail,bool onDeck=false) {
    constexpr V2 size{1.17f,1.14f};
    if (g.fixture(size,height) || detail==2) return;
    const Mat wrap{color,returns ? .49f : .61f,.04f};
    if (detail) {
        casing(g,size,height,wrap);
        return;
    }
    // Actual fork pockets between three timber runners.
    const float bottom=onDeck ? 0 : -.044f;
    for (float y:{-.506f,0.f,.506f})
        g.box({0,y,(.13f+bottom)*.5f},{1.17f,.128f,.13f-bottom},pine);
    g.box({0,0,.155f},{1.17f,1.14f,.05f},pine);
    if (returns) {
        returnBins(g,height,wrap);
        return;
    }
    g.box({0,0,(height+.18f)*.5f},{1.136f,1.11f,height-.18f},wrap);
    for (float s:{-1.f,1.f}) {
        const float y=s*.348f;
        facing(g,.575f,y,(height+.18f)*.5f,.041f,height-.18f,frameSteel);
        g.quad({-.568f,y-.02f,height+.006f},{.568f,y-.02f,height+.006f},
               {.568f,y+.02f,height+.006f},{-.568f,y+.02f,height+.006f},frameSteel);
    }
    facing(g,.576f,-.07f,height-.19f,.29f,.188f,{0xe9e8d6});
}

// Both frames bolt to the raised stop. Nothing stands on the apron.
void dockFrame(Geo g,float side,bool gantry,int detail) {
    constexpr Mat ochre{0xc98532,.48f,.33f,0,Surface::Metal};
    constexpr Mat marine{0x275163,.43f,.27f,0,Surface::Metal};
    const Mat finish=gantry ? ochre : marine;
    const float head=gantry ? 4.56f : 3.97f;
    for (float s:{-1.f,1.f}) {
        const float y=s*2.48f;
        g.box({0,y,(head+1.08f)*.5f},{.24f,.21f,head-1.08f},frameSteel);
        if (detail) continue;
        g.box({0,y,1.155f},{.62f,.34f,.15f},finish);
        facing(g,.128f,y,1.61f,.21f,.29f,caution);
        if (gantry) g.beam({0,y,head-.61f},{0,y-s*.4f,head},.112f,.12f,zinc);
        else g.beam({0,y,head-.74f},{1.18f,y,head+.08f},.105f,.12f,zinc);
    }
    if (!gantry) {
        // Shed rain away from the truck and the dock edge.
        Geo roof=g.local({0,0,head},0,.13f);
        roof.box({.14f,0,.096f},{2.86f,5.76f,.21f},marine);
        if (detail) return;
        roof.box({1.54f,0,.012f},{.096f,5.79f,.145f},zinc);
        for (float y:{-2.48f,2.48f}) roof.box({.14f,y,-.068f},{2.71f,.144f,.14f},frameSteel);
        return;
    }

    // The hoist is stopped over the strapped pallet, clear of the truck.
    g.box({0,0,head+.17f},{.31f,5.55f,.34f},ochre);
    Geo trolley=g.local({0,side*1.55f,0});
    trolley.box({0,0,head-.21f},{.56f,.74f,.42f},frameSteel);
    if (detail) return;
    g.box({0,0,head+.019f},{.42f,5.58f,.066f},zinc);
    facing(trolley,.288f,0,head-.21f,.59f,.24f,ochre);
    for (float s:{-1.f,1.f}) {
        trolley.tube({0,s*.2f,head-.41f},{0,s*.2f,2.77f},.023f,frameSteel,5,false);
        trolley.beam({0,s*.348f,2.72f},{0,s*.348f,2.47f},.047f,.05f,seal);
    }
    trolley.box({0,0,2.77f},{.21f,.9f,.145f},ochre);
}

void dock(Geo g,float side,RGB color,bool gantry,bool cold,int detail) {
    constexpr V2 size{2.6f,5.38f};
    skid(g.local({-.28f,side*1.55f,1.08f}),1.39f,color,cold,detail,true);
    if (g.fixture(size,1.08f) || detail==2) return;
    dockFrame(g.local({-.28f,0,0}),side,gantry,detail);
    Mat deck{0x747672,.68f,0,0,Surface::Concrete};
    if (!gantry) deck.shelter=255;
    casing(g,size,1.08f,deck);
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
    const RGB wrap=cold ? 0x547e85 : mixColor(0x946843,0xe1c691,rng.value());

    // The rear stop occupies the last three metres. Keep the central
    // 5.3 m approach clear between the two equipment strips.
    if (crosswise) {
        freightBox(atGrade(yard,city,{-6.16f,side*rng.range(.2f,2.22f)},side*Pi*.5f),
                   -side,enamel,cold,detail);
    } else {
        dock(atGrade(yard,city,{-6.17f,0}),-side,wrap,kiln && !cold,cold,detail);
        if (freight)
            freightBox(atGrade(yard,city,{rng.range(-1.35f,1.92f),4.26f*side}),-side,enamel,cold,detail);
    }
    if (crosswise || !freight)
        powerPack(atGrade(yard,city,{rng.range(-2.75f,2.9f),-4.47f*side},side*Pi*.5f),
                  -side,cold ? 0x9eb5b5 : 0x65767a,detail);
    if (crosswise || !freight || rng.index(3)==0) {
        const float y=(crosswise || !freight) ? side : -side;
        const V2 center{rng.range(-2.9f,3.61f),4.04f*y};
        Geo stack=atGrade(yard,city,center,rng.range(-.23f,.23f));
        skid(stack,rng.range(.79f,1.61f),wrap,cold,detail);
    }
    if (rng.index(5)<3)
        openGate(atGrade(yard,city,{rng.range(5.7f,7.21f),side*3.06f}),detail);

    if (out.mesh.layout || detail==2) return;
    const Mat slab{kiln ? 0x74716au : 0x687076u,.69f,0,0,Surface::Concrete};
    groundPatch(yard,city,{0,0},{15.84f,11.76f},slab);
    if (detail) return;
    const Mat stripe{kiln ? 0xcfa04eu : 0xc2c1abu,.59f,0,.05f,Surface::Marking};
    for (float s:{-1.f,1.f}) {
        // Flush returns follow the two sides of the 5.3 m curb cut.
        groundPatch(yard,city,{7.67f,s*4.21f},{.18f,3.12f},stripe,2.f,.012f);
        groundPatch(yard,city,{7.08f,s*2.74f},{1.f,.18f},stripe,2.f,.012f);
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

#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat frameMetal{0x26363e,.39f,.58f,0,Surface::Metal};
constexpr Mat brushed{0xa1adae,.32f,.71f,0,Surface::Metal};
constexpr Mat stone{0xb7afa0,.64f,0,0,Surface::Concrete};
constexpr Mat soil{0x5e4c39,.94f,0,0,Surface::Rock};
constexpr Mat recess{0x14191d,.72f};

} // namespace

void facePanel(Geo g,V3 p,float width,float height,Mat finish) {
    const V3 w{0,width*.5f,0},h=Up*(height*.5f);
    g.quad(p-w-h,p+w-h,p+w+h,p-w+h,finish,{width,height});
}

namespace {

// The shell is open at grade. Use the same wall faces for foundations and
// distant kiosks, capping only those that aren't covered by a separate roof.
void shell(Geo g,V2 size,float top,Mat finish,bool cap=true) {
    constexpr float embed=.095f;
    const float z=(top-embed)*.5f;
    const V2 h=size*.5f;
    for (float end:{-1.f,1.f}) {
        facePanel(g.local({},end*Pi*.5f),{h.y,0,z},size.x,top+embed,finish);
        facePanel(g.local({},end>0 ? 0 : Pi),{h.x,0,z},size.y,top+embed,finish);
    }
    if (cap) g.quad({-h,top},{h.x,-h.y,top},{h,top},{-h.x,h.y,top},finish);
}

void footing(Geo g,const City& city,V2 size,float top,Mat finish,int detail) {
    shell(g,size,top,finish);
    if (!detail)
        groundPatch(g,city,{},size+V2{.16f,.16f},{0x080811,1,0,.54f,Surface::Shade},1,.014f);
}

// A door or a hatch on a wall that looks along +X: a dark gap around it, a leaf that stands proud, a handle and hinges.
void hatch(Geo g,V3 p,V2 size,Mat leaf,float handle) {
    facePanel(g,p+V3{.004f,0,0},size.x+.036f,size.y+.036f,recess);
    g.box(p+V3{.012f,0,0},{.024f,size.x,size.y},leaf);
    const Mat field{tint(leaf.color,.84f),leaf.rough,leaf.metal,0,leaf.surface};
    facePanel(g,p+V3{.0265f,0,size.y*.21f},size.x*.74f,size.y*.42f,field);
    g.box(p+V3{.050f,handle*(size.x*.5f-.075f),-.04f},{.045f,.032f,std::min(.24f,size.y*.4f)},brushed);
    for (float z:{-.38f,.38f}) g.box(p+V3{.020f,-handle*size.x*.5f,z*size.y},{.044f,.05f,.10f},frameMetal);
}
void slots(Geo g,V3 p,float width,int n) {
    for (int i=0;i<n;++i) facePanel(g,p+V3{0,0,.065f*float(i)},width,.032f,recess);
}

// Four salvaged auditorium chairs share a plinth opposite the ticket hatch.
// Keep the hinge, back and raised seat inside the old bench footprint.
void theatreSeats(Geo g,const City& city,Mat fabric,Mat light,Rng rng,int detail) {
    constexpr V2 size{.60f,2.46f};
    if (g.fixture(size,.91f,{},Fixture::Bench) || detail>=2) return;
    if (detail) {
        shell(g,size,.45f,fabric);
        facePanel(g,{-.18f,0,.68f},2.42f,.46f,fabric);
        facePanel(g.local({},Pi),{.18f,0,.68f},2.42f,.46f,fabric);
        return;
    }
    footing(g,city,{.53f,2.38f},.33f,frameMetal,detail);
    facePanel(g,{.27f,0,.22f},2.19f,.035f,light);
    const int raised=rng.index(4);
    for (int i=0;i<4;++i) {
        Geo chair=g.local({0,(i-1.5f)*.61f,0});
        chair.local({-.205f,0,.62f},0,.12f).box({},{.12f,.55f,.57f},fabric);
        const float tilt=i==raised ? 1.39f : 0;
        chair.local({-.11f,0,.397f},0,tilt).box({.20f,0,0},{.406f,.54f,.134f},fabric);
    }
    for (int i=-2;i<=2;++i) {
        Geo arm=g.local({0,i*.60f,0});
        arm.box({.004f,0,.465f},{.42f,.049f,.27f},frameMetal);
        arm.quad({-.22f,-.03f,.603f},{.23f,-.03f,.603f},{.23f,.03f,.603f},{-.22f,.03f,.603f},steel(0xdbac60));
    }
}

} // namespace

void seat(Geo g,const City& city,Mat timber,Mat light,int detail) {
    constexpr V2 size{.60f,2.46f};
    if (g.fixture(size,.47f,{},Fixture::Bench) || detail>=2) return;
    if (detail) return footing(g,city,size,.47f,timber,detail);
    footing(g,city,{.53f,2.38f},.35f,stone,detail);
    g.box({0,0,.37f},{.49f,2.31f,.04f},frameMetal);
    facePanel(g,{.25f,0,.37f},2.18f,.027f,light);
    for (int i=-1;i<=1;++i)
        g.box({.204f*i,0,.43f},{.192f,size.y,.08f},timber);
}

namespace {

void shrubBed(Geo g,const City& city,Mat finish,Rng rng,bool flowers,bool kiln,int detail) {
    constexpr V2 size{.94f,2.34f};
    if (g.fixture(size,.50f) || detail>=2) return;
    footing(g,city,size,.50f,finish,detail);
    if (detail) {
        g.leafCluster({0,0,.77f},{.54f,1.12f,.41f},0,0x638451,rng,detail,flowers);
        return;
    }
    // Old fish tubs have a rolled lip and recessed handholds at either end.
    if (kiln) {
        const Mat porcelain{0xe3dcc6,.57f};
        facePanel(g,{.474f,0,.447f},2.34f,.075f,porcelain);
        for (float end:{-1.f,1.f}) {
            Geo cap=g.local({0,1.17f*end,0},end*Pi*.5f);
            facePanel(cap,{.004f,0,.447f},.94f,.075f,porcelain);
            facePanel(cap,{.004f,0,.34f},.32f,.083f,recess);
        }
        for (int i=-2;i<=2;++i) facePanel(g,{.474f,i*.43f,.23f},.052f,.3f,brushed);
    }
    g.quad({-.39f,-1.08f,.505f},{.39f,-1.08f,.505f},{.39f,1.08f,.505f},{-.39f,1.08f,.505f},soil);
    for (int i=-1;i<=1;++i) {
        const float h=rng.range(.24f,.43f);
        g.leafCluster({0,.68f*i,.46f+h},{.49f,.52f,h},0,0x659358,Rng{rng.next()},1,flowers && i!=0);
    }
}

// A low spreading tree trained over a stone seat. Only the trunk and
// retaining wall are rigid. Keep the crown below the three metre envelope.
void garden(Geo g,const City& city,Mat timber,Mat light,Rng rng,bool flowers,bool inward,int detail) {
    constexpr V2 size{1.72f,2.72f};
    const float lean=rng.range(-.20f,.20f);
    const V3 top{-.12f,lean,rng.range(2.03f,2.19f)};
    g.fixture(size,.48f);
    if (g.fixture({.18f,.18f},top.z)) return;
    constexpr Mat bark{0x62564b,.82f};
    const RGB leaf=mixColor(0x42765e,0xb6bc73,rng.value());
    // Train the canopy along the depth of the court even where the seat
    // faces the walk. Long arms shade the landing without narrowing the path.
    const V3 along=inward ? V3{0,1,0} : V3{1,0,0};
    const V3 across=cross(Up,along);
    if (detail>=2) {
        g.cone({0,0,-.02f},top,.12f,.04f,bark,3,false);
        g.bough(top,along*1.75f,across*.16f+Up*.64f,flowers ? Picture::Bloom : Picture::Crown,0xe6f3dd);
        g.bough(top,across*1.21f,along*.16f+Up*.64f,flowers ? Picture::Bloom+1 : Picture::Crown+1,0xe6f3dd);
        return;
    }
    footing(g,city,size,detail ? .48f : .37f,stone,detail);
    if (detail) {
        g.cone({0,0,.45f},top,.12f,.04f,bark,4,false);
        g.leafCluster(top,inward ? V3{1.06f,1.50f,.63f} : V3{1.51f,1.06f,.63f},0,leaf,rng,detail,flowers);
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
    for (int i=0;i<4;++i) {
        const bool longArm=i<2;
        const V3 arm=(longArm ? along : across)*(i%2 ? 1.f : -1.f);
        const V3 start=lerp(fork,top,.13f*i);
        const V3 end=arm*(longArm ? 1.08f : .67f)+Up*(top.z+rng.range(-.22f,.03f));
        const V3 knee=lerp(start,end,.48f)+Up*.14f;
        g.cone(start,knee,.056f,.033f,bark,4,false);
        g.cone(knee-Up*.023f,end,.038f,.014f,bark,3,false);
        const float radius=longArm ? .71f : .58f;
        g.leafCluster(end,{radius,radius,.49f},lean,leaf,Rng{rng.next()},longArm ? 0 : 1,flowers && i%2);
    }
    g.leafCluster(top,{.83f,.88f,.62f},lean,leaf,rng,0,flowers);
}

// Two spill levels echo the gauges on Orbital Road. The lower bowl catches
// the upper spill and the second curtain falls into the seat's reflecting pool.
void tidePool(Geo g,const City& city,Mat timber,Mat light,Rng rng,int detail) {
    constexpr V2 size{1.72f,2.72f};
    constexpr Mat pool{0x236776,.12f,.27f,.38f,Surface::Water};
    constexpr Mat ceramic{0x236370,.22f,.24f};
    constexpr Mat spill{0x77e6dd,.14f,.25f,1.18f};
    const V3 stem{-.14f,0,0};
    const float high=rng.range(1.76f,2.14f);
    g.fixture(size,.48f);
    if (g.fixture({1.08f,1.08f},high+.035f,stem)) return;
    Geo column=g.local(stem,rng.range(0,Pi));
    if (detail) {
        const bool far=detail>=2;
        if (!far) shell(g,size,.48f,stone);
        column.tube({0,0,far ? 0.f : .48f},{0,0,high},.09f,brushed,3,false);
        for (bool upper:{false,true}) {
            const float h=upper ? high : 1.11f,r=upper ? .32f : .54f;
            column.cone({0,0,h-.23f},{0,0,h},0,r,far ? light : ceramic,4,false);
            if (!far) column.cone({0,0,h},{0,0,h+.035f},r,0,light,4,false);
        }
        return;
    }
    footing(g,city,size,.40f,stone,detail);
    g.quad({-.77f,-1.27f,.411f},{.44f,-1.27f,.411f},{.44f,1.27f,.411f},{-.77f,1.27f,.411f},pool);
    g.box({.65f,0,.44f},{.42f,2.72f,.08f},timber);
    facePanel(g,{.865f,0,.32f},2.52f,.035f,light);
    column.tube({0,0,.4f},{0,0,high-.14f},.085f,brushed,7,false);
    for (bool upper:{false,true}) {
        const float h=upper ? high : 1.11f,r=upper ? .32f : .54f;
        constexpr int facets=10;
        column.cone({0,0,h-.21f},{0,0,h-.04f},.10f,r,ceramic,facets,false);
        column.tube({0,0,h-.04f},{0,0,h},r,light,facets,false);
        column.cone({0,0,h},{0,0,h+.01f},r,0,pool,facets,false);
        for (int i=0;i<5;++i) {
            const V2 d=dir((i+(upper ? .5f : 0.f))*Tau/5);
            const V2 w=right(d)*.052f;
            const V2 lip=d*(r*std::cos(Pi/facets));
            const V3 a{lip-w,h},b{lip+w,h};
            const V3 c{d*(r+.04f)+w*.55f,upper ? 1.11f : .41f};
            const V3 e{d*(r+.04f)-w*.55f,c.z};
            column.quad(a,e,c,b,spill);
            column.quad(b,c,e,a,pool);
        }
    }
    for (float end:{-1.f,1.f})
        g.leafCluster({-.13f,end*.98f,.55f},{.38f,.28f,.26f},0,0x76a775,Rng{rng.next()},1,true);
}

// A pair of relief prints hung from the collection hood. Each run shares
// a sunset ink, with the bridge deck continuing across the two sheets.
void prints(Geo g,Rng rng,int detail) {
    constexpr Mat paper=lit(0xffebc3,1.12f);
    const Mat sunset=lit(rng.index(2) ? 0xe05331 : 0xc53f6d,.91f);
    constexpr Mat ink=lit(0x123159,.44f);
    constexpr Mat sea=lit(0x15858e,.68f);
    const float sunSide=rng.index(2) ? 1.f : -1.f;
    for (float side:{-1.f,1.f}) {
        Geo sheet=g.local({.306f,.758f*side,1.28f});
        if (!detail) {
            sheet.box({.047f,0,0},{.10f,.96f,1.56f},brushed);
            for (float y:{-.32f,.32f}) sheet.box({.05f,y,.86f},{.043f,.036f,.18f},frameMetal);
        }
        facePanel(sheet,{.103f,0,0},.88f,1.48f,paper);
        facePanel(sheet,{.109f,0,.18f},.76f,.88f,sunset);
        facePanel(sheet,{.109f,0,-.445f},.76f,.37f,sea);
        if (detail) continue;
        if (side==sunSide) {
            const V3 sun{.114f,side*.083f,.32f};
            auto ray=[](int k) {const V2 p=dir(k*Tau/10)*.174f;return V3{0,p.x,p.y};};
            for (int i=0;i<10;++i) sheet.tri(sun,sun+ray(i),sun+ray(i+1),paper);
        } else {
            for (int i=0;i<3;++i) {
                const V3 tip{.114f,side*.084f,.36f-.09f*i};
                sheet.tri(tip,tip+V3{0,.17f,.07f},tip+V3{0,-.13f,.05f},ink);
            }
        }
        const float pier=-side*.17f;
        facePanel(sheet,{.122f,0,-.18f},.76f,.09f,ink);
        facePanel(sheet,{.119f,pier,.005f},.07f,.80f,ink);
        for (float edge:{-.38f,.38f})
            sheet.tri({.124f,pier,.39f},{.124f,std::min(pier,edge),-.15f},{.124f,std::max(pier,edge),-.15f},ink);
        for (int i=0;i<4;++i)
            facePanel(sheet,{.128f,-pier,-.32f-.078f*i},rng.range(.09f,.30f),.029f,paper);
        facePanel(sheet,{.12f,0,-.687f},.16f,.018f,ink);
    }
}

void parcels(Geo g,const City& city,Mat enamel,Mat light,Rng rng,bool laundry,bool exhibition,int detail) {
    constexpr V2 size{.88f,2.68f};
    g.roof({1.f,0,2.41f},{1.14f,3.12f,.24f});
    if (g.fixture(size,2.22f)) return;
    // A rising canopy drains behind the bank. Its braces land on the
    // locker stiles, keeping the approach clear for passengers with bags.
    const V3 a{.44f,-1.56f,2.34f},b{1.57f,-1.56f,2.54f},width{0,3.12f,0},down{0,0,-.12f};
    g.quad(a,b,b+width,a+width,frameMetal);
    facePanel(g,{1.57f,0,2.48f},3.12f,.12f,frameMetal);
    if (detail>=2) return shell(g,size,2.34f,enamel);
    // Recess the bank behind the frames so the prints stay within the stiles.
    const float depth=exhibition ? .74f : size.x;
    const float shift=(depth-size.x)*.5f;
    if (detail) shell(g.local({shift,0,0}),{depth,size.y},2.22f,enamel,false);
    else {
        footing(g,city,size,.18f,frameMetal,detail);
        g.box({shift-.004f,0,1.20f},{depth-.008f,2.68f,2.04f},frameMetal);
    }
    // The upturned lip carries the existing strip light.
    g.box({-.045f,0,2.28f},{.97f,3.12f,.12f},frameMetal);
    g.quad(a+down,a+down+width,b+down+width,b+down,frameMetal);
    g.quad(a,a+down,b+down,b,frameMetal);
    g.quad(a+width,b+width,b+width+down,a+width+down,frameMetal);
    facePanel(g,{1.575f,0,2.48f},2.92f,.057f,light);
    if (exhibition) prints(g,rng,detail);
    if (detail) {
        facePanel(g,{.446f,0,1.22f},.49f,1.94f,frameMetal);
        if (!exhibition) for (float side:{-1.f,1.f})
            facePanel(g,{.446f,side*(laundry ? .51f : .76f),1.20f},laundry ? .48f : 1.f,.06f,frameMetal);
        return;
    }
    for (float side:{-1.f,1.f}) {
        g.beam({.41f,side*1.306f,1.95f},{1.32f,side*1.306f,2.39f},.061f,.061f,brushed);
        g.box({.436f+shift,side*1.306f,1.20f},{.032f-2*shift,.068f,2.04f},enamel);
        Geo end=g.local({0,side*1.34f,0},side*Pi*.5f);
        facePanel(end,{.005f,-side*shift,1.20f},depth-.10f,1.94f,enamel);
        for (int i=0;i<3;++i) facePanel(end,{.01f,0,1.90f+i*.065f},.48f,.032f,recess);
    }
    // Behind, sheets in the color of the bank between their posts, and the way in for whoever repairs it.
    Geo back=g.local({-.44f,0,0},Pi);
    for (float y:{-1.30f,-.435f,.435f,1.30f}) back.box({.014f,y,1.20f},{.028f,.07f,2.04f},frameMetal);
    for (float y:{-.8675f,.8675f}) facePanel(back,{.006f,y,1.20f},.795f,1.96f,enamel);
    hatch(back,{0,0,1.10f},{.74f,1.66f},enamel,1);
    slots(back,{.03f,0,.42f},.46f,5);
    back.box({.05f,-.8675f,.62f},{.10f,.34f,.46f},brushed); // The meter, and the cable that feeds it.
    back.tube({.04f,-.8675f,.20f},{.04f,-.8675f,.40f},.022f,frameMetal,6,false);
    // Long outer doors take hanging uniforms at Northline.
    if (!exhibition) for (int col:{-2,-1,1,2}) {
        const float y=.505f*col;
        const int rows=laundry && std::abs(col)==2 ? 1 : rng.index(2)+2;
        const float pitch=1.94f/rows;
        for (int i=0;i<rows;++i) {
            const float z=.23f+pitch*(i+.5f);
            facePanel(g,{.438f,y,z},.482f,pitch-.024f,rng.index(4) ? enamel : brushed);
            facePanel(g,{.445f,y+.135f,z},.134f,.058f,recess);
            facePanel(g,{.446f,y-.16f,z+pitch*.34f},.069f,.034f,rng.index(5) ? stone : light);
        }
    }
    g.box({.423f+shift,0,1.30f},{.102f-2*shift,.47f,.86f},brushed);
    facePanel(g,{.48f,0,1.42f},.405f,.43f,glass());
    facePanel(g,{.486f,0,1.46f},.333f,.26f,lit(0x85dbd7,1.45f));
    g.box({.514f,0,1.06f},{.08f,.31f,.12f},frameMetal);
    facePanel(g,{.56f,0,1.07f},.21f,.025f,light);
}

// A brass box office on the theatre lanes. The canopy steps forward over
// the hatch, with a returning row of lights visible along the pavement.
void boxOffice(Geo g,Mat light,bool collection,int detail) {
    constexpr Mat brass=steel(0xd7a156);
    const Mat velvet{collection ? 0x81275au : 0x9e1938u,.79f,0,.18f};
    constexpr Mat wine{0x491229,.62f,0,.14f};
    if (detail) {
        g.quad({.86f,-1.46f,2.42f},{1.58f,-1.46f,2.42f},{1.58f,1.46f,2.42f},{.86f,1.46f,2.42f},wine);
        facePanel(g,{1.58f,0,2.32f},2.92f,.20f,wine);
        facePanel(g,{1.586f,0,2.32f},1.60f,.065f,light);
        for (float side:{-1.f,1.f})
            facePanel(g.local({1.22f,side*1.46f,2.32f},side*Pi*.5f),{0,0,0},.72f,.20f,brass);
        return;
    }
    g.box({1.07f,0,2.32f},{.98f,2.92f,.20f},wine);
    g.box({1.27f,0,2.34f},{.62f,1.74f,.28f},brass);
    facePanel(g,{1.586f,0,2.34f},1.65f,.225f,wine);
    for (float side:{-1.f,1.f}) {
        facePanel(g,{1.565f,side*1.16f,2.32f},.55f,.055f,light);
        Geo end=g.local({1.07f,side*1.46f,2.32f},side*Pi*.5f);
        facePanel(end,{.006f,0,0},.93f,.055f,light);
    }
    g.text({1.594f,0,2.34f},{0,-1,0},Up,collection ? "WILL CALL" : "TICKETS",.178f,light,.75f);
    for (float side:{-1.f,1.f}) for (int i=0;i<4;++i)
        facePanel(g,{1.565f,side*(.936f+.15f*i),2.256f},.055f,.055f,light);
    // Gather the velvet beside the glazing, with the pass-through below.
    g.box({.36f,0,1.786f},{.035f,2.50f,1.10f},glass(0x283651));
    g.box({.36f,0,1.246f},{.10f,2.50f,.038f},brass);
    g.box({.425f,0,1.015f},{.70f,2.50f,.11f},brass);
    g.box({.25f,0,1.097f},{.31f,.53f,.054f},wine);
    facePanel(g,{.785f,0,.56f},2.38f,.64f,wine);
    for (int i=-4;i<=4;++i) {
        const V3 heel{.792f,.028f*i,.255f};
        g.tri(heel,{.792f,.269f*i+.071f,.844f},{.792f,.269f*i-.071f,.844f},brass);
    }
    for (float side:{-1.f,1.f}) {
        const V3 tie{.56f,side*1.066f,1.46f};
        auto fold=[&](int k,float y,float z) {return V3{.52f+.116f*(k%2),side*(1.25f-y*k),z};};
        for (int i=0;i<6;++i) {
            const int a=side>0 ? i+1 : i,b=side>0 ? i : i+1;
            const V3 v=fold(a,.042f,tie.z),w=fold(b,.042f,tie.z);
            g.quad(v,w,fold(b,.126f,2.36f),fold(a,.126f,2.36f),i%2 ? velvet : wine);
            g.quad(fold(a,.071f,1.07f),fold(b,.071f,1.07f),w,v,i%2 ? wine : velvet);
        }
        g.box(tie,{.19f,.37f,.070f},brass);
        facePanel(g,{.785f,side*1.32f,1.58f},.064f,1.17f,light);
    }
}

// Silver fish lie on inclined, ice-filled trays under the stall lamps.
// Keep the old high-water band and sockets exposed at both ends.
void fishTrays(Geo g,Mat enamel,Rng rng) {
    constexpr Mat ice{0xd0edf3,.19f,.18f,.56f};
    constexpr Mat scales{0xb1d5d9,.28f,.55f,.25f};
    constexpr Mat skin{0x225a74,.32f,.44f,.13f};
    for (float side:{-1.f,1.f}) {
        const float y=.61f*side;
        g.tube({.20f,y,2.14f},{.20f,y,2.36f},.018f,frameMetal,4,false);
        g.cone({.20f,y,2.04f},{.20f,y,2.15f},.21f,.068f,enamel,7,false);
        g.cone({.20f,y,2.f},{.20f,y,2.05f},0,.16f,lit(0xffe7bf,2.1f),7,false);
        g.box({.10f,y,1.064f},{.35f,1.07f,.208f},frameMetal);
        Geo tray=g.local({.31f,y,1.22f},0,-.34f);
        tray.box({0,0,-.067f},{.92f,1.17f,.134f},brushed);
        tray.box({0,0,-.016f},{.83f,1.09f,.06f},ice);
        for (int i=-1;i<=1;++i) {
            Geo fish=tray.local({rng.range(-.035f,.035f),.342f*i,.014f},rng.range(-.15f,.15f));
            const V3 snout{.31f,0,0},tail{-.208f,0,.026f},back{.115f,0,.119f};
            const V3 left{.086f,-.113f,0},rightFin{.086f,.113f,0};
            fish.tri(snout,rightFin,back,scales);
            fish.tri(snout,back,left,skin);
            fish.tri(back,rightFin,tail,scales);
            fish.tri(left,back,tail,skin);
            fish.tri(tail,{-.35f,.108f,.046f},{-.35f,-.108f,.046f},skin);
            fish.tri({.233f,.023f,.037f},{.191f,.041f,.057f},{.191f,.010f,.075f},recess);
        }
    }
}

} // namespace

void counter(Geo g,const City& city,const Lot& lot,Mat enamel,Mat light,Rng rng,bool theatre,int detail) {
    constexpr V2 size{1.56f,2.78f};
    if (g.fixture(size,2.48f,{},Fixture::Counter)) return;
    // Keep the roof line and recess at distance. Only the near mesh needs
    // a deep, open service hatch and a complete interior.
    if (detail) {
        const bool far=detail>=2;
        shell(g,size,far ? 2.48f : 2.36f,enamel,far);
        facePanel(g,{.79f,0,1.70f},2.5f,1.32f,recess);
        if (far) {
            g.quad({.78f,-1.46f,2.48f},{1.58f,-1.46f,2.20f},{1.58f,1.46f,2.20f},{.78f,1.46f,2.48f},enamel);
            return;
        }
        facePanel(g,{.795f,0,1.60f},2.50f,.075f,brushed);
        facePanel(g,{.795f,0,1.01f},2.50f,.10f,brushed);
    } else {
        footing(g,city,{1.46f,2.68f},.14f,frameMetal,detail);
        g.box({0,0,.55f},{size,.82f},enamel);
        g.box({-.72f,0,1.66f},{.12f,2.78f,1.40f},frameMetal);
        for (float side:{-1.f,1.f})
            g.box({.06f,side*1.32f,1.66f},{1.44f,.14f,1.40f},enamel);
    }
    g.box({0,0,2.42f},{1.74f,3,.12f},frameMetal);
    const bool market=lot.zone==Zone::Lantern;
    if (!detail) {
        // Posts at the corners and a rail around the waist. Behind, the staff's door, a poster in its case and a downpipe.
        for (float x:{-.745f,.745f}) for (float y:{-1.355f,1.355f}) g.box({x,y,x<0 ? 1.25f : .55f},{.09f,.09f,x<0 ? 2.22f : .82f},frameMetal);
        Geo back=g.local({-.78f,0,0},Pi);
        facePanel(back,{.004f,0,1.66f},2.62f,1.36f,enamel);
        back.box({.010f,0,.97f},{.030f,2.62f,.05f},frameMetal);
        hatch(back,{0,.64f,1.12f},{.82f,1.88f},enamel,-1);
        slots(back,{.03f,.64f,.34f},.48f,4);
        back.box({.07f,.64f,2.22f},{.14f,.40f,.06f},frameMetal);
        facePanel(back,{.142f,.64f,2.22f},.34f,.030f,light);
        back.box({.028f,-.60f,1.50f},{.056f,.90f,1.24f},brushed);
        facePanel(back,{.058f,-.60f,1.50f},.82f,1.16f,{0xe9dcc0,.7f});
        facePanel(back,{.060f,-.60f,1.62f},.74f,.62f,{market ? 0xc8452eu : 0x1f5f78u,.7f});
        facePanel(back,{.062f,-.60f,1.44f},.74f,.10f,{0xe7a83c,.7f});
        back.text({.062f,-.60f,1.16f},{0,-1,0},Up,market ? "NIGHT MARKET" : "OPEN LATE",.095f,{0x1d2a31,.7f});
        back.tube({.035f,-1.24f,.16f},{.035f,-1.24f,2.36f},.034f,brushed,6,false);
        for (float side:{-1.f,1.f}) {
            Geo end=g.local({0,side*1.39f,0},side*Pi*.5f);
            end.box({.010f,0,.97f},{.030f,1.44f,.05f},frameMetal);
            if (side<0) hatch(end,{0,-.22f,.54f},{.62f,.60f},enamel,1); // Gas and water.
            else {
                end.box({.022f,0,1.37f},{.044f,.86f,.68f},brushed);
                facePanel(end,{.046f,0,1.37f},.80f,.62f,recess);
                end.text({.049f,0,1.60f},{0,-1,0},Up,"TODAY",.10f,stone);
                for (int i=0;i<4;++i) facePanel(end,{.049f,.04f*float(i%2),1.48f-.095f*float(i)},.52f-.09f*float(i%3),.026f,stone);
            }
        }
        // Its cooler and its flue on the roof.
        g.box({-.34f,.66f,2.67f},{.66f,.70f,.36f},brushed);
        g.tube({-.34f,.66f,2.85f},{-.34f,.66f,2.875f},.24f,recess,10);
        slots(back,{-.109f,-.66f,2.56f},.56f,4);
        g.tube({-.38f,-.82f,2.46f},{-.38f,-.82f,2.96f},.065f,brushed,8,false);
        g.cone({-.38f,-.82f,2.99f},{-.38f,-.82f,3.07f},.12f,.015f,frameMetal,8);
    }
    if (theatre) return boxOffice(g,light,rng.index(2)!=0,detail);
    g.box({.74f,0,2.67f},{.07f,1.96f,.38f},enamel); // A name on the roof.
    if (!detail) for (float s:{-1.f,1.f}) {
        Geo sign=g.local({.74f,0,0},s>0 ? 0 : Pi);
        sign.text({.040f,0,2.67f},{0,-1,0},Up,market ? "NOODLES" : "COFFEE",.25f,light);
    }
    facePanel(g,{.80f,0,2.33f},2.50f,.06f,light);

    // The striped pelmet stays visible from below, even in the middle LOD.
    const int panels=market ? 9 : 5;
    const float pitch=2.92f/panels;
    for (int i=0;i<panels;++i) {
        const float a=-1.46f+pitch*i,b=a+pitch;
        const Mat cloth=i%2 ? Mat{0xffe3b2,.84f} : Mat{enamel.color,.78f};
        if (!detail)
            g.quad({.87f,a,2.46f},{1.58f,a,2.30f},{1.58f,b,2.30f},{.87f,b,2.46f},cloth);
        facePanel(g,{1.58f,(a+b)*.5f,2.22f},pitch,.16f,cloth);
    }
    if (detail) {
        g.quad({.87f,-1.46f,2.46f},{1.58f,-1.46f,2.30f},{1.58f,1.46f,2.30f},{.87f,1.46f,2.46f},enamel);
        return;
    }
    g.quad({.87f,1.46f,2.45f},{1.58f,1.46f,2.29f},{1.58f,-1.46f,2.29f},{.87f,-1.46f,2.45f},stone);
    g.quad({.79f,-1.25f,2.30f},{.67f,-1.25f,2.30f},{.67f,1.25f,2.30f},{.79f,1.25f,2.30f},light);
    constexpr Mat tidePaint{0x386989,.42f,.16f};
    if (market) facePanel(g.local({},Pi),{.786f,0,1.84f},2.78f,.12f,tidePaint);
    for (float side:{-1.f,1.f}) {
        g.tube({.74f,side*1.32f,2.04f},{1.56f,side*1.32f,2.29f},.022f,brushed,4,false);
        Geo end=g.local({0,side*1.39f,0},side*Pi*.5f);
        for (int i=-1;i<=1;++i)
            facePanel(end,{.006f,.28f*side,2.06f+.08f*i},.55f,.036f,recess);
        if (market) {
            // Continue Lantern's 2068 waterline. Both service sockets sit above it.
            facePanel(end,{.006f,0,1.84f},1.56f,.12f,tidePaint);
            facePanel(g,{.786f,1.32f*side,1.84f},.14f,.12f,tidePaint);
            end.box({.036f,-.45f*side,2.09f},{.072f,.32f,.21f},brushed);
            for (float offset:{-.074f,.074f})
                facePanel(end,{.077f,-.45f*side+offset,2.09f},.097f,.098f,recess);
        }
    }
    // The inland spurs between Wick Street and Ropewalk still take fresh catch.
    const V2 p=lot.base.xy();
    if (market && p.x>-1960 && p.x<-1420 && p.y>300 && p.y<760) return fishTrays(g,enamel,rng);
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

void courtGeometry(Tile& out,const City& city,const Lot& lot,int detail) {
    if (lot.beneath || std::min(lot.size.x,lot.size.y)>=PlaceSize) return placeGeometry(out,city,lot,detail);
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
    const V2 opposite{rng.range(-.72f,1.70f),-side*rng.range(3.12f,4.39f)};
    Geo other=anchor(opposite,side*Pi*.5f);
    const bool flowers=(market || lab || lot.zone==Zone::Crown) && rng.index(3)==0;
    const Rng stock{rng.next()};
    // Keep the everyday counters, laundry and trees beyond these short runs.
    // Bourse to Sterling, Switchyard to Platform
    // and the two arms of the walk between Tideway and Orbital Road.
    const V2 p=lot.base.xy();
    const bool theatre=lot.zone==Zone::Crown && !planted && !lockers &&
                       p.x>-1930 && p.x<-1150 && p.y>-700 && p.y<-180;
    const bool exhibition=lot.zone==Zone::Northline && lockers && p.x<1380;
    const bool pool=lab && planted &&
                    ((std::abs(p.y+660)<20 && p.x<1600) || (std::abs(p.x-900)<20 && p.y>-800 && p.y<-240));
    if (pool) tidePool(main,city,timber,light,stock,detail);
    else if (planted) garden(main,city,timber,light,stock,flowers,inward,detail);
    else if (lockers) parcels(main,city,enamel,light,stock,lot.zone==Zone::Northline,exhibition,detail);
    else counter(main,city,lot,theatre ? lacquer(0x811932) : enamel,light,stock,theatre,detail);
    const bool bench=planted || theatre || exhibition || rng.index(2);
    if (theatre) theatreSeats(other,city,{0x9e1938,.78f,0,.18f},light,stock,detail);
    else if (bench) seat(other,city,timber,light,detail);
    else shrubBed(other,city,enamel,rng,flowers,lot.zone==Zone::Kiln,detail);

    if (out.mesh.fixturesOnly() || detail>=2) return;
    // A single field runs from the street around both aprons. Keep the
    // cross path clear and carry the contrasting paving into the middle LOD.
    const RGB paving=lab ? 0x98acad : market ? 0xbb9780 : freight ? 0x918d81 : quay ? 0xa7a7a0 : 0xb9b09f;
    const V2 pad=lot.size-V2{.04f,.04f};
    const Mat apron{mixColor(paving,paint,.30f),.68f,0,0,Surface::Concrete};
    constexpr Mat basalt{0x48545a,.47f,0,0,Surface::Concrete};
    groundPatch(court,city,{},pad,{paving,.62f,0,0,Surface::Concrete});
    for (float edge:{-1.f,1.f}) {
        groundPatch(court,city,{0,edge*3.66f},{5.6f,3.32f},apron,2,.009f);
        if (!detail) {
            groundPatch(court,city,{0,edge*1.94f},{5.60f,.12f},basalt,2,.010f);
            groundPatch(court,city,{0,edge*2.05f},{5.60f,.08f},stone,2,.012f);
            for (float x:{-2.85f,2.85f})
                groundPatch(court,city,{x,edge*3.60f},{.10f,3.44f},basalt,2,.010f);
        }
    }
    if (!detail) {
        for (int i=-2;i<=2;++i)
            groundPatch(court,city,{i*1.4f,0},{.025f,3.76f},basalt,2,.010f);
        if (!planted) {
            // Keep the recessed doorstep under the canopy dry in rain.
            Mat landing=basalt;
            landing.shelter=220;
            const float start=lockers ? .44f : .78f;
            groundPatch(main,city,{(start+1.5f)*.5f,0},{1.5f-start,2.50f},landing,2,.012f);
        }
    }

    // A flush rain garden catches runoff behind the waiting area. Fit its
    // inner edge to the actual bench or tub and root each clump at grade.
    const float inner=std::abs(opposite.y)+(bench ? .41f : .58f);
    const float depth=std::min(1.12f,5.26f-inner);
    const float y=-side*(inner+depth*.5f);
    groundPatch(court,city,{0,y},{5.46f,depth},detail ? basalt : soil,2,.012f);
    const int clumps=detail ? 2 : 5;
    const float span=5.35f/clumps;
    for (int i=0;i<clumps;++i) {
        Geo plant=anchor({(i+.5f)*span-2.675f,y},0);
        Rng low{mixBits(unsigned(i)*31u+unsigned(flowers)+1u)};
        for (int k=0;k<(detail ? 1 : 4);++k)
            clump(plant,{low.range(-.5f,.5f)*span,low.range(-.32f,.32f)*depth,0},low.range(.24f,.42f),
                  (i+k)%3 ? Picture::Shrub+k%2 : flowers ? Picture::Weeds : Picture::Tuft,low,detail);
    }
}

} // namespace night

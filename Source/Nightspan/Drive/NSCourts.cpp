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
    constexpr Mat bark{0x70513b,.82f};
    const RGB leaf=mixColor(0x42765e,0xb6bc73,rng.value());
    // Train the canopy along the depth of the court even where the seat
    // faces the walk. Long arms shade the landing without narrowing the path.
    const V3 along=inward ? V3{0,1,0} : V3{1,0,0};
    const V3 across=cross(Up,along);
    if (detail>=2) {
        g.cone({0,0,-.02f},top,.12f,.04f,bark,3,false);
        g.bough(top,along*1.75f,across*.16f+Up*.64f,flowers ? 2 : 0,0xe6f3dd);
        g.bough(top,across*1.21f,along*.16f+Up*.64f,flowers ? 2 : 1,0xe6f3dd);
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

void parcels(Geo g,const City& city,Mat enamel,Mat light,Rng rng,bool laundry,int detail) {
    constexpr V2 size{.88f,2.68f};
    if (g.fixture(size,2.22f)) return;
    // A rising canopy drains behind the bank. Its braces land on the
    // locker stiles, keeping the approach clear for passengers with bags.
    const V3 a{.44f,-1.56f,2.34f},b{1.57f,-1.56f,2.54f},width{0,3.12f,0},down{0,0,-.12f};
    g.quad(a,b,b+width,a+width,frameMetal);
    facePanel(g,{1.57f,0,2.48f},3.12f,.12f,frameMetal);
    if (detail>=2) return shell(g,size,2.34f,enamel);
    if (detail) shell(g,size,2.22f,enamel,false);
    else {
        footing(g,city,size,.18f,frameMetal,detail);
        g.box({-.004f,0,1.20f},{.872f,2.68f,2.04f},frameMetal);
    }
    // The upturned lip carries the existing strip light.
    g.box({-.045f,0,2.28f},{.97f,3.12f,.12f},frameMetal);
    g.quad(a+down,a+down+width,b+down+width,b+down,frameMetal);
    g.quad(a,a+down,b+down,b,frameMetal);
    g.quad(a+width,b+width,b+width+down,a+width+down,frameMetal);
    facePanel(g,{1.575f,0,2.48f},2.92f,.057f,light);
    if (detail) {
        facePanel(g,{.446f,0,1.22f},.49f,1.94f,frameMetal);
        for (float side:{-1.f,1.f})
            facePanel(g,{.446f,side*(laundry ? .51f : .76f),1.20f},laundry ? .48f : 1.f,.06f,frameMetal);
        return;
    }
    for (float side:{-1.f,1.f}) {
        g.beam({.41f,side*1.306f,1.95f},{1.32f,side*1.306f,2.39f},.061f,.061f,brushed);
        g.box({.436f,side*1.306f,1.20f},{.032f,.068f,2.04f},enamel);
        Geo end=g.local({0,side*1.34f,0},side*Pi*.5f);
        facePanel(end,{.005f,0,1.20f},.78f,1.94f,enamel);
        for (int i=0;i<3;++i) facePanel(end,{.01f,0,1.90f+i*.065f},.48f,.032f,recess);
    }
    // Long outer doors take hanging uniforms at Northline.
    for (int col:{-2,-1,1,2}) {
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
    g.box({.423f,0,1.30f},{.102f,.47f,.86f},brushed);
    facePanel(g,{.48f,0,1.42f},.405f,.43f,glass());
    facePanel(g,{.486f,0,1.46f},.333f,.26f,lit(0x85dbd7,1.45f));
    g.box({.514f,0,1.06f},{.08f,.31f,.12f},frameMetal);
    facePanel(g,{.56f,0,1.07f},.21f,.025f,light);
}

void counter(Geo g,const City& city,Mat enamel,Mat light,Rng rng,bool market,int detail) {
    constexpr V2 size{1.56f,2.78f};
    if (g.fixture(size,2.48f)) return;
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
    const V2 opposite{rng.range(-.72f,1.70f),-side*rng.range(3.12f,4.39f)};
    Geo other=anchor(opposite,side*Pi*.5f);
    const bool flowers=(market || lab || lot.zone==Zone::Crown) && rng.index(3)==0;
    const Rng stock{rng.next()};
    if (planted) garden(main,city,timber,light,stock,flowers,inward,detail);
    else if (lockers) parcels(main,city,enamel,light,stock,lot.zone==Zone::Northline,detail);
    else counter(main,city,enamel,light,stock,market,detail);
    const bool bench=planted || rng.index(2);
    if (bench) seat(other,city,timber,light,detail);
    else shrubBed(other,city,enamel,rng,flowers,lot.zone==Zone::Kiln,detail);

    if (out.mesh.layout || detail>=2) return;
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
    const RGB foliage=lab ? 0x769b78 : freight || quay ? 0x8d9054 : 0x56805b;
    const RGB tone=mixColor(foliage,0xffffff,.72f);
    const int clumps=detail ? 2 : 5;
    const float span=5.35f/clumps;
    for (int i=0;i<clumps;++i) {
        Geo plant=anchor({(i+.5f)*span-2.675f,y},0);
        const float h=!detail && i==clumps/2 ? .31f : .43f;
        plant.bough({0,0,h},{span*(detail ? .51f : .59f),0,0},{0,depth*.32f,h},i%2,tone);
        if (!detail) {
            plant.bough({0,0,h*.88f},{0,depth*.48f,0},{span*.35f,0,h*.87f},flowers ? 2 : 1,tone);
            if (depth>.72f) plant.bough({0,0,h*.68f},{span*.52f,0,0},{0,-depth*.38f,h*.68f},0,tone);
        }
    }
}

} // namespace night

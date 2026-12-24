#include "NSMesh.h"

namespace night {
namespace {
constexpr float StopX=-4.74f;
constexpr Mat BayWhite{0xd9d9c9,.51f,0,.03f,Surface::Marking};
constexpr Mat Safety{0xe9b248,.54f,0,.03f,Surface::Marking};
constexpr Mat Charge{0x47c7b5,.46f,0,.08f,Surface::Marking};

Geo onGrade(Geo court,const City& city,V2 p,float yaw=0) {
    Geo g=court.local({p,0},yaw);
    V2 slope;
    g.frame.origin.z=city.landHeight(g.frame.origin.xy(),&slope);
    g.frame.x.z=dot(slope,g.frame.x.xy());
    g.frame.y.z=dot(slope,g.frame.y.xy());
    g.frame.z=unit(cross(g.frame.x,g.frame.y));
    return g;
}

// A soft contact patch follows the paving, including changes of slope under a car.
void contact(Geo g,const City& city,V2 half,Mat finish) {
    constexpr float steps[]{-1,-.68f,.68f,1};
    for (float x:steps) for (float y:steps) {
        Mat m=finish;
        if (std::abs(x)==1 || std::abs(y)==1) m.glow=0;
        V3 p{x*half.x,y*half.y,0};
        const V3 world=g.frame.point(p);
        p.z=(city.landHeight(world.xy())+.018f-world.z)/g.frame.z.z;
        const auto k=g.vertex(p,Up,{x*.5f+.5f,y*.5f+.5f},m);
        if (x==-1 || y==-1) continue;
        g.face(k-5,k-1,k);
        g.face(k-5,k,k-4);
    }
}

void wheelStop(Geo g,int detail,bool industrial) {
    if (g.fixture({.20f,1.86f},.11f) || detail>=2) return;
    const Mat finish=industrial ? rubber(0x282b2e) : Mat{0x989789,.68f,0,0,Surface::Concrete};
    const V3 a{.10f,.93f,0},b{.055f,.93f,.11f},c{-.055f,.93f,.11f},d{-.10f,.93f,0};
    const V3 span{0,1.86f,0};
    g.quad(b-span,a-span,a,b,finish,{.12f,1.86f});
    g.quad(c-span,b-span,b,c,finish,{.11f,1.86f});
    if (detail) return;
    g.quad(d-span,c-span,c,d,finish,{.12f,1.86f});
    g.quad(a,d,c,b,finish,{1,1});
    g.quad(a-span,b-span,c-span,d-span,finish,{1,1});
    for (float y:{-.65f,.65f}) {
        V3 edge{.095f,y-.11f,.02f},rise{-.031f,0,.076f},width{0,.22f,0};
        g.quad(edge,edge+width,edge+width+rise,edge+rise,Safety);
    }
}

void chargePoint(Geo g,const City& city,int detail) {
    if (g.fixture({.34f,.50f},1.72f) || detail>=2) return;
    g.box({0,0,.86f},{.34f,.50f,1.72f},steel(0xbac9ca,.44f));
    if (detail) return;
    g.box({0,0,.09f},{.36f,.52f,.18f},rubber(0x262b33));
    g.box({.176f,0,1.22f},{.024f,.41f,.77f},glass(0x122733));
    g.box({.19f,0,1.48f},{.008f,.31f,.049f},lit(0x71f9df,3.6f));
    g.box({.19f,0,1.25f},{.01f,.19f,.125f},lit(0x508aa1,.95f));
    g.box({.21f,.142f,.94f},{.075f,.064f,.16f},rubber());
    constexpr V3 cable[]{{.12f,.23f,1.37f},{.14f,.37f,1.25f},{.17f,.41f,.48f},
                          {.18f,.36f,.36f},{.21f,.24f,.37f},{.22f,.14f,.87f}};
    for (std::size_t i=1;i<std::size(cable);++i)
        g.tube(cable[i-1],cable[i],.019f,rubber(),5,false);
    contact(g.local({.60f,0,0}),city,{.82f,.66f},{0x278676,.5f,0,.38f,Surface::Spill});
}

void parkedCar(Geo g,const City& city,const TrafficCar& car,int detail) {
    const V2 half{car.halfLength(),car.halfWidth()};
    if (g.fixture(half*2,car.height())) return;
    g.frame.origin.z+=.006f;
    if (detail>=2) {
        // Beyond 384 m retain the painted roof and tapered silhouette.
        const V3 roof{half.x*.65f,half.y*.8f,car.height()};
        const Mat paint=lacquer(car.color);
        for (float side:{-1.f,1.f}) {
            Geo end=g.local(V3{},side>0 ? 0 : Pi);
            end.quad({half.x,-half.y,0},{half,0},roof,{roof.x,-roof.y,roof.z},paint);
            end.quad({half,0},{-half.x,half.y,0},{-roof.x,roof.y,roof.z},roof,paint);
        }
        g.quad({-roof.xy(),roof.z},{roof.x,-roof.y,roof.z},roof,{-roof.x,roof.y,roof.z},paint);
        return;
    }
    const auto start=g.mesh.vertices.size();
    trafficShell(g,car.style,car.color,detail+1);
    const auto lenses=g.mesh.vertices.size();
    if (!detail) trafficOptics(g,car,0);
    // Keep the same lens shapes as moving traffic, with passive reflectors only.
    for (auto& v:std::span(g.mesh.vertices).subspan(lenses))
        v.mat=steel(dot(v.p-g.frame.origin,g.frame.x)>0 ? 0xacbec5 : 0xaa1920,.24f);
    for (auto& v:std::span(g.mesh.vertices).subspan(start)) {
        // Unlit side markers and taxi signs. Seat each tire on the actual terrain face.
        if (v.mat.surface==Surface::Plain) v.mat.glow=0;
        if (std::abs(dot(v.p-g.frame.origin,g.frame.z))<.001f)
            v.p.z=city.landHeight(v.p.xy())+.006f;
    }
    if (!detail) contact(g,city,half+V2{.28f,.24f},{0x05040c,1,0,.88f,Surface::Shade});
}

} // namespace

void parkingGeometry(Tile& out,const City& city,const Lot& lot,int detail) {
    Geo court{out.mesh,pose(lot.base,lot.yaw)};
    const auto key=[](float m) {return std::uint32_t(std::lround(m*4));};
    Rng rng{mixBits(lot.seed^key(lot.base.x)*73856093u^key(lot.base.y)*19349663u)};
    const bool industrial=lot.zone==Zone::Kiln || lot.zone==Zone::WestQuay || lot.zone==Zone::Breakwater;
    const bool helix=lot.zone==Zone::Helix;
    const bool wide=rng.index(100)<(industrial ? 76 : 38);
    const int bays=wide ? 4 : 5;
    const float pitch=wide ? 3.05f : 2.8f;
    const float side=rng.index(2) ? 1.f : -1.f;
    const int ev=rng.index(100)<(helix ? 68 : industrial ? 12 : 38) ? rng.index(bays) : -1;
    const int busy=rng.index(100);
    int remaining=busy<8 ? 0 : busy<55 ? 1 : busy<90 ? 2 : 3;
    const bool render=!out.mesh.layout;
    const Mat stripe=industrial ? Safety : BayWhite;
    auto mark=[&](V2 p,V2 size,Mat m) {groundPatch(court,city,p,size,m,2,.012f);};
    if (render && detail<2) {
        const bool concrete=wide && (industrial || (lot.seed&1));
        const Mat paving=concrete ? Mat{0x70767a,.61f,0,0,Surface::Concrete}
                                  : Mat{helix ? 0x8997a4u : 0x989690u,.43f,0,0,Surface::Asphalt};
        groundPatch(court,city,{},lot.size,paving,concrete ? 3.f : 4.f);
    }
    if (render && !detail) {
        if (wide) {
            mark({-2.65f,side*7.f},{5.3f,.10f},stripe);
            for (int i=0;i<5;++i)
                groundPatch(court.local({-4.6f+i,side*6.08f,0},side*-.53f),city,{},
                            {.105f,1.79f},stripe,2,.012f);
        }
        // Interrupted edge lines frame the clear 5.3 m driveway.
        for (float s:{-1.f,1.f}) mark({5.65f,s*4.8f},{.12f,4.3f},stripe);
        const V2 drain{3.85f,side*5.85f};
        groundPatch(court,city,drain,{1.15f,2.1f},{0x575d61,.65f,0,0,Surface::Concrete},3,.009f);
        groundPatch(court,city,drain,{.5f,1.4f},steel(0x24282a),1,.011f);
        for (int i=-5;i<=5;++i)
            groundPatch(court,city,drain+V2{0,i*.115f},{.42f,.042f},steel(0x626970),1,.014f);
    }

    // Fill without replacement. Keep random draws independent of rendering and distance.
    int styles[]{industrial ? 1 : 0,3,industrial ? 0 : 1,2};
    constexpr RGB paint[]{0xede7dc,0x344456,0xbbc6ce,0x983b35,0x38695f,0xb9a991,0x376291,0x565257};
    const int first=rng.index(std::size(paint));
    int used=0;
    for (int i=0;i<=bays;++i) {
        const float edge=side*(-7+i*pitch);
        if (render && !detail) mark({-2.65f,edge},{5.3f,.10f},stripe);
        if (i==bays) break;
        const float y=edge+side*pitch*.5f;
        wheelStop(onGrade(court,city,{StopX,y}),detail,industrial);
        if (i==ev) {
            chargePoint(onGrade(court,city,{-5.68f,y}),city,detail);
            if (render && !detail) {
                mark({-.25f,y},{.28f,pitch-.12f},Charge);
                for (float s:{-1.f,1.f}) mark({-2.83f,y+s*(pitch*.5f-.14f)},{4.86f,.12f},Charge);
            }
        }
        if (rng.index(bays-i)>=remaining) continue;
        --remaining;
        const int pool=rng.index(5) ? 3 : 4;
        const int pick=!used && rng.index(2) ? 0 : used+rng.index(pool-used);
        std::swap(styles[used],styles[pick]);
        TrafficCar car;
        car.style=styles[used];
        car.color=car.style==2 ? 0xf5b32e : tint(paint[(first+3*used)%std::size(paint)],rng.range(.87f,1.05f));
        ++used;
        const V3 wheelCenter=trafficWheelFrames(car,{})[0].origin;
        const float x=StopX+.10f-wheelCenter.x+wheelCenter.z+rng.range(.06f,.20f);
        const float facing=rng.index(2) ? Pi : 0;
        const float yaw=facing+rng.range(-.053f,.053f);
        parkedCar(onGrade(court,city,{x,y+rng.range(-.14f,.14f)},yaw),city,car,detail);
    }
}
} // namespace night

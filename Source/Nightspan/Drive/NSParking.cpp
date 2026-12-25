#include "NSMesh.h"

namespace night {
namespace {
constexpr float StopX=-4.74f;
constexpr Mat BayWhite{0xd9d9c9,.51f,0,.03f,Surface::Marking};
constexpr Mat Safety{0xe9b248,.54f,0,.03f,Surface::Marking};
constexpr Mat Charge{0x47c7b5,.46f,0,.08f,Surface::Marking};

} // namespace

Geo onGrade(Geo court,const City& city,V2 p,float yaw) {
    Geo g=court.local({p,0},yaw);
    V2 slope;
    g.frame.origin.z=city.landHeight(g.frame.origin.xy(),&slope);
    g.frame.x.z=dot(slope,g.frame.x.xy());
    g.frame.y.z=dot(slope,g.frame.y.xy());
    g.frame.z=unit(cross(g.frame.x,g.frame.y));
    return g;
}

namespace {

// A soft contact patch follows the paving, including changes of slope under a car.
void contact(Geo g,const City& city,V2 half,Mat finish) {
    constexpr float steps[]{-1,-.68f,.68f,1};
    for (float x:steps) for (float y:steps) {
        Mat m=finish;
        if (std::abs(x)==1 || std::abs(y)==1) m.glow=0;
        V3 p{x*half.x,y*half.y,0};
        const V3 world=g.frame.point(p);
        p.z=(city.tireHeight(world,{},0)+.018f-world.z)/g.frame.z.z;
        const auto k=g.vertex(p,Up,{x*.5f+.5f,y*.5f+.5f},m);
        if (x==-1 || y==-1) continue;
        g.face(k-5,k-1,k);
        g.face(k-5,k,k-4);
    }
}

} // namespace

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

namespace {

// A single folded roof drains back to the charger mast. The cantilever
// leaves both door swings and the full transfer strip beside a wide bay free.
void chargeRoof(Geo g,float pitch,bool crown,int detail) {
    const Mat web=steel(0x324350,.52f);
    const Mat rim=crown ? steel(0xb99062,.42f) : Mat{0xbed1d3,.39f,.29f};
    const float half=pitch*.5f-.12f;
    g.box({-.048f,0,2.21f},{.21f,.37f,1.02f},web);
    Geo roof=g.local({0,0,2.76f},0,.065f);
    roof.box({1.89f,0,0},{4.22f,2*half,.14f},rim);
    if (detail) return;
    // Taper the structural spine toward the free end.
    const V3 a{0,.114f,-.47f},b{3.79f,.114f,-.12f};
    const V3 span{0,2*a.y,0};
    const V3 c{b.x,b.y,-.07f},d{a.x,a.y,-.07f};
    roof.quad(a,d,c,b,web);
    roof.quad(b-span,c-span,d-span,a-span,web);
    roof.quad(a,b,b-span,a-span,web);
    roof.quad(b,c,c-span,b-span,web);
    for (float side:{-1.f,1.f}) {
        Geo face=roof.local({1.89f,0,0},side>0 ? 0 : Pi);
        // Recessed dark soffit panels and standing seams over the drain.
        face.quad({-2.f,.14f,-.074f},{-2.f,half-.09f,-.074f},
                  {2.f,half-.09f,-.074f},{2.f,.14f,-.074f},web);
        for (float y:{.32f,.96f})
            face.quad({-2.08f,y,.074f},{2.08f,y,.074f},
                      {2.08f,y+.027f,.074f},{-2.08f,y+.027f,.074f},web);
    }
    roof.box({-.17f,0,.096f},{.095f,2*half,.052f},web);
    roof.quad({4.005f,-half+.1f,-.028f},{4.005f,half-.1f,-.028f},
              {4.005f,half-.1f,.028f},{4.005f,-half+.1f,.028f},crown ? web : Charge);
}

} // namespace

void chargePoint(Geo g,const City& city,int detail,float shelteredWidth,bool crown) {
    if (g.fixture({.34f,.50f},shelteredWidth>0 ? 2.76f : 1.72f,{},shelteredWidth>0 ? Fixture::Solid : Fixture::Charger) || detail>=2) return;
    if (shelteredWidth>0) chargeRoof(g,shelteredWidth,crown,detail);
    g.box({0,0,.86f},{.34f,.50f,1.72f},steel(0xbac9ca,.44f));
    if (detail) return;
    g.box({0,0,.09f},{.36f,.52f,.18f},rubber(0x262b33));
    g.box({.176f,0,1.22f},{.024f,.41f,.77f},glass(0x122733));
    auto inlay=[&](float y,float z,float width,float height,Mat finish) {
        const V3 p{.193f,y,z},across{0,width*.5f,0},rise{0,0,height*.5f};
        g.quad(p-across-rise,p+across-rise,p+across+rise,p-across+rise,finish);
    };
    inlay(0,1.48f,.31f,.049f,lit(0x71f9df,3.6f));
    inlay(0,1.25f,.19f,.125f,lit(0x508aa1,.95f));
    for (int i=0;i<4;++i) inlay(-.103f+i*.034f,1.11f,.022f,.031f,Charge);
    for (float side:{-1.f,1.f}) {
        Geo flank=g.local({0,side*.254f,0},side*Pi*.5f);
        flank.quad({0,-.17f,1.455f},{0,.17f,1.455f},{0,.17f,1.505f},{0,-.17f,1.505f},Charge);
        for (int i=0;i<4;++i) {
            const float z=.29f+i*.042f;
            flank.quad({0,-.106f,z},{0,.106f,z},{0,.106f,z+.019f},{0,-.106f,z+.019f},rubber());
        }
    }
    g.box({.21f,.142f,.94f},{.075f,.064f,.16f},rubber());
    constexpr V3 cable[]{{.12f,.23f,1.37f},{.14f,.37f,1.25f},{.17f,.41f,.48f},
                          {.18f,.36f,.36f},{.21f,.24f,.37f},{.22f,.14f,.87f}};
    for (std::size_t i=1;i<std::size(cable);++i)
        g.tube(cable[i-1],cable[i],.019f,rubber(),5,false);
    if (!g.mesh.loose) contact(g.local({.60f,0,0}),city,{.82f,.66f},{0x278676,.5f,0,.38f,Surface::Spill});
}

namespace {

// The same chipped white corner as the free-seat sign on Port Road.
void workDoors(Geo g,const TrafficCar& car,bool coOp) {
    const Mat seal=rubber(0x202a32);
    const Mat handle=steel(0x9fa9ae,.4f);
    auto seatMark=[](Geo door,V3 p,V3 r,V3 u) {
        door.quad(p-r-u,p+r-u,p+r+u,p-r*.43f+u,BayWhite);
        door.tri(p-r-u,p-r*.43f+u,p-r+u*.39f,BayWhite);
    };
    const float y=car.halfWidth()-.017f;
    for (float side:{-1.f,1.f}) {
        Geo panel=g.local({0,side*y,0},side*Pi*.5f);
        const float split=side*(car.style==1 ? -.335f : .135f);
        panel.quad({0,split,.2f},{0,split+.014f,.2f},{0,split+.014f,.78f},{0,split,.78f},seal);
        const float x=split-side*.15f;
        panel.quad({0,x-.08f,.745f},{0,x+.08f,.745f},{0,x+.08f,.777f},{0,x-.08f,.777f},handle);
        if (coOp) seatMark(panel,{0,split-side*.315f,.54f},{0,.15f,0},Up*.15f);
    }
    if (car.style!=1) return;
    // Follow the van's inclined back doors without covering the bumper lamps.
    auto rear=[](float yPos,float t) {return V3{-2.217f+.07f*t,yPos,1.02f+.99f*t};};
    if (coOp) seatMark(g,rear(.39f,.55f),{0,-.19f,0},rear(0,.19f)-rear(0,0));
    g.quad(rear(-.012f,0),rear(-.012f,1),rear(.012f,1),rear(.012f,0),seal);
    for (float side:{-1.f,1.f}) {
        const float mount=side*.66f;
        for (float z:{.15f,.81f})
            g.quad(rear(mount-.07f,z),rear(mount-.07f,z+.055f),
                   rear(mount+.07f,z+.055f),rear(mount+.07f,z),handle);
    }
}

} // namespace

void parkedCar(Geo g,const City& city,const TrafficCar& car,int detail,bool coOp) {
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
            v.p.z=city.tireHeight(v.p,{},0)+.006f;
    }
    if (!detail && (car.style==1 || car.style==2)) workDoors(g,car,coOp);
    if (!detail) contact(g,city,half+V2{.28f,.24f},{0x05040c,1,0,.88f,Surface::Shade});
}

void parkingGeometry(Tile& out,const City& city,const Lot& lot,int detail) {
    if (std::min(lot.size.x,lot.size.y)>=PlaceSize) return placeGeometry(out,city,lot,detail);
    Geo court{out.mesh,pose(lot.base,lot.yaw)};
    const auto key=[](float m) {return std::uint32_t(std::lround(m*4));};
    Rng rng{mixBits(lot.seed^key(lot.base.x)*73856093u^key(lot.base.y)*19349663u)};
    const bool industrial=lot.zone==Zone::Kiln || lot.zone==Zone::WestQuay || lot.zone==Zone::Breakwater;
    const bool helix=lot.zone==Zone::Helix;
    const bool crown=lot.zone==Zone::Crown;
    const bool wide=rng.index(100)<(industrial ? 76 : 38);
    const int bays=wide ? 4 : 5;
    const float pitch=wide ? 3.05f : 2.8f;
    const float side=rng.index(2) ? 1.f : -1.f;
    const int ev=rng.index(100)<(helix ? 68 : industrial ? 12 : 38) ? rng.index(bays) : -1;
    const int busy=rng.index(100);
    int remaining=busy<8 ? 0 : busy<55 ? 1 : busy<90 ? 2 : 3;
    const bool render=!out.mesh.fixturesOnly();
    const Mat stripe=industrial ? Safety : BayWhite;
    auto mark=[&](V2 p,V2 size,Mat m) {groundPatch(court,city,p,size,m,2,.012f);};
    if (render && detail<2) {
        const bool concrete=wide && (industrial || (lot.seed&1));
        const Mat paving=concrete ? Mat{0x70767a,.61f,0,0,Surface::Concrete}
                                  : Mat{helix ? 0x8997a4u : 0x989690u,.43f,0,0,Surface::Asphalt};
        groundPatch(court,city,{},lot.size,paving,concrete ? 3.f : 4.f);
    }
    if (render && !detail) {
        // Flush precast service strip behind the stops, with a continuous
        // slot drain on the tire side. Keep both clear of the painted lines.
        groundPatch(court,city,{-5.68f,0},{.62f,14.4f},{0x747b7e,.68f,0,0,Surface::Concrete},2,.010f);
        groundPatch(court,city,{-5.42f,0},{.062f,14.4f},steel(0x232c30,.59f),1,.014f);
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
    int openBay=-1;
    auto park=[&](const TrafficCar& car,float y) {
        const V3 wheelCenter=trafficWheelFrames(car,{})[0].origin;
        const float x=StopX+.10f-wheelCenter.x+wheelCenter.z+rng.range(.06f,.20f);
        const float facing=rng.index(2) ? Pi : 0;
        const float yaw=facing+rng.range(-.053f,.053f);
        const bool coOp=industrial || lot.zone==Zone::Northline;
        parkedCar(onGrade(court,city,{x,y+rng.range(-.14f,.14f)},yaw),city,car,detail,coOp);
    };
    for (int i=0;i<=bays;++i) {
        const float edge=side*(-7+i*pitch);
        if (render && !detail) mark({-2.65f,edge},{5.3f,.10f},stripe);
        if (i==bays) break;
        const float y=edge+side*pitch*.5f;
        wheelStop(onGrade(court,city,{StopX,y}),detail,industrial);
        if (i==ev) {
            const bool covered=crown || (helix && wide);
            chargePoint(onGrade(court,city,{-5.68f,y}),city,detail,covered ? pitch : 0,crown);
            if (covered && render && detail<2) {
                Mat pad{0x57676b,.63f,0,0,Surface::Concrete};
                pad.shelter=200;
                groundPatch(court,city,{-3.60f,y},{3.54f,pitch-.33f},pad,3,.009f);
            }
            if (render && !detail) {
                mark({-.25f,y},{.28f,pitch-.12f},Charge);
                for (float s:{-1.f,1.f}) mark({-2.83f,y+s*(pitch*.5f-.14f)},{4.86f,.12f},Charge);
            }
        }
        if (rng.index(bays-i)>=remaining) {
            if (i!=ev) openBay=i;
            continue;
        }
        --remaining;
        const int pool=rng.index(5) ? 3 : 4;
        const int pick=!used && rng.index(2) ? 0 : used+rng.index(pool-used);
        std::swap(styles[used],styles[pick]);
        TrafficCar car;
        car.style=styles[used];
        car.color=car.style==2 ? 0xf5b32e : tint(paint[(first+3*used)%std::size(paint)],rng.range(.87f,1.05f));
        ++used;
        park(car,y);
    }
    // Late trains and hotel pickups. Keep the charger available and use the
    // last free bay, beside the transfer strip when one is present.
    if ((lot.zone==Zone::Northline || (crown && (wide || !used))) &&
        openBay>=0 && used<2 && (!used || styles[0]!=2)) {
        TrafficCar taxi;
        taxi.style=2;
        taxi.color=tint(0xf5b32e,rng.range(.87f,1.03f));
        park(taxi,side*(-7+(openBay+.5f)*pitch));
    }
}
} // namespace night

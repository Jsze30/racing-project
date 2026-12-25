#include "NSGame.h"

namespace night {
namespace {

// +X follows adjacent traffic. A passenger looking out from the road reads toward -X.
constexpr V3 across{-1,0,0}, approaching{0,1,0};
constexpr Mat iron{0x25343d,.37f,.48f,0,Surface::Metal};
constexpr Mat alloy{0x9aa8a8,.35f,.62f,0,Surface::Metal};
constexpr Mat inset{0x101a22,.53f};
constexpr Mat stone{0x939188,.64f,0,0,Surface::Concrete};
constexpr Mat porcelain=lit(0xffedd2,2.8f);
constexpr Mat amber=lit(0xffb447,3.7f);
constexpr Mat floodMark=lit(0x386989,.38f);

void plate(Geo g,V3 center,float width,float height,Mat m,V3 read=across) {
    V3 w=read*(width*.5f),h=Up*(height*.5f);
    g.quad(center-w+h,center+w+h,center+w-h,center-w-h,m);
}

void paving(Geo g,V3 p,float length,float depth,Mat m) {
    V3 x{length*.5f,0,0},y{0,depth*.5f,0};
    g.quad(p-x-y,p+x-y,p+x+y,p-x+y,m,{length*.5f,depth*.5f});
}

void boardingStrip(Geo g) {
    constexpr Mat ochre{0xe4ae52,.53f,.04f};
    for (int i=0;i<8;++i) {
        float x=-1.69f+i*.56f;
        paving(g,{x,.77f,.008f},.55f,.34f,ochre);
        for (float y:{.67f,.77f,.87f})
            paving(g,{x,y,.015f},.47f,.037f,{0xffdb86,.48f});
    }
    // Slot channel under the downpipe, separate from the street's storm grates.
    paving(g,{-2.09f,1.33f,.007f},.17f,1.31f,iron);
    for (int i=0;i<10;++i)
        paving(g,{-2.09f,.77f+i*.116f,.012f},.13f,.055f,inset);
}

RGB transitColor(Zone zone) {
    switch (zone) {
        case Zone::Crown: case Zone::Northline: return 0xa78aff;
        case Zone::Lantern: return 0xff427e;
        case Zone::Kiln: case Zone::Breakwater: return 0xffa640;
        default: return 0x43e7ff;
    }
}

void timetable(Geo g) {
    plate(g,{-.111f,0,1.39f},.63f,1.59f,lit(0xf8f0dc,1.6f),approaching);
    g.text({-.12f,0,2.03f},approaching,Up,"NIGHT",.16f,iron);
    plate(g,{-.121f,-.21f,1.39f},.027f,1.05f,{0x973b38},approaching);
    constexpr std::string_view times[]{"00:15","00:35","00:55","01:15","01:35","01:55"};
    for (int i=0;i<6;++i) {
        float z=1.86f-i*.19f;
        plate(g,{-.128f,-.21f,z},.075f,.075f,inset,approaching);
        g.text({-.121f,.072f,z},approaching,Up,times[i],.128f,iron);
    }
}

// The ferry company kept the mechanical indicator on the back of the bus flag.
// Only the foot crossing has a live lens. The lower socket is blanked off.
void footFerry(Geo board) {
    constexpr Mat brass=steel(0xbd894f,.39f);
    constexpr Mat enamel{0x1c3038,.32f,.24f};
    constexpr Mat milk=lit(0xffe7b9,1.65f);
    board.box({.122f,0,1.44f},{.05f,.71f,1.89f},enamel);
    board.box({.168f,0,2.39f},{.158f,.75f,.048f},brass);
    board.text({.153f,0,2.17f},-approaching,Up,"SLIP 1",.174f,milk);
    board.text({.153f,0,.72f},-approaching,Up,"FOOT ONLY",.118f,milk);
    board.box({.167f,.17f,1.45f},{.044f,.071f,1.08f},brass);
    for (float z:{1.1f,1.6f}) {
        board.tube({.18f,.17f,z},{.224f,.17f,z},.124f,brass,10);
        board.tube({.224f,.17f,z},{.243f,.17f,z},.089f,z>1.4f ? milk : inset,10);
    }
    board.beam({.193f,.17f,1.6f},{.193f,-.26f,1.92f},.043f,.093f,milk);
    board.beam({.193f,.17f,1.1f},{.193f,-.26f,1.1f},.043f,.093f,brass);
    // Old queue marks lead up to the reader, clear of the tactile strip.
    for (int i=0;i<4;++i)
        paving(board,{.48f+.67f*i,.12f,.009f},.076f,.61f,{0xd6ba80,.71f,0,0,Surface::Marking});
}

// The schedule shares the shelter footprint, keeping parking approaches clear.
void busFlag(Geo g,Zone zone,bool ferry,int detail) {
    const Mat ink=lit(transitColor(zone),4.5f);
    g.box({0,0,1.59f},{.21f,.77f,3.22f},iron);
    for (float side:{-1.f,1.f}) {
        plate(g,{side*.111f,0,2.95f},.71f,.42f,ink,-side*approaching);
        if (!detail) g.text({side*.12f,0,2.95f},-side*approaching,Up,"BUS",.34f,inset);
    }
    if (detail) return;
    plate(g,{0,-.392f,1.5f},.125f,1.78f,ink);
    g.box({0,0,.105f},{.28f,.84f,.22f},alloy);
    if (ferry) {
        timetable(g);
        footFerry(g);
    } else timetable(g.local({},Pi));
}

// Market power was moved above the flood stripe. The left socket is in use,
// with the supply loop clipped up under the eaves and the spare cover shut.
void marketPower(Geo g,float run) {
    constexpr Mat ceramic{0xe7d4ac,.25f};
    g.box({0,0,2.2f},{.56f,.148f,.33f},iron);
    g.box({0,-.072f,2.378f},{.62f,.29f,.046f},alloy);
    for (float x:{-.128f,.128f})
        g.tube({x,-.064f,2.19f},{x,-.135f,2.19f},.096f,ceramic,8);
    g.box({-.128f,-.15f,2.19f},{.164f,.033f,.18f},iron);
    g.tube({.128f,-.132f,2.19f},{.128f,-.216f,2.19f},.076f,iron,7);
    g.box({run,0,2.29f},{.17f,.165f,.18f},alloy);
    const V3 cable[]={{.128f,-.19f,2.19f},{.23f,-.205f,2.133f},
                      {run*.56f,-.156f,2.12f},{run,-.06f,2.29f}};
    for (int i=1;i<4;++i) {
        V3 overlap=unit(cable[i]-cable[i-1])*.013f;
        g.tube(cable[i-1]-overlap,cable[i]+overlap,.024f,rubber(),5,false);
    }
}

void shelter(Tile& out,Geo g,Zone zone,int campaign,bool ferry,int detail) {
    if (g.fixture({4.78f,1.36f},2.52f,{0,1.35f,0})) return;
    const RGB color=transitColor(zone);
    const Mat neon=lit(color,7.5f);
    // The end lightbox and rear windbreak bear the cantilevered roof.
    Geo end=g.local({-2.29f,1.34f,1.27f});
    end.box({0,0,-.025f},{detail ? .18f : .064f,1.24f,2.51f},iron);
    end.poster({detail ? -.097f : -.038f,0,0},approaching,campaign,1.09f,2.18f,4.3f);
    g.box({0,1.985f,1.245f},{4.62f,.106f,2.51f},glass(0x315367));
    g.box({0,1.29f,2.58f},{5.34f,1.6f,.17f},iron);
    plate(g,{0,.48f,2.59f},5.21f,.076f,neon);
    plate(g,{2.68f,1.29f,2.59f},1.53f,.076f,neon,-approaching);
    plate(g,{-2.68f,1.29f,2.59f},1.53f,.076f,neon,approaching);
    busFlag(g.local({2.14f,1.24f,0}),zone,ferry,detail);
    if (detail) return;

    boardingStrip(g);
    // Deep returns around both poster faces catch the canopy light.
    end.poster({.038f,0,0},-approaching,campaign,1.09f,2.18f,3.2f);
    for (float side:{-1.f,1.f}) {
        end.box({0,side*.591f,-.025f},{.18f,.09f,2.51f},iron);
        end.box({0,0,side*1.162f},{.18f,1.092f,.143f},alloy);
    }
    for (float x:{-2.25f,.58f,2.27f}) {
        g.box({x,1.96f,1.24f},{.12f,.17f,2.51f},alloy);
        if (zone==Zone::Lantern)
            g.box({x,1.96f,7.84f-g.frame.origin.z},{.128f,.18f,.12f},floodMark);
    }
    g.tube({.58f,1.925f,2.1f},{.58f,.76f,2.53f},.051f,alloy,4,false);
    if (zone==Zone::Lantern) marketPower(g.local({.98f,1.86f,.115f}),1.08f);
    g.box({0,1.3f,2.69f},{5.18f,1.46f,.062f},alloy);
    g.box({0,.693f,2.465f},{4.96f,.134f,.062f},porcelain);
    g.tube({-2.09f,1.86f,.075f},{-2.09f,1.86f,2.5f},.052f,alloy,6,false);
    // The names are stop locations. The amber strip is a paper fare validator.
    plate(g,{-.82f,1.92f,1.89f},2.58f,.51f,iron);
    g.text({-.82f,1.91f,1.89f},across,Up,zoneName(zone),.375f,porcelain);
    plate(g,{1.44f,1.92f,1.89f},1.44f,.51f,lit(color,1.8f));
    g.text({1.44f,1.91f,1.89f},across,Up,ferry ? "SLIP 1" : "NITE",.36f,inset);
    for (float x:{-1.69f,.22f})
        g.box({x,1.59f,.225f},{.094f,.39f,.46f},iron);
    for (float y:{1.433f,1.602f,1.771f})
        g.box({-.73f,y,.48f},{2.46f,.15f,.073f},{0xa76a47,.48f});
    for (float z:{.77f,.93f})
        g.box({-.73f,1.89f,z},{2.46f,.096f,.134f},{0xa76a47,.48f});
    g.box({1.72f,1.785f,1.07f},{.49f,.32f,.93f},iron);
    plate(g,{1.72f,1.617f,1.33f},.4f,.24f,amber);
    g.text({1.72f,1.608f,1.33f},across,Up,"FARE",.14f,inset);
    plate(g,{1.72f,1.616f,1.06f},.26f,.047f,inset);
    g.quad({1.64f,1.62f,1.06f},{1.64f,1.54f,.96f},
           {1.8f,1.54f,.96f},{1.8f,1.62f,1.06f},{0xffedc6});
    out.lights.push_back({g.frame.point({0,.84f,2.34f}),mixColor(color,0xfff1dc,.62f),
                          6.5f,1250,g.frame.vector({0,-.28f,-.96f}),72});
}

} // namespace

void bollard(Geo g) {
    if (g.fixture({.19f,.19f},.88f,{},Fixture::Bollard)) return;
    g.cone({0,0,-.01f},{0,0,.71f},.101f,.075f,iron,6,false);
    g.tube({0,0,.71f},{0,0,.815f},.075f,lit(0xffd488,1.45f),6,false);
    g.cone({0,0,.815f},{0,0,.88f},.075f,.042f,alloy,6);
}

namespace {

void hydrant(Geo g) {
    if (g.fixture({.45f,.36f},.96f,{},Fixture::Hydrant)) return;
    constexpr Mat enamel{0xc74c2e,.33f,.35f};
    g.cone({0,0,-.014f},{0,0,.16f},.205f,.137f,iron,8,false);
    g.tube({0,0,.16f},{0,0,.76f},.137f,enamel,8,false);
    g.tube({0,0,.76f},{0,0,.82f},.168f,alloy,8);
    g.cone({0,0,.82f},{0,0,.956f},.158f,.049f,enamel,8,false);
    g.tube({0,0,.95f},{0,0,1.01f},.051f,alloy,5);
    g.tube({-.26f,0,.56f},{.26f,0,.56f},.086f,enamel,7,true);
    g.tube({0,-.206f,.46f},{0,-.06f,.46f},.108f,alloy,8);
    g.tube({0,-.25f,.46f},{0,-.202f,.46f},.048f,iron,5);
    for (float side:{-1.f,1.f})
        g.tube({side*.25f,0,.56f},{side*.31f,0,.56f},.05f,alloy,5);
}

void looseHydrant(Geo g,V2 travel,float speed,float age) {
    // Rotate around the barrel center. The foot and bonnet rim support the
    // resting body with its large hose coupling facing up.
    const float force=sat(speed/34.f);
    const float launch=1.9f+2.1f*force;
    const float landing=std::sqrt(launch*launch+2*Gravity*(.49f-.183f));
    const float flight=(launch+landing)/Gravity;
    const float t=std::min(age,flight);
    float height=.49f+t*(launch-.5f*Gravity*t);
    float distance=t,tilt=(Pi*.5f+.045f)*(t/flight);
    float remaining=age-t;
    float rebound=.35f*landing,slide=.58f;
    for (int i=0;i<2;++i) {
        const float bounce=std::min(remaining,2*rebound/Gravity);
        const float lift=bounce*(rebound-.5f*Gravity*bounce);
        height+=lift;
        tilt+=lift*(i ? -1.6f : 1.6f);
        distance+=slide*bounce;
        remaining-=bounce;
        rebound*=.38f;
        slide*=.5f;
    }
    const float skid=std::min(remaining,.32f);
    distance+=slide*skid*(1-skid/.64f);
    const V2 offset=travel*((2.1f+3.6f*force)*distance);
    // Local -Y crosses the gutter, 1.13 m from the original road edge.
    const float road=std::max(0.f,-offset.y-1.13f);
    height-=Curb::top*smooth(.75f,1.13f,-offset.y);
    height+=std::min(.02f*road,std::max(0.f,6+Curb::top-g.frame.origin.z));
    const float yaw=heading(travel);
    const float twist=-yaw+wrapAngle(yaw-Pi*.5f)*smooth(0,flight,t);
    Geo body=g.local({offset,height},yaw,-tilt).local(V3{},twist).local(V3{0,0,-.49f});
    hydrant(body);
    body.tube({0,0,.003f},{0,0,.013f},.198f,inset,8);
}

void hydrantPool(Geo g,float age,int detail) {
    // Keep the wet edge on the paving, elongated along the curb.
    const float spread=.15f+.85f*smooth(0,2.8f,age);
    constexpr Mat wet{0x465d68,.09f,.31f,0,Surface::Water};
    const auto hub=g.vertex({0,0,.008f},Up,{},wet);
    const unsigned count=detail ? 12 : 22;
    Rng rng{431};
    for (unsigned i=0;i<count;++i) {
        const V2 d=dir(Tau*i/count)*rng.range(.77f,1.f);
        const V2 p=V2{1.63f*d.x,.76f*d.y}*spread;
        g.vertex({p,.008f},Up,p*.28f,wet);
        g.face(hub,hub+1+i,hub+1+(i+1)%count);
    }
    if (detail) return;
    // Broken foam arcs spread from the flange across the wet stone.
    for (int i=0;i<3;++i) {
        const float u=std::fmod(age*1.7f+i/3.f,1.f);
        const float r=.18f+u*.39f;
        if (r>.57f*spread) continue;
        const Mat foam{0xb8ebff,.5f,0,.46f*(1-u),Surface::Spill};
        const float start=i*2.4f+.3f*u;
        V2 d=dir(start);
        for (int j=1;j<=5;++j) {
            const V2 next=dir(start+j*.31f);
            g.quad({d*r,.014f},{d*(r+.019f),.014f},{next*(r+.019f),.014f},{next*r,.014f},foam);
            d=next;
        }
    }
}

float jetSpeed(float age) {
    // Initial surge, steady mains pressure, then a small continuous leak.
    return 1.38f+7.2f*smooth(10,4,age)+1.85f*smooth(1.4f,0,age);
}

void hydrantJet(Geo g,V2 travel,float age,int detail) {
    const float speed=jetSpeed(age);
    const float pressure=sat((speed-1.38f)/7.2f);
    const float rise=std::min(age,speed/Gravity);
    const V2 drift=travel*(.09f+.32f*pressure);
    // Follow rising water in flight time so the leading edge leaves the
    // pipe immediately. Flutes and highlights travel up the column.
    const int rings=pressure==0 ? 3 : detail ? 6 : 10;
    const unsigned sides=detail ? 5 : 7;
    for (int j=0;j<=rings;++j) {
        const float u=float(j)/rings,t=rise*u;
        const float wave=18*(age-t);
        const V3 center{drift*t+dir(wave*.47f)*(.09f*t*t),t*(speed-.5f*Gravity*t)};
        const float flare=t*t*pressure;
        const float width=(.043f+.045f*pressure+.18f*flare)*(1-smooth(.78f,1,u));
        if (j==rings) {
            const auto tip=g.vertex(center,Up,{},{0xd8f4ff,.14f,.08f,.56f});
            for (unsigned i=0;i<sides;++i) g.face(tip-sides+i,tip-sides+(i+1)%sides,tip);
            break;
        }
        const auto ring=static_cast<std::uint32_t>(g.mesh.vertices.size());
        for (unsigned i=0;i<sides;++i) {
            const float a=Tau*i/sides;
            const float ripple=std::sin(wave+3*a);
            const V3 n{dir(a),0};
            const V3 p=center+n*(width*(1+.24f*ripple));
            const float light=.16f+.12f*ripple+.3f*u;
            g.vertex(p,n+Up*(.24f*ripple+u*u),{u,0},{0x9fd8ed,.11f,.24f,light});
            if (j) {
                const auto b=ring+i,c=ring+(i+1)%sides;
                g.face(b-sides,c-sides,b);
                g.face(b,c-sides,c);
            }
        }
    }
    if (pressure==0 && detail) return;

    // Backlit sheets separate at the crest. Fade both edges of each
    // sheet, leaving open space between the curling streams.
    const int streams=pressure==0 ? 2 : detail ? 4 : 7;
    const int steps=detail ? 5 : 9;
    Rng rng{671};
    for (int i=0;i<streams;++i) {
        const V2 d=dir(i*2.4f);
        const float v=speed*rng.range(.72f,1.03f);
        const float end=std::min(age,1.55f*v/Gravity);
        const V2 lateral=drift+d*rng.range(.3f,.74f);
        for (int j=0;j<=steps;++j) {
            const float u=float(j)/steps,t=end*u;
            const float ripple=std::sin(19*(age-t)+i*4);
            const V3 p{lateral*(t*(.58f+.42f*u)) + d*(.04f*t*ripple),t*(v-.5f*Gravity*t)};
            const V3 side{right(d)*((.062f+.21f*t)*(.85f+.26f*ripple)),0};
            const float glow=(.19f+.09f*ripple)*smooth(1,.62f,u);
            constexpr Mat mist{0xc7edff,.5f,0,0,Surface::Spill};
            const auto k=g.vertex(p-side,Up,{},mist);
            g.vertex(p,Up,{},{mist.color,.5f,0,glow,Surface::Spill});
            g.vertex(p+side,Up,{},mist);
            if (j) for (auto a:{k,k+1}) {
                g.face(a-3,a-2,a);
                g.face(a,a-2,a+1);
            }
        }
    }
}

void hydrantDrops(Geo g,V2 travel,float age,int detail) {
    // Each drop retains its launch velocity even while the pressure falls.
    Rng rng{935};
    const int count=age>12.5f ? 12 : detail ? 38 : 98;
    for (int i=0;i<count;++i) {
        const bool splash=i%3==0;
        const float period=splash ? .54f : 2.24f;
        const float t=std::fmod(age+rng.value()*period,period);
        const V2 d=dir(i*2.4f);
        const float v=splash ? rng.range(.7f,2.1f) : jetSpeed(age-t)*rng.range(.62f,1.04f);
        const V2 lateral=d*rng.range(.26f,1.24f)+travel*(.04f*v);
        const float size=rng.range(.009f,.031f),phase=rng.value()*Tau;
        const float z=t*(v-.5f*Gravity*t);
        if (t>age || z<-.058f) continue;
        const V3 p{lateral*t,z};
        const V3 streak=V3{lateral,v-Gravity*t}*.011f+Up*size;
        const V3 side{right(d)*size,0};
        const float flash=.5f+.5f*std::sin(23*age+phase);
        g.tri(p-streak,p+side,p+streak,{0xdaefff,.5f,0,.45f+1.8f*flash*flash,Surface::Spill});
    }
}

void meter(Geo g) {
    if (g.fixture({.34f,.29f},1.77f,{},Fixture::Meter)) return;
    g.box({0,0,.55f},{.16f,.17f,1.12f},iron);
    g.box({0,0,1.33f},{.43f,.34f,.82f},alloy);
    plate(g,{0,-.179f,1.36f},.36f,.65f,inset);
    plate(g,{0,-.188f,1.52f},.29f,.16f,lit(0x89d2de,1.8f));
    g.text({0,-.196f,1.52f},across,Up,"PAY",.116f,iron);
    plate(g,{0,-.188f,1.21f},.21f,.034f,amber);
    for (float sign:{-1.f,1.f}) {
        plate(g,{.222f*sign,0,1.53f},.31f,.35f,lit(0x1661bc,1.6f),-sign*approaching);
        g.text({.23f*sign,0,1.53f},-sign*approaching,Up,"P",.36f,porcelain);
    }
    g.box({0,-.024f,1.762f},{.49f,.47f,.062f},iron);
}

constexpr float hoopPitch=1.13f;

void cycleHoop(Geo g,int detail) {
    if (detail) {
        for (float side:{-1.f,1.f}) g.tube({0,side*.375f,0},{0,side*.32f,.79f},.036f,alloy,3,false);
        return g.tube({0,-.32f,.78f},{0,.32f,.78f},.036f,alloy,3,false);
    }
    for (float side:{-1.f,1.f}) {
        V3 foot{0,side*.375f,0},elbow=foot+Up*.65f;
        g.tube(foot-Up*.01f,elbow,.036f,alloy,5,false);
        g.tube(elbow-Up*.014f,{0,side*.245f,.791f},.036f,alloy,5);
        g.tube(foot-Up*.01f,foot+Up*.093f,.063f,iron,5);
    }
    g.tube({0,-.26f,.78f},{0,.26f,.78f},.036f,alloy,5,false);
    g.tube({0,-.37f,.32f},{0,.37f,.32f},.024f,iron,4,false);
}

void cycleStands(Geo g) {
    if (g.fixture({2.36f,.83f},.81f,{},Fixture::CycleStand)) return;
    for (int i=-1;i<=1;++i) cycleHoop(g.local({i*hoopPitch,0,0}),0);
}

void payphone(Geo g,int detail) {
    if (g.fixture({.86f,.78f},2.16f,{},Fixture::Payphone)) return;
    constexpr Mat lacquered{0xa3382c,.29f,.34f};
    g.box({0,.28f,1.044f},{.82f,.19f,2.11f},lacquered);
    g.box({0,-.016f,2.165f},{.94f,.87f,.18f},lacquered);
    plate(g,{0,-.46f,2.164f},.86f,.141f,lit(0xffc586,3.6f));
    plate(g,{-.478f,0,2.164f},.74f,.141f,lit(0xffc586,3.6f),approaching);
    if (detail) return;
    g.text({0,-.47f,2.164f},across,Up,"PHONE",.164f,inset);
    g.text({-.487f,0,2.164f},approaching,Up,"TEL",.165f,inset);
    for (float x:{-.39f,.39f}) {
        g.box({x,-.083f,1.5f},{.046f,.555f,1.16f},glass(0x465663));
        g.box({x,-.378f,1.499f},{.057f,.055f,1.17f},alloy);
    }
    g.box({0,-.1f,.918f},{.84f,.59f,.052f},alloy);
    g.box({0,.12f,1.445f},{.51f,.18f,.805f},iron);
    plate(g,{-.052f,.023f,1.713f},.29f,.095f,lit(0x88fcd7,2.6f));
    for (int i=0;i<12;++i)
        plate(g,{-.16f+(i%3)*.08f,.023f,1.55f-(i/3)*.077f},.056f,.045f,alloy);
    plate(g,{-.083f,.023f,1.16f},.126f,.025f,amber);
    g.tube({.151f,-.067f,1.315f},{.151f,-.067f,1.698f},.033f,{0xe5cdc1,.34f},6,false);
    for (float z:{1.319f,1.698f})
        g.tube({.151f,-.087f,z},{.151f,.04f,z},.066f,{0xe5cdc1,.34f},7);
    V3 cord[]={{.151f,-.067f,1.31f},{.205f,-.186f,1.015f},{.283f,-.142f,.99f},
               {.291f,.131f,1.055f},{.226f,.14f,1.13f}};
    for (int i=1;i<5;++i) g.tube(cord[i-1],cord[i],.013f,rubber(),4,false);
    g.quad({-.31f,-.17f,2.069f},{.31f,-.17f,2.069f},
           {.31f,-.29f,2.069f},{-.31f,-.29f,2.069f},porcelain);
}

void parcelBank(Geo g,Zone zone,int detail) {
    if (g.fixture({2.7f,.61f},2.07f)) return;
    const RGB color=transitColor(zone);
    g.box({0,0,1.018f},{2.66f,.56f,2.05f},iron);
    plate(g,{0,-.288f,1.894f},2.57f,.22f,lit(color,2.3f));
    plate(g,{-1.337f,0,1.894f},.52f,.22f,lit(color,3.7f),approaching);
    if (detail) return;
    g.text({0,-.296f,1.894f},across,Up,"PARCEL  /  24H",.215f,inset);
    g.box({0,-.104f,2.079f},{2.8f,.819f,.092f},alloy);
    for (int col=-2;col<=2;++col) {
        float x=col*.514f;
        for (int row=0;row<4;++row) {
            float z=.33f+.408f*row;
            if (!col && row>=2) continue;
            Mat door=(row+col)%3 ? Mat{0x7d9195,.41f,.36f} : Mat{0x49636f,.42f,.32f};
            plate(g,{x,-.288f,z},.494f,.388f,door);
            plate(g,{x+.179f,-.296f,z+.097f},.09f,.032f,inset);
            plate(g,{x-.147f,-.296f,z+.095f},.098f,.045f,{0xd0c4ab});
        }
    }
    plate(g,{0,-.29f,1.456f},.404f,.395f,lit(0xa4f6f9,1.9f));
    g.text({0,-.302f,1.46f},across,Up,"CODE",.144f,iron);
    plate(g,{0,-.29f,1.1f},.206f,.035f,amber);
    g.box({0,-.018f,.056f},{2.77f,.646f,.13f},stone);
}

void cableBay(Geo g,int detail) {
    if (g.fixture({1.47f,.76f},1.65f,{-.895f,.1f,0})) {
        g.fixture({.84f,.71f},2.26f,{.986f,.11f,0});
        return;
    }
    constexpr Mat paint{0xb78039,.43f,.28f,0,Surface::Metal};
    g.box({-.895f,.1f,.805f},{1.44f,.73f,1.63f},iron);
    g.box({.986f,.11f,1.112f},{.81f,.69f,2.24f},paint);
    plate(g,{.986f,-.246f,1.914f},.704f,.44f,lit(0xffc478,2.5f));
    plate(g,{.566f,.115f,1.914f},.58f,.44f,lit(0xffc478,2.5f),approaching);
    if (detail) return;
    g.text({.986f,-.26f,1.914f},across,Up,"GRID",.242f,iron);
    g.text({.554f,.115f,1.914f},approaching,Up,"HV",.31f,iron);
    g.box({.986f,.017f,2.249f},{.922f,.94f,.08f},iron);
    g.box({-.895f,.098f,1.64f},{1.51f,.805f,.066f},alloy);
    // The pump's inspection hatch and diagonal warning tape face traffic.
    plate(g,{-1.622f,.1f,.89f},.58f,1.08f,alloy,approaching);
    plate(g,{-1.63f,.1f,.89f},.531f,1.024f,iron,approaching);
    plate(g,{-1.638f,.1f,1.13f},.46f,.19f,lit(0xffbd58,.96f),approaching);
    for (int i=0;i<4;++i) {
        float y=-.117f+i*.098f;
        g.quad({-1.646f,y,1.035f},{-1.646f,y+.084f,1.225f},
               {-1.646f,y+.134f,1.225f},{-1.646f,y+.05f,1.035f},inset);
    }
    for (int i=0;i<4;++i)
        plate(g,{-1.638f,.1f,.51f+i*.075f},.37f,.035f,inset,approaching);
    for (int i=0;i<9;++i) {
        float z=.43f+i*.114f;
        g.quad({-1.51f,-.273f,z},{-1.51f,-.34f,z-.06f},
               {-.28f,-.34f,z-.06f},{-.28f,-.273f,z},alloy);
    }
    for (float y:{-.068f,.264f}) {
        g.tube({-.22f,y,1.27f},{.64f,y,1.27f},.114f,alloy,7,false);
        for (float x:{-.113f,.474f})
            g.tube({x-.035f,y,1.27f},{x+.035f,y,1.27f},.144f,paint,7);
    }
    plate(g,{.99f,-.244f,1.276f},.594f,.533f,inset);
    plate(g,{.99f,-.25f,1.412f},.45f,.123f,lit(0xbaf1de,1.8f));
    // Broad hanging lead with a return bend and a brass plug in its holster.
    V3 hose[]={{.787f,-.216f,1.145f},{.707f,-.382f,1.034f},{.562f,-.404f,.407f},
               {.68f,-.43f,.202f},{.988f,-.435f,.162f},{1.247f,-.43f,.359f},
               {1.319f,-.391f,.947f},{1.206f,-.367f,1.18f}};
    for (int i=1;i<8;++i) {
        V3 overlap=unit(hose[i]-hose[i-1])*.028f;
        g.tube(hose[i-1]-overlap,hose[i]+overlap,.046f,rubber(0x26242a),5,false);
    }
    g.tube(hose[7],{1.18f,-.198f,1.18f},.082f,paint,6);
    for (float x:{-2.08f,1.94f}) bollard(g.local({x,-.36f,0}));
}

void planterBasin(Geo g) {
    // Recessed foot, flared stone sides and a brushed lip sloping down to the soil.
    auto band=[&](V3 a,V3 b,Mat finish) {
        for (float side:{-1.f,1.f}) {
            g.quad({side*a.x,-side*a.y,a.z},{side*a.x,side*a.y,a.z},
                   {side*b.x,side*b.y,b.z},{side*b.x,-side*b.y,b.z},finish);
            g.quad({side*a.x,side*a.y,a.z},{-side*a.x,side*a.y,a.z},
                   {-side*b.x,side*b.y,b.z},{side*b.x,side*b.y,b.z},finish);
        }
    };
    band({1.06f,.39f,-.10f},{1.06f,.39f,.075f},iron);
    band({1.06f,.39f,.075f},{1.2f,.509f,.439f},stone);
    band({1.2f,.509f,.439f},{1.2f,.509f,.534f},iron);
    band({1.2f,.509f,.534f},{1.08f,.407f,.497f},alloy);
    paving(g,{0,0,.497f},2.16f,.814f,{0x30291f,.97f});
    for (float side:{-1.f,1.f}) {
        plate(g,{1.206f*side,0,.486f},.66f,.043f,lit(0xffd19c,2.1f),-approaching*side);
        plate(g,{1.04f*side,-.515f,.486f},.24f,.043f,lit(0xffd19c,2.1f));
        paving(g,{.64f*side,0,.502f},.074f,.29f,lit(0xffe1ae,1.75f));
    }
}

void planter(Geo g,Zone zone,Rng rng,int detail) {
    if (g.fixture({2.33f,.94f},.55f)) return;
    constexpr Mat bark{0x725842,.79f,0,.045f};
    const float wind=dot(g.frame.x,V3{.83f,-.55f,0})*rng.range(.44f,.76f);
    // Northline has shorter setbacks. Train the trunk away from the shop signs.
    const bool narrow=zone==Zone::Northline;
    const V3 fork{wind*.17f,narrow ? -.12f : 0.f,1.92f};
    const V3 leader{wind,narrow ? -.24f : 0.f,rng.range(3.87f,4.23f)};
    const RGB base=zone==Zone::Crown ? 0x578471 : 0x548259;
    const RGB leaf=mixColor(base,0xa5ac60,rng.range(0,.43f));
    if (detail) {
        g.box({0,0,.245f},{2.31f,.93f,.51f},stone);
        const V3 crown=lerp(fork,leader,.66f);
        g.cone({0,0,.44f},crown,.108f,.052f,bark,4,false);
        g.leafCluster(crown,{1.68f,narrow ? .70f : .94f,1.38f},wind,leaf,Rng{rng.next()},detail);
        return;
    }
    planterBasin(g);
    g.cone({0,0,.48f},fork,.128f,.083f,bark,6,false);
    g.cone(fork-Up*.035f,leader,.083f,.023f,bark,5,false);
    const float phase=rng.range(0,Tau);
    for (int i=0;i<5;++i) {
        const float t=.14f*i;
        const V3 start=lerp(fork,leader,t);
        const V2 radial=dir(phase+i*2.4f);
        const float spread=narrow ? radial.y*.16f-.13f : radial.y*.35f;
        const V3 reach{radial.x*(1.22f-.52f*t)+wind*.35f,spread,rng.range(.99f,1.17f)};
        const V3 elbow=start+V3{reach.x*.69f,reach.y*.69f,reach.z*.35f};
        const V3 end=start+reach;
        g.cone(start,elbow,.057f,.037f,bark,3,false);
        g.cone(elbow-unit(end-elbow)*.04f,end,.039f,.014f,bark,3,false);
        const V3 radius{rng.range(.64f,.87f),rng.range(.36f,narrow ? .37f : .46f),rng.range(.49f,.74f)};
        g.leafCluster(end,radius,wind,tint(leaf,.91f+t*.28f),Rng{rng.next()},detail);
    }
    g.leafCluster(leader,{.79f,narrow ? .48f : .57f,.77f},wind,tint(leaf,1.11f),rng,detail);
}

void shrubBed(Geo bed,bool lab,Rng& rng,float side,int detail) {
    const RGB leaf=lab ? 0x528d83 : 0x809450;
    if (detail) {
        bed.box({0,0,.21f},{2.4f,1,.62f},stone);
        bed.leafCluster({0,0,.88f},{1.04f,.4f,.42f},0,leaf,Rng{rng.next()},detail,lab);
        return;
    }
    planterBasin(bed);
    for (float x:{-.46f,.46f}) {
        const float h=rng.range(.29f,.51f);
        bed.leafCluster({x,0,.48f+h},{.61f,.39f,h},side*.2f,leaf,
                        Rng{rng.next()},1,lab && x>0);
    }
}

void seatWall(Geo g,Zone zone,float length,int detail) {
    const Mat timber{zone==Zone::Northline ? 0x986044u : 0xbf875au,.46f};
    if (detail) {
        g.box({0,0,.24f},{length,.67f,.48f},timber);
    } else {
        g.box({0,0,.18f},{length-.06f,.54f,.36f},stone);
        g.box({0,0,.38f},{length-.04f,.63f,.04f},iron);
        for (int i=-1;i<=1;++i)
            g.box({0,i*.23f,.44f},{length,.214f,.08f},timber);
        plate(g,{0,-.319f,.38f},length-.32f,.033f,lit(zone==Zone::Helix ? 0xb0eee5 : 0xffcc93,1.3f));
    }
}

void gardenSeat(Geo g,Zone zone,Rng rng,bool tree,int detail) {
    // A continuous seat wall with a planted bowl at each end.
    if (g.fixture({8.4f,1.02f},.54f)) return;
    const bool lab=zone==Zone::Helix;
    seatWall(g,zone,3.56f,detail);
    for (float side:{-1.f,1.f}) {
        Geo bed=g.local({side*3,0,0});
        if (tree && side<0) {
            planter(bed,zone,Rng{rng.next()},detail);
            continue;
        }
        shrubBed(bed,lab,rng,side,detail);
    }
}

template<class Emit> void forEachForecourt(Emit court) {
    // Crest Road and Crown Approach. Keep the west hotel entrance clear.
    court({-1712,-440},-Pi*.5f,3,4,true);
    court({-1713,-401},Pi*.5f,3,4,false);
    court({-1679,-441},-Pi*.5f,4,6,true);
    court({-1677,-397},0,7,7,true);
    // Foundry Avenue. Keep the tree west of the view to Orbit House.
    court({1456,-443},Pi,10,7,true);
    court({1483,-453},Pi*.5f,5,4,false);
    court({1480,-395},Pi*.5f,6,7,false);
    court({1514,-444},-Pi*.5f,5,2,false);
    court({1514,-398},-Pi*.5f,4,2,false);
    // Northline, south of Platform Street.
    court({1475,-1130},0,6,7,true);
    court({1522,-1134},0,4,5,false);
    // Fanlight's outer halls flank the open walk to the paper ticket locker.
    court({886,-1203},Pi*.5f,4,4,false);
    court({886,-1313},Pi*.5f,4,4,true);
    // The transfer court behind the Ferry Street stop, west of the access lane.
    court({-1466,1112},0,3,3,false);
    // Look across Orbital Road toward the archive from the south apron.
    court({1430,-646},0,5,4,true);
}

void forecourts(Geo world,const City& city,const Cell& cell,int detail) {
    // +X follows the seat. Stagger opposing benches on the wider courts.
    forEachForecourt([&](V2 p,float yaw,int bays,int rows,bool tree) {
        if (cellCoord(p.x)!=cell.x || cellCoord(p.y)!=cell.y) return;
        const float ground=city.landHeight(p);
        Geo g=world.local({p,ground+.012f},yaw);
        const Zone zone=zoneAt(p);
        Rng rng{mixBits(unsigned(p.x+3200)+8192u*unsigned(p.y+2700))};
        const float length=4.f*bays,depth=2.4f*rows;
        if (bays>=6) {
            gardenSeat(g.local({-length*.25f,-depth*.18f,0},Pi),zone,Rng{rng.next()},tree,detail);
            gardenSeat(g.local({length*.25f,depth*.18f,0}),zone,Rng{rng.next()},false,detail);
        } else gardenSeat(g,zone,Rng{rng.next()},tree,detail);
        if (g.mesh.layout) return;

        // Three Foundry courts extend 40 cm onto the apron at -Y. Pull only
        // the border and first course back to the level block on raised walks.
        const float trim=ground>Shelf && city.landHeight(g.frame.point({0,-depth*.5f,0}).xy())<ground ? .4f : 0.f;
        const RGB granite=zone==Zone::Crown ? 0xa49c91 : zone==Zone::Helix ? 0x8fa3a7 : 0xa78b76;
        if (detail) return paving(g,{0,trim*.5f,0},length+.28f,depth-trim,{granite,.51f,0,0,Surface::Concrete});
        // Broad cross bands and split courses, with the darker court showing in the joints.
        constexpr Mat basalt{0x44515d,.31f,0,0,Surface::Concrete};
        paving(g,{0,-depth*.5f+.16f+trim,0},length+.28f,.32f,basalt);
        paving(g,{0,depth*.5f-.16f,0},length+.28f,.32f,basalt);
        const float pitch=(depth-.64f)/rows;
        for (int i=0;i<=bays;++i) {
            float x=4.f*i-length*.5f;
            paving(g,{x,trim*.5f,0},.28f,depth-.64f-trim,basalt);
            if (i==bays) break;
            for (int j=0;j<rows;++j) {
                float y=(j+.5f-rows*.5f)*pitch;
                Mat slab{tint(granite,rng.range(.86f,1.09f)),rng.range(.35f,.59f),0,0,Surface::Concrete};
                const float cut=j==0 ? trim : 0.f;
                paving(g,{x+2,y+cut*.5f,0},3.68f,pitch-.035f-cut,slab);
            }
        }
    });
}

bool clearWalk(const City& city,const Road& road,V3 center) {
    // Include the entire bay, not just its origin, in the apron exclusion.
    if (center.x>=-1194 && center.x<=-991 && center.y>=1098 && center.y<=1204) return false;
    for (const StorySite& site:stories())
        if (len2((site.p-center).xy())<13*13) return false;
    auto bucket=city.nearby.find(cellKey(cellCoord(center.x),cellCoord(center.y)));
    if (bucket==city.nearby.end()) return true;
    for (Span span:bucket->second) {
        const Road& other=city.roads[span.road];
        if (&other==&road || other.deck==Deck::Tunnel) continue;
        V2 a=other.path[span.segment].xy();
        V2 d=other.path[span.segment+1].xy()-a;
        V2 delta=center.xy()-a;
        V2 offset=delta-d*sat(dot(delta,d)/std::max(.001f,len2(d)));
        float clearance=other.edgeRadius()+4.25f;
        if (len2(offset)<clearance*clearance) return false;
    }
    return true;
}

// The curb strip ends before the pedestrian promenade and shop aprons.
// Only fill gaps opposite a street-facing lot, including its side yard.
bool activeFrontage(const City& city,const Frame& curb) {
    const V2 p=curb.origin.xy();
    constexpr float reach=CellSize*.5f;
    for (int y=cellCoord(p.y-reach);y<=cellCoord(p.y+reach);++y) {
        for (int x=cellCoord(p.x-reach);x<=cellCoord(p.x+reach);++x) {
            auto it=city.cells.find(cellKey(x,y));
            if (it==city.cells.end()) continue;
            for (int id:it->second.lots) {
                const Lot& lot=city.lots[id];
                if (lot.use==Lot::Use::Infill) continue;
                const V2 delta=lot.base.xy()-p;
                if (std::abs(dot(delta,curb.x.xy()))>lot.size.y*.5f+9) continue;
                const float depth=dot(delta,curb.y.xy())-lot.size.x*.5f;
                if (depth<3 || depth>25 || dot(dir(lot.yaw),curb.y.xy())>-.97f) continue;
                return true;
            }
        }
    }
    return false;
}

void marketCabinet(Geo g,int detail) {
    if (g.fixture({1.24f,.74f},2.43f,{},Fixture::Cabinet)) return;
    constexpr Mat casing=steel(0x506061,.52f);
    if (detail) return g.box({0,0,1.175f},{1.24f,.74f,2.51f},casing);
    g.box({0,0,.045f},{1.24f,.74f,.25f},stone);
    g.box({0,.095f,1.27f},{1.15f,.53f,2.24f},casing);
    g.box({0,0,2.39f},{1.24f,.74f,.08f},iron);
    marketPower(g.local({-.219f,-.17f,0}),.655f);
    // Blanking plugs seal the old socket holes below the flood mark.
    plate(g,{0,-.178f,1.04f},1.02f,1.56f,inset);
    plate(g,{0,-.186f,1.04f},.975f,1.52f,{0x87928e,.52f,.15f});
    for (float x:{-.347f,-.15f})
        g.tube({x,-.18f,1.27f},{x,-.202f,1.27f},.075f,alloy,8);
    for (int i=0;i<4;++i)
        plate(g,{0,-.193f,.44f+.073f*i},.79f,.032f,iron);
    g.box({.362f,-.208f,1.19f},{.055f,.065f,.26f},iron);
    plate(g,{0,-.194f,1.84f},1.15f,.12f,floodMark);
    for (float side:{-1.f,1.f})
        plate(g,{side*.582f,.095f,1.84f},.53f,.12f,floodMark,-side*approaching);
    plate(g,{-.583f,.095f,2.14f},.43f,.29f,iron,approaching);
    g.text({-.591f,.095f,2.14f},approaching,Up,"6 FT",.162f,porcelain);
}

constexpr RGB labels[]{0xd65c36,0x328297,0x63833e,0xf3b533};

} // namespace

void drinks(Geo g,Zone zone,int detail) {
    if (g.fixture({1.24f,.74f},1.98f,{},Fixture::Drinks)) return;
    const bool tea=zone==Zone::Lantern;
    const Mat enamel=lacquer(tea ? 0xb63326 : 0x176578);
    const Mat header=lit(tea ? 0xffce74 : transitColor(zone),2.6f);
    // The plinth extends into the paving on the downhill side.
    g.box({0,0,.02f},{1.24f,.74f,.2f},iron);
    g.box({0,0,1.045f},{1.20f,.71f,1.87f},enamel);
    plate(g,{0,-.363f,1.78f},1.12f,.28f,header);
    plate(g,{-.607f,0,1.78f},.66f,.28f,header,approaching);
    plate(g,{-.146f,-.363f,1.18f},.82f,.82f,lit(0xfff4d3,1.32f));
    if (detail) return;
    g.text({0,-.37f,1.78f},across,Up,tea ? "ICED TEA" : "DRINKS",.21f,inset);
    g.text({-.614f,0,1.78f},approaching,Up,tea ? "TEA" : "ICE",.25f,inset);
    for (int row=0;row<3;++row) {
        const float z=.94f+row*.257f;
        plate(g,{-.146f,-.371f,z-.108f},.82f,.038f,iron);
        for (int col=0;col<5;++col) {
            const float x=-.45f+col*.152f;
            plate(g,{x,-.372f,z},.104f,.17f,{labels[(row+col/2)%4],.32f,.25f});
            plate(g,{x,-.379f,z+.016f},.083f,.033f,porcelain);
        }
    }
    plate(g,{.42f,-.365f,1.2f},.23f,.52f,inset);
    plate(g,{.42f,-.373f,1.35f},.18f,.112f,header);
    plate(g,{.42f,-.373f,1.08f},.145f,.028f,alloy);
    plate(g,{-.146f,-.364f,.46f},.78f,.245f,inset);
    g.box({-.146f,-.401f,.564f},{.80f,.094f,.044f},alloy);
    for (int i=0;i<4;++i) plate(g,{-.607f,0,.25f+.067f*i},.50f,.034f,iron,approaching);
}

void recycling(Geo g,Zone zone,int detail) {
    if (g.fixture({1.18f,.64f},1.13f,{},Fixture::Recycling)) return;
    g.box({0,0,.02f},{1.18f,.64f,.2f},iron);
    g.box({0,0,.59f},{1.14f,.61f,.96f},steel(0x536268));
    g.box({0,0,1.085f},{1.18f,.64f,.09f},alloy);
    for (float side:{-1.f,1.f}) {
        const float x=side*.28f;
        const Mat paint=lacquer(side<0 ? 0x328977 : zone==Zone::Kiln ? 0xd48a32 : 0x294354);
        plate(g,{x,-.312f,.58f},.529f,.86f,paint);
        plate(g,{x,-.319f,.878f},.39f,.126f,inset);
        if (detail) continue;
        plate(g,{side*.576f,0,.58f},.52f,.86f,paint,-side*approaching);
        plate(g,{side*.583f,0,.878f},.31f,.071f,inset,-side*approaching);
        g.text({x,-.32f,.675f},across,Up,side<0 ? "CANS" : "WASTE",.123f,porcelain);
        g.box({x,-.34f,.957f},{.438f,.079f,.03f},alloy);
        for (int i=0;i<3;++i) plate(g,{x,-.32f,.24f+i*.067f},.36f,.025f,iron);
    }
}

namespace {

// Loose furniture rests on the walk, gutter and grade that carry the wheels.
float groundAt(const City& city,V3 near) {
    return clamp(city.tireHeight(near,city.sample(near),0),near.z-.6f,near.z+.6f);
}

// Clear distance ahead of a front of the given half width.
float clearAhead(const City& city,V3 from,V2 way,float wide,float reach) {
    float clear=reach;
    auto block=[&](const Footprint& f) {
        if (f.fixture!=Fixture::Solid || f.height<.7f ||
            f.base.z>from.z+1.5f || f.base.z+f.height<from.z+.5f) return;
        const V2 delta=from.xy()-f.base.xy(),axis=dir(f.yaw);
        if (len(delta)>len(f.size)*.5f+reach+wide) return;
        const V2 d{dot(way,axis),cross(axis,way)};
        for (float side:{-1.f,0.f,1.f}) {
            const V2 at=delta+right(way)*(side*wide),p{dot(at,axis),cross(axis,at)};
            float enter=0,leave=clear;
            auto slab=[&](float x,float step,float edge) {
                if (std::abs(step)<1.e-5f) {
                    if (std::abs(x)>edge) leave=-1;
                    return;
                }
                const float middle=-x/step,span=edge/std::abs(step);
                enter=std::max(enter,middle-span);
                leave=std::min(leave,middle+span);
            };
            slab(p.x,d.x,f.size.x*.5f);
            slab(p.y,d.y,f.size.y*.5f);
            if (enter<leave && enter>0) clear=enter;
        }
    };
    const V2 mid=from.xy()+way*(reach*.5f);
    const float span=reach*.5f+24.f;
    for (int y=cellCoord(mid.y-span);y<=cellCoord(mid.y+span);++y)
        for (int x=cellCoord(mid.x-span);x<=cellCoord(mid.x+span);++x) {
            const auto it=city.cells.find(cellKey(x,y));
            if (it==city.cells.end()) continue;
            for (int id:it->second.lots)
                if (city.lots[id].landmark==Landmark::None) block(city.lots[id]);
            for (const Footprint& f:it->second.fixtures) block(f);
        }
    return clear;
}

// How a prop comes off its anchors. Every pose follows from the hit and its
// age alone, so a pause or a replay cannot move it.
struct Toss {
    V3 base{};              // World anchor.
    V2 way{};               // World slide direction.
    float face=0;           // World heading of the side it lands on.
    float half=0,wide=0,height=0; // Half depth and width facing that side, and standing height.
    float force=0,launch=0,run=0,rest=0,fall=0,spin=0;
    bool rolls=false,wheel=false; // Right over its own top, or away on its rim.

    float slide(float age) const {
        if (run<=0) return 0;
        const float t=sat(age*launch/(2*run));
        return run*t*(2-t);
    }
    float tilt(float age) const {
        if (wheel) return slide(age)/half;
        if (rolls) {
            const float t=sat(age/fall);
            return rest*t*(2-t);
        }
        const float t=sat(age/fall),bounce=sat((age-fall)/.26f);
        return rest*(t*t-.22f*force*bounce*(1-bounce));
    }
    V2 center(float age) const {
        if (wheel) return base.xy()+way*slide(age);
        const float a=tilt(age),quarter=Pi*.5f;
        const float over=a<quarter ? half*(1-std::cos(a))+height*.5f*std::sin(a)
                                   : (half+height*.5f)*(a/quarter);
        return base.xy()+way*slide(age)+dir(face)*over;
    }
    float hop(float age) const {
        float up=.3f+1.9f*force;
        for (int i=0;i<2;++i) {
            const float flight=2*up/Gravity;
            if (age<flight) return age*(up-.5f*Gravity*age);
            age-=flight;
            up*=.36f;
        }
        return 0;
    }
};

Toss toss(const City& city,const Breakage& hit,V3 base,V2 size,float height) {
    const Fixture kind=hit.source.fixture;
    const Breakaway& heft=breakaway(kind);
    Toss out;
    out.base=base;
    out.way=hit.direction;
    const V2 travel=rotate(hit.direction,-hit.source.yaw);
    // A thin rail or bench can only go over its long side.
    const bool along=size.x<.35f*size.y ||
                     (size.y>=.35f*size.x && std::abs(travel.x)*size.y>=std::abs(travel.y)*size.x);
    out.face=hit.source.yaw+(along ? (travel.x<0 ? Pi : 0.f) : std::copysign(Pi*.5f,travel.y));
    out.half=.5f*(along ? size.x : size.y);
    out.wide=.5f*(along ? size.y : size.x);
    out.height=height;
    out.force=sat(hit.speed/30.f);
    out.launch=std::min(heft.top,heft.carry*hit.speed);
    out.fall=lerp(.85f,.44f,out.force);
    out.rest=Pi*.5f;
    Rng rng{mixBits(unsigned(std::lround(base.x*31+base.y*17+250000)))};
    out.spin=(rng.index(2) ? 1.f : -1.f)*rng.range(.25f,.8f)*out.force;
    // Sliding metal on wet stone sheds about 5.5 m/s each second.
    const float free=out.launch*out.launch/11.f;
    out.wheel=kind==Fixture::Reel && along;
    if (out.wheel) out.way=dir(out.face);
    // Roofs and signs overhang the contact box by up to 10 cm.
    const float reach=out.half+(out.wheel ? 0.f : height)+.1f,wide=out.wide+.1f;
    out.run=clamp(clearAhead(city,base,out.way,std::max(out.half+.1f,wide),free+reach)-reach,0.f,free);
    if (out.wheel) {
        out.spin=0;
        out.rest=std::max(.1f,out.run/out.half);
        return out;
    }
    const float room=clearAhead(city,base+V3{out.way*out.run,0},dir(out.face),wide,reach+wide)-out.half-.1f;
    if (room<height+wide) out.spin=0;
    if (room<height) out.rest=std::asin(clamp(room/height,.12f,1.f)); // Leans on the wall.
    const float turnover=2*out.half+height; // Rolling right over uses up this much of the run.
    if ((kind==Fixture::Recycling || kind==Fixture::Bin) && room>=height && hit.speed>14.f && out.run>turnover &&
        clearAhead(city,base,dir(out.face),wide,out.run+turnover+height)>=out.run+turnover+height) {
        out.rolls=true;
        out.rest=Pi*1.5f;
        out.fall=1.15f;
        out.run-=turnover;
    }
    return out;
}

// Draw upright at the origin, then set the finished mesh down on its lowest point.
template<class Draw> void tumble(Geo g,const City& city,Toss t,float yaw,float age,Draw draw) {
    const auto first=g.mesh.vertices.size();
    draw(Geo{g.mesh});
    if (!t.wheel && !t.rolls) {
        // An awning or a thick head lands first. Find the edge it lies on, across the middle.
        float slope=0;
        for (int pass=0;pass<3;++pass) {
            V2 low{-9,0},high{-9,t.height};
            for (const auto& v:std::span(g.mesh.vertices).subspan(first)) {
                const float z=std::max(0.f,v.p.z),out=dot(v.p.xy(),dir(t.face-yaw));
                V2& edge=z<t.height*.5f ? low : high;
                if (out-slope*z>edge.x-slope*edge.y) edge={out,z};
            }
            slope=(high.x-low.x)/(high.y-low.y);
        }
        t.rest=std::min(t.rest,Pi*.5f-std::atan(slope));
    }
    const float angle=t.tilt(age),settled=sat(angle/t.rest);
    const V2 at=t.center(age);
    // Fit the walk under the footprint, then keep every probe clear of the curb.
    const float reach=std::max(.2f,t.half*std::abs(std::cos(angle))+t.height*.5f*std::abs(std::sin(angle)));
    const V2 along=dir(t.face+t.spin*settled)*reach,aside=right(dir(t.face+t.spin*settled))*t.wide;
    float probes[3][3],level=0,dx=0,dy=0;
    for (int i=-1;i<=1;++i) for (int j=-1;j<=1;++j) {
        const float z=groundAt(city,{at+along*float(i)+aside*float(j),t.base.z});
        probes[i+1][j+1]=z;
        level+=z/9;
        dx+=i*z/6;
        dy+=j*z/6;
    }
    float ridge=0;
    for (int i=-1;i<=1;++i) for (int j=-1;j<=1;++j)
        ridge=std::max(ridge,probes[i+1][j+1]-level-i*dx-j*dy);
    level+=ridge;
    const V2 grade=along*(dx/len2(along))+aside*(dy/len2(aside));
    Frame walk;
    walk.z=unit(V3{grade*-settled,1});
    walk.x=unit(V3{1,0,0}-walk.z*walk.z.x);
    walk.y=cross(walk.z,walk.x);
    const Frame turn=walk.compose(pose({},t.spin*settled)).compose(pose({},t.face,-angle)).compose(pose({},yaw-t.face));
    const V3 origin=V3{at,t.base.z+t.height*.5f}-turn.z*(t.height*.5f);
    // The supply is cut. The panels flutter out in the first few frames.
    const float power=age<.16f ? (std::sin(95*age)>-.2f ? 1.f : .2f) : 0.f;
    float lift=-1.e6f;
    for (auto& v:std::span(g.mesh.vertices).subspan(first)) {
        v.p.z=std::max(0.f,v.p.z); // The plinth skirt stays below the paving.
        v.p=origin+turn.vector(v.p);
        v.n=turn.vector(v.n);
        if (v.mat.glow>.5f) v.mat.glow*=power;
        lift=std::max(lift,level+dot(grade,v.p.xy()-at)-v.p.z);
    }
    const float raise=lift*sat(age/.1f)+t.hop(age);
    for (auto& v:std::span(g.mesh.vertices).subspan(first)) v.p.z+=raise;
}

// Contents burst out on the first knock, or spill as the casing lands.
template<class Draw> void spill(Geo g,const City& city,const Toss& t,float age,int count,unsigned seed,float radius,Draw draw) {
    Rng rng{mixBits(seed+unsigned(std::lround(t.base.x*31+t.base.y*17+250000)))};
    for (int i=0;i<count;++i) {
        const float born=i%2 ? t.fall : .03f,high=i%2 ? .3f : .5f*t.height;
        const V2 out=dir(rng.range(0,Tau))*rng.range(.35f,1.9f)+t.way*(t.launch*rng.range(.2f,.62f));
        const float up=rng.range(.5f,2.4f),twist=rng.range(-9,9),yaw=rng.range(0,Tau),shade=rng.value();
        const float time=age-born;
        if (time<0) continue;
        const float flight=(up+std::sqrt(up*up+2*Gravity*high))/Gravity;
        const float air=std::min(time,flight);
        // Skitter on at 45 percent of the flight speed, then stop.
        const float roll=sat((time-flight)/.8f),far=.45f*.8f*roll*(1-.5f*roll);
        const V2 p=t.center(born)+out*(air+far);
        const float z=std::max(0.f,high+air*(up-.5f*Gravity*air));
        const float travel=len(out)*(air+far);
        const V3 foot{p,groundAt(city,{p,t.base.z})+radius+z};
        draw(Geo{g.mesh,pose(foot,heading(out)+yaw*.12f,twist*(flight-air))},i,shade,travel/radius);
    }
}

void can(Geo g,RGB label,float roll) {
    Geo body=g.local({},0,-roll);
    body.tube({0,-.056f,0},{0,.056f,0},.033f,{label,.32f,.25f},7,false);
    body.tube({0,-.061f,0},{0,.061f,0},.027f,alloy,5);
}

void sparks(Geo g,V3 from,V2 travel,float age) {
    if (age>=.32f) return;
    Rng rng{517};
    for (int i=0;i<14;++i) {
        const V3 v{travel*2.f+dir(rng.range(0,Tau))*rng.range(1,4.5f),rng.range(1,4)};
        const float life=rng.range(.11f,.32f);
        if (age>=life) continue;
        const V3 tip=from+v*age-Up*(.5f*Gravity*age*age);
        g.beam(tip-(v-Up*(Gravity*age))*.026f,tip,.015f,.015f,
               lit(i%3 ? 0xffac47 : 0xfff4bd,12*(1-age/life)));
    }
}

// The bolted plate stays behind, reaching down to the low side of a cut.
void anchorPlate(Geo base,V2 size,int detail) {
    constexpr float foot=Curb::entrance-Curb::rise;
    base.box({0,0,(foot+.01f)*.5f},{size.x,size.y,.01f-foot},iron);
    if (detail) return;
    for (float x:{-.42f,.42f}) for (float y:{-.40f,.40f})
        base.tube({x*size.x,y*size.y,.004f},{x*size.x,y*size.y,.034f},.019f,alloy,5);
}

// A sheared post leaves its root in the paving.
void stub(Geo base,V2 at) {
    base.tube({at,Curb::entrance-Curb::rise},{at,.022f},.06f,iron,5);
}

// Yard equipment gets its paint and stock from the seed of the whole yard.
// Replay that yard with everything else left out, then bring the piece home.
bool yardPiece(Geo g,const City& city,const Breakage& hit,int detail) {
    const Footprint& f=hit.source;
    Tile piece;
    piece.mesh.broken={&hit,1};
    piece.mesh.loose=true;
    const int cx=cellCoord(f.base.x),cy=cellCoord(f.base.y);
    for (int y=cy-1;y<=cy+1;++y) for (int x=cx-1;x<=cx+1;++x) {
        const auto cell=city.cells.find(cellKey(x,y));
        if (cell==city.cells.end()) continue;
        for (const Lot& yard:cell->second.yards) {
            const V2 p=rotate(f.base.xy()-yard.base.xy(),-yard.yaw);
            if (std::abs(p.x)>yard.size.x*.5f || std::abs(p.y)>yard.size.y*.5f) continue;
            yardGeometry(piece,city,yard,detail);
            if (piece.mesh.empty()) continue;
            const Frame home=pose({},-f.yaw);
            for (auto& v:piece.mesh.vertices) {
                v.p=home.vector(v.p-f.base);
                v.n=home.vector(v.n);
            }
            g.mesh.append(piece.mesh);
            return true;
        }
    }
    return false;
}

// Short plinths can meet the grade without tilting the cabinet or its
// collision box. Keep the deeper shelters and loose hydrants on level bays.
void curbside(Geo g,const Road& road,Zone zone,Rng rng,int detail) {
    const bool market=zone==Zone::Lantern;
    const bool yard=zone==Zone::Kiln || zone==Zone::Breakwater;
    const int pick=rng.index(12);
    if (pick<(yard ? 2 : market ? 3 : 5)) {
        Geo bed=g.local({0,1.23f,0});
        if (bed.fixture({2.4f,1.02f},.534f)) return;
        shrubBed(bed,zone==Zone::Helix,rng,1,detail);
    } else if (pick<(market ? 8 : yard ? 4 : 7)) {
        Geo bay=g.local({0,1.14f,0});
        // Westbound market stalls draw power here, opposite the tea machines.
        if (road.name=="Lantern Road" && g.frame.x.x<0) marketCabinet(bay,detail);
        else drinks(bay,zone,detail);
    } else if (pick<10) {
        recycling(g.local({0,1.14f,0}),zone,detail);
    }
}

void furnish(Tile& out,const City& city,const Road& road,Geo g,Zone zone,bool stop,bool raised,Rng rng,int detail) {
    if (stop) {
        constexpr int localAd[]={0,3,1,4,4,2,6,7,1};
        int campaign=rng.index(3) ? localAd[static_cast<int>(zone)] : rng.index(8);
        const bool ferry=road.name=="Ferry Street" ||
                         (road.name=="Quay Boulevard" && std::abs(g.frame.origin.y-1100)<160);
        shelter(out,g,zone,campaign,ferry,detail);
        return;
    }
    const bool freight=zone==Zone::Kiln || zone==Zone::Breakwater || zone==Zone::WestQuay;
    const int pick=rng.index(100);
    auto fillGap=[&] {
        if (raised || activeFrontage(city,g.frame)) curbside(g,road,zone,rng,detail);
    };
    if (pick<(freight ? 28 : 8)) {
        if (raised) return fillGap();
        cableBay(g.local({0,1.38f,0}),detail);
    } else if (pick<33) {
        if (freight || zone==Zone::Lantern) return fillGap();
        planter(g.local({0,1.34f,0}),zone,rng,detail);
    } else if (pick<41) {
        Geo bay=g.local({0,1.45f,0});
        // Keep both diagonal views of Fanlight's locker open from Station Road.
        const auto sites=stories();
        if (road.name=="Station Road" && std::any_of(sites.begin(),sites.end(),[&](const StorySite& site) {
            return site.zone==Zone::Northline && len2((bay.frame.origin-site.p).xy())<32*32;
        })) {
            if (!bay.fixture({2.46f,.67f},.48f,{},Fixture::Bench)) seatWall(bay,zone,2.46f,detail);
        } else payphone(bay,detail);
    } else if (pick<52) {
        parcelBank(g.local({0,1.68f,0}),zone,detail);
    } else if (pick>=(raised ? 63 : freight ? 76 : 89)) {
        fillGap();
    } else if (!detail && pick<63) {
        cycleStands(g.local({0,1.29f,0}));
    } else if (!detail && pick<76) {
        hydrant(g.local({0,1.13f,0}));
        if (freight)
            for (float x:{-.82f,.82f}) bollard(g.local({x,1.13f,0}));
    } else if (!detail) {
        meter(g.local({0,1.02f,0}));
        if (rng.index(2)) bollard(g.local({2.32f,1.02f,0}));
    }
}

// Cuts are fitted around the collision plan after the bays are reserved.
// Keep each post upright and its head at the authored height. Only the feet
// and the thin paving details at bus stops follow the finished sidewalk.
void seatBay(Geo g,const City& city,int roadId,float s,float side,std::size_t first) {
    auto bay=std::span(g.mesh.vertices).subspan(first);
    if (bay.empty()) return;
    const float top=g.frame.origin.z;
    float footing=top;
    for (const auto& entry:city.roads[roadId].driveways) {
        // Half a shelter plus the sloping wing at either end.
        if (entry.side!=side || std::abs(s-entry.s)>=entry.width*.5f+4.f) continue;
        // The driveway rises toward the back of the walk. Sample the rim
        // at the nearest foot so long plinths cannot bridge its diagonal.
        const float toward=entry.s>s ? side : -side;
        float reach=0;
        for (const auto& v:bay)
            if (v.p.z<=top) reach=std::max(reach,toward*dot(v.p-g.frame.origin,g.frame.x));
        const V3 rim=g.frame.point({toward*reach,Curb::channel+Curb::nose,0});
        footing=std::min(footing,city.tireHeight(rim,city.sample(rim,roadId),0));
    }
    if (footing>=top) return;
    for (auto& vertex:bay) {
        V3& p=vertex.p;
        const float offset=p.z-top;
        if (offset<=0) p.z=footing+offset;
        else if (offset<=.016f) p.z=city.tireHeight(p,city.sample(p,roadId),0)+offset;
    }
}

void sidewalk(Tile& out,const City& city,Span span,int detail) {
    const Road& road=city.roads[span.road];
    if (road.deck!=Deck::Ground || road.oneWay || span.road==city.garage.road ||
        (road.kind!=Street::Avenue && road.kind!=Street::Local)) return;
    // Center each candidate in an NSFurniture lamp interval. The service rail
    // beside a lamp reaches 5 m downstream, leaving room for a staggered bay.
    constexpr float pitch=24.f,reserve=19.f;
    const int gaps=int(std::floor((road.length()-2*reserve)/pitch));
    if (gaps<=0) return;
    const float first=.5f*(road.length()-(gaps-1)*pitch);
    const float a=road.arc[span.segment],b=road.arc[span.segment+1];
    const int k=std::max(0,int(std::ceil((a-first)/pitch)));
    if (k>=gaps) return;
    const float station=first+k*pitch;
    if (station>=b) return;
    const V3 center=road.at(station);
    if (std::abs(center.x)>2300 || center.y>1820) return;
    if (dot(unit(road.tangent(station-5).xy()),unit(road.tangent(station+5).xy()))<.99999f) return;
    const unsigned block=mixBits(unsigned(span.road)+0x9b84175u);
    for (float side:{-1.f,1.f}) {
        Rng rng{mixBits(block+2*k+unsigned(side>0))};
        float s=station+rng.range(-1.9f,1.9f);
        float ahead=side>0 ? road.length()-s : s;
        // Guide masts sit on the right of an approach. Ferry Street has
        // one longer advance to protect the clock on the return trip.
        if (std::abs(ahead-std::min(65.f,.36f*road.length()))<4.8f ||
            (road.name=="Ferry Street" && std::abs(ahead-75)<4.8f)) continue;
        // Same crown and curb section as roadCurb. Nearby cells may still
        // be unindexed during layout, so use the authored surface directly.
        const float lateral=side*road.halfWidth;
        const V3 edge=road.surface(s,lateral)+Up*Curb::top;
        Geo g{out.mesh,pose(edge,heading(road.tangent(s).xy()*side))};
        V3 base=g.frame.point({0,1.35f,0});
        if (!clearWalk(city,road,base) || launchRoom(base.xy(),4)) continue;
        const Zone zone=zoneAt(base.xy());
        if (zone==Zone::Highbank) continue;
        const auto firstVertex=g.mesh.vertices.size();
        // Leave the return face of the Slip 2 clock visible from the garage.
        if (road.name=="Ferry Street" && base.x>-1110 && base.x<-980) {
            if (!detail && rng.index(2)) {
                hydrant(g.local({0,1.13f,0}));
                seatBay(g,city,span.road,s,side,firstVertex);
            }
            continue;
        }
        const int fromStart=side>0 ? k : gaps-1-k;
        const bool route=road.kind==Street::Avenue || road.name=="Station Road" ||
                         road.name=="Lantern Road" || road.name=="Ferry Street";
        const bool stop=route && gaps>=4 && fromStart%12==0 && (gaps>=7 || block%3!=0);
        const float crown=road.at(s).z;
        const bool raised=std::abs(crown-6.f)>.001f;
        const bool sparse=!stop && road.length()>700 && rng.index(3);
        if (raised || sparse) {
            if (!activeFrontage(city,g.frame)) continue;
            if (std::abs(terrainAt(base.xy())-crown)>.55f) continue;
            const float before=road.surface(s-4,lateral).z+Curb::top;
            const float after=road.surface(s+4,lateral).z+Curb::top;
            const float rise=std::max(std::abs(before-edge.z),std::abs(after-edge.z));
            if (rise>.32f) continue;
            if (sparse || rise>.004f) {
                curbside(g,road,zone,rng,detail);
                seatBay(g,city,span.road,s,side,firstVertex);
                continue;
            }
        }
        furnish(out,city,road,g,zone,stop,raised,rng,detail);
        seatBay(g,city,span.road,s,side,firstVertex);
    }
}

} // namespace

void brokenHydrant(Geo g,const Breakage& hit,int detail) {
    Geo base=g.local(hit.source.base,hit.source.yaw);
    const V2 travel=rotate(hit.direction,-hit.source.yaw);
    looseHydrant(base,travel,hit.speed,hit.age);
    // The buried socket stays anchored even on the low side of a cut.
    base.tube({0,0,Curb::entrance-Curb::rise},{0,0,.064f},.171f,iron,8);
    base.tube({0,0,.064f},{0,0,.094f},.116f,alloy,8);
    base.tube({0,0,.094f},{0,0,.097f},.094f,inset,8);
    if (hit.age<=0) return;
    hydrantPool(base,hit.age,detail);
    Geo outlet=base.local(V3{0,0,.096f});
    hydrantJet(outlet,travel,hit.age,detail);
    hydrantDrops(outlet,travel,hit.age,detail);
}

void brokenStreetProp(Geo g,const City& city,const Breakage& hit,int detail) {
    const Footprint& f=hit.source;
    const float age=std::max(0.f,hit.age);
    Geo base=g.local(f.base,f.yaw);
    const Zone zone=zoneAt(f.base.xy());
    const V2 travel=rotate(hit.direction,-f.yaw);
    if (f.fixture==Fixture::CycleStand) {
        // The bumper reaches each hoop in turn.
        for (int i=-1;i<=1;++i) {
            const float wait=hoopPitch*(1+i*(travel.x<0 ? -1.f : 1.f))*std::abs(travel.x)/std::max(2.f,hit.speed);
            const Toss t=toss(city,hit,base.frame.point({i*hoopPitch,0,0}),{.13f,.83f},f.height);
            tumble(g,city,t,f.yaw,std::max(0.f,age-wait),[&](Geo hoop) { cycleHoop(hoop,detail); });
            if (!detail) for (float side:{-1.f,1.f}) stub(base,{i*hoopPitch,side*.375f});
        }
        return;
    }

    const Toss t=toss(city,hit,f.base,f.size,f.height);
    tumble(g,city,t,f.yaw,age,[&](Geo body) {
        switch (f.fixture) {
            case Fixture::Meter: meter(body); break;
            case Fixture::Payphone: payphone(body,detail); break;
            case Fixture::Cabinet: marketCabinet(body,detail); break;
            case Fixture::Drinks: drinks(body,zone,detail); break;
            case Fixture::Recycling: recycling(body,zone,detail); break;
            case Fixture::ServiceCabinet: serviceCabinet(body,zone,f.variant); break;
            case Fixture::Bollard: bollard(body); break;
            case Fixture::Cone: case Fixture::Dolly: case Fixture::Unit: apronPiece(body,f.fixture,f.variant,detail); break;
            default:
                if (yardPiece(body,city,hit,detail)) break;
                if (f.fixture==Fixture::Barrier) loadingRail(body,zone==Zone::Kiln);
                else seatWall(body,zone,f.size.x,detail);
        }
    });
    if (f.fixture==Fixture::Barrier) {
        for (float side:{-1.f,1.f}) stub(base,{side*(f.size.x*.5f-.06f),0});
    } else if (f.fixture!=Fixture::Bin && f.fixture!=Fixture::Reel && f.fixture!=Fixture::Scooter) {
        anchorPlate(base,f.fixture==Fixture::Meter ? V2{.27f,.27f} : f.size*.86f,detail);
    }
    if (detail) return;

    auto coin=[](Geo piece,int,float,float) { piece.tube({0,0,-.002f},{0,0,.002f},.015f,steel(0xc99a52),6); };
    auto shard=[](Geo piece,int i,float shade,float) {
        const float a=.03f+.06f*shade;
        piece.tri({-a,-.02f,0},{a,0,0},{-.02f,a*.7f,0},glass(i%2 ? 0xbadade : 0x70969e));
    };
    auto tin=[](Geo piece,int i,float,float roll) { can(piece,labels[i%4],roll); };
    auto ceramic=[](Geo piece,int,float shade,float) {
        piece.box({},{.05f+.05f*shade,.05f,.04f},{0xe7d4ac,.25f});
    };
    switch (f.fixture) {
        case Fixture::Meter:
            base.box({0,0,.035f},{.14f,.15f,.05f},iron);
            spill(g,city,t,age,12,11,.004f,coin);
            break;
        case Fixture::Payphone:
            spill(g,city,t,age,8,23,.004f,coin);
            spill(g,city,t,age,16,29,.008f,shard);
            break;
        case Fixture::Cabinet: case Fixture::ServiceCabinet:
            sparks(base,{0,-.1f,.35f},travel,age);
            spill(g,city,t,age,9,37,.02f,ceramic);
            break;
        case Fixture::Drinks:
            sparks(base,{0,-.1f,.25f},travel,age);
            spill(g,city,t,age,16,41,.033f,tin);
            if (zone!=Zone::Lantern) spill(g,city,t,age,18,43,.02f,[](Geo piece,int,float shade,float) {
                const float edge=.034f+.02f*shade;
                piece.box({},{edge,edge*.9f,.04f},{0xd3eff8,.11f,.06f});
            });
            break;
        case Fixture::Counter:
            sparks(base,{0,0,.3f},travel,age);
            spill(g,city,t,age,14,59,.033f,tin);
            spill(g,city,t,age,12,61,.02f,ceramic);
            break;
        case Fixture::Charger:
            sparks(base,{0,0,.25f},travel,age);
            spill(g,city,t,age,12,67,.008f,shard);
            break;
        case Fixture::Bench:
            spill(g,city,t,age,8,71,.02f,[](Geo piece,int,float shade,float) {
                piece.box({},{.12f+.16f*shade,.05f,.03f},{0xb98256,.6f});
            });
            break;
        case Fixture::Bollard:
            spill(g,city,t,age,6,73,.008f,shard);
            break;
        case Fixture::Recycling: case Fixture::Bin:
            spill(g,city,t,age,12,47,.033f,tin);
            spill(g,city,t,age,8,53,.03f,[](Geo piece,int i,float shade,float) {
                piece.ellipsoid({},{.045f+.03f*shade,.04f,.03f},{i%2 ? 0xdcd6c4u : 0xa98d68u,.86f},5,3);
            });
            break;
        default: break;
    }
}

void gardenBench(Geo g,Zone zone,Rng rng,int detail) {
    const bool tree=rng.index(2)==0;
    gardenSeat(g,zone,rng,tree,detail);
}

void reserveForecourts(const City& city,std::vector<Footprint>& out) {
    forEachForecourt([&](V2 p,float yaw,int bays,int rows,bool) {
        out.push_back({{p,city.landHeight(p)},{4.f*bays+.28f,2.4f*rows},yaw});
    });
}

std::size_t streetProps(Tile& out,const City& city,const Cell& cell,int detail) {
    if (detail>=2) return 0;
    const Cell* layout=out.mesh.layout;
    const auto start=layout ? layout->fixtures.size() : 0;
    forecourts({out.mesh},city,cell,detail);
    const auto count=layout ? layout->fixtures.size()-start : 0;
    for (Span span:cell.spans) sidewalk(out,city,span,detail);
    return count;
}

} // namespace night

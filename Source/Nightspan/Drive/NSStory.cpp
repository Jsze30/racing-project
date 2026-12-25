#include "NSGame.h"
#include "NSSkyport.h"
#include "NSSpeedway.h"

namespace night {
namespace {

// Survey points on the public side of each property, in atlas order.
constexpr StorySite sites[] = {
    {Zone::Crown,{-1410,-434,6},"Seven days",
     "On Crown Approach, two silver tanks promised the trading floors seven days of power. The market had eleven minutes."},
    {Zone::Lantern,{-1672,592,6},"Above the blue",
     "On Lantern Road the blue stripe marks the flood of 2068. The fishmongers moved every socket above it. Even the lowest is over six feet up."},
    {Zone::WestQuay,{-993,1091,6},"The last sailing",
     "The board over Slip 2 still says 00:40. The ledger says nobody sailed. Iona Venn drove the first truck up the unfinished bridge."},
    {Zone::Breakwater,{-195,1009,6},"The handwheel",
     "Below the radar, the brass plate says 00:29. The sea gate shut. On the other shore, water began coming up through the market drains."},
    {Zone::Kiln,{961,1027,6},"One seat free",
     "Look for the chipped white square by the empty bins on Port Road. On a van door it meant you could ride home for free. It still does."},
    {Zone::Helix,{1444,-668,6},"Two tides",
     "At the lab on Orbital Road, follow both pens past 00:29. The sea was falling. Inside the gate, the tide was still coming in."},
    {Zone::Northline,{891,-1258,6},"Locker 814",
     "The night clerk counted arrivals on the backs of laundry tickets. The last one hangs by the paper slot on Station Road. You can still read 814."},
    {Zone::Highbank,{-1281.57f,-1316,108.12f},"One light left on",
     "At each blind bend a driver lit the next wall with one headlight. Follow the white half-squares to the bronze lamp looking back at West Quay."},
    {Zone::Skyport,skyport::placed(100,3508.6f,6),"Steer for the lamps",
     "The tower went dark with the city. The night crew stood nine truck lamps beside Runway 2, and the small boats steered for them. Four still face the bay."},
    {Zone::Speedway,{speedway::Start.x+40,speedway::SouthRoad+13.5f,6},"The first lap",
     "The island was filled for a freight yard that never came. The crane crews raced their yard tugs around the survey pegs instead. The winner's tire still stands on Grandstand Road."}
};

constexpr Mat enamel{0x1c3038,.32f,.24f};
constexpr Mat oldBrass=steel(0xbd894f,.39f);
constexpr Mat casting=steel(0x374246,.47f);
constexpr Mat saltStone{0x837f74,.73f,0,0,Surface::Concrete};
constexpr Mat milkGlass=lit(0xffe7b9,1.28f);
constexpr Mat seatPaint{0xfff5df,.48f,0,.64f,Surface::Marking};
constexpr V3 streetward{1,0,0};

// +X faces the street. The right edge of a readable face is at negative Y.
void inlay(Geo g,V3 p,float width,float height,Mat finish) {
    V3 y{0,width*.5f,0},z=Up*(height*.5f);
    g.quad(p-y-z,p+y-z,p+y+z,p-y+z,finish);
}

void imprint(Geo g,V3 p,std::string_view words,float size,Mat ink=milkGlass) {
    g.text(p,{0,-1,0},Up,words,size,ink);
}

void seatMark(Geo g,V3 p,float size) {
    float h=size*.5f;
    auto pt=[&](float y,float z) {return p+V3{0,y*h,z*h};};
    g.quad(pt(-1,-1),pt(1,-1),pt(1,1),pt(-.43f,1),seatPaint);
    g.tri(pt(-1,-1),pt(-.43f,1),pt(-1,.39f),seatPaint);
}

// The same cooperative enamel end caps catch the headlights from either approach.
void hood(Tile& out,Geo g,V3 mount,float width,int lod) {
    Geo h=g.local(mount);
    h.box({.34f,0,0},{.78f,width,.15f},casting);
    inlay(h,{.736f,0,0},width-.15f,.041f,milkGlass);
    for (float side : {-1.f,1.f}) {
        Geo end=h.local({.34f,side*width*.5f,0},side*Pi*.5f);
        end.box({0,0,-.18f},{.065f,.78f,.52f},enamel);
        seatMark(end,{.038f,0,-.18f},.37f);
    }
    if (lod) return;
    h.box({.55f,0,-.088f},{.17f,width-.3f,.04f},lit(0xffe3b2,3));
    out.lights.push_back({h.frame.point({.55f,0,-.14f}),0xffdfae,5,570,
                          h.frame.vector(unit(V3{-.33f,0,-1})),68});
}

void reserveTanks(Tile& out,Geo g,int lod) {
    constexpr Mat silver=steel(0xaab6c1,.36f);
    g.fixture({2.9f,5.9f},5.5f,{.1f,0,0});
    g.box({0,0,-.04f},{3.4f,6.9f,.66f},saltStone);
    for (float side : {-1.f,1.f}) {
        Geo tank=g.local({0,side*1.59f,.29f});
        int n=lod ? 10 : 20;
        tank.tube({},{0,0,4.8f},1.38f,silver,n,false);
        tank.cone({0,0,4.8f},{0,0,5.19f},1.38f,.72f,silver,n);
        tank.tube({0,0,5.19f},{0,0,5.44f},.43f,casting,n);
        for (float z : {.22f,3.9f,4.71f})
            tank.tube({0,0,z-.08f},{0,0,z+.08f},1.405f,oldBrass,n,false);
        if (lod) continue;
        Geo gauge=tank.local({1.14f,side*.82f,0},side*.62f);
        gauge.box({0,0,2.1f},{.14f,.35f,3.33f},casting);
        inlay(gauge,{.074f,0,2.1f},.19f,3.12f,glass());
        inlay(gauge,{.08f,0,1.9f},.11f,2.7f,lit(0xeeb765,.87f));
        for (int i=0;i<=14;++i)
            inlay(gauge,{.088f,.081f,.56f+.22f*i},i%2?.08f:.16f,.021f,milkGlass);
        tank.tube({0,0,5.44f},{0,0,5.8f},.13f,oldBrass,8);
        tank.tube({0,0,5.8f},{0,-1.59f*side,5.8f},.13f,oldBrass,8,false);
    }
    for (float s : {-1.f,1.f}) g.box({1.39f,s*1.45f,1.94f},{.18f,.18f,3.3f},casting);
    g.box({1.52f,0,2.54f},{.18f,3.85f,2.1f},enamel);
    hood(out,g,{1.58f,0,3.63f},4,lod);
    imprint(g,{1.63f,0,2.65f},"7 DAYS",.9f);
    if (lod) return;
    imprint(g,{1.63f,0,1.92f},"TRADING FLOOR RESERVE",.26f);
    inlay(g,{1.625f,0,2.19f},3.29f,.025f,oldBrass);
    g.tube({1.21f,-1.6f,.84f},{1.21f,1.6f,.84f},.15f,casting,10);
    g.tube({1.21f,0,.84f},{1.7f,0,.84f},.23f,oldBrass,10);
    imprint(g,{1.71f,0,.84f},"2056",.12f,enamel);
}

void floodBoard(Tile& out,Geo g,int lod) {
    constexpr Mat tideBlue{0x386989,.36f,.16f,.38f};
    constexpr Mat frame=steel(0x8c3d31,.44f);
    g.fixture({.4f,7.8f},3.f);
    g.box({0,0,-.177f},{2.1f,8.6f,.366f},saltStone);
    for (int i=-1;i<=1;++i) {
        Geo leaf=g.local({0,i*2.56f,0});
        leaf.box({0,0,1.43f},{.22f,2.52f,2.86f},0xbbb49f);
        if (!lod) {
            inlay(leaf,{.115f,0,.82f},2.5f,1.64f,0x958f7e);
            for (int j=1;j<11;++j)
                inlay(leaf,{.12f,0,.16f*j},2.5f,.013f,0x635f57);
        }
    }
    for (float y : {-3.84f,-1.28f,1.28f,3.84f}) {
        g.box({0,y,1.52f},{.37f,.15f,3.04f},frame);
        if (!lod) g.box({0,y,.18f},{.56f,.36f,.36f},casting);
    }
    hood(out,g,{.11f,0,2.99f},2.94f,lod);
    inlay(g,{.197f,0,1.84f},7.84f,.12f,tideBlue);
    inlay(g,{.125f,0,2.38f},2.39f,.76f,tideBlue);
    imprint(g,{.14f,0,2.38f},"6 FT",.59f);
    imprint(g,{.14f,0,1.26f},"2068",.62f,enamel);
    if (lod) return;
    imprint(g,{.14f,0,.72f},"17 OCT",.26f,enamel);
    for (float side : {-1.f,1.f}) {
        Geo wing=g.local({0,2.56f*side,0});
        inlay(wing,{.134f,0,1.15f},.38f,2.3f,enamel);
        for (int i=1;i<=22;++i)
            inlay(wing,{.143f,-.04f,.1f*i},i%5?.13f:.27f,.018f,milkGlass);
        wing.box({.2f,.69f,2.36f},{.21f,.55f,.43f},casting);
        for (float y : {.57f,.81f}) {
            wing.tube({.3f,y,2.36f},{.37f,y,2.36f},.1f,frame,8);
            wing.box({.33f,y,2.47f},{.17f,.22f,.035f},oldBrass);
        }
        wing.tube({.16f,.69f,2.57f},{.16f,.69f,2.85f},.036f,casting,6);
    }
}

void carSlip(Tile& out,Geo g,int lod) {
    constexpr Mat marine=steel(0x456677);
    constexpr Mat digits=lit(0xffca76,2.15f);
    // The abandoned incline stops at a concrete plug below the old slip lettering.
    solidBox(g,{-.32f,0,1.35f},{.64f,5.32f,3.4f},saltStone);
    g.quad({0,-2.52f,.47f},{3.6f,-2.52f,.02f},{3.6f,2.52f,.02f},{0,2.52f,.47f},casting);
    g.box({1.8f,0,-.17f},{3.6f,5.06f,.36f},saltStone);
    for (float s : {-1.f,1.f}) {
        solidBox(g,{.1f,s*2.64f,1.99f},{.49f,.35f,4.64f},marine);
        g.beam({0,s*2.56f,.29f},{3.6f,s*2.56f,-.16f},.17f,.62f,marine);
        g.fixture({3.6f,.17f},1.09f,{1.8f,s*2.56f,0}); // The rail.
    }
    solidBox(g,{0,0,3.66f},{.48f,5.27f,1.26f},enamel);
    imprint(g,{.26f,.8f,3.67f},"00:40",1.09f,digits);
    imprint(g,{.26f,-1.68f,3.67f},"SLIP 2",.4f);
    hood(out,g,{.24f,0,4.34f},5.65f,lod);

    // The return face is visible from the garage along Ferry Street.
    g.box({.1f,2.64f,5.42f},{.32f,.31f,2.4f},marine);
    Geo clock=g.local({.56f,2.64f,6.71f},Pi*.5f);
    clock.box({0,0,0},{.44f,5.32f,1.95f},marine);
    for (float yaw : {0.f,Pi}) {
        Geo face=clock.local({0,0,0},yaw);
        inlay(face,{.23f,0,0},5.15f,1.78f,enamel);
        imprint(face,{.25f,0,0},"00:40",1.59f,digits);
    }
    if (lod) return;
    inlay(g,{.012f,0,1.81f},4.17f,1.54f,enamel);
    imprint(g,{.026f,0,2.17f},"17 OCT 2068",.39f);
    imprint(g,{.026f,0,1.53f},"PASSENGERS  000",.4f);
    for (int i=0;i<13;++i) {
        float x=.23f+.26f*i;
        g.beam({x,-2.46f,.484f-x*.125f},{x,2.46f,.484f-x*.125f},.061f,.026f,steel());
    }
    for (float side : {-1.f,1.f}) {
        for (int i=0;i<3;++i) {
            V3 foot{.36f+1.49f*i,side*2.56f,.55f-.18625f*i};
            g.tube(foot,foot+Up*.92f,.047f,oldBrass,7);
        }
        g.tube({.36f,side*2.56f,1.47f},{3.34f,side*2.56f,1.0975f},.05f,oldBrass,8);
        for (float z : {.89f,1.76f,2.63f})
            inlay(g,{.35f,side*2.64f,z},.29f,.32f,milkGlass);
    }
}

void releaseGear(Tile& out,Geo g,int lod) {
    constexpr Mat red=steel(0xbc512f,.37f);
    g.box({0,0,-.02f},{2.48f,5.4f,.65f},saltStone);
    solidBox(g,{-.36f,0,1.68f},{.65f,4.84f,2.86f},casting);
    hood(out,g,{0,0,3.14f},4.93f,lod);
    inlay(g,{-.02f,-1.03f,1.75f},2.42f,2.05f,oldBrass);
    imprint(g,{0,-1.03f,1.89f},"00:29",.71f,enamel);
    Geo wheel=g.local({0,1.23f,1.74f});
    int n=lod?12:24;
    wheel.tube({-.04f,0,0},{.21f,0,0},.88f,steel(0x72644e),n);
    wheel.tube({.21f,0,0},{.91f,0,0},.18f,oldBrass,n);
    wheel.torus({.73f,0,0},streetward,.93f,.079f,red,n,lod?4:7);
    for (int i=0;i<6;++i) {
        V2 r=dir(Tau*i/6+.17f)*.93f;
        wheel.tube({.73f,0,0},{.73f,r.x,r.y},.057f,red,lod?4:7,false);
    }
    if (lod) return;
    imprint(g,{0,-1.03f,2.49f},"MANUAL RELEASE",.24f,enamel);
    imprint(g,{0,-1.03f,1.15f},"17 OCT 2068",.23f,enamel);
    for (float y : {-2.12f,.06f})
        for (float z : {.86f,2.64f}) g.tube({-.03f,y,z},{.024f,y,z},.045f,casting,6);
    for (int i=0;i<12;++i) {
        V2 p=dir(Tau*i/12)*.76f;
        wheel.tube({.21f,p.x,p.y},{.29f,p.x,p.y},.061f,casting,6);
    }
    wheel.tube({.91f,0,0},{.98f,0,0},.13f,casting,6);
    wheel.tube({.7f,.916f,.157f},{1.11f,.916f,.157f},.058f,oldBrass,8);
    wheel.tube({1,.916f,.157f},{1.26f,.916f,.157f},.083f,rubber(),8);
}

void fishTub(Geo g,int lod) {
    constexpr Mat resin{0x596d72,.42f};
    g.box({0,0,.36f},{1.02f,1.37f,.72f},resin);
    g.box({0,0,.65f},{1.09f,1.44f,.11f},0x96a59e);
    seatMark(g,{.518f,0,.33f},.39f);
    if (lod) return;
    g.quad({-.45f,-.63f,.723f},{.45f,-.63f,.723f},{.45f,.63f,.723f},{-.45f,.63f,.723f},enamel);
    for (float s : {-1.f,1.f}) {
        inlay(g,{.519f,s*.47f,.48f},.21f,.068f,0x1d272a);
        g.box({.52f,s*.32f,.32f},{.04f,.038f,.57f},resin);
    }
    inlay(g,{.523f,-.13f,.21f},.16f,.035f,resin);
}

void returnBay(Tile& out,Geo g,int lod) {
    // A retired insulated van door hangs by its original hinges on the return rack.
    constexpr Mat zinc=steel(0x94a3a1,.43f);
    g.fixture({1.2f,5.3f},3.3f);
    g.box({0,0,-.11f},{2.8f,5.63f,.5f},saltStone);
    for (float s : {-1.f,1.f}) g.box({-.56f,2.54f*s,1.68f},{.19f,.2f,3.24f},steel(0xd5a133));
    g.box({-.55f,0,3.13f},{.29f,5.25f,.32f},casting);
    hood(out,g,{-.41f,0,3.27f},5.3f,lod);
    Geo door=g.local({-.35f,1.36f,1.65f});
    door.box({0,0,0},{.2f,2.2f,2.62f},zinc);
    inlay(door,{.107f,0,0},2.04f,2.45f,0x30383e);
    seatMark(door,{.116f,.03f,.22f},1.33f);
    imprint(door,{.12f,.03f,-.84f},"ONE SEAT",.31f);
    for (int column=0;column<2;++column)
        for (int i=0;i<3-column;++i)
            fishTub(g.local({.19f,-.58f-1.54f*column,.14f+.726f*i},.037f*(i-column)),lod);
    if (lod) return;
    door.tube({.19f,-.83f,-1.28f},{.19f,-.83f,1.28f},.04f,zinc,8);
    for (float z : {-1.03f,0.f,1.03f}) {
        door.box({.15f,1.01f,z},{.08f,.46f,.13f},zinc);
        door.box({.02f,1.18f,z},{.32f,.12f,.13f},zinc);
        door.tube({.18f,1.13f,z-.13f},{.18f,1.13f,z+.13f},.06f,casting,8);
        door.box({.17f,-.83f,z},{.17f,.2f,.096f},casting);
    }
    door.box({.23f,-.6f,-.55f},{.09f,.52f,.079f},zinc);
    for (int i=0;i<4;++i)
        inlay(door,{.123f,.48f-i*.25f,-.32f+i*.033f},i%2?.13f:.22f,.021f,0x30383e);
    imprint(g,{-.396f,-1.14f,3.11f},"LANTERN RETURNS",.226f);
}

void tideRoll(Geo g,bool basin,int lod) {
    constexpr Mat paper=lit(0xffedcc,.61f);
    inlay(g,{0,0,0},2.46f,1.8f,paper);
    imprint(g,{.02f,0,.65f},basin?"BASIN":"SEA",.34f,enamel);
    if (lod) return;
    for (float z : {-.9f,.9f})
        g.tube({0,-1.24f,z},{0,1.24f,z},.078f,steel(0xcdd3c9),8);
    for (int i=-4;i<=4;++i)
        inlay(g,{.007f,.24f*i,-.13f},i==0?.028f:.01f,1.04f,i==0?0x884d3a:0xb3b2a1);
    for (int j=-2;j<=2;++j) inlay(g,{.01f,0,.2f*j-.13f},2.29f,.009f,0xb3b2a1);
    // The two pens diverge at the release. Identical paper and timing marks
    // make the direction of the water legible without an atlas caption.
    constexpr float trace[]={-.32f,-.24f,-.26f,-.15f,-.1f,.04f,.06f,.12f,.05f,.09f,.16f,.18f,.26f};
    auto pen=[&](int i) {
        float v=trace[i];
        if (!basin && i>6) v-=.122f*(i-6);
        return V3{.024f,(6-i)*.18f,v};
    };
    for (int i=0;i<12;++i) {
        V3 a=pen(i),b=pen(i+1);
        g.quad(a-Up*.023f,a+Up*.023f,b+Up*.023f,b-Up*.023f,basin?0xa43e25:0x174663);
    }
    imprint(g,{.02f,0,-.734f},"00:29",.175f,enamel);
}

void archive(Tile& out,Geo g,int lod) {
    constexpr Mat celadon=steel(0x89bcb7,.44f);
    for (float y : {-1.88f,1.88f}) {
        g.box({0,y,.35f},{.41f,.56f,1.4f},casting);
        g.box({0,y,-.08f},{1.23f,.99f,.56f},saltStone);
    }
    g.fixture({.71f,5.9f},3.6f); // Down to the ground, so nothing slips under it.
    g.box({0,0,2.14f},{.71f,5.9f,2.91f},celadon);
    inlay(g,{.36f,0,2.14f},5.67f,2.71f,enamel);
    hood(out,g,{.35f,0,3.64f},6,lod);
    imprint(g,{.37f,0,3.1f},"TIDE ARCHIVE",.46f);
    for (float s : {-1.f,1.f})
        tideRoll(g.local({.38f,s*1.38f,1.87f}),s<0,lod);
    if (!lod) {
        for (float s : {-1.f,1.f}) {
            g.box({.415f,s*2.71f,1.87f},{.17f,.094f,2.02f},celadon);
            g.tube({.36f,s*2.58f,3.1f},{.42f,s*2.58f,3.1f},.095f,oldBrass,8);
        }
        imprint(g,{.38f,0,.852f},"17 OCT 2068",.129f);
    }
}

void tallySlip(Geo g) {
    constexpr Mat pulp=lit(0xffdda5,.54f);
    constexpr Mat stain{0xb88b56,.82f,0,.24f};
    inlay(g,{0,0,0},.88f,1.21f,pulp);
    for (int i=0;i<8;++i) {
        float y=.11f*i-.44f;
        float a=-.41f+.04f*std::sin(i*2.f),b=-.41f+.04f*std::sin(i*2.f+2);
        g.quad({.005f,y,-.605f},{.005f,y+.11f,-.605f},{.005f,y+.11f,b},{.005f,y,a},stain);
        g.tri({0,y,-.604f},{0,y+.055f,-.639f},{0,y+.11f,-.604f},stain);
    }
    imprint(g,{.014f,0,.39f},"LAUNDRY",.137f,enamel);
    imprint(g,{.014f,0,.08f},"814",.37f,enamel);
    // Two complete groups and four strokes on the final ticket.
    for (int group=0;group<3;++group) {
        float y=.335f-.25f*group;
        for (int i=0;i<4;++i)
            inlay(g,{.014f,y-.052f*i,-.26f},.017f,.16f,enamel);
        if (group!=2) g.quad({.019f,y+.014f,-.345f},{.019f,y+.03f,-.335f},
                            {.019f,y-.177f,-.174f},{.019f,y-.193f,-.184f},enamel);
    }
    g.box({.02f,0,.58f},{.09f,.27f,.113f},oldBrass);
    g.torus({.04f,0,.68f},streetward,.081f,.015f,casting,10,4);
    g.tube({-.05f,0,.72f},{.09f,0,.72f},.036f,oldBrass,8);
}

void refugeLocker(Tile& out,Geo g,int lod) {
    constexpr Mat blueDoor=steel(0x425887,.44f);
    g.box({0,0,-.08f},{1.36f,3.11f,.54f},saltStone);
    solidBox(g,{0,0,1.62f},{.99f,2.83f,2.86f},casting);
    g.box({.52f,.6f,1.62f},{.12f,1.48f,2.72f},blueDoor);
    hood(out,g,{.47f,0,3.11f},3.01f,lod);
    imprint(g,{.59f,.6f,2.26f},"814",.72f);
    inlay(g,{.51f,-.78f,1.62f},1.09f,2.68f,enamel);
    if (lod) return;
    g.box({.62f,.6f,1.49f},{.115f,1.06f,.23f},oldBrass);
    inlay(g,{.687f,.6f,1.49f},.89f,.09f,0x101315);
    imprint(g,{.594f,.6f,1.19f},"PAPER ONLY",.166f);
    for (float z : {.53f,.62f,.71f,2.76f,2.85f})
        inlay(g,{.59f,.6f,z},.98f,.035f,enamel);
    for (float z : {.73f,2.54f}) g.tube({.56f,1.33f,z-.12f},{.56f,1.33f,z+.12f},.055f,oldBrass,7);
    imprint(g,{.52f,-.78f,2.62f},"ARRIVALS",.19f);
    imprint(g,{.52f,-.78f,.67f},"17 OCT 2068",.138f);
    tallySlip(g.local({.545f,-.78f,1.64f},0,0,.057f));
}

void fieldLamps(Tile& out,Geo g,int lod) {
    // Four lamps off the fuel trucks, on the frame the night crew welded for them. They look across the runways.
    g.fixture({.5f,4.1f},2.3f,{-1.1f,0,0});
    g.box({-1.1f,0,.02f},{1.1f,4.4f,.5f},saltStone);
    inlay(g,{-.545f,0,.13f},2.9f,.2f,enamel);
    imprint(g,{-.535f,0,.14f},"NIGHT CREW  17 OCT 2068",.13f);
    for (float side : {-1.f,1.f}) {
        g.beam({-1.1f,1.9f*side,.2f},{-1.1f,1.9f*side,2.25f},.12f,.12f,casting);
        g.beam({-.7f,1.9f*side,.25f},{-1.1f,1.9f*side,1.4f},.08f,.08f,casting);
    }
    for (float z : {1.45f,2.25f}) g.tube({-1.1f,-2.05f,z},{-1.1f,2.05f,z},.055f,casting,lod ? 5 : 8);
    const int n=lod ? 9 : 18;
    for (int i=0;i<4;++i) {
        Geo lamp=g.local({-1.1f,(i-1.5f)*1.02f,1.86f},Pi+.05f*(i-1.5f));
        lamp.cone({-.26f,0,0},{.16f,0,0},.16f,.4f,i==2 ? oldBrass : casting,n);
        lamp.tube({.16f,0,0},{.24f,0,0},.41f,oldBrass,n);
        lamp.tube({.24f,0,0},{.27f,0,0},.36f,lit(0xffe9c4,2.8f),n);
        if (!lod) for (int k=-3;k<=3;++k) {
            const float y=.1f*k;
            inlay(lamp,{.274f,y,0},.014f,2*std::sqrt(.34f*.34f-y*y),milkGlass);
        }
    }
    seatMark(g,{-1.04f,-1.53f,1.18f},.3f);
    if (!lod) out.lights.push_back({g.frame.point({-1.7f,0,1.86f}),0xffe5bd,14,1250,-g.frame.x,30});
}

void tugTire(Tile& out,Geo g,int lod) {
    // One wheel off a yard tug, cast in at the tread, with the pegs of the first lap behind it.
    g.fixture({.5f,2},2.4f);
    solidBox(g,{0,0,.1f},{1.5f,3.4f,.7f},saltStone);
    inlay(g,{.755f,0,.2f},2.7f,.34f,enamel);
    imprint(g,{.765f,0,.21f},"FIRST LAP  2071",.19f);
    Geo tire=g.local({0,0,1.42f},0,-.12f);
    const int sides=lod ? 14 : 30;
    tire.torus({},streetward,.76f,.25f,rubber(0x1b1d21),sides,lod ? 5 : 9);
    tire.tube({-.17f,0,0},{.17f,0,0},.56f,oldBrass,sides);
    tire.tube({.17f,0,0},{.23f,0,0},.24f,casting,lod ? 8 : 16);
    for (float side : {-1.f,1.f}) {
        g.tube({-.35f,1.35f*side,.4f},{-.35f,1.35f*side,1.9f},.045f,casting,lod ? 5 : 8);
        g.tube({-.35f,1.35f*side,1.55f},{-.35f,1.35f*side,1.9f},.055f,milkGlass,lod ? 5 : 8);
    }
    if (lod) return;
    for (int i=0;i<24;++i) {
        // Chevron lugs around the tread.
        const V2 a=dir(Tau*i/24)*.985f,b=dir(Tau*(i+.35f)/24)*.985f;
        for (float side : {-1.f,1.f}) tire.beam({.02f*side,a.x,a.y},{.19f*side,b.x,b.y},.05f,.05f,rubber(0x22252a));
    }
    for (int i=0;i<8;++i) {
        const V2 p=dir(Tau*i/8)*.38f;
        tire.tube({.17f,p.x,p.y},{.21f,p.x,p.y},.045f,casting,6);
    }
    seatMark(g,{.76f,1.42f,.2f},.24f);
    out.lights.push_back({g.frame.point({1.6f,0,.35f}),0xffe0ab,7,700,unit(V3{g.frame.point({0,0,1.5f})-g.frame.point({1.6f,0,.35f})}),40});
}

void bronzeLamp(Tile& out,Geo g,const City& city,int lod) {
    // The base is beyond the guardrail. The paint is on the raised lookout walk.
    constexpr Mat bronze=steel(0xaa7445,.36f);
    g.fixture({1.48f,2.65f},3.3f);
    g.box({0,0,.02f},{1.48f,2.65f,2.08f},saltStone);
    g.box({0,0,1.39f},{1.26f,2.43f,.71f},bronze);
    inlay(g,{.64f,0,1.39f},2.35f,.63f,enamel);
    imprint(g,{.656f,0,1.4f},"IONA VENN",.36f);
    g.tube({0,0,1.74f},{0,0,2.37f},.235f,bronze,lod?8:16);
    float bearing=heading(city.garage.p.xy()-g.frame.origin.xy());
    Geo lamp=g.local({0,0,2.61f},bearing+Pi*.5f,-.046f);
    int n=lod?10:22;
    lamp.cone({-.63f,0,0},{.29f,0,0},.26f,.68f,bronze,n);
    lamp.tube({.29f,0,0},{.48f,0,0},.69f,oldBrass,n);
    lamp.tube({.48f,0,0},{.53f,0,0},.61f,lit(0xffdfac,3.2f),n);
    seatMark(lamp.local({-.64f,0,0},Pi),{},.31f);
    if (lod) return;
    lamp.torus({.53f,0,0},streetward,.628f,.049f,bronze,n,6);
    for (int i=-5;i<=5;++i) {
        float y=.106f*i,z=std::sqrt(.59f*.59f-y*y);
        inlay(lamp,{.534f,y,0},.015f,2*z,milkGlass);
    }
    for (float side : {-1.f,1.f}) {
        lamp.beam({0,0,-.68f},{0,.59f*side,-.51f},.098f,.11f,bronze);
        lamp.beam({0,.59f*side,-.51f},{0,.59f*side,0},.098f,.11f,bronze);
        lamp.tube({0,.46f*side,0},{0,.69f*side,0},.117f,oldBrass,8);
    }
    out.lights.push_back({lamp.frame.point({.6f,0,0}),0xffe0ab,14,1150,lamp.frame.x,25});
    for (int i=-6;i<=6;++i) {
        float y=2.47f*i;
        g.quad({2.18f,y-.4f,.025f},{2.92f,y-.4f,.025f},{2.92f,y-.26f,.025f},
               {2.18f,y-.26f,.025f},seatPaint);
        g.quad({2.18f,y-.26f,.025f},{2.32f,y-.26f,.025f},{2.32f,y+.34f,.025f},
               {2.18f,y+.34f,.025f},seatPaint);
    }
}

} // namespace

std::span<const StorySite> stories() {return sites;}

void storyGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    if (detail>=2) return;
    constexpr float south=Pi*.5f;
    for (const StorySite& site : stories()) {
        if (cellCoord(site.p.x)!=cell.x || cellCoord(site.p.y)!=cell.y) continue;
        Geo g{out.mesh,pose(site.p,0)};
        switch (site.zone) {
        case Zone::Crown: reserveTanks(out,g.local({},south),detail); break;
        case Zone::Lantern: floodBoard(out,g.local({},south),detail); break;
        case Zone::WestQuay: carSlip(out,g.local({},south),detail); break;
        case Zone::Breakwater: releaseGear(out,g.local({},-south),detail); break;
        case Zone::Kiln: returnBay(out,g.local({},-south),detail); break;
        case Zone::Helix: archive(out,g.local({},south),detail); break;
        case Zone::Northline: refugeLocker(out,g,detail); break;
        case Zone::Skyport: fieldLamps(out,g.local({},south),detail); break;
        case Zone::Speedway: tugTire(out,g.local({},-south),detail); break;
        case Zone::Highbank: bronzeLamp(out,g.local({},-south),city,detail); break;
        }
    }
}

} // namespace night

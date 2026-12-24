#include "NSMesh.h"

namespace night {
namespace {

constexpr float ShopTop=4.8f;
constexpr float Footing=-1.5f; // Parcels can straddle up to 1.25 m of fall.
constexpr Mat RoofFelt{0x383f49,.84f};
constexpr Mat Flashing=steel(0x73818a);
constexpr Mat Seal{0x20252a,.8f};
constexpr Surface OfficeTile=Surface::FacadeB;     // Facade011, 40 rows of occupied offices.
constexpr Surface ApartmentTile=Surface::FacadeA;  // Facade021A, 16 bays by 12 floors.

// A wall frame has its origin at the middle of its foot, with +X outside.
void cladding(Geo wall,float x,float y,float width,float low,float high,Mat finish,
              V2 repeat={1,1},V2 phase={}) {
    float a=y-width*.5f,b=y+width*.5f;
    wall.panel({x,a,low},{x,b,low},{x,b,high},{x,a,high},finish,
               phase+V2{0,repeat.y},phase+repeat,phase+V2{repeat.x,0},phase);
}

void roofDeck(Geo g,V2 size,float z,Mat finish=RoofFelt) {
    float x=size.x*.5f,y=size.y*.5f;
    g.quad({-x,-y,z},{x,-y,z},{x,y,z},{-x,y,z},finish,size/4);
}

template<class Draw>
void elevations(Geo g,V2 size,Draw draw) {
    for (int i=0;i<4;++i) {
        float angle=i*Pi*.5f;
        V2 extent=(i%2) ? V2{size.y,size.x} : size;
        draw(g.local({dir(angle)*(extent.x*.5f),0},angle),extent.y,i);
    }
}

void walls(Geo g,V2 size,float low,float high,Mat finish) {
    elevations(g,size,[&](Geo wall,float width,int) {
        cladding(wall,0,0,width,low,high,finish,{width/4,(high-low)/4});
    });
}

// Miter the ledge corners so neither the soffits nor the coping overlap.
void ledge(Geo g,V2 size,float depth,float low,float high,Mat fascia,Mat soffit,int detail) {
    elevations(g,size,[&](Geo wall,float width,int) {
        float a=width*.5f,b=a+depth;
        cladding(wall,depth,0,2*b,low,high,fascia);
        if (detail>0) return;
        wall.quad({0,-a,high},{depth,-b,high},{depth,b,high},{0,a,high},fascia);
        wall.quad({0,a,low},{depth,b,low},{depth,-b,low},{0,-a,low},soffit);
    });
}

// Three exposed sides on a pilaster, lintel or slab fixed to the wall.
void projection(Geo wall,float y,float width,float depth,float low,float high,Mat finish,
                bool ends=true) {
    float a=y-width*.5f,b=y+width*.5f;
    cladding(wall,depth,y,width,low,high,finish);
    wall.quad({0,a,low},{depth,a,low},{depth,a,high},{0,a,high},finish);
    wall.quad({depth,b,low},{0,b,low},{0,b,high},{depth,b,high},finish);
    if (!ends) return;
    wall.quad({0,a,high},{depth,a,high},{depth,b,high},{0,b,high},finish);
    wall.quad({0,b,low},{depth,b,low},{depth,a,low},{0,a,low},finish);
}

void glazedWall(Geo wall,float width,float low,float high,int floors,Mat finish,
                std::uint32_t seed,bool mergeBase) {
    // Extend the tile below the sill at distance without sliding the upper windows.
    float bottom=mergeBase ? Footing : low;
    float rows=floors*(high-bottom)/(high-low);
    Rng rooms{mixBits(seed)};
    bool office=finish.surface==OfficeTile;
    int columns=office ? 40 : 16,levels=office ? 40 : 12;
    V2 phase{float(rooms.index(columns))/columns,float(rooms.index(levels))/levels};
    V2 repeat{std::round(width/3)/columns,rows/levels};
    cladding(wall,0,0,width,bottom,high,finish,repeat,phase);
}

void windowStoreys(Geo g,V2 size,float low,float high,int floors,Mat finish,
                   std::uint32_t seed,bool mergeBase=false) {
    elevations(g,size,[&](Geo wall,float width,int side) {
        glazedWall(wall,width,low,high,floors,finish,seed+side,mergeBase);
    });
}

void roofPlant(Geo roof,V2 size,float rise,Mat casing,int detail) {
    walls(roof,size,0,rise,casing);
    roofDeck(roof,size,rise,Flashing);
    if (detail>0) return;
    Geo face=roof.local({size.x*.5f,0,0});
    cladding(face,.03f,0,size.y*.84f,.24f,rise-.2f,Seal);
    for (float z=.36f;z<rise-.24f;z+=.24f)
        cladding(face,.07f,0,size.y*.84f,z,z+.075f,Flashing);
    for (float sign : {-1.f,1.f}) {
        V3 vent{0,sign*size.y*.24f,rise};
        float radius=std::min(size.x*.33f,size.y*.18f);
        roof.tube(vent,vent+Up*.21f,radius,Flashing,8,false);
        roof.tube(vent+Up*.17f,vent+Up*.18f,radius*.93f,Seal,8);
    }
}

void serviceDoor(Geo wall,float y,float width,float height,Mat finish) {
    float half=width*.5f;
    cladding(wall,.035f,y,width,-.18f,height,finish);
    for (float side : {-1.f,1.f}) {
        projection(wall,y+side*half,.22f,.24f,-.2f,height,Seal);
        projection(wall,y+side*(half+.36f),.32f,.28f,.22f,.95f,rubber());
    }
    projection(wall,y,width+.3f,.43f,height,height+.23f,Flashing);
    cladding(wall,.45f,y,width*.36f,height+.07f,height+.16f,lit(0xffdbab,3));
    for (float z=.36f;z<height;z+=.36f)
        cladding(wall,.058f,y,width-.2f,z,z+.035f,Seal);
}

// The deep podiums leave a court between the street wing and the office shaft.
void exchangeCourt(Geo g,V2 size,float z,Mat stone,Mat windows,std::uint32_t seed) {
    Geo court=g.local({12,0,0});
    roofDeck(g.local({-size.x*.25f+1.5f,0,0}),{size.x*.5f+3,size.y},z);
    roofDeck(g.local({size.x*.25f+10.5f,0,0}),{size.x*.5f-21,size.y},z);
    float wing=size.y*.5f-12;
    for (float side : {-1.f,1.f})
        roofDeck(court.local({0,side*(12+wing*.5f),0}),{18,wing},z);
    elevations(court,{18,24},[&](Geo outer,float width,int i) {
        Geo inner=outer.local(V3{},Pi);
        cladding(inner,0,0,width,0,ShopTop,stone);
        glazedWall(inner,width,ShopTop,z,2,windows,seed+i,false);
    });
    roofDeck(court,{18,24},.12f,stone);
}

void offices(Geo g,const Lot& lot,int detail) {
    V2 size=lot.size;
    float h=lot.height;
    Rng mass{mixBits(lot.seed^0x1837ac1u)};
    bool court=size.x>=54 && size.y>=72 && h>=30;
    bool hotel=mass.index(3)==0;
    float podium=h>=22 ? 15 : h>=14 ? 9 : ShopTop;
    Mat stone{mass.index(2) ? 0x858990u : 0x5c6975u,.52f,.16f};
    Mat silver=steel(0xaab6c1,.29f);
    Mat windows{hotel ? 0xffe3c6u : 0xc5dfefu,.19f,.36f,2.6f,OfficeTile};
    if (detail<2 || podium==ShopTop) walls(g,size,Footing,ShopTop,stone);
    if (podium>ShopTop)
        windowStoreys(g,size,ShopTop,podium,podium>10 ? 2 : 1,windows,lot.seed,detail==2);
    if (court && detail<2) exchangeCourt(g,size,podium,stone,windows,lot.seed);
    else roofDeck(g,size,podium);

    float hand=mass.index(2) ? 1.f : -1.f;
    V2 shaft=court ? V2{24,48} : size-V2{9,6+3.f*mass.index(3)};
    V2 shift=court ? V2{-9,0} : V2{-1.5f,hand*(size.y-shaft.y)*.25f};
    Geo tower=g.local({shift,0});
    int floors=std::max(1,int(std::round((h-podium)/3.9f)));
    windowStoreys(tower,shaft,podium,h,floors,windows,mixBits(lot.seed));
    roofDeck(tower,shaft,h);
    V2 plant{shaft.x*.48f,shaft.y*mass.range(.34f,.64f)};
    Geo top=tower.local({-shaft.x*.14f,-hand*shaft.y*.12f,h});
    roofPlant(top,plant,std::min(4.6f,h*.13f),steel(0x536571),detail);
    if (detail==2) return;

    ledge(g,size,.14f,ShopTop,ShopTop+.52f,silver,stone,detail);
    ledge(tower,shaft,.08f,h-.85f,h,silver,stone,detail);
    elevations(tower,shaft,[&](Geo wall,float width,int side) {
        float spine=hand*(width*.5f-1.65f);
        projection(wall,spine,2.4f,.32f,podium,h,stone);
        if (detail>0) return;
        int bays=int(std::round(width/3));
        for (int i=1;i<bays;++i) {
            float y=width*(float(i)/bays-.5f);
            if (std::abs(y-spine)<1.3f) continue;
            projection(wall,y,.16f,.24f,podium,h,silver,false);
        }
        for (int i=1;i<floors;++i) {
            float z=lerp(podium,h,float(i)/floors);
            if (i%9==0) cladding(wall,.29f,0,width,z-.65f,z+.35f,steel(0x374859));
            if ((i+side)%3==0)
                cladding(wall,.36f,spine,.54f,z+.33f,z+.6f,lit(0xffd59e,1.9f));
        }
    });
    Geo street=g.local({size.x*.5f,0,0});
    if (podium>ShopTop)
        projection(street,0,size.y,.54f,podium-.52f,podium,silver);
    cladding(street,.17f,0,size.y*.88f,ShopTop+.06f,ShopTop+.18f,lit(0xffc37a,1.7f));
    if (detail>0) return;
    int columns=int(size.y/9);
    if (podium>ShopTop) {
        for (int i=0;i<=columns;++i) {
            float y=(size.y-1)*(float(i)/columns-.5f);
            projection(street,y,.76f,.37f,ShopTop,podium,stone);
        }
    }
    for (float side : {-1.f,1.f}) {
        Geo flank=g.local({0,side*size.y*.5f,0},side*Pi*.5f);
        cladding(flank,.04f,0,size.x-2,.58f,4.32f,glass(0x263949));
        for (float y=1-size.x*.5f;y<=size.x*.5f-1;y+=3)
            projection(flank,y,.16f,.28f,.45f,ShopTop,silver,false);
        cladding(flank,.08f,0,size.x-2,3.83f,4.01f,lit(0xffcf93,1.12f));
    }
    serviceDoor(g.local({-size.x*.5f,0,0},Pi),-size.y*.21f,6,4.1f,steel(0x56616c));
}

void balconyStack(Geo wall,float y,float width,float low,float pitch,int count,
                  Mat trim,int detail) {
    for (int floor=0;floor<count;++floor) {
        float sill=low+floor*pitch;
        if (detail==1) {
            cladding(wall,.28f,y,width,sill,sill+.46f,trim);
            continue;
        }
        projection(wall,y,width,1.12f,sill,sill+.17f,Mat{0x9c9587});
        projection(wall,y,width-.08f,1.06f,sill+.2f,sill+.94f,glass(0x344854),false);
        projection(wall,y,width,1.1f,sill+.94f,sill+1.01f,trim);
        for (float end : {-1.f,1.f}) {
            float post=y+end*(width*.5f-.065f);
            cladding(wall,1.09f,post,.09f,sill+.17f,sill+.94f,trim);
        }
        cladding(wall,1.09f,y,.07f,sill+.17f,sill+.94f,trim);
    }
    if (detail==0) {
        for (float side : {-1.f,1.f})
            projection(wall,y+side*(width*.5f-.08f),.16f,1.08f,low,low+pitch*count,trim);
    }
}

void occupiedRooms(Geo g,V2 size,float low,float pitch,int floors,std::uint32_t seed,int detail) {
    elevations(g,size,[&](Geo wall,float width,int side) {
        int bays=int(std::round(width/3));
        for (int i=0;i<floors;++i) {
            Rng rng{mixBits(seed^std::uint32_t(71*side+i))};
            if (rng.index(6)>=bays || rng.index(4)==0) continue;
            float y=(rng.index(bays)+.5f)*3-width*.5f;
            float z=low+pitch*i;
            float sill=z+.17f*pitch,head=z+rng.range(.56f,.87f)*pitch;
            RGB tintColor=rng.index(5) ? 0xffd29c : 0xdaebff;
            Mat light=lit(tintColor,rng.range(.88f,2.4f));
            cladding(wall,.03f,y,1.54f,sill,head,light);
            if (detail>0) continue;
            cladding(wall,.054f,y,.085f,sill,head,Seal);
            cladding(wall,.053f,y,1.6f,head,head+.08f,Flashing);
            if (rng.index(2))
                cladding(wall,.051f,y+.43f,.64f,sill,head,lit(light.color,light.glow*.41f));
        }
    });
}

void housing(Geo g,const Lot& lot,int detail) {
    bool market=lot.zone==Zone::Lantern;
    bool ridge=lot.zone==Zone::Highbank;
    Rng rng{mixBits(lot.seed^0x431bd07u)};
    V2 size=lot.size;
    float h=lot.height;
    RGB brick=market ? 0x995b48 : ridge ? 0x949681 : 0xba946e;
    Mat masonry{tint(brick,rng.range(.68f,1.14f)),.87f,0,0,Surface::Concrete};
    Mat trim=market ? lacquer(0xad3932) : ridge ? Mat{0x93849b} : steel(0x425887);
    Mat rooms{mixColor(0xffe0af,0xd0d2cf,rng.value()),.44f,.07f,.07f,ApartmentTile};
    // Preserve some of the lit area when individual blinds become subpixel.
    if (detail==2) rooms.glow=.36f;
    float hand=rng.index(2) ? 1.f : -1.f;
    int floors=std::max(1,int(std::round((h-ShopTop)/3.3f)));
    float pitch=(h-ShopTop)/floors;
    bool terrace=!market && floors>1;
    float eaves=terrace ? h-pitch : h;
    V2 upper=terrace ? size-V2{3,3} : size;
    Geo attic=g.local(terrace ? V3{-1.5f,hand*1.5f,0} : V3{});
    if (detail<2) walls(g,size,Footing,ShopTop,masonry);
    windowStoreys(g,size,ShopTop,eaves,floors-int(terrace),rooms,lot.seed,detail==2);
    roofDeck(g,size,eaves);
    if (terrace) {
        windowStoreys(attic,upper,eaves,h,1,rooms,mixBits(lot.seed));
        roofDeck(attic,upper,h);
    }
    Geo head=attic.local({-upper.x*.21f,-hand*upper.y*.18f,h});
    roofPlant(head,{3.4f,std::min(upper.y*.52f,5.6f)},market ? 1.65f : 2.3f,masonry,detail);
    if (detail==2) return;

    occupiedRooms(g,size,ShopTop,pitch,floors-int(terrace),lot.seed,detail);
    if (terrace) occupiedRooms(attic,upper,eaves,pitch,1,mixBits(lot.seed),detail);
    Geo street=g.local({size.x*.5f,0,0});
    Geo alley=g.local({-size.x*.5f,0,0},Pi);
    float stair=hand*(size.y*.5f-1.5f);
    projection(street,stair,2.58f,.35f,ShopTop,eaves,masonry);
    projection(street,0,size.y,.47f,eaves-.28f,eaves,trim);
    float width=market ? size.y-3.34f : std::min(6.f,size.y*.42f);
    float offset=market ? -hand*1.5f : -hand*(size.y*.5f-width*.5f-.45f);
    if (pitch>=2.3f)
        balconyStack(street,offset,width,ShopTop,pitch,floors-int(terrace),trim,detail);
    if (terrace)
        projection(street,0,size.y-.4f,.11f,eaves,eaves+.87f,glass(0x566171),false);
    if (!market && pitch>=2.3f)
        balconyStack(alley,-hand*(size.y*.5f-3.6f),5.4f,ShopTop,pitch,floors,trim,detail);
    for (int i=0;i<floors-int(terrace);++i) {
        float z=ShopTop+pitch*i;
        Mat pane=i%3==1 ? glass() : lit(0xffcf94,1.14f);
        cladding(street,.38f,stair,.86f,z+pitch*.3f,z+pitch*.76f,pane);
        if (detail>0) continue;
        cladding(street,.41f,stair,.9f,z+pitch*.6f,z+pitch*.6f+.075f,trim);
        projection(street,stair,1.1f,.55f,z+pitch*.27f,z+pitch*.3f,trim);
        if (market)
            for (float side : {-1.f,1.f})
                projection(street,stair+side*.67f,.37f,.43f,z+pitch*.3f,z+pitch*.76f,trim);
    }
    if (detail>0) return;
    for (float side : {-1.f,1.f}) {
        Geo party=g.local({0,side*size.y*.5f,0},side*Pi*.5f);
        for (float end : {-1.f,1.f})
            projection(party,end*(size.x*.5f-.63f),1.2f,.16f,.04f,eaves,masonry);
        projection(party,0,size.x,.18f,ShopTop-.24f,ShopTop,trim);
        if (market) {
            projection(party,side*size.x*.19f,size.x*.48f,.1f,ShopTop,h,masonry);
            // The 2068 high water line survives on the old market brick.
            cladding(party,.18f,0,size.x,1.78f,1.9f,0x386989);
            cladding(alley,.05f,side*(size.y*.25f+.46f),size.y*.5f-.92f,1.78f,1.9f,0x386989);
        }
    }
    ledge(attic,upper,.08f,h-.23f,h,Flashing,trim,detail);
    serviceDoor(alley,0,market ? 1.55f : 3.4f,2.86f,steel(0x575c60));
    if (market) {
        float y=hand*(size.y*.5f-.62f);
        alley.tube({.28f,y,2.3f},{.28f,y,h+1.8f},.23f,Flashing,8);
        alley.cone({.28f,y,h+1.79f},{.28f,y,h+2.1f},.44f,.08f,Seal,8);
        for (int i=0;i<floors;++i)
            projection(alley,y,.6f,.36f,ShopTop+i*pitch,ShopTop+i*pitch+.13f,Seal);
    } else {
        projection(alley,0,4,.83f,2.97f,3.16f,trim);
        for (int i=0;i<floors;++i)
            cladding(alley,.07f,-hand*(size.y*.5f-1.6f),1.3f,
                     ShopTop+(i+.32f)*pitch,ShopTop+(i+.73f)*pitch,lit(0xffdbac,1.6f));
    }
}

void laboratories(Geo g,const Lot& lot,int detail) {
    Rng rng{mixBits(lot.seed^0xe6db23u)};
    float h=lot.height, hand=rng.index(2) ? 1.f : -1.f;
    V2 size=lot.size;
    Mat ceramic{tint(0xd6deda,rng.range(.76f,1.04f)),.41f,.12f};
    Mat glazing{0xaed8d7,.17f,.38f,2.4f,OfficeTile};
    int floors=int(std::round(h/4.2f));
    int topFloors=rng.index(2)+1;
    float step=h-4.2f*topFloors;
    V2 upper=size-V2{6,9};
    Geo penthouse=g.local({-1.5f,hand*3,0});
    if (detail<2) walls(g,size,Footing,ShopTop,ceramic);
    windowStoreys(g,size,ShopTop,step,floors-topFloors-1,glazing,lot.seed,detail==2);
    roofDeck(g,size,step);
    windowStoreys(penthouse,upper,step,h,topFloors,glazing,mixBits(lot.seed));
    roofDeck(penthouse,upper,h);
    Geo stack=penthouse.local({-upper.x*.22f,hand*(upper.y*.5f-3.6f),h});
    roofPlant(stack,{upper.x*.42f,5.4f},3.4f,ceramic,detail);
    if (detail==2) return;

    for (int i=1;i<=floors;++i) {
        bool top=i>floors-topFloors;
        float z=i==1 ? ShopTop+.98f : 4.2f*i;
        Geo slab=top ? penthouse : g;
        V2 floorSize=top ? upper : size;
        ledge(slab,floorSize,.42f,z-.98f,z,ceramic,steel(0x89bcb7),detail);
        if (detail>0) continue;
        elevations(slab,floorSize,[&](Geo wall,float width,int) {
            if (i==floors-topFloors || i==floors)
                for (float y=3-width*.5f;y<width*.5f;y+=6)
                    projection(wall,y,.13f,.18f,top ? step : ShopTop+.98f,z-.98f,Flashing,false);
        });
    }
    Geo street=g.local({size.x*.5f,0,0});
    projection(street,hand*(size.y*.5f-4.6f),5.8f,.66f,ShopTop,step,ceramic);
    projection(street,0,7.6f,1.1f,8.06f,8.38f,steel(0x89bcb7));
    cladding(street,1.13f,0,6.2f,8.12f,8.22f,lit(0x89bcb7,1.8f));
    if (detail>0) return;
    for (int i=0;i<3;++i) {
        float x=(i-1)*1.82f;
        stack.tube({x,0,3.38f},{x,0,4.7f},.38f,Flashing,8,false);
        stack.cone({x,0,4.68f},{x,0,5.05f},.42f,.29f,Seal,8);
    }
    serviceDoor(g.local({-size.x*.5f,0,0},Pi),0,4.2f,3.7f,Flashing);
}

// Each deck leaves the same opening at the back for a stacked series of ramps.
void rampDeck(Geo g,V2 size,float z,float pitch) {
    float x=size.x*.5f,y=size.y*.5f;
    float a=-x+2.5f,b=a+5.6f,run=std::min(23.f,size.y-8);
    auto panel=[&](float left,float right,float start,float end) {
        V3 p{left,start,z},q{right,start,z},r{right,end,z},s{left,end,z};
        g.quad(p,q,r,s,RoofFelt);
        V3 drop=Up*.48f;
        g.quad(s-drop,r-drop,q-drop,p-drop,Seal);
    };
    panel(-x,a,-y,y);
    panel(b,x,-y,y);
    panel(a,b,-y,-run*.5f);
    panel(a,b,run*.5f,y);
    V3 start{(a+b)*.5f,-run*.5f,z-pitch-.13f};
    V3 end{start.x,run*.5f,z-.13f};
    g.beam(start,end,b-a,.26f,Mat{0x85888a});
    for (float edge : {a,b})
        g.beam({edge,start.y,z-pitch+.23f},{edge,end.y,z+.23f},.15f,.46f,Flashing);
}

// Open parking floors sit behind the edge beams. The stair enclosure continues
// above the last slab so that the same warm core reads through the long views.
void parking(Geo g,const Lot& lot,int detail) {
    V2 size=lot.size;
    float h=lot.height;
    Rng rng{mixBits(lot.seed^0xda4310u)};
    Mat concrete{tint(0x91989a,rng.range(.78f,1.08f)),.75f,0,0,Surface::Concrete};
    Mat blue=steel(0x567f92);
    int count=std::max(1,int(std::round(h/3.6f))-1);
    float pitch=(h-ShopTop)/count;
    float stair=(rng.index(2) ? 1 : -1)*(size.y*.5f-3.8f);
    Geo core=g.local({size.x*.5f-3.5f,stair,0});
    float top=std::min(14.9f,h+2.45f);
    walls(core,{7.4f,5.6f},ShopTop,top,blue);
    roofDeck(core,{7.4f,5.6f},top,Flashing);
    Geo street=g.local({size.x*.5f,0,0});
    for (int i=0;i<count;++i) {
        float z=ShopTop+pitch*i;
        cladding(street,.24f,stair,2.35f,z+.56f,z+pitch-.39f,lit(0xffc981,1.16f));
        if (detail==0) {
            projection(street,stair,3.45f,.6f,z+.27f,z+.52f,Flashing);
            cladding(street,.27f,stair,.11f,z+.52f,z+pitch-.39f,blue);
        }
    }
    if (detail==2) {
        walls(g,size,Footing,h,Mat{0x434f5b});
        roofDeck(g,size,h);
        cladding(street,.05f,0,size.y,h-.6f,h,concrete);
        return;
    }
    walls(g,size,Footing,ShopTop,concrete);
    V2 slab=size+V2{.34f,.34f};
    roofDeck(g,slab,ShopTop);
    for (int i=0;i<count;++i) {
        float z=ShopTop+pitch*(i+1);
        walls(g,slab,z-.48f,z,concrete);
        if (detail>0) {
            roofDeck(g,slab,z);
            float x=slab.x*.5f,y=slab.y*.5f;
            g.quad({-x,y,z-.48f},{x,y,z-.48f},{x,-y,z-.48f},{-x,-y,z-.48f},Seal);
            continue;
        }
        rampDeck(g,slab,z,pitch);
        elevations(g,size,[&](Geo wall,float width,int side) {
            projection(wall,0,width,.14f,z-pitch,z-pitch+.68f,blue);
            int bays=std::max(2,int(width/8));
            for (int j=0;j<bays;++j) {
                float center=width*((j+.5f)/bays-.5f);
                if ((i+j+side)%4==0) continue;
                float base=z-.62f;
                Mat lens=lit(0xffe4bc,1.7f);
                cladding(wall,-1.08f,center,1.8f,base,z-.48f,lens);
                wall.quad({-1.3f,center+.9f,base},{-1.08f,center+.9f,base},
                          {-1.08f,center-.9f,base},{-1.3f,center-.9f,base},lens);
            }
        });
    }
    for (float side : {-1.f,1.f}) {
        int bays=detail==1 ? 1 : int(size.y/8);
        for (int j=0;j<=bays;++j) {
            float y=(size.y-1.1f)*(float(j)/bays-.5f);
            g.box({side*(size.x*.5f-.52f),y,(ShopTop+h)*.5f},{.72f,.72f,h-ShopTop},concrete);
        }
    }
    if (detail>0) return;
    for (float side : {-1.f,1.f}) {
        Geo end=g.local({0,side*(size.y*.5f-.52f),0},side*Pi*.5f);
        for (float y=8-size.x*.5f;y<size.x*.5f-2;y+=8)
            end.box({0,y,(ShopTop+h)*.5f},{.72f,.72f,h-ShopTop},concrete);
    }
    serviceDoor(g.local({-size.x*.5f,0,0},Pi),0,5.4f,3.9f,blue);
}

void workshops(Geo g,const Lot& lot,int detail) {
    bool cold=lot.zone==Zone::Kiln;
    Rng rng{mixBits(lot.seed^0x6732a9u)};
    V2 size=lot.size;
    float h=lot.height,half=size.x*.5f;
    int spans=cold ? (size.y>54 ? 2 : 1) : 1+rng.index(2);
    float width=size.y/spans;
    float rise=cold ? rng.range(1.2f,2.6f) : std::min(h-ShopTop-.55f,rng.range(1.35f,2.36f));
    float eaves=h-rise;
    float pitch=cold ? rng.range(.47f,.76f) : rng.range(.34f,.66f);
    Mat panel{tint(cold ? 0xd9ddda : 0x884d3a,rng.range(.72f,1.05f)),.53f,.38f};
    Mat trim=steel(cold ? 0x596776 : 0x553837);
    Mat roof=steel(cold ? 0x8798a5 : 0x4f575e,.51f);
    walls(g,size,Footing,eaves,panel);
    Geo street=g.local({half,0,0});
    Geo rear=g.local({-half,0,0},Pi);
    for (int i=0;i<spans;++i) {
        float a=width*i-size.y*.5f,b=a+width,ridge=a+width*pitch;
        g.tri({half,a,eaves},{half,b,eaves},{half,ridge,h},panel);
        g.tri({-half,b,eaves},{-half,a,eaves},{-half,ridge,h},panel);
        g.quad({-half,a,eaves},{half,a,eaves},{half,ridge,h},{-half,ridge,h},roof);
        g.quad({-half,ridge,h},{half,ridge,h},{half,b,eaves},{-half,b,eaves},roof);
        if (detail==2) continue;
        float bottom=eaves+.08f,head=eaves+rise*.58f;
        cladding(street,.06f,ridge,width*.24f,bottom,head,Seal);
        cladding(street,.085f,ridge,width*.22f,bottom+.07f,head-.04f,
                 rng.index(3) ? lit(cold ? 0xcce8ef : 0xffcc89,1.3f) : glass());
        if (detail>0) continue;
        for (float end : {a,b}) {
            street.beam({.1f,end,eaves},{.1f,ridge,h},.25f,.22f,trim);
            for (float x=3-half;x<half;x+=6) {
                float y0=std::min(end,ridge),y1=std::max(end,ridge);
                float z0=(end<ridge ? eaves : h)+.04f,z1=(end<ridge ? h : eaves)+.04f;
                g.quad({x,y0,z0},{x+.13f,y0,z0},{x+.13f,y1,z1},{x,y1,z1},Flashing);
            }
        }
        for (int j=-2;j<=2;++j)
            cladding(street,.11f,ridge+j*width*.04f,.09f,bottom,head,trim);
        g.box({0,ridge,h+.045f},{size.x,.45f,.16f},Flashing);
    }
    if (detail==2) return;
    ledge(g,size,.12f,eaves-.27f,eaves,trim,Flashing,detail);
    float rail=std::min(5.4f,eaves-.38f);
    projection(street,0,size.y,.48f,rail-.17f,rail,steel(cold ? 0xd5a133 : 0x643428));
    int docks=std::min(4,int(size.y/9));
    for (int i=0;i<docks;++i) {
        float y=(i+.5f-docks*.5f)*7.2f;
        if (detail==0) serviceDoor(rear,y,4.3f,4.1f,trim);
        else cladding(rear,.09f,y,4.5f,0,4.3f,Seal);
    }
    for (float sign : {-1.f,1.f}) {
        Geo side=g.local({0,sign*size.y*.5f,0},sign*Pi*.5f);
        cladding(side,.04f,0,size.x,.1f,1.14f,trim);
        float sill=eaves-1.85f;
        cladding(side,.055f,0,size.x-2,sill,sill+1.1f,glass(0x2c4051));
        for (float y=3-half;y<half-1;y+=6) {
            if (rng.index(4)==0)
                cladding(side,.085f,y,3.12f,sill+.12f,sill+.96f,lit(0xffe2bf,1.28f));
            if (detail==0) projection(side,y-2.8f,.18f,.21f,.05f,eaves,Flashing,false);
        }
        if (detail>0) continue;
        side.tube({.48f,1-half,.15f},{.48f,1-half,eaves},.12f,Flashing,7);
        projection(side,1-half,.68f,.56f,eaves-.4f,eaves,trim);
    }
    if (detail>0) return;
    for (float y=3-size.y*.5f;y<size.y*.5f;y+=3)
        cladding(street,.04f,y,.065f,ShopTop,eaves-.27f,trim);
    for (float y=4-size.y*.5f;y<size.y*.5f;y+=9) {
        projection(street,y,.34f,.57f,rail-.17f,rail+.23f,Seal);
        cladding(street,.6f,y,.28f,rail-.11f,rail+.04f,lit(0xffdfa7,2.6f));
    }
    if (cold) {
        for (float z : {5.1f,5.58f})
            rear.tube({.6f,-size.y*.46f,z},{.6f,size.y*.46f,z},.18f,Flashing,8);
        for (float y=2-size.y*.5f;y<size.y*.5f;y+=9)
            projection(rear,y,.16f,.88f,4.83f,5.85f,trim);
    }
}

} // namespace

void buildingGeometry(Tile& out,const Lot& lot,int detail) {
    if (lot.landmark!=Landmark::None) return;
    Geo g{out.mesh,pose(lot.base,lot.yaw)};
    switch (lot.zone) {
    case Zone::Crown: offices(g,lot,detail); break;
    case Zone::Lantern:
    case Zone::Northline:
    case Zone::Highbank: housing(g,lot,detail); break;
    case Zone::WestQuay: parking(g,lot,detail); break;
    case Zone::Breakwater:
    case Zone::Kiln: workshops(g,lot,detail); break;
    case Zone::Helix: laboratories(g,lot,detail); break;
    }
}
} // namespace night

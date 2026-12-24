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
    // A pair of office panes spans about 26 texels. Keep the mullion spacing
    // close to 1.2 m even on wide podiums and the narrowest roof terraces.
    V2 repeat{std::round(width/(office ? 2.4f : 3.f))/columns,rows/levels};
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

// Fully occupied stretches of the office tile, in pixel coordinates. These
// have different blinds, desks and partitions and never cross a floor seam.
void rentedBay(Geo wall,float x,float y,float width,float sill,float head,Mat glassFinish,int room) {
    constexpr V2 origins[]={{411,2},{520,79},{247,155},{97,411},{60,667},{349,770},{836,923},{439,1000}};
    V2 origin=origins[room%std::size(origins)];
    float span=std::min(98.f,width*9.1f);
    cladding(wall,x,y,width,sill,head,glassFinish,V2{span,22}/1024,origin/1024);
}

// Keep the shop mounting plane at the lot line. The other walls are recessed
// for the returns, stone reveals, lights and rain screens.
void lobby(Geo g,V2 size,Mat stone,RGB accent,std::uint32_t seed,int detail) {
    Geo base=g.local({.25f,0,0});
    V2 plan=size+V2{.5f,0};
    elevations(base,plan,[&](Geo wall,float width,int side) {
        if (side%2==0) {
            cladding(wall,0,0,width,Footing,ShopTop,stone,{width/3,2});
            if (side==2 && detail==0)
                serviceDoor(wall,-width*.2f,5.4f,3.98f,steel(0x56616c));
            return;
        }
        Rng bays{mixBits(seed+side)};
        int count=int(std::round(width/3));
        float pitch=width/count;
        cladding(wall,0,0,width,Footing,.61f,stone,{width/3,.7f});
        cladding(wall,0,0,width,3.76f,ShopTop,steel(0x526176));
        cladding(wall,.04f,0,width-.32f,4.12f,4.24f,lit(accent,5));
        for (int i=0;i<count;i+=3) {
            float bayWidth=std::min(count-i,3)*pitch;
            float center=(i*pitch-width*.5f)+bayWidth*.5f;
            if (bays.index(5)==0) {
                cladding(wall,0,center,bayWidth,.61f,3.76f,glass(0x273f55));
                continue;
            }
            Mat interior{bays.index(3) ? 0xffdbafu : 0xbadbffu,.24f,.14f,3.6f,OfficeTile};
            rentedBay(wall,0,center,bayWidth,.61f,3.76f,interior,bays.index(8));
            if (detail==0)
                cladding(wall,.06f,center,bayWidth-.34f,3.6f,3.69f,lit(0xffe2bc,2.9f));
        }
        if (detail>0) return;
        projection(wall,0,width,.32f,.48f,.66f,Flashing);
        projection(wall,0,width,.38f,4.28f,4.54f,stone);
        cladding(wall,.095f,0,width,2.92f,3.03f,Seal);
        for (int i=0;i<=count;++i) {
            float y=(width-.36f)*(float(i)/count-.5f);
            if (i%3==0 || i==count)
                projection(wall,y,.34f,.3f,.66f,4.28f,stone,false);
            else cladding(wall,.12f,y,.095f,.66f,4.28f,Flashing);
        }
        if (bays.index(3)==0) {
            float y=(side==1 ? -1 : 1)*(width-.36f)*(.5f-1.5f/count);
            projection(wall,y,1.65f,.23f,.69f,3.97f,Seal);
            wall.poster({.25f,y,2.33f},{0,-1,0},bays.index(8),1.53f,3.06f,4);
        }
    });
    float x=size.x*.5f,y=size.y*.5f;
    g.quad({x,-y,ShopTop},{x+.5f,-y,ShopTop},{x+.5f,y,ShopTop},{x,y,ShopTop},Flashing);
}

// Structural mullions sit in front of the tenant lights. The panels at each
// slab line are continuous so even an unoccupied floor catches headlights.
void curtain(Geo g,V2 size,float low,float high,Mat windows,Mat trim,RGB accent,
             std::uint32_t seed,int detail,bool podium=false,bool court=false) {
    int floors=std::max(1,int(std::round((high-low)/3.45f)));
    float pitch=(high-low)/floors;
    windowStoreys(g,size,low,high,floors,windows,seed,podium && detail==2);
    if (!court || detail==2) roofDeck(g,size,high);
    if (detail==2) {
        if (podium) walls(g,size+V2{.32f,.32f},high-.45f,high-.2f,lit(accent,3.5f));
        return;
    }
    elevations(g,size,[&](Geo wall,float width,int side) {
        Rng rooms{mixBits(seed+side+413)};
        int bays=std::max(3,int(std::round(width/2.4f)));
        float bay=width/bays;
        for (int i=0;i<floors;++i) {
            float z=low+i*pitch;
            bool plant=i>0 && i%8==0;
            if (detail==0 || plant) {
                cladding(wall,.075f,0,width,z,z+(plant ? .78f : .34f),plant ? trim : Flashing);
                if (plant || podium)
                    cladding(wall,.092f,0,width,z+.16f,z+.25f,lit(plant ? accent : 0xffd49b,3.4f));
            }
            int span=std::min(bays,2+rooms.index(3));
            float y=bay*(rooms.index(bays-span+1)+(span-bays)*.5f);
            if (!podium && rooms.index(3)==0) continue;
            Mat room=windows;
            room.color=rooms.index(4) ? windows.color : 0xffd39c;
            room.glow=rooms.range(3.2f,5.6f);
            int interior=rooms.index(8);
            if (detail==1 && !podium && i%4!=1) continue;
            rentedBay(wall,.032f,y,bay*span-.22f,z+pitch*(plant ? .25f : .15f),
                      z+pitch*.88f,room,interior);
            if (detail==0 && (podium || plant))
                cladding(wall,.054f,y,bay*span-.29f,z+pitch*.81f,z+pitch*.84f,lit(room.color,2.8f));
        }
        if (detail==0) {
            for (int i=1;i<bays;++i) {
                float y=i*bay-width*.5f;
                if (i%(podium ? 3 : 4)==0)
                    projection(wall,y,podium ? .41f : .24f,.25f,low,high-.38f,trim,false);
                else cladding(wall,.12f,y,.1f,low,high-.38f,Flashing);
            }
        }
        if (!podium) {
            float y=(width*.5f-.53f)*(seed%2 ? 1 : -1);
            cladding(wall,.165f,y,.98f,low,high-.38f,trim);
            cladding(wall,.19f,y,.17f,low+(high-low)*.29f,high-.38f,lit(accent,6.2f));
        }
        cladding(wall,.31f,0,width,high-.32f,high-.19f,lit(accent,podium ? 6.f : 4.5f));
    });
    ledge(g,size,.29f,high-.38f,high,trim,Seal,detail);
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
        glazedWall(inner,width,ShopTop,z,3,windows,seed+i,false);
    });
    roofDeck(court,{18,24},.12f,stone);
}

// A raked mechanical floor with a continuous light along the high parapet.
void rake(Geo g,V2 size,float low,float high,RGB accent,Mat trim,int detail) {
    float x=size.x*.5f,y=size.y*.5f;
    float heel=std::max(low+1.f,lerp(low,high,.21f));
    g.quad({-x,-y,heel},{x,-y,heel},{x,y,high},{-x,y,high},RoofFelt);
    elevations(g,size,[&](Geo wall,float width,int side) {
        float left=-width*.5f,right=width*.5f;
        float a=side==0 || side==3 ? heel : high;
        float b=side<2 ? high : heel;
        wall.quad({0,left,low},{0,right,low},{0,right,b-.46f},{0,left,a-.46f},trim);
        wall.quad({0,left,a-.46f},{0,right,b-.46f},{0,right,b},{0,left,a},lit(accent,6.4f));
        if (detail>0) return;
        for (float y0=left+.8f;y0<right-.3f;y0+=1.6f) {
            float z=lerp(a,b,(y0-left)/width);
            cladding(wall,.07f,y0,.15f,low,z-.54f,Flashing);
        }
        cladding(wall,.035f,0,width-.4f,low+.23f,low+.48f,Seal);
    });
}

void machineFloor(Geo g,V2 size,float low,float high,RGB accent,Mat trim,int detail) {
    float band=high-std::min(.84f,(high-low)*.33f);
    walls(g,size,low,band,trim);
    walls(g,size,band,high,lit(accent,3.8f));
    roofDeck(g,size,high,Flashing);
    if (detail>0) return;
    elevations(g,size,[&](Geo wall,float width,int) {
        cladding(wall,.025f,0,width-.6f,low+.12f,band-.14f,Seal);
        for (float z=low+.25f;z<band-.16f;z+=.38f)
            cladding(wall,.06f,0,width-.6f,z,z+.085f,Flashing);
        for (float y=1-width*.5f;y<width*.5f;y+=2)
            cladding(wall,.085f,y,.21f,low,high,trim);
    });
}

void crownRoof(Geo g,V2 size,float low,float high,int profile,RGB accent,Mat trim,int detail) {
    float rise=high-low;
    if (profile==0) {
        rake(g,size*.94f,low,high,accent,trim,detail);
        return;
    }
    if (profile==1) {
        // An open lantern above the lift shafts, with sky visible through it.
        float lintel=low+rise*.74f;
        for (float side : {-1.f,1.f}) {
            Geo pier=g.local({0,side*size.y*.34f,0});
            walls(pier,{size.x*.54f,size.y*.21f},low,lintel,trim);
            if (detail<2)
                for (float sign : {-1.f,1.f})
                    cladding(pier.local(V3{},sign<0 ? Pi : 0),size.x*.27f+.04f,0,
                             .42f,low,lintel,lit(accent,5.6f));
        }
        V2 cap{size.x*.64f,size.y*.94f};
        machineFloor(g,cap,lintel,high,accent,trim,detail);
        float x=cap.x*.5f,y=cap.y*.5f;
        g.quad({-x,y,lintel},{x,y,lintel},{x,-y,lintel},{-x,-y,lintel},Seal);
        return;
    }
    bool mast=profile==3;
    float head=mast ? low+rise*.39f : high;
    machineFloor(g,{size.x*.69f,size.y*(mast ? .68f : .86f)},low,head,accent,trim,detail);
    if (!mast) return;
    float tip=high-.53f;
    g.cone({0,0,head},{0,0,tip},.61f,.16f,Flashing,detail==0 ? 8 : 4,false);
    g.tube({0,0,tip},{0,0,high},.24f,lit(0xff374b,12),5,false);
    if (detail==0) {
        for (float sign : {-1.f,1.f}) {
            V3 foot{0,sign*size.y*.19f,head};
            g.tube(foot,foot+Up*(rise*.31f),.12f,Flashing,6);
        }
    }
}

void offices(Geo g,const Lot& lot,int detail) {
    V2 size=lot.size-V2{1,1};
    float h=lot.height;
    Rng mass{mixBits(lot.seed^0x1837ac1u)};
    bool court=lot.size.x>=54 && lot.size.y>=72 && h>=30;
    bool hotel=mass.index(3)==0;
    float podium=h>=26 ? 15.f : h>=15 ? 11.6f : h;
    Mat stone{mass.index(2) ? 0x858990u : 0x5c6975u,.52f,.16f};
    Mat trim=steel(hotel ? 0xcead83 : mass.index(2) ? 0xaab6c1 : 0x576984,.31f);
    Mat windows{hotel ? 0xffdec4u : 0xc7e3ffu,.26f,.28f,3.5f,OfficeTile};
    constexpr RGB lights[]={0x6ce8ff,0xb18aff,0x70cdff,0xff458b,0x98fff5};
    RGB accent=hotel ? 0xffb560 : lights[mass.index(5)];
    if (detail<2) lobby(g,size,stone,accent,lot.seed,detail);
    curtain(g,size,ShopTop,podium,windows,trim,accent,lot.seed,detail,true,court);
    if (court && detail<2) exchangeCourt(g,size,podium,stone,windows,lot.seed);
    if (h==podium) return;

    float hand=mass.index(2) ? 1.f : -1.f;
    V2 shaft=court ? V2{24,48} : size-V2{10,6+3.f*mass.index(2)};
    V2 shift=court ? V2{-10,0} : V2{-1.5f,hand*(size.y-shaft.y)*.25f};
    int profile=h<30 ? 2 : mass.index(4);
    float rise=h-podium;
    float crown=std::min(rise*.36f,profile==2 ? 4.2f : rise*mass.range(.13f,.23f));
    float shoulder=h-crown;
    float step=podium;
    if (profile>=2 && shoulder-podium>14) {
        // The hotel stacks retreat toward one corner. The radio tower steps
        // back on all sides, keeping its aerial over the structural core.
        step=lerp(podium,shoulder,profile==2 ? .61f : .76f);
        curtain(g.local({shift,0}),shaft,podium,step,windows,trim,accent,lot.seed+19,detail);
        if (profile==2) shift+=V2{-shaft.x*.07f,shaft.y*.14f*hand};
        shaft={shaft.x*.76f,shaft.y*(profile==2 ? .6f : .7f)};
    }
    Geo tower=g.local({shift,0});
    curtain(tower,shaft,step,shoulder,windows,trim,accent,mixBits(lot.seed),detail);
    crownRoof(tower.local(V3{},hand>0 ? 0 : Pi),shaft,shoulder,h,profile,accent,trim,detail);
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
            projection(wall,y+side*(width*.5f-.08f),.16f,1.08f,low,low+pitch*count-.06f,trim);
    }
}

void occupiedRooms(Geo g,V2 size,float low,float pitch,int floors,std::uint32_t seed,int detail) {
    elevations(g,size,[&](Geo wall,float width,int side) {
        int bays=int(std::round(width/3));
        for (int i=0;i<floors;++i) {
            Rng rng{mixBits(seed^std::uint32_t(71*side+i))};
            if (rng.index(6)>=bays || rng.index(4)==0) continue;
            float y=width*((rng.index(bays)+.5f)/bays-.5f);
            float z=low+pitch*i;
            float sill=z+.17f*pitch,head=z+rng.range(.56f,.87f)*pitch;
            RGB tintColor=rng.index(5) ? 0xffd29c : 0xdaebff;
            Mat light=lit(tintColor,rng.range(1.45f,3.1f));
            cladding(wall,.03f,y,1.54f,sill,head,light);
            if (detail>0) continue;
            cladding(wall,.054f,y,.085f,sill,head,Seal);
            cladding(wall,.053f,y,1.6f,head,head+.08f,Flashing);
            if (rng.index(2))
                cladding(wall,.051f,y+.43f,.64f,sill,head,lit(light.color,light.glow*.41f));
        }
    });
}

// Leave the storefront backing at the parcel edge while recessing the upper
// wall for projecting balconies, flues and maintenance rails.
void shopBase(Geo g,V2 size,float recess,Mat finish) {
    walls(g.local({recess*.5f,0,0}),size+V2{recess,0},Footing,ShopTop,finish);
    roofDeck(g.local({(size.x+recess)*.5f,0,0}),{recess,size.y},ShopTop,Flashing);
}

void housing(Geo g,const Lot& lot,int detail) {
    bool market=lot.zone==Zone::Lantern;
    bool ridge=lot.zone==Zone::Highbank;
    Rng rng{mixBits(lot.seed^0x431bd07u)};
    V2 size=lot.size-V2{2.36f,.48f};
    float overhead=market ? 1.8f : lot.height>=12 ? 1.45f : 0;
    float h=lot.height-overhead;
    RGB brick=market ? 0x995b48 : ridge ? 0x949681 : 0xba946e;
    Mat masonry{tint(brick,rng.range(.68f,1.14f)),.87f,0,0,Surface::Concrete};
    Mat trim=market ? lacquer(0xad3932) : ridge ? Mat{0x93849b} : steel(0x425887);
    Mat rooms{mixColor(0xffe0af,0xd0d2cf,rng.value()),.44f,.07f,.38f,ApartmentTile};
    // Preserve some of the lit area when individual blinds become subpixel.
    if (detail==2) rooms.glow=.56f;
    float hand=rng.index(2) ? 1.f : -1.f;
    int floors=std::max(1,int(std::round((h-ShopTop)/3.3f)));
    float pitch=(h-ShopTop)/floors;
    bool terrace=!market && floors>1;
    float eaves=terrace ? h-pitch : h;
    V2 upper=terrace ? size-V2{3,3} : size;
    Geo attic=g.local(terrace ? V3{-1.5f,hand*1.5f,0} : V3{});
    if (detail<2) shopBase(g,size,1.18f,masonry);
    windowStoreys(g,size,ShopTop,eaves,floors-int(terrace),rooms,lot.seed,detail==2);
    roofDeck(g,size,eaves);
    if (terrace) {
        windowStoreys(attic,upper,eaves,h,1,rooms,mixBits(lot.seed));
        roofDeck(attic,upper,h);
    }
    Geo head=attic.local({-upper.x*.21f,-hand*upper.y*.18f,h});
    if (overhead>0)
        roofPlant(head,{3.4f,std::min(upper.y*.52f,5.6f)},overhead-.24f,masonry,detail);
    if (detail==2) return;

    occupiedRooms(g,size,ShopTop,pitch,floors-int(terrace),lot.seed,detail);
    if (terrace) occupiedRooms(attic,upper,eaves,pitch,1,mixBits(lot.seed),detail);
    Geo street=g.local({size.x*.5f,0,0});
    Geo alley=g.local({-size.x*.5f,0,0},Pi);
    float stair=hand*(size.y*.5f-1.5f);
    projection(street,stair,2.58f,.35f,ShopTop,eaves-.28f,masonry,false);
    projection(street,0,size.y,.47f,eaves-.28f,eaves,trim);
    cladding(street,.5f,0,size.y-.46f,eaves-.21f,eaves-.1f,
             lit(market ? 0xff5238 : ridge ? 0xffc483 : 0xbb97ff,market ? 5.6f : 2.8f));
    float width=market ? size.y-3.34f : std::min(6.f,size.y*.42f);
    float offset=market ? -hand*1.5f : -hand*(size.y*.5f-width*.5f-.45f);
    if (pitch>=2.3f)
        balconyStack(street,offset,width,ShopTop+.04f,pitch,floors-int(terrace),trim,detail);
    if (terrace)
        projection(street,0,size.y-.4f,.11f,eaves,eaves+.87f,glass(0x566171),false);
    if (!market && pitch>=2.3f)
        balconyStack(alley,-hand*(size.y*.5f-3.6f),5.4f,ShopTop,pitch,floors,trim,detail);
    for (int i=0;i<floors-int(terrace);++i) {
        float z=ShopTop+pitch*i;
        Mat pane=i%3==1 ? glass() : lit(0xffcf94,2.7f);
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
        alley.tube({.28f,y,2.3f},{.28f,y,h+1.52f},.23f,Flashing,8);
        alley.cone({.28f,y,h+1.51f},{.28f,y,lot.height},.44f,.08f,Seal,8);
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
    float h=lot.height-4.2f, hand=rng.index(2) ? 1.f : -1.f;
    V2 size=lot.size-V2{1,1};
    Mat ceramic{tint(0xd6deda,rng.range(.76f,1.04f)),.41f,.12f};
    Mat glazing{0xbdece7,.23f,.32f,3.8f,OfficeTile};
    int floors=int(std::round(h/4.2f));
    constexpr int topFloors=1;
    float step=h-4.2f*topFloors;
    V2 upper=size-V2{6,9};
    Geo penthouse=g.local({-1.5f,hand*3,0});
    if (detail<2) lobby(g,size,ceramic,0x54d9e8,lot.seed,detail);
    windowStoreys(g,size,ShopTop,step,floors-topFloors-1,glazing,lot.seed,detail==2);
    roofDeck(g,size,step);
    windowStoreys(penthouse,upper,step,h,topFloors,glazing,mixBits(lot.seed));
    roofDeck(penthouse,upper,h);
    Geo stack=penthouse.local({-upper.x*.22f,hand*(upper.y*.5f-3.6f),h});
    machineFloor(stack,{upper.x*.42f,5.4f},0,2.72f,0x54d9e8,ceramic,detail);
    if (detail==2) return;

    for (int i=1;i<=floors;++i) {
        bool top=i>floors-topFloors;
        float z=i==1 ? ShopTop+.98f : 4.2f*i;
        Geo slab=top ? penthouse : g;
        V2 floorSize=top ? upper : size;
        // The first soffit sits clear of the shop canopy flashing.
        ledge(slab,floorSize,.42f,z-(i==1 ? .91f : .98f),z,ceramic,steel(0x89bcb7),detail);
        elevations(slab,floorSize,[&](Geo wall,float width,int) {
            if (i==1 || top)
                cladding(wall,.45f,0,width,z-.84f,z-.71f,lit(0x54d9e8,4.3f));
            if (detail==0 && (i==floors-topFloors || i==floors))
                for (float y=3-width*.5f;y<width*.5f;y+=6)
                    projection(wall,y,.13f,.18f,top ? step : ShopTop+.98f,z-.98f,Flashing,false);
        });
    }
    Geo street=g.local({size.x*.5f,0,0});
    projection(street,hand*(size.y*.5f-4.6f),5.8f,.31f,ShopTop+.98f,step-.98f,ceramic,false);
    projection(street,0,7.6f,.46f,8.06f,8.38f,steel(0x89bcb7));
    cladding(street,.48f,0,6.2f,8.12f,8.22f,lit(0x89bcb7,4.2f));
    if (detail>0) return;
    for (int i=0;i<3;++i) {
        float x=(i-1)*1.82f;
        stack.tube({x,0,2.72f},{x,0,3.82f},.38f,Flashing,8,false);
        stack.cone({x,0,3.81f},{x,0,4.17f},.42f,.29f,Seal,8);
    }
}

// Each deck leaves the same opening at the back for a stacked series of ramps.
void rampDeck(Geo g,V2 size,float z,float pitch,bool last) {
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
    if (last) return;
    for (float edge : {a,b})
        g.beam({edge,start.y,z-pitch+.23f},{edge,end.y,z+.23f},.15f,.46f,Flashing);
}

void parking(Geo g,const Lot& lot,int detail) {
    V2 size=lot.size-V2{1,1};
    float h=lot.height;
    Rng rng{mixBits(lot.seed^0xda4310u)};
    Mat concrete{tint(0x91989a,rng.range(.78f,1.08f)),.75f,0,0,Surface::Concrete};
    Mat blue=steel(0x567f92);
    Mat strip=lit(0x64d8ff,5.2f);
    int count=int(std::round(h/3.6f))-1;
    float pitch=(h-ShopTop)/count;
    float stair=(rng.index(2) ? 1 : -1)*(size.y*.5f-3.8f);
    Geo street=g.local({size.x*.5f,0,0});
    if (detail==2) {
        walls(g,size,Footing,h-.34f,Mat{0x435264});
        walls(g,size,h-.34f,h,strip);
        roofDeck(g,size,h);
        cladding(street,.15f,stair,2.35f,ShopTop,h-.45f,lit(0xffc981,2));
        return;
    }
    lobby(g,size,concrete,strip.color,lot.seed,detail);
    Geo core=g.local({size.x*.5f-3.56f,stair,0});
    walls(core,{7.4f,5.6f},ShopTop,h-.48f,blue);
    V2 slab=size+V2{.34f,.34f};
    roofDeck(g,size,ShopTop);
    for (int i=0;i<count;++i) {
        float z=ShopTop+pitch*(i+1),floor=z-pitch;
        cladding(street,.2f,stair,2.35f,floor+.73f,z-.5f,lit(0xffc981,2.7f));
        elevations(core,{7.4f,5.6f},[&](Geo wall,float width,int side) {
            if (side==0) return;
            cladding(wall,.035f,0,width-.85f,floor+.87f,z-.86f,lit(0xffbd74,1.8f));
            if (detail==0)
                cladding(wall,.061f,0,width-.85f,floor+1.26f,floor+1.39f,blue);
        });
        if (detail==0) {
            cladding(street,.23f,stair,.13f,floor+.73f,z-.5f,blue);
            cladding(street,.26f,stair,2.35f,z-.98f,z-.86f,Seal);
        }
        walls(g,slab,z-.48f,z,concrete);
        if (detail==0) rampDeck(g,slab,z,pitch,i==count-1);
        else {
            roofDeck(g,slab,z);
            float x=slab.x*.5f,y=slab.y*.5f;
            g.quad({-x,y,z-.48f},{x,y,z-.48f},{x,-y,z-.48f},{-x,-y,z-.48f},Seal);
        }
        elevations(g,size,[&](Geo wall,float width,int side) {
            cladding(wall,.12f,0,width,floor,floor+.72f,blue);
            if (detail==0) cladding(wall,.16f,0,width,floor+.59f,floor+.69f,Flashing);
            if (i==count-1 || detail==0)
                cladding(wall,.21f,0,width,z-.36f,z-.2f,i==count-1 ? strip : lit(0x87ccff,1.8f));
            int bays=std::max(2,int(width/7.5f));
            float bay=width/bays;
            for (int j=0;j<bays;++j) {
                float center=bay*(j+.5f)-width*.5f;
                if (side==0 && std::abs(center-stair)<4.6f) continue;
                Mat lens=lit((j+side)%3 ? 0xffdfb2 : 0xd6eeff,5.4f);
                float base=z-.69f;
                if (detail==1) {
                    if (j%2==0) cladding(wall,-1,center,3.8f,base,z-.48f,lens);
                    continue;
                }
                cladding(wall,-1.08f,center,2.7f,base,z-.48f,lens);
                wall.quad({-1.4f,center+1.35f,base},{-1.08f,center+1.35f,base},
                          {-1.08f,center-1.35f,base},{-1.4f,center-1.35f,base},lens);
                if (i==0 || (j!=0 && j!=bays-1)) continue;
                float run=(j==0 ? 1 : -1)*(bay*.5f-.37f);
                wall.beam({-.45f,center-run,floor},{-.45f,center+run,z-.48f},.26f,.31f,Flashing);
            }
        });
    }
    // One set of posts per corner, with returns spaced to the lighting bays.
    elevations(g,size,[&](Geo wall,float width,int side) {
        int bays=detail==1 ? 2 : std::max(2,int(width/7.5f));
        for (int j=0;j<=bays;++j) {
            if (side%2 && (j==0 || j==bays)) continue;
            float center=(width-1.1f)*(float(j)/bays-.5f);
            if (side==0 && std::abs(center-stair)<2.3f) continue;
            walls(wall.local({-.52f,center,0}),{.72f,.72f},ShopTop,h-.48f,concrete);
        }
    });
}

void waterfront(Geo g,const Lot& lot,int detail) {
    // Low lots are glazed passenger halls. Keep the wide parking landing
    // opposite Wakebell, with narrower hotels dispersed up the quay.
    // Campaign mounts follow these same wall planes and use selection.
    unsigned use=mixBits(lot.seed^0x92837fu)%5;
    if (lot.height>10 && (use<2 || lot.size.y>=60)) {
        parking(g,lot,detail);
        return;
    }
    bool hotel=lot.height>10 && use!=2;
    V2 size=lot.size-V2{1,1};
    float h=lot.height;
    RGB accent=hotel ? 0xffab66 : 0x56ddff;
    Mat trim=steel(hotel ? 0xb89474 : 0x7398b1);
    Mat windows{hotel ? 0xffceacu : 0xd5edffu,.28f,.21f,3.6f,OfficeTile};
    if (detail<2) lobby(g,size,trim,accent,lot.seed,detail);
    float deck=hotel ? h-3.2f : h-std::min((h-ShopTop)*.3f,2.1f);
    curtain(g,size,ShopTop,deck,windows,trim,accent,lot.seed,detail,true);
    if (hotel) {
        V2 upper=size-V2{6,4};
        Geo suites=g.local({-1.5f,0,0});
        curtain(suites,upper,deck,h,windows,trim,accent,mixBits(lot.seed),detail);
        if (detail>0) return;
        Geo rail=g.local({size.x*.5f-.38f,0,0});
        cladding(rail,0,0,size.y-.8f,deck,deck+.92f,glass(0x63859b));
        cladding(rail,.035f,0,size.y-.8f,deck+.92f,deck+1.01f,Flashing);
        for (float y=1-size.y*.5f;y<size.y*.5f-.38f;y+=2.5f)
            cladding(rail,.05f,y,.09f,deck,deck+.92f,trim);
        return;
    }
    // Repeated northlights over the old inspection lanes.
    int spans=std::max(2,int(std::round(size.y/11)));
    float bay=size.y/spans,x=size.x*.5f;
    for (int i=0;i<spans;++i) {
        float a=i*bay-size.y*.5f,b=a+bay;
        g.quad({-x,a,deck},{x,a,deck},{x,b,h},{-x,b,h},Flashing);
        g.tri({x,a,deck},{x,b,deck},{x,b,h},trim);
        g.tri({-x,b,deck},{-x,a,deck},{-x,b,h},trim);
        g.quad({x,b,deck},{-x,b,deck},{-x,b,h},{x,b,h},lit(0xffd49b,1.4f));
        if (detail>0) continue;
        for (float p=1.5f-x;p<x;p+=2.4f)
            cladding(g.local({0,b,0},Pi*.5f),.04f,p,.14f,deck,h,trim);
        for (float sign : {-1.f,1.f}) {
            float face=sign*(x+.04f);
            if (sign>0)
                g.quad({face,a,deck-.12f},{face,b,h-.12f},{face,b,h},{face,a,deck},lit(accent,5));
            else
                g.quad({face,b,h-.12f},{face,a,deck-.12f},{face,a,deck},{face,b,h},lit(accent,5));
        }
    }
}

void workshops(Geo g,const Lot& lot,int detail) {
    bool cold=lot.zone==Zone::Kiln;
    Rng rng{mixBits(lot.seed^0x6732a9u)};
    V2 size=lot.size-V2{1.84f,1.26f};
    float h=lot.height-.18f,half=size.x*.5f;
    int spans=cold ? (size.y>54 ? 2 : 1) : 1+rng.index(2);
    float width=size.y/spans;
    float rise=cold ? rng.range(1.2f,2.6f) : std::min(h-ShopTop-.55f,rng.range(1.35f,2.36f));
    float eaves=h-rise;
    float pitch=cold ? rng.range(.47f,.76f) : rng.range(.34f,.66f);
    Mat panel{tint(cold ? 0xd9ddda : 0x884d3a,rng.range(.72f,1.05f)),.53f,.38f};
    Mat trim=steel(cold ? 0x596776 : 0x553837);
    Mat roof=steel(cold ? 0x8798a5 : 0x4f575e,.51f);
    shopBase(g,size,.92f,panel);
    walls(g,size,ShopTop,eaves,panel);
    Geo street=g.local({half,0,0});
    Geo rear=g.local({-half,0,0},Pi);
    for (int i=0;i<spans;++i) {
        float a=width*i-size.y*.5f,b=a+width,ridge=a+width*pitch;
        g.tri({half,a,eaves},{half,b,eaves},{half,ridge,h},panel);
        g.tri({-half,b,eaves},{-half,a,eaves},{-half,ridge,h},panel);
        g.quad({-half,a,eaves},{half,a,eaves},{half,ridge,h},{-half,ridge,h},roof);
        g.quad({-half,ridge,h},{half,ridge,h},{half,b,eaves},{-half,b,eaves},roof);
        float bottom=eaves+.05f,head=eaves+rise*.72f;
        if (detail<2) cladding(street,.06f,ridge,width*.24f,bottom,head,Seal);
        Rng lamps{mixBits(lot.seed+std::uint32_t(i))};
        Mat clerestory=lamps.index(3) ? lit(cold ? 0xcce8ef : 0xffcc89,3.9f) : glass();
        cladding(street,.085f,ridge,width*.22f,bottom+.07f,head-.04f,clerestory);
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
    for (float sign : {-1.f,1.f}) {
        Geo side=g.local({0,sign*size.y*.5f,0},sign*Pi*.5f);
        cladding(side,.15f,0,size.x-.46f,eaves-.22f,eaves-.1f,lit(cold ? 0xffb84e : 0xff7842,3.4f));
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
        for (float y=3-half;y<half-1.6f;y+=6) {
            if (rng.index(4)==0)
                cladding(side,.085f,y,3.12f,sill+.12f,sill+.96f,lit(0xffe2bf,2.75f));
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
        cladding(street,.6f,y,.28f,rail-.11f,rail+.04f,lit(0xffdfa7,5.7f));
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
    case Zone::WestQuay: waterfront(g,lot,detail); break;
    case Zone::Breakwater:
    case Zone::Kiln: workshops(g,lot,detail); break;
    case Zone::Helix: laboratories(g,lot,detail); break;
    }
}
} // namespace night

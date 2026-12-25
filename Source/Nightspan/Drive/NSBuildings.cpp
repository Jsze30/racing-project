#include "NSMesh.h"

namespace night {
namespace {

constexpr float ShopTop=4.8f;
constexpr float Footing=-1.5f; // Parcels can straddle up to 1.25 m of fall.
constexpr Mat RoofFelt{0x383f49,.84f,0,0,Surface::Concrete};
constexpr Mat Flashing=steel(0x73818a);
constexpr Mat Zinc{0x929b9c,.52f,.43f,0,Surface::Metal};
constexpr Mat Seal{0x20252a,.8f};
constexpr Surface OfficeTile=Surface::FacadeB;     // Facade011, 40 rows of occupied offices.
constexpr Surface ApartmentTile=Surface::FacadeA;  // Facade021A, 16 bays by 12 floors.
constexpr V3 RoomRead{0,-1,0};
constexpr std::array<int,4> ExchangeRooms{0,1,3,2};
constexpr std::array<int,4> HotelRooms{13,2,4,7};
constexpr std::array<int,4> QuayRooms{14,3,9,8};
constexpr std::array<int,4> LabRooms{12,1,0,3};

// A wall frame has its origin at the middle of its foot, with +X outside.
// Keep the four rows of metal sheets at 60 cm and the concrete grain in
// scale across long spandrels, narrow piers and their folded returns.
constexpr float sheetSize(Mat finish) {
    return finish.surface==Surface::Metal ? 2.4f : 3.f;
}

void cladding(Geo wall,float x,float y,float width,float low,float high,Mat finish,
              V2 repeat,V2 phase) {
    float a=y-width*.5f,b=y+width*.5f;
    wall.panel({x,a,low},{x,b,low},{x,b,high},{x,a,high},finish,
               phase+V2{0,repeat.y},phase+repeat,phase+V2{repeat.x,0},phase);
}

void cladding(Geo wall,float x,float y,float width,float low,float high,Mat finish) {
    float scale=sheetSize(finish);
    cladding(wall,x,y,width,low,high,finish,V2{width,high-low}/scale,V2{y-width*.5f,-high}/scale);
}

void roofDeck(Geo g,V2 size,float z,Mat finish=RoofFelt) {
    float x=size.x*.5f,y=size.y*.5f;
    g.quad({-x,-y,z},{x,-y,z},{x,y,z},{-x,y,z},finish,size/sheetSize(finish));
}

template<class Draw>
void elevations(Geo g,V2 size,Draw draw) {
    for (int i=0;i<4;++i) {
        float angle=i*Pi*.5f;
        V2 extent=(i%2) ? V2{size.y,size.x} : size;
        draw(g.local({dir(angle)*(extent.x*.5f),0},angle),extent.y,i);
    }
}

// At distance only shallow bands and small plant casings share corner normals.
// Keep one seam for continuous cladding. Solid light strips need no UV split.
void wrappedWalls(Geo g,V2 size,float low,float high,Mat finish) {
    constexpr V2 corners[]={{1,-1},{1,1},{-1,1},{-1,-1}};
    bool textured=finish.surface!=Surface::Plain;
    float u=-size.y*.5f;
    auto edge=[&](V2 corner) {
        V2 p{corner.x*size.x*.5f,corner.y*size.y*.5f};
        auto point=[&](float z) {
            V2 uv=textured ? V2{u,-z}/sheetSize(finish) : V2{};
            return g.vertex({p,z},{corner,0},uv,finish);
        };
        auto bottom=point(low);
        point(high);
        return bottom;
    };
    auto first=edge(corners[0]),a=first;
    for (int i=0;i<4;++i) {
        u+=i%2 ? size.x : size.y;
        auto b=i==3 && !textured ? first : edge(corners[(i+1)%4]);
        g.face(a,b,b+1);
        g.face(a,b+1,a+1);
        a=b;
    }
}

void walls(Geo g,V2 size,float low,float high,Mat finish) {
    elevations(g,size,[&](Geo wall,float width,int) {
        cladding(wall,0,0,width,low,high,finish);
    });
}

// Miter the ledge corners so neither the soffits nor the coping overlap.
void ledge(Geo g,V2 size,float depth,float low,float high,Mat fascia,Mat soffit,int detail) {
    elevations(g,size,[&](Geo wall,float width,int) {
        float a=width*.5f,b=a+depth;
        cladding(wall,depth,0,2*b,low,high,fascia);
        if (detail>0) return;
        V2 cap{depth,2*b};
        wall.quad({0,-a,high},{depth,-b,high},{depth,b,high},{0,a,high},fascia,cap/sheetSize(fascia));
        wall.quad({0,a,low},{depth,b,low},{depth,-b,low},{0,-a,low},soffit,cap/sheetSize(soffit));
    });
}

// Three exposed sides on a pilaster, lintel or slab fixed to the wall.
void projection(Geo wall,float y,float width,float depth,float low,float high,Mat finish,
                bool ends=true) {
    float a=y-width*.5f,b=y+width*.5f;
    cladding(wall,depth,y,width,low,high,finish);
    float scale=sheetSize(finish);
    V2 side=V2{depth,low-high}/scale;
    wall.quad({0,a,low},{depth,a,low},{depth,a,high},{0,a,high},finish,side,V2{a-depth,-low}/scale);
    wall.quad({depth,b,low},{0,b,low},{0,b,high},{depth,b,high},finish,side,V2{b,-low}/scale);
    if (!ends) return;
    V2 cap=V2{depth,width}/scale;
    wall.quad({0,a,high},{depth,a,high},{depth,b,high},{0,b,high},finish,cap);
    wall.quad({0,b,low},{depth,b,low},{depth,a,low},{0,a,low},finish,cap);
}

// Fold the jambs, sill and shaded head out from the glazing. The opening
// splays slightly toward the street so its edges also read when seen head on.
void reveal(Geo glassPlane,float y,float width,float sill,float head,float depth,Mat finish) {
    float a=y-width*.5f,b=y+width*.5f;
    float lip=std::min(.095f,depth*.34f);
    V3 l{0,a,sill},r{0,b,sill},left{depth,a-lip,sill-lip},right{depth,b+lip,sill-lip};
    V3 rise=Up*(head-sill),outer=rise+Up*(2*lip);
    float span=len(V2{depth,lip})/sheetSize(finish);
    V2 side{span,-rise.z/sheetSize(finish)};
    glassPlane.quad(left,l,l+rise,left+outer,finish,side);
    glassPlane.quad(r,right,right+outer,r+rise,finish,side);
    glassPlane.quad(l,left,right,r,finish,{span,width/sheetSize(finish)});
    glassPlane.quad(l+rise,r+rise,right+outer,left+outer,Seal);
    // Close the outside of the fold against the wall behind the pane.
    // Otherwise the back faces disappear when driving past at a low angle.
    V3 back{-.1f-depth,0,0};
    V2 flank{-back.x,-outer.z},cap{-back.x,width+2*lip};
    glassPlane.quad(left+back,left,left+outer,left+outer+back,finish,flank/sheetSize(finish));
    glassPlane.quad(right,right+back,right+outer+back,right+outer,finish,flank/sheetSize(finish));
    glassPlane.quad(left,left+back,right+back,right,Seal);
    glassPlane.quad(left+outer+back,left+outer,right+outer,right+outer+back,finish,cap/sheetSize(finish));
}

void rollerShade(Geo wall,float y,float width,float head,float drop,Mat fabric) {
    float z=head-drop;
    cladding(wall,.058f,y,width,z,head,fabric);
    cladding(wall,.077f,y,width,z-.054f,z,Seal);
}

void glazedWall(Geo wall,float width,float low,float high,int floors,Mat finish,
                std::uint32_t seed,bool mergeBase,int transfer=0) {
    // Extend the tile below the sill at distance without sliding the upper windows.
    float bottom=mergeBase ? Footing : low;
    float rows=floors*(high-bottom)/(high-low);
    Rng rooms{mixBits(seed)};
    bool office=finish.surface==OfficeTile;
    int columns=office ? 40 : 16,levels=office ? 40 : 12;
    V2 phase{float(rooms.index(columns))/columns,float(rooms.index(levels))/levels};
    // A pair of office panes spans 1/40 of the tile. Keep the mullion spacing
    // close to 1.2 m even on wide podiums and the narrowest roof terraces.
    V2 repeat{std::round(width/(office ? 2.4f : 3.f))/columns,rows/levels};
    if (transfer) {
        // Change the lease and the glass at a slab joint. Anchor both crops
        // to the roof so merging the shop into the wall never moves a room.
        float split=low+(high-low)*transfer/floors;
        float upper=float(floors-transfer)/levels;
        cladding(wall,0,0,width,bottom,split,finish,{repeat.x,repeat.y-upper},phase+V2{0,upper});
        phase.x+=float(1+rooms.index(columns-1))/columns;
        repeat.y=upper;
        bottom=split;
        finish.glow*=rooms.range(.72f,1.31f);
        finish.rough*=.74f;
        finish.metal+=office ? .11f : .075f;
        finish.color=mixColor(finish.color,office ? 0xc3e2f4 : 0x8297a3,office ? .32f : .43f);
    }
    cladding(wall,0,0,width,bottom,high,finish,repeat,phase);
}

void windowStoreys(Geo g,V2 size,float low,float high,int floors,Mat finish,
                   std::uint32_t seed,bool mergeBase=false,int transfer=0) {
    elevations(g,size,[&](Geo wall,float width,int side) {
        // The narrow balcony stacks keep their own glazing from top to bottom.
        bool stack=transfer && width<12 && floors<=12;
        Mat panes=finish;
        if (stack) {
            panes.color=mixColor(panes.color,0xa9bbc5,.36f);
            panes.rough*=.78f;
            panes.metal+=.09f;
        }
        glazedWall(wall,width,low,high,floors,panes,seed+side,mergeBase,stack ? 0 : transfer);
    });
}

void roofPlant(Geo roof,V2 size,float rise,Mat casing,int detail,bool screened=false) {
    if (detail==2 || (detail && screened)) wrappedWalls(roof,size,0,rise,casing);
    else walls(roof,size,0,rise,casing);
    roofDeck(roof,size,rise,Flashing);
    if (detail==2 || (detail && !screened)) return;
    Geo face=roof.local({size.x*.5f,0,0});
    cladding(face,.03f,0,size.y*.84f,.24f,rise-.2f,Seal);
    if (detail) return;
    for (float z=.36f;z<rise-.24f;z+=.24f)
        cladding(face,.07f,0,size.y*.84f,z,z+.075f,Flashing);
    for (float sign : {-1.f,1.f}) {
        V3 vent{0,sign*size.y*.24f,rise};
        float radius=std::min(size.x*.33f,size.y*.18f);
        roof.tube(vent,vent+Up*.21f,radius,Flashing,8,false);
        roof.tube(vent+Up*.17f,vent+Up*.18f,radius*.93f,Seal,8);
    }
}

constexpr float SideMount=.05f; // Stand clear of the workshop flank trim.

void serviceDoor(Geo wall,float y,float width,float height,Mat finish,const City* yard=nullptr) {
    float half=width*.5f,edge=half-.11f;
    // The curtain closes level on the uphill side. Fold the zinc toe down
    // to both ends of the apron and keep the skirt bedded in the footing.
    float base=0,back=0;
    V3 left{.24f,y-edge,.015f},right{.24f,y+edge,.015f};
    if (yard) {
        auto ground=[&](V3 p) { return yard->landHeight(wall.frame.point(p).xy()); };
        float a=ground(left),b=ground(right);
        const float datum=wall.frame.origin.z;
        // Preserve the loading dock above the bare, level quay.
        if (a!=Shelf || b!=Shelf || datum!=6.f) {
            base=std::max({a,b,ground((left+right)*.5f)})-datum;
            left.z+=a-datum;
            right.z+=b-datum;
            // Below the trim, return the guides and buffers to the wall itself.
            back=SideMount;
        }
    }
    // The slats and guide rails already break up the enamel. Keep the
    // galvanized fastener map on the sill, off the moving curtain.
    finish={finish.color,.49f,.05f};
    cladding(wall,.035f,y,width,base+.16f,height,finish);
    wall.quad({.035f,y-edge,base+.16f},left,right,
              {.035f,y+edge,base+.16f},Zinc,V2{.25f,edge*2}/sheetSize(Zinc));
    if (left.z==right.z) cladding(wall,.24f,y,edge*2,Footing,left.z,Zinc);
    else {
        float scale=sheetSize(Zinc);
        wall.panel({.24f,left.y,Footing},{.24f,right.y,Footing},right,left,Zinc,
                   V2{left.y,-Footing}/scale,V2{right.y,-Footing}/scale,
                   V2{right.y,-right.z}/scale,V2{left.y,-left.z}/scale);
    }
    Geo mount=back ? wall.local({-back,0,0}) : wall;
    for (float side : {-1.f,1.f}) {
        projection(mount,y+side*half,.22f,.24f+back,Footing,height,Seal,false);
        float pad=y+side*(half+.36f);
        projection(mount,pad,.32f,.28f+back,base+.22f,base+.95f,rubber());
        cladding(wall,.29f,pad,.27f,base+.77f,base+.89f,0xe2a43e);
    }
    projection(mount,y,width+.3f,.43f+back,height,height+.23f,Flashing);
    cladding(wall,.45f,y,width*.36f,height+.07f,height+.16f,lit(0xffdbab,3));
    int vision=height>=4.f ? 3 : 5;
    float slatHeight=1.8f/vision;
    for (int slat=1;base+slat*slatHeight+.035f<height;++slat) {
        float z=base+slat*slatHeight;
        if (width>3 && slat==vision) {
            // The vision slat sits inside the guides, clear of the dock bumpers.
            cladding(wall,.058f,y,width-.6f,z,z+.28f,Seal);
            int panes=int(width/.95f);
            float pitch=(width-.66f)/panes;
            for (int i=0;i<panes;++i)
                cladding(wall,.073f,y+(i+.5f-panes*.5f)*pitch,pitch-.08f,z+.034f,z+.246f,glass(0x395466));
        } else {
            cladding(wall,.058f,y,width-.2f,z,z+.027f,Seal);
        }
    }
}

constexpr Mat QuayEnamel{0x1c3038,.49f,.05f};
constexpr Mat WornBrass=steel(0xbd894f,.48f);

// Viewed down Slip Street the two gauges meet at the old lane centre.
// Each pivots separately, with the wheel stops still locked to the sill.
void inspectionLane(Geo wall) {
    Geo seat=wall.local({-.03f,0,0});
    for (float hand : {-1.f,1.f}) {
        float post=hand*3.73f;
        projection(seat,post,.49f,.24f,Footing,3.97f,QuayEnamel);
        projection(wall,post,.53f,.5f,.16f,.84f,rubber());
        projection(wall,hand*1.96f,3.56f,.22f,.28f,.49f,QuayEnamel);
        projection(wall,hand*1.09f,.28f,.46f,.22f,.68f,WornBrass);
        wall.box({.303f,hand*1.912f,2.82f},{.21f,3.78f,.33f},QuayEnamel);
        cladding(wall,.416f,hand*1.88f,3.66f,2.79f,2.89f,0xe1c38e);
        wall.beam({.26f,post,1.89f},{.26f,hand*2.32f,2.76f},.12f,.12f,Flashing);
        wall.tube({.16f,post,2.82f},{.45f,post,2.82f},.264f,WornBrass,12);
        wall.tube({.44f,post,2.82f},{.48f,post,2.82f},.117f,Seal,8);
        for (int i=1;i<=6;++i)
            cladding(wall,.416f,hand*(i*.48f),.051f,2.69f,2.79f,WornBrass);
    }
    // Empty lamp holder, and the same broken corner as the co-op shutter.
    projection(wall,3.73f,.35f,.29f,3.38f,3.83f,WornBrass);
    wall.tube({.28f,3.73f,3.61f},{.412f,3.73f,3.61f},.139f,Seal,10,false);
    cladding(wall,.297f,3.73f,.24f,3.49f,3.73f,rubber());
    projection(seat,-2.38f,.97f,.105f,1.01f,1.98f,QuayEnamel);
    constexpr Mat chalk{0xddd2b9,.67f,0,.24f,Surface::Marking};
    cladding(wall,.083f,-2.38f,.70f,1.16f,1.274f,chalk);
    cladding(wall,.083f,-2.46f,.54f,1.72f,1.834f,chalk);
    for (float y : {-2.67f,-2.09f}) cladding(wall,.083f,y,.12f,1.274f,1.72f,chalk);
}

// Fold the panel edges back 30 mm between standing seams. One shaded
// return faces the exposed zinc of the adjoining sheet.
void foldedPanels(Geo wall,float a,float b,float low,float high,float spacing,
                  Mat finish,unsigned seed,int detail) {
    int bays=std::max(1,int(std::round((b-a)/spacing)));
    float pitch=(b-a)/bays;
    if (!detail) {
        wall.quad({-.03f,a,low},{0,a,low},{0,b,low},{-.03f,b,low},Zinc);
        wall.quad({0,a,high},{-.03f,a,high},{-.03f,b,high},{0,b,high},Seal);
    }
    Rng joints{seed};
    for (int i=0;i<bays;++i) {
        const float l=a+i*pitch,r=l+pitch;
        Mat paint=finish;
        paint.color=tint(paint.color,joints.range(.94f,1.06f));
        if (detail) {
            cladding(wall,0,(l+r)*.5f,pitch,low,high,paint);
            continue;
        }
        V3 rise=Up*(high-low);
        V3 left{0,l,low},rightEdge{0,r,low};
        V3 start{-.03f,l+.049f,low},end{-.03f,r-.049f,low};
        wall.quad(left,start,start+rise,left+rise,Seal);
        cladding(wall,-.03f,(l+r)*.5f,pitch-.098f,low,high,paint);
        wall.quad(end,rightEdge,rightEdge+rise,end+rise,Zinc,{.024f,rise.z/sheetSize(Zinc)});
        if (i && (mixBits(seed+i)&1)) {
            // Runoff from the seam bleeds further down one edge.
            float drop=.64f+.18f*((seed+i)%6);
            wall.tri({-.022f,l+.06f,high},{-.022f,l+.08f,high-drop},
                     {-.022f,l+.22f,high},Mat{tint(paint.color,.8f),.78f});
        }
    }
}

// Divide only the exposed runs. The door guides overlap the cut edges and
// the dock buffers have half a metre of clear wall on each side.
void serviceWall(Geo wall,float width,Mat finish,const Lot& lot,int detail,
                 int doors,float center,float opening,float head,Mat shutter,const City* yard=nullptr) {
    const bool kiln=lot.zone==Zone::Kiln;
    const bool inspection=lot.zone==Zone::WestQuay && lot.seed==0x7e36c26du;
    if (detail && lot.zone!=Zone::WestQuay && !kiln && doors==1) {
        cladding(wall,0,0,width,Footing,ShopTop,finish);
        cladding(wall,.04f,center,opening,Footing,head,shutter);
        return;
    }
    Mat plinth{mixColor(finish.color,0x474a47,.65f),.82f,0,0,Surface::Concrete};
    Rng joints{mixBits(lot.seed^0x6637b1u)};
    float spacing=joints.range(5.2f,6.8f);
    auto run=[&](float a,float b) {
        const float length=b-a,y=(a+b)*.5f;
        if (!detail) cladding(wall,0,y,length,Footing,.45f,plinth);
        foldedPanels(wall,a,b,detail ? Footing : .45f,ShopTop,spacing,finish,joints.next(),detail);
        if (detail || length<4.5f) return;
        if (inspection && a==-width*.5f) {
            inspectionLane(wall.local({0,a+4.37f,0}));
            return;
        }
        if (!kiln && lot.zone!=Zone::WestQuay && !(lot.seed&1)) return;
        Mat rail=kiln ? Mat{0x596d72,.52f} : Flashing;
        // Leave gaps between replaceable lengths of sacrificial rub rail.
        int pieces=std::max(1,int(length/8));
        for (int i=0;i<pieces;++i) {
            float span=length/pieces,mid=a+(i+.5f)*span;
            projection(wall.local({-.03f,0,0}),mid,span-1.24f,.17f,.73f,.96f,rail);
            float scuff=mid+(mixBits(lot.seed+i)%2 ? 1 : -1)*span*.23f;
            wall.tri({.147f,scuff-.39f,.88f},{.147f,scuff+.24f,.82f},
                     {.147f,scuff+.15f,.87f},0xc4c1ab);
        }
    };
    float start=-width*.5f;
    for (int i=0;i<doors;++i) {
        float y=center+(i+.5f-doors*.5f)*7.2f;
        run(start,y-opening*.5f);
        cladding(wall,0,y,opening,head,ShopTop,finish);
        if (!detail) serviceDoor(wall.local({-.14f,0,0}),y,opening,head,shutter,yard);
        else cladding(wall,0,y,opening,Footing,head,shutter);
        start=y+opening*.5f;
    }
    run(start,width*.5f);
}

// Crop lit suites using coordinates on a normalized 1024-unit reference grid.
void rentedBay(Geo wall,float x,float y,float width,float sill,float head,Mat glassFinish,int room) {
    constexpr V2 origins[]={{411,2},{520,79},{247,155},{97,411},{60,667},{349,770},{836,923},{439,1000}};
    V2 origin=origins[room%std::size(origins)];
    float span=std::min(98.f,width*9.1f);
    cladding(wall,x,y,width,sill,head,glassFinish,V2{span,22}/1024,origin/1024);
}

// Thin display ledge with a tilted terminal and a pool of task light.
void windowDesk(Geo wall,float y,float width,RGB lamp) {
    projection(wall,y,width,.21f,.67f,1.05f,steel(0x465160));
    cladding(wall,.22f,y,width-.12f,.96f,.99f,lit(lamp,1.6f));
    float center=y+width*.19f;
    cladding(wall,.074f,center,.083f,1.05f,1.29f,Seal);
    Geo monitor=wall.local({.09f,center,1.39f},0,.18f);
    monitor.box({},{.054f,.6f,.35f},Seal);
    cladding(monitor,.031f,0,.52f,-.14f,.14f,lit(0x78b3c1,.52f));
}

// Slab joints belong to the wall itself, so shop doors and signs can sit
// anywhere on the original mounting plane without fighting a second skin.
void podiumWall(Geo wall,float width,Mat finish,std::uint32_t seed,int detail) {
    if (detail) return cladding(wall,0,0,width,Footing,ShopTop,finish);
    Rng panels{mixBits(seed)};
    Mat plinth{mixColor(finish.color,0x454949,.63f),.66f,0,0,Surface::Concrete};
    float sill=panels.range(.36f,.53f);
    cladding(wall,0,0,width,Footing,sill,plinth);
    cladding(wall,0,0,width,sill,sill+.04f,Seal);
    float lintel=panels.range(4.02f,4.26f);
    cladding(wall,0,0,width,sill+.04f,lintel,finish);
    cladding(wall,0,0,width,lintel,lintel+.055f,Seal);
    if (finish.surface!=Surface::Concrete)
        return cladding(wall,0,0,width,lintel+.055f,ShopTop,finish);
    int count=std::max(2,int(std::round(width/panels.range(2.4f,3.6f))));
    float pitch=width/count;
    for (int i=0;i<count;++i) {
        float start=i*pitch-width*.5f;
        float joint=i ? .026f : 0;
        if (i) cladding(wall,0,start+joint*.5f,joint,lintel+.055f,ShopTop,Seal);
        Mat slab=finish;
        slab.color=tint(slab.color,panels.range(.88f,1.07f));
        cladding(wall,0,start+(pitch+joint)*.5f,pitch-joint,lintel+.055f,ShopTop,slab);
    }
}

// The double leaves sit behind the stone sill line. Two short treads,
// the reader and pull handles all fit within the half metre side setback.
void lobbyEntry(Geo wall,float y,RGB accent,Mat stone,int detail) {
    cladding(wall,.048f,y,2.72f,Footing,3.56f,Seal);
    cladding(wall,.062f,y,2.46f,.08f,2.87f,glass(0x344b59));
    cladding(wall,.08f,y,1.82f,3.13f,3.24f,lit(accent,2.4f));
    if (detail) return;
    Geo door=wall.local({.062f,y,0});
    reveal(door,0,2.46f,.08f,2.87f,.33f,Zinc);
    projection(door,0,.083f,.067f,.08f,2.87f,Seal,false);
    for (float sign : {-1.f,1.f})
        projection(door,sign*.16f,.045f,.103f,.86f,1.64f,Flashing);
    cladding(door,.018f,0,2.46f,.21f,.38f,Zinc);
    cladding(door,.018f,0,2.46f,1.37f,1.43f,stone);
    auto step=[&](float x,float end,float low,float high) {
        projection(wall,y,2.68f,end,low,high,stone,false);
        wall.quad({x,y-1.34f,high},{end,y-1.34f,high},{end,y+1.34f,high},{x,y+1.34f,high},
                  stone,V2{end-x,2.68f}/sheetSize(stone));
    };
    step(.245f,.48f,Footing,-.102f);
    step(0,.245f,-.102f,.042f);
    cladding(wall,.082f,y+1.51f,.24f,1.06f,1.47f,Seal);
    cladding(wall,.096f,y+1.51f,.14f,1.29f,1.4f,lit(accent,1.7f));
}

// Keep consecutive suites distinct without consuming another random draw
// that would move the lights or blinds at one level of detail.
int nextRoom(int pick,int& previous) {
    if (pick==previous) pick=(pick+1)%4;
    previous=pick;
    return pick;
}

// Keep the shop mounting plane at the lot line. The other walls are recessed
// for the returns, stone reveals, lights and rain screens.
void lobby(Geo g,V2 size,Mat stone,RGB accent,const Lot& lot,int detail,
           const std::array<int,4>& uses) {
    Geo base=g.local({.25f,0,0});
    V2 plan=size+V2{.5f,0};
    elevations(base,plan,[&](Geo wall,float width,int side) {
        if (side%2==0) {
            if (side==0) podiumWall(wall,width,stone,lot.seed,detail);
            else serviceWall(wall,width,stone,lot,detail,1,-width*.2f,5.4f,3.98f,Mat{0x56616c,.49f,.05f});
            return;
        }
        Rng bays{mixBits(lot.seed+side)};
        int count=int(std::round(width/3));
        float pitch=width/count;
        // Keep the first and last groups free for corner piers and posters.
        int entry=count>=7 && (lot.streetSides[side==1] || side==1+2*int(lot.seed&1))
                  ? 3*(count/6) : -1;
        if (!detail && lot.streetSides[side==1]) {
            Mat toe=stone;
            toe.color=tint(toe.color,.67f);
            cladding(wall,0,0,width,Footing,.19f,toe);
            cladding(wall,0,0,width,.19f,.61f,stone);
        } else cladding(wall,0,0,width,Footing,.61f,stone);
        cladding(wall,0,0,width,3.76f,ShopTop,Mat{0x526176,.51f,.05f});
        cladding(wall,.04f,0,width-.32f,4.12f,4.24f,lit(accent,5));
        bool desk=false;
        int previous=-1;
        for (int i=0;i<count;i+=3) {
            int span=std::min(count-i,3);
            float bayWidth=span*pitch;
            float center=(i*pitch-width*.5f)+bayWidth*.5f;
            // The center pressure plate hides the seam between suites.
            if (detail==0 && span>1 && i!=entry) {
                projection(wall,center,.14f,.19f,.66f,4.28f,Flashing,false);
                if (span==3)
                    for (float hand : {-1.f,1.f})
                        cladding(wall,.15f,center+hand*bayWidth*.25f,.074f,.66f,4.28f,Seal);
            }
            if (bays.index(5)==0) {
                cladding(wall,0,center,bayWidth,.61f,3.76f,glass(0x273f55));
                continue;
            }
            RGB lamp=bays.index(3) ? 0xffdbaf : 0xbadbff;
            int first=nextRoom(bays.index(4),previous);
            int suites=std::min(span,2);
            float pane=bayWidth/suites;
            for (int j=0;j<suites;++j) {
                previous=(first+j*(1+(i/3+side)%3))%4;
                float y=center+(j+.5f-suites*.5f)*pane;
                wall.interior({0,y,2.185f},RoomRead,uses[previous],pane,3.15f,
                              j==0 ? 3.25f : 2.24f,lot.streetSides[side==1]);
                unsigned draw=mixBits(lot.seed+side+31*i+j*13);
                if (!detail && i!=entry && draw%3==0)
                    rollerShade(wall,y,pane-.34f,3.56f,.34f+.19f*((draw>>4)%6),
                                Mat{draw&8 ? 0x847866u : 0x556570u,.86f});
            }
            if (detail>0) continue;
            cladding(wall,.06f,center,bayWidth-.34f,3.6f,3.69f,lit(lamp,2.9f));
            if (!desk && i!=entry && i>0 && i+span<count) {
                windowDesk(wall,center+pane*.24f,pane*.35f,lamp);
                desk=true;
            }
        }
        if (entry>=0) {
            float center=(entry+1.5f)*pitch-width*.5f;
            lobbyEntry(wall,center,accent,stone,detail);
            if (!detail) {
                for (float sign : {-1.f,1.f}) {
                    float run=width*.5f-sign*center-1.34f;
                    float y=center+sign*(1.34f+run*.5f);
                    projection(wall,y,run,.32f,.48f,.66f,Zinc);
                    cladding(wall,.095f,y,run,2.92f,3.03f,Seal);
                }
            }
        } else if (!detail) {
            projection(wall,0,width,.32f,.48f,.66f,Zinc);
            cladding(wall,.095f,0,width,2.92f,3.03f,Seal);
        }
        if (detail>0) return;
        projection(wall,0,width,.38f,4.28f,4.54f,stone);
        auto pier=[&](float y) {
            projection(wall,y,.34f,.3f,.66f,4.28f,stone,false);
            if (lot.streetSides[side==1]) {
                cladding(wall,.315f,y,.25f,.66f,1.14f,Zinc);
                cladding(wall,.315f,y,.048f,1.14f,4.28f,Seal);
            }
        };
        pier(.18f-width*.5f);
        for (int i=3;i<count;i+=3) pier(i*pitch-width*.5f);
        pier(width*.5f-.18f);
        if (bays.index(3)==0) {
            float y=(side==1 ? -1 : 1)*(width-.36f)*(.5f-1.5f/count);
            projection(wall,y,1.65f,.23f,.69f,3.97f,Seal);
            wall.poster({.25f,y,2.33f},{0,-1,0},bays.index(8),1.53f,3.06f,4);
        }
    });
    float x=size.x*.5f,y=size.y*.5f;
    g.quad({x,-y,ShopTop},{x+.5f,-y,ShopTop},{x+.5f,y,ShopTop},{x,y,ShopTop},Flashing);
}

// Folded sheet, with the drip edge below the pitched top. Keep the leading
// edge inside the half meter reveal, behind the campaign cabinets.
void rainHood(Geo wall,float y,float width,float z,float depth,Mat trim) {
    float a=y-width*.5f,b=y+width*.5f;
    V3 root{0,a,z},lip{depth,a,z-.12f},heel{depth,a,z-.205f};
    V3 run{0,b-a,0};
    wall.quad(root,lip,lip+run,root+run,trim,V2{len(lip-root),width}/sheetSize(trim));
    wall.quad(root,root+run,heel+run,heel,Seal);
    wall.tri(root,heel,lip,trim);
    wall.tri(root+run,lip+run,heel+run,trim);
    cladding(wall,depth,y,width,heel.z,lip.z,Flashing);
}

void sash(Geo wall,float y,float width,float sill,float head,Mat trim,unsigned pattern) {
    float hand=pattern&1 ? 1.f : -1.f;
    float stile=y+width*hand*.19f;
    if (sill<ShopTop+2.f) {
        reveal(wall.local({.032f,0,0}),y,width,sill,head,.19f,Flashing);
        cladding(wall,.222f,y,width+.13f,head+.064f,head+.13f,trim);
    } else {
        rainHood(wall,y,width+.14f,head,.36f+.035f*((pattern>>2)%4),trim);
    }
    projection(wall,stile,.078f,.167f,sill,head,trim,false);
    float transom=lerp(sill,head,.77f);
    cladding(wall,.143f,y,width,transom-.035f,transom+.035f,Seal);
    // Partially lowered blinds in the narrow pane, behind the sash.
    float blind=y+hand*width*.345f;
    float drop=(transom-sill)*(.24f+.13f*((pattern>>5)%5));
    rollerShade(wall,blind,width*.31f,transom,drop,Mat{pattern&2 ? 0xaa9778u : 0x677781u,.82f});
    cladding(wall,.073f,blind,width*.31f,transom-drop*.5f,transom-drop*.5f+.041f,trim);
}

// Tapered pressure caps catch the light on alternate returns. Offset the
// structural rhythm without adding a partial pier at either corner.
void fins(Geo wall,float width,int bays,float low,float high,Mat trim,
          std::uint32_t seed,bool podium) {
    int interval=podium ? 2+int((seed>>9)%3) : 4;
    int phase=seed%interval;
    float hand=seed&8 ? 1.f : -1.f;
    float depth=.23f+.056f*((seed>>5)%4);
    for (int i=1;i<bays;++i) {
        float y=width*(float(i)/bays-.5f);
        if ((i+phase)%interval || i+phase>=bays) {
            cladding(wall,.12f,y,.1f,low,high,Flashing);
            continue;
        }
        float half=podium ? .16f+.085f*((seed>>11)%4) : .15f;
        V3 a{0,y-half,low},b{depth,y+hand*half*.58f,low},c{0,y+half,low};
        V3 rise=Up*(high-low);
        wall.quad(a,b,b+rise,a+rise,Flashing);
        wall.quad(b,c,c+rise,b+rise,trim);
        wall.tri(a,c,b,Seal);
        wall.tri(a+rise,b+rise,c+rise,trim);
    }
}

// Fold a shadow lip back to the face of the glass below each projecting slab.
void soffit(Geo wall,float width,float depth,float z) {
    float a=width*.5f;
    wall.quad({0,a,z},{depth,a,z},{depth,-a,z},{0,-a,z},Seal);
}

// Wrap the street corners under the coping. At distance taper the back
// edges to meet the glass without separate return faces.
void cornerPosts(Geo street,float width,float low,float high,Mat trim,int detail) {
    for (float hand : {-1.f,1.f}) {
        Geo post=street.local({0,hand*width*.5f,0});
        V3 rise=Up*(high-low);
        auto fold=[&](V3 a,V3 b,Mat finish) {
            if (hand<0) std::swap(a,b);
            post.quad(a,b,b+rise,a+rise,finish);
        };
        float edge=detail ? 0 : .24f;
        V3 a{edge,-hand*.07f,low},b{.24f,hand*.24f,low},c{-.07f,hand*edge,low};
        fold(a,b,trim);
        fold(b,c,trim);
        if (detail) continue;
        fold({0,a.y,low},a,Seal);
        fold(c,{c.x,0,low},Seal);
        float left=hand>0 ? -.07f : -.24f,right=hand>0 ? .24f : .07f;
        post.quad({-.07f,right,low},{.24f,right,low},{.24f,left,low},{-.07f,left,low},Seal);
    }
}

// Return the floor flashing to the glass. At the diagonal banks the
// flashing terminates against the lift jamb instead of turning the corner.
void officeSlab(Geo wall,float width,float z,int side,bool cut,Mat spandrel,Mat trim,int detail) {
    float half=width*.5f;
    constexpr float depth=.15f;
    float a=-half-(cut && side%2 ? 0 : depth);
    float b=half+(cut && !(side%2) ? 0 : depth);
    cladding(wall,depth,(a+b)*.5f,b-a,z,z+.34f,spandrel);
    if (detail && side==2) return;
    wall.quad({0,half,z},{depth,b,z},{depth,a,z},{0,-half,z},Seal);
    if (detail) return;
    // A pale sloping sill above the darker face sheds rain past the gasket.
    wall.quad({0,-half,z+.4f},{depth,a,z+.34f},{depth,b,z+.34f},{0,half,z+.4f},trim);
    if (cut) {
        float end=side%2 ? a : b;
        V3 root{0,end,z},lip{depth,end,z};
        V2 repeat=V2{depth,.34f}/sheetSize(spandrel);
        if (side%2) wall.quad(root,lip,lip+Up*.34f,root+Up*.4f,spandrel,repeat);
        else wall.quad(lip,root,root+Up*.4f,lip+Up*.34f,spandrel,repeat);
    }
}

// A metal blade folded back to the glass, with a dark return.
void foldedBlade(Geo wall,float y,float width,float low,float high,Mat trim) {
    float hand=y>0 ? 1.f : -1.f;
    V3 a{0,y-.5f*width*hand,low},b{.27f,y-.19f*width*hand,low},c{0,y+.5f*width*hand,low};
    if (hand<0) std::swap(a,c);
    V3 rise=Up*(high-low);
    wall.quad(a,b,b+rise,a+rise,hand>0 ? trim : Seal);
    wall.quad(b,c,c+rise,b+rise,hand>0 ? Seal : trim);
}

// Lease divisions fall on paired glazing modules. The deep section takes
// the wind load, with a narrow replaceable pressure plate at its nose.
void officeFins(Geo wall,float width,int bays,float low,float high,Mat trim,bool frontage,bool cut,int detail) {
    float bay=width/bays;
    int spans=std::max(1,int(std::round(float(bays-2)/(frontage ? 3 : 4))));
    Mat jamb=steel(mixColor(Seal.color,trim.color,.38f),.48f);
    for (int i=0;i<=spans;++i) {
        float y=bay*(1+std::round(float(i)*(bays-2)/spans)-bays*.5f);
        if (detail) {
            // Keep the central pier or pair when the smaller caps fall away.
            if (std::abs(2*i-spans)<=1)
                foldedBlade(wall,y,.16f,low,high,trim);
            continue;
        }
        V3 a{0,y-.07f,low},b{.27f,y-.052f,low},c{.27f,y+.052f,low},d{0,y+.07f,low};
        V3 rise=Up*(high-low);
        wall.quad(a,b,b+rise,a+rise,jamb);
        wall.quad(b,c,c+rise,b+rise,trim);
        wall.quad(c,d,d+rise,c+rise,jamb);
        if (low==ShopTop) wall.quad(d,c,b,a,Seal);
        if (cut) wall.quad(a+rise,b+rise,c+rise,d+rise,trim);
    }
}

// The shade hangs inside the reveal, behind the glazing bar. Retain
// the tenant's original opening and view key across both levels of detail.
void officeSuite(Geo wall,float y,float width,float sill,float head,Mat trim,unsigned pattern) {
    reveal(wall.local({.032f,0,0}),y,width,sill,head,.104f,Flashing);
    // A pair of narrow lights per module. Leave the joint between
    // modules clear for the full-height posts.
    int modules=width>3.f ? 2 : 1;
    float module=width/modules;
    for (int i=0;i<modules;++i)
        projection(wall,y+module*(i+.5f-modules*.5f),.056f,.126f,sill,head,trim,false);
    if ((pattern&3)==0) return;
    float pane=module*.5f;
    float center=y+(pattern&4 ? 1 : -1)*(width-pane)*.5f;
    float drop=(head-sill)*(.16f+.105f*((pattern>>3)%4));
    rollerShade(wall,center,pane-.085f,head,drop,Mat{pattern&1 ? 0xb3a38du : 0x75858eu,.87f});
}

// Structural mullions sit in front of the tenant lights. The panels at each
// slab line are continuous so even an unoccupied floor catches headlights.
void curtain(Geo g,V2 size,float low,float high,Mat windows,Mat trim,RGB accent,
             std::uint32_t seed,int detail,const std::array<int,4>& uses,
             bool podium=false,bool openDeck=false,float cut=0,const Lot* office=nullptr) {
    int floors=std::max(1,int(std::round((high-low)/3.45f)));
    float pitch=(high-low)/floors;
    // The upper floors rely on the same occupied tile at all three distances.
    Mat backing=windows;
    if (detail<2) backing.glow*=podium ? .54f : .9f;
    int interval=7+int((seed>>12)%4);
    int transfer=0;
    if (!podium && floors>=6) {
        // Start the upper lease at a mechanical floor, or two storeys
        // below the roof on short shafts without a mechanical floor.
        transfer=std::min(interval-int(seed%3),floors-2);
        while (2*transfer+interval<floors) transfer+=interval;
        backing.metal+=.045f*((seed>>7)%4);
        backing.rough-=.035f*((seed>>5)%4);
        backing.color=mixColor(backing.color,trim.color,.16f);
        if (detail==2 && !cut) {
            float z=low+pitch*transfer;
            float band=(transfer+seed%3)%interval==0 ? .78f : .34f;
            wrappedWalls(g,size+V2{.21f,.21f},z,z+band,steel(mixColor(Seal.color,trim.color,.29f),.46f));
        }
    }
    if (!cut && !openDeck) roofDeck(g,size,high);
    if (detail==2 && podium) wrappedWalls(g,size+V2{.32f,.32f},high-.45f,high-.2f,lit(accent,3.5f));
    if (office && podium && detail<2)
        cornerPosts(g.local({size.x*.5f,0,0}),size.y,low,high-.38f,trim,detail);
    elevations(g,size,[&](Geo plane,float width,int side) {
        // Leave opposite corners open for the diagonal lift banks.
        width-=cut;
        Geo wall=cut ? plane.local({0,side%2 ? cut*.5f : -cut*.5f,0}) : plane;
        glazedWall(wall,width,low,high,floors,backing,seed+side,podium && detail==2,transfer);
        if (detail==2) return;
        Rng rooms{mixBits(seed+side+413)};
        unsigned rhythm=mixBits(seed+side);
        bool suites=podium && floors>1 && (rhythm&8);
        int bays=std::max(3,int(std::round(width/2.4f)));
        float bay=width/bays;
        // Keep the end bay clear for the riser on square corners.
        bool riser=!podium && !cut;
        int usable=bays-int(riser);
        int first=riser && seed%2==0 ? 1 : 0;
        Mat spandrel{mixColor(0x36434f,trim.color,podium ? .56f : .32f),.46f,.61f,0,Surface::Metal};
        bool frontage=office && (side==0 || (side%2 && office->streetSides[side==1]));
        bool approach=office && side!=2 && (podium || low<32.f);
        int previous=-1;
        for (int i=0;i<floors;++i) {
            float z=low+i*pitch;
            bool plant=i>0 && i+1<floors && (i+seed%3)%interval==0;
            if (plant) {
                // Set the intake back between two metal blades.
                cladding(wall,.052f,0,width,z,z+.78f,Seal);
                cladding(wall,.104f,0,width,z+.55f,z+.78f,trim);
                if (!detail) {
                    soffit(wall,width,.104f,z+.55f);
                    cladding(wall,.092f,0,width,z,z+.14f,spandrel);
                    cladding(wall,.076f,0,width,z+.31f,z+.37f,Flashing);
                }
            } else if (office && i && ((!detail && z<32.f) || (podium && i==1))) {
                officeSlab(wall,width,z,side,cut!=0,spandrel,trim,detail);
            } else if (!detail) {
                cladding(wall,.075f,0,width,z,z+.34f,spandrel);
                if (i>0 && (podium || z<32.f)) soffit(wall,width,.075f,z);
                if (podium) cladding(wall,.075f,0,width,z+.34f,z+.39f,Seal);
            } else if (transfer && i && (i==transfer || (i%4==0 && (!office || z<32.f)))) {
                cladding(wall,.075f,0,width,z,z+.34f,spandrel);
            }
            int span=std::min(usable,2+rooms.index(3));
            int start=first+rooms.index(usable-span+1);
            float y=bay*(start+(span-bays)*.5f);
            if (!podium && rooms.index(3)==0) continue;
            Mat room=windows;
            room.color=rooms.index(4) ? windows.color : 0xffd39c;
            room.glow=rooms.range(3.2f,5.6f);
            int interior=rooms.index(8);
            // Stagger late shifts by elevation, keeping tenants and their
            // lights in place when the fine framing drops away.
            bool streetLevel=podium || z<22.f;
            if (!streetLevel && (i+rhythm)%5!=0) continue;
            float sill=z+std::max(pitch*.15f,plant ? .82f : 0.f);
            float head=std::min(z+pitch*.88f,high-.4f);
            if (streetLevel || interior<3) {
                interior=nextRoom(interior%4,previous);
                float height=head-sill;
                bool single=span==2 && bay-.22f>=height*.72f;
                int panes=single || height<1.92f ? 1 : 2;
                int offset=(rhythm+i)%(span-panes+1);
                float center=bay*(start+offset+(panes-bays)*.5f);
                float opening=std::min(bay*panes-.22f,height*1.86f);
                wall.interior({.032f,center,(sill+head)*.5f},RoomRead,uses[interior%4],
                              opening,height,room.glow*.68f);
                if (!detail && approach && z<25.f)
                    officeSuite(wall,center,opening,sill,head,trim,mixBits(rhythm+i));
                if (suites && side!=2 && bays>=8) {
                    // Leave a dark bay between the main lobby and the quieter end suite.
                    float end=(center>0 ? -1 : 1)*(width*.5f-bay);
                    float endWidth=std::min(bay*2-.22f,height*1.86f);
                    wall.interior({.032f,end,(sill+head)*.5f},RoomRead,uses[(interior+1)%4],
                                  endWidth,height,1.76f);
                    if (!detail && approach)
                        officeSuite(wall,end,endWidth,sill,head,trim,mixBits(rhythm+i+71));
                }
                if (!office && !detail && ((podium && i<3 && side!=2) ||
                                            (!podium && i<2 && side==0 && low==15.f)))
                    sash(wall,center,opening,sill,head,trim,mixBits(rhythm+i));
                continue;
            }
            room.glow*=.64f;
            rentedBay(wall,.032f,y,bay*span-.22f,sill,head,room,interior);
        }
        float top=high-(cut ? 0 : .38f);
        if (approach) {
            if (!detail || (frontage && bays>=8 && (podium || cut)))
                officeFins(wall,width,bays,low,top,trim,frontage,cut!=0,detail);
        } else if (!detail) {
            fins(wall,width,bays,low,top,trim,rhythm,podium);
        }
        if (cut) return;
        if (riser) {
            float y=(width*.5f-.53f)*(seed%2 ? 1 : -1);
            if (office) {
                foldedBlade(wall,y,.98f,low,top,trim);
            } else {
                float edge=y+(y>0 ? -.34f : .34f);
                cladding(wall,.165f,y,.98f,low,high-.38f,Seal);
                if (detail) cladding(wall,.19f,edge,.3f,low,high-.38f,trim);
                else projection(wall,edge,.3f,.19f,low,high-.38f,trim,false);
            }
        }
        float inset=suites ? bay : 0;
        cladding(wall,.31f,0,width-2*inset,high-.32f,high-.19f,lit(accent,podium ? 3.5f : 2.1f));
    });
    if (detail<2 && !cut) ledge(g,size,.29f,high-.38f,high,trim,Seal,detail);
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

// Cut the top course from full metal sheets, keeping the seams plumb
// even on the short returns under the inclined roof.
void plantScreen(Geo g,V3 a,V3 b,float low,Mat trim) {
    Mat screen{mixColor(trim.color,0x39444d,.39f),.44f,.54f,0,Surface::Metal};
    float scale=sheetSize(screen),u=len(b.xy()-a.xy())/scale;
    g.panel({a.xy(),low},{b.xy(),low},b,a,screen,{0,0},{u,0},{u,(low-b.z)/scale},{0,(low-a.z)/scale});
}

// A raked mechanical floor with a continuous light along the high parapet.
void rake(Geo g,V2 size,float low,float high,RGB accent,Mat trim,int detail) {
    float x=size.x*.5f,y=size.y*.5f;
    float heel=std::max(low+1.f,lerp(low,high,.21f));
    g.quad({-x,-y,heel},{x,-y,heel},{x,y,high},{-x,y,high},RoofFelt,size/sheetSize(RoofFelt));
    elevations(g,size,[&](Geo wall,float width,int side) {
        float left=-width*.5f,right=width*.5f;
        float a=side==0 || side==3 ? heel : high;
        float b=side<2 ? high : heel;
        plantScreen(wall,{0,left,a-.46f},{0,right,b-.46f},low,trim);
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
    if (detail==2) wrappedWalls(g,size,band,high,lit(accent,3.8f));
    else walls(g,size,band,high,lit(accent,3.8f));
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

// The diagonal lift banks carry the transfer trusses between mechanical floors.
// Seven amber slots mark the reserve power guarantee on the trading floors.
void liftBank(Geo wall,float width,float low,float high,Mat trim,RGB accent,bool hotel,int detail) {
    float rise=high-low,rail=width*.18f,edge=(width-rail)*.5f;
    Mat casing{0x415369,.46f,.56f,.055f,Surface::Metal};
    cladding(wall,0,0,width,low,high,casing);
    float depth=detail==0 ? .56f : .12f;
    cladding(wall,depth,-edge,.36f,low+rise*.12f,high-.32f,lit(accent,5.6f));
    if (detail==2) return;
    for (float y : {-edge,edge}) {
        if (detail==0) projection(wall,y,rail,.51f,low,high,trim,false);
        else cladding(wall,.06f,y,rail,low,high,trim);
    }
    if (detail==1) return;
    float span=width-2*rail;
    float lintel=hotel ? high : high-4.4f;
    int bays=std::max(2,int(std::round((lintel-low)/12)));
    float pitch=(lintel-low)/bays;
    for (int i=0;i<bays;++i) {
        float z=low+i*pitch;
        float y=(i%2 ? 1 : -1)*(span*.5f-.19f);
        V3 a{.34f,y,z},b{.34f,-y,z+pitch};
        V3 flange{0,.19f,0};
        wall.quad(a-flange,a+flange,b+flange,b-flange,trim);
        V3 heel=flange*(y>0 ? -1 : 1);
        V3 back{-.34f,0,0};
        if (y>0) std::swap(a,b);
        wall.quad(a+heel,a+heel+back,b+heel+back,b+heel,Flashing);
    }
    if (hotel) {
        for (int i=0;i<3;++i)
            cladding(wall,.55f,edge+rail*(i-1)*.26f,rail*.12f,
                     low+rise*(.36f+i*.17f),high-.32f,lit(0xffdbac,3.6f));
    } else {
        cladding(wall,.09f,0,span,lintel,high,Seal);
        for (int i=0;i<7;++i) {
            float z=lintel+.36f+i*.56f;
            cladding(wall,.16f,0,span-.34f,z,z+.23f,lit(0xffb768,2.8f));
        }
    }
}

// Two clipped corners and a single inclined roof plane. The parapet shares
// its vertices with both the short returns and the long curtain walls.
void foldedRoof(Geo g,V2 size,float cut,float low,float shoulder,float high,float hand,
                Mat trim,RGB accent,bool hotel,int detail) {
    float x=size.x*.5f,y=size.y*.5f;
    V3 rim[]={{x,-y,0},{x,y-cut,0},{x-cut,y,0},{-x,y,0},{-x,cut-y,0},{cut-x,-y,0}};
    float heel=lerp(shoulder,high,.18f);
    for (V3& p : rim)
        p.z=lerp(heel,high,.5f+hand*(.31f*p.y/y-.19f*p.x/x));
    for (int i : {0,3}) {
        V3 a=rim[i],b=rim[i+1],c=rim[i+2],d=rim[(i+3)%6];
        float scale=sheetSize(RoofFelt);
        g.panel(a,b,c,d,RoofFelt,a.xy()/scale,b.xy()/scale,c.xy()/scale,d.xy()/scale);
    }
    for (int i=0;i<6;++i) {
        V3 a=rim[i],b=rim[(i+1)%6];
        V2 along=b.xy()-a.xy();
        float width=len(along);
        Geo wall=g.local({(a.xy()+b.xy())*.5f,0},heading(along)-Pi*.5f);
        if (i%3==1) liftBank(wall,width,low,shoulder,trim,accent,hotel,detail);
        bool line=detail<2 || i%3==(size.y>size.x ? 0 : 2);
        V3 lip=Up*(line ? .39f : 0);
        plantScreen(g,a-lip,b-lip,shoulder,trim);
        if (line) g.quad(a-lip,b-lip,b,a,lit(accent,5.4f));
        if (i%3!=1 && std::min(a.z,b.z)-shoulder>1.75f)
            cladding(wall,.055f,0,width-.9f,shoulder+.23f,shoulder+1.03f,Seal);
        if (detail>0) continue;
        for (float u=.8f;u<width-.3f;u+=1.45f) {
            float z=lerp(a.z,b.z,u/width);
            cladding(wall,.085f,u-width*.5f,.27f,shoulder,z-.47f,Seal);
        }
    }
}

// A lounge or late trading room on the wider side terrace. Keep the front
// apron clear for the campaign supports and the Crest landing.
void terraceRooms(Geo g,V2 size,int floors,Mat windows,Mat trim,std::uint32_t seed,
                  int detail,const std::array<int,4>& uses) {
    float top=floors*3.55f;
    windowStoreys(g,size,0,top,floors,windows,seed);
    roofDeck(g,size,top);
    Geo wall=g.local({size.x*.5f,0,0});
    cladding(wall,.25f,0,size.y,top-.23f,top-.12f,lit(0xffdcad,3.6f));
    if (!detail) ledge(g,size,.21f,top-.34f,top,trim,Seal,detail);
    int bays=std::max(2,int(std::round(size.y/4.25f)));
    float bay=size.y/bays;
    for (int i=0;i<floors;++i) {
        float sill=i*3.55f+.47f;
        int slot=(seed+i)%bays;
        float y=bay*(slot+.5f)-size.y*.5f;
        wall.interior({.035f,y,sill+1.3f},RoomRead,uses[(seed/7+i)%4],bay-.24f,2.6f,2.5f);
        if (detail) continue;
        cladding(wall,.075f,0,size.y,sill-.47f,sill,trim);
        cladding(wall,.09f,0,size.y,sill+2.12f,sill+2.2f,Flashing);
    }
    if (detail) return;
    for (int i=1;i<bays;++i)
        cladding(wall,.14f,bay*i-size.y*.5f,.15f,0,top-.34f,trim);
}

// This landing sits on the podium, below the lowest tower campaign bracket.
// The dry rooms have glazed guards. Exchange floors have backup plant.
void serviceDeck(Geo street,float width,float hand,Mat trim,bool hotel,int detail) {
    float span=std::min(12.f,width*.62f);
    float y=hand*(width-span)*.32f;
    Mat guard=hotel ? glass(0x425364) : steel(0x4b5863);
    if (detail==1) {
        cladding(street,2,y,span,0,.18f,trim);
        cladding(street,1.94f,y,span,.18f,1.22f,guard);
        return;
    }
    projection(street,y,span,2,0,.18f,trim,false);
    roofDeck(street.local({1,y,0}),{2,span},.18f,RoofFelt);
    projection(street,y,span,1.94f,.18f,1.14f,guard,false);
    projection(street,y,span,1.98f,1.14f,1.22f,Flashing);
    for (float side : {-1.f,1.f})
        cladding(street,1.97f,y+side*span*.24f,.085f,.18f,1.14f,trim);
    cladding(street,2.01f,y,span*.85f,.065f,.13f,lit(hotel ? 0xffc489 : 0x9bdcff,3));
    if (hotel) return;
    float unitY=y+hand*span*.24f;
    street.box({.86f,unitY,.83f},{.92f,2.4f,1.3f},Flashing);
    for (int i=0;i<4;++i)
        cladding(street,1.34f,unitY,2.14f,1.14f+i*.084f,1.19f+i*.084f,Seal);
}

void offices(Geo g,const Lot& lot,int detail) {
    V2 size=lot.size-V2{1,1};
    float h=lot.height;
    Rng mass{mixBits(lot.seed^0x1837ac1u)};
    bool court=lot.size.x>=54 && lot.size.y>=72 && h>=30;
    bool hotel=mass.index(3)==0;
    float podium=h>=26 ? 15.f : h>=15 ? 11.6f : h;
    Mat stone{mass.index(2) ? 0x858990u : 0x5c6975u,.52f,.16f,0,Surface::Concrete};
    Mat trim=steel(hotel ? 0xcead83 : mass.index(2) ? 0xaab6c1 : 0x576984,.31f);
    Rng finish{mixBits(lot.seed^0x43771cu)};
    RGB tintGlass=hotel ? mixColor(0xffcf9e,0xffede0,finish.value())
                        : mixColor(0x9acafa,0xe0f3ed,finish.value());
    Mat windows{tintGlass,finish.range(.34f,.47f),.19f,finish.range(2.8f,3.65f),OfficeTile};
    constexpr RGB lights[]={0x6ce8ff,0xb18aff,0x70cdff,0xff458b,0x98fff5};
    RGB accent=hotel ? 0xffb560 : lights[mass.index(5)];
    const auto& uses=hotel ? HotelRooms : ExchangeRooms;
    if (detail<2) lobby(g,size,stone,accent,lot,detail,uses);
    auto facade=[&](Geo frame,V2 span,float low,float high,std::uint32_t seed,float cut=0) {
        bool base=low==ShopTop;
        curtain(frame,span,low,high,windows,trim,accent,seed,detail,uses,base,base && court && detail<2,cut,&lot);
    };
    facade(g,size,ShopTop,podium,lot.seed);
    if (court && detail<2) exchangeCourt(g,size,podium,stone,windows,lot.seed);
    if (h==podium) return;

    float hand=mass.index(2) ? 1.f : -1.f;
    V2 shaft=court ? V2{24,48} : size-V2{10,6+3.f*mass.index(2)};
    // The gallery projects two metres. Leave it behind even the rear feet
    // of the folded campaign boards, 6.34 m back from the street face.
    V2 shift=court ? V2{-10,0} : V2{-3.65f,hand*(size.y-shaft.y)*.25f};
    int profile=h<30 ? 2 : mass.index(4);
    float rise=h-podium;
    // Replace only the taller profiles, whose distant caps already cost at
    // least the eighteen quads of the folded shaft, lift banks and roof.
    bool folded=rise>18.2f && profile!=0 && finish.index(3)!=0;
    float cut=folded ? std::min(6.4f,std::min(shaft.x,shaft.y)*finish.range(.19f,.28f)) : 0;
    if (detail<2 && !court && (hotel || lot.seed%3)) {
        if (rise>=7 && (lot.seed&4)) {
            float depth=(size.y-shaft.y)*.75f-1.35f;
            float y=-hand*((size.y-depth)*.5f-.36f);
            Geo wing=g.local({shift.x,y,podium},-hand*Pi*.5f);
            int floors=rise>14 && (lot.seed&8) ? 2 : 1;
            terraceRooms(wing,{depth,std::min(18.f,shaft.x*.83f)},floors,windows,trim,lot.seed,detail,uses);
        } else {
            Geo street=g.local({shift.x+shaft.x*.5f,shift.y-cut*.5f,podium});
            serviceDeck(street,shaft.y-cut,hand,trim,hotel,detail);
        }
    }
    if (folded) {
        Geo tower=g.local({shift,0});
        float shoulder=h-rise*finish.range(.2f,.31f);
        facade(tower,shaft,podium,shoulder,mixBits(lot.seed),cut);
        foldedRoof(tower,shaft,cut,podium,shoulder,h,hand,trim,accent,hotel,detail);
        return;
    }
    float crown=std::min(rise*.36f,profile==2 ? 4.2f : rise*mass.range(.13f,.23f));
    float shoulder=h-crown;
    float step=podium;
    if (profile>=2 && shoulder-podium>14) {
        // The hotel stacks retreat toward one corner. The radio tower steps
        // back on all sides, keeping its aerial over the structural core.
        step=lerp(podium,shoulder,profile==2 ? .61f : .76f);
        facade(g.local({shift,0}),shaft,podium,step,lot.seed+19);
        if (profile==2) shift+=V2{-shaft.x*.07f,shaft.y*.14f*hand};
        shaft={shaft.x*.76f,shaft.y*(profile==2 ? .6f : .7f)};
    }
    Geo tower=g.local({shift,0});
    facade(tower,shaft,step,shoulder,mixBits(lot.seed));
    crownRoof(tower.local(V3{},hand>0 ? 0 : Pi),shaft,shoulder,h,profile,accent,trim,detail);
}

void balconyStack(Geo wall,float y,float width,float low,float pitch,int count,
                  Mat trim,int detail) {
    if (detail && count>=5) {
        // Retain the two party walls at grazing angles as the rails drop out.
        for (float side : {-1.f,1.f}) {
            float end=y+side*width*.5f;
            V3 a{0,end,low},b{1.08f,end,low},rise=Up*(count*pitch-.06f);
            if (side>0) std::swap(a,b);
            wall.quad(a,b,b+rise,a+rise,trim);
        }
    }
    for (int floor=0;floor<count;++floor) {
        float sill=low+floor*pitch;
        if (detail==1) {
            if (count>=5) cladding(wall,1.06f,y,width,sill,sill+1.01f,glass(0x344854));
            else cladding(wall,.28f,y,width,sill,sill+.46f,trim);
            continue;
        }
        projection(wall,y,width,1.12f,sill,sill+.17f,Mat{0x9c9587,.72f,0,0,Surface::Concrete});
        projection(wall,y,width-.08f,1.06f,sill+.2f,sill+.94f,glass(0x344854),false);
        projection(wall,y,width,1.1f,sill+.94f,sill+1.01f,trim);
        // Keep each glass panel within reach of its two rail supports.
        int panes=int(std::ceil((width-.16f)/1.5f));
        for (int i=1;i<panes;++i) {
            float post=y+(width-.16f)*(float(i)/panes-.5f);
            cladding(wall,1.09f,post,.062f,sill+.17f,sill+.94f,trim);
        }
        cladding(wall,1.09f,y,width-.32f,sill+.17f,sill+.225f,Flashing);
    }
    if (detail==0) {
        for (float side : {-1.f,1.f})
            projection(wall,y+side*(width*.5f-.08f),.16f,1.08f,low,low+pitch*count-.06f,trim);
    }
}

// Frame the glass on the same half-bay grid as FacadeA. The projecting
// stone sill falls outwards, just clear of the balcony deck below it.
void apartmentBay(Geo wall,float y,float bay,float z,float pitch,float pane,unsigned pattern,int floor) {
    float sill=z+std::max(.29f,.09f*pitch),head=z+pitch-std::max(.36f,.1f*pitch);
    float opening=std::max(bay*.52f,pane+.04f);
    float depth=.17f+.025f*((pattern>>5)%3);
    Mat stone{pattern&1 ? 0xb1a696u : 0x959594u,.69f,0,0,Surface::Concrete};
    reveal(wall,y,opening,sill,head,depth,stone);
    // The black gasket masks the rest of the tile around a furnished room.
    if (pane>0) {
        cladding(wall,.016f,y,opening,sill,head,Seal);
        projection(wall,y,.075f,.12f,sill-.042f,head+.042f,Flashing,false);
    }
    unsigned shade=mixBits(pattern+floor);
    if (pitch>=3 && shade%3==0) {
        float drop=(head-sill)*(.21f+.09f*((shade>>8)%5));
        float hand=shade&8 ? 1.f : -1.f;
        rollerShade(wall,y+hand*opening*.25f,opening*.5f,head+.02f,drop,
                    Mat{shade&4 ? 0xa69780u : 0x68777au,.86f});
    }
}

void occupiedRooms(Geo g,V2 size,float low,float pitch,int floors,const Lot& lot,float hand,int detail) {
    bool setback=low>ShopTop;
    auto seed=setback ? mixBits(lot.seed) : lot.seed;
    bool market=lot.zone==Zone::Lantern;
    bool turn=lot.streetSides[0] || lot.streetSides[1];
    elevations(g,size,[&](Geo wall,float width,int side) {
        int bays=int(std::round(width/3));
        bool street=!setback && side==0;
        bool corner=side%2 && lot.streetSides[side==1];
        // Start one bay in from the stair or the end pier. At intersections
        // wrap the paired openings around the shop instead of along its front.
        bool fromRight=street ? hand>0 : side==3;
        int edge=fromRight ? bays-1 : 0;
        int levels=0,paired=0;
        if (!detail && !setback && pitch>=2.3f) {
            if (street && market) {
                levels=floors;
                if (!turn) paired=std::min(3,floors/3);
            } else if (street) levels=std::min(turn ? 1 : 3,(floors+1)/2);
            else if (corner) levels=market && floors>=5 ? 2 : 1;
        }
        auto center=[&](int bay) {return width*((bay+.5f)/bays-.5f);};
        int previous=-1;
        for (int i=0;i<floors;++i) {
            Rng rng{mixBits(seed^std::uint32_t(71*side+i))};
            int occupied=rng.index(6)<bays && rng.index(4)!=0 ? rng.index(bays) : -1;
            if (occupied<0 && i>=levels) continue;
            float z=low+pitch*i;
            float sill=z+.17f*pitch,head=z+rng.range(.56f,.87f)*pitch;
            float pane=clamp(1.54f,.74f*(head-sill),1.82f*(head-sill));
            bool framed=false;
            if (i<levels) {
                int count=std::min(bays-1,i<paired ? 2 : 1);
                for (int j=1;j<=count;++j) {
                    int bay=fromRight ? edge-j : j;
                    apartmentBay(wall,center(bay),width/bays,z,pitch,occupied==bay ? pane : 0,
                                 mixBits(seed+side*31+bay),i);
                    framed|=occupied==bay;
                }
            }
            if (occupied<0) continue;
            float y=center(occupied);
            int room=4+nextRoom(rng.index(4),previous);
            wall.interior({.032f,y,(sill+head)*.5f},RoomRead,room,pane,head-sill,
                          rng.range(1.65f,3.1f));
            if (detail>0 || framed || (street && occupied==edge)) continue;
            if (side%2==0 && i<3 && std::abs(y)<width*.5f-2.8f) {
                sash(wall,y,pane,sill,head,Flashing,rng.next());
            } else {
                cladding(wall,.074f,y,.085f,sill,head,Seal);
                cladding(wall,.053f,y,pane+.06f,head,head+.08f,Flashing);
                if (rng.index(2))
                    cladding(wall,.051f,y+pane*.35f,pane*.3f,sill,head,Mat{0x827467});
            }
        }
    });
}

// Leave the storefront backing at the parcel edge while recessing the upper
// wall for projecting balconies, flues and maintenance rails.
void shopBase(Geo g,V2 size,float recess,Mat finish,const Lot& lot,int detail) {
    elevations(g.local({recess*.5f,0,0}),size+V2{recess,0},[&](Geo wall,float width,int side) {
        if (side==2) return; // Fit the back to the loading doors.
        if (side==0 || (side%2 && lot.streetSides[side==1]))
            podiumWall(wall,width,finish,lot.seed+side,detail);
        else cladding(wall,0,0,width,Footing,ShopTop,finish);
    });
    roofDeck(g.local({(size.x+recess)*.5f,0,0}),{recess,size.y},ShopTop,Flashing);
}

void marketEntry(Geo wall,float door,float hand,Mat paint,RGB light,int detail) {
    cladding(wall,.034f,door,1.32f,Footing,2.48f,Seal);
    cladding(wall,.047f,door,1.1f,Footing,2.33f,paint);
    cladding(wall,.073f,door,.76f,1.54f,2.12f,lit(light,.79f));
    cladding(wall,.068f,door,.83f,2.37f,2.46f,lit(light,4.5f));
    if (detail) return;
    rainHood(wall,door,1.65f,2.72f,.23f,paint);
    cladding(wall,.056f,door,1.06f,.04f,.29f,Zinc);
    cladding(wall,.059f,door,.89f,1.48f,2.18f,Seal);
    cladding(wall,.088f,door,.76f,1.94f,1.978f,paint);
    cladding(wall,.065f,door+hand*.4f,.18f,1.01f,1.07f,Flashing);

    // The fuse box and feed were moved above the 2068 waterline.
    float meter=door+hand*1.03f;
    cladding(wall,.031f,meter,.065f,2.57f,ShopTop-.24f,Flashing);
    projection(wall,meter,.43f,.12f,2.02f,2.62f,Zinc);
    cladding(wall,.131f,meter,.29f,2.32f,2.51f,Seal);
    for (float z : {2.09f,2.15f,2.21f})
        cladding(wall,.132f,meter,.25f,z,z+.022f,Seal);
}

void marketExhaust(Geo wall,float y,float h,int detail) {
    // The casing clears the belt course within the 24 cm reveal.
    if (detail) {
        cladding(wall,.11f,y,.54f,3.68f,h,Zinc);
        cladding(wall,.11f,y,1.62f,2.73f,3.68f,Zinc);
    } else {
        projection(wall,y,.54f,.21f,3.68f,h,Zinc,false);
        wall.quad({.08f,y-.27f,h},{.21f,y-.27f,h},{.21f,y+.27f,h},{.08f,y+.27f,h},Zinc,
                  V2{.13f,.54f}/sheetSize(Zinc));
        projection(wall,y,1.62f,.22f,2.73f,3.68f,Zinc);
    }
    cladding(wall,detail ? .13f : .229f,y,1.35f,2.86f,3.55f,Seal);
    if (!detail)
        for (float z : {3.04f,3.27f})
            cladding(wall,.238f,y,1.35f,z,z+.065f,Zinc);
}

void marketSide(Geo wall,float width,float side,float h,Mat masonry,std::uint32_t seed,int detail,bool corner) {
    Rng rng{mixBits(seed^(side<0 ? 0xaa129u : 0x71c35u))};
    // Leave both end piers clear. The exhaust can occupy the middle or
    // rear bay, with the kitchen and delivery entrance sharing the rest.
    float span=width-2.46f;
    float bay=span/3;
    float rear=side*bay;
    bool rearDuct=rng.index(2);
    float door=rearDuct ? 0 : rear,window=-rear;
    if (rng.index(2)) std::swap(door,window);
    float hand=door>0 ? -1.f : 1.f;
    RGB light=rng.index(3) ? 0xffc283 : 0xffe1bd;
    constexpr RGB paint[]={0x954435,0x456061,0x697784,0x674741};
    Mat stain=masonry;
    stain.color=mixColor(masonry.color,0x353f42,rng.range(.36f,.72f));
    cladding(wall,.009f,0,span,Footing,1.78f,stain);
    cladding(wall,.018f,0,width,1.78f,1.9f,0x386989);
    Mat enamel=steel(paint[rng.index(std::size(paint))]);
    if (corner) {
        // Keep the back three metres for deliveries. The shop takes the
        // remaining bays and the kitchen exhaust stays on the alley side.
        marketEntry(wall,side*(span*.5f-1.28f),-side,enamel,light,detail);
        return;
    }
    marketEntry(wall,door,hand,enamel,light,detail);

    // Blank one complete apartment bay so the flue never cuts a window.
    int bays=int(std::round(width/3));
    float pitch=width/bays;
    float shaft=side*pitch*((rearDuct ? bays-2 : bays/2)+.5f-bays*.5f);
    if (detail) cladding(wall,.08f,shaft,pitch,ShopTop,h-.23f,masonry);
    else projection(wall,shaft,pitch,.08f,ShopTop,h-.23f,masonry,false);
    float travel=pitch*.5f-.4f;
    marketExhaust(wall,clamp(rearDuct ? rear : 0,shaft-travel,shaft+travel),h,detail);

    float pane=std::min(bay-.55f,rng.range(2.25f,3.65f));
    float head=rng.range(3.37f,3.94f);
    constexpr int rooms[]={6,7,8,9,11};
    cladding(wall,.028f,window,pane+.24f,1.96f,head+.13f,Seal);
    int room=rooms[rng.index(std::size(rooms))];
    wall.interior({.041f,window,(2.08f+head)*.5f},RoomRead,room,pane,
                  head-2.08f,rng.range(1.72f,2.64f));
    if (detail) return;
    reveal(wall.local({.041f,0,0}),window,pane,2.08f,head,.18f,Zinc);
    cladding(wall,.057f,window+pane*rng.range(-.2f,.2f),.095f,2.08f,head,Seal);
    cladding(wall,.06f,window,pane,head-.4f,head-.32f,Seal);
}

// Corner shops stop 1.32 m from each end of the upper wall. Dress the
// remaining masonry in courses with splayed jambs and a darker splash zone.
void cornerPier(Geo wall,float y,Mat masonry,std::uint32_t seed) {
    Rng stone{mixBits(seed)};
    constexpr float top=ShopTop-.24f;
    V3 rise=Up*(top-Footing);
    for (float side : {-1.f,1.f}) {
        V3 a{0,y+side*.60f,Footing},b{.16f,y+side*.53f,Footing};
        if (side>0) std::swap(a,b);
        float distance=len(b-a);
        float start=side>0 ? a.y : b.y-distance;
        wall.quad(a,b,b+rise,a+rise,masonry,V2{distance,-rise.z}/sheetSize(masonry),
                  V2{start,-Footing}/sheetSize(masonry));
    }
    Mat base{mixColor(masonry.color,0x394348,.58f),.68f,0,0,Surface::Concrete};
    float sill=stone.range(.48f,.67f);
    cladding(wall,.16f,y,1.06f,Footing,sill,base);
    int courses=4+stone.index(3);
    for (int i=0;i<courses;++i) {
        float z=lerp(sill,top,float(i)/courses);
        float next=lerp(sill,top,float(i+1)/courses);
        Mat block=masonry;
        block.color=tint(block.color,stone.range(.88f,1.09f));
        cladding(wall,.16f,y,1.06f,z,z+.028f,Seal);
        cladding(wall,.16f,y,1.06f,z+.028f,next,block);
    }
}

// The apartment tile has solid stone at each bay boundary. Fold a return
// over selected joints and cast a sloped drip above the ground floor.
void cornerStoreys(Geo wall,float width,float pitch,int floors,Mat masonry,Mat trim,std::uint32_t seed) {
    float half=width*.5f;
    int bays=int(std::round(width/3));
    float depth=.11f+.025f*((seed>>4)%4);
    float top=ShopTop+floors*pitch-.25f;
    int spacing=1+int(seed%3);
    for (int i=1;i<bays;++i) {
        if ((i+seed/3)%spacing) continue;
        float y=width*(float(i)/bays-.5f);
        projection(wall,y,.31f,depth,ShopTop,top,masonry,false);
        wall.quad({0,y-.155f,top},{depth,y-.155f,top},{depth,y+.155f,top},{0,y+.155f,top},Flashing);
    }
    for (int i=1;i<floors;++i) {
        float z=ShopTop+i*pitch;
        V3 a{0,-half,z+.1f},b{.21f,-half,z+.055f},c{.21f,-half,z-.065f};
        V3 run{0,2*half,0};
        wall.quad(a,b,b+run,a+run,Zinc,V2{.215f,2*half}/sheetSize(Zinc));
        cladding(wall,.21f,0,2*half,c.z,b.z,trim);
        V3 d{0,-half,c.z};
        wall.quad(d,d+run,c+run,c,Seal);
        wall.quad(a,d,c,b,trim);
        wall.quad(a+run,b+run,c+run,d+run,trim);
    }
}

// The parapet hides the bottom of the fan housing. At distance close
// the roof at the coping and omit the concealed faces of the well.
void apartmentRoof(Geo roof,V2 size,float z,float overhead,Mat masonry,float hand,
                   std::uint32_t seed,int detail) {
    Rng plant{mixBits(seed^0x824b5au)};
    float rim=plant.range(.31f,.68f);
    Mat skirt=steel(mixColor(masonry.color,Flashing.color,plant.range(.32f,.91f)),.51f);
    float deck=detail ? rim : 0;
    if (detail) {
        wrappedWalls(roof,size+V2{.16f,.16f},z-.23f,z+rim,skirt);
        roofDeck(roof,size+V2{.16f,.16f},z+rim);
    } else {
        roofDeck(roof,size,z);
        V2 inside=size-V2{.34f,.34f};
        ledge(roof,inside,.25f,z-.23f,z+rim,skirt,Seal,0);
        elevations(roof,inside,[&](Geo wall,float width,int) {
            cladding(wall.local({},Pi),0,0,width,z,z+rim,RoofFelt);
            cladding(wall,.27f,0,width+.5f,z+rim-.095f,z+rim,Zinc);
        });
    }
    // Leave a maintenance path around the plenum, clear of the rear flue.
    V2 casing{size.x*plant.range(.23f,.42f),std::min(size.y*plant.range(.47f,.7f),7.6f)};
    V2 offset{(size.x-casing.x)*plant.range(-.32f,.28f),-hand*(size.y-casing.y)*.24f};
    roofPlant(roof.local({offset,z+deck}),casing,overhead-.24f-deck,
              steel(mixColor(0x37404b,skirt.color,.36f),.56f),detail,true);
}

void housing(Geo g,const Lot& lot,int detail) {
    bool market=lot.zone==Zone::Lantern;
    bool ridge=lot.zone==Zone::Highbank;
    Rng rng{mixBits(lot.seed^0x431bd07u)};
    V2 size=lot.size-V2{2.36f,.48f};
    float overhead=market ? 1.8f : lot.height>=12 ? 1.45f : 0;
    float h=lot.height-overhead;
    constexpr RGB clay[]={0xa56351,0x894837,0xa0775e,0x954c3e,0x956459,0xb18a71};
    RGB brick=market ? clay[(lot.seed>>7)%std::size(clay)] : ridge ? 0x949681 : 0xba946e;
    Mat masonry{tint(brick,rng.range(.68f,1.14f)),.87f,0,0,Surface::Concrete};
    constexpr RGB shutters[]={0x8d312b,0xa64332,0x703b36,0x425a56};
    Mat trim=market ? lacquer(shutters[lot.seed%std::size(shutters)]) :
             ridge ? Mat{0x93849b,.53f,.1f,0,Surface::Concrete} : steel(0x425887);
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
    int storeys=floors-int(terrace);
    int transfer=0;
    if (storeys>=4) {
        // Zinc, brick and salt-stained stone under the same window grid.
        // Leave at least two complete storeys on either side of the belt.
        constexpr RGB facing[]={0x9aaaae,0xc5907d,0xd6c4a9,0x778b90,0xb0b4aa};
        RGB finish=facing[rng.index(std::size(facing))];
        rooms.color=mixColor(rooms.color,finish,rng.range(.44f,.82f));
        rooms.rough=rng.range(.31f,.49f);
        rooms.metal=rng.range(.06f,.18f);
        if (storeys>=6) transfer=std::min(12,storeys-2-rng.index(std::min(4,storeys-3)));
    }
    if (detail<2) shopBase(g,size,1.18f,masonry,lot,detail);
    windowStoreys(g,size,ShopTop,eaves,storeys,rooms,lot.seed,detail==2,transfer);
    if (terrace) {
        roofDeck(g,size,eaves);
        windowStoreys(attic,upper,eaves,h,1,rooms,mixBits(lot.seed));
    }
    if (transfer) {
        apartmentRoof(attic,upper,h,overhead,masonry,hand,lot.seed,detail);
        if (detail<2 || storeys>=9) {
            // Reinforce the change of cladding across both exposed flanks.
            // The belt slips behind the flue and the existing corner drips.
            float z=ShopTop+pitch*transfer;
            Mat belt=steel(mixColor(0x2b3943,trim.color,.32f),.38f);
            for (float side : {-1.f,1.f}) {
                Geo wall=g.local({0,side*size.y*.5f,0},side*Pi*.5f);
                cladding(wall,.095f,0,size.x,z-.22f,z+.18f,belt);
                if (detail) continue;
                soffit(wall,size.x,.095f,z-.22f);
                cladding(wall,.105f,0,size.x,z+.11f,z+.18f,Zinc);
            }
        }
    } else {
        roofDeck(attic,upper,h);
        Geo head=attic.local({-upper.x*.21f,-hand*upper.y*.18f,h});
        if (overhead>0)
            roofPlant(head,{3.4f,std::min(upper.y*.52f,5.6f)},overhead-.24f,masonry,detail);
    }
    if (detail==2) return;

    occupiedRooms(g,size,ShopTop,pitch,storeys,lot,hand,detail);
    if (terrace) occupiedRooms(attic,upper,eaves,pitch,1,lot,hand,detail);
    Geo street=g.local({size.x*.5f,0,0});
    Geo alley=g.local({-size.x*.5f,0,0},Pi);
    if (size.y>=20)
        serviceWall(alley,size.y,masonry,lot,detail,1,0,3.4f,2.86f,Mat{0x575c60,.49f,.05f});
    else {
        cladding(alley,0,0,size.y,Footing,ShopTop,masonry);
        if (!detail) serviceDoor(alley,0,market ? 1.55f : 3.4f,2.86f,steel(0x575c60));
    }
    float stair=hand*(size.y*.5f-1.5f);
    projection(street,stair,2.58f,.35f,ShopTop,eaves-.28f,masonry,false);
    if (market && !detail) {
        // The painted stair jambs carry through from the shop roof to the cornice.
        Geo face=street.local({.35f,stair,0});
        for (float side : {-1.f,1.f})
            projection(face,side*.73f,.32f,.1f,ShopTop,eaves-.28f,trim,false);
    }
    projection(street,0,size.y,.47f,eaves-.28f,eaves,trim);
    cladding(street,.5f,0,size.y-.46f,eaves-.21f,eaves-.1f,
             lit(market ? 0xff5238 : ridge ? 0xffc483 : 0xbb97ff,market ? 5.6f : 2.8f));
    float width=market ? size.y-3.34f : std::min(6.f,size.y*.42f);
    float offset=market ? -hand*1.5f : -hand*(size.y*.5f-width*.5f-.45f);
    if (pitch>=2.3f)
        balconyStack(street,offset,width,ShopTop+.04f,pitch,storeys,trim,detail);
    if (terrace)
        projection(street,0,size.y-.4f,.11f,eaves,eaves+.87f,glass(0x566171),false);
    if (!market && pitch>=2.3f)
        balconyStack(alley,-hand*(size.y*.5f-3.6f),5.4f,ShopTop,pitch,floors,trim,detail);
    for (int i=0;i<storeys;++i) {
        float z=ShopTop+pitch*i;
        Mat pane=(lot.seed+i)%3==1 ? glass() : lit(0xffcf94,2.7f);
        cladding(street,.38f,stair,.86f,z+pitch*.3f,z+pitch*.76f,pane);
        if (detail>0) continue;
        cladding(street,.365f,stair,.96f,z+pitch*.3f,z+pitch*.76f+.055f,Seal);
        cladding(street,.41f,stair,.9f,z+pitch*.6f,z+pitch*.6f+.075f,trim);
        // A folded metal drip slips under the stair light and tapers to the lip.
        V3 a{.35f,stair-.55f,z+pitch*.3f},b=a+V3{.2f,0,-.04f},c=a-Up*.12f;
        V3 run{0,1.1f,0};
        street.quad(a,b,b+run,a+run,Zinc,V2{.204f,1.1f}/sheetSize(Zinc));
        street.quad(c,c+run,b+run,b,trim);
        street.tri(a,c,b,trim);
        street.tri(a+run,b+run,c+run,trim);
    }
    for (float side : {-1.f,1.f}) {
        Geo party=g.local({0,side*size.y*.5f,0},side*Pi*.5f);
        bool corner=lot.streetSides[side>0];
        if (market) marketSide(party,size.x,side,h,masonry,lot.seed,detail,corner);
        else if (!corner) {
            // A tradesman's entrance on one return and a lower flat on the other.
            float bay=-side*size.x*.2f;
            if (side==hand) {
                if (!detail) marketEntry(party,bay,hand,ridge ? steel(0x445469) : trim,0xffdcad,ridge ? 1 : 0);
                else if (!ridge) cladding(party,.06f,bay,1.32f,Footing,2.48f,Seal);
            } else {
                float pane=std::min(size.x*.32f,3.8f);
                party.interior({.036f,bay,2.18f},RoomRead,4+lot.seed%4,pane,2.12f,1.95f);
                if (!detail) {
                    reveal(party.local({.036f,0,0}),bay,pane,1.12f,3.24f,.18f,Zinc);
                    projection(party,bay,.082f,.15f,1.12f,3.24f,trim,false);
                    rollerShade(party,bay+hand*pane*.25f,pane*.5f,3.24f,.39f+.14f*(lot.seed%6),
                                Mat{0xab9981,.86f});
                }
            }
        }
        if (detail) continue;
        for (float end : {-1.f,1.f}) {
            float y=end*(size.x*.5f-.63f);
            if (corner) cornerPier(party,y,masonry,lot.seed+(end>0));
            float cap=eaves-.25f;
            projection(party,y,1.2f,.16f,corner ? ShopTop : .04f,cap,masonry,!corner);
            if (corner)
                party.quad({0,y-.6f,cap},{.16f,y-.6f,cap},{.16f,y+.6f,cap},{0,y+.6f,cap},Flashing);
        }
        if (corner) cornerStoreys(party,size.x,pitch,storeys,masonry,trim,lot.seed);
        projection(party,0,size.x,.18f,ShopTop-.24f,ShopTop,trim);
        if (market)
            cladding(alley,.05f,side*(size.y*.25f+.46f),size.y*.5f-.92f,1.78f,1.9f,0x386989);
    }
    if (detail>0) return;
    if (!transfer) ledge(attic,upper,.08f,h-.23f,h,Flashing,trim,detail);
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
    Mat ceramic{tint(0xd6deda,rng.range(.76f,1.04f)),.41f,.12f,0,Surface::Concrete};
    Mat glazing{0xbdece7,.23f,.32f,3.8f,OfficeTile};
    int floors=int(std::round(h/4.2f));
    constexpr int topFloors=1;
    float step=h-4.2f*topFloors;
    V2 upper=size-V2{6,9};
    Geo penthouse=g.local({-1.5f,hand*3,0});
    if (detail<2) lobby(g,size,ceramic,0x54d9e8,lot,detail,LabRooms);
    windowStoreys(g,size,ShopTop,step,floors-topFloors-1,glazing,lot.seed,detail==2);
    roofDeck(g,size,step);
    windowStoreys(penthouse,upper,step,h,topFloors,glazing,mixBits(lot.seed));
    roofDeck(penthouse,upper,h);
    Geo stack=penthouse.local({-upper.x*.22f,hand*(upper.y*.5f-3.6f),h});
    machineFloor(stack,{upper.x*.42f,5.4f},0,2.72f,0x54d9e8,ceramic,detail);
    if (detail==2) return;

    // Group the lab benches between ceramic transfer floors. The intermediate
    // slab edges sit in shadow behind a folded metal skin.
    int group=3+int(lot.seed%3);
    Mat skirt{mixColor(0x31495a,ceramic.color,.27f),.38f,.48f,0,Surface::Metal};
    Mat underside=steel(0x394953);
    for (int i=1;i<=floors;++i) {
        bool top=i>floors-topFloors;
        float z=i==1 ? ShopTop+.98f : 4.2f*i;
        Geo slab=top ? penthouse : g;
        V2 floorSize=top ? upper : size;
        // The first soffit sits clear of the shop canopy flashing.
        bool belt=i>=floors-topFloors || (i-1)%group==0;
        ledge(slab,floorSize,.42f,z-(i==1 ? .91f : .98f),z,belt ? ceramic : skirt,underside,detail);
        elevations(slab,floorSize,[&](Geo wall,float width,int side) {
            if (i==1 || top) {
                bool marker=top || side==0;
                cladding(wall,.45f,0,width,z-.84f,z-.71f,marker ? lit(0x54d9e8,2.65f) : Seal);
            }
            if (i<floors-topFloors) return;
            int bays=int(std::round(width/2.4f));
            float bay=width/bays;
            // Carry the paired survey rooms up one service bay on each return.
            // Align the jambs with the existing pane grid and clear the riser.
            bool survey=!top && side%2 && group<floors-topFloors;
            int start=0;
            if (survey) {
                Rng rooms{mixBits(lot.seed+side)};
                start=1+rooms.index(bays-3);
                float y=bay*(start+1)-width*.5f;
                int previous=-1;
                for (int floor=group;floor<floors-topFloors;floor+=group) {
                    float sill=4.2f*floor+.32f;
                    int room=LabRooms[nextRoom(rooms.index(4),previous)];
                    wall.interior({.032f,y,sill+1.29f},RoomRead,room,
                                  2*bay-.22f,2.58f,rooms.range(1.45f,2.5f));
                    // The sill returns into the ceramic jambs. A single blind
                    // shades the instrument bench below the opening fanlight.
                    float opening=2*bay-.24f;
                    if (detail || sill>33.f) {
                        cladding(wall,.19f,y,opening,sill-.16f,sill,Flashing);
                        continue;
                    }
                    float head=sill+2.58f;
                    V3 left{.032f,y-opening*.5f,sill},run{0,opening,0},lip{.18f,0,-.045f};
                    wall.quad(left,left+lip,left+lip+run,left+run,Flashing);
                    cladding(wall,.212f,y,opening,sill-.32f,sill-.045f,underside);
                    soffit(wall.local({0,y,0}),opening,.212f,head);
                    cladding(wall,.212f,y,opening,head,head+.32f,underside);
                    projection(wall,y,.092f,.16f,sill,sill+2.58f,underside,false);
                    cladding(wall,.134f,y,opening,sill+1.97f,sill+2.06f,underside);
                    unsigned shade=mixBits(lot.seed+floor+side);
                    if (shade&3)
                        rollerShade(wall,y+(shade&4 ? 1 : -1)*opening*.25f,opening*.5f,
                                    sill+1.97f,.45f+.29f*((shade>>3)%4),Mat{0x829895,.78f});
                }
            }
            // Start above the street stations to leave their sashes clear.
            float low=top ? step : floors>3 ? 8.4f : ShopTop+.98f;
            for (int j=1;j<bays;++j) {
                bool jamb=survey && (j==start || j==start+2);
                if (!jamb && (detail || j%3!=1 || (survey && j==start+1))) continue;
                float y=bay*j-width*.5f;
                if (detail) cladding(wall,.23f,y,.24f,low,z-.98f,ceramic);
                else projection(wall,y,jamb ? .24f : .13f,jamb ? .23f : .18f,
                                low,z-.98f,jamb ? ceramic : Flashing,false);
            }
        });
    }
    // A pair of lit tide-record stations, opposite the opaque riser. The
    // first storey has less headroom between the retail and lab slabs.
    elevations(g,size,[&](Geo wall,float width,int side) {
        if (side==2) return;
        float center=side==0 ? -hand*width*.23f : (side==1 ? -1.f : 1.f)*width*.29f;
        int panes=side==0 ? 2 : 1;
        for (int j=0;j<panes;++j) {
            float y=center+(j-(panes-1)*.5f)*2.96f;
            wall.interior({.032f,y,6.6f},RoomRead,LabRooms[(side+j+lot.seed)%4],2.74f,1.58f,2.85f);
            if (detail==0) sash(wall,y,2.74f,5.81f,7.39f,ceramic,mixBits(lot.seed+side+j));
        }
    });
    Geo street=g.local({size.x*.5f,0,0});
    float core=hand*(size.y*.5f-4.6f);
    if (detail) {
        cladding(street,.31f,core,5.8f,ShopTop+.98f,step-.98f,ceramic);
        cladding(street,.46f,0,7.6f,8.06f,8.38f,steel(0x89bcb7));
    } else {
        projection(street,core,5.8f,.31f,ShopTop+.98f,step-.98f,ceramic,false);
        projection(street,0,7.6f,.46f,8.06f,8.38f,steel(0x89bcb7));
    }
    cladding(street,.48f,0,6.2f,8.12f,8.22f,lit(0x89bcb7,4.2f));
    if (detail>0) return;
    for (int i=0;i<3;++i) {
        float x=(i-1)*1.82f;
        stack.tube({x,0,2.72f},{x,0,3.82f},.38f,Flashing,8,false);
        stack.cone({x,0,3.81f},{x,0,4.17f},.42f,.29f,Seal,8);
    }
}

constexpr float RampRun=23.f;

// Each deck leaves the same opening at the back for a stacked series of ramps.
void rampDeck(Geo g,V2 size,float z,float pitch,bool last) {
    float x=size.x*.5f,y=size.y*.5f;
    float a=-x+2.5f,b=a+5.6f,run=std::min(RampRun,size.y-8);
    auto panel=[&](float left,float right,float start,float end) {
        V3 p{left,start,z},q{right,start,z},r{right,end,z},s{left,end,z};
        g.quad(p,q,r,s,RoofFelt,V2{right-left,end-start}/sheetSize(RoofFelt),p.xy()/sheetSize(RoofFelt));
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

// A launch canopy salvaged with its davits. The ribs are open along
// the stair landing so the sky still shows through from Quay Road.
void launchShelter(Geo roof,int detail) {
    const int segments=detail ? 4 : 8;
    auto arch=[](float t) { return V3{-2,2.5f*t,3.2f-.83f*t*t}; };
    constexpr V3 run{4,0,0},lip{0,0,.17f};
    for (int i=0;i<segments;++i) {
        V3 a=arch(2.f*i/segments-1),b=arch(2.f*(i+1)/segments-1);
        roof.quad(a,a+run,b+run,b,QuayEnamel);
        roof.quad(a-lip,b-lip,b+run-lip,a+run-lip,lit(0xffe7b9,.64f));
        roof.quad(a+run-lip,b+run-lip,b+run,a+run,WornBrass);
        roof.quad(b-lip,a-lip,a,b,Flashing);
    }
    for (float hand : {-1.f,1.f}) {
        float y=hand*2.29f;
        roof.box({0,hand*2.47f,2.28f},{4.02f,.11f,.19f},QuayEnamel);
        for (float x : {-1.63f,1.63f}) {
            V3 elbow{x,y,1.86f};
            roof.beam({x,y,-.08f},elbow,.19f,.22f,QuayEnamel);
            roof.beam(elbow-Up*.08f,{x,hand*1.42f,2.84f},.19f,.22f,QuayEnamel);
            if (detail) continue;
            roof.tube(elbow-V3{.13f,0,0},elbow+V3{.13f,0,0},.165f,WornBrass,8);
            roof.box({x,y,.13f},{.4f,.41f,.28f},Flashing);
        }
    }
}

void parking(Geo g,const Lot& lot,int detail) {
    V2 size=lot.size-V2{1,1};
    float h=lot.height;
    Rng rng{mixBits(lot.seed^0xda4310u)};
    Mat concrete{tint(0x91989a,rng.range(.78f,1.08f)),.75f,0,0,Surface::Concrete};
    Mat blue{0x567f92,.52f,.05f};
    Mat strip=lit(0x64d8ff,5.2f);
    int count=int(std::round(h/3.6f))-1;
    float pitch=(h-ShopTop)/count;
    float stair=(rng.index(2) ? 1 : -1)*(size.y*.5f-3.8f);
    Geo street=g.local({size.x*.5f,0,0});
    if (detail==2) {
        walls(g,size,Footing,h-.34f,Mat{0x435264});
        wrappedWalls(g,size,h-.34f,h,strip);
        roofDeck(g,size,h);
        cladding(street,.15f,stair,2.35f,ShopTop,h-.45f,lit(0xffc981,2));
        return;
    }
    lobby(g,size,concrete,strip.color,lot,detail,QuayRooms);
    Geo core=g.local({size.x*.5f-3.56f,stair,0});
    if (lot.seed==0x9e27b222u) launchShelter(core.local({0,0,h}),detail);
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

            // Overnight parking at West Quay. Keep the front row one bay
            // from the corner. Allow 6 m each for stalls and aisle past the ramp.
            const bool front=side==0 && i==0 && bays>=5;
            const bool end=side==(stair>0 ? 3 : 1) && size.y*.5f>RampRun*.5f+12;
            if (!front && !end) return;
            const int slot=end ? (bays-1+i)%bays : (stair>0 ? 1 : bays-2);
            float center=bay*(slot+.5f)-width*.5f;
            const bool van=i==0 && (end || (lot.seed&1));
            Geo space=wall.local({-3.2f,center,floor},van || i%2 ? 0 : Pi);
            const RGB paint=van ? 0xe7e1d6 : i%2 ? 0x9bbfd4 : 0xd67346;
            trafficShell(space,van ? 1 : 3,paint,2); // Fixed wheels, lights off.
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

// A bank of vertical roof lights. The deeper bars meet the rafters every
// third pane. The sheet above folds over their heads to shed water.
void northlightFrame(Geo wall,float width,float sill,float head,Mat trim,int detail) {
    if (detail==2) return;
    cladding(wall,.055f,0,width,head-.16f,head,Seal);
    if (detail) return;
    cladding(wall,.075f,0,width,sill,sill+.15f,trim);
    int panes=int(std::round(width/2.4f));
    for (int j=1;j<panes;++j) {
        float y=width*(float(j)/panes-.5f);
        if (j%3) cladding(wall,.045f,y,.105f,sill+.15f,head-.16f,Flashing);
        else projection(wall,y,.15f,.145f,sill,head,trim,false);
    }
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
    const auto& uses=hotel ? HotelRooms : QuayRooms;
    Mat facing{trim.color,.54f,.04f};
    if (detail<2) lobby(g,size,facing,accent,lot,detail,uses);
    float deck=hotel ? h-3.2f : h-std::min((h-ShopTop)*.3f,2.1f);
    // The sawtooth roof fully encloses the flat ceiling of a passenger hall.
    curtain(g,size,ShopTop,deck,windows,trim,accent,lot.seed,detail,uses,true,!hotel && detail==2);
    if (hotel) {
        V2 upper=size-V2{6,4};
        Geo suites=g.local({-1.5f,0,0});
        curtain(suites,upper,deck,h,windows,trim,accent,mixBits(lot.seed),detail,uses);
        if (detail==2) return;
        // Carry the terrace guard around both exposed returns. The bronze
        // privacy screens run out from suite bays to the rail posts.
        Geo rail=g.local({size.x*.5f-.38f,0,0});
        float span=size.y-.8f;
        auto guard=[&](Geo edge,float length) {
            cladding(edge,0,0,length,deck,deck+.92f,glass(0x63859b));
            if (detail) return;
            cladding(edge.local({},Pi),0,0,length,deck,deck+1.01f,glass(0x425766));
            cladding(edge,.035f,0,length,deck+.92f,deck+1.01f,Flashing);
            cladding(edge,.026f,0,length,deck,deck+.16f,QuayEnamel);
        };
        guard(rail,span);
        if (detail) return;
        float run=size.x-.76f;
        for (float sign : {-1.f,1.f})
            guard(rail.local({-run*.5f,sign*span*.5f,0},sign*Pi*.5f),run);
        guard(rail.local({-run,0,0},Pi),span);
        int bays=int(std::round(upper.y/2.4f));
        for (int j=0;j<=bays;++j) {
            float y=upper.y*(float(j)/bays-.5f);
            cladding(rail,.05f,y,.09f,deck,deck+.92f,trim);
            if (!j || j==bays || (j+lot.seed)%3) continue;
            V3 a{-4.12f,y,deck},b{0,y,deck},c=b+Up*1.28f,d=a+Up*2.14f;
            rail.quad(a,b,c,d,trim);
            rail.quad(d,c,b,a,trim);
            cladding(rail,.05f,y,.09f,deck+.92f,deck+1.28f,trim);
        }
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
        Geo light=g.local({0,b,0},Pi*.5f);
        northlightFrame(light,size.x,deck,h,trim,detail);
        if (detail>0) continue;
        rainHood(light,0,size.x,h,.25f,trim);
        for (float sign : {-1.f,1.f}) {
            float face=sign*(x+.04f);
            if (sign>0)
                g.quad({face,a,deck-.12f},{face,b,h-.12f},{face,b,h},{face,a,deck},lit(accent,5));
            else
                g.quad({face,b,h-.12f},{face,a,deck-.12f},{face,a,deck},{face,b,h},lit(accent,5));
        }
    }
}

// Seat the plant over a real ridge, with the curb buried in both slopes.
void coldStoreFans(Geo roof,int detail) {
    walls(roof,{9,4},-.61f,1.06f,Flashing);
    roofDeck(roof,{9,4},1.06f,Seal);
    for (int i=-1;i<=1;++i) {
        V3 base{2.94f*i,0,1.f};
        int sides=detail ? 8 : 16;
        roof.cone(base,base+Up*1.13f,1.42f,1.12f,Mat{0x94a3a1,.49f,.16f},sides,false);
        if (i==1) {
            // Missing hood exposes the impeller under the retaining ring.
            roof.tube(base+Up*1.14f,base+Up*1.06f,1.115f,Seal,sides,false);
            roof.tube(base+Up*.94f,base+Up*1.07f,1.14f,Seal,sides);
            if (detail) continue;
            for (int blade=0;blade<5;++blade) {
                Geo fan=roof.local(base+Up*1.09f,blade*Tau/5);
                fan.quad({.08f,-.09f,0},{.87f,-.35f,0},{1,.04f,0},{.08f,.09f,0},Flashing);
            }
            roof.tube(base+Up*1.05f,base+Up*1.28f,.22f,Zinc,10);
        } else {
            roof.cone(base+Up*1.12f,base+Up*1.83f,1.12f,.95f,Seal,sides,false);
            roof.cone(base+Up*1.8f,base+Up*2.18f,1.34f,.72f,Flashing,sides);
            if (!detail) roof.tube(base+Up*1.42f,base+Up*1.51f,1.11f,Zinc,sides,false);
        }
    }
}

void kilnFlue(Geo roof,int detail) {
    Mat clay{0x482f29,.86f,0,0,Surface::Concrete};
    walls(roof,{2.72f,2.72f},-.64f,7.55f,clay);
    ledge(roof,{2.72f,2.72f},.22f,7.55f,8.18f,Seal,Seal,detail);
    roofDeck(roof,detail ? V2{3.16f,3.16f} : V2{2.72f,2.72f},8.18f,Flashing);
    if (detail) return;
    for (float z : {.58f,3.7f,6.82f,7.35f})
        ledge(roof,{2.72f,2.72f},.085f,z,z+.13f,Flashing,Seal,0);
}

// A run of factory windows between the steel uprights. Vary the height of
// the inspection floor and the mix of wired glass, lit panes and intakes.
void worksGallery(Geo wall,float width,float rail,float eaves,Mat panel,Mat trim,bool cold,
                  std::uint32_t seed,int detail) {
    Rng rng{mixBits(seed^0x89af23u)};
    float clear=eaves-rail;
    if (clear<1.65f) return cladding(wall,0,0,width,ShopTop,eaves,panel);
    // The old firing halls have tall lights between masonry piers. On the
    // insulated sheds, a bank of air intakes takes the place of the end lights.
    bool firing=cold && panel.surface==Surface::Concrete;
    bool intake=cold && !firing && clear>4.8f && (seed&2);
    int bays=std::max(2,int(std::round(width/rng.range(5.1f,7.1f))));
    float pitch=width/bays;
    float height=std::min(clear-.85f,firing ? clear*.64f : rng.range(1.62f,2.58f));
    float sill=rail+.42f+(clear-height-.85f)*(intake ? .69f : rng.range(.02f,.48f));
    float head=sill+height;
    int rows=std::max(2,int(height/1.45f));
    Mat steelwork=firing ? panel : Mat{cold ? 0x43566bu : 0x4f3631u,.48f,.31f};
    float pier=firing ? .83f : intake ? .42f : .24f;
    float depth=firing ? .32f : .19f;
    Geo back=wall.local({-depth,0,0});
    if (detail) {
        // Merge the insulated sheets and keep just the two opening bands.
        cladding(wall,0,0,width,ShopTop,eaves,panel);
        cladding(wall,.052f,0,width-pier,sill,head,glass(0x354657));
        if (intake) {
            float span=std::max(1,bays/3)*pitch;
            float y=(seed&1 ? -1 : 1)*(width-span)*.5f;
            cladding(wall,.08f,y,span-pier,rail+.69f,eaves-.91f,Seal);
        }
    } else cladding(wall,0,0,width,ShopTop,rail,panel);
    for (int i=0;i<bays;++i) {
        float y=(i+.5f)*pitch-width*.5f;
        float pane=pitch-pier;
        Mat skin=panel;
        skin.color=tint(panel.color,rng.range(.94f,1.06f));
        int use=rng.index(6);
        int end=(seed&1) ? i : bays-i-1;
        bool stack=intake && end<std::max(1,bays/3);
        if (stack) use=0;
        float low=stack ? rail+.69f : sill;
        float high=stack ? eaves-.91f : head;
        Mat window=use==0 ? Seal : use<3 ? lit(cold ? 0xbadbe6 : 0xffcd92,1.38f)
                                         : glass(cold ? 0x38536a : 0x485056);
        if (firing && window.glow) window=lit(0xc99066,.62f);
        if (detail) {
            if (use==1 || use==2) cladding(wall,.08f,y,pane,low,high,window);
            if (firing && i) cladding(wall,.085f,y-pitch*.5f,pier,low,high,panel);
            continue;
        }
        // Both jambs extend back to the glass. The exposed head and sill
        // span only this opening, including where the two heights meet.
        cladding(wall,0,y,pitch,rail,low,skin);
        cladding(wall,0,y,pitch,high,eaves,skin);
        // A warm work floor behind the lower sash, with wired glass above.
        if (firing && window.glow && rows>=3) {
            float floor=height*2/rows;
            back.interior({0,y,low+floor*.5f},RoomRead,use==1 ? 12 : 14,pane,floor,1.68f);
            cladding(back,0,y,pane,low+floor,high,window);
        } else cladding(back,0,y,pane,low,high,window);
        float a=y-pane*.5f,b=y+pane*.5f;
        wall.quad({-depth,a,low},{0,a,low},{0,b,low},{-depth,b,low},Flashing);
        wall.quad({0,a,high},{-depth,a,high},{-depth,b,high},{0,b,high},Seal);
        if (!cold) rainHood(wall,y,pane,high+.14f,.43f,steelwork);
        if (use==0) {
            int slots=std::max(4,int((high-low)/.72f));
            float step=(high-low)/(slots+1);
            for (int j=1;j<=slots;++j) {
                float z=low+step*j;
                V3 root{-depth,a,z},lip=root+V3{depth+.17f,0,-step*.46f},run{0,pane,0};
                wall.quad(root,lip,lip+run,root+run,Zinc,{len(lip-root)/sheetSize(Zinc),pane/sheetSize(Zinc)});
            }
            if (stack) projection(back,y,.18f,depth+.23f,low,high,trim);
        } else {
            for (int j=1;j<rows;++j) {
                float z=sill+height*j/rows;
                cladding(back,.09f,y,pane,z,z+.087f,Seal);
            }
            for (float sign : {-1.f,1.f})
                cladding(back,.12f,y+sign*pane/6,.105f,sill,head,trim);
            if (use==1 || use==4)
                rollerShade(back,y+pane/3,pane/3,head,height*.53f,Mat{0x94a3a1,.62f});
        }
    }
    // A continuous folded hood bridges the posts between equal-height
    // windows. At the plant end it stops short of the taller air intakes.
    float excluded=intake ? std::max(1,bays/3)*pitch : 0.f;
    float center=(seed&1 ? 1 : -1)*excluded*.5f;
    if (detail) {
        float z=sill+height*(rows-1)/rows;
        cladding(wall,.13f,center,width-excluded-pier,z,z+.105f,Seal);
        return;
    }
    if (cold && !firing)
        rainHood(wall,center,width-excluded-pier,head+.14f,.43f,steelwork);
    for (int i=0;i<=bays;++i) {
        float y=i*pitch-width*.5f;
        float span=pier;
        if (i==0 || i==bays) {
            // Wrap 2 cm around the corner, clear of the side sheet.
            span=pier*.5f+.02f;
            y+=(i ? -1 : 1)*(span*.5f-.02f);
        }
        projection(back,y,span,depth+(intake ? .14f : .33f),rail,eaves-.27f,steelwork,false);
    }
}

// The side door and workbench share the existing six metre structural grid.
// Recess the light and the partially drawn screen behind the sash.
void worksWindow(Geo wall,float y,float head,bool cold,unsigned seed,int detail) {
    constexpr float sill=1.28f;
    float width=seed&1 ? 3.68f : 4.42f;
    wall.interior({.08f,y,(sill+head)*.5f},RoomRead,cold ? 12 : 14,width,head-sill,1.64f);
    if (detail) return;
    cladding(wall,.061f,y,width+.22f,sill-.13f,head+.12f,Seal);
    Geo frame=wall.local({.08f,0,0});
    reveal(frame,y,width,sill,head,.32f,Zinc);
    cladding(frame,.28f,y,.104f,sill,head,Flashing);
    float hand=seed&2 ? .25f : -.25f;
    rollerShade(frame,y+hand*width,width*.5f,head,(head-sill)*(.24f+.13f*((seed>>2)%4)),Zinc);
    cladding(frame,.22f,y,width,head-.44f,head-.37f,Seal);
    rainHood(wall,y,width+.24f,head+.19f,.54f,Flashing);
}

void workshops(Geo g,const City& city,const Lot& lot,int detail) {
    bool cold=lot.zone==Zone::Kiln;
    Rng rng{mixBits(lot.seed^0x6732a9u)};
    V2 size=lot.size-V2{1.84f,1.26f};
    float h=lot.height-.18f,half=size.x*.5f;
    int spans=cold ? (size.y>54 ? 2 : 1) : 1+rng.index(2);
    float width=size.y/spans;
    float rise=cold ? rng.range(1.2f,2.6f) : std::min(h-ShopTop-.55f,rng.range(1.35f,2.36f));
    float eaves=h-rise;
    float pitch=cold ? rng.range(.47f,.76f) : rng.range(.34f,.66f);
    constexpr RGB insulation[]={0xd9ddda,0x94a3a1,0xbec9c3,0x596d72,0xd2c8ae};
    bool firing=cold && (lot.seed==0x99a8f4ceu || (lot.seed>>5)%4==0);
    // Keep the original saddles under the fan bank and the kiln flue.
    // Elsewhere a glazed north face replaces the short pitch of each tooth.
    bool northlight=cold && lot.seed!=0x63935ae5u && lot.seed!=0x99a8f4ceu &&
                    (spans>1 || (firing && width>24.f));
    if (northlight) pitch=1.f;
    RGB paint=firing ? 0x633e35 : cold ? insulation[(lot.seed>>6)%std::size(insulation)] : 0x884d3a;
    Mat panel{tint(paint,rng.range(.78f,1.05f)),.53f,.04f};
    if (firing) panel={panel.color,.83f,0,0,Surface::Concrete};
    else if (cold) panel.surface=Surface::Metal;
    Mat trim=steel(firing ? 0x482f29 : cold ? 0x596776 : 0x553837);
    Mat roof{cold ? 0x8798a5u : 0x4f575eu,.51f,.77f,0,Surface::Metal};
    Geo street=g.local({half,0,0});
    Geo rear=g.local({-half,0,0},Pi);
    constexpr float apron=.92f;
    auto sheet=[&](Geo wall,float y,float z) {
        return wall.vertex({0,y,z},{1,0,0},V2{y,-z}/sheetSize(panel),panel);
    };
    if (detail==2) {
        // The loading apron steps out at shop level. Run the other sheets
        // straight down to the footing, including the rear gable.
        cladding(street,apron,0,size.y,Footing,ShopTop,panel);
        roofDeck(street.local({apron*.5f,0,0}),{apron,size.y},ShopTop,Flashing);
        for (float sign : {-1.f,1.f}) {
            Geo side=g.local({0,sign*size.y*.5f,0},sign*Pi*.5f);
            auto point=[&](float x,float z) { return sheet(side,-sign*x,z); };
            auto a=point(-half,Footing),b=point(half+apron,Footing);
            auto c=point(half+apron,ShopTop),d=point(half,ShopTop);
            auto e=point(half,eaves),f=point(-half,eaves);
            auto face=[&](auto i,auto j,auto k) {
                if (sign<0) side.face(i,j,k);
                else side.face(k,j,i);
            };
            face(a,b,c);
            face(a,c,d);
            face(a,d,e);
            face(a,e,f);
        }
        // Share eave vertices across both pitches and the wall below them.
        auto endWall=[&](Geo wall,float base,bool back) {
            auto foot=sheet(wall,-size.y*.5f,base);
            auto left=sheet(wall,-size.y*.5f,eaves);
            for (int i=0;i<spans;++i) {
                float a=width*(back ? spans-1-i : i)-size.y*.5f;
                float ridge=a+width*pitch;
                auto tip=sheet(wall,back ? -ridge : ridge,h);
                auto right=sheet(wall,back ? -a : a+width,eaves);
                wall.face(foot,right,left);
                wall.face(left,right,tip);
                left=right;
            }
            wall.face(foot,sheet(wall,size.y*.5f,base),left);
        };
        endWall(street,ShopTop,false);
        endWall(rear,Footing,true);
    } else {
        shopBase(g,size,apron,panel,lot,detail);
        elevations(g,size,[&](Geo wall,float length,int side) {
            if (side==0) return; // Cut the gallery into this face below.
            if (side==2 && cold && !detail && eaves>8.f) {
                cladding(wall,0,0,length,ShopTop,5.f,trim);
                foldedPanels(wall,-length*.5f,length*.5f,5.f,eaves,6.4f,panel,lot.seed,detail);
            } else if (side%2 && !detail && cold) {
                // Leave a real opening behind the two end sheets. The
                // adjacent return walls still meet on the parcel corners.
                float sill=eaves-1.85f;
                cladding(wall,0,0,length,ShopTop,sill,panel);
                cladding(wall,0,0,length,sill+1.1f,eaves,panel);
                for (float sign : {-1.f,1.f})
                    cladding(wall,0,sign*(length-1)*.5f,1,sill,sill+1.1f,panel);
            } else cladding(wall,0,0,length,ShopTop,eaves,panel);
        });
    }
    for (int i=0;i<spans;++i) {
        float a=width*i-size.y*.5f,b=a+width,ridge=a+width*pitch;
        // Continue the wall sheets up to the ridge, including the reversed rear face.
        auto gable=[&](Geo wall,float left,float right,float peak) {
            auto first=sheet(wall,left,eaves);
            auto last=sheet(wall,right,eaves);
            auto tip=sheet(wall,peak,h);
            wall.face(first,last,tip);
        };
        if (detail<2) {
            gable(street,a,b,ridge);
            gable(rear,-b,-a,-ridge);
        }
        g.quad({-half,a,eaves},{half,a,eaves},{half,ridge,h},{-half,ridge,h},roof,
               V2{size.x,len(V2{ridge-a,rise})}/sheetSize(roof));
        if (northlight) {
            Geo light=g.local({0,b,0},Pi*.5f);
            cladding(light,0,0,size.x,eaves,h,glass(firing ? 0x495c61 : 0x345467));
            northlightFrame(light,size.x,eaves,h,trim,detail);
        } else {
            g.quad({-half,ridge,h},{half,ridge,h},{half,b,eaves},{-half,b,eaves},roof,
                   V2{size.x,len(V2{b-ridge,rise})}/sheetSize(roof));
        }
        float bottom=eaves+.05f,head=eaves+rise*.72f;
        // Centre the opening under the two slopes on asymmetric roofs.
        float center=lerp((a+b)*.5f,ridge,.72f);
        if (!detail) cladding(street,.06f,center,width*.24f,bottom,head,Seal);
        Rng lamps{mixBits(lot.seed+std::uint32_t(i))};
        Mat clerestory=lamps.index(3) ? lit(cold ? 0xcce8ef : 0xffcc89,3.9f) : glass();
        cladding(street,.085f,center,width*.22f,bottom+.07f,head-.04f,clerestory);
        if (detail<2 && rise>1.65f)
            cladding(street,.13f,center,width*.22f,head-.41f,head-.325f,Seal);
        if (cold && detail<2) {
            Geo saddle=g.local({half-6.08f,ridge,h});
            if (lot.seed==0x63935ae5u && i==spans-1) coldStoreFans(saddle,detail);
            if (lot.seed==0x99a8f4ceu && i==0) kilnFlue(saddle,detail);
        }
        if (detail>0) continue;
        for (float end : {a,b}) {
            if (northlight && end==b) {
                cladding(street,.105f,b-.1f,.2f,eaves,h,trim);
                continue;
            }
            // Fold the barge flashing over the roof instead of burying the
            // inner half of a box beam in the gable.
            V3 left{.22f,a,eaves},right{.22f,ridge,h};
            if (end==b) { left=right; right={.22f,b,eaves}; }
            V3 fold{-.22f,0,0},lip=Up*.095f;
            street.quad(left-lip,right-lip,right,left,trim);
            street.quad(left+fold,left,right,right+fold,Flashing);
            street.quad(left-lip,left-lip+fold,right-lip+fold,right-lip,Seal);
            // Seat the standing seams over the rafters of the glazed roof.
            int panels=northlight ? int(std::round(size.x/2.4f)) : 0;
            float spacing=northlight ? 3*size.x/panels : 6.f;
            for (float x=northlight ? half-spacing : half-3.f;x>.13f-half;x-=spacing) {
                V3 start{x,left.y,left.z},finish{x,right.y,right.z},seam{.13f,0,.056f};
                g.quad(start,start+seam,finish+seam,finish,Flashing);
            }
        }
        if (rise>1.f)
            reveal(street.local({.085f,0,0}),center,width*.22f,bottom+.07f,head-.04f,.23f,Zinc);
        int panes=std::max(2,int(std::round(width*.22f/1.65f)));
        for (int j=1;j<panes;++j)
            cladding(street,.15f,center+width*.22f*(float(j)/panes-.5f),.09f,bottom,head,trim);
        V3 cap{0,ridge,h+.125f},run{half,0,0};
        for (float sign : {-1.f,1.f}) {
            V3 edge=cap+V3{0,sign*.225f,-.125f};
            if (northlight && sign>0) {
                V3 drip=edge-Up*.16f;
                g.quad(edge-run,edge+run,drip+run,drip-run,Flashing);
            }
            g.quad(cap-run*sign,cap+run*sign,edge+run*sign,edge-run*sign,Flashing);
        }
    }
    for (float sign : {-1.f,1.f}) {
        Geo side=g.local({0,sign*size.y*.5f,0},sign*Pi*.5f);
        cladding(side,.15f,0,size.x-.46f,eaves-.22f,eaves-.1f,lit(cold ? 0xffb84e : 0xff7842,3.4f));
    }
    if (detail==2) return;
    if (detail) wrappedWalls(g,size+V2{.24f,.24f},eaves-.27f,eaves,trim);
    else ledge(g,size,.12f,eaves-.27f,eaves,trim,Flashing,detail);
    float rail=std::min(5.4f,eaves-.38f);
    Mat lintel=steel(cold ? 0xd5a133 : 0x643428);
    if (detail) cladding(street,.08f,0,size.y,rail-.17f,rail,lintel);
    else projection(street,0,size.y,.48f,rail-.17f,rail,lintel);
    worksGallery(street,size.y,rail,eaves,panel,trim,cold,lot.seed,detail);
    // Cold stores split deliveries between the rear apron and both flanks.
    const City* yard=cold ? &city : nullptr;
    bool sideLoading=cold && size.x>=18;
    int docks=std::min(sideLoading ? 2 : 4,int(size.y/9));
    if (detail) {
        // Merge the loading sheets behind the doors in the middle distance.
        cladding(rear,0,0,size.y,Footing,ShopTop,panel);
        for (int j=0;j<docks;++j)
            cladding(rear,.08f,(j+.5f-docks*.5f)*7.2f,4.3f,Footing,4.1f,trim);
    } else serviceWall(rear,size.y,panel,lot,detail,docks,0,4.3f,4.1f,trim,yard);
    float gallerySill=std::max(6.7f,eaves*.53f);
    float galleryHead=gallerySill+(firing ? 2.24f : 1.74f);
    if (cold && eaves>10.f) {
        // The dispatch gallery looks down over the loading doors. Leave
        // the lower steelwork clear of the paired refrigeration mains.
        float span=std::min(size.y-3.f,7.2f*docks);
        cladding(rear,.035f,0,span,gallerySill,galleryHead,glass(firing ? 0x425358 : 0x334d61));
        if (!detail) {
            reveal(rear.local({.035f,0,0}),0,span,gallerySill,galleryHead,.29f,Zinc);
            cladding(rear,.12f,0,span,galleryHead-.55f,galleryHead-.43f,Seal);
            for (int j=1;j<docks*4;++j) {
                float y=span*(float(j)/(docks*4)-.5f);
                if (j%4) cladding(rear,.16f,y,.095f,gallerySill,galleryHead,Flashing);
                else projection(rear,y,.2f,.25f,gallerySill,galleryHead,trim,false);
            }
        }
    }
    for (float sign : {-1.f,1.f}) {
        Geo side=g.local({0,sign*size.y*.5f,0},sign*Pi*.5f);
        cladding(side,.04f,0,size.x,.1f,1.14f,trim);
        float sill=eaves-1.85f;
        float pane=cold && !detail ? -.21f : .055f;
        float span=size.x-2;
        cladding(side,pane,0,span,sill,sill+1.1f,glass(0x2c4051));
        if (cold && !detail) {
            V3 left{pane,-span*.5f,sill},right{pane,span*.5f,sill};
            V3 depth{-pane,0,0},up=Up*1.1f;
            side.quad(left,left+depth,right+depth,right,Flashing);
            side.quad(left+up,right+up,right+up+depth,left+up+depth,Seal);
            side.quad(left+depth,left,left+up,left+depth+up,trim);
            side.quad(right,right+depth,right+depth+up,right+up,trim);
            cladding(side,pane+.08f,0,span,sill+.72f,sill+.805f,Seal);
        }
        for (float y=3-half;y<half-1.6f;y+=6) {
            bool litBay=rng.index(4)==0;
            if (litBay)
                cladding(side,pane+.03f,y,3.12f,sill+.12f,sill+.96f,lit(0xffe2bf,2.75f));
            if (litBay) cladding(side,pane+.12f,y,.115f,sill,sill+1.1f,trim);
            if (detail) continue;
            float recess=cold && y>3-half ? pane : 0.f;
            projection(side.local({recess,0,0}),y-2.8f,.18f,.21f-recess,.05f,eaves,Flashing,false);
        }
        bool corner=lot.streetSides[sign>0];
        unsigned flank=mixBits(lot.seed+(sign>0 ? 5 : 9));
        if (corner || sideLoading) {
            // A shutter every third span below the clerestory. Leave the
            // first span for the drain and skip the short end span.
            float start=9.f;
            if (!corner && sign<0 && size.x>=24)
                start=6.f*std::floor((size.x-5.8f)/6.f)-3.f;
            const float first=start+(size.x>=18 && (flank&1) ? 6.f : 0.f);
            const float head=std::min(sill-.37f,cold ? 4.2f : 3.5f);
            for (float y=first-half;y+2.8f<half;y+=18) {
                if (detail==0) serviceDoor(side.local({SideMount,0,0}),y,4.1f,head,trim,yard);
                else {
                    cladding(side,.09f,y,4.36f,cold && lot.base.z>6.f ? Footing : -.18f,head,trim);
                    cladding(side,.12f,y,1.48f,head+.07f,head+.16f,lit(0xffdbab,3));
                }
                if (!corner) break;
            }
            float window=first==start ? start+6.f : start;
            if (window+2.8f<size.x)
                worksWindow(side,window-half,std::min(sill-.34f,3.68f),cold,flank,detail);
            // On tall halls the shift supervisor has a view of the apron
            // from the same floor as dispatch, above the first shutter.
            if (cold && galleryHead+2.f<sill && first+2.8f<size.x && (corner || sign>0)) {
                float y=first-half;
                cladding(side,.05f,y,5.34f,gallerySill,galleryHead,glass(0x334d61));
                if (!detail) {
                    rainHood(side,y,5.4f,galleryHead+.17f,.41f,trim);
                    cladding(side,.09f,y,5.34f,galleryHead-.55f,galleryHead-.43f,Seal);
                    cladding(side,.14f,y,.125f,gallerySill,galleryHead,Flashing);
                }
            }
        } else if (size.x>11.8f) {
            worksWindow(side,9.f-half,std::min(sill-.34f,3.68f),cold,flank,detail);
        }
        if (detail>0) continue;
        side.tube({.43f,1-half,Footing},{.43f,1-half,eaves-.2f},.12f,Flashing,6,false);
        projection(side,1-half,.68f,.56f,eaves-.4f,eaves,trim);
    }
    if (detail>0) return;
    for (float y=4-size.y*.5f;y<size.y*.5f;y+=9) {
        cladding(street,.501f,y,.46f,rail-.17f,rail,Seal);
        cladding(street,.518f,y,.31f,rail-.13f,rail-.04f,lit(0xffdfa7,5.7f));
    }
    if (cold) {
        for (float z : {5.1f,5.58f})
            rear.tube({.6f,-size.y*.46f,z},{.6f,size.y*.46f,z},.18f,Flashing,6);
        for (float y=2-size.y*.5f;y<size.y*.5f;y+=9)
            projection(rear.local({-.03f,0,0}),y,.16f,.91f,4.83f,5.85f,trim);
    }
}

} // namespace

void buildingGeometry(Tile& out,const City& city,const Lot& lot,int detail) {
    if (out.mesh.layout || lot.landmark!=Landmark::None) return;
    Geo g{out.mesh,pose(lot.base,lot.yaw)};
    switch (lot.zone) {
    case Zone::Skyport:
    case Zone::Speedway:
    case Zone::Crown: offices(g,lot,detail); break;
    case Zone::Lantern:
    case Zone::Northline:
    case Zone::Highbank: housing(g,lot,detail); break;
    case Zone::WestQuay: waterfront(g,lot,detail); break;
    case Zone::Breakwater:
    case Zone::Kiln: workshops(g,city,lot,detail); break;
    case Zone::Helix: laboratories(g,lot,detail); break;
    }
}
} // namespace night

#include "NSMesh.h"

namespace night {

// These are the outer limits of the entire superstructure, including the rings.
// The ferry slip faces the Kiln power exchange. On the eastbound run out
// of Crown the receiver stands just south of the approach across the water.
static constexpr Lot Peaks[] = {
    {{{ 1010, -300,6},{ 94, 94},0,876},Zone::Helix},
    {{{  783, -612,6},{ 70, 72},0,417},Zone::Helix},
    {{{ 1020, -540,6},{ 68, 64},0,247},Zone::Helix},
    {{{ 2018,-1120,6},{120,120},0,594},Zone::Helix},
    {{{ 1100, 1160,6},{ 86,112},0,623},Zone::Kiln},
    {{{  976, 1490,6},{ 84, 94},0,287},Zone::Kiln},
    {{{ 1940, 1920,6},{ 96,110},0,396},Zone::Kiln},
    {{{ 2490,  595,6},{ 86,108},0,341},Zone::Kiln},
    {{{ 1860, 2340,6},{ 72, 72},0,312},Zone::Kiln},
    {{{-1800, -300,6},{ 60, 66},0,486},Zone::Crown},
    {{{-2340, -270,6},{100,104},0,748},Zone::Crown},
    {{{-1850,-1040,6},{ 92, 94},0,541},Zone::Crown},
    {{{-2470,  910,6},{ 88, 88},0,278},Zone::WestQuay},
    {{{-2200, 1690,6},{ 88,104},0,315},Zone::WestQuay},
    {{{  315,-1080,6},{ 86, 90},0,365},Zone::Northline},
};
static constexpr Mat Rib=steel(0x596e80), Casing=steel(0x303c50);
static constexpr float TrimHeight=134; // Includes the upper decks of Crown Gallery.
static constexpr Mat Obstruction=lit(0xff4135,9);

static bool overlapsSite(V2 center,V2 half,const Lot& other) {
    V2 d=other.base.xy()-center;
    V2 x=dir(other.yaw)*(other.size.x*.5f), y=right(dir(other.yaw))*(other.size.y*.5f);
    return std::abs(d.x)<half.x+std::abs(x.x)+std::abs(y.x)
        && std::abs(d.y)<half.y+std::abs(x.y)+std::abs(y.y);
}

static bool vacant(const City& city,V2 p,V2 half) {
    // Keep eight metres clear for service yards and the triangulated quay edge.
    half+=V2{8,8};
    if (std::abs(p.x)+half.x>=3200 || std::abs(p.y)+half.y>=2700 || terrainAt(p)!=6) return false;
    // Lots are indexed by center. The station's half diagonal is just under
    // 80 m, also enough to reach the midpoint of a passing ridge span.
    constexpr float reach=80;
    const int x0=cellCoord(p.x-half.x-reach), x1=cellCoord(p.x+half.x+reach);
    const int y0=cellCoord(p.y-half.y-reach), y1=cellCoord(p.y+half.y+reach);
    for (int y=y0;y<=y1;++y) for (int x=x0;x<=x1;++x) {
        auto it=city.cells.find(cellKey(x,y));
        if (it==city.cells.end()) continue;
        for (int id : it->second.lots)
            if (overlapsSite(p,half,city.lots[id])) return false;
        for (Span s : it->second.spans) {
            const Road& road=city.roads[s.road];
            V2 a=road.path[s.segment].xy()-p, b=road.path[s.segment+1].xy()-p;
            float margin=road.edgeRadius()+(road.kind==Street::Ridge ? 66 : 12);
            if (std::min(a.x,b.x)<half.x+margin && std::max(a.x,b.x)>-half.x-margin &&
                std::min(a.y,b.y)<half.y+margin && std::max(a.y,b.y)>-half.y-margin) return false;
        }
    }
    for (int i=-8;i<=8;++i) {
        float t=i/8.f;
        for (float sign : {-1.f,1.f})
            if (terrainAt(p+V2{half.x*sign,half.y*t})!=6 ||
                terrainAt(p+V2{half.x*t,half.y*sign})!=6) return false;
    }
    return true;
}

// Protect the split Exchange from the bridge, the ridge turnout and the
// western portal. Leave the original coast low around the working landmarks.
static bool keepOpen(V2 p) {
    if (std::abs(p.x)<560 && p.y>-820) return true;
    if (p.x<0 && p.x>-1640 && p.y>180) return true;
    if (p.y>-1240 && p.y<-400 && std::abs(p.x+1390)<220) return true;
    if (p.y>-1450 && p.y<-476 && std::abs(p.x+1750-(p.y+1450)*.35f)<88) return true;
    if (p.y>-495 && p.y<240 && std::abs(p.x+1410-(p.y+476)*.44f)<195) return true;
    if (p.y>-800 && p.y<-300 && std::abs(p.x-1450)<135) return true;
    if (p.x>0 && p.x<900 && p.y>1110 && p.y<1450) return true;
    return false;
}

static void stripe(Geo wall,float y,float z,float width,float height,Mat m,float depth) {
    V3 a{depth,y-width*.5f,z-height*.5f}, b=a+V3{0,width,0};
    wall.quad(a,b,b+Up*height,a+Up*height,m);
}

static void louvers(Geo wall,float depth,float width,float z,float pitch) {
    for (int j=-2;j<=2;++j) {
        V3 a{depth,-width*.5f,z+j*pitch},b=a+V3{0,width,0};
        V3 lip{.18f,0,-.15f},bottom=Up*-.24f;
        wall.quad(a,a+lip,b+lip,b,Rib);
        wall.quad(a+lip,a+bottom,b+bottom,b+lip,Casing);
    }
}

// Splay both jambs so the lit return is visible head on. The roof plate
// caps the shaft and the lobby casing closes it at pavement level.
static void liftCore(Geo side,float left,float rightEdge,float lo,float hi,Mat reveal) {
    float width=rightEdge-left;
    float depth=std::min(3.6f,width*.38f);
    V3 a{0,left,lo},b{-depth,left+width*.28f,lo};
    V3 c{-depth,rightEdge-width*.14f,lo},d{0,rightEdge,lo};
    V3 rise=Up*(hi-lo);
    side.quad(a,b,b+rise,a+rise,reveal);
    side.quad(b,c,c+rise,b+rise,steel(0x192636));
    side.quad(c,d,d+rise,c+rise,Rib);
}

// Project a chamfered surround from the curtain wall. The recessed room,
// deep sill and blind move against one another when passing on a viaduct.
static void windowBay(Geo side,float u,float z,float width,float height,int room,float power) {
    Geo bay=side.local({.03f,u,z});
    float y=width*.5f,h=height*.5f;
    V3 a{0,-y,-h},b{0,y,-h},c{0,y,h},d{0,-y,h};
    V3 l{.52f,-y-.13f,-h-.12f},r{.52f,y+.13f,-h-.12f};
    V3 rise=Up*(height+.24f);
    bay.interior({},{0,-1,0},room,width,height,power);
    bay.quad(a,l,r,b,Rib);
    bay.quad(d,c,r+rise,l+rise,Casing);
    bay.quad(a,d,l+rise,l,Rib);
    bay.quad(b,r,r+rise,c,Casing);
    if (room&1) stripe(bay,0,h*.69f,width+.05f,.62f*h+.06f,steel(0x60717a),.09f);
    else stripe(bay,-y*.33f,0,.14f,height+.18f,Casing,.34f);
}

static void nightFloors(Geo side,float w,float lo,float hi,int floors,int bays,
                        int left,int rightEdge,int transfer,Rng phase,int detail,bool apartments) {
    float pitch=w/bays,storey=(hi-lo)/floors;
    // A tenant occupies a pair of neighbouring bays or the same bay on
    // consecutive floors. Keep the lift shaft and transfer plant dark.
    for (int floor=2+phase.index(4);floor<floors-1;floor+=5+phase.index(5)) {
        bool rightWing=rightEdge<bays && phase.index(2);
        int start=rightWing ? rightEdge : 0, end=rightWing ? bays : left;
        int first=start+phase.index(end-start);
        bool upstairs=first+1==end || phase.index(2);
        int count=1+phase.index(3);
        RGB color=apartments || phase.index(3) ? 0xffcf98 : 0xbceaff;
        float power=phase.range(.85f,2.1f);
        for (int k=0;k<count;++k) {
            int level=floor+(upstairs ? k : k/2);
            if (level>=floors-1 || level==transfer || level==transfer+1) continue;
            float u=(first+(upstairs ? 0 : k%2)+.5f)*pitch-w*.5f;
            float z=lo+storey*(level+.5f);
            float height=storey*phase.range(.43f,.69f);
            float light=power*phase.range(.54f,1.05f);
            int room=(apartments ? 4 : 0)+phase.index(4);
            if (!detail && z<TrimHeight && !k)
                windowBay(side,u,z,pitch*.78f,height,room,light*2.1f);
            else stripe(side,u,z,pitch*.72f,height,lit(color,light),.1f);
        }
    }
}

// Face normals point out. The window tile is phased by floor and bay so the
// same occupied rooms stay lit across all three detail levels.
static void storeys(Geo g,V2 size,float lo,float hi,Mat wall,unsigned seed,int detail) {
    float x=size.x*.5f,y=size.y*.5f;
    if (g.mesh.layout) {
        if (lo>=0) return;
        g.fixture(size,hi-lo,Up*lo);
    } else g.quad({-x,-y,hi},{x,-y,hi},{x,y,hi},{-x,y,hi},Casing);
    bool apartments=wall.surface==Surface::FacadeA;
    float nx=apartments ? 16 : 40, ny=apartments ? 12 : 40;
    int floors=std::max(1,int(std::round((hi-lo)/(apartments ? 3.4f : 4.1f))));
    // A double-height mechanical floor links both wings at the same level
    // around the block. Stagger its height between neighbouring towers.
    Rng plan{mixBits(seed)};
    int transfer=floors>=25 ? int(floors*plan.range(.44f,.78f)) : -2;
    int axis=size.x>size.y ? 1 : 0;
    bool paired=floors>=45 && plan.index(3)==0;
    Mat reveal=lit(wall.color,plan.range(.035f,.16f));
    for (int i=0;i<4;++i) {
        float w=i%2 ? size.x : size.y, a=w*.5f;
        int bays=std::max(1,int(std::round(w/(floors>=20 ? 3.6f : 3.f))));
        Geo side=g.local({dir(i*Pi*.5f)*(i%2 ? y : x),0},i*Pi*.5f);
        if (lo<0 && (detail<2 || g.mesh.layout))
            solidBox(side,{.27f,0,1.84f},{.79f,w-.28f,4.6f},Casing);
        if (g.mesh.layout) continue;
        Rng phase{mixBits(seed+i)};
        V2 uv{phase.index(int(nx))/nx,phase.index(int(ny))/ny};
        float span=hi-lo;
        Mat glazing=wall;
        if ((i+seed)%2) glazing.glow*=.62f;
        auto wing=[&](int start,int end,Mat m) {
            float u=w*start/bays-a,v=w*end/bays-a;
            V2 l=uv+V2{start/nx,0},r=uv+V2{end/nx,0},down{0,floors/ny};
            side.panel({0,u,lo},{0,v,lo},{0,v,hi},{0,u,hi},m,l+down,r+down,r,l);
        };
        int left=bays,rightEdge=bays;
        if (floors>=20 && bays>=7 && (i%2==axis || paired)) {
            int shaft=std::max(2,int(std::round(bays*.29f)));
            int shortWing=std::max(2,bays/4);
            left=(seed&1) ? shortWing : bays-shaft-shortWing;
            rightEdge=left+shaft;
            Mat shadow=glazing;
            shadow.glow*=.46f;
            wing(0,left,left==shortWing ? shadow : glazing);
            liftCore(side,w*left/bays-a,w*rightEdge/bays-a,lo,hi,reveal);
            wing(rightEdge,bays,left==shortWing ? glazing : shadow);
        } else wing(0,bays,glazing);
        if (transfer>=0) {
            float storey=span/floors,z=lo+storey*(transfer+1);
            unsigned corner=(i+seed)%4;
            if (detail<2 || corner<2) {
                stripe(side,0,z,w,storey*2,Casing,.43f);
                float u=w*(corner ? -.28f : .28f);
                bool close=!detail && z<TrimHeight;
                if (close) {
                    side.box({.3f,0,z},{.6f,w,storey*1.65f},steel(0x192636));
                    louvers(side,.6f,w-.36f,z,storey*.32f);
                }
                if (corner<2)
                    stripe(side,u,z+.16f*storey,std::min(6.f,w*.22f),.21f*storey,
                           lit(mixColor(wall.color,0xffe5bc,.25f),.85f),close ? .64f : .54f);
            }
        }
        if (detail==2) continue;
        nightFloors(side,w,lo,hi,floors,bays,left,rightEdge,transfer,phase,detail,apartments);
        if (lo<0) {
            stripe(side,0,3.87f,std::min(5.f,w*.33f),.15f,lit(0xffc281,2.4f),.73f);
            if (!detail) for (int j=0;j<bays;++j) {
                float u=(j+.5f)*w/bays-a;
                stripe(side,u,1.77f,w/bays-.44f,3.19f,glass(0x314957),.74f);
                if ((j+seed)%3==0) stripe(side,u,3.17f,w/bays-.51f,.16f,lit(0xb5daff,1.5f),.78f);
            }
        }
        for (int j=1;j<bays;j+=detail ? 5 : 2) {
            if (j>left && j<rightEdge) continue;
            float u=w*j/bays-a;
            if (detail || lo>TrimHeight || j%4==3) stripe(side,u,(hi+lo)*.5f,.32f,span-.1f,Rib,.36f);
            else side.box({.15f,u,(hi+lo)*.5f},{.42f,.32f,span-.1f},Rib);
        }
        if (!detail && lo<TrimHeight) for (int level=10;level<floors;level+=12) {
            if (std::abs(level-transfer-1)<=1) continue;
            float z=lo+span*level/floors;
            if (z>TrimHeight) break;
            side.box({.29f,0,z},{.72f,w,.34f},Rib);
        }
    }
}

static void aerial(Geo g,float rise,Mat accent,int detail) {
    int sides=detail==2 ? 5 : 10;
    g.cone({},Up*(rise*.78f),rise*.088f,1.12f,Rib,sides,false);
    g.cone(Up*(rise*.78f),Up*rise,1.12f,.51f,accent,sides,false);
    g.box({0,0,rise},{1.65f,1.65f,1.94f},Obstruction);
    if (detail==2) return;
    for (float t : {.3f,.54f,.72f}) {
        float radius=(1-t)*rise*.11f+1.6f;
        g.tube(Up*(rise*t),Up*(rise*t+.85f),radius,Casing,sides);
        if (!detail) for (int i=0;i<4;++i) {
            V2 v=dir(i*Pi*.5f);
            g.beam({v*radius,rise*t+.42f},{v*(radius+1),rise*t+3},.56f,.36f,Rib);
        }
    }
}

static void orbitalDeck(Geo mast,float radius,Mat edge,int detail,float pitch=0) {
    Geo g=mast.local({},0,pitch);
    int n=detail==2 ? 20 : 40;
    for (int i=0;i<n;++i) {
        V2 a=radius*dir(Tau*i/n), b=radius*dir(Tau*((i+1)%n)/n);
        V2 c=b*.81f,d=a*.81f;
        g.quad({a,0},{b,0},{b,4},{a,4},i%(n/4)==0 ? Casing : edge);
        g.quad({c,0},{d,0},{d,4},{c,4},Casing);
        g.quad({a,4},{b,4},{c,4},{d,4},Rib);
        g.quad({d,0},{c,0},{b,0},{a,0},Casing);
        if (i%(n/4)==0) {
            // Keep each stay embedded in the vertical core even on the tilted deck.
            V2 foot=a*(pitch==0 ? .26f : .09f);
            g.beam({foot,-radius*.29f},{a*.89f,1},2.4f,2.4f,Rib);
            g.beam({foot,radius*.44f},{a*.89f,3},1.15f,1.2f,Rib);
        }
        if (detail<2) {
            g.beam({a,4.12f},{b,4.12f},.52f,.46f,Rib);
            if (!detail) g.beam({a,0},{a,4},.33f,.38f,Casing);
        }
    }
}

// A luminous collar carries the lift machinery. The outboard ring hangs
// between the ends of four raking struts and four stays on the central mast.
static void receiver(Geo g,V2 size,float h,Mat glassWall,Mat accent,unsigned seed,int detail) {
    float radius=size.x*.49f;
    storeys(g,size*.70f,-1,h*.54f,glassWall,seed,detail);
    storeys(g,size*.55f,h*.54f,h*.73f,glassWall,seed+8,detail);
    storeys(g,size*.34f,h*.73f,h*.89f,glassWall,seed+16,detail);
    for (int i=0;i<4;++i) {
        Geo face=g.local({},i*Pi*.5f);
        float r=size.x*.35f;
        for (float s : {-1.f,1.f}) {
            solidBox(face,{r,s*r*.82f,h*.275f},{2.7f,4.7f,h*.55f},Casing);
            if (g.mesh.layout) continue;
            stripe(face,s*r*.82f,h*.434f,1.65f,h*.212f,accent,r+1.5f);
        }
        if (g.mesh.layout) continue;
        stripe(face,0,h*.721f,size.x*.55f,2.2f,accent,size.x*.275f+.72f);
        if (i%2==0) face.text({r+.81f,0,h*.505f},{0,-1,0},Up,"HELIX",8,lit(0xe1faff,5));
    }
    if (g.mesh.layout) return;
    // Show the underside of the lower array from Crown Approach.
    orbitalDeck(g.local(Up*(h*.798f)),radius,accent,detail,h>400 ? -.54f : 0);
    if (h>400) orbitalDeck(g.local(Up*(h*.85f)),radius*.74f,lit(0xaacfff,3.2f),detail);
    aerial(g.local(Up*(h*.89f)),h*.11f,accent,detail);
}

// A working air gap separates the two banks. The upper crossover is a truss
// floor below a line of insulated bus bars.
static void powerExchange(Geo g,V2 size,float h,Mat windows,Mat accent,unsigned seed,int detail) {
    float x=size.x*.43f,y=size.y*.5f, deck=h*.58f;
    storeys(g,{2*x,1.9f*y},-1,deck,windows,seed,detail);
    for (float face : {0.f,Pi}) {
        Geo side=g.local({},face);
        for (float s : {-1.f,1.f}) {
            float high=deck-7;
            solidBox(side,{x,s*.81f*y,high*.5f},{2.4f,5,high},Rib);
            if (!g.mesh.layout) stripe(side,s*.81f*y,high*.75f,1.55f,high*.48f,accent,x+1.38f);
        }
    }
    if (g.mesh.layout) return;
    float crossHeight=h*.793f;
    for (float s : {-1.f,1.f}) {
        float top=h*(s<0 ? .965f : .877f);
        Geo pylon=g.local({0,s*.586f*y,0});
        storeys(pylon,{x*1.54f,y*.56f},deck,top,windows,seed+(s<0 ? 5 : 10),detail);
        pylon.box({0,0,top+2},{1.41f*x,.49f*y,4},Casing);
        if (s<0) aerial(pylon.local(Up*(top+4)),h-top-4,accent,detail);
        for (float face : {0.f,Pi}) {
            Geo bank=pylon.local({},face);
            bank.box({.778f*x,0,(top+deck)*.5f},{2,y*.36f,top-deck-.4f},Casing);
            for (int i=0;i<5;++i)
                stripe(bank,0,top-6-4*i,.295f*y,1.9f,accent,.778f*x+1.18f);
            stripe(bank,0,(top+deck-30)*.5f,2.8f,top-deck-30,accent,.778f*x+1.18f);
        }
    }
    g.box({0,0,crossHeight},{x*1.34f,.64f*y,11},Rib);
    for (float face : {0.f,Pi}) {
        Geo side=g.local({},face);
        stripe(side,0,crossHeight,.61f*y,3,accent,x*.67f+.2f);
        side.text({x+.84f,0,deck-14},{0,-1,0},Up,"KILN",11,accent);
        if (detail<2) {
            for (int j=0;j<6;++j) {
                float u=(j-3)*.1f*y;
                side.beam({x*.675f,u,crossHeight-5},{x*.675f,u+.1f*y,crossHeight+5},.58f,.68f,Casing);
            }
        }
    }
    for (int i=-1;i<=1;++i)
        g.tube({x*i*.39f,-.32f*y,crossHeight+8},{x*i*.39f,.32f*y,crossHeight+8},.86f,Rib,detail ? 5 : 10,false);
}

static void steppedSpire(Geo g,V2 size,float h,Mat windows,Mat accent,unsigned seed,int detail) {
    constexpr float levels[]={0,.46f,.68f,.806f,.89f};
    for (int i=0;i<4;++i) {
        float lo=i ? h*levels[i] : -1,hi=h*levels[i+1];
        V2 plan=size*(.92f-.19f*i);
        storeys(g,plan,lo,hi,windows,seed+4*i,detail);
        for (int j=0;j<4;++j) {
            Geo side=g.local({},j*Pi*.5f);
            float x=j%2 ? plan.y*.5f : plan.x*.5f;
            float y=j%2 ? plan.x*.5f : plan.y*.5f;
            for (float s : {-1.f,1.f}) {
                solidBox(side,{x,s*y*.86f,(lo+hi)*.5f+1.5f},{2.65f,3.4f,hi-lo+3},Rib);
                if (g.mesh.layout) continue;
                stripe(side,s*y*.86f,hi-(hi-lo)*.27f,1.44f,(hi-lo)*.54f,accent,x+1.5f);
            }
            if (!g.mesh.layout) stripe(side,0,hi-3,y*1.53f,2.6f,accent,x+.83f);
        }
        if (g.mesh.layout) return;
    }
    aerial(g.local(Up*(h*.89f)),h*.11f,accent,detail);
}

// The port's elevator stacks are narrower than the flanking offices. Their
// continuous service spines join the wings across the deep vertical reveals.
static void stackedWings(Geo g,V2 size,float h,Mat windows,Mat accent,unsigned seed,int detail) {
    float x=size.x,y=size.y;
    // Matching gantries mark the old ferry trade between West Quay and Kiln.
    // Raise both outboard wings to leave a view through the lifting bay.
    bool gantry=y>=100;
    const float levels[]={gantry ? .94f : .73f,gantry ? .62f : .94f,gantry ? .82f : .61f};
    if (gantry && !g.mesh.layout) {
        V3 high{0,-y*.29f,h*.91f},low{0,y*.29f,h*.77f};
        g.beam(high,low,x*.52f,12,Rib);
        for (float side : {-1.f,1.f}) {
            V3 lip{side*(x*.26f+.18f),0,-1.8f};
            g.beam(high+lip,low+lip,.68f,3.6f,accent);
        }
    }
    solidBox(g,{0,0,h*.30f},{x*.44f,y*.74f,h*.61f},Casing);
    for (int i=-1;i<=1;++i) {
        float level=h*levels[i+1];
        V2 plan{x*(i==0 ? .72f : .86f),y*(i==0 ? .34f : .25f)};
        Geo wing=g.local({i*x*.042f,i*y*.35f,0});
        storeys(wing,plan,-1,level,windows,seed+(i+1)*4,detail);
        for (float face : {0.f,Pi}) {
            Geo wall=wing.local({},face);
            float edge=plan.x*.5f;
            if (i==0) solidBox(wall,{edge,0,level*.456f},{2.8f,5,level*.92f},Casing);
            if (g.mesh.layout) continue;
            for (int j=0;j<3;++j)
                stripe(wall,0,level-3.2f-3*j,plan.y*.85f,1.24f,accent,edge+.85f);
            if (i==0) {
                for (int j=0;j<6;++j)
                    stripe(wall,0,level*(.43f+.086f*j),2.5f,level*.075f,accent,edge+1.55f);
            }
        }
        if (g.mesh.layout) continue;
        if (i==(gantry ? -1 : 0)) {
            for (float s : {-1.f,1.f})
                aerial(wing.local({s*x*.26f,0,level}),h*.06f,accent,detail);
        } else {
            wing.box({0,0,level+3.05f},{plan*.76f,6.2f},Rib);
        }
    }
}

// Two lift banks carry an open crown. At Helix they cradle a vertical
// induction ring. Across the harbour a sloping transfer hall joins the fins.
static void splitSummit(Geo g,const Lot& lot,Mat windows,unsigned seed,int detail) {
    bool ring=lot.zone==Zone::Helix;
    Mat neon=lit(ring ? 0xa777ff : 0xff8642,5.4f);
    float x=lot.size.x,y=lot.size.y,h=lot.height;
    float shoulder=h*(ring ? .71f : .57f);
    storeys(g,{.8f*x,.94f*y},-1,shoulder,windows,seed,detail);
    if (g.mesh.layout) return;
    for (float s : {-1.f,1.f}) {
        Geo fin=g.local({0,s*y*.35f,0});
        float top=h*(ring ? .94f : s<0 ? .96f : .78f);
        storeys(fin,{.55f*x,.20f*y},shoulder,top,windows,seed+(s<0 ? 4 : 8),detail);
        for (float face : {0.f,Pi}) {
            Geo wall=fin.local({},face);
            stripe(wall,0,(top+shoulder)*.5f,.1f*y,top-shoulder,Casing,.275f*x+.58f);
            stripe(wall,0,(top+shoulder)*.5f,2.6f,top-shoulder,neon,.275f*x+.65f);
            Geo base=g.local({},face);
            stripe(base,s*.35f*y,shoulder*.71f,3.2f,shoulder*.56f,neon,.4f*x+.58f);
        }
        float rise=ring || s<0 ? h-top : .045f*h;
        V3 foot{0,s*.078f*y,top};
        fin.box(foot+Up*((rise-3)*.5f),{.33f*x,.028f*y,rise+3},Rib);
        fin.box(foot+Up*rise,{.34f*x,.03f*y,1.8f},neon);
    }
    if (ring) {
        V3 hub=Up*(h*.83f);
        int n=detail==2 ? 20 : 48;
        g.torus(hub,{1,0,0},y*.242f,3.2f,Rib,n,6);
        for (float s : {-1.f,1.f})
            g.torus(hub+V3{3*s,0,0},{1,0,0},y*.242f,1.4f,neon,n,4);
    } else {
        V3 a{0,-.35f*y,h*.89f},b{0,.35f*y,h*.72f};
        g.beam(a,b,.45f*x,15,Casing);
        for (float s : {-1.f,1.f}) {
            V3 offset{s*.226f*x,0,0};
            g.beam(a+offset,b+offset,.6f,5,neon);
        }
    }
}

static void peakTower(Geo g,const Lot& lot,int detail) {
    unsigned seed=mixBits(cellKey(cellCoord(lot.base.x),cellCoord(lot.base.y)));
    Mat windows{0xbad6ee,.25f,.27f,3.1f,Surface::FacadeB};
    if ((lot.zone==Zone::Helix && lot.size.x==120) || (lot.zone==Zone::Crown && lot.size.x==92)) {
        splitSummit(g,lot,windows,seed,detail);
    } else if (lot.zone==Zone::Helix && lot.height>500) {
        receiver(g,lot.size,lot.height,windows,lit(0x23edff,5.5f),seed,detail);
    } else if (lot.zone==Zone::Kiln && lot.height>350) {
        windows.color=0xffbe89;
        Mat lamps=lit(lot.height>400 ? 0xff2175 : 0xffac49,5.2f);
        powerExchange(g,lot.size,lot.height,windows,lamps,seed,detail);
    } else if (lot.zone==Zone::Kiln || lot.zone==Zone::WestQuay || lot.zone==Zone::Helix) {
        RGB light=lot.zone==Zone::Kiln ? 0xffab4a : lot.zone==Zone::Helix ? 0x45dcff : 0xad79ff;
        if (lot.zone==Zone::Kiln) windows.color=0xffce99;
        Geo base=g.local({},(seed&1) ? Pi : 0);
        stackedWings(base,lot.size,lot.height,windows,lit(light,4.3f),seed,detail);
    } else {
        bool crown=lot.zone==Zone::Crown;
        if (crown) windows.color=0xffebd0;
        Mat crownLight=lit(crown ? 0xffb65d : 0xb693ff,4.8f);
        steppedSpire(g,lot.size,lot.height,windows,crownLight,seed,detail);
    }
}

static void lanternRoof(Geo g,V2 size,float rise,float rake,Mat accent,int detail) {
    // A folded metal shell rises to a single offset blade.
    float x=size.x*.5f,y=size.y*.5f;
    V3 a{-x,-y,0}, b{x,-y,0}, c{x,y,0}, d{-x,y,0};
    V3 l{-x*rake,-y*rake,rise},r{x*rake,-y*rake,rise};
    g.tri(a,l,d,Rib);
    g.tri(b,c,r,Rib);
    g.quad(a,b,r,l,Casing);
    g.quad(c,d,l,r,steel(0x7f92a3));
    if (detail || g.frame.origin.z>TrimHeight) return;
    for (int i=1;i<6;++i) {
        V3 low=lerp(c,d,i/6.f),high=lerp(r,l,i/6.f);
        V3 tip=lerp(low,high,1.f-.32f/rise);
        V3 joint=i==1 ? lerp(low,tip,.72f) : tip;
        g.beam(low,joint,.44f,.54f,Casing);
        if (i==1) g.beam(joint,tip,.5f,.62f,accent);
    }
}

// The high end houses the lift motors. Only the maintenance landing is lit.
static void rakedRoof(Geo g,V2 size,float rise,Mat accent,int detail) {
    float x=size.x*.5f,y=size.y*.5f;
    V3 a{-x,-y,0},b{x,-y,0},c{x,y,0},d{-x,y,0};
    V3 high=Up*rise,low=Up*(rise*.31f);
    Mat service{0xffcf9c,.37f,.24f,1.6f,Surface::FacadeB};
    V2 repeat{std::round(size.x/2.5f)/40,std::max(1.f,std::round(rise/4.5f))/40};
    g.panel(a,b,b+high,a+high,service,{0,repeat.y},repeat,{repeat.x,0},{});
    Geo end=g.local({},-Pi*.5f);
    stripe(end,x*.52f,rise*.74f,std::min(5.f,x*.46f),std::min(1.8f,rise*.16f),accent,y+.12f);
    if (!detail && g.frame.origin.z<TrimHeight) {
        for (int i=-2;i<=2;++i)
            end.box({y+.17f,i*x*.33f,rise*.5f},{.56f,.38f,rise},Rib);
        end.box({y+.29f,0,rise*.57f},{.7f,1.52f*x,.37f},Casing);
    }
    g.quad(c,d,d+low,c+low,Rib);
    g.quad(a+high,b+high,c+low,d+low,steel(0x475667));
    g.quad(b,c,c+low,b+high,Casing);
    g.quad(d,a,a+high,d+low,Casing);
}

static Mat districtLight(Zone zone,Rng& rng) {
    switch (zone) {
        case Zone::Crown: return lit(rng.index(3) ? 0xffbb71 : 0xbdd8ff,3.25f);
        case Zone::Helix: return lit(rng.index(3) ? 0x55dfef : 0xb1baff,3.4f);
        case Zone::Kiln: return lit(rng.index(4) ? 0xffa04f : 0xff5661,3.2f);
        case Zone::Lantern:
        case Zone::WestQuay: return lit(rng.index(3) ? 0xffce8a : 0xff5870,3.25f);
        default: return lit(0xffdcac,2.6f);
    }
}

static RGB windowTint(Zone zone,bool housing,float mix) {
    if (housing) return mixColor(0xffc38a,0xffebcd,mix);
    if (zone==Zone::Helix) return mixColor(0x97d9df,0xe2e6fa,mix);
    if (zone==Zone::Crown) return mixColor(0xc0d7f0,0xffc486,mix);
    if (zone==Zone::Kiln) return mixColor(0xffd8ad,0xff9c69,mix);
    return mixColor(0xafaed7,0xffbd87,mix);
}

static void roofPlant(Geo g,V2 size,float rise,int detail) {
    float x=size.x*.5f,y=size.y*.5f;
    g.quad({-x,-y,rise},{x,-y,rise},{x,y,rise},{-x,y,rise},Rib);
    for (int i=0;i<4;++i) {
        Geo face=g.local({},i*Pi*.5f);
        float depth=i%2 ? y : x;
        stripe(face,0,rise*.5f,i%2 ? size.x : size.y,rise,Casing,depth);
        if (detail || i%2 || g.frame.origin.z>TrimHeight) continue;
        stripe(face,0,rise*.5f,.8f*size.y,rise*.66f,steel(0x13202a),depth+.04f);
        louvers(face,depth+.04f,.8f*size.y,rise*.5f,rise*.12f);
    }
}

// Place the penthouse doors and their shelter entirely on the deep setback.
// Local +X faces out, with the back of the canopy let into the upper wall.
static void terrace(Geo gallery,float depth,float width,Mat accent,int detail) {
    float w=std::min(7.6f,width*.59f);
    stripe(gallery,0,1.46f,w,2.92f,glass(0x243845),.39f);
    stripe(gallery,w*.22f,1.5f,w*.37f,2.44f,accent,.43f);
    if (detail || gallery.frame.origin.z>TrimHeight) return;
    float reach=std::min(3.4f,depth-.32f);
    gallery.box({reach*.5f,0,3.16f},{reach,w+.55f,.48f},Rib);
    for (float sign : {-1.f,1.f}) {
        gallery.box({reach-.18f,sign*w*.46f,1.47f},{.24f,.24f,2.96f},Casing);
        gallery.box({.33f,sign*w*.25f,1.47f},{.42f,.14f,2.96f},Rib);
    }
    gallery.box({depth-.19f,0,.47f},{.27f,w+.86f,.94f},Casing);
    gallery.box({depth-.19f,0,1.04f},{.14f,w+.86f,.2f},Rib);
}

// Miter the flashing where it returns around the corner. The wall closes
// its back and the adjoining piece closes each end.
static void flashing(Geo wall,float width,float h) {
    float a=width*.5f;
    V3 left{0,-a,h-.94f},rightEdge{0,a,h-.94f};
    V3 outerLeft=left+V3{.83f,-.83f,0},outerRight=rightEdge+V3{.83f,.83f,0};
    V3 rise=Up*.77f;
    wall.quad(outerLeft,outerRight,outerRight+rise,outerLeft+rise,Casing);
    wall.quad(left+rise,outerLeft+rise,outerRight+rise,rightEdge+rise,Rib);
    wall.quad(rightEdge,outerRight,outerLeft,left,Casing);
}

// Kiln Coast. The chilled-water header still serves both banks, but the
// forward middle vessel has been lifted off its dark circular plinth.
static void iceStores(Geo g,float rise,int detail) {
    constexpr Mat zinc=steel(0x94a3a1), enamel=steel(0x596d72);
    int sides=detail==2 ? 8 : 16;
    g.box({0,0,2.2f},{4,29,4.4f},enamel);
    for (int i=-1;i<=1;++i) {
        float y=i<0 ? -12.8f : i==0 ? .6f : 13;
        float r=i==1 ? 5 : 6.5f;
        g.box({0,y,1.91f},{17,3.5f,3.82f},Rib);
        for (float sign : {-1.f,1.f}) {
            V3 foot{sign*9,y,0};
            if (i==0 && sign>0) {
                g.tube(foot,foot+Up*.59f,r,Casing,sides);
                continue;
            }
            float h=rise*(i==1 ? .59f : sign>0 ? .73f : 1.f);
            g.tube(foot,foot+Up*h,r,zinc,sides);
            if (detail) continue;
            for (int j=1;j<=5;++j) {
                V3 seam=foot+Up*(h*(j-.34f)/5);
                g.tube(seam,seam+Up*.26f,r+.19f,enamel,sides);
            }
        }
    }
}

// The open lift gates on Quay Road share the proportions of the old car
// ramps. The short gate carries its counterweight below the head beam.
static void ferryGates(Geo g,float rise,int detail) {
    constexpr Mat enamel=steel(0x1c3038),brass=steel(0xbd894f);
    for (float sign : {-1.f,1.f}) {
        Geo gate=g.local({sign*3,sign*7,0});
        float h=sign>0 ? rise : rise*.69f;
        for (float s : {-1.f,1.f}) {
            gate.box({0,s*4.6f,h*.5f},{3,2.2f,h},enamel);
            if (!detail) {
                gate.beam({0,s*4.6f,h*.6f},{-7,s*4.6f,.1f},.8f,1.08f,Rib);
                gate.box({1.55f,s*4.6f,h*.5f},{.2f,.47f,h-.4f},brass);
            }
        }
        gate.box({0,0,h-1.55f},{2.9f,7,3.1f},Rib);
        if (sign<0) {
            for (float s : {-1.f,1.f})
                gate.box({0,s*1.9f,h*.72f},{.47f,.47f,h*.4f},brass);
            gate.box({0,0,h*.42f},{3.6f,6.6f,h*.26f},Casing);
        } else {
            gate.box({-17,4.6f,h*.33f},{3.6f,3.6f,h*.66f},enamel);
            gate.box({-9,4.6f,h*.67f},{16,3.5f,4.8f},Rib);
            for (float angle : {0.f,Pi}) {
                Geo face=gate.local({-9,4.6f,h*.67f},angle+Pi*.5f);
                stripe(face,0,0,14,2.2f,lit(0xffe7b9,1.14f),1.81f);
                if (!detail) for (int j=-2;j<=2;++j)
                    face.box({1.82f,j*2.56f,0},{.27f,.23f,2.65f},enamel);
            }
        }
    }
}

static void backTower(Geo g,const Lot& lot,int detail) {
    Rng rng{lot.seed};
    Mat accent=districtLight(lot.zone,rng);
    bool housing=lot.height<104 && rng.index(3);
    RGB hue=windowTint(lot.zone,housing,rng.value());
    float glow=rng.range(1.55f,3.65f)*(housing ? .18f : .79f);
    Mat glazing{hue,.28f,.23f,glow,housing ? Surface::FacadeA : Surface::FacadeB};
    float h=lot.height;
    V2 size=lot.size;
    int form=rng.index(h>185 && size.y>24 ? 6 : 5);
    float split=h*rng.range(.54f,.78f);
    bool step=form==0 || form==1 || form==3 || form==5;
    V2 roof=size;
    if (form==0) {
        split=h-std::min(21.f,h*.16f);
        roof={size.x*.83f,size.y*.65f};
    } else if (form==1) roof={size.x*.65f,size.y*.71f};
    else if (form==3) roof={size.x*.8f,size.y*.49f};
    float rise=std::min(h*.106f,14.f);
    if (form==4) h-=std::min(h*.15f,21.f);
    storeys(g,size,-1,step ? split : h,glazing,lot.seed,detail);
    if (g.mesh.layout) return;
    bool bright=rng.index(4)==0;
    if (!bright) accent=lit(mixColor(hue,accent.color,.46f),.88f);
    if (form==5) {
        // Stagger the two penthouses and rake their roofs away from the slot.
        V2 blade{size.x*.78f,size.y*.38f};
        for (float s : {-1.f,1.f}) {
            Geo wing=g.local({s*size.x*.08f,s*size.y*.28f,0},s<0 ? 0 : Pi);
            float top=s<0 ? h : h-(h-split)*.43f;
            storeys(wing,blade,split,top,glazing,lot.seed+(s<0 ? 4 : 8),detail);
            rakedRoof(wing.local(Up*top),blade,rise*1.6f,accent,detail);
        }
        return;
    }
    V2 shift{(size.x-roof.x)*.28f,(roof.y-size.y)*.34f};
    Geo tower=g.local({shift,0});
    float band=rng.range(.56f,.93f);
    if (step) {
        Mat upper=glazing;
        upper.color=mixColor(hue,form==0 ? 0xffbd80 : 0xe3edff,.52f);
        upper.glow*=form==0 ? 1.35f : 1.13f;
        storeys(tower,roof,split,h,upper,lot.seed+12,detail);
        if (h-split>4.2f) {
            float edge=shift.x-roof.x*.5f;
            terrace(g.local({edge,shift.y,split},Pi),size.x*.5f+edge,roof.y,accent,detail);
        }
    }
    bool beacon=h>135 && form==1;
    float bottom=step ? split : 0;
    float span=h-bottom;
    for (int j=0;j<4;++j) {
        float x=.5f*(j%2 ? roof.y : roof.x),w=j%2 ? roof.x : roof.y;
        Geo wall=tower.local({dir(j*Pi*.5f)*x,0},j*Pi*.5f);
        float depth=detail==2 ? .59f : .84f;
        if (bright && form<2 && j%2==0 && span>7)
            stripe(wall,w*.27f,h-2.8f,std::min(4.6f,w*.24f),std::min(2.2f,span*.27f),accent,depth);
        if (detail<2) {
            flashing(wall,w,h);
            if (!detail && bottom<TrimHeight) {
                for (float s : {-1.f,1.f})
                    wall.box({.28f,s*(w*.5f-.45f),(h+bottom)*.5f},{.72f,.58f,span-.72f},Rib);
            }
        }
    }
    if (form==2) {
        Geo cap=tower.local(Up*h);
        float top=std::min(h*rng.range(.1f,.19f),36.f);
        if (lot.zone==Zone::Kiln) {
            // Unequal condenser banks leave a service alley down the middle.
            for (float s : {-1.f,1.f})
                roofPlant(cap.local({0,s*roof.y*.23f,0}),{roof.x*.69f,roof.y*.36f},
                          s<0 ? top : top*band,detail);
        } else if (lot.zone==Zone::Helix && roof.y>21) {
            // Pairs of laboratory monitors, with their glazed ends facing out.
            for (float s : {-1.f,1.f})
                rakedRoof(cap.local({0,s*roof.y*.245f,0},s<0 ? 0 : Pi),
                          {roof.x*.79f,roof.y*.44f},s<0 ? top : top*band,accent,detail);
        } else lanternRoof(cap,roof,top,band,accent,detail);
    } else if (form==4) {
        float top=lot.height+rise-h;
        if (lot.zone==Zone::Kiln && lot.seed==0xb78faacbu)
            iceStores(tower.local(Up*h),top,detail);
        else if (lot.zone==Zone::WestQuay && lot.seed==0x1fdc8762u)
            ferryGates(tower.local(Up*h),top,detail);
        else rakedRoof(tower.local(Up*h,(lot.seed&1) ? Pi : 0),roof,top,accent,detail);
    } else if (form==3) {
        // A high, off-centre exhaust stack meets the lower sloping air intake.
        // Leave the opening on the short end in shadow on most towers.
        Geo cap=tower.local(Up*h,(lot.seed&1) ? Pi : 0);
        float x=roof.x*.44f,y=roof.y*.39f;
        float top=rise*(.94f+band);
        roofPlant(cap.local({-x*.65f,0,0}),{x*.7f,y*2},top,detail);
        V3 a{-.3f*x,-y*.85f,0},b{x,-y*.85f,0},c{x,y*.85f,0},d{-.3f*x,y*.85f,0};
        V3 high=Up*(top*.68f),low=Up*(rise*.3f);
        cap.quad(a,b,b+low,a+high,Casing);
        cap.quad(c,d,d+high,c+low,Casing);
        cap.quad(a+high,b+low,c+low,d+high,Rib);
        cap.quad(b,c,c+low,b+low,Casing);
        if (bright) stripe(cap,0,top*.83f,std::min(4.f,y),top*.18f,accent,-.3f*x+.14f);
    } else {
        V2 plant{roof.x*rng.range(.36f,.72f),roof.y*rng.range(.32f,.68f)};
        Geo lift=tower.local({-.09f*roof.x,.13f*roof.y,h});
        roofPlant(lift,plant,rise,detail);
        if (form==0 && h>110 && !bright) {
            if (lot.zone==Zone::Crown) {
                // Reserve tanks above the exchange offices, inside the plant deck.
                float radius=std::min(.2f*plant.x,.42f*plant.y);
                for (float s : {-1.f,1.f}) {
                    V3 foot{s*plant.x*.24f,0,rise};
                    lift.tube(foot,foot+Up*(rise*band),radius,steel(0x80756a),detail==2 ? 6 : 12);
                }
            } else {
                Geo room=lift.local({plant.x*.15f,-plant.y*.13f,rise});
                roofPlant(room,{plant.x*.58f,plant.y*.66f},rise*band,detail);
                stripe(room,0,rise*band*.43f,std::min(5.f,plant.y*.54f),rise*band*.36f,accent,plant.x*.29f+.13f);
            }
        }
        if (beacon) aerial(lift.local(Up*rise),h*.16f,accent,detail);
    }
}

void skylineGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    Geo g{out.mesh};
    for (const Lot& lot : Peaks) {
        if (cell.x!=cellCoord(lot.base.x) || cell.y!=cellCoord(lot.base.y)) continue;
        if (vacant(city,lot.base.xy(),lot.size*.5f)) peakTower(g.local(lot.base),lot,detail);
    }

    for (const Lot& lot : cell.towers)
        backTower(g.local(lot.base,lot.yaw),lot,detail);
}

void siteTowers(const City& city,Cell& cell) {
    cell.towers.clear();
    V2 center=cellCenter(cell.x,cell.y);
    Rng block{mixBits(cellKey(cell.x,cell.y)^0xdc35fea1u)};
    V2 fromPeak=center-Peaks[0].base.xy();
    for (const Lot& peak : Peaks) {
        V2 delta=center-peak.base.xy();
        if (len2(delta)<len2(fromPeak)) fromPeak=delta;
    }
    float core=smooth(825,90,len(fromPeak));
    Zone district=zoneAt(center);
    bool downtown=district==Zone::Crown || district==Zone::Helix;
    float density=downtown ? .68f+.32f*core : .84f*core;
    if (block.value()>.76f+density) return;

    // Try an anchor first, then smaller parcels in the remaining gaps. Keep
    // the rotated envelope and half the service lane within the owner cell.
    // No site depends on which neighbouring cell happened to build first.
    int attempts=6+int(32*density);
    int limit=1+block.index(2)+int(3*density);
    for (int i=0;i<attempts && int(cell.towers.size())<limit;++i) {
        Rng rng{block.next()};
        float width=i==0 ? rng.range(32,56) : rng.range(19,34);
        V2 size{width,width*rng.range(.76f,1.36f)};
        float yaw=rng.range(-.19f,.19f);
        V2 half=(size+V2{size.y,size.x}*std::abs(yaw))*.5f+V2{1,1};
        V2 room=V2{CellSize*.5f-4,CellSize*.5f-4}-half;
        V2 p=center+V2{rng.range(-room.x,room.x),rng.range(-room.y,room.y)};
        if (keepOpen(p) || waterAt(p)) continue;
        Zone zone=zoneAt(p);
        if (zone==Zone::Breakwater || (zone==Zone::Highbank && p.y<-1530)) continue;
        bool occupied=false;
        for (const Lot& peak : Peaks)
            if (overlapsSite(p,half+V2{16,16},peak)) occupied=true;
        for (const Lot& other : cell.towers)
            if (overlapsSite(p,half+V2{9,9},other)) occupied=true;
        if (occupied || !vacant(city,p,half)) continue;

        // Face the nearest landmark across the shorter run of blocks.
        if (std::abs(fromPeak.x)>std::abs(fromPeak.y)) {
            yaw+=fromPeak.x<0 ? Pi*.5f : -Pi*.5f;
            std::swap(size.x,size.y);
        } else if (fromPeak.y<0) yaw+=Pi;
        float h=rng.range(42+34*core,132+192*core);
        if (zone==Zone::Crown || zone==Zone::Helix) {
            float scale=lerp(.76f,1.19f,sat((width-22)/26));
            h=scale*rng.range(71+81*core,240+245*core);
        } else if (zone==Zone::Highbank) h=rng.range(26,73);
        // Step down to the ferry basins. Keep the Kiln exchange and the
        // Helix receiver visible above the near side of the water.
        if (p.y>-820 && std::abs(p.x)<1150)
            h*=lerp(.32f,1.f,smooth(815,1150,std::abs(p.x)));
        cell.towers.push_back({{{p,6},size,yaw,h},zone,Landmark::None,rng.next()});
    }
}

} // namespace night

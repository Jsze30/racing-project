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
static constexpr float TrimHeight=110; // Above this, sub-metre reveals read as flat strips even in close tiles.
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

static void nightFloors(Geo side,float w,float lo,float hi,int floors,int bays,
                        int left,int rightEdge,int transfer,Rng phase,int detail) {
    float pitch=w/bays,storey=(hi-lo)/floors;
    int usable=std::max(left,bays-rightEdge);
    for (int floor=2+phase.index(4);floor<floors-1;floor+=4+phase.index(5)) {
        if (floor==transfer || floor==transfer+1) continue;
        float z=lo+storey*(floor+.5f);
        int count=2+phase.index(std::min(5,usable-1));
        float u=(phase.index(usable-count+1)+count*.5f)*pitch-w*.5f;
        RGB color=phase.index(3) ? 0xffcf98 : 0xbceaff;
        float power=phase.range(1.1f,3.1f);
        // Full-height glazing for suites, desk lights for the late shifts.
        bool suite=floor>floors/2 && phase.index(4)==0;
        float lightHeight=suite ? storey*.82f : 1.32f;
        if (left<usable) u=-u;
        stripe(side,u,z,(count-.25f)*pitch,lightHeight,lit(color,suite ? power*.64f : power),.17f);
        if (!detail && z<TrimHeight) for (int k=1;k<count;++k)
            stripe(side,u+(k-count*.5f)*pitch,z,.21f,lightHeight+.08f,Casing,.23f);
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
            stripe(side,0,z,w,storey*2,Casing,.43f);
            unsigned corner=(i+seed)%4;
            if (corner<2) {
                float fraction=corner ? .32f : .64f;
                float hand=corner ? -1.f : 1.f;
                stripe(side,hand*w*(.47f-fraction*.5f),z-.18f*storey,w*fraction,storey*.87f,
                       lit(mixColor(wall.color,0xffe5bc,.25f),.72f),.54f);
            }
        }
        if (detail==2) continue;
        nightFloors(side,w,lo,hi,floors,bays,left,rightEdge,transfer,phase,detail);
        if (lo<0) {
            stripe(side,0,3.87f,w-.34f,.15f,lit(0xffc281,3.2f),.73f);
            if (!detail) for (int j=0;j<bays;++j) {
                float u=(j+.5f)*w/bays-a;
                stripe(side,u,1.77f,w/bays-.44f,3.19f,glass(0x314957),.74f);
                stripe(side,u,3.17f,w/bays-.51f,.16f,lit(0xb5daff,1.5f),.78f);
            }
        }
        for (int j=1;j<bays;j+=detail ? 5 : 2) {
            if (j>left && j<rightEdge) continue;
            float u=w*j/bays-a;
            if (detail || lo>TrimHeight) stripe(side,u,(hi+lo)*.5f,.32f,span-.1f,Rib,.36f);
            else side.box({.15f,u,(hi+lo)*.5f},{.42f,.32f,span-.1f},Rib);
        }
        for (int level=9;level<floors;level+=9) {
            if (std::abs(level-transfer-1)<=1) continue;
            float z=lo+span*level/floors;
            stripe(side,0,z,w,1.45f,Casing,.41f);
            if (!detail && z<TrimHeight) {
                side.box({.4f,0,z+.67f},{.64f,w,.19f},Rib);
                stripe(side,.26f*w,z-.37f,w*.32f,.18f,lit(0xfad7a2,2),.48f);
            }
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
    // The recessed light runs under the ridge, between the two folded faces.
    V3 e=lerp(a,l,.77f),f=lerp(b,r,.77f);
    g.quad(a,b,f,e,Casing);
    g.quad(e,f,r,l,accent);
    V3 lowerLeft=lerp(d,l,.8f),lowerRight=lerp(c,r,.8f);
    g.quad(c,d,lowerLeft,lowerRight,steel(0x7f92a3));
    g.quad(lowerRight,lowerLeft,l,r,accent);
    if (detail==2) return;
    for (int i=0;i<=6;++i) {
        V3 low=lerp(c,d,i/6.f),high=lerp(r,l,i/6.f);
        g.beam(low,high,.44f,.54f,i==0 || i==6 ? accent : Casing);
    }
}

// The high end houses the lift motors. Glazed clerestories run up both
// cheeks to the high point, with the roof sheet continuous between them.
static void rakedRoof(Geo g,V2 size,float rise,Mat accent) {
    float x=size.x*.5f,y=size.y*.5f;
    V3 a{-x,-y,0},b{x,-y,0},c{x,y,0},d{-x,y,0};
    V3 high=Up*rise,low=Up*(rise*.31f);
    Mat service{0xffcf9c,.37f,.24f,1.6f,Surface::FacadeB};
    V2 repeat{std::round(size.x/2.5f)/40,std::max(1.f,std::round(rise/4.5f))/40};
    g.panel(a,b,b+high,a+high,service,{0,repeat.y},repeat,{repeat.x,0},{});
    Geo end=g.local({},-Pi*.5f);
    stripe(end,0,rise*.85f,size.x*.82f,std::min(1.8f,rise*.13f),accent,y+.12f);
    g.quad(c,d,d+low,c+low,Rib);
    g.quad(a+high,b+high,c+low,d+low,steel(0x475667));
    for (float angle : {0.f,Pi}) {
        Geo face=g.local({},angle);
        V3 left=angle==0 ? high : low,rightEnd=angle==0 ? low : high;
        V3 strip=Up*std::min(2.4f,rise*.18f);
        face.quad(b,c,c+rightEnd-strip,b+left-strip,Casing);
        face.quad(b+left-strip,c+rightEnd-strip,c+rightEnd,b+left,accent);
    }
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
        if (detail==2 || i%2) continue;
        for (float z=.8f;z<rise-.4f;z+=detail ? 1.8f : .63f)
            stripe(face,0,z,.78f*size.y,.23f,Rib,depth+.06f);
    }
}

// Seen from the ridge, a dark fascia separates the lit gallery from the
// windows below it. Only the shorter return carries the district colour.
static void terrace(Geo g,V2 size,float z,float height,Mat accent,float fraction,int detail) {
    Geo gallery=g.local({-size.x*.5f,0,z},Pi);
    float w=size.y*fraction;
    float lip=std::min(2.35f,height*.28f);
    stripe(gallery,0,-2,size.y,4,Casing,.56f);
    stripe(gallery,0,-2,w,lip,lit(0xffcf98,2.15f),.62f);
    if (detail<2) for (float hand : {-1.f,1.f})
        stripe(gallery,hand*w*.25f,-2,std::min(1.5f,w*.065f),lip+.12f,Casing,.69f);
    stripe(g.local({},Pi*.5f),-.1f*size.x,z-1.25f,size.x*.52f,lip*.72f,accent,size.y*.5f+.58f);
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
            rakedRoof(wing.local(Up*top),blade,rise*1.6f,accent);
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
        if (form!=3 || bright) terrace(g,size,split,h-split,accent,band,detail);
    }
    bool beacon=h>135 && form==1;
    float bottom=step ? split : 0;
    float span=h-bottom;
    for (int j=0;j<4;++j) {
        float x=.5f*(j%2 ? roof.y : roof.x),w=j%2 ? roof.x : roof.y;
        Geo wall=tower.local({dir(j*Pi*.5f)*x,0},j*Pi*.5f);
        float depth=detail==2 ? .59f : .84f;
        if (bright && form<2 && j%2==0 && span>7)
            stripe(wall,0,h-2.8f,w*band,std::min(3.1f,span*.31f),accent,depth);
        if (detail<2) {
            flashing(wall,w,h);
            if (!detail) {
                for (float s : {-1.f,1.f})
                    wall.box({.28f,s*(w*.5f-.45f),(h+bottom)*.5f},{.72f,.58f,span-.72f},Rib);
            }
        }
    }
    if (form==2) {
        lanternRoof(tower.local(Up*h),roof,std::min(h*rng.range(.1f,.19f),36.f),band,accent,detail);
    } else if (form==4) {
        rakedRoof(tower.local(Up*h,(lot.seed&1) ? Pi : 0),roof,lot.height+rise-h,accent);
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
        cap.quad(b,c,c+low,b+low,bright ? accent : Casing);
        if (bright) stripe(cap,0,top*.83f,y*1.7f,top*.18f,accent,-.3f*x+.14f);
    } else {
        V2 plant{roof.x*rng.range(.36f,.72f),roof.y*rng.range(.32f,.68f)};
        Geo lift=tower.local({-.09f*roof.x,.13f*roof.y,h});
        roofPlant(lift,plant,rise,detail);
        if (form==0 && h>110 && !bright) {
            Geo room=lift.local({plant.x*.15f,-plant.y*.13f,rise});
            roofPlant(room,{plant.x*.58f,plant.y*.66f},rise*band,detail);
            stripe(room,0,rise*band*.43f,plant.y*.54f,rise*band*.36f,accent,plant.x*.29f+.13f);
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

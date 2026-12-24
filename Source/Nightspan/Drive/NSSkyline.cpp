#include "NSMesh.h"

namespace night {

// These are the outer limits of the entire superstructure, including the rings.
// The ferry slip faces the Kiln power exchange. On the eastbound run out
// of Crown the receiver stands just south of the approach across the water.
static constexpr Lot Peaks[] = {
    {{{ 1010, -300,6},{ 94, 94},0,616},Zone::Helix},
    {{{  783, -612,6},{ 70, 72},0,286},Zone::Helix},
    {{{ 1020, -540,6},{ 68, 64},0,175},Zone::Helix},
    {{{ 2018,-1120,6},{120,120},0,359},Zone::Helix},
    {{{ 1100, 1160,6},{ 86,112},0,432},Zone::Kiln},
    {{{  976, 1490,6},{ 84, 94},0,287},Zone::Kiln},
    {{{ 1940, 1920,6},{ 96,110},0,376},Zone::Kiln},
    {{{ 2490,  595,6},{ 86,108},0,341},Zone::Kiln},
    {{{ 1860, 2340,6},{ 72, 72},0,312},Zone::Kiln},
    {{{-1800, -300,6},{ 60, 66},0,323},Zone::Crown},
    {{{-2340, -270,6},{100,104},0,462},Zone::Crown},
    {{{-1850,-1040,6},{ 92, 94},0,387},Zone::Crown},
    {{{-2470,  910,6},{ 88, 88},0,278},Zone::WestQuay},
    {{{-2200, 1690,6},{ 88,104},0,315},Zone::WestQuay},
    {{{  315,-1080,6},{ 86, 90},0,253},Zone::Northline},
};
static constexpr Mat Rib=steel(0x596e80), Casing=steel(0x303c50);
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
    if (p.y>-495 && p.y<240 && std::abs(p.x+1410-(p.y+476)*.44f)<195) return true;
    if (p.y>-800 && p.y<-300 && std::abs(p.x-1450)<135) return true;
    if (p.x>0 && p.x<900 && p.y>1110 && p.y<1450) return true;
    return false;
}

static void stripe(Geo wall,float y,float z,float width,float height,Mat m,float depth) {
    V3 a{depth,y-width*.5f,z-height*.5f}, b=a+V3{0,width,0};
    wall.quad(a,b,b+Up*height,a+Up*height,m);
}

// Trade the first two runs of task lighting on long elevations for a dark
// lift core and a single run of stair lights. Leave whole bays on either side.
static void nightFloors(Geo side,float w,float lo,float hi,int floors,int bays,
                        Rng phase,Mat glazing,int detail) {
    float pitch=w/bays,storey=(hi-lo)/floors;
    bool core=floors>=17 && bays>=8 && (phase.seed&2);
    int shaft=std::max(2,bays/5);
    float hand=(phase.seed&1) ? 1.f : -1.f;
    float center=hand*(w*.5f-pitch*(1+shaft*.5f));
    if (core) {
        float bottom=lo<0 ? 4.2f : lo;
        stripe(side,center,(bottom+hi)*.5f,shaft*pitch,hi-bottom,Casing,.46f);
        float height=(hi-lo)*.38f;
        stripe(side,center-hand*shaft*pitch*.32f,hi-storey-height*.5f,
               1.1f,height,lit(mixColor(glazing.color,0xffcb98,.45f),1.65f),.52f);
    }
    int usable=core ? bays-shaft-1 : bays;
    int first=core ? 13 : 2;
    for (int floor=first+phase.index(4);floor<floors-1;floor+=4+phase.index(5)) {
        float z=lo+storey*(floor+.5f);
        int count=2+phase.index(std::min(5,usable-1));
        float u=(phase.index(usable-count+1)+count*.5f)*pitch-w*.5f;
        RGB color=phase.index(3) ? 0xffcf98 : 0xbceaff;
        float power=phase.range(1.1f,3.1f);
        // Full-height glazing for suites, desk lights for the late shifts.
        bool suite=floor>floors/2 && phase.index(4)==0;
        float lightHeight=suite ? storey*.82f : 1.32f;
        if (core) u*=hand;
        stripe(side,u,z,(count-.25f)*pitch,lightHeight,lit(color,suite ? power*.64f : power),.17f);
        if (!detail) for (int k=1;k<count;++k)
            stripe(side,u+(k-count*.5f)*pitch,z,.21f,lightHeight+.08f,Casing,.23f);
    }
}

// Face normals point out. The window tile is phased by floor and bay so the
// same occupied rooms stay lit across all three detail levels.
static void storeys(Geo g,V2 size,float lo,float hi,Mat wall,unsigned seed,int detail) {
    float x=size.x*.5f,y=size.y*.5f;
    g.quad({-x,-y,hi},{x,-y,hi},{x,y,hi},{-x,y,hi},Casing);
    bool apartments=wall.surface==Surface::FacadeA;
    float nx=apartments ? 16 : 40, ny=apartments ? 12 : 40;
    int floors=std::max(1,int(std::round((hi-lo)/(apartments ? 3.4f : 4.1f))));
    for (int i=0;i<4;++i) {
        float w=i%2 ? size.x : size.y, a=w*.5f;
        int bays=std::max(1,int(std::round(w/3)));
        Geo side=g.local({dir(i*Pi*.5f)*(i%2 ? y : x),0},i*Pi*.5f);
        Rng phase{mixBits(seed+i)};
        V2 uv{phase.index(int(nx))/nx,phase.index(int(ny))/ny};
        V2 repeat{bays/nx,floors/ny};
        Mat glazing=wall;
        // A floor plate can be occupied on the harbour side while the
        // adjoining elevation is still in shadow.
        if ((i+seed)%2) glazing.glow*=.62f;
        side.panel({0,-a,lo},{0,a,lo},{0,a,hi},{0,-a,hi},glazing,
                   uv+V2{0,repeat.y},uv+repeat,uv+V2{repeat.x,0},uv);
        float span=hi-lo;
        nightFloors(side,w,lo,hi,floors,bays,phase,glazing,detail);
        if (detail==2) continue;
        if (lo<0) {
            side.box({.27f,0,1.84f},{.79f,w-.28f,4.6f},Casing);
            stripe(side,0,3.87f,w-.34f,.15f,lit(0xffc281,3.2f),.73f);
            if (!detail) for (int j=0;j<bays;++j) {
                float u=(j+.5f)*w/bays-a;
                stripe(side,u,1.77f,w/bays-.44f,3.19f,glass(0x314957),.74f);
                stripe(side,u,3.17f,w/bays-.51f,.16f,lit(0xb5daff,1.5f),.78f);
            }
        }
        for (int j=1;j<bays;j+=detail ? 5 : 2) {
            float u=w*j/bays-a;
            side.box({.15f,u,(hi+lo)*.5f},{.42f,.32f,span-.1f},Rib);
        }
        for (int level=9;level<floors;level+=9) {
            float z=lo+span*level/floors;
            stripe(side,0,z,w,1.45f,Casing,.41f);
            if (!detail) {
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
            face.box({r,s*r*.82f,h*.275f},{2.7f,4.7f,h*.55f},Casing);
            stripe(face,s*r*.82f,h*.434f,1.65f,h*.212f,accent,r+1.5f);
        }
        stripe(face,0,h*.721f,size.x*.55f,2.2f,accent,size.x*.275f+.72f);
        if (i%2==0) face.text({r+.81f,0,h*.505f},{0,-1,0},Up,"HELIX",8,lit(0xe1faff,5));
    }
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
        for (float s : {-1.f,1.f}) {
            float high=deck-7;
            side.box({x,s*.81f*y,high*.5f},{2.4f,5,high},Rib);
            stripe(side,s*.81f*y,high*.75f,1.55f,high*.48f,accent,x+1.38f);
        }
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
                side.box({x,s*y*.86f,(lo+hi)*.5f+1.5f},{2.65f,3.4f,hi-lo+3},Rib);
                stripe(side,s*y*.86f,hi-(hi-lo)*.27f,1.44f,(hi-lo)*.54f,accent,x+1.5f);
            }
            stripe(side,0,hi-3,y*1.53f,2.6f,accent,x+.83f);
        }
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
    if (gantry) {
        V3 high{0,-y*.29f,h*.91f},low{0,y*.29f,h*.77f};
        g.beam(high,low,x*.52f,12,Rib);
        for (float side : {-1.f,1.f}) {
            V3 lip{side*(x*.26f+.18f),0,-1.8f};
            g.beam(high+lip,low+lip,.68f,3.6f,accent);
        }
    }
    g.box({0,0,h*.30f},{x*.44f,y*.74f,h*.61f},Casing);
    for (int i=-1;i<=1;++i) {
        float level=h*levels[i+1];
        V2 plan{x*(i==0 ? .72f : .86f),y*(i==0 ? .34f : .25f)};
        Geo wing=g.local({i*x*.042f,i*y*.35f,0});
        storeys(wing,plan,-1,level,windows,seed+(i+1)*4,detail);
        for (float face : {0.f,Pi}) {
            Geo wall=wing.local({},face);
            float edge=plan.x*.5f;
            for (int j=0;j<3;++j)
                stripe(wall,0,level-3.2f-3*j,plan.y*.85f,1.24f,accent,edge+.85f);
            if (i==0) {
                wall.box({edge,0,level*.456f},{2.8f,5,level*.92f},Casing);
                for (int j=0;j<6;++j)
                    stripe(wall,0,level*(.43f+.086f*j),2.5f,level*.075f,accent,edge+1.55f);
            }
        }
        if (i==(gantry ? -1 : 0)) {
            for (float s : {-1.f,1.f})
                aerial(wing.local({s*x*.26f,0,level}),h*.06f,accent,detail);
        } else {
            wing.box({0,0,level+3.05f},{plan*.76f,6.2f},Rib);
        }
    }
}

static void peakTower(Geo g,const Lot& lot,int detail) {
    unsigned seed=mixBits(cellKey(cellCoord(lot.base.x),cellCoord(lot.base.y)));
    Mat windows{0xbad6ee,.25f,.27f,3.8f,Surface::FacadeB};
    if (lot.zone==Zone::Helix && lot.height>320) {
        receiver(g,lot.size,lot.height,windows,lit(0x23edff,5.5f),seed,detail);
    } else if (lot.zone==Zone::Kiln && lot.height>350) {
        windows.color=0xe6d2c6;
        Mat lamps=lit(lot.height>400 ? 0xff2175 : 0xffac49,5.2f);
        powerExchange(g,lot.size,lot.height,windows,lamps,seed,detail);
    } else if (lot.zone==Zone::Kiln || lot.zone==Zone::WestQuay || lot.zone==Zone::Helix) {
        RGB light=lot.zone==Zone::Kiln ? 0xffab4a : lot.zone==Zone::Helix ? 0x45dcff : 0xad79ff;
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
    V3 e=lerp(a,l,.83f),f=lerp(b,r,.83f);
    g.quad(a,b,f,e,Casing);
    g.quad(e,f,r,l,accent);
    V3 lowerLeft=lerp(d,l,.91f),lowerRight=lerp(c,r,.91f);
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
    if (zone==Zone::Kiln) return mixColor(0xbed9ea,0xffad74,mix);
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
static void terrace(Geo g,V2 size,float z,float height,Mat accent,float fraction) {
    Geo gallery=g.local({-size.x*.5f,0,z},Pi);
    float w=size.y*fraction;
    float lip=std::min(2.35f,height*.28f);
    stripe(gallery,0,-2,size.y,4,Casing,.56f);
    stripe(gallery,0,-2,w,lip,lit(0xffcf98,2.15f),.62f);
    for (float hand : {-1.f,1.f})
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
    float glow=rng.range(1.55f,3.65f)*(housing ? .18f : 1.f);
    Mat glazing{hue,.28f,.23f,glow,housing ? Surface::FacadeA : Surface::FacadeB};
    float h=lot.height;
    V2 size=lot.size;
    int form=rng.index(5);
    float split=h*rng.range(.54f,.78f);
    bool step=form==0 || form==1 || form==3;
    V2 roof=size;
    if (form==0) {
        split=h-std::min(21.f,h*.16f);
        roof={size.x*.83f,size.y*.65f};
    } else if (form==1) roof={size.x*.65f,size.y*.71f};
    else if (form==3) roof={size.x*.8f,size.y*.49f};
    float rise=std::min(h*.106f,14.f);
    if (form==4) h-=std::min(h*.15f,21.f);
    storeys(g,size,-1,step ? split : h,glazing,lot.seed,detail);
    V2 shift{(size.x-roof.x)*.28f,(roof.y-size.y)*.34f};
    Geo tower=g.local({shift,0});
    bool bright=rng.index(4)==0;
    float band=rng.range(.56f,.93f);
    if (step) {
        Mat upper=glazing;
        upper.color=mixColor(hue,form==0 ? 0xffbd80 : 0xe3edff,.52f);
        upper.glow*=form==0 ? 1.35f : 1.13f;
        storeys(tower,roof,split,h,upper,lot.seed+12,detail);
        terrace(g,size,split,h-split,accent,band);
    }
    bool beacon=h>135 && form==1;
    if (!bright) accent=lit(mixColor(hue,accent.color,.46f),1.85f);
    float bottom=step ? split : 0;
    float span=h-bottom;
    for (int j=0;j<4;++j) {
        float x=.5f*(j%2 ? roof.y : roof.x),w=j%2 ? roof.x : roof.y;
        Geo wall=tower.local({dir(j*Pi*.5f)*x,0},j*Pi*.5f);
        float depth=detail==2 ? .59f : .84f;
        if ((bright || form==0) && form<3 && j%2==0)
            stripe(wall,0,h-1.8f,w*band,std::min(1.42f,span*.25f),accent,depth);
        if (j%2==0 && form>=3 && span>10) {
            float run=(band-.2f)*(span-5);
            if (detail<2) wall.box({.28f,w*.34f,h-4-run*.5f},{.94f,2.54f,run+1.24f},Casing);
            stripe(wall,w*.34f,h-4-run*.5f,1.32f,run,accent,depth);
        }
        if (detail<2) {
            flashing(wall,w,h);
            if (!detail) {
                for (float s : {-1.f,1.f})
                    wall.box({.28f,s*(w*.5f-.38f),(h+bottom)*.5f},{.72f,.58f,span-.72f},Rib);
            }
        }
    }
    if (form==2) {
        lanternRoof(tower.local(Up*h),roof,std::min(h*rng.range(.1f,.19f),36.f),band,accent,detail);
    } else if (form==4) {
        rakedRoof(tower.local(Up*h),roof,lot.height+rise-h,accent);
    } else {
        V2 plant{roof.x*rng.range(.36f,.72f),roof.y*rng.range(.32f,.68f)};
        Geo lift=tower.local({-.09f*roof.x,.13f*roof.y,h});
        roofPlant(lift,plant,rise,detail);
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
    // Vary the block subdivision, keeping each site's full rotated envelope
    // inside its own plot. Placement is independent of tile generation order.
    Rng block{mixBits(cellKey(cell.x,cell.y)^0xdc35fea1u)};
    int n=block.index(4) ? 2 : 1;
    float pitch=CellSize/n;
    for (int i=0;i<n*n;++i) {
        Rng rng{block.next()};
        V2 center{cell.x*CellSize+(i%n+.5f)*pitch,cell.y*CellSize+(i/n+.5f)*pitch};
        V2 p=center+V2{rng.range(-.109f,.109f),rng.range(-.109f,.109f)}*pitch;
        if (keepOpen(p) || waterAt(p)) continue;
        Zone zone=zoneAt(p);
        if (zone==Zone::Breakwater || (zone==Zone::Highbank && p.y<-1530)) continue;

        V2 fromPeak=p-Peaks[0].base.xy();
        V2 size=V2{rng.range(.39f,.62f),rng.range(.41f,.63f)}*pitch;
        float yaw=rng.range(-.134f,.134f);
        V2 half=(size+V2{size.y,size.x}*std::abs(yaw))*.5f+V2{1,1};
        bool occupied=false;
        for (const Lot& peak : Peaks) {
            V2 delta=p-peak.base.xy();
            if (overlapsSite(p,half+V2{16,16},peak)) occupied=true;
            if (len2(delta)<len2(fromPeak)) fromPeak=delta;
        }
        float core=smooth(780,80,len(fromPeak));
        if (occupied || rng.value()>.36f+.47f*core || !vacant(city,p,half)) continue;
        // Each group steps up towards its landmark. A quarter turn with
        // exchanged axes keeps the original footprint and sight reserves.
        if (std::abs(fromPeak.x)>std::abs(fromPeak.y)) {
            yaw+=fromPeak.x<0 ? Pi*.5f : -Pi*.5f;
            std::swap(size.x,size.y);
        } else if (fromPeak.y<0) yaw+=Pi;
        float scale=zone==Zone::Highbank ? .52f : 1;
        float h=scale*rng.range(42.f+28*core,127.f+175*core)*(n==1 ? 1.12f : .87f);
        cell.towers.push_back({{{p,6},size,yaw,h},zone,Landmark::None,rng.next()});
    }
}

} // namespace night

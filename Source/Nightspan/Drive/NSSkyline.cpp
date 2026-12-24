#include "NSMesh.h"

namespace night {

// These are the outer limits of the entire superstructure, including the rings.
// The ferry slip faces the Kiln power exchange. From Crown Approach the
// receiver's rings rise above the Crest skywalk across the water.
static constexpr Lot Peaks[] = {
    {{  793, -416,6},{ 94, 94},0,616,Zone::Helix},
    {{  790, -528,6},{ 70, 72},0,286,Zone::Helix},
    {{  790, -310,6},{ 68, 64},0,175,Zone::Helix},
    {{ 2030,-1120,6},{120,120},0,359,Zone::Helix},
    {{ 1100, 1160,6},{ 86,112},0,432,Zone::Kiln},
    {{  915, 1630,6},{ 84, 94},0,287,Zone::Kiln},
    {{ 1940, 1880,6},{ 96,110},0,376,Zone::Kiln},
    {{ 2350,  560,6},{ 86,108},0,341,Zone::Kiln},
    {{ 1860, 2340,6},{ 72, 72},0,312,Zone::Kiln},
    {{-1800, -300,6},{ 60, 66},0,323,Zone::Crown},
    {{-2260, -260,6},{100,104},0,462,Zone::Crown},
    {{-1850,-1040,6},{ 92, 94},0,387,Zone::Crown},
    {{-2390,  940,6},{ 88, 88},0,278,Zone::WestQuay},
    {{-2200, 1690,6},{ 88,104},0,315,Zone::WestQuay},
    {{  315,-1080,6},{ 86, 90},0,253,Zone::Northline},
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
        side.panel({0,-a,lo},{0,a,lo},{0,a,hi},{0,-a,hi},wall,
                   uv+V2{0,repeat.y},uv+repeat,uv+V2{repeat.x,0},uv);
        float span=hi-lo;
        // Leave uneven runs of task lighting visible after the office texture
        // has mipmapped down to a single colour across several storeys.
        for (int floor=2+phase.index(4);floor<floors-1;floor+=3+phase.index(4)) {
            float z=lo+span*(floor+.5f)/floors;
            int count=2+phase.index(std::min(5,bays-1));
            float u=(phase.index(bays-count+1)+count*.5f)*w/bays-a;
            RGB tintColor=phase.index(3) ? 0xffd19c : 0x9deaff;
            Mat light=lit(tintColor,phase.range(1.25f,3.65f));
            stripe(side,u,z,(count-.2f)*w/bays,1.27f,light,.17f);
            if (!detail) for (int k=1;k<count;++k)
                stripe(side,u+(k-count*.5f)*w/bays,z,.21f,1.35f,Casing,.23f);
        }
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

static void orbitalDeck(Geo g,float radius,Mat edge,int detail) {
    int n=detail==2 ? 20 : 40;
    for (int i=0;i<n;++i) {
        V2 a=radius*dir(Tau*i/n), b=radius*dir(Tau*((i+1)%n)/n);
        V2 c=b*.81f,d=a*.81f;
        g.quad({a,0},{b,0},{b,4},{a,4},i%(n/4)==0 ? Casing : edge);
        g.quad({c,0},{d,0},{d,4},{c,4},Casing);
        g.quad({a,4},{b,4},{c,4},{d,4},Rib);
        g.quad({d,0},{c,0},{b,0},{a,0},Casing);
        if (i%(n/4)==0) {
            g.beam({a*.26f,-radius*.29f},{a*.89f,1},2.4f,2.4f,Rib);
            g.beam({a*.26f,radius*.44f},{a*.89f,3},1.15f,1.2f,Rib);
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
    orbitalDeck(g.local(Up*(h*.798f)),radius,accent,detail);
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
    g.box({0,0,h*.30f},{x*.44f,y*.74f,h*.61f},Casing);
    for (int i=-1;i<=1;++i) {
        float level=h*(i==0 ? .94f : i<0 ? .73f : .61f);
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
        if (i==0) {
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

static void lanternRoof(Geo g,V2 size,float rise,Mat accent,int detail) {
    // A folded metal shell rises to a single offset blade.
    float x=size.x*.5f,y=size.y*.5f;
    V3 a{-x,-y,0}, b{x,-y,0}, c{x,y,0}, d{-x,y,0};
    V3 l{-x*.68f,-y*.78f,rise},r{x*.68f,-y*.78f,rise};
    g.tri(a,l,d,Rib);
    g.tri(b,c,r,Rib);
    g.quad(a,b,r,l,Casing);
    g.quad(c,d,l,r,steel(0x7f92a3));
    g.beam(l,r,1.38f,1.44f,accent);
    if (detail==2) return;
    for (int i=0;i<=6;++i) {
        V3 low=lerp(c,d,i/6.f),high=lerp(r,l,i/6.f);
        g.beam(low,high,.44f,.54f,i==0 || i==6 ? accent : Casing);
    }
}

static Mat districtLight(Zone zone,Rng& rng) {
    switch (zone) {
        case Zone::Crown: return lit(rng.index(3) ? 0xffbc68 : 0x8fcdff,3.8f);
        case Zone::Helix: return lit(rng.index(3) ? 0x30edff : 0xb484ff,4.2f);
        case Zone::Kiln: return lit(rng.index(4) ? 0xffac5b : 0xff2676,3.9f);
        case Zone::Lantern:
        case Zone::WestQuay: return lit(rng.index(3) ? 0xff407d : 0xffce8a,3.8f);
        default: return lit(0x9ecbff,3.1f);
    }
}

static void backTower(Geo g,const Lot& lot,int detail) {
    Rng rng{lot.seed};
    Mat accent=districtLight(lot.zone,rng);
    bool housing=lot.height<104 && rng.index(3);
    RGB hue=rng.index(3) ? 0xb3d2f3 : 0xffd9b4;
    float glow=rng.range(2.2f,4.3f)*(housing ? .17f : 1.f);
    Mat glazing{hue,.28f,.23f,glow,housing ? Surface::FacadeA : Surface::FacadeB};
    float h=lot.height;
    V2 size=lot.size;
    int form=rng.index(5);
    float split=h*rng.range(.56f,.82f);
    bool step=form==1 || form==3;
    V2 roof=step ? V2{size.x*.68f,size.y*.77f} : size;
    V2 shift=step ? V2{size.x*.11f,-size.y*.065f} : V2{};
    storeys(g,size,-1,step ? split : h,glazing,lot.seed,detail);
    Geo tower=g.local({shift,0});
    if (step) storeys(tower,roof,split,h,glazing,lot.seed+12,detail);
    bool beacon=h>135 && form==1;
    bool outlined=rng.index(4)==0;
    if (!outlined && (lot.seed&3)==0) accent=lit(hue,1.45f);
    float band=rng.range(.56f,.93f);
    for (int j=0;j<4;++j) {
        float x=.5f*(j%2 ? roof.y : roof.x),w=j%2 ? roof.x : roof.y;
        Geo wall=tower.local({dir(j*Pi*.5f)*x,0},j*Pi*.5f);
        float depth=detail==2 ? .34f : .84f;
        if (outlined || j%2==0) {
            float width=w*(outlined ? 1 : band);
            if (form==0) {
                for (int k=-1;k<=1;++k)
                    stripe(wall,k*width*.34f,h-2,width*.25f,1.65f,accent,depth);
            } else stripe(wall,0,h-2,width,outlined ? 1.3f : .93f,accent,depth);
        }
        if (j%2==0 && form>=3) {
            float run=.73f*(step ? h-split : h);
            if (detail<2) wall.box({.28f,w*.34f,h-4-run*.5f},{.94f,2.54f,run+1.24f},Casing);
            stripe(wall,w*.34f,h-4-run*.5f,1.32f,run,accent,depth);
        }
        if (detail<2) {
            wall.box({.36f,0,h-.55f},{.94f,w-.26f,.77f},Casing);
            if (!detail) {
                for (float s : {-1.f,1.f})
                    wall.box({.28f,s*(w*.5f-.38f),(h+(step ? split : 0))*.5f},
                             {.72f,.58f,(step ? h-split : h)-.72f},Rib);
            }
        }
    }
    if (form==2) {
        lanternRoof(tower.local(Up*h),roof,std::min(h*.19f,36.f),accent,detail);
    } else {
        V2 plant{roof.x*rng.range(.36f,.72f),roof.y*rng.range(.32f,.68f)};
        float top=h+std::min(h*.106f,14.f);
        Geo lift=tower.local({-.09f*roof.x,.13f*roof.y,0});
        lift.box({0,0,(h+top)*.5f},{plant,top-h},Casing);
        if (beacon) aerial(lift.local(Up*top),h*.16f,accent,detail);
        if (detail<2) {
            for (float face : {0.f,Pi}) {
                Geo vent=lift.local({},face);
                for (float z=h+.8f;z<top-.4f;z+=detail ? 1.8f : .63f)
                    stripe(vent,0,z,.78f*plant.y,.23f,Rib,plant.x*.5f+.06f);
            }
        }
    }
}

void skylineGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    Geo g{out.mesh};
    for (const Lot& lot : Peaks) {
        if (cell.x!=cellCoord(lot.base.x) || cell.y!=cellCoord(lot.base.y)) continue;
        if (vacant(city,lot.base.xy(),lot.size*.5f)) peakTower(g.local(lot.base),lot,detail);
    }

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

        float core=0;
        V2 size=V2{rng.range(.39f,.62f),rng.range(.41f,.63f)}*pitch;
        float yaw=rng.range(-.134f,.134f);
        V2 half=(size+V2{size.y,size.x}*std::abs(yaw))*.5f+V2{1,1};
        bool occupied=false;
        for (const Lot& peak : Peaks) {
            V2 delta=p-peak.base.xy();
            if (overlapsSite(p,half+V2{16,16},peak)) occupied=true;
            core=std::max(core,smooth(780,80,len(delta)));
        }
        if (occupied || rng.value()>.36f+.47f*core || !vacant(city,p,half)) continue;
        float scale=zone==Zone::Highbank ? .52f : 1;
        float h=scale*rng.range(42.f+28*core,127.f+175*core)*(n==1 ? 1.12f : .87f);
        Lot lot{{p,6},size,yaw,h,zone,Landmark::None,rng.next()};
        backTower(g.local(lot.base,lot.yaw),lot,detail);
    }
}

} // namespace night

#include "NSMesh.h"

namespace night {
namespace {
constexpr const Jump& rivet=Jumps[3];
// The two ends of the opening are paving knots on the outside of the bend.
constexpr int rivetFirst=67,rivetLast=75;
constexpr int rivetFork=(rivetLast-rivetFirst)*3,rivetStraight=rivetFork+30,rivetToe=rivetStraight+8;
constexpr float rivetWall=.38f,rivetDepth=1.35f;
constexpr Mat rivetWeb{0x235067,.44f,.49f,0,Surface::Metal};
constexpr Mat rivetBed{0x77818b,.44f,0,0,Surface::Asphalt};
constexpr Mat rivetShadow=steel(0x303f4c,.49f);
constexpr Mat rivetStone=laid(Cover::Cast,0xa8a297,.76f);
constexpr Mat rivetZinc=steel(0xc4ced1,.35f);
constexpr Mat rivetAmber=lit(0xff9d30,2.15f);
constexpr Mat rivetIce=lit(0xaeeeff,2.35f);

V3 rivetEdge(const Road& r,int i) {
    return r.surface(r.arc[i],r.halfWidth);
}

// Each transverse row is level. Its inboard end traces the exact banked
// pavement chords to the split. Then the box girder eases onto the flat shoe.
// Store west x, east x and height together, with y as the station.
V3 rivetRow(const Road& r,int i,float& y) {
    const float straight=rivet.toe.y+rivet.runup;
    if (i>=rivetStraight) {
        y=i<=rivetToe ? lerp(straight,rivet.toe.y,float(i-rivetStraight)/8)
                       : rivet.toe.y-rivet.length*float(i-rivetToe)/9;
        const float half=.5f*rivet.width+rivetWall*sat((y-rivet.toe.y)/rivet.runup);
        return {rivet.toe.x-half,rivet.toe.x+half,rivet.toe.z};
    }
    V3 edge;
    if (i<rivetFork) {
        const int k=rivetFirst+i/3;
        edge=lerp(rivetEdge(r,k),rivetEdge(r,k+1),float(i%3)/3);
        y=edge.y;
    } else {
        edge=rivetEdge(r,rivetLast);
        y=lerp(edge.y,straight,float(i-rivetFork)/(rivetStraight-rivetFork));
    }
    const float t=sat((rivet.entrance.y-y)/(rivet.entrance.y-straight));
    const float axis=lerp(rivet.entrance.x,rivet.toe.x,t*t*(3-2*t))+80*t*(1-t)*(1-t);
    const float half=lerp(5.4f,.5f*rivet.width+rivetWall,smooth(10,straight,y));
    const float west=lerp(edge.x+.24f*(edge.y-y),axis-half,smooth(0,35,edge.y-y));
    const float east=lerp(edge.x,axis+half,smooth(0,7,float(i)));
    const float remaining=1-sat((edge.y-y)/46);
    return {west,east,rivet.toe.z+(edge.z-rivet.toe.z)*remaining*remaining};
}

// The broad amber ribbon on the viaduct breaks into ice blue reflectors
// down the straight. The inside face is also the collision chord.
void rivetRail(Geo g,V3 a,V3 b,float side,int i,int detail) {
    const V3 out{side*rivetWall,0,0};
    if (g.mesh.layout) {
        const V2 axis=b.xy()-a.xy();
        const float low=std::min(a.z,b.z);
        Geo wall=g.local({(a.xy()+b.xy()+out.xy())*.5f,low-.04f},heading(axis));
        wall.fixture({len(axis),rivetWall*std::abs(unit(axis).y)},.98f+std::abs(a.z-b.z));
        return;
    }
    V3 p=a,q=b;
    if (side<0) std::swap(p,q);
    auto band=[&](float lo,float hi,Mat paint) {
        const V3 u=p+Up*lo,v=q+Up*lo,lift=Up*(hi-lo);
        g.quad(u,v,v+lift,u+lift,paint);
        g.quad(v+out,u+out,u+out+lift,v+out+lift,rivetWeb);
    };
    band(0,.69f,rivetStone);
    band(.69f,.83f,i<rivetStraight ? rivetAmber : i%2 ? rivetIce : rivetShadow);
    band(.83f,.94f,rivetZinc);
    const V3 top=Up*.94f;
    g.quad(p+top,q+top,q+out+top,p+out+top,rivetZinc);
    g.quad(q,p,p+out,q+out,rivetShadow);
    if (i==(side>0 ? 0 : rivetFork) || i==rivetToe-1) {
        const bool end=i==rivetToe-1;
        const V3 base=end ? b : a;
        V3 u=base,v=base+out;
        if (end!=(side>0)) std::swap(u,v);
        g.quad(u,v,v+top,u+top,end ? rivetWeb : rivetAmber);
    }
    if (!detail && i%2==0) {
        const V3 saddle=(a+b+out)*.5f;
        g.box(saddle+Up*.96f,{.36f,.24f,.05f},rivetShadow);
        g.box(saddle+V3{0,.13f,.96f},{.27f,.03f,.05f},rivetIce);
    }
}

// Hang the destination above the opening, clear of both through lanes.
// Bolt the mast to the back of the barrier so its foot never enters the fork.
void rivetSign(Geo g,V3 a,V3 b,int detail) {
    Geo mast=g.local((a+b)*.5f+V3{rivetWall*.5f,0,0},heading((b-a).xy()));
    solidBox(mast,{0,0,3.8f},{.32f,.30f,5.8f},rivetShadow);
    if (g.mesh.layout) return;
    mast.box({0,-4.1f,6.48f},{.32f,8.52f,.32f},rivetZinc);
    mast.beam({0,0,4.8f},{0,-2.8f,6.48f},.18f,.18f,rivetShadow);
    Geo board=mast.local({-.29f,-4.5f,6.48f});
    board.box({0,0,0},{.26f,8.42f,2.04f},rivetShadow);
    board.box({-.15f,0,0},{.05f,8.26f,1.88f},lit(0x103f37,.43f));
    board.text({-.19f,-.64f,0},{0,1,0},Up,"Kiln Coast",1.09f,lit(0xf5fff5,1.65f));
    for (float y:{2.76f,3.33f})
        for (float sign:{-1.f,1.f})
            board.beam({-.21f,y,sign*.51f},{-.21f,y+.39f,0},.06f,.16f,rivetAmber);
    if (!detail) {
        board.box({-.12f,0,1.04f},{.48f,8.44f,.08f},rivetWeb);
        board.box({-.3f,0,.98f},{.08f,8.12f,.04f},rivetIce);
        for (float y:{-3.f,3.f}) board.box({.19f,y,0},{.14f,.13f,1.8f},rivetZinc);
    }
}

// The north end carries the full width of the launch shoe over Kiln Coast.
// A folded steel box continues under it, leaving the running plate to NSLaunch.
void rivetPanel(Geo g,V3 a,V3 b,V3 c,V3 d,int i,int detail) {
    if (i<rivetToe) {
        rivetRail(g,d,c,1,i,detail);
        if (i>=rivetFork) rivetRail(g,a,b,-1,i,detail);
        if (i==20) rivetSign(g,d,c,detail);
    }
    if (g.mesh.layout) return;
    auto uv=[](V3 p){return V2{-p.y,p.x-rivet.toe.x}*.25f;};
    if (i==0) g.tri(a,b,c,rivetBed);
    else g.panel(a,b,c,d,i<rivetToe ? rivetBed : rivetShadow,uv(a),uv(b),uv(c),uv(d));

    auto side=[&](V3 p,V3 q,V3 u,V3 v) {
        const V3 drop=Up*.36f;
        g.quad(q,p,p-drop,q-drop,rivetWeb);
        g.quad(q-drop,p-drop,u,v,rivetShadow);
    };
    const V3 drop=Up*rivetDepth;
    const V3 l=lerp(a,d,.12f)-drop,m=lerp(b,c,.12f)-drop;
    const V3 n=lerp(c,b,.12f)-drop,o=lerp(d,a,.12f)-drop;
    side(a,b,l,m);
    side(c,d,n,o);
    if (i==0) g.tri(l,n,m,rivetShadow);
    else g.quad(l,o,n,m,rivetShadow);
    if (i==rivetToe+8) side(b,c,m,n);
    if (i>=rivetToe || detail==2) return;
    const V3 lift=Up*.012f,line{.15f,0,0};
    auto stripe=[&](V3 p,V3 q,float offset,Mat paint) {
        const V3 start=p+lift+V3{offset,0,0},end=q+lift+V3{offset,0,0};
        g.quad(start,end,end+line,start+line,paint);
    };
    if (i>=7) stripe(d,c,-.56f,rivetAmber);
    if (i>=rivetFork) stripe(a,b,.41f,rivetIce);
    if (i<15 || i%3!=0) return;
    // Both wings lie in the same road plane, even over the crest.
    auto point=[&](float t,float offset) {
        return lerp((a+d)*.5f,(b+c)*.5f,t)+V3{offset,0,.018f};
    };
    const V3 tip=point(.92f,0),base=point(.66f,0);
    g.quad(point(.05f,-2.25f),point(.31f,-2.25f),tip,base,rivetAmber);
    g.quad(base,tip,point(.31f,2.25f),point(.05f,2.25f),rivetAmber);
}

// A pair of splayed struts under each crosshead. The first stem is in
// the service yard, the others stand beyond the east sidewalk.
void rivetPier(Geo g,V3 seat,float x,int detail) {
    const float bottom=Shelf-.3f,shoulder=seat.z-10;
    solidBox(g,{x,seat.y,(bottom+shoulder)*.5f},{2.25f,2.05f,shoulder-bottom},rivetStone);
    solidBox(g,{x,seat.y,bottom+.62f},{2.78f,2.55f,1.24f},rivetShadow);
    if (g.mesh.layout) return;
    g.box({x,seat.y,shoulder},{2.52f,2.26f,.72f},rivetWeb);
    g.box(seat-Up*.68f,{6.7f,2.25f,.94f},rivetWeb);
    for (float sign:{-1.f,1.f}) {
        const V3 start{x+sign*.68f,seat.y,shoulder};
        const V3 end=seat+V3{sign*2.25f,0,-.84f};
        g.beam(start,end,1.6f,1.12f,rivetWeb);
        g.box(end+Up*.75f,{1.46f,1.83f,.42f},rivetShadow);
        if (!detail) {
            const V3 offset{0,.81f,0};
            g.beam(start+offset,end+offset,.04f,.14f,rivetZinc);
        }
    }
}

// Paint the invitation in the outside lane while the driver can still
// choose the through road. Sample the bank at each corner of the mark.
void rivetGuide(Geo g,const Road& road,float s) {
    auto mark=[&](float along,float offset) {
        return road.surface(s+along,road.laneOffset(1)+offset)+Up*.024f;
    };
    const V3 base=mark(1.35f,.45f),tip=mark(2.35f,.45f);
    g.quad(mark(-1.8f,-1.26f),mark(-.8f,-1.26f),tip,base,rivetAmber);
    g.quad(base,tip,mark(-.8f,1.26f),mark(-1.8f,1.26f),rivetAmber);
}
} // namespace

void rivetKerb(City& city) {
    Road& r=city.roads[rivet.road];
    const float a=r.arc[rivetFirst],b=r.arc[rivetLast];
    r.driveways.push_back({.5f*(a+b),1,b-a});
}

bool rivetHeight(const City& city,V3 p,float& z,V2* slope) {
    if (p.x<rivet.entrance.x-2 || p.x>rivet.toe.x+6 || p.y<rivet.toe.y ||
        p.y>rivet.entrance.y+5 || p.z<19 || p.z>rivet.toe.z+1) return false;
    const Road& r=city.roads[rivet.road];
    // Find the same two rows as the renderer. Both triangles in a panel
    // share one plane, so no lateral interpolation of the grade is needed.
    int lo=0,hi=rivetToe;
    float ya,yb;
    V3 a=rivetRow(r,lo,ya),b=rivetRow(r,hi,yb);
    if (p.y>ya) return false;
    while (hi-lo>1) {
        const int mid=(hi+lo)/2;
        float y;
        const V3 row=rivetRow(r,mid,y);
        if (p.y>y) {hi=mid;yb=y;b=row;}
        else {lo=mid;ya=y;a=row;}
    }
    const V3 row=lerp(a,b,(ya-p.y)/(ya-yb));
    if (p.x<row.x || p.x>row.y || std::abs(p.z-row.z)>1) return false;
    z=row.z;
    if (slope) *slope={0,(b.z-a.z)/(yb-ya)};
    return true;
}

void rivetGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    if (cell.x<cellCoord(rivet.entrance.x-32) || cell.x>cellCoord(rivet.toe.x+12) ||
        cell.y<cellCoord(rivet.toe.y-rivet.length) || cell.y>cellCoord(rivet.entrance.y+64)) return;
    const Road& r=city.roads[rivet.road];
    auto owns=[&](V3 p){return cellCoord(p.x)==cell.x && cellCoord(p.y)==cell.y;};
    Geo g{out.mesh};
    if (!g.mesh.layout && detail<2)
        for (float s:{764.f,781.f,798.f,815.f,832.f})
            if (owns(r.at(s))) rivetGuide(g,r,s);
    float ya;
    V3 a=rivetRow(r,0,ya);
    for (int i=0;i<rivetToe+9;++i) {
        float yb;
        const V3 b=rivetRow(r,i+1,yb);
        const V3 center{.25f*(a.x+a.y+b.x+b.y),.5f*(ya+yb),.5f*(a.z+b.z)};
        if (owns(center)) {
            rivetPanel(g,{a.x,ya,a.z},{b.x,yb,b.z},{b.y,yb,b.z},{a.y,ya,a.z},i,detail);
            if (i==33 || i==44 || i==55 || i==66)
                rivetPier(g,center-Up*rivetDepth,i==33 ? 2886.f : 2914.f,detail);
        }
        a=b;
        ya=yb;
    }
}
} // namespace night

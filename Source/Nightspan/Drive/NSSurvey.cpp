#include "NSMesh.h"

namespace night {
namespace {
constexpr const Jump& surveyJump=*std::find_if(Jumps.begin(),Jumps.end(),[](const Jump& j){return j.road==336;});
constexpr int splitRow=18,levelRow=splitRow+44,toeRow=levelRow+12;
constexpr float surveyWall=.36f;
constexpr Mat surveyBed{0x77818b,.44f,0,0,Surface::Asphalt};
constexpr Mat surveyWeb=steel(0x234c59,.48f),surveyMetal=steel(0xb5cad0,.37f);
constexpr Mat surveyCast=laid(Cover::Cast,0x989c98,.76f);
constexpr Mat surveyGold=lit(0xff9d30,2.15f),surveyBlue=lit(0x7feaff,2.35f);

// Westbound distances decrease along Transbay. Snap the opening to the
// actual road knots, which are closer together through the bend.
float forkStation(const Road& road,int row) {
    const auto knot=[&](float s) {
        return int(std::lower_bound(road.arc.begin(),road.arc.end(),s)-road.arc.begin());
    };
    const int first=knot(4168),last=knot(4096);
    const float f=lerp(float(first),float(last),float(row)/splitRow);
    const int i=std::min(int(f),int(road.arc.size())-2);
    return lerp(road.arc[i],road.arc[i+1],sat(f-i));
}

// Positive distances to the right of the westbound carriageway, measured from y=0.
// The middle span passes diagonally between two pairs of high bridge columns.
float surveyAxis(float x) {
    const auto curve=[x](float a,float b,float u,float v,float m,float n) {
        const float t=sat((x-a)/(b-a));
        return lerp(u,v,t*t*(3-2*t))+(a-b)*t*(1-t)*(m*(1-t)-n*t);
    };
    if (x>=2141) return curve(2236,2141,803,840,.19f,.705f);
    if (x>=2109) return curve(2141,2109,840,864,.705f,.77f);
    return curve(2109,surveyJump.toe.x+surveyJump.runup,864,-surveyJump.toe.y,.77f,0);
}

// Each row holds the two lateral limits and their shared elevation.
// Use the same straight chords between the road's surface knots for mesh and tires.
V3 surveyRow(const Road& r,int i,float& x) {
    const float straight=surveyJump.toe.x+surveyJump.runup;
    if (i>=levelRow) {
        x=i<=toeRow ? lerp(straight,surveyJump.toe.x,float(i-levelRow)/(toeRow-levelRow))
                    : surveyJump.toe.x-surveyJump.length*(i-toeRow)/9;
        const float half=.5f*surveyJump.width+surveyWall*sat((x-surveyJump.toe.x)/surveyJump.runup);
        return {-surveyJump.toe.y-half,-surveyJump.toe.y+half,surveyJump.toe.z};
    }
    V3 p;
    p=r.surface(forkStation(r,std::min(i,splitRow)),-r.halfWidth);
    if (i<splitRow) {
        x=p.x;
    } else {
        x=lerp(p.x,straight,float(i-splitRow)/(levelRow-splitRow));
    }
    const float mid=surveyAxis(x);
    const float half=lerp(4.4f,.5f*surveyJump.width+surveyWall,smooth(2050,straight,x));
    const float left=lerp(-p.y,mid-half,smooth(0,32,p.x-x));
    const float outer=lerp(-p.y,mid+half,smooth(0,5,float(i)));
    const float remaining=1-sat((p.x-x)/42);
    return {left,outer,surveyJump.toe.z+(p.z-surveyJump.toe.z)*remaining*remaining};
}

void surveyRail(Geo g,V3 a,V3 b,float side,int i) {
    const V3 out{0,-side*surveyWall,0};
    if (g.mesh.layout) {
        const V2 axis=b.xy()-a.xy();
        const float low=std::min(a.z,b.z);
        Geo wall=g.local({(a.xy()+b.xy()+out.xy())*.5f,low-.04f},heading(axis));
        wall.fixture({len(axis),surveyWall*std::abs(unit(axis).x)},.98f+std::abs(a.z-b.z));
        return;
    }
    const bool end=i==toeRow-1;
    if (i==(side>0 ? 0 : splitRow) || end) {
        V3 p=end ? b : a,q=p+out;
        if (end!=(side>0)) std::swap(p,q);
        g.quad(p,q,q+Up*.94f,p+Up*.94f,surveyGold);
    }
    if (side<0) std::swap(a,b);
    auto band=[&](float low,float high,Mat m) {
        const V3 p=a+Up*low,q=b+Up*low,lift=Up*(high-low);
        g.quad(p,q,q+lift,p+lift,m);
        g.quad(q+out,p+out,p+out+lift,q+out+lift,surveyWeb);
    };
    band(0,.71f,surveyCast);
    band(.71f,.85f,i<splitRow ? surveyGold : surveyBlue);
    band(.85f,.94f,surveyMetal);
    const V3 top=Up*.94f;
    g.quad(a+top,b+top,b+out+top,a+out+top,surveyMetal);
    g.quad(b,a,a+out,b+out,surveyWeb);
}

void surveyPanel(Geo g,V3 a,V3 b,V3 c,V3 d,int i,int detail) {
    if (i<toeRow) {
        surveyRail(g,d,c,1,i);
        if (i>=splitRow) surveyRail(g,a,b,-1,i);
        if (i==13) {
            Geo mast=g.local((d+c)*.5f+V3{0,-.18f,0},heading((c-d).xy()));
            solidBox(mast,{0,0,3.8f},{.32f,.30f,5.8f},surveyWeb);
            if (!g.mesh.layout) {
                mast.box({0,-3.45f,6.48f},{.32f,7.2f,.32f},surveyMetal);
                mast.beam({0,0,4.8f},{0,-2.8f,6.48f},.18f,.18f,surveyWeb);
                rampPanel(mast.local({-.29f,-4.5f,6.48f}),detail);
            }
        }
    }
    if (g.mesh.layout) return;
    auto uv=[](V3 p){return V2{-p.x,-p.y}*.25f;};
    if (!i) g.tri(a,b,c,surveyBed);
    else g.panel(a,b,c,d,i<toeRow ? surveyBed : surveyWeb,uv(a),uv(b),uv(c),uv(d));
    const V3 drop=Up*1.45f;
    const V3 l=lerp(a,d,.1f)-drop,m=lerp(b,c,.1f)-drop,n=lerp(c,b,.1f)-drop,o=lerp(d,a,.1f)-drop;
    g.quad(b,a,l,m,surveyWeb);
    g.quad(d,c,n,o,surveyWeb);
    if (!i) g.tri(l,n,m,surveyWeb);
    else g.quad(l,o,n,m,surveyWeb);
    if (i==toeRow+8) g.quad(c,b,m,n,surveyWeb);
    if (i>=toeRow || detail==2) return;
    auto stripe=[&](V3 p,V3 q,float offset,Mat color) {
        const V3 shift{0,offset,.014f},line{0,-.14f,0};
        g.quad(p+shift,q+shift,q+shift+line,p+shift+line,color);
    };
    if (i>=5) stripe(d,c,.55f,surveyGold);
    if (i>=splitRow) stripe(a,b,-.41f,surveyBlue);
    if (i<12 || i%3) return;
    auto point=[&](float t,float y){return lerp((a+d)*.5f,(b+c)*.5f,t)+V3{0,-y,.022f};};
    const V3 tip=point(.92f,0),base=point(.66f,0);
    g.quad(point(.05f,-2.1f),point(.31f,-2.1f),tip,base,surveyGold);
    g.quad(base,tip,point(.31f,2.1f),point(.05f,2.1f),surveyGold);
}

// Use the two crossing piers as bracket seats. All new stems stand off the carriageway.
void surveySupport(Geo g,float x,float foot,float center,float z,bool bracket) {
    constexpr float knee=14.f;
    if (!bracket) {
        const float bottom=Shelf-.35f;
        solidBox(g,{x,foot,(bottom+knee)*.5f},{2.05f,2.15f,knee-bottom},surveyCast);
        solidBox(g,{x,foot,bottom+.58f},{2.5f,2.6f,1.16f},surveyWeb);
    }
    if (g.mesh.layout) return;
    g.box({x,foot,knee},{2.6f,2.7f,.8f},surveyWeb);
    g.box({x,center,z-1.93f},{2.3f,6.22f,.96f},surveyWeb);
    for (float side:{-1.f,1.f})
        g.beam({x,foot+side*.54f,knee},{x,center+side*2.23f,z-2.14f},1.35f,1.13f,surveyCast);
}
} // namespace

void surveyKerb(City& city) {
    Road& road=city.roads[surveyJump.road];
    const float a=forkStation(road,splitRow),b=forkStation(road,0);
    road.driveways.push_back({(a+b)*.5f,-1,b-a,true});
}

bool surveyHeight(const City& city,V3 p,float& z,V2* slope) {
    if (p.x<surveyJump.toe.x || p.x>2240 || p.y<-909 || p.y>-804 || p.z<18 || p.z>25) return false;
    const Road& road=city.roads[surveyJump.road];
    int lo=0,hi=toeRow;
    float xa,xb;
    V3 a=surveyRow(road,lo,xa),b=surveyRow(road,hi,xb);
    if (p.x>xa) return false;
    while (hi-lo>1) {
        const int mid=(hi+lo)/2;
        float x;
        const V3 row=surveyRow(road,mid,x);
        if (p.x>x) {hi=mid;xb=x;b=row;}
        else {lo=mid;xa=x;a=row;}
    }
    const V3 row=lerp(a,b,(xa-p.x)/(xa-xb));
    if (-p.y<row.x || -p.y>row.y || std::abs(p.z-row.z)>1) return false;
    z=row.z;
    if (slope) *slope={(b.z-a.z)/(xb-xa),0};
    return true;
}

void surveyGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    if (cell.x<cellCoord(1900) || cell.x>cellCoord(2340) || cell.y<cellCoord(-920) || cell.y>cellCoord(-740)) return;
    const Road& road=city.roads[surveyJump.road];
    auto owns=[&](V3 p){return cellCoord(p.x)==cell.x && cellCoord(p.y)==cell.y;};
    Geo g{out.mesh};
    if (!g.mesh.layout && detail<2) for (int k=4;k>0;--k) {
        const float s=forkStation(road,0)+k*22.f;
        auto mark=[&](float t,float y){return road.surface(s-t,-road.laneOffset(1)-y)+Up*.024f;};
        if (!owns(mark(0,0))) continue;
        const V3 base=mark(1.35f,.45f),tip=mark(2.35f,.45f);
        g.quad(mark(-1.8f,-1.26f),mark(-.8f,-1.26f),tip,base,surveyGold);
        g.quad(base,tip,mark(-.8f,1.26f),mark(-1.8f,1.26f),surveyGold);
    }
    float xa;
    V3 a=surveyRow(road,0,xa);
    for (int i=0;i<toeRow+9;++i) {
        float xb;
        const V3 b=surveyRow(road,i+1,xb);
        const V3 center{.5f*(xa+xb),-.25f*(a.x+a.y+b.x+b.y),.5f*(a.z+b.z)};
        if (owns(center))
            surveyPanel(g,{xa,-a.x,a.z},{xb,-b.x,b.z},{xb,-b.y,b.z},{xa,-a.y,a.z},i,detail);
        auto support=[&](float x,float y,bool bracket=false) {
            if (x>xa || x<=xb || !owns({x,y,0})) return;
            const V3 seat=lerp(a,b,(xa-x)/(xa-xb));
            surveySupport(g,x,y,-.5f*(seat.x+seat.y),seat.z,bracket);
        };
        support(2190,-816);
        support(2159.9f,-836.7f,true);
        support(2121.9f,-843.3f,true);
        support(2079,-883);
        for (float x:{2040.f,2000.f,1952.f,1916.f}) support(x,-913);
        a=b;
        xa=xb;
    }
}
} // namespace night

#include "NSMesh.h"

namespace night {
namespace {

// All distances are measured on the flat quay, from the middle of each yard.
// Both sides of a jump roll back into the paving so a rider can cross it in
// either direction, or carve off the side instead of taking the full lip.
float deck(V2 p,float top,float approach,float back,float width) {
    return smooth(top+approach,top,p.x)*smooth(-top-back,-top,p.x)
        *smooth(width+std::min(back,15.f),width,std::abs(p.y));
}

constexpr V2 North{-11,-49},South{8,49};
constexpr float Radius=27, Run=23;

float bowl(V2 p,float gate,float height) {
    const float radius=len(V2{std::max(0.f,std::abs(p.x)-Run),p.y});
    // Each bowl opens towards the central run. The two cuts are staggered.
    const float cut=smooth(6,22,std::abs(p.x-gate));
    const float side=p.y*gate>0 ? cut : 1;
    return height*side*smooth(Radius-17,Radius-1,radius)*smooth(Radius+16,Radius+1,radius);
}

constexpr float Launch=-31.5f;
constexpr V2 Hips[]={{-32,73},{26,73}};
constexpr V2 Ridges[]={{-32,-69},{0,-69},{32,-69}};

float jumps(V2 p) {
    // A long landing off the street, three short rollers, then a half-pipe
    // with open ends and a pair of angled hips along its far side.
    float h=2.5f*deck(p-V2{28,Launch},2.5f,22,15,6)+1.9f*deck(p-V2{2,Launch},2,12,40,6);
    for (V2 ridge:Ridges) h+=2.4f*deck(p-ridge,1,13,11,6);
    const float wall=std::abs(p.y-23);
    h+=5.2f*smooth(5,22,wall)*smooth(40,24,wall)*smooth(61,39,std::abs(p.x));
    for (V2 hip:Hips) {
        const float side=hip.x>0 ? 1.f : -1.f;
        h+=3.3f*deck({p.x-hip.x+side*.48f*(p.y-hip.y),p.y-hip.y},2,16,12,4);
    }
    return h;
}

void floodlights(Tile& out,const Cell& cell,const StuntPark& park,RGB color,int detail) {
    constexpr Mat zinc=steel(0x79848a,.42f),housing=steel(0x343e47,.53f);
    for (float side:{-1.f,1.f}) for (float end:{-1.f,0.f,1.f}) {
        const V2 local{end*(park.half.x-3),side*(park.half.y-(end==0 ? 3 : 31))};
        const V2 foot=park.center+local;
        if (cell.x!=cellCoord(foot.x) || cell.y!=cellCoord(foot.y)) continue;
        Geo g{out.mesh,pose({foot,Shelf+park.rise(local)},heading(-local))};
        if (g.fixture({1,1},17)) continue;
        g.box({0,0,.64f},{1,1,1.28f},laid(Cover::Cast,0x838481,.77f));
        g.cone({0,0,1.24f},{0,0,17},.23f,.11f,zinc,8);
        g.box({0,0,1.3f},{1.02f,1.02f,.12f},lit(color,1.1f));
        g.box({0,0,16.7f},{.24f,4.6f,.23f},housing);
        for (int i=-1;i<=1;++i) {
            Geo head=g.local({.23f,1.55f*i,16.8f},i*.25f,-.52f);
            head.box({},{.35f,1.4f,.94f},housing);
            head.box({.18f,0,0},{.04f,1.28f,.82f},lit(0xfff5df,4.6f));
        }
        if (detail<2) out.lights.push_back({g.frame.point({1,0,16.5f}),0xfff4e3,96,146000,
                                            unit(g.frame.x*.93f-Up*.42f),54,16.5f,.4f});
    }
}

void ridingSurface(Geo g,const StuntPark& park,RGB color,bool marine,int detail) {
    const int step=detail==0 ? 1 : detail==1 ? 2 : 4;
    const int nx=int(park.half.x*2)/step,ny=int(park.half.y*2)/step;
    const RGB apron=marine ? 0x69777a : 0x716e68;
    const RGB concrete=marine ? 0xa8b8b5 : 0xb9b2a4;
    const RGB coping=marine ? 0x167f88 : 0xcd5524;
    for (int y=0;y<=ny;++y) for (int x=0;x<=nx;++x) {
        const V2 p=V2{float(x*step),float(y*step)}-park.half;
        const float z=park.rise(p);
        const V2 grade=park.slope(p);
        const float rim=smooth(1.6f,2.4f,z)*smooth(.21f,.04f,len(grade));
        const RGB paint=mixColor(apron,concrete,smooth(.05f,1.2f,z));
        Mat finish=paved(Cover::Cast,mixColor(paint,coping,rim),.67f);
        finish.glow=.16f*rim;
        const auto i=g.vertex({p,z+.006f},{-grade,1},p*.2f,finish);
        if (!x || !y) continue;
        g.face(i-nx-2,i-nx-1,i-1);
        g.face(i-1,i-nx-1,i);
    }
    if (detail==2) return;

    // Painted guides follow the same profile as the tires. Short spans let
    // the stripes follow a curved wall without cutting across the concrete.
    const Mat stripe{color,.51f,0,.54f,Surface::Marking};
    constexpr Mat white{0xe7e7d9,.56f,0,.17f,Surface::Marking};
    auto at=[&](V2 p) {return V3{p,park.rise(p)+(detail ? .105f : .036f)};};
    auto line=[&](V2 a,V2 b,float width,Mat m) {
        const V2 r=right(unit(b-a))*(width*.5f);
        const int n=std::max(1,int(std::ceil(len(b-a)/step)));
        V2 prev=a;
        for (int i=1;i<=n;++i) {
            const V2 next=lerp(a,b,float(i)/n);
            g.quad(at(prev-r),at(next-r),at(next+r),at(prev+r),m);
            prev=next;
        }
    };
    auto kicker=[&](V2 lip,float run,float span) {
        const float sign=run>0 ? 1.f : -1.f;
        for (float side:{-1.f,1.f}) {
            line(lip+V2{run,side*span},lip+V2{0,side*span},.35f,stripe);
            for (int i=0;i<3;++i) {
                const V2 tip=lip+V2{run*(.35f+.17f*i),0};
                line(tip,tip+V2{sign*1.65f,side*(span-1.4f)},.52f,i ? stripe : white);
            }
        }
        line(lip-V2{0,span},lip+V2{0,span},.32f,white);
    };
    if (marine) {
        kicker({38,0},20,5.8f);
        kicker({-60,21},-18,5);
        for (V2 center:{North,South}) for (float side:{-1.f,1.f}) {
            const V2 end=center+V2{Run*side,0};
            // A continuous band along the rolled coping, including the two cut-ins.
            line(center+V2{-Run,side*Radius},center+V2{Run,side*Radius},.55f,stripe);
            for (int i=0;i<80;++i) {
                const V2 a=dir(Pi*(i/80.f-.5f))*side,b=dir(Pi*((i+1)/80.f-.5f))*side;
                g.quad(at(end+a*26.725f),at(end+a*27.275f),at(end+b*27.275f),at(end+b*26.725f),stripe);
                if (i%4<2) line(end+a*17,end+b*17,.29f,white);
            }
            for (int i=-4;i<=4;++i)
                line(center+V2{5.f*i-1.25f,side*17},center+V2{5.f*i+1.25f,side*17},.29f,white);
        }
    } else {
        kicker({30.5f,Launch},22,5.8f);
        for (float side:{-1.f,1.f}) line({0,Launch+side*6},{-40,Launch+side*6},.32f,stripe);
        for (V2 ridge:Ridges) kicker(ridge+V2{1,0},13,5.8f);
        for (V2 hip:Hips) {
            const float lean=hip.x>0 ? .48f : -.48f;
            for (float x:{-2.f,2.f}) line(hip+V2{x+7*lean,-7},hip+V2{x-7*lean,7},.46f,stripe);
        }
        for (float side:{-1.f,1.f}) {
            const V2 lip{0,23+23*side};
            line(lip-V2{44,0},lip+V2{44,0},.6f,stripe);
            for (int i=-5;i<=5;++i) {
                const V2 p=lip+V2{7.f*i,-2*side};
                line(p,p-V2{0,side*(i%2 ? 3.f : 6.f)},.35f,white);
            }
        }
    }
}

} // namespace

Spawn StuntPark::start(const City& city) const {
    // A short run-up lets even the fastest bikes land within the yard.
    const V3 p{center.x+half.x+5,entrance.y,Shelf};
    return {p,Pi,city.sample(p,road).road};
}

float StuntPark::rise(V2 p) const {
    const float edge=std::min(half.x-std::abs(p.x),half.y-std::abs(p.y));
    if (edge<=0) return 0;
    const float h=zoneAt(center)==Zone::Breakwater ?
        bowl(p-North,11,4.2f)+bowl(p-South,-11,4.9f)
        +2.2f*deck(p-V2{36,0},2,20,13,5.8f)+2.8f*deck({-58-p.x,p.y-21},2,18,11,5)
        : jumps(p);
    return (.05f+h)*smooth(0,2,edge);
}

V2 StuntPark::slope(V2 p) const {
    constexpr V2 dx{.1f,0},dy{0,.1f};
    return V2{rise(p+dx)-rise(p-dx),rise(p+dy)-rise(p-dy)}*5;
}

void stuntParkGeometry(Tile& out,const Cell& cell,int detail) {
    for (const StuntPark& park:StuntParks) {
        const bool marine=zoneAt(park.center)==Zone::Breakwater;
        const RGB color=marine ? 0x51e5df : 0xff9042;
        floodlights(out,cell,park,color,detail);
        if (out.mesh.fixturesOnly() || cell.x!=cellCoord(park.center.x) || cell.y!=cellCoord(park.center.y)) continue;
        ridingSurface({out.mesh,pose({park.center,Shelf},0)},park,color,marine,detail);
    }
}

} // namespace night

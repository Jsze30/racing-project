#include "NSMesh.h"

namespace night {

float StuntPark::loopRadius() const {return zoneAt(center)==Zone::Breakwater ? 23.f : 30.f;}

// A full turn shifts over one lane so the exit lies clear of the approach.
// The winding rate vanishes at both ends, where the track joins level pavement.
Frame StuntPark::loop(float angle) const {
    const float r=loopRadius(),s=std::sin(angle),c=std::cos(angle);
    constexpr float offset=22.f/Tau;
    const V3 at{center.x-r*s,entrance.y+offset*(angle-s),Shelf+.05f+r*(1-c)};
    const V3 along=unit(V3{-r*c,offset*(1-c),r*s});
    const V3 up{s,0,c};
    return {at,along,cross(up,along),up};
}

void parkLoopGeometry(Geo g,const StuntPark& park,RGB color,int detail);
std::span<const Jump> breakwaterKickers();
std::span<const Jump> kilnKickers();
float breakwaterRise(V2 p);
float kilnRise(V2 p);
void breakwaterPaint(Geo g,const StuntPark& park,RGB color,int detail);
void kilnPaint(Geo g,const StuntPark& park,RGB color,int detail);

// Interpolate the same diagonal as the concrete mesh, even on the steep
// faces where a stripe at the smooth height would cut in and out of view.
void parkStripe(Geo g,const StuntPark& park,int detail,V2 a,V2 b,float width,Mat m) {
    const float step=detail ? 2.f : 1.f;
    const auto at=[&](V2 p) {
        const V2 grid=(p+park.half)/step;
        const V2 cell{std::floor(grid.x),std::floor(grid.y)};
        const V2 f=grid-cell,origin=cell*step-park.half;
        const float h10=park.rise(origin+V2{step,0}),h01=park.rise(origin+V2{0,step});
        const float z=f.x+f.y<1 ? h10*f.x+h01*f.y+park.rise(origin)*(1-f.x-f.y)
            : h10*(1-f.y)+h01*(1-f.x)+park.rise(origin+V2{step,step})*(f.x+f.y-1);
        return V3{p,z+.032f};
    };
    const V2 r=right(unit(b-a))*(width*.5f);
    const int n=std::max(1,int(std::ceil(len(b-a)*2/step)));
    V3 left=at(a-r),far=at(a+r);
    for (int i=1;i<=n;++i) {
        const V2 next=lerp(a,b,float(i)/n);
        const V3 l=at(next-r),h=at(next+r);
        g.quad(left,l,h,far,m);
        left=l;
        far=h;
    }
}

namespace {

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

    const Mat stripe{color,.51f,0,.54f,Surface::Marking};
    constexpr Mat white{0xe7e7d9,.56f,0,.17f,Surface::Marking};
    auto line=[&](V2 a,V2 b,float width,Mat m) {parkStripe(g,park,detail,a,b,width,m);};
    for (const Jump& ramp:park.kickers()) {
        const auto point=[&](float s,float y){return ramp.at(s,y).xy();};
        const float span=ramp.width*.5f-.65f;
        for (float side:{-1.f,1.f}) {
            line(point(-6,side*span),point(ramp.length,side*span),.48f,stripe);
            for (int i=0;i<4;++i) {
                const float station=ramp.length*(.80f-.20f*i);
                line(point(station,0),point(station-2.2f,side*(span-1.2f)),.68f,i ? stripe : white);
            }
        }
        line(point(ramp.length-.5f,-span),point(ramp.length-.5f,span),.40f,white);
    }
    // Inbound paint tapers from the portal to the track. The return lane
    // is offset by a full track width so the two paths never cross.
    for (float side:{-1.f,1.f}) {
        const float y=park.entrance.y-park.center.y+(side<0 ? 22.f : 0.f);
        const float end=side*park.half.x;
        for (float edge:{-1.f,1.f}) {
            const float outer=y+edge*(StuntPark::LoopHalfWidth-.5f);
            const float inner=y+edge*(StuntPark::LoopHalfWidth-1.1f);
            line({0,outer},{end*.64f,outer},.52f,stripe);
            line({0,inner},{end*.64f,inner},.20f,white);
            if (side>0) line({end*.64f,inner},{end,y+edge*5.52f},.18f,white);
        }
        for (float x=0;x<park.half.x*.64f;x+=9.f)
            line({side*x,y},{side*(x+4.5f),y},.24f,white);
    }
    if (marine) breakwaterPaint(g,park,color,detail);
    else kilnPaint(g,park,color,detail);
}

} // namespace

Spawn StuntPark::start(const City& city) const {
    const V3 p{center.x+half.x-7,entrance.y,Shelf+.05f};
    return {p,Pi,city.sample(p,road).road};
}

std::span<const Jump> StuntPark::kickers() const {
    return zoneAt(center)==Zone::Breakwater ? breakwaterKickers() : kilnKickers();
}

float StuntPark::rise(V2 p) const {
    const float edge=std::min(half.x-std::abs(p.x),half.y-std::abs(p.y));
    if (edge<=0) return 0;
    float h=zoneAt(center)==Zone::Breakwater ? breakwaterRise(p) : kilnRise(p);
    for (const Jump& ramp:kickers()) {
        const V2 d=p-ramp.toe.xy();
        const float s=dot(d,ramp.direction),outside=std::abs(cross(ramp.direction,d))-.5f*ramp.width;
        if (s<=0 || s>=ramp.length+16 || outside>=9) continue;
        const float taper=smooth(9,0,outside)*smooth(ramp.length+16,ramp.length,s);
        h=std::max(h,ramp.rise(s)*taper);
    }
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
        parkLoopGeometry({out.mesh,pose({},0)},park,color,detail);
    }
}

} // namespace night

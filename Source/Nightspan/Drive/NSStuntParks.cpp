#include "NSMesh.h"

namespace night {

float StuntPark::loopRadius() const {return zoneAt(center)==Zone::Breakwater ? 23.f : 30.f;}

// A full turn shifts over one lane so the exit lies clear of the approach.
// The winding rate vanishes at both ends, where the track joins level pavement.
Frame StuntPark::loop(float angle) const {
    const float r=loopRadius(),s=std::sin(angle),c=std::cos(angle);
    constexpr float offset=LaneShift/Tau;
    const V3 at{center.x+loopX-r*s,entrance.y+offset*(angle-s),Shelf+.05f+r*(1-c)};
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

namespace {

// Concrete and markings use the same triangles in park coordinates. The Geo
// origin is the low corner of the streaming cell, even for a partial tile.
void parkTriangles(V2 cell,const StuntPark& park,int detail,V2 from,V2 to,auto face) {
    const V2 end=cell+V2{CellSize,CellSize};
    V2 lo{std::max(cell.x,-park.half.x),std::max(cell.y,-park.half.y)};
    V2 hi{std::min(end.x,park.half.x),std::min(end.y,park.half.y)};
    // The avenue runs along the boundary between the two halves.
    if (park.avenueHalf>0) {
        if (cell.x<0) hi.x=std::min(hi.x,-park.avenueHalf);
        else lo.x=std::max(lo.x,park.avenueHalf);
    }
    if (from.x>=hi.x || from.y>=hi.y || to.x<=lo.x || to.y<=lo.y) return;
    const float step=float(1<<detail);
    const auto first=[&](float low,float start,float half) {
        return std::floor((std::max(low,start)+half)/step)*step-half;
    };
    const float x0=first(lo.x,from.x,park.half.x),y0=first(lo.y,from.y,park.half.y);
    for (float y=y0;y<std::min(to.y,hi.y);y+=step) for (float x=x0;x<std::min(to.x,hi.x);x+=step) {
        const V2 a{std::max(lo.x,x),std::max(lo.y,y)},c{std::min(hi.x,x+step),std::min(hi.y,y+step)};
        const V2 b{c.x,a.y},d{a.x,c.y};
        // A coarse tile meets any finer neighbour at every one-metre sample.
        if (detail && (a.x==cell.x || a.y==cell.y || c.x==end.x || c.y==end.y)) {
            const V2 mid=(a+c)*.5f;
            auto edge=[&](V2 p,V2 q,bool shared) {
                const int n=shared ? int(std::abs(p.x-q.x)+std::abs(p.y-q.y)) : 1;
                for (int i=0;i<n;++i) face(mid,lerp(p,q,float(i)/n),lerp(p,q,float(i+1)/n));
            };
            edge(a,b,a.y==cell.y);
            edge(b,c,c.x==end.x);
            edge(c,d,c.y==end.y);
            edge(d,a,a.x==cell.x);
        } else {
            face(a,b,d);
            face(d,b,c);
        }
    }
}

} // namespace

void parkStripe(Geo g,const StuntPark& park,int detail,V2 a,V2 b,float width,Mat m) {
    const V2 cell=g.frame.origin.xy()-park.center;
    const V2 along=unit(b-a),across=right(along);
    const float half=.5f*width,axisOffset=dot(a,across);
    const V2 from{std::min(a.x,b.x)-half,std::min(a.y,b.y)-half};
    const V2 to{std::max(a.x,b.x)+half,std::max(a.y,b.y)+half};
    auto at=[&](V2 p){return V3{p,park.rise(p)+.032f};};
    parkTriangles(cell,park,detail,from,to,[&](V2 p,V2 q,V2 r) {
        // Most of the bounding box of a diagonal guide is bare concrete.
        const float u=dot(p,across),v=dot(q,across),w=dot(r,across);
        if (std::min({u,v,w})>=axisOffset+half || std::max({u,v,w})<=axisOffset-half) return;
        // Cut the concrete face to the four edges of the stripe. The result
        // stays parallel to the surface even on the lip of a steep kicker.
        std::array<V3,7> poly{at(p),at(q),at(r)};
        const V3 normal=cross(poly[1]-poly[0],poly[2]-poly[0]);
        int count=3;
        auto cut=[&](V2 axis,float limit) {
            if (count<3) return;
            std::array<V3,7> clipped{};
            V3 last=poly[count-1];
            int n=0;
            for (int i=0;i<count;++i) {
                const V3 next=poly[i];
                const float before=dot(last.xy(),axis)-limit,after=dot(next.xy(),axis)-limit;
                if (before*after<0) clipped[n++]=lerp(last,next,before/(before-after));
                if (after>=0) clipped[n++]=next;
                last=next;
            }
            count=n;
            poly=clipped;
        };
        cut(along,dot(a,along));
        cut(-along,dot(b,-along));
        cut(across,axisOffset-half);
        cut(-across,-axisOffset-half);
        if (count<3) return;
        const auto base=static_cast<std::uint32_t>(g.mesh.vertices.size());
        for (int i=0;i<count;++i) {
            const auto j=g.vertex(poly[i]-V3{cell,0},normal,poly[i].xy()*.5f,m);
            if (i>=2 && cross((poly[i-1]-poly[0]).xy(),(poly[i]-poly[0]).xy())>1.e-7f)
                g.face(base,j-1,j);
        }
    });
}

namespace {

void floodlights(Tile& out,const Cell& cell,const StuntPark& park,RGB color,bool marine,int detail) {
    constexpr Mat zinc=steel(0x79848a,.42f),housing=steel(0x343e47,.53f);
    const float height=marine ? 19.f : 32.f;
    auto place=[&](V2 local,V2 inward) {
        const V2 foot=park.center+local;
        if (cell.x!=cellCoord(foot.x) || cell.y!=cellCoord(foot.y)) return;
        if (park.inset(local)<3 || park.rise(local)>.05f || len2(park.slope(local))>0) return;
        Geo g{out.mesh,pose({foot,Shelf+.05f},heading(inward))};
        if (g.fixture({1,1},height)) return;
        g.box({0,0,.64f},{1,1,1.28f},laid(Cover::Cast,0x838481,.77f));
        g.cone({0,0,1.24f},{0,0,height},.27f,.11f,zinc,8);
        g.box({0,0,1.3f},{1.02f,1.02f,.12f},lit(color,1.1f));
        g.box({0,0,height-.3f},{.24f,4.6f,.23f},housing);
        for (int i=-1;i<=1;++i) {
            Geo head=g.local({.23f,1.55f*i,height-.2f},i*.25f,-.72f);
            head.box({},{.35f,1.4f,.94f},housing);
            head.box({.18f,0,0},{.04f,1.28f,.82f},lit(0xfff5df,4.6f));
        }
        if (detail<2) out.lights.push_back({g.frame.point({1,0,height-.5f}),0xfff4e3,
            marine ? 168.f : 305.f,marine ? 210000.f : 560000.f,
            unit(g.frame.x-Up*.88f),54,height-.5f,.4f});
    };
    // Leave the ends of the jumps and the two loop lanes open for runout.
    for (float side:{-1.f,1.f}) {
        if (marine) {
            for (float x:{-262.f,-162.f,-62.f,18.f,174.f,262.f})
                place({x,side*(park.half.y-3)},{-x*.002f,-side});
        } else {
            for (float x:{-154.f,-52.f,52.f,154.f})
                place({x,side*(park.half.y-4)},{-x*.002f,-side});
            for (float y:{-394.f,-232.f,-76.f,44.f,202.f,310.f,396.f})
                place({side*(park.half.x-4),y},{-side,-y*.0008f});
        }
    }
}

void ridingSurface(Geo g,const StuntPark& park,RGB color,bool marine,int detail) {
    const V2 cell=g.frame.origin.xy()-park.center;
    constexpr int stride=int(CellSize)+1;
    std::vector<std::uint32_t> indices(stride*stride);
    const RGB apron=marine ? 0x69777a : 0x716e68;
    const RGB concrete=marine ? 0xa8b8b5 : 0xb9b2a4;
    const RGB coping=marine ? 0x167f88 : 0xcd5524;
    auto corner=[&](V2 p) {
        const V2 point=p-cell;
        auto& index=indices[int(point.y)*stride+int(point.x)];
        if (index) return index-1;
        const float z=park.rise(p);
        const V2 grade=park.slope(p);
        const float rim=smooth(1.6f,2.4f,z)*smooth(.21f,.04f,len(grade));
        const RGB paint=mixColor(apron,concrete,smooth(.05f,1.2f,z));
        Mat finish=paved(Cover::Cast,mixColor(paint,coping,rim),.67f);
        finish.glow=.16f*rim;
        index=1+g.vertex({point,z+.006f},{-grade,1},p*.2f,finish);
        return index-1;
    };
    parkTriangles(cell,park,detail,-park.half,park.half,[&](V2 a,V2 b,V2 c) {
        g.face(corner(a),corner(b),corner(c));
    });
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
                line(point(station,side*.14f),point(station-2.2f,side*(span-1.2f)),.68f,i ? stripe : white);
            }
        }
        line(point(ramp.length-.5f,.24f-span),point(ramp.length-.5f,span-.24f),.40f,white);
    }
    // The exit guides stop before the first kicker's approach stripes.
    for (float side:{-1.f,1.f}) {
        const float y=park.entrance.y-park.center.y+(side<0 ? StuntPark::LaneShift : 0.f);
        const float distance=side<0 ? (marine ? 46.f : 40.f) : park.half.x-park.loopX;
        const float end=park.loopX+side*distance;
        for (float edge:{-1.f,1.f}) {
            const float outer=y+edge*(StuntPark::LoopHalfWidth-.5f);
            const float inner=y+edge*(StuntPark::LoopHalfWidth-1.1f);
            line({park.loopX,outer},{end,outer},.52f,stripe);
            line({park.loopX,inner},{end,inner},.20f,white);
        }
        for (float x=0;x<distance;x+=9.f)
            line({park.loopX+side*x,y},{park.loopX+side*std::min(x+4.5f,distance),y},.24f,white);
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
    const float edge=inset(p);
    if (edge<=0) return 0;
    const bool marine=zoneAt(center)==Zone::Breakwater;
    float h=marine ? breakwaterRise(p) : kilnRise(p);
    for (const Jump& ramp:marine ? breakwaterKickers() : kilnKickers()) {
        const V2 d=p-ramp.toe.xy();
        if (std::abs(d.y)>=.5f*ramp.width+9+std::abs(ramp.direction.y)*(ramp.length+16)) continue;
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
    const V2 origin{cell.x*CellSize,cell.y*CellSize};
    for (const StuntPark& park:StuntParks) {
        const V2 low=origin-park.center;
        if (low.x>=park.half.x || low.y>=park.half.y ||
            low.x+CellSize<=-park.half.x || low.y+CellSize<=-park.half.y) continue;
        const bool marine=zoneAt(park.center)==Zone::Breakwater;
        const RGB color=marine ? 0x51e5df : 0xff9042;
        floodlights(out,cell,park,color,marine,detail);
        if (out.mesh.fixturesOnly()) continue;
        ridingSurface({out.mesh,pose({origin,Shelf},0)},park,color,marine,detail);
        const V2 loop=park.marker();
        if (cell.x==cellCoord(loop.x) && cell.y==cellCoord(loop.y))
            parkLoopGeometry({out.mesh,pose({},0)},park,color,detail);
    }
}

} // namespace night

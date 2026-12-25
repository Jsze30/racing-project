#include "NSMesh.h"

namespace night {
namespace {
constexpr auto& lantern=Jumps[28];
constexpr float landing=94,merge=300,endRise=570;
constexpr Mat riseAsphalt{0x9da3af,.39f,0,0,Surface::Asphalt};
constexpr Mat riseConcrete{0x93999b,.72f,0,0,Surface::Concrete};
constexpr Mat riseSoffit{0x505d68,.8f,0,0,Surface::Concrete};
constexpr Mat riseWeb{0x315160,.45f,.42f,0,Surface::Metal};
constexpr Mat riseBearing=steel(0x343f4d,.46f);
constexpr Mat riseWhite{0xffefd0,.44f,.04f,.32f,Surface::Marking};
constexpr Mat riseAmber{0xf0b844,.42f,0,.12f,Surface::Marking};
constexpr float wallWidth=.45f;

// The extension overlaps the road for wheel contact only. The existing
// asphalt and its recessed structural flange each keep their full width.
bool riseRow(const City& city,float s,float edge,V3& left,V3& seam) {
    float lo,hi,z,slope;
    if (!lantern.extension(city,s,lo,hi,z,slope)) return false;
    const V2 center=lantern.toe.xy()+lantern.direction*s;
    left={center+right(lantern.direction)*lo,z};
    seam={center+right(lantern.direction)*std::min(edge,hi),z};
    return true;
}

void risePier(Geo g,V3 left,V3 seam,int detail) {
    const float width=seam.y-left.y;
    const V3 seat=(left+seam)*.5f-V3{0,Road::flangeWidth,.95f};
    const float base=Shelf-.42f-seat.z;
    const float spread=width*.22f;
    Geo pier=g.local(seat);
    solidBox(pier,{0,0,(base-1)*.5f},{1.85f,1.68f,-1-base},riseConcrete);
    solidBox(pier,{0,0,-.64f},{2.18f,2*spread+1.05f,.8f},riseSoffit);
    for (float side:{-1.f,1.f})
        solidBox(pier,{0,side*spread,-.09f},{1.52f,.84f,.30f},riseBearing);
    if (!detail) {
        solidBox(pier,{0,0,base+.52f},{2.38f,2.32f,1.04f},riseSoffit);
        if (!g.mesh.layout)
            pier.box({0,0,base+1.11f},{2.02f,1.95f,.14f},riseBearing);
    }
}

void riseWall(Geo g,V3 a,V3 b,float s,int detail) {
    const V3 out{0,-1,0};
    if (g.mesh.layout) {
        // Short, oriented footprints follow the taper and bound the grade
        // error to under 13 cm. The entire barrier sits outside the tires.
        const V2 axis=b.xy()-a.xy();
        const float width=wallWidth*unit(axis).x;
        Geo wall=g.local((a+b+out*wallWidth)*.5f,heading(axis));
        wall.fixture({len(axis),width},.80f+b.z-a.z,{0,0,-.05f-(b.z-a.z)*.5f});
        return;
    }
    auto band=[&](V2 low,V2 high,Mat finish) {
        const V3 p=out*low.x+Up*low.y,q=out*high.x+Up*high.y;
        g.quad(b+p,a+p,a+q,b+q,finish,{(b.x-a.x)/3,len(q-p)/3});
        if (s==landing && low.y<high.y)
            g.quad(a+p,a+out*wallWidth+Up*low.y,a+out*wallWidth+Up*high.y,a+q,finish);
    };
    if (detail==2) band({0,0},{.16f,.75f},riseConcrete);
    else {
        band({0,0},{0,.14f},riseSoffit);
        band({0,.14f},{.12f,.61f},riseConcrete);
        const bool guide=s>=merge || int(s)%16<4;
        band({.12f,.61f},{.12f,.705f},guide ? lit(s>=merge ? 0xffb24d : 0x88ffd2,1.45f) : riseBearing);
        band({.12f,.705f},{.16f,.75f},steel(0xb8c0c1,.31f));
    }
    band({.16f,.75f},{wallWidth,.75f},riseConcrete);
    band({wallWidth,.75f},{wallWidth,-.05f},riseSoffit);
}

// Continue the original 52 cm flange around the outside. The new box
// narrows to a point against the ramp girder at the end of the taper.
void riseDeck(Geo g,const Cell& cell,V3 a,V3 b,V3 c,V3 d,float s) {
    const V2 origin=cellCenter(cell.x,cell.y);
    auto uv=[&](V3 p){return (p.xy()-origin)*.25f;};
    g.panel(a,b,c,d,riseAsphalt,uv(a),uv(b),uv(c),uv(d));

    const V3 lip{0,-Road::flangeWidth,-.05f};
    const V3 back{0,-wallWidth,-.05f};
    g.quad(a+lip,b+lip,b+back,a+back,riseSoffit);
    // Descend the outside face, then traverse the soffit toward the ramp.
    auto band=[&](V3 p,V3 q,V3 r,V3 t,Mat finish) {
        g.quad(q,p,t,r,finish,{(b.x-a.x)/3,len(t-p)/3});
    };
    const V3 p=a+lip,q=b+lip,r=c+lip,t=d+lip;
    const V3 fall=Up*.32f;
    const V3 u=lerp(p,t,.18f)-Up*.9f,v=lerp(q,r,.18f)-Up*.9f;
    const V3 w=lerp(q,r,.82f)-Up*.9f,x=lerp(p,t,.82f)-Up*.9f;
    band(p,q,q-fall,p-fall,riseConcrete);
    band(p-fall,q-fall,v,u,riseWeb);
    band(u,v,w,x,riseSoffit);
    // The top corner is common to every ramp LOD. Meet it at an angle
    // so no panel shares the existing vertical fascia.
    band(x,w,r,t,riseWeb);
    if (s==landing) {
        g.quad(a+V3{0,-wallWidth,0},d,d-Up*.05f,a+back,riseBearing);
        g.quad(p,t,lerp(t,x,.32f/.9f),p-fall,riseConcrete);
        g.quad(p-fall,lerp(t,x,.32f/.9f),x,u,riseWeb);
    }
}

void risePaint(Geo g,V3 a,V3 b,V3 c,V3 d,float s,int detail) {
    const V3 lift=Up*.008f;
    auto stripe=[&](V3 p,V3 q,Mat ink) {
        const V3 dy{0,Road::stripeHalfWidth,0};
        g.quad(p+lift-dy,q+lift-dy,q+lift+dy,p+lift+dy,ink,{(q.x-p.x)/3.2f,1});
    };
    if (s<560) stripe(a+V3{0,.58f,0},b+V3{0,.58f,0},riseAmber);
    if (s<merge) stripe(d-V3{0,1.16f,0},c-V3{0,1.16f,0},riseWhite);
    if (!detail && s>=merge-32 && s<merge) {
        const V3 mark=d+lift;
        const V3 run=(c-d)*.43f;
        const V3 slant=run+V3{0,.42f,0},bar{.38f,0,.38f*run.z/run.x};
        const V3 p=mark-V3{0,.94f,0};
        g.quad(p,p+bar,p+bar+slant,p+slant,riseAmber);
    }
}

// Paired open chevrons sweep right toward the through lane. Keep all
// pigment on the new shoulder and clear of the solid line at the nose.
void riseArrows(Geo g,V3 center,float grade) {
    const V2 axis=unit(V2{1,.43f});
    auto point=[&](float along,float across) {
        const V2 delta=axis*along+right(axis)*across;
        return center+V3{delta,.008f+delta.x*grade};
    };
    for (float s:{-2.f,2.f}) {
        const V3 tip=point(s,0),base=point(s-.86f,0);
        for (float side:{-1.f,1.f}) {
            V3 p=point(s-2.15f,side*1.38f),q=point(s-3.01f,side*1.38f);
            if (side>0) g.quad(base,tip,p,q,riseWhite);
            else g.quad(q,p,tip,base,riseWhite);
        }
    }
}
} // namespace

void riseGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    if (cell.y!=cellCoord(lantern.toe.y) || cell.x<cellCoord(lantern.toe.x+landing) ||
        cell.x>cellCoord(lantern.toe.x+endRise)) return;
    const Road& road=city.roads[363];
    const float edge=road.path.front().y-road.halfWidth-lantern.toe.y;
    Geo g{out.mesh};
    auto owns=[&](float s){return cellCoord(lantern.toe.x+s)==cell.x;};
    // Match the on-ramp's 32 m pier bays. The last narrow bay bears
    // directly on the existing girder.
    for (float station=304;station<=720;station+=32) {
        const float s=road.at(station).x-lantern.toe.x;
        V3 left,seam;
        if (owns(s) && riseRow(city,s,edge,left,seam)) risePier(g,left,seam,detail);
    }
    // Clip each tier at the same tile boundary, even if one neighbor
    // collapses four castings into a single distant panel.
    const float start=cell.x*CellSize-lantern.toe.x;
    const float last=std::min(endRise,start+CellSize);
    const float step=detail==2 && !g.mesh.layout ? 16.f : 4.f;
    for (float s=std::max(landing,start);s<last;) {
        const float next=std::min(last,(std::floor(s/step)+1)*step);
        V3 a,b,c,d;
        if (riseRow(city,s,edge,a,d) && riseRow(city,next,edge,b,c)) {
            riseWall(g,a,b,s,detail);
            if (!g.mesh.layout) {
                riseDeck(g,cell,a,b,c,d,s);
                if (detail<2) risePaint(g,a,b,c,d,s,detail);
            }
        }
        s=next;
    }
    if (g.mesh.layout || detail==2) return;
    for (V2 mark:{V2{316,.35f},V2{366,.35f},V2{414,.65f},V2{448,3.1f},V2{486,4.88f}}) {
        float lo,hi,z,slope;
        if (owns(mark.x) && lantern.extension(city,mark.x,lo,hi,z,slope))
            riseArrows(g,{lantern.toe.xy()+mark,z},slope);
    }
}
} // namespace night

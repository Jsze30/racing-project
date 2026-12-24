#include "NSMesh.h"

namespace night {

void groundPatch(Geo g,const City& city,V2 center,V2 size,Mat finish,float repeat,float lift) {
    if (g.mesh.layout || size.x<=0 || size.y<=0 || repeat<=0) return;

    // Keep the patch axes for the grain, but measure height from the terrain.
    const V2 origin=g.frame.point({center,0}).xy();
    const V2 x=g.frame.x.xy(),y=g.frame.y.xy(),half=size*.5f;
    g.frame.origin={origin,lift};
    auto local=[&](V2 p) { return V2{dot(p,x),dot(p,y)}; };
    V2 phase=local(origin)/repeat;
    phase-=V2{std::floor(phase.x),std::floor(phase.y)};
    auto level=[&](float z) {
        g.quad({-half,z},{half.x,-half.y,z},{half,z},{-half.x,half.y,z},
               finish,size/repeat,phase-half/repeat);
    };

    const V2 extent{std::abs(x.x)*half.x+std::abs(y.x)*half.y,
                    std::abs(x.y)*half.x+std::abs(y.y)*half.y};
    const V2 lo=origin-extent,hi=origin+extent;
    // Yard placements inside a closed block sit behind the outer edge
    // of its apron. Retain the finish height and phase on the raised base.
    if (const auto owner=city.cells.find(cellKey(cellCoord(origin.x),cellCoord(origin.y)));
        owner!=city.cells.end() && owner->second.onPromenade(origin)) {
        level(6.f);
        return;
    }
    // Reclaimed land has no relief mesh. Most small marks stay in one such cell.
    if (cellCoord(lo.x)==cellCoord(hi.x) && cellCoord(lo.y)==cellCoord(hi.y)) {
        const auto it=city.cells.find(cellKey(cellCoord(lo.x),cellCoord(lo.y)));
        if (it!=city.cells.end() && it->second.ground.empty()) {
            level(Shelf);
            return;
        }
    }

    // Check every node under the bounds. Four equal corners can hide a crest.
    constexpr float step=8.f;
    const int left=int(std::floor(lo.x/step)),rightEdge=int(std::ceil(hi.x/step));
    const int bottom=int(std::floor(lo.y/step)),top=int(std::ceil(hi.y/step));
    auto node=[&](int i,int j) {
        const V2 p{i*step,j*step};
        // A dry yard can have a grid corner beyond the edge of the quay.
        return V3{local(p-origin),std::max(Shelf,city.landHeight(p))};
    };
    const float base=node(left,bottom).z;
    bool flat=true;
    for (int j=bottom;j<=top && flat;++j)
        for (int i=left;i<=rightEdge && flat;++i)
            flat=node(i,j).z==base;
    if (flat) {
        level(base);
        return;
    }

    // Clip each terrain face in patch space. Carry its height along cut edges
    // and intersect from the inside endpoint on both sides of a shared edge.
    auto emit=[&](std::array<V3,8> poly,int count) {
        const V3 normal=cross(poly[1]-poly[0],poly[2]-poly[0]);
        auto clip=[&](V2 axis,float limit) {
            if (count<3) return;
            std::array<V3,8> next{};
            int n=0;
            V3 a=poly[count-1];
            float da=limit-dot(a.xy(),axis);
            for (int k=0;k<count;++k) {
                const V3 b=poly[k];
                const float db=limit-dot(b.xy(),axis);
                if (da*db<0) {
                    V3 hit=da>0 ? lerp(a,b,da/(da-db)) : lerp(b,a,db/(db-da));
                    if (axis.x) hit.x=axis.x*limit;
                    else hit.y=axis.y*limit;
                    next[n++]=hit;
                }
                if (db>=0) next[n++]=b;
                a=b;
                da=db;
            }
            poly=next;
            count=n;
        };
        clip({1,0},half.x);
        clip({-1,0},half.x);
        clip({0,1},half.y);
        clip({0,-1},half.y);
        if (count<3) return;
        // A corner clipped twice can collapse at world precision. Only emit
        // vertices once their triangle has positive area in the final mesh.
        auto vertex=[&](int k) {
            return g.vertex(poly[k],normal,phase+poly[k].xy()/repeat,finish);
        };
        const V2 anchor=g.frame.point(poly[0]).xy();
        V2 previous=g.frame.point(poly[1]).xy()-anchor;
        const auto start=static_cast<std::uint32_t>(g.mesh.vertices.size());
        for (int k=2;k<count;++k) {
            const V2 current=g.frame.point(poly[k]).xy()-anchor;
            if (cross(previous,current)>0) {
                if (g.mesh.vertices.size()==start) {
                    vertex(0);
                    vertex(k-1);
                }
                const auto end=vertex(k);
                g.face(start,end-1,end);
            } else if (g.mesh.vertices.size()!=start) continue;
            previous=current;
        }
    };
    for (int j=bottom;j<top;++j) {
        V3 a=node(left,j),d=node(left,j+1);
        for (int i=left;i<rightEdge;++i) {
            const V3 b=node(i+1,j),c=node(i+1,j+1);
            // NSTerrain splits on a-c. Keep a single face when both slopes agree.
            if (b.z-a.z==c.z-d.z) emit({a,b,c,d},4);
            else {
                emit({a,b,c},3);
                emit({a,c,d},3);
            }
            a=b;
            d=c;
        }
    }
}

} // namespace night

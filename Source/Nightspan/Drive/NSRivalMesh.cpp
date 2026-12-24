#include "NSMesh.h"
#include <bit>

namespace night {
namespace {

// Accumulate squared distance to the original face planes in local coordinates.
// The constant term cancels when comparing moves from the same vertex.
struct RivalPlanes {
    V3 diagonal{}, mixed{}, linear{};

    void add(V3 n, float weight) {
        diagonal += V3{n.x*n.x,n.y*n.y,n.z*n.z}*weight;
        mixed += V3{n.x*n.y,n.y*n.z,n.z*n.x}*weight;
    }

    V3 product(V3 d) const {
        return {diagonal.x*d.x + mixed.x*d.y + mixed.z*d.z,
                diagonal.y*d.y + mixed.x*d.x + mixed.y*d.z,
                diagonal.z*d.z + mixed.z*d.x + mixed.y*d.y};
    }

    void absorb(const RivalPlanes& other, V3 delta) {
        diagonal += other.diagonal;
        mixed += other.mixed;
        linear += other.linear + other.product(delta);
    }
};

// Emissive strips, glazing and polished trim remain legible at racing distance.
float rivalWeight(const Mat& mat) {
    if (mat.glow>0) return 32;
    if (mat.surface==Surface::Glass) return 10;
    if (mat.surface==Surface::Paint) return 4;
    if (mat.metal>.6f && mat.rough<.34f) return 6;
    return 1;
}

constexpr int nextCorner(int i) { return i%3 == 2 ? i-2 : i+1; }
constexpr int prevCorner(int i) { return i%3 == 0 ? i+2 : i-1; }

} // namespace

Mesh raceMesh(const Mesh& mesh, float spacing) {
    if (mesh.empty() || !(spacing>0)) return mesh;

    // Position adjacency crosses UV, material and normal splits. Attribute
    // indices stay independent so a collapse never averages across a crease.
    const auto& vertices=mesh.vertices;
    const int count=int(vertices.size()), corners=int(mesh.indices.size());
    std::vector<int> point(count), head(count,-1), link(corners);
    std::vector<int> wedge(mesh.indices.begin(),mesh.indices.end());
    std::vector<RivalPlanes> planes(count);
    const auto position=[&](int i) { return vertices[i].p; };
    const auto at=[&](int i) { return point[wedge[i]]; };
    V3 low=position(0), high=low;
    {
        const unsigned mask=std::bit_ceil(2u*count)-1;
        std::vector<int> table(mask+1,-1);
        // The two sides of a procedural seam can differ by a few float ulps.
        const auto key=[](V3 p) {
            return std::array<int,3>{int(std::round(p.x*100000)),int(std::round(p.y*100000)),
                                     int(std::round(p.z*100000))};
        };
        for (int i=0;i<count;++i) {
            const V3 p=position(i);
            low={std::min(low.x,p.x),std::min(low.y,p.y),std::min(low.z,p.z)};
            high={std::max(high.x,p.x),std::max(high.y,p.y),std::max(high.z,p.z)};
            const auto cell=key(p);
            unsigned slot=mixBits(cell[0]*73856093u ^ cell[1]*19349663u ^ cell[2]*83492791u)&mask;
            while (table[slot]>=0 && key(position(table[slot]))!=cell) slot=(slot+1)&mask;
            if (table[slot]<0) table[slot]=i;
            point[i]=table[slot];
        }
    }

    int faces=0;
    for (int i=0;i<corners;i+=3) {
        const int a=at(i), b=at(i+1), c=at(i+2);
        const V3 normal=cross(position(b)-position(a),position(c)-position(a));
        const float area=len(normal);
        if (a==b || a==c || b==c || !(area>1.e-11f)) {
            wedge[i]=wedge[i+1]=wedge[i+2]=-1;
            continue;
        }
        ++faces;
        const Mat& mat=vertices[wedge[i]].mat;
        const V3 n=normal/area;
        const float scale=rivalWeight(mat)*std::sqrt(area);
        for (int j=i;j<i+3;++j) {
            const int v=at(j);
            link[j]=head[v];
            head[v]=j;
            planes[v].add(n,scale);
            // Regularize flat panels and retain sampling for smooth highlights.
            const float r=scale*.0008f;
            planes[v].diagonal+=V3{r,r,r};
        }
    }

    // Open edges and changes of finish need an extra plane perpendicular
    // to the surface. Without it, flat glass can shrink into the bodywork.
    for (int a=0;a<count;++a) {
        for (int i=head[a];i>=0;i=link[i]) {
            const int b=at(nextCorner(i));
            int j=head[b];
            while (j>=0 && at(nextCorner(j))!=a) j=link[j];
            const Mat& mat=vertices[wedge[i]].mat;
            if (j>=0) {
                const Mat& other=vertices[wedge[j]].mat;
                if (mat.surface==other.surface && (mat.surface==Surface::Rubber ||
                    (mat.color==other.color && mat.glow==other.glow))) continue;
            }
            const V3 edge=position(b)-position(a);
            const V3 face=cross(edge,position(at(prevCorner(i)))-position(a));
            const V3 across=cross(edge,face);
            const float length=len(across);
            if (!(length>0)) continue;
            const V3 n=across/length;
            const float weight=std::sqrt(len(face))*rivalWeight(mat);
            planes[a].add(n,weight);
            planes[b].add(n,weight);
        }
    }

    const V3 size=high-low;
    const float span=std::max({size.x,size.y,size.z});
    // At 40 mm reserve about 10k triangles for the shell, 1.5k per
    // wheel and the balance for moving hardware. Scale all parts together
    // at 18 mm for High. Small meshes keep proportionally more detail.
    const float budget=std::min({10300.f, .2f*faces+300.f,
                                .128f*faces+std::max(0.f,span-1.f)*2800.f});
    const int target=int(std::min(float(faces),std::max(budget,13.f*std::sqrt(float(faces)))*(.04f/spacing)));

    // A logarithmic queue avoids sorting all edges after each change. Recheck
    // a candidate when popped because either endpoint may have gained faces.
    constexpr int buckets=256;
    std::array<int,buckets> first{};
    first.fill(-1);
    std::vector<int> pending(count,-1);
    const auto enqueue=[&](int a,int bin) {
        pending[a]=first[bin];
        first[bin]=a;
    };
    for (int a=0;a<count;++a)
        if (head[a]>=0) {
            const auto surface=vertices[wedge[head[a]]].mat.surface;
            if (surface!=Surface::Letters && surface!=Surface::Display) enqueue(a,0);
        }

    std::vector<int> chart(count);
    const auto valid=[&](int a,int b) {
        const V3 p=position(a), q=position(b);
        for (int i=head[a];i>=0;i=link[i]) chart[wedge[i]]=wedge[i];
        for (int i=head[a];i>=0;i=link[i]) {
            int j=nextCorner(i);
            if (at(j)!=b) j=prevCorner(i);
            if (at(j)!=b) continue;
            const int from=wedge[i], to=wedge[j];
            if (chart[from]!=from && chart[from]!=to) return false;
            chart[from]=to;
        }
        for (int i=head[a];i>=0;i=link[i]) {
            const int j=nextCorner(i), k=prevCorner(i);
            const int x=at(j), y=at(k);
            if (x==b || y==b) continue;
            const V3 u=position(x), v=position(y);
            const V3 before=cross(u-p,v-p), after=cross(u-q,v-q);
            const float d=dot(before,after);
            if (d<=0 || d*d<.04f*len2(before)*len2(after)) return false;
            const Vertex& src=vertices[wedge[i]];
            const Vertex& dst=vertices[chart[wedge[i]]];
            const Vertex& t=vertices[wedge[j]];
            const Vertex& r=vertices[wedge[k]];
            if (dot(after,dst.n+t.n+r.n)<.02f*len(after)) return false;
            const V2 edge=r.uv-t.uv;
            const float old=cross(src.uv-t.uv,edge), moved=cross(dst.uv-t.uv,edge);
            if (old!=0 && old*moved<=0) return false;
        }
        return true;
    };
    std::vector<std::pair<float,int>> candidates;
    for (int bin=0;bin<buckets && faces>target;++bin) {
        while (first[bin]>=0 && faces>target) {
            const int a=first[bin];
            first[bin]=pending[a];
            // Remove dead triangles from the incident list on demand.
            int* cursor=&head[a];
            while (*cursor>=0) {
                const int i=*cursor;
                if (wedge[i]<0) *cursor=link[i];
                else cursor=&link[i];
            }
            candidates.clear();
            for (int i=head[a];i>=0;i=link[i]) {
                for (int v : {at(nextCorner(i)),at(prevCorner(i))}) {
                    const V3 d=position(v)-position(a);
                    const auto& q=planes[a];
                    candidates.emplace_back(dot(d,q.product(d)+q.linear*2),v);
                }
            }

            int b=-1;
            while (!candidates.empty()) {
                auto best=std::min_element(candidates.begin(),candidates.end());
                // Four bins per power of two using the exponent and top two mantissa bits.
                const unsigned bits=std::bit_cast<unsigned>(std::max(best->first,1.e-14f));
                const int rank=std::clamp(int(bits>>21)-320,0,buckets-1);
                if (rank>bin) {
                    enqueue(a,rank);
                    break;
                }
                if (valid(a,best->second)) {
                    b=best->second;
                    break;
                }
                const int rejected=best->second;
                std::erase_if(candidates,[&](const auto& edge){ return edge.second==rejected; });
            }
            if (b<0) continue;

            // Use the matching endpoint on each chart. Where a chart ends
            // at the crease, preserve that corner's own normal and UV.
            for (int i=head[a];i>=0;) {
                const int next=link[i];
                if (at(nextCorner(i))==b || at(prevCorner(i))==b) {
                    wedge[i]=wedge[nextCorner(i)]=wedge[prevCorner(i)]=-1;
                    --faces;
                } else {
                    wedge[i]=chart[wedge[i]];
                    point[wedge[i]]=b;
                    link[i]=head[b];
                    head[b]=i;
                }
                i=next;
            }
            planes[b].absorb(planes[a],position(b)-position(a));
        }
    }

    Mesh result;
    result.vertices.reserve(std::min(count,faces));
    result.indices.reserve(3*faces);
    std::fill(head.begin(),head.end(),-1);
    const auto emit=[&](int index) {
        if (head[index]<0) {
            head[index]=int(result.vertices.size());
            Vertex v=vertices[index];
            v.p=position(point[index]);
            result.vertices.push_back(v);
        }
        result.indices.push_back(head[index]);
    };
    for (int i=0;i<corners;i+=3) {
        if (wedge[i]<0) continue;
        const int a=wedge[i], b=wedge[i+1], c=wedge[i+2];
        const V3 p=position(point[a]);
        const V3 n=cross(position(point[b])-p,position(point[c])-p);
        if (!(len2(n)>1.e-22f)) continue;
        // Some source triangles already wind against their shading normals.
        const bool flip=dot(n,vertices[a].n+vertices[b].n+vertices[c].n)<0;
        emit(a);
        emit(flip ? c : b);
        emit(flip ? b : c);
    }
    return result;
}
} // namespace night

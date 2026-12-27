#pragma once
#include "NSAirwork.h"
#include <map>
#include <tuple>
#include <type_traits>

// Shears for finished aircraft skins: paint schemes with sharp edges, openings, bays and the doors that close them.
namespace night::airwork {

inline Vertex between(const Vertex& a,const Vertex& b,float t) {
    Vertex v=a;
    v.p=lerp(a.p,b.p,t);
    v.n=unit(lerp(a.n,b.n,t),a.n);
    v.uv=lerp(a.uv,b.uv,t);
    return v;
}
inline void facet(Mesh& to,const Vertex& a,const Vertex& b,const Vertex& c) {
    if (len2(cross(b.p-a.p,c.p-a.p))<1e-11f) return;
    for (const Vertex* v : {&a,&b,&c}) {
        to.indices.push_back(std::uint32_t(to.vertices.size()));
        to.vertices.push_back(*v);
    }
}
constexpr bool painted(const Mat& m) {return m.surface==Surface::Paint;}

// A stripe: where both of its distances are positive. Its two edges are cut one after the other, so it stays whole
// however thin it is.
using Both=std::array<float,2>;
constexpr Both span(float x,float a,float b) {return {x-a,b-x};}
constexpr Both Nowhere{-1,-1};

// Repaints the enamel where field(p,n), the metres inside a pattern, is positive. Triangles are cut along its edge, those
// longer than grain first halved wherever the edge bends inside them. `at` is where the mesh sits in the airframe. With a
// base, the lighter and darker panels of a model that was painted in it stay lighter and darker.
template<class F>
void dye(Mesh& mesh,Mat to,const F& field,float grain=.45f,V3 at={},RGB base=0) {
    Mesh out;
    const auto light=[](RGB c){return .21f*float(c>>16)+.72f*float(c>>8&255)+.07f*float(c&255);};
    const auto over=[&](const Mat& old) {
        Mat m=to;
        if (base) {
            m.color=tint(to.color,clamp(light(old.color)/std::max(1.f,light(base)),.45f,1.35f));
            m.rough=clamp(to.rough+old.rough-.27f,.15f,.9f);
        }
        return m;
    };
    constexpr bool two=std::is_same_v<decltype(field(V3{},V3{})),Both>;
    constexpr int edges=two ? 2 : 1;
    const auto value=[&](const Vertex& v,int k) {
        if constexpr (two) return field(v.p+at,v.n)[std::size_t(k)];
        else return field(v.p+at,v.n)+0*k;
    };
    std::vector<int> moved(mesh.vertices.size(),-1);
    const auto crossing=[&](const Vertex* a,const Vertex* b,int k) {
        if (std::tie(b->p.x,b->p.y,b->p.z)<std::tie(a->p.x,a->p.y,a->p.z)) std::swap(a,b);
        float lo=0,hi=1,sa=value(*a,k),sb=value(*b,k);
        const bool rising=sb>0;
        for (int i=0;i<3;++i) {
            const float t=lerp(lo,hi,clamp(sa/(sa-sb),.02f,.98f)),s=value(between(*a,*b,t),k);
            if ((s>0)==rising) {hi=t; sb=s;} else {lo=t; sa=s;}
        }
        return between(*a,*b,lerp(lo,hi,sat(sa/(sa-sb))));
    };
    const auto put=[&](Vertex a,Vertex b,Vertex c,bool in) {
        if (in) a.mat=b.mat=c.mat=over(a.mat);
        facet(out,a,b,c);
    };
    const auto cut=[&](const auto& self,Vertex a,Vertex b,Vertex c,int k,int depth)->void {
        if (k==edges) return put(a,b,c,true);
        float sa=value(a,k),sb=value(b,k),sc=value(c,k);
        const float ab=len(a.p-b.p),bc=len(b.p-c.p),ca=len(c.p-a.p),longest=std::max({ab,bc,ca});
        const auto bent=[&] {
            const float p=value(between(a,b,.5f),k),q=value(between(b,c,.5f),k),r=value(between(c,a,.5f),k);
            const float low=std::min({sa,sb,sc,p,q,r}),high=std::max({sa,sb,sc,p,q,r});
            if (low>.3f*longest || high<-.3f*longest) return false; // No point of it is far enough from these six.
            return longest>3*grain || std::max({std::abs(p-.5f*(sa+sb)),std::abs(q-.5f*(sb+sc)),std::abs(r-.5f*(sc+sa))})>.05f*grain;
        };
        if (longest<.12f*grain) return sa+sb+sc>0 ? self(self,a,b,c,k+1,depth) : put(a,b,c,false); // Rivets take one color.
        if (depth<9 && longest>grain && std::min({std::abs(sa),std::abs(sb),std::abs(sc)})<longest && bent()) {
            if (bc==longest) {std::swap(a,b); std::swap(b,c);}
            else if (ca==longest) {std::swap(a,c); std::swap(b,c);}
            const Vertex m=between(a,b,.5f);
            self(self,a,m,c,k,depth+1);
            self(self,m,b,c,k,depth+1);
            return;
        }
        const auto next=[&](const Vertex& p,const Vertex& q,const Vertex& r,bool in) {
            if (in) self(self,p,q,r,k+1,depth);
            else put(p,q,r,false);
        };
        const int in=(sa>0)+(sb>0)+(sc>0);
        if (in==0 || in==3) return next(a,b,c,in==3);
        const bool lone=in==1;
        while ((sa>0)!=lone) {
            std::swap(a,b); std::swap(b,c);
            std::swap(sa,sb); std::swap(sb,sc);
        }
        const Vertex p=crossing(&a,&b,k),q=crossing(&a,&c,k);
        next(a,p,q,lone);
        next(p,b,c,!lone);
        next(p,c,q,!lone);
    };
    std::vector<std::uint32_t> kept;
    kept.reserve(mesh.indices.size());
    const std::size_t count=mesh.vertices.size();
    for (std::size_t i=0;i<mesh.indices.size();i+=3) {
        const std::array<std::uint32_t,3> corner{mesh.indices[i],mesh.indices[i+1],mesh.indices[i+2]};
        const Vertex a=mesh.vertices[corner[0]],b=mesh.vertices[corner[1]],c=mesh.vertices[corner[2]];
        bool in=painted(a.mat),plain=true;
        const float longest=std::max({len(a.p-b.p),len(b.p-c.p),len(c.p-a.p)});
        for (int k=0;in && k<edges;++k) { // Wholly outside one edge, or wholly inside all of them?
            const float sa=value(a,k),sb=value(b,k),sc=value(c,k);
            const bool sure=longest<=grain || std::min({std::abs(sa),std::abs(sb),std::abs(sc)})>=longest;
            if (sure && sa<=0 && sb<=0 && sc<=0) {in=false; plain=true;}
            else if (!sure || sa<=0 || sb<=0 || sc<=0) plain=false;
        }
        if (!plain) cut(cut,a,b,c,0,0);
        else for (auto v : corner) {
            if (in) {
                if (moved[v]<0) {
                    moved[v]=int(mesh.vertices.size());
                    Vertex twin=mesh.vertices[v];
                    twin.mat=over(twin.mat);
                    mesh.vertices.push_back(twin);
                }
                v=std::uint32_t(moved[v]);
            }
            kept.push_back(v);
        }
    }
    // Leave out the corners that nothing uses any more.
    std::vector<int> slot(mesh.vertices.size(),-1);
    std::vector<Vertex> corners;
    corners.reserve(count);
    for (auto& v : kept) {
        if (slot[v]<0) {slot[v]=int(corners.size()); corners.push_back(mesh.vertices[v]);}
        v=std::uint32_t(slot[v]);
    }
    mesh.vertices=std::move(corners);
    mesh.indices=std::move(kept);
    mesh.append(out);
}
template<class F>
void dye(Aircraft& plane,Mat to,const F& field,float grain=.45f,RGB base=0) {
    dye(plane.body,to,field,grain,{},base);
    for (auto& part : plane.parts) {
        Frame shut=pose(part.pivot,0); // Gear doors are drawn open, but belong to the pattern where they close.
        turnBody(shut,part.axis*part.travel.gear);
        dye(part.mesh,to,[&](V3 p,V3 n){return field(shut.point(p),shut.vector(n));},grain,{},base);
    }
}

// ---- Openings. A convex hole is what lies behind all of its sides.
struct Side {
    V3 n;
    float d;
    float operator()(V3 p) const {return dot(n,p)-d;}
};
// A convex outline pushed through the airframe along X (its points are y,z), Y (x,z) or Z (x,y).
inline std::vector<Side> prism(int along,std::initializer_list<V2> outline) {
    const std::vector<V2> p(outline);
    float area=0;
    for (std::size_t i=0;i<p.size();++i) area+=cross(p[i],p[(i+1)%p.size()]);
    std::vector<Side> out;
    for (std::size_t i=0;i<p.size();++i) {
        const V2 a=p[i],b=p[(i+1)%p.size()],n=unit(right(b-a))*(area>0 ? 1.f : -1.f);
        out.push_back({along==0 ? V3{0,n.x,n.y} : along==1 ? V3{n.x,0,n.y} : V3{n.x,n.y,0},dot(n,a)});
    }
    return out;
}
// Cuts a piece out of a mesh and returns it. facing picks the skins it goes through, by their normals.
inline Mesh carve(Mesh& mesh,std::span<const Side> hole,V3 facing={},bool (*take)(const Mat&)=nullptr) {
    Mesh piece,rest;
    std::vector<std::uint32_t> kept;
    kept.reserve(mesh.indices.size());
    for (std::size_t i=0;i<mesh.indices.size();i+=3) {
        std::vector<Vertex> poly{mesh.vertices[mesh.indices[i]],mesh.vertices[mesh.indices[i+1]],mesh.vertices[mesh.indices[i+2]]};
        const V3 n=cross(poly[1].p-poly[0].p,poly[2].p-poly[0].p);
        bool clear_=(take && !take(poly[0].mat)) || (len2(facing)>0 && dot(n,facing)<=0);
        for (const Side& s : hole) clear_=clear_ || (s(poly[0].p)<=1e-5f && s(poly[1].p)<=1e-5f && s(poly[2].p)<=1e-5f);
        if (clear_) {
            kept.insert(kept.end(),{mesh.indices[i],mesh.indices[i+1],mesh.indices[i+2]});
            continue;
        }
        const auto fan=[](Mesh& to,const std::vector<Vertex>& p) {
            for (std::size_t j=2;j<p.size();++j) facet(to,p[0],p[j-1],p[j]);
        };
        for (const Side& s : hole) {
            std::vector<Vertex> in,out;
            for (std::size_t j=0;j<poly.size();++j) {
                const Vertex &a=poly[j],&b=poly[(j+1)%poly.size()];
                const float sa=s(a.p),sb=s(b.p);
                (sa>0 ? in : out).push_back(a);
                if ((sa>0)==(sb>0)) continue;
                const bool swap=std::tie(b.p.x,b.p.y,b.p.z)<std::tie(a.p.x,a.p.y,a.p.z);
                const Vertex c=swap ? between(b,a,sb/(sb-sa)) : between(a,b,sa/(sa-sb));
                in.push_back(c);
                out.push_back(c);
            }
            fan(rest,out);
            poly=std::move(in);
            if (poly.size()<3) break;
        }
        fan(piece,poly);
    }
    mesh.indices=std::move(kept);
    mesh.append(rest);
    return piece;
}
inline Mesh carve(Mesh& mesh,const std::vector<Side>& hole,V3 facing={},bool (*take)(const Mat&)=nullptr) {
    return carve(mesh,std::span<const Side>(hole),facing,take);
}
inline void finish(Mesh& mesh,Mat m) {for (auto& v : mesh.vertices) v.mat=m;}
// Swaps one finish of an airframe for another, found by its color.
inline void refinish(Aircraft& plane,RGB from,Mat to) {
    const auto swap=[&](Mesh& mesh){for (auto& v : mesh.vertices) if (v.mat.color==from) v.mat=to;};
    swap(plane.body);
    for (auto& part : plane.parts) swap(part.mesh);
}

// The outline of a piece, edge by edge in the order of its winding. The mirror line of a half only counts when asked for.
template<class F>
void eachRim(const Mesh& piece,const F& edge,bool middle=false) {
    using Key=std::array<int,3>;
    const auto key=[](V3 p){return Key{int(std::lround(p.x*2000)),int(std::lround(p.y*2000)),int(std::lround(p.z*2000))};};
    std::map<std::pair<Key,Key>,std::pair<const Vertex*,const Vertex*>> open;
    for (std::size_t i=0;i<piece.indices.size();i+=3) for (int j=0;j<3;++j) {
        const Vertex &a=piece.vertices[piece.indices[i+std::size_t(j)]],&b=piece.vertices[piece.indices[i+std::size_t((j+1)%3)]];
        const Key p=key(a.p),q=key(b.p);
        if (p==q) continue;
        if (const auto twin=open.find({q,p}); twin!=open.end()) open.erase(twin);
        else open[{p,q}]={&a,&b};
    }
    for (const auto& [k,e] : open) if (middle || std::abs(e.first->p.y)>1e-3f || std::abs(e.second->p.y)>1e-3f) edge(*e.first,*e.second);
}
// Whether an edge was made by the cut. Seams that cross a piece have edges of their own, which need no walls.
inline auto along(std::span<const Side> hole) {
    return [hole](V3 a,V3 b) {
        return std::any_of(hole.begin(),hole.end(),[&](const Side& s){return std::abs(s(a))<1.5e-3f && std::abs(s(b))<1.5e-3f;});
    };
}
// The room behind an opening: walls that follow its outline and a roof with its shape. keep(a,b) leaves out walls.
template<class K>
void bay(Geo g,const Mesh& piece,V3 depth,Mat wall,Mat roof,const K& keep) {
    eachRim(piece,[&](const Vertex& a,const Vertex& b) {
        if (keep(a.p,b.p)) g.quad(a.p,b.p,b.p+depth,a.p+depth,wall);
    });
    Mesh top=piece;
    finish(top,roof);
    for (auto& v : top.vertices) v.p+=depth;
    g.mesh.append(top,g.frame);
}
inline void bay(Geo g,const Mesh& piece,V3 depth,Mat wall,Mat roof) {bay(g,piece,depth,wall,roof,[](V3,V3){return true;});}
// The inside of a shell that shows through glass.
inline void lining(Geo g,const Mesh& shell,float thick,Mat m) {
    Mesh back=shell;
    finish(back,m);
    for (auto& v : back.vertices) {v.p-=v.n*thick; v.n=-v.n;}
    for (std::size_t i=0;i<back.indices.size();i+=3) std::swap(back.indices[i+1],back.indices[i+2]);
    g.mesh.append(back,g.frame);
}
// Lines everything opaque between two corners, so that the frames around a glass canopy have an inside.
inline void lined(Mesh& mesh,V3 low,V3 high,float thick,Mat m) {
    Mesh shell;
    for (std::size_t i=0;i<mesh.indices.size();i+=3) {
        const Vertex &a=mesh.vertices[mesh.indices[i]],&b=mesh.vertices[mesh.indices[i+1]],&c=mesh.vertices[mesh.indices[i+2]];
        const V3 p=(a.p+b.p+c.p)/3;
        if (a.mat.surface!=Surface::Pane && p.x>low.x && p.y>low.y && p.z>low.z && p.x<high.x && p.y<high.y && p.z<high.z) facet(shell,a,b,c);
    }
    lining({mesh},shell,thick,m);
}
// A sheet with a back and edges, made from a piece of skin. In the frame of a bayDoor() it closes the hole it came from.
inline void leaf(Geo g,const Mesh& piece,float thick,Mat inner) {
    g.mesh.append(piece,g.frame);
    lining(g,piece,thick,inner);
    eachRim(piece,[&](const Vertex& a,const Vertex& b){g.quad(b.p,a.p,a.p-a.n*thick,b.p-b.n*thick,inner);},true);
}
// Saws a control surface out of a finished half and hangs it on the hinge from a to b. The hole takes both of its skins,
// walls close the two cuts, and a round nose of these radii fills the gap while it turns.
inline Geo sawn(Aircraft& plane,Mesh& half,const std::vector<Side>& hole,V3 a,V3 b,V2 radii,Travel travel,Mat inner) {
    V3 axis=unit(b-a);
    const V3 n=unit(cross(axis,V3{-1,0,0}));
    if (std::abs(axis.z)>std::abs(axis.y) ? axis.z>0 : axis.y<0) axis=-axis;
    const Mesh piece=carve(half,hole);
    Geo g=movingPart(plane,(a+b)*.5f,axis,travel),fixed{half};
    g.mesh.append(piece,g.frame);
    const auto flat=[&](V3 p){return p-n*dot(p-a,n);};
    const auto cut=along(hole);
    eachRim(piece,[&](const Vertex& p,const Vertex& q) {
        if (!cut(p.p,q.p)) return;
        g.quad(q.p,p.p,flat(p.p),flat(q.p),inner);
        fixed.quad(p.p,q.p,flat(q.p),flat(p.p),inner);
    });
    const V3 in=(b-a)*.004f;
    g.cone(a+in,b-in,radii.x,radii.y,inner,10,false);
    return g;
}
// Hangs a finished starboard mesh, such as a tailplane that turns as a whole, and its twin.
inline void swing(Aircraft& plane,const Mesh& mesh,V3 pivot,V3 axis,Travel travel) {
    const Geo g=movingPart(plane,pivot,axis,travel);
    g.mesh.append(mesh,g.frame);
    mirrorPart(plane);
}
// Opens a wheel bay between two corners of the plan in the belly of a finished half, under a height, and closes it with
// the piece it took out. The door hangs from the outer edge, or from the inner one.
inline void wheelBay(Aircraft& plane,Mesh& half,V2 low,V2 high,float under,float depth,Mat inside,bool outer=true,float open=1.5f) {
    auto hole=prism(2,{low,{high.x,low.y},high,{low.x,high.y}});
    hole.push_back({-Up,-under});
    const Mesh lid=carve(half,hole,-Up);
    if (lid.indices.empty()) return;
    carve(half,hole); // Whatever else ran through the room.
    bay({half},lid,Up*depth,inside,inside,along(hole));
    const float y=outer ? high.y : low.y;
    float z=0,count=0;
    for (const auto& v : lid.vertices) if (std::abs(v.p.y-y)<.01f) {z+=v.p.z; ++count;}
    leaf(bayDoor(plane,{.5f*(low.x+high.x),y,count>0 ? z/count : lid.vertices[0].p.z},{outer ? 1.f : -1.f,0,0},open),lid,.022f,inside);
    mirrorPart(plane);
}
// Frames, pipes and wires on the roof and the walls of a wheel bay between two corners.
inline void plumbing(Geo g,V3 low,V3 high) {
    constexpr Mat frame{0x8d9794,.55f,.2f};
    const float in=.012f;
    const int ribs=std::max(3,int((high.x-low.x)/.32f));
    for (int i=0;i<ribs;++i) {
        const float x=lerp(low.x,high.x,(i+.5f)/ribs);
        g.box({x,.5f*(low.y+high.y),high.z-.02f},{.035f,high.y-low.y-2*in,.04f},frame);
        g.box({x,high.y-in-.012f,.5f*(low.z+high.z)},{.035f,.024f,high.z-low.z-.10f},frame);
        if (low.y>0) g.box({x,low.y+in+.012f,.5f*(low.z+high.z)},{.035f,.024f,high.z-low.z-.10f},frame);
    }
    const Mat hoses[]={steel(0xb98a4a,.3f),Mat{0x20262b,.7f},Mat{0xb8502a,.6f}};
    for (int i=0;i<3;++i) {
        const float z=lerp(high.z,low.z,.22f+.11f*i),r=i==1 ? .016f : .010f;
        g.tube({low.x+in,high.y-.05f,z},{high.x-in,high.y-.05f,z},r,hoses[i],7,false);
    }
    g.box({lerp(low.x,high.x,.82f),high.y-.075f,lerp(low.z,high.z,.42f)},{.20f,.09f,.16f},Dark);
    g.box({lerp(low.x,high.x,.70f),high.y-.065f,lerp(low.z,high.z,.40f)},{.12f,.07f,.10f},Alloy);
}
// What stands around the pilot of a jet of our own time, in the frame of the eye: three screens under the hood, a sight,
// consoles as far out as half, two sticks and the handles that throw the seat out.
inline void flightDeck(Geo g,RGB glow,float half) {
    constexpr Mat panel{0x1b2026,.6f,.2f},key{0x59636a,.6f,.1f};
    const auto screen=[&](float y,float z,float w,float h,Mat m) {
        g.quad({.392f,y-.5f*w-.008f,z-.5f*h-.008f},{.392f,y-.5f*w-.008f,z+.5f*h+.008f},{.392f,y+.5f*w+.008f,z+.5f*h+.008f},{.392f,y+.5f*w+.008f,z-.5f*h-.008f},Alloy);
        g.quad({.388f,y-.5f*w,z-.5f*h},{.388f,y-.5f*w,z+.5f*h},{.388f,y+.5f*w,z+.5f*h},{.388f,y+.5f*w,z-.5f*h},m);
    };
    screen(0,-.345f,.16f,.17f,lit(mixColor(glow,0x0c1822,.70f),.9f));
    for (float s : {-1.f,1.f}) screen(s*.185f,-.40f,.15f,.13f,lit(mixColor(glow,0x0c1822,.78f),.8f));
    for (int i=0;i<5;++i) for (float s : {-1.f,1.f}) {
        g.quad({.386f,s*.185f-.05f+.025f*i-.006f,-.445f},{.386f,s*.185f-.05f+.025f*i-.006f,-.435f+.012f*float((i*7+3)%5)},{.386f,s*.185f-.05f+.025f*i+.006f,-.435f+.012f*float((i*7+3)%5)},{.386f,s*.185f-.05f+.025f*i+.006f,-.445f},lit(glow,1.3f));
        g.quad({.386f,-.055f+.022f*i,-.345f+.03f*(s+.2f)},{.386f,-.055f+.022f*i,-.339f+.03f*(s+.2f)},{.386f,-.040f+.022f*i,-.339f+.03f*(s+.2f)},{.386f,-.040f+.022f*i,-.345f+.03f*(s+.2f)},lit(glow,1.3f));
    }
    // The sight: a slanted pane in a thin frame on top of the hood.
    const V3 a{.50f,-.075f,-.205f},b{.50f,.075f,-.205f},rise{-.055f,0,.135f};
    g.quad(a,a+rise,b+rise,b,glass(0x35564a,.35f));
    g.quad(b+V3{.004f,0,0},b+rise+V3{.004f,0,0},a+rise+V3{.004f,0,0},a+V3{.004f,0,0},glass(0x35564a,.35f));
    for (V3 p : {a,b}) g.beam(p,p+rise,.008f,.010f,Dark);
    g.box({.50f,0,-.225f},{.13f,.17f,.05f},Dark);
    for (float s : {-1.f,1.f}) {
        const float y=s*half;
        g.box({.05f,y,-.505f},{.62f,.13f,.10f},panel);
        for (int i=0;i<8;++i) for (int j=0;j<2;++j) {
            const V3 p{-.20f+.066f*i,y+(j-.5f)*.055f,-.452f};
            if ((i+2*j)%4==1) g.cone(p,p+Up*.018f,.011f,.008f,key,8);
            else g.box(p,{.024f,.020f,.010f},(i*3+j)%7==2 ? lit(glow,1.2f) : key);
        }
        g.tube({.30f,s*.136f,-.45f},{.31f,s*.136f,-.36f},.021f,Dark,10);
        // Striped handles beside the cushion.
        g.tube({-.02f,s*.115f,-.575f},{.10f,s*.115f,-.565f},.012f,Mat{0xe2b92c,.5f},8);
        g.tube({-.33f,s*.11f,.085f},{-.27f,s*.06f,.115f},.011f,Mat{0xe2b92c,.5f},8);
        // Mirrors on the bow.
        g.box({.56f,s*(half-.06f),.02f},{.018f,.085f,.045f},Dark);
    }
}
// The five houses fly the older jets in their own colors. `base` is the paint a mesh was drawn in.
struct Coat {
    float nose,tail,span; // Ends of the airframe and the half span.
    V2 fin; // Heights where the fins start and end.
    float lean; // Metres that a dart runs aft per metre of span.
};
inline void houses(Mesh& mesh,int livery,int detail,RGB base,const Coat& c) {
    if (livery<=0) return;
    const float grain=detail==0 ? .5f : detail==1 ? 1.6f : 9.f;
    const bool near=detail<2; // Thin stripes would only fray on the few large triangles of the farthest detail.
    const auto lay=[&](RGB color,const auto& field,float rough=.32f){dye(mesh,Mat{color,rough,.16f,0,Surface::Paint},field,grain,{},base);};
    const auto isFin=[=](V3 p){return p.z>c.fin.x && p.x<.1f*c.nose;};
    const auto below=[=](V3 p,V3 n){return n.z<-.35f && !(p.z>c.fin.x-.8f && p.x<.1f*c.nose);}; // The outer faces of leaning fins look down as well.
    const auto under=[=](V3 p,V3 n){return below(p,n) ? 1.f : -1.f;};
    const auto fins=[=](float a,float b){return [=](V3 p,V3){return isFin(p) ? span(p.z,lerp(c.fin.x,c.fin.y,a),lerp(c.fin.x,c.fin.y,b)) : Nowhere;};};
    // Darts across both wings, measured from the nose along their sweep.
    const auto dart=[=](float a,float b,bool belly=false) {
        return [=](V3 p,V3 n) {
            if (isFin(p) || (n.z<0)!=belly) return Nowhere;
            const float t=p.x+std::abs(p.y)*c.lean;
            return span(t,lerp(c.nose,c.tail,b),lerp(c.nose,c.tail,a));
        };
    };
    const auto tips=[=](float a,float b){return [=](V3 p,V3){return isFin(p) ? Nowhere : span(std::abs(p.y),a*c.span,b*c.span);};};
    if (livery==1) { // Vesper: midnight, nearly black below, with rose darts.
        lay(0x14151d,under,.5f);
        lay(0xc2405c,dart(.44f,.52f));
        if (near) lay(0xe9c6cf,dart(.535f,.548f));
        lay(0xc2405c,fins(.60f,near ? .80f : 2.f));
        if (near) lay(0xe9c6cf,fins(.83f,.865f));
        lay(0xc2405c,tips(.93f,2.f));
    } else if (livery==2) { // Saltglass: ivory over sea green.
        lay(0x1d5a58,under);
        lay(0x1d5a58,fins(.52f,2.f));
        if (near) lay(0x7fc4b8,fins(.42f,.485f));
        lay(0x1d5a58,tips(.80f,2.f));
        if (near) lay(0x7fc4b8,tips(.745f,.775f));
        lay(0x1d5a58,[=](V3 p,V3){return p.x>0 ? span(p.x,lerp(c.nose,c.tail,.075f),99) : Nowhere;});
    } else if (livery==3) { // Kiln Freight's display team: red, ivory rays and an amber edge.
        const RGB ivory=0xf0ece0,amber=0xe0932a;
        for (float at : {.38f,.52f,.66f}) lay(ivory,dart(at,at+.05f));
        lay(ivory,dart(.40f,.66f,true));
        if (near) lay(amber,dart(.66f,.69f,true));
        lay(ivory,fins(.38f,near ? .72f : 2.f));
        if (near) lay(amber,fins(.72f,.80f));
        lay(amber,tips(.95f,2.f));
    } else { // Rimehook: shards of ice on blue, signal orange at the ends.
        const auto shard=[=](float size,float skew,float shift){return [=](V3 p,V3 n) {
            const auto wave=[&](float t){t/=size; return (.25f-std::abs(t-std::floor(t)-.5f))*size;};
            return below(p,n) ? Nowhere : Both{wave(p.x*.8f+std::abs(p.y)*skew+.6f*p.z+shift),wave(p.x*.3f-std::abs(p.y)*1.1f+.5f*p.z+1.6f*shift)+.14f*size};
        };};
        lay(0xb9c9d2,shard(4.4f,1.f,.7f));
        if (near) lay(0x123a52,shard(5.6f,-.8f,2.6f));
        lay(0x9fb2bd,under);
        lay(0xd8662a,fins(.80f,2.f));
        lay(0xd8662a,tips(.90f,2.f));
    }
}
// The number on the outer faces of both fins. `at` is its middle on the starboard one, `up` runs along the fin.
inline void tailCode(Geo g,V3 at,V3 up,int livery,int row,float size) {
    constexpr std::array<std::string_view,LiveryCount> house{"PS","VS","SG","KF","RH"};
    const Mat ink=livery==0 ? Mat{0x3b444c,.6f} : livery==2 ? Mat{0x1d5a58,.5f} : livery==1 ? Mat{0xe9c6cf,.5f} : Mat{0xf0ece0,.5f};
    const std::string name=std::string(house[std::size_t(livery)])+" "+std::to_string(100*(row+1)+17*livery+7*row+4);
    for (float side : {-1.f,1.f}) {
        const V3 rise=unit(V3{up.x,side*up.y,up.z}),along=unit(V3{side,0,0}-rise*(side*rise.x)),out=cross(rise,along);
        g.text(V3{at.x,side*at.y,at.z}+out*.012f,along,rise,name,size,ink,.62f);
    }
}
// ---- Hinged surfaces in several finishes. at(s,c,side) is any wing surface, s its station to starboard or upward and c
// the share of the chord behind its leading edge.
struct Band {float to; Mat top,under; int steps=1;};
// The closed notch that a hinged surface leaves in the wing.
template<class P,class H>
void notch(Geo g,const P& at,float from,float to,const H& hinge,int along,Mat cove) {
    skin(g,cove,along,1,[&](float u,float v){const float s=lerp(from,to,u),c=hingeShare(hinge,s); return lerp(at(s,c,1.f),at(s,c,-1.f),v);});
    for (int end=0;end<2;++end) skin(g,cove,3,1,[&](float u,float v) {
        const float s=end ? to : from,c=lerp(hingeShare(hinge,s),1.f,u);
        return lerp(at(s,c,1.f),at(s,c,-1.f),v);
    },end==0);
}
// What fills it: bands of paint behind a round nose, which turns clear of the wing. Its hinge runs through that nose.
template<class P,class H>
Geo hinged(Aircraft& plane,const P& at,float from,float to,const H& hinge,Travel travel,int along,std::initializer_list<Band> bands,Mat inner,int round=6,float play=.012f) {
    const auto middle=[&](float s,float c){return (at(s,c,1.f)+at(s,c,-1.f))*.5f;};
    const auto nose=[&](float s) {
        const float c=hingeShare(hinge,s),chord=len(middle(s,0)-middle(s,1)),thick=len(at(s,c,1.f)-at(s,c,-1.f));
        return std::min(.97f,c+(.5f*thick+play)/chord);
    };
    const float slack=play*(to-from)/len(middle(to,nose(to))-middle(from,nose(from))),a=from+slack,b=to-slack;
    const V3 p=middle(a,nose(a)),q=middle(b,nose(b));
    V3 axis=unit(q-p);
    if (std::abs(axis.z)>std::abs(axis.y) ? axis.z>0 : axis.y<0) axis=-axis;
    Geo g=movingPart(plane,(p+q)*.5f,axis,travel);
    float from_=0;
    for (const Band& band : bands) {
        const auto chord=[&](float s,float v){return lerp(std::max(from_,nose(s)),band.to,v);};
        for (float side : {1.f,-1.f}) skin(g,side>0 ? band.top : band.under,along,band.steps,[&](float u,float v) {
            const float s=lerp(a,b,u);
            return at(s,chord(s,v),side);
        },side<0);
        for (int end=0;end<2;++end) skin(g,inner,band.steps,1,[&](float u,float v) {
            const float s=end ? b : a,c=chord(s,u);
            return lerp(at(s,c,1.f),at(s,c,-1.f),v);
        },end==1);
        from_=band.to;
    }
    skin(g,inner,along,round,[&](float u,float v) {
        const float s=lerp(a,b,u);
        const V3 hi=at(s,nose(s),1.f),lo=at(s,nose(s),-1.f),half=(hi-lo)*.5f;
        return (hi+lo)*.5f+half*std::cos(Pi*v)+V3{len(half)*std::sin(Pi*v),0,0};
    },true);
    skin(g,inner,along,1,[&](float u,float v){const float s=lerp(a,b,u); return lerp(at(s,from_,1.f),at(s,from_,-1.f),v);});
    return g;
}
inline Mesh mirrored(Mesh m) {
    for (auto& v : m.vertices) {v.p.y=-v.p.y; v.n.y=-v.n.y;}
    for (std::size_t i=0;i<m.indices.size();i+=3) std::swap(m.indices[i+1],m.indices[i+2]);
    return m;
}

} // namespace night::airwork

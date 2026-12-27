#pragma once
#include "NSAircut.h"
#include <functional>
#include <span>

// Shared by the propeller planes: paint cut into the skin itself, wings with hinged surfaces, folding legs and their bays.
namespace night::warbird {
using namespace airwork;

using Field=std::function<float(V3)>; // Positive inside.
struct Coat {
    Mat m{};
    std::vector<Field> in{};
    Field a{},b{};   // With these only where their whole parts add up to an even number: stripes and checkers.
    bool hole=false; // An opening instead of paint.
    float shade=0;   // Darkens or lightens what is there already instead.
    bool mark=false; // Figures and emblems keep every sliver.
};
using Scheme=std::vector<Coat>;
using Path=std::vector<V2>;
using Fields=std::vector<Field>;

inline Field ahead(float x) {return [=](V3 p){return p.x-x;};}
inline Field behind(float x) {return [=](V3 p){return x-p.x;};}
inline Field above(float z) {return [=](V3 p){return p.z-z;};}
inline Field below(float z) {return [=](V3 p){return z-p.z;};}
inline Field beyond(float y) {return [=](V3 p){return std::abs(p.y)-y;};}
inline Field onSide(float side) {return [=](V3 p){return side*p.y;};}
inline Field within(float y) {return [=](V3 p){return y-std::abs(p.y);};}
// Left of a line. From the side a point is {x,z}, from above {x,y}.
inline V2 aside(V3 p) {return {p.x,p.z};}
inline V2 plan(V3 p) {return {p.x,p.y};}
inline V2 spread(V3 p) {return {p.x,std::abs(p.y)};} // From above, the same on both sides.
inline V2 front(V3 p) {return {p.y,p.z};}
using View=V2(*)(V3);
inline Field leftOf(View view,V2 a,V2 b) {
    const V2 n=unit(right(b-a));
    return [=](V3 p){return dot(n,view(p)-a);};
}
inline Fields operator+(Fields a,const Fields& b) {
    a.insert(a.end(),b.begin(),b.end());
    return a;
}
// A convex outline, counterclockwise with x to the right.
inline Fields outline(View view,std::span<const V2> p) {
    Fields out;
    for (std::size_t i=0;i<p.size();++i) out.push_back(leftOf(view,p[i],p[(i+1)%p.size()]));
    return out;
}
inline Fields outline(View view,std::initializer_list<V2> p) {return outline(view,std::span<const V2>{p.begin(),p.size()});}
inline Fields disc(View view,V2 at,float r,int sides=24) {
    Fields out;
    for (int i=0;i<sides;++i) {
        const V2 n=dir(Tau*i/sides);
        out.push_back([=](V3 p){return r-dot(n,view(p)-at);});
    }
    return out;
}
// A panel line of this width where a field is zero.
inline Coat groove(Mat m,Field at,float width,Fields limits={}) {
    limits.push_back([=](V3 p){return .5f*width-at(p);});
    limits.push_back([=](V3 p){return .5f*width+at(p);});
    return {m,std::move(limits)};
}
// Lines around a rectangle or any other convex outline.
inline void frame(Scheme& s,Mat m,View view,std::initializer_list<V2> p,float width,const Fields& limits={}) {
    const auto all=outline(view,p);
    for (std::size_t i=0;i<all.size();++i) {
        Fields in=limits;
        for (std::size_t j=0;j<all.size();++j) if (j!=i) in.push_back([f=all[j],width](V3 q){return f(q)+.5f*width;});
        s.push_back(groove(m,all[i],width,std::move(in)));
    }
}

// Soot behind a pipe or a gun: narrow at its root, then wide, then gone, darker toward its middle.
inline void soot(Scheme& s,View view,V2 from,V2 to,float width,const Fields& limits,float depth=.95f,int rings=8) {
    const V2 along=to-from,across=unit(right(along));
    for (int i=0;i<rings;++i) {
        const float k=1-float(i)/rings,h=.5f*width*std::sqrt(k);
        Path p;
        for (V2 q : {V2{0,.35f},{.22f,.85f},{.45f,1.f},{.75f,.68f},{1,.06f}}) p.push_back(from+along*(q.x*k)+across*(h*q.y));
        for (V2 q : {V2{1,.06f},{.75f,.68f},{.45f,1.f},{.22f,.85f},{0,.35f}}) p.push_back(from+along*(q.x*k)-across*(h*q.y));
        float area=0;
        for (std::size_t j=0;j<p.size();++j) area+=cross(p[j],p[(j+1)%p.size()]);
        if (area<0) std::reverse(p.begin(),p.end());
        s.push_back({.in=limits+outline(view,p),.shade=depth});
    }
}

// Cuts every triangle of the base finish along the edges of the coats, so nothing lies on top of anything.
// From farther away slivers join their neighbours, and at last stripes and checkers melt into one color.
inline void dress(Geo g,const Mesh& in,const Scheme& scheme,Mat base,V3 at={},int detail=0) {
    const bool far=detail==2;
    const float sliver=detail==0 ? 0.f : far ? .29f : .15f,crumb=far ? 1.e9f : .008f; // Shares of a piece, and square metres.
    struct Corner {Vertex v; std::int64_t from;};
    struct Piece {std::vector<Corner> c; std::size_t slot; float shade=1;};
    const std::size_t n=in.vertices.size();
    std::vector<std::int64_t> known(n*(scheme.size()+2),-1); // Slot 0 keeps its own finish, 1 is the base, then the coats.
    const auto emit=[&](const std::vector<Corner>& c,std::size_t slot,float shade=1) {
        std::vector<std::uint32_t> id;
        id.reserve(c.size());
        for (const auto& q : c) {
            Mat m=slot==0 ? q.v.mat : slot==1 ? base : scheme[slot-2].m;
            if (far && slot>1 && scheme[slot-2].a) m.color=mixColor(base.color,m.color,.5f);
            if (shade!=1) m.color=tint(m.color,shade);
            std::int64_t* seen=q.from>=0 && shade==1 ? &known[slot*n+std::size_t(q.from)] : nullptr;
            if (seen && *seen>=0) {id.push_back(std::uint32_t(*seen)); continue;}
            id.push_back(g.vertex(q.v.p,q.v.n,q.v.uv,m));
            if (seen) *seen=id.back();
        }
        for (std::size_t i=2;i<id.size();++i) g.face(id[0],id[i-1],id[i]);
    };
    const auto split=[&](const std::vector<Corner>& c,const auto& field,std::vector<Corner>& inside,std::vector<Corner>& outside) {
        const auto value=[&](const Corner& q){const float d=field(q.v.p+at); return std::abs(d)<1.e-4f ? 0.f : d;};
        int in0=0,out0=0;
        std::vector<float> d(c.size());
        for (std::size_t i=0;i<c.size();++i) {d[i]=value(c[i]); in0+=d[i]>0; out0+=d[i]<0;}
        inside.clear(); outside.clear();
        if (!out0) {if (in0) inside=c; else outside=c; return;}
        if (!in0) {outside=c; return;}
        for (std::size_t i=0;i<c.size();++i) {
            const std::size_t j=(i+1)%c.size();
            if (d[i]>=0) inside.push_back(c[i]);
            if (d[i]<=0) outside.push_back(c[i]);
            if (d[i]*d[j]<0) {
                // The same order on both sides of an edge gives the same point.
                const bool swap=d[i]<0;
                const Corner& a=swap ? c[j] : c[i];
                const Corner& b=swap ? c[i] : c[j];
                const float da=swap ? d[j] : d[i],db=swap ? d[i] : d[j],t=da/(da-db);
                const Corner m{between(a.v,b.v,t),-1};
                inside.push_back(m); outside.push_back(m);
            }
        }
        if (inside.size()<3) inside.clear();
        if (outside.size()<3) outside.clear();
    };
    // Two neighbours of one color become one again where their union bulges nowhere inward.
    const auto joined=[](Piece& a,const Piece& b,V3 up) {
        if (a.slot!=b.slot || a.shade!=b.shade) return false;
        const std::size_t n=a.c.size(),m=b.c.size();
        const auto same=[](const Corner& p,const Corner& q){return len2(p.v.p-q.v.p)<1.e-10f;};
        for (std::size_t i=0;i<n;++i) for (std::size_t j=0;j<m;++j) {
            if (!same(a.c[i],b.c[(j+1)%m]) || !same(a.c[(i+1)%n],b.c[j])) continue;
            std::vector<Corner> all;
            for (std::size_t k=1;k<=n;++k) all.push_back(a.c[(i+k)%n]);
            for (std::size_t k=2;k<m;++k) all.push_back(b.c[(j+k)%m]);
            std::vector<Corner> out;
            for (std::size_t k=0;k<all.size();++k) {
                const V3 p=all[k].v.p,back=p-all[(k+all.size()-1)%all.size()].v.p,on=all[(k+1)%all.size()].v.p-p;
                const V3 turn=cross(back,on);
                const float bend=len(turn)/std::max(1.e-9f,len(back)*len(on));
                if (bend<1.e-3f) continue; // Straight on.
                if (dot(turn,up)<0) return false;
                out.push_back(all[k]);
            }
            if (out.size()<3) return false;
            a.c=std::move(out);
            return true;
        }
        return false;
    };
    const auto area=[](const std::vector<Corner>& c) {
        V3 sum{};
        for (std::size_t i=2;i<c.size();++i) sum+=cross(c[i-1].v.p-c[0].v.p,c[i].v.p-c[0].v.p);
        return .5f*len(sum);
    };
    std::vector<Piece> pieces,next,cells,parts;
    std::vector<Corner> yes,no;
    for (std::size_t i=0;i+2<in.indices.size();i+=3) {
        std::vector<Corner> tri;
        for (std::size_t k=0;k<3;++k) tri.push_back({in.vertices[in.indices[i+k]],in.indices[i+k]});
        const Mat& m=tri[0].v.mat;
        if (m.color!=base.color || m.surface!=base.surface || m.glow!=base.glow || m.rough!=base.rough) {emit(tri,0); continue;}
        pieces.clear();
        pieces.push_back({tri,1});
        for (std::size_t k=0;k<scheme.size() && !pieces.empty();++k) {
            const Coat& coat=scheme[k];
            // Most coats are somewhere else.
            bool touched=true;
            for (const auto& f : coat.in) if (f(tri[0].v.p+at)<=1.e-4f && f(tri[1].v.p+at)<=1.e-4f && f(tri[2].v.p+at)<=1.e-4f) {touched=false; break;}
            if (!touched) continue;
            next.clear();
            for (auto& piece : pieces) {
                const std::size_t first=next.size();
                std::vector<Corner> rest=piece.c;
                for (const auto& f : coat.in) {
                    split(rest,f,yes,no);
                    if (!no.empty()) next.push_back({no,piece.slot,piece.shade});
                    rest=yes;
                    if (rest.empty()) break;
                }
                if (sliver>0 && !coat.hole && !(coat.mark && !far) && !rest.empty()) {
                    const float all=area(piece.c),part=area(rest);
                    if (part<std::min(crumb,sliver*all)) rest.clear();
                    else if (all-part<std::min(crumb,sliver*all)) {next.resize(first); rest=piece.c;}
                }
                if (rest.empty()) {next.resize(first); next.push_back(std::move(piece));} // Nothing to paint, so it stays whole.
                if (rest.empty() || coat.hole) continue;
                if (coat.shade>0) {next.push_back({std::move(rest),piece.slot,piece.shade*coat.shade}); continue;}
                if (!coat.a || far) {next.push_back({std::move(rest),k+2,piece.shade}); continue;}
                cells.clear();
                cells.push_back({std::move(rest),piece.slot,piece.shade});
                for (const Field* f : {&coat.a,&coat.b}) {
                    if (!*f) continue;
                    parts.clear();
                    for (auto& cell : cells) {
                        float lo=1e9f,hi=-1e9f;
                        for (const auto& q : cell.c) {const float d=(*f)(q.v.p+at); lo=std::min(lo,d); hi=std::max(hi,d);}
                        auto left=std::move(cell.c);
                        for (float level=std::floor(lo)+1;level<hi && !left.empty();++level) {
                            split(left,[&](V3 p){return (*f)(p)-level;},yes,no);
                            if (!no.empty()) parts.push_back({no,cell.slot,cell.shade});
                            left=yes;
                        }
                        if (!left.empty()) parts.push_back({std::move(left),cell.slot,cell.shade});
                    }
                    std::swap(cells,parts);
                }
                for (auto& cell : cells) {
                    V3 mid{};
                    for (const auto& q : cell.c) mid+=q.v.p/float(cell.c.size());
                    mid+=at;
                    const int sum=int(std::floor(coat.a(mid)))+(coat.b ? int(std::floor(coat.b(mid))) : 0);
                    next.push_back({std::move(cell.c),sum%2==0 ? k+2 : cell.slot,cell.shade});
                }
            }
            std::swap(pieces,next);
        }
        const V3 up=cross(tri[1].v.p-tri[0].v.p,tri[2].v.p-tri[0].v.p);
        for (std::size_t a=0;a<pieces.size();++a) for (std::size_t b=a+1;b<pieces.size();) {
            if (!joined(pieces[a],pieces[b],up)) {++b; continue;}
            pieces.erase(pieces.begin()+std::ptrdiff_t(b));
            b=a+1;
        }
        for (const auto& piece : pieces) emit(piece.c,piece.slot,piece.shade);
    }
}

// One station of a wing or fin.
struct Section {
    V3 lead;
    float chord,depth;
    V2 span{1,0};       // Direction of the span across the plane, {y,z}.
    float incidence=0;  // Radians, nose up.
    float share=.5f;    // Of the depth above the chord.
    bool laminar=false; // Thickest at 40 percent, with a slim nose.
};
struct Wing {
    std::function<Section(float s)> at;
    std::function<V3(V3 p,float side)> after{}; // Fillets.
    V3 operator()(float s,float w,float side) const {
        const Section q=at(s);
        const float c=1-std::cos(.5f*Pi*sat(w));
        const float t=q.laminar ? section(std::sqrt(c),{{0,0},{.0707f,.16f},{.158f,.31f},{.224f,.42f},{.316f,.58f},{.447f,.80f},{.548f,.93f},
                                                        {.632f,1.f},{.707f,.99f},{.775f,.89f},{.837f,.70f},{.894f,.47f},{.949f,.23f},{1,0}})
                                : 10*(.2969f*std::sqrt(c)-c*(.126f+c*(.3516f-c*(.2843f-.1036f*c))));
        const float h=side*t*q.depth*(side>0 ? q.share : 1-q.share)-q.chord*c*q.incidence;
        const V3 p=q.lead+V3{-q.chord*c,-h*q.span.y,h*q.span.x};
        return after ? after(p,side) : p;
    }
    float share(float s,float x) const { // Chord coordinate of a station along the fuselage.
        const Section q=at(s);
        return std::acos(1-sat((q.lead.x-x)/q.chord))*2/Pi;
    }
    float height(float s,float x,float side) const {return (*this)(s,share(s,x),side).z;}
};

struct Hinged {
    float a,b; // Span, and the hinge line's x at both ends.
    V2 x;
    Travel travel{};
    std::function<void(Geo)> more{}; // What else moves with it, in the frame of the airframe.
};

inline int steps(float length,float grain) {return std::max(1,int(std::ceil(std::abs(length)/grain)));}

// A whole surface from station to station with its ailerons, flaps, elevators or rudder. The fixed part goes to `g`,
// the moving ones become parts of the plane, copied to port unless the surface stands on the centre line.
struct Surfaces {
    std::vector<float> knots;     // Stations a row of the grid has to meet, from root to tip.
    std::vector<Hinged> hinged{};
    float grain=.3f;
    int chord=16;
    bool mirrored=true;
};
inline void lifting(Aircraft& plane,Geo g,const Wing& w,const Surfaces& s,Mat m,int detail,const Scheme& scheme,Mat inner=Dark) {
    const float grain=s.grain*(detail==0 ? 1.f : 2.6f);
    const int nv=detail==0 ? s.chord : detail==1 ? 5 : 3;
    const float from=s.knots.front(),to=s.knots.back();
    // Rows of the grid between two stations, and the same wing counted by them.
    const auto rows=[&](float a,float b) {
        std::vector<float> out{a};
        float last=a;
        const auto go=[&](float k) {
            const int n=detail==2 ? 1 : steps(k-last,grain);
            for (int i=1;i<=n;++i) out.push_back(lerp(last,k,float(i)/n));
            last=k;
        };
        for (float k : s.knots) if (k>a+1.e-3f && k<b-1.e-3f && k-last>(detail==0 ? 0.f : detail==1 ? .035f : .16f)*(to-from)) go(k);
        go(b);
        return out;
    };
    const auto run=[&](float a,float b,const Hinged* h) {
        const auto list=rows(a,b);
        const int n=int(list.size())-1;
        const auto station=[&](float u) {
            const int i=std::clamp(int(u),0,n-1);
            return lerp(list[std::size_t(i)],list[std::size_t(i+1)],u-i);
        };
        const auto by=[&](float u,float v,float side){return w(station(u),v,side);};
        if (!h) {panelled(g,by,0,float(n),1.f,n,nv,m,m,inner); return;}
        const auto hinge=[&](float u) {
            const float at=station(u);
            const Section q=w.at(at);
            return (q.lead.x-lerp(h->x.x,h->x.y,(at-h->a)/(h->b-h->a)))/q.chord;
        };
        panelled(g,by,0,float(n),hinge,n,detail ? nv-1 : nv-3,m,m,inner);
        // The skin reaches over the rounded front of the moving part, so only a slit stays open.
        for (float side : {1.f,-1.f}) skin(g,m,n,1,[&](float u,float v) {
            const float t=std::min(u*n,n-.001f),c=hinge(t),from0=chordwise(c);
            const float thick=len(by(t,from0,1)-by(t,from0,-1))/w.at(station(t)).chord;
            return by(t,chordwise(c+.5f*thick*v),side);
        },side<0);
        control(plane,by,0,float(n),hinge,h->travel,n,detail ? 2 : 6,m,m,detail ? .012f : .008f);
        Mesh raw=std::move(plane.parts.back().mesh);
        plane.parts.back().mesh={};
        if (h->more) h->more({raw,pose(-plane.parts.back().pivot,0)});
        dress({plane.parts.back().mesh},raw,scheme,m,plane.parts.back().pivot,detail);
        if (s.mirrored) mirrorPart(plane);
    };
    float cursor=from;
    if (detail<2) for (const auto& h : s.hinged) {
        if (h.a>cursor+1.e-3f) run(cursor,h.a,nullptr);
        run(h.a,h.b,&h);
        cursor=h.b;
    }
    if (cursor<to-1.e-3f) run(cursor,to,nullptr);
}

// The hub's frame has X along the axle.
inline Geo axle(Geo g,V3 at) {return g.local(Frame{at,{0,1,0},{-1,0,0},Up});}
inline void wheel(Geo g,V3 at,float r,float width,int detail,Mat hub=Pale) {
    Geo w=axle(g,at);
    const int sides=detail==0 ? 24 : detail==1 ? 10 : 6;
    lathe(w,rubber(),detail==0 ? 10 : detail==1 ? 4 : 2,sides,[&](float u) {
        const float a=Pi*u;
        return V2{-.5f*width*std::copysign(std::pow(std::abs(std::cos(a)),.72f),std::cos(a)),r*(.60f+.40f*std::pow(std::max(0.f,std::sin(a)),.62f))};
    });
    for (float s : {-1.f,1.f}) {
        lathe(w,hub,detail==0 ? 6 : 1,sides,[&](float u) {
            return V2{s*width*section(u,{{0,.47f},{.10f,.45f},{.22f,.30f},{.62f,.26f},{.78f,.40f},{1,.44f}}),r*lerp(.63f,.001f,u)};
        },s<0);
        if (detail) continue;
        for (int i=0;i<8;++i) {
            const V2 d=dir(Tau*(i+.5f)/8)*(.40f*r);
            const V3 c{s*width*.30f,d.x,d.y};
            w.cone(c,c+V3{s*.003f,0,0},.052f*r,.052f*r,Mat{0x0b0d10,.8f},7);
        }
        w.tube({s*.40f*width,0,0},{s*.47f*width,0,0},.12f*r,Alloy,12);
    }
}

// How a leg folds flat into a wing: the wheel lies down and the leg points inboard, or by `sweep` radians towards the tail.
struct Fold {V3 axis; float angle;};
inline Fold fold(float sweep,float side) {
    const float c=std::cos(sweep),s=-std::sin(sweep);
    const V3 axis=unit(V3{1+c,s,-s});
    return {{axis.x*side,axis.y,axis.z*side},std::acos(.5f*(c-1))};
}
// Work on something in the place it has after turning about an axis by this angle.
inline Geo turned(Geo g,V3 pivot,V3 axis,float angle) {
    Frame f=pose({},0);
    turnBody(f,axis*angle);
    f.origin=pivot-f.vector(pivot);
    return g.local(f);
}

// Hull around two circles, counterclockwise. Wheel wells are made like this.
inline Path teardrop(V2 a,float ra,V2 b,float rb,int sides=24) {
    Path out;
    const auto far=[&](int i){const V2 n=dir(Tau*i/sides); return std::max(dot(n,a)+ra,dot(n,b)+rb);};
    for (int i=0;i<sides;++i) {
        const V2 n=dir(Tau*i/sides),m=dir(Tau*(i+1)/sides);
        const float d=far(i),e=far(i+1),k=cross(n,m);
        const V2 p{(d*m.y-e*n.y)/k,(e*n.x-d*m.x)/k};
        if (out.empty() || len2(p-out.back())>1.e-6f) out.push_back(p);
    }
    return out;
}
inline Path clipped(const Path& p,V2 at,V2 inward) {
    Path out;
    for (std::size_t i=0;i<p.size();++i) {
        const V2 a=p[i],b=p[(i+1)%p.size()];
        const float da=dot(a-at,inward),db=dot(b-at,inward);
        if (da>=0) out.push_back(a);
        if (da*db<0) out.push_back(lerp(a,b,da/(da-db)));
    }
    return out;
}
// Walls and roof of a bay, seen from below.
template<class H>
void bay(Geo g,const Path& p,const H& height,const auto& top,Mat m) {
    V2 mid{};
    for (V2 q : p) mid+=q/float(p.size());
    const auto up=[&](V2 q){return V3{q,top(q)};};
    for (std::size_t i=0;i<p.size();++i) {
        const V2 a=p[i],b=p[(i+1)%p.size()];
        const V2 c=lerp(mid,a,.6f),d=lerp(mid,b,.6f);
        g.quad({b,height(b)},{a,height(a)},up(a),up(b),m);
        g.quad(up(d),up(b),up(a),up(c),m);
        g.tri(up(mid),up(d),up(c),m);
    }
}
// A door that closes an outline in the lower skin.
template<class H>
void plate(Geo g,const Path& p,const H& height,float thick,Mat outer,Mat inner,float shrink=.006f) {
    V2 mid{};
    for (V2 q : p) mid+=q/float(p.size());
    const auto at=[&](V2 q,float t,float lift) {
        const V2 e=mid+(q-mid)*(t*(1-shrink/std::max(.05f,len(q-mid))));
        return V3{e,height(e)+lift};
    };
    for (std::size_t i=0;i<p.size();++i) {
        const V2 a=p[i],b=p[(i+1)%p.size()];
        for (int k=0;k<2;++k) {
            const float s=k*.5f,t=s+.5f;
            if (k) {
                g.quad(at(a,s,0),at(b,s,0),at(b,t,0),at(a,t,0),outer);
                g.quad(at(b,s,thick),at(a,s,thick),at(a,t,thick),at(b,t,thick),inner);
            } else {
                g.tri(at(a,0,0),at(b,t,0),at(a,t,0),outer);
                g.tri(at(a,0,thick),at(a,t,thick),at(b,t,thick),inner);
            }
        }
        g.quad(at(b,1,0),at(b,1,thick),at(a,1,thick),at(a,1,0),inner);
    }
}

// Right half of a cockpit: side wall, floor and both ends.
template<class S>
void tub(Geo g,float rear,float front,float half,const S& sill,float floor,Mat m) {
    skin(g,m,8,1,[&](float u,float v){const float x=lerp(rear,front,u); return V3{x,half,lerp(floor,sill(x,half),v)};},false);
    g.quad({rear,0,floor},{front,0,floor},{front,half,floor},{rear,half,floor},m);
    for (int i=0;i<6;++i) {
        const float a=half*i/6,b=half*(i+1)/6;
        g.quad({rear,a,floor},{rear,b,floor},{rear,b,sill(rear,b)},{rear,a,sill(rear,a)},m);
        g.quad({front,b,floor},{front,a,floor},{front,a,sill(front,a)},{front,b,sill(front,b)},m);
    }
}
// Instruments on a board that faces the pilot, and what the hands and feet need.
inline void office(Geo g,V3 board,float half,float height,Mat m) {
    g.box(board,{.03f,2*half,height},m);
    constexpr std::array<V3,9> dials{{{0,-.62f,.25f},{0,-.22f,.25f},{0,.22f,.25f},{0,.62f,.25f},{0,-.62f,-.2f},{0,-.22f,-.2f},{0,.22f,-.2f},{0,.62f,-.2f},{0,0,-.45f}}};
    for (V3 d : dials) {
        const V3 c=board+V3{-.016f,d.y*half,d.z*height};
        g.cone(c,c-V3{.010f,0,0},.20f*height,.17f*height,Dark,14);
        g.cone(c-V3{.010f,0,0},c-V3{.0115f,0,0},.14f*height,.14f*height,lit(0xcfe8d0,.55f),14);
    }
    for (float s : {-1.f,1.f}) g.box(board+V3{-.40f,s*(half-.06f),-.9f*height},{.62f,.10f,.10f},m);
}

// The deck behind the panes is black, so nothing shines in the pilot's eyes.
inline Coat shroud(V2 corner,V2 bow,float over,V3 (*deckAt)(float,float)) {
    return {Mat{0x17191b,.85f},{above(over),[=](V3 p){return deckAt(p.x,p.y).z+.012f-p.z;},behind(corner.x),ahead(bow.x),[=](V3 p){return lerp(corner.y,bow.y,(corner.x-p.x)/(corner.x-bow.x))-std::abs(p.y);}}};
}
// Three flat panes from the deck up to the first bow of a canopy. `bow` runs from its top (0) to the sill (1).
struct Screen {float centre; V2 corner; float bow,peak;}; // Where the glass meets the deck, the bow's station and how far round it the front pane reaches.
template<class D,class B>
void windscreen(Geo g,const Screen& w,const D& deckAt,const B& bow,Mat glazing,Mat frame,int detail,float rim=.014f) {
    const V3 corner=deckAt(w.corner.x,w.corner.y),peak=bow(w.peak);
    const auto base=[&](float v){return deckAt(lerp(w.centre,w.corner.x,v*v),w.corner.y*v);};
    skin(g,glazing,detail ? 1 : 3,detail ? 1 : 4,[&](float u,float v){return lerp(base(v),bow(w.peak*v),u);},true);
    skin(g,glazing,detail ? 2 : 5,detail ? 2 : 8,[&](float u,float v) {
        const V3 p=lerp(lerp(corner,peak,v),bow(lerp(1.f,w.peak,v)),u);
        return v<=.01f ? deckAt(p.x,p.y) : p;
    });
    if (detail==2) return;
    const int sides=detail ? 4 : 8,parts=detail ? 3 : 10;
    g.tube(corner,peak,rim,frame,sides,false);
    V3 last=base(0);
    for (int i=1;i<=parts;++i) { // The rim at the foot of the panes.
        const float t=float(i)/parts;
        V3 p=base(t/.4f);
        if (t>=.4f) {const V3 a=lerp(corner,bow(1),(t-.4f)/.6f); p=deckAt(a.x,a.y);}
        g.tube(last,p,rim*1.15f,frame,sides,false);
        last=p;
    }
}
// The same outline on the port side.
inline Path flipped(const Path& p) {
    Path out;
    for (auto i=p.rbegin();i!=p.rend();++i) out.push_back({i->x,-i->y});
    return out;
}
// Blades about the local X axis with their own outline, from the hub to the coloured tip.
struct Blade {
    float root=.12f;                         // Where it starts, as a share of the radius.
    std::initializer_list<V2> chord;         // Share of the radius and chord in metres.
    std::initializer_list<V2> twist{{0,1.15f},{.3f,.85f},{.7f,.5f},{1,.36f}}; // Radians against the disc.
    float thick=.16f,tip=.93f;
    Mat m{0x17191c,.42f,.35f},end{0xe3b13a,.5f,.1f};
    float sweep=0;                           // The tip trails by this much, in metres.
};
inline void blades(Geo g,const Propeller& p,const Blade& b,int detail) {
    const int nu=detail==0 ? 14 : detail==1 ? 5 : 1,nv=detail==0 ? 6 : detail==1 ? 2 : 1;
    for (int i=0;i<p.blades;++i) {
        const V2 out=dir(Tau*i/p.blades),across=right(out)*p.turn;
        for (float side : {-1.f,1.f}) {
            const auto face=[&](float r,float v) {
                const float chord=section(r,b.chord),twist=section(r,b.twist),t=v-.35f;
                const float thick=chord*lerp(b.thick*2.2f,.07f,std::sqrt(sat((r-b.root)/(1-b.root))))*std::sqrt(std::max(0.f,v*(1-v)))*side;
                const float along=-chord*t*std::sin(twist)+thick*std::cos(twist);
                const float turn=-chord*t*std::cos(twist)-thick*std::sin(twist)-b.sweep*r*r;
                const V2 q=out*(r*p.radius)+across*turn;
                return V3{along,q.x,q.y};
            };
            const bool flip=(side>0)==(p.turn>0);
            skin(g,b.m,nu,nv,[&](float u,float v){return face(lerp(b.root,b.tip,u),v);},flip);
            skin(g,b.end,detail==0 ? 3 : 1,nv,[&](float u,float v){return face(lerp(b.tip,1.f,u),v);},flip);
        }
    }
}

// Strokes of plain figures, one unit high and .6 wide, their origin at the lower left.
inline void figures(Scheme& s,Mat m,View view,V2 at,V2 along,V2 rise,std::string_view text,const Fields& limits,float weight=.17f) {
    constexpr std::array<unsigned char,10> segments{0x77,0x24,0x5d,0x6d,0x2e,0x6b,0x7b,0x25,0x7f,0x6f}; // top, upper left, upper right, middle, lower left, lower right, bottom
    const float w=weight;
    const std::array<std::array<V2,2>,7> bars{{{{{0,1-w},{.6f,1}}},{{{0,.5f},{w,1}}},{{{.6f-w,.5f},{.6f,1}}},{{{0,.5f-.5f*w},{.6f,.5f+.5f*w}}},
                                                {{{0,0},{w,.5f}}},{{{.6f-w,0},{.6f,.5f}}},{{{0,0},{.6f,w}}}}};
    const bool mirrored=cross(along,rise)<0;
    for (std::size_t i=0;i<text.size();++i) {
        if (text[i]<'0' || text[i]>'9') continue;
        for (std::size_t k=0;k<7;++k) if (segments[std::size_t(text[i]-'0')]>>k&1) {
            const auto point=[&](float x,float y){return at+along*(x+.82f*i)+rise*y;};
            const V2 a=bars[k][0],c=bars[k][1];
            Path p{point(a.x,a.y),point(c.x,a.y),point(c.x,c.y),point(a.x,c.y)};
            if (mirrored) std::reverse(p.begin(),p.end());
            s.push_back({.m=m,.in=limits+outline(view,p),.mark=true});
        }
    }
}

// The house mark of Port Sable's flying clubs: a sail over a wave in a ring.
inline void emblem(Scheme& s,View view,V2 at,V2 up,float r,Mat ink,Mat field,const Fields& limits,int sides=24) {
    const V2 ahead{up.y,-up.x};
    const auto q=[&](float x,float y){return at+(ahead*x+up*y)*r;};
    s.push_back({.m=ink,.in=limits+disc(view,at,r,sides),.mark=true});
    s.push_back({.m=field,.in=limits+disc(view,at,.80f*r,sides),.mark=true});
    if (sides<24) return;
    s.push_back({ink,limits+outline(view,{q(-.10f,-.16f),q(.44f,-.16f),q(-.10f,.62f)})});
    s.push_back({ink,limits+outline(view,{q(-.20f,.40f),q(-.48f,-.16f),q(-.20f,-.16f)})});
    s.push_back({ink,limits+outline(view,{q(-.55f,-.28f),q(-.42f,-.46f),q(.42f,-.46f),q(.55f,-.28f)})});
}

inline void tipLamps(Geo g,V3 p,V3 size,int detail) {
    for (float side : {-1.f,1.f}) g.ellipsoid({p.x,side*p.y,p.z},size,glass(side>0 ? 0x148367 : 0xb32c26,.36f),detail ? 6 : 14,detail ? 3 : 7);
}

} // namespace night::warbird

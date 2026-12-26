#pragma once
#include "NSMesh.h"
#include <initializer_list>

namespace night {

Frame bikeHeadstock(const Spec& s);
Frame diavelOutlet(const Spec& s,int col,int row);
void fitValkyrieCabin(std::span<Vertex> interior);

// Shared crown of the P1's active blade and its recessed cradle.
inline constexpr float p1WingHeight(float x,float y) {
    return .716f+.112f*smooth(.34f,.712f,std::abs(y))+.025f*((x+2.195f)/.395f);
}

// Shape-preserving cubic interpolation between design stations.
inline float section(float x, std::initializer_list<V2> stations) {
    const auto first = stations.begin(), last = stations.end() - 1;
    if (x <= first->x) return first->y;
    if (x >= last->x) return last->y;
    const auto slope = [](const V2* p) { return (p[1].y-p->y)/(p[1].x-p->x); };
    const auto tangent = [&](const V2* p) {
        if (p == first) return slope(first);
        if (p == last) return slope(last-1);
        float a = slope(p-1), b = slope(p);
        return a*b <= 0 ? 0.f : 2*a*b/(a+b);
    };
    auto p = first;
    while (x > p[1].x) ++p;
    float d = p[1].x-p->x, t = (x-p->x)/d;
    return lerp(p->y,p[1].y,t*t*(3-2*t)) + d*t*(1-t)*lerp(tangent(p),-tangent(p+1),t);
}

inline V3 bezier(V3 a, V3 b, V3 c, V3 d, float t) {
    float q = 1-t;
    return a*(q*q*q) + b*(3*q*q*t) + c*(3*q*t*t) + d*(t*t*t);
}

// Each call is one smooth patch on the right half, with a hard boundary at a return or crease.
template<class Sample>
void skin(Geo g, Mat m, int nu, int nv, Sample p, bool reverse = false) {
    const auto base = static_cast<std::uint32_t>(g.mesh.vertices.size());
    const int stride = nv+1;
    for (int i=0; i<=nu; ++i) {
        for (int j=0; j<=nv; ++j) {
            float u = float(i)/nu, v = float(j)/nv;
            V3 a = p(u,v);
            V3 du = p(sat(u+.002f),v)-p(sat(u-.002f),v);
            V3 dv = p(u,sat(v+.002f))-p(u,sat(v-.002f));
            V3 n = cross(unit(du),unit(dv));
            if (a.y == 0) n.y = 0;
            g.vertex(a,reverse ? -n : n,{u,v},m);
        }
    }
    for (int i=0; i<nu; ++i) {
        for (int j=0; j<nv; ++j) {
            auto a = base+i*stride+j, b = a+stride, c = a+1;
            if (reverse) std::swap(b,c);
            g.face(a,b,c);
            g.face(c,b,a+stride+1);
        }
    }
}

inline void mirrorBody(Geo g,Mesh& right) {
    g.mesh.append(right,g.frame);
    for (auto& v : right.vertices) {
        v.p.y = -v.p.y;
        v.n.y = -v.n.y;
    }
    for (std::size_t i=0; i<right.indices.size(); i+=3)
        std::swap(right.indices[i+1],right.indices[i+2]);
    g.mesh.append(right,g.frame);
}

} // namespace night

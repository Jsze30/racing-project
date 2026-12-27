#pragma once
#include "NSBoat.h"
#include "NSCoachwork.h"

// What the small boats share: ways to loft a hull or a cushion, their deck gear, and one outboard engine.
namespace night {

struct Sweep {V3 p; float wide,high;}; // A station of a swept body and its half width across and up.
// A body along a smooth curve through its stations. Square runs from 0 for an ellipse to 1 for nearly a box. Both ends are closed.
void sweep(Geo g,std::span<const Sweep> path,Mat m,int sides,int steps,float square=0,V3 up=Up);
inline void sweep(Geo g,std::initializer_list<Sweep> path,Mat m,int sides,int steps,float square=0,V3 up=Up) {
    sweep(g,std::span{path.begin(),path.size()},m,sides,steps,square,up);
}
// A round pipe along a smooth curve: rails, handles, hoses and ropes.
void pipe(Geo g,std::initializer_list<V3> path,float radius,Mat m,int sides=8,int steps=4);
// A box with round edges and corners. Bevel 0 leaves it a plain box.
void cushion(Geo g,V3 center,V3 size,float round,Mat m,int bevel);
// A smooth curve through its stations, each of which takes the same share of T.
V3 curve(std::span<const V3> stations,float t);
// A grid of points, smooth all over. U runs along, V across, and the visible side is U cross V.
template<class P>
void patch(Geo g,Mat m,int nu,int nv,const P& p,bool flip=false) {
    std::vector<V3> at,normal(std::size_t((nu+1)*(nv+1)));
    at.reserve(normal.size());
    for (int i=0;i<=nu;++i) for (int j=0;j<=nv;++j) at.push_back(p(float(i)/nu,float(j)/nv));
    const auto turn=[&](int a,int b,int c) {
        const V3 n=cross(at[b]-at[a],at[c]-at[a])*(flip ? -1.f : 1.f);
        for (int k:{a,b,c}) normal[k]+=n;
    };
    const int row=nv+1;
    for (int i=0;i<nu;++i) for (int j=0;j<nv;++j) {
        const int a=i*row+j;
        turn(a,a+row,a+1);
        turn(a+1,a+row,a+row+1);
    }
    const auto base=std::uint32_t(g.mesh.vertices.size());
    for (int i=0;i<=nu;++i) for (int j=0;j<=nv;++j) {
        const int k=i*row+j;
        // On the centre line the other half goes on without a crease.
        V3 n=normal[k];
        if (std::abs(at[k].y)<1.e-5f && std::abs(n.y)<.75f*len(n)) n.y=0;
        g.vertex(at[k],unit(n,Up),{float(i)/nu,float(j)/nv},m);
    }
    for (int i=0;i<nu;++i) for (int j=0;j<nv;++j) {
        const auto a=base+std::uint32_t(i*row+j),b=a+std::uint32_t(row);
        const auto put=[&](std::uint32_t x,std::uint32_t y,std::uint32_t z) {
            const V3 u=g.mesh.vertices[y].p-g.mesh.vertices[x].p,v=g.mesh.vertices[z].p-g.mesh.vertices[x].p;
            if (len2(cross(u,v))<1.e-14f) return;
            if (flip) std::swap(y,z);
            g.face(x,y,z);
        };
        put(a,b,a+1);
        put(a+1,b,b+1);
    }
}
// Hull lines all run from the transom to the stem, so P(t,v) with V from the keel outward and up looks out of the hull when flipped.
template<class P>
Frame onHull(const P& p,float t,float v) {
    const float a=clamp(t,.002f,.998f),b=clamp(v,.002f,.998f);
    const V3 x=unit(p(a+.002f,b)-p(a-.002f,b),{1,0,0}),up=p(a,b+.002f)-p(a,b-.002f);
    const V3 z=unit(cross(up,x),Up);
    return {p(t,v),x,cross(z,x),z};
}
// A strip of the hull between two heights, lifted off it. Stripes, decals and boot tops.
template<class P,class A,class B>
void band(Geo g,Mat m,int nu,int nv,const P& p,float from,float to,const A& low,const B& high,float lift=.008f) {
    patch(g,m,nu,nv,[&](float u,float v) {
        const float t=lerp(from,to,u);
        const Frame f=onHull(p,t,lerp(float(low(u)),float(high(u)),v));
        return f.origin+f.z*lift;
    },true);
}
// A spray rail along the bottom: a wedge with its flat underside out, faded at both ends.
template<class P>
void strake(Geo g,Mat m,int steps,const P& p,float v,float from,float to,float wide,float deep) {
    const auto rail=[&](float u,float edge,float down) {
        const float t=lerp(from,to,u),k=smooth(0,.12f,u)*smooth(1,.90f,u);
        const Frame f=onHull(p,t,v);
        const V3 out=unit(p(t,sat(v+.01f))-p(t,sat(v-.01f)),{0,1,0});
        return f.origin+out*(wide*edge)+f.z*(k*deep*down-.002f);
    };
    patch(g,m,steps,1,[&](float u,float w) {return rail(u,w,w);},true);
    patch(g,m,steps,1,[&](float u,float w) {return rail(u,1,1-w);},true);
}
// Closes the stern: half of the flat end of a hull surface, on exactly the same edge.
template<class P>
void transom(Geo g,Mat m,int nu,int nv,const P& p) {
    patch(g,m,nu,nv,[&](float u,float v) {const V3 q=p(0.f,u); return V3{q.x,q.y*v,q.z};});
}
// Letters that follow the side of a hull. T is the middle of the word.
template<class P>
void lettering(Geo g,const P& p,float t,float v,std::string_view word,float height,Mat m,float aspect,bool port,float lift=.010f) {
    const float length=len(p(sat(t+.01f),v)-p(sat(t-.01f),v))/.02f; // Metres to the whole of T, near enough here.
    for (std::size_t i=0;i<word.size();++i) {
        if (word[i]==' ') continue;
        const float at=(float(i)+.5f-.5f*float(word.size()))*height*aspect/length;
        Frame f=onHull(p,t+(port ? -at : at),v);
        f.origin+=f.z*lift;
        V3 up=cross(f.z,f.x);
        if (up.z<0) up=-up;
        V3 read=f.x;
        if (port) {
            for (V3* q:{&f.origin,&up,&read}) q->y=-q->y;
            read=-read;
        }
        g.text(f.origin,read,up,word.substr(i,1),height,m,aspect);
    }
}
// Draws a half to starboard and its mirror image to port.
template<class Draw>
void bothSides(Geo g,const Draw& draw) {
    Mesh half;
    draw(Geo{half});
    mirrorBody(g,half);
}

// Half the width of a hull at a place and height.
template<class P>
float halfBeam(const P& hull,float x,float z) {
    const auto solve=[](const auto& below) {
        float a=0,b=1;
        for (int i=0;i<11;++i) {const float m=.5f*(a+b); (below(m) ? a : b)=m;}
        return .5f*(a+b);
    };
    const auto at=[&](float v) {return hull(solve([&](float t) {return hull(t,v).x<x;}),v);};
    return at(solve([&](float v) {return at(v).z<z;})).y;
}
// The open inside of a boat, half of it: gunwale, inner side and sole between two places on the rail. The inner side stays within the hull where that flares.
template<class P,class R>
void tub(Geo g,const P& hull,const R& rail,float cap,float sole,float from,float to,Mat top,Mat wall,Mat deck,int n) {
    const auto inner=[&](float u,float v) {
        const V3 r=rail(lerp(from,to,u));
        const float z=lerp(r.z+.012f,sole,v),y=r.y-cap;
        return V3{r.x,std::max(0.f,v>0 ? std::min(y-.02f*v,halfBeam(hull,r.x,z)-.06f) : y),z};
    };
    patch(g,top,n,1,[&](float u,float v) {return lerp(rail(lerp(from,to,u)),inner(u,0),v);},true);
    patch(g,wall,n,n>20 ? 4 : 2,inner,true);
    patch(g,deck,n,1,[&](float u,float v) {const V3 p=inner(u,1); return V3{p.x,p.y*(1-v),p.z};},true);
}
// Somebody aboard, given by joints. Hands close around their grips, feet stand flat.
struct Crew {
    V3 hip,chest;                        // Middle of the pelvis and base of the neck.
    std::array<V3,2> hand,foot;          // Port, starboard. Of a foot, the point below the ankle on the floor.
    float knees=.15f;                    // How far the knees point outward, 0 straight ahead.
    float glance=0;                      // Where the head looks, radians.
    bool helmet=false;
    RGB suit=0x1d2329,vest=0xd8431f;
};
void crew(Geo g,const Crew& c,int detail);
void helmsman(Watercraft& out,V3 seat,const Crew& c,int detail); // The one the view from the helm leaves out.

void cleat(Geo g,V3 p,float yaw,float size,int detail);
void sideLight(Geo g,V3 p,float yaw,RGB color,int detail); // Lens along +X of its yaw.
void helmWheel(Geo g,V3 hub,float rake,float radius,Mat rim,int detail); // Its axis points aft and up by the rake.
void fender(Geo g,V3 top,float length,float radius,Mat m,int detail);
void gauge(Geo g,V3 p,V3 face,float radius,RGB light,int detail); // A round dial that looks along FACE.

// Blades around X. The chord is a share of the radius, the pitch in metres.
void propeller(Geo g,int blades,float radius,float chord,float pitch,Mat m,int detail);

// An outboard of so many metres from its cowl to its skeg, clamped to a transom at the pivot. It hangs aft, along -X.
// Adds the engine as an Outboard part and its propeller as a Screw part.
struct Outboard {
    V3 pivot;            // Steering axis at the top of the transom.
    float height=1.7f;   // From the top of the cowl to the tip of the skeg.
    float side=0;
    Mat cowl;
    RGB flash=0xc4ccd2;  // The stripe on the cowl.
    std::string_view name="350";
};
void outboard(Watercraft& out,const Outboard& o,int detail);

} // namespace night

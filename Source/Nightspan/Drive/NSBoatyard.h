#pragma once
#include "NSOutboard.h"

// What the racers, the classics and the sailing yachts add to the fittings in NSOutboard.h.
namespace night::yard {

inline constexpr Mat Chrome=steel(0xdfe4e8,.10f), Brushed=steel(0xaab2b9,.34f), Bronze=steel(0xb98a4e,.28f);
inline constexpr Mat Carbon{0x1b1f24,.30f,.30f}, Dark{0x0d1014,.82f}, Black{0x14171b,.42f,.1f};

// Steps for a curve at this detail.
inline int steps(int detail,int full,int least=1) {
    constexpr float share[]{1,.42f,.17f};
    return std::max(least,int(std::lround(float(full)*share[detail])));
}

// A patch that turns itself so that its middle faces `out`.
template<class P> void plate(Geo g,Mat m,int nu,int nv,const P& p,V3 out) {
    const V3 n=cross(p(.51f,.5f)-p(.49f,.5f),p(.5f,.51f)-p(.5f,.49f));
    patch(g,m,nu,nv,p,dot(n,out)<0);
}
// Between two lines.
template<class A,class B> void band(Geo g,Mat m,int n,const A& a,const B& b,V3 out,int across=1) {
    plate(g,m,n,across,[&](float u,float v) {return lerp(a(u),b(u),v);},out);
}
// Both sides of a sail or a flag.
template<class P> void cloth(Geo g,Mat m,int nu,int nv,const P& p,V3 out,float half=.006f) {
    for (float s:{-1.f,1.f}) plate(g,m,nu,nv,[&](float u,float v) {return p(u,v)+out*(s*half);},out*s);
}
// A pipe along a line that is known everywhere, from T 0 to 1.
template<class P> void bar(Geo g,const P& p,int n,float r0,float r1,Mat m,int sides) {
    std::vector<Sweep> path;
    for (int i=0;i<=n;++i) {
        const float t=float(i)/float(n),r=lerp(r0,r1,t);
        path.push_back({p(t),r,r});
    }
    const V3 run=unit(path.back().p-path.front().p,{1,0,0});
    sweep(g,path,m,sides,1,0,std::abs(run.z)>.8f ? V3{1,0,0} : Up);
}

// Wings, keels, struts and rudders: a round nose and a sharp tail through any number of stations.
struct Blade {V3 lead; float chord,thick; V3 across;}; // Nose, length behind it, full thickness and the way that is measured.
inline void blade(Geo g,std::initializer_list<Blade> stations,Mat m,int detail,int between=1,V3 back={-1,0,0}) {
    std::vector<V3> lead,size,way;
    for (const Blade& s:stations) lead.push_back(s.lead),size.push_back({s.chord,s.thick,0}),way.push_back(s.across);
    const auto at=[&](float u,float c,float side) {
        const float half=5*(.2969f*std::sqrt(c)-.126f*c-.3516f*c*c+.2843f*c*c*c-.1015f*c*c*c*c);
        const V3 q=curve(size,u);
        return curve(lead,u)+back*(c*q.x)+unit(curve(way,u))*(side*half*q.y);
    };
    const int around=steps(detail,9,2),along=(int(lead.size())-1)*(detail ? 1 : between);
    const V3 up=unit(curve(way,.5f));
    for (float side:{-1.f,1.f}) plate(g,m,along,around,[&](float u,float v) {return at(u,v*v,side);},up*side);
    if (detail>1) return;
    const V3 run=lead.back()-lead.front();
    for (float end:{0.f,1.f}) plate(g,m,around,1,[&](float u,float v) {return at(end,u*u,2*v-1);},run*(2*end-1));
}

// A screw round X, its hub at the origin, driving towards +X.
inline void screw(Geo g,float radius,int blades,Mat m,int detail) {
    const float hub=.2f*radius;
    const int sides=detail==0 ? 12 : detail==1 ? 6 : 4;
    g.cone({-.42f*radius,0,0},{.30f*radius,0,0},.62f*hub,hub,m,sides);
    g.cone({-.72f*radius,0,0},{-.42f*radius,0,0},.12f*hub,.62f*hub,m,sides,false);
    for (int i=0;i<blades;++i) {
        const Geo turned=g.local({},0,0,Tau*float(i)/float(blades));
        for (float side:{-1.f,1.f}) plate(turned,m,steps(detail,6,2),steps(detail,5),[&](float u,float v) {
            const float r=lerp(.8f*hub,.98f*radius,u),wide=radius*(.30f+.52f*std::sin(Pi*std::pow(u,.8f)*.93f));
            const float pitch=std::atan2(1.05f*radius,3.4f*r),c=(v-.5f+.18f*u*u)*wide,edge=2*v-1;
            const float turn=c*std::cos(pitch)/r;
            return V3{c*std::sin(pitch)-.10f*radius*u+side*.026f*radius*(1-u*u*u)*(1-edge*edge*edge*edge),r*std::sin(turn),r*std::cos(turn)};
        },{side,0,0});
    }
}

// A racing seat. The middle of its cushion's top is the origin, where a seated skipper goes.
inline void bucket(Geo g,Mat shell,Mat hide,Mat accent,int detail) {
    const int soft=2-detail;
    cushion(g,{0,0,-.05f},{.48f,.46f,.12f},.045f,hide,soft);
    Geo back=g.local({-.24f,0,0},0,-.20f);
    cushion(back,{0,0,.32f},{.11f,.46f,.62f},.045f,hide,soft);
    if (detail>1) return;
    cushion(back,{-.055f,0,.34f},{.07f,.52f,.74f},.03f,shell,1);
    cushion(back,{.012f,0,.69f},{.12f,.27f,.17f},.045f,hide,soft);
    for (float s:{-1.f,1.f}) {
        cushion(back.local({.06f,s*.245f,.30f},-s*.45f),{},{.20f,.06f,.50f},.028f,hide,1);
        cushion(g,{.02f,s*.245f,-.01f},{.46f,.06f,.13f},.028f,hide,1);
        if (!detail) back.box({.060f,s*.115f,.36f},{.008f,.035f,.48f},accent);
    }
}
// Whoever drives an open racer, in a helmet, with both hands where a seated skipper has them.
inline void racer(Geo g,RGB suit,RGB helmet,int detail) {
    Crew c;
    c.hip={-.02f,0,.10f};
    c.chest={-.10f,0,.58f};
    c.hand={V3{.52f,-.19f,.34f},V3{.52f,.19f,.34f}};
    c.foot={V3{.70f,-.12f,-.19f},V3{.70f,.12f,-.19f}};
    c.helmet=true;
    c.suit=suit;
    c.vest=helmet;
    crew(g,c,detail);
}

// A lit chart plotter in its frame, seen from +X: 0 chart, 1 engines, 2 speed.
inline void plotter(Geo face,V2 size,int kind,int detail) {
    cushion(face,{-.012f,0,0},{.036f,size.x+.03f,size.y+.03f},.010f,Black,detail ? 0 : 1);
    facePanel(face,{.0145f,0,0},size.x,size.y,Mat{0x0a2436,.35f,0,.9f});
    if (detail) return;
    const auto put=[&](float y,float z,float w,float h,RGB color,float power,float up=.0235f) {facePanel(face,{up,-y*size.x,z*size.y},w*size.x,h*size.y,lit(color,power));};
    if (kind==0) {
        put(-.22f,.18f,.42f,.40f,0x2f6b4a,.8f);
        put(.30f,-.26f,.28f,.30f,0x2f6b4a,.8f);
        for (int i=0;i<7;++i) put(-.30f+.10f*float(i),-.34f+.075f*float(i)+.02f*float(i%3),.035f,.035f,0xffd24a,1.6f,.030f);
        put(.02f,-.05f,.05f,.10f,0xffffff,2.f,.034f);
    } else if (kind==1) {
        for (int i=0;i<8;++i) {
            const float h=.25f+.45f*std::abs(std::sin(1.7f*float(i)+.4f));
            put(-.40f+.114f*float(i),-.40f+.5f*h,.07f,h,i<6 ? 0x35d0a0 : 0xff7a3a,1.3f);
        }
        put(0,.42f,.86f,.03f,0x7fb6d8,1.f);
    } else {
        for (int i=0;i<10;++i) {
            const float h=.16f+.062f*float(i);
            put(-.40f+.089f*float(i),-.38f+.5f*h,.06f,h,i<6 ? 0x35c8ff : i<8 ? 0x1c4658 : 0x6a2430,i<6 ? 1.6f : .6f);
        }
    }
}

// Whoever has the helm is a part, because the view from the helm looks out of his head.
inline void helmsman(Watercraft& out,V3 seat,int detail) {
    Mesh mesh;
    skipper(Geo{mesh},true,detail);
    out.parts.push_back({Watercraft::Moves::Crew,seat,std::move(mesh)});
}
inline void helmsman(Watercraft& out,V3 seat,RGB suit,RGB helmet,int detail) {
    Mesh mesh;
    racer(Geo{mesh},suit,helmet,detail);
    out.parts.push_back({Watercraft::Moves::Crew,seat,std::move(mesh)});
}

// The same moving part on either side of the keel, one the mirror image of the other. Pivot and hinge are those to starboard.
template<class Make> void partners(Watercraft& out,Watercraft::Moves how,V3 pivot,const Make& make,V3 hinge={},bool steers=false) {
    for (float side:{-1.f,1.f}) {
        Mesh mesh;
        make(Geo{mesh});
        if (side<0) {
            for (auto& v:mesh.vertices) v.p.y=-v.p.y,v.n.y=-v.n.y;
            for (std::size_t i=0;i<mesh.indices.size();i+=3) std::swap(mesh.indices[i+1],mesh.indices[i+2]);
        }
        out.parts.push_back({how,{pivot.x,side*pivot.y,pivot.z},std::move(mesh),side,{hinge.x,side*hinge.y,hinge.z},steers});
    }
}

// For names and numbers: white, or near black where the paint is pale.
inline Mat ink(Mat paint) {
    const float bright=(.30f*float(paint.color>>16&255)+.59f*float(paint.color>>8&255)+.11f*float(paint.color&255))/255;
    return {bright>.78f ? RGB(0x1b2430) : RGB(0xeceeec),.3f};
}

// Words on a curved flank, centred at x. `on` takes a place along X and a height above the line and returns a point to starboard.
template<class On> void lettering(Geo g,std::string_view line,float x,float height,Mat m,float side,const On& on,float lift=.010f,float aspect=.58f) {
    const float step=height*aspect;
    const auto at=[&](float a,float b) {V3 p=on(a,b); p.y*=side; return p;};
    for (std::size_t i=0;i<line.size();++i) {
        const float s=x+side*(float(i)-.5f*float(line.size()-1))*step;
        const V3 read=unit(at(s+.02f,0)-at(s-.02f,0))*side,up=unit(at(s,.02f)-at(s,-.02f)),n=unit(cross(up,read));
        g.text(at(s,0)+n*lift,read,unit(cross(read,n)),line.substr(i,1),height,m,aspect);
    }
}

} // namespace night::yard

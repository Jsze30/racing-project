#pragma once
#include "NSAircraft.h"
#include "NSCoachwork.h"
#include <span>
#include <type_traits>
#include <vector>

// Shared by the builders of aircraft: skins with overlays, wings, nacelles and landing gear.
namespace night::airwork {

constexpr Mat Ink{0x1a2026,.62f}, Dark=steel(0x20272e,.46f), Alloy=steel(0x9aa5ad,.24f), Pale=steel(0xc9d1d5,.2f);
constexpr Mat Hot=steel(0x5f564f,.38f);
inline Mat enamel(RGB color) {return {color,.27f,.22f,0,Surface::Paint};}
inline Mat tone(Mat m,float scale,float rough=0) {
    m.color=tint(m.color,scale);
    m.rough+=rough;
    return m;
}

template<class P>
V3 facing(const P& p,float u,float v,bool flip) {
    const V3 a=unit(p(u+.004f,v)-p(u-.004f,v)), b=unit(p(u,v+.004f)-p(u,v-.004f));
    return unit(cross(a,b),Up)*(flip ? -1.f : 1.f);
}

// Paint, glass and hatches lie a few millimetres over the skin they belong to.
template<class P>
void overlay(Geo g,Mat m,const P& p,bool flip,V2 from,V2 to,int nu,int nv,float lift=.012f) {
    skin(g,m,nu,nv,[&](float s,float t) {
        const float u=lerp(from.x,to.x,s),v=lerp(from.y,to.y,t);
        return p(u,v)+facing(p,u,v,flip)*lift;
    },flip!=((to.x<from.x)!=(to.y<from.y)));
}

// A line of even width over any skin, mitred at its corners and split just finely enough to follow the curve.
template<class P>
void groove(Geo g,const P& p,bool flip,std::initializer_list<V2> path,float width=.022f,Mat m=Ink,float lift=.010f) {
    const auto spot=[&](V2 q){return p(q.x,q.y);};
    const auto first=path.begin(),last=path.end()-1;
    const bool closed=path.size()>2 && len2(*first-*last)==0;
    for (auto it=first;it!=last;++it) {
        const V2 from=it[0],to=it[1];
        const auto at=[&](float t){return lerp(from,to,t);};
        float reach=0;
        for (int i=0;i<8;++i) reach+=len(spot(at((i+1)/8.f))-spot(at(i/8.f)));
        if (reach<1e-4f) continue;
        int n=std::max(1,int(std::ceil(reach/1.6f)));
        float sag=0;
        for (int i=0;i<n;++i) sag=std::max(sag,len(spot(at((i+.5f)/n))-(spot(at(float(i)/n))+spot(at((i+1.f)/n)))*.5f));
        n=std::min(64,int(std::ceil(n*std::max(1.f,std::sqrt(sag/(.45f*lift))))));
        std::uint32_t before=0;
        for (int i=0;i<=n;++i) {
            const float t=float(i)/n;
            const V2 q=at(t);
            const V3 nrm=facing(p,q.x,q.y,flip),c=spot(q)+nrm*lift;
            const auto side=[&](V2 a,V2 b){return unit(cross(nrm,spot(b)-spot(a)));};
            V3 half=side(at(std::max(0.f,t-.01f)),at(std::min(1.f,t+.01f)))*(.5f*width);
            const V2* corner=i==0 ? (it!=first ? it-1 : closed ? last-1 : nullptr) : i==n ? (it+1!=last ? it+2 : closed ? first+1 : nullptr) : nullptr;
            if (corner) {
                const V2 near=lerp(q,*corner,.01f);
                const V3 a=unit(half),b=i ? side(q,near) : side(near,q);
                half=(a+b)*(.5f*width/std::max(.5f,1+dot(a,b)));
            }
            const auto k=g.vertex(c-half,nrm,{t*reach,0},m);
            g.vertex(c+half,nrm,{t*reach,1},m);
            if (i) {g.face(before,k,before+1); g.face(before+1,k,k+1);}
            before=k;
        }
    }
}
template<class P>
void outline(Geo g,const P& p,bool flip,V2 a,V2 b,float width=.022f,Mat m=Ink,float lift=.010f) {
    groove(g,p,flip,{a,{b.x,a.y},b,{a.x,b.y},a},width,m,lift);
}
template<class P>
void seam(Geo g,const P& p,bool flip,V2 from,V2 to,float width=.035f,Mat m=Ink,float lift=.022f) {
    groove(g,p,flip,{from,to},width,m,lift);
}
template<class P>
void hatch(Geo g,const P& p,bool flip,V2 a,V2 b,float width=.035f) {
    outline(g,p,flip,a,b,width,Ink,.022f);
}
// Flush fasteners along a line, one small raised head each.
template<class P>
void rivets(Geo g,const P& p,bool flip,V2 from,V2 to,int count,float radius,Mat m,float lift=.004f) {
    for (int i=0;i<count;++i) {
        const V2 q=lerp(from,to,(i+.5f)/count);
        const V3 n=facing(p,q.x,q.y,flip),x=unit(cross(n,V3{.3f,.5f,.81f})),y=cross(n,x),c=p(q.x,q.y);
        const V3 a=c+x*radius,b=c+y*radius,d=c-x*radius,e=c-y*radius,top=c+n*(lift+.35f*radius);
        for (auto [s,t] : {std::pair{a,b},{b,d},{d,e},{e,a}}) g.tri(s+n*lift,t+n*lift,top,m);
    }
}

// Rounded pane sized in metres, its long axis up the skin.
template<class P>
void pane(Geo g,const P& p,bool flip,V2 at,V2 half,Mat m,int sides,float lift=.02f) {
    const V3 n=facing(p,at.x,at.y,flip),x=unit(p(at.x+.004f,at.y)-p(at.x-.004f,at.y)),y=cross(n,x);
    const V3 center=p(at.x,at.y)+n*lift;
    const auto base=std::uint32_t(g.mesh.vertices.size());
    for (int i=0;i<sides;++i) {
        const V2 d=dir(Tau*(i+.5f)/sides);
        const float square=std::pow(std::pow(std::abs(d.x),4.f)+std::pow(std::abs(d.y),4.f),-.25f);
        g.vertex(center+x*(d.x*square*half.x)+y*(d.y*square*half.y),n,{.5f+.5f*d.x,.5f-.5f*d.y},m);
        if (i>1) g.face(base,base+i-1,base+i);
    }
}

// Lettering bends around the hull. The first character sits at the reader's left.
template<class P>
void script(Geo g,const P& p,bool flip,V2 at,V2 along,V2 rise,std::string_view text,Mat m,int bands=4,float lift=.022f) {
    m.surface=Surface::Letters;
    for (std::size_t i=0;i<text.size();++i) {
        const int code=text[i];
        if (code==' ') continue;
        const V2 left=at+along*(float(i)-.5f*text.size()),right=left+along;
        for (int j=0;j<bands;++j) {
            const V2 lo=rise*(float(j)/bands-.5f),hi=rise*(float(j+1)/bands-.5f);
            const auto point=[&](V2 q){return p(q.x,q.y)+facing(p,q.x,q.y,flip)*lift;};
            const float u=(code%16)/16.f,v=(code/16+1)/8.f;
            g.panel(point(left+hi),point(right+hi),point(right+lo),point(left+lo),m,
                    {u,v-float(j+1)/bands/8},{u+1/16.f,v-float(j+1)/bands/8},{u+1/16.f,v-float(j)/bands/8},{u,v-float(j)/bands/8});
        }
    }
}

// Surface of revolution along +X. Profile returns station and radius.
template<class P>
void lathe(Geo g,Mat m,int steps,int sides,const P& profile,bool inside=false) {
    skin(g,m,steps,sides,[&](float u,float v) {
        const V2 q=profile(u);
        return V3{q.x,q.y*std::sin(Tau*v),q.y*std::cos(Tau*v)};
    },inside);
}

// Upper (+1) or lower (-1) side of a section, from the leading edge at w=0 to the trailing edge at w=1.
inline V3 airfoil(V3 lead,float chord,float depth,V2 span,float w,float side,float share=.5f) {
    const float c=1-std::cos(.5f*Pi*sat(w));
    const float t=5*(.2969f*std::sqrt(c)-c*(.126f+c*(.3516f-c*(.2843f-.1036f*c))));
    const float h=side*2*t*depth*(side>0 ? share : 1-share);
    return lead+V3{-chord*c,-h*span.y,h*span.x};
}

template<class W>
void wing(Geo g,const W& w,int nu,int nv,Mat top,Mat under,float from=0,float to=1) {
    skin(g,top,nu,nv,[&](float u,float v){return w(lerp(from,to,u),v,1.f);});
    skin(g,under,nu,nv,[&](float u,float v){return w(lerp(from,to,u),v,-1.f);},true);
}

// Straight tapered surface between two sections, for tails, pylons and stub wings.
struct Fin {
    V3 root,tip; // Leading edges.
    float rootChord,tipChord,rootDepth,tipDepth;
    V3 operator()(float u,float v,float side) const {
        const V3 span=unit(tip-root);
        const V2 across=unit(V2{span.y,span.z});
        return airfoil(lerp(root,tip,u),lerp(rootChord,tipChord,u),lerp(rootDepth,tipDepth,u),across,v,side);
    }
};
inline void fin(Geo g,const Fin& f,int detail,Mat outer,Mat inner,int spans=1) {
    // On an upright fin the upper side of the section is the inboard one.
    wing(g,f,detail==0 ? std::max(2,spans) : spans,detail==0 ? 12 : detail==1 ? 6 : 2,inner,outer);
    if (detail==2) return;
    // Close the tip with a shallow rounded cap.
    const int n=detail ? 6 : 12;
    const V3 out=unit(f.tip-f.root)*(.35f*f.tipDepth);
    for (int i=0;i<n;++i) {
        const float a=float(i)/n,b=float(i+1)/n;
        const V3 ridgeA=(f(1,a,1)+f(1,a,-1))*.5f+out,ridgeB=(f(1,b,1)+f(1,b,-1))*.5f+out;
        g.quad(f(1,a,1),ridgeA,ridgeB,f(1,b,1),inner);
        g.quad(f(1,b,-1),ridgeB,ridgeA,f(1,a,-1),outer);
    }
}

struct Pod {
    float length,radius,mouth; // Shell length, widest radius and inlet radius.
    int blades;
    bool spike=false; // Supersonic inlet with a centre cone.
};

// Turbofan nacelle about the local X axis, mouth forward at x=0.
inline void nacelle(Geo g,const Pod& p,RGB trim,int detail,Mat shell) {
    const int sides=detail==0 ? 32 : detail==1 ? 14 : 8;
    const float r=p.radius,m=p.mouth,L=p.length,exit=p.spike ? .82f*r : .74f*r;
    const float throat=.93f*m,fanAt=p.spike ? .30f*L : .13f*L;
    lathe(g,shell,detail==0 ? 12 : detail==1 ? 5 : 3,sides,[&](float u) {
        const float x=u*u*(1.6f-.6f*u);
        return V2{-L*x,section(x,{{0,m+.035f*r},{.03f,m+.12f*r},{.12f,lerp(m,r,.72f)},{.34f,r},{.6f,.985f*r},{1,exit}})};
    },true);
    // Polished lip, rolled into the intake.
    if (detail<2) lathe(g,Pale,detail==0 ? 6 : 2,sides,[&](float u) {
        const float a=Pi*u;
        return V2{.045f*r*std::sin(a)+.004f,m+.0175f*r+.0225f*r*std::cos(a)};
    });
    lathe(g,Dark,detail==0 ? 4 : 1,sides,[&](float u){return V2{-fanAt*u,lerp(m,throat,u)};});
    const Mat face=detail==2 ? Dark : Mat{0x0b0e12,.7f};
    const auto disc=[&](float x,float radius,Mat mat,bool aft) {
        g.cone({x,0,0},{x+(aft ? -.001f : .001f),0,0},radius,radius,mat,sides);
    };
    disc(-fanAt,throat,face,false);
    if (detail<2) {
        const int blades=detail==0 ? p.blades : p.blades/2;
        for (int i=0;i<blades;++i) {
            const V2 a=dir(Tau*i/blades),b=dir(Tau*(i+.62f)/blades),c=dir(Tau*(i+.95f)/blades),d=dir(Tau*(i+.35f)/blades);
            const float hub=.3f*throat;
            g.quad({-fanAt+.02f,a.x*hub,a.y*hub},{-fanAt+.02f,d.x*throat*.99f,d.y*throat*.99f},
                   {-fanAt+.16f*r,c.x*throat*.99f,c.y*throat*.99f},{-fanAt+.11f*r,b.x*hub,b.y*hub},
                   steel(0x56626d,.3f));
        }
        const float cone=p.spike ? fanAt+.16f*L : .34f*r;
        lathe(g,p.spike ? Pale : Dark,detail==0 ? 6 : 3,detail==0 ? 18 : 8,[&](float u) {
            return p.spike ? V2{-fanAt+cone*(1-u),.62f*throat*u+.001f}
                           : V2{-fanAt+cone*(1-u*u),.31f*throat*std::sqrt(sat(u*(2-u)))+.001f};
        },true);
        if (!p.spike) g.quad({-fanAt+.8f*cone,.10f*throat,0},{-fanAt+.3f*cone,.27f*throat,.05f*throat},
                             {-fanAt+.3f*cone,.24f*throat,.13f*throat},{-fanAt+.8f*cone,.08f*throat,.06f*throat},lit(0xdfe6ea,.35f));
    }
    // Exhaust: a recessed core with a bright ring, hidden from the front.
    lathe(g,Hot,detail==0 ? 4 : 1,sides,[&](float u){return V2{-L+.16f*L*u,exit*(1-.10f*u)};},true);
    disc(-L*.86f,.9f*exit,lit(p.spike ? 0xff9a5a : mixColor(trim,0xffffff,.2f),p.spike ? 2.6f : 1.5f),true);
    if (detail<2) {
        const float core=.58f*exit;
        lathe(g,Hot,detail==0 ? 4 : 2,detail==0 ? 24 : 10,[&](float u){return V2{-L*(.87f+.17f*u),core*(1-.28f*u)};},true);
        lathe(g,Dark,2,detail==0 ? 24 : 10,[&](float u){return V2{-L*(1.04f-.05f*u),core*(.72f-.08f*u)};},true);
        lathe(g,Alloy,detail==0 ? 5 : 2,detail==0 ? 18 : 8,[&](float u){return V2{-L*(1.f+.13f*u),core*.55f*(1-u*u)+.002f};},true);
        // Lit trim ring and the split line of the cowl.
        for (auto [x,w,mat] : {std::tuple{.055f,.05f,lit(trim,1.1f)},{.42f,.04f,Ink},{.72f,.04f,Ink}}) {
            const float s=x;
            const auto rim=[&](float q){return section(q,{{0,m+.035f*r},{.03f,m+.12f*r},{.12f,lerp(m,r,.72f)},{.34f,r},{.6f,.985f*r},{1,exit}})+.014f;};
            lathe(g,mat,1,sides,[&](float u){const float q=s+u*w/L;return V2{-L*q,rim(q)};},true);
        }
    }
}

// Tire and hub around the local Y axis.
inline void tire(Geo g,V3 at,float radius,float width,int detail) {
    const int sides=detail==0 ? 22 : 10;
    Geo w=g.local(Frame{at,{0,1,0},{-1,0,0},Up});
    if (detail==2) {
        w.tube({-.42f*width,0,0},{.42f*width,0,0},radius,rubber(),8);
        w.tube({-.44f*width,0,0},{.44f*width,0,0},.5f*radius,Alloy,6);
        return;
    }
    lathe(w,rubber(),1,sides,[&](float u){return V2{.68f*(u-.5f)*width,radius};});
    for (float s : {-1.f,1.f}) {
        lathe(w,rubber(),1,sides,[&](float u){return V2{s*(.34f+.16f*u)*width,(1-.20f*u)*radius};},s<0);
        lathe(w,rubber(0x24282d),1,sides,[&](float u){return V2{s*(.5f-.04f*u)*width,(.80f-.25f*u)*radius};},s<0);
        const int spokes=detail==0 ? 14 : 6; // The dish starts under the rubber, then a flat hub.
        lathe(w,Alloy,1,spokes,[&](float u){return V2{s*(.435f-.075f*u)*width,(.64f-.44f*u)*radius};},s<0);
        lathe(w,Alloy,1,spokes,[&](float u){return V2{s*(.36f+.02f*u)*width,.2f*(1-u)*radius};},s<0);
    }
}

// One leg, its pivot at the origin and the paving at z=-drop.
inline void leg(Geo g,float drop,float radius,int axles,float pitch,float gauge,int detail,RGB lamp=0) {
    const float hub=-drop+radius;
    const float bore=.17f*radius+.05f;
    if (detail==2) {
        g.tube({0,0,.25f},{0,0,hub},bore*1.2f,Alloy,4,false);
        g.box({0,0,hub},{pitch*(axles-1)+1.7f*radius,gauge+.5f*radius,1.6f*radius},rubber());
        return;
    }
    g.tube({0,0,.25f},{0,0,.52f*hub},bore*1.35f,Pale,detail==0 ? 16 : 8);
    g.tube({0,0,.5f*hub},{0,0,hub},bore,Alloy,detail==0 ? 14 : 6);
    if (axles>1) g.beam({.5f*pitch*(axles-1)+.12f,0,hub},{-.5f*pitch*(axles-1)-.12f,0,hub},.24f,.28f,Pale);
    for (int i=0;i<axles;++i) {
        const float x=pitch*(.5f*(axles-1)-i);
        g.tube({x,-.5f*gauge-.1f,hub},{x,.5f*gauge+.1f,hub},.09f,Alloy,8);
        for (float s : {-1.f,1.f}) tire(g,{x,s*.5f*gauge,hub},radius,.62f*radius,detail);
    }
    if (detail) return;
    g.beam({.95f,0,.1f},{.08f,0,.56f*hub},.13f,.13f,Pale);
    g.beam({-.42f,0,.68f*hub},{-.05f,0,.5f*hub},.2f,.06f,Pale);
    g.beam({-.42f,0,.68f*hub},{-.05f,0,.94f*hub},.2f,.06f,Pale);
    g.tube({.13f,.1f,.1f},{.1f,.1f,.9f*hub},.018f,rubber(),5,false);
    g.tube({.13f,-.1f,.1f},{.1f,-.1f,.9f*hub},.018f,rubber(),5,false);
    if (lamp) for (float s : {-1.f,1.f}) {
        g.cone({.16f,s*.2f,.42f*hub},{.32f,s*.2f,.42f*hub},.07f,.13f,Dark,12);
        g.cone({.32f,s*.2f,.42f*hub},{.325f,s*.2f,.42f*hub},.115f,.115f,lit(lamp,3.f),12);
    }
}

// ---- Hulls by station. x runs forward along the body, v around its right side from the crown (0) to the keel (1).
struct Ring {float half,top,mid,low,square=2;}; // Half width, then heights of the crown, the widest line and the keel.
template<class S>
auto loft(S ring) {
    return [=](float x,float v) {
        const Ring r=ring(x);
        const V2 d=dir(Pi*v);
        const float fold=2/r.square,rise=std::pow(std::abs(d.x),fold);
        return V3{x,v<=0 || v>=1 ? 0.f : r.half*std::pow(std::abs(d.y),fold),r.mid+(d.x>0 ? (r.top-r.mid)*rise : (r.low-r.mid)*rise)};
    };
}
// The v at which such a hull passes a height.
inline float girth(const Ring& r,float z) {
    const float h=z>r.mid ? (z-r.mid)/std::max(1e-4f,r.top-r.mid) : (z-r.mid)/std::max(1e-4f,r.mid-r.low);
    return std::acos(clamp(std::copysign(std::pow(std::min(1.f,std::abs(h)),.5f*r.square),h),-1,1))/Pi;
}
// Height of the upper skin of a body off its middle.
inline float deck(const Ring& r,float y) {return r.mid+(r.top-r.mid)*std::pow(std::max(0.f,1-std::pow(sat(std::abs(y)/r.half),r.square)),1/r.square);}
// Half width of a body at a height.
inline float flank(const Ring& r,float z) {
    const float t=z>r.mid ? (z-r.mid)/(r.top-r.mid) : (r.mid-z)/(r.mid-r.low);
    return t>=1 ? 0.f : r.half*std::pow(1-std::pow(t,r.square),1/r.square);
}
// Cells between cuts across a skin and lines along it, all with clean edges. line(j,x) gives the v of a line.
// pick(i,j) names the material of a cell, null leaves an opening.
template<class P,class L,class M>
void plates(Geo g,const P& p,std::span<const float> cuts,int lines,const L& line,float stepX,int around,const M& pick,bool inside=false) {
    const auto steps=[&](std::size_t i,int j) {
        float share=0;
        for (float x : {cuts[i-1],.5f*(cuts[i-1]+cuts[i]),cuts[i]}) share=std::max(share,line(j+1,x)-line(j,x));
        return std::max(1,int(std::ceil(share*around-.01f)));
    };
    for (std::size_t i=1;i<cuts.size();++i) for (int j=0;j<lines;++j) {
        const float a=cuts[i-1],b=cuts[i];
        const Mat* m=pick(int(i)-1,j);
        if (!m) continue;
        const std::size_t base=g.mesh.vertices.size();
        const int nu=std::max(1,int(std::ceil((b-a)/stepX))),nv=steps(i,j);
        const auto at=[&](float x,float v){return p(x,v>=1 ? line(j+1,x) : lerp(line(j,x),line(j+1,x),v));};
        skin(g,*m,nu,nv,[&](float u,float v){return at(lerp(a,b,u),v);},inside);
        for (bool far : {false,true}) { // An edge uses the points of a coarser neighbour, so no gap opens between them.
            const int n=std::min(nv,far ? (i+1<cuts.size() ? steps(i+1,j) : nv) : i>1 ? steps(i-1,j) : nv);
            for (int k=0;k<=nv;++k) g.mesh.vertices[base+std::size_t(far ? nu*(nv+1) : 0)+std::size_t(k)].p=g.frame.point(at(far ? b : a,std::round(float(k)*n/nv)/n));
        }
    }
}

// ---- Wings with real hinges. w(u,v,side) is any wing surface, its span station u growing to starboard or upward.
inline float chordwise(float share) {return std::acos(1-share)*2/Pi;} // The v of a share of the chord.

// Hinges lie at a share of the chord, one number or a function of the station.
template<class H>
float hingeShare(const H& hinge,float s) {
    if constexpr (std::is_invocable_v<H,float>) return hinge(s);
    else return hinge;
}

// The fixed part between two stations, cut off at a hinge and closed there. A hinge of 1 is a whole wing.
template<class W,class H>
void panelled(Geo g,const W& w,float from,float to,const H& hinge,int nu,int nv,Mat top,Mat under,Mat cove=Dark) {
    const bool whole=hingeShare(hinge,.5f*(from+to))>=1;
    const auto cut=[&](float s){return whole ? 1.f : chordwise(hingeShare(hinge,s));};
    skin(g,top,nu,nv,[&](float u,float v){const float s=lerp(from,to,u); return w(s,v*cut(s),1.f);});
    skin(g,under,nu,nv,[&](float u,float v){const float s=lerp(from,to,u); return w(s,v*cut(s),-1.f);},true);
    if (whole) return;
    skin(g,cove,nu,1,[&](float u,float v){const float s=lerp(from,to,u); return lerp(w(s,cut(s),1.f),w(s,cut(s),-1.f),v);});
    for (int end=0;end<2;++end) skin(g,cove,2,1,[&](float u,float v) { // The walls of the notch.
        const float s=end ? to : from,c=lerp(cut(s),1.f,u);
        return lerp(w(s,c,1.f),w(s,c,-1.f),v);
    },end==0);
}
// The surface that fills such a notch. It turns about the axis of its rounded leading face, so it stays clear of the wing.
template<class W,class H>
Geo control(Aircraft& plane,const W& w,float from,float to,const H& hinge,Travel travel,int nu,int nv,Mat top,Mat under,float play=.012f) {
    const auto cut=[&](float s){return chordwise(hingeShare(hinge,s));};
    const auto middle=[&](float s,float c){return (w(s,c,1.f)+w(s,c,-1.f))*.5f;};
    const float slack=play/len(middle(to,cut(to))-middle(from,cut(from)))*(to-from),a=from+slack,b=to-slack;
    const auto nose=[&](float s) { // The share of the chord where the surface begins, behind its own rounded face.
        const float chord=len(middle(s,0)-middle(s,1)),thick=len(w(s,cut(s),1.f)-w(s,cut(s),-1.f));
        return chordwise(std::min(.97f,hingeShare(hinge,s)+(.5f*thick+play)/chord));
    };
    const V3 p=middle(a,nose(a)),q=middle(b,nose(b));
    V3 axis=unit(q-p);
    if (std::abs(axis.z)>std::abs(axis.y) ? axis.z>0 : axis.y<0) axis=-axis;
    Geo g=movingPart(plane,p,axis,travel);
    const auto at=[&](float s,float v,float side){const float n=nose(s); return w(s,lerp(n,1.f,v),side);};
    skin(g,top,nu,nv,[&](float u,float v){return at(lerp(a,b,u),v,1.f);});
    skin(g,under,nu,nv,[&](float u,float v){return at(lerp(a,b,u),v,-1.f);},true);
    skin(g,under,nu,nv>3 ? 6 : 2,[&](float u,float v) {
        const float s=lerp(a,b,u);
        const V3 hi=at(s,0,1),lo=at(s,0,-1),c=(hi+lo)*.5f,half=(hi-lo)*.5f;
        return c+half*std::cos(Pi*v)+V3{len(half)*std::sin(Pi*v),0,0};
    },true);
    for (int end=0;end<2;++end) skin(g,under,nv,1,[&](float u,float v) {
        const float s=end ? b : a;
        return lerp(at(s,u,1.f),at(s,u,-1.f),v);
    },end==1);
    return g;
}
// A door over a wheel bay. Draw it closed: it hangs open by this angle about its hinge while the gear is down.
inline Geo bayDoor(Aircraft& plane,V3 pivot,V3 axis,float open) {
    axis=unit(axis);
    const Geo g=movingPart(plane,pivot,axis,{.gear=-open});
    const auto turned=[&](V3 v){return v*std::cos(open)+cross(axis,v)*std::sin(open)+axis*(dot(axis,v)*(1-std::cos(open)));};
    const Frame about{pivot,turned({1,0,0}),turned({0,1,0}),turned(Up)};
    return g.local(about).local(-pivot);
}
// A flat bay door. Closed, it spans from its hinge line along x by "across"; it hangs down by this angle with the gear.
inline void shutter(Aircraft& plane,V3 hinge,V3 along,V3 across,float open,Mat outer,Mat inner,float thick=.02f) {
    const bool port=across.y>0; // Hinged on the side of the smaller y.
    Geo g=bayDoor(plane,hinge,along*(port ? -1.f : 1.f),open);
    const std::array<V3,4> c{hinge,hinge+along,hinge+along+across,hinge+across};
    const V3 h=Up*thick;
    const auto face=[&](V3 p,V3 q,V3 r,V3 t,Mat m){port ? g.quad(t,r,q,p,m) : g.quad(p,q,r,t,m);};
    face(c[0],c[1],c[2],c[3],outer);
    face(c[3]+h,c[2]+h,c[1]+h,c[0]+h,inner);
    for (std::size_t i=0;i<4;++i) face(c[(i+1)%4],c[i],c[i]+h,c[(i+1)%4]+h,outer);
}
// The inside of a wheel bay on or beside the centre line, open at the bottom. low and high are its corners.
inline void well(Geo g,V3 low,V3 high,Mat m,int detail) {
    const V3 a{low.x,low.y,high.z},b{low.x,high.y,high.z},c{high.x,high.y,high.z},d{high.x,low.y,high.z},h=Up*(high.z-low.z);
    g.quad(a,b,c,d,m);
    g.quad(a-h,b-h,b,a,m); g.quad(c-h,d-h,d,c,m); g.quad(b-h,c-h,c,b,m);
    if (low.y!=0) g.quad(d-h,a-h,a,d,m);
    if (detail) return;
    for (int i=1;i<4;++i) g.box({lerp(low.x,high.x,i*.25f),.5f*(low.y+high.y),high.z-.02f},{.05f,high.y-low.y,.04f},Pale);
}
// A flat convex patch of paint on a skin, its corners in the skin's own coordinates.
template<class P>
void decal(Geo g,const P& p,bool flip,std::initializer_list<V2> corners,Mat m,float lift=.012f) {
    const auto at=[&](V2 q){return p(q.x,q.y)+facing(p,q.x,q.y,flip)*lift;};
    const V2 first=*corners.begin();
    const V3 n=facing(p,first.x,first.y,flip);
    for (auto q=corners.begin()+2;q<corners.end();++q) {
        const V3 a=at(first),b=at(q[-1]),c=at(*q);
        if (dot(cross(b-a,c-a),n)>0) g.tri(a,b,c,m); else g.tri(a,c,b,m);
    }
}
// A plate that stands off a skin, closed all round.
template<class P>
void slab(Geo g,Mat m,const P& p,bool flip,V2 from,V2 to,int nu,int nv,float height) {
    overlay(g,m,p,flip,from,to,nu,nv,height);
    const auto at=[&](V2 q,float h){return p(q.x,q.y)+facing(p,q.x,q.y,flip)*h;};
    const std::array<V2,4> rim{from,V2{to.x,from.y},to,V2{from.x,to.y}};
    const bool turn=flip!=((to.x<from.x)!=(to.y<from.y));
    for (std::size_t i=0;i<4;++i) {
        const V2 a=rim[i],b=rim[(i+1)%4];
        const int n=i%2 ? nv : nu;
        skin(g,m,n,1,[&](float u,float v){return at(lerp(a,b,u),height*v-.004f*(1-v));},turn);
    }
}
// Canopy over a loft: a clear bubble that springs from the line sill(x) on its skin and reaches top(x) on the centre line.
// Where the sill runs together at the ends the top has to meet the crown. Bows are the places of its frames.
template<class P,class L,class H>
void bubble(Geo g,const P& body,const L& sill,const H& top,float aft,float fore,std::initializer_list<float> bows,Mat view,Mat frame,int detail,float square=2.2f) {
    const auto shell=[&](float x,float v,float out) {
        const V3 s=body(x,sill(x));
        return loft([&](float){return Ring{std::max(.001f,s.y+out),std::max(top(x),s.z+.004f)+out,s.z-.004f,s.z-.1f,square};})(x,.5f*v);
    };
    const auto dome=[&](float x,float v){return shell(x,v,.006f);};
    const auto lining=[&](float x,float v){return shell(x,v,-.006f);}; // The frame has an inside as well.
    std::vector<float> cuts{aft,aft+.05f};
    for (float x : bows) {cuts.push_back(x-.02f); cuts.push_back(x+.02f);}
    cuts.push_back(fore-.05f); cuts.push_back(fore);
    plates(g,dome,cuts,2,[](int j,float){return j==0 ? 0.f : j==1 ? .90f : 1.f;},detail==0 ? .09f : detail==1 ? .25f : .8f,detail==0 ? 16 : detail==1 ? 7 : 3,
           [&](int i,int j){return j==1 || i%2==0 ? &frame : &view;});
    if (!detail) plates(g,lining,cuts,2,[](int j,float){return j==0 ? 0.f : j==1 ? .90f : 1.f;},.09f,16,
                        [&](int i,int j)->const Mat* {return j==1 || i%2==0 ? &frame : nullptr;},true);
}
// The well below it, from the same sill down to a floor.
template<class P,class L>
void tub(Geo g,const P& body,const L& sill,float aft,float fore,float floor,Mat side,Mat deck,int n) {
    const auto edge=[&](float u){const float x=lerp(aft,fore,u); return body(x,sill(x))-V3{0,.004f,.004f};};
    const auto base=[&](float u){const V3 p=edge(u); return V3{p.x,.94f*p.y,std::min(p.z-.004f,floor)};};
    skin(g,side,n,2,[&](float u,float v){return lerp(edge(u),base(u),v);},true);
    skin(g,deck,n,1,[&](float u,float v){const V3 p=base(u); return V3{p.x,p.y*v,p.z};});
}
// Rounds off the open end of a wing at station u, bulging outward by reach.
template<class W>
void wingtip(Geo g,const W& w,float u,V3 reach,int n,Mat m) {
    skin(g,m,n,n>4 ? 6 : 2,[&](float c,float t) {
        const V3 a=w(u,c,1.f),b=w(u,c,-1.f),mid=(a+b)*.5f;
        return mid+(a-mid)*std::cos(Pi*t)+reach*(std::sin(Pi*t)*std::sqrt(std::max(0.f,std::sin(Pi*std::sqrt(c)))));
    },dot(cross(w(u,.5f,1.f)-w(u,.4f,1.f),w(u,.5f,-1.f)-w(u,.5f,1.f)),reach)<0);
}
// A pipe along a path, its two radii across and up.
template<class P,class R>
void hose(Geo g,Mat m,int along,int sides,const P& path,const R& radius,bool inside=false) {
    skin(g,m,along,sides,[&](float u,float v) {
        const float t=std::min(u,.996f);
        const V3 d=unit(path(t+.004f)-path(t)),y=unit(cross(Up,d),V3{0,1,0}),z=cross(d,y);
        const V2 r=radius(u),a=dir(Tau*v);
        return path(u)+y*(r.x*a.x)+z*(r.y*a.y);
    },!inside);
}
// A streamlined strut between two points, its chord along X.
inline void faired(Geo g,V3 a,V3 b,float chord,float thick,Mat m,int sides=12) {
    const V3 along=unit(b-a),fore=unit(V3{1,0,0}-along*along.x),side=cross(along,fore);
    skin(g,m,1,sides,[&](float u,float v) {
        const V2 d=dir(Tau*v);
        return lerp(a,b,u)+fore*(.5f*chord*(d.x>0 ? .7f*d.x : 1.3f*d.x))+side*(.5f*thick*d.y);
    },true);
    if (sides>=12) for (int i=0;i<sides;++i) { // Closed ends.
        const auto rim=[&](int k){const V2 d=dir(Tau*k/sides); return fore*(.5f*chord*(d.x>0 ? .7f*d.x : 1.3f*d.x))+side*(.5f*thick*d.y);};
        g.tri(b,b+rim(i),b+rim(i+1),m); g.tri(a,a+rim(i+1),a+rim(i),m);
    }
}
// A seat for cabins and cockpits, its cushion centred at the origin and facing +X.
inline void chair(Geo g,float width,Mat cushion,Mat frame,int detail) {
    g.box({0,0,-.16f},{.40f,.72f*width,.2f},frame);
    if (detail) {g.box({0,0,0},{.5f,width,.14f},cushion); g.beam({-.24f,0,0},{-.40f,0,.72f},width,.12f,cushion); return;}
    const auto pad=[&](V3 at,V3 along,V3 up,float length,float half,float depth,Mat m) {
        Geo p=g.local({at,along,{0,1,0},up});
        for (float s : {-1.f,1.f}) skin(p,m,8,8,[&](float u,float v) {
            const auto round=[](float t){t=2*t-1; return std::copysign(std::pow(std::abs(std::sin(.5f*Pi*t)),.7f),t);};
            const float x=round(u),y=round(v);
            return V3{.5f*length*x,half*y,s*depth*std::pow(std::max(0.f,(1-std::pow(std::abs(x),6.f))*(1-std::pow(std::abs(y),6.f))),.4f)};
        },s<0);
    };
    const V3 lean=unit(V3{-.2f,0,1}),front=cross({0,1,0},lean);
    pad({.02f,0,0},{1,0,0},Up,.5f,.5f*width,.075f,cushion);
    pad({-.30f,0,.36f},lean,-front,.66f,.5f*width,.07f,cushion);
    pad({-.385f,0,.80f},lean,-front,.2f,.3f*width,.05f,cushion);
    for (float s : {-1.f,1.f}) {
        g.beam({-.26f,s*.54f*width,.21f},{.12f,s*.54f*width,.20f},.05f,.045f,frame);
        g.tube({-.02f,s*.5f*width,.19f},{-.05f,s*.42f*width,-.12f},.014f,frame,6);
    }
}

} // namespace night::airwork

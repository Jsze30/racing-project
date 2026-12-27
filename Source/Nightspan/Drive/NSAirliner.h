#pragma once
#include "NSAirwork.h"

// What only the big aircraft need on top of NSAirwork.h: glazing with corners, flaps that slide back, turbofans and bogies.
namespace night::airwork {

// Turns the pointed end of a profile into a round one over this length.
inline float blunt(float distance,float reach) {
    const float t=1-sat(distance/reach);
    return std::sqrt(std::max(0.f,1-t*t));
}
// Stations from the tail to the nose, closer together toward both ends. The marks are always among them.
inline std::vector<float> stations(float rear,float front,int count,float tail,float nose,std::initializer_list<float> marks={}) {
    std::vector<float> out;
    const float gap=.35f*(front-rear)/count;
    for (int i=0;i<=count;++i) {
        const float u=float(i)/count,t=u<.5f ? 2*u : 2-2*u,d=.5f*(front-rear)*lerp(t,t*t,u<.5f ? tail : nose);
        const float x=u<.5f ? rear+d : front-d;
        if (i>0 && i<count && std::any_of(marks.begin(),marks.end(),[&](float m){return std::abs(m-x)<std::min(gap,.6f*d);})) continue;
        out.push_back(x);
    }
    for (float m : marks) if (m>rear && m<front) out.push_back(m);
    std::sort(out.begin(),out.end());
    return out;
}

// A pane or a patch between four corners given as station and turn: rear top, front top, front bottom, rear bottom.
template<class P>
void patch(Geo g,const P& p,bool left,const std::array<V2,4>& c,Mat m,int nu,int nv,float lift) {
    skin(g,m,nu,nv,[&](float u,float v) {
        const V2 q=lerp(lerp(c[0],c[1],u),lerp(c[3],c[2],u),v);
        V3 at=p(q.x,q.y)+facing(p,q.x,q.y,false)*lift;
        if (left) at.y=-at.y;
        return at;
    },left);
}
// The same with a dark frame around it.
template<class P>
void window(Geo g,const P& p,const std::array<V2,4>& c,Mat m,int nu,int nv,float frame,float lift=.02f) {
    const V2 middle=(c[0]+c[1]+c[2]+c[3])*.25f;
    std::array<V2,4> wide=c;
    for (V2& q : wide) {
        const V3 a=p(q.x,q.y),b=p(middle.x,middle.y);
        q=middle+(q-middle)*(1+1.41f*frame/std::max(.05f,len(a-b)));
    }
    patch(g,p,false,wide,Ink,nu,nv,.5f*lift);
    patch(g,p,false,c,m,nu,nv,lift);
}

// The shift from the hinge of a part to a pivot, so that it slides by this much, forward and up, while it droops by the angle.
inline V3 slide(V2 by,float angle) {
    const float k=.5f/std::tan(.5f*angle);
    return {.5f*by.x-k*by.y,0,.5f*by.y+k*by.x};
}

// Moves the axis of the last part, which stays where it is.
inline void repivot(Aircraft& plane,V3 away) {
    auto& part=plane.parts.back();
    part.pivot+=away;
    for (auto& v : part.mesh.vertices) v.p-=away;
}
// The same wing up to a share of its chord, for the pieces of a slotted flap.
template<class W>
auto clipped(const W& w,float share) {
    return [&w,share](float u,float v,float side) {return w(u,chordwise(share*(1-std::cos(.5f*Pi*sat(v)))),side);};
}

// A leaf that lies in the skin with the gear up and hangs open with it down. P runs forward in u and away from the hinge in v.
template<class P>
void bayLeaf(Aircraft& plane,const P& p,float open,Mat outer,int nu,int nv,float thick=.06f) {
    const V3 a=p(0.f,0.f),b=p(1.f,0.f);
    Geo g=bayDoor(plane,(a+b)*.5f,b-a,open);
    const auto inner=[&](float u,float v){return p(u,v)-facing(p,clamp(u,.01f,.99f),clamp(v,.01f,.99f),false)*thick;};
    skin(g,outer,nu,nv,p);
    skin(g,Mat{0x8d979c,.5f,.2f},nu,nv,inner,true);
    for (float end : {0.f,1.f}) {
        skin(g,Dark,nu,1,[&](float u,float t){return lerp(p(u,end),inner(u,end),t);},end==0);
        skin(g,Dark,nv,1,[&](float v,float t){return lerp(p(end,v),inner(end,v),t);},end==1);
    }
}
// The walls and roof of the bay above such a leaf. They follow the rim of the opening, so there is no gap to see through.
// Half a bay that ends on the centre line has no wall there.
template<class P>
void bay(Geo g,const P& p,float roof,bool half=false) {
    const Mat wall{0x4b545a,.7f,.1f};
    const auto over=[&](V3 q){return V3{q.x,q.y,roof};};
    const auto side=[&](V2 a,V2 b) {
        const auto rim=[&](float t){const V2 q=lerp(a,b,t); return p(q.x,q.y);};
        skin(g,wall,4,1,[&](float u,float v){const V3 q=rim(u); return lerp(q,over(q),v);});
        const V3 in=unit(cross(over(rim(0))-rim(0),rim(1)-rim(0)))*-.05f;
        const int ribs=std::max(1,int(len(rim(1)-rim(0))/.6f));
        for (int k=1;k<ribs;++k) {const V3 foot=rim(float(k)/ribs)+in; g.beam(foot+Up*.03f,over(foot),.10f,.05f,Dark);}
    };
    side({0,0},{1,0}); side({1,0},{1,1}); side({0,1},{0,0});
    if (!half) side({1,1},{0,1});
    g.quad(over(p(0.f,0.f)),over(p(1.f,0.f)),over(p(1.f,1.f)),over(p(0.f,1.f)),{0x343b40,.75f,.1f});
}
// A panel of a wing with a wheel bay open below: from "in" to "out" along the span, from fore(u) to aft(u) along the chord.
template<class W,class H,class F,class A>
void bayed(Geo g,const W& w,float from,float to,const H& hinge,float in,float out,const F& fore,const A& aft,int nu,int nv,Mat top,Mat under) {
    const auto cut=[&](float s){return chordwise(hingeShare(hinge,s));};
    skin(g,top,nu,nv,[&](float u,float v){const float s=lerp(from,to,u); return w(s,v*cut(s),1.f);});
    std::vector<float> cuts{from};
    for (float s : {in,out,to}) if (s>cuts.back()+.01f) cuts.push_back(s);
    plates(g,[&](float s,float v){return w(s,v,-1.f);},cuts,3,[&](int j,float s){return j==0 ? 0.f : j==1 ? fore(s) : j==2 ? aft(s) : cut(s);},(to-from)/nu,nv,[&](int i,int j) {
        const float s=.5f*(cuts[std::size_t(i)]+cuts[std::size_t(i)+1]);
        return j==1 && s>in && s<out ? nullptr : &under;
    },true);
    skin(g,Dark,nu,1,[&](float u,float v){const float s=lerp(from,to,u); return lerp(w(s,cut(s),1.f),w(s,cut(s),-1.f),v);});
    for (int end=0;end<2;++end) skin(g,Dark,2,1,[&](float u,float v) {
        const float s=end ? to : from,c=lerp(cut(s),1.f,u);
        return lerp(w(s,c,1.f),w(s,c,-1.f),v);
    },end==0);
}
// Closes a lofted hull with a flat wall that looks ahead or back.
template<class P>
void bulkhead(Geo g,const P& hull,float x,bool ahead,Mat m,int n) {
    const V3 middle=(hull(x,0.f)+hull(x,1.f))*.5f;
    skin(g,m,1,n,[&](float u,float v){return lerp(middle,hull(x,v),u);},!ahead);
}
// A name on both flanks of a lofted hull, read towards the nose on the right. The height is where its middle sits.
template<class R>
void lettering(Geo g,const R& ring,float x,float z,float height,std::string_view text,Mat m,int bands,float lift=.02f) {
    const auto right=loft(ring);
    const auto left=[&](float u,float v){V3 p=right(u,v); p.y=-p.y; return p;};
    const Ring r=ring(x);
    const float turn=girth(r,z),rise=girth(r,z-.5f*height)-girth(r,z+.5f*height),pace=.66f*height;
    script(g,right,false,{x,turn},{pace,0},{0,-rise},text,m,bands,lift);
    script(g,left,true,{x,turn},{-pace,0},{0,-rise},text,m,bands,lift);
}

// A slim body with an elliptical section, for flap tracks, antennas and pods.
inline void canoe(Geo g,Mat m,V3 front,V3 rear,float half,float high,int nu,int nv,float fullness=.5f) {
    skin(g,m,nu,nv,[&](float u,float v) {
        const float t=u*u*(3-2*u),r=std::pow(sat(4*t*(1-t)),fullness);
        return lerp(front,rear,t)+V3{0,half*r*std::sin(Tau*v),high*r*std::cos(Tau*v)};
    },true);
}

// ---- Turbofan with a separate core exhaust. The lip of the intake is at the origin and the engine runs along -X.
struct Turbofan {float length,radius,throat; int blades=36; RGB spinner=0x14181c;};
inline void turbofan(Geo g,const Turbofan& e,Mat cowl,Mat lip,int detail) {
    const int sides=detail==0 ? 30 : 10;
    const float R=e.radius,L=e.length,exit=.80f*R,fan=.62f*R;
    const auto shell=[&](float t){return section(t,{{0,e.throat+.055f*R},{.05f,e.throat+.125f*R},{.16f,.965f*R},{.36f,R},{.62f,.965f*R},{1,exit}});};
    const auto lap=[&](Mat m,float a,float b,int n) {
        lathe(g,m,n,sides,[&](float u){const float t=lerp(a,b,u); return V2{-L*t,shell(t)};},true);
    };
    if (detail==2) {
        lathe(g,cowl,2,6,[&](float u){return V2{-L*u,u==.5f ? R : u<.5f ? 1.05f*e.throat : exit};},true);
        lathe(g,Dark,1,6,[&](float u){return V2{-.15f*L*u,(1.05f-1.04f*u)*e.throat};});
        lathe(g,Hot,1,6,[&](float u){return V2{-L*lerp(.98f,1.38f,u),lerp(exit,.2f*R,u)};},true);
        return;
    }
    {
        lap(lip,0,.075f,detail ? 1 : 3);
        lap(cowl,.075f,.44f,detail ? 2 : 6);
        lap(Dark,.44f,.452f,1);
        lap(cowl,.452f,1,detail ? 2 : 6);
    }
    // The lip rolls into the duct ahead of the fan.
    lathe(g,lip,detail==0 ? 8 : 2,sides,[&](float u) {
        const float a=Pi*u;
        return V2{.05f*R*std::sin(a),e.throat+.0275f*R+.0275f*R*std::cos(a)};
    });
    lathe(g,Mat{0x59626a,.45f,.4f},detail==0 ? 4 : 1,sides,[&](float u){return V2{-(fan+.16f*R)*u,lerp(e.throat,1.02f*e.throat,u)};});
    const float r=1.02f*e.throat;
    g.cone({-fan-.16f*R,0,0},{-fan-.159f*R,0,0},r,r,Mat{0x07090b,.8f},sides);
    {
        const int blades=detail==0 ? e.blades : e.blades/3;
        const int cuts=detail==0 ? 3 : 1;
        for (int i=0;i<blades;++i) {
            const float turn=Tau*i/blades;
            // Every blade twists from the hub to the tip and sweeps forward half way out.
            skin(g,steel(0x707a83,.26f),cuts,1,[&](float u,float v) {
                const float q=lerp(.30f,.992f,u),lean=.10f*std::sin(Pi*u),wide=Tau/blades*lerp(.86f,.50f,u);
                const V2 d=dir(turn+lean+(v-.5f)*wide)*(q*r);
                return V3{-fan+.03f*R*std::sin(Pi*u)-lerp(.05f,.13f,u)*R*v,d.x,d.y};
            });
        }
        lathe(g,Mat{e.spinner,.35f,.3f},detail==0 ? 8 : 3,detail==0 ? 24 : 8,[&](float u) {
            return V2{-fan+.34f*R*(1-u)-.03f*R,.315f*r*std::sqrt(sat(u*(2-u)))+.001f};
        },true);
        if (!detail) for (int i=0;i<14;++i) { // The painted curl that tells the ground crew it is turning.
            const auto curl=[&](float t,float off) {
                const float u=lerp(.18f,.92f,t),q=.317f*r*std::sqrt(u*(2-u));
                const V2 d=dir(5.f*t+off)*q;
                return V3{-fan+.34f*R*(1-u)-.03f*R+.006f,d.x,d.y};
            };
            const float a=i/14.f,b=(i+1)/14.f;
            g.quad(curl(a,0),curl(b,0),curl(b,.5f*b),curl(a,.5f*a),{0xf0f2f2,.4f});
            g.quad(curl(a,.5f*a),curl(b,.5f*b),curl(b,0),curl(a,0),{0xf0f2f2,.4f});
        }
    }
    // Bypass nozzle with real depth, then the core cowl, its nozzle and the plug.
    lathe(g,Dark,detail==0 ? 3 : 1,sides,[&](float u){return V2{-L+.22f*L*u,exit*(.985f-.05f*u)};},true);
    g.cone({-.78f*L,0,0},{-.781f*L,0,0},.94f*exit,.94f*exit,Mat{0x0a0c0f,.8f},sides);
    const int inner=detail==0 ? 24 : 8;
    lathe(g,steel(0xa2a5a4,.33f),detail==0 ? 6 : 3,inner,[&](float u) {
        return V2{-L*lerp(.78f,1.24f,u),lerp(.68f,.455f,u*u*(1.6f-.6f*u))*R};
    },true);
    lathe(g,steel(0x6f665d,.42f),detail==0 ? 2 : 1,inner,[&](float u){return V2{-L*lerp(1.24f,1.36f,u),lerp(.455f,.40f,u)*R};},true);
    lathe(g,steel(0x3a3531,.6f),1,inner,[&](float u){return V2{-L*lerp(1.36f,1.27f,u),lerp(.395f,.36f,u)*R};},true);
    g.cone({-1.27f*L,0,0},{-1.271f*L,0,0},.37f*R,.37f*R,Mat{0x0b0908,.8f},inner);
    lathe(g,Hot,detail==0 ? 5 : 2,detail==0 ? 20 : 8,[&](float u){return V2{-L*(1.26f+.26f*u),.24f*R*(1-u*u)+.002f};},true);
}

// ---- Landing gear with several axles.
struct Truck {float drop,radius,width; int axles; float pitch,gauge; float bore=.16f; RGB lamp=0;};
// One leg from its pivot at the origin down to the paving. The braces run forward and to the inside.
inline void truck(Geo g,const Truck& t,float inside,int detail) {
    const float hub=t.radius-t.drop;
    constexpr Mat coat{0xc3cace,.38f,.25f},chrome=steel(0xe2e8ea,.12f);
    if (detail==2) {
        g.tube({0,0,.1f},{0,0,hub},t.bore,coat,5,false);
        for (float s : {-1.f,1.f}) g.box({0,.5f*s*t.gauge,hub},{t.pitch*(t.axles-1)+1.7f*t.radius,t.width,1.7f*t.radius},rubber());
        return;
    }
    const int n=detail ? 8 : 18;
    g.tube({0,0,.15f},{0,0,.56f*hub},t.bore,coat,n);
    g.tube({0,0,.54f*hub},{0,0,.60f*hub},1.16f*t.bore,Dark,n);
    g.tube({0,0,.58f*hub},{0,0,hub},.70f*t.bore,chrome,n);
    if (t.axles>1) g.beam({.5f*t.pitch*(t.axles-1)+.14f,0,hub},{-.5f*t.pitch*(t.axles-1)-.14f,0,hub},1.5f*t.bore,1.7f*t.bore,coat);
    g.tube({0,-.85f*t.gauge,0},{0,.85f*t.gauge,0},.62f*t.bore,coat,detail ? 6 : 12); // The trunnion it folds about.
    const int sides=detail ? 7 : 18;
    for (int i=0;i<t.axles;++i) {
        const float x=t.pitch*(.5f*(t.axles-1)-i);
        g.tube({x,-.5f*t.gauge,hub},{x,.5f*t.gauge,hub},.55f*t.bore,coat,detail ? 4 : 10,false);
        for (float s : {-1.f,1.f}) {
            // A tire with rounded shoulders, a dished hub and the brake pack behind it.
            Geo w=g.local(Frame{{x,.5f*s*t.gauge,hub},{0,s,0},{-s,0,0},Up});
            const float r=t.radius,h=.5f*t.width;
            const auto turn=[&](V2 a,V2 b,Mat m){lathe(w,m,1,sides,[&](float u){return lerp(a,b,u);});};
            if (detail) {
                turn({-h,.55f*r},{-.8f*h,r},rubber(0x202429)); turn({-.8f*h,r},{.8f*h,r},rubber());
                turn({.8f*h,r},{h,.62f*r},rubber(0x202429)); turn({h,.62f*r},{.6f*h,.02f},coat);
                continue;
            }
            const Mat wall=rubber(0x202429);
            turn({-.80f*h,.62f*r},{-h,.72f*r},wall); turn({-h,.72f*r},{-.93f*h,.90f*r},wall);
            turn({-.93f*h,.90f*r},{-.62f*h,r},rubber()); turn({-.62f*h,r},{.62f*h,r},rubber());
            turn({.62f*h,r},{.93f*h,.90f*r},rubber()); turn({.93f*h,.90f*r},{h,.72f*r},wall);
            turn({h,.72f*r},{.90f*h,.56f*r},wall); turn({.90f*h,.56f*r},{.55f*h,.50f*r},coat);
            turn({.56f*h,.51f*r},{.64f*h,.18f*r},coat); turn({.64f*h,.19f*r},{.88f*h,.15f*r},Alloy); turn({.88f*h,.15f*r},{.90f*h,.002f},Alloy);
            w.cone({-.9f*h,0,0},{-.55f*h,0,0},.70f*r,.70f*r,Dark,14);
            for (float groove : {-.3f,.3f}) turn({groove*h-.014f,r+.003f},{groove*h+.014f,r+.003f},rubber(0x0b0d0f));
            for (int k=0;k<6;++k) {
                const V2 d=dir(Tau*k/6)*(.36f*r);
                w.tube({.56f*h,d.x,d.y},{.66f*h,d.x,d.y},.035f*r+.01f,Dark,4);
            }
        }
    }
    g.beam({.42f*t.drop,0,.12f},{.04f,0,.42f*hub},.8f*t.bore,.8f*t.bore,coat);
    if (inside!=0) g.beam({0,-.09f*t.drop*inside-1.2f*t.bore*inside,.12f},{0,-.04f*inside,.40f*hub},.8f*t.bore,.8f*t.bore,coat);
    if (detail) return;
    const V3 knee{-.30f*t.drop,0,.74f*hub};
    g.beam(knee,{-.04f,0,.56f*hub},1.3f*t.bore,.35f*t.bore,coat);
    g.beam(knee,{-.04f,0,.95f*hub},1.3f*t.bore,.35f*t.bore,coat);
    g.tube(knee-V3{0,.9f*t.bore,0},knee+V3{0,.9f*t.bore,0},.3f*t.bore,Alloy,8);
    for (float s : {-1.f,1.f}) g.tube({t.bore+.02f,.5f*s*t.bore,.05f},{.72f*t.bore,.5f*s*t.bore,.92f*hub},.016f,rubber(),5,false);
    if (t.lamp) for (float s : {-1.f,1.f}) {
        const V3 at{t.bore,1.7f*s*t.bore,.36f*hub};
        g.cone(at,at+V3{.13f,0,0},.06f,.12f,Dark,14,false);
        g.cone(at+V3{.12f,0,0},at+V3{.125f,0,0},.112f,.112f,lit(t.lamp,3.f),14);
    }
}

} // namespace night::airwork

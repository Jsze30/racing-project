#include "NSAircraft.h"
#include "NSCoachwork.h"

namespace night {
namespace {
using skyport::Craft;

// Relative to the pavement between the main wheels. The right side mirrors to port.
// The hangar uses the same sockets for the model, the flight lights and the crew's eye.
struct Fittings {
    V3 lamp;
    std::array<V3,2> jets;
    float nozzle;
    V3 tip,tail;
    V3 eye{},main{};
    float noseRadius=0,mainRadius=0,halfWidth=0;
    RGB paint=0,burner=0;
    void (*draw)(Geo,Mat,int)=nullptr;
};
const Fittings& fittings(Craft craft) {
    static constexpr std::array<Fittings,skyport::Airframes.size()> all{{
        {{9.6f,7.6f,4.3f},{{{-12.6f,4.6f,9.5f}}},1.05f,{-14.7f,34.1f,11.4f},{-17.6f,0,5.6f}},
        {{11.f,2.2f,3.9f},{{{-19.8f,4,3.2f},{-22.1f,7.5f,3.2f}}},.62f,{-20.3f,13.5f,4.05f},{-28.1f,0,6.1f}},
        {{10.9f,.8f,1.9f},{},0,{-4.f,8.4f,5.3f},{-10.5f,0,4.3f}},
        {{4.f,5.f,8.3f},{{{-4.7f,9.4f,5.1f},{-8.8f,17.9f,4.9f}}},.95f,{-10.4f,30.1f,9.1f},{-26.9f,0,16.5f}},
        {{6,0,1.24f},{{{-5.62f,.84f,2.02f}}},.34f,{-1.39f,6.78f,1.86f},{-6.3f,0,2.1f},
            {7.16f,0,2.91f},{0,1.45f,1.22f},.30f,.44f,.61f,0x828b93,0xff8137,f22},
        {{5.42f,0,1.90f},{{{-6.10f,.73f,2.15f}}},.435f,{-1.81f,6.45f,2.45f},{-6.1f,0,2.3f},
            {6.74f,0,3.39f},{0,1.375f,1.84f},.28f,.438f,.435f,0x98a6b3,0xff692e,f15},
        {{4,0,1.02f},{{{-5.10f,0,1.80f}}},.49f,{-.49f,4.94f,1.82f},{-4.7f,0,2.7f},
            {4.92f,0,2.65f},{0,.53f,1.07f},.23f,.34f,.49f,0x788795,0xff8d43,f16},
        {{5.95f,0,1.57f},{{{-4.78f,0,1.93f}}},.49f,{-1.18f,5.33f,1.98f},{-4.8f,0,2.5f},
            {5.92f,0,2.88f},{0,1.36f,1.54f},.27f,.39f,.49f,0x707982,0xff954e,f35},
        {{5.45f,0,1.53f},{{{-6.50f,1.20f,1.96f}}},.23f,{5.65f,7.46f,2.16f},{-6.4f,0,1.95f},
            {4.90f,0,3.04f},{0,1.42f,1.43f},.29f,.38f,.74f,0xe5edf0,0xff4916,scythe},
        {{4.70f,0,1.72f},{{{-2.95f,3.20f,3.49f}}},.86f,{-5.12f,9.34f,3.96f},{-4.3f,0,2.4f},
            {3.55f,0,4.40f},{0,1.30f,1.88f},.27f,.36f,.86f,0xa2d9ed,0x35edff,nacre},
        {{3.10f,0,1.73f},{{{-6.15f,0,2.36f}}},.91f,{-3.30f,6.34f,2.34f},{-5.8f,0,3.2f},
            {1.45f,0,3.53f},{0,2.25f,1.82f},.28f,.37f,.91f,0x20232b,0x9c57ff,sundog}
    }};
    return all[std::size_t(craft)];
}

struct Livery {
    std::string_view name,registration;
    RGB hull,belly,accent;
    RGB glow; // Trim lights and engine rings.
};
constexpr std::array<Livery,LiveryCount> Liveries{{
    {"HELIX","PS-214",0xd3dce0,0x8f9ca6,0x0f6f86,0x5fe6ff},
    {"VESPER","PS-077",0x33203f,0x1d1626,0xc2405c,0xff6f8a},
    {"SALTGLASS","PS-318",0xdedad0,0x5d747a,0x1d5a58,0x8effd8},
    {"RIMEHOOK","PS-590",0xb9c3cb,0x2b3a4a,0xd8662a,0xffb066},
    {"KILN FREIGHT","PS-906",0xaeb4b6,0x353c44,0xe0932a,0xffbe5c}
}};

const Mat Ink{0x1a2026,.62f}, Dark=steel(0x20272e,.46f), Alloy=steel(0x9aa5ad,.24f), Pale=steel(0xc9d1d5,.2f);
const Mat Hot=steel(0x5f564f,.38f);
Mat enamel(RGB color) {return {color,.27f,.22f,0,Surface::Paint};}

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

template<class P>
void seam(Geo g,const P& p,bool flip,V2 from,V2 to,float width=.035f,Mat m=Ink,float lift=.022f) {
    float reach=0;
    for (int i=0;i<6;++i) {
        const V2 at=lerp(from,to,i/6.f),next=lerp(from,to,(i+1)/6.f);
        reach+=len(p(next.x,next.y)-p(at.x,at.y));
    }
    const int steps=std::max(1,int(std::ceil(reach/.85f)));
    V3 a{},wa{};
    for (int i=0;i<=steps;++i) {
        const float t=float(i)/steps;
        const V2 at=lerp(from,to,t),next=lerp(from,to,t+.01f);
        const V3 n=facing(p,at.x,at.y,flip),b=p(at.x,at.y)+n*lift;
        const V3 wb=unit(cross(n,p(next.x,next.y)-p(at.x,at.y)))*(.5f*width);
        if (i) g.quad(a-wa,b-wb,b+wb,a+wa,m);
        a=b; wa=wb;
    }
}

template<class P>
void hatch(Geo g,const P& p,bool flip,V2 a,V2 b,float width=.035f) {
    for (auto [from,to] : {std::pair{a,V2{b.x,a.y}},{V2{b.x,a.y},b},{b,V2{a.x,b.y}},{V2{a.x,b.y},a}})
        seam(g,p,flip,from,to,width);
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
V3 airfoil(V3 lead,float chord,float depth,V2 span,float w,float side,float share=.5f) {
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
void fin(Geo g,const Fin& f,int detail,Mat outer,Mat inner,int spans=1) {
    // On an upright fin the upper side of the section is the inboard one.
    wing(g,f,detail==0 ? std::max(2,spans) : spans,detail==0 ? 12 : detail==1 ? 6 : 2,inner,outer);
    if (detail==2) return;
    // Close the tip with a shallow rounded cap.
    const int n=detail ? 6 : 12;
    const V3 out=unit(f.tip-f.root)*(.35f*f.tipDepth);
    for (int i=0;i<n;++i) {
        const float a=float(i)/n,b=float(i+1)/n;
        const V3 ridgeA=(f(1,a,1)+f(1,a,-1))*.5f+out,ridgeB=(f(1,b,1)+f(1,b,-1))*.5f+out;
        g.quad(f(1,b,1),ridgeB,ridgeA,f(1,a,1),inner);
        g.quad(f(1,a,-1),ridgeA,ridgeB,f(1,b,-1),outer);
    }
}

struct Pod {
    float length,radius,mouth; // Shell length, widest radius and inlet radius.
    int blades;
    bool spike=false; // Supersonic inlet with a centre cone.
};

// Turbofan nacelle about the local X axis, mouth forward at x=0.
void nacelle(Geo g,const Pod& p,const Livery& l,int detail,Mat shell) {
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
    disc(-L*.86f,.9f*exit,lit(p.spike ? 0xff9a5a : mixColor(l.glow,0xffffff,.2f),p.spike ? 2.6f : 1.5f),true);
    if (detail<2) {
        const float core=.58f*exit;
        lathe(g,Hot,detail==0 ? 4 : 2,detail==0 ? 24 : 10,[&](float u){return V2{-L*(.87f+.17f*u),core*(1-.28f*u)};},true);
        lathe(g,Dark,2,detail==0 ? 24 : 10,[&](float u){return V2{-L*(1.04f-.05f*u),core*(.72f-.08f*u)};},true);
        lathe(g,Alloy,detail==0 ? 5 : 2,detail==0 ? 18 : 8,[&](float u){return V2{-L*(1.f+.13f*u),core*.55f*(1-u*u)+.002f};},true);
        // Lit trim ring and the split line of the cowl.
        for (auto [x,w,mat] : {std::tuple{.055f,.05f,lit(l.glow,1.1f)},{.42f,.04f,Ink},{.72f,.04f,Ink}}) {
            const float s=x;
            const auto rim=[&](float q){return section(q,{{0,m+.035f*r},{.03f,m+.12f*r},{.12f,lerp(m,r,.72f)},{.34f,r},{.6f,.985f*r},{1,exit}})+.014f;};
            lathe(g,mat,1,sides,[&](float u){const float q=s+u*w/L;return V2{-L*q,rim(q)};},true);
        }
    }
}

// Tire and hub around the local Y axis.
void tire(Geo g,V3 at,float radius,float width,int detail) {
    const int sides=detail==0 ? 22 : 10;
    Geo w=g.local(Frame{at,{0,1,0},{-1,0,0},Up});
    w.tube({-.34f*width,0,0},{.34f*width,0,0},radius,rubber(),sides,false);
    for (float s : {-1.f,1.f}) {
        w.cone({s*.34f*width,0,0},{s*.5f*width,0,0},radius,.80f*radius,rubber(),sides,false);
        w.cone({s*.5f*width,0,0},{s*.46f*width,0,0},.80f*radius,.55f*radius,rubber(0x24282d),sides,false);
        w.cone({s*.45f*width,0,0},{s*.36f*width,0,0},.56f*radius,.2f*radius,Alloy,detail==0 ? 14 : 6);
    }
}

// One leg, its pivot at the origin and the paving at z=-drop.
void leg(Geo g,float drop,float radius,int axles,float pitch,float gauge,int detail,RGB lamp=0) {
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

Aircraft::Leg strut(Craft craft,const Fittings& fit,float side) {
    const V3 pivot=side==0 ? fit.lamp : V3{fit.main.x,side*fit.main.y,fit.main.z};
    return {pivot,craft==Craft::Nacre && side!=0 ? .5f*Pi : -.5f*Pi,{}};
}

// The Falcon's main legs splay out of a narrow ventral well.
V3 wheelHub(Craft craft,float side,float r,V3 pivot) {
    return {0,craft==Craft::F16 ? side*.66f : 0,r-pivot.z};
}

// The outer brake face stays with the folding leg. The inner face carries the fork.
void wheelFace(Geo g,V3 hub,float side,float r) {
    const V3 out{0,side*r,0};
    g.cone(hub+out*.288f,hub+out*.318f,.55f*r,.47f*r,Pale,22,false);
    g.cone(hub+out*.318f,hub+out*.30f,.47f*r,.41f*r,Dark,22,false);
    g.tube(hub+out*.286f,hub+out*.30f,.415f*r,Dark,18);
    for (int i=0;i<8;++i) {
        const auto point=[&](float t,float radius) {
            const V2 p=dir(side*(i+t)*Tau/8)*(r*radius);
            return hub+out*.306f+V3{p.x,0,p.y};
        };
        g.quad(point(-.26f,.22f),point(.26f,.22f),point(.18f,.456f),point(-.18f,.456f),Alloy);
    }
    g.cone(hub+out*.31f,hub+out*.365f,.26f*r,.19f*r,Pale,12);
    g.tube(hub+out*.36f,hub+out*.38f,.11f*r,Dark,8);
}

// Single-wheel trailing strut.
void undercarriage(Aircraft& out,Craft craft,const Fittings& fit,int detail) {
    constexpr Mat strutPaint{0xb0bcc1,.42f,.22f},chrome=steel(0xdde4e5,.14f);
    for (float side:{0.f,-1.f,1.f}) {
        auto& part=out.legs.emplace_back(strut(craft,fit,side));
        const V3 pivot=part.pivot;
        Geo g{part.mesh};
        const float r=side==0 ? fit.noseRadius : fit.mainRadius;
        const V3 hub=wheelHub(craft,side,r,pivot);
        const float outer=side==0 ? -1.f : side;
        // Keep the whole shock to the inside of the tire, even on the short main legs.
        const V3 axis{0,-.62f*r*outer,0};
        const auto piston=[&](float t){return hub*t+axis;};
        tire(g,hub,r,.63f*r,detail);
        g.tube(hub-axis*.5f,piston(1),.22f*r,Alloy,12);
        g.tube(axis+Up*.16f,piston(.55f),.26f*r,strutPaint,12);
        g.tube(piston(.54f),piston(1),.176f*r,chrome,12);
        if (detail==2) continue;
        const V3 knee=piston(.64f)+V3{-.56f*r,0,0};
        g.tube(Up*.08f,axis+Up*.08f,.20f*r,Alloy,9);
        g.tube(knee,piston(.42f),.095f*r,Dark,7);
        g.tube(knee,piston(.89f),.092f*r,strutPaint,7);
        g.tube({-.41f*pivot.z,0,.08f},piston(.46f),.125f*r,strutPaint,9);
        g.tube(piston(.18f)+axis*.39f,piston(.83f)+axis*.36f,.043f*r,Dark,6);
        if (!detail) {
            wheelFace(g,hub,outer,r);
            g.tube(piston(.485f),piston(.56f),.299f*r,Dark,12);
            g.tube(piston(.72f),piston(.96f),.228f*r,strutPaint,12);
            g.tube(knee-axis*.28f,knee+axis*.28f,.125f*r,Alloy,8);
            g.tube(piston(.27f),piston(.305f),.272f*r,Dark,12,false);
        }
        if (side!=0) continue;
        g.tube(axis-Up*.22f,{.03f,0,-.22f},.052f,Dark,8);
        g.tube({.03f,0,-.22f},{.16f,0,-.22f},.104f,Dark,16);
        g.tube({.16f,0,-.22f},{.166f,0,-.22f},.089f,lit(0xfff6de,3),16);
    }
}

// A shallow exterior cockpit is part of the body. The flight deck and its live
// instruments have a separate mesh, visible only from the pilot's eye.
void flightCrew(Geo g) {
    constexpr Mat cushion{0x20262d,.81f},suit{0x424e49,.78f},webbing{0x9d936f,.72f};
    constexpr Mat helmet{0xd6dbd5,.32f,.13f},visor=glass(0x102536,.58f);
    g.beam({-.19f,0,-.61f},{-.35f,0,-.1f},.42f,.13f,cushion);
    g.box({-.36f,0,-.046f},{.15f,.33f,.25f},Dark);
    g.ellipsoid({-.063f,0,-.386f},{.15f,.218f,.263f},suit,12,7);
    g.tube({-.086f,0,-.246f},{-.09f,0,-.08f},.098f,cushion,10,false);
    for (float side : {-1.f,1.f}) {
        const V3 shoulder{-.066f,side*.18f,-.234f},elbow{.068f,side*.198f,-.468f};
        const V3 grip{.306f,side*.136f,-.376f};
        g.ellipsoid(shoulder,{.092f,.075f,.08f},suit,10,5);
        g.cone(shoulder,elbow,.075f,.058f,suit,9,false);
        g.cone(elbow,grip,.059f,.042f,suit,8,false);
        g.ellipsoid(grip,{.058f,.044f,.052f},cushion,8,4);
        g.tube(grip,grip+V3{.036f,0,-.22f},.022f,Dark,6,false);
        g.beam({-.22f,.13f*side,-.18f},{-.03f,.121f*side,-.147f},.054f,.027f,webbing);
        g.beam({-.03f,.121f*side,-.147f},{.076f,.08f*side,-.395f},.052f,.025f,webbing);
        g.tube({-.35f,.178f*side,-.18f},{-.225f,.20f*side,-.58f},.034f,Alloy,7);
    }
    Geo head=g.local({-.086f,0,.003f});
    head.ellipsoid({},{.151f,.138f,.151f},helmet,16,10);
    head.ellipsoid({.052f,0,.005f},{.119f,.145f,.085f},visor,16,7);
    head.ellipsoid({.128f,0,-.076f},{.06f,.076f,.064f},Dark,10,5);
    head.tube({.14f,0,-.108f},{.175f,.08f,-.225f},.025f,cushion,7);
    head.tube({.175f,.08f,-.225f},{.105f,.125f,-.31f},.024f,cushion,7);

    // A rolled glare shield with a cut-back outer edge follows the nose.
    const auto hood=[](float u,float v) {
        const float t=2*v-1;
        return V3{.40f+.42f*u,lerp(.30f,.23f,u)*t,-.19f-.13f*u-.144f*t*t};
    };
    skin(g,Ink,3,10,hood);
    for (float end : {0.f,1.f}) {
        skin(g,cushion,10,1,[&](float u,float v){
            const V3 p=hood(end,u);
            return V3{p.x,p.y,lerp(p.z,-.59f,v)};
        },end>0);
    }
    for (float edge : {0.f,1.f})
        skin(g,Dark,3,1,[&](float u,float v){return hood(u,edge)-Up*(.26f*v);},edge==0);
}

void beacon(Geo g,V3 p,float r,RGB color,float power,int detail) {
    g.ellipsoid(p,{1.5f*r,r,.75f*r},lit(color,power),detail ? 5 : 10,detail ? 2 : 5);
}

// Each builder fills the right half, which is mirrored, then adds what differs from side to side.
struct Build {
    const Livery& l;
    int detail;
    Mesh half{};
    Aircraft out{};
    int steps(int near,int middle,int far) const {return detail==0 ? near : detail==1 ? middle : far;}
    void mirror() {mirrorBody({out.body},half);}
};

// The airline's name on the outer faces of a tail, read towards the nose on the right.
void tailMark(Geo g,Fin f,const Livery& l,float size,float station=.55f) {
    const std::string_view mark=l.name.substr(0,l.name.find(' '));
    const float chord=lerp(f.rootChord,f.tipChord,station);
    size=std::min(size,.8f*chord/(.62f*mark.size()));
    for (float side : {-1.f,1.f}) {
        const V3 lead=lerp(f.root,f.tip,station);
        const V3 p{lead.x-.5f*chord,side*lead.y,lead.z},rise=unit(f.tip-f.root);
        const V3 up=unit(V3{0,side*rise.y,rise.z}),out=cross(up,V3{side,0,0});
        g.text(p+out*(.5f*lerp(f.rootDepth,f.tipDepth,station)+.02f),{side,0,0},up,mark,size,{0xf2f5f6,.4f,0,.5f},.62f);
    }
}

void legs(Build& b,V3 nose,V3 main,float noseWheel,float mainWheel,int axles,float pitch,float gauge) {
    b.out.legs={{nose,1.5f,{}},{{main.x,-main.y,main.z},1.5f,{}},{main,1.5f,{}}};
    leg({b.out.legs[0].mesh},nose.z,noseWheel,1,0,1.4f*noseWheel,b.detail,0xf2f7ff);
    for (int i : {1,2}) leg({b.out.legs[i].mesh},main.z,mainWheel,axles,pitch,gauge,b.detail);
}

// ---- Manta: a blended wing airliner with its two fans on the back.
struct MantaHull {
    V3 operator()(float u,float w,float side) const {
        const float s=section(u,{{0,0},{.16f,2.6f},{.44f,9},{.62f,16},{.86f,31},{1,38}});
        // The span curls up into a winglet beyond 31 m.
        const auto at=[](float q) {
            return V2{section(q,{{0,0},{31,31},{33.2f,32.8f},{35.4f,33.7f},{38,34}}),
                      section(q,{{0,4.9f},{9,5.05f},{16,5.35f},{31,6.55f},{33.2f,7.35f},{35.4f,8.9f},{38,11.3f}})};
        };
        const V2 p=at(s),span=unit(at(s+.15f)-at(std::max(0.f,s-.15f)),V2{1,0});
        const float lead=section(s,{{0,27},{.9f,26.88f},{2.4f,25.7f},{4.4f,22.6f},{6.6f,18.2f},{9,13.6f},{12,9.1f},{16,4.6f},
                                    {31,-6.9f},{33.2f,-9},{35.4f,-11.6f},{38,-14.6f}});
        const float trail=section(s,{{0,-17.4f},{5.5f,-17.1f},{8,-15.4f},{11,-11.4f},{14,-9.1f},{18,-8.3f},{31,-11.5f},
                                     {33.2f,-12.6f},{35.4f,-14},{38,-15.8f}});
        const float depth=section(s,{{0,6.6f},{3,6.35f},{6,5.2f},{9,3.35f},{12,2.1f},{16,1.4f},{31,.55f},{38,.16f}});
        const float c=1-std::cos(.5f*Pi*sat(w)),body=1-smooth(4,13,s);
        V3 q=airfoil({lead,p.x,p.y},lead-trail,depth,span,w,side,lerp(.5f,.6f,body));
        q.z+=body*(.55f*c*c-.35f*(1-smooth(0,.3f,c))); // Droop the nose and lift the tail deck.
        return q;
    }
};

void manta(Build& b) {
    const Livery& l=b.l;
    const int d=b.detail;
    Geo g{b.half};
    const MantaHull hull;
    const auto top=[&](float u,float w){return hull(u,w,1);};
    const auto under=[&](float u,float w){return hull(u,w,-1);};
    const Mat paint=enamel(l.hull),belly=enamel(l.belly),accent=enamel(l.accent);
    wing(g,hull,b.steps(42,15,7),b.steps(30,12,5),paint,belly,0,.895f);
    wing(g,hull,b.steps(9,4,2),b.steps(16,7,3),accent,accent,.895f,1);

    // Flight deck visor.
    overlay(g,glass(0x101c26),top,false,{0,.205f},{.098f,.30f},b.steps(8,3,1),b.steps(5,2,1),.02f);
    if (d<2) {
        for (float u : {.026f,.062f}) overlay(g,Dark,top,false,{u-.0016f,.203f},{u+.0016f,.302f},1,4,.035f);
        overlay(g,Dark,top,false,{0,.196f},{.101f,.206f},6,1,.03f);
        overlay(g,Dark,top,false,{0,.299f},{.101f,.309f},6,1,.03f);
    }
    // Two decks of windows wrap the leading edge of the cabin. Skylights run along its roof.
    const Mat warm=lit(0xffd9a0,1.9f),cool=lit(0xbfe4ff,1.1f);
    if (d==2) {
        overlay(g,lit(0xffd9a0,.7f),top,false,{.21f,.115f},{.44f,.145f},4,1,.03f);
        overlay(g,cool,top,false,{.15f,.45f},{.17f,.74f},1,3,.03f);
    } else {
        const int count=d ? 12 : 27,roof=d ? 5 : 9;
        for (int row=0;row<2;++row) for (int i=0;i<count;++i) {
            const V2 at{lerp(.20f,.45f,(i+.5f)/count),row ? .165f : .105f};
            if (std::abs(at.x-.345f)<.021f) continue; // The forward entry.
            if (!d) pane(g,top,false,at,{.18f,.26f},Dark,12,.012f);
            pane(g,top,false,at,d ? V2{.3f,.2f} : V2{.135f,.205f},(i*7+row*5)%6 ? warm : lit(0x8a6a44,.35f),d ? 6 : 10);
        }
        for (int i=0;i<roof;++i) {
            const float w=lerp(.44f,.74f,(i+.5f)/roof);
            overlay(g,cool,top,false,{.146f,w-.011f},{.156f,w+.011f},1,2,.02f);
        }
    }
    if (d==0) {
        for (float w : {.33f,.52f,.70f,.86f}) seam(g,top,false,{0,w},{.44f,w},.03f);
        for (float u : {.12f,.24f,.36f}) seam(g,top,false,{u,.32f},{u,.93f},.03f);
        for (float u : {.52f,.60f,.68f,.76f,.84f}) seam(g,top,false,{u,.10f},{u,.80f},.025f);
        for (float u : {.10f,.22f,.34f,.46f,.58f,.70f}) seam(g,under,true,{u,.12f},{u,.92f},.03f);
        for (float w : {.24f,.40f,.62f}) seam(g,under,true,{0,w},{.60f,w},.03f);
        // Ailerons, flaps and elevons.
        for (auto [a,c] : {std::pair{.51f,.60f},{.605f,.69f},{.695f,.78f},{.785f,.87f}}) {
            hatch(g,top,false,{a,.82f},{c,.995f},.045f);
            hatch(g,under,true,{a,.82f},{c,.995f},.045f);
        }
        for (auto [a,c] : {std::pair{.02f,.11f},{.12f,.23f},{.24f,.33f}}) hatch(g,top,false,{a,.90f},{c,.995f},.05f);
        hatch(g,top,false,{.53f,.55f},{.69f,.70f},.03f);
        seam(g,top,false,{.50f,.13f},{.89f,.13f},.05f,Alloy);
        seam(g,under,true,{.50f,.13f},{.89f,.13f},.05f,Alloy);
        for (float u : {.55f,.66f,.77f}) { // Flap track fairings.
            const V3 a=hull(u,.62f,-1);
            const float run=a.x-hull(u,1,-1).x+.9f;
            lathe(g.local(a),belly,8,10,[&](float t){return V2{-run*t,.26f*std::sqrt(sat(4*t*(1-t)))+.001f};},true);
        }
        for (int i=0;i<5;++i) { // Static wicks.
            const V3 e=hull(.80f+.024f*i,1,1);
            g.tube(e,e-V3{.42f,0,.02f},.012f,Ink,4,false);
        }
        for (float u : {.333f,.357f}) {
            seam(g,top,false,{u,.01f},{u,.18f},.05f);
            seam(g,under,true,{u,.01f},{u,.09f},.05f);
        }
        seam(g,top,false,{.333f,.18f},{.357f,.18f},.05f);
        seam(g,under,true,{.333f,.09f},{.357f,.09f},.05f);
        pane(g,top,false,{.345f,.125f},{.12f,.17f},Dark,12);
        hatch(g,under,true,{.0f,.20f},{.05f,.33f},.04f);
        hatch(g,under,true,{.27f,.55f},{.40f,.70f},.04f);
    }
    nacelle(g.local(V3{-5.1f,4.6f,9.35f},-.025f,.02f),{8.2f,1.95f,1.55f,26},l,d,paint);
    fin(g,{{-7.2f,4.6f,6.3f},{-6.4f,4.6f,8.1f},5.6f,5.4f,.62f,.5f},d,belly,belly);
    const Fin tail{{-10.2f,8.5f,5.5f},{-15.9f,10.6f,12.4f},6.6f,2.9f,.62f,.24f};
    fin(g,tail,d,accent,paint,3);
    if (d==0) for (float side : {-1.f,1.f}) {
        const auto face=[&](float u,float v){return tail(u,v,side);};
        seam(g,face,side<0,{.06f,.74f},{.95f,.74f},.04f);
        seam(g,face,side<0,{.55f,.74f},{.55f,.99f},.04f);
    }
    if (d<2) for (bool left : {false,true}) {
        const auto flank=[&](float u,float w) {V3 p=hull(u,w,1); if (left) p.y=-p.y; return p;};
        script({b.out.body},flank,left,{.315f,.27f},{left ? .0215f : -.0215f,0},{0,.085f},l.name,{l.accent,.35f,0,.12f});
    }
    pane(g,top,false,{.485f,.05f},{.62f,.09f},lit(0xf2f7ff,2.2f),d ? 6 : 14,.03f); // Wing root lamps.
    b.mirror();

    Geo f{b.out.body};
    beacon(f,{-14.7f,-34.05f,11.35f},.16f,0xff3828,4,d);
    beacon(f,{-14.7f,34.05f,11.35f},.16f,0x62e6ae,4,d);
    beacon(f,{-17.5f,0,5.5f},.15f,0xf4f6ff,3,d);
    if (d<2) tailMark(f,tail,l,1.9f);
    legs(b,{20.2f,0,2.95f},{-.2f,5.3f,3.05f},.52f,.62f,3,1.45f,1.15f);
}

// A closed body with superelliptic sections. Half width, half height and centre height by station.
// v runs around the right side from the crown (0) to the keel (1), u from the nose to the tail.
template<class S>
auto fuselage(float nose,float tail,float square,S size) {
    return [=](float u,float v) {
        const float x=lerp(nose,tail,u<.16f ? .16f*std::pow(sat(u)/.16f,1.7f) : u);
        const V3 q=size(x);
        const V2 d=dir(Pi*v);
        const float fold=2/square;
        return V3{x,v==0 || v==1 ? 0.f : q.x*std::pow(std::abs(d.y),fold),
                  q.z+q.y*std::copysign(std::pow(std::abs(d.x),fold),d.x)};
    };
}

// Paint bands along the body, each its own strip so the colours meet in a clean line.
template<class P>
void bands(Geo g,const P& p,int nu,int nv,std::initializer_list<std::pair<float,Mat>> stops) {
    float from=0;
    for (const auto& [to,m] : stops) {
        const float start=from;
        skin(g,m,nu,std::max(1,int(std::ceil(nv*(to-from)))),[&](float u,float v){return p(u,lerp(start,to,v));},true);
        from=to;
    }
}

template<class P>
auto onLeft(const P& p) {
    return [&p](float u,float v) {V3 q=p(u,v); q.y=-q.y; return q;};
}

// ---- Lance: a needle fuselage on an ogival delta, four jets under the wing.
void lance(Build& b) {
    const Livery& l=b.l;
    const int d=b.detail;
    Geo g{b.half};
    const Mat paint=enamel(l.hull),belly=enamel(l.belly),accent=enamel(l.accent);
    const auto body=fuselage(34,-28,2,[](float x) {
        const float r=section(x,{{-28,.03f},{-27,.26f},{-22,.92f},{-16,1.42f},{-8,1.72f},{2,1.62f},{10,1.72f},{18,1.72f},
                                 {23,1.46f},{27,1.03f},{30.5f,.55f},{33,.18f},{34,.015f}});
        return V3{r,1.06f*r,section(x,{{-28,6.05f},{-20,5.45f},{-8,5.05f},{18,5},{26,4.82f},{34,4.4f}})};
    });
    const auto at=[](float x) {const float u=(34-x)/62; return u<.16f ? .16f*std::pow(u/.16f,1/1.7f) : u;};
    bands(g,body,b.steps(46,18,8),b.steps(22,9,4),{{.60f,paint},{.645f,accent},{1,belly}});

    const auto delta=[](float u,float w,float side) {
        const float y=section(u,{{0,1},{.32f,3.2f},{1,13.5f}});
        const float lead=section(y,{{1,17.5f},{2.2f,11.4f},{3.6f,4.6f},{5.5f,-1.8f},{8,-8},{11,-14},{13.5f,-19.6f}});
        const float trail=section(y,{{1,-21.4f},{7,-21},{13.5f,-22.4f}});
        return airfoil({lead,y,section(y,{{1,4.45f},{5,4.4f},{13.5f,4.0f}})},lead-trail,
                       section(y,{{1,.95f},{5,.62f},{13.5f,.1f}}),{1,0},w,side);
    };
    wing(g,delta,b.steps(22,9,5),b.steps(20,8,3),paint,belly,0,.88f);
    wing(g,delta,b.steps(4,2,1),b.steps(12,5,2),accent,accent,.88f,1);
    const auto top=[&](float u,float w){return delta(u,w,1);};
    const auto under=[&](float u,float w){return delta(u,w,-1);};

    // The visor is one dark band, split by slim posts.
    overlay(g,glass(0x0e1a24),body,true,{at(28.6f),0},{at(25.1f),.31f},b.steps(6,3,1),b.steps(8,4,2),.018f);
    if (d<2) for (float v : {.10f,.21f}) overlay(g,Dark,body,true,{at(28.6f),v-.006f},{at(25.1f),v+.006f},5,1,.034f);
    const int count=d ? 15 : 31;
    if (d==2) overlay(g,lit(0xffdca8,.55f),body,true,{at(21),.385f},{at(-10),.415f},4,1,.03f);
    else for (int i=0;i<count;++i) {
        const V2 p{at(lerp(21.2f,-10.2f,(i+.5f)/count)),.40f};
        if (!d) pane(g,body,true,p,{.155f,.205f},Dark,12,.012f);
        pane(g,body,true,p,d ? V2{.24f,.14f} : V2{.115f,.16f},i%7==3 ? lit(0x8a6a44,.35f) : lit(0xffdca8,1.8f),d ? 6 : 10);
    }
    if (d==0) {
        for (float x : {24.6f,20.f,14.f,8.f,2.f,-4.f,-10.f,-16.f,-21.f}) seam(g,body,true,{at(x),0},{at(x),1},.03f);
        for (float v : {.27f,.52f}) seam(g,body,true,{at(24.6f),v},{at(-21),v},.025f);
        hatch(g,body,true,{at(22.5f),.33f},{at(21.6f),.62f},.05f);
        hatch(g,body,true,{at(-11.5f),.33f},{at(-12.3f),.58f},.05f);
        for (float u : {.22f,.46f,.70f}) {seam(g,top,false,{u,.12f},{u,.98f},.03f); seam(g,under,true,{u,.12f},{u,.98f},.03f);}
        for (float w : {.40f,.62f}) {seam(g,top,false,{.02f,w},{.86f,w},.03f); seam(g,under,true,{.02f,w},{.86f,w},.03f);}
        for (auto [a,c] : {std::pair{.16f,.42f},{.44f,.64f},{.66f,.86f}}) {
            hatch(g,top,false,{a,.84f},{c,.995f},.05f);
            hatch(g,under,true,{a,.84f},{c,.995f},.05f);
        }
        seam(g,top,false,{.04f,.10f},{.87f,.10f},.05f,Alloy);
        g.tube(body(at(33.9f),.5f)-V3{0,body(at(33.9f),.5f).y,0},{35.2f,0,4.33f},.03f,Alloy,8);
    }
    for (auto [y,x] : {std::pair{4.0f,-8.6f},{7.5f,-10.9f}})
        nacelle(g.local(V3{x,y,3.18f}),{10.8f,.84f,.68f,18,true},l,d,belly);
    const Fin stab{{-22.6f,.5f,5.8f},{-26.2f,4.4f,5.95f},4.2f,1.5f,.24f,.08f};
    fin(g,stab,d,belly,paint);
    pane(g,top,false,{.30f,.05f},{.4f,.06f},lit(0xf2f7ff,2.2f),d ? 6 : 12,.03f);
    b.mirror();

    Geo f{b.out.body};
    const Fin tail{{-13.6f,0,6.5f},{-25,0,11},12.6f,3.1f,.46f,.13f};
    fin(f,tail,d,accent,accent,4);
    if (d==0) for (float side : {-1.f,1.f}) {
        const auto face=[&](float u,float v){return tail(u,v,side);};
        seam(f,face,side<0,{.10f,.80f},{.95f,.80f},.04f);
        seam(f,face,side<0,{.52f,.80f},{.52f,.99f},.04f);
    }
    if (d<2) {
        tailMark(f,tail,l,1.7f,.42f);
        const auto left=onLeft(body);
        const float step=.92f/62;
        script(f,body,true,{at(9),.295f},{-step,0},{0,-.20f},l.name,{l.accent,.35f,0,.12f});
        script(f,left,false,{at(9),.295f},{step,0},{0,-.20f},l.name,{l.accent,.35f,0,.12f});
        script(f,body,true,{at(-17.5f),.42f},{-.36f/62,0},{0,-.12f},l.registration,Ink,2);
        script(f,left,false,{at(-17.5f),.42f},{.36f/62,0},{0,-.12f},l.registration,Ink,2);
    }
    beacon(f,{-20.3f,-13.45f,4.02f},.12f,0xff3828,4,d);
    beacon(f,{-20.3f,13.45f,4.02f},.12f,0x62e6ae,4,d);
    beacon(f,{-28,0,6.05f},.1f,0xf4f6ff,3,d);
    legs(b,{17.5f,0,3.75f},{0,2.9f,4.25f},.42f,.56f,2,1.3f,.86f);
}

// ---- Swift: a city shuttle carried by four tilting ducts.
void duct(Mesh& mesh,float radius,const Livery& l,int detail) {
    Geo g{mesh};
    const int sides=detail==0 ? 36 : detail==1 ? 16 : 9;
    const float depth=.52f*radius,wall=.13f*radius;
    const auto ring=[&](float u,float out){return V2{.5f*depth-depth*u,radius+wall*(out>0 ? .08f+.92f*std::sqrt(std::max(0.f,std::sin(Pi*std::pow(sat(u),.62f)))) : .08f*(1-u))};};
    lathe(g,enamel(l.hull),detail==0 ? 10 : detail==1 ? 4 : 2,sides,[&](float u){return ring(u,1);},true);
    lathe(g,Dark,detail==0 ? 4 : 1,sides,[&](float u){return ring(u,-1);});
    lathe(g,lit(l.glow,1.7f),1,sides,[&](float u){return V2{-.40f*depth-.06f*depth*u,.985f*radius};});
    if (detail<2) lathe(g,enamel(l.accent),1,sides,[&](float u){const V2 q=ring(.50f+.13f*u,1); return V2{q.x,q.y+.014f};},true);
    const float hub=.2f*radius;
    lathe(g,Dark,detail==0 ? 8 : detail==1 ? 3 : 2,detail==0 ? 18 : detail==1 ? 8 : 5,[&](float u){return V2{.42f*depth-1.15f*depth*u,hub*std::sqrt(sat(1.02f-std::pow(std::abs(2*u-.75f),2.4f)))+.002f};},true);
    for (int i=0;i<4;++i) {
        const V2 a=dir(Pi*.25f+Pi*.5f*i);
        g.beam({-.30f*depth,a.x*.8f*hub,a.y*.8f*hub},{-.30f*depth,a.x*radius,a.y*radius},.06f*radius,.16f*radius,Alloy);
    }
}

void swift(Build& b) {
    const Livery& l=b.l;
    const int d=b.detail;
    Geo g{b.half};
    const Mat paint=enamel(l.hull),belly=enamel(l.belly),accent=enamel(l.accent);
    const auto body=fuselage(11.5f,-10.5f,2.5f,[](float x) {
        return V3{section(x,{{-10.5f,.10f},{-8,.5f},{-4,1.15f},{1,1.5f},{6,1.5f},{9,1.24f},{10.8f,.68f},{11.5f,.04f}}),
                  section(x,{{-10.5f,.14f},{-8,.52f},{-4,1.12f},{1,1.5f},{6,1.5f},{9,1.16f},{10.8f,.56f},{11.5f,.03f}}),
                  section(x,{{-10.5f,4.2f},{-6,3.5f},{-1,2.86f},{6,2.72f},{9,2.5f},{11.5f,2.12f}})};
    });
    const auto at=[](float x) {const float u=(11.5f-x)/22; return u<.16f ? .16f*std::pow(u/.16f,1/1.7f) : u;};
    bands(g,body,b.steps(36,14,7),b.steps(22,10,5),{{.62f,paint},{.67f,accent},{1,belly}});
    // Wraparound canopy and tall cabin windows.
    overlay(g,glass(0x10202b),body,true,{at(10.75f),0},{at(7.1f),.40f},b.steps(9,4,2),b.steps(9,4,2),.018f);
    if (d<2) {
        for (float v : {.0f,.20f}) overlay(g,Dark,body,true,{at(10.75f),v},{at(7.1f),v+.016f},8,1,.034f);
        overlay(g,Dark,body,true,{at(8.95f),0},{at(8.83f),.40f},1,8,.034f);
        for (int i=0;i<5;++i) {
            const V2 p{at(5.1f-1.62f*i),.415f};
            if (!d) pane(g,body,true,p,{.59f,.46f},Dark,20,.012f);
            pane(g,body,true,p,{.52f,.39f},i==3 ? lit(0x9a7a50,.45f) : lit(0xffe0b0,1.25f),d ? 8 : 20);
        }
    } else overlay(g,lit(0xffe0b0,.8f),body,true,{at(5.6f),.36f},{at(-2),.47f},2,1,.03f);
    // Rear wing, foreplane and butterfly tail.
    const Fin rear{{-1.5f,.7f,4.12f},{-2.9f,8.25f,4.95f},4.1f,2.7f,.62f,.40f};
    const Fin front{{7.3f,1.1f,3.35f},{6.7f,4.3f,3.72f},2.5f,1.7f,.40f,.28f};
    const Fin tail{{-6.5f,.25f,3.95f},{-9.2f,3.1f,7.4f},3.3f,1.3f,.34f,.12f};
    fin(g,rear,d,belly,paint,2); fin(g,front,d,belly,paint); fin(g,tail,d,accent,accent,2);
    // Sponsons carry the main wheels.
    lathe(g.local(V3{2.1f,1.42f,1.72f}),paint,b.steps(12,6,3),b.steps(16,8,6),[](float u){return V2{-4.4f*u,.50f*std::sqrt(sat(4*u*(1-u)))+.002f};},true);
    if (d==0) {
        for (float x : {6.6f,3.4f,.2f,-3.4f,-6.6f}) seam(g,body,true,{at(x),0},{at(x),1},.025f);
        hatch(g,body,true,{at(6.85f),.26f},{at(5.86f),.70f},.045f);
        const auto deck=[&](float u,float v){return rear(u,v,1);};
        const auto keel=[&](float u,float v){return rear(u,v,-1);};
        hatch(g,deck,false,{.18f,.74f},{.86f,.99f},.035f); hatch(g,keel,true,{.18f,.74f},{.86f,.99f},.035f);
        seam(g,deck,false,{.1f,.4f},{.95f,.4f},.025f);
        g.tube(body(at(11.45f),.5f)-V3{0,body(at(11.45f),.5f).y,0},{12.4f,0,2.08f},.022f,Alloy,8);
        g.beam({1,0,4.33f},{.55f,0,4.75f},.05f,.3f,paint);
    }
    pane(g,body,true,{at(10.95f),.62f},{.12f,.09f},lit(0xf2f7ff,2.6f),d ? 6 : 12,.02f);
    b.mirror();
    Geo f{b.out.body};
    if (d<2) {
        const auto left=onLeft(body);
        script(f,body,true,{at(-4.9f),.40f},{-.42f/22,0},{0,-.22f},l.name,{l.accent,.35f,0,.12f},3);
        script(f,left,false,{at(-4.9f),.40f},{.42f/22,0},{0,-.22f},l.name,{l.accent,.35f,0,.12f},3);
        tailMark(f,tail,l,.62f);
    }
    beacon(f,{-4,-8.3f,5.2f},.09f,0xff3828,4,d);
    beacon(f,{-4,8.3f,5.2f},.09f,0x62e6ae,4,d);
    beacon(f,{-10.45f,0,4.2f},.08f,0xf4f6ff,3,d);
    for (float side : {-1.f,1.f}) {
        b.out.fans.push_back({{5.7f,side*6.2f,3.74f},1.75f,{}});
        b.out.fans.push_back({{-4.3f,side*10.95f,4.98f},2.35f,{}});
    }
    for (auto& fan : b.out.fans) duct(fan.mesh,fan.radius,l,d);
    legs(b,{6.9f,0,1.5f},{0,1.5f,1.72f},.32f,.40f,1,0,.5f);
}

// ---- Drover: a high wing freighter with a tail ramp.
void drover(Build& b) {
    const Livery& l=b.l;
    const int d=b.detail;
    Geo g{b.half};
    const Mat paint=enamel(l.hull),belly=enamel(l.belly),accent=enamel(l.accent);
    const auto body=fuselage(28,-28,2.9f,[](float x) {
        return V3{section(x,{{-28,.02f},{-27.5f,.36f},{-24,.85f},{-16,2.2f},{-8,3.05f},{17,3.05f},{22,2.8f},{25.2f,2.25f},{27,1.62f},{27.7f,1.08f},{27.93f,.6f},{28,.03f}}),
                  section(x,{{-28,.02f},{-27.5f,.5f},{-24,.95f},{-16,2.0f},{-8,3.0f},{15,3.1f},{20,3.04f},{24.2f,2.5f},{26.8f,1.72f},{27.7f,1.1f},{27.93f,.6f},{28,.03f}}),
                  section(x,{{-28,8.5f},{-22,7.55f},{-14,5.95f},{-7,4.75f},{15,4.62f},{21,4.52f},{25,4.05f},{28,3.45f}})};
    });
    const auto at=[](float x) {const float u=(28-x)/56; return u<.16f ? .16f*std::pow(u/.16f,1/1.7f) : u;};
    bands(g,body,b.steps(44,18,9),b.steps(26,12,6),{{.66f,paint},{.70f,accent},{1,belly}});
    // Two tiers of flight deck glass over the blunt nose.
    overlay(g,glass(0x0f1b24),body,true,{at(26.1f),0},{at(24.0f),.40f},b.steps(5,3,1),b.steps(9,4,2),.02f);
    if (d<2) {
        for (float v : {.085f,.19f,.295f}) overlay(g,Dark,body,true,{at(26.1f),v-.006f},{at(24.0f),v+.006f},5,1,.036f);
        overlay(g,glass(0x0f1b24),body,true,{at(27.2f),.56f},{at(26.2f),.70f},3,3,.02f);
        for (int i=0;i<4;++i) {
            const V2 p{at(18.6f-1.5f*i),.33f};
            if (!d) pane(g,body,true,p,{.24f,.24f},Dark,14,.012f);
            pane(g,body,true,p,{.18f,.18f},lit(0xffd9a0,1.7f),d ? 6 : 12);
        }
    }
    const auto plank=[](float u,float w,float side) {
        const auto lift=[](float y){return section(y,{{0,8.35f},{26,7.45f},{28.6f,7.75f},{30,9.1f}});};
        const float y=section(u,{{0,0},{.9f,27.6f},{1,30}});
        const float lead=section(y,{{0,5.6f},{3,4.9f},{27,-6.7f},{30,-9.8f}}),trail=section(y,{{0,-5.9f},{4,-5.5f},{12,-6.2f},{27,-10.4f},{30,-11.4f}});
        const V2 span=unit(V2{.3f,lift(y+.15f)-lift(std::max(0.f,y-.15f))});
        return airfoil({lead,y,lift(y)},lead-trail,section(y,{{0,1.75f},{10,1.2f},{27,.5f},{30,.12f}}),span,w,side,.56f);
    };
    const auto top=[&](float u,float w){return plank(u,w,1);};
    const auto under=[&](float u,float w){return plank(u,w,-1);};
    wing(g,plank,b.steps(26,10,5),b.steps(20,8,4),paint,belly,0,.93f);
    wing(g,plank,b.steps(5,2,1),b.steps(12,5,2),accent,accent,.93f,1);
    // Fairing over the wing box.
    skin(g,paint,b.steps(16,8,4),b.steps(8,4,2),[](float u,float v) {
        const float x=lerp(9.6f,-10.4f,u),h=std::sqrt(sat(4*u*(1-u))),a=.5f*Pi*v;
        return V3{x,v==0 ? 0.f : 2.5f*std::pow(std::sin(a),.8f)*(.35f+.65f*h),7.3f+2.0f*h*std::pow(std::max(0.f,std::cos(a)),.8f)};
    },true);
    for (auto [y,x] : {std::pair{9.4f,4.9f},{17.9f,.8f}}) {
        const V3 seat=plank(.9f*y/27.6f,.15f,-1);
        nacelle(g.local(V3{x,y,seat.z-2.35f}),{6.6f,1.66f,1.34f,22},l,d,paint);
        fin(g,{{x-1.3f,y,seat.z-1.0f},{x-3.1f,y,seat.z+.35f},5.1f,5.6f,.5f,.5f},d,belly,belly);
    }
    lathe(g.local(V3{7.2f,2.95f,1.95f}),paint,b.steps(16,8,4),b.steps(18,10,6),[](float u){return V2{-14.f*u,1.08f*std::pow(sat(4*u*(1-u)),.38f)+.002f};},true);
    if (d==0) {
        for (float x : {22.6f,17.f,11.f,5.f,-1.f,-7.f,-12.5f,-18.f,-23.f}) seam(g,body,true,{at(x),0},{at(x),1},.035f);
        for (float v : {.24f,.50f}) seam(g,body,true,{at(22.6f),v},{at(-20),v},.03f);
        hatch(g,body,true,{at(20.6f),.43f},{at(19.5f),.72f},.055f);
        hatch(g,body,true,{at(15.4f),.30f},{at(10.6f),.66f},.06f); // Side cargo door.
        for (float v : {.30f,.66f}) for (int i=0;i<6;++i) pane(g,body,true,{at(15-.8f*i),v},{.10f,.07f},Alloy,8,.03f);
        hatch(g,body,true,{at(-9.4f),.80f},{at(-20.5f),.995f},.07f); // Tail ramp.
        for (float u : {.20f,.38f,.56f,.74f}) {seam(g,top,false,{u,.12f},{u,.78f},.03f); seam(g,under,true,{u,.12f},{u,.78f},.03f);}
        for (float w : {.34f,.60f}) {seam(g,top,false,{.1f,w},{.9f,w},.03f); seam(g,under,true,{.1f,w},{.9f,w},.03f);}
        for (auto [a,c] : {std::pair{.14f,.36f},{.37f,.60f},{.62f,.88f}}) {
            hatch(g,top,false,{a,.80f},{c,.995f},.05f);
            hatch(g,under,true,{a,.80f},{c,.995f},.05f);
        }
        seam(g,top,false,{.12f,.12f},{.92f,.12f},.06f,Alloy);
        for (float u : {.25f,.44f,.68f}) {
            const V3 a=plank(u,.6f,-1);
            const float run=a.x-plank(u,1,-1).x+1.2f;
            lathe(g.local(a),belly,8,10,[&](float t){return V2{-run*t,.30f*std::sqrt(sat(4*t*(1-t)))+.001f};},true);
        }
    }
    const Fin plane{{-21.4f,.05f,16.3f},{-25.3f,9.4f,16.55f},5.1f,2.3f,.55f,.2f};
    fin(g,plane,d,belly,paint,2);
    pane(g,top,false,{.15f,.05f},{.5f,.1f},lit(0xf2f7ff,2.2f),d ? 6 : 12,.03f);
    b.mirror();

    Geo f{b.out.body};
    const Fin tail{{-15.6f,0,7.7f},{-21.6f,0,16.2f},11.6f,5.6f,1.05f,.62f};
    fin(f,tail,d,accent,accent,3);
    f.ellipsoid({-23.4f,0,16.35f},{3.4f,.48f,.42f},accent,b.steps(16,10,6),b.steps(8,5,3));
    if (d==0) for (float side : {-1.f,1.f}) {
        const auto face=[&](float u,float v){return tail(u,v,side);};
        seam(f,face,side<0,{.12f,.76f},{.96f,.76f},.05f);
        seam(f,face,side<0,{.52f,.76f},{.52f,.99f},.05f);
    }
    if (d<2) {
        tailMark(f,tail,l,2.6f,.46f);
        const auto left=onLeft(body);
        script(f,body,true,{at(1.2f),.42f},{-1.28f/56,0},{0,-.29f},l.name,{l.accent,.35f,0,.12f},6);
        script(f,left,false,{at(1.2f),.42f},{1.28f/56,0},{0,-.29f},l.name,{l.accent,.35f,0,.12f},6);
        script(f,body,true,{at(-14.5f),.40f},{-.5f/56,0},{0,-.10f},l.registration,Ink,2);
        script(f,left,false,{at(-14.5f),.40f},{.5f/56,0},{0,-.10f},l.registration,Ink,2);
    }
    beacon(f,{-10.4f,-30,9.1f},.16f,0xff3828,4,d);
    beacon(f,{-10.4f,30,9.1f},.16f,0x62e6ae,4,d);
    beacon(f,{-26.8f,0,16.4f},.13f,0xf4f6ff,3,d);
    legs(b,{20,0,2.35f},{0,3.35f,2.3f},.52f,.64f,3,1.5f,1.1f);
}

// Lamps are too small to survive distance as geometry, so their glare holds a steady size on screen.
struct Glare {
    Mesh& out;
    const Frame& frame;
    V3 toward,across,rise;
    float range;
    Glare(Mesh& mesh,const Frame& body,V3 eye) : out(mesh),frame(body),toward(unit(eye-body.origin)),
        across(unit(cross(Up,toward),{1,0,0})),rise(cross(toward,across)),range(len(eye-body.origin)) {}
    void operator()(V3 p,float radius,float reach,RGB color,float power) const {
        const float r=std::max(radius,reach*range);
        const V3 center=frame.point(p)+toward*(r+.1f);
        for (int i=0;i<8;++i) {
            const V2 a=dir(Tau*i/8)*r,b=dir(Tau*(i+1)/8)*r;
            Geo{out}.tri(center,center+across*a.x+rise*a.y,center+across*b.x+rise*b.y,lit(color,power));
        }
    }
};
float blink(double time,double period) {
    return 1-smooth(.03f,.09f,float(std::abs(std::remainder(time,period))));
}

void jetExhaust(Geo jet,const Frame& view,const Fittings& fit,float power,double time,float side) {
    const Frame& f=jet.frame;
    const float heat=smooth(.53f,1.f,power);
    const float pulse=1+.028f*std::sin(float(std::remainder(time*39.+side,double(Tau))));
    const RGB hot=mixColor(fit.burner,0xfff7ed,.34f+.48f*heat);
    // Keep the core fixed in the nozzle even as the chase view swings around it.
    // The rim recedes at the corners of a flat exhaust. Open ducts stay clear from the front.
    const float intensity=power*(5+17*heat)*pulse*smooth(0,.36f,dot(view.x,f.x));
    if (intensity>.01f) {
        const bool flat=fit.halfWidth>fit.nozzle;
        const auto light=[&](V3 p,RGB color,float strength) {
            return jet.vertex(p,{-1,0,0},{},{color,.5f,0,intensity*strength,Surface::Spill});
        };
        constexpr unsigned steps=16;
        constexpr V3 axis{.15f,0,0};
        const auto center=light(axis,hot,1.f);
        for (unsigned i=0;i<steps;++i) {
            V2 d=dir(Tau*i/steps);
            if (flat) d=d/std::max({.80f,std::abs(d.x),std::abs(d.y)});
            const V3 rim{flat ? .25f*std::abs(d.x) : 0,fit.halfWidth*d.x,fit.nozzle*d.y};
            light(axis+rim*(.44f+.17f*heat),fit.burner,.72f);
            light(axis+rim*.90f,fit.burner,0);
        }
        for (unsigned i=0;i<steps;++i) {
            const auto a=center+1+2*i,b=center+1+2*((i+1)%steps);
            jet.face(center,b,a);
            jet.face(a,b,b+1);
            jet.face(a,b+1,a+1);
        }
    }
    // At taxi power the visible flame hugs the lip. Only full power draws out the shock cells.
    const float reach=power*(.66f+heat*(1.6f+1.8f*fit.nozzle))*pulse;
    const auto plume=[&](float at,float length,float width,RGB color,float strength) {
        vapor({jet.mesh},view,f.origin-f.x*(at*reach),f.y*(fit.halfWidth*width),
              f.x*(reach*length),f.z*(fit.nozzle*width),color,power*strength);
    };
    plume(.38f,.65f,1.17f,fit.burner,.65f+4.4f*heat);
    plume(.06f,.25f,.83f,hot,1.3f+9.f*heat);
    if (heat>0) {
        plume(.30f,.26f,.65f,mixColor(hot,fit.burner,.26f),7.f*heat);
        plume(.55f,.23f,.46f,mixColor(hot,fit.burner,.54f),4.6f*heat);
        plume(.76f,.22f,.29f,fit.burner,2.8f*heat);
    }
}

void planeShadow(Geo g,const Airfield::Flight& flight,const Frame& frame,const Fittings& fit) {
    const float height=frame.origin.z-Shelf;
    if (height<-.1f || height>=3 || frame.z.z<=.75f) return;
    if (zoneAt(frame.origin.xy())!=Zone::Skyport || waterAt(frame.origin.xy())) return;
    const float shade=smooth(3.f,0,height)*smooth(.75f,.97f,frame.z.z);
    const auto& type=skyport::airframe(flight.craft);
    const V3 along{dir(flight.yaw),0},across=cross(Up,along);
    // Clear the hangar lead-in and apron markings. The key light casts the hard shadow.
    constexpr float floor=Shelf+.048f;
    const V3 origin{frame.origin.xy(),floor};
    const float length=type.nose+type.tail;
    const V3 belly=origin+along*((type.nose-type.tail)*.36f);
    wisp(g,belly,along*(.51f*length),across*(.34f*type.halfSpan),0x090e17,.27f*shade,Surface::Shade);
    const float root=flight.craft==Craft::Scythe ? -3.f : flight.craft==Craft::Nacre ? 2.2f : 0.f;
    for (float side : {-1.f,1.f}) {
        const V3 wing=along*(fit.tip.x-root)+across*(side*fit.tip.y);
        wisp(g,origin+along*root+wing*.48f,along*(side*.19f*length),wing*.56f,0x090e17,.16f*shade,Surface::Shade);
    }
    if (flight.stow>=.25f) return;
    for (float side : {-1.f,0.f,1.f}) {
        const V3 p=frame.point(gearContact(flight.craft,side,flight.stow));
        const float contact=shade*smooth(.26f,.015f,p.z-Shelf)*smooth(.25f,0,flight.stow);
        const float r=side==0 ? fit.noseRadius : fit.mainRadius;
        wisp(g,{p.xy(),floor},along*(2.4f*r),across*(1.5f*r),0x070911,.98f*contact,Surface::Shade);
    }
}

// ---- Airships. Origin on the axis of the hull, 79 m behind the nose coupling.
constexpr float HullNose=79;
void airship(Build& b) {
    const Livery& l=b.l;
    const int d=b.detail;
    const bool vesper=l.name=="VESPER";
    Geo g{b.half};
    const auto body=fuselage(HullNose,-78,2,[](float x) {
        const float r=section(x,{{-78,.05f},{-70,4.4f},{-52,11.8f},{-30,18.6f},{-5,22.4f},{18,23},{40,21.2f},{58,16.4f},{70,10},{76.5f,4.4f},{79,.6f}});
        return V3{r,r*.97f,0};
    });
    const auto at=[](float x) {const float u=(HullNose-x)/157; return u<.16f ? .16f*std::pow(u/.16f,1/1.7f) : u;};
    const Mat pearl{vesper ? 0xd9ced2u : 0xc7d7deu,.40f,.18f,.18f},keel{vesper ? 0x3a2534u : 0x24344au,.42f,.24f,.1f};
    const Mat band=lit(vesper ? 0x321632 : 0x072944,.42f),cloth=lit(vesper ? 0x942242 : 0x126a82,.58f);
    const Mat piping=lit(vesper ? 0xff486c : 0x2ceacf,3.7f);
    // A dark side band between two lit lines carries the name. Pearl above, keel below.
    bands(g,body,b.steps(44,20,10),b.steps(44,20,12),
          {{.33f,pearl},{.355f,cloth},{.363f,piping},{.622f,band},{.63f,piping},{.70f,cloth},{1,keel}});
    if (d<2) {
        for (int i=1;i<(d ? 5 : 9);++i) seam(g,body,true,{at(lerp(70.f,-66.f,i/(d ? 5.f : 9.f))),0},{at(lerp(70.f,-66.f,i/(d ? 5.f : 9.f))),.33f},.16f,Mat{0x7d8a93,.6f},.05f);
        for (int i=1;i<(d ? 5 : 9);++i) seam(g,body,true,{at(lerp(70.f,-66.f,i/(d ? 5.f : 9.f))),.70f},{at(lerp(70.f,-66.f,i/(d ? 5.f : 9.f))),1},.16f,Mat{0x141c26,.6f},.05f);
        if (!d) for (float v : {.11f,.22f}) seam(g,body,true,{at(66),v},{at(-66),v},.09f,Mat{0x7d8a93,.6f},.05f);
    }
    // Four swept fins in a cross, with ruddervators and lit tips.
    for (float rise : {1.f,-1.f}) {
        const V2 out=unit(V2{1,.92f*rise});
        const Fin f{{-44,out.x*12.5f,out.y*12.5f},{-60,out.x*31,out.y*31},25,14.5f,2.6f,1.1f};
        fin(g,f,d,cloth,cloth,d ? 1 : 3);
        for (float side : {-1.f,1.f}) {
            const auto face=[&](float u,float v){return f(u,v,side);};
            if (d<2) hatch(g,face,side<0,{.10f,.66f},{.93f,.985f},.14f);
            overlay(g,piping,face,side<0,{.955f,.04f},{.99f,.96f},1,d ? 2 : 8,.05f);
        }
    }
    // Four vectoring ducts on short pylons.
    for (V3 hub : {V3{27,24.6f,-13.5f},V3{-31,22.4f,-11.5f}}) {
        Mesh fan;
        duct(fan,3.1f,l,std::max(d,1));
        rotor({fan},3.1f,.3f);
        b.half.append(fan,pose(hub,0));
        fin(g,{{hub.x+1.6f,hub.y-6.6f,hub.z+3.6f},{hub.x+1.1f,hub.y-3.0f,hub.z+.7f},4.2f,3,.7f,.55f},std::max(d,1),keel,keel);
    }
    // Cabin: a long glazed gondola faired into the keel.
    const auto cabin=fuselage(35,-13,3.2f,[](float x) {
        return V3{section(x,{{-13,.2f},{-9,2.3f},{-2,4.2f},{20,4.5f},{29,3.7f},{33.6f,1.9f},{35,.3f}}),
                  section(x,{{-13,.5f},{-9,2.5f},{-2,3.9f},{20,4.2f},{29,3.9f},{33.6f,2.6f},{35,.7f}}),
                  section(x,{{-13,-21.6f},{-2,-23.8f},{20,-24.2f},{29,-23.8f},{35,-22.6f}})};
    });
    const auto berth=[](float x) {const float u=(35-x)/48; return u<.16f ? .16f*std::pow(u/.16f,1/1.7f) : u;};
    bands(g,cabin,b.steps(30,12,6),b.steps(20,10,6),{{.42f,pearl},{.70f,keel},{1,pearl}});
    if (d==2) overlay(g,lit(0xffc987,1.0f),cabin,true,{berth(27),.46f},{berth(-7),.64f},3,1,.05f);
    else {
        overlay(g,glass(0x11202c),cabin,true,{berth(34.4f),.10f},{berth(28.6f),.60f},d ? 3 : 8,d ? 3 : 8,.05f);
        const int bays=d ? 7 : 14;
        for (int i=0;i<bays;++i) {
            const float x=lerp(27.f,-7.f,(i+.08f)/bays),y=lerp(27.f,-7.f,(i+.90f)/bays);
            overlay(g,i%5==3 ? lit(0x9a6b3e,.5f) : lit(0xffcf94,1.7f),cabin,true,{berth(x),.455f},{berth(y),.645f},1,d ? 2 : 4,.05f);
        }
        overlay(g,lit(l.glow,2.6f),cabin,true,{berth(26),.735f},{berth(-6),.752f},d ? 4 : 12,1,.05f);
        // The landing wheel under the floor.
        if (!d) {
            g.beam({4,0,-27.4f},{4,0,-28.5f},.35f,.35f,Alloy);
            tire(g,{4,.45f,-28.5f},.55f,.4f,0);
        }
    }
    b.mirror();
    Geo f{b.out.body};
    const auto left=onLeft(body);
    const float size=vesper ? .115f : .125f,step=.62f*size*23*Pi/157;
    const Mat name=lit(vesper ? 0xffedcc : 0xdcffff,5.4f);
    const V2 at0{at(12),.492f};
    const auto flat=[&](const auto& skinned){return [&](float u,float v){return skinned(u,v);};};
    script(f,flat(body),true,at0,{-1.55f*step,0},{0,-2.0f*size},l.name,name,d==2 ? 4 : 8,.16f);
    script(f,flat(left),false,at0,{1.55f*step,0},{0,-2.0f*size},l.name,name,d==2 ? 4 : 8,.16f);
    // Nose cone, battens and the coupling that takes the mast.
    lathe(f,Alloy,d ? 2 : 6,d==2 ? 8 : 20,[&](float u){return V2{HullNose-.1f-2.6f*u,.35f+4.05f*std::sqrt(u)};},true);
    if (!d) for (int i=0;i<=8;++i) for (int k=0;k<5;++k) {
        const V3 p=body(at(76.6f-2.2f*k),i/8.f),q=body(at(74.4f-2.2f*k),i/8.f);
        f.beam(p,q,.24f,.2f,Alloy);
        if (i%8) f.beam({p.x,-p.y,p.z},{q.x,-q.y,q.z},.24f,.2f,Alloy);
    }
    f.tube({78.6f,0,0},{80.1f,0,0},.42f,Pale,10);
}

} // namespace

void rotor(Geo hub,float radius,float angle) {
    constexpr int blades=7;
    for (int i=0;i<blades;++i) {
        const float a=angle+Tau*i/blades;
        const auto at=[&](float r,float turn,float x){const V2 p=dir(a+turn)*r; return V3{x,p.x,p.y};};
        const V3 p=at(.2f*radius,-.30f,-.12f),q=at(.2f*radius,.30f,.12f),r=at(.96f*radius,.05f,.05f),s=at(.96f*radius,-.09f,-.04f);
        const Mat blade=steel(0x2c343c,.34f);
        hub.quad(p,q,r,s,blade);
        hub.quad(s,r,q,p,blade);
        const V3 t=at(.90f*radius,-.085f,-.04f),u=at(.90f*radius,.06f,.055f);
        hub.quad(t+V3{.012f,0,0},u+V3{.012f,0,0},r+V3{.012f,0,0},s+V3{.012f,0,0},Mat{0xe8a53a,.5f});
    }
}

RGB planeColor(Craft craft,int livery) {
    constexpr std::array<RGB,LiveryCount-1> colors{0x232735,0xe8e9de,0xa52825,0x1c6587};
    return livery>0 && livery<LiveryCount ? colors[livery-1] : fittings(craft).paint;
}

V3 pilotEye(Craft craft) {return fittings(craft).eye;}
V3 wingTip(Craft craft) {return fittings(craft).tip;}
V3 gearContact(Craft craft,float side,float stow) {
    const auto& fit=fittings(craft);
    const auto leg=strut(craft,fit,side);
    const float radius=side==0 ? fit.noseRadius : fit.mainRadius;
    const V3 hub=wheelHub(craft,side,radius,leg.pivot);
    return legFrame(leg,stow).point(hub)-Up*radius;
}

Aircraft aircraft(Craft craft,int livery,int detail) {
    if (skyport::flyable(craft)) {
        const auto& fit=fittings(craft);
        Aircraft jet;
        const RGB color=planeColor(craft,livery);
        const Mat paint=skyport::airframe(craft).original || livery ? enamel(color) : Mat{color,.56f,.19f,0,Surface::Paint};
        fit.draw({jet.body},paint,detail);
        if (!detail) flightCrew({jet.body,pose(fit.eye,0)});
        undercarriage(jet,craft,fit,detail);
        return jet;
    }
    Build b{Liveries[livery],detail};
    switch (craft) {
        case Craft::Manta: manta(b); break;
        case Craft::Lance: lance(b); break;
        case Craft::Swift: swift(b); break;
        case Craft::Drover: drover(b); break;
        default: break;
    }
    return std::move(b.out);
}

Aircraft blimp(int livery,int detail) {
    Build b{Liveries[livery],detail};
    airship(b);
    return std::move(b.out);
}

void blimpLights(Mesh& out,const Frame& frame,V3 eye,double time) {
    const Glare glare{out,frame,eye};
    const float pulse=blink(time,2.1),strobe=blink(time+.4,1.7);
    glare({-58,0,23.2f},.5f,.0011f,0xff3021,.8f+9*pulse);
    glare({6,0,-29.2f},.45f,.001f,0xff4628,.8f+9*pulse);
    glare({79.6f,0,1.2f},.4f,.0009f,0xfff0cf,4);
    for (float side : {-1.f,1.f}) for (float rise : {-1.f,1.f})
        glare({-68,side*23,rise*21.2f},.34f,.0008f,side<0 ? 0xff3828 : 0x62e6ae,5+(rise<0 ? 9*strobe : 0.f));
}

Frame legFrame(const Aircraft::Leg& l,float stow) {return pose(l.pivot,0,l.stow*stow);}
Frame ductFrame(const Aircraft::Fan& f,float tilt) {return pose(f.hub,0,tilt);}

std::span<const Footprint> solidParts(Craft craft) {
    // Centre at the lowest point, then length, width and height. Low cars fit under wings and jets, never through gear.
    static const std::array<std::vector<Footprint>,4> parts{{
        {{{20.2f,0,0},{1.4f,1.3f},0,2.7f},{{-.2f,5.3f,0},{4.4f,1.8f},0,2.7f},
         {{15,0,2.35f},{20,8},0,5.6f},{{2,0,2.3f},{14,15},0,6.2f},{{-11,0,3.2f},{13,16},0,4.4f},{{-9.5f,4.6f,7},{9,4},0,4.4f},
         {{-1.5f,12,4.2f},{15,8},0,2.0f},{{-6.5f,21,5.1f},{10,10},0,1.6f},{{-10.5f,30,5.9f},{7,8},0,2.6f}},
        {{{17.5f,0,0},{1.1f,1.0f},0,3.4f},{{0,2.9f,0},{2.6f,1.5f},0,3.9f},
         {{13,0,3.2f},{26,3.4f},0,3.6f},{{30,0,3.9f},{8,1.6f},0,1.6f},{{-13,0,3.5f},{27,3.2f},0,3.4f},
         {{-14,4,2.3f},{10.8f,1.8f},0,1.8f},{{-16.3f,7.5f,2.3f},{10.8f,1.8f},0,1.8f},{{-9,5.2f,3.9f},{23,6.4f},0,.8f},{{-20.5f,0,6.8f},{11,.8f},0,4.2f}},
        {{{6.9f,0,0},{.9f,.8f},0,1.4f},{{0,1.5f,0},{1.4f,1.2f},0,1.6f},
         {{1.5f,0,1.2f},{17,3},0,3},{{-8.5f,0,2.9f},{4,1.6f},0,1.7f},
         {{5.7f,6.2f,3.2f},{4,4},0,1.1f},{{-4.3f,10.95f,4.3f},{5.3f,5.3f},0,1.3f},{{-3.6f,4.8f,4.1f},{3.4f,7},0,.7f}},
        {{{20,0,0},{1.5f,1.4f},0,1.7f},{{0,3.35f,0},{4.7f,1.9f},0,1.5f},{{.2f,2.95f,.9f},{12.5f,2.2f},0,2.1f},
         {{8,0,1.55f},{30,6.1f},0,6.3f},{{25.2f,0,2.1f},{4.6f,4.4f},0,4.2f},{{-12,0,3.1f},{10,5.4f},0,4.8f},{{-22,0,5.9f},{10,2.4f},0,2.8f},
         {{1.6f,9.4f,3.5f},{6.8f,3.4f},0,3.4f},{{-2.5f,17.9f,3.2f},{6.8f,3.4f},0,3.4f},{{-.5f,8,6.9f},{11.5f,12},0,1.6f},{{-6,21,6.6f},{7.5f,17},0,1.4f},
         {{-22,0,8.6f},{9,1},0,8}}
    }};
    if (skyport::flyable(craft)) return {}; // Player contact uses the moving wing and gear positions.
    return parts[std::size_t(craft)];
}

int standLivery(const skyport::Stand& stand) {
    // Freight has its own house. The rest take turns along the gates.
    return stand.craft==Craft::Drover ? 4 : int(mixBits(std::uint32_t(stand.nose.x+4000.f)*7u)%4u);
}

void parkedAircraft(Tile& out,const City&,const Cell& cell,int detail) {
    const auto park=[&](const skyport::Stand& stand) {
        if (stand.flies) return;
        const V2 p=stand.nose-dir(stand.yaw)*skyport::airframe(stand.craft).nose;
        if (cellCoord(p.x)!=cell.x || cellCoord(p.y)!=cell.y) return;
        const Geo g=Geo{out.mesh}.local(V3{p,Shelf},stand.yaw);
        if (out.mesh.layout) {
            for (const Footprint& f : solidParts(stand.craft)) for (float side : {-1.f,1.f})
                if (f.base.y!=0 || side>0) g.fixture(f.size,f.height,{f.base.x,side*f.base.y,f.base.z});
            return;
        }
        const Aircraft craft=aircraft(stand.craft,standLivery(stand),detail);
        out.mesh.append(craft.body,g.frame);
        for (const auto& l : craft.legs) out.mesh.append(l.mesh,g.frame.compose(legFrame(l,0)));
        for (const auto& f : craft.fans) {
            const Frame hub=g.frame.compose(ductFrame(f,1.5f));
            out.mesh.append(f.mesh,hub);
            if (detail<2) rotor({out.mesh,hub},f.radius,.4f);
        }
    };
    for (const auto& stand : skyport::Stands) park(stand);
    for (const auto& stand : skyport::Bays) park(stand);
}

void flightLights(Mesh& out,std::vector<Lamp>& lamps,const Airfield::Flight& flight,const Frame& frame,V3 eye,double time,bool exterior) {
    const Fittings& fit=fittings(flight.craft);
    const Livery& livery=Liveries[std::size_t(flight.livery)];
    const Glare glare{out,frame,eye};
    const V3 toward=glare.toward;
    const float range=glare.range;
    const double own=.37*double(flight.livery)+.61*double(flight.craft);
    const float strobe=std::max(blink(time+own,1.3),blink(time+own+.17,1.3)),beacon=blink(time+2*own,1.1);
    const bool alive=flight.stage!=Airfield::Stage::Parked;
    if (skyport::flyable(flight.craft)) {
        if (alive && flight.stow<.45f) {
            lamps.push_back({frame.point(fit.lamp+V3{.35f,0,-.22f}),0xfff7de,150,10200*(1-smooth(0,.45f,flight.stow)),
                             unit(frame.x-.057f*frame.z),17});
        }
        if (!exterior) return;
        // Preview lights sit in the physical lenses. Only running engines make a plume.
        const Frame view{eye,-toward,-glare.across,glare.rise};
        for (float side : {-1.f,1.f}) {
            glare({fit.tip.x,side*fit.tip.y,fit.tip.z},.046f,0,side<0 ? 0xff3328 : 0x39e8aa,3);
            if (alive && strobe>.02f) glare({fit.tip.x,side*fit.tip.y,fit.tip.z},.079f,0,0xf2f6ff,6*strobe);
            const V3 nozzle=fit.jets[0];
            if (!alive || (nozzle.y==0 && side<0) || flight.power<.01f) continue;
            jetExhaust(Geo{out,frame}.local({nozzle.x,side*nozzle.y,nozzle.z}),view,fit,flight.power,time,side);
        }
        planeShadow({out},flight,frame,fit);
        return;
    }
    for (float side : {-1.f,1.f}) {
        const V3 tip{fit.tip.x,side*fit.tip.y,fit.tip.z};
        glare(tip,.10f,.00055f,side<0 ? 0xff3828 : 0x62e6ae,5);
        if (alive && strobe>.02f) glare(tip,.24f,.0011f,0xf2f6ff,16*strobe);
        const float astern=smooth(.1f,.9f,-dot(toward,frame.x));
        if (fit.nozzle>0 && astern>0 && flight.power>.05f) for (V3 jet : fit.jets)
            if (jet.x!=0) glare({jet.x,side*jet.y,jet.z},fit.nozzle*(.45f+.55f*flight.power)*astern,0,
                               flight.craft==Craft::Lance ? 0xff8a4a : livery.glow,(1.2f+7*flight.power*flight.power)*astern);
        // Big lamps from the line up until the runway is left behind, narrow enough to swing on and off.
        const float ahead=smooth(.55f,.985f,dot(toward,frame.x));
        const bool landing=flight.stow<.5f && (flight.stage==Airfield::Stage::LineUp || flight.stage==Airfield::Stage::Away);
        if (landing && ahead>0) glare({fit.lamp.x,side*fit.lamp.y,fit.lamp.z},.32f,.0024f*ahead,0xf6f3e6,16*ahead);
        if (landing && range<420) {
            const V3 aim=unit(frame.vector({1,.03f*side,flight.airborne() ? -.09f : -.055f}));
            lamps.push_back({frame.point({fit.lamp.x+.6f,side*fit.lamp.y,fit.lamp.z}),0xf6f3e6,170,7600,aim,13});
        }
    }
    if (alive) {
        glare(fit.tail,.12f,.0006f,0xf4f6ff,4);
        if (beacon>.02f) for (float z : {skyport::airframe(flight.craft).height*.55f,.9f})
            glare({-2,0,z},.2f,.0009f,0xff2a1c,11*beacon);
    }
    if (range<700) {
        const auto& fans=flight.craft==Craft::Swift ? 4 : 0;
        for (int i=0;i<fans;++i) {
            const Aircraft::Fan fan{i<2 ? V3{5.7f,(i ? 1.f : -1.f)*6.2f,3.74f} : V3{-4.3f,(i>2 ? 1.f : -1.f)*10.95f,4.98f},i<2 ? 1.75f : 2.35f,{}};
            const float turn=float(std::fmod(time*(i%2 ? 31. : -31.),double(Tau)))*(alive ? 1.f : 0.f)+.4f;
            rotor({out,frame.compose(ductFrame(fan,flight.tilt))},fan.radius,turn);
        }
    }
}

} // namespace night

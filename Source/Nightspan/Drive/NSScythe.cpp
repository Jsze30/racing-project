#include "NSAircut.h"
#include "NSCoachwork.h"

namespace night {
namespace {
using namespace airwork;

constexpr Mat titanium=steel(0x8795a1,.29f), edge=steel(0xc1cbd0,.21f), gunmetal=steel(0x3b4653,.35f);
constexpr Mat joint{0x121923,.55f,.22f}, throat{0x05090e,.88f}, tracer=lit(0xff421b,1.75f);
constexpr Mat Primer{0xa9b2b0,.58f,.12f};
struct Shape {int d; int operator()(int near,int middle,int far) const {return d==0 ? near : d==1 ? middle : far;}};

// Broad, nearly level shoulders meet in a narrow crease along the nose. The bands run from the crown down to the keel.
V3 fuselage(float x,int band,float t) {
    const float w=section(x,{{-5.8f,.15f},{-4,.73f},{-1,1.15f},{1,1.18f},{3.75f,.94f},
                             {5.85f,.76f},{7.6f,.54f},{9.3f,.21f},{10.1f,.023f}});
    const float deck=section(x,{{-5.8f,2.12f},{-4,2.5f},{.5f,2.83f},{3,2.72f},{5.85f,2.53f},
                                {8,2.21f},{10.1f,1.89f}});
    const float base=section(x,{{-5.8f,1.82f},{-3.1f,1.32f},{0,1.14f},{3.75f,1.18f},
                                {5.85f,1.18f},{7.5f,1.4f},{10.1f,1.85f}});
    const float flat=std::min(.40f,.54f*w);
    const auto at=[&](float y,float z){return V3{x,y*w,lerp(base,deck,z)};};
    const V3 chine=at(1,.57f),sill=at(.91f,.34f),keel{x,flat,base};
    if (band==0) return bezier(at(0,1),at(.47f,1),at(.67f,.73f),chine,t);
    if (band==1) return lerp(chine,sill,t);
    if (band==2) return bezier(sill,at(.85f,.2f),at(.72f,.05f),keel,t);
    return V3{x,flat*t,base};
}

V3 underside(float x,float y) {return fuselage(x,3,0)+V3{0,y,0};}

void hull(Geo g,Mat paint,Mat jaw,Mat snout,int detail) {
    const Shape n{detail};
    Mat under=paint;
    under.color=tint(paint.color,.68f);
    const int arc=n(12,5,2);
    const auto run=[&](float x0,float x1,int steps,Mat top,Mat side) {
        for (int band=0;band<4;++band) {
            const int count=band==0 ? arc : band==2 ? arc/2 : 1;
            skin(g,band==0 ? top : band==1 ? side : under,steps,count,[&](float u,float v) {
                return fuselage(lerp(x0,x1,u),band,v);
            },band==3);
        }
    };
    run(-5.8f,-4.6f,n(8,2,1),titanium,gunmetal);
    run(-4.6f,1.8f,n(24,5,2),paint,gunmetal);
    run(1.8f,3.75f,n(8,3,1),paint,joint);
    run(3.75f,5.85f,n(8,3,1),paint,gunmetal);
    run(5.85f,7.72f,n(8,3,1),paint,jaw);
    run(7.72f,7.753f,1,joint,joint);
    run(7.753f,9.84f,n(8,3,1),under,snout);
    run(9.84f,10.1f,n(3,1,1),edge,edge);
    for (float x : {-5.8f,10.1f}) {
        const V3 center=lerp(fuselage(x,0,0),fuselage(x,3,0),.5f);
        for (int band=0;band<4;++band) {
            const int count=band==0 ? arc : band==2 ? arc/2 : 1;
            for (int j=0;j<count;++j) {
                V3 a=fuselage(x,band,float(j)/count),b=fuselage(x,band,float(j+1)/count);
                if ((x>0)!=(band==3)) std::swap(a,b);
                g.tri(center,a,b,titanium);
            }
        }
    }
    if (detail==2) return;
    skin(g,tracer,n(24,8,1),1,[&](float u,float v) {
        return fuselage(lerp(2.98f,7.18f,u),1,.08f+.093f*v)+V3{0,.009f,0};
    });
    // A pair of flush cooling grilles tapers toward the tail.
    const auto grille=[&](float u,float v) {
        const float x=lerp(-3.99f,.96f,u);
        return fuselage(x,0,lerp(.055f,.29f,v)*(.56f+.44f*u))+Up*.012f;
    };
    skin(g,joint,n(32,4,1),n(4,1,1),grille);
    for (int i=0;i<13;i+=n(1,2,1)) {
        skin(g,i<4 ? titanium : gunmetal,n(2,1,1),n(4,1,1),[&](float u,float v) {
            return grille((i+.19f+.51f*u+.21f*v)/13,v)+Up*(.009f+.03f*(1-u));
        });
    }
}

void canopy(Geo g,Mat paint,int detail) {
    const Shape n{detail};
    const int arc=n(12,5,3);
    // The glass and its bows share the same curved sections. The windscreen
    // hoop leans forward at the sill and sweeps back over the pilot.
    const auto bubble=[](float x,float v) {
        const float width=section(x,{{1.1f,.16f},{2.5f,.51f},{4.55f,.61f},{5.7f,.55f},{6.9f,.27f},{7.35f,.05f}});
        const float high=section(x,{{1.1f,2.74f},{2.35f,2.99f},{3.8f,3.29f},{4.7f,3.35f},
                                    {5.45f,3.28f},{6.35f,2.89f},{7.35f,2.23f}});
        const float low=section(x,{{1.1f,2.56f},{3,2.31f},{5.65f,2.07f},{7.35f,2.05f}});
        const float angle=v*Pi*.5f;
        return V3{x,width*std::sin(angle),lerp(low,high,std::cos(angle))};
    };
    if (!detail) {
        // The deck narrows under the raked windscreen and drops into the nose.
        const auto deck=[&](float u,float v) {
            const float x=lerp(2.43f,7.26f,u);
            const float span=bubble(x,1).y,width=span/fuselage(x,0,1).y;
            V3 p=fuselage(x,0,v*width*(.70f+.29f*width));
            const V3 roof=bubble(x,std::asin(sat(p.y/span))*2/Pi);
            p.z=std::min(p.z+.018f,roof.z-.012f);
            return p;
        };
        skin(g,joint,36,8,deck);
        skin(g,gunmetal,24,4,[&](float u,float v){
            return deck(.115f+.64f*u,.735f+.14f*v)+Up*(.045f*std::min(1.f,4*std::min(v,1-v)));
        });
        for (int i=0;i<4;++i) {
            const float a=.135f+.043f*i;
            skin(g,titanium,1,3,[&](float u,float v){
                return deck(a+.019f*u,.60f*v)+Up*(.062f-.05f*u);
            });
        }
    }
    const auto shell=[&](float start,float end,Mat m,int steps) {
        const auto bow=[](float x,float v) {
            return x+v*v*(x<3 ? -.52f : x<6 ? .54f : 0.f);
        };
        const auto point=[&](float u,float v){return bubble(lerp(bow(start,v),bow(end,v),u),v);};
        skin(g,m,steps,arc,[&](float u,float v){return point(u,(detail==2 ? 1.f : .84f)*v);});
        if (detail==2) return;
        skin(g,joint,steps,n(2,1,1),[&](float u,float v){return point(u,.84f+.065f*v);});
        skin(g,titanium,steps,n(2,1,1),[&](float u,float v){return point(u,.905f+.095f*v);});
    };
    if (!detail) { // What the frames look like from the seat.
        const auto within=[&](float x,float v){const V3 p=bubble(x,v); return V3{p.x,std::max(0.f,p.y-.010f),p.z-.010f};};
        const auto lean=[](float x,float v){return x+v*v*(x<3 ? -.52f : .54f);};
        for (V2 bow : {V2{2.60f,2.73f},V2{5.48f,5.55f}}) skin(g,joint,2,arc,[&](float u,float v){return within(lerp(lean(bow.x,v),lean(bow.y,v),u),v);},true);
        skin(g,joint,24,3,[&](float u,float v){return within(lerp(2.25f,7.2f,u),.84f+.16f*v);},true);
        skin(g,joint,4,arc,[&](float u,float v){const V3 p=bubble(lean(2.66f,v),v); return V3{p.x,p.y*(1-u),lerp(p.z,2.60f,u)};}); // Bulkhead.
        g.beam({2.78f,.0f,2.98f},{2.78f,.20f,2.94f},.05f,.03f,titanium);
    }
    shell(1.1f,2.59f,paint,n(8,3,1));
    if (detail<2) shell(2.59f,2.73f,gunmetal,n(2,1,1));
    Mat smoke=clear(92);
    smoke.color=0x101d2e;
    shell(detail==2 ? 2.59f : 2.73f,4.7f,detail ? glass(0x101a26,.59f) : smoke,n(16,4,1));
    shell(4.7f,detail==2 ? 5.55f : 5.48f,detail ? glass(0x101a26,.59f) : smoke,n(8,2,1));
    if (detail<2) shell(5.48f,5.55f,titanium,n(2,1,1));
    smoke.color=0x172936;
    shell(5.55f,7.35f,detail ? glass(0x172433,.52f) : smoke,n(16,4,1));
}

// Follow the same eight chines from the inlet lip to the pitched nozzle
// petals. In cross-section the first edge runs outboard across the keel.
constexpr std::array<V2,8> Chines{{{-.66f,-1},{.66f,-1},{1,-.44f},{1,.39f},{.64f,1},{-.64f,1},{-1,.39f},{-1,-.44f}}};
V3 casing(float x,int i,float v) {
    const V2 q=lerp(Chines[std::size_t(i)],Chines[std::size_t(i+1)%8],v);
    const float y=section(x,{{-6.5f,1.2f},{-4,1.24f},{-1.65f,1.28f},{.45f,1.28f},{2.85f,1.68f}});
    const float w=section(x,{{-6.5f,.82f},{-5.35f,.91f},{-1.65f,1},{.45f,1},{2.85f,.74f}});
    const float top=section(x,{{-6.5f,2.27f},{-5.35f,2.48f},{-2,2.76f},{.45f,2.7f},{2.85f,2.51f}});
    const float base=section(x,{{-6.5f,1.65f},{-5.35f,1.44f},{-1.65f,1.02f},{.45f,1.02f},{2.85f,1.33f}});
    const float rake=smooth(.45f,2.85f,x)*(.27f*q.y-.22f*q.x);
    return V3{x+rake,y+w*q.x,lerp(base,top,.5f+.5f*q.y)};
}

void duct(Geo g,Mat paint,int detail) {
    const Shape n{detail};
    const auto shell=[&](float x0,float x1,int steps,Mat m,bool panels=false) {
        for (int i=0;i<8;++i) {
            const auto strip=[&](float v0,float v1,Mat finish) {
                skin(g,finish,steps,1,[&](float u,float v) {
                    return casing(lerp(x0,x1,u),i,lerp(v0,v1,v));
                },true);
            };
            if (panels && i==4 && detail==2) {strip(0,.72f,m); strip(.72f,1,gunmetal);}
            else if (panels && i==4) {
                strip(0,.71f,m);
                strip(.71f,.74f,tracer);
                strip(.74f,1,gunmetal);
            } else {
                strip(0,1,panels && i<2 ? gunmetal : m);
            }
        }
    };
    Mat shield=paint;
    shield.color=mixColor(paint.color,0x576477,.22f);
    shield.rough=.43f;
    if (detail==2) {
        shell(-6.5f,-4.39f,1,gunmetal);
        shell(-4.39f,.45f,2,paint,true);
        shell(.45f,2.85f,1,paint,true);
    } else {
        shell(-6.5f,-6.43f,1,edge);
        shell(-6.43f,-5.68f,n(3,1,1),gunmetal);
        shell(-5.68f,-5.59f,1,joint);
        shell(-5.59f,-5.36f,n(2,1,1),titanium);
        shell(-5.36f,-4.45f,n(4,1,1),gunmetal);
        shell(-4.45f,-4.39f,1,joint);
        shell(-4.39f,-3.72f,n(3,1,1),shield,true);
        shell(-3.72f,-3.68f,1,joint);
        shell(-3.68f,-1.65f,n(8,2,1),paint,true);
        shell(-1.65f,.45f,n(6,1,1),paint,true);
        shell(.45f,2.71f,n(10,3,1),paint,true);
        shell(2.71f,2.85f,n(3,1,1),titanium);
    }

    for (bool intake : {false,true}) {
        const float x=intake ? 2.85f : -6.5f,reach=detail ? 1.f : 1.36f;
        const V3 center=intake ? V3{x,1.68f,1.92f} : V3{x,1.2f,1.96f};
        const auto opening=[&](int i,float depth) {
            const V2 q=Chines[std::size_t(i)];
            const float rake=intake ? .27f*q.y-.22f*q.x : 0.f;
            const float scale=1-.24f*depth;
            return center+V3{rake*std::max(0.f,1-1.6f*depth)+(intake ? -1.12f : .84f)*depth*reach,
                             scale*q.x*(intake ? .61f : .74f),scale*q.y*(intake ? .48f : .23f)};
        };
        for (int i=0;i<8;++i) {
            const int j=(i+1)%8;
            const int a=intake ? i : j,b=intake ? j : i;
            g.quad(casing(x,a,0),casing(x,b,0),opening(b,0),opening(a,0),edge);
            const auto lining=[&](float d0,float d1,Mat m) {
                g.quad(opening(a,d0),opening(b,d0),opening(b,d1),opening(a,d1),m);
            };
            if (detail==2) lining(0,1,joint);
            else {
                lining(0,.055f,edge);
                lining(.055f,.16f,intake ? gunmetal : steel(0x67594f,.46f));
                lining(.16f,.22f,intake ? joint : gunmetal);
                lining(.22f,1,joint);
            }
            g.tri(center+V3{(intake ? -1.12f : .84f)*reach,0,0},opening(a,1),opening(b,1),throat);
        }
        if (detail==2) continue;
        // Recessed guide vanes sit behind the sloping intake cheek.
        const int count=intake ? n(5,3,0) : n(9,5,0);
        for (int k=1;k<=count;++k) {
            const float t=float(k)/float(count+1);
            V3 a=lerp(opening(0,.48f),opening(1,.48f),t);
            V3 b=lerp(opening(5,.48f),opening(4,.48f),t);
            const V3 rake{0,.047f*(1-2*t),0};
            const V3 back{intake ? -.185f : .178f,.052f,0};
            g.quad(a,b+rake,b+rake+back,a+back,gunmetal);
            if (!detail) g.quad(a+back,b+rake+back,b+rake,a,gunmetal);
            if (!detail) g.beam(a,b+rake,.026f,.025f,intake ? titanium : steel(0xa4876d,.42f));
        }
        if (detail) continue;
        if (intake) { // The first ring of blades, deep behind the vanes.
            const V3 hub=center-V3{1.12f*reach-.06f,0,0};
            const Geo f=g.local(hub);
            lathe(f,gunmetal,3,28,[](float u){return V2{.10f*std::sin(Pi*u),.345f+.02f*std::cos(Pi*u)};});
            for (int k=0;k<18;++k) {
                const V2 p=dir(Tau*k/18),q=dir(Tau*(k+.7f)/18);
                Geo{f}.quad({.02f,p.x*.09f,p.y*.09f},{.02f,p.x*.345f,p.y*.345f},{-.03f,q.x*.345f,q.y*.345f},{-.03f,q.x*.09f,q.y*.09f},k%2 ? titanium : gunmetal);
            }
            lathe(f,titanium,6,18,[](float u){return V2{.17f*(1-u*u),.105f*std::sqrt(sat(u*(2-u)))+.001f};},true);
        } else for (float z : {-.06f,.06f}) { // Two rows of ion grids where the heat comes from.
            const V3 at=center+V3{.84f*reach-.05f,0,z};
            g.box(at,{.03f,1.0f,.045f},steel(0x8a6a52,.4f));
            for (int k=0;k<15;++k) g.box(at+V3{-.016f,.066f*(k-7),0},{.012f,.045f,.030f},Mat{0x2a1712,.7f,0,.35f});
        }
    }
    if (detail==2) return;
    // Segmented heat shields with scalloped trailing edges and a cooler
    // bank of flush louvers just ahead of the hot section.
    if (!detail) for (int i : {0,4}) {
        const V3 lift=i==4 ? Up : -Up;
        for (int k=0;k<9;++k) {
            const auto petal=[&](float u,float v) {
                const float aft=-6.48f+.12f*std::abs(v-.5f);
                return casing(lerp(aft,-5.74f,u),i,(k+.025f+.95f*v)/9)+lift*(.012f+.032f*u);
            };
            const Mat tile=k%2 ? steel(0x81796e,.36f) : steel(0x746e69,.39f);
            skin(g,tile,3,2,[&](float u,float v){return petal(.89f*u,v);},true);
            skin(g,titanium,1,2,[&](float u,float v){return petal(.89f+.11f*u,v);},true);
            for (float end : {0.f,1.f}) {
                skin(g,joint,2,1,[&](float u,float v){return petal(end,u)-lift*((.014f+.032f*end)*v);},end==0);
                skin(g,gunmetal,3,1,[&](float u,float v){return petal(u,end)-lift*((.014f+.032f*u)*v);},end==1);
            }
        }
    } else for (int i : {0,4}) skin(g,steel(0x7a736b,.38f),1,1,[&](float u,float v) {
        return casing(lerp(-6.42f,-5.74f,u),i,lerp(.025f,.975f,v))+(i==4 ? Up : -Up)*.02f;
    },true);
    for (int k=0;k<6;++k) {
        const float x=-5.31f+k*.14f;
        skin(g,throat,n(2,1,1),1,[&](float u,float v){return casing(x+.102f*u,4,.08f+.78f*v)+Up*.009f;},true);
        const auto slat=[&](float u,float v){return casing(x+.055f+.061f*u,4,.08f+.78f*v)+Up*(.04f-.033f*u);};
        skin(g,titanium,1,1,slat,true);
        if (!detail) skin(g,joint,1,1,[&](float u,float v){return slat(u,v)-Up*.003f;});
    }
}

// ---- Wings, foreplanes and fins. u runs from aft to forward, s along the span.
float blade(float u) {
    return section(u,{{0,.08f},{.21f,.52f},{.31f,.72f},{.63f,1},{.85f,.84f},{.96f,.49f},{1,.105f}});
}
// The rear spar bends into the tip faster than the leading edge, pinching the outermost panel into a narrow hooked blade.
float wingAft(float s) {return section(s,{{0,-5.49f},{.20f,-4.05f},{.65f,.84f},{.89f,3.15f},{1,4.36f}});}
float wingFore(float s) {return section(s,{{0,-.68f},{.20f,.06f},{.65f,3.36f},{.89f,5.08f},{1,5.91f}});}
V3 sail(float u,float s,float side) {
    const float z=section(s,{{0,2.19f},{.20f,2.31f},{.72f,1.78f},{.89f,1.85f},{1,2.09f}});
    const float depth=lerp(.235f,.073f,s);
    const float camber=.046f*(1-s)*4*u*(1-u)+lerp(.105f,.018f,s)*(u-.5f);
    return V3{lerp(wingAft(s),wingFore(s),u),lerp(1.48f,7.46f,s),z+camber+side*depth*blade(u)};
}
V3 foreplane(float u,float s,float side) {
    const float aft=lerp(3.42f,2.44f,s),fore=lerp(6.04f,3.16f,s)+.13f*s*(1-s);
    const float z=2.12f+.3f*s-.12f*s*s+.066f*(u-.5f);
    return V3{lerp(aft,fore,u),lerp(.43f,3.71f,s),z+side*lerp(.128f,.042f,s)*blade(u)};
}
V3 finlet(float u,float s,float side) {
    const float aft=lerp(4.38f,3.12f,s)+.42f*s*(1-s);
    const float fore=lerp(5.79f,3.68f,s)+.31f*s*(1-s);
    return V3{lerp(aft,fore,u),lerp(7.4f,7.886f,s)-side*lerp(.085f,.014f,s)*blade(u),
              lerp(2.045f,3.9f,s)};
}

// On the fins the positive face turns inboard. Split each patch at the same stations on both faces and on its returns.
// Behind the hinge only what lies outside the notch belongs to the wing.
template<class P>
void foil(Geo g,Mat paint,int detail,const P& point,bool mainWing,bool tail,float hinge=0,V2 gap={}) {
    const Shape n{detail};
    Mat flap=paint;
    flap.color=mixColor(paint.color,0x687485,.38f);
    flap.rough=.44f;
    Mat leading=paint;
    leading.color=mixColor(paint.color,titanium.color,.23f);
    leading.rough=.22f;
    leading.metal=.47f;
    const auto span=[&](float s0,float s1,int count,bool cut,bool tip) {
        const bool open=hinge>0 && s0>=gap.x-.001f && s1<=gap.y+.001f;
        const auto strip=[&](float a,float b,int steps,Mat top,Mat bottom) {
            if (open && a<hinge) {
                if (b<=hinge) return;
                a=hinge;
            }
            for (float side : {-1.f,1.f}) {
                skin(g,side>0 ? top : bottom,steps,count,[&](float u,float v) {
                    return point(lerp(a,b,u),lerp(s0,s1,v),side);
                },side<0);
            }
            for (float s : {0.f,1.f}) {
                if ((s==0 && s0!=0) || (s==1 && s1!=1)) continue;
                skin(g,titanium,steps,1,[&](float u,float v) {
                    return point(lerp(a,b,u),s,2*v-1);
                },s>0);
            }
        };
        if (detail==2) {
            strip(0,.21f,1,flap,gunmetal);
            strip(.21f,.311f,1,gunmetal,mainWing ? tracer : titanium);
            strip(.311f,1,1,tip ? gunmetal : paint,tip ? gunmetal : flap);
        } else {
            strip(0,.032f,1,edge,titanium);
            strip(.032f,.21f,n(4,1,1),cut ? joint : flap,cut ? joint : gunmetal);
            strip(.21f,.229f,1,joint,joint);
            strip(.229f,.29f,n(2,1,1),gunmetal,gunmetal);
            strip(.29f,.311f,1,cut ? joint : tracer,mainWing ? tracer : titanium);
            strip(.311f,.78f,n(6,3,1),tip ? gunmetal : paint,tip ? gunmetal : flap);
            strip(.78f,.789f,1,cut ? joint : titanium,titanium);
            strip(.789f,.961f,n(4,1,1),tip ? tracer : leading,tip ? tracer : flap);
            strip(.961f,1,n(3,1,1),titanium,titanium);
        }
        for (float chord : {0.f,1.f}) {
            if (open && chord==0) continue;
            skin(g,chord==0 ? gunmetal : edge,count,1,[&](float u,float v) {
                return point(chord,lerp(s0,s1,u),2*v-1);
            },chord==0);
        }
    };
    if (detail==2) {
        if (tail) {span(0,.84f,1,false,false); span(.84f,1,1,false,true);}
        else if (mainWing) {span(0,.208f,1,false,false); span(.208f,.549f,1,false,false); span(.549f,.89f,1,false,false); span(.89f,1,1,false,false);}
        else span(0,1,1,false,false);
    } else if (mainWing) {
        span(0,.208f,n(6,2,1),false,false);
        span(.208f,.214f,1,true,false);
        span(.214f,.543f,n(9,3,1),false,false);
        span(.543f,.549f,1,true,false);
        span(.549f,.884f,n(9,3,1),false,false);
        span(.884f,.89f,1,true,false);
        span(.89f,1,n(6,2,1),false,false);
    } else if (tail) {
        span(0,.06f,1,false,false);
        span(.06f,.84f,n(9,3,1),false,false);
        span(.84f,.875f,1,true,true);
        span(.875f,1,n(6,1,1),false,false);
    } else {
        span(0,1,n(9,3,1),false,false);
    }
}

void blades(Aircraft& plane,Geo g,Mat paint,int detail) {
    const Shape n{detail};
    if (detail==2) {
        foil(g,paint,2,sail,true,false);
        foil(g,paint,2,foreplane,false,false);
        foil(g,paint,2,finlet,false,true);
        return;
    }
    Mat flap=paint;
    flap.color=mixColor(paint.color,0x687485,.38f);
    flap.rough=.44f;
    constexpr V2 cut{.208f,.89f},rudder{.06f,.84f};
    constexpr float hinge=.229f,post=.29f;
    foil(g,paint,detail,sail,true,false,hinge,cut);
    foil(g,paint,detail,finlet,false,true,post,rudder);
    const auto wing=[](float s,float c,float side){return sail(1-c,s,side);};
    const auto fin=[](float s,float c,float side){return finlet(1-c,s,side);};
    notch(g,wing,cut.x,cut.y,1-hinge,n(16,4,1),joint);
    notch(g,fin,rudder.x,rudder.y,1-post,n(10,2,1),joint);
    const int round=n(6,3,1);
    // Flaps inboard, elevons outboard. Both spoil the lift when she brakes.
    for (bool outer : {false,true}) {
        const float a=outer ? .5462f : cut.x+.0015f,b=outer ? cut.y-.0015f : .5458f;
        Geo e=hinged(plane,wing,a,b,1-hinge,outer ? Travel{.elevator=.28f,.aileron=.48f,.flap=-.18f,.brake=.4f} : Travel{.elevator=.12f,.aileron=.14f,.flap=-.62f,.brake=-.3f},
                     n(12,3,1),{{.968f,flap,gunmetal,n(5,1,1)},{1,edge,titanium,1}},gunmetal,round);
        if (!detail) {
            const float s=.5f*(a+b);
            const auto top=[&](float c,float t){return wing(t,c,1);};
            const auto under=[&](float c,float t){return wing(t,c,-1);};
            groove(e,top,true,{{.80f,s},{.965f,s}},.013f);
            groove(e,under,false,{{.80f,s},{.965f,s}},.013f);
            outline(e,top,true,{.845f,lerp(a,b,.62f)},{.925f,lerp(a,b,.88f)},.011f);
            rivets(e,top,true,{.815f,lerp(a,b,.04f)},{.815f,lerp(a,b,.96f)},34,.0065f,gunmetal);
            if (outer) for (int i=0;i<5;++i) { // Static wicks.
                const V3 p=wing(lerp(a,b,.3f+.16f*i),1,0);
                e.tube(p+V3{.02f,0,0},p-V3{.17f,0,.006f},.0035f,Dark,4,false);
            }
        }
        mirrorPart(plane);
    }
    Geo r=hinged(plane,fin,rudder.x+.002f,rudder.y-.004f,1-post,{.rudder=.5f,.brake=-.35f},n(8,2,1),{{.968f,flap,gunmetal,n(5,1,1)},{1,edge,titanium,1}},gunmetal,round);
    if (!detail) for (float side : {-1.f,1.f}) {
        const auto face=[&](float c,float s){return fin(s,c,side);};
        groove(r,face,side>0,{{.76f,.45f},{.965f,.45f}},.012f);
        rivets(r,face,side>0,{.745f,.09f},{.745f,.81f},22,.0055f,gunmetal);
    }
    mirrorPart(plane);

    // The foreplanes turn as a whole on a spindle outside the hull, and stand up against the wind when she brakes.
    constexpr float root=.2f;
    const V3 spindle{3.98f,lerp(.43f,3.71f,root),foreplane(.5f,root,0).z};
    foil(g,paint,detail,[](float u,float s,float side){return foreplane(u,root*s,side);},false,false);
    Geo c=movingPart(plane,spindle,{0,1,0},{.elevator=-.30f,.aileron=-.10f,.flap=.10f,.brake=.62f});
    foil(c,paint,detail,[](float u,float s,float side){return foreplane(u,lerp(root+.004f,1.f,s),side);},false,false);
    if (!detail) {
        c.tube(spindle-V3{0,.05f,0},spindle+V3{0,.05f,0},.075f,titanium,16);
        for (float side : {-1.f,1.f}) {
            const auto face=[&](float u,float s){return foreplane(u,s,side);};
            groove(c,face,side<0,{{.33f,.52f},{.77f,.52f}},.012f);
            groove(c,face,side<0,{{.55f,.23f},{.55f,.96f}},.012f);
            rivets(c,face,side<0,{.35f,.24f},{.35f,.96f},30,.006f,gunmetal);
            rivets(c,face,side<0,{.76f,.24f},{.76f,.96f},30,.006f,gunmetal);
        }
    }
    mirrorPart(plane);

    // Hinge shoes and flush inspection covers follow the local twist.
    for (float s : {.245f,.505f,.59f,.84f}) {
        const float chord=wingFore(s)-wingAft(s);
        const V3 at=sail(hinge+.23f/chord,s,-1);
        g.ellipsoid(at,{.23f,.053f,.058f},gunmetal,n(12,4,3),n(6,2,2));
        if (!detail) g.tube(at+V3{0,-.065f,-.018f},at+V3{0,.065f,-.018f},.029f,titanium,8);
    }
    for (float s : {.28f,.66f}) {
        const auto cover=[&](float a,float b,float c0,float d,Mat m,float rise) {
            skin(g,m,n(6,1,1),n(3,1,1),[&](float u,float v) {
                return sail(lerp(a,b,u),s+lerp(c0,d,v),1)+Up*rise;
            });
        };
        cover(.47f,.675f,0,.045f,gunmetal,.008f);
        cover(.478f,.667f,.002f,.043f,flap,.012f);
    }
    g.ellipsoid({5.13f,7.397f,2.09f},{.776f,.108f,.117f},gunmetal,n(20,8,4),n(10,4,2));
    // Two fine cuts across the outer panel pick up the fin's rake.
    for (float s : {.918f,.939f}) {
        skin(g,gunmetal,n(5,2,1),1,[&](float u,float v) {
            return sail(.34f+.40f*u,s+.023f*u+.008f*v,1)+Up*.008f;
        });
    }
}

// A wedge of skin on each engine rises into the wind behind the shoulders of the intakes.
void airbrake(Aircraft& plane,Mesh& half,int detail) {
    constexpr float aft=-3.42f,fore=-2.14f;
    const auto hole=[](float gap){return prism(2,{{aft+gap,1.02f+gap},{fore-gap,1.02f+gap},{fore-gap,1.72f-gap},{aft+gap,1.72f-gap}});};
    Mesh cover=carve(half,hole(0),Up,painted);
    if (cover.indices.empty()) return;
    bay({half},cover,-Up*.20f,gunmetal,throat);
    const Mesh lid=detail ? cover : carve(cover,hole(.016f));
    const V3 pivot{fore,1.37f,casing(fore,4,.42f).z-.02f};
    Geo g=movingPart(plane,pivot,{0,1,0},{.brake=.95f});
    leaf(g,lid,.03f,gunmetal);
    if (!detail) {
        for (float y : {1.17f,1.57f}) g.beam({-3.05f,y,2.63f},{-2.25f,y,2.67f},.03f,.05f,titanium);
        g.tube({-2.95f,1.37f,2.67f},{-2.42f,1.37f,2.60f},.035f,titanium,10);
        g.tube({-2.62f,1.37f,2.625f},{-2.24f,1.37f,2.585f},.022f,edge,10);
    }
    mirrorPart(plane);
}

// Panel joints, fasteners, access covers and sensors, seen from a few metres.
void panels(Geo g,Mat paint,bool sensors) {
    const Mat line{0x59636d,.6f,.1f},head=tone(paint,.72f);
    const auto crown=[](float x,float t){return fuselage(x,0,t);};
    const auto cheek=[](float x,float t){return fuselage(x,2,t);};
    const auto keel=[](float x,float t){return fuselage(x,3,t);};
    for (float x : {1.02f,-1.3f,-2.9f}) groove(g,crown,false,{{x,.35f},{x-.12f,.62f},{x,.97f}},.013f,line);
    for (float x : {6.7f,3.0f,.8f,-1.4f,-3.4f}) {
        groove(g,cheek,false,{{x,.06f},{x,.97f}},.013f);
        if (x<3.5f || x>6) groove(g,keel,true,{{x,.0f},{x,1}},.013f);
    }
    // Around the wheel doors.
    groove(g,underside,true,{{5.84f,0},{5.84f,.34f},{3.77f,.34f},{3.77f,0}},.018f);
    outline(g,[](float x,float y) {
        const V3 a=casing(x,0,0),b=casing(x,0,1);
        return lerp(a,b,(y-a.y)/(b.y-a.y));
    },true,{.44f,1.04f},{-1.64f,1.65f},.018f,line);
    groove(g,crown,false,{{7.70f,.62f},{5.6f,.80f},{2.0f,.80f}},.012f,line);
    outline(g,crown,false,{1.95f,.66f},{2.62f,.93f},.012f,line);
    outline(g,crown,false,{7.42f,.18f},{7.02f,.70f},.011f,line);
    outline(g,cheek,false,{6.55f,.22f},{5.98f,.74f},.012f);
    outline(g,cheek,false,{2.75f,.30f},{1.75f,.80f},.012f);
    rivets(g,crown,false,{7.64f,.05f},{7.64f,.97f},26,.0065f,head);
    rivets(g,cheek,false,{7.64f,.05f},{7.64f,.97f},14,.0065f,head);
    rivets(g,crown,false,{1.90f,.36f},{1.90f,.97f},26,.0065f,head);
    for (float x : {.98f,-1.34f,-2.94f}) rivets(g,crown,false,{x-.05f,.36f},{x-.05f,.97f},18,.0065f,head);
    // Two gold windows for the sensors under the radome, and a probe on each cheek.
    if (sensors) for (auto [a,b] : {std::pair{8.12f,8.56f},{8.62f,8.95f}}) {
        overlay(g,glass(0x7a5520,.8f),cheek,false,{a,.24f},{b,.80f},4,4,.008f);
        outline(g,cheek,false,{a,.24f},{b,.80f},.016f,titanium,.013f);
    }
    for (float x : {8.76f,6.92f}) {
        const V3 p=fuselage(x,1,.5f);
        g.beam(p-V3{0,.02f,0},p+V3{0,.075f,-.01f},.05f,.016f,titanium);
        g.cone(p+V3{-.02f,.075f,-.01f},p+V3{.20f,.075f,-.01f},.014f,.006f,titanium,10);
    }
    for (int i : {2,3,5,6}) {
        const auto side=[=](float x,float v){return casing(x,i,v);};
        for (float x : {-.62f,-2.75f}) groove(g,side,true,{{x,0},{x,1}},.013f,line);
        for (float x : {.5f,2.66f}) rivets(g,side,true,{x,.04f},{x,.96f},9,.0065f,head);
    }
    const auto roof=[](float x,float v){return casing(x,4,v);};
    for (float x : {-.62f,1.62f}) groove(g,roof,true,{{x,0},{x,.70f}},.013f,line);
    outline(g,roof,true,{1.28f,.14f},{-.30f,.58f},.012f,line);
    rivets(g,roof,true,{1.28f,.09f},{-.30f,.09f},20,.0065f,head);
    rivets(g,roof,true,{1.28f,.63f},{-.30f,.63f},20,.0065f,head);
    for (float x : {1.18f,.49f,-.20f}) for (float v : {.19f,.53f}) { // Quarter-turn latches.
        const V3 p=roof(x,v);
        g.cone(p,p+Up*.006f,.022f,.020f,titanium,10);
        g.box(p+Up*.0065f,{.030f,.006f,.003f},joint,.7f);
    }
    const auto flank=[](float x,float v){return casing(x,3,v);};
    outline(g,flank,true,{1.98f,.20f},{1.02f,.80f},.012f,line);
    // Boundary air leaves through a small louvre behind the lip.
    for (int k=0;k<6;++k) {
        const float x=2.18f+.055f*k;
        skin(g,joint,1,3,[&](float u,float v){return casing(x+.034f*u,3,.24f+.52f*v)+V3{0,.004f,.004f};},true);
    }
    for (float side : {-1.f,1.f}) {
        const auto wing=[&](float u,float s){return sail(u,s,side);};
        const bool low=side<0;
        const Mat ink=low ? Ink : line;
        groove(g,wing,low,{{.44f,.11f},{.44f,.98f}},.012f,ink);
        for (float s : {.14f,.375f,.74f}) groove(g,wing,low,{{.315f,s},{.775f,s}},.012f,ink);
        for (float u : {.33f,.765f}) rivets(g,wing,low,{u,.12f},{u,.97f},70,.0065f,low ? gunmetal : head);
        for (float s : {.145f,.38f,.745f}) rivets(g,wing,low,{.34f,s},{.76f,s},s>.6f ? 11 : 18,.0065f,low ? gunmetal : head);
        const auto fin=[&](float u,float s){return finlet(u,s,side);};
        groove(g,fin,low,{{.33f,.44f},{.77f,.44f}},.011f,line);
        rivets(g,fin,low,{.335f,.05f},{.335f,.82f},24,.0055f,head);
        rivets(g,fin,low,{.765f,.05f},{.765f,.82f},24,.0055f,head);
    }
    // A walkway beside the engine, bounded by dashes.
    for (int k=0;k<9;++k) {
        const float s=.215f+.012f*k;
        skin(g,Mat{0x2a323a,.8f},1,1,[&](float u,float v){return sail(.335f+.012f*u,s+.007f*v,1)+Up*.006f;});
        skin(g,Mat{0x2a323a,.8f},1,1,[&](float u,float v){return sail(.755f+.012f*u,s+.007f*v,1)+Up*.006f;});
    }
    // Formation lights, the landing lamp in the wing root and two aerials.
    overlay(g,lit(0xb7e08c,.8f),[](float x,float t){return fuselage(x,1,t);},false,{7.42f,.30f},{7.66f,.62f},2,1,.012f);
    overlay(g,lit(0xb7e08c,.8f),[](float x,float v){return casing(x,2,v);},true,{-3.30f,.70f},{-2.80f,.82f},2,1,.010f);
    pane(g,[](float u,float s){return sail(u,s,1);},false,{.905f,.155f},{.10f,.055f},lit(0xf4f7ff,1.8f),12,.016f);
}

void centre(Geo g) {
    faired(g,{-1.0f,0,2.79f},{-1.14f,0,3.06f},.15f,.024f,gunmetal);
    faired(g,{1.9f,0,1.16f},{1.80f,0,.96f},.13f,.022f,gunmetal);
    g.ellipsoid({-4.45f,0,2.44f},{.075f,.045f,.045f},glass(0xb3231c,.3f),14,7);
    g.ellipsoid({2.55f,0,1.165f},{.075f,.045f,.040f},glass(0xb3231c,.3f),14,7);
}

// ---- Schemes. Each pattern is the distance inside it, in metres.
float sq(float x) {return x*x;}
float behindLip(V3 p) {return wingFore(sat((std::abs(p.y)-1.48f)/5.98f))-p.x;}
bool onWing(V3 p) {return std::abs(p.y)>2.28f && p.z<2.62f && !(std::abs(p.y)>7.3f && p.z>2.16f);}
bool onFin(V3 p) {return std::abs(p.y)>7.25f && p.z>2.05f;}

void scheme(Aircraft& plane,Mat paint,int livery,int detail) {
    if (livery==0) return;
    const float grain=detail==0 ? livery==2 ? 1.7f : .6f : detail==1 ? livery==2 ? 9.f : 5.f : 60.f; // Far away every triangle takes one color.
    const auto lay=[&](RGB color,const auto& field,float rough=.30f){dye(plane,Mat{color,rough,.16f,0,Surface::Paint},field,grain,paint.color);};
    const auto flat=[&](RGB color,const auto& field){dye(plane,Mat{color,.36f,.08f,0,Surface::Paint},field,grain);};
    if (livery==1) { // Night reaper: matte black, bone blades along the wings and a grin.
        constexpr RGB bone=0xe2d9c2;
        flat(bone,[](V3 p,V3 n) {
            const float t=sat((std::abs(p.y)-2.75f)/4.6f);
            return onWing(p) && n.z>0 && std::abs(p.y)<7.35f ? Both{behindLip(p)+.5f,1.02f*std::sin(Pi*std::pow(t,.75f))-behindLip(p)} : Nowhere;
        });
        flat(bone,[](V3 p,V3){return onFin(p) ? span(p.z,3.05f+.28f*(p.x-3.9f),3.62f+.28f*(p.x-3.9f)) : Nowhere;});
        if (detail==2) return;
        const auto upper=[](float x){return 1.655f+.075f*(x-6.4f)+.30f*sq(std::max(0.f,6.9f-x));};
        const auto lower=[](float x){return 1.36f+.140f*(x-6.4f)+.52f*sq(std::max(0.f,6.9f-x));};
        const auto mouth=[=](V3 p,V3){return std::abs(p.y)<1.1f && p.x>5.9f && p.x<9.2f ? std::min({upper(p.x)-p.z,p.z-lower(p.x),p.x-6.0f,8.7f-p.x}) : -1.f;};
        flat(0x741616,mouth);
        const auto teeth=[=](float shift,bool top) {return [=](V3 p,V3 n) {
            if (mouth(p,n)<-.02f) return Nowhere;
            const float t=(p.x+shift)/.30f,w=std::abs(t-std::floor(t)-.5f)*2,h=.5f*(upper(p.x)-lower(p.x));
            return Both{top ? p.z-(upper(p.x)-1.3f*h*(1-w)) : lower(p.x)+1.3f*h*(1-w)-p.z,mouth(p,n)};
        };};
        flat(bone,teeth(0,true));
        flat(bone,teeth(.15f,false));
    } else if (livery==2) { // Splinter camouflage of the harbor squadron.
        const auto shard=[](float size,float skew,float shift,float more){return [=](V3 p,V3 n) {
            const auto wave=[&](float t){t/=size; return (.25f-std::abs(t-std::floor(t)-.5f))*size;};
            return n.z<-.35f ? Nowhere : Both{wave(p.x*.82f+p.y*skew+.6f*p.z+shift)+more*size,wave(p.x*.34f-p.y*1.05f+.5f*p.z+1.6f*shift)+.13f*size};
        };};
        lay(0x3f4e40,shard(4.6f,.9f,.6f,.03f),.5f);
        lay(0xb4a67e,shard(5.4f,-.75f,2.7f,-.02f),.5f);
        if (detail!=1) lay(0x23292a,shard(6.1f,.35f,4.4f,-.07f),.5f);
        lay(0xa7b6bb,[](V3,V3 n){return n.z<-.35f ? 1.f : -1.f;},.45f);
    } else if (livery==3) { // The racer: signal red, white nose, checkered fins.
        constexpr RGB white=0xf0eee6,black=0x17181b;
        flat(white,[](V3 p,V3){return std::abs(p.y)<1.2f ? span(p.x+.55f*std::abs(p.y),6.55f,11.f) : Nowhere;});
        flat(black,[](V3 p,V3){return std::abs(p.y)<1.2f ? span(p.x+.55f*std::abs(p.y),6.20f,6.42f) : Nowhere;});
        for (V2 band : {V2{3.35f,3.80f},V2{4.0f,4.15f}}) flat(white,[=](V3 p,V3){return onWing(p) ? span(std::abs(p.y),band.x,band.y) : Nowhere;});
        flat(white,[](V3 p,V3){return onFin(p) ? 1.f : -1.f;});
        if (detail) return;
        flat(black,[](V3 p,V3) {
            if (!onFin(p)) return -1.f;
            const auto wave=[](float t){t/=.46f; return (.25f-std::abs(t-std::floor(t)-.5f))*.46f;};
            const float a=wave(p.x+.55f*p.z),b=wave(p.z);
            return std::abs(a)<std::abs(b) ? (b>0 ? a : -a) : (a>0 ? b : -b);
        });
        flat(white,[](V3 p,V3 n){return onWing(p) && n.z>0 ? .47f-len(V2{p.x-1.42f,std::abs(p.y)-4.85f}) : -1.f;});
    } else { // The city's display team: cobalt, a gold arrow and white below.
        constexpr RGB gold=0xf2b91f,white=0xf1f1ea;
        const auto arrow=[](float from,float to,float lean){return [=](V3 p,V3 n) {
            return onFin(p) || n.z<-.2f ? Nowhere : span(p.x+std::abs(p.y)*lean,from,to);
        };};
        flat(gold,arrow(1.9f,3.3f,.34f));
        flat(white,arrow(1.45f,1.72f,.34f));
        flat(gold,[](V3 p,V3){return std::abs(p.y)<1.2f ? span(p.x,8.3f,11) : Nowhere;});
        flat(white,[](V3 p,V3 n){return n.z<-.35f && std::abs(p.y)>2.2f ? 1.f : -1.f;});
        flat(gold,[](V3 p,V3 n){return n.z<-.35f && std::abs(p.y)>2.2f ? .45f-std::abs(behindLip(p)-.9f) : -1.f;});
        flat(gold,[](V3 p,V3){return onFin(p) ? p.z-2.95f : -1.f;});
        flat(white,[](V3 p,V3){return onFin(p) ? span(p.z,2.70f,2.85f) : Nowhere;});
    }
}

struct Look {std::string_view number,house; Mat ink; Mat glow;};
constexpr std::array<Look,LiveryCount> Looks{{
    {"SC 04","HELIX",{0x2c3742,.5f},tracer},
    {"13","REAPER",{0xe2d9c2,.5f},lit(0x9dff43,1.7f)},
    {"SG 27","SALTGLASS",{0xf0eee6,.5f},lit(0xffc061,.9f)},
    {"8","KILN RACING",{0x17181b,.4f},lit(0xfff3da,1.6f)},
    {"5","PORT SABLE",{0xf1f1ea,.4f},lit(0xffc933,1.8f)}
}};

void lettering(Aircraft& plane,int livery,int detail) {
    if (detail==2) return;
    const Look& look=Looks[std::size_t(livery)];
    Geo g{plane.body};
    for (float side : {-1.f,1.f}) {
        const bool port=side<0;
        const auto wing=[&](float x,float y) {
            const float s=sat((std::abs(y)-1.48f)/5.98f);
            V3 p=sail(sat((x-wingAft(s))/(wingFore(s)-wingAft(s))),s,1);
            return V3{p.x,side*p.y,p.z};
        };
        // The numbers climb along the sweep, well ahead of the hinges.
        const float size=livery==3 ? .72f : livery==4 ? .62f : .40f,step=side*.60f*size;
        const V2 at=livery==1 ? V2{.66f,4.60f} : V2{1.42f,4.85f},run=unit(V2{.835f,.55f}),rise{run.y,-run.x};
        const auto along=[&](float a,float b){const V2 q=at+run*a+rise*b; return wing(q.x,q.y);};
        script(g,along,!port,{0,0},{step,0},{0,size},look.number,detail && livery==3 ? Mat{0xf0eee6,.4f} : look.ink,detail ? 2 : 4,.014f);
        const auto fin=[&](float a,float s){V3 p=finlet((a-3.12f-1.26f*(1-s)-.42f*s*(1-s))/(.56f+.85f*(1-s)-.11f*s*(1-s)),s,-1); p.y*=side; return p;};
        if (livery!=3) script(g,fin,!port,{4.30f,.52f},{side*.115f,0},{0,.09f},look.number,look.ink,2,.012f);
        if (detail) continue;
        const auto shoulder=[&](float x,float v){V3 p=casing(x,3,v); p.y*=side; return p;};
        const auto flank=[&](float x,float v){V3 p=casing(x,2,v); p.y*=side; return p;};
        script(g,shoulder,!port,{-.42f,.50f},{side*.155f,0},{0,.44f},look.house,look.ink,2,.014f);
        script(g,flank,!port,{1.95f,.62f},{side*.058f,0},{0,.085f},"DANGER",{0xd23a20,.5f},2,.012f);
        script(g,flank,!port,{1.95f,.47f},{side*.044f,0},{0,.066f},"ION INTAKE",{0xd23a20,.5f},2,.012f);
        script(g,flank,!port,{-.95f,.55f},{side*.036f,0},{0,.055f},"EXTERNAL POWER 270 V",look.ink,2,.012f);
        const auto nose=[&](float x,float v){V3 p=fuselage(x,0,v); p.y*=side; return p;};
        script(g,nose,port,{4.05f,.90f},{side*.042f,0},{0,-.045f},"RESCUE",{0xd2901c,.5f},2,.012f);
        script(g,[&](float a,float b){return wing(b,side*a);},!port,{2.95f,-.62f},{side*.05f,0},{0,.075f},"NO STEP",look.ink,2,.014f);
    }
}

} // namespace

void scythe(Aircraft& plane,Mat paint,int livery,int detail) {
    Mesh half,sheet;
    Geo g{half};
    hull(g,paint,livery==1 ? paint : gunmetal,livery ? paint : titanium,detail);
    duct(g,paint,detail);
    if (detail<2) {
        if (!detail) groove({half},underside,true,{{5.83f,.005f},{3.78f,.005f}},.009f); // Goes with the door.
        wheelBay(plane,half,{3.78f,0},{5.83f,.33f},1.3f,.72f,Primer);
        wheelBay(plane,half,{-1.63f,1.05f},{.43f,1.64f},1.15f,.86f,Primer);
        airbrake(plane,half,detail);
    }
    canopy(g,paint,detail);
    blades(plane,g,paint,detail);
    if (!detail) {
        panels(g,paint,livery!=1);
        plumbing(g,{3.78f,0,1.18f},{5.83f,.33f,1.90f});
        plumbing(g,{-1.63f,1.05f,1.02f},{.43f,1.64f,1.88f});
    }
    mirrorBody({plane.body},half);
    if (!detail) centre({plane.body});
    scheme(plane,paint,livery,detail);
    lettering(plane,livery,detail);
    if (livery) refinish(plane,tracer.color,Looks[std::size_t(livery)].glow);
    if (!detail) flightDeck({plane.body,pose(ScytheFit.eye,0)},Looks[std::size_t(livery)].glow.color,.40f);
    for (float side : {-1.f,1.f}) {
        const Mat lens=glass(side>0 ? 0x179e79 : 0xce251d,.27f);
        Geo{plane.body}.ellipsoid({5.65f,side*7.46f,2.16f},{.165f,.07f,.068f},lens,detail==0 ? 16 : detail==1 ? 6 : 3,detail==0 ? 8 : detail==1 ? 3 : 2);
    }
}

constinit const Fittings ScytheFit{{5.45f,0,1.53f},{{{-6.50f,1.20f,1.96f}}},.23f,{5.65f,7.46f,2.16f},{-6.4f,0,1.95f},
    {4.90f,0,3.04f},{0,1.42f,1.43f},.29f,.38f,.74f,0xe5edf0,0xff4916,scythe,{2.87f,4.74f,1.93f},
    {},{},{0x1c1d22,0x8b9784,0xc4271e,0x1b469b}};

} // namespace night

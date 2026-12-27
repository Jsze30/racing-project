#include "NSAircraft.h"
#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat titanium=steel(0x8795a1,.29f), edge=steel(0xc1cbd0,.21f), gunmetal=steel(0x3b4653,.35f);
constexpr Mat joint{0x121923,.55f,.22f}, throat{0x05090e,.88f}, tracer=lit(0xff421b,1.75f);

// A flat keel is interrupted by a well deep enough for the axle to swing aft.
// The nose well ends at the mirror plane.
void scytheWell(Geo g,float aft,float fore,float inner,float outer,float floor,float roof,int detail) {
    const V3 a{aft,inner,floor},b{fore,inner,floor},c{fore,outer,floor},d{aft,outer,floor};
    const V3 h=Up*(roof-floor);
    g.quad(a+h,d+h,c+h,b+h,throat);
    g.quad(a,d,d+h,a+h,gunmetal);
    g.quad(c,b,b+h,c+h,gunmetal);
    g.quad(d,c,c+h,d+h,joint);
    if (inner>0) g.quad(b,a,a+h,b+h,joint);
    if (detail==0) {
        for (int i=0;i<5;++i) {
            const float x=lerp(aft,fore,(i+.5f)/5);
            g.box({x,outer-.009f,(floor+roof)*.5f},{.043f,.026f,roof-floor-.05f},titanium);
        }
        g.box({(aft+fore)*.5f,outer+.018f,floor},{fore-aft,.036f,.019f},edge);
    }
}

void scytheHull(Geo g,Mat paint,int detail) {
    Mat under=paint;
    under.color=tint(paint.color,.68f);
    // Broad, nearly level shoulders meet in a narrow crease along the nose.
    const auto body=[](float x,int band,float t) {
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
    };
    const int arc=detail==0 ? 12 : detail==1 ? 7 : 4;
    const auto run=[&](float x0,float x1,int steps,Mat top,Mat side,bool bay=false) {
        for (int band=0;band<4;++band) {
            const int count=band==0 ? arc : band==2 ? arc/2 : 1;
            const Mat finish=band==0 ? top : band==1 ? side : under;
            skin(g,finish,steps,count,[&](float u,float v) {
                if (bay && band==3) v=lerp(.85f,1.f,v);
                return body(lerp(x0,x1,u),band,v);
            },band==3);
        }
    };
    const int n=detail==0 ? 8 : detail==1 ? 4 : 2;
    run(-5.8f,-4.6f,n,titanium,gunmetal);
    run(-4.6f,1.8f,3*n,paint,gunmetal);
    run(1.8f,3.75f,n,paint,joint);
    run(3.75f,5.85f,n,paint,gunmetal,true);
    run(5.85f,7.72f,n,paint,gunmetal);
    run(7.72f,7.753f,1,joint,joint);
    run(7.753f,9.84f,n,under,titanium);
    run(9.84f,10.1f,3,edge,edge);
    scytheWell(g,3.75f,5.85f,0,.34f,1.18f,1.94f,detail);
    for (float x : {-5.8f,10.1f}) {
        const V3 center=lerp(body(x,0,0),body(x,3,0),.5f);
        for (int band=0;band<4;++band) {
            const int count=band==0 ? arc : band==2 ? arc/2 : 1;
            for (int j=0;j<count;++j) {
                V3 a=body(x,band,float(j)/count),b=body(x,band,float(j+1)/count);
                if ((x>0)!=(band==3)) std::swap(a,b);
                g.tri(center,a,b,titanium);
            }
        }
    }
    if (detail<2) {
        skin(g,tracer,n*3,1,[&](float u,float v) {
            return body(lerp(2.98f,7.18f,u),1,.08f+.093f*v)+V3{0,.009f,0};
        });
        // A pair of flush cooling grilles tapers toward the tail.
        const auto grille=[&](float u,float v) {
            const float x=lerp(-3.99f,.96f,u);
            return body(x,0,lerp(.055f,.29f,v)*(.56f+.44f*u))+Up*.012f;
        };
        skin(g,joint,4*n,4,grille);
        for (int i=0;i<13;++i) {
            skin(g,i<4 ? titanium : gunmetal,2,4,[&](float u,float v) {
                return grille((i+.19f+.51f*u+.21f*v)/13,v)+Up*(.009f+.03f*(1-u));
            });
        }
    }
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
            const float span=bubble(x,1).y,width=span/body(x,0,1).y;
            V3 p=body(x,0,v*width*(.70f+.29f*width));
            const V3 roof=bubble(x,std::asin(sat(p.y/span))*2/Pi);
            p.z=std::min(p.z+.018f,roof.z-.012f);
            return p;
        };
        skin(g,joint,36,8,deck);
        skin(g,gunmetal,24,2,[&](float u,float v){
            return deck(.115f+.64f*u,.73f+.145f*v)+Up*(.059f-.044f*v);
        });
        for (int i=0;i<4;++i) {
            const float a=.135f+.043f*i;
            skin(g,titanium,1,3,[&](float u,float v){
                return deck(a+.019f*u,.60f*v)+Up*(.062f-.05f*u);
            });
        }
    }
    const auto canopy=[&](float start,float end,Mat m,int steps) {
        const auto bow=[](float x,float v) {
            return x+v*v*(x<3 ? -.52f : x<6 ? .54f : 0.f);
        };
        const auto point=[&](float u,float v){return bubble(lerp(bow(start,v),bow(end,v),u),v);};
        skin(g,m,steps,arc,[&](float u,float v){return point(u,.84f*v);});
        skin(g,joint,steps,2,[&](float u,float v){return point(u,.84f+.065f*v);});
        skin(g,titanium,steps,2,[&](float u,float v){return point(u,.905f+.095f*v);});
    };
    canopy(1.1f,2.59f,paint,n);
    canopy(2.59f,2.73f,gunmetal,2);
    Mat smoke=clear(92);
    smoke.color=0x101d2e;
    canopy(2.73f,4.7f,detail ? glass(0x101a26,.59f) : smoke,n*2);
    canopy(4.7f,5.48f,detail ? glass(0x101a26,.59f) : smoke,n);
    canopy(5.48f,5.55f,titanium,2);
    smoke.color=0x172936;
    canopy(5.55f,7.35f,detail ? glass(0x172433,.52f) : smoke,n*2);
}

// Follow the same eight chines from the inlet lip to the pitched nozzle
// petals. In cross-section the first edge runs outboard across the keel.
void scytheDuct(Geo g,Mat paint,int detail) {
    constexpr V2 corners[]={{-.66f,-1},{.66f,-1},{1,-.44f},{1,.39f},
                            {.64f,1},{-.64f,1},{-1,.39f},{-1,-.44f}};
    const auto casing=[&](float x,int i,float v) {
        const V2 q=lerp(corners[i],corners[(i+1)%8],v);
        const float y=section(x,{{-6.5f,1.2f},{-4,1.24f},{-1.65f,1.28f},{.45f,1.28f},{2.85f,1.68f}});
        const float w=section(x,{{-6.5f,.82f},{-5.35f,.91f},{-1.65f,1},{.45f,1},{2.85f,.74f}});
        const float top=section(x,{{-6.5f,2.27f},{-5.35f,2.48f},{-2,2.76f},{.45f,2.7f},{2.85f,2.51f}});
        const float base=section(x,{{-6.5f,1.65f},{-5.35f,1.44f},{-1.65f,1.02f},{.45f,1.02f},{2.85f,1.33f}});
        const float rake=smooth(.45f,2.85f,x)*(.27f*q.y-.22f*q.x);
        return V3{x+rake,y+w*q.x,lerp(base,top,.5f+.5f*q.y)};
    };
    const int n=detail==0 ? 8 : detail==1 ? 4 : 2;
    const auto shell=[&](float x0,float x1,int steps,Mat m,bool panels=false,bool bay=false) {
        for (int i=0;i<8;++i) {
            const auto strip=[&](float v0,float v1,Mat finish) {
                skin(g,finish,steps,1,[&](float u,float v) {
                    return casing(lerp(x0,x1,u),i,lerp(v0,v1,v));
                },true);
            };
            if (bay && i==0) {
                strip(0,(1.01f-.62f)/1.32f,gunmetal);
                strip((1.83f-.62f)/1.32f,1,gunmetal);
            } else if (panels && i==4) {
                strip(0,.71f,m);
                strip(.71f,.74f,tracer);
                strip(.74f,1,gunmetal);
            } else {
                strip(0,1,panels && i<2 ? gunmetal : m);
            }
        }
    };
    shell(-6.5f,-6.43f,1,edge);
    shell(-6.43f,-5.68f,n,gunmetal);
    shell(-5.68f,-5.59f,1,joint);
    shell(-5.59f,-5.36f,3,titanium);
    shell(-5.36f,-4.45f,n,gunmetal);
    shell(-4.45f,-4.39f,1,joint);
    Mat shield=paint;
    shield.color=mixColor(paint.color,0x576477,.22f);
    shield.rough=.43f;
    shell(-4.39f,-3.72f,n,shield,true);
    shell(-3.72f,-3.68f,1,joint);
    shell(-3.68f,-1.65f,n*2,paint,true);
    shell(-1.65f,.45f,n,paint,true,true);
    shell(.45f,2.71f,n*2,paint,true);
    shell(2.71f,2.85f,3,titanium);
    scytheWell(g,-1.65f,.45f,1.01f,1.83f,1.02f,1.94f,detail);

    for (bool intake : {false,true}) {
        const float x=intake ? 2.85f : -6.5f;
        const V3 center=intake ? V3{x,1.68f,1.92f} : V3{x,1.2f,1.96f};
        const auto opening=[&](int i,float depth) {
            const V2 q=corners[i];
            const float rake=intake ? .27f*q.y-.22f*q.x : 0.f;
            const float scale=1-.24f*depth;
            return center+V3{rake*scale+(intake ? -1.12f : .84f)*depth,
                             scale*q.x*(intake ? .61f : .74f),scale*q.y*(intake ? .48f : .23f)};
        };
        for (int i=0;i<8;++i) {
            const int j=(i+1)%8;
            const int a=intake ? i : j,b=intake ? j : i;
            g.quad(casing(x,a,0),casing(x,b,0),opening(b,0),opening(a,0),edge);
            const auto lining=[&](float d0,float d1,Mat m) {
                g.quad(opening(a,d0),opening(b,d0),opening(b,d1),opening(a,d1),m);
            };
            lining(0,.055f,edge);
            lining(.055f,.16f,intake ? gunmetal : steel(0x67594f,.46f));
            lining(.16f,.22f,intake ? joint : gunmetal);
            lining(.22f,1,joint);
            g.tri(center+V3{intake ? -1.12f : .84f,0,0},opening(a,1),opening(b,1),throat);
        }
        if (detail<2) {
            // Recessed guide vanes sit behind the sloping intake cheek.
            const int count=intake ? 5 : 9;
            for (int k=1;k<=count;++k) {
                const float t=float(k)/(count+1);
                V3 a=lerp(opening(0,.48f),opening(1,.48f),t);
                V3 b=lerp(opening(5,.48f),opening(4,.48f),t);
                const V3 rake{0,.047f*(1-2*t),0};
                const V3 back{intake ? -.185f : .178f,.052f,0};
                g.quad(a,b+rake,b+rake+back,a+back,gunmetal);
                g.beam(a,b+rake,.026f,.025f,intake ? titanium : steel(0xa4876d,.42f));
            }
        }
    }
    if (detail==2) return;
    // Segmented heat shields with scalloped trailing edges and a cooler
    // bank of flush louvers just ahead of the hot section.
    for (int i : {0,4}) {
        const V3 lift=i==4 ? Up : -Up;
        for (int k=0;k<9;++k) {
            const auto petal=[&](float u,float v) {
                const float aft=-6.48f+.12f*std::abs(v-.5f);
                return casing(lerp(aft,-5.74f,u),i,(k+.025f+.95f*v)/9)+lift*(.012f+.032f*u);
            };
            const Mat tile=k%2 ? steel(0x81796e,.36f) : steel(0x746e69,.39f);
            skin(g,tile,4,2,[&](float u,float v){return petal(.89f*u,v);},true);
            skin(g,titanium,1,2,[&](float u,float v){return petal(.89f+.11f*u,v);},true);
            for (float end : {0.f,1.f}) {
                skin(g,joint,2,1,[&](float u,float v){return petal(end,u)-lift*((.014f+.032f*end)*v);},end==0);
                skin(g,gunmetal,4,1,[&](float u,float v){return petal(u,end)-lift*((.014f+.032f*u)*v);},end==1);
            }
        }
    }
    for (int k=0;k<6;++k) {
        const float x=-5.31f+k*.14f;
        skin(g,throat,2,1,[&](float u,float v){return casing(x+.102f*u,4,.08f+.78f*v)+Up*.009f;},true);
        skin(g,titanium,1,1,[&](float u,float v){return casing(x+.055f+.061f*u,4,.08f+.78f*v)+Up*(.04f-.033f*u);},true);
    }
}

// Chord runs aft to forward. On the fins the positive face turns inboard.
// Split each patch at the same stations on both faces and on its returns.
template<class Shape>
void scytheFoil(Geo g,Mat paint,int detail,const Shape& point,bool mainWing,bool fin) {
    Mat flap=paint;
    flap.color=mixColor(paint.color,0x687485,.38f);
    flap.rough=.44f;
    Mat leading=paint;
    leading.color=mixColor(paint.color,titanium.color,.23f);
    leading.rough=.22f;
    leading.metal=.47f;
    const int n=detail==0 ? 6 : detail==1 ? 3 : 1;
    const auto span=[&](float s0,float s1,int count,bool cut,bool tip) {
        const auto strip=[&](float a,float b,int steps,Mat top,Mat bottom) {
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
        strip(0,.032f,1,edge,titanium);
        strip(.032f,.21f,n,cut ? joint : flap,cut ? joint : gunmetal);
        strip(.21f,.229f,1,joint,joint);
        strip(.229f,.29f,2,gunmetal,gunmetal);
        strip(.29f,.311f,1,cut ? joint : tracer,mainWing ? tracer : titanium);
        strip(.311f,.78f,n*2,tip ? gunmetal : paint,tip ? gunmetal : flap);
        strip(.78f,.789f,1,cut ? joint : titanium,titanium);
        strip(.789f,.961f,n,tip ? tracer : leading,tip ? tracer : flap);
        strip(.961f,1,detail==0 ? 5 : 2,titanium,titanium);
        for (float chord : {0.f,1.f}) {
            skin(g,chord==0 ? gunmetal : edge,count,1,[&](float u,float v) {
                return point(chord,lerp(s0,s1,u),2*v-1);
            },chord==0);
        }
    };
    if (mainWing) {
        span(0,.208f,n*2,false,false);
        span(.208f,.214f,1,true,false);
        span(.214f,.543f,n*2,false,false);
        span(.543f,.549f,1,true,false);
        span(.549f,.884f,n*2,false,false);
        span(.884f,.89f,1,true,false);
        span(.89f,1,n,false,false);
    } else if (fin) {
        span(0,.84f,n*2,false,false);
        span(.84f,.875f,1,true,true);
        span(.875f,1,n,false,false);
    } else {
        span(0,1,n*2,false,false);
    }
    if (detail==2 || !mainWing) return;

    // Hinge shoes and flush inspection covers follow the local twist.
    for (float s : {.245f,.505f,.59f,.84f}) {
        const V3 at=point(.22f,s,-1);
        g.ellipsoid(at,{.23f,.053f,.058f},gunmetal,detail ? 6 : 12,detail ? 3 : 6);
        if (detail==0) {
            g.tube(at+V3{0,-.065f,-.018f},at+V3{0,.065f,-.018f},.029f,titanium,8);
        }
    }
    for (float s : {.28f,.66f}) {
        const auto hatch=[&](float a,float b,float c,float d,Mat m,float rise) {
            skin(g,m,n,3,[&](float u,float v) {
                return point(lerp(a,b,u),s+lerp(c,d,v),1)+Up*rise;
            });
        };
        hatch(.47f,.675f,0,.045f,gunmetal,.008f);
        hatch(.478f,.667f,.002f,.043f,flap,.012f);
    }
}

void scytheBlades(Geo g,Mat paint,int detail) {
    const auto foil=[](float u) {
        return section(u,{{0,.08f},{.21f,.52f},{.31f,.72f},{.63f,1},{.85f,.84f},{.96f,.49f},{1,.105f}});
    };
    const auto wing=[&](float u,float s,float side) {
        // The rear spar bends into the tip faster than the leading edge,
        // pinching the outermost panel into a narrow hooked blade.
        const float aft=section(s,{{0,-5.49f},{.20f,-4.05f},{.65f,.84f},{.89f,3.15f},{1,4.36f}});
        const float fore=section(s,{{0,-.68f},{.20f,.06f},{.65f,3.36f},{.89f,5.08f},{1,5.91f}});
        const float z=section(s,{{0,2.19f},{.20f,2.31f},{.72f,1.78f},{.89f,1.85f},{1,2.09f}});
        const float depth=lerp(.235f,.073f,s);
        const float camber=.046f*(1-s)*4*u*(1-u)+lerp(.105f,.018f,s)*(u-.5f);
        return V3{lerp(aft,fore,u),lerp(1.48f,7.46f,s),z+camber+side*depth*foil(u)};
    };
    scytheFoil(g,paint,detail,wing,true,false);

    const auto canard=[&](float u,float s,float side) {
        const float aft=lerp(3.42f,2.44f,s),fore=lerp(6.04f,3.16f,s)+.13f*s*(1-s);
        const float z=2.12f+.3f*s-.12f*s*s+.066f*(u-.5f);
        return V3{lerp(aft,fore,u),lerp(.43f,3.71f,s),z+side*lerp(.128f,.042f,s)*foil(u)};
    };
    scytheFoil(g,paint,detail,canard,false,false);

    const auto fin=[&](float u,float s,float side) {
        const float aft=lerp(4.38f,3.12f,s)+.42f*s*(1-s);
        const float fore=lerp(5.79f,3.68f,s)+.31f*s*(1-s);
        return V3{lerp(aft,fore,u),lerp(7.4f,7.886f,s)-side*lerp(.085f,.014f,s)*foil(u),
                  lerp(2.045f,3.9f,s)};
    };
    scytheFoil(g,paint,detail,fin,false,true);
    g.ellipsoid({5.13f,7.397f,2.09f},{.776f,.108f,.117f},gunmetal,detail ? 10 : 20,detail ? 5 : 10);
    if (detail<2) {
        // Two fine cuts across the outer panel pick up the fin's rake.
        for (float s : {.918f,.939f}) {
            skin(g,gunmetal,5,1,[&](float u,float v) {
                return wing(.34f+.40f*u,s+.023f*u+.008f*v,1)+Up*.008f;
            });
        }
    }
}

} // namespace

void scythe(Geo g,Mat paint,int detail) {
    Mesh half;
    scytheHull({half},paint,detail);
    scytheDuct({half},paint,detail);
    scytheBlades({half},paint,detail);
    mirrorBody(g,half);
    for (float side : {-1.f,1.f}) {
        const Mat lens=glass(side>0 ? 0x179e79 : 0xce251d,.27f);
        g.ellipsoid({5.65f,side*7.46f,2.16f},{.165f,.07f,.068f},lens,detail ? 8 : 16,detail ? 4 : 8);
    }
}

} // namespace night

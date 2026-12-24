#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat Shadow{0x080b10, .84f};
constexpr Mat Carbon{0x1a2028, .34f, .29f};
constexpr Mat Gunmetal = steel(0x48505b);
constexpr Mat Seal = rubber(0x111419);
constexpr float Tail = -2.32f, Nose = 2.16f, Sill = .145f;

// Slope-limited cubic through the measured stations. Flat tangents at a
// change of slope keep the wheel crowns inside the nominal envelope.
template<std::size_t N>
float profile(float x, const V2 (&p)[N]) {
    std::size_t i = 0;
    while (i+2 < N && x > p[i+1].x) ++i;
    auto slope = [&](std::size_t j) {
        V2 d = p[j+1]-p[j];
        return d.y/d.x;
    };
    auto tangent = [&](std::size_t j) {
        if (j == 0) return slope(0);
        if (j+1 == N) return slope(N-2);
        float a = slope(j-1), b = slope(j);
        return a*b > 0 ? 2*a*b/(a+b) : 0.f;
    };
    float h = p[i+1].x-p[i].x, t = sat((x-p[i].x)/h);
    return lerp(p[i].y,p[i+1].y,t*t*(3-2*t)) +
           h*t*(1-t)*((1-t)*tangent(i)-t*tangent(i+1));
}

float width(float x) {
    return profile(x, {{Tail,.931f},{-2.03f,.964f},{-1.32f,.980f},{-.91f,.959f},
                       {-.38f,.881f},{-.04f,.860f},{.39f,.875f},{.96f,.938f},
                       {1.33f,.955f},{1.79f,.936f},{Nose,.874f}});
}

float shoulder(float x) {
    return profile(x, {{Tail,.774f},{-2.15f,.795f},{-1.43f,.869f},{-1.18f,.861f},
                       {-.73f,.799f},{-.28f,.757f},{.44f,.717f},{.82f,.756f},
                       {1.24f,.815f},{1.43f,.807f},{1.78f,.725f},{Nose,.540f}});
}

float crown(float x) {
    return profile(x, {{Tail,.793f},{-2.19f,.773f},{-1.86f,.769f},{-.90f,.786f},
                       {-.30f,.766f},{.89f,.741f},{1.25f,.674f},{1.87f,.543f},{Nose,.473f}});
}

float sweep(float x, float t) {
    float t2 = t*t, t4 = t2*t2, t8 = t4*t4;
    return x + smooth(-1.86f,Tail,x)*(.014f*t2+.106f*t8*t8)
             - smooth(1.73f,Nose,x)*(.089f*t2+.135f*t4*t2);
}

V3 flank(float x, float z) {
    float h = sat((z-Sill)/(shoulder(x)-Sill));
    float crease = .74f-.065f*x;
    float tuck = .048f*smooth(.25f,0,h) + .014f*smooth(.93f,1,h);
    tuck += (.025f+.047f*smooth(.94f,.25f,std::abs(x))) *
            smooth(.04f,.42f,h)*smooth(crease,crease-.25f,h);
    return {sweep(x,1),width(x)-tuck,z};
}

V3 deck(float x, float t) {
    float h = shoulder(x), mid = crown(x);
    float bulge = smooth(.325f,.868f,t);
    float roll = smooth(.765f,.92f,t)-smooth(.92f,1,t);
    float relief = smooth(.7f,1.2f,std::abs(x))*smooth(2.21f,1.66f,std::abs(x));
    return {sweep(x,t), (width(x)-.014f)*t,
            lerp(mid,h,bulge)+(.023f+.017f*relief)*roll-.026f*t*t*(1-bulge)};
}

// Author the right half once. UVs accumulate distance in meters along each rail.
template<class SurfaceFn>
void skin(Geo g, float winding, Mat mat, int nu, int nv, SurfaceFn at) {
    const auto first = static_cast<std::uint32_t>(g.mesh.vertices.size());
    const auto stride = static_cast<std::uint32_t>(nu+1);
    for (int j=0; j<=nv; ++j) {
        float v = float(j)/nv;
        float along = 0;
        for (int i=0; i<=nu; ++i) {
            float u = float(i)/nu;
            V3 p = at(u,v);
            V3 du = at(std::min(1.f,u+.001f),v)-at(std::max(0.f,u-.001f),v);
            V3 dv = at(u,std::min(1.f,v+.001f))-at(u,std::max(0.f,v-.001f));
            V3 n = unit(cross(unit(du),unit(dv))*winding,Up);
            const auto k = first+j*stride+i;
            V3 world = g.frame.point(p);
            if (i) along += len(world-g.mesh.vertices[k-1].p);
            float across = 0;
            if (j) {
                const auto& prev = g.mesh.vertices[k-stride];
                across = prev.uv.y+len(world-prev.p);
            }
            g.vertex(p,n,{along,across},mat);
            if (!i || !j) continue;
            auto a = k-stride-1, b = k-stride, c = k-1;
            if (winding < 0) std::swap(b,c);
            g.face(a,b,k);
            g.face(a,k,c);
        }
    }
}

V2 perimeter(int edge,float t) {
    return std::array{V2{t,0},V2{1,t},V2{1-t,1},V2{0,1-t}}[edge];
}

template<class RailA, class RailB>
void join(Geo g, float winding, Mat m, int count, RailA a, RailB b) {
    skin(g,winding,m,count,1,[&](float u,float v) { return lerp(a(u),b(u),v); });
}

void arch(Geo g, const Spec& s, bool front) {
    float axle = (front ? .5f : -.5f)*s.wheelbase;
    float r = front ? s.frontRadius : s.rearRadius;
    float a = r+(front ? .059f : .039f), b = r+.059f;
    float center = r+.044f;
    auto rim = [&](float u,float offset) {
        float angle = Pi*u;
        float rise = std::sin(angle);
        auto p=flank(axle+(a+offset)*lerp(-std::cos(angle),2*u-1,.034f),center+(b+offset)*rise);
        p.z -= (front ? .023f : .036f)*rise*rise;
        return p;
    };
    auto lining = [&](auto edge,int count) {
        auto fold = [&](float u) {
            float rise=std::sin(Pi*u);
            return edge(u)+V3{0,-.009f,(front ? .023f : .036f)*rise*rise};
        };
        auto inside = [&](float u) {
            auto p = edge(u);
            p.y = front ? .455f : .572f;
            p.z = std::min(fold(u).z,deck(p.x,p.y/(width(p.x)-.014f)).z-.012f);
            return p;
        };
        join(g,1,lacquer(s.color),count,edge,fold);
        skin(g,1,Seal,count,4,[&](float u,float v) {
            auto p = lerp(fold(u),inside(u),v);
            p.z = std::min(fold(u).z,deck(p.x,p.y/(width(p.x)-.014f)).z-.012f);
            return p;
        });
        auto base = [&](float u) { auto p=inside(u); p.z=.116f; return p; };
        join(g,1,Shadow,count,inside,base);
    };
    constexpr int steps = 44;
    auto lip = [&](float u) { return rim(u,0); };
    lining(lip,steps);
    skin(g,-1,lacquer(s.color),steps,3,[&](float u,float v) {
        auto p = rim(u,.015f*v);
        p.y += .002f*std::sin(Pi*v);
        return p;
    });
    skin(g,-1,lacquer(s.color),steps,7,[&](float u,float v) {
        V3 p = rim(u,.015f);
        return flank(p.x,lerp(p.z,shoulder(p.x),v));
    });
    for (float end : {-1.f,1.f}) {
        auto upright = [&](float u,float v) {
            return flank(axle+end*(a+.015f*v),lerp(Sill,center,end<0 ? u : 1-u));
        };
        auto edge = [&](float u) { return upright(u,0); };
        auto fold = [&](float u) { return edge(u)-V3{0,.009f,0}; };
        auto inner = [&](float u) { auto p=edge(u); p.y=(front ? .455f : .572f); return p; };
        skin(g,-1,lacquer(s.color),8,2,upright);
        join(g,1,lacquer(s.color),8,edge,fold);
        join(g,1,Seal,8,fold,inner);
    }
}

V3 sidePoint(float x,float h) {
    return flank(x,lerp(Sill,shoulder(x),h));
}

void doors(Geo g,const Spec& s,float rear,float front) {
    Mat paint = lacquer(s.color);
    auto back = [](float h) { return -.69f+.36f*smooth(.07f,.85f,h)-.065f*h; };
    auto hinge = [](float h) { return .583f+.133f*h+.017f*std::sin(Pi*h); };
    auto seam = [&](auto edge) {
        skin(g,-1,Seal,1,24,[&](float u,float v) {
            auto p = sidePoint(edge(v)+.003f*(u-.5f),v);
            p.y -= .002f;
            return p;
        });
        for (float d : {-1.f,1.f}) {
            skin(g,d,paint,24,2,[&](float u,float v) {
                auto p = sidePoint(edge(u)+d*(.0015f+.002f*v),u);
                p.y -= .002f*(1-v)*(1-v);
                return p;
            });
        }
    };
    seam(back);
    seam(hinge);
    skin(g,-1,paint,20,24,[&](float u,float v) {
        return sidePoint(lerp(back(v)+.0035f,hinge(v)-.0035f,u),v);
    });
    skin(g,-1,paint,6,24,[&](float u,float v) {
        return sidePoint(lerp(hinge(v)+.0035f,front,u),v);
    });

    // Leave a triangular opening behind the door. Its inner wall turns the
    // airstream toward the engine, behind the leading edge of the rear arch.
    auto intake = [&](float u,float v) {
        float h = lerp(.18f+.035f*u,.79f-.047f*u,v);
        return sidePoint(lerp(rear+.058f+.025f*v,back(h)-.049f,u),h);
    };
    for (int i=0; i<4; ++i) {
        auto mouth = [&](float t) {
            auto p = perimeter(i,t);
            return intake(p.x,p.y);
        };
        auto panel = [&](float t) {
            switch (i) {
                case 0: return sidePoint(lerp(rear,back(0)-.0035f,t),0);
                case 1: return sidePoint(back(t)-.0035f,t);
                case 2: return sidePoint(lerp(back(1)-.0035f,rear,t),1);
                default: return sidePoint(rear,1-t);
            }
        };
        auto cove = [&](float t) { return mouth(t)+V3{-.011f,-.026f,0}; };
        auto throat = [&](float t) {
            V3 p=mouth(t);
            return V3{-.855f+.28f*(p.x-rear),.668f,lerp(.468f,p.z,.81f)};
        };
        int count = i%2 ? 24 : 8;
        join(g,1,paint,count,mouth,panel);
        join(g,-1,paint,count,mouth,cove);
        join(g,-1,Carbon,count,cove,throat);
    }
    skin(g,-1,Shadow,8,12,[&](float u,float v) {
        auto p=intake(u,v);
        return V3{-.855f+.28f*(p.x-rear),.668f,lerp(.468f,p.z,.81f)};
    });
    for (int j=0;j<3;++j) {
        float h=.37f+.16f*j;
        skin(g,-1,Gunmetal,10,2,[&](float u,float v) {
            auto p = intake(u,h);
            return p+V3{-.023f*v,-.016f-.078f*v,.025f*v};
        });
    }
    V3 grip=sidePoint(-.23f,.858f);
    g.ellipsoid(grip,{.085f,.008f,.013f},Seal,14,6);
    g.ellipsoid(grip+V3{0,.006f,.002f},{.073f,.006f,.008f},paint,14,6);
}

void lowerBody(Geo g,const Spec& s) {
    const float axle = s.wheelbase*.5f;
    const float rear = s.rearRadius+.054f, front = s.frontRadius+.074f;
    arch(g,s,false);
    arch(g,s,true);
    doors(g,s,-axle+rear,axle-front);
    for (auto limits : {V2{Tail,-axle-rear},V2{axle+front,Nose}}) {
        skin(g,-1,lacquer(s.color),16,20,[&](float u,float v) {
            return sidePoint(lerp(limits.x,limits.y,u),v);
        });
    }
    for (auto limits : {V2{Tail,-axle-rear},V2{-axle+rear,axle-front},V2{axle+front,Nose}}) {
        auto rim = [&](float u) { return sidePoint(lerp(limits.x,limits.y,u),0); };
        auto edge = [&](float u) {
            auto p = rim(u);
            float flare = limits.x==Tail ? .016f : .038f;
            return p+V3{0,flare,-.003f-.006f*std::sin(Pi*u)};
        };
        auto bottom = [&](float u) { return edge(u)-Up*.034f; };
        auto floor = [&](float u) {
            auto p = bottom(u);
            p.y = limits.x==Tail ? lerp(.811f,.547f,u) : .444f;
            p.z = .108f;
            return p;
        };
        join(g,1,Carbon,24,rim,edge);
        join(g,1,Carbon,24,edge,bottom);
        join(g,1,Shadow,24,bottom,floor);
        if (limits.x==Tail) {
            auto inner = [&](float u) {
                V3 p=floor(u);
                p.z+=.055f-.032f*u;
                return p;
            };
            join(g,-1,Carbon,24,floor,inner);
        }
        for (float end : {0.f,1.f}) {
            auto a=edge(end), b=bottom(end), c=floor(end);
            auto d=V3{c.x,c.y,a.z};
            if (end==0) g.quad(a,b,c,d,Carbon);
            else g.quad(a,d,c,b,Carbon);
        }
    }
    g.quad({-2.17f,0,.108f},{-2.17f,.45f,.108f},{2.03f,.45f,.108f},{2.03f,0,.108f},Shadow);
}

constexpr float CabinBack=-.84f, CabinFront=.868f, Waist=.744f;

V3 coaming(float x,float t) {
    return deck(x,t*Waist/(width(x)-.014f));
}

V3 screenBase(bool front,float t) {
    float bow = (front ? .178f : -.106f)*(1-t*t);
    return coaming((front ? CabinFront : CabinBack)+bow,t);
}

void upperBody(Geo g, Mat paint) {
    skin(g,1,paint,52,9,[](float u,float v) {
        float x = lerp(CabinBack,CabinFront,u);
        return deck(x,lerp(Waist/(width(x)-.014f),1.f,v));
    });
    for (bool front : {false,true}) {
        float end = front ? Nose : Tail;
        float start = front ? CabinFront : CabinBack;
        auto hood = [&](float u,float v) {
            float x = lerp(start,end,u);
            float part = Waist/(width(start)-.014f);
            float bow = (front ? .178f : -.106f)*sat(1-v*v/(part*part));
            x += bow*(1-u);
            float t = lerp(v*Waist/((width(start+bow)-.014f)*part),v,u);
            return deck(x,t);
        };
        // One boundary rail at the corner of the windscreen.
        float part=Waist/(width(start)-.014f);
        skin(g,front ? 1 : -1,paint,32,17,[&](float u,float v) { return hood(u,v*part); });
        skin(g,front ? 1 : -1,paint,32,8,[&](float u,float v) { return hood(u,lerp(part,1.f,v)); });
        if (!front) continue;
        skin(g,1,Seal,32,1,[&](float u,float v) {
            return hood(.893f*u,.569f+.109f*u+.0035f*v)+Up*.0012f;
        });
        skin(g,1,Seal,1,18,[&](float u,float v) {
            return hood(.893f+.0025f*u,.681f*v)+Up*.0012f;
        });
    }
}

V3 roof(float u,float t) {
    float curve=4*u*(1-u);
    return {lerp(-.53f-.056f*(1-t*t),.074f+.106f*(1-t*t),u),
            t*(.557f+.017f*curve+.016f*u),
            1.139f+.031f*curve-.029f*t*t-.014f*t*t*t*t};
}

V3 windscreen(bool front,float t,float h) {
    float bow=h*(1-h);
    return lerp(screenBase(front,t),roof(front ? 1 : 0,t),h)
           + V3{front ? .083f : -.062f,.047f*t,front ? .165f : .084f}*bow;
}

V3 sideGlass(float u,float h) {
    auto a=windscreen(false,1,h), b=windscreen(true,1,h);
    auto base=coaming(lerp(CabinBack,CabinFront,u),1);
    auto top=roof(u,1);
    V3 lowerError=base-lerp(screenBase(false,1),screenBase(true,1),u);
    V3 upperError=top-lerp(roof(0,1),roof(1,1),u);
    return lerp(a,b,u)+lerp(lowerError,upperError,h)+V3{0,.118f*u*(1-u)*h*(1-h),0};
}

void canopy(Geo g, Mat paint) {
    constexpr Mat pane=glass(0x273945);
    skin(g,1,paint,16,16,roof);
    skin(g,-1,Shadow,8,8,[](float u,float v) { return roof(u,v)-Up*.011f; });
    for (bool front : {false,true}) {
        int sign = front ? 1 : -1;
        auto panel = [&](float t,float h) { return windscreen(front,t,h); };
        auto band = [&](float a,float b,float lo,float hi,Mat m,int nu,int nv) {
            skin(g,sign,m,nu,nv,[&](float u,float v) {
                return panel(lerp(a,b,u),lerp(lo,hi,v));
            });
        };
        band(0,1,0,.032f,Seal,20,1);
        band(0,1,.960f,1,Seal,20,1);
        band(0,.951f,.032f,.960f,pane,20,14);
        band(.951f,.970f,.032f,.960f,Seal,1,14);
        band(.970f,1,.032f,.960f,paint,2,14);
        skin(g,-sign,Seal,2,14,[&](float u,float v) {
            return panel(.951f+.049f*u,v)-V3{.004f*sign,.004f,.005f};
        });
        // Close the structural bulkheads against the lower seals. The
        // separate cockpit mesh meets these behind the dash and seat backs.
        auto flange = [&](float t) { return screenBase(front,t); };
        auto base = [&](float t) { return V3{front ? .761f : -.653f,.744f*t,.156f}; };
        join(g,-sign,Shadow,20,base,flange);
    }
    auto opening = [](float u,float v) {
        float h = lerp(.052f,.938f,v);
        float left = .103f-.026f*v+.032f*std::pow(2*v-1,6.f);
        float right = .968f-.025f*std::pow(2*v-1,6.f);
        return sideGlass(lerp(left,right,u),h);
    };
    auto inset = [&](float u,float v) { return opening(u,v)-V3{0,.008f,0}; };
    skin(g,-1,pane,24,14,inset);
    for (int j=0;j<4;++j) {
        auto rail = [&](float t) { auto p=perimeter(j,t); return opening(p.x,p.y); };
        auto outer = [&](float t) { auto p=perimeter(j,t); return sideGlass(p.x,p.y); };
        auto seal = [&](float t) { auto p=perimeter(j,t); return inset(p.x,p.y); };
        int n = j%2 ? 14 : 24;
        join(g,1,j==0 ? Carbon : paint,n,rail,outer);
        if (j!=0) {
            skin(g,-1,Seal,n,1,[&](float u,float v) {
                return lerp(rail(u),outer(u),v)-V3{0,.008f,0};
            });
        }
        join(g,-1,Seal,n,rail,seal);
    }
    skin(g,1,Shadow,24,1,[](float u,float v) {
        return lerp(V3{lerp(-.653f,.761f,u),.744f,.156f},sideGlass(u,0),v);
    });
    skin(g,-1,Carbon,1,14,[&](float u,float v) {
        return inset(.136f+.017f*u-.036f*v,v)+V3{0,.002f,0};
    });
}

void engineBay(Geo g,Mat paint) {
    // The rails are closed on all four sides, with daylight beneath the span.
    auto bridge = [](float u,float v) {
        float a=Tau*v;
        float lift = std::sin(Pi*u);
        float x=lerp(-1.986f,-.37f,u);
        float y=lerp(.738f,.519f,u)+.062f*lift;
        float z=lerp(.748f,1.039f,u)+.114f*lift;
        float dy=(.089f-.055f*u)*std::cos(a);
        float dz=(.029f+.038f*u+.009f*lift)*std::sin(a)-.36f*dy;
        return V3{x,y+dy,z+dz};
    };
    skin(g,-1,Carbon,32,18,bridge);
    skin(g,-1,paint,32,4,[&](float u,float v) {
        auto p=bridge(u,.051f+.127f*v);
        return p+V3{0,.0015f,.0015f};
    });
    for (float end : {0.f,1.f}) {
        V3 hub = (bridge(end,0)+bridge(end,.5f))*.5f;
        for (int i=0;i<18;++i) {
            auto a=bridge(end,float(i)/18), b=bridge(end,float(i+1)/18);
            if (!end) std::swap(a,b);
            g.tri(hub,a,b,Carbon);
        }
    }
    auto tray = [](float u,float v) {
        float x=lerp(-2.075f,-.958f,u);
        return deck(x,v*(.521f-.063f*u)/(width(x)-.014f))+Up*.006f;
    };
    skin(g,1,Shadow,22,10,tray);
    for (int i=0;i<8;++i) {
        float start = .016f+.121f*i;
        auto fin = [&](float u,float v) {
            return tray(start+.094f*u+.021f*v*v,.015f+.966f*v)
                   +Up*(.006f+.044f*(1-u)*(.95f-.47f*v*v));
        };
        skin(g,1,Carbon,3,12,fin);
        auto lip = [&](float t) { return fin(0,t); };
        auto fold = [&](float t) { return lip(t)+V3{.002f,0,-.006f}; };
        join(g,1,Gunmetal,12,lip,fold);
    }
    skin(g,1,Carbon,24,2,[&](float u,float v) {
        return tray(u,.019f*v)+Up*(.058f-.006f*v-.056f*std::pow(2*u-1,8.f));
    });
}

V3 fascia(float x,float t,float z) {
    return {sweep(x,t),flank(x,z).y*t,z};
}

void brow(Geo g,Mat paint,bool front) {
    float x=front ? Nose : Tail;
    float z=front ? .429f : .738f;
    skin(g,front ? 1 : -1,paint,32,6,[&](float u,float v) {
        V3 p=fascia(x,u,z), q=deck(x,u);
        V3 control={q.x,flank(x,q.z-.017f).y*u,q.z-.013f};
        return lerp(lerp(p,control,v),lerp(control,q,v),v);
    });
}

// A cut through the fascia, with a rolled painted edge, a full return and
// a dark radiator plane. Neither the lens nor the grille sits on the skin.
void recess(Geo g, Mat paint, float x, float low,float high,float depth,
            float bottomSpan,float topSpan) {
    int sign=x>0 ? 1 : -1;
    auto rim = [&](float u,float v) {
        return fascia(x,u*lerp(bottomSpan,topSpan,v),lerp(low,high,v));
    };
    auto inner = [&](float u,float v) {
        auto p = rim(u,v);
        p.x = lerp(x,p.x,sign>0 ? 1.f : .62f)-sign*depth;
        p.y *= .985f;
        p.z += .014f*(.5f-v);
        return p;
    };
    skin(g,sign,Shadow,24,4,inner);
    skin(g,sign,paint,6,8,[&](float u,float v) {
        return fascia(x,lerp(lerp(bottomSpan,topSpan,v),1.f,u),lerp(low,high,v));
    });
    for (int j=0;j<3;++j) {
        auto edge = [&](float t) { auto p=perimeter(j,t); return rim(p.x,p.y); };
        auto floor = [&](float t) { auto p=perimeter(j,t); return inner(p.x,p.y); };
        auto fold = [&](float t) { return lerp(edge(t),floor(t),.17f); };
        join(g,sign,paint,j==1 ? 8 : 24,edge,fold);
        join(g,sign,Carbon,j==1 ? 8 : 24,fold,floor);
    }
}

void grille(Geo g,float x,float span,float low,float high,float pitch) {
    for (int sign : {-1,1}) {
        for (float y=-.24f;y<span+.24f;y+=pitch) {
            auto line = [&](float t) { return y+sign*t*(high-low)*.76f; };
            float a=-y/(line(1)-y), b=(span-y)/(line(1)-y);
            if (a>b) std::swap(a,b);
            a=sat(a); b=sat(b);
            if (b-a<.01f) continue;
            auto bar = [&](float t,float offset) {
                return V3{x+.0011f*sign,line(t)+offset,lerp(low,high,t)};
            };
            if (x>0) g.quad(bar(a,0),bar(a,.003f),bar(b,.003f),bar(b,0),Gunmetal);
            else g.quad(bar(a,0),bar(b,0),bar(b,.003f),bar(a,.003f),Gunmetal);
        }
    }
}

void rearLamps(Geo g) {
    auto strip = [&](V2 a,V2 b,float height,Mat lens) {
        V2 dir2=unit(b-a), normal=right(dir2);
        auto point = [&](float u,float v,float w,float x) {
            V2 yz=lerp(a,b,u)+normal*(v-.5f)*w;
            return V3{x,yz.x,yz.y};
        };
        skin(g,-1,lens,1,1,[&](float u,float v) {return point(u,v,height,-2.290f);});
        for (int i=0;i<4;++i) {
            auto face = [&](float t) { auto p=perimeter(i,t); return point(p.x,p.y,height,-2.290f); };
            auto frame = [&](float t) {
                auto p=perimeter(i,t);
                V2 extension = dir2*((p.x-.5f)*.010f);
                return point(p.x,p.y,height+.012f,-2.282f)+V3{0,extension.x,extension.y};
            };
            auto back = [&](float t) { return frame(t)+V3{.046f,0,0}; };
            join(g,1,lens.glow ? Mat{0x8d100d,.19f,.36f} : Gunmetal,1,face,frame);
            join(g,1,Carbon,1,frame,back);
        }
    };
    constexpr Mat red=lit(0xff2011,3);
    strip({.455f,.695f},{.860f,.695f},.021f,red);
    strip({.455f,.634f},{.860f,.634f},.032f,{0x6b0d12,.18f,.44f});
    strip({.306f,.634f},{.401f,.634f},.026f,steel(0x68707a,.17f));
    strip({.382f,.658f},{.453f,.694f},.017f,red);
    strip({.401f,.667f},{.454f,.667f},.010f,red);
    strip({.454f,.667f},{.747f,.667f},.009f,red);
    for (int i=0;i<10;++i) {
        float y=.473f+i*.0405f;
        g.quad({-2.291f,y,.686f},{-2.291f,y,.704f},{-2.291f,y+.007f,.704f},
               {-2.291f,y+.002f,.686f},lit(0xff5c31,3));
    }
    // The center emblem folds around a narrow shadow gap.
    g.tri({-2.296f,.004f,.628f},{-2.292f,.004f,.672f},{-2.284f,.117f,.703f},steel(0xb1b7bb));
    g.tri({-2.296f,.004f,.628f},{-2.284f,.117f,.703f},{-2.278f,.073f,.654f},Gunmetal);
}

void exhaust(Geo g) {
    auto ring = [](float u,float radius,float x) {
        auto d=dir(u*Tau);
        return V3{x+.017f*d.x,.679f+1.31f*radius*d.x,.425f+radius*d.y};
    };
    auto shell = [&](float r0,float x0,float r1,float x1,Mat mat) {
        join(g,-1,mat,32,[&](float u){return ring(u,r0,x0);},
                         [&](float u){return ring(u,r1,x1);});
    };
    shell(.096f,-2.235f,.088f,-2.269f,steel(0x59565a));
    shell(.088f,-2.269f,.080f,-2.269f,steel(0x989491));
    shell(.080f,-2.269f,.078f,-2.222f,Shadow);
    shell(.068f,-2.217f,.065f,-2.297f,steel(0x91867c));
    shell(.065f,-2.297f,.062f,-2.300f,steel(0xe1d9d2));
    shell(.062f,-2.300f,.056f,-2.296f,steel(0xb8a698));
    shell(.056f,-2.296f,.052f,-2.266f,steel(0x453a38));
    shell(.052f,-2.266f,.048f,-2.238f,Shadow);
    for (int i=0;i<32;++i) {
        g.tri({-2.239f,.679f,.425f},ring((i+1)/32.f,.048f,-2.238f),ring(i/32.f,.048f,-2.238f),Shadow);
    }
}

void diffuser(Geo g,Mat paint) {
    auto ramp = [](float u,float v) {
        float y=u*lerp(.592f,.816f,v);
        return V3{lerp(-1.956f,sweep(Tail,.88f*u),v),y,
                  lerp(.115f,.313f,v*v)-.026f*u*u*v};
    };
    skin(g,-1,Carbon,16,9,ramp);
    auto lip = [&](float t) { return ramp(t,1); };
    auto top = [&](float t) { return fascia(Tail,t*.914f,.322f); };
    join(g,-1,Carbon,16,lip,top);
    for (float k : {.322f,.99f}) {
        auto vane = [&](float u,float v,float d) {
            auto p=ramp(k,u);
            p.y+=d;
            p.z=lerp(p.z+.004f,.103f+.014f*u,v);
            p.x+=.081f*v*u;
            return p;
        };
        for (float d : {-.006f,.006f})
            skin(g,d>0 ? -1 : 1,Carbon,10,1,[&](float u,float v) { return vane(u,v,d); });
        skin(g,1,Gunmetal,1,1,[&](float u,float v) { return vane(1,v,.012f*u-.006f); });
        skin(g,1,Gunmetal,10,1,[&](float u,float v) { return vane(u,1,.012f*v-.006f); });
    }
    skin(g,-1,paint,6,8,[&](float u,float v) {
        auto inner=lerp(V3{-2.232f,.821f,.128f},top(1),v);
        auto outer=fascia(Tail,1,lerp(Sill,.322f,v));
        return lerp(inner,outer,u);
    });
}

void stern(Geo g,Mat paint) {
    brow(g,paint,false);
    recess(g,paint,Tail,.583f,.738f,.075f,.954f,.966f);
    skin(g,-1,paint,30,4,[](float u,float v) {
        auto p=fascia(Tail,u,lerp(.537f,.583f,v));
        p.x+=.007f*std::sin(Pi*v)*(1-u);
        return p;
    });
    recess(g,paint,Tail,.322f,.537f,.128f,.914f,.956f);
    grille(g,-2.218f,.813f,.335f,.524f,.032f);
    rearLamps(g);
    exhaust(g);
    diffuser(g,paint);
}

void headlamp(Geo g) {
    auto light = [](float u,float v) {
        float t=.604f+.328f*u;
        float z=.392f+.011f*u+.021f*(v-.5f)*(1-.57f*u);
        return fascia(Nose,t,z)-V3{.023f,0,0};
    };
    skin(g,1,lit(0xfff8ec,8),16,2,light);
    for (int i=0;i<3;++i) {
        auto optic=light(.12f+.202f*i,0)-V3{.012f,0,.014f};
        g.ellipsoid(optic,{.014f,.024f,.009f},steel(0xb4c8d6,.17f),10,5);
        g.ellipsoid(optic+V3{.007f,0,0},{.011f,.016f,.007f},lit(0xd8eaff,5),10,5);
    }
    auto under = [&](float u) { return light(u,0); };
    auto rim = [&](float u) { return under(u)+V3{-.022f,0,-.005f}; };
    join(g,-1,Gunmetal,16,under,rim);
}

void nose(Geo g,Mat paint) {
    brow(g,paint,true);
    recess(g,paint,Nose,.347f,.429f,.080f,.947f,.962f);
    headlamp(g);
    skin(g,1,paint,24,4,[](float u,float v) {
        auto p=fascia(Nose,u,lerp(.286f,.347f,v));
        p.x-=.009f*std::sin(Pi*v)*(1-u);
        return p;
    });
    recess(g,paint,Nose,.167f,.286f,.112f,.903f,.959f);
    grille(g,Nose-.092f,.49f,.179f,.276f,.027f);
    skin(g,1,paint,6,10,[](float u,float v) {
        auto p=fascia(Nose,.604f+.069f*u-.096f*v,lerp(.167f,.286f,v));
        p.x-=.024f*std::sin(Pi*u);
        return p;
    });
    for (int i=0;i<2;++i) {
        skin(g,1,Carbon,12,2,[&](float u,float v) {
            auto p=fascia(Nose,.650f+.264f*u-.033f*i,.205f+.036f*i+.012f*v);
            return p-V3{.039f+.023f*v,0,0};
        });
    }
    auto top=[](float t) {return fascia(Nose,t,.167f);};
    auto edge=[](float t) {
        auto p=fascia(Nose,t,.141f);
        return p+V3{.015f*t*t, .038f*t, .001f};
    };
    auto bottom=[&](float t) {return edge(t)-Up*.034f;};
    auto tray=[](float t) {return V3{1.738f,.911f*t,.108f};};
    join(g,-1,paint,28,top,edge);
    join(g,-1,Carbon,28,edge,bottom);
    join(g,-1,Shadow,28,bottom,tray);
    g.quad(edge(1),bottom(1),tray(1),tray(1)+Up*.034f,Carbon);
}

void mirror(Geo g, Mat paint) {
    V3 foot=sideGlass(.889f,.11f);
    V3 center{.527f,.954f,.831f};
    g.tube(foot,center-V3{0,.068f,.016f},.014f,Carbon,10);
    auto housing = [&](float u,float v) {
        float a=Tau*u, r=1-.94f*v*v;
        return center+V3{-.044f+.134f*v-.025f*std::cos(a)*r,.108f*std::cos(a)*r,.047f*std::sin(a)*r};
    };
    skin(g,1,paint,20,8,housing);
    auto edge=[&](float t) {return housing(t,0);};
    auto lens=[&](float t) {return lerp(center-V3{.043f,0,0},edge(t),.878f);};
    join(g,-1,Carbon,20,edge,lens);
    for (int i=0;i<20;++i) {
        g.tri(center-V3{.047f,0,0},lens((i+1)/20.f),lens(i/20.f),steel(0x98a8b6,.10f));
        g.tri(center+V3{.094f,0,0},housing(i/20.f,1),housing((i+1)/20.f,1),paint);
    }
}
} // namespace

void kestrel(Geo g,const Spec& s) {
    Mesh half;
    Geo body{half};
    Mat paint=lacquer(s.color);
    lowerBody(body,s);
    upperBody(body,paint);
    canopy(body,paint);
    engineBay(body,paint);
    stern(body,paint);
    nose(body,paint);
    mirror(body,paint);

    g.mesh.append(half,g.frame);
    for (auto& v : half.vertices) {
        v.p.y = -v.p.y;
        v.n.y = -v.n.y;
        v.uv.x = -v.uv.x;
    }
    for (std::size_t i=0;i<half.indices.size();i+=3)
        std::swap(half.indices[i+1],half.indices[i+2]);
    g.mesh.append(half,g.frame);
}

} // namespace night

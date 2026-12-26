#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat Shadow{0x080b10, .84f};
constexpr Mat Carbon{0x252d35, .31f, .32f};
constexpr Mat Satin{0x919ca4, .27f, .68f, .055f};
constexpr Mat Nickel{0xe7e3d9, .19f, .73f, .19f};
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
    float turn=sat((t-.92f)/.08f);
    float roll = smooth(.765f,.92f,t)*std::sqrt(std::max(0.f,1-turn*turn));
    float relief = smooth(.7f,1.2f,std::abs(x))*smooth(2.21f,1.66f,std::abs(x));
    float kick = .021f*smooth(-2.125f,Tail,x)*smooth(.99f,.63f,t);
    float ridge = smooth(.95f,1.36f,x)*smooth(2.15f,1.70f,x);
    float channel = smooth(.33f,.55f,t)*smooth(.73f,.55f,t);
    float bevel=(.023f*smooth(-2.15f,Tail,x)-.029f*smooth(1.97f,Nose,x))*smooth(1,.81f,t);
    return {sweep(x,t)+bevel, (width(x)-.014f)*t,
            lerp(mid,h,bulge)+(.023f+.017f*relief)*roll-.026f*t*t*(1-bulge)
            +kick+.022f*ridge*channel};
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
        auto rim = [&](float t) {return lerp(mouth(t),cove(t),.65f);};
        join(g,-1,paint,count,mouth,rim);
        join(g,-1,Gunmetal,count,rim,cove);
        join(g,-1,Carbon,count,cove,throat);
    }
    skin(g,-1,Shadow,8,12,[&](float u,float v) {
        auto p=intake(u,v);
        return V3{-.855f+.28f*(p.x-rear),.668f,lerp(.468f,p.z,.81f)};
    });
    for (int j=0;j<3;++j) {
        float h=.37f+.16f*j;
        auto lip = [&](float u){return intake(u,h)-V3{.008f,.018f,0};};
        auto ridge = [&](float u){return lip(u)+V3{0,.002f,.006f};};
        auto foot = [&](float u){
            auto p=intake(u,h);
            return lerp(p,V3{-.855f+.28f*(p.x-rear),.668f,p.z+.045f},.45f);
        };
        join(g,-1,Satin,10,lip,ridge);
        join(g,-1,Carbon,10,ridge,foot);
        join(g,1,Gunmetal,10,lip,foot);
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
        if (limits.x<0 && limits.y>0) {
            // Turn up the ends of the rocker at the mouths of the wheel wells.
            auto crestLine = [&](float u) {
                float lift=.012f+.068f*smooth(.30f,0,u)+.035f*smooth(.80f,1,u);
                return flank(lerp(limits.x,limits.y,u),Sill+lift);
            };
            auto crease = [&](float u){return lerp(crestLine(u),edge(u),.72f)+V3{0,.007f,0};};
            join(g,1,Carbon,24,crestLine,crease);
            join(g,1,Gunmetal,24,crease,edge);
            for (float end : {0.f,1.f}) {
                V3 a=rim(end), b=crestLine(end), c=crease(end), d=edge(end);
                if (end==0) g.quad(a,b,c,d,Carbon);
                else g.quad(a,d,c,b,Carbon);
            }
        } else join(g,1,Carbon,24,rim,edge);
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
    g.quad({-1.6f,0,.108f},{-1.6f,.45f,.108f},{2.03f,.45f,.108f},{2.03f,0,.108f},Shadow);
}

constexpr float CabinBack=-.84f, CabinFront=.868f, Waist=.744f;

V3 coaming(float x,float t) {
    return deck(x,t*Waist/(width(x)-.014f));
}

V3 screenBase(bool front,float t) {
    float bow = (front ? .178f : -.106f)*(1-t*t);
    return coaming((front ? CabinFront : CabinBack)+bow,t);
}

// Both openings are cut out of the deck. Parameter u runs forward in the
// duct. The slats face away from the cabin on each end of the car.
template<class SurfaceFn>
void extractor(Geo g, Mat paint, bool front, SurfaceFn mouth) {
    const int across = front ? 6 : 15, along = front ? 10 : 24;
    auto throat = [&](float u,float v) {
        auto p=mouth(lerp(.014f,.986f,u),lerp(front ? .047f : 0.f,front ? .953f : .978f,v));
        return p-Up*(front ? .038f : .059f);
    };
    for (int i=0;i<4;++i) {
        if (!front && i==0) continue;
        auto rim = [&](float t) { V2 p=perimeter(i,t); return mouth(p.x,p.y); };
        auto inner = [&](float t) { V2 p=perimeter(i,t); return throat(p.x,p.y); };
        auto chamfer = [&](float t) {
            auto p=lerp(rim(t),inner(t),.32f);
            p.z=rim(t).z-.003f;
            return p;
        };
        int count=i%2 ? across : along;
        join(g,1,paint,count,rim,chamfer);
        join(g,1,Carbon,count,chamfer,inner);
    }
    skin(g,1,Shadow,along,across,throat);
    int count=front ? 3 : 7;
    for (int i=0;i<count;++i) {
        auto blade = [&](float u,float v) {
            float bow=front ? .035f*v : .13f*v*v;
            float t=(i+.07f+.78f*(front ? 1-u : u)+bow)/count;
            float rise=front ? .006f : .034f-.024f*v*v;
            return mouth(t,lerp(front ? .052f : .032f,.952f,v))
                   +Up*lerp(rise,front ? -.020f : -.028f,u*u);
        };
        auto lip = [&](float v) { return blade(0,v); };
        float sign=front ? -1.f : 1.f;
        auto bevel = [&](float v) { return lip(v)+V3{-.003f*sign,0,-.004f}; };
        auto hem = [&](float v) { return bevel(v)+V3{.006f*sign,0,-.010f}; };
        skin(g,sign,Carbon,3,across,blade);
        join(g,sign,Satin,across,lip,bevel);
        join(g,sign,Gunmetal,across,bevel,hem);
        for (float end : {0.f,1.f}) {
            auto side = [&](float u) { return blade(u,end); };
            auto foot = [&](float u) {
                auto p=side(u);
                p.z=throat((i+(front ? 1-u : u))/count,end).z;
                return p;
            };
            join(g,end==0 ? -sign : sign,Carbon,3,side,foot);
        }
    }
    if (front) return;
    // An arched central rib carries the inner ends of both banks of slats.
    auto rib = [&](float u,float v) {
        float lift=.046f-.011f*std::pow(2*u-1,8.f);
        return mouth(lerp(.006f,.991f,u),.032f*v)+Up*(lift-.009f*v*v);
    };
    skin(g,1,Carbon,along,3,rib);
    join(g,1,Gunmetal,along,[&](float u){return rib(u,1);},
                             [&](float u){return throat(u,.032f);});
    for (float end : {0.f,1.f})
        join(g,end==0 ? 1 : -1,Carbon,3,[&](float v){return rib(end,v);},
                                       [&](float v){return throat(end,.032f*v);});
}

V3 fascia(float x,float t,float z) {
    return {sweep(x,t),flank(x,z).y*t,z};
}

void brow(Geo g,Mat paint,bool front,int n,float from,float to) {
    float x=front ? Nose : Tail;
    float z=front ? .429f : .738f;
    skin(g,front ? 1 : -1,paint,n,8,[&](float t,float v) {
        float u=lerp(from,to,t);
        V3 p=fascia(x,u,z), q=deck(x,u);
        float bend=lerp(front ? -.006f : .004f,-.017f,smooth(.90f,1,u));
        V3 control={p.x,flank(x,q.z-.017f).y*u,q.z+bend};
        V3 point=lerp(lerp(p,control,v),lerp(control,q,v),v);
        point.y=lerp(point.y,flank(x,point.z).y*u,smooth(.93f,1,u));
        return point;
    });
}

template<class SurfaceFn>
void openHood(Geo g,Geo lid,SurfaceFn top) {
    // Press the inner skin around the two deep extractor pans.
    auto back = [&](float u,float v) {
        float pan=smooth(.16f,.22f,u)*smooth(.64f,.57f,u)*smooth(.25f,.33f,v)*smooth(.81f,.73f,v);
        float rib=smooth(.065f,0,std::abs(v-lerp(.87f,.13f,smooth(.57f,.95f,u))));
        return top(u,v)-Up*(.013f+.034f*pan+.014f*rib);
    };
    skin(lid,-1,Carbon,30,15,back);
    // Keep the tub inboard of the wheel liners, with a shelf over each arch.
    auto floor = [](float u,float v) { return V3{lerp(1.16f,1.86f,u),.352f*v,.338f}; };
    skin(g,1,Shadow,1,1,floor);
    for (int i=1;i<4;++i) {
        int n=i==2 ? 30 : 15;
        auto rim = [&](float t) { auto p=perimeter(i,t); return top(p.x,p.y); };
        auto hem = [&](float t) { auto p=perimeter(i,t); return back(p.x,p.y); };
        auto shelf = [&](float t) {
            auto p=perimeter(i,t);
            float x=lerp(1.10f,1.93f,p.x);
            return deck(x,.438f*p.y/(width(x)-.014f))-Up*.009f;
        };
        auto lip = [&](float t) { return shelf(t)-Up*.042f; };
        auto base = [&](float t) { auto p=perimeter(i,t); return floor(p.x,p.y); };
        join(lid,-1,Gunmetal,n,rim,hem);
        join(g,1,Seal,n,rim,shelf);
        join(g,1,Gunmetal,n,shelf,lip);
        join(g,1,Carbon,n,lip,base);
    }
    V3 mount{1.30f,.366f,.597f};
    g.tube(mount-Up*.27f,mount,.069f,Seal,16);
    g.tube(mount,mount+Up*.017f,.064f,Gunmetal,16);
    g.beam(mount,{1.16f,0,.616f},.045f,.023f,Satin);
    g.tube(mount+Up*.017f,mount+Up*.028f,.022f,Satin,6);
    for (int j=0;j<3;++j)
        g.box({1.54f,.056f+.112f*j,.341f},{.50f,.033f,.012f},Seal);
}

void hoodPanel(Geo g,Mat paint,bool front,Mesh* hood=nullptr) {
    Geo lid=hood ? Geo{*hood} : g;
    float start=front ? CabinFront : CabinBack;
    float end=front ? Nose : Tail;
    float part=Waist/(width(start)-.014f);
    int sign=front ? 1 : -1;
    auto panel = [&](float u,float v) {
        float bow=(front ? .178f : -.106f)*sat(1-v*v);
        float x=lerp(start+bow,end,u);
        float t=v*lerp(Waist/(width(start+bow)-.014f),part,u);
        return deck(x,t);
    };
    auto edge = [&](float u) { return front ? .710f+.132f*u : .590f+.156f*u; };
    float a=front ? .210f : .046f, b=front ? .495f : .841f;
    float left=front ? .34f : 0.f, right=front ? .72f : 1.f;
    constexpr float split=.895f;
    auto band = [&](float lo,float hi,int n,bool opening,bool seam) {
        // Carry each transverse strip around the rolled nose and tail with
        // the identical boundary samples. Otherwise the curved seams open up.
        auto strip = [&](Geo dst,int m,Mat mat,auto span) {
            skin(dst,sign,mat,n,m,[&](float u,float v) {
                float x=lerp(lo,hi,u);
                return panel(x,span(x,v));
            });
            if (hi==1) brow(g,paint,front,m,part*span(1,0),part*span(1,1));
        };
        Mat finish=seam ? Seal : paint;
        Geo center=hi<=split ? lid : g;
        if (front) strip(center,5,finish,[&](float x,float v){return left*v*edge(x);});
        if (!opening) strip(center,front ? 6 : 15,finish,[&](float x,float v){return lerp(left,right,v)*edge(x);});
        if (front) strip(center,4,finish,[&](float x,float v){return lerp(right,1.f,v)*edge(x);});
        strip(g,1,front && hi<=.899f ? Seal : paint,[&](float x,float v){return edge(x)+.005f*v;});
        strip(g,6,paint,[&](float x,float v){return lerp(edge(x)+.005f,1.f,v);});
        strip(g,8,paint,[&](float,float v){return lerp(1.f,1.f/part,v);});
    };
    band(0,a,front ? 7 : 2,false,false);
    band(a,b,front ? 10 : 24,true,false);
    if (front) {
        band(b,split,13,false,false);
        band(split,.899f,1,false,true);
        band(.899f,1,4,false,false);
    } else band(b,1,6,false,false);
    extractor(lid,paint,front,[&](float u,float v) {
        float x=lerp(a,b,front ? u : 1-u);
        return panel(x,lerp(left,right,v)*edge(x));
    });
    if (hood) openHood(g,lid,[&](float u,float v) {
        // Match the 7/10/13 longitudinal and 5/6/4 transverse strip samples.
        float i=30*u, j=15*v;
        float x=i<7 ? a*i/7 : i<17 ? lerp(a,b,(i-7)/10) : lerp(b,split,(i-17)/13);
        float y=j<5 ? left*j/5 : j<11 ? lerp(left,right,(j-5)/6) : lerp(right,1.f,(j-11)/4);
        return panel(x,y*edge(x));
    });
}

void upperBody(Geo g, Mat paint,Mesh* hood) {
    skin(g,1,paint,52,9,[](float u,float v) {
        float x = lerp(CabinBack,CabinFront,u);
        return deck(x,lerp(Waist/(width(x)-.014f),1.f,v));
    });
    hoodPanel(g,paint,false);
    hoodPanel(g,paint,true,hood);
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
    constexpr Mat pane=glass(0x171e23,0);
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

void buttress(Geo g,Mat paint) {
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
    // Share the crown edge with the exposed carbon return.
    skin(g,-1,paint,32,6,[&](float u,float v) {return bridge(u,v/3);});
    skin(g,-1,Carbon,32,12,[&](float u,float v) {return bridge(u,(1+2*v)/3);});
    for (float end : {0.f,1.f}) {
        V3 hub = (bridge(end,0)+bridge(end,.5f))*.5f;
        for (int i=0;i<18;++i) {
            auto a=bridge(end,float(i)/18), b=bridge(end,float(i+1)/18);
            if (!end) std::swap(a,b);
            g.tri(hub,a,b,Carbon);
        }
    }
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

// A pressed mesh. Each cell owns half of the web to its neighbours.
// The chamfer catches light along the lower edge of each punched hole.
void honeycomb(Geo g,bool front) {
    constexpr float root3=.8660254f;
    constexpr std::array corners{V2{root3,.5f},V2{0,1},V2{-root3,.5f},
                                 V2{-root3,-.5f},V2{0,-1},V2{root3,-.5f}};
    float radius=front ? .018f : .022f;
    float pitch=2*root3*radius;
    for (int row=0;row<(front ? 3 : 5);++row) {
        float z=(front ? .203f : .363f)+row*1.5f*radius;
        float first=front ? (row%2 ? 0.f : .5f)*pitch : .185f+(row%2 ? 1.f : .5f)*pitch;
        float bound=front ? .502f-.030f*row : .557f;
        for (float y=first;y+pitch*.5f<bound;y+=pitch) {
            auto corner = [&](int k,float scale,float setback) {
                auto yz=V2{y,z}+corners[k]*(radius*scale);
                float x=front ? sweep(Nose,yz.x/.864f)-.085f-setback : -2.209f+setback;
                return V3{x,yz.x,yz.y};
            };
            for (int i=0;i<6;++i) {
                if (y==0 && i>=1 && i<=3) continue;
                int j=(i+1)%6;
                Mat web=i==4 ? Satin : steel(0x65707b,.40f);
                auto a=corner(i,1,0), b=corner(j,1,0);
                auto c=corner(j,.85f,.0025f), d=corner(i,.85f,.0025f);
                if (front) g.quad(a,b,c,d,web);
                else g.quad(a,d,c,b,web);
                if (i!=3 && i!=4) continue;
                auto l=corner(i,.85f,front ? .033f : .020f);
                auto r=corner(j,.85f,front ? .033f : .020f);
                if (front) g.quad(d,c,r,l,Carbon);
                else g.quad(d,l,r,c,Carbon);
            }
        }
    }
}

// The same folded wing is cast into the tail and stamped into the bonnet.
void crest(Geo g,bool front) {
    auto p=[&](float y,float z,float height) {
        if (!front) return V3{-2.278f-height,y,.624f+z};
        float x=2.006f-.70f*z;
        return deck(x,.62f*y/(width(x)-.014f))+Up*(.001f+.42f*height);
    };
    auto a=p(.004f,0,.015f), b=p(.004f,.041f,.016f), c=p(.126f,.077f,.004f);
    auto d=p(.075f,.024f,.005f), e=p(.012f,.030f,.022f);
    auto foot=[&](V3 v) {
        if (!front) return V3{-2.274f,v.y,v.z};
        v.z=deck(v.x,v.y/(width(v.x)-.014f)).z-.002f;
        return v;
    };
    auto facet=[&](V3 l,V3 r,Mat finish) {
        if (front) std::swap(l,r);
        g.tri(l,r,e,finish);
        g.quad(l,foot(l),foot(r),r,Gunmetal);
    };
    facet(a,b,Satin);
    facet(b,c,Nickel);
    facet(c,d,steel(0xb9c4cc,.21f));
    facet(d,a,Nickel);
}

void lampCarrier(Geo g) {
    // Smoked metal plinth, set behind the independently switched lenses.
    auto surface=[](float y,float z) {
        return V3{-2.278f+.013f*smooth(.12f,.35f,y)+.010f*smooth(.73f,.86f,y),y,z};
    };
    auto lower=[&](float u){return surface(.863f*u,.605f+.009f*smooth(.35f,0,u));};
    auto upper=[&](float u){return surface(.863f*u,.712f+.009f*smooth(.10f,.60f,u));};
    join(g,-1,{0x232a34,.205f,.48f},24,lower,upper);
    auto floor=[&](float u){return lower(u)+V3{.033f,0,-.011f};};
    auto cap=[&](float u){return upper(u)+V3{.033f,0,.008f};};
    auto lip=[&](float u){return lower(u)-V3{.002f,0,.004f};};
    join(g,1,Satin,24,lower,lip);
    join(g,1,Gunmetal,24,lip,floor);
    join(g,-1,Carbon,24,upper,cap);
    g.quad(lip(1),upper(1),cap(1),floor(1),Carbon);
    for (int i=0;i<3;++i) {
        float z=.637f+.021f*i;
        V3 a=surface(.134f+.019f*i,z), b=surface(.296f+.018f*i,z+.008f);
        auto ridge=V3{-.011f,0,.005f};
        g.quad(a,a+ridge,b+ridge,b,steel(0x707c87,.25f));
        g.quad(a+ridge,a+.011f*Up,b+.011f*Up,b+ridge,Gunmetal);
    }
    crest(g,false);
}

void rearLamps(Geo g) {
    lampCarrier(g);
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
    strip({.436f,.667f},{.747f,.667f},.009f,red);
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
    // A deep rolled shield surrounds a separate thin-wall titanium outlet.
    shell(.095f,-2.178f,.095f,-2.241f,Carbon);
    shell(.095f,-2.241f,.090f,-2.267f,steel(0x81776f));
    shell(.090f,-2.267f,.086f,-2.273f,Nickel);
    shell(.086f,-2.273f,.084f,-2.272f,Satin);
    shell(.081f,-2.270f,.079f,-2.269f,Satin);
    // Alternate recessed cooling slots with bridges on the annular shield.
    for (int i=0;i<32;++i) {
        float u=i/32.f, v=(i+1)/32.f;
        V3 a=ring(u,.084f,-2.272f), b=ring(v,.084f,-2.272f);
        V3 c=ring(v,.081f,-2.270f), d=ring(u,.081f,-2.270f);
        if (i%2==0) {
            g.quad(a,d,c,b,Satin);
            continue;
        }
        V3 inset{.006f,0,0};
        g.quad(a+inset,d+inset,c+inset,b+inset,Shadow);
        g.quad(a,a+inset,b+inset,b,Gunmetal);
        g.quad(d,c,c+inset,d+inset,Gunmetal);
        g.quad(a,d,d+inset,a+inset,Gunmetal);
        g.quad(b,b+inset,c+inset,c,Gunmetal);
    }
    shell(.079f,-2.269f,.078f,-2.222f,Shadow);
    shell(.078f,-2.222f,.068f,-2.217f,Carbon);
    shell(.068f,-2.217f,.067f,-2.258f,steel(0x514d60));
    shell(.067f,-2.258f,.065f,-2.292f,steel(0xa28972));
    shell(.065f,-2.292f,.062f,-2.300f,Nickel);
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
    auto fold = [&](float u) { return lerp(lip(u),top(u),.35f)+V3{.002f,0,0}; };
    join(g,-1,Gunmetal,16,lip,fold);
    join(g,-1,Carbon,16,fold,top);
    // A shorter fence splits each outer tunnel below the exhaust shield.
    for (float k : {.322f,.662f,.982f}) {
        bool shortFence=k==.662f;
        auto vane = [&](float u,float v,float d) {
            auto p=ramp(k,u);
            p.y+=d*lerp(.010f,.006f,v);
            float lift=shortFence ? .042f*u*u : 0.f;
            p.z=lerp(p.z+.004f,.103f+.014f*u+lift,v);
            p.x+=u*lerp(.007f,shortFence ? .105f : .081f,v);
            return p;
        };
        auto bevel = [&](float d,float v,float inset) {
            return vane(1,v,d)-V3{.007f*inset*(1-v),0,0};
        };
        for (float d : {-1.f,1.f}) {
            skin(g,d>0 ? -1 : 1,Carbon,10,1,[&](float u,float v) { return vane(u,v,d); });
            skin(g,d>0 ? 1 : -1,Gunmetal,1,1,[&](float u,float v) {
                return bevel(d*lerp(.46f,1.f,u),v,1-u);
            });
        }
        skin(g,1,Satin,1,1,[&](float u,float v) { return bevel(.92f*u-.46f,v,1); });
        skin(g,1,Gunmetal,10,1,[&](float u,float v) { return vane(u,1,2*v-1); });
    }
    skin(g,-1,paint,6,8,[&](float u,float v) {
        auto inner=lerp(V3{-2.232f,.821f,.128f},top(1),v);
        auto outer=fascia(Tail,1,lerp(Sill,.322f,v));
        return lerp(inner,outer,u);
    });
}

void stern(Geo g,Mat paint) {
    recess(g,paint,Tail,.583f,.738f,.075f,.954f,.966f);
    skin(g,-1,paint,30,4,[](float u,float v) {
        auto p=fascia(Tail,u,lerp(.537f,.583f,v));
        p.x+=.007f*std::sin(Pi*v)*(1-u);
        return p;
    });
    recess(g,paint,Tail,.322f,.537f,.128f,.914f,.956f);
    honeycomb(g,false);
    rearLamps(g);
    exhaust(g);
    diffuser(g,paint);
}

void headlamp(Geo g) {
    // Keep the reflector bowls normal to the swept corner of the nose.
    auto lens=[](float u,float v,float depth) {
        float z=lerp(.354f+.015f*u*u*u,.421f+.002f*u,v);
        float t=lerp(.540f-.047f*(z-.354f)/.061f,.891f+.047f*v,u);
        return fascia(Nose,t,z)-V3{depth,0,0};
    };
    auto back=[&](float u,float v){return lens(u,v,.065f);};
    skin(g,1,{0x131f2b,.17f,.42f},20,3,back);
    for (int i=0;i<4;++i) {
        auto rim = [&](float t,float inset,float depth) {
            auto p=perimeter(i,t);
            return lens(lerp(inset*.19f,1-inset*.19f,p.x),lerp(inset,1-inset,p.y),depth);
        };
        auto socket=[&](float t){return rim(t,0,.084f);};
        auto edge=[&](float t){return rim(t,0,.019f);};
        auto fold=[&](float t){return rim(t,.052f,.015f);};
        auto bowl=[&](float t){return rim(t,.102f,.065f);};
        int count=i%2 ? 3 : 20;
        join(g,1,Carbon,count,socket,edge);
        join(g,1,Satin,count,edge,fold);
        join(g,1,steel(0x384452,.19f),count,fold,bowl);
    }
    // Three independent projectors. The glass swells out of an inset bezel.
    for (int i=0;i<3;++i) {
        auto ring=[&](float angle,float radius,float depth) {
            V2 xy=dir(angle*Tau)*radius;
            return lens(.142f+.218f*i+.076f*xy.x,.372f+.247f*xy.y,depth);
        };
        auto step=[&](float r0,float d0,float r1,float d1,Mat m) {
            join(g,1,m,12,[&](float t){return ring(t,r0,d0);},
                          [&](float t){return ring(t,r1,d1);});
        };
        step(1,.065f,.98f,.029f,Gunmetal);
        step(.98f,.029f,.81f,.025f,Nickel);
        step(.81f,.025f,.68f,.033f,steel(0x314963,.14f));
        step(.68f,.033f,.51f,.026f,lit(0x93c7fa,2.2f));
        V3 center=ring(0,0,.023f);
        for (int j=0;j<12;++j)
            g.tri(center,ring(j/12.f,.51f,.026f),ring((j+1)/12.f,.51f,.026f),lit(0xddeeff,6));
    }
    auto guide=[&](float u,float v) {
        float y=.025f+.941f*u;
        return lens(y,.672f+.172f*v-.113f*smooth(.77f,1,u),.021f-.004f*std::sin(Pi*v));
    };
    skin(g,1,lit(0xfff8ec,6),20,3,guide);
    for (int i=0;i<4;++i) {
        auto face=[&](float t){auto p=perimeter(i,t); return guide(p.x,p.y);};
        auto base=[&](float t){return face(t)-V3{.044f,0,0};};
        join(g,-1,steel(0x92b2c7,.16f),i%2 ? 3 : 20,face,base);
    }
    for (int i=0;i<5;++i) {
        float u=.702f+.046f*i;
        auto a=lens(u,.212f,.063f), b=lens(u+.025f,.542f,.063f);
        V3 depth{.032f,0,0};
        g.quad(a,a+depth,b+depth,b,Gunmetal);
        g.quad(a+depth,a+depth+V3{0,.005f,0},b+depth+V3{0,.005f,0},b+depth,Satin);
    }
}

// The thin split intake runs into the inner ends of the lamp castings.
void noseVanes(Geo g) {
    // Lean the two pairs of supports outboard, just ahead of the blades.
    for (float t : {.133f,.365f}) {
        auto stay=[&](float u,float v,float depth) {
            float y=t+.036f*v+(.022f-.006f*v)*(u-.5f);
            return fascia(Nose,y,lerp(.347f,.429f,v))-V3{depth,0,0};
        };
        skin(g,1,Gunmetal,2,4,[&](float u,float v) {
            return stay(u,v,.019f-.005f*std::sin(Pi*u));
        });
        for (float edge : {0.f,1.f})
            skin(g,edge>0 ? 1 : -1,Carbon,1,4,[&](float u,float v) {
                return stay(edge,v,lerp(.019f,.081f,u));
            });
    }
    for (int i=0;i<2;++i) {
        auto tip=[&](float u) {
            float z=.373f+.021f*i+.006f*u*u;
            float t=u*(.540f-.047f*(z-.354f)/.061f);
            return fascia(Nose,t,z)-V3{.023f+.017f*u*u,0,0};
        };
        auto ridge=[&](float u){return tip(u)+V3{-.002f,0,.004f};};
        auto back=[&](float u){return tip(u)+V3{-.059f,0,.009f};};
        join(g,1,steel(0x69747e,.25f),14,tip,ridge);
        join(g,1,Carbon,14,ridge,back);
        join(g,-1,Carbon,14,tip,back);
    }
}

void brakeDuct(Geo g,Mat paint) {
    auto pillar = [](float u,float v) {
        auto p=fascia(Nose,.604f+.069f*u-.096f*v,lerp(.167f,.286f,v));
        p.x-=.012f+.014f*std::sin(Pi*u);
        return p;
    };
    skin(g,1,paint,6,10,pillar);
    for (float side : {0.f,1.f}) {
        auto face = [&](float t){return pillar(side,t);};
        auto back = [&](float t){return face(t)-V3{.110f,0,0};};
        join(g,side==0 ? 1 : -1,Carbon,10,face,back);
    }
    for (int i=0;i<2;++i) {
        auto wing = [&](float u) {
            float z=.204f+.036f*i+.012f*u*u;
            float inner=.673f-.096f*(z-.167f)/.119f;
            return fascia(Nose,lerp(inner,.922f,u),z)-V3{.038f,0,0};
        };
        auto arris=[&](float u){return wing(u)+V3{.003f,0,.006f};};
        auto back=[&](float u){return wing(u)+V3{-.052f,0,.022f};};
        join(g,1,Satin,12,wing,arris);
        join(g,1,Carbon,12,arris,back);
        join(g,-1,Gunmetal,12,wing,back);
    }
}

void nose(Geo g,Mat paint,Mesh* hood) {
    recess(g,paint,Nose,.347f,.429f,.080f,.947f,.962f);
    noseVanes(g);
    headlamp(g);
    crest(hood ? Geo{*hood} : g,true);
    skin(g,1,paint,24,4,[](float u,float v) {
        auto p=fascia(Nose,u,lerp(.286f,.347f,v));
        p.x-=.009f*std::sin(Pi*v)*(1-u);
        return p;
    });
    recess(g,paint,Nose,.167f,.286f,.112f,.903f,.959f);
    honeycomb(g,true);
    brakeDuct(g,paint);
    auto top=[](float t) {return fascia(Nose,t,.167f);};
    auto edge=[](float t) {
        auto p=fascia(Nose,t,.141f);
        return p+V3{.015f*t*t, .038f*t, .001f};
    };
    auto bottom=[&](float t) {return edge(t)-Up*.034f;};
    auto tray=[](float t) {return V3{1.738f,.911f*t,.108f};};
    join(g,-1,paint,28,top,edge);
    auto bevel=[&](float t){return edge(t)-V3{.002f,0,.005f};};
    join(g,-1,Gunmetal,28,edge,bevel);
    join(g,-1,Carbon,28,bevel,bottom);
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

void appendBoth(Geo g,Mesh& half) {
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
} // namespace

void kestrel(Geo g,const Spec& s,Mesh* hood) {
    Mesh half,lid;
    Mesh* panel=hood ? &lid : nullptr;
    Geo body{half};
    Mat paint=lacquer(s.color);
    lowerBody(body,s);
    upperBody(body,paint,panel);
    canopy(body,paint);
    buttress(body,paint);
    stern(body,paint);
    nose(body,paint,panel);
    mirror(body,paint);
    appendBoth(g,half);
    if (hood) appendBoth(Geo{*hood},lid);
}

} // namespace night

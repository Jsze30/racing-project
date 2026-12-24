#include "NSMesh.h"
#include <initializer_list>

namespace night {
namespace {

constexpr Mat carbon{0x20292e,.29f,.36f};
constexpr Mat recess{0x0c1116,.57f,.13f};
constexpr Mat graphite = steel(0x495860,.32f);
constexpr Mat bronze = steel(0xc19968,.28f);
constexpr float tail = -2.16f, nose = 2.255f;
constexpr float hingeLip = -1.776f, trayEdge = .664f;

// Shape-preserving cubic interpolation between design stations.
float section(float x, std::initializer_list<V2> stations) {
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

V3 bezier(V3 a, V3 b, V3 c, V3 d, float t) {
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

float edgeY(float x) {
    return section(x,{{tail,.938f},{-1.55f,1.001f},{-1.32f,1.005f},{-.94f,.99f},
                      {-.17f,.879f},{.46f,.901f},{1.09f,.983f},{1.43f,.995f},
                      {1.83f,.959f},{nose,.887f}});
}

float edgeZ(float x) {
    return section(x,{{tail,.764f},{-1.96f,.807f},{-1.42f,.88f},{-1.23f,.873f},
                      {-.82f,.772f},{-.09f,.677f},{.51f,.689f},{1.17f,.833f},
                      {1.38f,.842f},{1.62f,.814f},{1.97f,.654f},{nose,.503f}});
}

// Sweep the ends around in plan without moving the wing socket or the wheel openings.
V3 shell(float x, float y, float z) {
    float front = sat((x-1.89f)/(nose-1.89f));
    float back = smooth(-1.91f,tail,x);
    return {x-.26f*y*y*front + .102f*back*smooth(.79f,.96f,y),y,z};
}

float rootY(float x) {
    return section(x,{{hingeLip,.012f},{-1.32f,.301f},{-.83f,.519f},{-.33f,.647f},
                      {.16f,.668f},{.58f,.639f},{.91f,.51f},{1.125f,.32f},{1.24f,.135f},{nose,.135f}});
}

float deckZ(float x) {
    return section(x,{{hingeLip,.82f},{-1.31f,.774f},{-.81f,.754f},{-.15f,.758f},
                      {.72f,.763f},{1.15f,.631f},{1.57f,.597f},{2.03f,.529f},{nose,.458f}});
}

V3 canopyPoint(float x, float v) {
    float roof = section(x,{{hingeLip,.82f},{-1.53f,.863f},{-1.05f,.978f},
        {-.52f,1.11f},{-.15f,1.15f},{.12f,1.139f},{.416f,1.062f},
        {.82f,.872f},{1.12f,.691f},{1.24f,deckZ(1.24f)}});
    const float w = v*v;
    return shell(x,rootY(x)*v,lerp(roof,deckZ(x),w*(.135f+.865f*w*w)));
}

void greenhouse(Geo g) {
    constexpr Mat screen = glass(0x233c47);
    // Carry the header into the A pillar. The side light widens below the roof rail.
    auto header = [](float v) {
        float t = std::min(v/.72f,1.f);
        return .325f-.185f*t*t+.716f*smooth(.72f,1.f,v);
    };
    auto quarter = [](float v) { return -.413f-.346f*smooth(.72f,1.f,v); };
    auto panel = [&](Mat m, int nx, int ny, float from, float to, auto start, auto end) {
        skin(g,m,nx,ny,[&](float u,float w) {
            float v = lerp(from,to,w);
            return canopyPoint(lerp(start(v),end(v),u),v);
        });
    };
    auto tip = [](float) { return hingeLip; };
    auto cowl = [](float) { return 1.24f; };
    auto rail = [&](float v) { return header(v)+.036f; };
    // Share the transverse samples on both sides of the highly raked pillars.
    auto full = [&](Mat m, int count, auto from, auto to) {
        panel(m,count,10,0,.72f,from,to);
        panel(m,count,10,.72f,.981f,from,to);
        panel(m,count,1,.981f,1,from,to);
    };
    full(carbon,28,tip,quarter);
    panel(carbon,20,10,0,.72f,quarter,header);
    panel(screen,20,10,.72f,.981f,quarter,header);
    panel(recess,20,1,.981f,1,quarter,header);
    full(carbon,2,header,rail);
    full(screen,24,rail,cowl);

    // A pair of shallow raised carbon seams follow the engine spine to the roof.
    skin(g,graphite,38,3,[](float u,float v) {
        float x = lerp(-1.68f,-.22f,u);
        return canopyPoint(x,.38f+.023f*v)+Up*(.0015f+.003f*std::sin(Pi*u)*std::sin(Pi*v));
    });
}

float railY(float x) {
    float shoulderLine = section(x,{{hingeLip,trayEdge},{-1.34f,.55f},{-1.04f,.615f},{-.57f,.75f},
                                    {.1f,.773f},{.8f,.69f},{1.33f,.494f},{1.88f,.419f},{nose,.326f}});
    float duct = smooth(hingeLip,-1.39f,x)*smooth(-.52f,-.85f,x);
    return lerp(shoulderLine,rootY(x)+.18f,duct);
}

float railZ(float x) {
    return section(x,{{tail,.82f},{hingeLip,.82f},{-1.36f,.866f},{-.87f,.779f},
                      {-.04f,.749f},{.66f,.761f},{1.3f,.829f},{1.59f,.803f},{nose,.463f}});
}

V3 channel(float x,float v) {
    float y = lerp(rootY(x),railY(x),v);
    float drop = section(x,{{hingeLip,0},{-1.52f,.068f},{-.93f,.042f},
                            {-.3f,.009f},{.68f,.009f},{1.31f,.048f},{nose,.024f}});
    float z = lerp(deckZ(x),railZ(x),smooth(.29f,1,v))-drop*4*v*(1-v);
    return shell(x,y,z);
}

V3 shoulder(float x,float t) {
    float a = railY(x), b = edgeY(x), z = edgeZ(x);
    float h = section(x,{{tail,.829f},{-1.4f,.936f},{-.8f,.827f},{0,.766f},
                         {.55f,.779f},{1.38f,.914f},{1.72f,.829f},{nose,.55f}});
    V3 q = bezier({x,a,railZ(x)}, {x,lerp(a,b,.38f),h},
                  {x,b-.022f,h+.016f}, {x,b,z},t);
    return shell(x,q.y,q.z);
}

void topsides(Geo g,Mat paint) {
    greenhouse(g);
    skin(g,paint,23,3,[](float u,float v) {
        float x = lerp(1.24f,nose,u);
        return shell(x,rootY(x)*v,deckZ(x)+.009f*(1-v*v)*smooth(1.24f,1.7f,x));
    });
    skin(g,paint,98,10,[](float u,float v) {return channel(lerp(hingeLip,nose,u),v);});
    skin(g,paint,112,13,[](float u,float v) {return shoulder(lerp(tail,nose,u),v);});
    // Cooling bank recessed between the engine spine and the crown of each rear wheel.
    auto bank = [](float u,float v) {
        return channel(lerp(-1.691f,-.913f,u)+.046f*v,lerp(.065f,.66f,v));
    };
    skin(g,recess,22,7,[&](float u,float v) {return bank(u,v)+Up*.0025f;});
    for (int i=0; i<10; ++i) {
        skin(g,graphite,3,7,[&](float u,float v) {
            return bank(.027f+i*.099f+.06f*u,v)+Up*(.005f+.018f*u*std::sin(Pi*v));
        });
    }
    skin(g,recess,1,1,[](float u,float v) {return V3{lerp(-2.149f,hingeLip,u),trayEdge*v,.775f};});
    skin(g,carbon,1,1,[](float u,float v) {return V3{lerp(-2.149f,hingeLip,u),trayEdge,lerp(.775f,.82f,v)};});
    for (float x : {-2.149f,hingeLip}) {
        skin(g,carbon,1,1,[=](float u,float v) {return V3{x,trayEdge*u,lerp(.775f,.82f,v)};},x==hingeLip);
    }
    skin(g,paint,1,1,[](float u,float v) {return V3{lerp(tail,-2.149f,u),trayEdge*v,.82f};});
}

float lowerZ(float x) {
    return .155f + .186f*smooth(.865f,.22f,std::abs(x)) + .041f*smooth(-1.79f,tail,x);
}

V3 flank(float x, float z) {
    float v = sat((edgeZ(x)-z)/(edgeZ(x)-.155f));
    float tuck = .131f*smooth(.91f,.31f,std::abs(x));
    float scoop = smooth(.875f,.37f,std::abs(x));
    float crest = .035f*scoop*std::sin(2*Pi*v)*std::sin(Pi*v);
    float y = edgeY(x)-.054f*v*v-tuck*v*(1.6f-.6f*v)+crest;
    return shell(x,y,z);
}

V3 sidePoint(float x,float v) {
    return flank(x,lerp(edgeZ(x),lowerZ(x),v));
}

void wheelCut(Geo g, Mat paint, float axle, float radius) {
    // Include the steered tire's shoulder and the entire bump travel in the upper arc.
    const float rise = radius+.085f;
    const float reach = axle > 0 ? .405f : .396f;
    const float depth = axle > 0 ? .485f : .628f;
    auto opening = [&](float u) {
        float k = (u-.5f)*2, leg = sat((std::abs(k)-.8f)*5);
        float angle = clamp(k/.8f,-1,1)*(.5f*Pi);
        float x = axle+(reach+.025f*leg*leg)*std::sin(angle);
        float z = lerp(rise+(radius+.031f)*std::cos(angle),lowerZ(x),leg);
        return flank(x,z);
    };
    skin(g,paint,40,12,[&](float u,float v) {
        V3 p = opening(u);
        float k = 2*u-1;
        float arc = .445f*std::sin(.5f*Pi*clamp(k/.8f,-1,1))+.075f*k;
        float x = lerp(axle+arc,p.x,v);
        return flank(x,lerp(edgeZ(x),p.z,v));
    });
    skin(g,paint,40,2,[&](float u,float v) {
        V3 p = opening(u);
        p.y -= .016f*v;
        p.z += .003f*v*v;
        return p;
    });
    skin(g,recess,40,2,[&](float u,float v) {
        V3 p = opening(u);
        return V3{p.x,lerp(p.y-.016f,depth,v),p.z+.003f};
    });
    // Back the tub down to the flat floor without capping the visible wheel opening.
    auto liner = [&](float u) {
        V3 p = opening(u);
        return V3{p.x,depth,p.z+.003f};
    };
    V3 foot{axle,depth,.114f};
    for (int i=0; i<40; ++i)
        g.tri(liner(i/40.f),liner((i+1)/40.f),foot,recess);
    g.tri({liner(0).x,depth,.114f},liner(0),foot,recess);
    g.tri(liner(1),{liner(1).x,depth,.114f},foot,recess);
    // Fan out from the two ends of the shoulder to the lower jambs.
    for (float sign : {-1.f,1.f}) {
        float edge = axle+sign*.52f, jambX = axle+sign*(reach+.025f);
        auto jamb = [&](float v) {
            return flank(lerp(edge,jambX,v),lerp(edgeZ(edge),lowerZ(jambX),v));
        };
        for (int i=0; i<12; ++i) {
            float a = i/12.f, b = (i+1)/12.f;
            if (sign<0) std::swap(a,b);
            g.quad(jamb(a),sidePoint(edge,a),sidePoint(edge,b),jamb(b),paint);
        }
    }
}

V3 doorPoint(float t,float v) {
    float aft = -.791f+.073f*v;
    float forward = -.56f+.532f*smooth(0,1,v);
    float x = t<0 ? lerp(-.84f,aft,t+1) : t<1 ? lerp(aft,forward,t) : lerp(forward,.84f,t-1);
    V3 p = sidePoint(x,v);
    p.y -= .054f*std::sin(v*Pi)*smooth(1.57f,1.f,t)*smooth(-.5f,1.f,t);
    return p;
}

void doors(Geo g, Mat paint) {
    auto leaf = [&](float a,float b,float top,float base,int n,int k) {
        skin(g,paint,n,k,[&](float u,float v) {
            return doorPoint(lerp(a,b,u),lerp(top,base,v));
        });
    };
    leaf(-1,0,0,1,4,12);

    leaf(0,1,0,1.f/6,10,2);
    leaf(0,1,11.f/12,1,10,1);
    auto inlet = [](float u,float v,float d) {
        V3 p = doorPoint(u,lerp(1.f/6,11.f/12,v));
        return lerp(p,V3{-.801f+.115f*u,.701f,.639f-.279f*v},d);
    };
    for (float side : {0.f,1.f}) {
        skin(g,carbon,9,3,[&](float u,float d){ return inlet(side,u,d); },side==0);
        skin(g,carbon,10,3,[&](float u,float d){ return inlet(u,side,d); },side!=0);
    }
    skin(g,recess,1,1,[&](float u,float v){return inlet(u,v,1);});
    for (int i=1; i<5; ++i) {
        skin(g,graphite,8,3,[&](float u,float v) {
            return inlet(u,i*.19f+.048f*v,.15f+.64f*v);
        },true);
    }
    // Floating door hem, the low inner rocker and the exposed floor blade.
    skin(g,carbon,42,3,[](float u,float v) {
        float x = lerp(-.84f,.84f,u);
        V3 p = sidePoint(x,1);
        return lerp(p,V3{x,.702f,.155f},v);
    });
    skin(g,carbon,42,4,[](float u,float v) {
        float x = lerp(-.84f,.84f,u);
        return V3{x,lerp(.702f,.937f+.039f*std::cos(3.9f*x),v),.155f+.031f*v*v};
    });
    skin(g,graphite,42,2,[](float u,float v) {
        float x = lerp(-.84f,.84f,u);
        return V3{x,.937f+.039f*std::cos(3.9f*x)-.014f*v,.186f-.059f*v};
    });
    // The same boundary curves drive both leaves, the 2 mm bevel and the 3 mm gap.
    auto seam = [](int edge,float v,float offset) {
        float span = .84f-doorPoint(1,v).x;
        return (edge==0 ? 1.055f : 1.89f-.135f*v)+offset/span;
    };
    for (int i=0; i<3; ++i) {
        skin(g,paint,i==1 ? 20 : 4,12,[&](float u,float v) {
            float a = i==0 ? 1.f : seam(i-1,v,.0035f);
            float b = i==2 ? 2.f : seam(i,v,-.0035f);
            return doorPoint(lerp(a,b,u),v);
        });
    }
    for (int edge : {0,1}) {
        skin(g,recess,1,12,[&](float u,float v) {
            V3 p = doorPoint(seam(edge,v,.003f*(u-.5f)),v);
            p.y -= .003f;
            return p;
        });
        for (float side : {-1.f,1.f}) {
            skin(g,paint,2,12,[&](float u,float v) {
                V3 p = doorPoint(seam(edge,v,side*(.0015f+.002f*u)),v);
                p.y -= .003f*(1-u)*(1-u);
                return p;
            },side<0);
        }
    }
}

// The four walls share a throat just inboard of the wheel tubs. Both ends are open.
V3 mouth(bool front,float u,float v) {
    if (front) {
        float y = lerp(.239f+.115f*v,.784f+.036f*v,u);
        return shell(nose,y,.155f+.24f*v+.018f*u);
    }
    float y = lerp(.24f+.076f*v,.868f-.203f*v,u);
    return {tail+.037f*(1-v),y,.255f+.455f*v-.016f*u};
}

void tunnels(Geo g) {
    for (bool front : {true,false}) {
        auto wall = [=](float u,float v,float t) {
            V3 p = mouth(front,u,v);
            V3 throat{front ? 1.837f : -1.803f,.211f+.259f*u,.159f+.191f*v};
            return lerp(p,throat,t*(.08f+.92f*t*(2-t)));
        };
        for (float side : {0.f,1.f}) {
            skin(g,carbon,8,6,[&](float u,float t){return wall(u,side,t);},front==(side>0));
            skin(g,recess,8,6,[&](float v,float t){return wall(side,v,t);},front==(side==0));
        }
        // Polished leading edges and fine, swept guide vanes.
        for (int i=1; i<=3; ++i) {
            float v = i*.214f;
            skin(g,steel(0x29343b,.4f),10,3,[&](float u,float t){
                return wall(u,v+.086f*t,.22f+.37f*t+.039f*u);
            },!front);
            skin(g,steel(0x697883),10,1,[&](float u,float t){
                return wall(u,v-.014f*t,.22f+.039f*u);
            },front);
        }
    }
    for (float side : {0.f,1.f}) {
        skin(g,recess,12,1,[&](float t,float u) {
            float x = lerp(-1.803f,1.837f,t);
            float dip = .153f*smooth(.99f,.75f,std::abs(x));
            return V3{x,.211f+.259f*u,.159f+side*(.191f-dip)};
        },side!=0);
        skin(g,recess,12,1,[&](float t,float v) {
            float x = lerp(-1.803f,1.837f,t);
            float dip = .153f*smooth(.99f,.75f,std::abs(x));
            return V3{x,.211f+.259f*side,.159f+v*(.191f-dip)};
        },side==0);
    }
}

V3 brow(float y) {
    if (y<rootY(nose)) {
        float v = y/rootY(nose);
        return shell(nose,y,deckZ(nose)+.009f*(1-v*v));
    }
    if (y<railY(nose)) return channel(nose,(y-rootY(nose))/(railY(nose)-rootY(nose)));
    float a = 0, b = 1;
    for (int i=0;i<18;++i) {
        float t = .5f*(a+b);
        if (shoulder(nose,t).y<y) a=t;
        else b=t;
    }
    return shoulder(nose,.5f*(a+b));
}

void prow(Geo g, Mat paint) {
    auto crown = [](float y,float t) {
        float z = .395f+.018f*sat((y-.354f)/.466f);
        V3 p = lerp(shell(nose,y,z),brow(y),t);
        p.x += .013f*t*(1-t)*4;
        return p;
    };
    skin(g,paint,42,4,[&](float u,float v){return crown(edgeY(nose)*u,v);});
    skin(g,paint,11,7,[](float u,float v){
        V3 p = mouth(true,0,v);
        p = shell(nose,p.y*u,p.z);
        p.x += .035f*(1-u*u)*std::sin(Pi*v);
        return p;
    });
    skin(g,paint,5,7,[](float u,float v){
        V3 p = mouth(true,1,v);
        V3 q = sidePoint(nose,1-v*(.413f-.155f)/(edgeZ(nose)-.155f));
        return lerp(p,q,u);
    });
    skin(g,carbon,22,3,[](float u,float v) {
        float y = .944f*u;
        float z = .155f+.018f*sat((y-.239f)/.545f);
        return lerp(shell(nose,y,z),V3{2.38f-.327f*u*u,y,.138f+.013f*u},v);
    },true);
    skin(g,graphite,22,2,[](float u,float v) {
        return V3{2.38f-.327f*u*u-.014f*v,.944f*u,.138f+.013f*u-.035f*v};
    },true);
    // Three vertical projectors sit in one swept, deep-cut brow on each side.
    auto light = [&](float u,float v,float depth) {
        V3 p = crown(.445f+.366f*u+.037f*v,.075f+.836f*v);
        p.x += depth;
        return p;
    };
    skin(g,recess,18,5,[&](float u,float v){return light(u,v,.003f);});
    for (int i=0; i<3; ++i) {
        float s = .101f+.32f*i;
        skin(g,graphite,4,5,[&](float u,float v){return light(s+.165f*u,.08f+.84f*v,.006f);});
        skin(g,lit(0xe4faff,8),4,6,[&](float u,float v){
            return light(s+.027f+.102f*u,.128f+.746f*v,.01f+.005f*std::sin(Pi*u));
        });
    }
}

void tailLamp(Geo g,V2 a,V2 b,float width,Mat lens) {
    V2 n = right(unit(b-a));
    auto rim = [&](float u,float v,float x,float surround) {
        V2 p = lerp(a,b,u)+n*((v-.5f)*(width+surround));
        return V3{x,p.x,p.y};
    };
    skin(g,recess,8,2,[&](float u,float v){return rim(u,v,-2.17f,.024f);},true);
    skin(g,lens,8,3,[&](float u,float v){return rim(u,v,-2.176f,0);},true);
    for (float side : {0.f,1.f}) {
        skin(g,graphite,8,1,[&](float u,float v){
            return rim(u,side,lerp(-2.176f,-2.17f,v),.024f*v);
        },side!=0);
        skin(g,carbon,8,1,[&](float u,float v){
            return rim(u,side,lerp(-2.17f,-2.098f,v),.024f);
        },side!=0);
        skin(g,recess,2,1,[&](float u,float v){
            return rim(side,u,lerp(-2.176f,-2.098f,v),.024f*v);
        },side==0);
    }
}

void exhaust(Geo g) {
    auto exit = [](float u,float depth,float r) {
        float a = Pi*(u-.5f);
        return V3{tail+depth,.157f*r*std::cos(a),.566f+.092f*r*std::sin(a)};
    };
    // Rectangular center pylon transitions into a rolled titanium oval.
    skin(g,carbon,32,6,[&](float u,float v) {
        float z = .255f+.455f*sat((u-.25f)*2);
        V3 p = mouth(false,0,(z-.255f)/.455f);
        p.y *= sat(4*std::min(u,1-u));
        return lerp(p,exit(u,-.022f,1.21f),v);
    },true);
    skin(g,bronze,32,5,[&](float u,float v) {
        return exit(u,-.022f-.028f*std::sin(Pi*v),1.21f-.21f*v);
    },true);
    skin(g,steel(0x433e43,.55f),32,4,[&](float u,float v) {
        return exit(u,-.022f+.183f*v,1-.184f*v);
    },true);
    // The perforated inner heat shield sits behind the rolled lip.
    for (int i=0; i<18; ++i) {
        skin(g,steel(0x756666,.43f),2,2,[&](float u,float v){
            return exit((i+.21f+.58f*u)/18,.001f+.046f*v,.946f-.045f*v);
        },true);
    }
    for (int i=0; i<32; ++i)
        g.tri({tail+.161f,0,.566f},exit((i+1)/32.f,.161f,.816f),exit(i/32.f,.161f,.816f),recess);
}

// A swept, hollow-section camera stalk with an inset rear-facing lens.
void cameraPod(Geo g, Mat paint) {
    auto stalk = [](float u,float v) {
        V3 p = bezier({.615f,.702f,.732f},{.593f,.77f,.831f},
                      {.467f,.825f,.846f},{.453f,.914f,.873f},u);
        float t = v*Tau;
        return p+V3{(.026f+.012f*(1-u))*std::cos(t),0,.012f*std::sin(t)};
    };
    skin(g,carbon,10,8,stalk);
    auto pod = [](float u,float v) {
        float r = .81f+.21f*std::sin(Pi*u)-.77f*u*u*u;
        float t = Tau*v;
        return V3{.398f+.175f*u,.922f-.031f*u+r*.079f*std::cos(t),
                  .889f-.011f*u+.036f*r*std::sin(t)};
    };
    skin(g,paint,10,8,[&](float u,float v){return pod(u,.5f*v);},true);
    skin(g,carbon,10,8,[&](float u,float v){return pod(u,.5f+.5f*v);},true);
    for (int i=0; i<16; ++i) {
        float a = i/16.f, b = (i+1)/16.f;
        g.tri({.398f,.922f,.889f},pod(0,b),pod(0,a),recess);
        g.tri({.573f,.891f,.878f},pod(1,a),pod(1,b),paint);
    }
    g.tube({.399f,.943f,.89f},{.386f,.943f,.89f},.018f,graphite,12);
    g.tube({.386f,.943f,.89f},{.384f,.943f,.89f},.013f,glass(0x112a3a),12);
}

void tailPanel(Geo g,Mat paint) {
    exhaust(g);
    skin(g,paint,16,4,[](float u,float v) {
        V3 a = mouth(false,sat((u*.665f-.316f)/.349f),1);
        a.y = .665f*u;
        return lerp(a,V3{tail,trayEdge*u,.82f},v);
    },true);
    auto corner = [](float s) {return sidePoint(tail,1-.87f*s);};
    skin(g,paint,12,4,[&](float u,float v){
        return lerp(lerp(mouth(false,1,1),corner(1),u),shoulder(tail,u),v);
    },true);
    skin(g,paint,9,14,[&](float u,float v){
        V3 p = lerp(mouth(false,1,v),corner(v),u);
        p.x -= .021f*std::sin(Pi*u);
        return p;
    },true);
    // The outer lamp cassette spans both strips and returns into the flared cheek.
    auto cassette = [](float u,float v) {
        float y = lerp(.801f,.926f,u)-.156f*v;
        return V3{-2.167f,y,lerp(.441f,.782f,v)};
    };
    skin(g,recess,3,12,cassette,true);
    for (float side : {0.f,1.f}) {
        skin(g,carbon,12,2,[&](float u,float v) {
            V3 p = cassette(side,u);
            p.x += v*(.07f+.055f*(1-u));
            p.y -= .01f*v;
            return p;
        },side==0);
        skin(g,carbon,3,1,[&](float u,float v){
            V3 p = cassette(u,side);
            p.x += v*(.07f+.055f*(1-side));
            p.y -= .01f*v;
            return p;
        },side!=0);
    }
    // Horizontal bridges support the reverse lenses inside each tall outlet.
    skin(g,carbon,12,2,[](float u,float v) {
        return V3{-2.165f,.273f+.53f*u,.46f+.046f*v};
    },true);
    for (float v : {0.f,1.f}) {
        skin(g,graphite,12,1,[&](float u,float t){
            return V3{-2.165f+.058f*t,.273f+.53f*u,.46f+.046f*v};
        },v!=0);
    }
    tailLamp(g,{.896f,.47f},{.755f,.755f},.034f,lit(0xff2516,3));
    tailLamp(g,{.826f,.47f},{.685f,.755f},.032f,Mat{0x66131a,.21f,.43f});
    tailLamp(g,{.508f,.485f},{.608f,.485f},.025f,Mat{0x69767b,.17f,.52f});
}

void undertray(Geo g) {
    auto diffuser = [](float u,float v) {
        float y = .868f*v;
        float z = .255f-.016f*sat((y-.24f)/.628f);
        return V3{lerp(tail+.037f,-1.789f,u),y,lerp(z,.114f,u*(2-u))};
    };
    skin(g,carbon,9,12,diffuser,true);
    for (float y : {.103f,.284f,.538f,.788f}) {
        auto strake = [&](float u,float v) {
            V3 p = diffuser(u,y/.868f);
            p.x -= .048f*v*(1-u);
            p.z = lerp(p.z,.089f+.023f*u,v);
            p.y += .042f*v*(1-u);
            return p;
        };
        for (float side : {0.f,1.f}) {
            skin(g,carbon,8,1,[&](float u,float v){return strake(u,v)+V3{0,.012f*side,0};},side==0);
        }
        skin(g,graphite,1,1,[&](float u,float v){return strake(0,v)+V3{0,.012f*u,0};});
        skin(g,carbon,8,1,[&](float u,float v){return strake(u,1)+V3{0,.012f*v,0};},true);
    }
    skin(g,recess,4,1,[](float u,float v){return V3{lerp(-1.789f,1.818f,u),.485f*v,.114f};},true);
    skin(g,carbon,42,2,[](float u,float v){
        float x = lerp(-.84f,.84f,u);
        return V3{x,lerp(.485f,.923f+.039f*std::cos(3.9f*x),v),.114f+.013f*v};
    },true);
    skin(g,carbon,22,3,[](float u,float v){
        return lerp(V3{1.818f,.904f*u,.114f},V3{2.366f-.327f*u*u,.944f*u,.103f+.013f*u},v);
    });
    // Behind the cockpit the rear tubs are narrower than the front steering pockets.
    g.quad({-1.789f,.485f,.114f},{-1.789f,.628f,.114f},
           {-.84f,.628f,.114f},{-.84f,.485f,.114f},recess);
    for (float side : {-1.f,1.f}) {
        float x = .84f*side, depth = side>0 ? .485f : .628f;
        float end = side>0 ? .93f : .939f;
        skin(g,carbon,3,2,[&](float u,float v) {
            float at = lerp(x,side*end,u);
            return V3{at,lerp(depth,sidePoint(at,1).y,v),lerp(.114f,lowerZ(at),v*v)};
        },side>0);
        skin(g,carbon,1,2,[&](float u,float v) {
            float at = side*end;
            return V3{at,lerp(depth,sidePoint(at,1).y,u),lerp(lerp(.114f,lowerZ(at),u*u),lowerZ(at)+.003f,v)};
        },side<0);
    }
    skin(g,carbon,12,2,[](float u,float v) {
        V3 p = sidePoint(lerp(1.79f,nose,u),1);
        return lerp(p,V3{lerp(1.818f,2.039f,u),lerp(.904f,.944f,u),lerp(.114f,.116f,u)},v);
    });
    g.quad({1.79f,.485f,.114f},{1.79f,.904f,.114f},
           {1.818f,.904f,.114f},{1.818f,.485f,.114f},recess);
    g.quad({1.79f,.485f,.114f},{1.79f,.485f,.158f},
           {1.79f,sidePoint(1.79f,1).y,.155f},{1.79f,.904f,.114f},recess);
    g.quad({2.039f,.944f,.116f},{2.053f,.944f,.151f},
           shell(nose,.944f,.173f),sidePoint(nose,1),carbon);
    skin(g,carbon,12,3,[&](float u,float v) {
        V3 p = sidePoint(lerp(tail,-1.789f,u),1);
        return lerp(p,diffuser(u,1),v);
    });
    skin(g,carbon,4,1,[&](float u,float v) {
        return lerp(sidePoint(tail,1),diffuser(0,1),u)+V3{.03f*v,0,-.036f*v};
    },true);
}

} // namespace

void vesper(Geo g,const Spec& s) {
    Mesh right;
    Geo half{right};
    const Mat paint = lacquer(s.color);
    topsides(half,paint);
    wheelCut(half,paint,s.wheelbase*.5f,s.frontRadius);
    wheelCut(half,paint,-s.wheelbase*.5f,s.rearRadius);
    doors(half,paint);
    cameraPod(half,paint);
    for (float a : {tail,1.88f}) {
        float b = a==tail ? -1.88f : nose;
        skin(half,paint,12,12,[=](float u,float v){return sidePoint(lerp(a,b,u),v);});
    }
    tunnels(half);
    prow(half,paint);
    tailPanel(half,paint);
    undertray(half);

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

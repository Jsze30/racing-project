#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat carbon{0x20292e,.29f,.36f};
constexpr Mat recess{0x0c1116,.57f,.13f};
constexpr Mat graphite = steel(0x495860,.32f);
constexpr Mat titanium = steel(0x9fabb1,.24f);
constexpr Mat bronze = steel(0xc19968,.28f);
constexpr float tail = -2.16f, nose = 2.255f;
constexpr float hingeLip = -1.776f, trayEdge = .664f;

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
    float t = sat((x-1.89f)/(nose-1.89f));
    float front = t*t*(1.85f-.85f*t);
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
    float keel = .038f*smooth(hingeLip,-1.14f,x)*smooth(-.19f,-.86f,x)*smooth(.15f,0,v);
    return shell(x,rootY(x)*v,lerp(roof,deckZ(x),w*(.135f+.865f*w*w))+keel);
}

// Six stepped panes on each bank meet the carbon backbone. The edges
// curl back to the shell, so even the narrow last pane has a closed end.
float coverStation(float u,float v) {
    return lerp(-1.535f,-.685f,u)+.122f*sat((v-.144f)/.504f);
}

void engineCover(Geo g,Mat paint) {
    // The raised keel dies into the canopy at both ends. The outboard
    // rails pick up the same sweep as the tips of the six panes.
    auto rail = [&](Mat m,float a,float b,float za,float zb) {
        skin(g,m,36,2,[&](float u,float v) {
            float t = lerp(a,b,v);
            float height = lerp(za,zb,v)*std::sin(Pi*u);
            return canopyPoint(coverStation(u,t),t)+Up*height;
        });
    };
    rail(carbon,0,.059f,.038f,.036f);
    rail(bronze,.059f,.078f,.036f,.032f);
    rail(graphite,.078f,.118f,.032f,.007f);
    rail(recess,.118f,.144f,.007f,0);
    rail(graphite,.648f,.665f,0,.014f);
    rail(paint,.665f,.702f,.014f,.016f);
    rail(carbon,.702f,.72f,.016f,0);
    for (int i=0; i<6; ++i) {
        auto strip = [&](Mat m,int steps,float a,float b,float start,float end) {
            skin(g,m,steps,10,[&](float u,float v) {
                float t = lerp(.144f,.648f,v);
                float station = (i+lerp(a,b,u))/6;
                float x = coverStation(station,t);
                float span = smooth(0,.2f,v)*smooth(1,.8f,v);
                float h = lerp(start,end,m.surface==Surface::Glass ? u*u : u);
                float crown = .011f*std::sin(Pi*v)*std::sin(Pi*station);
                return canopyPoint(x,t)+Up*((h+crown)*span);
            });
        };
        strip(graphite,1,0,.05f,i ? -.012f : 0.f,.015f);
        strip(i==0 ? bronze : titanium,1,.05f,.124f,.015f,.02f);
        strip(glass(0x26404c),4,.124f,.915f,.02f,-.012f);
        strip(recess,1,.915f,1,-.012f,i==5 ? 0.f : -.012f);
    }
}

void greenhouse(Geo g,Mat paint) {
    constexpr Mat screen = glass(0x172328,0);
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
    auto glazing = [&](Mat m,int count,auto from,auto to) {
        panel(m,count,1,.72f,.739f,from,to);
        panel(m,count,9,.739f,.981f,from,to);
        panel(m,count,1,.981f,1,from,to);
    };
    auto full = [&](Mat m, int count, auto from, auto to) {
        panel(m,count,9,0,.648f,from,to);
        panel(m,count,1,.648f,.706f,from,to);
        panel(m,count,1,.706f,.72f,from,to);
        glazing(m,count,from,to);
    };
    auto back = [](float v) { return coverStation(0,v); };
    auto front = [](float v) { return coverStation(1,v); };
    panel(carbon,6,10,0,.72f,tip,back);
    engineCover(g,paint);
    panel(carbon,5,9,0,.648f,front,quarter);
    panel(carbon,5,1,.648f,.706f,front,quarter);
    panel(carbon,5,1,.706f,.72f,front,quarter);
    glazing(carbon,30,tip,quarter);
    panel(carbon,20,9,0,.648f,quarter,header);
    panel(carbon,20,1,.648f,.706f,quarter,header);
    panel(graphite,20,1,.706f,.72f,quarter,header);
    panel(recess,20,1,.72f,.739f,quarter,header);
    panel(glass(0x111b20,0),20,9,.739f,.981f,quarter,header);
    panel(recess,20,1,.981f,1,quarter,header);
    auto bead = [&](float v) { return header(v)+.025f; };
    auto seal = [&](float v) { return rail(v)+.022f; };
    auto foot = [](float) { return 1.208f; };
    full(carbon,1,header,bead);
    full(titanium,1,bead,rail);
    full(recess,1,rail,seal);
    full(screen,23,seal,foot);
    full(recess,1,foot,cowl);
}

float railY(float x) {
    float shoulderLine = section(x,{{hingeLip,trayEdge},{-1.45f,.456f},{-1.04f,.615f},{-.57f,.75f},
                                    {.1f,.773f},{.8f,.69f},{1.33f,.494f},{1.88f,.419f},{nose,.326f}});
    float duct = smooth(hingeLip,-1.43f,x)*smooth(-.52f,-.85f,x);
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
    // Start the climb earlier alongside the front steering pocket. The
    // channel must pass over its inboard corner before it reaches the rail.
    float arch = smooth(.82f,1.07f,x)*smooth(1.54f,1.23f,x);
    float rise = smooth(.29f-.21f*arch,1-.18f*arch,v);
    float z = lerp(deckZ(x),railZ(x),rise)-drop*(1-.34f*arch)*4*v*(1-v);
    return shell(x,y,z);
}

V3 shoulder(float x,float t) {
    float a = railY(x), b = edgeY(x), z = edgeZ(x);
    float h = section(x,{{tail,.829f},{-1.4f,.985f},{-.8f,.827f},{0,.766f},
                         {.55f,.779f},{1.38f,.914f},{1.72f,.829f},{nose,.55f}});
    V3 q = bezier({x,a,railZ(x)}, {x,lerp(a,b,.38f),h},
                  {x,b-.022f,h+.016f}, {x,b,z},t);
    float crest = smooth(1.02f,1.58f,x)*smooth(nose,1.91f,x)
                + smooth(-.72f,-1.22f,x)*smooth(tail,-1.65f,x);
    q.z += .016f*crest*smooth(.21f,0,std::abs(t-.77f));
    return shell(x,q.y,q.z);
}

// Cut the cooling slots into the parent patch. Each rolled lip turns down
// into a dark throat and the blade ends are captured by the side returns.
template<class SurfacePoint>
void extractor(Geo g,Mat paint,SurfacePoint surface,float a,float b,
               int inner,int span,int outer,int count,float sweep) {
    float divisions = float(inner+span+outer);
    auto point = [&](float u,float v) {
        float crossflow = v*(1-v)*4*std::sin(Pi*u);
        return surface(lerp(a,b,u)+sweep*crossflow,v);
    };
    auto slot = [&](float u,float v) {return point(u,(inner+v*span)/divisions);};
    for (float side : {0.f,1.f}) {
        skin(g,paint,3*count,side ? outer : inner,[&](float u,float v) {
            float station = side ? 1-(1-v)*outer/divisions : v*inner/divisions;
            return point(u,station);
        });
        skin(g,carbon,3*count,1,[&](float u,float d) {
            return slot(u,side)-Up*(.034f*d);
        },side!=0);
        skin(g,graphite,span,1,[&](float v,float d) {
            return slot(side,v)-Up*(.034f*d);
        },side==0);
    }
    skin(g,recess,3*count,span,[&](float u,float v) {return slot(u,v)-Up*.034f;});
    for (int i=0; i<count; ++i) {
        auto slat = [&](float t,float v,float lift) {
            if (a>0) t = 1-t;
            return slot((i+t)/count,v)+Up*(lift+.013f*std::sin(Pi*v));
        };
        skin(g,titanium,1,span,[&](float u,float v) {
            return slat(.13f+.055f*u,v,lerp(-.009f,-.002f,u));
        },a>0);
        skin(g,graphite,2,span,[&](float u,float v) {
            return slat(.185f+.66f*u,v,-.002f-.021f*u*u);
        },a>0);
    }
}

V3 cover(float u,float v,float d) {
    float x = lerp(1.24f,nose,u);
    float rise = .009f*(1-v*v)*smooth(1.24f,1.7f,x);
    return shell(x,rootY(x)*v,deckZ(x)+rise+d*std::sin(Pi*u));
}

void serviceBay(Geo g,Geo lid) {
    // Match the outer rail stations and the split across the nose and cowl.
    auto panel = [](float u,float v,float depth) {
        float i = 33*u, j = 23*v;
        float x = i<14 ? lerp(1.24f,1.54f,i/14) : i<17 ? lerp(1.54f,1.596f,(i-14)/3)
                : i<23 ? lerp(1.596f,1.954f,(i-17)/6) : lerp(1.954f,nose,(i-23)/10);
        float t = j<4 ? .944f*j/4 : j<5 ? .944f+.016f*(j-4)
                : j<6 ? .96f+.024f*(j-5) : .984f+.016f*(j-6);
        V3 p = j<7 ? cover((x-1.24f)/(nose-1.24f),t,0) : channel(x,(j-7)/16);
        // Press two ribs into the backing and clear the recessed extractor blades.
        float rib = smooth(1.4f,0,std::min(std::abs(j-3),std::abs(j-21)));
        float pocket = smooth(1.51f,1.59f,x)*smooth(2.04f,1.96f,x)*smooth(7,10,j)*smooth(22,19,j);
        return p-Up*(depth*(.012f+.012f*rib+.046f*pocket));
    };
    skin(lid,carbon,33,23,[&](float u,float v){return panel(u,v,1);},true);
    auto floor = [](float u,float v){return V3{lerp(1.35f,2.12f,u),.255f*v,.38f};};
    auto edge = [&](int count,auto uv,bool reverse) {
        skin(lid,graphite,count,1,[&](float t,float d) {
            V2 a = uv(t);
            return panel(a.x,a.y,d);
        },reverse);
        // Turn inboard before dropping past the top of the steering pocket.
        skin(g,carbon,count,4,[&](float t,float d) {
            V2 a = uv(t);
            V3 p = panel(a.x,a.y,0), q = floor(a.x,a.y);
            float drop = lerp(d,d*d,.8f*smooth(.435f,.49f,p.y));
            return V3{lerp(p.x,q.x,d),lerp(p.y,q.y,d),lerp(p.z,q.z,drop)};
        },!reverse);
    };
    edge(33,[](float u){return V2{u,1};},false);
    for (float side : {0.f,1.f}) edge(23,[=](float v){return V2{side,v};},side!=0);
    skin(g,recess,1,1,floor);
    g.box({1.46f,.182f,.442f},{.158f,.118f,.128f},recess);
    g.tube({1.46f,.182f,.504f},{1.46f,.182f,.518f},.042f,graphite,12);
    g.tube({1.46f,.182f,.518f},{1.46f,.182f,.527f},.018f,bronze,6);
    g.beam({1.49f,.182f,.485f},{1.76f,.036f,.427f},.033f,.028f,graphite);
    g.box({1.76f,.04f,.405f},{.084f,.08f,.054f},carbon);
    for (float x : {1.88f,1.96f,2.04f}) g.box({x,.124f,.385f},{.022f,.248f,.014f},carbon);
}

void topsides(Geo g,Mat paint,Mesh* hood) {
    greenhouse(g,paint);
    Mesh right;
    Geo lid = hood ? Geo{right} : g;
    // Separate the nose service cover from the sloping wings with a
    // narrow recessed shut line. The gap closes at the two cross seams.
    skin(lid,paint,26,4,[&](float u,float v) {return cover(u,v*.944f,0);});
    skin(lid,graphite,26,1,[&](float u,float v) {return cover(u,.944f+.016f*v,-.004f*v);});
    skin(lid,recess,26,1,[&](float u,float v) {return cover(u,.96f+.024f*v,-.004f);});
    skin(lid,paint,26,1,[&](float u,float v) {return cover(u,.984f+.016f*v,-.004f*(1-v));});
    auto strip = [&](auto surface,float a,float b,int nx,int ny,bool onLid=false) {
        skin(onLid ? lid : g,paint,nx,ny,[&](float u,float v) {return surface(lerp(a,b,u),v);});
    };
    strip(channel,hingeLip,-1.676f,3,16);
    extractor(g,paint,channel,-1.676f,-.865f,2,9,5,9,.054f);
    strip(channel,-.865f,.82f,43,16);
    strip(channel,.82f,1.24f,20,16);
    strip(channel,1.24f,1.54f,14,16,true);
    strip(channel,1.54f,1.596f,3,16,true);
    extractor(lid,paint,channel,1.596f,1.954f,3,9,4,2,.062f);
    strip(channel,1.954f,nose,10,16,true);
    if (hood) {
        serviceBay(g,lid);
        mirrorBody(Geo{*hood},right);
    }

    // Louvres sit on the inboard slopes above the tubs, clear of the liners.
    strip(shoulder,tail,-1.59f,16,13);
    extractor(g,paint,shoulder,-1.59f,-1.184f,4,4,5,4,-.054f);
    strip(shoulder,-1.184f,1.104f,59,13);
    extractor(g,paint,shoulder,1.104f,1.48f,4,4,5,4,.048f);
    strip(shoulder,1.48f,nose,21,13);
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
            float x = lerp(edge,jambX,v);
            return flank(x,lerp(edgeZ(x),lowerZ(jambX),v));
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
        auto vane = [&](float u,float d,float drop) {
            return inlet(u,i*.19f+.048f*d+drop,.095f+.69f*d);
        };
        skin(g,graphite,8,3,[&](float u,float v) {return vane(u,v,0);},true);
        skin(g,titanium,8,1,[&](float u,float v) {return vane(u,0,.024f*v);});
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
    auto sill = [&](Mat m,float from,float to) {
        skin(g,m,42,1,[&](float u,float v) {
            float x = lerp(-.84f,.84f,u);
            float h = lerp(from,to,v);
            return V3{x,.937f+.039f*std::cos(3.9f*x)-.014f*h,.186f-.059f*h};
        });
    };
    sill(bronze,0,.107f);
    sill(graphite,.107f,1);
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

// The rear cooling outlets and the Venturi roof share a rolled, arched sill.
float venturiRise(float u) {
    return section(u,{{0,0},{.12f,.044f},{.38f,.099f},{.57f,.104f},
                      {.81f,.079f},{.96f,.03f},{1,0}});
}

// The four walls share a throat just inboard of the wheel tubs. Both ends are open.
V3 mouth(bool front,float u,float v) {
    if (front) {
        float y = lerp(.239f+.115f*v,.784f+.036f*v,u);
        return shell(nose,y,.155f+.24f*v+.018f*u);
    }
    float y = lerp(.24f+.076f*v,.868f-.203f*v,u);
    return {tail+.037f*(1-v),y,.255f+.455f*v-.016f*u+venturiRise(u)*(1-v)*(1-v)};
}

V3 ductPoint(bool front,float u,float v,float t) {
    V3 throat{front ? 1.837f : -1.803f,.211f+.259f*u,.159f+.191f*v};
    return lerp(mouth(front,u,v),throat,t*(.08f+.92f*t*(2-t)));
}

// An expanded metal guard protects the vanes. Fold the two sides of
// each punched diamond in opposite directions to pick up passing light.
void outletScreen(Geo g) {
    constexpr int columns = 11, rows = 8;
    auto point = [](float u,float v,float t) {
        return ductPoint(false,u/columns,v/rows,t);
    };
    for (int j=0; j<rows; ++j) {
        for (int i=0; i<columns; ++i) {
            auto diamond = [&](float x,float y,float r,float t) {
                return point(i+.5f+x*r,j+.5f+y*r,t);
            };
            for (float s : {-1.f,1.f}) {
                V3 a = diamond(0,s,.5f,.36f), b = diamond(s,0,.5f,.36f);
                V3 c = diamond(0,s,.425f,.368f), d = diamond(s,0,.425f,.368f);
                V3 e = diamond(-s,0,.5f,.36f), f = diamond(-s,0,.425f,.368f);
                constexpr Mat dark = steel(0x394247,.43f), light = steel(0x77858b,.36f);
                g.quad(a,b,d,c,s>0 ? dark : light);
                g.quad(e,a,c,f,s>0 ? dark : light);
                auto corner = [&](float u,float v) {
                    return point(i+.5f+.5f*s*u,j+.5f+.5f*s*v,.368f);
                };
                g.quad(a,corner(.15f,1),corner(1,.15f),b,s>0 ? light : dark);
                g.quad(e,corner(-1,.15f),corner(-.15f,1),a,s>0 ? light : dark);
            }
        }
    }
}

void tunnels(Geo g) {
    outletScreen(g);
    // Matte outlet floors and vanes soften headlight glare through the rear screen.
    constexpr Mat lining{recess.color,.8f,recess.metal};
    for (bool front : {true,false}) {
        auto wall = [=](float u,float v,float t) { return ductPoint(front,u,v,t); };
        for (float side : {0.f,1.f}) {
            const Mat finish = !front && side==0 ? lining : carbon;
            skin(g,finish,!front && side==0 ? 32 : 8,6,[&](float u,float t){
                return wall(u,side,t);
            },front==(side>0));
            skin(g,recess,8,6,[&](float v,float t){return wall(side,v,t);},front==(side==0));
        }
        // One angled rib on each side of the bridge socket. The front
        // ducts share this profile.
        for (float offset : {.235f,.838f}) {
            auto rib = [&](float v,float d,float w) {
                float u = offset+.112f*(v-.5f)+w;
                return wall(u,v,.064f+.221f*d);
            };
            skin(g,titanium,10,1,[&](float v,float t) {
                return rib(v,0,.022f*t);
            },front);
            for (float side : {0.f,1.f}) {
                skin(g,graphite,10,2,[&](float v,float t) {
                    return rib(v,t,.022f*side);
                },front==(side>0));
            }
        }
        if (front) {
            // Folded cooling fins behind the three swept intake blades.
            for (int i=0; i<9; ++i) {
                const float u = (i+.5f)/9;
                const V3 a = wall(u,0,.75f), b = wall(u,1,.75f);
                g.quad(a,b,wall(u-.021f,1,.766f),wall(u-.021f,0,.766f),graphite);
                g.quad(b,a,wall(u+.021f,0,.766f),wall(u+.021f,1,.766f),carbon);
            }
        }
        for (int i=1; i<=3; ++i) {
            const float v = i*.224f;
            if (!front) {
                skin(g,lining,10,3,[&](float u,float t){
                    return wall(u,v+.086f*t,.405f+.37f*t+.039f*u);
                },true);
                skin(g,titanium,10,1,[&](float u,float t){
                    return wall(u,v-.025f*t,.405f+.039f*u);
                });
                continue;
            }
            // Wrap the leading edge back under the blade behind the two ribs.
            auto blade = [&](Mat m,int rows,float h0,float t0,float h1,float t1) {
                skin(g,m,10,rows,[&](float u,float t) {
                    const float depth = lerp(t0,t1,t);
                    const float bow = .036f*std::sin(Pi*u)*(1-depth);
                    return wall(u,v+lerp(h0,h1,t)+bow,.316f+.039f*u+depth);
                },true);
            };
            blade(steel(0x29343b,.4f),3,.086f,.37f,.015f,.027f);
            blade(titanium,1,.015f,.027f,-.010f,0);
            blade(graphite,1,-.010f,0,-.040f,.015f);
            blade(carbon,3,-.040f,.015f,.086f,.37f);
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

V3 crown(float y,float t) {
    float z = .395f+.018f*sat((y-.354f)/.466f);
    V3 p = lerp(shell(nose,y,z),brow(y),t);
    p.x += .013f*t*(1-t)*4*smooth(.887f,.835f,y);
    return p;
}

void headlights(Geo g,Mat paint) {
    auto inner = [](float v){return .394f+.057f*v;};
    auto outer = [](float v){return .832f+.031f*v;};
    auto socket = [&](float u,float v,float depth) {
        V3 p = crown(lerp(inner(v),outer(v),u),v);
        p.x += depth;
        return p;
    };
    skin(g,paint,23,6,[&](float u,float v){return crown(inner(v)*u,v);});
    skin(g,paint,8,6,[&](float u,float v) {
        V3 edge = flank(nose,lerp(.413f,edgeZ(nose),v));
        V3 p = crown(lerp(outer(v),edgeY(nose),u),v);
        return lerp(p,edge,u*u*u*u);
    });
    for (float side : {0.f,1.f}) {
        skin(g,paint,20,1,[&](float u,float v) {
            return socket(u,lerp(side,1-side,.072f*v),.005f*v);
        },side!=0);
        skin(g,titanium,20,1,[&](float u,float v) {
            return socket(u,lerp(side,1-side,.072f+.042f*v),.005f-.017f*v);
        },side!=0);
        skin(g,graphite,6,1,[&](float u,float v) {
            return socket(side,lerp(.072f+.042f*v,.928f-.042f*v,u),.005f-.017f*v);
        },side==0);
        skin(g,carbon,6,1,[&](float u,float v) {
            return socket(side,lerp(.072f,.928f,u),.005f*v);
        },side!=0);
    }
    skin(g,recess,20,5,[&](float u,float v){return socket(u,.114f+.772f*v,-.012f);});
    // A slim light pipe sits under the upper rim. The tapered ends
    // carry the contour of the fender past the projector reflectors.
    auto eyebrow = [&](Mat m,float h0,float d0,float h1,float d1) {
        skin(g,m,24,1,[&](float u,float v) {
            float width = .38f+.62f*std::sin(Pi*u);
            return socket(.018f+.964f*u,.877f+lerp(h0,h1,v)*width,lerp(d0,d1,v));
        });
    };
    eyebrow(graphite,-.071f,-.01f,-.062f,.009f);
    eyebrow(lit(0x87cdff,2.5f),-.062f,.009f,-.032f,.013f);
    eyebrow(lit(0xd9f5ff,5),-.032f,.013f,.031f,.013f);
    eyebrow(titanium,.031f,.013f,.045f,.003f);
    for (int i=0; i<3; ++i) {
        float s = .185f+.32f*i;
        auto projector = [&](float u,float v,float d) {
            float inset = .052f*(1-std::sin(Pi*v));
            float width = lerp(.268f,.121f,d)-inset;
            return socket(s+width*(u-.5f),.156f+.617f*v,-.012f+.024f*d);
        };
        for (float side : {0.f,1.f}) {
            skin(g,steel(0x708491,.17f),6,1,[&](float v,float d) {
                return projector(side,v,.71f*d);
            },side==0);
            skin(g,carbon,6,1,[&](float v,float d) {
                return projector(side,v,.71f+.29f*d);
            },side==0);
            skin(g,graphite,1,1,[&](float u,float d){return projector(u,side,d);},side!=0);
        }
        skin(g,lit(0xe4faff,5.5f),4,6,[&](float u,float v){
            V3 p = projector(u,v,1);
            p.x += .005f*std::sin(Pi*u)*std::sin(Pi*v);
            return p;
        });
    }
}

void prow(Geo g, Mat paint) {
    headlights(g,paint);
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
    auto splitter = [&](Mat finish,float start,float end) {
        skin(g,finish,22,1,[&](float u,float v) {
            float t = lerp(start,end,v);
            return V3{2.38f-.327f*u*u-.014f*t,.944f*u,.138f+.013f*u-.035f*t};
        },true);
    };
    splitter(bronze,0,.18f);
    splitter(graphite,.18f,1);
    // Roll the corner of the splitter up into a dive plane. Its root
    // follows the inlet jamb, clear of the steering pocket behind it.
    auto plane = [](float u,float v) {
        V3 root = mouth(true,1,.04f+.575f*u);
        float reach = .102f*std::sin(.78f*Pi*u)+.047f;
        return root+V3{(.075f-.115f*u)*v,reach*v,.041f*v*v*u};
    };
    for (float side : {0.f,1.f}) {
        skin(g,carbon,14,5,[&](float u,float v) {
            return plane(u,v)-Up*(.014f*side);
        },side==0);
        skin(g,graphite,5,1,[&](float v,float h) {
            return plane(side,v)-Up*(.014f*h);
        },side==0);
    }
    skin(g,bronze,14,1,[&](float u,float h) {
        return plane(u,1)-Up*(.014f*h);
    },true);
    // The cast nose badge folds two fins around a narrow keel.
    V3 root{2.292f,0,.271f}, peak{2.302f,.022f,.302f}, rim{2.282f,.091f,.332f};
    g.tri(root,rim,peak,bronze);
    g.tri(root,peak,{2.284f,0,.319f},titanium);
    g.tri(peak,rim,{2.278f,.06f,.331f},graphite);
}

void tailLamp(Geo g,V2 a,V2 b,float width,Mat lens,int cells,Mat reflector) {
    V2 n = right(unit(b-a));
    auto rim = [&](float u,float v,float x,float surround) {
        V2 p = lerp(a,b,u)+n*((v-.5f)*(width+surround));
        return V3{x,p.x,p.y};
    };
    skin(g,lens,1,1,[&](float u,float v){return rim(u,v,-2.176f,0);},true);
    for (float side : {0.f,1.f}) {
        // Press each reflector into the bevel behind the flat lens.
        for (int i=0; i<cells; ++i) {
            const float u = (i+side)/cells, v = (i+1-side)/cells;
            const V3 p = rim(u,side,-2.176f,0), q = rim(v,side,-2.176f,0);
            const V3 r = rim(v,side,-2.17f,.024f), s = rim(u,side,-2.17f,.024f);
            const V3 cup = rim(lerp(u,v,.36f),side,-2.168f,.011f);
            g.tri(p,q,cup,reflector);
            g.tri(q,r,cup,graphite);
            g.tri(r,s,cup,titanium);
            g.tri(s,p,cup,reflector);
        }
        skin(g,carbon,1,1,[&](float u,float v){
            return rim(u,side,lerp(-2.17f,-2.159f,v),.024f);
        },side!=0);
        skin(g,recess,1,2,[&](float u,float v){
            float x = v<=.5f ? lerp(-2.176f,-2.17f,2*v) : lerp(-2.17f,-2.159f,2*v-1);
            return rim(side,u,x,.024f*sat(2*v));
        },side==0);
    }
}

void exhaust(Geo g) {
    auto exit = [](float u,float depth,float r) {
        float a = Pi*(u-.5f);
        return V3{tail+depth,.157f*r*std::cos(a),.566f+.092f*r*std::sin(a)};
    };
    // Form the heat shield directly from the pylon. Taper the opening to
    // leave a constant gap under the brake light and above the plate.
    auto shield = [&](float u,float t) {
        float z = .255f+.455f*sat((u-.25f)*2);
        V3 p = mouth(false,0,(z-.255f)/.455f);
        p.y *= sat(4*std::min(u,1-u));
        return lerp(p,exit(u,-.012f,1.39f),t);
    };
    skin(g,carbon,32,3,shield,true);
    auto band = [&](Mat finish,float depthA,float rA,float depthB,float rB) {
        skin(g,finish,32,1,[&](float u,float v) {
            return exit(u,lerp(depthA,depthB,v),lerp(rA,rB,v));
        },true);
    };
    band(titanium,-.012f,1.39f,-.019f,1.35f);
    band(graphite,-.019f,1.35f,-.015f,1.27f);
    band(recess,-.015f,1.27f,-.022f,1.21f);
    for (int i=0; i<8; ++i) {
        V3 p = exit((i+.5f)/8,-.018f,1.31f);
        g.cone(p+V3{.003f,0,0},p-V3{.004f,0,0},.005f,.004f,titanium,6);
    }
    band(steel(0x765b50),-.022f,1.21f,-.042f,1.18f);
    skin(g,bronze,32,4,[&](float u,float v) {
        return exit(u,-.042f-.008f*std::sin(Pi*v),1.18f-.115f*v);
    },true);
    band(titanium,-.042f,1.065f,-.038f,1);
    band(steel(0x514557,.38f),-.038f,1,-.011f,.973f);
    band(steel(0x322f33,.55f),-.011f,.973f,.161f,.816f);
    // Fold each scallop into the inner liner at both ends.
    for (int i=0; i<16; ++i) {
        skin(g,steel(0x897872,.39f),2,3,[&](float u,float v){
            float r = lerp(.979f,.917f,v)-.069f*std::sin(Pi*v);
            return exit((i+.11f+.72f*u)/16,-.01f+.074f*v,r);
        },true);
    }
    // Two rolled titanium tips, each with a recessed inner sleeve and a
    // slash cut to expose the lower half of the heat-stained throat.
    auto pipe = [](float u,float r,float depth) {
        float z = .056f*r*std::sin(Tau*u);
        return V3{tail+depth-.27f*z,.064f+.057f*r*std::cos(Tau*u),.566f+z};
    };
    auto collar = [&](Mat m,float d0,float r0,float d1,float r1) {
        skin(g,m,28,1,[&](float u,float v) {
            return pipe(u,lerp(r0,r1,v),lerp(d0,d1,v));
        },true);
    };
    collar(graphite,.18f,.85f,.026f,1);
    collar(steel(0x685161),.026f,1,.003f,1.035f);
    collar(titanium,.003f,1.035f,-.002f,.985f);
    collar(steel(0x9e7b52),-.002f,.985f,0,.891f);
    collar(steel(0x50617b),0,.891f,.014f,.851f);
    collar(recess,.014f,.851f,.039f,.851f);
    collar(graphite,.039f,.851f,.045f,.787f);
    collar(recess,.045f,.787f,.18f,.728f);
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

void tailHeader(Geo g,Mat paint) {
    // A relieved band under the wing. Keep a solid pad for the moving
    // center stop, with the heat slots set back from its mounting plane.
    auto fascia = [](float u,float v,float depth) {
        float y = lerp(.665f,trayEdge,v)*u;
        float base = mouth(false,sat((.665f*u-.316f)/.349f),1).z;
        return V3{tail+depth*smooth(1,.94f,u),y,lerp(base,.82f,v)};
    };
    auto strip = [&](Mat m,float a,float b,float d,float e) {
        skin(g,m,18,1,[&](float u,float v) {
            return fascia(u,lerp(a,b,v),lerp(d,e,v));
        },true);
    };
    strip(graphite,0,.067f,0,-.004f);
    strip(paint,.067f,.18f,-.004f,-.004f);
    strip(carbon,.18f,.23f,-.004f,0);
    strip(paint,.735f,.925f,0,-.007f);
    strip(paint,.925f,1,-.007f,0);
    auto slot = [&](float u,float v,float depth) {
        // Tuck the upper return under the tray without crossing its rear wall.
        float inset = depth*(1-.66f*smooth(.39f,.67f,v));
        return fascia(lerp(.27f+.038f*(1-v),.931f-.042f*v,u),lerp(.23f,.735f,v),inset);
    };
    for (float side : {0.f,1.f}) {
        skin(g,paint,5,1,[&](float u,float v) {
            return lerp(fascia(side,lerp(.23f,.735f,v),0),slot(side,v,0),u);
        },side==0);
        skin(g,graphite,6,1,[&](float v,float d){return slot(side,v,.026f*d);},side!=0);
        skin(g,carbon,12,1,[&](float u,float d){return slot(u,side,.026f*d);},side==0);
    }
    skin(g,recess,12,6,[&](float u,float v){return slot(u,v,.026f);},true);
    for (int i=0; i<12; ++i) {
        skin(g,graphite,1,6,[&](float u,float v){
            return slot((i+.28f+.115f*u)/12,v,.006f-.002f*u);
        },true);
        skin(g,carbon,1,6,[&](float u,float v){
            return slot((i+.395f+.33f*u)/12,v,.004f+.022f*u);
        },true);
    }
}

// Cantilever each running light over the cooling grille. A dark break
// before the vertical stop keeps the three brake cells individually legible.
void tailArc(Geo g,Mat paint) {
    auto rail = [](float u,float h,float depth) {
        V3 p = bezier({-2.169f,.224f,.627f},{-2.18f,.316f,.725f},
                      {-2.178f,.518f,.64f},{-2.173f,.65f,.725f},u);
        return p+V3{depth,0,h*(.18f+.82f*std::sin(u*1.92f))};
    };
    auto ribbon = [&](Mat m,float bottom,float back,float top,float front) {
        skin(g,m,24,1,[&](float u,float v) {
            return rail(u,lerp(bottom,top,v),lerp(back,front,v));
        },true);
        for (float u : {0.f,1.f}) {
            V3 a = rail(u,bottom,back), b = rail(u,top,front);
            if (u==0) std::swap(a,b);
            g.tri(rail(u,0,.012f),a,b,recess);
        }
    };
    ribbon(carbon,-.025f,.055f,-.023f,.006f);
    ribbon(graphite,-.023f,.006f,-.015f,0);
    ribbon(Mat{0x620b19,.18f,.34f,.57f},-.015f,0,-.009f,-.005f);
    ribbon(lit(0xf20b16,1.7f),-.009f,-.005f,-.003f,-.008f);
    ribbon(lit(0xff3020,3.8f),-.003f,-.008f,.004f,-.008f);
    ribbon(lit(0xf20b16,1.7f),.004f,-.008f,.01f,-.005f);
    ribbon(Mat{0x620b19,.18f,.34f,.57f},.01f,-.005f,.014f,0);
    ribbon(carbon,.014f,0,.019f,.004f);
    ribbon(paint,.019f,.004f,.029f,.023f);
    ribbon(carbon,.029f,.023f,.021f,.055f);
    ribbon(recess,.021f,.055f,-.025f,.055f);
}

void tailPanel(Geo g,Mat paint) {
    exhaust(g);
    tailHeader(g,paint);
    tailArc(g,paint);
    auto corner = [](float s) {return sidePoint(tail,1-.87f*s);};
    auto cheek = [&](float u,float v){
        V3 p = lerp(mouth(false,1,v),corner(v),u);
        p.x -= (.008f+.024f*std::sin(Pi*v))*std::sin(Pi*u);
        p.z += .026f*std::sin(Pi*u)*(1-v)*v;
        return p;
    };
    skin(g,paint,13,4,[&](float u,float v){
        return lerp(cheek(u,1),shoulder(tail,u),v);
    },true);
    skin(g,paint,13,14,cheek,true);
    // A pinched surround follows the two diagonal sockets and rolls
    // around the fender into a body-coloured fence.
    auto cassette = [](float u,float v,float bevel) {
        float waist = .067f+.014f*std::sin(Pi*v);
        float y = .875f-.169f*v+(2*u-1)*(waist+.009f*bevel);
        float z = lerp(.437f,.787f,v)+.013f*(2*v-1)*(bevel-4*(u-.5f)*(u-.5f));
        return V3{-2.167f+.005f*bevel,y,z};
    };
    skin(g,recess,8,14,[&](float u,float v){return cassette(u,v,0);},true);
    auto returnPoint = [&](float u,float v,float d) {
        V3 p = cassette(u,v,1);
        p.x += d*(.07f+.055f*(1-v));
        p.y += .027f*u*std::sin(Pi*d)-.052f*d;
        // Drop the top lip below the airbrake tray before turning inboard.
        p.z -= .036f*smooth(.8f,1,v)*smooth(0,.16f,d);
        return p;
    };
    for (float side : {0.f,1.f}) {
        skin(g,side ? titanium : graphite,14,1,[&](float u,float v) {
            return cassette(side,u,v);
        },side==0);
        skin(g,graphite,8,1,[&](float u,float v){return cassette(u,side,v);},side!=0);
        skin(g,side ? paint : carbon,14,6,[&](float u,float v) {
            return returnPoint(side,u,v);
        },side==0);
        skin(g,carbon,8,6,[&](float u,float v){
            return returnPoint(u,side,v);
        },side!=0);
    }
    // Each bridge narrows towards the collector and kicks up into the
    // lamp housing. Leave the reverse socket on a flat central section.
    auto bridge = [](float u,float v,float depth) {
        float inner = smooth(.43f,0,u), outer = smooth(.69f,1,u);
        float z = .485f-.085f*inner+.07f*outer;
        float h = .035f-.022f*inner-.012f*outer;
        return V3{-2.165f+.038f*inner+.009f*outer+depth,.25f+.546f*u,z+(2*v-1)*h};
    };
    skin(g,carbon,24,1,[&](float u,float v){return bridge(u,v,0);},true);
    for (float side : {0.f,1.f}) {
        auto bead = [&](Mat m,float x0,float z0,float x1,float z1) {
            skin(g,m,24,1,[&](float u,float v) {
                float scale = (.34f+.66f*std::sin(Pi*u))*(side ? .45f : 1.f);
                return bridge(u,side,lerp(x0,x1,v)*scale)+Up*((2*side-1)*lerp(z0,z1,v)*scale);
            },side!=0);
        };
        bead(graphite,0,0,-.009f,.005f);
        bead(paint,-.009f,.005f,-.015f,.017f);
        bead(side ? titanium : paint,-.015f,.017f,-.006f,.026f);
        bead(carbon,-.006f,.026f,.064f,.01f);
    }
    constexpr Mat red = Mat{0x66131a,.21f,.43f};
    tailLamp(g,{.896f,.47f},{.755f,.755f},.034f,lit(0xff2516,1),9,red);
    tailLamp(g,{.826f,.47f},{.685f,.755f},.032f,red,9,red);
    tailLamp(g,{.508f,.485f},{.608f,.485f},.025f,Mat{0x69767b,.17f,.52f},3,graphite);
}

void undertray(Geo g) {
    // Keep the plate plinth flat. Let the outer roof grow in both height
    // and width from the flat floor, with a rolled edge exposed to the chase view.
    auto diffuser = [](float u,float v) {
        float y = .868f*v;
        V3 start = mouth(false,sat((y-.24f)/.628f),0);
        return V3{lerp(start.x,-1.789f,u),y,lerp(start.z,.114f,u*(2-u))};
    };
    auto rim = [&](float v,float extension,float drop) {
        V3 p = diffuser(0,v);
        float swept = smooth(.24f,.54f,p.y)*smooth(.868f,.75f,p.y);
        return p-V3{extension*(1+.84f*swept),0,drop};
    };
    for (float side : {0.f,1.f}) {
        auto across = [=](float v){return (side ? .24f+.628f*v : .24f*v)/.868f;};
        const int spans = side ? 32 : 6;
        skin(g,carbon,10,spans,[&](float u,float v){return diffuser(u,across(v));},true);
        auto lip = [&](Mat m,float x0,float z0,float x1,float z1) {
            skin(g,m,1,spans,[&](float u,float v) {
                return rim(across(v),lerp(x0,x1,u),lerp(z0,z1,u));
            },true);
        };
        lip(graphite,0,0,.032f,.004f);
        lip(bronze,.032f,.004f,.039f,.011f);
        lip(carbon,.039f,.011f,.035f,.032f);
        lip(graphite,.035f,.032f,.009f,.028f);
        lip(recess,.009f,.028f,0,0);
    }
    // Box the vanes around a tapered core. The outboard pair turn away
    // from the channel as they descend and end in broad floor skids.
    for (float y : {.106f,.236f,.547f,.842f}) {
        const float span = y>.5f ? .022f : .014f;
        auto strake = [&](float u,float v,float w) {
            float across = y+span*w*(1-.66f*u);
            V3 p = diffuser(u,across/.868f);
            float flare = v*(1-u);
            p.x -= flare*(.049f+.042f*y+.021f*std::sin(Pi*v));
            p.z = lerp(p.z,.093f+.018f*u,v);
            p.y += flare*(.018f+.053f*y+.009f*w);
            return p;
        };
        auto leadingEdge = [&](float v,float w) {
            return strake(0,v,.44f*w)-V3{.014f,0,0};
        };
        for (float side : {-1.f,1.f}) {
            skin(g,carbon,10,6,[&](float u,float v){return strake(u,v,side);},side<0);
            skin(g,graphite,6,1,[&](float v,float w) {
                return lerp(strake(0,v,side),leadingEdge(v,side),w);
            },side<0);
        }
        skin(g,steel(0x727f86),6,1,[&](float v,float w) {
            return leadingEdge(v,2*w-1);
        },true);
        g.quad(strake(0,1,-1),leadingEdge(1,-1),leadingEdge(1,1),strake(0,1,1),carbon);
        skin(g,carbon,10,2,[&](float u,float v){return strake(u,1,2*v-1);},true);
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

void vesper(Geo g,const Spec& s,Mesh* hood) {
    Mesh right;
    Geo half{right};
    const Mat paint = lacquer(s.color);
    topsides(half,paint,hood);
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

    mirrorBody(g,right);
}

} // namespace night

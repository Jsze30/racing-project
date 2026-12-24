#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat graphite = steel(0x383643,.39f);
constexpr Mat recess = Mat(0x090a11,.68f);
constexpr Mat satin = steel(0xa4a2b6,.28f);
constexpr Mat bright = steel(0xd7d7e2,.19f);
constexpr Mat copper = steel(0xd99361,.29f);
constexpr Mat visor = glass(0x151f28,0);
constexpr Mat ceramic = Mat(0x161720,.34f,.26f);
constexpr float finBack = -2.134f, finFront = -1.476f;
constexpr float inboard = .626f, outboard = .904f, belt = .448f;
constexpr float nose = 2.400f, stern = -2.360f;

// Parameter order is longitudinal, then out over the shoulder and down the flank.
// Evaluate tangents on the actual skin, including the swept ends of the car.
template<class Skin>
void skin(Geo g, int rows, int cols, Mat finish, Skin point, bool reverse = false) {
    const auto stride = static_cast<std::uint32_t>(cols + 1);
    for (int i = 0; i <= rows; ++i) {
        const float u = float(i)/rows;
        for (int j = 0; j <= cols; ++j) {
            const float v = float(j)/cols;
            const V3 p = point(u,v);
            const V3 du = point(sat(u+.002f),v) - point(sat(u-.002f),v);
            const V3 dv = point(u,sat(v+.002f)) - point(u,sat(v-.002f));
            V3 n = reverse ? cross(dv,du) : cross(du,dv);
            if (p.y == 0 && std::abs(n.y) < .1f*len(n)) n.y = 0;
            const auto d = g.vertex(p,n,{u,v},finish);
            if (!i || !j) continue;
            const auto a = d-stride-1, b = d-1, c = d-stride;
            g.face(a,reverse ? c : b,d);
            g.face(a,d,reverse ? b : c);
        }
    }
}

// Monotone cubic Hermite sections. A stationary tangent at a local extremum
// keeps the roof and wheel crowns within the authored profile.
template<std::size_t N>
float profile(float x, const V2 (&keys)[N]) {
    auto slope = [&](int i) {
        V2 delta = keys[i+1]-keys[i];
        return delta.y/delta.x;
    };
    auto tangent = [&](int i) {
        if (i == 0) return slope(0);
        if (i == int(N)-1) return slope(i-1);
        float a = slope(i-1), b = slope(i);
        return a*b <= 0 ? 0.f : 2*a*b/(a+b);
    };
    int k = 0;
    while (k+2 < int(N) && keys[k+1].x < x) ++k;
    const float span = keys[k+1].x-keys[k].x;
    const float t = sat((x-keys[k].x)/span);
    return lerp(keys[k].y,keys[k+1].y,t*t*(3-2*t))
        + span*t*(1-t)*((1-t)*tangent(k)-t*tangent(k+1));
}

float rail(float x) {
    constexpr V2 keys[] = {{stern,.838f},{-2.303f,.852f},{finBack,.844f},{finFront,.844f},
        {-1.01f,.841f},{-.28f,.795f},{.48f,.791f},{.93f,.838f},
        {1.42f,.894f},{1.68f,.872f},{1.94f,.782f},{2.29f,.677f},{nose,.632f}};
    return profile(x,keys);
}

float spanAt(float x) {
    constexpr V2 keys[] = {{stern,.990f},{-2.f,1.002f},{-1.85f,1.015f},
        {-1.03f,1.015f},{-.26f,.966f},{.51f,.965f},{1.02f,1.014f},
        {1.46f,1.020f},{1.85f,1.014f},{1.96f,.990f},{nose,.990f}};
    return profile(x,keys);
}

// Sweep the corners back 240 mm while keeping the stabilizer sockets square.
float sweep(float x, float y) {
    if (x > 1.92f) {
        const float t = sat((y-.53f)/.46f);
        return x - .240f*t*(.55f+.45f*t)*sat((x-1.92f)/(nose-1.92f));
    }
    if (x < -1.92f) {
        const float t = sat((y-.650f)/.340f);
        const float r = sat((x-finBack)/(stern-finBack));
        const float corner = sat((y-outboard)/(.990f-outboard));
        return x + .240f*t*(.55f+.45f*t)*lerp(r,sat((x+1.92f)/(stern+1.92f)),corner);
    }
    return x;
}

V3 deckPoint(float x,float y) {
    const float t = y/inboard;
    const float dip = .018f*smooth(-1.476f,-.5f,x) + .135f*smooth(.53f,1.5f,x)
                    - .110f*smooth(1.60f,nose,x);
    // Carry the high fender inward over the full width of the steered tire.
    const float crown = smooth(.87f,1.22f,x)*smooth(2.20f,1.70f,x)*smooth(.25f,.522f,y);
    const float wake = .022f*smooth(finBack,-2.31f,x)*(1-t*t);
    return {sweep(x,y),y,rail(x)-lerp(dip,.014f,crown) + .018f*(1-t*t)+wake};
}

V3 railPoint(float x,float t) {
    const float y = lerp(inboard,outboard,t);
    const float crown = .015f*smooth(finFront,-.94f,x)*smooth(nose,2.f,x);
    const float z = lerp(deckPoint(x,inboard).z,rail(x),smooth(0,.84f,t))
                  + crown*4*t*(1-t);
    return {sweep(x,y),y,z};
}

void stabilizerBay(Geo g) {
    constexpr V3 rim[] = {{finBack,inboard,.844f},{finFront,inboard,.844f},
                          {finFront,outboard,.844f},{finBack,outboard,.844f}};
    constexpr V3 drop{0,0,.045f};
    g.quad(rim[0]-drop,rim[1]-drop,rim[2]-drop,rim[3]-drop,recess);
    for (int i=0;i<4;++i) {
        const V3 a=rim[i], b=rim[(i+1)%4];
        g.quad(a,b,b-drop,a-drop,graphite);
    }
}

// The glass bends gently across the crown, then breaks over a pair of
// longitudinal roof spars. The windscreen wraps back at the A pillars.
V3 canopyPoint(float x,float v) {
    constexpr V2 roof[] = {{finFront,.844f},{-1.34f,.885f},{-.71f,1.140f},
        {-.46f,1.181f},{-.12f,1.19f},{.20f,1.178f},{.36f,1.145f},
        {.92f,.884f},{1.22f,.737f}};
    const float rise = smooth(finFront,-.86f,x)*smooth(1.22f,.42f,x);
    const float shoulder = inboard-.042f-.132f*rise;
    const float y = v <= .75f ? shoulder*v/.75f : lerp(shoulder,inboard,(v-.75f)*4);
    const float px = x - .21f*smooth(-.06f,.85f,x)*smooth(1.22f,.73f,x)*v*v
                       + .17f*smooth(-.43f,-1.12f,x)*smooth(finFront,-1.16f,x)*v*v;
    const float edge = smooth(finFront,-1.35f,x)*smooth(1.22f,1.11f,x);
    const float height = profile(x,roof);
    const float z = v <= .75f ? height - .038f*(v/.75f)*(v/.75f)
                              : lerp(height-.038f,deckPoint(px,inboard).z,(v-.75f)*4);
    return {px,y,lerp(deckPoint(px,y).z,z,edge)};
}

void canopy(Geo g,Mat paint) {
    auto section = [&](float a,float b,int rows,Mat roof,Mat side) {
        // Split the normals at each bevel. The glass returns to the gasket
        // at the ends of each pane, including the swept front corners.
        auto strip = [&](float lo,float hi,int cols,Mat m,V3 start={},V3 finish={}) {
            skin(g,rows,cols,m,[&](float u,float v) {
                const float x = lerp(a,b,u), w = lerp(lo,hi,v);
                const auto paneDepth = [&](float back,float front) {
                    return smooth(back,back+.040f,x)*smooth(front,front-.040f,x);
                };
                const float seal = lo>=.75f
                    ? (paneDepth(-.568f,.385f)+paneDepth(.426f,1.157f))*smooth(1.157f,.94f,x)
                    : (paneDepth(-1.405f,-.68f)+paneDepth(-.568f,.203f)+paneDepth(.253f,1.157f));
                return canopyPoint(x,w)+lerp(start,finish,v)*seal;
            });
        };
        const V3 pane{0,side.surface==Surface::Glass ? -.008f : 0.f,0};
        const V3 crown=Up*(roof.surface==Surface::Glass ? -.004f : 0.f);
        strip(0,.695f,12,roof,{},crown);
        strip(.695f,.710f,1,ceramic,crown,{});
        strip(.710f,.740f,1,paint);
        strip(.740f,.750f,1,bright);
        strip(.750f,.767f,1,graphite);
        strip(.767f,.779f,1,ceramic,{},pane);
        strip(.779f,.957f,5,side,pane,pane);
        strip(.957f,.970f,1,recess,pane,{});
        strip(.970f,.983f,1,satin);
        strip(.983f,1,1,ceramic);
    };
    section(finFront,-1.405f,4,ceramic,paint);
    section(-1.405f,-.68f,19,visor,paint);
    section(-.68f,-.568f,4,paint,graphite);
    section(-.568f,.203f,17,glass(0x141b2a),visor);
    section(.203f,.253f,2,graphite,visor);
    section(.253f,.385f,4,visor,visor);
    section(.385f,.426f,2,visor,graphite);
    section(.426f,1.157f,18,visor,visor);
    section(1.157f,1.22f,3,ceramic,ceramic);
}

// Recess the intake grates in the removable cover between the two fins.
void motorDeck(Geo g,Mat paint) {
    auto patch = [&](float a,float b,float y0,float y1,int rows,int cols,Mat m,float depth=0) {
        skin(g,rows,cols,m,[&](float u,float v) {
            V3 p=deckPoint(lerp(a,b,u),lerp(y0,y1,v));
            p.z -= depth;
            return p;
        });
    };
    patch(stern,-2.12f,0,inboard,6,16,paint);
    patch(-1.61f,finFront,0,inboard,4,16,paint);
    patch(-2.12f,-1.61f,0,.129f,12,4,paint);
    patch(-2.12f,-1.61f,.511f,inboard,12,4,paint);
    for (float x : {-2.12f,-1.61f}) {
        const bool back=x < -2.f;
        skin(g,1,10,graphite,[&](float u,float v) {
            const float t=back ? u : 1-u;
            const float y=lerp(.129f+.013f*t,.511f-.013f*t,v);
            return deckPoint(x+(back ? .020f : -.020f)*t,y)-Up*(.013f*t);
        });
    }
    for (bool outer : {false,true}) {
        skin(g,12,1,satin,[&](float u,float v) {
            const float t=outer ? 1-v : v;
            const float x=lerp(-2.12f+.020f*t,-1.61f-.020f*t,u);
            return deckPoint(x,outer ? .511f-.013f*t : .129f+.013f*t)-Up*(.013f*t);
        });
    }
    patch(-2.10f,-1.63f,.142f,.498f,1,10,recess,.013f);
    for (int i=0;i<8;++i) {
        const float x=-2.093f+.0575f*i;
        // Fold each blade beneath the rim at its ends, with a bright
        // machined shoulder facing the chase camera.
        auto blade = [&](float start,float end,float low,float high,Mat m) {
            skin(g,1,10,m,[&](float u,float v) {
                const float y=lerp(.142f,.498f,v);
                const float lift=smooth(0,.18f,v)*smooth(1,.82f,v)*lerp(low,high,u);
                return deckPoint(x+lerp(start,end,u),y)+Up*(lift-.013f);
            });
        };
        blade(0,.008f,0,.014f,graphite);
        blade(.008f,.014f,.014f,.015f,i==0 ? copper : satin);
        blade(.014f,.049f,.015f,0,ceramic);
    }
}

void upperShell(Geo g,Mat paint) {
    stabilizerBay(g);
    canopy(g,paint);
    auto deck = [&](float a,float b,int rows) {
        skin(g,rows,16,paint,[&](float u,float v) {
            return deckPoint(lerp(a,b,u),inboard*v);
        });
    };
    motorDeck(g,paint);
    deck(1.22f,nose,30);
    auto shoulder = [&](float a,float b,int rows) {
        skin(g,rows,10,paint,[&](float u,float v) {
            return railPoint(lerp(a,b,u),v);
        });
    };
    shoulder(stern,finBack,6);
    shoulder(finFront,-.8325f,14);
    shoulder(-.8255f,.8455f,37);
    shoulder(.8525f,nose,34);
}

// A short rolled edge catches a continuous highlight above the flat door.
V3 flank(float x,float z,float v) {
    const float width = spanAt(x);
    const float turn = sat(v/.36f);
    const float drop = sat((v-.36f)/.64f);
    const float waist = smooth(-1.03f,-.51f,x)*smooth(1.02f,.47f,x);
    const float y = lerp(outboard,width-.009f,turn*(2-turn)) + drop*(.016f-.007f*drop)
                  - waist*.077f*drop*drop*drop;
    const float roll = .030f - .009f*smooth(-1.96f,-1.76f,x)*smooth(-.94f,-1.12f,x);
    const float h = rail(x) - roll*turn*turn;
    return {sweep(x,y),y,lerp(h,z,drop)};
}

void flankPanel(Geo g,float left,float right,int rows,Mat paint) {
    skin(g,rows,12,paint,[&](float u,float v) {
        return flank(lerp(left,right,u),belt,v);
    });
}

void doorGap(Geo g,float x,Mat paint) {
    constexpr float offsets[] = {-.0035f,-.0015f,.0015f,.0035f};
    for (int i=0;i<3;++i) {
        skin(g,1,10,i==1 ? recess : paint,[&](float u,float v) {
            const float d = lerp(offsets[i],offsets[i+1],u);
            const float cut = .004f*sat((.0035f-std::abs(d))/.002f);
            return railPoint(x+d,v)-Up*(cut*smooth(0,.1f,v));
        });
        skin(g,1,12,i==1 ? recess : paint,[&](float u,float v) {
            const float d = lerp(offsets[i],offsets[i+1],u);
            const float cut = .004f*sat((.0035f-std::abs(d))/.002f);
            V3 p=flank(x+d,belt,v);
            p.y -= cut*smooth(0,.35f,v);
            p.z -= cut*smooth(.54f,0,v);
            return p;
        });
    }
}

void doorPull(Geo g) {
    // Follow the door crown with a low-profile capacitive release. Fold
    // the lower edge under the finger ledge, back into the painted skin.
    auto point = [&](float u,float v,float height) {
        const float x=lerp(-.736f,-.522f,u)+.019f*v;
        const float taper=smooth(0,.17f,u)*smooth(1,.83f,u);
        V3 p=flank(x,belt,.558f+(.040f+.047f*taper)*(v-.5f));
        p.y+=lerp(-.0015f,height,taper);
        return p;
    };
    auto bevel = [&](float a,float h0,float b,float h1,Mat m) {
        skin(g,12,1,m,[&](float u,float v) {
            return point(u,lerp(a,b,v),lerp(h0,h1,v));
        });
    };
    bevel(0,-.0015f,.15f,.005f,graphite);
    bevel(.15f,.005f,.31f,.008f,bright);
    bevel(.31f,.008f,.57f,.008f,satin);
    bevel(.57f,.008f,.71f,.002f,ceramic);
    bevel(.71f,.002f,.88f,.002f,recess);
    bevel(.88f,.002f,1,-.0015f,graphite);
}

// Rear-facing cameras sit on swept pylons above the doors. Their outer
// faces remain inside the fenders even at the widest point of the housing.
void wingCamera(Geo g,Mat paint) {
    auto mount = [&](float u,float v,float w) {
        V3 foot=railPoint(lerp(.529f,.673f,u),lerp(.562f,.727f,v));
        V3 top{lerp(.506f,.592f,u),lerp(.904f,.939f,v),.911f};
        return lerp(foot-Up*.002f,top,w);
    };
    for (float s : {0.f,1.f}) {
        skin(g,5,1,s==0 ? graphite : satin,[&](float u,float v) {
            return mount(u,s,v);
        },s==1);
        skin(g,3,1,graphite,[&](float u,float v) {
            return mount(s,u,v);
        },s==0);
    }
    auto pod = [&](float x,float y,float z,float span,float height) {
        return std::array<V3,6>{{{x,y-span,z},{x,y-.71f*span,z-height},
            {x,y+.81f*span,z-height},{x,y+span,z},{x,y+.57f*span,z+height},
            {x,y-.63f*span,z+height}}};
    };
    auto rim=pod(.447f,.949f,.923f,.051f,.021f);
    g.quad(rim[0],rim[5],rim[4],rim[3],ceramic);
    g.quad(rim[0],rim[3],rim[2],rim[1],ceramic);
    auto band = [&](const auto& next,Mat top,Mat bottom) {
        for (int i=0;i<6;++i) {
            const int j=(i+1)%6;
            g.quad(rim[i],rim[j],next[j],next[i],i>=3 ? top : bottom);
        }
        rim=next;
    };
    band(pod(.454f,.949f,.923f,.057f,.026f),bright,graphite);
    band(pod(.533f,.938f,.925f,.069f,.030f),paint,ceramic);
    band(pod(.633f,.907f,.923f,.048f,.022f),paint,graphite);
    band(pod(.681f,.890f,.917f,.018f,.009f),satin,ceramic);
    g.quad(rim[0],rim[1],rim[2],rim[3],graphite);
    g.quad(rim[0],rim[3],rim[4],rim[5],satin);
    g.cone({.447f,.964f,.923f},{.440f,.964f,.923f},.019f,.016f,satin,16,false);
    g.cone({.440f,.964f,.923f},{.438f,.964f,.923f},.016f,.012f,graphite,16,false);
    g.cone({.438f,.964f,.923f},{.435f,.964f,.923f},.012f,0,glass(0x416381),16,false);
}

V3 floorEdge(float x,float v) {
    const float waist = smooth(-1.03f,-.51f,x)*smooth(1.02f,.47f,x);
    const float width = spanAt(x);
    constexpr V2 lip[] = {{0,0},{.14f,.006f},{.49f,.006f},{.65f,.004f},
                         {.76f,.001f},{.86f,.002f},{1,.034f}};
    constexpr V2 hollow[] = {{0,.077f},{.10f,.141f},{.29f,.167f},{.48f,.138f},
                            {.64f,.038f},{.74f,0},{.87f,.004f},{1,.032f}};
    const float y = width-profile(v,lip)-waist*profile(v,hollow);
    return {sweep(x,y),y,lerp(belt,.124f,v)};
}

void skirt(Geo g,float a,float b,int rows,Mat paint,bool outlet=false) {
    auto ribbon = [&](float lo,float hi,int cols,Mat m) {
        skin(g,rows,cols,m,[&](float u,float v) {
            return floorEdge(lerp(a,b,u),lerp(lo,hi,v));
        });
    };
    ribbon(0,.067f,2,paint);
    if (!outlet) ribbon(.067f,.625f,6,graphite);
    ribbon(.625f,.74f,2,paint);
    ribbon(.74f,.865f,2,paint);
    ribbon(.865f,.891f,1,satin);
    ribbon(.891f,1,2,ceramic);
}

// The ellipse starts at the top of a straight-sided opening. It is wide
// enough for the tread corners at lock and high enough for full bump.
void wheelOpening(Geo g,float axle,float radius,bool front,Mat paint) {
    const float half = radius+(front?.063f:.053f);
    const float rise = radius+(front?.044f:.007f);
    const float tub = front?.490f:.660f;
    auto arch = [&](float t,float v) {
        const float angle = Pi*t;
        return flank(axle-half*std::cos(angle),belt+rise*std::sin(angle),v);
    };
    skin(g,44,12,paint,arch);
    auto lining = [&](float t,float v) {
        auto p = arch(t,1);
        p.y = lerp(p.y,tub,v);
        // The outer lip stays flush with the fairing, while the inside of
        // the rear liner steps below the tray at the forward hinge.
        if (!front) p.z -= .010f*smooth(.970f,.904f,p.y)*smooth(-1.38f,finFront,p.x)
                          *smooth(.74f,.80f,p.z);
        return p;
    };
    skin(g,44,1,graphite,[&](float u,float v){return lining(u,.075f*v);});
    skin(g,44,front ? 1 : 5,recess,[&](float u,float v){
        return lining(u,lerp(.075f,1.f,v));
    });
    skin(g,44,1,recess,[&](float u,float v){
        V3 p = lining(u,1);
        p.z = lerp(p.z,.124f,v);
        return p;
    });
    for (float x : {axle-half,axle+half}) {
        skin(g,14,1,recess,[&](float u,float v) {
            V3 p = floorEdge(x,u);
            p.y = lerp(p.y,tub,v);
            return p;
        },x<axle);
    }
}

// A removable wheel spat floats over the upper sidewall. The diagonal lower
// edge leaves a crescent of the rotor and the vanes visible at ride height.
void spat(Geo g,float axle,float radius,Mat paint) {
    const float half = radius+.053f;
    auto edge = [&](float u,float v) {
        const float a = Pi*u;
        const float x = -half*std::cos(a);
        const float top = belt + (radius+.007f)*std::sin(a);
        const float bottom = .292f - .066f*x + .036f*std::cos(2*a);
        const float inset = .006f + .010f*v;
        return V3{axle+x*(1-inset/half),1.013f+.007f*std::sin(a)*4*v*(1-v),
                  lerp(top-.006f,bottom,v)};
    };
    skin(g,40,8,paint,edge);
    // The narrow lower deflector sits proud of a dark cut in the spat.
    // Its two swept tips are clamped onto the flange, clear of the tire.
    auto flute = [&](float u,float v) {
        const float width=smooth(0,.18f,u)*smooth(1,.78f,u);
        const float t=lerp(.11f,.89f,u);
        const float h=.028f+(.009f+.048f*width)*v;
        V3 p=edge(t,1-h/(edge(t,0).z-edge(t,1).z));
        p.y += .001f;
        return p;
    };
    skin(g,32,2,graphite,flute,true);
    for (int i=0;i<2;++i) {
        skin(g,32,2,i==0 ? satin : ceramic,[&](float u,float v) {
            V3 p=flute(u,.04f+.41f*i+.21f*v);
            p.y+=.003f*std::sin(Pi*u);
            return p;
        },true);
    }
    for (float v : {0.f,1.f}) {
        skin(g,40,1,graphite,[&](float u,float w) {
            V3 p=edge(u,v);
            p.y -= .005f*w;
            return p;
        },v==0);
    }
    for (float u : {0.f,1.f}) {
        skin(g,8,1,graphite,[&](float v,float w) {
            V3 p=edge(u,v);
            p.y -= .005f*w;
            return p;
        },u==1);
    }
    skin(g,38,1,satin,[&](float u,float v) {
        V3 p=edge(lerp(.095f,.905f,u),1);
        p.z += .007f*v+.006f;
        p.y += .0017f;
        return p;
    },true);
    for (float u : {.14f,.86f}) {
        const V3 p=edge(u,.17f);
        g.tube(p,p+V3{0,.002f,0},.009f,graphite,12);
        g.tube(p+V3{0,.002f,0},p+V3{0,.003f,0},.004f,satin,6);
    }
}

// The diffuser is the trailing part of the floor. Its throat begins clear
// of the rear wheel liners and rises into the lower edge of the bumper.
float floorHeight(float x,float y) {
    return .124f+.089f*smooth(-1.884f,stern,x)*smooth(.826f,.480f,y);
}

void diffuser(Geo g) {
    for (float y : {.134f,.414f,.649f}) {
        auto edge = [&](float u,float v,float w) {
            const float x=lerp(stern+.008f+.036f*v,-1.92f,u);
            const float spread=(.040f+.06f*y)*(1-u);
            const float lateral=y+spread+lerp(.014f,.005f,v)*w;
            const float top=floorHeight(x,lateral)+.002f;
            return V3{sweep(x,lateral),lateral,lerp(top,.118f,v)};
        };
        for (float side : {0.f,1.f}) {
            skin(g,10,1,graphite,[&](float u,float v){return edge(u,v,side);},side==0);
        }
        skin(g,10,1,ceramic,[&](float u,float v){return edge(u,1,v);},true);
        skin(g,1,1,satin,[&](float u,float v){return edge(0,u,v);},true);
        skin(g,1,1,graphite,[&](float u,float v){return edge(1,u,v);});
    }
}

void lowerShell(Geo g,const Spec& s,Mat paint) {
    const float axle = s.wheelbase*.5f;
    const float r = s.rearRadius+.053f, f = s.frontRadius+.063f;
    wheelOpening(g,-axle,s.rearRadius,false,paint);
    wheelOpening(g,axle,s.frontRadius,true,paint);
    spat(g,-axle,s.rearRadius,paint);
    flankPanel(g,stern,-axle-r,16,paint);
    flankPanel(g,-axle+r,-.8325f,6,paint);
    doorGap(g,-.829f,paint);
    flankPanel(g,-.8255f,.8455f,38,paint);
    doorGap(g,.849f,paint);
    doorPull(g);
    wingCamera(g,paint);
    flankPanel(g,.8525f,axle-f,6,paint);
    flankPanel(g,axle+f,nose,18,paint);
    skirt(g,stern,-axle-r,16,paint);
    skirt(g,-axle+r,axle-f,46,paint);
    skirt(g,axle+f,1.965f,6,paint);
    skirt(g,1.965f,2.258f,8,paint,true);
    skirt(g,2.258f,nose,5,paint);
    auto tray = [&](float a,float b,int rows,float limit) {
        skin(g,rows,12,ceramic,[&](float u,float v) {
            float x=lerp(a,b,u);
            float y=(limit>0 ? limit : floorEdge(x,1).y)*v;
            return V3{sweep(x,y),y,floorHeight(x,y)};
        },true);
    };
    tray(stern,-axle-r,12,0);
    tray(-axle-r,-axle+r,1,.660f);
    tray(-axle+r,axle-f,24,0);
    tray(axle-f,axle+f,1,.490f);
    tray(axle+f,nose,12,0);
    diffuser(g);

    // Coolant supply and return inside the deeply undercut battery sill.
    for (float h : {.321f,.357f}) {
        V3 last{};
        for (int i=0;i<=20;++i) {
            V3 p = floorEdge(lerp(-.89f,.87f,i/20.f),(belt-h)/.324f);
            p.y += .011f;
            if (i) g.tube(last,p,.008f,copper,8,false);
            if (i%5==0) {
                g.tube(p-V3{.016f,0,0},p+V3{.016f,0,0},.012f,ceramic,8);
                g.box(p-V3{0,.013f,0},{.019f,.025f,.025f},graphite);
            }
            last=p;
        }
    }
}

constexpr float ductLow = belt-.324f*.625f, ductHigh = belt-.324f*.067f;
constexpr float brow = .573f, tailLip = .785f;

V3 endPoint(float x,float y,float z) {
    return {sweep(x,y),y,z};
}

float fasciaWidth(float x,float z) {
    if (z<=belt) return floorEdge(x,(belt-z)/.324f).y;
    return flank(x,belt,.36f+.64f*(rail(x)-.030f-z)/(rail(x)-.030f-belt)).y;
}

void endPanel(Geo g,float x,float a,float b,float lo,float hi,Mat m) {
    skin(g,12,3,m,[&](float u,float v) {
        const float z = lerp(lo,hi,v);
        return endPoint(x,lerp(a,b>0 ? b : fasciaWidth(x,z),u),z);
    },x<0);
}

// A folded skid plate wraps around the outer duct. Cut a shadow line
// between its polished edge and the painted bumper above it.
void valance(Geo g,float x,Mat paint) {
    const bool rear=x<0;
    auto point = [&](float u,float t,float inset) {
        const float z=lerp(.124f,ductLow,t);
        const float y=fasciaWidth(x,z)*u;
        const float h=lerp(floorHeight(x,y),ductLow,t);
        const float depth=inset*smooth(.948f,.715f,y)*(rear ? .52f : -1.f);
        return endPoint(x,y,h)+V3{depth,0,0};
    };
    auto fold = [&](float a,float b,float depthA,float depthB,Mat m) {
        skin(g,32,1,m,[&](float u,float v) {
            return lerp(point(u,a,depthA),point(u,b,depthB),v);
        },rear);
    };
    fold(0,.24f,0,0,ceramic);
    fold(.24f,.32f,0,.005f,satin);
    fold(.32f,.41f,.005f,.032f,graphite);
    fold(.41f,.86f,.032f,.009f,paint);
    fold(.86f,1,.009f,0,paint);
}

void endRoll(Geo g,float x,Mat paint) {
    const float z = x>0 ? brow : tailLip;
    auto strip = [&](auto point,float a,float b,int rows) {
        skin(g,rows,2,paint,[&](float u,float v) {
            return lerp(endPoint(x,lerp(a,b,u),z),point(u),v);
        },x<0);
    };
    if (x<0) {
        // Roll the deck edge back over a shallow, flat wordmark recess.
        auto lip = [&](float u,float v) {
            const float y=inboard*u;
            const float top=deckPoint(x,y).z;
            const float span=smooth(.45f,.32f,y);
            const float h=lerp(z,top,v);
            const float depth=.005f*span*smooth(z,z+.008f,h)*smooth(top,top-.009f,h);
            return V3{x+depth,y,h};
        };
        constexpr float crease[] = {0,.11f,.88f,1};
        for (int i=0;i<3;++i) {
            skin(g,16,1,i==0 ? graphite : paint,[&](float u,float v) {
                return lip(u,lerp(crease[i],crease[i+1],v));
            },true);
        }
    } else {
        strip([&](float u){return deckPoint(x,inboard*u);},0,inboard,16);
    }
    strip([&](float u){return railPoint(x,u);},inboard,outboard,10);
    strip([&](float u){return flank(x,belt,.36f*u);},outboard,fasciaWidth(x,z),8);
    valance(g,x,paint);
}

// Lined rectangular turning duct, open both at the nose and just ahead of
// the tire. The inside radius is tighter than the outside one.
void airCurtain(Geo g) {
    auto path = [&](float t,float w,float height) {
        const V3 inlet = endPoint(nose,lerp(.656f,.877f,w),height);
        const V3 exit = floorEdge(lerp(1.965f,2.258f,w),(belt-height)/.324f);
        const V3 bend{exit.x,inlet.y,height};
        return lerp(lerp(inlet,bend,t),lerp(bend,exit,t),t);
    };
    for (float w : {0.f,1.f}) {
        skin(g,14,2,graphite,[&](float u,float v){
            return path(u,w,lerp(ductLow,ductHigh,v));
        },w==1);
        skin(g,14,6,ceramic,[&](float u,float v){
            return path(u,v,lerp(ductLow,ductHigh,w));
        },w==0);
    }
    for (float h : {.303f,.366f}) {
        skin(g,14,4,steel(0x535667),[&](float u,float v){
            return path(u,v,h+.012f*std::sin(Pi*u));
        },true);
        skin(g,14,4,graphite,[&](float u,float v){
            return path(u,v,h-.005f+.012f*std::sin(Pi*u));
        });
        for (float t : {0.f,1.f}) {
            skin(g,6,1,satin,[&](float u,float v){
                return path(t,u,h-.005f*v);
            },t==0);
        }
    }
}

// Folded facets form the sealed battery shield. Only the two side ducts
// pass air through the nose.
void lattice(Geo g) {
    auto panel = [](float u,float v,float t) {
        const float y=u*lerp(.596f,.560f,t);
        const float z=lerp(ductLow+.019f*t,ductHigh-.019f*t,v);
        return endPoint(nose,y,z)-V3{.028f*t,0,0};
    };
    auto rim = [&](float start,float end,Mat m) {
        for (float side : {0.f,1.f}) {
            skin(g,20,1,m,[&](float u,float v) {
                return panel(u,side,lerp(start,end,v));
            },side==1);
        }
        skin(g,5,1,m,[&](float u,float v) {
            return panel(1,u,lerp(start,end,v));
        });
    };
    rim(0,.19f,satin);
    rim(.19f,1,graphite);
    for (int row=0;row<5;++row) {
        for (int i=0;i<20;++i) {
            const float u=i*.05f,v=row*.2f;
            const V3 a=panel(u,v,1),b=panel(u+.05f,v,1);
            const V3 c=panel(u+.05f,v+.2f,1),d=panel(u,v+.2f,1);
            const V3 peak=panel(u+.025f,v+(i%2 ? .078f : .122f),1)+V3{.011f,0,0};
            g.tri(a,b,peak,recess);
            g.tri(b,c,peak,ceramic);
            g.tri(c,d,peak,steel(0x515361));
            g.tri(d,a,peak,graphite);
        }
    }
}

// Recess an end opening, including the ceiling, sill and outer return.
// A common plane at the tail keeps both pairs of switched lenses clear.
void aperture(Geo g,float x,float yMax,float lo,float hi,auto depth) {
    auto point = [&](float y,float z,float t) {
        V3 p=endPoint(x,y,z);
        p.x=lerp(p.x,depth(y),t);
        return p;
    };
    skin(g,24,1,recess,[&](float u,float v) {
        return point(yMax*u,lerp(lo,hi,v),1);
    },x<0);
    for (float h : {lo,hi}) {
        skin(g,24,1,graphite,[&](float u,float v) {
            return point(yMax*u,h,v);
        },(x<0)!=(h==hi));
    }
    skin(g,1,1,ceramic,[&](float u,float v) {
        return point(yMax,lerp(lo,hi,u),v);
    },x<0);
}

void projector(Geo g) {
    constexpr V3 center{2.328f,.562f,.495f};
    constexpr V3 axis{1,0,0};
    g.cone(center-axis*.041f,center,.044f,.039f,graphite,24,false);
    g.cone(center,center+axis*.004f,.039f,.034f,bright,24,false);
    g.cone(center+axis*.004f,center-axis*.012f,.034f,.026f,ceramic,24,false);
    g.cone(center-axis*.012f,center+axis*.001f,.026f,.021f,lit(0x729dc8,3),24,false);
    g.cone(center+axis*.001f,center+axis*.007f,.021f,0,lit(0xf0f8ff,10),24,false);
    // Inboard beam-shaping cells are each recessed in their own reflector.
    for (int i=0;i<5;++i) {
        const float y=.480f-i*.056f;
        const float halfHeight=.023f-.0027f*i;
        auto corner = [&](float side,float h,float inset) {
            return V3{2.353f-.007f*i-inset*.015f,y+side*(.025f-.007f*inset),
                      .495f+h*halfHeight*(1-.46f*inset)};
        };
        for (float s : {-1.f,1.f}) {
            skin(g,1,1,satin,[&](float u,float v){return corner(2*u-1,s,v);},s>0);
            skin(g,1,1,graphite,[&](float u,float v){return corner(s,2*u-1,v);},s<0);
            skin(g,1,1,ceramic,[&](float u,float v) {
                V3 p=corner(2*u-1,s,0);
                p.x=lerp(p.x,2.294f,v);
                return p;
            },s<0);
            skin(g,1,1,ceramic,[&](float u,float v) {
                V3 p=corner(s,2*u-1,0);
                p.x=lerp(p.x,2.294f,v);
                return p;
            },s>0);
        }
        skin(g,1,1,lit(0xb7dbff,2.4f),[&](float u,float v){return corner(2*u-1,2*v-1,1);});
    }
}

void headlamps(Geo g) {
    aperture(g,nose,.892f,belt,brow,[](float y){return sweep(nose,y)-.105f;});
    projector(g);
    auto drl = [](float u,float offset,float setback) {
        const float y=lerp(.089f,.865f,u);
        const float h=.552f-.044f*smooth(.67f,1.f,u);
        return endPoint(nose,y,h+offset*smooth(-.055f,.035f,u))-V3{setback,0,0};
    };
    auto line = [&](float a,float depthA,float b,float depthB,Mat m) {
        skin(g,32,1,m,[&](float u,float v) {
            return drl(u,lerp(a,b,v),lerp(depthA,depthB,v));
        });
    };
    line(-.012f,.105f,-.012f,.026f,graphite);
    line(-.012f,.026f,-.005f,.018f,lit(0x85bcf2,2.4f));
    line(-.005f,.018f,.005f,.018f,lit(0xe4f4ff,6.5f));
    line(.005f,.018f,.010f,.024f,bright);
    line(.010f,.024f,.010f,.105f,ceramic);
    for (float u : {0.f,1.f}) {
        skin(g,1,1,graphite,[&](float t,float v) {
            return drl(u,lerp(-.012f,.010f,v),lerp(.018f,.105f,t));
        },u==0);
    }
    // A paired stereo camera sits on the center bridge under the brow.
    g.box({2.338f,.039f,.511f},{.088f,.078f,.088f},ceramic);
    g.cone({2.382f,.038f,.510f},{2.389f,.038f,.510f},.025f,.020f,satin,12,false);
    g.cone({2.389f,.038f,.510f},{2.384f,.038f,.510f},.020f,.015f,graphite,12,false);
    g.cone({2.384f,.038f,.510f},{2.388f,.038f,.510f},.015f,0,glass(0x364865),12,false);
}

void nosePanel(Geo g,Mat paint) {
    endRoll(g,nose,paint);
    endPanel(g,nose,.892f,-1,belt,brow,paint);
    endPanel(g,nose,0,-1,ductHigh,belt,paint);
    endPanel(g,nose,.596f,.656f,ductLow,ductHigh,paint);
    endPanel(g,nose,.877f,-1,ductLow,ductHigh,paint);
    lattice(g);
    airCurtain(g);
    headlamps(g);
}

void motorOutlet(Geo g,Mat paint) {
    // Nested castings enclose the heat exchanger. Leave the center of the
    // car open between them all the way back to the recessed bulkhead.
    constexpr V2 center{.335f,.474f};
    constexpr V2 outline[] = {{.062f,.389f},{.094f,.320f},{.165f,.291f},
        {.507f,.291f},{.605f,.363f},{.605f,.580f},{.537f,.648f},
        {.172f,.648f},{.062f,.563f}};
    auto ring = [&](float x1,float r1,float x2,float r2,Mat finish) {
        auto at = [&](int i,float x,float r) {
            const V2 p=lerp(center,outline[i],r);
            return V3{x,p.x,p.y};
        };
        for (int i=0;i<9;++i) {
            const int j=(i+1)%9;
            g.quad(at(i,x1,r1),at(i,x2,r2),at(j,x2,r2),at(j,x1,r1),finish);
        }
    };
    ring(-2.134f,1.055f,-2.290f,1,graphite);
    ring(-2.290f,1,-2.316f,.94f,paint);
    ring(-2.316f,.94f,-2.321f,.917f,bright);
    ring(-2.321f,.917f,-2.318f,.88f,satin);
    ring(-2.318f,.88f,-2.250f,.77f,ceramic);
    ring(-2.250f,.77f,-2.243f,.73f,copper);
    ring(-2.243f,.73f,-2.146f,.67f,graphite);
    ring(-2.146f,.67f,-2.137f,.61f,recess);
    for (int i=0;i<12;++i) {
        const float y=.177f+.029f*i;
        g.beam({-2.158f,y,.349f},{-2.158f,y,.597f},.007f,.011f,steel(0x49444e));
    }
    for (int i=0;i<6;++i) {
        const float z=.390f+i*.034f;
        const float inset = i==0 || i==5 ? .026f : 0.f;
        const V3 a{-2.218f,.130f+inset,z}, b{-2.218f,.540f-inset,z};
        const V3 chord{.057f,0,.014f},edge{-.005f,0,-.004f};
        g.quad(a,a+chord,b+chord,b,graphite);
        g.quad(a,b,b+edge,a+edge,i==5 ? copper : satin);
        g.quad(a+edge,b+edge,b+chord,a+chord,ceramic);
    }
}

void coolantBridge(Geo g,Mat paint) {
    // Leave the center clear for the PA 067 carrier and the high brake lamp.
    // The raised shoulder continues the upper line of the outboard optics.
    auto point = [](float t,float x,float h) {
        return V3{x+.068f*t*t,lerp(.192f,.639f,t),h+.013f*smooth(.2f,.95f,t)};
    };
    auto railFace = [&](float a,float z0,float b,float z1,Mat m) {
        skin(g,12,1,m,[&](float u,float v) {
            return point(u,lerp(a,b,v),lerp(z0,z1,v));
        },true);
    };
    railFace(-2.147f,.732f,-2.292f,.732f,ceramic);
    railFace(-2.292f,.732f,-2.303f,.743f,graphite);
    railFace(-2.303f,.743f,-2.307f,.752f,bright);
    railFace(-2.307f,.752f,-2.295f,.769f,paint);
    railFace(-2.295f,.769f,-2.147f,.769f,graphite);
    railFace(-2.147f,.650f,-2.295f,.650f,ceramic);
    railFace(-2.295f,.650f,-2.304f,.662f,graphite);
    railFace(-2.304f,.662f,-2.297f,.670f,satin);
    railFace(-2.297f,.670f,-2.147f,.670f,ceramic);
    for (float u : {0.f,1.f}) {
        const float x=point(u,-2.295f,0).x;
        const V3 p=point(u,-2.295f,.711f);
        g.box({(x-2.134f)*.5f,p.y,p.z},{-2.134f-x,.012f,.116f},graphite);
    }
    // A loop with crimped ends returns coolant over each motor.
    for (int i=0;i<2;++i) {
        const float h=.688f+i*.026f;
        V3 previous{-2.135f,.225f,h};
        for (int k=0;k<=16;++k) {
            const float t=k/16.f;
            V3 p{-2.149f-.085f*std::sin(Pi*t),.225f+.365f*t,h+.013f*smooth(.2f,.95f,t)};
            g.tube(previous,p,.009f,copper,8,false);
            previous=p;
        }
        g.tube(previous,{-2.134f,.590f,h+.013f},.009f,copper,8,false);
        for (V3 p : {V3{-2.134f,.225f,h},V3{-2.134f,.590f,h+.013f}}) {
            g.tube(p,p-V3{.033f,0,0},.012f,satin,8);
        }
    }
    g.box({-2.230f,.407f,.707f},{.036f,.026f,.090f},ceramic);
    g.box({-2.249f,.407f,.707f},{.004f,.012f,.062f},satin);
}

void tailOptics(Geo g) {
    constexpr float lens = -2.245f;
    constexpr Mat running = lit(0xff2316,3);
    constexpr Mat lensRed{0x70101c,.17f,.34f};
    constexpr Mat lensClear{0x797686,.15f,.48f};
    // The guide in movingParts wraps over this continuous bracket. Keep its
    // backing behind the prism, even on the two exposed end caps.
    auto bracket = [&](int index,float offset,float x) {
        const float y = index==0 || index==3 ? .702f : .844f+offset;
        const float z = index<2 ? .758f+offset : .464f-offset;
        return V3{x,y,z};
    };
    constexpr V2 section[] = {{-.024f,-2.214f},{-.019f,-2.230f},{-.016f,-2.232f},
                              {-.011f,lens+.002f},{.011f,lens+.002f},{.018f,-2.214f}};
    constexpr Mat surface[] = {graphite,satin,lensRed,running,lensRed};
    for (int i=0;i<4;++i) {
        const V3 cap=bracket(i,0,-2.214f);
        for (int j=0;j<5;++j) {
            const V2 a=section[j],b=section[j+1];
            const V3 p=bracket(i,a.x,a.y),q=bracket(i,b.x,b.y);
            if (i<3) g.quad(p,q,bracket(i+1,b.x,b.y),bracket(i+1,a.x,a.y),surface[j]);
            if (i==0) g.tri(q,p,cap,lensRed);
            if (i==3) g.tri(p,q,cap,lensRed);
        }
    }
    auto socket = [&](float y,float lo,float hi,float width,Mat material) {
        const V3 a{lens,y-.5f*width,lo},b{lens,y+.5f*width,lo};
        const V3 h=Up*(hi-lo),d{.031f,0,0};
        g.quad(a,a+h,b+h,b,material);
        g.quad(a,b,b+d,a+d,graphite);
        g.quad(b+h,a+h,a+h+d,b+h+d,graphite);
        g.quad(a+h,a,a+d,a+h+d,satin);
        g.quad(b,b+h,b+h+d,b+d,satin);
    };
    socket(.778f,.515f,.707f,.040f,lensRed);
    socket(.670f,.515f,.601f,.026f,lensClear);
    // Scalloped reflector pockets sit between the two switched lenses,
    // behind both the brake cores and the face of the reverse optic.
    for (int i=0;i<7;++i) {
        const float z=.507f+.029f*i;
        const V3 a{-2.214f,.697f,z},b{-2.214f,.746f,z+.009f};
        const V3 tip{-.021f,0,.007f};
        g.quad(a,a+tip,b+tip,b,steel(0x8a4151,.21f));
        g.quad(a+tip,a+Up*.021f,b+Up*.021f,b+tip,lensRed);
    }
}

void extractor(Geo g,Mat paint) {
    // Separate the wake behind each rear spat from the motor outlets.
    // The fins follow the sweep of the bumper before turning into the duct.
    auto point = [](float u,float v,float depth) {
        const float y=lerp(.640f,.863f,u);
        const float z=lerp(.274f,.423f,v)+.009f*u;
        return V3{lerp(-2.285f+.069f*u*u,-2.134f,depth),y,z};
    };
    for (float side : {0.f,1.f}) {
        skin(g,6,1,graphite,[&](float u,float v) {
            return point(u,side,v);
        },side==0);
        skin(g,1,1,paint,[&](float u,float v) {
            return point(side,u,v);
        },side==1);
    }
    for (int i=0;i<4;++i) {
        const float t=.14f+.227f*i;
        skin(g,6,1,graphite,[&](float u,float v) {
            return point(u,t+.086f*v,v);
        },true);
        skin(g,6,1,i==0 ? Mat{0xb8212c,.21f,.35f,.42f} : satin,[&](float u,float v) {
            return point(u,t-(i==0 ? .111f : .039f)*v,.015f*v);
        });
    }
}

void rearPanel(Geo g,Mat paint) {
    endRoll(g,stern,paint);
    endPanel(g,stern,.884f,-1,ductLow,tailLip,paint);
    aperture(g,stern,.884f,ductLow,tailLip,[](float){return -2.134f;});
    // The stepped dark carrier keeps the lamp stack separate from the outlets.
    constexpr V3 base[] = {{-2.214f,.634f,.435f},{-2.214f,.634f,.770f},
        {-2.214f,.867f,.777f},{-2.214f,.867f,.430f}};
    g.quad(base[0],base[1],base[2],base[3],ceramic);
    for (int i=0;i<4;++i) {
        const V3 a=base[i],b=base[(i+1)%4],d{.080f,0,0};
        g.quad(b,a,a+d,b+d,graphite);
    }
    extractor(g,paint);
    motorOutlet(g,paint);
    coolantBridge(g,paint);
    tailOptics(g);
}

} // namespace

void halcyon(Geo g,const Spec& s) {
    Mesh half;
    Geo body{half};
    const Mat paint = lacquer(s.color);
    upperShell(body,paint);
    lowerShell(body,s,paint);
    nosePanel(body,paint);
    rearPanel(body,paint);

    // Turn the lower valances up at the corners and tuck the splitter under
    // the bumper. Deform adjoining body, tabs and duct walls together.
    auto turnUp = [](V3 p) {
        const float end=smooth(1.88f,2.15f,std::abs(p.x));
        const float outer=smooth(.32f,1.f,p.y);
        const float under=smooth(.44f,.124f,p.z);
        return p+V3{0,-.046f,.058f}*(end*outer*under);
    };
    for (auto& vert : half.vertices) {
        if (std::abs(vert.p.x)<=1.88f || vert.p.z>=.44f || vert.p.y<=.32f) continue;
        const V3 a=unit(cross(vert.n,std::abs(vert.n.z)<.9f ? Up : V3{1,0,0}));
        const V3 b=cross(vert.n,a);
        auto tangent = [&](V3 t) {
            return turnUp(vert.p+t*.002f)-turnUp(vert.p-t*.002f);
        };
        vert.n=unit(cross(tangent(a),tangent(b)),vert.n);
        vert.p=turnUp(vert.p);
    }
    g.mesh.append(half,g.frame);
    const auto start=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for (const Vertex& v : half.vertices) {
        g.vertex({v.p.x,-v.p.y,v.p.z},{v.n.x,-v.n.y,v.n.z},{v.uv.x,1-v.uv.y},v.mat);
    }
    for (std::size_t i=0;i<half.indices.size();i+=3)
        g.face(start+half.indices[i],start+half.indices[i+2],start+half.indices[i+1]);
    g.text({stern+.002f,0,.821f},{0,1,0},Up,"H A L C Y O N",.057f,
           Mat{0xdad9e1,.28f,.64f,.32f},.79f);
}

} // namespace night

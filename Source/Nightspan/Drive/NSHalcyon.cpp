#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat graphite = steel(0x383643,.39f);
constexpr Mat recess = Mat(0x090a11,.68f);
constexpr Mat satin = steel(0xa4a2b6,.28f);
constexpr Mat bright = steel(0xd7d7e2,.19f);
constexpr Mat copper = steel(0xd99361,.29f);
constexpr Mat visor = glass(0x142337,.08f);
constexpr Mat ceramic = Mat(0x161720,.34f,.26f);
constexpr Mat carbon{0x20232c,.29f,.31f};
constexpr float finBack = -2.134f, finFront = -1.476f;
constexpr float inboard = .626f, outboard = .904f, belt = .448f;
constexpr float nose = 2.400f, stern = -2.360f;

float rail(float x) {
    return section(x,{{stern,.878f},{-2.303f,.869f},{finBack,.844f},{finFront,.844f},
        {-1.15f,.868f},{-.82f,.846f},{-.11f,.762f},{.35f,.747f},{.91f,.825f},
        {1.42f,.894f},{1.68f,.872f},{1.94f,.782f},{2.29f,.660f},{nose,.622f}});
}

float spanAt(float x) {
    return section(x,{{stern,.990f},{-2.f,1.002f},{-1.85f,1.015f},
        {-1.03f,1.015f},{-.27f,.942f},{.44f,.947f},{1.02f,1.014f},
        {1.46f,1.020f},{1.85f,1.014f},{1.96f,.990f},{nose,.990f}});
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
    const float height = rail(x);
    // Run the narrow central spine straight down from the windscreen. The
    // wheel crowns follow their own profile all the way to the front lip.
    const float spine = section(x,{{.55f,.816f},{1.22f,.731f},{1.85f,.665f},{nose,.599f}});
    const float hood = smooth(.55f,1.14f,x);
    const float root = lerp(.245f,.150f,smooth(1.28f,nose,x));
    const float crown = smooth(root,.556f,y);
    const float keel = .018f*(1-t*t)-.021f*smooth(finBack,stern,x)*(1-t*t);
    const float chine = lerp(spine, height-.006f,crown)-.013f*smooth(0,root,y)*(1-crown);
    return {sweep(x,y),y,lerp(height+keel,chine,hood)};
}

V3 railPoint(float x,float t) {
    const float y = lerp(inboard,outboard,t);
    const float crown = .021f*smooth(finFront,-.94f,x)*smooth(nose,2.f,x);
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
    const float height = section(x,{{finFront,.844f},{-1.34f,.893f},{-.79f,1.111f},
        {-.49f,1.173f},{-.19f,1.19f},{.11f,1.175f},{.36f,1.120f},
        {.92f,.875f},{1.22f,.731f}});
    const float rise = smooth(finFront,-.86f,x)*smooth(1.22f,.42f,x);
    const float shoulder = inboard-.088f-.115f*rise;
    const float y = v <= .75f ? shoulder*v/.75f : lerp(shoulder,inboard,(v-.75f)*4);
    const float px = x - .21f*smooth(-.06f,.85f,x)*smooth(1.22f,.73f,x)*v*v
                       + .17f*smooth(-.43f,-1.12f,x)*smooth(finFront,-1.16f,x)*v*v;
    const float edge = smooth(finFront,-1.26f,x)*smooth(1.22f,1.04f,x);
    const float w = v/.75f;
    const float z = v <= .75f ? height - .050f*w*w
                              : lerp(height-.050f,deckPoint(px,inboard).z,(v-.75f)*4);
    const float base = deckPoint(px,y).z;
    return {px,y,base+edge*std::max(0.f,z-base)};
}

void canopy(Geo g,Mat paint) {
    auto paneSection = [&](float a,float b,int rows,Mat roof,Mat side) {
        // Split the normals at each bevel. The glass returns to the gasket
        // at the ends of each pane, including the swept front corners.
        auto strip = [&](float lo,float hi,int cols,Mat m,V3 start={},V3 finish={}) {
            skin(g,m,rows,cols,[&](float u,float v) {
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
        strip(.710f,.740f,1,carbon);
        strip(.740f,.750f,1,satin);
        strip(.750f,.767f,1,graphite);
        strip(.767f,.779f,1,ceramic,{},pane);
        strip(.779f,.957f,5,side,pane,pane);
        strip(.957f,.970f,1,recess,pane,{});
        strip(.970f,.983f,1,satin);
        strip(.983f,1,1,ceramic);
    };
    paneSection(finFront,-1.405f,4,ceramic,paint);
    paneSection(-1.405f,-.68f,19,glass(0x101b29,.30f),paint);
    paneSection(-.68f,-.568f,4,carbon,graphite);
    paneSection(-.568f,.203f,17,glass(0x141b2a),visor);
    paneSection(.203f,.253f,2,graphite,visor);
    paneSection(.253f,.385f,4,visor,visor);
    paneSection(.385f,.426f,2,visor,graphite);
    paneSection(.426f,1.157f,18,visor,visor);
    paneSection(1.157f,1.22f,3,ceramic,ceramic);

    // Bridge the rear quarter glass from the roof hoop to the inboard
    // edge of the deck. The air gap opens as the screen falls away.
    auto spar = [](float u,float v,float h) {
        const float x=lerp(-1.452f,-.584f,u);
        const float gap=smooth(.014f,.40f,u)*smooth(.995f,.51f,u);
        const float w=lerp(.803f,.758f,u)+v*lerp(.155f,.105f,u);
        V3 p=canopyPoint(x,w);
        p.z+=lerp(-.008f,.098f+h,gap);
        p.y+=.046f*gap;
        return p;
    };
    auto face = [&](float a,float ha,float b,float hb,Mat m) {
        skin(g,m,26,1,[&](float u,float v) {
            return spar(u,lerp(a,b,v),lerp(ha,hb,v));
        });
    };
    face(0,-.012f,.08f,.004f,carbon);
    face(.08f,.004f,.68f,.009f,paint);
    face(.68f,.009f,.88f,.006f,paint);
    face(.88f,.006f,1,-.005f,satin);
    face(1,-.005f,.84f,-.020f,graphite);
    face(.84f,-.020f,0,-.012f,carbon);
}

// Recess the intake grates in the removable cover between the two fins.
void motorDeck(Geo g,Mat paint) {
    auto patch = [&](float a,float b,float y0,float y1,int rows,int cols,Mat m,float depth=0) {
        skin(g,m,rows,cols,[&](float u,float v) {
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
        skin(g,graphite,1,10,[&](float u,float v) {
            const float t=back ? u : 1-u;
            const float y=lerp(.129f+.013f*t,.511f-.013f*t,v);
            return deckPoint(x+(back ? .020f : -.020f)*t,y)-Up*(.013f*t);
        });
    }
    for (bool outer : {false,true}) {
        skin(g,satin,12,1,[&](float u,float v) {
            const float t=outer ? 1-v : v;
            const float x=lerp(-2.12f+.020f*t,-1.61f-.020f*t,u);
            return deckPoint(x,outer ? .511f-.013f*t : .129f+.013f*t)-Up*(.013f*t);
        });
    }
    patch(-2.10f,-1.63f,.142f,.498f,12,10,recess,.013f);
    for (int i=0;i<6;++i) {
        const float x=-2.094f+.069f*i;
        // Fold each blade beneath the rim at its ends, with a bright
        // machined shoulder facing the chase camera.
        auto blade = [&](float start,float end,float low,float high,Mat m) {
            skin(g,m,1,10,[&](float u,float v) {
                const float y=lerp(.142f,.498f,v);
                const float lift=smooth(0,.16f,v)*smooth(1,.84f,v)*lerp(low,high,u);
                return deckPoint(x+.056f*v+lerp(start,end,u),y)+Up*(lift-.013f);
            });
        };
        blade(0,.009f,0,.041f,graphite);
        blade(.009f,.016f,.041f,.043f,i==0 ? copper : satin);
        blade(.016f,.059f,.043f,0,carbon);
    }
}

constexpr float cowl=1.22f, ventRear=1.318f, ventFront=2.156f, latch=2.278f;

void serviceBay(Geo body,Geo lid) {
    // Match the bonnet's 4, 24 and 4 rows so the folded edge meets the skin.
    auto edge = [](float u,float v) {
        const float row=u*32;
        const float x=row<4 ? lerp(cowl,ventRear,row/4) :
                      row>28 ? lerp(ventFront,latch,(row-28)/4) :
                               lerp(ventRear,ventFront,(row-4)/24);
        return deckPoint(x,v*inboard);
    };
    auto backing = [&](float u,float v) {
        const float rib=smooth(.09f,0,std::abs(v-.75f+.4f*u))*smooth(0,.12f,u)*smooth(1,.88f,u);
        const float depth=smooth(0,.10f,u)*smooth(1,.90f,u)*smooth(1,.75f,v);
        return edge(u,v)-Up*(.014f+.032f*depth+.012f*rib);
    };
    auto seal = [&](float u,float v) {return edge(u,v)-Up*.011f;};
    auto lip = [](float u,float v) {
        return deckPoint(lerp(1.28f,2.22f,u),.482f*v)-Up*.009f;
    };
    auto floor = [](float u,float v) {return V3{lerp(1.36f,2.12f,u),.38f*v,.356f};};
    // Both returns share the cut line. Leave the center open for the mirrored half.
    auto rim = [](Geo g,Mat m,auto a,auto b,bool outward) {
        for (float end : {0.f,1.f}) {
            skin(g,m,20,1,[&](float v,float t) {
                return lerp(a(end,v),b(end,v),t);
            },(end==0)!=outward);
        }
        skin(g,m,32,1,[&](float u,float t){return lerp(a(u,1),b(u,1),t);},!outward);
    };
    rim(lid,graphite,edge,backing,true);
    skin(lid,ceramic,32,20,backing,true);
    rim(body,graphite,edge,seal,false);
    rim(body,carbon,seal,lip,false);
    rim(body,ceramic,lip,floor,false);
    skin(body,recess,8,4,floor);

    // Cast inverter covers and copper bus bars between the front wheel tubs.
    body.box({1.61f,.195f,.460f},{.452f,.336f,.224f},graphite);
    body.box({1.61f,.195f,.579f},{.414f,.304f,.014f},carbon);
    for (int i=0;i<6;++i) {
        const float y=.078f+.046f*i;
        body.beam({1.44f,y,.590f},{1.77f,y,.590f},.014f,.012f,graphite);
    }
    body.box({2.018f,.195f,.411f},{.178f,.338f,.126f},ceramic);
    for (float y : {.109f,.252f}) {
        body.beam({1.815f,y,.523f},{2.018f,y,.463f},.033f,.019f,copper);
        body.tube({2.018f,y,.472f},{2.018f,y,.486f},.024f,satin,8);
    }
}

// A tapering hot-air exit sits in each valley beside the hood spine.
// The outer edge stops inboard of the wheel tub even at full lock.
void bonnet(Geo body,Mat paint,Mesh* lid) {
    Geo g=lid ? Geo{*lid} : body;
    auto slot = [](float u,float v,float depth) {
        const float t=lerp(.026f*depth,1-.026f*depth,u);
        const float inner=lerp(.174f,.065f,t);
        const float outer=lerp(.422f,.124f,t);
        const float y=lerp(inner+.012f*depth,outer-.012f*depth,v);
        return deckPoint(lerp(ventRear,ventFront,t),y)-Up*(.036f*depth);
    };
    for (float side : {0.f,1.f}) {
        skin(g,paint,24,side==0 ? 6 : 15,[&](float u,float v) {
            const V3 p=slot(u,side,0);
            return deckPoint(p.x,side==0 ? v*p.y : lerp(p.y,inboard,v));
        });
        skin(g,paint,(side==0 || lid) ? 4 : 8,20,[&](float u,float v) {
            const float x=side==0 ? lerp(cowl,ventRear,u) : lerp(ventFront,lid ? latch : nose,u);
            return deckPoint(x,v*inboard);
        });
        auto returnEdge = [&](float a,float b,Mat m) {
            skin(g,m,24,1,[&](float u,float v) {
                return slot(u,side,lerp(a,b,v));
            },side==1);
            skin(g,m,8,1,[&](float u,float v) {
                return slot(side,u,lerp(a,b,v));
            },side==0);
        };
        returnEdge(0,.19f,graphite);
        returnEdge(.19f,1,carbon);
    }
    skin(g,recess,24,8,[&](float u,float v){return slot(u,v,1);});
    for (int i=0;i<5;++i) {
        const float t=.048f+.135f*i;
        auto vane = [&](float a,float low,float b,float high,Mat m) {
            skin(g,m,2,10,[&](float u,float v) {
                const float lift=lerp(low,high,u)*smooth(0,.17f,v)*smooth(1,.83f,v);
                return slot(t+.115f*v+lerp(a,b,u),v,1)+Up*lift;
            });
        };
        vane(0,0,.012f,.029f,graphite);
        vane(.012f,.029f,.020f,.030f,satin);
        vane(.020f,.030f,.111f,0,carbon);
    }
    if (lid) {
        skin(body,paint,4,20,[](float u,float v){return deckPoint(lerp(latch,nose,u),v*inboard);});
        serviceBay(body,g);
    }
}

void upperShell(Geo g,Mat paint,Mesh* lid) {
    stabilizerBay(g);
    canopy(g,paint);
    motorDeck(g,paint);
    bonnet(g,paint,lid);
    auto shoulder = [&](float a,float b,int rows) {
        skin(g,paint,rows,10,[&](float u,float v) {
            return railPoint(lerp(a,b,u),v);
        });
    };
    shoulder(stern,finBack,6);
    shoulder(finFront,-.8325f,14);
    shoulder(-.8255f,.8455f,37);
    shoulder(.8525f,nose,34);
}

// The shoulder rolls into a concave door and tightens into a crease aft.
V3 flank(float x,float z,float v) {
    const float width = spanAt(x);
    const float turn = sat(v/.36f);
    const float drop = sat((v-.36f)/.64f);
    const float waist = smooth(-1.03f,-.51f,x)*smooth(1.02f,.47f,x);
    const float fold = smooth(.24f,.91f,drop)*smooth(1,.73f,drop);
    const float y = lerp(outboard,width-.009f,turn*(2-turn)) + drop*(.016f-.007f*drop)
                  - waist*(.077f*drop*drop*drop + (.046f-.027f*x)*fold);
    const float roll = .030f - .009f*smooth(-1.96f,-1.76f,x)*smooth(-.94f,-1.12f,x);
    const float h = rail(x) - roll*turn*turn;
    return {sweep(x,y),y,lerp(h,z,drop)};
}

void flankPanel(Geo g,float left,float right,int rows,Mat paint) {
    skin(g,paint,rows,12,[&](float u,float v) {
        return flank(lerp(left,right,u),belt,v);
    });
}

void doorGap(Geo g,float x,Mat paint) {
    constexpr float offsets[] = {-.0035f,-.0015f,.0015f,.0035f};
    for (int i=0;i<3;++i) {
        skin(g,i==1 ? recess : paint,1,10,[&](float u,float v) {
            const float d = lerp(offsets[i],offsets[i+1],u);
            const float cut = .004f*sat((.0035f-std::abs(d))/.002f);
            return railPoint(x+d,v)-Up*(cut*smooth(0,.1f,v));
        });
        skin(g,i==1 ? recess : paint,1,12,[&](float u,float v) {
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
        skin(g,m,12,1,[&](float u,float v) {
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
        skin(g,s==0 ? graphite : satin,5,1,[&](float u,float v) {
            return mount(u,s,v);
        },s==1);
        skin(g,graphite,3,1,[&](float u,float v) {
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
    const float lip = section(v,{{0,0},{.14f,.006f},{.49f,.006f},{.65f,.004f},
                                 {.76f,.001f},{.86f,.002f},{1,.034f}});
    const float hollow = section(v,{{0,.077f},{.10f,.141f},{.29f,.167f},{.48f,.138f},
                                    {.64f,.038f},{.74f,0},{.87f,.004f},{1,.032f}});
    const float y = width-lip-waist*hollow;
    return {sweep(x,y),y,lerp(belt,.124f,v)};
}

void skirt(Geo g,float a,float b,int rows,Mat paint,bool outlet=false) {
    auto ribbon = [&](float lo,float hi,int cols,Mat m) {
        skin(g,m,rows,cols,[&](float u,float v) {
            return floorEdge(lerp(a,b,u),lerp(lo,hi,v));
        });
    };
    ribbon(0,.067f,2,paint);
    if (!outlet) ribbon(.067f,.625f,6,carbon);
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
    skin(g,paint,44,12,arch);
    auto lining = [&](float t,float v) {
        auto p = arch(t,1);
        p.y = lerp(p.y,tub,v);
        // The outer lip stays flush with the fairing, while the inside of
        // the rear liner steps below the tray at the forward hinge.
        if (!front) p.z -= .010f*smooth(.970f,.904f,p.y)*smooth(-1.38f,finFront,p.x)
                          *smooth(.74f,.80f,p.z);
        return p;
    };
    skin(g,graphite,44,1,[&](float u,float v){return lining(u,.075f*v);});
    skin(g,recess,44,front ? 1 : 5,[&](float u,float v){
        return lining(u,lerp(.075f,1.f,v));
    });
    skin(g,recess,44,1,[&](float u,float v){
        V3 p = lining(u,1);
        p.z = lerp(p.z,.124f,v);
        return p;
    });
    for (float x : {axle-half,axle+half}) {
        skin(g,recess,14,1,[&](float u,float v) {
            V3 p = floorEdge(x,u);
            p.y = lerp(p.y,tub,v);
            return p;
        },x<axle);
    }
}

// The rear spat follows the tire crown, then drops ahead of the wheel.
// Its cutaway exposes the hub and the lower part of each rotating vane.
void spat(Geo g,float axle,float radius,Mat paint) {
    const float half = radius+.053f;
    auto edge = [&](float u,float v) {
        const float a = Pi*u;
        const float x = -half*std::cos(a);
        const float top = belt + (radius+.007f)*std::sin(a);
        const float bottom = .360f - .143f*x + .167f*std::sin(a);
        const float inset = .006f + .010f*v;
        return V3{axle+x*(1-inset/half),1.013f+.003f*std::sin(a)*4*v*(1-v),
                  lerp(top-.006f,bottom,v)};
    };
    skin(g,paint,40,8,edge);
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
    skin(g,carbon,32,2,flute,true);
    for (int i=0;i<2;++i) {
        skin(g,i==0 ? satin : ceramic,32,2,[&](float u,float v) {
            V3 p=flute(u,.04f+.41f*i+.21f*v);
            p.y+=.003f*std::sin(Pi*u);
            return p;
        },true);
    }
    for (float v : {0.f,1.f}) {
        skin(g,graphite,40,1,[&](float u,float w) {
            V3 p=edge(u,v);
            p.y -= .005f*w;
            return p;
        },v==0);
    }
    for (float u : {0.f,1.f}) {
        skin(g,graphite,8,1,[&](float v,float w) {
            V3 p=edge(u,v);
            p.y -= .005f*w;
            return p;
        },u==1);
    }
    skin(g,satin,38,1,[&](float u,float v) {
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

// The outer sill blade bridges the cooling lines. Sink the two ends into
// the rear shoulder and front rocker while leaving daylight in between.
void sillBlade(Geo g,Mat paint) {
    auto point = [](float t,float depth,float height) {
        const float x=lerp(-.985f,.922f,t);
        const float z=section(t,{{0,.571f},{.14f,.424f},{.34f,.308f},{.66f,.242f},{1,.229f}});
        const float span=smooth(0,.15f,t)*smooth(1,.79f,t);
        const float y=spanAt(x)+.037f*span-.015f;
        return V3{x,y-depth*(.028f+.046f*span),z+height*(.011f+.033f*span)};
    };
    auto strip = [&](float d0,float h0,float d1,float h1,Mat m) {
        skin(g,m,36,1,[&](float u,float v) {
            return point(u,lerp(d0,d1,v),lerp(h0,h1,v));
        });
    };
    strip(1,.18f,.36f,.43f,carbon);
    strip(.36f,.43f,.10f,.36f,paint);
    strip(.10f,.36f,0,.20f,satin);
    strip(0,.20f,.06f,-.26f,paint);
    strip(.06f,-.26f,.35f,-.57f,graphite);
    strip(.35f,-.57f,1,.18f,ceramic);
}

// The diffuser is the trailing part of the floor. Its throat begins clear
// of the rear wheel liners and rises into the lower edge of the bumper.
float floorHeight(float x,float y) {
    return .124f+.105f*smooth(-1.884f,stern,x)*smooth(.841f,.572f,y);
}

void diffuser(Geo g) {
    for (float y : {.066f,.225f,.432f,.613f}) {
        auto edge = [&](float u,float v,float w) {
            const float x=lerp(stern+.004f+.045f*v*v,-1.92f,u);
            const float spread=(.022f+.096f*y)*(1-u)+.022f*v;
            const float lateral=y+spread+lerp(.014f,.005f,v)*w;
            const float top=floorHeight(x,lateral)+.002f;
            return V3{sweep(x,lateral),lateral,lerp(top,.118f,v)};
        };
        for (float side : {0.f,1.f}) {
            skin(g,carbon,10,4,[&](float u,float v){return edge(u,v,side);},side==0);
        }
        skin(g,ceramic,10,1,[&](float u,float v){return edge(u,1,v);},true);
        skin(g,satin,4,1,[&](float u,float v){return edge(0,u,v);},true);
        skin(g,graphite,1,1,[&](float u,float v){return edge(1,u,v);});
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
    sillBlade(g,paint);
    skirt(g,axle+f,1.965f,6,paint);
    skirt(g,1.965f,2.258f,8,paint,true);
    skirt(g,2.258f,nose,5,paint);
    auto tray = [&](float a,float b,int rows,float limit) {
        skin(g,ceramic,rows,12,[&](float u,float v) {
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
    skin(g,m,12,3,[&](float u,float v) {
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
        skin(g,m,32,1,[&](float u,float v) {
            return lerp(point(u,a,depthA),point(u,b,depthB),v);
        },rear);
    };
    fold(0,.24f,0,0,ceramic);
    fold(.24f,.32f,0,.005f,satin);
    fold(.32f,.41f,.005f,.032f,graphite);
    fold(.41f,.86f,.032f,.009f,rear ? carbon : paint);
    fold(.86f,1,.009f,0,rear ? graphite : paint);
}

void endRoll(Geo g,float x,Mat paint) {
    const float z = x>0 ? brow : tailLip;
    auto strip = [&](auto point,float a,float b,int rows) {
        skin(g,paint,rows,2,[&](float u,float v) {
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
            skin(g,i==0 ? carbon : paint,16,1,[&](float u,float v) {
                return lip(u,lerp(crease[i],crease[i+1],v));
            },true);
        }
    } else {
        strip([&](float u){return deckPoint(x,inboard*u);},0,inboard,20);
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
    // Roll the inlet into a narrow throat, then open it out into the bend.
    auto duct = [&](float t,float w,float h) {
        const float lip=std::min(sat(t/.040f),sat((.25f-t)/.164f));
        const float v=(h-ductLow)/(ductHigh-ductLow);
        return path(t,lerp(.045f*lip,1-.045f*lip,w),lerp(ductLow+.009f*lip,ductHigh-.009f*lip,v));
    };
    auto lining = [&](float a,float b,int rows,Mat jamb,Mat floor) {
        for (float w : {0.f,1.f}) {
            skin(g,jamb,rows,2,[&](float u,float v){
                return duct(lerp(a,b,u),w,lerp(ductLow,ductHigh,v));
            },w==1);
            skin(g,floor,rows,6,[&](float u,float v){
                return duct(lerp(a,b,u),v,lerp(ductLow,ductHigh,w));
            },w==0);
        }
    };
    lining(0,.040f,1,graphite,satin);
    lining(.040f,.086f,1,ceramic,graphite);
    lining(.086f,1,14,graphite,ceramic);
    for (float h : {.303f,.366f}) {
        auto blade = [&](float t,float w,float drop) {
            return duct(t,w,h+.012f*std::sin(Pi*t)-drop);
        };
        skin(g,steel(0x535667),14,4,[&](float u,float v){
            return blade(lerp(.12f,1.f,u),v,0);
        },true);
        skin(g,graphite,14,4,[&](float u,float v){
            return blade(lerp(.12f,1.f,u),v,.009f);
        });
        skin(g,satin,4,1,[&](float u,float v){
            return blade(lerp(.12f,.078f,v),u,.004f*v);
        },true);
        skin(g,carbon,4,1,[&](float u,float v){
            return blade(lerp(.078f,.12f,v),u,.004f+.005f*v);
        },true);
        skin(g,satin,4,1,[&](float u,float v){return blade(1,u,.009f*v);});
    }
}

// Closed battery shield. Sweep the upper lip far back under the brow,
// then fan the lower vanes out toward the two open air curtains.
void shield(Geo g,Mat paint) {
    auto panel = [](float u,float v,float t) {
        const float y=u*lerp(.596f,.411f+.144f*v,t);
        const float z=lerp(ductLow+(.012f+.027f*u*u)*t,ductHigh-.021f*t,v);
        const float depth=.046f+.044f*v+.020f*u*u;
        return endPoint(nose,y,z)-V3{depth*t,0,0};
    };
    auto rim = [&](float start,float end,Mat lower,Mat side,Mat upper) {
        for (float h : {0.f,1.f}) {
            skin(g,h==0 ? lower : upper,20,1,[&](float u,float v) {
                return panel(u,h,lerp(start,end,v));
            },h==1);
        }
        skin(g,side,6,1,[&](float u,float v) {
            return panel(1,u,lerp(start,end,v));
        });
    };
    rim(0,.30f,carbon,paint,paint);
    rim(.30f,.37f,satin,graphite,graphite);
    rim(.37f,1,graphite,carbon,ceramic);
    skin(g,recess,20,5,[&](float u,float v){return panel(u,v,1);});
    for (int i=0;i<12;++i) {
        const float t=(i+.5f)/12;
        auto fin = [&](float w,float d,float width,float depth,Mat m) {
            skin(g,m,1,5,[&](float u,float v) {
                const float y=t+.077f*(1-v)*t*(1-t)+lerp(w,width,u);
                V3 p=panel(y,v,1);
                p.x+=lerp(d,depth,u)*(.55f+.45f*t);
                return p;
            });
        };
        fin(-.026f,0,-.007f,.032f,graphite);
        fin(-.007f,.032f,.006f,.034f,steel(0x697485,.28f));
        fin(.006f,.034f,.023f,0,carbon);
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
    skin(g,recess,24,1,[&](float u,float v) {
        return point(yMax*u,lerp(lo,hi,v),1);
    },x<0);
    for (float h : {lo,hi}) {
        skin(g,graphite,24,1,[&](float u,float v) {
            return point(yMax*u,h,v);
        },(x<0)!=(h==hi));
    }
    skin(g,ceramic,1,1,[&](float u,float v) {
        return point(yMax,lerp(lo,hi,u),v);
    },x<0);
}

void projector(Geo g) {
    constexpr V3 center{2.342f,.562f,.495f};
    constexpr V3 axis{1,0,0};
    g.cone(center-axis*.074f,center,.045f,.043f,graphite,24,false);
    g.cone(center,center+axis*.004f,.043f,.038f,bright,24,false);
    g.cone(center+axis*.004f,center-axis*.012f,.038f,.031f,ceramic,24,false);
    g.cone(center-axis*.012f,center+axis*.001f,.031f,.025f,lit(0x729dc8,2.4f),24,false);
    g.cone(center+axis*.001f,center+axis*.007f,.025f,0,lit(0xf0f8ff,7),24,false);
    // Inboard beam-shaping cells are each recessed in their own reflector.
    for (int i=0;i<5;++i) {
        const float y=.476f-i*.065f;
        const float halfHeight=.029f-.003f*i;
        auto corner = [&](float side,float h,float inset) {
            return V3{2.353f-.007f*i-inset*.015f,y+side*(.029f-.007f*inset),
                      .495f+h*halfHeight*(1-.46f*inset)};
        };
        for (float s : {-1.f,1.f}) {
            skin(g,satin,1,1,[&](float u,float v){return corner(2*u-1,s,v);},s>0);
            skin(g,graphite,1,1,[&](float u,float v){return corner(s,2*u-1,v);},s<0);
            skin(g,ceramic,1,1,[&](float u,float v) {
                V3 p=corner(2*u-1,s,0);
                p.x=lerp(p.x,2.294f,v);
                return p;
            },s<0);
            skin(g,ceramic,1,1,[&](float u,float v) {
                V3 p=corner(s,2*u-1,0);
                p.x=lerp(p.x,2.294f,v);
                return p;
            },s>0);
        }
        skin(g,lit(0xb7dbff,2.4f),1,1,[&](float u,float v){return corner(2*u-1,2*v-1,1);});
    }
}

void headlamps(Geo g) {
    aperture(g,nose,.892f,belt,brow,[](float y){return sweep(nose,y)-.105f;});
    projector(g);
    // A single white filament wraps back around the outer projector cells.
    // Continue the cross section around the bend to avoid a bright overlap.
    auto guide = [&](int rows,auto path) {
        auto line = [&](float a,float depthA,float b,float depthB,Mat m) {
            skin(g,m,rows,1,[&](float u,float v) {
                const V2 p=path(u,lerp(a,b,v));
                return endPoint(nose,p.x,p.y)-V3{lerp(depthA,depthB,v),0,0};
            });
        };
        line(-.011f,.105f,-.011f,.026f,graphite);
        line(-.011f,.026f,-.005f,.018f,lit(0x85bcf2,2.4f));
        line(-.005f,.018f,.005f,.018f,lit(0xe4f4ff,6.5f));
        line(.005f,.018f,.010f,.024f,bright);
        line(.010f,.024f,.010f,.105f,ceramic);
    };
    guide(36,[](float u,float offset) {
        return V2{.824f*u,.554f+offset*(.53f+.47f*smooth(.18f,.69f,u))};
    });
    guide(16,[](float u,float offset) {
        const float a=Pi*u;
        return V2{.824f,.509f}+V2{std::sin(a),std::cos(a)}*(.045f+offset);
    });
    guide(10,[](float u,float offset) {
        return V2{lerp(.824f,.622f,u),.464f-offset*(1-.86f*u)};
    });
    skin(g,graphite,1,1,[](float u,float v) {
        return endPoint(nose,.622f,.464f+.14f*lerp(-.010f,.011f,v))
             - V3{lerp(.105f,.018f,u),0,0};
    });
    for (int i=0;i<6;++i) {
        const float y=.646f+.030f*i;
        const V3 a=endPoint(nose,y,.491f)-V3{.050f,0,0};
        const V3 b=endPoint(nose,y+.014f,.528f)-V3{.050f,0,0};
        g.beam(a,b,.018f,.017f,graphite);
        g.beam(a+V3{.009f,0,0},b+V3{.009f,0,0},.010f,.007f,lit(0x6795c2,1.4f));
    }
    // A paired stereo camera sits on the center bridge under the brow.
    g.box({2.338f,.039f,.505f},{.088f,.078f,.073f},ceramic);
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
    shield(g,paint);
    airCurtain(g);
    headlamps(g);
}

void motorOutlet(Geo g,Mat paint) {
    // Nested castings enclose the heat exchanger. Leave the center of the
    // car open between them all the way back to the recessed bulkhead.
    constexpr V2 center{.335f,.494f};
    constexpr V2 outline[] = {{.048f,.488f},{.114f,.396f},{.185f,.369f},
        {.503f,.315f},{.606f,.416f},{.606f,.583f},{.544f,.633f},
        {.207f,.613f},{.078f,.574f}};
    auto ring = [&](float x1,float r1,float x2,float r2,Mat finish) {
        auto at = [&](int i,float x,float r) {
            const V2 p=lerp(center,outline[i],r);
            return V3{x+(.034f-.048f*p.x)*smooth(-2.134f,-2.30f,x),p.x,p.y};
        };
        for (int i=0;i<9;++i) {
            const int j=(i+1)%9;
            g.quad(at(i,x1,r1),at(i,x2,r2),at(j,x2,r2),at(j,x1,r1),finish);
        }
    };
    ring(-2.134f,1.055f,-2.277f,1,carbon);
    ring(-2.277f,1,-2.336f,.91f,paint);
    ring(-2.336f,.91f,-2.341f,.878f,satin);
    ring(-2.341f,.878f,-2.316f,.81f,carbon);
    ring(-2.316f,.81f,-2.258f,.76f,ceramic);
    ring(-2.258f,.76f,-2.251f,.72f,copper);
    ring(-2.251f,.72f,-2.146f,.67f,graphite);
    ring(-2.146f,.67f,-2.137f,.61f,recess);
    for (int i=0;i<15;++i) {
        const float y=.164f+.024f*i;
        g.beam({-2.158f,y,.441f-.122f*y},{-2.158f,y,.593f},.007f,.011f,steel(0x49444e));
    }
    // Two swept supports carry the five vanes clear of the exchanger.
    for (float y : {.210f,.467f}) {
        const float x=lerp(-2.188f,-2.229f,(y-.141f)/.389f);
        const V3 foot{x+.015f,y-.014f,.438f-.162f*y};
        const V3 head{x+.011f,y+.014f,.592f};
        g.beam(foot,head,.013f,.023f,graphite);
    }
    // The folded edges follow the taper of the casting, with the top
    // blade picking up the copper lip around the exchanger.
    for (int i=0;i<5;++i) {
        const float h=.462f+.024f*i;
        const float y=.141f+(i==0 || i==4 ? .045f : 0.f);
        constexpr V2 profile[] = {{.024f,.011f},{0,0},{-.006f,-.007f},{.004f,-.011f}};
        auto vane = [&](float u,V2 p) {
            const float bow=4*u*(1-u);
            return V3{lerp(-2.188f,-2.229f,u)-.014f*bow+p.x,
                      lerp(y,.530f,u),h+(.013f*i-.052f)*u+.007f*bow+p.y};
        };
        const Mat finishes[] = {carbon,i==4 ? copper : steel(0x777d8d),graphite,ceramic};
        for (int j=0;j<4;++j) {
            skin(g,finishes[j],6,1,[&](float u,float v) {
                return vane(u,lerp(profile[j],profile[(j+1)%4],v));
            });
        }
        g.quad(vane(0,profile[0]),vane(0,profile[1]),vane(0,profile[2]),vane(0,profile[3]),graphite);
        g.quad(vane(1,profile[3]),vane(1,profile[2]),vane(1,profile[1]),vane(1,profile[0]),graphite);
    }
}

// The lower airfoil bridges the diffuser fences and turns up into the
// diagonal edge of the motor casting. Its tips bury into the bulkhead.
void diffuserBridge(Geo g,Mat paint) {
    auto blade = [](float u,float offset,float height) {
        const float y=lerp(.044f,.630f,u);
        const float z=section(u,{{0,.399f},{.20f,.336f},{.78f,.277f},{1,.306f}});
        const float span=smooth(0,.16f,u)*smooth(1,.86f,u);
        return V3{lerp(-2.132f,-2.355f+offset,span),y,z+height};
    };
    auto fold = [&](float x0,float z0,float x1,float z1,Mat m) {
        skin(g,m,28,1,[&](float u,float v) {
            return blade(u,lerp(x0,x1,v),lerp(z0,z1,v));
        },true);
    };
    fold(.139f,-.010f,.042f,-.018f,ceramic);
    fold(.042f,-.018f,.005f,-.008f,carbon);
    fold(.005f,-.008f,0,-.002f,satin);
    fold(0,-.002f,.013f,.012f,paint);
    fold(.013f,.012f,.139f,-.010f,carbon);
    for (float t : {.285f,.525f,.770f}) {
        const V3 foot=blade(t,.070f,-.012f);
        g.beam(foot,{-2.331f,foot.y+.034f,.229f},.008f,.055f,graphite);
    }
}

void coolantBridge(Geo g) {
    // Leave the center clear for the PA 067 carrier and the high brake lamp.
    auto point = [](float t,float x,float h) {
        return V3{x+.068f*t*t,lerp(.192f,.639f,t),h+.013f*smooth(.2f,.95f,t)};
    };
    auto railFace = [&](float a,float z0,float b,float z1,Mat m) {
        skin(g,m,12,1,[&](float u,float v) {
            return point(u,lerp(a,b,v),lerp(z0,z1,v));
        },true);
    };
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
    // Lift the filament over the plate, then sweep it forward to meet the
    // upper ends of the two brackets. The switched lenses sit below it.
    auto bridge = [](float y,float depth,float h) {
        const float reach=smooth(.430f,.702f,y);
        const float z=.771f-.013f*smooth(.202f,.56f,y);
        return V3{lerp(-2.356f,lens-.007f,reach)+depth,y,z+h};
    };
    auto guide = [&](float d0,float h0,float d1,float h1,Mat m) {
        skin(g,m,36,1,[&](float u,float v) {
            return bridge(.702f*u,lerp(d0,d1,v),lerp(h0,h1,v));
        },true);
    };
    guide(.038f,-.010f,.008f,-.010f,carbon);
    guide(.008f,-.010f,.003f,-.0065f,lensRed);
    guide(.003f,-.0065f,0,-.0035f,lit(0xfa0917,2.2f));
    guide(0,-.0035f,0,.0035f,running);
    guide(0,.0035f,.004f,.007f,lit(0xff0719,2.8f));
    guide(.004f,.007f,.038f,.011f,lensRed);
    for (int i=0;i<12;++i) {
        const float y=.213f+.034f*i;
        const V3 a=bridge(y,.012f,-.010f),b=bridge(y+.024f,.012f,-.010f);
        const V3 tooth{.010f,.005f,-.008f};
        g.quad(a,b,b+tooth,a+tooth,Mat{0x911322,.23f,.3f,.56f});
    }
    // The guide in movingParts wraps over this continuous bracket. Keep its
    // backing behind the prism, even on the two exposed end caps.
    auto bracket = [&](int index,float offset,float x) {
        const float y = index==0 || index==3 ? .702f : .844f+offset;
        const float z = index<2 ? .758f+offset : .464f-offset;
        return V3{x,y,z};
    };
    constexpr V2 prism[] = {{-.024f,-2.214f},{-.019f,-2.230f},{-.016f,-2.232f},
                              {-.011f,lens+.002f},{.011f,lens+.002f},{.018f,-2.214f}};
    constexpr Mat surface[] = {graphite,satin,lensRed,running,lensRed};
    for (int i=0;i<4;++i) {
        const V3 cap=bracket(i,0,-2.214f);
        for (int j=0;j<5;++j) {
            const V2 a=prism[j],b=prism[j+1];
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
        skin(g,graphite,6,1,[&](float u,float v) {
            return point(u,side,v);
        },side==0);
        skin(g,paint,1,1,[&](float u,float v) {
            return point(side,u,v);
        },side==1);
    }
    for (int i=0;i<4;++i) {
        const float t=.14f+.227f*i;
        skin(g,graphite,6,1,[&](float u,float v) {
            return point(u,t+.086f*v,v);
        },true);
        skin(g,i==0 ? Mat{0xb8212c,.21f,.35f,.42f} : satin,6,1,[&](float u,float v) {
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
    diffuserBridge(g,paint);
    coolantBridge(g);
    tailOptics(g);
}

void finishShell(Geo g,Mesh& half) {
    // Lower the prow between the wheel crowns and lift the valance corners.
    // Carry the lamps and the duct walls with the skin, clear of both tubs.
    auto shape = [](V3 p) {
        const float end=smooth(1.88f,2.15f,std::abs(p.x));
        const float outer=smooth(.32f,1.f,p.y);
        const float under=smooth(.44f,.124f,p.z);
        const float prow=smooth(1.86f,2.27f,p.x)*smooth(.88f,.09f,p.y);
        const float drop=.065f*prow*smooth(.145f,.50f,p.z);
        const float tuck=.087f*prow*smooth(.135f,.266f,p.z)*smooth(.469f,.328f,p.z);
        return p+V3{0,-.046f,.058f}*(end*outer*under)-V3{tuck,0,drop};
    };
    for (auto& vert : half.vertices) {
        if (vert.p.x<=1.86f && (vert.p.x>=-1.88f || vert.p.z>=.44f || vert.p.y<=.32f)) continue;
        const V3 a=unit(cross(vert.n,std::abs(vert.n.z)<.9f ? Up : V3{1,0,0}));
        const V3 b=cross(vert.n,a);
        auto tangent = [&](V3 t) {
            return shape(vert.p+t*.002f)-shape(vert.p-t*.002f);
        };
        vert.n=unit(cross(tangent(a),tangent(b)),vert.n);
        vert.p=shape(vert.p);
    }
    mirrorBody(g,half);
}

} // namespace

void halcyon(Geo g,const Spec& s,Mesh* hood) {
    Mesh half,lid;
    Geo body{half};
    const Mat paint = lacquer(s.color);
    upperShell(body,paint,hood ? &lid : nullptr);
    lowerShell(body,s,paint);
    nosePanel(body,paint);
    rearPanel(body,paint);
    finishShell(g,half);
    if (hood) finishShell(Geo{*hood},lid);
    g.text({stern+.002f,0,.821f},{0,1,0},Up,"H A L C Y O N",.057f,
           Mat{0xdad9e1,.28f,.64f,.32f},.79f);
}

} // namespace night

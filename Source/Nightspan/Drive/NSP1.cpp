#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat carbon{0x1b2126,.28f,.38f};
constexpr Mat black{0x080d11,.66f,.09f};
constexpr Mat graphite = steel(0x39424a,.29f);
constexpr Mat alloy = steel(0xb2bdc0,.23f);
constexpr Mat seal{0x101319,.45f,.09f};
constexpr Mat ruby{0x790815,.16f,.36f,.23f};
constexpr float tail = -2.214f, hood = 2.f;
constexpr float trayRear = -2.199f, trayFront = -1.796f, traySpan = .701f;
constexpr float cowl = 1.248f;
constexpr float rearDuctDepth = .047f;

// Sweep the nose in plan above the splitter. The rear corners wrap forward
// outside the light guides, leaving the elevating wing clear of the body.
V3 body(float x,float y,float z) {
    float front = smooth(1.76f,hood,x);
    float back = smooth(-1.81f,tail,x);
    return {x+front*(.155f-.208f*smooth(.27f,.925f,y))
             +back*.128f*smooth(.868f,.952f,y),y,z};
}

float width(float x) {
    return section(x,{{tail,.936f},{-1.89f,.964f},{-1.39f,.973f},{-1.04f,.968f},
        {-.61f,.933f},{.12f,.879f},{.64f,.895f},{1.15f,.948f},{1.37f,.952f},
        {1.76f,.941f},{hood,.906f}});
}

float belt(float x) {
    return section(x,{{tail,.699f},{-1.92f,.772f},{-1.62f,.812f},{-1.33f,.834f},
        {-1.04f,.813f},{-.62f,.78f},{.22f,.707f},{.74f,.723f},{1.1f,.774f},
        {1.33f,.789f},{1.61f,.752f},{1.84f,.658f},{hood,.534f}});
}

float waist(float x) {
    return section(x,{{trayFront,.335f},{-1.41f,.436f},{-.83f,.589f},{-.46f,.66f},
        {.03f,.69f},{.51f,.663f},{.94f,.568f},{cowl,.459f},{1.78f,.357f},{hood,.317f}});
}

float deck(float x) {
    return section(x,{{trayFront,p1WingHeight(trayFront,0)},{-1.36f,.81f},{-.7f,.843f},{.18f,.748f},
        {.8f,.777f},{cowl,.71f},{1.72f,.621f},{hood,.519f}});
}

V3 bubble(float x,float v) {
    float roof = section(x,{{trayFront,p1WingHeight(trayFront,0)},{-1.47f,.831f},{-1.03f,.958f},
        {-.61f,1.083f},{-.35f,1.14f},{-.1f,1.157f},{.13f,1.149f},{.377f,1.088f},
        {.864f,.878f},{cowl,.71f}});
    float v2 = v*v;
    return {x,waist(x)*v,lerp(roof,deck(x),v2*(.205f+.795f*v2*v2))};
}

// Roof rails continue aft as the two painted shoulders of the engine cover.
// A single surface defines glass, pillar reveals and the roof shut lines.
void canopy(Geo g,Mat paint) {
    constexpr Mat canopyGlass = glass(0x101b21,0);
    constexpr Mat roof = lacquer(0x191f22);
    auto rail = [](float v) {
        return .308f-.137f*sat(v/.69f)*sat(v/.69f)+.715f*smooth(.69f,1,v);
    };
    auto post = [](float v) {return -.302f-.066f*smooth(.69f,1,v);};
    auto quarter = [](float v) {return -.494f-.246f*smooth(.686f,1,v);};
    auto transom = [](float v) {return -.927f-.079f*smooth(.15f,.66f,v);};
    auto panel = [&](Mat m,int nx,int ny,float lo,float hi,auto a,auto b) {
        skin(g,m,nx,ny,[&](float u,float t) {
            float v = lerp(lo,hi,t);
            return bubble(lerp(a(v),b(v),u),v);
        });
    };
    auto side = [&](Mat finish,int n,auto a,auto b) {
        panel(seal,n,1,.69f,.715f,a,b);
        panel(finish,n,9,.715f,.985f,a,b);
        panel(seal,n,1,.985f,1,a,b);
    };
    auto top = [&](Mat m,int n,auto a,auto b) {
        panel(m,n,12,0,.66f,a,b);
        panel(m,n,1,.66f,.69f,a,b);
    };
    auto start = [](float) {return trayFront;};
    auto engine = [](float v) {return -1.608f+.193f*smooth(.16f,.66f,v);};
    auto glassEnd = [&](float v) {return quarter(v)-.074f;};
    auto pillar = [&](float v) {return rail(v)+.043f;};
    auto sealEnd = [&](float v) {return pillar(v)+.016f;};
    auto foot = [](float) {return cowl-.015f;};
    auto finish = [](float) {return cowl;};
    top(paint,7,start,engine);
    panel(carbon,12,12,0,.66f,engine,transom);
    panel(seal,12,1,.66f,.69f,engine,transom);
    top(glass(0x1b272b,0),11,transom,glassEnd);
    top(roof,3,glassEnd,quarter);
    panel(paint,31,11,.69f,1,start,quarter);
    top(roof,6,quarter,post);
    side(canopyGlass,6,quarter,post);
    auto split = [&](float v) {return post(v)+.029f;};
    top(seal,1,post,split);
    side(carbon,1,post,split);
    panel(roof,16,12,0,.66f,split,rail);
    panel(paint,16,1,.66f,.69f,split,rail);
    side(canopyGlass,16,split,rail);
    auto wrap = [&](Mat m,int n,auto a,auto b) {
        top(m,n,a,b);
        panel(m,n,11,.69f,1,a,b);
    };
    wrap(paint,2,rail,pillar);
    wrap(seal,1,pillar,sealEnd);
    wrap(glass(0x19262c,0),23,sealEnd,foot);
    wrap(seal,1,foot,finish);

    // Scalloped heat shields wrap up either side of the central grille.
    for (int i=0;i<6;++i) {
        auto louvre = [&](float u,float v,float h) {
            float t = (i+u)/6.f;
            float y = v*.633f;
            float x = lerp(engine(y),transom(y),t)+.054f*smooth(.24f,.61f,y)*std::sin(t*Pi);
            return bubble(x,y)+Up*(h*(1-.87f*smooth(.49f,.633f,y)));
        };
        skin(g,black,2,12,[&](float u,float v){return louvre(.075f+.165f*u,v,.004f+.021f*u);});
        skin(g,i<2 ? graphite : steel(0x616b70),3,12,[&](float u,float v) {
            return louvre(.255f+.665f*u,v,.029f-.025f*u*u);
        });
        skin(g,alloy,1,12,[&](float u,float v){return louvre(.24f+.015f*u,v,.025f+.004f*u);});
    }
}

void snorkel(Geo g) {
    // The crown tapers onto the rear screen around the high stop lamp.
    auto duct = [](float x,float v) {
        float w = section(x,{{-.63f,.094f},{-.37f,.123f},{-.023f,.102f},{.217f,.119f}});
        float h = section(x,{{-.63f,1.128f},{-.35f,1.174f},{-.09f,1.188f},{.217f,1.172f}});
        float y = w*v;
        float foot = bubble(x,y/waist(x)).z-.005f;
        float t = v*v;
        return V3{x,y,lerp(h,foot,t*(.127f+.873f*t*t*t))};
    };
    skin(g,carbon,21,10,[&](float u,float v) {return duct(lerp(-.63f,.217f,u),v);});
    for (float x : {-.63f,.217f}) {
        auto mouth = [&](float v,float t) {
            V3 p = duct(x,v);
            return lerp(p,V3{x,p.y*.81f,bubble(x,p.y/waist(x)).z-.008f},t);
        };
        skin(g,graphite,10,1,[&](float v,float t){return mouth(v,.16f*t);},x>0);
        skin(g,black,10,3,[&](float v,float t) {
            V3 p = mouth(v,.16f+.84f*t);
            p.x += (x>0 ? -.039f : .011f)*t*smooth(1,.76f,v);
            return p;
        },x>0);
        skin(g,carbon,1,1,[&](float u,float v){return mouth(1,lerp(.16f,1.f,v))+V3{.006f*u,0,0};});
    }
}

void wingSocket(Geo g,Mat paint) {
    auto socket = [](float u,float v) {
        float x = lerp(trayRear,trayFront,u), y = traySpan*v;
        return V3{x,y,p1WingHeight(x,y)};
    };
    skin(g,black,3,28,[&](float u,float v){return socket(u,v)-Up*.045f;});
    for (float end : {0.f,1.f})
        skin(g,carbon,28,1,[&](float u,float v){return socket(end,u)-Up*(.045f*v);},end==0);
    skin(g,carbon,10,1,[&](float u,float v){return socket(u,1)-Up*(.045f*v);},true);
    skin(g,paint,2,28,[&](float u,float v) {
        float x = lerp(tail,trayRear,u);
        return V3{x,traySpan*v,p1WingHeight(x,traySpan*v)};
    });
}

// The low valleys run between the cockpit and the crowns of the wheel housings.
float ridge(float x) {
    return section(x,{{trayFront,traySpan},{-1.34f,.748f},{-.71f,.806f},
        {.22f,.79f},{.79f,.741f},{1.28f,.739f},{1.64f,.775f},{hood,.762f}});
}

float crown(float x) {
    if (x<=trayFront) return p1WingHeight(x,traySpan);
    return section(x,{{trayFront,p1WingHeight(trayFront,traySpan)},{-1.36f,.918f},
        {-.92f,.894f},{-.51f,.836f},{.117f,.772f},{.76f,.804f},
        {1.27f,.853f},{1.55f,.825f},{1.84f,.724f},{hood,.626f}});
}

V3 valley(float x,float t) {
    float y = lerp(waist(x),ridge(x),t);
    float hump = smooth(.764f,1.147f,x)*smooth(1.88f,1.48f,x);
    float rear = smooth(-.765f,-1.235f,x)*smooth(trayFront,-1.46f,x);
    float dip = .028f+.031f*rear-.013f*hump;
    float z = lerp(deck(x),crown(x),smooth(.085f,.995f-.203f*hump,t))
            -dip*16*t*t*(1-t)*(1-t);
    if (x < -1.55f) {
        // Morph the wing profile between the local rails, keeping both
        // endpoints on the adjoining body patches for the entire transition.
        float base = p1WingHeight(trayFront,0);
        float span = p1WingHeight(trayFront,traySpan)-base;
        float q = (p1WingHeight(trayFront,lerp(waist(trayFront),traySpan,t))-base)/span;
        z = lerp(lerp(deck(x),crown(x),q),z,smooth(trayFront,-1.55f,x));
    }
    return body(x,y,z);
}

V3 fender(float x,float t) {
    float y = ridge(x), w = width(x), z = crown(x), low = belt(x);
    V3 p = bezier({x,y,z},{x,lerp(y,w,.57f),z},{x,w-.014f,lerp(z,low,.38f)},{x,w,low},t);
    return body(x,p.y,p.z);
}

void upperShell(Geo g,Mat paint) {
    wingSocket(g,paint);
    skin(g,paint,117,12,[](float u,float v){return fender(lerp(tail,hood,u),v);});
    auto flank = [&](float a,float b,int n) {
        skin(g,paint,n,14,[&](float u,float v){return valley(lerp(a,b,u),v);});
    };
    flank(trayFront,-1.446f,12);
    flank(-.687f,cowl,47);
    flank(cowl,hood,25);

    // Deep NACA-style inlets below the buttresses with a rolled return into the throat.
    auto duct = [](float u,float v) {
        float x = lerp(-1.446f,-.687f,u);
        float inner = .18f+.105f*u;
        float outer = .675f-.276f*u*u;
        float t = v<0 ? inner*(1+v) : v>1 ? lerp(outer,1.f,v-1) : lerp(inner,outer,v);
        return valley(x,t);
    };
    auto slot = [&](float u,float v,float t) {
        return duct(u,v)-Up*((rearDuctDepth-.041f*u*u)*t);
    };
    for (float side : {0.f,1.f}) {
        skin(g,paint,22,4,[&](float u,float v){return duct(u,side*2-1+v);});
        skin(g,carbon,22,2,[&](float u,float v){return slot(u,side,v);},side>0);
        skin(g,graphite,6,2,[&](float u,float v){return slot(side,u,v);},side==0);
    }
    skin(g,black,22,6,[&](float u,float v){return slot(u,v,1);});
    for (float a : {.062f,.135f,.208f})
        skin(g,graphite,2,6,[&](float u,float v){return duct(a+.042f*u,v)-Up*(.014f+.019f*u);});
}

V3 bonnet(float x,float v) {
    float y = waist(x)*v;
    float u = (x-cowl)/(hood-cowl);
    float s = smooth(.11f,.52f,u)*smooth(.84f,.593f,u);
    float bowl = smooth(.126f,.342f,v)*smooth(.923f,.37f+.327f*u,v);
    float relief = .012f*(1-v*v)*smooth(0,.37f,u)-.104f*s*bowl;
    return body(x,y,deck(x)+relief);
}

void frontLid(Geo g,Mat paint) {
    // Sink both radiator returns into the bonnet and taper them toward the keel.
    auto cover = [&](Mat m,float a,float b,float low,float high,int n,int k) {
        skin(g,m,n,k,[&](float u,float v){return bonnet(lerp(a,b,u),lerp(low,high,v));});
    };
    cover(paint,cowl,1.655f,0,.985f,16,18);
    cover(paint,1.655f,1.721f,0,.225f,4,4);
    cover(paint,1.655f,1.721f,.717f,.985f,4,5);
    cover(paint,1.721f,hood,0,.985f,14,18);
    cover(seal,cowl,hood,.985f,1,34,1);
    auto slot = [](float u,float v,float t) {
        return bonnet(lerp(1.655f,1.721f,u),lerp(.225f,.717f,v))-Up*(.031f*t);
    };
    skin(g,black,4,10,[&](float u,float v){return slot(u,v,1);});
    for (float s : {0.f,1.f}) {
        skin(g,graphite,10,1,[&](float u,float v){return slot(s,u,v);},s==0);
        skin(g,carbon,4,1,[&](float u,float v){return slot(u,s,v);},s>0);
    }
}

void openBonnet(Geo g,Geo lid) {
    auto top = [](float u,float v) {return bonnet(lerp(cowl,hood,u),v);};
    auto backing = [&](float u,float v) {
        // Mold the inner skin around the radiator returns, with a rib on each side.
        float pocket = smooth(.43f,.52f,u)*smooth(.74f,.65f,u)
                     * smooth(.1f,.2f,v)*smooth(.83f,.75f,v);
        float rib = smooth(.06f,0,std::min(std::abs(v-.083f),std::abs(v-.875f)));
        return top(u,v)-Up*(.016f+.034f*pocket+.014f*rib*smooth(0,.1f,u)*smooth(1,.9f,u));
    };
    auto floor = [](float u,float v) {
        return V3{lerp(1.32f,2.055f,u),lerp(.335f,.229f,u)*v,.366f};
    };
    skin(lid,carbon,34,24,backing,true);
    skin(g,black,1,1,floor);
    auto rim = [&](V2 a,V2 b,int n) {
        skin(lid,seal,n,1,[&](float u,float t) {
            V2 p = lerp(a,b,u);
            return lerp(top(p.x,p.y),backing(p.x,p.y),t);
        });
        skin(g,carbon,n,1,[&](float u,float t) {
            V2 p = lerp(a,b,u);
            return lerp(top(p.x,p.y),floor(p.x,p.y),t);
        },true);
    };
    rim({0,0},{0,1},24);
    rim({0,1},{1,1},25);
    rim({1,1},{1,0},15);

    // Twin cooler cores and a triangulated brace between the suspension mounts.
    g.box({1.751f,.144f,.395f},{.398f,.234f,.09f},carbon);
    g.box({1.751f,.144f,.44f},{.367f,.205f,.008f},black);
    for (int i=0;i<12;++i)
        g.box({1.586f+.03f*i,.144f,.448f},{.01f,.197f,.012f},graphite);
    V3 mount{1.397f,.298f,.559f};
    g.cone(mount-Up*.2f,mount,.069f,.048f,carbon,16);
    g.tube(mount,mount+Up*.012f,.043f,graphite,16);
    g.tube(mount+Up*.012f,mount+Up*.022f,.016f,alloy,6);
    g.beam(mount-Up*.023f,{1.535f,0,.49f},.032f,.024f,graphite);
}

float hem(float x) {
    return .167f+.023f*smooth(-1.814f,tail,x)-.014f*smooth(1.76f,hood,x);
}

V3 flank(float x,float z) {
    float v = sat((belt(x)-z)/(belt(x)-hem(x)));
    float waistCut = smooth(-.91f,-.33f,x)*smooth(.918f,.54f,x);
    float tuck = .047f*v*v+.058f*waistCut*v;
    float roll = .024f*std::sin(Pi*v)*smooth(.89f,.5f,std::abs(x));
    return body(x,width(x)-tuck+roll,z);
}

V3 sidePanel(float x,float t) {
    return flank(x,lerp(belt(x),hem(x),t));
}

void arch(Geo g,Mat paint,float axle,float radius) {
    // Clear the 85 mm bump stop, including the swept front tread at full lock.
    float depth = axle>0 ? .466f : .627f;
    float reach = axle>0 ? .381f : .378f;
    auto rim = [&](float u,float lip) {
        float k = 2*u-1, leg = sat((std::abs(k)-.8f)*5);
        float theta = .5f*Pi*clamp(k/.8f,-1,1);
        float x = axle+(reach+.021f*leg*leg+lip)*std::sin(theta);
        float z = lerp(radius+.067f+(radius+.043f+lip)*std::cos(theta),hem(x),leg);
        V3 p = flank(x,z);
        p.y += .004f*smooth(.018f,0,lip)*(1-leg);
        return p;
    };
    // Fan the arc out to vertical jambs without subdividing the shoulder seam.
    skin(g,paint,50,9,[&](float u,float v) {
        V3 p = rim(u,.018f);
        float k = 2*u-1;
        float x = lerp(axle+.498f*k,p.x,v);
        return flank(x,lerp(belt(x),p.z,v));
    });
    skin(g,paint,50,2,[&](float u,float v){return rim(u,.018f*(1-v));});
    skin(g,paint,50,2,[&](float u,float v){
        return rim(u,0)+V3{0,-.015f*v,.003f*v*v};
    });
    // Pack rows toward the inboard wall where the body drops away from the
    // fender crown. Leave room below the rear intake floor as well.
    auto liner = [&](float u,float v) {
        V3 p = rim(u,0)+V3{0,-.015f,.003f};
        p.y = lerp(depth,p.y,(1-v)*(1-.8f*v));
        float inner = waist(p.x), outer = ridge(p.x);
        if (p.y<outer) {
            float t = sat((p.y-inner)/(outer-inner));
            float clearance = .014f+(axle<0 ? rearDuctDepth : 0.f);
            p.z = std::min(p.z,valley(p.x,t).z-clearance);
        }
        return p;
    };
    skin(g,black,50,8,liner);
    V3 foot{axle,depth,.116f};
    for (int i=0;i<50;++i) g.tri(liner(i/50.f,1),liner((i+1)/50.f,1),foot,black);
    for (float sign : {-1.f,1.f}) {
        float start = axle+sign*.498f;
        float end = axle+sign*(reach+.039f);
        auto jamb = [&](float v) {
            float x = lerp(start,end,v);
            return flank(x,lerp(belt(x),hem(end),v));
        };
        for (int i=0;i<9;++i) {
            float a = i/9.f,b = (i+1)/9.f;
            if (sign<0) std::swap(a,b);
            g.quad(jamb(a),sidePanel(start,a),sidePanel(start,b),jamb(b),paint);
        }
        V3 corner = liner(sign>0 ? 1.f : 0.f,1);
        V3 bottom{corner.x,depth,.116f};
        if (sign>0) g.tri(corner,bottom,foot,black);
        else g.tri(bottom,corner,foot,black);
    }
}

void sides(Geo g,Mat paint,const Spec& s) {
    float axle = .5f*s.wheelbase;
    arch(g,paint,axle,s.frontRadius);
    arch(g,paint,-axle,s.rearRadius);
    float jamb = axle-.498f;
    skin(g,paint,12,9,[&](float u,float v){return sidePanel(lerp(tail,-axle-.498f,u),v);});
    skin(g,paint,8,9,[&](float u,float v){return sidePanel(lerp(axle+.498f,hood,u),v);});

    // The outer door skin curls back on itself at the trailing edge of the
    // carbon scallop. A bright return lip follows the sweep of the air channel.
    auto inlet = [](float u,float v) {
        V3 upper = bezier({-.636f,0,.718f},{-.354f,0,.738f},{.411f,0,.585f},{.814f,0,.457f},u);
        V3 lower = bezier({-.286f,0,.321f},{-.057f,0,.227f},{.633f,0,.242f},{.691f,0,.405f},u);
        V3 p = lerp(upper,lower,v);
        p.x -= .158f*std::sin(Pi*v)*(1-u);
        return p;
    };
    auto edge = [&](float u,float v) {
        V3 p = inlet(u,v);
        return flank(p.x,p.z);
    };
    for (float side : {0.f,1.f}) {
        auto between = [&](float u,float v) {
            V3 p = inlet(u,side);
            float x = lerp(p.x,lerp(-jamb,jamb,u),v);
            float z = lerp(p.z,side>0 ? hem(x) : belt(x),v);
            return flank(x,z);
        };
        skin(g,paint,38,7,between,side==0);
        auto margin = [&](float v,float t) {
            V3 a = inlet(side,0), b = inlet(side,1);
            float x = lerp(inlet(side,v).x,side>0 ? jamb : -jamb,t);
            float z = lerp(lerp(a.z,b.z,v),lerp(belt(x),hem(x),v),t);
            return flank(x,z);
        };
        skin(g,paint,16,7,margin,side>0);
    }
    auto scoop = [&](float u,float v,float t) {
        V3 p = edge(u,v);
        float depth = (.149f-.109f*u)*(.71f+.29f*std::sin(v*Pi));
        p.x -= .053f*t*(1-u);
        p.y -= t*depth;
        p.z += .035f*t*std::sin(Pi*v);
        return p;
    };
    skin(g,paint,16,2,[&](float u,float v){return scoop(0,u,.135f*v);},true);
    skin(g,black,16,4,[&](float u,float v){return scoop(0,u,.135f+.865f*v);},true);
    skin(g,carbon,16,3,[&](float u,float v){return scoop(1,u,v);});
    for (float side : {0.f,1.f})
        skin(g,carbon,38,3,[&](float u,float v){return scoop(u,side,v);},side>0);
    skin(g,carbon,38,12,[&](float u,float v) {
        V3 p = scoop(u,v,1);
        p.y += .035f*std::sin(Pi*u)*std::sin(2*Pi*v);
        return p;
    });
    // Door cuts wrap around the side intake and onto the upper shoulder.
    for (float end : {0.f,1.f}) {
        auto shut = [&](float v,float offset) {
            float x = lerp(end>0 ? .801f : -.394f,end>0 ? .736f : -.178f,v)+offset;
            return flank(x,lerp(belt(x),hem(x),v))+V3{0,.002f,0};
        };
        auto gap = [&](float a,float b) {
            skin(g,seal,1,9,[&](float u,float v){return shut(lerp(a,b,v),.005f*u);});
        };
        gap(0,end>0 ? .493f : .096f);
        gap(end>0 ? .583f : .804f,1);
        float x = end>0 ? .801f : -.394f;
        skin(g,seal,1,13,[&](float u,float v) {
            return fender(x+.005f*u,v)+V3{0,.002f*v,.002f*(1-v)};
        });
        skin(g,seal,1,10,[&](float u,float v) {
            return valley(x+.005f*u,v)+Up*.002f;
        });
    }
}

float ribbon(float y) {
    return section(y,{{0,.648f},{.26f,.65f},{.394f,.651f},{.465f,.66f},
        {.543f,.69f},{.655f,.751f},{.742f,.778f},{.811f,.77f},{.867f,.737f}});
}

V3 tailEdge(float y) {
    return {tail,y,ribbon(y)+.019f};
}

V3 surround(float t) {
    float z = lerp(.756f,.19f,t);
    float y = section(z,{{.19f,.815f},{.315f,.781f},{.446f,.765f},{.51f,.78f},
        {.612f,.849f},{.703f,.887f},{.756f,.867f}});
    return {tail+.049f*smooth(.453f,.19f,z),y,z};
}

void tailCorners(Geo g,Mat paint) {
    // Roll the deck down onto the thin reveal above the tail lamps.
    skin(g,paint,28,4,[](float u,float v) {
        float y = traySpan*u;
        V3 a{tail,y,p1WingHeight(tail,y)};
        return lerp(a,tailEdge(y),v)-V3{.005f*std::sin(Pi*v),0,0};
    });
    skin(g,paint,12,4,[](float u,float v) {
        V3 a = fender(tail,u);
        V3 b = tailEdge(lerp(traySpan,.867f,u));
        return lerp(a,b,v)-V3{.005f*std::sin(Pi*v)*(1-u),0,0};
    });
    skin(g,paint,9,21,[](float u,float v) {
        V3 a = surround(v), b = sidePanel(tail,v);
        V3 p = lerp(a,b,u);
        p.x -= .033f*std::sin(Pi*u);
        p.y += .014f*std::sin(Pi*u);
        return p;
    });
}

void rearLens(Geo g,V2 a,V2 b,float width,Mat lens) {
    V2 n = right(unit(b-a));
    auto point = [&](float u,float v,float t) {
        V2 p = lerp(a,b,u)+n*((width+.014f*sat(t))*(v-.5f));
        return V3{-2.226f+.012f*t,p.x,p.y};
    };
    skin(g,lens,1,1,[&](float u,float v){return point(u,v,0);},true);
    for (float side : {0.f,1.f}) {
        skin(g,graphite,1,1,[&](float u,float v){return point(u,side,v);},side>0);
        skin(g,seal,1,1,[&](float u,float v){return point(side,u,v);},side==0);
        skin(g,carbon,1,1,[&](float u,float v){return point(u,side,1+7*v);},side>0);
        skin(g,black,1,1,[&](float u,float v){return point(side,u,1+7*v);},side==0);
    }
}

void rearOptics(Geo g) {
    auto guide = [](float u,float d,float t) {
        float y = lerp(.26f,.867f,u);
        float w = .009f+.014f*smooth(.348f,.722f,y);
        return V3{tail-d,y,ribbon(y)+w*t};
    };
    auto band = [&](float a,float b,float da,float db,Mat m) {
        skin(g,m,42,1,[&](float u,float v){return guide(u,lerp(da,db,v),lerp(a,b,v));},true);
    };
    band(-.86f,-.50f,0,.008f,ruby);
    band(-.50f,-.26f,.008f,.011f,lit(0xff0915,3));
    band(-.26f,.235f,.011f,.013f,lit(0xff2916,3));
    band(.235f,.48f,.013f,.008f,lit(0xff0717,3));
    band(.48f,.73f,.008f,0,ruby);
    rearLens(g,{.476f,.624f},{.681f,.718f},.024f,glass(0x580c15));
    rearLens(g,{.757f,.506f},{.825f,.611f},.021f,glass(0x53636b));
}

float shelf(float y) {
    return .455f+.032f*smooth(.192f,.794f,y);
}

V3 grille(float u,float v) {
    V3 a{tail,.236f+.631f*u,0};
    a.z = ribbon(a.y)-.029f;
    V3 b{tail,lerp(.173f,.772f,u),0};
    b.z = shelf(b.y);
    V3 p = lerp(a,b,v);
    float t = (.756f-p.z)/.566f;
    p.y += (surround(t).y-.014f-lerp(.867f,.772f,v))*u*u*u;
    return p;
}

void engineMesh(Geo g) {
    auto throat = [](float u,float v,float d) {
        V3 p = grille(u,v);
        p.x += .081f*d;
        return p;
    };
    for (float side : {0.f,1.f}) {
        skin(g,graphite,31,2,[&](float u,float v){return throat(u,side,v);},side>0);
        skin(g,carbon,10,2,[&](float u,float v){return throat(side,u,v);},side==0);
    }
    skin(g,black,31,10,[&](float u,float v){return throat(u,v,1);});
    skin(g,carbon,31,3,[](float u,float v){
        return lerp(tailEdge(.236f+.631f*u),grille(u,0),v);
    });
    // Bevel the shared hex edges into a recessed, dark throat.
    constexpr Mat satin = steel(0x939fa6,.39f);
    constexpr float pitch = .039f, rise = .028f;
    for (int row=0;row<10;++row) {
        float z = .472f+row*rise;
        for (int i=0;i<17;++i) {
            float y = .201f+pitch*(i+.5f*(row%2));
            if (y<.186f+.394f*(z-.455f) || y>surround((.756f-z)/.566f).y-.034f ||
                z<shelf(y)+.012f || z>ribbon(y)-.044f) continue;
            auto point = [&](int j,float size,float d) {
                V2 v = dir((j+.5f)*Pi/3);
                return V3{-2.176f+d,y+pitch/std::sqrt(3.f)*size*v.x,z+rise*(2.f/3)*size*v.y};
            };
            for (int j=0;j<6;++j) {
                V3 a = point(j,.78f,.0025f), b = point(j+1,.78f,.0025f);
                g.quad(point(j,1,0),a,b,point(j+1,1,0),satin);
                g.quad(a,point(j,.75f,.018f),point(j+1,.75f,.018f),b,seal);
            }
        }
    }
    skin(g,carbon,10,2,[](float u,float v) {
        V3 p = grille(1,u);
        return lerp(p,surround((.756f-p.z)/.566f),v);
    },true);
    for (float side : {0.f,1.f}) {
        V3 p = grille(1,side);
        float t = (.756f-p.z)/.566f;
        for (int i=0;i<5;++i) {
            float a = lerp(t,side>0 ? .32f/.566f : 0.f,i/5.f);
            float b = lerp(t,side>0 ? .32f/.566f : 0.f,(i+1)/5.f);
            if (side>0) g.tri(p,surround(a),surround(b),carbon);
            else g.tri(p,surround(b),surround(a),carbon);
        }
    }
}

void exhaust(Geo g) {
    // One rounded, tapering outlet. Its outer shield is the panel separating
    // the two banks of mesh, so there is an actual cavity behind the bezel.
    auto pipe = [](float u,float r,float x) {
        V3 p;
        if (u<.4f)
            p = bezier({x,0,.477f},{x,.117f,.477f},{x,.12f,.478f},{x,.141f,.511f},u/.4f);
        else if (u<.65f)
            p = bezier({x,.141f,.511f},{x,.176f,.566f},{x,.176f,.595f},{x,.139f,.595f},(u-.4f)/.25f);
        else
            p = bezier({x,.139f,.595f},{x,.096f,.597f},{x,.049f,.597f},{x,0,.597f},(u-.65f)/.35f);
        return V3{x,p.y*r,.537f+(p.z-.537f)*r};
    };
    auto outer = [](float u) {
        if (u<.35f) {
            V3 p = grille(0,1);
            p.y *= u/.35f;
            return p;
        }
        if (u<.7f) return grille(0,1-(u-.35f)/.35f);
        V3 p = grille(0,0);
        p.y *= (1-u)/.3f;
        return p;
    };
    skin(g,carbon,40,3,[&](float u,float v) {
        return lerp(outer(u),pipe(u,1.23f,-2.232f),v);
    },true);
    skin(g,seal,10,2,[&](float u,float v) {
        return lerp(tailEdge(.236f*u),outer(1-.30f*u),v);
    });
    auto roll = [&](Mat m,float xa,float ra,float xb,float rb) {
        skin(g,m,40,1,[&](float u,float v){return pipe(u,lerp(ra,rb,v),lerp(xa,xb,v));},true);
    };
    roll(graphite,-2.232f,1.23f,-2.237f,1.19f);
    roll(steel(0x837666),-2.237f,1.19f,-2.238f,1.10f);
    roll(black,-2.238f,1.10f,-2.243f,1.05f);
    roll(steel(0xb2a390),-2.243f,1.05f,-2.254f,1.02f);
    roll(alloy,-2.254f,1.02f,-2.253f,.95f);
    roll(steel(0x514134),-2.253f,.95f,-2.212f,.914f);
    // The inner liner starts behind the rolled heat shield, inside the single outlet.
    roll(black,-2.212f,.914f,-2.195f,.90f);
    roll(graphite,-2.195f,.90f,-2.213f,.842f);
    roll(steel(0x837666),-2.213f,.842f,-2.211f,.794f);
    roll(black,-2.211f,.794f,-2.098f,.76f);
    for (int i=0;i<40;++i)
        g.tri({-2.098f,0,.537f},pipe((i+1)/40.f,.76f,-2.098f),pipe(i/40.f,.76f,-2.098f),black);
}

float exitHeight(float y) {
    return section(y,{{0,.184f},{.238f,.21f},{.286f,.199f},{.321f,.244f},
        {.364f,.306f},{.553f,.337f},{.602f,.327f},{.696f,.195f},{.815f,.19f}});
}

V3 bumper(float u,float t) {
    V3 a = surround(lerp(.32f/.566f,1.f,t));
    float y = a.y*u;
    float x = lerp(-2.226f,-2.189f,t);
    float z = lerp(.411f+.025f*u*u,exitHeight(y),t);
    return {lerp(x,a.x,u*u*u*u),y,z};
}

void diffuser(Geo g) {
    skin(g,carbon,36,4,[](float u,float v) {
        V3 p = u<.23f ? grille(0,1) : grille((u-.23f)/.77f,1);
        if (u<.23f) p.y *= u/.23f;
        V3 q = bumper(u,0);
        V3 b = lerp(p,q,v);
        b.x -= .019f*std::sin(Pi*v)*(1-u*u);
        return b;
    });
    skin(g,carbon,48,7,bumper);
    // Recessed retroreflectors encircle the two Venturi exits.
    auto marker = [](float u,float v) {
        V3 a = bezier({0,.421f,.383f},{0,.585f,.382f},{0,.599f,.42f},{0,.644f,.328f},sat(u/.63f));
        V3 p = u<.63f ? a : lerp(a,V3{0,.706f,.211f},(u-.63f)/.37f);
        p.y += .014f*smooth(.41f,.61f,u)*v;
        p.z += .015f*smooth(.63f,.48f,u)*v;
        p.x = -.009f+bumper(p.y/.782f,sat((.431f-p.z)/(.431f-exitHeight(p.y)))).x;
        return p;
    };
    skin(g,ruby,22,2,marker,true);
    for (float side : {0.f,1.f}) {
        skin(g,seal,22,1,[&](float u,float v) {
            return marker(u,side)+V3{.028f*v,0,0};
        },side>0);
    }
    auto vent = [](float t,float u) {
        V3 a = bumper(u,1);
        V3 b{-1.76f,.92f*u,.115f};
        V3 p = lerp(a,b,t);
        p.z = lerp(a.z,b.z,t*(2-t));
        return p;
    };
    skin(g,black,7,48,vent,true);
    auto lip = [&](float u,float t) {
        V3 p = vent(0,u);
        p.x -= (.026f+.033f*smooth(.299f,.388f,p.y))*t;
        p.z -= .027f*t;
        return p;
    };
    skin(g,graphite,48,1,[&](float u,float v){return lip(u,.8f*v);});
    skin(g,graphite,48,1,[&](float u,float v){
        return lip(u,.8f+.2f*v)-Up*(.007f*v);
    });
    skin(g,carbon,48,1,[&](float u,float v){return lerp(lip(u,1)-Up*.007f,vent(.12f,u),v);});
    for (float y : {.287f,.475f,.652f,.781f}) {
        auto fin = [&](float t,float v,float side) {
            V3 p = vent(t,y/.815f);
            p.y += (.013f-.005f*t)*side+.018f*v*(1-t);
            p.z = lerp(p.z,.1f+.014f*t,v);
            p.x -= .042f*(1-t)*(1-.57f*v*v);
            return p;
        };
        for (float side : {0.f,1.f})
            skin(g,carbon,8,3,[&](float u,float v){return fin(u,v,side);},side==0);
        skin(g,graphite,2,3,[&](float u,float v){
            return fin(0,v,u)-V3{.005f*(1-std::abs(2*u-1)),0,0};
        });
        skin(g,graphite,8,1,[&](float u,float v){return fin(u,1,v);},true);
    }
    skin(g,carbon,11,3,[&](float u,float v) {
        return lerp(sidePanel(lerp(tail,-1.754f,u),1),vent(u,1),v);
    });
    skin(g,carbon,8,3,[&](float u,float v) {
        return lerp(bumper(1,1),sidePanel(tail,1),u)+V3{0,0,-.031f*v};
    });
}

void mirrors(Geo g,Mat paint) {
    // Narrow swan-neck stalks carry the two-tone pods clear of the A pillars.
    auto arm = [](float u,float v) {
        V3 p = bezier({.643f,.856f,.662f},{.62f,.953f,.684f},{.583f,.931f,.794f},{.551f,1.028f,.814f},u);
        float r = .014f+.021f*std::pow(2*u-1,4.f);
        V2 d = dir(v*Tau);
        return p+V3{r*1.31f*d.x,-r*.77f*d.y,r*.74f*d.y};
    };
    skin(g,paint,12,10,arm);
    auto pod = [](float u,float r,float x) {
        V2 d = dir(u*Tau);
        return V3{x+.025f*r*d.x,1.034f+.094f*r*d.x,.846f+.047f*r*d.y+.012f*r*d.x};
    };
    auto cap = [&](float u,float t) {
        return pod(u,std::cos(t*1.51f),.505f+.121f*std::sin(t*1.51f));
    };
    for (float i : {0.f,.5f}) {
        skin(g,i>0 ? paint : carbon,14,8,[&](float u,float v){return cap(.5f*u+i,v);});
    }
    skin(g,graphite,28,2,[&](float u,float v){return pod(u,1-.113f*v,.505f-.006f*v);},true);
    skin(g,glass(0x7c98a6,.86f),28,3,[&](float u,float v){return pod(u,.887f-.78f*v,.499f-.006f*v);},true);
    for (int i=0;i<28;++i) {
        float a = i/28.f, b = (i+1)/28.f;
        g.tri({.627f,1.034f,.846f},cap(a,1),cap(b,1),carbon);
        g.tri({.493f,1.034f,.846f},pod(b,.107f,.493f),pod(a,.107f,.493f),glass(0x7c98a6,.86f));
    }
}

void sill(Geo g) {
    auto blade = [](float u,float v) {
        float x = lerp(-.936f,.933f,u);
        V3 p = sidePanel(x,1);
        float flare = .072f*std::sin(Pi*u);
        return lerp(p,V3{x,.923f+flare*.33f,.172f+flare*.23f},v);
    };
    skin(g,carbon,38,3,blade);
    skin(g,graphite,38,1,[&](float u,float v){return blade(u,1)-Up*(.012f*v);});
    skin(g,carbon,38,2,[&](float u,float v){
        return blade(u,1)-V3{0,.021f*v,.012f+.039f*v};
    });
    skin(g,black,38,2,[&](float u,float v){
        V3 p = blade(u,1)-V3{0,.021f,.051f};
        return lerp(V3{p.x,0,.116f},p,v);
    },true);
    for (float sign : {-1.f,1.f}) {
        float depth = sign>0 ? .479f : .627f;
        float a = sign>0 ? .933f : -.936f;
        float b = sign>0 ? 1.737f : -1.734f;
        skin(g,black,1,1,[&](float u,float v){return V3{lerp(a,b,u),depth*v,.116f};},sign>0);
        skin(g,carbon,1,2,[&](float u,float v){
            return V3{a,lerp(depth,.93f,u),lerp(.116f,.167f,v)};
        },sign<0);
    }
}

// The front opening turns back on itself under the glass, leaving a narrow
// painted finger between the projector and the outer radiator intake.
V3 eyebrow(float u) {
    if (u<.72f)
        return bezier({2.134f,.539f,.446f},{2.096f,.631f,.557f},
                      {1.959f,.764f,.627f},{1.976f,.824f,.581f},u/.72f);
    return bezier({1.976f,.824f,.581f},{1.98f,.878f,.541f},
                  {2.003f,.879f,.446f},{2.048f,.825f,.389f},(u-.72f)/.28f);
}

V3 lash(float u) {
    if (u<.72f)
        return bezier({2.141f,.54f,.43f},{2.142f,.622f,.441f},
                      {2.047f,.733f,.482f},{2.043f,.786f,.478f},u/.72f);
    return bezier({2.043f,.786f,.478f},{2.048f,.827f,.475f},
                  {2.059f,.828f,.414f},{2.057f,.814f,.379f},(u-.72f)/.28f);
}

V3 snout(float y) {
    float t = y/.814f;
    float x = section(t,{{0,2.291f},{.284f,2.279f},{.62f,2.208f},{.893f,2.127f},{1,2.057f}});
    float z = section(t,{{0,.331f},{.373f,.341f},{.783f,.389f},{.943f,.441f},{1,.379f}});
    return {x,y,z};
}

void frontGlass(Geo g,Mat paint) {
    auto light = [](float u,float v) {
        V3 p = lerp(lash(u),eyebrow(u),v);
        p.x -= .038f*4*v*(1-v)*std::sin(Pi*u);
        return p;
    };
    skin(g,glass(0x10202b),25,6,light);
    auto arc = [&](float a,float b,float d,Mat m) {
        skin(g,m,25,1,[&](float u,float v) {
            V3 p = light(u,lerp(a,b,v));
            p.x += d;
            return p;
        });
    };
    arc(.009f,.067f,.007f,alloy);
    arc(.803f,.946f,.01f,lit(0xc9ecff,5));
    arc(.946f,1,.006f,graphite);
    auto projector = [&](V3 p,float r) {
        V3 axis{1,0,0};
        g.cone(p-.067f*axis,p-.013f*axis,r*1.21f,r*1.28f,graphite,20,false);
        g.cone(p-.014f*axis,p-.007f*axis,r*1.28f,r*1.15f,alloy,20,false);
        g.cone(p-.007f*axis,p,r*1.15f,.81f*r,glass(0x47637f),20,false);
        g.cone(p,p+.004f*axis,.81f*r,.66f*r,lit(0xd3edff,3),20,false);
        g.cone(p+.004f*axis,p+.008f*axis,.66f*r,.46f*r,lit(0xf9ffff,7),20);
    };
    projector({2.045f,.704f,.526f},.027f);
    projector({2.015f,.776f,.533f},.03f);
    for (int i=0;i<4;++i) {
        float t = .206f+i*.035f;
        skin(g,alloy,1,3,[&](float u,float v){
            return light(t+.016f*u,.232f+.427f*v)+V3{.009f,0,0};
        });
    }
    // Map the ridge and the curved outer wing to the same edge samples as the lens.
    auto edge = [](float u) {
        if (u<.72f) return valley(hood,lerp(.431f,1.f,u/.72f));
        return fender(hood,(u-.72f)/.28f);
    };
    skin(g,paint,25,7,[&](float u,float v) {
        V3 p = lerp(eyebrow(u),edge(u),v);
        p.x += .012f*std::sin(Pi*v)*(1-u);
        return p;
    });
    auto lip = [](float u) {return snout(lerp(.54f,.814f,u));};
    for (int i=0;i<25;++i) {
        float a = i/25.f, b = (i+1)/25.f;
        g.quad(lip(a),lip(b),lash(b),lash(a),paint);
    }
    auto inside = [&](float v) {
        if (v<.44f) return lerp(lip(0),lash(0),v/.44f);
        if (v<.55f) return lerp(lash(0),eyebrow(0),(v-.44f)/.11f);
        float x = (v-.55f)/.45f;
        return lerp(eyebrow(0),edge(0),x)+V3{.012f*std::sin(Pi*x),0,0};
    };
    auto hoodSide = [&](float u,float v) {
        V3 top = u<.6f ? bonnet(hood,u/.6f) : valley(hood,(u-.6f)*(.431f/.4f));
        V3 p = lerp(snout(.54f*u),top,v);
        V3 a = inside(v);
        p += (a-lerp(lip(0),edge(0),v))*(u*u*u);
        p.x += .026f*(1-u*u)*std::sin(Pi*v);
        return p;
    };
    for (auto band : {V2{0,.44f},V2{.44f,.55f},V2{.55f,1}}) {
        skin(g,paint,25,5,[&](float u,float v){return hoodSide(u,lerp(band.x,band.y,v));});
    }
    skin(g,seal,1,15,[&](float u,float v){
        return hoodSide(.597f+.007f*u,v)+V3{.002f,0,.001f};
    });
}

V3 outerGrille(float v) {
    return bezier({2.057f,.814f,.379f},{2.159f,.753f,.286f},
                  {2.169f,.661f,.207f},{2.173f,.687f,.153f},v);
}

V3 opening(float u,float v) {
    V3 a = snout(.814f*u), b = outerGrille(v);
    V3 p = lerp(a,V3{2.244f-.071f*u*u,.687f*u,.153f},v);
    p += (b-lerp(snout(.814f),outerGrille(1),v))*(u*u);
    return p;
}

void intakes(Geo g,Mat paint) {
    auto cove = [](float u,float v,float depth) {
        V3 p = opening(u,v);
        p.x -= (.216f-.079f*u)*depth;
        return p;
    };
    skin(g,black,24,8,[&](float u,float v){return cove(u,v,1);},true);
    for (float side : {0.f,1.f}) {
        skin(g,carbon,24,3,[&](float u,float v){return cove(u,side,v);},side==0);
    }
    skin(g,carbon,10,3,[&](float u,float v){return cove(1,u,v);},true);
    // Thin vertical core tubes sit behind the angled horizontal vanes.
    for (int i=0;i<18;++i) {
        skin(g,graphite,1,4,[&](float u,float v) {
            return cove((i+.42f+.16f*u)/18.f,v,.963f-.055f*u);
        },true);
    }
    for (int i=1;i<8;++i) {
        skin(g,graphite,18,1,[&](float u,float v) {
            return cove(u,(i+.148f*v)/8.f,.884f-.067f*v);
        },true);
    }
    // A continuous carbon bridge divides the center radiator and side ducts.
    auto bridge = [&](float u,float v) {
        float reach = lerp(.945f,.666f,smooth(0,1,v));
        float drop = .43f+.57f*smooth(.687f,.834f,u);
        V3 p = opening(u*reach,drop*v);
        p.x += .007f*std::sin(v*Pi);
        return p;
    };
    skin(g,carbon,24,8,bridge,true);
    // Roll the exposed edge into both ducts, sharing the corner of the return.
    auto fold = [](float v) {
        return v<.5f ? V3{.012f*v,0,.016f*v} : V3{.006f+.13f*(v-.5f),0,.008f};
    };
    skin(g,graphite,24,2,[&](float u,float v){
        return bridge(u,1)-fold(v);
    },true);
    skin(g,graphite,8,2,[&](float u,float v){return bridge(1,u)-fold(v);});
    auto cheek = [&](float u,float v) {
        V3 p = lerp(outerGrille(v),sidePanel(hood,v),u);
        V3 top = u<.134f ? lerp(lash(1),eyebrow(1),u/.134f) :
                            lerp(eyebrow(1),fender(hood,1),(u-.134f)/.866f);
        p += (top-lerp(lash(1),fender(hood,1),u))*(1-v);
        p.x += .036f*std::sin(Pi*u)*std::sin(Pi*v);
        return p;
    };
    skin(g,paint,10,10,cheek,true);
}

void chin(Geo g) {
    auto lip = [](float u,float t) {
        V3 a = u<=.75f ? opening(u/.75f,1) : lerp(outerGrille(1),sidePanel(hood,1),(u-.75f)*4);
        V3 b{2.334f-.35f*u*u*u,.936f*u,.147f-.009f*(1-u)};
        return lerp(a,b,t);
    };
    auto edge = [&](float u,float t) {
        return lip(u,1)-V3{.009f*t,.007f*t*u,.033f*t};
    };
    skin(g,carbon,32,3,lip,true);
    skin(g,graphite,32,1,[&](float u,float v){return edge(u,.154f*v);},true);
    skin(g,carbon,32,2,[&](float u,float v){return edge(u,.154f+.846f*v);},true);
    skin(g,black,32,3,[&](float u,float v){
        return lerp(edge(u,1),V3{1.737f,.929f*u,.116f},v);
    },true);
    skin(g,carbon,9,3,[&](float u,float v) {
        return lerp(sidePanel(lerp(1.737f,hood,u),1),lerp(V3{1.737f,.929f,.116f},edge(1,1),u),v);
    });
    g.tri(lip(1,0),edge(1,0),edge(1,1),carbon);
}

} // namespace

void p1(Geo g,const Spec& s,Mesh* looseHood) {
    Mesh right;
    Geo half{right};
    const Mat paint = lacquer(s.color);
    canopy(half,paint);
    snorkel(half);
    upperShell(half,paint);
    if (looseHood) {
        Mesh lid;
        frontLid({lid},paint);
        openBonnet(half,{lid});
        mirrorBody({*looseHood},lid);
    } else frontLid(half,paint);
    sides(half,paint,s);
    mirrors(half,paint);
    sill(half);
    tailCorners(half,paint);
    rearOptics(half);
    engineMesh(half);
    exhaust(half);
    diffuser(half);
    frontGlass(half,paint);
    intakes(half,paint);
    chin(half);
    mirrorBody(g,right);
}

} // namespace night

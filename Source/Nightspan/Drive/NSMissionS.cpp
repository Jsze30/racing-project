#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat carbon{0x1b2026,.29f,.31f};
constexpr Mat shadow{0x090d12,.59f,.08f};
constexpr Mat chrome = steel(0x50545b,.21f);
constexpr Mat alloy = steel(0xb5b7b7,.24f);
constexpr Mat red = lacquer(0xc62830);
constexpr Mat screen = glass(0x101a22,.14f);
constexpr V3 forward{1,0,0}, across{0,1,0};
constexpr float tail = -2.245f, nose = 2.348f;
constexpr float deck = -1.79f, cowl = 1.228f;

float width(float x) {
    return section(x,{{tail,.971f},{-1.64f,1.014f},{-1.37f,1.02f},{-.98f,.993f},
        {-.42f,.909f},{.05f,.89f},{.68f,.933f},{1.375f,.999f},{1.84f,.982f},{nose,.952f}});
}

float belt(float x) {
    return section(x,{{tail,.687f},{-1.85f,.745f},{-1.37f,.859f},{-.88f,.781f},
        {-.24f,.72f},{.61f,.713f},{1.375f,.829f},{1.66f,.795f},{1.925f,.668f},{nose,.474f}});
}

float sill(float x) {
    return section(x,{{tail,.147f},{-1.81f,.116f},{-.99f,.122f},{-.35f,.186f},
        {.72f,.175f},{.968f,.112f},{1.82f,.112f},{nose,.149f}});
}

// Keep the sweep out of the wheel tubs. The nose turns sharply back at the lamps.
V3 wrap(float x,float y,float z) {
    float f = sat((x-1.82f)/(nose-1.82f));
    float b = sat((-x-1.82f)/(-tail-1.82f));
    float bend = sat((y-.784f)/.187f);
    return {x-.427f*y*y*y*f*f*(1.8f-.8f*f)+.231f*b*bend*bend,y,z};
}

float rail(float x) {
    return section(x,{{tail,.62f},{deck,.61f},{-1.13f,.646f},{-.62f,.716f},
        {-.2f,.753f},{.68f,.738f},{cowl,.69f},{1.74f,.613f},{nose,.54f}});
}

float waist(float x) {
    // Carry the shoulder over the steered tire at full compression.
    return section(x,{{tail,.731f},{deck,.804f},{-1.375f,.86f},{-.84f,.843f},
        {-.44f,.803f},{.22f,.791f},{.86f,.786f},{cowl,.768f},{1.50f,.791f},
        {1.60f,.773f},{1.75f,.648f},{1.95f,.537f},{nose,.434f}});
}

float crown(float x) {
    return section(x,{{tail,.741f},{deck,.84f},{-1.38f,.948f},{-.82f,1.083f},
        {-.355f,1.148f},{-.08f,1.155f},{.225f,1.136f},{.471f,1.071f},
        {.8f,.92f},{cowl,.727f},{1.55f,.613f},{1.99f,.481f},{nose,.392f}});
}

constexpr float cowlSweep = .315f;

float station(float x,float v) {
    return x-cowlSweep*v*v*smooth(.38f,cowl,x)*smooth(1.94f,cowl,x);
}

V3 centerline(float x,float v) {
    float q = v*v;
    float amount = lerp(q,q*(.133f+.867f*q*q*q),smooth(deck,-.67f,x)*smooth(cowl,.72f,x));
    return wrap(station(x,v),rail(x)*v,lerp(crown(x),waist(x),amount));
}

V3 haunch(float x,float t) {
    float crest = section(x,{{tail,.846f},{-1.91f,.89f},{-1.43f,.927f},{-1.08f,.9f},
        {-.56f,.817f},{0,.793f},{.77f,.801f},{1.39f,.902f},{1.67f,.862f},
        {1.965f,.704f},{2.18f,.548f},{nose,.473f}});
    V3 start{station(x,1),rail(x),waist(x)};
    float end = width(start.x);
    V3 p = bezier(start,{start.x,lerp(rail(x),end,.46f),crest},
        {start.x,end-.012f,crest+.007f},{start.x,end,belt(start.x)},t);
    p.z += .031f*std::sin(t*Pi)*smooth(1.8f,1.42f,x)*smooth(.56f,1.15f,x);
    return wrap(p.x,p.y,p.z);
}

V3 flank(float x,float z) {
    float v = sat((belt(x)-z)/(belt(x)-sill(x)));
    float scoop = smooth(-.93f,-.38f,x)*smooth(1.06f,.83f,x);
    float inset = .034f*v*v + scoop*(.051f*smooth(.2f,.53f,v)+.04f*v-.016f*std::sin(Tau*v));
    float arch = smooth(.456f,.379f,std::abs(std::abs(x)-1.375f));
    float y = width(x)-inset*(1-.83f*arch);
    y -= .214f*smooth(-1.82f,tail,x)*smooth(.51f,.274f,z);
    y -= .064f*smooth(1.83f,nose,x)*smooth(.466f,.26f,z);
    V3 p = wrap(x,y,z);
    p.x += .206f*smooth(-1.82f,tail,x)*smooth(.496f,.178f,z);
    return p;
}

V3 side(float x,float v) {
    return flank(x,lerp(belt(x),sill(x),v));
}

V3 hood(float x,float v) {
    V3 p = centerline(x,v);
    float trench = smooth(1.29f,1.866f,x)*smooth(.224f,.345f,v)*smooth(.796f,.64f,v);
    p.z -= .082f*trench;
    return p;
}

float linerHeight(V3 p) {
    // Invert the swept stations at this lateral offset. The fender starts
    // at the same station as the outer edge of the detachable bonnet.
    float lo = p.x, hi = p.x+cowlSweep;
    for (int i=0;i<13;++i) {
        float x = .5f*(lo+hi);
        if (station(x,sat(p.y/rail(x)))<p.x) lo=x;
        else hi=x;
    }
    float x = .5f*(lo+hi);
    float y = rail(x);
    float v = sat(p.y/y);
    // Allow 24 mm for the bonnet ribs and 6 mm of air. Continue the
    // return under the steeper fender until it meets the original arch.
    float z = hood(x,v).z-.030f+.85f*std::max(0.f,p.y-y);
    constexpr float blend = .024f;
    float t = sat(1-std::abs(z-p.z)/blend);
    return std::min(z,p.z)-.25f*blend*t*t;
}

constexpr float frontReach = .401f, rearReach = .393f, foot = .017f;

void wheelArch(Geo g,Mat paint,float axle,float r) {
    const bool front = axle>0;
    float depth = front ? .483f : .629f;
    float reach = front ? frontReach : rearReach;
    auto lip = [&](float u) {
        float s = 2*u-1;
        float a = .5f*Pi*clamp(s/.8f,-1,1), leg = sat((std::abs(s)-.8f)*5);
        float x = axle+(reach+foot*leg)*std::sin(a);
        float z = lerp(r+.071f+(r+.029f)*std::cos(a),sill(x),leg);
        return flank(x,z);
    };
    skin(g,paint,50,8,[&](float u,float v) {
        V3 p = lip(u);
        float flare = .005f*smooth(0,.095f,u)*smooth(1,.905f,u);
        float x = p.x+(1-v)*flare*(2*u-1);
        V3 q = flank(x,lerp(belt(x),p.z,v));
        q.y += .004f*smooth(.73f,.96f,v)*std::sin(Pi*u);
        return q;
    });
    auto edge = [&](float u,float t) {
        return lip(u)+V3{0,.004f*std::sin(Pi*u)-.014f*t,.003f*t*t};
    };
    skin(g,paint,50,3,edge);
    auto liner = [&](float u,float v) {
        V3 p = edge(u,1);
        p.y = lerp(p.y,depth,v);
        if (front) p.z = linerHeight(p);
        return p;
    };
    skin(g,shadow,50,front ? 12 : 1,liner);
    for (int i=0;i<50;++i)
        g.tri(liner(float(i)/50.f,1),liner(float(i+1)/50.f,1),{axle,depth,.104f},shadow);
}

void doors(Geo g,Mat paint,float aft,float front) {
    auto cut = [](bool leading,float v) {
        return leading ? .822f-.045f*v+.031f*v*v : -.465f+.066f*v+.129f*v*v;
    };
    auto leaf = [&](float v,float x) {
        V3 p = side(x,v);
        p.y -= .027f*smooth(.445f,.79f,x)*smooth(.929f,.825f,x)*smooth(.29f,.58f,v);
        return p;
    };
    auto panel = [&](int n,auto a,auto b) {
        skin(g,paint,n,18,[&](float u,float v){return leaf(v,lerp(a(v),b(v),u));});
    };
    panel(16,[&](float){return aft;},[&](float v){return cut(false,v)-.003f;});
    panel(34,[&](float v){return cut(false,v)+.003f;},[&](float v){return cut(true,v)-.003f;});
    panel(8,[&](float v){return cut(true,v)+.003f;},[&](float){return front;});
    for (bool leading : {false,true}) {
        skin(g,shadow,2,18,[&](float u,float v) {
            return leaf(v,cut(leading,v)+.006f*(u-.5f))-.003f*std::sin(Pi*u)*across;
        });
    }
    // A hollow carbon sill returns into the door and kicks up behind the front wheel.
    auto floor = [&](float u,float v) {
        float x = lerp(aft,front,u);
        V3 p = leaf(1,x);
        float kick = smooth(.69f,.94f,x);
        return bezier(p,p+V3{0,.015f,-.051f},{x,.922f,.135f+kick*.08f},
                      {x,width(x)-.003f,.137f+kick*.32f},v);
    };
    skin(g,carbon,52,6,floor);
    for (float t : {0.f,1.f}) {
        skin(g,chrome,52,1,[&](float u,float v) {
            V3 p = floor(u,1);
            return lerp(p,V3{p.x,p.y-.008f,.105f},t*.92f+.08f*v);
        });
    }
    skin(g,carbon,52,1,[&](float u,float v) {
        V3 p = floor(u,1);
        return lerp(p,V3{p.x,p.y-.008f,.105f},.08f+.84f*v);
    });
    skin(g,shadow,52,1,[&](float u,float v) {
        V3 p = floor(u,1);
        return V3{p.x,lerp(.47f,p.y-.008f,v),.105f};
    },true);
    skin(g,chrome,14,1,[&](float u,float v) {
        return leaf(.19f+.021f*v,lerp(-.396f,-.246f,u))+.0025f*across;
    });
    skin(g,shadow,12,1,[&](float u,float v) {
        return leaf(.37f+.01f*v,lerp(.741f,front,u))+.002f*across;
    });
}

constexpr float fanX = -1.431f;
constexpr float fanZ = .933f;
constexpr float fanStart = fanX-.19f, fanEnd = fanX+.19f;

void fanWell(Geo g) {
    // Map a half circle to the rectangular opening in the glass engine cover.
    auto ring = [](float u,float r,float z) {
        V2 radial = dir(Pi*u);
        if (u==1) radial.y=0;
        return V3{fanX+r*radial.x,r*radial.y,fanZ+z-.267f*r*radial.x};
    };
    skin(g,carbon,48,4,[&](float u,float v) {
        V2 radial = dir(Pi*u);
        radial = radial/std::max(std::abs(radial.x),radial.y);
        if (u==1) radial.y=0;
        return lerp(ring(u,.143f,0),centerline(fanX+.19f*radial.x,.31f*radial.y),v);
    },true);
    auto bevel = [&](Mat m,float r0,float z0,float r1,float z1) {
        skin(g,m,48,1,[&](float u,float v){return ring(u,lerp(r0,r1,v),lerp(z0,z1,v));});
    };
    bevel(chrome,.143f,0,.137f,.004f);
    bevel(alloy,.137f,.004f,.131f,.003f);
    bevel(steel(0x847365),.131f,.003f,.129f,-.036f);
    bevel(shadow,.129f,-.036f,.127f,-.063f);
    for (int i=0;i<48;++i)
        g.tri({fanX,0,fanZ-.063f},ring(float(i)/48.f,.127f,-.063f),ring(float(i+1)/48.f,.127f,-.063f),shadow);
    for (float x : {fanStart+.021f,fanEnd-.021f}) {
        V3 p = centerline(x,.26f);
        g.tube(p-Up*.008f,p+Up*.005f,.005f,chrome,8);
    }
}

void fanRotor(Geo g) {
    const Mat magnesium = steel(0xb9a897,.32f);
    Geo rotor = g.local({fanX,0,fanZ},0,-.261f);
    rotor.tube({0,0,-.062f},{0,0,-.012f},.057f,chrome,40);
    rotor.cone({0,0,-.012f},{0,0,-.008f},.057f,.051f,magnesium,40);
    rotor.torus({0,0,-.008f},Up,.05f,.002f,alloy,40,6);
    rotor.tube({0,0,-.008f},{0,0,-.004f},.029f,carbon,24);
    rotor.cone({0,0,-.004f},{0,0,0},.021f,.018f,alloy,8);
    for (int i=0;i<8;++i) {
        auto blade = [&](float u,float v) {
            V2 d = dir(Tau*float(i)/8+.26f*u*u+v*(.69f-.19f*u));
            return V3{(.056f+.072f*u)*d,-.044f+.037f*v+.006f*std::sin(Pi*v)};
        };
        skin(rotor,magnesium,6,5,blade);
        skin(rotor,alloy,6,1,[&](float u,float v){return blade(u,1)-.003f*v*Up;});
        V2 p = .038f*dir(Tau*float(i)/8);
        rotor.tube({p,-.008f},{p,-.006f},.003f,chrome,6);
    }
}

void greenhouse(Geo g,Mat paint) {
    auto panel = [&](Mat m,int nx,int ny,float a,float b,auto from,auto to) {
        skin(g,m,nx,ny,[&](float u,float w) {
            float v = lerp(a,b,w);
            return centerline(lerp(from(v),to(v),u),v);
        });
    };
    auto at = [](float x){return [=](float){return x;};};
    auto back = [](float v){return deck+.044f*v*v;};
    auto header = [](float v){return .407f-.092f*v*v+.79f*smooth(.768f,1,v);};
    auto front = [&](float v){return header(v)+.049f;};
    auto quarter = [](float v){return -.423f-.481f*smooth(.757f,.985f,v);};
    auto pillar = [](float v){return -.396f-.109f*smooth(.758f,1,v);};
    auto rearWindow = [](float v){return -.471f-.516f*smooth(.757f,.981f,v);};
    auto bank = [&](float a,float b,int n) {
        panel(paint,12,n,a,b,at(tail),back);
        panel(carbon,1,n,a,b,back,[&](float v){return back(v)+.014f;});
    };
    auto trim = [&](float v){return back(v)+.014f;};
    bank(0,.31f,5);
    panel(carbon,5,5,0,.31f,trim,at(fanStart));
    fanWell(g);
    panel(glass(0x10171c),34,5,0,.31f,at(fanEnd),header);
    auto roof = [&](Mat m,float a,float b,int n) {
        bank(a,b,n);
        panel(m,52,n,a,b,trim,header);
    };
    roof(chrome,.31f,.327f,1);
    roof(screen,.327f,.707f,10);
    roof(carbon,.707f,.735f,1);
    roof(paint,.735f,.76f,1);
    // The narrow side glass runs to a point in the C pillar.
    auto sideWindow = [&](Mat m,float a,float b,int n) {
        panel(paint,25,n,a,b,at(tail),rearWindow);
        panel(shadow,3,n,a,b,rearWindow,quarter);
        panel(m,10,n,a,b,quarter,pillar);
        panel(chrome,1,n,a,b,pillar,[&](float v){return pillar(v)+.022f;});
        panel(m,24,n,a,b,[&](float v){return pillar(v)+.022f;},header);
    };
    sideWindow(carbon,.76f,.777f,2);
    sideWindow(screen,.777f,.967f,10);
    sideWindow(carbon,.967f,1,2);
    auto windscreen = [&](float a,float b,int n) {
        panel(a<.735f ? carbon : paint,3,n,a,b,header,front);
        panel(a<.967f ? screen : shadow,18,n,a,b,front,at(cowl-.017f));
        panel(shadow,1,n,a,b,at(cowl-.017f),at(cowl));
    };
    windscreen(0,.735f,18);
    windscreen(.735f,.76f,1);
    windscreen(.76f,.777f,2);
    windscreen(.777f,.967f,10);
    windscreen(.967f,1,2);
    // Rolled intake leading edge at the top of the windshield.
    auto scoop = [](float u,float v) {
        float x = lerp(-.475f,.488f,u);
        float y = v*lerp(.166f,.192f,u);
        float h = section(x,{{-.475f,1.132f},{-.117f,1.178f},{.198f,1.185f},{.479f,1.172f},{.488f,1.169f}});
        float fall = .011f*v*v+.051f*std::pow(v,10.f);
        return V3{x-.026f*u*v*v,y,h-fall};
    };
    skin(g,glass(0x11191d),20,14,[&](float u,float v){return scoop(.768f*u,v);});
    skin(g,paint,9,14,[&](float u,float v){return scoop(.768f+.232f*u,v);});
    auto mouth = [&](float v){return V3{.501f-.037f*v*v,.192f*v,1.095f+.004f*v*v};};
    skin(g,shadow,14,3,[&](float u,float v) {
        return lerp(mouth(u),scoop(1,u),v)-.009f*std::sin(Pi*v)*forward;
    });
    auto lip = [&](float u,float v) {
        V3 p = mouth(u);
        return bezier(p,p+V3{.011f,0,-.01f},p+V3{-.006f,0,-.027f},p+V3{-.023f,0,-.045f},v);
    };
    skin(g,paint,14,4,lip,true);
    skin(g,paint,14,2,[&](float u,float v){return scoop(1,u)+V3{.002f*v,0,-.008f*v};},true);
    skin(g,paint,9,6,[&](float u,float v) {
        V3 p = scoop(.768f+.232f*u,1);
        V3 q = v<.25f ? lerp(scoop(1,1),mouth(1),4*v) : lip(1,(v-.25f)/.75f);
        return p+q-scoop(1,1);
    });
}

void filler(Geo g) {
    // The single quick-release filler sits just ahead of the right windshield corner.
    V3 p = hood(1.342f,.708f);
    V3 x = unit(hood(1.343f,.708f)-p);
    V3 z = unit(cross(x,hood(1.342f,.709f)-p));
    Geo cap = g.local(Frame{p,x,cross(z,x),z});
    cap.cone({0,0,-.009f},{0,0,.004f},.06f,.057f,shadow,36);
    cap.torus({0,0,.004f},Up,.052f,.003f,alloy,36,6);
    cap.cone({0,0,.004f},{0,0,.006f},.049f,.045f,chrome,36);
    cap.tube({-.026f,0,.007f},{.026f,0,.007f},.005f,red,8);
}

void serviceBay(Geo g) {
    // Return into the inner walls of the wheel tubs beneath their crowns.
    skin(g,shadow,28,28,[](float u,float v) {
        float x = lerp(cowl,1.891f,u);
        float arch = smooth(1.446f,1.492f,x)*smooth(1.72f,1.668f,x);
        v *= lerp(1.f,.485f/rail(x),arch);
        V3 p = lerp(hood(x,v),centerline(x,v),smooth(1.866f,1.891f,x));
        p.x -= .002f*smooth(.06f,0,u); // Tuck under the curved windshield seal.
        float rim = smooth(0,.09f,u)*smooth(1,.91f,u)*smooth(1,.93f,v);
        float depth = lerp(.001f,.028f,smooth(.61f,.475f,p.y));
        float well = smooth(.09f,.21f,u)*smooth(.92f,.8f,u)*smooth(.477f,.407f,p.y);
        // Recess the rim below the differently tessellated cover.
        p.z = lerp(p.z-.003f-depth*rim,.31f,well);
        return p;
    });
    // Finned coolers and a V brace between the strut mounts and latch carrier.
    g.box({1.589f,.244f,.354f},{.224f,.292f,.106f},carbon);
    for (int i=0;i<10;++i)
        g.box({1.499f+.02f*i,.244f,.411f},{.009f,.26f,.009f},chrome);
    V3 mount{1.368f,.327f,.537f}, latch{1.752f,.053f,.41f};
    g.cone(mount-.234f*Up,mount,.079f,.064f,carbon,20);
    g.tube(mount,mount+.012f*Up,.054f,chrome,20);
    g.tube(mount+.012f*Up,mount+.024f*Up,.021f,red,8);
    g.box(latch-.05f*Up,{.079f,.092f,.116f},carbon);
    g.tube(mount-.018f*Up,latch,.017f,steel(0x85888c),12);
    g.tube(latch,latch+.014f*Up,.012f,alloy,6);
}

void bonnet(Geo g,Mat paint,Mesh* loose) {
    Geo lid = loose ? Geo{*loose} : g;
    // Two sunken outlets with a steep back wall and a shallow ramp to the cowl.
    auto bank = [&](float a,float b,int n) {
        auto ramp = [&](float u,float v){return hood(lerp(cowl,1.866f,u),lerp(a,b,v));};
        auto outlet = [&](float u,float v) {
            return lerp(hood(1.866f,lerp(a,b,v)),centerline(1.891f,lerp(a,b,v)),u);
        };
        const Mat finish = b==1 ? shadow : paint;
        skin(lid,finish,21,n,ramp);
        skin(lid,a==.224f ? shadow : finish,3,n,outlet);
        // Keep the shut line on the same stations as both lips of the opening.
        skin(g,shadow,2,n,[&](float u,float v) {
            return centerline(1.891f+.006f*u,lerp(a,b,v))-.0025f*std::sin(Pi*u)*Up;
        });
        skin(g,finish,16,n,[&](float u,float v) {
            return centerline(lerp(1.897f,nose,u),lerp(a,b,v));
        });
        if (!loose) return;
        // Press a pair of longitudinal ribs into the inner shell beside each duct.
        auto depth = [&](float v) {
            float t = lerp(a,b,v);
            return .01f+.014f*smooth(.055f,0,std::abs(std::min(t,1-t)-.09f));
        };
        skin(lid,carbon,21,n,[&](float u,float v){return ramp(u,v)-depth(v)*Up;},true);
        skin(lid,carbon,3,n,[&](float u,float v){return outlet(u,v)-depth(v)*Up;},true);
        skin(lid,carbon,n,1,[&](float u,float v){return ramp(0,u)-v*depth(u)*Up;});
        skin(lid,carbon,n,1,[&](float u,float v){return outlet(1,u)-v*depth(u)*Up;},true);
        if (b==1) {
            skin(lid,carbon,21,1,[&](float u,float v){return ramp(u,1)-v*depth(1)*Up;});
            skin(lid,carbon,3,1,[&](float u,float v){return outlet(u,1)-v*depth(1)*Up;});
        }
    };
    bank(0,.224f,5);
    bank(.224f,.796f,18);
    bank(.796f,.993f,5);
    bank(.993f,1,1);
    for (int i=0;i<3;++i) {
        skin(lid,chrome,1,10,[&](float u,float v) {
            V3 p = hood(1.866f,lerp(.348f,.634f,v));
            return p+V3{.005f*float(i)+.002f*u,0,.013f+.015f*float(i)+.004f*u};
        });
    }
}

void eyes(Geo g) {
    // Teardrop sockets follow the roll of each fender. The domed lens carries
    // four optical cells and a dark dividing bar between the two banks.
    auto lens = [](float a,float r,float lift) {
        float x = 2.098f-.211f*r*std::sin(a);
        float t = .389f+.331f*r*std::cos(a);
        float taper = std::pow(sat(-std::sin(a)),4.f)*r*r*r;
        t -= .199f*taper;
        return haunch(x,t)+V3{.64f,0,.77f}*lift;
    };
    auto ring = [&](Mat m,float a,float b,float h,float k) {
        skin(g,m,52,2,[&](float u,float v) {
            return lens(Tau*u,lerp(a,b,v),lerp(h,k,v));
        });
    };
    ring(carbon,1.02f,.98f,-.003f,.006f);
    ring(chrome,.98f,.939f,.006f,.007f);
    ring(shadow,.939f,.867f,.007f,.009f);
    auto dome = [&](float u,float v,float lift) {
        float r = std::sqrt(u*u+v*v);
        V3 p = lens(std::atan2(v,u),r*.867f,.009f+.033f*(1-r*r));
        return p+V3{.64f,0,.77f}*lift;
    };
    auto cover = [&](float u,float v) {
        return dome((1-.98f*v)*std::cos(u*Tau),(1-.98f*v)*std::sin(u*Tau),0);
    };
    Mat lensGlass = glass(0x1c282f,.44f);
    skin(g,lensGlass,52,9,cover);
    for (int i=0;i<52;++i)
        g.tri(dome(0,0,0),cover(float(i)/52,1),cover(float(i+1)/52,1),lensGlass);
    for (float left : {-1.f,1.f}) {
        for (float top : {-1.f,1.f}) {
            auto optic = [&](float u,float v,float lift) {
                V2 d = dir(Tau*u);
                return dome(.413f*left+.237f*v*d.x,.334f*top+.207f*v*d.y,lift);
            };
            // A dark collar and a dished reflector isolate each of the four cells.
            skin(g,carbon,16,1,[&](float u,float v){return optic(u,1.29f-.18f*v,-.001f+.008f*v);});
            skin(g,chrome,16,1,[&](float u,float v){return optic(u,1.11f-.12f*v,.007f+.001f*v);});
            skin(g,alloy,16,1,[&](float u,float v){return optic(u,.99f-.23f*v,.008f-.004f*v);});
            skin(g,Mat{0x5a788f,.12f,.52f},16,1,[&](float u,float v){return optic(u,.76f-.19f*v,.004f+.004f*v);});
            skin(g,lit(0xf3faff,6),16,2,[&](float u,float v) {
                return optic(u,.57f*(1-.95f*v),.008f+.003f*v*(2-v));
            });
        }
    }
    skin(g,chrome,24,1,[&](float u,float v){return dome(1.94f*u-.97f,.067f*v-.0335f,.002f);});
    auto blade = [](float u,float v) {
        V3 p = haunch(nose,u);
        return p+V3{.009f,0,.004f-.028f*v};
    };
    skin(g,shadow,36,3,blade,true);
    skin(g,lit(0xeaf6ff,5),32,1,[&](float u,float v) {
        return blade(.036f+.935f*u,.15f+.49f*v)+.002f*forward;
    },true);
    skin(g,chrome,36,2,[&](float u,float v){return lerp(blade(u,0),haunch(nose,u),v);});
    skin(g,carbon,36,2,[&](float u,float v){return blade(u,1)-v*.021f*forward;},true);
}

void frontBumper(Geo g,Mat paint) {
    auto arch = [](float u) {
        return V3{2.33f-.101f*u*u,.517f*u,.277f-.004f*u*u-.087f*std::pow(u,24.f)};
    };
    auto floor = [](float u){return V3{2.36f-.113f*u*u,.517f*u,.122f};};
    skin(g,paint,32,10,[&](float u,float v) {
        V3 p = centerline(nose,u), q = arch(u);
        return bezier(p,p+V3{.032f,0,-.043f},q+V3{.033f,0,.043f},q,v);
    },true);
    auto intake = [&](float u,float v,float depth) {
        V3 p = lerp(floor(u),arch(u),v);
        return lerp(p,V3{2.06f,.479f*u,.126f+.146f*v},depth);
    };
    for (float h : {0.f,1.f}) {
        skin(g,carbon,32,3,[&](float u,float v){return intake(u,h,v);},h!=0);
    }
    skin(g,shadow,1,1,[&](float u,float v){return intake(u,v,1);});
    skin(g,carbon,1,3,[&](float u,float v){return intake(1,u,v);});
    for (int i=0;i<23;++i) {
        float y = (float(i)+.46f)/23;
        skin(g,chrome,1,1,[&](float u,float v){return intake(y+.009f*u,v,.97f-.015f*u);});
    }
    for (float height : {.26f,.51f,.76f}) {
        skin(g,chrome,12,1,[&](float u,float v){
            return intake(u,height+.035f*v,.83f+.031f*v);
        });
        skin(g,carbon,12,1,[&](float u,float v){
            return intake(u,height+.035f+.024f*v,lerp(.861f,1.f,v));
        });
    }
    // A swept guide at each end carries the splitter floor up to the arch.
    auto vane = [&](float h,float depth,float face) {
        return intake(.702f+.076f*h+.028f*face,h,.092f+.104f*h+.592f*depth);
    };
    for (float face : {0.f,1.f})
        skin(g,carbon,3,2,[&](float u,float v){return vane(u,v,face);},face==1);
    skin(g,chrome,1,3,[&](float u,float v){return vane(v,0,u);});
    auto base = [](float u) {
        return bezier({2.247f,.517f,.122f},{2.219f,.754f,.118f},
            {1.982f,.908f,.106f},side(nose,1),u);
    };
    auto cheek = [&](float u,float v) {
        V3 q = base(u), p = haunch(nose,u);
        V3 c = bezier(p,p+V3{.019f,-.021f,-.121f},q+V3{-.069f,-.05f,.114f},q,v);
        V3 joint = v<.72f ? bezier(centerline(nose,1),centerline(nose,1)+V3{.032f,0,-.043f},
                                  arch(1)+V3{.033f,0,.043f},arch(1),v/.72f)
                            : lerp(arch(1),floor(1),(v-.72f)/.28f);
        c = lerp(c,joint,smooth(.24f,0,u));
        return lerp(c,side(nose,v),smooth(.74f,1,u));
    };
    skin(g,paint,28,18,cheek,true);
    auto winglet = [&](float u,float v) {
        V3 p = base(u);
        float rise = smooth(.295f,.984f,u);
        V3 upper = cheek(u,1-.824f*rise);
        return lerp(p+V3{.018f,.004f,.011f},upper+V3{.008f,.001f,.01f},v)
               + V3{.039f,.042f,0}*(std::sin(Pi*v)*rise);
    };
    skin(g,carbon,22,6,[&](float u,float v){return winglet(.31f+.69f*u,v);});
    skin(g,chrome,22,1,[&](float u,float v) {
        return winglet(.31f+.69f*u,1)-V3{.025f,.004f,.012f}*v;
    });
    auto splitter = [&](float u) {
        V3 p = u<.5f ? floor(2*u) : cheek(2*u-1,1);
        return V3{p.x+.021f,p.y*1.026f,.098f+.021f*std::pow(u,8.f)};
    };
    skin(g,carbon,60,4,[&](float u,float v) {
        V3 p = u<.5f ? floor(2*u) : cheek(2*u-1,1);
        return lerp(p,splitter(u),v);
    },true);
    skin(g,chrome,60,1,[&](float u,float v){return splitter(u)-.015f*v*Up;},true);
    skin(g,carbon,60,3,[&](float u,float v) {
        V3 p = splitter(u)-.015f*Up;
        return lerp(p,V3{1.803f,p.y,.105f},v);
    },true);
}


void bridge(Geo g,Mat paint) {
    // The airfoil grows directly out of the rear quarters, leaving the engine
    // cover visible through the slot between its two inboard vanes.
    auto wing = [](float u,float v,float underside) {
        float turn = v*v*v*v;
        float x = lerp(-2.197f,-1.89f,u)+.188f*turn;
        float y = (.877f-.023f*u)*v;
        float z = .902f-.028f*u-.018f*v*v-.054f*turn;
        float h = std::sqrt(u)*(1-u);
        return V3{x,y,z+h*(.027f-.08f*underside)-.009f*underside};
    };
    skin(g,paint,12,28,[&](float u,float v){return wing(u*u,v,0);});
    skin(g,carbon,12,28,[&](float u,float v){return wing(u*u,v,1);},true);
    for (float edge : {0.f,1.f}) {
        skin(g,paint,28,3,[&](float u,float v) {
            return wing(edge,u,v)+forward*((edge==1 ? .004f : -.003f)*std::sin(Pi*v));
        },edge==1);
    }
    skin(g,paint,12,1,[&](float u,float v){return wing(u,1,v);});
    auto fin = [&](float u,float v,float face) {
        float x = lerp(-2.18f,-1.904f,u)+.033f*(1-v);
        float y = .421f+.025f*(1-v)+face*(.004f+.006f*std::sin(Pi*u));
        return V3{x,y,lerp(crown(x)-.019f,wing(u,.48f,1).z+.002f,v)};
    };
    for (float f : {-1.f,1.f}) {
        skin(g,carbon,12,3,[&](float u,float v){return fin(u,v,f);},f>0);
    }
    for (float u : {0.f,1.f}) {
        skin(g,chrome,1,5,[&](float a,float b){return fin(u,b,2*a-1);},u==0);
    }
    for (float u : {.16f,.73f}) {
        V3 p = fin(u,.56f,1);
        g.tube(p-.002f*across,p+.001f*across,.006f,alloy,8);
    }
}

V3 valance(float u,float v) {
    float y = u*(.631f-.019f*v+.012f*v*v);
    float shoulder = smooth(.627f,.75f,u);
    float x = -2.089f-.109f*v+.053f*shoulder-.015f*std::sin(Pi*v);
    float z = lerp(.137f+.018f*u,.452f-.012f*shoulder,v);
    return {x,y,z};
}

void transom(Geo g,Mat paint) {
    auto top = [](float u) {
        return u<.7f ? centerline(tail,u/.7f) : haunch(tail,(u-.7f)/.3f);
    };
    auto edge = [](float v) {
        return bezier(valance(1,1),{-2.139f,.694f,.5f},{-2.122f,.868f,.424f},
            side(tail,.371f),v);
    };
    auto face = [&](float u,float v) {
        V3 p = top(u);
        V3 q = u<.75f ? valance(u/.75f,1) : edge((u-.75f)*4);
        V3 a = p+V3{.002f,0,-.116f}, b = q+V3{-.062f,.037f*u,.022f};
        b.x = std::max(b.x,-2.251f);
        V3 r = bezier(p,a,b,q,v);
        return lerp(r,side(tail,v*.371f),smooth(.884f,1,u));
    };
    skin(g,paint,32,14,[&](float u,float v){return face(.7f*u,v);});
    skin(g,paint,30,14,[&](float u,float v){return face(.7f+.3f*u,v);});
    skin(g,paint,22,14,[&](float u,float v) {
        V3 p = edge(u);
        V3 q = lerp(valance(1,0),side(tail,1),u);
        V3 r = bezier(p,p+V3{0,0,-.101f},q+V3{0,0,.092f},q,v);
        return lerp(lerp(r,valance(1,1-v),smooth(.34f,0,u)),
                    side(tail,lerp(.371f,1.f,v)),smooth(.72f,1,u));
    });
    skin(g,carbon,24,7,valance,true);
    // A black-chrome surround follows the taper of the diffuser.
    auto frame = [](float u,float v) {
        float x = -2.11f-.1f*u;
        return V3{x-.008f*v,.435f-.033f*u-.021f*std::pow(u,7.f)+.013f*v,.151f+.282f*u};
    };
    skin(g,chrome,16,2,frame);
    skin(g,carbon,16,1,[&](float u,float v){return frame(u,1)+forward*.06f*v;});
    skin(g,chrome,20,2,[&](float u,float v) {
        return V3{-2.21f-.008f*v,(.381f+.013f*v)*u,.433f+.009f*v-.008f*u*u};
    },true);
    // Fold each slat back into the valance, following the frame's curved ends.
    for (int i=0;i<9;++i) {
        float z = .201f+.025f*float(i);
        V3 end = frame((z-.151f)/.282f,.75f);
        auto blade = [&](float u,float depth,float rise) {
            return V3{end.x+.019f*depth,end.y*u,z+rise};
        };
        skin(g,chrome,1,1,[&](float u,float v){return blade(u,.22f*v,.006f*v);},true);
        skin(g,carbon,1,1,[&](float u,float v){return blade(u,.22f+.78f*v,.006f+.004f*v);},true);
    }
}

void tips(Geo g) {
    for (float z : {.232f,.37f}) {
        // Oblique titanium rims with a separate hot inner pipe.
        auto circle = [&](float u,float r,float depth) {
            V2 p = r*dir(Tau*u);
            return V3{-2.173f-.398f*(z-.232f+p.y)+depth,.527f+p.x,z+p.y};
        };
        auto band = [&](Mat m,float r0,float d0,float r1,float d1) {
            skin(g,m,32,1,[&](float u,float v) {
                return circle(u,lerp(r0,r1,v),lerp(d0,d1,v));
            },true);
        };
        band(carbon,.068f,.105f,.067f,.007f);
        band(chrome,.067f,.007f,.065f,.002f);
        band(alloy,.065f,.002f,.062f,-.001f);
        band(alloy,.062f,-.001f,.060f,.001f);
        band(steel(0x78655b),.060f,.001f,.059f,.01f);
        band(steel(0x453e44),.059f,.01f,.056f,.039f);
        band(chrome,.056f,.039f,.052f,.033f);
        band(shadow,.052f,.033f,.049f,.061f);
        for (int i=0;i<32;++i)
            g.tri(circle(0,0,.061f),circle(float(i+1)/32.f,.049f,.061f),circle(float(i)/32.f,.049f,.061f),shadow);
    }
}

void tailLights(Geo g) {
    auto housing = [](float u,float v,float depth) {
        float y = .414f+.494f*u+.011f*(1-2*v)*(1-u);
        float turn = smooth(.79f,.938f,y);
        float z = .685f-.035f*(y-.434f);
        float h = .038f-.029f*smooth(.088f,0,u)-.016f*turn;
        return V3{-2.256f+.091f*turn+depth,y,z-.011f+(1.9f*v-1)*h};
    };
    skin(g,glass(0x251219,.48f),36,4,[&](float u,float v){return housing(u,v,0);},true);
    for (float t : {0.f,1.f}) {
        skin(g,chrome,36,2,[&](float u,float v) {
            return housing(u,t,.006f*v)+Up*((2*t-1)*.003f*v);
        },t==1);
        skin(g,carbon,36,2,[&](float u,float v) {
            return housing(u,t,.006f+.105f*v)+Up*((2*t-1)*.003f);
        },t==1);
        skin(g,carbon,4,1,[&](float u,float v){return housing(t,u,.112f*v);},t==0);
    }
    auto filament = [&](Mat m,float a,float b,float x) {
        skin(g,m,36,1,[&](float u,float v) {
            float y = .434f+.459f*u;
            return V3{x+.091f*smooth(.79f,.938f,y),y,.685f-.016f*u+lerp(a,b,v)};
        },true);
    };
    filament(red,-.011f,.011f,-2.258f);
    filament(lit(0xff1e13,3),-.0065f,.0065f,-2.26f);
    auto inset = [&](V2 a,V2 b,float width,Mat m) {
        V2 n = right(unit(b-a));
        skin(g,m,1,1,[&](float u,float v) {
            V2 p = lerp(a,b,u)+width*(v-.5f)*n;
            return V3{-2.257f,p.x,p.y};
        },true);
    };
    inset({.544f,.661f},{.786f,.653f},.016f,glass(0x530e19));
    inset({.453f,.664f},{.525f,.662f},.015f,glass(0x626a72));
    skin(g,shadow,15,1,[&](float u,float v) {
        float x = lerp(tail,-1.767f,u);
        return flank(x,.663f+.006f*v-.021f*u)+.0018f*across;
    },true);
}

void plate(Geo g,std::string_view code) {
    Geo mount = g.local({-2.206f,0,.334f},0,.306f);
    auto rim = [](float u,float r,float depth) {
        V2 p = dir(Tau*u);
        auto corner = [](float t){return std::copysign(std::pow(std::abs(t),.19f),t);};
        return V3{depth,(.234f+r)*corner(p.x),(.072f+r)*corner(p.y)};
    };
    skin(mount,chrome,48,1,[&](float u,float v){return rim(u,.003f*v,.043f*(1-v));},true);
    skin(mount,alloy,48,1,[&](float u,float v){return rim(u,.003f-.004f*v,-.003f*v);},true);
    skin(mount,carbon,48,1,[&](float u,float v){return rim(u,-.001f-.006f*v,-.003f+.004f*v);},true);
    for (int i=0;i<48;++i)
        mount.tri({.001f,0,0},rim(float(i+1)/48.f,-.007f,.001f),rim(float(i)/48.f,-.007f,.001f),Mat{0x172633,.36f,.14f,.35f});
    mount.text({-.001f,0,-.014f},across,Up,code,.078f,lit(0xffefd4,1.55f),.6f);
    mount.text({-.001f,0,.039f},across,Up,"PORT SABLE",.026f,lit(0xb0dbea,1.1f));
    for (float s : {-1.f,1.f}) {
        V3 p{.001f,.204f*s,0};
        mount.cone(p,p-.006f*forward,.006f,.004f,alloy,8);
        mount.tube({-.003f,.094f*s,.063f},{-.003f,.154f*s,.063f},.003f,lit(0xffefd4,2),6);
    }
}


void mirrors(Geo g,Mat paint) {
    // The two stalks meet at the mounting shoe. The camera looks back through
    // a black chrome bezel under the lip of the painted shell.
    for (float s : {-1.f,1.f}) {
        skin(g,paint,7,8,[&](float u,float v) {
            V3 p = bezier({.57f,.817f,.771f},{.562f,.855f,.815f},
                          {.516f+.05f*s,.902f,.835f},{.505f+.05f*s,.948f,.87f},u);
            V2 d = dir(v*Tau);
            return p+V3{d.x*(.013f+.014f*(1-u)),.008f*d.y,-.009f*d.y};
        },true);
    }
    auto pod = [](float u,float v) {
        float a = Tau*v;
        float r = section(u,{{0,.13f},{.075f,.814f},{.242f,1},{.506f,.909f},{.85f,.494f},{1,.052f}});
        return V3{.512f-.064f*u+.115f*r*std::cos(a),.871f+.203f*u,
                  .884f+.024f*u+r*.048f*std::sin(a)};
    };
    skin(g,paint,16,12,[&](float u,float v){return pod(u,.5f*v);});
    skin(g,chrome,16,1,[&](float u,float v){return pod(u,.5f+.024f*v);});
    skin(g,paint,16,11,[&](float u,float v){return pod(u,.524f+.476f*v);});
    for (int i=0;i<24;++i) {
        g.tri({.512f,.871f,.884f},pod(0,float(i)/24.f),pod(0,float(i+1)/24.f),paint);
        g.tri({.448f,1.074f,.908f},pod(1,float(i+1)/24.f),pod(1,float(i)/24.f),paint);
    }
    V3 p{.405f,.941f,.882f};
    g.ellipsoid(p,{.021f,.053f,.028f},chrome,20,10);
    g.ellipsoid(p-.006f*forward,{.018f,.048f,.023f},glass(0x182632),20,10);
    for (float s : {-1.f,1.f}) {
        V3 a = p-.02f*forward+.016f*s*across;
        g.cone(a,a-.006f*forward,.012f,.009f,carbon,16);
        g.tube(a-.006f*forward,a-.007f*forward,.007f,glass(0x36516e),14);
    }
}

void diffuser(Geo g) {
    auto ramp = [](float u,float v) {
        V3 p = valance(v,0);
        return lerp(p,V3{-1.81f,p.y,.105f},u)+Up*(.022f*u*(u-1));
    };
    skin(g,carbon,12,20,ramp,true);
    skin(g,chrome,20,1,[&](float u,float v){return ramp(0,u)-.011f*v*Up;});
    for (float t : {.18f,.468f,.716f,.948f}) {
        auto fin = [&](float u,float v) {
            V3 p = ramp(u,t);
            p.x -= .038f*(1-u)*v;
            p.y += v*.026f*(1-u);
            p.z = lerp(p.z,.088f+.014f*u,v);
            return p;
        };
        for (float h : {0.f,1.f}) {
            skin(g,carbon,10,1,[&](float u,float v){return fin(u,v)+h*.009f*across;},h==0);
        }
        skin(g,chrome,1,1,[&](float u,float v){return fin(0,v)+u*.009f*across;});
        skin(g,carbon,10,1,[&](float u,float v){return fin(u,1)+v*.009f*across;},true);
    }
    skin(g,shadow,1,1,[](float u,float v){return V3{lerp(-1.81f,1.803f,u),.47f*v,.105f};},true);
    skin(g,shadow,1,1,[](float u,float v){return V3{lerp(-1.81f,-.965f,u),.47f+.159f*v,.105f};},true);
}

} // namespace

void missionS(Geo g,const Spec& s,Mesh* hood) {
    const Mat paint = lacquer(s.color);
    Mesh right,lid;
    Geo half{right};
    greenhouse(half,paint);
    bonnet(half,paint,hood ? &lid : nullptr);
    if (hood) serviceBay(half);
    skin(half,paint,122,20,[](float u,float v){return haunch(lerp(tail,nose,u),v);});
    const float axle = .5f*s.wheelbase;
    for (bool front : {false,true}) {
        wheelArch(half,paint,front ? axle : -axle,front ? s.frontRadius : s.rearRadius);
        float a = front ? axle+frontReach+foot : tail;
        float b = front ? nose : -axle-rearReach-foot;
        skin(half,paint,20,18,[&](float u,float v){return side(lerp(a,b,u),v);});
        skin(half,carbon,20,3,[&](float u,float v) {
            V3 p = side(lerp(a,b,u),1);
            return lerp(p,V3{p.x,front ? .475f : .632f,.106f},v);
        });
    }
    doors(half,paint,rearReach+foot-axle,axle-frontReach-foot);
    frontBumper(half,paint);
    eyes(half);
    mirrors(half,paint);
    bridge(half,paint);
    transom(half,paint);
    tips(half);
    tailLights(half);
    diffuser(half);
    mirrorBody(g,right);
    if (hood) mirrorBody({*hood},lid);
    filler(hood ? Geo{*hood} : g);
    fanRotor(g);
    plate(g,s.registration);
}

} // namespace night

#include "NSPanels.h"

namespace night {
namespace {

constexpr float bow=2.444f, stern=-2.636f, axle=1.4455f;
constexpr float hinge=.884f, latch=2.36f, floorZ=.244f, rocker=.418f;
constexpr float spring=.475f, opening=.454f, flare=.503f, ledge=.966f;
constexpr V3 forward{1,0,0}, out{0,1,0};
constexpr Mat seal=rubber(0x101216), charcoal{0x242a30,.46f,.14f};
constexpr Mat pewter=steel(0x87929a,.34f), shadow=steel(0x41494f,.39f);
constexpr Mat redLens{0x560d19,.19f,.33f}, red=lit(0xff1c13,2.65f);
constexpr Mat white=lit(0xe0f2ff,4.2f), amber=lit(0xff891d,1.05f);

// The same plan wraps the doors, bumper ends and optics. Leave both wheel cuts
// in axle coordinates. Pull in the liftgate under the latch for the plate.
V3 station(float x,float y,float z) {
    if (x>axle+flare) {
        const float setback=section(z,{{floorZ,.122f},{.35f,.058f},{.53f,.021f},{.633f,0},
            {.712f,.006f},{.811f,.03f},{.99f,.044f},{1.1f,.06f},{1.2f,.09f}});
        x-=smooth(axle+flare,bow,x)*(setback+.16f*y*y+.082f*smooth(.765f,.94f,y));
    } else if (x<-axle-flare) {
        const float pocket=.054f*smooth(.71f,.783f,z)*smooth(.996f,.944f,z)*smooth(.36f,.217f,y);
        const float setback=section(z,{{floorZ,.155f},{.368f,.087f},{.494f,.03f},{.598f,0},
            {.643f,.008f},{.688f,.043f},{.809f,.034f},{1.064f,.036f},{1.16f,.045f},{1.25f,.082f}});
        x+=smooth(-axle-flare,stern,x)*(setback+pocket+.078f*y*y+.071f*smooth(.761f,.936f,y));
    }
    return {x,y,z};
}

float breadth(float x) {
    return section(x,{{stern,.907f},{-2.49f,.944f},{-2.14f,.968f},{-axle,.982f},
        {-.94f,.967f},{-.16f,.955f},{.77f,.962f},{axle,.982f},{1.94f,.968f},
        {2.25f,.947f},{bow,.906f}});
}

float shoulder(float x) {
    return section(x,{{stern,1.183f},{-2.25f,1.185f},{-axle,1.157f},{-.31f,1.108f},
        {.66f,1.094f},{axle,1.116f},{2.04f,1.112f},{bow,1.089f}});
}

V3 flank(float x,float z) {
    // Pinch the door skins between the sill and the shoulder. Fade the press
    // out before the arch lips so their ends still meet the molded rockers.
    const float door=smooth(axle-flare,.61f,std::abs(x));
    const float tuck=section(z,{{floorZ,.092f},{.307f,.025f},{.371f,.006f},{rocker,.023f},
        {.48f,.026f+.011f*door},{.537f,.012f},{.708f,.017f+.014f*door},{.906f,.007f},{ledge,0},
        {ledge+.031f,.008f+.004f*door},{shoulder(x)-.022f,.006f},{shoulder(x),0}});
    return station(x,breadth(x)-tuck,z);
}

// Give the shut lines two dark bevels and a narrow floor following the sheet.
template<class Path>
void joint(Geo g,int steps,V3 normal,Path path) {
    skin(g,Gap,steps,3,[&](float u,float v){
        const V3 tangent=path(sat(u+.002f))-path(sat(u-.002f));
        const float bevel=sat(3*std::abs(v-.5f)-.5f);
        return path(u)+unit(cross(normal,tangent))*(.007f*(v-.5f))
            +normal*(.0015f+.002f*bevel);
    });
}

void wheelhouse(Geo g,Mat paint,float center) {
    const float depth=center>0?.466f:.64f;
    // Squared haunch, radiused upper corners, then a straight return to the sill.
    const auto arch=[&](float u,float t){
        const float c=std::cos(Pi*u),s=std::sin(Pi*u);
        const float x=center-lerp(opening,flare,t)*c*(1+.083f*s*s);
        return flank(x,spring+lerp(.418f,.467f,t)*s*(1+.155f*c*c));
    };
    skin(g,paint,36,6,[&](float u,float v){
        const V3 p=arch(u,1);
        return flank(p.x,lerp(p.z,ledge,v));
    },true);
    const auto wrap=[&](auto edge,int steps){
        const auto trim=[&](float u,float t){
            const float lip=section(t,{{0,.009f},{.14f,.0145f},{.76f,.012f},{.93f,.006f},{1,0}});
            return edge(u,t)+out*lip;
        };
        skin(g,Plastic,steps,6,trim,true);
        skin(g,seal,steps,1,[&](float u,float v){return trim(u,0)-out*(.033f*v);});
        skin(g,Hollow,steps,1,[&](float u,float v){
            V3 p=trim(u,0)-out*.033f;
            p.y=lerp(p.y,depth,v);
            return p;
        });
    };
    wrap(arch,36);
    for (float end:{0.f,1.f}) {
        wrap([&](float u,float t){
            return flank(arch(end,t).x,lerp(floorZ,spring,end>0?1-u:u));
        },5);
    }
    const auto inside=[&](float u){V3 p=arch(u,0); p.y=depth; return p;};
    const V3 hub{center,depth,spring};
    for (int i=0;i<36;++i) g.tri(hub,inside(i/36.f),inside((i+1)/36.f),Hollow);
    g.quad(inside(0),inside(1),{center+opening,depth,floorZ},{center-opening,depth,floorZ},Hollow);
    skin(g,Hollow,1,1,[&](float u,float v){
        return V3{center+opening*(2*u-1),v*depth,floorZ};
    },true);
    for (float end:{0.f,1.f}) skin(g,Hollow,1,1,[&](float u,float v){
        const float x=center+lerp(opening,flare,u)*(end>0?1:-1);
        return V3{x,v*flank(x,floorZ).y,floorZ};
    },end>0);
}

void sides(Geo g,Mat paint) {
    for (float x:{-axle,axle}) wheelhouse(g,paint,x);
    for (auto [a,b]:{V2{stern,-axle-flare},V2{-axle+flare,axle-flare},V2{axle+flare,bow}}) {
        const int n=a==stern || b==bow?16:22;
        for (auto [z0,z1]:{V2{floorZ,rocker},V2{rocker,.537f},V2{.537f,ledge}}) {
            skin(g,z0==floorZ?Plastic:paint,n,7,[&](float u,float v){
                return flank(lerp(a,b,u),lerp(z0,z1,v));
            },true);
        }
        skin(g,Hollow,n,9,[&](float u,float v){
            const float x=lerp(a,b,u);
            return station(x,flank(x,floorZ).y*v,floorZ);
        },true);
    }
    // The shoulder turns up under the handles and leads into the rear lamps.
    for (auto [a,b]:{V2{stern,-axle-flare},V2{-axle-flare,-axle+flare},
                    V2{-axle+flare,axle-flare},V2{axle-flare,axle+flare},V2{axle+flare,bow}}) {
        const bool wheel=a==-axle-flare || a==axle-flare;
        const auto upper=[&](float u,float v){
            const float c=std::cos(Pi*u),s=std::sin(Pi*u);
            const float x=wheel?(a+flare)-flare*c*(1+.083f*s*s):lerp(a,b,u);
            return flank(x,lerp(ledge,shoulder(x),v));
        };
        const int n=wheel?36:22;
        skin(g,paint,n,2,[&](float u,float v){return upper(u,.18f*v);},true);
        skin(g,paint,n,5,[&](float u,float v){return upper(u,.18f+.82f*v);},true);
    }
    skin(g,pewter,24,3,[](float u,float v){
        const float x=lerp(-.92f,.919f,u);
        return flank(x,.354f+.026f*v+.012f*u)+out*(.004f+.003f*std::sin(Pi*v));
    },true);
    joint(g,24,out,[](float u){return flank(lerp(-.874f,.782f,u),rocker);});
    for (float seam:{-.29f,.818f}) {
        joint(g,24,out,[&](float u){
            const float x=seam+.026f*std::sin(Pi*u)-.036f*smooth(.13f,0,u);
            return flank(x,lerp(rocker,shoulder(x),u));
        });
    }
    // The rear door curves over the wheel to reach the third window.
    joint(g,36,out,[](float u){
        const float x=section(u,{{0,-.874f},{.11f,-.915f},{.43f,-.958f},{.64f,-1.033f},
            {.78f,-1.159f},{.88f,-1.31f},{1,-1.38f}});
        const float z=section(u,{{0,rocker},{.11f,.47f},{.43f,.664f},{.64f,.821f},
            {.78f,.938f},{.88f,1.011f},{1,shoulder(x)}});
        return flank(x,z);
    });
    for (float x:{-.106f,-1.145f}) {
        const V3 grip=flank(x,shoulder(x)-.066f);
        g.ellipsoid(grip,{.095f,.008f,.031f},charcoal,16,6);
        for (float d:{-.082f,.082f}) g.ellipsoid(grip+V3{d,.012f,0},{.023f,.023f,.017f},paint,10,6);
        g.ellipsoid(grip+out*.03f,{.103f,.016f,.017f},paint,16,6);
        skin(g,pewter,8,1,[&](float u,float v){
            const float t=1.54f*(u-.5f);
            return grip+V3{.103f*t,.031f+.016f*std::sqrt(1-t*t),.007f*(v-.5f)};
        },true);
        g.box(grip+V3{.058f,.044f,0},{.014f,.006f,.009f},Black);
    }
}

// The quarter glass climbs onto a broad D pillar. The windshield and rear
// window share their outermost curve with the ends of the side glazing.
V3 waist(float x) {
    const float y=section(x,{{stern,.811f},{-2.19f,.885f},{-1.15f,.901f},
        {-.29f,.89f},{.595f,.871f},{hinge,.751f}});
    const float z=section(x,{{stern,1.219f},{-2.21f,1.237f},{-1.42f,1.208f},
        {-.29f,1.159f},{.54f,1.135f},{hinge,1.168f}});
    return station(x,y,z);
}

V3 roof(float u,float v) {
    const float x=lerp(-2.304f+.106f*v*v,.276f-.107f*v*v,u);
    const float y=v*(.731f+.026f*std::sin(Pi*u)-.034f*u);
    const float z=section(u,{{0,1.725f},{.19f,1.752f},{.53f,1.761f},{.82f,1.753f},{1,1.724f}});
    return {x,y,z-.026f*v*v-.024f*std::pow(v,10.f)};
}

V3 glassArc(V3 base,V3 top,float t,float lateral) {
    return lerp(base,top,t)+V3{0,.043f*lateral,.068f}*(t*(1-t));
}

V3 screen(bool front,float u,float v) {
    const V3 base=front ? V3{hinge+.13f*(1-v*v),.751f*v,1.197f-.029f*v*v}
                        : station(stern,.811f*v,1.231f-.012f*v*v);
    return glassArc(base,roof(front?1:0,v),u,v);
}

V3 window(float x,float v) {
    const float u=section(x,{{stern,0},{-2.267f,.057f},{-1.38f,.348f},{-.29f,.801f},{hinge,1}});
    return glassArc(waist(x),roof(u,1),v,1);
}

V3 bonnet(float x,float v) {
    const float width=section(x,{{hinge,.751f},{1.4f,.737f},{2.09f,.691f},{latch,.636f},{bow,.6f}});
    const float top=section(x,{{hinge,1.197f},{1.28f,1.199f},{1.862f,1.178f},{latch,1.13f},{bow,1.108f}});
    const float fold=smooth(hinge,1.351f,x)*smooth(bow,2.16f,x);
    const float rib=section(v,{{0,0},{.48f,-.005f},{.73f,.013f},{.79f,.016f},{.9f,-.003f},{1,0}});
    return station(x+.13f*(1-v*v)*smooth(1.41f,hinge,x),width*v,top-.029f*v*v+fold*rib);
}

V3 wing(float x,float v) {
    const V3 inside=x<=hinge?waist(x):bonnet(x,1);
    const float y=lerp(inside.y,breadth(x),v);
    const float z=lerp(inside.z,shoulder(x),v*v)
        +(.009f+.027f*smooth(.46f,1.41f,x)*smooth(bow,2.12f,x))*std::sin(Pi*v);
    return station(x,y,z);
}

void shoulders(Geo g,Mat paint) {
    for (auto [a,b]:{V2{stern,-2.267f},V2{-2.267f,-1.38f},V2{-1.38f,-.29f},
            V2{-.29f,.818f},V2{.818f,hinge},V2{hinge,latch},V2{latch,bow}}) {
        skin(g,paint,int((b-a)*20)+3,8,[&](float u,float v){
            return wing(lerp(a,b,u),v);
        });
    }
    for (float x:{-1.38f,-.29f,.818f}) joint(g,10,unit(Up+out),[&](float u){return wing(x,u);});
    skin(g,paint,4,16,[](float u,float v){return bonnet(lerp(latch,bow,u),v);});
}

// Keep the black frit on the outside of each pane. A folded return runs from
// the painted jamb into the rubber and then down to the recessed glass.
void glazing(Geo g,Mat paint) {
    for (bool front:{true,false}) {
        const auto band=[&](float a,float b,float c,float d,Mat m,int n,int k){
            skin(g,m,n,k,[&](float u,float v){
                return screen(front,lerp(a,b,u),lerp(c,d,v));
            },front);
        };
        band(0,.085f,0,.948f,Black,2,16);
        band(.085f,.94f,0,.948f,clear(front?73:125),12,16);
        band(.94f,1,0,.948f,Black,2,16);
        band(0,1,.948f,.975f,Black,16,1);
        band(0,1,.975f,1,front?paint:Black,16,2);
        joint(g,16,unit(Up+(front?forward:-forward)),[&](float u){return screen(front,u,.964f);});
    }
    const auto pane=[&](float a,float b,Mat m){
        const bool glassPanel=m.surface==Surface::Pane;
        const int n=int((b-a)*18)+2;
        const auto sample=[&](float u,float v){
            const float x=lerp(a,b,u);
            const float bottom=.049f+.085f*smooth(-1.993f,-2.31f,x);
            const float top=.89f-.055f*smooth(-1.984f,-2.328f,x)-.043f*smooth(.201f,.87f,x);
            return window(x,lerp(bottom,top,v));
        };
        const auto inset=[&](float u,float v){return sample(u,v)-out*.008f;};
        if (glassPanel) {
            skin(g,m,n,10,inset,true);
            for (float end:{0.f,1.f}) {
                skin(g,seal,n,1,[&](float u,float v){return sample(u,end)-out*(.008f*v);},end==0);
                skin(g,seal,10,1,[&](float u,float v){return sample(end,u)-out*(.008f*v);},end>0);
            }
        } else skin(g,m,n,10,sample,true);
        for (float end:{0.f,1.f}) {
            const auto rim=[&](float u,float v){return lerp(sample(u,end),window(lerp(a,b,u),end),v);};
            const bool pillar=a==stern || b==hinge;
            skin(g,pillar?paint:Black,n,1,[&](float u,float v){return rim(u,.34f*v);},end>0);
            skin(g,pillar || end>0?paint:pewter,n,2,[&](float u,float v){return rim(u,.34f+.66f*v);},end>0);
        }
    };
    pane(stern,-2.267f,paint);
    pane(-2.267f,-2.226f,Black);
    pane(-2.226f,-1.456f,clear(132));
    pane(-1.456f,-1.319f,Black);
    pane(-1.319f,-.365f,clear(113));
    pane(-.365f,-.216f,Black);
    pane(-.216f,.748f,clear(84));
    pane(.748f,.818f,Black);
    pane(.818f,hinge,paint);
    for (float x:{-1.38f,-.29f,.818f}) joint(g,15,out,[&](float v){return window(x,v);});
    for (float x:{-1.38f,-.29f}) {
        const V3 a=window(x,.015f)-out*.042f,b=window(x,.96f)-out*.042f;
        g.beam(a,b,.087f,.055f,Lining);
    }
    for (int i=0;i<9;++i) skin(g,Mat{0x50423b,.62f},1,16,[&](float u,float v){
        return screen(false,.183f+.082f*i+.004f*u,.948f*v)-forward*.002f;
    });
    // Wiper arms sit in the cowl recess when parked.
    const V3 foot=screen(true,.036f,.748f);
    g.tube(foot-Up*.006f,foot+Up*.023f,.021f,Black,10);
    g.beam(foot+Up*.018f,screen(true,.099f,.485f)+Up*.014f,.016f,.012f,Black);
    for (int i=0;i<7;++i) {
        const auto blade=[](int j){return screen(true,.093f+.002f*j,.097f+.107f*j)+Up*.01f;};
        g.beam(blade(i),blade(i+1),.017f,.014f,seal);
    }
}

void roofSkin(Geo g,Mat paint) {
    // Two panes separated by a transverse roof bow, with a painted cargo roof.
    for (auto [a,b]:{V2{0,.247f},V2{.247f,.267f},V2{.267f,.571f},V2{.571f,.60f},
                    V2{.60f,.906f},V2{.906f,.924f},V2{.924f,1}}) {
        const int n=int(21*(b-a))+2;
        const Mat finish=a==.267f || a==.60f?clear(164):a==0 || b==1?paint:Black;
        skin(g,finish,n,9,[&](float u,float v){return roof(lerp(a,b,u),.735f*v);});
        skin(g,a==0 || b==1?paint:Black,n,1,[&](float u,float v){return roof(lerp(a,b,u),.735f+.026f*v);});
        skin(g,paint,n,7,[&](float u,float v){return roof(lerp(a,b,u),.761f+.239f*v);});
    }
    joint(g,26,Up,[](float u){return roof(u,.938f);});
    // Hollow raised rails with three cast feet on each side.
    const auto rail=[](float u,float v) {
        const V3 p=roof(.056f+.847f*u,.874f);
        const float lift=.053f-.032f*(smooth(.131f,0,u)+smooth(.87f,1,u));
        return p+V3{0,.023f*std::cos(Tau*v),lift+.016f*std::sin(Tau*v)};
    };
    skin(g,pewter,28,10,rail,true);
    for (float u:{0.f,.504f,1.f}) {
        const V3 p=roof(.056f+.847f*u,.874f);
        const V3 q=rail(u,.25f);
        g.ellipsoid(lerp(p,q,.32f),{.081f,.034f,.66f*(q.z-p.z)},Black,14,8);
    }
    for (float end:{0.f,1.f}) {
        const V3 p=(rail(end,0)+rail(end,.5f))*.5f;
        for (int i=0;i<10;++i) {
            const float a=i*.1f,b=a+.1f;
            g.tri(p,rail(end,end>0?a:b),rail(end,end>0?b:a),shadow);
        }
    }
}

void mirror(Geo g,Mat paint) {
    const V3 base=wing(.681f,.42f);
    g.ellipsoid(base,{.075f,.039f,.031f},Black,12,6);
    g.beam(base,{.617f,.997f,1.225f},.056f,.057f,Black);
    g.beam({.617f,.994f,1.223f},{.581f,1.041f,1.266f},.056f,.063f,Black);
    const V3 hub{.514f,1.086f,1.299f};
    const auto shell=[&](float u,float v) {
        const float c=std::cos(Tau*v),s=std::sin(Tau*v);
        const float r=std::sqrt(1-.995f*u*u);
        return hub+V3{.158f*u+.026f*c*r,.111f*c*r*(1+.25f*s*s),
            (.071f*s*(1+.22f*c*c)+.011f*c)*r};
    };
    for (float start:{0.f,.5f}) skin(g,start==0?paint:Black,10,12,[&](float u,float v){
        return shell(u,start+.5f*v);
    },true);
    skin(g,seal,24,2,[&](float u,float v){
        return lerp(shell(0,u),hub,.102f*v)-forward*(.005f*std::sin(Pi*v));
    },true);
    for (int i=0;i<24;++i) {
        const float a=i/24.f,b=(i+1)/24.f;
        g.tri(hub-forward*.003f,lerp(shell(0,b),hub,.102f),lerp(shell(0,a),hub,.102f),glass(0x9bb4be,.78f));
        g.tri(hub+forward*.159f,shell(1,a),shell(1,b),Black);
    }
    skin(g,amber,10,2,[&](float u,float v){
        return shell(.095f+.82f*u,.979f+.018f*v)+V3{.002f,.003f,0};
    },true);
}

void hoodPanel(Geo g,Mat paint) {
    const auto skinPoint=[](float u,float v){return bonnet(lerp(hinge,latch,u),v);};
    const auto back=[&](float u,float v){
        return skinPoint(u,v)-Up*(.022f+.017f*std::sin(Pi*u)*(1-v*v));
    };
    skin(g,paint,26,20,skinPoint);
    skin(g,Lining,26,10,back,true);
    for (float end:{0.f,1.f}) {
        skin(g,seal,20,1,[&](float u,float v){return lerp(skinPoint(end,u),back(end,u),v);},end>0);
        joint(g,20,Up,[&](float u){return skinPoint(end,u);});
    }
    skin(g,seal,26,1,[&](float u,float v){return lerp(skinPoint(u,1),back(u,1),v);});
    joint(g,26,Up,[&](float u){return skinPoint(u,1);});
    for (float end:{.12f,.87f}) for (int i=0;i<6;++i) {
        const auto stiffener=[&](float u){return back(lerp(end,.51f,u),lerp(.84f,.13f,u));};
        g.beam(stiffener(i/6.f),stiffener((i+1)/6.f),.036f,.019f,charcoal);
    }
}

void engineBay(Geo g) {
    // Close off the exposed fenders above the tubs. Keep the six runners
    // and the accessory belt on the sprung body when the lid breaks loose.
    const auto wall=[](float u,float v,float t){
        const V3 top=bonnet(lerp(hinge,latch,u),v);
        return lerp(top,V3{1.099f+1.061f*u,.435f*v,.648f},t);
    };
    for (float end:{0.f,1.f}) {
        skin(g,charcoal,20,3,[&](float u,float v){return wall(end,u,.053f+.947f*v);},end==0);
        skin(g,seal,20,1,[&](float u,float v){return wall(end,u,.053f*v);},end==0);
    }
    skin(g,charcoal,26,3,[&](float u,float v){return wall(u,1,.053f+.947f*v);},true);
    skin(g,seal,26,1,[&](float u,float v){return wall(u,1,.053f*v);},true);
    g.box({1.63f,.2175f,.63f},{1.07f,.435f,.04f},Hollow);
    g.box({1.605f,.17f,.789f},{.523f,.34f,.292f},shadow);
    g.box({1.592f,.081f,.99f},{.557f,.162f,.149f},Black);
    for (float y:{.025f,.053f,.081f})
        g.beam({1.374f,y,1.066f},{1.794f,y,1.066f},.009f,.008f,pewter);
    for (int i=0;i<3;++i) {
        const float x=1.428f+i*.165f;
        g.tube({x,.131f,1.022f},{x,.252f,.979f},.049f,pewter,10);
        g.tube({x,.252f,.979f},{x,.312f,.87f},.049f,pewter,10);
        g.tube({x,.308f,.871f},{x,.343f,.694f},.032f,steel(0x8a7764),10);
        g.tube({x,.22f,1.012f},{x,.22f,1.043f},.009f,Bright,6);
    }
    for (V3 p:{V3{1.895f,.093f,.839f},V3{1.895f,.237f,.789f}}) {
        g.tube(p-forward*.038f,p,.078f,seal,14);
        g.tube(p,p+forward*.006f,.063f,pewter,14);
        g.tube(p,p+forward*.012f,.015f,Black,6);
    }
    g.box({1.276f,.308f,.918f},{.192f,.176f,.193f},Black);
    g.tube({1.252f,.326f,1.016f},{1.252f,.326f,1.046f},.043f,steel(0xb28d46),10);
    g.box({2.082f,.199f,.838f},{.081f,.398f,.357f},charcoal);
    for (int i=0;i<8;++i)
        g.box({2.072f,.025f+.05f*i,1.018f},{.069f,.013f,.01f},shadow);
    g.beam({1.096f,.433f,1.028f},{1.934f,.431f,.989f},.057f,.032f,shadow);
    g.tube({1.351f,.463f,1.026f},{1.351f,.463f,1.099f},.073f,charcoal,12);
    g.tube({1.351f,.463f,1.099f},{1.351f,.463f,1.114f},.021f,Bright,6);
}

float grilleEdge(float z) {
    return section(z,{{floorZ,.595f},{.377f,.595f},{.517f,.533f},{.665f,.428f},
        {.72f,.478f},{.912f,.54f},{1.014f,.545f},{1.055f,.509f}});
}

// Split the fascia at the openings. Only the rolled lip, its returns and the
// heat exchanger span each cut. The wing meets the last row along its full arc.
void fascia(Geo g,Mat paint,bool front) {
    const float x=front?bow:stern;
    const auto strip=[&](float a,float b,Mat m,bool open=false){
        const int n=int((b-a)*55)+2;
        if (!open) skin(g,m,16,n,[&](float u,float v){
            const float z=lerp(a,b,v);
            return station(x,grilleEdge(z)*u,z);
        },!front);
        skin(g,front && a==.893f?Black:m,16,n,[&](float u,float v){
            const float z=lerp(a,b,v);
            return station(x,lerp(grilleEdge(z),flank(x,z).y,u),z);
        },!front);
    };
    strip(floorZ,.377f,Plastic);
    strip(.377f,.517f,Plastic,front);
    strip(.517f,.665f,paint);
    if (front) {
        strip(.665f,.893f,paint,true);
        strip(.893f,1.055f,paint,true);
    } else {
        strip(.665f,.71f,paint);
        strip(.71f,.996f,paint);
        strip(.996f,1.161f,paint);
    }
    const float z=front?1.055f:1.161f;
    for (bool outer:{true,false}) skin(g,paint,16,3,[&](float u,float v){
        const V3 top=outer?wing(x,u):front?bonnet(bow,u):screen(false,0,u);
        const float y=outer?lerp(grilleEdge(z),flank(x,z).y,u):grilleEdge(z)*u;
        return station(x,lerp(y,top.y,v),lerp(z,top.z,v));
    },!front);

    const auto shield=[&](float u,float v){
        const float y=(front?.65f:.542f)*u;
        const float low=.255f+.028f*smooth(.63f,1,u);
        const float high=.34f+.058f*smooth(.57f,1,u);
        return station(x,y,lerp(low,high,v))+forward*((front?1:-1)*(.009f+.008f*std::sin(Pi*v)));
    };
    skin(g,pewter,19,6,shield,!front);
    for (float end:{0.f,1.f}) skin(g,shadow,19,1,[&](float u,float v){
        return shield(u,end)+forward*((front?-1:1)*.017f*v);
    },front==(end==0));
    for (int i=0;i<3;++i) skin(g,shadow,2,5,[&](float u,float v){
        return shield(.085f+.198f*i+.018f*u,.087f+.67f*v)+forward*(front?.004f:-.004f);
    },!front);
    for (float y:{.314f,.757f}) {
        const V3 axis=unit(V3{front?1.f:-1.f,.27f*y,0});
        const V3 p=station(x,y,.579f);
        g.tube(p-axis*.003f,p+axis*.004f,.014f,seal,10);
        g.tube(p+axis*.004f,p+axis*.006f,.011f,paint,10);
    }
}

void grille(Geo g,bool upper) {
    const float lo=upper?.665f:.377f,hi=upper?1.055f:.517f;
    const auto well=[&](float u,float v,float t){
        const float z=lerp(lo,hi,lerp(v,.5f,.139f*t));
        return station(bow,u*grilleEdge(z)*(1-.067f*t),z)-forward*(.106f*t);
    };
    const auto border=[&](float u,float v,float t){
        return well(u*(1-.037f*t),lerp(v,.5f,(upper?.097f:.155f)*t),0)
            +forward*(.008f*std::sin(Pi*t));
    };
    const Mat trim=upper?pewter:charcoal;
    for (float end:{0.f,1.f}) {
        skin(g,trim,16,4,[&](float u,float v){return border(u,end,v);},end>0);
        skin(g,charcoal,16,1,[&](float u,float v){return lerp(border(u,end,1),well(u,end,1),v);},end>0);
    }
    skin(g,trim,16,4,[&](float u,float v){return border(1,u,v);});
    skin(g,charcoal,16,1,[&](float u,float v){return lerp(border(1,u,1),well(1,u,1),v);});
    skin(g,Hollow,16,10,[&](float u,float v){return well(u,v,1);});
    for (int i=0;i<15;++i) {
        const float u=(i+.5f)/15;
        skin(g,charcoal,1,8,[&](float a,float b){return well(u+.011f*a,b,.83f);});
    }
    const int rows=upper?5:2;
    for (int i=0;i<rows;++i) {
        const float z=(i+.5f)/rows;
        const auto vane=[&](float u,float v){
            return well(.969f*u,z+(.27f*v-.14f+.108f*smooth(.22f,.97f,u))/rows,.302f-.087f*v);
        };
        skin(g,shadow,14,2,vane);
        skin(g,upper?pewter:charcoal,14,1,[&](float u,float v){
            return vane(u,1)-forward*(.026f*v)+Up*(.005f*v);
        });
    }
}

void headlights(Geo g,const Spec& s) {
    const auto optic=[](float u,float v,float lift){
        const float z=lerp(.893f,1.055f,v);
        const float y=lerp(grilleEdge(z),flank(bow,z).y,u);
        return station(bow,y,z)+forward*lift;
    };
    skin(g,shadow,20,5,[&](float u,float v){return optic(.032f+.919f*u,.077f+.882f*v,.006f);});
    skin(g,Black,20,5,[&](float u,float v){return optic(.044f+.894f*u,.116f+.815f*v,.01f);});
    // A single light guide steps down at its outer end to frame two projectors.
    skin(g,white,20,1,[&](float u,float v){
        return optic(.052f+.847f*u,.796f-.096f*smooth(.74f,1,u)+.101f*v,.019f);
    });
    skin(g,white,2,5,[&](float u,float v){
        return optic(.787f+.063f*u+.048f*v,.171f+.528f*v,.021f);
    });
    skin(g,white,6,1,[&](float u,float v){return optic(.519f+.293f*u,.171f+.076f*v,.019f);});
    for (bool main:{false,true}) {
        const V3 axis=unit(V3{1,main?.235f:.16f,.086f});
        const V3 lens=main?s.head:optic(.298f,.469f,.029f);
        const float r=main?.044f:.036f;
        g.cone(lens-axis*.02f,lens,r+.006f,r,Black,16,false);
        g.torus(lens,axis,r,.003f,pewter,16,5);
        g.cone(lens,lens-axis*.008f,r,.68f*r,Bright,16,false);
        g.cone(lens-axis*.008f,lens+axis*.003f,.68f*r,.56f*r,glass(0x7092ad),16,false);
        g.tube(lens+axis*.003f,lens+axis*.007f,.56f*r,white,16);
    }
    // The smoked end of the housing narrows to a point behind the side marker.
    const auto marker=[](float u,float v,float lift){
        const float x=lerp(2.073f,bow,u);
        return flank(x,lerp(1.015f-.122f*u,1.033f+.022f*u,v))+out*lift;
    };
    skin(g,Black,14,6,[&](float u,float v){return marker(u,v,.004f);},true);
    skin(g,shadow,12,3,[&](float u,float v){return marker(.081f+.919f*u,.354f+.5f*v,.007f);},true);
    skin(g,amber,12,1,[&](float u,float v){return marker(.113f+.887f*u,.585f+.157f*v,.01f);},true);
    for (int i=0;i<6;++i) skin(g,Mat{0xb97123,.27f,.27f},1,1,[&](float u,float v){
        return marker(.425f+.083f*i+.052f*u,.387f+.14f*v,.01f);
    },true);
    // Recessed low-speed corner lights in a separate folded surround.
    const auto pod=[](float u,float v,float lift){
        const float y=.678f+.158f*u+.029f*v;
        return station(bow,y,.483f+.238f*v+.018f*u)+forward*lift;
    };
    skin(g,charcoal,9,9,[&](float u,float v){return pod(u,v,.009f);});
    skin(g,Hollow,8,8,[&](float u,float v){return pod(.112f+.8f*u,.08f+.864f*v,.015f);});
    skin(g,pewter,7,1,[&](float u,float v){return pod(.074f+.926f*u,.047f+.052f*v,.018f);});
    for (int i=0;i<3;++i) {
        const float u=.202f+.208f*i;
        skin(g,shadow,2,2,[&](float a,float b){return pod(u+.202f*a,.275f+.264f*b,.021f);});
        skin(g,white,2,1,[&](float a,float b){return pod(u+.162f*a,.378f+.075f*b,.025f);});
    }
}

// The high red rail turns down through the rear corner. Three separate brake
// cells fill the turn while the short clear strip sits inside the tailgate.
V3 tail(float y,float z,float lift) {
    return station(stern,y,z)-forward*lift;
}

void rearLights(Geo g) {
    const auto lamp=[](float u,float v,float lift){
        const float y=lerp(.325f,.895f,u);
        const float low=section(u,{{0,1.054f},{.36f,1.032f},{.598f,1.019f},{.703f,.915f},{.876f,.878f},{1,.93f}});
        const float high=1.132f+.026f*smooth(.39f,.927f,u);
        return tail(y,lerp(low,high,v),lift);
    };
    skin(g,Black,32,10,[&](float u,float v){return lamp(u,v,.009f);},true);
    for (float end:{0.f,1.f}) {
        skin(g,charcoal,32,1,[&](float u,float v){return lamp(u,end,.009f*v);},end==0);
        skin(g,charcoal,10,1,[&](float u,float v){return lamp(end,u,.009f*v);},end>0);
    }
    skin(g,redLens,32,8,[&](float u,float v){return lamp(.016f+.968f*u,.066f+.861f*v,.013f);},true);
    skin(g,red,30,2,[](float u,float v){
        const float y=lerp(.346f,.895f,u);
        return tail(y,1.095f+.023f*smooth(.52f,.846f,y)+.019f*v,.019f);
    },true);
    skin(g,red,3,8,[](float u,float v){
        return tail(.831f+.019f*u+.023f*v,.925f+.196f*v,.021f);
    },true);
    skin(g,red,6,1,[](float u,float v){
        return tail(.745f+.102f*u,.926f-.005f*u+.014f*v,.018f);
    },true);
    skin(g,shadow,8,1,[](float u,float v){
        return tail(.453f+.195f*u,1.048f+.032f*v,.018f);
    },true);
    for (int i=0;i<5;++i) skin(g,pewter,1,1,[&](float u,float v){
        return tail(.466f+.034f*i+.027f*u,1.054f+.019f*v,.021f);
    },true);
    for (int i=0;i<4;++i) skin(g,Mat{0xb94b19,.23f,.32f},1,1,[&](float u,float v){
        return tail(.352f+.025f*i+.019f*u,1.057f+.018f*v,.019f);
    },true);
    // A return on the quarter panel preserves the signature at an oblique angle.
    const auto side=[](float u,float v,float lift){
        const float x=lerp(stern,-2.153f,u);
        return flank(x,lerp(.946f+.18f*std::sqrt(u),1.159f-.011f*u,v))+out*lift;
    };
    const auto corner=[&](float u,float v){
        const V3 a=lamp(1,v,.013f), b=side(0,v,.006f);
        return bezier(a,a+out*.012f,b-forward*.014f,b,u);
    };
    skin(g,redLens,4,8,corner,true);
    skin(g,red,4,1,[&](float u,float v){
        const float t=lerp((.188f+.019f*v)/.228f,.807f+.094f*v,u);
        return corner(u,t)+(u*out-(1-u)*forward)*.006f;
    },true);
    skin(g,redLens,16,7,[&](float u,float v){return side(u,v,.006f);},true);
    skin(g,red,16,1,[&](float u,float v){return side(u,.807f+.094f*v,.012f);},true);
    for (int i=0;i<5;++i) skin(g,Mat{0x961922,.25f,.29f},1,2,[&](float u,float v){
        return side(.065f+.125f*i+.08f*u,.27f+.38f*v,.01f);
    },true);
    skin(g,Black,8,3,[](float u,float v){return tail(.626f+.217f*u,.444f+.048f*v,.008f);},true);
    skin(g,redLens,8,2,[](float u,float v){return tail(.637f+.192f*u,.453f+.029f*v,.013f);},true);
    skin(g,lit(0xc91f13,.52f),8,1,[](float u,float v){return tail(.647f+.172f*u,.46f+.011f*v,.016f);},true);
}

V3 visor(float u,float v,float t) {
    const V3 seam=roof(0,v);
    return seam+V3{-(.202f-.065f*v*v)*u,0,-.047f*u+.011f*std::sin(Pi*u)-(.057f-.016f*v*v)*t};
}

void liftgate(Geo g,Mat paint,const Spec& s) {
    for (float end:{0.f,1.f}) {
        skin(g,end>0?Black:paint,6,16,[&](float u,float v){return visor(u,v,end);},end==0);
        skin(g,Black,16,1,[&](float u,float v){return visor(end,u,v);},end==0);
    }
    skin(g,paint,6,2,[](float u,float v){return visor(u,1,v);},true);
    skin(g,redLens,9,2,[](float u,float v){return visor(1,.334f*u,.345f+.542f*v)-forward*.004f;});
    joint(g,24,-forward,[](float u){
        const float y=section(u,{{0,.585f},{.08f,.649f},{.4f,.697f},{1,.708f}});
        const float z=.69f+.531f*u;
        return tail(y,z,.019f*smooth(.946f,.99f,z)*smooth(1.181f,1.154f,z));
    });
    joint(g,16,-forward,[](float u){return tail(.585f*u,.69f,0);});
    joint(g,14,-forward,[](float u){return screen(false,u,.874f+.079f*u);});
    // Recessed latch, reversing camera and the step on the bumper.
    skin(g,Black,12,3,[](float u,float v){return tail(.236f*u,.967f+.032f*v,.013f);},true);
    skin(g,pewter,12,1,[](float u,float v){return tail(.239f*u,.994f+.009f*v,.018f);},true);
    skin(g,Black,22,4,[](float u,float v){return tail(.69f*u,.628f+.04f*v,.006f);},true);
    for (int i=0;i<10;++i) {
        const float y=.029f+.065f*i;
        g.beam(tail(y,.631f,.009f),tail(y,.662f,.009f),.012f,.008f,charcoal);
    }
    const V3 lip=s.tailpipe;
    g.cone(lip+forward*.13f,lip,s.outlet+.006f,s.outlet+.004f,shadow,18,false);
    g.torus(lip,forward,s.outlet+.001f,.004f,pewter,18,5);
    skin(g,Hollow,18,1,[&](float u,float v){
        const V2 d=dir(Tau*u)*(s.outlet-.003f);
        return lip+V3{.049f*v,d.x,d.y};
    },true);
    g.tube(lip+forward*.049f,lip+forward*.051f,s.outlet,Hollow,18);
}

void details(Geo g,const Spec& s) {
    // A peaked headland over a horizon line, backed by the central grille vane.
    g.box({2.386f,0,.86f},{.061f,.167f,.095f},Black);
    for (float sign:{-1.f,1.f}) {
        g.beam({2.423f,sign*.066f,.851f},{2.423f,0,.891f},.011f,.012f,Bright);
        g.beam({2.423f,sign*.041f,.851f},{2.423f,0,.873f},.007f,.007f,pewter);
    }
    g.beam({2.422f,-.065f,.836f},{2.422f,.065f,.836f},.01f,.008f,Bright);
    g.box(s.plate+forward*.036f,{.038f,.417f,.178f},charcoal);
    g.tube(s.plate+V3{-.012f,0,.103f},s.plate+V3{-.032f,0,.103f},.011f,Black,12);
    g.tube(s.plate+V3{-.032f,0,.103f},s.plate+V3{-.034f,0,.103f},.007f,glass(),10);
    g.text(tail(0,1.079f,.01f),out,Up,"H E A D L A N D",.049f,Bright,.59f);
    g.text(tail(.494f,.791f,.008f),unit(V3{.077f,1,0}),Up,"V6",.048f,pewter);
    const V3 pivot=screen(false,.087f,0)-forward*.015f;
    g.tube(pivot+forward*.022f,pivot-forward*.018f,.022f,Black,10);
    g.beam(pivot-forward*.014f,screen(false,.149f,.439f)-forward*.018f,.019f,.019f,Black);
    for (int i=0;i<8;++i) {
        const auto blade=[](int j){return screen(false,.155f,.148f+.078f*j)-forward*.018f;};
        g.beam(blade(i),blade(i+1),.016f,.022f,seal);
    }
    joint(g,32,out,[](float u){
        return flank(-2.025f+.087f*std::cos(Tau*u),1.025f+.081f*std::sin(Tau*u));
    });
}

} // namespace

void headland(Geo g,const Spec& s,Mesh* hood) {
    Mesh body,panel;
    Geo half{body};
    const Mat paint=lacquer(s.color);
    sides(half,paint);
    shoulders(half,paint);
    glazing(half,paint);
    roofSkin(half,paint);
    mirror(half,paint);
    for (bool front:{false,true}) fascia(half,paint,front);
    for (bool upper:{false,true}) grille(half,upper);
    headlights(half,s);
    rearLights(half);
    liftgate(half,paint,s);
    if (hood) engineBay(half);
    hoodPanel({panel},paint);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,panel);
    details(g,s);
}

void headlandLamps(Geo g,Mat brake,bool reversing) {
    for (float side:{-1.f,1.f}) {
        const auto cell=[&](float a,float b,float z,float height,float lift,Mat m){
            const auto corner=[&](float u,float v){
                V3 p=tail(lerp(a,b,side>0?1-u:u)+.004f*v,z+height*v,lift);
                p.y*=side;
                return p;
            };
            g.quad(corner(0,0),corner(1,0),corner(1,1),corner(0,1),m);
        };
        for (int row=0;row<3;++row) {
            const float offset=.005f*row;
            for (int col=0;col<3;++col) {
                const float y=.736f+offset+.032f*col;
                cell(y,y+.029f,.954f+.051f*row,.04f,.021f,brake);
            }
        }
        if (reversing) for (int i=0;i<5;++i) {
            const float y=.465f+.034f*i;
            cell(y,y+.029f,1.053f,.021f,.026f,lit(0xfff6e8,6));
        }
        skin(g,brake,8,1,[&](float u,float v){
            V3 p=visor(1,.312f*u,.461f+.32f*v)-forward*.008f;
            p.y*=side;
            return p;
        },side<0);
    }
}

} // namespace night

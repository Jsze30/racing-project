#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 front{1,0,0}, out{0,1,0};
constexpr Mat carbon{0x191d25,.39f,.22f}, shadow{0x080b10,.62f}, pad{0x26272c,.78f};
constexpr Mat casting=steel(0x34363b,.48f), brushed=steel(0xb9bec3,.32f), edge=steel(0xe2e4e2,.22f);
constexpr Mat red=lacquer(0xef1825), violet=lacquer(0x392175), ruby{0x7c0815,.18f,.25f};
constexpr Mat optic=lit(0xe0f6ff,4.3f);

// The side skins run aft to forward and bottom to top. Return their edges
// into the duct so the underside of each lip is visible from chase height.
template<class F>
void blade(Geo g,Mat m,int n,int k,F p,V3 inset) {
    skin(g,m,n,k,p,true);
    skin(g,carbon,n,k,[&](float u,float v){return p(u,v)+inset;});
    for(float end:{0.f,1.f}) {
        skin(g,m,n,1,[&](float u,float t){return p(u,end)+t*inset;},end>0);
        skin(g,m,k,1,[&](float v,float t){return p(end,v)+t*inset;},end==0);
    }
}

template<class F>
void bend(Geo g,Mat m,float radius,int n,F path,V3 ref=out) {
    skin(g,m,n,7,[&](float u,float v){
        const V3 axis=unit(path(sat(u+.001f))-path(sat(u-.001f)));
        const V3 a=unit(cross(axis,ref)), b=cross(axis,a);
        const V2 d=dir(Tau*v);
        return path(u)+radius*(d.x*a+d.y*b);
    },true);
}

// Rounded transverse sections, sampled from the crown down to the keel.
V3 rib(float x,float w,float low,float high,float v) {
    const V2 d=dir(Pi*v);
    return {x,v==1?0.f:w*d.y*(1+.38f*d.x*d.x),lerp(low,high,.5f+.5f*d.x*(1+.29f*d.y*d.y))};
}

template<class F>
void shell(Geo g,Mat m,int n,int k,F p) {
    skin(g,m,n,k,p);
    for(float end:{0.f,1.f}) {
        const V3 hub=.5f*(p(end,0)+p(end,1));
        for(int i=0;i<k;++i) {
            V3 a=p(end,float(i)/k), b=p(end,float(i+1)/k);
            if(end>0) std::swap(a,b);
            g.tri(hub,a,b,m);
        }
    }
}

V3 tank(float u,float v) {
    const float x=lerp(-.149f,.402f,u);
    const float w=section(x,{{-.149f,.054f},{-.071f,.104f},{.087f,.166f},{.215f,.178f},{.324f,.151f},{.402f,.059f}});
    const float top=section(x,{{-.149f,.853f},{-.103f,.91f},{.052f,1.044f},{.157f,1.064f},
                               {.245f,1.055f},{.353f,.988f},{.402f,.929f}});
    const float base=section(x,{{-.149f,.781f},{.06f,.714f},{.274f,.782f},{.402f,.85f}});
    V3 p=rib(x,w,base,top,v);
    // Pull the knee recess in under the shoulder, leaving a crisp overhang.
    p.y*=1-.235f*smooth(.37f,.64f,v)*(1-smooth(.06f,.28f,x));
    return p;
}

V3 cushion(float u,float v) {
    const float x=lerp(-.544f,-.123f,u);
    const float w=section(x,{{-.544f,.083f},{-.448f,.148f},{-.36f,.153f},{-.226f,.114f},{-.123f,.081f}});
    const float top=section(x,{{-.544f,.948f},{-.481f,.902f},{-.385f,.856f},{-.273f,.845f},{-.123f,.853f}});
    const float base=section(x,{{-.544f,.875f},{-.336f,.781f},{-.123f,.797f}});
    return rib(x,w,base,top,v);
}

void upper(Geo g,Mat paint) {
    shell(g,paint,30,16,tank);
    // Two offset bands cross the high shoulder and terminate at the rail.
    for(int i=0;i<2;++i) {
        skin(g,i?red:violet,12,3,[&](float u,float v){
            const float f=.016f+.523f*u;
            const float a=.33f+.36f*u;
            const float b=lerp(.039f,.175f,std::sin(Pi*u));
            return tank(a+b*(i?.16f+.84f*v:.16f*v),f)+V3{0,.0026f*u,.002f*(1-u)};
        },true);
    }
    shell(g,pad,21,12,cushion);
    bend(g,rubber(0x454349),.0028f,16,[](float u){return cushion(u,.308f);});
    shell(g,carbon,21,8,[](float u,float v){
        const float x=lerp(-.575f,.058f,u);
        const float base=section(x,{{-.575f,.814f},{-.3f,.663f},{-.102f,.584f},{.058f,.665f}});
        return rib(x,section(x,{{-.575f,.074f},{-.397f,.139f},{-.152f,.101f},{.058f,.126f}}),
                   base,section(x,{{-.575f,.899f},{-.32f,.822f},{.058f,.826f}}),v);
    });
}

// A short, hollow seat cowl wraps the dark passenger pad. The two red
// blades run around the back, with their outer ends swept forward.
V3 tailLens(float u,float v) {
    const float h=.011f+.029f*std::sin(Pi*u);
    return {-.866f+.091f*u*u-.004f*v,.121f*u,.962f+.034f*u*u+.009f*std::sin(Pi*u)+h*(v-.5f)};
}

void stern(Geo g,Mat paint) {
    const auto cowl=[](float u,float v){
        const float x=lerp(-.854f,-.323f,u);
        const float w=section(x,{{-.854f,.055f},{-.746f,.124f},{-.565f,.146f},{-.456f,.158f},{-.323f,.118f}});
        const float low=section(x,{{-.854f,.953f},{-.762f,.879f},{-.556f,.793f},{-.323f,.77f}});
        const float high=section(x,{{-.854f,.968f},{-.723f,.994f},{-.586f,.952f},{-.48f,.874f},{-.323f,.811f}});
        return rib(x,w,low,high,v);
    };
    shell(g,paint,22,12,cowl);
    skin(g,red,14,2,[&](float u,float v){
        return cowl(.29f+.68f*u,.54f+.14f*u+(.114f*(1-u)+.007f)*v)+.0017f*out;
    });
    skin(g,carbon,15,7,[&](float u,float v){
        return cowl(u,.715f+.285f*v)-.002f*Up+.001f*(1-v)*out;
    });
    shell(g,pad,14,10,[](float u,float v){
        const float x=lerp(-.812f,-.504f,u);
        return rib(x,.058f+.049f*std::sin(Pi*u),lerp(.961f,.878f,u),
                   section(x,{{-.812f,1.005f},{-.701f,1.021f},{-.588f,.992f},{-.504f,.925f}}),v);
    });
    skin(g,shadow,16,3,[](float u,float v){
        return tailLens(u,1.58f*v-.29f)+front*.005f;
    },true);
    skin(g,ruby,16,3,tailLens,true);
    for(float end:{0.f,1.f})
        skin(g,carbon,16,2,[&](float u,float v){
            return tailLens(u,end)+v*V3{.062f,0,(end-.5f)*.028f};
        },end>0);
    // License hanger meets the two ears on the shared plate carrier.
    g.beam({-.707f,.037f,.889f},{-.952f,.052f,.765f},.032f,.034f,carbon);
    g.beam({-.809f,.036f,.911f},{-.937f,.052f,.774f},.019f,.021f,carbon);
    g.tube({-.928f,.038f,.795f},{-.922f,.141f,.807f},.009f,casting,8);
    g.ellipsoid({-.925f,.151f,.81f},{.018f,.041f,.014f},carbon,10,5);
    g.ellipsoid({-.938f,.151f,.81f},{.007f,.034f,.01f},glass(0xe48129,.19f),10,4);
}

// A common ruled face lets the LED guides, reflector wells and white
// surround follow the same swept nose without flat floating lamp cards.
V3 brow(float y,float z) {
    return {.931f-2.72f*y*y-.55f*(z-.86f),y,z};
}

V3 eye(float t,float v) {
    const float y=.026f+.179f*t;
    const float low=.864f+.007f*t+.052f*t*t;
    const float h=.019f+.054f*std::sin(2.55f*t)+.008f*t;
    return brow(y,low+h*v)+.005f*front;
}

V3 visor(float u,float v) {
    const float y=.209f*u;
    const V3 base=brow(y,1.001f+.025f*u*u);
    const V3 lip{.525f+.028f*u*u,.175f*u,1.204f-.159f*smooth(.67f,1.f,u)};
    V3 p=lerp(base,lip,v);
    // Keep the double bubble above the upper corners of the shared TFT.
    p.z=lerp(lip.z,base.z,(1-v)*(1-v)*(1-v));
    return p;
}

void mask(Geo g,Mat paint) {
    const auto face=[](float u,float v) {
        const float y=.209f*u;
        return brow(y,lerp(.859f+.053f*u*u,1.001f+.025f*u*u,v));
    };
    skin(g,paint,22,6,face);
    skin(g,carbon,16,3,[&](float u,float v){return face(u,v)-.012f*front;},true);
    skin(g,carbon,16,2,[&](float u,float v){return face(u,0)-.012f*v*front;},true);
    // The scarlet nose arrow narrows to a point between the eyebrows.
    skin(g,red,5,8,[](float u,float v){
        return brow((.004f+.091f*v)*u,.891f+.11f*v+.004f*u*u)+.002f*front;
    });
    skin(g,carbon,7,4,[](float u,float v){
        return brow((.002f+.071f*v)*u,.935f+.066f*v+.004f*u*u)+.003f*front;
    });
    skin(g,shadow,18,3,[](float t,float v){return eye(t,1.17f*v-.09f)-.003f*front;});
    skin(g,glass(0x3d5165,.46f),18,4,eye);
    // Recessed faceted reflectors behind a hooked lower running light.
    for(int i=0;i<4;++i) {
        const float start=.057f+i*.202f;
        auto cup=[&](float u,float v){
            const float t=start+.19f*u+.035f*v;
            const float h=.27f+.65f*v+.15f*(u-.5f)*(u-.5f)*(1-2*v);
            return eye(t,h)+front*(.006f-.004f*std::sin(Pi*u)*std::sin(Pi*v));
        };
        skin(g,brushed,4,4,cup);
        skin(g,lit(0xeaf7ff,3.8f),3,2,[&](float u,float v){
            return cup(.14f+.72f*u,.24f+.52f*v)+front*(.002f+.003f*std::sin(Pi*u));
        });
    }
    skin(g,optic,16,2,[](float u,float v){return eye(u*(.921f-.065f*v),.025f+.196f*v)+.006f*front;});
    skin(g,optic,2,5,[](float u,float v){
        return eye(.856f+.065f*u+.078f*v,lerp(.221f-.196f*u,.94f,v))+.006f*front;
    });
    // Black ram-air throats flank the low central projector.
    const auto throat=[](float u,float v) {
        const float y=.209f*u;
        return lerp(V3{.916f-.159f*u*u,y,.803f+.04f*u*u},brow(y,.859f+.053f*u*u),v)
                -(.044f*std::sin(Pi*v)*std::sin(Pi*u))*front;
    };
    skin(g,shadow,16,4,throat);
    skin(g,carbon,14,2,[&](float u,float v){
        return lerp(throat(u,0),V3{.687f,.178f*u,.784f+.042f*u},v);
    },true);
    bend(g,paint,.006f,14,[&](float u){return throat(u,0);},Up);
    auto center=[](float u,float v){
        return V3{.926f+.010f*v-.012f*u*u,(.028f+.016f*v)*u,.807f+.054f*v-.004f*(1-u*u)*v};
    };
    skin(g,brushed,6,3,center);
    skin(g,casting,2,6,[&](float u,float v){
        const V3 edgePoint=center(1,v);
        return lerp(edgePoint,throat(edgePoint.y/.209f,v),u);
    });
    skin(g,lit(0xc5dff5,1.5f),6,4,[&](float u,float v){
        return center(.84f*u,.11f+.78f*v)+front*(.002f+.004f*std::sin(Pi*v));
    });
    skin(g,lit(0xf5f9ff,4.5f),5,3,[&](float u,float v){
        return center(.59f*u,.28f+.43f*v)+front*(.010f-.002f*u*u);
    });
    skin(g,clear(38),16,10,visor);
    bend(g,steel(0x697580),.0025f,12,[](float u){return visor(u,1);},Up);
    bend(g,carbon,.006f,14,[](float u){return visor(u,0);},Up);
    const auto ear=[&](float u,float v) {
        const V3 a=lerp(V3{.489f,.17f,.896f},face(1,0),u);
        return lerp(a,visor(1,1-u),v)+(.016f*std::sin(Pi*v))*out;
    };
    blade(g,carbon,9,4,ear,-.012f*out);
    skin(g,paint,9,3,[&](float u,float v){
        return ear(u,.71f+.29f*v)+.0015f*out;
    },true);
    for(float t:{.16f,.74f}) {
        const V3 p=ear(t,.86f);
        g.tube(p-.014f*out,p+.004f*out,.005f,brushed,8);
    }
}

void mirror(Geo g) {
    const V3 root{.617f,.203f,1.024f}, elbow{.591f,.269f,1.096f};
    g.ellipsoid(root,{.032f,.014f,.017f},casting,10,5);
    g.cone(root,elbow,.013f,.009f,carbon,9);
    Geo pod=g.local(elbow,-.24f,.06f,-.22f);
    // A taper towards the inner corner and a rolled glass recess.
    const auto housing=[](float u,float v){
        const V2 d=dir(Tau*u);
        const float r=section(v,{{0,.14f},{.54f,.91f},{.84f,1.f},{1,.954f}});
        return V3{.054f-.066f*v,.035f+.065f*d.x*r,.004f+.033f*d.y*(1+.28f*d.x)*r};
    };
    skin(pod,carbon,16,6,housing,true);
    pod.ellipsoid({.053f,.035f,.004f},{.003f,.011f,.006f},carbon,8,4);
    // Keep the entire glass face in the plane of the rim for a uniform reflection.
    const V3 center{housing(0,1).x,.035f,.004f};
    for(int i=0;i<16;++i)
        pod.tri(center,housing((i+1)/16.f,1),housing(i/16.f,1),glass(0x9bb4c3,.64f));
    skin(pod,glass(0xc6c8c6,.39f),9,2,[&](float u,float v){
        return housing(.59f+.32f*u,.48f+.21f*v)+.001f*front;
    },true);
}

void fairing(Geo g,Mat paint) {
    // The radiator exit is open behind the narrow waist of the white shroud.
    const auto shroud=[](float u,float v){
        const V3 rear=bezier({.321f,.158f,.249f},{.156f,.193f,.414f},
                             {.177f,.216f,.522f},{.063f,.193f,.673f},v);
        const V3 lip=bezier({.389f,.115f,.247f},{.394f,.119f,.461f},
                            {.452f,.169f,.64f},{.682f,.19f,.812f},v);
        return lerp(rear,lip,u)+std::sin(Pi*u)*V3{0,.022f,.018f};
    };
    blade(g,paint,10,12,shroud,-.009f*out);
    skin(g,carbon,9,3,[&](float u,float v){
        return lerp(shroud(0,u),V3{.315f,.135f,.24f+.428f*u},v);
    });
    skin(g,casting,10,2,[&](float u,float v){
        return lerp(shroud(1,u),shroud(1,u)-V3{.041f,.042f,0},v);
    });
    skin(g,carbon,8,2,[&](float u,float v){
        return shroud(.042f+.69f*u,.914f-.218f*u+.024f*v)+.002f*out;
    },true);
    skin(g,red,6,1,[&](float u,float v){
        return shroud(.042f+.439f*u,.894f-.137f*u+.014f*v)+.002f*out;
    },true);
    // Inner wall encloses the ram duct above the wheel, leaving room for the clamps.
    const auto duct=[&](float u,float v) {
        const V3 a=bezier({.063f,.193f,.673f},{.31f,.18f,.885f},
                          {.56f,.176f,.951f},brow(.209f,.912f),u);
        return lerp(shroud(u,1),a,v);
    };
    blade(g,carbon,14,4,duct,-.024f*out);
    skin(g,casting,6,2,[&](float u,float v){
        return lerp(duct(.805f+.195f*u,1),lerp(shroud(1,1),V3{.757f,.209f,.843f},u),v);
    });
    // Fold the outer wing back under itself. The ribs bridge the tunnel,
    // while the gap between them is left clear through to the inner wall.
    const auto wing=[](float u,float v){
        const V3 low=bezier({.202f,.222f,.601f},{.435f,.277f,.66f},
                            {.558f,.29f,.806f},{.754f,.209f,.843f},u);
        const V3 high=bezier({.264f,.21f,.747f},{.42f,.245f,.863f},
                             {.612f,.251f,.914f},{.754f,.21f,.855f},u);
        return lerp(low,high,v)+V3{0,.014f*std::sin(Pi*v),0};
    };
    blade(g,paint,16,5,wing,-.007f*out);
    skin(g,red,16,1,[&](float u,float v){
        return wing(u,0)-.007f*v*out-.001f*Up;
    });
    for(float a:{.035f,.49f,.87f}) {
        blade(g,carbon,3,2,[&](float u,float v){
            const float t=a+.084f*u;
            return lerp(wing(t,0),duct(.31f+.676f*t,.16f),v);
        },-.009f*Up);
    }
    skin(g,red,12,3,[&](float u,float v){
        return wing(.022f+.323f*u+.116f*v,.047f+.886f*v)+.0016f*out;
    },true);
    skin(g,red,9,3,[&](float u,float v){
        return wing(.462f+.451f*u-.055f*v,.91f-(.41f-.28f*u)*(1-v))+.0016f*out;
    },true);
    skin(g,violet,4,2,[&](float u,float v){
        return wing(.384f+.029f*u+.099f*v,.045f+.69f*v)+.0016f*out;
    },true);

    // Split belly pan and the dark hot-air outlet below the crankcase.
    const auto keel=[](float u,float v) {
        const float x=lerp(-.322f,.386f,u);
        const float z=section(x,{{-.322f,.209f},{-.154f,.135f},{.19f,.128f},{.386f,.168f}});
        const float width=section(x,{{-.322f,.098f},{-.11f,.163f},{.024f,.179f},{.318f,.157f},{.386f,.121f}});
        const float high=section(x,{{-.322f,.27f},{-.06f,.297f},{.148f,.25f},{.291f,.309f},{.386f,.26f}});
        return V3{x,width*(1-.43f*(1-v)*(1-v)),lerp(z,high,v)};
    };
    blade(g,paint,26,5,keel,-.006f*out);
    skin(g,carbon,22,2,[&](float u,float v){
        V3 p=keel(u,0);
        p.y*=v;
        return p-.014f*(1-v)*Up;
    },true);
    skin(g,carbon,12,3,[&](float u,float v){
        return keel(.148f+.522f*u+.061f*v,.15f+.28f*v+.063f*std::sin(Pi*u))+.002f*out;
    },true);
    skin(g,brushed,9,1,[&](float u,float v){
        return keel(.218f+.391f*u,.331f+.028f*v)+.003f*out;
    },true);
    skin(g,red,3,2,[&](float u,float v){
        return keel(.719f+.039f*u-.12f*v,.125f+.79f*v)+.002f*out;
    },true);
}

void spar(Geo g) {
    const auto beam=[](float u,float v){
        const V3 foot=bezier({-.076f,.143f,.426f},{-.033f,.179f,.696f},
                             {.292f,.189f,.676f},{.454f,.049f,.851f},u);
        const V3 crown=bezier({-.134f,.147f,.433f},{-.097f,.209f,.809f},
                              {.285f,.175f,.786f},{.451f,.042f,.959f},u);
        return lerp(foot,crown,v)+.014f*std::sin(Pi*v)*out;
    };
    blade(g,brushed,20,5,beam,-.044f*out);
    skin(g,red,14,2,[&](float u,float v){
        return beam(.195f+.626f*u,.862f+.124f*v)+.002f*out;
    },true);
    skin(g,edge,16,2,[&](float u,float v){
        return beam(u,.798f+.056f*v)+.001f*out;
    },true);
    for(float t:{.135f,.387f,.711f}) {
        const V3 p=beam(t,.4f);
        g.tube(p-.021f*out,p+.005f*out,.014f,casting,10);
        g.tube(p+.005f*out,p+.009f*out,.009f,edge,6);
    }
    g.tube({-.1f,.084f,.41f},{-.1f,.154f,.41f},.043f,brushed,14);
    g.tube({-.1f,.154f,.41f},{-.1f,.157f,.41f},.027f,casting,14);
    g.tube({-.1f,.157f,.41f},{-.1f,.162f,.41f},.018f,edge,6);
    for(V3 a:{V3{-.088f,.139f,.531f},V3{.036f,.137f,.749f}})
        g.beam(a,{-.649f,.073f,.866f},.026f,.032f,casting);
    g.beam({-.335f,.113f,.676f},{-.274f,.115f,.815f},.021f,.023f,casting);
}

void coolers(Geo g) {
    const auto core=[](float u,float v){
        const float w=.109f+.058f*smooth(.09f,.45f,v);
        return V3{.348f+.112f*v*v-.04f*u*u,w*u,.225f+.485f*v};
    };
    skin(g,shadow,7,8,core);
    skin(g,casting,7,5,[&](float u,float v){return core(u,v)-.037f*front;},true);
    for(int i=1;i<25;++i)
        skin(g,steel(0x535758,.5f),5,1,[&](float u,float v){
            return core(u,(i+.24f*v)/25.f)+.002f*front;
        });
    for(float t:{0.f,.269f,1.f})
        bend(g,casting,.012f,6,[&](float u){return core(u,t);},Up);
    bend(g,casting,.018f,8,[&](float v){return core(1,v);});
    bend(g,rubber(),.016f,8,[&](float t){
        return bezier(core(1,.31f),{.28f,.165f,.331f},{.249f,.166f,.469f},{.165f,.134f,.434f},t);
    });
}

void engine(Geo g) {
    constexpr V3 crank{.08f,0,.421f};
    g.ellipsoid(crank,{.18f,.152f,.151f},casting,16,9);
    g.ellipsoid({.046f,0,.298f},{.121f,.099f,.092f},casting,12,6);
    // Bank angles measured from vertical give a 65 degree included angle.
    for(float angle:{-39.f,26.f}) {
        Geo bank=g.local(crank,0,radians(angle));
        for(float side:{-1.f,1.f}) {
            const V3 base{0,.047f*side,0};
            bank.tube(base+.06f*Up,base+.246f*Up,.061f,casting,10);
            bank.tube(base+.24f*Up,base+.258f*Up,.069f,brushed,10);
            bank.tube(base+.259f*Up,base+.316f*Up,.064f,casting,10);
            bank.tube(base+.307f*Up,base+.365f*Up,.027f,carbon,9);
        }
        for(float x:{-.044f,.044f})
            bank.tube({x,-.124f,.295f},{x,.124f,.295f},.038f,carbon,10);
    }
    g.ellipsoid({.137f,0,.73f},{.189f,.127f,.085f},carbon,14,6);
    for(float side:{-1.f,1.f}) {
        const V3 axis=side*out;
        const bool clutch=side>0;
        const V3 p=clutch?V3{.032f,0,.437f}:crank;
        const float r=clutch?.112f:.09f;
        g.tube(p+.067f*axis,p+.158f*axis,r,casting,18);
        g.cone(p+.158f*axis,p+.179f*axis,r,.85f*r,carbon,18);
        g.tube(p+.178f*axis,p+.183f*axis,.66f*r,casting,18);
        g.tube(p+.183f*axis,p+.186f*axis,.553f*r,carbon,16);
        for(int i=0;i<9;++i) {
            const V2 d=dir(Tau*i/9);
            const V3 radial{d.x,0,d.y};
            const V3 boss=p+.94f*r*radial;
            g.tube(boss+.142f*axis,boss+.171f*axis,.011f,casting,8);
            g.tube(boss+.171f*axis,boss+.177f*axis,.006f,brushed,6);
            g.beam(p+.178f*axis+.59f*r*radial,boss+.163f*axis,.006f,.008f,casting);
        }
    }
}

void exhaust(Geo g,const Spec& s) {
    constexpr Mat hot=steel(0x927361,.37f), titanium=steel(0xb4a899,.31f);
    for(float side:{-1.f,1.f}) {
        const float y=.053f*side;
        bend(g,hot,.022f,13,[&](float t){
            return bezier({.266f,y,.617f},{.403f,y,.545f},{.226f,y,.203f},{.09f,y,.209f},t);
        });
        bend(g,hot,.022f,12,[&](float t){
            return bezier({-.056f,y,.643f},{-.259f,y,.564f},{-.199f,y,.312f},{-.086f,y,.207f},t);
        });
        g.cone({.103f,y,.208f},{-.129f,y,.21f},.025f,.041f,hot,10);
    }
    g.ellipsoid({-.139f,.024f,.219f},{.096f,.11f,.054f},titanium,12,6);
    bend(g,titanium,.036f,15,[](float t){
        return bezier({-.14f,.052f,.211f},{-.265f,.237f,.192f},
                      {-.335f,.197f,.431f},{-.504f,.224f,.52f},t);
    },Up);

    // Form the titanium can in the outlet frame. The triangular section
    // changes into a round rolled lip and a recessed, dark bore.
    const Frame outlet=pose(s.tailpipe,0,-.47f);
    Geo can=g.local(outlet);
    const auto wall=[](float x,float v,float offset){
        const V2 d=dir(Tau*v);
        const float r=section(x,{{0,.042f},{.052f,.072f},{.134f,.081f},{.37f,.079f},{.442f,.055f},{.484f,.037f}});
        const float shape=smooth(.012f,.071f,x)*(1-smooth(.371f,.482f,x));
        const float w=r*(1+.09f*shape*std::sin(3*Tau*v))+offset;
        return V3{x,w*d.x*(1-.23f*shape),w*d.y};
    };
    const auto band=[&](float a,float b,float offset,Mat m,int n) {
        skin(can,m,n,16,[&](float u,float v){return wall(lerp(a,b,u),v,offset);},true);
    };
    band(0,.062f,0,carbon,5);
    band(.062f,.392f,0,titanium,8);
    band(.392f,.484f,0,casting,5);
    for(float x:{.062f,.33f,.392f}) band(x-.005f,x+.005f,.001f,brushed,1);
    can.tube({.064f,0,0},{.067f,0,0},s.outlet,shadow,14);
    skin(can,casting,16,1,[&](float u,float v){
        const V2 d=dir(Tau*u);
        return V3{.065f*v,s.outlet*d.x,s.outlet*d.y};
    },true);
    skin(can,edge,16,1,[&](float u,float v){
        return lerp(wall(0,u,0),wall(0,u,s.outlet-.042f),v);
    },true);
    can.torus({},front,s.outlet,.003f,brushed,16,5);
    skin(can,carbon,10,6,[&](float u,float v){
        return wall(.312f+.151f*u+.02f*v,.81f+.384f*v,.004f);
    },true);
    const V3 mount=outlet.point({.33f,0,.066f});
    g.beam({-.485f,.111f,.788f},mount,.029f,.018f,casting);
    g.beam({-.617f,.083f,.843f},mount,.025f,.016f,casting);
    g.tube(mount-.008f*out,mount+.014f*out,.015f,brushed,8);
}

} // namespace

void rsv4(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    Mesh half;
    upper({half},paint);
    stern({half},paint);
    mask({half},paint);
    mirror({half});
    fairing({half},paint);
    spar({half});
    coolers({half});
    mirrorBody(g,half);
    engine(g);
    exhaust(g,s);
    g.tube({.151f,0,1.059f},{.151f,0,1.066f},.051f,brushed,20);
    g.tube({.151f,0,1.066f},{.151f,0,1.067f},.037f,carbon,16);
    g.tube({.151f,0,1.067f},{.151f,0,1.068f},.028f,casting,14);
}

void rsv4Lamps(Geo g,Mat brake,bool) {
    for(float side:{-1.f,1.f}) {
        skin(g,brake,15,2,[&](float u,float v){
            V3 p=tailLens(.032f+.934f*u,.18f+.59f*v);
            p.x-=.002f;
            p.y*=side;
            return p;
        },side>0);
    }
}

} // namespace night

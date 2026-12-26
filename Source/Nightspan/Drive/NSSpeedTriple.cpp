#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 nose{1,0,0}, out{0,1,0};
constexpr Mat shadow{0x090b0e,.68f}, resin{0x191b20,.42f,.12f}, hide{0x2a292e,.76f};
constexpr Mat basalt=steel(0x37383c,.48f), casting=steel(0x545457,.47f);
constexpr Mat satin=steel(0xa8a9aa,.34f), bright=steel(0xdeddd6,.22f);
constexpr Mat straw=steel(0xba9f77,.34f), acid{0xe3f51a,.28f,.08f,.24f};

// The reference direction is transverse to each bend, including the U under the sump.
template<class Path>
void bend(Geo g,Mat finish,float radius,int steps,Path path,V3 ref=out,int sides=8) {
    const auto base=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for(int i=0;i<=steps;++i) {
        const float t=float(i)/steps;
        const V3 center=path(t), axis=unit(path(sat(t+.001f))-path(sat(t-.001f)));
        const V3 b=unit(cross(axis,ref)), a=cross(b,axis);
        for(int j=0;j<sides;++j) {
            const V2 d=dir(Tau*j/sides);
            const V3 n=d.x*a+d.y*b;
            g.vertex(center+radius*n,n,{t,float(j)/sides},finish);
            if(!i) continue;
            auto p=base+i*sides+j, q=base+i*sides+(j+1)%sides;
            g.face(p-sides,q-sides,p);
            g.face(q-sides,q,p);
        }
    }
}

void screw(Geo g,V3 p,float r=.006f,V3 axis=out) {
    // Raised rim and recessed hexagon, with no hidden back face.
    const V3 across=cross(axis,nose);
    const auto base=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for(int i=0;i<6;++i) {
        const V2 d=dir(Tau*i/6);
        const V3 radial=d.x*nose+d.y*across;
        g.vertex(p+r*radial-.002f*axis,radial,{},satin);
        g.vertex(p+.84f*r*radial+.002f*axis,axis,{},bright);
        g.vertex(p+.46f*r*radial+.002f*axis,axis,{},bright);
        g.vertex(p+.46f*r*radial+.0018f*axis,axis,{},shadow);
        const auto a=base+4*i,b=base+4*((i+1)%6);
        g.face(a,b,a+1);
        g.face(a+1,b,b+1);
        g.face(a+1,b+1,a+2);
        g.face(a+2,b+1,b+2);
        if(i>0 && i<5) g.face(base+3,a+3,b+3);
    }
}

// A section runs from the crown down the right flank to the center of the keel.
template<class SurfaceAt>
void halfHull(Geo g,Mat m,int steps,int ribs,SurfaceAt point) {
    skin(g,m,steps,ribs,point);
    for(float u:{0.f,1.f}) {
        const V3 center=lerp(point(u,0),point(u,1),.5f);
        for(int j=0;j<ribs;++j) {
            V3 a=point(u,float(j)/ribs), b=point(u,float(j+1)/ribs);
            if(u>0) std::swap(a,b);
            g.tri(center,a,b,m);
        }
    }
}

// Return the rolled margins of a trim panel to the supporting part.
template<class SurfaceAt>
void trimPanel(Geo g,Mat m,int steps,int ribs,SurfaceAt point,V3 inset) {
    skin(g,m,steps,ribs,point);
    auto edge=[&](V3 a,V3 b) {g.quad(b,a,a+inset,b+inset,m);};
    for(int i=0;i<steps;++i) {
        const float a=float(i)/steps,b=float(i+1)/steps;
        edge(point(a,0),point(b,0));
        edge(point(b,1),point(a,1));
    }
    for(int i=0;i<ribs;++i) {
        const float a=float(i)/ribs,b=float(i+1)/ribs;
        edge(point(0,b),point(0,a));
        edge(point(1,a),point(1,b));
    }
}

// A pinched waist for the knees opens into the two high tank shoulders.
V3 tankPoint(float u,float v) {
    const float x=lerp(-.203f,.384f,u);
    const float w=section(x,{{-.203f,.086f},{-.105f,.113f},{.04f,.181f},{.142f,.207f},
                             {.222f,.198f},{.328f,.132f},{.384f,.069f}});
    const float top=section(x,{{-.203f,.835f},{-.151f,.914f},{-.056f,1.012f},{.046f,1.036f},
                              {.153f,1.025f},{.29f,.983f},{.362f,.941f},{.384f,.909f}});
    const float keel=section(x,{{-.203f,.783f},{-.103f,.769f},{.105f,.824f},{.384f,.884f}});
    const float h=top-keel, shoulder=top-h*(.27f+.12f*smooth(.05f,.29f,x));
    if(v<.4f) return bezier({x,0,top},{x,w*.48f,top},{x,w*.87f,top-.025f*h},
                            {x,w*.985f,shoulder},v/.4f);
    const V3 fold{x,w*(.76f+.19f*smooth(-.13f,.14f,x)),keel+.14f*h};
    if(v<.8f) return bezier({x,w*.985f,shoulder},{x,w*1.038f,shoulder-.14f*h},
                            fold+V3{0,.012f,.08f*h},fold,(v-.4f)/.4f);
    return lerp(fold,V3{x,0,keel},(v-.8f)/.2f);
}

void fuelCell(Geo g,Mat paint) {
    halfHull(g,paint,26,15,tankPoint);
    // Two fine sweeps along the bottom of the recess, under a graphite flash.
    for(int i=0;i<3;++i) {
        const Mat finish=i==0?Mat{0x727477,.46f,.32f}:i==1?acid:resin;
        skin(g,finish,13,2,[&](float u,float v) {
            const float t=lerp(.062f+.014f*i,.49f-.044f*i,u);
            const float band=i==0?.134f:.027f;
            const float line=i==0?.681f:.717f+.041f*(i-1);
            const float width=band*(.05f+std::sin(Pi*u));
            return tankPoint(t,line+(v-1)*width-.116f*(1-u))+.0016f*out;
        });
    }
    halfHull(g,resin,13,6,[](float u,float v) {
        const float x=lerp(-.24f,.405f,u);
        const float w=section(x,{{-.24f,.082f},{-.08f,.131f},{.154f,.173f},{.405f,.071f}});
        const float z=.762f+.146f*u;
        return V3{x,w*std::sin(Pi*v),z+.052f*std::cos(Pi*v)};
    });
}

void seatAndCowl(Geo g,Mat paint) {
    // Continuous undertray and a contrasting stepped seat with a stitched return.
    halfHull(g,resin,24,10,[](float u,float v) {
        const float x=lerp(-.803f,-.086f,u);
        const float w=section(x,{{-.803f,.083f},{-.659f,.143f},{-.51f,.151f},{-.34f,.153f},{-.086f,.086f}});
        const float z=section(x,{{-.803f,.935f},{-.523f,.91f},{-.377f,.795f},{-.086f,.80f}});
        const float base=section(x,{{-.803f,.919f},{-.489f,.731f},{-.245f,.715f},{-.086f,.704f}});
        const float span=section(v,{{0,0},{.25f,.94f},{.44f,1},{.8f,.62f},{1,0}});
        return V3{x+.045f*span*span*(1-smooth(0,.24f,u)),w*span,
                  lerp(z,base,section(v,{{0,0},{.25f,.09f},{.44f,.36f},{.83f,.94f},{1,1}}))};
    });
    const auto cushion=[](float u,float v) {
        const float x=lerp(-.594f,-.127f,u);
        const float w=section(x,{{-.594f,.082f},{-.479f,.152f},{-.335f,.163f},{-.19f,.113f},{-.127f,.089f}});
        const float top=section(x,{{-.594f,.972f},{-.553f,.955f},{-.441f,.863f},{-.356f,.837f},
                                  {-.27455f,.830f},{-.21f,.834f},{-.127f,.882f}});
        const float depth=section(x,{{-.594f,.066f},{-.45f,.116f},{-.318f,.084f},{-.127f,.102f}});
        return V3{x,w*section(v,{{0,0},{.31f,.838f},{.5f,1},{.73f,.922f},{1,0}}),
                  top-depth*section(v,{{0,0},{.18f,.016f},{.38f,.096f},{.54f,.34f},{.78f,.89f},{1,1}})};
    };
    halfHull(g,hide,23,12,cushion);
    bend(g,Mat{0x747174,.63f},.0017f,19,[&](float u){return cushion(u,.339f)+.0009f*Up;},out,5);
    const auto tail=[](float u,float v) {
        const float x=lerp(-.811f,-.502f,u);
        const float w=section(u,{{0,.084f},{.32f,.128f},{.8f,.154f},{1,.147f}});
        const float z=section(u,{{0,.96f},{.435f,.983f},{.743f,.977f},{1,.904f}});
        const float h=section(u,{{0,.016f},{.4f,.074f},{.84f,.132f},{1,.134f}});
        const float span=section(v,{{0,0},{.29f,.877f},{.41f,1},{.76f,.84f},{1,0}});
        return V3{x+.033f*span*span*(1-smooth(0,.34f,u))+.106f*std::max(0.f,v-.4f),w*span,
                  z-h*section(v,{{0,0},{.26f,.094f},{.4f,.29f},{.84f,.94f},{1,1}})};
    };
    halfHull(g,paint,15,12,tail);
    for(int i=0;i<2;++i)
        skin(g,i?acid:basalt,13,2,[&](float u,float v) {
            float t=.092f+.791f*u-.023f*v;
            return tail(t,.42f+.06f*i+.055f*v+.082f*(1-u))+.0018f*out;
        });
    bend(g,resin,.008f,10,[&](float t){return tail(.79f+.169f*t,.02f+.417f*t);});
}

// The glass sits back at the outer brow. The inner corner drops to a short fang.
V3 eyeFace(float u,float v,float scale,float depth) {
    const float lower=section(u,{{0,.768f},{.08f,.764f},{.29f,.772f},{.56f,.766f},
                                 {.78f,.785f},{.951f,.834f},{1,.866f}});
    const float upper=section(u,{{0,.803f},{.1f,.822f},{.64f,.893f},{.834f,.911f},
                                 {.936f,.905f},{1,.879f}});
    const float y=.099f+(.169f*u-.0845f)*scale;
    const float z=.819f+scale*(lerp(lower,upper,v)-.819f);
    return {.727f+depth-.56f*(z-.819f)-2.65f*(y-.099f)*(y-.099f)+.006f*v*(1-v),y,z};
}

void headlight(Geo g,Mat paint) {
    const auto bowl=[](float u,float v){return eyeFace(u,v,1.10f,-.012f);};
    trimPanel(g,resin,16,4,bowl,{-.079f,0,.015f});
    skin(g,basalt,15,3,[](float u,float v){return eyeFace(u,v,1.10f,-.091f)+.015f*Up;},true);
    auto bezel=[](float u,float v){return eyeFace(u,v,1.027f,-.004f);};
    trimPanel(g,steel(0x686873,.21f),14,3,bezel,-.015f*nose);
    trimPanel(g,glass(0x192230),16,5,[](float u,float v){return eyeFace(u,v,1,0);},-.009f*nose);
    // The lower return cups the reflector and climbs into the outboard corner.
    auto returnEdge=[](float t) {
        return section(t,{{.243f,.44f},{.39f,.184f},{.55f,.098f},{.78f,.174f},{.921f,.688f}});
    };
    skin(g,bright,16,2,[&](float u,float v){
        const float t=.243f+.678f*u;
        return eyeFace(t,returnEdge(t)+.068f*v,1,.003f+.002f*std::sin(Pi*v));
    });
    for(int i=0;i<4;++i) {
        auto facet=[&](float u,float v) {
            const float t=.313f+.137f*(i+.962f*u);
            return eyeFace(t,lerp(returnEdge(t)+.103f,.663f,v),1,.003f+.004f*std::sin(Pi*u));
        };
        skin(g,glass(0x758897),3,2,facet);
        skin(g,lit(0xe1f2ff,2.3f),3,2,[&](float u,float v) {
            return facet(.07f+.86f*u,.40f+.41f*v+.09f*u)+.002f*nose;
        });
    }
    // A broad diagonal blade folds down to form the inner fang.
    auto blade=[](float u,float v) {
        const float t=.047f+.898f*u-.021f*v;
        const float low=section(u,{{0,.106f},{.132f,.373f},{.302f,.675f},{.79f,.669f},{1,.56f}});
        const float high=section(u,{{0,.591f},{.13f,.91f},{.825f,.938f},{1,.76f}});
        return eyeFace(t,lerp(low,high,v),1,.006f);
    };
    skin(g,satin,18,3,blade);
    skin(g,lit(0xcfedff,3.9f),18,3,[&](float u,float v){
        return blade(.019f+.958f*u,.112f+.74f*v)+(.002f+.003f*std::sin(Pi*v))*nose;
    });
    // Shallow, divided fly deflector. Leave the instrument display fully exposed.
    trimPanel(g,paint,10,5,[](float u,float v) {
        const V3 a=bezier({.571f,.018f,1.032f},{.576f,.077f,1.033f},{.572f,.135f,.99f},{.585f,.163f,.933f},u);
        const V3 b=bezier({.715f,.018f,.851f},{.706f,.081f,.894f},{.666f,.131f,.943f},{.652f,.172f,.93f},u);
        return lerp(b,a,v)+.023f*std::sin(Pi*v)*nose;
    },{-.024f,0,-.012f});
    g.tube({.527f,.064f,.903f},{.645f,.077f,.841f},.022f,basalt,9);
    g.tube({.53f,.058f,.96f},{.603f,.079f,1.013f},.011f,resin,8);
}

void barMirror(Geo g) {
    const V3 stem{.317f,.400f,1.140f}, elbow{.377f,.414f,1.207f}, joint{.37f,.415f,1.258f};
    g.tube(stem-.012f*out,stem+.011f*out,.018f,basalt,10);
    screw(g,stem+.011f*out,.009f);
    g.cone(stem,elbow,.012f,.008f,resin,8);
    g.tube(elbow-.004f*Up,joint,.008f,resin,8);
    Geo pod=g.local({.351f,.415f,1.258f},-.26f,-.108f,.18f);
    auto cap=[](float u,float v) {
        const float r=section(u,{{0,.28f},{.129f,.801f},{.41f,1},{.88f,.864f},{1,.536f}});
        return V3{.01f-.052f*(u-.5f)*(u-.5f),.13f*(u-.5f),.045f*r*(2*v-1)};
    };
    trimPanel(pod,resin,12,3,cap,-.022f*nose);
    skin(pod,resin,12,3,[&](float u,float v){return cap(u,v)-.022f*nose;},true);
    skin(pod,glass(0x8495a5,.73f),12,3,[&](float u,float v){
        return cap(.043f+.914f*u,.055f+.89f*v)-.024f*nose;
    },true);
    pod.ellipsoid({.014f,0,0},{.019f,.035f,.032f},resin,10,5);
}

V3 tailFace(float u,float v,float depth) {
    const float z=lerp(section(u,{{0,.856f},{.133f,.871f},{.355f,.909f},{.787f,.895f},{1,.911f}}),
                       .951f-.028f*u*u,v);
    return {-.820f+.042f*u*u+.49f*(.951f-z)-depth,.1f*u,z};
}

void tailHardware(Geo g,V3 plate) {
    trimPanel(g,Mat{0x610518,.17f,.21f,.24f},18,5,[](float u,float v){return tailFace(u,1-v,0);},.028f*nose);
    bend(g,resin,.005f,13,[](float u){return tailFace(u,1,-.001f);},Up);
    bend(g,basalt,.006f,15,[](float u){return tailFace(u,0,-.002f);},Up);
    g.beam({-.662f,.053f,.831f},{-.734f,.028f,.846f},.026f,.048f,satin);
    screw(g,{-.707f,.056f,.847f});
    const V3 tip=plate+V3{.027f,.014f,.098f};
    g.cone(tip,{-.716f,.027f,.846f},.012f,.021f,satin,8);
    g.beam(tip,plate+V3{.026f,.051f,.011f},.019f,.021f,resin);
    g.tube(tip-.015f*out,tip+.116f*out,.009f,resin,8);
    g.ellipsoid(tip+.133f*out,{.018f,.041f,.013f},resin,10,5);
    g.ellipsoid(tip+.135f*out-.012f*nose,{.007f,.033f,.008f},Mat{0xd06f22,.27f,.29f},9,4);
    g.beam(plate+V3{.021f,0,.079f},plate+V3{.021f,.05f,.079f},.018f,.022f,resin);
    g.beam(plate+V3{.011f,0,.079f},plate+V3{.011f,.044f,.079f},.004f,.014f,Mat{0xad0921,.29f,.16f,.25f});
}

void chassis(Geo g) {
    const V3 bearing{-.1f,.147f,.41f}, joint{-.144f,.143f,.543f};
    const V3 mount{-.106f,.145f,.691f}, neck{.461f,.046f,.914f};
    // Split cast spars run either side of the intake, meeting at the headstock.
    bend(g,basalt,.035f,16,[&](float u){
        return bezier(joint,{.16f,.239f,.816f},{.169f,.191f,.826f},neck-.16f*Up,u);
    },out,10);
    bend(g,basalt,.026f,14,[&](float u){
        return bezier(mount,{.16f,.229f,.792f},{.223f,.16f,.853f},neck-.109f*Up,u);
    },out,10);
    bend(g,basalt,.029f,12,[&](float u){
        return bezier(mount,{.055f,.186f,.815f},{.255f,.149f,.849f},neck,u);
    });
    g.cone(neck-.169f*Up,neck+.042f*Up,.051f,.038f,basalt,10);
    g.cone(joint,{-.042f,.153f,.72f},.032f,.024f,basalt,8);
    g.tube({.055f,.177f,.701f},{.038f,.17f,.769f},.01f,casting,7);
    g.tube({.112f,.181f,.738f},{.161f,.17f,.781f},.011f,casting,7);
    trimPanel(g,basalt,7,4,[](float u,float v) {
        return lerp(bezier({-.191f,.127f,.554f},{-.17f,.159f,.616f},{-.111f,.165f,.625f},{-.061f,.142f,.595f},u),
                    V3{-.146f+.094f*u,.144f,.312f-.047f*u},v)+out*(.015f*std::sin(u*Pi));
    },-.05f*out);
    g.tube(bearing-.048f*out,bearing+.021f*out,.032f,basalt,12);
    g.tube(bearing+.022f*out,bearing+.026f*out,.022f,satin,12);
    screw(g,bearing+.027f*out,.013f);
    // Bare alloy triangulation under the tail.
    const V3 link{-.303f,.125f,.637f}, upper{-.346f,.128f,.744f};
    g.cone(joint,link,.014f,.019f,satin,8);
    g.cone(link,{-.599f,.076f,.813f},.019f,.014f,satin,8);
    g.cone(link,upper,.017f,.022f,satin,8);
    g.cone(upper,mount,.021f,.014f,satin,8);
    g.cone(link,mount,.018f,.013f,satin,8);
    g.tube({-.24f,.135f,.668f},mount-.112f*Up,.012f,basalt,7);
    for(V3 p:{mount,joint,V3{.131f,.175f,.664f}}) {
        g.tube(p-.033f*out,p+.026f*out,.019f,basalt,10);
        screw(g,p+.026f*out,.011f);
    }
}

void powerUnit(Geo g) {
    halfHull(g,basalt,14,9,[](float u,float v) {
        const float x=lerp(-.091f,.249f,u);
        const float w=section(u,{{0,.089f},{.24f,.148f},{.78f,.155f},{1,.101f}});
        const float top=section(u,{{0,.482f},{.25f,.555f},{.81f,.541f},{1,.470f}});
        const float base=section(u,{{0,.332f},{.51f,.204f},{1,.254f}});
        return V3{x,w*std::sin(Pi*v),lerp(top,base,.5f-.5f*std::cos(Pi*v))};
    });
    // Forward-canted block and cam carrier, with the parting lines stepped
    // around the transverse casting.
    Geo motor=g.local({.151f,0,.42f},0,-.363f);
    auto block=[&](float lo,float hi,float w,float r,Mat m) {
        halfHull(motor,m,8,8,[&](float u,float v) {
            const float x=(2*u-1)*r;
            const float y=w*(1-.081f*std::pow(2*u-1,4.f));
            return V3{x,y*section(v,{{0,0},{.25f,.93f},{.5f,1},{.75f,.93f},{1,0}}),
                      lerp(hi,lo,section(v,{{0,0},{.25f,.04f},{.5f,.5f},{.75f,.96f},{1,1}}))};
        });
    };
    block(-.062f,.213f,.16f,.087f,basalt);
    block(.194f,.269f,.171f,.107f,casting);
    block(.265f,.295f,.167f,.099f,basalt);
    for(int i=0;i<5;++i) {
        const float z=.091f+.019f*i;
        motor.tube({-.083f,.156f,z},{.081f,.156f,z},.0052f,casting,6,false);
    }
    for(float x:{-.058f,.058f}) {
        motor.tube({x,.15f,.232f},{x,.172f,.232f},.032f,basalt,10);
        motor.tube({x,.172f,.232f},{x,.175f,.232f},.025f,casting,10);
        screw(motor,{x,.173f,.218f});
        motor.tube({.68f*x,.156f,.035f},{.68f*x,.16f,.206f},.005f,basalt,6);
    }
    bend(g,rubber(),.006f,12,[](float t){
        return bezier({.091f,.171f,.577f},{.113f,.218f,.469f},{.287f,.198f,.428f},{.353f,.176f,.556f},t);
    });
    bend(g,resin,.016f,11,[](float t){
        return bezier({.164f,.086f,.342f},{.256f,.139f,.257f},{.377f,.109f,.324f},{.356f,.119f,.44f},t);
    });
}

void caseCover(Geo g,V3 p,float r,float side,int bolts) {
    const V3 axis=side*out;
    g.tube(p-.052f*axis,p,r,basalt,16);
    g.cone(p,p+.012f*axis,r,.9f*r,casting,16);
    g.cone(p+.012f*axis,p+.018f*axis,.74f*r,.684f*r,basalt,16);
    g.cone(p+.018f*axis,p+.022f*axis,.64f*r,.54f*r,casting,16);
    for(int i=0;i<bolts;++i) {
        const V2 d=dir(Tau*i/bolts+.23f);
        const V3 lug=p+V3{d.x,0,d.y}*(r*.96f);
        g.tube(lug-.015f*axis,lug+.009f*axis,.009f,basalt,7);
        screw(g,lug+.009f*axis,.0055f,axis);
    }
}

void cooling(Geo g,Mat paint) {
    // The core bows forward at the center and leans back over the headers.
    const auto core=[](float u,float v) {
        return V3{.438f-.078f*v-.036f*u*u,.202f*u,.655f-.285f*v};
    };
    trimPanel(g,shadow,9,3,[&](float u,float v){return core(u,1-v);},-.036f*nose);
    skin(g,basalt,9,2,[&](float u,float v){return core(u,v)-.036f*nose;});
    for(int i=0;i<22;++i)
        skin(g,casting,6,1,[&](float u,float v){
            return core(u,(i+.35f+.26f*v)/22)+.001f*nose;
        },true);
    g.tube(core(1,0)-.018f*nose,core(1,1)-.018f*nose,.022f,basalt,8);
    const auto cheek=[](float u,float v) {
        const V3 top=bezier({.164f,.164f,.725f},{.214f,.214f,.763f},{.367f,.232f,.731f},{.472f,.192f,.666f},u);
        const V3 base=bezier({.175f,.171f,.704f},{.222f,.214f,.679f},{.364f,.238f,.634f},{.452f,.222f,.648f},u);
        return lerp(top,base,v)+.009f*std::sin(Pi*v)*out;
    };
    trimPanel(g,paint,13,5,cheek,{-.019f,-.037f,-.011f});
    skin(g,acid,14,1,[&](float u,float v) {
        const float line=section(u,{{0,.23f},{.72f,.738f},{.906f,.766f},{1,.16f}});
        return cheek(.051f+.909f*u-.022f*v,line+.089f*v)+.0016f*out;
    });
    // Slotted alloy return. Split the panel at the three openings.
    const auto shroud=[](float u,float v) {
        const float width=section(v,{{0,.089f},{.18f,.094f},{.737f,.062f},{1,.026f}});
        return V3{.415f-.065f*v+width*(u-.5f),.228f-.018f*v-.014f*(2*u-1)*(2*u-1),.648f-.175f*v+.007f*u};
    };
    for(int i=0;i<4;++i) {
        const float lo=i==0?0:.39f+.121f*(i-1),hi=i==3?1:.353f+.121f*i;
        trimPanel(g,satin,5,3,[&](float u,float v){return shroud(u,lerp(lo,hi,v));},-.02f*out);
        if(i==3) break;
        for(float start:{0.f,.798f})
            trimPanel(g,satin,2,1,[&](float u,float v){
                return shroud(start+(start==0?.353f:.202f)*u,hi+.037f*v);
            },-.02f*out);
    }
    for(float v:{.19f,.782f}) screw(g,shroud(.5f,v),.0065f);
    const V3 turn=shroud(.13f,.19f);
    g.tube(turn-.012f*out,turn+.075f*out,.01f,resin,8);
    g.ellipsoid(turn+.082f*out,{.016f,.042f,.013f},resin,10,5);
    g.ellipsoid(turn+.083f*out+.012f*nose,{.006f,.031f,.009f},Mat{0xd38e41,.24f,.38f},9,4);
}

void bellyPan(Geo g,Mat paint) {
    halfHull(g,resin,16,8,[](float u,float v) {
        const float x=lerp(-.35f,.352f,u);
        const float w=section(u,{{0,.064f},{.146f,.146f},{.57f,.172f},{.899f,.107f},{1,.025f}});
        const float top=section(u,{{0,.239f},{.179f,.32f},{.411f,.275f},{.818f,.227f},{1,.18f}});
        const float bottom=section(u,{{0,.184f},{.31f,.15f},{.711f,.149f},{1,.167f}});
        return V3{x,w*section(v,{{0,0},{.28f,.922f},{.46f,1},{.77f,.82f},{1,0}}),
                  lerp(top,bottom,section(v,{{0,0},{.195f,.05f},{.75f,.931f},{1,1}}))};
    });
    const auto blade=[](float u,float v) {
        const V3 a=bezier({-.215f,.154f,.251f},{-.149f,.187f,.294f},{.04f,.208f,.218f},{.147f,.166f,.193f},u);
        const V3 b=bezier({-.121f,.158f,.156f},{-.074f,.174f,.143f},{.126f,.153f,.152f},{.218f,.13f,.165f},u);
        return lerp(a,b,v)+out*(.012f*std::sin(v*Pi));
    };
    trimPanel(g,paint,14,4,blade,-.042f*out);
    for(float start:{.608f,.722f})
        skin(g,basalt,3,3,[&](float u,float v) {
            return blade(start+.063f*u-.143f*v,.123f+.59f*v)+.002f*out;
        });
    screw(g,blade(.145f,.19f),.007f);
    trimPanel(g,casting,12,4,[](float u,float v){
        const V3 a=bezier({-.14f,.161f,.269f},{-.014f,.203f,.335f},{.134f,.164f,.24f},{.292f,.095f,.218f},u);
        const V3 b=bezier({-.104f,.174f,.256f},{.056f,.209f,.217f},{.229f,.141f,.141f},{.359f,.028f,.178f},u);
        return lerp(a,b,v);
    },{-.016f,-.041f,-.005f});
}

void headers(Geo g) {
    for(float y:{-.105f,0.f,.105f}) {
        const V3 port{.30f,y,.628f}, knee{.314f,y*.91f,.324f};
        g.cone(port-.025f*nose,port+.012f*nose,.034f,.029f,casting,10);
        bend(g,steel(0xa68a6b,.38f),.0235f,12,[&](float u){
            return bezier(port,port+.066f*nose,knee+.15f*Up,knee,u);
        },out,10);
        bend(g,straw,.0235f,13,[&](float u){
            return bezier(knee,knee-.128f*Up,{.215f,.47f*y,.21f},{.081f,.47f*y,.202f},u);
        },out,10);
        g.tube(knee-.005f*Up,knee+.005f*Up,.0245f,steel(0x8a725e),10,false);
    }
    g.cone({.105f,0,.204f},{-.196f,0,.218f},.071f,.065f,steel(0x726b62),12);
}

void silencer(Geo g,V3 tip) {
    // Twin pipes from the underslung catalyst into one upswept brushed can.
    const Frame axis=pose(tip,0,-.6435011f);
    Geo can=g.local(axis);
    for(float h:{-.029f,.029f}) {
        const V3 end=axis.point({.356f,0,h});
        bend(g,straw,.026f,12,[&](float t){
            return bezier({-.216f,.08f,.233f+h},{-.307f,.203f,.217f+h},end+.126f*axis.x,end,t);
        },out,10);
        can.tube({.373f,0,h},{.394f,0,h},.028f,casting,10,false);
    }
    const auto wall=[](float u,float x) {
        const V2 d=dir(Tau*u);
        const float scale=section(x,{{0,.782f},{.014f,.955f},{.045f,1},{.32f,1},{.36f,.96f},{.38f,.682f}});
        return V3{x,(.061f-.011f*d.y)*d.x*scale,.088f*d.y*scale};
    };
    const auto band=[&](float start,float end,Mat m,int steps) {
        skin(can,m,16,steps,[&](float u,float v){return wall(u,lerp(start,end,v));});
    };
    band(0,.046f,resin,4);
    band(.046f,.051f,bright,1);
    band(.051f,.326f,steel(0xb4b0a7,.29f),2);
    band(.326f,.332f,casting,1);
    band(.332f,.38f,resin,3);
    for(float x:{0.f,.38f}) {
        const V3 center{x,0,0};
        for(int i=0;i<16;++i) {
            V3 a=wall(float(i)/16,x), b=wall(float(i+1)/16,x);
            if(x==0) std::swap(a,b);
            can.tri(center,a,b,basalt);
        }
    }
    for(float z:{-.029f,.029f}) {
        can.tube({-.007f,0,z},{.006f,0,z},.026f,satin,14,false);
        can.tube({-.0065f,0,z},{.001f,0,z},.0225f,shadow,14);
        can.torus({-.007f,0,z},nose,.024f,.0022f,bright,14,4);
    }
    const V3 hanger=axis.point({.188f,0,.079f}), bolt{-.509f,.179f,.579f};
    g.beam(hanger,bolt,.024f,.024f,satin);
    g.tube(bolt,{-.39f,.117f,.687f},.011f,satin,8);
    g.tube(bolt,{-.56f,.091f,.793f},.012f,satin,8);
    screw(g,bolt+.011f*out,.008f);
}

} // namespace

void speedTriple(Geo g,const Spec& s) {
    Mat paint=lacquer(s.color);
    paint.rough=.37f;
    Mesh right;
    Geo side{right};
    fuelCell(side,paint);
    seatAndCowl(side,paint);
    tailHardware(side,s.plate);
    headlight(side,paint);
    barMirror(side);
    chassis(side);
    powerUnit(side);
    cooling(side,paint);
    bellyPan(side,paint);
    mirrorBody(g,right);

    // Three throttle bodies feed the forward-inclined cylinder head.
    g.ellipsoid({.104f,0,.728f},{.227f,.135f,.103f},resin,14,7);
    for(float y:{-.098f,0.f,.098f}) {
        g.cone({.164f,y,.612f},{.074f,y,.717f},.032f,.043f,casting,9,false);
        g.tube({.14f,y,.64f},{.132f,y,.649f},.036f,satin,9,false);
    }
    // Central air duct under the clocks and the recessed filler in the tank spine.
    g.cone({.511f,0,.957f},{.692f,0,.835f},.067f,.042f,resin,12);
    g.ellipsoid({.68f,0,.846f},{.05f,.034f,.079f},resin,10,6);
    g.tube({.052f,0,1.024f},{.052f,0,1.037f},.066f,resin,22);
    g.tube({.052f,0,1.037f},{.052f,0,1.039f},.055f,basalt,20);
    g.tube({.052f,0,1.039f},{.052f,0,1.041f},.036f,shadow,16);
    for(int i=0;i<6;++i) screw(g,V3{.052f,0,1.039f}+V3{dir(Tau*i/6)*.047f,0},.004f,Up);
    const Frame stem=bikeHeadstock(s);
    g.tube(stem.origin-.236f*stem.z,stem.origin-.018f*stem.z,.06f,basalt,14);
    caseCover(g,{.017f,.185f,.468f},.104f,1,8);
    caseCover(g,{.173f,.164f,.395f},.067f,1,5);
    caseCover(g,{.135f,-.181f,.408f},.103f,-1,8);
    caseCover(g,{-.002f,-.155f,.494f},.059f,-1,5);
    headers(g);
    silencer(g,s.tailpipe);
}

void speedTripleLamps(Geo g,Mat brake,bool) {
    // The V in the middle and the two swept wings form one continuous stop light.
    for(float side:{-1.f,1.f}) {
        skin(g,brake,22,2,[&](float u,float v) {
            const float t=.94f*u;
            const float center=section(t,{{0,.88f},{.068f,.889f},{.245f,.935f},{.30f,.94f},
                                          {.55f,.934f},{.83f,.922f},{.94f,.915f}});
            const float base=tailFace(t,0,0).z,top=tailFace(t,1,0).z;
            const float z=center+(.5f-v)*(.013f-.006f*smooth(.82f,.94f,t));
            V3 p=tailFace(t,(z-base)/(top-base),.0035f);
            p.y*=side;
            return p;
        },side<0);
    }
}

} // namespace night

#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat weave{0x20232e,.29f,.34f};
constexpr Mat voidBlack{0x080a10,.83f};
constexpr Mat reveal = rubber(0x10111b);
constexpr Mat gunmetal = steel(0x444758,.32f);
constexpr Mat titanium = steel(0x989eb3,.23f);
constexpr Mat palladium = steel(0xd7dce2,.19f);
constexpr Mat copper = steel(0xbe8259,.27f);
constexpr Mat ceramic = lacquer(0x191b27);
constexpr Mat optic = glass(0x192637,.23f);
constexpr Mat guide = lit(0x78ccff,1.58f);
constexpr float tail = -2.263f, nose = 2.369f, scuttle = .98f, latch = 2.16f;

// Closed foil with independent edge normals. The chord runs forward and the
// span runs outboard, including on the little bridges between the pods.
void foil(Geo g,Mat finish,int chords,int spans,const auto& top,float thickness,V3 normal=Up) {
    auto low = [&](float u,float v) {
        return top(u,v)-normal*(thickness*(.38f+2.48f*u*(1-u)));
    };
    skin(g,finish,chords,spans,top);
    skin(g,weave,chords,spans,low,true);
    for (float end : {0.f,1.f}) {
        skin(g,end ? gunmetal : ceramic,spans,1,[&](float v,float t) {
            return lerp(low(end,v),top(end,v),t);
        },end==0);
    }
    if (top(0,0).y>0) {
        skin(g,weave,chords,1,[&](float u,float t){return lerp(low(u,0),top(u,0),t);});
    }
    skin(g,finish,chords,1,[&](float u,float t){return lerp(top(u,1),low(u,1),t);});
}

float beamWidth(float x) {
    return section(x,{{tail,.259f},{-1.91f,.301f},{-1.33f,.354f},{-.938f,.458f},
        {-.51f,.612f},{-.225f,.654f},{.27f,.637f},{.78f,.489f},{1.06f,.397f},
        {1.45f,.323f},{1.94f,.289f},{latch,.253f},{nose,.119f}});
}

float chine(float x) {
    return section(x,{{tail,.612f},{-1.71f,.716f},{-1.19f,.731f},{-.72f,.702f},
        {-.08f,.627f},{.47f,.592f},{scuttle,.572f},{1.32f,.505f},{1.94f,.362f},
        {latch,.32f},{nose,.234f}});
}

V3 cell(float x,float v) {
    float waist = smooth(1.13f,.29f,std::abs(x));
    float bottom = .096f+.047f*smooth(1.63f,2.28f,std::abs(x));
    float draw = .059f*smooth(.51f,1,v)+waist*(.127f*smooth(.07f,.72f,v)
                 -.064f*smooth(.73f,1,v))+.029f*std::sin(Pi*v);
    return {x,beamWidth(x)-draw,lerp(chine(x),bottom,v)};
}

// Cut the side shell on the very same stations as the swept glass above it.
constexpr V2 stations[]={{tail,-1.67f},{-1.67f,-1.65f},{-1.65f,-.789f},{-.789f,-.744f},
    {-.744f,-.735f},{-.735f,-.33f},{-.33f,.136f},{.136f,.161f},{.161f,.787f},
    {.787f,.796f},{.796f,.958f},{.958f,scuttle},{scuttle,latch},{latch,nose}};

float sweep(float x) {
    return x+.287f*smooth(-1.67f,-1.14f,x)*smooth(-.4f,-1.12f,x)
            -.235f*smooth(-.19f,.58f,x)*smooth(scuttle,.58f,x);
}

int steps(float a,float b) {
    if (a==tail) return 10;
    if (a==scuttle) return 17;
    if (a==latch) return 6;
    return std::max(1,int((b-a)*21));
}

void keel(Geo g,Mat finish) {
    for (auto [a,b] : stations) {
        int n=steps(a,b);
        bool cut=b-a<.01f;
        auto side=[&](float u,float h) {
            float x=sweep(lerp(a,b,u));
            return cell(x-.142f*h*smooth(scuttle,.70f,std::abs(x)),h);
        };
        auto strip = [&](float v0,float v1,Mat m,int count) {
            skin(g,cut ? reveal : m,n,count,[&](float u,float v) {
                return side(u,lerp(v0,v1,v));
            });
        };
        strip(0,.116f,finish,2);
        strip(.116f,.13f,ceramic,1);
        strip(.13f,.739f,finish,4);
        strip(.739f,1,weave,3);
        skin(g,voidBlack,n,1,[&](float u,float v){
            auto p=side(u,1);
            p.y*=v;
            return p;
        },true);
    }
}

V3 bubble(float x,float v) {
    const float apex=section(x,{{-1.67f,.768f},{-1.32f,.864f},{-.682f,1.036f},
        {-.33f,1.089f},{-.13f,1.081f},{.219f,1.003f},{.67f,.788f},{scuttle,.627f}});
    float swept=sweep(x);
    float w=beamWidth(swept), h=chine(swept);
    return bezier({x,0,apex},{x,w*.645f,apex},
                  {swept,w*.941f,lerp(h,apex,.756f)},{swept,w,h},v);
}

void glazing(Geo g,Mat finish) {
    // Laminated canopy. Give the wraparound clear panel, its reveal and the
    // exposed polished edges common stations so reflections reach the joints.
    for (auto [a,b] : stations) {
        if (a < -1.67f || a>=scuttle) continue;
        int n=steps(a,b);
        bool seam=b-a<.05f && b-a>.01f;
        auto pane=[&](float low,float high,int count,Mat m) {
            skin(g,m,n,count,[&](float u,float v){
                return bubble(lerp(a,b,u),lerp(low,high,v));
            });
        };
        pane(0,.484f,6,seam ? ceramic : glass(a<0 ? 0x101522 : 0x132436,.31f));
        pane(.484f,.509f,1,ceramic);
        pane(.509f,.528f,1,seam ? ceramic : gunmetal);
        pane(.528f,.59f,2,finish);
        pane(.59f,.607f,1,reveal);
        pane(.607f,.96f,6,seam ? ceramic : glass(0x101c2c,.22f));
        pane(.96f,.973f,1,steel(0x72798a,.16f));
        pane(.973f,1,1,reveal);
        skin(g,optic,n,1,[&](float u,float t){
            return bubble(lerp(a,b,u),.607f)-V3{0,.007f,.009f}*t;
        },true);
    }
    // A pair of flush pressure taps at the base of the side lights.
    for (float x : {-.456f,-.383f}) {
        V3 p=cell(x,.056f);
        g.tube(p-V3{0,.009f,0},p+V3{0,.007f,0},.012f,titanium,10);
        g.tube(p,p+V3{0,.009f,0},.006f,voidBlack,8);
    }
}

V3 foredeck(float x,float v) {
    float fold=smooth(scuttle,1.39f,x)*smooth(nose,1.93f,x);
    float ridge=.028f*fold*smooth(.31f,0,std::abs(v-.671f));
    float rise=section(x,{{scuttle,.627f},{1.26f,.575f},{1.91f,.415f},{latch,.354f},{nose,.256f}});
    auto curve=bezier({x,0,rise},{x,.645f*beamWidth(x),rise},
        {x,.941f*beamWidth(x),lerp(chine(x),rise,.756f)},cell(x,0),v);
    return curve+Up*ridge;
}

void bonnet(Geo g,Geo lid,Mat finish) {
    auto panel=[](float u,float v){return foredeck(lerp(scuttle,latch,u),v);};
    auto bottom=[&](float u,float v){
        float rib=.009f*smooth(.14f,0,std::abs(v-.6f))*smooth(0,.12f,u)*smooth(1,.86f,u);
        return panel(u,v)-Up*(.013f+rib);
    };
    skin(lid,finish,17,12,panel);
    skin(lid,weave,17,12,bottom,true);
    // Air extraction slots and bridge vanes travel with the lid.
    auto slot=[&](float u,float v) {
        float w=.156f-.094f*u;
        return panel(.119f+.6f*u+.056f*v,.39f+.095f*u+w*(2*v-1));
    };
    skin(lid,voidBlack,16,4,[&](float u,float v){return slot(u,v)+Up*.003f;});
    for (int i=0;i<8;++i) {
        skin(lid,i==0 ? titanium : gunmetal,2,5,[&](float u,float v){
            return slot(.024f+i*.088f+u*.046f,v)+Up*(.004f+.009f*(1-u));
        });
    }
    for (float end : {0.f,1.f}) {
        skin(lid,reveal,12,1,[&](float v,float t){
            return lerp(bottom(end,v),panel(end,v),t);
        },end==0);
        skin(lid,reveal,1,12,[&](float u,float v){
            return panel(end+(end ? -1 : 1)*.006f*u,v)+Up*.0015f;
        },end!=0);
    }
    skin(lid,reveal,17,1,[&](float u,float t){return lerp(panel(u,1),bottom(u,1),t);});
    skin(lid,reveal,17,1,[&](float u,float v){return panel(u,.984f+.016f*v)+Up*.0015f;});

    // The exposed front inverter sits below the release plane, in its own tub.
    auto tray=[&](float u,float v) {
        auto p=panel(u,v);
        return V3{p.x,p.y*.845f,p.z-.117f};
    };
    skin(g,voidBlack,17,12,tray);
    skin(g,weave,17,1,[&](float u,float t){return lerp(tray(u,1),panel(u,1)-Up*.018f,t);});
    skin(g,reveal,17,1,[&](float u,float t){
        return lerp(panel(u,1)-Up*.018f,cell(panel(u,1).x,.06f),t);
    });
    for (float end : {0.f,1.f}) {
        skin(g,gunmetal,12,1,[&](float v,float t){
            return lerp(tray(end,v),panel(end,v)-Up*.018f,t);
        },end!=0);
    }
    Geo unitBox=g.local({1.479f,0,.414f},0,-.215f);
    unitBox.box({0,.103f,0},{.578f,.205f,.106f},gunmetal);
    for (int i=0;i<11;++i) unitBox.box({-.241f+.046f*i,.112f,.059f},{.017f,.17f,.02f},titanium);
    unitBox.tube({-.286f,.222f,.04f},{.322f,.222f,.04f},.014f,copper);
    skin(g,finish,6,12,[](float u,float v){return foredeck(lerp(latch,nose,u),v);});
    skin(g,ceramic,12,4,[](float v,float t) {
        auto p=cell(nose,1-t);
        p.y*=v;
        return p+(foredeck(nose,v)-V3{nose,beamWidth(nose)*v,chine(nose)})*t;
    });
}

// Positive q always points away from the cabin. Both pod pairs have the
// same arch construction, but dissimilar crowns and different end optics.
constexpr float root = -.731f, jamb = .439f;
float tip(bool front) { return front ? .851f : .869f; }

V3 podCrown(float axle,float q,float v) {
    bool front=axle>0;
    float edge=front ?
        section(q,{{root,.371f},{-.494f,.589f},{-.28f,.749f},{-.12f,.821f},{0,.837f},
                   {.201f,.791f},{.373f,.691f},{.68f,.561f},{tip(true),.515f}}) :
        section(q,{{root,.486f},{-.505f,.659f},{-.295f,.794f},{-.149f,.856f},{0,.878f},
                   {.221f,.825f},{.393f,.748f},{.67f,.705f},{tip(false),.655f}});
    float beam=section(q,{{root,.911f},{-.517f,.989f},{-.25f,1.034f},{0,1.05f},
                          {.253f,1.043f},{.51f,1.019f},{tip(front),front?.986f:.993f}});
    float inside=section(q,{{root,.738f},{-.445f,.667f},{0,.621f},{.45f,.638f},
                            {tip(front),front?.616f:.598f}});
    float lift=.067f-.037f*smooth(.27f,.865f,std::abs(q));
    float turn=smooth(jamb,tip(front),q);
    float lateral=v-.545f;
    float x=axle+(front ? 1 : -1)*(q-turn*(.175f*lateral*lateral+.042f*lateral));
    float z=edge+lift*4*v*(1-v)*(.619f+.578f*v);
    return {x,lerp(inside,beam,v),z};
}

void nacelle(Geo g,Mat finish,float axle,float radius) {
    const bool front=axle>0;
    // Roll a short painted return over a black pressure liner. Use a larger
    // radius in X for the swept shoulder of the front tire at full lock.
    auto arch=[&](float u) {
        float k=2*u-1, foot=sat((std::abs(k)-.8f)*5);
        float angle=1.483f*clamp(k/.8f,-1,1);
        float q=lerp(.4f,jamb/std::sin(1.483f),foot)*std::sin(angle);
        return V2{q,lerp(radius+.085f+(radius+(front ? .048f : .034f))*std::cos(angle),.141f,foot)};
    };
    auto segment=[&](auto path,int n,Mat lining) {
        auto top=[&](float u,float v){return podCrown(axle,path(u).x,v);};
        auto rim=[&](float u,float v) {
            auto p=top(u,v);
            p.z=path(u).y;
            return p;
        };
        auto ribbon=[&](float a,float b,int rows,Mat m) {
            skin(g,m,n,rows,[&](float u,float v) { return top(u,lerp(a,b,v)); },!front);
        };
        ribbon(0,.174f,2,finish);
        ribbon(.174f,.198f,1,ceramic);
        ribbon(.198f,.233f,1,guide);
        ribbon(.233f,.244f,1,palladium);
        ribbon(.244f,.262f,1,ceramic);
        ribbon(.262f,.806f,5,finish);
        ribbon(.806f,1,3,finish);
        for (float side : {0.f,1.f}) {
            auto flank=[&](float u,float v) {
                auto a=top(u,side), b=rim(u,side);
                float height=a.z-b.z;
                auto p=lerp(a,b,v);
                float scale=smooth(.03f,.39f,height);
                p.y+=(side ? -1 : 1)*scale*(.041f*std::sin(Pi*v)+.023f*v);
                return p;
            };
            skin(g,finish,n,4,[&](float u,float v){return flank(u,.93f*v);},front==(side==0));
            skin(g,side ? finish : weave,n,1,[&](float u,float v){
                return flank(u,.93f+.07f*v);
            },front==(side==0));
        }
        auto under=[&](float u,float v) {
            auto p=rim(u,v);
            p.y+=.023f*(1-2*v)*smooth(.03f,.39f,top(u,0).z-p.z);
            return p;
        };
        skin(g,lining,n,path(0).x>0 ? 9 : 2,[&](float u,float v){return under(u,.94f*v);},front);
        skin(g,finish,n,1,[&](float u,float v){return under(u,.94f+.06f*v);},front);
    };
    segment([&](float u){
        return V2{lerp(root,-jamb,u),lerp(.25f,.141f,smooth(0,1,u))};
    },6,weave);
    segment(arch,40,reveal);
    float chin=front ? .346f : .477f;
    segment([&](float u){
        return V2{lerp(jamb,tip(front),u),lerp(.141f,chin,smooth(.18f,1,u))};
    },9,weave);
    for (float q : {root,tip(front)}) {
        auto cap=[&](float v,float t) {
            auto p=podCrown(axle,q,v);
            float z=q==root ? .25f : chin;
            float scale=smooth(.03f,.39f,podCrown(axle,q,0).z-z);
            p.z=lerp(p.z,z,t);
            p.y+=(1-2*v)*scale*(.041f*std::sin(Pi*t)+.023f*t);
            return p;
        };
        for (auto [a,b] : {V2{0,.174f},V2{.174f,.262f},V2{.262f,.806f},V2{.806f,1}}) {
            int n=a==0 ? 2 : a==.262f ? 5 : a==.806f ? 3 : 4;
            skin(g,q==root ? weave : ceramic,n,4,[&](float v,float t){
                return cap(lerp(a,b,v),.93f*t);
            },front==(q>0));
            skin(g,gunmetal,n,1,[&](float v,float t){
                return cap(lerp(a,b,v),.93f+.07f*t);
            },front==(q>0));
        }
    }
    // Recessed cooling gills along the outboard ridge.
    for (int i=0;i<5;++i) {
        auto vent=[&](float u,float v){
            float q=-.304f+.054f*i+.064f*v;
            return podCrown(axle,q+.031f*u,.521f+.294f*v)+Up*.003f;
        };
        skin(g,voidBlack,1,6,vent,!front);
        skin(g,gunmetal,2,6,[&](float u,float v){
            return vent(.48f+.52f*u,v)+Up*(.007f-.005f*u);
        },!front);
    }
}

// The same curved lens datum locates the lamp buckets and switched cores.
// Offsets face outward on both ends. Rear guides curl down at their tips.
V3 lens(bool front,float t,float h,float depth) {
    float d=t-.5f;
    float y=front ? .816f+.341f*d-.04f*d*d : .797f+.344f*d;
    float z=(front ? .456f : .593f)+(front ? .072f : .082f)*d
           -(front ? .036f : .067f)*smooth(.796f,1,t);
    if(front) h*=.55f+.935f*std::sin(Pi*t)+.24f*smooth(.69f,1,t);
    float x=(front ? 2.286f : 2.303f)-.039f*d-.127f*d*d+depth;
    return {front ? x : -x,y,z+h};
}

void bucket(Geo g,bool front) {
    auto layer=[&](float a,float b,float z0,float z1,float depth,Mat m) {
        skin(g,m,16,1,[&](float u,float v){
            return lens(front,lerp(a,b,u),lerp(z0,z1,v),depth);
        },!front);
    };
    auto edge=[&](float h,float outer,Mat m){
        skin(g,m,16,1,[&](float u,float v){
            return lens(front,u,lerp(outer,h,v),lerp(-.06f,0.f,v));
        },front==(h>0));
    };
    edge(.036f,.05f,titanium);
    edge(-.048f,-.059f,gunmetal);
    for (float end : {0.f,1.f}) {
        skin(g,weave,1,1,[&](float u,float v){
            return lens(front,end,lerp(lerp(-.059f,-.048f,u),lerp(.05f,.036f,u),v),
                        lerp(-.06f,0.f,u));
        },front==(end!=0));
    }
    layer(0,1,-.048f,.036f,0,optic);
    layer(0,1,.023f,.033f,.002f,front ? guide : lit(0xff2234,1.63f));
    layer(.022f,.981f,-.044f,-.04f,.002f,palladium);
    if (front) {
        // Five flared reflector cells follow the pod's rolled leading edge.
        for (int i=-2;i<=2;++i) {
            float center=.5f+.157f*i;
            auto cell=[&](float u,float v,float scale,float depth){
                float t=center+scale*(.068f*u+.009f*v);
                return lens(true,t,.02f*v*scale,depth);
            };
            for(float side:{-1.f,1.f}) {
                skin(g,gunmetal,2,1,[&](float u,float v){
                    return cell(2*u-1,side,1-.33f*v,.002f+.007f*v);
                },side>0);
                skin(g,titanium,2,1,[&](float u,float v){
                    return cell(side,2*u-1,1-.33f*v,.002f+.007f*v);
                },side<0);
            }
            skin(g,lit(0xe5f5ff,4.2f),2,2,[&](float u,float v){
                return cell(2*u-1,2*v-1,.67f,.009f+.004f*std::sin(Pi*u)*std::sin(Pi*v));
            });
        }
        layer(.087f,.903f,-.036f,-.027f,.003f,guide);
    } else {
        layer(.018f,.982f,-.018f,.018f,.002f,glass(0x651021,.16f));
        layer(.032f,.966f,-.033f,-.026f,.002f,lit(0xfe202f,.91f));
        for (int i=0;i<6;++i) {
            float a=.56f+.06f*i;
            layer(a,a+.015f,-.04f,-.035f,.003f,titanium);
        }
        layer(.087f,.32f,-.041f,-.026f,.004f,steel(0x84909e,.18f));
    }
}

void crosswind(Geo g,Mat finish) {
    // High Bridge test hardware: a suspended pressure probe just below the
    // mirror, and a swept brace that carries its wiring back into the cell.
    foil(g,weave,4,12,[](float u,float v) {
        return V3{.465f-.156f*v+u*lerp(.132f,.065f,v),.466f+.427f*v,
                  .562f+.159f*smooth(0,1,v)+.028f*std::sin(Pi*u)};
    },.032f);
    V3 p{.335f,.904f,.747f};
    g.ellipsoid(p,{.117f,.114f,.044f},finish,16,7);
    g.ellipsoid(p+V3{-.056f,0,-.001f},{.073f,.103f,.038f},ceramic,16,7);
    g.ellipsoid(p+V3{-.086f,0,0},{.049f,.088f,.03f},glass(0x577086),16,7);
    g.tube({.297f,.878f,.687f},{.458f,.878f,.687f},.009f,titanium,8);
    g.cone({.45f,.878f,.687f},{.525f,.878f,.687f},.01f,.004f,palladium,8);
    g.tube({.489f,.878f,.687f},{.502f,.878f,.687f},.007f,copper,8);
    g.tube({.341f,.878f,.687f},{.341f,.878f,.724f},.009f,gunmetal,8);
}

void waist(Geo g,Mat finish) {
    // Two open channels: air travels either side of the cell along a shaped
    // floor, spilling over a curled outer edge below the floating scissor rail.
    foil(g,weave,18,9,[](float u,float v){
        float x=lerp(-.995f,.995f,u);
        float roll=smooth(.697f,1,v);
        float width=.936f+.044f*x*x-.056f*smooth(.84f,.05f,std::abs(x));
        return V3{x,lerp(.235f,width,v),
            .123f+.089f*roll+.065f*x*x*(1-roll)+.016f*std::cos(Pi*v)};
    },.037f);
    auto rail=[](float x,float v) {
        float y=section(x,{{-.912f,.872f},{-.607f,.832f},{.13f,.711f},
                           {.479f,.737f},{.893f,.883f}});
        float z=section(x,{{-.912f,.572f},{-.562f,.476f},{.029f,.359f},
                           {.455f,.319f},{.893f,.398f}});
        return V3{x,y+.094f*(v-.5f),z+.066f*v+.04f*std::sin(Pi*v)};
    };
    foil(g,finish,26,5,[&](float u,float v){return rail(lerp(-.912f,.893f,u),v);},.058f);
    skin(g,guide,26,1,[&](float u,float v) {
        return rail(lerp(-.892f,.861f,u),.832f+.122f*v)+Up*.004f;
    });
    // Taper the cooling inlet into the cell beneath the floating rail.
    auto inlet=[](float u,float v,float depth) {
        float x=lerp(-.548f+.068f*v,.118f-.164f*v,u);
        float h=lerp(.439f+.183f*u,.809f-.025f*u,v);
        return cell(x,h)+V3{0,depth,0};
    };
    auto throat=[&](float u,float v,float depth) {
        return inlet(.023f+.954f*u,.095f+.81f*v,depth);
    };
    skin(g,voidBlack,9,4,[&](float u,float v){return throat(u,v,.015f);});
    for (float end : {0.f,1.f}) {
        skin(g,end ? gunmetal : weave,9,1,[&](float u,float t){
            return lerp(inlet(u,end,-.006f),throat(u,end,.039f),t);
        },end!=0);
        skin(g,ceramic,1,4,[&](float t,float v){
            return lerp(inlet(end,v,-.006f),throat(end,v,.039f),t);
        },end!=0);
        skin(g,reveal,9,1,[&](float u,float t){return throat(u,end,.039f-.024f*t);},end!=0);
        skin(g,reveal,1,4,[&](float t,float v){return throat(end,v,.039f-.024f*t);},end!=0);
    }
    for (int i=0;i<6;++i) {
        skin(g,i==0 ? titanium : gunmetal,1,4,[&](float u,float v) {
            return throat(.021f+.111f*i+.065f*v+.055f*u,v,.036f-.024f*u);
        });
    }
    // Angled shear links terminate in shouldered pivots on the inboard sill.
    for (float sign : {-1.f,1.f}) {
        V3 link{sign*.59f,.794f,.192f};
        V3 upper=rail(sign*.688f,.37f)-Up*.033f;
        g.beam(link,upper,.056f,.068f,ceramic);
        g.tube(link-V3{0,.047f,0},link+V3{0,.039f,0},.033f,titanium,12);
        g.tube(link,link+V3{0,.043f,0},.018f,gunmetal,6);
        g.tube(upper,{sign*.54f,.413f,upper.z-.082f},.019f,gunmetal,10);
        g.tube(link,{sign*.73f,.39f,.15f},.028f,weave,10);
    }
}

// The inboard end of each drive unit is visible through the tunnel.
// Stop the torque tube short of the swept hub, especially at steering lock.
void driveBridge(Geo g,float axle,float radius) {
    bool front=axle>0;
    V3 hub{axle,front ? .546f : .649f,radius};
    V3 out{0,1,0};
    V3 rootPoint{axle,.267f,radius};
    g.tube(rootPoint,hub-out*.023f,.032f,gunmetal,12,false);
    g.cone(rootPoint,rootPoint+out*.148f,.091f,.061f,ceramic,16);
    g.tube(rootPoint+out*.124f,rootPoint+out*.135f,.071f,titanium,16);
    g.tube(hub-out*.072f,hub,.046f,weave,12);
    for (int i=0;i<4;++i) {
        V3 collar=hub-out*(.064f-.016f*i);
        g.tube(collar,collar+out*.009f,.052f,i ? gunmetal : copper,12);
    }
    for (float sign : {-1.f,1.f}) {
        V3 pickup=hub-out*.049f+Up*.051f;
        V3 arm=rootPoint+V3{sign*.255f,0,.063f};
        g.beam(arm,pickup,.038f,.026f,weave);
        g.tube(arm+Up*.014f,pickup+Up*.012f,.006f,titanium,6);
        g.tube(rootPoint+V3{sign*.211f,0,-.077f},hub-out*.058f-Up*.035f,
               .016f,gunmetal,8);
    }
}

void tunnels(Geo g,Mat finish,bool front) {
    float sign=front ? 1 : -1;
    auto floor=[&](float u,float v) {
        float lip=(front ? 2.358f : 2.355f)-.063f*smooth(.2f,.58f,v)
                  -.126f*smooth(.827f,1,v);
        float run=front ? u : 1-u;
        float x=lerp(1.845f,lip,run);
        float z=.142f-.026f*std::sin(Pi*v)+.043f*smooth(.782f,1,v);
        z+=(front ? -.009f : .075f)*run*run+.019f*std::sin(Pi*run);
        return V3{sign*x,lerp(.105f,1.027f,v),z};
    };
    foil(g,weave,5,17,floor,.041f);
    skin(g,titanium,1,17,[&](float u,float v){
        return floor((front ? .941f : 0.f)+.059f*u,v)+Up*.002f;
    });
    // Upswept outside cheek, with a separate pressure fence inside its throat.
    for (float rail : {.522f,.951f}) {
        auto cheek=[&](float u,float v) {
            V3 base=floor(front ? .242f+.51f*u : .216f+.51f*u,rail);
            float offset=rail>.8f ? -.039f : .079f;
            return base+V3{sign*.026f*v,offset*v+.029f*std::sin(Pi*v),
                           lerp(-.017f,front ? .297f : .37f,v)};
        };
        foil(g,rail>.8f ? finish : weave,4,6,cheek,.019f,{0,-1,0});
    }
    for (int i=0;i<3;++i) {
        float v=.205f+.092f*i;
        if (front) {
            g.beam(floor(0,v)-Up*.015f,floor(1,v)-Up*.016f,.011f,.041f,weave);
            continue;
        }
        // The strakes pierce the diffuser ramp and flare at its exit.
        auto strake=[&](float u,float h,float side) {
            V3 p=floor(u,v);
            float flare=(1-u)*(1-u);
            p.x+=.064f*(1-h)*(1-u);
            p.y+=.013f*side+.028f*flare*(1-h);
            p.z=lerp(.093f,p.z+.077f*flare,h);
            return p;
        };
        for (float end : {0.f,1.f}) {
            skin(g,weave,5,1,[&](float u,float h){return strake(u,h,end);},end!=0);
            skin(g,end ? gunmetal : ceramic,5,1,[&](float u,float t){
                return strake(u,end,t);
            },end==0);
            skin(g,end ? weave : titanium,1,1,[&](float h,float t){
                return strake(end,h,t);
            },end!=0);
        }
    }
    // Cascade under each lamp. Leave the inner channel open all the way
    // through and turn the air outboard before it can strike the tire.
    for (int i=0;i<(front ? 2 : 3);++i) {
        foil(g,i==0 ? gunmetal : ceramic,3,8,[&](float u,float v) {
            float x=2.022f+.135f*(front ? u : 1-u)+.043f*v;
            return V3{sign*x,lerp(.655f,.992f,v),
                      (front ? .219f : .269f)+.066f*i+.044f*v*v+.016f*std::sin(Pi*u)};
        },.023f);
    }
    // A small horizontal turning vane ties the inner walls to the nose.
    foil(g,finish,4,10,[&](float u,float v){
        float x=(front ? 2.03f : 2.071f)+.194f*u-.09f*std::sin(Pi*v);
        return V3{front ? x : -x,.179f+.573f*v,
                  (front ? .271f : .417f)+.109f*v+.037f*std::sin(Pi*u)-.058f*std::sin(Pi*v)};
    },.042f);
}

void stern(Geo g,Mat finish) {
    auto deck=[](float u,float v) {
        float x=lerp(tail,-1.67f,u);
        float h=lerp(.649f,.768f,smooth(-2.36f,-1.67f,x));
        float w=beamWidth(x);
        return bezier({x,0,h},{x,.645f*w,h},{x,.941f*w,lerp(chine(x),h,.756f)},cell(x,0),v);
    };
    skin(g,finish,10,8,[&](float u,float v){return deck(u,.51f*v);});
    skin(g,ceramic,10,5,[&](float u,float v){return deck(u,.51f+.266f*v);});
    skin(g,finish,10,4,[&](float u,float v){return deck(u,.776f+.224f*v);});
    for (int i=0;i<9;++i) {
        skin(g,gunmetal,2,5,[&](float u,float v) {
            return deck(.16f+.086f*i+.048f*u+.054f*v,.528f+.237f*v)+Up*(.016f-.012f*u);
        });
    }
    skin(g,weave,16,12,[&](float v,float t) {
        auto p=cell(tail,1-t);
        p.y*=v;
        return p+Up*((deck(0,v).z-chine(tail))*smooth(.87f,1,t));
    },true);

    // Half of the remote radiator. A shallow dished scroll and overlapping
    // guide vanes surround the central electric drive cap.
    auto scroll=[](float t,float r,float depth) {
        float a=Pi*(t-.5f);
        return V3{tail-depth,r*std::max(0.f,std::cos(a)),.491f+r*std::sin(a)};
    };
    auto ring=[&](float r0,float r1,float a,float b,Mat m) {
        skin(g,m,24,1,[&](float t,float v){
            return scroll(t,lerp(r0,r1,v),lerp(a,b,v));
        });
    };
    ring(.001f,.118f,.003f,.003f,voidBlack);
    ring(.112f,.119f,.003f,.037f,gunmetal);
    ring(.119f,.126f,.037f,.038f,titanium);
    ring(.126f,.136f,.038f,-.008f,ceramic);
    ring(.026f,.034f,.046f,.018f,copper);
    ring(.001f,.026f,.05f,.046f,ceramic);
    for (int i=0;i<12;++i) {
        skin(g,i%3 ? gunmetal : titanium,2,4,[&](float u,float v){
            float t=(i+.465f*u+.52f*v*v)/12;
            return scroll(t,lerp(.029f,.116f,v),.011f+.019f*u+.003f*v);
        });
    }
    for (int i=0;i<5;++i) {
        float y=.162f+.016f*i;
        g.beam({-2.267f,y-.018f,.386f},{-2.273f,y,.584f},.012f,.014f,gunmetal);
    }
}

void plateCradle(Geo g) {
    g.box({-2.281f,0,.276f},{.048f,.401f,.17f},ceramic);
    for (float side : {-1.f,1.f}) {
        g.box({-2.302f,.194f*side,.276f},{.021f,.013f,.165f},gunmetal);
        g.box({-2.303f,0,.276f+.079f*side},{.018f,.382f,.009f},gunmetal);
        V3 bolt{-2.312f,.194f*side,.276f};
        g.tube(bolt,bolt-V3{.005f,0,0},.005f,titanium,6);
        g.box({-2.31f,.126f*side,.351f},{.012f,.049f,.006f},lit(0xdce8fa,.7f));
    }
}

V3 plane(int tier,float u,float v) {
    float t=tier*.5f;
    float bow=smooth(.19f,.861f,v);
    float tipRise=smooth(.776f,1,v);
    float x=-2.369f+.065f*(1-t)+.118f*bow-.032f*tipRise;
    float z=.681f+.145f*t+.061f*bow+.079f*tipRise+.025f*(1-u);
    float camber=.024f*std::sin(Pi*u);
    return {x+lerp(.132f,.244f,t)*u,v*lerp(.938f,1.016f,t),z+camber};
}

void triplane(Geo g,Mat finish) {
    for (int tier=0;tier<3;++tier) {
        foil(g,tier==2 ? finish : ceramic,5,18,[&](float u,float v) {
            return plane(tier,u,v);
        },.023f);
        skin(g,tier==2 ? titanium : gunmetal,1,18,[&](float u,float v) {
            return plane(tier,.049f*u,v)+Up*.003f;
        });
    }
    // Pass the wing load directly into the rear pods. Blades turn up to meet
    // the end fences, clear of the two open exits under the lowest plane.
    for (float v : {.401f,.976f}) {
        auto stay=[&](float u,float t) {
            auto p=plane(2,u,v);
            auto rootPoint=v>.8f ? V3{-2.187f+.21f*u,.904f,.655f}
                                  : V3{-2.142f+.227f*u,.233f,.61f};
            return lerp(rootPoint,p,t)+V3{.064f*std::sin(Pi*t),0,.018f*t*t};
        };
        for (float side : {-1.f,1.f}) {
            skin(g,v>.8f ? finish : weave,5,9,[&](float u,float t){
                return stay(u,t)+V3{0,side*.011f,0};
            },side>0);
            float edge=side<0 ? 0 : 1;
            skin(g,gunmetal,1,9,[&](float w,float t){
                return stay(edge,t)+V3{0,lerp(-.011f,.011f,w),0};
            },side<0);
            skin(g,titanium,5,1,[&](float u,float w){
                return stay(u,edge)+V3{0,lerp(-.011f,.011f,w),0};
            },side<0);
        }
    }
    V3 pivot{-2.126f,.676f,.693f};
    g.tube(pivot-V3{0,.038f,0},pivot+V3{0,.038f,0},.033f,gunmetal,12);
    g.tube(pivot+V3{0,.037f,0},pivot+V3{0,.044f,0},.017f,copper,8);
    g.tube(pivot,{-2.083f,.708f,.797f},.018f,ceramic,10);
    g.tube({-2.088f,.705f,.783f},{-2.069f,.726f,.896f},.011f,titanium,10);
}

} // namespace

void parallax(Geo g,const Spec& s,Mesh* hood) {
    Mesh right,cover;
    Geo half{right};
    Mat finish=lacquer(s.color);
    keel(half,finish);
    glazing(half,finish);
    bonnet(half,{cover},finish);
    stern(half,finish);
    crosswind(half,finish);
    waist(half,finish);
    for (bool front : {false,true}) {
        float axle=(front ? .5f : -.5f)*s.wheelbase;
        float radius=front ? s.frontRadius : s.rearRadius;
        nacelle(half,finish,axle,radius);
        driveBridge(half,axle,radius);
        bucket(half,front);
        tunnels(half,finish,front);
    }
    triplane(half,finish);
    mirrorBody(g,right);
    plateCradle(g);
    mirrorBody(hood ? Geo{*hood} : g,cover);
}

void parallaxLamps(Geo g,Mat brake,bool reversing) {
    for (float side : {-1.f,1.f}) {
        auto strip=[&](float a,float b,float lo,float hi,int n,Mat m) {
            skin(g,m,n,1,[&](float u,float v){
                V3 p=lens(false,lerp(a,b,u),lerp(lo,hi,v),.006f);
                p.y*=side;
                return p;
            },side>0);
        };
        strip(.018f,.982f,-.018f,.018f,16,brake);
        if (reversing) strip(.087f,.32f,-.041f,-.026f,4,lit(0xfff6e8,6));
    }
}

} // namespace night

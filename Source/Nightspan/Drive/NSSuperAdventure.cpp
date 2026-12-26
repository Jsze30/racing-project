#include "NSPanels.h"

namespace night {
namespace {

constexpr V3 forward{1,0,0},out{0,1,0};
constexpr Mat enamel=lacquer(0x191B20), slate{0x36383D,.36f,.21f}, graphite=steel(0x424449,.41f);
constexpr Mat alloy=steel(0xA5A6A4,.34f), nickel=steel(0xD6D3C9,.28f), hot=steel(0xB79B7F,.35f);
constexpr Mat leather{0x25252A,.68f}, welt{0x48484B,.59f}, red{0x83151B,.17f,.26f};
constexpr Mat running=lit(0xEAF6FF,4.4f), amber=lit(0xFF791C,.72f);

// Rounded transverse sections, ordered aft to forward. Each station locates
// the center and gives the half width and half height of the section.
void form(Geo g,Mat m,std::initializer_list<std::array<float,5>> stations,int sides=12,float fullness=.38f) {
    const int last=int(stations.size())-1;
    auto shell=[&](float u,float v) {
        const int i=std::min(last-1,int(v*last));
        const auto* a=stations.begin()+i;
        auto at=[&](int k){return lerp(a[0][k],a[1][k],v*last-i);};
        const V2 d=dir(Tau*u);
        return V3{at(0),at(1)+at(3)*d.x*(1+fullness*d.y*d.y),
                        at(2)+at(4)*d.y*(1+fullness*d.x*d.x)};
    };
    skin(g,m,sides,last,shell);
    for(float v:{0.f,1.f}) {
        const V3 n=v>0?forward:-forward;
        const auto base=g.vertex(lerp(shell(0,v),shell(.5f,v),.5f),n,{},m);
        for(int i=0;i<=sides;++i) {
            const auto p=g.vertex(shell(float(i)/sides,v),n,{},m);
            if(i>0) {
                if(v>0) g.face(base,p-1,p);
                else g.face(base,p,p-1);
            }
        }
    }
}

void bend(Geo g,Mat m,float r,V3 a,V3 b,V3 c,V3 d,int steps=8) {
    const V3 ref=unit(cross(b-a,d-c),out);
    skin(g,m,8,steps,[&](float u,float v) {
        const V3 axis=unit(bezier(a,b,c,d,sat(v+.002f))-bezier(a,b,c,d,sat(v-.002f)));
        const V3 y=unit(cross(axis,ref),Up);
        const V2 p=dir(Tau*u);
        return bezier(a,b,c,d,v)+r*(y*p.x+cross(axis,y)*p.y);
    });
}

// The tank rolls over the spine, breaks at the high shoulder, then
// doubles back around the radiator outlet into a low fuel pocket.
V3 flank(int row,float t) {
    constexpr V3 seams[][4]={
        {{-.146f,0,.828f},{.003f,0,1.198f},{.216f,0,1.082f},{.453f,0,1.018f}},
        {{-.148f,.088f,.815f},{.017f,.183f,1.153f},{.268f,.203f,1.003f},{.521f,.150f,.988f}},
        {{-.158f,.107f,.794f},{.038f,.205f,1.157f},{.204f,.249f,1.010f},{.623f,.219f,.875f}},
        {{-.170f,.112f,.761f},{.018f,.209f,.936f},{.313f,.307f,.873f},{.617f,.257f,.857f}},
        {{-.161f,.109f,.733f},{.065f,.193f,.831f},{.334f,.290f,.825f},{.534f,.280f,.786f}},
        {{-.101f,.126f,.692f},{.026f,.177f,.714f},{.168f,.262f,.739f},{.196f,.280f,.713f}},
        {{.009f,.147f,.605f},{.086f,.213f,.614f},{.261f,.262f,.639f},{.297f,.284f,.564f}},
        {{.033f,.159f,.557f},{.120f,.252f,.557f},{.337f,.290f,.547f},{.405f,.264f,.504f}},
        {{.080f,.158f,.371f},{.170f,.220f,.350f},{.337f,.243f,.334f},{.403f,.218f,.425f}},
        {{.122f,.101f,.342f},{.204f,.127f,.319f},{.317f,.135f,.321f},{.376f,.129f,.408f}}
    };
    const auto& p=seams[row];
    return bezier(p[0],p[1],p[2],p[3],t);
}

V3 panelAt(int row,float t,float v) {
    constexpr float bulge[]={.018f,.006f,.007f,.003f,.011f,.009f,.005f,.012f,.003f};
    const V3 a=flank(row,t),b=flank(row+1,t);
    return lerp(a,b,v)+4*v*(1-v)*bulge[row]*(row==0?Up:out);
}

void tank(Geo g,Mat paint) {
    const Mat finish[]={enamel,slate,paint,paint,paint,paint,paint,Plastic,graphite};
    for(int i=0;i<9;++i) {
        skin(g,finish[i],14,i==0?6:3,[&](float u,float v){return panelAt(i,u,v);});
        // Return the cut edge into the duct and the rear edge under the rider's knee.
        for(float t:{0.f,1.f}) {
            skin(g,i<2?enamel:Plastic,3,1,[&](float u,float v) {
                V3 p=panelAt(i,t,u);
                p.y=lerp(p.y,std::min(p.y,t>0?.147f:.062f),v);
                p.x+=v*(t>0?-.021f:.018f);
                return p;
            },t>0);
        }
    }
    skin(g,Plastic,14,1,[](float u,float v){return lerp(flank(9,u),flank(0,u),v);});
    // Broken black chevrons with a narrow silver keyline following the crease.
    auto graphic=[&](Mat m,float a,float b,float c,float d,float low,float high) {
        skin(g,m,12,3,[&](float u,float v) {
            return panelAt(2,lerp(lerp(a,b,u),lerp(c,d,u),v),lerp(low,high,v))+.0025f*out;
        });
    };
    graphic(enamel,.283f,.445f,.209f,.340f,.04f,.91f);
    graphic(enamel,.487f,.866f,.377f,.786f,.18f,.84f);
    graphic(alloy,.519f,.919f,.503f,.899f,.03f,.105f);
    skin(g,enamel,10,1,[](float u,float v){
        return panelAt(5,.025f+u*(.43f-.24f*v),.10f+(.72f-.69f*u)*v)+.002f*out;
    });
    skin(g,slate,14,1,[](float u,float v){return panelAt(7,u,.025f+.07f*v)+.0014f*out;});

    // The second, floating blade faces into the air stream across the outlet.
    auto scoop=[](float u,float v) {
        const V3 rear=bezier({.440f,.225f,.493f},{.413f,.253f,.591f},{.367f,.262f,.706f},{.286f,.261f,.759f},v);
        const V3 lip=bezier({.466f,.215f,.510f},{.502f,.239f,.661f},{.486f,.244f,.748f},{.604f,.234f,.823f},v);
        return lerp(rear,lip,u)+.017f*u*(1-u)*out;
    };
    skin(g,slate,6,8,scoop,true);
    skin(g,Plastic,6,8,[&](float u,float v){return scoop(u,v)-.018f*out;});
    for(float u:{0.f,1.f})
        skin(g,graphite,8,1,[&](float v,float t){return scoop(u,v)-.018f*t*out;},u==0);
    skin(g,graphite,6,1,[&](float u,float t){return scoop(u,0)-.018f*t*out;});
    for(float v:{.14f,.87f}) {
        const V3 bolt=scoop(.51f,v);
        g.tube(bolt-.003f*out,bolt+.004f*out,.007f,alloy,6);
    }

    // A pair of raked cooling cores, recessed behind the open side channels.
    auto core=[](float u,float v){return V3{.396f+.066f*v-.046f*u,.035f+.164f*u,.490f+.291f*v};};
    skin(g,Hollow,2,2,core);
    skin(g,Plastic,1,1,[&](float u,float v){return core(u,v)-.043f*forward;},true);
    for(int i=0;i<13;++i) {
        const float t=(i+.5f)/13;
        g.beam(core(t,0),core(t,1),.006f,.007f,graphite);
    }
    for(float t:{0.f,1.f}) {
        g.tube(core(0,t),core(1,t),.014f,graphite,8);
        g.tube(core(t,0),core(t,1),.012f,graphite,8);
    }
    bend(g,rubber(),.016f,core(1,0),{.389f,.181f,.422f},{.323f,.169f,.412f},{.271f,.126f,.434f});
    form(g,Plastic,{{.125f,.150f,.690f,.042f,.088f},{.249f,.168f,.687f,.051f,.126f},
                    {.318f,.176f,.626f,.036f,.148f},{.367f,.164f,.639f,.034f,.127f}});
}

// Separate reflector banks wrap around the central cooling rib and radar.
V3 face(float y,float z,float depth=0) {
    const float h=z-.86f;
    return {.837f-.15f*h-.55f*h*h-1.65f*y*y+depth,y,z};
}

void mask(Geo g,Mat paint) {
    auto outer=[](float v) {
        return section(v,{{0,.078f},{.23f,.103f},{.76f,.176f},{.84f,.175f},{.95f,.112f},{1,.054f}});
    };
    auto edge=[&](float u,float v){return face(u*outer(v),.851f+.359f*v);};
    skin(g,Black,10,18,edge);
    auto back=[](float u,float v) {
        const float width=section(v,{{0,.161f},{.28f,.213f},{.74f,.171f},{1,.115f}});
        return V3{.683f+.016f*v-.018f*u,width*u,.830f+.295f*v-.011f*u};
    };
    skin(g,Plastic,6,9,back,true);
    for(float v:{0.f,1.f}) skin(g,slate,10,3,[&](float u,float t){
        return lerp(back(u,v),edge(u,v),t);
    },v>0);
    skin(g,enamel,9,18,[&](float u,float v){
        return lerp(back(1,v),edge(1,v),u)+.028f*std::sin(Pi*u)*out;
    },true);
    auto wing=[](float u,float v) {
        const V3 root=lerp(V3{.237f,.167f,1.033f},V3{.436f,.269f,.830f},v);
        const V3 tip=lerp(V3{.636f,.158f,1.143f},V3{.781f,.115f,.866f},v);
        return lerp(root,tip,u)+4*u*(1-u)*V3{0,.043f,-.056f};
    };
    skin(g,enamel,12,5,wing);
    skin(g,slate,12,2,[&](float u,float v){return lerp(wing(u,0),wing(u,0)+V3{.006f,-.044f,-.019f},v);},true);
    skin(g,graphite,12,1,[&](float u,float v){return wing(u,.80f+.053f*v)+.002f*out;});
    g.tube({.604f,.161f,1.064f},{.604f,.200f,1.064f},.009f,alloy,6);

    auto optic=[](float u,float v,float depth) {
        const float z=.875f+.323f*v;
        const float a=section(v,{{0,.051f},{.25f,.043f},{.39f,.022f},{.86f,.022f},{1,.036f}});
        const float b=section(v,{{0,.066f},{.36f,.108f},{.76f,.14f},{.84f,.132f},{1,.038f}});
        return face(lerp(a,b,u),z,depth+.004f*u*(1-u));
    };
    skin(g,glass(0x52616F),8,20,[&](float u,float v){return optic(u,v,.007f);});
    // Each fluted bank follows the diagonal shoulder of the light guide.
    for(int i=0;i<6;++i) {
        for(bool upper:{false,true}) {
            const auto flute=[&](float u,float v) {
                const float t=(i+u)/6;
                const float low=upper?.59f:.37f+.05f*t;
                const float high=upper?.902f-.117f*t:.567f;
                return face(lerp(.027f,.094f+.013f*v+(upper?.008f:0),t),
                            .875f+.323f*lerp(low,high,v),.011f+.004f*std::sin(Pi*u));
            };
            skin(g,upper?alloy:nickel,4,3,flute);
            skin(g,upper?lit(0xDFEAFF,.58f):lit(0xF5F4E9,1.55f),2,3,[&](float u,float v){
                return flute(.21f+.54f*u,.08f+.83f*v)+.001f*forward;
            });
        }
    }
    for(int i=0;i<3;++i)
        skin(g,nickel,3,4,[&](float u,float v) {
            return optic(.12f+.75f*u,.04f+.107f*i+.095f*v,.012f+.003f*std::sin(Pi*v));
        });
    skin(g,running,4,2,[&](float u,float v){return optic(.16f+.69f*u,.258f+.032f*v,.016f);});

    auto guide=[](float u,float v,float depth) {
        const float y=section(u,{{0,.092f},{.46f,.115f},{.65f,.107f},{1,.029f}});
        const float z=section(u,{{0,1.003f},{.46f,1.106f},{.65f,1.133f},{1,1.166f}});
        const float turn=smooth(.37f,.83f,u);
        return face(y+v*lerp(.023f,.017f,turn),z+v*lerp(.009f,.029f,turn),depth);
    };
    skin(g,paint,20,1,[&](float u,float v){return guide(u,-.18f+1.24f*v,.016f);},true);
    skin(g,running,20,2,[&](float u,float v){return guide(u,v,.018f);},true);
    g.tube({.732f,.143f,1.079f},{.691f,.213f,1.079f},.008f,Plastic,8);
    g.ellipsoid({.692f,.225f,1.080f},{.018f,.042f,.013f},Black,10,5);
    g.ellipsoid({.703f,.227f,1.081f},{.010f,.034f,.009f},amber,10,5);
}

void touring(Geo g) {
    auto pane=[](float u,float v) {
        const float span=section(v,{{0,.177f},{.40f,.126f},{.80f,.183f},{.93f,.178f},{1,.150f}});
        return V3{.803f-.238f*v-.048f*u*u+.020f*std::sin(Pi*v),u*span,
                  1.152f+.313f*v-.031f*u*u*(1-v)-.014f*v*u*u*u*u};
    };
    skin(g,clear(28),12,14,pane);
    skin(g,glass(0x91A3AD),12,1,[&](float u,float v){return pane(u,1)+.0024f*v*Up;});
    skin(g,glass(0x8696A0),14,1,[&](float v,float t){return pane(1,v)-.0026f*t*forward;},true);
    const V3 foot=pane(.77f,.16f),top=pane(.77f,.58f);
    g.tube(foot,top,.009f,graphite,8);
    g.tube({.675f,.141f,1.092f},top,.008f,Plastic,8);
    for(V3 p:{foot,top}) {
        g.tube(p-.010f*forward,p+.006f*forward,.012f,Plastic,10);
        g.tube(p+.006f*forward,p+.009f*forward,.006f,alloy,6);
    }
    // Mirrors and wraparound hand shields meet the shared upright controls.
    const V3 stalk{.356f,.222f,1.161f},joint{.355f,.243f,1.279f},tip{.320f,.359f,1.355f};
    g.cone(stalk,joint,.013f,.008f,graphite,9);
    g.tube(joint,tip,.008f,graphite,8);
    g.ellipsoid(joint,{.010f,.010f,.010f},graphite,8,4);
    Geo pod=g.local({.321f,.387f,1.366f},.24f,-.096f,-.16f);
    form(pod,Plastic,{{-.031f,0,0,.069f,.041f},{-.025f,0,0,.074f,.044f},
                      {.009f,.003f,.002f,.070f,.039f},{.033f,.008f,0,.043f,.022f},
                      {.037f,.009f,0,.023f,.012f}},16,.48f);
    form(pod,glass(0x899CA9,.74f),{{-.034f,0,0,.060f,.034f},{-.031f,0,0,.064f,.037f}},16,.48f);
    form(g,Plastic,{{.292f,.401f,1.158f,.014f,.023f},{.328f,.412f,1.160f,.019f,.033f},
                    {.413f,.388f,1.159f,.045f,.046f},{.452f,.342f,1.163f,.089f,.049f},
                    {.471f,.332f,1.160f,.076f,.033f},{.48f,.322f,1.157f,.036f,.018f}});
    g.tube(stalk,{.454f,.265f,1.165f},.011f,graphite,8);
    bend(g,slate,.005f,{.320f,.429f,1.153f},{.406f,.448f,1.151f},{.485f,.430f,1.150f},{.481f,.317f,1.149f});
}

void cushion(Geo g,const Spec& s,bool passenger) {
    const float hip=-.19f*s.wheelbase;
    auto pad=[&](float u,float v) {
        const float x=passenger?lerp(-.851f,-.401f,u):lerp(-.451f,-.067f,u);
        const float top=passenger?section(x,{{-.851f,.936f},{-.816f,.994f},{-.557f,.969f},{-.495f,.959f},{-.401f,.850f}}):
              section(x,{{-.451f,.870f},{-.401f,.855f},{hip,s.seatHeight},{-.201f,.856f},{-.117f,.883f},{-.067f,.870f}});
        const float low=passenger?section(x,{{-.851f,.927f},{-.563f,.841f},{-.401f,.813f}}):
              section(x,{{-.451f,.801f},{-.283f,.749f},{-.134f,.749f},{-.067f,.812f}});
        const float width=passenger?section(u,{{0,.104f},{.24f,.145f},{.69f,.151f},{1,.131f}}):
              section(u,{{0,.130f},{.35f,.159f},{.75f,.109f},{1,.079f}});
        const V2 p=dir(Pi*v);
        return V3{x,width*p.y*(1+.46f*p.x*p.x),lerp(low,top,.5f+.5f*p.x*(1+.42f*p.y*p.y))};
    };
    skin(g,leather,22,10,pad);
    skin(g,welt,22,1,[&](float u,float v){return pad(u,.357f+.016f*v)+.0013f*out;});
    for(float t:{0.f,1.f}) {
        const V3 center=lerp(pad(t,0),pad(t,1),.5f);
        for(int i=0;i<10;++i) {
            const V3 a=pad(t,i*.1f),b=pad(t,(i+1)*.1f);
            if(t==0) g.tri(center,a,b,leather);
            else g.tri(center,b,a,leather);
        }
    }
}

V3 lens(float t,float v) {
    return {-.999f+.022f*t*t-.002f*v,.124f*t,.943f+.014f*t*t+(.023f-.012f*t*t)*v};
}

void tail(Geo g,Mat paint,const Spec& s) {
    cushion(g,s,false);
    cushion(g,s,true);
    const V3 root{-.145f,.134f,.422f},knee{-.478f,.154f,.714f},end{-.852f,.122f,.918f};
    g.beam(root,knee,.038f,.049f,paint);
    g.beam(knee,end,.036f,.047f,paint);
    g.beam({-.143f,.108f,.717f},{-.539f,.147f,.84f},.035f,.040f,paint);
    g.beam(knee,{-.535f,.143f,.83f},.033f,.039f,paint);
    g.beam({-.519f,.142f,.816f},end,.033f,.043f,paint);
    g.tube(root-.022f*out,root+.025f*out,.029f,paint,10);
    g.tube(root+.025f*out,root+.031f*out,.013f,alloy,6);
    form(g,Plastic,{{-.534f,.116f,.789f,.030f,.018f},{-.454f,.128f,.742f,.028f,.060f},
                    {-.364f,.132f,.715f,.030f,.081f},{-.240f,.102f,.728f,.029f,.032f}});
    form(g,graphite,{{-.908f,.108f,.925f,.026f,.016f},{-.793f,.114f,.896f,.033f,.040f},
                     {-.560f,.128f,.829f,.037f,.037f},{-.489f,.121f,.817f,.021f,.015f}});
    bend(g,paint,.009f,{-.844f,.148f,.931f},{-.772f,.152f,.914f},{-.603f,.160f,.881f},{-.522f,.156f,.842f});
    // Grab rails continue into the raised, slotted luggage bridge.
    bend(g,graphite,.017f,{-.601f,.134f,.903f},{-.708f,.189f,1.009f},{-.880f,.178f,1.014f},{-.933f,.146f,.997f});
    g.beam({-.854f,.124f,.917f},{-.928f,.145f,.996f},.033f,.038f,Plastic);
    form(g,graphite,{{-1.070f,.118f,1.019f,.012f,.010f},{-1.036f,.132f,1.013f,.019f,.013f},
                     {-.928f,.143f,.996f,.020f,.016f},{-.851f,.127f,.978f,.015f,.014f}});
    skin(g,red,12,3,[](float u,float v){return lens(u,2*v-1)+.003f*forward;},true);
    for(float h:{-1.f,1.f}) {
        skin(g,Black,12,1,[&](float u,float v){return lens(u,h)+V3{.003f+.062f*v,0,.008f*h*v};},h>0);
    }
    const V3 bracket=s.plate+V3{.033f,.052f,.047f};
    g.beam({-.864f,.053f,.893f},bracket,.039f,.044f,graphite);
    g.beam(bracket,s.plate+V3{.019f,.074f,-.026f},.030f,.021f,Plastic);
    g.tube({-1.024f,.044f,.845f},{-1.024f,.163f,.845f},.008f,Plastic,8);
    g.ellipsoid({-1.024f,.167f,.845f},{.019f,.043f,.014f},Black,10,5);
    g.ellipsoid({-1.037f,.168f,.846f},{.009f,.034f,.010f},amber,10,4);
}

void chassis(Geo g) {
    const V3 pivot{-.10f,.114f,.41f},joint{-.122f,.108f,.722f},front{.465f,.055f,.944f};
    g.tube(pivot,joint,.020f,graphite,10);
    g.tube(joint,front,.021f,graphite,10);
    g.tube(pivot,{.076f,.127f,.619f},.016f,graphite,9);
    g.tube({.076f,.127f,.619f},joint,.015f,graphite,9);
    g.tube({.076f,.127f,.619f},{.293f,.129f,.619f},.019f,graphite,9);
    g.tube({.293f,.129f,.619f},front,.018f,graphite,9);
    g.tube(pivot-.034f*out,pivot+.030f*out,.042f,graphite,12);
    g.tube(pivot+.030f*out,pivot+.034f*out,.023f,alloy,12);
    g.tube(pivot+.034f*out,pivot+.035f*out,.015f,Hollow,6);
    // Accessory hoops wrap the tank protectors and join beneath the twin radiators.
    const V3 top{.322f,.306f,.558f},low{.196f,.273f,.323f},nose{.415f,.245f,.410f};
    bend(g,graphite,.014f,{-.023f,.146f,.625f},{.145f,.299f,.555f},{.254f,.311f,.563f},top);
    bend(g,graphite,.014f,top,{.411f,.299f,.550f},{.455f,.266f,.481f},nose);
    bend(g,graphite,.014f,nose,{.378f,.248f,.339f},{.287f,.262f,.326f},low);
    bend(g,graphite,.014f,low,{.119f,.262f,.320f},{.126f,.196f,.321f},{.077f,.137f,.334f});
    bend(g,graphite,.013f,nose,{.417f,.224f,.389f},{.415f,.142f,.360f},{.409f,0,.355f});
    g.tube({-.023f,.105f,.625f},{-.023f,.159f,.625f},.019f,graphite,8);
    g.tube({-.023f,.159f,.625f},{-.023f,.165f,.625f},.010f,alloy,6);
    g.tube({.215f,.302f,.560f},{.261f,.305f,.559f},.017f,slate,9);
    g.tube({.230f,.316f,.559f},{.230f,.325f,.559f},.006f,alloy,6);
}

void powertrain(Geo g) {
    const V3 crank{.102f,0,.407f};
    form(g,graphite,{{-.106f,0,.423f,.084f,.071f},{-.028f,0,.402f,.120f,.121f},
                      {.138f,0,.394f,.132f,.147f},{.238f,0,.414f,.106f,.083f}},16);
    // The LC8's two heads sit 75 degrees apart over a common crank.
    for(float pitch:{Pi*.25f,Pi*2/3}) {
        Geo bank=g.local(crank,0,pitch);
        form(bank,graphite,{{.026f,0,0,.111f,.093f},{.126f,0,0,.104f,.078f},
                             {.202f,0,0,.101f,.083f},{.230f,0,0,.106f,.086f}});
        form(bank,steel(0x626165,.43f),{{.201f,0,0,.111f,.088f},{.224f,0,0,.117f,.098f},
                                       {.285f,0,0,.115f,.097f},{.290f,0,0,.110f,.093f}});
        form(bank,Black,{{.29f,0,0,.113f,.093f},{.311f,0,0,.109f,.091f},{.325f,0,0,.098f,.077f}});
        for(float side:{-1.f,1.f}) {
            for(float z:{-.051f,.051f}) bank.tube({.103f,.098f*side,z},{.214f,.098f*side,z},.009f,alloy,7);
            bank.tube({.249f,.110f*side,0},{.249f,.126f*side,0},.020f,graphite,10);
        }
    }
    for(float side:{-1.f,1.f}) {
        const bool clutch=side>0;
        Geo cover=g.local(clutch?V3{.044f,0,.410f}:crank,clutch?0:Pi);
        const float r=clutch?.111f:.088f;
        const V2 lid[]={{.025f,.174f},{.58f*r,.174f},{.80f*r,.168f},{.92f*r,.157f},{r,.146f},{r,.118f}};
        lathe(cover,lid,20,steel(0x5A5755,.42f));
        cover.torus({0,.157f,0},out,r*.918f,.004f,graphite,20,5);
        for(int i=0;i<8;++i) {
            const V2 d=dir(Tau*i/8+.21f);
            const V3 p{r*d.x,.134f,r*d.y};
            cover.tube(p,p+.020f*out,.011f,graphite,7);
            cover.tube(p+.020f*out,p+.026f*out,.006f,alloy,6);
        }
        cover.tube({0,.174f,0},{0,.176f,0},.031f,graphite,14);
        cover.tube({0,.176f,0},{0,.178f,0},.011f,Black,6);
    }
    form(g,Plastic,{{-.093f,0,.264f,.075f,.022f},{.046f,0,.252f,.106f,.029f},
                    {.238f,0,.263f,.101f,.040f},{.360f,0,.375f,.089f,.034f}});
    g.tube({.458f,0,.904f},{.502f,0,1.023f},.049f,graphite,12);
    g.tube({.455f,-.069f,.945f},{.455f,.069f,.945f},.027f,graphite,10);
}

void silencer(Geo g,const Spec& s) {
    // The front header curls below the engine. The rear primary falls
    // behind the cases, feeding a common collector ahead of the rear tire.
    const V3 elbow{.325f,.085f,.345f},sump{.198f,.141f,.256f},merge{-.224f,.144f,.270f};
    bend(g,hot,.027f,{.326f,.021f,.503f},{.398f,.021f,.499f},{.370f,.061f,.404f},elbow);
    bend(g,hot,.027f,elbow,{.287f,.122f,.279f},{.273f,.141f,.256f},sump);
    g.tube(sump,merge,.027f,hot,12,false);
    for(float x:{.169f,-.086f}) g.tube({x,.142f,.255f},{x-.017f,.142f,.256f},.030f,nickel,10);
    bend(g,hot,.026f,{-.069f,.035f,.604f},{-.196f,.116f,.595f},{-.190f,.070f,.326f},merge,12);
    form(g,steel(0x857C73,.4f),{{-.398f,.146f,.311f,.055f,.046f},{-.339f,.109f,.295f,.092f,.053f},
                               {-.222f,.094f,.270f,.089f,.046f},{-.167f,.079f,.267f,.068f,.038f}});
    bend(g,alloy,.035f,{-.353f,.148f,.297f},{-.421f,.198f,.310f},{-.382f,.211f,.377f},{-.492f,.215f,.439f});
    const V3 p=s.tailpipe;
    Geo can=g.local(p);
    form(can,alloy,{{.008f,0,0,.060f,.089f},{.025f,0,-.005f,.069f,.108f},
                    {.095f,0,-.043f,.073f,.119f},{.365f,0,-.202f,.073f,.115f},
                    {.443f,0,-.241f,.057f,.079f},{.496f,0,-.272f,.039f,.043f}},16);
    form(can,steel(0x787675),{{.001f,0,0,.054f,.081f},{.009f,0,0,.063f,.092f},{.028f,0,-.007f,.071f,.110f}},16);
    form(can,graphite,{{.285f,.066f,-.125f,.008f,.016f},{.325f,.068f,-.161f,.016f,.054f},
                       {.452f,.052f,-.241f,.014f,.069f},{.547f,.019f,-.313f,.012f,.023f}});
    skin(can,nickel,9,3,[](float u,float v){
        return V3{.047f+.244f*u,.072f+.004f*std::sin(Pi*v),-.030f-.155f*u+(.034f-.020f*u)*v};
    },true);
    for(float h:{-.043f,.043f}) {
        can.tube({.004f,0,h},{-.004f,0,h},s.outlet+.006f,nickel,12);
        can.tube({-.004f,0,h},{-.006f,0,h},s.outlet,Hollow,12);
    }
    for(float x:{.326f,.443f}) {
        const V3 stud{x,.087f-(x-.326f)*.148f,.046f-.646f*x};
        can.tube(stud-.011f*out,stud+.001f*out,.007f,alloy,6);
    }
    g.beam({-.602f,.145f,.783f},{-.593f,.195f,.582f},.024f,.036f,graphite);
    g.tube({-.593f,.175f,.580f},{-.593f,.218f,.580f},.019f,alloy,8);
}

} // namespace

void superAdventure(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    Mesh half;
    tank({half},paint);
    mask({half},paint);
    touring({half});
    chassis({half});
    tail({half},paint,s);
    mirrorBody(g,half);

    powertrain(g);
    silencer(g,s);
    const V3 cap=flank(0,.53f);
    g.tube(cap-.020f*Up,cap+.012f*Up,.076f,Black,20);
    g.tube(cap+.012f*Up,cap+.017f*Up,.060f,alloy,20);
    g.tube(cap+.017f*Up,cap+.018f*Up,.045f,graphite,16);
    // Radar window, lower chin and split between the LED banks.
    form(g,slate,{{.808f,0,.916f,.046f,.064f},{.842f,0,.914f,.047f,.059f},{.849f,0,.912f,.039f,.049f}});
    form(g,Black,{{.847f,0,.910f,.036f,.043f},{.853f,0,.910f,.034f,.040f}});
    bend(g,graphite,.011f,{.831f,0,.962f},{.824f,0,1.016f},{.792f,0,1.117f},{.745f,0,1.204f});
    form(g,Plastic,{{-.996f,0,.943f,.054f,.026f},{-.961f,0,.947f,.124f,.038f},
                    {-.861f,0,.924f,.136f,.052f},{-.729f,0,.886f,.126f,.046f},
                    {-.459f,0,.791f,.123f,.036f},{-.171f,0,.736f,.092f,.047f}});
    for(int i=0;i<4;++i) {
        const V3 tie{-.916f-.046f*i,0,.996f+.007f*i};
        g.beam(tie-.137f*out,tie+.137f*out,.025f,.016f,graphite);
    }
}

void superAdventureLamps(Geo g,Mat brake,bool) {
    for(float side:{-1.f,1.f}) {
        skin(g,brake,12,2,[&](float u,float v) {
            V3 p=lens(u,1.42f*v-.71f);
            p.y*=side;
            return p;
        },side>0);
    }
}

} // namespace night

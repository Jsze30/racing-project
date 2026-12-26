#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 forward{1,0,0},out{0,1,0};
constexpr Mat ink=lacquer(0x10161b), slate=lacquer(0x424952), green=lacquer(0x119c40);
constexpr Mat stripe=lacquer(0x79ca43), trim{0x171b20,.39f,.17f}, dark{0x080a0d,.67f};
constexpr Mat leather{0x24272c,.61f}, piping{0x535659,.55f}, red{0x740818,.17f,.30f};
constexpr Mat casing=steel(0x373c40,.41f), alloy=steel(0x878d90,.31f), bright=steel(0xd5d7d8,.21f);
constexpr Mat heat=steel(0x97836a,.34f), lens=glass(0x8fa2ae,.63f);

// Soft rectangular sections. The first and last width stations set the cut planes.
void form(Geo g,Mat finish,std::initializer_list<V2> widths,std::initializer_list<V2> lower,
          std::initializer_list<V2> upper,std::initializer_list<V2> centers={{0,0},{1,0}},
          int steps=12,int sides=16,float fullness=.39f) {
    const auto surface=[&](float u,float v) {
        const float x=lerp(widths.begin()->x,(widths.end()-1)->x,u);
        const float lo=section(x,lower),hi=section(x,upper);
        const V2 a=dir(Tau*v);
        return V3{x,section(x,centers)+section(x,widths)*a.y*(1+fullness*a.x*a.x),
                  lerp(lo,hi,.5f+.5f*a.x*(1+fullness*a.y*a.y))};
    };
    skin(g,finish,steps,sides,surface);
    for (int end:{0,1}) {
        const auto base=static_cast<std::uint32_t>(g.mesh.vertices.size());
        for (int i=0;i<sides;++i)
            g.vertex(surface(float(end),float(i)/sides),end?forward:-forward,{},finish);
        for (int i=1;i<sides-1;++i)
            g.face(base,base+i+end,base+i+1-end);
    }
}

void curve(Geo g,Mat m,float radius,V3 a,V3 b,V3 c,V3 d,int n=7,int sides=6) {
    const auto path=[&](float t){return bezier(a,b,c,d,t);};
    const V3 ref=std::abs(unit(d-a).y)>.72f?Up:out;
    skin(g,m,n,sides,[&](float u,float v) {
        const V3 axis=unit(path(sat(u+.002f))-path(sat(u-.002f)));
        const V3 normal=unit(cross(axis,ref));
        const V2 q=dir(Tau*v);
        return path(u)+radius*(normal*q.x+cross(normal,axis)*q.y);
    });
}

void bolt(Geo g,V3 p,V3 axis,float radius=.006f) {
    g.tube(p-.003f*axis,p+.002f*axis,radius,alloy,8);
    g.tube(p+.002f*axis,p+.0026f*axis,.54f*radius,dark,6);
}

void tankAndSeats(Geo g,const Spec& s,Mat paint) {
    form(g,ink,{{-.26f,.075f},{-.1f,.145f},{.15f,.198f},{.36f,.14f},{.431f,.068f}},
         {{-.26f,.693f},{.08f,.677f},{.35f,.75f}},{{-.26f,.766f},{.19f,.90f},{.431f,.877f}});
    form(g,paint,{{-.206f,.068f},{-.12f,.119f},{-.045f,.143f},{.12f,.203f},{.223f,.208f},{.347f,.167f},{.422f,.076f}},
         {{-.206f,.795f},{-.08f,.77f},{.10f,.808f},{.27f,.875f},{.422f,.876f}},
         {{-.206f,.828f},{-.117f,.875f},{.034f,.996f},{.109f,1.043f},{.207f,1.044f},{.334f,1.011f},{.422f,.91f}},
         {{0,0},{1,0}},24,24,.22f);
    Geo cap=g.local({.161f,0,1.044f});
    cap.tube({0,0,-.006f},{0,0,.001f},.054f,trim,24);
    cap.tube({0,0,.001f},{0,0,.003f},.048f,bright,24);
    cap.tube({0,0,.003f},{0,0,.005f},.036f,casing,20);
    cap.beam({-.025f,0,.005f},{.018f,0,.005f},.031f,.006f,alloy);
    for (int i=0;i<5;++i) bolt(cap,V3{.042f*dir(i*Tau/5),.003f},Up,.003f);

    // The pilot sits in the valley just ahead of a high, separate pillion pad.
    const float hip=-.19f*s.wheelbase;
    form(g,trim,{{-.929f,.048f},{-.813f,.12f},{-.591f,.157f},{-.395f,.149f},{-.176f,.115f},{-.105f,.083f}},
         {{-.929f,.898f},{-.66f,.802f},{-.41f,.684f},{-.105f,.684f}},
         {{-.929f,.989f},{-.813f,.991f},{-.56f,.941f},{-.351f,.8f},{-.105f,.811f}});
    form(g,leather,{{hip-.213f,.084f},{-.416f,.154f},{hip,.148f},{-.196f,.116f},{hip+.213f,.066f}},
         {{-.5f,.846f},{-.38f,.763f},{-.23f,.755f},{-.068f,.791f}},
         {{-.5f,.902f},{-.41f,.858f},{hip,s.seatHeight},{-.188f,.844f},{-.068f,.866f}},
         {{0,0},{1,0}},18,20,.37f);
    form(g,leather,{{-.856f,.067f},{-.793f,.126f},{-.635f,.139f},{-.543f,.137f},{-.475f,.088f}},
         {{-.856f,.944f},{-.619f,.887f},{-.475f,.86f}},
         {{-.856f,.997f},{-.78f,1.014f},{-.576f,.998f},{-.49f,.946f},{-.475f,.91f}});
}

void subframe(Geo g,Mat paint) {
    const V3 pivot{-.1f,.154f,.41f},root{-.134f,.153f,.667f},elbow{-.334f,.147f,.572f};
    const V3 back{-.47f,.124f,.735f},brace{.166f,.175f,.664f},stem{.523f,.044f,.921f};
    for (V3 end:{pivot,elbow,back,brace}) g.tube(root,end,.014f,green,10,false);
    g.tube(pivot,elbow,.016f,green,10,false);
    g.tube(elbow,back,.014f,green,10,false);
    g.tube(elbow,{-.128f,.154f,.534f},.011f,green,8,false);
    g.tube(root,{-.116f,.153f,.505f},.012f,green,8,false);
    g.tube(brace,stem,.017f,green,10,false);
    g.tube(brace,{.355f,.122f,.795f},.013f,green,8,false);
    g.tube(root,stem,.017f,green,10,false);
    g.tube(brace,{.26f,.167f,.447f},.013f,green,10,false);
    g.tube(pivot,{-.16f,.127f,.319f},.019f,green,10);
    for (V3 p:{pivot,root,elbow,brace}) {
        g.tube(p-.03f*out,p+.019f*out,.022f,green,12);
        bolt(g,p+.019f*out,out,.012f);
    }
    g.tube(back,{-.84f,.089f,.93f},.017f,casing,9);
    g.tube(elbow,{-.662f,.121f,.837f},.014f,casing,9);
    g.tube({-.653f,.121f,.83f},{-.713f,.105f,.935f},.012f,casing,8);
    form(g,paint,{{-.904f,.018f},{-.759f,.044f},{-.545f,.041f},{-.389f,.026f},{-.235f,.014f}},
         {{-.904f,.916f},{-.613f,.776f},{-.39f,.7f},{-.235f,.693f}},
         {{-.904f,.976f},{-.592f,.91f},{-.379f,.783f},{-.235f,.757f}},
         {{-.904f,.085f},{-.63f,.119f},{-.4f,.127f},{-.235f,.11f}},14,12);
    curve(g,alloy,.014f,{-.895f,.086f,1.013f},{-.77f,.182f,1.026f},{-.606f,.184f,.953f},{-.514f,.159f,.865f},11,8);
    g.tube({-.895f,.086f,1.013f},{-.858f,.08f,.95f},.015f,casing,8);
    curve(g,piping,.002f,{-.476f,.119f,.887f},{-.4f,.18f,.791f},{-.275f,.147f,.78f},{-.155f,.108f,.81f});
}

void pannier(Geo g,Mat paint) {
    Geo bag=g.local({-.76f,.267f,.746f},0,-.19f);
    // A continuous moulding wraps the lid, contrast belt and lower scuff plate.
    const auto surface=[](float u,float v) {
        const float x=section(u,{{0,-.246f},{.12f,-.221f},{.5f,0},{.88f,.211f},{1,.244f}});
        const float scale=section(u,{{0,.53f},{.063f,.86f},{.19f,1},{.72f,1},{.93f,.85f},{1,.45f}});
        const V2 q=dir(Tau*v);
        const float h=q.x*(1+.47f*q.y*q.y);
        return V3{x+.024f*h,.123f*scale*q.y*(1+.45f*q.x*q.x)-.012f*h,
                  .162f*scale*h+.022f*(u-.5f)};
    };
    auto band=[&](float a,float b,Mat m,int n) {
        skin(bag,m,16,n,[&](float u,float v){return surface(u,lerp(a,b,v));});
        for (int end:{0,1}) {
            const float u=float(end);
            const V3 hub=lerp(surface(u,0),surface(u,.5f),.5f);
            for (int i=0;i<n;++i) {
                const V3 p=surface(u,lerp(a,b,float(i)/n)),q=surface(u,lerp(a,b,float(i+1)/n));
                bag.tri(hub,end?q:p,end?p:q,trim);
            }
        }
    };
    band(-.58f,-.033f,trim,11);
    band(-.033f,-.021f,dark,1);
    band(-.021f,.14f,paint,5);
    band(.14f,.15f,casing,1);
    band(.15f,.303f,trim,5);
    band(.303f,.313f,green,1);
    band(.313f,.42f,casing,3);
    curve(bag,trim,.012f,{-.115f,-.055f,.137f},{-.101f,-.055f,.195f},
          {.067f,-.055f,.195f},{.098f,-.055f,.144f});
    bag.tube({.13f,-.041f,.139f},{.13f,-.041f,.167f},.016f,casing,12);
    bolt(bag,{.13f,-.041f,.167f},Up,.011f);
    for (float x:{-.08f,.133f}) bag.tube({x,-.102f,.062f},{x,-.176f,.097f},.015f,casing,8);
}

void tail(Geo g,const Spec& s) {
    g.ellipsoid({-.906f,0,.961f},{.029f,.096f,.048f},ink,16,8);
    g.ellipsoid({-.918f,0,.969f},{.020f,.088f,.04f},red,16,8);
    form(g,trim,{{-1.113f,.044f},{-1.058f,.065f},{-.99f,.038f},{-.888f,.081f},{-.805f,.073f}},
         {{-1.113f,.714f},{-1.05f,.753f},{-.89f,.837f},{-.805f,.846f}},
         {{-1.113f,.754f},{-1.06f,.791f},{-.915f,.899f},{-.805f,.927f}},
         {{0,0},{1,0}},12,12);
    const V3 tab=s.plate+V3{.027f,0,.031f};
    g.beam({-1.061f,0,.774f},tab,.082f,.022f,casing);
    g.tube({-1.078f,-.134f,.768f},{-1.078f,.134f,.768f},.011f,trim,9);
    for (float side:{-1.f,1.f}) {
        Geo signal=g.local({-1.078f,.133f*side,.768f},-.11f*side);
        signal.ellipsoid({},{.022f,.045f,.017f},trim,12,6);
        signal.ellipsoid({-.013f,0,0},{.012f,.039f,.012f},lens,12,6);
        signal.ellipsoid({-.023f,0,0},{.004f,.021f,.006f},Mat{0xf29a28,.21f,.24f},8,4);
    }
    g.beam({-1.118f,-.028f,.747f},{-1.118f,.028f,.747f},.018f,.013f,trim);
    g.beam({-1.12f,-.022f,.74f},{-1.12f,.022f,.74f},.012f,.004f,lit(0xfff6db,.85f));
}

void motor(Geo g) {
    form(g,casing,{{-.179f,.076f},{-.109f,.144f},{.072f,.171f},{.181f,.157f},{.229f,.101f}},
         {{-.179f,.394f},{-.058f,.25f},{.157f,.205f},{.229f,.319f}},
         {{-.179f,.541f},{.028f,.608f},{.194f,.561f},{.229f,.451f}},
         {{0,0},{1,0}},10,12);
    // The bank leans forward. The compressor and charge plenum sit behind and above it.
    const V3 base{.112f,0,.441f},top{.216f,0,.644f};
    g.beam(base,top,.337f,.151f,casing);
    g.beam(top-.043f*Up,top+.027f*Up,.36f,.176f,alloy);
    g.beam(top+.024f*Up,top+.061f*Up,.366f,.169f,trim);
    g.ellipsoid({.098f,0,.716f},{.185f,.159f,.068f},casing,16,6);
    const V3 impeller{-.042f,0,.589f};
    g.tube(impeller-.124f*out,impeller+.124f*out,.071f,alloy,16);
    g.torus(impeller-.109f*out,out,.062f,.027f,casing,16,6);
    g.tube(impeller+.119f*out,impeller+.156f*out,.055f,casing,14);
    g.tube(impeller+.156f*out,impeller+.165f*out,.041f,alloy,14);
    curve(g,casing,.036f,{-.041f,-.126f,.586f},{-.036f,-.223f,.604f},{.16f,-.182f,.681f},{.361f,-.159f,.785f},9,9);
    curve(g,alloy,.032f,{-.085f,.073f,.569f},{-.138f,.075f,.704f},{-.034f,.08f,.723f},{.078f,.08f,.716f},7,8);
    for (float sign:{-1.f,1.f}) {
        const V3 side=sign*out;
        const V3 center=(sign>0?V3{.011f,0,.409f}:V3{.123f,0,.425f})+.147f*side;
        const float radius=sign>0?.116f:.097f;
        g.cone(center,center+.039f*side,radius,radius-.009f,casing,20);
        g.cone(center+.038f*side,center+.051f*side,radius-.015f,radius-.032f,trim,20);
        g.tube(center+.05f*side,center+.054f*side,radius*.46f,casing,16);
        for (int i=0;i<9;++i) {
            const V2 a=dir(Tau*i/9);
            bolt(g,center+.039f*side+(radius-.016f)*V3{a.x,0,a.y},side,.006f);
        }
    }

    // Four primaries tuck into a collector above the 130 mm ground line.
    for (float y:{-.126f,-.042f,.042f,.126f}) {
        const V3 mouth{.267f,y,.626f},bend{.279f,y*.88f,.312f};
        g.tube(mouth,mouth+.044f*forward,.027f,alloy,10);
        curve(g,heat,.019f,mouth+.032f*forward,{.356f,y,.571f},{.303f,y,.402f},bend,8,8);
        curve(g,heat,.019f,bend,{.253f,.79f*y,.214f},{.207f,y*.71f,.163f},{.066f,y*.65f,.163f},8,8);
    }
    form(g,heat,{{-.294f,.042f},{-.195f,.104f},{.037f,.117f},{.105f,.101f}},
         {{-.294f,.187f},{-.173f,.13f},{.105f,.137f}},{{-.294f,.269f},{.105f,.223f}},
         {{-.294f,.082f},{-.158f,0},{.105f,0}},8,12);
    curve(g,heat,.034f,{-.214f,.071f,.195f},{-.315f,.145f,.176f},{-.326f,.243f,.202f},{-.443f,.243f,.252f},9,10);
}

void silencer(Geo g,const Spec& s) {
    Geo can=g.local(s.tailpipe,0,-.42f);
    form(can,casing,{{.011f,.049f},{.042f,.069f},{.381f,.078f},{.484f,.066f},{.611f,.035f}},
         {{.011f,-.073f},{.048f,-.093f},{.405f,-.096f},{.611f,-.036f}},
         {{.011f,.061f},{.054f,.098f},{.391f,.1f},{.611f,.039f}},
         {{0,0},{1,0}},14,16,.41f);
    form(can,alloy,{{.008f,.05f},{.032f,.07f},{.073f,.072f}},
         {{.008f,-.074f},{.045f,-.096f},{.073f,-.096f}},{{.008f,.063f},{.045f,.099f},{.073f,.099f}},
         {{0,0},{1,0}},4,16);
    can.tube({.009f,0,0},{0,0,0},s.outlet+.007f,bright,18);
    can.tube({0,0,0},{-.001f,0,0},s.outlet,dark,18);
    can.torus({0,0,0},forward,s.outlet+.002f,.0025f,alloy,18,6);
    // Swept stainless guard transitions into the smaller mid-pipe.
    skin(can,bright,8,10,[](float u,float v) {
        const float x=lerp(.321f+.064f*v,.57f+.039f*v,u);
        const V2 a=dir(lerp(-1.70f,1.83f,v));
        const float r=section(x,{{.31f,.083f},{.422f,.083f},{.53f,.065f},{.611f,.044f}});
        return V3{x,r*a.x*(1+.37f*a.y*a.y),1.27f*r*a.y*(1+.37f*a.x*a.x)};
    },true);
    bolt(can,{.472f,.077f,0},out,.01f);
    g.beam({-.514f,.209f,.356f},{-.466f,.157f,.571f},.026f,.02f,alloy);
    g.beam({-.466f,.157f,.571f},{-.335f,.147f,.572f},.025f,.021f,alloy);
    bolt(g,{-.469f,.17f,.568f},out,.013f);
}

void radiator(Geo g) {
    Geo core=g.local({.353f,0,.48f},0,-.181f);
    core.beam({0,0,-.142f},{0,0,.147f},.351f,.043f,trim);
    for (float side:{-1.f,1.f}) {
        const float y=.175f*side;
        core.tube({0,y,-.143f},{0,y,.145f},.024f,casing,10);
        curve(core,rubber(),.016f,{0,y,.101f},{-.021f,y,.205f},{-.112f,y,.159f},{-.134f,y,.102f});
    }
    for (int i=-10;i<=10;++i) {
        const float z=i*.013f;
        core.beam({.022f,-.163f,z},{.022f,.163f,z},.005f,.004f,alloy);
    }
    for (float y:{-.107f,0.f,.107f}) core.tube({.025f,y,-.137f},{.025f,y,.139f},.004f,casing,6);
}

// Form the two returns of a duct between the crown and sill of a side panel.
void blade(Geo g,Mat finish,std::array<V3,4> crown,std::array<V3,4> sill,float bulge,float depth) {
    const auto face=[&](float u,float v) {
        const auto edge=[&](const std::array<V3,4>& p){return bezier(p[0],p[1],p[2],p[3],u);};
        return lerp(edge(crown),edge(sill),v)+4*bulge*v*(1-v)*out;
    };
    skin(g,finish,9,4,face);
    const auto back=[&](float u,float v){return face(u,v)-depth*out;};
    skin(g,trim,9,4,back,true);
    for (float i:{0.f,1.f}) {
        skin(g,casing,9,1,[&](float u,float v){return face(u,i)-depth*v*out;},i==0);
        skin(g,trim,4,1,[&](float u,float v){return face(i,u)-depth*v*out;},i==1);
    }
}

void fairing(Geo g,Mat paint) {
    // The cheek sweeps back past the steering head into a knee recess.
    form(g,paint,{{.108f,.021f},{.244f,.046f},{.414f,.061f},{.649f,.072f},{.709f,.058f},{.765f,.029f}},
         {{.108f,.744f},{.27f,.708f},{.519f,.738f},{.728f,.701f},{.765f,.713f}},
         {{.108f,.775f},{.279f,.847f},{.523f,.907f},{.694f,.954f},{.765f,.832f}},
         {{.108f,.173f},{.342f,.184f},{.564f,.201f},{.721f,.17f},{.765f,.165f}},18,16,.28f);
    blade(g,ink,{{{.024f,.173f,.779f},{.238f,.249f,.897f},{.52f,.283f,.925f},{.812f,.207f,.822f}}},
          {{{.024f,.174f,.753f},{.246f,.229f,.705f},{.479f,.277f,.844f},{.812f,.204f,.8f}}},.009f,.027f);
    blade(g,stripe,{{{.127f,.224f,.756f},{.177f,.24f,.784f},{.272f,.253f,.825f},{.342f,.262f,.834f}}},
          {{{.127f,.224f,.742f},{.186f,.24f,.74f},{.273f,.253f,.787f},{.342f,.262f,.814f}}},.003f,.005f);
    blade(g,stripe,{{{.342f,.262f,.834f},{.473f,.28f,.81f},{.589f,.28f,.773f},{.741f,.239f,.69f}}},
          {{{.342f,.262f,.814f},{.473f,.28f,.801f},{.589f,.28f,.765f},{.741f,.239f,.681f}}},.003f,.005f);

    // An open Z-shaped extractor, with a short, sharp vane across the middle.
    blade(g,slate,{{{.015f,.218f,.454f},{.072f,.226f,.566f},{.179f,.222f,.688f},{.425f,.236f,.746f}}},
          {{{.015f,.216f,.438f},{.127f,.231f,.504f},{.18f,.229f,.62f},{.425f,.236f,.701f}}},.009f,.047f);
    blade(g,ink,{{{.025f,.222f,.464f},{.128f,.219f,.475f},{.281f,.226f,.437f},{.413f,.239f,.41f}}},
          {{{.025f,.222f,.437f},{.143f,.221f,.433f},{.297f,.227f,.414f},{.413f,.238f,.401f}}},.009f,.054f);
    blade(g,slate,{{{.015f,.216f,.45f},{.133f,.225f,.383f},{.242f,.218f,.312f},{.409f,.205f,.243f}}},
          {{{.015f,.214f,.435f},{.083f,.222f,.306f},{.188f,.197f,.227f},{.409f,.204f,.22f}}},.015f,.053f);
    blade(g,paint,{{{.218f,.19f,.338f},{.359f,.214f,.414f},{.251f,.247f,.652f},{.456f,.251f,.734f}}},
          {{{.405f,.19f,.167f},{.409f,.198f,.35f},{.524f,.207f,.627f},{.754f,.176f,.693f}}},.011f,.048f);
    blade(g,slate,{{{-.155f,.159f,.288f},{.056f,.213f,.224f},{.038f,.226f,.409f},{.405f,.22f,.217f}}},
          {{{-.155f,.126f,.221f},{-.07f,.134f,.157f},{.245f,.146f,.146f},{.405f,.187f,.142f}}},.008f,.076f);
    blade(g,green,{{{.088f,.219f,.306f},{.173f,.233f,.304f},{.236f,.231f,.279f},{.381f,.222f,.217f}}},
          {{{.088f,.22f,.29f},{.138f,.233f,.285f},{.267f,.231f,.249f},{.381f,.222f,.213f}}},.003f,.003f);
    for (V3 p:{V3{.164f,.233f,.577f},V3{.372f,.229f,.331f},V3{-.088f,.17f,.238f}})
        bolt(g,p,out,.007f);
}

void cornerLights(Geo g) {
    // Three individual optics in a swept, polished surround on each side.
    const auto window=[](float u,float v,float offset) {
        const float w=section(v,{{0,.013f},{.19f,.03f},{.88f,.036f},{1,.025f}});
        return V3{.494f+.144f*v-.49f*w*u+offset,.241f-.026f*v+w*u+.62f*offset,
                  .485f+.174f*v-.021f*u-.58f*offset};
    };
    skin(g,ink,6,10,[&](float u,float v){return window(2*u-1,v,0);});
    skin(g,lens,6,9,[&](float u,float v){return window(1.79f*u-.895f,.036f+.928f*v,.003f);});
    for (int i=0;i<3;++i) {
        const float t=.078f+.289f*i;
        skin(g,bright,4,3,[&](float u,float v){return window(1.39f*u-.695f,t+.248f*v,.005f);});
        skin(g,lit(0xcde3ff,1.08f),4,2,[&](float u,float v){return window(1.06f*u-.53f,t+.042f+.163f*v,.006f);});
    }
    for (float side:{-1.f,1.f}) {
        skin(g,trim,1,8,[&](float u,float v){return window(side,v,-.066f*u);},side<0);
        skin(g,trim,4,1,[&](float u,float v){return window(2*u-1,.5f+.5f*side,-.066f*v);},side<0);
    }
    skin(g,trim,4,6,[&](float u,float v){return window(2*u-1,v,-.066f);},true);
}

void intake(Geo g,Mat paint) {
    // Recessed ram-air aperture beside the single projector.
    const auto mouth=[](float u,float v) {
        return V3{.898f-.124f*u+.008f*v,.065f+.148f*u,
                  lerp(.742f-.048f*u,.781f+.064f*u,v)+.012f*u*u};
    };
    skin(g,dark,8,3,[&](float u,float v){return mouth(u,v)-.045f*forward;});
    for (int i=1;i<6;++i) {
        const float t=i/6.f;
        g.tube(mouth(t,0)-.038f*forward,mouth(t,1)-.038f*forward,.003f,casing,6);
    }
    for (float end:{0.f,1.f}) {
        skin(g,trim,8,1,[&](float u,float v){return mouth(u,end)-.046f*v*forward;},end==1);
        skin(g,ink,3,1,[&](float u,float v){return mouth(end,u)-.046f*v*forward;},end==0);
    }
    skin(g,paint,8,5,[&](float u,float v) {
        const V3 shoulder=bezier({.846f,.036f,.928f},{.797f,.09f,.955f},
                                 {.699f,.18f,.995f},{.634f,.222f,.96f},u);
        return lerp(mouth(u,1),shoulder,v)+.016f*v*(1-v)*forward;
    });
    skin(g,ink,8,3,[&](float u,float v) {
        return lerp(mouth(u,0),V3{.89f-.129f*u,.062f+.141f*u,.682f-.013f*u},v);
    },true);
    curve(g,alloy,.0035f,mouth(0,0),mouth(.27f,0),mouth(.71f,0),mouth(1,0));
}

void cowl(Geo g,const Spec& s,Mat paint) {
    form(g,ink,{{.632f,.123f},{.698f,.177f},{.742f,.151f},{.81f,.084f},{.899f,.064f}},
         {{.632f,.827f},{.707f,.72f},{.844f,.664f},{.899f,.677f}},
         {{.632f,.97f},{.701f,1.035f},{.76f,1.018f},{.848f,.926f},{.899f,.835f}},
         {{0,0},{1,0}},16,20,.305f);
    // A black radar cover and silver chin below the angular headlamp.
    form(g,trim,{{.871f,.077f},{.9f,.079f},{.912f,.055f}},
         {{.871f,.667f},{.9f,.668f},{.912f,.683f}},{{.871f,.757f},{.912f,.742f}},
         {{0,0},{1,0}},5,12);
    curve(g,alloy,.003f,{.888f,-.086f,.681f},{.912f,-.064f,.663f},
          {.912f,.064f,.663f},{.888f,.086f,.681f},10);
    const auto surround=[](float u,float v) {
        const float y=std::abs(u);
        const float bottom=section(y,{{0,.748f},{.78f,.76f},{1,.776f}});
        const float top=section(y,{{0,.829f},{.75f,.844f},{1,.84f}});
        return V3{.905f-.006f*y*y,(.078f-.015f*v+.005f*std::sin(Pi*v))*u,lerp(bottom,top,v)};
    };
    skin(g,lens,20,4,[&](float u,float v){return surround(2*u-1,v);});
    for (float side:{-1.f,1.f}) {
        skin(g,alloy,10,1,[&](float u,float v) {
            return surround(.94f*u*side,.05f*v)+.001f*forward;
        },side<0);
        skin(g,trim,2,4,[&](float u,float v) {
            return surround((.94f+.06f*u)*side,v)+.001f*forward;
        },side<0);
        skin(g,paint,9,6,[&](float u,float v) {
            const V3 point=surround(u,1);
            V3 p=lerp(point,V3{.812f-.118f*u*u,.154f*u,1.004f-.02f*u},v);
            p.x+=.031f*v*(1-v);
            p.y*=side;
            return p;
        },side<0);
        // Fold the side reflectors outwards around the central projector.
        const auto cheek=[&](float u,float v) {
            const float t=section(v,{{0,.51f},{.48f,.72f},{1,.58f}});
            return surround((t+.18f*u)*side,.12f+.76f*v)+.002f*forward;
        };
        skin(g,bright,3,6,cheek,side<0);
        skin(g,lit(0xddebff,2),2,6,[&](float u,float v) {
            return cheek(.2f+.56f*u,v)+.0015f*forward;
        },side<0);
    }
    const V3 h=s.head;
    g.cone(h-.015f*forward,h-.004f*forward,.04f,.037f,ink,18);
    g.torus(h-.003f*forward,forward,.033f,.003f,bright,20,5);
    g.tube(h-.004f*forward,h,.030f,glass(0x748fa6),20);
    g.ellipsoid(h,{.007f,.027f,.026f},lit(0xdceeff,5),16,6);
}

void windscreen(Geo g) {
    const auto pane=[](float u,float v) {
        const float width=section(v,{{0,.084f},{.325f,.161f},{.777f,.189f},{1,.159f}});
        const float x=section(v,{{0,.851f},{.322f,.801f},{.73f,.696f},{1,.553f}});
        return V3{x-u*u*(.065f+.030f*v),u*width,.954f+.306f*v-u*u*(.014f+.059f*v)};
    };
    skin(g,glass(0x26333f),10,4,[&](float u,float v){return pane(u,.255f*v);});
    skin(g,clear(32),10,9,[&](float u,float v){return pane(u,.255f+.745f*v);});
    skin(g,trim,10,4,[&](float u,float v){return pane(u,.255f*v)-.003f*forward;},true);
    const auto rim=[&](V3 p,V3 q){g.tube(p,q,.002f,lens,6,false);};
    for (int i=0;i<8;++i) {
        rim(pane(1,i/8.f),pane(1,(i+1)/8.f));
        rim(pane(i/8.f,1),pane((i+1)/8.f,1));
    }
    for (float v:{.09f,.211f}) bolt(g,pane(.83f,v),unit(forward+out+.5f*Up),.007f);
    curve(g,trim,.012f,{.553f,.113f,.907f},{.599f,.176f,.957f},
          {.672f,.171f,.999f},{.727f,.127f,1.007f});
}

void mirror(Geo g) {
    const V3 base{.631f,.181f,.945f},joint{.605f,.207f,.986f},tip{.548f,.307f,1.066f};
    g.cone(base,joint,.036f,.023f,trim,10);
    g.cone(joint,tip,.019f,.013f,casing,10);
    g.tube(joint-.014f*forward,joint+.016f*forward,.017f,casing,10);
    bolt(g,joint+.016f*forward,forward,.01f);
    Geo pod=g.local(tip,.21f,-.05f,-.18f);
    form(pod,ink,{{-.024f,.066f},{-.011f,.085f},{.022f,.082f},{.053f,.046f},{.061f,.017f}},
         {{-.024f,-.033f},{-.008f,-.041f},{.042f,-.028f},{.061f,-.007f}},
         {{-.024f,.033f},{0,.042f},{.042f,.033f},{.061f,.016f}},
         {{-.024f,.016f},{.012f,.012f},{.061f,-.014f}},8,12);
    pod.ellipsoid({-.023f,.016f,0},{.007f,.064f,.032f},lens,16,6);
    curve(pod,bright,.007f,{.056f,-.051f,-.009f},{.063f,-.002f,-.009f},
          {.051f,.06f,-.011f},{.015f,.092f,-.012f});
    curve(pod,lit(0xffad47,.83f),.003f,{.063f,-.05f,-.009f},{.07f,0,-.009f},
          {.059f,.061f,-.011f},{.018f,.096f,-.012f});
}

} // namespace

void h2SX(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    Geo neck=g.local(bikeHeadstock(s));
    neck.tube({0,0,-.196f},{0,0,-.052f},.052f,casing,14);
    neck.tube({0,0,-.192f},{0,0,-.169f},.057f,green,14);
    tankAndSeats(g,s,paint);
    motor(g);
    radiator(g);
    silencer(g,s);
    tail(g,s);
    cowl(g,s,paint);
    Mesh half;
    Geo sideBody{half};
    subframe(sideBody,paint);
    pannier(sideBody,paint);
    fairing(sideBody,paint);
    cornerLights(sideBody);
    intake(sideBody,paint);
    windscreen(sideBody);
    mirror(sideBody);
    mirrorBody(g,half);
}

void h2SXLamps(Geo g,Mat brake,bool) {
    // Both facets share a center ridge and keep the same topology in every state.
    for (float side:{-1.f,1.f}) {
        const auto lensPoint=[&](float u,float v) {
            const float lower=section(u,{{0,.936f},{.38f,.942f},{1,.992f}});
            const float upper=section(u,{{0,.986f},{.52f,.993f},{1,1.003f}});
            return V3{-.943f+.018f*u*u+.003f*v,side*.086f*u,lerp(lower,upper,v)};
        };
        skin(g,brake,8,3,lensPoint,side>0);
        skin(g,red,8,1,[&](float u,float v){return lensPoint(u,1)+.031f*v*forward;},side>0);
        skin(g,red,8,1,[&](float u,float v){return lensPoint(u,0)+.028f*v*forward;},side<0);
    }
}

} // namespace night

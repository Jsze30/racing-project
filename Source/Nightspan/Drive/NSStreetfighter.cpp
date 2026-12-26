#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 fore{1,0,0},out{0,1,0};
constexpr Mat shadow{0x08090d,.76f}, trim{0x191b20,.44f,.14f}, weave{0x292b31,.41f,.28f};
constexpr Mat spar=steel(0x535559,.37f), casing=steel(0x424346,.48f);
constexpr Mat magnesium=steel(0xb1976b,.43f), nickel=steel(0xd2cfc7,.27f);
constexpr Mat hot=steel(0x9b7653,.38f), shield=steel(0xb9b7b4,.34f);
constexpr Mat ruby{0x740815,.18f,.25f}, hide{0x27272b,.74f};

// Longitudinal sections specify X, lateral offset, half beam, keel and crown.
// Interpolate the actual contour points so the knee recess follows the tank shoulder.
void form(Geo g,Mat m,std::initializer_list<std::array<float,5>> rows,
          int sides=12,int steps=2,float square=.32f,float cant=0) {
    const int last=int(rows.size())-1;
    auto point=[&](int i,V2 d) {
        auto [x,y,w,b,t]=rows.begin()[i];
        const float dy=w*d.x*(1+square*d.y*d.y);
        return V3{x,y+dy,lerp(b,t,.5f+.5f*d.y*(1+square*d.x*d.x))+cant*dy};
    };
    skin(g,m,steps*last,sides,[&](float u,float v) {
        const int i=std::min(last-1,int(u*last));
        const V2 d=dir(v==1?0.f:v*Tau);
        const V3 a=point(i,d),b=point(i+1,d);
        const V3 l=i?b-point(i-1,d):2*(b-a);
        const V3 r=i+1<last?point(i+2,d)-a:2*(b-a);
        return bezier(a,a+l/6,b-r/6,b,u*last-i);
    },true);
    for (int i:{0,last}) {
        const V3 axis=i?fore:-fore;
        const auto base=g.vertex(point(i,{}),axis,{.5f,.5f},m);
        for (int j=0;j<sides;++j) {
            const V2 d=dir((i?Tau:-Tau)*j/sides);
            g.vertex(point(i,d),axis,d,m);
            g.face(base,base+1+j,base+1+(j+1)%sides);
        }
    }
}

void bend(Geo g,Mat m,float radius,V3 a,V3 b,V3 c,V3 d,int steps=8,int sides=7) {
    V3 radial=out;
    for (int i=0;i<=steps;++i) {
        const float t=float(i)/steps;
        const V3 center=bezier(a,b,c,d,t);
        const V3 axis=unit(lerp(lerp(b-a,c-b,t),lerp(c-b,d-c,t),t));
        const V3 tangent=unit(cross(axis,radial),Up);
        radial=cross(tangent,axis);
        for (int j=0;j<sides;++j) {
            const V2 v=dir(Tau*j/sides);
            const V3 n=radial*v.x+tangent*v.y;
            const auto k=g.vertex(center+n*radius,n,{t,float(j)/sides},m);
            if (i==0) continue;
            const auto next=j+1==sides?k+1-sides:k+1;
            g.face(k-sides,next-sides,k);
            g.face(k,next-sides,next);
        }
    }
}

void screw(Geo g,V3 p,V3 axis=out,float r=.005f) {
    g.cone(p-.003f*axis,p+.003f*axis,1.4f*r,r,nickel,8);
    g.tube(p+.003f*axis,p+.004f*axis,.48f*r,trim,6);
}

void tankAndSeat(Geo g,Geo side,const Spec& s,Mat red) {
    // High shoulders up front, a narrow waist at the rider's thighs.
    form(g,trim,{{-.214f,0,.062f,.759f,.82f},{-.10f,0,.116f,.729f,.872f},
        {.089f,0,.148f,.736f,.934f},{.338f,0,.152f,.798f,.93f},{.408f,0,.072f,.884f,.94f}});
    form(g,red,{{-.213f,0,.074f,.772f,.803f},{-.174f,0,.106f,.765f,.844f},
        {-.134f,0,.127f,.767f,.939f},{-.088f,0,.154f,.777f,1.014f},
        {.012f,0,.184f,.758f,1.052f},{.137f,0,.202f,.771f,1.061f},
        {.233f,0,.201f,.799f,1.049f},{.305f,0,.177f,.832f,1.024f},
        {.371f,0,.134f,.872f,.992f},{.416f,0,.070f,.919f,.968f}},24,3,.28f);
    // The filler is recessed into a short machined flange.
    Geo cap=g.local({.193f,0,1.054f},0,-.12f);
    cap.cone({0,0,-.012f},{0,0,.003f},.071f,.064f,trim,24);
    cap.tube({0,0,.003f},{0,0,.005f},.060f,nickel,24);
    cap.tube({0,0,.005f},{0,0,.006f},.046f,spar,24);
    cap.tube({0,0,.006f},{0,0,.008f},.036f,shield,24);
    cap.tube({-.017f,0,.008f},{.017f,0,.008f},.005f,trim,8);
    for (int i=0;i<6;++i) {
        const V3 p{.053f*dir(i*Tau/6),.005f};
        cap.tube(p,p+.001f*Up,.003f,trim,6);
    }

    const float sit=-.19f*s.wheelbase;
    form(g,trim,{{-.536f,0,.090f,.808f,.869f},{-.408f,0,.131f,.759f,.816f},
        {sit,0,.128f,.734f,.800f},{-.18f,0,.097f,.769f,.823f},{-.139f,0,.081f,.798f,.84f}});
    form(g,hide,{{-.493f,0,.101f,.843f,.882f},{-.43f,0,.129f,.794f,.866f},
        {-.36f,0,.137f,.766f,.851f},{sit,0,.126f,.761f,s.seatHeight},
        {-.214f,0,.111f,.779f,.85f},{-.16f,0,.106f,.807f,.875f},
        {-.137f,0,.088f,.839f,.881f}},20,3,.42f);
    bend(side,Mat{0x50494b,.63f},.002f,{-.459f,.113f,.862f},{-.373f,.146f,.828f},
         {-.267f,.119f,.824f},{-.17f,.094f,.85f},10,5);

    // The aluminum front frame is bolted to the heads, leaving daylight below the tank.
    const Frame pivot=bikeHeadstock(s);
    g.tube(pivot.point({0,0,-.206f}),pivot.origin,.056f,casing,14);
    form(side,spar,{{-.007f,.126f,.012f,.649f,.675f},{.021f,.137f,.028f,.64f,.704f},
        {.113f,.144f,.031f,.68f,.784f},{.253f,.14f,.028f,.753f,.842f},
        {.38f,.092f,.036f,.839f,.928f},{.498f,.034f,.03f,.919f,.988f}},12,2,.43f);
    side.tube({.021f,.092f,.676f},{.021f,.171f,.676f},.026f,casing,12);
    screw(side,{.021f,.171f,.676f},out,.013f);
    form(side,spar,{{-.612f,.062f,.022f,.866f,.89f},{-.447f,.09f,.031f,.775f,.83f},
        {-.257f,.10f,.03f,.632f,.766f},{-.196f,.11f,.03f,.618f,.765f},
        {-.16f,.114f,.026f,.695f,.779f},{-.058f,.126f,.031f,.722f,.764f},
        {.029f,.119f,.025f,.659f,.71f}},12,2,.39f);
    form(side,trim,{{-.53f,.091f,.014f,.831f,.86f},{-.373f,.116f,.02f,.729f,.794f},
        {-.241f,.119f,.018f,.687f,.759f},{-.166f,.118f,.017f,.732f,.766f}},8);
    side.tube({-.216f,.106f,.648f},{-.131f,.104f,.463f},.023f,casing,10);
    screw(side,{-.213f,.138f,.65f},out,.01f);
}

// Each stop lamp follows the edge of a recess, then hooks forward under the tail.
void hook(Geo g,Mat m,float sign,float r) {
    const V3 corner{-.744f,.117f*sign,.947f};
    bend(g,m,r,{-.79f,.012f*sign,.98f},{-.79f,.046f*sign,.97f},
         {-.776f,.103f*sign,.967f},corner,8,6);
    bend(g,m,r,corner,{-.727f,.126f*sign,.934f},{-.694f,.124f*sign,.90f},
         {-.678f,.095f*sign,.883f},6,6);
}

void tail(Geo g,Geo side,Mat red) {
    form(g,trim,{{-.778f,0,.068f,.949f,.986f},{-.716f,0,.109f,.893f,.977f},
        {-.594f,0,.124f,.823f,.926f},{-.454f,0,.112f,.772f,.864f},
        {-.331f,0,.089f,.73f,.794f}},16);
    form(g,red,{{-.791f,0,.041f,.984f,.992f},{-.756f,0,.118f,.977f,.999f},
        {-.683f,0,.145f,.956f,.996f},{-.588f,0,.136f,.906f,.983f},
        {-.523f,0,.114f,.856f,.947f},{-.498f,0,.106f,.843f,.897f}},20,3,.39f);
    form(g,Mat{0x9b2026,.51f},{{-.538f,0,.094f,.88f,.964f},{-.513f,0,.108f,.866f,.953f},
        {-.481f,0,.118f,.839f,.894f},{-.416f,0,.12f,.821f,.868f}},16);
    form(side,red,{{-.761f,.115f,.009f,.961f,.982f},{-.715f,.133f,.017f,.927f,.983f},
        {-.646f,.14f,.022f,.866f,.971f},{-.568f,.141f,.024f,.816f,.949f},
        {-.49f,.133f,.019f,.784f,.871f},{-.427f,.128f,.009f,.767f,.785f}},12,3,.36f,-.55f);
    form(side,red,{{-.451f,.108f,.012f,.764f,.789f},{-.364f,.113f,.019f,.702f,.753f},
        {-.272f,.105f,.013f,.66f,.69f}},8);
    screw(side,{-.48f,.152f,.802f});
    hook(side.local({.005f,0,0}),ruby,1,.015f);
    bend(side,shadow,.011f,{-.781f,.009f,.963f},{-.765f,.052f,.946f},
         {-.744f,.082f,.94f},{-.697f,.094f,.892f});

    // A cantilever carries the rectangular registration and the clear indicator pods.
    form(g,trim,{{-.949f,0,.063f,.785f,.86f},{-.919f,0,.048f,.813f,.861f},
        {-.847f,0,.031f,.831f,.862f},{-.71f,0,.038f,.84f,.895f},
        {-.627f,0,.059f,.843f,.909f}},10,2,.43f);
    form(g,weave,{{-.975f,0,.042f,.856f,.867f},{-.943f,0,.051f,.85f,.874f},
        {-.916f,0,.041f,.85f,.863f}},8);
    g.tube({-.964f,-.028f,.854f},{-.964f,.028f,.854f},.004f,lit(0xffefce,.85f),6);
    side.tube({-.936f,.046f,.851f},{-.936f,.139f,.851f},.008f,trim,8);
    side.ellipsoid({-.936f,.15f,.851f},{.016f,.041f,.014f},weave,10,5);
    side.ellipsoid({-.946f,.155f,.851f},{.009f,.034f,.011f},glass(0xbcc4c7),10,5);
    side.ellipsoid({-.954f,.15f,.851f},{.003f,.016f,.004f},Mat{0xe18c28,.27f,.25f},8,4);
}

void mirrors(Geo side) {
    // Brace both stays to the fixed headstock so the animated bars can steer.
    const V3 foot{.37f,.214f,1.153f},knuckle{.384f,.225f,1.19f};
    bend(side,trim,.009f,{.509f,.043f,1.016f},{.498f,.18f,1.025f},
         {.422f,.212f,1.109f},foot,6);
    side.cone(foot,knuckle,.014f,.009f,spar,10);
    side.ellipsoid(knuckle,{.012f,.012f,.012f},trim,8,4);
    side.cone(knuckle,{.411f,.345f,1.234f},.008f,.013f,weave,8);
    Geo pod=side.local({.414f,.369f,1.244f},-.23f,-.10f,-.24f);
    form(pod,trim,{{-.017f,0,.071f,-.035f,.035f},{-.008f,0,.075f,-.038f,.038f},
        {.012f,-.006f,.07f,-.036f,.03f},{.026f,-.014f,.044f,-.026f,.018f},
        {.032f,-.019f,.016f,-.013f,.002f}},16,2,.27f);
    form(pod,glass(0x94acba,.77f),{{-.02f,0,.061f,-.03f,.03f},
        {-.018f,0,.067f,-.032f,.032f},{-.016f,0,.067f,-.032f,.032f}},16,1,.28f);
}

void mask(Geo g,Geo side,Mat red) {
    // No touring screen. The black spine between the two red brows rises to the TFT.
    form(g,trim,{{.552f,0,.064f,.887f,1.015f},{.589f,0,.071f,.817f,1.086f},
        {.622f,0,.082f,.749f,1.032f},{.651f,0,.096f,.736f,.86f},
        {.686f,0,.076f,.729f,.787f},{.718f,0,.021f,.721f,.753f}},16,2,.22f);
    side.tube({.526f,.082f,.97f},{.621f,.061f,.918f},.014f,spar,8);
    side.tube({.565f,.066f,.981f},{.572f,.212f,.983f},.009f,trim,8);
    side.ellipsoid({.577f,.226f,.983f},{.018f,.041f,.014f},weave,10,4);
    side.ellipsoid({.589f,.232f,.983f},{.01f,.033f,.011f},glass(0x9c9a91),10,4);
    side.ellipsoid({.597f,.232f,.983f},{.004f,.019f,.005f},Mat{0xf29a30,.23f,.12f},8,4);

    // The light mask wraps around the fork legs. Its lower lip draws up at the center.
    auto face=[](float u,float v) {
        const float z=section(u,{{0,.722f},{.26f,.702f},{.68f,.715f},{1,.742f}});
        return V3{.756f-.069f*u*u-.027f*v*v,.138f*u,
                  lerp(z,.771f+.068f*u,v)};
    };
    skin(side,weave,14,5,face);
    skin(side,trim,14,2,[&](float u,float v) {
        return lerp(face(u,0),V3{.648f,.106f*u,.737f+.015f*u},v);
    },true);
    skin(side,trim,6,2,[&](float u,float v) {
        return lerp(face(1,u),V3{.615f,.094f,.756f+.113f*u},v);
    },true);
    auto brow=[&](float u,float v) {
        const V3 root=face(u,1);
        const V3 top{.634f-.044f*u,.117f*u,
                     section(u,{{0,.866f},{.15f,.877f},{.55f,.966f},{1,.902f}})};
        return bezier(root,root+V3{-.008f,.013f*u,.042f},
                      top+V3{.043f,.012f*u,-.025f},top,v);
    };
    skin(side,red,16,8,brow);
    skin(side,red,16,2,[&](float u,float v) {
        return lerp(brow(u,1),V3{.571f,.094f*u,.863f+.028f*u},v);
    });
    skin(side,red,8,2,[&](float u,float v) {
        return lerp(brow(1,u),lerp(V3{.615f,.094f,.869f},V3{.571f,.094f,.891f},u),v);
    },true);
    skin(side,shadow,8,2,[&](float u,float v) {
        return brow(.52f+.36f*u,.64f-.119f*u+v*(.012f+.14f*std::sin(Pi*u)))+.002f*fore;
    });
    auto optic=[&](float u,float v) {
        const float lo=section(u,{{0,.55f},{.22f,.18f},{.67f,.208f},{.83f,.32f},{1,.69f}});
        return face(.074f+.886f*u,lerp(lo,.765f,v))+.003f*fore;
    };
    skin(side,glass(0x121b25),14,4,optic);
    // The reflector follows the swept mask all the way around the fork.
    skin(side,nickel,14,1,[&](float u,float v) {
        return optic(.032f+.922f*u,.068f*v)+.002f*fore;
    });
    auto reflector=[&](float u,float v) {
        const float lo=section(u,{{0,.42f},{.22f,.12f},{.69f,.155f},{1,.61f}});
        return optic(.142f+.707f*u,lerp(lo,.863f,v));
    };
    skin(side,shield,10,3,[&](float u,float v) {
        return reflector(u,v)+(.003f+.005f*std::sin(Pi*v))*fore;
    });
    skin(side,glass(0x405063),10,3,[&](float u,float v) {
        return reflector(.044f+.906f*u,.116f+.784f*v)+.009f*fore;
    });
    skin(side,lit(0xe8f6ff,4.f),8,3,[&](float u,float v) {
        const float h=.18f+.49f*std::sin(Pi*u);
        return reflector(.219f+.651f*u,.53f+(v-.5f)*h)+(.011f+.004f*std::sin(Pi*v))*fore;
    });
    // The V flattens at the nose and widens into two chisel tips.
    auto guide=[&](float u,float v) {
        const float h=section(u,{{0,.565f},{.088f,.614f},{.45f,.735f},{.84f,.716f},{1,.81f}});
        return face(u*(.926f+.065f*v),lerp(h,.949f,v));
    };
    skin(side,nickel,16,3,[&](float u,float v) {
        return guide(u,v)+.006f*fore;
    });
    skin(side,lit(0xeeffff,3.8f),16,3,[&](float u,float v) {
        return guide(.975f*u,.117f+.76f*v)+(.008f+.003f*std::sin(Pi*v))*fore;
    });
}

// Inverted cambered blades. The broad, curled tips roll up into short end plates.
void wings(Geo side) {
    for (int deck=0;deck<2;++deck) {
        auto foil=[&](float u,float angle) {
            const float t=.5f-.5f*std::cos(angle);
            const float reach=smooth(.78f,1.f,u);
            const float x=.382f-.051f*deck+.036f*u+(.149f-.041f*u)*t;
            const float z=.703f-.117f*deck-.069f*t-.017f*u-.016f*std::sin(Pi*t)
                         +reach*(.041f-.022f*t);
            return V3{x,.186f+.124f*u,z+.0095f*std::sin(angle)*(.63f+.6f*t)};
        };
        skin(side,weave,10,16,[&](float u,float v){return foil(u,Tau*v);},true);
        for (float u:{0.f,1.f}) {
            const V3 normal=u>0?out:-out;
            const auto base=static_cast<std::uint32_t>(side.mesh.vertices.size());
            for (int j=0;j<16;++j)
                side.vertex(foil(u,(u>0?Tau:-Tau)*j/16),normal,{},trim);
            // Close across the short thickness to follow the camber.
            for (int j=0;j<8;++j) {
                if (j<7) side.face(base+j,base+j+1,base+15-j);
                if (j>0) side.face(base+j,base+15-j,base+16-j);
            }
        }
        form(side,trim,{{.329f-.047f*deck,.183f,.017f,.694f-.117f*deck,.724f-.117f*deck},
             {.398f-.047f*deck,.198f,.022f,.655f-.117f*deck,.711f-.117f*deck},
             {.464f-.047f*deck,.193f,.015f,.652f-.117f*deck,.679f-.117f*deck}},8);
        screw(side,{.388f-.047f*deck,.219f,.686f-.117f*deck});
    }
}

void shrouds(Geo side,Mat red) {
    // Separate upper and lower cheeks leave the diagonal opening over the frame spar.
    form(side,red,{{-.036f,.174f,.009f,.77f,.787f},{.038f,.179f,.026f,.749f,.847f},
         {.121f,.185f,.035f,.766f,.916f},{.222f,.183f,.038f,.796f,.951f},
         {.336f,.174f,.045f,.784f,.91f},{.417f,.154f,.035f,.751f,.849f},
         {.478f,.141f,.021f,.702f,.781f},{.528f,.124f,.009f,.698f,.71f}},16,3,.26f,-.32f);
    form(side,red,{{.133f,.181f,.009f,.675f,.684f},{.231f,.197f,.03f,.665f,.743f},
         {.315f,.191f,.043f,.68f,.813f},{.398f,.172f,.036f,.709f,.811f},
         {.47f,.152f,.015f,.713f,.739f}},12,3,.27f,-.38f);
    form(side,trim,{{.109f,.148f,.014f,.691f,.712f},{.215f,.157f,.024f,.646f,.686f},
         {.348f,.161f,.033f,.616f,.708f},{.447f,.145f,.018f,.678f,.715f}},10);
    bend(side,trim,.004f,{-.025f,.179f,.781f},{.04f,.199f,.858f},
         {.145f,.205f,.935f},{.22f,.183f,.955f},10,5);
    screw(side,{.011f,.201f,.783f});

    // Split lower scoop with a through-slot under the upper flange.
    form(side,red,{{.084f,.149f,.01f,.315f,.324f},{.168f,.17f,.028f,.284f,.363f},
         {.245f,.176f,.031f,.264f,.388f},{.319f,.161f,.032f,.243f,.377f},
         {.356f,.146f,.02f,.28f,.358f}},12,2,.39f,.22f);
    form(side,red,{{.211f,.133f,.01f,.174f,.191f},{.27f,.145f,.025f,.158f,.258f},
         {.32f,.149f,.031f,.154f,.324f},{.36f,.139f,.019f,.174f,.348f}},10,2,.29f);
    form(side,red,{{.108f,.155f,.008f,.302f,.318f},{.174f,.169f,.012f,.23f,.289f},
         {.232f,.158f,.012f,.176f,.207f},{.268f,.15f,.008f,.163f,.179f}},8);
    screw(side,{.147f,.194f,.317f});
    screw(side,{.319f,.173f,.179f});
    wings(side);
}

void coolers(Geo side) {
    // Two different widths and inclinations follow the tire envelope.
    for (int bank=0;bank<2;++bank) {
        const float w=bank?.15f:.184f;
        auto core=[&](float u,float v) {
            const float z=bank?lerp(.127f,.352f,v):lerp(.362f,.704f,v);
            const float x=bank?.373f+.003f*v:.377f+.105f*v;
            return V3{x-.031f*u*u,w*u,z};
        };
        skin(side,shadow,8,2,core);
        skin(side,casing,8,2,[&](float u,float v){return core(u,v)-.046f*fore;},true);
        for (float v:{0.f,1.f})
            skin(side,spar,8,1,[&](float u,float t){return core(u,v)-.046f*t*fore;},v==0);
        const int count=bank?13:21;
        for (int i=0;i<count;++i) {
            skin(side,steel(0x76787b,.52f),5,1,[&](float u,float v){
                return core(u,(i+.28f+.28f*v)/count)+.001f*fore;
            });
        }
        for (float u:{.22f,.57f,.9f})
            side.tube(core(u,0),core(u,1),.003f,casing,5,false);
        const V3 a=core(1,0)-.019f*fore,b=core(1,1)-.019f*fore;
        side.tube(a,b,.031f,trim,8);
        side.tube(a+.025f*out,b+.025f*out,.007f,spar,6);
        screw(side,a+.032f*out+.021f*Up);
    }
    bend(side,trim,.017f,{.345f,.176f,.423f},{.17f,.195f,.388f},
         {.27f,.174f,.531f},{.139f,.138f,.573f},10);
    side.tube({.246f,.15f,.599f},{.313f,.175f,.384f},.012f,casing,8);
    side.tube({.069f,.14f,.701f},{.382f,.164f,.594f},.016f,trim,8);
}

void vFour(Geo g,Geo side) {
    form(g,casing,{{-.139f,0,.089f,.379f,.445f},{-.081f,0,.134f,.31f,.5f},
         {.068f,0,.151f,.283f,.568f},{.161f,0,.14f,.31f,.539f},
         {.222f,0,.099f,.397f,.477f}},16,2,.38f);
    form(g,magnesium,{{-.062f,0,.055f,.186f,.303f},{-.027f,0,.097f,.18f,.33f},
         {.091f,0,.113f,.24f,.347f},{.17f,0,.079f,.31f,.371f}},12);
    const V3 crank{.079f,0,.43f};
    for (float pitch:{radians(22),radians(112)}) {
        Geo bank=g.local(crank,0,pitch);
        for (float y:{-.052f,.052f}) {
            bank.tube({.057f,y,0},{.186f,y,0},.061f,casing,12,false);
            bank.tube({.153f,y,0},{.16f,y,0},.063f,spar,12,false);
            bank.tube({.17f,y,0},{.178f,y,0},.063f,trim,12,false);
        }
        form(bank,spar,{{.151f,0,.116f,-.068f,.064f},{.172f,0,.129f,-.079f,.074f},
             {.216f,0,.128f,-.078f,.078f},{.238f,0,.115f,-.074f,.069f}},12,1,.41f);
        form(bank,trim,{{.234f,0,.121f,-.074f,.073f},{.247f,0,.125f,-.078f,.076f},
             {.268f,0,.112f,-.072f,.07f},{.276f,0,.103f,-.053f,.053f}},12,1,.42f);
        for (float sign:{-1.f,1.f}) {
            for (float z:{-.045f,.045f}) {
                const V3 boss{.208f,.126f*sign,z};
                bank.cone(boss-.014f*sign*out,boss+.008f*sign*out,.031f,.025f,casing,10);
                screw(bank,boss+.008f*sign*out,sign*out,.007f);
            }
            bank.tube({.166f,sign*.125f,0},{.246f,sign*.126f,0},.006f,shield,6);
        }
    }
    // The timing chest sits above the clutch on the right-hand face.
    const V3 hub{.087f,.154f,.573f};
    g.ellipsoid(hub,{.078f,.029f,.115f},magnesium,16,8);
    for (int j=0;j<7;++j) {
        const V2 d=dir(Tau*j/7);
        g.tube(hub+.027f*out,hub+V3{d.x*.066f,.015f,d.y*.098f},.003f,shield,5);
    }
    g.tube(hub+.023f*out,hub+.034f*out,.019f,magnesium,12);
    screw(g,hub+.034f*out);
    for (float sign:{-1.f,1.f}) {
        const bool clutch=sign>0;
        const V3 axis=sign*out;
        const V3 p=clutch?V3{.024f,.142f,.427f}:V3{.105f,-.142f,.429f};
        const float r=clutch?.112f:.083f;
        g.cone(p-.031f*axis,p+.017f*axis,r*1.12f,r*1.05f,casing,20);
        g.tube(p+.016f*axis,p+.021f*axis,r,shadow,20,false);
        g.cone(p+.021f*axis,p+.044f*axis,r,r*.94f,magnesium,24);
        g.cone(p+.044f*axis,p+.054f*axis,r*.94f,r*.79f,magnesium,24);
        g.tube(p+.054f*axis,p+.056f*axis,r*.62f,spar,24);
        g.tube(p+.056f*axis,p+.058f*axis,r*.58f,magnesium,24);
        if (!clutch) {
            g.tube(p+.058f*axis,p+.064f*axis,.029f,shield,12);
            screw(g,p+.064f*axis,axis,.011f);
        }
        for (int i=0;i<9;++i) {
            const V2 d=dir(Tau*(i+.5f)/9);
            const V3 lug=p+V3{d.x,0,d.y}*(r*1.02f);
            g.tube(lug,lug+.033f*axis,.011f,casing,8,false);
            screw(g,lug+.033f*axis,axis);
        }
    }
    side.tube({-.10f,.024f,.41f},{-.10f,.147f,.41f},.033f,casing,12);
    side.tube({-.10f,.147f,.41f},{-.10f,.153f,.41f},.024f,shield,12);
    screw(side,{-.10f,.153f,.41f},out,.015f);
    bend(side,trim,.008f,{-.061f,.093f,.658f},{.039f,.171f,.683f},
         {.192f,.168f,.651f},{.227f,.122f,.553f});
    bend(g,trim,.008f,{-.139f,.12f,.526f},{-.132f,.225f,.558f},
         {.061f,.235f,.549f},{.102f,.184f,.477f});
}

void underbellyExhaust(Geo g,Geo side,const Spec& s) {
    // Front primaries turn below the oil cooler. The rear pair curl behind the
    // upright bank and merge on the right, clear of the left drive pinion.
    bend(side,hot,.024f,{.292f,.061f,.455f},{.333f,.074f,.382f},
         {.318f,.099f,.211f},{.221f,.113f,.197f},10,9);
    bend(side,hot,.024f,{.221f,.113f,.197f},{.132f,.125f,.184f},
         {.042f,.121f,.183f},{-.059f,.108f,.181f},7,9);
    side.tube({.063f,.119f,.185f},{.082f,.12f,.186f},.027f,shield,10,false);
    for (int i=0;i<2;++i) {
        const V3 port{-.065f,.053f-.106f*i,.607f};
        const V3 elbow{-.256f,.099f+.05f*i,.537f+.047f*i};
        bend(g,hot,.024f,port,{-.158f,port.y,.601f},{-.256f,.029f,.68f+.038f*i},elbow,10,9);
        bend(g,hot,.024f,elbow,{-.256f,elbow.y+.026f,.45f},
             {-.16f,.091f+.049f*i,.407f},{-.149f,.089f+.044f*i,.257f},10,9);
    }
    form(g,weave,{{-.299f,.119f,.027f,.525f,.576f},{-.27f,.134f,.051f,.464f,.623f},
         {-.219f,.137f,.055f,.424f,.621f},{-.166f,.112f,.046f,.446f,.567f}},12,2,.25f);
    screw(g,{-.247f,.189f,.561f});
    form(g,casing,{{-.287f,0,.066f,.164f,.235f},{-.216f,0,.127f,.137f,.29f},
         {-.088f,0,.13f,.134f,.27f},{.012f,0,.107f,.151f,.219f}},12);
    form(side,shield,{{-.318f,.137f,.038f,.199f,.229f},{-.297f,.135f,.058f,.176f,.253f},
         {-.245f,.134f,.081f,.139f,.286f},{-.118f,.132f,.077f,.132f,.276f},
         {-.019f,.132f,.056f,.137f,.24f},{.018f,.118f,.033f,.157f,.216f}},12,2,.42f,.23f);
    bend(side,nickel,.005f,{-.304f,.186f,.24f},{-.224f,.23f,.284f},
         {-.094f,.219f,.232f},{-.016f,.177f,.219f},8,5);
    screw(side,{-.213f,.207f,.262f});
    screw(side,{-.033f,.189f,.22f});
    // Flared surrounds and deeply recessed, angled mouths around both jet sockets.
    Geo tip=side.local(s.tailpipe,-.35f,-.38f,-.41f);
    form(tip,hot,{{-.004f,0,.045f,-.036f,.036f},{.004f,0,.054f,-.044f,.044f},
         {.032f,0,.064f,-.049f,.051f},{.067f,0,.059f,-.047f,.05f}},12,1,.46f);
    form(tip,shadow,{{-.006f,0,.041f,-.029f,.029f},{-.003f,0,.043f,-.032f,.032f}},12,1,.4f);
    tip.tube({-.007f,0,0},{-.006f,0,0},s.outlet*.79f,trim,14);
    tip.tube({-.008f,0,0},{-.007f,0,0},s.outlet*.69f,shadow,14);
}

} // namespace

void streetfighter(Geo g,const Spec& s) {
    const Mat red=lacquer(s.color);
    Mesh right;
    Geo side{right};
    tankAndSeat(g,side,s,red);
    tail(g,side,red);
    mirrors(side);
    mask(g,side,red);
    shrouds(side,red);
    coolers(side);
    vFour(g,side);
    underbellyExhaust(g,side,s);
    mirrorBody(g,right);
}

void streetfighterLamps(Geo g,Mat brake,bool) {
    for (float sign:{-1.f,1.f}) hook(g.local({-.006f,0,0}),brake,sign,.009f);
}

} // namespace night

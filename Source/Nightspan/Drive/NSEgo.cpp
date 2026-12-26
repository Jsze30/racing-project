#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 forward{1,0,0}, out{0,1,0};
constexpr Mat onyx{0x0b0e13,.53f}, weave{0x22252b,.34f,.23f}, rail=steel(0x26272b,.32f);
constexpr Mat silver=lacquer(0xc7c9ce), pewter=steel(0x878d94,.38f), bright=steel(0xc7cbd1,.22f);
constexpr Mat saddleHide{0x242329,.81f}, seam{0xb82932,.64f}, orange{0xe5641c,.41f};
constexpr Mat bronze=steel(0x998975,.45f), lens{0x710912,.18f,.26f};

// Right-hand sections go from the crown around the shoulder to the keel.
// Sweeping back the center of the last section gives the tail its sharp V.
void hull(Geo g,Mat m,std::initializer_list<V2> widths,std::initializer_list<V2> top,
          std::initializer_list<V2> bottom,int count,float fullness,float sweep=0) {
    const float from=widths.begin()->x,to=(widths.end()-1)->x;
    const auto point=[&](float u,float v) {
        const float x=lerp(from,to,u);
        const float c=std::cos(Pi*v),s=v==1?0.f:std::sin(Pi*v);
        const float y=section(x,widths)*s*(1+fullness*c*c);
        return V3{x+sweep*y*(1-u)*(1-u),y,lerp(section(x,bottom),section(x,top),.5f+.5f*c*(1+fullness*s*s))};
    };
    skin(g,m,count,12,point);
    for (float u:{0.f,1.f}) {
        const V3 center=.5f*(point(u,0)+point(u,1));
        for (int j=0;j<12;++j) {
            const V3 a=point(u,j/12.f),b=point(u,(j+1)/12.f);
            if (u==0) g.tri(center,a,b,m);
            else g.tri(center,b,a,m);
        }
    }
}

template<class Curve>
void piping(Geo g,Mat m,float r,int steps,Curve curve) {
    V3 a=curve(0.f);
    for (int i=1;i<=steps;++i) {
        const V3 b=curve(float(i)/steps);
        g.tube(a,b,r,m,6,false);
        a=b;
    }
}

void fixing(Geo g,V3 p,float r=.008f) {
    g.tube(p-.007f*out,p+.001f*out,r,bright,8);
    g.tube(p+.001f*out,p+.002f*out,.53f*r,rail,6);
}

void tankAndSeats(Geo g,Mat paint,float hip) {
    // The hollow charging cover has broad shoulders and a deeply relieved knee pocket.
    hull(g,paint,{{-.158f,.087f},{-.084f,.120f},{.087f,.187f},{.206f,.203f},{.342f,.158f},{.424f,.082f}},
        {{-.158f,.789f},{-.109f,.847f},{-.063f,.938f},{.065f,1.009f},{.150f,1.026f},{.266f,.999f},{.424f,.923f}},
        {{-.158f,.739f},{-.059f,.724f},{.115f,.788f},{.232f,.808f},{.424f,.813f}},25,.31f);
    hull(g,weave,{{.298f,.047f},{.356f,.075f},{.434f,.045f}},
        {{.298f,.984f},{.374f,.957f},{.434f,.925f}},{{.298f,.952f},{.434f,.877f}},7,.29f);
    hull(g,saddleHide,{{-.548f,.092f},{-.466f,.146f},{-.344f,.142f},{hip,.131f},{-.130f,.094f},{-.093f,.081f}},
        {{-.548f,.917f},{-.487f,.907f},{-.364f,.829f},{hip,.810f},{-.154f,.817f},{-.093f,.841f}},
        {{-.548f,.846f},{-.354f,.760f},{hip,.754f},{-.093f,.763f}},22,.4f);
    hull(g,saddleHide,{{-.853f,.067f},{-.81f,.101f},{-.646f,.124f},{-.576f,.119f},{-.521f,.077f}},
        {{-.853f,.968f},{-.809f,.984f},{-.659f,.988f},{-.59f,.995f},{-.521f,.920f}},
        {{-.853f,.949f},{-.691f,.921f},{-.521f,.881f}},16,.36f);
    piping(g,seam,.0018f,10,[](float u) {
        return bezier({-.758f,0,.987f},{-.758f,.025f,.987f},{-.668f,.060f,.986f},{-.59f,.082f,.990f},u);
    });
    piping(g,onyx,.009f,7,[](float u) {
        return bezier({-.576f,0,.989f},{-.577f,.09f,.998f},{-.592f,.12f,.973f},{-.587f,.117f,.936f},u);
    });
}

V3 stopFace(float u,float v) {
    return {-.941f+.048f*u+.008f*(1-v),.112f*u,.888f+.017f*u+.031f*v-.008f*u*u*v};
}

void tail(Geo g,Mat paint,V3 plate) {
    hull(g,weave,{{-.927f,.103f},{-.749f,.148f},{-.552f,.13f},{-.315f,.114f},{-.096f,.105f}},
        {{-.927f,.931f},{-.694f,.933f},{-.542f,.876f},{-.320f,.751f},{-.096f,.776f}},
        {{-.927f,.895f},{-.673f,.798f},{-.481f,.712f},{-.315f,.651f},{-.096f,.676f}},23,.31f,.40f);
    const std::initializer_list<V2> widths{{-.944f,.118f},{-.778f,.175f},{-.609f,.153f},{-.322f,.134f},{-.085f,.113f}};
    const std::initializer_list<V2> top{{-.944f,.948f},{-.809f,.968f},{-.635f,.95f},{-.482f,.867f},{-.315f,.779f},{-.085f,.796f}};
    const std::initializer_list<V2> bottom{{-.944f,.921f},{-.795f,.892f},{-.636f,.828f},{-.329f,.678f},{-.085f,.716f}};
    hull(g,silver,widths,top,bottom,26,.31f,.44f);
    skin(g,weave,5,7,[](float u,float v) {
        return V3{-.944f+.091f*v+.009f*u,(.013f+.016f*v)*u,.950f+.018f*v-.002f*u*u};
    },true);
    skin(g,paint,7,5,[&](float u,float v) {
        const float x=-.331f+.111f*u-.044f*v,c=.91f*v-.455f,s=std::sqrt(1-c*c);
        const float y=section(x,widths)*s*(1+.31f*c*c),r=(-.085f-x)/.859f;
        return V3{x+.44f*y*r*r,y+.0018f,lerp(section(x,bottom),section(x,top),.5f+.5f*c*(1+.31f*s*s))};
    },true);
    fixing(g,{-.617f,.155f,.887f},.013f);
    skin(g,onyx,10,3,[](float u,float v) {return stopFace(u*1.065f,1.3f*v-.15f)+.006f*forward;},true);
    skin(g,lens,10,2,stopFace,true);
    const V3 lug=plate+V3{.027f,.052f,.021f},root{-.805f,.051f,.854f};
    g.beam(root,lug,.015f,.022f,rail);
    g.beam(root-.065f*forward,lug+.044f*Up,.014f,.016f,rail);
    g.beam(lug-.037f*Up,lug+.050f*Up,.020f,.014f,rail);
    g.beam(lerp(root,lug,.50f),lerp(root-.065f*forward,lug+.044f*Up,.56f),.014f,.013f,rail);
    const V3 stalk=lug+V3{.042f,0,.055f};
    g.tube(stalk-.03f*Up,stalk+.084f*out,.010f,onyx,8);
    g.ellipsoid(stalk+.102f*out,{.019f,.042f,.014f},rail,10,5);
    g.ellipsoid(stalk+.103f*out-.008f*forward,{.014f,.037f,.010f},{0xe87419,.22f,.28f,.24f},10,5);
}

// Aluminum pack with two banks of vertical cooling ribs. The ribs turn
// around the radiused front corners and sit behind the open side scoops.
void battery(Geo g) {
    hull(g,steel(0x565a60,.51f),{{-.029f,.094f},{.035f,.148f},{.305f,.166f},{.350f,.154f},{.369f,.137f}},
        {{-.029f,.712f},{.155f,.802f},{.324f,.759f},{.369f,.643f}},
        {{-.029f,.592f},{.091f,.276f},{.205f,.198f},{.369f,.206f}},15,.46f);
    const auto wall=[](float u,float v) {
        const float theta=.5f*Pi*sat((u-.56f)/.16f);
        return V3{.373f-.034f*(1-std::cos(theta))-.118f*sat((u-.72f)/.28f)+.009f*v,
                  .139f*sat(u/.56f)+.033f*std::sin(theta),.225f+.321f*v};
    };
    skin(g,pewter,25,2,wall);
    for (float h:{0.f,1.f}) {
        skin(g,rail,25,2,[&](float u,float v) {
            const V3 p=wall(u,h);
            return p-v*V3{.034f,.18f*p.y,0};
        },h==0);
    }
    skin(g,rail,2,2,[&](float u,float v){return wall(1,v)-.036f*u*out;});
    for (int bank=0;bank<2;++bank) {
        const float base=bank?.49f:.015f,span=bank?.495f:.438f;
        for (int i=0;i<23;++i) {
            const float t=(i+.5f)/23;
            const V3 normal=unit(cross(wall(t+.002f,0)-wall(t-.002f,0),Up));
            skin(g,bright,3,3,[&](float u,float v) {
                const float eased=(u-.5f)*.033f*(.77f+.23f*std::sin(Pi*v));
                return wall(t+eased,base+v*span)+normal*(.007f*std::sin(Pi*u)*(.61f+.39f*std::sin(Pi*v)));
            });
        }
    }
    skin(g,rail,25,1,[&](float u,float v) {return wall(u,.465f+.012f*v)+V3{.001f,.001f*u,0};});
    for (float t:{.19f,.52f,.81f}) {
        const V3 p=wall(t,.471f),axis=t>.72f?out:forward;
        g.tube(p,p+.004f*axis,.005f,bright,6);
    }
    const auto cooler=[](float u,float v) {
        return V3{.395f+.037f*v-.032f*u*u,.174f*u,.547f+.145f*v};
    };
    skin(g,onyx,8,2,cooler);
    for (int i=0;i<=12;++i)
        skin(g,i==0 || i==12?pewter:rail,6,1,[&](float u,float v) {
            return cooler(u,(i+.33f*v)/12.33f)+(.003f+.005f*v)*forward;
        });
    g.tube(cooler(1,0),cooler(1,1),.013f,rail,8);
    piping(g,rubber(),.012f,6,[](float u) {
        return bezier({.362f,.174f,.561f},{.361f,.192f,.502f},{.294f,.177f,.454f},{.309f,.16f,.399f},u);
    });
}

void powertrain(Geo g) {
    const V3 axis{.026f,0,.437f};
    g.tube(axis,axis+.123f*out,.126f,rail,22,false);
    g.cone(axis+.118f*out,axis+.147f*out,.128f,.109f,bronze,22);
    g.tube(axis+.147f*out,axis+.152f*out,.082f,pewter,20);
    g.cone(axis+.152f*out,axis+.162f*out,.069f,.059f,bronze,20);
    g.tube(axis+.162f*out,axis+.164f*out,.042f,rail,18);
    for (int i=0;i<9;++i) {
        const V2 d=dir(Tau*i/9);
        const V3 r{d.x,0,d.y};
        g.beam(axis+.067f*r+.150f*out,axis+.106f*r+.145f*out,.009f,.007f,bronze);
        fixing(g,axis+.098f*r+.151f*out,.006f);
    }
    const V3 gear{-.091f,0,.525f};
    g.tube(gear,gear+.110f*out,.106f,bronze,18,false);
    g.cone(gear+.109f*out,gear+.126f*out,.107f,.088f,bronze,18);
    for (int i=0;i<6;++i) {
        const V2 d=dir(Tau*i/6);
        const V3 p=gear+V3{.079f*d.x,.129f,.079f*d.y};
        g.beam(gear+.126f*out,p,.009f,.008f,pewter);
        fixing(g,p,.006f);
    }
    g.tube(gear+.115f*out,gear+.135f*out,.033f,bronze,12);
    piping(g,orange,.010f,8,[](float u) {
        return bezier({-.048f,.101f,.573f},{-.088f,.164f,.717f},{.067f,.167f,.616f},{.104f,.123f,.733f},u);
    });
    g.tube({-.045f,.106f,.569f},{-.055f,.119f,.603f},.016f,onyx,8);
}

void trellis(Geo g) {
    const V3 pivot{-.10f,.145f,.41f},rear{-.277f,.125f,.609f},joint{.007f,.158f,.727f};
    const V3 crest{.137f,.169f,.802f},head{.485f,.068f,.918f},lug{.282f,.166f,.671f};
    g.tube(pivot,rear,.019f,rail,10);
    g.tube(rear,crest,.018f,rail,10);
    g.tube(joint,pivot,.016f,rail,10);
    g.tube(crest,head,.018f,rail,10);
    g.tube(joint,lug,.017f,rail,10);
    g.tube(lug,head,.018f,rail,10);
    g.tube(crest,lug,.014f,rail,10);
    for (V3 p:{joint,rear,crest}) {
        g.tube(p-.022f*out,p+.022f*out,.024f,rail,12);
        g.tube(p+.022f*out,p+.024f*out,.018f,onyx,10);
    }
    g.tube(pivot-.009f*out,pivot+.014f*out,.033f,rail,14);
    fixing(g,pivot+.019f*out,.019f);
    const V3 seat{-.417f,.109f,.773f},tip{-.798f,.081f,.882f};
    g.tube(rear,seat,.015f,rail,9);
    g.tube(seat,tip,.014f,rail,9);
    g.tube(rear,tip,.013f,rail,9);
    g.tube(seat,{-.544f,.102f,.75f},.012f,rail,8);
    g.tube(rear,{-.135f,.019f,.695f},.016f,rail,9);
    // Carbon surrounds the triangular open vent beneath the tank.
    const auto arch=[](float u,float v) {
        const float x=lerp(-.293f,.426f,u);
        const float rise=section(x,{{-.293f,.665f},{-.218f,.686f},{.094f,.818f},{.162f,.835f},{.26f,.812f},{.426f,.696f}});
        const float w=section(x,{{-.293f,.133f},{.018f,.178f},{.152f,.198f},{.426f,.204f}});
        return V3{x,w+.009f*std::sin(Pi*v),rise-(.040f+.023f*u)*(1-v)};
    };
    skin(g,weave,22,4,arch,true);
    skin(g,rail,22,1,[&](float u,float v){return arch(u,1)-.043f*v*out;},true);
    skin(g,onyx,22,1,[&](float u,float v){return arch(u,0)-.035f*v*out;});
    skin(g,weave,12,3,[](float u,float v) {
        return lerp(bezier({.006f,.158f,.637f},{.136f,.189f,.576f},{.315f,.194f,.60f},{.403f,.195f,.616f},u),
                    bezier({.006f,.166f,.735f},{.131f,.196f,.687f},{.288f,.199f,.643f},{.403f,.204f,.693f},u),v);
    },true);
}

V3 waist(float u) {
    return bezier({-.092f,.184f,.540f},{.048f,.212f,.603f},{.422f,.248f,.634f},{.689f,.206f,.651f},u);
}

V3 shoulder(float u) {
    return bezier({.209f,.178f,.847f},{.371f,.210f,.829f},{.564f,.246f,.847f},{.772f,.203f,.757f},u);
}

V3 scoop(float u,float v) {
    const V3 bottom{section(u,{{0,-.092f},{.14f,-.017f},{.61f,.214f},{.90f,.342f},{1,.413f}}),
                    section(u,{{0,.178f},{.20f,.189f},{.65f,.185f},{1,.135f}}),
                    section(u,{{0,.518f},{.14f,.448f},{.61f,.326f},{.90f,.177f},{1,.153f}})};
    const V3 crease=bezier({-.096f,.184f,.534f},{.065f,.22f,.502f},{.233f,.244f,.443f},{.335f,.213f,.421f},u);
    const V3 p=v<.53f?lerp(bottom,crease,v/.53f):lerp(crease,waist(u),(v-.53f)/.47f);
    return p+out*(.012f*u*std::sin(Pi*(v<.53f?v/.53f:1+(v-.53f)/.47f)));
}

void fairing(Geo g,Mat paint) {
    hull(g,weave,{{-.216f,.082f},{-.119f,.125f},{.191f,.167f},{.404f,.135f}},
        {{-.216f,.198f},{-.121f,.307f},{.023f,.449f},{.201f,.346f},{.404f,.163f}},
        {{-.216f,.178f},{-.023f,.159f},{.312f,.137f},{.404f,.144f}},17,.39f);
    for (float x:{-.009f,.084f})
        g.beam({x,.148f,.366f},{x+.107f,.155f,.193f},.016f,.012f,rail);
    skin(g,paint,17,5,[](float u,float v){return scoop(u,.53f*v);},true);
    skin(g,paint,17,5,[](float u,float v){return scoop(u,.53f+.47f*v);},true);
    skin(g,weave,17,2,[](float u,float v){return scoop(u,0)-.067f*v*out;});
    skin(g,weave,17,2,[](float u,float v){return waist(u)-.045f*v*out;},true);
    skin(g,rail,12,2,[](float u,float v){return scoop(1,v)-.037f*u*out;},true);
    skin(g,rail,12,2,[](float u,float v){return scoop(0,v)-.028f*u*out;});
    skin(g,steel(0x68696e,.43f),14,2,[](float u,float v) {
        return scoop(.25f+.742f*u,.832f-.474f*u+.112f*v)+.002f*out;
    },true);
    skin(g,onyx,7,2,[](float u,float v) {
        return scoop(.19f+.16f*u+.031f*v*(1-.95f*u),.844f-.761f*u)+.002f*out;
    },true);
    fixing(g,scoop(.034f,.63f)+.002f*out);
    fixing(g,scoop(.893f,.036f)+.002f*out);

    // Upper cheeks bridge the pack and the lower lip of the projector ducts.
    const auto cheek=[](float u,float v) {
        const V3 bottom=waist(.567f+.433f*u);
        return lerp(bottom,shoulder(u),v)+(.018f-.008f*u)*std::sin(Pi*v)*out;
    };
    skin(g,paint,16,7,cheek,true);
    skin(g,weave,8,2,[](float u,float v){return shoulder(.5f*u)-.054f*v*out;},true);
    skin(g,weave,6,2,[&](float u,float v){return cheek(1,v)-.049f*u*out;},true);
    skin(g,weave,5,2,[&](float u,float v){return cheek(0,v)-.044f*u*out;});
    skin(g,onyx,14,4,[&](float u,float v) {
        return cheek(.337f+.663f*u-.073f*v,.012f+.216f*v*(1-.57f*u))+.002f*out;
    },true);
    for (float h:{.031f,.091f,.151f})
        skin(g,rail,10,1,[&](float u,float v) {
            return cheek(.343f+.585f*u-.32f*h,(h+.023f*v)*(1-.57f*u))+(.008f-.004f*v)*out;
        },true);
    skin(g,silver,14,2,[&](float u,float v) {
        return cheek(.323f+.632f*u-.035f*v,(.253f+.109f*v)*(1-.55f*u))+.002f*out;
    },true);
    const V3 mount=cheek(.663f,.088f);
    g.cone(mount,mount+.036f*out,.018f,.011f,rail,10);
    g.ellipsoid(mount+.037f*out,{.022f,.018f,.012f},{0xffb75d,.22f,.29f,.24f},10,5);
    fixing(g,cheek(.214f,.041f)+.002f*out);
}

V3 brow(float u) {
    return {section(u,{{0,.964f},{.34f,.912f},{.72f,.845f},{1,.739f}}),.227f*u,
            section(u,{{0,.779f},{.085f,.783f},{.37f,.880f},{.71f,.905f},{1,.913f}})};
}

V3 windscreen(float u,float v) {
    const float w=section(v,{{0,.062f},{.27f,.123f},{.73f,.153f},{1,.149f}});
    return {.869f-.398f*v-(.055f+.027f*v)*u*u,w*u,
            .940f+.316f*v-.090f*v*v+(.027f-.105f*v)*u*u};
}

V3 lip(float u) {
    return {.962f-.105f*u-.085f*u*u,.203f*u,.774f+.014f*u-.031f*u*u};
}

void headlight(Geo g,V3 center) {
    const V3 shell=center-.023f*forward;
    g.cone(shell-.144f*forward,shell,.070f,.052f,onyx,18);
    g.cone(shell,shell+.013f*forward,.052f,.045f,rail,24,false);
    skin(g,onyx,24,1,[&](float u,float v) {
        const V2 d=dir(Tau*u)*lerp(.045f,.037f,v);
        return shell+V3{.013f-.004f*v,d.x,d.y};
    });
    g.cone(shell+.009f*forward,shell+.011f*forward,.037f,.034f,bright,24,false);
    g.tube(shell+.006f*forward,shell+.008f*forward,.037f,glass(0x324058),24);
    const auto projector=[&](float u,float v) {
        const float a=lerp(-1.47f,1.47f,u);
        const float y=std::sin(a),z=std::cos(a)*v;
        return center+V3{-.012f*(y*y+z*z),.034f*y,.034f*z};
    };
    skin(g,lit(0xfff7e2,6.5f),12,4,[&](float u,float v){return projector(u,v-1);});
    skin(g,glass(0x708499,.63f),12,4,projector);
    piping(g,bright,.0015f,10,[&](float u){return projector(u,0);});
    g.ellipsoid(center+V3{-.002f,-.012f,.014f},{.003f,.007f,.004f},lit(0xe1f3ff,2),8,4);
}

void nose(Geo g,Mat paint,V3 center) {
    // From the silver central beak to the eyebrow tips, each duct has a
    // recessed back wall, an undercut roof and a separate lower blade.
    const auto back=[](float u,float v) {
        return V3{.685f-.059f*u,.190f*u,lerp(.768f-.013f*u,.957f-.056f*u,v)};
    };
    skin(g,onyx,10,3,back);
    skin(g,weave,16,4,[&](float u,float v){return lerp(brow(u),back(u,1),v);},true);
    skin(g,rail,12,4,[&](float u,float v){return lerp(lip(u),back(u,0),v);});
    skin(g,silver,14,2,[](float u,float v){return lip(u)+v*V3{-.009f,0,-.013f};},true);
    skin(g,onyx,14,3,[&](float u,float v){return lerp(lip(u),back(u,0),v)-.013f*Up;},true);
    skin(g,weave,8,4,[&](float u,float v) {
        return lerp(back(1,v),lerp(lip(1),brow(1),v),u);
    },true);
    const auto rim=[](float u) {
        return bezier({.468f,.192f,.852f},{.526f,.209f,.875f},{.668f,.220f,.886f},brow(1),u);
    };
    skin(g,paint,8,5,[&](float u,float v) {
        return lerp(shoulder(.5f+.5f*u),rim(u),v)+.008f*std::sin(Pi*v)*out;
    },true);
    headlight(g,center);
    const auto hood=[](float u,float v) {
        const V3 a=brow(u),b=u<.375f?windscreen(u/.375f,0):windscreen(1,(u-.375f)*.88f);
        return lerp(a,b,v)+std::sin(Pi*v)*V3{.021f,.009f*u,.012f};
    };
    skin(g,silver,9,7,[&](float u,float v){return hood(.375f*u,v);});
    skin(g,silver,15,7,[&](float u,float v){return hood(.375f+.625f*u,v);});
    skin(g,paint,13,6,[&](float u,float v) {
        return hood(.421f+.562f*u+.034f*v,.049f+(.733f-.298f*u)*v)+V3{.0015f,.0015f,.0015f};
    });
    skin(g,weave,8,7,[&](float u,float v) {
        const V3 rear=bezier(rim(0),{.442f,.185f,.881f},{.461f,.172f,.991f},windscreen(1,.78f),v);
        const V3 beneath=lerp(rear,hood(1,v),u);
        const V3 crown=windscreen(1,lerp(.78f,.55f,u))-lerp(windscreen(1,.78f),windscreen(1,.55f),u);
        return beneath+(rim(u)-lerp(rim(0),rim(1),u))*(1-v)+v*crown;
    },true);
    skin(g,silver,14,3,[](float u,float v) {
        const V3 p=windscreen(1,v);
        return p+u*V3{-.009f,.027f-.018f*v,-.048f+.043f*v};
    });
    skin(g,glass(0x192330),12,5,[](float u,float v){return windscreen(u,.329f*v);});
    skin(g,onyx,12,5,[](float u,float v){return windscreen(u,.329f*v)-.003f*forward;},true);
    skin(g,clear(26),16,10,[](float u,float v){return windscreen(u,.329f+.671f*v);});
    piping(g,bright,.0021f,12,[](float u){return windscreen(1,u);});
    piping(g,glass(0x84a8bd),.0017f,12,[](float u){return windscreen(u,1);});
    for (float t:{.16f,.52f,.82f}) {
        const V3 p=windscreen(1,t)+V3{-.004f,.008f,-.008f};
        g.tube(p-.005f*forward,p+.005f*forward,.005f,bright,7);
    }
    // Each pair sits in one swept recess at the foot of the screen.
    const auto marker=[](float u,float v) {
        const float h=.016f+.048f*u+.082f*v;
        return windscreen(.165f+.64f*u,h)+.003f*forward;
    };
    skin(g,pewter,6,2,marker);
    for (int i=0;i<2;++i)
        skin(g,lit(0xe6f6ff,4.8f),4,2,[&](float u,float v) {
            return marker(.065f+.45f*i+.42f*u,.16f+.68f*v)+.002f*forward;
        });
}

void mirror(Geo g) {
    const V3 base=windscreen(1,.463f)+V3{-.007f,.012f,-.020f};
    const V3 hinge=base+V3{-.012f,.032f,.026f},neck{.540f,.311f,1.093f};
    g.ellipsoid(base,{.031f,.022f,.024f},rail,12,6);
    g.cone(base,hinge,.017f,.012f,onyx,10);
    g.cone(hinge,neck,.009f,.016f,rail,10);
    g.ellipsoid(hinge,{.014f,.016f,.015f},onyx,10,5);
    // The rear face is inset into a twisted teardrop housing.
    const auto pod=[](float u,float v) {
        const float a=Tau*u,c=std::cos(a),s=std::sin(a);
        const float r=section(v,{{0,.04f},{.19f,.78f},{.35f,.965f},{.53f,1},{.77f,.80f},{1,.05f}});
        const float y=.076f*c*r,z=.041f*s*r*(1-.24f*c);
        return V3{.493f+.068f*v-.16f*y,.359f+y-.021f*v*v,1.123f+z+.30f*y-.012f*v*v};
    };
    constexpr Mat reflection=glass(0x829eaf,.79f);
    skin(g,reflection,18,3,[&](float u,float v){return pod(u,.22f*v);});
    skin(g,onyx,18,3,[&](float u,float v){return pod(u,.22f+.17f*v);});
    skin(g,rail,18,6,[&](float u,float v){return pod(u,.39f+.61f*v);});
    for (int i=1;i<17;++i) {
        g.tri(pod(0,0),pod((i+1)/18.f,0),pod(i/18.f,0),reflection);
        g.tri(pod(0,1),pod(i/18.f,1),pod((i+1)/18.f,1),rail);
    }
}

} // namespace

void ego(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    const Frame stem=bikeHeadstock(s);
    g.tube(stem.origin-.185f*stem.z,stem.origin-.027f*stem.z,.057f,rail,16);
    g.tube({.485f,-.069f,.918f},{.485f,.069f,.918f},.024f,rail,10);
    Mesh half;
    tankAndSeats({half},paint,-.19f*s.wheelbase);
    tail({half},paint,s.plate);
    trellis({half});
    battery({half});
    powertrain({half});
    fairing({half},paint);
    nose({half},paint,s.head);
    mirror({half});
    mirrorBody(g,half);
}

void egoLamps(Geo g,Mat brake,bool) {
    for (float side:{-1.f,1.f}) {
        for (int i=0;i<8;++i) {
            const auto cell=[&](float u,float v) {
                V3 p=stopFace((i+.052f+.896f*u)/8,.119f+.762f*v);
                p.x-=.002f;
                p.y*=side;
                return p;
            };
            const float a=side>0?0.f:1.f;
            g.quad(cell(a,0),cell(a,1),cell(1-a,1),cell(1-a,0),brake);
        }
    }
}

} // namespace night

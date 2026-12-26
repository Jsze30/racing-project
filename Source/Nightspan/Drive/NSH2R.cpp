#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 ahead{1,0,0},out{0,1,0};
constexpr Mat carbon{0x20242a,.27f,.36f},edge{0x393e45,.24f,.49f},voidBlack{0x07090d,.78f};
constexpr Mat green{0x38a435,.24f,.53f},cast=steel(0x474b50,.49f),black=steel(0x222529,.42f);
constexpr Mat satin=steel(0x83878a,.28f),bright=steel(0xc5c7c7,.19f),titanium=steel(0xb3aa99,.28f);
constexpr Mat hide=rubber(0x212126),welt=rubber(0x38383d),ruby{0x790d19,.17f,.28f};

// Form a return on the exposed edges of the carbon mouldings.
template<class F>
void mould(Geo g,Mat face,int nx,int ny,F p,V3 inset,bool flip=false) {
    skin(g,face,nx,ny,p,flip);
    skin(g,carbon,nx,ny,[&](float u,float v){return p(u,v)+inset;},!flip);
    for(float e:{0.f,1.f}) {
        if(p(.5f,e).y!=0)
            skin(g,edge,nx,1,[&](float u,float t){return p(u,e)+t*inset;},flip!=(e==0));
        if(p(e,.5f).y!=0)
            skin(g,edge,ny,1,[&](float v,float t){return p(e,v)+t*inset;},flip!=(e==1));
    }
}

template<class F>
void sweep(Geo g,Mat finish,float r,int n,F path,V3 guide=out,int sides=6) {
    for(int i=0;i<=n;++i) {
        const float t=float(i)/n;
        const V3 p=path(t),axis=unit(path(sat(t+.002f))-path(sat(t-.002f)));
        const V3 b=unit(cross(axis,guide)),a=cross(b,axis);
        for(int j=0;j<sides;++j) {
            const V2 d=dir(Tau*j/sides);
            const V3 normal=a*d.x+b*d.y;
            const auto k=g.vertex(p+r*normal,normal,{t,float(j)/sides},finish);
            if(!i) continue;
            const auto next=j+1==sides?k+1-sides:k+1;
            g.face(k-sides,next-sides,k);
            g.face(k,next-sides,next);
        }
    }
}

void allen(Geo g,V3 p,V3 axis,float r=.005f) {
    g.cone(p-.002f*axis,p+.002f*axis,r,r*.83f,satin,8);
    g.tube(p+.002f*axis,p+.0025f*axis,r*.43f,voidBlack,6);
}

// The tank's shoulder breaks above the knee pocket and blends into a narrow waist.
V3 tankPoint(float u,float v) {
    const float x=lerp(-.224f,.369f,u);
    const float top=section(x,{{-.224f,.829f},{-.18f,.902f},{-.104f,.977f},{.008f,1.016f},
                               {.135f,1.010f},{.242f,.985f},{.324f,.936f},{.369f,.879f}});
    const float base=section(x,{{-.224f,.797f},{-.17f,.743f},{.006f,.763f},{.204f,.831f},{.369f,.844f}});
    const float width=section(x,{{-.224f,.078f},{-.13f,.136f},{-.036f,.190f},{.115f,.208f},
                                 {.231f,.183f},{.314f,.134f},{.369f,.082f}});
    const float tuck=(1-smooth(-.157f,.105f,x))*smooth(.47f,.94f,v);
    const float y=width*(section(v,{{0,0},{.19f,.717f},{.42f,1},{.69f,.917f},{.88f,.75f},{1,0}})-.15f*tuck*(1-v));
    const float z=section(v,{{0,1},{.19f,.944f},{.42f,.695f},{.68f,.264f},{.88f,.072f},{1,0}});
    return {x,y,lerp(base,top,z)};
}

void tankAndSeat(Geo g,Mat paint) {
    for(float a:{0.f,.42f}) {
        const float b=a==0?.42f:1.f;
        skin(g,paint,24,8,[&](float u,float v){return tankPoint(u,lerp(a,b,v));});
        for(float end:{0.f,1.f}) {
            const V3 center=lerp(tankPoint(end,0),tankPoint(end,1),.5f);
            for(int j=0;j<8;++j) {
                const V3 p=tankPoint(end,lerp(a,b,j/8.f)),q=tankPoint(end,lerp(a,b,(j+1)/8.f));
                if(end==0) g.tri(center,p,q,black);
                else g.tri(center,q,p,black);
            }
        }
    }
    sweep(g,edge,.0024f,18,[](float u){return tankPoint(u,.42f);});
    auto rail=[](float u,float v) {
        const V3 a=bezier({-.232f,.114f,.749f},{-.113f,.163f,.758f},{.111f,.215f,.868f},{.275f,.153f,.923f},u);
        const V3 b=bezier({-.178f,.135f,.690f},{-.054f,.188f,.727f},{.151f,.199f,.821f},{.298f,.143f,.900f},u);
        return lerp(a,b,v)+.029f*v*(1-v)*out;
    };
    mould(g,paint,15,3,rail,-.014f*out);
    sweep(g,black,.003f,15,[&](float u){return rail(u,0);});
    allen(g,rail(.09f,.49f),out);

    // A shallow bucket and the two raised bracing pads leave the spine exposed.
    auto cushion=[](float u,float v) {
        const float x=lerp(-.505f,-.173f,u);
        const float w=section(x,{{-.505f,.132f},{-.406f,.145f},{-.2755f,.127f},{-.173f,.086f}});
        const float z=section(x,{{-.505f,.906f},{-.409f,.848f},{-.2755f,.830f},{-.204f,.838f},{-.173f,.849f}});
        return V3{x,w*v,z-.020f*v*v*v*v};
    };
    mould(g,hide,16,7,cushion,-.045f*Up);
    sweep(g,welt,.0031f,14,[&](float u){return cushion(u,.951f);});
    auto bolster=[](float u,float v) {
        const float x=lerp(-.594f,-.411f,u);
        const float z=section(u,{{0,.965f},{.27f,.962f},{.60f,.932f},{1,.845f}});
        return V3{x,.049f+.101f*v-.020f*u,z-.017f*v*v+.016f*v*(1-v)};
    };
    mould(g,hide,10,5,bolster,-.068f*Up);
    sweep(g,welt,.003f,10,[&](float u){return bolster(u,.81f);});
    auto pan=[](float u,float v) {
        const float x=lerp(-.586f,-.129f,u);
        const float z=section(x,{{-.586f,.923f},{-.48f,.841f},{-.324f,.790f},{-.19f,.779f},{-.129f,.750f}});
        const float bottom=section(x,{{-.586f,.802f},{-.45f,.721f},{-.256f,.666f},{-.129f,.558f}});
        const float width=section(x,{{-.586f,.143f},{-.372f,.144f},{-.242f,.124f},{-.129f,.136f}});
        return V3{x,width*(1-.26f*v*v),lerp(z,bottom,v)};
    };
    mould(g,black,14,4,pan,-.014f*out);
    skin(g,carbon,14,3,[&](float u,float v){
        V3 p=pan(u,1);
        p.y*=v;
        return p-.013f*(1-v*v)*Up;
    },true);
}

V3 stopFace(float u,float v) {
    return {-.794f-.045f*v+.023f*u*u,.097f*u,.906f+.027f*u+(.067f-.024f*u)*v};
}

void tail(Geo g,Mat paint,const Spec& s) {
    auto deck=[](float u,float v) {
        const float x=lerp(-.864f,-.552f,u)+.038f*v*v*(1-u);
        const float z=section(u,{{0,1.009f},{.43f,1.015f},{.81f,1.008f},{1,.981f}});
        return V3{x,lerp(.103f,.155f,u)*v,z-.012f*v*v-.027f*u*v*v};
    };
    mould(g,paint,12,6,deck,-.029f*Up);
    skin(g,black,6,4,[&](float u,float v){
        return lerp(V3{-.482f,.137f*u,.858f},deck(1,u),v);
    });
    auto blade=[&](float u,float v) {
        const V3 a=deck(u,1);
        const V3 b=bezier({-.771f,.101f,.910f},{-.685f,.153f,.845f},
                          {-.517f,.177f,.766f},{-.358f,.137f,.709f},u);
        return lerp(a,b,v)+.065f*v*(1-v)*out;
    };
    mould(g,paint,14,5,blade,-.019f*out);
    auto bevel=[&](float u,float v) {
        const V3 a=blade(u,.18f+.218f*u);
        const V3 b=blade(u,.68f-.135f*u);
        return lerp(a,b,v)+(.003f+.024f*v*(1-v))*out;
    };
    mould(g,carbon,12,3,bevel,-.005f*out);
    sweep(g,edge,.003f,12,[&](float u){return bevel(u,1);});
    skin(g,carbon,12,5,[&](float u,float v){
        const V3 p=blade(u,1);
        return V3{p.x-.024f*(1-u)*(1-v),p.y*v,p.z-.022f*(1-v*v)};
    },true);
    g.tube({-.16f,.110f,.666f},{-.599f,.091f,.882f},.015f,black,9);
    g.tube({-.109f,.122f,.568f},{-.309f,.113f,.754f},.013f,cast,8);
    // Recess the cells under the sharp overhang and carry the lens round the corners.
    skin(g,ruby,12,4,[](float u,float v){return stopFace(u,v)+.003f*ahead;},true);
    for(float v:{0.f,1.f}) {
        skin(g,carbon,12,1,[&](float u,float t){
            return lerp(stopFace(u,v),v==1?deck(0,u):V3{-.748f,.111f*u,.88f+.026f*u},t);
        },v==1);
        sweep(g,lit(0xfa190c,2.5f),.0034f,12,[&](float u){return stopFace(u,v);},Up);
    }
    skin(g,ruby,4,3,[&](float u,float v){
        return lerp(stopFace(1,v),blade(.15f,.88f-.71f*v),u);
    },true);
    const V3 lug=s.plate+V3{.027f,.061f,.023f};
    g.tube({-.702f,.080f,.872f},lug,.009f,black,8);
    g.tube(lug,lug-.048f*Up,.012f,cast,8);
    g.tube(lug-.024f*Up,lug-.024f*Up-.061f*out,.010f,black,8);
}

// High-mounted vanes take the place of the H2's mirror stalks. The blade
// twists out of an inclined root before levelling off at the outer end.
void vanes(Geo g) {
    auto vane=[](float u,float v) {
        const float rise=section(u,{{0,.882f},{.33f,1.003f},{.43f,1.017f},{1,1.055f}});
        const float chord=section(u,{{0,.129f},{.35f,.096f},{1,.061f}});
        return V3{.661f-.068f*u-chord*v,.169f+.256f*u,
                  rise+.034f*v-.033f*v*v+.031f*v*(1-u)};
    };
    mould(g,carbon,16,5,vane,{.005f,0,-.012f});
    g.tube({.605f,.166f,.876f},vane(.125f,.43f),.012f,black,8);
    allen(g,vane(.116f,.54f),unit(Up-out),.006f);
    sweep(g,edge,.0026f,16,[&](float u){return vane(u,0);},ahead);
    mould(g,carbon,4,2,[&](float v,float t){
        return vane(1,v)-V3{.008f,.007f,.037f-.011f*v}*t;
    },-.005f*out,true);
    // Short lower canard and its turned-up fence at the radiator exit.
    auto canard=[](float u,float v) {
        return V3{.578f-.076f*u-(.188f-.061f*u)*v,.19f+.144f*u,
                  .543f-.034f*u+.008f*u*u+.021f*v+.021f*v*(1-v)};
    };
    mould(g,carbon,7,5,canard,-.008f*Up);
    mould(g,edge,6,2,[&](float v,float t){
        return canard(1,v)+V3{-.026f,-.013f,.048f-.025f*v}*t;
    },-.005f*out);
}

V3 screen(float u,float v) {
    const float r=u*u;
    const V3 foot{.763f-.118f*r,.149f*u,.915f+.033f*r};
    const V3 rim{.488f-.035f*r,.170f*u,1.157f-.081f*r*r};
    return lerp(foot,rim,v)+V3{.069f,0,.065f}*(v*(1-v));
}

V3 brow(float u) {
    return {.890f-.127f*u*u,.228f*u,.797f+.068f*u*u};
}

V3 sill(float u) {
    return {.876f-.174f*u*u,.228f*u,.714f-.023f*std::sin(Pi*u)+.067f*u*u};
}

void mask(Geo g,Mat paint) {
    // Clear double bubble. The inside of the fastener rails stays outside the dial.
    skin(g,clear(93),14,10,screen);
    sweep(g,steel(0x93a2af),.0028f,14,[](float u){return screen(u,1);},ahead);
    sweep(g,black,.006f,12,[](float v){return screen(1,v);});
    auto cheek=[](float u,float v) {
        return lerp(brow(u),screen(u,0),v)+V3{.042f,.080f*u,.052f}*(v*(1-v));
    };
    mould(g,carbon,16,6,cheek,{-.009f,0,-.008f});
    auto spine=[&](float u,float v) {
        const float t=u*(.15f+.30f*v);
        return cheek(t,v)+(.003f+.022f*v*(1-u))*Up;
    };
    mould(g,paint,5,7,spine,-.006f*Up);
    auto strip=[](float u,float v) {
        const V3 a=screen(1,u);
        const V3 b=bezier({.762f,.228f,.863f},{.647f,.221f,.924f},{.503f,.182f,1.011f},{.448f,.178f,1.045f},u);
        return lerp(a,b,v)+.017f*v*(1-v)*out;
    };
    mould(g,carbon,12,3,strip,-.009f*out);
    for(float u:{.12f,.47f,.82f}) allen(g,strip(u,.34f),out);
    g.tube({.542f,.067f,.974f},strip(.55f,.66f),.009f,black,8);

    // Separate inlet walls frame two deep ducts. Keep the night optics
    // hard against the ceiling so the central beak stays uninterrupted.
    auto duct=[](float u,float v,float t) {
        const float k=.121f+.879f*u;
        const V3 rim=lerp(sill(k),brow(k),v);
        const V3 throat{.639f-.050f*u,.062f+.130f*u,.742f+.038f*u+.052f*v};
        return lerp(rim,throat,t);
    };
    skin(g,voidBlack,11,3,[&](float u,float v){return duct(u,v,1);});
    for(float end:{0.f,1.f}) {
        skin(g,carbon,12,4,[&](float u,float t){return duct(u,end,t);},end==1);
        skin(g,carbon,4,4,[&](float v,float t){return duct(end,v,t);},end==0);
    }
    for(int i=1;i<10;++i) {
        const float u=i*.1f;
        g.tube(duct(u,0,.78f),duct(u,1,.78f),.002f,cast,5,false);
    }
    auto blade=[&](float u,float v) {
        const float k=.085f+.84f*u;
        const float depth=.093f+.185f*std::sin(Pi*u)+.04f*(1-u);
        return duct(k,1-depth*(1-v),.042f-.021f*v);
    };
    skin(g,edge,16,2,blade);
    skin(g,lit(0xd9eeff,3.8f),16,2,[&](float u,float v){
        return blade(.026f+.946f*u,.20f+.62f*v)+.0025f*ahead;
    });
    sweep(g,bright,.0025f,12,[&](float u){return blade(u,0);},Up);
    mould(g,carbon,4,4,[](float u,float v){
        return lerp(sill(u*.121f),brow(u*.121f),v)+.022f*v*(1-v)*ahead;
    },-.089f*ahead);
    auto lip=[](float u,float v) {
        return sill(u)+v*V3{-.110f+.048f*u,.012f*u,-.028f+.014f*u}-.024f*v*(1-v)*Up;
    };
    mould(g,carbon,16,4,lip,-.010f*Up);
    sweep(g,edge,.003f,15,[](float u){return sill(u);},Up);
    // The shelf is split at the beak and swept forward at the corner.
    mould(g,carbon,8,4,[](float u,float v){
        return V3{.814f-.053f*u-.097f*v,.047f+.206f*u,.688f-.016f*u+.025f*v+.016f*u*u};
    },-.008f*Up);
    g.tube({.787f,.214f,.749f},{.735f,.213f,.692f},.009f,edge,8);
    vanes(g);
}

V3 fairTop(float u) {
    return bezier({.765f,.226f,.863f},{.559f,.261f,.860f},
                  {.467f,.228f,.755f},{.247f,.201f,.702f},u);
}

V3 fairFold(float u) {
    return bezier({.762f,.228f,.781f},{.640f,.272f,.763f},
                  {.491f,.268f,.731f},{.289f,.220f,.649f},u);
}

void fairings(Geo g,Mat paint) {
    auto shoulder=[](float u,float v){
        return lerp(fairTop(u),fairFold(u),v)+.033f*v*(1-v)*out;
    };
    mould(g,paint,17,4,shoulder,-.012f*out,true);
    skin(g,carbon,4,3,[&](float u,float v) {
        return lerp(lerp(brow(1),sill(1),v),shoulder(0,v),u);
    });
    // Carbon rail ties the high wing, leading edge and headstock together.
    auto ridge=[](float u,float v) {
        const V3 a=bezier({.645f,.153f,.950f},{.548f,.162f,.899f},
                          {.426f,.215f,.804f},{.251f,.195f,.724f},u);
        return lerp(a,fairTop(u),v)+.021f*v*(1-v)*out;
    };
    mould(g,carbon,15,4,ridge,-.013f*out,true);
    auto lower=[](float u,float v) {
        const V3 b=bezier({.576f,.233f,.544f},{.474f,.257f,.483f},
                          {.415f,.238f,.659f},{.281f,.208f,.622f},u);
        return lerp(fairFold(u),b,v)+(.087f-.053f*u)*v*(1-v)*out;
    };
    mould(g,paint,16,7,lower,-.014f*out,true);
    sweep(g,edge,.0027f,16,[](float u){return fairFold(u);},Up);
    for(float u:{.28f,.74f}) allen(g,lower(u,.13f),out);
    // Leave an actual cutout between the upper shell and radiator shroud.
    auto shroud=[](float u,float v) {
        const V3 a=bezier({.536f,.232f,.536f},{.433f,.218f,.520f},{.343f,.221f,.467f},{.223f,.197f,.480f},u);
        const V3 b=bezier({.388f,.181f,.311f},{.341f,.188f,.379f},{.330f,.208f,.451f},{.224f,.193f,.468f},u);
        return lerp(a,b,v)+.035f*v*(1-v)*out;
    };
    mould(g,paint,12,4,shroud,-.014f*out,true);
    auto exit=[](float u,float v) {
        const V3 a=bezier({.318f,.189f,.589f},{.254f,.219f,.595f},{.193f,.221f,.572f},{.087f,.183f,.557f},u);
        const V3 b=bezier({.262f,.199f,.478f},{.243f,.219f,.447f},{.218f,.215f,.501f},{.090f,.184f,.549f},u);
        return lerp(a,b,v)+.025f*v*(1-v)*out;
    };
    mould(g,paint,10,4,exit,-.015f*out,true);
    allen(g,exit(.30f,.57f),out,.008f);
    const V3 bar{.156f,.191f,.604f};
    g.tube({.044f,.169f,.583f},bar,.012f,black,9);
    g.tube(bar,{.431f,.197f,.605f},.012f,black,9);
    g.tube({.203f,.201f,.606f},{.351f,.201f,.607f},.004f,satin,6);
}

void trellis(Geo g) {
    const V3 pivot{-.10f,.150f,.410f},lug{-.133f,.151f,.542f},rear{-.146f,.146f,.665f};
    const V3 node{.129f,.177f,.663f},top{.189f,.171f,.838f},neck{.477f,.040f,.922f};
    const V3 mount{.287f,.157f,.695f};
    g.tube(pivot,lug,.016f,green,10,false);
    g.tube(lug,rear,.015f,green,10,false);
    g.tube(rear,top,.0155f,green,10,false);
    g.tube(top,neck,.0155f,green,10,false);
    g.tube(node,mount,.014f,green,10,false);
    g.tube(mount,neck,.014f,green,10,false);
    g.tube(node,top,.011f,green,9,false);
    g.tube(node,lerp(rear,top,.34f),.012f,green,9,false);
    g.tube(rear,{-.136f,.030f,.714f},.014f,green,9);
    g.tube(pivot,{-.075f,.121f,.298f},.016f,green,9);
    g.tube({-.075f,.121f,.298f},{.036f,.146f,.301f},.012f,green,9);
    for(V3 p:{pivot,lug,rear,node,mount}) {
        g.tube(p-.046f*out,p+.019f*out,.022f,green,12);
        g.tube(p+.019f*out,p+.021f*out,.015f,black,12);
        allen(g,p+.021f*out,out,.010f);
    }
    g.tube(pivot-.015f*out,pivot-.15f*out,.027f,cast,12);
    g.tube(top,top-.062f*out,.017f,green,9);
    g.tube({.301f,.116f,.788f},{.301f,0,.788f},.014f,green,8);
}

void radiator(Geo g) {
    // Bow the core around the four headers, with side tanks behind the shrouds.
    auto core=[](float u,float v) {
        return V3{.352f+.047f*v-.038f*u*u,.191f*u,.316f+.335f*v};
    };
    mould(g,black,9,4,core,-.030f*ahead);
    for(int i=1;i<22;++i) {
        const float v=i/22.f;
        skin(g,cast,6,1,[&](float u,float t){return core(u,v+.010f*t)+.0015f*ahead;});
    }
    for(float v:{0.f,1.f})
        sweep(g,cast,.013f,8,[&](float u){return core(u,v)-.012f*ahead;},Up,8);
    g.tube(core(1,0)-.018f*ahead,core(1,1)-.018f*ahead,.018f,cast,10);
    sweep(g,rubber(),.014f,8,[](float u){
        return bezier({.338f,.185f,.610f},{.284f,.196f,.654f},
                      {.283f,.181f,.573f},{.203f,.164f,.554f},u);
    });
}

void filler(Geo g) {
    Geo cap=g.local({.082f,0,1.012f},0,-.042f);
    cap.cone({0,0,-.008f},{0,0,.004f},.065f,.060f,black,26);
    cap.tube({0,0,.004f},{0,0,.006f},.057f,satin,26);
    cap.tube({0,0,.006f},{0,0,.008f},.043f,cast,22);
    cap.ellipsoid({0,0,.008f},{.031f,.019f,.005f},satin,12,5);
    for(int i=0;i<6;++i) {
        const V2 p=.050f*dir(i*Tau/6);
        cap.tube({p,.006f},{p,.007f},.003f,voidBlack,6);
    }
}

void caseCover(Geo g,V3 p,float sign,float r) {
    const V3 n=sign*out;
    g.cone(p-.054f*n,p,r*1.09f,r,black,22);
    g.cone(p,p+.011f*n,r*.97f,r*.87f,cast,22);
    g.cone(p+.011f*n,p+.018f*n,r*.80f,r*.69f,black,22);
    for(int i=0;i<8;++i) {
        const V2 d=dir(Tau*i/8+.14f);
        const V3 q=p+.95f*r*V3{d.x,0,d.y};
        g.tube(q-.015f*n,q+.009f*n,.008f,cast,8);
        allen(g,q+.009f*n,n,.005f);
    }
}

void powerUnit(Geo g) {
    // Inclined cylinder bank, split crankcase and deep sump.
    g.tube({.063f,-.149f,.423f},{.063f,.149f,.423f},.150f,cast,20);
    g.tube({-.012f,-.153f,.429f},{-.012f,.153f,.429f},.117f,black,18);
    g.ellipsoid({.062f,0,.300f},{.144f,.132f,.093f},cast,14,7);
    for(float side:{-1.f,1.f}) {
        const V3 n=side*out;
        for(int i=0;i<4;++i) {
            const V3 p{-.018f+.041f*i,.109f*side,.256f};
            g.tube(p,p+V3{.026f,.039f*side,.084f},.006f,satin,6);
        }
        g.tube({.136f,.144f*side,.403f},{.136f,.183f*side,.403f},.065f,black,16);
        g.cone({.136f,.183f*side,.403f},{.136f,.188f*side,.403f},.035f,.029f,cast,12);
        allen(g,{.136f,.188f*side,.403f},n,.011f);
    }
    caseCover(g,{-.015f,.192f,.451f},1,.096f);
    caseCover(g,{.059f,-.190f,.421f},-1,.087f);
    g.tube({.063f,.165f,.535f},{.063f,.209f,.535f},.019f,black,12);
    g.cone({.063f,.209f,.535f},{.063f,.214f,.535f},.016f,.014f,cast,8);
    for(int i=0;i<4;++i) {
        const float y=(i-1.5f)*.083f;
        g.cone({.115f,y,.465f},{.187f,y,.623f},.061f,.052f,cast,10);
        g.tube({.142f,y,.619f},{.094f,y,.714f},.031f,black,10);
        g.tube({.117f,y,.666f},{.112f,y,.676f},.033f,satin,10);
    }
    g.tube({.186f,-.170f,.582f},{.186f,.170f,.582f},.080f,black,14);
    g.tube({.177f,-.171f,.634f},{.177f,.171f,.634f},.045f,cast,12);
    g.tube({.464f,0,.986f},{.512f,0,.858f},.050f,black,16);

    // Centrifugal blower behind the bank. The left intake curves over the
    // gearbox into the compressor, with a short upfeed into the plenum.
    const V3 hub{-.060f,0,.603f};
    g.tube(hub-.129f*out,hub+.127f*out,.080f,satin,18);
    g.torus(hub-.118f*out,out,.064f,.023f,cast,20,7);
    g.cone(hub+.126f*out,hub+.162f*out,.071f,.048f,satin,18);
    g.tube(hub+.162f*out,hub+.170f*out,.041f,black,16);
    g.torus(hub+.170f*out,out,.032f,.004f,steel(0xab3933),16,5);
    allen(g,hub+.171f*out,out,.019f);
    g.tube(hub-.042f*out,{-.048f,-.042f,.726f},.048f,satin,14);
    g.ellipsoid({.057f,0,.730f},{.176f,.147f,.074f},satin,16,8);
    sweep(g,carbon,.051f,16,[](float u){
        return bezier({.614f,-.136f,.792f},{.400f,-.186f,.748f},
                      {.157f,-.196f,.568f},{-.021f,-.190f,.608f},u);
    },Up,12);
    sweep(g,carbon,.051f,7,[&](float u){
        return bezier({-.021f,-.190f,.608f},{-.062f,-.189f,.617f},
                      {-.060f,-.159f,.603f},hub-.102f*out,u);
    },Up,12);
    g.tube({.007f,-.191f,.603f},{-.011f,-.190f,.606f},.053f,steel(0x8e3437),14);
}

void exhaustSystem(Geo g,const Spec& s) {
    for(float side:{-1.f,1.f}) {
        const V3 pair{.093f,.057f*side,.164f};
        for(float lane:{.5f,1.5f}) {
            const float y=side*.083f*lane;
            const V3 port{.225f,y,.565f},knee{.284f-.019f*lane,y,.275f};
            const V3 join=pair+.044f*ahead+(.038f*side*(lane-1))*out;
            g.cone(port,port+.035f*ahead,.030f,.026f,cast,10);
            sweep(g,titanium,.021f,9,[&](float u) {
                return bezier(port,port+.104f*ahead,knee+.095f*Up,knee,u);
            },out,9);
            sweep(g,titanium,.021f,9,[&](float u) {
                return bezier(knee,knee-.108f*Up,join+.085f*ahead,join,u);
            },out,9);
            g.cone(join,pair,.021f,.027f,titanium,9,false);
        }
        g.tube(pair+.018f*ahead,pair+.008f*ahead,.030f,steel(0x89756b),12);
        const V3 end{-.085f,.031f*side,.175f};
        sweep(g,titanium,.028f,7,[&](float u) {
            return bezier(pair,pair-.065f*ahead,end+.055f*ahead,end,u);
        },out,10);
        g.cone(end,{-.148f,.048f,.185f},.028f,.033f,titanium,10,false);
    }
    const V3 inlet{-.300f,.201f,.267f},lip=s.tailpipe;
    sweep(g,bright,.034f,10,[&](float u) {
        return bezier({-.148f,.048f,.185f},{-.214f,.078f,.187f},
                      {-.227f,.185f,.228f},inlet,u);
    },Up,12);
    const V3 axis=unit(lip-inlet),a=unit(cross(Up,axis)),b=cross(axis,a);
    const float r=s.outlet;
    // Thin, slash-cut megaphone. Recess the dark bore behind its rolled titanium lip.
    auto rim=[&](float u,float v,float radius) {
        const V2 d=dir(Tau*u);
        return lerp(inlet,lip,v)+radius*(d.x*a+d.y*b)-.018f*d.y*v*axis;
    };
    skin(g,bright,24,7,[&](float u,float v){
        return rim(u,v,section(v,{{0,.034f},{.16f,.040f},{.80f,.053f},{1,r+.005f}}));
    });
    skin(g,titanium,24,2,[&](float u,float v){return rim(u,1,r+.005f*(1-v));});
    skin(g,black,24,2,[&](float u,float v){return rim(u,1-.23f*v,r-.007f*v);});
    g.tube(lip-.065f*axis,lip-.058f*axis,r-.005f,voidBlack,22);
    for(float t:{.085f,.138f,.796f}) {
        const V3 p=lerp(inlet,lip,t);
        g.tube(p-.004f*axis,p+.004f*axis,t>.5f?.055f:.042f,t>.5f?satin:steel(0x907c77),16,false);
    }
    const V3 mount=lerp(inlet,lip,.38f)+.038f*Up;
    g.tube(mount,{-.242f,.211f,.426f},.010f,cast,8);
    g.tube({-.242f,.211f,.426f},{-.110f,.150f,.474f},.012f,cast,9);
    allen(g,{-.242f,.220f,.426f},out,.008f);
}

} // namespace

void h2R(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    Mesh half;
    Geo side{half};
    tankAndSeat(side,paint);
    tail(side,paint,s);
    mask(side,paint);
    fairings(side,paint);
    trellis(side);
    radiator(side);
    mirrorBody(g,half);
    filler(g);
    powerUnit(g);
    exhaustSystem(g,s);
}

void h2RLamps(Geo g,Mat brake,bool) {
    for(float sign:{-1.f,1.f}) {
        for(int i=0;i<6;++i) {
            auto cell=[&](float u,float v) {
                V3 p=stopFace((i+.055f+.89f*u)/6,.115f+.77f*v);
                p.y*=sign;
                return p;
            };
            if(sign>0) g.quad(cell(0,0),cell(0,1),cell(1,1),cell(1,0),brake);
            else g.quad(cell(1,0),cell(1,1),cell(0,1),cell(0,0),brake);
        }
    }
}

} // namespace night

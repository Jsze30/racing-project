#include "NSPanels.h"

namespace night {
namespace {
constexpr V3 ahead{1,0,0}, out{0,1,0};
constexpr Mat pearl=lacquer(0xf3f6fb), ice=lacquer(0xc3cfd9);
constexpr Mat black{0x101319,.40f,.12f}, carbon{0x24272f,.39f,.32f};
constexpr Mat billet=steel(0xbcc3c9,.29f), graphite=steel(0x40464e,.39f);
constexpr Mat hide=rubber(0x222329), smoked=glass(0x131922,.32f);

void socket(Geo g,V3 p,V3 axis,float r) {
    g.tube(p-axis*.003f,p+axis*.002f,r,billet,8);
    g.tube(p+axis*.002f,p+axis*.003f,.53f*r,black,6);
}

// A half-section runs from the crown around the shoulder to the keel.
V3 sectionPoint(float x,float v,float top,float bottom,float width,float fullness) {
    const V2 d=v==1 ? V2{-1,0} : dir(Pi*v);
    return {x,width*d.y*(1+fullness*d.x*d.x),
            lerp(bottom,top,.5f+.5f*d.x*(1+fullness*d.y*d.y))};
}

template<class Shape>
void ends(Geo g,Mat m,int steps,Shape shape) {
    for(float u:{0.f,1.f}) {
        const V3 center=(shape(u,0)+shape(u,1))*.5f;
        for(int i=0;i<steps;++i) {
            const V3 a=shape(u,float(i)/steps),b=shape(u,float(i+1)/steps);
            if(u==0) g.tri(center,a,b,m);
            else g.tri(center,b,a,m);
        }
    }
}

void driveUnit(Geo g) {
    // The chain wraps the left side of the coaxial pivot. The exposed end
    // bell and its stepped bearing carrier are on the opposite side.
    Geo motor=g.local(V3{-.10f,0,.41f});
    motor.tube(-.093f*out,.120f*out,.128f,graphite,28);
    motor.tube(-.096f*out,-.077f*out,.135f,carbon,28);
    for(int i=0;i<5;++i) {
        const float y=.019f*i-.062f;
        motor.tube(y*out,(y+.007f)*out,.134f,black,24,false);
    }
    constexpr V2 bell[]={{.072f,.168f},{.097f,.163f},{.116f,.147f},{.126f,.131f},{.128f,.114f}};
    constexpr V2 rim[]={{.045f,.183f},{.065f,.183f},{.071f,.178f},{.073f,.169f},{.096f,.164f},{.098f,.158f}};
    lathe(motor,bell,28,carbon);
    lathe(motor,rim,28,billet,.1f);
    motor.tube(.161f*out,.181f*out,.046f,graphite,24);
    motor.cone(.181f*out,.186f*out,.039f,.034f,billet,24);
    motor.tube(.186f*out,.187f*out,.023f,graphite,18);
    motor.tube(.187f*out,.190f*out,.014f,Bright,8);
    for(int i=0;i<8;++i) {
        const V2 d=dir(Tau*i/8+.16f);
        const V3 radial{d.x,0,d.y};
        motor.beam(.071f*radial+.173f*out,.099f*radial+.159f*out,.010f,.008f,graphite);
        socket(motor,.058f*radial+.183f*out,out,.006f);
    }
    motor.cone(-.154f*out,-.166f*out,.079f,.067f,carbon,20);
    motor.tube(-.166f*out,-.169f*out,.048f,black,20);
    for(float angle:{-.93f,.25f,1.43f}) {
        const V2 d=.059f*dir(angle);
        socket(motor,{d.x,-.166f,d.y},-out,.005f);
    }
    // Insulated phase leads arch forward from the top of the case.
    for(int i=0;i<3;++i) {
        const float y=.054f+.023f*i;
        const V3 start{-.116f,y,.531f},end{.047f,y,.617f};
        motor.tube({-.016f,y,.110f},{-.016f,y,.143f},.011f,graphite,8);
        V3 a=start;
        for(int j=1;j<=6;++j) {
            const V3 b=bezier(start,{-.121f,y,.606f},{-.057f,y,.618f},end,j/6.f);
            g.tube(a,b,.008f,Mat{0xd96322,.38f},6,false);
            a=b;
        }
    }
}

void chassis(Geo g) {
    // Stressed battery enclosure visible through the side ducts.
    const auto pack=[](float u,float v) {
        const float x=lerp(.014f,.374f,u);
        const float h=section(x,{{.014f,.593f},{.089f,.675f},{.304f,.778f},{.374f,.674f}});
        return sectionPoint(x,v,h,.199f,.137f+.010f*std::sin(Pi*u),.49f);
    };
    skin(g,graphite,10,10,pack);
    ends(g,black,10,pack);

    const V3 pivot{-.10f,.131f,.410f},heel{-.041f,.145f,.590f},neck{.485f,.040f,.887f};
    g.beam(pivot,heel,.041f,.079f,graphite);
    g.beam(heel,neck,.056f,.079f,billet);
    g.beam(heel+.011f*out,neck+.019f*out,.037f,.044f,ice);
    g.beam(heel,{-.142f,.064f,.689f},.036f,.046f,graphite);
    g.beam({-.142f,.064f,.689f},{-.135f,.020f,.698f},.029f,.044f,billet);
    for(float f:{.04f,.50f,.90f}) socket(g,lerp(heel,neck,f)+.033f*out,out,.009f);

    const V3 end{-.585f,.090f,.847f},base{-.145f,.094f,.603f};
    g.tube(base,end,.014f,graphite,9);
    g.tube(base,{-.047f,.121f,.595f},.022f,graphite,9);
    for(int i=0;i<4;++i) {
        const float t=i*.20f;
        const V3 brace{-.184f-.42f*t,.097f,.758f+.078f*t};
        g.tube(lerp(base,end,t),brace,.007f,graphite,6,false);
        g.tube(brace,lerp(base,end,t+.20f),.007f,graphite,6,false);
    }

    const auto core=[](float u,float v) {
        return V3{.368f+.078f*v*v-.024f*u*u,(.142f+.027f*v)*u,.327f+.345f*v};
    };
    skin(g,black,8,5,core);
    for(int i=0;i<22;++i)
        skin(g,graphite,6,1,[&](float u,float v){return core(u,(i+.36f*v)/22)+.003f*ahead;});
    for(float v:{0.f,1.f})
        g.tube(core(0,v),core(1,v),.014f,billet,8);
    for(int i=0;i<6;++i)
        g.tube(core(1,i/6.f),core(1,(i+1)/6.f),.012f,graphite,8,false);
    g.tube(core(1,1),{.291f,.119f,.765f},.014f,black,8);
    g.tube(core(1,0),{.018f,.106f,.339f},.014f,black,8);
}

void tank(Geo g,Mat paint) {
    const auto cover=[](float u,float v) {
        const float x=lerp(-.190f,.418f,u);
        const float crown=section(x,{{-.19f,.806f},{-.152f,.896f},{-.085f,.967f},{.048f,1.004f},
                                     {.156f,.993f},{.31f,.927f},{.418f,.861f}});
        const float keel=section(x,{{-.19f,.763f},{.025f,.594f},{.309f,.771f},{.418f,.840f}});
        const float width=section(x,{{-.19f,.095f},{-.095f,.140f},{.097f,.184f},{.235f,.197f},{.418f,.068f}});
        V3 p=sectionPoint(x,v,crown,keel,width,.24f);
        p.y-=.031f*smooth(.21f,-.05f,x)*smooth(.33f,.61f,v)*smooth(.98f,.67f,v);
        return p;
    };
    const auto divide=[](float u) {
        return section(u,{{0,.60f},{.14f,.37f},{.38f,.318f},{.53f,.358f},{.73f,.665f},{1,.78f}});
    };
    skin(g,paint,25,7,[&](float u,float v){return cover(u,divide(u)*v);});
    skin(g,pearl,25,8,[&](float u,float v){return cover(u,lerp(divide(u),1.f,v));});
    ends(g,carbon,16,cover);
    skin(g,ice,16,4,[&](float u,float v) {
        const float t=.22f+.66f*u;
        return cover(t,(.074f+.022f*std::sin(Pi*u))*v)+.002f*Up;
    });
    skin(g,smoked,12,4,[&](float u,float v) {
        const float t=.57f+.338f*u;
        return cover(t,.374f+.272f*u+(.238f-.229f*u)*v)+.003f*out;
    });
    socket(g,cover(.686f,.519f)+.004f*out,out,.010f);
}

V3 lens(float u,float v) {
    return {-.852f+.026f*u*u+.009f*(1-v),.098f*u,
            .950f+.008f*u*u+(.027f-.015f*u*u)*(2*v-1)};
}

void tail(Geo g,Mat paint,const Spec& s) {
    const auto tray=[](float u,float v) {
        const float x=lerp(-.816f,.088f,u);
        const float crown=section(x,{{-.816f,.985f},{-.711f,1.007f},{-.604f,.993f},{-.485f,.888f},
                                     {-.393f,.833f},{-.236f,.799f},{-.128f,.814f},{.088f,.727f}});
        const float keel=section(x,{{-.816f,.918f},{-.652f,.858f},{-.543f,.847f},{-.448f,.792f},
                                    {-.231f,.742f},{-.073f,.613f},{.019f,.589f},{.088f,.644f}});
        const float width=section(x,{{-.816f,.105f},{-.714f,.146f},{-.566f,.142f},{-.394f,.139f},
                                     {-.215f,.114f},{-.073f,.135f},{.088f,.159f}});
        return sectionPoint(x,v,crown,keel,width,.34f);
    };
    constexpr float join=12.f/33;
    const auto stripe=[](float u) {return .397f-.36f*smooth(.184f,join,u);};
    skin(g,paint,12,4,[&](float u,float v){return tray(join*u,stripe(join*u)*v);});
    skin(g,pearl,21,2,[&](float u,float v){return tray(lerp(join,1.f,u),.037f*v);});
    skin(g,pearl,33,7,[&](float u,float v){return tray(u,lerp(stripe(u),.774f,v));});
    skin(g,carbon,33,4,[&](float u,float v){return tray(u,lerp(.774f,1.f,v));});
    ends(g,black,14,tray);

    const float seatX=-.19f*s.wheelbase;
    const auto seat=[&](float u,float v) {
        const float x=u<2.f/3 ? lerp(-.523f,seatX,1.5f*u) : lerp(seatX,-.142f,3*u-2);
        const float z=s.seatHeight+section(x,{{-.523f,.112f},{-.448f,.060f},{-.366f,.025f},
                                               {seatX,0},{-.201f,.008f},{-.142f,.023f}});
        const float width=section(x,{{-.523f,.098f},{-.440f,.146f},{seatX,.138f},{-.142f,.088f}});
        return sectionPoint(x,v,z,z-.039f,width,.41f);
    };
    skin(g,hide,18,12,seat);
    ends(g,hide,12,seat);
    skin(g,Mat{0x5c5a58,.59f},18,1,[&](float u,float v){return seat(u,.314f+.024f*v)+.001f*Up;});
    const auto pad=[](float u,float v) {
        const float x=lerp(-.758f,-.484f,u);
        const float top=section(u,{{0,1.001f},{.50f,1.037f},{.86f,1.035f},{1,1.004f}});
        const float low=section(u,{{0,.985f},{.50f,.976f},{.88f,.921f},{1,.940f}});
        return sectionPoint(x,v,top,low,.068f+.052f*std::sin(2.55f*u),.34f);
    };
    skin(g,hide,12,12,pad);
    ends(g,hide,12,pad);
    skin(g,carbon,12,1,[&](float u,float v){return pad(u,.608f+.048f*v)+.001f*out;});

    // Outboard points of the cowl overhang the swept clear tail lens.
    skin(g,smoked,14,4,lens,true);
    skin(g,paint,14,4,[&](float u,float v){
        return lerp(lens(u,1),tray(0,.30f*u),v)+.009f*std::sin(Pi*v)*Up;
    },true);
    skin(g,carbon,14,3,[&](float u,float v){return lerp(lens(u,0),tray(0,1-.30f*u),v);});
    skin(g,pearl,8,3,[&](float u,float v){return lerp(lens(1,u),tray(0,.70f-.40f*u),v);});
    skin(g,Bright,14,1,[](float u,float v){return lens(u,.91f+.060f*v)-.001f*ahead;},true);
    const V3 base{-.697f,.055f,.875f},lug=s.plate+V3{.024f,.051f,.027f};
    g.beam(base,lug,.020f,.022f,graphite);
    g.beam(lug,s.plate+V3{.019f,.056f,-.030f},.018f,.015f,black);
    g.beam({-.749f,.042f,.904f},lerp(base,lug,.68f),.012f,.014f,black);
    const V3 flasher{-.869f,.144f,.824f};
    g.tube(lerp(base,lug,.74f),flasher,.009f,graphite,8);
    g.ellipsoid(flasher,{.018f,.042f,.014f},black,12,6);
    g.ellipsoid(flasher-.009f*ahead,{.012f,.036f,.011f},glass(0xf5a245,.30f),12,5);
}

constexpr V3 shoulder{.412f,.209f,.817f}, corner{.675f,.213f,.726f}, chin{.747f,.177f,.650f};

V3 cheek(float t) {
    return bezier(corner,{.547f,.246f,.691f},{.501f,.231f,.751f},shoulder,t);
}

void fairing(Geo g,Mat paint) {
    // Four returns form the duct. The forward edge rolls far enough out
    // to reveal the white battery shroud when seen from behind the bike.
    constexpr V3 a{.036f,.172f,.558f},b{.204f,.200f,.470f};
    constexpr V3 c{.432f,.253f,.579f},d{.294f,.215f,.702f};
    constexpr V3 toe{.402f,.183f,.303f};
    const auto sill=[&](float t){return bezier(a,{.095f,.181f,.530f},{.169f,.198f,.469f},b,t);};
    const auto lower=[&](float t){return bezier(b,{.251f,.212f,.469f},{.426f,.248f,.533f},c,t);};
    const auto upper=[&](float t){return bezier(c,{.454f,.259f,.642f},{.397f,.246f,.667f},d,t);};
    const auto spine=[&](float t){return bezier(d,{.235f,.198f,.670f},{.117f,.177f,.605f},a,t);};
    const auto wheel=[&](float t){return bezier(toe,{.468f,.213f,.399f},{.559f,.224f,.575f},chin,t);};
    const auto lip=[](V3 p){return V3{p.x-.031f,.148f,.613f+.83f*(p.z-.613f)};};
    const auto returns=[&](auto curve) {
        skin(g,carbon,12,3,[&](float u,float v) {
            const V3 p=curve(u);
            return lerp(p,lip(p),v)+.011f*std::sin(Pi*v)*out;
        },true);
    };
    returns(sill);
    returns(lower);
    returns(upper);
    returns(spine);
    skin(g,ice,12,12,[&](float u,float v){
        const V3 sides=lerp(spine(1-v)-lerp(a,d,v),lower(v)-lerp(b,c,v),u);
        return lip(lerp(sill(u),upper(1-u),v)+sides)+.016f*std::sin(Pi*u)*std::sin(Pi*v)*out;
    },true);

    const auto chine=[&](float t){return bezier(a,{.133f,.187f,.479f},{.306f,.193f,.332f},toe,t);};
    skin(g,paint,12,7,[&](float u,float v){
        return lerp(sill(u),chine(u),v)+.010f*std::sin(Pi*u)*std::sin(Pi*v)*out;
    });
    skin(g,paint,12,7,[&](float u,float v){
        return lerp(lower(u),wheel(u),v)+.026f*std::sin(Pi*u)*std::sin(Pi*v)*out;
    });
    skin(g,carbon,12,2,[&](float u,float v){
        const V3 p=wheel(u);
        return lerp(p,V3{p.x-.039f,.137f,p.z+.012f},v);
    });
    const auto blade=[&](float u,float v) {
        const V3 edge=bezier(chin,{.704f,.202f,.683f},{.502f,.235f,.693f},shoulder,u);
        return lerp(upper(u),edge,v)+.014f*std::sin(Pi*u)*std::sin(Pi*v)*out;
    };
    skin(g,paint,12,6,blade);
    skin(g,pearl,12,3,[&](float u,float v){
        const float t=.089f+.669f*u;
        return blade(t,lerp(.40f-.32f*u,.42f+.32f*u,v))+.002f*out;
    });
    skin(g,paint,12,4,[&](float u,float v){
        return lerp(blade(u,1),cheek(u),v)+.013f*(1-u)*std::sin(Pi*v)*out;
    });
    skin(g,ice,12,3,[&](float u,float v){
        return lerp(spine(u),lerp(shoulder,a,u),v);
    });
    skin(g,graphite,12,2,[&](float u,float v){
        return lerp(lerp(shoulder,a,u),V3{.385f-.374f*u,.124f,.836f-.260f*u},v);
    });
    socket(g,shoulder,out,.006f);
    socket(g,chine(.30f),out,.005f);

    // Black lower fairing rolls under the pack and sweeps back below
    // the motor, leaving the full diameter of the machined cover clear.
    const auto rail=[](float t){
        return bezier({-.354f,.106f,.239f},{-.203f,.158f,.291f},{.063f,.178f,.305f},{.344f,.176f,.233f},t);
    };
    const auto rear=[](float t){
        return bezier({-.355f,.109f,.135f},{-.308f,.148f,.170f},{.203f,.167f,.193f},{.344f,.176f,.233f},t);
    };
    skin(g,carbon,18,4,[&](float u,float v){return lerp(rail(u),rear(u),v)+.012f*std::sin(Pi*v)*(1-u)*out;});
    skin(g,black,12,3,[&](float u,float v){
        const V3 p=rail(.6f*u);
        return lerp(p,V3{p.x,0,p.z-.025f},v);
    },true);
    for(float t:{.23f,.55f,.78f}) socket(g,lerp(rail(t),rear(t),.19f)+.005f*out,out,.005f);
    const auto cutoff=[&](float t){
        return bezier(a,{.058f,.174f,.434f},{.021f,.154f,.335f},rail(.6f),t);
    };
    skin(g,black,12,8,[&](float u,float v){
        const V3 edge=cutoff(v)-lerp(a,rail(.6f),v);
        return lerp(chine(u),rail(.6f+.4f*u),v)+(1-u)*edge;
    });
    const auto floor=[](float t){
        const float x=lerp(-.355f,.410f,t);
        return V3{x,.092f+.042f*std::sin(Pi*t),section(t,{{0,.112f},{.28f,.108f},{.76f,.118f},{1,.146f}})};
    };
    skin(g,ice,18,4,[&](float u,float v){return lerp(rear(u),floor(u),v)+.012f*std::sin(Pi*v)*out;});
    skin(g,carbon,18,4,[&](float u,float v){
        const V3 p=floor(u);
        return V3{p.x,p.y*(1-v),p.z-.012f*v*(2-v)};
    });
    skin(g,pearl,8,4,[&](float u,float v){
        return lerp(lerp(rail(1),toe,u),lerp(floor(1),toe,u),v)+.013f*std::sin(Pi*v)*(1-u)*out;
    });
    skin(g,black,6,2,[&](float u,float v){
        const V3 p=lerp(floor(1),toe,u);
        return lerp(p,V3{.368f,0,.134f+.193f*u},v);
    });
    skin(g,carbon,6,2,[&](float u,float v){
        const V3 p=lerp(floor(0),rail(0),u);
        return lerp(p,V3{-.34f,0,p.z},v);
    },true);
}

V3 ledge(float u) {
    return {.862f-.187f*u*u,.213f*u,.667f+.059f*u*u};
}

V3 lampsill(float u) {
    return {.868f-.186f*u*u,.213f*u,.692f+.013f*u+.088f*u*u*u};
}

V3 brow(float u) {
    return {.861f-.192f*u*u,.213f*u,.703f+.148f*u-.036f*u*u};
}

V3 screenFoot(float u) {
    const float q=u*u;
    return {.708f-.075f*q-.096f*q*q*q,.174f*u,1.008f+.020f*q};
}

V3 bubble(float u,float v) {
    const float q=u*u;
    const V3 rear{.434f-.020f*q,.159f*u,1.180f-.012f*q-.065f*q*q*q};
    return lerp(screenFoot(u),rear,v)+std::sin(Pi*v)*V3{.038f*(1-q*q),.008f*u,.047f*(1-q*q*q)};
}

void projectors(Geo g) {
    const auto lensFace=[](float u,float v){
        return lerp(lampsill(u),brow(u),v)+.002f*std::sin(Pi*v)*ahead;
    };
    skin(g,smoked,20,4,lensFace);
    skin(g,graphite,20,1,[&](float u,float v){return lensFace(u,.923f+.068f*v)+.001f*ahead;});
    for(float u:{.265f,.452f,.632f,.799f}) {
        const V3 p=lensFace(u,.5f);
        const V3 n=unit(V3{1,1.3f*u,.15f});
        const float r=u<.3f?.018f:u>.7f?.017f:.020f;
        g.cone(p-.009f*n,p+.007f*n,r*1.08f,r,graphite,14,false);
        g.cone(p+.007f*n,p+.008f*n,r,r*.86f,Bright,14,false);
        g.cone(p+.008f*n,p+.009f*n,r*.86f,r*.68f,glass(0x6b93ae),14,false);
        g.cone(p+.009f*n,p+.011f*n,r*.68f,r*.54f,lit(0xe7f6ff,4.5f),14);
        const V3 axis=cross(Up,n);
        g.tube(p+.011f*n-.49f*r*axis,p+.011f*n+.49f*r*axis,.0015f,billet,6);
    }
}

void nose(Geo g,Mat paint) {
    const auto under=[](float u){return lerp(V3{.705f,0,.675f},chin,u);};
    skin(g,carbon,16,4,[&](float u,float v){return lerp(under(u),ledge(u),v);});
    skin(g,paint,20,3,[](float u,float v) {
        return lerp(ledge(u),lampsill(u),v)+.007f*std::sin(Pi*v)*ahead;
    });
    projectors(g);
    // The black V widens from the nose between the projector banks into
    // the smoked base of the bubble. White shoulders continue to the ears.
    const auto hood=[](float u,float v) {
        return bezier(brow(u),brow(u)+V3{-.013f,.007f*u,.099f},
                      screenFoot(u)+V3{.093f,.009f*u,-.061f},screenFoot(u),v);
    };
    const auto split=[](float v){return .056f+.705f*v+.073f*std::sin(Pi*v);};
    skin(g,smoked,14,14,[&](float u,float v){return hood(u*split(v),v);});
    skin(g,pearl,12,14,[&](float u,float v){return hood(lerp(split(v),1.f,u),v);});
    skin(g,black,15,9,[&](float u,float v){return hood(u,v)-.006f*ahead;},true);
    const auto seam=[](float t) {
        return bezier(corner,{.581f,.207f,.801f},{.589f,.179f,.900f},screenFoot(1),t);
    };
    skin(g,paint,20,6,[&](float u,float v){
        const V3 outer=u<.15f?lerp(ledge(1),lampsill(1),u/.15f):
                       u<.30f?lerp(lampsill(1),brow(1),(u-.15f)/.15f):hood(1,(u-.30f)/.70f);
        return lerp(outer,seam(u),v)+.007f*std::sin(Pi*v)*out;
    },true);
    const auto scallop=[](float t) {
        return bezier(shoulder,{.572f,.207f,.742f},{.555f,.177f,.915f},screenFoot(1),t);
    };
    skin(g,paint,20,12,[&](float u,float v){
        return lerp(seam(u),scallop(u),v)+(cheek(v)-lerp(corner,shoulder,v))*(1-u);
    },true);
    skin(g,graphite,20,2,[&](float u,float v){return scallop(u)-v*.022f*out;},true);
    skin(g,black,12,2,[](float u,float v){return cheek(u)-v*.036f*out;});
    skin(g,black,12,2,[](float u,float v){return lerp(ledge(u),brow(u),v)-.017f*ahead;},true);

    skin(g,clear(46),16,10,bubble);
    skin(g,smoked,2,10,[](float u,float v){return bubble(.948f+.052f*u,v)+.001f*Up;});
    skin(g,paint,10,3,[](float u,float v){
        return bubble(1,u)+v*V3{-.015f,.014f,-.040f+.029f*u};
    });
    skin(g,glass(0x71818c),16,1,[](float u,float v){
        return bubble(u,1)+v*V3{.003f,0,-.003f};
    },true);
    for(float t:{.08f,.48f,.87f}) socket(g,bubble(1,t),out,.005f);
}

void mirror(Geo g) {
    const V3 root{.610f,.210f,.912f},joint{.562f,.307f,1.015f};
    g.ellipsoid(root,{.038f,.018f,.023f},carbon,12,6);
    g.cone(root,joint,.017f,.010f,graphite,10);
    g.cone(joint,{.545f,.344f,1.031f},.012f,.019f,black,9);
    Geo pod=g.local({.545f,.368f,1.043f},-.22f,.07f,.10f);
    const auto shell=[](float u,float r,float x){
        const V2 d=dir(Tau*u);
        return V3{x,.069f*r*d.x*(1+.26f*d.y*d.y),
                  r*(.035f*d.y*(1+.32f*d.x*d.x)+.010f*d.x)};
    };
    const auto band=[&](float x0,float x1,float r0,float r1,Mat m){
        skin(pod,m,16,2,[&](float u,float v){return shell(u,lerp(r0,r1,v),lerp(x0,x1,v));});
    };
    band(-.022f,-.025f,.84f,.96f,black);
    band(-.025f,-.011f,.96f,1,carbon);
    band(-.011f,.020f,1,.81f,carbon);
    band(.020f,.038f,.81f,.34f,graphite);
    band(.038f,.040f,.34f,.01f,black);
    band(-.023f,-.022f,.01f,.84f,glass(0x92a9bd,.82f));
}

} // namespace

void lightning(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    driveUnit(g);
    const Frame stem=bikeHeadstock(s);
    g.tube(stem.point({0,0,-.200f}),stem.point({0,0,-.036f}),.048f,graphite,16);
    Mesh half;
    chassis({half});
    tank({half},paint);
    tail({half},paint,s);
    fairing({half},paint);
    nose({half},paint);
    mirror({half});
    mirrorBody(g,half);
}

void lightningLamps(Geo g,Mat brake,bool) {
    for(float side:{-1.f,1.f}) {
        for(int i=0;i<7;++i) {
            const auto cell=[&](float u,float v) {
                V3 p=lens((i+.07f+.86f*u)/7,.126f+.715f*v)-.002f*ahead;
                p.y*=side;
                return p;
            };
            const float a=side>0?0.f:1.f,b=1-a;
            g.quad(cell(a,0),cell(a,1),cell(b,1),cell(b,0),brake);
        }
    }
}

} // namespace night

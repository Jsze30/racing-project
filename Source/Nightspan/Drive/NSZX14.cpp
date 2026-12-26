#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 ahead{1,0,0}, out{0,1,0};
constexpr Mat pearl=lacquer(0x171B1F), seal=rubber(0x101216), vinyl=rubber(0x25252C);
constexpr Mat shadow{0x070A0E,.84f}, casting=steel(0x373B42,.43f), satin=steel(0x84888D,.36f);
constexpr Mat bright=steel(0xD2D6D9,.22f), pipe=steel(0x968577,.34f), smoke=glass(0x293540);
constexpr Mat amber=lit(0xFF992D,.78f), rim=glass(0xB2C3D0,.68f);

void screw(Geo g,V3 p,V3 axis,float r=.005f) {
    g.tube(p-.002f*axis,p+.002f*axis,r,satin,8);
    g.tube(p+.002f*axis,p+.003f*axis,r*.53f,shadow,6);
}

// Travel along a curve in the side elevation, retaining the transverse axis.
template<class F>
void sweep(Geo g,Mat m,float r,int n,F path,int sides=7) {
    skin(g,m,n,sides,[&](float t,float v) {
        const V3 axis=unit(path(sat(t+.001f))-path(sat(t-.001f)));
        const V3 up=unit(cross(axis,out));
        const V2 d=dir(Tau*v);
        return path(t)+r*(d.x*up+d.y*cross(up,axis));
    });
}

// A right half section, over the crown and down to the keel.
V3 bodySection(float x,float width,float low,float high,float v,float fullness) {
    const V2 d=dir(Pi*v);
    return {x,width*d.y*(1+fullness*d.x*d.x),lerp(low,high,.5f+.5f*d.x*(1+fullness*d.y*d.y))};
}

void tankAndSeat(Geo g,Mat paint,const Spec& s) {
    const auto tank=[](float x,float v) {
        const float w=section(x,{{-.121f,.043f},{-.062f,.117f},{.045f,.152f},{.202f,.191f},
            {.277f,.184f},{.388f,.124f},{.444f,.032f}});
        const float z=section(x,{{-.121f,.803f},{-.070f,.900f},{.041f,.988f},{.154f,1.022f},
            {.235f,1.027f},{.323f,1.012f},{.444f,.906f}});
        V3 p=bodySection(x,w,.679f+.117f*smooth(.18f,.444f,x),z,v,.31f);
        p.y-=.024f*smooth(.29f,.57f,v)*smooth(1.f,.67f,v)*smooth(.30f,.06f,x);
        return p;
    };
    skin(g,paint,26,10,[&](float u,float v){return tank(lerp(-.121f,.444f,u),v*.48f);});
    skin(g,pearl,26,6,[&](float u,float v){return tank(lerp(-.121f,.444f,u),.48f+.52f*v);});
    // Rolled seam between the tank and the black knee panels.
    sweep(g,seal,.0035f,20,[&](float t){return tank(lerp(-.110f,.420f,t),.48f);},5);
    const float hip=-.19f*s.wheelbase;
    const auto cushion=[&](float x,float v) {
        const float w=section(x,{{-.686f,.075f},{-.607f,.152f},{-.487f,.165f},{hip,.151f},
            {-.132f,.102f},{-.07f,.058f}});
        const float z=section(x,{{-.686f,.913f},{-.566f,.911f},{-.492f,.890f},{-.397f,.821f},
            {hip,s.seatHeight},{-.177f,.810f},{-.07f,.849f}});
        const float base=section(x,{{-.686f,.833f},{-.500f,.755f},{-.226f,.694f},{-.07f,.731f}});
        return bodySection(x,w,base,z,v,.425f);
    };
    const auto cover=[&](float u,float v){
        const float x=u<.65f?lerp(-.686f,hip,u/.65f):lerp(hip,-.07f,(u-.65f)/.35f);
        return cushion(x,v);
    };
    skin(g,vinyl,20,7,[&](float u,float v){return cover(u,.388f*v);});
    skin(g,rubber(0x17191D),20,6,[&](float u,float v){return cover(u,.388f+.612f*v);});
    sweep(g,rubber(0x49474B),.0024f,20,[&](float t){return cover(t,.388f);},5);
    skin(g,pearl,16,8,[](float u,float v) {
        const float x=lerp(-.593f,-.056f,u);
        return bodySection(x,section(u,{{0,.102f},{.37f,.149f},{.84f,.131f},{1,.116f}}),
                    .605f+.161f*(1-u)*(1-u),.750f+.073f*(1-u)*(1-u),v,.34f);
    });
}

V3 tailFace(float u,float v) {
    const float crest=section(u,{{0,.878f},{.085f,.883f},{.68f,.947f},{.76f,.950f},{1,.932f}});
    return {-1.081f+.033f*u*u+.019f*(1-v)*(1-v),u*(.083f+.043f*v),
            lerp(.835f+.003f*u*u,crest,v)};
}

void tail(Geo g,Mat paint,const Spec& s) {
    const auto cowl=[](float u,float v) {
        const float x=lerp(-1.061f,-.485f,u);
        const float width=section(u,{{0,.092f},{.16f,.162f},{.44f,.185f},{.74f,.171f},{1,.128f}});
        const float low=section(u,{{0,.891f},{.36f,.805f},{.78f,.722f},{1,.736f}});
        const float high=section(u,{{0,.958f},{.21f,.980f},{.49f,.977f},{.65f,.955f},{.74f,.895f},{1,.773f}});
        V3 p=bodySection(x,width,low,high,v,.35f);
        p.x-=.027f*(1-u)*(1-u)*std::cos(Pi*v);
        return p;
    };
    skin(g,paint,24,9,[&](float u,float v){return cowl(u,.48f*v);});
    skin(g,pearl,24,6,[&](float u,float v){return cowl(u,.48f+.52f*v);});
    skin(g,seal,12,1,[&](float u,float v){return lerp(cowl(0,u),V3{-1.059f,0,.921f},v*.995f);});
    skin(g,satin,18,1,[&](float u,float v) {
        return cowl(.063f+.87f*u,.481f+.036f*v*(1-u))+.0016f*out;
    });
    // The black undertray turns down behind the clear V and carries the plate.
    skin(g,seal,16,8,[](float u,float v) {
        const float x=lerp(-1.046f,-.459f,u);
        return bodySection(x,.102f+.053f*std::sin(Pi*u),.802f-.109f*u,.914f-.142f*u,v,.34f);
    });
    skin(g,casting,12,6,[](float u,float v){return tailFace(u,v);},true);
    for (float edge:{0.f,1.f}) {
        skin(g,seal,12,1,[=](float u,float v){
            return tailFace(u,edge)+v*V3{.057f,0,edge>.5f?-.007f:.01f};
        },edge>0);
        skin(g,rim,12,1,[=](float u,float v){
            return tailFace(u,lerp(edge,.5f,.095f*v))-.003f*ahead;
        },edge<.5f);
    }
    skin(g,smoke,6,1,[](float u,float v){return tailFace(1,u)+v*V3{.071f,.044f,-.012f};});
    const auto signal=[](float u,float v) {
        return V3{-1.013f+.164f*u-.018f*v,.116f+.061f*smooth(-.20f,.76f,u)+.004f*v,
                   .837f-.040f*u+(.013f+.055f*std::sin(Pi*u))*v};
    };
    skin(g,rim,10,4,signal,true);
    skin(g,amber,8,2,[&](float u,float v) {
        return signal(.11f+.72f*u,.31f+.35f*v)+V3{-.002f,.002f,0};
    },true);
    const V3 bracket=s.plate+V3{.021f,.073f,.032f};
    g.beam({-.932f,.072f,.820f},bracket,.030f,.039f,casting);
    g.beam(bracket,bracket-.058f*Up,.028f,.019f,seal);
    skin(g,seal,9,5,[&](float u,float v) {
        const float w=.065f+.047f*v;
        return V3{s.plate.x+.022f+.126f*v*v+.014f*u*u,w*u,.511f+.304f*v};
    },true);
    g.quad({-1.096f,0,.515f},{-1.096f,0,.536f},{-1.096f,.051f,.536f},{-1.096f,.051f,.515f},glass(0x8D1313));
}

void muffler(Geo g,const Spec& s) {
    const V3 tip=s.tailpipe;
    // A softly folded five-sided can with a sloping end casting and inset outlet.
    const auto ring=[&](float t,float a,float scale) {
        const V2 d=dir(Tau*a+.17f);
        const float k=scale*(1+.062f*std::cos(5*Tau*a));
        const float z=.093f*k*d.x-.012f*scale;
        return tip+V3{.035f+.592f*t+.388f*z,-.050f*t+.075f*k*d.y,-.248f*t+z};
    };
    skin(g,steel(0x37383D,.40f),11,20,[&](float t,float a) {
        return ring(t,a,section(t,{{0,1},{.19f,1.015f},{.79f,.912f},{.90f,.742f},{1,.387f}}));
    });
    skin(g,casting,2,20,[&](float u,float a){return ring(-.042f*u,a,1+.014f*std::sin(Pi*u));},true);
    skin(g,satin,20,1,[&](float a,float v){return ring(-.042f-.010f*v,a,1-.066f*v);});
    const V3 axis=unit(V3{-1,0,.388f}), upright=unit(cross(out,axis));
    const auto bore=[&](float a,float r){const V2 d=dir(Tau*a);return tip+r*(d.x*upright+d.y*out);};
    skin(g,steel(0x4F5258),20,2,[&](float a,float v) {
        return lerp(ring(-.052f,a,.934f),bore(a,.048f)-.004f*axis,v);
    });
    skin(g,seal,20,1,[&](float a,float v){return bore(a,.048f-.017f*v)-(.004f+.011f*v)*axis;});
    g.tube(tip-.027f*axis,tip,s.outlet+.002f,satin,18,false);
    g.torus(tip,axis,s.outlet,.0022f,bright,18,5);
    g.tube(tip-.024f*axis,tip-.010f*axis,s.outlet,shadow,18);
    for(float a:{.18f,.52f,.81f}) screw(g,ring(-.052f,a,.81f),axis,.006f);
    const V3 joint=ring(1,0,0);
    g.cone(joint-.011f*ahead,joint+V3{.089f,-.013f,-.037f},.038f,.031f,casting,12);
    g.beam({-.693f,.148f,.721f},{-.555f,.209f,.431f},.027f,.021f,casting);
    g.beam({-.469f,.125f,.690f},{-.555f,.209f,.431f},.023f,.020f,casting);
    screw(g,{-.555f,.222f,.443f},out,.011f);
}


// The nose wraps around the four projectors and sweeps back into the shoulders.
V3 mask(float y,float z) {
    const float t=y/.252f;
    return {.991f-.145f*t*t-.54f*(z-.770f),y,z};
}

V3 jaw(float t) {
    return mask(.252f*t,.742f-.011f*std::sin(Pi*t)+.030f*t*t*t*t);
}

V3 brow(float t) {
    return mask(.252f*t,.996f-.043f*t*t*t*t);
}

V3 eyeRim(float t,float v) {
    const float y=.014f+.222f*t;
    const float low=section(t,{{0,.811f},{.12f,.787f},{.26f,.770f},{.44f,.792f},
        {.553f,.831f},{.81f,.823f},{.94f,.843f},{1,.896f}});
    const float high=section(t,{{0,.821f},{.12f,.854f},{.42f,.887f},{.74f,.929f},
        {.936f,.962f},{1,.937f}});
    return mask(y,lerp(low,high,v));
}

void projectors(Geo g,Mat paint) {
    // The reflector wells have a painted return, chrome reveal and a smoked floor.
    for(float edge:{0.f,1.f}) {
        const auto surround=[&](float u,float v) {
            const V3 p=eyeRim(u,edge);
            return lerp(p,edge>0?brow(p.y/.252f):jaw(p.y/.252f),v);
        };
        skin(g,paint,24,4,surround,edge==0);
        skin(g,satin,24,1,[&](float u,float v){
            return eyeRim(u,edge)-.015f*v*ahead;
        },edge>0);
        skin(g,seal,24,1,[&](float u,float v){
            return surround(u,.034f*v)+.0015f*ahead;
        },edge==0);
        const float a=edge==0?0.f:.236f,b=edge==0?.014f:.252f;
        skin(g,paint,3,8,[&](float u,float v){
            const float t=lerp(a,b,u)/.252f;
            return lerp(jaw(t),brow(t),v);
        });
        skin(g,seal,5,1,[&](float u,float v){return eyeRim(edge,u)-.015f*v*ahead;},edge==0);
    }
    skin(g,smoke,24,4,[](float u,float v){return eyeRim(u,v)-.015f*ahead;});
    skin(g,seal,16,4,[](float u,float v){
        return eyeRim(u,v)-(.018f+.053f*std::sin(Pi*u)*std::sin(Pi*v))*ahead;
    },true);
    for(int i=0;i<2;++i) {
        const float y=i?.181f:.083f,z=i?.880f:.829f;
        const V3 center=mask(y,z);
        const auto optic=[&](float u,float r,float x) {
            const V2 d=dir(Tau*u);
            return mask(center.y+d.x*r,center.z+d.y*r)+x*ahead;
        };
        skin(g,bright,16,2,[&](float u,float v){
            return optic(u,.048f-.009f*v,-.014f+.018f*v);
        });
        skin(g,seal,16,1,[&](float u,float v){return optic(u,.039f-.005f*v,.004f-.005f*v);});
        skin(g,bright,16,1,[&](float u,float v){return optic(u,.034f-.004f*v,-.001f+.004f*v);});
        skin(g,i?lit(0xFFF9EE,5.f):lit(0xFFECCF,4.f),16,3,[&](float u,float v){
            return optic(u,.030f*(1-.995f*v),.003f+.014f*v*(2-v));
        });
    }
    // Ribbed position lamp in the upswept outer corner of each housing.
    auto marker=[](float u,float v) {
        const float t=.844f+.136f*u;
        return eyeRim(t,lerp(.814f-.324f*u,.932f,v));
    };
    skin(g,bright,6,2,[&](float u,float v){return marker(u,v)-.007f*ahead;});
    for(int i=0;i<3;++i)
        skin(g,lit(0xFFF7D9,2.2f),2,2,[&](float u,float v) {
            return marker(.054f+.308f*i+.264f*u,.09f+.81f*v)+.004f*std::sin(Pi*u)*ahead;
        });
}

V3 visor(float u,float v) {
    const float y=.151f*u;
    const V3 foot=brow(y/.252f);
    return lerp(foot,V3{.474f-.071f*u*u,.178f*u,1.170f-.087f*u*u*u*u},v)
        +.053f*v*(1-v)*Up;
}

V3 shoulderLine(float t) {
    return bezier(brow(1),{.669f,.253f,.998f},{.568f,.209f,1.057f},{.447f,.179f,1.009f},t);
}

void intakeAndScreen(Geo g,Mat paint) {
    const auto lip=[](float u,float v) {
        const float y=u*.108f;
        const float base=.844f+.101f*std::pow(u,1.28f);
        const float top=.947f+.017f*std::sin(2.21f*u)-.010f*std::pow(u,10.f);
        return mask(y,lerp(base,top,v))+.002f*ahead;
    };
    skin(g,shadow,12,5,lip);
    for(float edge:{0.f,1.f}) {
        skin(g,paint,12,2,[&](float u,float v) {
            return lip(u,edge)+v*V3{.009f,.002f,edge==0?-.004f:.005f}*(1-u*u);
        },edge==0);
        skin(g,pearl,12,1,[&](float u,float v) {
            return lip(u,edge)+.005f*ahead*(1-u*u)+v*V3{.004f,.002f,edge==0?-.004f:.005f}*(1-u*u);
        },edge==0);
    }
    for(int i=1;i<9;++i) {
        const float u=i*.10f;
        g.tube(lip(u,.06f),lip(u,.96f),.0014f,casting,5,false);
    }
    // Roll the lower lip back above the front mudguard.
    skin(g,seal,16,4,[](float u,float v){
        return lerp(jaw(u),V3{.703f,.219f*u,.749f-.028f*u},v)-.049f*v*(1-v)*Up;
    },true);
    skin(g,glass(0x1D2831),12,3,[](float u,float v){return visor(u,.24f*v);});
    skin(g,clear(34),12,6,[](float u,float v){return visor(u,.24f+.76f*v);});
    skin(g,rim,12,2,[](float u,float v){
        return visor(u,1)+V3{-.003f*v,0,-.003f*v*v};
    });
    sweep(g,seal,.0035f,10,[](float t){return visor(1,t);},6);
    for(float t:{.065f,.182f}) screw(g,visor(.92f,t),unit(V3{.42f,.38f,1}));
    skin(g,paint,12,6,[](float u,float v) {
        const V3 join=brow(lerp(.151f/.252f,1.f,u))-lerp(visor(1,0),brow(1),u);
        return lerp(visor(1,v),shoulderLine(v),u)+(1-v)*join+.044f*u*(1-u)*v*Up;
    });
    skin(g,seal,12,2,[](float u,float v) {
        return shoulderLine(u)+v*V3{.009f,-.033f,-.028f};
    },true);
    // Fold-away stems and swept triangular mirror shells.
    const V3 root=lerp(visor(1,.32f),shoulderLine(.32f),.48f);
    const V3 ball{.627f,.285f,1.089f};
    g.ellipsoid(root,{.035f,.029f,.023f},seal,10,5);
    g.cone(root,ball,.016f,.009f,casting,9);
    g.ellipsoid(ball,{.019f,.017f,.018f},seal,9,5);
    const auto mirror=[&](float a,float r) {
        const V2 d=dir(Tau*a);
        const float y=.073f*d.y*r;
        return V3{.596f+.35f*y,.316f+y,1.1f+.047f*d.x*r*(1+.33f*d.y*r)+.13f*y};
    };
    skin(g,pearl,16,4,[&](float u,float v) {
        return mirror(u,1-.994f*v*v)+ahead*(.072f*v)+out*(.016f*v);
    },true);
    skin(g,seal,16,1,[&](float u,float v){return mirror(u,1-.115f*v);});
    skin(g,glass(0x87929E,.82f),16,3,[&](float u,float v){
        return mirror(u,.885f-.884f*v)-.006f*v*(2-v)*ahead;
    });
}

// From the clutch cutaway to the lower edge of the headlight cowl.
V3 cheek(float u,float v) {
    const V3 back{section(v,{{0,.099f},{.3f,.005f},{.7f,-.063f},{1,-.091f}}),
                  .209f-.067f*v,.465f+.363f*v};
    const V3 front=bezier({.405f,.206f,.328f},{.463f,.225f,.511f},{.682f,.273f,.725f},jaw(1),v);
    V3 p=lerp(back,front,u);
    p.z+=.077f*smooth(.34f,1,v)*std::sin(Pi*u)*u;
    p.y+=(.020f+.058f*v)*std::sin(Pi*u);
    p.y-=.033f*smooth(.25f,.62f,u)*smooth(.72f,.50f,u)*std::sin(Pi*v);
    return p;
}

void gills(Geo g,Mat paint) {
    skin(g,pearl,12,16,[](float u,float v){return cheek(.60f+.40f*u,v);},true);
    skin(g,casting,16,2,[](float u,float v){
        return cheek(1,u)+v*V3{-.020f,-.029f,.009f};
    });
    // Four separate rolled fins stand clear of the recessed green scallops.
    for(int i=0;i<4;++i) {
        const float base=.25f*i;
        const auto flute=[&](float u,float v) {
            V3 p=cheek(u*.60f,base+.25f*v);
            p.y-=.020f*std::sin(Pi*v)*std::sin(Pi*u);
            return p;
        };
        skin(g,paint,9,5,[&](float u,float v){return flute(u*.67f,v);},true);
        skin(g,shadow,6,5,[&](float u,float v){return flute(.67f+.33f*u,v);},true);
        const auto rib=[&](float u,float v) {
            const float t=base+.178f;
            V3 p=cheek(.684f*u,t);
            const float fade=.2f+.8f*std::sin(Pi*u);
            p.y+=.039f*fade*(1-v*v)-.004f*v*v;
            p.z+=.014f*fade*v;
            return p;
        };
        skin(g,pearl,16,6,[&](float u,float v){return rib(u,2*v-1);},true);
        skin(g,seal,16,1,[&](float u,float v){return lerp(rib(u,-1),rib(u,1),v);});
        skin(g,steel(0x585B60),16,1,[&](float u,float v){
            return rib(u,.18f+.24f*v)+.0013f*out;
        },true);
        for(float end:{0.f,1.f}) skin(g,seal,5,1,[&](float u,float v){
            return rib(end,2*u-1)-.012f*v*out;
        },end==0);
    }
    skin(g,pearl,16,2,[](float u,float v){return cheek(0,u)-.025f*v*out;},true);
    for(float v:{.106f,.836f}) screw(g,cheek(.024f,v)+.002f*out,out);
    // Inset triangular front indicators and the narrow silver line on the return.
    const auto wink=[](float u,float v) {
        const float b=.778f-.144f*std::sin(Pi*u);
        return cheek(.732f+.219f*u,lerp(b,.792f-.009f*u,v))+.003f*out;
    };
    skin(g,rim,10,3,wink,true);
    skin(g,amber,7,2,[&](float u,float v){return wink(.21f+.5f*u,.28f+.43f*v)+.002f*out;},true);
    // Flared wings run up from the tank, then curl inward beside the instrument cluster.
    const auto lip=[](float u) {
        if (u<.55f) return bezier(cheek(0,1),{.104f,.193f,.868f},
            {.337f,.201f,.929f},shoulderLine(1),u/.55f);
        return shoulderLine((1-u)/.45f);
    };
    const auto wing=[&](float u,float v) {
        V3 p=lerp(cheek(u,1),lip(u),v);
        p.y+=.085f*v*(1-v)*std::sin(Pi*u);
        return p;
    };
    skin(g,pearl,24,4,[&](float u,float v){return wing(u,.33f*v);},true);
    skin(g,paint,24,6,[&](float u,float v){return wing(u,.33f+.67f*v);},true);
    skin(g,satin,24,1,[&](float u,float v){return wing(u,.302f+.025f*v)+.0015f*out;},true);
    skin(g,seal,14,2,[&](float u,float v){return lip(.55f*u)+v*V3{0,-.041f,-.019f};},true);
}

void belly(Geo g,Mat paint) {
    const auto flank=[](float u,float v) {
        const V3 rimPoint=cheek(u,0);
        V3 p=lerp(V3{-.180f+.617f*u,.129f+.028f*u,.144f+.014f*(1-u)},rimPoint,v);
        p.y+=.071f*v*(1-v);
        p.x+=.049f*(1-u)*v*(1-v);
        return p;
    };
    // A pierced teardrop in the lower cowl leaves the curved downpipes in sight.
    const auto hole=[](float u,float v) {
        const float t=(u-.58f)/.30f;
        const float low=section(t,{{0,.244f},{.32f,.182f},{.81f,.224f},{1,.315f}});
        const float high=section(t,{{0,.253f},{.43f,.501f},{.58f,.513f},{1,.332f}});
        return lerp(low,high,v);
    };
    for(float end:{0.f,1.f}) {
        const float at=end==0?.58f:.88f;
        skin(g,paint,end==0?14:4,8,[&](float u,float v){
            return flank(end==0?u*at:lerp(at,1.f,u),v);
        },true);
        skin(g,paint,12,5,[&](float u,float v) {
            const float t=.58f+.30f*u;
            return flank(t,lerp(hole(t,end),end,v));
        },end>0);
        skin(g,seal,12,2,[&](float u,float v){
            const float t=.58f+.30f*u;
            return flank(t,hole(t,end))-v*.028f*out;
        },end>0);
        skin(g,casting,8,2,[&](float u,float v){
            return flank(end,u)+v*V3{end==0?.009f:-.043f,-.041f,0};
        },end==0);
    }
    skin(g,paint,20,4,[&](float u,float v) {
        V3 p=flank(u,0);
        p.y*=v;
        p.z-=.019f*(1-v*v);
        return p;
    },true);
    sweep(g,seal,.004f,12,[](float t){return cheek(t,0);});
    for(float u:{.13f,.48f,.93f}) screw(g,flank(u,.157f),out);
}

void monocoque(Geo g) {
    const V3 pivot{-.10f,.156f,.41f};
    const V3 head{.504f,.059f,.876f};
    // Cast pivot plates sweep over the cylinder head into the steering neck.
    const auto arch=[&](float u,float v) {
        const V3 a=bezier(pivot+V3{.044f,0,-.078f},{-.030f,.171f,.623f},
            {.261f,.171f,.661f},head-.070f*Up,u);
        const V3 b=bezier(pivot+V3{-.074f,-.017f,-.039f},{-.161f,.153f,.810f},
            {.189f,.149f,.824f},head+.042f*Up,u);
        return lerp(a,b,v)+.025f*v*(1-v)*out;
    };
    skin(g,casting,16,4,arch,true);
    for(float edge:{0.f,1.f})
        skin(g,steel(0x4B5055),16,1,[&](float u,float v){return arch(u,edge)-v*.046f*out;},edge>0);
    g.tube(pivot-.156f*out,pivot+.019f*out,.043f,casting,14);
    g.tube(pivot+.019f*out,pivot+.026f*out,.031f,seal,12);
    screw(g,pivot+.027f*out,out,.019f);
    for(float u:{.19f,.38f,.66f}) screw(g,arch(u,.7f),out,.010f);
    const V3 root{-.135f,.084f,.685f};
    g.tube(root,root-.084f*out,.027f,casting,10);
    g.tube(root,arch(.28f,.67f),.028f,casting,9);
    const auto rail=[](float u,float v) {
        const V3 lower=bezier({-.875f,.096f,.789f},{-.55f,.148f,.746f},
            {-.302f,.161f,.593f},{-.119f,.157f,.512f},u);
        const V3 upper=bezier({-.875f,.096f,.839f},{-.59f,.145f,.801f},
            {-.263f,.154f,.683f},{-.119f,.143f,.652f},u);
        return lerp(lower,upper,v)+.041f*v*(1-v)*out;
    };
    skin(g,casting,12,4,rail,true);
    for(float v:{0.f,1.f})
        skin(g,seal,12,1,[&](float u,float t){return rail(u,v)-t*.034f*out;},v>0);
    for(float u:{.28f,.65f,.93f}) screw(g,rail(u,.5f),out,.008f);
    // Short ducts from the ram scoop to the hollow frame, outside the fork tubes.
    sweep(g,seal,.044f,10,[&](float u){
        return bezier({.895f,.058f,.894f},{.723f,.201f,.917f},{.517f,.191f,.822f},
            {.367f,.120f,.808f},u);
    },9);
}

void engine(Geo g) {
    // Two pairs of cylinders across the frame, inclined toward the curved radiator.
    const V3 axis=unit(V3{.37f,0,1});
    for(float y:{.046f,.138f}) {
        const V3 crank{.105f,y,.393f};
        g.tube(crank,crank+.240f*axis,.062f,casting,10);
        g.tube(crank+.223f*axis,crank+.236f*axis,.065f,satin,10,false);
        g.tube(crank+.256f*axis,{.099f,y,.743f},.032f,seal,8);
        const V3 port{.257f,y,.618f};
        g.tube(port-.054f*ahead,port,.032f,casting,10);
        g.tube(port,port+.009f*ahead,.028f,satin,10);
        sweep(g,pipe,.020f,14,[&](float t) {
            return bezier(port,{.370f,y,.555f},{.305f,y,.204f},{.153f,.81f*y,.191f},t);
        },8);
        sweep(g,pipe,.020f,8,[&](float t) {
            return bezier({.153f,.81f*y,.191f},{.090f,.81f*y,.184f},
                {-.041f,.88f*y,.182f},{-.138f,.09f,.196f},t);
        });
    }
    for(float x:{.152f,.237f}) {
        const V3 cam{x,0,.672f-.36f*(x-.152f)};
        g.tube(cam,cam+.195f*out,.046f,casting,10);
        g.tube(cam+.195f*out,cam+.199f*out,.031f,seal,10);
    }
    g.ellipsoid({.092f,.071f,.354f},{.188f,.133f,.143f},casting,12,6);
    g.ellipsoid({.050f,.047f,.259f},{.159f,.097f,.062f},seal,10,5);
    // Twin collectors empty into upswept link pipes behind the footrests.
    g.cone({-.101f,.085f,.191f},{-.236f,.124f,.214f},.046f,.032f,pipe,10);
    sweep(g,pipe,.031f,10,[](float t){
        return bezier({-.23f,.123f,.213f},{-.279f,.146f,.221f},
            {-.302f,.185f,.248f},{-.374f,.191f,.282f},t);
    },9);
    const auto radiator=[](float u,float v){
        return V3{.366f+.099f*v-.043f*u*u,.193f*u,.396f+.321f*v};
    };
    skin(g,shadow,10,3,radiator);
    for(int i=1;i<15;++i) {
        const float h=float(i)/15;
        skin(g,steel(0x646769),8,1,[&](float u,float v){
            return radiator(u,h+.011f*v)+.001f*ahead;
        });
    }
    for(float t:{0.f,1.f}) {
        skin(g,casting,8,1,[&](float u,float v){return radiator(u,t)+v*V3{-.046f,0,.006f};},t==0);
    }
    g.beam(radiator(.98f,0),radiator(.98f,1),.026f,.030f,casting);
    sweep(g,seal,.017f,7,[&](float t){
        return bezier(radiator(.95f,.93f),{.334f,.198f,.699f},{.287f,.214f,.618f},
            {.221f,.189f,.536f},t);
    });
}

void crankCover(Geo g,float side) {
    const bool clutch=side>0;
    const V3 normal=side*out;
    const V3 center=clutch?V3{.005f,.183f,.377f}:V3{.092f,-.174f,.384f};
    const float r=clutch?.112f:.093f;
    g.cone(center-.163f*normal,center,r+.015f,r,casting,18);
    g.cone(center,center+.015f*normal,r,r*.85f,steel(0x494B50),18);
    g.torus(center+.015f*normal,normal,r*.78f,.004f,seal,18,5);
    g.cone(center+.015f*normal,center+.022f*normal,.74f*r,.63f*r,casting,16);
    for(int i=0;i<8;++i) {
        const V2 d=dir(Tau*i/8);
        const V3 p=center+.94f*r*V3{d.x,0,d.y};
        g.tube(p-.008f*normal,p+.012f*normal,.010f,casting,8);
        screw(g,p+.012f*normal,normal,.006f);
    }
    if(clutch) {
        const V3 filler=center+V3{-.035f,0,.101f};
        g.tube(filler,filler+.018f*Up,.018f,seal,10);
    } else {
        screw(g,center+.022f*normal,normal,.017f);
    }
}

} // namespace

void zx14(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    Mesh half;
    tankAndSeat({half},paint,s);
    tail({half},paint,s);
    muffler({half},s);
    projectors({half},paint);
    intakeAndScreen({half},paint);
    gills({half},paint);
    belly({half},paint);
    monocoque({half});
    engine({half});
    mirrorBody(g,half);
    for(float side:{-1.f,1.f}) crankCover(g,side);
    const Frame stem=bikeHeadstock(s);
    g.tube(stem.point({0,0,-.172f}),stem.point({0,0,-.042f}),.068f,casting,16);
    const V3 cap{.203f,0,1.026f};
    g.tube(cap-.011f*Up,cap+.003f*Up,.058f,satin,24);
    g.tube(cap+.003f*Up,cap+.004f*Up,.043f,seal,20);
    g.tube(cap+.004f*Up,cap+.005f*Up,.039f,bright,20);
    g.beam(cap+V3{-.020f,0,.006f},cap+V3{.025f,0,.006f},.022f,.004f,casting);
    for(int i=0;i<6;++i) screw(g,cap+V3{dir(Tau*i/6)*.050f,.003f},Up,.0032f);
}

void zx14Lamps(Geo g,Mat brake,bool) {
    // Each half of the V has the same two banks of facets in all driving states.
    for(float side:{-1.f,1.f}) {
        for(int i=0;i<8;++i) for(int j=0;j<2;++j) {
            const auto cell=[&](float u,float v) {
                V3 p=tailFace((i+.052f+.896f*u)/8,.076f+.432f*(j+.92f*v));
                p.y*=side;
                return p-.005f*ahead;
            };
            if(side>0) g.quad(cell(0,0),cell(0,1),cell(1,1),cell(1,0),brake);
            else g.quad(cell(0,0),cell(1,0),cell(1,1),cell(0,1),brake);
        }
    }
}

} // namespace night

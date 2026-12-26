#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 fore{1,0,0},out{0,1,0};
constexpr Mat carbon{0x232830,.29f,.42f},edge{0x414855,.28f,.46f},satin{0x181c21,.48f,.28f};
constexpr Mat cavity{0x07090c,.72f},pad{0x26272d,.77f},seam{0x44454a,.67f};
constexpr Mat casting=steel(0x44494d,.43f),bolt=steel(0xb3bcc2,.28f),bronze=steel(0x867764,.42f);
constexpr Mat bands[]{lacquer(0x1596e5),lacquer(0x1a3176),lacquer(0xe52536)};

// The centreline runs along the part. Roll the section around its tangent.
template<class Curve>
void hose(Geo g,Mat finish,float r,int n,Curve p,V3 reference=out,int sides=6) {
    skin(g,finish,n,sides,[&](float u,float v) {
        const V3 axis=unit(p(sat(u+.003f))-p(sat(u-.003f)));
        const V3 a=unit(cross(axis,reference)),b=cross(axis,a);
        const V2 d=dir(Tau*v);
        return p(u)+r*(a*d.x+b*d.y);
    },true);
}

// Bottom to crown of the right half. Fullness squares the shoulders without
// flattening the highlight at the middle of the tank or the saddle.
V3 oval(float x,float v,float width,float lo,float hi,float fullness) {
    const V2 d=dir((v-.5f)*Pi);
    const float y=(v==0 || v==1)?0.f:d.x*(1+fullness*d.y*d.y);
    return {x,width*y,lerp(lo,hi,.5f+.5f*d.y*(1+fullness*d.x*d.x))};
}

V3 reservoir(float u,float v) {
    const float x=lerp(-.179f,.408f,u);
    const float w=section(x,{{-.179f,.012f},{-.137f,.121f},{-.063f,.176f},{.070f,.202f},
                             {.182f,.191f},{.315f,.142f},{.392f,.075f},{.408f,.010f}});
    const float z=section(x,{{-.179f,.842f},{-.142f,.907f},{-.071f,.981f},{.012f,1.018f},
                             {.101f,1.027f},{.200f,1.014f},{.325f,.972f},{.408f,.914f}});
    const float keel=section(x,{{-.179f,.834f},{-.120f,.754f},{.113f,.738f},{.336f,.830f},{.408f,.900f}});
    V3 p=oval(x,v,w,keel,z,.32f);
    p.y*=1-.18f*(1-smooth(-.09f,.18f,x))*(1-smooth(.31f,.59f,v));
    return p;
}

V3 seatPoint(float u,float v) {
    const float x=lerp(-.534f,-.088f,u);
    const float w=section(x,{{-.534f,.02f},{-.491f,.133f},{-.399f,.154f},{-.246f,.133f},
                             {-.148f,.105f},{-.088f,.055f}});
    const float top=section(x,{{-.534f,.919f},{-.492f,.918f},{-.398f,.882f},{-.27702f,.865f},
                               {-.211f,.865f},{-.139f,.879f},{-.088f,.887f}});
    return oval(x,v,w,top-.063f-.012f*u,top,.42f);
}

V3 tailPoint(float u,float v) {
    const float x=lerp(-.874f,-.094f,u);
    const float w=section(x,{{-.874f,.013f},{-.823f,.094f},{-.676f,.136f},{-.506f,.146f},
                             {-.358f,.131f},{-.174f,.119f},{-.094f,.079f}});
    const float roof=section(x,{{-.874f,1.008f},{-.834f,1.036f},{-.738f,1.03f},{-.580f,1.002f},
                                {-.499f,.931f},{-.358f,.84f},{-.094f,.855f}});
    const float floor=section(x,{{-.874f,.991f},{-.705f,.918f},{-.492f,.789f},{-.305f,.732f},{-.094f,.717f}});
    V3 p=oval(x,v,w,floor,roof,.32f);
    p.y*=1-.32f*(1-smooth(.19f,.52f,v));
    return p;
}

void bodywork(Geo g,Mat paint) {
    skin(g,satin,28,6,[](float u,float v){return reservoir(u,.39f*v);},true);
    skin(g,paint,28,12,[](float u,float v){return reservoir(u,.39f+.61f*v);},true);
    hose(g,carbon,.004f,19,[](float u){return reservoir(u,.391f);});
    for(int i=0;i<3;++i) {
        skin(g,bands[i],13,2,[i](float u,float v) {
            const float x=.197f+.506f*u-.034f*(i+v)*(1-.64f*u);
            V3 p=reservoir(x,.504f+.226f*u-.094f*u*u+.035f*(i+v)*u);
            return p+V3{-.001f,.0025f,.0018f};
        },true);
    }
    // The rear cover rises clear of the tyre, leaving its tubular cradle visible.
    skin(g,satin,26,6,[](float u,float v){return tailPoint(u,.51f*v);},true);
    skin(g,paint,26,7,[](float u,float v){return tailPoint(u,.51f+.49f*v);},true);
    hose(g,edge,.003f,18,[](float u){return tailPoint(u,.514f);});
    skin(g,carbon,13,4,[](float u,float v) {
        return tailPoint(.036f+.371f*u+.043f*v,.56f+.164f*v)+V3{0,.0025f,.002f};
    },true);
    for(int i=0;i<3;++i) {
        skin(g,bands[i],9,1,[i](float u,float v) {
            return tailPoint(.075f+.28f*u+.014f*(i+v),.79f-.168f*u+.023f*(i+v))+
                   V3{0,.004f,.003f};
        },true);
    }
    skin(g,pad,23,12,seatPoint,true);
    hose(g,seam,.0026f,18,[](float u){return seatPoint(u,.65f);});
    hose(g,carbon,.0045f,17,[](float u){return seatPoint(u,.29f);});
    constexpr V3 joint{-.40f,.111f,.772f},strut{-.127f,.138f,.611f};
    g.tube({-.065f,.139f,.743f},{-.641f,.097f,.911f},.016f,satin,9);
    g.tube(strut,joint,.017f,casting,9);
    g.tube(joint,{-.69f,.082f,.93f},.014f,satin,8);
    g.tube(strut,{-.173f,.130f,.765f},.014f,satin,8);
    g.tube({-.304f,.125f,.713f},{-.26f,.127f,.808f},.011f,casting,7);
    g.tube(strut,strut+.02f*out,.015f,bolt,6);
}

void filler(Geo g) {
    constexpr V3 p{.087f,0,1.027f};
    g.tube(p-.009f*Up,p+.003f*Up,.060f,satin,24);
    g.tube(p+.003f*Up,p+.005f*Up,.053f,bolt,24);
    g.tube(p+.005f*Up,p+.007f*Up,.037f,casting,20);
    for(int i=0;i<6;++i) {
        const V3 q=p+V3{.045f*dir(Tau*i/6),.005f};
        g.tube(q,q+.0015f*Up,.0037f,cavity,6);
    }
    g.ellipsoid(p+.007f*Up,{.020f,.010f,.002f},satin,10,4);
}

// The pointed airbox mouth divides the brow. Its lower corners become the
// inboard ends of the two freeform lamps.
V3 lensPoint(float u,float v) {
    const float low=section(u,{{0,.731f},{.26f,.721f},{.64f,.744f},{.74f,.757f},{1,.839f}});
    const float high=section(u,{{0,.750f},{.21f,.768f},{.47f,.814f},{.89f,.846f},{1,.849f}});
    return {.833f-.093f*u-.085f*u*u-.013f*v,.045f+.161f*u,lerp(low,high,v)};
}

V3 brow(float u,float v) {
    const V3 base=lensPoint(u,1);
    const V3 lip{.728f-.124f*u*u,.061f+.11f*u,1.018f-.077f*u*u};
    V3 p=lerp(base,lip,v);
    p.x+=.037f*v*(1-v);
    p.y+=.024f*v*(1-v)*(1+u);
    return p;
}

V3 screenPoint(float u,float v) {
    const float a=u*u;
    const V3 bottom{.731f-.127f*a,.171f*u,1.022f-.081f*a};
    const V3 top{.531f-.096f*a,.177f*u,1.228f-.139f*a*a};
    return lerp(bottom,top,v)+V3{.061f,0,.083f}*(v*(1-v));
}

void facework(Geo g,Mat paint,V3 socket) {
    skin(g,paint,15,11,brow);
    for(int i=0;i<3;++i) {
        skin(g,bands[i],13,2,[i](float u,float v) {
            const float f=.059f+.69f*u;
            return brow(f,.087f+.576f*u+(.038f+.035f*u)*(i+v))+V3{.0026f,.001f,.0016f};
        });
    }
    // Deep ram duct, with a return all the way around the rim.
    auto intake=[](float u,float v) {
        V3 p=brow(0,v);
        p.y*=u;
        p.x+=.015f*(1-u*u);
        p.z+=.021f*(1-u*u)*(2*v-1);
        return p;
    };
    auto throat=[](V3 p,float t) {
        return V3{p.x-.098f*t,p.y*(1-.34f*t),lerp(p.z,.894f,.45f*t)};
    };
    skin(g,cavity,5,6,[&](float u,float v){return throat(intake(u,v),1);});
    skin(g,satin,8,3,[&](float u,float v){return throat(intake(1,u),v);});
    for(float k:{0.f,1.f}) {
        skin(g,carbon,6,2,[&](float u,float v){return throat(intake(u,k),v);},k>0);
        hose(g,edge,.004f,7,[&](float u){return intake(u,k);},Up);
    }
    hose(g,carbon,.006f,11,[](float u){return brow(0,u);});
    skin(g,glass(0x172336,.25f),17,4,lensPoint);
    hose(g,satin,.005f,15,[](float u){return lensPoint(u,1);},Up);
    hose(g,edge,.004f,15,[](float u){return lensPoint(u,0);},Up);
    auto light=[](float u) {
        const float t=.048f+.881f*u;
        const float v=section(u,{{0,.55f},{.24f,.14f},{.69f,.12f},{.84f,.24f},{1,.72f}});
        return lensPoint(t,v)+V3{.004f,.003f,0};
    };
    hose(g,lit(0xd8eeff,4.1f),.0054f,18,light,fore);
    const V3 axis=unit(V3{1,.78f,.13f});
    const V3 side=unit(cross(Up,axis)),top=cross(axis,side);
    auto rim=[&](float u,float radius){
        const V2 a=dir(Tau*u);
        return socket+radius*(a.x*side+a.y*top);
    };
    skin(g,edge,18,1,[&](float u,float v){return rim(u,.034f-.004f*v)+axis*(.028f*v-.026f);});
    skin(g,bolt,18,1,[&](float u,float v){return rim(u,.030f-.005f*v)+axis*(.002f-.005f*v);});
    skin(g,lit(0xb7d7f7,1.5f),18,2,[&](float u,float v){
        return rim(u,.025f-.014f*v)+axis*(.010f*v-.003f);
    });
    g.local(Frame{socket,axis,side,top}).ellipsoid({.004f,0,0},{.008f,.016f,.016f},lit(0xfffef3,5.6f),12,5);
    // The narrow under-lamp shelf runs into the leading edge of the wing.
    auto chin=[](float u) {return V3{.849f-.204f*u*u,.211f*u,.696f+.033f*u*u};};
    skin(g,carbon,16,4,[&](float u,float v) {
        const V3 upper=u<.21f?intake(u/.21f,0):lensPoint((u-.21f)/.79f,0);
        return lerp(chin(u),upper,v);
    });
    skin(g,satin,16,3,[&](float u,float v) {
        return lerp(chin(u),V3{.667f-.074f*u,.216f*u,.68f+.017f*u},v);
    },true);
    // Back of the optical unit seen between the fork legs and the screen.
    skin(g,satin,10,4,[](float u,float v) {
        return lerp(V3{.666f-.073f*u,.216f*u,.678f+.02f*u},screenPoint(u,0),v);
    },true);
    skin(g,carbon,13,2,[&](float u,float v) {
        const V3 p=u<.357f?intake(u/.357f,1):brow((u-.357f)/.643f,1);
        return lerp(p,screenPoint(u,0),v);
    });
    skin(g,clear(48),16,10,screenPoint);
    hose(g,satin,.005f,15,[](float u){return screenPoint(u,0);},Up);
    hose(g,edge,.0032f,15,[](float u){return screenPoint(u,1);},fore);
    hose(g,satin,.005f,10,[](float u){return screenPoint(1,u);});
    for(float t:{.14f,.52f,.86f}) {
        const V3 a=screenPoint(1,t);
        g.tube(a,a+.006f*out,.006f,bolt,8);
    }
}

void mirrorPod(Geo g) {
    constexpr V3 base{.584f,.175f,.968f},hinge{.543f,.31f,1.087f};
    g.ellipsoid(base,{.037f,.017f,.029f},satin,10,5);
    g.cone(base,hinge,.017f,.012f,carbon,9);
    g.tube(base-.026f*fore,hinge-.009f*Up,.007f,casting,7);
    auto contour=[](float t,float r) {
        const V2 d=dir(Tau*t);
        const float y=d.x*(1+.28f*d.y*d.y),z=d.y*(1+.28f*d.x*d.x);
        return V3{.527f+.028f*r*y,.375f+.0745f*r*y,1.111f+r*(.016f*y+.045f*z)};
    };
    auto housing=[&](float u,float v) {
        const V3 a=contour(u,1-.99f*v*v);
        return a+fore*(.056f*v);
    };
    skin(g,carbon,20,6,housing);
    skin(g,edge,20,2,[&](float u,float v){return contour(u,1-.12f*v)-.002f*v*fore;},true);
    skin(g,glass(0x8095a8,.6f),20,4,[&](float u,float v) {
        return contour(u,.88f-.879f*v)-fore*(.002f+.004f*v);
    },true);
    hose(g,Mat{0xe7b276,.24f,.4f,.32f},.004f,10,[&](float u) {
        return housing(.59f+.265f*u,.49f)+.002f*fore;
    },Up);
}

// A rolled carbon loop on each side, with a deep downturned end and a
// much narrower return plane running back to the radiator shroud.
V3 wing(float u,float v) {
    const float y=section(u,{{0,.116f},{.45f,.312f},{.60f,.348f},{.80f,.321f},{1,.223f}});
    const float z=section(u,{{0,.72f},{.34f,.707f},{.52f,.68f},{.76f,.568f},{.86f,.555f},{1,.576f}});
    const float x=section(u,{{0,.812f},{.36f,.772f},{.61f,.729f},{.8f,.68f},{1,.59f}});
    return {x-(.161f-.052f*u)*v,y-.009f*v,z+.042f*v+.017f*v*(1-v)};
}

void wings(Geo g) {
    auto panel=[](float u,float v,float offset) {
        V3 a=wing(u,v);
        const V3 normal=unit(cross(wing(sat(u+.002f),v)-wing(sat(u-.002f),v),wing(u,1)-wing(u,0)));
        return a+offset*normal*(.003f+.019f*v*(1-v));
    };
    for(float side:{-1.f,1.f}) {
        skin(g,carbon,20,5,[&](float u,float v){return panel(u,v,side);},side<0);
    }
    for(float end:{0.f,1.f}) {
        skin(g,edge,20,1,[&](float u,float v){return panel(u,end,2*v-1);},end>0);
        skin(g,carbon,5,1,[&](float u,float v){return panel(end,u,2*v-1);},end==0);
    }
    hose(g,edge,.0035f,14,[](float u){return wing(u,0);},fore);
}

// The exit behind the water cooler shares its sill and roof on both sides.
// The left opening is uninterrupted. Three swept gills occupy the right.
V3 outletPanel(float u,float v) {
    V3 p=lerp(V3{.161f,.232f,.456f},V3{.371f,.258f,.486f},u);
    V3 q=lerp(V3{.026f,.20f,.644f},V3{.454f,.259f,.667f},u);
    p=lerp(p,q,v);
    p.y+=.012f*std::sin(Pi*u);
    return p;
}

template<class Sample>
void fairing(Geo g,Mat finish,int steps,Sample panel) {
    skin(g,finish,steps,5,panel,true);
    // Fold over the perimeter so the inside of the formed panel reads at
    // grazing angles, particularly in the rear view through the ducts.
    for(float k:{0.f,1.f}) {
        skin(g,satin,steps,1,[&](float u,float v){return panel(u,k)-out*(.011f*v);},k>0);
        skin(g,satin,4,1,[&](float u,float v){return panel(k,u)-out*(.011f*v);},k==0);
    }
}

void shrouds(Geo g,Mat paint) {
    auto shoulder=[](float u,float v) {
        const V3 aft=outletPanel(0,1),front=outletPanel(1,1);
        const V3 lower=u<.73f?lerp(aft,front,u/.73f):lerp(front,V3{.64f,.205f,.696f},(u-.73f)/.27f);
        const V3 upper=bezier({-.037f,.169f,.681f},{.314f,.218f,.735f},{.455f,.224f,.78f},{.662f,.208f,.813f},u);
        V3 p=lerp(lower,upper,v);
        p.y+=.011f*v*(1-v);
        return p;
    };
    fairing(g,paint,15,shoulder);
    for(int i=0;i<3;++i) {
        skin(g,bands[2-i],6,2,[&](float u,float v) {
            const float t=.035f+.266f*i+.266f*u-.079f*v;
            return shoulder(.063f+.92f*t,.15f+.635f*v)+.0026f*out;
        },true);
    }
    auto fin=[](float u,float v) {
        const V3 a=bezier({.349f,.178f,.799f},{.515f,.194f,.89f},{.573f,.196f,.865f},brow(1,0),u);
        return lerp(a,bezier({.349f,.178f,.81f},{.539f,.203f,.918f},{.54f,.171f,.949f},brow(1,1),u),v);
    };
    fairing(g,paint,9,fin);
    fairing(g,carbon,9,[&](float u,float v) {
        return lerp(shoulder(.4f+.6f*u,1),fin(u,0),v);
    });
    // Close the headlamp's outboard end against the wing mount.
    skin(g,carbon,4,2,[&](float u,float v) {
        return lerp(shoulder(1,u),lensPoint(1,u),v);
    });
    g.tri(shoulder(1,0),lensPoint(1,0),V3{.645f,.211f,.729f},carbon);
    hose(g,edge,.004f,10,[&](float u){return fin(u,1);});
    auto skirt=[](float u,float v) {
        const V3 keel=bezier({-.098f,.112f,.177f},{.023f,.15f,.146f},{.269f,.138f,.151f},{.414f,.123f,.155f},u);
        const V3 waist=bezier({.008f,.19f,.336f},{.121f,.227f,.325f},{.209f,.244f,.286f},{.366f,.217f,.313f},u);
        return lerp(keel,waist,v)+out*(.048f*v*(1-v));
    };
    fairing(g,carbon,12,skirt);
    skin(g,satin,12,3,[&](float u,float v) {
        V3 p=skirt(u,0);
        p.y*=v;
        p.z-=.015f*(1-v*v);
        return p;
    },true);
    auto side=[&](float u,float v) {
        const V3 a=skirt(u,1);
        return lerp(a,outletPanel(u,0),v);
    };
    fairing(g,paint,12,side);
    auto scoop=[](float u,float v) {
        const V3 a=outletPanel(1,v);
        const V3 b=bezier({.366f,.217f,.313f},{.39f,.226f,.48f},{.542f,.227f,.61f},{.64f,.205f,.696f},v);
        V3 p=lerp(a,b,u);
        p.y+=.038f*u*(1-u);
        return p;
    };
    fairing(g,carbon,7,scoop);
    // A turned-in lip around the radiator opening. Keep the central
    // wheel envelope clear beneath the oil cooler.
    skin(g,satin,9,2,[&](float u,float v) {
        return scoop(1,u)-v*V3{.035f,.041f,0};
    });
    skin(g,carbon,6,3,[&](float u,float v) {
        const V3 corner=skirt(1,u);
        return lerp(corner,V3{.365f-.025f*u,.118f*u,.14f+.108f*u},v);
    });
    for(int i=0;i<3;++i) {
        skin(g,bands[i],5,1,[&](float u,float v) {
            return side(.51f+.27f*u+.067f*(i+v),.014f+.986f*u)+.003f*out;
        });
    }
    // Expose the crankcase through the rear scallop of the fairing.
    auto scallop=[](float u,float v) {
        const V3 a=bezier({.094f,.216f,.371f},{.184f,.236f,.524f},{-.028f,.188f,.545f},{-.049f,.176f,.667f},v);
        return lerp(a,outletPanel(0,v),u);
    };
    fairing(g,carbon,5,scallop);
    for(float k:{0.f,1.f}) {
        skin(g,satin,9,2,[&](float u,float v){return outletPanel(u,k)-v*.079f*out;},k==0);
        skin(g,casting,6,2,[&](float u,float v){return outletPanel(k,u)-v*.051f*out;},k>0);
    }
    for(const V3 p:{shoulder(.097f,.65f),skirt(.48f,.8f),scallop(.31f,.74f),fin(.825f,.34f)})
        g.tube(p,p+.005f*out,.006f,bolt,7);
}

void gills(Geo g,Mat paint) {
    for(int i=0;i<4;++i) {
        const float start=i==0?0.f:.21f+.283f*(i-1);
        const float end=i==3?1.f:.114f+.283f*i;
        auto louvre=[&](float u,float v) {
            const float t=lerp(start,end,u);
            const float bow=std::sin(Pi*v);
            V3 p=outletPanel(t-.093f*bow*std::sin(Pi*t),v);
            p.y+=bow*(.004f+.016f*u);
            return p;
        };
        fairing(g,i==0?carbon:paint,4,louvre);
        if(i<3) hose(g,edge,.0028f,7,[&](float u){return louvre(1,u);});
    }
}

void chassis(Geo g) {
    // Taper the cast bridge into the steering head and widen it around the
    // cylinder head. The engine closes the bottom of the frame.
    auto spar=[](float u,float v) {
        const V3 a=bezier({-.13f,.136f,.551f},{.033f,.191f,.699f},{.245f,.216f,.66f},{.5f,.043f,.876f},u);
        const V3 b=bezier({-.13f,.131f,.738f},{.131f,.207f,.828f},{.286f,.166f,.805f},{.486f,.04f,.979f},u);
        return lerp(a,b,v)+out*(.043f*v*(1-v));
    };
    fairing(g,casting,16,spar);
    hose(g,satin,.013f,14,[&](float u){return spar(u,.1f);});
    hose(g,carbon,.012f,14,[&](float u){return spar(u,.94f);});
    const V3 pivot{-.10f,.137f,.41f};
    g.cone(pivot,{-.091f,.133f,.688f},.052f,.065f,satin,10);
    g.tube(pivot,pivot+.047f*out,.047f,casting,14);
    g.tube(pivot+.047f*out,pivot+.051f*out,.035f,satin,14);
    g.tube(pivot+.051f*out,pivot+.055f*out,.022f,bolt,6);
    g.tube(pivot+.055f*out,pivot+.056f*out,.012f,cavity,10);
    g.tube({-.118f,.159f,.47f},{.013f,.182f,.662f},.018f,casting,9);
    g.tube({-.114f,.176f,.544f},{-.114f,.194f,.544f},.013f,bolt,6);
    // Curved water matrix above a smaller, independent oil cooler.
    for(int i=0;i<2;++i) {
        const int count=i?14:5;
        auto cooler=[i](float u,float v) {
            const float z=i?lerp(.371f,.68f,v):lerp(.234f,.35f,v);
            return V3{.295f+.206f*z-.04f*u*u,u*(i?.209f:.134f),z};
        };
        skin(g,cavity,9,2,cooler);
        for(int j=0;j<count;++j) {
            skin(g,casting,7,1,[&](float u,float v) {
                return cooler(u,(j+.42f*v)/count)+.002f*fore;
            });
        }
        for(float k:{0.f,1.f}) hose(g,casting,.01f,7,[&](float u){return cooler(u,k);},Up);
        for(float k:{.27f,.56f,.83f,1.f})
            g.tube(cooler(k,0)+.006f*fore,cooler(k,1)+.006f*fore,k==1?.013f:.003f,satin,6);
    }
    hose(g,rubber(),.019f,9,[](float u) {
        return bezier({.395f,.2f,.643f},{.32f,.21f,.666f},{.295f,.199f,.516f},{.233f,.166f,.536f},u);
    });
}

void motor(Geo g) {
    g.tube({.469f,0,1.024f},{.529f,0,.871f},.056f,casting,14);
    g.ellipsoid({.067f,0,.434f},{.209f,.187f,.162f},satin,16,9);
    g.ellipsoid({.008f,0,.618f},{.113f,.16f,.129f},casting,12,6);
    for(int i=0;i<4;++i) {
        const float y=.089f*(i-1.5f);
        const V3 foot{.112f,y,.436f},head{.206f,y,.625f};
        g.tube(foot,head,.061f,casting,9);
        g.tube(head,{.132f,y,.747f},.036f,satin,9);
        const V3 port{.252f,y,.585f};
        g.cone(port-.052f*fore,port,.036f,.026f,bronze,9);
        hose(g,steel(0xab8361,.36f),.021f,12,[&](float u) {
            return bezier(port,{.388f,y,.559f},{.263f,y,.203f},{.102f,y*.64f,.205f},u);
        },out,9);
    }
    g.tube({.196f,-.19f,.633f},{.196f,.19f,.633f},.072f,casting,12);
    g.tube({.22f,-.192f,.67f},{.22f,.192f,.67f},.049f,satin,10);
    for(float h:{-1.f,1.f}) {
        const V3 axis=h*out;
        const V3 p=h>0?V3{.01f,.171f,.442f}:V3{.083f,-.166f,.424f};
        const float r=h>0?.119f:.094f;
        g.cone(p-.059f*axis,p+.021f*axis,r*1.1f,r,casting,16);
        g.tube(p+.02f*axis,p+.032f*axis,r,satin,16);
        g.cone(p+.032f*axis,p+.049f*axis,r*.88f,r*.74f,bronze,18);
        g.tube(p+.049f*axis,p+.051f*axis,r*.56f,casting,16);
        for(int j=0;j<8;++j) {
            const V2 d=dir(j*Tau/8+.19f);
            const V3 screw=p+.032f*axis+.935f*r*V3{d.x,0,d.y};
            g.tube(screw,screw+.005f*axis,.0055f,bolt,6);
        }
        g.cone({.119f,h*.086f,.204f},{-.062f,h*.056f,.203f},.04f,.056f,steel(0x988477),10);
    }
}

void exhaust(Geo g,const Spec& s) {
    constexpr Mat titanium=steel(0xbaa997,.32f),weld=steel(0x84684f,.4f);
    g.ellipsoid({-.103f,0,.201f},{.213f,.147f,.076f},titanium,16,7);
    const Frame mount=pose(s.tailpipe,-.10f,-.49f);
    Geo can=g.local(mount);
    const auto ring=[](float x,float r,float v) {
        const V2 d=r*dir(Tau*v);
        return V3{x,d.x,d.y};
    };
    hose(g,titanium,.038f,13,[&](float u) {
        return bezier({-.111f,.122f,.213f},{-.21f,.19f,.211f},mount.point({.696f,0,0}),mount.point({.509f,0,0}),u);
    },out,10);
    auto surface=[](float x,float v) {
        const float r=section(x,{{.014f,.045f},{.057f,.066f},{.128f,.072f},{.398f,.064f},{.484f,.046f},{.523f,.038f}});
        const V2 d=dir(Tau*v);
        const float f=r*(1+.076f*std::sin(3*Tau*v));
        return V3{x,f*d.x,f*d.y*1.21f};
    };
    for(float x:{.068f,.386f,.464f}) {
        skin(can,x==.464f?weld:bolt,2,16,[&](float u,float v) {
            V3 p=surface(x+.012f*u,v);
            return p+ring(0,.003f,v);
        },true);
    }
    skin(can,titanium,13,16,[&](float u,float v){return surface(.068f+.455f*u,v);},true);
    skin(can,carbon,6,16,[&](float u,float v){return surface(.014f+.054f*u,v);},true);
    skin(can,edge,2,16,[&](float u,float v) {
        return lerp(ring(0,s.outlet,v),surface(.014f,v),u);
    },true);
    skin(can,cavity,1,16,[&](float u,float v){return ring(.035f*u,s.outlet,v);});
    can.tube(.034f*fore,.037f*fore,s.outlet,cavity,16);
    g.tube({-.389f,.122f,.744f},mount.point({.304f,-.039f,.047f}),.012f,casting,8);
    g.tube({-.207f,.135f,.695f},mount.point({.304f,-.039f,.047f}),.011f,casting,8);
}

V3 rearLens(float u,float v) {
    const float t=2*u-1;
    return {-.902f+.007f*t*t,.136f+.038f*t,.945f+.005f*t+(.014f-.007f*t*t)*(2*v-1)};
}

void tailHardware(Geo g,const Spec& s) {
    const V3 root{-.775f,.036f,.968f},fork{-.865f,.039f,.934f};
    g.cone(root,fork,.025f,.019f,carbon,9);
    g.tube(fork,s.plate+V3{.018f,.048f,.022f},.013f,satin,8);
    g.tube(fork,{-.884f,.121f,.943f},.009f,satin,8);
    skin(g,satin,10,10,[](float u,float v) {
        const V2 d=dir(Tau*v);
        const float t=2*u-1,r=1-.41f*t*t-.57f*t*t*t*t*t*t;
        return V3{-.879f+.022f*d.x*r,.136f+.044f*t,.945f+.005f*t+.019f*d.y*r};
    });
    skin(g,Mat{0x630c18,.19f,.18f},10,3,[](float u,float v) {
        return rearLens(u,v)+.0015f*fore;
    },true);
    g.tube({-.861f,0,.939f},fork,.025f,satin,8);
    g.tube({-.952f,0,.789f},{-.952f,.055f,.789f},.012f,carbon,8);
}

template<class Sample>
void closeEnds(Geo g,Sample point) {
    for(float u:{0.f,1.f}) {
        const V3 middle=lerp(point(u,0),point(u,1),.5f);
        for(int j=0;j<12;++j) {
            V3 a=point(u,j/12.f),b=point(u,(j+1)/12.f);
            if(u==0) std::swap(a,b);
            g.tri(middle,a,b,satin);
        }
    }
}

} // namespace

void m1000RR(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    Mesh half;
    Geo rightHalf{half};
    bodywork(rightHalf,paint);
    closeEnds(rightHalf,reservoir);
    closeEnds(rightHalf,seatPoint);
    closeEnds(rightHalf,tailPoint);
    chassis(rightHalf);
    facework(rightHalf,paint,s.head);
    wings(rightHalf);
    shrouds(rightHalf,paint);
    mirrorPod(rightHalf);
    tailHardware(rightHalf,s);
    mirrorBody(g,half);
    gills(g,paint);
    filler(g);
    motor(g);
    exhaust(g,s);
}

void m1000RRLamps(Geo g,Mat brake,bool) {
    for(float side:{-1.f,1.f}) {
        for(int i=0;i<6;++i) {
            skin(g,brake,2,1,[&](float u,float v) {
                V3 p=rearLens((i+.05f+.90f*u)/6,.09f+.82f*v);
                p.y*=side;
                return p;
            },side>0);
        }
    }
}

} // namespace night

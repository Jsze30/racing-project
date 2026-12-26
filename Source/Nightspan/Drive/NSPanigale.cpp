#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 fore{1,0,0}, out{0,1,0};
constexpr Mat ink{0x080a0e,.62f}, carbon{0x191c21,.33f,.27f}, trim{0x292c32,.46f,.16f};
constexpr Mat alloy=steel(0xb5b7b9,.32f), casting=steel(0x484a4e,.48f);
constexpr Mat satin=steel(0x777a7d,.37f), heat=steel(0xa58b74,.39f);
constexpr Mat ivory=lacquer(0xf7f7f3), black=lacquer(0x101217);
constexpr Mat saddleHide{0x29282c,.76f}, nickel=steel(0xd1d0c8,.22f);

template<class Path>
void sweep(Geo g,Mat m,float radius,int n,Path path,V3 reference=out,int sides=6) {
    skin(g,m,n,sides,[&](float t,float v) {
        const V3 axis=unit(path(sat(t+.01f))-path(sat(t-.01f)));
        const V3 a=unit(cross(reference,axis)),b=cross(axis,a);
        const V2 r=dir(Tau*v);
        return path(t)+radius*(r.x*a+r.y*b);
    },true);
}

void screw(Geo g,V3 at,V3 axis,float radius=.005f) {
    g.cone(at-.003f*axis,at+.002f*axis,radius,radius*.83f,nickel,8);
    g.tube(at+.002f*axis,at+.0025f*axis,radius*.40f,ink,6);
}

// Upper and lower creases of the hollow cast front frame and the seat rails.
void spar(Geo g,V3 a,V3 b,V3 c,V3 d,float depth,Mat finish) {
    const V3 e=out*depth;
    g.quad(a,b,c,d,finish);
    g.quad(d-e,c-e,b-e,a-e,casting);
    g.quad(a,a-e,b-e,b,finish);
    g.quad(c,c-e,d-e,d,casting);
    g.quad(d,d-e,a-e,a,finish);
    g.quad(b,b-e,c-e,c,finish);
}

void chassis(Geo g) {
    spar(g,{-.038f,.135f,.746f},{.464f,.085f,.977f},{.494f,.083f,.877f},{.022f,.150f,.642f},.053f,casting);
    spar(g,{-.145f,.120f,.766f},{-.032f,.137f,.752f},{.039f,.145f,.627f},{-.113f,.135f,.407f},.042f,trim);
    spar(g,{-.315f,.108f,.786f},{-.054f,.126f,.765f},{-.113f,.128f,.622f},{-.217f,.117f,.701f},.033f,casting);
    spar(g,{-.623f,.071f,.881f},{-.249f,.113f,.790f},{-.158f,.123f,.663f},{-.424f,.092f,.778f},.028f,satin);
    spar(g,{-.571f,.082f,.862f},{-.270f,.116f,.785f},{-.200f,.126f,.697f},{-.381f,.106f,.774f},.010f,trim);
    for (V3 p : {V3{-.101f,.136f,.411f},V3{-.019f,.143f,.720f},V3{.020f,.152f,.654f}}) {
        g.tube(p-.035f*out,p,.022f,casting,12);
        g.tube(p,p+.003f*out,.015f,ink,12);
        screw(g,p+.004f*out,out,.010f);
    }
    g.tube({-.142f,.078f,.727f},{-.111f,.118f,.607f},.022f,trim,8);
    g.tube({.421f,.059f,.894f},{.502f,.052f,.931f},.026f,casting,8);
}

// Pressed aluminum rear section tucked beneath the red airbox cover.
// Carry the join diagonally across the knee pocket, then back over the crown.
void tank(Geo g,Mat paint) {
    auto surface=[](float x,float t) {
        const float top=section(x,{{-.202f,.824f},{-.149f,.895f},{-.081f,.989f},{.052f,1.041f},
                                   {.147f,1.050f},{.249f,1.035f},{.334f,.997f},{.405f,.927f},{.435f,.893f}});
        const float bottom=section(x,{{-.202f,.803f},{-.135f,.759f},{.002f,.740f},{.229f,.803f},{.435f,.854f}});
        const float w=section(x,{{-.202f,.061f},{-.139f,.123f},{.018f,.176f},{.167f,.202f},
                                 {.25f,.188f},{.359f,.127f},{.435f,.059f}});
        const float pocket=smooth(-.18f,-.07f,x)*smooth(.25f,.041f,x);
        const V2 d=dir(Pi*t);
        const float flank=.019f*pocket*smooth(.33f,.57f,t)*smooth(.87f,.67f,t);
        return V3{x,w*d.y*(1.24f-.24f*d.y*d.y+.125f*d.x)-flank,lerp(bottom,top,.5f+.5f*d.x)};
    };
    auto seam=[](float t) {
        return section(t,{{0,.183f},{.24f,.219f},{.394f,.185f},{.596f,.047f},{.75f,-.044f},{1,-.066f}});
    };
    for (bool front : {false,true}) {
        skin(g,front?paint:steel(0xd5d5d8,.39f),14,16,[&](float u,float t) {
            return surface(front?lerp(seam(t),.435f,u):lerp(-.202f,seam(t),u),t);
        });
        skin(g,trim,1,16,[&](float u,float t) {
            const V3 p=surface(front?.435f:-.202f,t);
            return V3{p.x,p.y*u,p.z};
        },front);
    }
    sweep(g,trim,.0019f,22,[&](float t){return surface(seam(t),t);},fore);
    screw(g,surface(.008f,.655f),out);
}

void filler(Geo g) {
    const V3 cap{.112f,0,1.048f};
    g.tube(cap-.009f*Up,cap+.001f*Up,.055f,carbon,24);
    g.tube(cap+.001f*Up,cap+.004f*Up,.051f,alloy,24);
    g.tube(cap+.004f*Up,cap+.005f*Up,.037f,casting,20);
    g.ellipsoid(cap+.005f*Up,{.030f,.022f,.004f},nickel,12,4);
    g.tube(cap+.009f*Up,cap+.010f*Up,.005f,ink,6);
    for(int i=0;i<6;++i) screw(g,cap+V3{.044f*dir(Tau*i/6),.004f},Up,.0035f);
}

void seat(Geo g,const Spec& s) {
    const float hip=-.19f*s.wheelbase;
    auto cushion=[&](float u,float v) {
        const float x=lerp(-.531f,-.126f,u);
        const float crown=s.seatHeight+section(x,{{-.531f,.092f},{-.473f,.043f},{-.381f,.009f},
                                                   {hip,0},{-.194f,.004f},{-.126f,.025f}});
        const float w=section(x,{{-.531f,.062f},{-.432f,.129f},{-.331f,.144f},{-.219f,.119f},{-.126f,.068f}});
        const V2 d=dir(Pi*v);
        const float h=.038f+.017f*smooth(-.30f,-.46f,x);
        return V3{x,w*d.y*(1.35f-.35f*d.y*d.y),crown-h*(1-d.x*(1.43f-.43f*d.x*d.x))};
    };
    skin(g,saddleHide,22,6,[&](float u,float v){return cushion(u,v*.47f);});
    skin(g,carbon,22,5,[&](float u,float v){return cushion(u,.47f+.53f*v);});
    sweep(g,trim,.0024f,18,[&](float u){return cushion(u,.47f);});
    for(float u : {0.f,1.f}) skin(g,trim,1,10,[&](float w,float t){
        V3 p=cushion(u,t);
        p.y*=w;
        return p;
    },u>0);
}

// In rear view the tail tapers to a pair of open red hooks around a dark
// extractor. The upper arms turn forward with the edge of the seat cowl.
V3 hook(float t,float scale) {
    const float y=section(t,{{0,.012f},{.28f,.066f},{.49f,.115f},{.60f,.120f},{.79f,.089f},{1,.049f}});
    const float z=section(t,{{0,1.006f},{.28f,.985f},{.49f,.960f},{.60f,.941f},{.79f,.907f},{1,.890f}});
    const float x=section(t,{{0,-.819f},{.28f,-.800f},{.55f,-.748f},{.82f,-.696f},{1,-.675f}});
    return {x,.020f+(y-.020f)*scale,.940f+(z-.940f)*scale};
}

void tail(Geo g,Mat paint,V3 plate) {
    auto edge=[](float t) {
        V3 p=hook(t,1.19f);
        p.y*=smooth(0,.115f,t)*smooth(1,.92f,t);
        return p+.007f*fore;
    };
    auto deck=[&](float u,float t) {
        const V3 a=edge(t);
        const V2 d=dir(Pi*t);
        const V3 b{-.445f,.116f*d.y,.850f+.048f*d.x};
        return bezier(a,a+V3{.108f,.055f*d.y,-.012f},{-.548f,.151f*d.y,.898f+.091f*d.x},b,u);
    };
    skin(g,paint,13,12,[&](float u,float v){return deck(u,v*.75f);});
    skin(g,carbon,13,4,[&](float u,float v){return deck(u,.75f+.25f*v);});
    skin(g,trim,1,16,[&](float u,float t){
        V3 p=deck(1,t);
        p.y*=u;
        return p;
    },true);
    skin(g,ivory,12,3,[&](float u,float v){
        const float t=.282f+.089f*u+.105f*v*std::sin(Pi*(.04f+.91f*u));
        return deck(.043f+.71f*u,t)+V3{0,.0016f,.0014f};
    });
    // Raised spine, seat stop and recessed side windows.
    skin(g,black,10,3,[&](float u,float v){
        return deck(.09f+.84f*u,v*(.093f+.046f*u))+.002f*Up;
    });
    skin(g,carbon,10,4,[&](float u,float v){
        return deck(.18f+.65f*u,.52f+.17f*v*(.12f+.88f*std::sin(Pi*u)))+.002f*out;
    });
    skin(g,ink,18,4,[&](float t,float v){
        const V3 p=edge(t);
        return lerp(V3{p.x+.038f,0,p.z},p,v);
    },true);
    skin(g,carbon,18,2,[&](float t,float v){return lerp(hook(t,.78f)+.014f*fore,edge(t),v);},true);
    skin(g,Mat{0x710b13,.19f,.25f},18,4,[](float t,float v) {
        return hook(t,.82f+.32f*v)+fore*(.002f+.006f*(2*v-1)*(2*v-1));
    },true);
    // Tapered plate hanger with separate clear indicator pods.
    spar(g,{-.996f,.023f,.809f},{-.640f,.044f,.902f},{-.621f,.042f,.870f},{-.975f,.020f,.773f},.018f,carbon);
    g.tube({-.668f,.034f,.884f},plate+V3{.026f,.022f,.012f},.012f,trim,8);
    g.tube(plate+V3{.017f,0,.03f},plate+V3{.017f,.101f,.03f},.012f,carbon,8);
    g.cone(plate+V3{.058f,.009f,.047f},plate+V3{.049f,.116f,.072f},.012f,.008f,carbon,8);
    const V3 stalk=plate+V3{.047f,.138f,.073f};
    g.ellipsoid(stalk,{.018f,.043f,.014f},trim,10,5);
    g.ellipsoid(stalk-.008f*fore,{.012f,.036f,.010f},glass(0xd69b5d),10,4);
}


// Side elevations. The trailing edge curls over the clutch before turning
// back under the front frame. The leading edge opens out around the fork.
float aft(float z) {
    return section(z,{{.130f,-.062f},{.198f,-.123f},{.282f,-.244f},{.328f,-.196f},
                      {.378f,-.072f},{.42f,.084f},{.47f,.067f},{.508f,.017f},
                      {.554f,.061f},{.643f,-.015f},{.68f,.012f},{.755f,.156f},
                      {.794f,.303f},{.864f,.272f},{.893f,.323f}});
}
float leading(float z) {
    return section(z,{{.13f,.369f},{.32f,.406f},{.49f,.468f},{.60f,.526f},
                      {.72f,.644f},{.795f,.740f},{.846f,.794f},{.893f,.782f}});
}
V3 flank(float x,float z) {
    const float u=sat((x-aft(z))/(leading(z)-aft(z)));
    const float w=section(z,{{.13f,.126f},{.181f,.159f},{.295f,.187f},{.328f,.194f},
                             {.42f,.186f},{.49f,.202f},{.616f,.229f},{.751f,.228f},
                             {.807f,.236f},{.893f,.212f}});
    const float back=.046f*smooth(.325f,.685f,z)+.012f;
    const float scallop=.028f*smooth(.775f,.863f,z)*smooth(.55f,.32f,u);
    const float front=.025f+.041f*smooth(.7f,.28f,z);
    return {x,w-back*(1-u)*(1-u)-front*u*u*u-scallop,z};
}

void fairing(Geo g,Mat paint) {
    const auto whole=[](float u,float z){return flank(lerp(aft(z),leading(z),u),z);};
    // The white number field ends diagonally across the space between the
    // two ducts. Each band meets the same perimeter at both ends.
    const auto bounds=[](float t) {
        const float z=.49f+.224f*t;
        const float arc=section(t,{{0,.249f},{.22f,.254f},{.53f,.283f},{.89f,.363f},{1,.361f}});
        const float gap=.005f+.029f*std::sin(Pi*t);
        const float lip=.075f-.052f*smooth(.08f,.78f,t);
        return std::array{aft(z),arc-gap,arc,arc+lip*(1-t)+.006f,arc+.111f,arc+.111f+.79f*gap,leading(z)};
    };
    auto band=[&](int i,float u,float t) {
        const auto x=bounds(t);
        return flank(lerp(x[i],x[i+1],u),.49f+.224f*t);
    };
    for(int i : {0,2,3,5}) {
        skin(g,i<3?ivory:paint,i==0?9:5,14,[&](float u,float t){return band(i,u,t);},true);
    }
    for(int i : {1,4}) {
        auto duct=[&](float u,float t,float v) {
            return band(i,u,t)+v*V3{.032f,-.047f,.002f};
        };
        skin(g,ink,2,14,[&](float u,float t){return duct(u,t,1);},true);
        for(float edge : {0.f,1.f}) {
            skin(g,edge>0?ink:carbon,14,2,[&](float t,float v){return duct(edge,t,v);},edge>0);
            skin(g,trim,1,3,[&](float u,float v){return duct(u,edge,v);},edge>0);
        }
        sweep(g,carbon,.0027f,14,[&](float t){return band(i,0,t);},out);
    }
    // Black race number on the two white panels.
    skin(g,black,2,10,[](float u,float t) {
        const float flag=.028f*smooth(.86f,.97f,t);
        return flank(.126f+.041f*t-flag*(1-u)+.051f*u,.508f+.171f*t)+.002f*out;
    },true);
    skin(g,paint,15,19,[&](float u,float v){return whole(u,.130f+.360f*v);},true);
    skin(g,paint,15,13,[&](float u,float v){return whole(u,.714f+.179f*v);},true);
    // Rolled inner lips at the wheel well and at the engine cutout.
    for(float edge : {0.f,1.f}) {
        auto edgePoint=[&](float t,float v) {
            const float z=.13f+.763f*t;
            const float fold=lerp(.017f,.057f,edge);
            return whole(edge,z)+V3{(.5f-edge)*.034f,-fold,0}*v;
        };
        skin(g,edge>0?carbon:paint,46,2,edgePoint,edge<1);
        skin(g,ink,46,1,[&](float t,float v){
            return edgePoint(t,1)+V3{(.5f-edge)*.091f,.003f,0}*v;
        },edge<1);
    }
    skin(g,carbon,10,4,[&](float u,float v){
        const V3 rim=whole(u,.130f);
        return V3{rim.x,rim.y*v,rim.z-.008f*(1-v*v)};
    },true);
    // The lower heat outlets have a raised red lip at the leading edge.
    for(float x : {.126f,.198f}) {
        auto louver=[&](float u,float v) {
            return flank(x+.087f*u+.026f*v,.250f+.083f*u)+out*(.002f+.012f*v*std::sin(Pi*u));
        };
        skin(g,ink,7,2,louver);
        skin(g,paint,7,2,[&](float u,float v) {
            return lerp(louver(u,1),flank(x+.087f*u+.055f,.250f+.083f*u),v);
        });
    }
    for(float z : {.345f,.459f,.784f}) {
        sweep(g,trim,.0015f,14,[&](float u){return whole(u,z);},Up,5);
        screw(g,whole(.12f,z),out);
        screw(g,whole(.84f,z),out);
    }
    // Inner face of the duct, visible from the opposite side of the bike.
    skin(g,carbon,10,18,[&](float u,float v){
        const float z=.136f+.747f*v;
        return whole(.025f+.95f*u,z)-out*(.022f+.045f*std::sin(Pi*v));
    });
}


V3 brow(float t) {
    return bezier({.890f,0,.903f},{.879f,.080f,.936f},{.834f,.168f,.972f},{.782f,.187f,.936f},t);
}
V3 chin(float t) {
    return bezier({.891f,0,.895f},{.891f,.057f,.875f},{.851f,.157f,.756f},{.782f,.187f,.893f},t);
}
V3 shield(float t,float v) {
    const float h=t*t;
    const V3 foot{.763f-.144f*h*h,.165f*t,1.043f-.075f*h*h};
    const V3 top{.537f-.027f*h,.151f*t,1.167f-.099f*h*h*h};
    return lerp(foot,top,v)+v*(1-v)*V3{.037f,.029f*t,.064f};
}

void face(Geo g,Mat paint,V3 head) {
    auto mask=[](float t,float v) {
        return lerp(brow(t),shield(t,0),v)+v*(1-v)*V3{.053f,.065f*t,.045f};
    };
    for(int panel=0;panel<3;++panel) {
        skin(g,panel==0?black:panel==1?ivory:paint,panel==2?9:5,8,[&](float u,float v) {
            const float stripe=.083f+.055f*v;
            const float border=.48f+.11f*v;
            const float t=panel==0?u*stripe:panel==1?lerp(stripe,border,u):lerp(border,1.f,u);
            return mask(t,v);
        });
    }
    auto lens=[](float t,float v) {
        return lerp(chin(t),brow(t),v)-fore*(.044f*std::sin(Pi*t)*(.83f+.17f*v));
    };
    skin(g,ink,18,5,lens);
    for(float v : {0.f,1.f}) {
        skin(g,carbon,18,2,[&](float t,float u){
            return lerp(lens(t,v),v>0?brow(t):chin(t),u);
        },v<1);
    }
    auto guide=[](float u,float v){
        const float t=.12f+.82f*u;
        const float width=section(u,{{0,.005f},{.36f,.012f},{.76f,.021f},{.92f,.018f},{1,.004f}});
        return brow(t)-V3{.004f,0,.002f+width*v};
    };
    skin(g,alloy,16,2,guide,true);
    skin(g,lit(0xe9f5ff,4.5f),18,3,[&](float u,float v){
        return guide(.018f+.96f*u,.08f+.74f*v)+fore*(.003f+.002f*std::sin(Pi*v));
    },true);
    auto rim=[&](float u,float scale){
        const V2 a=dir(Tau*u);
        return head+scale*V3{-.014f*a.x,.043f*a.x,.024f*a.y+.011f*a.x};
    };
    skin(g,casting,16,1,[&](float u,float v){return rim(u,1.f-.10f*v)-fore*(.044f-.042f*v);});
    skin(g,nickel,16,1,[&](float u,float v){return rim(u,.9f-.22f*v)-fore*(.002f+.004f*v);});
    skin(g,lit(0xc2e0ff,1.7f),16,2,[&](float u,float v){
        return rim(u,.68f-.35f*v)+fore*(.009f*v-.006f);
    });
    g.local(head,.315f).ellipsoid({.001f,0,0},{.007f,.020f,.013f},lit(0xf9f7e9,5),14,5);
    skin(g,paint,6,3,[](float u,float v) {
        const float t=.006f+.128f*u;
        return lerp(chin(t),brow(t),v)+fore*.002f;
    });
    // Rolled lower blade of the ram-air intake and dark underside.
    const auto lower=[](float t){
        return chin(t)-V3{.008f,.002f*t,.013f+.016f*t};
    };
    skin(g,paint,20,2,[&](float t,float v){return lerp(lower(t),chin(t),v);});
    skin(g,carbon,20,5,[&](float t,float v){
        return lerp(lower(t),V3{.668f,.164f*t,.779f-.031f*t},v);
    },true);
    // Carry the lamp corner back along the ledge above the radiator.
    auto shoulder=[](float u,float v) {
        const V3 rail=flank(lerp(.323f,.782f,u),.893f);
        const V3 tip=bezier({.304f,.128f,.930f},{.481f,.164f,.899f},{.626f,.165f,.968f},brow(1),u);
        return lerp(rail,tip,v)+V3{0,.025f*v*(1-v),0};
    };
    skin(g,paint,16,4,shoulder,true);
    skin(g,carbon,16,2,[&](float u,float v){
        return lerp(shoulder(u,1),shoulder(u,1)-V3{0,.028f,.034f},v);
    },true);
    skin(g,paint,9,4,[&](float u,float v) {
        return lerp(shoulder(1-.36f*u,1),mask(1,u),v);
    });
    skin(g,paint,12,4,[&](float u,float v) {
        const float z=lerp(.745f,.893f,u);
        return lerp(flank(leading(z),z),lerp(V3{.668f,.164f,.748f},chin(1),u),v);
    });
    // Fitted instrument shroud, open on the steering side.
    skin(g,trim,12,4,[](float t,float v) {
        return lerp(V3{.675f,.137f*t,1.032f-.074f*t*t},shield(t,0),v);
    },true);
    skin(g,clear(106),14,9,shield);
    sweep(g,trim,.005f,15,[](float t){return shield(t,0);},Up);
    sweep(g,glass(0x9eacb4),.0025f,16,[](float t){return shield(t,1);},Up);
    skin(g,paint,3,8,[](float u,float v){
        return shield(.967f+.033f*u,v)+.001f*out;
    });
    for(float v : {.09f,.44f,.83f}) screw(g,shield(.98f,v),out,.0045f);
}

void mirror(Geo g) {
    const V3 mount=shield(1,.34f),joint{.573f,.285f,1.110f};
    g.ellipsoid(mount,{.028f,.014f,.019f},trim,10,5);
    g.cone(mount,joint,.014f,.010f,carbon,9);
    // Blunt inner hinge tapering to a swept tip, with a forward repeater.
    auto shell=[](float u,float t) {
        const float w=section(u,{{0,.011f},{.17f,.034f},{.57f,.039f},{.89f,.026f},{1,.005f}});
        const V2 d=dir(Tau*t);
        return V3{.550f-.027f*u+.79f*w*d.x,.253f+.122f*u,1.102f+.024f*u+w*d.y};
    };
    skin(g,carbon,12,10,[&](float u,float v){return shell(u,.64f+.72f*v);});
    auto back=[&](float u,float v) {
        return lerp(shell(u,.36f),shell(u,.64f),v)-fore*(.009f*v*(1-v));
    };
    skin(g,trim,12,4,back);
    for(float u : {0.f,1.f}) {
        g.ellipsoid(lerp(shell(u,0),shell(u,.5f),.5f),u>0?V3{.004f,.004f,.005f}:V3{.009f,.006f,.011f},carbon,8,4);
    }
    skin(g,glass(0x93a3ad,.68f),10,4,[&](float u,float v){
        const float t=.065f+.894f*u;
        return back(t,.082f+.836f*v)-.0015f*fore;
    });
    skin(g,glass(0xe0d5bc),9,2,[&](float u,float v) {
        return shell(.24f+.703f*u,.919f+.045f*v)+.001f*fore;
    });
}

void wings(Geo g) {
    for (bool flap : {false,true}) {
        auto blade=[&](float u,float v) {
            const float span=flap?.149f:.168f;
            const float chord=(flap?.061f:.109f)*(1-.52f*u);
            const float tip=smooth(.79f,1.f,u);
            const float x=(flap?.680f:.739f)+.079f*u-.018f*tip;
            return V3{x+chord*(v-.5f),.182f+span*u-.010f*tip,
                      (flap?.856f:.829f)-.039f*u-.047f*tip-chord*(.29f*v+.27f*v*(1-v))};
        };
        const auto foil=[&](float u,float v,float bottom) {
            return blade(u,v)-Up*(bottom*(.003f+.007f*std::sin(Pi*v))*(1-.32f*u));
        };
        skin(g,carbon,14,5,blade,true);
        skin(g,trim,14,5,[&](float u,float v){return foil(u,v,1);});
        for(float edge : {0.f,1.f}) {
            skin(g,casting,14,1,[&](float u,float t){return foil(u,edge,t);},edge>0);
        }
        skin(g,trim,5,1,[&](float v,float t){return foil(1,v,t);});
        skin(g,steel(0x575a60,.25f),8,1,[&](float u,float v) {
            return blade(.86f+.044f*v,.08f+.84f*u)+.001f*Up;
        });
    }
}

// Desmosedici Stradale R. The crank runs across the chassis, with the
// forward cylinder bank raised 42 degrees and the rear one at right angles.
void engine(Geo g) {
    constexpr V3 crank{.070f,0,.408f};
    g.ellipsoid(crank,{.177f,.144f,.148f},casting,16,8);
    g.ellipsoid({-.065f,0,.423f},{.110f,.129f,.115f},trim,12,6);
    g.ellipsoid({.086f,0,.287f},{.127f,.094f,.111f},casting,12,6);
    for(float angle : {42.f,132.f}) {
        Geo bank=g.local(crank,0,radians(angle));
        for(float y : {-.054f,.054f}) {
            bank.cone({.071f,y,0},{.238f,y,0},.079f,.067f,casting,10,false);
            bank.tube({.206f,y,0},{.219f,y,0},.069f,satin,10,false);
            bank.cone({.224f,y,0},{.290f,y,0},.079f,.071f,satin,10);
            bank.cone({.289f,y,0},{.324f,y,0},.072f,.064f,trim,10);
        }
        for(float h : {-.038f,.038f})
            bank.tube({.288f,-.133f,h},{.288f,.133f,h},.039f,casting,10);
    }
    g.ellipsoid({.091f,0,.687f},{.148f,.119f,.134f},ink,12,6);
    // Closed dry-clutch cover on the right and smaller generator on the left.
    for(float side : {1.f,-1.f}) {
        const V3 axis=side*out;
        const V3 c=side>0?V3{-.030f,.190f,.400f}:V3{.010f,-.182f,.394f};
        const float r=side>0?.096f:.078f;
        constexpr Mat magnesium=steel(0xb4a180,.42f);
        g.cone(c-.091f*axis,c-.014f*axis,r*1.19f,r*1.10f,casting,20);
        g.tube(c-.014f*axis,c,r*1.04f,ink,20);
        g.cone(c,c+.009f*axis,r,r*.94f,magnesium,24);
        g.cone(c+.009f*axis,c+.015f*axis,r*.62f,r*.54f,magnesium,18);
        g.torus(c+.014f*axis,axis,r*.47f,.002f,alloy,20,4);
        for(int i=0;i<8;++i) {
            const V2 d=dir(Tau*i/8);
            const V3 radial{d.x,0,d.y};
            screw(g,c+.010f*axis+.876f*r*radial,axis,.005f);
        }
    }
}

// Bow the fin stacks away from the front wheel and follow the inside of
// the shroud with a separate lower oil cooler.
void cooling(Geo g) {
    for(bool oil : {false,true}) {
        auto core=[&](float u,float v) {
            const float y=(oil?.119f:.161f)*u;
            return V3{(oil?.312f:.354f)+(oil?.028f:.122f)*v-.039f*u*u,y,
                      (oil?.178f:.342f)+(oil?.144f:.363f)*v};
        };
        const int count=oil?7:16;
        skin(g,ink,8,3,core);
        for(int i=0;i<=count;++i) {
            const float v=float(i)/count;
            skin(g,i==0||i==count?satin:casting,7,1,[&](float u,float t){
                return core(u,v)+.002f*fore+Up*((t-.5f)*(i==0||i==count?.015f:.005f));
            });
        }
        g.tube(core(1,0),core(1,1),.016f,casting,8);
        g.tube(core(.34f,0),core(.34f,1),.003f,trim,6);
    }
    sweep(g,rubber(),.017f,9,[](float t){
        return bezier({.435f,.16f,.681f},{.338f,.176f,.713f},{.370f,.124f,.525f},{.251f,.118f,.529f},t);
    });
}

void exhaust(Geo g,const Spec& s) {
    // Paired headers from the front bank and the visible return loop from
    // each rear port feed the expansion chamber beneath the gearbox.
    sweep(g,heat,.024f,12,[](float u) {
        return bezier({.295f,.054f,.565f},{.374f,.057f,.408f},{.269f,.064f,.202f},{.127f,.069f,.203f},u);
    },out,9);
    sweep(g,heat,.023f,14,[](float u) {
        return bezier({-.161f,.062f,.565f},{-.334f,.122f,.525f},{-.351f,.136f,.707f},{-.236f,.131f,.627f},u);
    },out,9);
    sweep(g,heat,.023f,12,[](float u) {
        return bezier({-.236f,.131f,.627f},{-.178f,.129f,.579f},{-.254f,.113f,.316f},{-.118f,.087f,.249f},u);
    },out,9);
    g.cone({-.302f,.119f,.583f},{-.233f,.124f,.520f},.055f,.047f,casting,12);
    g.tube({-.241f,.12f,.555f},{-.246f,.151f,.565f},.012f,satin,9);
    screw(g,{-.246f,.151f,.565f},out);
    const V3 lip=s.tailpipe;
    auto can=[&](float u,float v) {
        const V2 d=dir(Tau*v);
        const float w=section(u,{{0,.043f},{.14f,.064f},{.53f,.080f},{.90f,.068f},{1,.050f}});
        const float h=section(u,{{0,.043f},{.14f,.066f},{.49f,.071f},{.86f,.047f},{1,.035f}});
        const float y=lerp(lip.y,.089f,u),z=lerp(lip.z,.179f,u);
        return V3{lip.x+.014f+.441f*u,y+w*d.x*(1.36f-.36f*d.x*d.x),
                  z+h*d.y*(1.35f-.35f*d.y*d.y)+.009f*d.x};
    };
    skin(g,alloy,14,16,can,true);
    skin(g,casting,3,16,[&](float u,float t) {
        return lerp(lip+.028f*fore,can(0,t),u);
    },true);
    skin(g,trim,2,16,[&](float u,float t){
        return lerp(V3{.059f,.089f,.179f},can(1,t),u);
    });
    // Brushed heat shield with a cut-back trailing lip.
    skin(g,nickel,10,6,[&](float u,float v) {
        return can(.05f+.103f*v+.71f*u,-.126f+.298f*v)+V3{0,.004f,.002f};
    },true);
    for(float u : {.26f,.72f}) screw(g,can(u,.024f)+.004f*out,out);
    g.cone(lip,lip+.034f*fore,s.outlet+.006f,s.outlet+.009f,casting,16,false);
    g.torus(lip,fore,s.outlet+.002f,.0038f,nickel,18,6);
    g.tube(lip,lip+.007f*fore,s.outlet,ink,18);
}

} // namespace

void panigale(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    const Frame stem=bikeHeadstock(s);
    g.tube(stem.point({0,0,-.181f}),stem.origin,.058f,casting,16);
    engine(g);
    filler(g);
    g.local({-.504f,0,.917f},0,.38f).ellipsoid({},{.040f,.106f,.061f},saddleHide,16,7);
    g.ellipsoid({.008f,0,.208f},{.193f,.134f,.072f},casting,14,7);
    Mesh half;
    Geo side{half};
    chassis(side);
    tank(side,paint);
    seat(side,s);
    tail(side,paint,s.plate);
    fairing(side,paint);
    cooling(side);
    exhaust(side,s);
    face(side,paint,s.head);
    mirror(side);
    wings(side);
    mirrorBody(g,half);
}

void panigaleLamps(Geo g,Mat brake,bool) {
    for(float side : {-1.f,1.f}) {
        skin(g,brake,18,2,[&](float u,float v) {
            V3 p=hook(u,.921f+.158f*v)-fore*(.001f+.002f*std::sin(Pi*v));
            p.y*=side;
            return p;
        },side>0);
    }
}

} // namespace night

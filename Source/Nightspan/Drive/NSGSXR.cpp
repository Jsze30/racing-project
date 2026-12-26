#include "NSCoachwork.h"

namespace night {
namespace {
constexpr V3 fore{1,0,0}, lateral{0,1,0};
constexpr Mat silver=lacquer(0xc3cbd1), cobalt=lacquer(0x053076);
constexpr Mat ink{0x07090d,.67f}, trim{0x15191e,.43f,.12f};
constexpr Mat leather=rubber(0x25262c), welt=rubber(0x42454b);
constexpr Mat spar=steel(0x30353b,.42f), cast=steel(0x535861,.46f);
constexpr Mat satin=steel(0xa6aaae,.31f), polished=steel(0xd2d8dd,.18f);
constexpr Mat hot=steel(0x988273,.38f), ember{0xed6c0d,.24f,.19f,.43f};

// A single bent tube with a continuous highlight through the elbows.
template<class Path>
void bend(Geo g,Mat m,float radius,int steps,Path path,V3 guide=Up,int sides=6) {
    const auto base=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for (int i=0;i<=steps;++i) {
        const float t=float(i)/steps;
        const V3 p=path(t),axis=unit(path(sat(t+.001f))-path(sat(t-.001f)));
        const V3 across=unit(cross(axis,guide));
        guide=cross(across,axis);
        for (int j=0;j<sides;++j) {
            const V2 a=dir(Tau*j/sides);
            const V3 n=guide*a.x+across*a.y;
            g.vertex(p+n*radius,n,{t,float(j)/sides},m);
            if (i) {
                const auto b=base+i*sides+j,c=base+i*sides+(j+1)%sides;
                g.face(b-sides,c-sides,b);
                g.face(b,c-sides,c);
            }
        }
    }
}

void screw(Geo g,V3 p,V3 axis,float r=.006f) {
    g.cone(p-axis*.002f,p+axis*.002f,r,r*.86f,satin,8);
    g.tube(p+axis*.002f,p+axis*.0026f,r*.46f,ink,6);
}

// Right half of a longitudinal volume. The crown, chine and keel can each
// follow a different curve, including the rising lower edge of the pillion.
template<class Profile>
void hull(Geo g,Mat m,int count,int arcs,Profile profile) {
    skin(g,m,count,arcs,profile);
    for (float u : {0.f,1.f}) {
        const V3 p=lerp(profile(u,0),profile(u,1),.5f);
        for (int j=0;j<arcs;++j) {
            V3 a=profile(u,float(j)/arcs),b=profile(u,float(j+1)/arcs);
            if (u>0) std::swap(a,b);
            g.tri(p,a,b,m);
        }
    }
}

V3 tank(float u,float v) {
    const float x=lerp(-.186f,.397f,u);
    const float h=section(x,{{-.186f,.811f},{-.147f,.866f},{-.086f,.923f},{.036f,.977f},
                             {.125f,.978f},{.224f,.952f},{.345f,.906f},{.397f,.853f}});
    const float w=section(x,{{-.186f,.090f},{-.10f,.141f},{.045f,.188f},{.17f,.205f},
                             {.28f,.190f},{.345f,.147f},{.397f,.075f}});
    const float low=section(x,{{-.186f,.746f},{-.09f,.712f},{.13f,.746f},{.397f,.794f}});
    const float waist=section(v,{{0,0},{.17f,.62f},{.34f,.974f},{.46f,1},{.68f,.82f},{.87f,.54f},{1,0}});
    const float drop=section(v,{{0,0},{.17f,.071f},{.34f,.28f},{.46f,.54f},{.68f,.86f},{.87f,.966f},{1,1}});
    return {x,w*waist,lerp(h,low,drop)};
}

void fuelCap(Geo g) {
    Geo cap=g.local({.078f,0,.978f},0,.011f);
    cap.tube({0,0,-.009f},{0,0,.002f},.062f,trim,24);
    cap.cone({0,0,.002f},{0,0,.004f},.058f,.056f,satin,24);
    cap.tube({0,0,.004f},{0,0,.005f},.040f,spar,20);
    cap.ellipsoid({.005f,0,.005f},{.029f,.019f,.004f},polished,12,4);
    cap.tube({-.006f,0,.009f},{.012f,0,.009f},.002f,ink,6);
    for (int i=0;i<6;++i) screw(cap,{dir(i*Tau/6)*.049f,.004f},Up,.004f);
}

void saddleAndTank(Geo g,Mat paint) {
    hull(g,paint,24,14,tank);
    skin(g,cobalt,18,3,[](float u,float v) {
        const float band=.06f*std::sin(Pi*u);
        return tank(.04f+.89f*u,.48f+.13f*u+band*v)+lateral*.0015f;
    });
    auto pad=[](float u,float v) {
        const float x=lerp(-.535f,-.148f,u);
        const float z=section(x,{{-.535f,.872f},{-.466f,.849f},{-.32f,.827f},{-.2698f,.825f},
                                 {-.19f,.831f},{-.148f,.85f}});
        const float w=section(x,{{-.535f,.105f},{-.449f,.153f},{-.34f,.146f},{-.22f,.103f},{-.148f,.088f}});
        const float y=section(v,{{0,0},{.36f,.88f},{.54f,1},{.75f,.92f},{1,0}});
        return V3{x,w*y,z-.065f*section(v,{{0,0},{.33f,.044f},{.56f,.388f},{.80f,.917f},{1,1}})};
    };
    hull(g,leather,19,10,pad);
    bend(g,welt,.002f,17,[&](float u){return pad(u,.43f);});
    auto pillion=[](float u,float v) {
        const float x=lerp(-.787f,-.535f,u);
        const float h=section(u,{{0,.998f},{.14f,1.005f},{.71f,.993f},{.89f,.987f},{1,.938f}});
        const float w=section(u,{{0,.079f},{.32f,.108f},{.76f,.121f},{1,.108f}});
        const V2 a=dir(Pi*v);
        return V3{x,w*a.y*(1+.29f*a.x*a.x),lerp(.94f-.079f*u,h,.5f+.5f*a.x)};
    };
    hull(g,leather,12,10,pillion);
    skin(g,trim,2,8,[&](float u,float v){return pillion(.70f+.092f*u,.66f*v)+V3{0,.003f*v,.003f};});
}

// The silver rear panels wrap under the passenger pad to a narrow dark tray.
V3 tail(float u,float v) {
    const float x=lerp(-.883f,.221f,u);
    const float top=section(x,{{-.883f,1.006f},{-.77f,.98f},{-.57f,.933f},{-.493f,.83f},
                               {-.32f,.799f},{-.196f,.803f},{-.1f,.793f},{.221f,.803f}});
    const float low=section(x,{{-.883f,.992f},{-.685f,.836f},{-.50f,.738f},{-.20f,.65f},{.221f,.755f}});
    const float w=section(x,{{-.883f,.036f},{-.799f,.098f},{-.639f,.139f},{-.477f,.151f},
                             {-.31f,.134f},{-.17f,.105f},{.221f,.163f}});
    const float y=section(v,{{0,0},{.20f,.944f},{.31f,1},{.66f,.793f},{.87f,.535f},{1,0}});
    const float z=section(v,{{0,0},{.20f,.065f},{.31f,.169f},{.66f,.712f},{.87f,.98f},{1,1}});
    return {x,w*y,lerp(top,low,z)};
}

void tailCowl(Geo g,Mat paint) {
    hull(g,silver,36,12,tail);
    skin(g,paint,18,5,[](float u,float v){
        return tail(.283f*u,v*(.36f-.14f*u)) + V3{0,.0015f*v,.0015f};
    });
    skin(g,trim,22,6,[](float u,float v) {
        return tail(.037f+.96f*u,lerp(.745f-.31f*smooth(.28f,.54f,u),1.f,v))
               +V3{0,.002f*(1-v),-.002f};
    });
    skin(g,paint,10,3,[](float u,float v) {
        return tail(.616f+.37f*u+.036f*v,.094f+.47f*v)+V3{0,.003f,.001f};
    });
    // Pressed seat rails and triangulation under the tail.
    const V3 foot{-.125f,.111f,.549f},lug{-.709f,.078f,.872f};
    g.beam(foot,{-.415f,.111f,.732f},.028f,.044f,spar);
    g.beam({-.415f,.111f,.732f},lug,.027f,.032f,spar);
    g.beam({-.415f,.111f,.732f},{-.17f,.105f,.704f},.024f,.025f,cast);
    screw(g,{-.411f,.125f,.733f},lateral,.009f);
}

// The brake light is a continuous tapered loop with a recessed central lens.
V3 lens(float t,float scale) {
    const float y=section(t,{{0,0},{.23f,.065f},{.35f,.076f},{.54f,.069f},{.80f,.034f},{1,0}});
    const float z=section(t,{{0,.032f},{.23f,.028f},{.35f,.015f},{.54f,-.001f},{.80f,-.032f},{1,-.037f}});
    return {-.863f-.55f*z*scale+3.8f*y*y*scale*scale,y*scale,.963f+z*scale};
}

void tailLamp(Geo g) {
    skin(g,trim,16,3,[](float u,float v) {
        return lens(u,1.13f+.12f*v)+fore*(.003f+.082f*v);
    },true);
    skin(g,Mat{0x5b0910,.17f,.33f},16,4,[](float u,float v) {
        return lens(u,.01f+1.12f*v)+fore*.003f;
    },true);
    bend(g,trim,.004f,18,[](float u){return lens(u,1.13f)+fore*.003f;},fore);
}

void hanger(Geo g,V3 plate) {
    const V3 tip=plate+V3{.031f,.039f,.058f};
    const V3 root{-.636f,.038f,.826f};
    g.beam(root,{-.754f,.039f,.834f},.034f,.041f,trim);
    g.beam({-.754f,.039f,.834f},tip,.022f,.031f,trim);
    g.beam(tip,plate+V3{.035f,.051f,-.036f},.034f,.022f,trim);
    g.beam(tip,tip-lateral*tip.y,.035f,.032f,trim);
    const V3 signal=tip+V3{.007f,.108f,.012f};
    g.cone(tip,signal,.014f,.009f,trim,8);
    g.ellipsoid(signal,{.023f,.042f,.016f},spar,10,5);
    g.ellipsoid(signal-.012f*fore,{.014f,.037f,.012f},glass(0xbec7cb),10,5);
    g.ellipsoid(signal-.022f*fore,{.005f,.017f,.007f},ember,8,4);
    g.beam(tip,tip+Up*.036f,.021f,.018f,trim);
    g.beam(tip+Up*.032f,tip+V3{0,-.039f,.032f},.024f,.028f,trim);
    g.beam(tip+V3{-.013f,0,.032f},tip+V3{-.013f,-.039f,.032f},.005f,.021f,Mat{0x991321,.23f,.19f});
}

// A common surface for the tall headlamp, the two ram-air openings and
// the surrounding mask keeps the curved edges of the apertures registered.
V3 mask(float y,float z) {
    const float d=z-.714f;
    return {.835f-.44f*d-1.50f*d*d-2.46f*y*y,y,z};
}

V3 lampFace(float u,float v) {
    const float w=section(v,{{0,.006f},{.11f,.029f},{.49f,.057f},{.68f,.055f},{.94f,.040f},{1,.028f}});
    const float z=.698f+.156f*v+.004f*u*u*smooth(.83f,1.f,v);
    return mask(w*u,z)+fore*(.003f+.006f*(1-u*u));
}

void headLamp(Geo g) {
    auto bezel=[](float u,float v){return lampFace(1.10f*u,1.065f*v-.03f)-fore*.002f;};
    skin(g,ink,6,16,bezel);
    skin(g,trim,16,2,[&](float u,float v){return bezel(1,u)-fore*(.052f*v);},true);
    for (float edge : {0.f,1.f})
        skin(g,trim,6,2,[&](float u,float v){return bezel(u,edge)-fore*(.052f*v);},edge==0);
    skin(g,polished,6,16,lampFace);
    skin(g,glass(0x273b52),6,12,[](float u,float v){return lampFace(.877f*u,.044f+.904f*v)+fore*.002f;});
    for (int i=0;i<2;++i) {
        const float bottom=i?.59f:.095f,top=i?.91f:.49f;
        auto reflector=[&](float u,float v) {
            const float edge=u*u;
            const float h=lerp(bottom+.092f*edge,top-.049f*edge,v);
            return lampFace((i?.69f:.77f)*u,h)+fore*(.005f+.004f*std::sin(Pi*v));
        };
        skin(g,satin,6,5,reflector);
        skin(g,lit(0xc6e3ff,1.65f),5,4,[&](float u,float v){
            return reflector(.86f*u,.075f+.75f*v)+fore*.0018f;
        });
        skin(g,lit(0xfffbec,5.8f),4,2,[&](float u,float v){
            return reflector(.63f*u,.29f+.32f*v)+fore*.003f;
        });
        bend(g,polished,.002f,6,[&](float u){return reflector(u,.87f);},fore);
    }
    skin(g,polished,6,2,[](float u,float v){
        return lampFace(.80f*u,.505f+.031f*u*u+.057f*v)+fore*(.006f+.005f*v);
    });
}

V3 duct(float t,float v) {
    const float y=.063f+.161f*t;
    const float base=section(t,{{0,.767f},{.12f,.729f},{.3f,.734f},{.69f,.787f},{1,.862f}});
    const float peak=section(t,{{0,.767f},{.16f,.804f},{.52f,.837f},{.90f,.862f},{1,.862f}});
    return mask(y,lerp(base,peak,v));
}

V3 screen(float u,float v) {
    const float k=u*u;
    const V3 foot{.73f-.104f*k,.164f*u,.875f+.073f*k};
    const V3 lip{.503f-.044f*k,.181f*u,1.145f-.119f*k*k};
    return lerp(foot,lip,v)+V3{.227f-.125f*k,0,.164f-.17f*k}*(v*(1-v));
}

void windscreen(Geo g,Mat paint) {
    skin(g,clear(76),14,11,screen);
    bend(g,steel(0x8899aa,.27f),.0026f,14,[](float u){return screen(u,1);},fore);
    bend(g,trim,.005f,14,[](float u){return screen(u,0);},fore);
    bend(g,trim,.005f,9,[](float v){return screen(1,v);},lateral);
    // Painted pylons on either side of the shield sweep back to the mirrors.
    skin(g,paint,10,4,[](float u,float v){
        return lerp(screen(1,u),V3{.560f-.135f*u,.228f-.029f*u,.867f+.116f*u},v)
               +Up*(.059f*v*(1-v));
    },true);
    for (float t : {.08f,.45f,.84f}) screw(g,screen(1,t)+lateral*.004f,lateral,.005f);
}

void nose(Geo g,Mat paint) {
    auto edge=[](float u,bool upper) {
        if (u<.28f) return mask(.063f*u/.28f,.767f);
        return duct((u-.28f)/.72f,upper?1.f:0.f);
    };
    auto upperPanel=[&](float u,float v) {
        const V3 p=edge(u,true);
        return lerp(p,screen(u,0),v)+V3{.025f,.046f*u,.031f}*(v*(1-v))
               -fore*(.047f*v*(1-v)*(1-smooth(.24f,.38f,u)));
    };
    auto chin=[](float u) {
        return V3{.814f-.24f*u*u,.226f*u,.684f-.032f*u+.012f*u*u};
    };
    auto lowerPanel=[&](float u,float v) {
        const V3 p=edge(u,false);
        return lerp(chin(u),p,v)+V3{.039f,.097f*u,0}*(v*(1-v));
    };
    skin(g,paint,25,8,upperPanel);
    skin(g,paint,25,6,lowerPanel);
    skin(g,trim,16,4,[&](float u,float v){
        return lerp(chin(u),V3{.689f-.091f*u*u,.184f*u,.679f+.012f*u},v)+Up*(.014f*v*(1-v));
    },true);
    skin(g,ink,18,4,[](float u,float v) {return duct(u,v)-fore*.061f;});
    for (float v : {0.f,1.f}) {
        skin(g,trim,18,3,[&](float u,float t) {
            return duct(u,v)-fore*(.063f*t);
        },v==1);
        bend(g,spar,.0038f,18,[&](float u){return duct(u,v);},fore);
    }
    // Slim position lamps occupy the curved upper lips of the intakes.
    auto brow=[](float t){return duct(.13f+.82f*t,1)+V3{.002f,0,.006f};};
    bend(g,trim,.009f,14,brow,fore);
    bend(g,lit(0xd4edff,3.7f),.0045f,14,[&](float t){return brow(t)+.006f*fore+.003f*Up;},fore);
    // Carry the outside of the opening around the fork, leaving the bars clear.
    auto cheek=[&](float u,float v){
        const V3 front=v<.625f?lowerPanel(1,v/.625f):upperPanel(1,(v-.625f)/.375f);
        const V3 back=bezier({.193f,.218f,.708f},{.361f,.237f,.808f},
                             {.420f,.195f,.761f},{.560f,.228f,.867f},v);
        return lerp(front,back,u)+lerp(.083f*lateral,.059f*Up,v*v)*(u*(1-u));
    };
    skin(g,paint,12,8,cheek);
    skin(g,trim,12,8,[&](float u,float v){return cheek(u,v)-lateral*.008f;},true);
    skin(g,cobalt,10,2,[&](float u,float v){
        return cheek(.06f+.916f*u,.089f+.23f*u+.074f*v)+lateral*.0018f;
    });
    headLamp(g);
    windscreen(g,paint);
}

void mirrors(Geo g) {
    const V3 root{.575f,.186f,.949f},joint{.577f,.257f,1.022f};
    g.ellipsoid(root,{.032f,.020f,.026f},trim,10,6);
    g.cone(root,joint,.015f,.009f,spar,10);
    g.cone(joint,{.577f,.296f,1.060f},.009f,.015f,trim,10);
    screw(g,root+lateral*.019f,lateral);
    const Geo pod=g.local({.563f,.291f,1.071f},.24f,-.13f);
    auto rim=[](float u,float v) {
        const V2 a=dir(Tau*u);
        return V3{.002f*v*v,.064f*v*a.x*(1+.22f*a.y*a.y),
                  (.039f*a.y*(1+.31f*a.x*a.x)+.014f*a.x)*v};
    };
    skin(pod,trim,18,6,[&](float u,float v){
        return rim(u,section(v,{{0,.90f},{.18f,1},{.57f,.89f},{1,.015f}}))+fore*(.050f*v);
    });
    skin(pod,glass(0xa7beca,.42f),18,3,[&](float u,float v){return rim(u,.001f+.897f*v);});
    bend(pod,spar,.003f,18,[&](float t){return rim(t,.90f);},fore);
}

// The louver is a hole in the silver skin, above the scallop that wraps
// around the engine cover. Each row runs from the trailing edge to the fork.
V3 flank(float u,float v) {
    const float back=section(v,{{0,.204f},{.18f,.031f},{.32f,.123f},{.56f,.246f},
                                {.83f,.295f},{1,.26f}});
    const float front=section(v,{{0,.582f},{.22f,.517f},{.49f,.441f},{.8f,.397f},{1,.396f}});
    const float y=section(v,{{0,.218f},{.15f,.251f},{.4f,.243f},{.7f,.212f},{1,.188f}});
    const float top=.706f-.049f*u;
    return {lerp(back,front,u),y+.093f*u*(1-u)-.039f*u*u,lerp(top,.272f-.069f*u,v)};
}

void fairing(Geo g,Mat paint) {
    auto lip=[](float v,float edge) {
        const float center=.686f-.32f*v;
        const float r=section(v,{{0,0},{.15f,.098f},{.44f,.09f},{.90f,.037f},{1,0}});
        return center+edge*r;
    };
    auto cut=[&](float v,float edge){return flank(lip(v,edge),.167f+.334f*v);};
    skin(g,silver,14,4,[](float u,float v){return flank(u,.167f*v);});
    skin(g,silver,14,10,[](float u,float v){return flank(u,.501f+.499f*v);});
    for (float side : {-1.f,1.f}) {
        const float limit=side<0?0.f:1.f;
        skin(g,silver,8,10,[&](float u,float v){
            const float h=.167f+.334f*v;
            return flank(lerp(lip(v,side),limit,u),h);
        },side<0);
        skin(g,spar,10,2,[&](float u,float v){
            return cut(u,side)-lateral*(v*.047f)+fore*(.023f*v);
        },side<0);
        bend(g,satin,.0028f,10,[&](float t){return cut(t,side);},lateral);
    }
    skin(g,ink,5,10,[&](float u,float v){
        return lerp(cut(v,-1),cut(v,1),u)-lateral*.046f+fore*.022f;
    });
    // The two cobalt slashes follow the lip of the open duct.
    skin(g,cobalt,10,2,[](float u,float v) {
        return flank(.01f+.82f*u,.135f-.08f*u+.027f*v)+lateral*.0018f;
    });
    skin(g,paint,4,8,[](float u,float v) {
        return flank(.846f-.32f*v+u*.116f*(1-v),.167f+.334f*v)+lateral*.0016f;
    });
    skin(g,trim,18,2,[](float u,float v) {
        return flank(1,u)+V3{-.030f,-.087f,0}*v;
    },true);
    skin(g,silver,12,2,[](float u,float v){
        return lerp(flank(u,0),V3{.193f+.381f*u,.218f+.008f*u+.083f*u*(1-u),.708f-.044f*u},v);
    },true);
    auto scoop=[](float u,float v) {
        const V3 a=flank(0,v);
        const float rear=section(v,{{0,.193f},{.20f,.024f},{.6f,.103f},{.97f,.037f},{1,.029f}});
        return V3{lerp(rear,a.x+.031f,u),a.y+.014f-.051f*u*u-.029f*(1-u)*(1-u),
                  a.z-.039f*(1-u)*v};
    };
    skin(g,paint,8,17,scoop);
    skin(g,trim,8,17,[&](float u,float v){return scoop(u,v)-lateral*.008f;},true);
    skin(g,trim,17,2,[&](float u,float v){
        return scoop(0,u)-lateral*(.042f*v);
    });
    skin(g,spar,17,2,[](float u,float v){
        return flank(0,u)-lateral*(.033f*v);
    });
    screw(g,scoop(.63f,.892f),lateral,.009f);
    const V3 blinker=flank(.84f,.052f);
    g.cone(blinker,blinker+lateral*.052f,.021f,.012f,trim,9);
    g.ellipsoid(blinker+lateral*.054f,{.033f,.017f,.019f},glass(0xa2acbc),10,5);
    g.ellipsoid(blinker+V3{.017f,.065f,0},{.014f,.009f,.012f},ember,8,4);
}

void belly(Geo g) {
    auto pan=[](float u,float v) {
        const float x=lerp(-.239f,.398f,u);
        const float z=section(x,{{-.239f,.213f},{-.168f,.292f},{-.055f,.279f},
                                 {.027f,.337f},{.19f,.295f},{.398f,.225f}});
        const float w=section(x,{{-.239f,.123f},{-.054f,.187f},{.216f,.209f},{.398f,.160f}});
        const float floor=.130f+.028f*(1-u)*(1-u);
        return V3{x,w*section(v,{{0,.90f},{.215f,1},{.57f,.936f},{.805f,.72f},{1,0}}),
                  lerp(z,floor,section(v,{{0,0},{.37f,.478f},{.69f,.929f},{1,1}}))};
    };
    skin(g,trim,22,8,pan);
    skin(g,spar,22,2,[&](float u,float v){return pan(u,0)+V3{0,-.044f,.008f}*v;},true);
    for (float u : {0.f,1.f}) {
        skin(g,trim,8,3,[&](float t,float v){
            const V3 a=pan(u,t);
            return lerp(a,V3{a.x,0,a.z},v);
        },u>0);
    }
    screw(g,pan(.116f,.221f),lateral,.008f);
}

void chassis(Geo g) {
    // The cast pivot webs blend forward into the hollow twin spars.
    auto beam=[](float u,float v) {
        const V3 top=bezier({-.179f,.122f,.66f},{.002f,.158f,.71f},
                            {.282f,.193f,.842f},{.459f,.042f,.893f},u);
        const V3 base=bezier({-.12f,.145f,.365f},{-.081f,.17f,.67f},
                             {.216f,.178f,.643f},{.476f,.047f,.783f},u);
        const V2 a=dir(Pi*v);
        return lerp(base,top,.5f+.5f*a.x*(1+.4f*a.y*a.y))
               +lateral*(.032f*a.y*(1+.42f*a.x*a.x));
    };
    skin(g,spar,18,8,beam);
    skin(g,trim,18,8,[&](float u,float v){return beam(u,v)-lateral*.046f;},true);
    for (float edge : {0.f,1.f}) {
        skin(g,cast,18,2,[&](float u,float v){return beam(u,edge)-lateral*(v*.046f);},edge==0);
        skin(g,spar,8,2,[&](float u,float v){return beam(edge,u)-lateral*(v*.046f);},edge==1);
    }
    bend(g,cast,.006f,13,[&](float t){return beam(t,.79f);});
    const V3 spindle{-.1f,.137f,.41f};
    g.cone(spindle-.046f*lateral,spindle+.041f*lateral,.053f,.044f,spar,14);
    g.tube(spindle+.041f*lateral,spindle+.048f*lateral,.029f,satin,12);
    g.tube(spindle+.048f*lateral,spindle+.049f*lateral,.019f,ink,8);
    screw(g,beam(.21f,.637f),lateral,.012f);
    screw(g,beam(.55f,.474f),lateral,.010f);
    // Flexible inlet trunks run above the cylinder head.
    bend(g,trim,.042f,10,[](float t){
        return bezier({.688f,.151f,.784f},{.59f,.205f,.763f},
                      {.417f,.185f,.722f},{.272f,.082f,.751f},t);
    },Up,9);
    bend(g,spar,.009f,9,[](float t){
        return bezier({.449f,.044f,.887f},{.512f,.134f,.885f},
                      {.619f,.17f,.851f},{.647f,.172f,.923f},t);
    });
}

void cooling(Geo g) {
    auto core=[](float u,float v){
        return V3{.330f+.090f*v-.061f*u*u,u*(.161f+.034f*v),.328f+.330f*v};
    };
    skin(g,ink,8,4,core);
    skin(g,spar,8,3,[&](float u,float v){return core(u,v)-fore*.042f;},true);
    for (float edge : {0.f,1.f}) {
        skin(g,cast,8,1,[&](float u,float v){return core(u,edge)-fore*(.042f*v);},edge==0);
        bend(g,cast,.011f,8,[&](float t){return core(t,edge);});
    }
    for (int i=1;i<=20;++i) {
        skin(g,cast,6,1,[&](float u,float v){return core(u,(i+.235f*v)/21.f)+fore*.0012f;});
    }
    for (int i=1;i<=4;++i) {
        const float t=i*.2f;
        g.tube(core(t,0),core(t,1),.003f,spar,5,false);
    }
    g.cone(core(1,0)-fore*.016f,core(1,1)-fore*.016f,.021f,.028f,cast,8);
    bend(g,rubber(),.016f,8,[](float t){
        return bezier({.326f,.19f,.614f},{.203f,.199f,.665f},
                      {.269f,.175f,.468f},{.135f,.149f,.41f},t);
    });
}

void headers(Geo g) {
    for (float y : {.040f,.120f}) {
        auto pipe=[&](float t) {
            if (t<.5f)
                return bezier({.207f,y,.567f},{.333f,y,.54f},{.272f,.8f*y,.384f},{.256f,.77f*y,.30f},2*t);
            return bezier({.256f,.77f*y,.30f},{.240f,.74f*y,.216f},
                          {.170f,.68f*y,.183f},{.069f,.60f*y,.184f},2*t-1);
        };
        bend(g,hot,.020f,16,pipe,lateral,8);
        g.tube(pipe(.01f),pipe(.056f),.026f,satin,9);
        g.tube(pipe(.34f),pipe(.364f),.0215f,steel(0x736451),9,false);
        g.cone(pipe(1),{-.036f,.055f,.185f},.021f,.030f,hot,8);
    }
    g.tube({-.028f,.055f,.185f},{-.137f,.055f,.197f},.031f,hot,9);
    g.cone({-.105f,.055f,.196f},{-.205f,0,.198f},.037f,.051f,cast,10);
}

void engine(Geo g) {
    const V3 axis=unit(V3{.14f,0,.36f});
    g.ellipsoid({.027f,0,.431f},{.196f,.165f,.147f},spar,14,8);
    g.ellipsoid({.089f,0,.326f},{.127f,.119f,.092f},cast,12,6);
    for (int i=0;i<4;++i) {
        const float y=.080f*(i-1.5f);
        const V3 p{.063f,y,.425f};
        g.tube(p,p+.18f*axis,.052f,cast,8);
        g.cone(p+axis*.146f,p+axis*.202f,.055f,.051f,spar,8);
        g.cone(p+axis*.198f,p+axis*.285f,.031f,.036f,trim,8);
        g.tube(p+axis*.235f,p+axis*.246f,.035f,satin,8,false);
    }
    for (float z : {.57f,.63f})
        g.tube({.143f,-.154f,z},{.143f,.154f,z},.060f,spar,10);
    g.ellipsoid({.16f,0,.729f},{.166f,.14f,.082f},trim,12,6);
    // Wide clutch cover on the right, smaller generator and starter on the left.
    for (float side : {-1.f,1.f}) {
        const V3 out=side*lateral;
        const bool clutch=side>0;
        const V3 hub{clutch?.004f:.067f,side*.133f,clutch?.466f:.447f};
        const float r=clutch?.101f:.083f;
        g.cone(hub-.031f*out,hub+.041f*out,r*1.05f,r,spar,16);
        g.cone(hub+.041f*out,hub+.062f*out,r*.90f,r*.74f,steel(0x292d32),16);
        g.torus(hub+.062f*out,out,r*.66f,.004f,cast,16,5);
        g.cone(hub+.062f*out,hub+.070f*out,r*.38f,r*.30f,spar,12);
        for (int i=0;i<8;++i) {
            const V2 a=dir(Tau*i/8+.175f);
            const V3 spoke{a.x,0,a.y};
            screw(g,hub+.042f*out+r*.952f*spoke,out,.0065f);
            if (i%2==0) g.tube(hub+.067f*out+r*.305f*spoke,hub+.062f*out+r*.667f*spoke,.003f,cast,5);
        }
        const V3 pump=hub+.086f*Up-.051f*fore;
        g.tube(pump,pump+.044f*out,.031f,cast,10);
        screw(g,pump+.044f*out,out,.011f);
    }
}

void silencer(Geo g,V3 tip,float radius) {
    // Section normal to the silencer axis, from the collector to the outlet.
    // A broad flat inner wall clears the tire as the can rises past the hub.
    const V3 start{-.354f,.18f,.314f},axis=unit(tip-start);
    const V3 across=unit(cross(axis,Up)),high=cross(across,axis);
    auto can=[&](float t,float v) {
        const V2 a=dir(Tau*v);
        const float w=section(t,{{0,.032f},{.23f,.063f},{.44f,.078f},{.82f,.078f},{.96f,.052f},{1,.042f}});
        const float h=section(t,{{0,.035f},{.29f,.095f},{.46f,.112f},{.82f,.108f},{.95f,.066f},{1,.042f}});
        const float flat=section(t,{{0,0},{.34f,.32f},{.84f,.30f},{1,0}});
        const V3 center=lerp(start,tip,t)-Up*(.044f*std::sin(Pi*t));
        return center+across*(w*a.x*(1+flat*a.y*a.y))+high*(h*a.y*(1+flat*a.x*a.x));
    };
    skin(g,steel(0x24262c,.41f),13,16,[&](float u,float v){return can(.815f*u,v);});
    skin(g,satin,6,16,[&](float u,float v){return can(.815f+.185f*u,v);});
    for (float t : {.03f,.815f,.965f})
        bend(g,polished,.0026f,16,[&](float v){return can(t,v);},axis);
    g.tube(tip-.048f*axis,tip,radius,ink,14);
    g.torus(tip,axis,radius+.0035f,.0045f,polished,16,5);
    bend(g,hot,.032f,11,[&](float t){
        return bezier({-.194f,0,.201f},{-.291f,.048f,.221f},
                      {-.263f,.168f,.256f},start,t);
    },Up,10);
    g.cone(start-.016f*axis,start+.024f*axis,.034f,.043f,satin,10);
    auto guard=[&](float u,float v) {
        const float t=.075f+u*(.235f+.128f*v)+.058f*v;
        return can(t,.913f+.213f*v)+lateral*(.008f+.026f*v*(1-v));
    };
    skin(g,polished,9,6,guard);
    for (float t : {.54f,.715f})
        skin(g,trim,5,1,[&](float u,float v){return guard(.51f+.414f*u,t+.052f*v)+lateral*.002f;});
    screw(g,guard(.27f,.53f),lateral,.010f);
    const V3 lug=can(.44f,.237f),mount{-.426f,.121f,.704f};
    g.beam(lug,mount,.024f,.020f,spar);
    g.beam(lug,mount+V3{.108f,0,-.064f},.019f,.018f,spar);
    screw(g,lug+lateral*.011f,lateral,.009f);
}
} // namespace

void gsxr(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    Mesh right;
    Geo side{right};
    saddleAndTank(side,paint);
    tailCowl(side,paint);
    tailLamp(side);
    hanger(side,s.plate);
    nose(side,paint);
    mirrors(side);
    fairing(side,paint);
    belly(side);
    chassis(side);
    cooling(side);
    headers(side);
    mirrorBody(g,right);

    const Frame stem=bikeHeadstock(s);
    g.tube(stem.origin-.213f*stem.z,stem.origin-.028f*stem.z,.057f,spar,12);
    fuelCap(g);
    engine(g);
    silencer(g,s.tailpipe,s.outlet);
}

void gsxrLamps(Geo g,Mat brake,bool) {
    skin(g,brake,32,3,[](float u,float v){
        const float t=2*u-1;
        V3 p=lens(std::abs(t),.54f+.478f*v);
        if (t<0) p.y=-p.y;
        return p-fore*(.002f+.010f*v*(1-v));
    },true);
}
} // namespace night

#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat carbon{0x21252a,.29f,.36f}, black{0x0b0d11,.22f,.19f}, shade{0x060709,.86f};
constexpr Mat joint=rubber(0x101115), satin=steel(0x53585e,.33f), alloy=steel(0xbec3c7,.22f);
constexpr Mat blue=glass(0x142431), white=lit(0xecf8ff,5.f), ruby{0x630c10,.16f,.29f};
constexpr V3 rightward{0,1,0}, ahead{1,0,0};
constexpr float axle=1.3895f, span=.4095f, sill=.137f, rear=-2.06f, front=2.025f;
constexpr float hoop=-.65f, pillar=.88f, hinge=1.005f;

// Ridges on the two sides of the long, low wedge.
V3 shoulder(float x) {
    float y=section(x,{{rear,.962f},{-1.82f,1.f},{-axle,1.0165f},{-.98f,1.005f},
        {-.46f,.956f},{.34f,.922f},{.98f,.986f},{axle,1.001f},{1.82f,.996f},{front,.978f}});
    float z=section(x,{{rear,.811f},{-1.86f,.887f},{-axle,.928f},{-.98f,.877f},{hoop,.818f},
        {-.22f,.751f},{.63f,.694f},{.98f,.736f},{axle,.786f},{1.695f,.738f},{front,.611f}});
    return {x,y,z};
}

template<class Curve>
void seam(Geo g,int steps,Curve p,float radius=.003f,Mat finish=joint) {
    V3 a=p(0.f);
    for(int i=1;i<=steps;++i) {
        V3 b=p(float(i)/steps);
        g.tube(a,b,radius,finish,4,false);
        a=b;
    }
}

// The low crease runs out well inboard of the headlamp brow.
V3 lid(float u,float v) {
    float x=lerp(1.15f-.145f*v*v,2.535f-.08f*v*v,u);
    float y=v*lerp(.6f,.35f,u);
    float z=lerp(.817f-.023f*v*v,.436f+.007f*v*v,u);
    z+=u*(1-u)*(.247f+.061f*v*v-.068f*smooth(.56f,1.f,v));
    return {x,y,z};
}

void luggage(Geo g,Geo panel,Mat paint,bool separate) {
    const auto liner=[](float u,float v){return lid(u,v)-Up*(.023f+.012f*u*(1-u));};
    skin(panel,paint,22,12,lid);
    skin(panel,carbon,11,6,liner,true);
    skin(panel,joint,22,1,[&](float u,float v){return lerp(lid(u,1),liner(u,1),v);});
    seam(panel,22,[](float u){return lid(u,1);});
    for(float k:{0.f,1.f}) {
        skin(panel,black,12,1,[&](float u,float v){return lerp(lid(k,u),liner(k,u),v);},k>0);
        seam(panel,12,[&](float u){return lid(k,u);});
    }
    if(!separate) return;
    const auto well=[](float u,float v){return V3{lerp(1.401f,2.098f,u),.335f*v,.297f};};
    skin(g,shade,2,2,well);
    skin(g,joint,22,1,[&](float u,float v){return lerp(lid(u,1),liner(u,1),v)-rightward*.002f;},true);
    skin(g,carbon,22,2,[&](float u,float v){return lerp(liner(u,1),well(u,1),v);},true);
    for(float k:{0.f,1.f}) {
        skin(g,joint,12,1,[&](float u,float v){
            return lerp(lid(k,u),liner(k,u),v)+ahead*(k==0?.002f:-.002f);
        },k==0);
        skin(g,carbon,12,2,[&](float u,float v){return lerp(liner(k,u),well(k,u),v);},k==0);
        seam(g,12,[&](float u){return liner(k,u);},.011f);
    }
    seam(g,22,[&](float u){return liner(u,1);},.011f);
}

V3 screen(float u,float v) {
    return {lerp(1.08f-.20f*v*v,.148f-.097f*v*v,u)+.055f*u*(1-u),
            v*lerp(.755f,.557f,u),lerp(.817f-.043f*v*v,1.146f-.028f*v*v,u)+.13f*u*(1-u)};
}

V3 roof(float u,float v) {
    V3 p=lerp(V3{hoop,.567f*v,1.118f-.032f*v*v},screen(1,v),u);
    p.z+=.102f*u*(1-u)-.012f*smooth(.38f,.49f,v)*smooth(.63f,.52f,v)*std::sin(Pi*u);
    return p;
}

V3 belt(float x) {
    float u=(x-hoop)/(pillar-hoop);
    return {x,lerp(.792f,.755f,u)+.113f*u*(1-u),lerp(.913f,.774f,u)-.085f*u*(1-u)};
}

// The top and front edges of the side light follow the roof rail and A-pillar.
V3 sideLight(float u,float v) {
    V3 a=roof(u,1),b=screen(v,1);
    V3 p=lerp(belt(lerp(hoop,pillar,u)),a,v);
    p+=(b-lerp(belt(pillar),roof(1,1),v))*u;
    p.y+=.075f*v*(1-v)*(1-u);
    return p;
}

void canopy(Geo g,Mat paint) {
    skin(g,blue,14,14,screen,true);
    skin(g,paint,11,16,roof);
    skin(g,blue,16,6,sideLight,true);
    seam(g,14,[](float u){return screen(0,u);},.011f,black);
    seam(g,14,[](float u){return screen(1,u);},.012f,black);
    seam(g,16,[](float u){return sideLight(u,0);},.011f,black);
    seam(g,10,[](float v){return sideLight(0,v);},.025f,black);
    seam(g,8,[](float v){return sideLight(.26f,v);},.013f,black);
    // Carry a painted rail continuously around the corner of the screen.
    for(bool top:{false,true}) {
        const auto arc=[&](float u){return top?roof(u,1):screen(u,1);};
        seam(g,14,arc,.024f,black);
        skin(g,paint,14,6,[&](float u,float v){
            float a=lerp(-.08f,1.64f,v);
            return arc(u)+.035f*rightward*std::cos(a)+.025f*Up*std::sin(a);
        },top);
    }
    // Narrow deck between the windscreen and the detachable lid.
    skin(g,paint,4,14,[](float u,float v){
        V3 p=lerp(screen(0,v),lid(0,v),u);
        p.z+=.009f*u*(1-u);
        return p;
    });
    skin(g,blue,5,9,[](float u,float v){
        return lerp(V3{hoop,.511f*v,.878f},roof(0,.9f*v),u);
    });
    skin(g,black,5,1,[](float u,float v){
        return lerp(lerp(V3{hoop,.511f,.878f},roof(0,.9f),u),sideLight(0,u),v);
    });
    seam(g,9,[](float v){return V3{hoop,.511f*v,.878f};},.01f,black);
    g.quad({hoop,0,sill},{hoop,0,.878f},{hoop,.511f,.878f},{hoop,.511f,sill},shade);
    g.quad({hoop,.511f,sill},{hoop,.511f,.878f},belt(hoop),{hoop,.792f,sill},shade);
}

V3 wing(float x,float v) {
    const V3 rim=shoulder(x);
    if(x>=hinge) {
        float u=(x-hinge)/(front-hinge);
        V3 a=lid(u,1);
        V3 p=lerp(a,rim,v);
        float fold=smooth(.008f,.79f,u)*smooth(1.12f,.82f,u);
        float rise=section(v,{{0,0},{.18f,-.009f},{.61f,.029f},{.83f,.034f},{1,0}});
        p.z+=rise+fold*(.085f*smooth(.05f,.59f,v)-.085f*smooth(.75f,1,v));
        p.z+=smooth(.74f,1,u)*.047f*smooth(.16f,.83f,v)*smooth(1,.83f,v);
        return p;
    }
    V3 inner=x<pillar?belt(x):lerp(screen(0,1),lid(0,1),(x-pillar)/(hinge-pillar));
    V3 p=lerp(inner,rim,v);
    p.z+=lerp(.12f*v*(1-v),section(v,{{0,0},{.18f,-.009f},{.61f,.029f},{.83f,.034f},{1,0}}),
              smooth(.62f,hinge,x));
    return p;
}

void frontWings(Geo g,Mat paint) {
    skin(g,paint,18,6,[](float u,float v){return wing(lerp(hoop,pillar,u),v);});
    skin(g,paint,3,6,[](float u,float v){return wing(lerp(pillar,hinge,u),v);});
    skin(g,paint,22,12,[](float u,float v){return wing(lerp(hinge,front,u),v);});
    seam(g,9,[](float u){return wing(lerp(pillar,.985f,u),u);});
}

void mirror(Geo g,Mat paint) {
    const V3 base{.799f,.797f,.786f}, knee{.694f,.885f,.873f};
    g.cone(base,knee,.027f,.019f,black,6);
    g.cone(knee,{.593f,.989f,.882f},.019f,.027f,carbon,6);
    const auto housing=[](float u,float v){
        float a=Tau*v, c=std::cos(a), s=std::sin(a), r=.32f+.68f*std::sin(1.89f*u);
        float y=.131f*c*r;
        return V3{.693f-.163f*u-.24f*y,1.002f+y,.902f+r*.063f*s+.08f*y-.012f*u};
    };
    skin(g,paint,7,9,[&](float u,float v){return housing(u,.5f*v);});
    skin(g,black,7,9,[&](float u,float v){return housing(u,.5f+.5f*v);});
    for(float k:{0.f,1.f}) {
        V3 center=(housing(k,0)+housing(k,.5f))*.5f;
        for(int i=0;i<18;++i) {
            V3 a=housing(k,float(i)/18),b=housing(k,float(i+1)/18);
            if(k==0) g.tri(center,a,b,paint);
            else {
                V3 c=lerp(a,center,.13f)+ahead*.006f,d=lerp(b,center,.13f)+ahead*.006f;
                g.quad(a,c,d,b,carbon);
                g.tri(center,d,c,glass(0x8495a2));
            }
        }
    }
    seam(g,7,[&](float u){return housing(.59f,.005f+.09f*u);},.004f,lit(0xff932e,.7f));
}

// An uninterrupted shoulder above each arch, with a rolled flange and a dark tub.
V3 flank(float x,float z) {
    V3 p=shoulder(x);
    float t=sat((p.z-z)/(p.z-sill));
    p.y+=.012f*std::sin(Pi*t)*smooth(1.0165f,1.f,p.y)-.031f*t*t;
    p.z=z;
    return p;
}

void wheelArch(Geo g,bool fore,Mat paint) {
    const float hub=fore?axle:-axle,r=fore?.34675f:.3702f;
    const auto edge=[&](float t){
        float a=Pi*t;
        return flank(hub-span*std::cos(a),r+(r+.041f)*std::sin(a));
    };
    const auto wall=[&](float u,float v){
        V3 a=edge(u);
        return flank(a.x,lerp(shoulder(a.x).z,a.z,v));
    };
    skin(g,paint,30,4,wall);
    const auto lining=[&](auto path,int n) {
        auto lip=[&](float t){V3 p=path(t);return p+.012f*unit(V3{hub-p.x,0,r-p.z})-rightward*.006f;};
        auto inner=[&](float t){V3 p=lip(t);p.y=fore?.591f:.643f;return p;};
        skin(g,paint,n,1,[&](float u,float v){return lerp(path(u),lip(u),v);});
        skin(g,joint,n,1,[&](float u,float v){return lerp(lip(u),inner(u),v);});
        for(int i=0;i<n;++i)
            g.tri({hub,inner(0).y,r},inner(float(i)/n),inner(float(i+1)/n),shade);
    };
    lining(edge,30);
    for(float k:{0.f,1.f}) {
        lining([&](float t){return flank(edge(k).x,lerp(sill,r,k==0?t:1-t));},3);
    }
    float y=fore?.591f:.643f;
    g.quad({hub-span,y,r},{hub+span,y,r},{hub+span,y,sill},{hub-span,y,sill},shade);
    // Close the belly between the tubs without bridging the wheel apertures.
    float a=fore?hub+span:rear,b=fore?front:hub-span;
    g.quad({hub-span,0,.118f},{hub-span,y,.118f},{hub+span,y,.118f},{hub+span,0,.118f},black);
    g.quad({hub-span,y,.118f},{hub-span,y,sill},{hub+span,y,sill},{hub+span,y,.118f},joint);
    skin(g,carbon,6,1,[&](float u,float v){
        float x=lerp(a,b,u);
        return lerp(flank(x,sill),V3{x,.912f,.114f},v);
    });
    skin(g,paint,6,8,[&](float u,float v){
        float x=lerp(a,b,u);
        return flank(x,lerp(shoulder(x).z,sill,v));
    });
}

// Door tuck and intake are cut along the same zigzag. The return goes into the
// duct, while the thin outer blade projects forward above the lower sill.
float slash(float v) {
    return v<.26f?lerp(-.913f,-.129f,v/.26f):lerp(-.129f,-.568f,(v-.26f)/.74f);
}

V3 door(float x,float v) {
    V3 p=flank(x,lerp(shoulder(x).z,sill,v));
    float strength=smooth(-.98f,-.45f,x)*smooth(.98f,.72f,x);
    float waist=smooth(-.9f,-.3f,x)*smooth(.98f,.94f,x);
    float fold=.275f+.067f*x;
    p.y-=strength*section(v,{{0,0},{fold,.024f},{.72f,.091f},{.855f,.058f},{1,0}});
    p.y+=waist*.021f*smooth(.06f,fold,v)*smooth(.67f,fold,v);
    return p;
}

void sides(Geo g,Mat paint) {
    for(bool f:{false,true}) wheelArch(g,f,paint);
    const auto opening=[](float v){return door(slash(v),v);};
    const auto throat=[&](float v){
        V3 p=opening(v);
        float depth=std::sin(Pi*v);
        return p+V3{-.196f,-.097f,0}*depth;
    };
    const auto blade=[&](float v){
        V3 a=throat(v);
        float depth=std::sin(Pi*v);
        return a+V3{.063f,.172f,.009f}*depth;
    };
    for(bool lower:{false,true}) {
        float a=lower?.26f:0.f,b=lower?1.f:.26f;
        int n=lower?10:5;
        const auto t=[&](float v){return lerp(a,b,v);};
        skin(g,paint,16,n,[&](float u,float v){return door(lerp(slash(t(v)),.98f,u),t(v));});
        skin(g,shade,3,n,[&](float u,float v){return lerp(throat(t(v)),opening(t(v)),u);});
        skin(g,carbon,2,n,[&](float u,float v){return lerp(blade(t(v)),throat(t(v)),u);},true);
        skin(g,paint,8,n,[&](float u,float v){
            V3 p=lerp(door(-.98f,t(v)),blade(t(v)),u);
            p.y+=.038f*std::sin(Pi*u)*std::sin(Pi*t(v));
            if(!lower) {
                V3 root=lerp(shoulder(-.98f),shoulder(slash(0)),u);
                p+=(shoulder(root.x)-root)*(1-v);
                p.z+=.09f*u*(1-u)*std::sin(Pi*v);
            }
            return p;
        });
        seam(g,n,[&](float v){return blade(t(v));},.009f,black);
        seam(g,n,[&](float v){return opening(t(v));},.004f);
    }
    for(float v:{.34f,.48f,.62f,.76f}) {
        g.beam(lerp(throat(v),opening(v),.05f),lerp(throat(v),opening(v),.88f),.012f,.013f,carbon);
    }
    // Scissor door shut line, flush handle and the forward kick of the rocker.
    seam(g,10,[](float u){return door(lerp(.979f,.686f,u),.81f*u);});
    seam(g,13,[](float u){return door(lerp(slash(.81f),.686f,u),.81f);});
    seam(g,6,[](float u){return door(lerp(-.456f,-.307f,u),.141f+.023f*u);},.014f,black);
    seam(g,6,[](float u){return door(lerp(-.448f,-.318f,u),.146f+.023f*u)+rightward*.007f;},.008f,paint);
    const auto lip=[](float u,float v){
        float x=lerp(-.98f,.98f,u);
        float height=.875f-.46f*smooth(.814f,.975f,u);
        V3 p=door(x,lerp(height,1.f,v));
        p.y+=.034f*std::sin(Pi*v)+.019f*v;
        return p;
    };
    skin(g,paint,26,4,lip);
    skin(g,carbon,26,2,[&](float u,float v){return lip(u,1)+V3{0,.012f*v,-.031f*v};});
    skin(g,black,26,2,[&](float u,float v){
        V3 p=lip(u,1)+V3{0,.012f,-.031f};
        return lerp(p,V3{p.x,0,.118f},v);
    });
}

// The aft edge of the stowed wing wraps over the exhaust and both light cavities.
V3 trailing(float v) {
    return {section(v,{{0,-2.361f},{.126f,-2.38f},{.38f,-2.364f},{.75f,-2.254f},{.92f,-2.144f},{1,rear}}),
            .962f*v,section(v,{{0,.798f},{.16f,.844f},{.31f,.839f},{.45f,.789f},{.79f,.794f},{.94f,.843f},{1,.811f}})};
}

constexpr float deckEnd=-1.823f;
V3 rail(float x) {
    float t=(x-deckEnd)/(hoop-deckEnd);
    return {x,section(t,{{0,.287f},{.22f,.436f},{.78f,.481f},{1,.511f}}),
        section(t,{{0,.887f},{.23f,.935f},{.65f,1.009f},{1,1.048f}})};
}

V3 deckEdge(float v) {
    V3 a=rail(deckEnd);
    if(v<=.3f) return {a.x,a.y*v/.3f,a.z-.014f*(1-v/.3f)};
    float t=(v-.3f)/.7f;
    return lerp(a,shoulder(deckEnd),t)+Up*(.038f*std::sin(Pi*t));
}

void deck(Geo g,Mat paint) {
    const auto spoiler=[](float u,float v){
        V3 p=lerp(trailing(v),deckEdge(v),u);
        p.z+=u*(1-u)*(.077f-.057f*smooth(.24f,.73f,v));
        p.y+=.012f*u*(1-u)*v;
        if(v>.77f) {
            V3 a=lerp(shoulder(rear),shoulder(deckEnd),u);
            p+=(shoulder(a.x)-a-V3{0,.012f,.077f-.057f}*(u*(1-u)))*smooth(.77f,1,v);
        }
        return p;
    };
    skin(g,paint,8,30,spoiler);
    seam(g,23,[&](float u){return spoiler(.488f+.24f*smooth(.45f,.95f,u),u);});
    const auto buttress=[](float u,float v){
        float x=lerp(deckEnd,hoop,u);
        V3 a=rail(x),b=shoulder(x);
        V3 p=lerp(a,b,v);
        p.z+=.038f*std::sin(Pi*v)+std::sin(Pi*u)*section(v,{{0,0},{.19f,.014f},
               {.35f,-.055f},{.543f,-.114f},{.78f,.019f},{1,0}});
        V3 end=lerp(rail(hoop),shoulder(hoop),v)+Up*(.038f*std::sin(Pi*v));
        V3 join=v<.5f?lerp(rail(hoop),belt(hoop),2*v):wing(hoop,2*v-1);
        return p+(join-end)*u*u;
    };
    skin(g,paint,18,12,buttress);
    for(float v:{.32f,.67f}) {
        seam(g,12,[&](float u){return buttress(.08f+.75f*u,v);},.003f,carbon);
    }
    // Open air below each flying fin, over a recessed vent in the haunch.
    skin(g,black,10,3,[&](float u,float v){
        return buttress(.24f+.66f*u,.325f+.3f*v)+Up*.004f;
    });
    const auto bridge=[&](float u,float v){
        V3 a=buttress(.076f+.924f*u,.23f+.23f*v);
        V3 b=lerp(roof(0,.9f),belt(hoop),v);
        return a+(b-buttress(1,.23f+.23f*v))*(u*u)+Up*(.053f*std::sin(Pi*u));
    };
    skin(g,paint,14,4,bridge);
    skin(g,carbon,14,3,[&](float u,float v){return bridge(u,v)-Up*.022f;},true);
    for(float k:{0.f,1.f})
        skin(g,paint,14,1,[&](float u,float v){return bridge(u,k)-Up*(.022f*v);},k==0);
}

void engine(Geo g) {
    const auto channel=[](float u,float v) {
        V3 p=rail(lerp(deckEnd,hoop,u));
        return lerp(V3{p.x,.196f,.743f},p,v);
    };
    skin(g,black,18,4,channel);
    skin(g,shade,5,2,[](float u,float v){return V3{lerp(deckEnd,hoop,u),.196f*v,.743f};});
    skin(g,carbon,2,6,[](float u,float v){return lerp(V3{deckEnd,.196f*v,.743f},deckEdge(.3f*v),u);},true);
    seam(g,18,[&](float u){return channel(u,1);},.012f,carbon);
    seam(g,12,[&](float u){return channel(u,.17f);},.008f,satin);
    for(int i=0;i<5;++i) {
        float t=.27f+.144f*i;
        skin(g,carbon,2,4,[&](float u,float v){
            return channel(t+.035f*u+.051f*v,.17f+.784f*v)+Up*(.008f+.027f*u);
        });
        seam(g,4,[&](float v){return channel(t+.035f+.051f*v,.17f+.784f*v)+Up*.035f;},.006f,satin);
    }
    // Paired intake plenums, six runners per bank and a central spine.
    const auto bank=[](float u,float v){
        float end=smooth(0,.143f,u)*smooth(1,.872f,u);
        float z=section(v,{{0,.838f},{.16f,.944f},{.32f,.966f},{.73f,.959f},{.91f,.931f},{1,.79f}});
        return V3{lerp(-1.448f,-.703f,u),.014f+(.123f+.073f*end)*v,z-.095f*(1-end)+.03f*u};
    };
    skin(g,carbon,15,10,bank);
    for(float k:{0.f,1.f}) {
        skin(g,satin,10,1,[&](float u,float v){
            V3 a=bank(k,u);return lerp(a,V3{a.x,a.y,.743f},v);
        },k>0);
    }
    for(float v:{.25f,.77f}) seam(g,14,[&](float t){return bank(t,v);},.007f,alloy);
    for(int i=0;i<6;++i) {
        float u=.165f+.134f*i;
        V3 a=bank(u,.88f);
        g.cone(a,a+V3{-.032f,.087f,-.123f},.033f,.043f,satin,8);
        g.tube(bank(u,.317f),bank(u,.643f),.005f,satin,5);
        g.tube(bank(u,.75f),bank(u,.75f)+Up*.009f,.007f,alloy,6);
    }
    g.beam({-1.43f,.008f,.827f},{-.659f,.008f,.93f},.016f,.044f,black);
    g.beam({-1.583f,.128f,.783f},{-.66f,.265f,.946f},.03f,.023f,satin);
    for(int i=0;i<4;++i) {
        float x=-1.757f+.074f*i;
        g.quad({x,0,.856f},{x+.051f,0,.824f},{x+.051f,.168f,.824f},{x,.168f,.856f},carbon);
        g.beam({x,0,.856f},{x,.168f,.856f},.009f,.012f,satin);
    }
}

// The leading edge splits into three around each projector. Keep the black
// lamp shelf, radiator tunnel and painted outer cheek as separate surfaces.
void frontMask(Geo g,Mat paint) {
    const auto brow=[](float v){return wing(front,.886f*v);};
    constexpr V3 fork{2.185f,.829f,.46f},tip{2.087f,.91f,.273f};
    V3 peak=brow(1);
    const auto ledge=[&](float v){return lerp(V3{2.472f,.348f,.394f},fork,v);};
    skin(g,paint,12,2,[](float u,float v){
        return lerp(lid(1,u),V3{2.538f-.066f*u*u,.348f*u,.387f+.007f*u},v);
    },true);
    const auto socket=[&](float u,float v){
        return lerp(ledge(u),brow(u),v)-ahead*(.107f*std::sin(Pi*u)*std::sin(Pi*v));
    };
    skin(g,black,14,4,socket);
    seam(g,12,brow,.009f,black);
    // A shallow wedge under the brow carries the wide, slightly flattened optic.
    const auto shelf=[&](float u,float v){
        return socket(.47f+.44f*u,lerp(.57f-.26f*u,.75f+.09f*u,v))+ahead*.018f;
    };
    skin(g,blue,8,4,shelf);
    seam(g,8,[&](float u){return shelf(u,0);},.004f,satin);
    constexpr V3 lamp{2.165f,.758f,.574f};
    g.cone(lamp-ahead*.081f,lamp,.069f,.057f,black,14);
    g.cone(lamp,lamp+ahead*.007f,.054f,.047f,satin,16);
    g.torus(lamp+ahead*.007f,ahead,.044f,.003f,alloy,16,4);
    g.ellipsoid(lamp+ahead*.006f,{.012f,.041f,.037f},blue,14,5);
    g.ellipsoid(lamp+ahead*.015f,{.011f,.035f,.028f},white,14,5);
    const auto cheek=[&](float u){
        if(u<.35f) return lerp(peak,fork,u/.35f);
        if(u<.7f) return lerp(fork,tip,(u-.35f)/.35f);
        return lerp(tip,V3{2.117f,.855f,.159f},(u-.7f)/.3f);
    };
    skin(g,paint,20,4,[&](float u,float v){
        V3 a=cheek(u),b=flank(front,lerp(.611f,sill,u));
        V3 p=lerp(a,b,v);
        p.y+=.04f*v*(1-v)*std::sin(Pi*u);
        p+=(wing(front,.886f+.114f*v)-lerp(peak,shoulder(front),v))*smooth(.35f,0,u);
        return p;
    });
    // Main cooling intakes have turned-in lips and recessed vertical splitters.
    constexpr V3 low{2.117f,.855f,.159f},knee{2.375f,.549f,.157f},chin{2.451f,.346f,.341f};
    const std::array<V3,6> rim{{ledge(0),chin,knee,low,tip,fork}};
    const auto back=[](V3 a){return lerp(a,V3{2.19f,.659f,.306f},.16f)-ahead*.114f;};
    for(std::size_t i=0;i<rim.size();++i) {
        V3 a=rim[i],b=rim[(i+1)%rim.size()];
        g.quad(a,b,back(b),back(a),carbon);
        g.tri(back(a),back(b),{2.128f,.644f,.305f},shade);
    }
    for(int i=0;i<4;++i) {
        float t=.162f+.222f*i;
        V3 a=lerp(knee,low,t)-ahead*.039f,b=ledge(.475f+.513f*t)-ahead*.055f;
        g.beam(a,b,.021f,.021f,carbon);
        g.quad(a,b,b-ahead*.079f,a-ahead*.079f,black);
    }
    for(int i=0;i<3;++i) {
        float t=.28f+.265f*i;
        g.beam(lerp(knee,chin,t)-ahead*.089f,lerp(low,fork,t)-ahead*.077f,.014f,.012f,carbon);
    }
    g.cone({2.327f,.46f,.331f},{2.401f,.46f,.331f},.056f,.042f,black,8);
    g.tube({2.401f,.46f,.331f},{2.406f,.46f,.331f},.028f,glass(),10);
    const std::array<V3,5> lip{{{2.567f,0,.142f},{2.508f,.335f,.142f},
        {2.386f,.538f,.136f},{2.133f,.881f,.136f},flank(front,sill)}};
    const std::array<V3,5> top{{{2.526f,0,.348f},chin,knee,low,low}};
    g.quad({2.526f,0,.348f},chin,ledge(0),{2.538f,0,.387f},black);
    for(int i=0;i<4;++i) {
        V3 a=lip[i],b=lip[i+1];
        if(i==0) g.quad(a,b,top[1],top[0],shade);
        else if(i==3) g.tri(a,b,low,paint);
        else g.quad(a,b,top[i+1],top[i],paint);
        V3 c=b-Up*.031f,d=a-Up*.031f;
        g.quad(d,c,b,a,carbon);
        g.quad(c,d,{1.799f,a.y,.118f},{1.799f,b.y,.118f},black);
    }
    for(float z:{.189f,.235f,.281f,.317f})
        g.beam({2.566f-.186f*(z-.142f),0,z},{2.506f-.21f*(z-.142f),.326f,z},.017f,.009f,carbon);
    for(V3 a:{ledge(.175f),peak,tip}) {
        g.beam(fork,a,.036f,.03f,black);
        g.tube(fork+ahead*.017f,a+ahead*.017f,.013f,satin,6);
        g.cone(fork+ahead*.026f,a+ahead*.026f,.0095f,.0068f,white,6);
    }
}

// The return inside each exhaust continues all the way to a dark baffle.
// The doubled corners put a short bevel on each vertex of the flattened hexagon.
void exhaust(Geo g) {
    constexpr std::array<V2,6> points{{{-.139f,0},{-.087f,.053f},{.084f,.053f},
                                       {.139f,0},{.084f,-.053f},{-.087f,-.053f}}};
    const auto corner=[&](int i,float x,float scale){
        int j=(i/2)%6;
        V2 a=lerp(points[j],points[(j+(i%2?1:5))%6],.105f)*scale;
        return V3{x,.177f+a.x,.736f+a.y};
    };
    const auto ring=[&](float x,float a,float y,float b,Mat m){
        for(int i=0;i<12;++i)
            g.quad(corner(i,x,a),corner(i+1,x,a),corner(i+1,y,b),corner(i,y,b),m);
    };
    ring(-2.193f,1.25f,-2.356f,1.21f,black);
    ring(-2.356f,1.21f,-2.38f,1.077f,satin);
    ring(-2.38f,1.077f,-2.38f,.965f,alloy);
    ring(-2.38f,.965f,-2.354f,.925f,steel(0x725b45,.38f));
    ring(-2.354f,.925f,-2.185f,.835f,shade);
    for(int i=0;i<12;++i)
        g.tri({-2.186f,.177f,.736f},corner(i,-2.186f,.835f),corner(i+1,-2.186f,.835f),shade);
}

V3 tail(float y,float z) {
    return {-2.337f+.166f*y*y+.084f*smooth(.748f,.951f,y),y,z};
}

V3 tailStem(int branch,float u) {
    constexpr V2 fork{.738f,.732f};
    V2 p=lerp(fork,branch==0?V2{.396f,.732f}:V2{.879f,branch==1?.787f:.676f},u);
    return tail(p.x,p.y)-ahead*.006f;
}

V3 shelf(float v) {
    float z=section(v,{{0,.64f},{.305f,.644f},{.476f,.693f},{.749f,.692f},{.916f,.648f},{1,.62f}});
    V3 p=tail(.962f*v,z);
    p.x+=smooth(.91f,1,v)*(rear-tail(.962f,z).x);
    return p+(flank(rear,z)-V3{rear,.962f,z})*smooth(.91f,1,v);
}

void rearMask(Geo g,Mat paint) {
    const auto socket=[](float u,float v){
        V3 p=lerp(shelf(u),trailing(u),v);
        float depth=1.f-smooth(.313f,.421f,u);
        p.x=lerp(p.x,lerp(tail(p.y,p.z).x+.022f,-2.175f,depth),smooth(0,.17f,v)*smooth(1,.821f,v)*smooth(1,.93f,u));
        return p;
    };
    skin(g,black,32,8,socket,true);
    seam(g,26,[](float u){return trailing(u);},.009f,carbon);
    for(int b=0;b<3;++b) {
        seam(g,6,[&](float u){return tailStem(b,u)+ahead*.016f;},.026f,black);
        seam(g,6,[&](float u){return tailStem(b,u)+ahead*.006f;},.015f,ruby);
    }
    exhaust(g);
    // Painted cross-member bends down into the upper surface of the diffuser.
    const auto ridge=[](float u) {
        V3 p=tail(.95f*u,section(u,{{0,.566f},{.15f,.563f},{.43f,.493f},{.85f,.478f},{1,.427f}}));
        p.x+=.021f+.078f*smooth(.38f,.93f,u);
        return lerp(p,flank(rear,.427f),smooth(.88f,1,u));
    };
    const auto valance=[&](float u,float v){
        V3 p=lerp(ridge(u),shelf(u),v);
        p.x+=.019f*std::sin(Pi*v);
        if(u>.915f) p=lerp(p,flank(rear,p.z),smooth(.915f,1,u));
        return p;
    };
    skin(g,paint,30,5,valance,true);
    seam(g,30,shelf,.005f,paint);
    // Slotted air extractors below the red forks, with an angular upper lip.
    const auto slot=[&](float u,float v){
        float x=lerp(.476f-.036f*v,.856f-.098f*v,u);
        return valance(x,lerp(.561f,.908f,v))-ahead*.005f;
    };
    skin(g,shade,10,2,slot,true);
    seam(g,10,[&](float u){return slot(u,1);},.007f,carbon);
    for(float v:{.3f,.62f})
        seam(g,7,[&](float u){return slot(u,v);},.004f,carbon);
    const auto trough=[](float u){
        V3 p=tail(.946f*u,section(u,{{0,.257f},{.418f,.256f},{.525f,.225f},{.773f,.265f},{1,.27f}}));
        p.x+=.037f+.066f*smooth(.33f,.91f,u);
        return lerp(p,flank(rear,sill),smooth(.88f,1,u));
    };
    skin(g,black,28,4,[&](float u,float v){
        V3 p=lerp(trough(u),ridge(u),v);
        p.x+=.056f*std::sin(Pi*v)*smooth(1,.88f,u);
        return p;
    },true);
    skin(g,carbon,28,4,[&](float u,float v){
        V3 p=trough(u);
        return lerp(p,V3{-1.799f,p.y,.118f},v)-Up*(.047f*std::sin(Pi*v));
    });
    seam(g,28,trough,.012f,carbon);
    for(float u:{.447f,.695f,.888f}) {
        V3 a=trough(u),b=ridge(u);
        V3 c={a.x-.033f,a.y,.129f},d={-1.813f,a.y,.115f};
        V3 e={b.x-.041f,b.y,b.z+.094f},f={a.x-.046f,a.y,a.z+.087f};
        for(float sign:{-1.f,1.f}) {
            V3 off=rightward*(sign*.008f);
            if(sign>0) {
                g.quad(c+off,f+off,b+off,d+off,carbon);
                g.tri(f+off,e+off,b+off,satin);
            } else {
                g.quad(d+off,b+off,f+off,c+off,carbon);
                g.tri(b+off,e+off,f+off,satin);
            }
        }
        g.beam(c,f,.016f,.013f,satin);
        g.beam(f,e,.016f,.013f,satin);
    }
    g.beam({-2.283f,.448f,.349f},{-2.211f,.652f,.353f},.021f,.021f,ruby);
    g.beam({-2.295f,.448f,.349f},{-2.223f,.652f,.353f},.009f,.01f,lit(0xe0130e,.48f));
    for(int i=0;i<6;++i) {
        float z=.282f+i*.042f;
        g.beam({-2.319f,0,z},{-2.279f,.389f,z},.012f,.009f,carbon);
    }
}

} // namespace

void revuelto(Geo g,const Spec& s,Mesh* hood) {
    Mesh body,panel;
    Geo half{body};
    const Mat paint=lacquer(s.color);
    luggage(half,{panel},paint,hood!=nullptr);
    canopy(half,paint);
    frontWings(half,paint);
    mirror(half,paint);
    sides(half,paint);
    deck(half,paint);
    engine(half);
    frontMask(half,paint);
    rearMask(half,paint);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,panel);
    g.beam({-2.345f,-.174f,.641f},{-2.345f,.174f,.641f},.039f,.019f,black);
    g.box({-2.302f,0,.398f},{.037f,.412f,.161f},black);
    g.beam({-2.33f,-.209f,.486f},{-2.33f,.209f,.486f},.023f,.013f,carbon);
    g.tube({-2.323f,0,.509f},{-2.346f,0,.509f},.012f,black,8);
}

void revueltoLamps(Geo g,Mat brake,bool reversing) {
    const Mat reverse=reversing?lit(0xfff5e5,6):steel(0x596069);
    for(float sign:{-1.f,1.f}) {
        for(int b=0;b<3;++b) {
            const auto guide=[&](float t){
                V3 p=tailStem(b,t)-ahead*.011f;
                p.y*=sign;
                return p;
            };
            seam(g,b==0?6:3,guide,.0085f,brake);
        }
        g.beam({-2.34f,.221f*sign,.495f},{-2.321f,.316f*sign,.495f},.012f,.012f,reverse);
    }
    g.beam({-2.367f,-.166f,.643f},{-2.367f,.166f,.643f},.012f,.01f,brake);
}

} // namespace night

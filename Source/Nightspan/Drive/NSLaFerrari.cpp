#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat carbon{0x14171b,.27f,.38f}, graphite{0x303438,.32f,.46f};
constexpr Mat piano{0x0d1116,.145f,.54f}, dark{0x050608,.82f};
constexpr Mat seal=rubber(0x0b0d10), liner=rubber(0x17191b);
constexpr Mat alloy=steel(0xadb6ba,.22f), gunmetal=steel(0x4d5357,.32f);
constexpr Mat ruby{0x660910,.19f,.25f}, ice=lit(0xe3f1ff,4.3f);
constexpr V3 fore{1,0,0}, away{0,1,0};
constexpr float tail=-2.17f, front=2.425f, axle=1.325f, archF=.361f, archR=.388f;
constexpr float doorA=-axle+archR, doorB=axle-archF;
constexpr float hoop=-.698f, post=.784f, hinge=.98f, latch=2.19f;
constexpr float sill=.122f;

template<class Curve>
void piping(Geo g,Mat m,int n,Curve path,float radius=.003f) {
    V3 a=path(0.f);
    for(int i=1;i<=n;++i) {
        const V3 b=path(float(i)/n);
        g.tube(a,b,radius,m,4,false);
        a=b;
    }
}

// Roll the cap corners in plan only beyond the tire openings.
V3 roll(float x,float y,float z) {
    x+=smooth(-1.72f,tail,x)*(.161f*y*y+.044f*smooth(.75f,.936f,y))
       -smooth(1.705f,front,x)*(.397f*y*y+.092f*smooth(.79f,.935f,y));
    return {x,y,z};
}

float breadth(float x) {
    return section(x,{{tail,.934f},{-1.92f,.977f},{-axle,.996f},{-1.03f,.988f},
        {-.7f,.943f},{-.19f,.86f},{.53f,.85f},{.965f,.951f},{axle,.973f},
        {1.7f,.963f},{2.09f,.946f},{front,.894f}});
}

float shoulder(float x) {
    return section(x,{{tail,.677f},{-1.98f,.747f},{-1.56f,.797f},{-axle,.801f},
        {doorA,.753f},{hoop,.726f},{-.23f,.674f},{.4f,.631f},{.79f,.651f},
        {1.135f,.714f},{axle,.725f},{1.56f,.685f},{1.88f,.58f},{2.19f,.483f},{front,.432f}});
}

V3 belt(float x) {
    const float y=section(x,{{hoop,.683f},{-.42f,.739f},{.11f,.76f},{post,.682f}});
    const float z=section(x,{{hoop,.913f},{-.41f,.819f},{.05f,.712f},{.539f,.693f},{post,.682f}});
    return {x,y,z};
}

V3 windscreen(float u,float v) {
    const float x=lerp(.966f,.154f,u)-lerp(.182f,.104f,u)*v*v;
    const float z=lerp(.694f,1.088f,u)+.159f*u*(1-u)-lerp(.012f,.038f,u)*v*v;
    return {x,lerp(.682f,.536f,u)*v,z};
}

V3 roof(float u,float v) {
    V3 p=lerp(V3{hoop,.532f*v,1.078f-.038f*v*v},windscreen(1,v),u);
    p.z+=.131f*u*(1-u)-.009f*smooth(.62f,.16f,u)*smooth(.28f,.18f,v);
    p.y+=.073f*u*(1-u)*v;
    return p;
}

V3 sideWindow(float u,float v) {
    const V3 a=windscreen(v,1);
    const float x=lerp(hoop,a.x,u);
    V3 p=lerp(belt(x),roof(u,1),v);
    p.x=x;
    p.y+=.06f*v*(1-v);
    V3 ref=lerp(belt(a.x),roof(1,1),v);
    ref.x=a.x;
    ref.y+=.06f*v*(1-v);
    return p+(a-ref)*u*u*u;
}

// Two painted ridges surround the hot-air outlet, converging into a low central nose.
float valley(float x) {
    return section(x,{{hinge,.316f},{1.53f,.224f},{1.885f,.153f},{latch,.103f},{front,.053f}});
}

float lidWidth(float x) {
    return section(x,{{hinge,.515f},{1.32f,.498f},{1.93f,.358f},{latch,.296f},{front,.194f}});
}

V3 bonnet(float x,float v) {
    const float y=v*lidWidth(x), rib=valley(x)/lidWidth(x);
    const float z=section(x,{{hinge,.694f},{1.292f,.664f},{1.625f,.605f},
        {1.945f,.511f},{latch,.445f},{front,.368f}});
    const float peak=smooth(hinge,1.52f,x)*smooth(front,2.02f,x);
    return roll(x,y,z+.036f*peak*smooth(rib-.24f,rib,v)
        +(.013f*peak+.035f*smooth(1.99f,front,x))*v*v-.005f*v);
}

V3 deck(float x,float v) {
    const float y=section(x,{{tail,.272f},{-1.947f,.222f},{-1.64f,.291f},{-1.05f,.466f},{hoop,.532f}});
    const float z=section(x,{{tail,.746f},{-1.96f,.748f},{-1.65f,.809f},{-1.16f,.95f},{hoop,1.078f}});
    return roll(x,y*v,z-lerp(.011f,.038f,smooth(-1.84f,hoop,x))*v*v-.009f*smooth(-1.19f,hoop,x)*smooth(.28f,.18f,v));
}

V3 innerWing(float x,bool rear) {
    if(rear) return deck(x,1);
    if(x<=post) return belt(x);
    if(x<hinge) return lerp(belt(post),bonnet(hinge,1),(x-post)/(hinge-post));
    return bonnet(x,1);
}

V3 wingSection(float x,float v,bool rear) {
    const V3 root=innerWing(x,rear);
    const float outer=shoulder(x);
    const float y=lerp(root.y,breadth(x),v);
    const float sail=rear?smooth(-1.958f,-.96f,x):0.f;
    const float flute=rear?smooth(-2.08f,-1.59f,x)*smooth(hoop,-1.18f,x):0.f;
    const float crest=smooth(.805f,1.338f,x)*smooth(front,1.966f,x);
    const float ridge=.031f+.025f*crest+.014f*flute;
    const float z=section(v,{{0,root.z},{.16f,lerp(root.z,outer,.135f)+.052f*sail+.011f*crest},
        {.34f,lerp(root.z,outer,.46f)+.042f*sail-.012f*crest},
        {.52f,lerp(root.z,outer,.78f)+ridge-.056f*flute},
        {.73f,outer+ridge+.012f},{.914f,outer+.67f*ridge},{1,outer}});
    const float pocket=.059f*smooth(1.854f,2.108f,x)*smooth(2.37f,2.169f,x)
        *smooth(.597f,.706f,y)*smooth(.905f,.798f,y);
    return roll(x,y,z-pocket);
}

// Turn the sail into the trailing edge of the window and the door shoulder.
// The split lands on a mesh row so the two contours meet without a cap.
V3 wing(float x,float v,bool rear=false) {
    V3 p=wingSection(x,v,rear);
    if(rear && x>-1.062f) {
        const V3 seam=v<1.f/3.f?sideWindow(0,1-3*v):wingSection(hoop,(3*v-1)*.5f,false);
        p+=(seam-wingSection(hoop,v,true))*smooth(-1.062f,hoop,x);
    }
    return p;
}

void lid(Geo g,Mat paint) {
    constexpr float begin=1.356f,end=1.944f;
    const auto span=[](float x,float v){return bonnet(x,v*valley(x)/lidWidth(x));};
    const auto chute=[&](float u,float v){
        V3 p=span(lerp(begin,end,u),v);
        p.z-=.119f*smooth(0,.75f,u)*(1-.104f*v*v);
        return p;
    };
    const auto side=[](float u,float v){
        float x=lerp(hinge,latch,u);
        return bonnet(x,lerp(valley(x)/lidWidth(x),1.f,v));
    };
    skin(g,paint,28,6,side);
    skin(g,paint,8,9,[&](float u,float v){return span(lerp(hinge,begin,u),v);});
    skin(g,paint,7,9,[&](float u,float v){return span(lerp(end,latch,u),v);});
    skin(g,paint,14,9,[&](float u,float v){return chute(.78f*u,v);});
    skin(g,dark,4,9,[&](float u,float v){return chute(.78f+.22f*u,v);});
    skin(g,paint,16,2,[&](float u,float v){
        return lerp(chute(u,1),span(lerp(begin,end,u),1),v);
    });
    skin(g,carbon,9,2,[&](float u,float v){return lerp(chute(1,u),span(end,u),v);},true);
    skin(g,paint,5,9,[&](float u,float v){
        return chute(.559f+.176f*u,v)+Up*(.043f+.008f*std::sin(Pi*u));
    });
    skin(g,carbon,9,1,[&](float u,float v){return chute(.735f,u)+Up*(.043f-.017f*v);},true);
    const auto bottom=[](float x,float v){
        const float h=.025f+.135f*smooth(1.31f,1.82f,x)*smooth(2.112f,1.94f,x)*smooth(.79f,.29f,v);
        return bonnet(x,v)-Up*h;
    };
    skin(g,carbon,28,12,[&](float u,float v){return bottom(lerp(hinge,latch,u),v);},true);
    skin(g,seal,28,1,[&](float u,float v){return side(u,1)-Up*(v*.025f);});
    piping(g,seal,28,[&](float u){return side(u,1);});
    for(float x:{hinge,latch}) {
        skin(g,carbon,15,1,[&](float u,float v){return lerp(bottom(x,u),bonnet(x,u),v);},x==hinge);
        piping(g,seal,15,[&](float u){return bonnet(x,u);});
    }
}

void radiator(Geo g) {
    const auto bay=[](float u,float v){
        const V3 p=bonnet(lerp(hinge,latch,u),v);
        return V3{p.x,p.y,.299f+.031f*(1-u)};
    };
    skin(g,dark,14,4,bay);
    for(float t:{0.f,1.f}) {
        skin(g,graphite,12,2,[&](float u,float v){
            return lerp(bay(t,u),bonnet(lerp(hinge,latch,t),u),v);
        },t==1);
    }
    skin(g,liner,28,2,[&](float u,float v){
        return lerp(bay(u,1),bonnet(lerp(hinge,latch,u),1),v);
    });
    for(int i=0;i<12;++i) {
        const V3 a{1.525f+i*.033f,0,.393f-i*.006f};
        g.beam(a,a+away*.246f,.019f,.014f,gunmetal);
    }
    g.beam({1.15f,.396f,.483f},{1.99f,.264f,.364f},.042f,.045f,carbon);
}

float base(float x) {
    return sill+.024f*smooth(-1.75f,tail,x)+.009f*smooth(1.77f,front,x);
}

V3 sidePoint(float x,float z) {
    const float v=sat((z-base(x))/(shoulder(x)-base(x)));
    const float cut=section(v,{{0,.042f},{.19f,.013f},{.46f,.009f},{.81f,0},{1,0}});
    return roll(x,breadth(x)-cut,z);
}

void wheelOpening(Geo g,Mat paint,bool leading) {
    const float center=leading?axle:-axle;
    const float radius=leading?archF:archR, spring=leading?.348f:.373f;
    const float inside=leading?.465f:.613f;
    const auto arc=[&](float u,float v){
        const float x=center-radius*std::cos(Pi*u);
        return sidePoint(x,lerp(spring+radius*std::sin(Pi*u),shoulder(x),v));
    };
    const auto lining=[&](float u,float v){
        V3 p=arc(u,0);
        p.y=lerp(p.y,inside,v);
        if(leading) p.z-=.173f*std::sin(Pi*u)*smooth(.709f,inside,p.y);
        return p;
    };
    skin(g,paint,32,3,arc,true);
    skin(g,paint,32,1,[&](float u,float v){return lining(u,v*.037f);});
    skin(g,liner,32,5,[&](float u,float v){return lining(u,lerp(.037f,1.f,v));});
    for(int i=0;i<32;++i)
        g.tri({center,inside,spring},lining(i/32.f,1),lining((i+1)/32.f,1),liner);
    g.quad({center-radius,inside,sill},{center-radius,inside,spring},
           {center+radius,inside,spring},{center+radius,inside,sill},liner);
    for(float t:{0.f,1.f}) skin(g,liner,5,1,[&](float u,float v){
        V3 p=sidePoint(arc(t,0).x,lerp(sill,spring,u));
        p.y=lerp(p.y,inside,v);
        return p;
    },t>0);
    const float a=leading?axle+archF:tail,b=leading?front:-axle-archR;
    skin(g,paint,16,8,[&](float u,float v){
        const float x=lerp(a,b,u);
        return sidePoint(x,lerp(base(x),shoulder(x),v));
    },true);
    skin(g,carbon,16,1,[&](float u,float v){
        const float x=lerp(a,b,u);
        return roll(x,(breadth(x)-.042f)*v,base(x));
    },true);
}

// The scoop floor sweeps upward behind the door. Its upper lip flies over
// the recessed side skin, then dives into the sill in front of the rear tire.
float lipHeight(float x,bool upper) {
    if(upper) return section(x,{{doorA,.54f},{-.634f,.386f},{-.55f,.419f},{-.22f,.577f},
        {.065f,.626f},{.5f,.603f},{.786f,.591f},{doorB,.569f}});
    return section(x,{{doorA,.471f},{-.634f,.378f},{-.379f,.323f},{.019f,.277f},
        {.419f,.282f},{.663f,.344f},{.828f,.449f},{doorB,.513f}});
}

V3 sideSkin(float x,float v) {
    const float low=lipHeight(x,false), high=lipHeight(x,true);
    const float z=section(v,{{0,sill},{.25f,low},{.75f,high},{1,shoulder(x)}});
    const float recess=smooth(-.635f,-.343f,x)*smooth(.919f,.135f,x);
    const float depth=section(v,{{0,0},{.18f,-.024f},{.25f,-.047f},{.345f,.034f},
        {.55f,.103f},{.69f,.125f},{.75f,-.031f},{.864f,-.018f},{1,0}});
    V3 p=sidePoint(x,z);
    p.y-=recess*depth;
    return p;
}

void doors(Geo g,Mat paint) {
    const auto panel=[&](float a,float b,float c,float d,int n,int k,Mat m){
        skin(g,m,n,k,[&](float u,float v){return sideSkin(lerp(a,b,u),lerp(c,d,v));},true);
    };
    panel(doorA,doorB,0,.25f,40,5,paint);
    panel(doorA,doorB,.75f,1,40,4,paint);
    panel(doorA,-.634f,.25f,.75f,7,8,paint);
    panel(-.634f,-.28f,.25f,.75f,10,9,dark);
    panel(-.28f,doorB,.25f,.75f,26,9,paint);
    const auto bridge=[](float u,float v){
        float x=lerp(-.672f,.308f,u);
        const float spread=std::sin(Pi*u)*smooth(-.672f,-.447f,x);
        V3 p=sideSkin(x,.75f);
        p.y+=.051f*spread*std::sin(Pi*v)-.124f*spread*v*v;
        p.z-=.057f*spread*(1-std::cos(.5f*Pi*v));
        return p;
    };
    skin(g,paint,23,4,[&](float u,float v){return bridge(u,v*.62f);});
    skin(g,carbon,23,3,[&](float u,float v){return bridge(u,.62f+.38f*v);});
    for(int i=0;i<4;++i) {
        const float v=.341f+.087f*i;
        g.beam(sideSkin(-.498f,v)+away*.007f,sideSkin(-.286f,v)+away*.007f,.013f,.009f,carbon);
    }
    const auto rocker=[](float u,float v){
        const float x=lerp(doorA,doorB,u);
        const float bulge=std::sin(Pi*u);
        return sideSkin(x,0)+away*(bulge*(.05f+.052f*v))+Up*(.018f-.029f*v);
    };
    skin(g,carbon,30,2,rocker);
    skin(g,graphite,30,1,[&](float u,float v){return rocker(u,1)-Up*(.014f*v);});
    // Carry the sill all the way to the centerline. The suspension and
    // exhaust mounts take their height from the underside of this floor.
    skin(g,carbon,30,2,[&](float u,float v){
        V3 p=rocker(u,1)-Up*.014f;
        p.y*=v;
        return p;
    },true);
    const auto shut=[](float v,bool back) {
        const float x=back?section(v,{{0,-.239f},{.25f,-.303f},{.75f,-.337f},{1,-.384f}}):
            section(v,{{0,.722f},{.25f,.765f},{.75f,.854f},{1,.857f}});
        return sideSkin(x,v);
    };
    for(bool back:{false,true}) {
        piping(g,seal,22,[&](float v){return shut(v,back);});
        piping(g,seal,10,[&](float u){return wing(shut(1,back).x,1-u);});
    }
    piping(g,seal,19,[](float u){return sideSkin(lerp(-.239f,.722f,u),.047f);});
    piping(g,seal,18,[](float u){return sideSkin(lerp(doorA,-.325f,u),.25f);},.004f);
    g.ellipsoid(sideSkin(-.209f,.797f),{.066f,.009f,.012f},carbon,12,5);
}

void glazing(Geo g,Mat paint) {
    const auto pane=[&](auto surface,float a,float b,float c,float d,int n,int k,Mat m){
        skin(g,m,n,k,[&](float u,float v){return surface(lerp(a,b,u),lerp(c,d,v));},true);
    };
    pane(windscreen,0,.071f,0,.949f,2,16,piano);
    pane(windscreen,.071f,.952f,0,.949f,14,16,glass(0x223747,.38f));
    pane(windscreen,.952f,1,0,.949f,2,16,piano);
    pane(windscreen,0,1,.949f,1,18,3,piano);
    pane(sideWindow,0,.158f,0,1,5,11,piano);
    pane(sideWindow,.158f,.946f,0,.059f,22,1,seal);
    pane(sideWindow,.158f,.946f,.059f,.93f,22,9,glass(0x192b37,.43f));
    pane(sideWindow,.158f,.946f,.93f,1,22,1,seal);
    pane(sideWindow,.946f,1,0,1,3,11,piano);
    skin(g,piano,16,16,roof);
    piping(g,seal,18,[](float u){return windscreen(u,.948f);},.0055f);
    piping(g,seal,17,[](float u){return sideWindow(u,.037f);},.005f);
    piping(g,seal,12,[](float u){return sideWindow(.23f,u);},.0075f);
    piping(g,seal,14,[](float u){return roof(u,.546f+.253f*u*u);},.0035f);
    piping(g,carbon,14,[](float u){return windscreen(.076f,.873f*u)+Up*.004f;},.006f);
    g.beam(windscreen(.043f,.624f),windscreen(.077f,.317f)+Up*.01f,.012f,.011f,carbon);

    const V3 foot=sideWindow(.842f,.103f);
    g.beam(foot,{.806f,.902f,.816f},.037f,.025f,carbon);
    g.beam({.806f,.902f,.816f},{.801f,.934f,.841f},.036f,.038f,piano);
    const auto shell=[](float u,float v){
        const float k=std::sqrt(1-.997f*u*u);
        const float y=k*std::cos(Tau*v);
        return V3{.719f+.147f*u-.014f*y,.949f+.089f*y,.85f+.05f*k*std::sin(Tau*v)-.009f*y};
    };
    for(int i=0;i<2;++i)
        skin(g,i?carbon:paint,9,10,[&](float u,float v){return shell(u,.5f*(i+v));},true);
    for(int i=0;i<20;++i) {
        float a=i/20.f,b=(i+1)/20.f;
        g.tri({.722f,.949f,.85f},shell(0,b),shell(0,a),glass(0xb3c4d3,.76f));
        g.tri({.866f,.949f,.85f},shell(1,a),shell(1,b),paint);
    }
    piping(g,piano,20,[&](float u){return shell(0,u);},.005f);
}

void haunches(Geo g,Mat paint) {
    constexpr float ventA=-1.793f, ventB=-1.062f;
    const auto part=[&](float a,float b,int n,bool rear){
        skin(g,paint,n,12,[&](float u,float v){return wing(lerp(a,b,u),v,rear);});
    };
    part(tail,ventA,10,true);
    part(ventB,hoop,10,true);
    part(hoop,post,26,false);
    part(post,hinge,5,false);
    part(hinge,latch,26,false);
    part(latch,front,7,false);
    skin(g,paint,5,14,[](float u,float v){return lerp(windscreen(0,v),bonnet(hinge,v),u);});
    skin(g,paint,7,10,[](float u,float v){return bonnet(lerp(latch,front,u),v);});

    // The secondary inlets sit between the flying buttresses and the wheel crowns.
    const auto slot=[](float u,float v){
        const float a=lerp(.204f,.382f,u), b=lerp(.713f,.46f,u);
        return wing(lerp(ventA,ventB,u),lerp(a,b,v),true);
    };
    for(float t:{0.f,1.f}) {
        skin(g,paint,18,6,[&](float u,float v){
            const float f=t?lerp(.713f,.46f,u):lerp(.204f,.382f,u);
            return wing(lerp(ventA,ventB,u),lerp(t,f,v),true);
        },t!=0);
    }
    const auto duct=[&](float u,float v){
        V3 p=slot(u,v);
        p.z-=.091f*(1-u*u);
        return p;
    };
    skin(g,paint,14,6,duct);
    skin(g,dark,12,3,[&](float u,float v){return lerp(duct(0,u),slot(0,u),v);});
    for(float t:{0.f,1.f})
        skin(g,t?paint:carbon,14,2,[&](float u,float v){return lerp(duct(u,t),slot(u,t),v);},t==0);
    piping(g,seal,14,[&](float v){return slot(0,v);});
    piping(g,seal,12,[](float v){return wing(-1.937f,v,true);});
    const auto fuel=[](float u){
        return wing(-.897f+.077f*std::cos(Tau*u),.236f+.133f*std::sin(Tau*u),true)+Up*.003f;
    };
    piping(g,seal,20,fuel,.0022f);
}

void engineCover(Geo g) {
    constexpr float aft=-1.928f,bulkhead=-.776f;
    const auto hatch=[](float u,float v){return deck(lerp(aft,bulkhead,u),v);};
    skin(g,piano,3,12,[](float u,float v){return deck(lerp(bulkhead,hoop,u),v);});
    skin(g,piano,22,3,[&](float u,float v){return hatch(u,.818f+.182f*v);});
    skin(g,graphite,22,1,[&](float u,float v){
        const V3 p=hatch(u,.818f);
        return lerp(p,V3{p.x,p.y,.61f},v);
    });
    for(float t:{0.f,1.f}) {
        skin(g,carbon,12,2,[&](float u,float v){
            const V3 p=hatch(t,u);
            return lerp(p,V3{p.x,p.y,.609f},v);
        },t>0);
        piping(g,seal,12,[&](float u){return hatch(t,u);},.006f);
    }
    skin(g,dark,16,2,[&](float u,float v){V3 p=hatch(u,v); p.z=.612f; return p;});
    skin(g,glass(0x34485a,.36f),20,12,[&](float u,float v){return hatch(u,.818f*v);});
    for(int i=0;i<17;++i) {
        const float a=.164f+.045f*i;
        g.beam(hatch(a,.852f),hatch(a-.032f,.993f),.009f,.008f,graphite);
    }

    constexpr Mat intake{0x991b1b,.41f,.28f};
    const auto plenum=[](float u,float v){
        return V3{lerp(-1.588f,-.881f,u),.139f+.101f*std::cos(v*Pi),
            .681f+.115f*u+(.057f+.041f*std::sin(Pi*u))*std::sin(v*Pi)};
    };
    skin(g,intake,16,9,plenum,true);
    for(float t:{0.f,1.f}) {
        skin(g,gunmetal,9,1,[&](float u,float v){
            const V3 p=plenum(t,u);
            return lerp(p,V3{p.x,p.y,.619f},v);
        },t==0);
    }
    for(float v:{.36f,.63f}) piping(g,alloy,10,[&](float u){return plenum(u,v);},.005f);
    for(int i=0;i<6;++i) {
        float x=-1.531f+.105f*i;
        g.tube({x,.183f,.716f},{x,.255f,.668f},.034f,gunmetal,8);
    }
    g.tube({-1.75f,.158f,.688f},{-.89f,.356f,.84f},.019f,alloy,8);
    g.tube({-1.749f,.158f,.687f},{-1.049f,0,.798f},.017f,graphite,8);
    g.ellipsoid({-1.711f,.071f,.67f},{.147f,.073f,.054f},carbon,12,6);
}

// Lens footprint in plan, widening sharply into the projector pod at the nose.
V3 lens(float u,float v) {
    const float x=lerp(1.419f,2.324f,u)-.052f*v*smooth(.67f,1,u);
    const float inner=section(u,{{0,.851f},{.35f,.816f},{.57f,.769f},{.76f,.661f},{.96f,.661f},{1,.675f}});
    const float outer=section(u,{{0,.895f},{.15f,.924f},{.54f,.907f},{.83f,.878f},{.974f,.854f},{1,.822f}});
    const float y=lerp(inner,outer,v);
    const float t=(y-lidWidth(x))/(breadth(x)-lidWidth(x));
    return wing(x,t)+Up*(.008f+.009f*std::sin(Pi*v));
}

void optics(Geo g,const Spec& s) {
    skin(g,piano,25,8,lens);
    for(float t:{0.f,1.f}) {
        piping(g,graphite,25,[&](float u){return lens(u,t);},.005f);
        piping(g,seal,8,[&](float u){return lens(t,u);},.004f);
    }
    skin(g,steel(0x84929e,.19f),19,3,[](float u,float v){
        return lens(.097f+.779f*u,lerp(.393f+.329f*u,.932f,v))+Up*.003f;
    });
    for(int i=0;i<9;++i) {
        const float a=.125f+.075f*i;
        skin(g,ice,2,2,[&](float u,float v){
            return lens(a+.048f*u,lerp(.45f+.309f*a,.879f,v))+Up*.007f;
        });
    }
    // Let the shroud terminate behind the optic so the dome clears the brow.
    const V3 axis=unit(V3{.74f,.085f,.67f}),p=s.head+axis*.012f;
    g.cone(p-axis*.062f,p-axis*.009f,.081f,.066f,piano,20,false);
    g.cone(p-axis*.009f,p,.066f,.054f,gunmetal,20);
    g.torus(p,axis,.051f,.004f,alloy,20,5);
    g.cone(p,p+axis*.009f,.047f,.036f,glass(0x50687e),20);
    g.cone(p+axis*.009f,p+axis*.016f,.031f,.021f,ice,16);
    skin(g,alloy,3,8,[](float u,float v){
        return lens(.923f+.045f*u,.081f+.776f*v)+Up*.004f;
    });
    piping(g,seal,9,[](float u){return wing(latch,.555f*u);});
}

void noseCone(Geo g,Mat paint) {
    // Use the bonnet and wing edges as the actual upper perimeter of the bumper.
    const auto rim=[](float t){
        const float y=t*breadth(front);
        const float edge=lidWidth(front);
        return y<edge?bonnet(front,y/edge):wing(front,(y-edge)/(breadth(front)-edge));
    };
    const auto brow=[](float t) {
        const float y=.894f*t;
        const float z=section(t,{{0,.329f},{.133f,.347f},{.534f,.381f},{.747f,.392f},{.88f,.369f},{1,.331f}});
        return t==1?sidePoint(front,z):roll(front-.019f,y,z);
    };
    skin(g,paint,28,4,[&](float u,float v){
        return lerp(brow(u),rim(u),v)+fore*(.046f*v*(1-v)*(1-u*u));
    });
    const auto mouth=[&](float u,float v) {
        const float a=.041f+.02f*smooth(.85f,1,v), b=.817f-.143f*v;
        const float t=lerp(a,b,u);
        const V3 basePoint=roll(front-.036f,.894f*t,.15f+.012f*u);
        return lerp(basePoint,brow(t),v);
    };
    const auto grille=[&](float u,float v){
        return mouth(u,v)-fore*(.125f-.036f*u);
    };
    skin(g,dark,16,6,grille);
    for(float t:{0.f,1.f}) {
        skin(g,carbon,16,2,[&](float u,float v){return lerp(mouth(u,t),grille(u,t),v);},t>0);
        skin(g,t?carbon:paint,8,3,[&](float u,float v){return lerp(mouth(t,u),grille(t,u),v);},t==0);
    }
    for(int i=1;i<18;++i) {
        const float a=i/18.f;
        g.beam(grille(a,.05f)+fore*.004f,grille(a,.955f)+fore*.004f,.005f,.006f,liner);
    }
    for(int i=1;i<=4;++i)
        piping(g,liner,9,[&](float u){return grille(u,i*.195f)+fore*.005f;},.0023f);
    skin(g,paint,4,8,[&](float u,float v){
        V3 p=mouth(0,v);
        p.y*=u;
        p.x+=.036f*(1-u*u)*(1-v);
        return p;
    });
    skin(g,paint,10,10,[&](float u,float v){
        const V3 p=sidePoint(front,lerp(base(front),brow(1).z,v));
        return lerp(mouth(1,v),p,u)+fore*(.157f*u*(1-u)*(1-v));
    });
    skin(g,graphite,9,5,[&](float u,float v){
        V3 p=mouth(.716f+.157f*u,v);
        p.x-=.023f+.044f*u*u;
        p.y-=.034f*std::sin(Pi*v);
        return p;
    });
    const auto blade=[](float u,float v){
        float y=.912f*u;
        return roll(lerp(2.254f,2.482f,v),y,.123f+.017f*v+.013f*u*u-.023f*std::sin(Pi*v));
    };
    skin(g,carbon,22,5,blade,true);
    skin(g,carbon,22,1,[&](float u,float v){return blade(u,1)-Up*(.02f*v);},true);
    skin(g,paint,19,4,[&](float u,float v){
        V3 p=blade(.756f*u,.48f+.52f*v);
        p.z+=.014f+.005f*std::sin(Pi*v);
        return p;
    },true);
    skin(g,paint,19,1,[&](float u,float v){return blade(.756f*u,1)+Up*(.014f*v);});
}

void transom(Geo g,Mat paint) {
    skin(g,paint,6,12,[](float u,float v){return deck(lerp(tail,-1.928f,u),v);});
    const auto rim=[](float y){
        return y<.272f?deck(tail,y/.272f):wing(tail,(y-.272f)/(.934f-.272f),true);
    };
    const auto edge=[](float y) {
        const float z=section(y,{{0,.595f},{.147f,.59f},{.482f,.596f},{.668f,.613f},
            {.789f,.529f},{.908f,.58f},{.934f,.594f}});
        return roll(tail+.015f,y,z);
    };
    skin(g,paint,36,6,[&](float u,float v){
        const float y=.934f*u;
        return lerp(edge(y),rim(y),v)+fore*(.033f*std::sin(Pi*v)*(1-u));
    },true);
    const auto foil=[&](float u,float v){
        const float y=.687f*u;
        V3 p=rim(y);
        p.x+=lerp(-.05f+.047f*u*u,.116f,v);
        p.z+=.007f+.017f*std::sin(Pi*v)-.006f*u*u;
        return p;
    };
    skin(g,paint,22,6,foil,true);
    skin(g,carbon,22,1,[&](float u,float v){return foil(u,0)-Up*(.023f*v);});
    skin(g,carbon,22,2,[&](float u,float v){return lerp(foil(u,0)-Up*.023f,edge(.687f*u),v);});
    skin(g,seal,22,1,[&](float u,float v){return foil(u,1)-Up*(.051f*v);},true);
    skin(g,paint,6,1,[&](float u,float v){return foil(1,u)-Up*(.034f*v);});

    // Inset radiator and the load-bearing spine running down to the rain lamp.
    const auto intake=[](float u,float v){
        const float y=lerp(.079f+.021f*v,.759f-.108f*v,u);
        const float low=.426f+.015f*u*u;
        return roll(tail+.097f,y,lerp(low,.617f-.019f*u,v));
    };
    skin(g,dark,18,4,intake,true);
    for(int i=0;i<7;++i) {
        float v=.065f+.125f*i;
        piping(g,liner,10,[&](float u){return intake(u,v)-fore*.002f;},.0035f);
    }
    for(int i=0;i<23;++i) {
        float u=.023f+.041f*i;
        g.beam(intake(u,0)-fore*.003f,intake(u+.027f,1)-fore*.003f,.005f,.005f,carbon);
    }
    skin(g,carbon,18,2,[&](float u,float v){
        V3 p=intake(u,1);
        return lerp(p,edge(p.y),v);
    },true);
    skin(g,paint,7,6,[&](float u,float v){
        V3 p=intake(0,v);
        p.y*=u;
        p.x-=.09f*(1-u*u*u);
        p.z+=.027f*v;
        return p;
    },true);
    const auto band=[](float u,float v){
        const float y=(.85f-.091f*v)*u;
        return roll(tail-.005f+.052f*smooth(.81f,1,u)+.048f*(1-v)*(1-v),
                    y,.291f+.147f*v+.02f*u*u);
    };
    skin(g,carbon,24,5,band,true);
    skin(g,graphite,20,2,[&](float u,float v){
        return lerp(band(u,1),intake(sat((u*.759f-.079f)/.68f),0),v);
    });
    for(float t:{0.f,1.f})
        piping(g,t?ruby:seal,8,[&](float u){return band(.514f+.257f*u,.403f)-fore*(.004f+t*.004f);},t?.009f:.015f);
    const auto corner=[&](float v){
        if(v<.33f) return lerp(V3{-2.045f,.859f,.152f},band(1,0),v/.33f);
        if(v<.64f) return band(1,(v-.33f)/.31f);
        return intake(1,(v-.64f)/.36f);
    };
    skin(g,paint,8,18,[&](float u,float v){
        V3 p=corner(v),q=sidePoint(tail,lerp(base(tail),.617f,v));
        return lerp(p,q,u)-fore*(.12f*u*(1-u));
    },true);
    skin(g,paint,12,3,[&](float u,float v){
        return lerp(lerp(corner(1),sidePoint(tail,.617f),u),edge(lerp(.651f,.934f,u)),v);
    },true);
    piping(g,seal,9,[&](float u){return edge(lerp(.867f,.932f,u))+Up*.028f;});
}

void tailLens(Geo g,const Spec& s) {
    const V3 p=s.stop;
    g.cone(p+fore*.127f,p+fore*.023f,.11f,.104f,piano,32,false);
    g.tube(p+fore*.026f,p+fore*.012f,.099f,ruby,32);
    g.torus(p+fore*.009f,fore,.093f,.006f,seal,32,6);
    g.torus(p+fore*.01f,fore,.076f,.015f,ruby,32,7);
    g.tube(p+fore*.016f,p+fore*.006f,.06f,alloy,24);
    g.torus(p+fore*.003f,fore,.054f,.004f,gunmetal,24,5);
    g.tube(p+fore*.006f,p+fore*.001f,.037f,glass(0x404951,.72f),20);
    for(int i=0;i<14;++i) {
        const float a=Tau*i/14;
        V3 q=p+away*(.045f*std::cos(a))+Up*(.045f*std::sin(a));
        g.tube(q+fore*.006f,q,.004f,gunmetal,5);
    }
}

void valance(Geo g,Mat paint,const Spec& s) {
    // A pair of deep extraction tunnels flanks the central F1-style rain light.
    const auto floor=[](float u,float v){
        const float y=.856f*u;
        const float z=section(y,{{0,.099f},{.061f,.107f},{.145f,.138f},{.182f,.266f},
            {.222f,.292f},{.508f,.292f},{.552f,.269f},{.608f,.121f},{.858f,.152f}});
        return V3{lerp(-1.784f,-2.202f+.159f*y*y,v),y,lerp(.127f,z,v*v)};
    };
    skin(g,graphite,32,6,floor,true);
    skin(g,carbon,32,1,[&](float u,float v){
        return floor(u,1)-Up*(v*.017f);
    });
    skin(g,dark,30,3,[&](float u,float v){
        const V3 p=floor(u,1);
        return lerp(p,roll(tail+.048f,.85f*u,.312f),v)+fore*(.083f*std::sin(Pi*v));
    },true);
    skin(g,carbon,14,2,[&](float u,float v){
        return lerp(floor(.212f+.45f*u,1)+Up*.012f,floor(.212f+.45f*u,.5f)-Up*.059f,v);
    },true);
    skin(g,paint,10,1,[&](float u,float v){
        return floor(.715f+.285f*u,1)+Up*(v*.017f);
    },true);
    for(float y:{.185f,.399f,.555f}) {
        const V3 a{-1.803f,y*.82f,.111f},b{-2.185f+.12f*y,y,.097f};
        const V3 c=b+V3{.036f,0,y>.5f?.158f:.173f},d=a+Up*.049f;
        g.quad(a,b,c,d,carbon);
        g.quad(d,c,b,a,carbon);
        g.beam(b,c,.014f,.016f,graphite);
    }
    for(float dy:{-.058f,.058f}) {
        V3 p=s.tailpipe+away*dy;
        g.cone(p+fore*.184f,p+fore*.031f,.054f,.052f,gunmetal,18,false);
        g.cone(p+fore*.031f,p,.052f,.049f,alloy,18,false);
        g.torus(p,fore,.047f,.0027f,alloy,18,5);
        g.tube(p,p+fore*.109f,.0445f,dark,18,false);
        g.tube(p+fore*.111f,p+fore*.107f,.045f,dark,16);
    }
    skin(g,paint,5,5,[](float u,float v){
        const float y=lerp(.053f,.079f,v)*u;
        return V3{-.011f*u*u-2.188f+.047f*v,y,.102f+.205f*v};
    },true);
}

} // namespace

void laFerrari(Geo g,const Spec& s,Mesh* hood) {
    Mesh half,panel;
    Geo body{half};
    const Mat paint=lacquer(s.color);
    for(bool leading:{false,true}) wheelOpening(body,paint,leading);
    doors(body,paint);
    haunches(body,paint);
    glazing(body,paint);
    engineCover(body);
    optics(body,s);
    noseCone(body,paint);
    transom(body,paint);
    tailLens(body,s);
    valance(body,paint,s);
    if(hood) radiator(body);
    lid({panel},paint);
    mirrorBody(g,half);
    mirrorBody(hood?Geo{*hood}:g,panel);
    g.box(s.plate+fore*.026f,{.048f,.409f,.159f},graphite);
    g.tube(s.plate+Up*.089f,s.plate+Up*.089f-fore*.008f,.008f,glass(),10);
    g.box({-2.194f,0,.166f},{.023f,.093f,.126f},ruby);
    g.box({-2.205f,0,.166f},{.008f,.081f,.116f},piano);
    for(int i=-1;i<=1;++i) for(int j=0;j<4;++j) {
        V3 p{-2.21f,.024f*i,.126f+.026f*j};
        g.tube(p,p-fore*.005f,.008f,lit(0xcb1109,.98f),7);
    }
}

void laFerrariLamps(Geo g,Mat brake,bool reversing) {
    const V3 socket=spec(Model::LaFerrari).stop;
    const Mat center=reversing?lit(0xfff3e2,6.f):glass(0x818c96,.58f);
    for(float side:{-1.f,1.f}) {
        const V3 p{socket.x,side*socket.y,socket.z};
        skin(g,brake,36,3,[&](float u,float v){
            const float r=.063f+.025f*v;
            return p+V3{-.008f-.005f*std::sin(Pi*v),r*std::cos(Tau*u),r*std::sin(Tau*u)};
        });
        g.tube(p,p-fore*.004f,.026f,center,16);
    }
    g.beam({-2.221f,-.163f,.738f},{-2.221f,.163f,.738f},.007f,.009f,brake);
}

} // namespace night

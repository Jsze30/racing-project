#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat carbon{0x1e2227,.31f,.42f};
constexpr Mat black{0x101317,.19f,.32f};
constexpr Mat duct{0x06070a,.84f};
constexpr Mat seal=rubber(0x0b0c0f);
constexpr Mat alloy=steel(0x626970,.31f);
constexpr Mat silver=steel(0xc1cbd3,.22f);
constexpr Mat window=glass(0x192931,.37f);
constexpr Mat ruby{0x590811,.18f,.37f};
constexpr Mat led=lit(0xe6f5ff,5.1f);
constexpr V3 along{1,0,0},across{0,1,0};
constexpr float tail=-2.220f,deck=-1.675f,cowl=.680f,hinge=.840f,latch=2.076f,snout=2.246f;
constexpr float axle=1.2285f,frontCut=.397f,rearCut=.405f;

template<class Path>
void piping(Geo g,Mat m,float radius,int n,Path p) {
    V3 a=p(0.f);
    for(int i=1;i<=n;++i) {
        const V3 b=p(float(i)/n);
        g.tube(a,b,radius,m,5,false);
        a=b;
    }
}

// Stations are normal to the centerline between the arches and swept at both bumpers.
V3 wrap(float x,float y,float z) {
    const float rear=smooth(-1.69f,tail,x)*(.1997f*y*y+.116f*smooth(.716f,.911f,y));
    const float front=smooth(1.72f,snout,x)*(.289f*y*y+.047f*smooth(.746f,.891f,y));
    return {x+rear-front,y,z};
}

float breadth(float x) {
    return section(x,{{tail,.885f},{-1.894f,.935f},{-axle,.950f},{-.962f,.939f},
        {-.68f,.882f},{-.294f,.838f},{.44f,.839f},{.747f,.896f},{axle,.943f},
        {1.579f,.941f},{1.933f,.925f},{snout,.879f}});
}

float ridge(float x) {
    return section(x,{{tail,.676f},{-1.835f,.681f},{-1.575f,.759f},{-axle,.849f},
        {-.866f,.774f},{-.545f,.718f},{.294f,.659f},{.836f,.665f},{axle,.799f},
        {1.57f,.707f},{1.94f,.582f},{snout,.477f}});
}

// The base of the greenhouse sweeps inboard behind the quarter glass.
V3 sill(float x) {
    const float y=section(x,{{deck,.565f},{-1.28f,.689f},{-.953f,.725f},
        {-.337f,.747f},{.238f,.755f},{cowl,.735f}});
    return {x,y,section(x,{{deck,.913f},{-1.114f,.921f},{-.45f,.902f},{cowl,.865f}})};
}

V3 bonnet(float x,float v) {
    const float half=section(x,{{hinge,.550f},{1.435f,.498f},{latch,.394f},{snout,.373f}});
    const float z=section(x,{{hinge,.896f},{1.211f,.866f},{1.730f,.735f},{latch,.617f},{snout,.510f}});
    return wrap(x,v*half,z-.018f*v*v+.008f*smooth(.7f,1.f,v));
}

V3 engineCover(float x,float v) {
    const float z=section(x,{{tail,.792f},{-2.087f,.854f},{-1.942f,.864f},{deck,.926f}});
    return wrap(x,v*lerp(.49f,.565f,(x-tail)/(deck-tail)),z-.013f*v*v);
}

V3 windscreenFoot(float v) {
    return {cowl+.094f*(1-v*v),.735f*v,.900f-.035f*v*v};
}

V3 apron(float x,float v) {
    return lerp(windscreenFoot(v),bonnet(hinge,v),(x-cowl)/(hinge-cowl));
}

V3 wingRoot(float x) {
    if(x<deck) return engineCover(x,1);
    if(x<cowl) return sill(x);
    if(x<hinge) return apron(x,1);
    return bonnet(x,1);
}

V3 wing(float x,float v) {
    const V3 root=wingRoot(x);
    const float h=section(x,{{tail,.789f},{-1.811f,.882f},{-1.28f,.919f},{-.871f,.901f},
        {-.485f,.870f},{.483f,.837f},{.835f,.854f},{1.247f,.879f},
        {1.591f,.846f},{1.892f,.728f},{latch,.607f},{snout,.527f}});
    const float outer=breadth(x);
    const float y=lerp(root.y,outer,1.28f*v-.28f*v*v*v*v);
    const float z=bezier({0,0,root.z},{0,0,h+.32f*(h-root.z)},
                      {0,0,h+.027f},{0,0,ridge(x)},v).z;
    return wrap(x,y,z);
}

float bottom(float x) {
    return .157f+.065f*smooth(-1.625f,tail,x)+.012f*smooth(1.673f,snout,x);
}

V3 flank(float x,float z) {
    const float t=sat((z-bottom(x))/(ridge(x)-bottom(x)));
    const float waist=smooth(-.88f,-.477f,x)*smooth(.928f,.454f,x);
    const float tuck=(.026f+.038f*waist)*smooth(.96f,.38f,t)*smooth(.01f,.33f,t)
                    +.018f*smooth(.223f,0,t);
    return wrap(x,breadth(x)-tuck,z);
}

void arch(Geo g,Mat paint,bool front) {
    const float center=front?axle:-axle,cut=front?frontCut:rearCut;
    const float spring=front?.359f:.378f,inside=front?.479f:.593f;
    const auto lip=[&](float u,float v) {
        const float x=center-cut*std::cos(Pi*u);
        const float z=spring+cut*std::sin(Pi*u);
        return flank(x,lerp(z,ridge(x),v));
    };
    skin(g,paint,32,4,lip,true);
    skin(g,carbon,32,1,[&](float u,float v){return lip(u,0)-across*(.023f*v);});
    const auto lining=[&](float u,float v) {
        V3 p=lip(u,0);
        p.y=lerp(p.y-.023f,inside,v);
        if(front) p.z-=.173f*v*v*std::sin(Pi*u);
        return p;
    };
    skin(g,seal,32,3,lining);
    const V3 hub{center,inside,spring};
    for(int i=0;i<32;++i) g.tri(hub,lining(i/32.f,1),lining((i+1)/32.f,1),duct);
    for(float sign:{-1.f,1.f}) {
        const float x=center+sign*cut;
        skin(g,seal,6,1,[&](float u,float v) {
            V3 p=flank(x,lerp(bottom(x),spring,u));
            p.y=lerp(p.y,inside,v);
            return p;
        },sign>0);
    }
    g.quad({center-cut,inside,.151f},{center-cut,inside,spring},
           {center+cut,inside,spring},{center+cut,inside,.151f},duct);
}

void flanks(Geo g,Mat paint) {
    arch(g,paint,false);
    arch(g,paint,true);
    const auto skirt=[&](float a,float b,int n) {
        skin(g,paint,n,8,[&](float u,float v) {
            const float x=lerp(a,b,u);
            return flank(x,lerp(bottom(x),ridge(x),v));
        },true);
        skin(g,carbon,n,2,[&](float u,float v) {
            const float x=lerp(a,b,u);
            return lerp(flank(x,bottom(x)),wrap(x,breadth(x)+.006f,bottom(x)-.043f),v);
        });
        skin(g,duct,n,1,[&](float u,float v) {
            const float x=lerp(a,b,u);
            return wrap(x,v*(breadth(x)+.006f),bottom(x)-.043f);
        },true);
    };
    skirt(tail,-axle-rearCut,13);
    skirt(-axle+rearCut,axle-frontCut,34);
    skirt(axle+frontCut,snout,13);
}

void shoulders(Geo g,Mat paint) {
    const auto run=[&](float a,float b,int n) {
        skin(g,paint,n,10,[&](float u,float v){return wing(lerp(a,b,u),v);});
    };
    run(tail,deck,14);
    run(deck,-.86f,18);
    run(-.86f,cowl,25);
    run(cowl,hinge,5);
    run(hinge,1.59f,19);
    run(latch,snout,6);
    skin(g,paint,4,14,[](float u,float v){return apron(lerp(cowl,hinge,u),v);});
    skin(g,paint,6,14,[](float u,float v){return bonnet(lerp(latch,snout,u),v);});
    skin(g,paint,14,14,[](float u,float v){return engineCover(lerp(tail,deck,u),v);});
}

// Blend a true circular front projection into the domed fender instead of
// placing a light over the paint. The four edges share the fender stations.
void headlight(Geo g,Mat paint,V3 center) {
    const V3 normal=unit(V3{1,.107f,1.148f});
    const auto circle=[&](float a,float r,float h) {
        return center+V3{.156f,-.005f,-.132f}*(r*std::cos(a))
                     +V3{-.022f,.131f,.007f}*(r*std::sin(a))+normal*h;
    };
    for(int i=0;i<4;++i) {
        skin(g,paint,10,4,[&](float u,float v) {
            const float a=(i+u-.5f)*Pi*.5f;
            const float f=i==0?1.f:i==1?1-u:i==2?0.f:u;
            const float t=i==0?u:i==1?1.f:i==2?1-u:0.f;
            const V3 outside=wing(lerp(1.59f,latch,f),t);
            const V3 rim=circle(a,1.042f,-.010f);
            const V3 lip=circle(a,1.108f,-.013f);
            return bezier(rim,lip,lerp(lip,outside,.68f)+Up*.013f,outside,v);
        },true);
    }
    const auto ring=[&](Mat m,float a,float b,float low,float high) {
        skin(g,m,40,1,[&](float u,float v) {
            return circle(Tau*u,lerp(a,b,v),lerp(low,high,v));
        },true);
    };
    ring(seal,.99f,1.042f,-.003f,-.010f);
    ring(black,.934f,.99f,.001f,-.003f);
    ring(alloy,.913f,.934f,.002f,.001f);
    ring(glass(0x243243),.72f,.913f,.008f,.002f);
    ring(black,.18f,.72f,.013f,.008f);
    // The lower reflector wraps around the projector between the two lower guides.
    skin(g,silver,16,3,[&](float u,float v){
        const float a=lerp(-.66f,.66f,u);
        const float r=lerp(.36f+.13f*a*a,.878f,v);
        return circle(a,r,.015f-.009f*v+.004f*v*v);
    },true);
    const V3 focus=center+normal*.019f;
    g.cone(focus-normal*.025f,focus,.076f,.063f,alloy,20);
    g.cone(focus,focus+normal*.005f,.058f,.05f,black,20);
    g.torus(focus+normal*.005f,normal,.043f,.0035f,silver,20,4);
    g.ellipsoid(focus+normal*.005f,{.026f,.041f,.031f},glass(0x567893),14,6);
    for(float a:{-.84f,.84f,Pi-.84f,Pi+.84f}) {
        const V3 p=circle(a,.647f,.017f);
        const V3 span=across*.026f;
        g.beam(p-span,p+span,.025f,.029f,alloy);
        g.beam(p-span+normal*.014f,p+span+normal*.014f,.012f,.014f,led);
    }
}

// Two genuine holes in the front lid. The center-facing walls rise into
// vanes that turn radiator air away from the windscreen.
void lid(Geo g,Mat paint) {
    constexpr float rear=1.240f,front=1.821f;
    const auto port=[](float u,float v) {
        const float lo=lerp(.248f,.181f,u);
        const float hi=lerp(.890f,.925f,u);
        return bonnet(lerp(rear,front,u),lerp(lo,hi,v));
    };
    for(float end:{0.f,1.f}) {
        skin(g,paint,end>0?6:8,16,[&](float u,float v) {
            return bonnet(end>0?lerp(front,latch,u):lerp(hinge,rear,u),v);
        });
        skin(g,paint,13,end>0?3:5,[&](float u,float v) {
            const float x=lerp(rear,front,u);
            const float edge=end>0?lerp(.890f,.925f,u):lerp(.248f,.181f,u);
            return bonnet(x,lerp(end,edge,v));
        },end>0);
        const auto lip=[&](float u){return bonnet(lerp(hinge,latch,end),u);};
        skin(g,carbon,16,1,[&](float u,float v){return lip(u)-Up*(.018f*v);},end>0);
        piping(g,seal,.0031f,12,lip);
        skin(g,carbon,13,2,[&](float u,float v) {
            const V3 p=port(u,end);
            return p+V3{0,(1-2*end)*.016f,-.074f}*v;
        },end>.5f);
        skin(g,black,9,2,[&](float u,float v) {
            return port(end,u)+V3{0,(1-2*u)*.016f,-.074f}*v;
        },end==0);
    }
    skin(g,duct,13,8,[&](float u,float v){return port(u,v)+V3{0,(1-2*v)*.016f,-.074f};});
    for(int i=0;i<9;++i) {
        const float u=.1f+i*.095f;
        g.beam(port(u,.054f)-Up*.067f,port(u,.943f)-Up*.067f,.009f,.012f,carbon);
    }
    const auto fin=[&](float u,float v) {
        const float rise=section(u,{{0,0},{.17f,.058f},{.69f,.082f},{1,.009f}});
        return port(u,0)+V3{.031f*v,.074f*v,rise*v};
    };
    skin(g,carbon,15,3,fin);
    skin(g,black,15,3,[&](float u,float v){
        return lerp(fin(u,1),port(u,.314f)-Up*.058f,v);
    });
    for(float u:{.025f,.43f,.94f})
        g.beam(fin(u,1),port(u,.42f)-Up*.05f,.014f,.019f,carbon);
    skin(g,carbon,8,3,[&](float u,float v) {
        return port(1-v*.144f,u)+Up*(.021f*std::sin(Pi*v));
    });
    const auto edge=[](float u){return bonnet(lerp(hinge,latch,u),1);};
    skin(g,carbon,23,1,[&](float u,float v){return edge(u)-Up*(.018f*v);});
    piping(g,seal,.0033f,22,edge);
    // Keep the underskin clear of the hot air outlets.
    skin(g,carbon,20,12,[](float u,float v){
        const float x=lerp(hinge,latch,u);
        const float recess=.073f*smooth(hinge,rear,x)*smooth(latch,front,x);
        return bonnet(x,v)-Up*(.018f+recess*smooth(1.f,.912f,v));
    },true);
}

void radiator(Geo g) {
    const auto tray=[](float u,float v) {
        const float x=lerp(hinge,latch,u);
        return V3{x,bonnet(x,1).y*v,.399f-.058f*u};
    };
    skin(g,duct,6,2,tray);
    for(float end:{0.f,1.f}) {
        skin(g,seal,9,2,[&](float u,float v){
            return lerp(tray(end,u),bonnet(lerp(hinge,latch,end),u)-Up*.022f,v);
        },end>0);
    }
    skin(g,black,17,2,[&](float u,float v) {
        return lerp(tray(u,1),bonnet(lerp(hinge,latch,u),1)-Up*.022f,v);
    });
    const auto core=[](float u,float v){return V3{1.180f+.638f*u,.391f*v,.676f-.23f*u};};
    skin(g,carbon,1,1,core);
    for(int i=0;i<15;++i) g.beam(core(i/14.f,0),core(i/14.f,1),.012f,.015f,alloy);
    g.beam(core(0,1),core(1,1),.053f,.039f,black);
    g.tube(core(.06f,1),{1.07f,.476f,.501f},.021f,seal,9);
    g.beam({1.06f,0,.57f},{1.025f,.447f,.601f},.063f,.041f,carbon);
}

// Carry the roof arc through the curved header into the two screens.
// x follows the drip rail, while the middle of the front glass bows forward.
V3 canopy(float x,float v) {
    const float center=section(x,{{deck,.926f},{-1.394f,1.024f},{-.898f,1.178f},
        {-.602f,1.256f},{-.302f,1.295f},{-.101f,1.288f},{.048f,1.248f},
        {.246f,1.146f},{cowl,.900f}});
    const float half=section(x,{{deck,.565f},{-.84f,.543f},{-.347f,.566f},
        {.048f,.589f},{cowl,.735f}});
    const float fall=section(x,{{deck,.013f},{-.834f,.047f},{-.271f,.059f},
        {.048f,.051f},{cowl,.035f}});
    const float bow=section(x,{{deck,0},{-.891f,-.041f},{-.433f,0},{.048f,.063f},{cowl,.094f}});
    const float channel=.009f*smooth(-.86f,-.57f,x)*smooth(.048f,-.172f,x)
                      *smooth(.14f,.32f,v)*smooth(.86f,.56f,v);
    return {x+bow*(1-v*v),half*v,center-fall*v*v+channel};
}

V3 quarter(float x,float v) {
    const V3 low=sill(x),high=canopy(x,1);
    return lerp(low,high,v)+across*((high.z-low.z)*.216f*v*(1-v));
}

void greenhouse(Geo g,Mat paint) {
    const auto span=[&](float a,float b,float c,float d,int n,int k,Mat m) {
        skin(g,m,n,k,[&](float u,float v){return canopy(lerp(a,b,u),lerp(c,d,v));});
    };
    span(deck,-1.553f,0,1,4,16,black);
    span(-1.553f,-.824f,0,.944f,14,16,window);
    span(-1.553f,-.824f,.944f,1,14,2,black);
    span(-.824f,-.795f,0,1,1,16,seal);
    span(-.795f,.048f,0,1,19,16,paint);
    span(.048f,.073f,0,1,2,16,black);
    span(.073f,.639f,0,.956f,13,16,window);
    span(.073f,.639f,.956f,1,13,2,black);
    span(.639f,cowl,0,1,3,16,black);
    for(float x:{-.824f,.048f,.639f})
        piping(g,seal,.004f,15,[&](float v){return canopy(x,v);});
    g.beam(canopy(.654f,.1f)+Up*.008f,canopy(.639f,.757f)+Up*.007f,.013f,.011f,seal);
    g.beam(canopy(.662f,.831f),canopy(.646f,.50f)+Up*.012f,.016f,.013f,carbon);

    const auto reveal=[](float x,float v) {
        const float top=section(x,{{-1.19f,.34f},{-1.088f,.565f},{-.722f,.755f},
            {-.344f,.853f},{-.083f,.841f},{.12f,.764f},{.406f,.61f},{.531f,.229f}});
        const float base=section(x,{{-1.19f,.33f},{-1.05f,.135f},{-.586f,.052f},
            {.26f,.050f},{.48f,.128f},{.531f,.218f}});
        return lerp(base,top,v);
    };
    const auto side=[&](float a,float b,int n,Mat m) {
        for(int band=0;band<5;++band) {
            skin(g,band==2?m:band==1||band==3?black:paint,n,band==2?5:band==4?3:1,
                [&](float u,float v) {
                    const float x=lerp(a,b,u);
                    const float lo=reveal(x,0),hi=reveal(x,1);
                    const float edge=std::min(.047f,.45f*(hi-lo));
                    const float boundary[]={0,lo,lo+edge,hi-edge,hi,1};
                    return quarter(x,lerp(boundary[band],boundary[band+1],v));
                },true);
        }
    };
    side(-1.19f,-.568f,15,window);
    side(-.568f,-.486f,3,black);
    side(-.486f,.531f,22,window);
    for(float end:{0.f,1.f}) {
        skin(g,paint,10,6,[&](float u,float v){
            return quarter(end>0?lerp(.531f,cowl,u):lerp(deck,-1.19f,u),v);
        },true);
        piping(g,seal,.005f,32,[&](float u){
            const float x=lerp(-1.19f,.531f,u);
            return quarter(x,reveal(x,end));
        });
    }
    piping(g,seal,.0035f,12,[](float u){return quarter(-.501f,u);});
    piping(g,seal,.003f,12,[](float u){return canopy(lerp(-.793f,.048f,u),.976f);});

    const auto fence=[](float u,float v) {
        const float x=lerp(-.921f,-.344f,u);
        return canopy(x,.907f+.051f*v)+Up*(.037f*v*smooth(1,.704f,u)*smooth(0,.103f,u));
    };
    skin(g,carbon,10,1,fence,true);
    piping(g,black,.005f,10,[&](float u){return fence(u,1);});
}

void door(Geo g,Mat paint) {
    for(float end:{0.f,1.f}) {
        const float x=end>0?.611f:-.501f;
        piping(g,seal,.003f,9,[&](float u){return wing(x,u);});
        piping(g,seal,.003f,12,[&](float u){
            const float a=x+(end>0?.077f:.194f)*smooth(.258f,1.f,u);
            return flank(a,lerp(ridge(x),.223f,u));
        });
    }
    piping(g,seal,.003f,19,[](float u){return flank(lerp(-.307f,.688f,u),.223f);});
    const auto grab=[](float u,float v){
        const float x=lerp(-.451f,-.221f,u);
        const float bump=std::sin(Pi*u);
        return wing(x,.807f+.094f*v*bump)+across*(.003f+.023f*bump*std::sin(Pi*v))+Up*.005f;
    };
    skin(g,black,9,3,grab);
    skin(g,paint,9,5,[&](float u,float v){return grab(u,.75f*v)+across*.006f;});

    const V3 base=wing(.377f,.40f);
    g.cone(base,{.366f,.849f,.928f},.044f,.028f,black,10);
    g.beam({.366f,.849f,.913f},{.323f,.915f,.946f},.038f,.042f,carbon);
    const auto pod=[](float u,float v) {
        const float a=Tau*v,r=std::sqrt(1-.994f*u*u);
        const float y=.104f*r*std::cos(a);
        return V3{.242f+.184f*u-.171f*y,.909f+y,.959f+.065f*r*std::sin(a)-.064f*y};
    };
    skin(g,paint,8,10,[&](float u,float v){return pod(u,.5f*v);},true);
    skin(g,carbon,8,10,[&](float u,float v){return pod(u,.5f+.5f*v);},true);
    const V3 center{.241f,.909f,.959f};
    skin(g,black,20,1,[&](float u,float v){return lerp(center,pod(0,u),.866f+.134f*v);});
    skin(g,steel(0x738592,.11f),20,2,[&](float u,float v){
        return lerp(center,pod(0,u),.865f*v)-along*.001f;
    });
    piping(g,silver,.003f,7,[&](float u){return pod(.225f+.644f*u,0);});
}

void extractors(Geo g) {
    // The slots are pitched across the fender, with two raised turning vanes.
    const auto louvre=[](float u,float v,float lift) {
        const float x=lerp(.977f,1.343f,u)+.061f*v;
        return wing(x,lerp(.475f,.933f,v))+V3{0,.68f,1}*lift;
    };
    skin(g,duct,11,7,[&](float u,float v){return louvre(u,v,.004f);});
    for(float end:{0.f,1.f}) {
        piping(g,black,.004f,7,[&](float u){return louvre(u,end,.006f);});
        skin(g,carbon,9,2,[&](float u,float v){
            return louvre(u,end,.004f+v*(end>0?.021f:.008f)*std::sin(Pi*u));
        },true);
    }
    for(float start:{.158f,.537f}) {
        skin(g,carbon,4,8,[&](float u,float v){
            return louvre(start+.23f*u,v,.007f+.029f*(1-u*u)*std::sin(Pi*v));
        });
        skin(g,black,8,1,[&](float u,float v){
            return louvre(start,u,.005f+v*(.002f+.029f*std::sin(Pi*u)));
        },true);
    }

    // The vertical duct in the rear quarter curls over the shoulder line.
    const auto scoop=[](float u,float v) {
        const float x=lerp(-.692f,-.901f,u)+(.011f+.075f*std::sin(Pi*u))*(2*v-1);
        const float z=lerp(.554f,.820f,u);
        const float d=z-ridge(x);
        V3 p=d<0?flank(x,z):wing(x,1-d*1.675f);
        return p+V3{0,.009f,.004f};
    };
    skin(g,duct,14,5,scoop);
    for(float end:{0.f,1.f}) {
        skin(g,carbon,14,2,[&](float u,float v){
            return scoop(u,end)+V3{(2*end-1)*.009f,.011f,.004f}*v;
        },end==0);
        piping(g,black,.005f,12,[&](float u){return scoop(u,end);});
    }
    const auto channel=[](float u,float v) {
        const float x=lerp(.831f,.648f,u);
        return flank(x,lerp(.164f,ridge(x)-.008f,v))+across*(.006f+.019f*(1-u)*v);
    };
    skin(g,duct,6,7,channel);
    for(float end:{0.f,1.f}) {
        const float x=end>0?axle+frontCut:axle-frontCut;
        const auto fence=[&](float u,float v) {
            const float sign=end>0?1.f:-1.f;
            const float z=lerp(.111f,end>0?.508f:.565f,u);
            const float a=x+sign*(.015f+v*(.142f-.067f*u)+.029f*(1-u));
            return flank(a,z)+across*(.014f+.046f*(1-u)*(1-v));
        };
        skin(g,carbon,7,3,fence,end<.5f);
        skin(g,black,7,1,[&](float u,float v){return fence(u,0)-across*(.063f*v);},end>0);
        piping(g,black,.006f,7,[&](float u){return fence(u,0);});
    }
}

// The crowns roll over the bumper beam. Both lower valances use the
// same outer station as the flank so that the returns meet the wheel pods.
void corners(Geo g,Mat paint,float x) {
    for(bool outer:{false,true}) {
        skin(g,paint,outer?10:14,4,[&](float u,float v){
            const V3 top=outer?wing(x,u):x>0?bonnet(x,u):engineCover(x,u);
            V3 p=lerp(wrap(x,top.y,ridge(x)),top,v);
            p.x+=(x>0?.016f:-.002f)*std::sin(Pi*v)*(1-smooth(.715f,.878f,p.y));
            return p;
        },x<0);
    }
}

V3 bumper(float x,float u,float z) {
    const V3 edge=flank(x,z);
    V3 p=wrap(x,edge.y*u,z);
    const float fade=1-smooth(.79f,1.f,u);
    if(x>0)
        p.x+=fade*section(z,{{.169f,.011f},{.229f,-.012f},{.374f,-.019f},{.428f,.012f},{.477f,0}});
    else
        p.x+=fade*section(z,{{.222f,.013f},{.31f,.026f},{.485f,.025f},{.536f,-.050f},
                            {.589f,-.041f},{.676f,0}});
    return p;
}

void nose(Geo g,Mat paint) {
    corners(g,paint,snout);
    const auto chin=[](float u,float v) {
        const float edge=lerp(.914f,.829f,v);
        const float top=.386f+.079f*smooth(.43f,.83f,u);
        return bumper(snout,u*edge,lerp(.169f,top,v));
    };
    skin(g,paint,21,4,[&](float u,float v){
        return lerp(chin(u,1),bumper(snout,u*.829f,.477f),v);
    });
    skin(g,paint,6,9,[&](float u,float v){
        return bumper(snout,lerp(lerp(.914f,.829f,v),1.f,u),lerp(.169f,.465f,v));
    });
    skin(g,paint,6,1,[](float u,float v){return bumper(snout,.829f+.171f*u,.465f+.012f*v);});
    const auto opening=[](float v){return lerp(.627f,.576f,v)-.029f*smooth(.776f,1,v);};
    const auto grille=[&](float u,float v) {
        return chin(u*opening(v),v)-along*(.089f+.021f*u*u);
    };
    skin(g,duct,16,7,grille);
    for(float end:{0.f,1.f}) {
        skin(g,carbon,17,3,[&](float u,float v){
            return lerp(grille(u,end),chin(u*opening(end),end),v);
        },end==0);
    }
    skin(g,carbon,3,8,[&](float u,float v){
        return lerp(grille(1,v),chin(opening(v),v),u);
    });
    skin(g,carbon,7,8,[&](float u,float v){
        return chin(lerp(opening(v),1.f,u),v);
    });
    for(int i=0;i<6;++i) {
        const float v=.089f+.16f*i;
        skin(g,black,10,1,[&](float u,float t){return grille(u,v+.024f*t)+along*.004f;});
    }
    for(int i=0;i<4;++i) {
        const float u=.011f+.293f*i;
        g.beam(grille(u,0)+along*.006f,grille(u,1)+along*.006f,.011f,.009f,carbon);
    }
    const auto marker=[&](float u,float v){
        return chin(.662f+.32f*u,.677f+.19f*v)+along*.009f;
    };
    skin(g,black,9,2,marker);
    skin(g,alloy,8,1,[&](float u,float v){return marker(.12f+.8f*u,.403f+.19f*v)+along*.004f;});
    const auto lip=[](float u,float v) {
        return bumper(snout,u,.169f)+V3{.045f*v,.025f*u*v,-.022f*v};
    };
    skin(g,carbon,23,2,lip,true);
    skin(g,black,23,1,[&](float u,float v){return lip(u,1)-Up*(.021f*v);},true);
    skin(g,duct,23,1,[&](float u,float v){
        return lerp(lip(u,1)-Up*.021f,wrap(snout,u*(breadth(snout)+.006f),.126f),v);
    },true);
    g.quad(lip(1,0),lip(1,1),lip(1,1)-Up*.021f,wrap(snout,breadth(snout)+.006f,.126f),carbon);
}

V3 lens(float y,float z,float depth) {
    return wrap(tail,y,z)-along*(.003f+depth);
}

void rear(Geo g,Mat paint) {
    corners(g,paint,tail);
    skin(g,paint,27,6,[](float u,float v){return bumper(tail,u,lerp(.509f,.676f,v));},true);
    const auto inset=[](float u,float v) {
        return bumper(tail,u*lerp(.924f,.851f,v),lerp(.222f,.509f,v));
    };
    skin(g,black,24,8,inset,true);
    skin(g,paint,6,8,[](float u,float v){
        return bumper(tail,lerp(lerp(.924f,.851f,v),1.f,u),lerp(.222f,.509f,v));
    },true);
    skin(g,carbon,23,2,[&](float u,float v){
        return inset(u,.941f+.056f*v)-along*(.009f*(1-v));
    },true);
    // Side reflectors above the broad outer channels.
    skin(g,ruby,8,2,[&](float u,float v) {
        return inset(.684f+.279f*u,.314f+.114f*v+.049f*u)-along*.017f;
    },true);
    for(float v:{.276f,.47f}) {
        skin(g,carbon,8,1,[&](float u,float t){
            return inset(.64f+.338f*u,v+.059f*u)-along*(.034f*t);
        },v>.4f);
    }
    const auto bar=[](float u,float v){
        const float y=.841f*u-.058f*(1-v)*smooth(.876f,1.f,u);
        const float low=.705f-.020f*smooth(.487f,.54f,y)+.011f*smooth(.63f,.786f,y);
        return lens(y,lerp(low,.776f-.027f*smooth(.705f,.822f,y),v),.001f+.007f*std::sin(Pi*v));
    };
    skin(g,black,30,5,bar,true);
    skin(g,ruby,28,2,[](float u,float v){
        return lens(.774f*u,.734f+.025f*v+.011f*u*u*u,.010f);
    },true);
    skin(g,lit(0xed141e,1.58f),26,1,[](float u,float v){
        return lens(.751f*u,.743f+.010f*v+.008f*u*u*u,.012f);
    },true);
    skin(g,alloy,10,1,[&](float u,float v){return bar(.683f+.232f*u,.127f+.071f*v)-along*.004f;},true);
    for(int i=0;i<4;++i) {
        const float a=.92f+.017f*i;
        skin(g,alloy,1,2,[&](float u,float v){
            return bar(a+.007f*u,.19f+.596f*v)-along*.004f;
        },true);
    }
    // Fixed ducktail under the two planes.
    const auto duck=[](float u,float v) {
        const float x=lerp(-2.202f,-2.043f,u);
        return engineCover(x,v)+Up*((.071f+.032f*v*v)*(1-u)*smooth(1.f,.904f,v));
    };
    skin(g,paint,5,13,duck);
    skin(g,paint,13,2,[&](float u,float v){return lerp(engineCover(-2.202f,u),duck(0,u),v);},true);
    piping(g,seal,.003f,14,[](float u){return engineCover(lerp(tail,deck,u),1);});
    skin(g,black,9,12,[](float u,float v){return engineCover(lerp(-1.999f,deck,u),v*.958f)+Up*.006f;});
    for(int i=0;i<6;++i) {
        const float v=.097f+.146f*i;
        skin(g,carbon,8,1,[&](float u,float t){
            return engineCover(lerp(-1.987f,deck,u),v)+Up*(.006f+.032f*t*std::sin(Pi*u));
        },true);
        piping(g,black,.006f,5,[&](float u){
            return engineCover(lerp(-1.987f,deck,u),v)+Up*(.006f+.032f*std::sin(Pi*u));
        });
    }
}

void diffuser(Geo g,const Spec& s) {
    const auto ramp=[](float u,float v){
        const float y=.861f*v;
        const float z=.112f+u*u*(.104f-.039f*smooth(.58f,.767f,y))+.024f*smooth(.691f,.844f,y);
        return wrap(lerp(-1.688f,-2.217f,u),y,z);
    };
    skin(g,carbon,8,16,ramp);
    skin(g,carbon,20,3,[&](float u,float v){
        const V3 p=bumper(tail,u,.222f);
        return lerp(ramp(1,u),p,v)-along*(.012f*std::sin(Pi*v));
    },true);
    skin(g,carbon,20,3,[&](float u,float v) {
        const float z=.222f+.083f*v+.016f*smooth(.65f,.77f,u);
        return bumper(tail,u*.929f,z)-along*(.026f-.011f*v);
    },true);
    for(float f:{.206f,.398f,.585f,.775f}) {
        const auto vane=[&](float u,float v){
            const V3 p=ramp(.105f+.895f*u,f-.066f*(1-u));
            return lerp(p,V3{p.x+.037f*v,p.y+.021f*u,.092f+.019f*u},v);
        };
        skin(g,carbon,7,1,vane,true);
        piping(g,black,.006f,6,[&](float u){return vane(u,1);});
    }
    const V3 tip=s.tailpipe;
    g.cone(tip+along*.145f,tip+along*.017f,.076f,.065f,duct,18);
    g.tube(tip+along*.11f,tip,s.outlet,alloy,20,false);
    g.torus(tip,along,s.outlet-.004f,.005f,silver,20,5);
    g.tube(tip+along*.037f,tip+along*.006f,s.outlet-.008f,duct,20);
    const auto spat=[](float u,float v){
        const float x=lerp(-1.963f,-1.645f,u)-.041f*v;
        return flank(x,lerp(bottom(x),.480f-.045f*(1-u),v))+across*(.009f+.025f*u);
    };
    skin(g,carbon,6,4,spat,true);
    piping(g,black,.008f,6,[&](float u){return spat(1,u);});
}

// A slotted two-element wing. Both struts hook over the rounded leading
// edge, leaving the underside of the main plane clean.
V3 foil(bool flap,float u,float v,float side) {
    const float rise=flap?.069f:.049f;
    const float x=flap?lerp(-2.092f,-2.246f,u):lerp(-1.744f,-2.084f,u);
    const float thickness=(flap?.013f:.024f)*std::sqrt(u)*(1-u)*2.58f;
    const float z=(flap?1.240f:1.183f)+rise*u-.021f*std::sin(Pi*u)+side*thickness;
    return {x+.046f*v*v,.931f*v,z+.009f*v*v};
}

void wingAssembly(Geo g) {
    for(bool flap:{false,true}) {
        for(float face:{-1.f,1.f}) {
            skin(g,carbon,13,9,[&](float u,float v){
                return foil(flap,.5f-.5f*std::cos(Pi*u),v,face);
            },face>0);
        }
    }
    const auto plate=[](float u,float v) {
        const float x=lerp(-2.253f,-1.657f,u)+.073f*(1-v)*u+.033f*v*(1-u);
        const float low=section(u,{{0,1.241f},{.28f,1.147f},{.81f,1.098f},{1,1.102f}});
        const float high=section(u,{{0,1.316f},{.303f,1.314f},{.869f,1.264f},{1,1.147f}});
        return V3{x,.931f,lerp(low,high,v)};
    };
    skin(g,carbon,16,5,[&](float u,float v){return plate(u,v)+across*.004f;},true);
    skin(g,black,16,5,[&](float u,float v){return plate(u,v)-across*.004f;});
    for(float end:{0.f,1.f}) {
        piping(g,black,.006f,14,[&](float u){return plate(u,end);});
        piping(g,black,.006f,3,[&](float u){return plate(end,u);});
    }
    const auto hook=[](float u,float v,float side) {
        const float y=.335f+.013f*side;
        const V3 start{-1.744f-.107f*v,y,.862f};
        const V3 top{-1.613f-.093f*v,y,1.286f-.037f*v};
        const V3 mount{-1.920f+.016f*v,y,1.281f-.048f*v};
        if(u<.62f) return bezier(start,{-1.671f-.102f*v,y,1.019f},
            {-1.515f-.113f*v,y,top.z},top,u/.62f);
        return bezier(top,top-along*.070f,mount+along*.076f,mount,(u-.62f)/.38f);
    };
    for(float side:{-1.f,1.f}) {
        skin(g,black,16,2,[&](float u,float v){return hook(u,v,side);},side>0);
        skin(g,carbon,16,1,[&](float u,float v){return hook(u,side>0?1.f:0.f,2*v-1);},side<0);
    }
    skin(g,black,1,1,[&](float u,float v){return hook(1,u,2*v-1);});
    g.beam({-1.903f,.335f,.884f},{-1.741f,.335f,1.152f},.022f,.038f,black);
    g.beam({-1.908f,.335f,1.255f},foil(false,.48f,.362f,1),.047f,.039f,black);
    g.beam({-1.917f,.335f,1.250f},foil(true,.15f,.362f,1),.016f,.019f,alloy);
    g.tube({-1.877f,.318f,1.253f},{-1.877f,.352f,1.253f},.011f,alloy,9);
    g.tube({-1.802f,.318f,1.255f},{-1.802f,.352f,1.255f},.010f,alloy,9);
}

} // namespace

void gt3RS(Geo g,const Spec& s,Mesh* hood) {
    Mesh right,panel;
    Geo half{right};
    const Mat paint=lacquer(s.color);
    flanks(half,paint);
    shoulders(half,paint);
    headlight(half,paint,s.head);
    greenhouse(half,paint);
    door(half,paint);
    extractors(half);
    nose(half,paint);
    rear(half,paint);
    diffuser(half,s);
    wingAssembly(half);
    if(hood) radiator(half);
    lid({panel},paint);
    mirrorBody(g,right);
    mirrorBody(hood?Geo{*hood}:g,panel);
    g.box(s.plate+along*.032f,{.047f,.423f,.178f},black);
    g.box(s.plate+V3{.019f,0,.091f},{.042f,.449f,.010f},carbon);
    g.tube(s.plate+V3{.009f,0,.082f},s.plate+V3{-.005f,0,.082f},.009f,glass(),9);
}

void gt3RSLamps(Geo g,Mat brake,bool reversing) {
    const Mat reverse=reversing?lit(0xf4f6ff,5.f):alloy;
    for(float side:{-1.f,1.f}) {
        const auto light=[&](float y,float z,float d){
            V3 p=lens(y,z,d);
            p.y*=side;
            return p;
        };
        for(int i=0;i<10;++i) {
            const float y=.497f+.027f*i;
            const auto guide=[&](float t,float h) {
                const float a=y+.027f*t;
                return light(a,.735f+.009f*smooth(.50f,.757f,a)+h*.015f,.016f);
            };
            const float a=side>0?1.f:0.f,b=1-a;
            g.quad(guide(a,0),guide(b,0),guide(b,1),guide(a,1),brake);
        }
        for(int i=0;i<3;++i) {
            const float y=.557f+.044f*i;
            const float a=y+(side>0?.041f:0.f),b=2*y+.041f-a;
            g.quad(light(a,.701f,.012f),light(b,.701f,.012f),
                   light(b,.713f,.012f),light(a,.713f,.012f),reverse);
        }
        const V3 p{-1.956f,.024f*side,.879f};
        g.beam(p,p+V3{.229f,0,.05f},.016f,.012f,brake);
    }
}

} // namespace night

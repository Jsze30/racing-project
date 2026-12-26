#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat carbon{0x191d23,.24f,.36f};
constexpr Mat graphite{0x31363e,.29f,.48f};
constexpr Mat cavity{0x06080b,.74f};
constexpr Mat liner=rubber(0x101217);
constexpr Mat seal=rubber(0x080a0e);
constexpr Mat vermilion{0xe01123,.22f,.23f};
constexpr Mat alloy=steel(0xb3bdc5,.23f);
constexpr Mat lens{0x590714,.15f,.37f};
constexpr Mat running=lit(0xe7f5ff,4.3f);
constexpr V3 side{0,1,0}, ahead{1,0,0};
constexpr float axle=1.39f, opening=.398f, spring=.416f;
constexpr float tail=-2.255f, front=2.27f, hinge=.82f, latch=2.23f;
constexpr float sill=.241f, floorZ=.136f;
constexpr float rearPost=-1.635f, post=.592f;
constexpr float beltEnd=-.59f;

template<class Sample>
void piping(Geo g,Mat m,int count,float radius,Sample p) {
    V3 a=p(0.f);
    for(int i=1;i<=count;++i) {
        V3 b=p(float(i)/count);
        g.tube(a,b,radius,m,4,false);
        a=b;
    }
}

// Unroll the corners only beyond the wheel openings, keeping the axles square.
V3 bodyPoint(float x,float y,float z) {
    const float back=smooth(-1.79f,tail,x)*(.066f*y*y+.071f*smooth(.78f,.91f,y));
    const float nose=smooth(1.79f,front,x)*(.209f*y*y+.092f*smooth(.755f,.9f,y));
    return {x+back-nose,y,z};
}

float halfWidth(float x) {
    return section(x,{{tail,.89f},{-2.04f,.928f},{-1.72f,.942f},{-axle,.9475f},
        {-.982f,.937f},{-.57f,.908f},{.22f,.893f},{.82f,.907f},{1.27f,.936f},
        {1.52f,.939f},{1.81f,.933f},{2.095f,.921f},{front,.894f}});
}

float ridge(float x) {
    return section(x,{{tail,.929f},{-2.02f,.958f},{-1.54f,.965f},{-1.18f,.944f},
        {-.67f,.887f},{.28f,.849f},{.875f,.855f},{1.38f,.863f},{1.69f,.828f},
        {1.91f,.758f},{2.13f,.644f},{front,.561f}});
}

float bonnetWidth(float x) {
    return section(x,{{hinge,.632f},{1.21f,.615f},{1.71f,.589f},{2.04f,.557f},{front,.541f}});
}

V3 bonnet(float x,float v) {
    const float crown=section(x,{{hinge,.963f},{1.137f,.943f},{1.46f,.906f},
        {1.837f,.838f},{2.103f,.758f},{latch,.712f},{front,.684f}});
    const float spine=.67f-.31f*smooth(1.12f,latch,x);
    const float fold=smooth(hinge,1.15f,x)*smooth(latch,1.91f,x);
    const float z=crown-.022f*v*v+fold*(.013f*smooth(spine-.13f,spine,v)-.035f*smooth(spine,spine+.26f,v));
    return bodyPoint(x,bonnetWidth(x)*v,z);
}

float waist(float x) {
    return section(x,{{rearPost,1.032f},{-1.11f,1.008f},{beltEnd,.986f},{post,.934f}});
}

float glassWidth(float x) {
    return section(x,{{rearPost,.666f},{-1.09f,.783f},{-.42f,.806f},{.289f,.797f},{post,.773f}});
}

V3 trunk(float x,float v) {
    const float z=section(x,{{tail,1.008f},{-2.208f,1.022f},{-2.12f,1.011f},{rearPost,1.052f}});
    return bodyPoint(x,v*lerp(.552f,.666f,smooth(tail,rearPost,x)),z-.020f*v*v);
}

V3 belt(float x) {
    if(x<rearPost) return trunk(x,1);
    if(x>post) return lerp(V3{post,.773f,.934f},bonnet(hinge,1),sat((x-post)/(hinge-post)));
    return {x,glassWidth(x),waist(x)};
}

// The high rear haunch fades into a long, sharply pressed door crease.
V3 shoulder(float x,float v) {
    const V3 inner=x>=hinge?bonnet(x,1):belt(x);
    const float rise=smooth(.64f,1.27f,x)*smooth(2.19f,1.68f,x);
    const float hip=smooth(-.49f,-1.33f,x)*smooth(tail,-1.956f,x);
    const float dome=section(v,{{0,0},{.33f,.154f},{.62f,.397f},{.86f,.699f},{1,1}});
    const float t=lerp(v,dome,std::max(rise,hip));
    const float bow=(.007f+.037f*rise+.011f*hip)*std::sin(Pi*v);
    return bodyPoint(x,lerp(inner.y,halfWidth(x),v),lerp(inner.z,ridge(x),t)+bow);
}

V3 flank(float x,float z) {
    const float door=smooth(-1.044f,-.72f,x)*smooth(1.055f,.805f,x);
    const float t=sat((z-sill)/(ridge(x)-sill));
    const float draw=section(t,{{0,.025f},{.14f,.022f},{.32f,.009f},{.69f,.002f},{.92f,.004f},{1,0}});
    const float swage=section(z,{{sill,.014f},{.296f,.016f},{.345f,.036f},{.489f,.023f},{.745f,.006f},{.84f,0}});
    return bodyPoint(x,halfWidth(x)-draw-door*swage,z);
}

void arch(Geo g,Mat paint,bool forward) {
    const float x0=forward?axle:-axle, inner=forward?.436f:.613f;
    const auto lip=[&](float u,float v) {
        float x=x0-(opening+.028f*v)*std::cos(Pi*u);
        float z=spring+(.391f+.028f*v)*std::sin(Pi*u);
        V3 p=flank(x,z);
        p.y=std::min(.9475f,p.y+.006f*(1-v));
        return p;
    };
    skin(g,paint,32,2,lip,true);
    skin(g,paint,32,3,[&](float u,float v){
        V3 p=lip(u,1);
        return flank(p.x,lerp(p.z,ridge(p.x),v));
    },true);
    const auto well=[&](V3 p,float v){
        p.y=lerp(p.y,inner,v);
        return p;
    };
    skin(g,carbon,32,1,[&](float u,float v){return well(lip(u,0),.053f*v);});
    skin(g,liner,32,1,[&](float u,float v){return well(lip(u,0),lerp(.053f,1.f,v));});
    for(int i=0;i<32;++i)
        g.tri({x0,inner,spring},well(lip(i/32.f,0),1),well(lip((i+1)/32.f,0),1),liner);
    for(float sign:{-1.f,1.f}) {
        const auto leg=[&](float u,float v) {
            return flank(x0+sign*(opening+.028f*u),lerp(sill,spring,v))+side*(.006f*(1-u));
        };
        skin(g,paint,1,4,leg,sign>0);
        skin(g,liner,4,1,[&](float u,float v){return well(leg(0,u),v);},sign>0);
        skin(g,liner,1,1,[&](float u,float v){return well(leg(0,0)-Up*((sill-floorZ)*(1-u)),v);},sign>0);
    }
    skin(g,liner,1,1,[&](float u,float v){
        return V3{x0+opening*(2*u-1),inner,lerp(floorZ,spring,v)};
    },true);
    skin(g,carbon,1,1,[&](float u,float v){return V3{x0+opening*(2*u-1),inner*v,floorZ};},true);
}

void shell(Geo g,Mat paint) {
    for(bool forward:{false,true}) arch(g,paint,forward);
    const auto sheet=[&](float lo,float hi,int count) {
        skin(g,paint,count,12,[&](float u,float v){
            float x=lerp(lo,hi,u);
            return flank(x,lerp(sill,ridge(x),v));
        },true);
    };
    constexpr float outer=axle+opening+.028f, inner=axle-opening-.028f;
    sheet(tail,-outer,12);
    sheet(-inner,inner,24);
    sheet(outer,front,12);
    const auto strip=[&](float lo,float hi,int count){
        skin(g,paint,count,9,[&](float u,float v){return shoulder(lerp(lo,hi,u),v);});
    };
    strip(tail,rearPost,13);
    strip(rearPost,-1.12f,9);
    strip(-1.12f,post,25);
    strip(post,hinge,5);
    strip(hinge,1.81f,17);
    strip(1.81f,front,13);
    skin(g,paint,13,12,[](float u,float v){return trunk(lerp(tail,rearPost,u),v);});
    skin(g,paint,2,14,[](float u,float v){return bonnet(lerp(latch,front,u),v);});
    piping(g,seal,12,.0027f,[](float u){return trunk(lerp(tail,rearPost,u),1);});
    for(int region=0;region<3;++region) {
        const float lo=region==0?tail:region==1?-axle+opening:axle+opening;
        const float hi=region==0?-axle-opening:region==1?axle-opening:front;
        const auto skirt=[&](float u,float v){
            const float x=lerp(lo,hi,u);
            const V3 p=flank(x,sill);
            const float kick=.029f*smooth(.48f,.966f,std::abs(x));
            const float y=p.y+section(v,{{0,0},{.57f,.019f},{.76f,.052f+kick},{1,.048f+kick}});
            return bodyPoint(x,std::min(.9475f,y),lerp(sill,floorZ,v));
        };
        skin(g,carbon,16,5,[&](float u,float v){return skirt(u,.805f*v);});
        skin(g,vermilion,16,1,[&](float u,float v){return skirt(u,.805f+.118f*v);});
        skin(g,graphite,16,1,[&](float u,float v){return skirt(u,.923f+.077f*v);});
        skin(g,carbon,16,1,[&](float u,float v){
            return bodyPoint(lerp(lo,hi,u),skirt(u,1).y*v,floorZ);
        },true);
        for(float end:{0.f,1.f}) skin(g,liner,5,1,[&](float u,float v){
            return lerp(skirt(end,u),flank(lerp(lo,hi,end),sill)-Up*((sill-floorZ)*u),v);
        },end>0);
    }
}

V3 windshield(float t,float v) {
    const float x=lerp(.788f-.196f*v*v,.009f-.095f*v*v,t)+.056f*t*(1-t);
    const float z=lerp(.965f-.031f*v*v,1.332f-.036f*v*v,t)+.052f*t*(1-t);
    return {x,v*lerp(.773f,.606f,t)+.045f*t*(1-t)*v,z};
}

V3 backlight(float t,float v) {
    V3 p=lerp(trunk(rearPost,v),V3{-.852f+.032f*v*v,.583f*v,1.322f-.042f*v*v},t);
    p.z+=.045f*t*(1-t);
    p.y+=.042f*v*t*(1-t);
    return p;
}

V3 roof(float u,float v) {
    V3 p=lerp(backlight(1,v),windshield(1,v),u);
    p.z+=(.172f-.047f*v*v)*u*(1-u);
    p.y+=.054f*v*u*(1-u);
    return p;
}

V3 sideWindow(float x,float t) {
    const V3 a=backlight(t,1), b=windshield(t,1);
    const float u=sat((x-a.x)/(b.x-a.x));
    V3 p=lerp(a,b,u);
    const float baseX=lerp(rearPost,post,u);
    const V3 base=belt(baseX)-lerp(backlight(0,1),windshield(0,1),u);
    p+=base*(1-t)+(roof(u,1)-lerp(backlight(1,1),windshield(1,1),u))*t;
    p.y+=.069f*std::sin(Pi*u)*t*(1-t);
    return p;
}

float glassEdge(int edge,float t) {
    switch(edge) {
    case 0: return backlight(t,1).x;
    case 1: return section(t,{{0,-1.122f},{.12f,-1.103f},{.57f,-.971f},{.77f,-.863f},{.9f,-.706f},{1,-.697f}});
    case 2: return beltEnd-.076f*t;
    case 3: return beltEnd+.037f-.076f*t;
    case 4: return windshield(t,1).x-.073f-.037f*smooth(.65f,.92f,t);
    default: return windshield(t,1).x;
    }
}

void glazing(Geo g,Mat paint) {
    const auto pane=[&](auto sample,bool rear) {
        skin(g,glass(),12,14,sample,!rear);
        for(float t:{0.f,1.f})
            piping(g,seal,14,.009f,[&](float u){return sample(t,u);});
        piping(g,seal,12,.011f,[&](float u){return sample(u,1);});
    };
    pane(windshield,false);
    pane(backlight,true);
    skin(g,carbon,13,14,roof);
    skin(g,carbon,3,14,[](float u,float v){return lerp(windshield(0,v),bonnet(hinge,v),u);});
    for(int band=0;band<5;++band) {
        const auto piece=[&](float u,float t){
            return sideWindow(lerp(glassEdge(band,t),glassEdge(band+1,t),u),t);
        };
        const bool window=band==1||band==3;
        const int count=band==3?15:band==2?1:6;
        const Mat surface=window?glass():band==2?carbon:paint;
        skin(g,surface,count,12,[&](float u,float v){return piece(u,.903f*v);},true);
        skin(g,paint,count,3,[&](float u,float v){return piece(u,.903f+.097f*v);},true);
        if(window) {
            for(float end:{0.f,1.f}) {
                piping(g,seal,count,.008f,[&](float u){return piece(u,.903f*end);});
                piping(g,seal,12,.007f,[&](float u){return piece(end,.903f*u);});
            }
        }
    }
    piping(g,seal,13,.004f,[](float u){return roof(u,1);});
    const auto wiper=[](float u){return windshield(.043f+.014f*std::sin(Pi*u),.059f+.772f*u)+Up*.006f;};
    piping(g,carbon,10,.0065f,wiper);
    g.beam(windshield(.01f,.13f),wiper(.58f),.015f,.009f,graphite);
    for(int i=0;i<7;++i) {
        const float t=.115f+i*.114f;
        skin(g,Mat{0x473835,.42f,.38f},9,1,[&](float u,float v){return backlight(t-.004f*v,u)+Up*.0015f;});
    }
}

void doors(Geo g) {
    for(bool forward:{false,true}) {
        const float start=forward?post-.073f:beltEnd;
        const float end=forward?.684f:-.661f;
        piping(g,seal,9,.0031f,[&](float u){return shoulder(lerp(start,end,smooth(0,1,u)),u);});
        piping(g,seal,18,.0031f,[&](float u) {
            const float x=forward?section(u,{{0,end},{.26f,.699f},{.74f,.651f},{1,.617f}})
                                 :section(u,{{0,end},{.19f,-.649f},{1,-.368f}});
            return flank(x,lerp(ridge(x),sill,u))+side*.0015f;
        });
    }
    piping(g,seal,13,.003f,[](float u){return flank(lerp(-.368f,.617f,u),sill);});
    const auto handle=[](float u,float v){
        float x=lerp(-.635f,-.446f,u);
        return flank(x,lerp(.782f,.827f,v)+.009f*(1-u))+side*.004f;
    };
    skin(g,graphite,7,2,handle,true);
    g.ellipsoid(handle(.59f,.53f),{.069f,.009f,.016f},cavity,12,5);
    g.ellipsoid(handle(.59f,.53f)+side*.009f,{.06f,.009f,.009f},alloy,12,5);
    g.ellipsoid(handle(.104f,.5f)+side*.004f,{.008f,.003f,.01f},seal,8,4);

    // The triangular side outlet starts at the bright fender spear.
    const auto outlet=[](float u,float v){
        return flank(lerp(.663f,.929f,u)+v*(.012f+.035f*u),lerp(.371f,.731f,u))+side*.005f;
    };
    skin(g,cavity,10,3,outlet);
    skin(g,graphite,10,1,[&](float u,float v){return outlet(u,.145f+.185f*v)+side*.003f;});
    skin(g,alloy,7,2,[](float u,float v){
        float x=lerp(.707f,.979f,u)-.039f*(1-v)*u;
        return flank(x,lerp(.746f-.034f*u,.766f,v))+side*.006f;
    },true);
    for(int i=0;i<2;++i) {
        const float u=.26f+.31f*i;
        g.beam(outlet(u,0),outlet(u,1),.006f,.005f,graphite);
    }
    const auto slot=[](float u,float v){
        const float x=1.192f+.474f*u+.062f*v;
        return shoulder(x,lerp(.668f+.105f*u,.941f-.067f*u,v))+Up*.005f+side*.002f;
    };
    skin(g,cavity,14,4,slot);
    for(int i=0;i<6;++i) {
        skin(g,graphite,2,4,[&](float u,float v){
            return slot((i+.04f+.821f*u)/6.f,v)+Up*(.010f-.008f*u);
        });
    }
    skin(g,Mat{0x842b0b,.24f,.32f},5,1,[](float u,float v){
        float x=1.779f+.163f*u-.036f*v;
        return flank(x,.635f+.037f*v+.021f*u)+side*.004f;
    },true);
    skin(g,lens,3,5,[](float u,float v){
        return flank(-2.163f+.023f*u+.049f*v,.684f+.172f*v)+side*.004f;
    },true);
    piping(g,seal,10,.0025f,[](float u){return flank(-2.15f+.411f*u,.673f-.065f*u);});

    const V3 foot=shoulder(.302f,.57f);
    g.cone(foot-side*.011f,V3{.271f,.934f,1.007f},.043f,.031f,carbon,10);
    const auto cap=[](float u,float v){
        const float y=lerp(.885f,1.076f,u);
        const float k=.53f+.47f*std::sin(Pi*u);
        return V3{.233f-.038f*u+.094f*k*std::sin(Pi*v),y,1.047f+.021f*u-.068f*k*std::cos(Pi*v)};
    };
    skin(g,carbon,10,5,[&](float u,float v){return cap(u,v*.423f);});
    skin(g,vermilion,10,1,[&](float u,float v){return cap(u,.423f+.068f*v);});
    skin(g,carbon,10,6,[&](float u,float v){return cap(u,.491f+.509f*v);});
    skin(g,glass(0x657887),10,3,[&](float u,float v){return lerp(cap(u,0),cap(u,1),v);},true);
    for(float end:{0.f,1.f}) skin(g,carbon,10,1,[&](float u,float v){
        return lerp(cap(end,u),lerp(cap(end,0),cap(end,1),.045f+.91f*u),v);
    },end>0);
}

void engineCover(Geo g,Mat paint) {
    const auto top=[](float u,float v){return bonnet(lerp(hinge,latch,u),v);};
    const auto bottom=[&](float u,float v){return top(u,v)-Up*(.021f+.009f*std::sin(Pi*u));};
    skin(g,paint,27,18,top);
    skin(g,graphite,14,7,bottom,true);
    skin(g,seal,27,1,[&](float u,float v){return lerp(top(u,1),bottom(u,1),v);});
    piping(g,seal,27,.0031f,[&](float u){return top(u,1);});
    for(float end:{0.f,1.f}) {
        skin(g,seal,18,1,[&](float u,float v){return lerp(top(end,u),bottom(end,u),v);},end>0);
        piping(g,seal,18,.0031f,[&](float u){return top(end,u);});
    }
    // Paired NACA inlets taper to a point toward the radiator.
    const auto duct=[](float u,float v){
        const float x=1.254f+.449f*u+.024f*v;
        const float span=section(u,{{0,.154f},{.24f,.134f},{.76f,.037f},{1,.019f}});
        const float y=.373f-.067f*u+span*(v-.5f);
        return bonnet(x,y/bonnetWidth(x))+Up*.006f;
    };
    skin(g,carbon,12,5,duct);
    skin(g,cavity,8,3,[&](float u,float v){return duct(.107f+.69f*u,.103f+.794f*v)+Up*.002f;});
    skin(g,graphite,3,5,[&](float u,float v){
        return duct(.144f*u,v)+Up*(.018f*u*std::sin(Pi*v));
    });
    skin(g,cavity,1,5,[&](float u,float v){
        return duct(.144f,v)+Up*(.018f*(1-u)*std::sin(Pi*v));
    });
    piping(g,carbon,9,.009f,[&](float u){return bottom(.08f+.83f*u,.835f-.49f*u);});
}

void engineBay(Geo g) {
    const auto rim=[](float u,float v){return bonnet(lerp(hinge,latch,u),v);};
    const auto bay=[](float u,float v){return V3{lerp(.912f,2.056f,u),.421f*v,.446f};};
    skin(g,liner,1,1,bay);
    skin(g,graphite,16,2,[&](float u,float v){return lerp(rim(u,1),bay(u,1),v);},true);
    for(float end:{0.f,1.f})
        skin(g,carbon,12,2,[&](float u,float v){return lerp(rim(end,u),bay(end,u),v);},end==0);
    piping(g,seal,16,.012f,[&](float u){return rim(u,1)-Up*.014f;});
    g.box({1.329f,.153f,.606f},{.64f,.305f,.293f},steel(0x555962,.47f));
    g.ellipsoid({1.328f,.114f,.756f},{.311f,.109f,.074f},graphite,14,7);
    g.beam({1.124f,.188f,.78f},{1.53f,.188f,.78f},.072f,.032f,vermilion);
    for(int i=0;i<3;++i) {
        const float x=1.173f+.15f*i;
        g.tube({x,.042f,.785f},{x,.281f,.694f},.041f,alloy,9);
    }
    g.box({1.792f,.284f,.577f},{.223f,.207f,.229f},carbon);
    for(int i=0;i<6;++i)
        g.beam({1.71f+i*.031f,.206f,.695f},{1.71f+i*.031f,.36f,.695f},.011f,.009f,graphite);
    g.tube({1.589f,.131f,.739f},{1.743f,.224f,.628f},.046f,liner,12);
    g.beam({.984f,0,.852f},{1.115f,.428f,.791f},.039f,.033f,alloy);
    g.box({1.991f,.208f,.551f},{.079f,.416f,.205f},graphite);
    g.tube({1.971f,.288f,.654f},{1.971f,.288f,.677f},.034f,alloy,10);
}

// The lamp follows the rolled fender, from the high trailing point to the inside projector.
V3 headlamp(float u,float v) {
    const float x=lerp(1.662f,front,sat(u/.9f));
    const float inner=section(u,{{0,.364f},{.07f,.208f},{.41f,.113f},{.9f,.041f},{1,.117f}});
    const float outer=section(u,{{0,.478f},{.1f,.61f},{.55f,.727f},{.9f,.76f},{1,.742f}});
    V3 p=shoulder(x,lerp(inner,outer,v))+V3{.008f,0,.009f};
    // Wrap the lower edge onto the bumper below the inboard projector.
    const float drop=sat((u-.9f)*10);
    p.x+=drop*lerp(.024f,.004f,v);
    p.z-=drop*lerp(.076f,.008f,v);
    return p;
}

void headlamps(Geo g,const Spec& s) {
    skin(g,carbon,20,6,headlamp);
    skin(g,glass(0x283744),19,6,[](float u,float v){
        return headlamp(.05f+.95f*u,.041f+.91f*v)+V3{.004f,0,.004f};
    });
    for(float end:{0.f,1.f}) {
        piping(g,seal,20,.006f,[&](float u){return headlamp(u,end)+Up*.002f;});
        piping(g,seal,6,.007f,[&](float u){return headlamp(end,u);});
    }
    const V3 axis=unit(V3{.81f,.263f,.66f});
    for(int i=0;i<3;++i) {
        const float r=i==0?.054f:.032f;
        const V3 base=i==0?s.head:headlamp(.854f-.055f*i,.302f+.243f*i);
        const V3 center=base+axis*(i==0?.031f:.023f);
        g.cone(center-axis*.043f,center-axis*.006f,r*1.08f,r,alloy,14,false);
        g.cone(center-axis*.006f,center,r,r*.79f,graphite,14,false);
        g.tube(center-axis*.005f,center-axis*.002f,r*.88f,glass(0x233957),14);
        g.cone(center-axis*.002f,center+axis*.005f,r*.58f,r*.44f,running,12);
    }
    for(int i=0;i<4;++i)
        skin(g,alloy,1,3,[&](float u,float v){
            return headlamp(.165f+.087f*i+.044f*u,.15f+.532f*v)+Up*.009f;
        });
    // The upper light guide runs down the outside and hooks back toward the hood.
    skin(g,running,10,1,[](float u,float v){
        return headlamp(.085f+.47f*u,.743f+.115f*v)+Up*.013f;
    });
    skin(g,running,2,8,[](float u,float v){
        return headlamp(.633f-.135f*v+.069f*u,.074f+.784f*v)+Up*.014f;
    });
    skin(g,alloy,2,6,[](float u,float v){
        return headlamp(.872f+.052f*u,.546f+.349f*v)+V3{.009f,0,.011f};
    });
}

V3 grille(float u,float v) {
    const float wide=section(v,{{0,.39f},{.514f,.521f},{.918f,.449f},{1,.421f}});
    return bodyPoint(front+.028f-.016f*v,wide*u,lerp(.492f,.628f,v)-.011f*u*u);
}

V3 chin(float u,float v) {
    const float z=lerp(.16f,.393f,v)+(.031f*v+.014f)*u*u;
    return bodyPoint(front+.031f,.411f*u,z);
}

void face(Geo g,Mat paint) {
    const auto brow=[](float u) {
        return u<.61f?bonnet(front,u/.61f):shoulder(front,(u-.61f)/.39f);
    };
    const auto cheek=[](float u,float v) {
        V3 p=lerp(grille(1,v),flank(front,lerp(.43f,ridge(front),v)),u);
        p.x+=.036f*std::sin(Pi*u);
        return p;
    };
    const auto bridge=[&](float u,float v) {
        V3 p=lerp(u<.492f?chin(u/.492f,1):lerp(chin(1,1),flank(front,.43f),(u-.492f)/.508f),
                  u<.492f?grille(u/.492f,0):cheek((u-.492f)/.508f,0),v);
        p.x+=.026f*std::sin(Pi*v);
        return p;
    };
    for(int i=0;i<2;++i) {
        const auto band=[&](float u,float v){
            return lerp(i==0?grille(u,1):cheek(u,1),brow(i==0?.61f*u:.61f+.39f*u),v);
        };
        skin(g,paint,14,3,band);
        skin(g,paint,14,4,[&](float u,float v){return bridge(i==0?.492f*u:.492f+.508f*u,v);});
    }
    skin(g,paint,14,8,cheek);
    const auto frame=[](float u,float v,float d){
        return grille(u*(1-.113f*d),lerp(v,.5f,.322f*d))-ahead*(d*.017f);
    };
    for(float end:{0.f,1.f}) {
        skin(g,carbon,13,2,[&](float u,float v){return frame(u,end,v);},end>0);
        skin(g,graphite,13,1,[&](float u,float v){return frame(u,end,1)-ahead*(.041f*v);},end>0);
    }
    skin(g,carbon,8,2,[&](float u,float v){return frame(1,u,v);});
    skin(g,graphite,8,1,[&](float u,float v){return frame(1,u,1)-ahead*(.041f*v);});
    skin(g,cavity,12,8,[&](float u,float v){return frame(u,v,1)-ahead*.041f;});
    for(int i=1;i<=3;++i)
        piping(g,carbon,7,.0031f,[&](float u){return frame(u,i*.25f,1)-ahead*.035f;});
    skin(g,cavity,9,3,[](float u,float v){return chin(u,v)-ahead*.076f;});
    for(float end:{0.f,1.f})
        skin(g,carbon,9,1,[&](float u,float v){return chin(u,end)-ahead*(v*.076f);},end>0);
    skin(g,graphite,3,1,[](float u,float v){return chin(1,u)-ahead*(v*.076f);});
    for(int i=1;i<=6;++i)
        piping(g,carbon,6,.005f,[&](float u){return chin(u,i/7.f)-ahead*.067f;});
    // Twin carbon canards over the six-cell daytime strip.
    const auto scoop=[](float u,float v) {
        const float z=lerp(sill,.43f,v);
        V3 p=lerp(chin(1,v),flank(front,z),u);
        p.z-=.021f*std::sin(Pi*u)*(1-v);
        return p;
    };
    const auto well=[&](float u,float v){
        return scoop(.114f+.749f*u,.088f+.912f*v)-ahead*.049f;
    };
    skin(g,cavity,10,4,well);
    for(float end:{0.f,1.f}) {
        skin(g,end>0?paint:vermilion,4,2,[&](float u,float v){return lerp(scoop(end,u),well(end,u),v);},end==0);
        skin(g,carbon,10,2,[&](float u,float v){return lerp(scoop(u,end),well(u,end),v);},end>0);
    }
    for(float t:{.232f,.648f}) {
        const auto vane=[&](float u,float v){
            const float x=.236f+.598f*u;
            return lerp(well(x,t),scoop(x,t)+ahead*(.035f+.029f*(1-u)),v)+Up*(.018f*u-.011f*v);
        };
        skin(g,graphite,8,2,vane,true);
        skin(g,carbon,8,1,[&](float u,float v){return vane(u,1)-Up*(.015f*v);},true);
    }
    for(int i=0;i<6;++i) {
        const int row=i/3;
        const float x=.408f+.159f*(i%3)+.077f*row;
        V3 c=well(x,.409f+.14f*row)+ahead*.026f;
        g.tube(c-ahead*.02f,c,.016f,graphite,6);
        g.tube(c,c+ahead*.003f,.012f,running,6);
    }
    const auto blade=[&](float u,float v) {
        V3 a=u<.47f?chin(u/.47f,0):scoop((u-.47f)/.53f,0);
        V3 b=bodyPoint(front,.9475f*u,floorZ);
        b.x+=.095f-.054f*u*u;
        b.z+=.019f*smooth(.67f,.96f,u);
        return lerp(a,b,v);
    };
    skin(g,carbon,24,3,blade,true);
    skin(g,vermilion,24,1,[&](float u,float v){return blade(u,1)-Up*(.012f*v);},true);
    skin(g,graphite,24,2,[&](float u,float v){
        return lerp(blade(u,1)-Up*.012f,bodyPoint(front,.9475f*u,floorZ-.026f),v);
    },true);
    skin(g,carbon,24,1,[](float u,float v){return bodyPoint(front,.9475f*u,floorZ-.026f*v);});
    const V3 corner=bodyPoint(front,.9475f,floorZ);
    g.quad(blade(1,0),blade(1,1),blade(1,1)-Up*.012f,corner,carbon);
    g.tri(corner,blade(1,1)-Up*.012f,corner-Up*.026f,graphite);
}

float valance(float y) {
    return section(y,{{0,.592f},{.368f,.587f},{.49f,.483f},{.84f,.548f},{.884f,.551f}});
}

V3 rearFace(float y,float z) {
    const float x=section(z,{{.48f,-2.292f},{.583f,-2.321f},{.633f,-2.335f},
        {.683f,-2.319f},{.824f,-2.298f},{.928f,-2.283f},{1.008f,tail}});
    const float returnX=smooth(.761f,.89f,y);
    return bodyPoint(tail,y,z)+ahead*((x-tail)*(1-returnX));
}

V3 deckLip(float u,float v) {
    const float y=.557f*u;
    const float z=lerp(.932f+.014f*u*u,1.005f-.02f*u*u,v);
    return rearFace(y,z)-ahead*((.043f+.028f*v)*std::sin(Pi*v)*smooth(1,.68f,u));
}

void rearPanel(Geo g,Mat paint) {
    const auto top=[](float u){
        return u<.62f?trunk(tail,u/.62f):shoulder(tail,(u-.62f)/.38f);
    };
    const auto press=[](float u){
        float z=.633f+.041f*u*u;
        return rearFace(flank(tail,z).y*u,z);
    };
    const auto edge=[](float u){
        float y=u*flank(tail,.551f).y;
        return rearFace(y,valance(y));
    };
    skin(g,paint,28,4,[&](float u,float v){return lerp(edge(u),press(u),v);},true);
    skin(g,paint,28,10,[&](float u,float v){
        V3 p=lerp(press(u),top(u),v);
        V3 a=rearFace(p.y,p.z);
        return lerp(a,p,smooth(.82f,1,v));
    },true);
    skin(g,paint,16,6,deckLip,true);
    piping(g,seal,12,.0027f,[](float u){return rearFace(.446f*u,.835f+.007f*u*u)-ahead*.004f;});
    piping(g,seal,6,.003f,[](float u){return rearFace(.552f-.038f*u,.987f-.107f*u)-ahead*.004f;});
    skin(g,cavity,9,3,[](float u,float v){return deckLip(.326f*u,.363f+.262f*v)-ahead*.003f;},true);
    for(float y:{.435f,.762f}) {
        const V3 p=rearFace(y,.605f+.052f*y*y);
        g.tube(p+ahead*.01f,p-ahead*.005f,.011f,seal,9);
        g.tube(p-ahead*.005f,p-ahead*.006f,.008f,paint,9);
    }
    // The diffuser rises around the plate and rolls down into the outer carbon fences.
    const auto surround=[](float u,float v){
        float y=u*flank(tail,.551f).y;
        const V3 a=rearFace(y,valance(y));
        const V3 b=bodyPoint(tail,u*.921f,.339f+.038f*u*u)-ahead*(.062f*(1-u*u));
        return lerp(a,b,v)+ahead*(std::sin(Pi*v)*(.038f+.037f*smooth(.42f,.57f,u)));
    };
    skin(g,carbon,30,6,surround,true);
    skin(g,carbon,6,2,[&](float u,float v){
        const V3 a=surround(1,u);
        return lerp(a,flank(tail,a.z),v);
    },true);
    const auto blade=[](float u,float v){
        V3 p=rearFace(.448f+.433f*u,.418f+.058f*u);
        p.x+=.066f*(1-v)-.031f*v;
        p.z-=.027f*v;
        return p;
    };
    skin(g,graphite,12,2,blade);
    skin(g,carbon,12,1,[&](float u,float v){return blade(u,1)-Up*(.02f*v);});
    skin(g,graphite,4,2,[](float u,float v){
        V3 p=rearFace(lerp(.316f,.425f,u)+v*.095f,lerp(.58f,.391f,v));
        p.x-=.011f;
        return p;
    });
    for(int i=0;i<3;++i) {
        float x=-2.069f+.072f*i;
        skin(g,graphite,1,3,[&](float u,float v){
            const float at=x+.018f*u-.049f*v;
            return bodyPoint(at,halfWidth(at)+.002f,.163f+.077f*v);
        },true);
    }
    const auto fence=[&](float u,float v){
        const float z=.196f+.724f*u;
        V3 a=flank(tail,z);
        V3 b=a+V3{-.12f-.027f*u,.038f*(1-u),0};
        b.y+=.016f*std::sin(Pi*u);
        return lerp(a,b,v*smooth(1.023f,.638f,u));
    };
    skin(g,carbon,12,2,fence,true);
    skin(g,graphite,12,1,[&](float u,float v){return fence(u,1)-side*(.018f*v);},true);
}

constexpr V3 ringCenter(bool outer) {
    return outer?V3{-2.275f,.735f,.843f}:V3{-2.298f,.524f,.81f};
}

V3 opticPoint(bool outer,float angle,float radius,float depth) {
    const V2 d=dir(Tau*angle)*(radius*(outer?.101f:.084f));
    return ringCenter(outer)+V3{.104f*d.x+.13f*d.y-depth,d.x,d.y};
}

// A stepped, painted recess with a ruby reflector and clear inner optic.
void tailLights(Geo g,Mat paint) {
    for(bool outer:{false,true}) {
        const auto band=[&](float r0,float r1,float a,float b,Mat m){
            skin(g,m,28,1,[&](float u,float v){return opticPoint(outer,u,lerp(r0,r1,v),lerp(a,b,v));});
        };
        skin(g,paint,28,2,[&](float u,float v){
            const V3 a=opticPoint(outer,u,1.02f,.001f);
            const V3 b=opticPoint(outer,u,1.116f,0);
            return lerp(a,rearFace(b.y,b.z)+ahead*.012f,v);
        });
        band(.956f,1.02f,.005f,.001f,seal);
        band(.898f,.956f,.011f,.005f,lens);
        band(.646f,.898f,.013f,.011f,Mat{0x941221,.22f,.34f});
        band(.478f,.646f,.003f,.013f,lens);
        band(.433f,.478f,.009f,.003f,alloy);
        band(.294f,.433f,.004f,.009f,glass(0x3e454d));
        band(.238f,.294f,.011f,.004f,alloy);
        V3 p=ringCenter(outer);
        g.tube(p-ahead*.003f,p-ahead*.009f,outer?.025f:.021f,glass(0x42505a),16);
    }
}

void diffuser(Geo g,const Spec& s) {
    const auto rim=[](float u,float v){
        float y=u*.921f;
        return bodyPoint(tail,y,.339f+.038f*u*u-.023f*v)-ahead*((.062f+.013f*v)*(1-u*u));
    };
    skin(g,graphite,20,1,[&](float u,float v){return rim(u,.443f*v);});
    skin(g,vermilion,20,1,[&](float u,float v){return rim(u,.443f+.557f*v);});
    const auto ramp=[&](float u,float v){
        const float z=.164f-.04f*smooth(.406f,.624f,u)+.054f*smooth(.713f,1,u);
        const V3 a=bodyPoint(tail,.921f*u,z)-ahead*(.027f*(1-u*u));
        return lerp(a,V3{-1.799f,.904f*u,floorZ},v);
    };
    skin(g,graphite,20,2,ramp,true);
    skin(g,cavity,20,1,[&](float u,float v){
        return lerp(ramp(u,.379f),rim(u,1)+ahead*.136f,v);
    },true);
    skin(g,carbon,20,1,[&](float u,float v){return rim(u,1)+ahead*(.136f*v);});
    for(float u:{.047f,.508f,.993f}) {
        const auto strake=[&](float t,float v) {
            V3 p=lerp(ramp(u,0),rim(u,1),t);
            p.y+=(u>.4f&&u<.8f?.062f:0.f)*(1-t);
            return p+V3{.248f*v,.022f*v,0};
        };
        for(float d:{0.f,.014f})
            skin(g,carbon,2,1,[&](float t,float v){return strake(t,v)+side*d;},d==0);
        skin(g,u<.1f?vermilion:graphite,2,1,[&](float t,float v){return strake(t,0)+side*(v*.014f);});
    }
    for(int i=0;i<4;++i)
        g.beam({-2.218f,.051f,.187f+.03f*i},{-2.187f,.466f,.187f+.03f*i},.022f,.006f,carbon);
    for(float offset:{0.f,.142f}) {
        const V3 p=s.tailpipe+side*offset;
        const float r=s.outlet;
        g.cone(p+ahead*.194f,p+ahead*.052f,.046f,r+.006f,steel(0x625955),18);
        g.tube(p+ahead*.05f,p+ahead*.049f,r,cavity,18);
        const auto tube=[&](float u,float v){
            const V2 q=dir(Tau*u);
            return p+V3{.053f*v,q.x*r,q.y*r};
        };
        skin(g,steel(0x201c1c,.46f),20,1,tube,true);
        skin(g,steel(0x416187,.24f),20,1,[&](float u,float v){
            V3 a=tube(u,v);
            return a+(a-p-ahead*(.053f*v))*.1f;
        });
        skin(g,steel(0x6b97ba,.19f),20,1,[&](float u,float v){return lerp(p,tube(u,0),1+.1f*v);});
    }
}

V3 wing(float u,float v,float t) {
    float tip=smooth(.55f,1,v);
    float chord=.267f-.034f*tip;
    float x=-2.304f+chord*u+.073f*tip+.012f*v*v;
    float camber=.012f+.018f*std::sin(Pi*u);
    float z=1.261f-.037f*u-.035f*tip-.014f*std::sin(Pi*u);
    return {x,.841f*v,z+camber*t};
}

void aerofoil(Geo g) {
    for(float t:{0.f,1.f}) {
        skin(g,carbon,9,16,[&](float u,float v){return wing(u,v,t);},t==0);
        skin(g,graphite,16,1,[&](float u,float v){return wing(t,u,v);},t==0);
    }
    skin(g,carbon,9,1,[](float u,float v){return wing(u,1,v);},true);
    // Curved fins descend below the tips, leaving the suction surface clean.
    const auto fin=[](float u,float v){
        const float x=lerp(-2.258f,-1.967f,u)+(.048f-.113f*u)*(1-v);
        const float z=section(u,{{0,1.142f},{.46f,1.122f},{.83f,1.16f},{1,1.192f}});
        return V3{x,.845f-.021f*(1-v),lerp(z,1.257f-.026f*u,v)};
    };
    for(float d:{0.f,.014f})
        skin(g,carbon,7,3,[&](float u,float v){return fin(u,v)-side*d;},d==0);
    for(float end:{0.f,1.f}) {
        skin(g,graphite,7,1,[&](float u,float v){return fin(u,end)-side*(.014f*v);},end>0);
        skin(g,graphite,3,1,[&](float u,float v){return fin(end,u)-side*(.014f*v);},end==0);
    }
    // Swan necks turn over the leading edge of the blade.
    const auto upright=[](float u,float v){
        const V3 a=bezier({-2.152f,.327f,.994f},{-1.988f,.301f,1.252f},
                          {-1.903f,.293f,1.309f},{-2.134f,.301f,1.239f},u);
        const V3 b=bezier({-2.015f,.327f,.996f},{-1.913f,.301f,1.221f},
                          {-1.861f,.293f,1.327f},{-2.099f,.301f,1.266f},u);
        return lerp(a,b,v);
    };
    for(float d:{0.f,.013f})
        skin(g,carbon,14,2,[&](float u,float v){return upright(u,v)+side*d;},d==0);
    for(float end:{0.f,1.f})
        skin(g,graphite,14,1,[&](float u,float v){return upright(u,end)+side*(.013f*v);},end>0);
    g.ellipsoid({-2.082f,.322f,1.006f},{.103f,.046f,.017f},carbon,14,5);
    g.ellipsoid({-2.115f,.307f,1.249f},{.054f,.028f,.013f},graphite,12,5);
}

} // namespace

void gtR(Geo g,const Spec& s,Mesh* hood) {
    Mesh body,panel;
    const Mat paint=lacquer(s.color);
    Geo half{body};
    shell(half,paint);
    glazing(half,paint);
    doors(half);
    face(half,paint);
    headlamps(half,s);
    rearPanel(half,paint);
    tailLights(half,paint);
    diffuser(half,s);
    aerofoil(half);
    if(hood) engineBay(half);
    engineCover({panel},paint);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,panel);
    g.box(s.plate+ahead*.03f,{.027f,.41f,.165f},carbon);
    g.tube({-2.274f,0,.55f},{-2.296f,0,.55f},.011f,glass(),10);
}

void gtRLamps(Geo g,Mat brake,bool reversing) {
    const Mat reverse=reversing?lit(0xfff6e8,6):steel(0x49515a,.28f);
    for(float sign:{-1.f,1.f}) {
        for(bool outer:{false,true}) {
            skin(g,brake,28,1,[&](float u,float v){
                V3 p=opticPoint(outer,u,.663f+.211f*v,.014f);
                p.y*=sign;
                return p;
            },sign<0);
        }
        V3 p=ringCenter(false);
        p.y*=sign;
        g.tube(p-ahead*.009f,p-ahead*.012f,.016f,reverse,12);
    }
    skin(g,brake,14,2,[](float u,float v){
        V3 p=deckLip(std::abs(u-.5f)*.608f,.409f+.158f*v)-ahead*.006f;
        if(u<.5f) p.y=-p.y;
        return p;
    },true);
}

} // namespace night

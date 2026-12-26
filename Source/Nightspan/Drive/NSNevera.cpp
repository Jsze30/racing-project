#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat graphite{0x171c21,.29f,.43f};
constexpr Mat twill{0x343a40,.32f,.48f};
constexpr Mat brightMetal=steel(0xabb5bb,.22f);
constexpr Mat vent{0x06070a,.81f};
constexpr Mat seal=rubber(0x0b0c0e);
constexpr Mat tint=glass(0x1c3441,.41f);
constexpr Mat ice=lit(0xe1f5ff,5);
constexpr Mat garnet{0x5c0a17,.19f,.32f};
constexpr V3 lateral{0,1,0};
constexpr V3 ahead{1,0,0};
constexpr float front=2.403f, rear=-2.222f, hub=1.3725f, opening=.405f;
constexpr float sill=.132f, post=-.520f, scuttle=.745f, glassEnd=-1.816f;
constexpr float hinge=.96f, catchX=2.34f;

template<class Path>
void piping(Geo g,Mat m,int n,float radius,Path path) {
    V3 a=path(0.f);
    for(int i=1;i<=n;++i) {
        const V3 b=path(float(i)/n);
        g.tube(a,b,radius,m,5,false);
        a=b;
    }
}

// Stations are square through the wheelhouses. Only the ends sweep back.
V3 swept(float x,float y,float z) {
    const float bow=.215f*y*y+.051f*smooth(.8f,.949f,y);
    const float stern=.14f*y*y+.054f*smooth(.82f,.954f,y);
    return {x-bow*smooth(1.779f,front,x)+stern*smooth(-1.779f,rear,x),y,z};
}

float breadth(float x) {
    return section(x,{{rear,.954f},{-1.94f,1.f},{-hub,1.026f},{-1.048f,1.012f},
        {-.48f,.951f},{.094f,.917f},{.54f,.939f},{.97f,.99f},{hub,1.006f},
        {1.71f,1.001f},{2.032f,.987f},{front,.949f}});
}

float belt(float x) {
    return section(x,{{rear,.811f},{-1.851f,.875f},{-1.309f,.911f},{-.89f,.867f},
        {-.532f,.827f},{.045f,.771f},{.614f,.765f},{1.01f,.804f},{hub,.823f},
        {1.595f,.797f},{1.832f,.733f},{2.162f,.594f},{front,.503f}});
}

V3 side(float x,float z) {
    const float v=(z-sill)/(belt(x)-sill);
    const float inset=section(v,{{0,.054f},{.17f,.021f},{.55f,.002f},{.84f,0},{1,.005f}});
    return swept(x,breadth(x)-inset,z);
}

V3 bonnet(float x,float v) {
    const float y=v*section(x,{{hinge,.562f},{1.186f,.568f},{1.785f,.532f},{catchX,.403f},{front,.386f}});
    const float center=section(x,{{hinge,.788f},{1.266f,.742f},{1.792f,.633f},
        {2.032f,.576f},{catchX,.523f},{front,.509f}});
    const float ridge=smooth(hinge,1.37f,x)*smooth(catchX,1.874f,x);
    return swept(x,y,center-.016f*v*v+ridge*section(v,{{0,0},{.6f,-.009f},{.79f,.014f},{1,0}}));
}

V3 windshield(float u,float v) {
    const float x=lerp(.928f,.153f,u)-lerp(.183f,.076f,u)*v*v;
    const float z=lerp(.792f,1.201f,u)+.105f*u*(1-u)-lerp(.018f,.045f,u)*v*v;
    return {x,v*lerp(.768f,.578f,u)+.037f*v*u*(1-u),z};
}

V3 canopy(float u,float v) {
    const V3 a{post,.56f*v,1.212f-.051f*v*v};
    return lerp(a,windshield(1,v),u)+Up*(.132f*u*(1-u));
}

V3 quarter(float u,float v) {
    const V3 nosePoint=windshield(v,1);
    const float x=lerp(post,scuttle,u);
    const float z=section(x,{{post,.921f},{-.39f,.864f},{-.116f,.822f},{.311f,.792f},{scuttle,.774f}});
    const float y=section(x,{{post,.72f},{-.219f,.774f},{.23f,.79f},{scuttle,.768f}});
    const V3 a{x,y,z}, b=canopy(u,1);
    const V3 edge=lerp(V3{scuttle,.768f,.774f},canopy(1,1),v);
    V3 p=lerp(a,b,v)+(nosePoint-edge)*(u*u*u);
    p.x=lerp(post,nosePoint.x,u);
    p.y+=.057f*(1-u)*v*(1-v);
    return p;
}

V3 back(float x,float v) {
    const float r=smooth(glassEnd,post,x);
    const float crown=section(x,{{rear,.822f},{-2.022f,.854f},{glassEnd,.904f},
        {-1.471f,.978f},{-1.038f,1.11f},{-.702f,1.189f},{post,1.212f}});
    return swept(x,v*lerp(.402f,.56f,r),crown-v*v*lerp(.012f,.051f,r));
}

// Blend the sail into the sloping edge of the door glass. The outer
// highlight continues over both wheel openings and into the lamps.
V3 rollover(float x,V3 a,float v) {
    const V3 foot=side(x,belt(x));
    const float roll=.047f+.021f*smooth(.7f,1.26f,x)*smooth(2.357f,1.632f,x);
    const float rise=section(v,{{0,a.z},{.18f,lerp(a.z,foot.z,.175f)+.005f},
        {.44f,lerp(a.z,foot.z,.76f)+.032f},{.66f,foot.z+roll},{.86f,foot.z+.036f},{1,foot.z}});
    return swept(x,lerp(a.y,foot.y,v),rise);
}

V3 sail(float x,float v) {
    const V3 base=rollover(x,back(x,1),v);
    if(x<=glassEnd) return base;
    const V3 lip=v<.5f?quarter(0,1-2*v):rollover(post,quarter(0,0),2*v-1);
    return base+(lip-rollover(post,back(post,1),v))*smooth(glassEnd,post,x);
}

V3 shoulder(float x,float v) {
    if(x<=scuttle) return rollover(x,quarter((x-post)/(scuttle-post),0),v);
    if(x<hinge) return rollover(x,lerp(windshield(0,1),bonnet(hinge,1),(x-scuttle)/(hinge-scuttle)),v);
    return rollover(x,bonnet(x,1),v);
}

void lid(Geo g,Mat paint) {
    constexpr float slotA=1.334f,slotB=1.792f,rim=.614f;
    for(auto [a,b]:{V2{hinge,slotA},V2{slotB,catchX}})
        skin(g,paint,10,13,[&](float u,float v){return bonnet(lerp(a,b,u),v);});
    skin(g,paint,10,7,[](float u,float v){return bonnet(lerp(slotA,slotB,u),lerp(rim,1.f,v));});

    // Recess and hinged vane of the bonnet outlet.
    const auto duct=[](float u,float v,float t){
        const V3 p=bonnet(lerp(slotA,slotB,u),rim*v);
        return p+V3{(.053f-.073f*u)*t,-.04f*v*t,-.059f*t};
    };
    for(float end:{0.f,1.f})
        skin(g,graphite,9,1,[&](float u,float v){return duct(end,u,v);},end==0);
    skin(g,twill,9,1,[&](float u,float v){return duct(u,1,v);},true);
    skin(g,vent,9,6,[&](float u,float v){return duct(u,v,1);});
    skin(g,paint,8,9,[&](float u,float v){
        return duct(.078f+.73f*u,.925f*v,.11f+.6f*u*u+.14f*v*v);
    });
    const auto underside=[](float x,float v) {
        const float depth=.023f+.058f*smooth(1.13f,slotA,x)*smooth(2.014f,slotB,x)*smooth(.84f,rim,v);
        return bonnet(x,v)-Up*depth;
    };
    skin(g,graphite,16,8,[&](float u,float v){return underside(lerp(hinge,catchX,u),v);},true);
    for(float end:{hinge,catchX}) {
        skin(g,seal,13,1,[&](float u,float v){return lerp(bonnet(end,u),underside(end,u),v);},end==catchX);
        piping(g,seal,12,.0034f,[&](float u){return bonnet(end,u);});
    }
    skin(g,seal,26,1,[&](float u,float v){
        const float x=lerp(hinge,catchX,u);
        return lerp(bonnet(x,1),underside(x,1),v);
    });
    piping(g,seal,22,.0035f,[](float u){return bonnet(lerp(hinge,catchX,u),1);});
}

void bay(Geo g) {
    const auto trough=[](float u,float v,float t){
        return lerp(bonnet(lerp(hinge,catchX,u),v)-Up*.027f,V3{1.185f+.835f*u,.358f*v,.327f-.038f*u},t);
    };
    for(float e:{0.f,1.f}) {
        skin(g,graphite,12,3,[&](float u,float v){return trough(e,u,v);},e==0);
        skin(g,seal,12,1,[&](float u,float v){return trough(e,u,0)+Up*(.027f*v);},e==1);
    }
    skin(g,seal,18,1,[&](float u,float v){return trough(u,1,0)+Up*(.027f*v);});
    skin(g,twill,18,4,[&](float u,float v){return trough(u,1,v);},true);
    skin(g,seal,2,2,[&](float u,float v){return trough(u,v,1);});
    for(int i=0;i<6;++i) {
        const float t=.11f+.152f*i;
        g.beam(trough(.11f,t,1),trough(.85f,t,1),.029f,.014f,twill);
    }
    g.tube({1.065f,.38f,.599f},{1.065f,.38f,.716f},.031f,graphite,10);
    g.tube({1.065f,.38f,.716f},{1.065f,.38f,.732f},.035f,brightMetal,10);
}

void cabinShell(Geo g,Mat paint) {
    skin(g,paint,13,11,canopy);
    skin(g,tint,16,14,windshield,true);
    skin(g,graphite,4,14,[](float u,float v){return lerp(windshield(0,v),bonnet(hinge,v),u);});
    skin(g,paint,3,13,[](float u,float v){return bonnet(lerp(catchX,front,u),v);});
    skin(g,tint,19,10,quarter,true);
    skin(g,tint,20,11,[](float u,float v){return back(lerp(glassEnd,post,u),v*.808f);});
    skin(g,paint,20,3,[](float u,float v){return back(lerp(glassEnd,post,u),.808f+.192f*v);});
    skin(g,graphite,8,12,[](float u,float v){return back(lerp(rear,glassEnd,u),v);});
    piping(g,graphite,18,.012f,[](float u){return back(lerp(glassEnd,post,u),.808f);});
    piping(g,seal,12,.009f,[](float v){return back(post,.808f*v);});
    piping(g,seal,13,.011f,[](float v){return windshield(1,v);});
    piping(g,seal,14,.013f,[](float v){return windshield(0,v);});
    piping(g,seal,19,.011f,[](float u){return quarter(u,0);});
    piping(g,seal,19,.011f,[](float u){return quarter(u,1);});
    piping(g,graphite,16,.026f,[](float v){return windshield(v,1);});
    piping(g,paint,16,.018f,[](float v){return windshield(v,1)+lateral*.016f+Up*.009f;});
    piping(g,graphite,10,.015f,[](float v){return quarter(0,v);});
    piping(g,seal,12,.003f,[](float u){return canopy(u,.739f+.064f*u);});
    piping(g,graphite,10,.005f,[](float t){return windshield(.024f+.023f*t,.073f+.796f*t)+Up*.006f;});
    g.beam(windshield(0,.728f),windshield(.041f,.44f)+Up*.01f,.014f,.011f,graphite);

    // The body-coloured surround rounds off the two back corners of the window.
    skin(g,paint,12,3,[](float u,float v){
        const float end=.063f+.081f*std::pow(2*u-1,4.f);
        return quarter(end*v,u)+lateral*.004f;
    });
    piping(g,seal,12,.007f,[](float u){
        return quarter(.063f+.081f*std::pow(2*u-1,4.f),u)+lateral*.005f;
    });
    skin(g,graphite,10,3,[](float u,float v){
        return quarter(.903f+.097f*v,u*.221f)+lateral*.004f;
    });

    // Two tapered mirror stays and a swept, flattened cap.
    const V3 ankle{.535f,.925f,.85f};
    g.cone(quarter(.837f,.035f),ankle,.036f,.017f,graphite,8);
    g.cone(ankle,{.421f,1.004f,.922f},.017f,.026f,twill,8);
    const auto mirror=[](float u,float v) {
        const float a=Tau*v, r=std::cos(u*1.543f);
        const float y=.121f*r*std::cos(a), z=.049f*r*std::sin(a);
        return V3{.37f+.15f*std::sin(u*1.543f)-.234f*y,1.011f+y,.952f+z+.105f*y};
    };
    for(int i=0;i<2;++i)
        skin(g,i?graphite:paint,7,10,[&](float u,float v){return mirror(u,.5f*(i+v));},true);
    const V3 axis{.37f,1.011f,.952f};
    for(int j=0;j<20;++j) {
        const float a=j/20.f,b=(j+1)/20.f;
        g.tri(axis,mirror(0,b),mirror(0,a),glass(0xa6bbc9,.85f));
        g.tri(axis+ahead*.15f,mirror(1,a),mirror(1,b),graphite);
    }
    piping(g,graphite,20,.005f,[&](float v){return mirror(0,v);});
    piping(g,ice,6,.003f,[&](float u){return mirror(.13f+.57f*u,.001f);});
}

void wheelhouse(Geo g,Mat paint,bool forward) {
    const float center=forward?hub:-hub;
    const float spring=forward?.365f:.381f;
    const float inner=forward?.447f:.619f;
    const auto xAt=[&](float u){return center-opening*std::cos(Pi*u);};
    const auto arch=[&](float u){
        return side(xAt(u),spring+(forward?.401f:.41f)*std::sin(Pi*u));
    };
    skin(g,paint,34,4,[&](float u,float v){
        const float x=xAt(u);
        return side(x,lerp(arch(u).z,belt(x),v));
    },true);
    const auto returnAt=[&](V3 p,float t) {
        p.y=lerp(p.y,inner,t);
        if(forward) p.z-=.47f*std::max(p.z-spring,0.f)*smooth(.693f,inner,p.y);
        return p;
    };
    skin(g,paint,34,1,[&](float u,float v){return returnAt(arch(u),v*.044f);});
    skin(g,seal,34,5,[&](float u,float v){return returnAt(arch(u),.044f+.956f*v);});
    for(int i=0;i<34;++i) {
        g.tri({center,inner,spring},returnAt(arch(i/34.f),1),returnAt(arch((i+1)/34.f),1),seal);
    }
    g.quad({center-opening,inner,sill},{center-opening,inner,spring},
           {center+opening,inner,spring},{center+opening,inner,sill},seal);
    for(float sign:{-1.f,1.f}) {
        skin(g,seal,5,1,[&](float u,float v){
            return returnAt(side(center+sign*opening,lerp(sill,spring,u)),v);
        },sign>0);
    }
    skin(g,graphite,2,1,[&](float u,float v){return V3{center+opening*(2*u-1),v*inner,sill};},true);
}

// The cravat narrows to a knot ahead of the rear tire. Its lower edge
// rolls into the sill, while the upper edge cuts back under the shoulder.
constexpr float doorA=-hub+opening,doorB=hub-opening;
float lower(float x) {
    return section(x,{{doorA,.515f},{-.73f,.522f},{-.552f,.496f},{-.26f,.369f},
        {.132f,.294f},{.662f,.278f},{doorB,.268f}});
}
float upper(float x) {
    return section(x,{{doorA,.574f},{-.712f,.591f},{-.493f,.641f},{-.084f,.699f},
        {.38f,.669f},{.732f,.636f},{doorB,.62f}});
}
float relief(float x) {return smooth(doorA,-.668f,x)*smooth(doorB,.602f,x);}

V3 rocker(float x,float t) {
    V3 p=side(x,lerp(sill,lower(x),t));
    p.y+=relief(x)*section(t,{{0,.026f},{.2f,.023f},{.68f,-.023f},{.915f,-.009f},{1,.015f}});
    return p;
}
V3 haunch(float x,float t) {
    V3 p=side(x,lerp(upper(x),belt(x),t));
    p.y+=relief(x)*section(t,{{0,.018f},{.33f,.012f},{.84f,.003f},{1,0}});
    return p;
}
V3 inlet(float x,float t) {
    V3 p=lerp(rocker(x,1),haunch(x,0),t);
    const float depth=section(x,{{doorA,0},{-.7f,.027f},{-.49f,.162f},{-.225f,.096f},{.381f,.057f},{.64f,.067f},{doorB,0}});
    p.y-=depth*section(t,{{0,0},{.094f,.47f},{.297f,.763f},{.637f,1},{.905f,.78f},{1,0}});
    return p;
}

void cravat(Geo g,Mat paint) {
    constexpr float throat=-.469f, fin=.657f;
    const auto band=[&](float a,float b,int n,Mat m) {
        skin(g,paint,n,7,[&](float u,float v){return rocker(lerp(a,b,u),v);},true);
        skin(g,paint,n,5,[&](float u,float v){return haunch(lerp(a,b,u),v);},true);
        skin(g,m,n,10,[&](float u,float v){return inlet(lerp(a,b,u),v);},true);
    };
    band(doorA,throat,12,vent);
    band(throat,fin,23,paint);
    band(fin,doorB,7,graphite);
    const auto blade=[](float u,float v){
        const float x=lerp(.604f+.09f*v,doorB,u);
        return inlet(x,v)+lateral*((1-u)*(.03f+.044f*std::sin(Pi*v))+.004f);
    };
    skin(g,twill,6,10,blade,true);
    skin(g,graphite,10,1,[&](float u,float v){
        return lerp(blade(0,u),inlet(.604f+.09f*u,u),v);
    });
    const auto mouth=[](float t){return -.479f+.147f*std::sin(Pi*t)-.052f*t;};
    skin(g,graphite,10,6,[&](float u,float v){
        const float x=lerp(-.707f,mouth(v),u);
        return inlet(x,v)+lateral*(.006f+.02f*std::sin(Pi*u)*std::sin(Pi*v));
    },true);
    skin(g,vent,10,2,[&](float u,float v){
        return inlet(mouth(u),u)+lateral*(.006f-.104f*v);
    });
    piping(g,graphite,12,.009f,[&](float u){return inlet(mouth(u),u)+lateral*.007f;});
    piping(g,brightMetal,23,.005f,[](float u){return haunch(lerp(-.415f,.762f,u),0)+lateral*.003f;});
    piping(g,graphite,23,.008f,[](float u){return rocker(lerp(-.567f,.68f,u),1);});
    skin(g,twill,9,2,[](float u,float v){
        return inlet(lerp(doorA,-.571f,u),.24f+.34f*v)+lateral*(.007f+.026f*std::sin(Pi*u));
    },true);
    for(int i=0;i<3;++i) {
        const float x=-.904f+.097f*i;
        g.beam(inlet(x,.44f)+lateral*.035f,inlet(x+.076f,.44f)+lateral*.035f,.006f,.005f,brightMetal);
    }

    // Shut lines cross the waist and the rising sill independently.
    piping(g,seal,8,.0034f,[](float u){return haunch(lerp(-.461f,post,u),u);});
    piping(g,seal,8,.0034f,[](float u){return rocker(lerp(-.266f,-.446f,u),u);});
    piping(g,seal,8,.0034f,[](float u){return haunch(lerp(.771f,scuttle,u),u);});
    piping(g,seal,8,.0034f,[](float u){return rocker(lerp(.699f,.604f,u),u);});
    skin(g,graphite,24,3,[](float u,float v){
        const float x=lerp(doorA,doorB,u);
        return rocker(x,.132f*v)+lateral*(.014f+.03f*(1-v));
    },true);
    skin(g,twill,24,1,[](float u,float v){
        const float x=lerp(doorA,doorB,u);
        return rocker(x,.132f)+lateral*(.014f*v);
    });
    skin(g,graphite,24,1,[](float u,float v){
        V3 p=rocker(lerp(doorA,doorB,u),0);
        p.y=(p.y+.044f)*v;
        return p;
    },true);
}

void shell(Geo g,Mat paint) {
    const auto span=[&](float a,float b,int count,bool aft,bool arch=false) {
        skin(g,paint,count,aft?14:11,[&](float u,float v){
            const float x=lerp(a,b,arch?.5f-.5f*std::cos(Pi*u):u);
            return aft?sail(x,v):shoulder(x,v);
        });
    };
    span(rear,-hub-opening,11,true);
    span(-hub-opening,doorA,34,true,true);
    span(doorA,post,10,true);
    span(post,scuttle,21,false);
    span(scuttle,hinge,6,false);
    span(hinge,doorB,1,false);
    span(doorB,hub+opening,34,false,true);
    span(hub+opening,catchX,18,false);
    span(catchX,front,3,false);
    for(bool forward:{false,true}) {
        wheelhouse(g,paint,forward);
        const float a=forward?hub+opening:rear,b=forward?front:-hub-opening;
        skin(g,paint,14,9,[&](float u,float v){
            const float x=lerp(a,b,u);
            return side(x,lerp(sill,belt(x),v));
        },true);
        skin(g,graphite,14,4,[&](float u,float v){
            const float x=lerp(a,b,u);
            return swept(x,side(x,sill).y*v,sill);
        },true);
        piping(g,twill,12,.008f,[&](float u){
            return side(lerp(a,b,u),forward?.453f-.064f*u:.519f+.015f*u)+lateral*.01f;
        });
    }
    // Outer air curtains wrap from the bumpers to the tire openings.
    skin(g,graphite,14,5,[](float u,float v){
        const float x=lerp(hub+opening,front,u);
        return side(x,lerp(.227f+.178f*smooth(.38f,0,u),.534f-.075f*u,v))+lateral*.004f;
    },true);
    skin(g,graphite,10,3,[](float u,float v){
        const float x=lerp(rear,-hub-opening,u);
        return side(x,lerp(.481f+.026f*u,.618f-.053f*u,v))+lateral*.004f;
    },true);
    piping(g,seal,12,.0036f,[](float v){return shoulder(post,v);});
    piping(g,seal,12,.0036f,[](float v){return shoulder(scuttle,v);});
    piping(g,seal,14,.0036f,[](float v){return sail(glassEnd,v);});
}

// Hold the lower edge near the nose as the upper guide climbs the fender.
V3 head(float u,float v,float offset) {
    const float aft=section(u,{{0,2.343f},{.21f,2.236f},{.56f,2.046f},{.89f,1.956f},{1,1.974f}});
    const float fore=section(u,{{0,2.372f},{.21f,2.378f},{.58f,2.339f},{.74f,2.29f},{1,2.018f}});
    const float x=lerp(aft,fore,v);
    const float t=.108f+.784f*u+.218f*u*(1-u)*(2*v-1);
    return shoulder(x,t)+V3{.48f,.085f,1}*offset;
}

void lighting(Geo g) {
    skin(g,graphite,24,5,[](float u,float v){return head(u,v,.008f);},true);
    skin(g,glass(0x10202b,.62f),22,5,[](float u,float v){
        return head(.035f+.937f*u,.084f+.832f*v,.012f);
    },true);
    for(float edge:{.045f,.944f})
        piping(g,brightMetal,21,.0036f,[&](float u){return head(u,edge,.012f);});
    piping(g,ice,24,.009f,[](float u){return head(.028f+.926f*u,.133f,.019f);});
    piping(g,ice,13,.0048f,[](float u){return head(.18f+.774f*u,.863f,.017f);});
    piping(g,ice,6,.007f,[](float u){return head(.954f+.022f*std::sin(Pi*u),.133f+.73f*u,.018f);});
    const V3 axis=unit(V3{.83f,.082f,.64f});
    for(float t:{.462f,.617f}) {
        const V3 p=head(t,.629f,.028f);
        g.cone(p-axis*.041f,p,.045f,.037f,graphite,12);
        g.cone(p,p+axis*.005f,.035f,.029f,brightMetal,12,false);
        g.cone(p+axis*.005f,p+axis*.012f,.029f,.021f,tint,12);
        g.tube(p+axis*.012f,p+axis*.015f,.017f,ice,12);
    }
}

// Use the same split between centre and shoulder on the end faces as on
// the deck, with a tapered return to the lower edge of each wheel arch.
V3 fascia(bool forward,float u,float v) {
    const float x=forward?front:rear;
    const float split=forward?.405f:.421f;
    const V3 top=u<split?(forward?bonnet(x,u/split):back(x,u/split))
                          :(forward?shoulder(x,(u-split)/(1-split)):sail(x,(u-split)/(1-split)));
    const float z=lerp(sill,top.z,v);
    const float y=top.y*side(x,z).y/side(x,belt(x)).y;
    return swept(x,y,z);
}

void bow(Geo g,Mat paint) {
    const auto edge=[](float t){
        return section(t,{{0,.431f},{.238f,.409f},{.567f,.458f},{.817f,.487f},{1,.448f}});
    };
    const auto grille=[&](float u,float v,float depth) {
        const float t=.241f+.662f*v;
        return fascia(true,u*edge(v),t)-ahead*(depth*(.048f+.031f*v));
    };
    skin(g,paint,13,2,[&](float u,float v){return fascia(true,u*edge(1),.903f+.097f*v);});
    skin(g,graphite,13,3,[&](float u,float v){return fascia(true,u*edge(0),.241f*v);});
    skin(g,vent,13,8,[&](float u,float v){return grille(u,v,1);});
    for(float e:{0.f,1.f}) {
        skin(g,twill,13,2,[&](float u,float v){return grille(u,e,v);},e==1);
        piping(g,graphite,13,.009f,[&](float u){return grille(u,e,0);});
    }
    skin(g,twill,16,2,[&](float u,float v){return grille(1,u,v);},true);
    piping(g,graphite,16,.009f,[&](float u){return grille(1,u,0);});
    for(int i=0;i<6;++i) {
        const float t=.092f+.155f*i;
        skin(g,graphite,10,1,[&](float u,float v){
            return grille(u,t+.023f*v,.816f-.095f*v);
        });
    }
    skin(g,graphite,12,4,[&](float u,float v){
        return grille(u,.284f+.342f*v,.232f+.11f*std::cos(Pi*v));
    });
    const auto frame=[&](float u,float v) {
        const float a=edge(sat((v-.241f)/.662f));
        return fascia(true,lerp(a,1.f,u),v);
    };
    skin(g,paint,16,3,[&](float u,float v){return frame(u,.821f+.179f*v);});
    skin(g,graphite,16,2,[&](float u,float v){return frame(u,.109f*v);});
    const auto duct=[&](float u,float v,float depth) {
        const float l=.153f-.076f*smooth(.52f,1,v);
        const float r=.773f+.198f*smooth(.373f,1,v);
        return frame(lerp(l,r,u),.109f+.712f*v)-ahead*(depth*(.093f+.019f*u));
    };
    for(float e:{0.f,1.f}) {
        skin(g,e==0?paint:graphite,12,3,[&](float u,float v){
            return lerp(duct(e,u,0),frame(e,.109f+.712f*u),v);
        },e==1);
        skin(g,twill,12,2,[&](float u,float v){return duct(e,u,v);},e==1);
        skin(g,graphite,10,2,[&](float u,float v){return duct(u,e,v);},e==1);
    }
    skin(g,vent,9,9,[&](float u,float v){return duct(u,v,1);});
    skin(g,twill,12,3,[&](float u,float v){
        return duct(u,.604f+.105f*v-.316f*smooth(.33f,0,u),.054f+.259f*v);
    });
    skin(g,graphite,8,3,[&](float u,float v){
        return duct(.557f+.139f*v-.122f*u,.663f*u,.038f+.052f*v);
    },true);
    // The splitter projects 72 mm at the centre and curls up at the tips.
    const auto lip=[](float u,float v) {
        return fascia(true,u,0)+V3{.072f-.046f*u,.061f*u*u,.047f*std::pow(u,6.f)}*v;
    };
    skin(g,graphite,29,3,lip,true);
    skin(g,graphite,29,3,[&](float u,float v){return lip(u,v)-Up*.021f;});
    skin(g,paint,29,1,[&](float u,float v){return lip(u,1)-Up*(.021f*v);},true);
    skin(g,twill,3,1,[&](float u,float v){return lip(1,u)-Up*(.021f*v);});
    lighting(g);
}

V3 tail(float y,float z,float depth) {
    return swept(rear,y,z)-ahead*depth;
}

float channel(float u) {
    return section(u,{{0,.774f},{.12f,.751f},{.345f,.711f},{.651f,.714f},
        {.815f,.721f},{.885f,.736f},{.951f,.786f},{1,.805f}});
}

V3 ribbon(float u,float v,float depth) {
    const float y=lerp(.364f,.908f,u)+.017f*v*smooth(.815f,1,u);
    const float h=.021f+.011f*smooth(.731f,.918f,u)-.016f*smooth(.156f,0,u);
    return tail(y,channel(u)+(v-.5f)*h,depth);
}

void lampPocket(Geo g) {
    const auto surround=[](float u,float v,float depth) {
        const float y=.307f+.624f*u;
        const float bottom=section(u,{{0,.771f},{.19f,.706f},{.434f,.661f},
            {.856f,.667f},{.941f,.687f},{1,.742f}});
        const float top=section(u,{{0,.784f},{.494f,.794f},{.838f,.823f},{1,.825f}});
        return tail(y,lerp(bottom,top,v),depth);
    };
    skin(g,graphite,25,4,[&](float u,float v){return surround(u,v,.009f);},true);
    skin(g,glass(0x280c14,.52f),23,4,[&](float u,float v){
        return surround(.048f+.934f*u,.106f+.807f*v,.012f);
    },true);
    for(float e:{0.f,1.f})
        skin(g,twill,25,2,[&](float u,float v){return surround(u,e,.009f-.017f*v);},e==1);
    skin(g,garnet,24,2,[](float u,float v){return ribbon(u,1.7f*v-.35f,.016f);},true);
    skin(g,garnet,6,2,[](float u,float v){
        return tail(.814f+.107f*u,.707f+.007f*u+.075f*u*v,.015f);
    },true);
    skin(g,graphite,6,1,[](float u,float v){
        return tail(.461f+.155f*u,.654f+.026f*v-.01f*u,.013f);
    },true);
    for(int i=0;i<6;++i) {
        const float a=.492f+.051f*i;
        g.beam(tail(a,.747f,.014f),tail(a+.038f,.75f,.014f),.005f,.005f,garnet);
    }
}

void transom(Geo g,Mat paint) {
    const auto seam=[](float u){
        return section(u,{{0,.191f},{.333f,.192f},{.407f,.253f},{.491f,.347f},
            {.766f,.344f},{.864f,.271f},{1,.047f}});
    };
    const auto valance=[&](float u,float v) {
        const float t=lerp(seam(u),.694f,v);
        const float surround=smooth(.345f,.475f,u)*smooth(1,.848f,u);
        const float inset=.022f+.064f*surround-.011f*smooth(.84f,1,v);
        return fascia(false,u,t)+ahead*(inset*smooth(.052f,.336f,v)*smooth(.998f,.865f,u));
    };
    skin(g,paint,28,3,[](float u,float v){return fascia(false,u,.945f+.055f*v);},true);
    skin(g,graphite,25,5,[](float u,float v){return fascia(false,u*.978f,.694f+.251f*v);},true);
    skin(g,paint,2,5,[](float u,float v){return fascia(false,.978f+.022f*u,.694f+.251f*v);},true);
    skin(g,graphite,11,8,[&](float u,float v){return valance(.407f*u,v);},true);
    skin(g,vent,15,8,[&](float u,float v){return valance(.407f+.505f*u,v);},true);
    skin(g,paint,5,8,[&](float u,float v){return valance(.912f+.088f*u,v);},true);
    for(int i=0;i<6;++i) {
        const float h=.165f+.122f*i;
        skin(g,graphite,11,1,[&](float u,float v){
            return valance(.43f+.458f*u,h+.027f*v)-ahead*(.015f-.014f*v);
        },true);
    }
    skin(g,twill,28,2,[&](float u,float v){
        return lerp(valance(u,1),fascia(false,u,.694f),v);
    });
    piping(g,twill,26,.008f,[](float u){return fascia(false,u,.694f)-ahead*.004f;});
    skin(g,graphite,28,4,[&](float u,float v){return fascia(false,u,seam(u)*v);},true);
    // Deep channels either side of the registration recess, with a
    // curved perimeter and a separate reflector set into each return.
    const auto arc=[&](float u,float v) {
        return valance(u,0)-ahead*((.048f-.013f*v)*smooth(1,.79f,u))-Up*(.032f*v);
    };
    skin(g,twill,32,2,arc);
    skin(g,graphite,32,1,[&](float u,float v){return lerp(valance(u,0),arc(u,0),v);});
    skin(g,graphite,32,1,[&](float u,float v){return lerp(fascia(false,u,0),arc(u,1),v);},true);
    skin(g,garnet,9,1,[&](float u,float v){
        return arc(.523f+.248f*u,.265f+.502f*v)-ahead*.004f;
    });
    for(float u:{.348f,.462f,.711f,.85f}) {
        const V3 a=arc(u,1), b=fascia(false,u,0)+ahead*.25f;
        const V3 c{a.x+.014f,a.y+.033f,.113f};
        for(float sign:{-1.f,1.f}) {
            const V3 shift=lateral*(.007f*sign);
            g.quad(a+shift,b+Up*.017f+shift,b+shift,c+shift,graphite);
        }
        g.beam(a,c,.014f,.013f,twill);
    }
    lampPocket(g);
}

V3 foil(float u,float v,float t) {
    const float chord=.317f-.093f*v*v;
    const float sweep=.114f*std::pow(v,4.f);
    const float camber=std::sin(Pi*u);
    return {-2.25f+chord*u+sweep,v*(.877f+.025f*u),
            1.038f-.04f*u+.027f*v*v-.012f*camber-t*(.009f+.023f*camber)};
}

void airBrake(Geo g,Mat paint) {
    for(float e:{0.f,1.f}) {
        skin(g,e==0?paint:graphite,9,16,[&](float u,float v){return foil(u,v,e);},e==1);
        skin(g,graphite,16,1,[&](float u,float v){return foil(e,u,v);},e==1);
    }
    skin(g,paint,9,1,[](float u,float v){return foil(u,1,v);});
    const auto stay=[](float u,float v,float t) {
        const V3 socket{-2.112f+.123f*u,.408f,.804f};
        V3 p=lerp(socket,foil(.137f+.692f*u,.467f,1),v);
        p.y+=t*(.046f-.017f*v)+.027f*std::sin(Pi*v);
        p.x+=.038f*std::sin(Pi*v);
        return p;
    };
    for(float e:{0.f,1.f}) {
        skin(g,twill,4,6,[&](float u,float v){return stay(u,v,e);},e==1);
        skin(g,graphite,6,1,[&](float u,float v){return stay(e,u,v);},e==1);
    }
    skin(g,garnet,8,1,[](float u,float v){return foil(0,.219f*u,v)-ahead*.003f;});
}

} // namespace

void nevera(Geo g,const Spec& s,Mesh* hood) {
    Mesh body,panel;
    const Geo half{body};
    const Mat paint=lacquer(s.color);
    shell(half,paint);
    cravat(half,paint);
    cabinShell(half,paint);
    bow(half,paint);
    transom(half,paint);
    airBrake(half,paint);
    if(hood) bay(half);
    lid({panel},paint);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,panel);
    g.box(s.plate+ahead*.023f,{.021f,.415f,.167f},graphite);
    g.tube({-2.221f,0,.558f},{-2.232f,0,.558f},.012f,glass(),10);
}

void neveraLamps(Geo g,Mat brake,bool reversing) {
    const Mat white=reversing?lit(0xfff7ed,6):steel(0x5c5b60,.28f);
    for(float sign:{-1.f,1.f}) {
        const auto reflect=[&](V3 p){p.y*=sign;return p;};
        skin(g,brake,24,1,[&](float u,float v){
            return reflect(ribbon(u,v,.02f));
        },sign>0);
        skin(g,brake,5,1,[&](float u,float v){
            return reflect(tail(.846f+.064f*u,.709f+.024f*u+v*(.006f+.043f*u),.019f));
        },sign>0);
        skin(g,white,4,1,[&](float u,float v){
            return reflect(tail(.474f+.128f*u,.661f+.011f*v-.01f*u,.017f));
        },sign>0);
        skin(g,brake,5,1,[&](float u,float v){
            return reflect(foil(0,.214f*u,v)-ahead*.006f);
        },sign<0);
    }
}

} // namespace night

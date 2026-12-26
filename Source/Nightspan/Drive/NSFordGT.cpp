#include "NSCoachwork.h"

namespace night {
namespace {

constexpr float axle=1.355f, archRadius=.38f, floorHeight=.12f;
constexpr float tail=-2.332f, bow=2.362f, hoop=-.55f, pillar=.86f;
constexpr float cowl=1.185f, latch=2.065f, rail=.56f;
constexpr float gap=.017f, stripe=.164f;
constexpr Mat white=lacquer(0xf4f6fa);
constexpr Mat carbon{0x20242b,.29f,.38f}, black{0x090c11,.44f,.21f};
constexpr Mat voidMat{0x040609,.87f}, seal=rubber(0x0c1014);
constexpr Mat alloy=steel(0x838991,.28f), titanium=steel(0x45474b,.31f);
constexpr Mat lamp=lit(0xe1f2ff,5.2f), red{0x960a15,.15f,.27f,.45f};
constexpr V3 along{1,0,0}, across{0,1,0};
constexpr V3 jet{-2.306f,.729f,.68f};

template<class Curve>
void welt(Geo g,Mat m,int n,Curve path,float radius=.003f) {
    V3 a=path(0.f);
    for(int j=1;j<=n;++j) {
        const V3 b=path(float(j)/n);
        g.tube(a,b,radius,m,4,false);
        a=b;
    }
}

// The stripes share edges and normals with the surrounding paint, even on the removable lid.
template<class Sample>
void bands(Geo g,Mat paint,int n,Sample p) {
    skin(g,paint,n,1,[&](float u,float v){return p(u,gap*v);});
    skin(g,white,n,4,[&](float u,float v){return p(u,lerp(gap,stripe,v));});
}

V3 point(float x,float y,float z) {
    const float f=smooth(1.77f,bow,x)*(.27f*y*y+.09f*smooth(.76f,.94f,y));
    const float r=smooth(-1.82f,tail,x)*(.117f*y*y+.068f*smooth(.76f,.94f,y));
    return {x-f+r,y,z};
}

float breadth(float x) {
    return section(x,{{tail,.912f},{-2.02f,.972f},{-1.5f,1.0015f},{-1.08f,.999f},
        {-.84f,.97f},{-.55f,.806f},{-.27f,.763f},{.23f,.79f},{.8f,.939f},
        {1.06f,.977f},{1.4f,.986f},{1.8f,.968f},{2.19f,.935f},{bow,.889f}});
}

float shoulder(float x) {
    return section(x,{{tail,.75f},{-2.01f,.776f},{-1.4f,.814f},{-1.03f,.792f},
        {-.87f,.749f},{-.55f,.686f},{-.22f,.658f},{.42f,.69f},{.96f,.745f},
        {1.37f,.776f},{1.69f,.731f},{2.06f,.603f},{bow,.502f}});
}

float belt(float x) {
    return section(x,{{hoop,.824f},{-.24f,.805f},{.55f,.798f},{pillar,.789f}});
}

float base(float x) {
    return floorHeight+.046f*smooth(1.78f,bow,x)+.084f*smooth(-1.76f,tail,x);
}

V3 sideAt(float x,float z) {
    const float t=sat((z-base(x))/(shoulder(x)-base(x)));
    const float door=smooth(-.95f,-.51f,x)*smooth(.95f,.55f,x);
    const float hollow=.018f*(1-t)+.025f*(1-smooth(0,.3f,t))+
        door*(.077f*smooth(.76f,.35f,t)-.072f*smooth(.38f,.04f,t));
    return point(x,breadth(x)-hollow,z);
}

void arches(Geo g,Mat paint,float center) {
    const bool front=center>0;
    const float spring=front?.374f:.392f, inside=front?.458f:.614f;
    const auto lip=[&](float u) {
        const float x=center-archRadius*std::cos(Pi*u);
        return sideAt(x,spring+.362f*std::sin(Pi*u));
    };
    skin(g,paint,32,4,[&](float u,float v){
        const V3 p=lip(u);
        return sideAt(p.x,lerp(p.z,shoulder(p.x),v))+across*(.005f*std::sin(Pi*v));
    },true);
    const auto returnAt=[&](float u,float v) {
        V3 p=lip(u);
        p.y=lerp(p.y,inside,v);
        const float inset=front?.689f:.695f;
        p.z-=(p.z-spring)*(front?.62f:.49f)*smooth(inset,inside,p.y);
        return p;
    };
    skin(g,carbon,32,1,[&](float u,float v){return returnAt(u,v*.045f);});
    skin(g,seal,32,front?5:4,[&](float u,float v){return returnAt(u,.045f+.955f*v);});
    const V3 hub{center,inside,spring};
    for(int i=0;i<32;++i) g.tri(hub,returnAt(i/32.f,1),returnAt((i+1)/32.f,1),seal);
    for(float sign:{-1.f,1.f}) {
        const float x=center+sign*archRadius;
        skin(g,seal,5,1,[&](float u,float v){
            V3 p=sideAt(x,lerp(floorHeight,spring,u));
            p.y=lerp(p.y,inside,v);
            return p;
        },sign>0);
    }
    g.quad(hub-along*archRadius,hub+along*archRadius,
        {center+archRadius,inside,floorHeight},{center-archRadius,inside,floorHeight},seal);
    skin(g,black,1,1,[&](float u,float v){
        return V3{center+archRadius*(2*u-1),inside*v,floorHeight};
    },true);
}

// Cross sections begin at the window sill and end tangent to the outside of the door.
V3 doorTop(float x,float v) {
    const V3 a{x,.678f,belt(x)}, b{x,breadth(x),shoulder(x)};
    return bezier(a,a+V3{0,.045f,-.005f},b+Up*.082f,b,v);
}

V3 bonnet(float x,float y) {
    const float z=section(x,{{cowl,.709f},{1.43f,.699f},{1.85f,.639f},
        {latch,.578f},{2.25f,.526f},{bow,.482f}});
    const float s=y/rail;
    return point(x,y,z+s*s*lerp(.028f,.02f,smooth(cowl,bow,x)));
}

V3 frontRoot(float x) {
    if(x>=cowl) return bonnet(x,rail);
    const float t=(x-pillar)/(cowl-pillar);
    return {x,lerp(.678f,rail,t*t),lerp(belt(pillar),bonnet(cowl,rail).z,t)};
}

V3 fender(float x,float v) {
    const V3 a=frontRoot(x), b=point(x,breadth(x),shoulder(x));
    const float swell=section(x,{{pillar,.029f},{1.18f,.094f},{1.42f,.116f},
        {1.81f,.092f},{2.14f,.051f},{bow,.019f}});
    const float t=smooth(pillar,1.02f,x);
    const V3 p=bezier(a,a+V3{0,lerp(.045f,.11f,t),lerp(-.005f,swell,t)},
        b+Up*lerp(.082f,swell,t),b,v);
    return point(x,p.y,p.z);
}

// A pair of deep radiator exits diverge from the central spine. The forward
// wall carries the grille and the long aft ramp returns to the cowl.
void frontLid(Geo g,Mat paint) {
    const auto top=[](float u,float v) {
        const float x=lerp(cowl,latch,u);
        const float in=lerp(.412f,.179f,smooth(.04f,.86f,u));
        const float out=lerp(.515f,.54f,u);
        const float y=section(v,{{0,stripe},{.19f,in},{.8f,out},{1,rail}});
        const float trough=smooth(.075f,.799f,u)*smooth(.965f,.795f,u)*
            smooth(.16f,.29f,v)*smooth(.86f,.735f,v);
        return bonnet(x,y)-Up*(.107f*trough);
    };
    bands(g,paint,26,[](float u,float y){return bonnet(lerp(cowl,latch,u),y);});
    const auto strip=[&](float start,float end,int n,bool intake) {
        const auto run=[&](float a,float b,int k,Mat m){
            skin(g,m,n,k,[&](float u,float v){return top(lerp(start,end,u),lerp(a,b,v));});
        };
        run(0,.22f,4,paint);
        run(.22f,.79f,7,intake?voidMat:paint);
        run(.79f,1,4,paint);
    };
    strip(0,.796f,17,false);
    strip(.796f,.95f,6,true);
    strip(.95f,1,3,false);
    for(int i=1;i<12;++i) {
        const float t=.225f+i*.046f;
        welt(g,carbon,4,[&](float u){return top(.8f+.143f*u,t)+Up*.0015f;},.003f);
    }
    const auto bottom=[&](float u,float v){
        return bonnet(lerp(cowl,latch,u),rail*v)-Up*(.019f+.105f*smooth(.07f,.79f,u)*smooth(.999f,.79f,u)*
            smooth(.27f,.438f,v)*smooth(1,.9f,v));
    };
    skin(g,carbon,20,10,bottom,true);
    for(float t:{0.f,1.f}) {
        skin(g,seal,12,1,[&](float u,float v){
            return lerp(bonnet(lerp(cowl,latch,t),rail*u),bottom(t,u),v);
        },t>0);
        welt(g,seal,12,[&](float u){return bonnet(lerp(cowl,latch,t),rail*u);});
    }
    skin(g,seal,26,1,[&](float u,float v){return lerp(top(u,1),bottom(u,1),v);});
    welt(g,seal,26,[&](float u){return top(u,1);});
}

void radiatorBay(Geo g) {
    const auto rim=[](float u,float v){return bonnet(lerp(cowl,latch,u),rail*v);};
    const auto well=[](float u,float v){return V3{lerp(1.308f,1.971f,u),.414f*v,.315f};};
    skin(g,black,4,4,well);
    for(float t:{0.f,1.f}) {
        skin(g,carbon,10,2,[&](float u,float v){return lerp(rim(t,u),well(t,u),v);},t==0);
    }
    skin(g,carbon,14,2,[&](float u,float v){return lerp(rim(u,1),well(u,1),v);},true);
    for(int i=0;i<13;++i) {
        const float x=1.455f+i*.035f;
        g.beam({x,0,.36f},{x,.405f,.36f},.018f,.053f,titanium);
    }
    g.tube({1.324f,.394f,.539f},{1.96f,.38f,.414f},.032f,seal,8);
}

V3 roof(float u,float v) {
    const float x=lerp(hoop,.411f-.223f*v*v*v,u);
    const float z=section(x,{{hoop,1.065f},{-.295f,1.097f},{-.057f,1.109f},
        {.164f,1.098f},{.411f,1.05f}});
    return {x,.462f*v,z-.04f*v*v};
}

V3 windscreen(float u,float v) {
    const V3 a=roof(1,v);
    const V3 b=v<.8f?bonnet(cowl,rail*v/.8f):frontRoot(lerp(cowl,pillar,(v-.8f)*5));
    const V3 p=lerp(a,b,u);
    return p+V3{.029f*std::sin(Pi*u),.028f*v*std::sin(Pi*u),.039f*std::sin(Pi*u)};
}

V3 sideWindow(float u,float v) {
    const V3 a=roof(u,1),b=doorTop(lerp(hoop,pillar,u),0);
    V3 p=lerp(a,b,v);
    p+=V3{.029f*u,.028f,.039f*u}*std::sin(Pi*v);
    return p;
}

void cabinShell(Geo g,Mat paint) {
    bands(g,paint,14,[](float u,float y){return roof(u,y/.462f);});
    skin(g,paint,14,7,[](float u,float v){return roof(u,lerp(stripe/.462f,1.f,v));});
    const auto window=[&](auto p,float left,float right,float bottom,float top,Mat tint,int n,int k,bool reverse){
        const auto pane=[&](float a,float b,float c,float d,Mat finish,int m,int count){
            skin(g,finish,m,count,[&](float u,float v){return p(lerp(a,b,u),lerp(c,d,v));},reverse);
        };
        pane(left,right,bottom,top,tint,n,k);
        pane(0,left,0,1,black,2,k);
        pane(right,1,0,1,black,2,k);
        if(bottom>0) pane(left,right,0,bottom,black,n,1);
        pane(left,right,top,1,black,n,1);
    };
    window(windscreen,.036f,.948f,0,.969f,glass(0x233b4c,.36f),13,22,false);
    window(sideWindow,.088f,.947f,.048f,.922f,glass(0x172d40,.41f),16,8,false);
    for(float v:{.972f,.994f}) welt(g,seal,13,[&](float u){return windscreen(u,v);},.005f);
    welt(g,seal,20,[](float v){return windscreen(.947f,v);},.005f);
    welt(g,seal,14,[](float u){return sideWindow(u,.952f);},.007f);
    welt(g,paint,14,[](float v){return sideWindow(.997f,v);},.012f);
    welt(g,seal,13,[](float u){return roof(u,.913f);});
    welt(g,black,11,[](float v){return windscreen(.917f+.022f*v,.86f*v)+Up*.006f;},.007f);
    g.beam(windscreen(.965f,.72f),windscreen(.916f,.46f)+Up*.01f,.017f,.009f,carbon);

    // Rear cabin bulkhead behind the two seats.
    skin(g,black,10,3,[](float u,float v){
        const V3 p=u<.7f?roof(0,u/.7f):sideWindow(0,(u-.7f)/.3f);
        return V3{hoop+.014f,p.y*.96f,lerp(.192f,p.z-.027f,v)};
    },true);
}

void mirrors(Geo g,Mat paint) {
    const V3 a=doorTop(.602f,.18f),b{.588f,.982f,.805f};
    g.cone(a,b,.022f,.014f,carbon,9);
    g.ellipsoid(a,{.073f,.035f,.024f},black,10,5);
    const auto rim=[](float t,float r) {
        const float y=std::cos(2*Pi*t), z=std::sin(2*Pi*t);
        return V3{.531f-.027f*y*r,.999f+.12f*y*r,.835f+(.046f*z+.015f*y)*r};
    };
    skin(g,paint,20,6,[&](float u,float v){
        const float t=1.52f*v;
        return rim(u,std::cos(t))+along*(.127f*std::sin(t));
    });
    skin(g,black,20,2,[&](float u,float v){return rim(u,1-.135f*v)-along*(.004f*v);},true);
    g.ellipsoid({.656f,.999f,.835f},{.004f,.01f,.006f},paint,8,4);
    const V3 center=rim(0,0)-along*.009f;
    for(int i=0;i<20;++i) g.tri(center,rim((i+1)/20.f,.865f)-along*.004f,
        rim(i/20.f,.865f)-along*.004f,glass(0xabc2ce,.81f));
}

float spineWidth(float x) {
    return section(x,{{tail,.279f},{-1.63f,.29f},{-1.29f,.331f},{-.83f,.388f},{hoop,.462f}});
}

V3 hatch(float x,float y) {
    const float z=section(x,{{tail,.813f},{-2.01f,.819f},{-1.63f,.859f},
        {-1.12f,.948f},{-.76f,1.026f},{hoop,1.065f}});
    const float v=y/spineWidth(x);
    return point(x,y,z-lerp(.01f,.04f,smooth(-1.82f,hoop,x))*v*v);
}

void powertrain(Geo g,Mat paint) {
    constexpr float back=-1.623f, front=-.695f;
    const auto cover=[](float u,float v){
        const float x=lerp(back,front,u);
        return hatch(x,spineWidth(x)*v);
    };
    for(bool rear:{true,false}) {
        const auto xAt=[&](float u){return rear?lerp(tail,back,u):lerp(front,hoop,u);};
        bands(g,paint,7,[&](float u,float y){return hatch(xAt(u),y);});
        skin(g,paint,7,5,[&](float u,float v){
            return hatch(xAt(u),lerp(stripe,spineWidth(xAt(u)),v));
        });
    }
    skin(g,clear(151),16,9,[&](float u,float v){return cover(u,.858f*v);});
    skin(g,black,16,2,[&](float u,float v){return cover(u,lerp(.858f,1.f,v));});
    for(float end:{0.f,1.f}) {
        welt(g,seal,12,[&](float u){return cover(end,u);},.012f);
        skin(g,carbon,8,1,[&](float u,float v){return cover(end,u)-Up*(.323f*v);},end>0);
    }
    skin(g,black,6,3,[&](float u,float v){
        return V3{lerp(back,front,u),spineWidth(lerp(back,front,u))*v,.641f};
    });
    for(int j=0;j<7;++j) {
        const float u=.058f+.143f*j;
        skin(g,titanium,2,2,[&](float a,float b){
            return cover(u+.061f*a,.856f+.14f*b)+Up*(.019f*(1-a));
        });
    }
    const V3 start{-1.47f,.115f,.748f},end{-.772f,.123f,.858f};
    g.cone(start,end,.081f,.095f,carbon,12);
    for(int j=0;j<3;++j) {
        const V3 root=lerp(start,end,.328f+.212f*j);
        g.cone(root,root+V3{0,.164f,-.106f},.059f,.043f,titanium,8);
    }
    g.tube({-1.5f,.025f,.811f},{-.807f,.024f,.914f},.024f,alloy,8);
    g.tube({-1.446f,.186f,.762f},{-1.446f,.186f,.81f},.046f,alloy,12);
}

// The air channel has two independent walls below the flying buttress.
// It starts shallow at the tail, dives inboard of the tire and opens onto the door.
V3 trench(float x,float v) {
    const V3 a=hatch(x,spineWidth(x));
    const float y=section(x,{{tail,.472f},{-1.86f,.49f},{-1.16f,.527f},{-.86f,.59f},{hoop,.678f}});
    const float z=section(x,{{tail,.795f},{-2.02f,.756f},{-1.49f,.608f},{-1.09f,.512f},
        {-.82f,.468f},{-.666f,.62f},{hoop,belt(hoop)}});
    const V3 b=point(x,y,z);
    const V3 p=bezier(a,a+V3{0,.045f,-.042f},b-V3{0,.06f,.007f},b,v);
    const V3 join=lerp(a,b,v)+across*(.028f*std::sin(Pi*v));
    return lerp(p,join,smooth(-.636f,hoop,x));
}

V3 haunch(float x,float v) {
    const V3 a=trench(x,1),b=point(x,breadth(x),shoulder(x));
    const float z=section(x,{{tail,.816f},{-2.03f,.831f},{-1.39f,.871f},{-1.05f,.861f},
        {-.881f,.791f},{-.705f,.611f},{hoop,.761f}});
    const float t=smooth(-1.99f,-1.62f,x)*smooth(-.61f,-.809f,x);
    const float y=lerp(a.y,.647f,t);
    const V3 p=bezier(a,{x,y,a.z},{x,y,z+.012f},point(x,lerp(y,b.y,.66f),z),sat(v/.64f));
    const V3 q=bezier(point(x,lerp(y,b.y,.66f),z),point(x,lerp(y,b.y,.858f),z),
        point(x,b.y,z-.005f),b,sat((v-.64f)/.36f));
    V3 r=v<.64f?p:q;
    r.x=point(x,r.y,r.z).x;
    const V3 join=bezier(a,a+V3{0,.045f,-.005f},b+Up*.082f,b,v);
    return lerp(r,join,smooth(-.663f,hoop,x));
}

void buttress(Geo g,Mat paint) {
    const auto bridge=[](float u,float v) {
        const V3 a=bezier({-.401f,.397f,1.06f},{-.817f,.482f,1.03f},
            {-1.255f,.734f,.895f},{-1.846f,.74f,.82f},u);
        const V3 b=bezier({-.497f,.585f,.911f},{-.782f,.614f,.969f},
            {-.966f,.875f,.826f},{-1.29f,.951f,.781f},u);
        V3 p=lerp(a,b,v);
        p.z+=.045f*std::sin(Pi*v);
        return p;
    };
    const auto under=[&](float u,float v){
        V3 p=bridge(u,v);
        p.z-=.024f+.046f*std::sin(Pi*v);
        return p;
    };
    skin(g,paint,19,7,bridge,true);
    skin(g,paint,19,5,under);
    for(float t:{0.f,1.f}) {
        skin(g,paint,19,2,[&](float u,float v){return lerp(bridge(u,t),under(u,t),v);},t>0);
        skin(g,paint,7,1,[&](float u,float v){return lerp(bridge(t,u),under(t,u),v);},t==0);
    }
}

void flanks(Geo g,Mat paint) {
    for(float center:{-axle,axle}) arches(g,paint,center);
    const auto panel=[&](float from,float to,int n) {
        skin(g,paint,n,9,[&](float u,float v){
            const float x=lerp(from,to,u);
            return sideAt(x,lerp(base(x),shoulder(x),v));
        },true);
        skin(g,black,n,3,[&](float u,float v){
            const float x=lerp(from,to,u);
            return point(x,sideAt(x,base(x)).y*v,base(x));
        },true);
    };
    panel(tail,-axle-archRadius,11);
    panel(-axle+archRadius,axle-archRadius,34);
    panel(axle+archRadius,bow,11);
    skin(g,paint,24,6,[](float u,float v){return doorTop(lerp(hoop,pillar,u),v);});
    skin(g,paint,34,10,[](float u,float v){return trench(lerp(tail,hoop,u),v);});
    skin(g,paint,34,14,[](float u,float v){return haunch(lerp(tail,hoop,u),v);});
    skin(g,paint,32,11,[](float u,float v){return fender(lerp(pillar,bow,u),v);});
    bands(g,paint,9,[](float u,float y){return bonnet(lerp(latch,bow,u),y);});
    skin(g,paint,9,9,[](float u,float v){return bonnet(lerp(latch,bow,u),lerp(stripe,rail,v));});

    // Exposed mouth at the leading edge of the intercooler pod.
    const auto mouth=[](float t,float v) {
        const float x=-.582f-.172f*t-.064f*t*t;
        const float y=.852f+.032f*t;
        return V3{x+.051f*(1-v),lerp(y-.069f,y+.081f,v),
            .449f+.345f*t+.014f*std::sin(Pi*v)};
    };
    skin(g,voidMat,11,5,mouth,true);
    for(float end:{0.f,1.f}) {
        welt(g,carbon,10,[&](float u){return mouth(u,end);},.009f);
        skin(g,paint,11,4,[&](float u,float v){
            const V3 a=mouth(u,end);
            const V3 b=haunch(lerp(-.823f,-1.179f,u),end==0?.305f:.864f);
            return bezier(a,a+V3{-.043f,.034f*end,.012f},b+along*.11f,b,v);
        },end==0);
    }
    for(int i=1;i<7;++i) {
        const float t=i/7.f;
        g.beam(mouth(t,.03f)+along*.002f,mouth(t,.97f)+along*.002f,.012f,.007f,carbon);
    }

    // A sharp, rising blade along the lower door meets the pod. Its top
    // surface is visible through the opening below the buttress.
    const auto sill=[](float u,float v){
        const float x=lerp(-.936f,.908f,u);
        const float z=section(x,{{-.936f,.497f},{-.651f,.435f},{.332f,.334f},{.69f,.285f},{.908f,.177f}});
        const V3 a=sideAt(x,z),b{x,lerp(.967f,.928f,smooth(-.936f,.14f,x)),z-.029f};
        return lerp(a,b,v)+Up*(.016f*std::sin(Pi*v));
    };
    skin(g,paint,23,5,sill);
    skin(g,paint,23,4,[&](float u,float v){
        const V3 a=sill(u,1);
        return lerp(a,sideAt(a.x,.166f),v)+across*(.014f*std::sin(Pi*v));
    });
    const auto foot=[](float u,float v){
        const float x=lerp(-.975f,.975f,u);
        return lerp(sideAt(x,.162f),V3{x,.976f,.145f},v);
    };
    skin(g,carbon,24,2,foot);
    skin(g,black,24,1,[&](float u,float v){return foot(u,1)-Up*(.025f*v);});
    skin(g,carbon,24,1,[&](float u,float v){return lerp(foot(u,1)-Up*.025f,sideAt(foot(u,0).x,floorHeight),v);});
    const auto shut=[](float x,float v){
        const float y=lerp(x,x<0?-.297f:.924f,v);
        return sideAt(y,lerp(shoulder(y),.178f,v));
    };
    for(float x:{-.434f,.769f}) {
        welt(g,seal,7,[&](float v){return doorTop(x,v);});
        welt(g,seal,13,[&](float v){return shut(x,v);});
    }
    welt(g,seal,16,[](float u){return sideAt(lerp(-.297f,.924f,u),.178f);});
    welt(g,black,5,[](float v){return sideAt(1.773f-.025f*v,.365f+.148f*v)+across*.003f;},.013f);
    welt(g,lit(0xff760e,1.6f),5,[](float v){return sideAt(1.773f-.025f*v,.372f+.132f*v)+across*.012f;},.007f);
    welt(g,red,6,[](float v){return sideAt(-1.806f+.043f*v,.344f+.156f*v)+across*.004f;},.009f);
}

void noseCone(Geo g,Mat paint) {
    const auto upper=[](float v){
        return v<.6f?bonnet(bow,rail*v/.6f):fender(bow,(v-.6f)*2.5f);
    };
    const auto lower=[](float v){
        const float y=section(v,{{0,0},{.415f,.56f},{.51f,.64f},{.83f,.788f},{1,.846f}});
        return point(bow,y,.166f+.048f*smooth(.436f,.78f,v));
    };
    const auto face=[&](float u,float v){
        V3 a=upper(v),b=lower(v);
        const float z=lerp(a.z,b.z,u);
        const V3 outer=sideAt(bow,lerp(shoulder(bow),base(bow),u));
        const float f=smooth(.83f,1,v);
        V3 p=lerp(a,b,u);
        const float cut=smooth(.415f,.555f,v)*smooth(.851f,.81f,v);
        p.x-=.032f*u+.151f*cut*std::sin(Pi*u);
        p.z=z;
        return p+(outer-lerp(upper(1),lower(1),u))*f+along*(.032f*u*f);
    };
    const auto grille=[&](float u,float v) {
        const V3 p=face(u,.415f*v);
        return p-along*(.096f+.022f*std::sin(Pi*u));
    };
    skin(g,voidMat,5,13,grille);
    for(int i=1;i<7;++i) {
        const float t=i/7.f;
        welt(g,carbon,9,[&](float v){return grille(t,v)+along*.006f;},.005f);
    }
    for(int i=1;i<13;++i) {
        const float t=i/13.f;
        g.tube(grille(0,t)+along*.01f,grille(1,t)+along*.01f,.004f,black,4,false);
    }
    for(float t:{0.f,1.f}) {
        skin(g,carbon,12,1,[&](float u,float v){return lerp(face(t,.415f*u),grille(t,u),v);},t==0);
    }
    skin(g,carbon,9,1,[&](float u,float v){return lerp(face(u,.415f),grille(u,1),v);});
    skin(g,carbon,9,4,[&](float u,float v){return face(u,lerp(.415f,.509f,v));});
    skin(g,paint,9,11,[&](float u,float v){return face(u,lerp(.509f,.833f,v));});
    skin(g,paint,9,6,[&](float u,float v){return face(u,lerp(.833f,1.f,v));});
    welt(g,carbon,9,[&](float u){return face(u,.509f);},.009f);
    const auto lip=[&](float v) {
        V3 p=face(1,v);
        p.x+=.08f*(1-smooth(.56f,1,v));
        p.z-=.014f;
        return p;
    };
    skin(g,carbon,25,2,[&](float u,float v){return lerp(face(1,u),lip(u),v);},true);
    skin(g,black,25,1,[&](float u,float v){return lip(u)-Up*(.018f*v);},true);
    skin(g,carbon,25,2,[&](float u,float v){
        return lerp(lip(u)-Up*.018f,point(bow,sideAt(bow,base(bow)).y*u,base(bow)),v);
    },true);
}

void headlights(Geo g,const Spec& s) {
    // A round shoulder narrows to a small radius at the leading tip.
    const auto lens=[](float u,float v){
        const float x=lerp(1.834f,2.297f,u);
        const float inner=section(u,{{0,.489f},{.12f,.245f},{.46f,.086f},{.85f,.074f},{1,.144f}});
        const float outer=section(u,{{0,.617f},{.16f,.817f},{.42f,.846f},{.76f,.622f},{1,.237f}});
        V3 p=fender(x,lerp(inner,outer,v));
        return p+Up*(.009f+.022f*std::sin(Pi*u)*std::sin(Pi*v));
    };
    skin(g,glass(0x152033,.53f),17,9,lens);
    for(float t:{0.f,1.f}) {
        welt(g,seal,17,[&](float u){return lens(u,t);},.009f);
        welt(g,seal,3,[&](float v){return lens(t,v);},.008f);
    }
    welt(g,alloy,15,[&](float u){return lens(.107f+.809f*u,.085f)+Up*.005f;},.005f);
    welt(g,lamp,10,[&](float v){return lens(.107f-.052f*std::sin(Pi*v),lerp(.085f,.915f,v))+Up*.005f;},.007f);
    welt(g,lamp,12,[&](float u){return lens(.107f+.508f*u,.915f)+Up*.004f;},.007f);
    // Two staggered modules, each with a polished shelf and a U-shaped guide.
    const V3 normal=unit(V3{.78f,.14f,1});
    for(int j=0;j<2;++j) {
        const float u=j==0?.298f:.646f;
        const V3 p=j==0?lens(u,.55f)+normal*.021f:s.head+normal*.024f;
        g.cone(p-normal*.042f,p,.058f,.046f,titanium,14);
        g.cone(p,p+normal*.005f,.042f,.036f,alloy,14);
        g.tube(p+normal*.005f,p+normal*.008f,.033f,glass(0x304361),14);
        g.cone(p+normal*.008f,p+normal*.014f,.026f,.021f,lamp,12);
        const auto guide=[&](float v){
            const float turn=smooth(.24f,0,v)+smooth(.76f,1,v);
            return lens(u+.119f-.115f*turn,.17f+.659f*v)+Up*.014f;
        };
        skin(g,alloy,2,10,[&](float t,float v){
            return guide(v)+V3{.028f*(t-.5f),0,-.009f*t};
        });
        welt(g,lamp,10,guide,.006f);
    }
}

V3 rearEdge(float v) {
    if(v<.3f) return hatch(tail,spineWidth(tail)*v/.3f);
    if(v<.52f) return trench(tail,(v-.3f)/.22f);
    return haunch(tail,(v-.52f)/.48f);
}

V3 transom(float v,float u) {
    const V3 a=rearEdge(v);
    const V3 outer=sideAt(tail,lerp(shoulder(tail),.501f,u));
    const V3 b=point(tail,v*sideAt(tail,.501f).y,.501f+.011f*(1-v));
    V3 p=lerp(a,b,u);
    const float inset=smooth(.251f,.339f,v)*smooth(.978f,.925f,v);
    p.x+=.168f*inset*smooth(0,.19f,u)*smooth(1,.827f,u)+.024f*std::sin(Pi*u);
    p+= (outer-lerp(rearEdge(1),point(tail,sideAt(tail,.501f).y,.501f),u))*smooth(.935f,1,v);
    return p;
}

void turbofan(Geo g) {
    // Nested, hollow red rings surrounding the dark intercooler exhaust.
    const V3 end=jet+along*.24f;
    g.cone(end,jet+along*.026f,.118f,.114f,black,32,false);
    g.tube(end,end+along*.008f,.117f,voidMat,32);
    for(int j=0;j<12;++j) {
        const float t=Tau*j/12;
        const V3 r{0,std::cos(t),std::sin(t)};
        g.beam(jet+r*.114f+along*.034f,end+r*.117f,.006f,.005f,carbon);
    }
    g.cone(jet+along*.034f,jet+along*.009f,.116f,.108f,red,36,false);
    g.torus(jet+along*.012f,along,.092f,.019f,red,36,8);
    g.torus(jet+along*.015f,along,.112f,.004f,titanium,32,5);
    skin(g,carbon,32,2,[&](float u,float v) {
        const V3 r{0,std::cos(Tau*u),std::sin(Tau*u)};
        return lerp(jet+along*.009f,end,v)+r*lerp(.072f,.058f,v);
    },true);
    g.torus(jet+along*.004f,along,.072f,.004f,red,32,5);
    g.torus(jet+along*.067f,along,.065f,.003f,titanium,24,4);
    for(int j=0;j<4;++j) {
        const V3 a=jet+along*.086f+Up*(.028f*j-.042f);
        g.beam(a-across*.044f,a+across*.044f,.011f,.006f,black);
    }
}

void exhaust(Geo g,const Spec& s) {
    const V3 p=s.tailpipe;
    const float r=s.outlet;
    g.cone(p+along*.087f,p+along*.028f,r+.035f,r+.018f,black,28);
    g.cone(p+along*.045f,p+along*.006f,r+.013f,r+.005f,titanium,28,false);
    g.torus(p+along*.004f,along,r+.002f,.004f,alloy,28,5);
    skin(g,carbon,28,1,[&](float u,float v){
        return p+along*(.027f*v)+V3{0,std::cos(Tau*u),std::sin(Tau*u)}*(r-.009f*v);
    },true);
    g.tube(p+along*.024f,p+along*.026f,r-.007f,voidMat,28);
}

void valance(Geo g,Mat paint) {
    const auto bottom=[](float v){
        const float y=v*sideAt(tail,base(tail)).y;
        return point(tail,y,base(tail)+.104f*smooth(.03f,.42f,v)*smooth(.86f,.56f,v)+
            .097f*smooth(.64f,.28f,v))+along*(.082f*(1-v));
    };
    const auto grille=[&](float u,float v){
        const V3 a=transom(v,1),b=bottom(v);
        const V3 edge=sideAt(tail,lerp(.501f,base(tail),u));
        V3 p=lerp(a,b,u);
        const float slot=smooth(.67f,.802f,v)*smooth(.964f,.91f,v);
        p.x+=.037f*smooth(.007f,.225f,u)+.09f*slot*std::sin(Pi*u);
        p+= (edge-lerp(transom(1,1),bottom(1),u)-along*(.037f*smooth(.007f,.225f,u)))*smooth(.94f,1,v);
        return p;
    };
    skin(g,paint,11,32,[](float u,float v){return transom(v,u);},true);
    skin(g,paint,2,22,[&](float u,float v){return grille(.148f*u,v);},true);
    skin(g,voidMat,6,16,[&](float u,float v){return grille(.148f+.852f*u,.729f*v);},true);
    skin(g,paint,6,10,[&](float u,float v){return grille(.148f+.852f*u,.729f+.271f*v);},true);
    for(int i=1;i<5;++i) {
        const float t=.148f+.17f*i;
        welt(g,carbon,13,[&](float v){return grille(t,.723f*v)-along*.004f;},.005f);
    }
    for(int i=0;i<11;++i) {
        const float t=.255f+.043f*i;
        g.beam(grille(.17f,t)-along*.004f,grille(.97f,t+.035f)-along*.004f,.007f,.008f,carbon);
    }
    const auto keel=[&](float v) {
        const float y=v*sideAt(tail,base(tail)).y;
        return point(tail,y,base(tail));
    };
    const auto ramp=[&](float u,float v){
        return lerp(grille(1,v),keel(v),u)+along*(.077f*std::sin(Pi*u)*(1-v));
    };
    skin(g,carbon,5,24,ramp,true);
    welt(g,black,24,[&](float v){return grille(1,v);},.014f);
    for(float v:{.091f,.293f,.509f,.682f}) {
        const auto strake=[&](float t,float h){
            const V3 a=ramp(t,v),b{-2.35f+.118f*v*v,a.y,.137f+.026f*v};
            return lerp(a,b+(along*.374f+Up*.014f)*t,h);
        };
        skin(g,carbon,5,2,strake);
        welt(g,black,5,[&](float u){return strake(u,1);},.006f);
    }
    g.beam({-2.295f,.201f,.499f},{-2.281f,.44f,.492f},.012f,.012f,red);
}

void airbrake(Geo g,Mat paint) {
    const auto blade=[](float u,float y){
        const float v=y/.61f;
        return V3{lerp(-2.359f+.055f*v*v,-2.033f+.029f*v*v,u),y,
            .858f-.012f*v*v-.019f*u+.009f*std::sin(Pi*u)};
    };
    const auto under=[&](float u,float v){
        return blade(u,.61f*v)-Up*(.016f+.011f*std::sin(Pi*u));
    };
    bands(g,paint,8,blade);
    skin(g,paint,8,8,[&](float u,float v){return blade(u,lerp(stripe,.61f,v));});
    skin(g,carbon,6,8,under,true);
    for(float t:{0.f,1.f}) {
        skin(g,paint,12,1,[&](float u,float v){return lerp(blade(t,.61f*u),under(t,u),v);},t>0);
    }
    skin(g,paint,8,1,[&](float u,float v){return lerp(blade(u,.61f),under(u,1),v);});
    g.beam({-2.233f,.194f,.77f},{-2.206f,.194f,.833f},.032f,.057f,black);
    g.beam({-2.355f,0,.851f},{-2.351f,.184f,.85f},.013f,.018f,black);
}

} // namespace

void fordGT(Geo g,const Spec& s,Mesh* hood) {
    const Mat paint=lacquer(s.color);
    Mesh body,lid;
    Geo half{body};
    flanks(half,paint);
    cabinShell(half,paint);
    powertrain(half,paint);
    buttress(half,paint);
    mirrors(half,paint);
    noseCone(half,paint);
    headlights(half,s);
    valance(half,paint);
    turbofan(half);
    exhaust(half,s);
    airbrake(half,paint);
    if(hood) radiatorBay(half);
    frontLid({lid},paint);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,lid);
    g.box({-2.283f,0,.419f},{.036f,.406f,.17f},black);
    g.tube({-2.328f,0,.528f},{-2.34f,0,.528f},.009f,carbon,8);
}

void fordGTLamps(Geo g,Mat brake,bool reversing) {
    for(float side:{-1.f,1.f}) {
        const V3 p{jet.x,side*jet.y,jet.z};
        g.torus(p-along*.006f,along,.092f,.009f,brake,36,6);
        g.torus(p-along*.004f,along,.104f,.003f,brake,36,4);
        const Mat reverse=reversing?lit(0xfff6df,6.f):titanium;
        g.beam({-2.308f,side*.227f,.413f},{-2.298f,side*.314f,.413f},.013f,.019f,reverse);
    }
    g.beam({-2.364f,-.179f,.851f},{-2.364f,.179f,.851f},.009f,.01f,brake);
}

} // namespace night

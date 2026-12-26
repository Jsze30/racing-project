#include "NSCoachwork.h"

namespace night {
namespace {

constexpr float axle=1.3555f, frontCut=.388f, rearCut=.386f;
constexpr float bow=2.27f, stern=-2.399f, hinge=.96f, quarter=-.82f, rail=-.435f;
constexpr float sill=.129f;
constexpr Mat carbon{0x181d24,.25f,.35f}, graphite{0x30363d,.28f,.37f};
constexpr Mat shade{0x05070a,.84f}, seal=rubber(0x0a0d10);
constexpr Mat alloy=steel(0xbac4cc,.2f), nickel=steel(0x717d87,.28f);
constexpr Mat enamel{0x0a0f17,.16f,.41f}, ice=lit(0xe0f4ff,4.8f);
constexpr V3 ahead{1,0,0}, outward{0,1,0};

template<class Path>
void piping(Geo g,Mat m,int count,float radius,Path path) {
    V3 a=path(0.f);
    for(int i=1;i<=count;++i) {
        const V3 b=path(float(i)/count);
        g.tube(a,b,radius,m,5,false);
        a=b;
    }
}

// Taper starts clear of the arches. Keep the longitudinal map monotone at the corners.
V3 station(float x,float y,float z) {
    const float y2=y*y;
    const float front=sat((x-1.75f)/(bow-1.75f));
    return {x-.501f*y2*front+.128f*y2*y2*smooth(-1.78f,stern,x),y,z};
}

float breadth(float x) {
    return section(x,{{stern,.952f},{-2.07f,.985f},{-axle,1.019f},{-1.04f,1.01f},
        {quarter,.952f},{-.48f,.918f},{.12f,.889f},{.67f,.919f},{.99f,.984f},
        {axle,1.012f},{1.72f,1.006f},{2.06f,.986f},{bow,.952f}});
}

float shoulder(float x) {
    return section(x,{{stern,.690f},{-2.04f,.766f},{-1.55f,.862f},{-1.27f,.878f},
        {quarter,.833f},{-.38f,.8f},{.4f,.786f},{.82f,.774f},{1.24f,.791f},
        {1.52f,.785f},{1.78f,.735f},{2.06f,.648f},{bow,.543f}});
}

float bottom(float x) {
    return sill+.072f*smooth(-1.77f,stern,x)+.021f*smooth(1.8f,bow,x);
}

V3 side(float x,float z) {
    const float t=sat((z-bottom(x))/(shoulder(x)-bottom(x)));
    const float waist=smooth(-.989f,-.49f,x)*smooth(.995f,.46f,x);
    const float tuck=section(t,{{0,.042f},{.12f,.026f},{.45f,.012f},{.84f,0},{1,0}});
    const float draw=section(t,{{0,-.05f},{.09f,-.028f},{.17f,.007f},{.34f,.046f},{.78f,0},{1,0}});
    return station(x,breadth(x)-(tuck+waist*draw)*smooth(bow,1.89f,x)*smooth(stern,-2.1f,x),z);
}

V3 bonnet(float x,float v) {
    const float w=section(x,{{hinge,.58f},{1.31f,.548f},{1.81f,.409f},{2.08f,.29f},{bow,.208f}});
    const float h=section(x,{{hinge,.831f},{1.26f,.798f},{1.73f,.733f},{2.07f,.655f},{bow,.601f}});
    const float flute=.015f*std::max(0.f,1-v*13)*smooth(bow,1.98f,x);
    return station(x,w*v,h-.026f*v*v+flute+.01f*smooth(.77f,1,v)*smooth(bow,2.09f,x));
}

V3 screen(float u,float v) {
    const float x=lerp(.931f,.227f,u)-lerp(.236f,.059f,u)*v*v+.052f*u*(1-u);
    const float z=lerp(.845f,1.174f,u)-lerp(.012f,.053f,u)*v*v+.15f*u*(1-u);
    return {x,v*lerp(.774f,.622f,u),z};
}

V3 roof(float u,float v) {
    const V3 rear{rail,.619f*v,1.194f-.056f*v*v};
    const float arch=u*(1-u);
    return lerp(rear,screen(1,v),u)+V3{0,.043f*v*arch,(.103f+.016f*v*v)*arch};
}

V3 waist(float x) {
    return {x,section(x,{{quarter,.847f},{-.22f,.824f},{.32f,.811f},{.695f,.774f}}),
        section(x,{{quarter,.858f},{-.27f,.85f},{.44f,.837f},{.695f,.833f}})};
}

V3 quarterLight(float t) {
    return bezier(waist(quarter),{-.806f,.791f,1.011f},{-.678f,.689f,1.104f},roof(0,1),t);
}

V3 window(float u,float v) {
    const V3 left=quarterLight(v), rightEdge=screen(v,1);
    const V3 base=waist(lerp(quarter,.695f,u));
    const V3 bend=base-lerp(waist(quarter),screen(0,1),u);
    return lerp(left,rightEdge,u)+lerp(bend,roof(u,1)-lerp(roof(0,1),roof(1,1),u),v)
        +outward*(.17f*u*(1-u)*v*(1-v));
}

V3 deck(float x,float v) {
    const float w=section(x,{{stern,.491f},{-2.14f,.477f},{-1.65f,.476f},{-1.11f,.536f},{rail,.619f}});
    const float z=section(x,{{stern,.81f},{-2.06f,.87f},{-1.54f,.975f},{-1.06f,1.086f},{rail,1.194f}});
    const float drop=lerp(.016f,.056f,smooth(-1.12f,rail,x));
    const float flutes=smooth(stern,-1.89f,x)*smooth(rail,-1.01f,x);
    return station(x,v*w,z-drop*v*v+flutes*(.035f*smooth(.68f,1,v)-.045f*smooth(.1f,.44f,v)));
}

// The upper C is also the end section of the sail between the engine bay and rear haunch.
V3 sail(float u,float v) {
    const float x=lerp(stern,rail,u);
    const V3 p=deck(x,1);
    const float s=lerp(stern,quarter,u);
    const V3 q=station(s,lerp(.868f,.847f,u),lerp(.796f,.858f,u)+.21f*u*(1-u));
    const V3 arc=quarterLight(1-v)-lerp(roof(0,1),waist(quarter),v);
    return lerp(p,q,v)+arc*(u*u*u)+Up*(.112f*v*(1-v)*(1-u));
}

V3 root(float x) {
    if(x<=quarter) return sail((x-stern)/(quarter-stern),1);
    if(x<.695f) return waist(x);
    if(x<hinge) return lerp(screen(0,1),bonnet(hinge,1),(x-.695f)/(hinge-.695f));
    return bonnet(x,1);
}

V3 wing(float x,float v) {
    const V3 a=root(x), b=side(x,shoulder(x));
    const float roll=smooth(stern,-2.06f,x)*smooth(.24f,-.84f,x);
    const float rise=smooth(.61f,1.21f,x)*smooth(bow,1.91f,x);
    const float tip=smooth(1.9f,bow,x);
    const float ridge=(.028f+.04f*roll+.05f*rise)*smooth(.077f,.244f,b.y-a.y);
    const float h=section(v,{{0,a.z},{.18f,lerp(a.z,b.z,.045f)+.013f*rise+.025f*tip},
        {.48f,lerp(a.z,b.z,.46f)+ridge+.056f*tip},
        {.724f,b.z+ridge+.105f*tip},{.875f,b.z+.74f*ridge+.114f*tip},{1,b.z}});
    const float crown=lerp(a.z,b.z,v*v)+.023f*v*(1-v);
    V3 p=station(x,lerp(a.y,b.y,v),lerp(crown,h,smooth(.132f,.257f,b.y-a.y)));
    if(x<=quarter) p.x=lerp(a.x,b.x,v);
    return p;
}

void lid(Geo panel,Geo body,Mat finish,bool separate) {
    const auto top=[](float u,float v){return bonnet(lerp(hinge,bow,u),v);};
    const auto underside=[&](float u,float v){return top(u,v)-Up*(.022f+.01f*std::sin(Pi*u)*(1-v));};
    skin(panel,finish,25,15,top);
    skin(panel,carbon,13,8,underside,true);
    for(int i=0;i<3;++i) {
        const auto edge=[&](float t,float depth){
            const float u=i==2?t:float(i), v=i==2?1.f:t;
            return lerp(top(u,v),underside(u,v),depth);
        };
        const int n=i==2?25:15;
        skin(panel,seal,n,1,edge,i==1);
        piping(panel,seal,n,.0031f,[&](float t){return edge(t,0);});
        if(!separate) continue;
        skin(body,seal,n,1,[&](float t,float v){return edge(t,0)-Up*(.024f*v);},i!=1);
        skin(body,graphite,n,4,[&](float t,float v){
            const V3 rim=edge(t,0)-Up*.024f;
            return lerp(rim,V3{1.58f+(rim.x-1.58f)*.65f,rim.y*.67f,.356f},v);
        },i!=1);
        piping(body,seal,n,.009f,[&](float t){return edge(t,1)-Up*.005f;});
    }
    if(separate) {
        skin(body,shade,12,7,[&](float u,float v){
            const V3 p=top(u,v);
            return V3{1.58f+(p.x-1.58f)*.65f,p.y*.67f,.356f};
        });
        for(int j=0;j<5;++j) body.beam({1.26f,.024f+.055f*j,.359f},{1.89f,.024f+.038f*j,.359f},.013f,.006f,carbon);
        body.tube({2.16f,.026f,.465f},{2.16f,.026f,.536f},.008f,nickel,8);
    }
    skin(body,finish,5,16,[](float u,float v){return lerp(screen(0,v),bonnet(hinge,v),u);});
}

void well(Geo g,Mat finish,bool front) {
    const float hub=front?axle:-axle, radius=front?frontCut:rearCut;
    const float spring=front?.398f:.414f, reach=front?.377f:.394f;
    const float inside=front?.474f:.609f;
    const auto arch=[&](float u){
        const float x=hub-radius*std::cos(Pi*u);
        return side(x,spring+reach*std::sin(Pi*u));
    };
    const auto wall=[&](V3 p,float v){
        p.y=lerp(p.y,inside,v);
        if(front) p.z-=.13f*smooth(.68f,inside,p.y)*sat((p.z-spring)/reach);
        return p;
    };
    skin(g,finish,34,4,[&](float u,float v){
        const V3 p=arch(u);
        return side(p.x,lerp(p.z,shoulder(p.x),v))+outward*(.012f*v*(1-v));
    },true);
    skin(g,carbon,34,1,[&](float u,float v){return wall(arch(u),v*.045f);});
    skin(g,seal,34,front?5:2,[&](float u,float v){return wall(arch(u),lerp(.045f,1.f,v));});
    const V3 center{hub,inside,spring};
    for(int i=0;i<34;++i)
        g.tri(center,wall(arch(i/34.f),1),wall(arch((i+1)/34.f),1),seal);
    for(float d:{-1.f,1.f}) {
        const float x=hub+d*radius;
        skin(g,seal,6,1,[&](float u,float v){return wall(side(x,lerp(sill,spring,u)),v);},d>0);
    }
    g.quad({hub-radius,inside,sill},{hub-radius,inside,spring},{hub+radius,inside,spring},{hub+radius,inside,sill},seal);
    skin(g,carbon,1,1,[&](float u,float v){return V3{hub+radius*(2*u-1),inside*v,sill};},true);
}

// Three staggered rows of pressure relief ports, each with a turned-in lip.
void louvers(Geo g,Mat finish) {
    const auto surface=[](float x,float t){
        return wing(x+.094f*(t-.55f),t);
    };
    constexpr float first=1.175f, step=.092f, inner=.351f, row=.146f;
    for(int col=0;col<3;++col) for(int j=0;j<3;++j) {
        const float x=first+(col+.5f)*step, t=inner+(j+.5f)*row;
        const auto port=[&](float u,float r,float depth){
            const float angle=Tau*u+Pi*.25f;
            return surface(x+.029f*r*std::cos(angle),t+.052f*r*std::sin(angle))-Up*depth;
        };
        skin(g,finish,12,2,[&](float u,float v){
            const float angle=Tau*u+Pi*.25f, c=std::cos(angle), s=std::sin(angle);
            const float f=.5f/std::max(std::abs(c),std::abs(s));
            return surface(x+c*lerp(.029f,step*f,v),t+s*lerp(.052f,row*f,v));
        },true);
        skin(g,graphite,12,1,[&](float u,float v){return port(u,1-.145f*v,.004f*v);});
        skin(g,shade,12,1,[&](float u,float v){return port(u,.855f-.12f*v,.004f+.022f*v);});
        for(int i=0;i<12;++i)
            g.tri(surface(x,t)-Up*.026f,port(i/12.f,.735f,.026f),port((i+1)/12.f,.735f,.026f),shade);
    }
    const auto band=[&](float lo,float hi,int n){
        skin(g,finish,9,n,[&](float u,float v){return surface(first+3*step*u,lerp(lo,hi,v));});
    };
    band(0,inner,5);
    band(inner+3*row,1,4);
    for(bool forward:{false,true}) skin(g,finish,forward?22:7,18,[&](float u,float v){
        const float edge=first+(forward?3*step:0)+.094f*(v-.55f);
        return wing(forward?lerp(edge,bow,u):lerp(hinge,edge,u),v);
    });
}

V3 sweep(float t) {
    return bezier({quarter,.952f,.833f},{-.814f,.958f,.239f},{.037f,.912f,.259f},
                  side(axle-frontCut,.237f),t);
}

V3 door(float t,float v) {
    const V3 lip=sweep(t);
    const float x=lip.x;
    const V3 top=side(x,shoulder(x));
    const float z=lerp(lip.z,top.z,v);
    const float sink=.099f*std::sin(Pi*std::min(1.f,t*1.38f));
    const float crease=smooth(.28f,.15f,v)*smooth(.035f,.15f,v);
    V3 p=side(x,z);
    p.y+=((lip.y-side(x,lip.z).y)-sink)*(1-v)*(1-v)+.011f*crease*smooth(0,.22f,t)*smooth(1,.82f,t);
    return p;
}

void sides(Geo g,Mat finish) {
    well(g,finish,true);
    well(g,finish,false);
    const auto flank=[&](float a,float b,int n,Mat m){
        skin(g,m,n,9,[&](float u,float v){
            const float x=lerp(a,b,u);
            return side(x,lerp(bottom(x),shoulder(x),v));
        },true);
    };
    flank(stern,-axle-rearCut,18,carbon);
    flank(-axle+rearCut,quarter,6,carbon);
    flank(axle+frontCut,bow,14,finish);
    skin(g,finish,40,11,door,true);
    skin(g,carbon,40,7,[](float u,float v){
        const V3 lip=sweep(u);
        V3 p=side(lip.x,lerp(sill,lip.z,v));
        p.y+=(lip.y-side(lip.x,lip.z).y)*v*v;
        return p;
    },true);
    skin(g,shade,40,3,[](float u,float v){return lerp(sweep(u),door(u,0),v);},true);
    piping(g,enamel,38,.018f,[](float t){return sweep(t)+outward*.004f;});
    piping(g,nickel,38,.005f,[](float t){return sweep(t)+outward*.019f;});
    piping(g,seal,16,.0036f,[](float v){return door(.553f-.092f*v,v)+outward*.002f;});
    piping(g,seal,15,.0035f,[](float v){return door(.944f-.037f*v,v)+outward*.002f;});
    piping(g,seal,18,.0034f,[](float t){return door(lerp(.553f,.944f,t),.015f)+outward*.004f;});
    const V3 latch=door(.522f,.725f);
    g.ellipsoid(latch,{.103f,.013f,.034f},enamel,14,6);
    g.ellipsoid(latch+outward*.014f,{.109f,.019f,.016f},finish,14,6);
    g.beam(latch+V3{-.07f,.03f,0},latch+V3{.073f,.03f,0},.005f,.006f,alloy);
    skin(g,carbon,26,4,[](float u,float v){
        const float x=lerp(-axle+rearCut,axle-frontCut,u);
        V3 p=side(x,sill);
        p.y+=.052f*std::sin(Pi*v)*std::sin(Pi*u);
        p.z+=.063f*v;
        return p;
    },true);
    for(auto range:{V2{stern,-axle-rearCut},V2{-axle+rearCut,axle-frontCut},V2{axle+frontCut,bow}})
        skin(g,carbon,22,8,[&](float u,float v){
            const float x=lerp(range.x,range.y,u);
            return station(x,side(x,bottom(x)).y*v,bottom(x));
        },true);
    const auto upper=[&](float a,float b,int count){
        skin(g,finish,count,12,[&](float u,float v){return wing(lerp(a,b,u),v);});
    };
    upper(stern,quarter,30);
    upper(quarter,.695f,21);
    upper(.695f,hinge,6);
    louvers(g,finish);
}

void canopy(Geo g,Mat finish) {
    const auto strip=[&](auto sample,Mat m,int n,int k,float a,float b,float c,float d){
        skin(g,m,n,k,[&](float u,float v){return sample(lerp(a,b,u),lerp(c,d,v));},true);
    };
    constexpr Mat pane=glass(0x1a2c39,.42f);
    strip(screen,pane,14,20,.05f,.957f,0,.944f);
    strip(screen,enamel,2,20,0,.05f,0,.944f);
    strip(screen,seal,2,20,.957f,1,0,.944f);
    strip(screen,seal,16,1,0,1,.944f,.965f);
    strip(screen,finish,16,2,0,1,.965f,1);
    strip(window,pane,6,10,.036f,.24f,.044f,.919f);
    strip(window,enamel,1,10,.24f,.26f,.044f,.919f);
    strip(window,pane,16,10,.26f,.955f,.044f,.919f);
    strip(window,seal,21,2,.036f,.955f,0,.044f);
    strip(window,enamel,21,2,.036f,.955f,.919f,.95f);
    strip(window,finish,21,2,.036f,.955f,.95f,1);
    strip(window,enamel,2,12,0,.036f,0,1);
    strip(window,seal,1,12,.955f,.972f,0,1);
    strip(window,finish,2,12,.972f,1,0,1);
    skin(g,finish,13,12,roof);
    skin(g,finish,32,12,sail);
    piping(g,seal,18,.004f,[](float u){return screen(.045f,u*.942f);});
    piping(g,seal,14,.004f,[](float u){return screen(.958f,u*.955f);});
    piping(g,seal,17,.0035f,[](float v){return roof(.25f,v);});
    piping(g,enamel,20,.012f,[](float u){return window(u,.944f)+outward*.003f;});
    piping(g,enamel,16,.015f,[](float u){return quarterLight(u)+outward*.005f;});
    piping(g,nickel,16,.004f,[](float u){return quarterLight(u)+outward*.018f;});
    piping(g,enamel,9,.016f,[](float u){return wing(quarter,u)+outward*.004f;});
    piping(g,nickel,9,.004f,[](float u){return wing(quarter,u)+Up*.015f;});
    piping(g,seal,10,.0036f,[](float u){return wing(door(.461f,1).x,u);});
    piping(g,seal,10,.0036f,[](float u){return wing(door(.907f,1).x,u);});
    piping(g,seal,10,.0055f,[](float u){return screen(.065f+.016f*u,.31f+.57f*u)+Up*.004f;});
    g.beam(screen(.033f,.709f),screen(.074f,.498f)+Up*.006f,.013f,.009f,carbon);

    // Mirror shell has a convex leading face and a separate inset reflective surface.
    const V3 foot=wing(.546f,.52f);
    g.ellipsoid(foot,{.054f,.044f,.026f},carbon,12,6);
    g.beam(foot,{.496f,.917f,.895f},.043f,.032f,graphite);
    const auto cap=[](float t,float v){
        const float a=Tau*v, r=std::cos(t*1.54f);
        const float span=r*std::cos(a), high=r*std::sin(a);
        return V3{.378f+.167f*std::sin(t*1.54f)-.022f*span,
            .9795f+.112f*span,.918f+.02f*span+(.06f+.018f*high)*high};
    };
    skin(g,finish,7,12,[&](float u,float v){return cap(u,.5f*v);},true);
    skin(g,carbon,7,10,[&](float u,float v){return cap(u,.5f+.5f*v);},true);
    const V3 hub{.378f,.9795f,.918f};
    skin(g,enamel,24,1,[&](float u,float v){return lerp(cap(0,u),hub,.105f*v)-ahead*(.006f*v);},true);
    skin(g,glass(0x758592,.72f),24,3,[&](float u,float v){
        return lerp(cap(0,u),hub,.105f+.89f*v)-ahead*(.006f+.004f*v);
    },true);
}

void engineCover(Geo g,Mat finish) {
    constexpr float back=-1.874f, front=-.984f, rib=.144f, bank=.833f;
    const auto shell=[&](float x0,float x1,float y0,float y1,int n,int k){
        skin(g,finish,n,k,[&](float u,float v){return deck(lerp(x0,x1,u),lerp(y0,y1,v));});
    };
    shell(stern,back,0,1,11,14);
    shell(front,rail,0,1,12,14);
    shell(back,front,0,rib,16,3);
    shell(back,front,bank,1,16,4);
    const auto opening=[](float u,float v){
        return deck(lerp(back,front,u),lerp(rib,bank,v));
    };
    const auto tray=[&](float u,float v){
        const V3 p=opening(u,v);
        return V3{lerp(-1.812f,-1.038f,u),lerp(.094f,.366f,v),p.z-.132f};
    };
    for(float end:{0.f,1.f}) {
        skin(g,carbon,10,3,[&](float u,float v){return lerp(opening(end,u),tray(end,u),v);},end>0);
        skin(g,enamel,16,3,[&](float u,float v){return lerp(opening(u,end),tray(u,end),v);},end>0);
        piping(g,seal,14,.005f,[&](float u){return opening(u,end);});
    }
    skin(g,shade,16,7,tray);
    const auto plenum=[&](float u,float v){
        V3 p=opening(.12f+.769f*u,.19f+.6f*v);
        const float round=std::sin(Pi*u)*std::sin(Pi*v);
        p.z+=.061f*round-.082f;
        return p;
    };
    skin(g,graphite,16,9,plenum);
    for(int i=0;i<8;++i) {
        const float u=.12f+i*.106f;
        piping(g,nickel,5,.007f,[&](float v){return plenum(u,.14f+.72f*v);});
    }
    piping(g,carbon,12,.022f,[&](float u){return plenum(u,.51f)+Up*.009f;});
    piping(g,alloy,12,.005f,[&](float u){return plenum(u,.51f)+Up*.029f;});
    for(float u:{.09f,.924f}) {
        const V3 p=opening(u,.28f)-Up*.084f;
        g.tube(p,p+outward*.128f,.041f,carbon,10);
        g.tube(p+outward*.031f,p+outward*.047f,.044f,alloy,10);
    }
    // Dorsal fin blends into the center of the roof and dies at the retractable wing.
    const auto spine=[](float u,float v){
        const float x=lerp(-2.192f,rail,u);
        const float f=std::sin(Pi*u);
        V3 p=deck(x,(.024f+.05f*f)*v);
        p.z+=(.182f-.092f*u)*f*(1-v)*(1-v);
        return p;
    };
    skin(g,finish,32,5,spine);
    piping(g,seal,19,.0035f,[](float u){return deck(-.948f,u);});
    piping(g,seal,17,.003f,[](float u){return deck(lerp(-2.18f,-1.87f,u),.989f);});
    for(float x:{-2.207f,-1.893f}) {
        piping(g,seal,12,.0034f,[&](float u){return deck(x,u);});
        piping(g,seal,10,.0034f,[&](float u){return sail((x-stern)/(rail-stern),u);});
    }
    piping(g,seal,12,.0034f,[](float u){return sail((lerp(-2.207f,-1.893f,u)-stern)/(rail-stern),1);});
}

float brow(float y) {
    return y<.208f?bonnet(bow,y/.208f).z:wing(bow,(y-.208f)/.744f).z;
}

V3 nose(float y,float z,float depth=0) {
    const float bulge=.022f*smooth(.15f,.409f,z)*smooth(brow(y),.429f,z)*smooth(.952f,.8f,y);
    return station(bow,y,z)+ahead*(bulge+depth);
}

void horseshoe(Geo g,Mat finish) {
    // Follow the flattened foot, reverse taper and domed top of the center grille.
    const auto loop=[](float t,float scale,float depth){
        const float y=section(t,{{0,0},{.15f,.135f},{.184f,.161f},{.33f,.195f},{.52f,.202f},
            {.66f,.184f},{.79f,.138f},{.894f,.081f},{1,0}});
        const float z=section(t,{{0,.159f},{.15f,.159f},{.184f,.172f},{.33f,.282f},{.52f,.417f},
            {.66f,.488f},{.79f,.541f},{.894f,.568f},{1,.577f}});
        return nose(y*scale,.365f+(z-.365f)*scale,depth);
    };
    const auto rim=[](float u){
        const float y=u<.25f?u*.992f:u<.75f?.248f:(1-u)*.992f;
        return nose(y,lerp(.15f,brow(y),sat((u-.25f)*2)));
    };
    skin(g,finish,40,4,[&](float u,float v){return lerp(loop(u,1.025f,.003f),rim(u),v);},true);
    skin(g,alloy,40,3,[&](float u,float v){return loop(u,1.025f-.038f*v,.003f+.017f*std::sin(v*Pi*.61f));});
    skin(g,enamel,40,2,[&](float u,float v){return loop(u,.987f-.104f*v,lerp(.019f,-.048f,v));});
    const V3 center=nose(0,.362f,-.074f);
    for(int i=0;i<40;++i) g.tri(center,loop(i/40.f,.883f,-.048f),loop((i+1)/40.f,.883f,-.048f),shade);
    for(int i=0;i<9;++i) {
        const float y=.008f+.019f*i;
        const float top=.55f-.128f*std::pow(y/.175f,2.5f);
        g.beam(nose(y,.187f+.074f*smooth(.13f,.166f,y),-.041f),nose(y,top,-.041f),.004f,.005f,carbon);
    }
    for(int i=0;i<13;++i) {
        const float z=.208f+.026f*i;
        const float w=.174f-.043f*smooth(.328f,.188f,z)-.092f*smooth(.421f,.54f,z);
        g.beam(nose(0,z,-.041f),nose(w,z,-.041f),.004f,.004f,carbon);
    }
}

void radiator(Geo g,Mat finish) {
    const auto inlet=[](float t,float scale,float depth){
        const float y=section(t,{{0,.355f},{.25f,.793f},{.32f,.859f},{.46f,.805f},{.5f,.756f},
            {.7f,.422f},{.75f,.375f},{.94f,.334f},{1,.355f}});
        const float z=section(t,{{0,.172f},{.25f,.179f},{.32f,.239f},{.46f,.419f},{.5f,.461f},
            {.7f,.446f},{.75f,.422f},{.94f,.204f},{1,.172f}});
        return nose(.59f+(y-.59f)*scale,.314f+(z-.314f)*scale,depth);
    };
    const auto rim=[](float t){
        const float y=lerp(.248f,.952f,sat(t*4)-sat(t*4-2));
        return nose(y,lerp(.15f,.51f,sat(t*4-1)-sat(t*4-3)));
    };
    skin(g,finish,36,5,[&](float u,float v){
        V3 p=lerp(inlet(u,1,0),rim(u),v);
        p.x+=.018f*std::sin(Pi*v);
        return p;
    },true);
    skin(g,carbon,36,3,[&](float u,float v){return inlet(u,1-.137f*v,-.093f*v);});
    const V3 mid=nose(.59f,.31f,-.154f);
    for(int i=0;i<36;++i) g.tri(mid,inlet(i/36.f,.863f,-.093f),inlet((i+1)/36.f,.863f,-.093f),shade);
    for(int i=0;i<8;++i) {
        const float z=.216f+i*.027f, w=.802f-.055f*smooth(.24f,.41f,z);
        piping(g,carbon,5,.003f,[&](float u){return nose(lerp(.397f,w,u),z,-.082f);});
    }
    const auto flick=[](float u,float v) {
        const float y=lerp(.938f,.889f,u)-.016f*std::sin(Pi*u);
        return nose(y-.026f*v,.444f-.235f*u+.021f*v,.031f+.023f*v);
    };
    skin(g,enamel,12,3,flick);
    piping(g,carbon,12,.006f,[&](float u){return flick(u,1);});

    // Thin carbon splitter with the center dipped under the horseshoe.
    const auto lip=[](float u,float v){
        const float y=.952f*u;
        return station(bow,y,.15f)+V3{.048f*v,.016f*u*v,-.017f*v+.012f*v*smooth(.69f,.952f,y)};
    };
    skin(g,carbon,32,3,lip,true);
    skin(g,graphite,32,1,[&](float u,float v){return lip(u,1)-Up*(.018f*v);},true);
    skin(g,carbon,32,1,[&](float u,float v){return lip(u,v)-Up*(.018f*v);});
    g.tri(lip(1,0),lip(1,1)-Up*.018f,lip(1,1),carbon);
}

void headlights(Geo g,Mat finish) {
    const auto lens=[](float u,float v,float step){
        const float y=.271f+.635f*u;
        const float lower=section(y,{{.271f,.54f},{.456f,.521f},{.548f,.524f},{.855f,.561f},{.906f,.58f}});
        const float upper=section(y,{{.271f,.548f},{.524f,.603f},{.851f,.658f},{.88f,.655f},{.906f,.598f}});
        return nose(y,lerp(lower,std::min(brow(y)-.008f,upper),v),step);
    };
    const auto cap=[](float y,float v){return nose(y,lerp(.51f,brow(y),v));};
    for(bool outside:{false,true}) {
        skin(g,finish,4,6,[&](float u,float v){return cap(outside?lerp(.906f,.952f,u):lerp(.248f,.271f,u),v);});
        skin(g,finish,28,3,[&](float u,float v){
            const V3 p=lens(u,outside?1.f:0.f,0);
            return lerp(p,cap(p.y,outside?1.f:0.f),v);
        },!outside);
        skin(g,carbon,28,2,[&](float u,float v){return lens(u,outside?1.f:0.f,-.038f*v);},outside);
        skin(g,enamel,5,1,[&](float u,float v){return lens(outside?1.f:0.f,u,-.038f*v);},!outside);
    }
    skin(g,glass(0x0b131e,.34f),28,4,[&](float u,float v){return lens(u,v,-.038f);});
    for(int i=0;i<4;++i) {
        // Each closed guide follows the sweep of the nose above a recessed lens.
        const float y=.558f+.091f*i, z=.569f+.144f*(y-.558f);
        const auto rim=[&](float u,float inset,float depth){
            const V2 a=dir(Tau*u);
            const float scale=1/std::pow(1-2*a.x*a.x*a.y*a.y,.25f);
            const float dy=(.039f-inset)*a.x*scale;
            return nose(y+dy,z+.144f*dy+(.03f-inset)*a.y*scale,depth);
        };
        skin(g,nickel,16,1,[&](float u,float v){return rim(u,.004f*v-.004f,lerp(-.035f,-.004f,v));});
        skin(g,ice,16,1,[&](float u,float v){return rim(u,.008f*v,-.004f);});
        skin(g,graphite,16,1,[&](float u,float v){return rim(u,.008f+.009f*v,-.004f-.024f*v);});
        g.ellipsoid(nose(y,z,-.019f),{.014f,.021f,.017f},glass(0x6091b0),10,5);
    }
    // Air exits around the front wheel arch, just below the fender crown.
    skin(g,enamel,28,2,[](float u,float v){
        const float a=lerp(.035f,Pi*.804f,u);
        const float r=.422f+.028f*std::sin(Pi*u)*v;
        const float x=axle-r*std::cos(a);
        const float z=std::min(shoulder(x)-.005f,.405f+.889f*r*std::sin(a));
        return side(x,z)+outward*.006f;
    },true);
}

V3 blade(float y,float height,float offset) {
    const float y2=y*y;
    return {-2.415f+.196f*y2*y2+offset,y,.65f+.012f*smooth(.68f,.89f,y)+height};
}

V3 trailingEdge(float y) {
    if(y<.491f) return deck(stern,y/.491f);
    if(y<.868f) return sail(0,(y-.491f)/.377f);
    return wing(stern,(y-.868f)/.084f);
}

void tail(Geo g,Mat finish) {
    const auto top=[](float u){
        const float y=.916f*u;
        const float z=.771f-.076f*smooth(.92f,1,u);
        return station(stern,y,z);
    };
    const auto foot=[](float u){
        const float y=.916f*u;
        return station(stern,y,.418f+.027f*smooth(.55f,.873f,y)+.026f*smooth(.95f,1,u));
    };
    const auto inset=[&](float u,float v){
        V3 p=lerp(foot(u),top(u),v);
        p.x+=.112f-.045f*smooth(.82f,1,u);
        return p;
    };
    skin(g,finish,36,4,[&](float u,float v){
        const V3 p=top(u);
        return lerp(p,trailingEdge(p.y),v)-ahead*(.034f*v*(1-v));
    },true);
    skin(g,shade,32,7,inset,true);
    skin(g,graphite,32,3,[&](float u,float v){return lerp(foot(u),inset(u,0),v);},true);
    skin(g,carbon,32,3,[&](float u,float v){return lerp(top(u),inset(u,1),v);});
    skin(g,carbon,10,3,[&](float u,float v){return lerp(lerp(foot(1),top(1),u),inset(1,u),v);},true);
    skin(g,carbon,4,8,[&](float u,float v){
        const float y=lerp(.916f,.952f,u);
        return lerp(station(stern,y,lerp(foot(1).z,.437f,u)),trailingEdge(y),v);
    },true);
    for(int i=0;i<18;++i) {
        const float u=.378f+.034f*i;
        g.beam(inset(u,.046f)-ahead*.009f,inset(u,.955f)-ahead*.009f,.006f,.008f,carbon);
    }
    for(int i=0;i<10;++i) {
        const float v=.067f+.094f*i;
        piping(g,carbon,8,.003f,[&](float u){return inset(.365f+.635f*u,v)-ahead*.011f;});
    }
    // The wing's apron descends into the central bridge just above the light.
    skin(g,finish,18,5,[&](float u,float v){
        const float y=.528f*u-.022f*u*v;
        return lerp(blade(y,.019f,.009f),top(y/.916f),v)-ahead*(.022f*v*(1-v));
    },true);
    skin(g,enamel,4,5,[&](float u,float v){
        return lerp(lerp(blade(.528f,.019f,.009f),top(.506f/.916f),v),inset(lerp(.528f,.506f,v)/.916f,.71f+.29f*v),u);
    });
    skin(g,enamel,27,3,[](float u,float v){
        return blade(.905f*u,lerp(-.025f,.022f,v),.005f+.026f*(2*v-1)*(2*v-1));
    },true);
    skin(g,Mat{0x650b15,.2f,.32f},26,2,[](float u,float v){
        return blade(.898f*u,lerp(-.017f,.017f,v),.0025f);
    },true);
    for(float sign:{-1.f,1.f})
        skin(g,carbon,25,1,[&](float u,float v){
            return lerp(blade(.905f*u,sign*.022f,.031f),inset(.988f*u,.653f+sign*.071f),v);
        },sign<0);
    g.beam({-2.33f,.238f,.617f},{-2.36f,.387f,.438f},.053f,.042f,graphite);
    g.beam({-2.354f,.238f,.617f},{-2.384f,.387f,.438f},.009f,.012f,nickel);
}

void outlets(Geo g) {
    // One vertical racetrack bezel surrounds two separate round titanium pipes.
    const auto surround=[](float u,float rad,float x){
        const float a=Tau*u;
        return V3{x,.522f+rad*std::cos(a),.272f+rad*std::sin(a)+.067f*clamp(std::sin(a)*10,-1,1)};
    };
    skin(g,carbon,32,2,[&](float u,float v){return surround(u,.095f-.007f*v,lerp(-2.25f,-2.362f,v));},true);
    skin(g,nickel,32,2,[&](float u,float v){return surround(u,.088f-.009f*v,-2.362f-.006f*std::sin(Pi*v));},true);
    for(int i=0;i<32;++i)
        g.tri({-2.348f,.522f,.272f},surround((i+1)/32.f,.079f,-2.362f),surround(i/32.f,.079f,-2.362f),shade);
    for(float z:{.205f,.339f}) {
        const V3 p{-2.371f,.522f,z};
        const auto pipe=[&](float u,float radius,float depth){
            return p+V3{depth,radius*std::cos(Tau*u),radius*std::sin(Tau*u)};
        };
        skin(g,nickel,20,1,[&](float u,float v){return pipe(u,.064f-.005f*v,.046f*v);});
        skin(g,alloy,20,2,[&](float u,float v){return pipe(u,.064f-.01f*v,-.004f*std::sin(Pi*v));},true);
        skin(g,graphite,20,1,[&](float u,float v){return pipe(u,.054f-.003f*v,.021f*v);},true);
        g.tube(p+ahead*.021f,p+ahead*.027f,.052f,shade,20);
    }
}

void diffuser(Geo g) {
    const auto lip=[](float u){
        const float y=.952f*u;
        const float z=.401f+.02f*smooth(.624f,.91f,y)+.018f*smooth(.902f,.952f,y);
        return station(stern,y,z)+ahead*(.068f*smooth(.39f,.48f,y)*smooth(.65f,.566f,y));
    };
    const auto floor=[](float u){
        const float y=.952f*u;
        return station(stern,y,bottom(stern));
    };
    const auto chute=[&](float u,float v){
        const V3 p=lerp(floor(u),lip(u),v);
        return p+ahead*(.107f*(1-v)*smooth(.8f,.36f,p.y)+.028f*std::sin(Pi*v));
    };
    skin(g,shade,32,6,chute,true);
    skin(g,carbon,32,2,[&](float u,float v){return lerp(floor(u),chute(u,0),v);},true);
    skin(g,carbon,32,3,[&](float u,float v){
        const float y=.952f*u;
        const float z=.418f+.027f*smooth(.55f,.873f,y)+.026f*smooth(.95f,1,y/.916f)-.034f*smooth(.916f,.952f,y);
        return lerp(lip(u),station(stern,y,z),v);
    },true);
    piping(g,nickel,32,.004f,[&](float u){return lip(u)-ahead*.004f;});
    for(float y:{.012f,.342f,.67f,.875f}) {
        const float t=y/.952f;
        const V3 a=lip(t), b=chute(t,0);
        const V3 toe{a.x+.025f,y,.153f+.031f*t};
        g.quad(a,toe,b+ahead*.256f,a+ahead*.19f,graphite);
        g.quad(a+ahead*.19f,b+ahead*.256f,toe,a,carbon);
        g.beam(a,toe,.014f,.012f,nickel);
    }
    outlets(g);
}

} // namespace

void chiron(Geo g,const Spec& s,Mesh* hood) {
    Mesh body,panel;
    Geo half{body};
    const Mat finish=lacquer(s.color);
    lid({panel},half,finish,hood!=nullptr);
    sides(half,finish);
    canopy(half,finish);
    engineCover(half,finish);
    horseshoe(half,finish);
    radiator(half,finish);
    headlights(half,finish);
    tail(half,finish);
    diffuser(half);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,panel);
    g.box(s.plate+ahead*.039f,{.044f,.426f,.175f},carbon);
    g.box(s.plate+V3{.019f,0,.088f},{.056f,.443f,.012f},graphite);
    g.tube(s.plate+V3{-.012f,0,.09f},s.plate+V3{-.018f,0,.09f},.009f,enamel,10);
}

void chironLamps(Geo g,Mat brake,bool reversing) {
    const Mat reverse=reversing?lit(0xfff6e8,6):Mat{0x4b4141,.18f,.37f};
    for(float sign:{-1.f,1.f}) {
        const auto guide=[&](float u,float v){
            V3 p=blade(.892f*u,(v-.5f)*.019f,0);
            p.y*=sign;
            return p;
        };
        skin(g,brake,24,1,guide,sign>0);
        g.beam({-2.337f,sign*.21f,.603f},{-2.337f,sign*.306f,.603f},.012f,.013f,reverse);
    }
}

} // namespace night

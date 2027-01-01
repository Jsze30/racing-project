#include "NSCoachwork.h"

namespace night {
namespace {

constexpr float nose=2.309f,tail=-2.411f,axle=1.4375f;
constexpr float hinge=.740f,latch=2.130f,deck=-1.817f;
constexpr float floorZ=.151f,frontCut=.377f,rearCut=.368f,spring=.409f,rise=.371f;
constexpr V3 along{1,0,0},out{0,1,0};
constexpr Mat seal=rubber(0x090b0e),liner=rubber(0x15171a);
constexpr Mat shadow{0x050609,.85f},graphite{0x191e22,.36f,.24f},piano{0x0b1015,.19f,.35f};
constexpr Mat satin=steel(0x606870,.36f),silver=steel(0xc6cdd1,.25f);
constexpr Mat ruby{0x56101a,.18f,.38f},running=lit(0xff1913,2.65f),ice=lit(0xe0f3ff,4.6f);

template<class Curve>
void trace(Geo g,Mat m,int n,float radius,Curve curve) {
    auto a=curve(0.f);
    for(int i=1;i<=n;++i) {
        const auto b=curve(float(i)/n);
        g.tube(a,b,radius,m,5,false);
        a=b;
    }
}

// The plan rounds off beyond the arches. The shut lines and lamp sockets use
// the same bend as the painted sheet, including the tucked lower bumpers.
V3 form(float x,float y,float z) {
    if(x>1.82f) {
        const float corner=.233f*y*y+.086f*smooth(.718f,.899f,y);
        const float inset=section(z,{{.17f,.092f},{.217f,.041f},{.376f,.006f},
            {.461f,0},{.545f,.012f},{.62f,.041f},{.74f,.072f}});
        x-=smooth(1.82f,nose,x)*(corner+inset);
    } else if(x< -1.82f) {
        const float corner=.194f*y*y+.075f*smooth(.728f,.903f,y);
        const float inset=section(z,{{.207f,.148f},{.326f,.058f},{.452f,0},
            {.536f,.009f},{.58f,.033f},{.76f,.048f},{.804f,.027f},
            {.9f,.033f},{.967f,.019f},{1.03f,.082f}});
        const float pocket=.046f*smooth(.548f,.607f,z)*smooth(.807f,.76f,z)*smooth(.38f,.212f,y);
        x+=smooth(-1.82f,tail,x)*(corner+inset+pocket);
    }
    return {x,y,z};
}

float width(float x) {
    return section(x,{{tail,.851f},{-2.172f,.899f},{-1.65f,.922f},{-axle,.925f},
        {-1.08f,.915f},{-.5f,.899f},{.37f,.895f},{.93f,.907f},{axle,.919f},
        {1.79f,.909f},{2.074f,.892f},{nose,.823f}});
}

float shoulder(float x) {
    return section(x,{{tail,.933f},{-2.09f,.954f},{-axle,.949f},{-1.04f,.928f},
        {-.32f,.894f},{.536f,.855f},{1.12f,.839f},{axle,.822f},
        {1.78f,.762f},{2.046f,.679f},{nose,.574f}});
}

float base(float x) {
    return floorZ+.065f*smooth(-1.812f,tail,x)+.029f*smooth(1.82f,nose,x);
}

V3 flank(float x,float h) {
    const float tuck=section(h,{{0,.075f},{.077f,.035f},{.146f,.03f},{.228f,.041f},
        {.42f,.023f},{.684f,.004f},{.875f,.008f},{.984f,0},{1,.002f}});
    const float door=smooth(-1.12f,-.81f,x)*smooth(1.11f,.82f,x);
    const float inset=lerp(.002f+.052f*std::pow(1-h,4.f),tuck,door);
    return form(x,width(x)-inset,lerp(base(x),shoulder(x),h));
}

// A single bow over both rows of seats, with the windshield and backlight
// swept in plan. The curved front edge is also the rear edge of the lid.
float crown(float x) {
    return section(x,{{tail,.981f},{-2.328f,1.008f},{-2.125f,.995f},{deck,1.023f},
        {-1.48f,1.139f},{-1.021f,1.314f},{-.656f,1.411f},{-.344f,1.44f},
        {-.085f,1.421f},{.137f,1.353f},{.468f,1.146f},{hinge,.913f},
        {1.046f,.87f},{1.49f,.806f},{1.87f,.734f},{latch,.65f},{nose,.592f}});
}

float rail(float x) {
    return section(x,{{tail,.49f},{deck,.544f},{-1.505f,.559f},{-.92f,.591f},
        {-.343f,.60f},{.073f,.611f},{.466f,.628f},{hinge,.637f},
        {1.386f,.594f},{1.926f,.529f},{latch,.464f},{nose,.438f}});
}

V3 top(float x,float v) {
    const float wind=smooth(-.07f,hinge,x)*smooth(1.442f,hinge,x);
    const float back=smooth(-.79f,deck,x)*smooth(-2.232f,deck,x);
    const float roofDrop=.024f+.028f*smooth(deck,-.912f,x)*smooth(hinge,.12f,x);
    const float rib=smooth(hinge,1.365f,x)*smooth(nose,2.115f,x);
    const float fold=smooth(.47f,.814f,v)-.73f*smooth(.814f,1,v);
    const float z=crown(x)-roofDrop*v*v+rib*(.024f*fold+.017f*v*v);
    return form(x+(.107f*wind-.078f*back)*(1-v*v),rail(x)*v,z);
}

V3 belt(float x) {
    return {x,section(x,{{deck,.739f},{-1.5f,.783f},{-1.14f,.803f},{-.3f,.819f},{.36f,.819f},{hinge,.793f}}),
        section(x,{{deck,.975f},{-1.538f,1.024f},{-1.36f,1.008f},{-.985f,.967f},
            {-.278f,.929f},{.414f,.907f},{hinge,.882f}})};
}

V3 side(float x,float v) {
    const V3 a=belt(x),b=top(x,1);
    const float bulge=.092f*smooth(deck,-1.f,x)*smooth(hinge,.085f,x);
    return lerp(a,b,v)+out*(bulge*v*(1-v));
}

// Blend the two ends of the greenhouse into the wings, with a distinct
// horizontal break in the reflections from front marker to tail lamp.
V3 ridge(float x) {
    if(x>=deck && x<=hinge) return belt(x);
    const float end=x<deck?deck:hinge;
    const float t=x<deck?smooth(-2.097f,deck,x):smooth(1.15f,hinge,x);
    return top(x,1)+(belt(end)-top(end,1))*t;
}

V3 wing(float x,float v) {
    const V3 a=ridge(x);
    const float b=shoulder(x);
    const float bulge=section(x,{{tail,.016f},{-1.57f,.051f},{-.644f,.019f},
        {.483f,.016f},{1.38f,.055f},{1.955f,.035f},{nose,.014f}});
    const float z=section(v,{{0,a.z},{.28f,lerp(a.z,b,.134f)+bulge*.44f},
        {.621f,lerp(a.z,b,.46f)+bulge},{.881f,b+.025f},{1,b}});
    return form(x,lerp(a.y,width(x)-.002f,v),z);
}

void shell(Geo g,Mat paint) {
    // The inner returns of the pillars continue into the deck and cowl.
    for(auto [a,b]:{V2{-2.097f,deck},V2{hinge,1.15f}}) {
        skin(g,paint,9,6,[&](float u,float v){
            const float x=lerp(a,b,u);
            const V3 p=lerp(top(x,1),ridge(x),v);
            return form(x,p.y,p.z);
        });
    }
    skin(g,paint,19,12,[](float u,float v){return top(lerp(tail,deck,u),v);});
    skin(g,paint,7,12,[](float u,float v){return top(lerp(latch,nose,u),v);});

    const auto strip=[&](float a,float b,int n){
        const auto xAt=[&](float u){return lerp(a,b,u);};
        skin(g,paint,n,10,[&](float u,float v){return wing(xAt(u),v);});
        skin(g,paint,n,16,[&](float u,float v){return flank(xAt(u),v);},true);
        skin(g,graphite,n,a==tail || b==nose?14:1,[&](float u,float v){
            const float x=xAt(u);
            return form(x,flank(x,0).y*v,base(x));
        },true);
    };
    strip(tail,-axle-rearCut,17);
    strip(-axle+rearCut,axle-frontCut,38);
    strip(axle+frontCut,nose,16);
    for(bool front:{false,true}) {
        const float center=front?axle:-axle,cut=front?frontCut:rearCut;
        const float inner=front?.453f:.613f;
        const auto xAt=[&](float u){return center-cut*std::cos(Pi*u);};
        const auto lip=[](float x,float z,float v){
            const float h=(z-base(x))/(shoulder(x)-base(x));
            return flank(x,h)+out*(.003f*(1-v)+.004f*std::sin(Pi*v));
        };
        const auto arch=[&](float u,float v){
            return lip(xAt(u)-.024f*v*std::cos(Pi*u),spring+(rise+.024f*v)*std::sin(Pi*u),v);
        };
        skin(g,paint,32,10,[&](float u,float v){return wing(xAt(u),v);});
        skin(g,paint,32,6,[&](float u,float v){
            const float x=xAt(u);
            const float z=spring+rise*std::sin(Pi*u);
            return flank(x,lerp((z-floorZ)/(shoulder(x)-floorZ),1.f,v));
        },true);
        // A short painted roll catches the sun above the dark wheelhouse.
        skin(g,paint,32,3,arch,true);
        // The steering envelope narrows towards the crown. Tuck that inner
        // edge under the storage compartment when the lid comes away.
        const auto inside=[&](V3 p,float t){
            p.y=lerp(p.y,inner,t);
            if(front) p.z-=.38f*std::max(0.f,p.z-spring)*smooth(.605f,inner,p.y);
            return p;
        };
        skin(g,liner,32,front?8:1,[&](float u,float v){return inside(arch(u,0),v);});
        const V3 hub{center,inner,spring};
        for(int i=0;i<32;++i)
            g.tri(hub,inside(arch(i/32.f,0),1),inside(arch((i+1)/32.f,0),1),liner);
        g.quad({center-cut,inner,floorZ},{center-cut,inner,spring},
            {center+cut,inner,spring},{center+cut,inner,floorZ},liner);
        for(float d:{-1.f,1.f}) {
            const float x=center+d*cut;
            const auto edge=[&](float u,float v){
                const float at=x+d*.024f*v;
                return lip(at,lerp(base(at),spring,u),v);
            };
            skin(g,paint,7,3,edge,d<0);
            skin(g,liner,7,1,[&](float u,float v){return inside(edge(u,0),v);},d>0);
        }
        skin(g,graphite,1,1,[&](float u,float v){
            return V3{center+cut*(2*u-1),inner*v,floorZ};
        },true);
    }
}

void glazing(Geo g,Mat paint) {
    // Keep the roof as two separate panes. The dark crossbar is visible
    // through the side glass and falls on the B pillars.
    const auto panel=[&](float a,float b,int n,Mat m) {
        skin(g,m,n,14,[&](float u,float v){return top(lerp(a,b,u),.957f*v);});
        skin(g,piano,n,1,[&](float u,float v){return top(lerp(a,b,u),.957f+.043f*v);});
    };
    panel(deck,-1.756f,2,piano);
    // Splice the heater into the lower backlight so it stays flush with the glass.
    float start=-1.756f;
    for(int i=0;i<7;++i) {
        const float wire=-1.56f+.083f*i;
        panel(start,wire,i?2:4,clear(125));
        panel(wire,wire+.0024f,1,glass(0x504744,.25f));
        start=wire+.0024f;
    }
    panel(start,-.495f,11,clear(125));
    panel(-.495f,-.435f,2,piano);
    panel(-.435f,.055f,11,clear(171));
    panel(.055f,.097f,2,piano);
    panel(.097f,.696f,16,clear(78));
    panel(.696f,hinge,2,piano);
    for(float x:{-.462f,.076f}) {
        skin(g,seal,12,1,[&](float u,float v){
            return top(x,u)-Up*.022f+along*((v-.5f)*.04f);
        });
    }
    trace(g,seal,28,.004f,[](float u){return top(lerp(deck,hinge,u),1);});
    trace(g,seal,14,.005f,[](float v){return top(deck,v);});
    // A black frit surrounds the forward cameras under the roof header.
    skin(g,piano,5,4,[](float u,float v){
        return top(.097f+.093f*u,(.178f-.107f*u)*v)-Up*.004f;
    });
    const V3 eye=top(.151f,.057f)-Up*.003f;
    g.tube(eye,eye+V3{.003f,0,.005f},.012f,glass(0x283744),10);

    const auto roofline=[](float x){
        return section(x,{{-1.492f,.225f},{-1.388f,.481f},{-1.112f,.721f},
            {-.707f,.836f},{-.312f,.864f},{.077f,.849f},{.38f,.737f},{.619f,.351f}});
    };
    const auto sill=[](float x){
        return .038f+.112f*smooth(-1.17f,-1.492f,x)+.142f*smooth(.34f,.619f,x);
    };
    const auto window=[&](float x,float t){return side(x,lerp(sill(x),roofline(x),t));};
    skin(g,paint,9,9,[](float u,float v){return side(lerp(deck,-1.492f,u),v);},true);
    skin(g,paint,5,9,[](float u,float v){return side(lerp(.619f,hinge,u),v);},true);
    const auto bay=[&](float a,float b,int n,Mat material){
        const auto xAt=[&](float u){return lerp(a,b,u);};
        const bool pane=material.surface==Surface::Pane;
        const V3 inset=out*(pane?.008f:0.f);
        skin(g,material,n,9,[&](float u,float v){return window(xAt(u),v)-inset;},true);
        skin(g,piano,n,1,[&](float u,float v){return side(xAt(u),sill(xAt(u))*v);},true);
        skin(g,paint,n,4,[&](float u,float v){return side(xAt(u),lerp(roofline(xAt(u)),1.f,v));},true);
        for(float k:{0.f,1.f}) {
            if(pane) {
                skin(g,seal,n,1,[&](float u,float v){return window(xAt(u),k)-inset*v;},k==0);
                skin(g,seal,9,1,[&](float u,float v){return window(xAt(k),u)-inset*v;},k>0);
            }
            trace(g,seal,n,.007f,[&](float u){return window(xAt(u),k)+out*.002f;});
        }
    };
    bay(-1.492f,-1.209f,8,clear(117));
    bay(-1.209f,-1.169f,2,piano);
    bay(-1.169f,-.531f,10,clear(99));
    bay(-.531f,-.407f,3,piano);
    bay(-.407f,.503f,16,clear(87));
    bay(.503f,.619f,5,piano);
    for(float x:{-1.492f,-1.189f,-.465f,.619f})
        trace(g,seal,9,.005f,[&](float v){return window(x,v)+out*.003f;});
    trace(g,seal,6,.003f,[&](float v){return side(-1.189f,lerp(roofline(-1.189f),1.f,v));});
    const V3 camera=window(-.438f,.757f);
    g.tube(camera,camera+out*.004f,.017f,seal,12);
    g.tube(camera+out*.004f,camera+out*.007f,.011f,glass(0x304557),10);
}

void wipers(Geo g) {
    for(float sign:{-1.f,1.f}) {
        const auto screen=[&](float x,float t){
            V3 p=top(x,std::abs(t));
            p.y*=t<0?-sign:sign;
            return p+Up*.008f;
        };
        const auto blade=[&](float u){
            return sign<0?screen(.697f-.016f*u,lerp(.034f,.922f,u))
                         :screen(.658f-.018f*u,lerp(-.197f,.751f,u));
        };
        const V3 pivot=screen(.719f,.729f),joint=blade(.493f)+Up*.01f;
        const V3 elbow=screen(.691f,.612f)+Up*.009f;
        trace(g,seal,12,.006f,blade);
        g.tube(pivot-Up*.014f,pivot+Up*.007f,.014f,graphite,8);
        g.beam(pivot,elbow,.019f,.013f,graphite);
        g.beam(elbow,joint,.012f,.009f,graphite);
        g.beam(blade(.446f)+Up*.008f,blade(.54f)+Up*.008f,.017f,.012f,piano);
    }
}

void doors(Geo g) {
    // The rear door curves over the wheel opening to meet the quarter light.
    for(int i=0;i<3;++i) {
        const auto seam=[&](float t){
            if(i==0) return section(t,{{0,-.908f},{.12f,-.968f},{.44f,-1.006f},
                                      {.684f,-1.054f},{.874f,-1.148f},{1,-1.189f}});
            if(i==1) return -.465f+.051f*smooth(1,.21f,t);
            return section(t,{{0,.789f},{.077f,.844f},{.46f,.858f},{.783f,.789f},{1,.676f}});
        };
        trace(g,seal,17,.0034f,[&](float u){return flank(seam(u),.145f+.855f*u)+out*.001f;});
        trace(g,seal,10,.0034f,[&](float u){return wing(seam(1),u)+Up*.001f;});
    }
    trace(g,seal,25,.0036f,[](float u){return flank(lerp(-.908f,.789f,u),.145f)+out*.001f;});
    trace(g,graphite,28,.009f,[](float u){return flank(lerp(-axle+rearCut,axle-frontCut,u),.034f);});
    for(float x:{-1.073f,-.352f}) {
        const auto handle=[&](float u,float v,float pad) {
            const float h=section(u,{{0,.004f},{.062f,.024f},{.238f,.023f},{.36f,.013f},{.96f,.012f},{1,.002f}});
            return flank(x+.177f*u,.895f+(v-.5f)*(h+pad)*2)+out*(.006f-.3f*pad);
        };
        skin(g,seal,13,2,[&](float u,float v){return handle(u,v,.008f);},true);
        skin(g,piano,13,2,[&](float u,float v){return handle(u,v,0);},true);
        trace(g,satin,6,.0016f,[&](float u){return handle(.076f+.838f*u,.92f,0);});
    }
    // Swept repeater housing and rear-facing side camera.
    const V3 p=flank(.978f,.766f);
    g.tri(p+V3{-.092f,.003f,.026f},p+V3{.059f,.006f,.029f},p+V3{-.026f,.019f,-.032f},piano);
    g.beam(p+V3{-.068f,.009f,.02f},p+V3{.038f,.011f,.02f},.008f,.007f,satin);
    g.cone(p+V3{.011f,.008f,0},p+V3{-.036f,.021f,0},.021f,.013f,piano,10);
    g.tube(p+V3{-.036f,.021f,0},p+V3{-.04f,.022f,0},.009f,glass(),10);
}

void mirror(Geo g,Mat paint) {
    g.beam(side(.554f,.233f),{.502f,.899f,.952f},.068f,.037f,piano);
    g.beam({.502f,.899f,.952f},{.456f,.943f,.988f},.043f,.045f,graphite);
    constexpr V3 center{.391f,.955f,1.017f};
    const auto cover=[center](float u,float v){
        const float r=std::sqrt(1-.989f*u*u);
        const float y=r*std::cos(Tau*v),z=r*std::sin(Tau*v);
        return center+V3{.139f*u-.029f*y,.098f*y,.056f*z+.014f*y};
    };
    for(int i=0;i<2;++i)
        skin(g,i?piano:paint,10,12,[&](float u,float v){return cover(u,(v+i)*.5f);},true);
    for(int i=0;i<24;++i) {
        const float a=i/24.f,b=(i+1)/24.f;
        const V3 p=lerp(center,cover(0,a),.89f)+along*.005f;
        const V3 q=lerp(center,cover(0,b),.89f)+along*.005f;
        g.quad(cover(0,a),p,q,cover(0,b),piano);
        g.tri(center+along*.003f,q,p,glass(0x9db4c2,.82f));
        g.tri(center+along*.14f,cover(1,a),cover(1,b),paint);
    }
    trace(g,seal,24,.0065f,[&](float v){return cover(0,v);});
    trace(g,piano,11,.003f,[&](float u){return cover(u,0);});
}

V3 hood(float u,float v) {return top(lerp(hinge,latch,u),v);}

void lid(Geo g,Mat paint) {
    const auto lower=[](float u,float v){return hood(u,v)-Up*(.018f+.012f*std::sin(Pi*u)*(1-v*v));};
    skin(g,paint,27,16,hood);
    skin(g,graphite,16,8,lower,true);
    skin(g,seal,27,1,[&](float u,float v){return lerp(hood(u,1),lower(u,1),v);});
    trace(g,seal,27,.0036f,[](float u){return hood(u,1);});
    for(float k:{0.f,1.f}) {
        skin(g,seal,16,1,[&](float u,float v){return lerp(hood(k,u),lower(k,u),v);},k>0);
        trace(g,seal,16,.0035f,[&](float u){return hood(k,u);});
        trace(g,liner,11,.009f,[&](float u){return lower(.096f+.81f*u,lerp(.134f+.686f*k,.465f,u));});
    }
    // Raised split crest on the leading edge.
    trace(g,silver,6,.004f,[](float u){return hood(.916f+.007f*u*u,.077f*u)+Up*.005f;});
    g.tri(hood(.926f,0)+Up*.005f,hood(.97f,0)+Up*.005f,hood(.929f,.071f)+Up*.005f,silver);
}

void frontStorage(Geo g) {
    const auto rim=[](float u,float v){return hood(u,v)-Up*.023f;};
    const auto tub=[](float u,float v,float t){
        const float x=lerp(1.205f+.061f*t,1.997f-.079f*t,u);
        return V3{x,v*(.394f-.064f*t-.04f*std::pow(2*u-1,4.f)),lerp(.633f-.065f*u,.321f,t)};
    };
    for(float k:{0.f,1.f}) {
        skin(g,seal,16,1,[&](float u,float v){return rim(k,u)+Up*(.023f*v);},k>0);
        skin(g,graphite,16,4,[&](float u,float v){return lerp(rim(k,u),tub(k,u,0),v);},k==0);
        skin(g,liner,10,2,[&](float u,float v){return tub(k,u,v);},k==0);
        trace(g,seal,16,.011f,[&](float u){return rim(k,u);});
        trace(g,seal,10,.009f,[&](float u){return tub(k,u,0);});
    }
    skin(g,seal,27,1,[&](float u,float v){return rim(u,1)+Up*(.023f*v);});
    skin(g,graphite,27,6,[&](float u,float v){return lerp(rim(u,1),tub(u,1,0),v);},true);
    skin(g,liner,16,3,[&](float u,float v){return tub(u,1,v);},true);
    skin(g,liner,16,5,[&](float u,float v){return tub(u,v,1);});
    trace(g,seal,27,.011f,[&](float u){return rim(u,1);});
    trace(g,seal,16,.009f,[&](float u){return tub(u,1,0);});
    for(int i=0;i<5;++i) {
        const float y=.036f+.054f*i;
        g.beam({1.322f,y,.323f},{1.876f,y,.323f},.018f,.009f,graphite);
    }
    g.tube({.95f,.522f,.755f},{1.447f,.484f,.745f},.012f,satin,8);
    g.tube({.95f,.522f,.755f},{1.213f,.502f,.750f},.018f,graphite,8);
    g.tube({2.056f,.026f,.583f},{2.056f,.026f,.62f},.008f,satin,8);
}

// Across the bumpers, v=1 follows the entire top edge of the shell. The
// central mouth gets separate inner walls and a core behind the shutters.
V3 fascia(float x,float u,float v) {
    const float span=width(x)-.002f;
    const float split=rail(x)/span;
    const V3 rim=u<split?top(x,u/split):wing(x,(u-split)/(1-split));
    return form(x,u*flank(x,v).y,lerp(base(x),rim.z,v));
}

void bumperJoint(Geo g,bool front) {
    const float height=front?.529f:.608f,cut=front?frontCut:rearCut;
    const float end=front?nose:tail;
    const float edge=axle+cut*std::sqrt(1-std::pow((height-spring)/rise,2.f));
    trace(g,seal,14,.0032f,[&](float u){
        const float x=lerp(end,front?edge:-edge,u);
        const float z=lerp(front?shoulder(nose):.57f,height,u);
        const float roll=smooth(.897f,1,u);
        return flank(x,(z-base(x))/(shoulder(x)-base(x)))+out*(.002f+.003f*roll);
    });
}

void front(Geo g,Mat paint) {
    constexpr float low=.102f,high=.438f;
    const auto opening=[](float h) {
        return section(h,{{0,.653f},{low,.69f},{.18f,.687f},{.371f,.631f},{high,.586f},{1,.573f}});
    };
    const auto center=[&](float u,float h){return fascia(nose,u*opening(h),h);};
    const auto corner=[&](float u,float h){return fascia(nose,lerp(opening(h),1.f,u),h);};
    skin(g,graphite,16,3,[&](float u,float v){return center(u,low*v);});
    skin(g,paint,16,12,[&](float u,float v){return center(u,lerp(high,1.f,v));});
    skin(g,graphite,13,3,[&](float u,float v){return corner(u,low*v);});
    skin(g,paint,13,19,[&](float u,float v){return corner(u,lerp(low,1.f,v));});
    const auto duct=[&](float u,float v,float t){
        const V3 p=center(u,lerp(low,high,v));
        return lerp(p,V3{2.101f,.465f*u,.242f+.097f*v},t);
    };
    for(float k:{0.f,1.f}) {
        skin(g,graphite,16,3,[&](float u,float v){return duct(u,k,v);},k>0);
        trace(g,seal,16,.006f,[&](float u){return duct(u,k,0);});
    }
    skin(g,piano,9,3,[&](float u,float v){return duct(1,u,v);});
    skin(g,shadow,1,1,[&](float u,float v){return duct(u,v,1);});
    for(int j=0;j<4;++j) {
        const float h=.104f+.235f*j;
        skin(g,graphite,14,1,[&](float u,float v){return duct(u,h+.079f*v,.226f+.11f*v);});
    }
    for(int i=0;i<10;++i) {
        const float u=.048f+.097f*i;
        skin(g,liner,1,6,[&](float a,float b){return duct(u+.011f*a,b,.39f);});
    }
    // Roll the outer lip back into the painted cheek at each end.
    trace(g,piano,13,.006f,[&](float u){return corner(u,low);});
    trace(g,seal,12,.003f,[](float u){return wing(lerp(latch,nose,u),.977f+.023f*u);});
    const auto slot=[&](float u,float v){
        const float w=.034f*std::sin(Pi*(.12f+.85f*v));
        return corner(.873f+.059f*v+w*(2*u-1),.149f+.412f*v)+along*.005f;
    };
    skin(g,shadow,3,10,slot);
    trace(g,graphite,10,.004f,[&](float v){return slot(0,v);});
    bumperJoint(g,true);
}

void headlamp(Geo g,V3 optic) {
    // A pointed outer corner rises toward the arch. The upper guide and
    // the projector below it share the fender's double curvature.
    const auto lamp=[](float u,float v,float lift){
        const float x=lerp(1.82f,2.296f,u);
        const float inner=section(u,{{0,.801f},{.312f,.576f},{.683f,.263f},{.886f,.025f},{1,.112f}});
        const float outer=section(u,{{0,.84f},{.363f,.989f},{.679f,.914f},{.856f,.673f},{1,.142f}});
        return wing(x,lerp(inner,outer,v))+V3{.75f,.23f,1}*lift;
    };
    skin(g,glass(0x111a24,.34f),25,8,[&](float u,float v){return lamp(u,v,.009f);});
    for(float k:{0.f,1.f}) {
        skin(g,graphite,25,1,[&](float u,float v){return lamp(u,k,.009f*v);},k==1);
        skin(g,seal,8,1,[&](float u,float v){return lamp(k,u,.009f*v);},k==0);
        trace(g,seal,25,.0036f,[&](float u){return lamp(u,k,.009f);});
    }
    skin(g,ice,25,2,[&](float u,float v){return lamp(.032f+.941f*u,.071f+.122f*v,.015f);});
    skin(g,satin,21,1,[&](float u,float v){return lamp(.117f+.77f*u,.218f+.052f*v,.014f);});
    skin(g,lit(0xff8d22,1),9,2,[&](float u,float v){return lamp(.057f+.29f*u,.74f+.148f*v,.014f);});
    for(int i=0;i<5;++i) {
        const float p=.312f+.058f*i;
        skin(g,satin,2,4,[&](float u,float v){return lamp(p+.023f*u+.045f*v,.303f+.485f*v,.015f);});
    }
    const V3 axis=unit(V3{1,.225f,.626f});
    g.cone(optic-axis*.062f,optic,.052f,.041f,piano,18,false);
    g.torus(optic,axis,.037f,.0032f,silver,18,5);
    g.cone(optic,optic-axis*.01f,.035f,.026f,satin,18,false);
    g.cone(optic-axis*.01f,optic+axis*.003f,.026f,.022f,glass(0x66899c),16,false);
    g.cone(optic+axis*.003f,optic+axis*.008f,.021f,.017f,ice,16);
}

void rear(Geo g,Mat paint) {
    const auto valance=[](float u){
        return section(u,{{0,.187f},{.58f,.199f},{.78f,.26f},{.927f,.202f},{1,.115f}});
    };
    skin(g,graphite,30,6,[&](float u,float v){return fascia(tail,u,valance(u)*v);},true);
    skin(g,paint,30,31,[&](float u,float v){return fascia(tail,u,lerp(valance(u),1.f,v));},true);
    trace(g,piano,30,.007f,[&](float u){return fascia(tail,u,valance(u));});
    for(float y:{.115f,.289f,.464f}) {
        const V3 p=form(tail,y,.258f);
        g.beam(p-along*.012f,p+V3{.268f,0,-.079f},.016f,.054f,graphite);
    }
    // Slim reflectors just above the dark lower valance.
    const auto lens=[](float u,float v,float lift){
        return form(tail,.542f+.241f*u,.406f+.039f*u+.027f*v)-along*lift;
    };
    skin(g,seal,12,2,[&](float u,float v){return lens(u,v,.008f);},true);
    skin(g,ruby,12,2,[&](float u,float v){return lens(.034f+.932f*u,.168f+.65f*v,.012f);},true);
    trace(g,lit(0xcb1715,.49f),11,.004f,[&](float u){return lens(.079f+.829f*u,.55f,.016f);});
    // Shallow upturned trunk lip and the shut line down to the bumper.
    trace(g,seal,13,.0033f,[](float u){return wing(lerp(tail,deck,u),.225f)+Up*.002f;});
    trace(g,seal,4,.0033f,[](float u){return wing(deck,.225f*u)+Up*.001f;});
    trace(g,seal,15,.0036f,[](float u){return form(tail,.57f*u,.56f+.028f*std::pow(u,6.f))-along*.002f;});
    trace(g,seal,16,.0036f,[](float u){
        return form(tail,.57f+.024f*std::sin(Pi*u),lerp(.588f,.973f,u))-along*.002f;
    });
    bumperJoint(g,false);
}

V3 tailLens(float u,float v,float depth) {
    const float y=lerp(.325f,.844f,u);
    const float lo=section(u,{{0,.861f},{.226f,.828f},{.508f,.763f},{.76f,.751f},{.952f,.801f},{1,.812f}});
    const float hi=section(u,{{0,.879f},{.283f,.919f},{.586f,.926f},{.892f,.917f},{1,.907f}});
    return form(tail,y,lerp(lo,hi,v))-along*depth;
}

// The top light pipe reaches further inboard than the return. Both turn
// down with a rounded corner at the outside of the lamp.
V3 hook(float t,float v,float depth) {
    const float u=section(t,{{0,.015f},{.49f,.759f},{.588f,.905f},{.663f,.865f},{.762f,.746f},{1,.357f}});
    const float h=section(t,{{0,.55f},{.348f,.821f},{.49f,.836f},{.588f,.638f},
        {.663f,.316f},{.762f,.155f},{.883f,.139f},{1,.241f}});
    const float turn=smooth(.491f,.713f,t)*Pi;
    const float span=lerp(.239f,.061f,smooth(.015f,.42f,u));
    const float w=(v*2-1)*smooth(-.06f,.122f,t)*smooth(1.058f,.928f,t);
    return tailLens(u+.026f*w*std::sin(turn),h+span*w*std::cos(turn),depth);
}

V3 highStop(float u,float v) {
    return top(-1.646f+.043f*v,.363f*u)+V3{-.002f,0,.003f};
}

// The left quarter lamp doubles as the charge door. Its rear edge folds
// round the corner to the same black surround as the trunk lamp.
V3 wrap(float u,float v) {
    const float x=lerp(tail,-1.964f,u);
    const float low=lerp(.812f,.888f,u),high=.907f+.009f*std::sin(Pi*u);
    return flank(x,(lerp(low,high,v)-base(x))/(shoulder(x)-base(x)))+out*.005f;
}

void chargeDoor(Geo g) {
    const auto edge=[](float u,float v){
        V3 p=wrap(u,v);
        p.y=-p.y-.002f;
        return p;
    };
    for(float k:{0.f,1.f}) {
        trace(g,seal,14,.0035f,[&](float u){return edge(u,k);});
        trace(g,seal,4,.0035f,[&](float v){return edge(k,v);});
    }
}

V3 stopCell(int i,float u,float v,float depth) {
    return tailLens(.526f+.048f*i+.042f*u,.424f+.244f*v,depth);
}

void tailLamps(Geo g) {
    skin(g,piano,28,9,[](float u,float v){return tailLens(u,v,.012f);},true);
    for(float k:{0.f,1.f}) {
        skin(g,graphite,28,1,[&](float u,float v){return tailLens(u,k,.012f*v);},k==0);
        skin(g,graphite,6,1,[&](float u,float v){return tailLens(k,u,.012f*v);},k>0);
    }
    skin(g,ruby,27,7,[](float u,float v){return tailLens(.025f+.951f*u,.048f+.905f*v,.016f);},true);
    skin(g,seal,38,2,[](float u,float v){return hook(u,-.29f+1.58f*v,.019f);},true);
    skin(g,running,38,2,[](float u,float v){return hook(u,v,.023f);},true);
    skin(g,glass(0x6f777e),9,2,[](float u,float v){return tailLens(.269f+.241f*u,.344f+.152f*v,.02f);},true);
    skin(g,piano,2,10,[](float u,float v){return highStop(v,u);});
    skin(g,piano,1,6,[](float u,float v){return lerp(tailLens(1,v,.012f),wrap(0,v),u);},true);
    skin(g,piano,14,3,wrap,true);
    for(float k:{0.f,1.f})
        skin(g,seal,14,1,[&](float u,float v){return wrap(u,k)-out*(.005f*v);},k>0);
    skin(g,ruby,14,3,[](float u,float v){return wrap(u,.064f+.87f*v)+out*.002f;},true);
    skin(g,running,14,1,[](float u,float v){return wrap(u,.585f+.192f*v)+out*.005f;},true);
    for(int i=0;i<6;++i) {
        skin(g,glass(0x480e14,.31f),2,2,[&](float u,float v){return stopCell(i,u,v,.019f);},true);
    }
}

} // namespace

void model3(Geo g,const Spec& s,Mesh* hoodMesh) {
    Mesh body,panel;
    Geo half{body};
    const Mat paint=lacquer(s.color);
    shell(half,paint);
    glazing(half,paint);
    doors(half);
    mirror(half,paint);
    front(half,paint);
    headlamp(half,s.head);
    rear(half,paint);
    tailLamps(half);
    if(hoodMesh) frontStorage(half);
    lid({panel},paint);
    mirrorBody(g,body);
    mirrorBody(hoodMesh?Geo{*hoodMesh}:g,panel);
    wipers(g);
    chargeDoor(g);

    // Fit the shared registration inside the stamped recess, below the camera.
    g.box(s.plate+along*.031f,{.027f,.414f,.163f},graphite);
    g.box(s.plate+V3{.014f,0,.091f},{.037f,.433f,.011f},piano);
    g.tube(s.plate+V3{.009f,0,.086f},s.plate+V3{-.008f,0,.084f},.01f,glass(),10);
    for(int i=0;i<5;++i) {
        const float y=(i-2)*.126f;
        const V3 p=form(tail,std::abs(y),.871f);
        g.text({p.x-.009f,y,p.z},{.388f*y,1,0},Up,std::string_view("TESLA").substr(i,1),.05f,silver,.91f);
    }
}

void model3Lamps(Geo g,Mat brake,bool reversing) {
    for(float sign:{-1.f,1.f}) {
        const auto light=[&](Mat m,auto sample){
            const auto cell=[&](float u,float v){
                V3 p=sample(sign>0?1-u:u,v);
                p.y*=sign;
                return p;
            };
            g.quad(cell(0,0),cell(1,0),cell(1,1),cell(0,1),m);
        };
        for(int i=0;i<6;++i)
            light(brake,[&](float u,float v){return stopCell(i,u,v,.024f);});
        if(reversing) light(lit(0xfff6e8,6),[](float u,float v){
            return tailLens(.282f+.21f*u,.356f+.128f*v,.024f);
        });
        const auto center=[&](float u,float v){
            V3 p=highStop(u,v)+V3{-.003f,0,.004f};
            p.y*=sign;
            return p;
        };
        for(int i=0;i<4;++i) {
            float a=.233f*i,b=a+.233f;
            if(sign<0) std::swap(a,b);
            g.quad(center(a,.243f),center(a,.712f),center(b,.712f),center(b,.243f),brake);
        }
    }
}

} // namespace night

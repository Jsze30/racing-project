#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat carbon{0x181d23,.26f,.43f};
constexpr Mat graphite{0x30373e,.29f,.51f};
constexpr Mat lacquerBlack{0x0b1016,.14f,.33f};
constexpr Mat seal=rubber(0x0c0e10);
constexpr Mat cavity{0x05070a,.84f};
constexpr Mat titanium=steel(0x8d8983,.31f);
constexpr Mat chrome=steel(0xbad0de,.16f);
constexpr Mat turquoise{0x00aba9,.22f,.38f};
constexpr Mat led=lit(0xd4efff,4.6f);
constexpr V3 along{1,0,0},across{0,1,0};
constexpr float axle=1.36f, tail=-2.316f, tip=2.35f, base=.115f;
constexpr float rearTip=-.862f, header=-.41f, post=.83f, hinge=1.09f, catchX=2.26f;

template<class Path>
void bead(Geo g,Mat m,float r,int n,Path point) {
    V3 a=point(0.f);
    for(int i=1;i<=n;++i) {
        const V3 b=point(float(i)/n);
        g.tube(a,b,r,m,5,false);
        a=b;
    }
}

// The corners turn into the air dams beyond the swept tire envelopes.
V3 wrap(float x,float y,float z) {
    const float bow=(.316f*y*y+.058f*smooth(.82f,.965f,y))*smooth(1.775f,tip,x);
    const float stern=(.137f*y*y+.063f*smooth(.79f,.946f,y))*smooth(-1.78f,tail,x);
    return {x+stern-bow,y,z};
}

float breadth(float x) {
    return section(x,{{tail,.947f},{-1.96f,.989f},{-1.46f,1.005f},{-1.1f,.995f},
        {-.78f,.952f},{-.34f,.895f},{.31f,.882f},{.753f,.928f},{1.19f,.99f},
        {1.435f,.997f},{1.85f,.982f},{tip,.951f}});
}

float belt(float x) {
    return section(x,{{tail,.660f},{-2.03f,.749f},{-1.57f,.796f},{-1.305f,.805f},
        {-1.03f,.759f},{-.655f,.672f},{-.15f,.626f},{.535f,.643f},{.917f,.697f},
        {1.26f,.766f},{1.441f,.766f},{1.716f,.712f},{2.048f,.591f},{tip,.373f}});
}

float sill(float x) {
    return base+.034f*smooth(-1.765f,tail,x)+.013f*smooth(1.79f,tip,x);
}

V3 side(float x,float z) {
    const float h=sat((z-sill(x))/(belt(x)-sill(x)));
    const float tuck=section(h,{{0,.026f},{.18f,.011f},{.45f,.013f},{.78f,0},{1,0}});
    const float door=smooth(-.998f,-.68f,x)*smooth(.994f,.65f,x);
    const float draw=section(z,{{base,-.017f},{.175f,.01f},{.272f,.071f},
        {.375f,.101f},{.486f,.032f},{.565f,.005f},{.65f,0}});
    return wrap(x,breadth(x)-tuck-door*draw,z);
}

V3 lid(float x,float v) {
    const float w=section(x,{{hinge,.57f},{1.495f,.548f},{1.92f,.465f},{catchX,.376f},{tip,.369f}});
    const float z=section(x,{{hinge,.756f},{1.43f,.719f},{1.748f,.659f},{2.044f,.558f},
        {catchX,.482f},{tip,.436f}});
    const float duct=smooth(1.138f,1.27f,x)*smooth(1.74f-.255f*v*v,1.56f-.255f*v*v,x);
    return wrap(x,w*v,z-.014f*v*v-.079f*duct*smooth(.98f,.8f,v));
}

// Windshield, roof rail and daylight opening meet at the same four corners.
V3 windscreen(float u,float v) {
    return {lerp(hinge-.26f*v*v,.306f-.099f*v*v,u)+.093f*u*(1-u),
            lerp(.737f,.554f,u)*v,lerp(.754f-.009f*v*v,1.138f-.037f*v*v,u)+.174f*u*(1-u)};
}

V3 roof(float u,float v) {
    return {lerp(header,.306f-.099f*v*v,u),lerp(.526f,.554f,u)*v,
            lerp(1.112f-.049f*v*v,1.138f-.037f*v*v,u)+.137f*u*(1-u)};
}

V3 waist(float x) {
    return {x,section(x,{{rearTip,.71f},{header,.743f},{.14f,.756f},{post,.737f}}),
        section(x,{{rearTip,.831f},{header,.746f},{.225f,.737f},{.578f,.767f},{post,.745f}})};
}

V3 window(float u,float v) {
    const V3 a=roof(u,1),b=windscreen(v,1);
    const float x=lerp(header,b.x,u);
    const V3 bulge=across*(.08f*v*(1-v));
    const V3 corner=lerp(waist(b.x),roof(1,1),v)+bulge;
    V3 p=lerp(waist(x),a,v)+bulge+(b-corner)*(u*u*u);
    p.x=x;
    return p;
}

V3 quarter(float u,float v) {
    const float x=lerp(rearTip,header,u);
    const V3 top=lerp(waist(rearTip),roof(0,1),u)+Up*(.088f*u*(1-u));
    return lerp(waist(x),top,v)+across*(.08f*u*v*(1-v));
}

float spine(float x) {
    return section(x,{{tail,.778f},{-2.065f,.795f},{-1.78f,.828f},{-1.166f,.937f},
        {rearTip,1.007f},{header,1.112f}});
}

V3 cover(float x,float v) {
    const float w=section(x,{{tail,.363f},{-1.793f,.407f},{-1.277f,.431f},{rearTip,.447f},{header,.526f}});
    return wrap(x,v*w,spine(x)-(.027f+.022f*smooth(rearTip,header,x))*v*v);
}

V3 rail(float x) {
    if(x<rearTip) {
        const float k=smooth(-1.722f,rearTip,x);
        return wrap(x,lerp(.666f,.71f,k),lerp(spine(x)-.022f,.831f,k));
    }
    if(x<=post) return waist(x);
    if(x<hinge) return lerp(waist(post),lid(hinge,1),(x-post)/(hinge-post));
    return lid(x,1);
}

V3 shoulder(float x,float v) {
    const V3 inner=rail(x);
    const float y=lerp(inner.y,breadth(x),v),z=belt(x);
    const float swell=smooth(.68f,1.188f,x)*smooth(tip,1.791f,x);
    const float haunch=smooth(-.585f,-1.05f,x)*smooth(tail,-1.951f,x);
    const float ridge=.021f+.038f*swell+.047f*haunch+.079f*smooth(2.11f,tip,x);
    const float h=section(v,{{0,inner.z},{.17f,lerp(inner.z,z,.087f)+.006f*swell},
        {.49f,lerp(inner.z,z,.484f)+ridge*.73f},{.715f,z+ridge},
        {.883f,z+.716f*ridge},{1,z}});
    return wrap(x,y,h);
}

// Each arch uses the same cosine-spaced stations as the shoulder above it.
void fenders(Geo g,Mat paint) {
    const auto sweep=[&](float a,float b,int n) {
        skin(g,paint,n,10,[&](float u,float v){
            return shoulder(lerp(a,b,u),v);
        });
    };
    const auto end=[&](float a,float b) {
        sweep(a,b,12);
        skin(g,paint,12,8,[&](float u,float v){
            const float x=lerp(a,b,u);
            return side(x,lerp(sill(x),belt(x),v));
        },true);
    };
    constexpr float cut=.392f;
    end(tail,-axle-cut);
    sweep(-axle+cut,rearTip,3);
    sweep(rearTip,post,30);
    sweep(post,axle-cut,4);
    end(axle+cut,tip);
    for(bool front:{false,true}) {
        const float center=front?axle:-axle;
        const float inner=front?.439f:.597f;
        const float spring=front?.379f:.395f;
        // Put the cowl joint on a station of the front arch.
        const float split=front?std::acos((center-hinge)/cut):Pi*.25f;
        const auto angle=[&](float u){return u<.25f?split*4*u:lerp(split,Pi,(u-.25f)/.75f);};
        const auto path=[&](float u){return center-cut*std::cos(angle(u));};
        const auto arch=[&](float u){
            return side(path(u),spring+(front?.36f:.371f)*std::sin(angle(u)));
        };
        const auto liner=[&](float u,float v) {
            V3 p=arch(u);
            p.y=lerp(p.y,inner,v);
            if(front) p.z-=(p.z-spring)*.52f*smooth(.663f,inner,p.y);
            return p;
        };
        skin(g,paint,32,10,[&](float u,float v){return shoulder(path(u),v);});
        skin(g,paint,32,3,[&](float u,float v){
            return side(path(u),lerp(arch(u).z,belt(path(u)),v));
        },true);
        skin(g,carbon,32,1,[&](float u,float v){return liner(u,.053f*v);});
        skin(g,seal,32,front?5:1,[&](float u,float v){return liner(u,lerp(.053f,1.f,v));});
        const V3 hub{center,inner,spring};
        for(int i=0;i<32;++i) g.tri(hub,liner(i/32.f,1),liner((i+1)/32.f,1),seal);
        g.quad({center-cut,inner,base},{center-cut,inner,spring},{center+cut,inner,spring},
            {center+cut,inner,base},seal);
        for(float k:{0.f,1.f}) skin(g,seal,6,1,[&](float u,float v){
            V3 p=side(path(k),lerp(base,spring,u));
            p.y=lerp(p.y,inner,v);
            return p;
        },k>0);
        bead(g,paint,.005f,32,arch);
    }
}

void bonnet(Geo body,Geo panel,Mat paint,bool separate) {
    const auto top=[](float u,float v){return lid(lerp(hinge,catchX,u),v);};
    const auto underside=[&](float u,float v){return top(u,v)-Up*.017f;};
    const auto throat=[](float u,float v){
        const float x=lerp(1.135f,1.743f-.264f*v*v,u);
        return lid(x,.977f*v)+Up*.004f;
    };
    skin(panel,paint,32,15,top);
    skin(panel,carbon,19,8,underside,true);
    skin(panel,seal,32,1,[&](float u,float v){return lerp(top(u,1),underside(u,1),v);});
    bead(panel,seal,.0033f,24,[&](float u){return top(u,1);});
    for(float k:{0.f,1.f}) {
        skin(panel,seal,15,1,[&](float u,float v){return lerp(top(k,u),underside(k,u),v);},k>0);
        bead(panel,seal,.003f,14,[&](float v){return top(k,v);});
    }
    skin(panel,carbon,17,12,throat);
    for(float k:{.19f,.54f}) {
        const auto vane=[&](float u,float v){
            return throat(k+.126f*u,v)+Up*((.029f-.026f*u)*smooth(.985f,.746f,v));
        };
        skin(panel,graphite,2,12,vane);
        skin(panel,cavity,1,12,[&](float u,float v){return lerp(throat(k,v),vane(0,v),u);},true);
        bead(panel,carbon,.004f,12,[&](float v){return vane(0,v);});
    }
    for(float j:{.129f,.282f}) {
        skin(panel,graphite,11,1,[&](float u,float v){
            return throat(.035f+.685f*u,j+.062f*u)+Up*(.05f*v*std::sin(Pi*u));
        },true);
        bead(panel,graphite,.0045f,11,[&](float u){
            return throat(.035f+.685f*u,j+.062f*u)+Up*(.05f*std::sin(Pi*u));
        });
    }
    skin(body,paint,4,15,[](float u,float v){return lid(lerp(catchX,tip,u),v);});
    if(!separate) return;
    const auto tub=[](float u,float v){return V3{lerp(1.23f,2.079f,u),v*.409f,.346f-.038f*u};};
    skin(body,cavity,2,2,tub);
    for(float k:{0.f,1.f}) skin(body,carbon,14,2,[&](float u,float v){
        return lerp(top(k,u),tub(k,u),v);
    },k==0);
    skin(body,carbon,26,3,[&](float u,float v){return lerp(top(u,1),tub(u,1),v);},true);
    body.beam({1.371f,0,.447f},{1.371f,.384f,.447f},.084f,.147f,graphite);
    for(int i=0;i<9;++i) {
        const float y=.026f+.041f*i;
        body.beam({1.412f,y,.379f},{1.685f,y,.517f},.016f,.012f,titanium);
    }
    body.beam({1.687f,0,.505f},{1.687f,.396f,.505f},.032f,.05f,carbon);
}

void greenhouse(Geo g,Mat paint) {
    const Mat pane=glass(0x142634);
    skin(g,pane,16,16,windscreen,true);
    skin(g,paint,14,12,roof);
    skin(g,lacquerBlack,9,7,[](float u,float v){
        return roof(u*.633f,(.805f-.504f*smooth(.15f,1.f,u))*v)+Up*.003f;
    });
    skin(g,pane,19,10,window,true);
    skin(g,pane,9,8,quarter,true);
    skin(g,paint,4,16,[](float u,float v){return lerp(windscreen(0,v),lid(hinge,v),u);});
    skin(g,lacquerBlack,2,16,[](float u,float v){return windscreen(.055f*u,v)+Up*.003f;},true);
    for(float k:{0.f,1.f}) {
        bead(g,seal,.008f,16,[&](float v){return windscreen(k,v);});
        bead(g,lacquerBlack,.012f,20,[&](float u){return window(u,k);});
        bead(g,lacquerBlack,.01f,10,[&](float u){return quarter(u,k);});
    }
    bead(g,paint,.027f,17,[](float v){return windscreen(v,1);});
    bead(g,seal,.008f,17,[](float v){return windscreen(v,.957f);});
    bead(g,paint,.019f,14,[](float u){return roof(u,1);});
    bead(g,lacquerBlack,.018f,10,[](float v){return window(0,v);});
    bead(g,seal,.003f,12,[](float v){return roof(0,v);});
    bead(g,seal,.003f,11,[](float u){return roof(u,.704f);});
    // Streamlined mirror with a rear-facing inset.
    g.beam(shoulder(.707f,.37f),{.55f,.998f,.866f},.043f,.041f,carbon);
    g.beam({.586f,.941f,.825f},{.53f,1.009f,.883f},.034f,.04f,graphite);
    const auto shell=[](float u,float v){
        const float a=Tau*v,k=std::sqrt(1.f-.989f*u*u);
        return V3{.486f+.152f*u-.023f*std::cos(a)*k,1.009f+.098f*std::cos(a)*k,
            .896f+.062f*std::sin(a)*k+.014f*std::cos(a)*k};
    };
    skin(g,paint,7,16,shell,true);
    skin(g,paint,1,16,[&](float u,float v){
        return lerp(shell(1,v),V3{.639f,1.009f,.896f},u);
    },true);
    skin(g,seal,1,16,[&](float u,float v){
        return lerp(shell(0,v),V3{.478f,1.009f,.896f},u*.146f);
    });
    skin(g,chrome,2,16,[&](float u,float v){
        return lerp(shell(0,v),V3{.478f,1.009f,.896f},.146f+.854f*u);
    });
}

void deck(Geo g,Mat paint) {
    const auto sail=[](float x,float v) {
        const V3 outer=x<rearTip?rail(x):quarter((x-rearTip)/(header-rearTip),1);
        return lerp(cover(x,1),outer,v)+Up*(.092f*v*(1-v)*smooth(-2.f,-1.f,x)*smooth(header,rearTip,x));
    };
    for(float k:{0.f,1.f}) {
        const float a=k?rearTip:tail,b=k?header:rearTip;
        skin(g,paint,k?10:24,7,[&](float u,float v){return sail(lerp(a,b,u),v);});
        skin(g,carbon,k?10:24,11,[&](float u,float v){return cover(lerp(a,b,u),v);});
        bead(g,lacquerBlack,.006f,k?10:24,[&](float u){return cover(lerp(a,b,u),1);});
    }
    // Tapered NACA inlets and the five transverse extractor slots per engine cover.
    const auto scoop=[](float u,float v) {
        const float span=.048f+.298f*u*u;
        return cover(lerp(-.584f,-1.295f,u),.563f+span*(2*v-1))+Up*.004f;
    };
    skin(g,cavity,10,5,scoop,true);
    skin(g,graphite,9,5,[&](float u,float v){
        return scoop(u*.884f,.056f+.888f*v)+Up*(.003f+.023f*u*u);
    },true);
    for(float k:{0.f,1.f}) skin(g,carbon,10,1,[&](float u,float v){
        return scoop(u,k)+Up*(.028f*u*u*v);
    },k==0);
    for(int i=0;i<5;++i) {
        const auto slot=[&](float u,float v){
            return cover(-1.415f-.115f*i+.052f*u+.012f*v,.138f+(.766f-.043f*i)*v)+Up*.004f;
        };
        skin(g,cavity,1,6,slot);
        skin(g,graphite,2,6,[&](float u,float v){
            return slot(u*.72f,v)+Up*(.018f*u*std::sin(Pi*v));
        });
    }
    bead(g,seal,.004f,22,[](float u){return cover(lerp(-2.078f,header,u),.065f);});
}

void induction(Geo g) {
    const auto duct=[](float u,float v){
        const float x=lerp(-.061f,-.923f,u);
        const float w=section(u,{{0,.128f},{.24f,.143f},{.62f,.11f},{1,.022f}});
        const float h=section(u,{{0,1.255f},{.145f,1.261f},{.53f,1.222f},{1,1.128f}});
        const float low=x<header?spine(x)-.011f:1.104f+.162f*(x-header);
        return V3{x-.033f*v*v,w*std::sin(Pi*.5f*v),lerp(low,h,std::cos(.5f*Pi*v))};
    };
    skin(g,lacquerBlack,17,10,duct,true);
    const auto throat=[&](float u,float v){
        return lerp(duct(0,v),V3{-.071f,.119f*std::sin(Pi*.5f*v),1.16f},u);
    };
    skin(g,cavity,2,10,throat);
    bead(g,graphite,.007f,12,[&](float v){return duct(0,v);});
    bead(g,carbon,.009f,10,[&](float v){return throat(1,v);});
    skin(g,carbon,1,10,[&](float u,float v){
        return lerp(duct(1,v),V3{-.923f,0,spine(-.923f)},u);
    });
    const auto fin=[](float u,float v) {
        const float x=lerp(-2.048f+.112f*v,-.535f,u);
        const float high=section(x,{{-2.048f,.821f},{-1.94f,.911f},{-1.21f,1.076f},{-.535f,1.194f}});
        return V3{x,lerp(.026f,.007f,v),lerp(spine(x)-.004f,high,v)};
    };
    skin(g,carbon,23,4,fin,true);
    skin(g,graphite,23,1,[&](float u,float v){
        V3 p=fin(u,1);
        p.y*=v;
        return p;
    });
    skin(g,lacquerBlack,4,1,[&](float u,float v){
        V3 p=fin(0,u);
        p.y*=v;
        return p;
    });
}

void flanks(Geo g,Mat paint) {
    constexpr float edge=.968f;
    const auto surface=[](float u,float z){return side(lerp(-edge,edge,u),z);};
    skin(g,paint,32,7,[&](float u,float v){
        const float x=lerp(-edge,edge,u);
        return side(x,lerp(.291f,belt(x),v));
    },true);
    skin(g,carbon,32,6,[&](float u,float v){return surface(u,lerp(base,.291f,v));},true);
    skin(g,graphite,32,3,[&](float u,float v){
        V3 p=surface(u,base);
        p.y+=.021f*v;
        p.z+=.027f*v-.014f*v*v;
        return p;
    },true);
    skin(g,turquoise,29,1,[&](float u,float v){
        return side(lerp(-.754f,.741f,u),.267f-.039f*u+v*(.008f+.024f*u))+across*.004f;
    },true);
    // Low, forward-facing outlet behind the wheel and the carbon turning vane.
    const auto vent=[](float u,float v) {
        const float z=lerp(.286f,.492f-.024f*smooth(.68f,1.f,u),v);
        const float x=lerp(.905f,lerp(.173f,.437f,v),u);
        return side(x,z)+across*.005f;
    };
    skin(g,cavity,11,6,vent);
    for(int i=0;i<4;++i) {
        const float h=.13f+.188f*i;
        bead(g,carbon,.006f,7,[&](float u){return vent(.213f+.72f*u,h)+across*.006f;});
    }
    const auto blade=[](float u,float v){
        const float z=lerp(.121f,.495f,v);
        const float x=lerp(.967f,.474f+.358f*v-.046f*v*(1-v),u);
        return V3{x,lerp(side(.968f,z).y,.945f-.013f*v,u)+.092f*u*(1-u),z};
    };
    skin(g,graphite,6,8,blade);
    skin(g,carbon,8,1,[&](float u,float v){
        const V3 p=blade(1,u);
        return lerp(p,side(p.x,p.z),v);
    });
    skin(g,paint,6,1,[&](float u,float v){
        const V3 p=blade(u,1);
        return lerp(p,side(p.x,p.z),v);
    });
    skin(g,carbon,6,4,[](float u,float v){
        const float z=lerp(.123f,.29f,v);
        return lerp(side(-.968f,z),V3{-.564f-.242f*v,.941f-.012f*v,z},u);
    },true);
    for(float k:{0.f,1.f}) {
        const auto join=[&](float u){
            const float x=k?.923f+.025f*u:-.306f-.116f*u-.021f*std::sin(Pi*u);
            return side(x,lerp(.14f,belt(x),u))+across*.002f;
        };
        bead(g,seal,.0036f,16,join);
        bead(g,seal,.0035f,13,[&](float u){
            const float x=lerp(join(1).x,k?post:header,u);
            return shoulder(x,1-u)+Up*.002f;
        });
    }
    bead(g,seal,.0033f,23,[](float u){return side(lerp(-.306f,.923f,u),.14f)+across*.002f;});
    bead(g,graphite,.008f,7,[](float u){return shoulder(-.456f+.134f*u,.193f)+Up*.004f;});
    bead(g,seal,.0035f,20,[](float u){
        return shoulder(-.979f+.079f*std::cos(Tau*u),.32f+.215f*std::sin(Tau*u))+Up*.003f;
    });
}

void vents(Geo g,Mat paint) {
    const auto bed=[](float u,float v) {
        const float x=lerp(1.144f,1.575f,u)-.043f*v*v;
        return shoulder(x,lerp(.277f+.049f*u,.831f-.035f*u,v))+Up*.004f;
    };
    skin(g,cavity,11,8,bed);
    for(int i=0;i<3;++i) {
        const auto flap=[&](float u,float v) {
            const float lift=.053f*(1-u)*(.86f+.14f*std::sin(Pi*v));
            return bed((i+.026f+.949f*u)/3,.021f+.958f*v)+Up*(lift+.005f);
        };
        skin(g,paint,3,8,flap);
        skin(g,carbon,3,8,[&](float u,float v){return flap(u,v)-Up*.005f;},true);
        for(float k:{0.f,1.f}) skin(g,graphite,3,1,[&](float u,float v){
            return flap(u,k)-Up*(.005f*v);
        },k==0);
        bead(g,carbon,.004f,8,[&](float v){return flap(0,v);});
    }
}

void headlamps(Geo g) {
    // A pointed inner corner and a swept outer brow, inset within the crown.
    const auto lens=[](float u,float v,float raise){
        const float fore=section(u,{{0,2.163f},{.21f,2.305f},{.665f,2.27f},{.777f,2.234f},{1,1.991f}});
        const float aft=section(u,{{0,2.151f},{.29f,2.088f},{.75f,2.019f},{1,1.968f}});
        const float x=lerp(fore,aft,v);
        const float y=lerp(.471f,.921f,u)+.009f*v*u;
        const float inner=lid(x,1).y;
        return shoulder(x,(y-inner)/(breadth(x)-inner))+V3{.44f,0,1}*raise;
    };
    skin(g,seal,14,5,[&](float u,float v){return lens(u,v,.006f);});
    skin(g,glass(0x131923),14,5,[&](float u,float v){
        return lens(.026f+.949f*u,.064f+.895f*v,.011f);
    });
    for(float k:{0.f,1.f}) bead(g,chrome,.0034f,13,[&](float u){return lens(u,k,.011f);});
    bead(g,led,.007f,14,[&](float u){return lens(.049f+.904f*u,.886f,.018f);});
    bead(g,led,.006f,6,[&](float u){return lens(.049f+.166f*u,.886f-.737f*u,.018f);});
    // Three raked reflector cells taper towards the outer point.
    for(int i=0;i<3;++i) {
        const float t=.269f+.202f*i;
        const auto cell=[&](float u,float v,float depth){
            return lens(t+(.168f-.016f*i)*u+.074f*v,.137f+.639f*v,depth);
        };
        skin(g,graphite,4,4,[&](float u,float v){return cell(u,v,.016f+.009f*std::sin(Pi*u));});
        skin(g,chrome,2,3,[&](float u,float v){return cell(.884f+.116f*u,v,.022f+.005f*u);});
        skin(g,chrome,3,2,[&](float u,float v){return cell(.085f+.722f*u,.112f+.416f*v,.029f);});
        skin(g,led,3,2,[&](float u,float v){return cell(.161f+.564f*u,.165f+.274f*v,.035f);});
    }
}

// Separate the painted brow from the low-pressure face behind the intake lips.
V3 brow(bool front,float u) {
    const float x=front?tip:tail,y=breadth(x)*u;
    const float inner=rail(x).y;
    if(y>=inner) return shoulder(x,(y-inner)/(breadth(x)-inner));
    if(front) return lid(x,y/inner);
    const float w=cover(x,1).y;
    if(y<=w) return cover(x,y/w);
    return lerp(cover(x,1),rail(x),(y-w)/(inner-w));
}

V3 lip(bool front,float u) {
    const float x=front?tip:tail,y=breadth(x)*u;
    const float z=front?section(u,{{0,.365f},{.395f,.377f},{.645f,.425f},{.831f,.44f},
        {.934f,.383f},{1,.233f}}):section(u,{{0,.712f},{.48f,.711f},{.81f,.691f},{.927f,.64f},{1,.447f}});
    const float over=front?-.014f:.008f;
    return lerp(wrap(x,y,z)+along*over,side(x,z),smooth(.941f,1.f,u));
}

V3 aperture(bool front,float u,float v) {
    const float x=front?tip:tail;
    const V3 a=wrap(x,u*side(x,sill(x)).y,sill(x));
    const V3 b=lip(front,u);
    V3 p=lerp(a,b,v);
    p.x+=(front?-.109f:.091f)*smooth(0,.138f,v)*smooth(1,.824f,v);
    return lerp(p,side(x,p.z),smooth(.94f,1.f,u));
}

void fascia(Geo g,Mat paint,bool front) {
    const float x=front?tip:tail;
    skin(g,paint,34,5,[&](float u,float v){
        const V3 a=lip(front,u),b=brow(front,u);
        const V3 p=lerp(a,b,v)+along*((front?.053f:-.061f)*v*(1-v));
        return lerp(p,side(x,p.z),smooth(.957f,1.f,u));
    },!front);
    skin(g,cavity,30,12,[&](float u,float v){return aperture(front,.948f*u,v);},!front);
    skin(g,front?paint:carbon,4,12,[&](float u,float v){return aperture(front,.948f+.052f*u,v);},!front);
    bead(g,carbon,.009f,28,[&](float u){return lip(front,u);});
    const float inner=front?1.752f:-1.752f;
    skin(g,carbon,12,12,[&](float u,float v){
        const float at=lerp(inner,x,u);
        return wrap(at,side(at,sill(at)).y*v,sill(at));
    },front);
}

void apron(Geo g,Mat paint) {
    const auto floor=[](float u,float v){
        const float y=.969f*u;
        return wrap(tip,y,.104f+.026f*u*u+.017f*v)+along*(.03f-.015f*v);
    };
    skin(g,graphite,28,1,floor);
    skin(g,carbon,28,1,[&](float u,float v){
        return lerp(floor(u,0),aperture(true,u,0),v);
    },true);
    skin(g,carbon,28,2,[&](float u,float v){
        return lerp(floor(u,1),aperture(true,u,.055f),v);
    });
    const auto bridge=[](float y){
        return wrap(tip,y,section(y,{{0,.223f},{.437f,.221f},{.534f,.181f},
            {.61f,.128f},{.759f,.143f},{.898f,.171f}}))+along*.012f;
    };
    skin(g,carbon,21,3,[&](float u,float v){
        const V3 p=bridge(.898f*u);
        return p+V3{-.091f,0,.011f}*v;
    });
    bead(g,graphite,.011f,25,[&](float u){return bridge(.898f*u);});
    for(float y:{.083f,.251f,.424f}) g.beam(floor(y/.969f,1)-along*.039f,bridge(y)-along*.018f,.013f,.044f,graphite);
    // Central mesh terminates at the two chamfered corners of the A-wing.
    for(int i=0;i<15;++i) {
        const float y=.014f+.027f*i;
        const float z=.234f;
        const V3 a=wrap(tip,y,z)-along*.062f;
        const V3 b=wrap(tip,y*.823f,.354f)-along*.062f;
        g.beam(a,b,.004f,.006f,graphite);
    }
    for(int i=0;i<4;++i) {
        const float z=.248f+.027f*i;
        bead(g,carbon,.0035f,5,[&](float u){return wrap(tip,(.431f-.015f*i)*u,z)-along*.057f;});
    }
    // U-shaped duct surrounds turn into the outer bumper.
    const auto rim=[](float u) {
        const float y=section(u,{{0,.385f},{.25f,.737f},{.39f,.874f},{.54f,.916f},
            {.75f,.866f},{.834f,.619f},{1,.385f}});
        const float z=section(u,{{0,.373f},{.245f,.437f},{.39f,.4f},{.54f,.272f},
            {.75f,.172f},{.834f,.134f},{1,.373f}});
        return wrap(tip,y,z)+along*.009f;
    };
    skin(g,graphite,36,3,[&](float u,float v){
        return lerp(rim(u),V3{2.063f,.68f,.29f},.094f*v)-along*(.067f*v);
    },true);
    bead(g,carbon,.013f,36,rim);
    bead(g,paint,.016f,16,[&](float u){return rim(.25f+.488f*u)+across*.018f;});
    bead(g,led,.005f,11,[&](float u){return rim(.205f+.249f*u)+V3{.017f,.006f,.009f};});
    for(int i=0;i<2;++i) {
        const float y0=i?.448f:.534f;
        const auto vane=[&](float u,float v) {
            const float y=lerp(y0,.894f,u),z=.228f+.068f*i+.049f*u;
            return wrap(tip,y,z)+V3{-.019f-.069f*v,0,.024f*v};
        };
        skin(g,carbon,8,2,vane);
        bead(g,graphite,.007f,8,[&](float u){return vane(u,0);});
        for(float t:{.36f,.61f}) g.beam(vane(t,0),vane(t-.098f,.86f)+Up*.045f,.012f,.009f,graphite);
    }
}

V3 tailLens(float u,float v,float offset) {
    const float y=lerp(.408f,.886f,u)+.048f*(1-v)*(1-u);
    const float z=lerp(.584f+.017f*u,.681f-.023f*u*u,v)-.012f*smooth(.83f,1.f,u);
    return wrap(tail,y,z)-along*offset;
}

V3 pixel(int i,float u,float v,float offset) {
    return tailLens(.056f+i*.292f+.258f*u+.041f*(1-v),.282f+.111f*u+.333f*v,offset);
}

void matrix(Geo g) {
    skin(g,lacquerBlack,17,4,[](float u,float v){return tailLens(u,v,.004f);},true);
    for(float k:{0.f,1.f}) {
        skin(g,carbon,17,1,[&](float u,float v){return tailLens(u,k,.004f-.076f*v);},k>0);
        bead(g,graphite,.005f,13,[&](float u){return tailLens(u,k,.006f);});
    }
    for(int i=0;i<3;++i) {
        skin(g,Mat{0x6e0b16,.17f,.35f},4,2,[&](float u,float v){return pixel(i,u,v,.012f);},true);
        bead(g,Mat{0xaa0914,.2f,.28f},.005f,4,[&](float u){return pixel(i,u,1,.014f);});
    }
    bead(g,carbon,.013f,9,[](float u){return tailLens(.075f+.848f*u,.145f,.008f);});
    // Expanded metal in the open area beneath the three diagonal lenses.
    for(int i=0;i<11;++i) {
        const float z=.333f+.022f*i;
        const float start=.701f-.019f*i;
        const float end=.862f+.019f*std::sin(i*.279f);
        skin(g,graphite,6,1,[&](float u,float v){
            return wrap(tail,lerp(start,end,u),z+.003f*v)+along*.059f;
        },true);
    }
    for(int i=0;i<12;++i) {
        const float y=.519f+.03f*i;
        const float low=std::max(.33f,.574f-(y-.52f)*1.28f);
        skin(g,carbon,1,1,[&](float u,float v){
            return wrap(tail,y+.004f*u+.025f*v,lerp(low,.58f,v))+along*.052f;
        },true);
    }
}

void diffuser(Geo g) {
    // The number plate sits on the centre arch above the single main outlet.
    const auto bridge=[](float u,float v){
        const float y=lerp(.464f,.271f,v)*u;
        return wrap(tail,y,lerp(.447f,.649f,v)) + along*(.025f+.006f*u*u);
    };
    skin(g,graphite,11,3,bridge,true);
    bead(g,carbon,.014f,10,[&](float u){return bridge(u,1);});
    bead(g,carbon,.015f,7,[&](float v){return bridge(1,v);});
    const auto arch=[](float u){
        const float y=.903f*u;
        const float z=section(y,{{0,.447f},{.386f,.446f},{.492f,.411f},
            {.674f,.209f},{.744f,.165f},{.906f,.192f}});
        return wrap(tail,y,z)-along*(.021f+.039f*smooth(.25f,.672f,y));
    };
    skin(g,carbon,26,4,[&](float u,float v){
        return arch(u)+V3{.121f*v,0,-.038f*v+.072f*v*(1-v)};
    },true);
    bead(g,graphite,.009f,25,arch);
    const auto rim=[](float u){
        const float y=section(u,{{0,.29f},{.369f,.584f},{.492f,.68f},{.738f,.868f},{1,.912f}});
        const float z=section(u,{{0,.674f},{.356f,.434f},{.492f,.308f},{.742f,.314f},{1,.575f}});
        return wrap(tail,y,z)-along*.011f;
    };
    bead(g,graphite,.011f,24,rim);
    skin(g,carbon,24,1,[&](float u,float v){return rim(u)+along*(.107f*v);},true);
    skin(g,carbon,13,3,[&](float u,float v){
        const float y=lerp(.622f,.867f,u);
        return lerp(arch(y/.903f),rim(.439f+.299f*u),v)+along*(.062f*v*(1-v));
    },true);
    // Paired deep venturis, each with a splitter shelf and three vertical fences.
    const auto tunnel=[&](float u,float v) {
        const float y=lerp(.117f,.667f,u);
        return lerp(arch(y/.903f),V3{-2.151f,.93f*y,.14f},v)-Up*(.078f*v*(1-v));
    };
    skin(g,cavity,12,5,tunnel,true);
    skin(g,graphite,14,1,[](float u,float v){
        const float y=.122f+.447f*u;
        return wrap(tail,y,.286f-.009f*u*u)+V3{-.033f+.122f*v,0,-.04f*v};
    });
    for(float y:{.125f,.258f,.391f,.529f}) {
        const auto strake=[&](float u,float v){
            const V3 p=arch(y/.903f);
            const float z=lerp(.115f+.024f*u,p.z-.019f,v);
            return V3{lerp(-2.152f,p.x-.023f+.032f*v,u),y*(.91f+.09f*u),z};
        };
        skin(g,carbon,2,2,strake);
        skin(g,carbon,2,2,[&](float u,float v){return strake(u,v)+across*.008f;},true);
        bead(g,graphite,.005f,2,[&](float v){return strake(1,v);});
    }
    g.tube({-2.241f,.318f,.395f},{-2.319f,.318f,.395f},.018f,graphite,8);
}

void outlet(Geo g,V3 p,float r) {
    const int n=r>.04f?24:12;
    const float rim=.006f;
    g.cone(p+along*.133f,p,r+.019f,r+rim,titanium,n,false);
    g.tube(p+along*.07f,p+along*.032f,r,cavity,n);
    skin(g,Mat{0x261e1b,.61f,.24f},1,n,[&](float u,float v){
        return p+V3{.035f*u,r*std::cos(Tau*v),r*std::sin(Tau*v)};
    });
    g.torus(p,along,r+.003f,.0039f,titanium,n,5);
}

void spoiler(Geo g,Mat paint) {
    // Closed seams on the rear deck delineate the retracted blade and flap pockets.
    const auto socket=[](float u,float v){
        const float y=.831f*u,x=-2.279f+.221f*v+.041f*u*u;
        if(y<cover(x,1).y) return cover(x,y/cover(x,1).y)+Up*.005f;
        if(y<rail(x).y) return lerp(cover(x,1),rail(x),(y-cover(x,1).y)/(rail(x).y-cover(x,1).y))+Up*.005f;
        return shoulder(x,(y-rail(x).y)/(breadth(x)-rail(x).y))+Up*.005f;
    };
    skin(g,lacquerBlack,22,4,socket,true);
    for(float k:{0.f,1.f}) bead(g,seal,.004f,22,[&](float u){return socket(u,k);});
    const auto foil=[](float u,float v,float t,bool flap){
        const float y=(flap?.54f:.893f)*v;
        const float curve=.031f*smooth(.526f,.82f,y)-.096f*smooth(.814f,.903f,y);
        const float x=flap?-2.376f+.139f*u+.033f*v*v:-2.263f+.244f*u+.124f*v*v;
        const float z=(flap?1.036f-.057f*u:.945f-.025f*u)+curve-.012f*std::sin(Pi*u);
        return V3{x,y,z+t*(.011f+(flap?.014f:.022f)*std::sin(Pi*u))};
    };
    for(bool flap:{false,true}) {
        for(float k:{0.f,1.f}) {
            skin(g,flap||!k?carbon:paint,7,19,[&](float u,float v){return foil(u,v,k,flap);},!k);
            skin(g,graphite,19,1,[&](float u,float v){return foil(k,u,v,flap);},!k);
        }
        skin(g,carbon,7,1,[&](float u,float v){return foil(u,1,v,flap);},true);
    }
    for(float y:{.309f,.361f}) {
        g.beam({-2.182f,y,.78f},{-2.205f,y,.954f},.019f,.033f,carbon);
        g.beam({-2.123f,y,.786f},{-2.206f,y,.955f},.013f,.021f,graphite);
        g.beam({-2.192f,y,.924f},{-2.317f,y,1.009f},.014f,.015f,carbon);
        g.tube({-2.224f,y-.014f,.96f},{-2.224f,y+.014f,.96f},.012f,titanium,8);
    }
}

} // namespace

void amgOne(Geo g,const Spec& s,Mesh* hood) {
    Mesh body,panel;
    Geo half{body};
    const Mat paint=lacquer(s.color);
    fenders(half,paint);
    flanks(half,paint);
    greenhouse(half,paint);
    deck(half,paint);
    induction(half);
    bonnet(half,{panel},paint,hood!=nullptr);
    vents(half,paint);
    headlamps(half);
    for(bool front:{false,true}) fascia(half,paint,front);
    apron(half,paint);
    matrix(half);
    diffuser(half);
    spoiler(half,paint);
    skin(half,carbon,28,1,[](float u,float v){
        const float x=lerp(-.968f,.968f,u);
        return V3{x,side(x,base).y*v,base};
    },true);
    for(float k:{-1.f,1.f}) skin(half,seal,1,1,[&](float u,float v){
        return V3{k*axle+.392f*(2*u-1),v*(k>0?.439f:.597f),base};
    },true);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,panel);
    outlet(g,s.tailpipe,s.outlet);
    for(float k:{-1.f,1.f}) outlet(g,s.tailpipe+V3{.012f,.045f*k,-.088f},.023f);
    g.tube({-2.312f,0,.753f},{-2.331f,0,.753f},.014f,carbon,10);
    g.tube({-2.331f,0,.753f},{-2.334f,0,.753f},.009f,glass(),10);
}

void amgOneLamps(Geo g,Mat brake,bool reversing) {
    for(float sign:{-1.f,1.f}) {
        for(int i=0;i<3;++i) {
            const auto cell=[&](float u,float v){
                V3 p=pixel(i,sign>0?1-u:u,v,.017f);
                p.y*=sign;
                return p;
            };
            for(int j=0;j<4;++j) {
                const float a=.031f+.24f*j,b=a+.217f;
                g.quad(cell(a,.078f),cell(b,.078f),cell(b,.951f),cell(a,.951f),brake);
            }
        }
        const auto reverse=[&](float u,float v){
            V3 p=tailLens(.113f+.274f*(sign>0?1-u:u),.102f+.089f*v,.024f);
            p.y*=sign;
            return p;
        };
        g.quad(reverse(0,0),reverse(1,0),reverse(1,1),reverse(0,1),
               reversing?lit(0xfef6db,6):graphite);
    }
    g.beam({-2.321f,-.141f,.716f},{-2.321f,.141f,.716f},.01f,.009f,brake);
}

} // namespace night

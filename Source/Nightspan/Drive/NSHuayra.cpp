#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat carbon{0x22262b,.225f,.49f}, twill{0x343940,.26f,.44f};
constexpr Mat black{0x101318,.24f,.23f}, voidMat{0x06070a,.84f};
constexpr Mat gasket=rubber(0x0d0e11), liner=rubber(0x17181b);
constexpr Mat alloy=steel(0xaeb8c0,.21f), meshWire=steel(0x48505a,.43f);
constexpr Mat bronze=steel(0xad7552,.26f), cobalt{0x1169b6,.23f,.36f};
constexpr Mat white{0xf4f2e9,.24f,.28f}, ruby{0x630916,.18f,.34f};
constexpr Mat dipped=lit(0xe5f6ff,4.8f);
constexpr V3 lateral{0,1,0}, ahead{1,0,0};
constexpr float axle=1.3975f, nose=2.415f, tail=-1.993f, hinge=1.175f;
constexpr float sail=-.93f, post=.965f, floorZ=.131f;

template<class Path>
void trace(Geo g,Mat m,int n,Path path,float radius) {
    V3 a=path(0.f);
    for(int i=1;i<=n;++i) {
        V3 b=path(float(i)/n);
        g.tube(a,b,radius,m,5,false);
        a=b;
    }
}

// The unusually long front overhang wraps back sharply outboard of the hood.
V3 station(float x,float y,float z) {
    const float wrap=.226f*y*y+.176f*smooth(.63f,.982f,y);
    return {x-wrap*smooth(1.84f,nose,x)+.107f*y*y*smooth(-1.78f,tail,x),y,z};
}

float breadth(float x) {
    return section(x,{{tail,.953f},{-1.79f,1.006f},{-axle,1.018f},{-1.07f,1.006f},
        {-.66f,.956f},{-.13f,.905f},{.37f,.908f},{.83f,.958f},{axle,.986f},
        {1.78f,.98f},{2.17f,.962f},{nose,.94f}});
}

float shoulder(float x) {
    return section(x,{{tail,.739f},{-1.834f,.823f},{-axle,.859f},{-1.06f,.841f},
        {-.615f,.765f},{.165f,.68f},{.772f,.709f},{1.112f,.763f},{axle,.792f},
        {1.7f,.752f},{1.989f,.622f},{2.216f,.523f},{nose,.455f}});
}

float edge(float x) {
    return section(x,{{tail,.602f},{-1.58f,.6f},{sail,.698f},{-.32f,.745f},
        {.37f,.762f},{post,.711f},{hinge,.585f},{1.74f,.577f},{nose,.552f}});
}

float belt(float x) {
    return section(x,{{tail,.746f},{-1.73f,.813f},{-1.31f,.862f},{sail,.89f},
        {-.515f,.836f},{.32f,.762f},{.77f,.744f},{post,.745f},
        {hinge,.729f},{1.644f,.648f},{2.12f,.499f},{nose,.437f}});
}

V3 hoodAt(float x,float v) {
    const float h=section(x,{{hinge,.759f},{1.465f,.724f},{1.866f,.645f},{2.18f,.537f},{nose,.456f}});
    const float ridge=.023f*smooth(.22f,.05f,v)*smooth(hinge,1.7f,x);
    return station(x,edge(x)*v,lerp(h,belt(x),v*v)+ridge);
}

V3 deck(float x,float v) {
    const float h=section(x,{{tail,.737f},{-1.735f,.811f},{-1.48f,.894f},{-1.15f,.981f},{sail,1.039f}});
    return station(x,v*edge(x),lerp(h,belt(x),smooth(.27f,1.f,v)));
}

V3 haunch(float x,float v) {
    const float z=shoulder(x);
    const float inside=x>=hinge?hoodAt(x,1).z:x<=sail?deck(x,1).z:belt(x);
    const float crest=.047f+.026f*smooth(.89f,1.52f,x)*smooth(nose,1.837f,x);
    const float height=section(v,{{0,inside},{.16f,lerp(inside,z,.13f)+.008f},
        {.46f,lerp(inside,z,.69f)+crest*.92f},{.713f,z+crest},{.9f,z+crest*.71f},{1,z}});
    return station(x,lerp(edge(x),breadth(x),v),height);
}

float sill(float x) {
    return section(x,{{tail,.384f},{-1.79f,.195f},{-1.01f,.191f},{-.61f,.248f},
        {.28f,.151f},{1.01f,.159f},{1.78f,.165f},{nose,.213f}});
}

V3 sideAt(float x,float z) {
    const float t=sat((z-sill(x))/(shoulder(x)-sill(x)));
    const float door=smooth(-1.06f,-.62f,x)*smooth(1.06f,.74f,x);
    const float indent=section(t,{{0,.052f},{.31f,.067f},{.67f,.015f},{.89f,0},{1,0}});
    return station(x,breadth(x)-(.024f*(1-t)+door*indent),z);
}

void arch(Geo g,Mat paint,bool front) {
    const float hub=front?axle:-axle, radius=front?.374f:.397f;
    const float base=front?.382f:.408f, inner=front?.512f:.627f;
    const auto rim=[&](float u) {
        return sideAt(hub-radius*std::cos(Pi*u),base+radius*std::sin(Pi*u));
    };
    skin(g,paint,30,4,[&](float u,float v) {
        V3 a=rim(u);
        return sideAt(a.x,lerp(a.z,shoulder(a.x),v));
    },true);
    const auto inside=[&](V3 a,float v) {
        a.y=lerp(a.y,inner,v);
        if(front) a.z-=.49f*(a.z-base)*smooth(.69f,inner,a.y);
        return a;
    };
    skin(g,paint,30,1,[&](float u,float v){return inside(rim(u),v*.038f);});
    skin(g,liner,30,front?5:1,[&](float u,float v){return inside(rim(u),lerp(.038f,1.f,v));});
    for(int i=0;i<30;++i)
        g.tri({hub,inner,base},inside(rim(i/30.f),1),inside(rim((i+1)/30.f),1),liner);
    for(float sign:{-1.f,1.f}) {
        const float x=hub+sign*radius;
        skin(g,liner,3,1,[&](float u,float v){return inside(sideAt(x,lerp(sill(x),base,u)),v);},sign>0);
    }
    g.quad({hub-radius,inner,floorZ},{hub-radius,inner,base},{hub+radius,inner,base},{hub+radius,inner,floorZ},liner);
    g.quad({hub-radius,0,floorZ},{hub-radius,inner,floorZ},{hub+radius,inner,floorZ},{hub+radius,0,floorZ},carbon);
}

void shell(Geo g,Mat paint) {
    arch(g,paint,true);
    arch(g,paint,false);
    const auto flank=[&](float a,float b,int n) {
        skin(g,paint,n,7,[&](float u,float v) {
            float x=lerp(a,b,u);
            return sideAt(x,lerp(sill(x),shoulder(x),v));
        },true);
        skin(g,carbon,n,2,[&](float u,float v) {
            float x=lerp(a,b,u);
            V3 lip=sideAt(x,sill(x));
            return lerp(V3{lip.x,lip.y+.018f,floorZ},lip,v);
        },true);
        skin(g,black,n,a>axle?9:3,[&](float u,float v) {
            float x=lerp(a,b,u);
            const float y=sideAt(x,sill(x)).y;
            return station(x,y*v,floorZ)+lateral*(.018f*v);
        },true);
    };
    flank(tail,-axle-.397f,6);
    flank(-axle+.397f,axle-.374f,32);
    flank(axle+.374f,nose,12);
    const auto panel=[&](float a,float b,int n) {
        skin(g,paint,n,10,[&](float u,float v){return haunch(lerp(a,b,u),v);});
    };
    panel(tail,sail,19);
    panel(sail,post,25);
    panel(post,hinge,5);
    panel(hinge,nose,25);
}

V3 roofAt(float u,float v) {
    return {lerp(-.475f,.355f-.11f*v*v,u),
            v*(.542f+.033f*u+.016f*std::sin(Pi*u)),
            1.169f-.04f*(2*u-1)*(2*u-1)-.049f*v*v*v};
}

V3 windscreen(float u,float v) {
    V3 foot{hinge-.21f*v*v,.711f*v,.759f-.014f*v*v};
    return lerp(foot,roofAt(1,v),u)+Up*(u*(1-u)*.148f);
}

V3 sidePane(float u,float v) {
    float x=lerp(sail,post,u);
    V3 p=lerp(V3{x,edge(x),belt(x)},roofAt(u,1),v);
    const float rise=v*(1-v);
    return p+Up*(rise*lerp(.03f,.148f,u))+lateral*(rise*.146f*std::sin(Pi*u));
}

V3 rearPane(float u,float v) {
    return lerp(deck(sail,v),roofAt(0,v),u)+Up*(u*(1-u)*.03f);
}

void cabinSkin(Geo g,Mat paint) {
    const auto trim=[&](auto surface,Mat m,float a,float b,float c,float d,int n,int k,bool reverse) {
        skin(g,m,n,k,[&](float u,float v){return surface(lerp(a,b,u),lerp(c,d,v));},reverse);
    };
    const Mat tint=glass(0x162b3b,.36f);
    trim(windscreen,tint,.052f,.965f,0,.953f,12,16,true);
    trim(windscreen,black,0,.052f,0,.953f,2,16,true);
    trim(windscreen,gasket,.965f,1,0,.953f,1,16,true);
    trim(windscreen,carbon,0,1,.953f,1,13,2,true);
    trim(roofAt,carbon,0,1,0,1,12,12,false);
    trim(rearPane,carbon,0,1,0,1,6,12,false);
    trim(sidePane,tint,.044f,.958f,.068f,.928f,18,10,true);
    trim(sidePane,carbon,0,.044f,0,1,2,10,true);
    trim(sidePane,black,.958f,1,0,1,2,10,true);
    trim(sidePane,carbon,.044f,.958f,0,.068f,18,1,true);
    trim(sidePane,gasket,.044f,.958f,.928f,1,18,1,true);
    trace(g,black,15,[](float v){return windscreen(v,.953f);},.008f);
    trace(g,black,12,[](float v){return sidePane(.245f+.042f*v,v);},.009f);
    trace(g,gasket,14,[](float u){return sidePane(u,.067f);},.006f);
    trace(g,gasket,14,[](float u){return roofAt(u,.907f);},.004f);
    trace(g,paint,12,[](float u){return roofAt(u,1);},.009f);
    trace(g,gasket,12,[](float v){return roofAt(.284f,.9f*v);},.004f);
    // Fill the two curved wedges under the wraparound screen.
    skin(g,carbon,14,4,[](float u,float v) {
        return lerp(windscreen(0,.8125f*u),hoodAt(hinge,u),v);
    },true);
    skin(g,paint,5,4,[](float u,float v) {
        return lerp(windscreen(0,lerp(.8125f,1.f,u)),haunch(lerp(hinge,post,u),0),v);
    },true);
    for(float w:{0.f,.073f}) {
        skin(g,w==0?white:cobalt,12,1,[&](float u,float v) {
            return roofAt(u,w+v*(w==0?.056f:.014f))+Up*.0017f;
        });
    }
}

void mirrorPod(Geo g) {
    const auto stem=[](float u) {
        return bezier(haunch(1.39f,.563f),{1.395f,.802f,.954f},
                      {1.282f,.895f,1.006f},{1.21f,1.005f,1.008f},u);
    };
    g.ellipsoid(stem(0),{.055f,.029f,.02f},black,10,4);
    for(int i=0;i<10;++i) {
        float u=i*.1f;
        g.cone(stem(u),stem(u+.1f),.014f-.007f*u,.0133f-.007f*u,carbon,7,false);
    }
    // A leaf section, pointed at the outer end and rolled under the mirror.
    const auto bowl=[](float u,float a) {
        const float r=std::sqrt(1-.997f*u*u), c=std::cos(a)*r, h=std::sin(a)*r;
        return V3{1.172f+.139f*u+.029f*c,1.085f+.107f*c,1.002f+.049f*h+.016f*c*c};
    };
    for(int i=0;i<2;++i)
        skin(g,i?carbon:twill,8,9,[&](float u,float v){return bowl(u,Pi*(i+v));},true);
    skin(g,black,18,1,[&](float u,float v) {
        const V3 p=bowl(0,Tau*u);
        return lerp(p,lerp(p,V3{1.167f,1.085f,1.002f},.115f),v);
    },true);
    skin(g,glass(0x829cac,.85f),18,3,[&](float u,float v) {
        return lerp(bowl(0,Tau*u),V3{1.167f,1.085f,1.002f},lerp(.115f,1.f,v));
    },true);
}

void doors(Geo g,Mat paint) {
    const auto seam=[](bool front,float v) {
        float x=front?lerp(.891f,post,v):lerp(-.085f,-.342f,v)+.04f*std::sin(Pi*v);
        return sideAt(x,lerp(sill(x),shoulder(x),v));
    };
    for(bool front:{true,false}) {
        trace(g,gasket,13,[&](float v){return seam(front,v);},.0037f);
        trace(g,gasket,10,[&](float v){return haunch(front?post:-.342f,v);},.0036f);
    }
    const V3 handle=seam(false,.785f);
    g.ellipsoid(handle,{.031f,.012f,.043f},black,10,5);
    g.ellipsoid(handle+lateral*.009f,{.024f,.009f,.031f},alloy,10,5);
    // Scalloped air outlet aft of the front wheel.
    const auto vent=[](float u,float v) {
        float x=lerp(.692f+.073f*v,.95f-.048f*v,u);
        return sideAt(x,lerp(sill(x),.498f+.093f*u,v))+lateral*(.006f+.019f*u);
    };
    skin(g,voidMat,7,6,vent,true);
    skin(g,carbon,7,4,[&](float u,float v) {
        V3 p=vent(.57f*u,v);
        return p+lateral*(.029f*std::sin(u*Pi*.8f));
    },true);
    for(float v:{.611f,.686f}) {
        g.beam(vent(.19f,v)+lateral*.024f,vent(1,v)+lateral*.024f,.033f,.011f,carbon);
    }
    g.beam(vent(.3f,.69f)+lateral*.045f,vent(.94f,.69f)+lateral*.045f,.007f,.006f,alloy);
    const auto scoop=[](float u,float v) {
        const float x=-.494f-.207f*v-.113f*u+.065f*v*v;
        return haunch(x,v)+Up*(.006f+.027f*std::sin(Pi*v)*u);
    };
    skin(g,voidMat,3,12,scoop,true);
    trace(g,carbon,12,[&](float v){return scoop(1,v);},.012f);
    trace(g,paint,12,[&](float v){return scoop(.16f,v);},.007f);
    // The outer sill rolls up into a pair of rear tire deflectors.
    const auto skirt=[](float x,float v) {
        V3 p=sideAt(x,sill(x));
        const float height=.025f+.105f*smooth(-.27f,-.73f,x)+.046f*smooth(.36f,.91f,x);
        return lerp(p, V3{x,breadth(x)+.021f,floorZ+height},v);
    };
    skin(g,carbon,26,3,[&](float u,float v){return skirt(lerp(-.994f,1.018f,u),v);});
    skin(g,twill,26,2,[&](float u,float v) {
        V3 p=skirt(lerp(-.994f,1.018f,u),1);
        return lerp(V3{p.x,p.y-.034f,.112f},p,v);
    },true);
    for(int i=0;i<2;++i) {
        V3 p=skirt(-.301f-i*.057f,1);
        g.beam(p,p+V3{.147f,-.032f,.089f},.014f,.026f,twill);
    }
    mirrorPod(g);
}

void frontLid(Geo g) {
    skin(g,carbon,23,14,[](float u,float v){return hoodAt(lerp(hinge,nose,u),v);});
    // Tapered air brakes framing the central painted spear.
    const auto flap=[](float u,float v) {
        const float x=lerp(1.854f+.078f*v,nose-.012f,u);
        const float y=lerp(lerp(.409f,.155f,u),.984f,v);
        return hoodAt(x,y)+Up*(.005f+.024f*(1-u)*v);
    };
    skin(g,twill,10,8,flap);
    for(float k:{0.f,1.f}) {
        trace(g,gasket,10,[&](float t){return flap(t,k);},.004f);
        trace(g,black,9,[&](float t){return flap(k,t);},.005f);
    }
    skin(g,black,9,1,[&](float u,float v){return flap(0,u)-Up*(.032f*v);});
    skin(g,carbon,9,1,[&](float u,float v){return flap(u,1)-Up*(.03f*v);});
    const auto stripe=[](float u,float v) {
        const float span=(1-.13f*u)*smooth(1,.939f,u);
        return hoodAt(lerp(hinge,nose,u),v*span)+Up*.0028f;
    };
    skin(g,white,22,1,[&](float u,float v){return stripe(u,v*.055f);});
    skin(g,cobalt,22,1,[&](float u,float v){return stripe(u,.078f+.017f*v);});
    trace(g,gasket,22,[](float u){return hoodAt(lerp(hinge,nose,u),1);},.004f);
    skin(g,black,22,1,[](float u,float v){return hoodAt(lerp(hinge,nose,u),1)-Up*(.021f*v);});
    skin(g,black,13,1,[](float u,float v){return hoodAt(nose,u)-Up*(.021f*v);},true);
    skin(g,black,13,1,[](float u,float v){return hoodAt(hinge,u)-Up*(.021f*v);});
    // Reinforced inside face visible when the hood leaves the car.
    skin(g,black,14,6,[](float u,float v){return hoodAt(lerp(hinge,nose,u),v)-Up*.021f;},true);
}

void frontBay(Geo g) {
    const auto tray=[](float u,float v) {
        return V3{lerp(hinge,nose-.045f,u),v*.539f,.371f+.143f*(1-u)};
    };
    skin(g,liner,6,3,tray);
    skin(g,black,14,1,[&](float u,float v){return lerp(tray(u,1),hoodAt(lerp(hinge,nose,u),1),v);},true);
    skin(g,carbon,8,1,[&](float u,float v){return lerp(tray(0,u),hoodAt(hinge,u),v);});
    for(int i=0;i<6;++i)
        g.beam(tray(.714f,.1f+i*.15f),tray(.968f,.1f+i*.15f),.046f,.034f,meshWire);
    g.tube(tray(.304f,.659f),tray(.304f,.659f)+Up*.072f,.061f,alloy,12);
    g.beam(tray(.081f,.08f),tray(.671f,.924f),.029f,.052f,carbon);
}

void projectors(Geo g) {
    // Two independent pear-shaped buckets per fender, each with a small lower optic.
    for(int i=0;i<2;++i) {
        const float y=.687f+.127f*i;
        const auto seat=[&](float x,float offset) {
            return haunch(x,(y+offset-edge(x))/(breadth(x)-edge(x)));
        };
        const auto pod=[&](float u,float v) {
            const float c=std::cos(Tau*u), s=std::sin(Tau*u);
            const float x=2.105f+.236f*c*v-.021f*i;
            const float taper=.057f*s*(1-.216f*c);
            return seat(x,(taper+(.006f-.014f*i)*c)*v)+Up*(.011f+.026f*(1-v*v));
        };
        skin(g,black,24,5,pod,true);
        skin(g,alloy,24,1,[&](float u,float v){return pod(u,1-.074f*v)+Up*.002f;});
        skin(g,twill,24,1,[&](float u,float v){return pod(u,.926f-.134f*v)+Up*.002f;});
        skin(g,gasket,24,1,[&](float u,float v){return pod(u,1)-Up*(.014f*v);},true);
        const V3 axis=unit(V3{1,.075f,.54f});
        const V3 p=i?seat(2.094f,0)+V3{.026f,0,.043f}:V3{2.073f,.687f,.644f};
        g.cone(p-axis*.081f,p,.051f,.047f,black,16);
        g.torus(p,axis,.042f,.004f,alloy,16,5);
        g.cone(p,p+axis*.009f,.037f,.028f,glass(0x355675),16);
        g.cone(p+axis*.009f,p+axis*.015f,.025f,.016f,dipped,14);
        const V3 lower=seat(2.235f-.021f*i,.004f-.009f*i)+V3{.018f,0,.033f};
        g.cone(lower-axis*.037f,lower,.035f,.032f,black,14);
        g.cone(lower,lower+axis*.006f,.029f,.017f,alloy,14,false);
        g.tube(lower+axis*.006f,lower+axis*.01f,.017f,i?lit(0xff8821,1.4f):dipped,12);
    }
    g.ellipsoid(sideAt(2.138f,.501f)+lateral*.005f,{.057f,.011f,.017f},black,12,5);
}

// Diamond screen strips sit behind the intake lip.
template<class Point>
void screenMesh(Geo g,Point at,int n,int rows) {
    for(int i=0;i<n;++i) for(int j=0;j<rows;++j) {
        const float a=float(i)/n,b=float(i+1)/n,c=float(j)/rows,d=float(j+1)/rows;
        for(bool rising:{false,true}) {
            const float z0=rising?c:d,z1=rising?d:c;
            const V3 p=at(a,z0),q=at(b,z1);
            const V3 h=Up*.0017f;
            g.quad(p-h,q-h,q+h,p+h,meshWire);
        }
    }
}

V3 apron(float y,float z) {
    V3 p=station(nose,y,z);
    p.x+=.051f*smooth(.474f,.25f,z);
    return p;
}

void frontMask(Geo g,Mat paint) {
    const auto grille=[](float u,float v) {
        const float y=u*(.478f+.313f*smooth(0,.74f,v)-.043f*smooth(.78f,1,v));
        return apron(y,lerp(.145f,.337f-.027f*smooth(.6f,1,u),v));
    };
    const auto top=[](float y) {
        return y<edge(nose)?hoodAt(nose,y/edge(nose)):haunch(nose,(y-edge(nose))/(breadth(nose)-edge(nose)));
    };
    skin(g,paint,21,5,[&](float u,float v) {
        V3 a=grille(u,1);
        return lerp(a,top(a.y),v)+ahead*(.065f*v*(1-v));
    });
    skin(g,paint,12,6,[&](float u,float v) {
        V3 a=grille(1,u), b=sideAt(nose,lerp(sill(nose),shoulder(nose),u*.48f));
        return lerp(a,b,v)+ahead*(.086f*v*(1-v));
    },true);
    skin(g,paint,8,5,[&](float u,float v) {
        const V3 a=grille(1,1);
        V3 b=sideAt(nose,lerp(sill(nose),shoulder(nose),.48f));
        return lerp(lerp(a,b,u)+ahead*(.086f*u*(1-u)),top(lerp(a.y,breadth(nose),u)),v);
    });
    trace(g,gasket,23,[&](float u){return top(u*breadth(nose));},.0037f);
    const auto radiator=[&](float u,float v){return grille(u,v)-ahead*.084f;};
    skin(g,voidMat,15,7,radiator);
    screenMesh(g,[&](float u,float v){return radiator(u,v)+ahead*.008f;},18,4);
    for(float k:{0.f,1.f})
        skin(g,carbon,18,1,[&](float u,float v){return grille(u,k)-ahead*(.084f*v);},k>0);
    skin(g,black,10,2,[&](float u,float v){return grille(1,u)-ahead*(.084f*v);});
    g.beam(grille(.19f,0),grille(.076f,1),.023f,.058f,carbon);
    skin(g,paint,6,3,[&](float u,float v) {
        return lerp(grille(u*.102f,1),top(u*.088f),v)+ahead*(.019f*(1-u));
    });
    // A separate lower air passage lives under the taper at each end of the grille.
    const auto duct=[](float u,float v) {
        return apron(lerp(.492f+.09f*v,.889f,u),lerp(.121f,.233f-.016f*u,v))+ahead*.039f;
    };
    skin(g,voidMat,9,3,duct);
    skin(g,carbon,10,2,[&](float u,float v){return duct(u,1)+ahead*(.036f*v);},true);
    trace(g,alloy,8,[&](float u){return duct(u*.63f,1)+ahead*.044f;},.014f);
    for(int i=0;i<7;++i)
        g.ellipsoid(duct(.063f+.083f*i,1)+ahead*.056f,{.007f,.009f,.009f},dipped,6,3);
    const auto lip=[](float u,float v) {
        const float y=.997f*v;
        return V3{lerp(1.82f,2.55f-.25f*y*y-.22f*smooth(.77f,.997f,y),u),y,
                  .112f+.025f*smooth(.85f,1,v)+.025f*smooth(.7f,0,v)*u};
    };
    for(float h:{0.f,-.021f})
        skin(g,carbon,5,22,[&](float u,float v){return lip(u,v)+Up*h;},h<0);
    skin(g,twill,22,1,[&](float u,float v){return lip(1,u)-Up*(.021f*v);},true);
    skin(g,carbon,6,2,[&](float u,float v){return lip(u,1)+Up*(v*(.113f*u+.012f));},true);
    for(int i=0;i<2;++i) {
        skin(g,carbon,9,2,[&](float u,float v) {
            V3 p=sideAt(lerp(1.859f,2.39f,u),.314f-.064f*u+.064f*i);
            return p+lateral*(.073f*std::sin(Pi*u)*v)+Up*(.028f*v);
        });
    }
}

V3 tailPoint(float y,float z) {
    return station(tail,y,z)-ahead*(.026f-.032f*smooth(.47f,.315f,z));
}

V3 outlet(float u,float v) {
    const float y=lerp(.148f+.024f*v,.73f-.066f*v,u);
    const float bottom=.492f+.112f*u*u;
    return tailPoint(y,lerp(bottom,.685f+.039f*std::sin(Pi*u)-.048f*u*u,v));
}

void stern(Geo g,Mat paint) {
    const auto top=[](float y) {
        return y<edge(tail)?deck(tail,y/edge(tail)):haunch(tail,(y-edge(tail))/(breadth(tail)-edge(tail)));
    };
    const auto lower=[](float y){return tailPoint(y,.339f+.047f*smooth(.349f,.95f,y));};
    skin(g,carbon,15,3,[&](float u,float v) {
        V3 p=outlet(u,1);
        return lerp(p,top(p.y),v);
    },true);
    skin(g,carbon,15,4,[&](float u,float v) {
        V3 p=outlet(u,0);
        return lerp(lower(p.y),p,v)-ahead*(.035f*v*(1-v));
    },true);
    skin(g,voidMat,5,4,[&](float u,float v) {
        V3 p=outlet(0,v);
        return V3{p.x+.079f*v*(1-u),p.y*u,p.z+.047f*v*(1-u)};
    },true);
    skin(g,carbon,5,2,[&](float u,float v){return lerp(lower(u*.148f),outlet(0,0)-lateral*(.148f*(1-u)),v);},true);
    skin(g,carbon,5,3,[&](float u,float v) {
        return lerp(outlet(0,1)+V3{.079f,-.172f,.047f}*(1-u),top(u*.172f),v);
    },true);
    const auto returnEdge=[&](float v) {
        if(v<.5f) return lerp(lower(.73f),outlet(1,0),v*2);
        if(v<.75f) return outlet(1,v*4-2);
        return lerp(outlet(1,1),top(.664f),v*4-3);
    };
    skin(g,paint,9,12,[&](float u,float v) {
        V3 a=returnEdge(v);
        V3 b=sideAt(tail,lerp(sill(tail),shoulder(tail),v));
        return lerp(a,b,u)+Up*(smooth(.75f,1,v)*(top(lerp(.664f,breadth(tail),u)).z-
            lerp(top(.664f).z,shoulder(tail),u)));
    },true);
    const auto gauze=[](float u,float v){return outlet(u,v)+ahead*.046f;};
    skin(g,voidMat,12,4,gauze,true);
    screenMesh(g,[&](float u,float v){return gauze(1-u,v)-ahead*.009f;},14,3);
    for(float end:{0.f,1.f}) {
        skin(g,black,12,1,[&](float u,float v){return outlet(u,end)+ahead*(.046f*v);},end==0);
        skin(g,black,6,1,[&](float u,float v){return outlet(end,u)+ahead*(.046f*v);},end==1);
        trace(g,twill,12,[&](float u){return outlet(u,end);},.009f);
        trace(g,twill,5,[&](float u){return outlet(end,u);},.011f);
    }
    g.beam({-2.018f,.007f,.487f},{-2.016f,.185f,.487f},.023f,.012f,alloy);
    for(float z:{.546f,.669f}) {
        const V3 lip{-2.052f,.063f,z};
        g.cone(lip+ahead*.173f,lip,.051f,.06f,steel(0x786462,.31f),19,false);
        g.tube(lip+ahead*.073f,lip,.054f,black,19,false);
        g.tube(lip+ahead*.072f,lip+ahead*.069f,.056f,voidMat,19);
        g.torus(lip+ahead*.002f,ahead,.057f,.0034f,bronze,19,5);
    }
}

constexpr V3 lenses[]{{-1.97f,.813f,.753f},{-1.991f,.681f,.731f},{-1.968f,.835f,.623f}};

void tailPods(Geo g) {
    // Rounded triangular recess, with three individually sleeved lights.
    const auto surround=[](float u,float v) {
        const float y=lerp(.642f+.173f*(1-v)*(1-v),.903f-.052f*v,u);
        return tailPoint(y,lerp(.538f+.051f*u,.794f+.037f*std::sin(u*Pi),v))-ahead*.013f;
    };
    skin(g,black,8,6,surround,true);
    for(V3 p:lenses) {
        g.cone(p+ahead*.123f,p,.074f,.066f,carbon,18);
        g.torus(p,ahead,.06f,.005f,meshWire,18,5);
        g.tube(p,p-ahead*.006f,.055f,ruby,18);
        g.torus(p-ahead*.008f,ahead,.047f,.005f,lit(0xff2419,2.15f),18,5);
    }
    const V3 reflector=sideAt(-1.889f,.488f);
    g.ellipsoid(reflector,{.056f,.011f,.024f},black,10,5);
    g.ellipsoid(reflector+lateral*.006f,{.047f,.009f,.017f},ruby,10,5);
}

void diffuser(Geo g) {
    const auto ramp=[](float u,float v) {
        return V3{lerp(-1.818f,-2.02f+.114f*v*v,u),.959f*v,
                  .137f+.119f*u*u+.018f*v*v};
    };
    skin(g,carbon,7,13,ramp,true);
    skin(g,voidMat,14,3,[&](float u,float v) {
        return lerp(ramp(1,u),tailPoint(.959f*u,.339f+.047f*smooth(.349f,.95f,.959f*u)),v);
    },true);
    for(float k:{.114f,.329f,.548f,.765f,.954f}) {
        const auto vane=[&](float u,float v) {
            const float depth=.217f-.121f*u+.051f*std::sin(Pi*u);
            const float y=k+.012f*u;
            const V3 p=tailPoint(y,k>.71f?.379f:.348f)+ahead*(depth*(1-v)-.012f);
            const float z=.099f+.24f*u+.047f*smooth(.68f,.98f,k)*u;
            return V3{p.x+.046f*(1-u)*(1-u),y,z};
        };
        for(float sign:{-1.f,1.f})
            skin(g,carbon,6,2,[&](float u,float v){return vane(u,v)+lateral*(.007f*sign);},sign>0);
        skin(g,twill,6,1,[&](float u,float v){return vane(u,1)+lateral*(.014f*v-.007f);});
    }
    const auto vent=[](float u,float v) {
        return tailPoint(.773f+.172f*u,.235f+.135f*v)-ahead*.011f;
    };
    skin(g,black,6,2,vent,true);
    screenMesh(g,[&](float u,float v){return vent(1-u,v)-ahead*.005f;},6,3);
    trace(g,twill,5,[&](float u){return vent(u,0);},.011f);
}

void rearAero(Geo g) {
    skin(g,carbon,20,13,[](float u,float v){return deck(lerp(tail,sail,u),v);});
    trace(g,gasket,18,[](float u){return deck(lerp(tail,sail,u),1);},.005f);
    // The dark engine cover stays opaque when Fleet opens the cockpit glass.
    const auto cover=[](float u,float v) {
        return deck(lerp(-1.642f,sail-.021f,u),lerp(.123f,.653f,v)) + Up*.005f;
    };
    skin(g,Mat{0x101b21,.115f,.52f},12,6,cover);
    for(int i=0;i<5;++i) {
        float a=i*.109f+.086f;
        trace(g,twill,5,[&](float v){return cover(a,v)+Up*.005f;},.009f);
    }
    for(float k:{0.f,1.f}) {
        trace(g,black,11,[&](float u){return cover(u,k);},.008f);
        trace(g,black,6,[&](float v){return cover(k,v);},.007f);
    }
    const auto flap=[](float u,float v) {
        const float x=lerp(tail+.006f,-1.705f+.049f*v,u);
        return deck(x,lerp(.291f+.056f*u,.958f,v))+Up*(.009f+.064f*(1-u));
    };
    skin(g,twill,6,8,flap);
    skin(g,black,9,1,[&](float u,float v){return flap(0,u)-Up*(v*.013f);});
    for(float k:{0.f,1.f})
        skin(g,carbon,6,1,[&](float u,float v){return flap(u,k)-Up*(v*.012f);},k==0);
    // Outer pylons lean back and twist into the tips of the fixed airfoil.
    const auto tower=[](float u,float v) {
        V3 a=bezier({-1.655f,.788f,.867f},{-1.76f,.766f,1.031f},
                    {-1.828f,.773f,1.083f},{-2.011f,.819f,1.103f},u);
        return a+V3{(.174f+.057f*u)*v,.022f*std::sin(Pi*v),-.051f*u*v};
    };
    for(float offset:{-.015f,.015f})
        skin(g,carbon,9,5,[&](float u,float v){return tower(u,v)+lateral*offset;},offset<0);
    for(float side:{0.f,1.f})
        skin(g,twill,9,1,[&](float u,float v){return tower(u,side)+lateral*(.03f*v-.015f);},side>0);
    const auto wing=[](float u,float v) {
        return V3{-2.031f+.235f*u+.026f*v*v,.839f*v,
                  1.09f-.064f*u+.028f*v*v-.017f*std::sin(Pi*u)};
    };
    for(float sign:{-1.f,1.f})
        skin(g,carbon,7,13,[&](float u,float v) {
            return wing(u,v)+Up*(sign*(.009f+.014f*std::sin(Pi*u)));
        },sign<0);
    skin(g,twill,11,1,[&](float u,float v){return wing(1,u)+Up*(.018f*v-.009f);});
    // Stagger the two rows of exposed carbon at the trailing edge.
    for(int i=0;i<80;++i) for(int row=0;row<2;++row) {
        const auto tow=[&](int u,int v) {
            const float t=(i+u)/80.f;
            return wing(0,t)+Up*(.009f*(row+v-1));
        };
        g.quad(tow(0,0),tow(0,1),tow(1,1),tow(1,0),((i+row)%4<2)?twill:carbon);
    }
    skin(g,black,7,1,[&](float u,float v) {
        return wing(u,1)+Up*((v*2-1)*(.009f+.014f*std::sin(Pi*u)));
    },true);
    g.ellipsoid({-1.899f,.833f,1.095f},{.157f,.016f,.049f},carbon,14,6);
}

} // namespace

void huayra(Geo g,const Spec& s,Mesh* hood) {
    Mesh body,panel;
    Geo half{body};
    const Mat paint=lacquer(s.color);
    shell(half,paint);
    cabinSkin(half,paint);
    doors(half,paint);
    frontMask(half,paint);
    projectors(half);
    if(hood) frontBay(half);
    frontLid({panel});
    rearAero(half);
    stern(half,paint);
    tailPods(half);
    diffuser(half);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,panel);
    g.beam({-2.018f,-.188f,.42f},{-2.018f,.188f,.42f},.022f,.145f,carbon);
    g.tube({-2.002f,0,.245f},{-2.034f,0,.245f},.047f,carbon,16);
    g.torus({-2.034f,0,.245f},ahead,.037f,.004f,alloy,16,4);
    g.tube({-2.034f,0,.245f},{-2.041f,0,.245f},.032f,ruby,16);
    trace(g,black,13,[](float u){return windscreen(.063f+.068f*u,.827f*u)+Up*.009f;},.008f);
    g.beam(windscreen(.028f,.03f),windscreen(.093f,.467f)+Up*.016f,.015f,.009f,carbon);
}

void huayraLamps(Geo g,Mat brake,bool reversing) {
    const Mat reverse=reversing?lit(0xfff7e9,5.f):Mat{0x6c6968,.27f,.34f};
    for(float sign:{-1.f,1.f}) {
        for(int i=0;i<3;++i) {
            V3 p=lenses[i]-ahead*.009f;
            p.y*=sign;
            for(int j=0;j<8;++j) {
                const V2 ray=dir(Tau*j/8);
            const V3 r{0,ray.x,ray.y}, t{0,-ray.y,ray.x};
            const V3 led=p+r*.031f;
            g.quad(led+r*.011f,led-t*.011f,led-r*.011f,led+t*.011f,brake);
            }
            g.tube(p,p-ahead*.003f,.016f,i==2?reverse:brake,10);
        }
    }
    g.beam({-2.034f,-.153f,1.09f},{-2.034f,.153f,1.09f},.008f,.012f,brake);
    g.tube({-2.041f,0,.245f},{-2.044f,0,.245f},.025f,brake,14);
}

} // namespace night

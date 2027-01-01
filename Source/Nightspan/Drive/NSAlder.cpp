#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat basalt{0x292e30,.54f,.08f}, dark{0x101518,.27f,.22f}, well{0x080b0d,.87f};
constexpr Mat gasket=rubber(0x131719), nickel=steel(0xa5afae,.36f), gunmetal=steel(0x535f62,.42f);
constexpr Mat ruby{0x620915,.2f,.28f}, running=lit(0xf71a11,2.7f), white=lit(0xe7f5ff,4.8f);
constexpr V3 along{1,0,0}, out{0,1,0};
constexpr float tail=-2.275f, nose=2.205f, axle=1.335f, spring=.411f, cut=.404f, flare=.454f;
constexpr float hatch=-2.10f, cowl=.702f, hinge=.761f, latch=2.111f;
constexpr float frontTrim=.59f, rearTrim=.56f;

// The ends roll back in plan, with a deeper turn at the outboard corners of the lamps.
V3 station(float x,float y,float z) {
    if(x>1.79f) {
        const float rake=section(z,{{.24f,.105f},{.409f,.016f},{.56f,.013f},{.782f,.032f},{.91f,.076f}});
        // Ease into the short overhang without doubling back at the lower corners.
        const float t=(x-1.79f)/(nose-1.79f);
        x-=1.12f*t*t/(t+.12f)*(.243f*y*y+.068f*smooth(.68f,.842f,y)+rake);
    } else if(x<-1.79f) {
        const float rake=section(z,{{.25f,.097f},{.43f,.012f},{.54f,.009f},{.63f,.047f},
            {.73f,.069f},{.83f,.06f},{.965f,.048f},{1.1f,.086f}});
        x+=smooth(-1.79f,tail,x)*(.136f*y*y+.079f*smooth(.708f,.849f,y)+rake);
    }
    return {x,y,z};
}

float width(float x) {
    return section(x,{{tail,.841f},{-2.01f,.869f},{-axle,.884f},{-.86f,.879f},
        {-.32f,.871f},{.45f,.865f},{.91f,.879f},{axle,.884f},{1.86f,.876f},{nose,.837f}});
}

float shoulder(float x) {
    return section(x,{{tail,1.045f},{hatch,1.060f},{-1.65f,1.072f},{-.95f,1.021f},
        {-.25f,.977f},{cowl,.960f},{axle,.962f},{1.74f,.933f},{nose,.859f}});
}

float floorZ(float x) {
    return .234f+.065f*smooth(-1.76f,tail,x)+.026f*smooth(1.78f,nose,x);
}

V3 flank(float x,float z) {
    float t=sat((z-floorZ(x))/(shoulder(x)-floorZ(x)));
    const float tuck=section(t,{{0,.047f},{.083f,.011f},{.169f,.007f},{.24f,.027f},
        {.36f,.019f},{.61f,.011f},{.843f,0},{.915f,.009f},{.945f,.001f},{1,0}});
    return station(x,width(x)-tuck,z);
}

template<class Path>
void welt(Geo g,Mat m,int count,float radius,Path path) {
    V3 a=path(0.f);
    for(int i=1;i<=count;++i) {
        V3 b=path(float(i)/count);
        g.tube(a,b,radius,m,5,false);
        a=b;
    }
}

void wheelHouse(Geo g,Mat paint,float hub) {
    const float depth=hub>0?.431f:.595f;
    const auto arch=[&](float u,float v) {
        const float x=hub-lerp(cut,flare,v)*std::cos(Pi*u);
        const float z=spring+lerp(.406f,.462f,v)*std::sin(Pi*u);
        V3 p=flank(x,z);
        p.y=lerp(.896f,p.y,smooth(.50f,1,v))+.004f*std::sin(Pi*v);
        return p;
    };
    skin(g,basalt,36,6,arch,true);
    skin(g,paint,36,14,[&](float u,float v) {
        const float x=hub-flare*std::cos(Pi*u);
        return flank(x,lerp(arch(u,1).z,shoulder(x),v));
    },true);
    const auto lining=[&](float u,float v) {
        V3 p=arch(u,0);
        p.y=lerp(p.y,depth,v);
        return p;
    };
    skin(g,well,36,1,lining);
    const V3 center{hub,depth,spring};
    for(int i=0;i<36;++i) g.tri(center,lining(i/36.f,1),lining((i+1)/36.f,1),well);
    for(float end:{0.f,1.f}) {
        const auto leg=[&](float u,float v) {
            const V3 p=arch(end,u);
            const float z=lerp(floorZ(p.x),p.z,v);
            const float offset=p.y-flank(p.x,spring).y;
            const float y=flank(p.x,z).y+offset*smooth(0,1,v);
            return V3{p.x,std::min(.90f,y),z};
        };
        skin(g,basalt,6,5,leg,end>0);
        skin(g,well,5,1,[&](float u,float v) {
            const V3 p=leg(0,u);
            return lerp(p,{p.x,depth,p.z},v);
        },end>0);
        skin(g,well,6,1,[&](float u,float v) {
            const V3 p=leg(u,0);
            return lerp(p,{p.x,depth,p.z},v);
        },end==0);
    }
    skin(g,well,12,1,[&](float u,float v) {
        const float x=hub+flare*(2*u-1);
        return V3{x,depth*v,floorZ(x)};
    },true);
    g.quad({hub-cut,depth,floorZ(hub-cut)},{hub-cut,depth,spring},
           {hub+cut,depth,spring},{hub+cut,depth,floorZ(hub+cut)},well);
}

void sides(Geo g,Mat paint) {
    const auto panel=[&](float a,float b,int n) {
        for(bool low:{true,false}) skin(g,low?basalt:paint,n,low?5:14,[&](float u,float v) {
            const float x=lerp(a,b,u);
            const float trim=spring+(frontTrim-spring)*smooth(axle+flare,nose,x)
                                  +(rearTrim-spring)*smooth(-axle-flare,tail,x);
            return flank(x,low?lerp(floorZ(x),trim,v):lerp(trim,shoulder(x),v));
        },true);
        skin(g,well,n,10,[&](float u,float v) {
            const float x=lerp(a,b,u);
            return station(x,flank(x,floorZ(x)).y*v,floorZ(x));
        },true);
    };
    panel(tail,-axle-flare,12);
    panel(-axle+flare,axle-flare,24);
    panel(axle+flare,nose,12);
    for(float hub:{-axle,axle}) wheelHouse(g,paint,hub);

    skin(g,gunmetal,20,3,[](float u,float v) {
        const float x=(2*u-1)*lerp(.80f,.868f,v), z=.284f+.044f*v+.023f*std::pow(2*u-1,4.f);
        return flank(x,z)+out*(.003f+.006f*std::sin(Pi*v));
    },true);
    welt(g,gasket,20,.004f,[](float u){return flank(lerp(-.882f,.882f,u),spring);});
    for(float x:{-.177f,.873f}) welt(g,gasket,18,.0036f,[&](float u) {
        return flank(x,lerp(spring,shoulder(x),u));
    });
    welt(g,gasket,16,.0036f,[](float u) {
        const float x=-.86f-.288f*smooth(0,1,u);
        return flank(x,lerp(.54f,shoulder(x),u));
    });
    welt(g,gasket,6,.0036f,[](float u){return flank(-.86f,lerp(spring,.54f,u));});
    for(float x:{-.937f,.006f}) {
        const V3 p=flank(x,shoulder(x)-.099f);
        g.ellipsoid(p,{.104f,.009f,.029f},dark,16,6);
        for(float d:{-1.f,1.f}) g.beam(p+along*(d*.082f),p+along*(d*.069f)+out*.024f,.023f,.021f,paint);
        g.ellipsoid(p+out*.021f,{.091f,.014f,.015f},paint,16,6);
        g.box(p+out*.035f+along*.051f,{.016f,.003f,.008f},gasket);
    }
}

float seam(float x) {
    return section(x,{{tail,.664f},{hatch,.724f},{-1.315f,.793f},{-.36f,.801f},
        {.45f,.799f},{cowl,.765f},{hinge,.636f},{1.45f,.596f},{latch,.48f},{nose,.452f}});
}

float crown(float x) {
    return section(x,{{tail,1.076f},{hatch,1.111f},{-1.57f,1.096f},{-.21f,1.039f},
        {cowl,1.054f},{hinge,1.053f},{1.02f,1.046f},{1.42f,1.001f},{1.82f,.951f},{latch,.894f},{nose,.886f}});
}

V3 deck(float x,float t) {
    const float fold=smooth(hinge,1.11f,x)*smooth(nose,1.917f,x);
    const float ridge=.77f-.19f*smooth(hinge,nose,x);
    const float drop=.022f-.012f*smooth(.41f,cowl,x)*smooth(1.29f,1.014f,x);
    const float h=crown(x)-drop*t*t+fold*(.021f*smooth(ridge-.19f,ridge,t)-.015f*smooth(ridge,ridge+.21f,t));
    return station(x,t*seam(x),h);
}

V3 shoulderTop(float x,float v) {
    const float y=lerp(seam(x),width(x),v);
    const float z=lerp(deck(x,1).z,shoulder(x),v*v*v)+.013f*std::sin(Pi*v);
    return station(x,y,z);
}

void shoulders(Geo g,Mat paint) {
    const auto wing=[&](float a,float b,int n) {
        skin(g,paint,n,7,[&](float u,float v){return shoulderTop(lerp(a,b,u),v);});
    };
    wing(tail,hatch,7);
    wing(hatch,cowl,48);
    wing(cowl,hinge,4);
    wing(hinge,nose,28);
    for(float x:{-1.148f,-.177f,.873f}) welt(g,gasket,7,.0036f,[&](float v){return shoulderTop(x,v);});
    skin(g,paint,7,18,[](float u,float v){return deck(lerp(tail,hatch,u),v);});
    skin(g,gasket,4,16,[](float u,float v){return deck(lerp(cowl,hinge,u),v);});
    skin(g,paint,5,16,[](float u,float v){return deck(lerp(latch,nose,u),v);});
    for(float a:{.23f,.53f}) for(int i=0;i<12;++i) {
        float y=a+.019f*i;
        g.beam(deck(.717f,y),deck(.747f,y),.007f,.006f,well);
    }
}

void bonnet(Geo g,Mat paint) {
    const auto top=[](float u,float v){return deck(lerp(hinge,latch,u),v);};
    const auto back=[&](float u,float v){return top(u,v)-Up*(.026f+.009f*(1-v*v)*std::sin(Pi*u));};
    skin(g,paint,26,22,top);
    skin(g,basalt,15,9,back,true);
    skin(g,gasket,26,1,[&](float u,float v){return lerp(top(u,1),back(u,1),v);});
    welt(g,gasket,26,.0038f,[&](float u){return top(u,1);});
    for(float end:{0.f,1.f}) {
        skin(g,gasket,22,1,[&](float u,float v){return lerp(top(end,u),back(end,u),v);},end>0);
        welt(g,gasket,22,.0035f,[&](float u){return top(end,u);});
        welt(g,dark,12,.011f,[&](float u){return back(.067f+.852f*u,lerp(.88f,.18f,end)+(end-.5f)*.63f*u);});
    }
}

void motor(Geo g) {
    const auto rim=[](float u,float v){return deck(lerp(hinge,latch,u),v);};
    const auto base=[](float u,float v){return V3{lerp(1.039f,1.931f,u),.426f*v,.514f};};
    for(float end:{0.f,1.f}) skin(g,basalt,16,4,[&](float u,float v) {
        return lerp(rim(end,u),base(end,u),v);
    },end==0);
    skin(g,basalt,23,6,[&](float u,float v){return lerp(rim(u,1),base(u,1),v);},true);
    skin(g,gasket,6,10,[](float u,float v){return deck(lerp(hinge,1.029f,u),v)-Up*.008f;});
    skin(g,well,2,2,base);
    welt(g,gasket,20,.014f,[&](float u){return rim(u,1)-Up*.019f;});
    g.box({1.391f,.192f,.656f},{.581f,.384f,.277f},gunmetal);
    g.box({1.358f,.154f,.832f},{.449f,.308f,.119f},dark);
    for(int i=0;i<5;++i) g.box({1.206f+.064f*i,.173f,.893f},{.023f,.221f,.015f},basalt);
    g.box({1.763f,.146f,.711f},{.176f,.292f,.211f},basalt);
    const V3 inlet{1.492f,.326f,.741f}, elbow{1.812f,.329f,.754f};
    g.tube(inlet,elbow,.041f,gasket,10);
    for(float t:{.19f,.81f}) g.tube(lerp(inlet,elbow,t),lerp(inlet,elbow,t+.04f),.044f,nickel,10,false);
    g.tube(elbow,elbow-out*.072f,.041f,gasket,10);
    g.tube({1.708f,.144f,.81f},{1.708f,.144f,.841f},.034f,Mat{0xe4aa37},10);
    g.beam({.85f,.368f,.844f},{1.12f,.368f,.914f},.061f,.045f,gunmetal);
    g.tube({1.12f,.398f,.734f},{1.12f,.398f,.927f},.073f,basalt,12);
    g.tube({1.12f,.398f,.927f},{1.12f,.398f,.942f},.025f,nickel,8);
    g.box({1.956f,.162f,.725f},{.064f,.324f,.215f},dark);
    for(int i=0;i<6;++i) g.box({1.956f,.027f+.054f*i,.833f},{.052f,.015f,.011f},gunmetal);
}

constexpr float rearHeader=-1.731f, frontHeader=.128f;

V3 roof(float x,float v) {
    const float u=sat((x-rearHeader)/(frontHeader-rearHeader));
    const float y=section(x,{{rearHeader,.598f},{-1.16f,.639f},{-.42f,.651f},{frontHeader,.637f}});
    const float top=section(x,{{rearHeader,1.513f},{-1.31f,1.548f},{-.68f,1.559f},{-.19f,1.55f},{frontHeader,1.522f}});
    const float gutter=.005f*smooth(.76f,.80f,v)*smooth(.86f,.82f,v);
    return {x+lerp(-.049f,.091f,u)*(1-v*v),y*v,top-.031f*v*v-.026f*std::pow(v,10.f)-gutter};
}

// x is the fore-aft station of a pillar at the requested height.
V3 window(float x,float v) {
    V3 p=lerp(deck(x,1),roof(x,1),v);
    p.y+=.113f*v*(1-v);
    p.z+=.053f*v*(1-v);
    return p;
}

V3 screen(bool front,float u,float v) {
    const float a=front?cowl:hatch, b=front?frontHeader:rearHeader;
    const V3 edge=window(lerp(a,b,u),u);
    const V3 delta=edge-lerp(deck(a,1),roof(b,1),u);
    const V3 bow{front?.078f:-.063f,0,.059f};
    return lerp(deck(a,v),roof(b,v),u)+delta*(v*v)+bow*(u*(1-u)*(1-v*v));
}

void windscreens(Geo g) {
    for(bool front:{false,true}) {
        // The black ceramic border runs under the rubber, including the corners.
        const float foot=front?.064f:.09f;
        for(auto [a,b]:{V2{0,foot},V2{foot,.948f},V2{.948f,1}}) {
            const bool pane=a==foot;
            const int n=pane?13:2;
            const auto band=[&](float u,float v){return screen(front,lerp(a,b,u),v);};
            skin(g,pane?clear(front?71:118):dark,n,16,[&](float u,float v){return band(u,.964f*v);},front);
            skin(g,dark,n,1,[&](float u,float v){return band(u,.964f+.036f*v);},front);
        }
        welt(g,gasket,16,.008f,[&](float t){return screen(front,t,1);});
    }
    const auto blade=[](float t){return screen(true,.077f+.039f*t,.066f+.865f*t)+Up*.013f;};
    welt(g,gasket,12,.009f,blade);
    const V3 pivot=screen(true,.024f,.76f);
    g.tube(pivot-Up*.005f,pivot+Up*.021f,.018f,basalt,9);
    g.beam(pivot+Up*.015f,blade(.43f)+Up*.008f,.017f,.014f,basalt);
    for(int i=1;i<=8;++i) skin(g,Mat{0x54453e,.6f},1,16,[&](float u,float v){
        return screen(false,.108f+.091f*i+.004f*u,.964f*v)-along*.002f;
    });
}

void glazing(Geo g,Mat paint) {
    const auto strip=[&](V2 a,V2 b,Mat m,int n) {
        const auto at=[&](float u,float v) {
            const V2 bounds=lerp(a,b,u);
            const float x=lerp(bounds.x,bounds.y,v);
            return window(x,v);
        };
        if(m.surface!=Surface::Pane) {
            skin(g,m,n,14,at,true);
            return;
        }
        // Fold the seals into the opening so the glass stays recessed to its edges.
        const auto pane=[&](float u,float v){return at(u,.041f+.876f*v);};
        skin(g,m,n,12,[&](float u,float v){return pane(u,v)-out*.008f;},true);
        for(float end:{0.f,1.f}) {
            skin(g,gasket,n,1,[&](float u,float v){return pane(u,end)-out*(.008f*v);},end==0);
            skin(g,gasket,12,1,[&](float u,float v){return pane(end,u)-out*(.008f*v);},end>0);
            welt(g,gasket,12,.008f,[&](float v){return pane(end,v);});
        }
        skin(g,dark,n,1,[&](float u,float v){return at(u,.041f*v);},true);
        skin(g,dark,n,1,[&](float u,float v){return at(u,.917f+.037f*v);},true);
        skin(g,paint,n,1,[&](float u,float v){return at(u,.954f+.046f*v);},true);
    };
    constexpr V2 d{-1.847f,-1.378f}, c{-1.148f,-1.01f}, b{-.177f,-.249f}, a{.647f,.027f};
    constexpr V2 post{.044f,.055f};
    strip({hatch,rearHeader},d,paint,9);
    strip(d,c-post,clear(139),10);
    strip(c-post,c+post,dark,2);
    strip(c+post,b-post,clear(123),15);
    strip(b-post,b+post,dark,3);
    strip(b+post,a,clear(92),15);
    strip(a,{cowl,frontHeader},paint,4);
    for(V2 pillar:{b,c}) welt(g,gasket,14,.0038f,[&](float t) {
        return window(lerp(pillar.x,pillar.y,t),t)+out*.002f;
    });
    skin(g,nickel,42,2,[](float u,float v){
        return window(lerp(-1.839f,.645f,u),.021f*v)+out*(.002f+.003f*std::sin(Pi*v));
    },true);
    const auto roofAt=[](float u,float v){return roof(lerp(rearHeader,frontHeader,u),v);};
    skin(g,paint,27,28,roofAt);
    welt(g,gasket,27,.005f,[&](float u){return roofAt(u,.809f);});

    // The satin rail lifts clear of the gutter between its two cast feet.
    const auto rail=[&](float u,float v) {
        const V3 p=roofAt(.063f+.847f*u,.819f);
        const float height=.056f-.019f*std::pow(2*u-1,4.f);
        return p+V3{0,.021f*std::cos(Tau*v),height+.014f*std::sin(Tau*v)};
    };
    skin(g,nickel,23,10,rail,true);
    for(float end:{0.f,1.f}) {
        const V3 p=rail(end,0)-out*.021f;
        g.ellipsoid(p+V3{end?-.035f:.035f,0,-.023f},{.118f,.031f,.041f},basalt,14,7);
        g.tube(p-Up*.021f,p+Up*.013f,.021f,dark,10);
    }
}

V3 lip(float u,float v,float h) {
    const V3 p=roof(rearHeader,v);
    const float t=.146f+.036f*v*v;
    return p+V3{.032f-t*u,.034f*v*u,.009f+.021f*std::sin(Pi*u)-.011f*u-h*(.047f-.012f*u)};
}

void visor(Geo g,Mat paint) {
    for(float end:{0.f,1.f}) {
        skin(g,end?dark:paint,8,15,[&](float u,float v){return lip(u,v,end);},end==0);
        skin(g,dark,15,1,[&](float v,float h){return lip(end,v,h);},end==0);
    }
    skin(g,paint,8,1,[](float u,float h){return lip(u,1,h);},true);
    skin(g,ruby,8,1,[](float u,float v){return lip(1,.379f*u,.135f+.73f*v)-along*.003f;});
}

void mirror(Geo g,Mat paint) {
    const V3 p{.493f,.957f,1.092f};
    g.ellipsoid({.529f,.792f,1.015f},{.087f,.041f,.046f},dark,12,6);
    g.beam({.535f,.797f,1.016f},p+V3{.017f,-.029f,-.036f},.048f,.037f,basalt);
    const auto shell=[&](float u,float v) {
        const float y=std::cos(Tau*v), z=std::sin(Tau*v);
        const float r=1-.735f*u*u;
        return p+V3{.109f*u-.025f*y*r,.099f*y*r-.018f*u,(.063f*z+.012f*y)*r};
    };
    for(int k=0;k<2;++k) skin(g,k?dark:paint,7,10,[&](float u,float v){return shell(u,.5f*(k+v));},true);
    for(int i=0;i<20;++i) {
        float a=i/20.f,b=(i+1)/20.f;
        g.tri(p,shell(0,b),shell(0,a),glass(0xb1c9d3,.79f));
        g.tri(p+V3{.117f,-.018f,0},shell(1,a),shell(1,b),paint);
    }
    welt(g,dark,20,.007f,[&](float v){return shell(0,v);});
    skin(g,gunmetal,8,2,[&](float u,float v){
        return shell(.10f+.754f*u,.947f+.051f*v)+V3{.003f,.004f,0};
    },true);
    skin(g,Mat{0xf59831,.26f,.21f,.47f},8,1,[&](float u,float v){
        return shell(.15f+.65f*u,.962f+.022f*v)+V3{.005f,.006f,0};
    },true);
}

V3 face(bool front,float y,float z,float lift=0) {
    return station(front?nose:tail,y,z)+along*(front?lift:-lift);
}

float grilleEdge(float t) {
    return section(t,{{0,.346f},{.11f,.396f},{.75f,.446f},{.912f,.442f},{1,.394f}});
}

V3 grille(float u,float v,float lift) {
    return face(true,u*grilleEdge(v),lerp(.477f,.809f,v),lift);
}

void fascia(Geo g,Mat paint,bool front) {
    const float x=front?nose:tail;
    const auto band=[&](float a,float b,int n,Mat m,bool opening=false) {
        skin(g,m,30,n,[&](float u,float v) {
            const float z=lerp(a,b,v);
            const float y=lerp(opening?grilleEdge((z-.477f)/.332f):0.f,flank(x,z).y,u);
            return face(front,y,z);
        },!front);
    };
    band(floorZ(x),spring,6,basalt);
    if(front) {
        band(spring,.477f,3,basalt);
        band(.477f,frontTrim,6,basalt,true);
        band(frontTrim,.809f,10,paint,true);
        band(.809f,shoulder(x),3,paint);
    } else {
        band(spring,rearTrim,4,basalt);
        band(rearTrim,shoulder(x),18,paint);
        welt(g,gasket,28,.004f,[](float u){return face(false,.839f*u,rearTrim);});
    }
    const auto bridge=[&](float a,float b,int n,auto edge) {
        skin(g,paint,n,4,[&](float u,float v) {
            const V3 p=edge(u);
            const float y=lerp(a,b,u);
            return face(front,y,lerp(shoulder(x),p.z,v));
        },!front);
    };
    bridge(0,seam(x),16,[&](float u){return deck(x,u);});
    bridge(seam(x),width(x),7,[&](float u){return shoulderTop(x,u);});

    // Pressed ribs in each end guard turn under the floor, clear of the exhaust.
    const auto guard=[&](float u,float v) {
        const float y=u*lerp(.394f,.48f,v);
        const float z=lerp(floorZ(x)+.006f,spring-.019f,v)+.011f*u*u;
        return face(front,y,z,.008f+.009f*std::sin(Pi*v));
    };
    skin(g,gunmetal,16,5,guard,!front);
    skin(g,basalt,5,1,[&](float u,float v) {
        return guard(1,u)+along*((front?-.024f:.024f)*v);
    },front);
    for(float end:{0.f,1.f}) skin(g,basalt,16,1,[&](float u,float v) {
        return guard(u,end)+along*((front?-.036f:.036f)*v);
    },front!=(end>0));
    for(float y:{.126f,.395f,.664f,.9f})
        skin(g,nickel,4,6,[&](float u,float v) {
            return guard(y+.072f*(u-.5f),.096f+.79f*v)+along*((front?1:-1)*(.003f+.008f*std::sin(Pi*u)));
        },!front);
}

void intake(Geo g) {
    skin(g,well,18,14,[](float u,float v){return grille(u,v,-.07f);});
    for(float end:{0.f,1.f}) {
        skin(g,dark,16,2,[&](float u,float t){return grille(u,end,lerp(-.07f,.009f,t));},end==0);
        welt(g,gunmetal,16,.012f,[&](float u){return grille(u,end,.008f);});
    }
    skin(g,dark,16,2,[](float v,float t){return grille(1,v,lerp(-.07f,.009f,t));},true);
    welt(g,gunmetal,16,.012f,[](float v){return grille(1,v,.008f);});
    for(int i=0;i<8;++i) {
        const float k=.063f+.124f*i;
        skin(g,basalt,14,2,[&](float u,float v){return grille(u,k+.058f*v,-.024f+.01f*v);});
        skin(g,gunmetal,14,1,[&](float u,float v){return grille(u,k+.058f,-.014f-.036f*v);});
    }
    for(int i=0;i<9;++i) {
        const float y=.019f+.039f*i;
        g.beam(face(true,y,.795f,-.049f),face(true,y-.013f,.487f,-.047f),.009f,.015f,dark);
    }
    g.beam(grille(0,.58f,-.003f),grille(.988f,.58f,-.003f),.024f,.048f,dark);
    welt(g,nickel,15,.006f,[](float u){return grille(u,.638f,.005f);});
    const auto socket=[](float u,float v) {
        const float y=lerp(.578f+.021f*v,.772f-.013f*v,u);
        return face(true,y,.418f+.228f*v+.044f*u,.009f);
    };
    skin(g,dark,10,6,socket);
    for(float k:{0.f,1.f}) {
        welt(g,basalt,10,.012f,[&](float u){return socket(u,k);});
        welt(g,basalt,7,.011f,[&](float v){return socket(k,v);});
    }
    const V3 p=socket(.483f,.406f)+along*.009f;
    const V3 n=unit(V3{1,.32f,0});
    g.cone(p-n*.026f,p,.057f,.046f,gunmetal,14);
    g.torus(p,n,.039f,.004f,nickel,16,5);
    g.tube(p,p+n*.005f,.034f,glass(0x839194),14);
    g.beam(socket(.19f,.818f)+along*.011f,socket(.81f,.818f)+along*.012f,.014f,.012f,gunmetal);
}

V3 headLens(float u,float v,float lift) {
    const float y=lerp(.453f+.027f*(1-v),.808f-.021f*(1-v),u);
    const float low=section(u,{{0,.759f},{.176f,.701f},{.687f,.704f},{1,.763f}});
    const float high=section(u,{{0,.815f},{.521f,.846f},{1,.841f}});
    return face(true,y,lerp(low,high,v),lift);
}

V3 rearLens(float u,float v,float lift) {
    const float y=lerp(.321f+.063f*(1-v),.823f-.013f*(1-v),u);
    const float low=section(u,{{0,.966f},{.18f,.909f},{.63f,.893f},{.881f,.834f},{1,.861f}});
    const float high=section(u,{{0,1.005f},{.63f,1.030f},{1,1.037f}});
    return face(false,y,lerp(low,high,v),lift);
}

void housing(Geo g,bool front) {
    const auto lens=front?headLens:rearLens;
    skin(g,dark,26,6,[&](float u,float v){return lens(u,v,.009f);},!front);
    for(float end:{0.f,1.f}) {
        skin(g,basalt,26,1,[&](float u,float v){return lens(u,end,.016f*v);},front==(end>0));
        skin(g,basalt,6,1,[&](float u,float v){return lens(end,u,.016f*v);},front!=(end>0));
        welt(g,front?gunmetal:ruby,26,.006f,[&](float u){return lens(u,end,.016f);});
        welt(g,dark,6,.006f,[&](float v){return lens(end,v,.016f);});
    }
}

void headlights(Geo g,const Spec& s) {
    housing(g,true);
    for(int i=0;i<2;++i) {
        const V3 p=s.head+V3{i?.035f:0,i?-.112f:0,i?-.013f:0};
        const V3 n=unit(V3{1,.29f,-.07f});
        const float r=i?.034f:.042f;
        g.cone(p-.036f*n,p,r+.013f,r,gunmetal,16);
        g.torus(p,n,r,.004f,nickel,16,5);
        g.cone(p,p+n*.006f,r-.004f,r-.011f,glass(0xa5bfca),16);
        g.cone(p+n*.006f,p+n*.011f,.59f*r,.52f*r,white,14);
    }
    skin(g,white,24,1,[](float u,float v){return headLens(.032f+.904f*u,.848f+.12f*v,.021f);});
    skin(g,white,3,6,[](float u,float v){return headLens(.928f+.05f*u-.09f*(1-v),.169f+.70f*v,.023f);});
    for(int i=0;i<5;++i) {
        skin(g,Mat{0xed871f,.26f,.21f,.47f},1,2,[&](float u,float v){
            return headLens(.703f+.031f*i+.021f*u,.208f+.379f*v,.019f);
        });
    }
    const auto marker=[](float u,float v){
        const float x=lerp(1.864f,nose,u);
        return flank(x,.827f-.058f*u+(.017f+.044f*u)*v);
    };
    skin(g,dark,5,6,[&](float u,float v){
        const V3 a=headLens(1,v,.014f), b=marker(1,v)+out*.004f;
        return bezier(a,a+out*.019f,b+along*.018f,b,u);
    });
    skin(g,dark,12,3,[&](float u,float v){return marker(u,v)+out*.004f;},true);
    skin(g,lit(0xff9419,1.1f),12,1,[&](float u,float v){
        return marker(.075f+.89f*u,.31f+.38f*v)+out*.008f;
    },true);
}

void tailLights(Geo g) {
    housing(g,false);
    skin(g,ruby,24,5,[](float u,float v){return rearLens(.025f+.95f*u,.079f+.837f*v,.014f);},true);
    // A long rising branch turns down into a shorter one on the quarter panel.
    skin(g,running,24,2,[](float u,float v){
        return rearLens(.033f+.967f*u,.732f+.147f*v+.037f*u,.021f);
    },true);
    skin(g,running,3,8,[](float u,float v){
        return rearLens(.829f+.07f*u+.062f*v,.092f+.68f*v,.023f);
    },true);
    skin(g,running,8,2,[](float u,float v){
        return rearLens(.63f+.205f*u,.082f+.113f*v,.021f);
    },true);
    skin(g,nickel,9,2,[](float u,float v){return rearLens(.191f+.217f*u,.183f+.143f*v,.017f);},true);
    for(int i=0;i<6;++i) skin(g,Mat{0xbb4a13,.27f,.3f},1,2,[&](float u,float v){
        return rearLens(.425f+.029f*i+.022f*u,.165f+.15f*v,.017f);
    },true);
    const auto wrap=[](float u,float v) {
        const float x=lerp(tail,-1.847f,u);
        return flank(x,lerp(.891f+.11f*u,1.037f,v))+out*.006f;
    };
    const auto corner=[&](float u,float v) {
        const V3 a=rearLens(1,v,.014f), b=wrap(0,v);
        return bezier(a,a+out*.017f,b-along*.019f,b,u);
    };
    skin(g,ruby,5,8,corner,true);
    skin(g,ruby,15,6,wrap,true);
    skin(g,running,5,1,[&](float u,float v){
        return corner(u,.769f+.147f*v)+(out*u-along*(1-u))*.007f;
    },true);
    skin(g,running,15,1,[&](float u,float v){
        return wrap(u,.769f+.147f*v)+out*.007f;
    },true);
    skin(g,ruby,12,2,[](float u,float v){
        return face(false,.558f+.217f*u,.449f+.049f*u+.038f*v,.008f);
    },true);
    welt(g,lit(0xb21113,.59f),9,.007f,[](float u){
        return face(false,.579f+.172f*u,.471f+.04f*u,.012f);
    });
}

void tailgate(Geo g,Mat paint,const Spec& s) {
    const auto cutline=[](float u) {
        const float z=lerp(.598f,shoulder(tail),u);
        return face(false,.538f+.076f*smooth(0,.28f,u)+.05f*smooth(.61f,1,u),z);
    };
    welt(g,gasket,26,.004f,[&](float u){
        const V3 p=cutline(u);
        return p-along*(.025f*smooth(.878f,.9f,p.z)*smooth(1.043f,1.028f,p.z));
    });
    welt(g,gasket,15,.004f,[](float t){return face(false,.538f*t,.598f);});
    welt(g,gasket,4,.004f,[](float t){return face(false,seam(tail),lerp(shoulder(tail),deck(tail,1).z,t));});
    welt(g,gasket,7,.004f,[](float t){return deck(lerp(tail,hatch,t),1);});
    const auto surround=[](float u,float v) {
        const float y=lerp(.245f,.29f,v)*u;
        const float z=.623f+.210f*v+.015f*u*u;
        return face(false,y,z,.003f+.012f*smooth(.65f,1,u));
    };
    skin(g,basalt,12,8,surround,true);
    skin(g,dark,8,1,[&](float u,float v){return surround(1,u)+along*(.018f*v);});
    welt(g,paint,12,.014f,[&](float u){return surround(u,1)-along*.013f;});
    g.box(s.plate+V3{.016f,.098f,0},{.013f,.196f,.163f},dark);
    g.beam(face(false,0,.832f,.018f),face(false,.258f,.838f,.021f),.026f,.021f,dark);
    g.box({-2.219f,.083f,.876f},{.029f,.166f,.054f},dark);
    for(int i=0;i<7;++i) {
        const float y=.026f+i*.057f;
        g.beam(face(false,y,.578f,.005f),face(false,y,.557f,.015f),.017f,.008f,gunmetal);
    }
}

void badge(Geo g,V3 p,float sign) {
    const V3 n=along*sign;
    g.cone(p-.026f*n,p,.056f,.052f,dark,18);
    g.torus(p,n,.048f,.003f,nickel,18,5);
    for(float side:{-1.f,1.f}) {
        const V3 tip=p+n*.005f+Up*.032f;
        g.beam(tip,p+n*.005f+V3{0,.032f*side,-.019f},.007f,.008f,nickel);
        g.beam(tip-Up*.024f,p+n*.005f+V3{0,.019f*side,-.024f},.006f,.007f,nickel);
    }
}

} // namespace

void alder(Geo g,const Spec& s,Mesh* hood) {
    Mesh body,panel;
    Geo half{body};
    const Mat paint=lacquer(s.color);
    sides(half,paint);
    shoulders(half,paint);
    bonnet({panel},paint);
    if(hood) motor(half);
    glazing(half,paint);
    windscreens(half);
    visor(half,paint);
    mirror(half,paint);
    fascia(half,paint,true);
    fascia(half,paint,false);
    intake(half);
    headlights(half,s);
    tailLights(half);
    tailgate(half,paint,s);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,panel);

    welt(g,gasket,24,.0035f,[](float t) {
        const V2 d=dir(Tau*t);
        return flank(-1.50f+.082f*d.x,.949f+.073f*d.y)+out*.002f;
    });
    badge(g,{2.198f,0,.67f},1);
    badge(g,{-2.245f,0,.963f},-1);
    g.text({-2.236f,0,.876f},out,Up,"A L D E R",.044f,nickel,.79f);
    g.text({-2.188f,.438f,.686f},unit(out+along*.119f),Up,"AWD",.032f,nickel,.86f);
    const V3 pivot=screen(false,.055f,0)-along*.01f;
    g.tube(pivot+along*.021f,pivot-along*.019f,.023f,dark,12);
    g.beam(pivot,screen(false,.098f,.366f)-along*.015f,.017f,.019f,basalt);
    welt(g,gasket,10,.01f,[](float u){return screen(false,.097f+.016f*u,.054f+.626f*u)-along*.013f;});
    const V3 camera=face(false,0,.828f,.033f);
    g.tube(camera+along*.025f,camera,.015f,dark,12);
    g.tube(camera,camera-along*.004f,.01f,glass(),10);
    if(hood) {
        g.tube({1.53f,.273f,.866f},{1.53f,.273f,.912f},.033f,basalt,10);
        g.box({1.53f,.273f,.916f},{.054f,.011f,.01f},nickel);
    }
    const V3 p=s.tailpipe;
    g.cone(p+along*.163f,p,.046f,s.outlet+.005f,gunmetal,16,false);
    g.torus(p,along,s.outlet+.0025f,.0025f,nickel,18,5);
    skin(g,well,16,1,[&](float u,float v){
        const V2 d=dir(Tau*u)*s.outlet;
        return p+V3{.069f*v,d.x,d.y};
    },true);
    g.tube(p+along*.069f,p+along*.073f,s.outlet,well,16);
}

void alderLamps(Geo g,Mat brake,bool reversing) {
    for(float side:{-1.f,1.f}) {
        const auto lens=[&](float u,float v) {
            V3 p=rearLens(u,v,.023f);
            p.y*=side;
            return p;
        };
        for(int i=0;i<7;++i) {
            const float a=.223f+i*.087f;
            skin(g,brake,2,1,[&](float u,float v) {
                return lens(a+.078f*u+.015f*v,.381f+.29f*v);
            },side>0);
        }
        if(reversing) skin(g,lit(0xfff6e8,6),6,1,[&](float u,float v) {
            return lens(.195f+.208f*u,.188f+.131f*v);
        },side>0);
        skin(g,brake,6,1,[&](float u,float v) {
            V3 p=lip(1,.363f*u,.25f+.51f*v)-along*.006f;
            p.y*=side;
            return p;
        },side<0);
    }
}

} // namespace night

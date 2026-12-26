#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat basalt{0x121619,.32f,.21f};
constexpr Mat weave{0x272c31,.27f,.43f};
constexpr Mat recess{0x06080a,.81f};
constexpr Mat felt=rubber(0x131419);
constexpr Mat bead=rubber(0x090c10);
constexpr Mat satin=steel(0x59626a,.34f);
constexpr Mat bright=steel(0xc9d3d8,.21f);
constexpr Mat resin{0x410b13,.19f,.28f};
constexpr Mat running=lit(0xfa1810,2.6f);
constexpr Mat daylight=lit(0xe2f4ff,4.5f);
constexpr float aft=-2.225f, nose=2.328f;
constexpr float axle=1.361f, cut=.366f;
constexpr float hatch=-1.765f, hoop=-.67f, cowl=.91f;
constexpr float pillar=.728f;
constexpr float hinge=.971f, latch=2.219f;
constexpr float floorZ=.145f;
constexpr V3 out{0,1,0}, forward{1,0,0};

// Roll both fascias around the corners without moving the axle stations.
V3 station(float x,float y,float z) {
    const float front=smooth(1.767f,nose,x)*(.24f*y*y+.047f*smooth(.78f,.92f,y));
    const float back=smooth(-1.77f,aft,x)*(.098f*y*y+.045f*smooth(.765f,.91f,y));
    return {x-front+back,y,z};
}

float width(float x) {
    return section(x,{{aft,.892f},{-2.04f,.945f},{-1.63f,.962f},{-axle,.967f},
        {-1.08f,.963f},{-.71f,.915f},{-.28f,.87f},{.32f,.853f},{.86f,.92f},
        {1.24f,.945f},{1.49f,.947f},{1.79f,.94f},{2.104f,.926f},{nose,.899f}});
}

float shoulder(float x) {
    return section(x,{{aft,.806f},{-1.924f,.872f},{-axle,.911f},{-1.f,.891f},
        {-.55f,.824f},{.21f,.747f},{.695f,.736f},{1.075f,.787f},{axle,.801f},
        {1.668f,.769f},{1.971f,.679f},{2.183f,.596f},{nose,.526f}});
}

float waist(float x) {
    return section(x,{{hoop,.9f},{-.401f,.851f},{.18f,.797f},{.684f,.774f},{cowl,.763f}});
}

float foot(float x) {
    return section(x,{{hoop,.738f},{-.26f,.767f},{.249f,.78f},{cowl,.721f}});
}

float edge(float x) {
    return section(x,{{aft,.432f},{hatch,.379f},{-1.357f,.421f},{hoop,.472f},
        {cowl,.545f},{hinge,.556f},{1.535f,.508f},{latch,.397f},{nose,.366f}});
}

float crown(float x) {
    return section(x,{{aft,.839f},{-2.075f,.874f},{hatch,.89f},{-1.399f,.973f},{hoop,1.214f},
        {cowl,.784f},{hinge,.779f},{1.283f,.742f},{1.76f,.651f},{2.102f,.574f},
        {latch,.542f},{nose,.502f}});
}

// The center rib falls away before two sharp folds running back from the nose.
V3 bonnet(float x,float v) {
    const float fold=smooth(cowl,1.32f,x)*smooth(nose,2.012f,x);
    const float fluke=.67f-.46f*smooth(1.19f,nose,x);
    const float ridge=std::max(0.f,1-std::abs(v-fluke)*2.65f);
    const float z=crown(x)-.017f*v*v+fold*(.026f*ridge-.011f*smooth(fluke,1,v));
    return station(x,v*edge(x),z);
}

V3 screen(float u,float v) {
    const float x=lerp(cowl,.163f,u)-lerp(.182f,.086f,u)*v*v+.035f*u*(1-u);
    const float z=lerp(.784f,1.202f,u)-lerp(.019f,.031f,u)*v*v+.077f*u*(1-u);
    return {x,v*lerp(.721f,.583f,u),z};
}

V3 roof(float u,float v) {
    const float x=lerp(hoop,.163f-.086f*v*v,u);
    const float z=lerp(1.214f,1.202f,u)+.1067f*u*(1-u);
    return {x,v*lerp(.57f,.583f,u),z-.031f*v*v};
}

V3 sideGlass(float u,float v) {
    const float x=lerp(hoop,screen(v,1).x,u);
    const V3 base{x,foot(x),waist(x)};
    const V3 top=roof(u,1);
    V3 p=lerp(base,top,v);
    p.x=x;
    p.y+=.054f*v*(1-v);
    const V3 corner=screen(v,1);
    const V3 corrected=lerp(V3{corner.x,foot(corner.x),waist(corner.x)},roof(1,1),v)+out*(.054f*v*(1-v));
    return p+(corner-corrected)*u*u*u;
}

V3 backlight(float x,float v) {
    return station(x,v*edge(x),crown(x)-v*v*.018f);
}

// Continuous upper shoulder. The raised sail reduces to a narrow ridge beside the rear glass.
V3 root(float x,bool rear) {
    if(rear) return backlight(x,1);
    if(x<=pillar) {
        float t=(x-hoop)/(pillar-hoop);
        return sideGlass(t,0);
    }
    if(x<hinge) return lerp(screen(0,1),bonnet(hinge,1),(x-pillar)/(hinge-pillar));
    return bonnet(x,1);
}

V3 fender(float x,float v,bool rear=false) {
    const V3 a=root(x,rear);
    const float y=lerp(a.y,width(x),v), z=shoulder(x);
    const float sail=rear?smooth(hatch,hoop,x):0.f;
    const float noseRise=smooth(.744f,1.281f,x)*smooth(nose,1.811f,x);
    const float ridge=.039f+.020f*noseRise;
    const float h=section(v,{{0,a.z},{.19f,lerp(a.z,z,.07f)+noseRise*.021f-.023f*sail},
        {.46f,lerp(a.z,z,.61f)+ridge+.072f*sail},{.67f,z+ridge+.012f+.032f*sail},
        {.886f,z+ridge*.72f},{1,z}});
    return station(x,y,h);
}

template<class Path>
void line(Geo g,Mat m,int n,Path p,float r) {
    V3 a=p(0.f);
    for(int i=1;i<=n;++i) {
        V3 b=p(float(i)/n);
        g.tube(a,b,r,m,4,false);
        a=b;
    }
}

void lid(Geo g,Mat paint) {
    const auto top=[](float u,float v){return bonnet(lerp(hinge,latch,u),v);};
    const auto under=[&](float u,float v){return top(u,v)-Up*(.021f+.012f*std::sin(Pi*u)*(1-v*v));};
    skin(g,paint,25,15,top);
    skin(g,basalt,12,6,under,true);
    skin(g,bead,25,1,[&](float u,float v){return lerp(top(u,1),under(u,1),v);});
    for(float end:{0.f,1.f}) {
        skin(g,bead,15,1,[&](float u,float v){return lerp(top(end,u),under(end,u),v);},end>0);
        line(g,bead,12,[&](float u){return top(end,u);},.0034f);
    }
    line(g,bead,20,[&](float u){return top(u,1);},.0033f);
    for(float k:{.16f,.78f}) line(g,weave,8,[&](float u){return under(.083f+.829f*u,lerp(k,.47f,u));},.008f);
}

void frontTub(Geo g) {
    // Top rail follows the shut line. The storage well narrows ahead of the wheel tubs.
    const auto rim=[](float u,float v){return bonnet(lerp(hinge,latch,u),v)-Up*.025f;};
    const auto tub=[](float u,float v){return V3{lerp(1.39f,2.08f,u),.348f*v,.49f-.018f*u};};
    const auto wall=[&](float u,float v,float t){
        V3 p=lerp(rim(u,v),tub(u,v),t);
        p.y=std::min(p.y,.428f+.129f*smooth(.32f,0,t));
        return p;
    };
    for(float end:{0.f,1.f}) {
        skin(g,basalt,15,1,[&](float u,float v){return rim(end,u)+Up*(.025f*v);},end>0);
        skin(g,weave,17,4,[&](float u,float v){return wall(end,u,v);},!end);
        skin(g,felt,5,2,[&](float u,float v){return tub(end,u)-Up*(.266f*v);},!end);
        line(g,bead,12,[&](float u){return rim(end,u);},.012f);
    }
    skin(g,basalt,25,1,[&](float u,float v){return rim(u,1)+Up*(.025f*v);},true);
    skin(g,weave,26,6,[&](float u,float v){return wall(u,1,v);},true);
    skin(g,felt,4,2,[&](float u,float v){return tub(u,1)-Up*(.266f*v);},true);
    skin(g,felt,4,2,[&](float u,float v){return tub(u,v)-Up*.266f;});
    line(g,bead,20,[&](float u){return rim(u,1);},.011f);
    for(int i=0;i<6;++i) {
        const float y=.033f+i*.052f;
        g.beam({1.44f,y,.229f},{2.034f,y,.215f},.015f,.008f,basalt);
    }
    g.box({1.144f,.188f,.619f},{.216f,.291f,.091f},basalt);
    for(int i=0;i<8;++i) g.box({1.062f+i*.023f,.188f,.668f},{.009f,.247f,.008f},weave);
    g.beam({1.008f,.386f,.703f},{1.213f,.387f,.68f},.028f,.018f,satin);
    g.tube({1.059f,.364f,.701f},{1.059f,.41f,.701f},.016f,bright,8);
    g.tube({2.14f,.031f,.509f},{2.14f,.031f,.542f},.006f,satin,8);
}

constexpr float throat=.442f;
float bottom(float x) {
    return floorZ+.046f*smooth(-1.81f,aft,x)+.009f*smooth(1.845f,nose,x);
}

V3 flank(float x,float z) {
    const float t=sat((z-bottom(x))/(shoulder(x)-bottom(x)));
    const float inset=section(t,{{0,.038f},{.126f,.011f},{.27f,.015f},{.69f,.006f},{.902f,0},{1,0}});
    return station(x,width(x)-inset,z);
}

void well(Geo g,Mat paint,bool front) {
    const float center=front?axle:-axle;
    const float inner=front?throat:.617f, spring=front?.414f:.433f;
    const auto xAt=[&](float u){return center-cut*std::cos(Pi*u);};
    const auto arch=[&](float u){return flank(xAt(u),spring+.364f*std::sin(Pi*u));};
    skin(g,paint,32,3,[&](float u,float v){
        const float x=xAt(u);
        return flank(x,lerp(arch(u).z,shoulder(x),v));
    },true);
    const auto liner=[&](V3 p,float t){
        p.y=lerp(p.y,inner,t);
        if(front) p.z-=(p.z-spring)*.501f*smooth(.68f,.425f,p.y);
        return p;
    };
    skin(g,basalt,32,1,[&](float u,float v){return liner(arch(u),v*.062f);});
    skin(g,felt,32,front?6:1,[&](float u,float v){return liner(arch(u),lerp(.062f,1.f,v));});
    const V3 hub{center,inner,spring};
    for(int i=0;i<32;++i) g.tri(hub,liner(arch(i/32.f),1),liner(arch((i+1)/32.f),1),felt);
    g.quad({center-cut,inner,floorZ},{center-cut,inner,spring},{center+cut,inner,spring},
           {center+cut,inner,floorZ},felt);
    for(float d:{-1.f,1.f}) skin(g,felt,6,1,[&](float u,float v){
        return liner(flank(center+d*cut,lerp(floorZ,spring,u)),v);
    },d>0);
    skin(g,basalt,1,1,[&](float u,float v){return V3{center+cut*(u*2-1),v*inner,floorZ};},true);
}

void bodySides(Geo g,Mat paint) {
    const auto wing=[&](float a,float b,int n,bool rear=false,bool wheel=false){
        skin(g,paint,n,10,[&](float u,float v){
            float x=lerp(a,b,wheel?.5f-.5f*std::cos(Pi*u):u);
            return fender(x,v,rear);
        });
    };
    wing(aft,hatch,10,true);
    wing(hatch,-axle-cut,2,true);
    wing(-axle-cut,-axle+cut,32,true,true);
    wing(-axle+cut,hoop,10,true);
    wing(hoop,pillar,21);
    wing(pillar,hinge,6);
    wing(hinge,axle-cut,2);
    wing(axle-cut,axle+cut,32,false,true);
    wing(axle+cut,latch,13);
    wing(latch,nose,4);
    for(bool front:{false,true}) {
        well(g,paint,front);
        const float lo=front?axle+cut:aft, hi=front?nose:-axle-cut;
        skin(g,paint,14,7,[&](float u,float v){
            float x=lerp(lo,hi,u);
            return flank(x,lerp(bottom(x),shoulder(x),v));
        },true);
        skin(g,basalt,14,1,[&](float u,float v){
            float x=lerp(lo,hi,u);
            return station(x,flank(x,bottom(x)).y*v,bottom(x));
        },true);
    }
    skin(g,paint,4,15,[](float u,float v){return lerp(screen(0,v),bonnet(hinge,v),u);});
    skin(g,paint,4,15,[](float u,float v){return bonnet(lerp(latch,nose,u),v);});
    skin(g,paint,10,9,[](float u,float v){return backlight(lerp(aft,hatch,u),v);});
}

// Fold the door into the side radiator. Each line runs from the back wheel to the front wheel.
V3 door(float u,float v) {
    const float start=-axle+cut,end=axle-cut;
    const float back=section(v,{{0,-.835f},{.187f,-.765f},{.397f,-.705f},{.753f,-.868f},{.914f,-.951f},{1,-.957f}});
    const float front=section(v,{{0,-.18f},{.187f,-.33f},{.397f,-.491f},{.753f,-.538f},{.914f,-.556f},{1,-.61f}});
    float x=u<.22f?lerp(start,back,u/.22f):u<.44f?lerp(back,front,(u-.22f)/.22f):lerp(front,end,(u-.44f)/.56f);
    const float z=lerp(floorZ,shoulder(x),v);
    V3 p=flank(x,z);
    const float relief=smooth(.44f,.72f,u)*smooth(1,.77f,u);
    const float step=section(v,{{0,0},{.09f,.027f},{.18f,-.008f},{.29f,-.057f},{.67f,-.012f},{.838f,.012f},{1,0}});
    p.y+=step*relief-.031f*smooth(.26f,.44f,u)*smooth(.83f,.44f,u)*smooth(.13f,.395f,v)*smooth(1,.82f,v);
    return p;
}

void doors(Geo g,Mat paint) {
    const auto panel=[&](float a,float b,float c,float d,int n,int k,Mat m){
        skin(g,m,n,k,[&](float u,float v){return door(lerp(a,b,u),lerp(c,d,v));},true);
    };
    panel(0,.22f,0,1,6,20,paint);
    panel(.22f,.44f,0,.26f,6,6,paint);
    panel(.22f,.44f,.914f,1,6,3,paint);
    for(auto [a,b]:{V2{0,.09f},V2{.09f,.29f},V2{.29f,.838f},V2{.838f,1}})
        panel(.44f,1,a,b,22,b-a>.3f?8:4,paint);

    const auto duct=[](float u,float v,float t){
        V3 p=door(lerp(.22f,.44f,u),lerp(.26f,.914f,v));
        return lerp(p,V3{lerp(-.888f,-.753f,u),.664f,.41f+.34f*v},t);
    };
    for(float k:{0.f,1.f}) {
        skin(g,basalt,14,1,[&](float u,float v){return duct(k,u,v);},k==1);
        skin(g,weave,6,1,[&](float u,float v){return duct(u,k,v);},k==0);
    }
    skin(g,recess,1,1,[&](float u,float v){return duct(u,v,1);},true);
    // The grille follows the dogleg in the scoop, behind the door release.
    for(int i=0;i<6;++i) {
        const float u=.083f+.167f*i;
        skin(g,basalt,1,10,[&](float t,float v){return duct(u+.028f*t,v,.445f);},true);
    }
    for(int i=0;i<9;++i) {
        const float v=.096f+.101f*i;
        skin(g,basalt,3,1,[&](float u,float t){return duct(u,v+.026f*t,.37f+.11f*t);},true);
        skin(g,weave,3,1,[&](float u,float t){return duct(u,v-.015f*t,.37f-.017f*t);});
    }

    // The black intake surround grows from a narrow point along the rocker.
    const auto spear=[](float u,float v){
        V3 p=door(.22f+.46f*(1-u),.145f+.115f*smooth(0,.52f,u));
        p.y+=.012f;
        V3 q=door(.144f+.535f*(1-u),.141f-.026f*u);
        q.y+=.018f;
        return lerp(p,q,v);
    };
    skin(g,basalt,24,2,spear,true);
    const auto blade=[](float u,float v){
        V3 p=door(lerp(.22f,.144f,v),lerp(lerp(.26f,.115f,v),.914f,u));
        p.y+=(lerp(.012f,.018f,v)+.022f*std::sin(v*Pi)*std::sin(Pi*u))*(1-.64f*smooth(.29f,.94f,u));
        return p;
    };
    skin(g,basalt,16,4,blade,true);
    for(float v:{0.f,1.f}) {
        skin(g,weave,16,1,[&](float u,float t){return blade(u,v)-out*(.023f*t);},v==1);
        skin(g,weave,24,1,[&](float u,float t){return spear(u,v)-out*(.023f*t);},v==1);
    }
    line(g,weave,14,[&](float u){return blade(u,.58f);},.0034f);
    line(g,bead,12,[](float t){return door(.44f,.257f+.743f*t);},.0037f);
    line(g,bead,18,[](float t){return door(.902f+.036f*std::sin(t*Pi),.154f+.846f*t);},.0037f);
    line(g,bead,16,[](float t){return door(.44f+.462f*t,.154f+.103f*std::pow(1-t,5.f));},.0035f);
    // Concealed electronic latch on the door return.
    g.beam(duct(.93f,.773f,.12f),duct(.93f,.928f,.12f),.034f,.021f,basalt);
    g.beam(duct(.92f,.786f,.105f),duct(.92f,.915f,.105f),.009f,.012f,satin);
    skin(g,basalt,24,1,[](float u,float v){
        V3 p=door(u,0);
        return V3{p.x,p.y*v,floorZ};
    },true);
    for(float k:{0.f,1.f}) skin(g,weave,32,1,[&](float u,float v){
        V3 p=door(u,0);
        return p+out*lerp(-.038f,.031f,v)+Up*(.019f*k-.016f+.011f*v);
    },k==0);
    skin(g,basalt,32,1,[](float u,float v){return door(u,0)+out*.031f+Up*(.019f*v-.005f);},true);
}

void canopy(Geo g,Mat paint) {
    const auto glazing=[&](auto sample,float a,float b,float c,float d,Mat m,int n,int k){
        skin(g,m,n,k,[&](float u,float v){return sample(lerp(a,b,u),lerp(c,d,v));},true);
    };
    constexpr Mat tintBlue=glass(0x1c3341,.39f);
    glazing(screen,.068f,.95f,0,.947f,tintBlue,13,18);
    glazing(screen,0,.068f,0,.947f,basalt,2,18);
    glazing(screen,.95f,1,0,.947f,bead,2,18);
    glazing(screen,0,1,.947f,.97f,bead,16,1);
    glazing(screen,0,1,.97f,1,paint,16,2);
    glazing(sideGlass,0,.133f,0,1,paint,4,10);
    glazing(sideGlass,.133f,.177f,0,1,basalt,2,10);
    glazing(sideGlass,.177f,.962f,.042f,.945f,glass(0x152733,.41f),19,10);
    glazing(sideGlass,.177f,.962f,0,.042f,basalt,19,2);
    glazing(sideGlass,.177f,.962f,.945f,1,bead,19,2);
    glazing(sideGlass,.962f,.978f,0,1,bead,1,10);
    glazing(sideGlass,.978f,1,0,1,paint,2,10);
    skin(g,paint,12,9,roof);
    for(float u:{.178f,.894f}) line(g,bead,14,[&](float v){return roof(u,v);},.0036f);
    line(g,bead,16,[](float u){return roof(u,.932f);},.0035f);
    line(g,basalt,17,[](float u){return sideGlass(u,.018f);},.006f);
    line(g,basalt,14,[](float u){return screen(u,.955f);},.004f);
    line(g,bead,16,[](float v){return screen(.985f,v);},.004f);
    line(g,bead,12,[](float v){return screen(.067f,.886f*v)+Up*.004f;},.006f);
    g.beam(screen(.042f,.691f),screen(.067f,.406f)+Up*.009f,.014f,.01f,basalt);

    // Wrap the flying buttress onto the targa hoop and close the back of the quarter window.
    const V3 corner=roof(0,1);
    for(int i=0;i<14;++i){
        float a=i/14.f,b=(i+1)/14.f;
        g.quad(backlight(hoop,a),roof(0,a),roof(0,b),backlight(hoop,b),basalt);
    }
    const V3 hub{hoop,.71f,1.012f};
    for(int i=0;i<10;++i) {
        const float a=i/10.f,b=(i+1)/10.f;
        g.tri(hub,fender(hoop,b,true),fender(hoop,a,true),paint);
        g.tri(hub,fender(hoop,a),fender(hoop,b),paint);
        g.tri(hub,sideGlass(0,b),sideGlass(0,a),paint);
    }
    g.tri(hub,backlight(hoop,1),corner,paint);

    const V3 footPoint=door(.822f,.968f);
    g.beam(footPoint,{.449f,.861f,.86f},.047f,.033f,basalt);
    g.beam({.449f,.861f,.86f},{.393f,.894f,.919f},.034f,.04f,weave);
    // Curved two-piece mirror with a flat inset reflector.
    const auto mirror=[](float u,float v){
        float a=Tau*v;
        const float f=std::sqrt(1-.99f*u*u);
        return V3{.331f+.141f*u+.022f*std::cos(a)*f,.871f+.089f*f*std::cos(a),
                  .932f+.051f*f*std::sin(a)+.01f*f*std::cos(a)};
    };
    for(int i=0;i<2;++i)
        skin(g,i?basalt:paint,10,10,[&](float u,float v){return mirror(u,(i+v)*.5f);},true);
    const V3 center{.331f,.871f,.932f};
    for(int i=0;i<20;++i) {
        float a=i/20.f,b=(i+1)/20.f;
        g.tri(center,mirror(0,b),mirror(0,a),glass(0xb6cbd4,.82f));
        g.tri({.473f,.875f,.932f},mirror(1,a),mirror(1,b),paint);
    }
    line(g,basalt,20,[&](float v){return mirror(0,v);},.006f);
    line(g,daylight,7,[&](float u){return mirror(.35f+.52f*u,.002f);},.0028f);
}

void engine(Geo g) {
    // Keep the center of the hatch optically clear. The render path is opaque,
    // so only the polished edge, frit and inner reveal carry the glazing finish.
    constexpr Mat edgeGlass=glass(0x354955,.43f);
    const auto pane=[](float u,float v){return backlight(lerp(hatch,hoop,u),v);};
    skin(g,basalt,20,2,[&](float u,float v){return pane(u,.87f+.13f*v);});
    skin(g,basalt,2,10,[&](float u,float v){return pane(.062f*u,.87f*v);});
    skin(g,basalt,2,10,[&](float u,float v){return pane(.94f+.06f*u,.87f*v);});
    skin(g,edgeGlass,20,2,[&](float u,float v){return pane(.062f+.878f*u,.822f+.048f*v);});
    for(float end:{.062f,.94f}) {
        skin(g,weave,10,2,[&](float u,float v){
            V3 p=pane(end,.822f*u);
            return lerp(p,V3{p.x,p.y,.655f},v);
        },end<.5f);
        line(g,edgeGlass,10,[&](float u){return pane(end,.86f*u);},.006f);
    }
    skin(g,recess,20,2,[&](float u,float v){
        V3 p=pane(.062f+.878f*u,.822f);
        return lerp(p,V3{p.x,p.y,.655f},v);
    },true);
    g.box({-1.212f,.205f,.63f},{1.083f,.41f,.057f},felt);
    g.box({-1.223f,.136f,.712f},{.68f,.269f,.126f},satin);
    g.box({-1.195f,.058f,.818f},{.562f,.116f,.173f},basalt);
    g.box({-.768f,.184f,.957f},{.077f,.367f,.381f},basalt);
    for(int i=0;i<5;++i) {
        const float z=.929f+.036f*i;
        g.beam({-.813f,0,z},{-.813f,.335f,z+.013f},.013f,.01f,weave);
    }
    g.beam({-.82f,.351f,1.07f},{-1.258f,0,.949f},.034f,.022f,satin);
    g.beam({-1.258f,0,.949f},{-1.612f,.282f,.88f},.034f,.022f,satin);
    for(V3 p:{V3{-.82f,.351f,1.07f},V3{-1.612f,.282f,.88f}}) {
        g.tube(p-Up*.14f,p,.033f,weave,8);
        g.tube(p,p+Up*.014f,.015f,bright,6);
    }
    for(int i=0;i<4;++i) {
        float x=-1.435f+.147f*i;
        g.tube({x,.116f,.83f},{x,.247f,.761f},.043f,satin,10);
        g.tube({x,.275f,.716f},{x-.046f,.303f,.676f},.024f,steel(0x948779),8);
        g.beam({x,.018f,.911f},{x+.026f,.087f,.911f},.013f,.009f,weave);
        g.tube({x,.203f,.821f},{x,.203f,.838f},.009f,bright,6);
    }
    constexpr Mat red{0xa32921,.31f,.39f};
    g.box({-1.215f,.2f,.811f},{.643f,.097f,.042f},red);
    for(int i=0;i<3;++i) g.box({-1.215f,.166f+.012f*i,.835f},{.559f,.005f,.007f},bright);
    g.tube({-1.657f,.041f,.74f},{-1.48f,.048f,.814f},.054f,basalt,10);
    g.beam({-1.587f,.298f,.807f},{-.828f,.31f,.897f},.024f,.03f,satin);
    for(int i=0;i<3;++i) {
        const float x=-1.515f+.051f*i;
        g.tube({x,.255f,.752f},{x+.132f,.274f,.841f},.01f,basalt,6);
    }
    g.tube({-.848f,.206f,.766f},{-.848f,.206f,.855f},.055f,basalt,10);
    g.tube({-.848f,.206f,.855f},{-.848f,.206f,.867f},.042f,steel(0xb39c55),10);
    // Paired banks of heat extractors, with a separate trailing edge on every vane.
    const auto vent=[](float u,float v){return fender(lerp(-1.697f,-.748f,u),.039f+.203f*v,true)+Up*.004f;};
    skin(g,recess,20,4,vent);
    for(int i=0;i<10;++i) {
        float a=.024f+.096f*i;
        skin(g,weave,2,5,[&](float u,float v){
            return vent(a+.055f*u+.025f*v,.046f+.91f*v)+Up*(.003f+.016f*(1-u));
        });
        line(g,basalt,4,[&](float v){return vent(a+.025f*v,.046f+.91f*v)+Up*.019f;},.004f);
    }
    line(g,bead,18,[](float u){return fender(lerp(hatch,hoop,u),.29f,true);},.0034f);
    line(g,bead,4,[](float u){return fender(hatch,.29f*u,true);},.0034f);
    line(g,bead,10,[](float u){return backlight(hatch,u);},.0034f);
}

// Shared rim stations meet the cutouts in the bumper. The core sits behind
// the painted return, with a second, deeper row of cooling fins behind it.
V3 face(bool front,float y,float z) {
    const float wrap=1-smooth(.812f,.849f,y);
    const float relief=front?section(z,{{.154f,0},{.27f,-.052f},{.437f,.031f},{.501f,0}})
                            :section(z,{{.191f,.051f},{.321f,.008f},{.419f,.024f},
                                {.569f,.018f},{.63f,-.009f},{.766f,-.006f},{.807f,0}});
    return station(front?nose:aft,y,z)+forward*(wrap*relief);
}

V3 surround(bool front,float t,float v) {
    const float x=front?nose:aft;
    const float w=flank(x,bottom(x)).y;
    if(front) {
        float y=lerp(section(t,{{0,0},{.44f,.444f},{.56f,.518f},{.9f,.825f},{1,w}}),
                     section(t,{{0,0},{.44f,.361f},{.56f,.59f},{.9f,.843f},{1,width(x)}}),v);
        float z=lerp(section(t,{{0,.214f},{.44f,.187f},{.56f,.184f},{.9f,.223f},{1,.232f}}),
                     section(t,{{0,.411f},{.44f,.408f},{.56f,.425f},{.9f,.475f},{1,.463f}}),v);
        if(t>.9f) y=lerp(lerp(.825f,.843f,v),flank(x,z).y,(t-.9f)*10);
        return face(true,y,z);
    }
    float y=lerp(section(t,{{0,0},{.44f,.35f},{.56f,.451f},{.9f,.794f},{1,w}}),
                 section(t,{{0,0},{.44f,.307f},{.56f,.383f},{.9f,.832f},{1,width(x)}}),v);
    float z=lerp(section(t,{{0,.359f},{.44f,.358f},{.56f,.383f},{.9f,.399f},{1,.41f}}),
                 section(t,{{0,.601f},{.44f,.588f},{.56f,.578f},{.9f,.608f},{1,.62f}}),v);
    if(t>.9f) y=lerp(lerp(.794f,.832f,v),flank(x,z).y,(t-.9f)*10);
    return face(false,y,z);
}

void radiator(Geo g,bool front,bool middle) {
    const auto vent=[&](float u,float v,float t){
        const float a=middle?0:.56f,b=middle?.44f:.9f;
        V3 p=surround(front,lerp(a,b,u),v);
        V3 q=surround(front,lerp(a,b,middle?u*.93f:.06f+.88f*u),.073f+.85f*v);
        q.x+=front?-.137f:.119f;
        return lerp(p,q,t);
    };
    for(float k:{0.f,1.f}) {
        skin(g,weave,12,1,[&](float u,float v){return vent(u,k,v);},front==(k>0));
        if(!middle||k>0) skin(g,basalt,6,1,[&](float u,float v){return vent(k,u,v);},front==(k==0));
    }
    skin(g,recess,12,2,[&](float u,float v){return vent(u,v,1);},!front);
    for(int i=0;i<13;++i) {
        float u=(i+.5f)/13;
        g.beam(vent(u,.018f,.893f),vent(u,.985f,.893f),.005f,.006f,weave);
    }
    for(int i=0;i<6;++i) {
        float v=(i+.54f)/6;
        skin(g,basalt,7,1,[&](float u,float t){return vent(u,v+.031f*t,.79f-.21f*t);},front);
        skin(g,weave,7,1,[&](float u,float t){return vent(u,v+.031f+.025f*t,.58f);},!front);
    }
    if(!middle) for(float v:{.234f,.638f}) {
        skin(g,weave,14,2,[&](float u,float t){return vent(u,v+.074f*t,.136f+.021f*u);},!front);
        skin(g,basalt,14,1,[&](float u,float t){return vent(u,v+.074f,.136f+.384f*t);},!front);
    }
}

void fascia(Geo g,Mat paint,bool front) {
    const float x=front?nose:aft;
    const auto top=[&](float t){
        const float w=edge(x)/width(x);
        return t<=w?(front?bonnet(x,t/w):backlight(x,t/w)):fender(x,(t-w)/(1-w),!front);
    };
    for(auto [a,b]:{V2{0,.44f},V2{.44f,.56f},V2{.56f,.9f},V2{.9f,1}}) {
        const int n=a==.44f||a==.9f?5:12;
        skin(g,paint,n,4,[&](float u,float v){
            float t=lerp(a,b,u);
            V3 p=surround(front,t,1),q=top(t);
            V3 r=lerp(p,q,v);
            return lerp(face(front,r.y,r.z),r,smooth(.69f,1,v));
        },!front);
        skin(g,front?paint:basalt,n,3,[&](float u,float v){
            float t=lerp(a,b,u);
            V3 p=surround(front,t,0),q=station(x,t*flank(x,bottom(x)).y,bottom(x)-(front?0:.049f*(1-t*t)));
            V3 r=lerp(q,p,v);
            return face(front,r.y,r.z)-forward*((front?0:.078f)*(1-v)*(1-t*t));
        },!front);
        if(a==.44f||a==.9f||(!front&&a==0))
            skin(g,(!front&&a==0)?basalt:paint,n,6,[&](float u,float v){return surround(front,lerp(a,b,u),v);},!front);
    }
    radiator(g,front,false);
    if(front) radiator(g,true,true);
}

void splitter(Geo g) {
    const auto lip=[](float u,float v,float t) {
        const float y=u*.913f;
        V3 p=station(nose,y,.119f+.025f*t+.021f*smooth(.68f,.913f,y));
        p.x+=lerp(-.206f,.046f,v)+.014f*smooth(.52f,.79f,y);
        p.y-=.021f*(1-v)*u;
        return p;
    };
    for(float k:{0.f,1.f}) {
        skin(g,weave,25,3,[&](float u,float v){return lip(u,v,k);},k>0);
        skin(g,basalt,25,1,[&](float u,float v){return lip(u,k,v);},k==0);
    }
    skin(g,basalt,5,1,[&](float u,float v){return lip(1,u,v);},true);
    for(float u:{.56f,.88f}) {
        g.beam(lip(u,.26f,1),lip(u,.26f,1)+Up*.058f,.041f,.023f,basalt);
    }

    const auto blade=[](float u,float v){
        float y=.34f+.48f*u;
        const float z=section(u,{{0,.401f},{.27f,.344f},{.69f,.285f},{1,.242f}});
        return face(true,y,z)+forward*(.036f+.012f*v)+Up*((.032f+.022f*u)*v);
    };
    skin(g,basalt,14,1,blade);
    for(float k:{0.f,1.f}) skin(g,weave,14,2,[&](float u,float v){return blade(u,k)-forward*(.089f*v);},k==0);
}

void headlight(Geo g) {
    // A deep arrowhead with its two light guides on different planes.
    const auto lens=[](float u,float v,float h){
        const float x=lerp(1.845f,2.308f,u);
        const float lo=section(u,{{0,.77f},{.284f,.525f},{.61f,.303f},{1,.176f}});
        const float hi=section(u,{{0,.811f},{.31f,.907f},{.609f,.873f},{.765f,.726f},{1,.211f}});
        return fender(x,lerp(lo,hi,v))+V3{.48f,.19f,1}*h;
    };
    skin(g,Mat{0x101922,.14f,.28f},21,8,[&](float u,float v){return lens(u,v,.009f);});
    for(float k:{0.f,1.f}) {
        skin(g,weave,21,1,[&](float u,float v){return lens(u,k,.009f*v);},k>0);
        skin(g,basalt,8,1,[&](float u,float v){return lens(k,u,.009f*v);},k==0);
        line(g,bead,20,[&](float u){return lens(u,k,.009f);},.0037f);
    }
    // The upper blade runs to the nose. The shorter return stops at the outer reflector.
    skin(g,daylight,20,2,[&](float u,float v){return lens(.076f+.877f*u,.073f+.086f*v,.015f);});
    skin(g,daylight,14,2,[&](float u,float v){return lens(.089f+.565f*u,.767f+.058f*v,.014f);});
    skin(g,bright,15,1,[&](float u,float v){return lens(.125f+.758f*u,.196f+.032f*v,.014f);});
    for(int i=0;i<3;++i) {
        float u=.335f+.062f*i;
        skin(g,satin,2,4,[&](float a,float b){return lens(u+.029f*a+.037f*b,.243f+.402f*b,.016f);});
    }
    const V3 p=lens(.665f,.514f,.023f),axis=unit(V3{1,.133f,.634f});
    g.cone(p-axis*.038f,p,.054f,.048f,basalt,16,false);
    g.torus(p,axis,.044f,.004f,bright,16,5);
    g.cone(p,p-axis*.009f,.041f,.032f,satin,16,false);
    g.cone(p-axis*.009f,p+axis*.004f,.032f,.025f,Mat{0x6a859c,.12f,.52f},16,false);
    g.cone(p+axis*.004f,p+axis*.009f,.025f,.018f,daylight,16);
    line(g,lit(0xff861a,1.1f),6,[](float u){
        float x=1.83f+.202f*u;
        return flank(x,.533f-.051f*u)+out*.003f;
    },.008f);
}

V3 tailLens(float u,float v,float lift) {
    const float y=lerp(.32f,.851f,u);
    const float lo=section(u,{{0,.702f},{.112f,.663f},{.38f,.646f},{.781f,.651f},{1,.713f}});
    const float hi=section(u,{{0,.737f},{.224f,.767f},{.459f,.77f},{.81f,.797f},{1,.803f}});
    return face(false,y,lerp(lo,hi,v))-forward*lift;
}

V3 guide(int bank,float u,float v,float lift) {
    float a=bank?.508f:.055f,b=bank?.981f:.472f;
    float y=lerp(a,b,.075f+.806f*u+v*lerp(-.075f,.119f,u));
    float z=lerp(.187f+.111f*u,.815f+.053f*u,v);
    return tailLens(y,z,lift);
}

void tailLights(Geo g) {
    skin(g,basalt,25,4,[](float u,float v){return tailLens(u,v,.012f);},true);
    for(float k:{0.f,1.f}) {
        skin(g,weave,25,1,[&](float u,float v){return tailLens(u,k,.012f*v);},k==0);
        skin(g,basalt,6,1,[&](float u,float v){return tailLens(k,u,.012f*v);},k>0);
    }
    for(int i=0;i<2;++i) {
        skin(g,resin,10,5,[&](float u,float v){return guide(i,u,v,.016f);},true);
        // Bevel the pocket into the housing around each swept light guide.
        const auto bevel=[&](float u,float v,float t){
            return guide(i,u+(2*u-1)*.026f*t,v+(2*v-1)*.078f*t,.019f-.007f*t);
        };
        for(float k:{0.f,1.f}) {
            skin(g,weave,10,1,[&](float u,float t){return bevel(u,k,t);},k>0);
            skin(g,weave,1,4,[&](float t,float v){return bevel(k,v,t);},k>0);
            skin(g,running,10,2,[&](float u,float v){return guide(i,u,.818f*k+.182f*v,.019f);},true);
            skin(g,running,2,4,[&](float u,float v){return guide(i,.927f*k+.073f*u,.18f+.64f*v,.019f);},true);
        }
        skin(g,bright,8,1,[&](float u,float v){return guide(i,.11f+.77f*u,.286f+.066f*v,.02f);},true);
    }
    line(g,running,7,[](float u){
        const float x=-2.156f+.244f*u;
        return flank(x,.702f+.037f*u)+out*.004f;
    },.007f);
    g.beam({-2.235f,0,.802f},{-2.231f,.18f,.802f},.023f,.029f,basalt);
}

void diffuser(Geo g,Mat paint) {
    const auto lower=[](float u,float v){
        const float y=.872f*u;
        float z=section(u,{{0,.14f},{.473f,.153f},{.658f,.182f},{.78f,.187f},{1,.205f}});
        return V3{-2.253f+.106f*u*u,y,z+.033f*v};
    };
    skin(g,weave,24,2,lower,true);
    for(float k:{0.f,1.f}) skin(g,basalt,24,1,[&](float u,float v){
        return lower(u,k)+V3{.33f,0,-.036f}*v;
    },k>0);
    for(float y:{.145f,.31f,.496f}) {
        const V3 p=lower(y/.872f,0);
        // Sweep the heel forward under the tray.
        const V3 a=p+V3{-.008f,0,.071f},b=p+V3{.017f,0,-.023f};
        const V3 c=p+V3{.361f,0,-.069f},d=p+V3{.361f,0,.023f};
        const V3 w=out*.009f;
        g.quad(a+w,d+w,c+w,b+w,basalt);
        g.quad(a-w,b-w,c-w,d-w,basalt);
        g.quad(a-w,a+w,b+w,b-w,weave);
        g.quad(a-w,d-w,d+w,a+w,weave);
        g.quad(b-w,b+w,c+w,c-w,basalt);
        g.quad(c-w,c+w,d+w,d-w,basalt);
    }
    for(float y:{.677f,.793f}) {
        const V3 p{-2.254f,y,.288f};
        g.tube(p+forward*.087f,p+forward*.231f,.061f,basalt,12);
        g.cone(p+forward*.139f,p+forward*.031f,.061f,.052f,satin,16,false);
        g.cone(p+forward*.031f,p,.052f,.049f,bright,16,false);
        g.torus(p,forward,.0465f,.0025f,bright,18,5);
        g.tube(p+forward*.083f,p,.044f,recess,16,false);
        g.tube(p+forward*.082f,p+forward*.081f,.044f,recess,12);
    }
    const auto lip=[](float u,float v){
        float y=lerp(.383f,.859f,u);
        float z=.344f+.041f*smooth(0,.39f,u)+.023f*smooth(.73f,1,u);
        return face(false,y,z)-forward*.012f+Up*(.024f*v);
    };
    skin(g,paint,16,2,lip,true);
    skin(g,basalt,16,1,[&](float u,float v){return lip(u,0)+forward*(.049f*v);});
    g.beam({-2.225f,.349f,.313f},{-2.215f,.533f,.328f},.018f,.021f,resin);
    g.beam({-2.235f,.363f,.316f},{-2.225f,.523f,.328f},.009f,.009f,lit(0xc51010,.7f));
}

void spoiler(Geo g,Mat paint) {
    const auto foil=[](float u,float v,float t){
        float sweep=.121f*v*v, rise=.031f*smooth(.61f,1,v);
        const float chord=.137f+.062f*smooth(.52f,.944f,v);
        float z=.966f+rise-.047f*u+.018f*std::sin(Pi*u);
        return V3{-2.26f+sweep+chord*u,.883f*v,z+t*(.012f+.02f*std::sin(Pi*u))};
    };
    for(float k:{0.f,1.f}) {
        skin(g,k?paint:basalt,7,17,[&](float u,float v){return foil(u,v,k);},k==0);
        skin(g,weave,17,1,[&](float u,float v){return foil(k,u,v);},k==0);
    }
    skin(g,paint,8,1,[&](float u,float v){return foil(u,1,v);},true);
    for(float y:{.24f,.76f}) {
        const V3 p=foil(.54f,y,0);
        g.beam(p+V3{.042f,0,-.11f},p,.039f,.064f,basalt);
        g.beam(p+V3{.017f,0,-.067f},p+V3{-.019f,0,-.005f},.046f,.027f,paint);
    }
}

} // namespace

void stingray(Geo g,const Spec& s,Mesh* hood) {
    Mesh body,panel;
    Geo half{body};
    Mat paint=lacquer(s.color);
    bodySides(half,paint);
    doors(half,paint);
    canopy(half,paint);
    engine(half);
    fascia(half,paint,true);
    fascia(half,paint,false);
    splitter(half);
    headlight(half);
    tailLights(half);
    diffuser(half,paint);
    spoiler(half,paint);
    if(hood) frontTub(half);
    lid({panel},paint);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,panel);
    g.box({-2.197f,0,.492f},{.037f,.437f,.18f},weave);
    g.box({-2.204f,0,.593f},{.042f,.465f,.018f},basalt);
    g.tube({-2.222f,0,.585f},{-2.229f,0,.585f},.009f,glass(),10);
}

void stingrayLamps(Geo g,Mat brake,bool reversing) {
    for(float side:{-1.f,1.f}) {
        for(int i=0;i<2;++i) {
            const auto lamp=[&](float u,float v){
                V3 p=guide(i,side>0?1-u:u,v,.023f);
                p.y*=side;
                return p;
            };
            for(int j=0;j<5;++j) {
                float a=.102f+.161f*j,b=a+.148f;
                g.quad(lamp(a,.41f),lamp(b,.41f),lamp(b,.767f),lamp(a,.767f),brake);
            }
            if(reversing&&i==0) g.quad(lamp(.141f,.25f),lamp(.856f,.25f),lamp(.856f,.374f),lamp(.141f,.374f),lit(0xfff5e4,6));
        }
    }
    g.beam({-2.246f,-.171f,.802f},{-2.246f,.171f,.802f},.009f,.012f,brake);
}

} // namespace night

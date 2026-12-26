#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat carbon{0x23282d,.27f,.37f}, graphite{0x101418,.31f,.29f};
constexpr Mat cavity{0x050608,.86f}, seal=rubber(0x0b0c0f);
constexpr Mat nickel=steel(0xb6bbc2,.26f), titanium=steel(0x887b68,.38f);
constexpr Mat accent{0xb6d83c,.29f,.32f}, optic=lit(0xe5f5ff,5.f);
constexpr Mat garnet{0x490a12,.18f,.27f}, red=lit(0xff190e,2.2f);
constexpr V3 along{1,0,0}, across{0,1,0};
constexpr float axle=1.385f, radius=.398f, sill=.122f;
constexpr float archIn=axle-radius, archOut=axle+radius;
constexpr float hoop=-.24f, scuttle=.845f, hinge=1.27f, tip=2.272f, tail=-2.10f;

template<class Path>
void bead(Geo g,Mat m,int count,float size,Path path) {
    V3 a=path(0.f);
    for(int i=1;i<=count;++i) {
        const V3 b=path(float(i)/count);
        g.tube(a,b,size,m,4,false);
        a=b;
    }
}

// The A-pillars sweep aft as the screen wraps around the driver's shoulders.
V3 screen(float u,float v) {
    float bend=v*v*(.64f+.36f*v*v);
    float x=lerp(1.249f-.404f*bend,.697f-.185f*bend,u);
    float z=lerp(.697f+.018f*bend,1.006f-.049f*bend,u)+.120f*u*(1-u);
    return {x,v*lerp(.467f,.388f,u),z};
}

V3 crown(float u,float v) {
    const V3 front=screen(1,v);
    V3 p=lerp(V3{hoop,.405f*v,1.036f-.062f*v*v*v},front,u);
    p.z+=.159f*u*(1-u);
    return p;
}

V3 belt(float x) {
    float y=section(x,{{tail,.204f},{-1.55f,.302f},{-.83f,.430f},{hoop,.478f},
                       {.37f,.488f},{scuttle,.467f},{hinge,.445f}});
    float z=section(x,{{tail,.714f},{-1.52f,.796f},{-.8f,.778f},{hoop,.754f},
                       {.37f,.734f},{scuttle,.715f},{hinge,.656f}});
    return {x,y,z};
}

V3 quarter(float u,float v) {
    const V3 end=screen(v,1);
    const V3 bottom=belt(lerp(hoop,scuttle,u));
    V3 p=lerp(bottom,crown(u,1),v);
    p+=(end-lerp(screen(0,1),screen(1,1),v))*u;
    p.y+=.085f*v*(1-v)*(1-u);
    return p;
}

void greenhouse(Geo g,Mat paint) {
    skin(g,glass(0x243747),14,20,screen,true);
    skin(g,paint,14,11,crown);
    // Painted returns around the side pane share its curved perimeter.
    const auto pane=[](float u,float v) {
        float r=2*v-1;
        float a=.044f+.036f*r*r*r*r, b=.957f-.026f*r*r*r*r;
        return quarter(lerp(a,b,u),.119f+.785f*v);
    };
    skin(g,glass(0x1e3040),14,9,pane,true);
    for(float side:{0.f,1.f}) {
        skin(g,paint,14,3,[&](float u,float v){
            return lerp(quarter(u,side),pane(u,side),v);
        },side==0);
        skin(g,paint,9,3,[&](float u,float v){
            return lerp(quarter(side,u),pane(side,u),v);
        },side==1);
        bead(g,seal,10,.005f,[&](float u){return pane(u,side);});
        bead(g,seal,8,.005f,[&](float u){return pane(side,u);});
        bead(g,seal,14,.008f,[&](float u){return screen(side,u);});
    }
    bead(g,graphite,12,.019f,[](float t){return screen(t,1);});
    bead(g,seal,9,.009f,[&](float t){return pane(.29f+.017f*t,t);});
    bead(g,seal,9,.003f,[](float t){return quarter(0,t);});
    bead(g,seal,10,.003f,[](float t){return crown(t,.35f);});
    bead(g,seal,9,.003f,[](float t){return crown(0,t);});
    bead(g,seal,7,.003f,[](float t){return crown(1,.35f+.65f*t);});
    // Trimmed scoop opening behind the roof, over the intake plenum.
    const auto roofVent=[](float u,float v){
        float x=lerp(-1.183f,-.246f,u);
        float h=section(x,{{-1.183f,.872f},{-.911f,.954f},{-.408f,1.06f},{-.246f,1.07f}});
        float angle=v*1.51f;
        return V3{x,(.070f+.102f*u)*std::sin(angle),h-(.042f+.080f*u)*(1-std::cos(angle))};
    };
    skin(g,carbon,14,8,roofVent);
    skin(g,cavity,8,1,[&](float u,float v){
        V3 p=roofVent(1,u);
        return lerp(p,V3{p.x,p.y,.985f-.041f*u*u},v);
    },true);
    bead(g,graphite,9,.004f,[&](float t){return roofVent(1,t)-Up*.004f;});
    bead(g,carbon,10,.009f,[&](float t){return roofVent(t,0)+Up*(.011f-.020f*t);});
}

// The sides of the detachable panel taper inward at the splitter.
V3 hoodTop(float x,float v) {
    const float width=section(x,{{hinge,.445f},{1.53f,.393f},{1.81f,.357f},{2.02f,.391f},{tip,.313f}});
    float z=section(x,{{hinge,.681f},{1.44f,.632f},{1.72f,.553f},{1.995f,.491f},{tip,.414f}});
    const float swell=smooth(hinge,1.74f,x)*smooth(tip,2.05f,x);
    float y=width*v;
    z-=.025f*v*v+.013f*swell*std::sin(Pi*v)*std::sin(Pi*v);
    return {x-.038f*v*v*smooth(1.99f,tip,x),y,z};
}

void frontPanel(Geo g,Mat paint) {
    const auto top=[](float u,float v){return hoodTop(lerp(hinge,tip,u),v);};
    const auto lining=[&](float u,float v){return top(u,v)-Up*(.014f+.024f*(1-v*v));};
    skin(g,paint,21,12,top);
    skin(g,carbon,13,5,lining,true);
    skin(g,seal,21,1,[&](float u,float v){return lerp(top(u,1),lining(u,1),v);});
    for(float end:{0.f,1.f}) {
        skin(g,graphite,12,1,[&](float u,float v){return lerp(top(end,u),lining(end,u),v);},end>0);
        bead(g,seal,10,.003f,[&](float t){return top(end,t);});
    }
    bead(g,seal,17,.003f,[&](float t){return top(t,1);});
    // NACA-like hot air outlet below the single wiper.
    const auto exitSlot=[&](float u,float v){
        float x=1.405f+.317f*u-.039f*v*v;
        float w=.485f*std::sqrt(std::max(0.f,1-u*u))+.047f;
        return hoodTop(x,w*v)+Up*.003f;
    };
    skin(g,graphite,10,6,exitSlot);
    for(float a:{.04f,.21f,.39f,.57f}) {
        skin(g,carbon,2,6,[&](float u,float v){return exitSlot(a+.080f*u,v)+Up*(.011f*(1-u));});
    }
    bead(g,carbon,10,.006f,[&](float t){return exitSlot(t,1);});
}

void cowl(Geo g,Mat paint) {
    // Triangular infill ahead of the deeply curved windscreen base.
    skin(g,paint,8,20,[](float u,float v){
        V3 p=lerp(screen(0,v),hoodTop(hinge,v),u);
        p+=(belt(lerp(scuttle,hinge,u))-lerp(belt(scuttle),belt(hinge),u))*(v*v);
        return p;
    });
    skin(g,carbon,14,6,[](float u,float v){
        V3 p=hoodTop(lerp(hinge,tip,u),v);
        p.z-=.045f+.047f*(1-v*v);
        return p;
    });
    skin(g,graphite,14,2,[](float u,float v){
        V3 p=hoodTop(lerp(hinge,tip,u),1);
        p.z-=.014f+v*.031f;
        return p;
    });
    for(float k:{.28f,.71f}) g.tube({1.34f,.238f*k,.527f},{2.19f,.23f*k,.320f},.023f,carbon,7);
}

V3 engineCover(float x,float v) {
    const V3 edge=belt(x);
    const float high=section(x,{{tail,.728f},{-1.79f,.806f},{-1.27f,.877f},{-.64f,.973f},{hoop,1.036f}});
    V3 p{x,edge.y*v,lerp(high,edge.z,v*v)};
    // Match the hoop and blend into the pair of rear haunches.
    const V3 join=bezier(crown(0,0),{hoop,.364f,1.036f},{hoop,.453f,.996f},belt(hoop),v);
    p+=(join-V3{hoop,.478f*v,lerp(1.036f,.754f,v*v)})*smooth(-1.24f,hoop,x);
    return p;
}

void rearDeck(Geo g,Mat paint) {
    // Two patches let the transverse roof seam meet the door seam precisely.
    const auto cover=[](float u,float v){
        float x=lerp(tail,hoop,u);
        V3 p=engineCover(x,v);
        const V3 join=engineCover(hoop,v);
        const V3 header=v<.65f?crown(0,v/.65f):quarter(0,(1-v)/.35f);
        return p+(header-join)*smooth(-.95f,hoop,x);
    };
    skin(g,carbon,24,10,[&](float u,float v){return cover(u,v*.65f);});
    skin(g,paint,24,6,[&](float u,float v){return cover(u,.65f+.35f*v);});
    bead(g,seal,17,.003f,[&](float t){return cover(t,.65f);});
    for(int i=0;i<9;++i) {
        const float a=.235f+.054f*i;
        const auto slit=[&](float u,float v){
            V3 p=cover(a+.032f*u+.033f*v,.346f+.255f*v);
            return p+Up*(.003f+.012f*u);
        };
        skin(g,graphite,1,5,slit);
        skin(g,cavity,5,1,[&](float u,float v){return slit(1,u)-Up*(.016f*v);},true);
    }
    bead(g,carbon,10,.011f,[&](float t){return cover(.261f+.296f*t,0)+Up*.005f;});
}

// A deep narrow tub, suspended inside the two long open side channels.
V3 rim(float x) {
    V3 p=x<=hinge?belt(x):hoodTop(x,1);
    const float reach=section(x,{{tail,.224f},{-1.61f,.330f},{-.74f,.524f},{-.25f,.559f},
                                {.38f,.573f},{.86f,.531f},{1.146f,.436f},{1.63f,.316f},{tip,.273f}});
    const float z=section(x,{{tail,.597f},{-1.41f,.672f},{-.86f,.648f},{-.24f,.613f},
                             {.56f,.573f},{.884f,.531f},{1.441f,.469f},{tip,.343f}});
    return {p.x,reach,z};
}

V3 door(float x,float v) {
    V3 a=x<=hinge?belt(x):hoodTop(x,1);
    V3 b=rim(x);
    V3 p=lerp(a,b,v);
    p.y+=.091f*v*(1-v)*smooth(1.44f,.56f,x);
    return p;
}

V3 belly(float x) {
    float y=section(x,{{tail,.115f},{-1.71f,.186f},{-1.12f,.246f},{-.65f,.342f},
                       {.16f,.397f},{.714f,.343f},{1.165f,.226f},{1.64f,.137f},{tip,.112f}});
    float z=section(x,{{tail,.331f},{-1.616f,.178f},{-.939f,sill},{.699f,sill},
                       {1.15f,.157f},{1.569f,.268f},{tip,.343f}});
    return {rim(x).x,y,z};
}

V3 tub(V3 a,V3 b,float v) {
    V3 p=lerp(a,b,v);
    p.y+=v*(1-v)*(.242f-.388f*v);
    return p;
}

V3 tub(float x,float v) { return tub(rim(x),belly(x),v); }

void monocoque(Geo g,Mat paint) {
    for(auto interval:{V2{tail,hoop},V2{hoop,scuttle},V2{scuttle,hinge},V2{hinge,tip}}) {
        const int n=interval.x<hoop?19:12;
        const auto at=[&](float u){return lerp(interval.x,interval.y,u);};
        skin(g,interval.x==hinge?graphite:paint,n,5,[&](float u,float v){return door(at(u),v);});
        skin(g,carbon,n,7,[&](float u,float v){return tub(at(u),v);});
        skin(g,graphite,n,2,[&](float u,float v){
            V3 p=belly(at(u));
            p.y*=v;
            return p;
        },true);
    }
    bead(g,seal,6,.0034f,[](float t){return door(hoop,t);});
    bead(g,seal,7,.0034f,[](float t){return door(scuttle-.144f*t,t);});
    bead(g,seal,14,.0034f,[](float t){return rim(lerp(hoop,.701f,t));});
    bead(g,seal,7,.004f,[](float t){return tub(hoop-.383f*t,t);});
    bead(g,seal,6,.004f,[](float t){return tub(.701f-.402f*t,t);});
    bead(g,graphite,8,.009f,[](float t){return door(-.195f+.126f*t,.483f);});
    // A narrow folded step on the sill, separated from the outboard floor.
    skin(g,carbon,16,3,[](float u,float v){
        const float x=lerp(-.957f,.827f,u);
        V3 p=tub(x,.92f);
        p.y+=.142f*std::sin(Pi*u)*v;
        p.z+=v*(.021f-.036f*std::sin(Pi*u));
        return p;
    });
    skin(g,graphite,6,3,[](float u,float v){
        V3 p=tub(tail,v);
        p.y*=u;
        return p;
    },false);
    skin(g,carbon,6,2,[](float u,float v){
        V3 p=door(tip,v);
        p.y*=u;
        return p;
    },true);
}

// The longitudinal blade has no outer wall between the axles. At each end
// the same edge grows into the inside crown of a separate wheel fairing.
V3 inner(float x) {
    const V3 root=rim(x);
    const float gap=section(x,{{tail,.414f},{-1.78f,.257f},{-1.226f,.154f},{-.71f,.03f},
                               {-.487f,0},{.493f,0},{.818f,.052f},{1.282f,.149f},
                               {1.53f,.194f},{1.724f,.115f},{1.846f,0},{2.091f,0}});
    const float level=section(x,{{tail,.728f},{-1.72f,.788f},{-1.16f,.723f},{-.66f,.659f},
                                 {-.24f,.613f},{.524f,.576f},{.874f,.608f},{1.28f,.701f},
                                 {1.56f,.655f},{1.765f,.529f},{1.846f,.496f},{2.091f,.435f}});
    const float outer=smooth(-.458f,-.83f,x)+smooth(.463f,.795f,x);
    const float bridge=smooth(1.66f,1.846f,x);
    const float reach=x+.181f*smooth(1.846f,2.091f,x);
    return lerp(V3{x,root.y+gap,lerp(root.z,level,outer)},hoodTop(reach,1),bridge);
}

float shoulderZ(float x) {
    return section(x,{{tail,.784f},{-1.914f,.806f},{-1.385f,.884f},{-1.15f,.872f},
        {-.91f,.822f},{-.626f,.745f},{-.265f,.666f},{.334f,.608f},{.694f,.631f},
        {.956f,.706f},{1.19f,.759f},{axle,.781f},{1.614f,.747f},{1.783f,.673f},
        {1.948f,.541f},{2.091f,.391f}});
}

V3 spine(float x) {
    float y=section(x,{{tail,.856f},{-1.49f,.813f},{-.927f,.791f},{-.206f,.754f},
                       {.338f,.742f},{.862f,.781f},{1.384f,.796f},{1.95f,.814f},{2.091f,.768f}});
    return {x,y,shoulderZ(x)};
}

float outside(float x) {
    return section(x,{{tail,.876f},{-1.93f,.929f},{-1.62f,.958f},{-1.33f,.961f},
        {-.982f,.944f},{-.577f,.852f},{-.241f,.812f},{.429f,.803f},{.855f,.896f},
        {1.17f,.944f},{axle,.951f},{1.74f,.939f},{1.952f,.926f},{2.091f,.891f}});
}

V3 shoulder(float x,float v) {
    V3 a=inner(x),b=spine(x);
    const float t=v*(2-v);
    return {lerp(a.x,b.x,t),lerp(a.y,b.y,v),lerp(a.z,b.z,t)-.046f*v*(1-t)};
}

V3 lip(float x,float z) {
    return {x,outside(x)-.035f*smooth(.489f,.153f,z),z};
}

V3 overhang(float x,float z,float v) {
    const V3 a=spine(x),b=lip(x,z);
    float tight=smooth(.79f,.38f,std::abs(x));
    return bezier(a,{x,lerp(a.y,b.y,.704f),a.z},
        {x,b.y,a.z+(b.z-a.z)*(.426f+.33f*tight)},b,v);
}

float apron(float x) {
    return section(x,{{tail,.458f},{-1.927f,.373f},{-archOut,.248f},{-archIn,.248f},
            {-.797f,.285f},{-.467f,.606f},{-.18f,.615f},{.38f,.571f},{.62f,.584f},
            {.746f,.537f},{.944f,.208f},{archIn,.189f},{archOut,.189f},{1.89f,.217f},
            {2.019f,.343f},{2.091f,.367f}});
}

// Use the arch spring line as a common edge before rolling down the spats.
V3 spat(float x,float v) {
    const float low=apron(x);
    const float join=x>0?.347f:.364f;
    const float stationX=std::abs(x);
    const float distance=std::min(std::abs(stationX-archIn),std::abs(stationX-archOut));
    const float k=smooth(.123f,0,distance);
    const V3 curve=overhang(x,low,v);
    if(k==0) return curve;
    V3 edge=v<.75f?overhang(x,join,v/.75f):lip(x,lerp(join,low,4*v-3));
    return lerp(curve,edge,k);
}

void arch(Geo g,Mat paint,bool front) {
    const float x0=front?axle:-axle, z0=front?.347f:.364f;
    const float rise=front?.392f:.407f;
    const auto arc=[&](float u){
        return lip(x0-radius*std::cos(Pi*u),z0+rise*std::sin(Pi*u));
    };
    skin(g,paint,32,6,[&](float u,float v){
        V3 p=arc(u);
        return overhang(p.x,p.z,v);
    });
    const auto returnEdge=[&](float u,float v){
        V3 p=arc(u);
        p.y-=.035f*v;
        p.z+=.004f*v;
        return p;
    };
    skin(g,graphite,32,1,returnEdge);
    // Keep the steering sweep free at the sides of the arch.
    skin(g,seal,32,2,[&](float u,float v){
        V3 p=returnEdge(u,1);
        p.y=lerp(p.y,front?.561f:.585f,v);
        p.z+=.012f*v;
        return p;
    });
    for(float end:{0.f,1.f}) {
        const float x=x0+radius*(2*end-1);
        float low=front?.189f:.248f;
        skin(g,seal,4,1,[&](float u,float v){
            V3 p=lip(x,lerp(low,z0,u));
            p.y=lerp(p.y,front?.548f:.581f,v);
            return p;
        },end==1);
    }
}

void blades(Geo g,Mat paint) {
    for(auto range:{V2{tail,-archIn},V2{-archIn,archIn},V2{archIn,1.846f},V2{1.846f,2.091f}}) {
        const int n=range.x==tail?20:range.x<0?29:range.y<2?15:7;
        const auto at=[&](float u){return lerp(range.x,range.y,u);};
        skin(g,paint,n,8,[&](float u,float v){return shoulder(at(u),v);});
        skin(g,graphite,n,2,[&](float u,float v){
            return inner(at(u))-Up*(.028f*v);
        },true);
    }
    skin(g,paint,21,6,[](float u,float v){
        float x=lerp(tail,-.487f,u);
        V3 root=door(x,smooth(-1.37f,-.487f,x));
        V3 p=lerp(root,inner(x),v);
        p.z-=.144f*v*(1-v)*smooth(-.487f,-1.48f,x);
        return p;
    });
    bead(g,seal,11,.003f,[](float t){return shoulder(lerp(-1.98f,-.68f,t),.046f);});
    arch(g,paint,false);
    arch(g,paint,true);
    // The thin waist turns down well behind each wheel into a swept spat.
    for(auto range:{V2{tail,-archOut},V2{-archIn,archIn},V2{archOut,2.091f}}) {
        const int n=range.x==-archIn?43:11;
        const auto xAt=[&](float t){return lerp(range.x,range.y,t);};
        const auto edge=[&](float t){float x=xAt(t);return lip(x,apron(x));};
        skin(g,paint,n,8,[&](float u,float v){return spat(xAt(u),v);});
        skin(g,graphite,n,2,[&](float u,float v){
            V3 p=edge(u);
            p.y-=v*.039f;
            p.z-=.009f*v;
            return p;
        },true);
        skin(g,carbon,n,4,[&](float u,float v){
            V3 p=edge(u)-across*.039f-Up*.009f;
            V3 root=inner(p.x)-Up*.028f;
            return bezier(p,p-across*.083f,root+across*.083f,root,v);
        });
    }
    // The camera pods sit on the ends of the upper blades.
    g.beam({.662f,.821f,.577f},{.826f,.943f,.525f},.044f,.029f,carbon);
    g.ellipsoid({.810f,.943f,.523f},{.093f,.0395f,.026f},graphite,14,6);
    g.tube({.741f,.944f,.523f},{.721f,.944f,.523f},.016f,nickel,10);
    g.tube({.723f,.944f,.523f},{.718f,.944f,.523f},.013f,{0x233849,.09f,.54f},10);
    g.beam({.821f,.981f,.526f},{.869f,.974f,.532f},.006f,.008f,lit(0xff9729,1.2f));
    for(int i=0;i<4;++i) {
        const float x=.662f+.070f*i;
        g.beam({x,outside(x)-.008f,.568f},{x+.047f,outside(x+.047f)-.007f,.563f},
               .017f,.012f,nickel);
    }
}

// The outer blade is a fence set off from the sill, not a solid rocker.
void tunnel(Geo g) {
    const auto floorEdge=[](float u,float v){
        float x=lerp(-.975f,.971f,u);
        float w=section(x,{{-.975f,.846f},{-.876f,.882f},{-.162f,.791f},{.476f,.856f},{.971f,.918f}});
        float z=.096f+.036f*std::cos(.5f*Pi*v)+.013f*smooth(.804f,.971f,x);
        return V3{x,lerp(.409f,w,v),z};
    };
    skin(g,carbon,22,5,floorEdge);
    skin(g,graphite,22,1,[&](float u,float v){return floorEdge(u,v)-Up*.017f;},true);
    skin(g,graphite,22,1,[&](float u,float v){return floorEdge(u,0)-Up*(v*.017f);},true);
    skin(g,carbon,22,2,[&](float u,float v){return floorEdge(u,1)-Up*(v*.017f);});
    bead(g,accent,19,.0035f,[&](float t){return floorEdge(t,1);});
    for(float end:{0.f,1.f}) {
        skin(g,graphite,5,1,[&](float u,float v){return floorEdge(end,u)-Up*(v*.017f);},end>0);
    }
    const auto vane=[](float u,float v) {
        V3 a=bezier({.391f,.840f,.096f},{.454f,.881f,.247f},{.729f,.886f,.379f},{.610f,.841f,.563f},u);
        V3 b=bezier({.978f,.915f,.109f},{.807f,.906f,.224f},{.684f,.883f,.442f},{.718f,.858f,.555f},u);
        return lerp(a,b,v)-across*(.096f*v*(1-v));
    };
    skin(g,carbon,13,4,vane);
    skin(g,graphite,13,3,[&](float u,float v){return vane(u,v)-across*.017f;},true);
    for(float end:{0.f,1.f}) skin(g,carbon,13,1,[&](float u,float v){
        return vane(u,end)-across*(.017f*v);
    },end==0);
    bead(g,accent,10,.004f,[&](float t){return vane(t,0);});
    // Exposed upper and lower wishbones inside the front wheel pods.
    for(float z:{.237f,.461f}) {
        const V3 joint{1.385f,.615f,z};
        for(float x:{1.091f,1.689f}) {
            V3 p{x,x<1.2f?.319f:.167f,z+.025f};
            g.beam(p,joint,.043f,.019f,graphite);
            g.tube(p,lerp(p,joint,.139f),.016f,nickel,7);
        }
    }
    g.tube({1.341f,.609f,.271f},{1.112f,.389f,.553f},.012f,titanium,8);
    g.tube({1.357f,.601f,.254f},{1.295f,.530f,.330f},.019f,carbon,8);
}

void splitter(Geo g,Mat paint) {
    // The nose of the clam wraps around a void. The two small struts link
    // it to the lower wing, leaving the suspension visible through the gap.
    const auto mouth=[](float u){
        return u<.75f?shoulder(2.091f,u/.75f):overhang(2.091f,.367f,(u-.75f)*4);
    };
    const auto leading=[&](float u,float v){
        V3 p=mouth(u);
        return p+V3{.012f*std::sin(Pi*v)-.025f*v*v,-.007f*v,-.026f*v};
    };
    skin(g,paint,16,4,leading,true);
    skin(g,graphite,16,1,[&](float u,float v){
        return lerp(leading(u,1),V3{1.971f,leading(u,1).y,.341f},v);
    },true);
    const auto wing=[](float u,float v,float k){
        float w=.914f*v;
        float x=lerp(1.816f+.108f*v*v,2.315f-.069f*v*v-.171f*v*v*v*v,u);
        float z=.123f-.024f*std::sin(Pi*u)+.029f*smooth(.56f,.97f,v)+.009f*v*v;
        return V3{x,w,z+k*(.015f+.031f*std::sin(Pi*u))};
    };
    for(float end:{0.f,1.f}) {
        skin(g,end?carbon:graphite,8,16,[&](float u,float v){return wing(u,v,end);},end==0);
        skin(g,graphite,16,1,[&](float u,float v){return wing(end,u,v);},end==0);
    }
    skin(g,graphite,8,1,[&](float u,float v){return wing(u,1,v);},true);
    bead(g,accent,16,.004f,[&](float t){return wing(1,t,1);});
    const auto fence=[&](float u,float v){
        V3 p=wing(u,.852f+.144f*u,1);
        p.z+=v*(.046f+.048f*std::sin(Pi*u));
        p.x-=.051f*v;
        return p;
    };
    skin(g,carbon,8,3,fence,true);
    bead(g,accent,8,.004f,[&](float t){return fence(t,1);});
    skin(g,carbon,9,5,[&](float u,float v){
        V3 p=lerp(wing(.19f,.38f+.46f*v,1),wing(.70f,.35f+.48f*v,1),u);
        p.z+=.069f*(1-u)+.024f*std::sin(Pi*v);
        return p;
    });
    g.beam({2.157f,.185f,.129f},{2.203f,.164f,.370f},.012f,.083f,carbon);
    g.beam({1.934f,.844f,.162f},{1.915f,.817f,.302f},.039f,.054f,graphite);
    g.beam({2.158f,0,.328f},{2.145f,.188f,.316f},.031f,.027f,carbon);
}

// Parametrise the triangular optic directly on the two crowned patches.
// The outer edge falls over the radius of the fender.
V3 lens(float a,float b,float lift) {
    float x=1.948f-.099f*b;
    float y=.795f+.119f*a;
    V3 crest=spine(x);
    V3 p=y<=crest.y?shoulder(x,(y-inner(x).y)/(crest.y-inner(x).y)):
        spat(x,.563f*(y-crest.y)/(outside(x)-crest.y));
    return p+V3{.695f,.028f,.72f}*lift;
}

void headlight(Geo g) {
    const auto outline=[](float u,float r,float lift){
        float a=Tau*u;
        return lens(r*(std::cos(a)-.169f*std::cos(2*a)),r*(std::sin(a)+.158f*std::sin(2*a)),lift);
    };
    skin(g,nickel,24,2,[&](float u,float v){return outline(u,1-.066f*v,.007f+.002f*v);});
    skin(g,{0x10202b,.105f,.49f},24,4,[&](float u,float v){
        return outline(u,.934f-.854f*v,.010f+.005f*v);
    });
    bead(g,seal,24,.004f,[&](float t){return outline(t,1,.006f);});
    const V3 at=lens(.025f,0,.022f),axis=unit(V3{1,.048f,.68f});
    g.cone(at-axis*.021f,at,.055f,.046f,graphite,12,false);
    g.cone(at,at+axis*.006f,.046f,.039f,nickel,12,false);
    g.cone(at+axis*.006f,at+axis*.014f,.039f,.029f,glass(0x5b7485),12);
    g.cone(at+axis*.014f,at+axis*.019f,.027f,.02f,optic,12);
    for(float sign:{-1.f,1.f}) {
        // Forked metal carriers sit either side of the exposed projector.
        bead(g,titanium,6,.012f,[&](float t){
            return lens(-.58f+1.038f*t,sign*(.286f+.261f*t),.021f);
        });
        bead(g,nickel,4,.005f,[&](float t){
            return lens(-.58f+.327f*t,sign*(.286f-.201f*t),.022f);
        });
        g.tube(lens(.458f,sign*.547f,.024f),lens(.458f,sign*.547f,.035f),.008f,seal,8);
    }
    bead(g,optic,8,.010f,[](float t){return lens(-.38f+.818f*t,-.602f-.093f*t,.024f);});
    bead(g,optic,5,.005f,[](float t){return lens(-.583f-.158f*t,-.381f+.586f*t,.019f);});
}

V3 tailLens(float u,float v,float depth=0) {
    float y=.646f+.228f*u-.039f*v*v;
    float z=.491f+.231f*v-.025f*u*u;
    float x=tail-.015f+.079f*u*u+.019f*(1-v)-depth;
    return {x,y,z};
}

void tailLight(Geo g,Mat paint) {
    skin(g,graphite,12,7,[](float u,float v){return tailLens(u,v);},true);
    skin(g,garnet,9,4,[](float u,float v){return tailLens(.052f+.875f*u,.277f+.338f*v,.004f);},true);
    for(float v:{.138f,.203f,.708f,.809f}) {
        skin(g,v<.25f?nickel:garnet,10,1,[&](float u,float t){
            return tailLens(.046f+.906f*u,v+.032f*t,.009f);
        },true);
    }
    // Raised outer rim of each lamp and the folded trailing edge of the fender.
    const auto side=[](float u,float v){
        V3 a=tailLens(1,u);
        V3 b=overhang(tail,.458f,1-u);
        b.y+=.039f*std::sin(Pi*u);
        return lerp(a,b,v)-along*(.078f*v*(1-v));
    };
    skin(g,paint,9,4,side);
    skin(g,carbon,10,2,[](float u,float v){
        return lerp(tailLens(u,1),shoulder(tail,u),v);
    },true);
    skin(g,carbon,10,2,[](float u,float v){
        const V3 p=tailLens(u,0);
        return lerp(p,V3{-2.011f,lerp(.622f,.889f,u),.386f+.078f*u},v);
    });
    skin(g,carbon,8,2,[](float u,float v){
        return lerp(tailLens(0,u),V3{-1.929f,.601f,.34f+.351f*u},v);
    },true);
    bead(g,graphite,8,.009f,[&](float t){return side(t,0);});
    bead(g,red,9,.005f,[](float t){return tailLens(.043f+.865f*t,.852f,.013f);});
    // Suspension links are visible between the body and the arched diffuser.
    g.tube({-1.923f,.132f,.563f},{-1.872f,.608f,.416f},.018f,nickel,8);
    g.tube({-1.866f,.153f,.426f},{-1.938f,.607f,.651f},.022f,carbon,8);
    g.tube({-1.885f,.188f,.619f},{-1.931f,.611f,.575f},.015f,titanium,7);
}

V3 wing(float u,float v,float t) {
    float x=lerp(-2.185f+.048f*v*v,-1.889f+.016f*v*v,u);
    float z=.856f-.086f*v*v-.035f*u-.021f*std::sin(Pi*u);
    float h=.016f+.028f*std::sin(Pi*u);
    return {x,.622f*v,z+h*t};
}

void tailWing(Geo g,Mat paint) {
    for(float k:{0.f,1.f}) {
        skin(g,k?carbon:graphite,7,15,[&](float u,float v){return wing(u,v,k);},k==0);
        skin(g,carbon,15,2,[&](float u,float v){return wing(k,u,v);},k==0);
    }
    skin(g,paint,7,2,[](float u,float v){return wing(u,1,v);},true);
    const auto stanchion=[](float u,float v){
        V3 p=wing(u,.986f,0);
        return lerp(p,V3{lerp(-2.091f,-1.892f,u),.628f,.673f+.05f*u},v);
    };
    skin(g,carbon,7,3,stanchion);
    skin(g,graphite,7,2,[&](float u,float v){return stanchion(u,v)-across*.021f;},true);
    g.beam({-2.085f,.252f,.69f},{-2.074f,.231f,.824f},.026f,.070f,carbon);
    // A slender bridge frames the exhausts below the active element.
    const auto bridge=[](float u,float v){
        V3 p=lerp(belt(tail),inner(tail),u);
        p.z-=.144f*u*(1-u);
        p.z-=v*(.067f-.023f*u);
        p.x+=.045f*v;
        return p;
    };
    skin(g,paint,14,3,bridge);
    bead(g,nickel,12,.005f,[&](float t){return bridge(t,1);});
}

void exhaust(Geo g,const Spec& s) {
    // Recess the heat shield behind both lips.
    skin(g,titanium,12,5,[](float u,float v){
        float a=Pi*(u-.5f);
        return V3{lerp(-2.053f,-2.069f,v),.204f*std::cos(a)*v,.641f+.08f*std::sin(a)};
    },true);
    const V3 end=s.tailpipe;
    const float r=s.outlet;
    const auto pipe=[&](float u,float v,float size){
        const float a=Tau*u;
        return end+V3{.146f*v,size*std::cos(a),size*std::sin(a)};
    };
    skin(g,titanium,22,2,[&](float u,float v){return pipe(u,v,r+.007f);});
    skin(g,nickel,22,1,[&](float u,float v){return pipe(u,0,r+.007f*(1-v));},true);
    skin(g,graphite,22,1,[&](float u,float v){return pipe(u,.40f*v,r);},true);
    g.tube(end+along*.046f,end+along*.042f,r,cavity,20);
}

V3 diffuserEdge(float v) {
    // Cross section of the twin venturis, including the central rain lamp keel.
    float y=section(v,{{0,0},{.137f,.064f},{.265f,.142f},{.52f,.494f},{.685f,.661f},
                       {.845f,.706f},{1,.689f}});
    float z=section(v,{{0,.159f},{.137f,.205f},{.265f,.438f},{.52f,.408f},{.685f,.318f},
                       {.845f,.219f},{1,.138f}});
    return {-2.152f+.109f*v*v,y,z};
}

void diffuser(Geo g) {
    const auto tunnelSkin=[](float u,float v){
        V3 outlet=diffuserEdge(v);
        V3 throat{-.927f,.581f*v,sill+.041f*v*v};
        V3 p=lerp(throat,outlet,u);
        p.z=lerp(throat.z,outlet.z,u*u*(1.45f-.45f*u));
        p.y-=.304f*u*(1-u)*v;
        return p;
    };
    skin(g,carbon,12,26,tunnelSkin,true);
    skin(g,graphite,9,26,[&](float u,float v){return tunnelSkin(u,v)-Up*.017f;});
    skin(g,carbon,26,1,[](float u,float v){return diffuserEdge(u)-Up*(.017f*v);});
    bead(g,accent,27,.0045f,[](float t){return diffuserEdge(t);});
    skin(g,graphite,22,5,[](float u,float v){
        V3 p=diffuserEdge(.845f*u);
        V3 b{-2.12f+.083f*u,.646f*u,.591f-.106f*u*u};
        return lerp(p,b,v)+along*(.342f*v*(1-v));
    },true);
    skin(g,carbon,9,4,[&](float u,float v){
        V3 p=tunnelSkin(u,1);
        return p+V3{.043f*v,.142f*v*smooth(.746f,1,u),.034f*v*v};
    },true);
    for(float k:{.348f,.601f}) {
        skin(g,graphite,12,2,[&](float u,float v){
            V3 p=tunnelSkin(u,k);
            p.z=lerp(p.z-.007f,.113f+.026f*u,v);
            p.x+=.133f*v*u;
            return p;
        },true);
    }
    // Folded crash beam below the plate, with cooling ribs swept inboard.
    skin(g,carbon,13,4,[](float u,float v){
        return V3{-2.140f+.091f*u*u+.035f*v,.570f*u,.445f+.141f*v-.075f*u*u};
    },true);
    for(int i=0;i<5;++i) {
        float y=.246f+.054f*i;
        float x=-2.139f+.091f*y*y/(.570f*.570f);
        g.beam({x,y,.473f},{x+.045f,y+.049f,.562f-.094f*y},.011f,.015f,graphite);
    }
}

} // namespace

void fitValkyrieCabin(std::span<Vertex> interior) {
    // The door cards and seat bolsters sit above open air. Follow the same
    // taper as the carbon tub, leaving room for its shell between vertices.
    for (Vertex& vertex:interior) {
        V3& p=vertex.p;
        if (std::abs(p.y)<.25f || p.z>.68f) continue;
        const V3 top=rim(p.x);
        if (p.z>=top.z) continue;
        const V3 bottom=belly(p.x);
        const float v=sat((top.z-p.z)/(top.z-bottom.z));
        const float inside=tub(top,bottom,v).y-.025f;
        p.y=clamp(p.y,-inside,inside);
    }
}

void valkyrie(Geo g,const Spec& s,Mesh* hood) {
    Mesh body,panel;
    Geo half{body};
    Mat paint=lacquer(s.color);
    greenhouse(half,paint);
    rearDeck(half,paint);
    cowl(half,paint);
    monocoque(half,paint);
    blades(half,paint);
    tunnel(half);
    splitter(half,paint);
    headlight(half);
    tailLight(half,paint);
    tailWing(half,paint);
    exhaust(half,s);
    diffuser(half);
    frontPanel({panel},paint);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,panel);

    // Single central wiper, high stop lamp, number plate carrier and fog light.
    bead(g,graphite,10,.008f,[](float t){return screen(.024f+.824f*t,0)+V3{.006f,0,.007f};});
    g.beam({1.337f,0,.659f},{.985f,0,.893f},.015f,.011f,carbon);
    g.box({-2.168f,0,.853f},{.029f,.038f,.038f},graphite);
    g.box(s.plate+along*.038f,{.037f,.381f,.156f},graphite);
    g.box(s.plate+V3{.027f,0,.08f},{.019f,.393f,.01f},carbon);
    g.box({-2.128f,0,.350f},{.043f,.079f,.115f},seal);
    for(int i=0;i<4;++i)
        g.beam({-2.152f,-.025f,.313f+i*.023f},{-2.152f,.025f,.313f+i*.023f},.007f,.012f,garnet);
}

void valkyrieLamps(Geo g,Mat brake,bool reversing) {
    const Mat white=reversing?lit(0xfff6ea,6):Mat{0x62686c,.2f,.37f};
    for(float side:{-1.f,1.f}) {
        const auto light=[&](float u,float v,float w,float h,Mat m){
            const auto corner=[&](float a,float b){
                V3 p=tailLens(u+side*a*w,v+b*h,.015f);
                p.y*=side;
                return p;
            };
            g.quad(corner(-1,-1),corner(-1,1),corner(1,1),corner(1,-1),m);
        };
        for(int i=0;i<3;++i) {
            for(int j=0;j<3;++j) light(.194f+.300f*i,.336f+.107f*j,.106f,.027f,brake);
        }
        light(.488f,.152f,.175f,.023f,white);
    }
    g.tube({-2.180f,0,.854f},{-2.185f,0,.854f},.014f,brake,10);
}

} // namespace night

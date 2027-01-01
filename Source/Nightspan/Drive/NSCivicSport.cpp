#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 forward{1,0,0},out{0,1,0};
constexpr Mat black{0x101419,.27f,.27f},piano{0x101317,.15f,.46f};
constexpr Mat shadow{0x05070a,.86f},seal=rubber(0x111316),liner=rubber(0x20232a);
constexpr Mat graphite=steel(0x484f56,.39f),alloy=steel(0xa5b0b9,.29f);
constexpr Mat ruby{0x640d17,.16f,.28f},running=lit(0xff1c12,2.4f),led=lit(0xe3f1ff,4.4f);
constexpr float nose=2.285f,tail=-2.389f,axle=1.368f;
constexpr float cowl=.81f,shelf=-1.83f,header=.065f,rail=-.885f;
constexpr float hinge=.87f,latch=2.17f,floorZ=.169f;

template<class Path>
void seam(Geo g,Path p,int n,float r=.0027f,Mat finish=seal) {
    V3 a=p(0.f);
    for(int i=1;i<=n;++i) {
        const V3 b=p(float(i)/n);
        g.tube(a,b,r,finish,5,false);
        a=b;
    }
}

// The top crease dies into the lamp tips. In plan the corners turn sharply
// after the last optic, leaving a broad flat face across the middle.
float width(float x) {
    return section(x,{{tail,.832f},{-2.18f,.875f},{-1.64f,.898f},{-axle,.9005f},
        {-.66f,.884f},{.28f,.88f},{.93f,.889f},{axle,.9005f},{1.74f,.892f},{2.13f,.862f},{nose,.826f}});
}

float shoulder(float x) {
    return section(x,{{tail,.928f},{-2.04f,.948f},{-axle,.925f},{-.61f,.888f},{.48f,.856f},
        {axle,.831f},{1.82f,.804f},{2.17f,.767f},{nose,.741f}});
}

float bottom(float x) {
    return floorZ+.057f*smooth(-1.76f,tail,x)+.025f*smooth(1.76f,nose,x);
}

float floorHeight(float x,float y) {
    const float relief=smooth(.471f,.571f,y)*smooth(.771f,.667f,y);
    return bottom(x)+.074f*relief*smooth(-1.944f,-2.22f,x);
}

V3 station(float x,float y,float z) {
    const float chin=section(z,{{.18f,.058f},{.256f,.027f},{.49f,0},{.57f,.008f},{.68f,.043f},{.77f,.059f}});
    const float trunk=section(z,{{.22f,.066f},{.36f,.016f},{.471f,0},{.547f,.014f},{.61f,.057f},
        {.749f,.052f},{.835f,.045f},{.934f,.032f},{.974f,.054f}});
    const float pocket=.033f*smooth(.352f,.207f,y)*smooth(.555f,.612f,z)*smooth(.789f,.75f,z);
    x+=smooth(shelf,tail,x)*(.123f*y*y+.099f*smooth(.685f,.86f,y)+trunk+pocket)
        -smooth(1.78f,nose,x)*(.19f*y*y+.091f*smooth(.684f,.854f,y)+chin);
    return {x,y,z};
}

V3 side(float x,float z) {
    const float h=(z-bottom(x))/(shoulder(x)-bottom(x));
    const float inset=section(h,{{0,.041f},{.092f,.013f},{.153f,.019f},{.283f,.026f},
        {.675f,.006f},{.927f,.003f},{.974f,.005f},{1,0}});
    const float flare=smooth(.53f,.365f,std::abs(std::abs(x)-axle));
    return station(x,width(x)-inset*(1-.82f*flare)*smooth(tail,-1.95f,x)*smooth(nose,1.95f,x),z);
}

// Across the hood and trunk, the center of each glass foot lies farther
// out than its corners. The inner edge of each fender follows the lid.
float inner(float x) {
    return section(x,{{tail,.533f},{shelf,.77f},{cowl,.778f},{hinge,.697f},{1.51f,.605f},
        {latch,.49f},{nose,.47f}});
}

V3 deck(float x,float v) {
    const bool front=x>0;
    const float f=front?smooth(1.35f,cowl,x):smooth(tail,shelf,x);
    const float crown=section(x,{{tail,.961f},{-2.292f,.973f},{-2.07f,.967f},{shelf,.998f},
        {cowl,.909f},{hinge,.904f},{1.36f,.863f},{1.85f,.81f},{latch,.771f},{nose,.748f}});
    const float flute=smooth(hinge,1.19f,x)*smooth(nose,2.09f,x)*smooth(.45f,.89f,v);
    V3 p=station(x,inner(x)*v,crown-.021f*v*v+.022f*flute);
    p.x+=(front?.13f:-.091f)*f*(1-v*v);
    return p;
}

V3 belt(float x) {
    const float u=(x-shelf)/(cowl-shelf);
    return {x,lerp(.77f,.778f,u)+.102f*u*(1-u),lerp(.977f,.888f,u)-.056f*u*(1-u)};
}

V3 wing(float x,float v) {
    const V3 a=x<shelf||x>cowl?deck(x,1):belt(x);
    const float h=shoulder(x),rise=.028f+.022f*smooth(cowl,1.39f,x)*smooth(nose,1.935f,x);
    const float z=section(v,{{0,a.z},{.46f,lerp(a.z,h,.31f)+rise*.44f},
        {.775f,h+rise},{.94f,h+rise*.55f},{1,h}});
    return station(x,lerp(a.y,width(x),v),z);
}

void wheelWell(Geo g,Mat paint,bool front) {
    const float hub=front?axle:-axle,cut=front?.363f:.351f,throat=front?.439f:.6f;
    constexpr float spring=.393f;
    const auto arch=[&](float u,float lip) {
        const float x=hub-(cut+lip)*std::cos(Pi*u);
        return side(x,spring+(.367f+lip)*std::sin(Pi*u));
    };
    const auto linerAt=[&](float u,float v) {
        V3 p=arch(u,0);
        p.y=lerp(p.y,throat,v);
        p.z-=smooth(.645f,.434f,p.y)*.19f*(p.z-spring);
        return p;
    };
    skin(g,black,32,1,[&](float u,float v){return linerAt(u,.041f*v);});
    skin(g,liner,32,5,[&](float u,float v){return linerAt(u,.041f+.959f*v);});
    skin(g,paint,32,3,[&](float u,float v){
        return arch(u,.023f*v)+out*(.0035f*std::sin(Pi*v));
    },true);
    skin(g,paint,32,6,[&](float u,float v){
        const V3 p=arch(u,.023f);
        return side(p.x,lerp(p.z,shoulder(p.x),v));
    },true);
    const V3 center{hub,throat,spring};
    for(int i=0;i<32;++i) g.tri(center,linerAt(i/32.f,1),linerAt((i+1)/32.f,1),liner);
    g.quad({hub-cut,throat,floorZ},{hub-cut,throat,spring},{hub+cut,throat,spring},{hub+cut,throat,floorZ},liner);
    for(float sign:{-1.f,1.f}) {
        const float x=hub+sign*cut;
        skin(g,liner,4,1,[&](float u,float v){
            V3 p=side(x,lerp(floorZ,spring,u));
            p.y=lerp(p.y,throat,v);
            return p;
        },sign>0);
        skin(g,paint,2,5,[&](float u,float v){
            return side(x+sign*.023f*u,lerp(floorZ,spring,v));
        },sign>0);
        skin(g,black,1,1,[&](float u,float v){
            const float at=x+sign*.023f*u;
            return V3{at,v*side(at,floorZ).y,floorZ};
        },sign>0);
    }
    skin(g,black,1,1,[&](float u,float v){return V3{hub+cut*(u*2-1),throat*v,floorZ};},true);
}

void panels(Geo g,Mat paint) {
    for(bool front:{false,true}) wheelWell(g,paint,front);
    for(auto [a,b]:{V2{tail,-axle-.374f},V2{-axle+.374f,axle-.386f},V2{axle+.386f,nose}}) {
        const int n=a<0&&b>0?28:16;
        for(auto [lo,hi]:{V2{0,.092f},V2{.092f,.283f},V2{.283f,.927f},V2{.927f,1}}) {
            if(lo==0 && a<0 && b>0) {
                for(bool lower:{false,true}) skin(g,lower?piano:paint,n,2,[&](float u,float v){
                    const float x=lerp(a,b,u);
                    const float z=floorZ+.026f+.024f*smooth(.74f,1.f,std::abs(2*u-1));
                    const float top=lerp(floorZ,shoulder(x),hi);
                    return side(x,lower?lerp(floorZ,z,v):lerp(z,top,v));
                },true);
                continue;
            }
            skin(g,paint,n,hi-lo>.4f?6:3,[&](float u,float v){
                const float x=lerp(a,b,u);
                return side(x,lerp(bottom(x),shoulder(x),lerp(lo,hi,v)));
            },true);
        }
        skin(g,black,n,a==tail?44:b==nose?36:2,[&](float u,float v){
            const float x=lerp(a,b,u),y=v*side(x,bottom(x)).y;
            return station(x,y,floorHeight(x,y));
        },true);
    }
    for(auto [a,b]:{V2{tail,shelf},V2{shelf,cowl},V2{cowl,hinge},V2{hinge,latch},V2{latch,nose}}) {
        const int n=b-a>2?42:b-a>1?26:b-a>.25f?16:4;
        skin(g,paint,n,10,[&](float u,float v){return wing(lerp(a,b,u),v);});
        if(a==shelf||a==hinge) continue;
        skin(g,paint,n,16,[&](float u,float v){return deck(lerp(a,b,u),v);});
    }
    seam(g,[](float t){return deck(lerp(tail,shelf,t),1);},15);

    // The aft door steps around the wheel instead of cutting into its return.
    for(int i=0;i<3;++i) {
        const float top=i==0?-1.437f:i==1?-.206f:.74f;
        seam(g,[&](float t){
            const float x=i==0?section(t,{{0,-.927f},{.36f,-.958f},{.6f,-1.033f},{.774f,-1.171f},{.85f,-1.37f},{1,top}}):
                top+.053f*std::sin(Pi*t)-.026f*(1-t);
            return side(x,lerp(.241f,shoulder(x),t))+out*.001f;
        },22);
        seam(g,[&](float t){return wing(top,t)+Up*.001f;},8);
    }
    seam(g,[](float t){return side(lerp(-.927f,.714f,t),.241f);},20);
    for(float x:{-1.044f,-.057f}) {
        const float z=shoulder(x)-.054f;
        const V3 p=side(x,z);
        g.ellipsoid(p,{.095f,.008f,.03f},black,16,6);
        const auto handle=[&](float u,float v){
            const V2 d=dir(Tau*v);
            const float lift=smooth(0,.24f,u)*smooth(1,.78f,u);
            return side(x+.18f*(u-.5f),z-.006f*u+.015f*d.y)
                +out*(.002f+.028f*lift+.013f*d.x);
        };
        skin(g,paint,12,8,handle,true);
        for(float k:{0.f,1.f}) {
            const V3 center=lerp(handle(k,0),handle(k,.5f),.5f);
            for(int i=0;i<8;++i) {
                const V3 a=handle(k,i/8.f),b=handle(k,(i+1)/8.f);
                g.tri(center,k?a:b,k?b:a,paint);
            }
        }
        seam(g,[&](float v){return handle(.177f,v);},8,.0018f);
        g.box(handle(.716f,0),{.017f,.003f,.005f},black);
    }
    seam(g,[](float t){
        return side(lerp(nose,1.728f,t),lerp(.612f,.534f,t))+out*.0015f;
    },16);
}

V3 roof(float u,float v) {
    const float x=lerp(rail-.078f*(1-v*v),header+.089f*(1-v*v),u);
    return {x,lerp(.592f,.616f,u)*v,1.415f-.214f*(u-.5f)*(u-.5f)-.043f*v*v};
}

V3 window(bool front,float u,float v) {
    V3 p=lerp(deck(front?cowl:shelf,v),roof(front?1:0,v),u);
    p.z+=(front?.087f:.063f)*u*(1-u);
    p.y+=.051f*u*(1-u)*v;
    return p;
}

// Stationary B posts divide the two roll-down panes. Each inset pane shares
// the outboard seal line, even where the C post curls over the rear door.
V3 greenhouse(float x,float v) {
    const V3 a=window(false,v,1),b=window(true,v,1);
    const float t=(x-a.x)/(b.x-a.x);
    V3 p=lerp(a,b,t);
    p.y+=.102f*t*(1-t)*(1-v);
    p.z+=lerp(-.056f,.214f,v)*t*(1-t);
    return p;
}

void windows(Geo g,Mat paint) {
    skin(g,paint,20,16,roof);
    for(bool front:{false,true}) {
        for(auto [a,b]:{V2{0,.061f},V2{.061f,.96f},V2{.96f,1}}) {
            for(auto [c,d]:{V2{0,.952f},V2{.952f,1}}) {
                const bool pane=a>0&&b<1&&c==0;
                skin(g,pane?clear(front?86:113):black,b-a>.5f?15:2,c==0?16:2,[&](float u,float v){
                    return window(front,lerp(a,b,u),lerp(c,d,v));
                },front);
            }
        }
        seam(g,[&](float t){return window(front,t,1);},15,.004f);
        seam(g,[&](float t){return window(front,0,t);},16,.007f);
        seam(g,[&](float t){return window(front,1,t);},16);
    }
    const auto edge=[](int i,float v) {
        const float a=window(false,v,1).x,b=window(true,v,1).x;
        const float post=-.206f-.052f*v;
        const float curve=.079f*smooth(.797f,.99f,v)+.026f*smooth(.095f,0,v);
        switch(i) {
        case 0: return a;
        case 1: return a+lerp(.367f,.055f,v)+curve;
        case 2: return a+lerp(.415f,.083f,v)+curve;
        case 3: return post-.072f;
        case 4: return post+.068f;
        case 5: return b-.071f-curve;
        case 6: return b-.044f-curve;
        default:return b;
        }
    };
    for(int i=0;i<7;++i) {
        const bool pane=i==2||i==4;
        const auto surface=[&](float u,float v){
            const float x=lerp(edge(i,v),edge(i+1,v),u);
            V3 p=greenhouse(x,v);
            if(pane) p.y-=.008f*smooth(0,.043f,std::min(u,1-u))*smooth(.026f,.077f,std::min(v,1-v));
            return p;
        };
        for(auto [lo,hi]:{V2{0,.036f},V2{.036f,.926f},V2{.926f,.962f},V2{.962f,1}}) {
            const Mat m=i==0||i==6||lo>.96f?paint:pane&&lo==.036f?clear(i==2?109:92):piano;
            skin(g,m,pane?22:i==0?9:3,hi-lo>.5f?15:1,[&](float u,float v){
                return surface(u,lerp(lo,hi,v));
            },true);
        }
        seam(g,[&](float t){return surface(t,.956f)+out*.002f;},pane?18:5,.0036f);
    }
    // The narrow fixed light at the back of the door ends in the sloping seal.
    const auto sash=[](float u,float v){
        const float t=.032f+.722f*v;
        return greenhouse(-1.114f+.178f*t+.025f*u,t)+out*.001f;
    };
    skin(g,piano,1,12,sash,true);
    for(float u:{0.f,1.f}) seam(g,[&](float v){return sash(u,v);},12,.0035f);
    seam(g,[](float t){return greenhouse(-.206f-.052f*t,t)+out*.002f;},12);
    seam(g,[&](float t){return greenhouse(edge(1,t),t)+out*.002f;},14);
    seam(g,[&](float t){return greenhouse(edge(6,t),t)+out*.002f;},14);
    seam(g,[](float t){return belt(lerp(-1.44f,.765f,t))+out*.002f;},26,.007f,piano);
    seam(g,[](float t){return roof(t,.949f)+Up*.001f;},17,.004f);

    // A door-mounted black mirror, with the lower rim deeper than the cap.
    const V3 foot=wing(.587f,.54f);
    g.ellipsoid(foot,{.074f,.033f,.019f},seal,14,6);
    g.cone(foot,{.548f,.931f,.953f},.03f,.021f,black,10);
    g.tube({.548f,.931f,.933f},{.548f,.931f,.957f},.033f,graphite,12);
    const V3 axis=unit(V3{1,.249f,-.085f}),across=unit(cross(Up,axis)),up=cross(axis,across);
    const V3 center{.513f,.965f,.982f};
    const auto cap=[&](float u,float v){
        const V2 d=dir(Tau*v);
        const float f=1-.915f*u*u;
        return center+axis*(.119f*u)+across*(.112f*f*d.x)+up*(f*(.063f*d.y+.009f*d.x));
    };
    for(float k:{0.f,.5f}) skin(g,k?black:piano,8,11,[&](float u,float v){
        return cap(u,k+.5f*v);
    },true);
    seam(g,[&](float u){return cap(u,0);},8,.003f);
    const auto rim=[&](float u){return lerp(center,cap(0,u),.887f)+axis*.006f;};
    for(int i=0;i<22;++i) {
        const float a=i/22.f,b=(i+1)/22.f;
        g.tri(center+axis*.119f,cap(1,a),cap(1,b),piano);
        g.quad(cap(0,a),rim(a),rim(b),cap(0,b),black);
        g.tri(center+axis*.003f,rim(b),rim(a),glass(0x8fa4b3,.79f));
    }
}

void wipers(Geo g) {
    // The longer blade parks below the passenger blade where they overlap.
    for(bool driver:{false,true}) {
        const auto at=[&](float height,float span){
            V3 p=window(true,height,std::abs(span));
            if(span<0) p.y=-p.y;
            return p;
        };
        const auto blade=[&](float u){
            const float span=driver?lerp(-.904f,-.044f,u):lerp(-.128f,.549f,u);
            return at((driver?.089f:.111f)-.031f*u,span)+Up*.008f;
        };
        const V3 pivot=at(.016f,driver?-.183f:.649f);
        g.tube(pivot,pivot+Up*.018f,.015f,seal,8);
        seam(g,blade,12,.006f);
        const V3 joint=blade(.51f)+Up*.009f;
        const V3 elbow=lerp(pivot,joint,.41f)+Up*.024f+forward*.012f;
        g.beam(pivot+Up*.016f,elbow,.018f,.011f,black);
        g.beam(elbow,joint,.012f,.009f,graphite);
        g.beam(blade(.468f)+Up*.005f,blade(.554f)+Up*.005f,.02f,.014f,black);
    }
}

void hoodPanel(Geo g,Mat paint) {
    const auto lid=[](float u,float v){return deck(lerp(hinge,latch,u),v);};
    skin(g,paint,26,16,lid);
    skin(g,black,16,9,[&](float u,float v){return lid(u,v)-Up*.021f;},true);
    skin(g,seal,26,1,[&](float u,float v){return lid(u,1)-Up*(.021f*v);});
    for(float k:{0.f,1.f}) {
        skin(g,seal,16,1,[&](float u,float v){return lid(k,u)-Up*(.021f*v);},k>0);
        seam(g,[&](float t){return lid(k,t);},16);
    }
    seam(g,[&](float t){return lid(t,1);},26,.0033f);
    for(float v:{.16f,.91f}) seam(g,[&](float t){
        return lid(.07f+.85f*t,lerp(v,.59f,t))-Up*.023f;
    },10,.011f,graphite);
}

// Only the damage rebuild needs the transverse four, strut towers and firewall.
void engineBay(Geo g) {
    const auto tub=[](float u,float v,float d){
        const V3 a=deck(lerp(hinge,latch,u),v)-Up*.022f;
        return lerp(a,V3{lerp(1.061f,2.1f,u),.416f*v,.371f},d);
    };
    skin(g,shadow,3,2,[&](float u,float v){return tub(u,v,1);});
    skin(g,black,18,4,[&](float u,float v){return tub(u,1,v);},true);
    for(float k:{0.f,1.f}) {
        skin(g,black,12,4,[&](float u,float v){return tub(k,u,v);},k==0);
        seam(g,[&](float t){return tub(k,t,0)+Up*.009f;},14,.015f);
    }
    seam(g,[&](float t){return tub(t,1,0)+Up*.009f;},20,.015f);
    g.cone({axle,.506f,.703f},{axle,.506f,.803f},.106f,.079f,graphite,12);
    g.tube({axle,.506f,.799f},{axle,.506f,.818f},.041f,black,12);
    g.box({2.016f,.195f,.559f},{.071f,.39f,.321f},graphite);
    for(int i=0;i<10;++i) g.box({1.978f,.02f+i*.038f,.559f},{.013f,.012f,.309f},black);
}

void engine(Geo g) {
    g.box({1.475f,-.085f,.553f},{.498f,.52f,.382f},graphite);
    g.box({1.462f,-.084f,.75f},{.284f,.549f,.068f},black);
    g.box({1.38f,.313f,.59f},{.31f,.203f,.245f},black);
    g.tube({1.384f,-.28f,.779f},{1.384f,-.28f,.799f},.034f,graphite,10);
    for(int i=0;i<4;++i) {
        const float y=-.259f+i*.112f;
        g.box({1.492f,y,.787f},{.14f,.047f,.012f},graphite);
        seam(g,[&](float t){
            return bezier({1.595f,y,.746f},{1.815f,y,.753f},{1.83f,y,.698f},{1.83f,y,.523f},t);
        },7,.039f,liner);
    }
    g.cone({1.531f,.315f,.641f},{1.818f,.239f,.664f},.049f,.042f,seal,12);
    g.box({1.818f,.006f,.613f},{.103f,.523f,.129f},black);
    g.box({1.219f,.304f,.716f},{.239f,.186f,.112f},liner);
    g.box({1.293f,.352f,.778f},{.055f,.056f,.03f},{0x9b2121});
}

// Across both ends the last strip of paint joins the actual lid and
// fender boundaries, including their change of slope at the shut line.
V3 fascia(bool front,float y,float z,float offset=0) {
    return station(front?nose:tail,y,z)+forward*(front?offset:-offset);
}

void brow(Geo g,Mat paint,bool front,auto line) {
    const float x=front?nose:tail;
    for(bool outer:{false,true}) skin(g,paint,outer?10:16,3,[&](float u,float v){
        const V3 p=outer?wing(x,u):deck(x,u);
        return fascia(front,p.y,lerp(line(p.y),p.z,v));
    },!front);
}

// A painted bumper bridge separates the narrow upper inlet from the broad
// trapezoid below it. The blanking plates at the corners have their own fins.
float jaw(float y) {
    return .248f+.026f*smooth(.352f,.67f,y)+.019f*smooth(.718f,.826f,y);
}

float bridge(float y) {
    return .462f-.036f*smooth(.466f,.57f,y)+.064f*smooth(.574f,.826f,y);
}

float browBase(float y) {
    return .566f+.036f*smooth(.404f,.74f,y)+.069f*smooth(.713f,.848f,y);
}

float browTop(float y) {
    return .681f+.046f*smooth(.306f,.849f,y);
}

V3 inlet(bool upper,float u,float v,float depth=0) {
    const float y=u*(upper?.386f+.052f*v:.561f-.092f*v);
    const float z=upper?lerp(browBase(y),browTop(y),v):lerp(jaw(y),bridge(y),v);
    return fascia(true,y,z,-depth);
}

void grille(Geo g,bool upper) {
    const auto duct=[&](float u,float v,float t){
        return inlet(upper,u*(1-.03f*t),lerp(v,.5f,t*.147f),t*(upper?.049f:.075f));
    };
    for(float k:{0.f,1.f}) {
        skin(g,piano,20,2,[&](float u,float v){return duct(u,k,v);},k>0);
        seam(g,[&](float u){return duct(u,k,0);},18,.004f,piano);
    }
    skin(g,black,7,2,[&](float u,float v){return duct(1,u,v);});
    skin(g,shadow,20,6,[&](float u,float v){return duct(u,v,1);});
    const int n=upper?9:13;
    for(int i=0;i<n;++i) {
        const float a=(i+.34f)/n;
        skin(g,black,1,6,[&](float u,float v){return duct(a+.013f*u,v,.67f);});
    }
    const int rows=upper?2:4;
    for(int i=0;i<rows;++i) {
        const float h=(i+.48f)/rows;
        skin(g,graphite,19,2,[&](float u,float v){return duct(u,h+.034f*v,.322f-.031f*v);});
        skin(g,black,19,1,[&](float u,float v){return duct(u,h+.034f+.021f*v,.291f+.48f*v);});
    }
}

V3 headlight(float u,float v,float offset) {
    const float y=lerp(.386f+.052f*v,.826f,u);
    return fascia(true,y,lerp(browBase(y),browTop(y),v),offset);
}

void headlights(Geo g) {
    skin(g,piano,24,6,[](float u,float v){return headlight(u,v,-.021f);});
    for(float k:{0.f,1.f}) {
        skin(g,graphite,24,1,[&](float u,float v){return headlight(u,k,-.021f*v);},k>0);
        skin(g,black,6,1,[&](float u,float v){return headlight(k,u,-.021f*v);},k==0);
    }
    const auto strip=[&](Mat m,float a,float b,float c,float d,float lift,int n){
        skin(g,m,n,2,[&](float u,float v){return headlight(lerp(a,b,u),lerp(c,d,v),lift);});
    };
    strip(alloy,.05f,.923f,.111f,.173f,-.008f,20);
    strip(led,.016f,.977f,.765f,.91f,.005f,24);
    strip(led,.919f,.977f,.44f,.765f,.005f,3);
    for(int i=0;i<5;++i) {
        const float a=.091f+.153f*i;
        strip(graphite,a,a+.139f,.204f,.722f,-.013f,4);
        strip(alloy,a+.009f,a+.13f,.25f,.68f,-.008f,4);
        strip(glass(0x344451),a+.019f,a+.119f,.318f,.658f,-.002f,4);
        strip(led,a+.031f,a+.113f,.417f,.642f,.007f,4);
    }
    strip(lit(0xff851e,.91f),.836f,.892f,.26f,.69f,.002f,3);
    const auto tip=[](float u,float v) {
        return side(lerp(nose,1.925f,u),lerp(browBase(.826f),browTop(.826f),v)
            +u*lerp(.104f,.044f,v))+out*.002f;
    };
    skin(g,piano,12,3,tip);
    skin(g,led,11,1,[&](float u,float v){return tip(.94f*u,.765f+.145f*v)+out*.003f;});
    skin(g,lit(0xff7815,.72f),6,1,[&](float u,float v){return tip(.08f+.43f*u,.16f+.35f*v)+out*.003f;});
}

void frontEnd(Geo g,Mat paint) {
    brow(g,paint,true,browTop);
    skin(g,paint,36,4,[](float u,float v){
        const float y=.826f*u;
        return fascia(true,y,lerp(bridge(y),browBase(y),v));
    });
    for(int i=0;i<3;++i) {
        const auto corner=[&](float u,float v){
            const float edges[]={.561f-.092f*v,.594f+.037f*v,.784f-.009f*v,.826f};
            const float y=lerp(edges[i],edges[i+1],u);
            return fascia(true,y,lerp(jaw(y),bridge(y),v),i==1?-.019f*std::sin(Pi*u)*std::sin(Pi*v):0);
        };
        skin(g,i==1?black:paint,12,7,corner);
        if(i==1) {
            for(float h:{.16f,.31f,.46f}) {
                skin(g,piano,10,1,[&](float u,float v){
                    return corner(u,h+.053f*v)+forward*(.003f+.011f*v);
                });
                skin(g,graphite,10,1,[&](float u,float v){
                    return corner(u,h+.053f+.022f*v)+forward*(.014f-.015f*v);
                });
            }
            seam(g,[&](float u){return corner(u,.75f+.115f*u)+forward*.009f;},12,.012f,piano);
            seam(g,[&](float u){return corner(u,.781f+.115f*u)+forward*.019f;},12,.003f,graphite);
        }
    }
    for(float h:{0.f,.32f}) skin(g,h==0?piano:paint,36,2,[&](float u,float v){
        const float y=.826f*u;
        return fascia(true,y,lerp(bottom(nose),jaw(y),lerp(h,h==0?.32f:1.f,v)));
    });
    grille(g,false);
    grille(g,true);
    headlights(g);
}

// A cast monogram in an enamel surround. Both ends use the same tool.
void emblem(Geo g,V3 at,bool front) {
    const V3 axis=front?forward:-forward;
    const float scale=front?1.f:.816f;
    const auto p=[&](float y,float z){return at+scale*(y*out+z*Up);};
    g.box(at-.006f*axis,{.013f,.128f*scale,.081f*scale},piano);
    for(float s:{-1.f,1.f}) {
        seam(g,[&](float t){
            return bezier(p(0,-.038f),p(s*.077f,-.038f),p(s*.059f,-.045f),p(s*.063f,.014f),t);
        },8,.0036f,alloy);
        seam(g,[&](float t){
            return bezier(p(s*.063f,.014f),p(s*.065f,.04f),p(s*.059f,.038f),p(0,.038f),t);
        },7,.0036f,alloy);
        g.beam(p(s*.022f,-.032f),p(s*.035f,.032f),.011f,.009f,alloy);
    }
    g.beam(p(-.026f,-.006f),p(.026f,-.006f),.009f,.012f,alloy);
}

float lampBase(float y) {
    return .797f-.079f*smooth(.299f,.61f,y)+.038f*smooth(.742f,.843f,y);
}

float lampTop(float y) {
    return .877f+.022f*smooth(.286f,.632f,y)+.017f*smooth(.703f,.832f,y);
}

V3 tailLamp(float y,float v,float offset) {
    return fascia(false,y,lerp(lampBase(y),lampTop(y),v),offset);
}

void rearLenses(Geo g) {
    const auto strip=[&](Mat m,float a,float b,float lo,float hi,float lift,int n){
        skin(g,m,n,2,[&](float u,float v){return tailLamp(lerp(a,b,u),lerp(lo,hi,v),lift);},true);
    };
    strip(black,.296f,.832f,0,1,-.017f,28);
    for(float k:{0.f,1.f}) {
        skin(g,black,28,1,[&](float u,float v){
            return tailLamp(lerp(.296f,.832f,u),k,-.017f*v);
        },k==0);
        skin(g,black,6,1,[&](float u,float v){
            return tailLamp(k?.832f:.296f,u,-.017f*v);
        },k>0);
    }
    strip(ruby,.304f,.827f,.035f,.966f,-.003f,28);
    strip(black,.339f,.735f,.18f,.474f,.001f,21);
    strip(alloy,.348f,.493f,.217f,.436f,.004f,7);
    strip(glass(0x734327),.551f,.711f,.242f,.434f,.004f,8);
    for(int i=0;i<9;++i) {
        const float y=.554f+.017f*i;
        strip(lit(0xe37614,.34f),y,y+.008f,.265f,.405f,.007f,1);
    }

    // Long top blade, down around the stop cells, then back under the indicator.
    strip(running,.306f,.512f,.757f,.908f,.006f,10);
    strip(running,.523f,.739f,.757f,.908f,.006f,12);
    strip(running,.575f,.739f,.058f,.175f,.006f,10);
    skin(g,running,16,2,[](float u,float v){
        const float angle=Pi*u;
        return tailLamp(.739f+(.029f+.022f*v)*std::sin(angle),.483f+(.308f+.117f*v)*std::cos(angle),.006f);
    },true);
    seam(g,[](float u){return tailLamp(.517f,u,.005f);},7,.005f,black);

    const auto wrap=[](float u,float v){
        const float z=lerp(lerp(lampBase(.832f),.905f,u),lerp(lampTop(.832f),.922f,u),v);
        return side(lerp(tail,-1.906f,u),z)+out*.0025f;
    };
    skin(g,ruby,17,4,wrap,true);
    skin(g,running,15,2,[&](float u,float v){return wrap(.936f*u,.731f+.154f*v)+out*.003f;},true);
    skin(g,black,15,1,[&](float u,float v){return wrap(u,.947f+.053f*v)+out*.002f;},true);
    seam(g,[](float t){
        return side(lerp(tail,-1.721f,t),lerp(.589f,.522f,t))+out*.001f;
    },18);
}

// Follow the curved rear glass so the shelf lamp sits inside it all the way to its ends.
V3 highStop(float u,float v) {
    V3 p=window(false,.079f+.076f*v,.236f*std::abs(u));
    if(u<0) p.y=-p.y;
    return p+forward*.026f;
}

void rearEnd(Geo g,Mat paint) {
    skin(g,black,8,2,highStop,true);
    skin(g,ruby,8,1,[](float u,float v){
        return highStop(.91f*u,.117f+.766f*v)-forward*.006f;
    },true);
    skin(g,black,8,1,[](float u,float v){
        return highStop(u,1)+V3{.088f,0,-.051f}*v;
    },true);
    skin(g,black,2,1,[](float u,float v){
        return highStop(1,u)+V3{.088f,0,-.051f}*v;
    });
    brow(g,paint,false,lampTop);
    skin(g,paint,12,4,[](float u,float v){return tailLamp(.296f*u,v,0);},true);
    rearLenses(g);
    const auto bumper=[](float y,float v){
        const float low=floorHeight(tail,y);
        const float steps[]={low,.326f+.031f*smooth(.513f,.76f,y),.43f+.025f*smooth(.486f,.713f,y),
            .54f+.018f*smooth(.587f,.82f,y),lampBase(y)};
        const int i=std::min(3,int(v));
        return fascia(false,y,lerp(steps[i],steps[i+1],v-i));
    };
    for(int i=0;i<4;++i) {
        skin(g,i==0?black:paint,44,i==3?12:5,[&](float u,float v){return bumper(.832f*u,i+v);},true);
    }
    seam(g,[&](float t){return bumper(.832f*t,1);},36,.006f,piano);
    for(float h:{.16f,.29f,.42f}) {
        const V3 p=bumper(h,0);
        g.beam(p+forward*.145f,p-forward*.003f,.01f,.029f,black);
    }
    skin(g,black,15,3,[&](float u,float v){
        return bumper(.527f+.233f*u,1.14f+.261f*u+.43f*v)-forward*.004f;
    },true);
    skin(g,ruby,14,2,[&](float u,float v){
        return bumper(.541f+.208f*u,1.23f+.243f*u+.245f*v)-forward*.008f;
    },true);
    skin(g,lit(0xff2412,.61f),14,1,[&](float u,float v){
        return bumper(.549f+.191f*u,1.293f+.233f*u+.096f*v)-forward*.011f;
    },true);
    seam(g,[](float u){
        const float y=.517f*u;
        return fascia(false,y,.559f+.028f*smooth(.304f,.517f,y),.001f);
    },25);
    seam(g,[](float u){return fascia(false,.517f,lerp(.587f,lampBase(.517f),u),.001f);},9);
    seam(g,[](float u){
        return fascia(false,lerp(.517f,inner(tail),u),lerp(lampTop(.517f),deck(tail,1).z,u),.001f);
    },4);
}

void trim(Geo g,const Spec& s) {
    emblem(g,{2.268f,0,.626f},true);
    emblem(g,{-2.352f,0,.837f},false);
    g.box(s.plate+forward*.024f,{.025f,.393f,.157f},black);
    g.box(s.plate+Up*.091f+forward*.004f,{.046f,.401f,.016f},piano);
    g.tube(s.plate+Up*.09f,s.plate+Up*.09f-forward*.022f,.01f,glass(),10);
    const V3 badge=fascia(false,.421f,.684f,.005f);
    g.text({badge.x,-badge.y,badge.z},{-.104f,1,0},Up,"CIVIC",.034f,alloy,.81f);
    g.text(badge,{.104f,1,0},Up,"SPORT",.03f,alloy,.77f);
    const V3 pipe=s.tailpipe;
    g.tube(pipe+forward*.193f,pipe+forward*.057f,s.outlet,graphite,16,false);
    g.cone(pipe+forward*.093f,pipe,s.outlet+.006f,s.outlet+.004f,alloy,22,false);
    g.torus(pipe,forward,s.outlet+.002f,.003f,alloy,22,6);
    g.tube(pipe+forward*.057f,pipe+forward*.003f,s.outlet-.001f,shadow,20);
    // Fuel filler on the driver's side, behind the rear door.
    seam(g,[](float t){
        const V2 d=dir(Tau*t);
        V3 p=side(-1.654f+.078f*d.x,.799f+.067f*d.y);
        p.y=-p.y-.001f;
        return p;
    },24,.0025f);
    // The antenna tapers into the crown at the back of the roof.
    const auto fin=[](float u,float v) {
        const V3 base=roof(lerp(.045f,.219f,u),0);
        const float rise=section(u,{{0,0},{.154f,.061f},{.28f,.057f},{.81f,.018f},{1,0}});
        const float widthAt=.032f*std::sin(Pi*u);
        return base+V3{0,widthAt*std::cos(Pi*v),(.004f+rise)*std::sin(Pi*v)-.004f};
    };
    skin(g,piano,13,8,fin,true);
}

} // namespace

void civic(Geo g,const Spec& s,Mesh* hood) {
    Mesh body,panel;
    const Geo half{body};
    const Mat paint=lacquer(s.color);
    panels(half,paint);
    windows(half,paint);
    frontEnd(half,paint);
    rearEnd(half,paint);
    if(hood) engineBay(half);
    hoodPanel({panel},paint);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,panel);
    if(hood) engine(g);
    wipers(g);
    trim(g,s);
}

void civicLamps(Geo g,Mat brake,bool reversing) {
    const Mat reverse=reversing?lit(0xfff5df,6):glass(0x68717b);
    for(float sign:{-1.f,1.f}) {
        const auto lens=[&](float y,float v) {
            V3 p=tailLamp(y,v,.011f);
            p.y*=sign;
            return p;
        };
        for(int i=0;i<6;++i) {
            const float start=.541f+i*.032f;
            skin(g,brake,2,2,[&](float u,float v){
                return lens(start+.028f*u,.492f+.228f*v);
            },sign>0);
        }
        skin(g,reverse,7,2,[&](float u,float v){return lens(.353f+.134f*u,.239f+.167f*v);},sign>0);
    }
    skin(g,brake,14,1,[](float u,float v){
        return highStop(lerp(-.863f,.863f,u),.182f+.636f*v)-forward*.012f;
    },true);
}

} // namespace night

#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 ahead{1,0,0}, out{0,1,0};
constexpr Mat seal=rubber(0x111419), felt=rubber(0x1c1c21);
constexpr Mat shadow{0x07090d,.78f}, piano{0x151b21,.21f,.32f};
constexpr Mat pewter=steel(0x606872,.39f), nickel=steel(0xc6cecc,.31f);
constexpr Mat garnet{0x681020,.21f,.28f}, amber{0xf7902c,.29f,.38f,.35f};
constexpr Mat white=lit(0xe0f4ff,4.3f), ruby=lit(0xff1714,2.65f);
constexpr float nose=2.36f, tail=-2.56f, axle=1.4125f;
constexpr float cowl=.79f, shelf=-1.762f, hinge=.804f, latch=2.324f;
constexpr float lidEdge=.829f;
constexpr float pan=.166f, cut=.389f, spring=.399f, rise=.379f;
constexpr int archSteps=32;

template<class Curve>
void trim(Geo g,Mat m,float radius,int count,Curve path) {
    V3 a=path(0.f);
    for (int i=1;i<=count;++i) {
        const V3 b=path(float(i)/count);
        g.tube(a,b,radius,m,5,false);
        a=b;
    }
}

float breadth(float x) {
    return section(x,{{tail,.852f},{-2.36f,.894f},{-1.84f,.914f},{-axle,.921f},
        {-.74f,.905f},{.22f,.898f},{.79f,.905f},{axle,.919f},{1.84f,.907f},{2.19f,.887f},{nose,.843f}});
}

float shoulder(float x) {
    return section(x,{{tail,.904f},{-2.18f,.935f},{-axle,.931f},{-.82f,.896f},{.15f,.866f},
        {cowl,.852f},{axle,.839f},{1.72f,.813f},{2.13f,.752f},{nose,.712f}});
}

float sill(float x) {
    return pan+.073f*smooth(-1.81f,tail,x)+.037f*smooth(1.81f,nose,x);
}

// The corners curl back in plan. Keep the plate pocket local to the centre of the boot.
V3 station(float x,float y,float z) {
    const float front=smooth(1.81f,nose,x), back=smooth(-1.81f,tail,x);
    const float chin=section(z,{{.2f,.079f},{.265f,.022f},{.47f,0},{.578f,.012f},{.665f,.027f},{.76f,.067f}});
    const float rear=section(z,{{.23f,.117f},{.345f,.039f},{.47f,0},{.554f,.015f},
        {.752f,.035f},{.826f,.022f},{.919f,.034f},{.98f,.026f}});
    const float pocket=.067f*smooth(.528f,.59f,z)*smooth(.78f,.726f,z)*smooth(.39f,.211f,y);
    return {x-front*(chin+.235f*y*y+.047f*smooth(.697f,.84f,y))
             +back*(rear+pocket+.137f*y*y+.073f*smooth(.701f,.85f,y)),y,z};
}

V3 flank(float x,float z) {
    const float t=sat((z-sill(x))/(shoulder(x)-sill(x)));
    const float scoop=smooth(1.18f,.55f,std::abs(x));
    const float inset=section(t,{{0,.066f},{.072f,.031f},{.14f,.021f},{.275f,.023f+.019f*scoop},
        {.64f,.004f},{.83f,.001f},{.953f,.006f},{1,0}});
    const float lip=.005f*smooth(.35f,0,std::abs(std::abs(x)-axle))*smooth(.056f,.025f,std::abs(z-.779f));
    return station(x,breadth(x)-inset-lip,z);
}

// Two converging folds on the bonnet soften into a single kicked lip on the deck.
float rail(float x) {
    return section(x,{{tail,.701f},{shelf,.79f},{-.69f,.818f},{.18f,.811f},{cowl,.795f},
        {1.25f,.785f},{1.91f,.743f},{nose,.663f}});
}

V3 deck(float x,float v) {
    const float center=section(x,{{tail,.968f},{-2.487f,.981f},{-2.35f,.973f},{shelf,1.027f},
        {-1.03f,.998f},{-.05f,.957f},{cowl,.941f},{1.38f,.9f},{1.92f,.843f},
        {2.26f,.778f},{nose,.74f}});
    const float sweep=.103f*smooth(1.36f,cowl,x)*smooth(.28f,cowl,x)
                     -.151f*smooth(-2.39f,shelf,x)*smooth(-.97f,shelf,x);
    const float fold=smooth(cowl,1.29f,x)*smooth(nose,2.1f,x);
    const float ridge=section(v,{{0,0},{.49f,-.004f},{.591f,.012f},{.62f,.013f},{.76f,-.004f},{1,.008f}});
    return station(x+sweep*(1-v*v),v*rail(x),center-.024f*v*v+fold*ridge);
}

V3 wing(float x,float v) {
    const V3 a=deck(x,1), b=flank(x,shoulder(x));
    const float h=section(v,{{0,a.z},{.32f,a.z+.006f},{.67f,lerp(a.z,b.z,.17f)+.005f},
        {.91f,lerp(a.z,b.z,.59f)},{1,b.z}});
    return station(x,lerp(a.y,b.y,v),h);
}

void side(Geo g,Mat paint,float a,float b,int steps,bool arch=false) {
    const auto along=[&](float u){return lerp(a,b,arch?.5f-.5f*std::cos(Pi*u):u);};
    const auto lower=[&](float u){return arch?spring+rise*std::sin(Pi*u):sill(along(u));};
    const auto panel=[&](float u,float v) {
        const float x=along(u);
        return flank(x,lerp(lower(u),shoulder(x),v));
    };
    skin(g,paint,steps,16,panel,true);
    skin(g,paint,steps,8,[&](float u,float v){return wing(along(u),v);});
    const float inner=a>0?.474f:.604f;
    // Keep the full corner radius under the overhangs, where the bumper
    // meets the tray well ahead of a straight chord across its bottom edge.
    const bool overhang=a==tail || b==nose;
    skin(g,shadow,steps,overhang?36:1,[&](float u,float v) {
        const float x=along(u);
        if (arch) return V3{x,inner*v,pan};
        const V3 p=panel(u,0);
        return station(x,p.y*v,sill(x));
    },true);
    if (!arch) return;

    // A folded metal lip, a matte return and a full dark tub behind the steered tire.
    const auto roll=[&](float u,float v) {
        const float theta=Pi*u, r=.024f*v;
        V3 p=flank(along(u)-r*std::cos(theta),lower(u)+r*std::sin(theta));
        p.y+=.004f*(1-v)+.004f*std::sin(Pi*v);
        return p;
    };
    skin(g,paint,steps,3,roll,true);
    const auto liner=[&](float u,float v) {
        const V3 p=roll(u,0);
        return V3{p.x,lerp(p.y,inner,v),p.z};
    };
    skin(g,seal,steps,1,[&](float u,float v){return liner(u,.068f*v);});
    skin(g,felt,steps,1,[&](float u,float v){return liner(u,.068f+.932f*v);});
    const V3 hub{.5f*(a+b),inner,spring};
    for (int i=0;i<steps;++i)
        g.tri(hub,liner(float(i)/steps,1),liner(float(i+1)/steps,1),felt);
    g.quad({a,inner,pan},{a,inner,spring},{b,inner,spring},{b,inner,pan},felt);
    for (float k:{0.f,1.f}) {
        const float x=along(k);
        skin(g,felt,8,1,[&](float u,float v){
            V3 p=flank(x,lerp(pan,spring,u));
            p.y=lerp(p.y+.004f,inner,v);
            return p;
        },k>0);
        skin(g,paint,8,3,[&](float u,float v){
            V3 p=flank(x+(2*k-1)*.024f*v,lerp(pan,spring,u));
            p.y+=.004f*(1-v)+.004f*std::sin(Pi*v);
            return p;
        },k==0);
    }
}

void doors(Geo g,Mat paint) {
    // The rear cut turns up ahead of the tire, then meets the fixed quarter light.
    for (float x:{-1.264f,-.289f,.753f}) {
        const auto cutAt=[&](float t) {
            if (x<-1) return section(t,{{0,-.878f},{.11f,-.953f},{.37f,-.981f},
                {.64f,-1.063f},{.83f,-1.191f},{1,x}});
            return x+(.031f-.072f*t)*smooth(1,.34f,t);
        };
        skin(g,seal,1,20,[&](float u,float v){
            const float at=cutAt(v)+.004f*(u-.5f);
            return flank(at,lerp(.265f,shoulder(at),v))+out*.0018f;
        },true);
        skin(g,seal,1,8,[&](float u,float v){
            return wing(x+.004f*(u-.5f),v)+lerp(Up,out,v)*.002f;
        });
    }
    trim(g,seal,.003f,24,[](float u){return flank(lerp(-.88f,.786f,u),.265f);});
    for (float x:{-.995f,-.107f}) {
        const V3 p=flank(x,shoulder(x)-.096f);
        g.ellipsoid(p,{.101f,.007f,.026f},piano,16,6);
        g.ellipsoid(p+out*.009f,{.095f,.012f,.018f},paint,16,6);
        g.beam(p+V3{-.073f,.018f,-.004f},p+V3{.072f,.018f,-.004f},.006f,.006f,nickel);
        g.box(p+V3{.057f,.021f,.004f},{.019f,.003f,.004f},seal);
    }
    // The lower pressing rises to meet the back arch.
    const auto rocker=[](float u,float v) {
        const float x=lerp(-axle+cut,axle-cut,u);
        return flank(x,pan+.011f+(.049f+.039f*smooth(.37f,0,u))*v)+out*.004f;
    };
    skin(g,piano,26,3,rocker,true);
    trim(g,pewter,.005f,26,[&](float u){return rocker(u,.88f);});
}

V3 roof(float u,float v) {
    const float q=v*v;
    return {lerp(-1.078f+.095f*q,.328f-.1f*q,u),
            v*(lerp(.614f,.63f,u)+.067f*u*(1-u)),
            lerp(1.357f,1.368f,u)+.318f*u*(1-u)-.044f*q-.014f*q*q*q*q};
}

V3 screen(bool front,float u,float v) {
    const V3 base=deck(front?cowl:shelf,v), top=roof(front?1:0,v);
    return lerp(base,top,u)+V3{front?.063f:-.05f,.062f*v,.106f}*(u*(1-u));
}

// Map the window posts independently at the sill and roof. Only the front and
// rear pillars follow the rake of the glass. The B post stays nearly upright.
V3 window(float u,float v) {
    const float x=section(u,{{0,shelf},{.20f,-1.264f},{.58f,-.289f},{1,cowl}});
    const float t=section(u,{{0,0},{.20f,.139f},{.58f,.537f},{1,1}});
    const V3 lower=deck(x,1), upper=roof(t,1);
    const float rake=section(u,{{0,-.05f},{.23f,-.008f},{.58f,0},{1,.063f}});
    const float bow=.106f*(smooth(.31f,0,u)+smooth(.61f,1,u));
    V3 p=lerp(lower,upper,v)+V3{rake,.062f,bow}*(v*(1-v));
    const float pane=smooth(.076f,.09f,u)*smooth(.968f,.941f,u);
    p.y-=.008f*pane*smooth(.032f,.06f,v)*smooth(.946f,.91f,v);
    return p;
}

void glazing(Geo g,Mat paint) {
    skin(g,paint,22,16,roof);
    trim(g,seal,.003f,22,[](float u){return roof(u,.929f);});
    for (bool front:{false,true}) {
        const auto pane=[&](Mat m,float a,float b,float c,float d,int n,int k) {
            skin(g,m,n,k,[&](float u,float v){
                return screen(front,lerp(a,b,u),lerp(c,d,v));
            },front);
        };
        pane(piano,0,.068f,0,.926f,2,16);
        if (front) {
            pane(clear(87),.068f,.945f,0,.926f,16,16);
        } else {
            // Bake the demister into the rear glass instead of laying wires over it.
            float start=.068f;
            for (int i=0;i<7;++i) {
                const float wire=.177f+.107f*i;
                pane(clear(114),start,wire,0,.926f,2,16);
                pane(glass(0x51453d,.24f),wire,wire+.003f,0,.926f,1,16);
                start=wire+.003f;
            }
            pane(clear(114),start,.945f,0,.926f,2,16);
        }
        pane(seal,.945f,1,0,.926f,2,16);
        pane(piano,0,1,.926f,.949f,20,1);
        pane(paint,0,1,.949f,1,20,3);
        trim(g,seal,.004f,16,[&](float v){return screen(front,1,v);});
        trim(g,seal,.005f,16,[&](float v){return screen(front,0,v);});
        trim(g,seal,.004f,20,[&](float u){return screen(front,u,.947f);});
    }
    // Quarter light behind the rear door, with a polished lower rail that turns up the sail.
    for (auto [a,b]:{V2{0,.076f},V2{.076f,.09f},V2{.09f,.18f},V2{.18f,.2f},V2{.2f,.22f},V2{.22f,.545f},
                    V2{.545f,.58f},V2{.58f,.615f},V2{.615f,.941f},V2{.941f,.968f},V2{.968f,1}}) {
        const int n=b-a>.10f?12:b-a>.05f?5:2;
        const auto strip=[&](Mat m,float lo,float hi,int rows) {
            skin(g,m,n,rows,[&](float u,float v){
                return window(lerp(a,b,u),lerp(lo,hi,v));
            },true);
        };
        const bool post=a==0 || b==1;
        const Mat middle=post?paint:a==.09f || a==.22f?clear(113):a==.615f?clear(92):piano;
        strip(post?paint:seal,0,.032f,1);
        strip(post?paint:seal,.032f,.06f,1);
        strip(middle,.06f,.91f,12);
        strip(post?paint:seal,.91f,.946f,1);
        strip(paint,.946f,1,2);
    }
    trim(g,nickel,.007f,34,[](float u){return window(.076f+.877f*u,.029f);});
    trim(g,nickel,.005f,15,[](float v){return window(.076f,.029f+.901f*v);});
    trim(g,seal,.006f,34,[](float u){return window(.076f+.877f*u,.93f);});
    for (float u:{.20f,.58f}) trim(g,seal,.003f,14,[&](float v){return window(u,v);});
}

void wipers(Geo g) {
    // Two different sweep lengths. The blades sit on the curvature of the windscreen.
    for (float sign:{-1.f,1.f}) {
        const auto wiper=[&](float t,float u) {
            V3 p=screen(true,u,std::abs(t));
            if (t<0) p.y=-p.y;
            p.y*=sign;
            return p+Up*.007f;
        };
        const float from=sign>0?-.17f:.07f, to=sign>0?.56f:.889f;
        const float z=sign>0?.095f:.066f;
        trim(g,seal,.006f,12,[&](float t){return wiper(lerp(from,to,t),z+.025f*t);});
        const V3 pivot=wiper(.653f,.017f), joint=wiper(lerp(from,to,.49f),z+.012f);
        const V3 elbow=wiper(.514f,.059f)+Up*.012f;
        g.tube(pivot-Up*.014f,pivot+Up*.006f,.014f,seal,8);
        g.beam(pivot,elbow,.02f,.014f,piano);
        g.beam(elbow,joint+Up*.009f,.013f,.009f,piano);
        g.box(joint+Up*.008f,{.019f,.053f,.012f},seal);
    }
}

void mirror(Geo g,Mat paint) {
    const V3 foot=wing(.556f,.32f);
    g.ellipsoid(foot,{.084f,.046f,.021f},seal,12,5);
    g.beam(foot,{.524f,.925f,.986f},.058f,.036f,piano);
    const auto shell=[](float u,float v) {
        const float a=Tau*v;
        const float y=std::cos(a)*std::cos(1.48f*u), z=std::sin(a)*std::cos(1.48f*u);
        return V3{.434f+.171f*std::sin(1.48f*u)-.03f*y,.968f+.108f*y,1.017f+.06f*z+.012f*y};
    };
    for (int k:{0,1})
        skin(g,k?piano:paint,9,12,[&](float u,float v){return shell(u,.5f*(k+v));},true);
    const V3 center{.434f,.968f,1.017f};
    for (int i=0;i<24;++i) {
        const float a=i/24.f,b=(i+1)/24.f;
        const V3 p=lerp(center,shell(0,a),.86f)+ahead*.006f,q=lerp(center,shell(0,b),.86f)+ahead*.006f;
        g.quad(shell(0,a),p,q,shell(0,b),piano);
        g.tri(center+ahead*.004f,q,p,glass(0xb8c8ce,.79f));
        g.tri(center+ahead*.172f,shell(1,a),shell(1,b),paint);
    }
    trim(g,seal,.005f,24,[&](float v){return shell(0,v);});
    trim(g,nickel,.005f,10,[&](float u){return shell(.18f+.61f*u,0);});
    trim(g,amber,.003f,7,[&](float u){return shell(.44f+.34f*u,0)+out*.004f;});
}

V3 lid(float u,float v) {
    return deck(lerp(hinge,latch,u),lidEdge*v);
}

void bonnet(Geo g,Mat paint) {
    const auto inner=[](float u,float v) {
        return lid(u,v)-Up*(.021f+.014f*std::sin(Pi*u)*(1-v*v));
    };
    skin(g,paint,32,20,lid);
    skin(g,felt,16,10,inner,true);
    skin(g,seal,32,1,[&](float u,float v){return lerp(lid(u,1),inner(u,1),v);});
    trim(g,seal,.003f,32,[](float u){return lid(u,1);});
    for (float k:{0.f,1.f}) {
        skin(g,seal,20,1,[&](float u,float v){return lerp(lid(k,u),inner(k,u),v);},k>0);
        trim(g,seal,.003f,20,[&](float v){return lid(k,v);});
        trim(g,piano,.012f,14,[&](float u){return inner(.08f+.82f*u,lerp(.83f,.14f+.63f*k,u));});
    }
}

void engineBay(Geo g) {
    // The rail turns in above the suspension towers to clear the full width of the wheel tubs.
    const auto bay=[](float u,float v,float depth) {
        const V3 rim=lid(u,v), bottom{lerp(1.001f,2.079f,u),.446f*v,.422f};
        V3 p=lerp(rim,bottom,depth);
        p.y=lerp(rim.y,bottom.y,smooth(0,.24f,depth));
        return p;
    };
    skin(g,shadow,4,4,[&](float u,float v){return bay(u,v,1);});
    skin(g,pewter,32,9,[&](float u,float v){return bay(u,1,v);},true);
    trim(g,seal,.009f,32,[&](float u){return bay(u,1,.075f);});
    for (float k:{0.f,1.f}) {
        skin(g,piano,20,9,[&](float u,float v){return bay(k,u,v);},k==0);
        trim(g,seal,.009f,20,[&](float v){return bay(k,v,.075f);});
    }
    g.tube({1.411f,.402f,.489f},{1.411f,.402f,.78f},.077f,pewter,14);
    g.tube({1.411f,.402f,.78f},{1.411f,.402f,.802f},.051f,piano,14);
    g.tube({1.411f,.402f,.802f},{1.411f,.402f,.817f},.017f,nickel,6);
    g.beam({1.407f,.41f,.774f},{1.134f,0,.789f},.027f,.024f,pewter);
    g.box({2.023f,.191f,.546f},{.045f,.382f,.239f},piano);
    for (int i=0;i<12;++i)
        g.box({2.002f,.016f+i*.031f,.547f},{.02f,.007f,.226f},pewter);
}

void hybrid(Geo g) {
    // Transverse four on the right, inverter and two insulated feeds to the left.
    g.box({1.525f,.051f,.561f},{.49f,.609f,.26f},pewter);
    g.box({1.539f,.106f,.707f},{.393f,.415f,.082f},piano);
    g.box({1.531f,.12f,.751f},{.295f,.356f,.016f},felt);
    for (int i=0;i<4;++i) {
        const float y=.005f+i*.076f;
        g.tube({1.686f,y,.717f},{1.818f,y,.638f},.029f,pewter,8);
        g.tube({1.818f,y,.638f},{1.839f,y,.505f},.029f,piano,8);
        g.box({1.532f,y,.759f},{.22f,.014f,.008f},pewter);
    }
    g.box({1.536f,-.231f,.696f},{.345f,.208f,.101f},steel(0x909b9d,.46f));
    for (int i=0;i<7;++i) g.box({1.529f,-.311f+.026f*i,.748f},{.296f,.012f,.008f},pewter);
    for (float x:{1.545f,1.602f}) {
        constexpr Mat jacket{0xca571a,.52f};
        g.tube({x,-.335f,.701f},{x+.079f,-.392f,.671f},.014f,jacket,8);
        g.tube({x+.079f,-.392f,.671f},{x+.173f,-.353f,.49f},.014f,jacket,8);
    }
    g.tube({1.862f,.334f,.46f},{1.862f,.334f,.666f},.071f,{0xada79e,.62f},12);
    g.tube({1.862f,.334f,.666f},{1.862f,.334f,.689f},.042f,seal,12);
    g.box({1.134f,-.229f,.63f},{.208f,.319f,.126f},seal);
}

V3 face(bool front,float t,float z) {
    const float x=front?nose:tail;
    return station(x,t*flank(x,z).y,z);
}

V3 crest(bool front,float t) {
    const float x=front?nose:tail, split=rail(x)/breadth(x);
    return t<split?deck(x,t/split):wing(x,(t-split)/(1-split));
}

// Two openings cut through the bumper per side. The upper opening on each end
// takes a lamp bowl. The lower front one takes the grille and an air curtain.
V3 intake(float t,float v) {
    const float low=section(t,{{0,.269f},{.52f,.273f},{.69f,.307f},{.79f,.324f},{.91f,.342f},{1,.342f}});
    const float high=section(t,{{0,.502f},{.42f,.494f},{.69f,.431f},{.79f,.505f},{.91f,.54f},{1,.541f}});
    return face(true,t,lerp(low,high,v));
}

constexpr float first=.325f,last=.965f;
V3 lens(bool front,float u,float v,float depth=0) {
    const float low=front?section(u,{{0,.647f},{.22f,.606f},{.57f,.608f},{.809f,.616f},{1,.662f}})
                         :section(u,{{0,.806f},{.23f,.786f},{.58f,.763f},{.838f,.771f},{1,.843f}});
    const float high=front?section(u,{{0,.676f},{.43f,.695f},{.774f,.708f},{1,.702f}})
                          :section(u,{{0,.835f},{.339f,.869f},{.763f,.894f},{1,.89f}});
    return face(front,lerp(first,last,u),lerp(low,high,v))+ahead*(front?-depth:depth);
}

void bumper(Geo g,Mat paint,bool front) {
    const float x=front?nose:tail;
    for (auto [a,b]:{V2{0,first},V2{first,.69f},V2{.69f,.79f},V2{.79f,.91f},V2{.91f,last},V2{last,1}}) {
        const int n=std::max(3,int(std::ceil(42*(b-a))));
        const auto band=[&](Mat m,int rows,auto low,auto high) {
            skin(g,m,n,rows,[&](float u,float v){
                const float t=lerp(a,b,u);
                return face(front,t,lerp(low(t),high(t),v));
            },!front);
        };
        const auto base=[&](float){return sill(x);};
        const auto lip=[&](float t){return front?.234f+.016f*t*t:.314f+.072f*t*t;};
        const auto lo=[](float t){return intake(t,0).z;};
        const auto hi=[](float t){return intake(t,1).z;};
        const auto start=[&](float t){return lens(front,(t-first)/(last-first),0).z;};
        const auto end=[&](float t){return lens(front,(t-first)/(last-first),1).z;};
        band(piano,4,base,lip);
        if (front) {
            band(paint,4,lip,lo);
            if (a==.69f || a>=.91f) band(paint,5,lo,hi);
            band(paint,6,hi,start);
        } else {
            band(paint,20,lip,start);
        }
        if (a<first || a>=last) band(paint,5,start,end);
        skin(g,paint,n,5,[&](float u,float v){
            const float t=lerp(a,b,u);
            return face(front,t,lerp(end(t),crest(front,t).z,v));
        },!front);
    }
}

void grille(Geo g,bool outer) {
    const auto duct=[&](float u,float v,float depth) {
        const float a=outer?.79f:0, b=outer?.91f:.69f;
        const float f=outer?lerp(.15f,.91f,u):u*.917f;
        const V3 p=intake(lerp(a,b,u),v), q=intake(lerp(a,b,f),.088f+.81f*v);
        return lerp(p,q-ahead*(outer?.09f:.123f),depth);
    };
    const int n=outer?6:24;
    skin(g,shadow,n,3,[&](float u,float v){return duct(u,v,1);});
    for (float k:{0.f,1.f}) {
        skin(g,piano,n,2,[&](float u,float v){return duct(u,k,v);},k>0);
        trim(g,outer?piano:pewter,.006f,n,[&](float u){return duct(u,k,0);});
        if (outer || k>0) {
            skin(g,piano,7,2,[&](float u,float v){return duct(k,u,v);},k==0);
            trim(g,piano,.006f,7,[&](float v){return duct(k,v,0);});
        }
    }
    if (outer) {
        skin(g,pewter,2,8,[&](float u,float v){return duct(.263f+.18f*v+.12f*u,v,.22f);});
        skin(g,piano,2,8,[&](float u,float v){return duct(.383f+.18f*v,v,.22f+.57f*u);},true);
        return;
    }
    for (int i=0;i<18;++i) {
        const float u=(i+.5f)/18;
        g.beam(duct(u,.01f,.88f),duct(u,.99f,.88f),.011f,.006f,piano);
    }
    for (int i=0;i<5;++i) {
        const float h=.07f+.199f*i;
        skin(g,pewter,n,1,[&](float u,float v){return duct(u,h+.039f*v,.24f);});
        skin(g,piano,n,1,[&](float u,float v){return duct(u,h+.039f+.075f*v,.24f+.39f*v);});
    }
}

void bowl(Geo g,bool front) {
    const auto edge=[&](float u,float v,float t){return lens(front,u,v,.032f*t);};
    skin(g,front?piano:garnet,32,6,[&](float u,float v){return edge(u,v,1);},!front);
    for (float k:{0.f,1.f}) {
        skin(g,piano,32,1,[&](float u,float v){return edge(u,k,v);},front==(k>0));
        skin(g,piano,6,1,[&](float u,float v){return edge(k,u,v);},front==(k==0));
        trim(g,seal,.004f,32,[&](float u){return edge(u,k,0);});
    }
}

// Fold the outer end of each lamp over the bumper corner and taper it
// into the shoulder. The bumper joint starts below the same lens.
void sideMarker(Geo g,bool front) {
    const float end=front?nose:tail, sign=front?1.f:-1.f;
    const auto marker=[&](float u,float v,float lift) {
        const float z=lens(front,1,v).z;
        if (u<.2f) return face(front,lerp(last,1.f,u*5),z)+ahead*(sign*lift);
        const float t=(u-.2f)*1.25f;
        const float h=lerp(z,(front?.704f:.889f)+.013f*(v-.5f),t);
        return flank(lerp(end,front?1.943f:-2.134f,t),h)+lerp(ahead*sign,out,sat(t*15))*lift;
    };
    skin(g,piano,15,3,[&](float u,float v){return marker(u,v,.005f);},!front);
    for (float k:{0.f,1.f})
        skin(g,seal,15,1,[&](float u,float v){return marker(u,k,.005f*v);},front==(k>0));
    skin(g,front?amber:garnet,15,2,[&](float u,float v){
        return marker(u,.102f+.782f*v,.008f);
    },!front);
    if (!front) {
        skin(g,ruby,15,1,[&](float u,float v){return marker(u,.626f+.218f*v,.011f);},true);
    }
    const float height=front?.538f:.558f;
    const float edge=axle+cut*std::sqrt(1-std::pow((height-spring)/rise,2.f));
    trim(g,seal,.0032f,16,[&](float u){
        const float z=lerp(lens(front,1,0).z,height,smooth(0,.61f,u))-.015f*std::sin(Pi*u);
        return flank(lerp(end,sign*edge,u),z)+out*(.002f+.004f*smooth(.9f,1,u));
    });
}

void headlights(Geo g) {
    bowl(g,true);
    // A fine upper eyebrow and a shorter blade climbing out of the inboard corner.
    skin(g,white,28,2,[](float u,float v){return lens(true,.036f+.926f*u,.762f+.153f*v,.003f);});
    skin(g,white,12,2,[](float u,float v){
        return lens(true,.037f+.361f*u,.632f-.489f*std::sqrt(u)+.127f*v,.004f);
    });
    for (int i=0;i<5;++i) {
        const float t=.176f+.046f*i;
        skin(g,pewter,1,3,[&](float u,float v){
            return lens(true,t+.017f*u+.041f*v,.401f+.279f*v,.014f);
        });
    }
    for (float u:{.518f,.813f}) {
        const V3 center=lens(true,u,.484f);
        const V3 normal=unit(cross(lens(true,u+.006f,.484f)-center,lens(true,u,.49f)-center));
        const V3 middle=center-normal*.005f;
        g.cone(middle-normal*.03f,middle,.035f,.031f,pewter,16,false);
        g.torus(middle,normal,.029f,.003f,nickel,16,5);
        g.cone(middle-normal*.014f,middle,.027f,.021f,glass(0x708ca2),16,false);
        g.tube(middle,middle+normal*.004f,.02f,white,16);
    }
    skin(g,amber,4,2,[](float u,float v){return lens(true,.901f+.064f*u,.212f+.41f*v,.003f);});
    sideMarker(g,true);
    // A folded metal V over the quiet, painted centre panel.
    const auto badge=[](float u,float v) {
        return face(true,u*.083f,.582f+.039f*u+.012f*v)+ahead*.005f;
    };
    skin(g,nickel,6,2,badge);
    trim(g,piano,.004f,6,[&](float u){return badge(u,0);});
}

V3 reverseLight(float u,float v,float depth) {
    return lens(false,.166f+.206f*u+.034f*v,.236f+.233f*v,depth);
}

V3 stopCell(int i,float u,float v) {
    const float start=i==0?.416f:.518f+.075f*(i-1);
    return lens(false,start+.064f*u+.021f*v,.232f+.442f*v,.002f);
}

V3 highStop(float u,float v) {
    return screen(false,.951f+.038f*v,.242f*u)+V3{-.003f,0,.004f};
}

void tailLights(Geo g) {
    bowl(g,false);
    // Two tapering red strokes split at the boot seam. The stop cells occupy
    // the space between them, so the signature stays legible under braking.
    for (auto [a,b]:{V2{.021f,.501f},V2{.517f,.973f}}) {
        skin(g,ruby,16,2,[&](float u,float v){
            return lens(false,lerp(a,b,u),.724f+.163f*v,-.001f);
        },true);
        skin(g,ruby,16,2,[&](float u,float v){
            return lens(false,lerp(a,b,u),.078f+.123f*v+.497f*smooth(.179f,.017f,lerp(a,b,u)),.001f);
        },true);
    }
    skin(g,amber,5,2,[](float u,float v){return lens(false,.905f+.057f*u,.28f+.363f*v,.007f);},true);
    skin(g,pewter,9,2,[](float u,float v){return reverseLight(u,v,.009f);},true);
    for (int i=0;i<6;++i) {
        skin(g,piano,3,2,[&](float u,float v){return stopCell(i,u,v)+ahead*.009f;},true);
    }
    skin(g,seal,1,6,[](float u,float v){return lens(false,.501f+.016f*u,v,.002f);},true);
    sideMarker(g,false);
    const auto reflector=[](float u,float v){
        const float span=.016f+.018f*std::sin(Pi*u);
        return face(false,.616f+.286f*u,.415f+.041f*u+span*(v-.5f))-ahead*.006f;
    };
    skin(g,seal,12,2,reflector,true);
    skin(g,garnet,12,2,[&](float u,float v){
        return reflector(.026f+.948f*u,.134f+.732f*v)-ahead*.004f;
    },true);
    trim(g,lit(0xcd1816,.47f),.004f,10,[&](float u){
        return reflector(.092f+.816f*u,.55f)-ahead*.007f;
    });
    trim(g,pewter,.006f,27,[](float u){
        return face(false,.881f*u,.316f+.058f*u*u)-ahead*.003f;
    });
}

void trunk(Geo g,Mat paint) {
    skin(g,paint,22,24,[](float u,float v){return deck(lerp(tail,shelf,u),v);});
    trim(g,seal,.003f,22,[](float u){return deck(lerp(tail,shelf,u),.79f-.098f*u);});
    trim(g,seal,.003f,24,[](float v){return deck(shelf,v);});
    trim(g,seal,.003f,8,[](float u){
        const V3 p=deck(tail,.79f), q=lens(false,.509f,1);
        return station(tail,lerp(p.y,q.y,u),lerp(p.z,q.z,u))-ahead*.002f;
    });
    trim(g,seal,.004f,12,[](float u){
        return face(false,.651f-.13f*smooth(.19f,1,u),lerp(lens(false,.509f,0).z,.551f,u))-ahead*.002f;
    });
    trim(g,seal,.003f,16,[](float u){return face(false,.521f*u,.551f)-ahead*.002f;});
    // Parcel shelf and its front bulkhead close off the boot behind the bench.
    const auto parcel=[](float u,float v){
        const V3 p=deck(shelf,v);
        return lerp(p-Up*.014f,V3{-1.147f,.752f*v,.936f-.021f*v*v},u);
    };
    skin(g,felt,8,16,parcel);
    skin(g,felt,16,5,[&](float u,float v){
        V3 p=lerp(parcel(1,u),V3{-1.1f,.752f*u,.29f},v);
        p.y-=.16f*u*smooth(0,.25f,v);
        return p;
    },true);
    for (int i=0;i<6;++i) {
        const float u=.523f+.032f*i;
        g.beam(parcel(u,.46f)+Up*.002f,parcel(u,.72f)+Up*.002f,.009f,.005f,seal);
    }
}

void rearTrim(Geo g,const Spec& s) {
    g.box(s.plate+ahead*.031f,{.041f,.411f,.161f},piano);
    g.box(s.plate+V3{.011f,0,.091f},{.041f,.442f,.014f},pewter);
    g.tube(s.plate+V3{-.006f,0,.087f},s.plate+V3{-.014f,0,.087f},.009f,glass(),10);
    g.text({-2.543f,0,.834f},out,Up,"V A L E",.042f,nickel,.85f);
    g.text(station(tail,.534f,.674f)-ahead*.006f,{.146f,1,0},Up,"HYBRID",.027f,nickel);
    const V3 pipe=s.tailpipe, axis=unit(V3{1,0,.31f});
    g.cone(pipe+ahead*.108f,pipe+axis*.045f,.029f,s.outlet,pewter,12,false);
    g.tube(pipe+axis*.045f,pipe,s.outlet,pewter,12,false);
    g.torus(pipe,axis,s.outlet,.003f,pewter,12,5);
    g.tube(pipe+axis*.034f,pipe+axis*.03f,s.outlet-.002f,shadow,12);
}

} // namespace

void vale(Geo g,const Spec& s,Mesh* hood) {
    Mesh shell,panel;
    Geo half{shell};
    const Mat paint=lacquer(s.color);
    side(half,paint,tail,-axle-cut,18);
    side(half,paint,-axle-cut,-axle+cut,archSteps,true);
    side(half,paint,-axle+cut,axle-cut,36);
    side(half,paint,axle-cut,axle+cut,archSteps,true);
    side(half,paint,axle+cut,nose,16);
    doors(half,paint);
    glazing(half,paint);
    mirror(half,paint);
    trunk(half,paint);
    for (auto [a,b]:{V2{cowl,hinge},V2{hinge,latch},V2{latch,nose}}) {
        const float start=a==hinge?lidEdge:0;
        skin(half,paint,a==hinge?32:2,a==hinge?5:24,[&](float u,float v){
            return deck(lerp(a,b,u),lerp(start,1.f,v));
        });
    }
    bonnet({panel},paint);
    if (hood) engineBay(half);
    bumper(half,paint,true);
    bumper(half,paint,false);
    grille(half,false);
    grille(half,true);
    headlights(half);
    tailLights(half);
    mirrorBody(g,shell);
    mirrorBody(hood?Geo{*hood}:g,panel);
    if (hood) hybrid(g);
    wipers(g);
    rearTrim(g,s);
    trim(g,seal,.0027f,24,[](float u){
        const float a=Tau*u;
        return flank(-1.986f+.092f*std::cos(a),.756f+.076f*std::sin(a))+out*.002f;
    });
}

void valeLamps(Geo g,Mat brake,bool reversing) {
    for (float side:{-1.f,1.f}) {
        const auto strip=[&](Mat finish,int count,auto sample) {
            skin(g,finish,count,1,[&](float u,float v){
                V3 p=sample(side>0?1-u:u,v);
                p.y*=side;
                return p;
            });
        };
        for (int i=0;i<6;++i)
            strip(brake,3,[&](float u,float v){return stopCell(i,u,v);});
        if (reversing) strip(lit(0xfff5dc,6),9,[](float u,float v){return reverseLight(u,v,.001f);});
        strip(brake,6,highStop);
    }
}

} // namespace night

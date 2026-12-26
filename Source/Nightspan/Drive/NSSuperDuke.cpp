#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 noseward{1,0,0}, outboard{0,1,0};
constexpr Mat trim{0x1b1d22,.39f,.18f}, shadow{0x080a0d,.64f}, saddlecloth{0x29292e,.78f};
constexpr Mat iron=steel(0x35373b,.42f), caseMetal=steel(0x555656,.39f);
constexpr Mat bright=steel(0xbbbcb8,.26f), pipeMetal=steel(0xb6a48e,.28f);
constexpr Mat vermilion=lacquer(0xcb260c), frameOrange=lacquer(0xff5503);

// A half section runs from the spine over the shoulder to the keel.
// Independent splines let the waist tighten ahead of the rider's knees.
void contour(Geo g,Mat finish,int steps,std::initializer_list<V2> crown,
             std::initializer_list<V2> keel,std::initializer_list<V2> breadth,float fullness,
             bool tank=false) {
    const auto point=[&](float u,float v) {
        const float x=lerp(crown.begin()->x,(crown.end()-1)->x,u);
        const float top=section(x,crown),low=section(x,keel);
        const V2 d=dir(Pi*v);
        const float width=section(x,breadth)*d.y*(1+fullness*d.x*d.x);
        return V3{x,v==0 || v==1 ? 0.f:width,lerp(low,top,.5f+.5f*d.x*(1+fullness*d.y*d.y))};
    };
    skin(g,finish,steps,10,point);
    if(tank) {
        // Narrow two-pronged graphic wrapped over the shoulder of the tank.
        const auto ink=[&](float u,float v) {
            return point(u,v)+.0025f*(outboard+Up);
        };
        for(float slope:{.04f,.19f}) {
            skin(g,vermilion,9,1,[&](float u,float v) {
                const float width=.012f*(1-std::abs(2*u-1))+.001f;
                return ink(.369f+(slope>.1f?.290f:.155f)*u,.232f+u*slope+v*width);
            });
        }
    }
    for(float end:{0.f,1.f}) {
        const V3 mid=lerp(point(end,0),point(end,1),.5f);
        for(int i=0;i<10;++i) {
            V3 a=point(end,.1f*i),b=point(end,.1f*(i+1));
            if(end>0) std::swap(a,b);
            g.tri(mid,a,b,finish);
        }
    }
}

// Folded outer panels have a crisp ridge and a return into the opening.
void fold(Geo g,Mat face,V3 ridge,std::initializer_list<V3> rim,float depth) {
    const V3 back=depth*outboard;
    V3 a=*(rim.end()-1);
    for(V3 b:rim) {
        g.tri(ridge,a,b,face);
        g.quad(a,a-back,b-back,b,trim);
        g.tri(ridge-back,b-back,a-back,iron);
        a=b;
    }
}

void socketBolt(Geo g,V3 p,float radius) {
    g.tube(p-.004f*outboard,p+.002f*outboard,radius,bright,8);
    g.tube(p+.002f*outboard,p+.003f*outboard,.52f*radius,shadow,6);
}

// Curved pipes keep the circumferential highlights continuous at the bends.
void bend(Geo g,Mat m,float radius,V3 a,V3 b,V3 c,V3 d,int n=8) {
    skin(g,m,n,10,[&](float u,float v) {
        const V3 axis=unit(lerp(lerp(b-a,c-b,u),lerp(c-b,d-c,u),u));
        const V3 normal=unit(cross(axis,outboard));
        const V2 r=dir(Tau*v);
        return bezier(a,b,c,d,u)+radius*(r.x*normal+r.y*cross(normal,axis));
    });
}

void tankAndScoops(Geo g,Mat paint) {
    contour(g,paint,28,
        {{-.205f,.858f},{-.150f,.946f},{-.050f,1.059f},{.056f,1.103f},{.223f,1.121f},{.309f,1.104f},{.407f,1.014f}},
        {{-.205f,.788f},{-.085f,.740f},{.138f,.732f},{.336f,.795f},{.407f,.901f}},
        {{-.205f,.067f},{-.085f,.123f},{.032f,.159f},{.235f,.190f},{.327f,.167f},{.407f,.080f}},.23f,true);
    contour(g,trim,13,
        {{.240f,1.119f},{.317f,1.109f},{.421f,1.059f},{.464f,1.034f}},
        {{.240f,.869f},{.370f,.798f},{.464f,.885f}},
        {{.240f,.079f},{.354f,.160f},{.464f,.059f}},.32f);

    // Knee scallop under the tank and a flared lower blade below the inlet.
    const V3 seam{.084f,.190f,.881f},knee{-.187f,.112f,.813f},tip{.609f,.223f,.570f};
    const V3 chine{.145f,.205f,.785f},heel{-.056f,.152f,.723f},rim{.350f,.193f,.705f};
    fold(g,paint,chine,{{-.351f,.115f,.805f},knee,seam,{.393f,.213f,.764f},rim,heel},.063f);
    const V3 flash=lerp(knee,chine,.12f);
    g.tri(flash+.003f*outboard,seam+.003f*outboard,chine+.003f*outboard,vermilion);
    const V3 elbow{.447f,.265f,.761f},beak{.567f,.260f,.798f},point{.351f,.255f,.914f};
    const V3 shoulder{.218f,.197f,.895f},joint{.230f,.211f,.828f};
    const V3 edge{.394f,.274f,.827f};
    fold(g,paint,edge,{shoulder,point,beak,elbow,joint},.050f);
    // Nested flash follows the projecting edge of the upper spoiler.
    const auto stripe=[&](float t,float v) {
        return lerp(lerp(point,beak,t),edge,v)+.002f*outboard;
    };
    g.quad(stripe(.04f,.11f),stripe(.98f,.11f),stripe(.84f,.23f),stripe(.10f,.23f),trim);
    g.tri(shoulder+.002f*outboard,edge+.002f*outboard,joint+.002f*outboard,vermilion);
    const V3 vane{.442f,.262f,.706f},root{.139f,.194f,.848f};
    fold(g,paint,vane,{root,{.337f,.236f,.779f},{.413f,.245f,.761f},tip,{.541f,.216f,.583f},rim},.040f);
    // The outer knife edge bridges the duct, leaving daylight behind its lip.
    fold(g,paint,{.540f,.247f,.707f},{{.478f,.241f,.777f},{.514f,.244f,.794f},
        {.614f,.228f,.568f},{.587f,.233f,.597f}},.023f);
    g.tri(root+.002f*outboard,vane+.002f*outboard,rim+.002f*outboard,vermilion);
    g.tri(vane+.002f*outboard,tip+.002f*outboard,lerp(tip,rim,.29f)+.002f*outboard,trim);
    g.tube({.510f,.244f,.786f},{.604f,.230f,.578f},.004f,trim,5,false);
    socketBolt(g,{.082f,.190f,.867f},.006f);
}

void seats(Geo g,const Spec& s) {
    const float hip=-.19f*s.wheelbase;
    // One-piece cast tail sweeps into the foot of the pillion pad.
    contour(g,trim,24,
        {{-.800f,.979f},{-.632f,.967f},{-.506f,.907f},{-.326f,.798f},{-.092f,.757f}},
        {{-.800f,.961f},{-.667f,.875f},{-.446f,.696f},{-.282f,.636f},{-.092f,.682f}},
        {{-.800f,.064f},{-.655f,.127f},{-.415f,.113f},{-.280f,.124f},{-.092f,.081f}},.38f);
    contour(g,saddlecloth,20,
        {{-.530f,.912f},{-.484f,.903f},{-.382f,.853f},{hip,s.seatHeight},{-.225f,.837f},{-.175f,.861f}},
        {{-.530f,.882f},{-.425f,.801f},{hip,.783f},{-.175f,.805f}},
        {{-.530f,.100f},{-.420f,.137f},{hip,.145f},{-.175f,.089f}},.42f);
    contour(g,saddlecloth,14,
        {{-.815f,1.000f},{-.769f,1.018f},{-.603f,1.009f},{-.554f,.992f},{-.506f,.923f}},
        {{-.815f,.974f},{-.714f,.961f},{-.506f,.907f}},
        {{-.815f,.072f},{-.745f,.125f},{-.595f,.142f},{-.506f,.110f}},.40f);
    bend(g,rubber(0x434345),.003f,{-.511f,.116f,.896f},{-.441f,.142f,.837f},
         {-.391f,.144f,.814f},{-.292f,.142f,.815f});
    bend(g,iron,.003f,{-.800f,.091f,.986f},{-.727f,.149f,.983f},{-.593f,.149f,.96f},{-.526f,.126f,.929f});
    fold(g,iron,{-.509f,.141f,.811f},{{-.739f,.128f,.964f},{-.537f,.137f,.922f},
         {-.363f,.121f,.761f},{-.287f,.127f,.645f},{-.417f,.118f,.681f}},.039f);
    fold(g,trim,{-.295f,.142f,.716f},{{-.427f,.135f,.799f},{-.030f,.128f,.690f},
         {-.269f,.141f,.630f}},.039f);
    g.tube({-.536f,.135f,.738f},{-.572f,.172f,.564f},.012f,iron,8);
    g.tube({-.572f,.172f,.564f},{-.366f,.126f,.688f},.013f,iron,8);
    for(V3 p:{V3{-.713f,.134f,.958f},V3{-.590f,.141f,.924f},V3{-.363f,.135f,.688f}})
        socketBolt(g,p,.008f);
}

V3 tailLens(float t,float v) {
    return {-.946f+.022f*t*t+.004f*v,.101f*t,.886f+.016f*t*t+.014f*v*(1-.32f*t)};
}

void tailCarrier(Geo g,const Spec& s) {
    contour(g,trim,10,{{-.919f,.906f},{-.850f,.919f},{-.690f,.929f}},
            {{-.919f,.866f},{-.858f,.864f},{-.690f,.859f}},
            {{-.919f,.080f},{-.860f,.091f},{-.690f,.074f}},.42f);
    skin(g,Mat{0x640715,.18f,.28f},10,3,[](float t,float v) {
        return tailLens(t,2.6f*v-1.3f)+.0016f*noseward;
    },true);
    for(float h:{-1.3f,1.3f}) {
        skin(g,trim,10,1,[&](float t,float v) {
            return lerp(tailLens(t,h)+.0016f*noseward,V3{-.894f,.079f*t,.888f+h*.012f},v);
        },h>0);
    }
    skin(g,trim,1,1,[](float u,float v) {
        const float h=2.6f*u-1.3f;
        return lerp(tailLens(1,h)+.0016f*noseward,V3{-.894f,.079f,.888f+h*.012f},v);
    });
    const V3 bracket=s.plate+V3{.025f,.052f,0};
    g.beam({-.877f,.042f,.888f},bracket,.026f,.024f,iron);
    g.tube(bracket,bracket+.027f*Up,.011f,iron,8);
    const V3 lamp{-.908f,.155f,.874f};
    g.tube({-.900f,.071f,.878f},lamp,.008f,trim,8);
    g.ellipsoid(lamp,{.018f,.043f,.013f},iron,10,5);
    g.ellipsoid(lamp-.010f*noseward,{.010f,.038f,.009f},Mat{0xed8725,.21f,.26f,.36f},10,4);
}

void mirrors(Geo g,const Spec& s) {
    const V3 base{-.19f*s.wheelbase+.650f,.222f,s.seatHeight+.308f};
    const V3 elbow{.383f,.242f,1.203f},ball{.389f,.353f,1.265f};
    g.cone(base,elbow,.016f,.011f,iron,8);
    g.tube(elbow,ball,.009f,trim,8);
    g.ellipsoid(ball,{.022f,.021f,.020f},iron,8,5);
    Geo pod=g.local({.385f,.383f,1.270f},-.31f,.086f,-.16f);
    constexpr V2 outline[]={{-.072f,-.020f},{-.065f,-.030f},{.034f,-.040f},{.064f,-.029f},
                             {.071f,.018f},{.056f,.038f},{-.018f,.040f},{-.065f,.017f}};
    const auto vertex=[](V2 p,float x,float scale){return V3{x,p.x*scale,p.y*scale};};
    V2 last=outline[7];
    for(V2 p:outline) {
        const V3 a=vertex(last,-.015f,1),b=vertex(p,-.015f,1);
        const V3 c=vertex(last,.013f,.93f),d=vertex(p,.013f,.93f);
        const V3 e=vertex(last,-.016f,.88f),f=vertex(p,-.016f,.88f);
        pod.quad(a,b,d,c,trim);
        pod.tri({.036f,-.013f,0},c,d,iron);
        pod.quad(b,a,e,f,trim);
        pod.tri({-.018f,0,0},f,e,glass(0x87949e,.71f));
        last=p;
    }
}

// The running light is suspended around two separate projector barrels.
// Its two legs meet at a high, outboard knuckle with a deep inner bevel.
void lightGuide(Geo g) {
    const auto path=[](float t,float v,float depth) {
        const float y=section(t,{{0,.029f},{.27f,.122f},{.34f,.129f},{.45f,.119f},{1,.062f}});
        const float z=section(t,{{0,.980f},{.27f,.931f},{.34f,.911f},{.45f,.881f},{1,.749f}});
        const float angle=section(t,{{0,.990f},{.26f,.935f},{.345f,0},{.47f,-.350f},{1,-.387f}});
        const float h=section(t,{{0,.018f},{.315f,.024f},{.51f,.019f},{1,.014f}})*v;
        return V3{.687f-.43f*(z-.857f)-.12f*(y-.074f)+depth,y+h*std::cos(angle),z+h*std::sin(angle)};
    };
    skin(g,caseMetal,22,4,[&](float u,float v){
        return path(u,2*v-1,-.005f-.005f*std::abs(2*v-1));
    });
    for(float edge:{-1.f,1.f}) {
        skin(g,trim,22,1,[&](float u,float v){return path(u,edge,-.010f-.041f*v);},edge<0);
    }
    // A black knuckle separates the two inset blades on each side.
    for(int leg=0;leg<2;++leg) {
        auto blade=[&](float u,float v,float depth) {
            const float t=leg?.399f+.538f*u:.028f+.256f*u;
            return path(t,v*(.78f+.22f*std::sin(Pi*u)),depth);
        };
        skin(g,bright,10,2,[&](float u,float v){return blade(u,1.22f*v-.61f,-.002f);});
        skin(g,lit(0xe0f6ff,3.8f),10,3,[&](float u,float v){
            return blade(.027f+.946f*u,.86f*v-.43f,.002f-.008f*(v-.5f)*(v-.5f));
        });
    }
    skin(g,iron,22,1,[&](float u,float v){return path(u,2*v-1,-.051f);},true);
    for(float end:{0.f,1.f})
        skin(g,trim,1,1,[&](float u,float v){return path(end,2*u-1,-.010f-.041f*v);},end>0);
    g.beam({.594f,.019f,.968f},path(.04f,0,-.028f),.039f,.034f,iron);
    g.beam({.632f,.018f,.904f},path(.345f,0,-.023f),.025f,.014f,iron);
    g.beam({.649f,.018f,.824f},path(.874f,0,-.035f),.024f,.015f,iron);
    g.beam({.560f,.093f,.920f},path(.30f,0,-.039f),.029f,.026f,trim);
    g.beam({.586f,.099f,.823f},path(.94f,0,-.031f),.022f,.025f,iron);
    // Short smoked instrument brow on the naked road version.
    const auto brow=[](float u,float v) {
        return V3{.680f-.059f*u*u-.046f*v,.106f*u,1.009f-.049f*u*u+.095f*v};
    };
    skin(g,glass(0x222632),8,3,brow);
    skin(g,trim,8,2,[&](float u,float v){return brow(u,v)-.005f*noseward;},true);
    skin(g,iron,8,1,[&](float u,float v){return brow(u,1)-.005f*v*noseward;});
    skin(g,trim,8,1,[&](float u,float v){return brow(u,0)-.005f*v*noseward;},true);
    skin(g,iron,2,1,[&](float u,float v){return brow(1,u)-.005f*v*noseward;},true);
    g.beam({.591f,.057f,1.041f},brow(.62f,.42f),.025f,.026f,iron);
    g.tube({.594f,.057f,1.041f},{.607f,.152f,1.060f},.007f,trim,8);
    g.ellipsoid({.608f,.164f,1.061f},{.014f,.041f,.012f},trim,10,5);
    g.ellipsoid({.616f,.164f,1.061f},{.009f,.035f,.008f},Mat{0xff8d23,.21f,.22f,.27f},10,4);
}

void projectors(Geo g) {
    g.beam({.614f,0,.995f},{.669f,0,.788f},.056f,.048f,iron);
    g.tube({.558f,0,.914f},{.630f,0,.914f},.039f,trim,10);
    g.tube({.575f,0,.841f},{.668f,0,.821f},.031f,trim,10);
    for(int i=0;i<2;++i) {
        const float z=i?.802f:.886f,x=i?.688f:.657f,r=i?.024f:.026f;
        const V3 p{x,0,z};
        // The cast square surrounds narrow to a round seat for each lens.
        auto seat=[&](float u,float radius,float depth,float corner) {
            const V2 d=dir(Tau*u);
            return p+V3{depth,radius*d.x*(1+corner*d.y*d.y),.86f*radius*d.y*(1+corner*d.x*d.x)};
        };
        for(int j=0;j<16;++j)
            g.tri(p-.050f*noseward,seat((j+1)/16.f,.046f,-.050f,.49f),seat(j/16.f,.046f,-.050f,.49f),iron);
        skin(g,iron,16,1,[&](float u,float v){return seat(u,.046f-.003f*v,-.050f+.054f*v,.49f);});
        skin(g,caseMetal,16,1,[&](float u,float v){return seat(u,.043f-.008f*v,.004f+.004f*v,.49f);});
        skin(g,shadow,16,1,[&](float u,float v){return seat(u,.035f-.005f*v,.008f-.008f*v,.49f*(1-v));});
        skin(g,bright,16,1,[&](float u,float v){return seat(u,lerp(.030f,r,v),.006f*v,0);});
        skin(g,lit(i?0xd8e7ff:0xecffff,i?2.8f:4.8f),16,3,[&](float u,float v) {
            return seat(u,r*(1-.995f*v),.006f+.013f*v*(2-v),0);
        });
    }
    for(int i=-2;i<=2;++i) {
        const V3 p{.678f,.009f*i,.832f};
        g.beam(p,p+V3{-.008f,0,.021f},.004f,.021f,caseMetal);
    }
}

void trellis(Geo g,const Spec& s) {
    const Frame stem=bikeHeadstock(s);
    const V3 head=stem.point({0,.032f,-.116f});
    const V3 rear{-.265f,.142f,.625f},bottom{-.157f,.156f,.442f},knot{-.010f,.155f,.654f};
    const V3 joint{.160f,.153f,.691f},front{.205f,.143f,.477f},crossing{.337f,.132f,.730f};
    g.tube(rear,joint,.019f,frameOrange,10,false);
    g.tube(joint,crossing,.019f,frameOrange,10,false);
    g.tube(crossing,head,.021f,frameOrange,10,false);
    g.tube(knot,head,.017f,frameOrange,10,false);
    g.tube(front,crossing,.018f,frameOrange,10,false);
    g.tube(bottom,knot,.016f,frameOrange,10,false);
    g.tube(rear,bottom,.014f,frameOrange,10,false);
    g.tube(rear,{-.356f,.124f,.702f},.020f,iron,9);
    g.tube({-.135f,.024f,.719f},knot,.015f,iron,8);
    g.tube(bottom,{-.10f,.125f,.41f},.022f,caseMetal,8);
    for(V3 p:{rear,bottom,knot,joint,front}) {
        g.tube(p-.043f*outboard,p+.022f*outboard,.022f,frameOrange,10);
        g.tube(p+.022f*outboard,p+.023f*outboard,.016f,shadow,10);
        socketBolt(g,p+.024f*outboard,.010f);
    }
    bend(g,rubber(),.016f,{.352f,.123f,.665f},{.296f,.150f,.530f},
         {.084f,.148f,.631f},{.079f,.140f,.489f},10);
    g.tube({.185f,.128f,.567f},{.210f,.128f,.574f},.021f,iron,8);
}

void cooler(Geo g) {
    // The core wraps back at the outer tanks, behind the front tire.
    const auto core=[](float u,float v) {
        return V3{.382f+.051f*v-.035f*u*u,.166f*u,.412f+.323f*v};
    };
    skin(g,iron,8,2,core);
    skin(g,shadow,8,2,[&](float u,float v){return core(u,v)-.041f*noseward;},true);
    for(float end:{0.f,1.f}) {
        skin(g,caseMetal,8,1,[&](float u,float v){return core(u,end)-.041f*v*noseward;},end==0);
        g.tube(core(0,end),core(.98f,end),.009f,iron,8,false);
    }
    for(int i=1;i<22;++i) {
        const float v=i/22.f;
        skin(g,trim,5,1,[&](float u,float t){return core(u,v+.018f*t)+.002f*noseward;});
    }
    g.tube(core(1,0)-.017f*noseward,core(1,1)-.017f*noseward,.026f,iron,10);
    g.tube(core(.67f,0),core(.67f,1),.004f,shadow,6,false);
    fold(g,trim,{.462f,.201f,.511f},{{.360f,.166f,.607f},{.572f,.212f,.570f},
         {.499f,.200f,.481f},{.361f,.168f,.398f}},.037f);
    socketBolt(g,{.368f,.171f,.420f},.007f);
    g.tube({.379f,.179f,.472f},{.399f,.179f,.569f},.010f,caseMetal,8);
}

void twin(Geo g) {
    const V3 crank{.063f,0,.396f};
    g.tube(crank-.114f*outboard,crank+.116f*outboard,.134f,iron,18);
    g.tube({-.059f,-.111f,.403f},{-.059f,.118f,.403f},.112f,iron,16);
    g.ellipsoid({.049f,0,.286f},{.159f,.105f,.061f},iron,14,6);
    for(float pitch:{radians(44.f),radians(119.f)}) {
        const bool front=pitch<Pi*.5f;
        Geo bank=g.local(crank+(front?.019f:-.019f)*outboard,0,pitch);
        bank.cone({.045f,0,0},{.206f,0,0},.095f,.108f,iron,10);
        bank.tube({.181f,0,0},{.196f,0,0},.111f,caseMetal,10);
        bank.cone({.198f,0,0},{.267f,0,0},.119f,.117f,iron,10);
        bank.tube({.265f,0,0},{.277f,0,0},.120f,caseMetal,10);
        bank.cone({.278f,0,0},{.311f,0,0},.117f,.096f,trim,10);
        for(float side:{-1.f,1.f}) {
            for(float end:{-1.f,1.f}) {
                const V3 p{.293f,.092f*side,.061f*end};
                bank.tube(p-.050f*side*outboard,p+.012f*side*outboard,.037f,iron,10);
                bank.tube(p+.012f*side*outboard,p+.016f*side*outboard,.020f,caseMetal,8);
                bank.tube(p+.016f*side*outboard,p+.019f*side*outboard,.008f,bright,6);
                bank.tube({.076f,side*.077f,end*.039f},{.246f,side*.097f,end*.052f},.008f,caseMetal,6);
            }
        }
        g.cone({front?.194f:-.034f,0,.595f},{front?.151f:.014f,0,.760f},.043f,.054f,trim,10);
    }
    g.ellipsoid({.075f,0,.730f},{.207f,.112f,.088f},trim,12,6);
    // Large right clutch cover and smaller left alternator housing.
    for(float side:{-1.f,1.f}) {
        const V3 p=side>0?V3{-.029f,.108f,.396f}:V3{.084f,-.105f,.404f};
        const V3 out=side*outboard;
        const float r=side>0?.103f:.090f;
        g.tube(p,p+.025f*out,r,iron,18);
        g.tube(p+.024f*out,p+.032f*out,r*.93f,caseMetal,18);
        g.cone(p+.032f*out,p+.047f*out,r*.92f,r*.76f,iron,20);
        g.cone(p+.047f*out,p+.052f*out,r*.76f,r*.65f,caseMetal,20);
        g.tube(p+.052f*out,p+.054f*out,r*.56f,iron,18);
        if(side<0) g.tube(p+.053f*out,p+.061f*out,.026f,caseMetal,10);
        for(int i=0;i<9;++i) {
            const V2 v=dir(Tau*i/9)*(.93f*r);
            const V3 bolt=p+V3{v.x,0,v.y};
            g.tube(bolt+.023f*out,bolt+.035f*out,.008f,iron,7);
            g.tube(bolt+.035f*out,bolt+.039f*out,.005f,bright,6);
        }
        const V3 drain{.061f,.096f*side,.287f};
        g.tube(drain,drain+.030f*out,.027f,caseMetal,10);
        g.tube(drain+.030f*out,drain+.038f*out,.012f,bright,6);
    }
}

void exhaustSystem(Geo g,const Spec& s) {
    // The forward header makes a tight S on the right before turning
    // under the crankcase. The rear bank feeds the lower loop.
    constexpr Mat annealed=steel(0x90745e,.36f);
    const V3 port{.291f,.071f,.511f},turn{.224f,.165f,.426f},toe{.225f,.165f,.292f};
    g.tube({.258f,.060f,.538f},port,.045f,caseMetal,10);
    bend(g,pipeMetal,.033f,port,{.361f,.107f,.428f},{.276f,.165f,.426f},turn);
    bend(g,pipeMetal,.033f,turn,{.116f,.165f,.426f},{.120f,.165f,.292f},toe);
    bend(g,pipeMetal,.033f,toe,{.349f,.165f,.292f},{.338f,.122f,.218f},{.230f,.122f,.218f});
    g.tube({.230f,.122f,.218f},{-.121f,.122f,.218f},.033f,pipeMetal,12,false);
    bend(g,pipeMetal,.033f,{-.121f,.122f,.218f},{-.211f,.122f,.218f},
         {-.171f,.126f,.296f},{-.163f,.060f,.294f});
    g.tube({.224f,.165f,.426f},{.238f,.165f,.426f},.034f,annealed,10,false);
    bend(g,annealed,.030f,{-.137f,-.024f,.574f},{-.249f,-.023f,.491f},
         {-.131f,-.082f,.280f},{-.119f,-.053f,.245f},10);
    g.tube({-.119f,-.053f,.245f},{.194f,-.053f,.245f},.031f,pipeMetal,10);
    bend(g,pipeMetal,.031f,{.194f,-.053f,.245f},{.364f,-.053f,.245f},
         {.345f,.048f,.183f},{.196f,.048f,.183f},10);
    g.tube({.196f,.048f,.183f},{-.120f,.048f,.183f},.031f,pipeMetal,10,false);
    g.ellipsoid({-.065f,0,.218f},{.195f,.137f,.069f},pipeMetal,16,7);
    g.cone({-.167f,0,.225f},{-.326f,.135f,.251f},.071f,.041f,annealed,12);
    bend(g,pipeMetal,.041f,{-.326f,.135f,.251f},{-.354f,.160f,.260f},
         {-.352f,.210f,.300f},{-.393f,.210f,.319f});
    fold(g,iron,{-.258f,.191f,.267f},{{-.350f,.206f,.310f},{-.242f,.171f,.330f},
         {-.191f,.157f,.285f},{-.208f,.166f,.227f},{-.293f,.177f,.226f}},.026f);
    socketBolt(g,{-.240f,.189f,.273f},.007f);

    Geo can=g.local(s.tailpipe,0,-.46f);
    // Rolled rim, inset black baffle and trapezoidal heat shield.
    can.cone({.028f,0,0},{.308f,0,0},.081f,.058f,steel(0xc5b7a4,.34f),16,false);
    can.cone({.308f,0,0},{.352f,0,0},.058f,.043f,caseMetal,16);
    can.cone({.024f,0,0},{.032f,0,0},.082f,.082f,bright,16,false);
    can.cone({0,0,0},{.026f,0,0},.058f,.082f,pipeMetal,16,false);
    can.tube({0,0,0},{.014f,0,0},.058f,iron,16);
    can.torus({-.002f,0,0},noseward,.056f,.004f,bright,16,5);
    can.torus({},noseward,s.outlet+.004f,.005f,pipeMetal,16,5);
    can.tube({-.001f,0,0},{.003f,0,0},s.outlet,shadow,16);
    can.beam({.070f,0,.067f},{.157f,0,.069f},.034f,.015f,iron);
    g.tube({-.572f,.172f,.564f},{-.552f,.210f,.476f},.014f,iron,8);
    socketBolt(g,{-.565f,.207f,.517f},.009f);
}
} // namespace

void superDuke(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    Mesh half;
    Geo side{half};
    tankAndScoops(side,paint);
    seats(side,s);
    trellis(side,s);
    cooler(side);
    mirrors(side,s);
    lightGuide(side);
    tailCarrier(side,s);
    mirrorBody(g,half);
    projectors(g);
    twin(g);
    exhaustSystem(g,s);
    const V3 filler{.237f,0,1.120f};
    g.tube(filler-.010f*Up,filler+.006f*Up,.062f,iron,24);
    g.tube(filler+.006f*Up,filler+.008f*Up,.050f,bright,20);
    g.tube(filler+.008f*Up,filler+.010f*Up,.038f,caseMetal,18);
    g.beam(filler+V3{-.021f,0,.011f},filler+V3{.021f,0,.011f},.027f,.004f,iron);
}

void superDukeLamps(Geo g,Mat brake,bool) {
    for(float side:{-1.f,1.f}) {
        skin(g,brake,12,2,[&](float u,float v) {
            V3 p=tailLens(.96f*u,1.8f*v-.9f);
            p.y*=side;
            return p;
        },side>0);
    }
}
} // namespace night

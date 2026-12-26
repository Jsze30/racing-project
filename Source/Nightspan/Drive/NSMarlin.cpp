#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 across{0,1,0};
constexpr Mat carbon{0x131d24,.53f,.26f}, gasket{0x090f15,.68f,.05f};
constexpr Mat ceramic=steel(0x263943,.31f), edge=steel(0x84979c,.22f);
constexpr Mat copper=steel(0xe48642,.23f), brass=steel(0xf2b740,.24f);
constexpr Mat gold=lit(0xffb312,3.6f), honey=lit(0xff8008,1.45f);
constexpr V3 pivot{-.305f,.124f,.411f};

// Closed sections ordered from tail to nose. Stations are X, lateral center,
// half beam, keel and crown. Keep the shoulders tangent over the crests.
void shell(Geo g,Mat finish,std::initializer_list<std::array<float,5>> stations,
           int steps=4,int sides=16,float fullness=.32f) {
    const int last=int(stations.size())-1;
    const auto* key=stations.begin();
    const auto at=[&](int i,int j) {
        const int k=std::min(i/steps,last-1);
        const float t=float(i-k*steps)/steps;
        const float dx=key[k+1][0]-key[k][0];
        const auto interpolate=[&](int field) {
            const auto slope=[&](int n) {
                return (key[n+1][field]-key[n][field])/(key[n+1][0]-key[n][0]);
            };
            const auto gradient=[&](int n) {
                if (!n || n==last) return slope(n?last-1:0);
                const float a=slope(n-1),b=slope(n);
                return a*b>0?2*a*b/(a+b):0.f;
            };
            return lerp(key[k][field],key[k+1][field],t*t*(3-2*t))
                +dx*t*(1-t)*lerp(gradient(k),-gradient(k+1),t);
        };
        const V2 d=dir(Tau*((j+sides)%sides)/sides);
        const float y=d.y*(1+fullness*d.x*d.x),z=d.x*(1+fullness*d.y*d.y);
        return V3{key[k][0]+t*dx,interpolate(1)+y*interpolate(2),
                  lerp(interpolate(3),interpolate(4),.5f+.5f*z)};
    };
    const int count=last*steps;
    auto base=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for (int i=0;i<=count;++i) {
        for (int j=0;j<sides;++j) {
            V3 tangent=at(i,j+1)-at(i,j-1);
            V3 axis=unit(at(std::min(count,i+1),j)-at(std::max(0,i-1),j));
            g.vertex(at(i,j),cross(axis,tangent),{float(i)/count,float(j)/sides},finish);
            if (!i) continue;
            const auto a=base+(i-1)*sides+j,b=base+(i-1)*sides+(j+1)%sides;
            g.face(a,a+sides,b);
            g.face(b,a+sides,b+sides);
        }
    }
    for (int i:{0,count}) {
        const V3 center=.5f*(at(i,0)+at(i,sides/2));
        for (int j=0;j<sides;++j)
            g.tri(center,at(i,j),at(i,j+(i?-1:1)),finish);
    }
}

// Sweep a circular conduit along a spatial curve without twisting at bends.
template<class Path>
void conduit(Geo g,Mat m,float r,Path path,int steps=16,int sides=6,V3 ref=across) {
    const auto base=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for (int i=0;i<=steps;++i) {
        const float t=float(i)/steps;
        const V3 axis=unit(path(sat(t+.002f))-path(sat(t-.002f)));
        const V3 up=unit(cross(axis,ref));
        ref=cross(up,axis);
        const V3 p=path(t);
        for (int j=0;j<sides;++j) {
            const V2 d=dir(Tau*j/sides);
            const V3 n=d.x*ref-d.y*up;
            g.vertex(p+n*r,n,{t,float(j)/sides},m);
            if (!i) continue;
            const auto a=base+(i-1)*sides+j,b=base+(i-1)*sides+(j+1)%sides;
            g.face(a,a+sides,b);
            g.face(b,a+sides,b+sides);
        }
    }
}

void ferrule(Geo g,V3 p,float r) {
    g.cone(p-.004f*across,p+.002f*across,r,.87f*r,edge,10);
    g.tube(p+.002f*across,p+.003f*across,.47f*r,gasket,6);
}

void chassis(Geo g,Mat paint) {
    // The deep cell box narrows under the boots and behind the steering head.
    shell(g,carbon,{
        {-.402f,0,.057f,.331f,.418f},{-.357f,0,.102f,.267f,.496f},
        {-.240f,0,.123f,.196f,.599f},{-.057f,0,.125f,.193f,.664f},
        {.159f,0,.135f,.195f,.708f},{.320f,0,.155f,.236f,.737f},
        {.381f,0,.124f,.322f,.724f},{.402f,0,.085f,.470f,.691f}},4,20,.45f);
    shell(g,ceramic,{
        {-.302f,0,.057f,.208f,.247f},{-.223f,0,.093f,.178f,.264f},
        {.056f,0,.108f,.160f,.251f},{.220f,0,.103f,.171f,.252f},
        {.347f,0,.089f,.235f,.319f}},4,16,.43f);
    shell(g,gasket,{
        {-.636f,0,.051f,.784f,.833f},{-.537f,0,.078f,.717f,.829f},
        {-.425f,0,.113f,.603f,.767f},{-.287f,0,.117f,.526f,.743f},
        {-.171f,0,.096f,.573f,.739f},{.093f,0,.085f,.648f,.791f}});
    shell(g,Mat{0x263039,.81f,.03f},{
        {-.534f,0,.061f,.803f,.833f},{-.488f,0,.109f,.771f,.848f},
        {-.43f,0,.135f,.722f,.815f},{-.327f,0,.14f,.701f,.768f},
        {-.21f,0,.118f,.695f,.757f},{-.091f,0,.082f,.718f,.772f},
        {.038f,0,.055f,.747f,.822f}},5,20);
    shell(g,paint,{
        {-.097f,0,.046f,.745f,.770f},{-.035f,0,.074f,.688f,.803f},
        {.087f,0,.109f,.656f,.901f},{.202f,0,.146f,.647f,.946f},
        {.305f,0,.164f,.662f,.955f},{.406f,0,.122f,.701f,.893f},
        {.482f,0,.048f,.753f,.824f},{.581f,0,.043f,.780f,.818f}},5,24);
    shell(g,ceramic,{
        {.009f,0,.012f,.813f,.850f},{.115f,0,.046f,.891f,.926f},
        {.224f,0,.061f,.934f,.961f},{.297f,0,.059f,.947f,.966f},
        {.391f,0,.027f,.888f,.921f},{.421f,0,.015f,.854f,.878f}},4,16);
    Geo inlet=g.local({.253f,0,.962f},0,.066f);
    inlet.tube(-.005f*Up,.004f*Up,.046f,gasket,32);
    inlet.cone(.004f*Up,.008f*Up,.044f,.040f,brass,32);
    inlet.tube(.007f*Up,.009f*Up,.035f,carbon,32);
    inlet.beam({-.018f,0,.010f},{.018f,0,.010f},.004f,.002f,honey);
    const Frame stem=pose({.525f,0,.975f},0,.344f);
    g.tube(stem.point({0,0,-.208f}),stem.point({0,0,-.034f}),.057f,ceramic,18);
    g.tube(stem.point({0,0,-.061f}),stem.point({0,0,-.05f}),.059f,copper,18);
}

void structure(Geo g,Mat paint) {
    // Ventilated subframe, pivot casting and the high-voltage service loop.
    const V3 foot{-.214f,.118f,.368f};
    g.cone(foot,pivot,.043f,.056f,ceramic,12);
    g.beam(foot,{-.107f,.143f,.307f},.046f,.033f,carbon);
    g.beam({-.189f,.149f,.337f},{-.076f,.153f,.425f},.012f,.017f,copper);
    g.cone(pivot,{-.401f,.089f,.673f},.045f,.027f,ceramic,12);
    g.cone(pivot,{-.098f,.093f,.605f},.034f,.024f,carbon,12);
    g.tube(pivot-across*.058f,pivot+across*.026f,.063f,carbon,20);
    g.cone(pivot+.021f*across,pivot+.027f*across,.060f,.049f,ceramic,20);
    g.cone(pivot+across*.025f,pivot+across*.031f,.048f,.043f,edge,20);
    g.tube(pivot+across*.031f,pivot+across*.033f,.036f,ceramic,20);
    g.torus(pivot+across*.034f,across,.026f,.0024f,copper,24,6);
    ferrule(g,pivot+.034f*across,.019f);
    for (float x:{-.016f,.016f}) {
        conduit(g,x>0?copper:ceramic,.008f,[&](float t) {
            return bezier({-.335f+x,.115f,.456f},{-.359f+x,.125f,.548f},
                          {-.296f+x,.122f,.620f},{-.167f+x,.105f,.614f},t);
        },13,8);
    }
    for (int i=0;i<7;++i) {
        const V3 p{-.251f+.029f*i,.124f,.319f};
        g.beam(p,p+V3{.037f,0,.212f},.017f,.012f,ceramic);
    }
    shell(g,paint,{
        {-.349f,.105f,.004f,.258f,.265f},{-.240f,.125f,.020f,.204f,.266f},
        {.067f,.128f,.022f,.189f,.264f},{.299f,.132f,.031f,.220f,.357f},
        {.374f,.122f,.021f,.340f,.411f},{.393f,.121f,.007f,.393f,.404f}},4,12);
    conduit(g,copper,.003f,[](float t) {
        const float x=lerp(-.305f,.337f,t);
        const float y=section(x,{{-.305f,.132f},{-.24f,.144f},{.067f,.15f},
                                 {.299f,.163f},{.337f,.159f}});
        const float z=section(x,{{-.305f,.249f},{-.21f,.242f},{.01f,.239f},
                                 {.207f,.256f},{.337f,.334f}});
        return V3{x,y,z};
    },32);
    for (float x:{-.21f,-.138f,-.066f,.006f,.078f})
        ferrule(g,{x,.148f+.012f*x,.216f},.0065f);
    g.tube({.320f,.080f,.693f},{.575f,.015f,.809f},.032f,carbon,14);
    g.tube({.586f,.006f,.808f},{.753f,.038f,.898f},.018f,ceramic,12);
}

void fairing(Geo g,Mat paint) {
    // The upper blade sweeps back under the rider's thigh. Below it the
    // splitter turns air through three staggered channels around the cell.
    shell(g,paint,{
        {-.560f,.105f,.016f,.741f,.799f},{-.425f,.121f,.021f,.665f,.737f},
        {-.275f,.110f,.019f,.595f,.683f},{-.100f,.106f,.024f,.556f,.679f},
        {.088f,.115f,.031f,.552f,.765f},{.220f,.159f,.044f,.519f,.843f},
        {.320f,.191f,.065f,.483f,.858f},{.398f,.202f,.065f,.607f,.846f},
        {.481f,.194f,.051f,.708f,.844f},{.591f,.169f,.038f,.787f,.862f},
        {.739f,.163f,.038f,.816f,.903f},{.821f,.153f,.037f,.831f,.939f},
        {.873f,.127f,.018f,.875f,.927f}},5,20,.16f);
    shell(g,carbon,{
        {.072f,.118f,.019f,.329f,.638f},{.194f,.141f,.021f,.277f,.686f},
        {.281f,.164f,.026f,.317f,.756f},{.371f,.159f,.033f,.399f,.749f},
        {.413f,.144f,.015f,.554f,.739f}},4,16);
    shell(g,paint,{
        {-.054f,.120f,.006f,.246f,.255f},{.084f,.136f,.016f,.255f,.342f},
        {.222f,.165f,.038f,.268f,.387f},{.339f,.175f,.050f,.313f,.513f},
        {.397f,.160f,.044f,.411f,.655f},{.426f,.146f,.029f,.540f,.696f},
        {.456f,.147f,.012f,.665f,.728f},{.464f,.169f,.006f,.707f,.725f}},4,16,.22f);
    for (int i=0;i<3;++i) {
        const float z=.372f+.065f*i;
        const float y=.178f+.012f*i;
        const float x=.132f+.020f*i;
        shell(g,i==2?paint:ceramic,{
            {x,y-.032f,.004f,z-.022f,z-.014f},
            {x+.077f,y+.002f,.014f,z-.010f,z+.015f},
            {x+.165f,y+.037f,.017f,z+.034f,z+.078f},
            {x+.225f,y+.026f,.012f,z+.109f,z+.145f},
            {x+.254f,y-.008f,.008f,z+.189f,z+.205f}},4,12);
        conduit(g,copper,.0032f,[&](float t) {
            return bezier({x+.027f,y-.017f,z-.012f},{x+.146f,y+.055f,z+.015f},
                          {x+.187f,y+.073f,z+.036f},{x+.244f,y+.009f,z+.170f},t);
        });
    }
    for (int i=0;i<11;++i) {
        const float t=i/10.f;
        const V3 p{.146f+.158f*t,.149f+.038f*t,.345f+.048f*t};
        g.beam(p,p+V3{.024f,.014f,.182f},.012f,.006f,steel(0x586871));
        for (int j=0;j<4;++j) {
            const V3 a=p+V3{.005f,.006f,.025f}*j;
            g.beam(a,a+V3{.017f,.003f,.014f},.003f,.003f,ceramic);
        }
    }
    // Recessed light guide follows the shoulder, with a polished black return.
    const auto trace=[](float x) {
        const float y=section(x,{{-.565f,.159f},{-.53f,.157f},{-.465f,.147f},{-.42f,.146f},{-.224f,.130f},
            {-.068f,.133f},{.073f,.145f},{.217f,.205f},{.317f,.255f},
            {.397f,.269f},{.48f,.247f},{.595f,.208f},{.718f,.203f},{.82f,.192f},{.867f,.164f}});
        const float z=section(x,{{-.565f,.793f},{-.47f,.720f},{-.42f,.695f},{-.187f,.614f},
            {.015f,.634f},{.218f,.706f},{.32f,.731f},{.456f,.764f},
            {.6f,.830f},{.795f,.880f},{.867f,.912f}});
        return V3{x,y,z};
    };
    const auto seam=[&](float t){return trace(lerp(-.565f,.867f,t));};
    conduit(g,gasket,.011f,seam,84,8);
    conduit(g,gold,.0053f,[&](float t){return seam(t)+.008f*across;},84,8);
    shell(g,ceramic,{
        {.209f,.197f,.006f,.692f,.699f},{.314f,.250f,.008f,.681f,.714f},
        {.389f,.261f,.008f,.694f,.727f},{.466f,.245f,.006f,.728f,.746f},
        {.562f,.204f,.003f,.788f,.795f}},5,12);
    for (int i=0;i<5;++i) {
        const float x=.340f+.014f*i;
        const V3 p{x,.264f+.003f*std::sin(.76f*i),.686f+.004f*i};
        g.beam(p,p+V3{.013f,0,.021f},.003f,.004f,i==4?copper:edge);
    }
    for (float x:{.231f,.461f,.724f})
        ferrule(g,trace(x)+V3{0,-.003f,-.029f},.008f);
}

void prow(Geo g,Mat paint) {
    shell(g,carbon,{
        {.662f,0,.038f,.857f,.914f},{.718f,0,.109f,.845f,.983f},
        {.759f,0,.148f,.824f,1.012f},{.819f,0,.156f,.809f,.977f},
        {.861f,0,.121f,.814f,.938f},{.880f,0,.068f,.838f,.889f}});
    shell(g,paint,{
        {.701f,0,.056f,.954f,.979f},{.776f,0,.145f,.931f,1.022f},
        {.821f,0,.151f,.918f,1.014f},{.86f,0,.113f,.906f,.971f},
        {.897f,0,.033f,.868f,.925f},{.914f,0,.011f,.853f,.883f},
        {.920f,0,.004f,.848f,.858f}},4,20,.14f);
    // The exterior mesh is hidden in cockpit view along with this cluster.
    Geo pod=g.local({.679f,0,1.022f},0,-.394f);
    shell(pod,ceramic,{
        {-.006f,0,.093f,-.038f,.033f},{.004f,0,.109f,-.047f,.038f},
        {.037f,0,.111f,-.048f,.036f},{.084f,0,.086f,-.046f,.017f}},3,16,.44f);
    shell(pod,glass(0x0a1720),{
        {-.010f,0,.088f,-.032f,.026f},{-.005f,0,.093f,-.035f,.030f}},1,16,.43f);
    for (int i=-6;i<=6;++i) {
        const float y=.011f*i;
        pod.box({-.0105f,y,.013f-.55f*y*y},{.0015f,.009f,.004f},i<0?honey:ceramic);
    }
    for (float side:{-1.f,1.f})
        g.tube({.721f,.085f*side,.972f},{.706f,.060f*side,1.023f},.011f,carbon,10);
    // Short smoked screen pitched directly into the fixed instrument binnacle.
    const auto screen=[](float u,float v) {
        const float y=2*v-1;
        return V3{lerp(.828f,.698f,u)-.031f*y*y,lerp(.142f,.125f,u)*y,
                  lerp(.994f,1.078f,u)+.015f*std::sin(Pi*u)-.034f*y*y};
    };
    skin(g,glass(0x112838,.31f),8,22,screen,true);
    skin(g,carbon,8,22,[&](float u,float v){return screen(u,v)-Up*.004f;});
    conduit(g,ceramic,.004f,[&](float t){return screen(1,t)-Up*.002f;},28,6,Up);
    for (float v:{0.f,1.f})
        conduit(g,ceramic,.004f,[&](float t){return screen(t,v)-Up*.002f;},10);
}

void eye(Geo g,Mat paint) {
    // A common optical surface keeps the paired emitters, baffle and brow
    // on the same rising arc at each side of the pointed nose.
    const auto lens=[](float t,float v,float depth) {
        const float d=t-.25f;
        const float z=.863f+.056f*d+.034f*d*d;
        const float height=.010f+.025f*std::sin(Pi*t)*(1.17f-.34f*t);
        return V3{.91f-.014f*d-.077f*d*d+depth-.004f*v*v,
                  .014f+.152f*t,z+height*v};
    };
    const auto band=[&](Mat m,float a,float b,float h,float from,float to,int steps) {
        skin(g,m,steps,2,[&](float u,float v) {
            return lens(lerp(from,to,u),lerp(a,b,v),h);
        });
    };
    band(glass(0x071218),-1.44f,1.44f,-.006f,0,1,24);
    for (float side:{-1.f,1.f}) {
        skin(g,side>0?paint:ceramic,24,4,[&](float t,float u){
            return lens(t,side*(1.44f+.27f*u),-.006f-.051f*u);
        },side<0);
        skin(g,ceramic,24,2,[&](float t,float u){
            return lens(t,side*(1.44f-.33f*u),-.006f+.006f*u);
        },side>0);
    }
    for (float t:{0.f,1.f}) {
        skin(g,carbon,8,2,[&](float u,float v){
            return lens(t,(2*u-1)*(1.44f+.27f*v),-.006f-.051f*v);
        },t==1);
    }
    band(gold,.80f,1.14f,.002f,.011f,.995f,24);
    band(honey,-1.12f,-.94f,.001f,.053f,.916f,20);
    // Deep vanes split the eye into three swept reflectors under the gold arc.
    constexpr float cuts[]={.066f,.351f,.621f,.868f};
    for (int i=0;i<3;++i) {
        const auto cell=[&](Mat m,float width,float height,float depth,float crown) {
            skin(g,m,4,3,[&](float u,float v){
                const float x=2*u-1,y=2*v-1;
                const float t=lerp(cuts[i],cuts[i+1],.5f+width*x*(1-.14f*y*y))+.029f*y;
                return lens(t,height*y-.035f,depth+crown*(1-x*x)*(1-y*y));
            });
        };
        cell(edge,.476f,.746f,-.003f,.002f);
        cell(glass(0x223b4a),.413f,.631f,0,.002f);
        cell(lit(0xffeacd,1.8f),.353f,.534f,.003f,.002f);
        cell(lit(0xfffbef,6.f),.270f,.301f,.006f,.003f);
    }
    shell(g,paint,{
        {.681f,.149f,.012f,.830f,.863f},{.788f,.150f,.028f,.805f,.864f},
        {.843f,.114f,.040f,.798f,.871f},{.886f,.070f,.034f,.808f,.840f},
        {.905f,.031f,.018f,.832f,.845f}},4,12);
    for (int i=0;i<4;++i) {
        const V3 p{.879f-.007f*i,.031f+.027f*i,.816f+.003f*i};
        g.beam(p,p+V3{-.01f,.017f,.026f},.005f,.005f,edge);
    }
    conduit(g,gold,.0046f,[&](float t) {
        return bezier(lens(.977f,.945f,.002f),{.869f,.168f,.938f},
                      {.872f,.173f,.925f},{.867f,.172f,.912f},t);
    },9,8,Up);
    // The louver is let into the long upper cheek, just behind the lamp.
    shell(g,carbon,{
        {.725f,.095f,.005f,.956f,.978f},{.767f,.085f,.018f,.971f,1.007f},
        {.805f,.075f,.020f,.985f,1.011f},{.836f,.063f,.014f,.959f,.994f},
        {.878f,.042f,.003f,.930f,.943f}},4,12);
    for (int i=0;i<3;++i) {
        const float x=.772f+.016f*i,y=.087f-.005f*i;
        const V3 p{x,y+.011f,1.015f+.003f*i};
        g.beam(p,p+V3{.013f,-.026f,.002f},.004f,.003f,i==0?copper:ceramic);
    }
}

void stern(Geo g,V3 plate) {
    shell(g,carbon,{
        {-1.057f,0,.085f,.753f,.807f},{-1.026f,0,.113f,.748f,.819f},
        {-.951f,0,.102f,.765f,.832f},{-.812f,0,.082f,.804f,.853f},
        {-.644f,0,.084f,.792f,.860f},{-.504f,0,.111f,.750f,.838f},
        {-.452f,0,.090f,.704f,.777f}},5,20);
    // Dorsal heat exchanger recessed between the two trailing blades.
    const auto crown=[](float x) {
        return section(x,{{-1.026f,.819f},{-.951f,.832f},{-.812f,.853f},
                          {-.644f,.860f},{-.504f,.838f}});
    };
    for (float side:{-1.f,1.f}) {
        for (int i=0;i<10;++i) {
            const float root=-.969f+.034f*i;
            const auto vane=[&](float u,float v) {
                const float x=root+.026f*u+.031f*v;
                const float width=section(x,{{-.969f,.091f},{-.837f,.062f},{-.606f,.052f}});
                return V3{x,side*width*v,crown(x)+.017f-.019f*u-.014f*v*v};
            };
            skin(g,ceramic,2,4,vane,side<0);
            skin(g,edge,1,4,[&](float u,float v) {
                return vane(0,v)-Up*(.005f*(1-u));
            },side<0);
            skin(g,gasket,1,4,[&](float u,float v) {
                return vane(0,v)-Up*lerp(.028f,.005f,u);
            },side<0);
        }
    }
    const auto spine=[&](float t) {
        const float x=lerp(-1.007f,-.592f,t);
        const float rise=smooth(0,.09f,t)*smooth(1,.91f,t);
        return V3{x,0,crown(x)+lerp(-.015f,.009f,rise)};
    };
    conduit(g,carbon,.009f,spine,24,8);
    conduit(g,copper,.003f,[&](float t){return spine(t)+Up*.008f;},24);
    const V3 hood=plate+V3{.011f,0,.065f};
    g.beam(hood+V3{.008f,0,0},{-1.046f,0,.761f},.108f,.014f,gasket);
    g.box(hood,{.023f,.082f,.009f},steel(0x536673));
    g.box(hood-V3{.007f,0,.005f},{.007f,.065f,.003f},lit(0xffedcd,2));
}

V3 stopArc(float u,float v,float depth) {
    const float d=u-.5f;
    return {-1.067f+.016f*d*d+depth,.009f+.106f*u,
            .786f+.035f*d+.015f*d*d+v*(.006f+.005f*std::sin(Pi*u))};
}

void tailBlade(Geo g,Mat paint,V3 plate) {
    // Hollow trailing edges expose the ribbed bridge in chase view.
    shell(g,paint,{
        {-1.092f,.131f,.005f,.825f,.837f},{-1.046f,.132f,.018f,.803f,.843f},
        {-.926f,.124f,.037f,.777f,.853f},{-.769f,.114f,.047f,.778f,.884f},
        {-.616f,.107f,.054f,.774f,.889f},{-.527f,.119f,.038f,.732f,.853f},
        {-.395f,.124f,.016f,.678f,.716f}},5,18,.18f);
    shell(g,ceramic,{
        {-1.041f,.114f,.009f,.773f,.789f},{-.948f,.115f,.031f,.744f,.797f},
        {-.789f,.126f,.029f,.748f,.816f},{-.652f,.114f,.029f,.749f,.810f},
        {-.512f,.095f,.018f,.697f,.779f},{-.396f,.089f,.021f,.629f,.683f}},4,12);
    const auto ribbon=[](float t) {
        const float x=lerp(-1.090f,-.565f,t);
        const float y=section(x,{{-1.09f,.135f},{-1.046f,.150f},{-.926f,.161f},
            {-.769f,.161f},{-.616f,.160f},{-.565f,.159f}});
        const float z=section(x,{{-1.09f,.832f},{-.961f,.813f},{-.756f,.827f},
            {-.622f,.821f},{-.565f,.793f}});
        return V3{x,y,z};
    };
    conduit(g,gasket,.010f,ribbon,34,8);
    conduit(g,gold,.0055f,[&](float t){return ribbon(t)+.007f*across;},34,8);
    g.ellipsoid(ribbon(0)+.007f*across,{.006f,.006f,.006f},gold,10,5);
    conduit(g,gold,.0045f,[&](float t){
        return bezier(ribbon(0)+.007f*across,{-1.096f,.110f,.836f},
                      {-1.073f,.055f,.810f},{-1.064f,.002f,.805f},t);
    },12,8,Up);
    // Black ceramic channel backs the continuous light across the stern.
    conduit(g,ceramic,.009f,[](float t){
        return bezier({-1.085f,.137f,.831f},{-1.087f,.110f,.835f},
                      {-1.065f,.055f,.809f},{-1.056f,0,.804f},t);
    },15,8,Up);
    g.tube({-1.064f,0,.805f},{-1.064f,.003f,.805f},.0045f,gold,8,false);
    shell(g,ceramic,{
        {-1.065f,.118f,.007f,.811f,.823f},{-.986f,.101f,.012f,.801f,.831f},
        {-.837f,.072f,.016f,.815f,.863f},{-.673f,.061f,.011f,.822f,.864f},
        {-.544f,.072f,.005f,.802f,.837f}},4,12);
    conduit(g,copper,.002f,[](float t) {
        return bezier({-1.045f,.107f,.821f},{-.92f,.076f,.875f},
                      {-.702f,.042f,.872f},{-.566f,.068f,.842f},t);
    },22);
    // Side outlets follow the lower casting and tuck under the painted blade.
    const auto outlet=[](float u,float v,float depth) {
        const float x=lerp(-.959f,-.674f,u)-.024f*v;
        const float y=section(x,{{-.983f,.137f},{-.948f,.146f},{-.789f,.155f},{-.652f,.143f}});
        const float arch=std::sin(Pi*u);
        return V3{x,y+depth,.792f+.011f*arch-(.025f+.019f*arch)*v};
    };
    skin(g,gasket,12,1,[&](float u,float v){return outlet(u,v,.003f);});
    for (float end:{0.f,1.f}) {
        skin(g,end ? edge : ceramic,12,1,[&](float u,float t) {
            return outlet(u,end,lerp(-.017f,.003f,t));
        },end!=0);
        skin(g,ceramic,1,1,[&](float t,float v) {
            return outlet(end,v,lerp(-.017f,.003f,t));
        },end!=0);
    }
    for (int i=0;i<6;++i) {
        const float a=.045f+.155f*i;
        skin(g,ceramic,1,1,[&](float u,float v){return outlet(a+.081f*u,v,.011f-.010f*u);});
        skin(g,copper,1,1,[&](float u,float v){return outlet(a-.016f*(1-u),v,.001f+.010f*u);});
        for (float end:{0.f,1.f}) {
            const V3 heel=outlet(a-.016f,end,.001f),tip=outlet(a,end,.011f);
            const V3 toe=outlet(a+.081f,end,.001f);
            if (end) g.tri(heel,tip,toe,ceramic);
            else g.tri(toe,tip,heel,ceramic);
        }
    }
    skin(g,glass(0x4a0e16),20,4,[](float u,float v){
        return stopArc(u,3.0f*v-1.5f,.002f);
    },true);
    for (float side:{-1.f,1.f})
        skin(g,ceramic,20,1,[&](float u,float v){
            return stopArc(u,side*1.5f,.002f+.034f*v);
        },side>0);
    for (float u:{0.f,1.f})
        skin(g,gasket,4,1,[&](float v,float t){
            return stopArc(u,3.f*v-1.5f,.002f+.034f*t);
        },u==0);
    // Pick up the two stand-offs on the common registration bracket.
    const V3 lower=plate+V3{.025f,.052f,0},upper{-1.025f,.067f,.772f};
    g.beam(lower,upper,.017f,.018f,ceramic);
    g.beam(lower+Up*.019f,upper+across*.024f,.008f,.008f,edge);
    g.tube(lower-.009f*across,lower+.010f*across,.013f,carbon,10);
    ferrule(g,lower+.01f*across,.008f);
}

// The fixed race sector rides outboard of the rotating disc. Its whole inner
// edge, including the pad retainers, stays outside the clear bore.
V3 racePoint(bool front,float radius,float angle,float offset) {
    const V2 d=dir(angle);
    return {(front?-1.f:1.f)*radius*d.x,offset,radius*d.y};
}

void race(Geo g,bool front,float radius) {
    const float first=front?.177f:-.70f,last=front?1.303f:.70f;
    const float face=front?.080f:.091f;
    const auto ring=[&](float t,float r,float depth) {
        return racePoint(front,radius*.62f+r,lerp(first,last,t),face+depth);
    };
    const auto band=[&](V2 a,V2 b,Mat m){
        skin(g,m,14,1,[&](float t,float v){
            const V2 p=lerp(a,b,v);
            return ring(t,p.x,p.y);
        },front);
    };
    band({-.032f,.015f},{-.024f,.020f},edge);
    band({-.024f,.020f},{.009f,.020f},ceramic);
    band({.009f,.020f},{.015f,.014f},brass);
    band({.015f,.014f},{.015f,-.003f},carbon);
    band({.015f,-.003f},{-.032f,-.003f},gasket);
    band({-.032f,-.003f},{-.032f,.015f},carbon);
    for (float t:{0.f,1.f}) {
        const auto close=[&](V2 a,V2 b,V2 c,V2 d) {
            const auto p=[&](V2 v){return ring(t,v.x,v.y);};
            if ((t==1)==front) g.quad(p(a),p(b),p(c),p(d),ceramic);
            else g.quad(p(d),p(c),p(b),p(a),ceramic);
        };
        close({-.032f,.015f},{-.024f,.020f},{.009f,.020f},{.015f,.014f});
        close({-.032f,.015f},{.015f,.014f},{.015f,-.003f},{-.032f,-.003f});
    }
    for (float t:{.083f,.50f,.917f}) {
        const V3 p=ring(t,-.011f,.021f);
        g.tube(p-.002f*across,p+.004f*across,.009f,brass,8);
        g.tube(p+.004f*across,p+.005f*across,.005f,gasket,6);
    }
}

void guard(Geo g,const Spec& s) {
    const auto panel=[&](float u,float t,float depth) {
        const float angle=lerp(-.804f+.208f*t*t,.624f-.176f*t*t,u);
        const float v=t*(1.19f-.40f*u);
        const float r=s.frontRadius-.060f+(.076f+depth)*std::cos(v);
        return V3{r*std::sin(angle),(.076f+depth)*std::sin(v),r*std::cos(angle)};
    };
    skin(g,carbon,12,2,[&](float u,float t){return panel(u,.4f*t,.005f);});
    skin(g,lacquer(s.color),12,3,[&](float u,float t){return panel(u,.4f+.6f*t,.005f);});
    skin(g,gasket,12,5,[&](float u,float t){return panel(u,t,0);},true);
    skin(g,copper,12,1,[&](float u,float t){return panel(u,1,.005f*(1-t));});
    for (float end:{0.f,1.f})
        skin(g,carbon,5,1,[&](float t,float v){return panel(end,t,.005f*v);},end==0);
    for (float t:{.22f,.439f})
        g.beam(panel(t,1,.002f),racePoint(true,s.frontRadius*.62f,.95f,.106f),.016f,.026f,ceramic);
}

Mesh carriers(const Spec& s,bool front) {
    Mesh half,result;
    race({half},front,front?s.frontRadius:s.rearRadius);
    if (front) guard({half},s);
    mirrorBody({result},half);
    Geo g{result};
    const float rotor=.62f*(front?s.frontRadius:s.rearRadius);
    const float face=front?.080f:.091f;
    // The wheel carries the disc on opposite faces at the two ends.
    for (float side:{-1.f,1.f}) {
        const bool disc=(side<0)==front;
        const V3 out=side*across;
        const float shoe=face-(disc?.019f:.045f);
        for (float angle:{front?.446f:-.364f,front?1.033f:.364f}) {
            const V3 p=racePoint(front,rotor-.016f,angle,side*shoe);
            g.tube(p,p+out*(face-shoe+.009f),.011f,ceramic,10);
            g.tube(p,p+.005f*out,.013f,brass,8,false);
        }
    }
    return result;
}

void forkLeg(Geo g,const Frame& wheel,const Frame& stem,float radius,float side) {
    const V3 lower=wheel.point(racePoint(true,.62f*radius,.931f,side*.111f));
    const V3 top=stem.point({0,.096f*side,-.092f});
    // Shorten the slider as the wheel rises. The rocker then picks up the
    // difference between the wheel's yaw axis and the raked clamp axis.
    const float travel=wheel.origin.z-radius;
    const V3 knee=wheel.point({-.060f,side*.110f,.337f-.39f*travel});
    const V3 axis=unit(knee-lower);
    const V3 seal=lower+.078f*axis;
    g.tube(lower-.016f*side*wheel.y,lower+.027f*side*wheel.y,.026f,ceramic,12);
    g.tube(lower+.026f*side*wheel.y,lower+.031f*side*wheel.y,.017f,brass,10);
    g.tube(lower+.030f*side*wheel.y,lower+.033f*side*wheel.y,.010f,carbon,6);
    g.cone(lower,lower+.074f*axis,.026f,.023f,carbon,10);
    g.tube(seal-.008f*axis,seal+.012f*axis,.028f,gasket,12);
    g.tube(seal,knee,.021f,edge,12,false);
    g.beam(lower+.018f*wheel.y*side,seal+.021f*wheel.y*side,.021f,.019f,ceramic);
    g.tube(knee-.023f*side*wheel.y,knee+.023f*side*wheel.y,.029f,ceramic,12);
    g.cone(knee+.022f*side*wheel.y,knee+.027f*side*wheel.y,.022f,.018f,edge,10);
    g.tube(knee+.026f*side*wheel.y,knee+.029f*side*wheel.y,.011f,gasket,6);
    const V3 elbow{.607f-.035f*side*wheel.x.y,.103f*side,.782f};
    const V3 rod=unit(top-elbow);
    const V3 link=unit(knee-elbow);
    const V3 collar=elbow+.059f*link;
    g.tube(elbow,collar,.024f,ceramic,10,false);
    g.tube(collar-.008f*link,collar+.003f*link,.025f,brass,10);
    g.tube(collar,knee,.017f,edge,10,false);
    g.tube(elbow-.026f*across,elbow+.026f*across,.028f,carbon,12);
    g.tube(elbow+.025f*side*across,elbow+.029f*side*across,.014f,brass,10);
    g.tube(elbow,top,.023f,ceramic,12,false);
    g.tube(elbow+.026f*rod,elbow+.036f*rod,.027f,copper,10);
    g.tube(seal+.01f*axis,seal+.021f*axis,.027f,brass,12);
    g.tube(top-.029f*rod,top+.014f*rod,.03f,carbon,12);
}

void swingarm(Geo g,const Frame& wheel,float radius,float side) {
    const V3 base{pivot.x,side*pivot.y,pivot.z};
    const V3 out=side*across;
    for (float branch:{-1.f,1.f}) {
        const V3 pin=wheel.point(racePoint(false,.62f*radius,.444f*branch,side*.129f));
        const V3 end=base+.021f*branch*Up;
        g.cone(pin,end,.022f,.035f,ceramic,10);
        g.beam(pin+.018f*out,end+.027f*out,.008f,.017f,branch>0?carbon:copper);
        g.tube(pin-.023f*out,pin+.030f*out,.026f,carbon,12);
        g.cone(pin+.029f*out,pin+.035f*out,.019f,.015f,brass,10);
        g.tube(pin+.034f*out,pin+.036f*out,.01f,gasket,6);
        if (branch>0) {
            const V3 lug=lerp(pin,end,.60f),anchor{-.389f,.093f*side,.669f};
            const V3 shaft=unit(anchor-lug),lip=anchor-.124f*shaft;
            g.tube(lug,lip,.012f,edge,10,false);
            g.tube(lip,anchor,.026f,carbon,10);
            g.tube(lip-.003f*shaft,lip+.017f*shaft,.028f,copper,10);
            g.tube(lug-.022f*out,lug+.024f*out,.02f,ceramic,10);
        }
    }
}

} // namespace

void marlin(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    chassis(g,paint);
    prow(g,paint);
    stern(g,s.plate);
    Mesh half;
    structure({half},paint);
    fairing({half},paint);
    eye({half},paint);
    tailBlade({half},paint,s.plate);
    mirrorBody(g,half);
}

void marlinLamps(Geo g,Mat brake,bool) {
    for (float side:{-1.f,1.f}) {
        skin(g,brake,16,1,[&](float u,float v) {
            V3 p=stopArc(u,2*v-1,0);
            p.y*=side;
            return p;
        },side>0);
    }
}

void marlinSuspension(Geo g,const Vehicle& v) {
    const Spec& s=spec(v.model);
    Vehicle local{.model=v.model,.wheels=v.wheels};
    local.wheels[0].spin=local.wheels[2].spin=0;
    const Frame front=wheelFrame(local,0),rear=wheelFrame(local,2);
    static const Mesh forks=carriers(s,true),arm=carriers(s,false);
    g.mesh.append(forks,g.frame.compose(front));
    g.mesh.append(arm,g.frame.compose(rear));
    // Same raked steering axis and clamp sockets as the electric clip-ons.
    const Frame stem=pose({.525f,0,.975f},0,.344f).compose(pose({},v.wheels[0].steer));
    for (float side:{-1.f,1.f}) {
        forkLeg(g,front,stem,s.frontRadius,side);
        swingarm(g,rear,s.rearRadius,side);
    }
}

} // namespace night

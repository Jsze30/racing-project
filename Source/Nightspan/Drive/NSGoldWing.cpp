#include "NSCoachwork.h"

namespace night {
namespace {
constexpr Mat chrome=steel(0xe1e3e4,.13f);
constexpr Mat alloy=steel(0xa7adb1,.28f);
constexpr Mat casting=steel(0x525861,.38f);
constexpr Mat graphite=steel(0x282c32,.30f);
constexpr Mat black{0x111419,.42f,.18f};
constexpr Mat recess{0x06080b,.65f};
constexpr Mat vinyl{0x222329,.57f,.04f};
constexpr Mat welting{0x484348,.51f};
constexpr Mat garnet{0x670717,.17f,.29f};
constexpr Mat ruby=lit(0xfe1a0b,2.2f);
constexpr V3 forward{1,0,0},across{0,1,0};

template<class F>
void line(Geo g,Mat m,float r,int n,F p) {
    // Share a ring at each bend so even the polished rails are seamless.
    V3 normal=Up;
    for(int i=0;i<=n;++i) {
        const float t=float(i)/n;
        const V3 center=p(t);
        const V3 axis=unit(p(sat(t+.5f/n))-p(sat(t-.5f/n)));
        const V3 binormal=unit(cross(axis,normal),across);
        normal=cross(binormal,axis);
        for(int j=0;j<6;++j) {
            const V2 d=dir(Tau*j/6);
            const V3 radial=d.x*normal+d.y*binormal;
            const auto index=g.vertex(center+r*radial,radial,{t,j/6.f},m);
            if(i>0) {
                const auto next=j==5 ? index-5 : index+1;
                g.face(index-6,next-6,index);
                g.face(index,next-6,next);
            }
        }
    }
}

// Rounded section through the body. Each station gives X, keel, crown,
// half breadth and an optional offset from the centreline.
V3 loftPoint(std::initializer_list<std::array<float,5>> stations,float power,float u,float v) {
    const auto first=stations.begin(),last=stations.end()-1;
    const int count=int(last-first);
    const int i=std::min(count-1,int(u*count));
    const auto a=first+i,b=a+1;
    const float t=u*count-i;
    const auto value=[&](int k) {
        const float d=(*b)[k]-(*a)[k];
        const auto slope=[&](float e){return d*e<=0 ? 0.f : 2*d*e/(d+e);};
        const float l=a==first ? d : slope((*a)[k]-a[-1][k]);
        const float r=b==last ? d : slope(b[1][k]-(*b)[k]);
        return (*a)[k]+d*t*t*(3-2*t)+t*(1-t)*lerp(l,-r,t);
    };
    const auto round=[&](float f){return std::copysign(std::pow(std::abs(f),power),f);};
    V2 d=dir(Tau*(v==1.f ? 0.f : v));
    return V3{value(0),value(4)+value(3)*round(d.x),lerp(value(1),value(2),.5f+.5f*round(d.y))};
}

void loft(Geo g,Mat m,std::initializer_list<std::array<float,5>> stations,
          float power=.65f,int slices=20) {
    const int count=int(stations.size())-1;
    const auto surface=[&](float u,float v){return loftPoint(stations,power,u,v);};
    skin(g,m,count*3,slices,surface,true);
    for(float end:{0.f,1.f}) {
        const V3 center=(surface(end,0)+surface(end,.5f))*.5f;
        for(int i=0;i<slices;++i) {
            V3 a=surface(end,float(i)/slices),b=surface(end,float(i+1)/slices);
            if(end==0) std::swap(a,b);
            g.tri(center,a,b,m);
        }
    }
}

void spine(Geo g,Mat paint) {
    loft(g,graphite,{{-1.295f,.75f,.80f,.105f},{-1.18f,.675f,.866f,.197f},
        {-.96f,.73f,.867f,.211f},{-.72f,.712f,.815f,.213f},{-.592f,.623f,.797f,.179f},
        {-.436f,.43f,.73f,.149f},{-.28f,.32f,.691f,.164f},{.01f,.31f,.74f,.154f},
        {.346f,.414f,.85f,.184f},{.486f,.596f,.948f,.129f},{.526f,.78f,.977f,.084f}});
    loft(g,paint,{{-.161f,.657f,.717f,.082f},{-.023f,.557f,.77f,.151f},
        {.16f,.515f,.877f,.212f},{.347f,.623f,.923f,.23f},{.47f,.739f,.94f,.203f},
        {.566f,.812f,.916f,.136f}});
    loft(g,black,{{-.04f,.733f,.775f,.036f},{.15f,.835f,.899f,.092f},
        {.34f,.88f,.946f,.104f},{.465f,.913f,.952f,.083f}},.6f,16);
    // The two cushions have separate rolled edges at the lumbar step.
    loft(g,vinyl,{{-.539f,.751f,.846f,.135f},{-.476f,.687f,.846f,.206f},
        {-.393f,.651f,.785f,.218f},{-.305f,.645f,.751f,.2f},{-.238f,.648f,.745f,.185f},
        {-.142f,.648f,.756f,.161f},{-.043f,.669f,.781f,.121f},{.018f,.701f,.775f,.069f}},.64f,28);
    loft(g,vinyl,{{-.966f,.837f,.938f,.174f},{-.84f,.786f,.91f,.226f},
        {-.695f,.757f,.894f,.236f},{-.573f,.756f,.902f,.23f},{-.505f,.797f,.891f,.199f},
        {-.477f,.827f,.865f,.161f}},.58f,28);
    loft(g,black,{{-1.118f,.897f,1.19f,.179f},{-1.024f,.887f,1.205f,.27f},
        {-.91f,.877f,1.104f,.246f},{-.882f,.92f,1.025f,.182f}});
    // Cant the back pad and the wings forward around the pillion.
    Geo pad=g.local({-.957f,0,1.061f},0,.228f);
    loft(pad,vinyl,{{-.063f,-.132f,.125f,.211f},{-.018f,-.16f,.153f,.255f},
        {.04f,-.149f,.134f,.224f},{.073f,-.097f,.081f,.169f}},.65f,28);
    g.tube({.516f,0,.912f},{.510f,0,1.019f},.047f,casting,16);
    loft(g,casting,{{-.37f,.233f,.54f,.11f},{-.19f,.162f,.586f,.173f},
        {.145f,.136f,.542f,.191f},{.39f,.166f,.474f,.171f},{.452f,.21f,.387f,.103f}});
    loft(g,graphite,{{-.37f,.196f,.251f,.125f},{-.097f,.13f,.207f,.193f},
        {.276f,.13f,.213f,.223f},{.453f,.19f,.281f,.154f}},.44f,16);
}

void trim(Geo g,Mat paint) {
    line(g,welting,.003f,12,[](float t){return bezier({-.922f,.179f,.958f},
        {-.863f,.216f,1.032f},{-.928f,.198f,1.166f},{-.955f,.121f,1.192f},t);});
    line(g,welting,.003f,14,[](float t){return bezier({-.46f,.175f,.825f},{-.313f,.197f,.673f},
        {-.139f,.145f,.741f},{-.029f,.116f,.749f},t);});
    line(g,welting,.003f,10,[](float t){return bezier({-.917f,.174f,.905f},{-.776f,.222f,.856f},
        {-.583f,.211f,.896f},{-.506f,.172f,.864f},t);});
    loft(g,vinyl,{{-1.019f,.904f,1.071f,.051f,.241f},{-.904f,.904f,1.045f,.062f,.257f},
        {-.803f,.946f,1.024f,.049f,.279f},{-.747f,.959f,1.f,.031f,.286f}});
    line(g,alloy,.015f,10,[](float t){return bezier({-.884f,.217f,.818f},{-.758f,.305f,.897f},
        {-.493f,.287f,.834f},{-.416f,.148f,.697f},t);});
    line(g,black,.017f,6,[](float t){return bezier({-.759f,.263f,.847f},{-.68f,.271f,.846f},
        {-.579f,.254f,.819f},{-.536f,.235f,.797f},t);});
    loft(g,paint,{{-.825f,.731f,.816f,.052f,.177f},{-.501f,.548f,.76f,.114f,.148f},
        {-.327f,.484f,.67f,.107f,.127f},{-.08f,.511f,.657f,.092f,.112f},
        {.124f,.564f,.64f,.064f,.132f}},.57f,16);
    line(g,alloy,.011f,9,[](float t){return bezier({-.494f,.231f,.568f},{-.261f,.263f,.51f},
        {.095f,.225f,.504f},{.286f,.228f,.72f},t);});
    // Cast passenger footboard bracket, fluted tread, rider peg and crash hoop.
    g.beam({-.386f,.18f,.596f},{-.372f,.277f,.399f},.052f,.047f,alloy);
    g.beam({-.572f,.207f,.556f},{-.392f,.268f,.394f},.036f,.037f,casting);
    for(int i=0;i<2;++i) {
        Geo foot=g.local(i ? V3{-.394f,.311f,.394f} : V3{-.077f,.323f,.266f});
        float w=i ? .103f : .046f;
        foot.box({},{w*2,.114f,.021f},alloy);
        for(int j=-2;j<=2;++j)
            foot.box({j*w*.382f,0,.015f},{.316f*w,.106f,.013f},rubber());
        foot.tube({0,-.17f,.016f},{0,-.043f,0},.021f,casting,10);
    }
    line(g,chrome,.014f,10,[](float t){return bezier({.373f,.287f,.388f},{.403f,.463f,.357f},
        {.305f,.407f,.218f},{.122f,.275f,.196f},t);});
}

void engine(Geo g) {
    // Three runners leave each head, then merge inside the long heat shield.
    for(int i=0;i<3;++i) {
        const float x=.032f+i*.118f;
        g.tube({x,.141f,.36f},{x,.297f,.36f},.077f,graphite,14);
        for(int j=0;j<4;++j) {
            const float y=.203f+j*.019f;
            g.tube({x,y,.36f},{x,y+.007f,.36f},.081f,casting,14,false);
        }
        line(g,steel(0xa79b89,.24f),.022f,9,[=](float t) {
            return bezier({x,.302f,.305f},{x+.016f,.307f,.168f+i*.018f},
                {x-.08f,.252f+i*.028f,.168f+i*.019f},{-.187f,.235f+i*.032f,.214f},t);
        });
        g.tube({x,.273f,.319f},{x,.299f,.283f},.031f,alloy,10);
    }
    for(int i=0;i<2;++i) {
        const float y=i ? .319f : .289f;
        loft(g,i ? chrome : graphite,{{-.065f,.347f,.392f,.014f,y},
            {-.027f,.294f,.444f,.046f,y},{.081f,.28f,.46f,.048f,y},
            {.277f,.283f,.46f,.049f,y},{.35f,.316f,.437f,.039f,y},{.374f,.352f,.401f,.012f,y}},.58f,16);
    }
    loft(g,graphite,{{-.021f,.352f,.398f,.003f,.363f},{.042f,.325f,.424f,.012f,.362f},
        {.248f,.327f,.427f,.012f,.362f},{.324f,.356f,.403f,.007f,.36f}},.48f,12);
    for(int i=0;i<3;++i) {
        const float z=.348f+.026f*i;
        g.beam({.009f,.374f,z},{.297f,.374f,z+.003f},.006f,.005f,alloy);
    }
    for(float x:{.032f,.149f,.266f}) for(float z:{.31f,.435f}) {
        g.tube({x,.34f,z},{x,.366f,z},.009f,casting,10);
        g.tube({x,.364f,z},{x,.369f,z},.006f,chrome,6);
    }
    const V3 axle{-.164f,0,.38f};
    g.cone(axle+.134f*across,axle+.227f*across,.137f,.116f,graphite,24);
    g.cone(axle+.225f*across,axle+.242f*across,.105f,.095f,alloy,24);
    g.tube(axle+.239f*across,axle+.249f*across,.082f,casting,24);
    g.torus(axle+.25f*across,across,.068f,.003f,chrome,24,5);
    for(int i=0;i<8;++i) {
        V2 d=dir(i*Tau/8)*.097f;
        V3 p=axle+V3{d.x,.231f,d.y};
        g.tube(p,p+.012f*across,.006f,chrome,6);
    }
}

void silencer(Geo g) {
    loft(g,graphite,{{-1.173f,.267f,.419f,.074f,.322f},{-1.058f,.233f,.439f,.088f,.31f},
        {-.747f,.184f,.386f,.084f,.298f},{-.374f,.15f,.299f,.069f,.292f},
        {-.113f,.168f,.256f,.056f,.262f}},.71f,16);
    const std::initializer_list<std::array<float,5>> shield{
        {-1.174f,.28f,.4f,.063f,.322f},{-1.124f,.246f,.429f,.089f,.319f},
        {-.773f,.189f,.397f,.096f,.302f},{-.379f,.161f,.318f,.079f,.3f},
        {-.153f,.186f,.267f,.044f,.292f},{-.106f,.209f,.246f,.028f,.285f}};
    loft(g,chrome,shield,.64f);
    // Join the circular outlet to the rounded corners of the heat shield.
    const V3 end{-1.192f,.322f,.34f};
    skin(g,casting,20,1,[&](float t,float v){
        const V2 d=dir(Tau*(t==1 ? 0.f : t));
        return lerp(loftPoint(shield,.64f,0,t),end+V3{.006f,.048f*d.x,.048f*d.y},v);
    },true);
    for(float side:{-1.f,1.f}) {
        const V3 bolt=end+V3{.018f,.048f*side,.037f};
        g.tube(bolt,bolt-.008f*forward,.005f,alloy,6);
    }
    g.tube(end,end+.03f*forward,.049f,alloy,24,false);
    g.torus(end,forward,.046f,.003f,chrome,24,6);
    g.tube(end+.012f*forward,end+.018f*forward,.045f,recess,24);
    g.tube(end,end+.014f*forward,.043f,graphite,24,false);
    line(g,casting,.004f,8,[](float t){return bezier({-1.094f,.407f,.348f},{-.865f,.399f,.326f},
        {-.526f,.396f,.257f},{-.346f,.373f,.246f},t);});
}

void luggage(Geo g,Mat paint) {
    loft(g,black,{{-1.368f,.867f,.978f,.18f},{-1.267f,.814f,1.01f,.302f},
        {-1.081f,.823f,1.053f,.315f},{-.92f,.851f,.964f,.224f}},.5f,24);
    loft(g,paint,{{-1.394f,.936f,1.058f,.173f},{-1.333f,.878f,1.099f,.293f},
        {-1.183f,.869f,1.125f,.337f},{-1.059f,.874f,1.115f,.313f},{-.974f,.91f,1.047f,.26f}},.46f,28);
    loft(g,black,{{-1.431f,1.029f,1.063f,.168f},{-1.355f,1.011f,1.103f,.288f},
        {-1.192f,1.007f,1.147f,.34f},{-1.039f,1.016f,1.132f,.318f},{-.968f,1.05f,1.099f,.242f}},.49f,24);
    loft(g,paint,{{-1.445f,1.047f,1.078f,.165f},{-1.403f,1.039f,1.125f,.256f},
        {-1.316f,1.035f,1.157f,.318f},{-1.162f,1.026f,1.18f,.344f},
        {-1.045f,1.031f,1.169f,.326f},{-.971f,1.049f,1.114f,.266f}},.49f,28);
    g.box({-1.322f,0,.812f},{.141f,.199f,.053f},graphite);
    g.box({-1.394f,0,.812f},{.008f,.176f,.015f},chrome);
    g.box({-1.397f,0,.978f},{.017f,.197f,.076f},black);
    g.box({-1.409f,0,.995f},{.011f,.123f,.012f},chrome);
    g.tube({-1.403f,0,.966f},{-1.413f,0,.966f},.013f,alloy,12);
    g.box({-1.414f,0,.966f},{.004f,.014f,.003f},graphite);
    // Tail extension and backing for the registration.
    loft(g,rubber(),{{-1.383f,.371f,.592f,.073f},{-1.35f,.358f,.755f,.113f},
        {-1.277f,.487f,.827f,.129f},{-1.224f,.627f,.805f,.124f},
        {-1.141f,.717f,.77f,.109f}},.55f,16);
    g.box({-1.366f,0,.636f},{.028f,.24f,.124f},black);
    g.box({-1.387f,0,.716f},{.053f,.114f,.031f},graphite);
    g.box({-1.395f,0,.699f},{.024f,.079f,.006f},lit(0xfff6de,1.6f));
    g.box({-1.384f,0,.504f},{.012f,.136f,.032f},garnet);
}

V3 tail(float t,float h) {
    return { -1.417f+.055f*t*t+.142f*t*t*t*t,.088f+.249f*(1.4f*t-.4f*t*t),
        .974f+.052f*t*t-.01f*t+h*(1-.54f*t*t)};
}

void pannier(Geo g,Mat paint) {
    loft(g,black,{{-1.304f,.628f,.735f,.049f,.237f},{-1.205f,.488f,.789f,.112f,.255f},
        {-.993f,.441f,.793f,.143f,.262f},{-.753f,.404f,.756f,.152f,.263f},
        {-.596f,.397f,.693f,.141f,.268f},{-.514f,.454f,.627f,.083f,.254f}},.53f);
    const std::initializer_list<std::array<float,5>> bag{
        {-1.325f,.646f,.732f,.032f,.251f},{-1.26f,.546f,.772f,.092f,.279f},
        {-1.086f,.485f,.754f,.134f,.289f},{-.846f,.435f,.714f,.145f,.289f},
        {-.654f,.406f,.65f,.149f,.278f},{-.524f,.417f,.591f,.117f,.272f},
        {-.491f,.464f,.542f,.069f,.244f}};
    loft(g,paint,bag,.54f,24);
    loft(g,paint,{{-1.316f,.714f,.76f,.048f,.237f},{-1.226f,.712f,.823f,.117f,.269f},
        {-.992f,.69f,.842f,.157f,.263f},{-.776f,.648f,.806f,.171f,.253f},
        {-.593f,.593f,.739f,.145f,.264f},{-.506f,.532f,.648f,.105f,.242f}},.51f,24);
    // Follow the shell's own vertex rows so the seal and lower moulding stay seated.
    const auto trimPoint=[&](float t,float v){
        const float inset=.012f*(1-smooth(0,.09f,std::min(t,1-t)));
        return loftPoint(bag,.54f,(1+4*t)/6,v)-inset*across;
    };
    line(g,graphite,.005f,12,[&](float t){return trimPoint(t,2.f/24);});
    line(g,chrome,.006f,12,[&](float t){return trimPoint(t,22.f/24);});
    g.beam({-.912f,.429f,.749f},{-.755f,.426f,.706f},.012f,.024f,black);
    g.beam({-.892f,.436f,.754f},{-.768f,.432f,.72f},.005f,.007f,alloy);
    line(g,chrome,.012f,7,[](float t){return bezier({-.561f,.202f,.398f},{-.507f,.397f,.38f},
        {-.473f,.422f,.517f},{-.478f,.21f,.599f},t);});
    // Deep rear combination housings with a ribbed reflector below the guide.
    const auto lens=[](float t,float v){
        return V3{-1.354f+.092f*t*t*t,.124f+.236f*t,
                  .722f+.029f*t-.077f*t*t+v*(1-.64f*t*t)};
    };
    const auto bedding=[](float t){return V3{.074f+.062f*t*t,-.047f*t,0};};
    for(float h:{-.056f,.049f}) {
        skin(g,graphite,14,2,[&](float t,float v){
            return lens(t,h)+bedding(t)*v+Up*(h*v*.24f);
        },h>0);
    }
    for(float t:{0.f,1.f}) {
        const V3 a=lens(t,-.056f),b=lens(t,.049f),d=bedding(t);
        if(t==0) g.quad(a,a+d,b+d,b,graphite);
        else g.quad(b,b+d,a+d,a,graphite);
    }
    const auto insert=[&](Mat m,float lo,float hi,float depth) {
        skin(g,m,14,2,[&](float t,float v){
            return lens(t,lerp(lo,hi,v))-forward*depth;
        },true);
    };
    insert(black,-.056f,.049f,0);
    insert(chrome,-.046f,.043f,.002f);
    insert(garnet,-.038f,.038f,.004f);
    insert(ruby,.017f,.026f,.006f);
    insert(ruby,-.027f,-.02f,.006f);
    for(int i=0;i<10;++i) {
        float t=.054f+i*.09f;
        g.beam(lens(t,-.012f)-.006f*forward,lens(t,.008f)-.006f*forward,.004f,.007f,steel(0xc93222,.22f));
    }
    // Jewel faces sweep out of the trunk and turn onto its shoulders.
    const auto band=[&](Mat m,float lo,float hi,float depth) {
        skin(g,m,16,2,[&](float t,float v){
            return tail(t,lerp(lo,hi,v))+depth*V3{-.999f+t,t,0};
        },true);
    };
    for(float h:{-.054f,.055f}) {
        skin(g,graphite,16,1,[&](float t,float v){
            return tail(t,h)+v*V3{.074f*(1-t),-.056f*t,h<0 ? -.018f : .02f};
        },h>0);
    }
    for(float t:{0.f,1.f}) {
        const V3 a=tail(t,-.054f),b=tail(t,.055f),d{.064f*(1-t),-.071f*t,0};
        if(t==0) g.quad(a,a+d,b+d,b,graphite);
        else g.quad(b,b+d,a+d,a,graphite);
    }
    band(black,-.054f,.055f,0);
    band(chrome,-.046f,.047f,.002f);
    band(garnet,-.041f,.041f,.004f);
    band(ruby,.021f,.029f,.006f);
    band(ruby,-.033f,-.025f,.006f);
    // A rolled lower rim wraps the lamp all the way onto the trunk shoulder.
    skin(g,alloy,16,2,[](float t,float v){
        const float depth=.002f+.007f*std::sin(Pi*v);
        return tail(t,lerp(-.054f,-.041f,v))+depth*V3{t-1,t,0};
    },true);
}

// At the centre the two light guides turn down into the beak. Outboard
// they wrap around the intake shoulders almost to the mirrors.
V3 optic(float t,float h) {
    // The lower reflector drops below the five lenses, then folds up to the mirror.
    const float floor=section(t,{{0,.808f},{.13f,.789f},{.43f,.797f},{.54f,.812f},{1,.976f}});
    const float crown=section(t,{{0,.866f},{.12f,.906f},{.53f,.946f},{1,1.004f}});
    return {.995f-.112f*t*t-.178f*t*t*t-.18f*h,
            .017f+.324f*(1.23f*t-.23f*t*t),
            lerp(floor,crown,.5f+h/.108f)};
}

void fairing(Geo g,Mat paint) {
    const auto chin=[](float t){return bezier({.951f,0,.767f},{.942f,.154f,.775f},
        {.795f,.32f,.803f},{.623f,.345f,.888f},t);};
    const auto shoulder=[](float t){return bezier({.844f,0,.989f},{.858f,.143f,1.019f},
        {.754f,.307f,1.046f},{.573f,.33f,1.005f},t);};
    const auto crown=[](float t){return bezier({.735f,0,1.092f},{.744f,.17f,1.1f},
        {.652f,.259f,1.076f},{.518f,.298f,1.025f},t);};
    const auto back=[](float t){return bezier({.567f,0,1.025f},{.577f,.134f,1.018f},
        {.54f,.253f,1.003f},{.461f,.273f,.949f},t);};
    const auto bottom=[](float t){return bezier({.56f,0,.765f},{.508f,.113f,.757f},
        {.459f,.229f,.739f},{.326f,.257f,.761f},t);};
    const auto strip=[&](Mat m,auto a,auto b,V3 offset={}) {
        skin(g,m,18,4,[&](float t,float v){return lerp(a(t),b(t),v)+offset*(4*v*(1-v));});
    };
    strip(paint,chin,[](float t){return optic(t,-.054f);},{.015f,0,0});
    strip(paint,[](float t){return optic(t,.054f);},shoulder,{.013f,.003f,.008f});
    strip(paint,shoulder,crown,{.007f,0,.008f});
    // The inlet for the pressure-relief channel follows the screen base.
    const auto lip=[&](float u,float v) {
        const float t=u*.41f;
        return lerp(shoulder(t),crown(t),v)+V3{.009f,0,.012f};
    };
    skin(g,black,12,3,[&](float u,float v){return lip(u,.54f+v*(.28f-.22f*u*u));});
    line(g,alloy,.0028f,10,[&](float t){return lip(t,.54f);});
    strip(black,crown,back);
    strip(graphite,back,bottom);
    strip(black,bottom,chin);
    const auto band=[&](Mat m,float lo,float hi,float depth,float from=0,float to=1,int steps=18) {
        skin(g,m,steps,1,[&](float u,float v){
            const float t=lerp(from,to,u);
            return optic(t,lerp(lo,hi,v))+depth*V3{1-t,t,0};
        });
    };
    band(black,-.054f,.054f,0);
    band(chrome,-.049f,.047f,.002f);
    band(glass(0x0c1522),-.044f,.043f,.004f);
    band(lit(0xe7f5ff,2.8f),-.045f,-.038f,.008f,.026f,.934f);
    band(chrome,-.009f,.001f,.007f,.008f,.971f);
    band(lit(0xe0f5ff,2.3f),-.007f,-.002f,.010f,.011f,.960f);
    for(int i=0;i<5;++i) {
        const float a=.061f+i*.169f;
        band(alloy,.002f,.042f,.007f,a,a+.164f,5);
        band(glass(0x35506a),.005f,.039f,.010f,a+.009f,a+.155f,5);
        // Rounded rectangular optics with a convex face and a narrow bright center.
        skin(g,lit(0xd3e7f5,2.1f),6,4,[&](float u,float v){
            const float x=2*u-1,y=2*v-1;
            const float t=a+.082f+.061f*x*(1-.23f*y*y);
            const float h=.022f+.015f*y*(1-.18f*x*x);
            return optic(t,h)+(.019f-.004f*(x*x+y*y))*V3{1-t,t,0};
        });
        band(lit(0xfff8e8,7.f),.013f,.030f,.020f,a+.049f,a+.115f,4);
    }
    for(int i=0;i<3;++i) {
        const float a=.045f+i*.205f;
        band(casting,-.035f,-.012f,.007f,a,a+.196f,5);
        band(glass(0x1d2a36),-.031f,-.014f,.009f,a+.009f,a+.187f,5);
        band(alloy,-.031f,-.027f,.011f,a+.021f,a+.175f,5);
    }
    // Tapered opening under the wings and the folded side panels.
    const auto ridge=[](float t){return bezier({.201f,.215f,.587f},{.319f,.334f,.728f},
        {.537f,.374f,.789f},{.623f,.345f,.888f},t);};
    const auto knee=[](float t){return bezier({.214f,.216f,.607f},{.246f,.244f,.77f},
        {.394f,.269f,.867f},{.461f,.273f,.949f},t);};
    const auto flute=[](float t){return bezier({.206f,.216f,.596f},{.329f,.296f,.782f},
        {.503f,.356f,.913f},{.573f,.33f,1.005f},t);};
    const auto sill=[](float t){return bezier({.194f,.201f,.548f},{.397f,.316f,.558f},
        {.569f,.323f,.623f},{.651f,.287f,.773f},t);};
    strip(paint,flute,ridge,{.001f,.012f,0});
    strip(paint,knee,flute,{0,.008f,0});
    strip(black,ridge,sill);
    line(g,chrome,.005f,10,flute);
    line(g,alloy,.005f,10,ridge);
    for(int i=0;i<4;++i) {
        line(g,casting,.006f,8,[=](float t){
            const float u=.19f+.76f*t;
            return lerp(ridge(u),sill(u),.19f+.2f*i)+across*.003f;
        });
    }
    g.tri(back(1),crown(1),shoulder(1),paint);
    g.tri(flute(1),optic(1,.054f),ridge(1),paint);
    g.tri(ridge(1),optic(1,.054f),optic(1,-.054f),paint);
    g.tri(knee(0),bottom(1),back(1),black);
    g.tri(sill(1),ridge(1),chin(.7f),black);
    loft(g,graphite,{{.137f,.525f,.635f,.049f,.144f},{.29f,.402f,.795f,.087f,.18f},
        {.467f,.338f,.859f,.1f,.198f},{.551f,.438f,.851f,.058f,.241f},
        {.627f,.68f,.843f,.043f,.257f}},.65f);
    loft(g,paint,{{.098f,.496f,.538f,.048f,.189f},{.335f,.447f,.588f,.091f,.218f},
        {.46f,.365f,.654f,.071f,.275f},{.545f,.403f,.693f,.05f,.295f},
        {.649f,.702f,.803f,.037f,.29f}},.54f);
    loft(g,paint,{{.163f,.181f,.233f,.036f,.197f},{.367f,.172f,.271f,.091f,.232f},
        {.437f,.207f,.386f,.104f,.237f},{.52f,.266f,.481f,.061f,.281f},
        {.562f,.348f,.537f,.041f,.293f}},.63f,16);
    // An inset cooling duct ties the upper fairing to the cylinder guard.
    const auto duct=[](float t,float v) {
        const V3 inner=bezier({.547f,.259f,.465f},{.596f,.206f,.589f},
            {.659f,.193f,.726f},{.837f,.163f,.806f},t);
        const V3 outer=bezier({.562f,.32f,.481f},{.611f,.348f,.631f},
            {.658f,.349f,.76f},{.755f,.309f,.851f},t);
        return lerp(inner,outer,v)+forward*(.012f*v*(1-v));
    };
    skin(g,paint,16,8,[&](float t,float v){return duct(t,v);},true);
    skin(g,black,12,4,[&](float t,float v){
        return duct(.095f+.777f*t,.105f+.69f*v)+.004f*forward;
    },true);
    for(int i=0;i<7;++i) {
        line(g,casting,.004f,4,[&](float v){
            return duct(.145f+.11f*i,.113f+.677f*v)+.008f*forward;
        });
    }
    line(g,alloy,.005f,12,[&](float t){return duct(t,.831f)+.005f*forward;});
    skin(g,paint,14,3,[&](float t,float v){
        return lerp(duct(t,1),bezier({.513f,.31f,.478f},{.52f,.341f,.671f},
            {.608f,.354f,.775f},{.623f,.345f,.888f},t),v);
    },true);
    skin(g,black,14,2,[&](float t,float v){
        return lerp(duct(t,0),bezier({.463f,.182f,.458f},{.474f,.152f,.616f},
            {.505f,.167f,.737f},{.635f,.115f,.768f},t),v);
    });
    skin(g,paint,8,2,[&](float t,float v){
        return lerp(duct(0,t),V3{.55f,.261f+.058f*t,.393f},v);
    },true);
    // Lower lamps set into satin rings.
    V3 p{.553f,.296f,.393f};
    g.tube(p-.042f*forward,p+.005f*forward,.042f,black,16);
    g.torus(p+.007f*forward,forward,.029f,.004f,alloy,16,6);
    g.tube(p,p+.01f*forward,.024f,glass(0x647588),16);
    g.tube(p+.01f*forward,p+.012f*forward,.013f,lit(0xfff4e4,1.6f),12);
}

void screen(Geo g,Mat paint) {
    // Clear glass above the smoke band, seen from the road only, so that the rider's sightline stays free.
    const auto visor=[](float u,float v) {
        const float width=section(v,{{0,.156f},{.23f,.234f},{.65f,.246f},{1,.211f}});
        return V3{.735f-.155f*v-u*u*.083f,u*width,
            1.08f+.3486f*v-u*u*(.023f+.027f*v)-.018f*std::pow(u,12.f)*v};
    };
    skin(g,glass(0x223243),14,3,[&](float u,float v){return visor(u,v*.205f);});
    skin(g,clear(20),14,12,[&](float u,float v){return visor(u,lerp(.205f,1.f,v));});
    skin(g,black,14,3,[&](float u,float v){return visor(u,v*.205f)-.003f*forward;},true);
    line(g,steel(0x91a7b1,.16f),.0019f,14,[&](float t){return visor(1,t);});
    line(g,glass(0xaac1cb),.00145f,12,[&](float t){return visor(t,1);});
    line(g,graphite,.007f,6,[&](float t){return visor(.76f,.24f*t);});
    for(float v:{.067f,.172f}) {
        const V3 p=visor(.76f,v);
        g.tube(p,p+.01f*forward,.006f,alloy,8);
    }
    // Fold joints carry the broad, rear-facing mirrors and indicator blades.
    g.cone({.599f,.262f,1.004f},{.551f,.364f,1.044f},.044f,.025f,graphite,12);
    loft(g,paint,{{.498f,1.012f,1.087f,.069f,.362f},{.528f,1.f,1.098f,.085f,.361f},
        {.588f,1.005f,1.089f,.085f,.346f},{.637f,1.028f,1.065f,.046f,.307f}},.66f,16);
    g.ellipsoid({.501f,.365f,1.05f},{.017f,.083f,.045f},black,16,8);
    g.ellipsoid({.492f,.366f,1.05f},{.012f,.076f,.038f},glass(0x8699a8,.74f),16,8);
    line(g,lit(0xff9224,1.1f),.005f,8,[](float t){return bezier({.64f,.319f,1.043f},
        {.626f,.402f,1.039f},{.588f,.449f,1.048f},{.532f,.4475f,1.056f},t);});
}

void frontCarrier(Geo g) {
    // Return the skirt inwards around the rounded tyre shoulders.
    const auto arch=[](float t,float side,float extra) {
        const float angle=lerp(.3225f+.14f*side*side,3.025f-.09f*side*side,t);
        const float slope=side*1.36f;
        const float radius=.258f+(.082f+extra)*std::cos(slope);
        return V3{std::cos(angle)*radius,(.082f+extra)*std::sin(slope),std::sin(angle)*radius};
    };
    skin(g,steel(0x3d424b,.21f),24,12,[&](float t,float v){return arch(t,2*v-1,0);},true);
    skin(g,black,24,8,[&](float t,float v){return arch(t,2*v-1,-.005f);});
    for(float t:{0.f,1.f})
        skin(g,graphite,12,1,[&](float u,float v){return arch(t,2*u-1,-.005f*v);},t==0);
    for(float side:{-1.f,1.f}) {
        V3 out=side*across;
        skin(g,alloy,24,1,[&](float t,float v){return arch(t,side,-.005f*v);},side>0);
        line(g,alloy,.003f,14,[&](float t){return arch(.036f+.91f*t,.835f*side,.001f);});
        const V3 axle=.116f*out;
        const V3 elbow={-.089f,.115f*side,.237f};
        const V3 cap={-.142f,.115f*side,.353f};
        g.tube(.052f*out,.147f*out,.039f,casting,14);
        g.tube(.144f*out,.154f*out,.026f,alloy,12);
        g.tube(.153f*out,.159f*out,.017f,graphite,6);
        g.cone(axle,elbow,.033f,.041f,alloy,12);
        g.cone(elbow,cap,.041f,.027f,alloy,12);
        g.beam(axle+.031f*out,elbow+.038f*out,.01f,.015f,casting);
        g.beam(axle+.028f*Up,arch(.746f,side,0),.017f,.022f,casting);
        g.beam(elbow,arch(.377f,side,0),.018f,.021f,alloy);
        g.tube(elbow+.038f*out,elbow+.045f*out,.011f,graphite,6);
        line(g,black,.004f,8,[&](float t){return bezier({-.136f,.069f*side,.058f},
            {-.183f,.143f*side,.162f},elbow+.03f*out,cap,t);});
    }
    g.tube({-.142f,-.131f,.353f},{-.142f,.131f,.353f},.023f,alloy,12);
}

void suspension(Geo g,const Frame& hub) {
    static const Mesh carrier=[] {Mesh mesh; frontCarrier({mesh}); return mesh;}();
    g.mesh.append(carrier,g.frame.compose(hub));
    // The knuckle follows the steered axle. Both control arms pivot
    // on the frame and triangulate to the upright through ball joints.
    const V3 lower=hub.point({-.142f,0,.353f});
    const V3 upper=lower+V3{-.072f,0,.149f};
    g.cone(lower,upper,.035f,.028f,casting,12);
    for(int i=0;i<2;++i) {
        const V3 joint=i ? upper : lower;
        const V3 anchor=i ? V3{.421f,0,.803f} : V3{.463f,0,.665f};
        g.tube(anchor-.142f*across,anchor+.142f*across,.024f,graphite,10);
        g.ellipsoid(joint,{.037f,.037f,.031f},alloy,10,5);
        for(float side:{-1.f,1.f}) {
            const V3 pin=anchor+.123f*side*across;
            g.cone(pin,joint,.027f,.017f,alloy,10);
            g.tube(pin+.018f*side*across,pin+.03f*side*across,.012f,chrome,6);
        }
    }
    const V3 top{.517f,0,.949f},foot=lerp(V3{.463f,0,.665f},lower,.35f);
    g.tube(top,upper,.018f,graphite,10);
    g.tube(top,lerp(top,foot,.61f),.029f,casting,10);
    g.tube(foot,lerp(top,foot,.56f),.014f,chrome,10);
}

void finalDrive(Geo g,V3 axle) {
    // Single-sided shaft housing with a separate bevel gear cover.
    const V3 pivot{-.311f,-.155f,.41f},end=axle-.151f*across;
    g.tube(pivot+.31f*across,pivot-.028f*across,.039f,graphite,12);
    g.cone(pivot,end,.049f,.038f,casting,12);
    g.beam(pivot+.016f*Up,end+.044f*Up,.064f,.041f,alloy);
    g.cone(axle-.056f*across,end,.081f,.106f,casting,20);
    g.cone(end,end-.043f*across,.105f,.072f,alloy,20);
    g.tube(end-.042f*across,end-.054f*across,.047f,graphite,16);
    g.tube(end-.051f*across,end-.058f*across,.026f,chrome,8);
    for(int i=0;i<6;++i) {
        V2 d=dir(i*Tau/6)*.077f;
        V3 p=end+V3{d.x,-.033f,d.y};
        g.tube(p,p-.012f*across,.008f,casting,6);
    }
    const V3 foot=lerp(pivot,end,.346f),top{-.352f,-.089f,.668f};
    g.tube(foot,lerp(foot,top,.7f),.017f,chrome,10);
    g.tube(lerp(foot,top,.49f),top,.039f,graphite,10);
    const V3 axis=unit(top-foot),a=unit(cross(axis,across)),b=cross(axis,a);
    line(g,casting,.006f,48,[&](float t){
        V2 d=.045f*dir(Tau*6*t);
        return lerp(foot,top,.17f+.74f*t)+a*d.x+b*d.y;
    });
    // Short hugger follows the wheel through its full stroke.
    skin(g,rubber(),16,8,[&](float t,float v){
        const float theta=.47f+2.36f*t,phi=(2*v-1)*1.27f;
        const float r=.216f+.111f*std::cos(phi);
        return axle+V3{r*std::cos(theta),.111f*std::sin(phi),r*std::sin(theta)};
    },true);
}
} // namespace

void goldWing(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    spine(g,paint);
    luggage(g,paint);
    loft(g,paint,{{.789f,.79f,1.026f,.047f},{.866f,.774f,.998f,.059f},
        {.96f,.775f,.937f,.037f},{1.006f,.817f,.879f,.022f}},.7f,16);
    Mesh half;
    trim({half},paint);
    engine({half});
    silencer({half});
    pannier({half},paint);
    fairing({half},paint);
    screen({half},paint);
    mirrorBody(g,half);
}

void goldWingLamps(Geo g,Mat brake,bool) {
    for(float side:{-1.f,1.f}) {
        for(int i=0;i<9;++i) {
            const auto cell=[&](float u,float v) {
                const float t=.032f+.099f*i+.088f*u;
                V3 p=tail(t,.036f*v-.02f)+.008f*V3{t-1,t,0};
                p.y*=side;
                return p;
            };
            const float a=side>0 ? 0.f : 1.f;
            g.quad(cell(a,0),cell(a,1),cell(1-a,1),cell(1-a,0),brake);
        }
    }
}

void goldWingSuspension(Geo g,const Vehicle& v) {
    Vehicle local{.model=v.model,.wheels=v.wheels};
    local.wheels[0].spin=local.wheels[2].spin=0;
    suspension(g,wheelFrame(local,0));
    finalDrive(g,wheelFrame(local,2).origin);
}

} // namespace night

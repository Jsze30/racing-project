#include "NSCoachwork.h"

namespace night {

Frame diavelOutlet(const Spec& s,int col,int row) {
    const V3 axis=unit(V3{-.89f,.32f,.34f});
    const V3 across=unit(cross(axis,Up)),rise=cross(across,axis);
    return {s.tailpipe+.066f*(col*across-row*rise),-axis,across,rise};
}

namespace {

constexpr V3 fore{1,0,0}, out{0,1,0};
constexpr Mat cavity{0x08090c,.73f}, rubberTrim{0x141518,.61f}, hide{0x242429,.64f};
constexpr Mat graphite{0x25272c,.39f,.31f}, casting=steel(0x47494d,.50f);
constexpr Mat pewter=steel(0x79797a,.37f), bright=steel(0xd9d7d2,.24f);
constexpr Mat hot=steel(0xa3917b,.35f), stainless=steel(0xbdb7ac,.27f);

// Angle travels counterclockwise as seen from the high end of the stack.
// Share the normals across the closing meridian but leave the end caps sharp.
template<class Point>
void rings(Geo g,Mat m,int sides,int last,Point point,bool caps=true) {
    const auto base=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for(int j=0;j<=last;++j) {
        const int lo=std::max(0,j-1),hi=std::min(last,j+1);
        for(int i=0;i<sides;++i) {
            const int next=(i+1)%sides;
            const V3 around=point(next,j)-point((i+sides-1)%sides,j);
            const V3 along=point(i,hi)-point(i,lo);
            g.vertex(point(i,j),cross(around,along),{float(i)/sides,float(j)/last},m);
            if(j) {
                const auto a=base+(j-1)*sides+i,b=base+(j-1)*sides+next;
                g.face(a,b,b+sides);
                g.face(a,b+sides,a+sides);
            }
        }
    }
    if(!caps) return;
    for(int j:{0,last}) {
        const V3 normal=unit(cross(point(1,j)-point(0,j),point(sides/2,j)-point(0,j)));
        const auto cap=static_cast<std::uint32_t>(g.mesh.vertices.size());
        for(int i=0;i<sides;++i) g.vertex(point(i,j),j?normal:-normal,{},m);
        for(int i=2;i<sides;++i) {
            if(j) g.face(cap,cap+i-1,cap+i);
            else g.face(cap,cap+i,cap+i-1);
        }
    }
}

// Transverse stations give x, lateral offset, half width, bottom and top.
void form(Geo g,Mat m,std::initializer_list<std::array<float,5>> stations,
          float fullness=.3f,int sides=16) {
    rings(g,m,sides,int(stations.size())-1,[&](int i,int j) {
        const auto [x,y,w,low,high]=stations.begin()[j];
        const V2 d=dir(Tau*i/sides);
        return V3{x,y+w*d.x*(1+fullness*d.y*d.y),
                  lerp(low,high,.5f+.5f*d.y*(1+fullness*d.x*d.x))};
    });
}

template<int segments=9,int sides=8>
void bend(Geo g,Mat m,float r,V3 a,V3 b,V3 c,V3 d) {
    V3 tangent[segments+1],normal[segments+1],center[segments+1];
    V3 n=std::abs(unit(b-a).y)<.85f?out:Up;
    for(int j=0;j<=segments;++j) {
        const float t=float(j)/segments;
        center[j]=bezier(a,b,c,d,t);
        tangent[j]=unit(lerp(lerp(b-a,c-b,t),lerp(c-b,d-c,t),t));
        n=unit(n-tangent[j]*dot(tangent[j],n));
        normal[j]=n;
    }
    rings(g,m,sides,segments,[&](int i,int j) {
        const V2 p=dir(Tau*i/sides);
        return center[j]+r*(p.x*normal[j]+p.y*cross(tangent[j],normal[j]));
    },false);
}

void tank(Geo g,Mat paint) {
    // Pull in the waist at the knees. The last turn disappears under the
    // shared filler crown, leaving the high ridges either side of the cap.
    constexpr float heights[]={.731f,.762f,.789f,.811f,.859f,.903f,.947f,
                               .981f,1.013f,1.034f,1.049f,1.060f,1.066f};
    rings(g,paint,36,int(std::size(heights))-1,[&](int i,int j) {
        const float z=heights[j];
        const float rear=section(z,{{.731f,-.09f},{.79f,-.15f},{.828f,-.134f},
            {.94f,-.043f},{1.015f,.063f},{1.066f,.191f}});
        const float front=section(z,{{.731f,.386f},{.805f,.509f},{.892f,.533f},
            {.969f,.495f},{1.03f,.451f},{1.066f,.384f}});
        const float half=section(z,{{.731f,.121f},{.788f,.167f},{.9f,.233f},
            {.953f,.242f},{.998f,.229f},{1.035f,.199f},{1.066f,.095f}});
        const V2 p=dir(Tau*i/36);
        const float ridge=p.y*p.y*smooth(.951f,1.04f,z)*smooth(1.068f,1.036f,z);
        const float x=lerp(rear,front,.5f+.5f*p.x*(1+.18f*p.y*p.y));
        const float waist=1-.31f*smooth(.12f,-.095f,x);
        return V3{x,half*waist*p.y*(1+.24f*p.x*p.x),z+.021f*ridge};
    });
    form(g,graphite,{{-.288f,0,.078f,.649f,.733f},{-.175f,0,.119f,.641f,.801f},
         {-.078f,0,.130f,.646f,.828f},{.019f,0,.141f,.692f,.798f},
         {.152f,0,.133f,.697f,.776f},{.276f,0,.143f,.66f,.763f}});
}

void seatPod(Geo g,Mat paint) {
    form(g,graphite,{{-.863f,0,.060f,.889f,.909f},{-.819f,0,.114f,.858f,.921f},
         {-.735f,0,.168f,.784f,.923f},{-.658f,0,.179f,.742f,.905f},
         {-.568f,0,.174f,.697f,.864f},{-.474f,0,.159f,.66f,.772f},
         {-.344f,0,.139f,.638f,.739f},{-.159f,0,.098f,.66f,.766f}},.42f,24);
    // The pillion cover stands proud of a slim dark reveal.
    form(g,paint,{{-.884f,0,.035f,.919f,.934f},{-.871f,0,.074f,.906f,.946f},
         {-.839f,0,.112f,.895f,.95f},{-.778f,0,.151f,.888f,.952f},
         {-.706f,0,.179f,.882f,.95f},{-.64f,0,.19f,.873f,.946f},
         {-.592f,0,.186f,.854f,.94f},{-.56f,0,.174f,.852f,.929f},
         {-.531f,0,.15f,.854f,.899f}},.34f,28);
    form(g,rubberTrim,{{-.584f,0,.167f,.846f,.927f},{-.55f,0,.181f,.836f,.93f},
         {-.518f,0,.176f,.803f,.903f},{-.472f,0,.161f,.754f,.844f},
         {-.43f,0,.146f,.732f,.784f}},.32f,20);
    const auto seat=[](float u,float v) {
        const float x=lerp(-.548f,-.088f,u);
        const float w=section(x,{{-.548f,.158f},{-.489f,.178f},{-.398f,.16f},
                                  {-.303f,.134f},{-.186f,.094f},{-.088f,.078f}});
        const float z=section(x,{{-.548f,.911f},{-.478f,.828f},{-.427f,.8f},
            {-.303f,.79f},{-.195f,.798f},{-.145f,.823f},{-.088f,.818f}});
        const float lip=smooth(.66f,1.f,v);
        return V3{x,v*w,z+.009f*v*v-.041f*lip*lip};
    };
    Mesh half;
    Geo side{half};
    skin(side,hide,24,10,seat);
    skin(side,rubberTrim,24,4,[&](float u,float v) {
        const V3 p=seat(u,1);
        return V3{p.x,p.y*(1-.27f*v*v),p.z-v*(.065f+.025f*(1-u))};
    });
    skin(side,Mat{0x5a5050,.72f},22,1,[&](float u,float v){
        return seat(u,.811f+.013f*v)+.001f*Up;
    });
    mirrorBody(g,half);
}

// Both fields wrap under the passenger cover and face back and down.
// The raised outer cells follow the turn into the flanks of the tail.
V3 tailFace(float y,float z) {
    return {-.799f-1.11f*(z-.838f)+.036f*(y*y/.0196f-.377f),y,z};
}

void tail(Geo g,Mat paint) {
    const auto lens=[](float u,float v) {
        const float y=lerp(.009f,.151f,u);
        const float low=section(u,{{0,.806f},{.38f,.786f},{.67f,.771f},{1,.807f}});
        const float high=section(u,{{0,.889f},{.55f,.895f},{.85f,.883f},{1,.85f}});
        return tailFace(y,lerp(low,high,v));
    };
    skin(g,Mat{0x160f16,.21f,.25f},12,5,lens,true);
    for(int edge=0;edge<4;++edge) {
        skin(g,graphite,12,2,[&](float u,float v) {
            const V3 p=edge==0?lens(u,0):edge==1?lens(1,u):edge==2?lens(1-u,1):lens(0,1-u);
            return p+v*V3{.059f,.008f,.028f};
        });
    }
    form(g,paint,{{-.666f,.139f,.019f,.763f,.806f},{-.583f,.143f,.03f,.709f,.771f},
         {-.495f,.128f,.037f,.663f,.729f},{-.42f,.113f,.038f,.645f,.703f},
         {-.319f,.097f,.03f,.627f,.668f},{-.23f,.093f,.02f,.63f,.652f}});
    bend<7,6>(g,pewter,.004f,{-.781f,.144f,.868f},{-.719f,.18f,.869f},
         {-.625f,.186f,.854f},{-.591f,.175f,.849f});
    // Folded passenger peg and its narrow brushed surround.
    g.cone({-.689f,.165f,.779f},{-.583f,.171f,.72f},.012f,.009f,pewter,8);
    g.tube({-.676f,.175f,.771f},{-.594f,.182f,.727f},.005f,cavity,6);
}

void dots(Geo g,Mat brake,float side) {
    const auto cell=[&](float y,float z,float r) {
        const V3 normal=unit(V3{-1,side*.072f*y/.0196f,-1.11f});
        const V3 right=unit(cross(normal,out));
        const V3 up=cross(normal,right);
        V3 p=tailFace(y,z);
        p.y*=side;
        p+=.0017f*normal;
        const auto first=static_cast<std::uint32_t>(g.mesh.vertices.size());
        for(int i=0;i<6;++i) {
            const V2 d=dir(Tau*i/6);
            g.vertex(p+r*(d.x*right+d.y*up),normal,{},brake);
            if(i>1) g.face(first,first+i-1,first+i);
        }
    };
    // The running-light signature is open towards the central keel.
    constexpr V2 inner[]={{.042f,.865f},{.052f,.859f},{.062f,.853f},{.071f,.846f},
        {.076f,.838f},{.076f,.829f},{.071f,.821f},{.062f,.815f},
        {.05f,.812f},{.037f,.811f},{.024f,.811f}};
    for(V2 p:inner) cell(p.x,p.y,.0056f);
    for(int row=0;row<2;++row) {
        for(int i=0;i<13-row;++i) {
            const float angle=lerp(1.18f,-1.01f,(i+.5f*row)/12);
            cell(.049f+(.075f+.012f*row)*std::cos(angle),
                 .829f+(.051f+.003f*row)*std::sin(angle),.0054f);
        }
    }
}

void carrier(Geo g,V3 plate) {
    const V3 elbow{-.985f,-.162f,.412f},lug=plate+V3{.033f,-.094f,.026f};
    g.beam({-.795f,-.152f,.3239f},elbow,.023f,.039f,casting);
    g.beam(elbow,lug,.026f,.033f,graphite);
    g.beam(lug,plate+V3{.026f,.081f,.026f},.02f,.024f,graphite);
    g.tube({-.805f,-.176f,.329f},{-.805f,-.154f,.329f},.019f,pewter,8);
    form(g.local(plate),graphite,{{.012f,0,.063f,.042f,.059f},
         {.044f,0,.077f,.022f,.068f},{.075f,0,.061f,.041f,.061f}});
    g.beam(plate+V3{.021f,-.052f,-.057f},plate+V3{.021f,.052f,-.057f},.014f,.012f,
           Mat{0x93201c,.27f});
}

// An asymmetric bellmouth with a returned silver lip and recessed duct.
void inlet(Geo g) {
    static constexpr V2 edge[]={{-.046f,-.082f},{-.039f,-.099f},{-.026f,-.104f},
        {-.012f,-.097f},{.026f,-.062f},{.045f,-.039f},{.053f,-.011f},
        {.056f,.029f},{.054f,.059f},{.045f,.077f},{.026f,.090f},
        {-.005f,.099f},{-.032f,.103f},{-.045f,.096f},{-.05f,.075f},{-.05f,-.039f}};
    const auto lip=[](int i,float depth,float scale) {
        const V2 p=edge[i]*scale;
        return V3{.535f+depth-.44f*p.y-.53f*p.x,.205f+p.x,.796f+p.y};
    };
    constexpr int n=int(std::size(edge));
    rings(g,graphite,n,4,[&](int i,int j) {
        constexpr float depth[]={-.30f,-.211f,-.11f,-.049f,-.008f};
        constexpr float radius[]={.32f,.62f,.93f,1.032f,1};
        const float t=-depth[j]/.30f;
        return lip(i,depth[j],radius[j])+V3{0,-.045f*t,.021f*t};
    },false);
    rings(g,bright,n,4,[&](int i,int j) {
        constexpr float depth[]={-.012f,.002f,.007f,.006f,-.009f};
        constexpr float radius[]={1.006f,1.01f,.959f,.887f,.847f};
        return lip(i,depth[j],radius[j]);
    },false);
    rings(g,cavity,n,2,[&](int i,int j) {
        return lip(i,-.009f-.033f*j,.847f-.065f*j);
    },false);
    for(int i=0;i<n;++i) {
        g.tri(lip(i,-.075f,.717f),lip((i+1)%n,-.075f,.717f),{.46f,.205f,.796f},rubberTrim);
    }
    for(int k=-3;k<=3;++k) {
        const float y=.009f*k;
        g.tube({.47f-.53f*y+.016f,.205f+y,.754f},{.47f-.53f*y-.019f,.205f+y,.846f},
               .0015f,graphite,5,false);
    }
    g.beam({.533f,.157f,.82f},{.486f,.255f,.826f},.034f,.006f,casting);
    form(g,graphite,{{.026f,.136f,.019f,.726f,.749f},{.127f,.162f,.043f,.69f,.796f},
        {.245f,.183f,.051f,.672f,.852f},{.366f,.201f,.042f,.686f,.893f},
        {.425f,.207f,.039f,.716f,.863f},{.476f,.19f,.03f,.718f,.775f}},.41f);
    form(g,pewter,{{.125f,.203f,.006f,.71f,.724f},{.164f,.212f,.011f,.699f,.738f},
        {.253f,.233f,.011f,.676f,.715f},{.319f,.24f,.007f,.679f,.696f}});
    g.beam({.16f,.223f,.721f},{.282f,.245f,.691f},.005f,.014f,cavity);
    g.tube({.237f,.239f,.694f},{.219f,.238f,.714f},.004f,bright,6);
}

void lamp(Geo g,Mat paint) {
    // The lens tips forward at the chin. Keep the central black strip between
    // the two DRL guides all the way from the brow to the lower point.
    static constexpr V2 edge[]={{0,-.105f},{.026f,-.102f},{.052f,-.081f},
        {.078f,-.051f},{.087f,-.026f},{.096f,.025f},{.092f,.056f},
        {.079f,.077f},{.056f,.095f},{.034f,.092f},{0,.091f}};
    const auto point=[](int i,float depth,float scale) {
        const V2 p=edge[i]*scale;
        return V3{.684f+depth-.282f*p.y-.099f*p.x,p.x,.802f+p.y};
    };
    for(int i=0;i<10;++i) {
        g.quad(point(i,-.107f,.79f),point(i+1,-.107f,.79f),
               point(i+1,-.018f,1.085f),point(i,-.018f,1.085f),graphite);
        g.quad(point(i,-.018f,1.085f),point(i+1,-.018f,1.085f),
               point(i+1,0,1),point(i,0,1),steel(0x464951,.25f));
        g.tri(point(i,0,1),point(i+1,0,1),{.684f,0,.802f},Mat{0x0c1117,.15f,.33f});
    }
    const auto blade=[](float u,float v) {
        const float z=lerp(.708f,.891f,u);
        const float y=section(z,{{.708f,.025f},{.738f,.055f},{.767f,.071f},
            {.810f,.081f},{.844f,.082f},{.872f,.069f},{.891f,.046f}});
        const float width=.009f+.009f*smooth(0,.30f,u);
        return V3{.687f-.282f*(z-.802f)-.099f*y+.002f*std::sin(Pi*v),y+width*(v-.5f),z};
    };
    skin(g,glass(0x687381),22,2,[&](float u,float v){return blade(u,1.35f*v-.175f);},true);
    skin(g,lit(0xeaffff,4.2f),22,3,[&](float u,float v){return blade(u,v)+.002f*fore;},true);
    // The reflector narrows into the chin below the broad low beam.
    for(int row=0;row<3;++row) {
        const auto bowl=[&](float u,float v) {
            const float z=.747f+.047f*row+.039f*v;
            const float w=row==0?.031f+.009f*v:row==1?.061f:.060f-.012f*v;
            const float y=.003f+w*u;
            return V3{.687f-.282f*(z-.802f)-.099f*y+.005f*(u*u+v*v-v),y,z};
        };
        skin(g,glass(0x465262),6,4,bowl);
        for(int i=0;i<3;++i)
            skin(g,row==1?lit(0xfff5dc,3.4f):stainless,3,3,[&](float u,float v) {
                return bowl((i+.06f+.87f*u)/3,.17f+.63f*v)+(.001f+.002f*std::sin(Pi*u))*fore;
            });
    }
    g.beam({.632f,.086f,.881f},{.575f,.105f,.902f},.021f,.022f,graphite);
    g.beam({.68f,.067f,.732f},{.643f,.106f,.726f},.017f,.026f,graphite);
    for(V3 p:{V3{.625f,.095f,.886f},V3{.661f,.097f,.732f}}) {
        g.tube(p,p+.011f*out,.006f,pewter,6);
    }
    const auto brow=[](float u,float v) {
        const float x=lerp(.548f,.668f,u)-.027f*v*v;
        const float w=section(u,{{0,.052f},{.42f,.091f},{.78f,.078f},{1,.045f}});
        const float z=section(u,{{0,.994f},{.4f,.973f},{.85f,.935f},{1,.891f}});
        return V3{x,w*v,z-.034f*v*v+.019f*v*v*u};
    };
    skin(g,paint,10,10,brow);
    skin(g,graphite,10,3,[&](float u,float v) {
        return brow(u,1)-v*V3{0,.019f,.063f};
    });
    skin(g,graphite,10,2,[&](float u,float v) {
        return brow(0,u)-v*V3{0,.019f*u,.063f};
    });
}

void mirror(Geo g) {
    // Stay begins at the inboard end of the swept cruiser grip.
    const V3 foot{.296f,.248f,1.112f};
    g.tube(foot-.01f*Up,foot+.026f*Up,.014f,graphite,10);
    bend(g,graphite,.008f,foot+.018f*Up,{.299f,.252f,1.192f},
         {.275f,.301f,1.236f},{.264f,.37f,1.243f});
    Geo head=g.local({.259f,.398f,1.254f},.29f,0,-.19f);
    form(head,graphite,{{-.013f,0,.067f,-.035f,.035f},{-.007f,0,.073f,-.041f,.041f},
        {.006f,0,.074f,-.041f,.041f},{.022f,-.004f,.064f,-.032f,.035f},
        {.032f,-.012f,.037f,-.019f,.018f},{.034f,-.014f,.023f,-.009f,.009f}},.38f,20);
    form(head,glass(0x8cabbc,.69f),{{-.015f,0,.061f,-.031f,.031f},
        {-.012f,0,.066f,-.034f,.034f}},.4f,20);
    g.beam({.306f,.206f,1.109f},{.326f,.279f,1.102f},.021f,.016f,graphite);
    g.beam({.318f,.213f,1.11f},{.337f,.275f,1.104f},.005f,.007f,lit(0xff9829,1.15f));
}

void radiator(Geo g,Mat paint) {
    const auto core=[](float u,float v) {
        return V3{.406f+.071f*v-.019f*u*u,u*(.133f+.047f*v),.282f+.387f*v};
    };
    skin(g,cavity,8,2,core);
    for(int j=1;j<26;++j) {
        const float z=j/26.f;
        skin(g,casting,5,1,[&](float u,float v) {
            return core(u,z+.008f*v)+.002f*fore;
        });
    }
    for(int j=1;j<=4;++j) {
        const float u=j/4.f;
        g.beam(core(u,0),core(u,1),.009f,.007f,graphite);
    }
    g.beam(core(1,0)-.02f*fore,core(1,1)-.02f*fore,.024f,.048f,casting);
    // The scoop kicks out over the radiator, exposing a triangular inner return.
    form(g,paint,{{.296f,.16f,.012f,.621f,.642f},{.326f,.177f,.024f,.578f,.668f},
        {.362f,.183f,.029f,.457f,.668f},{.381f,.186f,.033f,.421f,.661f},
        {.409f,.199f,.036f,.43f,.651f},{.478f,.216f,.034f,.502f,.624f},
        {.523f,.218f,.024f,.56f,.611f},{.538f,.214f,.016f,.582f,.599f}},.28f);
    form(g,graphite,{{.284f,.154f,.008f,.617f,.632f},{.332f,.16f,.019f,.552f,.627f},
        {.367f,.165f,.023f,.452f,.584f},{.387f,.171f,.016f,.469f,.539f}});
    bend(g,rubberTrim,.016f,{.358f,.156f,.431f},{.311f,.16f,.418f},
         {.337f,.136f,.341f},{.231f,.126f,.344f});
    form(g,paint,{{.237f,.121f,.017f,.265f,.288f},{.289f,.13f,.036f,.226f,.295f},
        {.347f,.134f,.043f,.169f,.299f},{.405f,.126f,.04f,.145f,.266f},
        {.445f,.105f,.031f,.14f,.195f},{.454f,.098f,.022f,.143f,.166f}});
    form(g,graphite,{{.225f,.072f,.072f,.222f,.251f},{.314f,.068f,.072f,.162f,.272f},
        {.403f,.054f,.058f,.147f,.283f},{.421f,.048f,.053f,.143f,.191f}},.45f);
}

void structure(Geo g) {
    // Front aluminium monocoque and the two rising webs of the seat carrier.
    form(g,casting,{{-.027f,.124f,.022f,.641f,.689f},{.052f,.141f,.032f,.629f,.747f},
        {.156f,.144f,.042f,.581f,.769f},{.269f,.126f,.037f,.656f,.79f},
        {.431f,.086f,.049f,.764f,.897f},{.518f,.047f,.036f,.844f,.963f},
        {.551f,.035f,.031f,.887f,.971f}},.42f);
    form(g,graphite,{{-.579f,.121f,.026f,.687f,.744f},{-.414f,.106f,.031f,.613f,.689f},
        {-.234f,.101f,.032f,.574f,.656f},{-.145f,.115f,.031f,.552f,.691f},
        {-.083f,.12f,.026f,.601f,.693f},{.027f,.138f,.018f,.665f,.718f}},.4f);
    form(g,casting,{{-.253f,.087f,.026f,.554f,.616f},{-.156f,.102f,.02f,.432f,.628f},
        {-.096f,.105f,.025f,.38f,.555f},{-.047f,.097f,.025f,.409f,.465f}});
    for(V3 pin:{V3{-.133f,.14f,.612f},V3{.01f,.16f,.701f},V3{.134f,.184f,.658f}}) {
        g.tube(pin-.015f*out,pin+.004f*out,.014f,graphite,10);
        g.tube(pin+.004f*out,pin+.008f*out,.007f,pewter,6);
    }
    for(int i=0;i<3;++i) {
        const V3 a{-.187f+.029f*i,.121f+.006f*i,.721f+.008f*i};
        g.beam(a,a+V3{.025f,.007f,.046f},.007f,.009f,cavity);
    }
}

void bank(Geo g,V3 origin,float angle) {
    Geo head=g.local(origin,0,angle);
    form(head,casting,{{0,0,.114f,-.075f,.075f},{.083f,0,.129f,-.082f,.082f},
        {.132f,0,.135f,-.079f,.079f},{.164f,0,.137f,-.089f,.089f},
        {.202f,0,.138f,-.09f,.09f}},.46f);
    form(head,graphite,{{.199f,0,.141f,-.092f,.092f},{.211f,0,.142f,-.091f,.091f},
        {.229f,0,.136f,-.083f,.083f},{.235f,0,.124f,-.066f,.066f}},.41f);
    for(float side:{-1.f,1.f}) {
        const V3 axis=side*out;
        for(float z:{-.048f,.048f}) {
            const V3 cam{.197f,side*.11f,z};
            head.tube(cam,cam+.033f*axis,.04f,casting,14);
            head.tube(cam+.033f*axis,cam+.037f*axis,.027f,pewter,12);
            head.tube(cam+.037f*axis,cam+.04f*axis,.006f,graphite,6);
        }
        head.beam({.193f,side*.149f,-.077f},{.193f,side*.149f,.077f},.009f,.022f,stainless);
        for(float z:{-.043f,0.f,.043f}) {
            head.beam({.067f,side*.129f,z},{.151f,side*.137f,z},.009f,.007f,casting);
        }
        for(float x:{.105f,.132f}) {
            head.beam({x,side*.134f,-.047f},{x,side*.134f,.047f},.009f,.007f,graphite);
        }
    }
}

void casing(Geo g,V3 center,float side,float radius,int bolts,Mat finish) {
    const V3 axis=side*out;
    const V3 face=center+.028f*axis;
    g.cone(center-.049f*axis,center,radius*1.09f,radius,casting,20);
    g.cone(center,face,radius,radius*.84f,finish,20);
    g.cone(face,face+.006f*axis,radius*.64f,radius*.58f,graphite,20);
    g.tube(face+.006f*axis,face+.008f*axis,radius*.50f,finish,20);
    for(int i=0;i<bolts;++i) {
        const V2 d=dir(Tau*(i+.25f)/bolts);
        const V3 radial{d.x,0,d.y};
        const V3 base=center+radius*radial;
        g.beam(base,face+.51f*radius*radial,.008f,.008f,finish);
        g.tube(base-.018f*axis,base+.006f*axis,.011f,casting,8);
        g.tube(base+.006f*axis,base+.01f*axis,.005f,pewter,6);
    }
}

void engine(Geo g) {
    form(g,casting,{{-.127f,0,.085f,.345f,.43f},{-.084f,0,.126f,.278f,.481f},
        {.028f,0,.153f,.24f,.524f},{.116f,0,.147f,.236f,.536f},
        {.191f,0,.135f,.244f,.513f},{.262f,0,.114f,.295f,.451f},
        {.285f,0,.092f,.354f,.422f}},.43f,20);
    // Transverse crankshaft, 90 degrees between the offset cylinder banks.
    bank(g,{.143f,-.012f,.45f},radians(37));
    bank(g,{.143f,.012f,.45f},radians(127));
    casing(g,{.018f,.158f,.35f},1,.096f,8,graphite);
    casing(g,{.156f,.156f,.492f},1,.062f,6,casting);
    casing(g,{.179f,.145f,.346f},1,.041f,5,graphite);
    casing(g,{.146f,-.147f,.431f},-1,.10f,8,graphite);
    casing(g,{-.019f,-.131f,.377f},-1,.064f,5,casting);
    bend(g,rubberTrim,.008f,{.061f,.176f,.626f},{.239f,.192f,.642f},
        {.176f,.186f,.431f},{.257f,.163f,.391f});
    bend(g,casting,.007f,{.141f,-.156f,.621f},{.046f,-.209f,.586f},
        {.027f,-.164f,.424f},{-.09f,-.142f,.425f});
    bend(g,rubberTrim,.013f,{.369f,-.13f,.503f},{.316f,-.187f,.442f},
        {.324f,-.161f,.295f},{.153f,-.133f,.303f});
    for(float side:{-1.f,1.f}) {
        for(int i=0;i<4;++i) {
            const V3 stud{-.041f+.071f*i,side*.128f,.267f};
            g.tube(stud-.037f*side*out,stud+.008f*side*out,.006f,pewter,6);
        }
    }
}

void pipes(Geo g,const Spec& s) {
    // Both pairs dive into the same low catalyst, ahead of the rear tyre.
    for(float side:{-1.f,1.f}) {
        const float y=.062f*side;
        const V3 knee{.317f,y,.257f},bottom{.167f,1.96f*y,.182f};
        bend<12,10>(g,hot,.023f,{.322f,y,.527f},{.396f,y,.451f},{.391f,y,.323f},knee);
        bend<8,10>(g,hot,.023f,knee,{.273f,y,.218f},{.282f,1.96f*y,.182f},bottom);
        bend<10,10>(g,stainless,.023f,bottom,{.066f,1.96f*y,.182f},{-.161f,1.84f*y,.161f},
            {-.274f,y,.228f});
        bend<11,10>(g,hot,.023f,{-.047f,y,.536f},{-.216f,y,.486f},
            {-.115f,y,.319f},{-.221f,y,.236f});
        g.tube({.353f,y,.472f},{.359f,y,.457f},.026f,stainless,10,false);
    }
    form(g,stainless,{{-.46f,.054f,.056f,.218f,.293f},{-.418f,.029f,.101f,.165f,.307f},
        {-.365f,.012f,.133f,.148f,.319f},{-.27f,.003f,.147f,.145f,.307f},
        {-.192f,0,.143f,.153f,.285f},{-.142f,0,.112f,.178f,.24f}},.42f);
    form(g,stainless,{{-.204f,.121f,.021f,.165f,.219f},{-.15f,.129f,.033f,.152f,.225f},
        {-.026f,.133f,.029f,.15f,.222f},{.159f,.131f,.029f,.152f,.222f},
        {.235f,.119f,.026f,.17f,.228f},{.264f,.107f,.016f,.194f,.224f}},.3f);
    for(int i=0;i<5;++i) {
        const V3 p{-.017f+.048f*i,.162f,.172f};
        g.beam(p,p+V3{-.025f,0,.028f},.004f,.009f,graphite);
    }
    form(g,graphite,{{-.462f,.179f,.049f,.272f,.391f},{-.415f,.165f,.069f,.22f,.404f},
        {-.362f,.156f,.078f,.198f,.393f},{-.27f,.145f,.072f,.185f,.361f},
        {-.185f,.138f,.053f,.177f,.31f},{-.146f,.124f,.031f,.184f,.246f}},.36f);
    form(g,casting,{{-.419f,.212f,.012f,.258f,.333f},{-.368f,.225f,.017f,.219f,.369f},
        {-.3f,.216f,.019f,.21f,.366f},{-.235f,.195f,.015f,.197f,.326f},
        {-.17f,.174f,.011f,.186f,.217f}},.36f);
    for(V3 p:{V3{-.358f,.24f,.263f},V3{-.226f,.205f,.222f}}) {
        g.tube(p-.007f*out,p+.005f*out,.007f,bright,6);
    }
    for(int col=0;col<2;++col) for(int row=0;row<2;++row) {
        const Frame bore=diavelOutlet(s,col,row);
        const V3 tip=bore.origin,axis=-bore.x,across=bore.y,rise=bore.z;
        const V3 neck=tip-.166f*axis;
        g.cone(neck,tip-.013f*axis,.036f,.031f,stainless,14,false);
        g.tube(tip-.031f*axis,tip-.021f*axis,.032f,pewter,14,false);
        rings(g,bright,16,3,[&](int i,int j) {
            const float radius[]={.031f,.031f,.027f,s.outlet};
            constexpr float x[]={-.014f,-.003f,0,-.001f};
            const V2 d=dir(Tau*i/16);
            return tip+x[j]*axis+radius[j]*(d.x*across-d.y*rise);
        },false);
        rings(g,cavity,16,1,[&](int i,int j) {
            const V2 d=dir(Tau*i/16);
            return tip-(.001f+.048f*j)*axis+s.outlet*(1-.25f*j)*(d.x*across-d.y*rise);
        },false);
        g.tube(tip-.052f*axis,tip-.049f*axis,.75f*s.outlet,cavity,16);
    }
}

} // namespace

void diavel(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    tank(g,paint);
    seatPod(g,paint);
    form(g,graphite,{{-.878f,0,.015f,.878f,.922f},{-.844f,0,.021f,.835f,.91f},
        {-.781f,0,.015f,.791f,.87f},{-.721f,0,.016f,.782f,.828f}});
    carrier(g,s.plate);
    engine(g);
    pipes(g,s);
    Mesh half;
    Geo side{half};
    structure(side);
    tail(side,paint);
    inlet(side);
    radiator(side,paint);
    lamp(side,paint);
    mirror(side);
    mirrorBody(g,half);
}

void diavelLamps(Geo g,Mat brake,bool) {
    for(float side:{-1.f,1.f}) dots(g,brake,side);
}

} // namespace night

#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 ahead{1,0,0}, across{0,1,0};
constexpr Mat carbon{0x222630,.38f,.19f}, basalt{0x101319,.51f}, saddleHide{0x1e2027,.77f};
constexpr Mat alloy=steel(0x909399,.37f), cut=steel(0xc9c9c5,.25f), casting=steel(0x555962,.45f);
constexpr Mat black=steel(0x26292e,.31f), hot=steel(0xb69772,.33f), inox=steel(0xb7b3a8,.27f);

// Sections wind from the right flank to the crown. Derive both tangents
// from the finished surface so a changing section or a slash cut keeps its rake.
template<class Point>
void rings(Geo g,Mat m,int steps,int sides,Point point,bool caps=true) {
    const auto base=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for (int j=0;j<=steps;++j) {
        for (int i=0;i<sides;++i) {
            const int next=(i+1)%sides;
            const V3 edge=point(j,next)-point(j,(i+sides-1)%sides);
            const V3 run=point(std::min(steps,j+1),i)-point(std::max(j-1,0),i);
            const auto a=g.vertex(point(j,i),cross(edge,run),{float(j)/steps,float(i)/sides},m);
            if (!j) continue;
            const auto b=base+j*sides+next;
            g.face(a-sides,b-sides,a);
            g.face(a,b-sides,b);
        }
    }
    if (!caps) return;
    for (int j:{0,steps}) {
        const V3 p=.5f*(point(j,0)+point(j,sides/2));
        for (int i=0;i<sides;++i)
            g.tri(p,point(j,i),point(j,(i+(j?1:sides-1))%sides),m);
    }
}

// Longitudinal sections: station, lateral centre, half width, keel and crown.
void form(Geo g,Mat m,std::initializer_list<std::array<float,5>> stations,float fullness=.34f,int sides=16) {
    rings(g,m,int(stations.size())-1,sides,[&](int j,int i) {
        const auto [x,y,w,a,b]=stations.begin()[j];
        const V2 d=dir(Tau*i/sides);
        return V3{x,y+w*d.x*(1+fullness*d.y*d.y),lerp(a,b,.5f+.5f*d.y*(1+fullness*d.x*d.x))};
    });
}

template<class Curve>
void bend(Geo g,Mat m,float radius,Curve path,int steps=10,V3 reference=across,int sides=8) {
    rings(g,m,steps,sides,[&](int j,int i) {
        const float t=float(j)/steps;
        const V3 axis=unit(path(sat(t+.001f))-path(sat(t-.001f)));
        const V3 normal=unit(cross(axis,reference));
        const V2 d=dir(Tau*i/sides);
        return path(t)+radius*(cross(normal,axis)*d.x+normal*d.y);
    },false);
}

void reservoir(Geo g,Mat paint) {
    // The shoulder rolls out past the knee pocket, with a fine shut line
    // between the upper fuel cell and the lower painted cheek.
    auto contour=[](float u,float v) {
        const float x=lerp(-.148f,.410f,u);
        const float w=section(x,{{-.148f,.036f},{-.085f,.095f},{.005f,.136f},{.119f,.187f},
                                 {.222f,.204f},{.307f,.181f},{.367f,.127f},{.410f,.057f}});
        const float top=section(x,{{-.148f,.875f},{-.083f,.948f},{-.01f,1.057f},{.09f,1.109f},
                                   {.189f,1.131f},{.236f,1.131f},{.317f,1.097f},{.410f,1.011f}});
        const float edge=section(x,{{-.148f,.851f},{-.014f,.996f},{.089f,1.021f},{.257f,1.029f},{.410f,.970f}});
        const float low=section(x,{{-.148f,.804f},{-.046f,.777f},{.117f,.718f},{.289f,.815f},{.410f,.877f}});
        const V3 ridge{x,w,edge};
        if (v<=1) return bezier({x,0,top},{x,.48f*w,top},{x,1.07f*w,lerp(edge,top,.48f)},ridge,v);
        return bezier(ridge,{x,w*.86f,lerp(edge,low,.16f)},{x,w*.98f,low+.018f},{x,w*.65f,low},v-1);
    };
    skin(g,paint,32,9,[&](float u,float v){return contour(u,v);});
    skin(g,paint,32,7,[&](float u,float v){return contour(u,1+v);});
    skin(g,carbon,32,2,[&](float u,float v){
        const V3 p=contour(u,2);
        return lerp(p,V3{p.x,0,p.z-.018f},v);
    });
    for (float end:{0.f,1.f}) {
        const V3 edge=contour(end,2);
        const V3 centre{edge.x,0,edge.z-.018f};
        V3 last=contour(end,0);
        for (int j=1;j<=16;++j) {
            const V3 next=contour(end,j/8.f);
            if (end==0) g.tri(centre,last,next,carbon);
            else g.tri(centre,next,last,carbon);
            last=next;
        }
    }
    bend(g,black,.0022f,[&](float t){return contour(.17f+.76f*t,1.025f);},22);
    // Scuff pad follows the waist up to the rear of the fuel cap.
    skin(g,carbon,10,4,[&](float u,float v){
        const float end=.27f-.035f*v*v;
        const V3 p=contour(lerp(.069f,end,u),v*(.52f-.21f*u));
        return p+V3{-.002f,.001f*v,.002f};
    });
    // The recessed triangular duct is open underneath its upper lip.
    form(g,basalt,{{.115f,.151f,.014f,.746f,.794f},{.171f,.161f,.032f,.762f,.894f},
                   {.305f,.151f,.050f,.830f,.954f},{.423f,.138f,.036f,.893f,.935f}});
    form(g,carbon,{{.092f,.158f,.007f,.819f,.851f},{.127f,.179f,.022f,.816f,.929f},
                   {.182f,.195f,.026f,.892f,.958f},{.273f,.201f,.032f,.923f,.983f},
                   {.345f,.193f,.036f,.917f,.970f},{.436f,.177f,.033f,.867f,.927f},
                   {.507f,.165f,.021f,.805f,.855f},{.534f,.159f,.010f,.788f,.812f}});
    form(g,casting,{{.094f,.152f,.010f,.818f,.848f},{.117f,.175f,.022f,.775f,.877f},
                    {.161f,.184f,.020f,.748f,.818f},{.210f,.179f,.015f,.772f,.785f}});
    form(g,black,{{.326f,.167f,.010f,.911f,.947f},{.405f,.181f,.027f,.822f,.924f},
                  {.494f,.171f,.037f,.788f,.879f},{.535f,.160f,.015f,.786f,.826f}});
    bend(g,paint,.005f,[](float u){
        return bezier({.361f,.199f,.881f},{.430f,.224f,.782f},{.467f,.207f,.799f},{.533f,.171f,.794f},u);
    });
}

void seatUnit(Geo g,Mat paint) {
    form(g,carbon,{{-.797f,0,.037f,.900f,.921f},{-.739f,0,.078f,.846f,.934f},
                   {-.624f,0,.090f,.801f,.927f},{-.499f,0,.112f,.768f,.916f},
                   {-.394f,0,.128f,.751f,.868f},{-.272f,0,.124f,.742f,.817f},
                   {-.131f,0,.096f,.701f,.821f},{.037f,0,.133f,.670f,.805f},
                   {.173f,0,.136f,.725f,.795f}},.39f,20);
    form(g,saddleHide,{{-.521f,0,.101f,.883f,.914f},{-.465f,0,.130f,.842f,.905f},
                       {-.411f,0,.141f,.814f,.878f},{-.354f,0,.146f,.795f,.855f},
                       {-.302f,0,.139f,.788f,.846f},{-.26885f,0,.134f,.789f,.845f},
                       {-.204f,0,.116f,.794f,.849f},{-.153f,0,.100f,.800f,.866f},
                       {-.098f,0,.085f,.813f,.914f},{-.066f,0,.071f,.862f,.955f}},.46f,24);
    form(g,paint,{{-.813f,0,.043f,1.002f,1.018f},{-.785f,0,.090f,.974f,1.029f},
                  {-.691f,0,.119f,.960f,1.015f},{-.610f,0,.128f,.947f,.995f},
                  {-.532f,0,.121f,.921f,.968f},{-.460f,0,.086f,.858f,.911f}},.36f,20);
    form(g,saddleHide,{{-.820f,0,.047f,1.018f,1.033f},{-.794f,0,.076f,1.006f,1.048f},
                       {-.727f,0,.100f,.991f,1.040f},{-.618f,0,.111f,.975f,1.017f},
                       {-.579f,0,.107f,.956f,1.001f},{-.546f,0,.092f,.942f,.971f}},.44f,20);
    form(g,basalt,{{-.786f,0,.032f,.912f,.983f},{-.717f,0,.051f,.888f,.988f},
                   {-.586f,0,.044f,.876f,.963f},{-.488f,0,.086f,.882f,.925f}});
    const V3 filler{.207f,0,1.132f};
    g.cone(filler-.007f*Up,filler+.001f*Up,.062f,.057f,cut,28);
    g.tube(filler+.001f*Up,filler+.003f*Up,.042f,black,24);
    g.tube(filler+.003f*Up,filler+.005f*Up,.033f,alloy,20);
    g.beam(filler+V3{-.015f,0,.006f},filler+V3{.022f,0,.006f},.026f,.004f,casting);
    for (int i=0;i<6;++i) {
        const V3 p=filler+V3{.050f*dir(Tau*i/6),.001f};
        g.tube(p,p+.0015f*Up,.0034f,black,6);
    }
}

// A single light guide runs across the stern and doubles back up each
// flying buttress. The braking pass follows the outside of the same lens.
V3 guide(float t) {
    if (t<.5f) return bezier({-.798f,0,.910f},{-.798f,.184f,.907f},
                               {-.640f,.150f,.892f},{-.501f,.135f,.888f},2*t);
    return bezier({-.501f,.135f,.888f},{-.453f,.134f,.892f},
                  {-.514f,.147f,.957f},{-.687f,.120f,.978f},2*t-1);
}

V3 lensPoint(float t,float h) {
    const V3 p=guide(t);
    const V3 n=unit(V3{-smooth(.19f,0,t),smooth(0,.15f,t),0});
    const V3 axis=unit(guide(sat(t+.001f))-guide(sat(t-.001f)));
    return p+.011f*n+.008f*h*unit(cross(n,axis));
}

void tailSide(Geo g,Mat paint) {
    form(g,carbon,{{-.768f,.066f,.018f,.888f,.914f},{-.697f,.096f,.032f,.852f,.914f},
                   {-.562f,.105f,.035f,.838f,.901f},{-.479f,.109f,.032f,.842f,.911f},
                   {-.395f,.103f,.024f,.826f,.862f}});
    form(g,paint,{{-.684f,.105f,.010f,.971f,.986f},{-.601f,.117f,.019f,.946f,.980f},
                  {-.533f,.121f,.024f,.919f,.955f},{-.487f,.117f,.025f,.865f,.934f},
                  {-.427f,.122f,.020f,.835f,.890f},{-.376f,.122f,.015f,.838f,.850f}});
    bend(g,black,.009f,[](float t){
        return bezier({-.792f,.074f,.988f},{-.751f,.136f,.981f},
                      {-.621f,.142f,.969f},{-.566f,.111f,.953f},t);
    },10,Up);
    bend(g,Mat{0xaa0a12,.19f,.25f,.38f},.010f,guide,32,unit(V3{0,.82f,.57f}));
    bend(g,casting,.010f,[](float t) {
        return bezier({-.651f,.083f,.821f},{-.485f,.125f,.812f},
                      {-.281f,.133f,.765f},{-.081f,.110f,.605f},t);
    });
    bend(g,carbon,.018f,[](float t) {
        return bezier({-.535f,.107f,.827f},{-.430f,.145f,.774f},
                      {-.082f,.152f,.748f},{.044f,.146f,.704f},t);
    });
    bend(g,Mat{0x814148,.64f},.0024f,[](float t) {
        return bezier({-.450f,.128f,.888f},{-.320f,.171f,.805f},
                      {-.208f,.115f,.822f},{-.120f,.094f,.853f},t);
    });
}

void carrier(Geo g,V3 plate) {
    // The axle area is occupied by the moving single-sided arm. Pick up
    // the stationary plate stay under the tail, above the tyre envelope.
    const V3 hub=plate+V3{.041f,0,.046f};
    form(g,basalt,{{hub.x-.037f,0,.072f,hub.z-.005f,hub.z+.011f},
                   {hub.x+.031f,0,.082f,hub.z-.022f,hub.z+.017f},
                   {-.844f,0,.038f,.761f,.796f},{-.670f,0,.045f,.842f,.873f}});
    g.beam(plate+.019f*ahead,hub,.069f,.013f,casting);
    g.beam(hub-.029f*ahead,hub-.037f*ahead,.069f,.009f,lit(0xeef6ff,1.2f));
    for (float sign:{-1.f,1.f}) {
        const V3 p=hub+.146f*sign*across;
        g.tube(hub,p,.008f,black,8,false);
        g.ellipsoid(p,{.015f,.046f,.013f},carbon,10,5);
        g.ellipsoid(p-.010f*ahead,{.006f,.039f,.009f},lit(0xff8826,.75f),10,4);
    }
}

void trellis(Geo g,const Frame& stem) {
    const V3 base{-.100f,.139f,.410f}, lower{-.059f,.152f,.602f}, upper{-.061f,.141f,.733f};
    const V3 neck{.434f,.062f,.911f}, knee{.342f,.142f,.717f}, node{.253f,.148f,.821f};
    form(g,casting,{{-.183f,.119f,.016f,.535f,.697f},{-.147f,.124f,.031f,.389f,.732f},
                    {-.098f,.126f,.039f,.363f,.748f},{-.048f,.126f,.036f,.384f,.721f},
                    {-.010f,.132f,.029f,.485f,.684f},{.013f,.133f,.019f,.597f,.639f}});
    g.tube(base-.139f*across,base+.032f*across,.038f,black,16);
    g.tube(base+.032f*across,base+.037f*across,.025f,alloy,12);
    g.tube(base+.037f*across,base+.039f*across,.014f,basalt,6);
    g.cone(neck,stem.point({0,.021f,-.178f}),.029f,.038f,black,12,false);
    g.tube(neck,stem.point({0,.016f,-.081f}),.018f,black,10,false);
    g.tube(lower,upper,.023f,black,10,false);
    g.tube(upper,node,.017f,black,10,false);
    g.tube(lower,node,.019f,black,10,false);
    g.tube(lower,knee,.016f,black,10,false);
    g.tube(node,knee,.014f,black,10,false);
    g.tube(knee,neck,.017f,black,10,false);
    g.tube(node,neck,.019f,black,10,false);
    g.tube(lerp(lower,knee,.59f),node,.013f,black,9,false);
    g.tube({.342f,.140f,.717f},{.292f,.159f,.595f},.021f,casting,10);
    for (V3 p:{lower,upper,node,knee}) {
        g.tube(p-.041f*across,p+.021f*across,.022f,black,10);
        g.tube(p+.021f*across,p+.024f*across,.013f,alloy,10);
        g.tube(p+.024f*across,p+.025f*across,.008f,basalt,6);
    }
    g.tube({-.331f,.135f,.751f},{-.334f,.161f,.617f},.011f,black,8);
    g.tube({-.334f,.161f,.617f},{-.188f,.124f,.701f},.010f,black,8);
    g.tube({-.347f,.156f,.614f},{-.347f,.202f,.614f},.012f,alloy,8);
}

void engine(Geo g) {
    // Cassette gearbox and sump below the forward-canted four.
    form(g,casting,{{-.120f,0,.092f,.397f,.529f},{-.067f,0,.134f,.297f,.568f},
                    {.035f,0,.165f,.268f,.597f},{.173f,0,.169f,.289f,.575f},
                    {.233f,0,.144f,.344f,.531f},{.253f,0,.107f,.405f,.481f}},.43f);
    form(g,black,{{-.105f,0,.092f,.199f,.324f},{-.023f,0,.128f,.181f,.373f},
                  {.121f,0,.126f,.201f,.359f},{.168f,0,.103f,.236f,.314f}});
    Geo bank=g.local({.139f,0,.466f},0,-.41f);
    form(bank,casting,{{-.111f,0,.136f,.030f,.183f},{-.089f,0,.166f,-.021f,.203f},
                       {.074f,0,.166f,-.017f,.201f},{.096f,0,.149f,.012f,.186f}},.46f);
    form(bank,alloy,{{-.118f,0,.134f,.188f,.266f},{-.101f,0,.181f,.165f,.278f},
                     {.090f,0,.181f,.165f,.275f},{.119f,0,.153f,.181f,.265f}},.46f);
    form(bank,black,{{-.112f,0,.161f,.253f,.303f},{-.092f,0,.184f,.245f,.324f},
                     {.091f,0,.184f,.245f,.320f},{.113f,0,.163f,.254f,.299f}},.46f);
    for (int i=0;i<4;++i) {
        const float y=(i-1.5f)*.086f;
        bank.tube({-.072f,y,.231f},{-.200f,y,.312f},.034f,basalt,10,false);
        bank.tube({-.141f,y,.275f},{-.154f,y,.283f},.036f,alloy,10,false);
        bank.tube({.081f,y,.215f},{.131f,y,.215f},.031f,casting,10);
    }
    for (float side:{-1.f,1.f}) {
        const V3 out=side*across;
        const bool clutch=side>0;
        const float radius=clutch?.110f:.083f;
        const V3 center=clutch?V3{.049f,.153f,.457f}:V3{.142f,-.154f,.444f};
        g.cone(center-.032f*out,center+.028f*out,radius+.027f,radius+.019f,black,20);
        g.cone(center+.027f*out,center+.042f*out,radius+.017f,radius,casting,24);
        g.cone(center+.042f*out,center+.061f*out,radius,.86f*radius,clutch?casting:alloy,24);
        g.torus(center+.061f*out,out,.77f*radius,.003f,black,24,5);
        g.cone(center+.061f*out,center+.067f*out,.52f*radius,.46f*radius,casting,20);
        for (int j=0;j<9;++j) {
            const V2 d=dir(Tau*j/9+.17f);
            const V3 radial{d.x,0,d.y};
            const V3 bolt=center+radial*(radius+.012f);
            g.tube(bolt+.010f*out,bolt+.040f*out,.011f,casting,8);
            g.tube(bolt+.040f*out,bolt+.044f*out,.0065f,cut,6);
            if (clutch) g.tube(bolt+.038f*out,center+.061f*out+.66f*radius*radial,.004f,casting,6,false);
        }
        const V3 pump=clutch?V3{.205f,.155f,.430f}:V3{-.016f,-.147f,.477f};
        g.cone(pump-.024f*out,pump+.045f*out,.068f,.055f,casting,14);
        g.tube(pump+.045f*out,pump+.048f*out,.041f,black,14);
        for (float z:{.038f,.128f,.167f,.238f})
            bank.beam({-.083f,.166f*side,z},{.083f,.166f*side,z},.024f,.009f,black);
    }
}

void silencers(Geo g,V3 lower) {
    bend(g,hot,.032f,[](float t){
        return bezier({-.194f,.078f,.215f},{-.353f,.087f,.271f},
                      {-.212f,.137f,.512f},{-.353f,.153f,.596f},t);
    },13,across,10);
    g.cone({-.283f,.139f,.485f},{-.356f,.154f,.613f},.037f,.055f,casting,12);
    for (int row=0;row<2;++row) {
        const V3 tip=lower+V3{.018f,-.003f,.075f}*float(row);
        const V3 root{-.334f,.153f,.561f+.058f*row};
        const V3 axis=unit(tip-root), radial=unit(cross(axis,Up)), down=cross(axis,radial);
        const auto mouth=[&](int i) {
            const V2 d=dir(Tau*i/18);
            return V3{.58f*d.x-.15f*d.y,d.x,-d.y};
        };
        // Roll the shell over the oblique opening into a dark, deep bore.
        rings(g,inox,5,18,[&](int j,int i) {
            constexpr float r[]={.025f,.034f,.035f,.034f,.032f,.028f};
            const V2 d=dir(Tau*i/18);
            if (j<3) return root+(tip-root)*(.14f*j)+r[j]*(radial*d.x+down*d.y);
            return tip+mouth(i)*r[j]-axis*(j==3?.048f:j==4?.004f:0.f);
        },false);
        rings(g,black,1,18,[&](int j,int i) {
            return tip+mouth(17-i)*.028f-axis*(.065f*(1-j));
        },false);
        for (int i=0;i<18;++i)
            g.tri(tip-.065f*axis,tip+.028f*mouth(i)-.065f*axis,tip+.028f*mouth(i+1)-.065f*axis,basalt);
        g.cone({-.289f,.145f,.521f},root+.022f*axis,.032f,.029f,hot,10);
        g.tube(root+.036f*axis,root+.044f*axis,.035f,alloy,12,false);
    }
    form(g,alloy,{{-.396f,.178f,.009f,.569f,.626f},{-.356f,.183f,.014f,.512f,.642f},
                  {-.307f,.180f,.018f,.411f,.622f},{-.273f,.177f,.018f,.349f,.578f},
                  {-.231f,.168f,.012f,.380f,.502f}},.41f);
    for (int j=0;j<4;++j)
        for (int i=0;i<3;++i) {
            const V3 p{-.266f-.022f*i-.009f*j,.199f,.434f+.029f*j+.015f*i};
            g.tube(p-.014f*across,p,.009f,black,8);
        }
}

void headers(Geo g) {
    for (float y:{.043f,.129f}) {
        const V3 port{.340f,y,.610f},elbow{.242f,.87f*y,.242f};
        bend(g,hot,.021f,[&](float t){
            return bezier(port,{.423f,y,.559f},{.299f,y,.356f},elbow,t);
        },12,across,10);
        bend(g,hot,.021f,[&](float t){
            return bezier(elbow,{.201f,.80f*y,.160f},{.152f,.72f*y,.182f},{.061f,.64f*y,.184f},t);
        },8,across,10);
        g.cone(port-.016f*ahead,port+V3{.022f,0,-.020f},.026f,.024f,alloy,10);
        g.tube({.310f,y,.380f},{.307f,y,.374f},.023f,inox,10,false);
    }
    // Bright formed guard over the under-engine expansion chamber.
    form(g,alloy,{{-.233f,.081f,.014f,.152f,.169f},{-.153f,.095f,.055f,.144f,.223f},
                  {-.021f,.108f,.059f,.141f,.288f},{.080f,.115f,.052f,.147f,.267f},
                  {.168f,.101f,.046f,.172f,.226f},{.189f,.094f,.030f,.186f,.200f}});
    bend(g,black,.005f,[](float t){
        return bezier({-.104f,.152f,.169f},{-.073f,.175f,.197f},
                      {-.010f,.171f,.244f},{.040f,.164f,.242f},t);
    },7);
}

void cooler(Geo g,Mat paint) {
    // Bow the core around the ports and leave the oil matrix below it.
    const auto face=[](float u,float v) {
        const float y=u*lerp(.148f,.202f,v);
        return V3{.350f+.108f*v-.033f*u*u,y,.302f+.451f*v};
    };
    for (int oil=0;oil<2;++oil) {
        const float low=oil?0.f:.28f, high=oil?.24f:1.f;
        const auto core=[&](float u,float v){return face(u,lerp(low,high,v));};
        skin(g,basalt,8,2,core);
        skin(g,black,8,2,[&](float u,float v){return core(u,v)-.031f*ahead;},true);
        const int count=oil?6:18;
        for (int i=0;i<=count;++i) {
            const float v=float(i)/count;
            skin(g,i==0||i==count?alloy:casting,7,1,[&](float u,float t){
                return core(u,v)+.003f*ahead+(t-.5f)*Up*(i==0||i==count?.012f:.004f);
            });
        }
        for (float v:{0.f,1.f})
            skin(g,casting,7,1,[&](float u,float t){return core(u,v)-.031f*t*ahead;},v==0);
        g.tube(core(1,0)-.015f*ahead,core(1,1)-.015f*ahead,.020f,black,9);
        for (float u:{.23f,.47f,.71f,.93f})
            g.tube(core(u,0),core(u,1),.005f,black,6,false);
    }
    bend(g,basalt,.017f,[](float t){
        return bezier({.234f,.156f,.441f},{.320f,.207f,.397f},
                      {.298f,.180f,.651f},{.393f,.189f,.684f},t);
    });
    // Swept pressure vane, with an open slot between the vane and core.
    auto wing=[](float u,float v) {
        const V3 outer=bezier({.309f,.175f,.360f},{.374f,.202f,.436f},
                              {.487f,.332f,.697f},{.458f,.290f,.726f},u);
        return outer+V3{-.106f,.012f,.017f}*(u*v)+V3{-.039f,0,0}*(v*(1-u))
                    +across*(.022f*v*(1-v));
    };
    skin(g,carbon,13,4,wing,true);
    skin(g,black,13,4,[&](float u,float v){return wing(u,v)-.009f*across;});
    for (float v:{0.f,1.f})
        skin(g,v==0?paint:casting,13,1,[&](float u,float t){return wing(u,v)-.009f*t*across;},v==1);
    skin(g,black,4,1,[&](float v,float t){return wing(0,v)-.009f*t*across;},true);
    auto lip=[&](float u,float v){
        return lerp(wing(1,v),V3{.423f-.081f*v,.178f,.752f},u)+Up*(.044f*u*(1-u));
    };
    skin(g,carbon,5,5,lip,true);
    auto underside=[&](float u,float v){
        return lip(u,v)-.009f*lerp(across,Up,smooth(0,.3f,u));
    };
    skin(g,black,5,5,underside);
    for (float v:{0.f,1.f})
        skin(g,v==0?black:carbon,5,1,[&](float u,float t){
            return lerp(lip(u,v),underside(u,v),t);
        },v==1);
    g.tube({.302f,.125f,.374f},{.302f,.178f,.374f},.014f,casting,8);
    g.tube({.416f,.190f,.743f},{.417f,.271f,.759f},.007f,black,8);
    g.ellipsoid({.417f,.276f,.760f},{.016f,.043f,.012f},carbon,12,5);
    g.ellipsoid({.429f,.276f,.760f},{.006f,.038f,.008f},lit(0xff952a,.82f),10,4);
}

// The headlight is broad below the waist and comes to a soft point at
// the top. Keep the X bridge dark between the four optical chambers.
V3 lensRim(float angle) {
    const V2 d=dir(angle);
    return {0,.111f*d.x*(1-.15f*d.y-.08f*d.y*d.y),.129f*d.y};
}

void projector(Geo lamp,Mat finish,float depth,float scale,float r,float start=0,float arc=Tau,int steps=40) {
    rings(lamp,finish,steps,7,[&](int j,int i){
        const V2 d=dir(Tau*i/7);
        const V3 p=lensRim(start+arc*j/steps);
        return (depth-r*d.y)*ahead+p*scale+unit(p)*(r*d.x);
    },arc<Tau);
}

void headlight(Geo g) {
    Geo lamp=g.local({.711f,0,.926f},0,.277f);
    rings(lamp,carbon,5,32,[](int j,int i) {
        constexpr float depth[]={-.168f,-.139f,-.083f,-.036f,-.013f,0};
        constexpr float scale[]={.51f,.79f,1.f,1.095f,1.078f,1.f};
        return depth[j]*ahead+scale[j]*lensRim(Tau*i/32);
    });
    projector(lamp,black,.002f,1.025f,.008f);
    projector(lamp,cut,.006f,.955f,.004f);
    // Two long side guides and a separate short lower arc straddle the bridge.
    const Mat guide=lit(0xd6f2ff,2.35f);
    projector(lamp,guide,.009f,.875f,.009f,-1.02f,2.55f,16);
    projector(lamp,guide,.009f,.875f,.009f,Pi-1.53f,2.55f,16);
    projector(lamp,guide,.009f,.875f,.009f,1.5f*Pi-.435f,.870f,6);
    lamp.ellipsoid({.004f,0,0},{.010f,.093f,.101f},glass(0x17212f),24,10);
    for (float sign:{-1.f,1.f}) {
        const V3 p{.014f,.056f*sign,-.004f};
        lamp.ellipsoid(p,{.009f,.033f,.045f},cut,16,7);
        lamp.ellipsoid(p+.006f*ahead,{.006f,.027f,.037f},lit(0xf2fbff,3.4f),14,6);
        for (int j=-1;j<=1;++j) {
            const V3 fin=p+V3{.012f,.012f*j,0};
            lamp.tube(fin-.026f*Up,fin+.026f*Up,.0014f,alloy,5,false);
        }
        // Fluted reflector bowls follow the inside edges of the X.
        auto bowl=[&](float u,float v) {
            const float t=2*u-1;
            const float z=lerp(.037f+.023f*t*t,.089f-.022f*t*t,v);
            return V3{.016f+.005f*std::sin(Pi*v),.058f*t,sign*z};
        };
        skin(lamp,alloy,12,3,bowl,sign<0);
        for(int j=0;j<6;++j)
            skin(lamp,lit(0xd4ebff,1.35f),2,3,[&](float u,float v) {
                return bowl(.038f+.156f*j+.14f*u,.21f+.56f*v)+(.002f+.004f*std::sin(Pi*u))*ahead;
            },sign<0);
        for (float top:{-1.f,1.f}) {
            const V3 corner{.018f,.066f*sign,.060f*top};
            const V3 root{.019f,.018f*sign,.014f*top};
            lamp.cone(root,corner,.014f,.006f,basalt,9,false);
            lamp.tube(root+.012f*ahead,corner+.006f*ahead,.0019f,Mat{0xc72228,.28f,.23f},6,false);
        }
    }
    lamp.ellipsoid({.021f,0,0},{.011f,.026f,.026f},carbon,12,6);
    lamp.tube({.031f,0,0},{.033f,0,0},.012f,black,10);
    // Short instrument hood only. The naked bike has no touring screen.
    form(g,carbon,{{.500f,0,.060f,1.014f,1.048f},{.544f,0,.100f,1.009f,1.108f},
                   {.587f,0,.111f,1.002f,1.131f},{.635f,0,.091f,1.008f,1.114f},
                   {.682f,0,.060f,1.013f,1.069f},{.694f,0,.034f,1.021f,1.045f}},.26f);
    form(g,glass(0x17212b),{{.592f,0,.064f,1.110f,1.139f},{.615f,0,.072f,1.077f,1.137f},
                           {.654f,0,.057f,1.054f,1.108f},{.686f,0,.046f,1.041f,1.066f}},.29f);
}

void fittings(Geo g) {
    g.tube({.485f,.090f,.958f},{.602f,.086f,.967f},.017f,casting,9);
    g.tube({.510f,.083f,.904f},{.615f,.092f,.906f},.013f,black,9);
    g.tube({.605f,.088f,.963f},{.605f,.113f,.963f},.010f,alloy,8);
    // Pick up the round mirrors on the fixed instrument stay, clear of
    // the path of the hands as the bars turn.
    const V3 socket{.503f,.355f,1.213f};
    bend(g,black,.0075f,[&](float t) {
        return bezier({.566f,.074f,1.073f},{.553f,.210f,1.095f},
                      {.516f,.347f,1.105f},socket,t);
    },11,Up);
    g.tube(socket-.015f*Up,socket+.009f*Up,.012f,casting,10);
    Geo mirror=g.local({.496f,.355f,1.224f},.32f,-.17f);
    mirror.cone({-.008f,0,0},{.004f,0,0},.045f,.046f,black,20);
    mirror.cone({.004f,0,0},{.015f,0,0},.046f,.024f,carbon,20);
    mirror.tube({-.009f,0,0},{-.007f,0,0},.042f,glass(0xa5c3ce),20);
}

} // namespace

void brutale(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    const Frame neck=bikeHeadstock(s);
    g.tube(neck.origin-.217f*neck.z,neck.origin-.021f*neck.z,.054f,black,16);
    g.tube({-.135f,-.111f,.730f},{-.135f,.111f,.730f},.024f,casting,12);
    form(g,hot,{{-.264f,0,.054f,.202f,.243f},{-.209f,0,.108f,.160f,.285f},
                {-.105f,0,.126f,.148f,.254f},{.068f,0,.111f,.160f,.233f}});
    engine(g);
    seatUnit(g,paint);
    headlight(g);
    carrier(g,s.plate);
    Mesh half;
    reservoir({half},paint);
    tailSide({half},paint);
    trellis({half},neck);
    silencers({half},s.tailpipe);
    headers({half});
    cooler({half},paint);
    fittings({half});
    mirrorBody(g,half);
}

void brutaleLamps(Geo g,Mat brake,bool) {
    for (float side:{-1.f,1.f}) {
        skin(g,brake,32,2,[&](float u,float v){
            V3 p=lensPoint(u,2*v-1);
            p.y*=side;
            return p;
        },side<0);
    }
}

} // namespace night

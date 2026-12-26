#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 fore{1,0,0}, out{0,1,0};
constexpr Mat enamel=lacquer(0x11151c), trim{0x1d2128,.48f,.18f}, shadow{0x090b0f,.73f};
constexpr Mat casting=steel(0x41454b,.49f), black=steel(0x282c32,.36f), satin=steel(0x76787b,.34f);
constexpr Mat polished=steel(0xc3c5c3,.23f), shield=steel(0x535458,.33f);
constexpr Mat leather{0x222127,.66f}, seam{0x696264,.54f}, wine{0x600716,.18f,.25f};

// Transverse rings, tail to nose. Each station sets X, offset, floor, crown and half width.
void form(Geo g,Mat finish,std::initializer_list<std::array<float,5>> rings,
          float fullness=.32f,int sides=16) {
    const int last=int(rings.size())-1;
    const auto point=[&](int i,int j) {
        const auto [x,y,lo,hi,w]=rings.begin()[i];
        const V2 d=dir(Tau*((j+sides)%sides)/sides);
        return V3{x,y+w*d.x*(1+fullness*d.y*d.y),
                  lerp(lo,hi,.5f+.5f*d.y*(1+fullness*d.x*d.x))};
    };
    const auto base=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for (int i=0;i<=last;++i) {
        for (int j=0;j<sides;++j) {
            const V3 arc=point(i,j+1)-point(i,j-1);
            const V3 run=point(std::min(i+1,last),j)-point(std::max(i-1,0),j);
            g.vertex(point(i,j),cross(arc,run),{float(i)/last,float(j)/sides},finish);
            if (!i) continue;
            const auto a=base+(i-1)*sides+j,b=base+(i-1)*sides+(j+1)%sides;
            g.face(a,b,a+sides);
            g.face(b,b+sides,a+sides);
        }
    }
    for (int i:{0,last}) {
        const auto start=static_cast<std::uint32_t>(g.mesh.vertices.size());
        for (int j=0;j<sides;++j)
            g.vertex(point(i,j),i?fore:-fore,dir(Tau*j/sides),finish);
        for (int j=1;j<sides-1;++j) {
            if (i) g.face(start,start+j,start+j+1);
            else g.face(start,start+j+1,start+j);
        }
    }
}

// Transport one cross section down the bend so the metal reflects continuously.
template<class Path>
void sweep(Geo g,Mat m,float radius,int count,int sides,Path path) {
    V3 radial=Up;
    for (int i=0;i<=count;++i) {
        const float t=float(i)/count;
        const V3 center=path(t);
        const V3 axis=unit(path(sat(t+.002f))-path(sat(t-.002f)));
        const V3 tangent=unit(cross(axis,radial),out);
        radial=cross(tangent,axis);
        for (int j=0;j<sides;++j) {
            const V2 d=dir(Tau*j/sides);
            const V3 n=radial*d.x+tangent*d.y;
            const auto a=g.vertex(center+radius*n,n,{t,float(j)/sides},m);
            if (!i) continue;
            const auto b=(j==sides-1)?a+1-sides:a+1;
            g.face(a-sides,b-sides,a);
            g.face(b-sides,b,a);
        }
    }
}

void stud(Geo g,V3 p,V3 axis,float r=.008f) {
    g.tube(p-.002f*axis,p+.003f*axis,r,satin,8);
    g.tube(p+.003f*axis,p+.004f*axis,.53f*r,black,6);
}

// The bright pinstripe follows the lip of the knee recess and drops to a
// horizontal paint break ahead of it. The center stripe runs under the cap.
void tankHalf(Geo g,Mat paint) {
    const auto surface=[](float u,float v) {
        const float x=lerp(-.215f,.531f,u);
        const float crown=section(x,{{-.215f,.788f},{-.167f,.851f},{-.067f,.921f},
            {.09f,.981f},{.249f,1.011f},{.368f,1.006f},{.475f,.975f},{.531f,.910f}});
        const float keel=section(x,{{-.215f,.772f},{-.11f,.740f},{.31f,.723f},
                                    {.471f,.771f},{.531f,.873f}});
        const float w=section(x,{{-.215f,.046f},{-.155f,.105f},{.027f,.178f},
                                 {.192f,.222f},{.351f,.208f},{.478f,.15f},{.531f,.033f}});
        const float crease=section(x,{{-.215f,1.26f},{-.126f,1.14f},{.043f,1.036f},
                                      {.112f,1.10f},{.147f,1.45f},{.372f,1.39f},{.531f,1.57f}});
        const float a=v<0 ? crease*(1+v) : lerp(crease,Pi,v);
        const float knee=smooth(-.22f,-.12f,x)*(1-smooth(.042f,.161f,x));
        const float hollow=knee*smooth(.00f,.23f,v)*(1-smooth(.38f,.8f,v));
        const float y=std::sin(a)*(w*(1+.15f*std::cos(a))-.036f*hollow);
        return V3{x,v==1 || v==-1?0.f:y,lerp(keel,crown,.5f+.5f*std::cos(a))};
    };
    skin(g,paint,32,10,[&](float u,float v){return surface(u,.935f*(v-1));});
    skin(g,Mat{0xe1e1d9,.25f,.34f},32,2,[&](float u,float v) {
        return surface(u,-1+.065f*v);
    });
    // Join the textured panel to the lower shell along shared sample points.
    const auto split=[](float u){return .055f+.56f*std::sin(Pi*u);};
    constexpr float cut=15.f/32;
    skin(g,Mat{0x26282d,.6f,.12f},15,6,[&](float u,float v) {
        return surface(cut*u,v*split(u));
    });
    skin(g,enamel,15,7,[&](float u,float v){return surface(cut*u,lerp(split(u),1.f,v));});
    skin(g,enamel,17,6,[&](float u,float v){return surface(lerp(cut,1.f,u),.055f*v);});
    skin(g,enamel,17,7,[&](float u,float v){return surface(lerp(cut,1.f,u),lerp(.055f,1.f,v));});
    for (float u:{0.f,1.f}) {
        const V3 center=lerp(surface(u,-1),surface(u,1),.5f);
        const auto close=[&](float start,float end,int n) {
            for (int i=0;i<n;++i) {
                const V3 a=surface(u,lerp(start,end,float(i)/n));
                const V3 b=surface(u,lerp(start,end,float(i+1)/n));
                if (u==0) g.tri(center,a,b,trim);
                else g.tri(center,b,a,trim);
            }
        };
        close(-1,-.935f,2);
        close(-.935f,0,10);
        close(0,.055f,6);
        close(.055f,1,7);
    }
    sweep(g,polished,.0029f,32,6,[&](float t){return surface(t,0)+.001f*out;});
    sweep(g,black,.0026f,32,5,[&](float t){return surface(t,-.935f)+.0015f*Up;});
}

void seats(Geo g,const Spec& s) {
    const float hip=-.19f*s.wheelbase;
    form(g,trim,{{-.854f,0,.814f,.837f,.078f},{-.81f,0,.754f,.849f,.131f},
        {-.692f,0,.705f,.837f,.148f},{-.561f,0,.635f,.798f,.157f},
        {-.457f,0,.602f,.731f,.162f},{-.323f,0,.621f,.724f,.152f},
        {-.18f,0,.674f,.762f,.101f},{-.125f,0,.698f,.746f,.063f}},.39f,20);
    const std::initializer_list<std::array<float,5>> riderSeat={{-.584f,0,.824f,.855f,.085f},{-.548f,0,.776f,.873f,.132f},
        {-.515f,0,.752f,.863f,.161f},{-.461f,0,.716f,.817f,.175f},
        {-.413f,0,.688f,.786f,.182f},{-.362f,0,.682f,.775f,.175f},
        {hip,0,.69f,s.seatHeight,.161f},{-.255f,0,.714f,.786f,.14f},
        {-.216f,0,.735f,.807f,.123f},{-.199f,0,.753f,.81f,.097f},
        {-.19f,0,.777f,.799f,.067f}};
    form(g,leather,riderSeat,.4f,24);
    // Follow the upholstery rings exactly, one panel below the seat edge.
    const V2 edge=dir(-Tau/24);
    for (float side:{-1.f,1.f}) {
        const auto welt=[&](int i) {
            const auto [x,y,lo,hi,w]=riderSeat.begin()[i];
            return V3{x,side*(y+w*edge.x*(1+.4f*edge.y*edge.y)),
                      lerp(lo,hi,.5f+.5f*edge.y*(1+.4f*edge.x*edge.x))};
        };
        const int last=int(riderSeat.size())-1;
        sweep(g,seam,.0018f,last,5,[&](float t) {
            const int i=std::min(last-1,int(t*last));
            return lerp(welt(i),welt(i+1),t*last-i);
        });
    }
    form(g,leather,{{-.813f,0,.84f,.864f,.078f},{-.796f,0,.833f,.883f,.11f},
        {-.719f,0,.824f,.888f,.137f},{-.635f,0,.814f,.887f,.143f},
        {-.579f,0,.809f,.88f,.138f},{-.548f,0,.823f,.865f,.1f}},.41f,20);
    form(g,black,{{-.861f,0,.809f,.829f,.058f},{-.825f,0,.774f,.845f,.117f},
        {-.758f,0,.742f,.843f,.147f},{-.61f,0,.681f,.808f,.165f},
        {-.471f,0,.644f,.732f,.164f},{-.429f,0,.65f,.697f,.141f}},.28f);
}

void frameHalf(Geo g) {
    sweep(g,black,.025f,14,8,[](float t) {
        return bezier({-.741f,.099f,.782f},{-.572f,.156f,.742f},
                      {-.391f,.139f,.575f},{-.128f,.102f,.505f},t);
    });
    form(g,casting,{{-.446f,.119f,.611f,.638f,.023f},{-.357f,.121f,.535f,.645f,.033f},
        {-.295f,.124f,.512f,.666f,.036f},{-.221f,.126f,.516f,.716f,.045f},
        {-.126f,.114f,.526f,.733f,.043f},{.368f,.101f,.661f,.775f,.046f},
        {.506f,.074f,.729f,.849f,.041f},{.595f,.036f,.809f,.923f,.036f}},.39f,12);
    form(g,enamel,{{-.351f,.147f,.608f,.635f,.012f},{-.299f,.15f,.568f,.661f,.02f},
        {-.188f,.149f,.532f,.7f,.038f},{-.123f,.134f,.55f,.706f,.046f},
        {-.079f,.117f,.631f,.692f,.022f}},.34f);
    form(g,satin,{{-.323f,.17f,.622f,.631f,.005f},{-.278f,.176f,.606f,.642f,.009f},
        {-.17f,.185f,.601f,.649f,.009f},{-.132f,.177f,.63f,.695f,.009f},
        {-.106f,.154f,.673f,.708f,.006f}},.21f,10);
    stud(g,{-.177f,.185f,.571f},out);
    g.cone({-.104f,.11f,.415f},{-.12f,.115f,.569f},.059f,.047f,black,12);
    g.tube({-.1f,.096f,.41f},{-.1f,.164f,.41f},.046f,casting,16);
    stud(g,{-.1f,.164f,.41f},out,.022f);
    g.tube({.345f,.091f,.628f},{.448f,.088f,.764f},.036f,black,10);
    stud(g,{.368f,.127f,.66f},out,.013f);
}

// Longitudinal crankcase. The ribs cross the split between the two case halves.
void triple(Geo g) {
    form(g,black,{{-.185f,0,.288f,.418f,.087f},{-.142f,0,.235f,.456f,.139f},
        {-.059f,0,.198f,.465f,.173f},{.254f,0,.198f,.462f,.178f},
        {.314f,0,.232f,.448f,.163f},{.359f,0,.285f,.391f,.119f}},.43f,20);
    form(g,casting,{{-.141f,0,.2f,.231f,.085f},{-.087f,0,.162f,.248f,.141f},
        {.291f,0,.162f,.245f,.147f},{.343f,0,.179f,.221f,.11f}},.43f,12);
    form(g,trim,{{-.116f,0,.397f,.59f,.105f},{-.082f,0,.366f,.649f,.139f},
        {.27f,0,.366f,.647f,.139f},{.319f,0,.398f,.596f,.117f}},.43f);
    form(g,casting,{{-.114f,0,.586f,.677f,.108f},{-.089f,0,.578f,.694f,.148f},
        {.268f,0,.578f,.695f,.148f},{.315f,0,.582f,.666f,.109f}},.4f);
    form(g,satin,{{-.095f,0,.657f,.686f,.139f},{-.076f,0,.65f,.715f,.148f},
        {.271f,0,.65f,.715f,.148f},{.305f,0,.659f,.695f,.132f}},.39f);
    g.tube({.259f,0,.333f},{.355f,0,.333f},.125f,casting,20);
    g.cone({.355f,0,.333f},{.369f,0,.333f},.121f,.106f,black,20);
    for (float side:{-1.f,1.f}) {
        for (int i=0;i<3;++i) {
            const float z=.309f+i*.016f;
            g.beam({-.071f,.177f*side,z},{.249f,.179f*side,z},.005f,.006f,polished);
            g.beam({-.071f,.14f*side,z+.177f},{.26f,.14f*side,z+.177f},.006f,.008f,satin);
        }
        for (int i=0;i<4;++i) {
            const float x=-.094f+.122f*i;
            g.tube({x,side*.145f,.631f},{x,side*.145f,.695f},.011f,shield,8);
            g.tube({x,side*.142f,.228f},{x,side*.146f,.416f},.016f,casting,8);
            stud(g,{x,side*.159f,.244f},side*out);
            stud(g,{x,side*.155f,.4f},side*out);
        }
        g.tube({-.081f,side*.144f,.677f},{.281f,side*.144f,.677f},.005f,polished,8);
        g.tube({-.073f,side*.143f,.647f},{.271f,side*.143f,.647f},.007f,black,8);
        sweep(g,black,.012f,10,7,[&](float t) {
            return bezier({.321f,side*.1f,.61f},{.38f,side*.174f,.565f},
                          {.248f,side*.174f,.198f},{.342f,side*.134f,.221f},t);
        });
    }

    for (int i=0;i<3;++i) {
        const float x=-.035f+.123f*i;
        // Three separate alloy runners turn over the top of the left intake.
        sweep(g,satin,.052f,9,12,[&](float t) {
            return bezier({x,-.094f,.675f},{x,-.181f,.687f},
                          {x,-.19f,.651f},{x,-.187f,.576f},t);
        });
        g.tube({x,-.187f,.598f},{x,-.187f,.613f},.054f,polished,12,false);
        g.tube({x,.124f,.57f},{x,.17f,.57f},.046f,black,16);
        g.tube({x,.16f,.57f},{x,.18f,.57f},.042f,satin,16,false);
        for (float offset:{-.047f,.047f}) stud(g,{x+offset,.15f,.58f},out,.007f);
    }
    form(g,shield,{{-.124f,-.162f,.466f,.487f,.032f},{-.094f,-.171f,.456f,.557f,.059f},
        {-.05f,-.181f,.456f,.605f,.064f},{.251f,-.181f,.456f,.608f,.064f},
        {.299f,-.175f,.466f,.587f,.052f},{.316f,-.164f,.501f,.556f,.033f}},.43f);
    form(g,black,{{-.073f,-.23f,.489f,.503f,.012f},{-.032f,-.24f,.485f,.568f,.012f},
        {.239f,-.241f,.485f,.568f,.012f},{.269f,-.232f,.501f,.553f,.013f}},.37f,12);
    for (int i=0;i<3;++i) {
        const float z=.51f+.017f*i;
        g.beam({.099f,-.254f,z},{.235f,-.254f,z},.005f,.005f,satin);
    }
}

// Each large header turns aft twice. A shallow satin guard sits over the
// outside of each bend, leaving part of the darker tube visible at the joins.
void exhaust(Geo g,const Spec& s) {
    for (int i=0;i<3;++i) {
        const float x=-.035f+.123f*i;
        const float y=.216f+.005f*i;
        const auto bend=[&](float t) {
            const V3 elbow{x+.035f,y,.488f},heel{x-.043f,y,.349f};
            if (t<.36f) return bezier({x,.16f,.57f},{x,.197f,.57f},
                {x+.054f,y,.566f},elbow,t/.36f);
            if (t<.68f) return bezier(elbow,{x+.024f,y,.443f},
                {x-.011f,y,.372f},heel,(t-.36f)/.32f);
            return bezier(heel,{x-.079f,y,.323f},{x-.108f,y,.331f},
                {x-.18f,.195f,.309f-.029f*i},(t-.68f)/.32f);
        };
        sweep(g,steel(0x494443,.34f),.033f,19,12,bend);
        sweep(g,shield,.0365f,14,12,[&](float t){return bend(.154f+t*.536f);});
        for (float t:{.154f,.69f}) {
            const V3 p=bend(t),axis=unit(bend(t+.01f)-bend(t-.01f));
            g.tube(p-axis*.002f,p+axis*.002f,.037f,casting,12);
        }
        for (float t:{.381f,.59f}) stud(g,bend(t)+.036f*out,out,.005f);
    }
    form(g,black,{{-.493f,0,.205f,.332f,.069f},{-.444f,0,.165f,.369f,.129f},
        {-.28f,0,.162f,.365f,.156f},{-.132f,0,.213f,.346f,.177f},
        {.067f,.149f,.219f,.307f,.066f}},.35f);
    for (int i=0;i<3;++i) {
        const float side=i==0?-1.f:1.f;
        const bool high=i==2;
        const V3 tip{s.tailpipe.x-(high?.021f:0.f),side*(s.tailpipe.y+(high?.017f:0.f)),
                     s.tailpipe.z+(high?.108f:0.f)};
        // Slash-cut cans. The rolled edge returns into a recessed, dark bore.
        const auto rim=[&](float a,float r,float depth) {
            const V2 d=dir(a);
            return tip+V3{depth-r*(.53f*d.y+.31f*side*d.x),r*d.x,r*d.y};
        };
        const auto cone=[&](float u,float v) {
            const float a=Tau*u;
            const V3 p=rim(a,.053f,0);
            const float h=high?.344f:.251f;
            const V3 q={-.139f,side*.151f+.045f*std::cos(a),h+.04f*std::sin(a)};
            return lerp(p,q,v)+V3{0,.013f*side,.005f}*std::sin(Pi*v);
        };
        skin(g,black,20,7,cone);
        for (float t:{.48f,.84f})
            skin(g,casting,20,1,[&](float u,float v) {
                const V2 d=dir(Tau*u);
                return cone(u,t+v*.017f)+V3{0,.0018f*d.x,.0018f*d.y};
            });
        const auto lip=[&](float r,float inner,float depth,float end,Mat m) {
            skin(g,m,20,1,[&](float u,float v) {
                return rim(Tau*u,lerp(r,inner,v),lerp(depth,end,v));
            },true);
        };
        lip(.053f,.049f,0,-.004f,shield);
        lip(.049f,.035f,-.004f,.007f,casting);
        lip(.035f,s.outlet,.007f,.004f,black);
        lip(s.outlet,.023f,.004f,.035f,shadow);
        g.tube(tip+.029f*fore,tip+.04f*fore,.027f,shadow,16);
    }
    g.tube({-.305f,.147f,.422f},{-.272f,.164f,.348f},.022f,black,10);
    stud(g,{-.306f,.17f,.423f},out,.016f);
}

void radiator(Geo g) {
    form(g,shadow,{{.34f,0,.317f,.646f,.149f},{.378f,0,.284f,.694f,.186f},
        {.424f,0,.281f,.687f,.191f},{.448f,0,.311f,.657f,.171f}},.44f,20);
    form(g,black,{{.304f,0,.208f,.33f,.118f},{.354f,0,.178f,.344f,.164f},
        {.418f,0,.186f,.345f,.175f},{.45f,0,.203f,.294f,.142f}},.42f);
    for (int i=0;i<22;++i) {
        const float z=.331f+.014f*i;
        const float w=.153f+.015f*std::sin(Pi*i/21);
        g.quad({.449f,-w,z},{.449f,w,z},{.45f,w,z+.004f},{.45f,-w,z+.004f},casting);
    }
    for (int i=-4;i<=4;++i) {
        const float y=.033f*i;
        g.beam({.45f,y,.32f},{.45f,y,.644f},.004f,.004f,trim);
    }
    for (float side:{-1.f,1.f}) {
        form(g,black,{{.317f,.152f*side,.645f,.702f,.024f},{.359f,.152f*side,.579f,.723f,.049f},
            {.405f,.151f*side,.478f,.725f,.059f},{.446f,.156f*side,.61f,.698f,.053f},
            {.47f,.156f*side,.649f,.683f,.038f}},.4f,12);
        // Open waist behind the tall cheek exposes the core.
        form(g,casting,{{.349f,.17f*side,.289f,.382f,.021f},{.388f,.178f*side,.267f,.452f,.029f},
            {.427f,.184f*side,.305f,.638f,.032f},{.455f,.179f*side,.331f,.663f,.028f},
            {.462f,.174f*side,.383f,.607f,.017f}},.33f,12);
        stud(g,{.434f,.213f*side,.607f},side*out);
        stud(g,{.394f,.206f*side,.331f},side*out);
        sweep(g,trim,.017f,9,8,[&](float t) {
            return bezier({.368f,.122f*side,.686f},{.334f,.162f*side,.734f},
                          {.301f,.16f*side,.678f},{.297f,.128f*side,.631f},t);
        });
    }
}

void headlight(Geo g,const Spec& s) {
    Geo lamp=g.local(s.head,0,-.046f);
    lamp.cone({-.125f,0,0},{-.081f,0,0},.031f,.073f,trim,20);
    lamp.cone({-.081f,0,0},{-.023f,0,0},.073f,.081f,black,24,false);
    lamp.cone({-.023f,0,0},{-.009f,0,0},.081f,.079f,casting,32);
    lamp.tube({-.01f,0,0},{-.007f,0,0},.073f,glass(0x253039),32);
    lamp.torus({-.008f,0,0},fore,.073f,.0025f,satin,32,6);
    // Fluted reflectors fill both lobes behind the open-bottom light guide.
    for (float h:{-1.f,1.f}) {
        const auto bowl=[&](float u,float v) {
            const float t=2*u-1;
            const float z=lerp(.009f+.010f*t*t,.055f-.027f*t*t,v);
            const float rise=2*v-1;
            return V3{-.006f+.004f*(t*t+rise*rise),.049f*t,h*z};
        };
        skin(lamp,satin,12,4,bowl,h<0);
        for(int i=0;i<6;++i) {
            skin(lamp,polished,3,4,[&](float u,float v) {
                return bowl((i+.03f+.94f*u)/6,v)+(.001f+.0015f*std::sin(Pi*u))*fore;
            },h<0);
        }
        skin(lamp,h>0?lit(0xf4faff,3.2f):glass(0x72838e),10,3,[&](float u,float v) {
            return bowl(.105f+.79f*u,.23f+.52f*v)+.0035f*fore;
        },h<0);
    }
    constexpr Mat led=lit(0xf4fbff,5.2f);
    skin(lamp,led,36,2,[](float u,float v) {
        const V2 d=dir(lerp(-.692f,Pi+.692f,u))*(.056f+.012f*v);
        return V3{.001f-.002f*v,d.x,d.y};
    },true);
    for (float h:{-1.f,1.f})
        lamp.cone({0,h*.009f,-.003f},{0,h*.06f,.012f},.004f,.009f,led,8);
    lamp.cone({-.007f,0,0},{.003f,0,0},.017f,.014f,black,12);
    lamp.tri({.004f,0,-.012f},{.004f,.011f,.007f},{.004f,-.011f,.007f},satin);
    lamp.tri({.005f,0,-.009f},{.005f,.008f,.005f},{.005f,-.008f,.005f},enamel);
    g.tube({.633f,.089f,.835f},{.694f,.091f,.869f},.023f,black,10);
    g.tube({.598f,.112f,.932f},{.596f,.208f,.924f},.008f,trim,8);
    g.ellipsoid({.597f,.212f,.924f},{.019f,.045f,.015f},trim,12,6);
    g.ellipsoid({.608f,.219f,.925f},{.011f,.034f,.009f},glass(0xd6d8d9),12,5);
    g.ellipsoid({.617f,.225f,.925f},{.004f,.02f,.005f},lit(0xffb655,.6f),10,4);
}

void flyscreen(Geo g) {
    const auto point=[](float u,float v) {
        return V3{.773f-.096f*u+.008f*std::sin(Pi*u)-.042f*v*v,
                  v*(.136f-.035f*u-.024f*u*u),
                  .952f+.066f*u+.022f*v*v*(1-1.6f*u)};
    };
    skin(g,enamel,10,8,point,true);
    skin(g,trim,10,8,[&](float u,float v){return point(u,v)-.008f*fore;});
    skin(g,black,10,1,[&](float u,float v){return point(u,1)-v*.008f*fore;},true);
    for (float u:{0.f,1.f})
        skin(g,black,8,1,[&](float v,float t){return point(u,v)-t*.008f*fore;},u==0);
    sweep(g,casting,.007f,9,6,[&](float t){return point(.2f+.61f*t,.689f);});
    for (float t:{.29f,.71f}) {
        const V3 p=point(t,.689f);
        g.tube({.613f,.091f,.936f},p,.011f,black,8);
        stud(g,p+.006f*fore,unit(fore+Up),.006f);
    }
}

void mirror(Geo g,const Spec& s) {
    // The fixed stay clears the rotating grip and lever.
    const V3 base=bikeHeadstock(s).point({.037f,.072f,-.026f});
    const V3 neck{.398f,.407f,1.176f};
    g.tube(base-.047f*out,base+.068f*out,.014f,black,10);
    sweep(g,black,.008f,12,7,[&](float t) {
        return bezier(base+.061f*out,{.604f,.248f,1.054f},{.424f,.4f,1.082f},neck,t);
    });
    g.tube(neck-.019f*Up,neck+.012f*Up,.009f,casting,10);
    Geo pod=g.local(neck+V3{0,-.006f,.024f},.32f,-.16f,.14f);
    form(pod,trim,{{-.011f,0,-.035f,.033f,.055f},{-.004f,0,-.038f,.036f,.06f},
        {.01f,0,-.033f,.031f,.053f},{.02f,0,-.02f,.019f,.035f},
        {.023f,0,-.009f,.008f,.019f}},.35f,16);
    pod.ellipsoid({-.011f,0,0},{.0024f,.052f,.031f},glass(0xb1c7d3),16,6);
}

// The rear light wraps forward and down over the two corners of the undertray.
V3 lens(float t,float v) {
    const float bend=t*t;
    return {-.875f+.049f*bend+.044f*bend*bend-.007f*v,
            .128f*t,.826f-.026f*bend-.032f*bend*bend+v*(.018f-.009f*bend)};
}

void tailHalf(Geo g) {
    skin(g,wine,18,4,[](float t,float v){return lens(t,2*v-1);},true);
    for (float h:{-1.f,1.f}) {
        skin(g,wine,18,1,[&](float t,float v){return lens(t,h)+.045f*v*fore;},h>0);
        sweep(g,h>0?black:trim,.003f,18,5,[&](float t){return lens(t,h);});
    }
    skin(g,wine,2,1,[](float t,float v){return lens(1,2*t-1)+.045f*v*fore;});
}

void carrier(Geo g,V3 plate) {
    // A single stay on the shaft side leaves the right wheel face open.
    const V3 anchor{-.858f,-.173f,.356f},top=plate+V3{.065f,-.1f,.083f};
    g.beam(anchor,top,.019f,.025f,black);
    g.beam(anchor+.057f*fore,top+.039f*fore,.018f,.022f,casting);
    g.beam(top,top+.062f*fore,.02f,.024f,black);
    stud(g,anchor,-out,.014f);
    form(g,trim,{{plate.x+.019f,0,.455f,.564f,.103f},{-1.161f,0,.486f,.581f,.116f},
        {-1.128f,0,.56f,.609f,.122f},{-1.09f,0,.615f,.642f,.11f},
        {-1.038f,0,.666f,.675f,.084f}},.37f,16);
    g.tube({-1.125f,-.162f,.579f},{-1.125f,.162f,.579f},.008f,black,8);
    for (float side:{-1.f,1.f}) {
        g.ellipsoid({-1.125f,side*.17f,.579f},{.016f,.035f,.014f},trim,12,5);
        g.ellipsoid({-1.136f,side*.17f,.579f},{.008f,.031f,.009f},glass(0xd6d8d9),12,5);
    }
    g.ellipsoid({-1.157f,0,.569f},{.016f,.052f,.018f},trim,14,6);
    g.ellipsoid({-1.17f,0,.569f},{.006f,.046f,.012f},wine,14,6);
}

} // namespace

void rocket(Geo g,const Spec& s) {
    seats(g,s);
    triple(g);
    exhaust(g,s);
    radiator(g);
    carrier(g,s.plate);
    g.tube({.278f,0,.993f},{.278f,0,1.016f},.058f,black,28);
    g.cone({.278f,0,1.016f},{.278f,0,1.024f},.055f,.048f,polished,28);
    g.tube({.278f,0,1.024f},{.278f,0,1.026f},.037f,satin,24);
    g.beam({.276f,-.014f,1.026f},{.276f,.014f,1.026f},.006f,.003f,black);
    const Frame stem=bikeHeadstock(s);
    g.tube(stem.point({0,0,-.194f}),stem.origin,.059f,black,16);
    Mesh half;
    tankHalf({half},lacquer(s.color));
    frameHalf({half});
    tailHalf({half});
    headlight({half},s);
    flyscreen({half});
    mirror({half},s);
    mirrorBody(g,half);
}

void rocketLamps(Geo g,Mat brake,bool) {
    for (float side:{-1.f,1.f}) {
        skin(g,brake,18,2,[&](float u,float v) {
            V3 p=lens(.99f*u,1.34f*v-.67f)-.002f*fore;
            p.y*=side;
            return p;
        },side>0);
    }
}

} // namespace night

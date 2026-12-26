#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 ahead{1,0,0},out{0,1,0};
constexpr Mat blue=lacquer(0x123BAB), navy=lacquer(0x0A1A54), pearl=lacquer(0xF5F6F4);
constexpr Mat trim{0x191D24,.39f,.14f}, well{0x07090C,.68f}, hide{0x24252B,.64f,.03f};
constexpr Mat spar=steel(0x37393C,.42f), satin=steel(0x888A89,.34f), nickel=steel(0xC9CCCD,.22f);
constexpr Mat bronze=steel(0x686059,.44f), titanium=steel(0xBDB3A3,.35f), ruby{0x920A14,.15f,.33f};

void screw(Geo g,V3 p,V3 n,float r=.006f) {
    g.tube(p-.003f*n,p+.002f*n,r,satin,8);
    g.tube(p+.002f*n,p+.003f*n,.48f*r,well,6);
}

// A continuous section from the underside to the crown. The graphics use
// the same angular coordinate as the lacquer, even across the knee scallops.
V3 contour(float x,float v,V3 dims,float lift=0) {
    const V2 a=dir(Pi*(v-.5f));
    const float y=(v==0 || v==1)?0.f:a.x*(1.f+.31f*a.y*a.y);
    return {x,(dims.x+lift)*y,.5f*(dims.y+dims.z)+(.5f*(dims.z-dims.y)+lift)*a.y};
}

template<class Profile>
void hull(Geo g,Mat m,float from,float to,int steps,int arcs,Profile profile) {
    const auto face=[&](float u,float v) {
        const float x=lerp(from,to,u);
        return contour(x,v,profile(x));
    };
    skin(g,m,steps,arcs,face,true);
    for(float u:{0.f,1.f}) {
        const V3 hub=lerp(face(u,0),face(u,1),.5f);
        for(int i=0;i<arcs;++i) {
            const V3 a=face(u,float(i)/arcs),b=face(u,float(i+1)/arcs);
            if(u>0) g.tri(hub,a,b,m);
            else g.tri(hub,b,a,m);
        }
    }
}

V3 tank(float x) {
    return {
        section(x,{{-.176f,.071f},{-.10f,.121f},{.035f,.184f},{.135f,.191f},{.29f,.157f},{.422f,.058f}}),
        section(x,{{-.176f,.775f},{-.113f,.666f},{.05f,.698f},{.28f,.797f},{.422f,.869f}}),
        section(x,{{-.176f,.823f},{-.135f,.895f},{-.051f,.94f},{.066f,.953f},{.24f,.937f},{.422f,.891f}})
    };
}

V3 tail(float x) {
    return {
        section(x,{{-.84f,.035f},{-.75f,.097f},{-.61f,.127f},{-.475f,.139f},{-.25f,.112f},{-.09f,.091f}}),
        section(x,{{-.84f,.999f},{-.755f,.943f},{-.628f,.82f},{-.487f,.743f},{-.25f,.721f},{-.09f,.679f}}),
        section(x,{{-.84f,1.008f},{-.635f,.973f},{-.549f,.944f},{-.483f,.851f},{-.265f,.805f},{-.09f,.789f}})
    };
}

void coachwork(Geo g,Mat red) {
    hull(g,red,-.176f,.422f,30,16,tank);
    hull(g,red,-.84f,-.09f,32,14,tail);
    const auto flash=[&](Mat m,float low,float high) {
        skin(g,m,19,2,[&](float u,float v){
            const float x=lerp(-.163f,.305f,u);
            const float a=lerp(.604f,.441f,u)+lerp(low,high,v)*(1.f-.58f*u*u);
            return contour(x,a,tank(x),.002f);
        },true);
        skin(g,m,15,2,[&](float u,float v){
            const float x=lerp(-.818f,-.512f,u);
            const float a=.667f-.114f*u+lerp(low,high,v)*(1.55f+.61f*u);
            return contour(x,a,tail(x),.0018f);
        },true);
    };
    flash(pearl,-.095f,-.034f);
    flash(navy,-.034f,.035f);
    flash(blue,.035f,.073f);
    flash(pearl,.073f,.085f);
    for(int i=0;i<3;++i) {
        skin(g,well,3,1,[&](float u,float v){
            const float x=.298f+.029f*i+.028f*u+.017f*v*(1.f-.77f*u);
            return contour(x,.773f-.188f*u,tank(x),.002f);
        },true);
    }
    // The seat has a shallow pocket at the rider's hip and a steep rear stop.
    hull(g,hide,-.536f,-.146f,23,10,[](float x)->V3 {
        return {
            section(x,{{-.536f,.072f},{-.459f,.149f},{-.326f,.138f},{-.146f,.084f}}),
            section(x,{{-.536f,.85f},{-.43f,.805f},{-.27645f,.786f},{-.146f,.794f}}),
            section(x,{{-.536f,.894f},{-.432f,.864f},{-.27645f,.83f},{-.146f,.844f}})
        };
    });
    hull(g,hide,-.793f,-.51f,15,9,[](float x)->V3 {
        return {
            section(x,{{-.793f,.043f},{-.702f,.096f},{-.575f,.115f},{-.51f,.083f}}),
            section(x,{{-.793f,.991f},{-.597f,.95f},{-.51f,.89f}}),
            section(x,{{-.793f,1.006f},{-.75f,1.009f},{-.583f,.985f},{-.545f,.979f},{-.51f,.933f}})
        };
    });
    hull(g,trim,-.773f,-.106f,16,7,[](float x)->V3 {
        return {section(x,{{-.773f,.046f},{-.57f,.113f},{-.106f,.084f}}),
                section(x,{{-.773f,.94f},{-.57f,.764f},{-.431f,.697f},{-.106f,.647f}}),
                section(x,{{-.773f,.955f},{-.57f,.834f},{-.431f,.766f},{-.106f,.734f}})};
    });
}

V3 lens(float u,float v) {
    return {-.814f+.076f*u*u-.016f*v,.093f*u,
            .961f-.018f*u*u+.034f*v*(1.f-.62f*u*u)};
}

void rear(Geo g,const Spec& s) {
    skin(g,ruby,14,3,[](float u,float v){return lens(u,1.22f*v-.61f)+.003f*ahead;},true);
    skin(g,trim,12,2,[](float u,float t){
        return lerp(lens(u,.61f)+.003f*ahead,V3{-.832f+.097f*u*u,.093f*u,1.002f-.034f*u*u},t);
    },true);
    for(float v:{-.61f,.61f}) {
        skin(g,trim,14,1,[&](float u,float t){
            return lens(u,v)+lerp(.003f,.058f,t)*ahead+.012f*t*Up;
        },v>0);
    }
    // An open triangulated hanger keeps the indicators above the plate.
    const V3 lug=s.plate+V3{.029f,.038f,.056f};
    g.beam({-.702f,.047f,.894f},lug,.022f,.032f,trim);
    g.beam({-.788f,.035f,.921f},lug,.021f,.025f,trim);
    g.beam(lug,s.plate+V3{.027f,.051f,-.028f},.024f,.015f,spar);
    g.tube(lug,lug+.078f*out,.009f,trim,8);
    const V3 signal=lug+V3{-.006f,.093f,.003f};
    g.ellipsoid(signal,{.019f,.043f,.016f},trim,10,5);
    g.ellipsoid(signal-.009f*ahead,{.012f,.037f,.011f},glass(0xB6A08A),10,4);
    g.tube(signal-.020f*ahead-.018f*out,signal-.020f*ahead+.021f*out,.004f,Mat{0xF78918,.25f,.23f},6);
}

void chassis(Geo g) {
    // Cast beam from the open steering head to the pivot. A second web
    // turns under the airbox and leaves the clutch cover in the clear.
    const auto beam=[](float u,float v) {
        const V3 upper=bezier({-.175f,.143f,.547f},{-.082f,.171f,.767f},
                              {.229f,.175f,.743f},{.477f,.04f,.961f},u);
        const V3 lower=bezier({-.091f,.15f,.474f},{-.054f,.166f,.649f},
                              {.318f,.185f,.668f},{.517f,.042f,.838f},u);
        return lerp(upper,lower,v)+.011f*v*(1-v)*out;
    };
    skin(g,spar,13,3,beam);
    for(float v:{0.f,1.f}) {
        skin(g,trim,13,1,[&](float u,float t){return beam(u,v)-.041f*t*out;},v==0);
    }
    g.cone({-.118f,.139f,.357f},{-.126f,.142f,.55f},.044f,.056f,spar,10);
    g.tube({-.1f,.103f,.41f},{-.1f,.171f,.41f},.036f,spar,14);
    screw(g,{-.10f,.172f,.41f},out,.021f);
    g.tube({-.138f,.133f,.555f},{-.409f,.106f,.746f},.016f,spar,8);
    g.tube({-.409f,.106f,.746f},{-.086f,.126f,.641f},.017f,spar,8);
    g.tube({-.128f,.135f,.613f},{-.642f,.084f,.854f},.019f,spar,8);
    g.tube({-.21f,.123f,.678f},{-.237f,.123f,.603f},.009f,spar,8);
    g.tube({-.209f,.131f,.629f},{-.209f,.131f,.663f},.024f,Mat{0xDED6BC,.45f},10);
    g.tube({-.209f,.131f,.663f},{-.209f,.131f,.671f},.026f,trim,10);
    for(const V3 p:{V3{-.143f,.194f,.554f},V3{-.081f,.174f,.586f},V3{.161f,.172f,.686f}})
        screw(g,p,out,.011f);
}

void radiator(Geo g) {
    // Curved water radiator, lower oil core and two return hoses.
    const auto core=[](float u,float v) {
        return V3{.368f+.098f*v-.044f*u*u,u*(.158f+.05f*v),.376f+.303f*v};
    };
    skin(g,well,10,4,core);
    for(int i=0;i<23;++i) {
        skin(g,steel(0x54575B,.54f),6,1,[&](float u,float v){
            return core(u,(i+.45f*v)/23)+.002f*ahead;
        });
    }
    for(float v:{0.f,1.f})
        skin(g,spar,9,1,[&](float u,float t){return core(u,v)-.041f*t*ahead;},v==0);
    g.tube(core(1,0),core(1,1),.017f,spar,8);
    g.tube(core(1,.81f),{.202f,.165f,.591f},.015f,rubber(),8);
    g.tube(core(1,.09f),{.134f,.172f,.401f},.014f,rubber(),8);
    g.quad({.334f,0,.209f},{.303f,.134f,.209f},{.315f,.139f,.337f},{.351f,0,.337f},trim);
    for(int i=0;i<8;++i) {
        const V3 a{.338f+.002f*i,0,.218f+.015f*i};
        g.tube(a,a+V3{-.032f,.136f,0},.003f,satin,5,false);
    }
}

void engine(Geo g) {
    const V3 axis{.301f,0,.954f};
    const V3 crank{.091f,0,.466f};
    const auto bank=[&](float a,float b,float r,Mat m) {
        const V3 center=crank+.5f*(a+b)*axis;
        g.local(center,0,-.306f).ellipsoid({},{r,.202f,.62f*(b-a)},m,14,7);
    };
    g.tube(crank-.172f*out,crank+.172f*out,.125f,spar,18);
    g.tube({-.019f,-.167f,.471f},{-.019f,.164f,.471f},.113f,bronze,18);
    bank(.018f,.226f,.114f,bronze);
    bank(.165f,.281f,.139f,spar);
    bank(.246f,.309f,.131f,trim);
    for(float x:{.11f,.218f}) g.tube({x,-.17f,.719f},{x,.17f,.719f},.04f,spar,10);
    g.ellipsoid({.084f,0,.34f},{.152f,.154f,.111f},spar,12,7);
    // The clutch and alternator are on opposite ends of different shafts.
    for(float side:{-1.f,1.f}) {
        const V3 n=side*out;
        const bool right=side>0;
        const V3 p=right?V3{-.006f,.156f,.488f}:V3{.091f,-.162f,.466f};
        const float radius=right?.107f:.093f;
        g.cone(p,p+.027f*n,radius+.008f,radius+.003f,spar,20);
        g.cone(p+.027f*n,p+.046f*n,radius,.82f*radius,bronze,20);
        g.cone(p+.046f*n,p+.058f*n,radius*.82f,.32f*radius,steel(0x4D4945,.39f),20);
        g.tube(p+.058f*n,p+.061f*n,.32f*radius,bronze,16);
        for(int i=0;i<10;++i) {
            const V2 a=dir(.19f+Tau*i/10);
            const V3 d{a.x,0,a.y};
            const V3 boss=p+(radius+.005f)*d;
            g.tube(boss,boss+.029f*n,.011f,spar,7);
            screw(g,boss+.029f*n,n,.0065f);
            if(i%2==0) g.tube(p+.037f*d+.057f*n,p+.083f*d+.046f*n,.0024f,spar,5,false);
        }
    }
    const V3 pump{.12f,.162f,.417f};
    g.cone(pump,pump+.049f*out,.055f,.042f,spar,14);
    g.tube(pump+.049f*out,pump+.056f*out,.022f,satin,12);
    screw(g,pump+.056f*out,out,.012f);
}

void headers(Geo g) {
    // Two ports per side of the crank centerline feed a collector underneath.
    for(float y:{.043f,.129f}) {
        const auto bend=[&](float u,float v) {
            const auto path=[&](float t) {
                return bezier({.23f,y,.642f},{.361f,y,.574f},
                              {.317f,.88f*y,.198f},{.097f,.76f*y,.207f},t);
            };
            const V3 tangent=unit(path(sat(u+.001f))-path(sat(u-.001f)));
            const V3 up=unit(cross(tangent,out));
            const V2 d=dir(v*Tau);
            return path(u)+.0215f*(d.x*cross(up,tangent)+d.y*up);
        };
        skin(g,steel(0x94795D,.36f),12,8,bend,true);
        g.cone({.10f,.76f*y,.207f},{-.05f,.059f,.202f},.022f,.032f,titanium,9);
    }
    g.cone({-.033f,.059f,.202f},{-.135f,0,.211f},.033f,.048f,bronze,10);
}

void silencer(Geo g,const Spec& s) {
    g.ellipsoid({-.147f,0,.219f},{.162f,.128f,.066f},bronze,14,6);
    const V3 foot{-.523f,.215f,.383f};
    const auto link=[&](float u,float v) {
        const auto path=[&](float t) {
            return bezier({-.191f,.087f,.222f},{-.317f,.244f,.312f},
                          {-.446f,.203f,.302f},foot,t);
        };
        const V3 axis=unit(path(sat(u+.002f))-path(sat(u-.002f)));
        const V3 side=unit(cross(axis,Up));
        const V2 d=dir(v*Tau);
        return path(u)+.037f*(side*d.x+cross(axis,side)*d.y);
    };
    skin(g,titanium,14,10,link,true);
    const V3 tip=s.tailpipe;
    const V3 axis=unit(tip-foot), transverse=unit(cross(axis,Up));
    const V3 height=cross(axis,transverse);
    // A pressed triangular end cap, rolled seams and the recessed outlet.
    const auto point=[&](float u,float v,float radius) {
        const V2 a=dir(Tau*v);
        const float r=radius*(1.f+.094f*std::sin(3*Tau*v));
        return lerp(foot,tip,u)+r*(.89f*a.x*transverse+1.13f*a.y*height);
    };
    const auto band=[&](float a,float b,float ra,float rb,Mat m) {
        skin(g,m,1,24,[&](float u,float v){return point(lerp(a,b,u),v,lerp(ra,rb,u));},true);
    };
    band(-.06f,.024f,.036f,.088f,satin);
    band(.024f,.045f,.088f,.088f,bronze);
    band(.045f,.837f,.088f,.093f,titanium);
    band(.837f,.85f,.093f,.094f,nickel);
    band(.85f,.983f,.094f,.077f,titanium);
    band(.983f,1,.077f,.068f,nickel);
    band(1,.994f,.068f,.043f,trim);
    band(.994f,1,.043f,s.outlet,bronze);
    band(1,.905f,s.outlet,.035f,well);
    g.tube(tip-.047f*axis,tip-.044f*axis,.047f,well,18);
    g.tube({-.414f,.097f,.729f},{-.563f,.174f,.535f},.013f,spar,8);
    g.tube({-.296f,.104f,.681f},{-.563f,.174f,.535f},.011f,spar,8);
    g.cone({-.563f,.159f,.535f},{-.563f,.228f,.535f},.028f,.021f,satin,8);
    screw(g,{-.563f,.228f,.535f},out,.012f);
}

// The right fairing is split at the radiator exits. Adjacent graphics share
// their boundary curves, so there is only one painted surface at each seam.
V3 flank(V2 p) {
    const float w=section(p.y,{{.13f,.141f},{.24f,.194f},{.36f,.213f},{.55f,.24f},
                               {.672f,.249f},{.743f,.233f},{.85f,.202f}});
    const float tuck=.061f*smooth(.102f,-.364f,p.x)+.022f*smooth(.48f,.773f,p.x);
    return {p.x,w-tuck,p.y};
}

void fairing(Geo g,Mat red) {
    const auto panel=[&](Mat m,V2 a,V2 b,V2 c,V2 d,int n=5,int k=3) {
        skin(g,m,n,k,[&](float u,float v){return flank(lerp(lerp(a,b,u),lerp(d,c,u),v));});
    };
    const auto lip=[&](V2 a,V2 b,float depth,Mat m) {
        skin(g,m,6,2,[&](float u,float v){
            return flank(lerp(a,b,u))-depth*v*out;
        });
    };
    // Belly pan with paired hot-air slots and a cutback for the link pipe.
    panel(red,{-.325f,.195f},{.417f,.195f},{.417f,.13f},{-.388f,.131f},12);
    panel(red,{.041f,.369f},{.181f,.359f},{.242f,.195f},{-.325f,.195f},11,5);
    panel(red,{.181f,.359f},{.215f,.354f},{.279f,.195f},{.242f,.195f},2);
    panel(red,{.267f,.346f},{.291f,.342f},{.342f,.195f},{.32f,.195f},2);
    panel(red,{.343f,.334f},{.417f,.322f},{.417f,.195f},{.376f,.195f},3);
    panel(red,{.207f,.405f},{.417f,.364f},{.417f,.322f},{.181f,.359f},9,2);
    lip({.215f,.354f},{.279f,.195f},.037f,red);
    lip({.32f,.195f},{.267f,.346f},.041f,trim);
    lip({.291f,.342f},{.342f,.195f},.037f,red);
    lip({.376f,.195f},{.343f,.334f},.041f,trim);
    skin(g,red,10,3,[](float u,float v) {
        V3 p=flank(lerp(V2{-.388f,.131f},V2{.417f,.13f},u));
        p.y*=1-v;
        return p;
    });
    lip({.417f,.13f},{.417f,.364f},.082f,red);
    lip({-.325f,.195f},{.041f,.369f},.033f,trim);
    // The aft edge of the upper panel folds around a triangular exit.
    panel(red,{.076f,.623f},{.175f,.713f},{.314f,.605f},{.258f,.541f});
    panel(red,{.076f,.623f},{.258f,.541f},{.311f,.471f},{.207f,.405f});
    panel(red,{.311f,.471f},{.485f,.525f},{.417f,.364f},{.207f,.405f});
    lip({.207f,.405f},{.076f,.623f},.05f,red);
    lip({.258f,.541f},{.314f,.605f},.049f,trim);
    lip({.311f,.471f},{.258f,.541f},.049f,trim);
    panel(pearl,{.175f,.713f},{.252f,.725f},{.369f,.617f},{.314f,.605f});
    panel(pearl,{.348f,.531f},{.518f,.57f},{.485f,.525f},{.311f,.471f});
    panel(navy,{.39f,.583f},{.575f,.625f},{.518f,.57f},{.348f,.531f});
    panel(blue,{.252f,.725f},{.589f,.784f},{.575f,.625f},{.369f,.617f},10,5);
    panel(blue,{.216f,.746f},{.589f,.784f},{.252f,.725f},{.175f,.713f},9,2);
    lip({.369f,.617f},{.575f,.625f},.07f,navy);
    lip({.417f,.364f},{.575f,.625f},.074f,blue);
    lip({.216f,.746f},{.589f,.784f},.051f,trim);
    // Three short gills below the trailing end of the white chevron.
    for(int i=0;i<3;++i) {
        const V2 a{.102f+.023f*i,.63f+.014f*i};
        skin(g,well,3,1,[&](float u,float v){
            return flank(a+V2{.064f*u,.009f*u+.009f*v*(1.f-.72f*u)})+.002f*out;
        },true);
    }
    for(const V2 p:{V2{-.116f,.253f},V2{.252f,.382f},V2{.315f,.455f},V2{.118f,.604f},V2{.479f,.739f}})
        screw(g,flank(p),out,.007f);
}

V3 brow(float u) {
    return {.830f-.033f*u-.151f*u*u,.04f+.196f*u,.757f+.095f*u};
}
V3 eyelid(float u) {
    return {.826f-.033f*u-.147f*u*u,.04f+.196f*u,.716f+.039f*u+.096f*u*u};
}
V3 chin(float u) {
    return {.807f-.153f*u*u,.04f+.196f*u,.691f+.082f*u*u};
}

V3 screenBase(float u) {
    return {.755f-.198f*u*u,.166f*u,.94f+.074f*u*u};
}

void lights(Geo g) {
    const auto optics=[](float u,float v) {
        return lerp(eyelid(u),brow(u),v)+.002f*std::sin(Pi*v)*ahead;
    };
    skin(g,glass(0x112039,.37f),16,4,optics);
    skin(g,nickel,14,1,[&](float u,float v){return optics(u,.04f+.056f*v)+.001f*ahead;});
    for(float t:{.225f,.505f}) {
        const auto rim=[&](float v,float scale) {
            const V2 a=dir(Tau*v);
            const float u=t+.125f*scale*a.x*(1.f+.50f*a.y*a.y);
            const float h=.48f+.379f*scale*a.y*(1.f+.48f*a.x*a.x);
            return optics(u,h);
        };
        skin(g,nickel,16,1,[&](float u,float v){return rim(u,1.f-.19f*v)+ahead*(.002f+.005f*v);});
        skin(g,spar,16,1,[&](float u,float v){return rim(u,.81f-.10f*v)+ahead*(.007f-.003f*v);});
        skin(g,lit(0xDAECFF,3.8f),16,2,[&](float u,float v){
            return rim(u,.71f-.49f*v)+ahead*(.004f+.006f*v);
        });
        const V3 center=optics(t,.48f)+.009f*ahead;
        const V3 axis=unit(V3{.196f,.033f+.298f*t,0});
        g.local(Frame{center,axis,cross(Up,axis),Up}).ellipsoid({},{.006f,.012f,.010f},lit(0xFFF8E7,6.5f),12,4);
    }
    skin(g,lit(0xD8EDFF,3.9f),16,1,[&](float u,float v){
        return optics(.043f+.812f*u,.885f+.083f*v)+.0022f*ahead;
    });
}

void nose(Geo g,Mat red) {
    lights(g);
    // The red shoulders sweep around the white number field. A separate
    // throat tapers back from the trapezoidal intake between the headlights.
    const auto top=[](float u,float v) {
        const V3 a=brow(u);
        const V3 b=screenBase(.37f+.63f*u);
        return bezier(a,a+V3{-.013f,.019f*(1.f-u),.064f},
                      b+V3{.059f,.034f*u,-.063f},b,v);
    };
    const auto stripe=[&](Mat m,float start,float end,int n) {
        skin(g,m,n,11,[&](float u,float v){
            const float t=lerp(start,end,u);
            return top(t+.13f*std::sin(Pi*v)*t*(1-t),v);
        });
    };
    stripe(pearl,0,.29f,5);
    stripe(blue,.29f,.416f,3);
    stripe(pearl,.416f,.442f,1);
    stripe(red,.442f,1,9);
    const auto throat=[&](float t) {
        if(t<.34f) return lerp(chin(0),brow(0),t/.34f);
        return top(0,.56f*(t-.34f)/.66f);
    };
    const auto duct=[&](float u,float v) {
        V3 p=throat(u);
        p.x-=.145f*v;
        p.y*=1.f-.24f*v;
        p.z=lerp(p.z,.804f,.38f*v);
        return p;
    };
    skin(g,trim,12,3,duct);
    for(float u:{0.f,1.f}) {
        skin(g,well,4,3,[&](float t,float v){
            V3 p=duct(u,v);
            p.y*=t;
            return p;
        },u>0);
    }
    skin(g,well,2,8,[&](float u,float v){V3 p=duct(v,1);p.y*=u;return p;});
    const auto bridge=[&](float u,float v) {
        const V3 a=top(0,.56f+.44f*v);
        return V3{a.x+(.755f-.557f)*.37f*.37f*v*(1-u*u),a.y*u,a.z-.074f*.37f*.37f*v*(1-u*u)};
    };
    skin(g,pearl,6,5,bridge);
    skin(g,red,6,1,[&](float u,float v){return bridge(u,.07f*v)+.0016f*ahead;});
    skin(g,red,15,1,[&](float u,float v){return top(u,.021f*v)+.0014f*ahead;});
    skin(g,navy,16,4,[](float u,float v){return lerp(chin(u),eyelid(u),v);});
    skin(g,pearl,13,2,[](float u,float v){
        const float t=.15f+.85f*u;
        return lerp(chin(t),eyelid(t),u*(.32f+.46f*v))+.002f*ahead;
    });
    // Finishing returns at the shoulder and below the split lamps.
    const auto cheek=[&](float u,float v) {
        const V3 a=lerp(chin(1),brow(1),v);
        const V3 b=flank(lerp(V2{.436f,.66f},V2{.401f,.766f},v));
        return lerp(a,b,u)+.012f*u*(1-u)*out;
    };
    skin(g,pearl,8,3,cheek);
    skin(g,red,8,4,[&](float u,float v){
        const V3 rim=lerp(cheek(1,1),screenBase(1)-V3{.023f,0,.009f},v);
        return lerp(top(1,v),rim,u);
    });
    skin(g,trim,13,3,[](float u,float v){
        return lerp(chin(u),V3{.601f,.042f+.177f*u,.673f+.035f*u},v);
    },true);
    g.tube({.532f,.037f,.875f},{.723f,.097f,.83f},.013f,trim,8);
    g.tube({.532f,.037f,.875f},{.6f,.161f,.957f},.011f,spar,8);
}

void winglets(Geo g) {
    // The outer fence curls around the ends of the vanes, leaving the
    // leading edge open and exhausting through the blue side panel.
    const auto foil=[](float u,float v) {
        const V3 a=bezier({.788f,.079f,.692f},{.768f,.143f,.702f},
                          {.712f,.214f,.676f},{.676f,.249f,.662f},u);
        const V3 b=bezier({.524f,.16f,.703f},{.467f,.217f,.722f},
                          {.397f,.249f,.724f},{.339f,.251f,.693f},u);
        return lerp(a,b,v)+.019f*std::sin(v*Pi)*Up;
    };
    skin(g,blue,10,9,foil);
    skin(g,navy,10,9,[&](float u,float v){return foil(u,v)-.009f*Up;},true);
    skin(g,blue,10,1,[&](float u,float v){return foil(u,0)+.009f*(v-1)*Up;});
    const auto shroud=[&](float u,float v) {
        const V3 a=foil(1,u);
        const V3 b=lerp(V3{.63f,.246f,.588f},V3{.381f,.247f,.628f},u);
        return lerp(a,b,v)+.013f*std::sin(Pi*v)*out;
    };
    skin(g,blue,8,6,shroud,true);
    skin(g,navy,8,6,[&](float u,float v){return shroud(u,v)-.006f*out;});
    skin(g,blue,6,1,[&](float u,float v){return shroud(0,u)-.006f*v*out;},true);
    for(float h:{.505f,1.f}) {
        const auto vane=[&](float u,float v){
            const V3 root=lerp(V3{.671f,.167f,.62f},V3{.452f,.189f,.653f},v);
            const V3 edge=shroud(v,h);
            return lerp(root+(1-h)*.063f*Up,edge,u)-.012f*std::sin(Pi*u)*Up;
        };
        skin(g,navy,6,6,vane);
        skin(g,trim,6,6,[&](float u,float v){return vane(u,v)-.005f*Up;},true);
        skin(g,blue,6,1,[&](float u,float v){return vane(u,0)+.005f*(v-1)*Up;});
    }
}

void cockpit(Geo g) {
    const auto visor=[](float u,float v) {
        const V3 a=screenBase(u);
        const V3 b{.538f-.027f*u*u,.146f*u,1.14f-.055f*u*u};
        return bezier(a,a+V3{.012f+.071f*u*u,0,.054f},b+V3{.164f,.017f,-.014f},b,v);
    };
    skin(g,clear(79),14,14,visor);
    for(float v:{0.f,1.f}) {
        skin(g,v==0?trim:glass(0x99B3BD),14,1,[&](float u,float t){
            return visor(u,v)+(.002f+.004f*(1-v))*(t-.5f)*Up+.001f*ahead;
        });
    }
    for(int i=0;i<6;++i) g.tube(visor(1,i/6.f),visor(1,(i+1)/6.f),.004f,trim,6,false);
    const V3 boss{.61f,.183f,.962f},elbow{.603f,.263f,1.005f};
    g.ellipsoid(boss,{.028f,.023f,.032f},trim,10,6);
    screw(g,boss+.022f*out,out,.007f);
    g.cone(boss,elbow,.014f,.009f,trim,9);
    g.cone(elbow,{.599f,.313f,1.027f},.009f,.014f,spar,9);
    Geo pod=g.local({.601f,.312f,1.043f},.167f,-.11f,-.258f);
    const auto shell=[](float angle,float scale,float x) {
        const V2 a=dir(angle*Tau);
        return V3{x,.064f*scale*a.x*(1+.31f*a.y*a.y),
                  .034f*scale*a.y*(1+.4f*a.x*a.x)+.004f*a.x};
    };
    const auto band=[&](float x,float y,float r,float s,Mat m) {
        skin(pod,m,16,1,[&](float u,float v){return shell(u,lerp(r,s,v),lerp(x,y,v));});
    };
    band(-.022f,-.026f,.84f,.94f,trim);
    band(-.026f,-.018f,.94f,1,trim);
    band(-.018f,.014f,1,.945f,trim);
    band(.014f,.039f,.945f,.47f,spar);
    band(.039f,.042f,.47f,.036f,trim);
    for(int i=0;i<16;++i) {
        const V3 a=shell(i/16.f,.84f,-.022f),b=shell((i+1)/16.f,.84f,-.022f);
        pod.tri({-.026f,0,0},b,a,glass(0x95AABC,.88f));
        pod.tri({.042f,0,0},shell(i/16.f,.036f,.042f),shell((i+1)/16.f,.036f,.042f),trim);
    }
    skin(pod,glass(0xDADFDA),10,2,[](float u,float v){
        return V3{.043f-.027f*u*u,.053f*u,-.012f+.012f*v+.004f*u};
    });
}

} // namespace

void fireblade(Geo g,const Spec& s) {
    const Mat red=lacquer(s.color);
    engine(g);
    silencer(g,s);
    const V3 cap{.067f,0,.953f};
    g.tube(cap-.009f*Up,cap+.002f*Up,.057f,satin,24);
    g.tube(cap+.002f*Up,cap+.004f*Up,.045f,trim,24);
    g.tube(cap+.004f*Up,cap+.005f*Up,.035f,nickel,20);
    for(int i=0;i<6;++i) screw(g,cap+V3{.05f*dir(i*Tau/6),.002f},Up,.0035f);
    const Frame stem=bikeHeadstock(s);
    g.tube(stem.point({0,0,-.175f}),stem.point({0,0,-.038f}),.047f,spar,14);
    Mesh half;
    chassis({half});
    radiator({half});
    headers({half});
    coachwork({half},red);
    rear({half},s);
    fairing({half},red);
    nose({half},red);
    winglets({half});
    cockpit({half});
    mirrorBody(g,half);
}

void firebladeLamps(Geo g,Mat brake,bool) {
    for(float side:{-1.f,1.f}) {
        for(int i=0;i<8;++i) {
            const auto cell=[&](float u,float v) {
                V3 p=lens((i+.05f+.9f*u)*.12f,v);
                p.y*=side;
                return p;
            };
            const float a=side>0?0.f:1.f;
            g.quad(cell(a,-.38f),cell(a,.35f),cell(1-a,.35f),cell(1-a,-.38f),brake);
        }
    }
}

} // namespace night

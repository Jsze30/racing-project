#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat carbon{0x191e25,.32f,.38f};
constexpr Mat graphite = lacquer(0x10151a);
constexpr Mat nickel = steel(0xa1b2b9,.24f);
constexpr Mat alloy = steel(0x49535f,.36f);
constexpr Mat voidBlack{0x06090c,.84f};
constexpr Mat seal = rubber(0x11151b);
constexpr Mat crystal = glass(0x101c26,.36f);
constexpr Mat optic = glass(0x0a141c,.18f);
constexpr Mat ceramic{0x57c4d9,.24f,.55f,.12f};
constexpr Mat ice = lit(0x72e7ff,1.15f);
constexpr V3 rightward{0,1,0}, forward{1,0,0};
constexpr float axle = 1.4445f;
constexpr float stern = -2.147f, brow = 1.07f, nose = 2.361f;

float waist(float x) {
    return section(x,{{stern,.317f},{-1.57f,.381f},{-1.09f,.526f},{-.56f,.715f},{.02f,.76f},
        {.48f,.734f},{.84f,.613f},{1.13f,.455f},{1.53f,.438f},{2.05f,.423f},{nose,.315f}});
}

float belt(float x) {
    return section(x,{{stern,.558f},{-1.61f,.678f},{-1.04f,.763f},{-.69f,.762f},{.14f,.636f},
        {.65f,.612f},{brow,.637f},{1.51f,.598f},{2.02f,.498f},{nose,.413f}});
}

float spine(float x) {
    return section(x,{{stern,.592f},{-1.6f,.724f},{-1.21f,.837f},{-.77f,1.012f},
        {-.46f,1.085f},{-.1865f,1.098f},{.078f,1.079f},{.39f,.998f},{.76f,.845f},
        {brow,.712f},{1.375f,.648f},{1.91f,.571f},{nose,.457f}});
}

// The visor rolls almost vertically into the perimeter gasket at mid-door.
V3 crown(float x,float v) {
    float w=waist(x), h=spine(x), z=belt(x);
    float roll=smooth(-1.52f,-.66f,x)*smooth(1.17f,.41f,x);
    V3 p=bezier({x,0,h},{x,w*.61f,h},{x,w*(.88f+.036f*roll),lerp(h,z,.32f+.36f*roll)},
                {x,w,z},v);
    float crease=smooth(brow,1.38f,x)*smooth(nose,1.89f,x);
    p.z+=crease*(.022f*smooth(.4f,0,std::abs(v-.684f))-.017f*smooth(.22f,0,std::abs(v-.453f)));
    p.x-=.035f*smooth(2.16f,nose,x)*v*v;
    return p;
}

V3 doors(float x,float v) {
    float w=waist(x), z=belt(x);
    float scallop=smooth(-1.075f,-.693f,x)*smooth(.978f,.482f,x);
    V3 p=bezier({x,w,z},{x,w+.028f,z-.107f},{x,w-.023f-scallop*.171f,.317f},{x,w-.06f,.127f},v);
    p.x-=smooth(2.16f,nose,x)*.035f+smooth(2.022f,nose,x)*.107f*v*v;
    return p;
}

void tub(Geo g,Mat paint) {
    auto side=[&](float a,float b,Mat m,int rows){
        skin(g,m,64,rows,[&](float u,float v){return doors(lerp(stern,nose,u),lerp(a,b,v));});
    };
    side(0,.028f,seal,1);
    side(.028f,.09f,paint,2);
    side(.09f,.71f,graphite,5);
    side(.71f,1,carbon,2);
    skin(g,voidBlack,64,1,[](float u,float v){
        V3 p=doors(lerp(stern,nose,u),1); p.y*=v; return p;
    },true);
    for(float x:{stern,nose}) {
        auto apron=[&](float u,float v){
            V3 p=doors(x,v);
            V3 rim=crown(x,u);
            return V3{p.x+(rim.x-doors(x,0).x)*(1-v),p.y*rim.y/waist(x),p.z+(1-v)*(rim.z-belt(x))};
        };
        if(x==nose) {
            skin(g,paint,18,3,[&](float u,float v){return apron(u,.24f*v);},true);
            skin(g,graphite,18,5,[&](float u,float v){return apron(u,.24f+.76f*v);},true);
            skin(g,optic,18,2,[&](float u,float v){
                return apron(u,.168f+.041f*v-.062f*u*u)+forward*.002f;
            },true);
        } else skin(g,carbon,12,6,apron);
    }
    for(bool front:{false,true}) {
        skin(g,seal,18,1,[&](float u,float v){
            float x=front ? lerp(.626f,.327f,u) : lerp(-.69f,-.53f,u);
            return doors(x+.006f*v,u)+rightward*.003f;
        },true);
    }
    skin(g,alloy,10,2,[](float u,float v){
        return doors(lerp(-.468f,-.278f,u),.155f+.041f*v)+rightward*.004f;
    });
    skin(g,seal,10,1,[](float u,float v){
        return doors(lerp(-.457f,-.284f,u),.162f+.025f*v)+rightward*.006f;
    });
}

void visor(Geo g,Mat paint) {
    auto pane=[&](float a,float b,int cols,float c,float d,int rows,Mat m){
        skin(g,m,cols,rows,[&](float u,float v){return crown(lerp(a,b,u),lerp(c,d,v));});
    };
    pane(stern,-1.462f,14,0,1,12,graphite);
    pane(-1.462f,-1.444f,1,0,1,12,nickel);
    pane(-1.444f,-1.405f,2,0,1,12,seal);
    pane(-1.405f,1.032f,48,0,.97f,19,crystal);
    pane(-1.405f,1.032f,48,.97f,.991f,1,optic);
    pane(-1.405f,1.032f,48,.991f,1,1,alloy);
    pane(1.032f,1.056f,2,0,1,16,seal);
    pane(1.056f,brow,1,0,1,16,paint);

    // Painted composite roof rails, with the leading legs buried under glass.
    auto rail=[](float u,float v,float lift) {
        float x=lerp(-1.18f,.926f,u);
        float t=section(x,{{-1.18f,.696f},{-.65f,.55f},{-.23f,.445f},{.215f,.558f},{.926f,.93f}});
        float width=section(x,{{-1.18f,.114f},{-.703f,.081f},{.216f,.043f},{.926f,.025f}});
        return crown(x,t+v*width)+V3{0,.53f,1}*lift;
    };
    skin(g,graphite,40,4,[&](float u,float v){return rail(u,lerp(-.21f,1.24f,v),.004f);});
    auto trim=[&](float u,float v,float lift) {
        return rail(.347f+.404f*u,.5f+(v-.5f)*(1-.91f*smooth(.61f,1,u)),lift);
    };
    skin(g,paint,24,3,[&](float u,float v){return trim(u,v,.008f);});
    for(float edge:{0.f,1.f}) {
        skin(g,carbon,24,1,[&](float u,float v){return trim(u,edge,.008f-.006f*v);},edge==0);
        skin(g,seal,40,1,[&](float u,float v){return rail(u,edge==0 ? -.21f : 1.24f,.004f-.008f*v);},edge==0);
    }
    skin(g,seal,24,1,[](float u,float v){
        float x=lerp(-.69f,-.51f,u)+.007f*v;
        return crown(x,lerp(.633f,.997f,u))+V3{0,.003f,.002f};
    },true);
    // Finish the cut edges of the laminated canopy at the two transverse seals.
    for(float x:{-1.405f,1.032f}) {
        skin(g,optic,19,1,[&](float u,float v){
            return crown(x,u*.97f)-V3{0,u,.93f}*(v*.015f);
        },x>0);
    }
    // Flush split wiper below the edge of the windshield.
    skin(g,carbon,16,1,[](float u,float v){
        return crown(1.001f-.058f*u+.013f*v,.034f+.81f*u)+Up*.003f;
    },true);
}

V3 bonnet(float u,float v) {
    return crown(lerp(brow+.009f,2.137f-.089f*v*v,u),v*.944f);
}

// A closed airfoil. The chord runs from the inboard lip to the outer edge.
template<class Profile>
void foil(Geo g,Mat upper,Mat edge,int n,int rows,Profile at,Mat cap=carbon,int returns=1) {
    for(float t:{0.f,1.f}) {
        skin(g,t ? carbon : upper,n,rows,[&](float u,float v){return at(u,v,t);},t==1);
        skin(g,t ? edge : carbon,n,returns,[&](float u,float v){return at(u,t,v);},t==0);
        skin(g,cap,rows,returns,[&](float u,float v){return at(t,u,v);},t==1);
    }
}

void service(Geo g,Mat paint,Mesh* hood) {
    Mesh loose;
    Geo lid=hood ? Geo{loose} : g;
    skin(lid,paint,22,16,bonnet);
    skin(lid,carbon,22,16,[](float u,float v){
        float rib=smooth(.115f,0,std::abs(v-.71f))*smooth(0,.13f,u)*smooth(1,.81f,u);
        return bonnet(u,v)-Up*(.016f+.014f*rib);
    },true);
    auto edge=[&](V2 a,V2 b,int n,bool reverse) {
        auto at=[&](float t,float depth) {
            V2 uv=lerp(a,b,t);
            return bonnet(uv.x,uv.y)-Up*depth;
        };
        skin(lid,graphite,n,1,[&](float t,float v){return at(t,.016f*v);},reverse);
        if(hood) skin(g,voidBlack,n,1,[&](float t,float v){
            V3 p=at(t,0);p.z=lerp(p.z,.354f,v);return p;
        },!reverse);
    };
    edge({0,0},{0,1},16,false);
    edge({1,0},{1,1},16,true);
    edge({0,1},{1,1},22,false);
    skin(g,seal,1,16,[](float u,float v){return crown(brow+.009f*u,.944f*v);});
    skin(g,seal,1,16,[](float u,float v){return crown(bonnet(1,v).x+.008f*u,.944f*v);});
    skin(g,paint,9,16,[](float u,float v){return crown(lerp(bonnet(1,v).x+.008f,nose,u),.944f*v);});
    for(float t:{.944f,.96f}) {
        skin(g,t==.944f ? seal : paint,30,2,[&](float u,float v){
            return crown(lerp(brow,nose,u),lerp(t,t==.944f ? .96f : 1.f,v));
        });
    }
    // Closed flush bezels travel with the removable service skin.
    auto vent=[](float u,float v,float lift) {
        float t=lerp(.316f,.73f,v);
        return bonnet(.247f+.172f*v+.122f*u*(1-.53f*v),t)+Up*lift;
    };
    auto bezel=[&](float a,float b,float z,Mat finish) {
        auto at=[&](float u,float v,float t){
            return vent(lerp(a,b,u),v,lerp(z-.003f*u,-.004f,t));
        };
        foil(lid,finish,carbon,2,10,at,alloy);
    };
    bezel(0,1,.006f,optic);
    for(float t:{.04f,.387f,.734f}) bezel(t,t+.16f,.011f,t<.1f ? alloy : graphite);
    if(!hood) return;
    mirrorBody({*hood},loose);
    skin(g,carbon,4,16,[](float u,float v){V3 p=bonnet(u,v); p.z=.354f;return p;});
    g.box({1.552f,.177f,.401f},{.694f,.349f,.092f},graphite);
    g.box({1.524f,.153f,.455f},{.53f,.283f,.023f},alloy);
    for(int i=0;i<13;++i)
        g.box({1.29f+i*.039f,.155f,.475f},{.018f,.224f,.021f},carbon);
    g.box({1.561f,.028f,.493f},{.591f,.034f,.03f},ceramic);
    for(float x:{1.222f,1.843f}) {
        g.tube({x,.305f,.44f},{x,.305f,.473f},.027f,seal,12);
        g.tube({x,.305f,.472f},{x,.305f,.48f},.016f,nickel,6);
    }
    for(float y:{.325f,.354f}) {
        V3 last{1.175f,y,.371f};
        for(int i=1;i<=10;++i) {
            V3 p=bezier({1.175f,y,.371f},{1.153f,y,.642f},{1.467f,y,.459f},{1.63f,y,.423f},i*.1f);
            g.tube(last,p,.011f,y>.34f ? ceramic : seal,7,false); last=p;
        }
    }
}

// Longitudinal stations run outwards from the doors on both pairs of nacelles.
// The middle 28 bays follow the circular wheel return through full bump.
float span(bool front) {return front ? 2.32f : 2.342f;}

float shoulder(bool front,float d) {
    if(front) return section(d,{{.617f,.559f},{.942f,.672f},{1.167f,.792f},{axle,.861f},
        {1.633f,.827f},{1.853f,.692f},{2.154f,.548f},{2.32f,.505f}});
    return section(d,{{.617f,.584f},{.973f,.747f},{1.23f,.843f},{axle,.883f},
        {1.69f,.853f},{1.932f,.754f},{2.178f,.697f},{2.342f,.702f}});
}

float breadth(bool front,float d) {
    return section(d,{{.617f,.673f},{.857f,.935f},{1.143f,front ? 1.012f : 1.027f},
        {axle,front ? 1.023f : 1.042f},{1.806f,front ? 1.011f : 1.035f},
        {2.13f,.988f},{span(front),.968f}});
}

float inner(bool front,float d) {
    return front ? section(d,{{.617f,.553f},{.937f,.572f},{1.276f,.526f},{1.67f,.534f},
                             {1.998f,.499f},{2.32f,.317f}})
                 : section(d,{{.617f,.552f},{.937f,.649f},{1.372f,.664f},{1.781f,.609f},
                             {2.063f,.418f},{2.342f,.155f}});
}

float lensX(bool front,float y) {
    float socket=front ? .781f : .77f;
    return (front ? 2.294f : 2.316f)-.043f*(y*y-socket*socket)-.127f*smooth(.803f,.997f,y);
}

V3 fairing(bool front,float d,float y,float z) {
    float x=d+(lensX(front,y)-.01f-span(front))*smooth(1.9f,span(front),d);
    float root=smooth(1.014f,.617f,d);
    x+=root*(front ? .39f : .375f)*(z-.384f);
    return {front ? x : -x,y,z};
}

V3 fender(bool front,float d,float v) {
    float a=inner(front,d), b=breadth(front,d), h=shoulder(front,d);
    float arch=smooth(.677f,1.33f,d)*smooth(2.247f,1.652f,d);
    float crownHeight=.033f+.059f*arch;
    float drop=.013f+.003f*arch;
    V3 p=bezier({d,a,h-drop},{d,lerp(a,b,.217f),h+crownHeight},
                {d,b-.037f,h+crownHeight*.737f},{d,b,h},v);
    return fairing(front,d,p.y,p.z);
}

V2 well(bool front,float u) {
    float r=front ? .397f : .394f, h=(front ? .357f : .369f)+.085f;
    if(u<.25f) {
        float d=lerp(.617f,axle-r,4*u);
        return {d,section(u,{{0,.316f},{.117f,.144f},{.202f,.149f},{.232f,.216f},{.25f,h}})};
    }
    if(u>.75f) {
        float d=lerp(axle+r,span(front),4*u-3);
        float sill=front ? .141f : .171f;
        return {d,section(u,{{.75f,h},{.766f,.232f},{.797f,sill},{.873f,front ? .21f : .416f},
                             {1,front ? .369f : .547f}})};
    }
    V2 a=dir(Tau*(.75f-u));
    return {axle+r*a.x,h+r*a.y};
}

void pod(Geo g,bool front,Mat paint) {
    constexpr int n=56;
    auto top=[&](float u,float v){return fender(front,well(front,u).x,v);};
    auto flank=[&](float u,float v) {
        V2 w=well(front,u);
        float rebate=smooth(.19f,.035f,u)+smooth(.811f,.93f,u);
        float tuck=v*(.009f+rebate*.067f*(2-v));
        return fairing(front,w.x,breadth(front,w.x)-tuck,lerp(shoulder(front,w.x),w.y,v));
    };
    auto underside=[&](float u,float v) {
        V2 w=well(front,u);
        float y=lerp(inner(front,w.x)+.015f,flank(u,1).y,v);
        return fairing(front,w.x,y,w.y);
    };
    // Match the swept cap tessellation along all four returns.
    for(int end=0;end<2;++end) {
        int cols=end ? 14 : 42;
        auto station=[&](float u){return end ? .75f+.25f*u : .75f*u;};
        skin(g,paint,cols,10,[&](float u,float v){return top(station(u),v);},!front);
        skin(g,voidBlack,cols,end ? 10 : 1,[&](float u,float v){return underside(station(u),v);},front);
    }
    skin(g,paint,n,3,[&](float u,float v){return flank(u,v*.947f);},!front);
    skin(g,carbon,n,1,[&](float u,float v){return flank(u,lerp(.947f,1.f,v));},!front);
    skin(g,graphite,n,1,[&](float u,float v){return lerp(top(u,0),underside(u,0),v);},front);
    for(float u:{0.f,1.f}) {
        auto face=[&](float v,float t){
            V3 p=lerp(top(u,v),underside(u,v),t);
            p.y+=v*(flank(u,t).y-lerp(flank(u,0).y,flank(u,1).y,t));
            if(u==1) p=fairing(front,span(front),p.y,p.z);
            return p;
        };
        for(float t:{0.f,.947f}) {
            skin(g,u==1 ? optic : graphite,10,t==0 ? 3 : 1,[&](float v,float w){
                return face(v,lerp(t,t==0 ? .947f : 1.f,w));
            },(u==1)==front);
        }
    }
    // A short inboard return shades the top of the wheel cavity at full droop.
    skin(g,voidBlack,24,2,[&](float u,float v){
        V3 p=underside(lerp(.2857143f,.7142857f,u),0);
        float y=front ? .463f : .589f;
        float sweep=.17f+.83f*std::sin(Pi*u);
        p.y=lerp(p.y,y,sat(2*v)*sweep);
        p.z-=sweep*(.046f*sat(2*v)+.138f*sat(2*v-1));
        return p;
    },!front);
    // Ceramic leading edge and inset titanium lip inside the wheel opening.
    skin(g,alloy,36,1,[&](float u,float v){
        return flank(lerp(.219f,.781f,u),.839f+.088f*v)+rightward*.0016f;
    },!front);
    skin(g,ceramic,24,1,[&](float u,float v){
        return fender(front,lerp(.973f,2.181f,u),.055f+v*.019f)+Up*.002f;
    },!front);
    // Pressure relief slots follow the convex surface aft of the crown.
    for(int i=0;i<4;++i) {
        float start=(front ? 1.22f : 1.716f)+i*.043f;
        auto slot=[&](float u,float v,float lift) {
            float t=lerp(.355f+i*.021f,.827f-i*.014f,u);
            float d=start+v*.024f+(front ? -.109f : .076f)*u*u;
            return fender(front,d,t)+Up*lift;
        };
        skin(g,voidBlack,10,2,[&](float u,float v){return slot(u,v,.003f);},front);
        skin(g,alloy,10,1,[&](float u,float v){return slot(u,.72f+v*.28f,.009f-.005f*v);},front);
    }
}

// The two lines share a semicircular outboard bend. Offsetting the radius
// instead of the height keeps the light guide a constant width in the turn.
V3 guide(bool front,float u,float radius,float depth) {
    float level=front ? .49f : .625f;
    float r=front ? .044f : .029f;
    float bend=front ? .855f : .77f+(.77f-.216f)/11;
    float y,z;
    if(u<12) {
        float t=1-u/12;
        y=lerp(bend,front ? .371f : .216f,t);
        if(!front) t=sat((11-u)/11);
        z=level+radius+(front ? -.046f : .024f)*t*t;
    } else if(u>20) {
        float t=(u-20)/8;
        y=lerp(bend,front ? .517f : .453f,t);
        z=level-2*r-radius+(front ? .005f : .014f)*t*t;
    } else {
        V2 arc=dir(Pi*(.5f-(u-12)*.125f));
        y=bend+(r+radius)*arc.x;
        z=level-r+(r+radius)*arc.y;
    }
    return {(front ? 1.f : -1.f)*(lensX(front,y)+depth),y,z};
}

V3 backup(float u,float v,float depth) {
    float y=.252f+.123f*u;
    return {-lensX(false,y)-depth,y,.579f+.013f*v-.007f*u};
}

void optics(Geo g,bool front) {
    auto ribbon=[&](Mat m,float a,float b,float lift){
        skin(g,m,28,1,[&](float u,float v){return guide(front,28*u,lerp(a,b,v),lift);},!front);
    };
    ribbon(alloy,-.017f,.017f,-.006f);
    ribbon(voidBlack,-.014f,.014f,-.004f);
    for(float edge:{-.011f,.011f}){
        skin(g,front ? nickel : steel(0x792932),28,1,[&](float u,float v){
            return guide(front,28*u,edge,lerp(-.008f,-.001f,v));
        },front==(edge<0));
    }
    ribbon(front ? ice : lit(0xab0e19,.36f),-.009f,.009f,-.0025f);
    if(!front) {
        skin(g,alloy,3,1,[](float u,float v){return backup(u,v,-.004f);},true);
        skin(g,ceramic,12,1,[](float u,float v){
            return guide(false,12*u,.032f+.004f*v,-.004f);
        },true);
        // Faceted reflectors sit between the two returns of the brake light.
        for(int i=0;i<6;++i) {
            auto prism=[&](float u,float v) {
                V3 p=guide(false,26.6f-i-.68f*u-.26f*v,-.018f,-.01f+.008f*u);
                p.z=lerp(p.z,.607f,v);
                return p;
            };
            skin(g,steel(0x792932),1,1,prism,true);
            skin(g,alloy,1,1,[&](float u,float v){return prism(1,v)+forward*(.008f*u);},true);
        }
        return;
    }
    ribbon(lit(0xccfbff,2.8f),-.006f,.006f,0);
    // Step the four apertures down toward the narrow end of the guide.
    for(int i=0;i<4;++i) {
        float y=.781f-.067f*i;
        V3 p{lensX(true,y),y,.446f-.0006f*i*i};
        V3 axis=unit(forward+rightward*(.086f*y));
        float r=.027f-.0025f*i;
        g.cone(p-axis*.011f,p-axis*.005f,r*1.08f,r,alloy,14,false);
        g.cone(p-axis*.005f,p-axis*.003f,r,r*.74f,nickel,14,false);
        g.cone(p-axis*.003f,p,r*.74f,r*.52f,lit(0x6288a4,.78f),14,false);
        g.tube(p,p+axis*.002f,r*.52f,lit(0xe3faff,5),14);
    }
    for(int i=0;i<6;++i) {
        float y=.377f+i*.022f;
        V3 p{lensX(true,y)-.007f,y,.423f+.002f*i};
        g.beam(p,p+V3{0,.013f,-.029f},.006f,.006f,steel(0x477381));
    }
}

V3 flying(float u,float v,float t) {
    V3 a=bezier({-1.71f,.725f,.852f},{-1.42f,.629f,1.083f},
                {-.701f,.403f,1.052f},{-.194f,.41f,.981f},u);
    V3 b=bezier({-1.71f,.946f,.84f},{-1.451f,.923f,1.042f},
                {-.737f,.571f,1.028f},{-.194f,.533f,.931f},u);
    V3 p=lerp(a,b,v);
    p.z+=.056f*v*(1-v)-t*(.037f+.024f*v+.037f*smooth(.46f,0,u));
    p.y-=.009f*t;
    return p;
}

V3 scythe(float u,float v,float t) {
    float x=lerp(-1.011f,.995f,u);
    float y=section(x,{{-1.011f,.998f},{-.817f,.965f},{-.47f,.866f},{.033f,.807f},{.594f,.836f},{.995f,.956f}});
    float z=section(x,{{-1.011f,.633f},{-.818f,.415f},{-.601f,.276f},{-.323f,.234f},
                         {.211f,.272f},{.615f,.395f},{.995f,.618f}});
    float depth=section(x,{{-1.011f,.183f},{-.65f,.074f},{-.137f,.058f},{.563f,.083f},{.995f,.211f}});
    return {x,y-.179f*(1-v)-.025f*t,z+(.044f+.027f*x)*(1-v)+.08f*v*(1-v)-depth*t};
}

void bridge(Geo g,Mat paint) {
    foil(g,paint,paint,32,7,flying);
    skin(g,ceramic,28,1,[](float u,float v){return flying(.086f+.853f*u,1,.73f+.116f*v)+rightward*.002f;});
    foil(g,paint,paint,44,6,scythe);
    skin(g,graphite,40,2,[](float u,float v){return scythe(.025f+.943f*u,1,.718f+.28f*v)+rightward*.002f;});
    skin(g,ceramic,40,1,[](float u,float v){return scythe(.032f+.926f*u,1,.667f+.068f*v)+rightward*.002f;});
    auto floor=[](float u,float v,float t){
        float x=lerp(-1.019f,1.018f,u);
        float flare=smooth(.393f,1.02f,std::abs(x));
        return V3{x,lerp(.448f,.904f+.089f*flare,v),.135f+.036f*(1-v)+flare*.061f*v*v-.047f*t};
    };
    foil(g,carbon,graphite,24,5,floor);
    skin(g,alloy,24,1,[&](float u,float v){return floor(u,1,.22f+.153f*v)+rightward*.001f;});
    for(int i=0;i<3;++i) {
        float x=-.874f+.048f*i;
        g.beam({x,.768f,.27f},{x-.046f,.825f,.548f-.04f*i},.019f,.038f,alloy);
    }
    // Separate forward camera stalk and the rear-facing mirror glass.
    g.tube({.49f,.706f,.645f},{.427f,.922f,.731f},.016f,carbon,10);
    g.tube({.427f,.922f,.731f},{.393f,.946f,.753f},.02f,ceramic,10);
    V3 mirror{.39f,.934f,.765f};
    g.ellipsoid(mirror,{.083f,.103f,.039f},graphite,18,8);
    g.ellipsoid(mirror+V3{0,0,.019f},{.066f,.099f,.024f},paint,16,6);
    g.ellipsoid(mirror+V3{-.066f,.006f,0},{.018f,.077f,.026f},seal,16,6);
    g.ellipsoid(mirror+V3{-.078f,.006f,0},{.009f,.072f,.021f},glass(0x7996a8,.73f),16,6);
}

void splitter(Geo g,Mat paint) {
    auto chin=[](float u,float v,float t) {
        float y=v*1.011f;
        float x=lerp(1.887f,2.352f-.044f*v*v-.172f*smooth(.757f,1,v),u);
        float kick=.094f*smooth(.732f,1.f,v);
        return V3{x,y,.136f+.028f*(1-u)+kick-.044f*t};
    };
    foil(g,carbon,graphite,7,28,chin);
    skin(g,ceramic,24,1,[&](float u,float v){return chin(1,.047f+.906f*u,.25f+.164f*v)+forward*.002f;});
    // Blade between the intake throat and the corner air curtain.
    auto upright=[](bool outer,float u,float v,float t) {
        float y=outer ? .881f:.571f;
        float tip=2.278f-.125f*smooth(.66f,.9f,y)+.012f*std::sin(Pi*v);
        return V3{lerp(1.934f,tip,u),y+v*.047f+t*(outer ? -.08f:.084f),
                  lerp(.438f,outer ? .174f:.123f,t)+.034f*(1-u)};
    };
    for(bool outer:{false,true}) {
        auto vane=[&](float u,float v,float t){
            return upright(outer,u,v,t);
        };
        foil(g,graphite,outer ? paint : alloy,5,4,vane,outer ? paint : carbon);
    }
    // Tie the two raked uprights together with swept guide vanes ahead of the radiator.
    for(float height:{.44f,.65f}) {
        auto guideVane=[&](float u,float v,float t) {
            float d=lerp(.32f,.87f,u);
            float h=height+.036f*t-.033f*(1-u);
            return lerp(upright(false,d,1,h),upright(true,d,0,h),v);
        };
        foil(g,carbon,carbon,1,3,guideVane,alloy);
    }
    for(int i=0;i<6;++i) {
        float z=.166f+.035f*i;
        g.beam({2.034f,.408f,z},{1.984f,.892f,z+.03f},.034f,.013f,alloy);
    }
    skin(g,voidBlack,8,4,[](float u,float v){
        return V3{1.947f-.025f*u,.34f+.554f*u,.147f+v*.308f};
    });
}

void diffuser(Geo g,Mat paint) {
    auto ramp=[](float u,float v,float t) {
        float y=.996f*v;
        float x=lerp(-2.36f+.178f*smooth(.78f,1.f,v),-1.869f,u);
        float funnel=.086f*smooth(.163f,.51f,y)-.067f*smooth(.776f,.979f,y);
        return V3{x,y,.13f+(.078f+funnel)*(1-u)*(1-u)-.034f*t};
    };
    foil(g,carbon,graphite,10,30,ramp);
    skin(g,alloy,30,1,[&](float u,float v){return ramp(0,u,.258f+.189f*v)-forward*.001f;});
    for(float y:{.202f,.365f,.623f,.874f}) {
        auto fin=[&](float u,float v,float t) {
            V3 p=ramp(.037f+.926f*u,y+.016f*v,0);
            p.y+=.046f*t*(1-u);
            p.x+=.077f*t;
            p.z=lerp(p.z-.012f,.079f+.019f*u,t);
            return p;
        };
        foil(g,alloy,carbon,10,1,fin);
        skin(g,ceramic,1,5,[&](float u,float v){return fin(0,u,v)-forward*.002f;});
    }
    auto upright=[](float u,float v,float t) {
        return V3{lerp(-2.196f-.051f*t,-1.953f,u),.89f+.065f*v+.025f*std::sin(Pi*t)-.149f*t*t,
                  lerp(.636f-.115f*u,.201f,t)};
    };
    foil(g,paint,paint,9,3,upright,paint,7);

    // The central mounting block leaves both tunnels open to the cooling bank.
    g.box({-2.224f,.098f,.286f},{.196f,.196f,.18f},carbon);
    g.box({-2.327f,.095f,.289f},{.01f,.19f,.154f},seal);
    g.beam({-2.318f,0,.379f},{-2.301f,.222f,.379f},.027f,.018f,alloy);
    g.beam({-2.311f,.02f,.369f},{-2.303f,.144f,.369f},.011f,.005f,lit(0xb6dfff,.45f));
    g.tube({-2.301f,.209f,.323f},{-2.107f,.346f,.481f},.027f,alloy,10);
    g.tube({-2.236f,.344f,.295f},{-2.098f,.545f,.556f},.019f,carbon,10);
    g.tube({-2.302f,.209f,.323f},{-2.316f,.209f,.323f},.018f,nickel,6);
    g.beam({-2.083f,.31f,.412f},{-2.071f,.891f,.439f},.076f,.041f,carbon);
    g.beam({-2.124f,.39f,.413f},{-2.113f,.797f,.431f},.009f,.005f,ceramic);
    for(int i=0;i<15;++i) {
        float y=.311f+i*.038f;
        g.beam({-2.007f,y,.18f},{-2.053f,y+.041f,.591f},.023f,.015f,steel(0x313944));
    }
    for(int i=0;i<6;++i) {
        float z=.244f+.05f*i;
        g.beam({-2.066f,.26f,z},{-2.055f,.882f,z+.027f},.031f,.014f,steel(0x3b454d));
    }
    skin(g,voidBlack,6,3,[](float u,float v){
        return V3{-1.98f+.029f*u,.287f+.638f*u,.166f+.451f*v};
    },true);
    // Split vanes over the rear inverter, recessed between the flying rails.
    for(int i=0;i<7;++i) {
        float x=-2.085f+.088f*i;
        auto louver=[&](float u,float v,float t){
            float d=x+.061f*u+.057f*v*v;
            return crown(d,.051f+.787f*v)+Up*(.033f-.024f*u-.014f*t);
        };
        foil(g,alloy,carbon,2,10,louver);
    }
    skin(g,ceramic,12,1,[](float u,float v){return crown(lerp(stern,-1.468f,u),.016f*v)+Up*.003f;});
    // A low bridge picks up the folded trailing edges of the two wings.
    auto keel=[](float u,float v,float t){
        float rise=v*v;
        return V3{lerp(-2.272f-.049f*rise,-2.102f,u),.246f*v,
                  .524f+.107f*rise+.045f*u-.055f*t};
    };
    foil(g,graphite,alloy,4,12,keel);
    skin(g,ceramic,12,1,[&](float u,float v){return keel(0,u,.28f+v*.117f)-forward*.002f;});
    for(int i=0;i<5;++i) {
        V3 a{-2.162f,.019f+i*.026f,.398f};
        g.beam(a,a+V3{-.036f,.051f,.112f},.013f,.024f,alloy);
    }
}

} // namespace

void relay(Geo g,const Spec& s,Mesh* hood) {
    Mesh right;
    Geo half{right};
    Mat paint=lacquer(s.color);
    tub(half,paint);
    visor(half,paint);
    service(half,paint,hood);
    for(bool front:{false,true}) {
        pod(half,front,paint);
        optics(half,front);
    }
    bridge(half,paint);
    splitter(half,paint);
    diffuser(half,paint);
    mirrorBody(g,right);
}

void relayLamps(Geo g,Mat brake,bool reversing) {
    for(float side:{-1.f,1.f}) {
        skin(g,brake,28,1,[&](float u,float v){
            V3 p=guide(false,28*u,.015f*(v-.5f),0);
            p.y*=side; return p;
        },side>0);
        if(reversing) skin(g,lit(0xfff6e8,6),3,1,[&](float u,float v){
            V3 p=backup(u,v,0);
            p.y*=side; return p;
        },side>0);
    }
}

} // namespace night

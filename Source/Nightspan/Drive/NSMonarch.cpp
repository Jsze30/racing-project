#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat carbon{0x20262b,.29f,.38f};
constexpr Mat well{0x080b0e,.8f};
constexpr Mat seal = rubber(0x111419);
constexpr Mat nickel = steel(0x9ba4a7,.21f);
constexpr Mat graphite = steel(0x424951,.38f);
constexpr Mat copper = steel(0xd99362,.22f);
constexpr Mat onyx = lacquer(0x101419);
constexpr Mat garnet{0x740913,.21f,.31f};
constexpr V3 out{0,1,0}, forward{1,0,0};
constexpr float nose=2.419f, tail=-2.406f, cowl=.518f, hatch=-1.696f, latch=2.215f;
constexpr float opening=.416f;
constexpr int wingSteps=9, centerSteps=16;

float breadth(float x) {
    return section(x,{{tail,.929f},{-2.13f,.976f},{-1.51f,1.015f},{-1.22f,1.007f},
        {-.885f,.961f},{-.234f,.894f},{.437f,.904f},{1.085f,.981f},{1.45f,1.002f},
        {1.848f,.987f},{2.138f,.963f},{nose,.914f}});
}

float belt(float x) {
    return section(x,{{tail,.736f},{-2.119f,.793f},{-1.49f,.878f},{-1.235f,.858f},
        {-.94f,.784f},{-.42f,.699f},{.29f,.641f},{.69f,.664f},{1.142f,.793f},
        {1.419f,.842f},{1.66f,.805f},{2.054f,.649f},{nose,.596f}});
}

float sill(float x) {
    return .143f+.038f*smooth(-1.9f,tail,x)+.011f*smooth(1.9f,nose,x);
}

// Span of the central panel. Its shut line continues into the foot of the glass.
float rail(float x) {
    return section(x,{{tail,.496f},{hatch,.641f},{-.986f,.731f},{-.152f,.759f},
        {cowl,.714f},{1.29f,.643f},{1.846f,.559f},{latch,.476f},{nose,.423f}});
}

float ridge(float x) {
    return section(x,{{tail,.743f},{-2.16f,.764f},{hatch,.832f},{-1.301f,.843f},
        {-.698f,.763f},{.129f,.705f},{cowl,.725f},{1.196f,.82f},{1.442f,.842f},
        {1.68f,.793f},{2.035f,.657f},{latch,.593f},{nose,.552f}});
}

float turn(bool front,float y) {
    return front ? .062f*(y/.703f)*(y/.703f)+.119f*smooth(.727f,.931f,y)
                 : .046f*(y/.694f)*(y/.694f)+.102f*smooth(.724f,.945f,y);
}

V3 wrap(V3 p) {
    p.x-=(p.x>0 ? 1.f:-1.f)*turn(p.x>0,p.y)*smooth(1.91f,p.x>0 ? nose:-tail,std::abs(p.x));
    return p;
}

V3 wing(float x,float t) {
    const float y=rail(x), w=breadth(x), z=ridge(x), h=belt(x);
    float arch=smooth(.72f,1.367f,std::abs(x))*smooth(2.287f,1.59f,std::abs(x));
    float crease=.036f+.035f*arch;
    return wrap(bezier({x,y,z},{x,lerp(y,w,.52f),z+crease},
                       {x,w-.012f,h+crease+.013f},{x,w,h},t));
}

// A concave sidewall falls inward under the belt, then flares out to the blade.
V3 flank(float x,float v) {
    float door=smooth(1.076f,.385f,std::abs(x));
    float intake=smooth(-1.021f,-.718f,x)*smooth(.257f,-.643f,x);
    float pinch=section(v,{{0,0},{.14f,.008f},{.37f,.042f},{.737f,.096f},{.917f,.056f},{1,.064f}});
    float tuck=.038f*v*v+door*pinch+.092f*intake*smooth(.135f,.387f,v)*smooth(.91f,.684f,v);
    float width=breadth(x)-tuck*smooth(2.18f,1.88f,std::abs(x));
    return wrap({x,width,lerp(belt(x),sill(x),v)});
}

V3 deck(float x,float t) {
    float mid=section(x,{{tail,.726f},{-2.121f,.751f},{hatch,.822f},{cowl,.751f},
                         {1.24f,.715f},{1.72f,.658f},{latch,.55f},{nose,.513f}});
    float dome=smooth(.518f,.87f,x)*smooth(2.214f,1.304f,x);
    float k=t-(.418f-.087f*smooth(.78f,2.19f,x));
    float vault=.061f*dome*smooth(.315f,0,std::abs(k));
    float z=lerp(mid,ridge(x),smooth(.43f,1.095f,t)) + vault;
    z+= (ridge(x)-mid)*(1-smooth(.43f,1.095f,1.f))*t*t;
    float bow=.25f*smooth(1.335f,cowl,x)*smooth(0,cowl,x)
             -.301f*smooth(-2.26f,hatch,x)*smooth(-.92f,hatch,x);
    return wrap({x+bow*(1-t*t),rail(x)*t,z});
}

void wheelhouse(Geo g,Mat paint,float axle,float radius) {
    const bool front=axle>0;
    const float inner=front ? .447f:.644f;
    constexpr int steps=44;
    auto edge=[&](float u) {
        float f=2*u-1, a=1.492f*clamp(f*1.222222f,-1,1), foot=sat((std::abs(f)*11-9)*.5f);
        float x=axle+std::sin(a)*lerp(.399f,opening/std::sin(1.492f),foot);
        float z=lerp(radius+.085f+(radius+(front?.04f:.025f))*std::cos(a),sill(x),foot);
        return V2{x,z};
    };
    auto arch=[&](float u,float v) {
        V2 p=edge(u);
        V3 q=flank(p.x,v*(belt(p.x)-p.y)/(belt(p.x)-sill(p.x)));
        float roll=smooth(.65f,.95f,v)*smooth(0,.111f,u)*smooth(1,.889f,u);
        q.y=std::min(1.015f,q.y+(front?.013f:.006f)*roll);
        return q;
    };
    skin(g,paint,steps,6,arch);
    // Return the ends of the arch behind the adjacent panels.
    for(float end:{0.f,1.f}) {
        skin(g,seal,1,12,[&](float u,float v) {
            return arch(end,v)+V3{.018f*(u-.5f),-.004f,0};
        });
    }
    skin(g,paint,steps,wingSteps,[&](float u,float v){return wing(edge(u).x,v);});
    auto liner=[&](float u,float v) {
        V3 p=arch(u,1);
        p.y=lerp(p.y,inner,v);
        if (front) p.z-=.163f*smooth(.735f,.447f,p.y)*smooth(.49f,.823f,p.z);
        return p;
    };
    skin(g,paint,steps,1,[&](float u,float v){return liner(u,.044f*v);});
    skin(g,seal,steps,5,[&](float u,float v){return liner(u,lerp(.044f,1.f,v));});
    V3 hub{axle,inner,radius};
    for(int i=0;i<steps;++i)
        g.tri(hub,liner(float(i)/steps,1),liner(float(i+1)/steps,1),well);
    g.tri(hub,liner(1,1),liner(0,1),well);
}

void hull(Geo g,Mat paint,const Spec& s) {
    float axle=.5f*s.wheelbase;
    wheelhouse(g,paint,axle,s.frontRadius);
    wheelhouse(g,paint,-axle,s.rearRadius);
    auto span=[&](float a,float b,int count) {
        skin(g,paint,count,wingSteps,[&](float u,float v){return wing(lerp(a,b,u),v);});
        skin(g,paint,count,12,[&](float u,float v){return flank(lerp(a,b,u),v);});
        skin(g,carbon,count,2,[&](float u,float v) {
            float x=lerp(a,b,u);
            return lerp(flank(x,1),{x,.437f,.114f},v);
        });
    };
    span(tail,-axle-opening,12);
    span(opening-axle,axle-opening,34);
    span(axle+opening,nose,12);
    // Slim inner rebate below each nonuniform joint between glazing and wing.
    skin(g,seal,64,1,[](float u,float v) {
        float x=lerp(tail,cowl,u);
        return wing(x,0)+V3{0,.034f*v-.017f,-.006f};
    });
    skin(g,well,2,1,[](float u,float v){return V3{lerp(-2.217f,2.186f,u),.437f*v,.114f};},true);
    for(bool front:{false,true}) {
        float x=front?axle:-axle, y=front?.447f:.644f;
        g.quad({x-opening,y,.143f},{x+opening,y,.143f},{x+opening,.437f,.114f},{x-opening,.437f,.114f},well);
    }
}

// Bonnet coordinates follow the bowed screen base and taper toward the intake.
V3 bonnet(float u,float t) {
    return deck(lerp(cowl,latch,u),t);
}

void clamshell(Geo lid,Geo body,Mat paint) {
    constexpr int runs=32;
    auto underside=[](float u,float t) {
        return bonnet(u,t)+V3{.005f*(1-2*u),-.005f*t,-.019f};
    };
    skin(lid,paint,runs,centerSteps,bonnet);
    skin(lid,carbon,runs,centerSteps,underside,true);
    skin(lid,seal,runs,1,[&](float u,float v){return lerp(bonnet(u,1),underside(u,1),v);});
    skin(lid,seal,runs,1,[](float u,float v){return bonnet(u,.987f+.013f*v)+Up*.002f;});
    for(float end:{0.f,1.f}) {
        skin(lid,carbon,centerSteps,1,[&](float u,float v){
            return lerp(bonnet(end,u),underside(end,u),v);
        },end>0);
        skin(lid,seal,1,centerSteps,[&](float u,float v){
            return bonnet(end+(u-end)*.005f,v)+Up*.0025f;
        });
    }
    for(float t:{.23f,.727f}) {
        skin(lid,graphite,20,2,[&](float u,float v) {
            return underside(.086f+u*.828f,t+.046f*v)-Up*(.008f*std::sin(Pi*v));
        },true);
    }

    // Shingled exits. Each trailing edge rises over a dark throat.
    for(int i=0;i<6;++i) {
        float x=.115f+.065f*i;
        auto gill=[&](float u,float v) {
            float t=lerp(.47f+.018f*i,.915f-.008f*i,v);
            float a=x+.044f*u-.046f*v+.014f*v*v;
            return bonnet(a,t)+Up*(.0045f+.012f*std::sin(Pi*v)*(1-u));
        };
        skin(lid,well,2,8,gill);
        for(float end:{0.f,1.f})
            skin(lid,seal,2,1,[&](float u,float v) {
                return gill(u,end)-Up*(.008f*v);
            },end==0);
        skin(lid,graphite,1,8,[&](float u,float v) {
            return gill(.17f*u,v)+Up*(.002f+.006f*std::sin(Pi*v));
        });
        skin(lid,carbon,1,8,[&](float u,float v) {
            return gill(0,v)-Up*lerp(.019f,-.002f-.006f*std::sin(Pi*v),u);
        });
    }

    auto tray=[](float u,float t) {
        V3 p=bonnet(u,t);
        p.z-=lerp(.19f,.033f,smooth(.407f,.613f,p.y));
        return p;
    };
    skin(body,well,runs,centerSteps,tray);
    skin(body,graphite,runs,1,[&](float u,float v){return lerp(tray(u,1),bonnet(u,1),v);});
    for(float end:{0.f,1.f})
        skin(body,seal,centerSteps,1,[&](float u,float v){return lerp(tray(end,u),bonnet(end,u),v);},end>0);

    body.box({1.296f,.154f,.541f},{1.013f,.302f,.134f},carbon);
    body.box({1.279f,.208f,.622f},{.846f,.152f,.048f},graphite);
    body.box({1.267f,.212f,.648f},{.768f,.015f,.006f},copper);
    body.tube({.825f,.076f,.621f},{1.737f,.076f,.581f},.056f,onyx,14);
    for(int i=0;i<6;++i) {
        float x=.94f+.131f*i;
        body.tube({x,.11f,.636f},{x,.141f,.617f},.028f,nickel,8);
        body.tube({x,.271f,.616f},{x+.042f,.368f,.528f},.036f,graphite,9);
        body.tube({x,.256f,.646f},{x,.256f,.653f},.009f,nickel,6);
    }
    body.cone({1.68f,.075f,.586f},{1.951f,.239f,.469f},.061f,.083f,seal,12);
    body.beam({1.514f,.37f,.576f},{1.933f,.372f,.456f},.036f,.028f,nickel);
    body.tube({1.129f,.329f,.568f},{1.129f,.329f,.607f},.048f,graphite,12);
    body.tube({1.129f,.329f,.607f},{1.129f,.329f,.621f},.038f,copper,12);
}

// The canopy is one continuous teardrop in plan, with a narrower rear header.
V3 header(bool front,float t) {
    return front ? V3{-.076f-.134f*t*t,.538f*t,1.153f-.051f*t*t}
                 : V3{-.944f+.108f*t*t,.473f*t,1.116f-.064f*t*t};
}

V3 screen(bool front,float t,float v) {
    V3 b=deck(front?cowl:hatch,t), h=header(front,t);
    V3 p=lerp(b,h,v);
    p.z+=(front?.064f:.031f)*std::sin(Pi*v);
    p.y+=.034f*t*std::sin(Pi*v);
    return p;
}

V3 roof(float u,float t) {
    V3 p=lerp(header(false,t),header(true,t),u);
    p.z+=(.047096f-.008f*t*t)*std::sin(Pi*u);
    p.y+=.032f*t*std::sin(Pi*u);
    return p;
}

V3 daylight(float u,float v) {
    V3 a=screen(false,1,v), b=screen(true,1,v);
    V3 p=lerp(a,b,u);
    V3 base=deck(lerp(hatch,cowl,u),1);
    p+=(base-lerp(deck(hatch,1),deck(cowl,1),u))*(1-v);
    p+=(roof(u,1)-lerp(header(false,1),header(true,1),u))*v;
    p.y+=.03f*std::sin(Pi*u)*std::sin(Pi*v);
    return p;
}

void canopy(Geo g,Mat paint) {
    skin(g,onyx,16,16,roof);
    for(bool front:{false,true}) {
        auto pane=[&](float a,float b,float lo,float hi,int nu,int nv,Mat m,float left,float right) {
            skin(g,m,nu,nv,[&](float u,float v) {
                V3 p=screen(front,lerp(a,b,u),lerp(lo,hi,v));
                p.z-=lerp(left,right,u);
                return p;
            },!front);
        };
        pane(0,.94f,0,.058f,16,2,seal,.009f,.009f);
        pane(0,.94f,.058f,.946f,16,13,glass(front?0x21333e:0x16232b),.009f,.009f);
        pane(0,.94f,.946f,1,16,2,onyx,.009f,.009f);
        pane(.94f,.959f,0,1,1,16,seal,.009f,.009f);
        pane(.959f,.968f,0,1,1,16,graphite,.009f,0);
        pane(.968f,1,0,1,2,16,onyx,0,0);
        for(float d:{0.f,1.f})
            skin(g,seal,16,1,[&](float u,float v) {
                return screen(front,u*.968f,d)-Up*(.009f*(1-v));
            },front!=(d>0));
        if(!front) {
            for(int i=0;i<9;++i)
                skin(g,steel(0x574a44,.46f),14,1,[&](float u,float v) {
                    return screen(false,u*.906f,.146f+.083f*i+.004f*v)-Up*.006f;
                },true);
        } else {
            for(int i=0;i<9;++i) {
                auto pt=[&](int j){return screen(true,.073f+.088f*j,.125f-.035f*j/9);};
                g.beam(pt(i),pt(i+1),.013f,.011f,seal);
            }
            g.tube(screen(true,.778f,.04f),screen(true,.453f,.105f)+Up*.012f,.007f,graphite,8);
        }
    }

    // The painted sail narrows into a copper reveal along the upper rail.
    auto side=[&](float a,float b,float lo,float hi,int n,int m,Mat mat,float da,float db,float dc,float dd) {
        skin(g,mat,n,m,[&](float u,float v) {
            float t=lerp(a,b,u), h=lerp(lo,hi,v);
            float pillar=.238f-.146f*h+.025f*h*h;
            float post=.975f-.035f*h*h;
            float k=section(t,{{0,0},{.18f,pillar},{.95f,post},{1,1}});
            return daylight(k,h)-out*lerp(lerp(da,db,u),lerp(dc,dd,u),v);
        },true);
    };
    side(0,.18f,0,1,8,16,paint,0,0,0,0);
    side(.95f,1,0,1,3,16,onyx,0,0,0,0);
    side(.18f,.95f,0,.045f,26,2,onyx,0,0,0,0);
    side(.18f,.95f,.924f,.961f,26,1,copper,0,0,0,0);
    side(.18f,.95f,.961f,1,26,2,onyx,0,0,0,0);
    side(.366f,.382f,.045f,.924f,2,12,graphite,0,0,0,0);
    auto window=[&](float a,float b,int n,Mat tint) {
        constexpr float d=.009f;
        side(a,a+.012f,.045f,.074f,1,1,seal,0,0,0,d);
        side(a,a+.012f,.074f,.889f,1,12,seal,0,d,0,d);
        side(a,a+.012f,.889f,.924f,1,1,seal,0,d,0,0);
        side(b-.012f,b,.045f,.074f,1,1,seal,0,0,d,0);
        side(b-.012f,b,.074f,.889f,1,12,seal,d,0,d,0);
        side(b-.012f,b,.889f,.924f,1,1,seal,d,0,0,0);
        side(a+.012f,b-.012f,.045f,.074f,n,1,seal,0,0,d,d);
        side(a+.012f,b-.012f,.074f,.889f,n,12,tint,d,d,d,d);
        side(a+.012f,b-.012f,.889f,.924f,n,1,seal,d,d,0,0);
    };
    window(.18f,.366f,7,glass(0x16252d));
    window(.382f,.95f,19,glass(0x20313b));
    skin(g,graphite,16,1,[](float u,float v){return roof(u,.956f+.009f*v)+Up*.002f;});
}

void mirror(Geo g,Mat paint) {
    V3 foot=daylight(.905f,.099f), pivot{.256f,.903f,.831f};
    g.cone(foot-out*.012f,pivot,.029f,.014f,carbon,10);
    g.tube(foot+Up*.008f,pivot+Up*.012f,.006f,copper,7);
    V3 center{.255f,.917f,.854f};
    auto shell=[&](float u,float v) {
        V2 r=dir(Tau*u)*(1-.945f*v*v);
        return center+V3{-.047f+.153f*v-.032f*r.x,.097f*r.x,.042f*r.y+.009f*r.x};
    };
    skin(g,paint,20,7,shell);
    auto lens=[&](float u){return lerp(center-forward*.047f,shell(u,0),.84f);};
    skin(g,carbon,20,1,[&](float u,float v){return lerp(shell(u,0),lens(u),v);},true);
    for(int i=0;i<20;++i) {
        float a=i/20.f,b=(i+1)/20.f;
        g.tri(center-forward*.052f,lens(b),lens(a),steel(0x9bb5bd,.106f));
        g.tri(center+forward*.108f,shell(a,1),shell(b,1),paint);
    }
    skin(g,lit(0xffaf53,.46f),8,1,[&](float u,float v) {
        return shell(.905f+.053f*v,.144f+.7f*u)+out*.002f;
    },true);
}

void doors(Geo g,Mat paint) {
    auto line=[&](V2 a,V2 b,int steps) {
        skin(g,seal,steps,1,[&](float u,float v) {
            V2 p=lerp(a,b,u)+right(unit(b-a))*(.007f*(v-.5f));
            return flank(p.x,p.y)+out*.006f;
        });
    };
    line({-.765f,0},{-.603f,.236f},9);
    line({-.603f,.236f},{-.355f,.803f},12);
    line({-.355f,.803f},{-.232f,.854f},5);
    line({-.232f,.854f},{.554f,.854f},16);
    line({.554f,.854f},{.672f,.736f},5);
    line({.672f,.736f},{.687f,.209f},11);
    line({.687f,.209f},{.518f,0},8);
    for(float x:{-.765f,cowl}) {
        skin(g,seal,1,12,[&](float u,float v) {
            return wing(x+.007f*(u-.5f),v)+(Up*(1-v)+out*v)*.004f;
        });
    }
    skin(g,onyx,10,3,[](float u,float v) {
        return flank(-.552f+.196f*u,.122f+.049f*v-.033f*u)+out*.003f;
    });
    skin(g,copper,10,1,[](float u,float v) {
        return flank(-.539f+.165f*u,.137f+.013f*v-.028f*u)+out*.005f;
    });

    // Hollowed rear quarter and the swept leading edge of its intake.
    auto inlet=[](float u,float v) {
        float low=-.959f+.303f*v+.137f*v*v;
        float high=low+.016f+.197f*std::sin(Pi*v);
        V3 p=flank(lerp(low,high,u),.197f+.613f*v);
        return p+out*(.007f+.041f*(1-u)*std::sin(Pi*v));
    };
    skin(g,well,6,20,inlet);
    skin(g,paint,3,20,[&](float u,float v){
        return inlet(0,v)-V3{.078f*(1-u),(.063f*std::sin(Pi*v)+.013f)*(1-u),0};
    });
    skin(g,carbon,1,20,[&](float u,float v){return inlet(u*.123f,v)+out*.003f;});
    skin(g,copper,1,16,[&](float u,float v){
        return inlet(.079f+.044f*u,.099f+.802f*v)+out*.005f;
    });
    for(int i=0;i<5;++i) {
        auto fin=[&](float u,float v,float lift) {
            float h=.319f+.107f*i+.042f*u+.026f*v;
            return inlet(.129f+.85f*u,h)+out*(.003f+lift*std::sin(Pi*u));
        };
        skin(g,graphite,6,1,[&](float u,float v){return fin(u,v,.019f*v);});
        skin(g,carbon,6,1,[&](float u,float v){return fin(u,1+.72f*v,.019f*(1-v));});
    }
    auto blade=[](float u,float v) {
        float x=lerp(-1.017f,1.019f,u);
        V3 p=flank(x,1);
        float rise=.127f*smooth(.341f,0,u)+.049f*smooth(.705f,1,u);
        p.y=lerp(p.y-.005f,breadth(x)+.009f,v);
        p.z+=rise*v-.005f;
        return p;
    };
    skin(g,carbon,28,2,blade);
    skin(g,graphite,28,1,[&](float u,float v){return blade(u,1)-Up*(.012f*v);});
    auto root=[&](float u){return blade(u,0)-Up*.022f;};
    skin(g,carbon,28,1,[&](float u,float v){return lerp(blade(u,1)-Up*.012f,root(u),v);});
    for(float end:{0.f,1.f}) {
        V3 a=blade(end,0), b=blade(end,1);
        if(end==0) g.quad(a,b,b-Up*.012f,root(end),carbon);
        else g.quad(root(end),b-Up*.012f,b,a,carbon);
    }
}

V3 face(bool front,float y,float z,float depth=0) {
    float x=front ? nose:-tail;
    return {(front?1.f:-1.f)*(x-turn(front,y)+depth),y,z};
}

float mouth(bool front,float y,bool upper) {
    if(front) return upper ? section(y,{{0,.42f},{.27f,.456f},{.522f,.433f},{.739f,.447f},{.914f,.483f}})
                           : .191f+.037f*smooth(.416f,.526f,y)+.074f*smooth(.729f,.914f,y);
    return upper ? .555f+.022f*smooth(.423f,.89f,y)
                 : .308f+.051f*smooth(.296f,.697f,y);
}

V3 skirt(bool front,float y,float v) {
    V3 p=face(front,y,sill(front?nose:tail));
    if(!front) p.x+=.141f*smooth(.295f,.595f,y)*smooth(.93f,.785f,y);
    return lerp(p,face(front,y,mouth(front,y,false)),v);
}

void valance(Geo g,bool front,Mat paint) {
    float x=front?nose:tail, width=breadth(x);
    auto rim=[&](float y,bool upper) {
        return face(front,y,mouth(front,y,upper));
    };
    auto meet=[&](bool inner,int n) {
        skin(g,paint,n,2,[&](float u,float v) {
            V3 p=inner?deck(x,u):wing(x,u);
            return lerp(rim(p.y,true),p,v);
        },!front);
    };
    meet(true,centerSteps);
    meet(false,wingSteps);
    auto recess=[&](float u,float v,float depth) {
        float y=u*width;
        return lerp(rim(y,false),rim(y,true),v)-forward*((front?1.f:-1.f)*depth*(.06f+.94f*smooth(1,.93f,u)));
    };
    skin(g,well,32,2,[&](float u,float v){return recess(u,v,.084f);},!front);
    skin(g,paint,1,1,[&](float u,float v){return recess(1,v,.084f*u);},!front);
    for(float d:{0.f,1.f}) {
        skin(g,carbon,32,1,[&](float u,float v){return recess(u,d,.084f*v);},front==(d>0));
    }
    auto apron=[&](float u,float v){return skirt(front,u*width,v);};
    skin(g,front?paint:carbon,32,2,apron,!front);
    auto splitter=[&](float u,float v) {
        V3 p=apron(u,0);
        p.z=lerp(front?.099f:.12f,p.z,v);
        p.y+=.039f*u*(1-v);
        p.x+=(front?.035f:-.028f)*u*u*(1-v);
        return p;
    };
    skin(g,carbon,32,1,splitter,!front);
    skin(g,graphite,32,1,[&](float u,float v){
        float t=.196f+.804f*u;
        return splitter(t,.075f+.128f*v)+forward*(front?.002f:-.002f);
    },!front);
    skin(g,well,32,1,[&](float u,float v){
        return lerp(splitter(u,0),{front?2.131f:-2.182f,.922f*u,.114f},v);
    },front);
    V3 a=splitter(1,0), b=splitter(1,1), c=flank(front?2.11f:-2.139f,1);
    V3 d{front?2.131f:-2.182f,.922f,.114f};
    if(front) g.quad(d,c,b,a,carbon);
    else g.quad(a,b,c,d,carbon);
}

// A pair of rolled copper spars carry the central comb and separate the brake ducts.
void intake(Geo g,Mat paint) {
    for(int i=0;i<17;++i) {
        float y=.014f+.027f*i;
        auto tooth=[&](float u,float v) {
            float w=y*(.91f+.09f*v)+.008f*u;
            return face(true,w,lerp(mouth(true,w,false),mouth(true,w,true),v),
                        -.042f+.021f*std::sin(Pi*v)-.004f*u);
        };
        skin(g,graphite,1,5,tooth);
        skin(g,nickel,1,5,[&](float u,float v){return tooth(.38f*u,v)+forward*.0015f;});
    }
    for(int i=0;i<7;++i) {
        skin(g,carbon,14,1,[&](float u,float v){
            float y=.478f*u;
            return face(true,y,lerp(mouth(true,y,false),mouth(true,y,true),.08f+.139f*i+.022f*v),-.051f);
        });
    }
    auto spar=[](float u,float v) {
        float y=.419f+.092f*v+.039f*std::sin(Pi*v)+(.11f-.047f*v)*u;
        return face(true,y,lerp(mouth(true,y,false),mouth(true,y,true),v),
                    .021f*std::sin(Pi*v)-.074f*smooth(.42f,1,u));
    };
    skin(g,paint,6,12,spar);
    skin(g,copper,1,12,[&](float u,float v){return spar(u*.099f,v)+forward*.002f;});
    skin(g,carbon,1,12,[&](float u,float v){return spar(0,v)-forward*(.086f*(1-u));});
    skin(g,carbon,1,12,[&](float u,float v){return spar(1,v)-forward*(.041f*u);});
    for(int i=0;i<4;++i) {
        auto vane=[&](float u,float v) {
            float y=lerp(.574f+.012f*i,.813f,u);
            float t=.148f+.218f*i+.071f*u;
            return face(true,y,lerp(mouth(true,y,false),mouth(true,y,true),t)+.021f*v,
                        -.041f+.038f*v-.041f*(1-smooth(0,.135f,u)*smooth(1,.865f,u)));
        };
        skin(g,graphite,12,1,vane);
        skin(g,carbon,12,1,[&](float u,float v){return vane(u,1)-Up*(.009f*(1-v));});
    }
    skin(g,paint,5,9,[](float u,float v) {
        float y=.789f+.125f*u+.011f*std::sin(Pi*v)*(1-u);
        return face(true,y,lerp(mouth(true,y,false),mouth(true,y,true),v),-.081f*(1-u)*(1-u));
    });
}

void headlights(Geo g) {
    auto blade=[](float y,float offset,float depth) {
        float z=.525f+.114f*(y-.703f)+.032f*smooth(.768f,.909f,y);
        return face(true,y,z+offset,depth);
    };
    auto height=[](float y) {
        return .35f+.65f*smooth(.441f,.587f,y)*smooth(.902f,.797f,y);
    };
    for(float z:{-.063f,.056f}) {
        skin(g,seal,24,1,[&](float u,float v) {
            float y=lerp(.441f,.902f,u);
            return blade(y,z*height(y),lerp(-.006f,.003f,v));
        },z>0);
    }
    auto strip=[&](float a,float b,float lo,float hi,float depth,Mat m,int n) {
        skin(g,m,n,1,[&](float u,float v) {
            float y=lerp(a,b,u);
            return blade(y,lerp(lo,hi,v)*height(y),depth);
        });
    };
    strip(.441f,.902f,-.063f,.056f,.003f,seal,24);
    strip(.45f,.896f,-.056f,.05f,.005f,glass(0x0c171e),24);
    strip(.46f,.887f,.029f,.043f,.008f,lit(0xe3f5ff,3.2f),24);
    strip(.478f,.798f,-.049f,-.042f,.008f,nickel,14);
    strip(.817f,.885f,-.037f,-.015f,.008f,lit(0xff922f,1.34f),6);
    for(int i=0;i<5;++i) {
        float y=.52f+.061f*i;
        auto cell=[&](float side,float level,float inset) {
            float w=y+side*lerp(.027f,.019f,inset);
            float h=lerp(lerp(-.036f,.023f,level),lerp(-.025f,.015f,level),inset);
            return blade(w,h*height(w),lerp(.015f,.009f,inset));
        };
        for(float side:{-1.f,1.f}) {
            skin(g,graphite,1,1,[&](float u,float v){return cell(side,u,0)-forward*(.011f*v);},side>0);
            skin(g,steel(0x638297,.16f),1,1,[&](float u,float v){return cell(side,u,v);},side<0);
        }
        for(float level:{0.f,1.f}) {
            skin(g,graphite,2,1,[&](float u,float v){return cell(2*u-1,level,0)-forward*(.011f*v);},level==0);
            skin(g,level==0 ? nickel : graphite,2,1,[&](float u,float v){return cell(2*u-1,level,v);},level>0);
        }
        skin(g,lit(0xe6f3ff,i==3?5.f:2.3f),2,2,[&](float u,float v){
            return cell(2*u-1,v,1)+forward*(.004f*std::sin(Pi*u)*std::sin(Pi*v));
        });
    }
}

void exhaustPair(Geo g) {
    // The paired tips share a rolled heat shield that returns into the swept apron.
    auto shield=[](float u,float v,float depth) {
        float t=18*u;
        float arc=std::min(t,8.f)+clamp(t-9,0,8);
        V2 r=dir(Pi*(1.5f-.125f*arc));
        float y=lerp(.584f,.715f,sat(t-8)-sat(t-17))+r.x*lerp(.065f,.077f,v);
        float z=.249f+r.y*lerp(.065f,r.y<0 ? .067f:.077f,v);
        float h=(z-sill(tail))/(mouth(false,y,false)-sill(tail));
        float x=-2.373f+.031f*smooth(.501f,.799f,y)+.006f*v;
        return V3{lerp(x,skirt(false,y,h).x+.012f,depth),y,z};
    };
    skin(g,graphite,18,1,[&](float u,float v){return shield(u,v,0);},true);
    skin(g,well,18,1,[&](float u,float v){return shield(u,0,v);});
    skin(g,carbon,18,1,[&](float u,float v){return shield(u,1,v);},true);
    for(float y:{.584f,.715f}) {
        V3 lip{-2.424f,y,.249f};
        auto barrel=[&](float a,float b,float r,float s,Mat m) {
            g.cone(lip+forward*a,lip+forward*b,r,s,m,20,false);
        };
        barrel(.047f,.207f,.061f,.071f,graphite);
        barrel(.028f,.047f,.057f,.061f,steel(0x75656c,.31f));
        barrel(.009f,.028f,.056f,.057f,steel(0x526080,.28f));
        barrel(0,.009f,.055f,.056f,nickel);
        // The rolled lip returns into a dark bore, with the tube wall facing inward.
        skin(g,well,20,1,[&](float u,float v) {
            V2 r=dir(Tau*u)*lerp(.049f,.042f,v);
            return lip+V3{.103f*v,r.x,r.y};
        },true);
        g.tube(lip+forward*.079f,lip+forward*.084f,.044f,well,20);
        for(int j=0;j<20;++j) {
            auto pt=[&](int i,float r) {
                V2 p=dir(Tau*i/20.f)*r;
                return lip+V3{0,p.x,p.y};
            };
            g.quad(pt(j,.055f),pt(j,.049f),pt(j+1,.049f),pt(j+1,.055f),nickel);
        }
    }
}

void transom(Geo g,Mat paint) {
    for(int i=0;i<8;++i) {
        float z=.338f+.027f*i;
        float a=i>0 && i<7 ? .209f:0.f;
        skin(g,graphite,21,1,[&](float u,float v) {
            float y=lerp(a,.818f+.006f*i,u);
            return face(false,y,z+.039f*smooth(.211f,.686f,y)+.008f*v,-.043f+.014f*v-.025f*smooth(.916f,1,u));
        },true);
    }
    for(int i=0;i<24;++i) {
        float y=.237f+.025f*i;
        skin(g,carbon,1,3,[&](float u,float v) {
            float w=y-.032f*v+.008f*u;
            return face(false,w,lerp(mouth(false,w,false),mouth(false,w,true),v),-.051f-.003f*u);
        },true);
    }
    skin(g,paint,4,8,[](float u,float v) {
        float y=lerp(.806f+.065f*v,.929f,u);
        return face(false,y,lerp(mouth(false,y,false),mouth(false,y,true),v),-.081f*(1-u)*(1-u));
    },true);
    // Keep the plate face and its fasteners clear.
    g.box({-2.36f,.104f,.434f},{.078f,.208f,.179f},seal);
    g.box({-2.397f,.198f,.434f},{.009f,.009f,.155f},graphite);
    g.box({-2.399f,.131f,.516f},{.008f,.063f,.008f},lit(0xffe7c1,.51f));
    for(float y:{.109f,.284f,.455f,.831f}) {
        float x=face(false,y,.16f).x+.063f;
        auto fin=[&](float v,float h){
            return V3{lerp(x,-1.987f,v),y+.045f*v,lerp(.083f+.021f*v,.231f-.084f*v,h)};
        };
        skin(g,carbon,4,1,fin,true);
        skin(g,carbon,4,1,[&](float u,float v){return fin(u,v)-out*.015f;});
        skin(g,graphite,1,1,[&](float u,float v){return fin(0,v)-out*(.015f*u);});
    }
    // A shallow slatted vent between the two tunnels.
    auto duct=[](float u,float v) {
        float y=u*(.317f+.089f*v);
        return skirt(false,y,.064f+.712f*v)-forward*.004f;
    };
    skin(g,well,16,3,duct,true);
    for(int i=0;i<3;++i)
        skin(g,graphite,16,1,[&](float u,float v){
            return duct(.96f*u,.168f+.284f*i+.071f*v)-forward*.004f;
        },true);
    exhaustPair(g);
}

// A bowed floating lip over the boat tail, carried on two pairs of knife edges.
void lip(Geo g,Mat paint) {
    auto foil=[](float u,float v) {
        float x=lerp(-2.411f,-2.243f,v)+.183f*u*u*u;
        float z=.793f+.062f*u*u-.022f*v+.009f*std::sin(Pi*v);
        return V3{x,u*(.855f-.054f*v),z};
    };
    skin(g,paint,24,5,foil,true);
    skin(g,carbon,24,5,[&](float u,float v){return foil(u,v)-Up*(.016f+.009f*v);});
    skin(g,copper,24,1,[&](float u,float v){return foil(u,0)-Up*(.005f*v);});
    skin(g,carbon,24,1,[&](float u,float v){return foil(u,0)-Up*(.005f+.011f*v);});
    skin(g,carbon,24,1,[&](float u,float v){return foil(u,1)-Up*(.025f*v);},true);
    skin(g,carbon,5,1,[&](float u,float v){return foil(1,u)-Up*((.016f+.009f*u)*v);});
    for(float u:{.255f,.792f}) {
        V3 p=foil(u,.52f);
        g.beam(p-Up*.019f,p+V3{.017f,0,-.093f},.024f,.056f,carbon);
    }
}

V3 stopPoint(float y,float z,float depth,float sign=1) {
    depth-=.007f*smooth(.572f,.21f,y)*smooth(.011f,.019f,depth);
    V3 p=face(false,y,.647f+.046f*(y-.694f)+.027f*smooth(.741f,.915f,y)+z,depth);
    p.y*=sign;
    return p;
}

void tailLights(Geo g) {
    auto ribbon=[&](float left,float right,float lo,float hi,float depth,Mat mat) {
        skin(g,mat,24,1,[&](float u,float v) {
            return stopPoint(lerp(left,right,u),lerp(lo,hi,v),depth);
        },true);
    };
    for(float z:{-.058f,.049f})
        skin(g,onyx,24,1,[&](float u,float v) {
            return stopPoint(.912f*u,z,lerp(-.006f,.003f,v));
        },z<0);
    ribbon(0,.912f,-.058f,.049f,.003f,onyx);
    ribbon(.112f,.901f,-.046f,.039f,.006f,glass(0x321219));
    ribbon(.161f,.895f,.023f,.031f,.01f,lit(0xfb1a0e,1.24f));
    ribbon(.189f,.881f,-.013f,.014f,.012f,garnet);
    ribbon(.235f,.397f,-.042f,-.021f,.01f,graphite);
    for(int i=0;i<13;++i) {
        float y=.412f+.036f*i;
        skin(g,lit(0xf41b0d,.91f),2,1,[&](float u,float v){
            return stopPoint(y+.028f*u-.017f*v,-.042f+.024f*v,.013f+.004f*v);
        },true);
        skin(g,garnet,2,1,[&](float u,float v){
            return stopPoint(y+.028f*u,-.042f,.013f-.007f*v);
        },true);
    }
}

} // namespace

void monarch(Geo g,const Spec& s,Mesh* hood) {
    Mesh right,lid;
    Geo body{right};
    Mat paint=lacquer(s.color);
    hull(body,paint,s);
    skin(body,paint,14,centerSteps,[](float u,float v){return deck(lerp(tail,hatch,u),v);});
    skin(body,paint,7,centerSteps,[](float u,float v){return deck(lerp(latch,nose,u),v);});
    clamshell(Geo{lid},body,paint);
    canopy(body,paint);
    doors(body,paint);
    mirror(body,paint);
    valance(body,true,paint);
    valance(body,false,paint);
    intake(body,paint);
    headlights(body);
    transom(body,paint);
    lip(body,paint);
    tailLights(body);
    mirrorBody(g,right);
    g.tube({-2.402f,0,.606f},{-2.415f,0,.606f},.019f,graphite,12);
    g.tube({-2.414f,0,.606f},{-2.418f,0,.606f},.012f,glass(0x233e51),12);
    mirrorBody(hood ? Geo{*hood}:g,lid);
}

void monarchLamps(Geo g,Mat brake,bool reversing) {
    for(float sign:{-1.f,1.f}) {
        auto strip=[&](float a,float b,float z,float h,Mat m,int n) {
            for(int i=0;i<n;++i) {
                float y=lerp(a,b,float(i)/n), w=lerp(a,b,float(i+1)/n);
                if(sign>0) std::swap(y,w);
                g.quad(stopPoint(y,z-h,.019f,sign),stopPoint(w,z-h,.019f,sign),
                       stopPoint(w,z+h,.019f,sign),stopPoint(y,z+h,.019f,sign),m);
            }
        };
        strip(.201f,.694f,0,.009f,brake,9);
        strip(.694f,.874f,0,.009f,brake,9);
        if(reversing) strip(.243f,.389f,-.0315f,.007f,lit(0xfff6e8,6),3);
    }
}

} // namespace night

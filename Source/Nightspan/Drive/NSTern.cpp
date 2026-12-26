#include "NSCoachwork.h"

namespace night {
namespace {
constexpr Mat voids{0x070a0d,.86f}, carbon{0x192129,.32f,.38f}, weave{0x2b343c,.4f,.36f};
constexpr Mat gasket=rubber(0x11161b), suede{0x30363c,.85f}, hide{0x171c20,.61f};
constexpr Mat black=steel(0x37404a), titanium=steel(0xa6afb1,.23f), nickel=steel(0xdadad4,.17f);
constexpr Mat bronze=steel(0xd09c58,.26f), blue=steel(0x515d85,.24f);
constexpr Mat garnet{0x8d0712,.19f,.38f,.15f}, red=lit(0xff101c,1.25f);
constexpr V3 X{1,0,0}, Y{0,1,0};
constexpr float end=2.1745f, axle=1.281f, lip=.374f, sill=.122f;
constexpr float bulkhead=-.562f, dash=.436f, hinge=.69f, latch=1.86f;
constexpr int archSteps=26, deckSteps=6, wingSteps=10;

// A narrow waist between four raised wings, with the keel falling away below the lamps.
float width(float x) {
    return section(x,{{-end,.928f},{-1.83f,.975f},{-axle,.997f},{-.924f,.984f},
        {-.585f,.921f},{-.12f,.847f},{.37f,.866f},{.956f,.96f},{axle,.984f},
        {1.63f,.963f},{1.92f,.925f},{end,.875f}});
}
float shoulder(float x) {
    return section(x,{{-end,.625f},{-1.91f,.69f},{-1.55f,.798f},{-axle,.814f},
        {-.963f,.771f},{-.645f,.71f},{-.312f,.571f},{.026f,.524f},{.443f,.625f},
        {.876f,.72f},{axle,.776f},{1.53f,.742f},{1.79f,.628f},{end,.455f}});
}
float rail(float x) {
    return section(x,{{-end,.514f},{-1.236f,.582f},{bulkhead,.653f},{.032f,.632f},
        {dash,.631f},{hinge,.44f},{1.165f,.392f},{1.62f,.399f},{latch,.361f},{end,.328f}});
}
float crown(float x) {
    return section(x,{{-end,.657f},{-1.97f,.654f},{-1.55f,.699f},{bulkhead,.73f},
        {-.32f,.607f},{.011f,.594f},{dash,.714f},{hinge,.691f},{1.125f,.605f},
        {1.688f,.479f},{1.966f,.45f},{end,.394f}});
}
V3 wrap(float x,float y,float z) {
    float t=y/width(x), q=t*t;
    float nose=smooth(1.723f,end,x)*(.072f+.051f*q+.124f*q*q*q);
    float tail=smooth(-1.744f,-end,x)*(.094f+.016f*q+.102f*q*q*q*q);
    return {x+tail-nose,y,z};
}
V3 deck(float x,float t) {
    float channels=smooth(hinge,.946f,x)*smooth(1.99f,1.68f,x);
    float z=crown(x)-.02f*t*t+channels*(.018f*smooth(.38f,0,t)-.036f*smooth(.32f,.69f,t));
    return wrap(x,t*rail(x),z);
}
V3 wing(float x,float t) {
    V3 p=deck(x,1);
    float h=shoulder(x), w=width(x), span=w-p.y;
    float muscle=smooth(.58f,1.05f,std::abs(x))*smooth(2.114f,1.684f,std::abs(x));
    float rise=std::max(h,p.z)+.046f+.028f*muscle;
    V3 a=bezier({x,p.y,p.z},{x,p.y+.33f*span,p.z+.025f+muscle*.211f},
                {x,w-.011f,rise+.014f},{x,w,h},t);
    // Pinch a highlight along the outside, leaving a broad tire crown under the skin.
    a.z+=muscle*(.047f*std::sin(Pi*t)*smooth(.02f,.45f,t)
        -.016f*smooth(.34f,.08f,t)*smooth(0,.18f,t));
    return wrap(x,a.y,a.z);
}
V3 sidewall(float x,float v) {
    float waist=smooth(.9f,.341f,std::abs(x));
    float fold=smooth(.04f,.62f,v)*smooth(.96f,.63f,v);
    // Let the duct deepen toward the rear arch without cutting through the cockpit.
    float w=width(x), depth=smooth(.842f,1.f,w);
    float tuck=.043f*v*v+.017f*std::sin(v*Pi)+waist*(.026f*v+depth*(.02f*v+.106f*fold));
    return wrap(x,w-tuck,lerp(shoulder(x),sill,v));
}

V2 opening(float center,float u) {
    float k=2*u-1;
    constexpr float arc=1-4.f/archSteps;
    float a=1.496f*clamp(k/arc,-1,1), leg=sat((std::abs(k)-arc)/(1-arc));
    float r=center>0 ? .326f : .345f;
    float lift=(r+.012f)*std::cos(a);
    if (center>0) lift*=1+.236f*std::sin(a)*std::sin(a);
    return {center+lerp(.362f*std::sin(a),std::copysign(lip,k),leg),
            lerp(r+.085f+lift,sill,leg)};
}

void shell(Geo g,Mat paint) {
    auto band=[&](float x0,float x1,int n,float center=0) {
        bool cockpit=x0>=bulkhead && x1<=dash;
        auto line=[&](float u) { return center==0 ? V2{lerp(x0,x1,u),sill} : opening(center,u); };
        if (!cockpit && (x1<=hinge || x0>=latch))
            skin(g,paint,n,deckSteps,[&](float u,float v){return deck(line(u).x,v);});
        skin(g,paint,n,wingSteps,[&](float u,float v){return wing(line(u).x,v);});
        auto flank=[&](float u,float v) {
            auto p=line(u);
            return sidewall(p.x,v*(shoulder(p.x)-p.y)/(shoulder(p.x)-sill));
        };
        skin(g,paint,n,6,flank);
        float inner=x1<bulkhead ? .605f : .443f;
        auto floor=[&](float u,float v){return wrap(line(u).x,inner*v,sill);};
        skin(g,carbon,n,1,floor,true);
        if (!center) {
            skin(g,carbon,n,2,[&](float u,float v){return lerp(floor(u,1),flank(u,1),v);},true);
            return;
        }
        // Return only the lip over the tire. The inner shield falls below the bonnet channels.
        auto lipEdge=[&](float u,float v) {
            V3 a=flank(u,1);
            return a-Y*(v*.017f)+Up*(v*.003f);
        };
        skin(g,paint,n,1,lipEdge);
        auto liner=[&](float u,float v) {
            V3 a=lipEdge(u,1);
            float y=lerp(a.y,inner,v);
            float f=sat((y-rail(a.x))/(width(a.x)-rail(a.x)));
            float limit=wing(a.x,f*.83f).z-.013f;
            return V3{a.x,y,lerp(a.z,std::min(a.z,limit),smooth(.55f,1,v))};
        };
        skin(g,gasket,n,5,liner);
        skin(g,voids,n,1,[&](float u,float v){
            V3 a=liner(u,1);
            return V3{a.x,a.y,lerp(a.z,sill-.004f,v)};
        });
    };
    band(-end,-axle-lip,10);
    band(-axle-lip,-axle+lip,archSteps,-axle);
    band(-axle+lip,bulkhead,7);
    band(bulkhead,dash,19);
    band(dash,hinge,6);
    band(hinge,axle-lip,5);
    band(axle-lip,axle+lip,archSteps,axle);
    band(axle+lip,latch,5);
    band(latch,end,8);
}

// Both sides and underside move as a single part. The cowl, cooling pack and dampers stay put.
void bonnet(Geo lid,Geo g,Mat paint) {
    auto point=[](float u,float v,float depth=0.f) {
        float x=lerp(hinge+.003f,latch-.003f,u);
        return deck(x,v*(1-.004f/rail(x)))-Up*depth;
    };
    constexpr int n=22,m=8;
    skin(lid,paint,n,m,[&](float u,float v){return point(u,v);});
    skin(lid,carbon,n,m,[&](float u,float v){return point(u,v,.019f);},true);
    skin(lid,weave,n,1,[&](float u,float v){return point(u,1,.019f*v);});
    for (float edge : {0.f,1.f})
        skin(lid,weave,m,1,[&](float u,float v){return point(edge,u,.019f*v);},edge==1);
    // Raised extraction vanes over a tapered channel. Closed returns travel with the lid.
    auto duct=[&](float u,float v) {
        return point(.105f+.548f*u+.054f*v,lerp(.376f+.292f*u,.902f-.046f*u,v))+Up*.006f;
    };
    auto relief=[&](Mat finish,int nx,int ny,auto top,float depth) {
        auto bottom=[&](float u,float v){return top(u,v)-Up*depth;};
        skin(lid,finish,nx,ny,top);
        skin(lid,carbon,nx,ny,bottom,true);
        for (float edge:{0.f,1.f}) {
            skin(lid,black,nx,1,[&](float u,float v){return top(u,edge)-Up*(depth*v);},edge==0);
            skin(lid,black,ny,1,[&](float u,float v){return top(edge,u)-Up*(depth*v);},edge==1);
        }
    };
    relief(voids,9,4,duct,.009f);
    for (int j=0;j<5;++j) {
        float t=.042f+j*.186f;
        relief(weave,1,5,[&](float u,float v){
            return duct(t+.087f*u,v)+Up*(.008f+.022f*(1-u)*std::sin(v*Pi));
        },.011f);
    }
    for (float u:{.071f,.91f}) {
        V3 at=point(u,.826f);
        lid.tube(at-Up*.009f,at+Up*.008f,.024f,gasket,12);
        lid.tube(at+Up*.007f,at+Up*.011f,.016f,titanium,10);
        lid.beam(at-X*.009f+Up*.012f,at+X*.009f+Up*.012f,.004f,.002f,black);
    }
    // A recessed belt surrounding the opening doubles as the shut line.
    skin(g,gasket,n,1,[](float u,float v){
        return deck(lerp(hinge,latch,u),.915f+.1f*v)-Up*.009f;
    });
    for (float x:{hinge,latch})
        skin(g,gasket,2,10,[&](float u,float v){return deck(x+.058f*(u-.5f),v)-Up*.009f;});
    skin(g,voids,n,1,[](float u,float v){
        float x=lerp(hinge,latch,u);
        auto p=deck(x,.968f)-Up*.011f;
        return lerp(p,V3{x,p.y,.226f},v);
    },true);
    for (float x:{hinge,latch})
        skin(g,voids,10,1,[&](float u,float v){
            V3 p=deck(x,.968f*u)-Up*.011f;
            return lerp(p,V3{x,p.y,.226f},v);
        },x==hinge);
    g.box({1.275f,.211f,.219f},{1.18f,.422f,.018f},voids);
    g.box({1.476f,.149f,.309f},{.486f,.298f,.142f},weave);
    for (int i=0;i<12;++i)
        g.beam({1.255f+i*.039f,0,.384f},{1.255f+i*.039f,.28f,.384f},.015f,.016f,black);
    V3 a{.849f,.122f,.495f}, b{1.21f,.358f,.403f};
    g.tube(a,b,.034f,black,12);
    for (int i=0;i<9;++i)
        g.tube(lerp(a,b,.04f+i*.09f),lerp(a,b,.083f+i*.09f),.045f,bronze,10,false);
    g.tube(b,{1.286f,.44f,.323f},.015f,nickel,10);
    g.beam({.8f,0,.535f},{.897f,.382f,.53f},.044f,.037f,titanium);
    g.box({.865f,.184f,.387f},{.224f,.296f,.186f},carbon);
    g.tube({1.007f,.257f,.299f},{1.007f,.257f,.477f},.058f,titanium,14);
    g.tube({1.007f,.257f,.473f},{1.007f,.257f,.496f},.052f,black,12);
}

// The end surfaces share their perimeter with the fenders. A recessed graphite face
// sits between the curled upper lip and the separate lower ground-effect plane.
V3 fascia(float x,float u,float v) {
    V3 a=u<=.5f ? deck(x,u*2) : wing(x,2*u-1);
    V3 b=sidewall(x,v);
    float t=a.y/width(x);
    V3 p=wrap(x,t*b.y,lerp(a.z,sill,v));
    float relief=smooth(1,.84f,t);
    float cut=x<0 ? section(v,{{0,-.042f},{.072f,-.044f},{.15f,.009f},{.63f,.039f},{1,.075f}})
                  : section(v,{{0,-.022f},{.15f,-.048f},{.33f,.036f},{.83f,.062f},{1,-.009f}});
    p.x-=(x>0 ? 1.f : -1.f)*relief*cut*smooth(0,.067f,v)*smooth(1,.833f,v);
    return p;
}
void ends(Geo g,Mat paint) {
    for (float x:{-end,end}) {
        auto strip=[&](float a,float b,int n,Mat finish) {
            for (int i:{0,1})
                skin(g,finish,i ? wingSteps : deckSteps,n,[&](float u,float v){
                    return fascia(x,(i+u)*.5f,lerp(a,b,v));
                },x>0);
        };
        float split=x<0 ? .105f : .235f;
        strip(0,split,4,paint);
        strip(split,split+.019f,1,weave);
        strip(split+.019f,.81f,5,voids);
        strip(.81f,1,3,carbon);
    }
}

V3 splitter(float u,float v) {
    float y=.945f*u;
    float x=end-.062f*u*u-.264f*u*u*u*u;
    return {lerp(1.689f+.037f*u,x,v),y,.094f+.03f*(1-v)+.049f*smooth(.38f,.61f,u)
        -.041f*smooth(.61f,.93f,u)+.026f*smooth(.935f,1,u)};
}
void intake(Geo g,Mat paint) {
    skin(g,carbon,28,4,splitter,true);
    skin(g,gasket,28,4,[](float u,float v){return splitter(u,v)-Up*.021f;});
    skin(g,weave,28,1,[](float u,float v){return splitter(u,1)-Up*(v*.021f);},true);
    skin(g,black,4,1,[](float u,float v){return splitter(1,u)-Up*(v*.021f);});
    skin(g,paint,10,1,[](float u,float v){return splitter(.646f+.35f*u,.976f+.024f*v)+Up*.002f;},true);
    // A hanging keel and a pair of twisting vertical fences divide three intake paths.
    skin(g,paint,9,8,[](float u,float v){
        float y=u*lerp(.103f,.426f,v);
        float x=2.157f-.052f*u*u-.052f*std::sin(Pi*v);
        return V3{x,y,lerp(.096f,.371f-.023f*u,v)};
    });
    skin(g,carbon,8,2,[](float u,float v){
        return V3{2.105f-.052f*std::sin(Pi*u)-.154f*v,lerp(.103f,.426f,u),lerp(.096f,.348f,u)};
    },true);
    for (int i=0;i<3;++i) {
        skin(g,black,14,1,[&](float u,float v){
            float y=.243f+.058f*i+(.606f-.058f*i)*u;
            return V3{2.047f-.102f*u*u+.013f*v,y,.16f+.049f*i+.013f*u-.011f*v};
        },true);
    }
    auto fence=[](float u,float v) {
        V3 p=bezier({2.108f,.509f,.126f},{2.068f,.625f,.183f},
                    {2.02f,.566f,.352f},{2.016f,.894f,.392f},u);
        return p+V3{-.21f*v,.058f*v,.038f*v};
    };
    skin(g,paint,12,4,fence,true);
    skin(g,weave,12,4,[&](float u,float v){return fence(u,v)+Y*.022f-Up*.014f;});
    skin(g,paint,12,1,[&](float u,float v){return fence(u,0)+(Y*.022f-Up*.014f)*v;},true);
    skin(g,paint,7,3,[](float u,float v) {
        V3 a=splitter(.885f+.112f*v,.97f);
        V3 b=sidewall(end,.045f+.169f*(1-v));
        return bezier(a,a+V3{.025f,.012f,.133f},b+V3{.086f,.015f,-.062f},b,u);
    },true);
    for (int i=0;i<2;++i) {
        auto flick=[&](float u,float v) {
            V3 a=sidewall(lerp(1.769f,2.115f,u),.6f+.193f*i);
            return a+V3{.11f*u*v,-.004f+v*(.081f-.049f*u),.057f*(1-u)*v};
        };
        skin(g,weave,9,3,flick);
        skin(g,carbon,9,3,[&](float u,float v){return flick(u,v)-Up*.009f;},true);
        skin(g,black,9,1,[&](float u,float v){return flick(u,1)-Up*(v*.009f);});
        for (float edge:{0.f,1.f})
            skin(g,black,3,1,[&](float u,float v){return flick(edge,u)-Up*(v*.009f);},edge>0);
    }
}

void projectors(Geo g) {
    // The blade dives into the wheel crown, then curls around two recessed projectors.
    auto brow=[](float u,float v) {
        V3 a=bezier({2.068f,.464f,.379f},{2.202f,.657f,.401f},
                    {2.044f,.85f,.407f},{1.89f,.919f,.448f},u);
        V3 b=wing(1.779f-.125f*u,.354f+.464f*u);
        return bezier(a,a+V3{.019f,0,.159f},b+V3{.117f,.016f,-.029f},b+Up*.008f,v);
    };
    skin(g,carbon,14,7,brow);
    skin(g,glass(0x1a2b36,.32f),14,7,[&](float u,float v){
        return brow(.044f+.915f*u,.064f+.88f*v)+V3{.004f,0,.005f};
    });
    for (float edge:{0.f,1.f})
        skin(g,gasket,9,1,[&](float u,float v){
            return brow(edge,u)-V3{.155f,0,.073f}*v;
        },edge==0);
    skin(g,black,14,1,[&](float u,float v){return brow(u,0)-V3{.174f,0,.061f}*v;},true);
    for (int j:{0,1}) {
        V3 p=j ? V3{2.096f,.762f,.47f} : V3{2.131f,.649f,.449f};
        V3 axis=unit(V3{1,.39f+.33f*j,.17f});
        float r=j ? .043f : .051f;
        g.cone(p-axis*.071f,p,r*1.21f,r*1.06f,black,16,false);
        g.cone(p,p+axis*.005f,r*1.06f,r*.9f,titanium,16,false);
        g.cone(p+axis*.005f,p+axis*.007f,r*.9f,r*.78f,voids,16,false);
        g.tube(p+axis*.006f,p+axis*.009f,r*.78f,glass(0x86bfd1),14);
        g.cone(p+axis*.009f,p+axis*.014f,r*.66f,r*.49f,lit(0x99d7ed,1.3f),14,false);
        g.tube(p+axis*.014f,p+axis*.016f,r*.49f,lit(0xe2f7ff,4.4f),14);
    }
    for (int i=0;i<2;++i)
        skin(g,i ? titanium : lit(0xd4faff,2.7f),20,1,[&](float u,float v) {
            float rise=.114f+.225f*smooth(0,.34f,u)+.323f*std::pow(u,4.f);
            return brow(.044f+.903f*u,rise+.083f*i+v*(i ? .019f : .058f))+V3{.011f,0,.011f};
        });
    skin(g,lit(0xff922c,.85f),6,1,[&](float u,float v){
        return brow(.897f+.047f*v,.11f+.31f*u)+V3{.009f,.006f,.009f};
    },true);
}

// Split red feather, with a turned-down tip following the rear wheel shoulder.
V3 feather(float u,float v) {
    float k=2*u-1;
    return {-2.148f+.051f*k*k+.116f*k*k*k*k*smooth(.16f,1,k),
            .715f+.21f*k,.584f+.061f*k-.028f*k*k-.061f*smooth(.64f,1,k)+v*(.017f-.007f*k*k)};
}
V3 backup(float u,float v) {
    return {-2.114f+.021f*u,.518f+.111f*u,.398f+.017f*u+.014f*v};
}

void tailLights(Geo g) {
    skin(g,carbon,22,4,[](float u,float v){
        float t=2*v-1;
        return feather(u,4.58f*t)+X*(.017f+.047f*t*t);
    },true);
    for (float edge:{-1.f,1.f}) {
        skin(g,black,18,1,[&](float u,float v){
            return feather(u,4.58f*edge)+X*(.064f+.156f*v);
        },edge>0);
        skin(g,garnet,18,3,[&](float u,float v){
            return feather(u,edge*(.816f+v*2.245f))+X*(.003f+.017f*v);
        },edge>0);
        skin(g,red,20,1,[&](float u,float v){
            return feather(u,edge*(1.237f+v*.497f))-X*.002f;
        },edge>0);
    }
    for (float edge:{0.f,1.f})
        skin(g,carbon,4,1,[&](float u,float v) {
            float t=2*u-1;
            return feather(edge,4.58f*t)+X*(.017f+.047f*t*t+.156f*v);
        },edge==0);
    skin(g,garnet,16,1,[](float u,float v){return feather(u,1.632f*v-.816f)+X*.003f;},true);
    skin(g,red,14,1,[](float u,float v){
        V3 p=bezier({-2.134f,0,.566f},{-2.123f,.21f,.561f},
                    {-2.078f,.291f,.636f},{-2.087f,.535f,.51f},u);
        return p+Up*(v*(.01f-.005f*u));
    },true);
    skin(g,black,4,1,[](float u,float v){return backup(u*1.14f-.07f,2*v-.5f)+X*.004f;},true);
    skin(g,carbon,4,1,[](float u,float v){return backup(u,1.5f)+X*(.004f+.13f*v);});
    // Swept reflector blades hang from the lower edge of the split lamp.
    for (int i=0;i<4;++i) {
        float t=.52f+.093f*i;
        auto blade=[&](float u,float v) {
            V3 root=feather(t+.045f*u,-4.58f)+X*.064f;
            V3 tip{-2.086f+.014f*i,.704f+.039f*i+.011f*u,.444f+.013f*i};
            return lerp(root,tip,v);
        };
        skin(g,garnet,1,1,blade);
        for (float edge:{0.f,1.f})
            skin(g,edge==0 ? black : weave,1,1,[&](float u,float v){
                return blade(edge,u)+X*(.057f*v);
            },edge>0);
        skin(g,black,1,1,[&](float u,float v){return blade(u,1)+X*(.057f*v);});
    }
}

void exhaustTip(Geo g) {
    constexpr V3 pipe{-2.178f,.36f,.46f};
    // Double wall with a bronze inner cone and an unlit, recessed bore.
    auto turn=[&](Mat finish,V2 a,V2 b) {
        skin(g,finish,20,1,[&](float u,float v){
            V2 q=lerp(a,b,v), r=dir(Tau*u);
            return pipe+V3{q.x,q.y*r.x,q.y*r.y};
        },true);
    };
    turn(black,{.16f,.111f},{.061f,.099f});
    turn(titanium,{.061f,.099f},{.057f,.09f});
    turn(weave,{.057f,.09f},{.137f,.072f});
    turn(blue,{.141f,.067f},{.018f,.061f});
    turn(titanium,{.018f,.061f},{0,.055f});
    turn(nickel,{0,.055f},{.001f,.05f});
    turn(bronze,{.001f,.05f},{.016f,.049f});
    turn(voids,{.016f,.049f},{.117f,.043f});
    g.tube(pipe+X*.106f,pipe+X*.114f,.048f,voids,16);
    for (int i=0;i<12;++i) {
        V2 r=dir(Tau*i/12);
        V3 p=pipe+V3{.054f,.081f*r.x,.081f*r.y};
        g.tube(p,p+X*.055f,.0035f,bronze,5);
    }
}

float ramp(float u) {
    return section(u,{{0,.242f},{.187f,.232f},{.37f,.263f},{.651f,.343f},{.826f,.327f},{1,.19f}});
}
void diffuser(Geo g,Mat paint) {
    auto venturi=[](float u,float v) {
        return V3{lerp(-2.163f+.15f*u*u*u*u,-1.702f,v),.923f*u,
            lerp(ramp(u),.081f,v*(2-v))};
    };
    skin(g,carbon,24,4,venturi,true);
    skin(g,voids,24,4,[&](float u,float v){return venturi(u,v)-Up*.017f;});
    skin(g,weave,24,1,[&](float u,float v){return venturi(u,0)-Up*(v*.017f);});
    for (float t:{.103f,.247f,.517f,.817f,.981f}) {
        auto fin=[&](float u,float v,float side) {
            V3 p=venturi(t,.739f*u);
            p.x-=.008f;
            p.y+=side*.007f-.019f*u;
            p.z=lerp(.065f+.007f*u,p.z+.003f,v);
            return p;
        };
        for (float side:{-1.f,1.f})
            skin(g,weave,7,1,[&](float u,float v){return fin(u,v,side);},side>0);
        // A folded leading edge stiffens the tall fins under the outer tunnels.
        if (t>.5f && t<.9f) {
            auto ridge=[&](float u){return fin(0,u,0)-X*.009f;};
            skin(g,black,1,1,[&](float u,float v){return lerp(fin(0,u,-1),ridge(u),v);});
            skin(g,titanium,1,1,[&](float u,float v){return lerp(ridge(u),fin(0,u,1),v);});
            g.tri(fin(0,0,-1),ridge(0),fin(0,0,1),gasket);
            g.tri(fin(0,1,1),ridge(1),fin(0,1,-1),weave);
        } else {
            skin(g,t>.9f ? paint : black,1,1,[&](float u,float v){return fin(0,u,2*v-1);});
        }
        skin(g,gasket,7,1,[&](float u,float v){return fin(u,0,2*v-1);},true);
    }
    skin(g,paint,14,3,[&](float u,float v) {
        V3 p=venturi(.509f+.491f*u,0);
        return p+V3{.146f*v,.012f*v,.02f+.01f*std::sin(Pi*v)};
    },true);
    skin(g,paint,14,1,[&](float u,float v){
        return venturi(.509f+.491f*u,0)+Up*(.02f*v);
    },true);
    skin(g,carbon,6,2,[&](float u,float v) {
        return lerp(venturi(1,u),sidewall(lerp(-end,-1.704f,u),.41f),v);
    },true);
    // A short view of the inboard rockers through the cross-braced tail.
    V3 joint{-2.076f,.487f,.488f}, knuckle{-2.048f,.823f,.339f};
    g.tube(joint,knuckle,.013f,titanium,8);
    g.tube(joint,lerp(joint,knuckle,.289f),.022f,black,10);
    g.tube(lerp(joint,knuckle,.289f),lerp(joint,knuckle,.357f),.019f,bronze,8);
    g.tube(joint-X*.012f,joint+X*.06f,.031f,weave,10);
    g.tube(joint-X*.016f,joint-X*.011f,.015f,nickel,6);
    // Fine diagonal cooling grid behind the lamps and silencer cups.
    for (int i=0;i<20;++i) {
        float y=.042f*i;
        V3 p{-2.066f+.035f*y*y,y,.245f+.087f*smooth(.2f,.57f,y)};
        V3 q{-2.061f+.032f*y*y,y+.065f,.565f};
        g.beam(p,q,.005f,.005f,weave);
        g.beam(p+Y*.065f+X*.004f,q-Y*.065f+X*.004f,.004f,.005f,carbon);
    }
    // A blade bridges the outer diffuser corner to the rear arch return.
    skin(g,carbon,10,3,[&](float u,float v){
        V3 p=venturi(1,u);
        return lerp(p,sidewall(lerp(-end,-1.704f,u),1),v);
    });
    g.box({-2.09f,.102f,.347f},{.113f,.204f,.177f},carbon);
    g.box({-2.144f,.095f,.347f},{.009f,.19f,.156f},gasket);
    g.tube({-2.15f,.196f,.347f},{-2.144f,.196f,.347f},.005f,titanium,6);
    g.beam({-2.078f,.212f,.308f},{-2.146f,.207f,.424f},.019f,.015f,black);
}

V3 fairing(float u,float v) {
    float x=lerp(-1.829f,bulkhead,u), a=Pi*v;
    float y=.347f+.114f*std::sin(Pi*u);
    float radius=section(u,{{0,.039f},{.28f,.104f},{.693f,.168f},{.942f,.199f},{1,.189f}});
    float peak=section(u,{{0,.677f},{.208f,.772f},{.504f,.904f},{.88f,1.031f},{.95f,1.039f},{1,1.009f}});
    float base=crown(x)-.05f;
    return {x,y-radius*std::cos(a),lerp(base,peak,std::sin(a))};
}

void streamliner(Geo g,Mat paint) {
    skin(g,carbon,20,14,fairing);
    // Thin enamel return on the crown, with a separate intake hoop at the leading edge.
    skin(g,paint,18,2,[](float u,float v){
        return fairing(.045f+.858f*u,.548f+.071f*v)+Up*.003f;
    });
    auto rim=[](float u,float v) {
        V3 p=fairing(1,u);
        V3 c{bulkhead,.347f,.703f};
        return lerp(p,c,.21f*v)+X*(.041f*v);
    };
    skin(g,weave,18,2,rim,true);
    skin(g,titanium,18,1,[&](float u,float v){return rim(u,1)-X*(v*.024f);});
    skin(g,voids,18,3,[&](float u,float v){
        V3 p=rim(u,1)-X*.024f;
        return lerp(p,V3{p.x,p.y,.61f},v);
    },true);
    for (int i=0;i<5;++i)
        g.beam({-.537f,.27f,.836f+i*.021f},{-.537f,.424f,.836f+i*.021f},.018f,.009f,black);
    // Deck latches follow the outboard edge of the buttress.
    for (float t:{.283f,.716f}) {
        V3 p=fairing(t,.867f);
        V3 axis=unit(Y+.32f*Up);
        g.tube(p-axis*.004f,p+axis*.008f,.019f,black,12);
        g.tube(p+axis*.007f,p+axis*.012f,.01f,titanium,6);
    }
}

V3 cover(float u,float v) {
    float x=lerp(-1.988f,-.579f,u);
    float y=section(u,{{0,.332f},{.32f,.383f},{.548f,.289f},{.91f,.157f},{1,.137f}});
    float h=.018f+.064f*std::sin(Pi*u);
    return {x,y*v,crown(x)+h*(1-.536f*v*v)};
}
void engine(Geo g,Mat paint) {
    skin(g,voids,24,6,cover);
    skin(g,black,24,1,[](float u,float v){return cover(u,1)-Up*(v*.087f);});
    for (float edge:{0.f,1.f})
        skin(g,gasket,6,1,[&](float u,float v){return cover(edge,u)-Up*(v*.043f);},edge>0);
    // Two exposed cylinder banks, four coil caps per side and a central supercharger drive.
    for (int i=0;i<4;++i) {
        V3 p=cover(.214f+.143f*i,.565f);
        g.tube(p-Up*.014f,p+Up*.016f,.052f,black,12);
        g.tube(p+Up*.016f,p+Up*.019f,.034f,bronze,10);
    }
    skin(g,blue,20,1,[](float u,float v){return cover(u,.286f+.05f*v)+Up*.013f;});
    for (int i=0;i<10;++i) {
        float k=.025f+.091f*i;
        auto vane=[&](float u,float v) {
            float t=k+.071f*u+.036f*v;
            V3 p=cover(t,lerp(.039f/cover(t,1).y,.977f,v));
            return p+Up*(.019f+.034f*(1-u)+.017f*std::sin(Pi*v));
        };
        skin(g,weave,3,7,vane);
        skin(g,i%3==0 ? titanium : black,7,2,[&](float u,float v){
            return vane(0,u)+V3{-.005f*v,0,-.011f*v};
        });
        skin(g,carbon,3,1,[&](float u,float v){return vane(u,1)-Up*(v*.064f);});
    }
    auto keel=[](float u,float v) {
        V3 p=cover(u,0);
        return p+V3{0,v*(.054f-.026f*smooth(.187f,0,u)),.076f-.018f*v*v};
    };
    skin(g,titanium,24,3,keel);
    skin(g,black,24,1,[&](float u,float v){return keel(u,1)-Up*(v*.068f);});
    for (float edge:{0.f,1.f})
        skin(g,black,3,1,[&](float u,float v){return keel(edge,u)-Up*(v*.068f);},edge>0);
    skin(g,black,20,1,[&](float u,float v){return keel(.063f+.875f*u,.13f*v)+Up*.002f;});
    for (float u:{.141f,.459f,.828f}) {
        V3 p=keel(u,.652f);
        g.tube(p-Up*.004f,p+Up*.004f,.009f,black,6);
    }
    // A shallow cantilevered trailing edge over the recessed light panel.
    auto blade=[](float u,float v) {
        float r=u*u;
        return V3{-end+.065f*r+.133f*r*r+.165f*v,.912f*u,
                  .707f+.025f*r-.034f*v+.016f*std::sin(Pi*v)-.091f*r*r*r};
    };
    skin(g,paint,26,5,blade,true);
    skin(g,carbon,26,5,[&](float u,float v){return blade(u,v)-Up*.022f;});
    skin(g,carbon,26,1,[&](float u,float v){return blade(u,0)-Up*(v*.022f);});
    skin(g,black,26,1,[&](float u,float v){return blade(u,1)-Up*(v*.022f);},true);
    for (float t:{.077f,.512f,.875f})
        g.beam(blade(t,.798f)-Up*.009f,blade(t,.57f)-Up*.126f,.024f,.065f,weave);
    skin(g,red,6,1,[&](float u,float v){return blade(u*.174f,0)-Up*(.005f+v*.009f)-X*.001f;});
}

void strakes(Geo g,Mat paint) {
    // Four raised louver edges on the high-pressure side of each rear arch.
    for (int i=0;i<4;++i) {
        auto louver=[&](float u,float v) {
            float x=-1.561f+.094f*i+.071f*u+.088f*v;
            V3 p=wing(x,.215f+.439f*v);
            return p+Up*(.006f+.022f*(1-u)*std::sin(Pi*v));
        };
        skin(g,carbon,2,8,louver);
        skin(g,voids,8,1,[&](float u,float v){return louver(0,u)-Up*(.027f*v);});
        skin(g,black,8,1,[&](float u,float v){return louver(0,u)-Up*(.005f*v)-X*.001f;});
    }
    auto inlet=[](float u,float v) {
        float x=lerp(-.819f+.138f*v,.102f-.235f*v,u);
        float h=lerp(.139f+.148f*u,.934f-.385f*u,v);
        return sidewall(x,h)+Y*(.009f+.018f*(1-u)*std::sin(Pi*v));
    };
    skin(g,voids,15,9,inlet);
    skin(g,weave,9,1,[&](float u,float v){return inlet(1,u)-Y*(.017f*v);},true);
    auto rim=[&](float v) {
        V3 p=inlet(0,v);
        return V3{p.x-.026f,.991f-.073f*v*v,p.z+.014f};
    };
    for (float edge:{0.f,1.f})
        skin(g,edge==0 ? carbon : paint,15,3,[&](float u,float v){
            V3 p=inlet(u,edge);
            return p+(rim(edge)-inlet(0,edge))*(v*(1-u*.97f));
        },edge>0);
    skin(g,carbon,12,4,[&](float u,float v){return lerp(inlet(0,u),rim(u),v);});
    skin(g,paint,12,3,[&](float u,float v){
        return lerp(rim(u),sidewall(-.887f,.121f+.834f*u),v);
    });
    for (int i=0;i<3;++i) {
        auto vane=[&](float u,float v) {
            float k=.29f+i*.189f-.064f*u;
            V3 p=inlet(.68f*u,k);
            V3 reach=lerp(rim(k)-inlet(0,k),V3{0,.006f,.004f},u);
            return p+lerp(-.004f*Y,reach+Up*(.009f*std::sin(Pi*u)),v);
        };
        auto lipEdge=[&](float u){return vane(u,1)-Up*(.019f-.015f*u);};
        skin(g,weave,9,2,vane);
        skin(g,i==1 ? paint : black,9,1,[&](float u,float v){
            return lerp(vane(u,1),lipEdge(u),v);
        });
        skin(g,carbon,9,1,[&](float u,float v){
            return lerp(lipEdge(u),vane(u,0)-Up*.005f,v);
        });
        g.quad(vane(1,0),vane(1,0)-Up*.005f,lipEdge(1),vane(1,1),black);
    }
    auto apron=[](float u,float v) {
        float x=lerp(-.896f,.898f,u);
        float kick=smooth(.256f,.014f,u);
        return V3{x,lerp(width(x)-.141f,.949f-.04f*std::sin(Pi*u),v),
                  .114f+.132f*kick*v+.056f*smooth(.7f,1,u)*v};
    };
    skin(g,carbon,20,3,apron);
    skin(g,black,20,1,[&](float u,float v){return lerp(apron(u,1),V3{apron(u,1).xy(),.076f},v);});
    skin(g,paint,22,1,[&](float u,float v){return apron(u,.944f+.056f*v)+Up*.003f;});
    skin(g,carbon,20,1,[&](float u,float v){return V3{apron(u,v).xy(),.076f};},true);
    for (float edge:{0.f,1.f})
        skin(g,carbon,3,1,[&](float u,float v){
            V3 p=apron(edge,u);
            return lerp(p,V3{p.xy(),.076f},v);
        },edge>0);
    // Door shut line sweeps down from the screen pivot and back along the rocker.
    auto shut=[](float u) {
        V3 p=bezier({.476f,0,0},{.614f,0,.52f},{.521f,0,.871f},{.148f,0,.889f},u);
        return sidewall(p.x,p.z)+Y*.008f;
    };
    skin(g,gasket,26,1,[&](float u,float v){
        float bend=smooth(.52f,1,u);
        return shut(u)+V3{.008f*(1-bend),.002f,-.006f*bend}*v;
    },true);
    skin(g,gasket,16,1,[](float u,float v){return sidewall(lerp(-.59f,.148f,u),.889f+.016f*v)+Y*.005f;});
    skin(g,gasket,12,1,[](float u,float v){return wing(.476f+.006f*u,v)+Up*.002f;});
    skin(g,carbon,12,3,[](float u,float v){
        return wing(-.372f+.165f*u,.345f+.115f*v)+Up*.006f;
    });
    skin(g,titanium,9,1,[](float u,float v){
        return wing(-.349f+.111f*u,.38f+.044f*v)+Up*.01f;
    });
}

V3 screen(float u,float v) {
    float t=u*u;
    V3 a{.597f-.143f*t-.357f*t*t,.699f*u,.694f-.051f*t-.061f*t*t};
    V3 b{.303f-.123f*t-.321f*t*t,.676f*u,.907f-.022f*t-.244f*t*t};
    return lerp(a,b,v)+X*(.022f*std::sin(Pi*v)*(1-.72f*t));
}
void windscreen(Geo g,Mat paint) {
    auto inside=[](float u,float v) {return screen(u,v)-V3{.007f,.008f*u,0};};
    skin(g,gasket,27,1,[](float u,float v){return screen(u,v*.086f);});
    skin(g,glass(0x49747f,.27f),27,4,[](float u,float v){return screen(u,.086f+.894f*v);});
    skin(g,glass(0x27434c,.19f),27,4,inside,true);
    skin(g,titanium,27,1,[](float u,float v){return screen(u,.98f+.02f*v);});
    skin(g,black,27,1,[&](float u,float v){return lerp(screen(u,1),inside(u,1),v);});
    skin(g,carbon,27,1,[](float u,float v){return screen(u,0)-Up*(.077f*v);},true);
    skin(g,gasket,27,1,[&](float u,float v){
        V3 p=inside(u,0);
        return lerp(p,p-X*.052f-Up*.065f,v);
    });
    skin(g,carbon,6,1,[&](float u,float v){return lerp(screen(1,u),inside(1,u),v);},true);
    skin(g,black,22,1,[](float u,float v){
        return screen(u*.821f,.106f+.073f*u+.022f*v)+V3{.007f,0,.004f};
    });
    // Close the cowl corners outside the bowed base of the screen.
    skin(g,paint,9,5,[](float u,float v){
        float y=lerp(.389f,.63f,v);
        float x=lerp(dash-.011f-.345f*v*v,dash,u);
        return deck(x,y/rail(x))+Up*(.002f+.013f*std::sin(v*Pi)*(1-u));
    });
    // Tie the two cut ends into the high shoulders of the door.
    skin(g,weave,8,3,[&](float u,float v){
        V3 a=screen(1,u);
        return lerp(a,wing(a.x,.315f)-Up*.006f,v);
    },true);
    V3 base=wing(.259f,.383f), root{.173f,.887f,.734f};
    g.ellipsoid(base,{.063f,.038f,.017f},gasket,12,5);
    g.cone(base,root,.018f,.01f,carbon,9);
    g.beam(base+X*.039f,root+X*.037f,.009f,.012f,titanium);
    V3 center{.125f,.899f,.761f};
    auto cap=[&](Mat finish,V2 a,V2 b) {
        skin(g,finish,18,1,[&](float u,float v){
            V2 q=dir(Tau*u),p=lerp(a,b,v);
            return center+V3{p.x-.024f*q.x*p.y,.094f*q.x*p.y,(.043f*q.y+.013f*q.x)*p.y};
        },true);
    };
    cap(black,{.101f,.055f},{.08f,.577f});
    cap(paint,{.08f,.577f},{.033f,.95f});
    cap(paint,{.033f,.95f},{0,1});
    cap(weave,{0,1},{-.008f,.903f});
    cap(titanium,{-.008f,.903f},{-.008f,.832f});
    cap(gasket,{-.008f,.832f},{.004f,.794f});
    cap(glass(0xa1bbbf,.77f),{.004f,.794f},{-.001f,.023f});
    g.tube(center+X*.099f,center+X*.102f,.0055f,black,9);
    g.tube(center-X*.0015f,center,.0026f,titanium,9);
}

void tub(Geo g) {
    auto lining=[](float u,float v){
        V3 p=deck(lerp(bulkhead,dash,u),1);
        return lerp(p,V3{p.x,p.y-.039f,.171f},v)-Y*(.029f*std::sin(v*Pi));
    };
    skin(g,carbon,19,5,lining,true);
    skin(g,suede,22,2,[&](float u,float v){return lining(u,.14f*v)-Y*.004f;},true);
    skin(g,titanium,18,1,[&](float u,float v){return lining(u,.146f+v*.011f)-Y*.005f;},true);
    skin(g,gasket,22,1,[&](float u,float v){V3 p=lining(u,1);p.y*=v;return p;});
    for (float x : {bulkhead,dash})
        skin(g,hide,deckSteps,3,[&](float u,float v){
            return lerp(deck(x,u),V3{x,u*(rail(x)-.039f),.171f},v);
        },x==bulkhead);
    // Sweep the upper dash into the return of the screen at each corner.
    auto pad=[](float u,float v){
        float sweep=std::pow(u,5.f);
        V3 p=bezier(deck(dash,u),{.221f,.618f*u,.712f},
                    {.185f,.609f*u,.644f},{.26f,.599f*u,.507f},v);
        return p-V3{.149f,0,.087f}*(sweep*std::sin(v*Pi));
    };
    skin(g,suede,17,8,pad);
    skin(g,weave,17,1,[&](float u,float v){
        return pad(u,.334f+.016f*v)+Up*.003f;
    });
    skin(g,carbon,14,4,[](float u,float v){
        float x=lerp(bulkhead,dash,u);
        return V3{x,.081f*v,.428f+.241f*smooth(.011f,dash,x)-.03f*v*v};
    });
    skin(g,hide,14,1,[](float u,float v){
        float x=lerp(bulkhead,dash,u);
        return V3{x,.081f,lerp(.398f+.241f*smooth(.011f,dash,x),.163f,v)};
    });
    for (int i=0;i<5;++i) {
        V3 p{-.211f+.049f*i,.034f,.424f};
        g.tube(p-Up*.005f,p+Up*.013f,.015f,black,10);
        g.tube(p+Up*.012f,p+Up*.019f,.009f,i==3 ? bronze : nickel,8);
    }
    for (int i=0;i<6;++i) {
        float y=.471f+.019f*i;
        g.beam({.211f,y,.642f},{.212f,y,.586f},.023f,.009f,black);
    }
}

// Continuous shell with a reclined back, thigh cushion and pronounced side wings.
void bucket(Geo g) {
    auto seat=[](float u,float v) {
        float y=2*v-1;
        float widthAt=section(u,{{0,.117f},{.178f,.124f},{.337f,.239f},
                                 {.581f,.189f},{.702f,.205f},{1,.215f}});
        float x=section(u,{{0,-.499f},{.244f,-.419f},{.552f,-.303f},{.761f,-.199f},{1,.128f}});
        float z=section(u,{{0,.934f},{.334f,.678f},{.596f,.386f},{.742f,.261f},{1,.298f}});
        float flare=y*y*y*y;
        return V3{x+.083f*flare*smooth(.045f,.316f,u)*smooth(.86f,.539f,u),widthAt*y,
                  z+flare*.091f*smooth(.56f,.802f,u)-.042f*y*y*smooth(.14f,0,u)};
    };
    auto back=[&](float u,float v){return seat(u,v)-lerp(X,Up,smooth(.603f,.779f,u))*.045f;};
    skin(g,suede,18,8,seat);
    skin(g,carbon,18,8,back,true);
    for (float edge:{0.f,1.f}) {
        skin(g,weave,18,1,[&](float u,float v){return lerp(seat(u,edge),back(u,edge),v);},edge==0);
        skin(g,hide,8,1,[&](float u,float v){return lerp(seat(edge,u),back(edge,u),v);},edge>0);
        skin(g,black,16,1,[&](float u,float v){
            float t=.245f+.738f*u;
            return seat(t,lerp(edge,.5f,.085f+.025f*v))+lerp(X,Up,smooth(.523f,.797f,t))*.008f;
        },edge>0);
    }
    g.ellipsoid({-.472f,0,.861f},{.041f,.115f,.089f},hide,14,6);
    for (float sign:{-1.f,1.f}) {
        V3 eye{-.391f,.094f*sign,.753f};
        g.ellipsoid(eye,{.024f,.049f,.033f},black,10,4);
        g.ellipsoid(eye+X*.008f,{.022f,.041f,.023f},voids,10,4);
        auto belt=[&](float u,float v){
            V3 a=bezier(eye+X*.024f,{-.261f,.097f*sign,.635f},
                        {-.267f,.113f*sign,.366f},{-.123f,.02f*sign,.333f},u);
            return a+Y*(.043f*(v-.5f)*sign);
        };
        skin(g,Mat{0xd35129,.62f},13,2,belt,sign<0);
        skin(g,hide,10,1,[&](float u,float v){return belt(u,.129f+.057f*v)+X*.001f;},sign<0);
        g.beam(belt(.26f,0),belt(.26f,1),.018f,.03f,titanium);
        g.beam({-.149f,.19f*sign,.392f},{-.121f,0,.329f},.049f,.014f,gasket);
    }
    g.tube({-.124f,0,.32f},{-.114f,0,.356f},.041f,black,10);
    g.tube({-.114f,0,.355f},{-.111f,0,.364f},.029f,garnet,10);
}

void controls(Geo g) {
    g.tube({.244f,0,0},{0,0,0},.036f,black,14);
    g.tube({.066f,0,0},{.021f,0,0},.054f,bronze,12);
    auto rim=[](float u,float v) {
        V2 a=dir(Tau*u),b=dir(Tau*v);
        float r=.017f+.009f*std::abs(a.x);
        return V3{r*b.x,a.x*(.149f+r*b.y),(.157f-.041f*a.y*a.y+r*b.y)*a.y};
    };
    skin(g,hide,28,6,rim,true);
    g.box({0,0,0},{.043f,.215f,.13f},carbon);
    g.box({-.024f,0,.005f},{.012f,.149f,.089f},black);
    g.box({-.032f,0,.005f},{.006f,.138f,.079f},glass(0x0b191b));
    for (int i=-6;i<=6;++i) {
        V3 p{-.025f,.011f*i,.057f};
        g.tube(p,p-X*.006f,.004f,lit(std::abs(i)<3 ? 0xff3427 : 0x71eac5,1.1f),6);
    }
    g.text({-.036f,0,.01f},Y,Up,"3",.045f,lit(0xeef9ef,.75f));
    for (float side:{-1.f,1.f}) {
        g.beam({0,.069f*side,-.025f},{0,.151f*side,.01f},.035f,.037f,weave);
        g.beam({.049f,.116f*side,.078f},{.05f,.114f*side,-.064f},.027f,.013f,titanium);
        for (int i=0;i<3;++i) {
            V3 p{-.019f,.092f*side,.039f-i*.034f};
            g.tube(p,p-X*.012f,.012f,black,9);
            g.tube(p-X*.011f,p-X*.016f,.008f,i==0 ? garnet : bronze,8);
        }
    }
}

// The open car keeps its helmeted driver in the exterior mesh only.
void driver(Geo g,Mat paint) {
    constexpr Mat suit{0x25333b,.77f}, shellWhite=lacquer(0xe4e9e6);
    auto torso=[](float u,float v) {
        V2 q=dir(Tau*u);
        float widthAt=section(v,{{0,.142f},{.28f,.146f},{.71f,.196f},{.85f,.169f},{1,.077f}});
        return V3{-.183f-.116f*v+.112f*q.x,widthAt*q.y,.292f+.502f*v};
    };
    skin(g,suit,14,8,torso);
    g.tube({-.298f,0,.757f},{-.301f,0,.825f},.078f,hide,12);
    for (float side:{-1.f,1.f}) {
        V3 shoulderJoint{-.268f,.179f*side,.694f};
        V3 elbow{-.142f,.214f*side,.484f}, hand{.056f,.148f*side,.679f};
        g.ellipsoid(shoulderJoint,{.076f,.068f,.073f},suit,10,5);
        g.cone(shoulderJoint,elbow,.068f,.05f,suit,10,false);
        g.ellipsoid(elbow,{.051f,.052f,.055f},hide,10,5);
        g.cone(elbow,hand,.056f,.031f,suit,10,false);
        g.cone(lerp(elbow,hand,.58f),lerp(elbow,hand,.76f),.046f,.042f,hide,10,false);
        g.cone(lerp(elbow,hand,.76f),lerp(elbow,hand,.802f),.042f,.041f,paint,10,false);
        g.ellipsoid(hand,{.048f,.036f,.053f},hide,10,5);
        g.ellipsoid(hand-Y*(.032f*side),{.024f,.021f,.037f},suede,8,4);
        V3 knee{.123f,.104f*side,.441f};
        g.cone({-.2f,.087f*side,.337f},knee,.089f,.077f,suit,10);
        g.ellipsoid(knee,{.083f,.077f,.078f},suit,10,5);
        g.cone(knee,{.443f,.089f*side,.243f},.073f,.042f,hide,8,false);
        auto strap=[&](float u,float v) {
            V3 p=bezier({-.372f,.101f*side,.749f},{-.174f,.116f*side,.836f},
                        {-.133f,.086f*side,.528f},{-.051f,.022f*side,.371f},u);
            return p+Y*((v-.5f)*side*.047f);
        };
        skin(g,Mat{0xd35129,.62f},13,2,strap,side<0);
        g.beam(strap(.379f,0),strap(.379f,1),.022f,.026f,titanium);
    }
    Geo helmet=g.local({-.306f,0,.911f});
    helmet.ellipsoid({},{.136f,.12f,.127f},shellWhite,20,12);
    helmet.ellipsoid({.04f,0,-.069f},{.119f,.111f,.061f},shellWhite,18,7);
    helmet.ellipsoid({.024f,0,-.109f},{.111f,.092f,.024f},gasket,16,5);
    auto visor=[](float u,float v) {
        V2 a=dir(3.498f*(u-.5f));
        float k=2*v-1;
        return V3{(.154f-.009f*k*k)*a.x,(.128f-.004f*k*k)*a.y,.016f+(.022f+.03f*a.x)*k};
    };
    skin(helmet,glass(0x172d38,.57f),19,5,visor);
    for (float edge:{0.f,1.f}) {
        skin(helmet,black,19,1,[&](float u,float v) {
            V3 p=visor(u,edge);
            return p-V3{p.xy(),0}*(.235f*v)+Up*((edge-.5f)*.014f*v);
        },edge==0);
        V3 p=visor(edge,.5f), out=Y*(edge*2-1);
        helmet.tube(p-out*.019f,p+out*.006f,.023f,black,12);
        helmet.tube(p+out*.005f,p+out*.009f,.012f,titanium,8);
        skin(helmet,paint,16,2,[&](float u,float v) {
            V2 a=dir(.639f+2.983f*u);
            float t=(.016f+.021f*v)*(edge*2-1);
            float r=std::sqrt(1-t*t/(.12f*.12f));
            return V3{.138f*r*a.x,t,.128f*r*a.y};
        },edge>0);
    }
}
} // namespace

void tern(Geo g,const Spec& s,Mesh* hood) {
    Mesh right,lid;
    Geo half{right};
    Mat paint=lacquer(s.color);
    shell(half,paint);
    bonnet({lid},half,paint);
    ends(half,paint);
    intake(half,paint);
    projectors(half);
    diffuser(half,paint);
    exhaustTip(half);
    tailLights(half);
    engine(half,paint);
    streamliner(half,paint);
    strakes(half,paint);
    windscreen(half,paint);
    tub(half);
    bucket(half.local({0,.346f,0}));
    mirrorBody(g,right);
    mirrorBody(hood ? Geo{*hood} : g,lid);
    controls(g.local({.065f,-.346f,.667f},0,-.28f));
    driver(g.local({0,-.346f,0}),paint);
}

void ternLamps(Geo g,Mat brake,bool reversing) {
    for (float side:{-1.f,1.f}) {
        auto light=[&](auto point,int n,Mat finish) {
            auto pos=[&](int i,float v) {
                V3 p=point(float(i)/n,v);
                p.y*=side;
                return p;
            };
            for (int i=0;i<n;++i) {
                float v=side<0 ? 1.f : 0.f;
                g.quad(pos(i,v),pos(i,1-v),pos(i+1,1-v),pos(i+1,v),finish);
            }
        };
        light([](float u,float v){return feather(u,1.632f*v-.816f);},16,brake);
        light(backup,4,reversing ? lit(0xfff6e8,6) : glass(0x536169));
    }
}
} // namespace night

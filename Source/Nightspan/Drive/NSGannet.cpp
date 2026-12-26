#include "NSCoachwork.h"

namespace night {
namespace {

constexpr float nose=2.2175f, tail=-nose, axle=1.3275f, archReach=.382f;
constexpr float door=axle-archReach, end=axle+archReach, sill=.156f, hoodEnd=2.074f;
constexpr Mat shadow{0x07090c,.81f};
constexpr Mat seal=rubber(0x111417);
constexpr Mat carbon{0x21272d,.32f,.36f};
constexpr Mat basalt=steel(0x414a50,.38f);
constexpr Mat titanium=steel(0xadbac3,.23f);
constexpr Mat machined=steel(0xe2ddd1,.19f);
constexpr Mat piano=lacquer(0x0e1116);
constexpr Mat screen=glass(0x0b151e,.28f);
constexpr Mat ruby{0x821022,.19f,.28f,.11f};
constexpr Mat pilot=lit(0xff2713,1.85f);
constexpr V3 forward{1,0,0}, out{0,1,0};

float width(float x) {
    return section(x,{{tail,.934f},{-1.92f,.986f},{-axle,1.0035f},{-.99f,.998f},
        {-.69f,.982f},{-.25f,.904f},{.13f,.891f},{.68f,.933f},
        {1.06f,.979f},{axle,.988f},{1.65f,.975f},{1.99f,.948f},{nose,.9f}});
}

float waist(float x) {
    return section(x,{{tail,.73f},{-1.95f,.805f},{-1.51f,.862f},{-axle,.865f},
        {-1.04f,.826f},{-.64f,.752f},{-.18f,.686f},{.4f,.628f},{.72f,.654f},
        {.96f,.729f},{1.2f,.811f},{axle,.824f},{1.5f,.8f},{1.77f,.711f},
        {2.03f,.599f},{nose,.511f}});
}

float spine(float x) {
    return section(x,{{tail,.777f},{-2.103f,.739f},{-1.62f,.766f},{-1.1f,.781f},
        {-.45f,.751f},{.44f,.67f},{.923f,.674f},{1.3f,.624f},{1.63f,.54f},
        {1.98f,.438f},{nose,.393f}});
}

float sweep(float x,float t) {
    float a=t*t, b=a*a, c=b*b;
    return x+smooth(-1.815f,tail,x)*(.014f*a+.096f*c*c)
            -smooth(1.756f,nose,x)*(.033f*a+.125f*b*a);
}

// The front valley widens alongside the glass, then closes into the nose.
V3 deck(float x,float t) {
    float wheel=smooth(.54f,1.18f,std::abs(x))*smooth(2.17f,1.7f,std::abs(x));
    float rise=smooth(.31f,.764f,t);
    float peak=.032f+.022f*wheel;
    float turn=sat((t-.84f)/.16f);
    float z=lerp(spine(x)-.053f*t*t,waist(x)+peak,rise);
    z-=peak*turn*turn*(.52f+.48f*turn*turn);
    z+=.012f*wheel*smooth(.47f,.56f,t)*smooth(.665f,.56f,t);
    return {sweep(x,t),width(x)*t,z};
}

V3 side(float x,float h) {
    float hollow=smooth(.944f,.63f,std::abs(x))*smooth(.03f,.35f,h)*smooth(.88f,.42f,h);
    float tuck=.031f*smooth(.27f,0,h)+.015f*smooth(.65f,.2f,h)+.061f*hollow;
    tuck+=.008f*smooth(.74f,.48f,h)*smooth(.12f,.48f,h)*smooth(1.79f,2.f,std::abs(x));
    return {sweep(x,1),width(x)-tuck,lerp(sill,waist(x),h)};
}

float wheelX(float sign,float u) {
    return sign*axle+archReach*lerp(-std::cos(Pi*u),2*u-1,.024f);
}

void wheelHouse(Geo g,Mat finish,float sign) {
    const bool front=sign>0;
    float center=front ? .419f : .44f;
    auto lip=[&](float u,float v) {
        float x=wheelX(sign,u);
        float z=center+(.368f+.014f*v)*std::sin(Pi*u);
        x=lerp(sign*axle,x,1-(1-v)*.014f/archReach);
        V3 p=side(x,(z-sill)/(waist(x)-sill));
        p.y-=.006f*(1-v)*(1-v);
        return p;
    };
    auto lining=[&](auto edge,int count,bool crown) {
        auto fold=[&](float u){return edge(u)-out*.019f;};
        auto back=[&](float u){
            V3 p=fold(u);
            p.y=front ? .458f : .645f;
            p.z=std::min(p.z,deck(p.x,p.y/width(p.x)).z-.019f);
            return p;
        };
        skin(g,finish,count,1,[&](float u,float v){return lerp(edge(u),fold(u),v);});
        // Keep the high liner narrow so its inboard edge stays below the fender.
        skin(g,seal,count,1,[&](float u,float v){return fold(u)-out*(.081f*v);});
        if (crown) {
            skin(g,shadow,count,5,[&](float u,float v){
                V3 p=lerp(fold(u)-out*.081f,back(u),v);
                p.z=std::min(fold(u).z,deck(p.x,p.y/width(p.x)).z-.019f);
                return p;
            });
            skin(g,shadow,count,1,[&](float u,float v){
                V3 p=back(u); p.z=lerp(p.z,.126f,v); return p;
            });
        }
        else skin(g,seal,count,1,[&](float u,float v){return lerp(fold(u)-out*.081f,back(u),v);});
    };
    lining([&](float u){return lip(u,0);},32,true);
    skin(g,finish,32,2,lip,true);
    skin(g,finish,32,3,[&](float u,float v){
        V3 p=lip(u,1);
        return lerp(p,deck(p.x,1),v);
    },true);
    for (float k:{-1.f,1.f}) {
        auto leg=[&](float u,float v){
            float x=sign*axle+k*(.368f+.014f*v);
            float z=lerp(sill,center,k<0 ? u : 1-u);
            return side(x,(z-sill)/(waist(x)-sill))-out*(.006f*(1-v)*(1-v));
        };
        skin(g,finish,6,2,leg,true);
        skin(g,finish,6,1,[&](float u,float v){
            return leg(u,1)-out*.004f+forward*(k*.012f*v);
        },true);
        lining([&](float u){return leg(u,0);},6,false);
    }
}

// The trailing door skin rolls inwards. The separate quarter panel flares
// over it and folds back to meet the vertical intercooler core.
void intake(Geo g,Mat finish) {
    auto aft=[](float v){return -.764f+.206f*v-.071f*std::sin(Pi*v);};
    auto fore=[](float v){return -.55f+.515f*v+.073f*std::sin(Pi*v);};
    auto lip=[&](float u,float v){
        float x=lerp(aft(v),fore(v),u);
        float h=lerp(.135f+.21f*u*u,.911f-.128f*u*u,v);
        V3 p=side(x,h);
        p.y=lerp(.982f-.057f*(1-v)*(1-v),.717f+.096f*v,u)+.011f*std::sin(Pi*v);
        return p;
    };
    auto panel=[&](bool front,float u,float v) {
        float k=front ? 1 : 0;
        V3 a=lip(k,v),b=side(a.x,(a.z-sill)/(waist(a.x)-sill));
        float x=lerp(a.x,front ? door : -door,u);
        float h=lerp((b.z-sill)/(waist(b.x)-sill),lerp(.21f,.8f,v),u);
        V3 p=side(x,h);
        p.y+=(a.y-b.y)*std::pow(1-u,front ? 2.25f : 1.5f);
        return p;
    };
    for (bool front:{false,true}) {
        int n=front ? 19 : 7;
        skin(g,finish,n,8,[&](float u,float v){return panel(front,u,v);},front);
        for (bool upper:{false,true}) {
            float k=upper ? 1 : 0;
            auto roll=[&](V3 a,float v) {
                V3 b=side(a.x,(a.z-sill)/(waist(a.x)-sill));
                V3 p=side(a.x,lerp((a.z-sill)/(waist(a.x)-sill),k,v));
                p.y+=(a.y-b.y)*(1-v)*(1-v);
                return p;
            };
            skin(g,finish,n,5,[&](float u,float v){return roll(panel(front,u,k),v);},front==upper);
            if (front) skin(g,finish,12,5,[&](float u,float v){return roll(lip(u,k),v);},upper);
        }
    }
    auto core=[](float u,float v){return V3{-.869f+.057f*u,.866f-.186f*u,.299f+.31f*v};};
    for (int i=0;i<4;++i) {
        auto edge=[&](auto at,float u){
            if (i==0) return at(u,0);
            if (i==1) return at(1,u);
            if (i==2) return at(1-u,1);
            return at(0,1-u);
        };
        auto tunnel=[&](float u,float v){
            V3 a=edge(lip,u),b=edge(core,u);
            return bezier(a,a+V3{-.063f,-.049f,0},lerp(a,b,.78f),b,v);
        };
        for (int j=0;j<2;++j)
            skin(g,j ? carbon : (i==3 ? finish : piano),i%2 ? 8 : 12,j ? 5 : 2,
                [&](float u,float v){return tunnel(u,j ? lerp(.126f,1.f,v) : .126f*v);},true);
        if (i==1) {
            // A tapered turning vane on the inner wall feeds the intercooler.
            auto guide=[&](float u,float v){
                V3 p=tunnel(.375f+.125f*u,.126f+.874f*u);
                float span=.064f*std::sin(Pi*u)+.014f*u;
                return p+out*(span*v-.004f)+Up*(.012f*v)-forward*(.007f*u);
            };
            skin(g,carbon,10,1,guide,true);
            skin(g,basalt,10,1,[&](float u,float v){return guide(u,1)-Up*(.009f*v);},true);
            skin(g,piano,10,1,[&](float u,float v){return guide(u,v)-Up*.009f;});
        }
    }
    skin(g,shadow,4,3,core,true);
    for(int j=1;j<16;++j) g.beam(core(0,j/16.f),core(1,j/16.f),.009f,.005f,basalt);
    for(int j=1;j<5;++j) g.beam(core(j/5.f,0)+forward*.006f,core(j/5.f,1)+forward*.006f,.009f,.011f,carbon);
    // Flush latch and door shut lines.
    auto seam=[&](float u,float v){return panel(true,u,v)+out*.0035f;};
    for(float u:{.029f,.873f}) {
        skin(g,seal,1,12,[&](float a,float v){return seam(u+a*.0048f,v);},true);
        for(float k:{0.f,1.f}) {
            skin(g,seal,1,6,[&](float a,float v){
                V3 p=seam(u+a*.0048f,k);
                V3 q=side(p.x,lerp((p.z-sill)/(waist(p.x)-sill),k,v));
                q.y+=(p.y-side(p.x,(p.z-sill)/(waist(p.x)-sill)).y-.0035f)*(1-v)*(1-v)+.0035f;
                return q;
            },k>0);
        }
    }
    V3 handle=seam(.151f,.935f);
    g.ellipsoid(handle,{.076f,.009f,.014f},seal,16,5);
    g.ellipsoid(handle+out*.004f,{.065f,.009f,.009f},basalt,14,5);
}

void undertray(Geo g) {
    auto keel=[](float x){
        return V3{x,.451f,.117f+.028f*smooth(1.7f,2.22f,std::abs(x))};
    };
    skin(g,shadow,28,1,[&](float u,float v){
        V3 p=keel(lerp(-2.025f,2.06f,u));p.y*=v;return p;
    },true);
    for(auto span:{V2{tail,-end},V2{-door,door},V2{end,nose}}) {
        auto rail=[&](float u,float v){
            float x=lerp(span.x,span.y,u);
            V3 p=side(x,0);
            float flare=span.x==-door ? .038f+.041f*smooth(.53f,.08f,u)*smooth(0,.12f,u) : .018f;
            return p+V3{0,std::min(flare,1.f-p.y)*v,-.029f*v};
        };
        skin(g,carbon,18,1,rail);
        skin(g,piano,18,1,[&](float u,float v){return rail(u,1)-Up*(.017f*v);});
        skin(g,shadow,18,1,[&](float u,float v){
            V3 p=rail(u,1)-Up*.017f;
            return lerp(p,keel(p.x),v);
        });
    }
}

float split(float x) {
    return .449f-.119f*smooth(.962f,2.18f,x);
}

void upperShell(Geo g,Geo lid,Mat finish,bool detached) {
    auto strip=[&](int n,auto run,bool removable) {
        auto top=[&](float u,float v){float x=run(u);return deck(x,split(x)*v);};
        skin(removable ? lid : g,finish,n,7,top);
        skin(g,finish,n,12,[&](float u,float v){
            float x=run(u); return deck(x,lerp(split(x),1.f,v));
        });
        if (!removable) return;
        auto rim=[&](float u){return top(u,1);};
        skin(lid,seal,n,1,[&](float u,float v){
            return deck(run(u),split(run(u))-.006f*v)+Up*.002f;
        },true);
        skin(lid,carbon,n,1,[&](float u,float v){return rim(u)-Up*(v*.019f);});
        skin(lid,carbon,n,7,[&](float u,float v){return top(u,v)-Up*.019f;},true);
        if (detached) {
            skin(g,shadow,n,1,[&](float u,float v){return rim(u)-Up*(.148f*v);},true);
            skin(g,seal,n,7,[&](float u,float v){return top(u,v)-Up*.148f;});
        }
    };
    strip(12,[](float u){return lerp(tail,-end,u);},false);
    strip(32,[](float u){return wheelX(-1,u);},false);
    strip(27,[](float u){return lerp(-door,door,u);},false);
    strip(32,[](float u){return wheelX(1,u);},true);
    strip(10,[](float u){return lerp(end,hoodEnd,u);},true);
    strip(5,[](float u){return lerp(hoodEnd,nose,u);},false);
    for(float x:{door,hoodEnd}) {
        bool front=x==hoodEnd;
        auto cut=[&](float u){return deck(x,split(x)*u);};
        skin(lid,seal,7,1,[&](float u,float v){
            return deck(x+(front ? -.006f : .006f)*v,split(x)*u)+Up*.002f;
        },!front);
        skin(lid,carbon,7,1,[&](float u,float v){return cut(u)-Up*(.019f*v);},front);
        if(detached) skin(g,shadow,7,1,[&](float u,float v){return cut(u)-Up*(.148f*v);},!front);
    }
    if(detached) {
        // Front cooling cassette, filler neck and bracing exposed after impact.
        for(int j=0;j<16;++j) {
            float x=1.463f+j*.028f;
            g.beam(deck(x,.019f)-Up*.088f,deck(x,.242f)-Up*.088f,.016f,.018f,basalt);
        }
        for(float t:{.025f,.258f}) g.beam(deck(1.435f,t)-Up*.079f,deck(1.925f,t)-Up*.079f,.026f,.029f,titanium);
        g.box({1.255f,.181f,.516f},{.24f,.26f,.074f},carbon);
        g.tube({1.238f,.21f,.549f},{1.238f,.21f,.57f},.052f,basalt,20);
        g.tube({1.238f,.21f,.57f},{1.238f,.21f,.581f},.043f,steel(0xab6b36),16);
        g.beam({1.004f,.36f,.59f},{1.406f,.035f,.548f},.033f,.028f,basalt);
    }
    // Paired tapered extraction ports directing air around the windscreen.
    auto vent=[](float u,float v){
        float x=1.12f+.591f*u-.056f*v;
        float t=lerp(.068f+.161f*u,.366f-.053f*u,v);
        return deck(x,t)+Up*.004f;
    };
    skin(lid,seal,14,6,vent);
    for (int i=0;i<6;++i) {
        float a=.033f+i*.142f;
        auto blade=[&](float u,float v){
            return vent(a+u*.108f,.045f+.91f*v)+Up*(.003f+.019f*(1-u)*std::sin(Pi*(.06f+.88f*v)));
        };
        skin(lid,carbon,1,6,blade);
        skin(lid,shadow,6,1,[&](float u,float v){
            return lerp(blade(0,u),vent(a,.045f+.91f*u)-Up*.003f,v);
        });
    }
    for (int i=0;i<4;++i) {
        auto slash=[&](float u,float v){
            float x=1.102f+.094f*i+.076f*u-.097f*v;
            return deck(x,.702f+.181f*v)+Up*.004f;
        };
        skin(g,seal,2,8,slash);
        auto blade=[&](float u,float v){
            return slash(.082f+u*.751f,.048f+.906f*v)+Up*(.002f+.018f*(1-u)*std::sin(Pi*v));
        };
        skin(g,carbon,1,8,blade);
        skin(g,piano,8,1,[&](float u,float v){
            return lerp(blade(0,u),slash(.082f,.048f+.906f*u)-Up*.003f,v);
        });
    }
}

// A single continuous surround sets the rake of both windscreens. The
// longitudinal rails converge towards the engine cover behind the seats.
V3 canopy(float x,float t) {
    float w=section(x,{{-1.754f,.389f},{-1.03f,.625f},{-.384f,.743f},
        {.132f,.763f},{.68f,.744f},{.922f,.686f}});
    float h=section(x,{{-1.754f,.778f},{-1.402f,.842f},{-1.012f,.957f},
        {-.638f,1.062f},{-.2935f,1.109f},{-.074f,1.095f},{.19f,1.029f},
        {.547f,.878f},{.922f,.685f}});
    float wrap=.396f*smooth(-.48f,-1.754f,x)-.289f*smooth(-.142f,.922f,x);
    float q=t*t;
    float sx=x+wrap*q;
    V3 base=deck(sx,w*t/width(sx));
    float drop=smooth(.63f,1.12f,t)/smooth(.63f,1.12f,1.f);
    float rise=h-spine(x)-.008f;
    float dz=rise*(1-.23f*q-.77f*drop);
    return {sx,w*t,base.z+.008f+dz};
}

void greenhouse(Geo g,Mat finish) {
    constexpr Mat roof=glass(0x080e15,.37f);
    constexpr Mat smoked=glass(0x18212a,.19f);
    auto pane=[&](float a,float b,int n,Mat mat){
        auto at=[&](float u,float v){return canopy(lerp(a,b,u),v);};
        skin(g,mat,n,8,[&](float u,float v){return at(u,.695f*v);});
        skin(g,piano,n,1,[&](float u,float v){return at(u,.695f+.038f*v);});
        skin(g,(a<-.73f ? piano : smoked),n,7,[&](float u,float v){return at(u,.733f+.267f*v);});
        skin(g,seal,n,1,[&](float u,float v){return at(u,1)-Up*(.016f*v);});
        skin(g,finish,n,1,[&](float u,float v){
            V3 p=at(u,1);
            return deck(p.x,(p.y+.023f*v)/width(p.x))+Up*(.009f-.01f*v);
        });
    };
    pane(-1.754f,-.732f,18,screen);
    pane(-.732f,-.702f,2,piano);
    pane(-.702f,.115f,16,roof);
    pane(.115f,.148f,2,piano);
    pane(.148f,.922f,20,screen);
    for(float x:{-1.754f,.922f})
        skin(g,seal,24,1,[&](float u,float v){return canopy(x,u)-Up*(.018f*v);},x>0);
    // Arched A-pillars and the carbon sail panel flowing into the rear buttress.
    for(bool front:{true,false}) {
        auto post=[&](float u,float v){
            float x=front ? lerp(.118f,.887f,v) : lerp(-.708f,-.864f,v);
            float t=lerp(.706f,1.f,v);
            return canopy(x+u*(front ? .035f : .097f),t)+V3{0,.004f*v,.004f};
        };
        skin(g,piano,3,18,post);
    }
    for(int i=0;i<8;++i) {
        float x=-1.667f+.094f*i;
        auto vane=[&](float u,float v){
            return canopy(x+.051f*u+.046f*v*v,.686f*v)+Up*(.001f+.023f*(1-u));
        };
        skin(g,carbon,1,12,vane);
        skin(g,piano,12,1,[&](float u,float v){return vane(0,u)-Up*(.027f*v);});
        g.quad(vane(0,1),vane(1,1),vane(1,1)-Up*.004f,vane(0,1)-Up*.027f,basalt);
    }
    auto sail=[](float u,float v){
        float x=lerp(-1.93f,-.542f,u);
        V3 a=canopy(lerp(-1.754f,-.596f,u),.745f);
        V3 b=deck(x,.657f+.206f*u);
        V3 p=bezier(a,a+V3{-.06f,.093f,.037f},b+V3{0,-.086f,.045f},b,v);
        p.z=lerp(deck(p.x,p.y/width(p.x)).z-.006f,p.z,smooth(0,.14f,u)*smooth(1,.81f,u));
        return p;
    };
    skin(g,finish,26,8,sail);
    skin(g,piano,26,1,[&](float u,float v){return sail(u,0)-Up*(.081f*v);},true);
    {
        constexpr float t=.214f;
        V3 pivot=canopy(.891f,t)+Up*.014f;
        V3 joint=canopy(.818f,t+.192f)+Up*.016f;
        g.tube(pivot-Up*.02f,pivot,.014f,basalt,8);
        g.beam(pivot,joint,.012f,.009f,carbon);
        skin(g,seal,1,18,[&](float u,float v){
            return canopy(.818f+.018f*(u-.5f),t-.184f+.742f*v)+Up*.011f;
        });
    }
}

void mirror(Geo g,Mat finish) {
    g.ellipsoid({.494f,.767f,.693f},{.066f,.032f,.031f},piano,16,7);
    g.cone({.501f,.771f,.694f},{.412f,.866f,.787f},.024f,.014f,carbon,12,false);
    auto shell=[](float u,float v){
        V2 d=dir(Tau*u);
        float f=std::sqrt(1-.995f*v*v);
        return V3{.357f+.138f*v-.021f*d.x*f,.901f+.099f*d.x*f,
                  .802f+(.041f*d.y+.008f*d.x)*f};
    };
    skin(g,finish,24,9,shell);
    skin(g,seal,24,1,[&](float u,float v){return shell(u,0)-forward*(.009f*v);},true);
    for(int i=0;i<24;++i)
        g.tri(shell(i/24.f,1),shell((i+1)/24.f,1),{.4955f,.901f,.802f},finish);
    auto lens=[&](float u,float v) {
        V3 p=shell(u,0)-forward*.009f;
        return lerp(p,V3{.342f,.901f,.802f},v);
    };
    skin(g,seal,24,1,[&](float u,float v){return lens(u,.109f*v);},true);
    for(int i=0;i<24;++i) g.tri(lens(i/24.f,.109f),lens(0,1),lens((i+1)/24.f,.109f),glass(0x667f92));
}

void snout(Geo g,Mat finish) {
    // The lamp recess and the outer intake share a swept lower brow.
    auto brow=[](float t){
        float inset=.9f-side(nose,(.36f-sill)/(waist(nose)-sill)).y;
        return V3{sweep(nose,t)-.016f*(1-t),.9f*t-inset*smooth(.964f,1,t),
            section(t,{{0,.309f},{.414f,.34f},{.65f,.358f},{.884f,.397f},{1,.36f}})};
    };
    auto chin=[](float t){
        return V3{sweep(nose,t)-.038f*(1-t),.854f*t,.156f+.047f*smooth(.36f,.59f,t)*smooth(.84f,.59f,t)};
    };
    auto face=[&](float t,float h){return lerp(brow(t),deck(nose,t),h);};
    constexpr float inner=.471f, span=.393f;
    auto lamp=[](float u,float v){
        float y=inner+span*u;
        float z=.397f+.094f*u+.009f*std::sin(Pi*u);
        float thick=.032f+.079f*std::sin(Pi*u);
        float x=sweep(nose,y/.9f)+.005522f;
        return V3{x,y,z+thick*(v-.5f)};
    };
    auto inset=[&](float u,float v){return lamp(u,v)-forward*.024f;};
    for(float k:{0.f,1.f}) {
        skin(g,finish,24,3,[&](float u,float v){
            V3 p=lamp(u,k);
            return lerp(p,face(p.y/.9f,k),v);
        },k==0);
        skin(g,piano,24,1,[&](float u,float v){return lerp(lamp(u,k),inset(u,k),v);},k>0);
        float t=lamp(k,0).y/.9f;
        for(int j=0;j<3;++j) {
            auto corner=[&](float u,float v){
                float y=lerp(t,k,u);
                V3 a=face(y,0),b=face(y,1);
                auto ledge=[&](float h){
                    V3 m=lamp(k,h);
                    float f=(m.z-brow(t).z)/(deck(nose,t).z-brow(t).z);
                    V3 p=lerp(a,b,f)+forward*((m.x-face(t,f).x)*std::pow(1-u,3.f));
                    if(k>0) p.y+=u*(side(nose,(p.z-sill)/(waist(nose)-sill)).y-lerp(brow(1),deck(nose,1),f).y);
                    return p;
                };
                return lerp(j==0 ? a : ledge(float(j-1)),j==2 ? b : ledge(float(j)),v);
            };
            skin(g,finish,k==0 ? 14 : 3,2,corner,k==0);
        }
        skin(g,piano,4,1,[&](float u,float v){return lerp(lamp(k,u),inset(k,u),v);},k==0);
    }
    skin(g,screen,24,4,inset);
    // Roll the four bezels around the wing with the lens. The outer
    // reflector narrows with the opening, clear of the two light guides.
    for (int i=0;i<4;++i) {
        float u=(.578f+.060f*i-inner)/span;
        auto ring=[&](float t,float radius,float depth){
            V2 p=dir(Tau*t)*radius;
            return lamp(u+.070f*p.x,.50f+.284f*p.y)-forward*depth;
        };
        auto band=[&](float r0,float d0,float r1,float d1,Mat m){
            skin(g,m,14,1,[&](float t,float v){
                return ring(t,lerp(r0,r1,v),lerp(d0,d1,v));
            });
        };
        band(1,.024f,.96f,.004f,basalt);
        band(.96f,.004f,.81f,.003f,machined);
        band(.81f,.003f,.70f,.013f,piano);
        band(.70f,.013f,.55f,.007f,lit(0x87bbef,2.1f));
        V3 center=ring(0,0,.002f);
        for(int j=0;j<14;++j)
            g.tri(center,ring(j/14.f,.55f,.007f),ring((j+1)/14.f,.55f,.007f),lit(0xf6faff,6));
    }
    for(int i=0;i<2;++i) {
        skin(g,lit(0xd4efff,3.4f),24,1,[&](float u,float v){
            float t=i ? .03f+.741f*u : .024f+.952f*u;
            return lamp(t,(i ? .062f : .832f)+.106f*v)-forward*.002f;
        });
    }
    skin(g,lit(0xfe8929,1.6f),4,1,[&](float u,float v){return lamp(.876f+.089f*u,.281f+.249f*v)-forward*.006f;});
    auto slot=[&](float u,float v){
        float t=u*(.925f+.018f*v);
        return lerp(chin(t),brow(t),v);
    };
    auto throat=[&](float u,float v){
        V3 a=slot(u,v);
        V3 core{1.982f,a.y*.954f,lerp(a.z,.256f,.275f)};
        return lerp(a,core,.32f+.68f*smooth(.46f,.81f,u));
    };
    skin(g,shadow,24,3,throat);
    for (float k:{0.f,1.f}) {
        skin(g,carbon,24,1,[&](float u,float v){return lerp(slot(u,k),throat(u,k),v);},k>0);
    }
    skin(g,carbon,6,3,[&](float u,float v){return lerp(slot(1,u),throat(1,u),v);});
    skin(g,finish,4,6,[&](float u,float v){
        return lerp(slot(1,v),side(nose,v*(brow(1).z-sill)/(waist(nose)-sill)),u);
    });
    for (int j=1;j<10;++j) {
        float v=j*.1f;
        skin(g,basalt,24,1,[&](float u,float t){return throat(u,v+.032f*t)+forward*(.027f-.027f*t);});
    }
    for (int j=1;j<17;++j) {
        float u=j/17.f;
        g.beam(throat(u,0)+forward*.023f,throat(u,1)+forward*.023f,.01f,.014f,carbon);
    }
    auto divider=[](float h,float k){return .578f-.119f*h+.05f*k;};
    auto duct=[&](float t,float h,float depth){return lerp(slot(t,h),throat(t,h),depth);};
    for(float k:{0.f,1.f}) {
        auto partition=[&](float u,float v) {
            return duct(divider(u,k),u,v);
        };
        skin(g,carbon,6,1,partition,k>0);
    }
    skin(g,finish,3,8,[&](float u,float v){
        return slot(divider(v,u),v)+forward*(.009f*std::sin(Pi*u));
    });
    // Carry the ends of both blades into the swept divider and outer wall.
    for(int j=0;j<2;++j) {
        auto vane=[&](float u,float v,float drop){
            float h=.22f+j*.29f+.131f*u+.078f*v-.05f*drop;
            return duct(lerp(divider(h,1),1.f,u),h,.052f+.342f*v);
        };
        skin(g,carbon,9,2,[&](float u,float v){return vane(u,v,0);});
        skin(g,basalt,9,1,[&](float u,float v){return vane(u,0,v);},true);
        skin(g,piano,9,2,[&](float u,float v){return vane(u,v,1);},true);
        skin(g,carbon,9,1,[&](float u,float v){return vane(u,1,v);});
    }
    auto lip=[&](float t){
        V3 p=chin(t);
        p.x=sweep(nose,t);
        p.y+=.018f*t; p.z=.115f+.012f*smooth(.91f,1,t)+.029f*smooth(.33f,.61f,t)*smooth(.82f,.61f,t);
        return p;
    };
    skin(g,carbon,28,1,[&](float u,float v){return lerp(lip(u),chin(u),v);});
    skin(g,piano,28,1,[&](float u,float v){return lip(u)-Up*(.017f*(1-v));});
    skin(g,shadow,28,1,[&](float u,float v){
        V3 p=lip(u)-Up*.017f;
        return lerp(p,V3{2.008f,.836f*u,.126f},v);
    },true);
}

constexpr V3 jet{-2.194f,.736f,.59f};
constexpr V3 exhaustLip{-2.223f,.58f,.499f};
V3 radial(V3 center,float angle,float radius) {
    V2 p=dir(angle)*radius;
    return center+V3{0,p.x,p.y};
}

// Turned profiles are given as depth from the face and distance from the axis.
void turned(Geo g,V3 center,V2 a,V2 b,Mat finish,int n=32) {
    skin(g,finish,n,1,[&](float u,float v){
        V2 p=lerp(a,b,v);
        return radial(center+forward*p.x,Tau*u,p.y);
    });
}

void turbine(Geo g) {
    turned(g,jet,{.009f,.104f},{.119f,.097f},carbon);
    turned(g,jet,{.004f,.099f},{.009f,.104f},basalt);
    turned(g,jet,{.004f,.093f},{.004f,.099f},machined);
    turned(g,jet,{.001f,.083f},{.004f,.093f},pilot);
    turned(g,jet,{.002f,.067f},{.001f,.083f},ruby);
    turned(g,jet,{.009f,.061f},{.002f,.067f},basalt);
    turned(g,jet,{.047f,.055f},{.009f,.061f},piano);
    g.tube(jet+forward*.048f,jet+forward*.062f,.057f,shadow,28);
    for (int i=0;i<15;++i) {
        float phase=i*Tau/15;
        skin(g,i%3 ? basalt : titanium,3,1,[&](float u,float v){
            float a=phase+.53f*u-.212f*v;
            return radial(jet+forward*(.026f-.014f*u+.012f*v),a,.016f+.046f*u);
        });
    }
    g.cone(jet+forward*.01f,jet+forward*.037f,.009f,.021f,ruby,18);
    g.torus(jet+forward*.019f,forward,.021f,.002f,pilot,18,4);
    g.tube(jet+forward*.038f,jet+forward*.176f,.05f,shadow,16,false);
    // Reverse optic recessed into the cross-car light guide.
    g.box({-2.153f,.448f,.608f},{.056f,.121f,.033f},piano);
    g.box({-2.182f,.448f,.608f},{.005f,.098f,.017f},glass(0x82909c));
}

void tailpipe(Geo g) {
    turned(g,exhaustLip,{.046f,.058f},{0,.059f},basalt);
    turned(g,exhaustLip,{0,.059f},{0,.064f},machined);
    turned(g,exhaustLip,{0,.064f},{.009f,.067f},titanium);
    turned(g,exhaustLip,{.009f,.067f},{.071f,.068f},steel(0xb9ac9a,.26f));
    turned(g,exhaustLip,{.071f,.068f},{.139f,.072f},steel(0x685d69,.34f));
    turned(g,exhaustLip,{.054f,.05f},{.046f,.058f},steel(0x685d69,.34f));
    turned(g,exhaustLip,{.136f,.042f},{.054f,.05f},shadow);
    g.tube(exhaustLip+forward*.135f,exhaustLip+forward*.144f,.046f,seal,22);
    for (float x:{.014f,.061f,.086f})
        g.torus(exhaustLip+forward*x,forward,.068f,.0023f,x<.07f ? machined : basalt,28,4);
    for(int j=0;j<10;++j) {
        float a=j*Tau/10;
        V3 p=radial(exhaustLip+forward*.051f,a,.0675f);
        g.tube(p,radial(exhaustLip+forward*.051f,a,.07f),.0036f,basalt,6);
    }
    // Offset the heat shield down and inboard to clear the turbine housing.
    auto shield=[&](Mat m,V2 a,V2 b){
        skin(g,m,24,1,[&](float u,float v){
            V2 profile=lerp(a,b,v);
            float flare=(profile.y-.072f)/.032f;
            V3 center=exhaustLip+V3{profile.x,-.021f*flare,-.016f*flare};
            return radial(center,Tau*u,profile.y);
        });
    };
    shield(shadow,{.14f,.072f},{.098f,.072f});
    shield(basalt,{.098f,.072f},{.092f,.08f});
    shield(carbon,{.092f,.08f},{.121f,.104f});
    shield(basalt,{.121f,.104f},{.128f,.104f});
    shield(carbon,{.128f,.104f},{.174f,.104f});
}

V3 valance(float t,float v) {
    float top=.68f+.026f*smooth(.52f,.84f,t)-.067f*smooth(.9f,1,t);
    float low=.413f-.117f*smooth(.14f,.81f,t)+.044f*smooth(.85f,1,t);
    return {sweep(tail,t)+lerp(.056f,.008f,v),.934f*t,lerp(low,top,v)};
}

void grille(Geo g) {
    auto back=[](float u,float v){
        V3 p=valance(.943f*u,v);
        return V3{-2.024f,p.y,p.z};
    };
    skin(g,shadow,24,1,back,true);
    for (float k:{0.f,1.f})
        skin(g,carbon,24,1,[&](float u,float v){return lerp(valance(.943f*u,k),back(u,k),v);},k==0);
    skin(g,carbon,5,3,[&](float u,float v){return lerp(valance(.943f,u),back(1,u),v);},true);
    // Interlocking rows of stamped hexagons, recessed behind the turbine carriers.
    constexpr float pitch=.038f;
    for (int j=0;j<12;++j) for (int i=0;i<24;++i) {
        float y=(i+.5f*(j%2))*pitch,z=.315f+j*(pitch*.8660254f);
        if (y>.86f || z<valance(y/.934f,0).z+.012f || z>valance(y/.934f,1).z-.01f) continue;
        if (len(V2{y-jet.y,z-jet.z})<.072f || len(V2{y-exhaustLip.y,z-exhaustLip.z})<.056f) continue;
        V3 c{-2.051f,y,z};
        for(int k=0;k<6;++k) {
            float a=(k+.5f)*Tau/6,b=a+Tau/6;
            V3 p=radial(c,a,.02193f),q=radial(c,b,.02193f);
            if(y==0 && (p.y<-.001f || q.y<-.001f)) continue;
            g.quad(q,p,radial(c,a,.0194f),radial(c,b,.0194f),basalt);
        }
    }
    skin(g,piano,20,2,[](float u,float v){
        return V3{-2.154f+.023f*u*u,.712f*u,.587f+.053f*v};
    },true);
    skin(g,ruby,20,1,[](float u,float v){
        return V3{-2.157f+.023f*u*u,.67f*u,.62f+.012f*v};
    },true);
    skin(g,pilot,15,1,[](float u,float v){
        return V3{-2.159f+.023f*u*u,.623f*u,.626f+.004f*v};
    },true);
    for(float y:{.152f,.393f,.596f})
        g.beam({-2.021f,y,.606f},{-2.149f+.044f*y*y,y,.606f},.021f,.026f,carbon);
}

void diffuser(Geo g) {
    auto ramp=[](float u,float v){
        float y=.854f*u;
        float z=.158f+.111f*smooth(.2f,.74f,u)-.082f*smooth(.74f,1,u);
        float x=-2.177f-.038f*std::sin(Pi*u)+.104f*smooth(.79f,1,u);
        return V3{lerp(x,-1.728f,v),y,lerp(z,.113f,v)};
    };
    skin(g,carbon,28,4,[&](float u,float v){
        V3 p=lerp(ramp(u,0),valance(.943f*u,0),v);
        p.x+=.069f*std::sin(Pi*v)*smooth(.15f,.6f,u)*smooth(1,.865f,u);
        return p;
    },true);
    skin(g,carbon,28,1,ramp);
    for(float y:{.246f,.436f,.611f,.772f,.841f}) {
        auto vane=[&](float u,float v,float edge){
            V3 a=ramp(y/.854f,u);
            a.z=lerp(.092f+.017f*u,a.z+.012f,v);
            a.x+=.039f*(1-v);
            a.y+=edge-.048f*u;
            return a;
        };
        for(float k:{-.007f,.007f})
            skin(g,carbon,3,1,[&](float u,float v){return vane(u,v,k);},k>0);
        skin(g,basalt,1,2,[&](float u,float v){return vane(0,v,.007f-.014f*u);});
        skin(g,piano,3,1,[&](float u,float v){return vane(u,0,.007f-.014f*v);});
    }
}

void rear(Geo g,Mat finish) {
    skin(g,finish,25,4,[](float u,float v){
        V3 p=lerp(valance(.943f*u,1),deck(tail,.943f*u),v);
        p.x+=.023f*std::sin(Pi*v)*smooth(1,.87f,u);
        return p;
    },true);
    // Fold the painted outside corner down into the diffuser.
    auto edge=[](float v){
        if (v<.3f) return lerp(V3{-2.073f,.854f,.187f},valance(.943f,0),v/.3f);
        if (v<.8f) return valance(.943f,(v-.3f)*2);
        return lerp(valance(.943f,1),deck(tail,.943f),(v-.8f)*5);
    };
    skin(g,finish,5,20,[&](float u,float v){
        V3 p=lerp(edge(v),side(tail,v),u);
        p.x-=.013f*std::sin(Pi*u);
        return p;
    },true);
    skin(g,carbon,5,2,[&](float u,float v){
        V3 p=lerp(edge(0),side(tail,0),u);
        p.x-=.013f*std::sin(Pi*u);
        return lerp(p,V3{-2.044f,.854f+.052f*u,.112f},v);
    });
    auto foil=[](float u,float v){
        float t=u*.947f;
        V3 p=deck(lerp(tail,-2.048f,v),t);
        p.z+=.037f*smooth(1,0,v)*smooth(.947f,.784f,t)-.004f;
        return p;
    };
    skin(g,carbon,22,5,foil,true);
    skin(g,piano,22,1,[&](float u,float v){return lerp(deck(tail,.947f*u)-Up*.005f,foil(u,0),v);},true);
    grille(g);
    turbine(g);
    tailpipe(g);
    diffuser(g);

    g.box({-2.19f,.132f,.399f},{.026f,.06f,.013f},carbon);
    g.box({-2.193f,.132f,.392f},{.017f,.052f,.004f},lit(0xfff0d4,.74f));
}

} // namespace

void gannet(Geo g,const Spec& s,Mesh* hood) {
    Mesh half,lid;
    Geo body{half};
    Mat finish=lacquer(s.color);
    upperShell(body,hood ? Geo{lid} : body,finish,hood!=nullptr);
    for(float sign:{-1.f,1.f}) {
        wheelHouse(body,finish,sign);
        skin(body,finish,14,12,[&](float u,float v){
            return side(lerp(end,nose,u)*sign,v);
        },sign>0);
    }
    intake(body,finish);
    undertray(body);
    greenhouse(body,finish);
    mirror(body,finish);
    snout(body,finish);
    rear(body,finish);
    mirrorBody(g,half);
    g.box({-2.175f,0,.311f},{.047f,.408f,.172f},seal);
    g.box({-2.192f,0,.311f},{.015f,.388f,.155f},basalt);
    if (hood) mirrorBody({*hood},lid);
}

void gannetLamps(Geo g,Mat brake,bool reversing) {
    g.quad({-2.16f,-.13f,.62f},{-2.16f,-.13f,.633f},{-2.16f,.13f,.633f},{-2.16f,.13f,.62f},brake);
    for(float sign:{1.f,-1.f}) {
        auto point=[&](int i,float radius){
            V3 p=radial(jet,sign*Tau*(i%28)/28,radius);
            p.y*=sign;
            return p;
        };
        for(int i=0;i<28;++i)
            g.quad(point(i,.068f),point(i+1,.068f),point(i+1,.082f),point(i,.082f),brake);
        float y=sign*.448f;
        if(reversing) g.quad({-2.186f,y-.047f,.6f},{-2.186f,y-.047f,.616f},
                              {-2.186f,y+.047f,.616f},{-2.186f,y+.047f,.6f},lit(0xfff6e8,6));
    }
}

} // namespace night

#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat carbon{0x1e2429,.27f,.38f};
constexpr Mat shadow{0x090c10,.68f,.09f};
constexpr Mat satin = steel(0x444d56,.36f);
constexpr Mat nickel = steel(0x959fa6,.22f);
constexpr Mat smoked = glass(0x111a22,.12f);
constexpr float stern = -2.315f, prow = 2.461f;
constexpr float jamb = .415f, doorEnd = 1.35f-jamb;
constexpr float faceX = -2.340f;

float breadth(float x) {
    return section(x,{{stern,.982f},{-1.93f,1.026f},{-1.39f,1.033f},{-1.07f,1.031f},
        {-.64f,.976f},{-.12f,.915f},{.52f,.919f},{1.05f,.989f},{1.36f,1.006f},
        {1.79f,.994f},{2.17f,.958f},{prow,.904f}});
}

float belt(float x) {
    return section(x,{{stern,.791f},{-1.94f,.833f},{-1.42f,.857f},{-1.06f,.807f},
        {-.74f,.766f},{.42f,.648f},{.93f,.635f},{1.18f,.782f},{1.35f,.805f},
        {1.56f,.762f},{1.83f,.613f},{2.17f,.521f},{prow,.469f}});
}

float base(float x) {
    return .174f+.151f*smooth(-1.765f,stern,x);
}

// Only wrap the bumper corners beyond the tire envelope.
V3 hull(float x,float y,float z) {
    const float front = sat((x-1.77f)/(prow-1.77f));
    const float back = sat((-x-1.77f)/(-stern-1.77f));
    return {x-front*front*(.094f*y+.264f*y*y)+back*back*.161f*smooth(.864f,.99f,y),y,z};
}

// Root of the side glazing and outer edge of the front service panel.
float rail(float x) {
    return section(x,{{stern,.59f},{-1.69f,.722f},{-.67f,.796f},{.25f,.824f},
        {.84f,.797f},{1.22f,.741f},{1.71f,.635f},{2.18f,.529f},{prow,.444f}});
}

float ledge(float x) {
    return section(x,{{stern,.835f},{-1.89f,.872f},{-1.39f,.9f},{-.87f,.861f},
        {-.52f,.822f},{.42f,.731f},{.86f,.748f},{1.26f,.812f},{1.49f,.801f},
        {1.79f,.718f},{2.12f,.586f},{prow,.428f}});
}

V3 fender(float x,float t) {
    const float a = rail(x), b = breadth(x), l = ledge(x), h = belt(x);
    const float hump = smooth(.61f,1.28f,x)*smooth(2.36f,1.57f,x)
                     + smooth(-.55f,-1.34f,x)*smooth(stern,-1.79f,x);
    V3 q = bezier({x,a,l},{x,lerp(a,b,.5f),l+.014f+.052f*hump},
                  {x,b-.029f,lerp(l,h,.48f)+.022f+.056f*hump},{x,b,h},t);
    return hull(x,q.y,q.z);
}

V3 side(float x,float v) {
    const float inset = smooth(.934f,.43f,std::abs(x));
    const float scoop = smooth(-.935f,-.636f,x)*smooth(.48f,-.52f,x);
    float y = breadth(x)-.016f*v-.025f*v*v-.048f*inset*v;
    y -= (.018f*inset+.093f*scoop)*std::sin(Pi*v);
    y += .022f*inset*smooth(.66f,.813f,v)*smooth(1,.813f,v);
    return hull(x,y,lerp(belt(x),base(x),v));
}

void arch(Geo g,Mat finish,float axle,float radius) {
    constexpr int arcs = 50;
    const bool front = axle>0;
    const float depth = front ? .493f : .633f;
    // Extend the opening at full bump to clear the steered tire shoulder.
    auto rim = [&](float u) {
        float k = 2*u-1, leg = sat((std::abs(k)-.8f)*5);
        float a = 1.486f*clamp(k/.8f,-1,1);
        float x = axle+lerp(.392f,jamb/std::sin(1.486f),leg)*std::sin(a);
        float z = lerp(radius+.085f+(radius+(front?.033f:.026f))*std::cos(a),base(x),leg);
        return V2{x,z};
    };
    auto surround = [&](float u,float v) {
        V2 p = rim(u);
        float w = v*(belt(p.x)-p.y)/(belt(p.x)-base(p.x));
        V3 q = side(p.x,w);
        float flare = smooth(0,.42f,u)*smooth(1,.58f,u);
        q.y += (.007f+.009f*flare)*smooth(.74f,.972f,v)*smooth(0,.1f,u)*smooth(1,.9f,u);
        return q;
    };
    skin(g,finish,arcs,9,surround);
    auto liner = [&](float u,float d) {
        V3 q = surround(u,1);
        q.y = lerp(q.y,depth,d);
        q.z += .003f*sat(16*d);
        // Follow the slope under the service bay, leaving the tire shoulder at full height.
        if (front) q.z = std::min(q.z,ledge(q.x)-.024f+.72f*(q.y-rail(q.x)));
        return q;
    };
    auto strip = [&](Mat m,float from,float to,int rows) {
        auto point = [&](float u,float v){return liner(u,lerp(from,to,v));};
        skin(g,m,arcs,rows,point);
        for (float end : {0.f,1.f}) {
            skin(g,shadow,rows,1,[&](float u,float v) {
                V3 p = point(end,u);
                p.z = lerp(p.z,.113f,v);
                return p;
            },end!=0);
        }
    };
    strip(finish,0,.0625f,1);
    strip(shadow,.0625f,1,front ? 4 : 1);
    V3 hub{axle,depth,radius};
    for (int i=0;i<arcs;++i)
        g.tri(hub,liner(float(i)/arcs,1),liner(float(i+1)/arcs,1),shadow);
    V3 a = liner(0,1), b = liner(1,1);
    V3 c{a.x,depth,.113f}, d{b.x,depth,.113f};
    g.tri(hub,b,d,shadow);
    g.tri(hub,d,c,shadow);
    g.tri(hub,c,a,shadow);
}

// The door's trailing edge and the raised lip of the intake share the same sweep.
float shut(float v) {
    return -.38f+.22f*v-.038f*smooth(.72f,1.f,v);
}

void doors(Geo g,Mat finish) {
    constexpr int rows = 24;
    auto lip = [](float v) {
        return section(v,{{0,-.476f},{.136f,-.647f},{.318f,-.886f},{.45f,-.79f},
            {.71f,-.573f},{.89f,-.267f},{1,-.236f}});
    };
    auto blade = [&](float v) {
        return section(v,{{0,-.436f},{.145f,-.516f},{.319f,-.602f},{.52f,-.488f},
            {.76f,-.296f},{.89f,-.238f},{1,-.226f}});
    };
    auto scoop = [&](float u,float v) {
        float x = lerp(lip(v),blade(v),u);
        V3 p = side(x,v);
        p.y += (.064f-.145f*u)*smooth(0,.237f,v)*smooth(.89f,.39f,v);
        return p;
    };
    skin(g,finish,8,rows,[&](float u,float v) {
        float x = lerp(-doorEnd,lip(v),u);
        V3 p = side(x,v);
        p.y += (scoop(0,v).y-side(lip(v),v).y)*u*u;
        return p;
    });
    auto throat = [&](float u,float v,float depth) {
        V3 p = scoop(u,v);
        float d = (.026f+.974f*smooth(0,.125f,v)*smooth(1,.835f,v))*depth;
        return p+V3{-.059f*d,-.132f*d,.013f*d};
    };
    for (float edge : {0.f,1.f}) {
        skin(g,edge ? finish : carbon,rows,2,[&](float v,float t) {
            return throat(edge,v,.123f*t);
        },edge==0);
        skin(g,carbon,rows,2,[&](float v,float t) {
            return throat(edge,v,lerp(.123f,1.f,t));
        },edge==0);
        skin(g,carbon,8,1,[&](float u,float t) {
            return throat(u,edge,t);
        },edge==0);
    }
    skin(g,shadow,8,rows,[&](float u,float v){return throat(u,v,1);});
    for (int i=0;i<11;++i) {
        float v = .174f+.046f*i;
        skin(g,satin,6,1,[&](float u,float t){return throat(u,v+.018f*t,.77f+.19f*t);});
    }
    // An angular carbon bridge divides the upper and lower branches.
    auto divider = [&](float u,float v) {
        V3 p = scoop(u,lerp(.3125f,.378f-.017f*u,v));
        p.y += .014f*std::sin(Pi*u);
        return p;
    };
    skin(g,carbon,12,2,divider);
    for (float end : {0.f,1.f}) {
        skin(g,satin,12,1,[&](float u,float v){return divider(u,end)-V3{0,.027f*v,0};},end==0);
    }
    auto front = [](float v){return .929f-.084f*v;};
    auto leaf = [&](float u,float v) {
        float x = lerp(blade(v),shut(v)-.003f,u);
        V3 p = side(x,v);
        p.y += (scoop(1,v).y-side(blade(v),v).y)*(1-u)*(1-u);
        return p;
    };
    skin(g,finish,8,rows,leaf);
    for (int i : {0,1}) {
        auto line = [&](float v){return i ? front(v) : shut(v);};
        skin(g,shadow,2,rows,[&](float u,float v){
            return side(line(v)+.006f*(u-.5f),v)-V3{0,.0025f*std::sin(u*Pi),0};
        });
    }
    skin(g,finish,24,rows,[&](float u,float v){
        return side(lerp(shut(v)+.003f,front(v)-.003f,u),v);
    });
    skin(g,finish,3,rows,[&](float u,float v){
        return side(lerp(front(v)+.003f,doorEnd,u),v);
    });
    auto handle = [](float u,float v,float d) {
        float end = .018f*std::abs(2*v-1);
        V3 p = side(lerp(-.299f+end,-.088f-end,u),.034f+.065f*v);
        p.y += d;
        return p;
    };
    skin(g,shadow,10,4,[&](float u,float v){return handle(u,v,.003f);});
    skin(g,finish,10,3,[&](float u,float v){return handle(.045f+.91f*u,.12f+.49f*v,.006f+.005f*v);});
    skin(g,carbon,10,1,[&](float u,float v){return handle(.045f+.91f*u,.61f,.011f-.008f*v);});
}

void sills(Geo g,Mat finish) {
    auto chine = [](float x) {
        float end = smooth(.702f,doorEnd,std::abs(x));
        return V3{x,lerp(.972f-.036f*x,side(x,1).y,end),.145f+.017f*end};
    };
    auto point = [&](float u,float v) {
        float x = lerp(-doorEnd,doorEnd,u);
        V3 a = side(x,1), b = chine(x);
        return bezier(a,a+V3{0,.007f,-.012f},b+V3{0,-.025f,.004f},b,v);
    };
    skin(g,finish,42,5,point);
    skin(g,carbon,42,2,[&](float u,float v) {
        V3 p = point(u,1);
        return p+V3{0,.008f*v,-.032f*v};
    });
    skin(g,carbon,42,3,[&](float u,float v) {
        V3 p = point(u,1);
        return V3{p.x,(p.y+.008f)*v,.113f};
    },true);
}

// The front arch exhaust hooks forward into the crease above the splitter.
// Keep the back wall ahead of the full-lock steering pocket.
void quarters(Geo g,Mat finish) {
    constexpr float start = 1.765f;
    auto hook = [](float v) {
        return section(v,{{0,1.842f},{.443f,1.865f},{.541f,1.913f},
                          {.772f,2.016f},{.956f,1.915f},{1,1.893f}});
    };
    skin(g,finish,18,20,[&](float u,float v){return side(lerp(hook(v),prow,u),v);});
    auto lipEdge = [&](float u,float v){return side(lerp(start,hook(v),u),v);};
    skin(g,finish,6,9,[&](float u,float v){return lipEdge(u,.45f*v);});
    skin(g,finish,6,1,[&](float u,float v){return lipEdge(u,.95f+.05f*v);});
    auto slot = [&](float u,float v,float t) {
        V3 p = lipEdge(u,.45f+.5f*v);
        return p+V3{.009f*t,-.046f*t,.005f*t};
    };
    skin(g,shadow,6,10,[&](float u,float v){return slot(u,v,1);});
    for (float e : {0.f,1.f}) {
        skin(g,e ? finish : carbon,10,3,[&](float v,float d){return slot(e,v,d);},e==0);
        skin(g,carbon,6,2,[&](float u,float d){return slot(u,e,d);},e==0);
    }
    for (float height : {.34f,.61f}) {
        skin(g,satin,8,2,[&](float u,float v){return slot(u,height+.038f*v,.064f+.819f*v);});
    }
    skin(g,finish,18,12,[](float u,float v){return side(lerp(stern,-1.765f,u),v);});
    for (bool front : {false,true}) {
        auto marker = [&](float u,float v,float t) {
            float x = (front ? 1.796f : -2.03f)+.198f*u;
            float w = (front ? .263f : .215f)+.052f*v-.034f*(front ? u : 1-u);
            return side(x,w)+V3{0,t,0};
        };
        skin(g,carbon,9,2,[&](float u,float v){return marker(u,v,.002f);});
        skin(g,front ? steel(0xb9c5c9,.19f) : Mat{0x981718,.21f,.36f},9,3,[&](float u,float v){
            return marker(.025f+.95f*u,.15f+.7f*v,.004f+.002f*std::sin(Pi*v));
        });
    }
}

// The crease along the cantrail separates the broad, almost flat roof from
// the steep side glazing. It dies into the cowling ahead of the windscreen.
constexpr float pillar = .71f, firewall = -.68f, engineEnd = -1.94f, cowl = 1.262f;

V3 canopy(float x,float v) {
    float centre = section(x,{{stern,.84f},{engineEnd,.876f},{-1.62f,.922f},
        {-1.09f,1.016f},{firewall,1.099f},{-.276f,1.136f},{.089f,1.101f},
        {.474f,.993f},{.879f,.839f},{1.093f,.765f},{cowl,.715f},
        {1.73f,.625f},{2.146f,.525f},{prow,.417f}});
    float l = ledge(x), w = rail(x);
    float drop = smooth(engineEnd,-.839f,x)*smooth(cowl,.753f,x);
    float eave = lerp(lerp(centre,l,.66f),centre-.036f,drop);
    float y = w*lerp(pillar,.69f,drop);
    float t = std::min(v/pillar,1.f);
    V3 p{x,t*y,lerp(centre,eave,t*t*(.7f+.3f*t*t))};
    if (v>pillar) {
        t = (v-pillar)/(1-pillar);
        p = bezier(p,{x,lerp(y,w,.39f),lerp(eave,l,.198f)},
            {x,lerp(y,w,.791f),lerp(eave,l,.727f)},{x,w,l},t);
    }
    return hull(x,p.y,p.z);
}

void glazing(Geo g,Mat finish) {
    auto pillarFront = [](float v){
        float a = sat(v/pillar), b = sat((v-pillar)/(1-pillar));
        return .148f-.166f*a*a+.888f*b;
    };
    auto pillarBack = [](float v){
        return -.472f-.156f*sat((v-pillar)/(1-pillar));
    };
    auto edge = [](float){return firewall;};
    auto bottom = [](float v){
        float a = sat(v/pillar);
        return cowl-.183f*a*a-.081f*sat((v-pillar)/(1-pillar));
    };
    auto strip = [&](auto a,auto b,Mat m,int nx,float from,float to,int ny) {
        skin(g,m,nx,ny,[&](float u,float v){
            float w = lerp(from,to,v);
            return canopy(lerp(a(w),b(w),u),w);
        });
    };
    auto trim = [&](float v){return pillarFront(v)+.014f+.033f*sat((v-pillar)/.035f);};
    auto glassStart = [&](float v){return trim(v)+.022f;};
    auto glassEnd = [&](float v){return bottom(v)-.027f;};
    auto quarter = [&](float v){return pillarBack(v)+.245f;};
    auto bar = [&](float v){return quarter(v)+.022f;};
    auto forward = [&](float v){return pillarFront(v)-.023f;};
    auto region = [&](float a,float b,int n,Mat m,Mat rear,Mat border) {
        strip(edge,pillarBack,finish,6,a,b,n);
        strip(pillarBack,quarter,rear,6,a,b,n);
        strip(quarter,bar,border,1,a,b,n);
        strip(bar,forward,m,19,a,b,n);
        strip(forward,pillarFront,border,1,a,b,n);
        strip(pillarFront,trim,finish,2,a,b,n);
        strip(trim,glassStart,shadow,1,a,b,n);
        strip(glassStart,glassEnd,smoked,24,a,b,n);
        strip(glassEnd,bottom,carbon,1,a,b,n);
        strip(bottom,[](float){return cowl+.023f;},finish,8,a,b,n);
    };
    region(0,pillar,12,finish,finish,finish);
    region(pillar,.757f,3,finish,finish,finish);
    region(.757f,.779f,1,carbon,carbon,carbon);
    region(.779f,.978f,8,smoked,smoked,carbon);
    region(.978f,1,1,carbon,carbon,carbon);
    // Flush blades follow the glass all the way into the cowl.
    auto wiper = [&](float u,float v) {
        float t = .033f+.716f*u;
        return canopy(glassEnd(t)-.029f+.015f*v-.016f*std::sin(Pi*u),t);
    };
    skin(g,carbon,18,2,[&](float u,float v){return wiper(u,v)+Up*(.005f+.003f*std::sin(Pi*v));},true);
    for (float e : {0.f,1.f}) {
        skin(g,shadow,18,1,[&](float u,float v){return wiper(u,e)+Up*(v*.005f);},e==0);
    }
    skin(g,carbon,12,8,[&](float u,float v) {
        return wiper(.42f+.486f*u,.5f+.37f*std::cos(Tau*v))+Up*(.01f+.005f*std::sin(Tau*v));
    });
    g.tube(wiper(.906f,.6f),wiper(.906f,.6f)+Up*.015f,.012f,satin,10);
    // The scissor door cut continues across the sill of the window.
    for (bool back : {true,false}) {
        skin(g,shadow,1,8,[&](float u,float v){
            float x = lerp(back ? -.628f : .87f,back ? shut(0) : .929f,v);
            return fender(x+.005f*(u-.5f),v)+Up*.0017f;
        });
    }
}

void deck(Geo g,Mat finish) {
    auto station = [](float u,float v){
        float shift = .088f*smooth(.12f,pillar,v)*std::sin(Pi*u);
        return lerp(engineEnd,firewall,u)+shift;
    };
    auto panel = [&](float u,float v){return canopy(station(u,v),v);};
    // Each shingle has a turned rear edge, a sunken screen and a bright crest.
    for (int i=0;i<5;++i) {
        auto louvre = [&](float u,float v,float lift) {
            float w = lerp(.161f,.669f,v);
            V3 p = panel((i+u)/5,w);
            p.z += lift*(.6f+.4f*std::sin(v*Pi));
            return p;
        };
        auto fold = [&](Mat m,float a,float b,float h,float k,int steps) {
            skin(g,m,steps,10,[&](float u,float v){
                return louvre(lerp(a,b,u),v,lerp(h,k,u));
            });
            for (float j : {0.f,1.f}) {
                skin(g,carbon,steps,1,[&](float u,float v){
                    return louvre(lerp(a,b,u),j,lerp(h,k,u)*v);
                },j!=0);
            }
        };
        fold(shadow,0,.19f,.001f,.032f,1);
        fold(satin,.19f,.215f,.032f,.035f,1);
        fold(finish,.215f,.92f,.035f,.005f,5);
        fold(carbon,.92f,1,.005f,.001f,1);
        for (int j=1;j<=7;++j) {
            float w = j*.125f;
            skin(g,satin,2,1,[&](float u,float v){
                return louvre(.185f*u,w+.015f*v,.003f+.03f*u);
            });
        }
    }
    auto run = [&](Mat m,float a,float b,int ny) {
        skin(g,m,40,ny,[&](float u,float v){return panel(u,lerp(a,b,v));});
    };
    run(finish,0,.147f,5);
    run(carbon,.147f,.161f,1);
    run(finish,.669f,pillar,2);
    run(carbon,pillar,.814f,6);
    run(finish,.814f,1,8);
    skin(g,finish,14,16,[](float u,float v){return canopy(lerp(stern,engineEnd,u),v);});
    // Buttress scoops on the outside of the V12 cover.
    auto fin = [&](float u,float v){
        V3 p = panel(lerp(.077f,.891f,u),lerp(.739f,.977f,v));
        p.z += (.002f+.062f*std::sin(Pi*v))*(.23f+.77f*smooth(0,.91f,u));
        return p;
    };
    skin(g,finish,18,8,fin);
    for (float end : {0.f,1.f}) {
        skin(g,shadow,8,1,[&](float v,float t){
            V3 p = fin(end,v);
            return lerp(p,panel(end ? .891f : .077f,lerp(.739f,.977f,v)),t);
        },end>0);
    }
}

void mirror(Geo g,Mat finish) {
    auto arm = [](float u,float v) {
        V3 p = bezier({.563f,.848f,.669f},{.526f,.906f,.718f},
            {.493f,.926f,.81f},{.455f,.974f,.837f},u);
        return p+V3{(.034f-.012f*u)*std::cos(Tau*v),-.014f*std::sin(Tau*v),.011f*std::sin(Tau*v)};
    };
    skin(g,carbon,10,12,arm);
    // Faceted shell, turned bezel and a slightly convex swept mirror.
    auto pod = [](float v,float r,float d) {
        const V2 a = dir(Tau*v);
        float y = r*.111f*a.x, z = r*.053f*a.y*(1+.18f*a.x);
        return V3{.37f+d-.27f*y,1.011f+y-.11f*d,.85f+z+.16f*y};
    };
    auto shell = [&](float u,float v) {
        return pod(v,1+.068f*std::sin(Pi*u)-.864f*u*u*u,.158f*u);
    };
    skin(g,carbon,10,10,[&](float u,float v){return shell(u,.5f*v);},true);
    skin(g,finish,10,10,[&](float u,float v){return shell(u,.5f+.5f*v);},true);
    skin(g,satin,20,2,[&](float u,float v){return pod(u,1-.135f*v,-.006f*std::sin(Pi*v));},true);
    skin(g,steel(0x91a3b1,.085f),20,4,[&](float u,float v){return pod(u,.865f-.765f*v,-.009f*v);},true);
    for (int i=0;i<20;++i) {
        float a = i/20.f, b = (i+1)/20.f;
        g.tri(pod(0,0,-.009f),pod(b,.1f,-.009f),pod(a,.1f,-.009f),nickel);
        g.tri(pod(0,0,.161f),shell(1,a),shell(1,b),carbon);
    }
}

constexpr float lensRear = 1.741f, lensFront = 2.333f;
float lensEdge(float u,float v) {
    float a = section(u,{{0,.633f},{.22f,.352f},{.534f,.039f},{.653f,.032f},{1,.307f}});
    float b = section(u,{{0,.698f},{.184f,.742f},{.62f,.684f},{.883f,.594f},{1,.48f}});
    return lerp(a,b,v);
}

V3 headlight(float u,float v,float z) {
    return fender(lerp(lensRear,lensFront,u),lensEdge(u,v))+Up*z;
}

void headlights(Geo g,Mat finish) {
    skin(g,finish,92,12,[](float u,float v){return fender(lerp(stern,lensRear,u),v);});
    skin(g,finish,6,12,[](float u,float v){return fender(lerp(lensFront,prow,u),v);});
    auto socket = [](float u,float v,float inset,float z){
        return headlight(lerp(inset,1-inset,u),lerp(inset,1-inset,v),z);
    };
    for (float edge : {0.f,1.f}) {
        skin(g,finish,32,5,[&](float u,float v){
            float x = lerp(lensRear,lensFront,u);
            return fender(x,lerp(lensEdge(u,edge),edge,v));
        },edge==0);
        auto border = [&](Mat m,float a,float b,float d,float e) {
            skin(g,m,32,1,[&](float u,float v){
                return socket(u,edge,lerp(a,b,v),lerp(d,e,v));
            },edge>0);
            skin(g,m,8,1,[&](float u,float v){
                return socket(edge,u,lerp(a,b,v),lerp(d,e,v));
            },edge==0);
        };
        border(carbon,0,.014f,0,.002f);
        border(satin,.014f,.032f,.002f,-.014f);
    }
    skin(g,glass(0x0c1422,.45f),32,10,[&](float u,float v){return socket(u,v,.032f,-.014f);});
    // The two branches pass to either side of a deep-set projector.
    auto ribbon = [&](V2 a,V2 b,float width) {
        V2 n = right(unit(b-a));
        auto guide = [&](float u,float v,float scale,float height){
            V2 p = lerp(a,b,u)+n*((v-.5f)*width*scale);
            return headlight(p.x,p.y,height);
        };
        skin(g,lit(0xdafaff,6),12,2,[&](float u,float v){return guide(u,v,1,.005f);});
        for (float edge : {0.f,1.f}) {
            skin(g,nickel,12,1,[&](float u,float v){return guide(u,edge,1+.53f*v,.005f-.018f*v);},edge==0);
        }
    };
    ribbon({.105f,.707f},{.54f,.833f},.09f);
    ribbon({.52f,.833f},{.767f,.565f},.094f);
    ribbon({.767f,.565f},{.522f,.233f},.087f);
    ribbon({.766f,.565f},{.952f,.565f},.127f);
    auto optic = [](float theta,float radius,float lift) {
        V2 a = dir(Tau*theta);
        // Counter the sweep of the fender so the projector faces forward.
        return headlight(.501f+.128f*radius*a.x,.492f+radius*(.12f*a.x+.139f*a.y),lift);
    };
    auto ring = [&](Mat m,float a,float b,float h,float k){
        skin(g,m,24,2,[&](float u,float v){return optic(u,lerp(a,b,v),lerp(h,k,v));},b>a);
    };
    ring(satin,1.1f,1,-.014f,-.005f);
    ring(nickel,1,.84f,-.005f,-.002f);
    ring(steel(0x27303b),.84f,.727f,-.002f,-.007f);
    ring(Mat{0x6889a5,.12f,.52f},.727f,.544f,-.007f,.001f);
    ring(lit(0xe2f6ff,7),.544f,.052f,.001f,.006f);
    for (int i=0;i<24;++i)
        g.tri(optic(0,0,.006f),optic(i/24.f,.052f,.006f),optic((i+1)/24.f,.052f,.006f),lit(0xe2f6ff,7));
    for (int i=0;i<3;++i) {
        for (int j=0;j<2;++j) {
            V3 p = headlight(.639f+.056f*i,.153f+.103f*j,-.012f);
            g.cone(p,p+V3{.005f,0,.011f},.009f,.006f,nickel,8);
            g.tube(p+V3{.005f,0,.011f},p+V3{.006f,0,.013f},.004f,glass(0xaebdc5),8);
        }
    }
}

V3 bonnetPanel(float u,float v) {
    float x = lerp(cowl+.023f,prow,u);
    V3 p = canopy(x,v);
    float fold = smooth(.014f,.211f,u)*smooth(1,.863f,u);
    p.z += .017f*fold*smooth(.23f,0,std::abs(v-.558f));
    return p;
}

float lidEnd(float v) { return .728f+.047f*v; }

void serviceBay(Geo g,Mat finish,Mesh& hood) {
    Mesh right;
    Geo lid{right};
    auto top = [](float u,float v){return bonnetPanel(u*lidEnd(.989f*v),.989f*v);};
    skin(lid,finish,28,20,top);
    skin(lid,carbon,28,20,[&](float u,float v){
        float rib = std::max(smooth(.085f,0,std::abs(v-.25f)),smooth(.085f,0,std::abs(v-.8f)));
        return top(u,v)-Up*(.012f+.015f*rib*smooth(0,.12f,u)*smooth(1,.88f,u));
    },true);

    // Taper the luggage tub inside the wheel liners and above the intake duct.
    auto rim = [](float u,float v){return V3{lerp(1.38f,2.035f,u),(.426f-.078f*u)*v,lerp(.633f,.463f,u)};};
    auto floor = [](float u,float v){return V3{lerp(1.44f,1.98f,u),(.364f-.066f*u)*v,.394f};};
    skin(g,shadow,1,1,floor);
    auto edge = [&](V2 a,V2 b,int n,bool reverse){
        auto border = [&](float t,float d){
            V2 p = lerp(a,b,t);
            return top(p.x,p.y)-Up*d;
        };
        skin(lid,carbon,n,1,[&](float t,float v){return border(t,.012f*v);},!reverse);
        skin(g,shadow,n,1,[&](float t,float v){return border(t,.018f*v);},reverse);
        skin(g,carbon,n,2,[&](float t,float v){
            V2 p = lerp(a,b,t);
            return lerp(border(t,.018f),rim(p.x,p.y),v);
        },reverse);
        skin(g,rubber(),n,1,[&](float t,float v){
            V2 p = lerp(a,b,t);
            return lerp(rim(p.x,p.y),floor(p.x,p.y),v);
        },reverse);
    };
    edge({0,0},{0,1},20,true);
    edge({0,1},{1,1},28,true);
    edge({1,0},{1,1},20,false);
    mirrorBody({hood},right);

    V3 mount{1.345f,.362f,.667f};
    g.box(mount,{.058f,.12f,.048f},satin);
    for (float offset : {-.036f,.036f}) {
        V3 bolt = mount+V3{0,offset,.024f};
        g.tube(bolt,bolt+Up*.008f,.011f,nickel,6);
    }
    g.tube({mount.x,0,mount.z},mount,.014f,carbon,10,false);
}

void bonnet(Geo g,Mat finish,Mesh* hood) {
    auto band = [&](Mat m,float a,float b,int n) {
        skin(g,m,36,n,[&](float u,float v){return bonnetPanel(u,lerp(a,b,v));});
    };
    if (hood) {
        serviceBay(g,finish,*hood);
        skin(g,finish,10,20,[](float u,float v){
            return bonnetPanel(lerp(lidEnd(.989f*v),1.f,u),.989f*v);
        });
    } else {
        band(finish,0,.989f,20);
    }
    band(shadow,.989f,1,1);
    skin(g,shadow,1,18,[&](float u,float v){
        return bonnetPanel(lidEnd(v)+.007f*u,v)+Up*.002f;
    });
    // Two low ALA ports set in folded pockets ahead of the service lid.
    auto port = [&](float u,float v,float inset,float lift){
        return bonnetPanel(.832f+.038f*u+lerp(-inset,.052f+inset,v),
                           lerp(.296f-inset,.901f+inset,u)-.033f*v)+Up*lift;
    };
    skin(g,shadow,14,3,[&](float u,float v){return port(u,v,0,.003f);},true);
    for (float edge : {0.f,1.f}) {
        skin(g,edge ? carbon : satin,14,1,[&](float u,float v){
            return port(u,edge,.015f*v,.003f+.011f*v);
        },edge>0);
        skin(g,finish,14,3,[&](float u,float v){
            return port(u,edge,.015f+.047f*v,.014f-.014f*v);
        },edge>0);
        skin(g,finish,3,2,[&](float u,float v){
            return port(edge,u,.015f*v,.003f+.011f*v);
        },edge==0);
        skin(g,finish,3,3,[&](float u,float v){
            return port(edge,u,.015f+.047f*v,.014f-.014f*v);
        },edge==0);
    }
}

// The center inlet and outboard brake ducts share one open, swept mouth.
V3 intake(float u,float v) {
    float y = u*(.812f+.047f*std::sin(Pi*v)-.037f*v);
    float z = lerp(.156f+.038f*u*u,.326f+.076f*u*u,v);
    return hull(prow,y,z)+V3{.015f*v-.048f*u*u,0,0};
}

V3 lip(float u) {
    return {2.553f-.106f*u-.362f*u*u,.965f*u,.123f+.009f*u+.023f*smooth(.51f,.83f,u)};
}

void frontValance(Geo g,Mat finish) {
    auto brow = [](float u) {
        return u<.5f ? canopy(prow,u*2) : fender(prow,2*u-1);
    };
    auto cheek = [](float v){return side(prow,1-.693f*v);};
    auto shelf = [&](float u){
        if (u<.85f) return intake(u/.85f,1);
        return lerp(intake(1,1),cheek(1),(u-.85f)/.15f);
    };
    skin(g,finish,40,6,[&](float u,float v){
        V3 p = lerp(shelf(u),brow(u),v);
        return p+V3{.022f*std::sin(v*Pi)*(1-u*u),0,0};
    });
    skin(g,finish,7,12,[&](float u,float v){
        return lerp(intake(1,v),cheek(v),u)+V3{-.026f*std::sin(Pi*u)*std::sin(Pi*v),0,0};
    });
    auto duct = [](float u,float v,float d){
        V3 p = intake(u,v);
        return lerp(p,V3{1.865f,.805f*u,.175f+.199f*v},d);
    };
    // Follow the swept lip with a recessed screen and folded cooling fins.
    // Keep the outer duct shallow too, where the nose turns back most sharply.
    constexpr float screenDepth = .34f;
    for (float edge : {0.f,1.f}) {
        skin(g,carbon,24,2,[&](float u,float v){return duct(u,edge,screenDepth*v);},edge!=0);
    }
    skin(g,carbon,12,2,[&](float u,float v){return duct(1,u,screenDepth*v);});
    skin(g,shadow,24,8,[&](float u,float v){return duct(u,v,screenDepth);});
    for (int i=1;i<8;++i) {
        skin(g,satin,24,1,[&](float u,float v){return duct(u,i*.125f+.026f*v,lerp(.284f,screenDepth,v));});
    }
    for (int i=1;i<14;++i) {
        skin(g,carbon,1,6,[&](float u,float v){return duct((i-.075f+.15f*u)/14,v,.274f);});
        skin(g,shadow,6,1,[&](float v,float d){return duct((i+.075f)/14,v,lerp(.274f,screenDepth,d));},true);
    }
    // This suspended airfoil splits the silhouette into three arrowheads.
    auto splitter = [&](float u,float v) {
        float top = section(u,{{0,.391f},{.38f,.465f},{.52f,.32f},{.82f,.47f},{1,.779f}});
        V3 p = duct(u,top,lerp(.041f,screenDepth,v));
        return p+V3{.054f*(1-v)*(1-u*u),0,.02f*v*v};
    };
    skin(g,carbon,28,4,splitter);
    skin(g,satin,28,1,[&](float u,float v){return splitter(u,0)-Up*(.013f*v);},true);
    skin(g,carbon,28,4,[&](float u,float v){return splitter(u,v)-Up*.013f;},true);
    // The two painted legs meet at the kink in the blade. Their carbon
    // returns separate the outboard brake duct from the center inlet.
    auto strut = [&](auto face,Mat m,bool center){
        skin(g,m,3,1,face);
        for (float edge : {0.f,1.f}) {
            if (center && edge==0) continue;
            skin(g,carbon,1,1,[&](float u,float v){return face(edge,u)-V3{.104f*v,0,0};},edge>0);
        }
    };
    strut([&](float u,float v){
        return lerp(intake(.014f*u,0),splitter(.014f*u,0)-Up*.013f,v);
    },carbon,true);
    auto joint = [&](float u){return splitter(.481f+.036f*u,0);};
    strut([&](float u,float v){
        return lerp(intake(.607f+.052f*u,0),joint(u)-Up*.013f,v);
    },finish,false);
    strut([&](float u,float v){
        return lerp(joint(u),intake(.637f+.047f*u,1),v);
    },finish,false);
    skin(g,finish,40,3,[&](float u,float v){
        V3 p = u<.85f ? intake(u/.85f,0) : lerp(intake(1,0),cheek(0),(u-.85f)/.15f);
        return lerp(p,lip(u),v);
    },true);
    skin(g,carbon,40,2,[](float u,float v){return lip(u)+V3{-.008f*v,0,-.028f*v};},true);
    skin(g,carbon,40,4,[](float u,float v){
        return lerp(lip(u)+V3{-.008f,0,-.028f},V3{1.765f,side(1.765f,1).y*u,.113f},v);
    },true);
    auto corner = [](float u){return side(lerp(1.765f,prow,u),1);};
    skin(g,carbon,18,2,[&](float u,float v){
        return lerp(corner(u),lerp(V3{1.765f,corner(0).y,.113f},lip(1)+V3{-.008f,0,-.028f},u),v);
    });
    g.tri(cheek(0),lip(1),lip(1)+V3{-.008f,0,-.028f},carbon);
}

void rearGuide(Geo g,V2 a,V2 b,float width,Mat m) {
    V2 normal = right(unit(b-a));
    auto point = [&](float u,float v,float d) {
        V2 q = lerp(a,b,u)+normal*((v-.5f)*(width+.009f*d));
        return V3{faceX+.013f*d,q.x,q.y};
    };
    skin(g,m,1,1,[&](float u,float v){return point(u,v,0);},true);
    for (float e : {0.f,1.f}) {
        skin(g,satin,1,1,[&](float u,float v){return point(u,e,v);},e>0);
        skin(g,carbon,1,1,[&](float u,float v){return point(e,u,v);},e==0);
    }
}

void rearLights(Geo g) {
    auto housing = [](float u,float v,float d){
        float y = lerp(.303f+.058f*v,.886f+.02f*v,u)+.011f*d*(2*u-1);
        float z = .62f+.042f*u+(.142f-.016f*u)*v+.007f*d*(2*v-1);
        return V3{-2.329f+.018f*d,y,z};
    };
    skin(g,glass(0x2f0c11,.34f),16,5,[&](float u,float v){return housing(u,v,0);},true);
    for (float e : {0.f,1.f}) {
        skin(g,satin,16,1,[&](float u,float d){return housing(u,e,d);},e>0);
        skin(g,carbon,5,1,[&](float u,float d){return housing(e,u,d);},e==0);
    }
    constexpr Mat red = lit(0xff1a0c,3);
    for (int i=0;i<3;++i) {
        V2 p{.452f+.15f*i,.716f+.012f*i};
        // Two facets cup each fork, leaving the light guides proud of the lens.
        for (float sign : {-1.f,1.f}) {
            auto facet = [&](float u,float v) {
                V2 q = p+V2{-.044f+.042f*u,sign*(.038f-.032f*u)*v};
                return V3{-2.330f-.005f*v,q.x,q.y};
            };
            skin(g,sign>0 ? smoked : steel(0x8b3832,.21f),1,1,facet,sign>0);
        }
        rearGuide(g,p+V2{-.038f,.034f},p,.015f,red);
        rearGuide(g,p+V2{-.038f,-.038f},p,.015f,red);
        rearGuide(g,p+V2{.001f,0},p+V2{.125f,.009f},.016f,red);
        // Vertical microprisms above the light pipe catch side illumination.
        for (int j=0;j<7;++j) {
            V2 q = p+V2{.009f+.013f*j,.017f+.001f*j};
            g.quad({-2.33f,q.x,q.y},{-2.33f,q.x,q.y+.018f},
                   {-2.332f,q.x+.006f,q.y+.018f},{-2.332f,q.x+.006f,q.y},steel(0x8b3832,.21f));
        }
    }
    rearGuide(g,{.463f,.653f},{.847f,.682f},.024f,Mat{0x5c0c12,.16f,.42f});
    rearGuide(g,{.333f,.644f},{.428f,.651f},.021f,steel(0x78838a,.19f));
}

V3 tailEdge(float v) {
    return side(stern,1-v);
}

V3 outlet(float u,float v) {
    float y = u*lerp(.926f,.889f,v);
    return V3{stern+.069f*smooth(.82f,.932f,y),y,lerp(.353f+.011f*u,.596f+.023f*u,v)};
}

void tailBand(Geo g,Mat finish) {
    auto cap = [](float u){return u<.6f ? canopy(stern,u/.6f) : fender(stern,(u-.6f)/.4f);};
    auto upper = [](float u){
        V3 p = lerp(V3{stern,0,.772f},tailEdge(.981f),u);
        p.x = lerp(stern,p.x,smooth(.937f,1,u));
        return p+Up*(.029f*smooth(0,.89f,u)*smooth(1,.9f,u));
    };
    auto under = [](float u){
        return u<.9f ? outlet(u/.9f,1) : lerp(outlet(1,1),tailEdge(.634f),(u-.9f)*10);
    };
    skin(g,finish,40,4,[&](float u,float v){return lerp(upper(u),cap(u),v);},true);
    skin(g,carbon,40,6,[&](float u,float v){
        V3 p = lerp(under(u),upper(u),v);
        p.x = lerp(p.x,stern,smooth(0,.167f,v)*smooth(1,.937f,u));
        return p;
    },true);
    skin(g,finish,9,12,[&](float u,float v){return lerp(outlet(1,v),tailEdge(.634f*v),u);},true);
    rearLights(g);
}

// Rear screen sits behind the exhaust collars. Every hexagon has a folded
// upper rim and a shadowed lower return rather than a flat printed pattern.
void grille(Geo g) {
    for (int col=0;col<29;++col) {
        for (int row=0;row<6;++row) {
            V2 c{.021f+.0315f*col,.379f+.036373f*(row+.5f*(col%2))};
            if (c.y>.574f || c.x>.844f || len(c-V2{.31f,.476f})<.105f) continue;
            auto corner = [&](int i,float r,float d){
                V2 p = c+dir(i*Pi/3)*r;
                return V3{-2.223f+d,p.x,p.y};
            };
            for (int k=0;k<6;++k) {
                g.quad(corner(k,.021f,0),corner(k,.0174f,.004f),
                       corner(k+1,.0174f,.004f),corner(k+1,.021f,0),k<3 ? satin : carbon);
            }
        }
    }
    // Recess the radiator behind the vanes. Leave a clear bore for each pipe.
    auto duct = [](float u,float v,float depth) {
        return lerp(outlet(u,v),V3{-1.95f,.917f*u,.339f+.272f*v},depth);
    };
    for (float edge : {0.f,1.f}) {
        skin(g,carbon,24,4,[&](float u,float d){return duct(u,edge,d);},edge==0);
    }
    skin(g,carbon,6,4,[&](float v,float d){return duct(1,v,d);},true);
    skin(g,shadow,16,4,[&](float u,float v){return duct(u,v,1);},true);
    for (int i=0;i<9;++i) {
        skin(g,satin,12,1,[&](float u,float v){return duct(u,.072f+.102f*i+.027f*v,.711f+.129f*v);},true);
    }
}

void exhaust(Geo g) {
    // A perforated ceramic liner nests in the rolled titanium tip. Cant the
    // rim towards the deck and give the heat shield a six-sided return.
    auto rim = [](float u,float x,float r,float hex) {
        V2 p = dir(Tau*u);
        float flat = std::remainder(Tau*u+Pi/6,Pi/3);
        float radius = r*lerp(1.f,.8660254f/std::cos(flat),hex);
        return V3{x-.118f*radius*p.y,.31f+radius*p.x,.476f+radius*p.y};
    };
    auto roll = [&](Mat m,float xa,float ra,float xb,float rb,float fa=0,float fb=0){
        skin(g,m,36,1,[&](float u,float v) {
            return rim(u,lerp(xa,xb,v),lerp(ra,rb,v),lerp(fa,fb,v));
        },true);
    };
    roll(carbon,-2.212f,.126f,-2.272f,.119f,1,1);
    roll(satin,-2.272f,.119f,-2.277f,.108f,1,1);
    roll(steel(0x675952),-2.277f,.108f,-2.253f,.082f,1,0);
    roll(shadow,-2.253f,.082f,-2.226f,.079f);
    roll(steel(0x645256),-2.226f,.079f,-2.365f,.078f);
    roll(steel(0xb7976b,.25f),-2.365f,.078f,-2.377f,.076f);
    roll(nickel,-2.377f,.076f,-2.381f,.07f);
    roll(steel(0x55454b),-2.381f,.07f,-2.372f,.065f);
    roll(carbon,-2.372f,.065f,-2.031f,.055f);
    for (int j=0;j<24;++j) {
        skin(g,steel(0x645554),2,2,[&](float u,float v) {
            return rim((j+.13f+.74f*u)/24,-2.364f+.058f*v,
                       .064f-.003f*std::sin(Pi*u)-.002f*v,0);
        },true);
    }
    for (int j=0;j<36;++j)
        g.tri({-2.031f,.31f,.476f},rim((j+1)/36.f,-2.031f,.055f,0),rim(j/36.f,-2.031f,.055f,0),shadow);
}

void tailBridge(Geo g,Mat finish) {
    auto beam = [](float u,float v,float d) {
        float y = u*.944f;
        float z = section(y,{{0,.585f},{.308f,.585f},{.37f,.572f},{.628f,.386f},
            {.689f,.366f},{.898f,.366f},{.944f,.394f}});
        float ramp = smooth(.302f,.408f,y)*smooth(.678f,.594f,y);
        return V3{-2.359f+.068f*smooth(.623f,.944f,y)+d,
                  y+v*.01f*ramp,z+v*(.022f+.006f*ramp)};
    };
    skin(g,finish,48,3,[&](float u,float v){
        return beam(u,v,-.004f*std::sin(v*Pi));
    },true);
    // Terminate the return ahead of the screen even at the swept ends.
    auto flange = [&](float u,float v,float d) {
        V3 p = beam(u,v,0);
        p.x = lerp(p.x,-2.234f,d);
        return p;
    };
    for (float edge : {0.f,1.f}) {
        skin(g,edge ? finish : carbon,48,1,[&](float u,float v){
            return flange(u,edge,v);
        },edge>0);
    }
    skin(g,carbon,4,1,[&](float u,float v){return flange(1,u,v);});
}

V3 diffuser(float u,float v) {
    float z = .336f-.223f*u*(2-u)+.013f*v*(1-u);
    return {lerp(-2.368f+.143f*smooth(.73f,1,v),-1.765f,u),v*lerp(.931f,side(-1.765f,1).y,u),z};
}

void floorPan(Geo g) {
    skin(g,carbon,16,28,diffuser,true);
    skin(g,satin,28,2,[](float u,float v){return lerp(diffuser(0,u),outlet(u,0),v);},true);
    skin(g,carbon,18,5,[](float u,float v) {
        return lerp(side(lerp(stern,-1.765f,u),1),diffuser(u,1),v);
    });
    g.tri(outlet(1,0),diffuser(0,1),tailEdge(0),carbon);
    for (float y : {.222f,.395f,.578f,.793f}) {
        auto fin = [&](float u,float v,float t) {
            V3 p = diffuser(u,y);
            float height = (.232f-.049f*y)*(1-u)*(1-u);
            p.x += v*(.032f+.058f*y)*(1-u);
            p.y += .039f*v*(1-u)+.013f*t;
            p.z -= height*v;
            return p;
        };
        for (float e : {0.f,1.f})
            skin(g,carbon,12,3,[&](float u,float v){return fin(.962f*u,v,e);},e==0);
        skin(g,satin,3,1,[&](float u,float v){return fin(0,u,v);},true);
        skin(g,carbon,12,1,[&](float u,float v){return fin(.962f*u,1,v);},true);
    }
    // Recess the plate between the inboard vanes and tie it into the ramp.
    auto mount = [](float u,float v,float t) {
        return V3{-2.321f+.122f*t,u*(.194f-.019f*t),.176f+.151f*v+.018f*t};
    };
    skin(g,carbon,4,2,[&](float u,float v){return mount(u,v,0);},true);
    skin(g,carbon,2,2,[&](float u,float v){return mount(1,u,v);});
    skin(g,carbon,4,2,[&](float u,float v){return mount(u,0,v);});
    for (float end : {-1.f,1.f}) {
        float depth = end>0 ? .493f : .633f;
        float a = end>0 ? doorEnd : -1.765f, b = end>0 ? 1.765f : -doorEnd;
        g.quad({a,0,.113f},{a,depth,.113f},{b,depth,.113f},{b,0,.113f},shadow);
    }
}

// From the trailing lip to the rolled leading edge of the hollow ALA foil.
V3 wing(float chord,float span,float face) {
    float sweep = smooth(.06f,1.f,span);
    float x = -2.314f+.083f*sweep+(.302f-.041f*sweep)*chord;
    float y = .952f*span;
    float z = 1.076f-.046f*span*span-.04f*chord+.019f*chord*chord
            +.011f*smooth(.28f,0,chord)-.012f*smooth(.49f,1,span);
    float thickness = .006f+.027f*std::sin(Pi*std::pow(chord,.76f));
    return {x,y,z-face*thickness*(1-.23f*span)};
}

void aerofoil(Geo g) {
    for (float f : {0.f,1.f}) {
        skin(g,carbon,14,32,[&](float u,float v){return wing(u,v,f);},f!=0);
        skin(g,satin,32,3,[&](float u,float v){
            V3 p = wing(f,u,v);
            p.x += (f ? .004f : -.002f)*std::sin(Pi*v);
            return p;
        },f==0);
    }
    skin(g,carbon,14,2,[](float u,float v){return wing(u,1,v);});
    // A raised Gurney edge thins out at the wingtip.
    auto fence = [](float span,float t) {
        float rise = .012f*(1-.68f*span*span);
        return wing(.018f,span,0)+V3{.003f*t,0,rise*t};
    };
    for (float a : {0.f,1.f}) {
        skin(g,carbon,32,2,[&](float u,float v){return fence(u,v)+V3{.004f*a,0,0};},a==0);
    }
    skin(g,satin,1,32,[&](float u,float v){return fence(v,1)+V3{.004f*u,0,0};});
    // Staggered underside pressure outlets on each side of the central fin.
    for (int i=0;i<4;++i) {
        skin(g,shadow,2,9,[&](float u,float v){
            return wing(.618f+.053f*u,.085f+.204f*i+.18f*v,1)-Up*.0018f;
        },true);
    }
}

// A continuous folded return runs from a pad on the haunch up to the
// raised endplate. Each section is a swept, rounded carbon box spar.
void omega(Geo g,Mat finish) {
    auto path = [](float t) {
        V2 a{.564f,.823f}, b{.581f,.909f}, c{.934f,.947f}, d{.951f,1.043f};
        if (t<.25f) {
            float u = t*4;
            return lerp(a,b,u)+V2{-.009f*std::sin(Pi*u),0};
        }
        if (t<.75f) return lerp(b,c,(t-.25f)*2);
        float u = (t-.75f)*4;
        return lerp(c,d,u)+V2{.011f*std::sin(Pi*u),0};
    };
    auto frame = [&](float t,float u,float v) {
        V2 p = path(t);
        V2 n = unit(right(path(sat(t+.022f))-path(sat(t-.022f))));
        float side = smooth(.675f,.806f,t);
        float width = .126f+.028f*smooth(.245f,0,t)+side*.173f;
        float x = -2.268f+.035f*t+.119f*smooth(0,.245f,t)*(1-side)+width*u;
        float flare = .014f*smooth(.69f,.87f,t)*(1-u);
        p += n*((v-.5f)*(.013f+.029f*smooth(.32f,.206f,t)+side*.009f));
        p.y += .004f*std::sin(Pi*u)*(2*v-1);
        p.y += side*.006f*u;
        p.x += flare;
        return V3{x,p.x,p.y};
    };
    for (float e : {0.f,1.f}) {
        skin(g,carbon,40,8,[&](float t,float u){return frame(t,u,e);},e>0);
        skin(g,satin,40,2,[&](float t,float v){return frame(t,e,v);},e==0);
        skin(g,carbon,8,2,[&](float u,float v){return frame(e,u,v);},e>0);
    }
    // The outer face of each rising post carries a painted fairing.
    skin(g,finish,8,6,[&](float u,float v){
        return frame(.021f+.188f*u,.044f+.905f*v,0)+V3{0,.003f,0};
    });
}

void spine(Geo g,Mat finish) {
    // Forward-facing cooling port feeds the hollow trunk of the central pylon.
    auto trunk = [](float u,float v) {
        float x = lerp(-2.277f,-1.486f,u);
        float z = section(u,{{0,.858f},{.172f,1.052f},{.298f,1.048f},
            {.623f,.993f},{.898f,1.002f},{1,.989f}});
        float w = section(u,{{0,.012f},{.224f,.038f},{.516f,.046f},{1,.113f}});
        V3 a = canopy(x,0), b = canopy(x,w/rail(x));
        float baseZ = b.z+.003f*smooth(engineEnd,-1.48f,x);
        return bezier({x,0,std::max(z,a.z+.016f)},{x,w*.72f,z},
            {x,w*.82f,baseZ+.021f},{x,w,baseZ-.004f},v);
    };
    skin(g,carbon,32,4,[&](float u,float v){return trunk(u,.37f*v);});
    skin(g,finish,32,7,[&](float u,float v){return trunk(u,.37f+.63f*v);});
    for (float end : {0.f,1.f}) {
        V3 root = trunk(end,0);
        root.z = trunk(end,1).z;
        for (int i=0;i<12;++i) {
            V3 a = trunk(end,i/12.f), b = trunk(end,(i+1)/12.f);
            if (end!=0) std::swap(a,b);
            g.tri(root,a,b,shadow);
        }
    }
    for (int i=0;i<5;++i) {
        V3 a = trunk(1,.193f+.144f*i);
        g.tube(a,{a.x,0,a.z},.0024f,satin,6,false);
    }
}

} // namespace

void svj(Geo g,const Spec& s,Mesh* hood) {
    Mesh right;
    Geo half{right};
    Mat finish = lacquer(s.color);
    arch(half,finish,-s.wheelbase*.5f,s.rearRadius);
    arch(half,finish,s.wheelbase*.5f,s.frontRadius);
    quarters(half,finish);
    doors(half,finish);
    sills(half,finish);
    glazing(half,finish);
    deck(half,finish);
    mirror(half,finish);
    bonnet(half,finish,hood);
    headlights(half,finish);
    frontValance(half,finish);
    tailBand(half,finish);
    grille(half);
    exhaust(half);
    tailBridge(half,finish);
    floorPan(half);
    aerofoil(half);
    omega(half,finish);
    spine(half,finish);
    mirrorBody(g,right);
}

} // namespace night

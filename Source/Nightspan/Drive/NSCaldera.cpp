#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat carbon{0x20252b,.29f,.32f};
constexpr Mat graphite{0x333b41,.34f,.45f};
constexpr Mat voidBlack{0x07090c,.83f};
constexpr Mat seal = rubber(0x101317);
constexpr Mat alloy = steel(0x848d96,.31f);
constexpr Mat titanium = steel(0xb6a48c,.24f);
constexpr Mat porcelain = lacquer(0xf2eee1);
constexpr Mat lens = glass(0x10181e,.29f);
constexpr Mat scarlet{0x8b1117,.18f,.19f,.32f};
constexpr float aft = -2.255f, fore = 2.29f, tip = 2.3435f;
constexpr float axle = 1.393f, opening = .402f;
constexpr float rearWell = .646f, frontWell = .485f;
constexpr float lidStart = 1.015f, lidEnd = 2.168f;

// Stations refer to the centerline. Roll only the ends around the lamp clusters.
V3 station(float x,float y,float z) {
    float wrap = smooth(.85f,1.f,y);
    return {x+smooth(-1.81f,aft,x)*(.042f*y*y+.094f*wrap)
             -smooth(1.81f,fore,x)*(.085f*y*y+.122f*wrap),y,z};
}

float breadth(float x) {
    return section(x,{{aft,.954f},{-1.89f,1.023f},{-axle,1.035f},{-.98f,1.024f},
                      {-.47f,.937f},{.24f,.863f},{.77f,.955f},{1.22f,1.016f},
                      {axle,1.022f},{1.82f,1.014f},{2.12f,.992f},{fore,.956f}});
}

float belt(float x) {
    return section(x,{{aft,.659f},{-2.06f,.719f},{-1.8f,.763f},{-1.57f,.813f},
        {-axle,.838f},{-1.19f,.799f},{-.99f,.709f},{-.69f,.625f},{-.1f,.493f},
        {.45f,.462f},{.78f,.546f},{1.f,.649f},{1.22f,.781f},{axle,.81f},
        {1.56f,.779f},{1.8f,.665f},{2.12f,.54f},{fore,.458f}});
}

float rail(float x) {
    return section(x,{{aft,.421f},{-1.74f,.515f},{-1.22f,.543f},{-.58f,.638f},
                      {.05f,.656f},{.68f,.595f},{lidStart,.463f},{1.38f,.416f},
                      {1.83f,.381f},{lidEnd,.34f},{fore,.353f}});
}

float crown(float x) {
    return section(x,{{aft,.716f},{-2.07f,.705f},{-1.58f,.755f},{-1.03f,.769f},
                      {-.43f,.69f},{.36f,.588f},{lidStart,.523f},{1.62f,.454f},
                      {2.02f,.391f},{fore,.338f}});
}

V3 deck(float x,float t) {
    float trough = smooth(.56f,1.36f,x)*smooth(2.29f,1.81f,x);
    float fall = .036f+.044f*trough+.043f*smooth(-.61f,-1.4f,x);
    return station(x,t*rail(x),crown(x)-t*t*fall+.014f*trough*smooth(.84f,.6f,t));
}

// The raised wheel fairing has a steep inboard wall, a broad crest and a tight outer radius.
V3 pod(float x,float t) {
    V3 root = deck(x,1);
    float w = breadth(x), h = belt(x);
    float f = smooth(.52f,1.18f,x)*smooth(2.25f,1.81f,x);
    float r = smooth(-.51f,-1.18f,x)*smooth(aft,-1.83f,x);
    float y = lerp(root.y,w,t);
    float swell = .042f+.038f*f+.024f*r;
    float slot = .053f*smooth(.56f,.05f,std::abs(x));
    float z = section(t,{{0,root.z},{.115f,lerp(root.z,h,.065f)+.097f*f+.019f*r-slot},
        {.31f,lerp(root.z,h,.48f)+.148f*f+.082f*r},
        {.49f,h+swell*.58f},{.7f,h+swell},{.87f,h+swell*.88f},
        {.966f,h+.025f},{1,h}});
    return station(x,y,z);
}

float sill(float x) {
    return .123f+.264f*smooth(-1.8f,aft,x)+.137f*smooth(1.82f,fore,x);
}

V3 side(float x,float t) {
    float carve = smooth(-.99f,-.6f,x)*smooth(.99f,.5f,x);
    float tuck = .025f*t+.014f*t*t+carve*(.106f*t+.129f*std::sin(Pi*t));
    return station(x,breadth(x)-tuck,lerp(belt(x),sill(x),t));
}

void fairing(Geo g,Mat paint,float center) {
    bool front = center>0;
    constexpr int steps = 36;
    auto rim = [&](float u) {
        constexpr float arc = 5.f/6.f;
        float q = (2*u-1)/arc;
        float a = clamp(q,-1,1)*1.492f;
        float leg = sat((std::abs(2*u-1)-arc)*6.f);
        float x = center+std::sin(a)*lerp(.393f,opening/std::sin(1.492f),leg);
        float h = front ? .426f+.375f*std::cos(a) : .442f+.377f*std::cos(a);
        return V2{x,lerp(h,sill(x),leg)};
    };
    auto cheek = [&](float u,float v) {
        auto [x,z] = rim(u);
        V3 p = side(x,v*(belt(x)-z)/(belt(x)-sill(x)));
        float bead = std::min(.009f,1.035f-p.y);
        p.y += bead*smooth(.48f,.91f,v)*smooth(0,.13f,u)*smooth(1,.87f,u);
        return p;
    };
    skin(g,paint,steps,12,[&](float u,float v){return pod(rim(u).x,v);});
    skin(g,paint,steps,4,cheek);
    auto liner = [&](float u,float t) {
        V3 p = cheek(u,1);
        p.y = lerp(p.y,front?frontWell:rearWell,t);
        // The inboard liner follows the bottom of the valley beside the lid.
        float tPod = (p.y-rail(p.x))/(breadth(p.x)-rail(p.x));
        p.z = std::min(p.z,pod(p.x,tPod).z-.014f*smooth(0,.089f,t));
        return p;
    };
    for (int i=0;i<2;i++)
        skin(g,i?seal:carbon,steps,i?5:1,[&](float u,float v){
            return liner(u,i?lerp(.04f,1.f,v):.04f*v);
        });
    V3 hub{center,liner(.5f,1).y,front?.341f:.357f};
    for (int i=0;i<steps;i++) g.tri(hub,liner(float(i)/steps,1),liner(float(i+1)/steps,1),voidBlack);
    V3 a=liner(0,1), b=liner(1,1);
    g.tri(hub,b,a,voidBlack);
    a.z=b.z=.081f;
    g.quad(liner(0,1),liner(1,1),b,a,carbon);
    for(int i=0;i<2;i++){
        skin(g,carbon,4,1,[&](float u,float v){
            V3 p=liner(float(i),u);
            p.z=lerp(p.z,.081f,v);
            return p;
        },i==1);
    }
}

void shell(Geo g,Mat paint) {
    auto panel = [&](float a,float b,int n) {
        skin(g,paint,n,12,[&](float u,float v){return pod(lerp(a,b,u),v);});
        skin(g,paint,n,6,[&](float u,float v){return side(lerp(a,b,u),v);});
    };
    panel(aft,-axle-opening,12);
    fairing(g,paint,-axle);
    panel(-axle+opening,axle-opening,35);
    fairing(g,paint,axle);
    panel(axle+opening,fore,15);
    skin(g,paint,58,7,[](float u,float v){return deck(lerp(aft,lidStart,u),v);});
    skin(g,paint,5,7,[](float u,float v){return deck(lerp(lidEnd,fore,u),v);});

    // Keep the keel inside the swept tires and carry its lip into each wheelhouse.
    auto keel = [](float x,float t){
        float width = lerp(rearWell,frontWell,smooth(-.87f,.87f,x));
        float h = .081f+.006f*smooth(.988f,.8f,std::abs(x));
        return V3{x,t*width,h};
    };
    skin(g,carbon,40,1,[&](float u,float v){return keel(lerp(-1.805f,1.799f,u),v);},true);
    skin(g,carbon,35,1,[&](float u,float v){
        float x=lerp(-axle+opening,axle-opening,u);
        return lerp(side(x,1),keel(x,1),v);
    });
    for (int i=0;i<2;i++) {
        float x=i?1.799f:-1.805f;
        skin(g,carbon,6,1,[&](float u,float v){
            V3 p=keel(x,u);
            p.z=lerp(p.z,.126f,v);
            return p;
        },i==0);
    }
}

void bonnet(Geo lid,Mat paint) {
    auto surface = [](float u,float v){return deck(lerp(lidStart,lidEnd,u),v);};
    auto edge = [&](int i,float u) {
        if (i==0) return surface(u,1);
        if (i==1) return surface(0,u);
        return surface(1,1-u);
    };
    // Carbon edge returns and the inner face travel with the entire clamshell.
    for (int i=0;i<3;i++) {
        skin(lid,carbon,i?8:17,1,[&](float u,float v){return edge(i,u)-Up*(.023f*v);});
        skin(lid,seal,i?8:17,1,[&](float u,float v){
            return (i==0?surface(u,1-.019f*v):surface(i==1?.006f*v:1-.006f*v,u))+Up*.002f;
        },i!=2);
    }
    skin(lid,carbon,14,4,[&](float u,float v){return surface(u,v)-Up*.023f;},true);
    auto patch = [&](float x0,float x1,float a,float b,int n,Mat m) {
        skin(lid,m,n,4,[&](float u,float v){return surface(lerp(x0,x1,u),lerp(a,b,v));});
    };
    patch(0,.2f,0,1,6,paint);
    patch(.2f,.58f,.0f,.24f,12,paint);
    patch(.2f,.58f,.79f,1.f,12,paint);
    patch(.58f,1,0,1,13,paint);
    // Heat extractor recessed between two rolled spars.
    auto vent = [&](float u,float v) {return surface(.2f+.38f*u,.24f+.55f*v);};
    skin(lid,voidBlack,12,5,[&](float u,float v){return vent(u,v)-Up*.019f;});
    for (int i=0;i<4;i++) {
        skin(lid,graphite,10,1,[&](float u,float v){
            V3 p = i<2?vent(u,float(i)):vent(float(i-2),u);
            return p-Up*(v*.019f);
        },i==1||i==2);
    }
    for (int i=0;i<5;i++) {
        float a = .02f+.19f*i;
        auto slat = [&](float u,float v) {
            return vent(a+.159f*u+.015f*v,v)+Up*lerp(.012f,-.016f,u);
        };
        skin(lid,graphite,3,5,slat);
        skin(lid,carbon,5,1,[&](float u,float v){return slat(0,u)-Up*(.01f*v);});
    }
    for (float u : {.09f,.86f}) {
        V3 p = surface(u,.81f);
        V3 n = unit(cross(surface(u+.01f,.81f)-p,surface(u,.82f)-p));
        lid.tube(p,p+n*.004f,.022f,carbon,14);
        lid.tube(p+n*.004f,p+n*.006f,.014f,alloy,12);
        lid.beam(p+n*.007f-V3{0,.009f,0},p+n*.007f+V3{0,.009f,0},.004f,.003f,seal);
    }
    for (float a : {.058f,.158f}) {
        skin(lid,porcelain,21,1,[&](float u,float v){
            return surface(.013f+.973f*u,a+(a<.1f?.079f:.018f)*v)+Up*.004f;
        });
    }
}

void serviceBay(Geo g) {
    auto lip = [](float u,float v){return deck(lerp(lidStart,lidEnd,u),v);};
    auto floor = [&](float u,float v){V3 p=lip(u,v); p.z=.182f; return p;};
    skin(g,voidBlack,18,2,floor);
    for (int i=0;i<3;i++) {
        skin(g,graphite,12,1,[&](float u,float v) {
            V3 p = i==0?lip(u,1):lip(float(i-1),u);
            p.z = lerp(p.z+.001f,.182f,v);
            return p;
        },i!=2);
    }
    g.box({1.526f,.132f,.251f},{.581f,.251f,.136f},graphite);
    g.box({1.526f,.132f,.322f},{.548f,.231f,.015f},alloy);
    for (int i=0;i<12;i++) g.box({1.291f+i*.042f,.132f,.335f},{.013f,.201f,.016f},carbon);
    g.tube({1.151f,.292f,.181f},{1.151f,.292f,.391f},.076f,alloy,18);
    g.tube({1.151f,.292f,.391f},{1.151f,.292f,.405f},.042f,carbon,14);
    g.box({1.059f,.044f,.299f},{.049f,.086f,.231f},carbon);
    g.box({1.805f,.331f,.238f},{.066f,.078f,.118f},graphite);
    g.beam({1.065f,.032f,.417f},{1.801f,.321f,.3f},.034f,.027f,titanium);
    g.tube({1.065f,.032f,.422f},{1.065f,.032f,.438f},.012f,alloy,6);
    g.box({1.964f,.138f,.223f},{.116f,.269f,.079f},carbon);
    for (int i=0;i<4;i++) {
        float y=.039f+i*.057f;
        g.box({1.953f,y,.264f},{.076f,.049f,.009f},graphite);
        g.tube({1.942f,y,.268f},{1.942f,y,.276f},.012f,alloy,8);
    }
    for (int i=0;i<2;i++) {
        V3 a{1.21f,.318f+i*.034f,.303f};
        V3 b{1.96f,.261f+i*.034f,.258f};
        g.tube(a,b,.015f,i?seal:Mat{0xd86618},10);
        g.tube(b,b+V3{0,-.17f,0},.015f,seal,10);
    }
}

// Bow the glass in both directions. The front bow wraps the screen into the door glass.
V3 canopy(float x,float t) {
    float f = smooth(.03f,.99f,x), r = smooth(-.49f,-1.06f,x);
    float sweep = .29f*f+.126f*smooth(-.2f,.28f,x)*(1-f);
    float xx = x+(.195f*r-sweep)*t*t*t;
    float top = section(x,{{-1.06f,crown(-1.06f)},{-.77f,.861f},{-.48f,.977f},
                           {-.21f,1.038f},{.035f,1.031f},{.325f,.922f},
                           {.64f,.72f},{.99f,crown(.99f)}});
    float wide = .97f*rail(xx);
    V3 base = deck(xx,.97f);
    float fall = 1-smooth(.0f,.89f,t);
    float arch = 1-t*t*t*t;
    float h = lerp(arch,fall,.36f);
    float z = lerp(base.z,top,h);
    float blend = std::max(f,r);
    z = lerp(z,deck(xx,.97f*t).z,blend*blend*blend);
    return {xx,wide*t,z+.002f};
}

void greenhouse(Geo g,Mat paint) {
    constexpr Mat screen = glass(0x192d38,.39f);
    constexpr Mat quarter = glass(0x12232f,.37f);
    auto glazing = [&](float a,float b,int n,Mat upper,Mat lower,Mat frame=carbon) {
        auto pane = [&](float lo,float hi,int k,Mat m) {
            skin(g,m,n,k,[&](float u,float v){
                return canopy(lerp(a,b,u),lerp(lo,hi,v));
            });
        };
        pane(0,.638f,7,upper);
        pane(.638f,.666f,2,frame);
        pane(.666f,.972f,6,lower);
        pane(.972f,1,1,seal);
    };
    glazing(-1.06f,-.7f,6,carbon,paint);
    glazing(-.7f,-.584f,3,paint,paint);
    glazing(-.584f,-.567f,1,paint,seal);
    glazing(-.567f,.103f,12,paint,quarter);
    glazing(.103f,.123f,1,seal,seal);
    glazing(.123f,.16f,2,carbon,carbon);
    glazing(.16f,.934f,19,screen,screen,screen);
    glazing(.934f,.99f,3,seal,seal,seal);
    for (float x : {-.567f,.16f,.934f}) {
        skin(g,seal,18,1,[&](float u,float v){
            return canopy(x,u*.972f)-Up*(v*.013f);
        },x==.934f);
    }
    skin(g,seal,32,1,[](float u,float v) {
        return canopy(lerp(-1.06f,.99f,u),1.f)-Up*(.014f*v);
    });
    // Sliding door vent with a flush latch and a ceramic frit along the sill.
    for (float t : {.823f,.941f}) {
        skin(g,carbon,10,1,[&](float u,float v){
            return canopy(-.396f+.327f*u,t+.009f*v)+V3{0,.004f,.003f};
        });
    }
    for (float x : {-.396f,-.079f}) {
        skin(g,carbon,2,6,[&](float u,float v){
            return canopy(x+.01f*u,.823f+.127f*v)+V3{0,.004f,.003f};
        });
    }
    g.beam(canopy(-.112f,.87f),canopy(-.112f,.906f),.015f,.014f,alloy);
    skin(g,porcelain,18,2,[](float u,float v){
        return canopy(-.598f+.684f*u,.542f+.047f*v)+Up*.003f;
    });

    // Low ram-air scoop. Its oval mouth clears the roll hoop.
    auto scoop = [](float u,float v) {
        float x = lerp(-1.239f,-.106f,u);
        float h = section(x,{{-1.239f,.802f},{-.752f,.956f},{-.362f,1.066f},{-.106f,1.07f}});
        float base = x< -1.06f ? crown(x) : canopy(x,.218f).z;
        return V3{x,(.119f+.047f*(1-u))*std::sin(v*Pi*.5f),
                  lerp(base-.012f,h,std::cos(v*Pi*.5f))};
    };
    skin(g,carbon,19,6,scoop);
    skin(g,voidBlack,9,1,[&](float u,float v){
        V3 p=scoop(1,u);
        return lerp(p,V3{p.x,p.y,1.012f},v);
    },true);
    skin(g,alloy,9,1,[&](float u,float v){return scoop(.989f+.011f*v,u)+Up*.002f;},true);

    // Long rear glass panel with embedded ceramic borders and louvred heat shields.
    auto hatch = [](float u,float v){
        float x = lerp(-2.137f+.076f*v*v,-.924f-.065f*v,u);
        return deck(x,.061f+(.72f+.084f*u)*v)+Up*.009f;
    };
    skin(g,quarter,20,7,hatch);
    for (int i=0;i<4;i++) {
        auto rim = [&](float u,float v) {
            return i<2 ? hatch(u,i?1.f-.037f*v:.037f*v) :
                         hatch(i==2?.017f*v:1.f-.017f*v,u);
        };
        skin(g,carbon,19,1,[&](float u,float v){return rim(u,v)+Up*.003f;},i==1||i==2);
        skin(g,seal,19,1,[&](float u,float v){return rim(u,0)+Up*(.003f-.018f*v);},i==0||i==3);
    }
    for (int i=0;i<6;i++) {
        float x = -2.062f+.084f*i;
        skin(g,graphite,2,5,[&](float u,float v){
            return deck(x+.056f*u+.066f*v,.157f+.544f*v)+Up*(.012f+.027f*(1-u));
        });
        skin(g,seal,5,1,[&](float u,float v){
            return deck(x+.066f*u,.157f+.544f*u)+Up*(.039f-.029f*v);
        });
    }
}

void mirrors(Geo g,Mat paint) {
    V3 root = pod(.508f,.285f);
    V3 elbow{.393f,.856f,.726f};
    g.beam(root,elbow,.037f,.024f,carbon);
    g.beam(pod(.365f,.273f),elbow,.022f,.016f,graphite);
    g.ellipsoid(root,{.066f,.045f,.019f},seal,12,5);
    g.ellipsoid({.401f,.892f,.748f},{.113f,.13f,.056f},carbon,16,7);
    g.ellipsoid({.42f,.895f,.764f},{.104f,.13f,.047f},paint,16,7);
    g.ellipsoid({.316f,.891f,.749f},{.023f,.103f,.044f},seal,14,6);
    g.ellipsoid({.309f,.891f,.75f},{.022f,.095f,.037f},glass(0xb5cdd8,.82f),14,6);
    g.beam({.432f,1.021f,.758f},{.48f,.997f,.756f},.007f,.007f,lit(0xffaa45,.95f));
}

void flanks(Geo g,Mat paint) {
    // A floating turning vane forms the outer lip of the sidepod intake.
    auto vane = [](float u,float v) {
        float x = lerp(-1.032f,.304f,u)+.201f*v;
        float y = section(x,{{-1.032f,.971f},{-.69f,.969f},{.1f,.882f},{.506f,.845f}});
        return V3{x,y+.024f*std::sin(Pi*v),.126f+(.43f-.397f*smooth(-.93f,.49f,x))*v};
    };
    skin(g,paint,17,4,vane,true);
    skin(g,carbon,17,4,[&](float u,float v){return vane(u,v)-V3{0,.017f,0};});
    skin(g,carbon,17,1,[&](float u,float v){return vane(u,1)-V3{0,.017f*v,0};},true);
    skin(g,carbon,6,1,[&](float u,float v){return vane(1,u)-V3{0,.017f*v,0};});
    skin(g,voidBlack,6,9,[&](float u,float v){
        return lerp(side(-.673f+.094f*v,.937f-.632f*v),vane(.177f,v)-V3{0,.013f,0},u);
    });
    for(int i=0;i<8;i++) {
        float t=.073f+.114f*i;
        g.beam(side(-.653f+.094f*t,.937f-.632f*t),vane(.18f,t)-V3{0,.014f,0},.01f,.011f,graphite);
    }
    auto skirt = [](float u,float v){
        float x=lerp(-.991f,.991f,u);
        float y=.919f+.089f*smooth(.23f,1.f,std::abs(x));
        return V3{x,lerp(.667f,y,v),.105f+.029f*v*v};
    };
    skin(g,carbon,21,2,skirt);
    skin(g,carbon,21,2,[&](float u,float v){return skirt(u,v)-Up*.03f;},true);
    skin(g,graphite,21,1,[&](float u,float v){return skirt(u,1)-Up*(v*.03f);});
    for(int i=0;i<2;i++){
        skin(g,carbon,2,1,[&](float u,float v){return skirt(float(i),u)-Up*(.03f*v);},i==1);
    }
    for (float t : {.219f,.36f}) {
        skin(g,porcelain,18,1,[&](float u,float v){
            return vane(.06f+.75f*u,t+(t<.3f?.097f:.029f)*v)+V3{0,.004f,0};
        },true);
    }
    // Split lines run from each aperture across the shoulder and down the door.
    for (float x : {-.606f,.594f}) {
        skin(g,seal,1,20,[&](float u,float v){
            return pod(x+.008f*u+.054f*v,v)+Up*.003f;
        });
        skin(g,seal,1,15,[&](float u,float v){
            float h=x<0?.294f*v:v;
            return side(x+.008f*u+.054f-.229f*h,h)+V3{0,.004f,0};
        });
    }
    // Recessed pull and the return of the intake under the shoulder.
    skin(g,voidBlack,8,4,[](float u,float v){
        return pod(-.49f+.169f*u,.332f+.109f*v)+Up*.005f;
    });
    skin(g,graphite,7,2,[](float u,float v){
        return pod(-.477f+.144f*u,.391f+.044f*v)+Up*.009f;
    });
    skin(g,carbon,14,7,[](float u,float v) {
        return side(-.764f+.624f*u+.046f*v,.224f+(.591f-.535f*u)*v)+V3{0,.008f,0};
    });
    skin(g,carbon,28,2,[](float u,float v){
        return side(-.542f+1.29f*u,.171f+.025f*v)+V3{0,.005f,0};
    });
    // The cooperative's white open square, scaled to the scallop under the door.
    auto mark = [](float u,float v) {
        return side(-.053f+.152f*u-.036f*v,.231f+.344f*v)+V3{0,.005f,.001f};
    };
    for (float t : {0.f,.912f}) {
        skin(g,porcelain,8,1,[&](float u,float v){return mark(.088f+.824f*u,t+v*.088f);});
        skin(g,porcelain,1,10,[&](float u,float v){return mark(t+u*.088f,v);});
    }
    for (int i=0;i<3;i++) {
        skin(g,porcelain,2,6,[&](float u,float v){
            return side(.232f+i*.074f+.033f*u-.085f*v,.254f+.29f*v)+V3{0,.005f,0};
        });
    }
    for(int i=0;i<4;i++) {
        float x=.762f+.048f*i;
        auto slot = [&](float u,float v){
            return side(x+.028f*u-.104f*v,.178f+.431f*v)+V3{0,.006f,0};
        };
        skin(g,voidBlack,2,8,slot);
        // Roll the leading edge out of the wheel vent and tuck both ends into the skin.
        auto louvre = [&](float u,float v) {
            float lift=.003f+.017f*smooth(0,.25f,v)*smooth(1,.75f,v);
            return slot(.636f+.508f*u,v)+V3{0,lift*(1-u*u)-.006f*u*u,0};
        };
        skin(g,graphite,2,8,louvre);
        skin(g,carbon,8,1,[&](float u,float v){return lerp(louvre(0,u),slot(.636f,u),v);});
        for (float e : {0.f,1.f}) {
            skin(g,carbon,2,1,[&](float u,float v){
                return lerp(louvre(u,e),slot(.636f+.508f*u,e)-V3{0,.008f,0},v);
            },e==0);
        }
    }
    for (float x : {-1.98f,-.875f,.975f,1.982f}) {
        skin(g,seal,1,20,[&](float u,float v){return pod(x+.008f*u,v)+Up*.004f;});
        skin(g,seal,1,8,[&](float u,float v){return side(x+.008f*u,v)+V3{0,.004f,0};});
    }
}

void extractors(Geo g) {
    for (int end : {-1,1}) {
        auto fair = [&](float u,float v) {
            float x = axle*end-.277f+.511f*u+.05f*v;
            return pod(x,.596f+.24f*v);
        };
        skin(g,voidBlack,12,4,[&](float u,float v){return fair(u,v)+Up*.004f;});
        for (int i=0;i<7;i++) {
            float x = .012f+.14f*i;
            skin(g,carbon,2,4,[&](float u,float v){
                return fair(x+.113f*u,.033f+.934f*v)+Up*(.006f+.023f*(1-u));
            });
            skin(g,graphite,4,1,[&](float u,float v){
                return fair(x,.033f+.934f*u)+Up*(.029f-.024f*v);
            });
        }
        for (float t : {.561f,.852f}) {
            skin(g,graphite,18,1,[&](float u,float v){return pod(axle*end-.286f+.578f*u,t+.023f*v)+Up*.005f;});
        }
        for (float t : {.406f,.486f}) {
            skin(g,porcelain,25,1,[&](float u,float v) {
                float x = axle*end-.578f+1.107f*u;
                float line = t+.103f*smooth(.721f,1.f,u)-.068f*smooth(.28f,0,u);
                return pod(x,line+(t<.45f?.059f:.016f)*v)+V3{0,-.005f,.006f};
            });
        }
    }
}

// Turn the upper skin into a rounded brow above the open tunnels.
void valance(Geo g,Mat paint,bool front) {
    float x = front?fore:aft;
    auto end = [&](float t,float v){
        V3 a = t<.5f ? deck(x,2*t) : pod(x,2*t-1);
        V3 b = station(x,a.y-.039f*smooth(.84f,1.f,t),sill(x)+
                    (front?.013f*std::sin(t*Pi):.071f*smooth(.12f,.51f,t)*smooth(.97f,.77f,t)));
        return lerp(a,b,v);
    };
    for(int i=0;i<2;i++) {
        auto layer = [&](float a,float b,Mat finish,int n){
            skin(g,finish,12,n,[&](float u,float v){
                return end((i+u)*.5f,lerp(a,b,v));
            },front);
        };
        layer(0,.122f,paint,2);
        layer(.122f,.906f,carbon,4);
        layer(.906f,1,paint,1);
        skin(g,voidBlack,12,1,[&](float u,float v){
            V3 p=end((i+u)*.5f,1);
            p.x=lerp(p.x,front?1.82f:-1.82f,v);
            return p;
        },front);
    }
    skin(g,voidBlack,2,2,[&](float u,float v) {
        return V3{front?1.821f:-1.821f,u*.96f,lerp(.09f,front?.337f:.486f,v)};
    },!front);
}

void splitter(Geo g,Mat paint) {
    auto blade = [](float u,float v){
        float y=v*1.016f;
        float x=tip-.032f*v*v-.162f*smooth(.733f,1,v);
        return V3{lerp(1.799f,x,u),y,.119f+.023f*smooth(.89f,1,v)+.012f*u*u};
    };
    skin(g,carbon,4,21,blade);
    skin(g,carbon,4,21,[&](float u,float v){return blade(u,v)-Up*.034f;},true);
    skin(g,graphite,21,1,[&](float u,float v){return blade(1,u)-Up*(.034f*v);},true);
    skin(g,graphite,6,1,[&](float u,float v){return blade(u,1)-Up*(.034f*v);});
    skin(g,paint,20,1,[&](float u,float v){
        return blade(1,.692f*u+.25f)-Up*(.012f+.009f*v)+V3{.0015f,0,0};
    },true);
    for (int i=0;i<3;i++) {
        // Keel supports angle apart, dividing the radiator inlet from the brake scoops.
        auto wall = [&](float u,float v,float across) {
            float y=std::array{.191f,.551f,.967f}[i]+std::array{.079f,-.066f,-.071f}[i]*v;
            float x=lerp(1.81f,2.305f-.169f*smooth(.65f,.977f,y)-.047f*v,u);
            return V3{x,y+across*(.019f+.029f*u*u),.107f+.201f*v};
        };
        for(int k=0;k<2;k++)
            skin(g,carbon,4,3,[&](float u,float v){return wall(u,v,k-.5f);},k==1);
        skin(g,i==1?paint:graphite,2,5,[&](float u,float v){return wall(1,v,u-.5f);});
    }
    for (int i=0;i<15;i++) {
        float y=.293f+.012f*i;
        g.beam({2.088f,y,.129f},{2.06f,y,.308f},.004f,.008f,graphite);
    }
    for (int i=0;i<3;i++){
        V3 p{2.091f-.025f*i,.73f,.181f+.038f*i};
        g.beam(p-V3{0,.155f,0},p+V3{0,.149f,.007f},.097f,.009f,graphite);
    }
    for(int i=0;i<5;i++){
        float y=.021f+i*.035f;
        g.beam({2.046f,y,.118f},{2.068f,y,.281f},.008f,.011f,graphite);
    }
    g.cone({1.876f,.754f,.217f},{2.038f,.754f,.217f},.063f,.083f,alloy,18,false);
    g.tube({1.873f,.754f,.217f},{2.041f,.754f,.217f},.076f,voidBlack,18);
    for(int i=0;i<2;i++) {
        auto flick = [&](float u,float v) {
            float x=1.824f+.31f*u;
            return side(x,.785f-.175f*i+.132f*u)+V3{-.008f*v,.038f*v+.01f*std::sin(Pi*u),.012f*v};
        };
        skin(g,carbon,9,2,flick);
        skin(g,carbon,9,2,[&](float u,float v){return flick(u,v)-Up*.011f;},true);
        skin(g,graphite,9,1,[&](float u,float v){return flick(u,1)-Up*(v*.011f);});
    }
}

void headlight(Geo g) {
    auto cover = [](float y,float z) {
        V3 p=station(fore,y,z);
        p.x+=.035f-.176f*(z-.44f);
        return p;
    };
    auto face = [&](float u,float v) {
        float d=u-.5f;
        float y=.789f+.367f*d-.105f*d*d-.038f*(v-.5f);
        float z=.44f+.09f*d-.022f*d*d+(.144f-.376f*d*d)*(v-.5f);
        return cover(y,z);
    };
    skin(g,lens,14,4,[&](float u,float v){return face(u,v)-V3{.014f,0,0};});
    for (int i=0;i<4;i++) {
        auto rim = [&](float t){return i<2?face(t,float(i)):face(float(i-2),t);};
        skin(g,carbon,16,1,[&](float u,float v){
            V3 p=rim(u);
            return lerp(p,station(fore,p.y,p.z)-V3{.016f,0,0},v);
        },i==0||i==3);
        skin(g,graphite,16,1,[&](float u,float v){return rim(u)-V3{.014f*v,0,0};},i==1||i==2);
    }
    // The outer reflector turns around the cheek with the split light guide.
    for (int i=0;i<3;i++) {
        V3 p=face(.276f+i*.224f,.5f);
        float radius=i==1 ? .044f : .031f;
        auto ring=[&](float u,float r,float depth){
            V2 q=dir(Tau*u)*(radius*r);
            return cover(p.y+q.x,p.z+q.y)-V3{depth,0,0};
        };
        auto bevel=[&](float a,float b,float da,float db,Mat m){
            skin(g,m,16,1,[&](float u,float v){return ring(u,lerp(a,b,v),lerp(da,db,v));});
        };
        bevel(1,.89f,.015f,.002f,graphite);
        bevel(.89f,.75f,.002f,.004f,alloy);
        bevel(.75f,.64f,.004f,.01f,voidBlack);
        bevel(.64f,.47f,.01f,.004f,lit(0x8db5d4,1.2f));
        for(int j=0;j<16;j++)
            g.tri(p,ring(j/16.f,.47f,.004f),ring((j+1)/16.f,.47f,.004f),lit(0xe3f4ff,3.25f));
    }
    for(float z : {.061f,.849f})
        skin(g,lit(0xe3f8ff,2.6f),16,1,[&](float u,float v){
            return face(.057f+.89f*u,z+.084f*v);
        });
    skin(g,lit(0xe3f8ff,2.6f),2,5,[&](float u,float v){return face(.056f+.039f*u,.145f+.704f*v);});
    skin(g,lit(0xff9737,1.4f),1,5,[&](float u,float v){return face(.926f+.035f*u,.19f+.584f*v);});
}

void diffuser(Geo g,Mat paint) {
    auto floor = [](float u,float v) {
        float y=v*.994f;
        float x=lerp(-1.805f,-tip+.051f*v*v+.125f*smooth(.825f,1,v),u);
        float h=.044f+.165f*smooth(.172f,.475f,v)*smooth(1,.79f,v);
        return V3{x,y,.102f+h*u*u};
    };
    skin(g,carbon,7,24,floor,true);
    skin(g,graphite,7,24,[&](float u,float v){return floor(u,v)-Up*.023f;});
    skin(g,graphite,24,1,[&](float u,float v){return floor(1,u)-Up*(v*.023f);});
    skin(g,carbon,7,1,[&](float u,float v){return floor(u,1)-Up*(.023f*v);},true);
    for (float y : {.126f,.247f,.432f,.681f,.853f,.983f}) {
        auto fence = [&](float u,float v,float d){
            V3 p=floor(u,y);
            p.z=lerp(.083f+.025f*u,p.z+.012f,v);
            p.y+=d*.007f;
            return p;
        };
        for(int i=0;i<2;i++) skin(g,carbon,7,1,[&](float u,float v){return fence(u,v,i-.5f);},i==0);
        skin(g,alloy,1,1,[&](float u,float v){return fence(1,v,u-.5f);},true);
        skin(g,carbon,7,1,[&](float u,float v){return fence(u,0,v-.5f);});
    }
    // Outer buttress and spine of the venturi tunnel.
    for (int i=0;i<2;i++) {
        auto wall = [&](float u,float v,float d) {
            float y=i?.971f-.066f*v:.279f+.098f*v;
            float x=lerp(-1.81f,(i?-2.178f:-2.31f)+.048f*v,u);
            return V3{x,y+d*(.027f+.024f*v),lerp(.135f,i?.4f:.458f,v)};
        };
        for(int j=0;j<2;j++) skin(g,carbon,3,3,[&](float u,float v){return wall(u,v,j-.5f);},j==0);
        skin(g,paint,1,5,[&](float u,float v){return wall(1,v,u-.5f);},true);
    }
    for(int i=0;i<6;i++) {
        float z=.251f+i*.032f;
        g.beam({-2.014f,.34f,z},{-2.002f,.892f,z+.007f},.084f,.009f,graphite);
    }
    for (int i=0;i<3;i++) {
        float y=.441f+i*.182f;
        g.beam({-2.024f,y,.246f},{-2.024f,y,.452f},.013f,.02f,carbon);
    }
    g.beam({-2.245f,.159f,.39f},{-2.284f,.134f,.279f},.032f,.025f,alloy);
    g.beam({-2.218f,.357f,.387f},{-2.29f,.175f,.246f},.024f,.024f,graphite);
}

void exhaustPort(Geo g) {
    constexpr V3 mouth{-2.291f,.225f,.611f};
    auto ring = [&](float x,float r,float t) {
        V2 d=dir(t*Tau);
        return mouth+V3{x,r*d.x,r*d.y};
    };
    auto lip = [&](float x0,float r0,float x1,float r1,Mat m) {
        skin(g,m,32,1,[&](float u,float v){return lerp(ring(x0,r0,u),ring(x1,r1,u),v);});
    };
    // Recess the fasteners and cooling slots between the two rolled heat shield edges.
    lip(.021f,.107f,.082f,.127f,graphite);
    lip(.012f,.102f,.021f,.107f,alloy);
    lip(.018f,.099f,.012f,.102f,graphite);
    lip(.018f,.087f,.018f,.099f,steel(0x564e49));
    lip(.012f,.082f,.018f,.087f,titanium);
    lip(.028f,.074f,.012f,.082f,voidBlack);
    lip(0,.067f,.058f,.076f,steel(0x8f7862,.24f));
    lip(0,.061f,0,.067f,titanium);
    lip(.038f,.058f,0,.061f,steel(0x3e3131));
    g.tube(mouth+V3{.033f,0,0},mouth+V3{.042f,0,0},.06f,voidBlack,32);
    for (int i=0;i<12;i++) {
        V3 p=ring(.018f,.093f,i/12.f);
        g.tube(p,p-V3{.004f,0,0},.0045f,titanium,6);
        skin(g,voidBlack,2,1,[&](float u,float v){
            return ring(.0165f,.089f+.008f*v,(i+.204f+.592f*u+.054f*v)/12);
        });
    }
}

V3 rearLens(float t,float h,float d=0) {
    float y=.743f+.52f*(t-.5f);
    float z=.579f+.078f*(t-.5f)+.031f*smooth(.672f,1,t)+h;
    return {-2.279f+.042f*(t-.5f)+.087f*smooth(.719f,1,t)+d,y,z};
}

void rearCluster(Geo g) {
    auto housing = [](float u,float v){
        return rearLens(u,(v-.5f)*(.146f-.052f*std::abs(2*u-1)),.009f);
    };
    skin(g,lens,18,3,housing,true);
    for(int i=0;i<4;i++) {
        skin(g,carbon,12,1,[&](float u,float v){
            V3 p=i<2?housing(u,float(i)):housing(float(i-2),u);
            return lerp(p,V3{-2.175f+.144f*smooth(.85f,1,p.y),p.y*.944f,p.z},v);
        },i==1||i==2);
    }
    for(float h : {-.041f,.032f}) {
        skin(g,scarlet,17,1,[&](float u,float v){return rearLens(.017f+.963f*u,h-.002f+.016f*v,.004f);},true);
        skin(g,lit(0xff1b12,1.65f),17,1,[&](float u,float v){return rearLens(.025f+.945f*u,h+.009f*v,.003f);},true);
    }
    for (int i=0;i<11;i++) {
        float t=.143f+.066f*i;
        skin(g,scarlet,2,1,[&](float u,float v){
            return rearLens(t+.055f*u+.005f*v,-.021f+.043f*v,.006f);
        },true);
    }
    for(int i=0;i<3;i++) {
        skin(g,scarlet,2,1,[&](float u,float v) {
            return rearLens(.874f+.034f*i+.016f*u+.011f*v,-.019f+.038f*v,.003f);
        },true);
    }
    skin(g,alloy,4,1,[](float u,float v){return rearLens(.024f+.105f*u,-.014f+.028f*v,.004f);},true);
}

void aerofoil(Geo g,Mat paint) {
    // Tapered center fin with a narrow foot where it meets the engine cover.
    auto fin = [](float u,float v){
        float x=lerp(-1.886f+.045f*v,-.63f-.248f*v,u);
        float peak=section(x,{{-1.886f,.896f},{-1.43f,.933f},{-1.02f,.977f},{-.63f,.952f}});
        return V3{x,lerp(.038f,.009f,v),lerp(crown(x)-.012f,peak,v)};
    };
    skin(g,paint,17,3,fin,true);
    skin(g,carbon,21,1,[&](float u,float v){V3 p=fin(u,1); p.y*=v; return p;});
    skin(g,graphite,6,1,[&](float u,float v){V3 p=fin(0,u); p.y*=v; return p;});
    skin(g,graphite,6,1,[&](float u,float v){V3 p=fin(1,u); p.y*=v; return p;},true);
    skin(g,porcelain,19,1,[&](float u,float v){return fin(.063f+.803f*u,.76f+.091f*v)+V3{0,.003f,0};},true);
    for(int i=0;i<3;i++) {
        skin(g,porcelain,2,4,[&](float u,float v){
            return fin(.186f+.066f*i+.026f*u-.061f*v,.263f+.385f*v)+V3{0,.003f,0};
        },true);
    }
    for(int i=0;i<2;i++) {
        auto blade = [&](float u,float v,float sideSign){
            float x = (i?-2.329f:-2.21f)+(i?.145f:.323f)*u+.046f*v*v;
            float thickness = (i?.009f:.018f)*std::sin(Pi*std::pow(u,1.45f))+.002f;
            float z = (i?1.012f:.95f)-(i?.047f:.043f)*u-.024f*std::sin(Pi*u)+.023f*v*v;
            return V3{x,.991f*v,z+thickness*sideSign};
        };
        skin(g,carbon,10,8,[&](float u,float v){return blade(u,v,1);});
        skin(g,graphite,10,8,[&](float u,float v){return blade(u,v,-1);},true);
        for(int j=0;j<2;j++) {
            skin(g,j?graphite:paint,8,1,[&](float u,float v){return blade(float(j),u,2*v-1);},j==0);
        }
        if (i) {
            skin(g,porcelain,1,12,[&](float u,float v){return blade(.182f+.087f*u,v,1)+Up*.003f;});
            for (int k=0;k<3;k++) {
                skin(g,porcelain,6,2,[&](float u,float v){
                    return blade(.355f+.59f*u,.724f+.061f*k+.034f*v+.043f*u,1)+Up*.003f;
                });
            }
        }
    }
    auto plate = [](float u,float v,float d) {
        float x=lerp(-2.321f+.029f*v,-1.791f-.047f*v,u);
        return V3{x,.99f+.012f*d,lerp(.805f+.026f*u,1.064f-.072f*u,v)};
    };
    for(int i=0;i<2;i++) skin(g,carbon,10,4,[&](float u,float v){return plate(u,v,i-.5f);},i==1);
    for(int i=0;i<4;i++) skin(g,i==1?paint:graphite,10,1,[&](float u,float v){
        return i<2?plate(u,float(i),v-.5f):plate(float(i-2),u,v-.5f);
    },i==0||i==3);
    skin(g,paint,12,2,[&](float u,float v){return plate(.042f+.91f*u,.106f+.128f*v,.72f);},true);
    // The flap adjusts in an arc above the two fixed main plane pickups.
    auto track = [&](float t,float w,float d) {
        return plate(.1f+.032f*t*t+w,.69f+.211f*t,d);
    };
    skin(g,graphite,2,6,[&](float u,float v){return track(v,.075f*(u-.5f),.74f);},true);
    skin(g,voidBlack,1,6,[&](float u,float v){return track(.085f+.83f*v,.033f*(u-.5f),.89f);},true);
    for (V3 p : {track(.57f,0,.89f),plate(.414f,.626f,.5f),plate(.804f,.54f,.5f)}) {
        g.tube(p,p+V3{0,.003f,0},.014f,graphite,8);
        g.tube(p+V3{0,.003f,0},p+V3{0,.006f,0},.008f,alloy,6);
    }

    // Goose-neck pick-up leaves the pressure face of the main plane clean.
    auto neck = [](float u,float v,float d){
        float y=.454f+d*.029f;
        return bezier({-1.649f+.121f*v,y,.683f},{-1.898f+.162f*v,y,1.008f+.062f*v},
                      {-1.923f-.069f*v,y,1.038f+.054f*v},{-1.979f-.056f*v,y,.888f},u);
    };
    for(int i=0;i<2;i++) {
        skin(g,graphite,16,2,[&](float u,float v){return neck(u,v,i-.5f);},i==0);
        skin(g,carbon,16,1,[&](float u,float v){return neck(u,float(i),v-.5f);},i==1);
    }
    for (float t : {.16f,.47f,.79f}) {
        V3 p=neck(t,.5f,.5f);
        g.tube(p,p+V3{0,.004f,0},.007f,alloy,8);
    }
    g.box({-1.6f,.454f,.736f},{.193f,.068f,.027f},carbon);
    for (float x : {-1.671f,-1.529f}) g.tube({x,.454f,.747f},{x,.454f,.756f},.011f,alloy,8);
}

} // namespace

void caldera(Geo g,const Spec& s,Mesh* hood) {
    Mesh right,lid;
    Geo half{right};
    Mat paint=lacquer(s.color);
    shell(half,paint);
    bonnet({lid},paint);
    if (hood) serviceBay(half);
    greenhouse(half,paint);
    mirrors(half,paint);
    flanks(half,paint);
    extractors(half);
    valance(half,paint,true);
    valance(half,paint,false);
    splitter(half,paint);
    headlight(half);
    diffuser(half,paint);
    exhaustPort(half);
    rearCluster(half);
    aerofoil(half,paint);
    mirrorBody(g,right);
    mirrorBody(hood?Geo{*hood}:g,lid);

    g.box({-2.304f,0,.271f},{.032f,.391f,.162f},carbon);
    g.box({-2.317f,0,.271f},{.009f,.37f,.148f},graphite);
    g.box({-2.262f,0,.528f},{.034f,.081f,.137f},seal);
    for (int i=0;i<5;i++)
        g.box({-2.28f,0,.479f+.024f*i},{.008f,.06f,.013f},scarlet);
    // Park the single pantograph against the curved lower windscreen.
    auto wipe = [](float t) {
        float side = .46f-.992f*t;
        V3 p=canopy(.885f-.043f*t,std::abs(side));
        if(side<0) p.y=-p.y;
        return p+Up*.011f;
    };
    for(int i=0;i<14;i++) g.beam(wipe(i/14.f),wipe((i+1)/14.f),.016f,.013f,seal);
    V3 pivot=canopy(.949f,.61f);
    g.tube(pivot,pivot+Up*.023f,.017f,graphite,10);
    g.beam(pivot+Up*.02f,wipe(.54f)+Up*.011f,.014f,.012f,carbon);
    g.beam(wipe(.54f)+Up*.011f,wipe(.68f),.012f,.01f,graphite);
}

void calderaLamps(Geo g,Mat brake,bool reversing) {
    for (float d : {-1.f,1.f}) {
        auto point = [&](float t,float h) {
            V3 p=rearLens(t,h);
            p.y*=d;
            return p;
        };
        auto lensStrip = [&](float a,float b,float h,Mat m) {
            if (d>0) std::swap(a,b);
            g.quad(point(a,-h),point(b,-h),point(b,h),point(a,h),m);
        };
        for(int i=0;i<11;i++) {
            float t=.147f+.066f*i;
            lensStrip(t,t+.046f,.017f,brake);
        }
        if(reversing) lensStrip(.028f,.125f,.012f,lit(0xfff6e8,6));
    }
    for(int i=0;i<5;i++) {
        float z=.479f+.024f*i;
        g.quad({-2.285f,.028f,z-.006f},{-2.285f,-.028f,z-.006f},
               {-2.285f,-.028f,z+.006f},{-2.285f,.028f,z+.006f},brake);
    }
}

} // namespace night

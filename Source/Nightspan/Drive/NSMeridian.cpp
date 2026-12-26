#include "NSCoachwork.h"

namespace night {
namespace {

constexpr float End=2.486f, Axle=1.5095f, Span=.475f, Sill=.144f;
constexpr float Bulkhead=Axle-Span, EndArch=Axle+Span;
constexpr V3 Out{0,1,0}, Forward{1,0,0};
constexpr Mat Graphite=steel(0x343e44,.31f), Obsidian=lacquer(0x101a20);
constexpr Mat Gold=steel(0xe6c698,.22f), Bronze=steel(0x937351,.36f);
constexpr Mat Nickel=steel(0xa2afae,.22f), Carbon{0x1b2228,.36f,.32f};
constexpr Mat Seal=rubber(0x0e1216), Void{0x06090c,.85f};
constexpr Mat Amber=lit(0xffbf72,1.64f), Wick=lit(0xffda98,2.35f);
constexpr Mat Polar=glass(0x102436,.61f), Frit=glass(0x09141f,.38f);

// Both fairings turn inward at the tips. The rocker runs in a much tighter
// waist than the shoulder, leaving room for a separate outboard air blade.
float sweep(float x,float y) {
    float q=y*y;
    return x+smooth(-2.f,-End,x)*q*(.033f+.136f*q*q)
            -smooth(2.f,End,x)*q*(.086f+.187f*q*q);
}

float belt(float x) {
    return section(x,{{-End,.725f},{-2.17f,.793f},{-1.55f,.918f},{-1.32f,.902f},
        {-.78f,.761f},{-.17f,.694f},{.422f,.673f},{.944f,.756f},
        {1.49f,.891f},{1.73f,.859f},{2.075f,.685f},{End,.529f}});
}

float breadth(float x) {
    return section(x,{{-End,.998f},{-2.06f,1.027f},{-1.54f,1.039f},
        {-1.03f,1.003f},{-.4f,.891f},{.142f,.849f},{.745f,.94f},
        {1.42f,1.018f},{1.782f,1.012f},{2.157f,.993f},{End,.933f}});
}

V3 side(float x,float v) {
    float hollow=smooth(1.3f,.63f,std::abs(x));
    float d=section(v,{{0,0},{.12f,.009f},{.28f,-.012f},{.59f,-.042f},
                       {.8f,-.033f},{.948f,-.008f},{1,-.015f}});
    // Keep the center of the door clear of the tub, with the deep scoops at the shoulders.
    float width=breadth(x);
    float depth=.121f*smooth(.835f,1.009f,width);
    d-=hollow*(depth*smooth(.08f,.62f,v)*smooth(1,.62f,v)+.026f*v);
    float y=width+d;
    return {sweep(x,y),y,lerp(belt(x),Sill,v)};
}

float waist(float x) {
    return section(x,{{-End,.493f},{-1.91f,.403f},{-1.46f,.417f},{-.98f,.535f},
        {-.325f,.689f},{.223f,.671f},{.708f,.567f},{1.214f,.399f},
        {1.63f,.384f},{2.15f,.477f},{End,.486f}});
}

float keel(float x) {
    return section(x,{{-End,.721f},{-2.291f,.697f},{-1.89f,.742f},
        {-1.44f,.823f},{-.78f,1.045f},{-.375f,1.118f},{-.2755f,1.121f},
        {-.08f,1.116f},{.284f,1.061f},{.955f,.824f},{1.29f,.687f},
        {1.817f,.561f},{2.319f,.434f},{End,.405f}});
}

V3 crown(float x,float v) {
    float y=waist(x)*v;
    float edge=section(x,{{-End,.724f},{-2.21f,.704f},{-1.67f,.722f},
        {-.947f,.755f},{-.435f,.704f},{.33f,.67f},{.711f,.68f},
        {1.163f,.636f},{1.68f,.563f},{2.25f,.449f},{End,.42f}});
    float k=keel(x), q=v*v, flute=std::sin(Pi*v);
    float z=lerp(k,edge,q*(.31f+.69f*q));
    z-=.029f*smooth(1.05f,1.43f,x)*smooth(End,2.14f,x)*flute*flute;
    return {sweep(x,y),y,z};
}

// Concave root, high pontoon crown, rolled outer edge. The steep inside
// surfaces over the wheel keep the longitudinal valleys clear of the tire.
V3 haunch(float x,float v) {
    V3 a=crown(x,1), b=side(x,0);
    float wheel=smooth(.77f,1.29f,std::abs(x))*smooth(2.23f,1.82f,std::abs(x));
    float h=std::max(a.z,b.z)+.019f+.027f*wheel;
    float y=lerp(a.y,b.y,.75f-.086f*wheel);
    V3 high{x,y,h}, p;
    if(v<.6875f) {
        p=bezier(a,{x,a.y+.079f,a.z-.025f},{x,a.y+.062f,h},high,v/.6875f);
    } else {
        p=bezier(high,{x,y+.069f,h},{x,b.y-.013f,h-.004f},b,(v-.6875f)/.3125f);
    }
    p.x=sweep(x,p.y);
    return p;
}

// Half of each wheel opening, developed as concentric strips. The last
// strip fades into the quarter skin, with no backing disc across the rim.
constexpr int ArchSteps=36;

float archX(float axle,float u) {
    float t=2*u-1;
    return axle+Span*(.87f*std::sin(1.51f*clamp(t/.79f,-1,1))/std::sin(1.51f)+.13f*t);
}

void shroud(Geo g,float axle,Mat enamel) {
    const bool front=axle>0;
    const float hub=front?.445f:.465f;
    const float depth=front?.467f:.663f;
    constexpr int n=ArchSteps;
    auto lip=[&](float u,float offset) {
        float t=2*u-1, a=1.51f*clamp(t/.79f,-1,1);
        float leg=sat((std::abs(t)-.79f)/.21f);
        float x=axle+(.409f+offset)*std::sin(a)+.009f*t;
        float z=lerp(hub+(.401f+offset)*std::cos(a),Sill,leg);
        return V3{x,1.0505f-.035f*leg-.011f*std::sin(a)*std::sin(a),z};
    };
    auto flange=[&](float u,float k) {
        V3 p=lip(u,.03f*k);
        float t=2*u-1;
        float foot=sat((std::abs(t)-.79f)/.21f);
        float reach=Span-(.409f+.03f)*std::sin(1.51f)-.009f;
        p.x+=std::copysign(reach*foot,t);
        p.y+=section(k,{{0,-.009f},{.24f,0},{.42f,-.001f},{.88f,-.005f},{1,-.008f}});
        p.y+=foot*(side(axle+std::copysign(Span,t),1).y-
                    (1.0505f-.035f-.011f*std::sin(1.51f)*std::sin(1.51f)-.008f));
        return p;
    };
    auto strip=[&](float a,float b,Mat m) {
        skin(g,m,n,1,[&](float u,float v){return flange(u,lerp(a,b,v));},true);
    };
    strip(0,.24f,Graphite);
    strip(.24f,.42f,Gold);
    strip(.42f,.88f,Obsidian);
    strip(.88f,1,Seal);
    // Narrow the return above the inboard shoulder. At steering lock the
    // rubber sweeps behind the crease where the tub dives under the hood.
    auto liner=[&](float u,float v) {
        V3 p=flange(u,0);
        p.y=lerp(p.y,depth,v);
        if(front) p.z=std::min(p.z,section(p.y,{{depth,.524f},{.55f,.72f},
            {.618f,.805f},{.717f,.855f},{1.05f,.861f}}));
        return p;
    };
    skin(g,Seal,n,front?7:1,liner);
    skin(g,enamel,n,7,[&](float u,float v){
        V3 p=flange(u,1);
        float x=archX(axle,u);
        V3 q=side(x,v);
        q.x=lerp(x,p.x,v);
        float draw=smooth(.83f,1.f,std::abs(2*u-1));
        float bulge=lerp(.006f,.024f,draw)*std::sin(Pi*v);
        q.y=lerp(lerp(breadth(x),p.y,v)+bulge,q.y+v*(p.y-side(x,1).y),draw);
        q.z=lerp(belt(x),p.z,v);
        return q;
    });
    for(float t:{0.f,1.f}) {
        V3 b=side(axle+Span*(2*t-1),1);
        V3 c=liner(t,1), d{b.x,depth,Sill};
        V3 e=flange(t,0);
        if(t==0)g.quad(b,e,c,d,Carbon);
        else g.quad(d,c,e,b,Carbon);
    }
    // The low inboard wall sits behind the steering envelope.
    skin(g,Void,n,1,[&](float u,float v){
        V3 p=liner(u,1);
        p.z=lerp(p.z,Sill-.014f,v);
        return p;
    });
}

void quarters(Geo g,Mat enamel) {
    auto sectionSkin=[&](float a,float b,int n,bool arch) {
        auto x=[&](float u){return arch?archX(.5f*(a+b),u):lerp(a,b,u);};
        skin(g,enamel,n,16,[&](float u,float v){return haunch(x(u),v);});
        if(arch) {
            shroud(g,.5f*(a+b),enamel);
            return;
        }
        skin(g,enamel,n,a==-Bulkhead?14:7,[&](float u,float v){return side(x(u),v);});
        if(a!=-Bulkhead)return;
        skin(g,Carbon,n,1,[&](float u,float v){
            V3 p=side(x(u),1);
            return lerp(p,{x(u),0,.119f},v);
        });
    };
    sectionSkin(-End,-EndArch,14,false);
    sectionSkin(-EndArch,-Bulkhead,ArchSteps,true);
    sectionSkin(-Bulkhead,Bulkhead,32,false);
    sectionSkin(Bulkhead,EndArch,ArchSteps,true);
    sectionSkin(EndArch,End,14,false);
    for(float axle:{-Axle,Axle}) {
        float y=axle>0?.467f:.663f;
        g.quad({axle-Span,0,.119f},{axle-Span,y,Sill},{axle+Span,y,Sill},{axle+Span,0,.119f},Carbon);
    }
}

float cowl(float v) {return 1.277f-.615f*v*v;}
float sternGlass(float v) {return -1.963f+.991f*v*v;}
float hoodTip(float v) {return 2.293f-.154f*v*v;}

void canopy(Geo g,Mat enamel) {
    auto pane=[](float u,float v) {
        return crown(lerp(sternGlass(v),cowl(v),u),v);
    };
    auto band=[&](float a,float b,int n,Mat m,float start,float end) {
        skin(g,m,48,n,[&](float u,float v){
            return pane(u,lerp(a,b,v))+Up*lerp(start,end,v);
        });
    };
    band(0,.934f,14,Polar,0,0);
    band(.934f,.951f,1,Frit,0,0);
    band(.951f,.962f,1,Seal,0,-.011f);
    band(.962f,.976f,1,Bronze,-.011f,.004f);
    band(.976f,1,2,Obsidian,.004f,0);
    for(float t:{0.f,1.f}) {
        float direction=t==0?1.f:-1.f;
        skin(g,Frit,2,18,[&](float u,float v){
            return pane(t+direction*.018f*u,v)+Up*.003f;
        },t==1);
        skin(g,Graphite,1,18,[&](float u,float v){
            return pane(t,v)+Up*lerp(-.018f,.003f,u);
        },t==1);
        skin(g,Gold,1,18,[&](float u,float v){
            return pane(t+direction*(.003f+.003f*u),v)+Up*.005f;
        },t==1);
    }
    // A pair of swept spars separates the side glass from the roof.
    auto spar=[&](float u,float v) {
        float a=std::sin(Pi*u);
        float t=.924f-.272f*a;
        return pane(.023f+.956f*u,t+(v-.5f)*(.019f+.029f*a));
    };
    skin(g,Seal,44,4,[&](float u,float v) {
        return spar(u,v)+(Up+Out)*(.003f+.007f*std::sin(Pi*v));
    });
    skin(g,Obsidian,44,3,[&](float u,float v) {
        return spar(u,.19f+.6f*v)+(Up+Out)*(.01f+.004f*std::sin(Pi*v));
    });
    skin(g,Gold,44,1,[&](float u,float v){
        return spar(u,.067f+.115f*v)+(Up+Out)*.009f;
    });
    skin(g,Frit,3,10,[&](float u,float v){
        return pane(.23f+.008f*u-.053f*v,.72f+.223f*v)+(Up+Out)*.005f;
    });
    // Rear field, separated by a curving center keel and metallic heater traces.
    for(int i=0;i<8;i++) {
        skin(g,steel(0x5c5550),1,14,[&](float u,float v){
            return pane(.032f+.019f*i+.0012f*u,.86f*v)+Up*.0032f;
        });
    }
    skin(g,enamel,18,12,[](float u,float v){
        return crown(lerp(-End,sternGlass(v),u),v);
    });
    auto tailKeel=[](float u,float v) {
        float x=lerp(-2.439f,-.746f,u);
        return crown(x,v*(.03f+.129f*std::sin(Pi*u)))+
            Up*(.003f+.05f*(1-v*v)*std::sin(Pi*u));
    };
    skin(g,Obsidian,28,5,tailKeel);
    skin(g,Gold,28,1,[&](float u,float v){return tailKeel(u,.096f*v)+Up*.002f;});
    skin(g,Graphite,28,1,[&](float u,float v){return tailKeel(u,1)-Up*(.011f*v);});
}

void bonnet(Geo g,Geo hood,Mat enamel) {
    auto panel=[](float u,float v){return crown(lerp(cowl(v),hoodTip(v),u),v);};
    skin(g,enamel,6,12,[](float u,float v){return crown(lerp(hoodTip(v),End,u),v);});
    skin(hood,enamel,26,14,panel);
    skin(hood,Carbon,26,14,[&](float u,float v){return panel(u,v)-Up*.024f;},true);
    // The flange and the reveal travel with the bonnet. The fixed aperture
    // slopes inward to a shielded high voltage tray between the front wheels.
    auto well=[](float u,float v){return V3{lerp(1.308f,2.18f,u),.336f*v,.335f};};
    skin(g,Void,2,2,well);
    auto edge=[&](V2 a,V2 b,int n) {
        auto rim=[&](float u,float v) {
            V2 t=lerp(a,b,u)+right(unit(b-a))*v;
            return panel(t.x,t.y);
        };
        skin(hood,Graphite,n,1,[&](float u,float v){return rim(u,0)-Up*(.024f*(1-v));});
        skin(hood,Seal,n,1,[&](float u,float v){return rim(u,.011f*v)+Up*.002f;});
        skin(g,Carbon,n,3,[&](float u,float v){
            V2 t=lerp(a,b,u);
            return lerp(rim(u,0)-Up*.003f,well(t.x,t.y),v);
        });
    };
    edge({1,0},{1,1},14);
    edge({1,1},{0,1},26);
    edge({0,1},{0,0},14);
    g.box({1.685f,.132f,.395f},{.556f,.238f,.112f},Graphite);
    g.box({1.685f,.132f,.457f},{.531f,.218f,.014f},Obsidian);
    for(int i=0;i<13;i++)
        g.box({1.479f+.033f*i,.133f,.468f},{.012f,.162f,.011f},Nickel);
    for(float x:{1.441f,1.956f}) {
        g.tube({x,.214f,.412f},{x,.299f,.412f},.027f,Bronze,10);
        g.tube({x,.299f,.412f},{x,.325f,.412f},.019f,Seal,10);
    }
    g.tube({1.434f,.311f,.412f},{1.967f,.311f,.412f},.016f,rubber(0xe07426),10);
    g.box({2.071f,.181f,.373f},{.128f,.283f,.073f},Carbon);
    // Dark NACA recesses with sprung vanes, following the twin hood valleys.
    auto port=[&](float u,float v,float height) {
        float t=.31f+.47f*u;
        float half=.034f+.124f*std::sin(Pi*u*.971f);
        return panel(t,.586f-.17f*u+half*(2*v-1))+Up*height;
    };
    skin(hood,Seal,22,6,[&](float u,float v){return port(u,v,.003f);});
    skin(hood,Void,22,5,[&](float u,float v){return port(.02f+.944f*u,.087f+.826f*v,.005f);});
    for(int i=0;i<5;i++) {
        auto blade=[&](float u,float v){
            return port(.103f+.149f*i+.102f*u+.021f*v,.074f+.852f*v,
                        .006f+.021f*(1-u*u)*std::sin(Pi*v));
        };
        skin(hood,Graphite,3,8,blade);
        skin(hood,i==0?Gold:Nickel,1,8,[&](float u,float v){
            return blade(0,v)-Up*((.004f+.016f*std::sin(Pi*v))*(1-u));
        });
    }
    skin(hood,Bronze,26,1,[&](float u,float v){
        return panel(.041f+u*.917f,.161f*(1-u)+.016f+.013f*v)+Up*.0028f;
    });
}

void airChannels(Geo g,Mat enamel) {
    auto rail=[](float u,float v) {
        float x=lerp(-Bulkhead,Bulkhead,u);
        V3 root=side(x,1);
        float width=.014f+.118f*std::sin(Pi*u);
        return root+V3{0,width*v,-.024f*v+.017f*std::sin(Pi*v)};
    };
    skin(g,Obsidian,36,3,rail);
    skin(g,Carbon,36,1,[&](float u,float v){return rail(u,1)-Up*(.029f*v);});
    skin(g,Graphite,36,1,[&](float u,float v){return lerp(rail(u,1)-Up*.029f,rail(u,0),v);});
    skin(g,Gold,36,1,[&](float u,float v){return rail(u,.82f+.113f*v)+Up*.002f;});
    // A boomerang-shaped intake on the door, with a folded lip that bridges
    // across to the rear wheel and a second, smaller outlet at the front.
    for(bool front:{false,true}) {
        auto mouth=[&](float u,float v,float d) {
            float wave=std::sin(Pi*v);
            float x=front? .971f-.064f*v-.042f*wave : -.99f+.122f*v+.031f*wave;
            x+=(front?-1:1)*u*(.034f+(front?.257f:.533f)*wave*wave+.135f*v);
            V3 p=side(x,.155f+.748f*v);
            return p+Out*(.006f+d*(.006f+.089f*wave));
        };
        skin(g,Void,7,18,[&](float u,float v){return mouth(u,v,0);},front);
        // Fold the exposed part of each vane back into the blade's inner wall.
        for(int i=0;i<6;i++) {
            float t=.21f+.104f*i;
            auto vane=[&](float u,float v) {
                float k=front?.525f-.481f*u:.475f+.481f*u;
                return mouth(k,t+.035f*u,lerp(-.03f,.414f-.316f*u,v));
            };
            skin(g,Graphite,5,1,vane);
            skin(g,i==2?Bronze:Carbon,5,1,[&](float u,float v){
                return lerp(vane(u,1),vane(u,0)-Up*(.014f-.01f*u),v);
            });
            g.tri(vane(1,0),vane(1,0)-Up*.004f,vane(1,1),Carbon);
        }
        auto blade=[&](float u,float v) {
            float k=(front?1.f:0.f)+(front?-1.f:1.f)*u*.475f;
            float height=(.045f+.955f*u)*std::sin(Pi*v);
            return mouth(k,v,height)+Out*(.019f*std::sin(Pi*u)*std::sin(Pi*v));
        };
        skin(g,enamel,5,18,blade);
        skin(g,Carbon,1,18,[&](float u,float v) {
            return lerp(blade(1,v),mouth(front?.525f:.475f,v,-.086f),u);
        },front);
        skin(g,Gold,1,18,[&](float u,float v){
            return blade(.953f+.046f*u,v)+Out*.0021f;
        });
    }
    auto seam=[&](V2 a,V2 b) {
        skin(g,Seal,22,1,[&](float u,float v) {
            V2 t=lerp(a,b,u)+right(unit(b-a))*(.009f*(v-.5f));
            return side(t.x,t.y)+Out*.007f;
        });
    };
    seam({-.564f,0},{-.113f,.824f});
    seam({-.113f,.824f},{.43f,.824f});
    seam({.43f,.824f},{.668f,0});
    for(float x:{-.564f,.668f}) {
        skin(g,Seal,1,18,[&](float u,float v){
            return haunch(x+.007f*(u-.5f),v)+(Out+Up)*.0028f;
        });
    }
    skin(g,Obsidian,15,4,[](float u,float v){
        return side(-.421f+.189f*u,.117f+.033f*(v-.5f)*(.23f+.77f*std::sin(Pi*u)))+Out*.004f;
    });
    skin(g,Bronze,8,1,[](float u,float v){return side(-.397f+.149f*u,.118f+.01f*v)+Out*.006f;});
}

void satellites(Geo g,Mat enamel) {
    // The aft radiator slots are split by sprung gold-edged fins. Each fin
    // is swept away from the canopy and stands proud at its trailing end.
    auto bay=[](float u,float v,float height) {
        float x=lerp(-2.296f,-1.109f,u)+.186f*v;
        float width=.074f+.341f*std::sin(Pi*(.063f+.903f*u));
        return haunch(x,.384f+.261f*u+width*(v-.5f))+Up*height;
    };
    skin(g,Seal,20,5,[&](float u,float v){return bay(u,v,.004f);});
    skin(g,Obsidian,20,5,[&](float u,float v){return bay(.02f+.961f*u,.037f+.926f*v,.007f);});
    for(int i=0;i<3;i++) {
        auto fin=[&](float u,float v) {
            float width=.023f+.058f*std::sin(Pi*u);
            V3 p=bay(.042f+.92f*u,.188f+.312f*i+width*(v-.5f),.009f);
            float rise=(.108f-.019f*i)*std::sin(Pi*u)*(1.24f-u);
            p+=V3{-.139f,.041f,.12f}*(rise/.12f)*(1-std::abs(2*v-1));
            return p;
        };
        for(int k=0;k<2;k++) {
            skin(g,k?enamel:Graphite,24,1,[&](float u,float v){
                return fin(u,.5f*(k+v));
            });
            skin(g,Gold,24,1,[&](float u,float v){
                return fin(u,.5f+.076f*(k+v-1))+Up*.003f;
            });
        }
    }
    // Camera mirror nacelle, with a recessed reflective face and swept stay.
    auto post=[](float u,float v) {
        V3 p=bezier({.547f,.724f,.681f},{.517f,.81f,.767f},
                    {.437f,.85f,.807f},{.392f,.954f,.808f},v);
        return p+V3{.024f*std::cos(Tau*u),0,.011f*std::sin(Tau*u)}*(1+.65f*(1-v));
    };
    skin(g,Obsidian,10,12,post,true);
    V3 center{.33f,.958f,.813f};
    auto pod=[&](float u,float v) {
        float y=std::cos(Tau*u),z=std::sin(Tau*u);
        float scale=std::cos(1.525f*v);
        return center+V3{.142f*std::sin(1.525f*v)-.027f*y*scale,
                         .086f*y*scale,(.038f*z+.009f*y)*scale};
    };
    skin(g,Graphite,20,1,[&](float u,float v){return pod(u,.066f*v);});
    skin(g,Gold,20,1,[&](float u,float v){return pod(u,.066f+.032f*v);});
    skin(g,enamel,20,7,[&](float u,float v){return pod(u,.098f+.902f*v);});
    auto rim=[&](float u){return lerp(pod(u,0),center,.137f)+Forward*.004f;};
    skin(g,Seal,20,1,[&](float u,float v){return lerp(pod(u,0),rim(u),v);},true);
    for(int i=0;i<20;i++) {
        float a=i/20.f,b=(i+1)/20.f;
        g.tri(center,rim(b),rim(a),steel(0xb3c3cc,.09f));
        g.tri(center+Forward*.143f,pod(a,1),pod(b,1),Obsidian);
    }
}

V3 cap(float x,float u) {
    return u<12.f/28 ? crown(x,u*28/12) : haunch(x,(u*28-12)/16);
}

// A single luminous loop around a recessed, ribbed black core. The two
// halves meet tangentially above and below the floating central bridge.
V3 orbit(float t) {
    if(t<=1) return bezier({-2.473f,0,.634f},{-2.473f,.435f,.634f},
        {-2.465f,.711f,.731f},{-2.427f,.837f,.695f},t);
    if(t<=2) return bezier({-2.427f,.837f,.695f},{-2.369f,.984f,.648f},
        {-2.368f,.91f,.447f},{-2.419f,.788f,.401f},t-1);
    return bezier({-2.419f,.788f,.401f},{-2.471f,.625f,.348f},
        {-2.477f,.427f,.473f},{-2.478f,0,.473f},t-2);
}

V3 throat(float t,float scale,float depth) {
    V3 p=orbit(t);
    float h=p.z-.544f;
    V3 normal=unit(V3{0,p.y*.16f,h*2.14f});
    return p+normal*scale+Forward*depth;
}

V3 exitRoof(float u) {
    V3 corner=side(-End,1);
    float h=section(u,{{0,.281f},{.207f,.261f},{.283f,.196f},{.46f,.284f},
        {.668f,.317f},{.813f,.285f},{1,.207f}});
    return {-2.43f+.118f*u*u*u*u,corner.y*u,h};
}

V3 stop(float u,float v,float depth) {
    float d=u-.5f;
    float z=.643f-.023f*d-.171f*d*d;
    float x=-2.439f+.059f*d+.041f*d*d;
    return {x+depth,.773f+.216f*d,z+(.011f+.019f*std::sin(Pi*u))*(v-.5f)};
}

V3 backup(float u,float v,float depth) {
    return {-2.42f+.013f*u+depth,.279f+.119f*u,.502f+.026f*u+.012f*v};
}

void rear(Geo g,Mat enamel) {
    for(int k=0;k<3;k++) {
        int n=k==1?16:28;
        auto edge=[&](float u){
            if(k==0)return cap(-End,u);
            if(k==1)return u<.875f?side(-End,.81f*u/.875f):lerp(side(-End,.81f),exitRoof(1),(u-.875f)*8);
            return exitRoof(1-u);
        };
        skin(g,k==2?Carbon:enamel,n,5,[&](float u,float v){
            V3 a=edge(u),b=throat(k+u,.026f,.013f);
            V3 p=lerp(a,b,v)-Forward*(.004f*std::sin(Pi*v));
            p.x+=.036f*std::sin(Pi*v)*smooth(.36f,.21f,p.y);
            return p;
        });
        auto ring=[&](float a,float b,float x,float y,Mat m) {
            skin(g,m,n,1,[&](float u,float v){return throat(k+u,lerp(a,b,v),lerp(x,y,v));});
        };
        ring(.026f,.019f,.013f,.003f,Graphite);
        ring(.019f,.014f,.003f,.001f,Gold);
        ring(.014f,.009f,.001f,.003f,Obsidian);
        ring(.009f,.003f,.003f,-.003f,Amber);
        ring(.003f,-.004f,-.003f,-.004f,Wick);
        ring(-.004f,-.009f,-.004f,.002f,Amber);
        ring(-.009f,-.016f,.002f,.008f,Bronze);
        ring(-.016f,-.019f,.008f,.032f,Graphite);
        ring(-.019f,-.048f,.032f,.161f,Obsidian);
        ring(-.048f,-.051f,.161f,.17f,Carbon);
        V3 middle{-2.239f,0,.546f};
        for(int j=0;j<n;j++)
            g.tri(middle,throat(k+float(j)/n,-.051f,.17f),
                  throat(k+float(j+1)/n,-.051f,.17f),Void);
    }
    // Fine vertical vanes catch light just inside the dark return.
    for(int i=0;i<31;i++) {
        float t=(i+.61f)/32;
        V3 a=throat(t,-.035f,.116f),b=throat(3-t,-.035f,.116f);
        g.beam(a,b,.009f,.012f,Graphite);
        if(i%4==0) g.beam(a,lerp(a,b,.27f),.011f,.014f,Bronze);
    }
    for(int i=0;i<3;i++) {
        float y=.028f+.038f*i;
        g.beam({-2.417f,y,.486f},{-2.406f,y+.087f,.61f},.016f,.057f,Graphite);
        g.beam({-2.449f,y,.486f},{-2.438f,y+.087f,.61f},.006f,.008f,i==0?Gold:Bronze);
    }
    auto socket=[&](auto lens,Mat m,int n,float width) {
        skin(g,m,n,1,[&](float u,float v){return lens(u,v,.002f);},true);
        auto surround=[&](float u,float v) {
            return lens(u,v,.013f)+Out*((2*u-1)*width*.54f)+Up*((2*v-1)*width);
        };
        for(float t:{0.f,1.f}) {
            skin(g,t==0?Bronze:Graphite,n,1,[&](float u,float v){
                return lerp(lens(u,t,.002f),surround(u,t),v);
            },t==1);
            skin(g,Graphite,1,1,[&](float u,float v){
                return lerp(lens(t,u,.002f),surround(t,u),v);
            },t==0);
            skin(g,Obsidian,n,1,[&](float u,float v){return surround(u,t)+Forward*(.078f*v);},t==1);
            skin(g,Obsidian,1,1,[&](float u,float v){return surround(t,u)+Forward*(.078f*v);},t==0);
        }
    };
    socket(stop,glass(0x581b1c),12,.012f);
    socket(backup,glass(0x687278),4,.006f);
    // Plate receiver and its two stand-offs sit clear of the lower light arc.
    g.box({-2.447f,.095f,.365f},{.028f,.19f,.158f},Obsidian);
    for(float z:{.293f,.437f})
        g.beam({-2.451f,.166f,z},{-2.344f,.208f,z+.01f},.024f,.022f,Graphite);
}

void tunnels(Geo g) {
    auto ramp=[](float u,float v) {
        V3 a=exitRoof(v);
        V3 b=side(-EndArch,1);
        return bezier(a,a+V3{.142f,0,-.031f},{-2.195f,b.y*v,.122f},
                      {b.x,b.y*v,.119f+.025f*v},u);
    };
    skin(g,Carbon,7,28,ramp,true);
    skin(g,Graphite,1,28,[&](float u,float v){return ramp(.066f*u,v)-Up*.002f;},true);
    skin(g,Bronze,1,28,[&](float u,float v){return ramp(.024f*u,v)-Up*.004f;},true);
    auto chine=[&](float u){return side(lerp(-End,-EndArch,u),1);};
    for(int i=0;i<14;i++) {
        float a=i/14.f,b=(i+1)/14.f;
        g.tri(ramp(a,1),ramp(b,1),chine(a),Carbon);
        if(i<13)g.tri(chine(a),ramp(b,1),chine(b),Carbon);
    }
    g.tri(chine(0),ramp(0,1),side(-End,.81f),Carbon);
    for(float t:{.134f,.266f,.307f,.563f,.821f,.988f}) {
        auto fin=[&](float u,float v,float shift) {
            V3 p=ramp(u,t);
            float s=t<.29f?-.032f:.051f;
            p.x+=v*(.048f-.017f*t)*(1-u);
            p.y+=s*(1-u)*v+shift;
            p.z=lerp(p.z+.006f,.086f+.026f*u+.012f*t,v);
            return p;
        };
        for(float shift:{-.009f,.009f}) {
            skin(g,Graphite,7,1,[&](float u,float v){return fin(u,v,shift);},shift<0);
        }
        skin(g,Seal,7,1,[&](float u,float v){return fin(u,1,.018f*v-.009f);},true);
        skin(g,t==.307f||t==.821f?Gold:Nickel,1,3,[&](float u,float v){
            return fin(0,v,.018f*u-.009f);
        });
    }
}

V3 bladeEdge(float u) {
    float y=(side(End,1).y-.084f)*u;
    return {2.478f-.125f*u*u*u,y,.129f+.026f*u*u};
}

V3 prow(float u,float v) {
    V3 a=cap(End,u),b=bladeEdge(u);
    float t=a.y/side(End,0).y;
    V3 p=lerp(a,b,v);
    p.x+=std::sin(Pi*v)*(.195f*smooth(.74f,1,t)-.137f*smooth(.03f,.56f,t));
    p.y-=.036f*std::sin(Pi*v)*smooth(.79f,1,t);
    p.z+=.031f*std::sin(Pi*v)*(1-t);
    return p;
}

V3 head(float u,float v,float depth) {
    float d=u-.5f;
    float y=.773f+.352f*d-.124f*d*d;
    float height=.026f+.098f*std::sin(Pi*u)+.027f*smooth(.61f,1,u);
    return {2.419f-.155f*d-.086f*d*d+.049f*smooth(.16f,.5f,d)-depth,y,
            .482f+.096f*d-.084f*d*d+height*(v-.5f)};
}

void nose(Geo g,Mat enamel) {
    auto fascia=[&](float a,float b,int n,Mat m) {
        skin(g,m,28,n,[&](float u,float v){return prow(u,lerp(a,b,v));},true);
    };
    fascia(0,.124f,3,enamel);
    fascia(.124f,.16f,1,Graphite);
    fascia(.16f,.9f,7,Void);
    fascia(.9f,1,2,Obsidian);
    // Rolled prow and the channels either side of the central splitter.
    skin(g,enamel,10,9,[&](float u,float v){
        float t=u*(.49f-.283f*v+.067f*std::sin(Pi*v));
        return prow(t,v)+Forward*(.002f*u+.034f*u*std::sin(Pi*v));
    },true);
    skin(g,Amber,14,1,[&](float u,float v){
        return prow(.436f+.364f*u,.199f+.033f*v-.051f*u)+Forward*.023f;
    },true);
    skin(g,Gold,1,14,[&](float u,float v){
        float t=.49f-.283f*v+.067f*std::sin(Pi*v);
        return prow(t-.009f*u,v)+Forward*(.004f+.034f*std::sin(Pi*v));
    });
    for(int k=0;k<3;k++) {
        skin(g,Graphite,14,1,[&](float u,float v){
            return prow(.423f+.488f*u,.541f+.102f*k+.043f*v-.113f*u)+
                Forward*(.012f+.026f*v);
        },true);
    }
    skin(g,Carbon,28,1,[&](float u,float v){return bladeEdge(u)-Up*(.027f*v);},true);
    skin(g,Bronze,28,1,[&](float u,float v){return bladeEdge(u)+Forward*.002f-Up*(.007f*v);},true);
    skin(g,Carbon,28,1,[&](float u,float v){
        V3 p=side(EndArch,1);
        return lerp(bladeEdge(u)-Up*.027f,{p.x,p.y*u,.119f+.025f*u},v);
    },true);
    auto cheek=[](float u,float v) {
        V3 p=lerp(prow(1,v),side(End,v),u);
        p.y+=.012f*std::sin(Pi*u)*std::sin(Pi*v);
        return p;
    };
    skin(g,enamel,5,11,[&](float u,float v){return cheek(u,(1+11*v)/12);},true);
    for(int i=0;i<5;i++)
        g.tri(side(End,0),cheek(i/5.f,1/12.f),cheek((i+1)/5.f,1/12.f),enamel);
    g.tri(bladeEdge(1),bladeEdge(1)-Up*.027f,side(End,1),Carbon);
    g.tri(bladeEdge(1)-Up*.027f,side(EndArch,1),side(End,1),Carbon);
    // Floating projector cassette. Narrow running blades turn up at the
    // leading corners and taper toward a dark air slot at the center.
    skin(g,Frit,18,2,[&](float u,float v){return head(u,v,.016f);});
    for(float t:{0.f,1.f}) {
        skin(g,Graphite,18,1,[&](float u,float v){return head(u,t,.016f+.126f*v);},t==0);
        skin(g,Graphite,1,1,[&](float u,float v){return head(t,v,.016f+.126f*u);},t==0);
        skin(g,t==1?lit(0xfff2d6,3.1f):Gold,18,1,[&](float u,float v){
            return head(u,.113f*v+t*.887f,.012f);
        });
    }
    for(int i=-1;i<=1;i++) {
        float u=.5f+.212f*i;
        V3 p=head(u,.5f,0);
        V3 axis=unit(V3{1,.44f-.136f*i*i,0});
        float r=i==0?.041f:.029f;
        g.cone(p-axis*.033f,p-axis*.008f,r*1.06f,r,Graphite,16,false);
        g.cone(p-axis*.008f,p-axis*.004f,r,r*.83f,Nickel,16,false);
        g.cone(p-axis*.004f,p-axis*.002f,r*.83f,r*.69f,Bronze,16,false);
        g.cone(p-axis*.002f,p,r*.69f,r*.51f,lit(0xffdfaa,1.26f),16,false);
        g.tube(p,p+axis*.003f,r*.51f,lit(0xfff7e9,4.8f),16);
    }
    for(int i=0;i<4;i++) {
        skin(g,Amber,1,2,[&](float u,float v){
            return head(.837f+.038f*i+.021f*u-.029f*v,.197f+.578f*v,.011f);
        });
    }
}
} // namespace

void meridian(Geo g,const Spec& s,Mesh* hood) {
    Mesh right,lid;
    Geo body{right};
    Mat enamel=lacquer(s.color);
    quarters(body,enamel);
    canopy(body,enamel);
    bonnet(body,{lid},enamel);
    airChannels(body,enamel);
    satellites(body,enamel);
    rear(body,enamel);
    tunnels(body);
    nose(body,enamel);
    mirrorBody(g,right);
    mirrorBody(hood?Geo{*hood}:g,lid);
}

void meridianLamps(Geo g,Mat brake,bool reversing) {
    for(float sign:{-1.f,1.f}) {
        auto glow=[&](auto lens,int n,Mat m) {
            for(int i=0;i<n;i++) {
                auto p=[&](int r,float v){
                    V3 q=lens((i+r)/float(n),sign<0?1-v:v,0);
                    q.y*=sign;
                    return q;
                };
                g.quad(p(0,0),p(0,1),p(1,1),p(1,0),m);
            }
        };
        glow(stop,12,brake);
        if(reversing)glow(backup,4,lit(0xfff6e8,6));
    }
}
} // namespace night

#include "NSMesh.h"

namespace night {
namespace {
constexpr int Compact=0, Van=1, Taxi=2, Sedan=3;
constexpr Mat Trim{0x161d24,.41f,.22f};
constexpr Mat Undertray=rubber(0x0a0d11);

// Half extents and longitudinal stations shared by all three silhouettes and the lamp pass.
struct TrafficProfile {
    float length,width,axle,radius;
    float belt,roof,back,front,roofBack,roofFront;
    float lampWidth,lampHeight,tailWidth,tailHeight,rake;
};

constexpr TrafficProfile profiles[]{
    {2.05f,.90f,1.30f,.315f, .91f,1.50f,-1.82f,1.16f,-1.32f,.39f, .34f,.067f,.30f,.078f,.087f},
    {2.40f,.95f,1.51f,.350f,1.02f,2.06f,-2.21f,1.77f,-2.14f,1.10f,.29f,.130f,.115f,.30f,0},
    {2.05f,.90f,1.32f,.325f, .94f,1.62f,-1.78f,1.28f,-1.48f,.65f, .25f,.120f,.20f,.165f,.012f},
    {2.05f,.90f,1.24f,.310f, .86f,1.41f,-1.48f, .99f, -.80f,.22f, .31f,.088f,.39f,.071f,.026f}
};

V3 opposite(V3 p) {return {p.x,-p.y,p.z};}

// Follow the outline up the tail, over the roof and down the nose.
void across(Geo g,V3 a,V3 b,Mat m) {
    g.quad(opposite(a),opposite(b),b,a,m);
}

void flank(Geo g,float side,V3 a,V3 b,V3 c,V3 d,Mat m) {
    if (side>0) g.quad(a,b,c,d,m);
    else g.quad(opposite(d),opposite(c),opposite(b),opposite(a),m);
}

void tire(Geo g,float side,float x,float y,float radius,bool near) {
    const int n=near ? 10 : 6;
    const float step=Tau/n;
    const float r=radius/std::cos(step*.5f);
    const V3 center{x,y,radius};
    const V3 depth{0,-.205f,0};
    auto point=[&](int i) {
        V2 v=dir(-Pi*.5f+step*(i%n+.5f));
        return V3{v.x*r,0,v.y*r};
    };
    auto cap=[&](V3 a,V3 b,V3 c,Mat m) {
        if (side>0) g.tri(a,b,c,m);
        else g.tri(opposite(c),opposite(b),opposite(a),m);
    };
    for (int i=0;i<n;++i) {
        V3 a=center+point(i), b=center+point(i+1);
        flank(g,side,a+depth,a,b,b+depth,rubber());
        if (i>0 && i<n-1) {
            V3 start=center+point(0);
            cap(start+depth,a+depth,b+depth,Undertray);
            if (!near) cap(start,b,a,rubber());
        }
        if (near) {
            V3 u=lerp(center,a,.63f), v=lerp(center,b,.63f);
            flank(g,side,a,u,v,b,rubber(0x212429));
            cap(center+V3{0,.014f,0},v,u,steel(i%2 ? 0xaeb7bc : 0x46505c));
        }
    }
}

void wheelOpening(Geo g,float side,float x,const TrafficProfile& p,Mat paint) {
    const float r=p.radius+.051f;
    auto arch=[&](int i,float extra,float y) {
        V2 v=dir(Pi*clamp(6.f-i,0,5)/5);
        float z=(i==0 || i==7) ? .18f : p.radius+v.y*(r+extra);
        return V3{x+v.x*(r+extra),y,z};
    };
    for (int i=0;i<7;++i) {
        V3 a=arch(i,0,p.width), b=arch(i+1,0,p.width);
        V3 c=arch(i,.034f,p.width-.022f), d=arch(i+1,.034f,p.width-.022f);
        if (i>0 && i<6)
            flank(g,side,c,{c.x,c.y,p.belt-.072f},{d.x,d.y,p.belt-.072f},d,paint);
        flank(g,side,a,c,d,b,paint);
        V3 inset{0,-.26f,0};
        flank(g,side,a,b,b+inset,a+inset,Undertray);
        if (i>0) {
            V3 origin=arch(0,0,p.width)+inset;
            if (side>0) g.tri(origin,a+inset,b+inset,Undertray);
            else g.tri(opposite(origin),opposite(b+inset),opposite(a+inset),Undertray);
        }
    }
}

void runningGear(Geo g,const TrafficProfile& p,int detail,Mat paint) {
    const float cut=p.length-.16f, y=p.width-.022f;
    const float top=p.belt-.072f;
    const float opening=p.radius+.085f;
    for (float side:{-1.f,1.f}) {
        auto skin=[&](float a,float b) {
            flank(g,side,{a,y,.18f},{a,y,top},{b,y,top},{b,y,.18f},paint);
        };
        if (!detail) {
            skin(-cut,-p.axle-opening);
            skin(-p.axle+opening,p.axle-opening);
            skin(p.axle+opening,cut);
            float end=p.axle-opening;
            flank(g,side,{-end,y+.004f,.18f},{-end,y+.004f,.245f},
                  {end,y+.004f,.245f},{end,y+.004f,.18f},Trim);
        } else skin(-cut,cut);
        for (float x:{-p.axle,p.axle}) {
            if (!detail) wheelOpening(g,side,x,p,paint);
            tire(g,side,x,p.width-(detail ? 0.f : .032f),p.radius,!detail);
        }
        flank(g,side,{-cut,y,top},{-cut,p.width-.09f,p.belt},
              {cut,p.width-.09f,p.belt},{cut,y,top},paint);
    }
    if (detail) {
        across(g,{cut,y,.18f},{-cut,y,.18f},Undertray);
        return;
    }
    float end=p.axle-opening;
    for (float sign:{-1.f,1.f}) {
        Geo cap=g.local(V3{},sign>0 ? 0 : Pi);
        across(cap,{cut,y,.18f},{p.axle+opening,y,.18f},Undertray);
        across(cap,{p.axle+opening,p.width-.26f,.18f},{end,p.width-.26f,.18f},Undertray);
        across(cap,{end,y,.18f},{end-.08f,y-.18f,.085f},Undertray);
        flank(g,sign,{-end,y,.18f},{end,y,.18f},{end-.08f,y-.18f,.085f},{-end+.08f,y-.18f,.085f},Undertray);
    }
    across(g,{end-.08f,y-.18f,.085f},{-end+.08f,y-.18f,.085f},Undertray);
}

void bumper(Geo g,const TrafficProfile& p,Mat paint,bool rear,bool near) {
    const float cut=p.length-.16f, y=p.width-.022f;
    const float z=p.belt-.072f;
    const V3 foot{p.length-.061f,p.width-.18f,.215f};
    const V3 chin{p.length,p.width-.124f,.34f};
    const V3 lip{p.length,chin.y,rear ? z : std::max(.77f,z-.105f)};
    const V3 crown{cut,p.width-.09f,p.belt};
    for (float side:{-1.f,1.f}) {
        V3 sill{cut,y,.18f}, shoulder{cut,y,z};
        flank(g,side,sill,shoulder,lip,chin,paint);
        if (side>0) {
            g.tri(sill,chin,foot,Trim);
            g.tri(shoulder,crown,lip,paint);
        } else {
            g.tri(opposite(sill),opposite(foot),opposite(chin),Trim);
            g.tri(opposite(shoulder),opposite(lip),opposite(crown),paint);
        }
    }
    across(g,crown,lip,paint);
    across(g,lip,chin,paint);
    across(g,chin,foot,Trim);
    if (!near) return;
    across(g,foot,{cut,y,.18f},Undertray);
    float x=p.length+.004f;
    across(g,{x,rear ? .31f : .54f,.542f},{x,rear ? .28f : .43f,.365f},Trim);
    if (rear) {
        across(g,{x+.003f,.218f,.51f},{x+.003f,.218f,.395f},Mat{0xd8d7c7,.36f});
        auto number=mixBits(paint.color)%100;
        const char plate[]{'P','S',' ',char('0'+number/10),char('0'+number%10)};
        g.text({x+.006f,0,.452f},{0,-1,0},Up,{plate,sizeof plate},.081f,Mat{0x182936});
    } else {
        float grille=p.width-.24f-p.lampWidth-.045f;
        across(g,{x,grille,.727f},{x,grille-.06f,.589f},Trim);
        across(g,{x+.003f,grille-.014f,.71f},{x+.003f,grille-.024f,.695f},steel(0xa9b1b7));
    }
}

void distantBody(Geo g,const TrafficProfile& p,Mat paint) {
    const float y=p.width-.09f;
    V3 back{-p.length,y,p.belt}, nose{p.length,y,p.belt};
    V3 a{-p.length,y-.07f,.20f}, b{p.length,y-.07f,.20f};
    across(g,a,back,paint);
    across(g,nose,b,paint);
    for (float side:{-1.f,1.f}) flank(g,side,a,back,nose,b,paint);
    for (float x:{-p.axle,p.axle}) {
        V3 foot{x-p.radius*.72f,y,0}, toe{x+p.radius*.72f,y,0};
        V3 rear{x-p.radius,y+.025f,p.radius}, front{x+p.radius,y+.025f,p.radius};
        across(g,foot,rear,Undertray);
        across(g,front,toe,Undertray);
        for (float side:{-1.f,1.f}) flank(g,side,foot,rear,front,toe,Undertray);
    }
}

void iceLivery(Geo g,float side,V3 center,V3 up) {
    const V3 read{side,0,0}, normal=cross(up,read);
    auto point=[&](float x,float z) {return center+read*x+up*z;};
    g.quad(point(-1.16f,.225f),point(1.16f,.225f),point(1.16f,-.225f),point(-1.16f,-.225f),Trim);
    center+=normal*.004f;
    g.quad(point(-1.135f,.145f),point(-.92f,.145f),point(-.845f,.07f),point(-1.135f,.07f),0xf0f5ed);
    g.quad(point(-1.135f,.07f),point(-.845f,.07f),point(-.845f,-.145f),point(-1.135f,-.145f),0xf0f5ed);
    g.text(point(.176f,0),read,up,"Rimehook Ice",.255f,Mat{0xf0f5ed,.45f});
}

void taxiLamp(Geo g,float roof,int detail) {
    V3 base{.10f,.335f,roof-.005f}, peak{.066f,.28f,roof+.164f};
    for (float end:{-1.f,1.f}) {
        Geo face=g.local(V3{},end>0 ? 0 : Pi);
        across(face,peak,base,lit(0xffcb62,1.7f));
        if (detail==0)
            face.text({.088f,0,roof+.076f},{0,-1,0},unit(peak-V3{base.x,peak.y,base.z}),
                      "TAXI",.137f,Mat{0x1a1c20});
    }
    V3 a{-base.x,base.y,base.z}, b{-peak.x,peak.y,peak.z};
    across(g,b,peak,Trim);
    if (detail<2) {
        for (float side:{-1.f,1.f}) flank(g,side,a,b,peak,base,Trim);
    }
}

void mirror(Geo g,V3 mount) {
    const V3 a{-.053f,.122f,-.051f}, b{-.053f,.122f,.061f}, c{.081f,.122f,.012f};
    Geo housing=g.local(mount,mount.y>0 ? -.27f : .27f);
    across(housing,a,b,glass(0x526879));
    across(housing,b,c,Trim);
    across(housing,c,a,Trim);
    housing.tri(a,b,c,Trim);
    housing.tri(opposite(c),opposite(b),opposite(a),Trim);
}

void greenhouse(Geo g,const TrafficProfile& p,int style,int detail,Mat paint) {
    const bool van=style==Van;
    const float deck=detail>=2 ? p.length : p.length-.16f;
    V3 a{p.back,p.width-.09f,p.belt}, b{p.front,a.y,p.belt};
    V3 c{p.roofBack,p.width-(van ? .145f : .235f),p.roof-.05f}, d{p.roofFront,c.y,c.z};
    V3 e{c.x+.066f,c.y-.063f,p.roof}, f{d.x-.066f,e.y,e.z};
    if (detail>=2) {
        e=c;
        f=d;
    }
    across(g,{-deck,a.y,a.z},a,paint);
    across(g,b,{deck,b.y,b.z},paint);
    auto screen=[&](V3 start,V3 end,Mat pane,float direction) {
        if (detail>=2) {
            across(g,start,end,pane);
            return;
        }
        across(g,start,end,paint);
        V3 inset{direction*.004f,-.057f,0};
        across(g,lerp(start,end,.05f)+inset,lerp(start,end,.95f)+inset,pane);
    };
    if (van) across(g,a,c,paint);
    else screen(a,c,glass(0x172936),-1);
    screen(d,b,glass(0x294150),1);
    across(g,e,f,style==Compact ? lacquer(0x202933) : paint);
    if (detail<2) {
        across(g,c,e,paint);
        across(g,f,d,paint);
    }
    if (van && !detail) {
        across(g,{a.x-.004f,.012f,a.z},{c.x-.004f,.012f,c.z},Trim);
        for (float z:{1.17f,1.82f}) {
            float x=lerp(a.x,c.x,(z-a.z)/(c.z-a.z))-.007f;
            for (float side:{-1.f,1.f})
                across(g.local({0,side*.676f,0}),{x,.069f,z},{x,.069f,z+.052f},steel());
        }
    }
    for (float side:{-1.f,1.f}) {
        flank(g,side,a,c,d,b,detail && !van ? glass() : paint);
        if (detail<2) flank(g,side,c,e,f,d,paint);
        if (detail && !van) continue;
        auto window=[&](float x,float t) {
            return V3{x,lerp(a.y,c.y,t)+.004f,lerp(a.z,c.z,t)};
        };
        float rear=van ? .35f : a.x+(style==Compact ? .39f : .21f);
        float upper=van ? .38f : c.x+.13f;
        V3 bottom=window(rear,style==Compact ? .19f : .072f);
        V3 top=window(upper,.91f);
        V3 leading=window(b.x-.16f,.061f);
        V3 corner=window(d.x-.015f,.91f);
        flank(g,side,bottom,top,corner,leading,glass());
        if (detail) continue;
        if (van) {
            V3 mid=window(-.91f,.54f);
            mid.y*=side;
            iceLivery(g,side,mid,unit(V3{0,side*(c.y-a.y),c.z-a.z}));
        } else {
            V3 post=lerp(bottom,leading,.54f), header=lerp(top,corner,.55f);
            post.y+=.004f;
            header.y+=.004f;
            const V3 gap{.049f,0,0};
            flank(g,side,post-gap,header-gap,header+gap,post+gap,Trim);
        }
        V3 mount=leading+V3{-.075f,.055f,.046f};
        mount.y*=side;
        mirror(g,mount);
    }
    if (style==Taxi) taxiLamp(g,e.z,detail);
    if (style==Compact && !detail) {
        V3 tip{c.x-.143f,c.y,c.z+.015f}, bottom=tip-Up*.041f;
        across(g,tip,e,Trim);
        across(g,bottom,tip,Trim);
        across(g,c,bottom,Trim);
        for (float side:{-1.f,1.f}) flank(g,side,bottom,tip,e,c,Trim);
    }
}

void doorTrim(Geo g,const TrafficProfile& p,int style) {
    const float y=p.width-.017f, z=p.belt-.165f;
    const float split=style==Van ? .335f : -.135f;
    for (float side:{-1.f,1.f}) {
        flank(g,side,{split-.014f,y,.25f},{split,y,z+.09f},
              {split+.012f,y,z+.09f},{split-.002f,y,.25f},Trim);
        for (float x:{split+.078f,-.82f}) {
            if (style==Van && x<0) continue;
            flank(g,side,{x,y,z},{x+.022f,y,z+.034f},{x+.18f,y,z+.034f},{x+.16f,y,z},steel());
        }
        if (style==Taxi) {
            const float h=.105f;
            for (int i=0;i<10;++i) {
                float x=i*h-.525f, base=.48f+(i%2)*h;
                flank(g,side,{x,y+.003f,base},{x,y+.003f,base+h},
                      {x+h,y+.003f,base+h},{x+h,y+.003f,base},Trim);
            }
        }
    }
}

void fascia(Geo g,const TrafficProfile& p,int style) {
    const float x=p.length+.008f;
    Geo tail=g.local(V3{},Pi);
    if (style==Compact) {
        across(tail,{x,.267f,.692f},{x,.267f,.648f},Trim);
        for (float side:{-1.f,1.f}) {
            Geo vent=g.local({0,side*.645f,0});
            across(vent,{x,.067f,.542f},{x,.102f,.371f},Trim);
            Geo reflector=tail.local({0,side*.607f,0});
            across(reflector,{x,.104f,.406f},{x,.097f,.373f},Mat{0x8f1922,.19f});
        }
    } else if (style==Sedan) {
        across(tail,{x,.246f,.681f},{x,.246f,.661f},steel(0xb3bbc0));
        for (float h:{.624f,.662f}) across(g,{x,.203f,h},{x,.198f,h-.012f},steel());
        for (float side:{-1.f,1.f}) {
            Geo exhaust=tail.local({0,side*.537f,0});
            across(exhaust,{x-.011f,.108f,.318f},{x-.046f,.097f,.247f},steel(0xa9b4be));
            across(exhaust,{x-.014f,.089f,.306f},{x-.038f,.080f,.257f},Undertray);
        }
    } else if (style==Van) {
        V3 lip{x,.012f,p.belt-.072f}, crown{p.length-.16f,.012f,p.belt+.004f};
        across(tail,{-p.back+.004f,.012f,crown.z},crown,Trim);
        across(tail,crown,lip,Trim);
        across(tail,lip,{x,.012f,.55f},Trim);
        across(tail.local({0,.109f,0}),{x,.075f,.769f},{x,.075f,.721f},Trim);
    }
}

void optics(Geo g,const TrafficProfile& p,bool rear,const TrafficCar* car,bool flash) {
    float width=rear ? p.tailWidth : p.lampWidth;
    float half=.5f*(rear ? p.tailHeight : p.lampHeight);
    float edge=p.width-.24f;
    float z=rear ? .677f : .624f;
    float x=p.length+(car ? .011f : .006f);
    Mat on=rear ? lit(0xff231b,car && car->braking ? 6.f : 1.5f) : lit(0xfff2db,5.f);
    for (float side:{-1.f,1.f}) {
        auto strip=[&](float start,float end,float height,Mat m) {
            V3 a{x,start,z-height}, b{x,end,z-height+p.rake};
            if (side>0) g.quad(a,b,b+2*height*Up,a+2*height*Up,m);
            else g.quad(opposite(b),opposite(a),opposite(a)+2*height*Up,opposite(b)+2*height*Up,m);
        };
        if (!car) {
            strip(edge-width-.031f,edge+.097f,half+.026f,rear ? Mat{0x451622} : Trim);
            continue;
        }
        strip(edge-width,edge,half,on);
        if (flash && side*car->indicator*(rear ? -1 : 1)>0) {
            float h=std::min(half,.06f);
            float top=z+p.rake+h, bottom=top-2*h;
            across(g.local({0,side*(edge+.052f),0}),{x,.035f,top},{x,.035f,bottom},lit(0xff9219,5));
        }
    }
}
} // namespace

void trafficShell(Geo g,int style,RGB color,int detail) {
    style=std::clamp(style,Compact,Sedan);
    const auto& p=profiles[style];
    const Mat paint=lacquer(color);
    if (detail>=2) distantBody(g,p,paint);
    else {
        runningGear(g,p,detail,paint);
        bumper(g,p,paint,false,!detail);
        bumper(g.local(V3{},Pi),p,paint,true,!detail);
        optics(g,p,false,nullptr,false);
        optics(g.local(V3{},Pi),p,true,nullptr,false);
    }
    greenhouse(g,p,style,detail,paint);
    if (!detail) {
        doorTrim(g,p,style);
        fascia(g,p,style);
    }
}

void trafficLights(Geo g,const TrafficCar& car,double time) {
    const auto& p=profiles[std::clamp(car.style,Compact,Sedan)];
    const bool flash=std::fmod(time,2./3.)<1./3.;
    optics(g,p,false,&car,flash);
    optics(g.local(V3{},Pi),p,true,&car,flash);
    if (car.braking) {
        V3 base{p.back,.177f,p.belt}, top{p.roofBack,.177f,p.roof-.05f};
        V3 center=lerp(base,top,.86f)-V3{.012f,0,0};
        V3 half=unit(top-base)*.025f;
        across(g,center-half,center+half,lit(0xff251e,6));
    }
}
} // namespace night

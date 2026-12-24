#include "NSMesh.h"

namespace night {
namespace {

constexpr V3 forwardAxis{1,0,0}, rightAxis{0,1,0};
constexpr Mat hide{0x272a31,.55f}, suede{0x16191f,.84f}, screen{0x080f16,.23f};
constexpr Mat satin=steel(0x838993,.41f), gunmetal=steel(0x353b46,.38f);
constexpr Mat dialInk=lit(0xe8f0ed,1.65f), dialRed=lit(0xff5238,2.1f);

RGB cabinTrim(const Spec& s) {
    switch (s.model) {
    case Model::Alba: return 0xb99c76;
    case Model::Vesper: return 0x31a8a0;
    case Model::Halcyon: return 0xbd8256;
    default: return s.color;
    }
}

// The section axis runs from a to b. Its local X points toward the front of the pad.
Geo along(Geo g,V3 a,V3 b,V3 front=forwardAxis) {
    V3 z=unit(b-a), y=unit(cross(z,front));
    return g.local(Frame{a,cross(y,z),y,z});
}

// Ring points progress counterclockwise around local Z. Share the seam and
// derive normals across sections so the rounded shoulders catch moving light.
template<class Point>
void ringSurface(Geo g,int sides,int rows,Point point,Mat m,bool caps=true) {
    auto base=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for (int j=0;j<rows;++j) {
        for (int i=0;i<sides;++i) {
            int next=(i+1)%sides;
            V3 around=point(next,j)-point((i+sides-1)%sides,j);
            int above=j==rows-1 ? (caps?j:1) : j+1;
            int below=j==0 ? (caps?0:rows-2) : j-1;
            V3 rise=point(i,above)-point(i,below);
            g.vertex(point(i,j),cross(around,rise),{float(i)/sides,float(j)/(rows-1)},m);
            if (j==0) continue;
            auto a=base+(j-1)*sides+i, b=base+(j-1)*sides+next;
            g.face(a,b,b+sides);
            g.face(a,b+sides,a+sides);
        }
    }
    if (!caps) return;
    for (int j : {0,rows-1}) {
        auto start=static_cast<std::uint32_t>(g.mesh.vertices.size());
        for (int i=0;i<sides;++i) {
            V3 p=point(i,j);
            g.vertex(p,j==0 ? -Up : Up,p.xy(),m);
        }
        for (int i=1;i<sides-1;++i)
            g.face(start,start+i+(j==0),start+i+(j!=0));
    }
}

// Rows hold height, fore/aft displacement, depth radius and width radius.
void padded(Geo g,Mat m,std::initializer_list<std::array<float,4>> rows,
            int sides=12,float square=.24f) {
    auto point=[&](int i,int j) {
        auto [z,x,depth,width]=rows.begin()[j];
        V2 d=dir(Tau*i/sides);
        return V3{x+depth*d.x*(1+square*d.y*d.y),width*d.y*(1+square*d.x*d.x),z};
    };
    ringSurface(g,sides,int(rows.size()),point,m);
}

// Face is at the supplied point, oriented toward the driver's eye (-X).
void bezel(Geo g,V3 p,float w,float h,float depth,Mat m,float bevel=.004f) {
    const float a=h*.5f,b=w*.5f;
    padded(g.local(Frame{p,Up,rightAxis,-forwardAxis}),m,
        {{-depth,0,a,b},{-bevel,0,a,b},{0,0,a-bevel,b-bevel}},16,.46f);
}

void ink(Geo g,V3 p,float w,float h,Mat m) {
    V3 y=rightAxis*(.5f*w), z=Up*(.5f*h);
    g.quad(p-y-z,p-y+z,p+y+z,p+y-z,m);
}

void legend(Geo g,V3 p,std::string_view label,float height,Mat m=dialInk) {
    g.text(p,rightAxis,Up,label,height,m);
}

void tachometer(Geo g,const Spec& s,float radius) {
    g.tube({.026f,0,0},{.003f,0,0},radius+.005f,gunmetal,40);
    g.tube({.003f,0,0},{0,0,0},radius,screen,40);
    g.torus({.001f,0,0},forwardAxis,radius,.002f,satin,40,6);
    const int thousands=int(std::ceil(s.redline*.001f));
    auto radial=[](float t) {
        V2 d=dir(radians(220-260*t));
        return V3{0,d.x,d.y};
    };
    for (int i=0;i<=thousands*5;++i) {
        const bool major=i%5==0;
        V3 n=radial(float(i)/(thousands*5));
        V3 tangent=cross(forwardAxis,n)*(radius*(major?.017f:.008f));
        V3 a=n*(radius*.93f)-forwardAxis*.001f;
        V3 b=a-n*(radius*(major?.128f:.066f));
        Mat m=i*200>=s.redline-600 ? dialRed : dialInk;
        g.quad(a-tangent,b-tangent,b+tangent,a+tangent,m);
        if (major && (!s.bike || i%10==0))
            legend(g,n*(radius*.65f)-forwardAxis*.0015f,std::to_string(i/5),radius*.146f,m);
    }
    legend(g,{-.001f,0,-radius*.415f},"x1000",radius*.12f);
    V3 needle=radial(s.idle/(1000*thousands))*radius;
    g.beam(needle*(-.19f)-forwardAxis*.003f,needle*.88f-forwardAxis*.003f,.0026f,.0026f,dialRed);
    g.tube({-.002f,0,0},{-.006f,0,0},radius*.105f,satin,12);
}

void carCluster(Geo g,const Spec& s) {
    const Mat accent=lit(cabinTrim(s),1.85f);
    const bool gt=s.model==Model::Alba;
    const bool interceptor=s.model==Model::Halcyon;
    const float width=gt?.52f:.395f, height=gt?.099f:.153f;
    // Sloping shroud and a separate bright lip recess the dials under the brow.
    bezel(g,{},width,height,.126f,hide,.009f);
    bezel(g,{-.003f,0,0},width-.023f,height-.018f,.011f,gunmetal);
    bezel(g,{-.005f,0,0},width-.032f,height-.026f,.007f,screen,.002f);
    if (!gt) {
        float end=width*.42f;
        for (float side : {-1.f,1.f}) {
            V3 top{-.034f,side*end,height*.46f};
            g.beam(top,{-.014f,side*width*.486f,.009f},.03f,.01f,hide);
            g.beam(top,{-.034f,0,height*.48f},.043f,.009f,hide);
        }
    }
    if (s.model==Model::Kestrel) {
        tachometer(g.local({-.016f,0,0}),s,.063f);
        for (float side : {-1.f,1.f}) {
            legend(g,{-.007f,side*.112f,-.018f},side<0?"OIL":"FUEL",.011f);
            for (int i=0;i<9;++i)
                ink(g,{-.007f,side*(.083f+.007f*i),.003f},.004f,.009f+i*.0013f,i==8?dialRed:dialInk);
        }
    } else if (gt) {
        for (int i=-26;i<=26;++i)
            ink(g,{-.007f,i*.0072f,.009f},i==0?.003f:.0016f,i%5?.009f:.018f,
                i<0?lit(0x75ccbd,1.45f):i>0?accent:dialInk);
        legend(g,{-.007f,-.121f,-.012f},"- REGEN",.011f);
        legend(g,{-.007f,.121f,-.012f},"POWER +",.011f);
        legend(g,{-.007f,0,-.012f},"0",.012f);
    } else if (interceptor) {
        for (float side : {-1.f,1.f}) {
            for (int row=0;row<7;++row)
                ink(g,{-.007f,side*(.115f+.003f*row),-.013f+row*.008f},.032f-row*.002f,.004f,
                    row==0?accent:Mat(0x625450,.4f,0,.48f));
            legend(g,{-.007f,side*.114f,-.032f},side<0?"L NM":"R NM",.01f);
        }
        legend(g,{-.007f,0,-.024f},"KM/H",.011f);
    } else {
        for (int i=0;i<=38;++i) {
            float y=(i-19)*.0075f;
            ink(g,{-.007f,y,.023f-.82f*y*y},.0055f,i%4?.013f:.021f,
                i>=35?dialRed:i>=30?lit(0xffb054,1.55f):accent);
            if (i%4==0)
                legend(g,{-.007f,y,-.82f*y*y},std::to_string(i/4),.011f);
        }
        legend(g,{-.007f,0,-.032f},"RPM x1000",.009f);
    }
}


void steering(Geo g,const Spec& s) {
    const bool squared=s.model==Model::Vesper || s.model==Model::Halcyon;
    const float halfWidth=squared?.163f:.169f, halfHeight=squared?.133f:.169f;
    const Mat accent{cabinTrim(s),.43f,.15f};
    auto rim=[&](float angle,float offset) {
        V2 p=dir(angle);
        float k=squared?.46f:0.f;
        return V3{0,(halfWidth+offset)*p.x*(1+k*p.y*p.y),
                    (halfHeight+offset)*p.y*(1+k*p.x*p.x)};
    };
    auto grip=[&](int i,int j) {
        V2 d=dir(i*Tau/10);
        return rim((j%56)*Tau/56,.0175f*d.x)-forwardAxis*(.019f*d.y);
    };
    ringSurface(g,10,57,grip,squared?suede:hide,false);
    if (s.model==Model::Kestrel) {
        for (int i=0;i<96;++i)
            g.beam(rim(i*Tau/96,-.012f)-forwardAxis*.0145f,
                   rim((i+.61f)*Tau/96,-.009f)-forwardAxis*.017f,.0017f,.0017f,accent);
    }
    if (!s.electric)
        g.tube({0,-.007f,halfHeight},{0,.007f,halfHeight},.0198f,accent,14);
    const float drop=squared?.024f:.008f;
    g.cone({.024f,0,-drop},{.281f,0,-drop},.043f,.073f,suede,20);
    for (float side : {-1.f,1.f}) {
        g.beam({.009f,0,-.011f},{0,side*halfWidth,.008f},.022f,.042f,gunmetal);
        g.beam({-.003f,.042f*side,-.031f},{-.011f,.15f*side,-.013f},.006f,.005f,satin);
        bezel(g,{-.015f,.107f*side,.003f},.065f,.042f,.02f,hide);
        for (int i=-1;i<=1;++i) {
            V3 p{-.018f,side*(.107f+i*.017f),.003f};
            bezel(g,p,.015f,.024f,.006f,suede,.001f);
            ink(g,p-forwardAxis*.001f,.006f,.0013f,dialInk);
            if (i==1) ink(g,p-forwardAxis*.001f,.0013f,.006f,dialInk);
        }
        if (!s.electric) {
            g.beam({.06f,0,0},{.056f,side*.107f,.022f},.012f,.016f,gunmetal);
            Geo paddle=g.local({.052f,side*.115f,.024f},0,0,side*.18f);
            bezel(paddle,{},.033f,.126f,.01f,satin,.003f);
            legend(paddle,{-.001f,0,.042f},side>0?"+":"-",.021f,screen);
        }
        if (squared)
            g.beam({0,.026f*side,-.038f},{0,.071f*side,-.129f},.018f,.018f,gunmetal);
    }
    if (!squared)
        g.beam({0,0,-.02f},{0,0,-halfHeight},.034f,.019f,satin);
    bezel(g,{-.023f,0,-drop},.153f,.107f,.058f,gunmetal,.009f);
    bezel(g,{-.031f,0,-drop},.137f,.093f,.021f,hide,.008f);
    legend(g,{-.032f,0,-drop},s.name,.014f,satin);
}

void bucketSeat(Geo g,const Spec& s,bool rear) {
    const bool touring=s.model==Model::Alba;
    Mat facing=touring?Mat{0x907561,.69f}:Mat{0x383a40,.78f};
    Mat shell=touring?Mat{0x483d37,.6f}:gunmetal;
    const float breadth=rear?.216f:.25f;
    for (float side : {-1.f,1.f}) {
        float base=touring?(rear?-.15f:-.18f):-.096f;
        g.box({0,side*.126f,(base-.048f)*.5f},{.388f,.036f,-base-.048f},gunmetal);
    }
    padded(g,shell,{{-.073f,0,.196f,breadth-.02f},{-.02f,0,.248f,breadth},
                    {.038f,.025f,.217f,breadth-.012f}},12,.42f);
    padded(g,facing,{{.008f,0,.222f,.179f},{.059f,.018f,.22f,.167f},
                     {.072f,.025f,.19f,.153f}},12,.43f);
    Geo back=g.local({-.16f,0,.012f},0,touring?.172f:.256f);
    padded(back,shell,{{0,0,.048f,breadth*.9f},{.21f,-.012f,.052f,breadth*.89f},
                      {.401f,0,.046f,breadth},{.462f,0,.04f,breadth*.85f},
                      {.503f,0,.029f,.118f}},12,.36f);
    padded(back.local({.046f,0,0}),facing,
          {{.035f,0,.026f,.126f},{.171f,0,.044f,.16f},{.33f,0,.037f,.151f},
           {.424f,-.009f,.029f,.167f},{.46f,-.01f,.019f,.132f}},12,.4f);
    for (float side : {-1.f,1.f}) {
        if (!rear) {
            Geo bolster=back.local({.046f,.191f*side,0});
            padded(bolster,hide,{{.044f,0,.048f,.043f},{.144f,.024f,.082f,.052f},
                {.29f,.012f,.067f,.043f},{.386f,0,.058f,.058f},{.448f,-.029f,.038f,.036f}});
            g.ellipsoid({.021f,.197f*side,.056f},{.218f,.054f,.067f},hide,12,6);
            for (int j=0;j<3;++j) {
                constexpr V3 seam[]={{.09f,0,.105f},{.108f,0,.144f},{.081f,0,.29f},{.058f,0,.386f}};
                bolster.tube(seam[j],seam[j+1],.0022f,cabinTrim(s),6,false);
            }
        }
        back.tube({0,.067f*side,.467f},{0,.067f*side,.558f},.008f,satin,8);
    }
    padded(back.local({.02f,0,0}),touring?facing:hide,
          {{.518f,0,.044f,.094f},{.535f,0,.064f,.13f},{.643f,.006f,.056f,.119f},
           {.672f,.005f,.046f,.106f},{.683f,0,.031f,.087f}},16,.4f);
    if (!rear) legend(back.local({.081f,0,.596f},Pi),{},s.name,.019f,Mat(cabinTrim(s)));
}

void doorTrim(Geo g,const Spec& s) {
    // The door's local +Y runs along the sill, -X faces into the cabin.
    bezel(g,{},1.2f,.414f,.086f,hide,.024f);
    bezel(g,{-.006f,.014f,.039f},1.052f,.218f,.024f,suede,.009f);
    g.beam({-.011f,-.52f,.15f},{-.011f,.51f,.125f},.006f,.006f,steel(cabinTrim(s)));
    g.beam({-.046f,-.25f,-.03f},{-.046f,.274f,-.053f},.096f,.044f,hide);
    g.beam({-.031f,-.34f,.098f},{-.08f,-.174f,-.022f},.027f,.038f,gunmetal);
    g.beam({-.052f,-.331f,.102f},{-.094f,-.176f,-.012f},.006f,.008f,satin);
    bezel(g,{-.015f,-.212f,.096f},.151f,.047f,.015f,screen);
    g.beam({-.025f,-.269f,.089f},{-.032f,-.165f,.101f},.012f,.015f,satin);
    for (int i=0;i<2;++i)
        g.box({-.064f,-.12f+i*.041f,-.006f},{.026f,.03f,.014f},gunmetal);
}

void console(Geo g,const Spec& s) {
    padded(g,gunmetal,{{s.model==Model::Alba?-.878f:-.746f,0,.504f,.122f},{-.545f,-.04f,.475f,.114f},
           {-.471f,.008f,.413f,.092f},{-.452f,.017f,.375f,.084f}},16,.44f);
    Geo stack=g.local({.363f,0,-.373f},0,-.41f);
    bezel(stack,{},.213f,.245f,.177f,hide,.012f);
    bezel(stack,{-.006f,0,.041f},.184f,.118f,.012f,screen);
    for (int i=-2;i<=2;++i)
        stack.box({-.01f,0,.042f+i*.016f},{.013f,.159f,.004f},gunmetal);
    stack.box({-.019f,0,.042f},{.012f,.036f,.009f},satin);
    for (int i=-1;i<=1;++i) {
        V3 p{-.022f,i*.055f,-.064f};
        stack.tube(p+forwardAxis*.024f,p,.021f,satin,16);
        stack.tube(p,p-forwardAxis*.004f,.018f,suede,16);
        ink(stack,p+V3{-.005f,0,.013f},.002f,.007f,dialInk);
    }
    g.tube({.102f,0,-.47f},{.102f,0,-.423f},.044f,satin,20);
    g.tube({.102f,0,-.423f},{.102f,0,-.421f},.04f,screen,20);
    g.text({.102f,0,-.42f},rightAxis,forwardAxis,"DRIVE",.014f,dialInk);
    for (float side : {-1.f,1.f})
        g.beam({-.202f,.076f*side,-.457f},{.264f,.076f*side,-.457f},.005f,.008f,steel(cabinTrim(s)));
}

void carInterior(Geo g,const Spec& s) {
    Geo deck=g.local({s.eye.x,0,s.eye.z});
    const bool gt=s.model==Model::Alba;
    const bool squared=s.model==Model::Vesper || s.model==Model::Halcyon;
    const float sideWidth=gt?.733f:squared?.614f:.698f;
    const float floorZ=gt?-.878f:-.746f;
    deck.box({gt?-.049f:.145f,0,floorZ},{gt?1.974f:1.21f,2*sideWidth,.044f},suede);
    for (float side : {-1.f,1.f}) {
        bucketSeat(deck.local({.046f,side*(-s.eye.y),gt?-.68f:-.632f}),s,false);
        if (gt) bucketSeat(deck.local({-.729f,side*.352f,-.71f}),s,true);
        doorTrim(deck.local({.094f,side*sideWidth,gt?-.483f:squared?-.471f:-.441f},side*Pi*.5f),s);
    }
    // Pull the dash skin forward below the binnacle to clear the bottom
    // edge of the inclined display, then wrap the ends back to the doors.
    padded(deck.local({.831f,0,0}),hide,
          {{floorZ,0,.119f,sideWidth*.97f},{-.531f,0,.118f,sideWidth},
           {-.434f,-.021f,.152f,sideWidth},{-.337f,0,.125f,sideWidth},
           {-.278f,.02f,.13f,sideWidth*.94f},{-.249f,.012f,.084f,sideWidth*.84f}},20,.47f);
    for (float side : {-1.f,1.f}) {
        deck.beam({.69f,0,-.352f},{.706f,side*sideWidth*.72f,-.361f},.012f,.007f,steel(cabinTrim(s)));
        deck.beam({.706f,side*sideWidth*.72f,-.361f},{.749f,side*sideWidth*.923f,-.34f},.012f,.007f,steel(cabinTrim(s)));
    }
    Geo vent=deck.local({.703f,-s.eye.y,-.307f},.064f,-.285f);
    bezel(vent,{},.301f,.054f,.072f,suede,.005f);
    for (int i=-1;i<=1;++i)
        vent.box({-.002f,0,i*.011f},{.007f,.259f,.002f},gunmetal);
    vent.box({-.008f,0,0},{.009f,.033f,.008f},satin);
    console(deck.local({.227f,0,0}),s);
    carCluster(g.local(s.eye+V3{.683f,0,-.256f},0,-.342f),s);
    steering(g.local(s.eye+V3{.472f,0,squared?-.258f:-.29f},0,-.32f),s);
}


// Both the control hardware and the rider use this swept grip frame.
Frame handHold(const Spec& s,float side) {
    return s.electric ? pose({.46f,.313f*side,1.021f},side*.38f,0,side*.06f)
                      : pose({.443f,.278f*side,1.047f},side*.22f,0,side*.13f);
}

void switchgear(Geo g,const Spec& s,float side) {
    V3 out=rightAxis*side;
    g.tube(out*(-.115f),out*.077f,.012f,satin,12);
    g.tube(out*(-.062f),out*.064f,.017f,rubber(),16);
    // Biased ribs on the throttle sleeve leave narrow channels between fingers.
    for (int i=0;i<15;++i) {
        float a=Tau*i/15;
        g.beam({dir(a).x*.017f,-.057f,dir(a).y*.017f},
               {dir(a+.29f).x*.017f,.057f,dir(a+.29f).y*.017f},.002f,.002f,hide);
    }
    g.tube(out*.064f,out*.076f,.018f,gunmetal,12);
    g.tube(out*.076f,out*.078f,.012f,satin,12);
    g.tube(out*(-.068f),out*(-.062f),.024f,gunmetal,16);
    g.tube(out*(-.104f),out*(-.068f),.029f,hide,12);
    Geo pod=g.local(out*(-.086f),0,-.55f);
    bezel(pod,{-.032f,0,.003f},.029f,.023f,.013f,side>0?Mat(0xb53629):gunmetal,.003f);
    ink(pod,{-.033f,0,.007f},.014f,.002f,dialInk);
    g.box({-.009f,-side*.084f,-.028f},{.023f,.021f,.012f},gunmetal);
    V3 pivot{.056f,-.102f*side,.003f}, bend{.074f,-.051f*side,0};
    V3 tip{.068f,side*(s.electric?.026f:.059f),-.013f};
    g.beam(-.11f*out,pivot,.019f,.025f,gunmetal);
    g.tube(pivot-.015f*Up,pivot+.014f*Up,.013f,satin,12);
    g.tube(pivot+.014f*Up,pivot+.017f*Up,.008f,gunmetal,6);
    g.beam(pivot,bend,.017f,.01f,satin);
    g.cone(bend,tip,.009f,.005f,satin,8);
    g.ellipsoid(tip,{.009f,.009f,.009f},satin,8,4);
    if (side>0 && !s.electric) {
        V3 tank{.052f,-.143f,.022f};
        g.beam(pivot,tank,.012f,.009f,gunmetal);
        g.tube(tank,tank+.043f*Up,.022f,Mat(0xb89155,.29f),16);
        g.tube(tank+.04f*Up,tank+.051f*Up,.025f,suede,16);
        g.tube(tank-.005f*Up,tank+.006f*Up,.024f,gunmetal,16);
        for (float z : {.016f,.032f})
            g.beam(tank+V3{-.022f,-.008f,z},tank+V3{-.022f,.008f,z},.002f,.002f,suede);
    }
}

void bikeCluster(Geo g,const Spec& s) {
    if (s.electric) {
        bezel(g,{},.234f,.105f,.067f,steel(s.color),.009f);
        bezel(g,{-.002f,0,0},.215f,.087f,.014f,gunmetal);
        bezel(g,{-.004f,0,0},.204f,.079f,.009f,screen,.002f);
        for (int i=-16;i<=16;++i) {
            const float a=.066f*i;
            Geo gauge=g.local({-.005f,0,-.061f},0,0,a);
            ink(gauge,{0,0,.089f},.003f,i%4?.007f:.012f,lit(0x77d6dc,1.58f));
        }
        legend(g,{-.005f,0,-.023f},"KM/H",.01f);
        legend(g,{-.005f,-.071f,-.022f},"REGEN",.007f);
    } else {
        bezel(g,{},.217f,.116f,.048f,gunmetal,.009f);
        tachometer(g.local({-.014f,-.037f,0}),s,.053f);
        bezel(g,{-.006f,.056f,0},.073f,.087f,.016f,screen);
        legend(g,{-.007f,.056f,.026f},"GEAR",.009f);
        ink(g,{-.007f,.056f,-.024f},.042f,.0018f,dialRed);
    }
}

void bars(Geo g,const Spec& s) {
    const float x=s.electric?.525f:.445f;
    const float z=s.electric?.975f:.992f;
    const V3 center{x,0,z};
    const V3 dial{s.electric?.57f:.585f,0,s.electric?1.029f:1.067f};
    const Mat finish=steel(s.electric?s.color:0x7b8185);
    Geo clamp=g.local(center,0,s.electric?.344f:.357f);
    padded(clamp,gunmetal,{{-.023f,0,.045f,.124f},{.014f,0,.05f,.133f},
           {.022f,0,.045f,.12f}},16,.41f);
    clamp.tube({0,0,.021f},{0,0,.036f},.021f,finish,6);
    clamp.tube({0,0,.036f},{0,0,.037f},.011f,suede,12);
    for (float side : {-1.f,1.f}) {
        Frame hand=handHold(s,side);
        V3 bolt{s.electric?0.f:.006f,.096f*side,0};
        clamp.tube(bolt-.108f*Up,bolt+.026f*Up,.03f,finish,16);
        clamp.tube(bolt+.026f*Up,bolt+.031f*Up,.022f,gunmetal,16);
        clamp.tube(bolt+.031f*Up,bolt+.036f*Up,.014f,steel(0xc19454),6);
        clamp.tube(bolt+.036f*Up,bolt+.038f*Up,.008f,satin,10);
        V3 block=center+V3{0,.095f*side,.006f};
        V3 riser=hand.point({0,-.151f*side,0});
        g.cone(block,riser,.021f,.015f,gunmetal,12);
        g.tube(riser,hand.point({0,-.101f*side,0}),.015f,gunmetal,12);
        g.tube(block,dial+V3{.028f,.061f*side,-.025f},.011f,gunmetal,8);
        g.tube(block-.096f*Up,hand.point({.04f,-.102f*side,0}),.005f,suede,6);
        switchgear(g.local(hand),s,side);
    }
    bikeCluster(g.local(dial,0,-.462f),s);
}


V3 footRest(const Spec& s,float side) {
    return s.electric?V3{-.105f,.235f*side,.305f}:V3{-.213f,.233f*side,.363f};
}

void pegs(Geo g,const Spec& s) {
    for (float side : {-1.f,1.f}) {
        V3 p=footRest(s,side), out=rightAxis*side;
        V3 mount=p-.059f*out;
        g.beam(mount,mount+V3{-.112f,-.051f*side,.064f},.026f,.038f,gunmetal);
        g.beam(mount,mount+V3{.052f,-.057f*side,.132f},.021f,.028f,satin);
        g.tube(mount,p+.05f*out,.013f,gunmetal,10);
        g.tube(p+.05f*out,p+.056f*out,.016f,satin,10);
    }
}

constexpr Mat suit{0x252934,.56f}, armor{0x11151d,.35f,.08f}, welt{0xdcd7c5,.48f};

void ridingBoot(Geo g,float side) {
    // Local origin rests against the peg under the ball of the foot.
    padded(g,rubber(),{{.012f,-.016f,.129f,.049f},{.018f,-.016f,.139f,.055f},
           {.034f,-.016f,.139f,.055f}},12,.36f);
    padded(g,suede,{{.031f,-.016f,.138f,.055f},{.062f,-.019f,.134f,.056f},
           {.079f,-.028f,.122f,.055f},{.098f,-.064f,.081f,.051f},
           {.137f,-.076f,.063f,.047f}},12,.31f);
    g.ellipsoid({.068f,.039f*side,.049f},{.051f,.014f,.024f},gunmetal,10,5);
    V3 ankle{-.077f,.045f*side,.104f};
    g.tube(ankle-side*.009f*rightAxis,ankle+side*.012f*rightAxis,.032f,armor,12);
    g.tube(ankle+side*.012f*rightAxis,ankle+side*.014f*rightAxis,.018f,gunmetal,12);
}

void riderLeg(Geo g,const Spec& s,V3 hip,float side) {
    V3 knee=s.electric?V3{.105f,.218f*side,.647f}:V3{.047f,.216f*side,.698f};
    Frame boot=pose(footRest(s,side),side*.067f,s.electric?-.12f:-.24f);
    V3 ankle=boot.point({-.077f,0,.104f});
    ridingBoot(g.local(boot),side);
    Geo thigh=along(g,hip,knee,Up);
    const float l=len(knee-hip);
    padded(thigh,suit,{{-.058f,-.005f,.063f,.058f},{.024f,0,.104f,.089f},
        {.32f*l,.006f,.1f,.084f},{.6f*l,.007f,.083f,.071f},
        {.87f*l,0,.069f,.061f},{l,0,.061f,.058f}},12,.14f);
    Geo shin=along(g,ankle,knee);
    const float h=len(knee-ankle);
    padded(shin,hide,{{-.029f,0,.051f,.048f},{.04f,0,.056f,.048f},
        {.48f*h,-.011f,.071f,.061f},{.74f*h,-.01f,.064f,.057f},{h,0,.056f,.052f}});
    padded(shin,armor,{{.022f,0,.059f,.049f},{.08f,.005f,.061f,.055f},
        {.5f*h,-.005f,.082f,.067f},{.626f*h,-.011f,.075f,.065f}},12,.32f);
    shin.cone({-.011f,0,.592f*h},{-.011f,0,.615f*h},.07f,.069f,Mat(s.color),12,false);
    g.ellipsoid(knee,{.078f,.065f,.074f},hide,12,6);
    g.ellipsoid(knee+V3{.036f,.018f*side,-.01f},{.054f,.058f,.079f},armor,12,6);
    g.ellipsoid(knee+V3{.043f,.066f*side,-.012f},{.04f,.017f,.048f},satin,10,5);
}

void gauntlet(Geo g,float side) {
    g.ellipsoid({-.02f,0,.022f},{.064f,.056f,.031f},hide,12,6);
    g.ellipsoid({-.001f,0,.045f},{.03f,.051f,.013f},armor,10,5);
    for (int i=0;i<4;++i) {
        float y=side*(.024f*i-.036f);
        V3 joint{.028f-i*.001f,y,.016f};
        g.cone({.003f,y,.034f},joint,.014f,.012f,hide,7);
        g.tube(joint,{.024f,y,-.011f},.0115f,hide,7);
        g.ellipsoid({.005f,y,.054f},{.011f,.01f,.008f},gunmetal,8,4);
    }
    g.cone({-.042f,-.028f*side,.02f},{-.017f,-.039f*side,-.02f},.021f,.014f,suede,8);
    g.tube({-.017f,-.039f*side,-.02f},{.011f,-.032f*side,-.02f},.014f,suede,8);
}

void riderArm(Geo g,const Spec& s,V3 shoulder,float side) {
    Frame grip=handHold(s,side);
    V3 wrist=grip.point({-.063f,0,.022f});
    // Bend outward and down in the plane of the reach while keeping both
    // bones the same length across the two different riding positions.
    constexpr float upper=.313f, lower=.277f;
    V3 reach=unit(wrist-shoulder);
    float d=len(wrist-shoulder);
    float axial=(d*d+upper*upper-lower*lower)/(2*d);
    V3 down{0,side*.45f,-1};
    V3 bend=unit(down-reach*dot(reach,down));
    V3 elbow=shoulder+reach*axial+bend*std::sqrt(std::max(0.f,upper*upper-axial*axial));
    Geo sleeve=along(g,shoulder,elbow,Up);
    padded(sleeve,suit,{{-.048f,0,.05f,.052f},{.013f,0,.088f,.081f},
        {.087f,.005f,.08f,.074f},{.164f,0,.069f,.065f},
        {.24f,0,.059f,.055f},{upper,0,.056f,.054f}});
    padded(sleeve,Mat(s.color,.43f),{{.072f,.004f,.085f,.079f},{.113f,.004f,.081f,.074f}});
    sleeve.cone({0,0,.12f},{0,0,.131f},.079f,.077f,welt,12,false);
    g.ellipsoid(shoulder+V3{-.013f,side*.029f,.018f},{.087f,.073f,.071f},armor,12,6);
    g.ellipsoid(elbow,{.068f,.06f,.066f},armor,12,6);
    Geo forearm=along(g,elbow,wrist,Up);
    padded(forearm,hide,{{0,0,.054f,.051f},{.056f,.006f,.065f,.06f},
           {.139f,.005f,.055f,.051f},{.232f,0,.037f,.037f},{lower,0,.036f,.033f}});
    padded(forearm,armor,{{.163f,.003f,.057f,.054f},{.188f,.003f,.055f,.051f},
           {.253f,0,.041f,.042f},{.284f,0,.039f,.038f}},12,.31f);
    forearm.cone({.003f,0,.178f},{.003f,0,.19f},.058f,.056f,Mat(s.color),12,false);
    gauntlet(g.local(grip),side);
}


void fullFace(Geo g,const Spec& s) {
    const Mat shell=lacquer(s.electric?0x45494c:0xece3cf);
    padded(g,shell,{{-.127f,.043f,.106f,.084f},{-.116f,.035f,.126f,.103f},
        {-.084f,.017f,.144f,.119f},{-.047f,.004f,.148f,.126f},
        {.008f,.001f,.147f,.129f},{.056f,-.005f,.141f,.122f},
        {.093f,-.013f,.123f,.107f},{.124f,-.016f,.093f,.082f},
        {.144f,-.017f,.051f,.047f},{.15f,-.017f,.022f,.02f}},28,.065f);
    padded(g,armor,{{-.134f,.046f,.1f,.081f},{-.127f,.043f,.113f,.093f},
           {-.12f,.04f,.118f,.097f}},20,.12f);

    // Wrap an opaque smoked shield around the chin bar. Side pivots and a
    // rubber perimeter stay visible in reflections even with glass disabled.
    auto visor=[](float t,float v) {
        V2 a=dir(t*1.59f);
        float taper=1-.56f*t*t;
        float bulge=(1-v*v)*.006f;
        return V3{(.158f+bulge)*a.x-.006f*v,(.13f+bulge)*a.y,.007f+.053f*v*taper};
    };
    for (int i=0;i<24;++i) {
        float t=i/12.f-1, next=(i+1)/12.f-1;
        for (int j=0;j<6;++j) {
            float v=j/3.f-1, high=(j+1)/3.f-1;
            g.quad(visor(t,v),visor(next,v),visor(next,high),visor(t,high),
                   j==0 || j==5?armor:steel(0x27435b,.105f));
        }
        for (float edge : {-1.f,1.f}) {
            V3 a=visor(t,edge),b=visor(next,edge);
            if (edge<0) std::swap(a,b);
            V3 shrink{0,0,edge*.006f};
            g.quad(a,b,b*.86f-shrink,a*.86f-shrink,armor);
        }
    }
    for (float side : {-1.f,1.f}) {
        V3 p{-.006f,.125f*side,.004f},out=rightAxis*side;
        g.tube(p-.01f*out,p+.013f*out,.029f,armor,14);
        g.tube(p+.013f*out,p+.014f*out,.019f,steel(s.color),14);
        g.tube(p+.014f*out,p+.016f*out,.009f,satin,6);
        g.beam({.149f,.018f*side,-.084f},{.12f,.086f*side,-.079f},.015f,.015f,armor);
        g.beam({-.15f,0,.005f},{-.129f,.083f*side,.02f},.021f,.027f,Mat(s.color,.32f));
        g.beam({-.146f,0,-.023f},{-.13f,.072f*side,-.011f},.014f,.008f,armor);
    }
    padded(g.local({-.123f,0,0}),armor,
        {{.031f,0,.024f,.074f},{.056f,-.003f,.036f,.096f},
         {.064f,.006f,.032f,.082f}},16,.33f);
}

void jacket(Geo g,const Spec& s,V3 hip,V3 shoulder) {
    Geo torso=along(g,hip,shoulder);
    const float h=len(shoulder-hip);
    padded(torso,suit,{{-.049f,0,.083f,.134f},{.015f,0,.119f,.169f},
        {.091f,0,.111f,.151f},{.158f,-.005f,.099f,.143f},
        {.275f,-.009f,.121f,.178f},{h-.043f,0,.125f,.206f},
        {h+.012f,.004f,.106f,.224f},{h+.052f,.004f,.08f,.18f},
        {h+.075f,.015f,.063f,.097f}},20,.21f);
    padded(torso,armor,{{.029f,0,.122f,.171f},{.073f,0,.118f,.162f}},16,.22f);
    // Raised spine protector, articulated lumbar panels and rear yoke.
    padded(torso.local({-.102f,0,0}),hide,
           {{.093f,0,.029f,.076f},{.164f,.006f,.039f,.121f},
            {.29f,-.008f,.048f,.14f},{h-.014f,-.01f,.046f,.159f},
            {h+.019f,.01f,.033f,.117f}},16,.37f);
    for (int i=0;i<4;++i)
        torso.ellipsoid({-.128f-.005f*i,0,.131f+.031f*i},
            {.018f,.085f+.008f*i,.016f},armor,12,5);
    for (float side : {-1.f,1.f}) {
        V3 center{-.163f,0,h-.086f}, tip{-.126f,.143f*side,h-.012f};
        torso.beam(center,tip,.022f,.035f,Mat(s.color,.45f));
        torso.beam(center-Up*.028f,tip-Up*.028f,.02f,.007f,welt);
    }
    padded(torso,armor,{{h+.025f,.016f,.102f,.117f},{h+.085f,.019f,.083f,.102f},
           {h+.121f,.026f,.068f,.076f}},16,.15f);
}

} // namespace

void cabin(Geo g,const Spec& s) {
    if (s.bike) {
        bars(g,s);
        pegs(g,s);
    } else {
        carInterior(g,s);
    }
}

void rider(Geo g,const Spec& s) {
    if (!s.bike) return;
    const V3 hip=s.electric?V3{-.256f,0,.851f}:V3{-.289f,0,.91f};
    const V3 shoulder=s.electric?V3{-.092f,0,1.217f}:V3{-.031f,0,1.201f};
    V3 head=s.eye+V3{-.033f,0,.016f};
    g.ellipsoid(hip-V3{.018f,0,.014f},{.119f,.169f,.09f},hide,16,8);
    jacket(g,s,hip,shoulder);
    g.cone(shoulder,head,.081f,.075f,suede,16);
    fullFace(g.local(head,0,s.electric?-.028f:-.09f),s);
    for (float side : {-1.f,1.f}) {
        riderLeg(g,s,hip+V3{0,.105f*side,0},side);
        riderArm(g,s,shoulder+V3{0,.198f*side,0},side);
    }
}

} // namespace night

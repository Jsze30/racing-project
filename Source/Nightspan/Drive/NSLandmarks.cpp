#include "NSGame.h"

namespace night {
namespace {
constexpr Mat nickel=steel(0xaab6c1), iron=steel(0x384855), trim=steel(0x718492);
constexpr Mat stone{0x697581,.72f,0,0,Surface::Concrete};
constexpr Mat blue=glass(0x223b50), amber=lit(0xffaf58,2), ivory=lit(0xffe3b1,1.6f);
constexpr Mat ice=lit(0xc7e7ff,1.4f), teal=lit(0x54d9e8,1.6f);
constexpr V3 read{0,1,0};

// Keep the street-level shell and its collision bounds on the same local frame.
// Opposite faces of the shaft form a rectangle through the center. Their
// union follows the base polygon without closing off its diagonal corners.
void shaftFoot(Geo g,float radius,int sides) {
    V2 size=dir(Pi/sides)*(2*radius);
    for (int i=0;i<sides/2;++i)
        g.local({},(2*i+1)*Pi/sides).fixture(size,4);
}

// A street-facing elevation in the current frame, measured from its center.
void pane(Geo g,V3 p,float w,float h,Mat m) {
    V3 a=read*(w*.5f), b=Up*(h*.5f);
    g.quad(p-a-b,p+a-b,p+a+b,p-a+b,m);
}

void lettering(Geo g,V3 p,std::string_view words,float h,Mat m=ivory) {
    g.text(p,-read,Up,words,h,m);
}

void downlight(Tile& out,Geo g,V3 p,Mat lens,float radius=8) {
    g.box(p,{.42f,.76f,.12f},iron);
    g.box(p-Up*.07f,{.34f,.62f,.04f},lens);
    out.lights.push_back({g.frame.point(p-Up*.13f),lens.color,radius,1600,{0,0,-1},42});
}

// The ends of truss members seat inside their joints.
void chord(Geo g,V3 a,V3 b,float width,Mat m,int sides=4) {
    g.tube(a,b,width*.7071f,m,sides,false);
}

// Removable access plates with paired lifting slots on the flat quay paving.
void coveredRun(Mesh& mesh,V2 a,V2 b,float width,Mat plate,Mat slot,float paving) {
    Geo run{mesh,pose({a,paving},heading(b-a))};
    float length=len(b-a);
    auto strip=[&](float x,float end,float y,float half,float z,Mat mat) {
        run.quad({x,y-half,z},{end,y-half,z},{end,y+half,z},{x,y+half,z},mat);
    };
    strip(0,length,0,width*.5f,.008f,iron);
    int count=int(std::ceil(length/2.4f));
    float edge=width*.5f-.035f;
    for (int i=0;i<count;++i) {
        float low=length*i/count+.022f,high=length*(i+1)/count-.022f;
        strip(low,high,0,edge,.014f,plate);
        for (float s : {-1.f,1.f})
            strip(low+.08f,low+.23f,s*(edge-.07f),.022f,.018f,slot);
    }
}

void serviceCovers(Geo g,Zone zone) {
    constexpr Mat brass=steel(0xbd894f,.39f);
    for (const StorySite& site:stories()) {
        if (site.zone!=zone) continue;
        if (zone==Zone::Breakwater) {
            coveredRun(g.mesh,site.p.xy()+V2{1.23f,0},g.frame.point({9,1.23f,0}).xy(),.66f,brass,iron,Shelf);
            return;
        }
        for (float side : {-1.f,1.f}) {
            // Takeoffs on the rear of the two silver tanks, within the pad.
            V2 a=site.p.xy()+V2{side*1.59f,-1.54f};
            Geo valve{g.mesh,pose({a,site.p.z},Pi*.5f)};
            valve.tube({0,0,.25f},{0,0,1.68f},.107f,trim,8);
            valve.tube({0,0,1.58f},{.27f,0,1.58f},.11f,trim,8);
            for (float z : {.38f,1.02f,1.49f})
                valve.tube({0,0,z-.05f},{0,0,z+.05f},.15f,brass,8);
            coveredRun(g.mesh,a,g.frame.point({25.4f,-14.6f-side*.51f,0}).xy(),.46f,trim,brass,site.p.z);
        }
        return;
    }
}

// Ease into the end stops, dwell, then return without a discontinuity at wrap.
float travel(double time,float period,float stroke) {
    float rest=(period*.5f-stroke)*.5f;
    return smooth(rest,rest+stroke,float(std::abs(std::remainder(time+rest,double(period)))));
}

void railing(Geo g,V3 a,V3 b,int panels,Mat m=nickel) {
    for (float z : {.55f,1.06f}) chord(g,a+Up*z,b+Up*z,.06f,m);
    for (int i=0;i<=panels;++i) {
        V3 p=lerp(a,b,float(i)/panels);
        chord(g,p,p+Up*1.09f,.08f,m);
    }
}

// The room sits just clear of the shell. Returns and sills project toward
// the pavement so the view through the opening narrows on a drive-by.
void roomBay(Geo base,V3 p,float w,float h,int room,int lod,Mat frame,float power=2.7f) {
    Geo g=base.local(p);
    g.interior({},-read,room,w,h,power);
    if (lod) return;
    V3 y=read*(w*.5f), z=Up*(h*.5f), lip{.32f,0,0};
    g.quad(-y-z,-y+z,lip-y+z,lip-y-z,frame);
    g.quad(y-z,lip+y-z,lip+y+z,y+z,frame);
    g.quad(-y-z,lip-y-z,lip+y-z,y-z,frame);
    g.quad(-y+z,y+z,lip+y+z,lip-y+z,frame);
    pane(g,lip-z,w+.14f,.13f,frame);
    pane(g,lip+z,w+.14f,.13f,frame);
    for (float s : {-1.f,1.f}) pane(g,lip+y*s,.14f,h,frame);
    pane(g,lip+z*.61f,w,.068f,frame);
}

void doors(Geo base,V3 p,int lod,Mat frame=nickel,int room=-1) {
    Geo g=base.local(p);
    g.box({0,0,1.6f},{.21f,4.4f,3.2f},frame);
    if (room>=0) g.interior({.12f,0,1.59f},-read,room,4.12f,2.94f,2.36f);
    else pane(g,{.12f,0,1.59f},4.12f,2.94f,blue);
    if (lod) return;
    for (int i=-1;i<=1;++i)
        g.box({.14f,i*1.1f,1.6f},{.08f,.07f,3},frame);
    for (float s : {-1.f,1.f}) {
        if (room<0) pane(g,{.15f,s*.56f,2.22f},1,.54f,lit(0xf2c99b,.52f));
        g.box({.19f,s*.14f,1.2f},{.09f,.04f,.68f},nickel);
    }
    if (room>=0) {
        pane(g,{.186f,0,1.48f},4.1f,.083f,lit(0xe6efe9,.68f));
        g.box({.17f,0,.18f},{.12f,4.16f,.26f},frame);
    }
    g.box({.16f,0,3.09f},{.18f,3.95f,.055f},ivory);
}

void shutter(Geo g,float w,float h,int lod) {
    g.box({.05f,0,h*.5f},{.26f,w+.56f,h},iron);
    pane(g,{.19f,0,h*.5f},w,h-.2f,steel(0x52606c,.55f));
    g.box({.31f,0,h},{.68f,w+1,.48f},trim);
    if (lod) return;
    for (float z=.36f;z<h-.22f;z+=.3f) pane(g,{.205f,0,z},w,.04f,iron);
    for (float s : {-1.f,1.f}) {
        g.box({.29f,s*(w*.5f+.12f),h*.5f},{.28f,.16f,h},trim);
        g.box({.53f,s*w*.43f,.47f},{.35f,.35f,.94f},rubber());
        g.box({.53f,s*w*.43f,.84f},{.38f,.38f,.11f},0xd5a133);
    }
}

// Occupancy is fixed per run of adjacent rooms. Distant strips use the
// area-weighted intensity of the same rooms instead of rerolling lights.
float occupancy(unsigned key,int i) {
    unsigned r=mixBits(key*131u+i/2);
    return r%5>1?0.f:.36f+.12f*((r>>8)%4);
}

void windows(Geo g,V3 center,float width,float height,int bays,int lod,unsigned key,Mat light,int room=-1) {
    float pitch=width/bays;
    for (int i=0;i<bays;++i) {
        Mat m=light;
        m.glow*=occupancy(key,i);
        if (m.glow==0) continue;
        V3 p=center+read*((i+.5f)*pitch-width*.5f);
        if (room>=0) {
            // Vary the rooms within a lit suite, keeping both facade passes in sync.
            const unsigned choice=mixBits(key*131u+i)%4;
            const int interior=choice==0 ? room : choice==1 ? 1 : 3;
            g.interior(p,-read,interior,pitch-.17f,height,12.8f*m.glow);
        } else pane(g,p,pitch-.17f,height,m);
        if (!lod) {
            pane(g,p+V3{.024f,0,0},.065f,height,iron);
            pane(g,p+V3{.024f,0,height*.3f},pitch-.16f,.07f,iron);
        }
    }
}

// Seven switches on the outer face of the east fin, one for each reserve day.
constexpr V3 reserveBank{0,-30,154};

void reserveRiser(Geo face,int lod) {
    pane(face,{.25f,0,0},17.6f,28,iron);
    if (lod==2) return;
    for (float s : {-1.f,1.f})
        face.box({.35f,s*8.41f,0},{.54f,.86f,28},nickel);
    for (int i=-3;i<=3;++i) {
        float z=i*3.92f;
        pane(face,{.29f,0,z},15.9f,2.99f,glass(0x152433));
        for (float s : {-1.f,1.f}) {
            face.box({.46f,s*6.54f,z},{.52f,2.91f,1.54f},trim);
            if (!lod) face.box({.59f,s*5.48f,z},{.61f,.68f,1.94f},nickel);
        }
    }
}

void reserveSwitches(Geo face,double time,bool close) {
    float cycle=float(std::abs(std::remainder(time,26.)));
    for (int i=0;i<7;++i) {
        float start=.93f*i+1, shut=smooth(start,start+.73f,cycle);
        Geo blade=face.local({.76f,-5.48f,(i-3)*3.92f},0,0,-.102f*(1-shut));
        Mat copper=lit(0xffae54,.09f+1.64f*smooth(.88f,1,shut));
        if (close) blade.box({0,5.48f,0},{.24f,11.28f,.88f},copper);
        else pane(blade,{.12f,5.48f,0},11.28f,.88f,copper);
    }
}

void crownFin(Geo base,float s,int lod) {
    const float tip=s<0?216:204;
    const float shoulder=tip-28;
    // Clipped corners catch the sky on the long approach. The roof shears
    // outward to a knife edge without crossing the inner 12 m setback.
    constexpr V2 plan[]={{18,-6},{18,6},{15,9},{-15,9},{-18,6},{-18,-6},{-15,-9},{15,-9}};
    Geo g=base.local({0,21*s,0});
    if (s<0) reserveRiser(base.local(reserveBank,-Pi*.5f),lod);
    auto top=[&](V2 p) {return V3{p.x*.72f,p.y,tip-(9-s*p.y)*1.18f};};
    for (int i=0;i<8;++i) {
        V2 a=plan[i], b=plan[(i+1)%8];
        Mat shell=i%2?nickel:blue;
        g.quad({a,15},{b,15},{b,shoulder},{a,shoulder},shell,{len(b-a)/3,(shoulder-15)/3.9f});
        g.quad({a,shoulder},{b,shoulder},top(b),top(a),i%2?nickel:glass(0x486477));
        g.tri(top(a),top(b),top({0,0}),trim);
        if (i%2) continue;
        float w=len(b-a);
        Geo wall=g.local({(a+b)*.5f,0},heading(b-a)-Pi*.5f);
        bool inner=(i==2 && s<0)||(i==6 && s>0);
        if (inner) {
            for (float y : {-13.9f,13.9f})
                pane(wall,{.12f,y,(shoulder+15)*.5f},.65f,shoulder-15,amber);
        }
        int bays=int(w/3), floors=int((shoulder-15)/3.9f);
        unsigned key=unsigned((s>0?500:0)+i*47);
        if (lod==2) {
            for (int k=0;k<6;++k) {
                int low=k*floors/6, high=(k+1)*floors/6;
                float energy=0;
                for (int j=low;j<high;++j)
                    for (int bay=0;bay<bays;++bay) energy+=occupancy(key+j,bay);
                float height=6.4f, power=.84f*energy*2.48f*2.83f/(height*w);
                if (power>0) pane(wall,{.05f,0,15+(low+high)*1.95f},w,height,lit(0xc7ddff,power));
            }
            continue;
        }
        for (int j=0;j<=bays;++j) {
            float y=-w*.5f+3*j;
            if (!lod) wall.box({0,y,(15+shoulder)*.5f},{.4f,.2f,shoulder-15},nickel);
            else if (j%2==0) pane(wall,{.085f,y,(15+shoulder)*.5f},.23f,shoulder-15,nickel);
        }
        for (int floor=0;floor<floors;++floor) {
            float z=15+3.9f*floor;
            if (!lod || floor%4==0) pane(wall,{.03f,0,z+.43f},w,.86f,trim);
            windows(wall,{.06f,0,z+2.4f},w,2.48f,bays,lod,key+floor,lit(0xc7ddff,.84f),0);
        }
    }
    for (float x : {-1.f,1.f}) {
        V3 crest=top({15*x,9*s})-Up*.4f;
        chord(g,{15*x,9*s,shoulder},crest,1.18f,nickel);
        chord(g,top({15*x,-9*s}),crest,.85f,ivory);
    }
}

void nightDesk(Geo g,int lod,bool hotel) {
    constexpr Mat brass=steel(0xb58953);
    roomBay(g,{.04f,0,2.66f},7.65f,4.34f,hotel?13:0,lod,brass,3.18f);
    g.box({.56f,0,4.73f},{1.46f,7.92f,1.07f},steel(0x31313a));
    lettering(g,{1.31f,0,4.71f},hotel?"DRY ROOMS":"NIGHT DESK",.77f);
    if (lod) return;
    for (float s : {-1.f,1.f}) {
        g.box({.32f,2.2f*s,2.29f},{.16f,.094f,4.03f},brass);
        g.box({.71f,s*3.64f,2.26f},{.29f,.29f,3.96f},iron);
        pane(g,{.87f,s*3.64f,2.46f},.1f,3.22f,amber);
        g.box({.6f,2.83f*s,.56f},{.92f,1.3f,1.12f},stone);
        g.box({.61f,2.83f*s,1.13f},{1.05f,1.39f,.1f},brass);
    }
    if (!hotel) {
        g.box({.69f,0,.55f},{1.12f,3.87f,1.1f},steel(0x5c4440));
        g.box({.72f,0,1.15f},{1.23f,4.1f,.12f},nickel);
        g.box({.82f,.95f,1.47f},{.13f,.67f,.52f},iron);
        pane(g,{.9f,.95f,1.47f},.54f,.4f,ice);
        lettering(g,{1.27f,0,.59f},"SPLITLIGHT",.32f,amber);
        return;
    }
    // The hotel fitted its brass sill over the old evacuation office shutter.
    Geo hatch=g.local({.1f,-1.26f,1.22f});
    constexpr Mat paint{0x37514f,.57f,.17f};
    hatch.box({},{.1f,1.69f,1.89f},iron);
    for (int j=0;j<7;++j)
        hatch.box({.083f,0,-.79f+j*.195f},{.072f,1.52f,.17f},paint);
    for (float y : {-.8f,.8f})
        hatch.box({.115f,y,0},{.18f,.086f,1.92f},trim);
    hatch.box({.17f,0,.37f},{.32f,1.73f,.094f},brass);
    hatch.box({.101f,0,.62f},{.12f,1.5f,.35f},paint);
    lettering(hatch,{.17f,0,.62f},"EVAC OFFICE",.195f,ivory);
    hatch.box({.14f,0,-.54f},{.06f,.73f,.16f},iron);
    pane(hatch,{.177f,0,-.54f},.59f,.043f,brass);
    Geo cart=g.local({.93f,.49f,0},-.18f);
    cart.box({0,0,.27f},{.83f,1.61f,.13f},brass);
    for (float s : {-1.f,1.f}) {
        for (float x : {-.32f,.32f})
            cart.tube({x-.04f,.62f*s,.12f},{x+.04f,.62f*s,.12f},.13f,rubber(),10);
        chord(cart,{0,.72f*s,.27f},{0,.72f*s,1.63f},.052f,brass,8);
        chord(cart,{0,.72f*s,1.63f},{0,.47f*s,1.92f},.052f,brass,8);
        cart.box({0,.31f*s,.63f},{.57f,.53f,.6f},s>0?0x894839:0x233447);
        cart.box({0,.31f*s,.94f},{.09f,.23f,.06f},brass);
    }
    chord(cart,{0,-.48f,1.92f},{0,.48f,1.92f},.052f,brass,8);
}

void exchange(Tile& out,Geo g,int lod) {
    // The street opens onto the 24 x 18 m court between the two cores.
    for (float s : {-1.f,1.f}) {
        Geo wing=g.local({0,23*s,0});
        solidBox(wing,{0,0,7.5f},{51,22,15},blue);
        if (g.mesh.layout) {
            for (float y : {-9.f,0.f,9.f}) wing.fixture({1.34f,1.34f},1.08f,{26,y,0});
            for (int j=0;j<6;++j) wing.fixture({.94f,.82f},15,{(j-2.5f)*9,11.2f*s,0});
            Geo desk=wing.local({25.5f,4.5f*s,0});
            for (float q : {-1.f,1.f}) desk.fixture({.92f,1.3f},1.12f,{.6f,2.83f*q,0});
            if (s<0) desk.fixture({1.23f,4.1f},1.21f,{.72f,0,0});
            else desk.local({.93f,.49f,0},-.18f).fixture({.83f,1.61f},1.63f);
            continue;
        }
        crownFin(g,s,lod);
        if (lod==2) continue;
        for (float z : {6.f,10.5f,14.65f})
            wing.box({0,0,z},{51.7f,22.8f,.7f},nickel);
        Geo side=wing.local({0,11*s,0},s*Pi*.5f);
        for (int j=0;j<6;++j) {
            float y=(j-2.5f)*9;
            side.box({.2f,y,7.5f},{.82f,.94f,15},stone);
            if (!lod && j<5) {
                for (float z : {3.f,8.25f,12.75f}) {
                    windows(side,{.05f,y+4.5f,z},8.8f,3.2f,4,0,52+j+int(z),ivory);
                }
            }
        }
        for (float y : {-9.f,0.f,9.f})
            wing.box({26,y,7.45f},{1,1,14.9f},nickel);
        shutter(wing.local({-25.5f,0,0},Pi),6,4.5f,lod);
        if (!lod) lettering(wing.local({-25.5f,0,0},Pi),{.24f,0,2.8f},"LINEN ONLY",.47f);
        doors(wing,{25.5f,-4.5f*s,0},lod,nickel,s>0?7:2);
        nightDesk(wing.local({25.5f,4.5f*s,0}),lod,s>0);
        for (float y : {-4.5f,4.5f}) for (float z : {8.25f,12.75f}) {
            Geo bay=wing.local({25.5f,y,z});
            for (float q : {-1.f,1.f})
                roomBay(bay,{.04f,1.94f*q,0},3.72f,3.18f,z>10?(q>0?0:1):(q>0?7:3),lod,trim,1.66f);
        }
        if (!lod) {
            downlight(out,wing,{26.54f,4.5f*s,4.08f},amber,6);
            for (float y : {-9.f,0.f,9.f}) {
                wing.box({26,y,.54f},{1.34f,1.34f,1.08f},stone);
                pane(wing,{26.52f,y,7.61f},.13f,12.94f,amber);
            }
        }
    }
    solidBox(g,{-9.25f,0,7.5f},{32.5f,24,15},glass(0x344750));
    if (g.mesh.layout) return;
    for (float z : {71.f,154.f}) {
        g.box({0,0,z},{19,24,12},blue);
        for (float h : {-5.5f,5.5f}) g.box({0,0,z+h},{20,24,1},nickel);
        for (float s : {-1.f,1.f}) {
            Geo face=g.local({9.5f*s,0,z},s>0?0:Pi);
            pane(face,{.05f,0,0},23,1.5f,lit(0xfac389,.6f));
            if (!lod) for (int i=0;i<6;++i)
                chord(face,{.3f,-12.f+4*i,i%2?5.f:-5.f},{.3f,-8.f+4*i,i%2?-5.f:5.f},.5f,nickel);
        }
    }
    if (lod==2) return;
    if (!lod) serviceCovers(g,Zone::Crown);
    g.box({13,0,5.6f},{13,24,.8f},steel(0x9c7448));
    pane(g,{19.52f,0,5.58f},24,.26f,amber);
    lettering(g,{7.06f,0,9},"SPLITLIGHT EXCHANGE",1.42f,ice);
    for (float y : {-9.f,0.f,9.f}) {
        doors(g,{7,y,0},lod,nickel,y==0?13:7);
        chord(g,{7,y,12},{19,y,5.9f},.16f,nickel);
        if (!lod) {
            downlight(out,g,{17,y,5.12f},amber);
            for (int j=-3;j<=3;++j)
                g.box({12.6f+1.53f*j,y,5.18f},{.085f,5,.075f},ivory);
        }
    }
}

void marketGate(Geo g,int lod) {
    constexpr Mat red=lacquer(0xad3932);
    int n=lod==2?8:lod?14:28;
    for (float s : {-1.f,1.f}) {
        solidBox(g,{0,s*4.6f,2.6f},{1.4f,1.2f,5.2f},red);
        if (lod==2) continue;
        solidBox(g,{0,s*4.6f,.53f},{1.8f,1.65f,1.06f},stone);
        if (g.mesh.layout) continue;
        g.box({0,s*4.6f,5.1f},{1.9f,1.82f,.36f},steel(0xc09553));
    }
    if (g.mesh.layout) return;
    auto arc=[&](int i,float r,float x) {
        float t=Pi*i/n;
        return V3{x,r*std::cos(t),5.2f+r*std::sin(t)};
    };
    for (int i=0;i<n;++i) {
        V3 a=arc(i,4,.7f), b=arc(i,5.2f,.7f), c=arc(i+1,5.2f,.7f), d=arc(i+1,4,.7f);
        V3 depth{-1.4f,0,0};
        g.quad(a,b,c,d,red);
        g.quad(b,b+depth,c+depth,c,red);
        g.quad(d,d+depth,a+depth,a,steel(0xae8247));
        g.quad(a+depth,d+depth,c+depth,b+depth,red);
        g.quad(arc(i,4.22f,.72f),arc(i,4.35f,.72f),
               arc(i+1,4.35f,.72f),arc(i+1,4.22f,.72f),ivory);
        if (!lod) chord(g,a,b,.065f,steel(0xf0b668));
    }
    if (lod==2) return;
    g.box({.8f,0,9.9f},{.49f,8,1.87f},steel(0xcd9e57));
    pane(g,{1.06f,0,9.9f},7.8f,1.65f,0x511b1a);
    lettering(g,{1.1f,0,9.9f},"LADLE HALL",1.04f);
}

void fishStall(Geo face,int lod) {
    constexpr Mat red=lacquer(0xad3932);
    roomBay(face,{.05f,0,1.89f},5.12f,3.21f,10,lod,trim);
    face.box({.75f,0,.49f},{1.31f,5.4f,.98f},steel(0x505b61));
    face.box({.83f,0,1.01f},{1.47f,5.51f,.13f},nickel);
    face.box({.48f,0,3.53f},{1.04f,5.73f,.62f},red);
    lettering(face,{1.02f,0,3.53f},"RIMEHOOK ICE",.48f);
    if (lod) return;
    for (int j=-2;j<=2;++j) {
        Geo tray=face.local({.79f,1.02f*j,1.24f},0,-.17f);
        tray.box({},{1.18f,.98f,.24f},trim);
        tray.box({0,0,.12f},{1.09f,.91f,.052f},lit(0xc7e2ee,.53f));
        for (int k=-1;k<=1;++k) {
            Geo catchFish=tray.local({.05f*k,k*.258f,.2f},.065f*(j+k));
            catchFish.ellipsoid({},{.32f,.092f,.076f},(k+j)%2?nickel:steel(0x789cae),8,4);
            catchFish.tri({-.45f,.107f,0},{-.45f,-.107f,0},{-.22f,0,.034f},trim);
            catchFish.ellipsoid({.21f,0,.059f},{.024f,.024f,.019f},rubber(),5,3);
        }
    }
    for (float s : {-1.f,1.f}) {
        face.box({.61f,s*2.62f,2.12f},{.14f,.14f,2.31f},nickel);
        face.box({.6f,s*1.33f,3.18f},{.14f,2.28f,.09f},ice);
    }
}

void market(Tile& out,Geo g,int lod) {
    constexpr Mat red=lacquer(0xad3932), tile=steel(0x354850,.51f);
    marketGate(g.local({13.4f,0,0}),lod);
    for (int i=-1;i<=1;++i) {
        float eave= i<0?13.4f:i>0?16.7f:20.f;
        float peak=i?eave+5.4f:26.73f;
        float front=i?10:3;
        Geo hall=g.local({0,11.8f*i,0});
        solidBox(hall,{(front-14)*.5f,0,eave*.5f},{front+14,11.8f,eave},0x693e36);
        if (g.mesh.layout) {
            if (!i) continue;
            Geo stand=hall.local({front,0,0});
            for (float s : {-1.f,1.f}) stand.fixture({2.3f,.6f},3.94f,{1.06f,5*s,0});
            if (i<0) stand.fixture({1.47f,5.51f},1.075f,{.83f,1.59f,0});
            else {
                stand.fixture({1.08f,8.92f},1.195f,{1.33f,0,0});
                for (int j=-3;j<=3;++j) stand.fixture({.62f,.62f},.79f,{2.48f,j*1.14f,0});
            }
            continue;
        }
        for (float s : {-1.f,1.f}) {
            V3 a{-14.8f,6*s,eave}, b{front+1.2f,6*s,eave};
            V3 c{front+1.2f,0,peak}, d{-14.8f,0,peak};
            if (s>0) hall.quad(a,d,c,b,tile);
            else hall.quad(a,b,c,d,tile);
            chord(hall,b-Up*.22f,c-Up*.22f,.095f,amber);
            if (lod==2) continue;
            hall.beam(b,c,.34f,.31f,red);
            hall.beam(a,b,.24f,.46f,red);
            if (!lod) {
                for (int j=1;j<17;++j)
                    chord(hall,lerp(a,d,j/17.f),lerp(b,c,j/17.f),.095f,trim);
                for (float x=-13.5f;x<=front;x+=2.9f) {
                    hall.beam({x,5.7f*s,eave-1.8f},{x,5.96f*s,eave},.18f,.22f,red);
                    hall.box({x,5.88f*s,eave*.5f},{.18f,.14f,eave},tile);
                }
            }
        }
        hall.tri({front,-6,eave},{front,6,eave},{front,0,peak},0x8f5743);
        hall.tri({-14,6,eave},{-14,-6,eave},{-14,0,peak},0x8f5743);
        if (lod==2) continue;
        hall.beam({-14.6f,0,peak},{front+1.4f,0,peak},.56f,.54f,trim);
        Geo face=hall.local({front,0,0});
        for (int j=-5;j<=5;++j) {
            float h=(peak-eave)*(1-std::abs(j)/6.f);
            face.box({.13f,float(j),eave+h*.5f},{.3f,.18f,h},red);
        }
        for (float z=6.3f;z<eave-1;z+=3.3f) {
            pane(face,{.025f,0,z},10.8f,2.3f,blue);
            windows(face,{.052f,0,z},10.8f,1.83f,8,lod,unsigned(11*z)+i,ivory);
            face.box({.34f,0,z-1.25f},{.84f,11.6f,.22f},tile);
            if (!lod) railing(face,{.71f,-5.6f,z-1.14f},{.71f,5.6f,z-1.14f},10,red);
        }
        if (!i) {
            doors(face,{0,0,0},lod,red,9);
            for (float s : {-1.f,1.f})
                roomBay(face,{.04f,4.03f*s,2.01f},3.29f,3.48f,s>0?8:10,lod,red);
            lettering(face,{.06f,0,4.24f},"Counter open till 03:00",.51f);
            continue;
        }
        face.box({1.45f,0,4.35f},{3.3f,11.77f,.24f},tile);
        face.box({3,0,4.13f},{.2f,11.8f,.46f},red);
        pane(face,{.03f,0,1.98f},10.9f,3.94f,0x301d1b);
        if (i<0) {
            fishStall(face.local({0,1.59f,0}),lod);
            shutter(face.local({.03f,-3.07f,0}),2.33f,3.44f,lod);
            if (!lod) downlight(out,face,{1.66f,1.59f,4.12f},ice,6);
        }
        else {
            for (float s : {-1.f,1.f})
                roomBay(face,{.06f,s*2.16f,2.11f},4.21f,2.86f,s>0?8:6,lod,red);
            face.box({1.33f,0,.56f},{.89f,8.6f,1.12f},0x955539);
            face.box({1.33f,0,1.14f},{1.08f,8.92f,.11f},lacquer(0xe0af75));
            lettering(face,{3.12f,0,4.14f},"Three Ladles",.44f);
            if (!lod) {
                face.box({.51f,0,2.45f},{.22f,3.27f,.63f},iron);
                lettering(face,{.64f,0,2.44f},"Fish broth  $6",.33f);
                // An ivory tube ladle on a lacquer blade facing the market bend.
                Geo blade=face.local({1.61f,5.31f,6.84f},Pi*.5f);
                blade.box({0,0,0},{.24f,2.04f,3.56f},red);
                for (float z : {-1.4f,1.4f})
                    blade.box({0,1.31f,z},{.19f,.9f,.18f},iron);
                V3 bowl{.17f,-.26f,-.84f};
                blade.torus(bowl,{1,0,0},.49f,.067f,ivory,14,5);
                chord(blade,bowl+Up*.48f,{.17f,.51f,1.24f},.12f,ivory,6);
                for (int j=-3;j<=3;++j) {
                    face.tube({2.48f,j*1.14f,0},{2.48f,j*1.14f,.69f},.08f,iron,8);
                    face.tube({2.48f,j*1.14f,.69f},{2.48f,j*1.14f,.79f},.31f,red,12);
                    if (j==-2 || j==1 || j==2) {
                        V3 bowlBase{1.31f,j*1.14f,1.19f};
                        face.cone(bowlBase,bowlBase+Up*.16f,.079f,.18f,ivory,10);
                        face.tube(bowlBase+Up*.16f,bowlBase+Up*.166f,.157f,0x9d4a23,10);
                        for (float d : {-.017f,.017f})
                            chord(face,bowlBase+V3{-.085f,d,.17f},bowlBase+V3{.26f,d,.17f},.013f,iron);
                    }
                }
                downlight(out,face,{1,0,3.97f},ivory);
            }
        }
        for (float s : {-1.f,1.f}) {
            face.box({1.06f,5*s,1.97f},{2.3f,.6f,3.94f},red);
            pane(face,{2.22f,5*s,1.84f},.6f,.12f,lit(0x386989,.81f));
            if (!lod) {
                face.box({2.28f,5*s,2.37f},{.18f,.39f,.41f},trim);
                face.tube({2.36f,5*s,2.37f},{2.45f,5*s,2.37f},.128f,iron,8);
                face.box({2.37f,5*s,2.52f},{.23f,.32f,.048f},nickel);
                chord(face,{2.22f,5*s,2.55f},{2.22f,5*s,4.28f},.045f,trim);
            }
            if (!lod) for (int j=0;j<8;++j)
                face.box({.16f+.27f*j,4.66f*s,1.97f},{.08f,.12f,3.8f},0x722721);
        }
        for (int j=-4;j<=4;++j) {
            V3 p{2.62f,1.15f*j,3.32f};
            face.tube(p-Up*.4f,p+Up*.42f,.26f,i>0?ivory:lit(0xff6048,.65f),lod?5:10);
            if (lod) continue;
            chord(face,p+Up*.43f,p+Up*.96f,.042f,iron);
            for (float h : {-.4f,.4f})
                face.tube(p+Up*h,p+Up*(h+.07f),.27f,iron,10);
        }
    }
}

// Each fold rises toward the channel. Valley drains are paired with the
// structural columns, leaving the two ends of the concourse glazed.
float roofHeight(int i) { return 9+9.f*(16-i)/16+(i%2?3.56f:0.f); }

// The old car deck's repeater is on the west end, square to the garage.
// Its amber bars match the smaller clock still attached to the sealed ramp.
void sailingBoard(Geo end,int lod) {
    constexpr Mat phosphor=lit(0xffb456,4.4f), enamel=steel(0x244454);
    Geo board=end.local({.44f,-7.84f,5.61f});
    board.box({},{.55f,15.58f,5.72f},enamel);
    pane(board,{.29f,0,0},15.16f,5.32f,rubber(0x12191f));
    if (lod==2) {
        lettering(board,{.34f,0,-.4f},"00:40",4.6f,phosphor);
        return;
    }
    if (!lod) board.box({.36f,0,2.82f},{1.14f,15.71f,.19f},nickel);
    lettering(board,{.34f,0,1.98f},"SLIP 2   LAST SAILING",.96f,ivory);
    for (float s : {-1.f,1.f})
        pane(board,{.33f,6.48f*s,1.97f},1.23f,.085f,amber);
    for (int i=0;i<4;++i) {
        float y=5.42f-i*3.17f-(i>=2?1.33f:0);
        Geo digit=board.local({.33f,y,-.53f});
        if (!lod) {
            pane(digit,{},3,3.87f,steel(0x1c252a,.54f));
            pane(digit,{.01f,0,0},2.86f,3.75f,glass(0x101317));
        }
        // The third numeral is a four. Unlit segments retain their dark lenses.
        for (int j=-1;j<=1;++j) {
            bool on=(j==0)==(i==2);
            pane(digit,{.04f,0,j*1.55f},1.91f,.34f,on?phosphor:iron);
        }
        for (float side : {-1.f,1.f}) for (float row : {-1.f,1.f}) {
            bool on=i!=2 || side<0 || row>0;
            pane(digit,{.04f,1.06f*side,row*.78f},.36f,1.28f,on?phosphor:iron);
        }
    }
    for (float s : {-1.f,1.f}) {
        pane(board,{.37f,0,-.53f+s*.68f},.42f,.43f,phosphor);
        if (lod) continue;
        board.box({.28f,s*7.65f,0},{.26f,.14f,5.54f},nickel);
        for (int j=-2;j<=2;++j)
            board.tube({.38f,s*7.65f,1.21f*j},{.44f,s*7.65f,1.21f*j},.055f,iron,6);
    }
}

void waitingSeats(Geo g,int count,Mat seat) {
    float w=count*.69f;
    if (g.fixture({.61f,w},1.07f)) return;
    g.box({0,0,.34f},{.17f,w,.13f},iron);
    for (float s : {-1.f,1.f}) {
        float y=s*(w*.5f-.39f);
        g.box({0,y,.17f},{.42f,.1f,.34f},trim);
        g.box({0,y,.04f},{.61f,.22f,.08f},iron);
    }
    for (int i=0;i<count;++i) {
        float y=.69f*(i-.5f*(count-1));
        g.box({0,y,.45f},{.53f,.64f,.1f},seat);
        g.beam({-.21f,y,.44f},{-.34f,y,1.07f},.61f,.093f,seat);
        g.local({-.221f,y,.77f},0,.204f).box({},{.024f,.29f,.046f},iron);
    }
}

void arrivals(Tile& out,Geo end,int lod) {
    sailingBoard(end,lod);
    if (lod==2) return;
    Geo hall=end.local({0,7.84f,0});
    hall.box({.43f,0,5.36f},{.63f,15.48f,2.24f},steel(0x22475c));
    lettering(hall,{.77f,0,5.4f},"ARRIVALS",1.96f,ice);
    hall.box({1.48f,0,4.08f},{3.12f,15.62f,.32f},iron);
    pane(hall,{3.06f,0,4.08f},15.38f,.104f,teal);
    doors(hall,{0,0,0},lod,nickel,13);
    for (float s : {-1.f,1.f}) {
        roomBay(hall,{.05f,4.96f*s,1.95f},5.02f,2.81f,s>0?9:2,lod,trim);
        if (lod) continue;
        chord(hall,{0,6.96f*s,7.47f},{2.91f,6.96f*s,4.21f},.13f,nickel);
        hall.box({1.67f,4.24f*s,3.86f},{2.43f,.13f,.08f},ivory);
        waitingSeats(hall.local({1.18f,5.1f*s,0}),4,steel(0x457488));
    }
    if (lod) return;
    downlight(out,hall,{2.26f,0,3.85f},ivory);
    hall.box({.32f,0,3.6f},{.71f,7.5f,.64f},iron);
    lettering(hall,{.69f,0,3.63f},"SLIP 1   FOOT PASSENGERS",.47f);
    constexpr int offices[]={14,3,0,1};
    for (int i=0;i<4;++i) {
        float y=-13.72f+i*3.92f;
        roomBay(end,{.05f,y,1.37f},3.54f,2.27f,offices[i],lod,trim,1.72f);
    }
}

void ticketWindow(Geo booth) {
    constexpr Mat marine=steel(0x396478);
    solidBox(booth,{0,0,1.54f},{1.38f,3.78f,3.08f},marine);
    if (booth.mesh.layout) {
        booth.fixture({.88f,3.85f},1.145f,{1,0,0});
        for (float s : {-1.f,1.f}) {
            booth.fixture({3.98f,.1f},1.09f,{3.52f,1.43f*s,0});
            booth.fixture({.42f,.37f},1.3f,{5.56f,1.43f*s,0});
        }
        return;
    }
    roomBay(booth,{.71f,0,1.61f},3.28f,1.8f,3,0,iron);
    booth.box({1,0,1.09f},{.88f,3.85f,.11f},nickel);
    pane(booth,{.71f,0,2.81f},3.56f,.49f,iron);
    lettering(booth,{.73f,0,2.81f},"SLIP 1",.47f,ice);
    booth.box({.84f,0,.55f},{.43f,3.62f,1},marine);
    lettering(booth,{1.07f,0,.74f},"Foot passengers",.33f,ivory);
    booth.box({1.03f,0,2.44f},{.12f,3.44f,.065f},ivory);
    for (float s : {-1.f,1.f}) {
        booth.box({1.01f,.75f*s,1.81f},{.11f,.07f,1.34f},trim);
        booth.box({1.18f,s*1.14f,1.34f},{.19f,.36f,.41f},iron);
        pane(booth,{1.28f,s*1.14f,1.39f},.29f,.18f,teal);
        pane(booth,{1.28f,s*1.14f,1.21f},.26f,.037f,rubber());
        railing(booth,{1.53f,1.43f*s,0},{5.51f,1.43f*s,0},3);
        Geo reader=booth.local({5.56f,1.43f*s,0});
        reader.box({0,0,.54f},{.32f,.32f,1.08f},marine);
        reader.box({0,0,.11f},{.44f,.44f,.22f},iron);
        reader.box({0,0,1.17f},{.42f,.37f,.26f},nickel);
        pane(reader,{.22f,0,1.17f},.32f,.19f,iron);
        lettering(reader,{.23f,0,1.17f},"TAP",.125f,teal);
        reader.box({0,0,1.31f},{.37f,.32f,.032f},teal);
    }
}

void lifeRing(Geo g) {
    g.box({0,0,0},{.21f,1.26f,1.57f},steel(0x2c495b));
    g.box({.11f,0,.78f},{.53f,1.41f,.13f},trim);
    g.box({.28f,0,.69f},{.14f,1.14f,.067f},ivory);
    g.torus({.25f,0,.02f},{1,0,0},.43f,.112f,lit(0xf65830,.79f),24,7);
    for (int i=0;i<4;++i) {
        V2 r=dir((i+.5f)*Pi*.5f);
        V3 p{.25f,r.x*.43f,.02f+r.y*.43f},band{0,-r.y*.084f,r.x*.084f};
        g.tube(p-band,p+band,.12f,ivory,8,false);
        chord(g,p,{.08f,p.y,p.z},.063f,nickel);
    }
    lettering(g,{.12f,0,-.64f},"WAKEBELL",.146f,ice);
}

void passengerPier(Geo g,float height) {
    for (float z : {1.37f,3.87f,height-1.4f}) {
        g.tube({0,0,z-.054f},{0,0,z+.054f},.49f,iron,10,false);
        g.tube({.4f,0,z-.071f},{.4f,0,z+.071f},.161f,nickel,8,false);
    }
    for (float s : {-1.f,1.f}) {
        Geo lantern=g.local({0,.42f*s,2.63f},s*Pi*.5f);
        lantern.box({},{.19f,.37f,2.05f},iron);
        pane(lantern,{.11f,0,0},.18f,1.83f,lit(0x82deff,3.7f));
        for (float z : {-.72f,.72f}) pane(lantern,{.12f,0,z},.21f,.053f,nickel);
    }
}

void terminalRoof(Geo g,int lod) {
    constexpr Mat marine=steel(0x567f92), shell=steel(0xb4c2c7,.42f);
    solidBox(g,{-2,0,4.32f},{32,95,8.64f},blue);
    for (int j=0;j<16;++j) {
        float y=-48+6.f*j, h=roofHeight(j), k=roofHeight(j+1);
        if (g.mesh.layout) {
            for (float x : {-19.5f,18.5f}) {
                if (j==0 || j==15) g.fixture({.52f,.52f},h,{x,y+6*(j==0?.13f:.87f),0});
                if (j && j%2==0) {
                    g.fixture({1.1f,1.1f},1.3f,{x,y,0});
                    g.fixture({.6f,.6f},h,{x,y,0});
                }
            }
            continue;
        }
        V3 a{-20.8f,y,h},b{20.8f,y,h},c{20.8f,y+6,k},d{-20.8f,y+6,k};
        V3 drop=Up*.34f;
        g.quad(a,b,c,d,j%2?shell:trim);
        g.quad(a-drop,d-drop,c-drop,b-drop,iron);
        // Keep the blue edge of each fold as a single dimmer fascia at distance.
        g.quad(b-drop,c-drop,c,b,lod==2?lit(ice.color,.65f):nickel);
        g.quad(d-drop,a-drop,a,d,trim);
        if (j==0) g.quad(a-drop,b-drop,b,a,shell);
        if (j==15) {
            g.quad(c-drop,d-drop,d,c,shell);
            // Rooflights between the purlins follow the eight arrivals bays below.
            V3 span=unit(b-a),fall=unit(d-a);
            Geo lights=g.local(Frame{(a+c)*.5f-span*2,cross(span,fall),span,fall});
            lights.box({.06f,0,0},{.16f,31.36f,1.18f},iron);
            for (int i=-4;i<4;++i)
                pane(lights,{.16f,3.92f*(i+.5f),0},3.64f,.91f,lit(0xffcd94,.24f));
        }
        g.quad({14,y,8.64f},{14,y+6,8.64f},{14,y+6,k-.34f},{14,y,h-.34f},glass(0x385774));
        g.quad({-18,y+6,8.64f},{-18,y,8.64f},{-18,y,h-.34f},{-18,y+6,k-.34f},blue);
        if (lod==2) continue;
        if (j==0 || j==15) {
            float inset=j==0?.13f:.87f;
            for (float x : {-19.5f,18.5f}) {
                V3 foot{x,y+6*inset,0};
                chord(g,foot,foot+Up*(lerp(h,k,inset)-.24f),.52f,shell);
            }
        }
        chord(g,lerp(b,c,.01f)-drop,lerp(b,c,.99f)-drop,.135f,ice);
        chord(g,{14,y+.22f,8.6f},{14,y+.22f,h-.34f},.27f,nickel);
        for (float x : {-19.5f,18.5f}) {
            V3 foot{x,y,0};
            if (j && j%2==0) {
                for (float s : {-1.f,1.f})
                    chord(g,foot+Up*(h*.52f),{x,y+3*s,h+1.1f-.28f*s},.52f,shell);
                chord(g,foot,foot+Up*(h-.2f),.6f,shell);
                if (!lod) {
                    g.tube(foot,foot+Up*1.3f,.55f,stone,10);
                    g.tube(foot+V3{.4f,0,0},foot+V3{.4f,0,h-.22f},.13f,trim,8,false);
                    if (x>0 && y!=-12) passengerPier(g.local(foot),h);
                }
            }
            if (lod) continue;
            V3 start{x,y,h-.44f},end{x,y+6,k-.44f};
            if (j==0) start=lerp(start,end,.025f);
            if (j==15) end=lerp(start,end,.975f);
            chord(g,start,end,.29f,nickel);
            chord(g,start-Up*.97f,end-Up*.97f,.21f,nickel);
            for (int i=0;i<6;++i)
                chord(g,lerp(start,end,i/6.f)-Up*(i%2?.97f:0.f),
                      lerp(start,end,(i+1)/6.f)-Up*(i%2?0.f:.97f),.12f,trim);
        }
        if (j && j%2==0) g.box({0,y,h-.16f},{41.7f,.46f,.38f},marine);
        if (!lod) for (int i=1;i<5;++i)
            chord(g,lerp(a,d,i/5.f),lerp(b,c,i/5.f),.095f,nickel);
    }
}

void terminalEnds(Tile& out,Geo g,int lod) {
    for (float s : {-1.f,1.f}) {
        Geo end=g.local({-2,47.5f*s,0},s*Pi*.5f);
        float h=roofHeight(s>0?16:0)-.34f;
        pane(end,{0,0,(8.64f+h)*.5f},32,h-8.64f,blue);
        pane(end,{.05f,0,6.85f},31,1.44f,lit(0xffcd94,.57f));
        if (s>0) arrivals(out,end,lod);
        if (lod==2) continue;
        for (int i=-4;i<=4;++i) {
            float sill=(s>0 && i>0 && i<4)?4.2f:0;
            end.box({.13f,3.92f*i,(h+sill)*.5f},{.34f,.31f,h-sill},steel(0xb4c2c7,.42f));
        }
        if (s<0) lettering(end,{.34f,0,12.35f},"WAKEBELL",2.45f,ice);
    }
}

void concourse(Tile& out,Geo g,int lod) {
    constexpr Mat marine=steel(0x567f92);
    if (lod==2) {
        for (float s : {-1.f,1.f}) {
            Geo face=g.local({s>0?14.f:-18.f,0,0},s>0?0:Pi);
            pane(face,{.03f,0,6.5f},94,2.8f,lit(0xffdbaf,.51f));
        }
        return;
    }
    for (int i=-4;i<4;++i) {
        float y=12*i+6.f;
        for (float x : {14.f,-18.f}) {
            Geo face=g.local({x,y,0},x>0?0:Pi);
            if (x<0) pane(face,{.03f,0,6.5f},11.82f,2.8f,lit(0xffdbaf,.51f));
            pane(face,{.04f,0,4.53f},11.97f,.97f,marine);
            for (int j=-2;j<2;++j) {
                float offset=3.f*j+.16f;
                float bottom=x>0 && j==0?4.f:0.f;
                if (x>0) {
                    constexpr int gallery[]={3,2,7,0,13,3,1,14};
                    int room=gallery[(4*(i+4)+j+2+(i+4)/2)%8];
                    face.interior({.03f,offset+1.45f,6.5f},-read,room,2.82f,2.8f,room==1?1.21f:2.18f);
                }
                if (!lod) face.box({.12f,offset,(bottom+8.64f)*.5f},{.24f,.16f,8.64f-bottom},nickel);
                else pane(face,{.06f,offset,(bottom+8.64f)*.5f},.21f,8.64f-bottom,nickel);
            }
        }
        if (i==-1) continue;
        Geo bay=g.local({14,y,0});
        // Service end to arrivals, with the two ticket windows opening
        // directly on the queue lanes beside the waiting rooms.
        constexpr int rooms[][3]={{1,14,3},{14,3,3},{3,1,0},{},{2,7,13},{7,13,2},{13,2,3},{2,9,7}};
        const auto& row=rooms[i+4];
        if (i==-4 || i==0 || i==1 || i==3) doors(bay,{},lod,nickel,row[1]);
        else roomBay(bay,{.04f,0,1.96f},5.27f,3.27f,row[1],lod,marine);
        if (lod) continue;
        for (float s : {-1.f,1.f}) {
            if (s>0 && (i==2 || i==-3)) continue;
            roomBay(bay,{.04f,s*4.54f,1.99f},2.52f,2.86f,row[s>0?2:0],lod,trim,s>0?2.25f:1.5f);
        }
        if (i==1 || i==3 || i==-2) waitingSeats(bay.local({1.37f,-4.44f,0}),3,marine);
        if (i%2==0 || i==3) downlight(out,g,{17,y,4.2f},ivory);
        bay.box({2.1f,0,4.23f},{.16f,9.9f,.09f},i<0?ice:ivory);
        if (i==0 || i==3) {
            bay.box({3.32f,0,3.69f},{.26f,8.76f,1.13f},iron);
            lettering(bay,{3.47f,0,3.69f},i?"ARRIVALS":"SLIP 1",.86f,ice);
        }
    }
}

void terminal(Tile& out,Geo g,int lod) {
    constexpr Mat marine=steel(0x567f92);
    terminalRoof(g,lod);
    if (!g.mesh.layout) {
        terminalEnds(out,g,lod);
        concourse(out,g,lod);
    }
    solidBox(g,{17.32f,-9,4.94f},{6.65f,6,9.88f},marine);
    g.roof({16,0,4.43f},{5,94,.86f}); // With its brackets and lamps.
    g.roof({18.76f,18,6.35f},{.78f,29,3.1f});
    for (float y : {6.f,42.f}) g.roof({17.32f,y,3.69f},{.26f,8.76f,1.13f});
    g.roof({14.2f,0,2},{.4f,94,4}); // Frames, sills and door lamps.
    if (!lod) for (float y : {-30.f,30.f}) ticketWindow(g.local({14.72f,y+3.6f,0}));
    if (g.mesh.layout) {
        for (float y : {-18.f,18.f,42.f}) waitingSeats(g.local({15.37f,y-4.44f,0}),3,marine);
        Geo end=g.local({-2,47.5f,0},Pi*.5f),hall=end.local({0,7.84f,0});
        end.roof({.41f,0,5.61f},{.82f,31.4f,5.72f}); // Sailing board and signs.
        end.roof({.2f,0,1.4f},{.4f,31.4f,2.8f});
        hall.roof({1.48f,0,4.08f},{3.12f,15.62f,.32f});
        for (float s : {-1.f,1.f}) waitingSeats(hall.local({1.18f,5.1f*s,0}),4,marine);
        return;
    }
    if (lod==2) return;
    g.box({16,0,4.56f},{5,94,.61f},marine);
    pane(g,{18.54f,19,4.51f},43,.085f,ivory);
    g.box({18.76f,18,6.35f},{.78f,29,3.1f},steel(0x305065));
    lettering(g,{19.2f,16,6.35f},"Wakebell Ferries",2.23f,lit(0xa4e4ff,3.1f));
    pane(g,{20.68f,-9,8.08f},5.7f,3.3f,blue);
    lettering(g,{20.72f,-9,5.21f},"SLIP 2",1.1f);
    pane(g,{20.68f,-9,2.22f},5.33f,4.44f,stone);
    if (lod) return;
    for (float y : {-36.f,36.f}) lifeRing(g.local({19.1f,y,2.48f}));
    for (float y : {-42.f,-30.f,-18.f,6.f,18.f,30.f,42.f}) {
        for (float s : {-1.f,1.f}) {
            float support=y+3.5f*s;
            g.box({16.17f,support,4.14f},{4.46f,.15f,.27f},trim);
            chord(g,{14,support,3.31f},{15.71f,support,4.13f},.107f,nickel);
        }
    }
    // The passenger canopy carries on past the closed vehicle bay.
    g.box({18.47f,-29.3f,4.53f},{.19f,34,.71f},iron);
    pane(g,{18.59f,-29.3f,4.51f},33.8f,.091f,teal);
    for (float y : {4.f,32.f})
        g.box({18.65f,y,6.32f},{.49f,.21f,3.93f},trim);
    for (float z : {4.93f,7.79f}) pane(g,{19.17f,18,z},28.46f,.065f,teal);
    for (int i=-2;i<=2;++i)
        pane(g,{20.71f,-9.f+i,8.08f},.08f,3.32f,trim);
    for (int i=0;i<6;++i) pane(g,{20.71f,-9,.37f+i*.69f},5.33f,.035f,iron);
    Geo bell=g.local({19.23f,30,6.41f});
    bell.cone({0,0,-.62f},{0,0,.56f},.87f,.48f,ice,12);
    bell.tube({0,0,-.76f},{0,0,-.57f},1.06f,ice,12);
    bell.ellipsoid({0,0,-.82f},{.24f,.24f,.24f},nickel,10,6);
}

void soundingDish(Geo g,int lod) {
    // Two skins close around a parabolic reflector. The fork pivots just
    // behind the vertex and the feed sits at its focal point.
    int n=lod==2?12:lod?16:24, rings=lod==2?1:lod?2:4;
    auto bowl=[&](int j,int i) {
        float r=7.f*j/rings;
        V2 p=dir(Tau*(i%n)/n)*r;
        return V3{r*r/24.f,p.x,p.y};
    };
    constexpr Mat enamel{0xe6edf4,.36f,.22f};
    constexpr V3 back{-.31f,0,0};
    // Share each front/back vertex pair between sectors. The analytic normals
    // keep the sun reflection continuous as the reflector turns.
    const auto center=g.vertex({},{1,0,0},{},enamel);
    g.vertex(back,{-1,0,0},{},trim);
    for (int j=1;j<=rings;++j) {
        for (int i=0;i<n;++i) {
            V3 p=bowl(j,i),normal{1,-p.y/12,-p.z/12};
            g.vertex(p,normal,{},enamel);
            g.vertex(p+back,-normal,{},trim);
        }
        for (int i=0;i<n;++i) {
            auto a=center+2*((j-1)*n+i+1),b=i+1==n?a-2*(n-1):a+2;
            auto c=j==1?center:b-2*n;
            g.face(a,b,c);
            g.face(c+1,b+1,a+1);
            if (j==1) continue;
            auto d=a-2*n;
            g.face(a,c,d);
            g.face(d+1,c+1,a+1);
        }
    }
    for (int i=0;i<n;++i) {
        V3 a=bowl(rings,i),b=bowl(rings,i+1);
        g.quad(b,a,a+back,b+back,nickel);
        if (!lod && i%3==0) for (int j=1;j<=rings;++j)
            chord(g,bowl(j-1,i)+back,bowl(j,i)+back,.14f,nickel);
    }
    if (lod==2) return;
    for (int i=0;i<4;++i)
        chord(g,bowl(rings,i*n/4),{6,0,0},.15f,iron);
    g.tube({5.46f,0,0},{6.39f,0,0},.47f,iron,lod?6:12);
    if (!lod) {
        g.cone({5,0,0},{5.68f,0,0},.72f,.32f,trim);
        g.tube({-1.49f,0,0},{-.25f,0,0},1.42f,iron,16);
    }
}

void gateRam(Geo g,int lod) {
    constexpr Mat rod=steel(0xbec7c5,.18f), barrel=steel(0x955340);
    solidBox(g,{0,0,.57f},{2.41f,1.89f,1.14f},stone);
    solidBox(g,{0,0,1.21f},{2.51f,1.94f,.2f},iron);
    if (g.mesh.layout) return;
    g.tube({0,0,1.3f},{0,0,4.14f},.57f,barrel,lod?8:16,false);
    g.tube({0,0,4.14f},{0,0,7.21f},.31f,rod,lod?8:16,false);
    g.box({0,0,7.24f},{1.21f,1.51f,.84f},iron);
    if (lod) return;
    for (float z : {1.42f,3.93f,4.15f}) {
        g.tube({0,0,z-.11f},{0,0,z+.11f},.71f,trim,16);
        for (int j=0;j<10;++j) {
            V2 v=dir(Tau*j/10)*.635f;
            g.tube({v,z+.11f},{v,z+.17f},.048f,iron,6);
        }
    }
    for (float y : {-.84f,.84f}) {
        g.box({0,y,4.54f},{.53f,.12f,6.49f},trim);
        for (int j=0;j<=23;++j)
            pane(g,{.28f,y,1.56f+j*.25f},.12f,j%4?.04f:.12f,j%4?iron:ivory);
        chord(g,{.25f,y,1.29f},{.25f,y,3.46f},.091f,iron,8);
        chord(g,{.25f,y,3.46f},{.25f,0,3.46f},.091f,iron,8);
    }
    g.tube({.55f,0,7.24f},{.75f,0,7.24f},.35f,nickel,12);
    g.box({.49f,0,7.79f},{.38f,.81f,.27f},iron);
    pane(g,{.69f,0,7.79f},.62f,.16f,amber);
}

constexpr V3 towerFoot{-7,-9,0};
constexpr V3 windingBeam{10.24f,0,14.46f};

void soundingTower(Geo shaft,int n,int lod) {
    constexpr float radius=5.7f;
    if (shaft.mesh.layout) {
        shaftFoot(shaft,radius,n);
        for (float y : {-1.f,1.f}) shaft.fixture({.37f,.37f},4,{5.8f,y,0});
        return;
    }
    shaft.cone({0,0,0},{0,0,30},radius,3.74f,stone,n,false);
    shaft.cone({0,0,29.8f},{0,0,32},3.82f,6.7f,trim,n,false);
    shaft.tube({0,0,32},{0,0,35.6f},6.1f,lod==2?lit(0xc3e0fc,.26f):glass(0x244351),n,false);
    shaft.tube({0,0,35.55f},{0,0,36},7,stone,n);
    shaft.tube({0,0,36},{0,0,37.4f},2.31f,iron,lod==2?6:n);
}

void inlandWatch(Geo shaft,double time,int lod) {
    // Local +X looks inland. The opposing stop looks out past the seawall.
    Geo mount=shaft.local({},lerp(-.32f,-2.94f,travel(time,42,9)));
    for (float s : {-1.f,1.f}) {
        chord(mount,{0,1.5f*s,37},{0,2.4f*s,42},.96f,nickel,lod==2?3:4);
        if (lod<2) mount.tube({0,1.85f*s,42},{0,3*s,42},.81f,trim,lod?6:12);
    }
    mount.tube({0,-2.43f,42},{0,2.43f,42},.63f,iron,lod==2?4:lod?6:12,false);
    soundingDish(mount.local({.73f,0,42.25f},0,.38f),lod);
}

void windingFrame(Geo beam,int lod) {
    // The inspection rail bridges the two ram heads. Leave the gate leaf down.
    beam.box({},{.48f,15.42f,.86f},iron);
    for (float s : {-1.f,1.f}) {
        Geo pier=beam.local({0,6.96f*s,0});
        if (lod==2) {
            chord(pier,{0,0,-14.46f},{},.86f,trim,3);
            continue;
        }
        pier.box({0,0,-3.5f},{.4f,.67f,6.8f},trim);
        pier.box({0,0,-6.7f},{1.12f,1.34f,.29f},iron);
        chord(pier,{0,0,-2.64f},{0,-2.34f*s,-.22f},.33f,nickel);
        beam.box({0,0,s*.455f},{1.14f,15.66f,.15f},trim);
        if (lod) continue;
        for (float q : {-1.f,1.f}) {
            pier.box({q*.32f,0,-3.52f},{.15f,.98f,6.71f},iron);
            for (int j=0;j<4;++j)
                pier.box({0,0,-1.17f-1.56f*j+q*.15f},{.89f,1.03f,.09f},nickel);
        }
        pier.box({.47f,0,-.03f},{.18f,1.2f,1.49f},iron);
        for (int j=-1;j<=1;++j) pane(pier,{.57f,0,.33f*j},.93f,.135f,0xe6bb61);
        pier.box({.21f,0,-.88f},{.78f,.8f,.3f},trim);
        pane(pier,{.61f,0,-.89f},.62f,.16f,ivory);
    }
}

void inspectionTrolley(Geo beam,double time,bool close) {
    constexpr Mat ochre{0xe7a441,.38f,.45f};
    Geo cart=beam.local({0,lerp(-3.68f,3.68f,travel(time+4,27,10)),0});
    cart.box({0,0,-.79f},{1.53f,1.91f,.45f},ochre);
    for (float q : {-1.f,1.f}) {
        cart.box({q*.67f,0,-.26f},{.16f,1.66f,.83f},ochre);
        if (close) for (float s : {-1.f,1.f})
            cart.tube({q*.28f,s*.56f,-.14f},{q*.82f,s*.56f,-.14f},.24f,iron,8);
    }
    pane(cart,{.78f,0,-.79f},1.41f,.17f,ivory);
    for (float s : {-1.f,1.f}) chord(cart,{0,s*.49f,-.95f},{0,s*.49f,-2.39f},.074f,nickel);
    cart.box({0,0,-2.38f},{.89f,1.24f,.69f},ochre);
    if (!close) return;
    cart.tube({.44f,0,-2.38f},{.71f,0,-2.38f},.29f,iron,10);
    cart.tube({.71f,0,-2.38f},{.74f,0,-2.38f},.21f,blue,10);
    for (float s : {-1.f,1.f}) pane(cart,{.46f,.46f*s,-2.38f},.13f,.37f,ice);
}

void soundingGate(Tile& out,Geo g,int lod) {
    constexpr Mat oxide=steel(0x884d3a,.6f);
    Geo shaft=g.local(towerFoot);
    int n=lod==2?8:lod?12:24;
    soundingTower(shaft,n,lod);
    if (!g.mesh.layout) windingFrame(g.local(windingBeam),lod);
    solidBox(g,{8,0,3.26f},{2.24f,17,6.52f},oxide);
    for (float s : {-1.f,1.f}) {
        Geo shed=g.local({8,15.5f*s,0});
        float h=s<0?8:10;
        solidBox(shed,{0,0,h*.5f},{14,15,h},oxide);
        if (!g.mesh.layout) shed.box({0,0,h+.22f},{14.8f,15.86f,.44f},trim);
        if (lod==2) continue;
        solidBox(shed,{0,0,.57f},{14.21f,15.4f,1.14f},stone);
        if (g.mesh.layout) {
            for (float q : {-1.f,1.f}) shed.fixture({1.06f,1.51f},1.7f,{7.43f,5.93f*q,0});
            continue;
        }
        shutter(shed.local({7.11f,0,0}),8,5,lod);
        lettering(shed,{7.2f,0,6.49f},s<0?"SHED 6":"Winchwick Marine",1.22f);
        Geo side=shed.local({0,s*7.5f,0},s*Pi*.5f);
        lettering(side,{.07f,0,h*.54f},s<0?"06":"07",4.25f,0xd5cfbb);
        for (float q : {-1.f,1.f})
            roomBay(side,{.06f,4.71f*q,3.28f},3.72f,2.61f,q<0?14:1,lod,iron,2.26f);
        if (lod) continue;
        for (float q : {-1.f,1.f}) {
            Geo jamb=shed.local({7.15f,5.93f*q,0});
            jamb.box({.28f,0,.85f},{1.06f,1.51f,1.7f},stone);
            jamb.box({.31f,0,2.41f},{.75f,1.22f,1.52f},iron);
            pane(jamb,{.7f,0,2.48f},1.05f,1.23f,trim);
            for (int j=0;j<5;++j) pane(jamb,{.72f,0,2.12f+j*.097f},.67f,.043f,iron);
            pane(jamb,{.73f,.27f,2.86f},.23f,.12f,amber);
            chord(jamb,{.23f,0,3.12f},{.23f,0,5.46f},.085f,iron,8);
            jamb.box({.62f,0,5.42f},{1.63f,.31f,.33f},trim);
            pane(jamb,{.82f,0,1.23f},1.51f,.28f,0x464b47);
        }
        for (float z : {5.44f,5.72f})
            shed.box({8.42f,0,z},{.48f,12.84f,.081f},nickel);
        shed.box({8.42f,0,5.58f},{.09f,12.75f,.23f},iron);
        Geo hoist=shed.local({8.42f,3.23f*s,5.31f});
        hoist.box({},{.79f,1.34f,.44f},steel(0xb4803e));
        for (float y : {-.33f,.33f}) chord(hoist,{0,y,0},{0,y,-1.19f},.052f,iron);
        hoist.tube({-.27f,0,-1.23f},{.27f,0,-1.23f},.36f,trim,12);
        hoist.torus({0,0,-1.72f},{1,0,0},.21f,.061f,nickel,12,5);
        for (int j=0;j<15;++j)
            shed.box({0,-7.f+j,h-.52f},{14.5f,.12f,1.34f},steel(0x633828));
        for (float y : {-5.f,5.f}) {
            shed.box({7.86f,y,5.5f},{2.3f,.26f,.38f},iron);
            downlight(out,shed,{8.74f,y,5.23f},ice);
            shed.tube({6,y,h+.44f},{6,y,h+1.19f},.86f,iron,12);
        }
        for (int j=-4;j<=4;++j)
            shed.box({.83f,j*1.33f,h+.48f},{9,.068f,.1f},nickel);
    }
    if (lod==2) return;
    for (float s : {-1.f,1.f}) gateRam(g.local({10.24f,6.96f*s,0}),lod);
    if (g.mesh.layout) {
        for (int i=-3;i<=3;++i) g.fixture({.42f,.23f},6.45f,{9.23f,2.25f*i,-.025f});
        return;
    }
    g.box({10.24f,0,7.27f},{.8f,13.96f,.72f},iron);
    if (!lod) {
        serviceCovers(g,Zone::Breakwater);
        g.box({9.03f,0,6.59f},{2.1f,13.62f,.24f},trim);
        railing(g,{8.14f,-6.67f,6.7f},{8.14f,6.67f,6.7f},9);
        for (int j=-2;j<=2;++j) {
            g.box({10.46f,2.25f*j,7.16f},{.46f,1.17f,.28f},ice);
            for (float s : {-1.f,1.f})
                chord(g,{9.37f,2.25f*j,.31f},{9.37f,2.25f*j+s*1.11f,2.49f},.13f,trim);
        }
        downlight(out,g,{10.29f,0,6.81f},ice,9);
    }
    g.box({9.53f,0,3.68f},{.3f,13.7f,2.13f},iron);
    lettering(g,{9.72f,0,3.68f},"SOUNDING GATE",1.21f);
    for (int i=-3;i<=3;++i)
        g.box({9.23f,2.25f*i,3.2f},{.42f,.23f,6.45f},iron);
    for (int i=0;i<n;++i) {
        float a=Tau*i/n;
        Geo window=shaft.local({dir(a+Pi/n)*(6.1f*std::cos(Pi/n)+.04f),33.8f},a+Pi/n);
        pane(window,{0,0,0},12.2f*std::sin(Pi/n)-.23f,2.44f,i%5?lit(0xc3e0fc,.52f):blue);
        V3 rail{dir(a)*6.69f,36}, next{dir(a+Tau/n)*6.69f,36};
        chord(shaft,rail,rail+Up*1.08f,.1f,nickel);
        chord(shaft,rail+Up*1.05f,next+Up*1.05f,.09f,nickel);
        if (!lod) chord(shaft,rail+Up*.54f,next+Up*.54f,.07f,nickel);
    }
    for (float y : {-1.f,1.f}) {
        chord(shaft,{5.8f,y,0},{3.92f,y,30},.37f,iron);
        if (!lod) for (int j=1;j<30;++j)
            shaft.box({5.8f-j*.061f,y,float(j)},{.76f,.73f,.11f},nickel);
    }
    if (!lod) {
        for (int i=1;i<=7;++i)
            shaft.tube({0,0,i*4.f},{0,0,i*4.f+.13f},5.76f-i*.26f,trim,24,false);
        shaft.torus({0,0,37},Up,2.32f,.15f,oxide,24,6);
    }
}

constexpr Mat cranePaint{0xd5a133,.38f,.48f};
void crane(Geo g,int index,int lod) {
    bool raised=index==0;
    float deck=raised?33.f:index>0?29.f:25.f;
    V3 heel{0,8,deck}, toe{0,raised?25.f:45.f,raised?70.95f:deck};
    V3 top{0,1,deck+23}, ballast{0,-32,deck};
    for (float s : {-1.f,1.f}) {
        for (float q : {-1.f,1.f}) {
            V3 foot{8*s,-4+14*q,.48f}, crown{3.4f*s,-4+12*q,deck};
            if (!g.mesh.layout) chord(g,foot,crown,2.16f,cranePaint,lod==2?3:4);
            if (lod==2) continue;
            solidBox(g,foot+Up*.58f,{5.9f,2.84f,1.78f},iron);
            solidBox(g,foot+Up*1.68f,{5.8f,2.86f,.53f},cranePaint);
            if (g.mesh.layout || lod) continue;
            for (float x : {-1.98f,0.f,1.98f}) {
                V3 p=foot+V3{x,0,.35f};
                g.tube(p-read*1.5f,p+read*1.5f,.65f,trim,9);
            }
            for (float z : {.13f,.19f,.25f})
                chord(g,lerp(foot,crown,z),lerp(foot,crown,z+.026f),2.29f,iron);
            chord(g,lerp(foot,crown,.54f),{s*3.4f,-4,deck},.94f,cranePaint);
        }
        // The lower tie is a four-sided tube with one corner pointing down.
        if (g.fixture({.88f,28},1.24f,{8*s,-4,1.38f})) continue;
        chord(g,{3.4f*s,-16,deck},top+V3{s,0,0},1.33f,cranePaint,3);
        chord(g,{3.4f*s,8,deck},top+V3{s,0,0},1.33f,cranePaint,3);
    }
    if (g.mesh.layout) return;
    g.box({0,-12,deck},{8.8f,40,2.6f},cranePaint);
    g.box({0,-28,deck+2},{9.34f,12,6.24f},steel(0xadb4ad));
    g.beam(heel,toe,6.5f,1.86f,cranePaint);
    g.box(top,{4,3,1.28f},cranePaint);
    g.box(top+Up*.8f,{1,1,.41f},lit(0xff3828,3));
    // Paired work lights wrap under the nose so the lifted boom still lights the berth.
    Geo nose=g.local(toe,Pi*.5f,std::atan2(toe.z-heel.z,toe.y-heel.y));
    for (float y : {-2.2f,2.2f}) {
        if (lod<2) nose.box({-.43f,y,-.57f},{.98f,1.62f,.88f},iron);
        pane(nose,{.075f,y,-.62f},1.34f,.62f,amber);
        nose.quad({-.76f,y-.67f,-1.025f},{-.76f,y+.67f,-1.025f},
                  {0,y+.67f,-1.025f},{0,y-.67f,-1.025f},amber);
    }
    if (lod==2) {
        chord(g,top,ballast,.55f,iron,3);
        chord(g,top,toe,.55f,iron,3);
        return;
    }
    for (float s : {-1.f,1.f}) {
        V3 apex=top+V3{s,0,0};
        chord(g,apex,ballast+V3{3*s,0,0},.42f,iron);
        for (float t : {.58f,.97f})
            chord(g,apex,lerp(heel,toe,t)+V3{2.7f*s,0,0},.24f,iron);
        g.box({0,-4+12*s,deck-1.38f},{9,2.86f,1.2f},cranePaint);
        g.box({0,-4+12*s,deck-2.06f},{3.1f,1.23f,.32f},amber);
        Geo cabin=g.local({4.7f*s,-28,deck+2},s>0?0:Pi);
        pane(cabin,{.03f,0,.32f},10,1.9f,blue);
        windows(cabin,{.07f,0,.32f},10,1.7f,5,lod,42+index,ivory);
        if (!lod) railing(g,{s*4.22f,-21,deck+1.3f},{s*4.22f,8,deck+1.3f},12);
    }
    // A trolley parks behind the hinge on the raised unit.
    float y=raised?1.f:24.f+index*8;
    g.box({0,y,deck-2.1f},{5.8f,4.7f,1.9f},iron);
    g.box({3.3f,y,deck-3.76f},{2.87f,3.3f,2.74f},cranePaint);
    g.box({3.3f,y,deck-3.52f},{3.02f,3.47f,1.37f},blue);
    float hoist=raised?deck-6:9+index*2.f;
    g.box({0,y,hoist},{11.7f,2.53f,.86f},cranePaint);
    for (float s : {-1.f,1.f}) {
        for (float q : {-1.f,1.f})
            chord(g,{s*2,y+q,deck-3},{s*4.79f,y+q,hoist},.12f,iron);
        chord(g,{8*s,-18,2},{8*s,10,2},.88f,cranePaint);
    }
    if (lod) return;
    V3 rise=unit(cross(V3{1,0,0},toe-heel))*2.27f;
    for (float s : {-1.f,1.f}) {
        V3 a=heel+V3{3.02f*s,0,0},b=toe+V3{3.02f*s,0,0};
        chord(g,a+rise,b+rise,.35f,cranePaint);
        for (int j=0;j<16;++j)
            chord(g,lerp(a,b,j/16.f)+rise*(j%2),lerp(a,b,(j+1)/16.f)+rise*(1-j%2),.23f,cranePaint);
        for (int j=0;j<3;++j)
            g.box({s*(2.2f+j*1.2f),y,hoist},{.54f,2.56f,.9f},iron);
    }
    for (int i=0;i<6;++i)
        g.box({0,-32+i*1.62f,deck+5.18f},{7.84f,.38f,.36f},trim);
    lettering(g.local({0,0,0},Pi*.5f),{9.48f,0,deck-1.32f},"RIMEHOOK",.97f,iron);
}

void coldDock(Geo g,int lod) {
    constexpr Mat yellow=steel(0xd5a133), hose=rubber(0x2e4450);
    for (float s : {-1.f,1.f}) {
        g.box({.42f,3.55f*s,2.57f},{.71f,.42f,5.13f},hose);
        pane(g,{.79f,3.55f*s,2.24f},.18f,2.6f,yellow);
    }
    g.box({.39f,0,5.31f},{.74f,7.62f,.44f},hose);
    if (lod) return;
    for (float s : {-1.f,1.f}) {
        Geo socket=g.local({.13f,s*4.07f,1.7f});
        socket.box({},{.47f,.54f,1.16f},trim);
        pane(socket,{.25f,0,.31f},.36f,.13f,teal);
        socket.tube({.23f,0,-.1f},{.47f,0,-.1f},.19f,yellow,10);
        socket.tube({.47f,0,-.1f},{.61f,0,-.1f},.12f,hose,8);
        auto cable=[&](int i) {
            float t=i*.1f;
            return V3{.63f-.49f*t,.31f*s*t,-.1f-4.52f*t*(1-t)-.14f*t};
        };
        for (int j=0;j<10;++j) chord(socket,cable(j),cable(j+1),.068f,hose,7);
        socket.box({.091f,s*.31f,-.24f},{.18f,.11f,.32f},iron);
        for (int j=0;j<6;++j)
            pane(g,{.8f,s*3.55f,1.17f+j*.4f},.2f,.16f,hose);
    }
}

void lift(Tile& out,Geo g,int lod) {
    if (!g.mesh.layout) for (float y : {-18.f,10.f}) {
        g.box({0,y,.13f},{77,.46f,.26f},iron);
        if (!lod) for (int j=-19;j<=19;++j)
            g.box({2.f*j,y,.09f},{.33f,2.14f,.18f},stone);
    }
    for (int i=-1;i<=1;++i) crane(g.local({25.f*i,0,0}),i,lod);
    Geo store=g.local({30,-35,0});
    solidBox(store,{0,0,5.75f},{16,23,11.5f},0xc9c9bc);
    if (g.mesh.layout) {
        for (float y : {-5.f,5.f}) for (float s : {-1.f,1.f})
            store.fixture({.71f,.42f},5.13f,{8.42f,y+3.55f*s,0});
        for (float s : {-1.f,1.f}) store.fixture({7.04f,.92f},.46f,{3.63f*s,-11.85f,.95f});
        return;
    }
    if (lod==2) return;
    store.box({0,0,10},{16.35f,23.47f,2.16f},iron);
    lettering(store,{8.26f,0,9.96f},"Rimehook Ice",1.5f);
    for (float y : {-5.f,5.f}) {
        shutter(store.local({8,y,0}),6,5,lod);
        coldDock(store.local({8,y,0}),lod);
        if (!lod) {
            store.box({8.38f,y,5.85f},{1.16f,7.89f,.21f},iron);
            downlight(out,store,{8.68f,y,5.68f},amber);
        }
    }
    Geo iceHouse=store.local({0,-11.5f,0},-Pi*.5f);
    lettering(iceHouse,{.26f,0,9.97f},"FLAKE ICE",1.66f,ice);
    for (float s : {-1.f,1.f}) {
        roomBay(iceHouse,{.05f,3.63f*s,3.23f},6.74f,3.68f,s>0?10:14,lod,iron);
        if (lod) continue;
        iceHouse.box({.35f,3.63f*s,1.18f},{.92f,7.04f,.46f},stone);
        iceHouse.box({.31f,3.63f*s,5.25f},{1.2f,7.04f,.34f},trim);
        pane(iceHouse,{.93f,3.63f*s,5.25f},6.48f,.072f,ice);
        for (int j=-1;j<=1;++j)
            iceHouse.box({.36f,3.63f*s+j*1.69f,3.23f},{.13f,.086f,3.72f},trim);
    }
    if (!lod) {
        lettering(store,{8.22f,5,2.47f},"EMPTY BINS - BAY 4",.43f);
        lettering(store,{8.22f,-5,2.47f},"ICE DISPATCH",.46f);
        for (float z : {6.63f,7.43f}) {
            store.tube({8.45f,-11,z},{8.45f,11,z},.22f,nickel,12);
            for (int j=-5;j<=5;++j) {
                store.box({8.16f,2.f*j,z},{.52f,.12f,.61f},iron);
                store.tube({8.45f,2.f*j-.05f,z},{8.45f,2.f*j+.05f,z},.28f,iron,10);
            }
        }
        for (float y=-11;y<=11;++y)
            store.box({0,y,7.28f},{16.14f,.072f,3.13f},trim);
    }
}

void orbit(Geo g,int lod) {
    constexpr float radius=4.84f;
    int sides=lod==2?6:lod?10:16;
    if (g.mesh.layout) {
        shaftFoot(g,radius,sides);
        for (int i=0;i<8;++i) g.fixture({.37f,.37f},4,{dir(Tau*i/8)*4.9f,0});
        return;
    }
    Geo ring=g.local({0,0,76},-.23f,.62f);
    int n=lod==2?18:lod?30:60;
    auto at=[&](int i,float x,float r) {
        V2 a=dir(Tau*i/n)*r;
        return V3{x,a.x,a.y};
    };
    for (int i=0;i<n;++i) {
        V3 a=at(i,.89f,21),b=at(i+1,.89f,21),c=at(i+1,.89f,19.48f),d=at(i,.89f,19.48f);
        V3 t{-1.78f,0,0};
        ring.quad(a,b,c,d,nickel);
        ring.quad(d+t,c+t,b+t,a+t,trim);
        ring.quad(b,a,a+t,b+t,nickel);
        ring.quad(d,c,c+t,d+t,teal);
        if (lod==2) continue;
        chord(ring,at(i,.99f,20.84f),at(i+1,.99f,20.84f),.21f,teal);
        if (!lod) {
            chord(ring,at(i,.8f,21.92f),at(i+1,.8f,21.92f),.14f,nickel);
            chord(ring,a,at(i,.8f,21.92f),.12f,nickel);
            chord(ring,at(i,.91f,20),at(i+1,.91f,20.84f),.13f,trim);
        }
    }
    for (int i=0;i<n;i+=n/3) {
        V3 tip=at(i,0,20);
        chord(ring,{},tip,1.04f,trim);
        if (lod<2) for (float s : {-1.f,1.f})
            chord(ring,V3{std::sin(.62f),0,std::cos(.62f)}*(s*5),tip,.35f,nickel);
    }
    g.cone({0,0,0},{0,0,76},radius,1.38f,0xd5dedc,sides,false);
    g.cone({0,0,76},{0,0,105},1.38f,.68f,trim,sides,false);
    g.tube({0,0,105},{0,0,113},.38f,nickel,sides,false);
    g.tube({0,0,113},{0,0,114},.67f,teal,sides);
    if (lod==2) return;
    for (float z : {32.f,52.f,76.f,102.f}) {
        float r=z>76?1.44f:5.4f-.045f*z;
        g.tube({0,0,z-.72f},{0,0,z+.72f},r,iron,sides);
        g.tube({0,0,z-.23f},{0,0,z+.23f},r+.15f,teal,sides,false);
    }
    if (!lod) for (int i=0;i<8;++i) {
        V2 d=dir(Tau*i/8);
        chord(g,{d*4.9f,0},{d*1.56f,76},.37f,nickel);
        g.tube({d*1.02f,102},{d*1.02f,108},.14f,trim,8);
    }
}

void buoyBench(Geo bay,int lod) {
    constexpr Mat casing=steel(0x86a5af), floatPaint=lacquer(0xd28835);
    roomBay(bay,{.06f,0,2.71f},5.52f,2.93f,12,lod,trim);
    bay.box({.76f,0,.69f},{1.52f,5.71f,1.38f},iron);
    bay.box({.78f,0,1.4f},{1.61f,5.94f,.13f},casing);
    if (lod) return;
    for (int i=-1;i<=1;++i) {
        float y=i*1.69f;
        Geo cradle=bay.local({.87f,y,1.46f});
        for (float s : {-1.f,1.f})
            cradle.box({0,.36f*s,.18f},{.92f,.12f,.36f},casing);
        if (i!=0) {
            cradle.cone({0,0,.04f},{0,0,.36f},.23f,.48f,floatPaint,14);
            cradle.cone({0,0,.36f},{0,0,.56f},.48f,.26f,floatPaint,14);
            cradle.tube({0,0,.53f},{0,0,.93f},.16f,iron,12);
            cradle.tube({0,0,.68f},{0,0,.79f},.17f,ice,12,false);
            chord(cradle,{0,0,.92f},{0,0,1.51f},.047f,nickel,6);
        }
        pane(bay,{1.54f,y,.78f},1.49f,.93f,casing);
        pane(bay,{1.56f,y,1.09f},.59f,.072f,iron);
        pane(bay,{1.56f,y+.52f,.51f},.13f,.09f,i?teal:amber);
    }
    for (float s : {-1.f,1.f})
        bay.box({.47f,2.76f*s,2.81f},{.21f,.11f,2.79f},casing);
    bay.box({.58f,0,3.92f},{1.18f,5.94f,.66f},iron);
    lettering(bay,{1.19f,0,3.92f},"BASIN GAUGES",.47f,teal);
    bay.box({.94f,0,3.54f},{.14f,5.56f,.11f},ice);
}

// Match the archive below. Looking at the lab from Orbital Road, the blue
// sea pen is on the left and the rising rust basin pen is on the right.
constexpr V3 tideGuides{26.74f,-35,17.28f};

void gaugeFrames(Geo pair,int lod) {
    pair.box({0,0,11.45f},{.99f,5.47f,.54f},trim);
    for (float side : {-1.f,1.f}) {
        Geo frame=pair.local({0,side*2,0});
        for (float s : {-1.f,1.f}) {
            chord(frame,{0,s*.62f,0},{0,s*.62f,11.46f},.19f,nickel,lod==2?3:4);
            if (lod) continue;
            chord(frame,{-.47f,s*.62f,.31f},{-.47f,s*.62f,11.46f},.13f,iron);
            for (int j=0;j<5;++j) {
                float z=.51f+2.12f*j;
                chord(frame,{-.47f,s*.62f,z},{0,s*.62f,z+2.12f},.079f,trim);
            }
        }
        if (lod==2) continue;
        frame.box({0,0,.24f},{1.48f,1.48f,.5f},iron);
        frame.tube({-.7f,0,10.86f},{.32f,0,10.86f},.45f,iron,lod?6:12);
        if (lod) continue;
        frame.tube({.31f,0,10.86f},{.49f,0,10.86f},.24f,nickel,10);
        for (int j=1;j<=19;++j)
            pane(frame,{.15f,side*.62f,.52f+.5f*j},j%2?.19f:.35f,.067f,ice);
        chord(frame,{-.63f,-.43f,.44f},{-.63f,-.43f,10.88f},.052f,iron);
    }
}

void tideWeights(Geo pair,double time,bool close) {
    float separation=3.35f*travel(time,22,6);
    for (float side : {-1.f,1.f}) {
        float z=5.68f-side*separation;
        Geo frame=pair.local({0,side*2,0});
        Mat paint=side>0?Mat{0x24689a,.4f,.18f,.38f}:Mat{0xb34f32,.4f,.18f,.38f};
        chord(frame,{0,.43f,z+1.05f},{0,.43f,10.86f},.074f,iron);
        frame.box({0,0,z},{1.07f,1.04f,2.21f},paint);
        frame.box({0,0,z},{1.12f,1.13f,.21f},side>0?ice:ivory);
        if (!close) continue;
        for (float s : {-1.f,1.f}) {
            frame.box({0,0,z+s*.94f},{1.13f,1.28f,.16f},trim);
            pane(frame,{.54f,0,z+s*.72f},.68f,.076f,iron);
        }
    }
}

void laboratory(Tile& out,Geo g,int lod) {
    constexpr Mat ceramic{0xcbdbdd,.35f,.14f};
    orbit(g,lod);
    if (!g.mesh.layout) gaugeFrames(g.local(tideGuides),lod);
    for (float s : {-1.f,1.f}) {
        int floors=s>0?6:4;
        float h=4.2f*floors;
        Geo wing=g.local({s*2,24*s,0});
        solidBox(wing,{0,0,h*.5f},{58,32,h},glass(0x22424b));
        if (g.mesh.layout) {
            wing.fixture({58.77f,32.78f},1.28f,{0,0,.01f});
            wing.fixture({2.4f,13},5.48f,{30,0,0});
            for (float q : {-1.f,1.f}) wing.fixture({1.13f,.33f},5.08f,{31.7f,6.28f*q,0});
            if (s<0) {
                wing.fixture({1.61f,5.94f},1.465f,{29.78f,9.59f,0});
                wing.fixture({.89f,2.37f},.12f,{32.03f,-4.56f,.8f});
            }
            continue;
        }
        wing.box({-17,0,h*.5f+1},{11,32.8f,h+2},ceramic);
        wing.box({0,0,h},{59,33,.96f},ceramic);
        for (int i=0;i<floors;++i) {
            float z=4.2f*i;
            if (lod==2 && i%2) continue;
            wing.box({0,0,z+(lod==2?1.1f:.65f)},{58.77f,32.78f,lod==2?2.2f:1.28f},ceramic);
            if (lod==2) {
                for (float x : {-29.05f,29.05f})
                    pane(wing.local({x,0,z+5},x>0?0:Pi),{},30,3.8f,lit(0xc7e7ff,.27f));
                continue;
            }
            for (int j=0;j<4;++j) {
                Geo wall=wing.local(j%2?V3{0,j==1?16.f:-16.f,z+2.73f}:V3{j? -29.f:29.f,0,z+2.73f},j*Pi*.5f);
                int bays=j%2?18:10;
                if (j==0 && i<=1) {
                    constexpr int rooms[]={1,12,3,7,0,1,7,3,12,0};
                    for (int k=0;k<bays;++k) {
                        if (i==0 && k>=2 && k<=7) continue;
                        int room=rooms[(k+3*i+(s>0?4:0))%10];
                        wall.interior({.06f,3.f*k-13.5f,0},-read,room,2.84f,2.59f,room==1?1.65f:2.28f);
                    }
                } else windows(wall,{.04f,0,0},bays*3.f,1.94f,bays,lod,123*i+j,ice,12);
                if (!lod) {
                    for (int k=0;k<=bays;++k)
                        wall.box({.12f,3.f*(k-bays/2),0},{.28f,.13f,2.93f},nickel);
                }
            }
        }
        if (lod==2) continue;
        for (int i=0;i<3;++i)
            wing.tube({-17,-5.f+5*i,h+2},{-17,-5.f+5*i,h+4.54f},.98f,trim,lod?6:12);
        wing.box({30,0,2.74f},{2.4f,13,5.48f},lacquer(0x89bcb7));
        wing.box({31,0,5.43f},{4.72f,17,.55f},iron);
        wing.box({32,0,5.13f},{2.62f,16,.12f},teal);
        doors(wing,{31.2f,0,0},lod,nickel,s>0?7:12);
        roomBay(wing,{31.24f,4.31f,1.87f},3.44f,2.97f,s>0?0:1,lod,trim);
        if (s<0) buoyBench(wing.local({29,9.59f,0}),lod);
        else roomBay(wing,{31.24f,-4.31f,1.87f},3.44f,2.97f,3,lod,trim);
        lettering(wing,{31.24f,0,4.23f},s>0?"ORBIT HOUSE":"Sable Tidal Lab",1.06f,iron);
        if (!lod) {
            downlight(out,wing,{32.72f,0,4.98f},ice);
            for (float q : {-1.f,1.f}) {
                wing.box({31.7f,6.28f*q,2.54f},{1.13f,.33f,5.08f},trim);
                pane(wing,{32.28f,6.28f*q,2.89f},.12f,3.96f,teal);
                wing.box({32.71f,6.28f*q,4.88f},{2.07f,.32f,.33f},iron);
            }
            for (int i=0;i<5;++i)
                wing.box({-17,-10.f+i*5,h+3.21f},{2.6f,.35f,2.41f},iron);
            if (s>0) continue;
            wing.box({31.4f,-4.56f,1.21f},{.52f,2.63f,2.42f},trim);
            pane(wing,{31.68f,-4.56f,1.14f},2.38f,.52f,iron);
            lettering(wing,{31.69f,-4.56f,1.88f},"Buoy returns",.29f);
            lettering(wing,{31.69f,-4.56f,.43f},"Seal tray before scan",.17f);
            wing.box({32.03f,-4.56f,.86f},{.89f,2.37f,.12f},nickel);
            for (float q : {-1.f,1.f}) {
                wing.box({32.04f,-4.56f+1.16f*q,.98f},{.85f,.081f,.21f},iron);
                wing.box({31.71f,-4.56f+1.13f*q,1.51f},{.1f,.14f,.082f},teal);
            }
        }
    }
}

constexpr Mat cobalt=steel(0x425887);
void laundry(Geo g,int lod) {
    constexpr Mat enamel=steel(0x887698), lilac=lit(0xecd3ff,2.46f);
    roomBay(g,{.05f,0,1.82f},6.25f,3.31f,15,lod,enamel);
    g.box({.49f,0,3.58f},{1.21f,6.71f,.71f},enamel);
    lettering(g,{1.12f,0,3.57f},"Fathomfold Laundry",.52f,lilac);
    g.box({.86f,1.14f,.54f},{1.27f,4,.98f},iron);
    g.box({.91f,1.14f,1.08f},{1.38f,4.21f,.12f},nickel);
    if (lod) return;
    lettering(g,{1.52f,1.14f,.68f},"ALL NIGHT",.44f,lilac);
    lettering(g,{1.52f,1.14f,.29f},"Collect with shift card",.21f);
    for (int i=0;i<2;++i) {
        Geo dryer=g.local({.87f,-1.47f-i*1.12f,.76f});
        dryer.box({},{1.02f,1.09f,1.52f},enamel);
        dryer.tube({.5f,0,-.1f},{.57f,0,-.1f},.42f,nickel,16);
        dryer.tube({.57f,0,-.1f},{.6f,0,-.1f},.34f,glass(0x142336),16);
        dryer.torus({.61f,0,-.1f},{1,0,0},.37f,.026f,iron,16,6);
        pane(dryer,{.53f,0,.53f},.94f,.29f,iron);
        lettering(dryer,{.55f,-.17f,.53f},i?"READY":"14 MIN",.139f,i?teal:amber);
        dryer.tube({.52f,.29f,.53f},{.58f,.29f,.53f},.092f,nickel,8);
    }
    for (int i=0;i<3;++i)
        g.box({.95f,1.83f,1.21f+.132f*i},{.56f,.81f,.121f},i%2?0x787d94:0xbfafbc,.08f*i);
    g.box({1.03f,.43f,1.35f},{.58f,.84f,.41f},trim);
    pane(g,{1.33f,.43f,1.34f},.62f,.093f,rubber());
    pane(g,{1.34f,.43f,1.28f},.38f,.17f,ivory);
    lettering(g,{1.35f,.43f,1.28f},"BAG 18",.082f,iron);
}

void trainHall(Geo hall,int bay,int lod) {
    // Keep the same three lit fanlights as the barrel roof simplifies.
    int n=lod?12:24;
    float rise=(lod==2?9.f:8.54f)+6.f*bay, span=36.f-4.5f*bay;
    auto arc=[&](int i,float x) {
        float t=Pi*i/n;
        return V3{x,21.9f*std::cos(t),9+rise*std::sin(t)};
    };
    solidBox(hall,{0,0,4.5f},{span*2,43.8f,9},glass(0x342f30));
    if (hall.mesh.layout) {
        for (float s : {-1.f,1.f}) for (float x=-span;x<=span;x+=9)
            hall.fixture({1.22f,1.87f},1.62f,{x,21.26f*s,0});
        Geo face=hall.local({span,0,0});
        for (int i=-2;i<=2;++i) face.fixture({1.43f,1.19f},1.06f,{.67f,i*8.1f,0});
        waitingSeats(face.local({1.16f,-12.15f,0}),6,cobalt);
        if (bay==1) {
            face.fixture({1.38f,4.21f},1.14f,{.91f,13.29f,0});
            face.fixture({1.02f,2.21f},1.52f,{.87f,10.12f,0});
        }
        return;
    }
    for (int i=0;i<n;++i) {
        V3 a=arc(i,span), b=arc(i+1,span), c=arc(i+1,-span), d=arc(i,-span);
        int panel=i*12/n;
        hall.quad(a,d,c,b,panel%3?steel(0x687783,.52f):glass(0x38596c));
        hall.tri({span,0,9},a,b,panel%4==0?lit(0xf2c291,.67f):glass(0x836555));
        hall.tri({-span,0,9},c,d,blue);
        if (lod==2) continue;
        chord(hall,a,b,.65f,cobalt);
        chord(hall,{span+.18f,0,9},a,.32f,cobalt);
        if (!lod) {
            chord(hall,a,d,.21f,trim);
            for (float x=-span;x<span;x+=9)
                chord(hall,arc(i,x),arc(i+1,x),.51f,cobalt);
        }
    }
    hall.box({0,0,8.86f},{span*2+1,44.4f,.75f},cobalt);
    pane(hall,{span+.04f,0,6.5f},42,2.37f,lit(0xffd091,.54f));
    if (lod==2) return;
    for (float s : {-1.f,1.f}) {
        Geo flank=hall.local({0,s*21.9f,0},s*Pi*.5f);
        windows(flank,{.025f,0,6},span*2,3.4f,int(span/1.5f),lod,bay*12,ivory);
        for (float x=-span;x<=span;x+=9) {
            hall.box({x,21.68f*s,4.5f},{.89f,.59f,9},cobalt);
            if (!lod) {
                hall.box({x,20.66f*s,4.5f},{.81f,.64f,9},stone);
                hall.box({x,21.26f*s,.81f},{1.22f,1.87f,1.62f},stone);
            }
        }
    }
    Geo face=hall.local({span,0,0});
    face.box({1.94f,0,4.44f},{4.47f,43.96f,.63f},cobalt);
    pane(face,{4.2f,0,4.46f},43,.13f,ivory);
    for (int i=-2;i<=2;++i) {
        float y=i*8.1f;
        face.box({.53f,y,4.49f},{1.39f,.84f,8.98f},0xb69779);
        if (!lod) {
            for (float s : {-1.f,1.f})
                chord(face,{.78f,y,7.32f},{4.02f,y+s*2.4f,4.65f},.15f,trim);
        }
    }
    for (float y : {-4.05f,4.05f}) {
        doors(face,{0,y,0},lod,cobalt,y>0?13:7);
        if (lod) continue;
        face.box({1.23f,y,3.61f},{.31f,5.27f,.81f},cobalt);
        lettering(face,{1.41f,y,3.59f},y>0?"Platforms":"Way out",.62f);
        for (float s : {-1.f,1.f})
            chord(face,{1.23f,y+2.03f*s,3.97f},{1.23f,y+2.03f*s,4.2f},.056f,iron);
    }
    if (bay==1) laundry(face.local({0,12.15f,0}),lod);
    else roomBay(face,{.04f,12.15f,1.97f},6.2f,3.39f,bay==0?9:8,lod,cobalt);
    roomBay(face,{.04f,-12.15f,1.97f},6.2f,3.39f,bay==1?2:bay==0?3:11,lod,cobalt);
    if (lod) return;
    waitingSeats(face.local({1.16f,-12.15f,0}),6,cobalt);
    for (float y : {-16.2f,-8.1f,0.f,8.1f,16.2f}) {
        face.box({.67f,y,.53f},{1.43f,1.19f,1.06f},stone);
        face.box({1.29f,y,2.78f},{.19f,.26f,1.93f},iron);
        pane(face,{1.41f,y,2.78f},.13f,1.67f,ivory);
    }
}

void station(Tile& out,Geo g,int lod) {
    for (int i=0;i<3;++i) {
        float front=36-3.f*i;
        Geo hall=g.local({1.5f*i,(i-1)*44.8f,0});
        trainHall(hall,i,lod);
        Geo face=g.local({front,(i-1)*44.8f,0});
        if (g.mesh.layout) {
            if (i==1) face.fixture({1.81f,3.49f},2.66f,{1.01f,18.77f,0});
            else face.fixture({.46f,3.41f},3.97f,{.19f,18.77f,.025f});
            continue;
        }
        if (i==1) {
            int sides=lod==2?10:lod?16:32;
            if (lod<2) face.tube({-.02f,0,13},{1.03f,0,13},3.58f,cobalt,sides);
            face.tube({lod==2?-.02f:1.03f,0,13},{1.12f,0,13},3.27f,ivory,sides);
        }
        if (lod==2) continue;
        if (i==1) {
            face.box({1.16f,0,6.6f},{.45f,30,3.3f},cobalt);
            lettering(face,{1.43f,0,6.58f},"FANLIGHT STATION",2.31f);
            for (int j=0;j<12;++j) {
                V2 v=dir(Tau*j/12);
                chord(face,{1.19f,v.x*2.65f,13+v.y*2.65f},{1.19f,v.x*3,13+v.y*3},.14f,iron);
            }
            chord(face,{1.26f,0,13},{1.26f,-2.42f,13.82f},.19f,iron);
            chord(face,{1.26f,0,13},{1.26f,-.07f,14.77f},.25f,iron);
        } else {
            lettering(face,{1.31f,0,6.43f},i?"NORTHLINE":"PORT SABLE",1.74f,iron);
        }
        if (lod) continue;
        for (float y : {-12.15f,4.05f}) downlight(out,face,{3.4f,y,4.04f},ivory);
        if (i!=1) {
            Geo board=face.local({.19f,18.77f,2.01f});
            board.box({},{.46f,3.41f,3.97f},cobalt);
            board.poster({.25f,0,0},-read,i?1:6,2.61f,3.76f,2.54f);
            continue;
        }
        Geo lockers=face.local({1.01f,18.77f,0});
        lockers.box({0,0,1.33f},{1.81f,3.49f,2.66f},iron);
        lettering(lockers,{.93f,0,2.42f},"Drop before last train",.24f,lit(0xd7bce5));
        for (int j=-2;j<=2;++j) for (int k=0;k<3;++k) {
            lockers.box({.93f,j*.66f,.44f+k*.69f},{.11f,.62f,.65f},j==0?0xb69dcf:0x787d94);
            pane(lockers,{1,j*.66f,.56f+k*.69f},.38f,.063f,iron);
            pane(lockers,{1,j*.66f-.21f,.37f+k*.69f},.071f,.042f,(k+j)%3?nickel:amber);
        }
    }
}

constexpr V3 relayFoot{0,-5.2f,0}, signalPivot{2.08f,0,16.3f};

void signalArm(Geo pivot,double time,bool close) {
    constexpr Mat porcelain{0xfff5df,.42f,.1f,.64f};
    Geo arm=pivot.local({},0,lerp(-1.22f,.36f,travel(time+1,17,3.6f)));
    arm.box({1.46f,0,0},{2.96f,.24f,.52f},porcelain);
    arm.box({2.31f,0,0},{.31f,.27f,.56f},iron);
    arm.box({2.79f,0,.45f},{.3f,.26f,.46f},porcelain);
    if (!close) return;
    arm.box({.52f,0,0},{.42f,.28f,.56f},trim);
    for (float side : {-1.f,1.f})
        arm.tube({0,.39f*side,0},{0,.49f*side,0},.14f,nickel,8);
}

void relayTower(Geo g,int lod) {
    int levels=lod==2?3:7;
    auto vertex=[&](int side,int level) {
        float t=float(level)/levels;
        return V3{dir(Pi*.25f+side*Pi*.5f)*lerp(3.95f,1.04f,t),lerp(1.96f,21.6f,t)};
    };
    for (int i=0;i<4;++i) {
        V3 foot=vertex(i,0);
        if (!g.mesh.layout) chord(g,foot,vertex(i,levels),.38f,nickel,lod==2?3:5);
        if (lod<2) solidBox(g,foot-Up*.15f,{1.33f,1.33f,.88f},stone);
        if (g.mesh.layout) continue;
        for (int j=1;j<=levels;++j) {
            V3 a=vertex(i,j), b=vertex(i+1,j), c=vertex(i+1,j-1), d=vertex(i,j-1);
            chord(g,a,b,.23f,trim,lod==2?3:4);
            chord(g,a,c,.18f,trim,lod==2?3:4);
            if (lod==2) continue;
            chord(g,b,d,.16f,trim);
            if (!lod) {
                g.box(a,{.46f,.46f,.62f},iron);
                g.box(lerp(a,c,.5f),{.28f,.28f,.34f},nickel);
            }
        }
    }
    if (g.fixture({.09f,.71f},20.5f,{-.52f,0,1})) return;
    g.box({0,0,21.64f},{3.33f,3.33f,.31f},iron);
    int n=lod==2?6:lod?12:20;
    g.cone({0,0,21.78f},{0,0,22.43f},1.08f,.71f,trim,n,false);
    g.tube({0,0,22.43f},{0,0,23.76f},.69f,lit(0xff3828,6),n,false);
    g.cone({0,0,23.75f},{0,0,24},.82f,.38f,iron,n);
    Geo pivot=g.local(signalPivot);
    if (lod==2) {
        chord(g,vertex(0,2),signalPivot,.37f,nickel,3);
        return;
    }
    for (float side : {-1.f,1.f}) {
        chord(pivot,{-.77f,1.32f*side,-.31f},{0,.29f*side,0},.23f,nickel);
        chord(pivot,{-1.08f,1.04f*side,2.49f},{0,.29f*side,0},.16f,trim);
    }
    pivot.tube({0,-.42f,0},{0,.42f,0},.35f,iron,lod?6:12);
    for (int i=0;i<4;++i) {
        V3 p{dir(Pi*.5f*i+Pi*.25f)*2.16f,21.8f};
        railing(g,p,rotateZ(p,Pi*.5f),2);
        V3 guard{dir(Pi*.5f*i)*.7f,22.4f};
        chord(g,guard,guard+Up*1.36f,.06f,iron);
    }
    for (float s : {-1.f,1.f})
        chord(g,{-.52f,.31f*s,1},{-.52f,.31f*s,21.5f},.09f,trim);
    if (lod) return;
    for (float z=1.2f;z<21.6f;z+=.32f)
        chord(g,{-.52f,-.31f,z},{-.52f,.31f,z},.067f,nickel);
    for (float z=4;z<21;z+=1.95f)
        g.torus({-.3f,0,z},Up,.52f,.033f,trim,10,4);
    for (float z : {22.48f,22.89f,23.3f,23.72f})
        g.torus({0,0,z},Up,.7f,.038f,iron,16,4);
}

void relayCabinet(Geo g,int lod) {
    constexpr Mat sage=steel(0x61756b);
    g.box({0,0,.13f},{1.27f,3.56f,.26f},stone);
    g.box({0,0,1.19f},{1.08f,3.37f,1.86f},sage);
    g.box({0,0,2.21f},{1.29f,3.59f,.18f},trim);
    lettering(g,{.59f,0,1.81f},"RIDGE RELAY",.31f);
    if (lod) return;
    for (int i=-1;i<=1;++i) {
        Geo panel=g.local({.56f,i*1.07f,1.01f});
        panel.box({},{.091f,1.023f,1.33f},iron);
        pane(panel,{.054f,0,0},.95f,1.24f,sage);
        if (i==0) {
            pane(panel,{.066f,0,-.39f},.62f,.096f,0xfff5df);
            pane(panel,{.066f,-.262f,-.127f},.096f,.43f,0xfff5df);
        } else for (int j=0;j<7;++j)
            panel.box({.068f,0,-.47f+j*.084f},{.079f,.71f,.039f},iron);
        pane(panel,{.066f,0,.33f},.71f,.25f,blue);
        for (int k=0;k<4;++k)
            pane(panel,{.084f,.23f-k*.15f,.33f},.064f,.11f,i==1 && k>0?iron:amber);
        panel.box({.106f,-.41f,.12f},{.092f,.039f,.33f},nickel);
    }
    for (float y : {-.46f,0.f,.46f}) {
        V3 elbow{-.78f,y,1.53f};
        chord(g,{-.46f,y,1.53f},elbow,.086f,iron,8);
        chord(g,elbow,{-.78f,y,0},.086f,iron,8);
    }
    g.box({.6f,0,2.09f},{.08f,2.98f,.065f},ivory);
}

void redwatch(Tile& out,Geo g,int lod) {
    // The uphill shoulder rises toward the roadway. Carry the service bench
    // through the slope and seat the four lattice shoes above it.
    solidBox(g,{-.7f,0,-.62f},{10.42f,20.8f,4.9f},stone);
    relayTower(g.local(relayFoot),lod);
    Geo house=g.local({-1.42f,4.72f,1.83f});
    solidBox(house,{0,0,2.23f},{7.25f,9.25f,4.46f},0x798875);
    if (g.mesh.layout) {
        g.fixture({1.08f,3.37f},2.3f,{3.61f,-5.2f,1.83f});
        for (float x : {3.19f,4.25f}) {
            g.fixture({.1f,2.5f},1.09f,{x,-8.61f,1.83f});
            g.fixture({.1f,4.65f},1.09f,{x,7.535f,1.83f});
        }
        for (int i=0;i<3;++i) house.fixture({.392f,2.36f},.66f,{6.13f+.39f*i,-1.78f,-.16f*(i+1)-.66f});
        for (float s : {-1.f,1.f}) house.fixture({1.22f,.08f},1.48f,{6.37f,-1.78f+s*1.11f,-.48f});
        return;
    }
    for (float s : {-1.f,1.f}) {
        V3 a{-4.14f,s*5.21f,4.31f}, b{4.14f,s*5.21f,4.31f};
        V3 c{4.14f,0,6.27f}, d{-4.14f,0,6.27f};
        if (s>0) house.quad(a,d,c,b,iron);
        else house.quad(a,b,c,d,iron);
        house.beam(b,c,.23f,.27f,trim);
        if (lod==2) continue;
        house.beam(a,b,.21f,.28f,trim);
        Geo side=house.local({0,s*4.63f,0},s*Pi*.5f);
        pane(side,{.04f,0,2.31f},4.6f,1.35f,blue);
        if (!lod) {
            for (int j=1;j<14;++j)
                chord(house,lerp(a,d,j/14.f),lerp(b,c,j/14.f),.06f,trim);
            for (int j=-8;j<=8;++j)
                side.box({.08f,.26f*j,2.31f},{.12f,.05f,1.42f},iron);
            side.tube({.26f,-3.27f,0},{.26f,-3.27f,4.38f},.11f,nickel,9);
        }
    }
    house.tri({3.625f,-4.62f,4.46f},{3.625f,4.62f,4.46f},{3.625f,0,6.27f},0x516360);
    house.tri({-3.625f,4.62f,4.46f},{-3.625f,-4.62f,4.46f},{-3.625f,0,6.27f},0x516360);
    if (lod==2) {
        pane(house,{3.65f,1.98f,2.43f},2.43f,1.47f,ivory);
        return;
    }
    house.interior({3.65f,1.98f,2.43f},-read,14,2.43f,1.47f,3.32f);
    relayCabinet(g.local({3.61f,-5.2f,1.83f}),lod);
    house.box({3.69f,-1.78f,1.64f},{.26f,1.74f,3.28f},iron);
    pane(house,{3.85f,-1.78f,1.55f},1.48f,3.01f,steel(0x475b60));
    house.box({4.13f,-1.78f,3.58f},{1.92f,3.17f,.18f},trim);
    lettering(house,{3.88f,-1.78f,2.19f},"CREW ONLY",.22f);
    lettering(house,{3.68f,0,4.96f},"REDWATCH HOUSE",.45f);
    for (int i=-2;i<=2;++i)
        house.box({3.69f,1.98f+.61f*i,2.43f},{.13f,.07f,1.64f},iron);
    if (lod) return;
    downlight(out,house,{4.76f,-1.78f,3.42f},ivory,5);
    house.box({3.83f,1.98f,1.6f},{.53f,2.74f,.13f},trim);
    house.box({3.91f,-2.29f,1.24f},{.15f,.09f,.42f},nickel);
    for (float y : {-3.18f,-.38f}) {
        chord(house,{3.65f,y,2.66f},{4.78f,y,3.54f},.093f,iron);
        house.box({3.67f,y,2.78f},{.14f,.15f,.49f},trim);
    }
    for (int j=0;j<7;++j)
        pane(house,{3.636f,0,.19f+j*.19f},9.2f,.014f,steel(0x4c595b));
    for (float x : {3.19f,4.25f}) {
        railing(g,{x,-9.86f,1.83f},{x,-7.36f,1.83f},2,trim);
        railing(g,{x,5.21f,1.83f},{x,9.86f,1.83f},3,trim);
    }
    for (float y : {-9.86f,-7.36f,5.21f,9.86f}) {
        g.box({4.25f,y,2.94f},{.19f,.19f,.21f},iron);
        pane(g,{4.36f,y,2.94f},.16f,.103f,ivory);
    }
    for (float z : {1.66f,2.67f,3.18f})
        house.box({3.69f,1.98f,z},{.15f,2.56f,.08f},iron);
    for (int i=0;i<3;++i) {
        float x=6.13f+.39f*i, z=-.16f*(i+1);
        house.box({x,-1.78f,z-.33f},{.392f,2.36f,.66f},stone);
        house.box({x+.16f,-1.78f,z},{.074f,2.37f,.032f},steel(0xb7adb6));
    }
    for (float s : {-1.f,1.f}) {
        V3 a{5.76f,-1.78f+s*1.11f,0}, b{6.98f,a.y,-.48f};
        chord(house,a,a+Up,.068f,trim);
        chord(house,b,b+Up,.068f,trim);
        chord(house,a+Up,b+Up,.074f,nickel);
    }
    for (int i=-4;i<=4;++i) {
        g.box({4.54f,2.19f*i,.85f},{.09f,.052f,1.9f},iron);
        g.box({4.56f,2.19f*i+.53f,1.54f},{.08f,.21f,.14f},rubber());
    }
}

} // namespace

void landmarkMotion(Mesh& out,const City& city,V3 observer,double time,int detail) {
    // NSLots publishes the reserved landmarks first, ahead of ordinary parcels.
    for (const Lot& lot:city.lots) {
        if (lot.landmark==Landmark::None) break;
        float d2=len2(lot.base.xy()-observer.xy());
        bool close=d2<(detail?96*96:168*168);
        if (lot.landmark==Landmark::Radar) {
            if (d2>3100*3100) continue;
            Geo g{out,pose(lot.base,lot.yaw)};
            int lod=close && !detail?0:1;
            if (detail==2 || d2>(detail?360*360:560*560)) lod=2;
            inlandWatch(g.local(towerFoot),time,lod);
            if (detail<2 && d2<320*320) inspectionTrolley(g.local(windingBeam),time,close);
            continue;
        }
        if (detail==2 || d2>(detail?680*680:880*880)) continue;
        Geo g{out,pose(lot.base,lot.yaw)};
        if (lot.landmark==Landmark::Laboratory && d2<420*420)
            tideWeights(g.local(tideGuides),time,close);
        if (lot.landmark==Landmark::Beacon)
            signalArm(g.local(relayFoot+signalPivot),time,close);
        if (lot.landmark==Landmark::TwinCrown)
            reserveSwitches(g.local(reserveBank,-Pi*.5f),time,close);
    }
}

void quayCrane(Geo g,int index,int detail) {crane(g,index,detail);}

void landmarkGeometry(Tile& out,const City& city,const Lot& lot,int detail) {
    Geo g{out.mesh,pose(lot.base,lot.yaw)};
    switch (lot.landmark) {
    case Landmark::None: break;
    case Landmark::TwinCrown: exchange(out,g,detail); break;
    case Landmark::Market: market(out,g,detail); break;
    case Landmark::Ferry: terminal(out,g,detail); break;
    case Landmark::Radar: soundingGate(out,g,detail); break;
    case Landmark::Crane: lift(out,g,detail); break;
    case Landmark::Laboratory: laboratory(out,g,detail); break;
    case Landmark::Station: station(out,g,detail); break;
    case Landmark::Beacon: redwatch(out,g,detail); break;
    case Landmark::Garage: garageRoom(out,city,lot,detail); break;
    }
}

} // namespace night

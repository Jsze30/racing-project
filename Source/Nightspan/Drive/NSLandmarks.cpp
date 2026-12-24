#include "NSMesh.h"

namespace night {
namespace {
constexpr Mat nickel=steel(0xaab6c1), iron=steel(0x384855), trim=steel(0x718492);
constexpr Mat stone{0x697581,.72f,0,0,Surface::Concrete};
constexpr Mat blue=glass(0x223b50), amber=lit(0xffaf58,2), ivory=lit(0xffe3b1,1.6f);
constexpr Mat ice=lit(0xc7e7ff,1.4f), teal=lit(0x54d9e8,1.6f);
constexpr V3 read{0,1,0};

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

void railing(Geo g,V3 a,V3 b,int panels,Mat m=nickel) {
    for (float z : {.55f,1.06f}) chord(g,a+Up*z,b+Up*z,.06f,m);
    for (int i=0;i<=panels;++i) {
        V3 p=lerp(a,b,float(i)/panels);
        chord(g,p,p+Up*1.09f,.08f,m);
    }
}

void doors(Geo base,V3 p,int lod,Mat frame=nickel) {
    Geo g=base.local(p);
    g.box({0,0,1.6f},{.21f,4.4f,3.2f},frame);
    pane(g,{.12f,0,1.59f},4.12f,2.94f,blue);
    if (lod) return;
    for (int i=-1;i<=1;++i)
        g.box({.14f,i*1.1f,1.6f},{.08f,.07f,3},frame);
    for (float s : {-1.f,1.f}) {
        pane(g,{.15f,s*.56f,2.22f},1,.54f,lit(0xf2c99b,.52f));
        g.box({.19f,s*.14f,1.2f},{.09f,.04f,.68f},nickel);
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

void windows(Geo g,V3 center,float width,float height,int bays,int lod,unsigned key,Mat light) {
    float pitch=width/bays;
    for (int i=0;i<bays;++i) {
        Mat m=light;
        m.glow*=occupancy(key,i);
        if (m.glow==0) continue;
        V3 p=center+read*((i+.5f)*pitch-width*.5f);
        pane(g,p,pitch-.17f,height,m);
        if (!lod) {
            pane(g,p+V3{.024f,0,0},.065f,height,iron);
            pane(g,p+V3{.024f,0,height*.3f},pitch-.16f,.07f,iron);
        }
    }
}

void crownFin(Geo base,float s,int lod) {
    const float tip=s<0?216:204;
    const float shoulder=tip-28;
    // Clipped corners catch the sky on the long approach. The roof shears
    // outward to a knife edge without crossing the inner 12 m setback.
    constexpr V2 plan[]={{18,-6},{18,6},{15,9},{-15,9},{-18,6},{-18,-6},{-15,-9},{15,-9}};
    Geo g=base.local({0,21*s,0});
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
            windows(wall,{.06f,0,z+2.4f},w,2.48f,bays,lod,key+floor,lit(0xc7ddff,.84f));
        }
    }
    for (float x : {-1.f,1.f}) {
        V3 crest=top({15*x,9*s})-Up*.4f;
        chord(g,{15*x,9*s,shoulder},crest,1.18f,nickel);
        chord(g,top({15*x,-9*s}),crest,.85f,ivory);
    }
}

void exchange(Tile& out,Geo g,int lod) {
    // The street opens onto the 24 x 18 m court between the two cores.
    for (float s : {-1.f,1.f}) {
        Geo wing=g.local({0,23*s,0});
        wing.box({0,0,7.5f},{51,22,15},blue);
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
        doors(wing,{25.5f,-4.5f*s,0},lod);
    }
    g.box({-9.25f,0,7.5f},{32.5f,24,15},glass(0x344750));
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
    g.box({13,0,5.6f},{13,24,.8f},steel(0x9c7448));
    pane(g,{19.52f,0,5.58f},24,.26f,amber);
    lettering(g,{7.06f,0,9},"SPLITLIGHT EXCHANGE",1.42f,ice);
    for (float y : {-9.f,0.f,9.f}) {
        doors(g,{7,y,0},lod);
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
        g.box({0,s*4.6f,2.6f},{1.4f,1.2f,5.2f},red);
        if (lod==2) continue;
        g.box({0,s*4.6f,.53f},{1.8f,1.65f,1.06f},stone);
        g.box({0,s*4.6f,5.1f},{1.9f,1.82f,.36f},steel(0xc09553));
    }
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

void market(Tile& out,Geo g,int lod) {
    constexpr Mat red=lacquer(0xad3932), tile=steel(0x354850,.51f);
    marketGate(g.local({13.4f,0,0}),lod);
    for (int i=-1;i<=1;++i) {
        float eave= i<0?13.4f:i>0?16.7f:20.f;
        float peak=i?eave+5.4f:26.73f;
        float front=i?10:3;
        Geo hall=g.local({0,11.8f*i,0});
        hall.box({(front-14)*.5f,0,eave*.5f},{front+14,11.8f,eave},0x693e36);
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
            doors(face,{0,0,0},lod,red);
            continue;
        }
        face.box({1.45f,0,4.35f},{3.3f,11.77f,.24f},tile);
        face.box({3,0,4.13f},{.2f,11.8f,.46f},red);
        pane(face,{.03f,0,1.98f},10.9f,3.94f,0x301d1b);
        if (i<0) shutter(face,8,3.44f,lod);
        else {
            face.box({.13f,0,2.03f},{.17f,8.6f,1.86f},lit(0xe49551,.68f));
            face.box({1.33f,0,.56f},{.89f,8.6f,1.12f},0x955539);
            face.box({1.33f,0,1.14f},{1.08f,8.92f,.11f},lacquer(0xe0af75));
            lettering(face,{3.12f,0,4.14f},"Three Ladles",.44f);
            if (!lod) {
                lettering(face,{.24f,0,2.44f},"Fish broth  $6",.33f,iron);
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
                }
                downlight(out,face,{1,0,3.97f},ivory);
            }
        }
        for (float s : {-1.f,1.f}) {
            face.box({1.06f,5*s,1.97f},{2.3f,.6f,3.94f},red);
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

void terminal(Tile& out,Geo g,int lod) {
    constexpr Mat marine=steel(0x567f92), shell=steel(0xb4c2c7,.42f);
    g.box({-2,0,4.32f},{32,95,8.64f},blue);
    for (int j=0;j<16;++j) {
        float y=-48+6.f*j, h=roofHeight(j), k=roofHeight(j+1);
        V3 a{-20.8f,y,h},b{20.8f,y,h},c{20.8f,y+6,k},d{-20.8f,y+6,k};
        V3 drop=Up*.34f;
        g.quad(a,b,c,d,j%2?shell:trim);
        g.quad(a-drop,d-drop,c-drop,b-drop,iron);
        // Keep the blue edge of each fold as a single dimmer fascia at distance.
        g.quad(b-drop,c-drop,c,b,lod==2?lit(ice.color,.65f):nickel);
        g.quad(d-drop,a-drop,a,d,trim);
        if (j==0) g.quad(a-drop,b-drop,b,a,shell);
        if (j==15) g.quad(c-drop,d-drop,d,c,shell);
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
    for (float s : {-1.f,1.f}) {
        Geo end=g.local({-2,47.5f*s,0},s*Pi*.5f);
        float h=roofHeight(s>0?16:0)-.34f;
        pane(end,{0,0,(8.64f+h)*.5f},32,h-8.64f,blue);
        pane(end,{.05f,0,6.85f},31,1.44f,lit(0xffcd94,.57f));
        if (lod==2) continue;
        for (int i=-4;i<=4;++i) end.box({.13f,3.92f*i,h*.5f},{.34f,.31f,h},shell);
        if (s<0) lettering(end,{.34f,0,12.35f},"WAKEBELL",2.45f,ice);
    }
    g.box({17.32f,-9,4.94f},{6.65f,6,9.88f},marine);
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
            pane(face,{.03f,0,6.5f},11.82f,2.8f,lit(0xffdbaf,.51f));
            pane(face,{.04f,0,4.53f},11.97f,.97f,marine);
            for (int j=-2;j<2;++j) {
                float offset=3.f*j+.16f;
                if (!lod) face.box({.12f,offset,4.32f},{.24f,.16f,8.64f},nickel);
                else pane(face,{.06f,offset,4.32f},.21f,8.64f,nickel);
            }
        }
        if (!lod) {
            if (i!=-1) doors(g,{14,y,0},lod);
            if (i%2==0) downlight(out,g,{17,y,4.17f},ivory);
        }
    }
    g.box({16,0,4.56f},{5,94,.61f},marine);
    pane(g,{18.54f,19,4.51f},43,.085f,ivory);
    g.box({18.76f,18,6.35f},{.78f,29,3.1f},steel(0x305065));
    lettering(g,{19.2f,18,6.35f},"Wakebell Ferries",2.05f,ice);
    pane(g,{20.68f,-9,8.08f},5.7f,3.3f,blue);
    lettering(g,{20.72f,-9,5.21f},"SLIP 2",1.1f);
    doors(g,{20.65f,-9,0},lod);
    if (lod) return;
    Geo bell=g.local({19.23f,30,6.41f});
    bell.cone({0,0,-.62f},{0,0,.56f},.87f,.48f,ice,12);
    bell.tube({0,0,-.76f},{0,0,-.57f},1.06f,ice,12);
    bell.ellipsoid({0,0,-.82f},{.24f,.24f,.24f},nickel,10,6);
    for (float y : {-30.f,30.f}) {
        Geo booth=g.local({14.72f,y+3.6f,0});
        booth.box({0,0,1.54f},{1.38f,3.78f,3.08f},marine);
        pane(booth,{.71f,0,1.79f},3.56f,1.13f,lit(0xffce91,.64f));
        booth.box({.9f,0,1.21f},{.61f,3.85f,.11f},nickel);
        // Both queues serve the foot ferry. The stopped clock belongs to the car ramp.
        pane(booth,{.71f,0,2.72f},3.56f,.59f,iron);
        lettering(booth,{.73f,0,2.72f},"SLIP 1",.53f,ice);
        lettering(booth,{.73f,0,1.79f},"Foot passengers",.35f,iron);
        for (float x : {2.3f,4.65f})
            railing(booth,{x,-6,0},{x,0,0},4);
    }
}

void soundingDish(Geo g,int lod) {
    // Two skins close around a parabolic reflector. The fork pivots just
    // behind the vertex and the feed sits at its focal point.
    int n=lod==2?12:lod?20:36, rings=lod==2?1:lod?3:6;
    auto bowl=[&](int j,int i,float back) {
        float r=7.f*j/rings;
        V2 p=dir(Tau*i/n)*r;
        return V3{r*r/24.f-back,p.x,p.y};
    };
    constexpr Mat enamel{0xe6edf4,.36f,.22f};
    for (int i=0;i<n;++i) {
        for (int j=1;j<=rings;++j) {
            V3 a=bowl(j,i,0), b=bowl(j,i+1,0), c=bowl(j-1,i+1,0), d=bowl(j-1,i,0);
            V3 t{-.31f,0,0};
            if (j==1) {
                g.tri(a,b,c,enamel);
                g.tri(c+t,b+t,a+t,trim);
            } else {
                g.quad(a,b,c,d,enamel);
                g.quad(d+t,c+t,b+t,a+t,trim);
            }
            if (j==rings) g.quad(b,a,a+t,b+t,nickel);
            if (!lod && i%2==0) chord(g,d+t,a+t,.14f,nickel);
        }
    }
    for (int i=0;i<4;++i)
        chord(g,bowl(rings,i*n/4,0),{6,0,0},.15f,iron);
    g.tube({5.46f,0,0},{6.39f,0,0},.47f,iron,lod?6:12);
    if (!lod) {
        g.cone({5,0,0},{5.68f,0,0},.72f,.32f,trim);
        g.tube({-1.49f,0,0},{-.25f,0,0},1.42f,iron,16);
    }
}

void soundingGate(Tile& out,Geo g,int lod) {
    constexpr Mat oxide=steel(0x884d3a,.6f);
    Geo shaft=g.local({-7,-9,0});
    int n=lod==2?8:lod?12:24;
    shaft.cone({0,0,0},{0,0,30},5.7f,3.74f,stone,n,false);
    shaft.cone({0,0,29.8f},{0,0,32},3.82f,6.7f,trim,n,false);
    shaft.tube({0,0,32},{0,0,35.6f},6.1f,lod==2?lit(0xc3e0fc,.26f):glass(0x244351),n,false);
    shaft.tube({0,0,35.55f},{0,0,36},7,stone,n);
    shaft.tube({0,0,36},{0,0,37.4f},2.31f,iron,n);
    Geo mount=shaft.local({0,0,0},-2.08f);
    for (float s : {-1.f,1.f}) {
        chord(mount,{0,1.5f*s,37},{0,2.4f*s,42},.96f,nickel);
        if (lod<2) mount.tube({0,1.85f*s,42},{0,3*s,42},.81f,trim,n);
    }
    mount.tube({0,-2.43f,42},{0,2.43f,42},.63f,iron,n,false);
    soundingDish(mount.local({.73f,0,42.25f},0,.38f),lod);
    g.box({8,0,3.26f},{2.24f,17,6.52f},oxide);
    for (float s : {-1.f,1.f}) {
        Geo shed=g.local({8,15.5f*s,0});
        float h=s<0?8:10;
        shed.box({0,0,h*.5f},{14,15,h},oxide);
        shed.box({0,0,h+.22f},{14.8f,15.86f,.44f},trim);
        if (lod==2) continue;
        shed.box({0,0,.57f},{14.21f,15.4f,1.14f},stone);
        shutter(shed.local({7.11f,0,0}),8,5,lod);
        lettering(shed,{7.2f,0,6.49f},s<0?"SHED 6":"Winchwick Marine",1.22f);
        Geo side=shed.local({0,s*7.5f,0},s*Pi*.5f);
        lettering(side,{.07f,0,h*.54f},s<0?"06":"07",4.25f,0xd5cfbb);
        if (lod) continue;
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
            chord(g,foot,crown,2.16f,cranePaint,lod==2?3:4);
            if (lod==2) continue;
            g.box(foot+Up*.58f,{5.9f,2.84f,1.78f},iron);
            g.box(foot+Up*1.68f,{5.8f,2.86f,.53f},cranePaint);
            if (lod) continue;
            for (float x : {-1.98f,0.f,1.98f}) {
                V3 p=foot+V3{x,0,.35f};
                g.tube(p-read*1.5f,p+read*1.5f,.65f,trim,9);
            }
            for (float z : {.13f,.19f,.25f})
                chord(g,lerp(foot,crown,z),lerp(foot,crown,z+.026f),2.29f,iron);
            chord(g,lerp(foot,crown,.54f),{s*3.4f,-4,deck},.94f,cranePaint);
        }
        chord(g,{3.4f*s,-16,deck},top+V3{s,0,0},1.33f,cranePaint,3);
        chord(g,{3.4f*s,8,deck},top+V3{s,0,0},1.33f,cranePaint,3);
    }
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

void lift(Tile& out,Geo g,int lod) {
    for (float y : {-18.f,10.f}) {
        g.box({0,y,.13f},{77,.46f,.26f},iron);
        if (!lod) for (int j=-19;j<=19;++j)
            g.box({2.f*j,y,.09f},{.33f,2.14f,.18f},stone);
    }
    for (int i=-1;i<=1;++i) crane(g.local({25.f*i,0,0}),i,lod);
    Geo store=g.local({30,-35,0});
    store.box({0,0,5.75f},{16,23,11.5f},0xc9c9bc);
    if (lod==2) return;
    store.box({0,0,10},{16.35f,23.47f,2.16f},iron);
    lettering(store,{8.26f,0,9.96f},"Rimehook Ice",1.5f);
    for (float y : {-5.f,5.f}) {
        shutter(store.local({8,y,0}),6,5,lod);
        if (!lod) downlight(out,store,{8.68f,y,5.55f},amber);
    }
    if (!lod) {
        lettering(store,{8.22f,5,2.47f},"EMPTY BINS - BAY 4",.43f);
        for (float y=-11;y<=11;++y)
            store.box({0,y,7.28f},{16.14f,.072f,3.13f},trim);
    }
}

void orbit(Geo g,int lod) {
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
    int sides=lod==2?6:lod?10:16;
    g.cone({0,0,0},{0,0,76},4.84f,1.38f,0xd5dedc,sides,false);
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

void laboratory(Tile& out,Geo g,int lod) {
    constexpr Mat ceramic{0xcbdbdd,.35f,.14f};
    orbit(g,lod);
    for (float s : {-1.f,1.f}) {
        int floors=s>0?6:4;
        float h=4.2f*floors;
        Geo wing=g.local({s*2,24*s,0});
        wing.box({0,0,h*.5f},{58,32,h},glass(0x22424b));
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
                windows(wall,{.04f,0,0},bays*3.f,1.94f,bays,lod,123*i+j,ice);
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
        doors(wing,{31.2f,0,0},lod);
        lettering(wing,{31.24f,0,4.23f},s>0?"ORBIT HOUSE":"Sable Tidal Lab",1.06f,iron);
        if (!lod) {
            downlight(out,wing,{32.72f,0,4.98f},ice);
            wing.box({31.4f,-4.56f,1.21f},{.52f,2.63f,2.42f},trim);
            pane(wing,{31.68f,-4.56f,1.14f},2.38f,.52f,iron);
            lettering(wing,{31.69f,-4.56f,1.88f},"Buoy returns",.29f);
            lettering(wing,{31.69f,-4.56f,.43f},"Seal tray before scan",.17f);
            for (int i=0;i<5;++i)
                wing.box({-17,-10.f+i*5,h+3.21f},{2.6f,.35f,2.41f},iron);
        }
    }
}

constexpr Mat cobalt=steel(0x425887);
void trainHall(Geo hall,int bay,int lod) {
    // Keep the same three lit fanlights as the barrel roof simplifies.
    int n=lod?12:24;
    float rise=(lod==2?9.f:8.54f)+6.f*bay, span=36.f-4.5f*bay;
    auto arc=[&](int i,float x) {
        float t=Pi*i/n;
        return V3{x,21.9f*std::cos(t),9+rise*std::sin(t)};
    };
    hall.box({0,0,4.5f},{span*2,43.8f,9},glass(0x342f30));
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
    for (float y : {-12.15f,-4.05f,4.05f,12.15f})
        doors(face,{0,y,0},lod,cobalt);
}

void station(Tile& out,Geo g,int lod) {
    for (int i=0;i<3;++i) {
        float front=36-3.f*i;
        Geo hall=g.local({1.5f*i,(i-1)*44.8f,0});
        trainHall(hall,i,lod);
        Geo face=g.local({front,(i-1)*44.8f,0});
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
        Geo lockers=face.local({1.01f,18.77f,0});
        lockers.box({0,0,1.33f},{1.81f,3.49f,2.66f},iron);
        lettering(lockers,{.93f,0,2.42f},"Fathomfold Laundry",.277f,lit(0xd7bce5));
        for (int j=-2;j<=2;++j) for (int k=0;k<3;++k) {
            lockers.box({.93f,j*.66f,.44f+k*.69f},{.11f,.62f,.65f},j==0?0xb69dcf:0x787d94);
            pane(lockers,{1,j*.66f,.56f+k*.69f},.38f,.063f,iron);
        }
    }
}

void relayTower(Geo g,int lod) {
    int levels=lod==2?3:7;
    auto vertex=[&](int side,int level) {
        float t=float(level)/levels;
        return V3{dir(Pi*.25f+side*Pi*.5f)*lerp(3.95f,1.04f,t),lerp(1.96f,21.6f,t)};
    };
    for (int i=0;i<4;++i) {
        V3 foot=vertex(i,0);
        chord(g,foot,vertex(i,levels),.38f,nickel,lod==2?3:5);
        if (lod<2) g.box(foot-Up*.15f,{1.33f,1.33f,.88f},stone);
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
    g.box({0,0,21.64f},{3.33f,3.33f,.31f},iron);
    int n=lod==2?6:lod?12:20;
    g.cone({0,0,21.78f},{0,0,22.43f},1.08f,.71f,trim,n,false);
    g.tube({0,0,22.43f},{0,0,23.76f},.69f,lit(0xff3828,6),n,false);
    g.cone({0,0,23.75f},{0,0,24},.82f,.38f,iron,n);
    if (lod==2) return;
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

void redwatch(Tile& out,Geo g,int lod) {
    // The uphill shoulder rises toward the roadway. Carry the service bench
    // through the slope and seat the four lattice shoes above it.
    g.box({-.7f,0,-.62f},{10.42f,20.8f,4.9f},stone);
    relayTower(g.local({0,-5.2f,0}),lod);
    Geo house=g.local({-1.42f,4.72f,1.83f});
    house.box({0,0,2.23f},{7.25f,9.25f,4.46f},0x798875);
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
    pane(house,{3.65f,1.98f,2.43f},2.43f,1.47f,ivory);
    if (lod==2) return;
    house.box({3.69f,-1.78f,1.64f},{.26f,1.74f,3.28f},iron);
    pane(house,{3.85f,-1.78f,1.55f},1.48f,3.01f,steel(0x475b60));
    house.box({4.13f,-1.78f,3.58f},{1.92f,3.17f,.18f},trim);
    lettering(house,{3.88f,-1.78f,2.19f},"CREW ONLY",.22f);
    lettering(house,{3.68f,0,4.96f},"REDWATCH HOUSE",.45f);
    for (int i=-2;i<=2;++i)
        house.box({3.69f,1.98f+.61f*i,2.43f},{.13f,.07f,1.64f},iron);
    if (lod) return;
    downlight(out,house,{4.76f,-1.78f,3.42f},ivory,5);
    for (float z : {1.66f,2.67f,3.18f})
        house.box({3.69f,1.98f,z},{.15f,2.56f,.08f},iron);
    for (int i=0;i<2;++i)
        house.box({6.24f+.41f*i,-1.78f,-.36f-.16f*i},{.46f,2.36f,.4f},stone);
    for (int i=-4;i<=4;++i) {
        g.box({4.54f,2.19f*i,.85f},{.09f,.052f,1.9f},iron);
        g.box({4.56f,2.19f*i+.53f,1.54f},{.08f,.21f,.14f},rubber());
    }
}

} // namespace

void landmarkGeometry(Tile& out,const Lot& lot,int detail) {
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
    }
}

} // namespace night

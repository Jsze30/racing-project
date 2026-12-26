#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat kiteIvory = lacquer(0xffecd0);
constexpr Mat kiteCarbon{0x21232b, .39f, .21f};
constexpr Mat kiteSeal{0x101216, .52f};
constexpr Mat kiteAlloy = steel(0xb0b4b5);
constexpr Mat kiteCast = steel(0x52545b, .44f);
constexpr Mat kiteBronze = steel(0xba8c58);
constexpr Mat kiteMachined = steel(0xdedcd2,.22f);

// Harmonic tangents keep each coordinate between its authored stations.
float kiteSlope(float a, float b) {
    return a*b <= 0 ? 0 : 2*a*b/(a+b);
}

V3 kiteSlope(V3 a, V3 b) {
    return {kiteSlope(a.x,b.x), kiteSlope(a.y,b.y), kiteSlope(a.z,b.z)};
}

V3 kiteCurve(V3 a, V3 b, V3 c, V3 d, float t) {
    V3 m = kiteSlope(b-a,c-b), n = kiteSlope(c-b,d-c);
    return lerp(b,c,t*t*(3-2*t)) + (m*(1-t)-n*t)*(t*(1-t));
}

// On the right side the section runs clockwise from the crown, looking aft.
// U runs tail to nose. Weld the shading across the duplicated UV seam.
template<class Sample>
void kiteSkin(Geo g, int steps, int sides, Mat m, float hand, Sample sample,
              bool closed = true, bool caps = true) {
    std::vector<V3> points((steps+1)*(sides+1));
    auto at = [&](int i, int j) -> V3& { return points[i*(sides+1)+j]; };
    for (int i=0; i<=steps; ++i)
        for (int j=0; j<=sides; ++j)
            at(i,j) = j==sides && closed ? at(i,0) : sample(i,j);

    auto face = [&](std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        if (hand>0) g.face(a,b,c);
        else g.face(a,c,b);
    };
    float u=0;
    for (int i=0; i<=steps; ++i) {
        float v=0;
        if (i) {
            float span=0;
            for (int j=0; j<sides; ++j) span += len(at(i,j)-at(i-1,j));
            u += span/sides;
        }
        for (int j=0; j<=sides; ++j) {
            const V3 du = at(std::min(steps,i+1),j) - at(std::max(0,i-1),j);
            const V3 dv = at(i,j<sides ? j+1 : closed ? 1 : sides)
                        - at(i,j>0 ? j-1 : closed ? sides-1 : 0);
            if (j) v += len(at(i,j)-at(i,j-1));
            auto k = g.vertex(at(i,j),cross(du,dv)*hand,{u,v},m);
            if (i && j) {
                face(k-sides-2,k-1,k);
                face(k-sides-2,k,k-sides-1);
            }
        }
    }
    if (!caps) return;
    for (int i : {0,steps}) {
        // Close each folded lip across its thickness. A fan from the
        // centroid would spill outside the cut on a concave cheek.
        for (int j=0; j<sides/2; ++j) {
            V3 a=at(i,j), b=at(i,j+1), c=at(i,sides-j-1), d=at(i,sides-j);
            if ((i==0)!=(hand>0)) {
                std::swap(a,d);
                std::swap(b,c);
            }
            if (!j) g.tri(a,b,c,m);
            else if (j+1==sides/2) g.tri(a,b,d,m);
            else g.quad(a,b,c,d,m);
        }
    }
}

// Full cross section with independent shoulder and knee widths.
std::array<V3,8> kiteHull(float x, float top, float shoulder, float waist, float bottom,
                         float w, float knee, float y=0) {
    return {{{x,y,top}, {x,y+w*.79f,shoulder}, {x,y+w,lerp(shoulder,waist,.42f)},
             {x,y+knee,waist}, {x,y,bottom}, {x,y-knee,waist},
             {x,y-w,lerp(shoulder,waist,.42f)}, {x,y-w*.79f,shoulder}}};
}

// Rolled outer lip and recessed inner return for one side of a fairing.
std::array<V3,8> kiteBlade(float x, float yTop, float top, float yMid, float mid,
                           float yBottom, float bottom, float depth) {
    return {{{x,yTop,top}, {x,lerp(yTop,yMid,.4f),lerp(top,mid,.1f)},
             {x,yMid,mid}, {x,lerp(yBottom,yMid,.24f),lerp(bottom,mid,.1f)},
             {x,yBottom,bottom}, {x,yBottom-depth,lerp(bottom,mid,.08f)},
             {x,yMid-depth,mid}, {x,yTop-depth,lerp(top,mid,.08f)}}};
}

void kiteLoft(Geo g, Mat m, std::initializer_list<std::array<V3,8>> profiles,
              float hand=1, int along=3, int around=3) {
    const auto* row=profiles.begin();
    const int last=int(profiles.size())-1;
    kiteSkin(g,last*along,8*around,m,hand,[&](int i, int j) {
        const int k=std::min(i/along,last-1);
        auto rib = [&](int index) {
            const int n=index%8;
            V3 b=row[k][n], c=row[k+1][n];
            V3 a=k>0 ? row[k-1][n] : 2*b-c;
            V3 d=k+1<last ? row[k+2][n] : 2*c-b;
            return kiteCurve(a,b,c,d,float(i-k*along)/along);
        };
        const int r=j/around;
        V3 p=kiteCurve(rib(r+7),rib(r),rib(r+1),rib(r+2),float(j%around)/around);
        p.y*=hand;
        return p;
    });
}

// Transport the tube frame along each bend so seams do not roll around the pipe.
template<class Path>
void kitePipe(Geo g, Path path, float radius, Mat m, int steps, int sides=10) {
    V3 normal{0,1,0}, binormal{};
    kiteSkin(g,steps,sides,m,1,[&](int i, int j) {
        const float t=float(i)/steps;
        if (!j) {
            V3 tangent=unit(path(sat(t+.001f))-path(sat(t-.001f)));
            binormal=unit(cross(normal,tangent),Up);
            normal=cross(tangent,binormal);
        }
        const V2 r=dir(Tau*j/sides)*radius;
        return path(t)+normal*r.x+binormal*r.y;
    },true,false);
}

void kiteBend(Geo g, V3 a, V3 b, V3 c, V3 d, float r, Mat m, int steps=12) {
    kitePipe(g,[&](float t) {
        const float s=1-t;
        return a*(s*s*s)+b*(3*s*s*t)+c*(3*s*t*t)+d*(t*t*t);
    },r,m,steps);
}

void kiteTank(Geo g, Mat paint) {
    kiteLoft(g,paint,{
        kiteHull(-.123f,.815f,.810f,.782f,.755f,.082f,.074f),
        kiteHull(-.091f,.856f,.839f,.762f,.735f,.109f,.095f),
        kiteHull(-.026f,.945f,.921f,.748f,.720f,.137f,.112f),
        kiteHull( .075f,1.011f,.983f,.733f,.707f,.172f,.120f),
        kiteHull( .174f,1.026f,.999f,.728f,.690f,.190f,.131f),
        kiteHull( .263f,1.011f,.978f,.736f,.680f,.185f,.152f),
        kiteHull( .333f,.969f,.931f,.762f,.695f,.154f,.138f),
        kiteHull( .373f,.895f,.872f,.780f,.753f,.090f,.082f),
        kiteHull( .378f,.868f,.856f,.805f,.784f,.068f,.056f)
    },1,4,5);

    for (float h : {-1.f,1.f}) {
        // A textured grip follows the knee scallop below the tank shoulder.
        kiteLoft(g,rubber(0x302d32),{
            kiteBlade(-.067f,.117f,.819f,.122f,.796f,.110f,.776f,.009f),
            kiteBlade(-.019f,.136f,.850f,.142f,.827f,.121f,.748f,.015f),
            kiteBlade( .041f,.161f,.879f,.166f,.854f,.126f,.741f,.014f),
            kiteBlade( .092f,.175f,.857f,.176f,.845f,.153f,.776f,.016f),
            kiteBlade( .114f,.178f,.837f,.179f,.832f,.172f,.815f,.013f)
        },h,2,2);
    }

    const V3 cap{.169f,0,1.026f};
    g.tube(cap-Up*.010f,cap+Up*.001f,.057f,kiteSeal,32);
    g.tube(cap+Up*.001f,cap+Up*.003f,.052f,kiteAlloy,32);
    g.tube(cap+Up*.003f,cap+Up*.004f,.038f,kiteCast,24);
    g.tube(cap+Up*.004f,cap+Up*.006f,.032f,steel(0x81858b),24);
    g.beam(cap+V3{-.021f,0,.006f},cap+V3{.009f,0,.006f},.019f,.004f,kiteSeal);
    for (int i=0; i<6; ++i) {
        const V3 p=cap+V3{dir(i*Tau/6)*.045f,.003f};
        g.tube(p,p+Up*.0015f,.0035f,kiteCast,6);
    }
}

void kiteSaddle(Geo g) {
    kiteLoft(g,kiteIvory,{
        kiteHull(-.672f,.861f,.855f,.808f,.801f,.115f,.089f),
        kiteHull(-.537f,.853f,.842f,.751f,.741f,.149f,.120f),
        kiteHull(-.416f,.803f,.793f,.707f,.696f,.151f,.120f),
        kiteHull(-.269f,.783f,.778f,.677f,.646f,.129f,.112f),
        kiteHull(-.134f,.789f,.781f,.706f,.687f,.105f,.093f),
        kiteHull(-.036f,.816f,.806f,.747f,.707f,.106f,.097f)
    });
    kiteLoft(g,rubber(0x29272b),{
        kiteHull(-.610f,.877f,.873f,.842f,.835f,.117f,.112f),
        kiteHull(-.510f,.880f,.870f,.810f,.792f,.147f,.132f),
        kiteHull(-.420f,.841f,.829f,.790f,.777f,.148f,.134f),
        kiteHull(-.302f,.820f,.814f,.775f,.762f,.133f,.123f),
        kiteHull(-.210f,.821f,.816f,.771f,.758f,.119f,.110f),
        kiteHull(-.116f,.832f,.823f,.783f,.771f,.110f,.097f),
        kiteHull(-.071f,.849f,.832f,.799f,.786f,.098f,.090f)
    },1,3,4);
}

// The two rear lenses share a narrow gasket between the bars.
void kiteLens(Geo g, float x, V2 a, V2 b, float width, Mat lens) {
    const V3 out{x<0 ? -1.f : 1.f,0,0};
    const V3 p{x,a.x,a.y}, q{x,b.x,b.y};
    const V3 along=unit(q-p), across=cross(out,along);
    auto rim = [&](float depth, float extra) {
        V3 l=p-out*depth-along*extra, r=q-out*depth+along*extra;
        V3 h=across*(width*.5f+extra);
        return std::array{l-h,r-h,r+h,l+h};
    };
    auto walls = [&](auto back, auto front, Mat m) {
        for (int i=0; i<4; ++i) {
            int j=(i+1)%4;
            g.quad(back[i],back[j],front[j],front[i],m);
        }
    };
    const auto base=rim(.044f,.005f), face=rim(0,0);
    const auto edge=rim(.004f,.001f);
    walls(base,edge,kiteSeal);
    walls(edge,face,lens.glow>0 ? Mat{0xae161e,.23f} : kiteCast);
    g.quad(face[0],face[1],face[2],face[3],lens);
    g.quad(base[3],base[2],base[1],base[0],kiteCarbon);
}

void kiteTail(Geo g, Mat paint) {
    // The cap spans only the last few centimetres of the hollow tail.
    kiteLoft(g,paint,{
        kiteHull(-1.050f,.982f,.981f,.975f,.973f,.092f,.089f),
        kiteHull(-1.023f,.989f,.986f,.970f,.968f,.109f,.097f),
        kiteHull(-.995f,.985f,.982f,.965f,.962f,.114f,.098f),
        kiteHull(-.980f,.977f,.975f,.967f,.965f,.113f,.098f)
    },1,2,3);
    kiteLoft(g,kiteCarbon,{
        kiteHull(-1.035f,.904f,.899f,.862f,.854f,.022f,.012f),
        kiteHull(-.985f,.894f,.891f,.850f,.846f,.039f,.025f),
        kiteHull(-.794f,.851f,.846f,.799f,.792f,.098f,.071f),
        kiteHull(-.623f,.844f,.834f,.765f,.751f,.116f,.089f),
        kiteHull(-.458f,.785f,.781f,.722f,.701f,.119f,.098f)
    },1,3,2);
    for (float h : {-1.f,1.f}) {
        kiteLoft(g,paint,{
            kiteBlade(-1.038f,.099f,.980f,.111f,.957f,.098f,.928f,.017f),
            kiteBlade(-.986f,.111f,.977f,.124f,.942f,.092f,.897f,.026f),
            kiteBlade(-.859f,.122f,.957f,.144f,.915f,.104f,.843f,.039f),
            kiteBlade(-.700f,.127f,.924f,.153f,.880f,.106f,.798f,.046f),
            kiteBlade(-.568f,.128f,.884f,.157f,.842f,.114f,.760f,.042f),
            kiteBlade(-.458f,.139f,.822f,.151f,.808f,.145f,.797f,.019f)
        },h);
        kiteLoft(g,kiteIvory,{
            kiteBlade(-.980f,.113f,.918f,.117f,.909f,.095f,.896f,.011f),
            kiteBlade(-.828f,.139f,.892f,.144f,.872f,.100f,.827f,.025f),
            kiteBlade(-.651f,.154f,.855f,.155f,.824f,.111f,.764f,.033f),
            kiteBlade(-.531f,.154f,.823f,.156f,.800f,.126f,.740f,.028f),
            kiteBlade(-.426f,.150f,.780f,.151f,.760f,.129f,.720f,.020f)
        },h,3,2);
        kiteBend(g,{-.963f,.122f*h,.919f},{-.825f,.146f*h,.893f},
                 {-.672f,.156f*h,.871f},{-.509f,.153f*h,.810f},.002f,kiteSeal);
        g.beam({-1.012f,.015f*h,.883f},{-1.012f,.095f*h,.950f},.032f,.053f,kiteCarbon);
        g.beam({-1.003f,.046f*h,.891f},{-.753f,.100f*h,.821f},.024f,.029f,kiteCast);
        // Fold the underside of the cap down behind the running lights.
        // The gap between the returns stays open through the tail.
        const V3 foot{-1.028f,.021f*h,.914f}, tip{-1.028f,.086f*h,.970f};
        const V3 heel{-1.013f,.039f*h,.970f};
        if (h>0) g.tri(foot,heel,tip,kiteCarbon);
        else g.tri(foot,tip,heel,kiteCarbon);
        g.beam(foot,heel,.008f,.006f,kiteAlloy);
        kiteLens(g,-1.039f,{.018f*h,.902f},{.092f*h,.965f},.015f,lit(0xff1527,3));
        kiteLens(g,-1.039f,{.014f*h,.871f},{.089f*h,.934f},.021f,{0x48121c,.17f,.28f});
    }
}

// The screen bows forward at its center. The lower edge follows the nose
// and the free edge curves back above the instruments.
void kiteScreen(Geo g, float height) {
    auto point = [=](float u, float v) {
        float edge=v*v, rise=u*(2-u);
        return V3{lerp(.840f,.631f,u)-edge*lerp(.125f,.158f,u),
                  v*lerp(.181f,.170f,u),
                  lerp(.891f,height,rise)-edge*lerp(.022f,.151f*edge*edge,u)};
    };
    // One sees through it from the road. The rider looks past its edge.
    kiteSkin(g,15,26,clear(46),-1,[&](int i, int j) {
        return point(i/15.f,j/13.f-1);
    },false,false);
    for (float h : {-1.f,1.f}) {
        kitePipe(g,[&](float t){return point(t,h);},.006f,kiteSeal,14,6);
        kiteBend(g,{.489f,.162f*h,.892f},{.536f,.184f*h,.932f},
                 {.656f,.185f*h,.933f},{.702f,.174f*h,.887f},.009f,kiteCarbon,9);
        for (float t : {.10f,.36f,.63f}) {
            V3 p=point(t,h);
            const V3 n{0,h,0};
            g.cone(p,p+n*.007f,.010f,.007f,kiteCast,10);
            g.tube(p+n*.007f,p+n*.009f,.005f,kiteMachined,6);
        }
    }
    kitePipe(g,[&](float t){return point(1,2*t-1);},.003f,kiteAlloy,26,6);

    // The late train courier pass follows the curve of the screen.
    auto pass = [&](float x, float y) {
        x=1-x;
        const float u=.144f+.121f*y+.019f*x, v=.408f+.285f*x-.043f*y;
        return point(u,v)+V3{.0016f,0,.0014f};
    };
    constexpr Mat stock{0xeedab2,.62f}, ink{0x295373,.48f};
    auto strip = [&](float x0, float x1, float y0, float y1, Mat m) {
        g.quad(pass(x0,y0),pass(x0,y1),pass(x1,y1),pass(x1,y0),m);
    };
    for (float x : {0.f,.25f,.5f,.75f}) {
        strip(x,x+.25f,0,.65f,stock);
        strip(x,x+.25f,.65f,.9f,ink);
        strip(x,x+.25f,.9f,1,stock);
    }
    const V3 read=unit(pass(1,.32f)-pass(0,.32f));
    const V3 up=unit(pass(.5f,1)-pass(.5f,0));
    g.text(pass(.5f,.32f)+unit(cross(up,read))*.0014f,read,up,"RAIL",.013f,ink);
}

void kiteMirror(Geo g, float h, Mat paint) {
    const V3 base{.695f,.181f*h,.893f}, hinge{.709f,.210f*h,.927f};
    const V3 neck{.744f,.251f*h,.991f};
    g.cone(base,hinge,.024f,.014f,kiteCarbon,12);
    g.tube(hinge-V3{.016f,0,0},hinge+V3{.016f,0,0},.015f,kiteCast,12);
    g.tube(hinge+V3{.016f,0,0},hinge+V3{.019f,0,0},.008f,kiteMachined,6);
    g.cone(hinge,neck,.012f,.009f,kiteCarbon,10);
    g.cone(lerp(hinge,neck,.78f),neck,.012f,.017f,kiteCast,10);

    // Roll the outer tips up, rake the glass in toward the rider, then
    // wrap one continuous teardrop perimeter around the lens and shell.
    Geo pod=g.local({.727f,.290f*h,1.015f},.17f*h,-.155f,-.195f*h);
    auto rim = [&](float x, float scale, float a) {
        const float y=std::sin(a), z=std::cos(a);
        return V3{x,h*scale*.069f*y,scale*.033f*z*(1+.22f*y+.20f*y*y)};
    };
    constexpr int sides=20;
    auto band = [&](V2 a, V2 b, Mat m) {
        kiteSkin(pod,1,sides,m,h,[&](int i,int j) {
            const V2 p=i ? b : a;
            return rim(p.x,p.y,Tau*j/sides);
        },true,false);
    };
    constexpr V2 glassEdge{-.012f,.834f}, lip{-.016f,.882f}, rimEdge{-.014f,.954f};
    constexpr V2 seam{-.004f,1}, belt{.001f,1}, tip{.043f,.20f};
    band(glassEdge,lip,kiteSeal);
    band(lip,rimEdge,kiteMachined);
    band(rimEdge,seam,kiteCarbon);
    band(seam,belt,kiteIvory);
    kiteSkin(pod,5,sides,paint,h,[&](int i,int j) {
        const float t=i/5.f;
        return rim(lerp(belt.x,tip.x,t*(2-t)),lerp(belt.y,tip.y,t*t),Tau*j/sides);
    },true,false);
    for (int j=0; j<sides; ++j) {
        const float a=Tau*j/sides, b=Tau*((j+1)%sides)/sides;
        auto cap = [&](V2 edge,float x,Mat m,bool reverse) {
            V3 p=rim(edge.x,edge.y,a), q=rim(edge.x,edge.y,b);
            if (reverse) std::swap(p,q);
            pod.tri({x,0,0},p,q,m);
        };
        cap(glassEdge,glassEdge.x,glass(0xa3c3d4),h<0);
        cap(tip,tip.x,paint,h>0);
    }
}

void kiteHeadlight(Geo g,float side) {
    // The inner point follows the intake, the sill follows the ivory return.
    const auto panel=[&](V3 a,V3 b,V3 c,V3 d,Mat m) {
        a.y*=side; b.y*=side; c.y*=side; d.y*=side;
        if (side>0) g.quad(a,b,c,d,m);
        else g.quad(d,c,b,a,m);
    };
    const auto bezel=[](float x,float scale) {
        const V3 center{x,.106f,.800f};
        return std::array{center+scale*V3{0,-.065f,-.044f},center+scale*V3{0,.051f,-.002f},
                          center+scale*V3{0,.055f,.032f},center+scale*V3{0,-.029f,.026f}};
    };
    auto rim=bezel(.850f,1);
    panel(rim[3],rim[2],rim[1],rim[0],kiteCarbon);
    const auto fold=[&](float x,float scale,Mat m) {
        const auto next=bezel(x,scale);
        for(int i=0;i<4;++i) {
            const int j=(i+1)%4;
            panel(rim[i],rim[j],next[j],next[i],m);
        }
        rim=next;
    };
    fold(.886f,1,kiteSeal);
    fold(.889f,.94f,kiteMachined);
    fold(.883f,.86f,kiteCast);
    panel(rim[0],rim[1],rim[2],rim[3],glass(0x15202b));
    // A hooked running light over two stepped, forward-facing reflector cups.
    const Mat guide=lit(0xd1edff,3.1f);
    panel({.888f,.058f,.774f},{.889f,.080f,.804f},{.889f,.085f,.820f},{.888f,.070f,.795f},guide);
    panel({.889f,.080f,.804f},{.888f,.151f,.819f},{.888f,.151f,.826f},{.889f,.085f,.820f},guide);
    for(int i=0;i<2;++i) {
        const V3 p{.882f,.101f+.034f*i,.795f+.010f*i};
        const V3 w{0,.016f,.005f},h{0,0,.012f-.003f*i},rise{.014f,0,0};
        const V3 a=p-.8f*w-.56f*h+rise,b=p+.8f*w-.56f*h+rise;
        const V3 c=p+.8f*w+.56f*h+rise,d=p-.8f*w+.56f*h+rise;
        panel(p-w-h,p+w-h,b,a,kiteAlloy);
        panel(p+w-h,p+w+h,c,b,kiteCast);
        panel(p+w+h,p-w+h,d,c,kiteMachined);
        panel(p-w+h,p-w-h,a,d,kiteCast);
        panel(a,b,c,d,lit(0xfff7eb,i==0 ? 7.f : 4.f));
    }
}

void kiteNose(Geo g, Mat paint) {
    kiteLoft(g,paint,{
        kiteHull(.662f,.892f,.886f,.846f,.838f,.157f,.137f),
        kiteHull(.743f,.925f,.905f,.852f,.841f,.193f,.156f),
        kiteHull(.823f,.915f,.890f,.849f,.844f,.188f,.135f),
        kiteHull(.862f,.886f,.872f,.845f,.840f,.171f,.118f),
        kiteHull(.889f,.864f,.857f,.844f,.841f,.099f,.074f)
    });
    // The two intake walls converge under the headlamps. Leave a real
    // passage between them and terminate it at a recessed grille.
    for (float h : {-1.f,1.f}) {
        kiteLoft(g,paint,{
            kiteBlade(.691f,.176f,.891f,.223f,.825f,.142f,.736f,.048f),
            kiteBlade(.771f,.167f,.903f,.211f,.822f,.087f,.725f,.061f),
            kiteBlade(.849f,.146f,.884f,.198f,.813f,.046f,.720f,.041f),
            kiteBlade(.874f,.138f,.856f,.182f,.811f,.026f,.727f,.022f)
        },h);
        kiteHeadlight(g,h);
        kiteLoft(g,kiteIvory,{
            kiteBlade(.617f,.221f,.786f,.222f,.779f,.215f,.775f,.015f),
            kiteBlade(.695f,.218f,.806f,.221f,.790f,.155f,.737f,.023f),
            kiteBlade(.760f,.214f,.824f,.210f,.798f,.093f,.717f,.026f),
            kiteBlade(.838f,.191f,.815f,.170f,.779f,.046f,.713f,.021f),
            kiteBlade(.882f,.168f,.797f,.113f,.756f,.025f,.721f,.017f)
        },h,3,2);
        const V3 a{.888f,.009f*h,.737f}, b{.882f,.076f*h,.843f};
        const V3 c{.765f,.056f*h,.844f}, d{.765f,.007f*h,.757f};
        if (h>0) g.quad(a,b,c,d,kiteCarbon);
        else g.quad(d,c,b,a,kiteCarbon);
        g.tube(a,b,.006f,paint,8);
        const V3 reveal{-.005f,-.006f*h,.003f};
        g.tube(a+reveal,b+reveal,.0025f,kiteAlloy,6);
        const V3 corner{.878f,.172f*h,.841f}, lip{.876f,.166f*h,.790f};
        if (h>0) g.quad(a,lip,corner,b,kiteSeal);
        else g.quad(b,corner,lip,a,kiteSeal);
        g.tube(b,corner,.006f,paint,8);
        g.tube(corner,lip,.009f,paint,10);
        g.tube(a,lip,.006f,kiteIvory,8);
    }
    g.tri({.765f,0,.745f},{.765f,.064f,.847f},{.765f,-.064f,.847f},kiteSeal);
    for (int i=-3; i<=3; ++i)
        g.tube({.768f,.014f*i,.752f+.022f*std::abs(i)},{.768f,.014f*i,.844f},.002f,kiteCast,5);
    for (int i=1; i<=4; ++i) {
        const float z=.756f+.018f*i, w=.006f+.010f*i;
        g.beam({.771f,-w,z},{.771f,w,z},.005f,.003f,steel(0x7e8385));
    }
    g.tube({.886f,-.027f,.729f},{.886f,.027f,.729f},.012f,paint,12);
    kiteLoft(g,kiteCarbon,{
        kiteHull(.792f,.742f,.739f,.724f,.721f,.078f,.056f),
        kiteHull(.860f,.731f,.728f,.708f,.704f,.070f,.048f),
        kiteHull(.900f,.724f,.723f,.715f,.711f,.037f,.032f)
    },1,2,2);
}

void kiteFairing(Geo g, float h, Mat paint) {
    // Two independently rolled edges leave a long extractor slot behind
    // the radiator. The lower line rises around the fork and tire envelope.
    kiteLoft(g,paint,{
        kiteBlade(.121f,.150f,.730f,.175f,.717f,.165f,.701f,.019f),
        kiteBlade(.183f,.184f,.792f,.199f,.721f,.193f,.664f,.029f),
        kiteBlade(.305f,.174f,.855f,.226f,.726f,.213f,.607f,.042f),
        kiteBlade(.409f,.161f,.886f,.245f,.736f,.229f,.565f,.037f),
        kiteBlade(.492f,.157f,.903f,.252f,.771f,.210f,.616f,.038f),
        kiteBlade(.581f,.151f,.918f,.245f,.807f,.186f,.682f,.032f),
        kiteBlade(.684f,.160f,.914f,.224f,.829f,.144f,.734f,.025f),
        kiteBlade(.749f,.158f,.894f,.203f,.834f,.154f,.757f,.021f)
    },h,3,3);
    kiteLoft(g,kiteIvory,{
        kiteBlade(.138f,.181f,.718f,.184f,.714f,.181f,.707f,.008f),
        kiteBlade(.228f,.213f,.762f,.217f,.737f,.213f,.712f,.012f),
        kiteBlade(.331f,.233f,.799f,.236f,.757f,.233f,.725f,.017f),
        kiteBlade(.462f,.249f,.837f,.256f,.795f,.254f,.751f,.016f),
        kiteBlade(.571f,.234f,.866f,.248f,.834f,.249f,.799f,.016f),
        kiteBlade(.685f,.217f,.881f,.225f,.855f,.227f,.831f,.015f),
        kiteBlade(.744f,.211f,.865f,.214f,.848f,.212f,.836f,.010f),
        kiteBlade(.807f,.200f,.853f,.203f,.850f,.201f,.847f,.008f)
    },h,3,2);
    kiteLoft(g,kiteCarbon,{
        kiteBlade(.125f,.167f,.668f,.174f,.635f,.166f,.582f,.015f),
        kiteBlade(.210f,.187f,.665f,.184f,.562f,.167f,.463f,.023f),
        kiteBlade(.321f,.208f,.634f,.195f,.504f,.153f,.349f,.022f),
        kiteBlade(.411f,.221f,.596f,.207f,.544f,.202f,.501f,.021f)
    },h,2,2);
    kiteLoft(g,paint,{
        kiteBlade(.100f,.175f,.609f,.181f,.596f,.177f,.579f,.012f),
        kiteBlade(.194f,.198f,.579f,.208f,.507f,.189f,.433f,.026f),
        kiteBlade(.259f,.216f,.539f,.225f,.421f,.151f,.251f,.032f),
        kiteBlade(.318f,.218f,.505f,.214f,.371f,.146f,.237f,.034f),
        kiteBlade(.371f,.216f,.520f,.205f,.408f,.167f,.296f,.028f),
        kiteBlade(.418f,.229f,.582f,.222f,.543f,.209f,.490f,.029f)
    },h);
    for (int i=0; i<3; ++i) {
        V3 p{.236f+.044f*i,(.199f+.009f*i)*h,.657f-.016f*i};
        const V3 foot=p+V3{.043f,-.002f*h,-.130f+.007f*i};
        g.beam(p,foot,.022f,.008f,kiteCast);
        const V3 edge{0,.011f*h,0};
        g.tube(p+edge,foot+edge,.003f,kiteAlloy,6);
    }
    kiteBend(g,{.108f,.181f*h,.600f},{.177f,.199f*h,.602f},
             {.235f,.216f*h,.538f},{.303f,.217f*h,.511f},.002f,kiteSeal);
    for (V3 p : {V3{.319f,.226f*h,.706f}, V3{.483f,.245f*h,.700f}, V3{.269f,.224f*h,.423f}}) {
        g.tube(p,p+V3{0,.003f*h,0},.006f,kiteAlloy,10);
        g.tube(p+V3{0,.003f*h,0},p+V3{0,.004f*h,0},.003f,kiteSeal,6);
    }
}

void kiteFrame(Geo g, float h) {
    // Relieve the left spar under the top run of the chain.
    const float relief=h<0 ? .013f : 0;
    kiteLoft(g,kiteCast,{
        kiteBlade(-.223f,.119f,.471f,.138f-relief,.431f,.131f,.387f,.041f),
        kiteBlade(-.160f,.119f,.597f,.148f-relief,.456f,.139f-relief,.359f,.049f),
        kiteBlade(-.065f,.117f,.691f,.147f,.606f,.148f-relief,.465f,.042f),
        kiteBlade( .113f,.127f,.736f,.164f,.680f,.153f,.581f,.039f),
        kiteBlade( .274f,.140f,.786f,.158f,.713f,.151f,.656f,.036f),
        kiteBlade( .459f,.044f,.847f,.085f,.799f,.062f,.747f,.041f)
    },h,3,2);
    g.tube({-.167f,.116f*h,.513f},{-.578f,.089f*h,.788f},.018f,kiteCast);
    g.tube({-.577f,.089f*h,.788f},{-.043f,.107f*h,.657f},.016f,kiteCast);
    g.tube({-.335f,.103f*h,.621f},{-.302f,.102f*h,.722f},.011f,kiteCast,8);
    g.tube({-.146f,(.143f-relief)*h,.466f},{-.036f,.144f*h,.630f},.009f,kiteAlloy,8);
    g.tube({-.036f,.144f*h,.630f},{.126f,.161f*h,.691f},.009f,kiteAlloy,8);
    for (V3 p : {V3{-.164f,(.145f-relief)*h,.439f}, V3{-.030f,.146f*h,.616f}}) {
        const V3 out{0,h,0};
        g.tube(p-out*.010f,p+out*.006f,.029f,kiteCast,14);
        g.cone(p+out*.006f,p+out*.008f,.025f,.021f,kiteMachined,14);
        g.tube(p+out*.008f,p+out*.009f,.019f,kiteSeal,12);
        g.tube(p+out*.009f,p+out*.013f,.014f,kiteAlloy,6);
        g.tube(p+out*.013f,p+out*.014f,.007f,kiteSeal,6);
    }
}

void kiteCover(Geo g, V3 p, V3 n, float r) {
    constexpr Mat magnesium=steel(0xaa825c,.38f);
    g.tube(p-.056f*n,p+.006f*n,r,kiteSeal,32);
    g.cone(p+.006f*n,p+.019f*n,r,r*.91f,kiteCast,32);
    g.cone(p+.019f*n,p+.031f*n,r*.76f,r*.68f,magnesium,32);
    g.tube(p+.031f*n,p+.033f*n,r*.58f,steel(0x725446,.42f),28);
    g.torus(p+.033f*n,n,r*.51f,.0025f,kiteBronze,28,5);
    g.tube(p+.033f*n,p+.038f*n,.017f,kiteCast,12);
    g.tube(p+.038f*n,p+.041f*n,.010f,kiteMachined,6);
    g.tube(p+.041f*n,p+.042f*n,.005f,kiteSeal,6);
    for (int i=0; i<8; ++i) {
        const V2 d=dir((i+.5f)*Tau/8);
        const V3 radial{d.x,0,d.y};
        const V3 lug=p+radial*(r*.85f);
        g.cone(lug+.014f*n,lug+.022f*n,.012f,.010f,kiteCast,10);
        g.tube(lug+.022f*n,lug+.027f*n,.0065f,kiteMachined,6);
        g.tube(lug+.027f*n,lug+.028f*n,.003f,kiteSeal,6);
        const V3 foot=p+radial*(r*.59f)+.031f*n;
        g.beam(foot,lug+.019f*n,.005f,.005f,magnesium);
    }
    // Oil level window in the clutch side of the casting.
    if (n.y>0) {
        const V3 sight=p+V3{-.016f,.032f,-.036f};
        g.tube(sight,sight+.004f*n,.014f,kiteAlloy,16);
        g.tube(sight+.004f*n,sight+.005f*n,.011f,glass(0x5c321c),16);
        g.beam(sight+V3{-.011f,.005f,0},sight+V3{.011f,.005f,0},.002f,.002f,kiteBronze);
    }
}

constexpr V3 kiteCountershaft{-.108f,-.155f,.401f};

void kiteEngine(Geo g) {
    kiteLoft(g,steel(0x3c3e44,.46f),{
        kiteHull(-.154f,.515f,.493f,.354f,.334f,.095f,.089f),
        kiteHull(-.112f,.556f,.534f,.300f,.263f,.131f,.112f),
        kiteHull( .004f,.578f,.560f,.248f,.219f,.153f,.106f),
        kiteHull( .153f,.591f,.572f,.264f,.237f,.143f,.112f),
        kiteHull( .215f,.571f,.547f,.364f,.332f,.125f,.098f)
    },1,2,3);
    const V3 inboard{0,1,0};
    g.cone(kiteCountershaft+.066f*inboard,kiteCountershaft+.012f*inboard,.045f,.031f,kiteCast,16);
    g.tube(kiteCountershaft+.013f*inboard,kiteCountershaft,.020f,kiteAlloy,12);
    for (int i=0; i<4; ++i) {
        const float y=(i-1.5f)*.075f;
        const V3 base{.086f,y,.441f}, head{.176f,y,.628f};
        g.tube(base,head,.046f,kiteCast,12);
        g.tube(head,head+V3{.017f,0,.046f},.052f,steel(0x34363d),12);
    }
    for (float h : {-1.f,1.f}) {
        const V3 n{0,h,0};
        const V3 p{h>0 ? .021f : .088f,.154f*h,.412f};
        kiteCover(g,p,n,h>0 ? .114f : .098f);
        for (int i=0; i<5; ++i) {
            V3 a{.027f+.009f*i,.143f*h,.508f+.018f*i};
            const V3 b=a+V3{.185f,0,-.059f};
            g.beam(a,b,.031f,.006f,kiteCast);
            g.beam(a+.016f*n,b+.016f*n,.002f,.004f,kiteAlloy);
        }
        kiteBend(g,{-.098f,.153f*h,.509f},{-.038f,.179f*h,.561f},
                 {.200f,.187f*h,.534f},{.208f,.132f*h,.635f},.009f,kiteSeal);
    }
    Geo rad=g.local({.334f,0,.593f},0,-.276f);
    rad.box({},{.038f,.297f,.188f},kiteSeal);
    for (int i=-8; i<=8; ++i)
        rad.beam({.021f,-.149f,i*.010f},{.021f,.149f,i*.010f},.004f,.003f,kiteCast);
    for (float h : {-1.f,1.f}) {
        rad.tube({0,.147f*h,-.090f},{0,.147f*h,.090f},.023f,kiteCast,10);
        for (float z : {-.075f,.075f})
            rad.tube({0,.147f*h,z-.006f},{0,.147f*h,z+.006f},.025f,kiteAlloy,10);
    }
}

void kiteExhaust(Geo g) {
    // Each primary starts at a separate port and turns underneath the sump.
    for (int i=0; i<4; ++i) {
        const float y=(i-1.5f)*.073f;
        const V3 a{.198f,y,.552f}, b{.288f,y,.328f}, c{.116f,y*.72f,.180f};
        g.tube(a,a+V3{.052f,0,-.021f},.027f,kiteCast,10);
        kiteBend(g,a,{.298f,y,.520f},{.295f,y,.418f},b,.021f,steel(0x967571),9);
        kiteBend(g,b,{.279f,y,.212f},{.235f,y,.181f},c,.021f,steel(0xc9a473),9);
        const V3 weldAxis=unit(V3{-.009f,0,-.106f});
        g.tube(b-.004f*weldAxis,b+.004f*weldAxis,.0225f,steel(0x8a7063),10,false);
        g.tube(c,c+V3{-.027f,0,0},.024f,kiteCast,10);
        kiteBend(g,c,{.021f,y*.72f,.18f},{.011f,.021f+y*.6f,.18f},
                 {-.066f,.076f+y*.21f,.185f},.021f,kiteBronze,7);
    }
    g.cone({-.052f,.064f,.182f},{-.128f,.113f,.196f},.050f,.034f,kiteCast,16);
    kiteBend(g,{-.125f,.110f,.196f},{-.190f,.154f,.205f},
             {-.218f,.169f,.209f},{-.288f,.173f,.238f},.034f,kiteBronze);
    Geo can=g.local({-.263f,.178f,.226f},-.101f,-.395f);
    kiteLoft(can,steel(0xb4aa9c,.32f),{
        kiteHull(-.356f,.057f,.049f,-.042f,-.051f,.050f,.036f),
        kiteHull(-.323f,.067f,.054f,-.051f,-.061f,.058f,.042f),
        kiteHull(-.070f,.064f,.051f,-.052f,-.062f,.058f,.043f),
        kiteHull(-.032f,.048f,.039f,-.036f,-.048f,.046f,.030f),
        kiteHull( .009f,.034f,.025f,-.026f,-.034f,.034f,.025f)
    },1,2,3);
    for (float x : {-.321f,-.086f}) {
        kiteLoft(can,kiteCarbon,{
            kiteHull(x-.010f,.070f,.056f,-.055f,-.064f,.060f,.045f),
            kiteHull(x+.010f,.070f,.056f,-.055f,-.064f,.060f,.045f)
        },1,1,3);
        can.tube({x,.059f,0},{x,.064f,0},.006f,kiteMachined,8);
        can.tube({x,.064f,0},{x,.065f,0},.003f,kiteSeal,6);
    }
    // Two folded rails and four angled webs form an open heat shield.
    constexpr Mat shield=steel(0x514f50,.35f);
    can.beam({-.317f,.047f,.042f},{-.083f,.047f,.042f},.015f,.008f,shield);
    can.beam({-.317f,.060f,.012f},{-.083f,.060f,.012f},.008f,.009f,shield);
    for (float x : {-.301f,-.239f,-.177f,-.115f}) {
        const V3 a{x-.012f,.060f,.012f}, b{x+.024f,.047f,.042f};
        can.beam(a,b,.011f,.007f,shield);
        can.tube(a+V3{0,.004f,0},b+V3{0,.004f,0},.002f,kiteAlloy,6,false);
    }
    const V3 port{-.388f,0,0}, axis{1,0,0};
    can.cone(port,port+.039f*axis,.042f,.051f,kiteCarbon,28,false);
    can.torus(port,axis,.038f,.004f,kiteAlloy,28,6);
    can.cone(port+.002f*axis,port+.030f*axis,.035f,.030f,kiteSeal,24,false);
    can.tube(port+.028f*axis,port+.034f*axis,.036f,kiteSeal,24);
    can.torus(port+.016f*axis,axis,.026f,.002f,steel(0x78675c),24,5);
    can.tube(port+.016f*axis,port+.029f*axis,.025f,kiteCast,24,false);
    // Radial webs hold the inner baffle off the tapered exhaust wall.
    for (V3 radial : {V3{0,0,1},V3{0,.866f,-.5f},V3{0,-.866f,-.5f}}) {
        const V3 seat=port+.018f*axis;
        can.beam(seat+.026f*radial,seat+.034f*radial,.005f,.004f,kiteCast);
    }
    g.tube({-.342f,.176f,.304f},{-.281f,.141f,.433f},.011f,kiteCast,8);
}

template<class Build>
Mesh kitePart(Build build) {
    Mesh result;
    build(Geo{result});
    return result;
}

void kiteGuard(Geo g) {
    const auto& s=spec(Model::Kite);
    const Mat paint=lacquer(s.color);
    for (float h : {-1.f,1.f}) {
        const V3 out{0,h,0}, axle=.096f*out;
        g.tube(.061f*out,axle+.031f*out,.031f,kiteCast,12);
        g.tube(axle+.031f*out,axle+.038f*out,.021f,kiteAlloy,10);
        g.tube(axle+.038f*out,axle+.039f*out,.012f,kiteSeal,6);
        g.beam(axle+V3{-.020f,0,.050f},axle+V3{-.130f,-.030f*h,.067f},.025f,.031f,kiteCast);
        const V3 foot=axle+V3{-.015f,0,.040f};
        g.beam(foot,foot+V3{.037f,0,-.034f},.041f,.016f,kiteCast);
        for (float z : {.033f,.059f}) {
            const V3 pinch=axle+V3{.029f-.373f*z,0,z};
            g.tube(pinch,pinch+.025f*out,.009f,kiteCast,8);
            g.tube(pinch+.025f*out,pinch+.029f*out,.006f,kiteMachined,6);
        }
    }
    // Crosswise radius follows the rounded tread, with an open trailing skirt.
    auto guard = [&](float t, float v, float clearance) {
        const float a=lerp(-1.18f+.09f*v*v,.93f-.19f*v*v,t);
        const float b=v*lerp(1.34f,.95f,t);
        float radius=s.frontRadius-.060f+(.082f+clearance)*std::cos(b);
        return V3{radius*std::sin(a),(.082f+clearance)*std::sin(b),radius*std::cos(a)};
    };
    // Split the paint at the inlay. Keep the underside inside the rolled edge.
    auto dart = [](float t) { return lerp(.29f,.075f,smooth(.43f,1,t)); };
    kiteSkin(g,16,4,kiteIvory,1,[&](int i,int j) {
        return guard(i/16.f,dart(i/16.f)*(j*.5f-1),.005f);
    },false,false);
    kiteSkin(g,16,10,kiteCarbon,-1,[&](int i,int j) {
        return guard(i/16.f,j/5.f-1,0);
    },false,false);
    for (float h : {-1.f,1.f}) {
        kiteSkin(g,16,5,paint,h,[&](int i,int j) {
            return guard(i/16.f,h*lerp(dart(i/16.f),1.f,j/5.f),.005f);
        },false,false);
        kitePipe(g,[&](float t){return guard(t,h,.0025f);},.003f,kiteCarbon,16,5);
        const V3 brace=guard(.385f,h,.0025f);
        const V3 clamp{-.047f,.097f*h,.105f};
        g.beam(brace,clamp,.016f,.028f,kiteCast);
        g.beam(guard(.295f,h,.0025f),lerp(brace,clamp,.62f),.010f,.015f,kiteAlloy);
        const V3 boss=lerp(brace,clamp,.62f), out{0,h,0};
        g.tube(boss,boss+.014f*out,.011f,kiteCast,10);
        g.tube(boss+.014f*out,boss+.018f*out,.007f,kiteMachined,6);
    }
    for (float end : {0.f,1.f})
        kitePipe(g,[&](float t){return guard(end,2*t-1,.0025f);},.004f,kiteCarbon,14,6);
}

void kiteForks(Geo g, const Frame& wheel) {
    static const Mesh lower=kitePart(kiteGuard);
    g.mesh.append(lower,g.frame.compose(wheel));
    // The lower yoke steers with the wheel. Both stanchions keep their
    // lateral clearance to the tread through lock and full compression.
    const float rise=.771f-wheel.origin.z;
    const V3 crown=wheel.point({-.373f*rise,0,rise});
    g.tube(crown-.116f*wheel.y,crown+.116f*wheel.y,.030f,kiteCast,12);
    g.tube(crown,{.454f,0,.908f},.045f,kiteCast,12);
    for (float h : {-1.f,1.f}) {
        const V3 axle=wheel.point({0,.096f*h,0});
        const V3 seat=crown+wheel.y*(.096f*h);
        const V3 head{.451f,.096f*h,.994f};
        const V3 axis=unit(seat-axle);
        // The seals and upper sleeves stay with the clamp while the polished
        // stanchion disappears into them as the front wheel rises.
        g.tube(axle,axle+axis*.114f,.027f,kiteCast,10);
        g.tube(axle+axis*.114f,seat-axis*.185f,.020f,kiteAlloy,10,false);
        g.cone(axle+axis*.107f,axle+axis*.121f,.028f,.022f,kiteMachined,12);
        g.tube(seat-axis*.203f,seat-axis*.180f,.031f,kiteSeal,12);
        g.tube(seat-axis*.180f,seat,.026f,steel(0xd3a657,.27f),12,false);
        g.tube(seat-axis*.180f,seat-axis*.164f,.030f,kiteBronze,10);
        g.tube(seat-axis*.187f,seat-axis*.182f,.032f,kiteMachined,12,false);
        g.tube(seat-axis*.154f,seat-axis*.148f,.027f,kiteSeal,12,false);
        g.tube(seat-axis*.021f,seat+axis*.025f,.035f,kiteCast,10);
        g.tube(seat,head,.026f,steel(0xd3a657,.27f),10,false);
        kiteBend(g,wheel.point({-.142f,.067f*h,.075f}),wheel.point({-.202f,.117f*h,.167f}),
                 {.641f,.131f*h,.633f},{.466f,.113f*h,.967f},.004f,kiteSeal,7);
    }
}

constexpr V3 kitePivot{-.174f,0,.426f};
constexpr V3 kiteBottom{-.320f,.069f,.436f};
constexpr V3 kiteTop{-.159f,.069f,.664f};

void kiteArm(Geo g) {
    const auto& s=spec(Model::Kite);
    const V3 hub{-.5f*s.wheelbase,0,s.rearRadius};
    for (float h : {-1.f,1.f}) {
        V3 out{0,h,0};
        kiteLoft(g,steel(0x666973,.37f),{
            kiteBlade(hub.x-.033f,.124f,.344f,.139f,.320f,.122f,.296f,.033f),
            kiteBlade(hub.x+.025f,.124f,.358f,.141f,.322f,.122f,.285f,.032f),
            kiteBlade(-.553f,.120f,.380f,.141f,.340f,.119f,.295f,.031f),
            kiteBlade(-.412f,.121f,.431f,.143f,.380f,.127f,.316f,.032f),
            kiteBlade(-.301f,.116f,.474f,.142f,.416f,.119f,.344f,.052f),
            kiteBlade(-.174f,.091f,.467f,.125f,.426f,.103f,.371f,.050f)
        },h,2,1);
        const V3 gusset{-.302f,.140f*h,.405f};
        g.beam(hub+.139f*out,gusset,.008f,.021f,kiteCast);
        g.beam(hub+.142f*out+.011f*Up,gusset+.011f*Up,.004f,.004f,kiteAlloy);
        // The adjuster lives inside the sprocket's inboard face.
        const V3 slide=hub+.139f*out;
        g.box(slide+V3{.011f,0,0},{.077f,.009f,.036f},kiteAlloy);
        g.box(slide+V3{.035f,.005f*h,0},{.022f,.002f,.019f},kiteSeal);
        g.tube(slide+V3{-.028f,0,0},slide+V3{-.042f,0,0},.006f,kiteCast,6);
        for (int i=0; i<5; ++i) {
            V3 mark=slide+V3{.026f+i*.004f,.005f*h,.014f};
            g.box(mark,{.0014f,.002f,i==2 ? .007f : .004f},kiteCast);
        }
        g.tube(hub+.076f*out,hub+.145f*out,.025f,kiteCast,16);
        g.tube(hub+.145f*out,hub+.170f*out,.016f,kiteAlloy,12);
        g.tube(hub+.167f*out,hub+.170f*out,.026f,kiteBronze,16);
        g.tube(hub+.170f*out,hub+.181f*out,.022f,kiteMachined,6);
        g.tube(hub+.181f*out,hub+.182f*out,.012f,kiteSeal,12);
    }
    g.tube({-.316f,-.117f,.408f},{-.316f,.117f,.408f},.041f,kiteCast,14);
    kiteBend(g,hub+V3{.103f,.081f,.052f},{-.535f,.150f,.405f},
             {-.409f,.138f,.427f},{-.210f,.113f,.451f},.004f,kiteSeal,9);
    for (float h : {-1.f,1.f}) {
        const V3 pin=kiteBottom+V3{0,.022f*h,0};
        g.beam(pin,pin+V3{.015f,0,-.035f},.014f,.025f,kiteCast);
    }
}

// The swingarm and damper are authored between two endpoints. Orient the
// cached mesh along its new axis, scaling only the distance between mounts.
Frame kiteLink(V3 start, V3 end, V3 a, V3 b) {
    const V3 u=unit(end-start), v=unit(b-a), across{0,1,0};
    const V3 rise=cross(u,across), raised=cross(v,across);
    const V3 forward=v*(len(b-a)/len(end-start));
    Frame f{{},forward*u.x+raised*rise.x,across,forward*u.z+raised*rise.z};
    f.origin=a-f.vector(start);
    return f;
}

void kiteShock(Geo g) {
    const V3 bottom=kiteBottom, top=kiteTop;
    const V3 axis=unit(top-bottom), radial{0,1,0};
    g.tube(bottom,top,.016f,kiteAlloy,12);
    g.tube(lerp(bottom,top,.48f),top,.027f,kiteCast,14);
    for (V3 p : {bottom,top}) {
        g.tube(p-radial*.024f,p+radial*.024f,.021f,kiteCast,12);
        g.tube(p-radial*.030f,p+radial*.030f,.012f,kiteMachined,6);
    }
    for (float t : {.115f,.841f,.89f}) {
        V3 p=lerp(bottom,top,t);
        g.tube(p,p+axis*.011f,.046f,kiteBronze,16);
    }
    kitePipe(g,[&](float t) {
        const V2 r=dir(7*Tau*t)*.037f;
        return lerp(bottom,top,lerp(.156f,.85f,t))+radial*r.x+cross(axis,radial)*r.y;
    },.007f,{0xe8a43b,.33f,.43f},63,5);
}

void kiteSprocket(Geo g, float radius, int teeth) {
    constexpr V3 hub{};
    V3 out{0,-1,0};
    auto p = [&](float angle, float r) {
        V2 xy=dir(angle)*r;
        return hub+V3{xy.x,0,xy.y};
    };
    for (int i=0; i<=teeth*2; ++i) {
        const float u=float(i)/(2*teeth);
        const V3 radial=p(i==teeth*2 ? 0 : Tau*u,1)-hub;
        const V3 root=hub+radial*(radius*.76f);
        const V3 tip=hub+radial*(radius-(i%2 ? .001f : .007f));
        const V3 offset=out*.004f;
        // Share each pair around the rim, splitting only at the sharp edges.
        auto band = [&](V3 a, V3 b, V3 normal, Mat finish) {
            auto j=g.vertex(a,normal,{u,0},finish);
            g.vertex(b,normal,{u,1},finish);
            if (i) {
                g.face(j-8,j-7,j+1);
                g.face(j-8,j+1,j);
            }
        };
        band(root+offset,tip+offset,out,kiteBronze);
        band(tip-offset,root-offset,-out,kiteCast);
        band(tip+offset,tip-offset,radial,kiteAlloy);
        band(root-offset,root+offset,-radial,kiteCast);
    }
    g.tube(hub-.007f*out,hub+.008f*out,.026f,kiteCast,16);
    g.cone(hub+.008f*out,hub+.010f*out,.026f,.022f,kiteAlloy,16);
    for (int i=0; i<6; ++i) {
        V3 a=p(Tau*i/6,radius*.19f), b=p(Tau*i/6+.20f,radius*.82f);
        g.beam(a,b,.010f,.014f,kiteCast);
        if (radius>.08f) {
            const V3 bolt=lerp(a,b,.72f);
            g.tube(bolt,bolt+.007f*out,.011f,kiteBronze,10);
            g.tube(bolt+.007f*out,bolt+.011f*out,.006f,kiteMachined,6);
            g.beam(lerp(a,b,.23f)+out*.006f,bolt+out*.006f,.004f,.004f,kiteAlloy);
        }
    }
}

// Join the common tangents with the actual wrap angles of both sprockets.
// The drive side is taut and the return run has a little slack.
void kiteDrive(Geo g, V3 axle, float spin) {
    const V3 rear=axle+V3{0,kiteCountershaft.y,0}, front=kiteCountershaft;
    constexpr int rearTeeth=42, frontTeeth=18, links=106;
    constexpr float large=.106f, small=large*frontTeeth/rearTeeth;
    static const Mesh driven=kitePart([](Geo part){kiteSprocket(part,large,rearTeeth);});
    static const Mesh drive=kitePart([](Geo part){kiteSprocket(part,small,frontTeeth);});
    const V3 offset=front-rear;
    const float alpha=std::atan2(offset.z,offset.x);
    const float beta=std::acos((large-small)/len(offset));
    auto radial = [&](float a) {
        return V3{std::cos(a+alpha),0,std::sin(a+alpha)};
    };
    // Count in pitches so the rollers stay seated on both sprockets as
    // the tangent points move through the suspension stroke.
    const float wrapRear=(Tau-2*beta)*rearTeeth/Tau, wrapFront=2*beta*frontTeeth/Tau;
    const float run=(links-wrapRear-wrapFront)*.5f;
    const float phase=(spin+alpha+beta)*rearTeeth/Tau;
    const float driveAngle=alpha-beta-(phase+wrapRear+run)*Tau/frontTeeth;
    g.mesh.append(driven,g.local(rear,0,-spin).frame);
    g.mesh.append(drive,g.local(front,0,driveAngle).frame);
    const float advance=std::fmod(phase,2.f);
    const V3 lower=radial(-beta), upper=radial(beta);
    auto link = [&](int i) {
        float distance=i-advance;
        if (distance<0) distance+=links;
        if (distance>=links) distance-=links;
        if (distance<wrapRear) return rear+radial(beta+distance*Tau/rearTeeth)*large;
        distance-=wrapRear;
        if (distance<run) {
            const float t=distance/run;
            return lerp(rear+lower*large,front+lower*small,t)-Up*(.045f*t*(1-t));
        }
        distance-=run;
        if (distance<wrapFront) return front+radial(-beta+distance*Tau/frontTeeth)*small;
        return lerp(front+upper*small,rear+upper*large,(distance-wrapFront)/run);
    };
    // Share the miters across each pin. Leave a channel between the two
    // plates for the teeth instead of closing the chain into a solid belt.
    constexpr V3 axis{0,1,0};
    static const Mesh roller=kitePart([](Geo part) {
        part.tube({0,-.005f,0},{0,.005f,0},.004f,kiteCast,6,false);
        part.cone({0,-.0075f,0},{0,-.009f,0},.0035f,0,kiteMachined,5,false);
    });
    V3 a=link(0), b=link(1);
    V3 rise=unit(cross(b-link(links-1),axis))*.0055f;
    for (int i=0; i<links; ++i) {
        const V3 c=link((i+2)%links);
        const V3 nextRise=unit(cross(c-a,axis))*.0055f;
        const Mat plate=i%2 ? kiteBronze : kiteCast;
        for (float h : {-1.f,1.f}) {
            const V3 inner=axis*(h*.005f), outer=axis*(h*.0075f);
            const V3 u=rise*h, v=nextRise*h;
            g.quad(a+outer+u,b+outer+v,b+outer-v,a+outer-u,plate);
            g.quad(a+inner-u,b+inner-v,b+inner+v,a+inner+u,kiteCast);
            g.quad(a+inner+u,b+inner+v,b+outer+v,a+outer+u,kiteAlloy);
            g.quad(a+outer-u,b+outer-v,b+inner-v,a+inner-u,kiteCast);
        }
        g.mesh.append(roller,g.local(a).frame);
        a=b;
        b=c;
        rise=nextRise;
    }
}

} // namespace

void kite(Geo g, const Spec& s) {
    const Mat paint=lacquer(s.color);
    kiteTank(g,paint);
    kiteSaddle(g);
    kiteTail(g,paint);
    kiteScreen(g,s.height);
    kiteNose(g,paint);
    for (float side : {-1.f,1.f}) {
        kiteFrame(g,side);
        kiteFairing(g,side,paint);
        kiteMirror(g,side,paint);
    }
    kiteEngine(g);
    kiteExhaust(g);
    for (float h : {-1.f,1.f}) {
        const V3 lug=kiteTop+V3{0,h*.023f,0};
        g.beam(lug,lug+V3{.022f,0,.051f},.014f,.031f,kiteCast);
    }
    g.tube({.480f,0,.752f},{.412f,0,.931f},.050f,kiteCast,16);
}

void kiteSuspension(Geo g, const Vehicle& v) {
    const Spec& s=spec(Model::Kite);
    // wheelFrame normally includes the world body transform and tire spin.
    // Use the same unspun local frame as the brake calipers.
    Vehicle local{.model=Model::Kite,.steerAngle=v.steerAngle,.wheels=v.wheels};
    local.wheels[0].spin=local.wheels[2].spin=0;
    kiteForks(g,wheelFrame(local,0));
    const V3 hub=wheelFrame(local,2).origin;
    const V3 rest{-.5f*s.wheelbase,0,s.rearRadius};
    static const Mesh arm=kitePart(kiteArm);
    static const Mesh shock=kitePart(kiteShock);
    const Frame swing=kiteLink(kitePivot,rest,kitePivot,hub);
    const Frame spring=kiteLink(kiteTop,kiteBottom,kiteTop,swing.point(kiteBottom));
    g.mesh.append(arm,g.frame.compose(swing));
    g.mesh.append(shock,g.frame.compose(spring));
    kiteDrive(g,hub,v.wheels[2].spin);
}

} // namespace night

#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 forward{1,0,0}, across{0,1,0};
constexpr Mat gasket{0x101317,.59f};
constexpr Mat carbon{0x20242c,.54f,.08f};
constexpr Mat frameCoat{0x32393b,.37f,.45f};
constexpr Mat cast=steel(0x525859,.48f);
constexpr Mat anodized=steel(0x828784,.37f);
constexpr Mat nickel=steel(0xc8c9c1,.26f);
constexpr Mat titanium=steel(0xaa9c90,.36f);

// Closed sections normal to X. Stations hold X, lateral center, height and the
// two half extents. An elliptical corner blends into each of the four flats.
void shell(Geo g,Mat m,std::initializer_list<std::array<float,5>> rows,
           float round=.76f,int steps=3,int corner=4,float cant=0) {
    const int last=int(rows.size())-1, count=4*(corner+1);
    auto row=[&](int i) {
        const auto* r=rows.begin();
        const int j=std::min(i/steps,last-1);
        if(i%steps==0) return r[i/steps];
        const float t=float(i%steps)/steps, span=r[j+1][0]-r[j][0];
        auto sample=r[j];
        sample[0]+=t*span;
        for(int k=1;k<5;++k) {
            auto slope=[&](int p) {return (r[p+1][k]-r[p][k])/(r[p+1][0]-r[p][0]);};
            auto tangent=[&](int p) {
                if(!p || p==last) return slope(j);
                const float a=slope(p-1), b=slope(p);
                return a*b>0 ? 2*a*b/(a+b) : 0.f;
            };
            sample[k]=lerp(r[j][k],r[j+1][k],t*t*(3-2*t))+
                      span*t*(1-t)*lerp(tangent(j),-tangent(j+1),t);
        }
        return sample;
    };
    const auto base=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for(int i=0;i<=steps*last;++i) {
        const auto r=row(i), a=row(std::max(0,i-1)), b=row(std::min(i+1,steps*last));
        for(int j=0;j<count;++j) {
            const int q=j/(corner+1);
            const V2 d=dir((q+float(j%(corner+1))/corner)*Pi*.5f);
            const V2 edge=lerp(V2{q==0||q==3?1.f:-1.f,q<2?1.f:-1.f},d,round);
            auto point=[&](const auto& p) {return V3{p[0],p[1]+p[3]*edge.x,p[2]+p[4]*edge.y+cant*p[3]*edge.x};};
            const V3 tangent{0,-d.y*r[3],d.x*r[4]-cant*d.y*r[3]};
            const V3 normal=cross(tangent,point(b)-point(a));
            g.vertex(point(r),normal,{r[0],float(j)/count},m);
            if(i==0) continue;
            const auto c=base+i*count+j, e=base+i*count+(j+1)%count;
            g.face(c-count,e-count,c);
            g.face(e-count,e,c);
        }
    }
    for(int i : {0,last*steps}) {
        const auto r=row(i);
        const V3 center{r[0],r[1],r[2]}, n=i?forward:-forward;
        const auto start=g.vertex(center,n,{.5f,.5f},m);
        for(int j=0;j<count;++j) {
            const V3 p=g.mesh.vertices[base+i*count+j].p;
            const V3 delta=p-g.frame.point(center);
            g.mesh.vertices.push_back({p,g.frame.vector(n),
                {.5f+dot(delta,g.frame.y)/(2*r[3]),.5f+dot(delta,g.frame.z)/(2*r[4])},m});
            auto c=start+1+j,e=start+1+(j+1)%count;
            if(!i) std::swap(c,e);
            g.face(start,c,e);
        }
    }
}

// Pressed pieces have a short return at the face, with a separate flat cap.
void pressing(Geo g,V3 p,V3 size,Mat m,float round=.30f) {
    const V3 r=size*.5f;
    const float lip=std::min({r.x*.45f,r.y*.22f,r.z*.22f,.006f});
    shell(g.local(p),m,{{-r.x,0,0,r.y-lip,r.z-lip},{lip-r.x,0,0,r.y,r.z},
                        {r.x-lip,0,0,r.y,r.z},{r.x,0,0,r.y-lip,r.z-lip}},round,1,1);
}

void bolt(Geo g,V3 p,V3 out,float r=.005f) {
    g.cone(p-out*.002f,p+out*.002f,r*1.38f,r*.91f,cast,8,false);
    g.cone(p+out*.001f,p+out*.005f,r,r*.90f,nickel,6);
    g.tube(p+out*.004f,p+out*.0055f,r*.48f,gasket,5);
}

// Parallel transport keeps the wall of a formed tube smooth around bends.
template<class Path>
void pipe(Geo g,Mat m,float radius,int steps,int sides,Path point) {
    V3 basis{};
    for(int i=0;i<=steps;++i) {
        const V3 p=point(i);
        const V3 t=unit(point(std::min(i+1,steps))-point(std::max(0,i-1)));
        if(!i) basis=std::abs(t.z)<.9f?Up:across;
        basis=unit(basis-t*dot(t,basis));
        const V3 other=cross(t,basis);
        auto start=static_cast<std::uint32_t>(g.mesh.vertices.size());
        for(int j=0;j<sides;++j) {
            const V2 d=dir(Tau*j/sides);
            const V3 n=basis*d.x+other*d.y;
            g.vertex(p+n*radius,n,{float(i)/steps,float(j)/sides},m);
            if(!i) continue;
            const auto a=start+j,b=start+(j+1)%sides;
            g.face(a-sides,b-sides,a);
            g.face(b-sides,b,a);
        }
    }
}

void rail(Geo g,Mat m,float radius,std::initializer_list<V3> points,int sides=9) {
    const auto* p=points.begin();
    const int end=int(points.size())-1;
    pipe(g,m,radius,4*(end-1)+1,sides,[&](int i) {
        if(!i) return p[0];
        if(i==4*(end-1)+1) return p[end];
        const int j=(i-1)/4+1;
        const float t=float((i-1)%4)/3;
        auto cut=[&](V3 v) {return p[j]+v*std::min(.42f,3.5f*radius/len(v));};
        const V3 a=cut(p[j-1]-p[j]),b=cut(p[j+1]-p[j]);
        return lerp(lerp(a,p[j],t),lerp(p[j],b,t),t);
    });
}

constexpr Mat gold=steel(0xd4a048,.26f);
constexpr Mat bronze=steel(0x96704c,.34f);
constexpr Mat ink{0x090c11,.37f,.12f};
constexpr Mat garnet{0x760e1b,.2f,.31f};
constexpr V3 pivot{-.181f,0,.425f};
constexpr V3 shockTop{-.184f,0,.656f};
constexpr V3 springFoot{-.342f,0,.439f};
constexpr V3 hub{-.750f,0,.330f};

template<class Build>
Mesh part(Build build) {
    Mesh m;
    build(Geo{m});
    return m;
}

// Roll the exposed edge over a dark backing. The patch coordinates are
// shared by the outer panel, its return, the fasteners and the coachlines.
template<class Sample>
void panel(Geo g,Mat paint,int nu,int nv,Sample point,V3 offset,bool reverse=false) {
    skin(g,paint,nu,nv,point,reverse);
    skin(g,carbon,nu,nv,[&](float u,float v){return point(u,v)+offset;},!reverse);
    for(float end:{0.f,1.f}) {
        if(point(.5f,end).y!=0)
            skin(g,paint,nu,1,[&](float u,float t){return point(u,end)+offset*t;},reverse!=(end==0));
        if(point(end,.5f).y!=0)
            skin(g,paint,nv,1,[&](float v,float t){return point(end,v)+offset*t;},reverse!=(end==1));
    }
}

void tank(Geo g,Mat paint) {
    shell(g,paint,{{-.138f,0,.805f,.070f,.018f},{-.098f,0,.822f,.090f,.047f},
        {-.024f,0,.856f,.116f,.104f},{.080f,0,.871f,.157f,.142f},
        {.161f,0,.868f,.183f,.159f},{.232f,0,.850f,.192f,.152f},
        {.303f,0,.809f,.154f,.109f},{.374f,0,.791f,.085f,.045f}},.916f,4,6);
    // The cockpit renders its own live display inside this housing.
    Geo pod=g.local({.684f,0,1.001f},0,-.35f);
    pressing(pod,{},{.052f,.202f,.106f},carbon);
    pressing(pod,{-.027f,0,0},{.009f,.190f,.098f},gasket);
    pressing(pod,{-.032f,0,0},{.003f,.180f,.085f},glass(0x142434,.26f));
    for(float h:{-1.f,1.f})
        g.beam({.692f,.080f*h,.986f},{.712f,.154f,.920f},.016f,.015f,cast);
    shell(g,carbon,{{-.147f,0,.748f,.070f,.033f},{-.024f,0,.743f,.126f,.056f},
        {.195f,0,.716f,.161f,.068f},{.333f,0,.762f,.138f,.067f}},.65f,3,3);
    const V3 cap{.151f,0,1.027f};
    g.tube(cap-.016f*Up,cap+.001f*Up,.061f,gasket,32);
    g.cone(cap,cap+.004f*Up,.058f,.055f,anodized,32);
    g.tube(cap+.003f*Up,cap+.005f*Up,.041f,ink,28);
    g.cone(cap+.004f*Up,cap+.007f*Up,.038f,.033f,cast,24);
    pressing(g,cap+.008f*Up,{.042f,.014f,.006f},nickel);
    for(int i=0;i<6;++i) {
        const V3 p=cap+V3{dir(Tau*i/6)*.048f,.004f};
        g.tube(p,p+.001f*Up,.0036f,gasket,6);
    }
}

void saddle(Geo g,Mat paint) {
    // A single seat dips at the rider's hips, with an upswept lumbar stop.
    shell(g,carbon,{{-.938f,0,.791f,.071f,.010f},{-.763f,0,.809f,.087f,.035f},
        {-.535f,0,.793f,.123f,.055f},{-.410f,0,.747f,.126f,.065f},
        {-.253f,0,.720f,.098f,.047f},{-.097f,0,.769f,.085f,.042f}},.54f);
    shell(g,paint,{{-.864f,0,.831f,.035f,.011f},{-.674f,0,.853f,.089f,.041f},
        {-.526f,0,.841f,.139f,.071f},{-.462f,0,.816f,.146f,.071f},
        {-.340f,0,.745f,.112f,.035f},{-.107f,0,.768f,.090f,.026f}},.71f,3,4);
    shell(g,rubber(0x222229),{{-.509f,0,.867f,.109f,.028f},{-.468f,0,.851f,.139f,.051f},
        {-.418f,0,.813f,.143f,.044f},{-.321f,0,.791f,.132f,.031f},
        {-.231f,0,.785f,.111f,.024f},{-.148f,0,.800f,.097f,.029f},
        {-.082f,0,.829f,.083f,.022f}},.69f,3,4);
    g.beam({-.998f,0,.786f},{-.884f,0,.810f},.050f,.034f,carbon);
    for(float h:{-1.f,1.f}) {
        g.beam({-1.045f,h*.05175f,.719f},{-.982f,h*.035f,.795f},.017f,.019f,cast);
        g.beam({-1.045f,h*.05175f,.719f},{-1.045f,h*.05175f,.697f},.020f,.018f,carbon);
    }
}

// The brake array follows the two rising blades. Breaks between cells
// stay dark with the brake applied.
V3 lens(float t,float v) {
    return {-1.054f+.014f*t*t,.014f+.103f*t,.786f+.051f*t+(.028f-.016f*t)*v};
}

void tail(Geo g,Mat paint) {
    shell(g,carbon,{{-1.044f,.066f,.811f,.047f,.024f},{-1.018f,.064f,.812f,.060f,.035f},
        {-.951f,.076f,.815f,.054f,.037f},{-.809f,.105f,.829f,.033f,.038f},
        {-.624f,.118f,.824f,.037f,.061f},{-.489f,.100f,.786f,.029f,.033f}},.68f,2,3);
    // Leave daylight between the outer blade and the seat spine.
    auto blade=[](float u,float v) {
        const V3 a=bezier({-1.052f,.024f,.806f},{-.870f,.089f,.865f},
                          {-.631f,.145f,.921f},{-.433f,.113f,.837f},u);
        const V3 b=bezier({-1.030f,.125f,.856f},{-.866f,.144f,.891f},
                          {-.686f,.169f,.864f},{-.369f,.122f,.748f},u);
        return lerp(a,b,v)+Up*(.077f*v*(1-v)*std::sin(u*Pi));
    };
    panel(g,paint,22,7,blade,{0,0,-.012f});
    shell(g,paint,{{-1.030f,.119f,.845f,.005f,.010f},{-.944f,.126f,.836f,.012f,.033f},
        {-.781f,.141f,.840f,.013f,.029f},{-.616f,.145f,.815f,.015f,.036f},
        {-.475f,.138f,.759f,.012f,.033f},{-.345f,.111f,.728f,.008f,.008f}},.69f,3,3);
    rail(g,gasket,.003f,{{-.503f,.126f,.865f},{-.427f,.142f,.814f},
        {-.32f,.131f,.790f},{-.225f,.108f,.792f},{-.122f,.088f,.820f}},6);
    // A recessed ribbed lens and a continuous running light bordering the LEDs.
    skin(g,garnet,14,3,[](float t,float v){return lens(t,1.56f*v-.78f)+forward*.004f;},true);
    for(float h:{-1.f,1.f}) {
        pipe(g,lit(0xff1b11,3.8f),.0038f,14,7,[&](int i){return lens(i/14.f,h*.63f);});
        skin(g,carbon,14,1,[&](float t,float v){
            return lens(t,h*.78f)+forward*(.004f+.028f*v);
        },h>0);
    }
    for(float t:{0.f,1.f})
        skin(g,garnet,2,1,[&](float u,float v){
            return lens(t,1.56f*u-.78f)+forward*(.004f+.029f*v);
        },t==0);
    pipe(g,garnet,.005f,11,6,[](int i){
        return bezier({-1.041f,.114f,.836f},{-1.022f,.131f,.847f},
                      {-.956f,.137f,.847f},{-.917f,.138f,.841f},i/11.f);
    });
    g.beam({-1.003f,.116f,.813f},{-.949f,.151f,.827f},.012f,.012f,carbon);
    shell(g,carbon,{{-1.011f,.148f,.824f,.017f,.009f},{-.997f,.149f,.824f,.021f,.012f},
        {-.948f,.144f,.829f,.007f,.006f}},.71f,2,2);
    g.cone({-1.010f,.148f,.824f},{-1.013f,.148f,.824f},.008f,.007f,Mat{0xe58425,.19f,.28f},10);
}

// The nose curls around the headlights, with a hard break at the brow.
V3 brow(float u) {
    return {.856f-.174f*u*u,.223f*u,.888f+.092f*u*u};
}

V3 cheek(float u) {
    return {.859f-.177f*u*u,.223f*u,.816f+.147f*u*u-.023f*u};
}

V3 visor(float t,float u) {
    const float w=u*u;
    const V3 base{.816f-.123f*w,.170f*u,.953f+.037f*w};
    const V3 edge{.696f-.045f*w,.164f*u,1.111f-.153f*w*w};
    return lerp(base,edge,t)+V3{.030f-.022f*w,0,.125f-.135f*w}*(t*(1-t));
}

void nose(Geo g,Mat paint) {
    auto lid=[](float u,float v) {
        const V3 a=brow(u), b=visor(0,u);
        return lerp(a,b,v)+V3{.024f,0,.020f}*(v*(1-v));
    };
    panel(g,paint,22,5,lid,{-.012f,0,-.012f});
    skin(g,clear(120),18,16,visor,true);
    pipe(g,steel(0x899da5),.003f,16,6,[](int i){return visor(1,i/16.f);});
    pipe(g,carbon,.006f,18,7,[](int i){return visor(i/18.f,1);});
    pipe(g,gasket,.004f,16,7,[](int i){return visor(0,i/16.f);});
    for(float t:{.17f,.59f,.89f}) bolt(g,visor(t,1),across,.004f);
    g.beam({.655f,.164f,.954f},{.700f,.169f,.971f},.024f,.022f,frameCoat);
    // A dark continuous bucket behind the projectors, recessed under the brow.
    auto socket=[](float u,float v) {
        return lerp(cheek(u),brow(u),v)-forward*(.018f+.005f*v*(1-v));
    };
    panel(g,ink,24,4,socket,{-.046f,0,0});
    for(float v:{0.f,1.f})
        skin(g,carbon,24,1,[&](float u,float t){
            return lerp(socket(u,v),v==1?brow(u):cheek(u),t);
        },v==0);
    // Forged bezel and projector sit just behind the headlamp socket.
    constexpr V3 eye{.847f,.083f,.869f};
    g.cone(eye-forward*.057f,eye-forward*.011f,.035f,.030f,cast,22);
    g.tube(eye-forward*.016f,eye-forward*.006f,.028f,ink,22);
    g.torus(eye-forward*.007f,forward,.026f,.0024f,nickel,22,5);
    g.ellipsoid(eye-forward*.007f,{.006f,.024f,.024f},glass(0x37536b),20,6);
    g.ellipsoid(eye-forward*.004f,{.004f,.020f,.017f},lit(0xd3e8ff,2.f),18,5);
    // The cutoff shield leaves a flat upper edge across the convex low beam.
    skin(g,lit(0xfff8e7,7.f),8,3,[&](float u,float v){
        const float y=2*u-1;
        return eye+V3{.003f-.002f*y*y,.017f*y,lerp(-.012f+.009f*y*y,.006f,v)};
    });
    auto drl=[](float t,float v) {
        const float u=lerp(.082f,.963f,t);
        const float rise=.074f+.17f*t*t*t+.11f*(1-t)*(1-t);
        return lerp(cheek(u),brow(u),rise+v*(.191f-.094f*t))-.003f*forward;
    };
    skin(g,lit(0xe8f6ff,3.6f),24,2,drl);
    pipe(g,steel(0x7893a0),.0027f,24,6,[&](int i){return drl(i/24.f,0);});
    // Stagger the outer reflectors along the receding wall of the intake.
    for(int i=0;i<3;++i) {
        const float start=.53f+i*.099f;
        const auto reflector=[&](float u,float v) {
            return socket(start+.078f*u+.047f*v,.386f+.460f*v);
        };
        skin(g,anodized,3,2,[&](float u,float v){
            return reflector(u,v)+forward*(.002f+.006f*(1-u));
        });
        skin(g,lit(0xd2ecff,2.5f),3,2,[&](float u,float v){
            return reflector(.12f+.61f*u,.14f+.72f*v)+forward*(.005f+.006f*(1-u));
        });
    }
    // A central ram-air mouth divides the two cheek returns.
    auto chin=[](float u,float v) {
        const V3 low{.856f-.174f*u*u,.218f*u,.759f+.039f*u*u};
        return lerp(low,cheek(u),v)+forward*(.030f*v*(1-v));
    };
    panel(g,paint,22,5,chin,{-.042f,0,-.012f});
    auto scoop=[](float t,float v) {
        const float w=.025f+.031f*v;
        return V3{.865f+.005f*v-.007f*t*t,w*t,.770f+.061f*v+.007f*t*t};
    };
    skin(g,ink,7,4,scoop);
    for(int i=0;i<5;++i) {
        float t=(i+.32f)*.20f;
        g.beam(scoop(t,0),scoop(t,1),.003f,.003f,cast);
    }
    pipe(g,carbon,.006f,8,8,[&](int i){return scoop(1,i*.125f);});
    pipe(g,carbon,.006f,8,8,[&](int i){return scoop(i*.125f,1);});
    panel(g,paint,5,6,[](float u,float v){
        return V3{.869f-.014f*v-.009f*u*u,.024f*u+.013f*u*v,.830f+.062f*v+.009f*u*u};
    },{-.036f,0,0});
    // Knife-edge black lower splitter with the center relieved for the tire.
    panel(g,carbon,18,3,[&](float u,float v){
        return chin(u,0)+V3{.014f-.070f*v,.015f*u,-.008f-.005f*v};
    },{0,0,-.007f});
}

void mirror(Geo g,Mat paint) {
    const V3 boss{.684f,.199f,.951f}, elbow{.681f,.275f,.995f};
    g.cone(boss,elbow,.015f,.010f,carbon,10);
    g.cone(elbow,{.657f,.324f,1.013f},.010f,.016f,frameCoat,10);
    g.tube(boss-across*.017f,boss+across*.020f,.021f,carbon,12);
    bolt(g,boss+across*.020f,across,.006f);
    Geo pod=g.local({.641f,.337f,1.022f},.12f,-.12f,-.226f);
    shell(pod,carbon,{{-.016f,0,0,.055f,.022f},{-.009f,0,0,.058f,.026f},
        {.012f,0,0,.054f,.026f},{.038f,-.008f,-.005f,.024f,.017f}},.79f,2,4);
    shell(pod,paint,{{-.004f,0,.019f,.052f,.012f},{.018f,-.001f,.012f,.050f,.018f},
        {.042f,-.010f,.002f,.026f,.008f}},.85f,3,3);
    shell(pod,glass(0x8ca2ab,.81f),{{-.019f,0,0,.039f,.015f},
        {-.017f,0,0,.051f,.019f},{-.015f,0,0,.051f,.019f}},.86f,2,3);
    pipe(pod,Mat{0xffa537,.22f,.17f},.003f,9,6,[](int i){
        const float t=i/9.f;
        return V3{.042f-.019f*t*t,-.021f+.062f*t,-.003f+.005f*t};
    });
}

// A pair of swept, cambered foils join at a swept end fence. The chord
// narrows towards the tips and each foil roots into the side of the cowl.
void winglets(Geo g) {
    auto foil=[](float u,float v,float tier) {
        return V3{.552f-.070f*v+.046f*tier+(.217f-.074f*v)*u,
            .198f+.145f*v+.009f*tier+.011f*u,
            .766f+.080f*tier-.035f*v+.008f*v*v-.012f*u-.033f*u*(1-u)};
    };
    for(float tier:{0.f,1.f}) {
        panel(g,carbon,12,7,[&](float u,float v){return foil(u,v,tier);},{0,0,-.007f});
        pipe(g,frameCoat,.004f,10,6,[&](int i){return foil(1,i*.1f,tier)-.003f*Up;});
    }
    panel(g,carbon,12,4,[&](float u,float v){return foil(u,1,v)-.004f*Up;},{0,-.007f,0},true);
    skin(g,garnet,12,2,[&](float u,float v){
        return foil(u,1,.805f+.111f*v)+(.0012f-.002f*smooth(.8f,1.f,std::abs(2*u-1)))*across;
    },true);
}

// Upper flank, radiator exit and belly share the same forward sweep.
// The two lips turn in at different depths, opening a real extraction slot.
V3 flank(float u,float v) {
    const V3 aft=bezier({.107f,.152f,.688f},{.232f,.227f,.543f},
                        {.364f,.254f,.546f},{.441f,.215f,.501f},u);
    const V3 shoulder=bezier({.115f,.147f,.772f},{.171f,.166f,.858f},
                             {.322f,.171f,.889f},{.436f,.182f,.885f},u);
    return lerp(aft,shoulder,v)+across*(.141f*(.12f+.88f*u)*v*(1-v));
}

V3 fairing(float u,float v) {
    const V3 lo=bezier(flank(1,0),{.537f,.274f,.734f},{.640f,.234f,.770f},
                       {.734f,.181f,.798f},u);
    const V3 hi=bezier(flank(1,1),{.593f,.187f,.896f},{.604f,.193f,.995f},
                       {.738f,.159f,.935f},u);
    return lerp(lo,hi,v)+across*(.141f*v*(1-v));
}

V3 belly(float u,float v) {
    const V3 bottom=bezier({-.219f,.093f,.233f},{.073f,.084f,.201f},
                           {.311f,.097f,.224f},{.393f,.144f,.296f},u);
    const V3 lip=bezier({-.178f,.149f,.272f},{.242f,.238f,.357f},
                        {.045f,.206f,.511f},{.435f,.225f,.488f},u);
    return lerp(bottom,lip,v)+across*(.019f*v*(1-v));
}

void bodywork(Geo g,Mat paint) {
    panel(g,paint,18,12,flank,{0,-.029f,0},true);
    panel(g,paint,20,12,fairing,{0,-.030f,0},true);
    panel(g,paint,26,13,belly,{0,-.023f,0},true);
    panel(g,carbon,26,4,[](float u,float v){
        V3 p=belly(u,0);
        return V3{p.x,p.y*v,p.z-.012f*(1-v*v)};
    },{0,0,.006f},true);
    panel(g,ink,14,6,[](float u,float v){
        const V3 low=belly(.410f+.59f*u,1);
        return lerp(low,flank(.14f+.86f*u,0),v)-.021f*across;
    },{0,-.012f,0},true);
    // Three curved cooling vanes follow the extractor throat.
    for(int i=0;i<3;++i) {
        const V3 root=belly(.585f+i*.109f,1),end=flank(.267f+.180f*i,0);
        panel(g,carbon,7,2,[&](float u,float v){
            return lerp(root,end,u)+V3{-.098f*u*(1-u)+.034f*v,.050f*u*(1-u)-.014f*v,0};
        },{-.008f,-.010f,0});
        pipe(g,cast,.002f,7,5,[&](int j){
            const float u=j/7.f;
            return lerp(root,end,u)+V3{-.098f,.050f,0}*(u*(1-u));
        });
    }
    // A dark undercut makes the shoulder read in grazing garage light.
    auto slash=[](float u,float v) {
        return flank(.041f+.949f*u,.111f+.25f*u+v*.10f*std::sin(u*Pi))+.0015f*across;
    };
    skin(g,garnet,22,2,[&](float u,float v){return slash(.013f+.974f*u,v);},true);
    pipe(g,bronze,.0017f,22,6,[&](int i){return slash(i/22.f,1);});
    pipe(g,carbon,.005f,22,6,[](int i){return belly(i/22.f,0);});
    for(V3 p:{flank(.17f,.64f),flank(.87f,.086f),belly(.45f,.81f),
              belly(.93f,.22f),fairing(.62f,.81f)})
        bolt(g,p,across,.0045f);
    // Carbon infill behind the knees and a rolled return under the screen.
    shell(g,carbon,{{.076f,.144f,.776f,.009f,.023f},{.145f,.166f,.766f,.022f,.066f},
        {.258f,.166f,.785f,.028f,.080f},{.401f,.156f,.826f,.023f,.054f},
        {.444f,.147f,.843f,.012f,.035f}},.73f,2,3);
    shell(g,paint,{{.564f,.166f,.918f,.009f,.009f},{.618f,.177f,.926f,.027f,.036f},
        {.685f,.178f,.939f,.039f,.038f},{.738f,.154f,.930f,.022f,.023f}},.81f,2,3);
    shell(g,carbon,{{.598f,.177f,.895f,.014f,.027f},{.666f,.178f,.900f,.028f,.069f},
        {.714f,.171f,.886f,.026f,.055f},{.743f,.150f,.861f,.017f,.037f}},.68f,2,3);
    panel(g,paint,14,8,[](float u,float v){
        const V3 hem=lerp(cheek(1),brow(1),v);
        return lerp(fairing(.62f,v),hem,u)+across*(u*(1-u)*.033f);
    },{0,-.018f,0},true);
    panel(g,carbon,13,6,[](float u,float v){
        const V3 outer=lerp(belly(1,.10f),flank(1,.37f),u);
        return lerp(outer,{.381f,.138f,.378f+u*.276f},v);
    },{-.014f,0,0});
    // Join the lower scoop to the shoulder round the mouth of the vent.
    panel(g,paint,9,5,[](float t,float v){
        const V3 a=belly(.918f+.082f*v,.882f+.118f*v);
        const V3 b=flank(.84f+.16f*v,.106f-.106f*v);
        return lerp(a,b,t)+across*(.010f+.021f*t*(1-t));
    },{0,-.017f,0});
    g.beam({.589f,.212f,.777f},{.739f,.195f,.787f},.046f,.058f,carbon);
    winglets(g);
}

void frame(Geo g) {
    // The aluminum headstock carries the steering bearings and lower stay.
    const Frame stem=pose({.445f,0,.992f},0,.357f);
    g.tube(stem.point({0,0,-.209f}),stem.point({0,0,-.041f}),.048f,cast,20);
    g.tube(pivot-.152f*across,pivot+.152f*across,.038f,frameCoat,18);
    g.tube(shockTop-.101f*across,shockTop+.101f*across,.029f,cast,16);
    for(float h:{-1.f,1.f}) {
        const V3 out=h*across, lug=pivot+.119f*out, railTop{-.104f,.100f*h,.686f};
        const V3 root{.486f,.014f*h,.819f}, joint{.133f,.119f*h,.709f}, stay{-.500f,.113f*h,.773f};
        g.cone(root,joint,.041f,.039f,frameCoat,12);
        g.tube(joint,railTop,.036f,frameCoat,12);
        g.cone(lug,railTop,.044f,.039f,cast,12);
        g.tube(lug,joint,.023f,cast,10);
        g.tube(lug,shockTop+.081f*out,.018f,frameCoat,10);
        g.tube(stay,railTop,.020f,frameCoat,10);
        g.tube(stay,lug,.016f,cast,10);
        g.tube(stay,shockTop+.075f*out,.017f,cast,10);
        g.tube(shockTop+.067f*out,railTop,.026f,cast,10);
        g.tube({-.317f,.124f*h,.429f},lug,.014f,anodized,9);
        g.tube({-.317f,.124f*h,.429f},{-.261f,.122f*h,.519f},.010f,cast,8);
        g.tube({-.157f,.117f*h,.498f},lug,.015f,cast,10);
        bolt(g,shockTop+.097f*out,out,.011f);
    }
}

void motor(Geo g) {
    constexpr V3 crank{.022f,0,.422f};
    shell(g,cast,{{-.162f,0,.413f,.099f,.052f},{-.083f,0,.412f,.115f,.114f},
        {.047f,0,.418f,.135f,.132f},{.122f,0,.423f,.121f,.094f},
        {.158f,0,.430f,.078f,.048f}},.62f,2,3);
    // Separate cylinder jackets, head gaskets and paired cam covers on the V.
    for(float rake:{.317f,1.888f}) {
        Geo bank=g.local(crank,0,rake);
        bank.box({.15f,0,0},{.164f,.204f,.143f},frameCoat);
        for(int i=0;i<6;++i)
            pressing(bank,{.116f+i*.017f,0,0},{.008f,.223f,.161f},i==5?nickel:cast);
        pressing(bank,{.240f,0,0},{.057f,.240f,.186f},anodized);
        pressing(bank,{.271f,0,0},{.013f,.241f,.182f},ink);
        pressing(bank,{.288f,0,0},{.032f,.231f,.173f},bronze);
        for(float h:{-1.f,1.f}) {
            for(float z:{-.048f,.048f}) {
                const V3 p{.269f,.119f*h,z};
                bank.tube(p-.011f*h*across,p+.008f*h*across,.041f,cast,14);
                bolt(bank,p+.008f*h*across,h*across,.006f);
            }
            bank.tube({.091f,.118f*h,.053f},{.266f,.115f*h,.059f},.008f,anodized,8);
        }
    }
    for(float h:{-1.f,1.f}) {
        const V3 out=h*across;
        const V3 base=crank+.145f*out;
        const float r=h>0?.124f:.105f;
        g.cone(base-.045f*out,base+.009f*out,r*.96f,r,cast,28);
        g.cone(base+.008f*out,base+.021f*out,r*.96f,r*.81f,bronze,28);
        g.tube(base+.019f*out,base+.023f*out,r*.69f,frameCoat,26);
        g.cone(base+.022f*out,base+.029f*out,r*.63f,r*.51f,cast,26);
        g.tube(base+.025f*out,base+.033f*out,r*.27f,bronze,16);
        bolt(g,base+.033f*out,out,.012f);
        for(int i=0;i<9;++i) {
            const V2 d=dir(i*Tau/9+.16f);
            const V3 n{d.x,0,d.y};
            bolt(g,base+r*.90f*n+.015f*out,out,.0045f);
            // Raised webs run from the boss down the bevel of the cover.
            const V3 foot=base+.031f*out+n*(r*.26f);
            const V3 shoulder=base+.030f*out+n*(r*.50f);
            g.beam(foot,shoulder,.007f,.006f,anodized);
            g.beam(shoulder,base+.024f*out+n*(r*.63f),.007f,.006f,anodized);
        }
        rail(g,gasket,.012f,{{-.080f,.101f*h,.545f},{.034f,.147f*h,.599f},
            {.186f,.143f*h,.611f},{.301f,.129f*h,.677f}},8);
        rail(g,bronze,.007f,{{.108f,.124f*h,.444f},{.169f,.118f*h,.475f},
            {.221f,.139f*h,.493f},{.328f,.101f*h,.535f}},7);
    }
    // Oil cooler behind the fork opening.
    Geo radiator=g.local({.331f,0,.541f},0,-.207f);
    pressing(radiator,{},{.067f,.313f,.313f},frameCoat);
    radiator.box({.035f,0,0},{.007f,.292f,.289f},ink);
    for(int i=-10;i<=10;++i)
        radiator.box({.040f,0,.013f*i},{.005f,.286f,.0028f},cast);
    for(int i=-3;i<=3;++i)
        radiator.box({.042f,.044f*i,0},{.004f,.004f,.287f},anodized);
}

void collector(Geo g) {
    // From the outside of each cylinder bank to the collector under the sump.
    rail(g,titanium,.028f,{{.261f,.040f,.482f},{.297f,.048f,.393f},
        {.288f,.056f,.282f},{.196f,.055f,.251f},{.051f,.048f,.251f}},12);
    rail(g,titanium,.028f,{{-.081f,-.036f,.648f},{-.165f,-.044f,.615f},
        {-.174f,-.052f,.555f},{-.103f,-.062f,.510f},{-.121f,-.066f,.330f},
        {-.087f,-.047f,.270f},{.020f,-.047f,.251f}},12);
    shell(g,titanium,{{-.224f,0,.249f,.067f,.031f},{-.161f,0,.249f,.108f,.043f},
        {.034f,0,.254f,.089f,.040f},{.133f,0,.255f,.069f,.038f}},.63f,2,3);
}

void pipes(Geo g) {
    rail(g,titanium,.033f,{{-.117f,.055f,.244f},{-.206f,.121f,.298f},
        {-.313f,.172f,.361f},{-.451f,.177f,.374f},{-.558f,.193f,.393f}},14);
    for(int i=0;i<3;++i) {
        const V3 p{-.341f-.040f*i,.173f+.0015f*i,.363f+.004f*i};
        g.tube(p,p+V3{-.007f,.0003f,.0007f},.0345f,i==1?bronze:anodized,12,false);
    }
    // Tapered, rising titanium can with a formed heat shield and carbon end cap.
    // The outer wall climbs across the section for cornering clearance.
    shell(g,titanium,{{-.798f,.193f,.416f,.043f,.046f},{-.775f,.197f,.418f,.054f,.062f},
        {-.588f,.193f,.405f,.048f,.058f},{-.537f,.193f,.393f,.044f,.047f},
        {-.486f,.191f,.376f,.036f,.037f}},.90f,3,4,.58f);
    shell(g,carbon,{{-.855f,.185f,.424f,.045f,.041f},{-.825f,.194f,.420f,.051f,.052f},
        {-.778f,.197f,.418f,.056f,.064f}},.90f,2,4,.58f);
    shell(g,frameCoat,{{-.768f,.244f,.445f,.010f,.032f},{-.720f,.242f,.443f,.013f,.034f},
        {-.589f,.235f,.425f,.011f,.027f},{-.501f,.225f,.394f,.007f,.018f}},.70f,2,3);
    // Three rear-facing slots pressed out of the tapered heat shield.
    for(int i=0;i<3;++i) {
        const V3 center{-.699f+.030f*i,.252f-.002f*i,.441f-.004f*i};
        const V3 rake{-.008f,.0005f,.016f-.001f*i};
        const V3 a=center-rake,b=center+rake;
        const V3 lip{.004f,.007f,0},toe{.019f,-.004f,-.002f};
        g.quad(a,b,b+lip,a+lip,ink);
        g.quad(a+lip,b+lip,b+toe,a+toe,cast);
        g.tri(a,a+lip,a+toe,frameCoat);
        g.tri(b,b+toe,b+lip,frameCoat);
    }
    for(float t:{0.f,1.f}) {
        bolt(g,{-.731f+t*.138f,.255f-.009f*t,.444f-t*.019f},across);
        const float x=-.780f+t*.210f,y=.197f-t*.004f,z=.418f-.016f*t;
        shell(g,anodized,{{x-.006f,y,z+.001f,.056f-t*.007f,.064f-t*.007f},
                            {x+.006f,y,z-.001f,.056f-t*.007f,.064f-t*.007f}},.90f,1,4,.58f);
    }
    // A triangulated hanger reaches the subframe from the forward clamp.
    const V3 mount{-.573f,.196f,.455f};
    g.beam(mount,{-.481f,.108f,.757f},.016f,.022f,cast);
    g.beam(mount,{-.346f,.134f,.601f},.021f,.018f,cast);
    g.tube(mount-.021f*across,mount+.033f*across,.017f,cast,10);
    bolt(g,mount+.033f*across,across,.007f);
    Geo tip=g.local({-.873f,.182f,.424f});
    tip.cone({0,0,0},{.038f,0,0},.046f,.050f,anodized,24,false);
    // The secondary sleeve turns back into the can behind the rolled rim.
    auto sleeve=[&](V2 a,V2 b,Mat finish) {
        skin(tip,finish,1,24,[&](float t,float u) {
            const V2 p=lerp(a,b,t),d=dir(Tau*u)*p.y;
            return V3{p.x,d.x,d.y};
        });
    };
    sleeve({0,.043f},{.013f,.039f},steel(0x392b2b));
    sleeve({.013f,.039f},{.006f,.033f},cast);
    sleeve({.006f,.033f},{.005f,.029f},titanium);
    sleeve({.005f,.029f},{.015f,.027f},gasket);
    tip.torus({},forward,.0445f,.0025f,nickel,24,6);
    tip.tube({.014f,0,0},{.016f,0,0},.040f,ink,24);
}

// The front guard is mounted to the unsprung sliders. Its cross section
// follows the 120 mm tire and opens into a short, pointed leading edge.
void mudguard(Geo g) {
    auto arch=[](float t,float v,float thickness) {
        const float a=lerp(-1.12f+.12f*v*v,1.11f-.32f*v*v,t);
        const float b=v*lerp(1.35f,.96f,t);
        const float r=.256f+(.075f+thickness)*std::cos(b);
        return V3{r*std::sin(a),(.075f+thickness)*std::sin(b),r*std::cos(a)};
    };
    const Mat paint=lacquer(spec(Model::Brontide).color);
    skin(g,paint,16,8,[&](float t,float v){return arch(t,2*v-1,.005f);});
    skin(g,carbon,16,8,[&](float t,float v){return arch(t,2*v-1,0);},true);
    for(float h:{-1.f,1.f}) {
        skin(g,carbon,16,1,[&](float t,float v){return arch(t,h,.005f*v);},h>0);
        const V3 out=h*across, axle=.102f*out;
        g.tube(.065f*out,.134f*out,.032f,frameCoat,12);
        g.cone(.133f*out,.140f*out,.020f,.018f,nickel,10);
        g.tube(.139f*out,.141f*out,.010f,gasket,6);
        g.beam(axle+V3{-.030f,0,.063f},{-.143f,.065f*h,.065f},.021f,.028f,cast);
        const V3 mount{-.046f,.102f*h,.102f};
        g.beam(mount,arch(.415f,h,.003f),.011f,.013f,carbon);
        g.beam(mount,arch(.214f,h,.003f),.016f,.019f,frameCoat);
        g.tube(mount+.010f*out,mount+.023f*out,.008f,nickel,8);
    }
    for(float t:{0.f,1.f})
        skin(g,carbon,8,1,[&](float u,float v){return arch(t,2*u-1,.005f*v);},t==0);
}

void forks(Geo g,const Frame& wheel,float steer) {
    static const Mesh lower=part(mudguard);
    g.mesh.append(lower,g.frame.compose(wheel));
    // The contact solver yaws the hub in place. Keep the stanchions
    // parallel in that frame and bridge to the raked clamp above the tire.
    const Frame clamp=pose({.445f,0,.992f},0,.357f).compose(pose({},steer));
    const float rise=.779f-wheel.origin.z;
    const V3 crown=wheel.origin-.446f*rise*forward+rise*Up;
    g.tube(crown-wheel.y*.113f,crown+wheel.y*.113f,.022f,cast,10);
    g.tube(crown,clamp.point({0,0,-.103f}),.035f,frameCoat,10);
    for(float h:{-1.f,1.f}) {
        const V3 axle=wheel.point({0,h*.102f,0}), seat=crown+h*.102f*wheel.y;
        const V3 boss=clamp.point({.006f,h*.096f,-.086f});
        const V3 axis=unit(Up-.446f*wheel.x);
        const V3 joint=axle+axis*.329f;
        const V3 seal=axle+axis*(rise-.206f);
        g.tube(axle,axle+.126f*axis,.029f,frameCoat,12);
        g.cone(axle+.116f*axis,axle+.139f*axis,.030f,.023f,anodized,10);
        g.tube(axle+.137f*axis,seal+.041f*axis,.021f,nickel,12,false);
        g.tube(seal+.031f*axis,seal+.059f*axis,.032f,gasket,10);
        g.tube(seal+.057f*axis,joint,.028f,gold,12,false);
        g.tube(seal+.055f*axis,seal+.067f*axis,.031f,bronze,10);
        g.tube(seal+.076f*axis,seal+.082f*axis,.029f,carbon,10,false);
        g.tube(joint,seat,.027f,gold,12);
        g.tube(seat-.023f*axis,seat+.016f*axis,.035f,cast,10);
        g.tube(seat,boss,.027f,gold,10,false);
        g.tube(lerp(seat,boss,.75f),boss,.032f,frameCoat,10);
        pipe(g,gasket,.004f,8,5,[&](int i){
            return bezier(wheel.point({-.142f,.066f*h,.070f}),wheel.point({-.182f,.141f*h,.183f}),
                          seat+.016f*h*wheel.y,boss,i*.125f);
        });
    }
}

void swingarm(Geo g) {
    for(float h:{-1.f,1.f}) {
        const V3 out=h*across;
        shell(g,frameCoat,{{-.784f,.115f*h,.330f,.011f,.021f},{-.749f,.115f*h,.330f,.016f,.037f},
            {-.542f,.116f*h,.351f,.017f,.039f},{-.374f,.116f*h,.400f,.020f,.067f},
            {-.235f,.097f*h,.438f,.026f,.077f},{-.154f,.104f*h,.426f,.018f,.027f}},.43f,2,2);
        g.tube(hub+.074f*out,hub+.133f*out,.032f,cast,12);
        g.tube(hub+.131f*out,hub+.139f*out,.019f,nickel,6);
        g.tube(pivot+.125f*out,pivot+.159f*out,.028f,bronze,10);
        g.tube(pivot+.157f*out,pivot+.165f*out,.016f,nickel,6);
        g.tube({-.342f,.117f*h,.432f},springFoot,.026f,cast,10);
        g.beam({-.661f,.131f*h,.353f},{-.317f,.132f*h,.458f},.006f,.012f,anodized);
    }
    g.beam({-.652f,.103f,.366f},{-.639f,.074f,.377f},.021f,.022f,cast);
}

// The final drive is concentric with the arm pivot. The two straight
// runs follow the common tangents, so the chain stays on the sprockets.
void chain(Geo g) {
    const V3 driven=hub-.096f*across, drive=pivot-.096f*across;
    constexpr float rear=.104f, front=.047f;
    const V3 axis=unit(drive-driven), radial=cross(axis,across);
    const float slope=(rear-front)/len(drive-driven);
    for(float h:{-1.f,1.f}) {
        const V3 n=axis*slope+h*radial*std::sqrt(1-slope*slope);
        const V3 a=driven+n*rear, b=drive+n*front;
        g.beam(a,b,.010f,.013f,ink);
        for(int i=0;i<28;++i) {
            V3 p=lerp(a,b,(i+.08f)/28)-.005f*across;
            V3 q=lerp(a,b,(i+.92f)/28)-.005f*across;
            g.beam(p,q,.002f,.010f,bronze);
        }
    }
    g.tube(drive-.006f*across,drive+.006f*across,front,cast,14);
    g.tube(driven-.004f*across,driven+.004f*across,rear,frameCoat,28);
    for(int i=0;i<7;++i) {
        const V2 d=dir(i*Tau/7);
        const V3 spoke{d.x,0,d.y};
        g.beam(driven+.025f*spoke-.005f*across,driven+.090f*spoke-.005f*across,.004f,.019f,cast);
    }
    pipe(g,bronze,.006f,20,6,[&](int i){
        const V2 d=dir(.5f*Pi+Pi*i/20)*rear;
        return driven+radial*d.y+axis*d.x;
    });
}

void shock(Geo g) {
    const V3 axis=unit(shockTop-springFoot), normal=cross(axis,across);
    g.tube(springFoot,shockTop,.013f,nickel,10);
    g.tube(lerp(springFoot,shockTop,.43f),shockTop,.025f,cast,10);
    for(float t:{.12f,.86f}) {
        const V3 p=lerp(springFoot,shockTop,t);
        g.tube(p-.008f*axis,p+.008f*axis,.043f,bronze,12);
    }
    pipe(g,gold,.006f,48,5,[&](int i){
        const V2 d=dir(Tau*6*i/48);
        return lerp(springFoot,shockTop,.13f+.72f*i/48)+.035f*(across*d.x+normal*d.y);
    });
}

// Transport a link in the bike's sagittal plane, matching both hinge centers.
Frame link(V3 start,V3 rest,V3 end) {
    const V3 a=unit(rest-start), b=unit(end-start), c=cross(b,across);
    const V3 axis=(end-start)/len(rest-start);
    Frame f{{},axis*a.x-c*a.z,across,axis*a.z+c*a.x};
    f.origin=start-f.vector(start);
    return f;
}

} // namespace

void brontide(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    tank(g,paint);
    saddle(g,paint);
    frame(g);
    motor(g);
    collector(g);
    Mesh right=part([&](Geo side){
        tail(side,paint);
        pipes(side);
        nose(side,paint);
        mirror(side,paint);
        bodywork(side,paint);
    });
    mirrorBody(g,right);
}

void brontideLamps(Geo g,Mat brake,bool) {
    for(float h:{-1.f,1.f}) {
        for(int i=0;i<7;++i) {
            auto cell=[&](float u,float v) {
                V3 p=lens((i+.058f+.884f*u)/7,v-.5f);
                p.y*=h;
                return p;
            };
            if(h>0) g.quad(cell(0,0),cell(0,1),cell(1,1),cell(1,0),brake);
            else g.quad(cell(1,0),cell(1,1),cell(0,1),cell(0,0),brake);
        }
    }
}

void brontideSuspension(Geo g,const Vehicle& v) {
    Vehicle local{.model=v.model,.steerAngle=v.steerAngle,.wheels=v.wheels};
    local.wheels[0].spin=local.wheels[2].spin=0;
    forks(g,wheelFrame(local,0),local.wheels[0].steer);
    static const Mesh arm=part([](Geo a){swingarm(a);chain(a);});
    static const Mesh damper=part(shock);
    const Frame swing=link(pivot,hub,wheelFrame(local,2).origin);
    const Frame spring=link(shockTop,springFoot,swing.point(springFoot));
    g.mesh.append(arm,g.frame.compose(swing));
    g.mesh.append(damper,g.frame.compose(spring));
}

} // namespace night

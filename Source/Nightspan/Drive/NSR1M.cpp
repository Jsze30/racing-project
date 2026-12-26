#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat carbon=lacquer(0x23252d);
constexpr Mat twill{0x32353d,.28f,.47f};
constexpr Mat blue=lacquer(0x2545dd);
constexpr Mat ink{0x06080c,.69f};
constexpr Mat polymer{0x17191e,.46f,.08f};
constexpr Mat frameCoat=steel(0x24262c,.39f);
constexpr Mat cast=steel(0x47474c,.46f);
constexpr Mat satin=steel(0x9a9ba1,.32f);
constexpr Mat machined=steel(0xc4c8cc,.22f);
constexpr Mat titanium=steel(0xa39c96,.34f);
constexpr Mat saddle{0x202027,.71f,.03f};
constexpr V3 ahead{1,0,0},out{0,1,0};

// A folded edge on a thin moulding. The first coordinate runs from the
// nose toward the tail on side panels, and outboard on forward faces.
template<class SurfacePoint>
void mould(Geo g,Mat m,int n,int k,SurfacePoint p,V3 tuck) {
    skin(g,m,n,k,p);
    skin(g,polymer,n,k,[&](float u,float v){return p(u,v)+tuck;},true);
    for(float edge:{0.f,1.f}) {
        skin(g,m,n,1,[&](float u,float t){return p(u,edge)+tuck*t;},edge==0);
        if(tuck.y==0 && p(edge,.5f).y==0) continue;
        skin(g,m,k,1,[&](float v,float t){return p(edge,v)+tuck*t;},edge==1);
    }
}

// Smooth half sections from the crown over the shoulder to the keel.
// A section gives half breadth, floor and crown height, respectively.
template<class Profile>
void hull(Geo g,Mat m,float back,float front,int n,int k,Profile profile,float fullness=.73f) {
    auto point=[&](float u,float v) {
        const float x=lerp(back,front,u);
        const V3 d=profile(x);
        const float a=Pi*v, c=std::cos(a);
        const float y=v==0 || v==1 ? 0.f : d.x*std::pow(std::sin(a),fullness);
        return V3{x,y,lerp(d.y,d.z,.5f+.5f*std::copysign(std::pow(std::abs(c),fullness),c))};
    };
    skin(g,m,n,k,point);
    for(float edge:{0.f,1.f}) {
        for(int j=0;j<k;++j) {
            V3 a=point(edge,float(j)/k),b=point(edge,float(j+1)/k);
            if(edge==1) std::swap(a,b);
            g.tri(a,b,lerp(point(edge,0),point(edge,1),.5f),m);
        }
    }
}

template<class Path>
void bead(Geo g,Mat m,float r,int count,Path path) {
    V3 last=path(0.f);
    for(int i=1;i<=count;++i) {
        const V3 p=path(float(i)/count);
        g.tube(last,p,r,m,6,false);
        last=p;
    }
}

void stud(Geo g,V3 p,V3 axis,float radius=.006f) {
    g.tube(p-.003f*axis,p+.002f*axis,radius,satin,6);
    g.tube(p+.002f*axis,p+.003f*axis,.47f*radius,ink,6);
}

V3 visor(float u,float v) {
    const float sweep=u*u*u*u*u*u;
    return {.765f-.050f*u*u-.170f*std::pow(v,1.65f)-.060f*v*sweep,
            u*(.144f+.038f*v),1.004f+.161f*v-.026f*u*u-.047f*v*u*u};
}

void cockpit(Geo g) {
    skin(g,clear(37),20,9,visor);
    bead(g,steel(0x8393a1),.0022f,16,[](float t){return visor(t,1);});
    bead(g,polymer,.005f,12,[](float t){return visor(t,0);});
    // Carbon ears carry the mirror bosses just outside the instrument binnacle.
    auto ear=[](float u,float v) {
        return lerp(visor(1,u),bezier({.680f,.210f,.931f},{.621f,.205f,.975f},
                    {.505f,.191f,.993f},{.474f,.190f,1.060f},u),v);
    };
    mould(g,carbon,10,3,[&](float u,float v){return ear(u,1-v);},{0,-.007f,-.007f});
    g.beam({.595f,.103f,1.025f},ear(.41f,.58f),.019f,.015f,frameCoat);
    for(float u:{.12f,.51f,.89f}) stud(g,ear(u,.24f),unit(out+Up),.0044f);
    const V3 pivot{.661f,.178f,.982f};
    g.cone(ear(.19f,.54f),pivot,.026f,.018f,polymer,12);
    g.cone(pivot,{.598f,.307f,1.030f},.013f,.010f,frameCoat,10);
    g.cone(pivot+.008f*Up,{.592f,.294f,1.041f},.008f,.009f,carbon,8);
    // Faceted pod with the turn signal let into its lower forward face.
    Geo pod=g.local({.581f,.334f,1.050f},-.27f,0,-.165f);
    auto rim=[](float u,float v) {
        const float y=2*u-1;
        const float h=section(u,{{0,.007f},{.17f,.029f},{.41f,.037f},{.84f,.031f},{1,.005f}});
        return V3{.012f*(1-y*y),.075f*y,(2*v-1)*h+.006f*y};
    };
    mould(pod,carbon,12,4,rim,{-.035f,0,0});
    skin(pod,glass(0x91a5b3,.82f),12,3,[&](float u,float v){
        return rim(.063f+.874f*u,.10f+.8f*v)-.036f*ahead;
    },true);
    skin(pod,glass(0x687179),9,2,[&](float u,float v){
        return rim(.14f+.73f*u,.18f+.24f*v)+.0015f*ahead;
    });
    for(int j=0;j<4;++j) {
        const V3 p=rim(.22f+.16f*j,.30f);
        pod.tube(p+.001f*ahead,p+.003f*ahead,.0045f,Mat{0xe09a51,.18f,.32f},8);
    }
}

// The central duct is open all the way back to the intake screen.
V3 lip(float u,float v) {
    return {.829f-.021f*v-.009f*u*u,u*(.054f+.034f*v),
            .752f+.070f*v+.018f*u*u*v-.004f*u*u};
}

void induction(Geo g) {
    auto throat=[](float u,float v,float t) {
        V3 p=lip(u,v);
        p.x-=.133f*t;
        p.y*=1-.25f*t;
        p.z+=t*(.010f-.020f*v);
        return p;
    };
    for(float edge:{0.f,1.f}) {
        skin(g,twill,8,4,[&](float u,float v){return throat(u,edge,v);},edge==1);
        bead(g,carbon,.0045f,8,[&](float u){return lip(u,edge);});
    }
    skin(g,frameCoat,4,5,[&](float u,float v){return throat(1,u,v);});
    skin(g,ink,8,3,[&](float u,float v){return throat(u,v,1);});
    for(int j=0;j<7;++j) {
        const float u=(j+.25f)/7.f;
        g.tube(throat(u,0,.92f),throat(u,1,.92f),.0016f,cast,5,false);
    }
    skin(g,carbon,10,10,[](float u,float v) {
        return lerp(lip(u,1),visor(u,0),v)+ahead*(.050f*v*(1-v));
    });
    mould(g,carbon,8,2,[](float u,float v){
        return lip(u,0)-V3{.008f,0,.012f}*(1-v);
    },{-.062f,0,0});
    bead(g,carbon,.004f,6,[](float t){return lip(1,t);});
}

V3 brow(float t) {
    return bezier(lip(1,.12f),{.819f,.149f,.818f},{.745f,.247f,.799f},{.638f,.258f,.866f},t);
}

void face(Geo g,V3 lamp) {
    // Crease above the running light folds into the outer wall of the scoop.
    auto cheek=[](float u,float v) {
        const V3 inner=lerp(lip(1,.12f),lip(1,1),sat(v*2));
        const V3 root=v<.5f?inner:lerp(inner,visor(1,0),2*v-1)+ahead*(.050f*(2*v-1)*(2-2*v));
        const V3 corner{.524f,.188f,1.016f};
        const V3 outer=bezier(brow(1),{.593f,.260f,.899f},{.544f,.205f,.958f},corner,v);
        const V3 high=bezier(visor(1,0),{.684f,.183f,.979f},{.579f,.188f,.978f},corner,u);
        const V3 chord=lerp(root,outer,u);
        return chord+(brow(u)-lerp(brow(0),brow(1),u))*(1-v)
                    +(high-lerp(visor(1,0),corner,u))*v
                    +out*(.060f*u*(1-u)*std::sin(Pi*v));
    };
    mould(g,carbon,17,10,cheek,{-.010f,-.006f,0});
    auto socket=[](float u,float v) {
        const float depth=.008f+.036f*std::sin(Pi*u)+.016f*u;
        return brow(u)-V3{.011f,.006f,0}-(1-v)*V3{.014f,0,depth};
    };
    skin(g,ink,20,3,socket);
    skin(g,twill,20,1,[&](float u,float v){return lerp(socket(u,1),brow(u),v);});
    auto guide=[&](float u,float v){
        const float t=.045f+.906f*u;
        return socket(t,.17f+.50f*v+.20f*u*u)+V3{.003f,.003f,0};
    };
    skin(g,satin,20,2,guide);
    skin(g,lit(0xe3f4ff,3.8f),20,2,[&](float u,float v){
        return guide(.018f+.96f*u,.14f+.68f*v)+V3{.002f,.002f,0};
    });
    auto lower=[&](float u,float v) {
        V3 bottom=bezier({.818f,.054f,.736f},{.785f,.144f,.758f},{.684f,.255f,.749f},{.562f,.249f,.747f},u);
        return lerp(bottom,socket(u,0),v)+V3{.007f,.007f,0}*v;
    };
    mould(g,twill,18,4,lower,{-.033f,-.005f,-.008f});
    skin(g,frameCoat,18,1,[&](float u,float v){return lerp(socket(u,0),lower(u,1),v);},true);
    g.cone(lamp-.099f*ahead,lamp-.015f*ahead,.045f,.040f,frameCoat,16);
    g.tube(lamp-.022f*ahead,lamp-.010f*ahead,.036f,ink,16);
    skin(g,machined,18,2,[&](float u,float v){
        const V2 a=dir(Tau*u);
        return lamp+(.034f-.008f*v)*(a.x*out+a.y*Up)-(.010f-.006f*std::sin(Pi*v))*ahead;
    });
    g.ellipsoid(lamp-.010f*ahead,{.012f,.027f,.027f},lit(0xa7cffa,1.4f),16,6);
    g.ellipsoid(lamp-.004f*ahead,{.008f,.018f,.017f},lit(0xf9fcff,5.8f),12,5);
}

// The long folded edge of the fairing crosses the radiator outlet. Leave
// the two spaces beside the vertical stay open to the recessed cooling fins.
void fairings(Geo g,Mat paint) {
    auto shoulder=[](float u,float v) {
        V3 lower=bezier({.735f,.192f,.722f},{.648f,.269f,.666f},
                        {.342f,.253f,.697f},{.079f,.204f,.665f},u);
        V3 top=bezier({.691f,.214f,.785f},{.507f,.286f,.852f},
                      {.182f,.221f,.862f},{.045f,.184f,.696f},u);
        return lerp(lower,top,v)+out*(.035f*v*(1-v));
    };
    mould(g,carbon,24,6,shoulder,{0,-.026f,-.008f});
    for(int band=0;band<2;++band) {
        auto flash=[&](float u,float v) {
            const float t=band==0 ? lerp(.045f+.065f*v,.465f-.052f*v,u)
                                  : lerp(.554f-.028f*v,.870f-.084f*v,u);
            return shoulder(t,.061f+v*(.295f-.084f*t))+.002f*out;
        };
        skin(g,blue,12,2,flash);
        skin(g,paint,12,1,[&](float u,float v){return flash(u,.11f*v)+.0008f*out;});
    }
    // Upper deck returns inboard over the spar and closes into the ram-air housing.
    skin(g,frameCoat,24,4,[&](float u,float v) {
        const V3 rail=bezier({.689f,.142f,.789f},{.501f,.162f,.819f},
                             {.225f,.181f,.839f},{.030f,.156f,.709f},u);
        return lerp(shoulder(u,1),rail,v);
    });
    auto blade=[](float u,float v) {
        V3 leading=bezier({.328f,.179f,.305f},{.375f,.209f,.463f},
                          {.597f,.237f,.625f},{.736f,.190f,.732f},v);
        V3 trailing=bezier({.118f,.202f,.369f},{.286f,.241f,.431f},
                           {.391f,.249f,.583f},{.435f,.252f,.707f},v);
        return lerp(leading,trailing,u)+out*(.046f*u*(1-u));
    };
    mould(g,twill,7,16,blade,{-.017f,-.018f,0});
    bead(g,carbon,.005f,13,[&](float t){return blade(.98f,t);});
    auto stay=[](float u,float v) {
        return V3{.329f+.046f*v-.056f*u,.217f+.037f*v+.031f*u*(1-u),
                  .485f+.216f*v-.024f*u};
    };
    mould(g,cast,4,6,stay,{0,-.036f,0});
    stud(g,stay(.5f,.069f),out,.010f);
    stud(g,shoulder(.926f,.58f),out);
    // Lower carbon wraps behind the header cutaway, then runs into the
    // polished strip below the exposed crankcase.
    auto lower=[](float u,float v) {
        V3 base=bezier({.283f,.148f,.174f},{.167f,.176f,.173f},
                       {-.061f,.162f,.182f},{-.145f,.144f,.218f},u);
        V3 crest=bezier({.343f,.199f,.407f},{.114f,.257f,.325f},
                        {.013f,.218f,.363f},{-.079f,.165f,.321f},u);
        return lerp(base,crest,v)+out*(.085f*v*(1-v));
    };
    mould(g,carbon,16,6,lower,{0,-.020f,-.006f});
    skin(g,paint,16,3,[&](float u,float v){
        return lower(u,.32f*v+.01f)+.002f*out;
    });
    for(float t:{.17f,.74f}) stud(g,lower(t,.196f)+.002f*out,out,.008f);
    mould(g,twill,5,9,[](float u,float v) {
        const V3 toe{.392f-.142f*u,.127f+.018f*u,.130f};
        const V3 hinge{.408f-.129f*u,.193f+.009f*u,.440f-.058f*u};
        return lerp(toe,hinge,v)+V3{-.034f,-.008f,0}*std::sin(Pi*v);
    },{-.011f,-.014f,0});
    skin(g,frameCoat,12,4,[](float u,float v) {
        const float x=lerp(.390f,-.23f,u);
        return V3{x,v*section(x,{{-.23f,.123f},{0,.145f},{.390f,.127f}}),
                  .130f+.047f*smooth(.27f,.12f,x)+.009f*v*v};
    });
}

// The knee pocket is narrower than the tank shoulder. The aluminum shell
// and the black intake cover meet at an oblique seam ahead of the filler.
V3 reservoir(float u,float v) {
    const float a=Pi*v,c=std::cos(a);
    const float x=lerp(-.179f,.170f-.114f*v,u);
    const float w=section(x,{{-.179f,.085f},{-.132f,.123f},{-.027f,.183f},{.082f,.203f},{.17f,.188f}});
    const float top=section(x,{{-.179f,.866f},{-.122f,.903f},{-.040f,.993f},{.053f,1.020f},{.17f,1.006f}});
    const float bottom=section(x,{{-.179f,.818f},{-.076f,.772f},{.066f,.760f},{.17f,.818f}});
    const float breadth=v==0 || v==1 ? 0.f : std::pow(std::sin(a),.71f);
    const float undercut=.043f*smooth(.47f,.77f,v)*(1-smooth(.005f,.16f,x));
    return {x,(w-undercut)*breadth,lerp(bottom,top,.5f+.5f*std::copysign(std::pow(std::abs(c),.68f),c))};
}

void tank(Geo g,Mat paint) {
    skin(g,paint,22,18,reservoir);
    auto shroud=[](float u,float v) {
        const V3 rear=reservoir(1,v);
        const V3 tip{.37f-.027f*v,.54f*rear.y,.852f+.118f*std::cos(Pi*v)};
        return lerp(rear,tip,u)+V3{0,.022f*rear.y,.044f}*(u*(1-u));
    };
    skin(g,lacquer(0x13151a),14,18,shroud);
    for(int i=0;i<18;++i) {
        const float a=i/18.f,b=(i+1)/18.f;
        g.tri(shroud(1,b),shroud(1,a),{.362f,0,.852f},polymer);
        g.tri(reservoir(0,a),reservoir(0,b),{-.179f,0,.842f},polymer);
    }
    bead(g,polymer,.0024f,16,[&](float t){return shroud(0,t);});
    // Tapered blue hooks point back along the crown, either side of the cap.
    skin(g,blue,12,2,[](float u,float v){
        const float t=.099f+.032f*u+.021f*v*u;
        return reservoir(.505f+.489f*u,t)+.002f*Up;
    });
    skin(g,blue,3,8,[](float u,float v){
        return reservoir(.933f+.061f*u,.129f+.108f*v)+.0023f*Up;
    });
    for(int j=0;j<4;++j) {
        const float t=.52f+j*.096f;
        skin(g,ink,3,5,[&](float u,float v){
            return shroud(t+.049f*u+.061f*v,.205f+.132f*v)+.002f*(out+Up);
        });
    }
    hull(g,polymer,-.233f,.358f,19,8,[](float x){
        return V3{section(x,{{-.233f,.076f},{-.041f,.166f},{.20f,.174f},{.358f,.088f}}),
                  .655f+.079f*smooth(.008f,.33f,x),.822f+.059f*smooth(.08f,.34f,x)};
    });
}

void filler(Geo g) {
    Geo cap=g.local({.094f,0,1.018f},0,-.066f);
    cap.tube({0,0,-.012f},{},.059f,polymer,24);
    cap.tube({},{0,0,.004f},.054f,machined,24);
    cap.tube({0,0,.004f},{0,0,.005f},.039f,frameCoat,20);
    cap.tube({0,0,.005f},{0,0,.008f},.034f,satin,20);
    cap.beam({-.019f,0,.009f},{.008f,0,.009f},.009f,.003f,ink);
    for(int i=0;i<5;++i) stud(cap,V3{dir(Tau*i/5)*.047f,.004f},Up,.0038f);
}

V3 lens(float u,float v) {
    return {-.867f-.062f*v+.004f*u*u,(.029f+.013f*v)*u,.923f+.112f*v-.009f*v*u*u};
}

void tail(Geo g,Mat paint,const Spec& s) {
    // The dip of the seat is fixed to the rider's hip station.
    const float hip=-.19f*s.wheelbase;
    hull(g,saddle,-.526f,-.118f,23,12,[&](float x) {
        const float z=s.seatHeight+section(x,{{-.526f,.080f},{-.443f,.039f},
                      {hip,0},{-.176f,.007f},{-.118f,.024f}});
        return V3{section(x,{{-.526f,.127f},{-.43f,.154f},{hip,.130f},{-.118f,.083f}}),
                  z-.061f,z};
    },.64f);
    hull(g,polymer,-.859f,-.144f,24,10,[](float x) {
        return V3{section(x,{{-.859f,.043f},{-.667f,.077f},{-.455f,.138f},{-.144f,.090f}}),
                  section(x,{{-.859f,.913f},{-.644f,.835f},{-.368f,.741f},{-.144f,.694f}}),
                  section(x,{{-.859f,1.023f},{-.695f,.987f},{-.482f,.896f},{-.221f,.834f},{-.144f,.831f}})};
    });
    hull(g,saddle,-.891f,-.527f,16,10,[](float x) {
        return V3{section(x,{{-.891f,.050f},{-.751f,.095f},{-.638f,.104f},{-.527f,.074f}}),
                  section(x,{{-.891f,1.028f},{-.669f,.951f},{-.527f,.875f}}),
                  section(x,{{-.891f,1.044f},{-.820f,1.060f},{-.675f,1.047f},{-.609f,1.012f},{-.527f,.916f}})};
    },.65f);
    // Outboard blades bridge the daylight openings on each side of the
    // passenger seat. The silver rolls over the top and carries a blue spear.
    auto fin=[](float u,float v) {
        const V3 bottom=bezier({-.393f,.119f,.818f},{-.669f,.182f,.877f},
                               {-.690f,.155f,.983f},{-.937f,.047f,1.031f},u);
        const V3 top=bezier({-.425f,.126f,.863f},{-.629f,.169f,1.029f},
                            {-.733f,.138f,1.058f},{-.936f,.038f,1.045f},u);
        return lerp(bottom,top,v)+out*(.069f*v*(1-v));
    };
    mould(g,carbon,20,6,fin,{0,-.015f,-.005f});
    skin(g,paint,18,3,[&](float u,float v){
        return fin(.316f+.648f*u,.55f+.45f*v)+.002f*out;
    });
    skin(g,blue,18,2,[&](float u,float v){
        return fin(.372f+.557f*u+.044f*v,.464f+.249f*v)+.0032f*out;
    });
    skin(g,twill,20,4,[&](float u,float v){
        const V3 edge=fin(u,1);
        const V3 inner=bezier({-.432f,.080f,.876f},{-.631f,.096f,1.035f},
                              {-.768f,.070f,1.049f},{-.936f,0,1.047f},u);
        return lerp(edge,inner,v);
    });
    // Hollow vee-shaped light carrier with two vertical red guides.
    auto back=[](float u,float v){return lens(u,v)+.086f*ahead;};
    skin(g,polymer,3,8,[&](float t,float v){return lerp(lens(1,v),back(1,v),t);},true);
    for(float edge:{0.f,1.f})
        skin(g,frameCoat,5,2,[&](float u,float t){return lerp(lens(u,edge),back(u,edge),t);},edge==1);
    skin(g,Mat{0x680819,.16f,.34f},6,9,lens,true);
    bead(g,lit(0xe21621,1.66f),.003f,8,[](float t){return lens(.87f,t)-.001f*ahead;});
    // Rear frame rails meet the shared damper crossmember below the saddle.
    g.cone({-.170f,.101f,.736f},{-.626f,.093f,.869f},.027f,.014f,frameCoat,9);
    g.cone({-.218f,.086f,.691f},{-.468f,.111f,.805f},.015f,.021f,cast,8);
    g.cone({-.484f,.090f,.822f},{-.730f,.046f,.915f},.019f,.011f,frameCoat,8);
    stud(g,{-.458f,.134f,.827f},out,.008f);
    // Plate stays, the rear indicators and a reflector above the plate.
    const V3 lug=s.plate+V3{.037f,.052f,.021f};
    g.beam({-.710f,.041f,.876f},{-.864f,.041f,.816f},.037f,.036f,polymer);
    g.beam({-.853f,.041f,.817f},lug,.024f,.033f,polymer);
    g.beam(lug-.019f*ahead,lug-.052f*out,.019f,.041f,frameCoat);
    g.cone({-.835f,.036f,.826f},{-.863f,.132f,.828f},.014f,.008f,polymer,8);
    g.ellipsoid({-.867f,.157f,.830f},{.019f,.056f,.019f},polymer,10,5);
    g.ellipsoid({-.877f,.157f,.830f},{.011f,.050f,.014f},glass(0x85868b),10,5);
    for(int i=0;i<3;++i) {
        const V3 p{-.885f,.138f+i*.019f,.83f};
        g.tube(p,p-.004f*ahead,.0045f,Mat{0xd3934f,.22f,.4f},6);
    }
}

void bracket(Geo g,V3 plate) {
    const V3 p=plate+V3{.032f,0,.066f};
    g.beam(p,{-.840f,0,.815f},.067f,.022f,polymer);
    g.ellipsoid(p,{.024f,.069f,.021f},frameCoat,12,5);
    g.ellipsoid(p-.013f*ahead,{.014f,.055f,.016f},Mat{0xa51020,.25f,.27f,.23f},12,5);
}

void chassis(Geo g,const Spec& s) {
    // Deltabox spars fan out from the steering head around the cylinder head.
    const Frame stem=bikeHeadstock(s);
    auto spar=[&](float u,float v) {
        const V3 high=bezier(stem.point({0,.041f,-.022f}),{.230f,.190f,.917f},
                             {.080f,.178f,.740f},{-.138f,.155f,.720f},u);
        const V3 low=bezier(stem.point({0,.040f,-.144f}),{.231f,.172f,.781f},
                            {.037f,.201f,.678f},{-.081f,.164f,.533f},u);
        return lerp(low,high,v)+out*(.024f*v*(1-v));
    };
    mould(g,frameCoat,18,6,spar,{0,-.035f,0});
    bead(g,cast,.004f,15,[&](float t){return spar(t,.81f);});
    auto cheek=[](float u,float v) {
        const V3 a=bezier({-.072f,.162f,.380f},{-.105f,.162f,.529f},
                          {-.034f,.174f,.590f},{.025f,.182f,.702f},v);
        const V3 b=bezier({-.141f,.154f,.392f},{-.166f,.144f,.545f},
                          {-.101f,.154f,.662f},{-.164f,.146f,.731f},v);
        return lerp(a,b,u)+out*(.022f*u*(1-u));
    };
    mould(g,frameCoat,6,10,cheek,{0,-.044f,0});
    for(V3 p:{V3{-.100f,.170f,.410f},V3{-.102f,.164f,.529f},V3{.171f,.182f,.804f}}) {
        g.tube(p-.030f*out,p,.023f,cast,12);
        g.tube(p,p+.002f*out,.016f,ink,12);
        stud(g,p+.002f*out,out,.010f);
    }
    // Barrel and head are a single inclined bank across the frame.
    Geo bank=g.local({.072f,0,.435f},0,-.412f);
    for(float y:{.042f,.126f}) {
        bank.tube({0,y,0},{0,y,.189f},.056f,cast,10,false);
        bank.tube({0,y,.186f},{0,y,.247f},.063f,frameCoat,10);
    }
    for(float z:{.155f,.174f,.234f}) {
        bank.tube({0,0,z},{0,.176f,z},.071f,frameCoat,12);
        bank.tube({0,.176f,z},{0,.179f,z},.043f,cast,10);
    }
    g.tube({.017f,0,.468f},{.017f,.164f,.468f},.146f,frameCoat,18);
    g.tube({.112f,0,.405f},{.112f,.177f,.405f},.106f,cast,16);
    g.tube({.146f,.153f,.402f},{.146f,.202f,.402f},.071f,frameCoat,16);
    g.cone({.146f,.202f,.402f},{.146f,.218f,.402f},.064f,.051f,cast,16);
    for(int j=0;j<6;++j) {
        const V2 d=dir(Tau*j/6);
        stud(g,{.146f+.060f*d.x,.207f,.402f+.060f*d.y},out);
    }
    g.cone({.021f,.123f,.402f},{.023f,.093f,.230f},.089f,.066f,cast,10);
}

void caseCover(Geo g,float side) {
    const bool clutch=side>0;
    const V3 axis=side*out;
    const V3 p=clutch?V3{-.013f,.199f,.523f}:V3{.051f,-.203f,.494f};
    const float r=clutch?.110f:.095f;
    g.tube(p-.073f*axis,p,r*1.06f,polymer,22);
    g.cone(p,p+.017f*axis,r,.84f*r,cast,22);
    g.tube(p+.016f*axis,p+.020f*axis,r*.75f,frameCoat,20);
    g.cone(p+.020f*axis,p+.031f*axis,r*.43f,r*.36f,cast,18);
    g.torus(p+.019f*axis,axis,r*.81f,.003f,frameCoat,20,4);
    for(int i=0;i<10;++i) {
        const V2 d=dir(Tau*i/10+.14f);
        const V3 a=p+r*V3{d.x,0,d.y};
        g.tube(a-.016f*axis,a+.006f*axis,.0094f,frameCoat,8);
        stud(g,a+.006f*axis,axis);
    }
    if(clutch) {
        const V3 cap=p+V3{-.054f,.017f,.062f};
        g.tube(cap-.016f*axis,cap,.020f,polymer,12);
        g.beam(cap-.013f*Up,cap+.013f*Up,.011f,.009f,cast);
    }
}

void cooling(Geo g) {
    auto matrix=[](float u,float v) {
        const float y=(.136f+.057f*v)*u;
        return V3{.304f+.146f*v+.044f*u*u,y,.242f+.477f*v};
    };
    mould(g,ink,10,4,matrix,{-.026f,0,0});
    for(int i=0;i<28;++i) {
        const float t=(i+.5f)/28;
        skin(g,steel(0x54545a,.59f),6,1,[&](float u,float v){
            return matrix(u,t+.009f*v)+.0018f*ahead;
        });
    }
    for(float u:{.226f,.495f,.775f,.975f})
        bead(g,frameCoat,.004f,4,[&](float v){return matrix(u,v)+.002f*ahead;});
    for(float v:{.01f,.294f,.988f})
        bead(g,cast,.009f,6,[&](float t){return matrix(t,v);});
    g.tube(matrix(1,0),matrix(1,1),.017f,frameCoat,10);
    g.cone(matrix(1,.50f),{.208f,.178f,.534f},.019f,.017f,rubber(),9);
}

// Two headers on this side of the centreline. The curves turn under the sump
// before the mirrored pairs meet in the transverse catalyst.
void headers(Geo g) {
    for(int i=0;i<2;++i) {
        const float y=.042f+.084f*i;
        auto run=[&](float u) {
            const V3 a{.195f,y,.614f},bend{.305f-.012f*i,y,.279f};
            if(u<.5f) return bezier(a,{.341f,y,.568f},{.254f,y,.391f},bend,2*u);
            return bezier(bend,{.343f-.012f*i,y,.195f},{.219f,y,.182f},
                          {.094f,.039f+.058f*i,.194f},2*u-1);
        };
        skin(g,steel(0x967655,.35f),17,9,[&](float u,float v) {
            const V3 t=unit(run(sat(u+.001f))-run(sat(u-.001f)));
            const V2 a=dir(Tau*v);
            return run(u)+.0205f*(out*a.x+unit(cross(out,t))*a.y);
        });
        for(float u:{.055f,.596f,.869f}) g.tube(run(u-.005f),run(u+.005f),.022f,titanium,9,false);
        g.cone(run(1),{-.084f,.068f,.196f},.022f,.034f,titanium,10,false);
    }
    hull(g,cast,-.344f,-.038f,11,8,[](float x){
        return V3{section(x,{{-.344f,.087f},{-.281f,.138f},{-.093f,.135f},{-.038f,.089f}}),
                  .140f+.031f*smooth(-.272f,-.344f,x),.255f+.016f*smooth(-.216f,-.344f,x)};
    },.50f);
}

void silencer(Geo g,const Spec& s) {
    const V3 tip=s.tailpipe;
    const V3 start{-.416f,.184f,.283f};
    const V3 axis=unit(tip-start);
    const auto at=[&](float d){return tip-axis*d;};
    const V3 elbow{-.333f,.155f,.234f};
    g.cone({-.177f,.099f,.200f},elbow,.048f,.045f,titanium,14);
    g.cone(elbow,start,.045f,.055f,titanium,14);
    g.cone(start,at(.291f),.054f,.073f,satin,16);
    g.cone(at(.293f),at(.045f),.073f,.079f,titanium,20,false);
    g.cone(at(.045f),tip,.079f,.064f,machined,20,false);
    for(float d:{.289f,.049f}) g.tube(at(d+.004f),at(d),d>.12f?.074f:.080f,satin,20,false);
    // Rolled return with a dark bore inside the bright titanium end cap.
    g.cone(tip,at(.007f),.064f,s.outlet,satin,20,false);
    g.tube(at(.006f),at(.074f),s.outlet,ink,18,false);
    g.tube(at(.077f),at(.074f),s.outlet,ink,18);
    g.torus(at(.004f),axis,s.outlet+.002f,.003f,machined,18,5);
    const V3 pivot{-.305f,.196f,.343f};
    g.beam(pivot,at(.271f)+.042f*Up,.022f,.016f,cast);
    g.beam(pivot,{-.236f,.165f,.411f},.019f,.021f,frameCoat);
    stud(g,pivot+.010f*out,out,.009f);
    auto shield=[](float u,float v) {
        const V3 a=bezier({-.102f,.148f,.209f},{-.266f,.183f,.167f},
                          {-.357f,.196f,.199f},{-.453f,.222f,.260f},u);
        const V3 b=bezier({-.071f,.166f,.264f},{-.212f,.195f,.279f},
                          {-.353f,.221f,.289f},{-.422f,.227f,.360f},u);
        return lerp(a,b,v)+out*(.053f*v*(1-v));
    };
    mould(g,satin,12,5,shield,{0,-.012f,0});
    for(float u:{.28f,.81f}) stud(g,shield(u,.44f),out,.008f);
}

} // namespace

void r1M(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    Mesh half;
    Geo rightHalf{half};
    cockpit(rightHalf);
    induction(rightHalf);
    face(rightHalf,s.head);
    fairings(rightHalf,paint);
    tank(rightHalf,paint);
    tail(rightHalf,paint,s);
    chassis(rightHalf,s);
    cooling(rightHalf);
    headers(rightHalf);
    mirrorBody(g,half);
    filler(g);
    bracket(g,s.plate);
    for(float side:{-1.f,1.f}) caseCover(g,side);
    silencer(g,s);
}

void r1MLamps(Geo g,Mat brake,bool) {
    for(float side:{-1.f,1.f}) {
        skin(g,brake,3,9,[&](float u,float v) {
            V3 p=lens(.225f+.49f*u,.058f+.891f*v)-.002f*ahead;
            p.y*=side;
            return p;
        },side>0);
    }
}

} // namespace night

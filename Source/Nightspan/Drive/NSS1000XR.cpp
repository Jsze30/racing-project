#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 nose{1,0,0},out{0,1,0};
constexpr Mat shadow{0x080b0f,.65f},trim{0x191e24,.48f,.12f},hide{0x242529,.71f};
constexpr Mat basalt=steel(0x383b41,.42f),cast=steel(0x606268,.47f),silver=steel(0xbfc4c7,.29f);
constexpr Mat pewter=steel(0x909195,.37f),satin=lacquer(0xc7d0d8),citron=lacquer(0xe8ef26);
constexpr Mat ink=lacquer(0x14171c),ice=lit(0xe2f4ff,3.6f);

// Closed half sections. Flatten the crown and keel without a hard chine.
void hull(Geo g,Mat m,std::initializer_list<V2> top,std::initializer_list<V2> bottom,
          std::initializer_list<V2> width,int n,float shoulder=.30f) {
    const auto p=[&](float u,float v) {
        const float x=lerp(top.begin()->x,(top.end()-1)->x,u);
        const V2 d=dir(Pi*v);
        const float y=v==1?0.f:d.y*(1+shoulder*d.x*d.x)*section(x,width);
        return V3{x,y,lerp(section(x,bottom),section(x,top),.5f+.5f*d.x*(1+shoulder*d.y*d.y))};
    };
    skin(g,m,n,10,p);
    for (float u:{0.f,1.f}) {
        const V3 mid=lerp(p(u,0),p(u,1),.5f);
        for (int i=0;i<10;++i) {
            V3 a=p(u,.1f*i),b=p(u,.1f*(i+1));
            if (u==1) std::swap(a,b);
            g.tri(mid,a,b,m);
        }
    }
}

// Two cubic rails follow the upper and lower edges of a pressed side panel.
auto rails(std::array<V3,4> a,std::array<V3,4> b,float crown) {
    return [=](float u,float v) {
        return lerp(bezier(a[0],a[1],a[2],a[3],u),bezier(b[0],b[1],b[2],b[3],u),v)
               +out*(4*crown*v*(1-v));
    };
}

template<class F>
void panel(Geo g,Mat m,F p,float depth,int steps=8) {
    const V3 inset=out*depth;
    skin(g,m,steps,4,p);
    skin(g,trim,steps,4,[&](float u,float v){return p(u,v)-inset;},true);
    for (float edge:{0.f,1.f}) {
        skin(g,m,steps,1,[&](float u,float w){return p(u,edge)-w*inset;},edge==0);
        skin(g,m,4,1,[&](float v,float w){return p(edge,v)-w*inset;},edge==1);
    }
}

template<class F>
void flash(Geo g,Mat m,F p,V2 a,V2 b,V2 c,V2 d) {
    skin(g,m,8,2,[&](float u,float v){
        const V2 t=lerp(lerp(a,b,u),lerp(c,d,u),v);
        return p(t.x,t.y)+.0018f*out;
    });
}

void screw(Geo g,V3 p,float r) {
    g.tube(p-.005f*out,p+.003f*out,r,pewter,8);
    g.tube(p+.003f*out,p+.004f*out,r*.48f,shadow,6);
}

void coachwork(Geo g,const Spec& s,Mat blue) {
    const float hip=-.19f*s.wheelbase;
    // Two levels of foam share a continuous pan. Sample the low point exactly.
    const float aft=hip-.565f,tip=hip+.1695f;
    hull(g,hide,{{aft,.955f},{-.77f,.981f},{-.585f,.977f},{-.525f,.957f},
                 {-.412f,.883f},{hip,s.seatHeight},{-.187f,.876f},{tip,.933f}},
         {{aft,.934f},{-.59f,.904f},{-.415f,.794f},{hip,.785f},{tip,.824f}},
         {{aft,.045f},{-.72f,.129f},{-.569f,.143f},{-.382f,.156f},{hip,.142f},{tip,.091f}},26,.42f);
    hull(g,trim,{{-.923f,.954f},{-.8f,.961f},{-.559f,.934f},{-.316f,.823f},{-.092f,.892f}},
         {{-.923f,.914f},{-.847f,.836f},{-.565f,.755f},{-.312f,.639f},{-.092f,.685f}},
         {{-.923f,.049f},{-.828f,.133f},{-.617f,.155f},{-.349f,.134f},{-.092f,.131f}},16);
    // Black tank spine between the painted cheeks.
    hull(g,ink,{{-.178f,.871f},{-.111f,.995f},{.016f,1.077f},{.125f,1.081f},{.258f,1.056f},{.43f,.982f}},
         {{-.178f,.777f},{.048f,.666f},{.43f,.79f}},
         {{-.178f,.083f},{-.077f,.166f},{.098f,.199f},{.287f,.176f},{.43f,.105f}},20);
    const auto tank=rails({{{-.211f,.102f,.826f},{-.035f,.18f,1.105f},{.153f,.137f,.968f},{.582f,.171f,.997f}}},
                          {{{-.207f,.116f,.749f},{.113f,.22f,.555f},{.274f,.247f,.906f},{.645f,.215f,.859f}}},.059f);
    panel(g,blue,tank,.086f,16);
    flash(g,satin,tank,{.337f,.045f},{.865f,.27f},{.415f,.25f},{.931f,.307f});
    flash(g,citron,tank,{.335f,.067f},{.38f,.195f},{.353f,.145f},{.42f,.254f});
    const auto knee=rails({{{-.183f,.145f,.741f},{.074f,.276f,.888f},{.084f,.259f,.846f},{.358f,.249f,.841f}}},
                          {{{-.113f,.154f,.675f},{.089f,.2f,.644f},{.205f,.234f,.701f},{.393f,.253f,.804f}}},.024f);
    panel(g,trim,knee,.062f);
    const auto flank=rails({{{.085f,.209f,.637f},{.316f,.301f,.848f},{.352f,.305f,.911f},{.751f,.186f,.844f}}},
                            {{{.128f,.19f,.619f},{.358f,.246f,.671f},{.561f,.25f,.692f},{.741f,.19f,.819f}}},.018f);
    panel(g,ink,flank,.046f,12);
    flash(g,satin,flank,{.457f,.08f},{.951f,.16f},{.55f,.405f},{.82f,.595f});
    flash(g,pewter,flank,{.23f,.506f},{.717f,.678f},{.173f,.86f},{.65f,.745f});
    flash(g,citron,flank,{.276f,.352f},{.546f,.471f},{.213f,.454f},{.453f,.621f});
    const auto tail=rails({{{-.595f,.135f,.899f},{-.471f,.178f,.841f},{-.406f,.148f,.778f},{-.156f,.138f,.776f}}},
                           {{{-.531f,.143f,.764f},{-.452f,.151f,.728f},{-.279f,.127f,.601f},{-.14f,.117f,.693f}}},.018f);
    panel(g,blue,tail,.043f);
    flash(g,satin,tail,{.038f,.033f},{.213f,.069f},{.167f,.394f},{.314f,.413f});
    flash(g,citron,tail,{.132f,.255f},{.314f,.425f},{.175f,.413f},{.294f,.453f});
    flash(g,shadow,tail,{.178f,.532f},{.659f,.39f},{.279f,.785f},{.637f,.471f});
    // Passenger grip and cast luggage carrier rise above the tail panels.
    panel(g,basalt,rails({{{-.964f,.097f,.978f},{-.8f,.184f,1.014f},{-.65f,.204f,.963f},{-.524f,.154f,.874f}}},
                         {{{-.949f,.105f,.956f},{-.757f,.182f,.971f},{-.607f,.196f,.92f},{-.521f,.151f,.834f}}},.004f),.043f);
    g.beam({-.87f,.083f,.93f},{-.868f,.141f,.975f},.034f,.029f,basalt);
    g.beam({-.915f,0,.963f},{-.913f,.123f,.967f},.051f,.02f,basalt);
    g.beam({-.95f,0,.971f},{-.949f,.095f,.97f},.019f,.018f,basalt);
}

void front(Geo g,Mat blue) {
    // Sections run across the nose and back under the screen. The rising outer
    // corners leave the projectors recessed below the painted upper eyelids.
    const auto face=[](float u,float v) {
        return V3{.807f-.104f*u*u-.106f*v+.017f*u*v,
                  .036f+.170f*u+.006f*v,
                  .824f+.055f*u+(.199f+.049f*u)*v};
    };
    const auto lower=[](float u){return .061f+.026f*u+.128f*u*u;};
    const auto upper=[](float u){return .136f+.54f*u-.151f*u*u+.132f*std::sin(Pi*u);};
    constexpr float inner=.068f,outer=.945f;
    const auto eye=[&](float u,float v){
        const float t=lerp(inner,outer,u);
        return face(t,lerp(lower(u),upper(u),v));
    };
    skin(g,glass(0x0b121a),12,4,eye);
    for (float edge:{0.f,1.f}) {
        skin(g,trim,12,1,[&](float u,float v){return eye(u,edge)+.012f*v*nose;},edge==0);
        skin(g,trim,4,1,[&](float v,float w){return eye(edge,v)+.012f*w*nose;},edge==1);
        skin(g,blue,4,2,[&](float v,float w){
            const float u=edge==0?inner*w:lerp(outer,1.f,w);
            return face(u,lerp(lower(edge),upper(edge),v))+.012f*nose;
        },true);
    }
    for (bool brow:{false,true}) {
        skin(g,brow?blue:basalt,16,4,[&](float u,float v) {
            const float t=sat((u-inner)/(outer-inner));
            return face(u,brow?lerp(upper(t),1.f,v):v*lower(t))+.012f*nose;
        });
    }
    skin(g,ice,12,2,[&](float u,float v){return eye(.038f+.91f*u,.055f+.115f*v)+.005f*nose;});
    skin(g,ice,2,4,[&](float u,float v){return eye(.885f+.063f*u,.17f+.548f*v)+.005f*nose;});
    // The twin rectangular optics step up outwards under each brow.
    for (float center:{.36f,.69f}) {
        const auto projector=[&](float u,float v,float scale,float depth) {
            const float a=2*u-1,b=2*v-1;
            const float t=.156f*scale*a*(1-.18f*b*b*b*b);
            const float h=.56f-.84f*t+.262f*scale*b;
            return eye(center+t,h)+depth*nose;
        };
        skin(g,basalt,8,4,[&](float u,float v){return projector(u,v,1,.003f);});
        skin(g,silver,8,4,[&](float u,float v){return projector(u,v,.89f,.005f);});
        skin(g,glass(0x536475),8,4,[&](float u,float v){return projector(u,v,.78f,.006f);});
        skin(g,ice,8,4,[&](float u,float v) {
            return projector(u,v,.63f,.007f+.005f*std::sin(Pi*u)*std::sin(Pi*v));
        });
    }
    const auto rim=[&](float v){return face(1,v)+.012f*nose;};
    const auto back=[](float v){return V3{.511f+.032f*v,.185f-.024f*v,.848f+.256f*v};};
    skin(g,blue,6,6,[&](float u,float v){
        return lerp(rim(v),back(v),u)+out*(.07f*u*(1-u));
    });
    skin(g,trim,6,4,[&](float u,float v){return lerp(back(v),rim(v),u)-.032f*out;});
    skin(g,blue,6,1,[&](float v,float w){return back(v)-.032f*w*out;},true);
    for (float v:{0.f,1.f}) {
        skin(g,v==1?blue:trim,6,2,[&](float u,float w){
            return lerp(rim(v),back(v),u)+out*((1-w)*.07f*u*(1-u)-.032f*w);
        },v==0);
    }
    // The center scoop has its own black throat and folded blue beak.
    skin(g,shadow,4,6,[&](float u,float v){
        const V3 a=face(0,v);
        return V3{a.x-.016f*(1-u*u)*(1-v),a.y*u,a.z};
    });
    skin(g,ink,2,6,[&](float u,float v){return face(0,v)+.012f*u*nose;});
    skin(g,ink,5,5,[&](float u,float v){
        return lerp(face(u,1)+.012f*nose,V3{.683f-.14f*u,.161f*u,1.115f-.011f*u},v);
    });
    g.quad({.701f,0,1.023f},{.713f,0,1.023f},{.713f,.042f,1.023f},{.701f,.042f,1.023f},trim);
    g.tri({.713f,0,1.023f},{.713f,.042f,1.023f},{.683f,0,1.115f},ink);
    const auto chin=[&](float u,float v) {
        const V3 tip{.872f-.159f*u*u,.216f*u,.796f+.088f*u*u-.009f*smooth(.1f,.2f,u)};
        const V3 root{.675f-.106f*u*u,.2f*u,.833f+.047f*u};
        return lerp(tip,root,v)+Up*(.075f*v*(1-v));
    };
    skin(g,blue,14,5,chin);
    skin(g,trim,14,5,[&](float u,float v){return chin(u,v)-.017f*Up;},true);
    skin(g,blue,14,1,[&](float u,float w){return chin(u,0)-.017f*w*Up;},true);
    skin(g,blue,5,1,[&](float v,float w){return chin(1,v)-.017f*w*Up;},true);
    // A shadowed liner behind the lights hides the gap to the fork tunnel.
    skin(g,trim,8,4,[&](float u,float v){
        return lerp(V3{.659f-.012f*u,.178f*u,.824f+.039f*u},
                    V3{.683f-.14f*u,.161f*u,1.115f-.011f*u},v);
    },true);
    g.tube({.445f,.254f,.695f},{.461f,.308f,.699f},.008f,trim,7);
    g.ellipsoid({.461f,.315f,.7f},{.02f,.044f,.013f},basalt,10,4);
    g.ellipsoid({.475f,.319f,.701f},{.008f,.036f,.008f},Mat{0xd09554,.22f,.37f},10,4);
}

void windshield(Geo g) {
    // Sheared sides and a clipped notch just below the flared top corners.
    const auto screen=[](float u,float v) {
        const float w=section(v,{{0,.116f},{.34f,.159f},{.56f,.166f},{.688f,.143f},{.91f,.191f},{1,.18f}});
        // Bow forwards around the top edge of the instrument housing.
        return V3{.826f-.036f*v-.034f*u*u-.182f*v*v*v*v,u*w,
                  1.038f+.352f*v+u*u*(.055f-.095f*v)};
    };
    skin(g,clear(49),8,14,screen);
    skin(g,ink,8,4,[&](float u,float v){
        return lerp(V3{.714f-.098f*u,.149f*u,1.018f+.067f*u},screen(u,0),v)-.005f*nose;
    },true);
    skin(g,trim,8,4,[&](float u,float v){
        return lerp(screen(u,0)-.005f*nose,V3{.715f-.057f*u,.139f*u,1.122f},v);
    });
    skin(g,ink,8,3,[&](float u,float v){return screen(u,v*(.215f-.107f*u))-.003f*nose;});
    const Mat edge=glass(0x718693);
    skin(g,edge,8,1,[&](float u,float w){return screen(u,1)-.004f*w*nose;});
    skin(g,edge,14,1,[&](float v,float w){return screen(1,v)-.004f*w*nose;},true);
    const V3 a=screen(.66f,.207f),b=screen(.63f,.451f);
    g.beam({.645f,.12f,1.058f},a,.026f,.025f,trim);
    g.beam(a,b,.022f,.023f,basalt);
    for (V3 p:{a,b}) {
        const V3 axis{.82f,.24f,.52f};
        g.tube(p-.01f*axis,p+.005f*axis,.014f,trim,10);
        g.tube(p+.005f*axis,p+.008f*axis,.007f,pewter,6);
    }
    // A dogleg stem leaves the lever reservoir and the TFT clear.
    const V3 foot{.403f,.254f,1.169f},elbow{.382f,.255f,1.247f},joint{.332f,.355f,1.303f};
    g.cone(foot-.015f*Up,foot+.034f*Up,.015f,.009f,trim,8);
    g.tube(foot,elbow,.008f,basalt,8);
    g.tube(elbow,joint,.008f,basalt,8);
    g.cone(lerp(elbow,joint,.7f),joint,.011f,.021f,trim,8);
    const auto mirror=[](float u,float v) {
        const float t=2*u-1;
        const float h=.042f*std::sqrt(1-.99f*t*t)*(.95f+.24f*t);
        return V3{.335f+.031f*t,.399f+.078f*t,1.324f+.025f*t+(2*v-1)*h};
    };
    skin(g,glass(0x829ba7),14,4,mirror,true);
    skin(g,trim,14,4,[&](float u,float v){
        return mirror(u,v)+nose*(.008f+.47f*u*(1-u)*v*(1-v));
    });
    for (float side:{0.f,1.f}) {
        skin(g,trim,14,1,[&](float u,float v){
            return mirror(u,side)+.008f*v*nose;
        },side==1);
        skin(g,trim,4,1,[&](float v,float w){
            return mirror(side,v)+.008f*w*nose;
        },side==0);
        skin(g,trim,14,1,[&](float u,float w){
            return mirror(u,side)+Up*((side-.5f)*.006f*w);
        },side==1);
    }
}

void pannier(Geo g) {
    // Parallel rings wrap the canted clamshell. The narrow lower shoulder
    // clears the climbing silencer. The tongue and seal sit between the halves.
    const auto shell=[](float t,float y,float size) {
        const V2 d=dir(Tau*t);
        const float x=d.x*(1+.445f*d.y*d.y);
        const float z=d.y*(1+.435f*d.x*d.x);
        return V3{-.766f+size*(.264f*x-.02f*z),
                  y-.022f*z*z-.014f*x*x,
                  .766f+size*(.183f*z-.062f*x)};
    };
    const auto belt=[&](Mat m,V2 a,V2 b){
        skin(g,m,24,1,[&](float u,float v){
            const V2 r=lerp(a,b,v);
            return shell(u,r.x,r.y);
        },true);
    };
    constexpr Mat lid{0x2b3038,.32f,.29f};
    belt(trim,{.219f,.83f},{.244f,.945f});
    belt(trim,{.244f,.945f},{.323f,1});
    belt(basalt,{.323f,1},{.332f,.996f});
    belt(shadow,{.332f,.996f},{.337f,.977f});
    belt(shadow,{.337f,.977f},{.346f,.977f});
    belt(lid,{.346f,.977f},{.35f,1});
    belt(lid,{.35f,1},{.434f,.938f});
    belt(lid,{.434f,.938f},{.465f,.792f});
    belt(basalt,{.465f,.792f},{.48f,.62f});
    for (int i=0;i<24;++i) {
        const float a=i/24.f,b=(i+1)/24.f;
        g.tri({-.766f,.205f,.766f},shell(a,.219f,.83f),shell(b,.219f,.83f),trim);
        g.tri({-.766f,.48f,.766f},shell(b,.48f,.62f),shell(a,.48f,.62f),lid);
    }
    const auto inset=rails({{{-.939f,.431f,.906f},{-.843f,.471f,.922f},{-.644f,.453f,.874f},{-.568f,.422f,.819f}}},
                            {{{-.895f,.46f,.867f},{-.875f,.493f,.782f},{-.673f,.49f,.835f},{-.575f,.442f,.783f}}},.004f);
    panel(g,ink,inset,.036f);
    flash(g,pewter,inset,{.033f,.06f},{.87f,.11f},{.103f,.144f},{.948f,.216f});
    // Bent handle, keyed release, catch and the two inboard mounting lugs.
    g.beam({-.705f,.282f,.966f},{-.853f,.282f,1.000f},.033f,.017f,trim);
    for (float x:{-.705f,-.853f}) {
        const float z=.966f-.23f*(x+.705f);
        g.beam({x,.282f,z-.05f},{x,.282f,z},.03f,.016f,basalt);
        g.tube({x,.123f,.85f},{x,.222f,.85f},.022f,basalt,8);
    }
    g.cone({-.901f,.295f,.908f},{-.901f,.295f,.984f},.025f,.015f,trim,10);
    g.tube({-.901f,.295f,.983f},{-.901f,.295f,.986f},.011f,silver,10);
    g.beam({-.906f,.295f,.987f},{-.896f,.295f,.987f},.003f,.002f,shadow);
    const auto reflector=[&](float u,float v){
        const float t=.45f+.037f*v;
        return shell(t,.364f+.065f*u,1.003f-.052f*u)-.003f*nose;
    };
    skin(g,Mat{0xb51d18,.24f,.29f,.22f},6,2,reflector);
    g.beam({-.55f,.152f,.781f},{-.584f,.222f,.68f},.023f,.024f,basalt);
}

V3 stopLens(float u,float v) {
    const float t=2*u-1;
    return {-.992f+.01f*t*t,.146f+.048f*t,.842f+.006f*t+(2*v-1)*(.015f-.009f*t*t)};
}

void tailLights(Geo g) {
    // The brake lights are in the two indicator pods beside the plate.
    g.beam({-.827f,.049f,.88f},{-.968f,.038f,.845f},.037f,.034f,trim);
    g.beam({-.958f,.032f,.852f},{-1.016f,.075f,.74f},.018f,.026f,basalt);
    g.beam({-1.017f,0,.748f},{-1.017f,.099f,.748f},.023f,.056f,trim);
    g.tube({-.966f,.018f,.843f},{-.968f,.141f,.843f},.011f,trim,8);
    g.ellipsoid({-.97f,.146f,.842f},{.021f,.055f,.021f},trim,12,6);
    skin(g,Mat{0x650b12,.18f,.34f},10,2,stopLens,true);
    g.beam({-1.019f,0,.811f},{-1.019f,.048f,.811f},.037f,.019f,trim);
    g.quad({-1.035f,0,.802f},{-1.035f,.039f,.802f},{-1.021f,.039f,.802f},{-1.021f,0,.802f},
           lit(0xfff3da,1.4f));
}

void bridge(Geo g) {
    // A pierced pivot casting ties the bridge spars to the tubular seat frame.
    panel(g,basalt,rails({{{-.272f,.151f,.711f},{-.128f,.174f,.717f},{.17f,.175f,.697f},{.473f,.096f,.928f}}},
                         {{{-.215f,.163f,.64f},{-.054f,.181f,.639f},{.162f,.179f,.53f},{.5f,.105f,.838f}}},.014f),.05f,12);
    panel(g,basalt,rails({{{-.279f,.145f,.692f},{-.25f,.156f,.716f},{-.226f,.175f,.695f},{-.207f,.183f,.675f}}},
                         {{{-.145f,.17f,.365f},{-.112f,.183f,.345f},{-.088f,.182f,.357f},{-.063f,.167f,.388f}}},.006f),.043f,4);
    panel(g,basalt,rails({{{-.097f,.179f,.676f},{-.063f,.185f,.673f},{-.032f,.181f,.655f},{-.012f,.161f,.62f}}},
                         {{{-.137f,.183f,.441f},{-.12f,.182f,.38f},{-.076f,.175f,.32f},{-.058f,.163f,.316f}}},.008f),.04f,5);
    const V3 pivot{-.10f,.184f,.41f};
    g.tube(pivot-.06f*out,pivot+.004f*out,.043f,basalt,14);
    screw(g,pivot+.004f*out,.024f);
    screw(g,{-.192f,.181f,.536f},.013f);
    screw(g,{-.061f,.192f,.558f},.012f);
    g.beam({-.185f,.118f,.53f},{-.756f,.108f,.883f},.042f,.038f,basalt);
    g.beam({-.17f,.132f,.709f},{-.781f,.129f,.914f},.032f,.04f,cast);
    g.beam({-.344f,.117f,.636f},{-.489f,.119f,.808f},.031f,.03f,basalt);
    g.tube({.401f,.114f,.838f},{.535f,.047f,.969f},.046f,basalt,9);
}

void cooling(Geo g) {
    const auto core=[](float u,float v) {
        return V3{.392f+.139f*v-.034f*u*u,(.149f+.06f*v)*u,.281f+.418f*v};
    };
    skin(g,shadow,8,3,core);
    skin(g,basalt,8,3,[&](float u,float v){return core(u,v)-.036f*nose;},true);
    for (float edge:{0.f,1.f}) {
        skin(g,cast,8,1,[&](float u,float v){return core(u,edge)-v*.036f*nose;},edge==0);
        g.beam(core(0,edge),core(1,edge),.023f,.018f,basalt);
    }
    skin(g,basalt,3,1,[&](float u,float v){return core(1,u)-v*.036f*nose;},true);
    for (int i=1;i<21;++i) {
        skin(g,i==7?cast:basalt,5,1,[&](float u,float v){
            return core(u,.05f*i+v*(i==7?.031f:.009f))+.002f*nose;
        });
    }
    for (int i=1;i<7;++i) {
        const float u=i/7.f;
        g.beam(core(u,0)+.006f*nose,core(u,1)+.006f*nose,.005f,.008f,trim);
    }
    // Three folded returns form the open triangular duct behind the cooler.
    panel(g,trim,rails({{{.292f,.211f,.624f},{.341f,.25f,.704f},{.486f,.238f,.719f},{.552f,.208f,.699f}}},
                       {{{.328f,.208f,.544f},{.367f,.239f,.574f},{.402f,.243f,.594f},{.504f,.218f,.592f}}},.013f),.079f);
    panel(g,trim,rails({{{.42f,.246f,.617f},{.469f,.242f,.683f},{.512f,.224f,.71f},{.552f,.208f,.699f}}},
                       {{{.34f,.194f,.234f},{.362f,.181f,.22f},{.398f,.169f,.241f},{.42f,.163f,.286f}}},.014f),.056f,5);
    panel(g,trim,rails({{{.297f,.216f,.637f},{.317f,.24f,.641f},{.337f,.244f,.595f},{.355f,.243f,.566f}}},
                       {{{.31f,.199f,.259f},{.33f,.196f,.247f},{.358f,.194f,.296f},{.379f,.197f,.336f}}},.006f),.059f,5);
    // Oil pan protector with a long through slot under the engine covers.
    panel(g,trim,rails({{{-.074f,.176f,.262f},{.058f,.196f,.249f},{.242f,.231f,.31f},{.318f,.205f,.313f}}},
                       {{{-.057f,.137f,.205f},{.041f,.168f,.168f},{.285f,.186f,.159f},{.393f,.17f,.222f}}},.017f),.066f);
    panel(g,trim,rails({{{-.068f,.179f,.335f},{.157f,.216f,.329f},{.287f,.225f,.467f},{.333f,.204f,.301f}}},
                       {{{-.074f,.173f,.239f},{.103f,.196f,.312f},{.272f,.213f,.295f},{.364f,.191f,.228f}}},.012f),.058f);
    screw(g,{.246f,.221f,.346f},.009f);
    screw(g,{.296f,.197f,.21f},.008f);
}

void motor(Geo g) {
    hull(g,cast,{{-.114f,.519f},{-.05f,.583f},{.178f,.52f},{.254f,.407f}},
         {{-.114f,.364f},{.031f,.234f},{.195f,.236f},{.254f,.33f}},
         {{-.114f,.103f},{.052f,.149f},{.197f,.136f},{.254f,.08f}},11);
    // Inclined transverse four with a separate barrel, head gasket and cam cover.
    Geo bank=g.local({.097f,0,.425f},0,1.046f);
    hull(bank,cast,{{0,.111f},{.169f,.098f},{.225f,.111f}},{{0,-.114f},{.225f,-.102f}},
         {{0,.143f},{.08f,.164f},{.225f,.169f}},6,.444f);
    for (float x:{.136f,.152f,.214f,.233f}) {
        hull(bank,x==.152f?pewter:basalt,{{x,.112f},{x+.01f,.112f}},
             {{x,-.108f},{x+.01f,-.108f}},{{x,.173f},{x+.01f,.173f}},1,.44f);
    }
    for (float x:{-.054f,.037f,.153f}) {
        g.tube({x,.122f,.37f},{x,.145f,.366f},.039f,basalt,10);
        screw(g,{x,.146f,.366f},.012f);
    }
    g.tube({.207f,.158f,.476f},{.292f,.173f,.56f},.019f,trim,9);
    g.tube({.292f,.173f,.56f},{.39f,.161f,.56f},.02f,trim,9);
    g.tube({.297f,.173f,.56f},{.312f,.171f,.56f},.022f,silver,9);

    // The two pairs of primaries curl inward to their respective collectors.
    for (float y:{.044f,.132f}) {
        const auto path=[&](float u) {
            if (u<.5f) return bezier({.256f,y,.569f},{.388f,y,.516f},{.347f,y,.369f},
                                      {.29f,.74f*y,.266f},2*u);
            return bezier({.29f,.74f*y,.266f},{.233f,.48f*y,.163f},{.18f,.051f,.193f},
                          {.098f,.05f,.19f},2*u-1);
        };
        const auto tube=[&](float u,float v) {
            const V3 tangent=unit(path(sat(u+.001f))-path(sat(u-.001f)));
            const V3 n=unit(cross(out,tangent));
            const V2 d=dir(Tau*v);
            return path(u)+.021f*(n*d.x+cross(tangent,n)*d.y);
        };
        skin(g,steel(0x927060,.34f),5,8,[&](float u,float v){return tube(.33f*u,v);},true);
        skin(g,steel(0xb09a80,.31f),9,8,[&](float u,float v){return tube(.33f+.67f*u,v);},true);
        g.tube(path(0),path(.045f),.027f,pewter,9);
    }
    g.cone({.138f,.054f,.193f},{-.079f,.048f,.176f},.037f,.053f,pewter,10);
    hull(g,pewter,{{-.347f,.188f},{-.281f,.214f},{-.072f,.21f},{.019f,.197f}},
         {{-.347f,.136f},{-.313f,.12f},{-.112f,.119f},{.019f,.143f}},
         {{-.347f,.089f},{-.301f,.137f},{-.097f,.132f},{.019f,.093f}},9,.43f);
    g.tube({-.315f,.132f,.148f},{-.127f,.132f,.146f},.006f,cast,6);
}

void engineCovers(Geo g) {
    // Right clutch bell and the smaller, lower generator on the chain side.
    for (float side:{1.f,-1.f}) {
        const V3 axis=side*out;
        const V3 p=side>0?V3{.021f,.184f,.471f}:V3{.141f,-.179f,.391f};
        const float r=side>0?.103f:.081f;
        g.cone(p-.08f*axis,p,.99f*r,1.04f*r,cast,16);
        g.cone(p,p+.015f*axis,r,.85f*r,basalt,16);
        g.cone(p+.015f*axis,p+.023f*axis,.85f*r,.75f*r,trim,16);
        g.tube(p+.022f*axis,p+.027f*axis,.29f*r,basalt,12);
        for (int i=0;i<8;++i) {
            const V2 d=dir(Tau*i/8+.17f);
            const V3 radius=V3{d.x,0,d.y}*r;
            const V3 lug=p+radius;
            g.tube(lug-.012f*axis,lug+.008f*axis,.011f,basalt,8);
            g.tube(lug+.008f*axis,lug+.012f*axis,.007f,silver,6);
            if (i%2==0)
                g.beam(p+.022f*axis+.23f*radius,p+.021f*axis+.784f*radius,.009f,.008f,basalt);
        }
    }
}

void muffler(Geo g,const Spec& s) {
    const Mat titanium=steel(0xb3aca4,.32f);
    const Frame outlet=pose(s.tailpipe,0,-.42f);
    Geo can=g.local(outlet);
    // A rolled outlet surrounds the soot-lined throat inside a spun end cap.
    const auto band=[&](Mat m,float x0,float x1,float r0,float r1) {
        skin(can,m,1,16,[&](float u,float v) {
            const V2 d=dir(Tau*v)*lerp(r0,r1,u);
            return V3{lerp(x0,x1,u),d.x,d.y};
        },true);
    };
    band(shadow,.073f,0,s.outlet,s.outlet);
    band(silver,0,0,s.outlet,.038f);
    band(basalt,0,.012f,.038f,.046f);
    band(cast,.012f,.052f,.046f,.068f);
    band(silver,.052f,.058f,.068f,.069f);
    band(titanium,.058f,.321f,.069f,.059f);
    band(silver,.321f,.329f,.059f,.059f);
    band(cast,.329f,.368f,.059f,.032f);
    band(pewter,.368f,.416f,.032f,.032f);
    can.tube({.072f,0,0},{.075f,0,0},s.outlet,shadow,12);
    can.beam({.21f,0,.055f},{.287f,-.015f,.131f},.018f,.024f,cast);
    can.beam({.287f,-.015f,.131f},{.301f,0,.05f},.018f,.024f,cast);
    const V3 mount=outlet.point({.287f,-.015f,.131f});
    g.beam({-.405f,.135f,.673f},mount,.031f,.029f,basalt);
    screw(g,mount+.012f*out,.011f);
    const auto pipe=[](float u) {
        return bezier({-.463f,.242f,.325f},{-.337f,.242f,.268f},
                      {-.173f,.163f,.248f},{-.24f,.079f,.176f},u);
    };
    skin(g,titanium,10,10,[&](float u,float v){
        const V3 t=unit(pipe(sat(u+.002f))-pipe(sat(u-.002f)));
        const V3 n=unit(cross(Up,t));
        const V2 d=dir(Tau*v);
        return pipe(u)+.031f*(n*d.x+cross(t,n)*d.y);
    },true);
    panel(g,trim,rails({{{-.456f,.268f,.354f},{-.396f,.292f,.336f},{-.287f,.265f,.332f},{-.237f,.218f,.28f}}},
                       {{{-.437f,.269f,.309f},{-.37f,.276f,.274f},{-.288f,.245f,.178f},{-.227f,.198f,.249f}}},.009f),.019f);
    screw(g,{-.389f,.281f,.301f},.007f);
    screw(g,{-.278f,.247f,.26f},.007f);
}

} // namespace

void s1000XR(Geo g,const Spec& s) {
    Mesh half;
    Geo right{half};
    const Mat blue=lacquer(s.color);
    coachwork(right,s,blue);
    front(right,blue);
    windshield(right);
    bridge(right);
    cooling(right);
    motor(right);
    pannier(right);
    tailLights(right);
    mirrorBody(g,half);
    const V3 cap{.087f,0,1.082f};
    g.tube(cap-.013f*Up,cap,.07f,trim,20);
    g.tube(cap,cap+.004f*Up,.061f,silver,20);
    g.tube(cap+.004f*Up,cap+.007f*Up,.042f,basalt,16);
    g.beam(cap+.007f*Up-.018f*nose,cap+.007f*Up+.015f*nose,.022f,.005f,pewter);
    for (int i=0;i<6;++i) {
        const V3 p=cap+V3{.051f*dir(i*Tau/6),.004f};
        g.tube(p,p+.001f*Up,.003f,shadow,6);
    }
    engineCovers(g);
    muffler(g,s);
}

void s1000XRLamps(Geo g,Mat brake,bool) {
    for (float side:{-1.f,1.f}) {
        skin(g,brake,10,2,[&](float u,float v){
            V3 p=stopLens(.06f+.88f*u,.117f+.766f*v);
            p.y*=side;
            return p-.002f*nose;
        },side>0);
    }
}

} // namespace night

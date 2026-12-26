#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat midnight{0x122335,.24f,.51f,0,Surface::Paint};
constexpr Mat basalt{0x202c36,.42f,.26f};
constexpr Mat shadow{0x091117,.55f,.09f};
constexpr Mat titanium=steel(0x89989b,.31f);
constexpr Mat nickel=steel(0xd4d8cc,.22f);
constexpr Mat bushing=steel(0x414f57,.37f);
constexpr Mat ceramic{0x159d91,.21f,.48f,0,Surface::Paint};
constexpr Mat prism=lit(0x2be88b,1.25f);
constexpr V3 lateral{0,1,0};
constexpr V3 front{1,0,0};
constexpr V3 pivot{-.222f,0,.405f};
constexpr V3 shockEye{-.379f,0,.463f};
constexpr V3 shockHead{-.245f,0,.658f};

// Each station gives X, center Y and Z, half width, half depth and tip rise.
// The spline controls the whole section, keeping the folded edges continuous.
auto shellRing(std::initializer_list<std::array<float,6>> stations,int i,int steps) {
    constexpr V2 rim[]={{0,1},{.52f,.953f},{.79f,.816f},{.94f,.585f},
        {1,.32f},{.968f,.12f},{.73f,-.775f},{.57f,-.97f},
        {0,-1},{-.57f,-.97f},{-.73f,-.775f},{-.968f,.12f},
        {-1,.32f},{-.94f,.585f},{-.79f,.816f},{-.52f,.953f}};
    constexpr int count=std::size(rim);
    const int last=int(stations.size())-1;
    int k=i/steps;
    float t=float(i%steps)/steps,q=1-t;
    const float weights[]={q*q*q,4-6*t*t+3*t*t*t,4-6*q*q+3*q*q*q,t*t*t};
    std::array<float,6> s{};
    for (int j=0;j<4;++j) {
        const auto& key=stations.begin()[std::clamp(k+j-2,0,last)];
        for (int n=0;n<6;++n) s[n]+=key[n]*(weights[j]/6);
    }
    std::array<V3,count> p;
    for (int j=0;j<count;++j)
        p[j]={s[0],s[1]+s[3]*rim[j].x,s[2]+s[4]*rim[j].y+s[5]*rim[j].x};
    return p;
}

void shell(Geo g,Mat finish,std::initializer_list<std::array<float,6>> stations,int steps=3,bool edged=false) {
    auto ring=[&](int i){return shellRing(stations,i,steps);};
    constexpr int count=std::tuple_size_v<decltype(ring(0))>;
    const int end=steps*(int(stations.size())+1);
    auto current=ring(0),before=current;
    float u=0;
    for (int i=0;i<=end;++i) {
        const auto after=i==end?current:ring(i+1);
        if (i) u+=len(current[0]-before[0]);
        float v=0;
        for (int j=0;j<=count;++j) {
            const int a=j%count;
            const V3 p=current[a],left=p-current[(a+count-1)%count];
            const V3 along=unit(after[a]-p)+unit(p-before[a]);
            const V3 around=unit(left)+unit(current[(a+1)%count]-p);
            if (j) v+=len(left);
            auto id=g.vertex(p,cross(along,around),{u,v},finish);
            if (i && j) {
                g.face(id-count-2,id-1,id);
                g.face(id-count-2,id,id-count-1);
            }
        }
        before=current;
        current=after;
    }
    // Carry the light guide on the same spline as the outer fold.
    // A graphite reveal tapers with the thickness of the parent foil.
    if (edged) {
        auto lip=[](const auto& r) {
            const auto edge=r[4]+lateral*.0006f,base=r[5],toe=lerp(base,r[6],.22f)+lateral*.0006f;
            return std::array{edge,lerp(edge,base,.4f)+lateral*.0016f,
                base+lateral*.0018f,toe};
        };
        auto a=lip(ring(0));
        for (int i=1;i<=end;++i) {
            const auto b=lip(ring(i));
            for (int k=0;k<3;++k)
                g.quad(a[k],b[k],b[k+1],a[k+1],k==1?prism:midnight);
            a=b;
        }
    }
    for (int i : {0,end}) {
        const auto cap=ring(i);
        const V3 n=i ? front : -front;
        auto add=[&](V3 p){return g.vertex(p,n,{p.y,p.z},finish);};
        const auto center=add((cap[0]+cap[count/2])*.5f);
        for (V3 p : cap) add(p);
        for (int j=0;j<count;++j) {
            auto a=center+1+j,b=center+1+(j+1)%count;
            if (i) std::swap(a,b);
            g.face(center,a,b);
        }
    }
}

void spine(Geo g,Mat paint) {
    shell(g,basalt,{
        {-.592f,0,.775f,.065f,.021f},{-.498f,0,.738f,.142f,.049f},
        {-.340f,0,.676f,.151f,.067f},{-.214f,0,.660f,.133f,.062f},
        {-.061f,0,.699f,.108f,.066f},{.101f,0,.753f,.096f,.042f}},2);
    shell(g,{0x272e33,.75f,.025f},{
        {-.528f,0,.792f,.075f,.018f},{-.484f,0,.792f,.135f,.053f},
        {-.417f,0,.775f,.148f,.042f},{-.311f,0,.738f,.145f,.028f},
        {-.233f,0,.730f,.125f,.030f},{-.118f,0,.728f,.103f,.032f},
        {-.011f,0,.780f,.083f,.032f},{.037f,0,.797f,.056f,.012f}});
    shell(g,midnight,{
        {-.037f,0,.747f,.077f,.038f},{.082f,0,.790f,.146f,.093f},
        {.223f,0,.816f,.172f,.115f},{.366f,0,.836f,.145f,.093f},
        {.516f,0,.844f,.104f,.057f},{.591f,0,.847f,.067f,.043f}});
    shell(g,paint,{
        {-.024f,0,.778f,.065f,.023f},{.022f,0,.830f,.082f,.042f},
        {.115f,0,.883f,.113f,.055f},{.208f,0,.916f,.135f,.042f},
        {.304f,0,.914f,.126f,.034f},{.386f,0,.896f,.083f,.027f},
        {.46f,0,.882f,.037f,.013f}});
    // Flush charge door and recessed quarter-turn latch.
    Geo door=g.local({.233f,0,.951f},0,.027f);
    door.cone({0,0,-.014f},Up*.004f,.054f,.050f,shadow,32);
    door.cone(Up*.003f,Up*.006f,.047f,.045f,titanium,32,false);
    door.tube(Up*.005f,Up*.0064f,.045f,midnight,32);
    door.tube(Up*.006f,Up*.007f,.024f,bushing,20);
    door.beam({-.012f,0,.007f},{.012f,0,.007f},.006f,.003f,nickel);
    shell(g,bushing,{
        {-.284f,0,.389f,.081f,.056f},{-.239f,0,.485f,.116f,.167f},
        {-.170f,0,.51f,.114f,.173f},{-.033f,0,.493f,.129f,.117f},
        {.217f,0,.502f,.109f,.114f}},2);
    shell(g,basalt,{
        {-.280f,0,.309f,.069f,.029f},{-.238f,0,.307f,.116f,.075f},
        {-.075f,0,.315f,.143f,.113f},{.197f,0,.353f,.144f,.161f},
        {.323f,0,.390f,.158f,.207f},{.436f,0,.463f,.115f,.179f},
        {.452f,0,.509f,.094f,.095f}},2);
    shell(g,midnight,{
        {-.241f,0,.254f,.063f,.015f},{-.093f,0,.214f,.118f,.043f},
        {.125f,0,.196f,.146f,.044f},{.312f,0,.214f,.154f,.052f},
        {.436f,0,.311f,.095f,.058f},{.469f,0,.39f,.060f,.024f}},2);
    g.tube(pivot-lateral*.14f,pivot+lateral*.14f,.061f,basalt,24);
    g.tube(shockHead-lateral*.11f,shockHead+lateral*.11f,.033f,bushing,16);
}

void cell(Geo g) {
    // The finned reduction housing is visible through the side duct.
    const V3 center{.241f,0,.456f};
    auto at=[&](float y) {return center+lateral*y;};
    g.cone(at(.075f),at(.151f),.177f,.165f,bushing,40);
    g.cone(at(.150f),at(.159f),.161f,.153f,titanium,40,false);
    g.tube(at(.154f),at(.160f),.151f,midnight,40);
    g.torus(at(.160f),lateral,.138f,.005f,nickel,40,6);
    g.cone(at(.159f),at(.171f),.129f,.117f,ceramic,40);
    g.tube(at(.169f),at(.172f),.112f,shadow,36);
    g.torus(at(.171f),lateral,.115f,.0026f,prism,40,5);
    for (int i=0;i<16;++i) {
        const V2 d=dir(Tau*i/16),e=dir(Tau*i/16+.23f);
        const V3 a{d.x,0,d.y},b{e.x,0,e.y};
        // A swept vane rises from the dark floor to a narrow machined edge.
        const V3 inner=at(.178f)+a*.071f,outer=at(.178f)+b*.110f;
        const V3 u{-d.y,0,d.x},v{-e.y,0,e.x};
        g.quad(inner-u*.009f-lateral*.007f,inner,outer,outer-v*.014f-lateral*.007f,bushing);
        g.quad(inner,inner+u*.005f,outer+v*.006f,outer,i%4?titanium:prism);
        g.quad(inner+u*.005f,inner+u*.005f-lateral*.007f,
               outer+v*.006f-lateral*.007f,outer+v*.006f,basalt);
        g.quad(outer,outer+v*.006f,outer+v*.006f-lateral*.007f,outer-v*.014f-lateral*.007f,bushing);
        if (i%2) continue;
        const V3 stud=a*.147f;
        g.tube(at(.158f)+stud,at(.163f)+stud,.0055f,nickel,8);
        g.tube(at(.162f)+stud,at(.164f)+stud,.003f,shadow,6);
    }
    g.cone(at(.171f),at(.183f),.082f,.066f,bushing,32,false);
    g.cone(at(.182f),at(.186f),.068f,.061f,nickel,32);
    g.tube(at(.185f),at(.187f),.058f,midnight,32);
    g.torus(at(.187f),lateral,.045f,.0025f,ceramic,32,5);
    g.cone(at(.186f),at(.191f),.031f,.029f,titanium,12);
    g.tube(at(.190f),at(.192f),.019f,shadow,6);
    for (int i=0;i<9;++i) {
        const V3 top{-.142f+.021f*i,.131f,.445f};
        g.beam(top,top+V3{.036f,.006f,-.171f},.009f,.017f,bushing);
    }
    g.tube({-.204f,.116f,.552f},{.119f,.120f,.523f},.017f,shadow,12);
    g.tube({-.188f,.130f,.512f},{.118f,.132f,.490f},.010f,ceramic,10);
    for (float x : {-.113f,-.048f,.017f})
        g.beam({x,.139f,.512f-.083f*(x+.188f)},{x,.133f,.552f-.09f*(x+.204f)},.009f,.011f,titanium);
}

void nacelle(Geo g,Mat paint) {
    // The lower chine rolls back under the battery, leaving the motor exposed.
    shell(g,paint,{
        {-.236f,.104f,.304f,.017f,.009f,.004f},
        {-.157f,.125f,.257f,.032f,.022f,.017f},
        { .035f,.141f,.192f,.049f,.029f,.025f},
        { .278f,.163f,.195f,.066f,.034f,.039f},
        { .399f,.177f,.250f,.062f,.062f,.049f},
        { .451f,.186f,.355f,.039f,.071f,.051f},
        { .463f,.184f,.444f,.019f,.032f,.030f},
        { .475f,.177f,.468f,.009f,.011f,.010f}},3,true);
    shell(g,ceramic,{
        {-.141f,.128f,.221f,.009f,.005f},{.018f,.164f,.176f,.013f,.007f},
        {.264f,.186f,.168f,.019f,.008f},{.385f,.207f,.242f,.012f,.012f},
        {.432f,.201f,.313f,.006f,.009f}},2);
    shell(g,midnight,{
        {-.239f,.106f,.391f,.024f,.044f},{-.195f,.109f,.460f,.035f,.064f},
        {-.122f,.095f,.615f,.034f,.068f},{-.043f,.086f,.708f,.038f,.054f},
        {.118f,.100f,.741f,.044f,.041f},{.297f,.129f,.692f,.047f,.052f},
        {.406f,.136f,.554f,.040f,.085f},{.432f,.144f,.432f,.022f,.051f}});
    // A second foil bridges the high pressure side of the duct. Its inner
    // edge is high at the inlet and drops through the turn at the knee.
    shell(g,paint,{
        {-.071f,.079f,.699f,.016f,.009f,-.003f},
        { .056f,.112f,.733f,.030f,.027f,-.018f},
        { .168f,.145f,.735f,.049f,.039f,-.045f},
        { .283f,.185f,.712f,.065f,.055f,-.064f},
        { .382f,.211f,.669f,.077f,.066f,-.088f},
        { .438f,.222f,.591f,.070f,.077f,-.100f},
        { .477f,.227f,.511f,.047f,.074f,-.068f},
        { .491f,.224f,.448f,.027f,.037f,-.032f},
        { .498f,.219f,.412f,.009f,.009f,-.006f}});
    shell(g,midnight,{
        {.111f,.140f,.694f,.017f,.014f,-.008f},
        {.235f,.203f,.624f,.027f,.027f,-.021f},
        {.372f,.258f,.548f,.035f,.037f,-.046f},
        {.430f,.256f,.451f,.028f,.051f,-.038f},
        {.463f,.235f,.369f,.017f,.028f,-.017f},
        {.471f,.223f,.359f,.010f,.009f}},2);
    shell(g,prism,{
        {.150f,.163f,.672f,.005f,.004f},{.257f,.236f,.623f,.007f,.006f},
        {.376f,.285f,.538f,.007f,.007f},{.426f,.277f,.458f,.006f,.007f},
        {.455f,.253f,.396f,.005f,.005f}},3);
    shell(g,paint,{
        {.043f,.089f,.813f,.008f,.008f,-.005f},
        {.087f,.116f,.826f,.026f,.017f,-.014f},
        {.179f,.164f,.843f,.042f,.032f,-.036f},
        {.296f,.200f,.835f,.055f,.035f,-.041f},
        {.402f,.212f,.799f,.069f,.039f,-.048f},
        {.498f,.241f,.768f,.049f,.036f,-.034f},
        {.622f,.273f,.779f,.028f,.022f,-.012f},
        {.748f,.277f,.806f,.025f,.020f,.016f},
        {.802f,.241f,.824f,.027f,.019f,.016f},
        {.863f,.160f,.840f,.029f,.015f,.012f},
        {.901f,.132f,.844f,.013f,.009f,.007f}},3,true);
    // A swept inner splitter leaves daylight between the outer blade and cowl.
    shell(g,midnight,{
        {.350f,.164f,.799f,.012f,.007f,-.004f},
        {.441f,.195f,.772f,.042f,.018f,-.016f},
        {.546f,.212f,.746f,.048f,.015f,-.014f},
        {.656f,.215f,.751f,.034f,.010f,-.005f},
        {.773f,.173f,.800f,.032f,.012f,.011f},
        {.850f,.137f,.814f,.009f,.007f,.003f}},2);
    for (int j=0;j<4;++j) {
        float t=j/3.f;
        V3 a{.285f+.061f*t,.192f+.038f*t,.716f-.045f*t};
        V3 b{.430f+.041f*t,.199f+.036f*t,.786f-.026f*t};
        g.beam(a,b,.010f,.018f,basalt);
        g.tube(a+lateral*.005f,b+lateral*.005f,.002f,titanium,6,false);
    }
}

void nose(Geo g,Mat paint) {
    shell(g,midnight,{
        {.534f,0,.892f,.078f,.056f},{.655f,0,.914f,.124f,.070f},
        {.784f,0,.879f,.148f,.076f},{.900f,0,.806f,.163f,.069f},
        {.946f,0,.796f,.152f,.056f},{.959f,0,.795f,.141f,.045f}});
    shell(g,paint,{
        {.664f,0,.978f,.064f,.033f},{.727f,0,.973f,.104f,.046f},
        {.815f,0,.942f,.121f,.036f},{.902f,0,.869f,.097f,.027f},
        {.947f,0,.842f,.057f,.019f},{.970f,0,.826f,.025f,.008f}});
    // Recess the rider display under the windscreen at the cockpit mount.
    Geo pod=g.local({.674f,0,1.050f},0,-.394f);
    shell(pod,midnight,{
        {-.004f,0,-.010f,.093f,.039f},{.008f,0,-.010f,.113f,.047f},
        {.039f,0,-.015f,.108f,.052f},{.087f,0,-.023f,.076f,.034f}},2);
    shell(pod,glass(0x112832),{
        {-.007f,0,-.010f,.086f,.032f},{-.003f,0,-.010f,.091f,.035f}},1);
    shell(g,{0x1b3844,.13f,.49f,0,Surface::Glass},{
        {.748f,0,1.063f,.083f,.014f},{.774f,0,1.041f,.105f,.030f},
        {.806f,0,.979f,.094f,.028f},{.847f,0,.935f,.055f,.011f}},3);
    shell(g,basalt,{
        {.821f,0,.783f,.068f,.021f},{.898f,0,.767f,.122f,.022f},
        {.950f,0,.751f,.134f,.011f},{.967f,0,.751f,.097f,.005f}},2);
}

void headlight(Geo g,Mat paint) {
    shell(g,paint,{
        {.700f,.160f,.846f,.018f,.012f,.009f},
        {.778f,.168f,.856f,.042f,.032f,.023f},
        {.863f,.154f,.860f,.060f,.041f,.016f},
        {.921f,.135f,.848f,.067f,.031f,.018f},
        {.965f,.109f,.831f,.064f,.010f,.012f},
        {.977f,.095f,.829f,.029f,.005f,.006f}});
    shell(g,shadow,{
        {.855f,.110f,.792f,.058f,.013f},{.920f,.101f,.792f,.091f,.051f,.019f},
        {.950f,.101f,.792f,.090f,.048f,.017f},{.963f,.097f,.792f,.083f,.041f,.014f}},2);
    const V3 eye{.975f,.091f,.793f};
    g.cone(eye-front*.020f,eye-front*.008f,.037f,.034f,bushing,24);
    g.torus(eye-front*.007f,front,.031f,.0025f,nickel,24,5);
    g.ellipsoid(eye-front*.008f,{.007f,.029f,.028f},glass(0x215865),20,6);
    g.ellipsoid(eye-front*.004f,{.005f,.024f,.022f},lit(0x8ed9dc,1.6f),18,5);
    g.ellipsoid(eye-front*.001f,{.004f,.019f,.014f},lit(0xf4fffd,6.f),16,5);
    for (int k=0;k<3;++k) {
        const V3 p{.965f,.137f+.013f*k,.795f+.006f*k};
        const V3 slant{0,.004f,.015f-.002f*k};
        g.beam(p-slant,p+slant,.011f,.010f,titanium);
        g.beam(p-.82f*slant+front*.005f,p+.82f*slant+front*.005f,.006f,.006f,lit(0xd6faf1,3.f));
    }
    // The light guide wraps up around the fins and tucks into the painted foil.
    const auto guide=[](float t,float v) {
        const V3 p=bezier({.967f,.023f,.780f},{.974f,.050f,.733f},
                          {.971f,.154f,.745f},{.962f,.180f,.812f},t);
        return p+Up*(v*(.004f+.003f*std::sin(Pi*t)));
    };
    skin(g,ceramic,16,1,[&](float t,float v){return guide(t,2*v-1)-front*.004f;});
    skin(g,lit(0x9dfaea,2.5f),16,1,[&](float t,float v){return guide(t,v-.5f);});
}

void tail(Geo g,Mat paint) {
    shell(g,midnight,{
        {-1.057f,0,.846f,.134f,.038f},{-1.041f,0,.848f,.160f,.050f},
        {-.992f,0,.846f,.165f,.049f},{-.953f,0,.839f,.128f,.031f},
        {-.934f,0,.830f,.079f,.016f}});
    shell(g,paint,{
        {-1.065f,0,.880f,.105f,.007f},{-1.045f,0,.885f,.151f,.014f},
        {-.997f,0,.886f,.137f,.017f},{-.952f,0,.875f,.104f,.011f},
        {-.926f,0,.866f,.057f,.005f}},2);
    shell(g,basalt,{
        {-.757f,0,.812f,.024f,.010f},{-.707f,0,.810f,.052f,.021f},
        {-.631f,0,.802f,.092f,.030f},{-.558f,0,.789f,.125f,.043f},
        {-.476f,0,.765f,.122f,.033f}});
    shell(g,paint,{
        {-.714f,0,.831f,.025f,.006f},{-.633f,0,.837f,.066f,.017f},
        {-.552f,0,.835f,.091f,.019f},{-.505f,0,.812f,.083f,.015f}},2);
    // The service spine lifts out between the two return ducts.
    shell(g,midnight,{
        {-.711f,0,.835f,.014f,.005f},{-.648f,0,.848f,.030f,.009f},
        {-.560f,0,.847f,.049f,.013f},{-.519f,0,.828f,.038f,.005f}},2);
    for (int i=0;i<4;++i) {
        float x=-.639f+i*.018f,w=.021f+i*.003f;
        float z=.8575f+i*.00055f;
        g.beam({x,-w,z},{x,w,z},.010f,.003f,shadow);
        g.beam({x+.004f,-w,z+.001f},{x+.004f,w,z+.001f},.002f,.003f,titanium);
    }
    g.beam({-1.062f,-.109f,.683f},{-1.062f,.109f,.683f},.016f,.026f,basalt);
    g.beam({-1.062f,-.099f,.711f},{-1.062f,.099f,.711f},.016f,.014f,bushing);
}

void tailFoil(Geo g,Mat paint) {
    // Air passes through the forked tail above the rear tire.
    shell(g,midnight,{
        {-1.024f,.117f,.826f,.031f,.018f,.012f},
        {-.922f,.136f,.807f,.039f,.026f,.017f},
        {-.779f,.147f,.798f,.030f,.030f,.010f},
        {-.558f,.111f,.755f,.051f,.035f,.006f},
        {-.378f,.111f,.683f,.042f,.035f,-.019f},
        {-.244f,.093f,.638f,.018f,.020f,-.014f}});
    const std::initializer_list<std::array<float,6>> foil{
        {-1.068f,.141f,.879f,.011f,.006f,.004f},
        {-1.036f,.151f,.881f,.033f,.017f,.013f},
        {-.975f,.169f,.874f,.045f,.027f,.022f},
        {-.844f,.179f,.844f,.047f,.031f,.029f},
        {-.684f,.153f,.825f,.066f,.036f,.019f},
        {-.566f,.129f,.810f,.066f,.041f,.003f},
        {-.475f,.135f,.772f,.047f,.043f,-.016f},
        {-.373f,.132f,.713f,.022f,.020f,-.017f},
        {-.320f,.127f,.695f,.007f,.006f,-.003f}};
    shell(g,paint,foil);
    shell(g,prism,{
        {-1.034f,.142f,.854f,.012f,.005f,.004f},
        {-.935f,.170f,.833f,.019f,.008f,.005f},
        {-.795f,.177f,.809f,.018f,.008f,.007f},
        {-.623f,.158f,.783f,.023f,.009f,.010f},
        {-.499f,.151f,.742f,.008f,.005f,.003f}},3);
    shell(g,bushing,{
        {-.971f,.111f,.834f,.012f,.009f},{-.831f,.127f,.819f,.010f,.012f},
        {-.642f,.088f,.795f,.016f,.018f},{-.543f,.069f,.790f,.011f,.012f}},2);
    // Follow the crown of the foil so the louver rims roll into the paint.
    auto port=[&](int i) {
        const auto r=shellRing(foil,9+i,3);
        const float t=(i-3)/3.f,width=.19f+.72f*(1-t*t);
        const V3 span=(r[1]-r[15])*.5f;
        return std::array{r[0]-span*(width+.14f)-Up*.005f,r[0]-span*width+Up*.006f,
            r[0]-span*width+Up*.002f,r[0]+span*width+Up*.002f,
            r[0]+span*width+Up*.006f,r[0]+span*(width+.14f)-Up*.005f};
    };
    constexpr Mat edges[]={midnight,bushing,shadow,bushing,midnight};
    auto previous=port(0);
    g.quad(previous[0],previous[1],previous[4],previous[5],midnight);
    for (int i=1;i<=6;++i) {
        const auto next=port(i);
        for (int k=0;k<5;++k)
            g.quad(previous[k],next[k],next[k+1],previous[k+1],edges[k]);
        if (i>1 && i<6) {
            const V3 a=lerp(previous[2],next[2],.10f),b=lerp(previous[3],next[3],.41f);
            const V3 c=lerp(previous[1],next[1],.22f),d=lerp(previous[4],next[4],.53f);
            g.quad(a,c,d,b,titanium);
            g.quad(c,lerp(previous[2],next[2],.61f),lerp(previous[3],next[3],.92f),d,bushing);
        }
        previous=next;
    }
    g.quad(previous[5],previous[4],previous[1],previous[0],midnight);
    for (int j=0;j<4;++j) {
        float t=j/3.f;
        V3 root{-.691f+.038f*t,.055f+.030f*t,.825f};
        V3 tip{-.807f+.031f*t,.133f+.013f*t,.827f+.011f*t};
        g.beam(root,tip,.011f,.009f,bushing);
        g.tube(root+Up*.004f,tip+Up*.004f,.002f,nickel,6,false);
    }
    // The bracket meets the back of the number plate at X = -1.071.
    g.beam({-1.010f,.108f,.819f},{-1.062f,.090f,.684f},.013f,.021f,basalt);
    g.beam({-1.043f,.073f,.816f},{-1.059f,.091f,.732f},.012f,.013f,titanium);
    g.tube({-1.052f,.089f,.686f},{-1.071f,.089f,.686f},.012f,bushing,12);
    g.beam({-1.067f,.024f,.710f},{-1.067f,.067f,.710f},.010f,.007f,lit(0xfff2db,1.3f));

    shell(g,{0x480d1d,.16f,.33f},{
        {-1.061f,.074f,.843f,.069f,.023f,.011f},
        {-1.056f,.080f,.844f,.079f,.028f,.012f},
        {-1.032f,.084f,.844f,.089f,.030f,.011f}},2);
    const V3 a{-1.064f,.013f,.851f},b{-1.064f,.116f,.866f},c{-1.061f,.148f,.865f};
    const V3 d{-1.062f,.122f,.840f},e{-1.064f,.081f,.830f};
    const V3 path[]={a,b,c,d,e};
    for (int i=1;i<5;++i) {
        V3 p=path[i-1],q=path[i];
        g.tube(p,q,.006f,{0xc31724,.17f,.18f},8,false);
        g.tube(p-.004f*front,q-.004f*front,.0033f,lit(0xff2017,3.3f),8);
    }
    for (int i=0;i<7;++i) {
        V3 p{-1.063f,.022f+.013f*i,.837f+.002f*i};
        g.beam(p-.0075f*Up,p+.0075f*Up,.010f,.005f,{0xa7101a,.22f,.22f});
    }
}

void brakeLens(Geo g,Mat brake,float side) {
    for (int i=0;i<7;++i) {
        V3 p{-1.067f,(.022f+.013f*i)*side,.837f+.002f*i};
        const V3 a=-.0054f*lateral-Up*(.00083f*side),b=.0052f*Up;
        g.quad(p-a-b,p+a-b,p+a+b,p-a+b,brake);
    }
}

// Each shoe follows a short arc of the perimeter race. The outer cheek
// bridges the caliper, leaving the rotating disc and the open bore clear.
void shoe(Geo g,float radius,float from,float to,float depth,V2 faces) {
    constexpr int steps=12;
    const float race=.62f*radius;
    auto edge=[&](float t) {
        const V2 d=dir(radians(lerp(from,to,t)));
        auto at=[&](float r,float y){return V3{d.x*(race+r),y,d.y*(race+r)};};
        return std::array{at(-.032f,depth-.021f),at(-.032f,depth-.004f),
            at(-.027f,depth),at(-.020f,depth),at(-.016f,depth),
            at(-.002f,depth),at(.003f,depth-.005f),at(.003f,depth-.021f)};
    };
    constexpr Mat finishes[]{basalt,nickel,midnight,ceramic,midnight,bushing,basalt,shadow};
    for (int j=0;j<8;++j) {
        skin(g,finishes[j],steps,1,[&](float u,float v) {
            const auto rim=edge(u);
            return lerp(rim[j],rim[(j+1)%8],v);
        });
    }
    for (float t : {0.f,1.f}) {
        auto end=edge(t);
        if (t==1) std::reverse(end.begin(),end.end());
        g.quad(end[0],end[1],end[6],end[7],basalt);
        g.quad(end[1],end[2],end[5],end[6],bushing);
    }
    for (float t : {.065f,.935f}) {
        const float face=t<.5f ? faces.x : faces.y;
        const V2 d=dir(radians(lerp(from,to,t)))*(race-.014f);
        const V3 p{d.x,depth,d.y};
        g.tube(p-lateral*(depth-face),p+lateral*.002f,.013f,bushing,10,false);
        g.cone(p+lateral*.002f,p+lateral*.005f,.011f,.008f,nickel,10);
        g.tube(p+lateral*.005f,p+lateral*.006f,.0045f,shadow,6);
    }
}

void guard(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    auto arch=[&](float u,float v,float extra) {
        const float a=lerp(-1.09f+.19f*v*v,.84f-.29f*v*v,u);
        const float b=v*lerp(1.19f,.84f,u);
        const float r=s.frontRadius-.060f+(.077f+extra)*std::cos(b);
        return V3{r*std::sin(a),(.077f+extra)*std::sin(b),r*std::cos(a)};
    };
    auto strip=[&](float u){return .16f+.20f*smooth(.10f,.97f,u);};
    skin(g,midnight,18,3,[&](float u,float t){return arch(u,t*strip(u),.005f);});
    skin(g,paint,18,6,[&](float u,float t){return arch(u,lerp(strip(u),1.f,t),.005f);});
    skin(g,basalt,18,9,[&](float u,float t){
        float v=t<1.f/3?strip(u)*3*t:lerp(strip(u),1.f,(3*t-1)*.5f);
        return arch(u,v,0);
    },true);
    skin(g,bushing,18,1,[&](float u,float t){return arch(u,1,.005f*(1-t));});
    for (float end : {0.f,1.f}) {
        skin(g,basalt,9,1,[&](float t,float h) {
            float v=t<1.f/3?strip(end)*3*t:lerp(strip(end),1.f,(3*t-1)*.5f);
            return arch(end,v,.005f*h);
        },end==0);
    }
    const V3 hanger{-.085f,.104f,.222f};
    g.beam(arch(.330f,1,.002f),hanger,.018f,.034f,bushing);
    g.beam(arch(.470f,1,.002f),hanger,.014f,.023f,bushing);
    // Local X climbs the fork. Sweep the ceramic vane forward of the slider.
    Geo blade=g.local({0,.111f,0},0,Pi*.5f+.357f);
    shell(blade,paint,{
        {.163f,0,-.006f,.011f,.025f},{.182f,0,-.014f,.023f,.043f},
        {.218f,0,-.020f,.025f,.048f},{.271f,0,-.037f,.020f,.026f},
        {.313f,0,-.047f,.011f,.014f},{.340f,0,-.052f,.004f,.004f}},2);
    shell(blade,midnight,{
        {.177f,.020f,-.008f,.005f,.017f},{.206f,.023f,-.016f,.008f,.024f},
        {.260f,.020f,-.035f,.007f,.014f},{.315f,.008f,-.047f,.005f,.005f}},2);
    blade.tube({.180f,-.030f,0},{.180f,.031f,0},.018f,bushing,16);
    blade.tube({.193f,.029f,-.008f},{.269f,.024f,-.036f},.0025f,prism,6);
    blade.cone({.180f,.030f,0},{.180f,.034f,0},.015f,.012f,nickel,12);
    blade.tube({.180f,.034f,0},{.180f,.035f,0},.007f,shadow,6);
}

void fork(Geo g,const Frame& wheel) {
    const float rise=.771f-wheel.origin.z;
    const V3 lower=wheel.point({-.373f*rise,0,rise});
    const Frame stem=pose({.525f,0,.975f},0,.344f);
    const V3 across=stem.vector({wheel.y.xy(),0});
    g.tube(lower-wheel.y*.119f,lower+wheel.y*.119f,.032f,basalt,12);
    g.tube(lower,stem.point({0,0,-.110f}),.042f,bushing,12);
    for (float side : {-1.f,1.f}) {
        const V3 root=wheel.origin+wheel.y*(.105f*side);
        const V3 seat=lower+wheel.y*(.105f*side);
        const V3 top=stem.origin+across*(.096f*side);
        const V3 axis=unit(seat-root);
        const V3 foot=root+axis*.180f;
        g.tube(foot,foot+axis*.046f,.025f,bushing,12);
        g.cone(foot+axis*.042f,foot+axis*.052f,.026f,.021f,nickel,12);
        g.tube(foot+axis*.050f,seat-axis*.131f,.018f,nickel,12,false);
        g.tube(seat-axis*.141f,seat-axis*.121f,.030f,shadow,12);
        g.tube(seat-axis*.124f,seat-axis*.116f,.031f,titanium,12,false);
        g.tube(seat-axis*.116f,seat,.027f,midnight,12,false);
        g.tube(seat-axis*.105f,seat-axis*.097f,.028f,ceramic,12,false);
        g.tube(seat-axis*.039f,seat+axis*.016f,.035f,bushing,12);
        g.tube(seat,top,.026f,titanium,12,false);
        g.tube(lerp(seat,top,.43f),top,.030f,midnight,12,false);
    }
}

void rearLink(Geo g,V3 pin) {
    shell(g,midnight,{
        {pin.x-.019f,.123f,pin.z,.016f,.016f},
        {pin.x,.124f,pin.z,.027f,.037f},
        {-.539f,.129f,.333f,.029f,.039f},
        {-.390f,.122f,.354f,.035f,.043f},
        {-.265f,.106f,.399f,.042f,.060f},
        {pivot.x,.102f,pivot.z,.031f,.044f}},2,true);
    shell(g,titanium,{
        {pin.x-.006f,.125f,pin.z,.013f,.011f},
        {-.566f,.127f,.394f,.017f,.016f},
        {-.471f,.134f,.471f,.021f,.020f},
        {-.386f,.120f,.476f,.027f,.031f},
        {-.322f,.109f,.430f,.029f,.041f},
        {-.254f,.109f,.409f,.018f,.018f}},2);
    g.tube(pin+lateral*.095f,pin+lateral*.153f,.024f,bushing,16);
    g.cone(pin+lateral*.153f,pin+lateral*.158f,.020f,.017f,nickel,12,false);
    g.tube(pin+lateral*.157f,pin+lateral*.160f,.011f,shadow,6);
    g.tube(pivot+lateral*.139f,pivot+lateral*.153f,.044f,titanium,16);
    g.tube(pivot+lateral*.152f,pivot+lateral*.156f,.033f,basalt,16);
    g.tube(pivot+lateral*.155f,pivot+lateral*.160f,.020f,nickel,8);
    g.tube(pivot+lateral*.159f,pivot+lateral*.161f,.012f,shadow,6);
    g.beam(shockEye+lateral*.114f,shockEye+lateral*.018f,.043f,.042f,bushing);
    g.beam(shockEye+lateral*.045f,{-.328f,.114f,.387f},.037f,.041f,basalt);
}

void shock(Geo g,V3 bottom) {
    const V3 axis=unit(shockHead-bottom);
    const V3 end=shockHead-axis*.134f;
    g.tube(bottom,end+axis*.013f,.012f,nickel,10,false);
    g.tube(end,shockHead,.026f,midnight,14);
    g.tube(end-axis*.002f,end+axis*.018f,.030f,titanium,14);
    for (int i=0;i<5;++i) {
        V3 p=end+axis*(.034f+.011f*i);
        g.tube(p,p+axis*.006f,.031f,bushing,10);
    }
    for (V3 p : {bottom,shockHead}) {
        g.tube(p-lateral*.037f,p+lateral*.037f,.021f,bushing,12);
        g.tube(p-lateral*.043f,p+lateral*.043f,.012f,nickel,8);
    }
}

template<class Build>
Mesh paired(Build build) {
    Mesh half,result;
    build(Geo{half});
    mirrorBody({result},half);
    return result;
}
} // namespace

void aster(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    spine(g,paint);
    tail(g,paint);
    nose(g,paint);
    Mesh half;
    cell({half});
    nacelle({half},paint);
    tailFoil({half},paint);
    headlight({half},paint);
    mirrorBody(g,half);
}

void asterLamps(Geo g,Mat brake,bool) {
    brakeLens(g,brake,1);
    brakeLens(g,brake,-1);
}

void asterSuspension(Geo g,const Vehicle& v) {
    Vehicle local{.model=v.model,.steerAngle=v.steerAngle,.wheels=v.wheels};
    local.wheels[0].spin=local.wheels[2].spin=0;
    const Frame wheel=wheelFrame(local,0);
    const V3 hub=wheelFrame(local,2).origin;
    const Spec& s=spec(v.model);
    const V3 offset{.62f*s.rearRadius-.015f,0,-.016f};
    const V3 rest=V3{-.5f*s.wheelbase,0,s.rearRadius}+offset;
    static const Mesh rear=[&] {
        Mesh part;
        // The high roller seats on the outer face of the brake caliper.
        shoe({part},s.rearRadius,-27,38,.110f,{.070f,.085f});
        shoe({part,pose({},Pi)},s.rearRadius,142,207,.110f,{.041f,.041f});
        return part;
    }();
    static const Mesh mudguard=[&] {
        Mesh part=paired([&](Geo half){guard(half,s);});
        // The brake disc sits on the left at the front and right at the back.
        shoe({part},s.frontRadius,90,169,.099f,{.030f,.030f});
        shoe({part,pose({},Pi)},s.frontRadius,11,90,.099f,{.074f,.059f});
        return part;
    }();
    static const Mesh arm=paired([&](Geo half){rearLink(half,rest);});
    g.mesh.append(mudguard,g.frame.compose(wheel));
    fork(g,wheel);

    // The bearing follows wheel travel rigidly. Only the link between
    // the forward bearing pin and the chassis pivot changes span.
    g.mesh.append(rear,g.local(hub).frame);
    const V3 pin=hub+offset;
    const V3 a=unit(rest-pivot),b=unit(pin-pivot);
    const V3 z=cross(a,lateral),rise=cross(b,lateral);
    const V3 span=(pin-pivot)/len(rest-pivot);
    Frame swing{{},span*a.x+rise*z.x,lateral,span*a.z+rise*z.z};
    swing.origin=pivot-swing.vector(pivot);
    g.mesh.append(arm,g.frame.compose(swing));
    shock(g,swing.point(shockEye));
}

} // namespace night

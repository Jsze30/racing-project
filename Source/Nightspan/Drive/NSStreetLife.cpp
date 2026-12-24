#include "NSGame.h"
#include <initializer_list>

namespace night {
namespace {

// A section carries the fabric up to the next seam. Share the normal across a
// change of cloth, but split the vertices so tape and cuffs have crisp edges.
struct Seam {
    V3 center;
    float depth,width;
    Mat cloth;
    float sideDrop=0;
};

void tailor(Geo g,int sides,std::initializer_list<Seam> cut) {
    const int count=int(cut.size());
    const Seam* rows=cut.begin();
    for (int i=0;i<sides;++i) {
        V2 d=dir(Tau*i/sides);
        const float fullness=sides<6 ? .32f : .105f;
        V2 r{d.x*(1+fullness*d.y*d.y),d.y*(1+fullness*d.x*d.x)};
        auto point=[&](int j) {
            const Seam& s=rows[j];
            return s.center+V3{s.depth*r.x,s.width*r.y,-s.sideDrop*d.y*d.y};
        };
        for (int j=0;j<count;++j) {
            const Seam& s=rows[j];
            V3 rise=point(std::min(j+1,count-1))-point(std::max(0,j-1));
            V3 n=cross({-d.y*s.depth,d.x*s.width,-2*s.sideDrop*d.y*d.x},rise);
            V2 uv{float(i)/sides,float(j)/(count-1)};
            if (j) g.vertex(point(j),n,uv,rows[j-1].cloth);
            if (j+1<count) g.vertex(point(j),n,uv,s.cloth);
        }
    }
    const int stride=2*(count-1);
    const auto base=static_cast<unsigned>(g.mesh.vertices.size())-stride*sides;
    for (int i=0;i<sides;++i) {
        auto a=base+i*stride,b=base+((i+1)%sides)*stride;
        for (int j=0;j<stride;j+=2) {
            g.face(a+j,b+j,b+j+1);
            g.face(a+j,b+j+1,a+j+1);
        }
    }
    for (int j:{0,count-1}) {
        const auto rim=static_cast<unsigned>(g.mesh.vertices.size());
        const V3 normal=unit(j ? g.frame.z : -g.frame.z);
        for (int i=0;i<sides;++i) {
            const V3 p=g.mesh.vertices[base+i*stride+(j ? stride-1 : 0)].p;
            g.mesh.vertices.push_back({p,normal,{},rows[j].cloth});
            if (i>=2) g.face(rim,rim+i-(j!=0),rim+i-(j==0));
        }
    }
}

constexpr Mat leather{0x22212a,.39f,.09f}, sole{0x141621,.78f};
constexpr Mat tape{0xd5e4d7,.29f,.28f,.48f};
constexpr Mat knit{0x252932,.88f}, visor{0x172e40,.14f,.46f,.08f};

void boot(Geo g,int lod,Mat trim) {
    if (!lod) {
        tailor(g,8,{{{.055f,0,0},.142f,.058f,sole},{{.055f,0,.029f},.146f,.061f,leather},
                    {{.054f,0,.072f},.142f,.061f,leather},{{.013f,0,.102f},.095f,.056f,leather},
                    {{-.006f,0,.137f},.068f,.052f,leather},{{-.008f,0,.183f},.063f,.054f,knit}});
        g.quad({-.085f,.014f,.103f},{-.085f,-.014f,.103f},
               {-.074f,-.014f,.181f},{-.074f,.014f,.181f},trim);
        g.quad({.102f,-.027f,.106f},{.102f,.027f,.106f},
               {.066f,.025f,.134f},{.066f,-.025f,.134f},knit);
    } else if (lod==1) {
        tailor(g,5,{{{.051f,0,0},.167f,.068f,sole},{{.05f,0,.083f},.157f,.068f,leather},
                    {{0,0,.174f},.081f,.064f,leather}});
    } else g.box({.054f,0,.06f},{.286f,.119f,.12f},leather);
}

void shadow(Geo g,float lift) {
    V3 center{.04f,0,.009f};
    const Mat shade{0x05040c,1,0,.84f*(1-sat(lift/.14f)),Surface::Shade};
    auto k=g.vertex(center,Up,{},shade);
    for (unsigned i=0;i<8;++i) {
        V2 d=dir(Tau*i/8);
        g.vertex(center+V3{.234f*d.x,.123f*d.y,0},Up,{},{0x05040c,1,0,0,Surface::Shade});
        g.face(k,k+1+i,k+1+(i+1)%8);
    }
}

// The supporting sole travels back exactly as fast as the body advances.
// The other leg clears the pavement, then reaches forward for heel strike.
void leg(Geo g,int lod,V3 pelvis,float side,float cycle,float pace,float stance,float pivot,Mat cloth,Mat trim,
         const auto& footing) {
    float t=cycle+(side>0 ? .5f : 0.f);
    t-=std::floor(t);
    float swing=sat((t-.54f)/.46f);
    float stride=.3294f-1.22f*t+1.22f*smooth(0,1,swing);
    float lift=std::sin(Pi*swing)*pace;
    V3 foot{lerp(-stance*.083f*side,stride,pace),side*lerp(.123f,.091f,pace),.124f*lift};
    float yaw=side*lerp(.19f+.09f*side*stance,.085f,pace);
    // Turn in two steps. Rotate the resting foot back by the body's turn
    // so it stays planted while the other boot lifts and changes heading.
    if (pivot!=0) {
        const float angle=std::copysign(Pi*.5f,pivot);
        const float step=sat(2*std::abs(pivot)-(pivot*side>0 ? 0.f : 1.f));
        const float relative=angle*(smooth(0,1,step)-smooth(0,1,std::abs(pivot)));
        foot=rotateZ(foot,relative);
        foot.z+=.072f*std::sin(Pi*step);
        yaw+=relative;
    }
    const Frame floor=footing(foot.xy(),yaw);
    const Frame shoe=floor.compose(pose(Up*foot.z,0,-lift*(.36f-.37f*swing)));
    boot(g.local(shoe),lod,trim);
    if (lod<2) shadow(g.local(floor),foot.z);
    // Solve both links in body space. The knee folds forward even on a short stride.
    const V3 ankle=shoe.point({0,0,.104f});
    const V3 hip=pelvis+V3{0,.095f*side,0};
    const V3 axis=hip-ankle;
    const V3 bend=unit(V3{axis.z,0,-axis.x});
    const V3 knee=(hip+ankle)*.5f+bend*std::sqrt(std::max(0.f,.431f*.431f-.25f*len2(axis)));
    if (!lod) {
        const V3 calf=lerp(ankle,knee,.63f)-V3{.014f,0,0};
        tailor(g,6,{{ankle,.057f,.052f,knit},{lerp(ankle,knee,.18f),.072f,.068f,trim},
                    {lerp(ankle,knee,.23f),.074f,.071f,cloth},{lerp(ankle,knee,.31f),.065f,.064f,cloth},
                    {calf,.084f,.078f,cloth},{knee,.071f,.069f,cloth},
                    {lerp(knee,hip,.58f),.105f,.094f,cloth},{hip+Up*.04f,.12f,.103f,cloth}});
        V3 pocket=lerp(knee,hip,.54f)+V3{0,side*.078f,0};
        Geo flap=g.local(pocket,0,heading({hip.z-knee.z,knee.x-hip.x}));
        flap.box({},{.121f,.029f,.146f},{tint(cloth.color,.78f),.68f});
        flap.quad({.062f*side,.018f*side,.043f},{-.062f*side,.018f*side,.028f},
                  {-.062f*side,.016f*side,.074f},{.062f*side,.016f*side,.074f},cloth);
    } else if (lod==1) {
        tailor(g,5,{{ankle,.077f,.073f,cloth},{knee,.087f,.078f,cloth},
                    {lerp(knee,hip,.63f),.112f,.092f,cloth},{hip+Up*.05f,.122f,.097f,cloth}});
    } else {
        tailor(g,4,{{ankle,.084f,.076f,cloth},{knee,.091f,.083f,cloth},
                    {hip+Up*.05f,.135f,.114f,cloth}});
    }
}

void courierHelmet(Geo g,Mat shell) {
    // The seal follows the brow and sweeps up to the two visor pivots.
    tailor(g,12,{{{.024f,0,-.126f},.084f,.073f,knit},{{.024f,0,-.106f},.119f,.094f,shell,-.009f},
                 {{.022f,0,-.066f},.132f,.108f,leather,-.038f},
                 {{.017f,0,-.056f},.133f,.11f,visor,-.037f},
                 {{.008f,0,.039f},.135f,.113f,leather,.004f},
                 {{.006f,0,.048f},.137f,.114f,shell,.003f},
                 {{-.009f,0,.098f},.115f,.101f,shell},{{-.016f,0,.137f},.064f,.063f,shell},
                 {{-.018f,0,.144f},.028f,.026f,shell}});
    for (float s:{-1.f,1.f}) {
        g.tube({-.008f,.102f*s,.014f},{-.008f,.117f*s,.014f},.032f,leather,6);
        g.tube({-.008f,.116f*s,.014f},{-.008f,.12f*s,.014f},.015f,steel(),4);
        Geo vent=g.local({.147f,.023f*s,-.087f},s*.29f,-.33f);
        vent.quad({0,-.014f,-.008f},{0,.014f,-.008f},{0,.018f,.008f},{0,-.018f,.008f},knit);
    }
    g.quad({-.123f,.037f,.052f},{-.132f,0,.052f},{-.129f,0,.066f},{-.12f,.037f,.066f},tape);
    g.quad({-.132f,0,.052f},{-.123f,-.037f,.052f},{-.12f,-.037f,.066f},{-.129f,0,.066f},tape);
}

void head(Geo g,int lod,Mat skin,Mat hair,Mat trim,int style) {
    const bool helmet=style==0;
    Mat crown=helmet ? Mat{trim.color,.24f,.32f} : style==1 ? trim : hair;
    if (lod) {
        tailor(g,lod==1 ? 6 : 4,{{{.04f,0,-.114f},.06f,.064f,helmet ? knit : skin},
               {{.006f,0,-.049f},.107f,.088f,helmet ? visor : skin},
               {{0,0,.039f},.117f,.097f,crown},{{-.01f,0,.109f},.089f,.079f,crown},
               {{-.012f,0,.137f},.048f,.046f,crown}});
        if (!helmet) g.ellipsoid({-.062f,0,0},{.067f,.095f,.109f},hair,4,2);
        if (style==3) g.ellipsoid({-.096f,0,.062f},{.064f,.068f,.076f},hair,4,2);
        return;
    }
    if (helmet) {
        courierHelmet(g,crown);
        return;
    }
    tailor(g,10,{{{.062f,0,-.111f},.031f,.032f,skin},{{.029f,0,-.081f},.068f,.059f,skin,-.016f},
                 {{.008f,0,-.029f},.097f,.081f,skin},{{.004f,0,.017f},.098f,.079f,skin},
                 {{-.009f,0,.067f},.105f,.081f,hair}});
    g.ellipsoid({-.053f,0,.007f},{.065f,.089f,.113f},hair,6,3);
    const float fringe=style==1 ? .01f : .044f;
    tailor(g,8,{{{0,0,.044f},.106f,.09f,crown,fringe},{{-.003f,0,.073f},.114f,.093f,crown,.019f},
                {{-.014f,0,.115f},.089f,.073f,crown},{{-.022f,0,.134f},.043f,.04f,crown}});
    if (style==3) g.ellipsoid({-.11f,0,.071f},{.063f,.069f,.075f},hair,6,3);
    if (style==1) g.ellipsoid({.091f,0,.041f},{.082f,.086f,.01f},crown,8,2);
    const Mat warm{tint(skin.color,.71f),.63f};
    for (float s:{-1.f,1.f}) {
        g.ellipsoid({.004f,s*.077f,-.018f},{.016f,.013f,.03f},skin,5,2);
        Geo eye=g.local({.096f,.032f*s,-.007f},s*.35f);
        eye.quad({0,-.021f,.016f},{0,.021f,.016f},{0,.019f,.022f},{0,-.019f,.022f},hair);
        eye.quad({.002f,-.016f,0},{.002f,.016f,0},{.002f,.012f,.006f},{.002f,-.012f,.006f},knit);
        eye.tri({-.001f,-.017f,0},{0,0,-.005f},{-.001f,.017f,0},warm);
    }
    g.tri({.104f,0,.012f},{.098f,-.016f,-.042f},{.123f,0,-.033f},skin);
    g.tri({.104f,0,.012f},{.123f,0,-.033f},{.098f,.016f,-.042f},warm);
    g.tri({.098f,-.016f,-.042f},{.098f,.016f,-.042f},{.123f,0,-.033f},warm);
    g.quad({.095f,-.022f,-.062f},{.101f,0,-.067f},{.102f,0,-.058f},{.096f,-.019f,-.058f},warm);
    g.quad({.101f,0,-.067f},{.095f,.022f,-.062f},{.096f,.019f,-.058f},{.102f,0,-.058f},warm);
}

void jacket(Geo g,float hem,Mat shell,Mat trim,Mat lining,bool workwear) {
    // Run the storm flap along the actual front of the cut, including
    // the gathered waist and the dropped point of the shoulder yoke.
    const std::initializer_list<Seam> cut{
        {{-.006f,0,hem},.158f,.213f,lining,-.01f},{{0,0,hem+.034f},.153f,.21f,shell,-.012f},
        {{.004f,0,.104f},.13f,.18f,shell,.009f},{{-.004f,0,.154f},.146f,.185f,shell,.013f},
        {{.003f,0,.307f},.151f,.201f,shell},{{0,0,.381f},.145f,.214f,workwear ? tape : knit,-.048f},
        {{0,0,.395f},.142f,.215f,trim,-.048f},{{-.006f,0,.506f},.12f,.208f,trim,.025f},
        {{-.008f,0,.557f},.09f,.124f,knit,.019f}};
    tailor(g,8,cut);
    auto zip=[](const Seam& s) {return s.center+V3{s.depth+.002f,0,0};};
    constexpr V3 edge{0,.008f,0};
    for (auto it=cut.begin()+1;it!=cut.end();++it) {
        const V3 a=zip(it[-1]),b=zip(*it);
        g.quad(a-edge,a+edge,b+edge,b-edge,leather);
    }
    for (float s:{-1.f,1.f}) {
        Geo welt=g.local({.105f,.124f*s,.085f},.49f*s);
        welt.quad({0,-.009f+.032f*s,-.061f},{0,.009f+.032f*s,-.061f},
                  {.001f,.009f-.032f*s,.061f},{.001f,-.009f-.032f*s,.061f},lining);
    }
    if (workwear) {
        // Chipped white square on the co-op's clipped work pass.
        Geo pass=g.local({.137f,-.066f,.346f},-.245f,.109f);
        pass.quad({0,-.024f,-.035f},{0,.024f,-.035f},{0,.024f,.035f},{0,-.024f,.035f},leather);
        pass.quad({.002f,-.016f,-.01f},{.002f,.016f,-.01f},{.002f,.016f,.022f},{.002f,-.016f,.022f},tape);
        pass.tri({.003f,.005f,.022f},{.003f,.016f,.009f},{.003f,.016f,.022f},leather);
    }
    // Raised collar and folded hood. The inner rib reaches the jaw when
    // the wearer tips their head forward to read a screen.
    tailor(g,8,{{{-.086f,0,.403f},.091f,.099f,lining},{{-.059f,0,.508f},.142f,.151f,shell,.023f},
                {{-.023f,0,.581f},.143f,.128f,lining,.021f},{{-.012f,0,.605f},.112f,.105f,knit},
                {{.026f,0,.659f},.074f,.073f,knit}});
}

void packStrap(Geo g,float side) {
    // Continuous webbing bends over the shoulder and around the ribs.
    V3 a{-.184f,.109f*side,.428f},width{0,.021f,0};
    auto strap=[&](V3 b,V3 edge) {
        g.quad(a+width,a-width,b-edge,b+edge,leather);
        a=b;
        width=edge;
    };
    strap({-.095f,.144f*side,.517f},width);
    strap({0,.137f*side,.544f},width);
    strap({.076f,.125f*side,.49f},width);
    strap({.126f,.115f*side,.366f},{-.006f*side,.02f,0});
    strap({.112f,.139f*side,.278f},{-.014f*side,.015f,0});
    strap({.058f,.174f*side,.192f},{-.016f*side,.007f,.01f*side});
    strap({-.14f,.136f*side,.13f},{0,0,.019f*side});
}

void coat(Geo g,int lod,Mat shell,Mat trim,bool longCoat,bool pack,bool workwear) {
    const float hem=longCoat ? -.139f : -.063f;
    const Mat lining{tint(shell.color,.68f),.71f};
    if (!lod) {
        jacket(g,hem,shell,trim,lining,workwear);
    } else {
        tailor(g,lod==1 ? 6 : 4,{{{0,0,hem},.158f,.213f,shell},{{0,0,.155f},.139f,.183f,shell},
               {{0,0,.38f},.148f,.218f,workwear ? tape : knit,-.043f},
               {{0,0,.397f},.145f,.219f,trim,-.043f},{{-.009f,0,.514f},.126f,.209f,knit,.028f},
               {{.017f,0,.646f},.098f,.086f,knit}});
    }
    if (!pack) return;
    if (!lod) {
        tailor(g,6,{{{-.184f,0,.079f},.065f,.127f,leather},{{-.207f,0,.135f},.087f,.147f,lining},
                    {{-.207f,0,.361f},.092f,.148f,tape},{{-.207f,0,.389f},.092f,.148f,trim},
                    {{-.184f,0,.478f},.065f,.129f,trim}});
        for (float side:{-1.f,1.f}) packStrap(g,side);
    } else g.box({-.195f,0,.282f},{.183f,.274f,.383f},lining);
}

Frame alongArm(V3 start,V3 end) {
    const V3 z=unit(end-start);
    const V3 x=unit(cross({0,1,0},z),{1,0,0});
    return {start,x,cross(z,x),z};
}

void sleeve(Geo g,int lod,V3 shoulder,V3 elbow,V3 wrist,Mat shell,Mat trim,bool bent) {
    // The forearm can double back past the upper arm. Turn the cuff
    // with the wrist and tuck the gathered sleeve into the elbow cap.
    if (!lod) {
        const V3 upper=Up*len(shoulder-elbow),lower=Up*len(elbow-wrist);
        tailor(g.local(alongArm(elbow,shoulder)),6,{
            {{0,0,-.058f},.033f,.034f,shell},{{},.071f,.063f,shell},
            {upper*.52f,.078f,.073f,shell},{upper*.84f,.083f,.078f,trim},
            {upper+Up*.017f,.074f,.069f,trim},{upper+Up*.061f,.036f,.033f,trim}});
        tailor(g.local(alongArm(wrist,elbow)),6,{
            {{},.041f,.036f,knit},{lower*.14f,.046f,.041f,shell},
            {lower*.21f,.061f,.056f,shell},{lower*.65f,.069f,.064f,shell},
            {lower,.062f,.058f,shell}});
    } else if (bent) {
        constexpr int n=4;
        const V3 cuff=lerp(wrist,elbow,.2f);
        g.cone(elbow,shoulder,.068f,.081f,shell,n,false);
        g.ellipsoid(shoulder,{.082f,.076f,.073f},trim,n,2);
        g.ellipsoid(elbow,{.071f,.067f,.069f},shell,n,2);
        g.cone(elbow,cuff,.068f,.056f,shell,n,false);
        g.cone(cuff,wrist,.056f,.042f,knit,n);
    } else {
        const Frame cut=alongArm(wrist,shoulder);
        const V3 e=elbow-wrist,b{dot(e,cut.x),dot(e,cut.y),dot(e,cut.z)};
        const V3 c=Up*len(shoulder-wrist);
        tailor(g.local(cut),lod==1 ? 5 : 4,{{{},.049f,.044f,shell},{b,.071f,.066f,shell},
               {c,.082f,.074f,trim},{c+Up*.057f,.043f,.042f,trim}});
    }
}

void relaxedHand(Geo g,int lod,V3 wrist,V3 palm,float side,Mat skin) {
    Geo hand=g.local(alongArm(palm,wrist));
    if (lod) {
        hand.ellipsoid({},{.043f,.031f,.087f},skin,4,2);
        return;
    }
    tailor(hand,5,{{{0,0,-.038f},.04f,.021f,skin},{{},.045f,.027f,skin},
                   {{0,0,.079f},.029f,.022f,skin}});
    // Separate the index finger from the curl of the three outer fingers.
    hand.cone({.026f,0,-.028f},{.021f,-side*.022f,-.099f},.014f,.009f,skin,4);
    hand.cone({-.011f,0,-.022f},{-.012f,-side*.028f,-.087f},.025f,.016f,skin,4);
    hand.ellipsoid({.034f,-side*.019f,.004f},{.016f,.015f,.043f},skin,4,2);
}

void phoneGrip(Geo device,int lod,Mat skin,float breath) {
    if (lod<2) {
        device.box({},{.015f,.076f,.15f},leather);
        device.quad({-.009f,-.032f,.066f},{-.009f,.032f,.066f},
                    {-.009f,.032f,-.066f},{-.009f,-.032f,-.066f},lit(0x91dafa,1.16f));
    }
    if (lod) {
        device.ellipsoid({.012f,.046f,-.04f},{.035f,.035f,.084f},skin,4,2);
        return;
    }
    // Hold the case by the right rail. Fingers curl behind the case
    // and the thumb scrolls on the glass, all in the phone's frame.
    tailor(device,5,{{{.009f,.064f,-.108f},.028f,.022f,skin},
                     {{.011f,.054f,-.053f},.033f,.024f,skin},
                     {{.01f,.05f,.006f},.02f,.016f,skin}});
    for (int i=0;i<3;++i) {
        const float z=.001f-.021f*i;
        device.cone({.023f,.053f,z-.009f},{.017f,-.022f+.004f*i,z},.012f,.009f,skin,4);
    }
    device.cone({-.012f,.052f,-.048f},{-.019f,.006f,-.012f+.014f*breath},.016f,.011f,skin,4);
}

void armAndHand(Geo g,int lod,float side,float swing,float breath,float draw,
                Mat shell,Mat trim,Mat hand,bool phone,bool smoke,bool tucked) {
    const V3 shoulder{.009f,.19f*side,.448f-.009f*side};
    V3 elbow{-.05f-.121f*swing,.238f*side,.151f+.027f*swing*swing};
    V3 wrist{.066f-.237f*swing,.24f*side,-.09f+.042f*swing*swing-.044f*swing};
    V3 palm=wrist+V3{.024f-.028f*swing,-.009f*side,-.063f};
    if (phone) {
        const Frame device=pose({.353f,.051f,.368f+breath*.011f},.174f,-.577f);
        elbow={.105f,.228f,.173f};
        wrist=device.point({.009f,.064f,-.1f});
        phoneGrip(g.local(device),lod,hand,breath);
    } else if (tucked) {
        elbow={-.103f,.253f*side,.183f};
        wrist={.088f,.127f*side,.081f};
    } else if (smoke) {
        elbow=lerp(V3{-.011f,.244f,.166f},V3{.216f,.182f,.276f},draw);
        const float angle=lerp(-.62f,1.62f,draw);
        wrist=elbow+V3{.254f*std::cos(angle),-.04f-.058f*draw,.254f*std::sin(angle)};
        palm=wrist+lerp(V3{.062f,0,-.026f},V3{-.01f,-.032f,.057f},draw);
        if (!lod) {
            V3 filter=palm+lerp(V3{.031f,-.016f,.012f},V3{-.04f,-.038f,.035f},draw);
            V3 tip=filter+V3{.089f,.027f,-.027f};
            g.tube(filter,tip,.005f,{0xd1be99},4,false);
            g.ellipsoid(tip,{.007f,.006f,.006f},lit(0xff6a27,.74f+1.56f*draw),4,2);
        }
    }
    sleeve(g,lod,shoulder,elbow,wrist,shell,trim,phone || smoke || tucked);
    if (!phone && !tucked) relaxedHand(g,lod,wrist,palm,side,hand);
}

// The anchor and the entire walking strip belong to one frontage. Selection
// uses only the anchor so a step or a glance never reorders nearby people.
struct Shift {
    V3 anchor{};
    float yaw=0,run=0;
    unsigned seed=0;
    Zone zone{};
    bool pavement=true;
    float distance2=0;
};

float walk(Frame& frame,float& cycle,float& pace,double time,float run,float scale,Rng rng) {
    const float speed=rng.range(1.06f,1.38f);
    const float pause=rng.range(3.7f,8.f);
    constexpr float ramp=.66f;
    const float duration=run/speed+ramp;
    const double half=duration+pause;
    double elapsed=std::fmod(time+2*half*rng.value(),2*half);
    if (elapsed<0) elapsed+=2*half;
    const float sign=elapsed<half ? 1.f : -1.f;
    const float t=float(elapsed<half ? elapsed : elapsed-half);
    const float remaining=std::max(0.f,duration-t);
    float distance=speed*(t-.5f*ramp);
    if (t<ramp) distance=.5f*speed*t*t/ramp;
    if (remaining<ramp) distance=run-.5f*speed*remaining*remaining/ramp;
    frame.origin+=frame.y*(sign*(distance-.5f*run));
    // Turn to look across the street during the pause, then start the return.
    const float arrival=sat((t-duration)/1.1f),departure=sat(1+(t-float(half))/1.1f);
    const float turn=smooth(0,1,arrival)+smooth(0,1,departure);
    frame=frame.compose(pose({},sign*Pi*.5f*(1-turn)));
    cycle=distance/(1.22f*scale);
    pace=smooth(0,ramp,std::min(t,remaining));
    return -sign*(arrival<1 ? arrival : departure);
}

void worker(Geo world,const City& city,const Shift& site,double time,int lod) {
    constexpr RGB jackets[]{0x4a6176,0xc38b46,0x348380,0x353949,0x9b5044,0xb5b0a0,0x406996};
    constexpr RGB shoulders[]{0xd17c35,0x889997,0x914333,0xb7bab2,0x397a85,0x4e5d77};
    constexpr RGB skins[]{0x8c5541,0xce9069,0xe0a981,0x754636,0xb2795c};
    constexpr RGB hairColors[]{0x211b20,0x46312a,0x221e1c,0x806453,0x463844};
    Rng rng{site.seed};
    const bool port=site.zone==Zone::WestQuay || site.zone==Zone::Kiln || site.zone==Zone::Breakwater;
    const int style=rng.index(port ? 5 : 8)%4;
    const bool phone=!site.run && rng.index(5)<2;
    const bool smoke=!site.run && !phone && style!=0 && rng.index(3)==0;
    const bool pack=site.run ? (style==0 || (site.seed&2)) : rng.index(4)==0;
    const bool raincoat=!site.run && style!=0 && rng.index(3)==0;
    const RGB accent=port && style==0 ? 0xde9237u : shoulders[rng.index(6)];
    const Mat shell{jackets[rng.index(7)],raincoat ? .29f : .49f,.03f,.098f};
    const bool workwear=port || style==0;
    const Mat trim{workwear ? accent : mixColor(shell.color,accent,raincoat ? .12f : .42f),.38f,.04f,.063f};
    const Mat cloth{rng.index(2) ? 0x30343eu : 0x363941u,.72f,.01f,.06f};
    const Mat skin{skins[rng.index(5)],.56f,0,.11f};
    const Mat hair{hairColors[rng.index(5)],.62f};
    const float scale=rng.range(.942f,1.072f);
    const double clock=time+rng.range(0,57);
    const float breath=float(std::sin(clock*1.43));
    const float glance=float(std::sin(clock*.72)+.38*std::sin(clock*1.71));
    const float draw=smoke ? 1-smooth(.56f,1.75f,float(std::abs(std::remainder(clock,13.7)))) : 0.f;
    Frame frame=pose(site.anchor,site.yaw);
    float cycle=0,pace=0;
    const float pivot=site.run>0 ? walk(frame,cycle,pace,time,site.run,scale,rng) : 0;
    // Query at the current station, including the rise since the strip's
    // midpoint. A doorway or the inspection lift has its own level floor.
    Hit road;
    if (site.pavement) {
        frame.origin.z=city.landHeight(frame.origin.xy());
        road=city.sample(frame.origin);
        if (road.valid() && road.distance>city.roads[road.road].edgeRadius()+2.45f) road={};
        if (road.valid()) frame.origin.z=city.tireHeight(frame.origin,road,0);
    }
    frame.x*=scale;
    frame.y*=scale;
    frame.z*=scale;
    // Fit each planted boot and its shadow to the paving, keeping the
    // torso upright. The ankle then drives the existing two-link leg.
    auto footing=[&](V2 foot,float yaw) {
        if (!site.pavement) return pose({foot,0},yaw);
        const V2 forward=dir(yaw),across=right(forward);
        const V2 center=foot+forward*.05f;
        V2 slope;
        float z;
        if (road.valid()) {
            // The apron curves across the walk and rises along the street.
            auto height=[&](float x,float y) {
                V3 p=frame.point({center+forward*x+across*y,0});
                return (city.tireHeight(p,road,0)-frame.origin.z)/scale;
            };
            const float heel=height(-.14f,0),toe=height(.14f,0);
            const float left=height(0,-.06f),rightEdge=height(0,.06f);
            slope={(toe-heel)/.28f,(rightEdge-left)/.12f};
            z=.5f*std::max(heel+toe,left+rightEdge);
        } else {
            V2 grade;
            z=(city.landHeight(frame.point({center,0}).xy(),&grade)-frame.origin.z)/scale;
            const V2 local{dot(grade,frame.x.xy())/scale,dot(grade,frame.y.xy())/scale};
            slope={dot(local,forward),dot(local,across)};
        }
        z-=.05f*slope.x;
        return pose({foot,z},yaw,std::atan(slope.x),-std::atan(slope.y));
    };
    Geo g=world.local(frame);
    const float sway=std::sin(Tau*cycle);
    const float swing=pace*std::cos(Tau*(cycle-.02f));
    // Load one hip while waiting, then unwind the shoulders into the stride.
    const float stance=(site.seed&1) ? -1.f : 1.f;
    const float shift=lerp(.042f*stance+.012f*float(std::sin(clock*.49)),-.029f*sway,pace);
    const V3 hips{-.016f*(1-pace),shift,.955f-.052f*swing*swing+.003f*breath};
    const float twist=lerp(-.14f*stance,-.112f*swing,pace)+.044f*glance;
    Geo chest=g.local(hips,twist,-.039f-.041f*pace-(phone ? .1f : 0),-1.36f*shift);
    coat(chest,lod,shell,trim,raincoat,pack,workwear);
    for (float s:{-1.f,1.f}) {
        const bool tucked=!site.run && s<0 && (phone || smoke || (site.seed&4));
        leg(g,lod,hips,s,cycle,pace,stance,pivot,cloth,style==0 ? tape : leather,footing);
        armAndHand(chest,lod,s,-s*swing+.041f*breath+.12f*s*stance*(1-pace),breath,draw,shell,trim,
                   style==0 ? leather : skin,phone && s>0,smoke && s>0,tucked);
    }
    const float down=phone ? -.59f+.042f*breath : lerp(-.035f+.049f*breath,-.036f,draw);
    const float look=phone ? .157f : lerp(glance*.287f+.105f*stance*(1-pace),.124f,draw);
    head(chest.local({phone ? .096f : .052f,0,.697f},look,down,.035f*glance),lod,skin,hair,trim,style);
}

// Match the bays of NSShops. Only the top tread sits under the rain cover
// and behind the line of the vending cabinets, projecting signs and railings.
float entranceOffset(const Lot& lot) {
    const unsigned layout=mixBits(lot.seed^0xe09a37u);
    const float side=(layout&1) ? 1.f : -1.f;
    if (lot.size.y<9) return side*1.5f;
    const float extra=(lot.size.y-9)*.5f;
    const int spare=int(extra*2/3),reserve=spare/3;
    const float shift=3.f*(reserve+(layout>>8)%(spare-2*reserve+1))-extra;
    const bool loading=lot.zone==Zone::Kiln || lot.zone==Zone::Breakwater;
    return shift+((loading || (layout&8)) ? side*3.f : 0.f);
}

// A neighboring corner lot can face across the strip. Reserve the sweep
// of both boots plus space for that frontage's most projecting fixtures.
bool clearFrontages(const City& city,const Lot& owner,Frame strip,float run) {
    const int cx=cellCoord(strip.origin.x),cy=cellCoord(strip.origin.y);
    auto overlaps=[&](const Footprint& box,float margin) {
        const float reach=.5f*(box.size.x+box.size.y)+margin;
        const V3 delta=box.base-strip.origin;
        const float radius=reach+.5f*run+margin;
        if (len2(delta.xy())>radius*radius) return false;
        const float across=std::abs(dot(delta,strip.x)),along=std::abs(dot(delta,strip.y));
        if (across>reach || along>reach+.5f*run) return false;
        const V2 front=dir(box.yaw);
        const float c=std::abs(dot(front,strip.x.xy())),s=std::abs(dot(front,strip.y.xy()));
        return across<margin+.5f*(c*box.size.x+s*box.size.y) &&
               along<margin+.5f*(run+s*box.size.x+c*box.size.y);
    };
    for (int y=cy-1;y<=cy+1;++y) for (int x=cx-1;x<=cx+1;++x) {
        const auto cell=city.cells.find(cellKey(x,y));
        if (cell==city.cells.end()) continue;
        for (int id:cell->second.lots) {
            const Lot& lot=city.lots[id];
            if (&lot!=&owner && overlaps(lot,2.2f)) return false;
        }
        for (const Footprint& fixture:cell->second.fixtures)
            if (overlaps(fixture,.68f)) return false;
    }
    return true;
}

// Keep walking strips clear of the raised walk and its street furniture.
bool promenade(const City& city,const Lot& lot,Frame strip,float run) {
    // Reject narrow setbacks before doing the full road surface query.
    int lastKey=-1;
    for (float side:{-1.f,1.f}) {
        const V3 end=strip.origin+strip.y*(run*.5f*side);
        const float z=run ? city.landHeight(end.xy()) : strip.origin.z;
        if (z<0 || std::abs(z-strip.origin.z)>.1f+run*.06f) return false;
        const int key=cellKey(cellCoord(end.x),cellCoord(end.y));
        if (key==lastKey) continue;
        lastKey=key;
        const auto it=city.nearby.find(key);
        if (it==city.nearby.end()) return false;
        for (Span span:it->second) {
            const Road& r=city.roads[span.road];
            const V3 a=r.path[span.segment]-strip.origin,b=r.path[span.segment+1]-strip.origin;
            const V3 mid=(a+b)*.5f,half=(a-b)*.5f;
            const float padding=r.edgeRadius()+.8f;
            if (std::abs(dot(mid,strip.x))<padding+std::abs(dot(half,strip.x)) &&
                std::abs(dot(mid,strip.y))<padding+std::abs(dot(half,strip.y))+run*.5f) return false;
        }
    }
    const Hit hit=city.sample(strip.origin);
    if (!hit.valid()) return false;
    const Road& road=city.roads[hit.road];
    if (road.kind!=Street::Avenue && road.kind!=Street::Local) return false;
    if (road.deck!=Deck::Ground || road.oneWay ||
        hit.distance<road.edgeRadius()+.8f || dot(hit.p-strip.origin,strip.x)<hit.distance-.01f ||
        std::min(hit.s,road.length()-hit.s)<run*.5f+16.f) return false;
    return clearFrontages(city,lot,strip,run);
}

void frontage(const City& city,const Lot& lot,V3 focus,float range2,auto& submit) {
    // Infill is placed after reserving these walks. It can block a path
    // like any wall, but cannot introduce a new, unreserved walking strip.
    if (lot.use!=Lot::Use::Building) return;
    const Frame base=pose(lot.base,lot.yaw);
    const unsigned seed=mixBits(lot.seed^0x3da27fb1u);
    // Keep one passenger at the ticket window and one on the open concourse.
    if (lot.landmark==Landmark::Ferry) {
        submit({base.point({18.12f,30.8f,-.26f}),lot.yaw+2.29f,0,seed,lot.zone});
        submit({base.point({22.6f,17.8f,-.26f}),lot.yaw,20,mixBits(seed),lot.zone});
        return;
    }
    if (lot.landmark==Landmark::Market) {
        // Pass the gate west of the flood board, leaving the porter at the shutter.
        submit({base.point({15.7f,8.6f,-.26f}),lot.yaw,14,mixBits(seed),lot.zone});
        submit({base.point({12.28f,-14.72f,-.26f}),lot.yaw+.66f,0,seed,lot.zone});
        return;
    }
    if (lot.landmark!=Landmark::None || lot.size.y<6 || lot.zone==Zone::Highbank) return;
    Rng rng{mixBits(seed)};
    const bool market=lot.zone==Zone::Lantern;
    const bool campus=lot.zone==Zone::Helix;
    const bool broad=campus || lot.zone==Zone::Kiln;
    if (rng.index(100)>=(market ? 64 : broad ? 86 : 76)) return;
    const float front=lot.size.x*.5f;
    const V3 start=base.point({front,0,0});
    if (start.x>-1200 && start.x<-990 && start.y>1094 && start.y<1204) return;
    for (const StorySite& site:stories())
        if (len2(site.p-start)<28*28) return;
    const float door=entranceOffset(lot);
    const bool stroll=lot.size.y>=9 && (market || rng.index(4)!=0);
    const float run=stroll ? std::min(24.f,lot.size.y-(market ? 3 : 6)) : 0.f;
    // Keep the open leaf clear. Friends meet by the window on the longer
    // side of the entrance. On deep courts a walker can pass in front.
    const float side=door>0 ? -1.f : 1.f;
    const bool pair=lot.size.y>=12 && (!stroll ? rng.index(3)!=0 : broad && rng.index(3)==0);
    const float setback=broad ? rng.range(3.8f,4.9f) : lot.zone==Zone::Crown ? 2.22f : 1.85f;
    auto place=[&](float depth,float y,float span,bool friends) {
        Frame strip=base;
        strip.origin=base.point({front+depth,y,0});
        const float d2=len2(strip.origin.xy()-focus.xy());
        if (d2>range2 && (!friends || std::sqrt(d2)>std::sqrt(range2)+.5f*span)) return;
        strip.origin.z=city.landHeight(strip.origin.xy());
        if (strip.origin.z<0 || !promenade(city,lot,strip,span)) return;
        if (friends) {
            submit({strip.point({0,-.62f,0}),lot.yaw+1.26f,0,mixBits(seed+1),lot.zone});
            submit({strip.point({0,.62f,0}),lot.yaw-1.44f,0,mixBits(seed+2),lot.zone});
        } else {
            submit({strip.origin,lot.yaw+(span ? 0 : rng.range(-1.25f,1.25f)),span,seed,lot.zone});
        }
    };
    if (stroll || !pair) {
        const float drift=market ? .3f : .4f*(lot.size.y-run);
        const float offset=stroll ? rng.range(-drift,drift) : door+side*1.7f;
        place(setback,offset,run,false);
    }
    if (pair) place(campus ? 2.55f : 1.96f,door+side*2.53f,1.24f,true);

    // Match the clamped shop foundation and the top tread in NSShops.
    if (!broad || pair || !stroll || rng.index(3)) return;
    const V2 step=base.point({front+1.3f,door,0}).xy();
    const float rise=clamp(terrainAt(step)-lot.base.z,-.8f,.60f);
    const V3 threshold=base.point({front+.635f,door+side*.39f,rise+.317f});
    if (len2(threshold-focus)>range2) return;
    const float stepHeight=threshold.z-city.landHeight(threshold.xy());
    if (stepHeight<.18f || stepHeight>.98f) return;
    submit({threshold,lot.yaw+rng.range(-.68f,.68f),0,mixBits(seed+3),lot.zone,false});
}

void passengers(const Footprint& stop,auto& submit) {
    // Use the actual shelter footprint recorded by NSStreetProps, so a
    // skipped bay never leaves a queue standing on a bare curb.
    if (stop.size.x!=4.78f || stop.size.y!=1.36f || stop.height!=2.52f) return;
    const unsigned seed=mixBits(unsigned(std::lround((stop.base.x+4000)*16)) ^
                                (unsigned(std::lround((stop.base.y+4000)*16))<<16));
    if (seed%5==0) return;
    const Zone zone=zoneAt(stop.base.xy());
    const Frame bay=pose(stop.base,stop.yaw);
    // Between the bench and the fare reader, then beyond the timetable.
    submit({bay.point({1.02f,-.08f,0}),stop.yaw-1.94f,0,seed,zone});
    if (seed&2) submit({bay.point({4.24f,.03f,0}),stop.yaw-2.54f,0,mixBits(seed),zone});
}

void garageVisitors(const City& city,auto& submit) {
    if (city.garage.road<0) return;
    const Frame apron=pose(city.garage.p,city.garage.yaw);
    // At the lip of the co-op lift, then just past the westbound
    // shelter on Ferry Street. Its bench and boarding strip stay clear.
    const Frame lift=apron.compose(pose({12.49f,14.76f,.035f},radians(-52)));
    submit({lift.point({0,.52f,0}),city.garage.yaw-2.26f,0,814,Zone::WestQuay,false});
    submit({apron.point({28.3f,-16.08f,-.26f}),city.garage.yaw+1.03f,0,2068,Zone::WestQuay});
}

} // namespace

void reserveWalks(const City& city,std::vector<Footprint>& out) {
    // Yard placement needs every potential walk, before camera culling.
    auto reserve=[&](const Shift& site) {
        out.push_back({site.anchor,{2.6f,site.run+2.6f},site.yaw,2.f});
    };
    garageVisitors(city,reserve);
    for (const Lot& lot:city.lots)
        frontage(city,lot,lot.base,std::numeric_limits<float>::max(),reserve);
    for (const auto& [key,cell]:city.cells)
        for (const Footprint& fixture:cell.fixtures) passengers(fixture,reserve);
}

void streetLife(Mesh& out,const City& city,V3 focus,double time,int detail) {
    const float radius=detail ? 64.f : 88.f;
    const int limit=detail ? 3 : 8;
    std::array<Shift,8> nearby{};
    int count=0;
    auto submit=[&](Shift site) {
        site.distance2=len2(site.anchor-focus);
        if (site.distance2>radius*radius) return;
        int at=count;
        while (at && (site.distance2<nearby[at-1].distance2 ||
               (site.distance2==nearby[at-1].distance2 && site.seed<nearby[at-1].seed))) {
            if (at<limit) nearby[at]=nearby[at-1];
            --at;
        }
        if (at==limit) return;
        nearby[at]=site;
        count=std::min(count+1,limit);
    };
    garageVisitors(city,submit);
    const float reach=radius+46;
    for (int y=cellCoord(focus.y-reach);y<=cellCoord(focus.y+reach);++y) {
        for (int x=cellCoord(focus.x-reach);x<=cellCoord(focus.x+reach);++x) {
            auto cell=city.cells.find(cellKey(x,y));
            if (cell==city.cells.end()) continue;
            for (const Footprint& fixture:cell->second.fixtures) passengers(fixture,submit);
            for (int id:cell->second.lots) {
                const Lot& lot=city.lots[id];
                if (len2(lot.base-focus)>=reach*reach) continue;
                const float range2=count==limit ? nearby[limit-1].distance2 : radius*radius;
                frontage(city,lot,focus,range2,submit);
            }
        }
    }
    // Closed cuts use 2 * rows * sides - 4 triangles. The heaviest close
    // figure has boots and legs (420), a jacket and pack (325), two
    // swinging arms (364) and a helmet (284). Allow 1400 close and 404
    // reduced, at most 5224 on High or 1212 on Core.
    for (int i=0;i<count;++i) {
        const float d2=nearby[i].distance2;
        const int lod=!detail && i<2 && d2<30*30 ? 0 : d2<52*52 ? 1 : 2;
        worker({out},city,nearby[i],time,lod);
    }
}

} // namespace night

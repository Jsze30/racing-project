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
    if (lod==2) {
        tailor(g,4,{{{.026f,0,-.105f},.081f,.076f,helmet ? visor : skin},
                    {{-.008f,0,.034f},.132f,.109f,crown},{{-.017f,0,.133f},.071f,.068f,crown}});
        return;
    }
    if (lod) {
        tailor(g,6,{{{.04f,0,-.114f},.06f,.064f,helmet ? knit : skin},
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
    } else if (lod==2) {
        tailor(g,4,{{{0,0,hem},.16f,.225f,shell},{{0,0,.391f},.164f,.237f,trim},
                    {{-.009f,0,.51f},.128f,.207f,knit,.025f},{{.017f,0,.646f},.098f,.086f,knit}});
    } else {
        tailor(g,6,{{{0,0,hem},.158f,.213f,shell},{{0,0,.155f},.139f,.183f,shell},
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

// Plant one sole on the paving. Rock the other boot on the toe as
// the knee bends, independent of the height of the slats.
void seatedLeg(Geo g,int lod,V3 hips,float side,float rock,Mat cloth) {
    const V3 hip=hips+V3{0,.091f*side,0};
    const V3 knee=hip+V3{.408f,.037f*side,-.016f};
    const Frame floor=pose({knee.x+(side>0 ? .054f : 0.f),.151f*side,0},side*.12f);
    Frame shoe=floor;
    if (side>0) {
        const V3 toe{lod==1 ? .218f : .197f,0,0};
        const V3 contact=shoe.point(toe);
        shoe=shoe.compose(pose({},0,-.21f+.067f*rock));
        shoe.origin+=contact-shoe.point(toe);
    }
    const V3 ankle=shoe.point({0,0,.104f});
    Geo thigh=g.local(alongArm(hip,knee));
    tailor(thigh,lod ? 4 : 7,{{{0,0,-.062f},.099f,.094f,cloth},{{0,0,.23f},.091f,.084f,cloth},
                              {{0,0,.454f},.075f,.074f,cloth}});
    if (lod) g.cone(ankle,knee,.067f,.082f,cloth,5,false);
    else tailor(g,6,{{ankle,.064f,.058f,knit},{lerp(ankle,knee,.23f),.067f,.066f,cloth},
                     {lerp(ankle,knee,.62f),.081f,.077f,cloth},{knee+Up*.04f,.08f,.073f,cloth}});
    boot(g.local(shoe),lod,leather);
    if (lod<2) shadow(g.local(floor),shoe.origin.z);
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
    } else if (bent && lod==1) {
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
    enum Task { Idle, Catch, Returns, Linen, Case, Gauge, Ticket, Nap };
    V3 anchor{};
    float yaw=0,run=0;
    unsigned seed=0;
    Zone zone{};
    bool pavement=true;
    Task action=Idle;
    float finish=0,counterSide=0;
    float seatHeight=action==Nap ? .5f : 0.f;
    float distance2=0;
};

// A full basket goes out of Lantern. Kiln gets the same chipped crates back empty.
void fishCrate(Geo g,int lod,bool full) {
    constexpr Mat resin{0x596d72,.73f},rim{0x94a3a1,.59f},paint{0xfff5df,.76f};
    if (lod) {
        g.box({0,0,-.078f},{.305f,.54f,.178f},resin);
        if (lod==1) g.quad({-.15f,-.26f,.012f},{.15f,-.26f,.012f},
                           {.15f,.26f,.012f},{-.15f,.26f,.012f},full ? rim : knit);
        return;
    }
    g.quad({-.137f,.249f,-.156f},{.137f,.249f,-.156f},
           {.137f,-.249f,-.156f},{-.137f,-.249f,-.156f},resin);
    if (!full) g.quad({-.137f,-.249f,-.152f},{.137f,-.249f,-.152f},
                      {.137f,.249f,-.152f},{-.137f,.249f,-.152f},resin);
    for (float s:{-1.f,1.f}) {
        Geo wall=g.local({},s<0 ? Pi : 0);
        wall.local({.144f,0,-.077f},0,-.09f).box({},{.014f,.508f,.163f},resin);
        wall.box({0,.253f,-.077f},{.29f,.022f,.162f},resin);
        wall.box({.15f,0,0},{.026f,.54f,.026f},rim);
        wall.box({0,.26f,0},{.29f,.028f,.026f},rim);
        Geo face=wall.local({.153f,0,-.08f},0,-.09f);
        face.quad({0,-.054f,-.054f},{0,.054f,-.054f},{0,.054f,.054f},{0,-.02f,.054f},paint);
        face.tri({0,-.054f,-.054f},{0,-.02f,.054f},{0,-.054f,.021f},paint);
        for (float y:{-.163f,.163f})
            face.quad({0,y-.055f,0},{0,y+.055f,0},{0,y+.055f,.027f},{0,y-.055f,.027f},knit);
    }
    if (!full) return;
    g.quad({-.141f,-.244f,-.026f},{.141f,-.244f,-.026f},
           {.141f,.244f,-.026f},{-.141f,.244f,-.026f},{0xbfd7dc,.53f});
    for (float s:{-1.f,1.f}) {
        Geo fish=g.local({s*.065f,0,.008f},s*1.49f,-.19f);
        fish.ellipsoid({},{.177f,.05f,.051f},steel(s<0 ? 0x789cae : 0xb7c8cc,.43f),6,3);
        fish.tri({-.225f,.058f,0},{-.225f,-.058f,0},{-.122f,0,.018f},rim);
        fish.ellipsoid({.127f,0,.037f},{.012f,.011f,.009f},knit,4,2);
    }
}

void foldedLinen(Geo g,int lod) {
    constexpr Mat wool{0xc7b8a2,.95f},binding{0x715c73,.87f};
    if (lod) {
        g.box({0,0,.052f},{.293f,.443f,.18f},wool);
        return;
    }
    for (int i=0;i<2;++i) {
        Geo fold=g.local({.012f*i,0,.088f*i},.058f*i);
        tailor(fold,8,{{{0,0,-.041f},.137f,.208f,wool},{{},.16f,.234f,wool},
                       {{0,0,.021f},.159f,.231f,binding},{{0,0,.032f},.154f,.228f,wool},
                       {{0,0,.047f},.134f,.204f,wool}});
    }
}

void travelCase(Geo g,int lod) {
    constexpr Mat hide{0x784431,.67f},brass=steel(0xbd894f,.51f);
    g.box({0,0,-.249f},{.5f,.189f,.35f},hide);
    if (lod) {
        g.box({0,0,-.016f},{.134f,.033f,.131f},leather);
        return;
    }
    g.box({},{.155f,.03f,.028f},leather);
    for (float s:{-1.f,1.f}) {
        g.box({s*.071f,0,-.04f},{.017f,.021f,.084f},brass);
        g.box({s*.168f,0,-.249f},{.036f,.201f,.362f},leather);
        g.box({s*.168f,.104f,-.143f},{.044f,.012f,.041f},brass);
    }
    g.local({-.113f,.106f,-.151f},0,.29f).box({},{.078f,.01f,.126f},{0xead5aa,.87f});
}

// The hands and the load share a frame. Solve back from each grip so the
// elbows fold outward as the shoulders settle and the load rises.
void grip(Geo g,int lod,float side,V3 palm,Mat shell,Mat trim,Mat hand,bool bent) {
    const V3 shoulder{.009f,.19f*side,.448f-.009f*side};
    const V3 reach=palm-shoulder,axis=unit(reach);
    const V3 pole{-.36f,.48f*side,-1};
    const V3 bend=unit(pole-axis*dot(axis,pole));
    const V3 elbow=shoulder+reach*.5f+bend*std::sqrt(std::max(0.f,.31f*.31f-.25f*len2(reach)));
    const V3 wrist=lerp(palm,elbow,.21f);
    sleeve(g,lod,shoulder,elbow,wrist,shell,trim,bent);
    if (lod==2) return;
    Geo fist=g.local(alongArm(palm,wrist));
    fist.ellipsoid({0,0,.013f},{.047f,.04f,.068f},hand,lod ? 4 : 6,lod ? 2 : 3);
    if (!lod) fist.ellipsoid({.027f,-.028f*side,.013f},{.019f,.017f,.047f},hand,5,2);
}

void carry(Geo g,int lod,Shift::Task action,float lift,float swing,float breath,
           Mat shell,Mat trim,Mat hand) {
    if (action==Shift::Case) {
        const V3 palm{.039f+.073f*swing,.36f,-.129f+.012f*breath};
        travelCase(g.local(palm,0,-.15f*swing),lod);
        grip(g,lod,1,palm,shell,trim,hand,false);
        armAndHand(g,lod,-1,swing,breath,0,shell,trim,hand,false,false,false);
        return;
    }
    const bool reading=action==Shift::Gauge || action==Shift::Ticket;
    const bool linen=action==Shift::Linen || action==Shift::Nap;
    float width=linen ? .219f : .269f;
    Frame load=pose({.363f-.032f*lift,0,.151f+.109f*lift+.009f*breath},0,.06f+.031f*lift);
    if (reading) {
        width=action==Shift::Gauge ? .098f : .081f;
        load=pose({.372f-.048f*lift,0,.163f+.254f*lift},-.08f+.053f*breath,.42f+.43f*lift);
        Geo instrument=g.local(load);
        if (action==Shift::Gauge) {
            instrument.box({},{.18f,.194f,.089f},{0xc57538,.57f});
            if (!lod) {
                instrument.tube({0,0,.044f},{0,0,.062f},.082f,steel(0xbd894f),10);
                instrument.tube({0,0,.062f},{0,0,.064f},.068f,{0xe9dbb9},10);
                instrument.beam({0,0,.066f},{.046f,.027f+.008f*breath,.066f},.007f,.004f,knit);
            }
        } else {
            instrument.box({},{.107f,.177f,.004f},{0xffdda5,.87f});
            if (!lod) for (float x:{-.034f,.024f})
                instrument.box({x,0,.003f},{.011f,.154f,.002f},{0x8c4834});
        }
    } else if (linen) {
        if (action==Shift::Nap) load=pose({.23f,0,.229f},0,.32f);
        foldedLinen(g.local(load),lod);
    } else fishCrate(g.local(load),lod,action==Shift::Catch);
    for (float side:{-1.f,1.f})
        grip(g,lod,side,load.point({-.025f*side,width*side,0}),shell,trim,hand,true);
}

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

void worker(Geo world,const City& city,const Shift& site,double time,int lod,V3 focus) {
    constexpr RGB jackets[]{0x4a6176,0xc38b46,0x348380,0x353949,0x9b5044,0xb5b0a0,0x406996};
    constexpr RGB shoulders[]{0xd17c35,0x889997,0x914333,0xb7bab2,0x397a85,0x4e5d77};
    constexpr RGB skins[]{0x8c5541,0xce9069,0xe0a981,0x754636,0xb2795c};
    constexpr RGB hairColors[]{0x211b20,0x46312a,0x221e1c,0x806453,0x463844};
    Rng rng{site.seed};
    const bool port=site.zone==Zone::WestQuay || site.zone==Zone::Kiln || site.zone==Zone::Breakwater;
    const auto action=site.action;
    const bool busy=action!=Shift::Idle,seated=site.seatHeight>0,asleep=action==Shift::Nap;
    const bool reading=action==Shift::Gauge || action==Shift::Ticket;
    const bool labor=action==Shift::Catch || action==Shift::Returns || action==Shift::Gauge;
    const bool suitcase=action==Shift::Case;
    const bool courier=!busy && site.run && site.seed%11==0;
    const int style=courier ? 0 : labor && (site.seed&16) ? 1 : 1+rng.index(3);
    const bool phone=!busy && !site.run && rng.index(5)<2;
    const bool smoke=!busy && !site.run && !phone && rng.index(3)==0;
    const bool pack=!busy && (courier || rng.index(site.run ? 3 : 5)==0);
    const bool raincoat=!busy && !site.run && rng.index(3)==0;
    const RGB accent=labor ? (site.seed&8 ? 0xe0a751u : 0x9ba9a5u) : shoulders[rng.index(6)];
    const RGB color=action==Shift::Catch ? (site.seed&32 ? 0x276260u : 0x445577u) :
                    action==Shift::Returns ? (site.seed&32 ? 0x924734u : 0x594742u) :
                    suitcase && site.zone==Zone::Crown ? 0x353347u : jackets[rng.index(7)];
    const Mat shell{color,raincoat ? .43f : .82f,0,.072f};
    const bool workwear=labor || courier || (port && !busy);
    const Mat trim{workwear ? accent : mixColor(shell.color,accent,raincoat ? .12f : .42f),.73f,0,.042f};
    const Mat cloth{rng.index(2) ? 0x30343eu : 0x363941u,.72f,.01f,.06f};
    const Mat skin{skins[rng.index(5)],.72f,0,.092f};
    const Mat hair{hairColors[rng.index(5)],.84f};
    const float scale=seated ? 1.f : rng.range(.942f,1.072f);
    const double clock=time+rng.range(0,57);
    const float breath=float(std::sin(clock*1.43));
    const float glance=float(std::sin(clock*.72)+.38*std::sin(clock*1.71));
    const float draw=smoke ? 1-smooth(.56f,1.75f,float(std::abs(std::remainder(clock,13.7)))) : 0.f;
    Frame frame=pose(site.anchor,site.yaw);
    float cycle=0,pace=0;
    const float pivot=site.run>0 ? walk(frame,cycle,pace,time,site.run,scale,rng) : 0;
    // Query at the current station, including the rise since the strip's
    // midpoint. A doorway or the inspection lift has its own level floor.
    // Finished yards follow the ground beneath the worker, independently
    // of the equipment anchor. Only street paving needs a road query.
    const bool onGround=site.pavement || site.finish>0;
    if (onGround) frame.origin.z=city.landHeight(frame.origin.xy());
    Hit road;
    if (site.pavement) {
        road=city.sample(frame.origin);
        if (road.valid()) {
            const float paved=city.tireHeight(frame.origin,road,0);
            // Retain the inexpensive terrain normal only on bare ground
            // beyond the boot sweep. Wider aprons still get four contacts.
            if (road.distance>city.roads[road.road].edgeRadius()+2.45f && paved==frame.origin.z) road={};
            frame.origin.z=paved;
        }
    }
    // Focus is the player's axle midpoint. Include the worker's reach
    // beyond the largest bumper, even at the far end of a walk.
    if (std::abs(frame.origin.z-focus.z)<2.3f && len2(frame.origin.xy()-focus.xy())<3.5f*3.5f) return;
    const float ground=frame.origin.z;
    frame.origin.z+=site.finish;
    frame.x*=scale;
    frame.y*=scale;
    frame.z*=scale;
    // Fit each planted boot and its shadow to the paving, keeping the
    // torso upright. The ankle then drives the existing two-link leg.
    auto footing=[&](V2 foot,float yaw) {
        if (!onGround) return pose({foot,0},yaw);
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
            z=(city.landHeight(frame.point({center,0}).xy(),&grade)-ground)/scale;
            const V2 local{dot(grade,frame.x.xy())/scale,dot(grade,frame.y.xy())/scale};
            slope={dot(local,forward),dot(local,across)};
        }
        z-=.05f*slope.x;
        // The forward boot on the hatch side straddles a 3 mm landing
        // lip. Add that rise to the grade while keeping the heel planted.
        if (foot.x>0 && foot.y*site.counterSide<0) {
            const float rise=.003f/(.28f*scale);
            z+=.09f*rise;
            slope.x+=rise;
        }
        return pose({foot,z},yaw,std::atan(slope.x),-std::atan(slope.y));
    };
    Geo g=world.local(frame);
    const float sway=std::sin(Tau*cycle);
    const float swing=pace*std::cos(Tau*(cycle-.02f));
    // Load one hip while waiting, then unwind the shoulders into the stride.
    const float stance=(site.seed&1) ? -1.f : 1.f;
    const float shift=lerp(.042f*stance+.012f*float(std::sin(clock*.49)),-.029f*sway,pace);
    // Check the gauge while stopped, or hitch a heavy basket higher in
    // both hands. Give each motion a hold and a slower return.
    const float beat=float(std::abs(std::remainder(clock,reading ? 10.9 : 8.3)));
    float lift=(1-smooth(reading ? 1.67f : .36f,reading ? 2.83f : 1.41f,beat))*(1-.76f*pace);
    // As the ticket or gauge comes down, turn towards the standing passenger.
    const float glanceUp=seated && reading ? 1-lift : 0;
    float turn=-.39f*stance*glanceUp;
    if (action==Shift::Gauge && site.run) {
        // Inspect the dial at each turnaround. At Breakwater sight along
        // the linkage toward the wheel or the gate as the dial comes down.
        const float stopped=sat(dot(frame.x.xy(),dir(site.yaw))/scale);
        lift=stopped*(.6f+.4f*breath);
        if (site.zone==Zone::Breakwater)
            turn=std::copysign(stopped*(1-lift),frame.origin.y-site.anchor.y);
    }
    const V3 hips=seated ? V3{0,0,site.seatHeight+.1f} :
                  V3{-.016f*(1-pace),shift,.955f-.052f*swing*swing+.003f*breath};
    const float twist=busy ? .05f*glance-.045f*swing+.46f*turn : lerp(-.14f*stance,-.112f*swing,pace)+.044f*glance;
    const float lean=asleep ? -.32f-.023f*breath : reading ? -.12f+.045f*lift :
                     busy && !suitcase ? .014f+.05f*lift : -.039f-.041f*pace-(phone ? .1f : 0);
    Geo chest=g.local(hips,twist,lean,seated ? .09f : -1.36f*shift-(suitcase ? .069f : 0));
    coat(chest,lod,shell,trim,raincoat || suitcase,pack,workwear);
    const Mat hand=courier || labor ? leather : skin;
    for (float s:{-1.f,1.f}) {
        const bool tucked=!site.run && s<0 && (phone || smoke || (site.seed&4));
        if (seated) seatedLeg(g,lod,hips,s,breath,cloth);
        else leg(g,lod,hips,s,cycle,pace,stance,pivot,cloth,courier ? tape : leather,footing);
        if (!busy) armAndHand(chest,lod,s,-s*swing+.041f*breath+.12f*s*stance*(1-pace),breath,draw,
                              shell,trim,hand,phone && s>0,smoke && s>0,tucked);
    }
    if (busy) carry(chest,lod,action,lift+.28f*glanceUp,swing,breath,shell,trim,hand);
    const float attention=asleep || phone ? 1.f : reading ? lift : busy && !suitcase ? lift*.57f : 0;
    const float down=lerp(-.035f,-.565f,attention)+.042f*breath+.33f*glanceUp;
    const float look=phone ? .157f : lerp(glance*.287f+.105f*stance*(1-pace),.124f,std::max(draw,attention));
    head(chest.local({.052f+.038f*attention,0,.697f},look+.78f*turn,down,asleep ? .23f : .035f*glance),
         lod,skin,hair,trim,style);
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
        submit({base.point({18.12f,30.8f,-.26f}),lot.yaw+2.29f,0,seed,lot.zone,true,Shift::Ticket});
        submit({base.point({22.6f,17.8f,-.26f}),lot.yaw,20,mixBits(seed),lot.zone,true,Shift::Case});
        return;
    }
    if (lot.landmark==Landmark::Market) {
        // Pass the gate west of the flood board, leaving the porter at the shutter.
        submit({base.point({15.7f,8.6f,-.26f}),lot.yaw,14,mixBits(seed),lot.zone,true,Shift::Returns});
        submit({base.point({12.28f,-14.72f,-.26f}),lot.yaw+.66f,0,seed,lot.zone,true,Shift::Catch});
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
        // Fathomfold and Shift pickup use the same lease in NSShops.
        // Keep the exchange on the reserved walk beside the entrance.
        const bool laundry=lot.zone==Zone::Northline && mixBits(lot.seed^0x9d505u)%5==0;
        if (friends) {
            submit({strip.point({0,-.62f,0}),lot.yaw+1.26f,0,mixBits(seed+1),lot.zone,true,
                    laundry ? Shift::Linen : Shift::Idle});
            submit({strip.point({0,.62f,0}),lot.yaw-1.44f,0,mixBits(seed+2),lot.zone,true,
                    laundry ? Shift::Ticket : Shift::Idle});
        } else {
            auto task=Shift::Idle;
            if (laundry) task=span ? Shift::Linen : Shift::Ticket;
            else if (span && seed%4==0) {
                if (market) task=Shift::Catch;
                if (lot.zone==Zone::Kiln) task=Shift::Returns;
                if (lot.zone==Zone::Northline || lot.zone==Zone::WestQuay) task=Shift::Case;
            }
            submit({strip.origin,lot.yaw+(span ? 0 : rng.range(-1.25f,1.25f)),span,seed,lot.zone,true,task});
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

// These walks fit inside the existing landmark setbacks. Keep them out of
// the initial yard packing pass so they cannot move a driveway or building.
void nightShift(const Lot& lot,auto& submit) {
    const V3 p=lot.base-Up*.26f;
    auto place=[&](V3 offset,float yaw,float run,Shift::Task action,unsigned index=0) {
        submit({p+offset,yaw,run,mixBits(lot.seed+index),lot.zone,action!=Shift::Nap,action});
    };
    switch (lot.landmark) {
    case Landmark::Station:
        // The laundry counter sits against glass. Serve from its open
        // end, opposite a passenger with a paper claim slip.
        place({35.39f,14.42f,0},-.79f,0,Shift::Linen);
        place({36.77f,13.06f,0},2.47f,0,Shift::Ticket,1);
        place({44,-12,0},0,14,Shift::Case,2);
        // Third seat in the centre hall, under the fanlight awning.
        place({34.16f,-12.495f,.26f},0,0,Shift::Nap,3);
        break;
    case Landmark::Market:
        place({-11.8f,-18,0},-Pi*.5f,7,Shift::Catch);
        break;
    case Landmark::TwinCrown:
        place({-15,37,0},Pi*.5f,8,Shift::Case);
        break;
    case Landmark::Radar:
        place({0,-27.5f,0},0,15,Shift::Gauge);
        break;
    case Landmark::Laboratory:
        place({24,33,0},Pi*.5f,10,Shift::Gauge);
        break;
    default:
        // The wash drum at the south end of the Kiln Coast shed.
        if (lot.zone==Zone::Kiln && lot.seed==0x63935ae5u)
            place({-22,-26,0},Pi,9,Shift::Returns);
        break;
    }
}

// Yard fixtures belong to the cell of the yard, even across a tile seam.
// Use the installed equipment after packing so no worker moves a driveway.
void yardShift(const Cell& cell,const Footprint& fixture,V3 focus,float radius,auto& submit) {
    const bool cabinet=fixture.size.x==.54f && fixture.size.y>=1.12f && fixture.size.y<=1.64f &&
                       fixture.height>=1.38f && fixture.height<=2.12f;
    const bool power=fixture.size.x==1.62f && fixture.size.y==3.28f && fixture.height==1.81f;
    const bool locker=fixture.size.x==.88f && fixture.size.y==2.68f && fixture.height==2.22f;
    const bool counter=fixture.size.x==1.56f && fixture.size.y==2.78f && fixture.height==2.48f;
    if (!(cabinet || power || locker || counter) || len2(fixture.base-focus)>(radius+2)*(radius+2)) return;
    const auto use=cabinet ? Lot::Use::Alley : power ? Lot::Use::Loading : Lot::Use::Court;
    for (const Lot& yard:cell.yards) {
        if (yard.use!=use) continue;
        const V2 delta=fixture.base.xy()-yard.base.xy();
        if (len2(delta)>.25f*len2(yard.size)) continue;
        const V2 front=dir(yard.yaw);
        const float x=dot(front,delta),y=cross(front,delta);
        if (std::abs(x)>yard.size.x*.5f || std::abs(y)>yard.size.y*.5f) continue;

        const Zone zone=yard.zone;
        const bool port=zone==Zone::WestQuay || zone==Zone::Kiln;
        if (yard.seed%(power || (port && cabinet) ? 2 : 3)) return;
        const unsigned seed=mixBits(yard.seed);
        // The yard owns the finished pad even if its equipment crosses a
        // cell edge. Keep the placement anchor independent of the finish.
        const bool raised=cell.onPromenade(yard.base.xy());
        const float finish=raised ? (locker ? .012f : counter ? .009f : .006f) : 0.f;
        if (cabinet) {
            // Stand off the end of the cabinet, inside its service strip.
            // The other end of the alley holds the rail and parked equipment.
            const float side=y>0 ? 1.f : -1.f;
            const float end=x>0 ? 1.f : -1.f;
            const V3 p=fixture.base-V3{front*(end*(fixture.size.y*.5f+.82f))+right(front)*(.05f*side),0};
            auto task=Shift::Idle;
            if (zone==Zone::Lantern) task=Shift::Returns;
            else if (fixture.height==2.12f || (zone==Zone::WestQuay && (seed&4))) task=Shift::Ticket;
            else if (zone==Zone::Kiln && (seed&4)) task=Shift::Returns;
            else if (seed&2) task=Shift::Gauge;
            submit({p,yard.yaw+(end<0 ? Pi : 0.f)-end*side*.19f,0,seed,zone,!raised,task,finish});
            return;
        }
        const Frame bay=pose(fixture.base,fixture.yaw);
        if (power) {
            // Read the pack at the indicator end, clear of the truck approach.
            submit({bay.point({1.46f,.94f,0}),fixture.yaw+Pi-.16f,0,seed,zone,!raised,Shift::Gauge,finish});
            return;
        }
        // Face the ticket slot or the open half of the serving hatch.
        // Keep the full central four metres free for through traffic.
        const float hand=seed&8 ? 1.f : -1.f;
        const V3 p=bay.point(locker ? V3{1.21f,.29f*hand,0} : V3{1.75f,.54f*hand,0});
        if (std::abs(cross(front,p.xy()-yard.base.xy()))<2.48f) return;
        const auto task=locker ? (zone==Zone::Northline && (seed&4) ? Shift::Linen : Shift::Ticket) :
                        zone==Zone::Lantern ? Shift::Catch : Shift::Idle;
        submit({p,fixture.yaw+Pi+hand*(locker ? .4f : .68f),0,seed,zone,!raised,task,finish,
                raised && counter ? hand : 0.f});
        return;
    }
}

unsigned stopSeed(V3 p) {
    return mixBits(unsigned(std::lround((p.x+4000)*16)) ^ (unsigned(std::lround((p.y+4000)*16))<<16));
}

// The garden seats sit on the finished forecourt slabs, including those
// raised with the block. Work inside the reserved strip between planters.
void forecourt(const Footprint& seat,auto& submit) {
    const Zone zone=zoneAt(seat.base.xy());
    const unsigned seed=stopSeed(seat.base);
    // Leave the station approaches to the passengers in Fanlight Hall.
    if (zone==Zone::Northline && seat.base.z<6) return;
    if (seed%5==0 || (zone==Zone::Crown && !(seed&1))) return;
    const Frame bay=pose(seat.base,seat.yaw);
    const float side=seed&1 ? 1.f : -1.f; // Opposite the loaded hip in worker.
    const bool lab=zone==Zone::Helix;
    if (seed%3==2 || (zone==Zone::Crown && seed%5==4)) {
        // Pacing along the seat wall, turning out towards the court.
        submit({bay.point({0,-1.48f,0}),seat.yaw-Pi*.5f,6,seed,zone,false,
                lab ? Shift::Gauge : Shift::Case});
        return;
    }
    // Turn in to compare a reading, or check a ticket with a companion.
    const float facing=seat.yaw-Pi*.5f;
    submit({bay.point({-.46f*side,-.18f,0}),facing+.28f*side,0,seed,zone,false,
            lab ? Shift::Gauge : Shift::Ticket,0,0,.48f});
    if (seed%3==1)
        submit({bay.point({.55f*side,-1.43f,0}),facing+Pi+.72f*side,0,mixBits(seed),zone,false,
                lab ? Shift::Ticket : zone==Zone::Northline ? Shift::Linen : Shift::Case});
}

// People stroll along both sides of the ways through the blocks.
void passersby(const Lot& lane,auto& submit) {
    if (lane.use!=Lot::Use::Alley || lane.size.y<6 || lane.size.x<14) return;
    const Frame way=pose(lane.base,lane.yaw);
    for (float side:{-1.f,1.f}) {
        const unsigned seed=mixBits(lane.seed+(side>0));
        if (seed%4==0) continue;
        const auto task=seed%7==1 ? Shift::Case : lane.zone==Zone::Kiln && seed%7==2 ? Shift::Returns : Shift::Idle;
        submit({way.point({0,side*(lane.size.y*.5f-.85f),0}),lane.yaw+Pi*.5f,std::min(24.f,lane.size.x-4),seed,lane.zone,false,task,.008f});
    }
}

// Only after packing, use the ground beside the market power cabinets.
// Keep the east end of Lantern Road clear for the Ballast Cut approach.
void marketShift(const Footprint& fixture,auto& submit) {
    if (fixture.base.x>=-1050 || zoneAt(fixture.base.xy())!=Zone::Lantern) return;
    const unsigned seed=stopSeed(fixture.base);
    if (seed%5==0) return;
    const Frame bay=pose(fixture.base,fixture.yaw);
    submit({bay.point({1.48f,-.09f,0}),fixture.yaw-Pi+.49f,0,seed,Zone::Lantern,true,Shift::Gauge});
}

void passengers(const Footprint& stop,auto& submit,const City* city=nullptr) {
    // Use the actual shelter footprint recorded by NSStreetProps, so a
    // skipped bay never leaves a queue standing on a bare curb.
    if (stop.size.x!=4.78f || stop.size.y!=1.36f || stop.height!=2.52f) return;
    const unsigned seed=stopSeed(stop.base);
    const Zone zone=zoneAt(stop.base.xy());
    const Frame bay=pose(stop.base,stop.yaw);
    if (seed%5==0) {
        // Beyond the garage, queue at the open end of the east Slip 1
        // shelter. Leave the boarding strip and validator free.
        if (!city || stop.base.x<-990 || zone!=Zone::WestQuay) return;
        const Hit hit=city->sample(stop.base);
        if (!hit.valid() || city->roads[hit.road].name!="Ferry Street") return;
        submit({bay.point({3.28f,-.12f,0}),stop.yaw+2.94f,0,seed,zone,true,Shift::Ticket});
        submit({bay.point({4.69f,.08f,0}),stop.yaw-2.61f,0,mixBits(seed),zone,true,Shift::Case});
        return;
    }
    // Between the bench and the fare reader, then beyond the timetable.
    submit({bay.point({1.02f,-.08f,0}),stop.yaw-1.94f,0,seed,zone,true,
            seed%3==0 ? Shift::Ticket : Shift::Idle});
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
            for (const Footprint& fixture:cell->second.fixtures) {
                passengers(fixture,submit,detail<2 ? &city : nullptr);
                if (detail>=2) continue;
                if (fixture.size.x==8.4f && fixture.size.y==1.02f && fixture.height==.54f)
                    forecourt(fixture,submit);
                else if (fixture.size.x==1.24f && fixture.size.y==.74f && fixture.height==2.43f)
                    marketShift(fixture,submit);
                else yardShift(cell->second,fixture,focus,radius,submit);
            }
            for (const Lot& yard:cell->second.yards) passersby(yard,submit);
            for (int id:cell->second.lots) {
                const Lot& lot=city.lots[id];
                if (len2(lot.base-focus)>=reach*reach) continue;
                if (detail<2 && (lot.landmark!=Landmark::None || lot.zone==Zone::Kiln)) nightShift(lot,submit);
                const float range2=count==limit ? nearby[limit-1].distance2 : radius*radius;
                frontage(city,lot,focus,range2,submit);
            }
        }
    }
    // The full basket and both grips fit in the same 1400-triangle
    // allowance as the courier. Keep reduced figures within 404 each.
    for (int i=0;i<count;++i) {
        const float d2=nearby[i].distance2;
        const int lod=!detail && i<2 && d2<30*30 ? 0 : detail<2 && d2<52*52 ? 1 : 2;
        worker({out},city,nearby[i],time,lod,focus);
    }
}

} // namespace night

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
};

void tailor(Geo g,int sides,std::initializer_list<Seam> cut) {
    const int count=int(cut.size());
    const Seam* rows=cut.begin();
    for (int i=0;i<sides;++i) {
        V2 d=dir(Tau*i/sides);
        V2 r{d.x*(1+.32f*d.y*d.y),d.y*(1+.32f*d.x*d.x)};
        auto point=[&](int j) {
            return rows[j].center+V3{rows[j].depth*r.x,rows[j].width*r.y,0};
        };
        for (int j=0;j<count;++j) {
            const Seam& s=rows[j];
            V3 rise=point(std::min(j+1,count-1))-point(std::max(0,j-1));
            V3 n=cross({-d.y*s.depth,d.x*s.width,0},rise);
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
        tailor(g,8,{{{.054f,0,0},.147f,.063f,sole},{{.054f,0,.033f},.151f,.065f,trim},
                    {{.054f,0,.044f},.148f,.064f,leather},{{.048f,0,.091f},.142f,.063f,leather},
                    {{-.007f,0,.139f},.084f,.061f,leather},{{-.008f,0,.19f},.076f,.065f,knit}});
        g.box({-.084f,0,.167f},{.017f,.028f,.073f},trim);
    } else if (lod==1) {
        tailor(g,5,{{{.051f,0,0},.167f,.068f,sole},{{.05f,0,.083f},.157f,.068f,leather},
                    {{0,0,.174f},.081f,.064f,leather}});
    } else g.box({.054f,0,.06f},{.286f,.119f,.12f},leather);
}

void shadow(Geo g,V3 foot) {
    V3 center{foot.x+.04f,foot.y,.009f};
    const Mat shade{0x05040c,1,0,.84f*(1-sat(foot.z/.14f)),Surface::Shade};
    auto k=g.vertex(center,Up,{},shade);
    for (unsigned i=0;i<8;++i) {
        V2 d=dir(Tau*i/8);
        g.vertex(center+V3{.234f*d.x,.123f*d.y,0},Up,{},{0x05040c,1,0,0,Surface::Shade});
        g.face(k,k+1+i,k+1+(i+1)%8);
    }
}

// The supporting sole travels back exactly as fast as the body advances.
// The other leg clears the pavement, then reaches forward for heel strike.
void leg(Geo g,int lod,V3 pelvis,float side,float cycle,float pace,Mat cloth,Mat trim) {
    float t=cycle+(side>0 ? .5f : 0.f);
    t-=std::floor(t);
    float swing=sat((t-.54f)/.46f);
    float stride=.3294f-1.22f*t+1.22f*smooth(0,1,swing);
    float lift=std::sin(Pi*swing)*pace;
    V3 foot{lerp(.055f*side,stride,pace),side*lerp(.135f,.091f,pace),.124f*lift};
    const Frame shoe=pose(foot,side*.105f,-lift*(.36f-.37f*swing));
    boot(g.local(shoe),lod,trim);
    if (lod<2) shadow(g,foot);
    // Solve both links in body space. The knee folds forward even on a short stride.
    const V3 ankle=shoe.point({0,0,.104f});
    const V3 hip=pelvis+V3{0,.095f*side,0};
    const V3 axis=hip-ankle;
    const V3 bend=unit(V3{axis.z,0,-axis.x});
    const V3 knee=(hip+ankle)*.5f+bend*std::sqrt(std::max(0.f,.431f*.431f-.25f*len2(axis)));
    if (!lod) {
        tailor(g,6,{{ankle,.071f,.065f,knit},{lerp(ankle,knee,.28f),.084f,.079f,trim},
                    {lerp(ankle,knee,.35f),.087f,.081f,cloth},{lerp(ankle,knee,.56f),.089f,.086f,cloth},
                    {knee,.081f,.074f,cloth},{lerp(knee,hip,.58f),.11f,.09f,cloth},
                    {hip+Up*.04f,.121f,.099f,cloth}});
        V3 pocket=lerp(knee,hip,.54f)+V3{0,side*.086f,0};
        Geo flap=g.local(pocket,0,heading({hip.z-knee.z,knee.x-hip.x}));
        flap.box({},{.145f,.034f,.17f},{tint(cloth.color,.83f),.68f});
        flap.box({0,side*.014f,.057f},{.15f,.035f,.049f},cloth);
    } else if (lod==1) {
        tailor(g,5,{{ankle,.077f,.073f,cloth},{knee,.087f,.078f,cloth},
                    {lerp(knee,hip,.63f),.112f,.092f,cloth},{hip+Up*.05f,.122f,.097f,cloth}});
    } else {
        tailor(g,4,{{ankle,.084f,.076f,cloth},{knee,.091f,.083f,cloth},
                    {hip+Up*.05f,.135f,.114f,cloth}});
    }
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
        tailor(g,10,{{{.013f,0,-.128f},.094f,.078f,knit},{{.015f,0,-.099f},.127f,.106f,crown},
                    {{.01f,0,-.048f},.134f,.117f,visor},{{.004f,0,.039f},.135f,.116f,visor},
                    {{0,0,.065f},.127f,.115f,crown},{{-.018f,0,.125f},.093f,.091f,crown},
                    {{-.021f,0,.148f},.048f,.049f,crown}});
        for (float s:{-1.f,1.f})
            g.tube({-.013f,.104f*s,.025f},{-.013f,.122f*s,.025f},.032f,leather,6);
        g.box({-.126f,0,.033f},{.012f,.097f,.022f},tape);
        return;
    }
    tailor(g,10,{{{.055f,0,-.113f},.038f,.041f,skin},{{.019f,0,-.076f},.078f,.068f,skin},
                {{.007f,0,-.012f},.098f,.084f,skin},{{0,0,.059f},.103f,.083f,hair},
                {{-.012f,0,.089f},.078f,.067f,hair}});
    g.ellipsoid({-.051f,0,.003f},{.071f,.089f,.111f},hair,7,4);
    tailor(g,8,{{{0,0,.036f},.112f,.095f,crown},{{0,0,.066f},.116f,.101f,crown},
                {{-.012f,0,.118f},.088f,.077f,crown},{{-.021f,0,.137f},.048f,.046f,crown}});
    if (style==3) g.ellipsoid({-.11f,0,.071f},{.063f,.069f,.075f},hair,6,3);
    if (style==1) g.ellipsoid({.098f,0,.041f},{.079f,.094f,.012f},leather,6,2);
    for (float s:{-1.f,1.f}) {
        g.ellipsoid({.004f,s*.084f,-.018f},{.018f,.013f,.031f},skin,4,2);
        g.beam({.106f,s*.015f,.007f},{.091f,s*.056f,.014f},.009f,.011f,hair);
        g.beam({.105f,s*.018f,-.005f},{.093f,s*.049f,-.003f},.007f,.006f,knit);
    }
    const Mat warm{tint(skin.color,.83f),.63f};
    g.tri({.104f,0,.012f},{.102f,-.016f,-.042f},{.124f,0,-.033f},skin);
    g.tri({.104f,0,.012f},{.124f,0,-.033f},{.102f,.016f,-.042f},warm);
    g.tri({.102f,-.016f,-.042f},{.102f,.016f,-.042f},{.124f,0,-.033f},warm);
    g.beam({.101f,-.024f,-.064f},{.101f,.024f,-.064f},.006f,.008f,warm);
}

void coat(Geo g,int lod,Mat shell,Mat trim,bool longCoat,bool pack) {
    const float hem=longCoat ? -.139f : -.063f;
    const Mat lining{tint(shell.color,.68f),.71f};
    if (!lod) {
        tailor(g,8,{{{-.008f,0,hem},.166f,.22f,lining},{{0,0,hem+.042f},.158f,.211f,shell},
                    {{0,0,.123f},.128f,.174f,shell},{{.006f,0,.308f},.153f,.205f,shell},
                    {{0,0,.413f},.147f,.227f,tape},{{0,0,.437f},.142f,.229f,trim},
                    {{0,0,.505f},.121f,.219f,trim},{{0,0,.56f},.094f,.119f,knit}});
        g.beam({.16f,0,hem+.024f},{.131f,0,.123f},.014f,.01f,leather);
        g.beam({.131f,0,.123f},{.164f,0,.308f},.014f,.01f,leather);
        g.beam({.164f,0,.308f},{.129f,0,.507f},.014f,.01f,leather);
        g.box({.148f,-.083f,.361f},{.014f,.067f,.079f},leather);
        g.box({.157f,-.083f,.363f},{.01f,.048f,.049f},tape);
        // Folded hood, raised at the nape and tucked into the storm collar.
        tailor(g,8,{{{-.077f,0,.424f},.107f,.12f,lining},{{-.049f,0,.519f},.153f,.16f,shell},
                    {{-.033f,0,.597f},.145f,.132f,lining},{{-.036f,0,.617f},.113f,.111f,knit}});
    } else {
        tailor(g,lod==1 ? 6 : 4,{{{0,0,hem},.158f,.213f,shell},{{0,0,.155f},.139f,.183f,shell},
               {{0,0,.401f},.153f,.235f,tape},
               {{0,0,.427f},.154f,.241f,trim},{{-.009f,0,.507f},.129f,.222f,knit},
               {{0,0,.619f},.118f,.112f,knit}});
    }
    if (!pack) return;
    if (!lod) {
        tailor(g,6,{{{-.184f,0,.079f},.065f,.127f,leather},{{-.207f,0,.135f},.087f,.147f,lining},
                    {{-.207f,0,.361f},.092f,.148f,tape},{{-.207f,0,.389f},.092f,.148f,trim},
                    {{-.184f,0,.478f},.065f,.129f,trim}});
        for (float side:{-1.f,1.f}) {
            g.beam({-.184f,side*.109f,.428f},{0,side*.138f,.549f},.045f,.036f,leather);
            g.beam({0,side*.138f,.549f},{.138f,side*.121f,.346f},.045f,.024f,leather);
            g.beam({.138f,side*.121f,.346f},{.023f,side*.182f,.157f},.04f,.021f,leather);
        }
    } else g.box({-.195f,0,.282f},{.183f,.274f,.383f},lining);
}

void sleeve(Geo g,int lod,V3 shoulder,V3 elbow,V3 wrist,Mat shell,Mat trim,bool bent) {
    // A raised hand can double back past the elbow. Give each half of
    // the sleeve its own axis and let the padded elbow cover the joint.
    if (bent) {
        const int n=lod ? 4 : 6;
        const V3 cuff=lerp(wrist,elbow,.2f);
        g.cone(elbow,shoulder,.074f,.09f,shell,n,false);
        g.ellipsoid(shoulder,{.091f,.084f,.084f},trim,n,lod ? 2 : 3);
        g.ellipsoid(elbow,{.077f,.074f,.076f},shell,n,lod ? 2 : 3);
        g.cone(elbow,cuff,.075f,.061f,shell,n,false);
        g.cone(cuff,wrist,.061f,.048f,lod ? knit : tape,n);
        return;
    }
    V3 axis=unit(shoulder-wrist);
    V3 lateral=unit(cross(axis,V3{1,0,0}),V3{0,1,0});
    Frame cut{{},cross(lateral,axis),lateral,axis};
    auto local=[&](V3 p) {return V3{dot(p,cut.x),dot(p,cut.y),dot(p,cut.z)};};
    Geo arm=g.local(cut);
    V3 a=local(wrist),b=local(elbow),c=local(shoulder);
    if (!lod) {
        tailor(arm,6,{{a,.05f,.049f,knit},{lerp(a,b,.17f),.057f,.054f,tape},
                     {lerp(a,b,.26f),.063f,.059f,shell},{lerp(a,b,.63f),.076f,.071f,shell},
                     {b,.074f,.071f,shell},{lerp(b,c,.69f),.092f,.085f,trim},
                     {c,.087f,.08f,trim},{c+Up*.06f,.051f,.046f,trim}});
    } else {
        tailor(arm,lod==1 ? 5 : 4,{{a,.058f,.054f,shell},{b,.078f,.071f,shell},
               {c,.089f,.081f,trim},{c+Up*.057f,.051f,.049f,trim}});
    }
}

void armAndHand(Geo g,int lod,float side,float swing,float breath,float draw,
                Mat shell,Mat trim,Mat hand,bool phone,bool smoke) {
    V3 shoulder{.008f,.201f*side,.462f-.013f*side};
    V3 elbow{-.052f-.109f*swing,.258f*side,.169f+.027f*swing*swing};
    V3 wrist{.055f-.226f*swing,.244f*side,-.072f+.042f*swing*swing-.044f*swing};
    V3 palm=wrist+V3{.025f-.026f*swing,0,-.066f};
    if (phone) {
        elbow={.111f,.226f,.173f};
        wrist={.313f,.107f,.267f+breath*.013f};
        palm=wrist+V3{.05f,-.019f,.042f};
        if (lod<2) {
            Geo device=g.local(palm+V3{-.003f,-.039f,.052f},.17f,-.57f);
            device.box({0,0,0},{.015f,.078f,.155f},leather);
            device.quad({-.009f,-.032f,.066f},{-.009f,.032f,.066f},
                        {-.009f,.032f,-.066f},{-.009f,-.032f,-.066f},lit(0x91dafa,1.16f));
        }
    } else if (smoke) {
        elbow=lerp(V3{-.011f,.244f,.166f},V3{.216f,.182f,.276f},draw);
        const float angle=lerp(-.62f,1.62f,draw);
        wrist=elbow+V3{.254f*std::cos(angle),-.04f-.058f*draw,.254f*std::sin(angle)};
        palm=wrist+lerp(V3{.062f,0,-.026f},V3{-.014f,-.04f,.066f},draw);
        if (!lod) {
            V3 filter=palm+V3{-.016f,-.017f,.03f};
            V3 tip=filter+V3{.089f,.027f,-.027f};
            g.tube(filter,tip,.005f,{0xd1be99},4,false);
            g.ellipsoid(tip,{.007f,.006f,.006f},lit(0xff6a27,.74f+1.56f*draw),4,2);
        }
    }
    sleeve(g,lod,shoulder,elbow,wrist,shell,trim,phone || smoke);
    Geo fingers=g.local(palm,0,heading({-(palm-wrist).z,(palm-wrist).x}));
    fingers.ellipsoid({},{.046f,.034f,.089f},hand,lod ? 4 : 6,lod ? 2 : 3);
    if (!lod) fingers.ellipsoid({.031f,-side*.023f,.009f},{.024f,.019f,.043f},hand,4,2);
}

// The anchor and the entire walking strip belong to one frontage. Selection
// uses only the anchor so a step or a glance never reorders nearby people.
struct Shift {
    V3 anchor{};
    float yaw=0,run=0;
    unsigned seed=0;
    Zone zone{};
    float distance2=0;
};

void walk(Frame& frame,float& cycle,float& pace,double time,float run,float scale,Rng rng) {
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
    const float turn=smooth(duration,duration+1.1f,t)+smooth(float(half)-1.1f,float(half),t);
    frame=frame.compose(pose({},sign*Pi*.5f*(1-turn)));
    cycle=distance/(1.22f*scale);
    pace=smooth(0,ramp,std::min(t,remaining));
}

void worker(Geo world,const Shift& site,double time,int lod) {
    constexpr RGB jackets[]{0x344454,0x403844,0x266160,0x303441,0x71413c,0x484f40,0x365771};
    constexpr RGB shoulders[]{0xd17c35,0x889997,0x914333,0xb7bab2,0x397a85,0x4e5d77};
    constexpr RGB skins[]{0x8c5541,0xce9069,0xe0a981,0x754636,0xb2795c};
    constexpr RGB hairColors[]{0x211b20,0x46312a,0x221e1c,0x806453,0x463844};
    Rng rng{site.seed};
    const bool port=site.zone==Zone::WestQuay || site.zone==Zone::Kiln || site.zone==Zone::Breakwater;
    const int style=rng.index(port ? 5 : 8)%4;
    const bool phone=!site.run && rng.index(5)<2;
    const bool smoke=!site.run && !phone && style!=0 && rng.index(3)==0;
    const bool pack=site.run || rng.index(4)==0;
    const bool raincoat=!site.run && style!=0 && rng.index(3)==0;
    const Mat trim{port && style==0 ? 0xde9237u : shoulders[rng.index(6)],.34f,.07f,.063f};
    const Mat shell{jackets[rng.index(7)],raincoat ? .29f : .49f,.03f,.098f};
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
    if (site.run>0) walk(frame,cycle,pace,time,site.run,scale,rng);
    frame.x*=scale;
    frame.y*=scale;
    frame.z*=scale;
    Geo g=world.local(frame);
    const float sway=std::sin(Tau*cycle);
    const float swing=pace*std::cos(Tau*(cycle-.02f));
    const float shift=lerp(.031f*float(std::sin(clock*.49)),-.029f*sway,pace);
    const V3 hips{0,shift,.95f-.047f*swing*swing+.004f*breath};
    Geo chest=g.local(hips,-.11f*swing+.044f*glance,-.039f-.041f*pace-(phone ? .084f : 0),-shift);
    coat(chest,lod,shell,trim,raincoat,pack);
    for (float s:{-1.f,1.f}) {
        leg(g,lod,hips,s,cycle,pace,cloth,style==0 ? tape : leather);
        armAndHand(chest,lod,s,-s*swing+.041f*breath,breath,draw,shell,trim,
                   style==0 ? leather : skin,phone && s>0,smoke && s>0);
    }
    const float down=phone ? -.47f+.042f*breath : -.035f+.049f*breath;
    const float look=phone ? .157f : lerp(glance*.287f,.124f,draw);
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
    for (int y=cy-1;y<=cy+1;++y) for (int x=cx-1;x<=cx+1;++x) {
        const auto cell=city.cells.find(cellKey(x,y));
        if (cell==city.cells.end()) continue;
        for (int id:cell->second.lots) {
            const Lot& lot=city.lots[id];
            if (&lot==&owner) continue;
            V3 delta=lot.base-strip.origin;
            if (len2(delta.xy())>96*96) continue;
            V2 front=dir(lot.yaw);
            float c=std::abs(dot(front,strip.x.xy())),s=std::abs(dot(front,strip.y.xy()));
            if (std::abs(dot(delta,strip.x))<2.2f+.5f*(c*lot.size.x+s*lot.size.y) &&
                std::abs(dot(delta,strip.y))<2.2f+.5f*(run+s*lot.size.x+c*lot.size.y)) return false;
        }
    }
    return true;
}

// Collision allows even a full-size car up to edgeRadius(). The walking
// strips use the lower paving beyond that boundary, never the raised walk.
bool promenade(const City& city,const Lot& lot,Frame strip,float run) {
    Hit hit=city.sample(strip.origin);
    if (!hit.valid()) return false;
    const Road& road=city.roads[hit.road];
    if (road.kind!=Street::Avenue || road.deck!=Deck::Ground || road.oneWay ||
        hit.distance<road.edgeRadius()+.8f || dot(hit.p-strip.origin,strip.x)<hit.distance-.01f ||
        std::min(hit.s,road.length()-hit.s)<run*.5f+16.f) return false;
    int lastKey=-1;
    for (float side:{-1.f,1.f}) {
        const V3 end=strip.origin+strip.y*(run*.5f*side);
        if (terrainAt(end.xy())!=6) return false;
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
    return clearFrontages(city,lot,strip,run);
}

void frontage(const City& city,const Lot& lot,auto& submit) {
    const Frame base=pose(lot.base,lot.yaw);
    const unsigned seed=mixBits(lot.seed^0x3da27fb1u);
    // Foot ferry queue between the two guide rails, and a night porter
    // beneath the covered shutter opposite the Three Ladles counter.
    if (lot.landmark==Landmark::Ferry) {
        submit({base.point({18.12f,30.8f,-.26f}),lot.yaw+2.29f,0,seed,lot.zone});
        submit({base.point({16.59f,17.8f,-.26f}),lot.yaw-.47f,0,mixBits(seed),lot.zone});
        return;
    }
    if (lot.landmark==Landmark::Market) {
        submit({base.point({12.28f,-14.72f,-.26f}),lot.yaw+.66f,0,seed,lot.zone});
        return;
    }
    if (lot.landmark!=Landmark::None || lot.size.y<6 || lot.base.z!=6 || lot.zone==Zone::Highbank) return;
    Rng rng{mixBits(seed)};
    if (rng.index(100)>=(lot.zone==Zone::Lantern ? 16 : 44)) return;
    const float front=lot.size.x*.5f;
    const V3 start=base.point({front,0,0});
    if (start.x>-1200 && start.x<-990 && start.y>1094 && start.y<1204) return;
    for (const StorySite& site:stories())
        if (len2(site.p-start)<28*28) return;
    if (lot.size.y>=21 && rng.index(3)) {
        const float run=std::min(21.f,lot.size.y-9);
        Frame strip=base;
        strip.origin=base.point({front+2.22f,0,-.26f});
        if (promenade(city,lot,strip,run)) {
            submit({strip.origin,lot.yaw,run,seed,lot.zone});
            return;
        }
    }
    float door=entranceOffset(lot);
    if (terrainAt(base.point({front+1.3f,door,0}).xy())!=6) return;
    float offset=rng.range(.27f,.55f);
    if (rng.index(2)) offset=-offset;
    submit({base.point({front+.635f,door+offset,.317f}),lot.yaw+rng.range(-.78f,.78f),0,seed,lot.zone});
}

} // namespace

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
    if (city.garage.road>=0) {
        const Frame apron=pose(city.garage.p,city.garage.yaw);
        // At the lip of the co-op lift, then just past the westbound
        // shelter on Ferry Street. Its bench and boarding strip stay clear.
        const Frame lift=apron.compose(pose({12.49f,14.76f,.035f},radians(-52)));
        submit({lift.point({0,.52f,0}),city.garage.yaw-2.26f,0,814,Zone::WestQuay});
        submit({apron.point({28.3f,-16.08f,-.26f}),city.garage.yaw+1.03f,0,2068,Zone::WestQuay});
    }
    const float reach=radius+46;
    for (int y=cellCoord(focus.y-reach);y<=cellCoord(focus.y+reach);++y) {
        for (int x=cellCoord(focus.x-reach);x<=cellCoord(focus.x+reach);++x) {
            auto cell=city.cells.find(cellKey(x,y));
            if (cell==city.cells.end()) continue;
            for (int id:cell->second.lots) {
                const Lot& lot=city.lots[id];
                if (len2(lot.base-focus)<reach*reach) frontage(city,lot,submit);
            }
        }
    }
    // Closed cuts use 2 * rows * sides - 4 triangles. Including accessories,
    // allow 1400 per close figure and 404 per reduced figure, at most
    // 5224 on High or 1212 on Core. Both cuts share the same animation.
    for (int i=0;i<count;++i) {
        const float d2=nearby[i].distance2;
        const int lod=!detail && i<2 && d2<30*30 ? 0 : d2<52*52 ? 1 : 2;
        worker({out},nearby[i],time,lod);
    }
}

} // namespace night

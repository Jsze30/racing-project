#include "NSPlaces.h"
#include "NSPlanting.h"
#include "NSStreetside.h"
#include "NSWestside.h"

// The harbor side of Tidemark Drive: a walk with a rail along the quay wall, lawns and planting between it and the
// street, and every few hundred metres a low place where people are. Lawns and places are planted lots of their own
// variants, so the atlas, the survey and everything that looks for free land know them.
namespace night {
namespace {

using places::tableSet,places::lights,places::ropePyramid,places::springer,places::climbingTower,places::swings;

constexpr float Walk=2.4f;     // Free behind the sidewalk, where people pass.
constexpr float Reserve=10.2f; // Nothing solid stands closer to the asphalt. Lots keep 10.12 m from a long street.
constexpr float Quay=6.f;      // The walk along the water.
constexpr float Bay=12.5f;     // Two bays make a lawn between two ways through.
constexpr float Way=2.5f;      // Half of such a way.
constexpr float Rail=.62f;     // From the edge of the wall.
constexpr V2 Seawall[]{{-840,650},{-700,390},{-680,-290},{-400,-700},{430,-700},{730,-390},{730,420}};
constexpr float Gangways[]{-85,-260}; // Where the piers of the tugs land.
constexpr std::uint8_t Lawn=4,Cafe=5,Play=6,Kiosk=7,Jets=8,Steps=9,Boats=10,Stage=11,Grove=12; // Lot::variant

constexpr Mat iron{0x26363e,.39f,.58f,0,Surface::Metal};
constexpr Mat brushed{0xa1adae,.32f,.71f,0,Surface::Metal};
constexpr Mat timber{0xa8794c,.55f,0,.03f};
constexpr Mat cream{0xece4d2,.55f,0,.05f};
constexpr Mat dark{0x14191d,.72f};
constexpr Mat soil{0x4d3e30,.94f,0,0,Surface::Rock};

// Each shore keeps its own character: Lantern up to Bourse Road, Crown as far as the middle of the basin, then Helix.
struct Shore {Mat walk,path,edge,turf; RGB leaf,bloom,cloth,glow,trim;};
Zone shoreAt(V2 p) {return p.x>=0 ? Zone::Helix : p.y>-180 ? Zone::Lantern : Zone::Crown;}
Shore shoreOf(Zone zone) {
    const auto turf=[](RGB color) {Mat m=MownGrass; m.color=color; return m;};
    switch (zone) {
    case Zone::Lantern: return {planked(0xa07850),{0x7f7059,.93f,0,0,Surface::Rock},{0x7a5a3c,.7f},turf(0x465a30),0x6f9150,0xd8413c,0xaa3439,0xff9d5c,0x8f2f2c};
    case Zone::Helix: return {paved(Cover::Pavers,0xb9beb8,.5f),{0x777d78,.93f,0,0,Surface::Rock},{0xd2d7d2,.5f,0,0,Surface::Concrete},turf(0x43603a),0x74a07c,0xb79be0,0x16757e,0x5ff0e0,0x2b6f76};
    default: return {paved(Cover::Flags,0xb5afa0,.4f),{0x857962,.93f,0,0,Surface::Rock},{0xc9c1b0,.5f,0,0,Surface::Concrete},turf(0x3f5a30),0x5f8f5c,0xf0e3da,0x325349,0xffda96,0x24433b};
    }
}

struct Ground {
    Geo g; // In the coordinates of the city.
    const City& city;
    int detail;
    float above=0; // What lies on the grass keeps this much more height, or they flicker from afar.
    std::vector<Lamp>* lamps=nullptr; // What shines on the trees and seats of a lot, for places::bake.
    bool draws() const {return !g.mesh.fixturesOnly();}
    bool near() const {return draws() && !detail;}
    void shine(V2 p,float high,float reach,float power) const {if (lamps && draws()) lamps->push_back({{p,Shelf+high},0xffffff,reach,power});}
    Geo at(V2 p,float yaw=0) const {return g.local(V3{p,Shelf},yaw);}
    // The picture lies over the city, counted from close by to keep its coordinates small.
    void lay(std::array<V2,4> q,const Mat& m,float lift,float grain) const {
        lay(std::array<V3,4>{{{q[0],Shelf},{q[1],Shelf},{q[2],Shelf},{q[3],Shelf}}},m,lift,grain);
    }
    void lay(const std::array<V3,4>& q,const Mat& m,float lift,float grain) const {
        const V2 from{std::floor(q[0].x*.125f)*8,std::floor(q[0].y*.125f)*8};
        const auto uv=[&](V3 p) {return (p.xy()-from)*grain;};
        const auto on=[&](V3 p) {return p+Up*(lift+above);};
        Geo world=g;
        world.panel(on(q[0]),on(q[1]),on(q[2]),on(q[3]),m,uv(q[0]),uv(q[1]),uv(q[2]),uv(q[3]));
    }
    // A low edge of stone or wood.
    void kerb(V2 a,V2 b,const Mat& m,float rise=.11f,float width=.18f) const {
        if (!near() || len2(b-a)<.04f) return;
        const V2 side=right(unit(b-a))*(width*.5f);
        const V3 top=Up*(Shelf+rise),foot=Up*(Shelf-.02f);
        const auto on=[](V2 p,V3 z) {return V3{p,z.z};};
        const V2 repeat{len(b-a),width};
        Geo world=g;
        world.quad(on(a-side,top),on(b-side,top),on(b+side,top),on(a+side,top),m,repeat);
        world.quad(on(a-side,foot),on(b-side,foot),on(b-side,top),on(a-side,top),m,repeat);
        world.quad(on(b+side,foot),on(a+side,foot),on(a+side,top),on(b+side,top),m,repeat);
    }
    void tufts(V2 a,V2 b,Rng& rng,float each=1.1f) const {
        if (!near()) return;
        const int n=int(len(b-a)/each);
        for (int i=0;i<n;++i) clump(g,{lerp(a,b,(float(i)+rng.value())/float(n))+V2{rng.range(-.12f,.12f),rng.range(-.12f,.12f)},Shelf},rng.range(.11f,.26f),Picture::Tuft,rng,0);
    }
};

// A stretch of the street with the land between it and the water. Offsets count from the middle of the road.
struct Bank {
    const Road& road;
    float from=0,to=0;
    V2 out(float s) const {return right(unit(road.tangent(s).xy()));}
    V2 at(float s,float off) const {return road.at(s).xy()+out(s)*off;}
    float water(float s) const {
        const V2 p=road.at(s).xy(),d=out(s);
        float dry=road.halfWidth,wet=dry;
        while (wet<140 && !waterAt(p+d*wet)) {dry=wet; wet+=3;}
        if (wet>=140) return 140;
        for (int i=0;i<9;++i) {
            const float mid=(dry+wet)*.5f;
            (waterAt(p+d*mid) ? wet : dry)=mid;
        }
        return dry;
    }
};
bool tidemark(const Road& road) {return road.name=="Tidemark Drive" && road.deck==Deck::Ground;}
int bays(const Road& road) {return 2*std::max(1,int(std::lround((road.length()-24)/(2*Bay))));}
Bank bankOf(const Road& road,int i) {
    const float step=(road.length()-24)/float(bays(road));
    return {road,12+step*float(i),12+step*float(i+1)};
}
// Some gaps between two pairs of bays have a way to the water, 100 m and 125 m from one to the next.
bool wayAt(int bay) {const int gap=(bay+1)/2%9; return gap==1 || gap==5;}
// It swings to one side and back, more so where the park is deep.
float wayStation(const Bank& bank,float s,float off,int id) {
    const float from=bank.road.edgeRadius()+Walk,to=bank.water(s)-Quay,deep=std::max(1.f,to-from),t=sat((off-from)/deep);
    return s+std::min(8.f,deep*.15f)*(id%2 ? 1.f : -1.f)*std::sin(Pi*t)*(deep>45 ? std::cos(Pi*t)*1.3f : 1.f);
}
bool onWay(const Bank& bank,int bay,float s,float off,float margin) {
    for (int i=std::max(0,bay-2);i<=std::min(bays(bank.road)-1,bay+2);++i) {
        if (i%2 || !wayAt(i)) continue;
        const Bank other=bankOf(bank.road,i);
        if (std::abs(wayStation(other,other.from,off,i/2)-s)<margin) return true;
    }
    return false;
}
// Lamps stand every 12 m beside a way, on alternate sides.
V2 wayLamp(const Bank& bank,int bay,int i) {
    const float off=bank.road.halfWidth+Reserve+12*float(i);
    return bank.at(wayStation(bank,bank.from,off,bay/2)+(i%2 ? 2.1f : -2.1f),off);
}
// The park changes its character every 100 to 250 m.
enum class Stretch {Wood,Meadow,Blossom,Birches};
struct Character {Stretch kind; float heart;}; // Heart is 0 where one passes into the next.
Character characterAt(int road,float s) {
    const float t=s/170,u=t+.35f*std::sin(t*2.4f)+float(road%7)*.31f,part=u-std::floor(u);
    return {static_cast<Stretch>((int(u)+road)%4),smooth(0.f,.34f,part)*smooth(1.f,.66f,part)};
}
// A lawn remembers its street and which bay it is.
constexpr unsigned bayKey(int road,int i) {return unsigned(road)<<12|unsigned(i);}

// Light on the ground, over everything that is laid on the grass.
void spill(const Ground& p,const Geo& g,float radius,RGB color,float power,int sides) {
    if (p.draws() && p.detail<2) lightPool(g.local({0,0,.045f}),radius,color,power,p.detail ? 6 : sides);
}

void lamp(const Ground& p,V2 at,const Shore& k,Zone zone) {
    Geo g=p.at(at);
    if (g.fixture({.2f,.2f},3.6f,{},Fixture::Bench) || p.detail>=2) return;
    const Mat light=lit(k.glow,3.f);
    p.shine(at,3.1f,12,1.1f);
    spill(p,g,7,k.glow,.95f,14);
    if (p.detail) return g.cone({0,0,3.1f},{0,0,3.6f},.2f,.2f,light,3,false);
    if (zone==Zone::Helix) { // A plain blade with its light down one side.
        g.box({0,0,1.8f},{.10f,.24f,3.6f},cream);
        for (float s:{-1.f,1.f}) facePanel(g.local({},s>0 ? 0 : Pi),{.055f,0,2.3f},.09f,2.3f,light);
        return;
    }
    g.cone({},{0,0,.5f},.12f,.07f,iron,6,false);
    g.tube({0,0,.4f},{0,0,3.1f},.045f,iron,6,false);
    if (zone==Zone::Lantern) { // Paper on a bent arm.
        g.beam({0,0,3.1f},{.52f,0,3.42f},.05f,.05f,iron);
        g.cone({.5f,0,2.55f},{.5f,0,2.8f},.14f,.25f,light,8,false);
        g.cone({.5f,0,2.8f},{.5f,0,3.1f},.25f,.15f,light,8,false);
        g.tube({.5f,0,3.1f},{.5f,0,3.36f},.05f,dark,4,false);
        return;
    }
    g.cone({0,0,3.05f},{0,0,3.42f},.10f,.2f,light,6,false);
    g.cone({0,0,3.42f},{0,0,3.62f},.25f,.03f,iron,6,false);
}

void bench(const Ground& p,V2 at,float yaw,const Shore& k,unsigned seed) {
    Geo g=p.at(at,yaw);
    if (seed%3==0) person(g.local({.04f,seed%2 ? .55f : -.5f,0}),seed,true);
    if (seed%7==0) person(g.local({.04f,seed%2 ? -.2f : .3f,0}),seed>>3,true);
    seat(g,p.city,timber,lit(k.glow,1.6f),p.detail);
}

// A bed along the street, without anything solid in it.
void border(const Ground& p,V2 a,V2 b,const Shore& k,Zone zone,Rng rng) {
    if (!p.draws() || p.detail>=2 || len2(b-a)<4) return;
    const V2 along=unit(b-a),side=right(along)*.8f;
    const float length=len(b-a);
    p.lay({a-side,b-side,b+side,a+side},soil,.024f,.5f);
    p.kerb(a-side,b-side,k.edge,.16f);
    Geo bed=p.at((a+b)*.5f,heading(along));
    const Mat core{mixColor(k.leaf,0x18251a,.62f),.92f,0,.02f};
    if (zone==Zone::Crown) { // Clipped, with white flowers at its foot.
        bed.box({0,.28f,.30f},{length-.2f,p.detail ? .5f : .34f,p.detail ? .62f : .50f},core);
        if (p.detail) return;
        const int n=int(length/.8f);
        for (int i=0;i<n;++i) for (int face:{-1,0,1}) {
            const float x=(float(i)+.5f)*length/float(n)-length*.5f;
            plantSheet(bed,{x,.28f+.27f*float(face),-.04f},{x,.28f+.16f*float(face),face ? .64f : .70f},{(rng.index(2) ? .74f : -.74f),0,0},
                       Picture::Shrub+rng.index(2),tint(mixColor(k.leaf,0xffffff,.6f),rng.range(.88f,1.1f)));
        }
    } else if (p.detail) bed.box({0,0,.16f},{length-.4f,.8f,.32f},core);
    if (p.detail) return;
    const bool reeds=zone==Zone::Helix;
    const int n=int(length/(reeds ? .62f : .72f));
    for (int i=0;i<n;++i) {
        const float x=(float(i)+rng.value())*length/float(n)-length*.5f;
        if (reeds && i%5) clump(bed,{x,rng.range(-.5f,.6f),0},rng.range(.26f,.5f),Picture::Tuft,rng,0);
        else { // Flowers stand in drifts of one color.
            const float y=zone==Zone::Crown ? -.38f : rng.range(-.45f,.5f),h=rng.range(.3f,.46f);
            const RGB tone=mixColor(k.bloom,i/6%2 ? 0xffffff : 0xe6b04a,i/6%2 ? .45f : zone==Zone::Lantern ? .5f : .08f);
            const V2 turn=dir(rng.range(0,Pi));
            for (V2 across:{turn,right(turn)}) plantSheet(bed,{x,y,-.05f},{x,y,h},{across*(h*.62f),0},Picture::Bloom+rng.index(2),tone);
            if (zone==Zone::Lantern && i%4==0) clump(bed,{x+.2f,.35f,0},rng.range(.3f,.45f),Picture::Shrub,rng,0);
        }
    }
    if (reeds) facePanel(bed.local({0,-.89f,0},-Pi*.5f),{.012f,0,.08f},length-.4f,.05f,lit(k.glow,1.8f));
}

void plant(const Ground& p,V2 at,float height,const Shore& k,bool flowers,Rng rng,Crown form=Crown::Round) {
    const float turn=rng.range(0,Tau),shade=rng.range(.9f,1.12f);
    if (flowers || turn<Pi) { // A lamp in the grass shines up into every second crown, and into all blossom.
        p.shine(at+dir(turn)*1.1f,.3f,height*1.35f,1.1f);
        if (p.near()) spill(p,p.at(at),2.6f,k.glow,.8f,10);
    }
    parkTree(p.at(at,turn),height,Rng{rng.next()},p.detail,tint(k.leaf,shade),flowers,form);
    if (p.near()) for (int i=0;i<4;++i) clump(p.g,{at+dir(rng.range(0,Tau))*rng.range(.3f,.8f),Shelf},rng.range(.18f,.32f),Picture::Tuft,rng,0);
}

void lawn(const Ground& p,const Lot& lot) {
    const Bank bank=bankOf(p.city.roads[lot.seed>>12],int(lot.seed&4095));
    const Road& road=bank.road;
    const int index=int(lot.seed&4095);
    const V2 heart=lot.base.xy();
    const Zone zone=shoreAt(heart);
    const Shore k=shoreOf(zone);
    Rng rng{mixBits(lot.seed*2654435761u)},low{mixBits(lot.seed*40503u)}; // The second one only for what nobody can hit.
    const float middle=(bank.from+bank.to)*.5f,heartline=dot(heart-road.at(middle).xy(),bank.out(middle));
    const float kerbside=road.edgeRadius()+Walk,near=heartline-lot.size.x*.5f,far=heartline+lot.size.x*.5f; // In a bend it stands back.
    // Ways lie at the start of even bays and at the end of odd ones, half on each side.
    const bool way=wayAt(index);
    const float a=bank.from+(way && index%2==0 ? Way : 0),b=bank.to-(way && index%2 ? Way : 0);
    const float mid=(a+b)*.5f;
    const bool open=lot.height<8,deep=lot.size.x>17;
    const bool view=(index/4)%4==2; // Every 200 m two lawns leave the whole width to the water.
    const float bend=std::abs(cross(unit(road.tangent(bank.from).xy()),unit(road.tangent(bank.to).xy())));
    const int steps=bend<.01f || p.detail>=2 ? 1 : p.detail ? 2 : 4;
    const auto station=[&](float x,float y,int i) {return lerp(x,y,float(i)/float(steps));};
    const auto strip=[&](float s0,float s1,float t0,float t1,const Mat& m,float lift,float grain) {
        for (int i=0;i<steps;++i) {
            const float x=station(s0,s1,i),y=station(s0,s1,i+1);
            p.lay({bank.at(x,t0),bank.at(y,t0),bank.at(y,t1),bank.at(x,t1)},m,lift,grain);
        }
    };
    const Stretch stretch=characterAt(int(lot.seed>>12),mid).kind;
    const float rim=far-1.7f; // Behind it stand the benches of the walk.
    if (p.draws()) {
        if (p.detail<2) {
            strip(bank.from,bank.to,rim,far+.2f,k.path,.012f,.25f);
            // A path winds along the middle of a deep lawn, but not through a wood.
            if (deep && stretch!=Stretch::Wood) {
                const auto line=[&](float s) {return lerp(near+3.5f,rim-2.5f,.5f+.32f*std::sin(s*Tau/(4*Bay)));};
                for (int i=0;i<4;++i) {
                    const float x=lerp(a,b,float(i)/4),y=lerp(a,b,float(i+1)/4),u=line(x),v=line(y);
                    p.lay({bank.at(x,u-1.1f),bank.at(y,v-1.1f),bank.at(y,v+1.1f),bank.at(x,u+1.1f)},k.path,.028f,.25f);
                }
            }
        }
    }
    if (p.near()) {
        for (int i=0;i<steps;++i) {
            const float x=station(a,b,i),y=station(a,b,i+1);
            p.kerb(bank.at(x,rim),bank.at(y,rim),k.edge);
            p.tufts(bank.at(x,rim-.3f),bank.at(y,rim-.3f),low);
            p.tufts(bank.at(x,kerbside+2.1f),bank.at(y,kerbside+2.1f),low,1.6f);
        }
    }
    // Rows frame the water, and a driver looks under their crowns.
    const Rng grove{rng.next()};
    if (!open && !view && lot.size.x>6) {
        plant(p,bank.at(mid,near+1.4f),rng.range(7.8f,9.4f),k,false,grove,zone==Zone::Helix ? Crown::Birch : Crown::Round);
        if (deep && index%2) plant(p,bank.at(mid+rng.range(-2.f,2.f),rim-2.6f),rng.range(5.4f,7.f),k,zone!=Zone::Crown || index%4==1,Rng{rng.next()});
    } else if (!open && view && deep && index%4==1) plant(p,bank.at(mid,rim-4.f),rng.range(5.f,6.f),k,true,grove);
    // Loose groups stand in the middle, of the kind of their stretch, dense in some parts and thin in others.
    if (!open && lot.size.x>13 && (!view || stretch==Stretch::Wood)) {
        const bool dense=patchy(heart,46)>.42f;
        const int n=stretch==Stretch::Meadow ? int(rng.index(4)==0) : dense ? 2+rng.index(deep ? 4 : 2) : rng.index(2);
        const float room=std::max(0.f,lot.size.y*.5f-1.8f);
        std::vector<V3> grown;
        for (int i=0;i<n;++i) {
            const float s=mid+rng.range(-room,room),off=lerp(near+6.f,rim-5.f,(float(i)+rng.range(.1f,.9f))/float(n));
            const float tall=stretch==Stretch::Meadow ? rng.range(11.f,13.5f) : stretch==Stretch::Blossom ? rng.range(4.8f,7.f) : rng.range(7.f,12.5f);
            const Crown form=stretch==Stretch::Meadow ? Crown::Broad : stretch==Stretch::Blossom ? Crown::Round : stretch==Stretch::Birches ? (rng.index(4) ? Crown::Birch : Crown::Column) : rng.index(3) ? Crown::Round : Crown::Broad;
            const Rng leaves{rng.next()};
            const V3 branch{bank.at(s,off),Shelf+tall*.5f};
            if (onWay(bank,index,s,off,3.2f) || std::any_of(grown.begin(),grown.end(),[&](V3 other) {return len(branch.xy()-other.xy())<2.6f;})) continue;
            plant(p,bank.at(s,off),tall,k,stretch==Stretch::Blossom,leaves,form);
            if (!grown.empty() && index%2 && len(branch-grown.back())<22) places::lights(p.g,grown.back(),branch,.6f,int(len(branch-grown.back())/1.2f),zone==Zone::Lantern,k.glow,p.detail);
            grown.push_back(branch);
        }
    }
    // Shrubs stand in groups on the grass, soft to a car.
    if (p.draws() && p.detail<2 && lot.size.x>9 && (index%4==0 || index%4==3)) {
        const V2 at=bank.at(mid+low.range(-1.5f,1.5f),lerp(near,rim,low.range(.5f,.66f)));
        for (int i=0;i<(p.detail ? 2 : 4);++i) {
            const float r=low.range(.6f,1.05f);
            Geo{p.g.mesh}.leafCluster({at+dir(2.1f*float(i)+low.value())*(.4f+.5f*float(i)),Shelf+r*.5f},{r,r,r*.72f},0,i%2 ? k.leaf : mixColor(k.leaf,0x9aa858,.5f),Rng{low.next()},1,i==3);
        }
    }
    // The light of the lamps along the curved ways.
    for (int i=std::max(0,index-2);i<=std::min(bays(road)-1,index+2);++i) {
        if (i%2 || !wayAt(i)) continue;
        const Bank other=bankOf(road,i);
        for (int j=1;j<4;++j) p.shine(wayLamp(other,i,j),3.1f,12,1.1f);
    }
    const float side=index%2 ? b-.6f : a+.6f;
    if (way || index%2) {
        lamp(p,bank.at(side,near+.8f),k,zone);
        const float in=std::min(7.f,lot.size.x*.5f); // It lights the grass a driver looks at, wide and soft.
        spill(p,p.at(bank.at(side,near+in)),std::min(12.f,lot.size.x-in+5.5f),mixColor(k.glow,k.leaf,.5f),.8f,18);
    }
    if (deep && (way || index%2)) lamp(p,bank.at(side,rim-.7f),k,zone);
    const float face=heading(bank.out(mid));
    for (float shift:{-2.2f,2.2f}) if (index%2==(shift>0) || zone==Zone::Crown) bench(p,bank.at(mid+shift,far-1.05f),face,k,rng.next());
    if (index%4==1 && bend<.01f) collectionBin(p.at(bank.at(mid,far-1.05f),face+Pi),k.trim,p.detail);
    if (rng.index(3)==0) person(p.at(bank.at(mid+rng.range(-3.f,3.f),far-.1f),rng.range(0,Tau)),rng.next());
}

// ---- Places ----

// A rectangle beside the walk. X looks to the street, Y to the right of it, the water lies behind -h.x.
struct Place {
    Ground ground;
    Geo g;
    V2 h;
    Shore k;
    Zone zone;
    int detail;
    Rng rng;
    bool draws() const {return ground.draws();}
    bool near() const {return ground.near();}
    Geo at(V2 p,float yaw=0) const {return g.local(V3{p,0},yaw);}
    V2 world(V2 p) const {return g.frame.point({p,0}).xy();}
    void lay(V2 c,V2 half,const Mat& m,float lift,float grain=.25f) const {
        ground.lay({world(c-half),world(c+V2{half.x,-half.y}),world(c+half),world(c+V2{-half.x,half.y})},m,lift,grain);
    }
    void rim(V2 c,V2 half,const Mat& m,float rise=.11f) const {
        const V2 q[]{c-half,c+V2{half.x,-half.y},c+half,c+V2{-half.x,half.y}};
        for (int i=0;i<4;++i) ground.kerb(world(q[i]),world(q[(i+1)%4]),m,rise);
    }
    void disc(V2 c,float radius,const Mat& m,float lift) const {
        if (!draws() || detail>=2) return;
        at(c).cone({0,0,lift+ground.above},{0,0,lift+ground.above+.001f},radius,0,m,detail ? 10 : 28,false);
    }
    void stand(V2 p,float yaw,unsigned seed) const {person(at(p,yaw),seed);}
    void sit(V2 p,float yaw,unsigned seed) const {person(at(p,yaw),seed,true);}
};

// Letters that a driver reads from the street.
void sign(Geo g,std::string_view name,float width,float high,Mat ink) {
    g.text({},{0,-1,0},Up,name,std::min(high,width/(.62f*float(name.size()))),ink,.62f);
}

// A table with people at it.
void table(Place& p,V2 at,bool shade,int guests) {
    const unsigned seed=p.rng.next();
    for (int i=0;i<guests;++i) {
        const V2 d=dir(Tau*float(i)/3+.4f);
        p.sit(at+d*.66f,heading(-d),seed+unsigned(i)*7919u);
    }
    tableSet(p.at(at),{0xe4ded0,.5f},shade ? p.k.cloth : 0,p.k.glow,p.detail);
}

// Beds at both ends, planted like those along the street, and a tree in each.
void ends(Place& p) {
    for (float s:{-1.f,1.f}) {
        const V2 a{-p.h.x+.6f,s*(p.h.y-1.f)},b{p.h.x-.4f,s*(p.h.y-1.f)};
        border(p.ground,p.world(s>0 ? b : a),p.world(s>0 ? a : b),p.k,p.zone,Rng{p.rng.next()});
    }
}

// Glass under a wide thin roof, its long side open to a terrace.
void cafe(Place& p) {
    constexpr std::string_view names[]{"RED TIDE","EXCHANGE TERRACE","LOW WATER"};
    const std::string_view name=names[p.zone==Zone::Lantern ? 0 : p.zone==Zone::Crown ? 1 : 2];
    const float w=std::min(p.h.x*2-1.6f,13.f),d=5.4f,top=3.3f,y0=-p.h.y+3.2f+d*.5f;
    const Mat deck=p.zone==Zone::Helix ? p.k.path : planked(0x9c7650);
    if (p.draws()) p.lay({0,y0+d*.5f+7.5f},{p.h.x-.6f,7.5f},deck,.03f);
    p.rim({0,y0+d*.5f+7.5f},{p.h.x-.6f,7.5f},p.k.edge,.09f);
    Geo house=p.at({0,y0});
    house.roof({0,1,top+.2f},{w+2,d+3.4f,.4f});
    if (!house.fixture({w,d},top) && p.draws()) {
        const Mat frame{p.k.trim,.45f,.2f,.03f},light=lit(p.k.glow,2.6f);
        house.box({0,.9f,top+.14f},{w+1.8f,d+3.2f,.26f},frame);
        if (p.detail>=2) facePanel(house,{w*.5f,0,1.7f},d,2.6f,lit(0xffd3a0,.8f));
        else {
            Geo open=house.local({0,d*.5f,0},Pi*.5f);
            facePanel(open,{0,0,.22f},w,.44f,p.k.edge);
            open.interior({-.02f,0,1.86f},{0,-1,0},9,w-.3f,2.8f,2.4f);
            facePanel(house.local({0,-d*.5f,0},-Pi*.5f),{0,0,top*.5f},w,top,{0x6b5a48,.7f});
            for (float s:{-1.f,1.f}) {
                Geo end=house.local({s*w*.5f,0,0},s>0 ? 0 : Pi);
                facePanel(end,{0,0,.22f},d,.44f,p.k.edge);
                end.interior({-.02f,0,1.86f},{0,-1,0},10,d-.2f,2.8f,2.2f);
            }
            if (!p.detail) {
                for (int i=0;i<=5;++i) open.box({.03f,w*(float(i)/5-.5f),1.65f},{.1f,.09f,3.3f},frame);
                for (float s:{-1.f,1.f}) for (float x:{-1.f,0.f,1.f}) house.box({s*w*.5f,x*(d*.5f-.05f),1.65f},{.1f,.09f,3.3f},frame);
                for (float x:{-1.f,1.f}) house.tube({x*(w*.5f+.5f),d*.5f+1.9f,0},{x*(w*.5f+.5f),d*.5f+1.9f,top},.06f,brushed,6,false);
                facePanel(house.local({0,d*.5f+2.5f,0},Pi*.5f),{.01f,0,top+.14f},w+1.6f,.06f,light);
                for (int i=0;i<4;++i) facePanel(open,{.09f,-1.9f+1.2f*float(i),1.9f},.05f,.5f,light);
            }
            facePanel(house.local({w*.5f+.91f,.9f,0}),{0,0,top+.72f},d+2.6f,.92f,dark);
            facePanel(house.local({w*.5f+.86f,.9f,0},Pi),{0,0,top+.72f},d+2.6f,.92f,dark);
            sign(house.local({w*.5f+.93f,.9f,top+.72f}),name,d+2.2f,.7f,lit(p.k.glow,3.f));
        }
    }
    int guests=0;
    for (int i=0;i<3;++i) for (int j=0;j<4;++j) {
        const V2 at{lerp(-p.h.x+2.2f,p.h.x-2.2f,float(j)/3),y0+d*.5f+4.2f+3.9f*float(i)};
        if ((i+j)%2 && i) continue;
        table(p,at,(i+j)%3!=1,guests++%2 ? 1+p.rng.index(2) : p.rng.index(2));
    }
    for (int i=0;i<4 && !p.ground.g.mesh.fixturesOnly();++i) {
        const float x=lerp(-p.h.x+1.f,p.h.x-1.f,float(i)/3);
        lights(p.g,{x,y0+d*.5f+1.8f,3.2f},{x,y0+d*.5f+14.6f,3.5f},.5f,9,p.zone==Zone::Lantern,p.k.glow,p.detail);
    }
    for (float x:{-p.h.x+1.f,p.h.x-1.f}) {
        Geo post=p.at({x,y0+d*.5f+14.6f});
        if (!post.fixture({.14f,.14f},3.6f,{},Fixture::Bench) && p.detail<2) post.tube({},Up*3.6f,.06f,iron,5,false);
    }
    p.stand({p.h.x-1.5f,y0+d*.5f+1.5f},Pi*.8f,p.rng.next());
}

void play(Place& p) {
    constexpr RGB bright[]{0xe2543f,0x2f8fc4,0xf0b132,0x3fa56e};
    const auto soft=[&](V2 at,float r,int color) {
        p.disc(at,r,{tint(bright[color%4],.8f),.86f,0,.03f,Surface::Concrete},.026f);
        if (p.near()) p.disc(at+V2{r*.5f,r*.4f},r*.4f,{bright[(color+1)%4],.86f,0,.03f,Surface::Concrete},.031f);
    };
    const float y=p.h.y;
    if (p.draws()) p.lay({},{p.h.x-.3f,p.h.y-2.2f},p.k.turf,.018f,TurfGrain);
    p.rim({},{p.h.x-.3f,p.h.y-2.2f},p.k.edge);
    soft({0,-y*.62f},4.6f,0);
    soft({0,-y*.08f},4.2f,2);
    soft({0,y*.50f},5.6f,1);
    climbingTower(p.at({-1.5f,-y*.62f},.4f),bright[0],bright[2],p.k.glow,p.detail);
    ropePyramid(p.at({0,y*.50f}),bright[1],p.k.glow,p.detail,1.7f);
    swings(p.at({0,-y*.08f},Pi*.5f),bright[3],p.k.glow,p.detail);
    for (int i=0;i<3;++i) springer(p.at({-2.5f+2.5f*float(i),y*.50f+(i%2 ? 4.2f : -3.9f)},float(i)),bright[i],p.detail);
    const float back=-p.h.x+1.1f;
    for (float at:{-y*.32f,y*.2f}) {
        p.sit({back+.05f,at+.4f},0,p.rng.next());
        seat(p.at({back,at}),p.ground.city,timber,lit(p.k.glow,1.6f),p.detail);
    }
    for (int i=0;i<4;++i) p.stand({p.rng.range(-3.f,3.f),-y*.35f+float(i)*2.2f},p.rng.range(0,Tau),p.rng.next());
    ends(p);
}

void kiosk(Place& p) {
    const bool fish=p.zone==Zone::Lantern;
    constexpr float w=4.4f,d=2.8f,top=2.8f;
    if (p.draws()) p.lay({},{p.h.x-.3f,p.h.y-2.2f},p.k.path,.018f);
    p.rim({},{p.h.x-.3f,p.h.y-2.2f},p.k.edge,.06f);
    Geo hut=p.at({-p.h.x+3.2f,0});
    hut.roof({.6f,0,top+.1f},{d+1.6f,w+.6f,.3f});
    if (!hut.fixture({d,w},top) && p.draws()) {
        const Mat wall{RGB(fish ? 0x9c3a34 : p.zone==Zone::Helix ? 0xd9e6e2 : 0xe8c9c4),.55f,0,.05f},light=lit(p.k.glow,2.6f);
        hut.box({0,0,top*.5f},{d,w,top},wall);
        hut.box({0,0,top+.08f},{d+.5f,w+.5f,.16f},cream);
        if (p.detail<2) {
            facePanel(hut,{d*.5f+.01f,0,1.75f},w-.8f,1.25f,lit(0xffd9a4,1.7f));
            hut.box({d*.5f+.2f,0,1.02f},{.5f,w-.5f,.09f},timber);
            const int bands=p.detail ? 1 : 8;
            for (int i=0;i<bands;++i) { // Striped cloth over the hatch.
                const float a=-w*.5f+w*float(i)/float(bands),b=a+w/float(bands);
                hut.quad({d*.5f,a,2.75f},{d*.5f+1.3f,a,2.3f},{d*.5f+1.3f,b,2.3f},{d*.5f,b,2.75f},i%2 ? cream : Mat{p.k.cloth,.8f,0,.14f});
            }
            facePanel(hut,{d*.5f+.02f,0,top+.62f},w,.86f,dark);
            facePanel(hut.local({},Pi),{-d*.5f+.02f,0,top+.62f},w,.86f,dark);
            sign(hut.local({d*.5f+.04f,0,top+.62f}),fish ? "FRIED FISH" : "ICE CREAM",w-.4f,.62f,light);
            if (!p.detail && !fish) { // The cone on the roof.
                hut.cone({-.6f,0,top+.16f},{-.6f,0,top+1.4f},.03f,.36f,{0xd9a45c,.7f,0,.1f},8,false);
                hut.ellipsoid({-.6f,0,top+1.6f},{.42f,.42f,.40f},{0xf6dfe2,.5f,0,.25f},8,5);
            }
        }
    }
    for (int i=0;i<4;++i) p.stand({-p.h.x+6.0f+.9f*float(i),-.5f+.3f*float(i%2)},Pi,p.rng.next());
    for (int i=0;i<4;++i) table(p,{-p.h.x+4.4f+4.2f*float(i%2),(i<2 ? -1.f : 1.f)*(6.4f+2.f*float(i%2))},true,1+p.rng.index(2));
    ends(p);
}

// Water that jumps out of the paving, flat for anybody who drives across.
void jets(Place& p) {
    const Mat stone=p.zone==Zone::Crown ? Mat{0x8b8f8e,.3f,0,0,Surface::Concrete} : Mat{0x9fb1b0,.3f,0,0,Surface::Concrete};
    if (p.draws()) p.lay({},{p.h.x-.3f,p.h.y-2.2f},p.k.walk,.018f,1/6.f);
    p.disc({},7.4f,p.k.edge,.024f);
    p.disc({},7.0f,{0x3f5158,.08f,.1f,0,Surface::Concrete},.030f);
    p.disc({},2.6f,stone,.036f);
    if (p.draws()) {
        const auto spout=[&](float body) {return torn(mixColor(0xe6f4ff,p.k.glow,.18f),3.2f,.72f,body,2.62f);};
        const int n=p.detail>=2 ? 0 : p.detail ? 6 : 12;
        for (int i=-1;i<n;++i) {
            const float high=i<0 ? 3.1f : i%2 ? 1.2f : 1.9f;
            Geo jet=p.at(i<0 ? V2{} : dir(Tau*float(i)/float(n))*5.2f);
            sleeve(jet,std::array<std::pair<V2,Mat>,5>{{{{.05f,.03f},spout(1)},{{.09f,.7f*high},spout(.9f)},{{.2f,high},spout(.55f)},{{.34f,.8f*high},spout(.4f)},{{.5f,.05f},spout(.12f)}}},p.detail ? 4 : 8,{2,.6f});
            if (p.near()) spill(p.ground,jet,1.5f,p.k.glow,.9f,8);
        }
    }
    for (float s:{-1.f,1.f}) {
        for (float x:{-3.4f,0.f,3.4f}) {
            const V2 at{x,s*10.4f};
            if (x==0 || s>0) p.sit(at+V2{.3f,0},-s*Pi*.5f,p.rng.next());
            seat(p.at(at,-s*Pi*.5f),p.ground.city,timber,lit(p.k.glow,1.6f),p.detail);
        }
        plant(p.ground,p.world({-p.h.x+2.2f,s*13.2f}),6.2f,p.k,p.zone==Zone::Helix,Rng{p.rng.next()});
    }
    for (int i=0;i<5;++i) p.stand(dir(1.3f*float(i)+.4f)*8.6f,1.3f*float(i)+.4f+Pi,p.rng.next());
    ends(p);
}

// Broad steps that look at the harbor, with trees at their back.
void steps(Place& p) {
    constexpr int rows=4;
    constexpr float tread=1.15f,rise=.42f,width=20;
    if (p.draws()) p.lay({},{p.h.x-.3f,p.h.y-2.2f},p.k.walk,.018f,1/6.f);
    const float foot=-p.h.x+4.2f;
    for (int i=0;i<rows;++i) {
        const float x=foot+tread*float(i),high=rise*float(i+1);
        Geo step=p.at({x+tread*.5f,0},Pi); // Looks at the water.
        for (int j=0;j<4;++j) {
            const V3 on{x+.55f,-width*.5f+1.6f+5.3f*float(j)+p.rng.range(0,2.4f),high-Standing::SeatHeight};
            const unsigned seed=p.rng.next();
            if (seed%3) person(p.g.local(on,Pi),seed,true);
        }
        if (step.fixture({tread,width},high) || !p.draws()) continue;
        if (p.detail>=2) continue;
        step.quad({-tread*.5f,-width*.5f,high},{tread*.5f,-width*.5f,high},{tread*.5f,width*.5f,high},{-tread*.5f,width*.5f,high},timber,{tread/2,width/2});
        facePanel(step,{tread*.5f,0,high-rise*.5f},width,rise,p.k.edge);
        if (!p.detail) facePanel(step,{tread*.5f+.01f,0,high-.05f},width-.4f,.035f,lit(p.k.glow,1.6f));
        for (float s:{-1.f,1.f}) facePanel(step.local({},s*Pi*.5f),{width*.5f,0,high*.5f},tread,high,p.k.edge);
    }
    const float back=foot+tread*rows,high=rise*rows;
    if (p.draws()) {
        facePanel(p.at({back,0}),{0,0,high*.5f},width,high,p.k.edge);
        if (p.detail>=2) p.g.box({foot+tread*2,0,high*.4f},{tread*4,width,high*.8f},timber);
    }
    border(p.ground,p.world({back+1.f,width*.5f}),p.world({back+1.f,-width*.5f}),p.k,p.zone,Rng{p.rng.next()});
    for (float s:{-1.f,1.f}) plant(p.ground,p.world({back+2.f,s*(width*.5f+2.6f)}),6.8f,p.k,false,Rng{p.rng.next()});
    ends(p);
}

void boatHire(Place& p) {
    if (p.draws()) p.lay({},{p.h.x-.3f,p.h.y-2.2f},planked(0x9c7650),.02f);
    p.rim({},{p.h.x-.3f,p.h.y-2.2f},p.k.edge,.06f);
    constexpr RGB hulls[]{0xd8453a,0xf0b132,0x2f8fc4,0x3fa56e,0xe9e4d6};
    Geo hut=p.at({-p.h.x+3.4f,-6});
    if (!hut.fixture({4,5},2.7f) && p.draws()) {
        const Mat boards{RGB(p.zone==Zone::Lantern ? 0x8f2f2c : 0x2f5d6e),.65f,0,.04f},slate{0x3a4146,.6f,.2f};
        hut.box({0,0,1.3f},{4,5,2.6f},boards);
        for (float s:{-1.f,1.f}) hut.quad({s*2.4f,-2.8f,2.5f},{s*2.4f,2.8f,2.5f},{0,2.8f,3.7f},{0,-2.8f,3.7f},slate);
        if (p.detail<2) {
            for (float s:{-1.f,1.f}) hut.tri({-2*s,s*2.5f,2.6f},{2*s,s*2.5f,2.6f},{0,s*2.5f,3.6f},boards);
            facePanel(hut,{2.01f,1.1f,1.05f},1.5f,2.1f,cream);
            facePanel(hut,{2.01f,-1.1f,1.5f},1.6f,1.f,lit(0xffd9a4,1.6f));
            facePanel(hut.local({2.42f,0,2.92f}),{},5.2f,.72f,dark);
            sign(hut.local({2.44f,0,2.92f}),"BOAT HIRE",4.8f,.58f,lit(p.k.glow,2.8f));
        }
    }
    const auto canoe=[&](Geo g,RGB color) { // Upside down on its rack.
        constexpr Rib ribs[]{{-2.4f,.05f,.10f,.34f},{-1.4f,.30f,.36f,.26f},{0,.38f,.44f,.24f},{1.4f,.30f,.36f,.26f},{2.4f,.05f,.10f,.34f}};
        hull(g,ribs,-.14f,{color,.4f,.05f,.05f},{0x3b2f26,.8f});
    };
    for (int r=0;r<2;++r) {
        Geo rack=p.at({-p.h.x+3.4f+5.4f*float(r),3.6f+4.4f*float(r)});
        if (rack.fixture({4.2f,1.2f},1.9f,{},Fixture::Bench) || p.detail>=2) continue;
        for (float x:{-1.5f,1.5f}) {
            for (float y:{-.55f,.55f}) if (!p.detail) rack.box({x,y,.95f},{.09f,.09f,1.9f},timber);
            if (!p.detail) for (float z:{.35f,.95f,1.55f}) rack.box({x,0,z},{.08f,1.1f,.08f},timber);
        }
        for (int i=0;i<3;++i) canoe(rack.local({0,0,.55f+.6f*float(i)}),hulls[(i+2*r)%5]);
    }
    // Two rowing boats lie on the boards.
    for (int i=0;i<2;++i) {
        Geo boat=p.at({1.5f+1.6f*float(i),-1.2f-2.4f*float(i)},.5f+.3f*float(i));
        if (boat.fixture({3.6f,1.5f},.62f,{},Fixture::Bench) || p.detail>=2) continue;
        constexpr Rib ribs[]{{-1.8f,.42f,.58f,.50f},{-.6f,.58f,.76f,.48f},{.6f,.54f,.72f,.50f},{1.4f,.26f,.42f,.58f},{1.9f,.02f,.06f,.68f}};
        hull(boat,ribs,.04f,{RGB(i ? 0xe9e4d6 : 0x2f6f94),.45f},timber);
    }
    p.stand({-p.h.x+6.4f,-5},Pi,p.rng.next());
    p.stand({-p.h.x+7.1f,-5.8f},Pi,p.rng.next());
    p.stand({1.f,1.6f},.5f,p.rng.next());
    ends(p);
}

// Trees around an open middle with seats, for the deep part of the park.
void grove(Place& p) {
    const int n=3+p.rng.index(3);
    const float turn=p.rng.range(0,Tau);
    for (int i=0;i<n;++i) {
        const V2 d=dir(turn+Tau*float(i)/float(n)+p.rng.range(-.35f,.35f)),at{d.x*(p.h.x-2.4f),d.y*(p.h.y-2.4f)};
        plant(p.ground,p.world(at*p.rng.range(.88f,1.f)),p.rng.range(6.f,11.f),p.k,p.rng.index(4)==0,Rng{p.rng.next()},Crown(p.rng.index(4)));
    }
    lamp(p.ground,p.world({}),p.k,p.zone);
    const int kind=p.rng.index(4);
    if (kind==0) { // A picnic, tables on the grass.
        for (float s:{-1.f,1.f}) table(p,{s*.8f,s*1.9f},p.rng.index(2)==0,1+p.rng.index(3));
    } else if (kind<3) {
        for (int i=0;i<2+p.rng.index(2);++i) {
            const V2 d=dir(turn+.8f+2.1f*float(i));
            bench(p.ground,p.world(d*2.9f),heading(p.g.frame.x.xy())+heading(d*-1.f),p.k,p.rng.next());
        }
    }
    const int people=p.rng.index(5);
    for (int i=0;i<people;++i) p.stand(dir(turn+1.7f+1.3f*float(i))*p.rng.range(4.2f,5.2f),p.rng.range(0,Tau),p.rng.next());
    if (!p.near()) return;
    for (int i=0;i<14;++i) {
        const V2 at{p.rng.range(-p.h.x+.6f,p.h.x-.6f),p.rng.range(-p.h.y+.6f,p.h.y-.6f)};
        if (len(at)>5.6f) clump(p.g,{at,0},p.rng.range(.2f,.5f),i%4 ? Picture::Tuft : Picture::Shrub,p.rng,0);
    }
}

// A low platform under a shell, benches before it.
void stage(Place& p) {
    if (p.draws()) p.lay({},{p.h.x-.3f,p.h.y-2.2f},p.k.path,.018f);
    const float y0=-p.h.y+6.6f;
    Geo g=p.at({0,y0},Pi*.5f); // Looks along the walk, so that nobody has the sun of the water in the eyes.
    const float w=std::min(9.f,2*p.h.x-3),d=6;
    g.roof({0,0,4.1f},{d,w,.5f});
    for (float s:{-1.f,1.f}) p.at({s*(w*.5f+.2f),y0-d*.5f+.4f}).fixture({.3f,.3f},4.f);
    if (!g.fixture({d,w},.6f) && p.draws()) {
        g.box({0,0,.3f},{d,w,.6f},p.k.edge);
        g.quad({-d*.5f,-w*.5f,.61f},{d*.5f,-w*.5f,.61f},{d*.5f,w*.5f,.61f},{-d*.5f,w*.5f,.61f},timber,{d/2,w/2});
        const Mat shell{p.k.cloth,.6f,0,.10f},lining{0xefe6d4,.6f,0,.24f};
        const int n=p.detail>=2 ? 3 : p.detail ? 5 : 10;
        V3 last{};
        for (int i=0;i<=n;++i) { // An arch from side to side, higher in front.
            const float t=float(i)/float(n)*Pi;
            const V3 at{0,-std::cos(t)*(w*.5f+.2f),.6f+std::sin(t)*2.6f};
            if (i) {
                const auto on=[&](V3 q,float x,float lift) {return V3{x,q.y,.6f+(q.z-.6f)*(x>0 ? 1.25f : .95f)+lift};};
                g.quad(on(last,-d*.5f,0),on(last,d*.5f-.6f,0),on(at,d*.5f-.6f,0),on(at,-d*.5f,0),lining);
                g.quad(on(at,-d*.5f,.06f),on(at,d*.5f-.6f,.06f),on(last,d*.5f-.6f,.06f),on(last,-d*.5f,.06f),shell);
                if (!p.detail) g.beam(on(last,d*.5f-.6f,.03f),on(at,d*.5f-.6f,.03f),.12f,.12f,lit(p.k.glow,2.2f));
            }
            last=at;
        }
        if (p.near()) {
            lightPool(g.local({.4f,0,.6f}),3.4f,0xffe2b0,.9f,12);
            for (float s:{-1.f,1.f}) g.box({1.9f,s*(w*.5f-.9f),1.1f},{.6f,.7f,1.f},dark);
        }
    }
    for (int i=0;i<2;++i) person(p.g.local({-1.f+2.f*float(i),y0-.3f,.6f},Pi*.5f),p.rng.next());
    for (int row=0;row<4;++row) for (float x:{-3.f,0.f,3.f}) {
        const V2 at{x,y0+6.6f+2.7f*float(row)};
        const unsigned seed=p.rng.next();
        if (seed%3) p.sit(at+V2{seed%2 ? .5f : -.5f,-.04f},-Pi*.5f,seed);
        seat(p.at(at,-Pi*.5f),p.ground.city,timber,lit(p.k.glow,1.6f),p.detail);
    }
    for (int i=0;i<3 && p.draws();++i) lights(p.g,{0,y0+2.6f,4.2f},{lerp(-p.h.x+.8f,p.h.x-.8f,float(i)*.5f),p.h.y-3.f,3.3f},.9f,14,p.zone==Zone::Lantern,p.k.glow,p.detail);
    ends(p);
}

// Whether a road lies on the ground here, or comes down to it.
bool lowRoad(const City& city,V2 at,float above,float margin) {
    const Hit hit=city.sample({at,Shelf+above});
    return hit.valid() && hit.distance<hit.halfWidth+margin && hit.p.z>Shelf-1 && hit.p.z<Shelf+4.5f;
}

// The places of the park around a cell.
std::vector<Lot> placesNear(const City& city,const Cell& cell) {
    std::vector<Lot> sites;
    for (int y=cell.y-1;y<=cell.y+1;++y) for (int x=cell.x-1;x<=cell.x+1;++x) {
        const auto near=city.cells.find(cellKey(x,y));
        if (near!=city.cells.end()) for (const Lot& lot:near->second.yards)
            if ((lot.use==Lot::Use::Court || (lot.use==Lot::Use::Green && lot.variant>Lawn && lot.variant!=Grove)) && lot.beneath) sites.push_back(lot);
    }
    return sites;
}
bool inPlace(std::span<const Lot> sites,V2 at) {
    return std::any_of(sites.begin(),sites.end(),[&](const Lot& site) {
        const V2 d=rotate(at-site.base.xy(),-site.yaw);
        return std::abs(d.x)<site.size.x*.5f+.6f && std::abs(d.y)<site.size.y*.5f+1.4f;
    });
}

// Grass everywhere but on the courts: what lies outside of each of their sides in turn.
void grow(const Ground& p,const std::array<V2,4>& q,std::span<const Lot> sites,const Mat& turf) {
    std::vector<std::vector<V2>> parts{{q.begin(),q.end()}};
    for (const Lot& site:sites) {
        if (site.use!=Lot::Use::Court) continue;
        std::vector<std::vector<V2>> left;
        for (std::vector<V2>& part:parts) for (int side=0;side<4 && !part.empty();++side) {
            const V2 out=dir(site.yaw+float(side)*Pi*.5f);
            const float edge=(side%2 ? site.size.y : site.size.x)*.5f-.02f;
            std::vector<V2> outside,inside;
            for (std::size_t i=0;i<part.size();++i) {
                const V2 a=part[i],b=part[(i+1)%part.size()];
                const float u=dot(a-site.base.xy(),out)-edge,v=dot(b-site.base.xy(),out)-edge;
                (u>0 ? outside : inside).push_back(a);
                if ((u>0)!=(v>0)) {
                    const V2 cut=lerp(a,b,u/(u-v));
                    outside.push_back(cut);
                    inside.push_back(cut);
                }
            }
            if (outside.size()>2) left.push_back(outside);
            part=inside.size()>2 ? inside : std::vector<V2>{};
        }
        parts=std::move(left);
    }
    for (const std::vector<V2>& part:parts) for (std::size_t i=1;i+1<part.size();i+=2)
        p.lay({part[0],part[i],part[i+1],part[std::min(i+2,part.size()-1)]},turf,.006f,TurfGrain);
}

// The park itself: grass from the sidewalk to the walk at the water, and a planted edge along the whole street.
// Lawns, ways and places lie on it.
void park(const Ground& p,const Cell& cell) {
    if (!p.draws() || std::abs(cell.x*CellSize)>1100 || cell.y*CellSize<-1100 || cell.y*CellSize>400) return;
    const auto owned=[&](V2 q) {return cellCoord(q.x)==cell.x && cellCoord(q.y)==cell.y;};
    const std::vector<Lot> sites=placesNear(p.city,cell); // The courts bring their own ground, and no way runs through a place.
    for (std::size_t id=0;id<p.city.roads.size();++id) {
        const Road& road=p.city.roads[id];
        if (!tidemark(road)) continue;
        const float kerbside=road.edgeRadius()+Walk,run=road.length()-8; // Close to the crossings, where only an axis stays paved.
        const int slices=std::max(1,int(run/8));
        for (int i=0;i<slices;++i) {
            const float x=4+run*float(i)/float(slices),y=4+run*float(i+1)/float(slices);
            const Bank bank{road,x,y};
            const V2 middle=bank.at((x+y)*.5f,kerbside+8);
            if (!owned(middle)) continue;
            const float far=std::min(bank.water(x),bank.water(y))-Quay+.3f;
            const int parts=std::max(1,int((far-kerbside)/5));
            Mat turf=shoreOf(shoreAt(middle)).turf;
            const Character here=characterAt(int(id),(x+y)*.5f);
            if (here.kind==Stretch::Meadow) turf.color=mixColor(turf.color,0x747a42,.5f*here.heart);
            else if (here.kind==Stretch::Wood) turf.color=mixColor(turf.color,0x34452a,.6f*here.heart);
            int first=0;
            for (int j=0;j<=parts;++j) {
                const auto off=[&](int k) {return lerp(kerbside,far,float(k)/float(parts));};
                const V2 q=j<parts ? bank.at((x+y)*.5f,(off(j)+off(j+1))*.5f) : V2{};
                const bool grows=j<parts && far>kerbside+2 && !waterAt(q) && p.city.landHeight(q)==Shelf && !lowRoad(p.city,q,0,2.5f);
                if (grows) continue;
                if (j>first) grow(p,{bank.at(x,off(first)),bank.at(y,off(first)),bank.at(y,off(j)),bank.at(x,off(j))},sites,turf);
                first=j+1;
            }
        }
        for (int i=0;i<bays(road);++i) {
            const Bank bank=bankOf(road,i);
            const V2 middle=bank.at((bank.from+bank.to)*.5f,kerbside+.85f);
            if (!owned(middle) || p.city.landHeight(middle)!=Shelf || lowRoad(p.city,middle,0,-1) || lowRoad(p.city,bank.at(bank.from,kerbside+7),1,3) || lowRoad(p.city,bank.at(bank.to,kerbside+7),1,3)) continue;
            const bool way=wayAt(i);
            const float a=bank.from+(way && i%2==0 ? Way : 0),b=bank.to-(way && i%2 ? Way : 0);
            const int steps=std::abs(cross(unit(road.tangent(a).xy()),unit(road.tangent(b).xy())))<.01f ? 1 : 3;
            const Zone zone=shoreAt(middle);
            Rng rng{mixBits(unsigned(i)*2654435761u+unsigned(road.length()))};
            if (way && i%2==0 && p.detail<2) {
                const float from=kerbside-.2f,to=bank.water(bank.from)-Quay+.3f,half=1.5f;
                const int n=p.detail ? 6 : std::max(8,int((to-from)/3));
                const Shore k=shoreOf(zone);
                const V2 along=unit(road.tangent(bank.from).xy());
                const auto on=[&](float off) {return bank.at(wayStation(bank,bank.from,off,i/2),off);};
                for (int j=0;j<n;++j) {
                    const float u=lerp(from,to,float(j)/float(n)),v=lerp(from,to,float(j+1)/float(n));
                    const V2 q=on(u),r=on(v);
                    if (inPlace(sites,r) || launchRoom(q,half+.8f) || launchRoom(r,half)) break;
                    const V2 w=along*(j ? half : half+.8f),e=along*half; // Wider where it leaves the street.
                    p.lay({q-w,q+w,r+e,r-e},k.path,.038f,.25f);
                    p.kerb(q-w,r-e,k.edge,.07f,.14f);
                    p.kerb(q+w,r+e,k.edge,.07f,.14f);
                }
            }
            for (int j=0;j<steps;++j) {
                float from=lerp(a,b,float(j)/float(steps));
                const float to=lerp(a,b,float(j+1)/float(steps));
                const auto seed=rng.next();
                const auto bed=[&](float u,float v) {
                    if (v>u) border(p,bank.at(u,kerbside+.85f),bank.at(v,kerbside+.85f),shoreOf(zone),zone,Rng{seed});
                };
                // Leave both wings of the driveway clear where the bridge flares out.
                for (const auto& entry:road.driveways) if (entry.side>0) {
                    const float half=entry.width*.5f+2.f;
                    if (entry.s+half<=from || entry.s-half>=to) continue;
                    bed(from,entry.s-half);
                    from=entry.s+half;
                }
                bed(from,to);
            }
        }
    }
}

// What can be hit in the park outside of its lots: lamps beside the ways down to the water, and a name at the street
// for each cafe and stage, to be read from both sides.
void waymarks(const Ground& p,const Cell& cell) {
    if (std::abs(cell.x*CellSize)>1100 || cell.y*CellSize<-1100 || cell.y*CellSize>400) return;
    const auto owned=[&](V2 q) {return cellCoord(q.x)==cell.x && cellCoord(q.y)==cell.y;};
    const auto open=[&](V2 q) {return !waterAt(q) && p.city.landHeight(q)==Shelf && !lowRoad(p.city,q,1,3) && !launchRoom(q,1);};
    const std::vector<Lot> sites=placesNear(p.city,cell);
    for (const Road& road:p.city.roads) {
        if (!tidemark(road)) continue;
        for (int i=0;i<bays(road);i+=2) {
            if (!wayAt(i)) continue;
            const Bank bank=bankOf(road,i);
            const float reach=bank.water(bank.from)-Quay-5-road.halfWidth-Reserve;
            for (int j=1;12*float(j)<reach;++j) {
                const V2 at=wayLamp(bank,i,j);
                if (inPlace(sites,at)) break;
                if (j==4 || !owned(at) || !open(at)) continue; // The benches behind the lawns have their own.
                const Zone zone=shoreAt(at);
                lamp(p,at,shoreOf(zone),zone);
            }
        }
        for (const Lot& site:sites) {
            if (site.use!=Lot::Use::Green || (site.variant!=Cafe && site.variant!=Stage)) continue;
            const Zone zone=shoreAt(site.base.xy());
            const bool stage=site.variant==Stage;
            const std::string_view name=stage ? "OPEN AIR" : zone==Zone::Lantern ? "RED TIDE" : zone==Zone::Crown ? "EXCHANGE" : "LOW WATER";
            const float near=road.halfWidth+Reserve,width=.93f*float(name.size())+1.2f;
            float best=45;
            V2 at,out;
            for (int i=1;i<bays(road);i+=2) { // Between two trees of the row, as near as there is room.
                const float s=bankOf(road,i).from;
                const V2 way=Bank{road}.out(s),middle=road.at(s).xy(),d=site.base.xy()-middle;
                const float along=std::abs(cross(way,d)),deep=dot(way,d);
                if (along>=best || deep<0 || deep>118) continue;
                const auto free=[&](float off) {
                    const V2 q=middle+way*off;
                    return !waterAt(q) && p.city.landHeight(q)==Shelf && !lowRoad(p.city,q,1,Reserve-.5f) && !launchRoom(q,3) && !inPlace(sites,q);
                };
                if (!free(near) || !free(near+width*.5f) || !free(near+width)) continue;
                best=along; out=way; at=middle+way*(near+width*.5f);
            }
            if (best<45 && owned(at)) places::roadSign(p.at(at,heading(right(out))),name,stage ? "STAGE" : zone==Zone::Crown ? "TERRACE" : "CAFE",shoreOf(zone).glow,8.6f,p.detail);
        }
    }
}

// What stands at the water all the way round: the paving, and a rail against it.
void quayWalk(const Ground& p,const Cell& cell) {
    for (std::size_t leg=1;leg<std::size(Seawall);++leg) {
        const V2 a=Seawall[leg-1],b=Seawall[leg],axis=unit(b-a),in=-right(axis);
        const int n=int(std::ceil(len(b-a)/8));
        const float step=len(b-a)/float(n);
        for (int i=0;i<n;++i) {
            const V2 from=a+axis*(step*float(i)),to=from+axis*step,mid=(from+to)*.5f;
            if (cellCoord(mid.x)!=cell.x || cellCoord(mid.y)!=cell.y) continue;
            const auto dry=[&](V2 q) {return !waterAt(q) && p.city.landHeight(q)==Shelf;};
            if (!dry(from+in*Quay) || !dry(to+in*Quay) || !dry(mid+in*1.f) || !dry(from+in*1.f+axis*.3f) || !dry(to+in*1.f-axis*.3f)) continue;
            const Zone zone=shoreAt(mid);
            const Shore k=shoreOf(zone);
            if (p.draws()) p.lay({from+in*.34f,from+in*Quay,to+in*Quay,to+in*.34f},k.walk,.009f,zone==Zone::Lantern ? .25f : 1/6.f);
            if (p.near() && zone!=Zone::Lantern) p.lay({from+in*1.3f,from+in*1.55f,to+in*1.55f,to+in*1.3f},k.edge,.013f,.25f);
            if (std::any_of(std::begin(Gangways),std::end(Gangways),[&](float y) {return std::abs(mid.y-y)<step*.5f+2 && std::abs(mid.x)>600;})) continue;
            // Where a bridge comes down to the quay, or a car takes off over the water, nothing stands in the way.
            const float room=9+step*.5f;
            const bool crossed=lowRoad(p.city,mid,1,room) || lowRoad(p.city,mid,4,room) || std::any_of(Jumps.begin(),Jumps.end(),[&](const Jump& jump) {
                if (jump.needs(mid,room)) return true;
                const V2 d=mid-jump.toe.xy();
                const float across=cross(jump.direction,d);
                float lo,hi,z,slope;
                return jump.extension(p.city,dot(d,jump.direction),lo,hi,z,slope) && z<Shelf+4.5f && across>lo-room && across<hi+room;
            });
            if (crossed) continue;
            if (i%3==1) { // Every 24 m a lamp, so the whole shore shows as a line across the harbor.
                const V2 at=mid+in*1.5f;
                lamp(p,at,k,zone);
                if (p.draws() && p.detail>=2) p.at(at).cone({0,0,2.9f},{0,0,3.8f},.45f,.45f,lit(k.glow,6.f),3,false);
            }
            Geo rail=p.at(mid+in*Rail,heading(axis));
            if (rail.fixture({step-.4f,.16f},1.08f) || !p.draws()) continue;
            const Mat metal=zone==Zone::Lantern ? Mat{k.trim,.5f,.1f,.03f} : zone==Zone::Helix ? brushed : iron;
            if (p.detail>=2) continue;
            rail.box({0,0,1.05f},{step,.11f,.07f},zone==Zone::Helix ? brushed : timber);
            if (p.detail) {
                rail.quad({-step*.5f,0,.55f},{step*.5f,0,.55f},{step*.5f,0,.62f},{-step*.5f,0,.62f},metal);
                continue;
            }
            for (float z:{.22f,.48f,.76f}) rail.beam({-step*.5f,0,z},{step*.5f,0,z},.035f,.035f,metal);
            for (int j=0;j<4;++j) rail.box({(float(j)+.5f)*step/4-step*.5f,0,.52f},{.07f,.10f,1.04f},metal);
            facePanel(rail.local({},-Pi*.5f*(dot(right(axis),in)>0 ? -1.f : 1.f)),{.06f,0,.985f},step,.03f,lit(k.glow,1.7f));
        }
    }
}

// What covers the open land of a district: a low layer and a high one on it, each to its own distance from walls and streets.
struct Carpet {Mat low,high,path; RGB leaf; int trees; bool wild,beds;};
constexpr float BedPitch=24,BedHalf=7.4f; // Of the planted squares in Crown.
Carpet carpetOf(Zone zone) {
    const auto ground=[](RGB color) {return Mat{color,.92f,0,0,Surface::Rock};};
    constexpr Mat rim{0xaaa496,.6f,0,0,Surface::Concrete};
    switch (zone) {
    case Zone::WestQuay: return {rim,ground(0x465531),ground(0x8d8269),0x6b9152,34,false,false};
    case Zone::Helix: return {rim,shoreOf(zone).turf,shoreOf(zone).walk,shoreOf(zone).leaf,30,false,false};
    case Zone::Northline: return {rim,ground(0x3f4d30),ground(0x7f786a),0x5f7f58,40,false,false};
    case Zone::Crown: return {paved(Cover::Setts,0x9b8f7e,.6f),shoreOf(zone).turf,{},shoreOf(zone).leaf,34,false,true};
    case Zone::Kiln: return {ground(0x7d7564),ground(0x535a37),{},0x6d8a4c,16,true,false};
    default: return {ground(0x8a8371),ground(0x4c5a33),{},{},0,true,false};
    }
}

// The open land around a cell, and how much room there is on it.
struct OpenLot {
    const City& city;
    V2 lo;
    Zone zone;
    std::vector<Footprint> built{};
    std::vector<westside::Lane> lanes{};
    struct Way {V2 a,d; float half;};
    std::vector<Way> streets{};
    bool shore=false,graded=false;
    OpenLot(const City& all,const Cell& cell,Zone kind) : city(all),lo{cell.x*CellSize,cell.y*CellSize},zone(kind),graded(gradedDistrict(cell)) {
        const V2 middle=lo+V2{CellSize,CellSize}*.5f;
        const auto add=[&](Footprint f,float front=0,float side=0) { // A hall keeps the ground before its doors.
            f.size+=V2{front+side,2*side};
            f.base+=V3{dir(f.yaw)*((front-side)*.5f),0};
            const V2 d=f.base.xy()-middle;
            if (std::max(std::abs(d.x),std::abs(d.y))<CellSize*.5f+len(f.size)*.5f+3) built.push_back(f);
        };
        std::array<const Cell*,9> near{};
        for (int i=0;i<9;++i) if (const auto it=city.cells.find(cellKey(cell.x+i%3-1,cell.y+i/3-1)); it!=city.cells.end()) near[std::size_t(i)]=&it->second;
        for (const Cell* c:near) if (c) {
            for (const Lot& lot:c->yards) add(lot);
            for (const Lot& lot:c->towers) add(lot);
            for (const int id:c->lots) {
                const Lot& lot=city.lots[std::size_t(id)];
                add(lot,5,lot.landmark==Landmark::None ? 0.f : 5.f);
            }
        }
        add({city.garage.p,{44,44},city.garage.yaw});
        const std::size_t sites=built.size(); // What stands on one of them needs no room of its own.
        for (const Cell* c:near) if (c) for (const Footprint& f:c->fixtures) {
            if (std::max(f.size.x,f.size.y)<1.5f || f.base.z>Shelf+4.5f) continue;
            if (std::none_of(built.begin(),built.begin()+std::ptrdiff_t(sites),[&](const Footprint& site) {return beyond(site,f.base.xy())<0;})) add(f);
        }
        for (const westside::Lane& lane:westside::Lanes) for (int i=1;i<lane.count;++i) {
            const V2 a=lane.path[std::size_t(i)-1],d=lane.path[std::size_t(i)]-a;
            if (len(middle-a-d*sat(dot(middle-a,d)/len2(d)))>CellSize*.71f+30) continue;
            lanes.push_back(lane);
            break;
        }
        for (int i=0;i<9;++i) if (const auto it=city.nearby.find(cellKey(cell.x+i%3-1,cell.y+i/3-1)); it!=city.nearby.end()) for (const Span span:it->second) {
            const Road& road=city.roads[std::size_t(span.road)];
            const V2 a=road.path[std::size_t(span.segment)].xy(),d=road.path[std::size_t(span.segment)+1].xy()-a;
            const Way street{a,d,road.halfWidth};
            if (away(street,middle)>CellSize*.71f+21) continue;
            if (std::ranges::none_of(streets,[&](const Way& s) {return len2(s.a-a)+len2(s.d-d)==0;})) streets.push_back(street);
        }
        for (int y=-1;y<=9;++y) for (int x=-1;x<=9;++x) shore=shore || waterAt(lo+V2{float(x),float(y)}*16);
    }
    static float away(const Way& s,V2 q) {return len(q-s.a-s.d*sat(dot(q-s.a,s.d)/std::max(1e-6f,len2(s.d))))-s.half;}
    static float beyond(const Footprint& f,V2 q) {
        const V2 d=rotate(q-f.base.xy(),-f.yaw),off{std::abs(d.x)-f.size.x*.5f,std::abs(d.y)-f.size.y*.5f};
        return std::max(off.x,off.y)<0 ? std::max(off.x,off.y) : len(V2{std::max(0.f,off.x),std::max(0.f,off.y)});
    }
    // The meadows and the harbour park of the west bring their own grass, lake and walks.
    static bool tended(V2 q) {
        if (std::ranges::any_of(westside::Meadows,[&](const westside::Field& f) {return q.x>f.lo.x-1 && q.x<f.hi.x+1 && q.y>f.lo.y-1 && q.y<f.hi.y+1;})) return true;
        for (std::size_t i=0;i<westside::ParkLawn.size();++i) {
            const V2 a=westside::ParkLawn[i],b=westside::ParkLawn[(i+1)%westside::ParkLawn.size()];
            if (cross(b-a,q-a)<0) return false;
        }
        return true;
    }
    // Metres from here to the next wall, water or street, less what a street keeps for its walks. Counts up to 9.
    float room(V2 q,float land) const {
        constexpr float none=-1000;
        if ((zoneAt(q)==Zone::Breakwater)!=(zone==Zone::Breakwater) || q.y>CityEdge-2 || waterAt(q) || (!graded && land!=Shelf && land!=6.f) || launchRoom(q,3) || tended(q)) return none;
        if (std::ranges::any_of(GaragePads,[&](const Garage& garage) {return garage.keeps(q,3);})) return none;
        float room=std::min(9.f,len(q-westside::Circus)-westside::CircusRadius-6);
        for (const Footprint& f:built) {
            room=std::min(room,beyond(f,q));
            if (room<-6) return room; // No neighbour of this point is free either.
        }
        for (const westside::Lane& lane:lanes) for (int i=1;i<lane.count;++i) {
            const V2 a=lane.path[std::size_t(i)-1],d=lane.path[std::size_t(i)]-a;
            room=std::min(room,len(q-a-d*sat(dot(q-a,d)/len2(d)))-lane.half-lane.verge-1.5f);
        }
        // Asking the city is slow, and only a street this close can take room.
        if (std::ranges::any_of(streets,[&](const Way& s) {return away(s,q)<std::max(room,0.f)+12;})) {
            const Hit street=city.sample({q,land});
            if (street.valid() && std::abs(street.p.z-land)<3) room=std::min(room,street.distance-street.halfWidth-5.5f);
        }
        if (shore) for (int i=0;i<8;++i) for (float r=1.5f;r<room+2.5f;r+=1.5f) if (waterAt(q+dir(Tau*float(i)/8)*r)) {room=r-2.5f; break;}
        return room;
    }
};

// Trees stand in loose groups. Each stops a car, so the place is settled while the city is laid out.
void grove(const Ground& p,const Cell& cell,const OpenLot* land,const Carpet& k) {
    constexpr int n=8;
    constexpr float pitch=CellSize/float(n);
    const Zone zone=zoneAt(cellCenter(cell.x,cell.y));
    for (int j=0;j<n;++j) for (int i=0;i<n;++i) {
        Rng rng{mixBits(unsigned(cellKey(cell.x,cell.y))*64u+unsigned(j*n+i))};
        V2 q=V2{cell.x*CellSize,cell.y*CellSize}+V2{float(i)+rng.range(.12f,.88f),float(j)+rng.range(.12f,.88f)}*pitch;
        const float chance=rng.value()*100;
        const unsigned seed=rng.next();
        if (k.beds) { // In the middle of a bed.
            q=V2{std::round(q.x/BedPitch),std::round(q.y/BedPitch)}*BedPitch;
            if (cellCoord(q.x)!=cell.x || cellCoord(q.y)!=cell.y) continue;
        }
        if (chance>float(k.trees)*2) continue;
        const Geo at=p.g.local(V3{q,p.city.landHeight(q)},rng.range(0,Tau));
        if (land) {
            if (chance>float(k.trees)*2*smooth(.35f,.7f,patchy(q+V2{31,77},55)) || land->room(q,at.frame.origin.z)<2.6f) continue;
            const auto overhead=[&](float z) {
                const Hit hit=p.city.sample(at.frame.origin+Up*z);
                return hit.valid() && hit.distance<hit.halfWidth+4 && hit.p.z>at.frame.origin.z+1;
            };
            if (overhead(6) || overhead(12) || overhead(22)) continue;
            bool taken=false;
            for (int y=cell.y-1;y<=cell.y+1;++y) for (int x=cell.x-1;x<=cell.x+1;++x) if (const auto near=p.city.cells.find(cellKey(x,y)); near!=p.city.cells.end())
                taken=taken || std::ranges::any_of(near->second.fixtures,[&](const Footprint& f) {return len(f.base.xy()-q)<len(f.size)*.5f+2.2f;});
            if (taken) continue;
        } else if (std::ranges::none_of(cell.fixtures,[&](const Footprint& f) {
            return len2(f.base-at.frame.origin)<1e-4f && std::abs(wrapAngle(f.yaw-heading(at.frame.x.xy())))<.001f;
        })) continue;
        if (zone==Zone::Kiln && seed%3) pallets(at,seed>>4,p.detail);
        else streetTree(at,StreetTrees[zone==Zone::Northline ? seed%2 : zone==Zone::Kiln ? 0 : (seed>>3)%16 ? seed%4 : 4],seed>>5,p.detail);
    }
}

void openGround(const Ground& p,const Cell& cell) {
    const Zone zone=zoneAt(cellCenter(cell.x,cell.y));
    if (zone==Zone::Lantern || zone==Zone::Highbank || zone==Zone::Skyport || zone==Zone::Speedway) return;
    // The view from Cinder Cut already holds the most triangles of the city.
    if (len(cellCenter(cell.x,cell.y)-V2{-2420,250})<250+CellSize*.71f) return;
    const Carpet k=carpetOf(zone);
    if (!p.draws()) {
        if (p.g.mesh.loose) return grove(p,cell,nullptr,k);
        const OpenLot land(p.city,cell,zone);
        return grove(p,cell,&land,k);
    }
    const OpenLot land(p.city,cell,zone);
    const V2 lo=land.lo;
    constexpr int most=32;
    const int n=p.detail>=2 ? most*3/8 : most;
    const float step=CellSize/float(n);
    struct Growth {float low=-1000,high=-1000,land=Shelf; bool raised=false;};
    const auto growth=[&](V2 q) {
        const float height=p.city.landHeight(q);
        float room=land.room(q,height);
        if (room<-900) return Growth{};
        // The bridge decks are outside the street network. Keep the paving and the raised grass
        // off both ends, even where a distant square is wider than the whole deck.
        const Jump& bridge=Jumps[0];
        const V2 delta=q-bridge.toe.xy();
        const float across=cross(bridge.direction,delta);
        float low,high,z,slope;
        if (std::abs(across)<bridge.landing.width+step &&
            bridge.extension(p.city,dot(delta,bridge.direction),low,high,z,slope) && std::abs(z-height)<.5f)
            room=std::min(room,std::max(low-across,across-high)-(p.detail>=2 ? step*.5f : 0.f));
        const bool raised=cell.onPromenade(q);
        if (k.wild) {
            const float wild=(patchy(q,31)*.65f+patchy(q+V2{57,13},9)*.35f-.36f)*16;
            const bool yard=zone==Zone::Kiln; // Trucks still turn there, so it is gravel with weeds in the corners.
            return Growth{std::min(wild+(yard ? 6.f : 2.8f),room-.3f),std::min(wild-(yard ? 2.6f : 0.f),room-.9f),height,raised};
        }
        if (k.beds) { // Rows of planted squares.
            const V2 d{std::abs(q.x-BedPitch*std::round(q.x/BedPitch)),std::abs(q.y-BedPitch*std::round(q.y/BedPitch))};
            return Growth{room-.7f,std::min(room-2.6f,BedHalf-std::max(d.x,d.y)),height,raised};
        }
        return Growth{room-.7f,room-1.1f,height,raised};
    };
    std::vector<Growth> field(std::size_t((n+1)*(n+1)));
    for (int j=0;j<=n;++j) for (int i=0;i<=n;++i) field[std::size_t(j*(n+1)+i)]=growth(lo+V2{float(i),float(j)}*step);
    const auto spot=[&](int x,int y) -> const Growth& {return field[std::size_t(y*(n+1)+x)];};
    const auto cover=[&](float Growth::*kind,const Mat& m,float lift,float grain) {
        const auto value=[&](int x,int y) {return spot(x,y).*kind;};
        const auto at=[&](int x,int y) {return V3{lo+V2{float(x),float(y)}*step,spot(x,y).land};};
        const auto all=[&](int x,int y,auto is) {return is(spot(x,y)) && is(spot(x+1,y)) && is(spot(x,y+1)) && is(spot(x+1,y+1));};
        const auto full=[&](int x,int y) {return all(x,y,[&](const Growth& g) {return g.*kind>0;});};
        // Nothing lies unseen below the high layer.
        const auto hidden=[&](int x,int y) {return kind==&Growth::low && all(x,y,[](const Growth& g) {return g.high>0;});};
        std::array<bool,most*most> laid{};
        for (int j=0;j<n;++j) for (int i=0;i<n;++i) {
            if (laid[std::size_t(j*n+i)] || hidden(i,j)) continue;
            if (full(i,j)) {
                const Growth& first=spot(i,j);
                // A piece never bridges the step between two kinds of paving, and a large one lies on level ground.
                if (!all(i,j,[&](const Growth& g) {return g.raised==first.raised;})) continue;
                const auto joins=[&](int x,int y) {
                    return !laid[std::size_t(y*n+x)] && full(x,y) && !hidden(x,y) && all(x,y,[&](const Growth& g) {return g.raised==first.raised && g.land==first.land;});
                };
                if (!joins(i,j)) { // On a slope it folds where the ground does.
                    p.lay(std::array<V3,4>{at(i,j),at(i+1,j),at(i+1,j+1),at(i+1,j+1)},m,lift,grain);
                    p.lay(std::array<V3,4>{at(i,j),at(i+1,j+1),at(i,j+1),at(i,j+1)},m,lift,grain);
                    continue;
                }
                int right=i+1,down=j+1;
                while (right<n && joins(right,j)) ++right;
                const auto row=[&](int y) {
                    for (int x=i;x<right;++x) if (!joins(x,y)) return false;
                    return true;
                };
                while (down<n && row(down)) ++down;
                for (int y=j;y<down;++y) for (int x=i;x<right;++x) laid[std::size_t(y*n+x)]=true;
                p.lay(std::array<V3,4>{at(i,j),at(right,j),at(right,down),at(i,down)},m,lift,grain);
                continue;
            }
            // Its edge runs where the growth ends between two corners.
            const std::array<std::array<int,2>,4> corners{{{i,j},{i+1,j},{i+1,j+1},{i,j+1}}};
            std::array<V3,8> rim{};
            std::array<V3,4> ends{};
            std::size_t cuts=0;
            int count=0;
            int raised=0,dry=0;
            for (std::size_t c=0;c<4;++c) {
                const auto [x,y]=corners[c];
                const auto [u,v]=corners[(c+1)%4];
                const float a=value(x,y),b=value(u,v);
                if (a>0) {++dry; raised+=spot(x,y).raised;}
                if (a>0) rim[std::size_t(count++)]=at(x,y);
                if ((a>0)==(b>0)) continue;
                V3 cut=lerp(at(x,y),at(u,v),a/(a-b));
                if (spot(x,y).land<0 || spot(u,v).land<0 || spot(x,y).raised!=spot(u,v).raised || std::min(a,b)<-900) cut.z=(a>0 ? at(x,y) : at(u,v)).z; // Nothing is known beyond.
                ends[cuts++]=rim[std::size_t(count++)]=cut;
            }
            if (raised && raised<dry) continue;
            if (k.beds && kind==&Growth::high && cuts==2) p.kerb(ends[0].xy(),ends[1].xy(),{0xb0a898,.6f,0,0,Surface::Concrete},ends[0].z-Shelf+.13f,.3f);
            for (int c=1;c+1<count;c+=2) p.lay(std::array<V3,4>{rim[0],rim[std::size_t(c)],rim[std::size_t(c+1)],rim[std::size_t(std::min(c+2,count-1))]},m,lift,grain);
        }
    };
    const bool port=zone==Zone::Breakwater;
    const float lift=p.detail>=2 ? .09f : p.detail ? .05f : port ? .006f : .022f,layer=p.detail>=2 ? .05f : p.detail ? .03f : .012f;
    if (k.wild || k.beds || !p.detail) cover(&Growth::low,k.low,lift,k.wild ? TurfGrain : .25f);
    cover(&Growth::high,k.high,lift+layer,TurfGrain);
    const auto near=[&](V2 q) -> const Growth& {
        const V2 d=(q-lo)/step;
        return spot(clamp(int(d.x+.5f),0,n),clamp(int(d.y+.5f),0,n));
    };
    const auto ground=[&](V2 q) {return V3{q,p.city.landHeight(q)};};
    if (!k.wild && !k.beds && p.detail<2) for (int axis=0;axis<2;++axis) for (int line=-1;line<3;++line) {
        // Paths wander over the lawns and end at the paving around the houses.
        const int number=(axis ? cell.y : cell.x)*2+line;
        const auto at=[&](float t,float off) {
            const float across=(float(number)+.5f)*64+7*std::sin(t/21+float(number)*2.1f)+off;
            return axis ? V2{t,across} : V2{across,t};
        };
        // The points of the field lie too far apart to keep the end of a path off a wall.
        const auto open=[&](V2 q) {return near(q).high>0 && land.room(q,p.city.landHeight(q))>1.6f;};
        const float from=axis ? lo.x : lo.y,length=p.detail && !land.graded ? 8.f : 4.f;
        bool next=open(at(from,0));
        for (float t=from;t<from+CellSize-.1f;t+=length) {
            const bool here=next;
            next=open(at(t+length,0));
            if (!here || !next) continue;
            const V2 middle=at(t+length*.5f,0);
            if (cellCoord(middle.x)!=cell.x || cellCoord(middle.y)!=cell.y) continue;
            if (near(middle).high<=0) continue;
            std::array<V2,4> way{at(t,-1.1f),at(t+length,-1.1f),at(t+length,1.1f),at(t,1.1f)};
            if (!axis) std::swap(way[1],way[3]);
            p.lay(std::array<V3,4>{ground(way[0]),ground(way[1]),ground(way[2]),ground(way[3])},k.path,lift+2*layer+(axis ? .006f : 0.f),.25f);
        }
    }
    if (p.detail<2) grove(p,cell,nullptr,k); // Young trees are too small to see from any further.
    if (!p.near()) return;
    Rng rng{mixBits(unsigned(cellKey(cell.x,cell.y)))};
    for (int i=0;i<(port ? 150 : k.beds ? 260 : 60);++i) {
        const V2 q=lo+V2{rng.value(),rng.value()}*CellSize;
        const float size=rng.range(.18f,.5f)*(k.beds ? 1.3f : 1.f);
        const bool bush=rng.index(k.beds ? 2 : 6)==0;
        const Growth& here=near(q);
        if (here.high>1.5f) clump(p.g,ground(q),size,bush ? Picture::Shrub : Picture::Tuft,rng,0);
    }
}

} // namespace

void promenadeGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    const Ground ground{{out.mesh},city,detail};
    park(ground,cell);
    waymarks(ground,cell);
    quayWalk(ground,cell);
}

void openGroundGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    openGround({{out.mesh},city,detail},cell);
}

void promenadeLot(Tile& out,const City& city,const Lot& lot,int detail) {
    std::vector<Lamp> lamps;
    const auto first=out.mesh.vertices.size();
    const Ground ground{{out.mesh},city,detail,.018f,&lamps};
    if (lot.variant==Lawn) {
        lawn(ground,lot);
        return places::bake(out.mesh,first,city,lamps);
    }
    const Zone zone=shoreAt(lot.base.xy());
    Place p{ground,Geo{out.mesh,pose({lot.base.xy(),Shelf},lot.yaw)},lot.size*.5f,shoreOf(zone),zone,detail,Rng{mixBits(lot.seed)}};
    if (p.draws() && detail<2 && lot.variant!=Grove) p.lay({},p.h+V2{.2f,1.f},p.k.path,.011f);
    switch (lot.variant) {
    case Cafe: cafe(p); break;
    case Play: play(p); break;
    case Kiosk: kiosk(p); break;
    case Jets: jets(p); break;
    case Steps: steps(p); break;
    case Boats: boatHire(p); break;
    case Grove: grove(p); break;
    default: stage(p);
    }
    for (float y:{-.6f,0.f,.6f}) ground.shine(p.world({0,y*p.h.y}),3.4f,13,1.2f);
    if (lot.variant!=Grove) for (float y:{-.45f,.45f}) spill(ground,p.at({0,y*p.h.y}),10.5f,p.k.glow,.5f,18);
    places::bake(out.mesh,first,city,lamps);
}

void promenadeLots(const OpenLand& land) {
    const City& city=land.city;
    const auto put=[&](const Bank& bank,float near,float far,float width,std::uint8_t variant,unsigned seed,float height,Lot::Use use=Lot::Use::Green) {
        const float s=(bank.from+bank.to)*.5f;
        Lot lot{{{bank.at(s,(near+far)*.5f),Shelf},{far-near,width},heading(-bank.out(s)),height,Fixture::Solid,variant}};
        lot.use=use;
        lot.beneath=true;
        lot.seed=seed;
        return land.place(lot,.1f);
    };
    // The places first. Each takes the nearest free spot by the water to where it is wanted.
    struct Site {Lot::Use use; std::uint8_t variant; V2 size; float height;}; // From the street to the water, and along it.
    constexpr auto low=[](std::uint8_t variant) {return Site{Lot::Use::Green,variant,{18,36},5.6f};};
    constexpr auto court=[](places::Kind kind,V2 size) {return Site{Lot::Use::Court,std::uint8_t(kind),size,5};};
    constexpr Site ball=court(places::Kind::Sports,{19,33}),pitch=court(places::Kind::Sports,{30,44}),pools=court(places::Kind::Basins,{31,34});
    constexpr Site west[]{low(Kiosk),ball,low(Cafe),low(Boats),ball},
        north[]{low(Steps),ball,low(Jets),pitch,low(Cafe),pools,low(Stage),pitch,low(Play),low(Kiosk)},
        east[]{low(Jets),ball,low(Play),low(Cafe),ball,low(Steps),low(Kiosk),ball,low(Stage),low(Boats)};
    std::size_t next[3]{};
    for (std::size_t id=0;id<city.roads.size();++id) {
        const Road& road=city.roads[id];
        if (!tidemark(road)) continue;
        constexpr float apart=128;
        for (float goal=62;goal<road.length()-40;goal+=apart) {
            const Zone zone=shoreAt(Bank{road}.at(goal,20));
            const std::size_t shore=zone==Zone::Lantern ? 0 : zone==Zone::Crown ? 1 : 2;
            const std::span<const Site> list=shore==0 ? std::span<const Site>(west) : shore==1 ? std::span<const Site>(north) : std::span<const Site>(east);
            const Site& site=list[next[shore]%list.size()];
            const float width=site.size.y;
            for (int i=0;i<17;++i) {
                const float s=goal+float(i%2 ? -(i+1)/2 : i/2)*6;
                if (s<width*.5f+14 || s>road.length()-width*.5f-14) continue;
                const Bank bank{road,s-width*.5f,s+width*.5f};
                const float shore0=std::min({bank.water(bank.from),bank.water(s),bank.water(bank.to)});
                if (shore0>130) continue;
                const float far=shore0-Quay,near=std::max(road.halfWidth+Reserve,far-site.size.x);
                if (far-near<(site.use==Lot::Use::Court ? site.size.x-1 : 12) || !put(bank,near,far,width,site.variant,mixBits(unsigned(id)*977u+unsigned(goal)),site.height,site.use)) continue;
                break;
            }
            ++next[shore]; // What finds no room leaves its stretch to the trees.
        }
    }
    for (std::size_t id=0;id<city.roads.size();++id) {
        const Road& road=city.roads[id];
        if (!tidemark(road)) continue;
        for (int i=0;i<bays(road);++i) {
            const Bank bank=bankOf(road,i);
            const float s=(bank.from+bank.to)*.5f,near=road.halfWidth+Reserve;
            const float full=std::min({bank.water(bank.from),bank.water(s),bank.water(bank.to)})-Quay;
            const Hit street=city.sample({bank.at(s,near),6});
            if (street.road!=int(id)) continue;
            bool done=false;
            for (float back:{0.f,1.2f,2.8f,5.f}) for (float far=std::min(full,near+46);!done && far-near-back>=5.5f;far-=3.5f) {
                const float width=std::min(len(bank.at(bank.to,near+back)-bank.at(bank.from,near+back)),len(bank.at(bank.to,far)-bank.at(bank.from,far)))-1.75f;
                if (width<2) continue;
                for (float height:{10.6f,4.6f}) if ((done=put(bank,near+back,far,width,Lawn,bayKey(int(id),i),height))) break;
            }
        }
    }
    // Where the park is deeper than its lawns, groves stand between them and the water, as the land has it.
    for (std::size_t id=0;id<city.roads.size();++id) {
        const Road& road=city.roads[id];
        if (!tidemark(road)) continue;
        for (float s=30;s<road.length()-20;s+=9) for (float off=road.halfWidth+Reserve+46;off<110;off+=8) {
            const Bank bank{road,s-7,s+7};
            const unsigned seed=siteSeed(bank.at(s,off));
            if (seed%100>=44) continue;
            const float size=14+float(seed/100%6);
            if (bank.water(s)-Quay<off+size*.5f || bank.water(bank.from)-Quay<off+size*.5f || bank.water(bank.to)-Quay<off+size*.5f) continue;
            const int bay=int((s-12)/((road.length()-24)/float(bays(road))));
            if (!onWay(bank,bay,s,off,size*.5f+2) && !onWay(bank,bay,s,off-size*.4f,size*.5f+2) && !onWay(bank,bay,s,off+size*.4f,size*.5f+2)) put(bank,off-size*.5f,off+size*.5f,size+1,Grove,seed,10.6f);
        }
    }
    // No ordinary building takes what is left of the park.
    for (const Road& road:city.roads) if (tidemark(road)) for (int i=0;i<bays(road);++i) {
        const Bank bank=bankOf(road,i);
        const float s=(bank.from+bank.to)*.5f,near=road.halfWidth+Reserve,far=std::min({bank.water(bank.from),bank.water(s),bank.water(bank.to)});
        if (far>near) land.keep({{bank.at(s,(near+far)*.5f),Shelf},{far-near,bank.to-bank.from},heading(-bank.out(s))});
    }
}

} // namespace night

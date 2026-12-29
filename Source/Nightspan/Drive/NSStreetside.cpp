#include "NSGame.h"
#include "NSPlaces.h"
#include "NSStreetside.h"
#include <future>
#include <thread>

// What stands between the walks and the houses: terraces of the cafes, goods outside the shops, beds with street trees.
// A bay lies along the front of one house, X out to the street. A car knocks over whatever is in it.
namespace night {
using namespace places;
namespace {

enum class Bay : std::uint8_t {Cafe, Goods, Trees, Cycles, Service, Awnings};

constexpr float Front=1.8f;  // Shop windows, steps and awnings reach this far out of a house.
constexpr float Walk=2.75f;  // Behind the kerb it belongs to those who pass.
constexpr float Deepest=10.f;
constexpr float DoorWay=1.5f; // To both sides of an entrance.

bool serves(Zone zone,int room) { // Food or drink.
    return room==4 || room==6 || room==7 || room==8 || (room==13 && zone==Zone::Crown) || (room==10 && zone==Zone::Lantern);
}

// What is too thin or too hidden to be seen from sixty meters. A tile shows all of it only when the eye is that close.
Geo fine(Geo g) {
    if (!g.mesh.closeups) return g;
    constexpr float own=-1e4f; // No vehicle is near enough to join this group.
    auto& groups=*g.mesh.closeups;
    auto group=std::ranges::find_if(groups,[](const Closeup& c) {return c.at.z==own;});
    if (group==groups.end()) {
        if (groups.size()==Closeup::Most) return g;
        group=groups.insert(group,{{0,0,own},{},{}});
    }
    return {group->full,g.frame};
}

void bloom(Geo g,V3 at,float size,RGB color) {
    const Mat petal{color,.6f,0,.10f};
    fine(g).cone(at,at+Up*(.9f*size),0,size,petal,5,false);
    fine(g).cone(at+Up*(.9f*size),at+Up*size,size,0,petal,5,false);
}

// ---- What a terrace is made of ----

struct Style {
    Mat top,frame; // Of the tables, and of what they stand on.
    std::array<RGB,2> cloth; // Of the parasols.
    RGB seat,pot;
    int cover; // Tables with a parasol, of four.
};
Style styleOf(Zone zone,unsigned seed) {
    constexpr Mat iron{0x25343d,.37f,.48f,0,Surface::Metal},wood{0x9a6a42,.55f},linen{0xeae4d6,.75f};
    switch (zone) {
    case Zone::Crown: return {linen,{0x4a3b2c,.4f,.5f,0,Surface::Metal},{0xe9e0cc,seed&1 ? 0x2f4a44u : 0x7a2f36u},0x6b4a33,0x2f3436,4};
    case Zone::Lantern: return {{0x6b2c22,.4f},{0x2a1b18,.6f},{0xb5312c,0xd9a441},0xa8392f,0x5a2a22,0};
    case Zone::WestQuay: return {wood,{0xe4e8e8,.45f,.1f},{0x2c5a80,0xeeeae0},0xe4e8e8,0x2f5878,3};
    case Zone::Helix: return {{0xe9ecea,.4f},{0xb9c4c4,.35f,.5f,0,Surface::Metal},{0xf0f2ee,0x5fb0a8},0x2f8f88,0xd3d8d4,0};
    case Zone::Kiln: case Zone::Breakwater: return {wood,iron,{0xd98a2c,0x3b6ea0},0xc0602c,0x6a6f70,1};
    default: return {wood,iron,{seed&1 ? 0x3f7a58u : 0xa84a3cu,0xefe6d4},0x5d4433,0x7c5a44,2};
    }
}

void chair(Geo g,const Style& k,int detail) { // Faces +X, the middle of its seat at the origin.
    const Mat cloth{k.seat,.7f};
    if (detail) return;
    g.box({0,0,.455f},{.40f,.42f,.04f},cloth);
    g.box({-.21f,0,.72f},{.035f,.42f,.26f},cloth);
    for (float s:{-1.f,1.f}) {
        fine(g).beam({.17f,s*.18f,0},{.17f,s*.18f,.44f},.03f,.03f,k.frame);
        fine(g).beam({-.24f,s*.19f,0},{-.20f,s*.19f,.84f},.03f,.03f,k.frame);
    }
}

void parasol(Geo g,RGB cloth,RGB hem,float radius,bool square,int detail) {
    const Mat shade{cloth,.8f,0,.05f},edge{hem,.8f,0,.05f};
    const int sides=square || detail ? 4 : 8;
    const float low=2.2f,top=2.2f+.42f*radius,turn=square ? Pi*.25f : 0;
    if (square) radius*=1.3f;
    if (!detail) g.tube({0,0,0},{0,0,top},.03f,{0xb59a72,.5f},5,false);
    for (int i=0;i<sides;++i) {
        const V3 a{dir(turn+Tau*float(i)/float(sides))*radius,low},b{dir(turn+Tau*float(i+1)/float(sides))*radius,low},c{0,0,top};
        g.tri(a,b,c,i%2 && !square ? edge : shade);
        if (detail) continue;
        g.tri(b,a,c-Up*.02f,{tint(cloth,.72f),.8f,0,.10f}); // Its lining, lit from the tables.
        g.quad(a-Up*.17f,b-Up*.17f,b,a,square ? edge : shade);
        g.quad(b-Up*.17f,a-Up*.17f,a,b,square ? edge : shade);
    }
}

// Chairs around a table, and whoever sits there. All of it goes over together.
void cafeTable(const Plot& p,V2 at,float yaw,const Style& k,int seats,bool round,int cover,bool guests,unsigned seed) {
    Geo g=p.at(at,yaw);
    Rng rng{mixBits(seed)};
    const float reach=round ? .74f : .70f;
    if (guests) for (int i=0;i<seats;++i) if (rng.index(100)<72) {
        const float a=Tau*float(i)/float(seats);
        person(g.local({dir(a)*(reach+.02f),0},a+Pi),rng.next(),true);
    }
    const float height=cover ? 2.6f : .76f;
    if (g.fixture({.66f,.66f},height,{},Fixture::Scooter) || p.detail>=2) return;
    if (cover) parasol(g,k.cloth[std::size_t(cover-1)],k.cloth[std::size_t(2-cover)],1.45f,k.cover==4,p.detail);
    if (p.detail) {
        if (!cover) g.box({0,0,.74f},{.8f,.8f,.05f},k.top);
        return;
    }
    if (round) {
        g.cone({0,0,.70f},{0,0,.745f},.36f,.38f,k.top,10,false);
        g.cone({0,0,.745f},{0,0,.746f},.38f,0,k.top,10,false);
    } else g.box({0,0,.725f},{.72f,.72f,.04f},k.top);
    g.tube({0,0,.03f},{0,0,.71f},.035f,k.frame,5,false);
    fine(g).cone({0,0,0},{0,0,.05f},.22f,.05f,k.frame,6,false);
    for (int i=0;i<seats;++i) {
        const float a=Tau*float(i)/float(seats);
        chair(g.local({dir(a)*reach,0},a+Pi+rng.range(-.14f,.14f)),k,p.detail);
        const V2 cup=dir(a+.35f)*.21f;
        fine(g).cone({cup,.746f},{cup,.80f},.028f,.036f,{0xf1efe8,.3f},5);
    }
    g.cone({0,0,.746f},{0,0,.86f},.045f,.03f,lit(0xffc980,2.2f),5); // A candle under glass.
}

// Low stools around a low table, as at the food stalls.
void stoolTable(const Plot& p,V2 at,float yaw,const Style& k,unsigned seed) {
    Geo g=p.at(at,yaw);
    Rng rng{mixBits(seed)};
    for (int i=0;i<4;++i) if (rng.index(100)<70) {
        const float a=Pi*.25f+Pi*.5f*float(i);
        person(g.local({dir(a)*.74f,0},a+Pi),rng.next(),true);
    }
    if (g.fixture({.66f,.66f},.62f,{},Fixture::Scooter) || p.detail>=2) return;
    g.box({0,0,.60f},{.76f,.76f,.05f},k.top);
    if (p.detail) return;
    for (float x:{-.3f,.3f}) for (float y:{-.3f,.3f}) fine(g).beam({x,y,0},{x,y,.58f},.04f,.04f,k.frame);
    for (int i=0;i<4;++i) {
        const V2 q=dir(Pi*.25f+Pi*.5f*float(i))*.72f;
        const Mat m{i%2 ? k.seat : 0xc98d2eu,.45f};
        g.cone({q,0},{q,.45f},.17f,.13f,m,7,false);
        g.cone({q,.45f},{q,.451f},.13f,0,m,7,false);
        const V2 bowl=q*.33f;
        fine(g).cone({bowl,.626f},{bowl,.69f},.05f,.10f,{0xefe9da,.3f},6,false);
        fine(g).cone({bowl,.68f},{bowl,.681f},.092f,0,{0xb5682c,.4f,0,.05f},6,false);
    }
}

// A long box of box hedge or flowers. Two of them leave a gap that is no trap.
void plantBox(Geo g,float length,RGB pot,RGB leaf,bool flowers,float height,unsigned seed,int detail) {
    if (g.fixture({.46f,length},.5f+height,{},Fixture::Bench) || detail>=2) return;
    const Mat wall{pot,.55f,.1f};
    block(g,{0,0,.02f},{.42f,length,.44f},wall);
    if (detail) return block(g,{0,0,.44f},{.36f,length-.08f,height*.9f},{mixColor(leaf,0x18251a,.35f),.9f});
    block(fine(g),{0,0,.02f},{.46f,length+.02f,.05f},{tint(pot,.6f),.6f});
    block(g,{0,0,.42f},{.47f,length+.04f,.05f},{tint(pot,1.25f),.5f,.1f});
    if (!flowers) block(g,{0,0,.44f},{.13f,length-.3f,height*.66f},{mixColor(leaf,0x18251a,.6f),.92f});
    Rng rng{mixBits(seed)};
    const int count=std::max(2,int(length/.42f));
    for (int i=0;i<count;++i) {
        const float y=length*((float(i)+.5f)/float(count)-.5f);
        if (flowers) {
            constexpr RGB blooms[]{0xd94f6a,0xf2c14e,0xe8e4f0,0xb566c9,0xe8743b};
            clump(g,{rng.range(-.05f,.05f),y,.44f},.23f,i%3 ? Picture::Tuft : Picture::Shrub,rng,0);
            for (int j=0;j<3;++j) bloom(g,{rng.range(-.17f,.17f),y+rng.range(-.2f,.2f),rng.range(.62f,.80f)},.055f,blooms[(seed+unsigned(j/2))%5]);
        } else for (float face:{-1.f,1.f})
            plantSheet(g,{.12f*face,y,.42f},{.09f*face,y,.44f+height*rng.range(.92f,1.1f)},{0,.36f*(rng.index(2) ? 1.f : -1.f),0},
                       Picture::Shrub+rng.index(2),tint(mixColor(leaf,0xffffff,.5f),rng.range(.85f,1.1f)));
    }
}

void menuBoard(Geo g,const Style& k,std::string_view name,int room,int detail) { // Read from both ways along the walk.
    if (g.fixture({.5f,.62f},1.02f,{},Fixture::Scooter) || detail>=2) return;
    constexpr Mat slate{0x1c211f,.7f},chalk{0xf2ead8,.8f,0,.25f};
    for (float s:{-1.f,1.f}) {
        Geo face=g.local({0,0,0},s>0 ? 0 : Pi).local({.20f,0,.5f},0,.2f);
        face.box({-.02f,0,0},{.03f,.62f,1.f},k.frame);
        facePanel(face,{0,0,0},.54f,.90f,slate);
        if (detail) continue;
        const std::string_view lines[]{name.substr(0,name.find(' ')),room==8 || room==10 ? "SOUP  6" : room==4 ? "WINE  9" : "COFFEE 3",room==8 ? "NOODLES 8" : room==10 ? "COD  9" : "CAKE  5"};
        for (int i=0;i<3;++i) fine(face).text({.004f,0,.28f-.24f*float(i)},{0,-1,0},Up,lines[i],std::min(.13f,.46f/(.6f*float(lines[i].size()))),i ? chalk : Mat{0xffc46a,.8f,0,.5f});
    }
}

// Posts along the front of a terrace with bulbs or paper lanterns from the house to them and between them. A span hangs only while its posts stand.
void festoon(const Plot& p,float x,float house,float y0,float y1,bool lanterns,RGB color) {
    const int spans=std::max(1,int(std::lround((y1-y0)/4.5f)));
    std::vector<bool> up;
    std::vector<V2> feet;
    for (int i=0;i<=spans;++i) {
        const V2 at{x,lerp(y0,y1,float(i)/float(spans))};
        Geo g=p.at(at);
        feet.push_back(at);
        up.push_back(!g.fixture({.12f,.12f},3.5f,{},Fixture::Bench));
        if (up.back() && p.detail<2) g.cone({},{0,0,3.5f},.05f,.035f,frameMetal,p.detail ? 3 : 5);
    }
    if (!p.draws()) return;
    for (int i=0;i<=spans;++i) if (up[std::size_t(i)]) {
        const V2 a=feet[std::size_t(i)];
        lights(p.g,{house,a.y,3.0f+p.on(a).z},p.on(a,3.45f),.10f,lanterns ? 3 : 5,lanterns,color,p.detail);
        if (i<spans && up[std::size_t(i)+1]) lights(p.g,p.on(a,3.45f),p.on(feet[std::size_t(i)+1],3.45f),.12f,lanterns ? 3 : 6,lanterns,color,p.detail);
    }
}

void steam(Geo g,V3 at,float size) {
    const auto fade=[](float body) {return torn(0xf2f2ee,.5f,.34f,body,3.5f);};
    sleeve(g.local(at),std::array<std::pair<V2,Mat>,4>{{{{.10f*size,0},fade(.8f)},{{.18f*size,.35f*size},fade(.6f)},{{.30f*size,.9f*size},fade(.3f)},{{.40f*size,1.5f*size},fade(0)}}},7,{1.f,.5f});
}

// A cook's counter under red cloth, two pots on it. The guests come from +X.
void soupCounter(Geo g,RGB cloth,unsigned seed,int detail) {
    if (g.fixture({1.1f,2.4f},2.35f,{},Fixture::Counter) || detail>=2) return;
    const Mat red{cloth,.8f,0,.12f},pale{0xf1e4c8,.8f,0,.12f},bench{0x6a3026,.6f};
    const int bands=detail ? 1 : 6;
    for (int i=0;i<bands;++i) {
        const float a=-1.3f+2.6f*float(i)/float(bands),b=a+2.6f/float(bands);
        const Mat m=i%2 ? pale : red;
        g.quad({-.65f,b,2.5f},{-.65f,a,2.5f},{1.0f,a,2.15f},{1.0f,b,2.15f},m);
        g.quad({-.65f,a,2.48f},{-.65f,b,2.48f},{1.0f,b,2.13f},{1.0f,a,2.13f},{tint(m.color,.8f),.8f,0,.2f});
        facePanel(g,{1.0f,(a+b)*.5f,2.04f},b-a,.24f,m);
    }
    block(g,{0,0,0},{.62f,2.3f,.86f},bench);
    if (detail) return;
    block(g,{0,0,.86f},{.78f,2.4f,.05f},{0xb9bcb8,.35f,.6f,0,Surface::Metal});
    for (float x:{-.6f,.45f}) for (float y:{-1.15f,1.15f}) g.tube({x,y,0},{x,y,x<0 ? 2.46f : 2.24f},.028f,{0x7c5030,.6f},4,false);
    for (float y:{-.62f,.05f}) {
        g.tube({-.05f,y,.91f},{-.05f,y,1.17f},.21f,steel(0x9aa3a4),10,false);
        g.cone({-.05f,y,1.15f},{-.05f,y,1.151f},.20f,0,{0xc98a3c,.3f,0,.10f},10,false);
        steam(g,{-.05f,y,1.18f},.75f);
    }
    Rng rng{mixBits(seed)};
    for (int i=0;i<4;++i) fine(g).cone({.1f,.55f+.13f*float(i),.91f},{.1f,.55f+.13f*float(i),1.02f+.02f*float(rng.index(4))},.05f,.075f,{0xefe9da,.3f},6);
    for (float y:{-.7f,.7f}) {
        g.cone({.35f,y,1.86f},{.35f,y,2.0f},.13f,.10f,lit(0xffa04e,2.6f),7);
        fine(g).tube({.35f,y,2.0f},{.35f,y,2.26f},.008f,dark,3,false);
    }
}

// ---- What shops put outside ----

void rack(Geo g,int room,RGB cloth,unsigned seed,int detail) { // Steps of trays under a small awning, its front at +X.
    if (g.fixture({.95f,2.2f},1.15f,{},Fixture::Counter) || detail>=2) return;
    const Mat wood{0x8a6238,.7f};
    if (detail) return block(g,{0,0,0},{.9f,2.1f,.8f},wood);
    constexpr RGB fruit[]{0xd9542b,0xe8b23a,0x7fae3c,0xb8322f,0xe07f2c,0x5c8f3a};
    Rng rng{mixBits(seed)};
    for (int step=0;step<3;++step) {
        const float x=.30f-.30f*float(step),z=.42f+.24f*float(step);
        block(g,{x,0,0},{.30f,2.1f,z-.08f},{tint(wood.color,.6f+.1f*float(step)),.8f});
        for (int i=0;i<4;++i) {
            const float y=-.78f+.52f*float(i);
            Geo tray=g.local({x,y,z},0,-.2f);
            tray.box({0,0,-.03f},{.32f,.48f,.09f},wood);
            const RGB tone=fruit[rng.index(6)];
            // From afar one sees its color alone.
            if (room!=10) tray.box({0,0,.03f},{.27f,.42f,.07f},{room==2 ? 0x7a6a58u : tint(tone,.8f),.7f});
            if (room==2) { // Books, their spines up.
                for (int b=0;b<7;++b) {
                    constexpr RGB covers[]{0x9b2f2f,0x2f5a7a,0xd9c79a,0x3f6b4a,0xc98d2e,0x46395e};
                    const float h=rng.range(.12f,.18f);
                    fine(tray).box({0,-.19f+.063f*float(b),h*.5f},{.15f,.05f,h},{covers[rng.index(6)],.7f});
                }
            } else if (room==10) { // Fish on ice.
                tray.box({0,0,.03f},{.28f,.44f,.05f},{0xdcebf0,.3f});
                for (int f=0;f<4;++f) fine(tray).ellipsoid({0,-.16f+.11f*float(f),.075f},{.13f,.035f,.025f},{f%2 ? 0x8fa3adu : 0xc98f86u,.25f,.35f},6,3);
            } else for (int b=0;b<6;++b) {
                const V3 at{-.09f+.18f*float(b%2),-.16f+.16f*float(b/2),.03f};
                fine(tray).cone(at,at+Up*.065f,.075f,.066f,{tint(tone,rng.range(.85f,1.1f)),.5f,0,.05f},5,false);
                fine(tray).cone(at+Up*.065f,at+Up*.10f,.066f,0,{tint(tone,rng.range(.9f,1.1f)),.5f,0,.05f},5,false);
            }
        }
        facePanel(g,{x+.155f,0,z-.10f},2.1f,.05f,{cloth,.7f});
    }
}

void flowers(Geo g,unsigned seed,int detail) { // Buckets on two steps.
    if (g.fixture({.8f,1.9f},.9f,{},Fixture::Reel) || detail>=2) return;
    const Mat wood{0x6f5238,.75f};
    block(g,{-.2f,0,0},{.4f,1.9f,.32f},wood);
    if (detail) return block(g,{0,0,.2f},{.7f,1.8f,.5f},{0x7d8f4e,.9f});
    Rng rng{mixBits(seed)};
    constexpr RGB blooms[]{0xe04f6e,0xf4c542,0xf1edf5,0xa35bc4,0xef7d3b,0xd63a3a};
    for (int row=0;row<2;++row) for (int i=0;i<5;++i) {
        const V3 at{.2f-.4f*float(row),-.76f+.38f*float(i),row ? .32f : 0.f};
        g.cone(at,at+Up*.28f,.10f,.14f,steel(row ? 0x8d9998 : 0x5f7a78,.4f),7,false);
        clump(g,at+Up*.22f,.17f,Picture::Tuft,rng,0);
        const RGB tone=blooms[rng.index(6)];
        for (int b=0;b<6;++b) bloom(g,at+V3{dir(Tau*float(b)/6+float(i))*(b ? .115f : 0.f),.50f+.05f*float(b%3)},.062f,tone);
    }
}

void garments(Geo g,unsigned seed,int detail) { // A rail with clothes along Y.
    if (g.fixture({.55f,1.8f},1.6f,{},Fixture::Scooter) || detail>=2) return;
    const Mat pole=steel(0xa9b2b4,.3f);
    for (float s:{-1.f,1.f}) {
        g.beam({0,s*.85f,.05f},{0,s*.85f,1.6f},.03f,.03f,pole);
        if (!detail) fine(g).beam({-.26f,s*.85f,.05f},{.26f,s*.85f,.05f},.03f,.03f,pole);
    }
    g.beam({0,-.85f,1.6f},{0,.85f,1.6f},.03f,.03f,pole);
    if (detail) return g.box({0,0,1.05f},{.3f,1.5f,.9f},{0x6b5a66,.85f});
    Rng rng{mixBits(seed)};
    constexpr RGB tones[]{0x2f3f5c,0xc9b28f,0x7a2f36,0x3d5b4a,0xd8d3c6,0x1f2228,0xb06a2f};
    for (int i=0;i<11;++i) {
        const float y=-.72f+.144f*float(i),length=rng.range(.62f,.95f);
        g.box({0,y,1.52f-length*.5f},{.40f,.07f,length},{tones[rng.index(7)],.88f});
    }
}

void tires(Geo g,unsigned seed,int detail) {
    if (g.fixture({1.3f,1.3f},.9f,{},Fixture::Reel) || detail>=2) return;
    Rng rng{mixBits(seed)};
    for (int i=0;i<3;++i) {
        const V2 at=dir(Tau*float(i)/3+.4f)*.38f;
        const int high=2+rng.index(3);
        if (detail) {g.tube({at,0},{at,.21f*float(high)},.33f,rubber(),6); continue;}
        for (int j=0;j<high;++j) {
            const V3 low{at+V2{rng.range(-.02f,.02f),rng.range(-.02f,.02f)},.21f*float(j)};
            g.cone(low+Up*.01f,low+Up*.05f,.30f,.335f,rubber(),12,false);
            g.tube(low+Up*.05f,low+Up*.16f,.335f,rubber(),12,false);
            g.cone(low+Up*.16f,low+Up*.20f,.335f,.30f,rubber(),12,false);
        }
        const V3 top{at,.21f*float(high)-.01f};
        g.cone(top,top+Up*.001f,.30f,.19f,rubber(0x24272c),12,false);
        g.cone(top-Up*.08f,top-Up*.079f,.2f,0,{0x07090a,.9f},12,false);
    }
}

void bottles(Geo g,unsigned seed,int detail) { // Gas, in a cage.
    if (g.fixture({.6f,1.5f},1.5f,{},Fixture::Reel) || detail>=2) return;
    const Mat cage=steel(0x8b9698,.5f);
    if (detail) return g.box({0,0,.7f},{.5f,1.4f,1.4f},{0xb06a35,.5f});
    for (int i=0;i<4;++i) {
        const float y=-.54f+.36f*float(i);
        const Mat paint=lacquer((seed>>i)&1 ? 0xc9622a : 0x2f6d8c);
        g.tube({0,y,.06f},{0,y,1.05f},.145f,paint,9,false);
        g.cone({0,y,1.05f},{0,y,1.2f},.145f,.05f,paint,9,false);
        fine(g).tube({0,y,1.2f},{0,y,1.3f},.05f,steel(),6);
    }
    for (float x:{-.27f,.27f}) for (float z:{.05f,.75f,1.45f}) fine(g).beam({x,-.74f,z},{x,.74f,z},.022f,.022f,cage);
    for (float x:{-.27f,.27f}) for (int i=0;i<5;++i) fine(g).beam({x,-.74f+.37f*float(i),0},{x,-.74f+.37f*float(i),1.45f},.022f,.022f,cage);
}

void bicycle(Geo g,RGB color,int detail) { // Along X, on its stand.
    if (g.fixture({1.7f,.36f},1.02f,{},Fixture::Scooter) || detail>=2) return;
    Geo b=g.local({},0,0,.10f);
    const Mat paint=lacquer(color),bright=steel(0xaab3b5,.3f);
    for (float x:{-.52f,.52f}) {
        if (detail) {b.tube({x,-.01f,.33f},{x,.01f,.33f},.33f,rubber(),6,false); continue;}
        b.torus({x,0,.34f},{0,1,0},.315f,.018f,rubber(),12,3);
        for (int i=0;i<2;++i) {
            const V2 d=dir(Pi*float(i)/2+.3f)*.31f;
            fine(b).beam({x-d.x,0,.34f-d.y},{x+d.x,0,.34f+d.y},.006f,.006f,bright);
        }
    }
    const V3 hub{-.52f,0,.34f},crank{-.08f,0,.30f},saddle{-.22f,0,.80f},head{.36f,0,.78f},fork{.52f,0,.34f};
    if (detail) return b.beam(hub+Up*.2f,head,.05f,.16f,paint);
    for (const auto& [a,c]:{std::pair{crank,saddle},{saddle,head},{crank,head},{hub,crank},{hub,saddle},{head,fork}}) b.beam(a,c,.034f,.034f,paint);
    fine(b).beam(saddle,saddle+V3{-.03f,0,.12f},.025f,.025f,bright);
    fine(b).beam(head,head+V3{-.04f,0,.18f},.025f,.025f,bright);
    b.box(saddle+V3{-.03f,0,.14f},{.25f,.13f,.05f},dark);
    fine(b).beam(head+V3{-.02f,-.27f,.19f},head+V3{-.02f,.27f,.19f},.025f,.025f,dark);
    if (color%3==0) b.box({.56f,0,.88f},{.26f,.34f,.22f},{0x8a6238,.8f}); // A basket.
}

void moped(Geo g,RGB color,int detail) { // Along X.
    if (g.fixture({1.75f,.6f},1.1f,{},Fixture::Scooter) || detail>=2) return;
    Geo b=g.local({},0,0,.09f);
    const Mat paint=lacquer(color),black=rubber();
    for (float x:{-.62f,.62f}) {
        b.tube({x,-.05f,.23f},{x,.05f,.23f},.225f,black,detail ? 6 : 14);
        if (!detail) b.tube({x,-.055f,.23f},{x,.055f,.23f},.12f,steel(0xa9b2b4,.3f),8);
    }
    b.box({-.47f,0,.50f},{.68f,.29f,.34f},paint);
    b.box({.02f,0,.30f},{.55f,.26f,.09f},detail ? paint : Mat{0x23272b,.7f});
    b.beam({.60f,0,.28f},{.34f,0,.98f},.12f,.10f,paint);
    b.box({-.42f,0,.72f},{.68f,.27f,.11f},{0x2a2320,.65f});
    if (detail) return;
    b.quad({.36f,-.2f,.36f},{.36f,.2f,.36f},{.50f,.2f,.84f},{.50f,-.2f,.84f},paint);
    fine(b).quad({.36f,.2f,.355f},{.36f,-.2f,.355f},{.50f,-.2f,.835f},{.50f,.2f,.835f},paint);
    fine(b).beam({.34f,-.31f,1.f},{.34f,.31f,1.f},.03f,.03f,dark);
    b.ellipsoid({.41f,0,.95f},{.08f,.10f,.08f},paint,8,5);
    facePanel(fine(b),{.492f,0,.95f},.10f,.08f,{0xf4f1e2,.2f});
    b.box({.63f,0,.44f},{.36f,.14f,.05f},paint);
    fine(b).box({-.82f,0,.56f},{.03f,.16f,.07f},lacquer(0xb01f1f));
}

} // namespace

void pallets(Geo g,unsigned seed,int detail) { // Goods in film on wood.
    const float high=.55f+.2f*float(seed%4);
    if (g.fixture({1.15f,1.f},.14f+high,{},Fixture::Counter) || detail>=2) return;
    const Mat wood{0xa07f55,.85f};
    constexpr RGB loads[]{0xb89468,0x4f7896,0xc8c4b8,0xb5552f};
    const Mat load{loads[(seed>>3)%4],.6f};
    if (!detail) {
        for (int i=0;i<3;++i) g.box({0,-.42f+.42f*float(i),.05f},{1.2f,.1f,.09f},wood);
        for (int i=0;i<5;++i) fine(g).box({-.52f+.26f*float(i),0,.115f},{.12f,1.f,.025f},wood);
        const int layers=std::max(2,int(high/.28f));
        for (int j=0;j<layers;++j) for (int i=0;i<4;++i) {
            const V2 at{(i%2 ? .28f : -.28f),(i/2 ? .24f : -.24f)};
            g.box({at,.13f+high*(float(j)+.5f)/float(layers)},{.545f,.47f,high/float(layers)-.012f},{tint(load.color,.9f+.05f*float((i+j*3)%4)),load.rough});
        }
    } else block(g,{0,0,.05f},{1.1f,.95f,high},load);
}

// ---- Trees along a street, one kind to a street ----

constexpr V2 Passages[]{ // A trunk here would shut the only way behind it.
    {-1092.20f,452.51f},{-1342.50f,696.78f},{-1512.45f,1568.41f},{-1531.00f,263.16f},{-1624.73f,-948.23f},{-1823.00f,607.49f},
    {-1891.52f,747.50f},{-1904.74f,747.50f},{-1918.43f,747.49f},{-907.51f,359.66f},{12.44f,1058.93f},{892.50f,-1726.18f},
    {-907.50f,346.03f},{-907.50f,697.90f},{-1106.11f,452.51f},{-1258.98f,1027.50f},{-1618.19f,-948.23f},{-1836.22f,607.50f},
    {-2858.59f,1273.90f},{907.50f,-1663.47f}};
void streetTree(Geo g,const Species& kind,unsigned seed,int detail) {
    if (std::ranges::any_of(Passages,[&](V2 p) {return len2(p-g.frame.origin.xy())<.04f;})) return;
    Rng rng{mixBits(seed)};
    const float height=kind.height*rng.range(.92f,1.08f),lean=rng.range(-.16f,.16f);
    if (g.fixture({.2f,.2f},height*.6f,{},Fixture::Solid,1)) return; // The barricades of a race pass over this variant.
    const V3 middle{lean,lean*.5f,height-kind.rise},fork{lean*.4f,0,height-kind.rise*1.75f};
    if (detail>=2) {
        for (V3 across:{V3{1,0,0},V3{0,1,0}}) g.bough(middle,across*kind.crown,Up*kind.rise,kind.blossom ? Picture::Bloom : Picture::Crown,mixColor(kind.leaf,0xffffff,.6f));
        return;
    }
    if (detail) {
        g.cone({0,0,-.1f},middle,.09f,.04f,bark,3,false);
        return g.leafCluster(middle,{kind.crown,kind.crown,kind.rise},0,kind.leaf,rng,1,kind.blossom);
    }
    g.cone({0,0,-.1f},fork,.095f,.07f,bark,7,false);
    g.cone(fork-Up*.03f,middle+Up*(kind.rise*.4f),.07f,.02f,bark,5,false);
    const float phase=rng.range(0,Tau);
    for (int i=0;i<3;++i) {
        const V3 end=middle+V3{dir(phase+Tau*float(i)/3)*(kind.crown*.5f),kind.rise*rng.range(-.42f,.05f)};
        fine(g).cone(lerp(fork,middle,.2f*float(i)),end,.04f,.012f,bark,4,false);
        g.leafCluster(end,{kind.crown*.62f,kind.crown*.62f,kind.rise*.56f},lean,kind.leaf,Rng{rng.next()},1,kind.blossom);
    }
    g.leafCluster(middle+Up*(kind.rise*.36f),{kind.crown*.76f,kind.crown*.76f,kind.rise*.64f},lean,kind.leaf,rng,0,kind.blossom);
}

namespace {

// Soil behind a stone edge with a low rail. A car rolls over it.
void bed(const Plot& p,V2 c,V2 h,RGB leaf,bool flowers,unsigned seed) {
    if (!p.draws() || p.detail>=2) return;
    p.lay(c,h*2,p.detail ? Mat{mixColor(leaf,0x3a3a28,.5f),.95f,0,0,Surface::Rock} : soil,.03f);
    if (p.detail) return;
    kerbs(p,c,h,stone,.10f);
    Geo g=p.g;
    Rng rng{mixBits(seed)};
    const int count=int(h.x*h.y*4*1.6f);
    for (int i=0;i<count;++i) {
        const V2 at=c+V2{rng.range(-1,1)*(h.x-.2f),rng.range(-1,1)*(h.y-.2f)};
        clump(i%2 ? fine(g) : g,p.on(at,.03f),rng.range(.20f,.36f),i%4 ? Picture::Tuft : Picture::Shrub,rng,0); // From afar half of them fill a bed.
        if (flowers && i%4==0) {
            constexpr RGB blooms[]{0xf1edf5,0xf4c542,0xd9607a,0x8f6cc9};
            for (int b=0;b<3;++b) bloom(g,p.on(at+V2{rng.range(-.2f,.2f),rng.range(-.2f,.2f)},rng.range(.26f,.42f)),.05f,blooms[seed%4]);
        }
    }
    const Mat rail=steel(0x39464b,.45f);
    for (float x:{-1.f,1.f}) {
        const int posts=std::max(2,int(h.y*2/2.4f)+1);
        for (int i=0;i<posts;++i) {
            const V2 at=c+V2{x*(h.x-.05f),lerp(-h.y+.05f,h.y-.05f,float(i)/float(posts-1))};
            fine(g).beam(p.on(at),p.on(at,.38f),.028f,.028f,rail);
            if (i) fine(g).beam(p.on(at,.37f),p.on(c+V2{x*(h.x-.05f),lerp(-h.y+.05f,h.y-.05f,float(i-1)/float(posts-1))},.37f),.026f,.026f,rail);
        }
    }
}

void bench(const Plot& p,V2 at,float yaw,unsigned seed) { // Two meters along Y, looks towards +X.
    Geo g=p.at(at,yaw);
    Rng rng{mixBits(seed)};
    for (float y:{-.6f,.1f}) if (rng.index(100)<38) person(g.local({.0f,y,0}),rng.next(),true);
    if (g.fixture({.35f,1.9f},.86f,{-.05f,0,0},Fixture::Scooter) || p.detail>=2) return;
    const Mat slat{0xa87448,.6f},foot=steel(0x2c383d,.4f);
    if (p.detail) return g.box({0,0,.42f},{.46f,1.9f,.1f},slat);
    for (int i=0;i<3;++i) g.box({-.17f+.17f*float(i),0,.445f},{.145f,1.9f,.035f},slat);
    for (int i=0;i<2;++i) g.box({-.27f-.03f*float(i),0,.62f+.16f*float(i)},{.03f,1.9f,.12f},slat);
    for (float y:{-.75f,.75f}) {
        fine(g).box({-.02f,y,.215f},{.44f,.05f,.43f},foot);
        fine(g).beam({-.24f,y,.40f},{-.32f,y,.86f},.05f,.04f,foot);
    }
}

// ---- The bays ----

struct Behind {const Lot* house=nullptr; float wall=0;}; // The wall on the X axis of the bay.
Behind houseBehind(const City& city,const Lot& bay) {
    for (float back=1;back<8;back+=1.5f) {
        const V2 p=bay.base.xy()-dir(bay.yaw)*(bay.size.x*.5f+Front+back);
        for (int y=cellCoord(p.y)-1;y<=cellCoord(p.y)+1;++y) for (int x=cellCoord(p.x)-1;x<=cellCoord(p.x)+1;++x) {
            const auto cell=city.cells.find(cellKey(x,y));
            if (cell==city.cells.end()) continue;
            for (int id:cell->second.lots) {
                const Lot& house=city.lots[std::size_t(id)];
                const V2 q=rotate(p-house.base.xy(),-house.yaw),h=house.size*.5f;
                if (std::abs(q.x)<h.x && std::abs(q.y)<h.y) return {&house,h.x+rotate(house.base.xy()-bay.base.xy(),-bay.yaw).x};
            }
        }
    }
    return {};
}

void cafe(const Plot& p,const Lot& lot,const Shopfront& shop,float wall,unsigned seed) {
    const Zone zone=lot.zone;
    const Look look=lookOf(zone);
    const Style k=styleOf(zone,seed);
    const V2 h=p.h;
    const bool market=zone==Zone::Lantern,campus=zone==Zone::Helix,quay=zone==Zone::WestQuay,crown=zone==Zone::Crown;
    const bool works=zone==Zone::Kiln || zone==Zone::Breakwater;
    // The floor tells from afar where the terrace is.
    if (quay) {
        p.lay({},h*2,{0x94683f,.62f},.014f);
        if (p.near()) for (float x=-h.x+.2f;x<h.x;x+=.2f) p.lay({x,0},{.02f,2*h.y},{0x38281c,.9f},.018f);
    } else if (!market && !works) p.lay({},h*2,{crown ? 0xb7aa94u : campus ? 0xc3cac4u : 0xa9927cu,.6f,0,0,Surface::Concrete},.012f);
    const float board=seed&4 ? 1.f : -1.f;
    // The border along the walk and at both ends, in boxes that leave a way in at the middle of a long side.
    const float edge=h.x-.26f;
    if (!market) {
        const float length=works ? 1.3f : crown ? 2.3f : 1.7f,gap=crown ? .22f : .5f,run=2*h.y-.9f; // The board stands beside them.
        const int count=std::max(1,int((run+gap)/(length+gap)));
        const float pitch=run/float(count);
        for (int i=0;i<count;++i) {
            if (count>=4 && i==count/2) continue;
            const float y=-board*.45f-run*.5f+pitch*(float(i)+.5f);
            const bool blooms=!crown && (campus ? i%2==0 : true);
            plantBox(p.at({edge,y}),std::min(length,pitch-.1f),k.pot,look.leaf,blooms,crown ? .62f : .42f,seed+unsigned(i)*31u,p.detail);
        }
        if (h.x>1.5f) for (float s:{-1.f,1.f})
            plantBox(p.at({-.1f,s*(h.y-.24f)},Pi*.5f),std::min(1.8f,2*h.x-1.6f),k.pot,look.leaf,!crown,crown ? .62f : .42f,seed+unsigned(s>0 ? 7 : 9),p.detail);
    }
    const float x0=-h.x+.75f,x1=market ? h.x-.55f : edge-1.05f;
    const float y0=-h.y+(market ? .9f : 1.15f),y1=-y0;
    int first=0;
    float from=y0;
    if (market && h.y>1.9f) { // The cook stands between his counter and the house.
        const float side=seed&1 ? 1.f : -1.f;
        soupCounter(p.at({-h.x+1.25f,side*(h.y-1.35f)}),k.cloth[0],seed,p.detail);
        person(p.at({-h.x+.1f,side*(h.y-1.25f)}),mixBits(seed+5));
        p.glow({-h.x+1.6f,side*(h.y-1.35f)},2.4f,0xffa04e,.75f,2);
        first=1;
    }
    const float across=market ? 2.0f : 2.25f,along=market ? 2.0f : campus ? 3.0f : 2.35f;
    const int nx=std::max(1,int((x1-x0)/across)+1),ny=std::max(1,int((y1-from)/along)+1);
    for (int i=0;i<nx;++i) for (int j=0;j<ny;++j) {
        const V2 at{nx>1 ? lerp(x0,x1,float(i)/float(nx-1)) : (x0+x1)*.5f,ny>1 ? lerp(from,y1,float(j)/float(ny-1)) : 0.f};
        const unsigned own=mixBits(seed+unsigned(i*16+j)*7919u);
        if (market && i==nx-1 && at.y*board>h.y-1.5f) continue; // The board's.
        if (first && i==0 && at.y*(seed&1 ? 1.f : -1.f)>h.y-3.6f) continue;
        if (market) stoolTable(p,at,.3f*float(own%5),k,own);
        else if (own%9!=0) cafeTable(p,at,(own%3 ? 0.f : .35f)+Pi*.25f*float(j%2),k,own%5==0 ? 2 : crown ? 4 : 3+int(own>>5)%2,crown || (own&64),int(own>>8)%4<k.cover ? 1+int(crown ? 0 : (i+j)%2) : 0,true,own);
    }
    if (!market) person(p.at({(x0+x1)*.5f,.35f+(ny%2 ? along*.5f : 0.f)},Pi*(seed&2 ? .5f : 1.2f)),mixBits(seed+77)); // Waits on the tables.
    menuBoard(p.at({h.x-.32f,board*(h.y-.52f)},Pi*.5f),k,shop.name,shop.room,p.detail);
    if (h.y>1.6f && !crown) festoon(p,market ? h.x-.08f : h.x-.6f,wall+1.35f,-h.y+.1f,h.y-.1f,market,market ? 0xff6a3c : 0xffd59a);
    for (int i=0;i<std::max(1,int(h.y/2.4f));++i) {
        const int n=std::max(1,int(h.y/2.4f));
        p.glow({.2f,h.y*((float(i)+.5f)*2/float(n)-1)},2.9f,market ? 0xff9a52 : 0xffc88a,.55f,2.6f);
    }
}

void goods(const Plot& p,const Lot& lot,const Shopfront& shop,unsigned seed) {
    const V2 h=p.h;
    const Style k=styleOf(lot.zone,seed);
    const int n=std::max(1,int((2*h.y+.2f)/2.35f));
    const bool works=lot.zone==Zone::Kiln || lot.zone==Zone::Breakwater;
    constexpr RGB enamels[]{0xb8322f,0x2f6d8c,0xe3b23a,0x3f7a58,0xd8d5c8,0x26292e,0x7fb5b0};
    for (int i=0;i<n;++i) {
        const float y=-h.y+2*h.y*(float(i)+.5f)/float(n);
        const unsigned own=mixBits(seed+unsigned(i)*613u);
        const float back=-h.x+.62f;
        Geo at=p.at({back,y});
        switch (shop.room) {
        case 9: case 10: if ((lot.zone==Zone::Highbank || lot.zone==Zone::Northline) && i%2) flowers(at,own,p.detail); else rack(at,shop.room,k.cloth[0],own,p.detail); break;
        case 2: rack(at,2,k.cloth[0],own,p.detail); break;
        case 11: garments(at,own,p.detail); break;
        case 14:
            if (shop.name=="BIKE REPAIR") for (int b=0;b<3;++b) bicycle(p.at({back+.35f,y-.7f+.7f*float(b)},.12f),enamels[(own+unsigned(b))%7],p.detail);
            else if (i%2) bottles(at,own,p.detail);
            else tires(p.at({back+.1f,y}),own,p.detail);
            break;
        default:
            if (works) pallets(at,own,p.detail);
            else if (i%2) crates(at,{0x9a7448,.75f},1+int(own%3),p.detail);
            else plantBox(p.at({back,y}),1.6f,k.pot,lookOf(lot.zone).leaf,own&1,.5f,own,p.detail);
        }
        if (h.x>1.7f && own%3 && shop.name!="BIKE REPAIR") { // What people left beside the walk.
            const float x=h.x-.95f;
            if (own&16) moped(p.at({x,y},.2f),enamels[(own>>6)%7],p.detail);
            else for (int b=0;b<2;++b) bicycle(p.at({x,y-.3f+.6f*float(b)},.1f),enamels[((own>>6)+unsigned(b)*3)%7],p.detail);
        }
    }
    p.glow({-h.x+.8f,0},std::min(4.f,h.y+.6f),0xffdca8,.45f,2.4f);
}

void trees(const Plot& p,const Lot& lot,unsigned street,unsigned seed) {
    const V2 h=p.h;
    const RGB leaf=lookOf(lot.zone).leaf;
    const bool works=lot.zone==Zone::Kiln || lot.zone==Zone::Breakwater;
    const bool blossom=street%5==4 && seed%3==0 && (lot.zone==Zone::WestQuay || lot.zone==Zone::Lantern); // Among green ones it shows best.
    const Species& kind=StreetTrees[blossom ? 4u : street%(works ? 2u : 4u)];
    const float wide=std::min(.85f,h.x),x=h.x-wide; // Along the walk, clear of the windows.
    const int n=std::max(1,int(2*h.y/(works ? 10.5f : 7.5f)));
    const float pitch=2*h.y/float(n);
    for (int i=0;i<n;++i) {
        const unsigned own=mixBits(seed+unsigned(i)*131u);
        const float y=-h.y+pitch*(float(i)+.5f);
        const bool seat=pitch>5.4f && own%3!=0;
        const float half=std::min(4.2f,(seat ? pitch-2.6f : pitch-.5f)*.5f),middle=y-(seat ? 1.15f : 0.f);
        const float place=middle+(half-.6f)*(float(own>>8&15u)/7.5f-1)*.8f; // Trees in step look stamped.
        bed(p,{x,middle},{wide,half},leaf,(street>>4)&1,own);
        if (lot.zone==Zone::Helix && p.draws()) { // Light runs along the stone, as on the planters of the campus.
            Geo g=p.g;
            if (p.detail<2) for (float side:{-1.f,1.f}) g.beam(p.on({x+side*(wide+.09f),middle-half*.86f},.055f),p.on({x+side*(wide+.09f),middle+half*.86f},.055f),.03f,.05f,lit(0xd8f4ff,2.4f));
            p.glow({x,middle},half*.8f+.6f,0xa8dcff,.6f,1.4f);
        }
        if ((own>>4)%6) streetTree(p.at({x,place}),kind,own,p.detail);
        if (seat) bench(p,{x-.1f,y+pitch*.5f-1.2f},0,own);
    }
}

// Where the houses stand right at the walk, cloth over the windows and baskets of flowers above all heads.
void awnings(const Plot& p,const Lot& lot,unsigned seed) {
    if (!p.draws() || p.detail>=2) return;
    const auto cloths=[&]() -> std::array<RGB,4> { // Quiet ones. The first also stripes the others.
        switch (lot.zone) {
        case Zone::Crown: return {0xd8cfba,0x2f4a44,0x5b2b33,0x39424d};
        case Zone::Lantern: return {0xd9c9a4,0x8f2f2a,0xb98a3c,0x5a2a22};
        case Zone::WestQuay: return {0xd9d4c6,0x2c4a63,0x6f8a8c,0xa5604a};
        case Zone::Helix: return {0xe4e6e1,0x5f8f8a,0x8c9a9c,0xc9b98f};
        default: return {0xcfc3a5,0x4f6b57,0x7a5a48,0x4a5a70};
        }
    }();
    // Every shop has its own width, height, depth and cloth, and every third has none.
    unsigned own=mixBits(seed),last=4;
    for (float y=-p.h.y;p.h.y-y>2.2f;own=mixBits(own+1)) {
        float width=2.6f+.5f*float(own%8);
        if (p.h.y-y-width<2.2f) width=p.h.y-y; // The last one takes the rest.
        const float half=std::min(3.1f,width*.5f-.2f),reach=.85f+.1f*float(own>>4&3u),low=2.52f+.06f*float(own>>6&3u),top=low+.42f+.05f*float(own>>8&3u);
        const Geo base=p.at({0,y+width*.5f});
        y+=width;
        if ((own>>10)%3==0) continue;
        unsigned tone=(own>>13)&3u;
        if (tone==last) tone=(tone+1)&3u;
        last=tone;
        const bool striped=tone && (own>>16)%5==0;
        Geo g=base;
        const int stripes=striped && !p.detail ? int(half*2/.42f) : 1;
        for (int j=0;j<stripes;++j) {
            const float a=lerp(-half,half,float(j)/float(stripes)),b=lerp(-half,half,float(j+1)/float(stripes));
            const Mat m{cloths[j%2 ? 0 : tone],.85f,0,.03f};
            g.quad({0,b,top},{0,a,top},{reach,a,low},{reach,b,low},m);
            if (!p.detail) g.quad({0,a,top-.02f},{0,b,top-.02f},{reach,b,low-.02f},{reach,a,low-.02f},{tint(m.color,.72f),.85f,0,.10f});
            facePanel(g,{reach,(a+b)*.5f,low-.09f},b-a,.18f,m);
        }
        if (p.detail) continue;
        for (float side:{-half,half}) fine(g).beam({0,side,low},{reach,side,low},.025f,.025f,frameMetal);
        if ((own>>20)%3) continue;
        // A basket of flowers hangs beside it.
        Rng rng{own};
        const V3 hook{.55f,width*.5f,3.05f},pot=hook-Up*.62f;
        fine(g).beam({0,hook.y,hook.z},hook,.025f,.025f,frameMetal);
        fine(g).beam(hook,pot,.012f,.012f,frameMetal);
        g.cone(pot-Up*.18f,pot,.10f,.20f,{0x5a4330,.85f},7);
        clump(g,pot-Up*.06f,.34f,Picture::Tuft,rng,0);
        for (int b=0;b<5;++b) bloom(g,pot+V3{dir(Tau*float(b)/5)*.19f,rng.range(-.02f,.14f)},.065f,(own>>23)&1 ? 0xd94f6a : 0xf0c04e);
    }
}

void cycles(const Plot& p,unsigned seed) {
    constexpr RGB enamels[]{0xb8322f,0x2f6d8c,0xe3b23a,0x3f7a58,0xd8d5c8,0x26292e};
    const int n=std::min(6,int(2*p.h.y/.72f)); // From one end. The rest stays free.
    const float x=p.h.x-1.f;
    const Mat rail=steel(0x8f9a9c,.35f);
    for (int i=0;i<n;++i) {
        const float y=-p.h.y+.36f+.72f*float(i);
        const unsigned own=mixBits(seed+unsigned(i)*17u);
        if (own%4==0) continue;
        if (seed%3==0) {if (i%2==0) moped(p.at({x,y},.12f),enamels[(own>>4)%6],p.detail);}
        else bicycle(p.at({x,y},.06f),enamels[(own>>4)%6],p.detail);
    }
    if (p.near() && seed%3) for (int i=0;i<=n;++i) {
        const V2 at{x+.62f,-p.h.y+.72f*float(i)};
        Geo g=fine(p.g);
        g.beam(p.on(at),p.on(at,.62f),.03f,.03f,rail);
        if (i<n) g.beam(p.on(at,.61f),p.on(at+V2{0,.72f},.61f),.03f,.03f,rail);
    }
}

void service(const Plot& p,const Lot& lot,unsigned seed) {
    const int n=std::max(1,int(2*p.h.y/2.6f));
    for (int i=0;i<n;++i) {
        const unsigned own=mixBits(seed+unsigned(i)*97u);
        const V2 at{-p.h.x+.8f,-p.h.y+2*p.h.y*(float(i)+.5f)/float(n)};
        switch (own%6) {
        case 0: case 1: pallets(p.at(at,own&8 ? .06f : Pi*.5f),own,p.detail); break;
        case 2: cableReel(p.at(at),p.city,p.detail); break;
        case 3: collectionBin(p.at(at),lot.zone==Zone::Kiln ? 0xb5702f : 0x3f6a72,p.detail);
                collectionBin(p.at(at+V2{0,.8f}),0x5a6468,p.detail); break;
        case 4: tires(p.at(at),own,p.detail); break;
        default: bottles(p.at(at),own,p.detail);
        }
    }
}

} // namespace

void streetsideGeometry(Tile& out,const City& city,const Lot& lot,int detail) {
    std::vector<Lamp> lamps;
    const Plot p{{out.mesh,pose(lot.base,lot.yaw)},city,lot.size*.5f,detail,lamps};
    Mesh& thin=detail ? out.mesh : fine(p.g).mesh;
    const auto first=out.mesh.vertices.size(),firstThin=thin.vertices.size();
    const unsigned street=lot.seed&255u,seed=mixBits(lot.seed);
    for (float s:{-.5f,.5f}) p.lamp({p.h.x+3,s*p.h.y},7,16,.8f);
    const auto kind=static_cast<Bay>(lot.variant);
    const Behind behind=kind==Bay::Cafe || kind==Bay::Goods ? houseBehind(city,lot) : Behind{};
    const Shopfront shop=behind.house ? shopfront(*behind.house) : Shopfront{};
    switch (kind) {
    case Bay::Cafe: cafe(p,lot,shop,behind.wall,seed); break;
    case Bay::Goods: goods(p,lot,shop,seed); break;
    case Bay::Trees: trees(p,lot,street,seed); break;
    case Bay::Cycles: cycles(p,seed); break;
    case Bay::Service: service(p,lot,seed); break;
    case Bay::Awnings: awnings(p,lot,seed); break;
    }
    bake(out.mesh,first,city,lamps);
    if (&thin!=&out.mesh) bake(thin,firstThin,city,lamps);
}

// ---- Where they go ----

namespace {

// Everything that already stands or drives near the houses, by map cell.
class Taken {
    struct Box {Footprint f; float margin,round;}; // Nothing of it lies further than this from its middle.
    std::unordered_map<int,std::vector<Box>> cells;
public:
    void add(const Footprint& f,float margin) {
        const float reach=.5f*len(f.size)+margin+Deepest;
        for (int y=cellCoord(f.base.y-reach);y<=cellCoord(f.base.y+reach);++y)
            for (int x=cellCoord(f.base.x-reach);x<=cellCoord(f.base.x+reach);++x) cells[cellKey(x,y)].push_back({f,margin,reach-Deepest+margin+.1f});
    }
    // How far one gets from a point in a direction, before the first of them.
    float ahead(V3 from,V2 way,float reach) const {
        const auto near=cells.find(cellKey(cellCoord(from.x),cellCoord(from.y)));
        if (near==cells.end()) return reach;
        for (const Box& box:near->second) {
            if (const float far=reach+box.round; len2(box.f.base.xy()-from.xy())>far*far) continue;
            if (box.f.base.z>from.z+4 || box.f.base.z+std::max(box.f.height,.5f)<from.z-1) continue;
            const V2 at=rotate(from.xy()-box.f.base.xy(),-box.f.yaw),d=rotate(way,-box.f.yaw),h=box.f.size*.5f+V2{box.margin,box.margin};
            float enter=0,leave=reach;
            const auto slab=[&](float p,float v,float half) {
                if (std::abs(v)<1e-4f) {if (std::abs(p)>=half) leave=-1; return;}
                enter=std::max(enter,std::min((-half-p)/v,(half-p)/v));
                leave=std::min(leave,std::max((-half-p)/v,(half-p)/v));
            };
            slab(at.x,d.x,h.x);
            slab(at.y,d.y,h.y);
            if (enter<leave) reach=enter;
        }
        return reach;
    }
};

bool barred(V2 p) {
    return launchRoom(p,5) || std::ranges::any_of(GaragePads,[&](const Garage& garage) {return len2(p-garage.pad.p.xy())<13*13 || garage.keeps(p,3);});
}

unsigned nameSeed(const Road& road) {
    std::uint32_t name=2166136261u;
    for (char c:road.name) name=(name^std::uint8_t(c))*16777619u;
    return (name^name>>16)&255u;
}

// Runs something for each of so many things on several cores. It may only read the city.
template<class Each>
void spread(std::size_t count,const Each& each) {
    const unsigned crew=std::clamp(std::thread::hardware_concurrency(),2u,8u);
    std::vector<std::future<void>> jobs;
    std::atomic<std::size_t> next=0;
    for (unsigned i=0;i<crew;++i) jobs.push_back(std::async(std::launch::async,[&] {for (std::size_t k=next++;k<count;k=next++) each(k);}));
    for (auto& job:jobs) job.get();
}

// Where no house front took the strip, beds of trees and bikes run along the walk: beside yards, side walls and squares.
void lineKerbs(City& city,Taken& taken) {
    constexpr float step=.5f,depth=2.2f;
    const auto lined=[&](std::size_t id) {
        const Road& road=city.roads[id];
        return road.deck==Deck::Ground && !road.oneWay && int(id)!=city.garage.road && (road.kind==Street::Local || road.kind==Street::Avenue);
    };
    const auto stationsOf=[](const Road& road) {return std::max(0,int((road.length()-28)/step));};
    const auto rim=[](const Road& road,float side,float s) {
        const V2 along=road.tangent(s).xy();
        return road.at(s).xy()+V2{-along.y,along.x}*(side*(road.halfWidth+Curb::channel+Walk));
    };
    // The street, the land and the water decide first, for all roads at once.
    std::vector<std::vector<char>> fit(city.roads.size()*2);
    spread(fit.size(),[&](std::size_t k) {
        const std::size_t id=k/2;
        if (!lined(id)) return;
        const Road& road=city.roads[id];
        const float side=k%2 ? 1.f : -1.f;
        fit[k].resize(std::size_t(stationsOf(road)));
        for (std::size_t i=0;i<fit[k].size();++i) {
            const float s=14+float(i)*step;
            const V2 along=unit(road.tangent(s).xy()),out=V2{-along.y,along.x}*side,p=rim(road,side,s);
            if (p.y>CityEdge || barred(p) || waterAt(p) || waterAt(p+out*8)) continue;
            if (std::ranges::any_of(road.driveways,[&](const Road::Driveway& way) {return way.side==side && std::abs(way.s-s)<way.width*.5f+2;})) continue;
            const float ground=city.landHeight(p);
            if (std::abs(ground-road.at(s).z)>.6f || std::abs(city.landHeight(p+out*depth)-ground)>.35f) continue;
            const Hit hit=city.sample({p+out*depth,ground});
            fit[k][i]=hit.valid() && hit.road==int(id);
        }
    });
    for (std::size_t id=0;id<city.roads.size();++id) {
        if (!lined(id)) continue;
        const Road& road=city.roads[id];
        const int stations=stationsOf(road);
        for (float side:{-1.f,1.f}) {
            const auto clear=[&](int i) {
                if (!fit[id*2+std::size_t(side>0)][std::size_t(i)]) return false;
                const float s=14+float(i)*step;
                const V2 along=unit(road.tangent(s).xy()),p=rim(road,side,s);
                return taken.ahead({p,city.landHeight(p)},V2{-along.y,along.x}*side,depth+.8f)>=depth+.8f;
            };
            Rng rng{mixBits(unsigned(id)*2+unsigned(side>0)+0x1b7u)};
            for (int a=0;a<stations;) {
                const float s0=14+float(a)*step;
                if (!clear(a)) {++a; continue;}
                const int most=16+2*rng.index(8);
                int b=a+1;
                const V2 start=unit(road.tangent(s0).xy());
                while (b<stations && b-a<most && dot(start,unit(road.tangent(14+float(b)*step).xy()))>.9998f && clear(b)) ++b;
                const float s1=14+float(b-1)*step;
                const V2 p=rim(road,side,s0),q=rim(road,side,s1),along=unit(q-p),out=V2{-along.y,along.x}*side;
                const int roll=rng.index(100);
                if (s1-s0>=2.5f && roll<72) {
                    const V2 at=(p+q)*.5f+out*(depth*.5f);
                    const auto cell=city.cells.find(cellKey(cellCoord(at.x),cellCoord(at.y)));
                    if (cell!=city.cells.end()) {
                        Lot bay{{{at,city.landHeight(at)},{depth,len(q-p)},heading(out),.1f,Fixture::Solid,std::uint8_t(roll<66 ? Bay::Trees : Bay::Cycles)},zoneAt(at)};
                        bay.use=Lot::Use::Streetside;
                        bay.seed=(siteSeed(at)&~255u)|nameSeed(road);
                        cell->second.yards.push_back(bay);
                        taken.add(bay,1.2f);
                    }
                }
                a=b+3+2*rng.index(6);
            }
        }
    }
}

} // namespace

void streetsideLots(City& city) {
    Taken taken;
    for (const Lot& lot:city.lots) taken.add(lot.solid(lot.base.z),lot.landmark==Landmark::None ? .4f : 5.f);
    for (const Lot& place:city.civic) taken.add(place,3);
    for (const auto& [key,cell]:city.cells) {
        for (const Lot& tower:cell.towers) taken.add(tower,1);
        for (const Lot& yard:cell.yards) taken.add(yard,.4f);
        // Two files of people pass behind whatever stands on the walk.
        for (const Footprint& f:cell.fixtures) taken.add(f,1.5f);
    }
    std::vector<Footprint> kept;
    reserveForecourts(city,kept);
    reserveCrossings(city,kept);
    for (const Footprint& f:kept) taken.add({f.base,f.size,f.yaw,3},1);
    for (const StorySite& site:stories()) taken.add({site.p,{18,18},0,3},0);
    taken.add({city.garage.p,{150,130},city.garage.yaw,3},0);
    constexpr float step=.5f;
    const std::size_t count=city.lots.size();
    const auto faceOf=[](const Lot& house) {return pose(house.base+V3{dir(house.yaw)*(house.size.x*.5f),0},house.yaw);};
    const auto across=[](const Lot& house,int i) {const int pieces=int(house.size.y/step); return (float(i)+.5f)*step-.5f*float(pieces)*step;};
    // The street before each house and before each piece of it, for all houses at once.
    struct View {int front=-1; std::vector<Hit> pieces;}; // Near a corner the closest street may be the other one.
    std::vector<View> views(count);
    spread(count,[&](std::size_t id) {
        const Lot& house=city.lots[id];
        if (house.landmark!=Landmark::None || house.base.y>CityEdge || house.size.y<6) return;
        const Frame face=faceOf(house);
        View& view=views[id];
        for (float y:{0.f,.35f,-.35f}) {
            const Hit street=city.sample(face.point({6,y*house.size.y,0}));
            if (view.front<0 && street.valid() && std::abs(cross(unit(street.tangent.xy()),face.x.xy()))>.985f) view.front=street.road;
        }
        if (view.front<0) return;
        view.pieces.resize(std::size_t(house.size.y/step));
        for (std::size_t i=0;i<view.pieces.size();++i) view.pieces[i]=city.sample(face.point({Front,across(house,int(i)),0}));
    });
    for (std::size_t id=0;id<count;++id) {
        const Lot& house=city.lots[id];
        const int front=views[id].front;
        if (front<0) continue;
        const Frame face=faceOf(house);
        const V2 out=face.x.xy();
        const Road& road=city.roads[std::size_t(front)];
        if (road.deck!=Deck::Ground || road.oneWay || (road.kind!=Street::Local && road.kind!=Street::Avenue)) continue;
        const Shopfront shop=shopfront(house);
        taken.add({face.point({Deepest*.5f,house.use==Lot::Use::Infill ? 0.f : shop.shift+shop.door,0}),{Deepest,2*DoorWay},house.yaw,3},0);
        const bool infill=house.use==Lot::Use::Infill;
        // Metres free in front of each piece of the house.
        const int pieces=int(house.size.y/step);
        std::vector<float> deep(std::size_t(pieces),0.f);
        std::vector<bool> tight(std::size_t(pieces),false); // The house stands right at the walk.
        for (int i=0;i<pieces;++i) {
            const float y=across(house,i);
            if (std::abs(y-(infill ? 0.f : shop.shift+shop.door))<DoorWay) continue;
            const V3 from=face.point({Front,y,0});
            const Hit& hit=views[id].pieces[std::size_t(i)];
            if (!hit.valid() || hit.road<0 || barred(from.xy())) continue;
            const Road& at=city.roads[std::size_t(hit.road)];
            const float along=hit.s,rim=dot(hit.p.xy()-from.xy(),out)-at.halfWidth-Curb::channel-Walk;
            // Drivers have to see around a corner and into a driveway.
            if (&at!=&road || along<11 || along>at.length()-11) continue;
            const float side=hit.offset>0 ? 1.f : -1.f;
            if (std::ranges::any_of(at.driveways,[&](const Road::Driveway& way) {return way.side==side && std::abs(way.s-along)<way.width*.5f+1.5f;})) continue;
            tight[std::size_t(i)]=rim<1.4f && rim>-1.6f;
            if (rim<1.4f) continue;
            const float far=taken.ahead(from,out,std::min(rim,Deepest)+.3f)-.3f;
            if (far<1.4f || std::abs(city.landHeight(from.xy())-city.landHeight(from.xy()+out*far))>.35f) continue;
            deep[std::size_t(i)]=far;
        }
        const auto place=[&](int a,int b,Bay kind) {
            float room=Deepest;
            for (int i=a;i<b;++i) room=std::min(room,deep[std::size_t(i)]);
            // Trees and bikes line the walk. All else stands against the house.
            const float full=kind==Bay::Goods ? Deepest : kind==Bay::Cafe ? 6.2f : kind==Bay::Service ? 2.6f : 2.4f;
            const bool outer=kind==Bay::Trees || kind==Bay::Cycles;
            const float inner=std::max(0.f,room-full)*(outer ? 1.f : kind==Bay::Cafe ? .7f : 0.f);
            room=std::min(room-inner,full);
            const auto row=[&](float back,Bay what) {
                const V2 at=face.point({Front+back+room*.5f,(float(a+b)*.5f)*step-.5f*float(pieces)*step,0}).xy();
                const auto cell=city.cells.find(cellKey(cellCoord(at.x),cellCoord(at.y)));
                if (cell==city.cells.end()) return;
                Lot bay{{{at,city.landHeight(at)},{room,float(b-a)*step-.1f},house.yaw,.1f,Fixture::Solid,std::uint8_t(what)},zoneAt(at)};
                bay.use=Lot::Use::Streetside;
                bay.seed=(siteSeed(at)&~255u)|nameSeed(road);
                cell->second.yards.push_back(bay);
                taken.add(bay,1.2f);
            };
            row(inner,kind);
            // A deep forecourt of the campus gets a second row of trees, with a way for people between the two.
            if (house.zone==Zone::Helix && outer && inner>=room+2.6f) row(inner-room-2.6f,Bay::Trees);
        };
        const auto hang=[&](int a,int b) {
            const V3 at=face.point({1.1f,(float(a+b)*.5f)*step-.5f*float(pieces)*step,0});
            const auto cell=city.cells.find(cellKey(cellCoord(at.x),cellCoord(at.y)));
            if (cell==city.cells.end()) return;
            Lot bay{{{at.xy(),city.landHeight(at.xy())},{.1f,float(b-a)*step-.1f},house.yaw,.1f,Fixture::Solid,std::uint8_t(Bay::Awnings)},zoneAt(at.xy())};
            bay.use=Lot::Use::Streetside;
            bay.seed=siteSeed(at.xy());
            cell->second.yards.push_back(bay);
        };
        const auto shopAt=[&](int i) {
            const float y=(float(i)+.5f)*step-.5f*float(pieces)*step;
            return !infill && !shop.closed && std::abs(y-shop.shift)<shop.half+(serves(house.zone,shop.room) ? 3.f : 0.f);
        };
        Rng rng{mixBits(house.seed^0x5e77a1u)};
        const bool works=house.zone==Zone::Kiln || house.zone==Zone::Breakwater;
        if (!infill && !works && rng.index(100)<85) for (int a=0;a<pieces;) {
            const auto bare=[&](int i) {return tight[std::size_t(i)] && std::abs((float(i)+.5f)*step-.5f*float(pieces)*step-shop.shift)>shop.half+.4f;};
            int b=a;
            while (b<pieces && bare(b)) ++b;
            if (b-a>=6) hang(a,b);
            a=std::max(b,a+1);
        }
        for (int a=0;a<pieces;) {
            if (deep[std::size_t(a)]<=0) {++a; continue;}
            const bool own=shopAt(a);
            // A bay keeps one depth, but may lose a little of it on the way.
            int b=a;
            float low=99,high=0;
            const int most=own ? 22 : 30;
            while (b<pieces && b-a<most && deep[std::size_t(b)]>0 && shopAt(b)==own) {
                low=std::min(low,deep[std::size_t(b)]);
                high=std::max(high,deep[std::size_t(b)]);
                if (high-low>1.2f) break;
                ++b;
            }
            const float length=float(b-a)*step;
            const int roll=rng.index(100);
            if (own && length>=2.3f) {
                const bool food=serves(house.zone,shop.room) && length>=3 && deep[std::size_t(a)]>2.2f;
                place(a,b,food ? Bay::Cafe : Bay::Goods);
            } else if (!own && length>=2.f) {
                if (works) {if (roll<80) place(a,b,roll<58 ? Bay::Service : roll<70 ? Bay::Trees : Bay::Cycles);}
                else if (roll<70) place(a,b,Bay::Trees);
                else if (roll<84) place(a,std::min(b,a+12),Bay::Cycles);
            }
            a=std::max(b,a+1)+(b-a<most ? 0 : 1);
        }
    }
    lineKerbs(city,taken);
}

} // namespace night

#include "NSMesh.h"
#include "NSSkyport.h"
#include "NSSpeedway.h"

// What fills an open place of 16 m and more, inside a block or on open land.
// Nothing here adds a real lamp, those belong to the streets. A place paints
// its light on the paving and bakes it into whatever stands there.
namespace night {
namespace {

constexpr float Lane=6.4f; // Two of these cross every place and stay free of solids.
constexpr float Ring=9.4f; // From 30 m on they widen to this radius around a tall thing in the middle.

constexpr Mat frameMetal{0x26363e,.39f,.58f,0,Surface::Metal};
constexpr Mat brushed{0xa1adae,.32f,.71f,0,Surface::Metal};
constexpr Mat stone{0xb7afa0,.64f,0,.02f,Surface::Concrete};
constexpr Mat basalt{0x48545a,.47f,0,0,Surface::Concrete};
constexpr Mat soil{0x5e4c39,.94f,0,0,Surface::Rock};
constexpr Mat turf{0x40582f,.86f,0,0,Surface::Rock};
constexpr Mat sand{0x9c8a62,.9f,0,0,Surface::Concrete};
constexpr Mat bark{0x62564b,.82f};
constexpr Mat dark{0x14191d,.72f};
constexpr Mat white{0xdcdfdc,.5f,.05f,.05f};
constexpr Mat netting{0x7d8b94,1,0,.09f,Surface::Shade};
constexpr Mat water{0x1f6f86,.10f,.27f,.34f,Surface::Water};
constexpr Mat paint{0xd9d9c9,.51f,0,.05f,Surface::Marking};
constexpr Mat yellow{0xe9b248,.54f,0,.05f,Surface::Marking};
constexpr Mat crane{0xe8a21f,.45f,.3f,.06f};

struct Look {RGB paving,paint,glow,leaf;};
Look lookOf(Zone zone) {
    switch (zone) {
    case Zone::Lantern: return {0xbb9780,0xaa3439,0xff9d5c,0x5f8a55};
    case Zone::Helix: return {0x98acad,0x16757e,0x5ff0e0,0x74a07c};
    case Zone::WestQuay: return {0xa7a7a0,0x326187,0x86d4ff,0x8d9a58};
    case Zone::Breakwater: return {0x8d908a,0xba8c37,0xffd07a,0x8d9054};
    case Zone::Kiln: return {0x918d81,0xbc5c28,0xffb45e,0x8d9054};
    case Zone::Northline: return {0xa39a98,0x826486,0xc9a4ff,0x6f9a5c};
    case Zone::Highbank: return {0xb4b1a4,0x3f6b52,0xffe2a6,0x5c8f58};
    case Zone::Speedway: return {0xa9a59b,0xb8402f,0xffd9a0,0x5f8a50};
    default: return {0xb9b09f,0x325349,0xffda96,0x5f8f5c};
    }
}
constexpr std::array<int,4> HotelRoom{13,2,4,7};

// A rectangle on the land with its own axes. Corners are turned so that the
// lanes always pass their -X and -Y sides.
struct Plot {
    Geo g;
    const City& city;
    V2 h; // Half size.
    int detail;
    std::vector<Lamp>& lamps; // Only for baking. Their power is a brightness, not lumens.
    float ceiling=1e9f; // Under a viaduct nothing stands taller than this, and no tree grows.
    bool covered() const {return ceiling<1e9f;}
    bool draws() const {return !g.mesh.fixturesOnly();}
    bool near() const {return draws() && !detail;}
    V3 on(V2 p,float up=0) const {
        return {p,city.landHeight(g.frame.point({p,0}).xy())-g.frame.origin.z+up};
    }
    Geo at(V2 p,float yaw=0) const {return g.local(on(p),yaw);}
    Geo tilted(V2 p,float yaw=0) const {return onGrade(g,city,p,yaw);}
    void lay(V2 p,V2 size,Mat m,float lift=.009f,float repeat=2) const {groundPatch(g,city,p,size,m,repeat,lift);}
    void lamp(V2 p,float high,float reach,float power) const {
        if (draws()) lamps.push_back({g.frame.point(on(p,high)),0xffffff,reach,power});
    }
    void glow(V2 p,float radius,RGB color,float power,float high=2.8f) const {
        lamp(p,high,radius*1.4f,power*2.2f);
        if (draws() && detail<2) lightPool(tilted(p),radius,color,power,detail ? 6 : 14);
    }
    Plot turned() const {return {g.local({},Pi*.5f),city,{h.y,h.x},detail,lamps,ceiling};}
    Plot part(V2 center,V2 half) const {return {g.local({center,0}),city,half,detail,lamps,ceiling};}
    float cut() const { // How far the ring reaches into a corner along the lanes.
        return std::min(h.x,h.y)>=15 ? std::sqrt(Ring*Ring-Lane*Lane*.25f)-Lane*.5f : 0;
    }
    Plot corner(int i) const {
        const V2 w=(h-V2{Lane,Lane}*.5f)*.5f;
        const V2 p{(i==0 || i==3 ? 1.f : -1.f)*(Lane*.5f+w.x),(i<2 ? 1.f : -1.f)*(Lane*.5f+w.y)};
        return {g.local({p,0},float(i)*Pi*.5f),city,i%2 ? V2{w.y,w.x} : w,detail,lamps,ceiling};
    }
};

// A box without its underside, for shapes that stand on the ground.
void block(Geo g,V3 foot,V3 size,Mat m) {
    const V3 center=foot+Up*(size.z*.5f);
    for (int i=0;i<4;++i) {
        const V2 half=i%2 ? V2{size.y,size.x}*.5f : size.xy()*.5f;
        facePanel(g.local(center,float(i)*Pi*.5f),{half.x,0,0},half.y*2,size.z,m);
    }
    const V3 u{size.x*.5f,0,0},v{0,size.y*.5f,0},top=center+Up*(size.z*.5f);
    g.quad(top-u-v,top+u-v,top+u+v,top-u+v,m,size.xy());
}

void line(const Plot& p,V2 a,V2 b,float width,Mat m,float lift=.013f) {
    const V2 d=b-a;
    p.lay((a+b)*.5f,{std::max(std::abs(d.x),width),std::max(std::abs(d.y),width)},m,lift);
}

void outline(const Plot& p,V2 c,V2 h,float width,Mat m,float lift=.013f) {
    for (float s:{-1.f,1.f}) {
        line(p,c+V2{-h.x,s*h.y},c+V2{h.x,s*h.y},width,m,lift);
        line(p,c+V2{s*h.x,-h.y},c+V2{s*h.x,h.y},width,m,lift);
    }
}

// A flat ribbon along a circle, or a whole disc when it reaches the center.
void arc(const Plot& p,V2 c,float inner,float outer,float from,float to,int steps,Mat m,float lift=.014f) {
    if (!p.draws()) return;
    Geo g=p.g;
    for (int i=0;i<=steps;++i) {
        const V2 d=dir(lerp(from,to,float(i)/float(steps)));
        const V2 a=c+d*inner,b=c+d*outer;
        const auto k=g.vertex(p.on(a,lift),Up,a*.5f,m);
        g.vertex(p.on(b,lift),Up,b*.5f,m);
        if (!i) continue;
        g.face(k-2,k-1,k+1);
        g.face(k-2,k+1,k);
    }
}

void kerb(const Plot& p,V2 a,V2 b,Mat m=stone,float rise=.09f) {
    if (!p.near()) return;
    Geo g=p.g;
    const V2 side=right(unit(b-a))*.08f;
    const V3 a0=p.on(a-side,rise),a1=p.on(a+side,rise),b0=p.on(b-side,rise),b1=p.on(b+side,rise),down=Up*(-rise-.04f);
    g.quad(a0,b0,b1,a1,m,{len(b-a),.16f});
    g.quad(a0+down,b0+down,b0,a0,m,{len(b-a),.13f});
    g.quad(b1+down,a1+down,a1,b1,m,{len(b-a),.13f});
}

void kerbs(const Plot& p,V2 c,V2 h,Mat m=stone,float rise=.09f) {
    const V2 q[]{c-h,c+V2{h.x,-h.y},c+h,c+V2{-h.x,h.y}};
    for (int i=0;i<4;++i) kerb(p,q[i],q[(i+1)%4],m,rise);
}

// Fill a corner up to the ring, with a kerb all the way round.
void field(const Plot& c,float cut,Mat m,Mat edge=stone) {
    if (c.detail>=2) return;
    const V2 s=c.h*2;
    if (cut<=0) {
        c.lay({},s,m,.012f);
        return kerbs(c,{},c.h-V2{.08f,.08f},edge);
    }
    c.lay({0,cut*.5f},{s.x,s.y-cut},m,.012f);
    c.lay({cut*.5f,-c.h.y+cut*.5f},{s.x-cut,cut},m,.012f);
    if (!c.draws()) return;
    const V2 center=-c.h-V2{Lane,Lane}*.5f;
    const float from=std::atan2(Lane*.5f,cut+Lane*.5f),to=Pi*.5f-from;
    const int steps=c.detail ? 3 : 7;
    Geo g=c.g;
    const auto apex=g.vertex(c.on(-c.h+V2{cut,cut},.012f),Up,V2{cut,cut}*.5f,m);
    V2 last{};
    auto before=apex;
    for (int i=0;i<=steps;++i) {
        const V2 p=center+dir(lerp(from,to,float(i)/float(steps)))*Ring;
        const auto k=g.vertex(c.on(p,.012f),Up,(p+c.h)*.5f,m);
        if (i) {
            g.face(apex,k,before);
            kerb(c,last,p,edge);
        }
        last=p;
        before=k;
    }
    kerb(c,{-c.h.x+cut,-c.h.y+.08f},{c.h.x,-c.h.y+.08f},edge);
    kerb(c,{c.h.x-.08f,-c.h.y},{c.h.x-.08f,c.h.y},edge);
    kerb(c,{c.h.x,c.h.y-.08f},{-c.h.x,c.h.y-.08f},edge);
    kerb(c,{-c.h.x+.08f,c.h.y},{-c.h.x+.08f,-c.h.y+cut},edge);
}

// A park tree. Only the trunk is solid.
void tree(Geo g,float height,RGB leaf,bool flowers,Rng rng,int detail) {
    if (g.fixture({.36f,.36f},height*.55f)) return;
    const float lean=rng.range(-.3f,.3f),crown=height*.31f;
    const V3 fork{lean*.4f,0,height*.32f},top{lean,-lean,height*.68f};
    if (detail>=2) {
        g.bough(top,{crown,0,0},Up*(height*.32f),flowers ? Picture::Bloom : Picture::Crown,0xdfeccf);
        g.bough(top,{0,crown,0},Up*(height*.32f),flowers ? Picture::Bloom+1 : Picture::Crown+1,0xdfeccf);
        return;
    }
    if (detail) {
        g.cone({0,0,-.1f},top,.18f,.05f,bark,3,false);
        g.leafCluster(top,{crown,crown,height*.29f},0,leaf,rng,1,flowers);
        return;
    }
    g.cone({0,0,-.1f},fork,.15f,.10f,bark,7,false);
    g.cone(fork-Up*.05f,top,.10f,.03f,bark,5,false);
    const float phase=rng.range(0,Tau);
    for (int i=0;i<4;++i) {
        const V2 d=dir(phase+Tau*float(i)/4+rng.range(-.3f,.3f));
        const V3 start=lerp(fork,top,.17f*float(i)),end{d*(crown*.54f),height*rng.range(.55f,.68f)};
        g.cone(start,end,.06f,.015f,bark,4,false);
        g.leafCluster(end,{crown*.70f,crown*.70f,height*.18f},lean,leaf,Rng{rng.next()},i%2,flowers);
    }
    g.leafCluster(top+Up*(height*.09f),{crown*.76f,crown*.76f,height*.20f},lean,leaf,rng,0,flowers);
}

void hedge(const Plot& p,V2 a,V2 b,RGB leaf,float height=.92f) {
    const float length=len(b-a);
    if (length<1.5f) return;
    Geo g=p.tilted((a+b)*.5f,heading(b-a));
    if (g.fixture({length,.66f},height) || p.detail>=2) return;
    const Mat core{mixColor(leaf,0x18251a,.66f),.92f,0,.02f};
    block(g,{0,0,-.04f},{length-.12f,p.detail ? .46f : .28f,height*(p.detail ? .92f : .60f)},core);
    if (p.detail) return;
    const RGB tone=mixColor(leaf,0xffffff,.62f);
    const int clumps=std::max(2,int(length/.80f));
    const float pitch=length/float(clumps);
    Rng rng{std::uint32_t(clumps)*0x9e37u+std::uint32_t(std::lround(8*std::abs(a.x+3*a.y)))};
    // Leaves of both faces and across the top reach into each other, so the hedge ends in twigs and not in lobes.
    for (int i=0;i<clumps;++i) for (int face:{-1,0,1}) {
        const float x=-.5f*length+pitch*(float(i)+(face ? .5f : rng.range(.25f,.75f)));
        const float top=height*(face ? rng.range(.94f,1.10f) : rng.range(1.02f,1.18f));
        plantSheet(g,{x,.30f*float(face),-.06f},{x+rng.range(-.06f,.06f),.17f*float(face),top},
                   face ? V3{(rng.index(2) ? .5f : -.5f)*std::min(1.9f*pitch,length*.5f),0,0} : V3{rng.range(-.25f,.25f),.24f,0},
                   Picture::Shrub+rng.index(2),tint(tone,rng.range(.88f,1.10f)));
    }
}

// A post with a glowing head. It falls like a bench does, in one piece.
void globe(const Plot& p,V2 at,RGB color,float height=3.3f) {
    Geo g=p.at(at);
    if (g.fixture({.18f,.18f},height,{},Fixture::Bench) || p.detail>=2) return;
    if (p.detail) {
        p.lamp(at,height,height*1.6f,1.8f);
        return g.cone({0,0,height-.4f},{0,0,height},.2f,.2f,lit(color,2.6f),3,false);
    }
    if (!g.mesh.loose) p.glow(at,height*1.35f,color,.80f,height);
    g.cone({},{0,0,height-.36f},.07f,.045f,frameMetal,5,false);
    g.cone({0,0,height-.46f},{0,0,height-.05f},.05f,.20f,lit(color,3.f),8,false);
    g.cone({0,0,height-.05f},{0,0,height},.27f,.25f,frameMetal,8);
}

void crates(Geo g,Mat wood,int high,int detail) {
    if (g.fixture({.66f,.50f},.34f*float(high),{},Fixture::Reel) || detail) return;
    for (int i=0;i<high;++i) {
        Geo box=g.local({0,0,.34f*float(i)},i%2 ? .16f : -.07f);
        // Three slats to a side between posts, dark behind them.
        box.box({0,0,.15f},{.57f,.41f,.27f},{tint(wood.color,.34f),.9f});
        for (int s=0;s<4;++s) {
            Geo side=box.local({},Pi*.5f*float(s));
            const float out=s%2 ? .23f : .31f,wide=s%2 ? .62f : .46f;
            for (float z:{.055f,.155f,.255f}) facePanel(side,{out,0,z},wide,.078f,{tint(wood.color,.90f+.10f*float((s+i+int(z*10))%3)),wood.rough});
        }
        for (float x:{-.29f,.29f}) for (float y:{-.21f,.21f}) box.box({x,y,.155f},{.036f,.036f,.31f},wood);
    }
    // Fruit on top, one row across the other.
    const RGB fruit=high%2 ? 0xd98a2e : 0xb8402f;
    for (int i=0;i<8;++i) {
        const V3 p{i<6 ? -.19f+.19f*float(i%3) : -.09f+.18f*float(i-6),i<6 ? -.095f+.19f*float(i/3) : 0.f,.34f*float(high)-(i<6 ? .02f : -.09f)};
        const Mat peel{tint(fruit,.86f+.09f*float(i*5%4)),.5f,0,.06f};
        g.cone(p,p+Up*.055f,.092f,.075f,peel,6,false);
        g.cone(p+Up*.055f,p+Up*.098f,.075f,0,peel,6,false);
    }
}

// A table with stools, and a parasol when it has a color.
void tableSet(Geo g,Mat top,RGB cloth,RGB glow,int detail) {
    if (g.fixture({1.2f,1.2f},.78f,{},Fixture::Bench) || detail>=2) return;
    if (cloth) {
        const Mat shade{cloth,.8f,0,.10f};
        if (detail) return g.cone({0,0,2.15f},{0,0,2.75f},1.45f,.05f,shade,4,false);
        g.tube({0,0,.74f},{0,0,2.7f},.03f,brushed,4,false);
        for (int i=0;i<8;++i) { // Panels in turn, with the lining lit from the table.
            const V2 a=dir(Tau*float(i)/8)*1.5f,b=dir(Tau*float(i+1)/8)*1.5f;
            g.tri({a,2.15f},{b,2.15f},{0,0,2.76f},i%2 ? shade : Mat{0xefe6d4,.8f,0,.10f});
        }
        g.cone({0,0,2.02f},{0,0,2.16f},.16f,.04f,lit(glow,2.4f),6,false);
    } else if (detail) return;
    g.cone({},{0,0,.72f},.22f,.04f,frameMetal,5,false);
    g.cone({0,0,.71f},{0,0,.77f},.40f,.42f,top,8,false);
    g.cone({0,0,.77f},{0,0,.771f},.42f,0,top,8,false);
    for (int i=0;i<3;++i) {
        const V2 q=dir(Tau*float(i)/3+.4f)*.66f;
        const Mat m=i ? frameMetal : top;
        g.cone({q,0},{q,.44f},.11f,.17f,m,5,false);
        g.cone({q,.44f},{q,.441f},.17f,0,m,5,false);
    }
}

// Bulbs or paper lanterns on a sagging wire.
void lights(Geo g,V3 a,V3 b,float sag,int count,bool lanterns,RGB color,int detail) {
    if (g.mesh.fixturesOnly() || detail>=2) return;
    V3 last=a;
    for (int i=1;i<=count+1;++i) {
        const float t=float(i)/float(count+1);
        const V3 p=lerp(a,b,t)-Up*(sag*4*t*(1-t));
        if (!detail) g.tube(last,p,.014f,dark,3,false);
        last=p;
        if (i>count || (detail && i%2==0)) continue;
        const Mat paper=lit(i%3 ? color : mixColor(color,0xffe2a0,.55f),lanterns ? 1.7f : 3.f);
        if (detail) g.tri(p-Up*.75f,p+V3{.3f,.3f,-.1f},p-V3{.3f,.3f,.1f},paper);
        else if (!lanterns) g.cone(p-Up*.20f,p,.09f,.02f,paper,4,false);
        else {
            g.cone(p-Up*.13f,p-Up*.02f,.14f,.02f,dark,4,false);
            g.cone(p-Up*.36f,p-Up*.12f,.30f,.15f,paper,6,false);
            g.cone(p-Up*.62f,p-Up*.36f,.16f,.30f,paper,6,false);
        }
    }
}

void post(Geo g,float height,Mat m,int detail,float radius=.09f) {
    if (g.fixture({radius*2,radius*2},height) || detail>=2) return;
    g.cone({0,0,-.05f},{0,0,height},radius,radius*.7f,m,detail ? 3 : 6,!detail);
}

// Floodlight heads on a mast, +X towards the field.
void floodlight(Geo g,float height,int detail) {
    if (g.fixture({.44f,.44f},height)) return;
    g.cone({0,0,-.1f},{0,0,height},.19f,.10f,steel(0x5c6a74),detail>=2 ? 3 : detail ? 4 : 8,false);
    Geo head=g.local({.36f,0,height-.05f},0,-.62f);
    if (detail) return facePanel(head,{},2.5f,1.1f,lit(0xe9f3ff,3.2f));
    head.box({-.06f,0,0},{.14f,2.6f,1.2f},dark);
    for (float z:{-.29f,.29f}) for (float y:{-.84f,0.f,.84f})
        facePanel(head,{.02f,y,z},.70f,.46f,lit(0xe9f3ff,4.4f));
    g.box({.14f,0,height-.12f},{.34f,.2f,.16f},frameMetal);
    g.box({0,0,height*.42f},{.44f,.24f,.5f},frameMetal);
}

// ---- What stands in the middle of the ring, or in one corner of a small place ----

void basinRim(Geo g,float radius,Mat rim,Mat light,int detail) {
    const int sides=detail ? 10 : 28;
    g.tube({0,0,-.15f},{0,0,.46f},radius,rim,sides,false);
    if (!detail) g.tube({0,0,.33f},{0,0,.38f},radius+.012f,light,sides,false);
    g.cone({0,0,.46f},{0,0,.465f},radius,radius-.45f,rim,sides,false);
    g.cone({0,0,.42f},{0,0,.425f},radius-.40f,0,water,sides,false);
}

void fountain(Geo g,const Look& k,int detail) {
    g.fixture({3.9f,3.9f},.48f);
    if (g.fixture({1.1f,1.1f},4.2f)) return;
    const Mat light=lit(k.glow,1.7f);
    // The lamps in the rims shine through the water.
    const auto fall=[&](float body) {return torn(mixColor(0xe6f4ff,k.glow,.22f),3.4f,.62f,body,2.62f);};
    if (detail>=2) return g.cone({},{0,0,4.4f},.9f,.1f,light,3,false);
    basinRim(g,2.7f,stone,light,detail);
    g.cone({0,0,.3f},{0,0,3.f},.34f,.14f,stone,detail ? 4 : 10,false);
    for (int i=0;i<2;++i) {
        const float z=i ? 2.7f : 1.55f,r=i ? .74f : 1.34f;
        g.cone({0,0,z-.34f},{0,0,z},.16f,r,stone,detail ? 6 : 16,false);
        g.tube({0,0,z},{0,0,z+.07f},r,light,detail ? 6 : 16,false);
        g.cone({0,0,z+.05f},{0,0,z+.055f},r,0,water,detail ? 6 : 16,false);
        // A curtain falls to the level below, breaks up on the way and foams where it lands.
        const float low=i ? 1.6f : .43f,drop=z-low;
        sleeve(g,std::array<std::pair<V2,Mat>,4>{{{{r,z+.06f},fall(.9f)},{{r+.09f,z-.12f*drop},fall(.72f)},{{r+.18f,z-.6f*drop},fall(.50f)},{{r+.22f,low+.01f},fall(.62f)}}},detail ? 8 : 18,{i ? 3.f : 5.f,.45f});
        if (detail) continue;
        const auto foam=[&](float body) {return torn(0xe6f4ff,3.4f,.7f,body,-1.7f);};
        sleeve(g,std::array<std::pair<V2,Mat>,3>{{{{r+.06f,low+.012f},foam(.2f)},{{r+.22f,low+.012f},foam(.95f)},{{r+(i ? .42f : .85f),low+.012f},foam(0)}}},18,{i ? 5.f : 8.f,.9f});
    }
    // The jet in the middle rises, opens and falls back into the upper bowl.
    sleeve(g,std::array<std::pair<V2,Mat>,6>{{{{.05f,2.72f},fall(1)},{{.09f,3.7f},fall(.95f)},{{.18f,4.25f},fall(.7f)},{{.34f,4.32f},fall(.55f)},{{.48f,3.8f},fall(.42f)},{{.58f,2.8f},fall(.2f)}}},detail ? 5 : 10,{2.f,.6f});
}

void lightRings(Geo g,const Look& k,Rng rng,int detail) {
    g.fixture({3.9f,3.9f},.48f);
    if (g.fixture({1.2f,1.2f},7.4f)) return;
    const RGB second=mixColor(k.glow,0xff4fb0,.72f);
    const int sides=detail>=2 ? 6 : detail ? 10 : 28;
    if (detail<2) {
        basinRim(g,2.7f,{0x2b363c,.4f,.3f},lit(k.glow,1.7f),detail);
        g.cone({0,0,.2f},{0,0,1.15f},.75f,.45f,dark,detail ? 5 : 12);
    }
    const float turn=rng.range(0,Tau);
    const float radii[]{3.05f,2.35f,1.6f};
    for (int i=0;i<(detail>=2 ? 1 : 3);++i) {
        const V3 axis=unit(V3{dir(turn+2.1f*float(i)),.28f*float(i-1)});
        g.torus({0,0,4.15f},axis,radii[i],.10f-.012f*float(i),lit(i==1 ? second : k.glow,2.7f),sides,detail ? 3 : 4);
    }
}

void lanternTower(Geo g,const Look& k,int detail) {
    if (g.fixture({3.f,3.f},8.4f)) return;
    const Mat paper=lit(k.glow,1.35f),roof{0x3b2230,.5f,.2f},wood{0x7c2026,.5f,.1f,.03f};
    if (detail>=2) return g.cone({},{0,0,8.2f},1.5f,.4f,paper,4,false);
    const int sides=detail ? 4 : 6;
    if (!detail) g.tube({0,0,-.1f},{0,0,.35f},1.95f,stone,12);
    float z=.35f;
    for (int i=0;i<4;++i) {
        const float r=1.34f-.20f*float(i),h=1.42f-.12f*float(i);
        g.tube({0,0,z},{0,0,z+h},r,paper,sides,false);
        if (!detail) for (int j=0;j<sides;++j) {
            const V2 d=dir(Tau*float(j)/float(sides))*r;
            g.tube({d,z},{d,z+h},.07f,wood,3,false);
            const V2 e=dir(Tau*(float(j)+1)/float(sides))*r;
            for (float level:{.36f,.70f}) g.quad({d*1.01f,z+h*level},{e*1.01f,z+h*level},{e*1.01f,z+h*level+.06f},{d*1.01f,z+h*level+.06f},wood);
        }
        g.cone({0,0,z+h-.06f},{0,0,z+h+.42f},r*1.52f,r*.62f,roof,sides,false);
        if (!detail) g.tube({0,0,z+h-.10f},{0,0,z+h-.04f},r*1.53f,lit(0xffd48a,1.5f),sides,false);
        z+=h+.36f;
    }
    g.cone({0,0,z-.1f},{0,0,z+1.1f},.30f,.02f,lit(0xffd48a,1.6f),detail ? 3 : 6,false);
}

void sails(Geo g,const Look& k,Rng rng,int detail) {
    g.fixture({3.9f,3.9f},.48f);
    if (g.fixture({.8f,.8f},9.6f)) return;
    const Mat cloth{0xe6ecec,.7f,0,.22f},edge=lit(k.glow,2.4f);
    if (detail>=2) return g.cone({0,0,1.3f},{0,0,9.4f},1.3f,.05f,cloth,3,false);
    basinRim(g,2.7f,stone,lit(k.glow,1.5f),detail);
    g.cone({0,0,.2f},{0,0,9.6f},.17f,.06f,white,detail ? 3 : 8,false);
    const float turn=rng.range(0,Tau);
    for (int i=0;i<3;++i) {
        const V2 d=dir(turn+Tau*float(i)/3),bow=right(d);
        const V3 tip{0,0,9.2f-1.2f*float(i)},low{d*.15f,1.3f},out{d*2.3f+bow*.5f,1.7f},belly{d*1.35f+bow*.75f,4.4f};
        g.tri(low,belly,tip,cloth);
        g.tri(low,out,belly,cloth);
        if (!detail) {
            g.beam(out,belly,.06f,.06f,edge);
            g.beam(belly,tip,.06f,.06f,edge);
        }
    }
}

void centerpiece(const Plot& p,Zone zone,const Look& k,Rng rng) {
    Geo g=p.at({});
    if (p.cut()<=0) return;
    if (zone==Zone::Lantern) lanternTower(g,k,p.detail);
    else if (zone==Zone::Helix) lightRings(g,k,rng,p.detail);
    else if (zone==Zone::WestQuay || (zone==Zone::Northline && rng.index(2))) sails(g,k,rng,p.detail);
    else fountain(g,k,p.detail);
    if (!g.mesh.fixturesOnly()) p.glow({},8.6f,k.glow,.60f,4);
    if (p.near()) arc(p,{},4.3f,4.42f,0,Tau,40,lit(k.glow,1.f));
}

// Paving, the light lines beside the lanes and the posts at their ends.
void ground(const Plot& p,const Look& k,Mat paving,bool lanes) {
    if (p.detail>=2) { // From afar all its light is spread evenly.
        paving.glow=.3f;
        return p.lay({},p.h*2-V2{.04f,.04f},paving,.02f,3);
    }
    p.lay({},p.h*2-V2{.04f,.04f},paving,.006f,3);
    if (!lanes) return;
    if (p.near()) {
        const Mat strip=lit(k.glow,1.15f);
        const float cut=p.cut();
        for (int i=0;i<4;++i) {
            const Plot c=p.corner(i);
            const V2 inner=-c.h+V2{cut,cut};
            c.lay({(inner.x+c.h.x)*.5f,-c.h.y-.22f},{c.h.x-inner.x,.07f},strip,.013f);
            c.lay({-c.h.x-.22f,(inner.y+c.h.y)*.5f},{.07f,c.h.y-inner.y},strip,.013f);
        }
        const Mat joint{mixColor(paving.color,0x202428,.55f),.6f,0,0,Surface::Concrete};
        for (float s:{-1.f,1.f}) {
            for (float x=cut>0 ? Ring+1.2f : 4.4f;x<p.h.x;x+=2.4f) p.lay({s*x,0},{.05f,Lane-.5f},joint,.009f);
            for (float y=cut>0 ? Ring+1.2f : 4.4f;y<p.h.y;y+=2.4f) p.lay({0,s*y},{Lane-.5f,.05f},joint,.009f);
        }
    }
    for (int i=0;i<4;++i) {
        if (p.detail) break;
        const Plot c=p.corner(i);
        bollard(c.at({c.h.x-.3f,-c.h.y+.25f}));
        bollard(c.at({-c.h.x+.25f,c.h.y-.3f}));
    }
}

// ---- Garden square ----

void garden(const Plot& p,Zone zone,const Look& k,Rng rng) {
    ground(p,k,p.detail<2 ? Mat{k.paving,.62f,0,0,Surface::Concrete} : turf,true);
    centerpiece(p,zone,k,Rng{rng.next()});
    const float cut=p.cut();
    const Mat timber{0xc98b52,.53f},light=lit(k.glow,2.4f);
    const bool blossom=rng.index(3)==0;
    for (int i=0;i<4;++i) {
        const Plot c=p.corner(i);
        Rng r{rng.next()};
        field(c,cut,turf);
        const V2 s=c.h*2;
        const int nx=std::max(1,int(s.x/6.f)),ny=std::max(1,int(s.y/6.f));
        const V2 pitch{s.x/float(nx),s.y/float(ny)};
        for (int x=0;x<nx;++x) for (int y=0;y<ny;++y) {
            const V2 at=-c.h+V2{(float(x)+.5f+r.range(-.13f,.13f))*pitch.x,(float(y)+.5f+r.range(-.13f,.13f))*pitch.y};
            const float height=r.range(5.8f,8.6f);
            const int pick=r.index(5);
            const Rng leaves{r.next()};
            if (cut>0 && at.x+c.h.x<cut+.4f && at.y+c.h.y<cut+.4f) continue;
            if (p.detail>=2 && (x!=nx-1 || y!=ny-1)) continue;
            tree(c.at(at),height,tint(k.leaf,.85f+.08f*float(pick)),blossom && pick<3,leaves,p.detail);
            c.lamp(at,.3f,7.5f,1.7f); // Lit from below.
            if (!p.near()) continue;
            arc(c,at,0,.95f,0,Tau,9,soil,.016f);
            arc(c,at,.95f,1.03f,0,Tau,14,light,.018f);
        }
        if (s.x>6 && s.y>6) {
            hedge(c,{-c.h.x+1.6f,c.h.y-.55f},{c.h.x-.9f,c.h.y-.55f},k.leaf);
            hedge(c,{c.h.x-.55f,-c.h.y+1.6f},{c.h.x-.55f,c.h.y-.9f},k.leaf);
        }
        // Benches look onto the lanes from a paved niche in the lawn.
        for (bool along:{false,true}) {
            const float room=(along ? s.x : s.y)-cut;
            if (room<4) continue;
            const float mid=(along ? -c.h.x : -c.h.y)+cut+room*.5f;
            const V2 bench=along ? V2{mid,-c.h.y+.85f} : V2{-c.h.x+.85f,mid};
            const V2 bin=along ? bench+V2{1.75f,0} : bench+V2{0,1.75f};
            const float yaw=along ? -Pi*.5f : Pi;
            if (p.near()) c.lay(along ? V2{mid,-c.h.y+.8f} : V2{-c.h.x+.8f,mid},along ? V2{5.2f,1.5f} : V2{1.5f,5.2f},{k.paving,.62f,0,0,Surface::Concrete},.018f);
            seat(c.at(bench,yaw),p.city,timber,light,p.detail ? 2 : 0);
            if ((i+int(along))%2) collectionBin(c.at(bin,yaw),k.paint,p.detail ? 2 : 0);
            globe(c,along ? bench-V2{1.8f,0} : bench-V2{0,1.8f},k.glow);
        }
        if (!p.near()) continue;
        // Flowers follow the kerb around the ring.
        const RGB tone=mixColor(0xf0c6d8,k.glow,r.range(0,.5f));
        const V2 center=-c.h-V2{Lane,Lane}*.5f;
        for (int j=0;j<7;++j) {
            const V2 at=cut>0 ? center+dir(lerp(.46f,Pi*.5f-.46f,float(j)/6))*(Ring+.75f)
                              : -c.h+V2{.7f+.5f*float(j%4),.7f+.5f*float(j/4)};
            Geo bed=c.at(at,float(j));
            bed.bough({0,0,.36f},{.62f,0,0},{0,.16f,.36f},j%2 ? Picture::Weeds : Picture::Shrub,j%2 ? tone : 0xc9dcb8);
            bed.bough({0,0,.32f},{0,.56f,0},{.14f,0,.32f},j%2 ? Picture::Tuft : Picture::Weeds,j%2 ? 0xc9dcb8 : tone);
        }
    }
}

// ---- Sports ----

void fence(const Plot& p,V2 a,V2 b,float height,Mat rail) {
    const float length=len(b-a);
    if (length<.7f) return;
    if (p.tilted((a+b)*.5f,heading(b-a)).fixture({length,.12f},height) || p.detail>=2) return;
    Geo g=p.g;
    const int panels=std::max(1,int(std::lround(length/(p.detail ? 8.f : 3.2f))));
    for (int i=0;i<=panels;++i) {
        const V3 foot=p.on(lerp(a,b,float(i)/float(panels)));
        if (!p.detail) g.tube(foot,foot+Up*height,.045f,frameMetal,4,false);
        if (!i) continue;
        const V3 last=p.on(lerp(a,b,float(i-1)/float(panels)));
        g.quad(last,foot,foot+Up*height,last+Up*height,netting);
        if (!p.detail) g.beam(last+Up*(height*.5f),foot+Up*(height*.5f),.04f,.04f,frameMetal);
        g.quad(last+Up*(height-.05f),foot+Up*(height-.05f),foot+Up*(height+.03f),last+Up*(height+.03f),rail);
    }
}

void hoop(Geo g,RGB glow,int detail) { // Behind the end line, +X into the court.
    if (g.fixture({.28f,.28f},3.2f) || detail>=2) return;
    const Mat light=lit(glow,2.6f);
    g.beam({0,0,0},{0,0,2.7f},.2f,.2f,frameMetal);
    g.beam({0,0,2.6f},{1.05f,0,3.25f},.14f,.14f,frameMetal);
    g.box({1.12f,0,3.42f},{.05f,1.8f,1.1f},{0xdfe8ea,.2f,.1f,.16f});
    if (detail) return;
    for (float s:{-1.f,1.f}) {
        facePanel(g,{1.15f,0,3.42f+s*.53f},1.8f,.05f,light);
        facePanel(g,{1.15f,s*.88f,3.42f},.05f,1.1f,light);
        facePanel(g,{1.15f,s*.28f,3.24f},.04f,.42f,light);
    }
    facePanel(g,{1.15f,0,3.45f},.58f,.04f,light);
    g.torus({1.41f,0,3.05f},Up,.24f,.022f,lit(0xff6a2a,1.8f),12,3);
    g.cone({1.41f,0,2.62f},{1.41f,0,3.05f},.15f,.23f,{0xe8eef0,1,0,.34f,Surface::Shade},8,false);
}

void goal(Geo g,float width,int detail) { // On the goal line, +X into the pitch.
    const float w=width*.5f;
    for (float s:{-1.f,1.f}) g.local({0,s*w,0}).fixture({.12f,.12f},2.1f);
    if (g.local({-1.05f,0,0}).fixture({.08f,width},.9f) || detail>=2) return;
    const Mat bar{0xf2f4f1,.4f,0,.30f},net{0xe8eef0,1,0,.22f,Surface::Shade};
    for (float s:{-1.f,1.f}) {
        g.tube({0,s*w,0},{0,s*w,2.1f},.06f,bar,detail ? 3 : 6,false);
        g.quad({0,s*w,0},{0,s*w,2.1f},{-.55f,s*w,2.05f},{-1.1f,s*w,0},net);
        if (!detail) g.beam({-.55f,s*w,2.05f},{-1.1f,s*w,0},.04f,.04f,bar);
    }
    g.tube({0,-w,2.1f},{0,w,2.1f},.06f,bar,detail ? 3 : 6,false);
    g.quad({0,-w,2.1f},{0,w,2.1f},{-.55f,w,2.05f},{-.55f,-w,2.05f},net);
    g.quad({-.55f,-w,2.05f},{-.55f,w,2.05f},{-1.1f,w,0},{-1.1f,-w,0},net);
}

void stand(Geo g,float length,RGB cloth,RGB glow,int detail) { // Rows look towards +X.
    if (g.fixture({3.2f,length},2.f)) return;
    const Mat concrete=laid(Cover::Cast,0x8f8d86,.72f,.02f),seats{cloth,.6f,0,.08f},light=lit(glow,1.6f);
    // The roof leans out over the rows and carries a light along its edge.
    g.quad({-1.7f,-.5f*length-.3f,3.5f},{1.9f,-.5f*length-.3f,4.2f},{1.9f,.5f*length+.3f,4.2f},{-1.7f,.5f*length+.3f,3.5f},{0x2c3a43,.5f,.3f,0,Surface::Metal});
    facePanel(g,{1.91f,0,4.12f},length+.6f,.16f,light);
    if (detail>=2) return;
    if (detail) return g.box({-.4f,0,.8f},{2.4f,length,1.6f},seats);
    for (float s:{-1.f,0.f,1.f}) {
        g.beam({-1.5f,s*(.5f*length-.3f),0},{-1.5f,s*(.5f*length-.3f),3.5f},.14f,.14f,frameMetal);
        g.beam({-1.5f,s*(.5f*length-.3f),3.1f},{1.6f,s*(.5f*length-.3f),4.1f},.10f,.14f,frameMetal);
    }
    for (int i=0;i<4;++i) {
        const float x=1.2f-.8f*float(i),z=.45f*float(i+1);
        g.box({x,0,z*.5f},{.8f,length,z},concrete);
        g.box({x-.12f,0,z+.05f},{.42f,length-.4f,.09f},seats);
        facePanel(g,{x+.405f,0,z-.07f},length-.3f,.045f,light);
    }
}

void scoreboard(Geo g,RGB glow,Rng rng,int detail) { // Read from +X.
    for (float s:{-1.f,1.f}) g.local({0,s*1.6f,0}).fixture({.2f,.2f},4.2f);
    if (g.mesh.fixturesOnly()) return;
    if (detail>=2) return facePanel(g,{.14f,0,5.1f},4.2f,1.7f,lit(glow,.8f));
    for (float s:{-1.f,1.f}) g.beam({0,s*1.6f,0},{0,s*1.6f,4.4f},.18f,.18f,frameMetal);
    g.box({0,0,5.1f},{.24f,4.4f,1.8f},dark);
    const std::string score{char('0'+rng.index(8)),' ',':',' ',char('0'+rng.index(8))};
    for (float s:{-1.f,1.f}) {
        Geo face=g.local({},s>0 ? 0 : Pi);
        facePanel(face,{.125f,0,5.1f},4.1f,1.5f,{0x08141a,.3f,.1f,.05f});
        face.text({.14f,0,5.02f},{0,-1,0},Up,score,1.05f,lit(0xffb22e,2.6f),.62f);
        if (!detail) for (float z:{4.27f,5.93f}) facePanel(face,{.13f,0,z},4.3f,.06f,lit(glow,2.4f));
    }
}

void sports(const Plot& whole,Zone zone,const Look& k,Rng rng) {
    const Plot lengthwise=whole.h.y>whole.h.x ? whole.turned() : whole;
    const Plot p=rng.index(2) ? lengthwise.turned().turned() : lengthwise; // Long axis along X.
    const bool football=p.h.x>=15 && p.h.y>=12.5f;
    V2 f{std::min(p.h.x-1.6f,football ? 27.f : 14.6f),0};
    f.y=std::min(p.h.y-1.6f,football ? std::max(10.4f,f.x*.66f) : 8.2f);
    const float spare=2*(p.h.y-1.6f-f.y),y0=spare>4.4f ? -spare*.5f : 0; // The rest goes to one side, for a stand and trees.
    const V2 c{0,y0},q=f+V2{1.1f,1.1f};
    constexpr RGB floors[][2]{{0x2a5f94,0xc8553d},{0x9a3a3a,0xd7a24a},{0x1f7480,0xc9a56a},{0x3c6f86,0xc98b3a},
                              {0xa4522c,0x3a4147},{0x4b3f96,0x1f8f95},{0x7a4f8c,0x3f9a86},{0x2f7a55,0xb85a3c}};
    const auto& floor=floors[std::min<std::size_t>(std::size_t(zone),std::size(floors)-1)];
    ground(p,k,{0x6f7678,.58f,0,0,Surface::Concrete},false);
    const Mat line_=lit(football ? 0xeaf6ff : k.glow,1.35f);
    if (whole.draws()) {
        const Mat base=football ? Mat{turf.color,.86f,0,.45f,Surface::Rock} : Mat{floor[0],.6f,0,.50f,Surface::Concrete};
        p.lay(c,q*2,base,.012f);
        if (p.detail<2 && football) for (int i=-3;i<=3;i+=2)
            p.lay(c+V2{f.x*float(i)*.25f,0},{f.x*.25f,f.y*2},{0x567a3e,.86f,0,.52f,Surface::Rock},.016f);
        outline(p,c,f,p.detail>=2 ? .30f : .12f,line_,.022f);
        if (p.detail<2) {
            line(p,c+V2{0,-f.y},c+V2{0,f.y},.12f,line_,.022f);
            const float r=football ? 3.f : 1.8f;
            arc(p,c,r-.12f,r,0,Tau,p.detail ? 14 : 36,line_,.022f);
            if (!football) arc(p,c,0,r-.12f,0,Tau,p.detail ? 10 : 24,{floor[1],.6f,0,.50f,Surface::Concrete},.018f);
        }
        for (float s:{-1.f,1.f}) {
            if (p.detail>=2) break;
            if (football) {
                outline(p,c+V2{s*(f.x-1.7f),0},{1.7f,std::min(5.f,f.y-1)},.12f,line_,.022f);
                continue;
            }
            const float deep=std::min(5.8f,f.x*.42f);
            p.lay(c+V2{s*(f.x-deep*.5f),0},{deep,4.9f},{floor[1],.6f,0,.50f,Surface::Concrete},.017f);
            if (!p.detail) {
                outline(p,c+V2{s*(f.x-deep*.5f),0},{deep*.5f,2.45f},.10f,line_,.022f);
                const float turn=s>0 ? Pi : 0,reach=std::min(6.7f,f.y-.4f);
                arc(p,c+V2{s*(f.x-1.4f),0},reach-.1f,reach,turn-1.42f,turn+1.42f,24,line_,.022f);
                arc(p,c+V2{s*(f.x-deep),0},1.7f,1.8f,turn-1.57f,turn+1.57f,14,line_,.022f);
            }
        }
        p.glow(c,std::max(f.x,f.y)*.95f,0xcfe4ff,.40f,9);
    }
    for (float s:{-1.f,1.f}) {
        Geo end=p.tilted(c+V2{s*(f.x+(football ? 0 : .35f)),0},s>0 ? Pi : 0);
        if (football) goal(end,4,p.detail);
        else hoop(end,k.glow,p.detail);
    }
    // Every side has a gate a car fits through. At the ends it lies beside the goal.
    const float gate=football ? 2.4f : .55f,height=4;
    const Mat rail=lit(k.glow,1.2f);
    for (float s:{-1.f,1.f}) {
        fence(p,c+V2{s*Lane*.5f,q.y},c+V2{s*q.x,q.y},height,rail);
        fence(p,c+V2{s*Lane*.5f,-q.y},c+V2{s*q.x,-q.y},height,rail);
        fence(p,c+V2{s*q.x,-q.y},c+V2{s*q.x,gate},height,rail);
        fence(p,c+V2{s*q.x,gate+Lane},c+V2{s*q.x,q.y},height,rail);
        for (float t:{-1.f,1.f}) {
            const V2 at=c+V2{s*q.x,t*q.y};
            if (p.detail<2 || s==t) floodlight(p.at(at,heading(c-at)),std::min({12.f,7.5f+f.x*.22f,p.ceiling-.7f}),p.detail);
        }
    }
    const Mat timber{0xc98b52,.53f},light=lit(k.glow,2.4f);
    const float rest=p.h.y-(y0+q.y),mid=y0+q.y+rest*.5f;
    const int busy=rng.index(2) ? 1 : -1;
    Rng trees{rng.next()};
    if (rest>3.9f) {
        const float room=p.h.x-Lane*.5f-.8f;
        const float at=float(busy)*(Lane*.5f+.6f+room*.5f);
        stand(p.at({at,y0+q.y+2.1f},-Pi*.5f),std::min(room-.6f,12.f),k.paint,k.glow,p.detail);
        for (int i=0;i<3;++i) {
            const V2 spot{-float(busy)*(Lane*.5f+1.6f+float(i)*(room-2)/2.4f),mid+trees.range(-.5f,.5f)};
            const float tall=trees.range(5.6f,7.6f);
            const Rng leaves{trees.next()};
            if (p.detail<2 && !p.covered()) tree(p.at(spot),tall,k.leaf,false,leaves,p.detail);
            if (p.near() && !p.covered()) kerbs(p,spot,{.9f,.9f});
            if (i<2) seat(p.at(spot+V2{-float(busy)*(room-2)/4.8f,-.4f},-Pi*.5f),p.city,timber,light,p.detail ? 2 : 0);
        }
        if (!p.detail) drinks(p.at({-float(busy)*(p.h.x-1.2f),p.h.y-.9f},-Pi*.5f),zone,0);
    } else {
        seat(p.at(c+V2{float(busy)*(Lane*.5f+2.4f),-q.y+.75f},Pi*.5f),p.city,timber,light,p.detail ? 2 : 0);
        collectionBin(p.at(c+V2{float(busy)*(Lane*.5f+4.4f),-q.y+.6f},Pi*.5f),k.paint,p.detail ? 2 : 0);
    }
    if (p.h.x>=10 && !p.covered()) scoreboard(p.at(c+V2{-float(busy)*(Lane*.5f+2.6f),q.y+.05f+(rest>1.2f ? .45f : 0)},-Pi*.5f),k.glow,Rng{rng.next()},p.detail);
}

// ---- Night market ----

// A cloth roof on four posts over a table of goods. Front at +X.
void stall(Geo g,RGB cloth,RGB glow,Rng rng,int detail) {
    if (g.fixture({1.6f,2.7f},2.3f,{},Fixture::Counter)) return;
    const Mat stripe{cloth,.8f,0,.14f},pale{0xf1e4c8,.8f,0,.14f},light=lit(glow,2.8f);
    const V3 back{-.95f,0,2.25f},ridge{.1f,0,2.85f},front{1.15f,0,2.3f};
    const int bands=detail ? 1 : 5;
    for (int i=0;i<bands;++i) {
        const float a=-1.45f+2.9f*float(i)/float(bands),b=a+2.9f/float(bands);
        const Mat m=i%2 ? pale : stripe;
        const V3 u{0,a,0},v{0,b,0};
        g.quad(back+v,back+u,ridge+u,ridge+v,m);
        g.quad(ridge+v,ridge+u,front+u,front+v,m);
        if (detail<2) facePanel(g,{1.15f,(a+b)*.5f,2.2f},b-a,.22f,m);
    }
    if (detail>=2) return;
    facePanel(g,{.8f,0,2.18f},2.5f,.07f,light);
    const Mat bench{mixColor(cloth,0x2a1c18,.45f),.8f};
    if (detail) return facePanel(g,{.72f,0,.45f},2.5f,.9f,bench);
    block(g,{.25f,0,0},{.95f,2.5f,.9f},bench);
    for (float x:{-.8f,.78f}) for (float y:{-1.3f,1.3f}) g.tube({x,y,0},{x,y,x<0 ? 2.32f : 2.45f},.03f,brushed,3,false);
    for (int i=0;i<5;++i) facePanel(g.local({},Pi),{.84f,-1.04f+.52f*float(i),1.22f},.52f,1.96f,i%2 ? pale : stripe);
    constexpr RGB goods[]{0xd9542b,0xe8b23a,0x7fae3c,0xc23a5e,0xe9dcb8,0x4f9bb0};
    for (int i=0;i<4;++i) {
        Geo tray=g.local({.38f,-.93f+.62f*float(i),.98f},0,-.24f);
        tray.quad({-.33f,-.27f,.06f},{.33f,-.27f,.06f},{.33f,.27f,.06f},{-.33f,.27f,.06f},{0x8a6238,.7f});
        facePanel(tray,{.33f,0,0},.54f,.12f,{0x8a6238,.7f});
        tray.cone({0,0,.05f},{0,0,.24f},.29f,.10f,{goods[rng.index(6)],.55f,0,.14f},6,false);
    }
    g.cone({.3f,0,1.95f},{.3f,0,2.2f},.18f,.05f,light,6,false);
}

void gate(const Plot& p,V2 at,float yaw,const Look& k,std::string_view name) { // Crosses the lane along local Y.
    Geo g=p.at(at,yaw);
    const float w=Lane*.5f+.35f;
    for (float s:{-1.f,1.f}) g.local({0,s*w,0}).fixture({.5f,.5f},5.6f);
    g.roof({0,0,5.7f},{1.9f,2*w+2,1.5f});
    if (g.mesh.fixturesOnly()) return;
    const Mat red{k.paint,.42f,.1f,.06f},roof{0x33222c,.5f,.2f},gold=lit(0xffce7a,1.9f);
    if (p.detail>=2) return facePanel(g,{.2f,0,5.2f},2*w,1.f,lit(k.glow,1.2f));
    for (float s:{-1.f,1.f}) {
        block(g,{0,s*w,0},{.44f,.44f,5.4f},red);
        if (!p.detail) {
            block(g,{0,s*w,0},{.66f,.66f,.6f},stone);
            for (float e:{-1.f,1.f}) { // The eaves turn up at the ends.
                g.tri({e*.95f,s*(w+1.1f),5.9f},{e*.5f,s*(w+1.95f),6.42f},{0,s*(w+.8f),6.5f},roof);
                g.tri({0,s*(w+1.1f),5.98f},{e*.5f,s*(w+1.95f),6.42f},{0,s*(w+.8f),6.5f},roof);
            }
        }
        g.quad({s*.95f,-w-1.1f,5.9f},{s*.95f,w+1.1f,5.9f},{0,w+.8f,6.5f},{0,-w-.8f,6.5f},roof);
        Geo face=g.local({},s>0 ? 0 : Pi);
        facePanel(face,{.21f,0,5.2f},2*w-.5f,1.f,{0x3a0f14,.5f,0,.05f});
        face.text({.23f,0,5.18f},{0,-1,0},Up,name,std::min(.74f,(2*w-1)/(.62f*float(name.size()))),lit(k.glow,3.2f),.62f);
        if (!p.detail) for (float z:{4.66f,5.74f}) facePanel(face,{.24f,0,z},2*w-.4f,.07f,gold);
    }
    if (!p.detail) g.box({0,0,4.55f},{.34f,2*w,.24f},red);
}

void market(const Plot& p,const Lot& lot,const Look& k,Rng rng) {
    ground(p,k,{k.paving,.60f,0,0,Surface::Concrete},true);
    centerpiece(p,Zone::Lantern,k,Rng{rng.next()});
    constexpr RGB cloths[]{0xb5322f,0xd98a2b,0x1f7a74,0x7b3f86,0x2f5f96,0xc4446a};
    const float cut=p.cut();
    const Mat enamel{k.paint,.35f,.28f,0,Surface::Metal},wood{0x9a6a3a,.75f};
    const float reach=cut>0 ? Ring : Lane*.5f+.6f;
    int count=rng.index(3);
    for (int i=0;i<4;++i) {
        const Plot c=p.corner(i);
        Rng r{rng.next()};
        const V2 s=c.h*2;
        field(c,cut,{mixColor(k.paving,0x5a3a30,.40f),.62f,0,0,Surface::Concrete},basalt);
        for (bool along:{false,true}) {
            const float side=along ? s.x : s.y,start=cut>0 ? cut+.2f : along ? .4f : 3.1f;
            const int stalls=std::max(0,int((side-start-.4f)/3.2f));
            for (int j=0;j<stalls;++j) {
                const float t=start+(side-start)*(float(j)+.5f)/float(stalls);
                const V2 at=-c.h+(along ? V2{t,1.35f} : V2{1.35f,t});
                const RGB cloth=cloths[r.index(6)];
                const Rng stock{r.next()};
                Geo spot=c.at(at,along ? -Pi*.5f : Pi);
                if (p.detail>=2 && (along || j || i%2)) continue;
                if (++count%5==0) counter(spot,p.city,lot,enamel,lit(k.glow,2.6f),stock,false,p.detail ? 2 : 0);
                else stall(spot,cloth,0xffd9a0,stock,p.detail);
                if (p.near()) c.glow(along ? at-V2{0,2.1f} : at-V2{2.1f,0},2.3f,0xffb070,.80f,2.2f);
            }
        }
        // Tables, crates and a tree behind the stalls.
        if (s.x>5.5f && s.y>5.5f) {
            const V2 lo=-c.h+V2{3.4f,3.4f},hi=c.h-V2{1.3f,1.3f};
            const int nx=std::max(s.x>7.5f ? 2 : 1,int((hi.x-lo.x)/3.9f)),ny=std::max(s.y>7.5f ? 2 : 1,int((hi.y-lo.y)/3.9f));
            for (int x=0;x<nx;++x) for (int y=0;y<ny;++y) {
                const V2 at{lerp(lo.x,hi.x,(float(x)+r.range(.35f,.65f))/float(nx)),lerp(lo.y,hi.y,(float(y)+r.range(.35f,.65f))/float(ny))};
                const int pick=r.index(10),turn=r.index(4);
                const RGB cloth=cloths[r.index(6)];
                const float tall=r.range(5.6f,7.2f);
                const Rng own{r.next()};
                if (x==nx-1 && y==ny-1) {
                    if ((p.detail<2 || i%2) && !p.covered()) tree(c.at(hi-V2{.6f,.6f}),tall,k.leaf,true,own,p.detail);
                } else if (p.detail>=2) continue;
                else if (pick<7) tableSet(c.at(at),{0xb98a5a,.6f},pick<2 ? 0 : cloth,k.glow,p.detail);
                else if (pick<8 && nx*ny>4) stall(c.at(at,float(turn)*Pi*.5f),cloth,0xffd9a0,own,p.detail);
                else if (pick<9 && nx*ny>4 && !p.covered()) tree(c.at(at),tall-1,k.leaf,true,own,p.detail);
                else crates(c.at(at,float(turn)),wood,2,p.detail);
            }
            crates(c.at({c.h.x-.8f,-c.h.y+3.f},r.range(-.4f,.4f)),wood,3,p.detail);
            crates(c.at({-c.h.x+3.2f,c.h.y-.8f},r.range(-.4f,.4f)),wood,2,p.detail);
            if (!p.detail) recycling(c.at({c.h.x-.7f,.3f*c.h.y},Pi*.5f),Zone::Lantern,0);
            c.glow({.2f*c.h.x,.2f*c.h.y},std::min(c.h.x,c.h.y)*1.1f,0xffb070,.55f,4);
        } else crates(c.at(c.h-V2{.8f,.8f},.3f),wood,3,p.detail);
    }
    // Lanterns cross the lanes between tall poles.
    for (int i=0;i<4;++i) {
        const Plot arm{p.g.local({},float(i)*Pi*.5f),p.city,i%2 ? V2{p.h.y,p.h.x} : p.h,p.detail,p.lamps};
        const int spans=std::max(1,int((arm.h.x-reach-1.2f)/5.5f)+1);
        for (int j=0;j<spans;++j) {
            const float x=reach+(arm.h.x-1.6f-reach)*(spans>1 ? float(j)/float(spans-1) : .5f);
            const V2 a{x,-Lane*.5f-.18f},b{x,Lane*.5f+.18f};
            post(arm.at(a),6.1f,{k.paint,.5f,.1f,.03f},p.detail);
            post(arm.at(b),6.1f,{k.paint,.5f,.1f,.03f},p.detail);
            lights(arm.g,arm.on(a,6),arm.on(b,6),.55f,5,true,j%2 ? 0xff5a3c : 0xffa04a,p.detail);
            if (j) {
                const float back=reach+(arm.h.x-1.6f-reach)*float(j-1)/float(spans-1);
                for (float s:{-1.f,1.f}) lights(arm.g,arm.on({back,s*(Lane*.5f+.18f)},5.9f),arm.on({x,s*(Lane*.5f+.18f)},5.9f),.45f,4,false,0xffd08a,p.detail);
            }
        }
    }
    gate(p,{p.h.x-.7f,0},0,k,lot.zone==Zone::Speedway ? "RACE MARKET" : "NIGHT MARKET");
}

// ---- Water and light art ----

void basins(const Plot& p,Zone zone,const Look& k,Rng rng) {
    ground(p,k,{k.paving,.52f,0,0,Surface::Concrete},true);
    centerpiece(p,zone,k,Rng{rng.next()});
    const float cut=p.cut();
    const Mat rim{0xc9d2d0,.5f,0,.03f,Surface::Concrete},light=lit(k.glow,2.4f),timber{0xb9824f,.5f};
    const RGB second=mixColor(k.glow,0xff4fb0,.72f);
    const int art=rng.index(3);
    for (int i=0;i<4;++i) {
        const Plot c=p.corner(i);
        Rng r{rng.next()};
        // The pool keeps clear of the ring. What is left beside it is planted.
        const V2 lo=-c.h+(cut>0 ? V2{cut*.62f,cut*.62f} : V2{.35f,.35f}),hi=c.h-V2{.35f,.35f};
        const V2 mid=(lo+hi)*.5f,half=(hi-lo)*.5f;
        Geo g=c.tilted(mid);
        const bool drawn=!g.fixture(half*2,.46f) && !g.mesh.fixturesOnly();
        if (drawn && p.detail) {
            const V3 foot=c.on(mid,-.1f),top=c.on(mid,.47f);
            const V2 room=half-V2{.4f,.4f};
            if (p.detail<2) block(c.g,foot,{half*2,.56f},rim);
            c.g.local(top).quad({-room,0},{room.x,-room.y,0},{room,0},{-room.x,room.y,0},water,half);
        } else if (drawn) {
            Geo box=c.g;
            const float z=c.on(mid).z;
            for (float s:{-1.f,1.f}) {
                box.box({mid.x,mid.y+s*(half.y-.22f),z+.16f},{half.x*2,.44f,.60f},rim);
                box.box({mid.x+s*(half.x-.22f),mid.y,z+.16f},{.44f,half.y*2-.88f,.60f},rim);
                for (float e:{-1.f,1.f}) {
                    Geo side=box.local({mid,z},e>0 ? s*Pi*.5f : s>0 ? 0 : Pi);
                    facePanel(side,{(e>0 ? half.y : half.x)+.01f,0,.31f},2*(e>0 ? half.x : half.y),.06f,light);
                }
            }
            box.quad({mid.x-half.x+.4f,mid.y-half.y+.4f,z+.34f},{mid.x+half.x-.4f,mid.y-half.y+.4f,z+.34f},
                     {mid.x+half.x-.4f,mid.y+half.y-.4f,z+.34f},{mid.x-half.x+.4f,mid.y+half.y-.4f,z+.34f},water,half);
        }
        if (drawn) {
            Geo base=c.g.local({mid,c.on(mid).z+.34f});
            const V2 room=half-V2{.9f,.9f};
            const int kind=(art+i/2)%3;
            const float phase=r.range(0,Tau);
            if (kind==0) { // Blades of light in a wave.
                const int blades=p.detail>=2 ? 1 : std::clamp(int(room.x*2/.95f),3,11);
                for (int j=0;j<blades;++j) {
                    const float x=blades>1 ? room.x*(2*float(j)/float(blades-1)-1) : 0;
                    const float h=3.1f+2.2f*std::sin(phase+.62f*float(j));
                    const RGB color=mixColor(k.glow,second,.5f+.5f*std::sin(phase+.35f*float(j)));
                    if (p.detail) facePanel(base.local({x,0,h*.5f},.4f),{},.5f,h,lit(color,1.6f));
                    else {
                        base.box({x,.5f*room.y*std::sin(.8f*float(j)),h*.5f},{.07f,.42f,h},lit(color,1.8f),.35f);
                        base.box({x,.5f*room.y*std::sin(.8f*float(j)),.03f},{.36f,.7f,.12f},dark,.35f);
                    }
                }
            }
            const bool wide=std::min(room.x,room.y)>4.4f; // A large pool gets both.
            if (kind==1 || (kind==2 && wide)) { // Standing hoops, one inside the next.
                const float r0=std::min({room.x,room.y,3.3f});
                for (int j=0;j<(p.detail>=2 ? 1-i%2 : 3);++j) {
                    const float major=r0*(1-.24f*float(j));
                    base.torus({0,0,major*.92f},V3{dir(phase+.55f*float(j)),0},major,.075f,lit(j%2 ? second : k.glow,2.4f),p.detail ? 8 : 26,p.detail ? 3 : 4);
                }
            }
            if (kind==2 || (kind==1 && wide)) { // Lily pads that glow, and jets between them.
                const int pads=p.detail>=2 ? 0 : p.detail ? 3 : std::clamp(int(room.x*room.y*.4f),7,18);
                for (int j=0;j<pads;++j) {
                    const V2 at{r.range(-room.x,room.x),r.range(-room.y,room.y)};
                    const float size=r.range(.35f,.85f);
                    base.cone({at,.02f},{at,.05f},size,size*.55f,lit(j%3 ? k.glow : second,1.15f),p.detail ? 5 : 10);
                    if (j%2==0 && !p.detail) base.cone({at,.05f},{at,1.4f+size*2.4f},.07f,.015f,{0xc9f2f4,.2f,.1f,.5f},4,false);
                }
            }
        }
        c.glow(mid,std::max(half.x,half.y)*1.35f,k.glow,.50f,2);
        // Seats and trees along the lanes.
        for (bool along:{false,true}) {
            if (cut<=0) break;
            const float side=along ? c.h.x : c.h.y;
            const V2 at=along ? V2{side*.5f,-c.h.y+1.35f} : V2{-c.h.x+1.35f,side*.5f};
            const float tall=r.range(5.2f,6.8f);
            const Rng leaves{r.next()};
            if (p.detail>=2) continue;
            tree(c.at(along ? V2{side-1.2f,-c.h.y+1.5f} : V2{-c.h.x+1.5f,side-1.2f}),tall,k.leaf,zone==Zone::Helix,leaves,p.detail);
            if (p.near()) kerbs(c,along ? V2{side-1.2f,-c.h.y+1.5f} : V2{-c.h.x+1.5f,side-1.2f},{.8f,.8f});
            seat(c.at(at,along ? -Pi*.5f : Pi),p.city,timber,light,p.detail ? 2 : 0);
            if ((i+int(along))%2) collectionBin(c.at(along ? at-V2{1.9f,0} : at-V2{0,1.9f},along ? -Pi*.5f : Pi),k.paint,p.detail ? 2 : 0);
        }
    }
}

// ---- Terrace ----

void bar(Geo g,const Look& k,std::string_view name,int room,int detail) { // Counter towards +X.
    constexpr float w=6,d=2.7f;
    g.roof({1.1f,0,3.15f},{d+2,w+.8f,.3f});
    if (g.fixture({d,w},3.1f)) return;
    const Mat body{mixColor(k.paint,0x20282c,.25f),.42f,.2f,.03f,Surface::Metal},timber{0xb98450,.5f,0,.04f};
    if (detail<2) g.box({1.f,0,3.15f},{d+2.1f,w+.9f,.2f},frameMetal);
    facePanel(g,{2.06f+.5f*d-1.35f,0,3.15f},w+.9f,.09f,lit(k.glow,2.6f));
    if (detail) {
        if (detail<2) block(g,{-.2f,0,0},{d-.4f,w,3},body);
        return facePanel(g,{.5f*d-.38f,0,1.85f},w-.6f,1.5f,lit(0xffd3a0,.9f));
    }
    g.box({-.5f*d+.15f,0,1.5f},{.3f,w,3},body);
    const float letters=std::min(.62f,(w-.6f)/(.62f*float(name.size())));
    Geo rear=g.local({},Pi);
    rear.text({.5f*d+.02f,0,1.75f},{0,-1,0},Up,name,letters,lit(k.glow,2.6f),.62f);
    for (float z:{1.05f,2.45f}) facePanel(rear,{.5f*d+.01f,0,z},w-.7f,.06f,lit(k.glow,2.2f));
    for (float s:{-1.f,1.f}) {
        Geo side=g.local({-.1f,0,0},s*Pi*.5f);
        facePanel(side,{.5f*w+.02f,0,.5f},2.3f,1.f,timber);
        facePanel(side,{.5f*w+.02f,0,1.9f},1.7f,1.3f,dark);
        for (int i=0;i<3;++i) facePanel(side,{.5f*w+.03f,0,2.28f-.36f*float(i)},1.3f-.25f*float(i),.08f,lit(i ? 0xffc27a : k.glow,1.8f));
    }
    g.box({2.05f+.5f*d-1.35f,0,3.62f},{.05f,w-.3f,.78f},dark);
    for (float s:{-1.f,1.f}) g.box({-.1f,s*(.5f*w-.12f),1.5f},{d-.4f,.24f,3},body);
    g.box({.5f*d-.35f,0,.52f},{.6f,w-.4f,1.04f},timber);
    g.box({.5f*d-.32f,0,1.08f},{.84f,w-.3f,.08f},{0xd6d8d2,.25f,.1f});
    g.interior({.0f,0,1.95f},{0,-1,0},room,w-.6f,1.8f,2.8f);
    g.text({2.09f+.5f*d-1.35f,0,3.62f},{0,-1,0},Up,name,letters,lit(k.glow,3.4f),.62f);
    for (int i=0;i<4;++i) g.local({.5f*d+.45f,-1.8f+1.2f*float(i),0}).cone({},{0,0,.72f},.12f,.17f,i%2 ? brushed : timber,6);
}

// A cloth stretched between three masts.
void shadeSail(const Plot& p,std::array<V2,3> foot,std::array<float,3> height,RGB cloth,RGB glow) {
    std::array<V3,3> top;
    for (std::size_t i=0;i<3;++i) {
        post(p.at(foot[i]),height[i]+.3f,white,p.detail,.10f);
        top[i]=p.on(foot[i],height[i]);
    }
    if (!p.draws()) return;
    Geo g=p.g;
    const Mat m{cloth,.75f,0,.16f};
    const V3 mid=(top[0]+top[1]+top[2])*(1/3.f)-Up*.35f;
    if (p.detail>=2) return g.tri(top[0],top[1],top[2],m);
    for (std::size_t i=0;i<3;++i) {
        const V3 a=top[i],b=top[(i+1)%3],belly=lerp((a+b)*.5f,mid,.22f);
        g.tri(a,belly,mid,m);
        g.tri(belly,b,mid,m);
        if (p.detail) continue;
        g.beam(a,belly,.035f,.035f,lit(glow,2.2f));
        g.beam(belly,b,.035f,.035f,lit(glow,2.2f));
    }
}

void terrace(const Plot& p,Zone zone,const Look& k,Rng rng) {
    ground(p,k,{k.paving,.58f,0,0,Surface::Concrete},true);
    centerpiece(p,zone,k,Rng{rng.next()});
    const float cut=p.cut();
    constexpr RGB cloths[]{0x2f6f94,0xd9803a,0xb84a4a,0x3f8a72,0xe0c070};
    constexpr std::string_view names[]{"TIDE BAR","LOW LIGHT","QUAY CAFE","NIGHT OWL","THE JETTY"};
    const int bars=rng.index(4),name=rng.index(5);
    const RGB cloth=cloths[rng.index(5)];
    for (int i=0;i<4;++i) {
        const Plot c=p.corner(i);
        Rng r{rng.next()};
        const V2 s=c.h*2;
        const Mat deck{tint(0x8a5f3c,r.range(.9f,1.1f)),.6f};
        field(c,cut,deck,basalt);
        if (p.near()) // Gaps between the boards.
            for (float y=-c.h.y+std::max(cut,.4f);y<c.h.y-.2f;y+=.55f) c.lay({0,y},{s.x-.3f,.035f},{0x2c2018,.9f},.017f);
        const bool large=s.x>7.5f && s.y>7.5f;
        const bool hosts=large && i%4==bars;
        if (hosts) bar(c.at({c.h.x-1.7f,c.h.y-3.6f},Pi),k,names[name],8+rng.index(4),p.detail);
        const V2 lo=-c.h+V2{1.1f,1.1f},hi=c.h-V2{hosts ? 5.4f : 1.2f,1.2f};
        const int nx=std::max(1,int((hi.x-lo.x)/3.1f)+1),ny=std::max(1,int((hi.y-lo.y)/3.1f)+1);
        for (int x=0;x<nx;++x) for (int y=0;y<ny;++y) {
            const V2 at{nx>1 ? lerp(lo.x,hi.x,float(x)/float(nx-1)) : (lo.x+hi.x)*.5f,ny>1 ? lerp(lo.y,hi.y,float(y)/float(ny-1)) : (lo.y+hi.y)*.5f};
            const int pick=r.index(10);
            if (cut>0 && at.x+c.h.x<cut+1 && at.y+c.h.y<cut+1) continue;
            if (x==nx-1 && y==ny-1 && !hosts) {
                const float tall=r.range(5.4f,7.4f);
                const Rng leaves{r.next()};
                if (p.detail<2 || i%2) tree(c.at(at),tall,k.leaf,false,leaves,p.detail);
                if (p.near()) kerbs(c,at,{.9f,.9f});
            } else if (pick<7) tableSet(c.at(at,float(pick)),{0xd8d4c8,.5f},(x+y)%2 || !large ? cloths[pick%5] : 0,k.glow,p.detail);
            else if (pick==7 && (x+y)) globe(c,at,k.glow);
        }
        if (large && i%2==0) shadeSail(c,{V2{-c.h.x+cut+.6f,-c.h.y+.6f},V2{c.h.x-.6f,-c.h.y+.6f},V2{c.h.x*.1f,c.h.y-1.f}},{6.6f,4.4f,5.6f},cloth,k.glow);
        else if (large) {
            const V2 a{-c.h.x+.5f,-c.h.y+cut+.5f},b{-c.h.x+.5f,c.h.y-.5f},d{c.h.x-.5f,-c.h.y+.6f};
            post(c.at(a),5.2f,frameMetal,p.detail);
            post(c.at(b),5.2f,frameMetal,p.detail);
            post(c.at(d),5.2f,frameMetal,p.detail);
            lights(c.g,c.on(a,5.1f),c.on(b,5.1f),.5f,8,false,0xffd59a,p.detail);
            lights(c.g,c.on(b,5.1f),c.on(d,5.1f),.9f,14,false,0xffd59a,p.detail);
        }
        c.glow({},std::max(c.h.x,c.h.y)*1.2f,0xffc88a,.50f,3.6f);
    }
}

// ---- Container yard ----

void gantryCrane(const Plot& p,float x,RGB box) { // Spans the place along Y and leaves both lanes free.
    const float half=p.h.y-1.1f,height=12.5f;
    for (float s:{-1.f,1.f}) for (float e:{-1.f,1.f}) p.at({x+e*2.1f,s*half}).fixture({.8f,.8f},height);
    if (!p.draws()) return;
    for (float y:{-.55f,0.f,.55f}) p.lamp({x,y*half},height,19,1.5f);
    Geo g=p.g.local({x,0,p.on({x,0}).z});
    if (p.detail>=2) {
        facePanel(g,{0,0,height},2*half,1.1f,crane);
        for (float s:{-1.f,1.f}) facePanel(g,{0,s*half,height*.5f},1.f,height,crane);
        return;
    }
    for (float s:{-1.f,1.f}) {
        for (float e:{-1.f,1.f}) g.beam({e*2.1f,s*half,0},{e*.8f,s*half,height-.4f},.42f,.42f,crane);
        if (p.detail) continue;
        g.beam({-1.6f,s*half,height*.45f},{1.6f,s*half,height*.45f},.26f,.26f,crane);
        g.box({0,s*half,.35f},{5.2f,.7f,.5f},frameMetal);
        g.box({0,s*half,height+.9f},{.22f,.22f,.3f},lit(0xff3a2a,3.2f));
        for (int i=0;i<4;++i) facePanel(g.local({0,s*half,0}),{2.62f,0,.2f+.12f*float(i)},.6f,.06f,i%2 ? dark : yellow);
    }
    for (float e:{-1.f,1.f}) g.box({e*.8f,0,height},{.34f,2*half+1.6f,.9f},crane);
    const float y=half*.12f,drop=4.1f; // The load hangs over the lane, clear of the stacks and of any truck.
    g.box({0,y,height+.7f},{2.3f,2.2f,.7f},frameMetal);
    g.box({0,y,height-drop},{1.9f,5.2f,.26f},crane);
    Geo load=g.local({0,y,height-drop-2.9f},Pi*.5f);
    load.box({0,0,.04f},{5.9f,2.36f,.06f},dark); // Its floor, seen from the lane.
    container(load,6.06f,box,31,{.05f,.05f},{},mixBits(box),p.detail);
    if (p.detail) return;
    for (float a:{-1.f,1.f}) for (float b:{-2.4f,2.4f}) g.beam({a*.8f,y+b*.4f,height},{a*.8f,y+b,height-drop},.03f,.03f,dark);
    for (float s:{-1.f,1.f}) facePanel(g.local({},s>0 ? 0 : Pi),{1.f,0,height-.1f},half*1.5f,.10f,lit(0xffd07a,2.2f));
    g.text({.98f,-half*.45f,height+.02f},{0,-1,0},Up,"RIMEHOOK",.62f,{0x1b2429,.5f});
}

void containerYard(const Plot& p,const Look& k,Rng rng) {
    ground(p,k,{0x6a7073,.6f,0,0,Surface::Concrete},false);
    constexpr RGB paints[]{0xa8432e,0x2e6a86,0xc9942f,0x3f7258,0x8d9296,0x5a3f6e,0xb0592a,0x2a4a72};
    if (p.near()) for (int i=0;i<4;++i) {
        const Plot c=p.corner(i);
        c.lay({0,-c.h.y-.15f},{2*c.h.x,.12f},yellow,.013f);
        c.lay({-c.h.x-.15f,0},{.12f,2*c.h.y},yellow,.013f);
    }
    for (int i=0;i<4;++i) {
        const Plot c=p.corner(i);
        Rng r{rng.next()};
        const V2 s=c.h*2;
        const bool across=s.y>s.x+1 || s.x<6.6f;
        const float length=across ? s.y : s.x,width=across ? s.x : s.y;
        const int rows=std::clamp(int((width-.6f)/3.2f),1,8),columns=std::max(1,int((length-.4f)/6.5f));
        const bool fits=length>6.4f && width>3;
        for (int row=0;row<rows && fits;++row) for (int column=0;column<columns;++column) {
            if (rows>4 && row%3==2) continue; // A gangway between the blocks of a large yard.
            // The stacks grow towards the back, so that the street looks over the first ones.
            const int most=i==1 || i==2 ? 4 : 2;
            const int high=std::clamp(std::min(3,row+(column==columns-1 ? 1 : 0))-r.index(2)+(row==rows-1 ? 1 : 0),0,most);
            const float u=length*(float(column)+.5f)/float(columns)-length*.5f,v=-width*.5f+width*(float(row)+.5f)/float(rows);
            const V2 at=across ? V2{v,u} : V2{u,v};
            const float yaw=(across ? Pi*.5f : 0)+(r.index(2) ? Pi : 0);
            const RGB color=paints[r.index(8)];
            const int second=r.index(8),third=r.index(8),top=r.index(8);
            const bool cold=r.index(5)==0;
            if (!high) {
                if (r.index(2)) cableReel(c.at(at+V2{.8f,.3f},r.range(0,3)),p.city,p.detail);
                crates(c.at(at-V2{.9f,.2f},r.range(0,3)),{0x9a6a3a,.75f},3,p.detail);
                continue;
            }
            Geo g=c.at(at,yaw);
            if (p.detail>=2) { // One block for the tallest stack of a corner.
                if (row==rows-1 && column==columns-1 && i<3) block(g,{},{6.06f,std::min(width-1,5.6f),2.59f*float(high)},{color,.46f,.32f,.065f,Surface::Metal});
                continue;
            }
            const bool seen=!row || !column || row==rows-1 || column==columns-1; // From the lanes and the street.
            freightBox(g,yaw>Pi*.75f ? -1.f : 1.f,color,cold && seen,p.detail);
            if (high>1) g.local({0,0,2.59f}).fixture({6.06f,2.44f},2.59f*float(high-1));
            if (g.mesh.fixturesOnly()) continue;
            for (int level=1;level<high;++level) {
                Geo up=g.local({0,0,2.59f*float(level)});
                freightBox(up,1,paints[level==1 ? second : level==2 ? third : top],false,p.detail);
            }
            if (p.near()) outline(across ? c.part(at,{1.36f,3.17f}) : c.part(at,{3.17f,1.36f}),{},across ? V2{1.36f,3.17f} : V2{3.17f,1.36f},.09f,yellow,.012f);
        }
        if (!fits) {
            cableReel(c.at({.6f,.4f},.4f),p.city,p.detail);
            crates(c.at({-.8f,.9f}),{0x9a6a3a,.75f},3,p.detail);
        }
        for (int j=0;j<2 && !p.detail;++j) apronPiece(c.at({-c.h.x+.35f+.9f*float(j),-c.h.y+.35f}),Fixture::Cone,0,0);
        if ((i==1 || i==3) && p.detail<2) floodlight(c.at({-c.h.x+.5f,-c.h.y+.5f},Pi*1.25f),10.5f,p.detail);
        c.glow({-c.h.x,-c.h.y},9,0xffe2b0,.80f,9);
    }
    if (std::min(p.h.x,p.h.y)>=11) {
        const Plot t=p.h.y>p.h.x ? p.turned() : p;
        gantryCrane(t,std::min(t.h.x-3.2f,Lane*.5f+3.2f),paints[rng.index(8)]);
    }
}

// ---- Scrap yard ----

void crushed(Geo g,RGB color,Rng rng) { // A pressed car, 1.9 by 1.1 m.
    const Mat body{color,.55f,.4f,0,Surface::Metal};
    const float h=.62f+rng.range(-.06f,.08f);
    Geo cube=g.local({0,0,0},rng.range(-.08f,.08f));
    cube.box({0,0,h*.5f},{1.85f,1.08f,h},body);
    for (float s:{-1.f,1.f}) facePanel(cube.local({},s*Pi*.5f),{.545f,rng.range(-.4f,.4f),h*.5f},rng.range(.5f,.9f),h*.32f,dark);
    cube.box({rng.range(-.5f,.5f),0,h},{.7f,.9f,.10f},{0x4a4f52,.5f,.6f});
}

void heap(Geo g,float radius,float height,Rng rng,int detail) {
    const float solid=radius*1.25f;
    g.fixture({solid*1.3f,solid*1.3f},height*.32f);
    if (g.fixture({solid*.7f,solid*.7f},height*.8f)) return;
    const Mat rust{0x7a5a45,.8f,.3f,.03f,Surface::Metal};
    if (detail>=2) return g.cone({},{0,0,height},radius,.2f,rust,4,false);
    const int sides=detail ? 7 : 13,rings=detail ? 2 : 4;
    std::vector<V3> last,next;
    for (int j=0;j<=rings;++j) {
        const float t=float(j)/float(rings);
        next.clear();
        for (int i=0;i<sides;++i) {
            const V2 d=dir(Tau*float(i)/float(sides));
            const float r=radius*(1-t*.94f)*(j==rings ? 1 : rng.range(.72f,1.16f));
            next.push_back({d*r,j ? height*std::pow(t,.8f)*rng.range(.82f,1.08f) : -.1f});
        }
        if (j) for (int i=0;i<sides;++i) {
            const auto a=std::size_t(i),b=std::size_t((i+1)%sides);
            const Mat m{mixColor(rng.index(3) ? 0x6b4a36 : 0x555c60,0x3a302a,rng.range(.1f,.6f)),.78f,.3f,.035f,Surface::Metal};
            g.quad(last[a],last[b],next[b],next[a],detail ? rust : m);
        }
        last.swap(next);
    }
    if (detail) return;
    constexpr RGB scraps[]{0xb8bfc2,0xa03a2c,0x2f6a8c,0xd1a13a,0x4c5358,0xdedad0};
    for (int i=0;i<52;++i) { // Bent sheets, and a beam or a block here and there.
        const float t=rng.range(.02f,.92f),a=rng.range(0,Tau);
        const V3 at{dir(a)*(radius*(1-t*.92f)*rng.range(.9f,1.04f)),height*std::pow(t,.8f)};
        Geo piece=g.local(at,a+rng.range(-1.2f,1.2f),rng.range(-1.1f,.2f),rng.range(-.8f,.8f));
        const Mat m{scraps[rng.index(6)],.5f,.5f,.02f,Surface::Metal};
        const float w=rng.range(.35f,1.1f),l=rng.range(.3f,.8f);
        if (i%5) piece.quad({-l,-w*.5f,0},{l,-w*.4f,rng.range(-.1f,.3f)},{l*.8f,w*.5f,rng.range(0,.4f)},{-l*.9f,w*.5f,0},m);
        else piece.box({},{rng.range(.8f,2.1f),rng.range(.14f,.7f),rng.range(.12f,.34f)},m);
    }
}

void grabCrane(Geo g,Rng rng,int detail) { // The boom reaches along +X.
    if (g.fixture({3.1f,2.5f},3.2f)) return;
    const V3 root{.4f,0,2.f},elbow{5.6f,0,9.4f},tip{9.2f,0,7.4f};
    if (detail>=2) return g.beam(root,elbow,.7f,.7f,crane);
    g.box({0,0,1.7f},{2.7f,2.1f,1.f},crane);
    g.box({.75f,-.75f,2.7f},{1.1f,.9f,1.2f},glass(0x24424e));
    g.beam(root,elbow,.42f,.52f,crane);
    g.beam(elbow,tip,.30f,.36f,crane);
    const V3 claw=tip-Up*rng.range(1.8f,3.f);
    if (detail) return g.cone(claw-Up*.8f,claw,.2f,.8f,dark,4);
    for (float s:{-1.f,1.f}) {
        g.box({0,s*1.f,.42f},{3.1f,.55f,.84f},rubber());
        for (float x:{-1.f,0.f,1.f}) g.tube({x,s*1.29f,.42f},{x,s*1.31f,.42f},.28f,frameMetal,8);
    }
    g.box({-1.4f,0,1.9f},{.7f,2.1f,1.1f},frameMetal);
    g.beam({1.5f,0,2.4f},{3.6f,0,6.2f},.18f,.18f,brushed);
    g.beam(tip,claw,.05f,.05f,dark);
    g.tube(claw-Up*.1f,claw+Up*.2f,.32f,frameMetal,8);
    for (int i=0;i<5;++i) {
        const V2 d=dir(Tau*float(i)/5);
        g.beam(claw+V3{d*.25f,0},claw+V3{d*.95f,-.55f},.16f,.10f,dark);
        g.beam(claw+V3{d*.95f,-.55f},claw+V3{d*.35f,-1.25f},.14f,.09f,dark);
    }
    g.box({1.32f,-.75f,2.55f},{.03f,.7f,.12f},lit(0xfff1d0,2.4f));
    g.box({.4f,0,3.4f},{.2f,.2f,.24f},lit(0xffa52e,3.2f));
    facePanel(g.local({},Pi*.5f),{1.06f,0,1.75f},1.6f,.3f,yellow);
}

void sheetWall(const Plot& p,V2 a,V2 b,RGB color,Rng rng) { // Corrugated sheets, some of them replaced.
    const float length=len(b-a);
    if (length<1.5f) return;
    if (p.tilted((a+b)*.5f,heading(b-a)).fixture({length,.16f},2.5f) || p.detail>=2) return;
    Geo g=p.g;
    const int sheets=std::max(1,int(length/(p.detail ? 6.f : 1.6f)));
    for (int i=0;i<sheets;++i) {
        const V3 u=p.on(lerp(a,b,float(i)/float(sheets))),v=p.on(lerp(a,b,float(i+1)/float(sheets)));
        const float top=2.5f+rng.range(-.08f,.08f);
        const RGB tone=rng.index(4) ? tint(color,rng.range(.8f,1.15f)) : 0x7f8a8c;
        g.quad(u,v,v+Up*top,u+Up*top,{tone,.6f,.35f,.025f,Surface::Metal},{len(v-u),top});
        if (!p.detail && i%4==1) g.box((u+v)*.5f+Up*2.68f,{.12f,.12f,.16f},lit(0xff7a2a,2.8f));
    }
}

// An oil drum with a fire in it.
void fireDrum(const Plot& p,V2 at) {
    Geo g=p.at(at);
    if (g.fixture({.60f,.60f},.92f,{},Fixture::Bin) || p.detail>=2) return;
    if (!g.mesh.loose) p.glow(at,3.6f,0xff8a3a,1.3f,1.6f);
    if (!p.detail) {
        g.tube({},{0,0,.9f},.29f,{0x6b3a26,.7f,.4f,.02f},9,false);
        g.cone({0,0,.86f},{0,0,.87f},.28f,0,lit(0xff6a14,2.2f),9,false);
    }
    // Three skins of flame, the innermost the hottest, each torn open on its way up.
    for (int i=0;i<(p.detail ? 1 : 3);++i) {
        const float wide=.27f-.07f*float(i),high=1.05f-.22f*float(i),tear=float(5+i)+.55f;
        const auto flame=[&](RGB color,float light,float body) {return torn(color,light,.9f,body,tear);};
        const std::array<std::pair<V2,Mat>,5> skin{{{{wide,.80f},flame(0xffb850,9,.8f)},{{wide+.03f,.92f},flame(0xffc868,11,.86f)},{{wide+.01f,.86f+.40f*high},flame(0xff9a34,7,.56f)},
                                                     {{.80f*wide,.86f+.75f*high},flame(0xff6418,4,.34f)},{{.55f*wide,.86f+1.15f*high},flame(0xe03808,2.4f,.04f)}}};
        sleeve(g.local({},1.3f*float(i)),skin,p.detail ? 5 : 9,{2,.62f});
    }
}

void scrapYard(const Plot& p,Zone zone,const Look& k,Rng rng) {
    ground(p,k,{0x5e5a52,.72f,0,0,Surface::Concrete},false);
    constexpr RGB paints[]{0xa83b32,0x35668c,0xc9a03a,0xd7d9d6,0x3f6f52,0x5a5f66,0xb0602c,0x7a8a92};
    const int craneAt=rng.index(4);
    for (int i=0;i<4;++i) {
        const Plot c=p.corner(i);
        Rng r{rng.next()};
        const V2 s=c.h*2;
        const float small=std::min(s.x,s.y);
        if (p.detail<2) c.lay({},s,{0x4a4239,.9f,0,0,Surface::Rock},.012f);
        for (bool along:{true,false}) { // The street sees in through a mesh fence.
            const V2 from=along ? V2{-c.h.x+.2f,c.h.y-.2f} : V2{c.h.x-.2f,-c.h.y+.2f},to=c.h-V2{.2f,.2f};
            const Rng sheets{r.next()};
            if (i==(along ? 3 : 0)) fence(c,from,to,2.6f,lit(0xff8a3a,1.3f));
            else sheetWall(c,from,to,k.paint,sheets);
        }
        const bool lifts=i==craneAt && small>9;
        const int nx=std::max(1,int((s.x-3)/9)),ny=std::max(1,int((s.y-3)/9));
        const V2 step{(s.x-(small>9 ? 3.6f : 1.2f))/float(nx),(s.y-(small>9 ? 3.6f : 1.2f))/float(ny)};
        const float radius=std::min({4.4f,step.x*.46f,step.y*.46f});
        if (lifts) grabCrane(c.at({c.h.x-2.4f,-c.h.y+2.2f},Pi*.78f),Rng{r.next()},p.detail);
        for (int x=0;x<nx;++x) for (int y=0;y<ny;++y) {
            const V2 peak=c.h-V2{.8f+step.x*(float(x)+.5f),.8f+step.y*(float(y)+.5f)};
            const float steep=r.range(.72f,.95f);
            const Rng own{r.next()};
            if (lifts && nx*ny>1 && !x && y==ny-1) continue; // The crane stands here.
            if (p.detail<2 || !(x+y)) heap(c.at(peak),radius,radius*steep,own,p.detail);
        }
        // Pressed cars stacked along the lane.
        const int stacks=small>7 ? std::max(3,int(s.y/3.4f)) : 1;
        for (int j=0;j<stacks;++j) {
            const V2 at{-c.h.x+1.f,-c.h.y+1.4f+2.15f*float(j)+(small>9 ? .8f : 0)};
            const int high=2+r.index(3);
            Rng cars{r.next()};
            if (at.y>c.h.y-1.4f) continue;
            Geo pile=c.at(at,Pi*.5f);
            if (pile.fixture({1.95f,1.12f},.63f*float(high))) continue;
            if (p.detail>=2) continue;
            if (p.detail) block(pile,{},{1.9f,1.1f,.63f*float(high)},{paints[cars.index(8)],.55f,.4f,0,Surface::Metal});
            else for (int level=0;level<high;++level) crushed(pile.local({0,0,.64f*float(level)}),paints[cars.index(8)],Rng{cars.next()});
        }
        for (int j=0;j<(small>7 ? 3 : 1);++j) { // Tyres
            const V2 at{-c.h.x+3.4f+.8f*float(j),-c.h.y+.7f};
            const int high=2+r.index(4);
            if (at.x>c.h.x-1 || lifts || s.x>13) continue;
            Geo pile=c.at(at);
            if (pile.fixture({.72f,.72f},.24f*float(high),{},Fixture::Reel) || p.detail) continue;
            for (int level=0;level<high;++level) {
                const V3 z=Up*(.24f*float(level));
                pile.tube(z+Up*.02f,z+Up*.22f,.35f,rubber(),9,false);
                if (level==high-1) pile.cone(z+Up*.22f,z+Up*.221f,.35f,.18f,rubber(0x24282d),9,false);
            }
        }
        if (i%2==craneAt%2 && p.detail<2) floodlight(c.at({-c.h.x+.5f,-c.h.y+.5f},Pi*1.25f),9.5f,p.detail);
        else fireDrum(c,{-c.h.x+(small>9 ? .7f : 2.35f),-c.h.y+.7f}); // Beside the first stack of cars, not in it.
        if (small>9) fireDrum(c,{-c.h.x+2.4f,c.h.y-3.f});
        if (s.x>13 && !lifts) freightBox(c.at({c.h.x-4.2f,-c.h.y+1.9f}),-1,paints[(i*3+craneAt)%8],false,p.detail); // The office.
        c.glow({-c.h.x+1,-c.h.y+1},9,0xffd9a0,.75f,8);
    }
    // The sign over the way in.
    Geo sign=p.at({p.h.x-.5f,Lane*.5f+.45f});
    if (!sign.fixture({.24f,.24f},5.6f) && p.detail<2) {
        sign.beam({},{0,0,5.6f},.22f,.22f,frameMetal);
        sign.box({0,1.7f,4.8f},{.2f,3.6f,1.2f},dark);
        for (float side:{-1.f,1.f}) {
            Geo face=sign.local({0,1.7f,0},side>0 ? 0 : Pi);
            face.text({.115f,0,4.98f},{0,-1,0},Up,zone==Zone::Kiln ? "KILN SCRAP" : "SHIP BREAKERS",zone==Zone::Kiln ? .5f : .40f,lit(0xffb040,3),.62f);
            facePanel(face,{.115f,0,4.45f},3.2f,.08f,lit(0xff5a2a,2.4f));
        }
    }
}

// ---- Playground ----

void climbingTower(Geo g,RGB a,RGB b,RGB glow,int detail) { // The slide comes down along +X.
    g.local({3.1f,0,0}).fixture({3.8f,.8f},.8f);
    if (g.fixture({2.4f,2.4f},4.2f)) return;
    const Mat first{a,.4f,.1f,.10f},second{b,.4f,.1f,.10f};
    g.cone({0,0,3.9f},{0,0,5.3f},2.1f,.05f,first,4,false);
    if (detail>=2) return;
    g.box({0,0,1.85f},{2.3f,2.3f,.16f},{0x9a6f42,.6f});
    g.quad({1.1f,-.42f,1.95f},{5.f,-.42f,.18f},{5.f,.42f,.18f},{1.1f,.42f,1.95f},second);
    if (detail) return;
    for (float x:{-1.05f,1.05f}) for (float y:{-1.05f,1.05f}) g.tube({x,y,0},{x,y,4.05f},.07f,frameMetal,6,false);
    for (float s:{-1.f,1.f}) {
        g.beam({1.1f,s*.44f,2.08f},{5.f,s*.44f,.32f},.05f,.26f,first);
        g.box({0,s*1.1f,2.35f},{2.f,.06f,.75f},s>0 ? first : second);
        g.box({-1.1f,s*.7f,2.35f},{.06f,.7f,.75f},second);
        facePanel(g.local({},s*Pi*.5f),{1.16f,0,2.75f},2.f,.06f,lit(glow,2.4f));
    }
    for (int i=0;i<5;++i) g.beam({-1.5f+.07f*float(i),-.35f,.32f*float(i+1)},{-1.5f+.07f*float(i),.35f,.32f*float(i+1)},.06f,.06f,brushed);
    for (float s:{-1.f,1.f}) g.beam({-1.6f,s*.36f,0},{-1.12f,s*.36f,2.2f},.06f,.06f,brushed);
    g.cone({0,0,3.55f},{0,0,3.85f},.35f,.12f,lit(glow,2.6f),8);
}

void swings(Geo g,RGB a,RGB glow,int detail) { // The beam runs along Y.
    for (float s:{-1.f,1.f}) g.local({0,s*2.3f,0}).fixture({1.7f,.2f},2.6f);
    if (g.mesh.fixturesOnly() || detail>=2) return;
    const Mat m{a,.4f,.1f,.10f};
    for (float s:{-1.f,1.f}) for (float e:{-1.f,1.f}) g.beam({e*.9f,s*2.3f,0},{0,s*2.3f,2.7f},.09f,.09f,m);
    g.beam({0,-2.35f,2.7f},{0,2.35f,2.7f},.12f,.12f,m);
    if (detail) return;
    facePanel(g,{.07f,0,2.7f},4.4f,.05f,lit(glow,2.4f));
    for (int i=-1;i<=1;++i) {
        const float swing=.22f*float(i);
        for (float s:{-.24f,.24f}) g.beam({0,1.35f*float(i)+s,2.65f},{swing,1.35f*float(i)+s,.55f},.02f,.02f,brushed);
        g.box({swing,1.35f*float(i),.52f},{.24f,.52f,.06f},rubber());
    }
}

void ropePyramid(Geo g,RGB rope,RGB glow,int detail,float reach=3.1f) {
    const float height=reach*2.4f;
    g.fixture({reach*1.35f,reach*1.35f},.9f);
    if (g.fixture({.3f,.3f},height)) return;
    const Mat m{rope,.5f,0,.22f};
    g.cone({},{0,0,height},.13f,.07f,white,detail ? 3 : 7,false);
    const int sides=detail>=2 ? 3 : detail ? 4 : 8;
    if (detail) return g.cone({0,0,.1f},{0,0,height-.4f},reach,.05f,{rope,1,0,.30f,Surface::Shade},sides,false);
    g.ellipsoid({0,0,height+.15f},{.26f,.26f,.26f},lit(glow,3),8,5);
    const V3 top{0,0,height-.3f};
    for (int i=0;i<sides;++i) {
        const V2 d=dir(Tau*float(i)/float(sides)),e=dir(Tau*float(i+1)/float(sides));
        const V3 foot{d*reach,.1f},next{e*reach,.1f};
        g.tube(foot,top,.022f,m,3,false);
        for (int j=1;j<6;++j) {
            const float t=float(j)*.15f;
            g.tube(lerp(foot,top,t),lerp(next,top,t),.02f,m,3,false);
        }
    }
}

void springer(Geo g,RGB color,int detail) {
    if (g.fixture({1.f,.42f},.95f,{},Fixture::Bench) || detail) return;
    const Mat m{color,.4f,.1f,.12f};
    g.tube({0,0,0},{0,0,.36f},.11f,brushed,6,false);
    g.box({0,0,.52f},{.95f,.22f,.3f},m);
    g.box({.38f,0,.80f},{.26f,.18f,.34f},m);
    g.beam({.24f,-.26f,.86f},{.24f,.26f,.86f},.04f,.04f,dark);
}

void playground(const Plot& p,const Look& k,Rng rng) {
    ground(p,k,p.detail<2 ? Mat{k.paving,.62f,0,0,Surface::Concrete} : turf,true);
    constexpr RGB bright[]{0xe2543f,0x2f8fc4,0xf0b132,0x3fa56e,0x9a5bc0,0xe67fa6};
    const int shift=rng.index(6);
    const auto color=[&](int i) {return bright[(shift+i)%6];};
    const float cut=p.cut();
    if (cut>0) {
        if (p.detail<2) arc(p,{},0,4.6f,0,Tau,p.detail ? 14 : 36,{color(3),.8f,0,.05f,Surface::Concrete},.012f);
        if (p.near()) arc(p,{},4.6f,4.75f,0,Tau,40,lit(k.glow,1.1f));
        ropePyramid(p.at({}),color(0),k.glow,p.detail);
        p.glow({},7,k.glow,.55f,6);
    }
    const Mat timber{0xc98b52,.53f},light=lit(k.glow,2.4f);
    const int first=rng.index(4);
    for (int i=0;i<4;++i) {
        const Plot c=p.corner(i);
        Rng r{rng.next()};
        const V2 s=c.h*2;
        const float small=std::min(s.x,s.y);
        field(c,cut,turf);
        const V2 mid=c.h*(cut>0 ? .24f : 0);
        const auto play=[&](V2 at,int kind) {
            if (p.draws() && p.detail<2) { // Soft floor in overlapping rounds.
                const float round=std::min(small*.33f,4.1f);
                arc(c,at,0,round,0,Tau,p.detail ? 10 : 26,{color(i+kind),.85f,0,.05f,Surface::Concrete},.018f);
                if (!p.detail) {
                    arc(c,at+V2{round*.66f,-round*.3f},0,round*.42f,0,Tau,16,{color(i+kind+2),.85f,0,.05f,Surface::Concrete},.022f);
                    arc(c,at-V2{round*.5f,-round*.55f},0,round*.32f,0,Tau,14,{color(i+kind+1),.85f,0,.05f,Surface::Concrete},.024f);
                }
            }
            if (small<8) {
                if (kind==0) ropePyramid(c.at(at),color(0),k.glow,p.detail,small*.46f);
                else if (kind==1) for (float e:{-1.f,1.f}) springer(c.at(at+V2{e*.9f,-e*.6f},e),color(i+2+int(e)),p.detail);
                else tree(c.at(at),6.4f,k.leaf,false,Rng{r.next()},p.detail);
            } else if (kind==0) climbingTower(c.at(at+V2{1.1f,1.1f},Pi*1.25f),color(i+3),color(i+1),k.glow,p.detail);
            else if (kind==1) swings(c.at(at,Pi*.25f),color(i+2),k.glow,p.detail);
            else if (kind==2) for (int j=0;j<3;++j) springer(c.at(at+dir(2.1f*float(j))*1.8f,2.1f*float(j)+.6f),color(i+j+1),p.detail);
            else {
                springer(c.at(at+V2{0,-3.1f},.3f),color(i+4),p.detail);
                if (!p.near()) return;
                kerbs(c,at,{2.2f,2.2f},{0xb0753f,.7f},.16f);
                c.lay(at,{4.3f,4.3f},sand,.027f);
                for (int j=0;j<3;++j) c.at(at+dir(2.1f*float(j)+float(i))*1.2f).cone({},{0,0,.35f},.5f,.08f,sand,7);
            }
        };
        // Two sets side by side where there is room for them.
        const bool longer=s.x>s.y;
        const float room=std::max(s.x,s.y);
        const V2 apart=(longer ? V2{1,0} : V2{0,1})*(room>17 ? room*.21f : 0);
        play(mid-apart,(first+i)%4);
        if (room>17) play(mid+apart,(first+i+2)%4);
        if (small>=8) {
            const int nx=std::max(1,int(s.x/9)),ny=std::max(1,int(s.y/9));
            for (int j=0;j<=nx+ny;++j) { // Trees line the outer sides and meet in the corner.
                const V2 at=j<nx ? V2{-c.h.x+2+cut*.1f+(s.x-3.5f-cut*.1f)*float(j)/float(nx),c.h.y-1.4f} :
                            j<nx+ny ? V2{c.h.x-1.4f,-c.h.y+2+cut*.1f+(s.y-3.5f-cut*.1f)*float(j-nx)/float(ny)} : c.h-V2{1.5f,1.5f};
                const float tall=r.range(5.2f,7.8f);
                const Rng leaves{r.next()};
                if (p.detail<2 || (j==nx+ny && i)) tree(c.at(at),tall,tint(k.leaf,.9f+.1f*float(j%3)),j%2 && i%2,leaves,p.detail);
            }
            const float along=cut+(s.y-cut)*.45f-c.h.y;
            seat(c.at({-c.h.x+.8f,along},Pi),p.city,timber,light,p.detail ? 2 : 0);
            globe(c,{-c.h.x+.7f,along+2.f},k.glow);
            if (i%2) collectionBin(c.at({-c.h.x+.7f,along-1.9f},Pi),k.paint,p.detail ? 2 : 0);
            hedge(c,{-c.h.x+3.4f,c.h.y-.5f},{c.h.x-3,c.h.y-.5f},k.leaf,.8f);
        }
    }
}

// ---- Allotments ----

void greenhouse(Geo g,Rng rng,int detail) { // The door looks towards +X.
    constexpr float w=1.6f,l=2.6f,eave=1.9f,ridge=2.75f;
    if (g.fixture({2*l,2*w},ridge)) return;
    const Mat glow=lit(0xc46dff,2.6f),pane{0xb458ff,.5f,0,.16f,Surface::Spill};
    if (detail) {
        if (detail<2) g.quad({-l,-w,0},{l,-w,0},{l,-w,eave},{-l,-w,eave},lit(0xb44dff,.55f));
        if (detail<2) g.quad({l,w,0},{-l,w,0},{-l,w,eave},{l,w,eave},lit(0xb44dff,.55f));
        for (float s:{-1.f,1.f}) g.quad({-l,s*w,eave},{l,s*w,eave},{l,0,ridge},{-l,0,ridge},lit(0xc98bff,.6f));
        return;
    }
    for (int i=0;i<=4;++i) {
        const float x=-l+2*l*float(i)/4;
        for (float s:{-1.f,1.f}) {
            g.tube({x,s*w,0},{x,s*w,eave},.03f,white,3,false);
            g.tube({x,s*w,eave},{x,0,ridge},.03f,white,3,false);
        }
    }
    g.beam({-l,0,ridge},{l,0,ridge},.07f,.07f,white);
    for (float s:{-1.f,1.f}) {
        g.beam({-l,s*w,eave},{l,s*w,eave},.06f,.06f,white);
        g.quad({-l,s*w,0},{l,s*w,0},{l,s*w,eave},{-l,s*w,eave},pane);
        g.quad({-l,s*w,eave},{l,s*w,eave},{l,0,ridge},{-l,0,ridge},pane);
        g.quad({s*l,-w,0},{s*l,w,0},{s*l,w,eave},{s*l,-w,eave},pane);
        g.tri({s*l,-w,eave},{s*l,w,eave},{s*l,0,ridge},pane);
        g.box({0,s*1.02f,.72f},{2*l-.4f,.8f,.10f},{0x8a6238,.7f});
        g.box({0,s*.8f,2.02f},{2*l-.5f,.16f,.07f},glow);
        for (int i=0;i<5;++i) g.bough({-l+.7f+.95f*float(i),s*1.0f,1.08f},{.52f,0,0},{0,.1f*s,.36f},Picture::Shrub+rng.index(2),0xd9c8f2);
    }
}

void shed(Geo g,RGB color,RGB glow,int detail) { // The door looks towards +X.
    if (g.fixture({2.f,2.6f},2.7f)) return;
    const Mat boards{color,.75f,0,.03f},roof{0x3a4146,.6f,.2f};
    for (float s:{-1.f,1.f}) g.quad({s*1.2f,-1.45f,2.05f},{s*1.2f,1.45f,2.05f},{0,1.45f,2.8f},{0,-1.45f,2.8f},roof);
    if (detail>=2) return;
    g.box({0,0,1.05f},{2,2.6f,2.1f},boards);
    if (detail) return;
    for (float s:{-1.f,1.f}) g.tri({-1,s*1.3f,2.1f},{1,s*1.3f,2.1f},{0,s*1.3f,2.75f},boards);
    facePanel(g,{1.01f,-.4f,.95f},.85f,1.85f,{mixColor(color,0x101010,.35f),.7f});
    facePanel(g,{1.01f,.72f,1.35f},.62f,.62f,lit(glow,1.5f));
    for (int i=0;i<6;++i) for (float s:{-1.f,1.f}) facePanel(g.local({},s*Pi*.5f),{1.305f,-.85f+.34f*float(i),1.05f},.03f,2.05f,{mixColor(color,0x101010,.4f),.8f});
}

void bed(const Plot& c,V2 at,V2 half,Rng rng,RGB leaf) {
    if (c.tilted(at).fixture(half*2,.26f) || c.detail>=2) return;
    c.lay(at,half*2,soil,.02f);
    const int crop=rng.index(4),rows=std::max(1,int(half.y*2/.62f)),plants=c.detail ? 1 : std::max(2,int(half.x*2/.85f));
    kerbs(c,at,half,{0x8a6238,.75f},.26f);
    const RGB tone=mixColor(crop==1 ? 0x9fbf5a : crop==2 ? 0x7f6a96 : leaf,0xffffff,.55f);
    Geo g=c.g;
    for (int row=0;row<rows;++row) for (int i=0;i<plants;++i) {
        const V2 q=at+V2{-half.x+2*half.x*(float(i)+.5f)/float(plants),-half.y+2*half.y*(float(row)+.5f)/float(rows)};
        const float h=(crop==3 ? .62f : .26f)*rng.range(.85f,1.15f);
        g.bough(c.on(q,h+.08f),{half.x/float(plants)*1.1f,0,0},{0,.10f,h},crop==2 ? Picture::Weeds : crop==1 ? Picture::Tuft : Picture::Shrub+rng.index(2),tone);
        if (crop==3 && !c.detail) g.beam(c.on(q+V2{.1f,0}),c.on(q+V2{0,.1f},1.9f),.03f,.03f,{0xb08a52,.7f});
    }
}

void allotments(const Plot& p,const Look& k,Rng rng) {
    ground(p,k,p.detail<2 ? Mat{0x857a68,.82f,0,0,Surface::Concrete} : turf,true);
    const float cut=p.cut();
    constexpr RGB boards[]{0x3f6f7a,0xa5553c,0x6b7f4a,0xb98a4a,0x7a5a86};
    if (cut>0) {
        Geo g=p.at({});
        if (p.detail<2) arc(p,{},0,3.3f,0,Tau,p.detail ? 12 : 28,turf,.012f);
        tree(g,8.4f,k.leaf,true,Rng{rng.next()},p.detail);
        if (p.near()) arc(p,{},3.3f,3.42f,0,Tau,36,lit(k.glow,1.f));
        p.glow({},6.5f,k.glow,.55f,1);
    }
    const Mat timber{0xc98b52,.53f},light=lit(k.glow,2.4f);
    const int first=rng.index(2);
    for (int i=0;i<4;++i) {
        const Plot c=p.corner(i);
        Rng r{rng.next()};
        const V2 s=c.h*2;
        field(c,cut,turf,{0x8a6238,.75f});
        const bool large=s.x>8 && s.y>7;
        if (!large) {
            bed(c,{0,-.9f},{c.h.x-.5f,.8f},Rng{r.next()},k.leaf);
            if (i%2==first) shed(c.at({c.h.x-1.3f,c.h.y-1.5f},Pi),boards[r.index(5)],k.glow,p.detail);
            else tree(c.at({0,c.h.y-1.f}),4.8f,k.leaf,true,Rng{r.next()},p.detail);
            continue;
        }
        if (i%2==first) greenhouse(c.at({c.h.x-3.3f,c.h.y-2.2f},Pi),Rng{r.next()},p.detail);
        else shed(c.at({c.h.x-1.6f,c.h.y-1.9f},Pi),boards[r.index(5)],k.glow,p.detail);
        if (i%2==first) c.glow({c.h.x-3.3f,c.h.y-2.2f},5.5f,0xb44dff,.90f);
        // Beds in rows between the lane and the sheds.
        const auto rows=[&](V2 lo,V2 hi) { // Measured from the inner corner.
            const int nx=std::max(1,int((hi.x-lo.x)/3.6f)),ny=int((hi.y-lo.y+.7f)/2.2f);
            const float pitch=(hi.x-lo.x)/float(nx);
            for (int y=0;y<ny;++y) for (int x=0;x<nx;++x)
                bed(c,V2{lo.x+pitch*(float(x)+.5f),lo.y+.75f+2.2f*float(y)}-c.h,{pitch*.5f-.3f,.72f},Rng{r.next()},k.leaf);
        };
        const float sheds=s.y-(i%2==first ? 4.4f : 3.8f);
        if (cut>0) rows({cut+.5f,.6f},{s.x-.4f,std::min(cut+1.2f,sheds)});
        else rows({.6f,.6f},{s.x-.4f,sheds});
        if (cut>0 && sheds>cut+2.6f) rows({2.2f,cut+1.4f},{s.x-.4f,sheds});
        const float tall=r.range(4.6f,5.8f);
        const Rng leaves{r.next()};
        if (p.detail<2) tree(c.at({-c.h.x+1.5f,c.h.y-1.5f}),tall,k.leaf,true,leaves,p.detail);
        collectionBin(c.at({c.h.x-.8f,i%2==first ? c.h.y-4.4f : c.h.y-3.7f},Pi),0x2f5a48,p.detail ? 2 : 0); // Water butt
        globe(c,{-c.h.x+.5f,cut-c.h.y+.8f},k.glow);
        seat(c.at({-c.h.x+.8f,c.h.y-4.2f},Pi),p.city,timber,light,p.detail ? 2 : 0);
        crates(c.at({c.h.x-4.4f-(i%2==first ? 2.6f : 0),c.h.y-1.f},.2f),{0x9a6a3a,.75f},2,p.detail);
    }
}

// ---- Under the viaducts ----

// One of the doors of a workshop, seen from +X, with a round light over it.
void arch(Geo g,float width,float spring,Mat door,bool open,int room,int detail) {
    const float r=width*.5f;
    const int steps=detail ? 5 : 10;
    const Mat rim{0xb9ab92,.75f,0,.05f,Surface::Concrete},pane=lit(0xffcf8e,.8f);
    for (int i=0;i<steps;++i) {
        const V2 a=dir(Pi*float(i)/float(steps)),b=dir(Pi*float(i+1)/float(steps));
        const auto at=[&](V2 d,float reach) {return V3{.05f,d.x*reach,spring+d.y*reach};};
        g.tri(at({},0),at(a,r),at(b,r),pane);
        if (detail) continue;
        g.quad(at(a,r),at(a,r+.34f),at(b,r+.34f),at(b,r),rim);
        if (i) g.beam(at({},0),at(a,r),.06f,.06f,frameMetal);
    }
    if (open) g.interior({.05f,0,spring*.5f},{0,-1,0},room,width,spring,2.6f);
    else facePanel(g,{.05f,0,spring*.5f},width,spring,door);
    if (detail) return;
    const Mat rib{tint(door.color,.72f),.5f,.35f,0,Surface::Metal};
    if (!open) for (float z=.35f;z<spring;z+=.42f) facePanel(g,{.06f,0,z},width,.07f,rib);
    for (float s:{-1.f,1.f}) facePanel(g,{.07f,s*(r+.17f),spring*.5f},.34f,spring,rim);
}

// Two rows of workshops back to back between the piers, each behind its own arch.
void workshops(const Plot& p,const Look& k,Rng rng) {
    ground(p,k,{0x6b6d6b,.6f,0,0,Surface::Concrete},false);
    constexpr std::string_view trades[]{"TYRES","WELDING","BIKES","PAINT","CERAMICS","BOXING","ENGINES","GLASS","JOINERY","BREWERY","PRINT","SIGNS"};
    constexpr RGB shutters[]{0x2f6f94,0xb8452f,0x3f7a5c,0xd9a03a,0x5a4b86,0x8f9a9c},walls[]{0x8b4c38,0x9a6146,0x75534a};
    const float height=p.ceiling-.4f,length=2*p.h.x-1.4f,deep=std::clamp(2*p.h.y-11.f,9.f,14.f),yard=p.h.y-deep*.5f;
    const int units=std::max(1,int(length/5.8f)),first=rng.index(12);
    const float bay=length/float(units);
    const Mat brick=laid(Cover::Brick,walls[rng.index(3)],.85f,.05f),trim=laid(Cover::Plaster,tint(brick.color,.62f),.8f,.03f);
    Geo g=p.at({});
    const bool solid=!g.fixture({length,deep},height);
    for (float s:{-1.f,1.f}) {
        Geo front=g.local({0,s*deep*.5f,0},s*Pi*.5f); // X out of the doors, Y along the row.
        Rng r{rng.next()};
        if (solid) {
            facePanel(front,{0,0,height*.5f},length,height,brick);
            facePanel(front,{.10f,0,height-.22f},length+.2f,.44f,trim);
            facePanel(front.local({0,length*.5f,0},Pi*.5f),{0,deep*.25f,height*.5f},deep*.5f,height,brick);
            facePanel(front.local({0,-length*.5f,0},-Pi*.5f),{0,-deep*.25f,height*.5f},deep*.5f,height,brick);
        }
        for (int i=0;i<units;++i) {
            const float y=bay*(float(i)+.5f)-length*.5f;
            const bool open=r.index(5)<2;
            const Mat door{shutters[r.index(6)],.5f,.35f,.04f,Surface::Metal};
            const int trade=(first+i+(s>0 ? 5 : 0))%12,room=8+r.index(4),pick=r.index(6);
            const V2 mid{s*-y,s*deep*.5f}; // The same place seen from the plot.
            if (solid && p.detail<2) {
                Geo unit=front.local({0,y,0});
                arch(unit,bay-1.7f,2.9f,door,open,room,p.detail);
                facePanel(unit.local({0,bay*.5f,0}),{.12f,0,height*.5f-.2f},.5f,height-.4f,trim);
                if (!p.detail) {
                    unit.box({.16f,0,3.3f},{.16f,3.3f,.72f},dark);
                    unit.text({.26f,0,3.28f},{0,-1,0},Up,trades[trade],.46f,lit(i%2 ? 0xffd9a0 : k.glow,2.6f),.62f);
                    unit.box({.35f,0,height-.62f},{.5f,.3f,.12f},frameMetal);
                    facePanel(unit.local({.35f,0,height-.69f},0,-Pi*.5f),{},.26f,.44f,lit(0xffe2b4,3.4f));
                }
            }
            p.glow(mid+V2{0,s*1.8f},2.9f,open ? 0xffcf94 : 0xffe2b4,open ? .95f : .55f,4.2f);
            // What waits in front of the doors.
            if (yard<3.4f) continue;
            const V2 out=mid+V2{0,s*2.f};
            if (pick<2 && yard>4.6f) {
                TrafficCar car;
                car.style=pick ? 1 : 3;
                car.color=shutters[(trade+2)%6];
                parkedCar(p.tilted(mid+V2{0,s*(yard-1.5f)},s>0 ? 0 : Pi),p.city,car,p.detail ? 2 : 0,true);
            } else if (pick==2) crates(p.at(out+V2{bay*.5f-.6f,-s*1.5f},.2f),{0x9a6a3a,.75f},3,p.detail);
            else if (pick==3) cableReel(p.at(out+V2{bay*.5f-.7f,-s*1.3f},.6f),p.city,p.detail);
            else if (pick==4) collectionBin(p.at(out+V2{bay*.5f-.5f,-s*1.5f},s*Pi*.5f),k.paint,p.detail ? 2 : 0);
        }
    }
    if (!solid) return;
    const V2 h{length*.5f,deep*.5f};
    g.quad({-h.x,-h.y,height},{h.x,-h.y,height},{h.x,h.y,height},{-h.x,h.y,height},{0x3a3f42,.8f,0,0,Surface::Concrete},{length/4,deep/4});
    for (float s:{-1.f,1.f}) mural(g.local({s*(h.x+.02f),0,.5f},s>0 ? 0 : Pi),deep-1.2f,height-1.2f,rng.next(),p.detail);
}

// A quarter pipe that rises towards +X from the origin, with a platform behind its edge.
void quarterPipe(Geo g,float width,float height,unsigned seed,int detail) {
    const float run=height*1.2f,platform=1.3f;
    if (g.fixture({run*.5f+platform,width},height,{run*.75f+platform*.5f,0,0}) || detail>=2) return;
    const Mat ply{0xb98f62,.5f,0,.05f},side{0x7f8a8e,.7f,0,.03f,Surface::Concrete};
    const float h=width*.5f;
    const int steps=detail ? 2 : 6;
    V3 last{};
    for (int i=1;i<=steps;++i) {
        const float a=Pi*.5f*float(i)/float(steps);
        const V3 next{run*std::sin(a),0,height*(1-std::cos(a))};
        const V3 y{0,h,0};
        g.quad(last-y,next-y,next+y,last+y,ply);
        for (float s:{-1.f,1.f}) {
            const V3 at=y*s,foot{next.x,0,0},before{last.x,0,0};
            if (s>0) g.quad(foot+at,before+at,last+at,next+at,side);
            else g.quad(before+at,foot+at,next+at,last+at,side);
        }
        last=next;
    }
    g.quad({run,-h,height},{run+platform,-h,height},{run+platform,h,height},{run,h,height},ply);
    for (float s:{-1.f,1.f}) facePanel(g.local({run+platform*.5f,s*h,height*.5f},s*Pi*.5f),{},platform,height,side);
    mural(g.local({run+platform,0,0}),width,height,seed,detail);
    if (detail) return;
    g.tube({run,-h,height},{run,h,height},.05f,brushed,6);
    for (float z:{height+.5f,height+1.f}) g.beam({run+platform-.06f,-h,z},{run+platform-.06f,h,z},.05f,.05f,frameMetal);
    for (float y=-h+.05f;y<=h;y+=(width-.1f)/3) g.beam({run+platform-.06f,y,height},{run+platform-.06f,y,height+1},.05f,.05f,frameMetal);
}

void skatePark(const Plot& p,const Look& k,Rng rng) {
    ground(p,k,{0x9a9c98,.45f,0,0,Surface::Concrete},false);
    constexpr RGB paints[]{0xe2543f,0x2f8fc4,0xf0b132,0x3fa56e,0x7d5bc0,0xe67fa6};
    const int shift=rng.index(6);
    const auto color=[&](int i) {return Mat{paints[(shift+i)%6],.55f,0,.10f,Surface::Concrete};};
    if (p.detail<2) { // Rounds of paint run across the whole floor.
        const int steps=p.detail ? 12 : 30;
        const float r=std::min(p.h.y-.6f,8.f);
        arc(p,{-p.h.x*.42f,0},0,r,0,Tau,steps,color(0),.010f);
        arc(p,{p.h.x*.42f,0},r*.62f,r,0,Tau,steps,color(1),.012f);
        arc(p,{p.h.x*.42f,0},0,r*.34f,0,Tau,steps,color(2),.012f);
        p.lay({0,0},{1.1f,2*p.h.y-.6f},color(3),.014f);
    }
    const Mat concrete{0xaeb1ad,.5f,0,.04f,Surface::Concrete},edge=brushed;
    for (int i=0;i<4;++i) {
        const Plot c=p.corner(i);
        const unsigned seed=rng.next();
        if (i%2==0) {
            const float high=1.5f+.3f*float(seed%3);
            quarterPipe(c.at({c.h.x-high*1.2f-1.4f,0}),2*c.h.y-.3f,high,seed,p.detail);
            // A low ledge to slide along.
            Geo ledge=c.at({-c.h.x+2.8f,.2f*c.h.y});
            if (!ledge.fixture({4.4f,.7f},.45f) && p.detail<2) {
                block(ledge,{},{4.4f,.7f,.45f},concrete);
                if (!p.detail) ledge.beam({-2.2f,-.35f,.45f},{2.2f,-.35f,.45f},.06f,.06f,edge);
            }
        } else {
            // Up, across and down again, with a rail along the flat top.
            const float width=std::min(2*c.h.x-.6f,4.2f),high=.9f,flat=1.6f,run=2.5f;
            Geo box=c.at({});
            if (!box.fixture({width,2*flat},high) && p.detail<2) {
                for (float s:{-1.f,1.f}) {
                    Geo half=box.local({},s*Pi*.5f); // X along the run.
                    const float w=width*.5f;
                    half.quad({flat+run,-w,.01f},{flat+run,w,.01f},{flat,w,high},{flat,-w,high},color(4));
                    half.quad({0,-w,high},{flat,-w,high},{flat,w,high},{0,w,high},concrete);
                    for (float e:{-1.f,1.f}) {
                        const V3 a{0,e*w,0},b{flat+run,e*w,0},u{flat,e*w,high},v{0,e*w,high};
                        if (e>0) half.quad(b,a,v,u,color(5));
                        else half.quad(a,b,u,v,color(5));
                    }
                }
                if (!p.detail) {
                    box.tube({0,-flat,high+.55f},{0,flat,high+.55f},.05f,edge,6);
                    for (float y:{-flat+.3f,0.f,flat-.3f}) box.beam({0,y,high},{0,y,high+.55f},.05f,.05f,edge);
                }
            }
        }
        globe(c,{-c.h.x+.5f,-c.h.y+.5f},k.glow,3.8f);
    }
}

// Buses rest on both sides of a lane, as their drivers left them.
void busYard(const Plot& p,const Look& k,Rng rng) {
    ground(p,k,{0x8c8f94,.5f,0,0,Surface::Asphalt},false);
    const bool both=p.h.y>=12.4f;
    const float room=p.h.x-Lane*.5f,nose=both ? p.h.y-8.9f : p.h.y-8.7f;
    const int bays=int(room/3.6f);
    const float pitch=room/float(bays);
    for (float s:{1.f,-1.f}) {
        if (s<0 && !both) break;
        for (float e:{-1.f,1.f}) for (int i=0;i<=bays;++i) {
            const float x=e*(Lane*.5f+pitch*float(i));
            if (p.near()) p.lay({x,s*(nose+4.2f)},{.12f,8.4f},yellow,.013f);
            const unsigned seed=rng.next();
            if (i==bays || seed%5==0) continue;
            // Some have backed in, and few stop right at the line.
            const bool back=(seed>>12)%3==0;
            const float stop=nose+.07f*float((seed>>16)%8);
            Geo bus=p.at({x+e*pitch*.5f,s*(back ? stop+8.2f : stop)},(back ? s : -s)*Pi*.5f);
            if (!bus.fixture({8.2f,2.5f},seed&2 ? 4.25f : 3.05f,{-4.1f,0,0})) nightBus(bus,seed,p.detail>=2 ? 3 : p.detail);
        }
        for (float e:{-1.f,1.f}) p.glow({e*room*.6f,s*(nose-2)},6.5f,0xffe6bd,.55f,5);
        globe(p,{-Lane*.5f+.5f,s*(p.h.y-.6f)},k.glow,4.2f);
        globe(p,{Lane*.5f-.5f,s*(p.h.y-.6f)},k.glow,4.2f);
    }
    if (!both) for (float e:{-1.f,1.f}) collectionBin(p.at({e*(p.h.x-1.4f),-p.h.y+.7f},Pi*.5f),k.paint,p.detail ? 2 : 0);
}

// Pressed layers, a little uneven, held by three straps.
void bale(Geo g,V3 size,Mat stock,Rng& rng) {
    block(g,{},size,stock);
    const Mat deep{tint(stock.color,.62f),stock.rough,0,stock.glow}, pale{tint(stock.color,1.22f),stock.rough,0,stock.glow};
    for (int i=0;i<4;++i) {
        Geo face=g.local({},Pi*.5f*float(i));
        const float out=.5f*(i%2 ? size.y : size.x),wide=i%2 ? size.x : size.y;
        for (int k=0;k<5;++k) {
            const float run=wide*rng.range(.35f,.9f);
            facePanel(face,{out+.004f,(wide-run)*rng.range(-.5f,.5f),size.z*(.12f+.19f*float(k))+rng.range(-.03f,.03f)},run,rng.range(.014f,.04f),k%3==1 ? pale : deep);
        }
        if (i%2) for (float x:{-.33f,0.f,.33f}) facePanel(face,{out+.010f,x*size.x,.5f*size.z},.028f,size.z,dark);
    }
    for (float x:{-.33f,0.f,.33f}) {
        const float a=x*size.x-.014f,b=a+.028f,y=.5f*size.y+.010f,z=size.z+.008f;
        g.quad({a,-y,z},{b,-y,z},{b,y,z},{a,y,z},dark);
    }
}

// Everything sorted into bays between walls of concrete blocks.
void sortingYard(const Plot& p,const Look& k,Rng rng) {
    ground(p,k,{0x6d6f6c,.65f,0,0,Surface::Concrete},false);
    constexpr RGB bales[]{0xb89f78,0x9fb4be,0x7f8a8e,0x9a6a3a,0x4f8f6a,0xc9c4b4};
    const Mat blocks=laid(Cover::Block,0x9a9c96,.8f,.03f);
    for (int i=0;i<4;++i) {
        const Plot c=p.corner(i);
        Rng r{rng.next()};
        const float width=2*c.h.x,deep=std::min(2*c.h.y-.4f,4.6f),back=c.h.y-.35f;
        const int bays=std::max(1,int(width/4.1f));
        const float bay=width/float(bays);
        const unsigned painter=r.next();
        Geo wall=c.at({0,back},Pi*.5f);
        if (!wall.fixture({.6f,width},2.4f) && p.detail<2) {
            block(wall,{},{.6f,width,2.4f},blocks);
            mural(wall.local({.31f,0,.1f}),width-.4f,2.2f,painter,p.detail);
        }
        for (int j=0;j<=bays;++j) {
            Geo side=c.at({-c.h.x+.3f+(width-.6f)*float(j)/float(bays),back-deep*.5f});
            if (!side.fixture({.6f,deep-.6f},1.8f) && p.detail<2) block(side,{},{.6f,deep-.6f,1.8f},blocks);
        }
        for (int j=0;j<bays;++j) {
            const Mat stock{bales[r.index(6)],.85f,0,.03f};
            const int nx=std::max(1,int((bay-.9f)/1.25f)),high=1+r.index(3);
            const float reach=std::min(deep-1.2f,2.4f);
            Geo pile=c.at({-c.h.x+.3f+(width-.6f)*(float(j)+.5f)/float(bays),back-.4f-reach*.5f});
            if (pile.fixture({float(nx)*1.25f,reach},.95f*float(high))) continue;
            if (p.detail) {
                block(pile,{},{float(nx)*1.2f,reach,.95f*float(high)},stock);
                continue;
            }
            for (int z=0;z<high;++z) for (int x=0;x<nx;++x) for (int y=0;y<2-(z==high-1 && z ? 1 : 0);++y) {
                const Mat one{tint(stock.color,r.range(.8f,1.12f)),stock.rough,0,stock.glow};
                bale(pile.local({1.25f*(float(x)+.5f-.5f*float(nx)),reach*(.26f-.52f*float(y)),.95f*float(z)},r.range(-.05f,.05f)),{1.15f,reach*.48f,.9f},one,r);
            }
        }
        // An open skip where the bays leave room for it.
        if (2*c.h.y-deep>4 && !(i%2)) {
            Geo skip=c.at({.2f*c.h.x,-c.h.y+1.7f});
            if (!skip.fixture({5.6f,2.3f},1.7f) && p.detail<2) {
                block(skip,{},{5.6f,2.3f,1.7f},{k.paint,.55f,.3f,.03f,Surface::Metal});
                skip.cone({0,0,1.65f},{0,0,2.1f},1.6f,.3f,{0x6b4a36,.85f},p.detail ? 5 : 9,false);
            }
        }
        c.glow({0,back-deep-.6f},5,0xffe2b0,.70f,6);
        globe(c,{-c.h.x+.5f,-c.h.y+.5f},0xffe2b0,4.2f);
    }
}

// Slabs from a site to the street, with a low light every few steps.
void footpath(const Plot& p,const Look& k) {
    p.lay({},p.h*2,{0x9c9484,.7f,0,0,Surface::Concrete},.008f,3);
    if (p.detail==2) return;
    for (float s:{-1.f,1.f}) line(p,{-p.h.x,s*(p.h.y-.1f)},{p.h.x,s*(p.h.y-.1f)},.2f,stone,.011f);
    const int lights=int(p.h.x/3);
    for (int i=0;i<lights;++i) {
        const V2 foot{(float(i)+.5f-.5f*float(lights))*6,(i%2 ? 1.f : -1.f)*(p.h.y+.2f)};
        p.glow(foot,3.2f,k.glow,.55f,.6f);
        if (!p.near()) continue;
        const Geo at=p.at(foot);
        block(at,{},{.14f,.14f,.34f},dark);
        block(at,{0,0,.34f},{.18f,.18f,.12f},lit(k.glow,2.2f));
    }
}

// Ferns, stones and a lit path where it is too dark for lawn.
void shadeGarden(const Plot& whole,const Look& k,Rng rng) {
    const Plot p=whole.h.y>whole.h.x ? whole.turned() : whole;
    ground(p,k,{0x8b8375,.85f,0,0,Surface::Rock},false);
    const float path=1.7f,bed=(p.h.y-path)-.4f;
    const Mat timber{0xc98b52,.53f},light=lit(k.glow,2.4f),rock{0x7d8387,.85f,0,.02f,Surface::Rock};
    for (float s:{-1.f,1.f}) {
        const V2 mid{0,s*(path+bed*.5f+.1f)},half{p.h.x-.5f,bed*.5f};
        if (p.detail<2) p.lay(mid,half*2,soil,.016f);
        kerbs(p,mid,half);
        const int plants=int(half.x*half.y*.55f);
        for (int i=0;i<plants && p.draws() && p.detail<2;++i) {
            const V2 at=mid+V2{rng.range(-1.f,1.f)*(half.x-.7f),rng.range(-1.f,1.f)*(half.y-.6f)};
            const float size=rng.range(.55f,1.15f);
            const RGB tone=mixColor(k.leaf,rng.index(3) ? 0xffffff : 0xd8c07a,rng.range(.3f,.6f));
            const V2 turn=dir(rng.range(0,Pi))*size;
            Geo fern=p.at(at);
            fern.bough({0,0,size*.55f},{turn,0},Up*(size*.62f),i%2,tone);
            if (!p.detail) fern.bough({0,0,size*.55f},{right(turn),0},Up*(size*.62f),(i+1)%2,tone);
        }
        for (int i=0;i<3;++i) {
            const V2 at=mid+V2{half.x*(-.6f+.6f*float(i))+rng.range(-1.5f,1.5f),rng.range(-.4f,.4f)*half.y};
            const float r=rng.range(.5f,.9f);
            Geo boulder=p.at(at,rng.range(0,Pi));
            if (!boulder.fixture({1.5f*r,1.2f*r},r*.8f) && p.detail<2) boulder.ellipsoid({0,0,r*.2f},{r,.8f*r,.7f*r},rock,p.detail ? 5 : 8,p.detail ? 3 : 5);
            if (s>0 || i==1) globe(p,{half.x*(-.7f+.7f*float(i)),s*(path+.15f)},k.glow,2.6f);
        }
        seat(p.at({s*half.x*.35f,s*(path-.5f)},s*Pi*-.5f),p.city,timber,light,p.detail ? 2 : 0);
    }
}

// ---- Car park ----

// A roof on slim posts over a row of bays. Charging points stand at the heads under it.
void canopy(const Plot& p,float x0,float x1,float head,float s,const Look& k) { // Bays open towards y*s<0.
    const float depth=4.9f,high=3.5f,low=3.05f,length=x1-x0;
    const int posts=std::max(2,int(std::lround(length/5.6f))+1);
    for (int i=0;i<posts;++i) {
        Geo g=p.at({lerp(x0+.2f,x1-.2f,float(i)/float(posts-1)),head-s*.13f});
        if (g.fixture({.22f,.22f},low) || p.detail>=2) continue;
        g.tube({},{0,0,low},.12f,frameMetal,4,false);
        if (!p.detail) g.beam({0,0,low-.9f},{0,-s*2.6f,high-.22f},.10f,.16f,frameMetal);
    }
    const V2 mid{(x0+x1)*.5f,head-s*depth*.5f};
    Geo g=p.tilted(mid);
    g.roof({0,0,(high+low)*.5f},{length,depth,.7f});
    if (!p.draws()) return;
    const float hx=length*.5f,hy=depth*.5f;
    const V3 a{-hx,s*hy,low},b{hx,s*hy,low},c{hx,-s*hy,high},d{-hx,-s*hy,high},up=Up*.14f;
    const Mat panel{0x16263c,.22f,.5f,.015f},light=lit(k.glow,2.6f);
    g.quad(a+up,b+up,c+up,d+up,panel);
    g.quad(d-Up*.02f,c-Up*.02f,c+up,d+up,light);
    if (p.detail>=2) return;
    g.quad(a,b,c,d,{0xb9c4c8,.5f,.1f,.10f});
    g.quad(a,b,b+up,a+up,frameMetal);
    g.quad(a,d,d+up,a+up,light);
    g.quad(b,c,c+up,b+up,light);
    p.glow(mid,std::max(hx,hy)*1.05f,mixColor(k.glow,0xffffff,.4f),.70f);
    for (float x=x0+2;x<x1;x+=4) p.lamp({x,mid.y},2.9f,6,1.5f);
    if (p.detail) return;
    for (int i=1;i<int(length/1.4f);++i) { // Seams of the solar roof.
        const float t=-hx+1.4f*float(i);
        g.quad({t,s*hy,low+.15f},{t+.04f,s*hy,low+.15f},{t+.04f,-s*hy,high+.15f},{t,-s*hy,high+.15f},{0x8fa6b4,.4f,.5f});
    }
    for (float y:{-.55f,.75f}) {
        const float z=lerp(low,high,(1-y)*.5f)-.02f;
        g.quad({-hx+.4f,s*hy*y,z},{hx-.4f,s*hy*y,z},{hx-.4f,s*hy*y-.12f,z},{-hx+.4f,s*hy*y-.12f,z},lit(0xeaf6ff,2.2f));
    }
}

void parkingSign(Geo g,const Look& k,int free,int detail) { // Read from +X and -X.
    if (g.fixture({.5f,.5f},6.4f)) return;
    const Mat blue=lit(0x1f6fe0,1.05f);
    if (detail>=2) return facePanel(g,{0,0,5.4f},1.9f,2.6f,blue);
    g.box({0,0,2.2f},{.3f,.42f,4.4f},frameMetal);
    g.box({0,0,5.3f},{.34f,1.9f,2.8f},dark);
    for (float s:{-1.f,1.f}) {
        Geo face=g.local({},s>0 ? 0 : Pi);
        facePanel(face,{.18f,0,5.78f},1.76f,1.7f,blue);
        face.text({.19f,0,5.76f},{0,-1,0},Up,"P",1.5f,lit(0xffffff,3.2f),.62f);
        face.text({.19f,0,4.42f},{0,-1,0},Up,std::to_string(free),.62f,lit(0x62ff9a,3),.62f);
        if (!detail) facePanel(face,{.18f,0,3.86f},1.76f,.06f,lit(k.glow,2.4f));
    }
}

void carPark(const Plot& whole,Zone zone,const Look& k,Rng rng) {
    const Plot p=whole.h.y>whole.h.x ? whole.turned() : whole; // Aisles run along X.
    const bool industrial=zone==Zone::Kiln || zone==Zone::Breakwater || zone==Zone::WestQuay;
    const int modules=std::max(1,int(p.h.y*2/15.9f));
    const float module=p.h.y*2/float(modules);
    const float bay=std::clamp((module-Lane)*.5f,4.75f,5.3f),verge=std::max(0.f,module*.5f-Lane*.5f-bay);
    const Mat stripe=industrial ? yellow : paint;
    ground(p,k,{0x989690,.46f,0,0,Surface::Asphalt},false);
    const float ends=1.7f,span=p.h.x-Lane*.5f-ends; // One half row, between the crossing and the island at its end.
    const int bays=std::max(1,int(span/2.75f));
    const float pitch=span/float(bays);
    const int covered=rng.index(modules*4),charging=rng.index(modules*4);
    constexpr RGB coats[]{0xede7dc,0x344456,0xbbc6ce,0x983b35,0x38695f,0xb9a991,0x376291,0x565257};
    int row=0,free=0,parked=0;
    for (int m=0;m<modules;++m) {
        const float aisle=-p.h.y+module*(float(m)+.5f);
        if (p.near()) {
            for (float x=-p.h.x+2;x<p.h.x-2;x+=4.4f) if (std::abs(x)>Lane*.5f+1) p.lay({x,aisle},{1.7f,.10f},paint,.013f);
            for (float s:{-1.f,1.f}) { // Arrows
                Geo arrow=p.tilted({s*(Lane*.5f+2.6f),aisle+s*1.5f},s>0 ? 0 : Pi);
                arrow.tri({1.1f,0,.014f},{.2f,.45f,.014f},{.2f,-.45f,.014f},paint);
                arrow.quad({-1.2f,-.12f,.014f},{.2f,-.12f,.014f},{.2f,.12f,.014f},{-1.2f,.12f,.014f},paint);
            }
        }
        for (float s:{-1.f,1.f}) for (float e:{-1.f,1.f}) {
            Rng r{rng.next()};
            const float front=aisle+s*Lane*.5f,head=front+s*bay; // Bays run from front to head.
            const float x0=e>0 ? Lane*.5f : -Lane*.5f-span,x1=x0+span;
            const bool roof=!p.covered() && (row==covered || (modules>1 && row==(covered+modules*2+1)%(modules*4))),ev=row==covered || row==charging;
            const int busy=(zone==Zone::Speedway || zone==Zone::Skyport ? 58 : 22)+r.index(42); // Everybody comes for the race.
            ++row;
            if (p.detail>=2 && !roof && e>0) { // A band of roofs stands for the cars.
                const float reach=p.h.x-ends-.6f;
                p.at({0,front+s*bay*.5f}).quad({-reach,-1.6f,1.3f},{reach,-1.6f,1.3f},{reach,1.6f,1.3f},{-reach,1.6f,1.3f},{0x59636b,.4f,.3f});
            }
            if (p.near()) {
                for (int i=0;i<=bays;++i) p.lay({x0+pitch*float(i),front+s*bay*.5f},{.10f,bay},stripe,.012f);
                if (ev) for (int i=0;i<bays;++i) p.lay({x0+pitch*(float(i)+.5f),front+s*bay*.5f},{pitch-.24f,bay-.3f},{0x1f7a66,.55f,0,.05f,Surface::Concrete},.010f);
            }
            for (int i=0;i<bays;++i) {
                const float x=x0+pitch*(float(i)+.5f);
                const float yaw=s*Pi*.5f;
                wheelStop(p.tilted({x,head-s*.55f},yaw),p.detail ? 2 : 1,industrial);
                TrafficCar car;
                const int pick=r.index(100);
                car.style=pick<34 ? 0 : pick<58 ? 3 : pick<(industrial ? 90 : 72) ? 1 : 4;
                car.color=tint(coats[r.index(8)],r.range(.87f,1.05f));
                const float turn=(r.index(3) ? 0 : Pi)+r.range(-.03f,.03f),slip=r.range(-.12f,.12f);
                if (r.index(100)>=busy) {++free; continue;}
                ++parked;
                // Long ones only where the bay holds them, so that nothing reaches into the aisle.
                if (2*car.halfLength()>bay-.46f) car.style=0;
                if (p.detail>=2) continue;
                parkedCar(p.tilted({x+slip,head-s*(.42f+car.halfLength())},yaw+turn),p.city,car,p.detail ? (parked%3 ? 2 : 1) : 0,industrial,
                          (zone==Zone::Speedway || zone==Zone::Skyport) && parked%6);
            }
            if (ev) for (int i=0;i<bays;i+=2) chargePoint(p.tilted({x0+pitch*float(i+1)-(i+1==bays ? .4f : 0),head-s*.2f},-s*Pi*.5f),p.city,p.detail ? 2 : 0,0,false);
            if (roof) canopy(p,x0,x1,head,s,k);
            else globe(p,{x0+pitch*float(bays/2),head-s*.16f},mixColor(k.glow,0xffffff,.5f),4.8f);
            // An island with a tree closes the row.
            const V2 island{e*(p.h.x-ends*.5f),front+s*bay*.5f};
            const float tall=r.range(5.4f,7.2f);
            const Rng leaves{r.next()};
            // The grass lies over the painted light, which would turn it grey, and glows a little instead.
            if (p.detail<2) p.lay(island,{ends-.2f,bay},{industrial ? soil.color : turf.color,.9f,0,.30f,Surface::Rock},.036f);
            kerbs(p,island,{ends*.5f-.1f,bay*.5f});
            if (row%2) globe(p,island,k.glow,4.2f);
            else if (!roof && !p.covered() && (p.detail<2 || row%4==0)) tree(p.at(island),tall,k.leaf,false,leaves,p.detail);
            if (verge>.7f) { // What is left between the rows is planted.
                const V2 green{(x0+x1)*.5f,head+s*verge*.5f};
                if (p.detail<2) p.lay(green,{span,verge-.1f},turf,.012f);
                kerbs(p,green,{span*.5f,verge*.5f-.08f});
                hedge(p,{x0+.6f,green.y-(verge>3 ? s*(verge*.5f-.6f) : 0)},{x1-.6f,green.y-(verge>3 ? s*(verge*.5f-.6f) : 0)},k.leaf,.85f);
                for (int i=0;i<int(span/6) && verge>3 && !p.covered();++i) {
                    const V2 spot{x0+span*(float(i)+.5f)/float(int(span/6))+r.range(-.6f,.6f),green.y+s*verge*.14f};
                    const float high=r.range(5.6f,7.8f);
                    const Rng crown{r.next()};
                    if (p.detail<2) tree(p.at(spot),high,k.leaf,false,crown,p.detail);
                }
            }
            if (s==e) collectionBin(p.at({e*(p.h.x-ends*.5f),front+s*.6f},s>0 ? -Pi*.5f : Pi*.5f),k.paint,p.detail ? 2 : 0);
        }
    }
    const float edge=-p.h.y+module*.5f+Lane*.5f;
    parkingSign(p.at({p.h.x-.5f,edge+.55f}).local({0,0,std::min(0.f,p.ceiling-6.7f)}),k,free,p.detail);
    if (!p.detail) for (int i=0;i<3;++i) apronPiece(p.at({-p.h.x+1.f+.9f*float(i),edge+.35f}),Fixture::Cone,0,0);
    for (float s:{-1.f,1.f}) if (p.h.x>14 && p.detail<2) {
        floodlight(p.at({s*(Lane*.5f+.4f),s*(p.h.y-.4f)},s>0 ? -Pi*.5f : Pi*.5f),std::min(8.5f,p.ceiling-.7f),p.detail);
        p.glow({0,s*(p.h.y-7)},9,0xdcebff,.50f,8);
    }
}

// ---- The islands of the race track and the airport ----

// Two campaigns side by side on a steel frame, for the traffic of both ways. Read from +X and -X.
void billboard(Geo g,Rng ads,int detail) {
    constexpr float w=6.6f,h=6.4f,foot=3.4f;
    for (float s:{-1.f,1.f}) g.local({0,s*2.4f,0}).fixture({.4f,.4f},foot+h);
    if (g.mesh.fixturesOnly()) return;
    g.box({0,0,foot+.5f*h},{.5f,w+.3f,h+.3f},dark);
    // The narrowest site is 18 m. Advance five slots per site so adjacent
    // frames never overlap and the same four prints don't cycle every 16 sites.
    const bool alongX=std::abs(g.frame.y.x)>.5f;
    const V3 center=g.frame.origin;
    const int row=int(std::floor((alongX ? center.y : center.x)/18));
    const int station=int(std::floor((alongX ? center.x : center.y)/18));
    const unsigned seed=mixBits(cellKey(row,int(alongX)));
    int panels[4];
    for (int i=0;i<4;++i) {
        panels[i]=campaignAt(seed,5*station+i);
        std::swap(panels[i],panels[ads.index(i+1)]);
    }
    for (float s:{-1.f,1.f}) {
        Geo face=g.local({0,0,foot+.5f*h},s>0 ? 0 : Pi);
        for (int i=0;i<2;++i) face.poster({.27f,(float(i)-.5f)*w*.5f,0},{0,-1,0},panels[2*int(s>0)+i],w*.5f-.06f,h,4.2f);
        if (detail>=2) continue;
        g.beam({0,s*2.4f,0},{0,s*2.4f,foot},.34f,.34f,frameMetal);
        facePanel(face,{.28f,0,-.5f*h-.1f},w,.08f,lit(0xffe6c0,2.4f));
        if (!detail) for (float y:{-2.2f,0.f,2.2f}) face.beam({.2f,y,.5f*h+.1f},{1.3f,y,.5f*h+.5f},.06f,.06f,frameMetal);
    }
}

// A name on two posts, high enough to find from the street. Read from +X and -X.
void roadSign(Geo g,std::string_view name,std::string_view below,RGB color,float height,int detail) {
    const float letters=1.5f,w=.62f*letters*float(name.size())+1.2f,z=height-1.4f;
    for (float s:{-1.f,1.f}) g.local({0,s*w*.3f,0}).fixture({.3f,.3f},height);
    if (g.mesh.fixturesOnly()) return;
    const Mat neon=lit(color,3.4f);
    g.box({0,0,z},{.5f,w,2.4f},dark);
    for (float s:{-1.f,1.f}) {
        Geo face=g.local({},s>0 ? 0 : Pi);
        face.text({.27f,0,z-.04f},{0,-1,0},Up,name,letters,neon,.62f);
        if (detail>=2) continue;
        g.beam({0,s*w*.3f,0},{0,s*w*.3f,height+.5f},.26f,.26f,frameMetal);
        for (float e:{-1.f,1.f}) {
            facePanel(face,{.27f,0,z+e*1.12f},w-.16f,.08f,lit(0xffe2a8,2.6f));
            facePanel(face,{.27f,e*(.5f*w-.08f),z},.08f,2.3f,lit(0xffe2a8,2.6f));
        }
        if (below.empty()) continue;
        g.box({0,0,z-2.f},{.34f,w*.72f,.95f},dark);
        face.text({.18f,0,z-2.02f},{0,-1,0},Up,below,std::min(.6f,(w*.72f-.4f)/(.62f*float(below.size()))),lit(0xffe2a8,2.4f),.62f);
    }
}

void flag(Geo g,float height,RGB color,int detail) {
    if (g.fixture({.16f,.16f},height) || detail>=2) return;
    g.cone({},{0,0,height},.06f,.03f,brushed,detail ? 3 : 5,false);
    const Mat cloth{color,.8f,0,.14f},pale{mixColor(color,0xffffff,.8f),.8f,0,.14f};
    V3 last{.03f,0,height-.1f};
    const int waves=detail ? 1 : 3;
    for (int i=1;i<=waves;++i) {
        const float t=float(i)/float(waves);
        const V3 next{1.7f*t,waves>1 ? .13f*std::sin(4.4f*t) : 0,height-.1f-.16f*t};
        for (int band=0;band<2;++band) {
            const V3 a=last-Up*(.52f*float(band)),b=next-Up*(.52f*float(band)),down=Up*.52f;
            const Mat& m=band ? pale : cloth;
            g.quad(a-down,b-down,b,a,m);
            g.quad(b-down,a-down,a,b,m);
        }
        last=next;
    }
}

// A motorhome with its awning out on the +Y side.
void parkedHome(Geo g,RGB color,unsigned seed,int detail) {
    constexpr float w=2.3f,top=2.95f;
    if (g.fixture({7.2f,w},top)) return;
    if (!g.mesh.loose) motorhome(g,color,seed,detail);
    g.roof({-.9f,.5f*w+1.2f,2.5f},{3.2f,2.4f,.2f});
    if (detail>=2) return;
    const Mat stripe{color,.8f,0,.16f},pale{0xf1ead8,.8f,0,.16f};
    const int bands=detail ? 1 : 6;
    for (int i=0;i<bands;++i) {
        const float a=-2.5f+3.2f*float(i)/float(bands),b=a+3.2f/float(bands);
        const Mat& m=i%2 ? pale : stripe;
        g.quad({a,.5f*w,2.72f},{b,.5f*w,2.72f},{b,.5f*w+2.4f,2.3f},{a,.5f*w+2.4f,2.3f},m);
        g.quad({b,.5f*w,2.70f},{a,.5f*w,2.70f},{a,.5f*w+2.4f,2.28f},{b,.5f*w+2.4f,2.28f},m);
    }
    if (detail) return;
    for (float x:{-2.45f,.65f}) g.tube({x,.5f*w+2.36f,0},{x,.5f*w+2.36f,2.3f},.025f,brushed,4,false);
    g.box({-.9f,.5f*w+.05f,2.62f},{2.4f,.05f,.05f},lit(0xffe0ac,3.4f));
}

void tent(Geo g,RGB color,float glow,int detail) { // The door looks towards +X.
    if (g.fixture({2.2f,2.2f},1.4f,{},Fixture::Bench) || detail>=2) return;
    const Mat cloth{color,.8f,0,glow},door{mixColor(color,0xffe3b0,.55f),.8f,0,glow*2.2f};
    const int sides=detail ? 4 : 8;
    g.cone({0,0,-.02f},{0,0,.72f},1.3f,1.04f,cloth,sides,false);
    g.cone({0,0,.72f},{0,0,1.42f},1.04f,.10f,cloth,sides,false);
    if (detail) return;
    Geo flap=g.local({1.02f,0,.5f},0,.20f);
    facePanel(flap,{.17f,0,0},.8f,.98f,door);
    for (int i=0;i<4;++i) {
        const V2 d=dir(Tau*(float(i)+.5f)/4);
        g.beam({d*1.1f,.7f},{d*1.95f,0},.02f,.02f,brushed);
    }
}

void foldingChair(Geo g,RGB color) { // Faces +X.
    const Mat cloth{color,.8f,0,.10f};
    g.quad({-.24f,-.26f,.40f},{.24f,-.26f,.46f},{.24f,.26f,.46f},{-.24f,.26f,.40f},cloth);
    for (float s:{-1.f,1.f}) { // The back shows from both sides.
        const float y=s*.26f;
        g.quad({-.24f,-y,.42f},{-.24f,y,.42f},{-.42f,y,.98f},{-.42f,-y,.98f},cloth);
        g.beam({-.34f,y,0},{.26f,y,.6f},.03f,.03f,brushed);
        g.beam({.26f,y,0},{-.42f,y,1.f},.03f,.03f,brushed);
    }
}

// Folding chairs around a grill. All of it goes over together.
void grillParty(const Plot& p,V2 at,RGB color,Rng rng) {
    Geo g=p.at(at,rng.range(0,Tau));
    if (g.fixture({1.9f,1.9f},.9f,{},Fixture::Bench) || p.detail) return;
    if (!g.mesh.loose) p.glow(at,2.6f,0xff9a4a,.8f,1.6f);
    for (int i=0;i<4;++i) if (i!=int(rng.index(5))) foldingChair(g.local({dir(Tau*float(i)/4)*1.15f,0},Tau*float(i)/4+Pi+rng.range(-.3f,.3f)),i%2 ? color : 0x35505e);
    for (int i=0;i<3;++i) g.beam({dir(Tau*float(i)/3)*.30f,0},{dir(Tau*float(i)/3)*.10f,.66f},.03f,.03f,dark);
    g.cone({0,0,.55f},{0,0,.78f},.14f,.34f,dark,9,false);
    g.cone({0,0,.76f},{0,0,.77f},.32f,0,lit(0xff5a1c,2.2f),9,false);
}

// Where the fans live for the weekend: motorhomes, vans and tents on a mown field, with gravel ways between them.
void camp(const Plot& p,const Look& k,bool infield,Rng rng) { // Inside the oval everybody watches from the roof.
    const Mat gravel{0x857a68,.92f,0,0,Surface::Rock};
    constexpr RGB colors[]{0xb8231f,0x2456a8,0xd08a22,0x168a86,0x5b3a96,0x3f7a48,0xc9402f,0xe0b030};
    const Mat meadow{0x55683f,.88f,0,0,Surface::Rock};
    ground(p,k,meadow,false);
    p.lay({},{2*p.h.x,Lane},gravel,p.detail>=2 ? .03f : .012f);
    p.lay({},{Lane,2*p.h.y},gravel,p.detail>=2 ? .03f : .013f);
    Rng ragged=rng;
    if (p.near()) for (int i=0;i<8;++i) { // Grass grows into them, here a little and there up to the ruts.
        const Plot arm{p.g.local({},float(i/2)*Pi*.5f),p.city,i/2%2 ? V2{p.h.y,p.h.x} : p.h,p.detail,p.lamps};
        const float side=i%2 ? 1.f : -1.f,from=Lane*.5f,step=1.6f;
        const int steps=int((arm.h.x-from)/step);
        std::uint32_t last=0;
        for (int n=0;n<=steps;++n) {
            const float x=from+(arm.h.x-from)*float(n)/float(steps),deep=n ? ragged.range(.15f,1.f) : 0;
            Geo land=arm.g;
            const auto corner=[&](float y,const Mat& m) {return land.vertex(arm.on({x,side*y},.016f),Up,V2{x,side*y}*.5f,m);};
            const auto first=corner(from+.05f,meadow);
            corner(from-deep,gravel);
            if (n && side>0) {land.face(last,last+1,first+1); land.face(last,first+1,first);}
            else if (n) {land.face(last,first+1,last+1); land.face(last,first,first+1);}
            last=first;
        }
    }
    int number=0;
    for (int i=0;i<4;++i) {
        const Plot c=p.corner(i);
        Rng r{rng.next()};
        const V2 s=c.h*2;
        const int nx=std::max(1,int(s.x/10.4f)),ny=std::max(1,int((s.y-1)/8.6f));
        const V2 pitch{s.x/float(nx),(s.y-1)/float(ny)};
        for (int y=0;y<ny;++y) for (int x=0;x<nx;++x) {
            const V2 at=-c.h+V2{(float(x)+.5f)*pitch.x,(float(y)+.5f)*pitch.y};
            const int pick=r.index(100);
            const RGB color=colors[r.index(8)],other=colors[r.index(8)];
            const bool turn=r.index(2);
            Rng own{r.next()};
            ++number;
            const V2 seat=at+V2{turn ? .6f : -.6f,turn ? -3.f : 3.f};
            if (pick<46) {
                const V2 park=at-V2{0,turn ? -.9f : .9f};
                Geo home=c.at(park+V2{own.range(-.6f,.6f),0},(turn ? Pi : 0)+own.range(-.05f,.05f));
                parkedHome(home,color,own.next(),p.detail);
                if ((infield || own.index(4)==0) && p.draws() && p.detail<2) {
                    for (float e:{-1.f,1.f}) home.box({-.8f,e*1.05f,3.75f},{5.2f,.05f,.06f},brushed);
                    for (int j=0;j<4;++j) home.box({-3.4f+1.73f*float(j),j%2 ? 1.05f : -1.05f,3.35f},{.05f,.05f,.8f},brushed);
                    for (int j=0;j<(p.detail ? 2 : 4);++j) {
                        const unsigned v=own.next();
                        traveller(home.local({-2.9f+1.35f*float(j)+own.range(-.3f,.3f),own.range(-.6f,.6f),2.96f},own.range(0,Tau)),v,p.detail>0);
                    }
                }
                if (own.index(3)) grillParty(c,seat+V2{0,turn ? -.3f : .3f},other,Rng{own.next()});
                else tableSet(c.at(seat),{0xb98a5a,.6f},0,k.glow,p.detail);
            } else if (pick<66) {
                TrafficCar car;
                car.style=own.index(3) ? 1 : 3;
                car.color=tint(color,.8f);
                if (p.detail<2) parkedCar(c.tilted(at-V2{2.2f,0},Pi*.5f+own.range(-.08f,.08f)),p.city,car,p.detail);
                tent(c.at(at+V2{1.9f,1.5f},own.range(0,Tau)),other,.16f,p.detail);
                if (own.index(2)) tent(c.at(at+V2{1.7f,-1.7f},own.range(0,Tau)),color,.10f,p.detail);
            } else if (pick<86) {
                tent(c.at(at+V2{-2.8f,own.range(-1.f,1.f)},own.range(-.6f,.6f)),color,.18f,p.detail);
                tent(c.at(at+V2{2.8f,own.range(-1.f,1.f)},Pi+own.range(-.6f,.6f)),other,.12f,p.detail);
                grillParty(c,at,color,Rng{own.next()});
            } else {
                // A pavilion with long tables.
                Geo roof=c.at(at);
                for (V2 q:{V2{2.4f,2.4f},V2{-2.4f,2.4f},V2{-2.4f,-2.4f},V2{2.4f,-2.4f}}) post(c.at(at+q),2.5f,brushed,p.detail,.05f);
                roof.roof({0,0,2.9f},{5.2f,5.2f,.8f});
                if (p.draws()) {
                    Geo cloth=roof.local({},Pi*.25f);
                    cloth.cone({0,0,2.5f},{0,0,3.9f},3.6f,.12f,{color,.8f,0,.16f},4,false);
                    if (p.near()) cloth.cone({0,0,2.18f},{0,0,2.5f},3.6f,3.6f,{0xf1ead8,.8f,0,.16f},4,false);
                    c.glow(at,3.2f,0xffcf8a,.9f,2.3f);
                    constexpr std::string_view names[]{"MEDICAL","GRILL","BEER TENT","INFO","SHOWERS"};
                    const std::string_view name=names[own.index(5)];
                    if (p.detail<2) for (float e:{-1.f,1.f}) {
                        Geo banner=roof.local({},e*Pi*.5f);
                        facePanel(banner,{2.56f,0,2.75f},4.6f,.62f,{color,.6f,0,.12f});
                        if (!p.detail) banner.text({2.58f,0,2.74f},{0,-1,0},Up,name,.46f,lit(0xfff1d8,1.6f),.62f);
                    }
                }
                for (float e:{-1.2f,1.2f}) tableSet(c.at(at+V2{e,own.range(-.6f,.6f)}),{0xb98a5a,.6f},0,k.glow,p.detail);
            }
            if (number%5==0) flag(c.at(at+V2{pitch.x*.5f-.5f,pitch.y*.5f-.6f},own.range(-.4f,.4f)),own.range(6.f,8.5f),other,p.detail);
            Rng others{own.next()}; // The camp is laid out and drawn with the same numbers.
            for (int j=others.index(3);j--;) {
                const unsigned v=others.next();
                person(c.at(seat+V2{others.range(-2.6f,2.6f),others.range(-.7f,1.1f)},others.range(0,Tau)),v);
            }
        }
        // A hedge or the crowd's fence closes the field, and bins stand at the corner of the ways.
        const auto edge=[&](V2 a,V2 b) {
            if (infield) fence(c,a,b,1.5f,{0xd9d9d2,.5f,.1f,.10f});
            else hedge(c,a,b,k.leaf,1.2f);
        };
        edge({-c.h.x+.6f,c.h.y-.4f},{c.h.x-.6f,c.h.y-.4f});
        edge({c.h.x-.4f,-c.h.y+.6f},{c.h.x-.4f,c.h.y-1.2f});
        collectionBin(c.at({-c.h.x+.5f,-c.h.y+.5f},Pi*1.25f),k.paint,p.detail ? 2 : 0);
    }
    // Bulbs along and across the ways.
    for (int i=0;i<4;++i) {
        const Plot arm{p.g.local({},float(i)*Pi*.5f),p.city,i%2 ? V2{p.h.y,p.h.x} : p.h,p.detail,p.lamps};
        const int spans=std::max(2,int((arm.h.x-Lane*.5f)/9)+1);
        const auto along=[&](int j) {return Lane*.5f+.8f+(arm.h.x-Lane*.5f-1.6f)*float(j)/float(spans-1);};
        for (int j=0;j<spans;++j) {
            const V2 a{along(j),(j%2 ? 1.f : -1.f)*(Lane*.5f+.2f)};
            post(arm.at(a),4.6f,frameMetal,p.detail,.06f);
            if (p.draws() && j%2==0) arm.glow({a.x,0},5.5f,0xffd08a,.7f,4.2f);
            if (j) lights(arm.g,arm.on({along(j-1),-a.y},4.5f),arm.on(a,4.5f),.5f,7,false,0xffd08a,p.detail);
        }
    }
    if (std::min(p.h.x,p.h.y)>=15) floodlight(p.at({Lane*.5f+.5f,-Lane*.5f-.5f},rng.range(0,Tau)),11,p.detail);
}

// A kart track with a pit hut. The way round is one smooth loop through these corners.
void karts(const Plot& whole,const Look& k,Rng rng) {
    const Plot p=whole.h.y>whole.h.x ? whole.turned() : whole;
    constexpr V2 corners[]{{-.86f,-.80f},{.30f,-.80f},{.44f,-.18f},{.62f,-.80f},{.90f,-.70f},{.88f,.52f},{.56f,.78f},{.34f,.18f},{.02f,.16f},
                           {-.08f,.78f},{-.42f,.80f},{-.52f,.10f},{-.70f,.16f},{-.74f,.78f},{-.92f,.60f}};
    std::vector<V2> line_(std::begin(corners),std::end(corners));
    for (V2& q:line_) q={q.x*(p.h.x-4.5f),q.y*(p.h.y-4.5f)};
    for (int pass=0;pass<(p.detail>=2 ? 1 : 3);++pass) { // Cut every corner in turn.
        std::vector<V2> next;
        for (std::size_t i=0;i<line_.size();++i) {
            const V2 a=line_[i],b=line_[(i+1)%line_.size()];
            next.push_back(lerp(a,b,.25f));
            next.push_back(lerp(a,b,.75f));
        }
        line_.swap(next);
    }
    ground(p,k,{0x4f6340,.86f,0,.04f,Surface::Rock},false);
    const std::size_t n=line_.size();
    constexpr float half=3.6f;
    const Mat asphalt{0x868b92,.5f,0,.03f,Surface::Asphalt},pale=lit(0xe8eef0,.5f),red{0xc23428,.6f,0,.14f,Surface::Marking};
    std::vector<V2> side(n);
    for (std::size_t i=0;i<n;++i) side[i]=right(unit(line_[(i+1)%n]-line_[(i+n-1)%n]));
    Geo g=p.g;
    const auto ribbon=[&](float from,float to,Mat m,float lift,int every) {
        for (std::size_t i=0;i<n;++i) {
            if (every && int(i)%every) continue;
            const std::size_t j=(i+1)%n;
            g.quad(p.on(line_[i]+side[i]*from,lift),p.on(line_[j]+side[j]*from,lift),p.on(line_[j]+side[j]*to,lift),p.on(line_[i]+side[i]*to,lift),m);
        }
    };
    if (p.draws()) {
        ribbon(-half,half,asphalt,p.detail>=2 ? .05f : .018f,0);
        if (p.detail<2) for (float s:{-1.f,1.f}) {
            const float a=s*(half-.05f),b=s*(half+.55f);
            ribbon(std::min(a,b),std::max(a,b),pale,.024f,0);
            if (!p.detail) ribbon(std::min(a,b),std::max(a,b),red,.028f,2);
        }
    }
    // Tires stand on the outside of the bends.
    constexpr RGB paints[]{0xe9e6dd,0xc23428,0x20262a};
    for (std::size_t i=0;i<n && p.detail<2;++i) {
        const float bend=cross(unit(line_[(i+1)%n]-line_[i]),unit(line_[i]-line_[(i+n-1)%n]));
        if (std::abs(bend)<.12f) continue;
        const V2 at=line_[i]+side[i]*(bend>0 ? 1.f : -1.f)*(half+1.3f);
        if (std::abs(at.x)>p.h.x-1 || std::abs(at.y)>p.h.y-1) continue;
        if (std::any_of(line_.begin(),line_.end(),[&](V2 q) {return len2(q-at)<(half+.9f)*(half+.9f);})) continue;
        Geo pile=p.at(at);
        if (pile.fixture({.8f,.8f},.72f,{},Fixture::Reel)) continue;
        pile.tube({},{0,0,.72f},.40f,{paints[i%3],.85f,0,.04f},p.detail ? 5 : 9,false);
        pile.cone({0,0,.72f},{0,0,.721f},.40f,.18f,rubber(0x24282d),p.detail ? 5 : 9,false);
    }
    constexpr RGB karts_[]{0xe2382c,0x2a7bd0,0xf2b52a,0x39a35c,0xd9d9d2};
    for (int i=0;i<9;++i) { // Four on the grid by the hut, the others left along the lap.
        const std::size_t at=i<4 ? (n/12+std::size_t(i)*(p.detail>=2 ? 0 : 1))%n : rng.index(int(n));
        const V2 way=unit(line_[(at+1)%n]-line_[at]);
        Geo kart=p.at(line_[at]+side[at]*(i%2 ? 1.1f : -1.1f),heading(way));
        if (kart.fixture({1.7f,1.2f},.6f,{},Fixture::Bench) || p.detail) continue;
        const Mat body{karts_[std::size_t(i)%5],.35f,.1f,.08f};
        kart.box({.55f,0,.24f},{.6f,.62f,.18f},body);
        for (float s:{-1.f,1.f}) {
            kart.box({-.05f,s*.5f,.22f},{.7f,.2f,.16f},body);
            for (float x:{-.55f,.58f}) kart.tube({x,s*.42f,.15f},{x,s*.62f,.15f},.15f,rubber(),7);
        }
        kart.box({-.3f,0,.42f},{.12f,.4f,.44f},dark);
        kart.box({-.1f,0,.2f},{.5f,.4f,.1f},dark);
    }
    bar(p.at({-p.h.x*.16f,-p.h.y*.12f},-Pi*.5f),k,"KARTS",10,p.detail);
    scoreboard(p.at({p.h.x*.14f,-p.h.y*.30f},-Pi*.5f),k.glow,Rng{rng.next()},p.detail);
    stand(p.at({.12f*p.h.x,p.h.y-2.4f},-Pi*.5f),std::min(14.f,p.h.x*.4f),0xc24a38,k.glow,p.detail);
    for (float x:{-.62f,.12f,.74f}) {
        floodlight(p.at({x*p.h.x,p.h.y-.7f},-Pi*.5f),11,p.detail);
        p.glow({x*p.h.x,.2f*p.h.y},13,0xe6f1ff,.6f,10);
    }
    for (float s:{-1.f,1.f}) {
        for (float e:{-1.f,1.f}) fence(p,{e*3.8f,s*(p.h.y-.2f)},{e*(p.h.x-.3f),s*(p.h.y-.2f)},2.2f,lit(k.glow,1.2f)); // Open where the lane comes in.
        fence(p,{s*(p.h.x-.2f),-p.h.y+.3f},{s*(p.h.x-.2f),p.h.y-.3f},2.2f,lit(k.glow,1.2f));
    }
}

// A strip of lawn beside the road, closed by a hedge, with a billboard in it. The street is at +X.
void hoarding(const Plot& p,const Look& k,Rng rng) {
    ground(p,k,{0x4c6139,.88f,0,.02f,Surface::Rock},false);
    billboard(p.at({p.h.x-3.f,0}),Rng{rng.next()},p.detail);
    for (float s:{-1.f,1.f}) {
        const float tall=rng.range(5.8f,8.4f);
        const Rng leaves{rng.next()};
        if (p.h.y>9) tree(p.at({-p.h.x*.2f,s*(p.h.y-3)}),tall,k.leaf,rng.index(3)==0,leaves,p.detail);
        hedge(p,{-p.h.x+.6f,s*(p.h.y-.4f)},{p.h.x-1,s*(p.h.y-.4f)},k.leaf);
        for (int i=0;i<4 && p.near();++i) clump(p.g,p.on({rng.range(-.7f,.6f)*p.h.x,s*rng.range(.1f,.8f)*p.h.y}),rng.range(.4f,.9f),Picture::Shrub,rng,0);
    }
    hedge(p,{-p.h.x+.4f,-p.h.y+.8f},{-p.h.x+.4f,p.h.y-.8f},k.leaf,1.3f);
    p.glow({p.h.x-1.4f,0},5.5f,0xffe6c8,.8f,4);
}

// Rows of charging points under one flat roof, with a shop behind them. The street is at +X.
void chargingStation(const Plot& p,const Look& k,Rng rng) {
    ground(p,k,{0x989690,.44f,0,0,Surface::Asphalt},false);
    const V2 roof{std::min(8.5f,p.h.x-7),std::min(17.f,p.h.y-4)},mid{p.h.x-roof.x-3.5f,0};
    constexpr RGB coats[]{0xede7dc,0x344456,0xbbc6ce,0x983b35,0x38695f,0xb9a991,0x376291,0x565257};
    const RGB band=0x35e0c0;
    const int rows=std::max(2,int(roof.y*2/7.5f));
    for (int i=0;i<rows;++i) {
        const float y=mid.y+roof.y*2*((float(i)+.5f)/float(rows)-.5f);
        kerbs(p,{mid.x,y},{roof.x-1.2f,.55f},stone,.12f);
        if (p.near()) p.lay({mid.x,y},{2*roof.x-2.5f,1.f},basalt,.10f);
        if (i%2==0) for (float s:{-1.f,1.f}) {
            Geo column=p.at({mid.x+s*(roof.x-2.4f),y});
            if (!column.fixture({.5f,.5f},5.2f) && p.detail<2) column.box({0,0,2.6f},{.42f,.42f,5.2f},{0xdfe4e4,.4f,.2f,.04f});
        }
        for (float x:{-.45f,.1f,.6f}) {
            chargePoint(p.tilted({mid.x+x*roof.x,y},Pi*.5f),p.city,p.detail ? 2 : 0,0,false);
            if (rng.index(100)>=58) continue;
            TrafficCar car;
            car.style=rng.index(4) ? 0 : 3;
            car.color=coats[rng.index(8)];
            if (p.detail<2) parkedCar(p.tilted({mid.x+x*roof.x+rng.range(-.4f,.4f),y+(i+1<rows ? 1.9f : -1.9f)},rng.index(2) ? 0 : Pi),p.city,car,p.detail);
        }
    }
    Geo top=p.at(mid);
    top.roof({0,0,5.5f},{2*roof.x,2*roof.y,.7f});
    if (p.draws()) {
        top.box({0,0,5.55f},{2*roof.x,2*roof.y,.7f},{0xe6e8e4,.42f,.1f,.05f});
        for (int i=0;i<4;++i) {
            const V2 h=i%2 ? V2{roof.y,roof.x} : roof;
            facePanel(top.local({},float(i)*Pi*.5f),{h.x+.02f,0,5.5f},2*h.y,.34f,lit(band,2.8f));
        }
        if (p.detail<2) for (int x=0;x<3;++x) for (int y=0;y<rows;++y) {
            const V2 at{roof.x*(float(x)-1)*.62f,2*roof.y*((float(y)+.5f)/float(rows)-.5f)};
            top.quad({at.x+1.1f,at.y-1.6f,5.19f},{at.x-1.1f,at.y-1.6f,5.19f},{at.x-1.1f,at.y+1.6f,5.19f},{at.x+1.1f,at.y+1.6f,5.19f},lit(0xf0f8ff,3.6f));
        }
        for (float y:{-.55f,0.f,.55f}) p.glow({mid.x,y*roof.y},roof.x*1.15f,0xe8f4ff,.95f,5);
    }
    bar(p.at({-p.h.x+3.2f,-.35f*p.h.y}),k,"DOCK COFFEE",9,p.detail);
    for (float y:{.05f,.30f,.55f}) stall(p.at({-p.h.x+2.6f,y*p.h.y}),0x168a86,0xffd9a0,Rng{rng.next()},p.detail);
    roadSign(p.at({p.h.x-1.2f,p.h.y-6}),"VOLT 24","FAST CHARGE",band,11,p.detail);
    hedge(p,{-p.h.x+1,p.h.y-.5f},{p.h.x-3,p.h.y-.5f},k.leaf);
    hedge(p,{-p.h.x+1,-p.h.y+.5f},{p.h.x-3,-p.h.y+.5f},k.leaf);
}

// Two floors of rooms around a yard with parking, every door on an open gallery. The street is at +X.
void motel(const Plot& p,const Look& k,Rng rng) {
    constexpr float deep=7,floor_=3.1f,walk=1.7f,bay=4.4f;
    ground(p,k,{0x989690,.46f,0,0,Surface::Asphalt},false);
    const RGB wallColor=rng.index(2) ? 0xc98a6a : 0x7fa6a3,neon=rng.index(2) ? 0xff3d7a : 0x38e0ff;
    const Mat wall{wallColor,.8f,0,.05f,Surface::Concrete},slab{0xd9d2c2,.7f,0,.05f,Surface::Concrete};
    constexpr RGB coats[]{0xede7dc,0x344456,0xbbc6ce,0x983b35,0x38695f,0xb9a991,0x376291,0x565257};
    const auto wing=[&](V2 back,float yaw,float length) { // Its doors look towards the wing's own +X.
        Geo g=p.at(back,yaw);
        const int rooms=std::max(1,int(length/bay));
        const float pitch=length/float(rooms);
        const bool solid=g.fixture({deep,length},2*floor_+.5f);
        for (int i=0;i<=rooms;i+=2) {
            Geo pole=g.local({.5f*deep+walk-.1f,-.5f*length+pitch*float(i)*(i==rooms ? .995f : 1),0});
            if (!pole.fixture({.2f,.2f},2*floor_) && p.detail<2) pole.box({0,0,floor_},{.16f,.16f,2*floor_},frameMetal);
        }
        g.roof({.5f*deep+.5f*walk,0,2*floor_+.1f},{walk,length,.3f});
        if (solid) return;
        block(g,{},{deep,length,2*floor_+.4f},wall);
        g.box({.4f,0,2*floor_+.3f},{deep+2*walk,length+.8f,.26f},slab);
        facePanel(g,{.5f*deep+walk+.41f,0,2*floor_+.3f},length+.7f,.10f,lit(neon,3.4f));
        if (p.detail>=2) {
            for (int f=0;f<2;++f) facePanel(g,{.5f*deep+.03f,0,floor_*float(f)+1.5f},length-1,1.2f,lit(0xffcf96,.45f));
            return;
        }
        g.box({.5f*deep+.5f*walk,0,floor_-.08f},{walk,length,.16f},slab);
        for (int i=0;i<4;++i) if (!p.detail || i==3) g.box({.5f*deep+walk-.05f,0,floor_+.28f*float(i+1)},{.05f,length,.05f},brushed);
        for (int f=0;f<2;++f) for (int i=0;i<rooms;++i) {
            const unsigned v=rng.next();
            const float y=-.5f*length+pitch*(float(i)+.5f),z=floor_*float(f);
            facePanel(g,{.5f*deep+.02f,y+1.2f,z+1.08f},.95f,2.1f,{v%3 ? 0x8a2f2au : 0x2f5b62u,.55f,0,.06f});
            if (p.detail) {
                facePanel(g,{.5f*deep+.02f,y-.7f,z+1.5f},1.9f,1.3f,lit(v%4 ? 0xffcf96 : 0x37464f,v%4 ? .8f : .1f));
                continue;
            }
            g.interior({.5f*deep+.02f,y-.7f,z+1.5f},{0,-1,0},HotelRoom[v%4],1.9f,1.3f,v%4 ? 2.4f : .5f);
            g.box({.5f*deep+.06f,y-.7f,z+.8f},{.12f,2.1f,.1f},slab);
            g.box({.5f*deep+.08f,y+.45f,z+2.1f},{.12f,.16f,.26f},lit(0xffe0a8,4));
            g.box({.5f*deep+.35f,y-.7f,z+.45f-(f ? 0 : .02f)},{.6f,1.f,.5f},v%5 ? brushed : steel(0x9aa6ac));
        }
        for (float y=-.5f*length+3;y<.5f*length;y+=6) p.lamp((g.frame.point({.5f*deep+1.4f,y,0})-p.g.frame.origin).xy(),2.6f,8,1.4f);
        if (p.near()) { // Stairs at the end of the gallery.
            for (int i=0;i<9;++i) g.box({.5f*deep+walk+.6f,.5f*length-1.1f-.34f*float(i),floor_-.17f-.34f*float(i)},{1.1f,.36f,.10f},slab);
        }
    };
    const float back=-p.h.x+.5f*deep+.6f;
    wing({back,0},0,2*p.h.y-2);
    wing({.12f*p.h.x,-p.h.y+.5f*deep+.6f},Pi*.5f,2*p.h.x-2*deep-6);
    // Guests park at their doors, and in a row along the street.
    const auto row=[&](V2 from,V2 step,float yaw,int count,int busy) {
        for (int i=0;i<count;++i) {
            const V2 at=from+step*float(i);
            if (p.near()) p.lay(at+step*.5f,std::abs(step.x)>1 ? V2{.10f,4.9f} : V2{4.9f,.10f},paint,.013f);
            TrafficCar car;
            const int pick=rng.index(100),style=rng.index(10);
            car.color=coats[rng.index(8)];
            car.style=style<5 ? 0 : style<8 ? 3 : 1;
            if (pick<busy && p.detail<2) parkedCar(p.tilted(at,yaw+(pick%3 ? 0 : Pi)),p.city,car,p.detail);
        }
    };
    row({back+.5f*deep+walk+3.6f,-p.h.y+deep+9},{0,3},Pi,std::max(1,int((2*p.h.y-deep-13)/3)),64);
    row({p.h.x-3.4f,p.h.y-3},{0,-3},0,std::max(1,int((2*p.h.y-deep-22)/3)),46);
    // The pool, lit from below.
    const V2 pool{.18f*p.h.x,.30f*p.h.y},reach{std::min(5.f,p.h.x*.2f),std::min(8.f,p.h.y*.3f)};
    p.at(pool).fixture({2*reach.x+1,2*reach.y+1},.5f);
    if (p.draws()) {
        kerbs(p,pool,reach+V2{.4f,.4f},stone,.5f);
        p.lay(pool,(reach+V2{.4f,.4f})*2,stone,p.detail>=2 ? .06f : .49f);
        p.lay(pool,reach*2,lit(0x2fb8d8,1.3f),p.detail>=2 ? .09f : .51f);
        p.glow(pool,reach.y*1.3f,0x59d6ff,.7f,2);
    }
    for (int i=0;i<4;++i) tableSet(p.at(pool+V2{(i%2 ? 1.f : -1.f)*(reach.x+2.f),(i<2 ? .5f : -.5f)*reach.y}),{0xe8e2d2,.5f},i%2 ? neon : 0xefe6d4,k.glow,p.detail);
    roadSign(p.at({p.h.x-1.f,-p.h.y+deep+5}),rng.index(2) ? "PIT STOP MOTEL" : "LAST LAP MOTEL","ROOMS",neon,12,p.detail);
}

// The edge of the airfield: a fence with lamps along the road at +X, and what an airfield needs on the grass behind it.
void airside(const Plot& p,Rng rng) {
    constexpr RGB orange=0xe8622c;
    const float x=p.h.x-.7f;
    fence(p,{x,-p.h.y+.3f},{x,p.h.y-.3f},3,brushed);
    const int posts=std::max(1,int(p.h.y*2/24));
    for (int i=0;i<posts;++i) globe(p,{x-.5f,-p.h.y+2*p.h.y*(float(i)+.5f)/float(posts)},0xffc98a,6);
    const int first=rng.index(5);
    const int places=std::max(1,int(p.h.y*2/34));
    for (int i=0;i<places;++i) {
        const float y=-p.h.y+2*p.h.y*(float(i)+.5f)/float(places);
        const V2 at{-p.h.x*.35f,y};
        switch ((first+i)%5) {
        case 0: { // A radar on its tower, its bar across the wind.
            Geo g=p.at(at);
            if (g.fixture({4.2f,4.2f},13)) break;
            for (int leg=0;leg<4 && p.detail<2;++leg) {
                const V2 foot=dir(Pi*(.25f+.5f*float(leg)))*2.7f,next=dir(Pi*(.75f+.5f*float(leg)))*2.7f;
                g.beam({foot,0},{foot*.62f,11},.22f,.22f,frameMetal);
                for (int level=0;level<3 && !p.detail;++level) {
                    const float a=3.6f*float(level),b=a+3.6f;
                    g.beam({lerp(foot,foot*.62f,a/11),a},{lerp(next,next*.62f,b/11),b},.10f,.10f,frameMetal);
                }
            }
            if (p.detail>=2) block(g,{},{2.6f,2.6f,11},frameMetal);
            g.box({0,0,11.2f},{4.4f,4.4f,.4f},frameMetal);
            g.box({0,0,12},{1.2f,1.2f,1.2f},{0xe9e6dd,.5f});
            Geo bar=g.local({0,0,13.3f},rng.range(0,Tau));
            for (int k=-3;k<=3;++k) bar.quad({.16f*float(k*k)*.4f,float(k)-.5f,-.8f},{.16f*float(k*k)*.4f,float(k)+.5f,-.8f},{.16f*float(k*k)*.4f+.3f,float(k)+.5f,.8f},{.16f*float(k*k)*.4f+.3f,float(k)-.5f,.8f},{k%2 ? 0xe9e6ddu : orange,.5f,.1f,.05f});
            bar.box({-.5f,0,0},{.5f,5.6f,.3f},frameMetal);
            g.box({0,0,14.5f},{.3f,.3f,.3f},lit(0xff3020,5));
            break;
        }
        case 1: { // Aerials that show a pilot the middle of the runway.
            for (int k=0;k<9;++k) {
                Geo g=p.at(at+V2{0,2.5f*float(k-4)});
                if (g.fixture({.5f,1.9f},3.2f) || p.detail>=2) continue;
                const Mat m{k%2 ? 0xf1eee6u : orange,.55f,.1f,.05f};
                g.beam({},{0,0,3},.12f,.12f,m);
                for (float z:{1.7f,2.3f,2.9f}) g.beam({0,-.9f,z},{0,.9f,z},.08f,.08f,m);
                if (!p.detail) g.box({0,0,3.1f},{.16f,.16f,.2f},lit(0xff3020,4));
            }
            break;
        }
        case 2: { // Wind sock inside its ring of white stones.
            Geo g=p.at(at);
            if (p.near()) for (int k=0;k<20;++k) p.lay(at+dir(Tau*float(k)/20)*5.6f,{.9f,.9f},paint,.03f);
            if (g.fixture({.3f,.3f},7) || p.detail>=2) break;
            g.cone({},{0,0,7},.11f,.06f,brushed,p.detail ? 3 : 7,false);
            for (int k=0;k<5;++k) g.cone({.2f+.72f*float(k),0,6.7f-.05f*float(k*k)},{.92f+.72f*float(k),0,6.7f-.05f*float((k+1)*(k+1))},.46f-.055f*float(k),.405f-.055f*float(k),{k%2 ? 0xf1eee6u : orange,.8f,0,.16f},p.detail ? 4 : 9,false);
            break;
        }
        case 3: { // Approach lights on low posts lead in to the runway.
            for (int row=0;row<3;++row) for (int k=0;k<5;++k) {
                Geo g=p.at(at+V2{4.2f*float(row-1),2.6f*float(k-2)});
                if (g.fixture({.2f,.2f},1.1f) || p.detail>=2) continue;
                if (!p.detail) g.beam({},{0,0,.9f},.09f,.09f,{orange,.55f});
                g.box({0,0,1},{.26f,.36f,.26f},lit(k==2 ? 0xffffffu : 0xffe3b0u,5));
            }
            for (float s:{-1.f,1.f}) p.glow(at+V2{0,4*s},5.5f,0xffedcf,.6f,1.4f);
            break;
        }
        default: { // The hut of the instruments, checkered so that no pilot misses it.
            Geo g=p.at(at);
            if (g.fixture({4.2f,6.2f},3.2f)) break;
            block(g,{},{4,6,3},{0xeee9dd,.6f,0,.05f});
            g.box({0,0,3.1f},{4.4f,6.4f,.2f},dark);
            for (int face=0;face<4 && p.detail<2;++face) {
                Geo wall=g.local({},Pi*.5f*float(face));
                const float half=face%2 ? 3.f : 2.f,w=face%2 ? 1.f : 1.5f;
                const int cells=face%2 ? 4 : 4;
                for (int a=0;a<cells;++a) for (int b=0;b<2;++b) if ((a+b)%2) facePanel(wall,{half+.02f,w*(float(a)-1.5f),.75f+1.5f*float(b)},w,1.5f,{orange,.55f,0,.06f});
            }
            g.box({0,0,3.5f},{.3f,.3f,.6f},lit(0xff3020,4));
        }
        }
    }
}

// Four red doors under a hose tower, with two engines on the apron. The street is at +X.
void firehouse(const Plot& p,const Look& k,Rng rng) {
    constexpr float deep=16,high=7.4f;
    constexpr RGB red=0xb3241c;
    ground(p,k,{0x8a8d8c,.6f,0,0,Surface::Concrete},false);
    const Mat wall{0xd9d2c4,.75f,0,.05f,Surface::Concrete};
    const float width=2*p.h.y-3;
    Geo g=p.at({-p.h.x+.5f*deep+.6f,0});
    Geo hose=g.local({0,.5f*width-3,0});
    const bool solid=g.fixture({deep,width},high);
    hose.fixture({5,5},16);
    if (!solid) {
        block(g,{},{deep,width,high},wall);
        g.box({0,0,high+.12f},{deep+.8f,width+.8f,.26f},dark);
        block(hose,{0,0,high},{5,5,16-high},{red,.6f,0,.06f,Surface::Concrete});
        hose.box({0,0,16.1f},{5.5f,5.5f,.3f},dark);
        hose.box({0,0,16.6f},{.3f,.3f,.7f},lit(0xff3020,5));
        const int doors=std::max(2,int((width-7)/5.6f));
        for (int i=0;i<doors;++i) {
            const float y=-.5f*width+3.4f+5.6f*float(i);
            facePanel(g,{.5f*deep+.03f,y,2.4f},4.5f,4.6f,{red,.45f,.1f,.07f});
            if (p.detail>=2) continue;
            for (int row=0;row<3;++row) facePanel(g,{.5f*deep+.05f,y,1.6f+1.2f*float(row)},3.9f,row==1 ? .7f : .08f,row==1 ? lit(0xffe2b4,1.8f) : Mat{0x6f1712,.5f});
            p.lay({-p.h.x+deep+.6f+2.4f,y},{4.4f,4.2f},{red,.7f,0,.05f,Surface::Concrete},.012f);
            p.glow({-p.h.x+deep+3,y},4,0xffe0b8,.7f,4.4f);
        }
        g.text({.5f*deep+.06f,-.5f*(.5f*width-doors),high-1.25f},{0,-1,0},Up,"SKYPORT FIRE",1.35f,lit(0xff5a40,3.2f),.62f);
        if (p.detail<2) facePanel(g,{.5f*deep+.04f,0,high-.18f},width,.10f,lit(0xff5a40,3));
    }
    for (int i=0;i<2;++i) { // Nose to the street, ready to go.
        Geo at=p.tilted({p.h.x-10.5f,-.5f*width+3.4f+5.6f*float(i*2)},rng.range(-.02f,.02f));
        if (at.fixture({10.4f,2.6f},3.5f,{2.1f,0,0}) || !p.draws()) continue;
        if (p.detail>=2) {block(at,{2.1f,0,.3f},{10.2f,2.5f,3},{red,.4f}); continue;}
        truckCab(at,red,rng.next(),false,p.detail);
        at.box({1.05f,0,1.95f},{7.9f,2.44f,2.3f},{red,.35f,.1f,.06f});
        at.box({1.05f,0,.72f},{7.9f,2.2f,.3f},dark);
        for (float s:{-1.f,1.f}) {
            Geo side=at.local({1.05f,0,0},s*Pi*.5f);
            facePanel(side,{1.235f,0,1.32f},7.8f,.34f,lit(0xf5f2e8,.5f));
            for (int d=0;d<4;++d) facePanel(side,{1.235f,1.85f*(float(d)-1.5f),2.35f},1.6f,1.2f,brushed);
            if (!p.detail) for (float x:{-1.9f,3.7f}) at.tube({x,s*.92f,.52f},{x,s*1.24f,.52f},.52f,rubber(),12);
        }
        for (float y:{-.42f,.42f}) at.beam({-3.4f,y,3.36f},{4.6f,y,3.36f},.09f,.12f,brushed);
        for (int rung=0;rung<14 && !p.detail;++rung) at.beam({-3.1f+.57f*float(rung),-.42f,3.36f},{-3.1f+.57f*float(rung),.42f,3.36f},.06f,.06f,brushed);
        for (float y:{-.7f,.7f}) at.box({5.6f,y,3.12f},{.4f,.5f,.2f},lit(0x2f6bff,4));
    }
    for (float s:{-1.f,1.f}) flag(p.at({p.h.x-2,s*(p.h.y-2)}),8,s>0 ? red : 0x2a6fb0,p.detail);
}

// Taxis wait in lines for the next plane. The street is at +X.
void taxiRank(const Plot& p,const Look& k,Rng rng) {
    ground(p,k,{0x666b6e,.5f,0,0,Surface::Asphalt},false);
    const int lanes=std::max(2,int((2*p.h.x-9)/3.4f)),places=std::max(2,int((2*p.h.y-6)/5.4f));
    for (int lane=0;lane<lanes;++lane) {
        const float x=-p.h.x+7+3.4f*float(lane);
        if (p.near()) for (float s:{-.5f,.5f}) p.lay({x+3.4f*s,0},{.12f,2*p.h.y-6},yellow,.013f);
        const int waiting=places-rng.index(std::max(1,places*(lane+1)/lanes));
        for (int i=0;i<waiting && p.detail<2;++i) {
            TrafficCar car;
            car.style=2;
            car.color=rng.index(4) ? 0xf0b429 : 0xe8e6df;
            parkedCar(p.tilted({x,p.h.y-5-5.4f*float(i)+rng.range(-.3f,.3f)},Pi*.5f),p.city,car,p.detail,false,i%4);
        }
    }
    Geo roof=p.at({-p.h.x+2.6f,0});
    for (float s:{-1.f,0.f,1.f}) {
        Geo leg=roof.local({-1,s*(p.h.y-4),0});
        if (!leg.fixture({.24f,.24f},3) && p.detail<2) leg.box({0,0,1.5f},{.18f,.18f,3},frameMetal);
    }
    roof.roof({0,0,3.1f},{3.4f,2*p.h.y-6,.3f});
    if (p.draws()) {
        roof.box({0,0,3.1f},{3.4f,2*p.h.y-6,.2f},{0xe9e6dd,.5f});
        facePanel(roof,{1.72f,0,3.1f},2*p.h.y-6.1f,.16f,lit(0xffb52e,3));
        if (p.detail<2) facePanel(roof,{-1.2f,0,1.5f},2*p.h.y-8,2.2f,glass(0x24343c));
    }
    for (float s:{-.6f,.6f}) p.glow({-p.h.x+4,s*p.h.y},6,0xffe6bd,.7f,3);
    roadSign(p.at({p.h.x-1,-p.h.y+4}),"TAXI","CITY 20 MIN",0xffb52e,9,p.detail);
}

enum class Kind : std::uint8_t {
    Garden,Sports,Market,Basins,Terrace,Containers,Scrap,Playground,Allotments,
    Workshops,Skate,Buses,Sorting,Shade,Path, // Only under a viaduct.
    Camp,Karts,Chargers,Motel,Hoarding,Front,Airside,Firehouse,Taxis // Only on the northern islands.
};
Kind kindOf(Zone zone,int roll) { // Roll runs from 0 to 99.
    const auto pick=[roll](std::initializer_list<std::pair<Kind,int>> shares) {
        int sum=0;
        for (const auto& [kind,share]:shares) if (roll<(sum+=share)) return kind;
        return shares.begin()->first;
    };
    switch (zone) {
    case Zone::Lantern: return pick({{Kind::Market,55},{Kind::Garden,15},{Kind::Sports,20},{Kind::Terrace,10}});
    case Zone::WestQuay: return pick({{Kind::Terrace,40},{Kind::Garden,25},{Kind::Sports,15},{Kind::Basins,20}});
    case Zone::Breakwater: return pick({{Kind::Containers,55},{Kind::Scrap,35},{Kind::Sports,10}});
    case Zone::Kiln: return pick({{Kind::Containers,45},{Kind::Scrap,35},{Kind::Sports,20}});
    case Zone::Helix: return pick({{Kind::Basins,45},{Kind::Garden,25},{Kind::Sports,20},{Kind::Terrace,10}});
    case Zone::Northline: return pick({{Kind::Playground,30},{Kind::Allotments,30},{Kind::Sports,20},{Kind::Garden,20}});
    case Zone::Highbank: return pick({{Kind::Garden,45},{Kind::Sports,30},{Kind::Allotments,25}});
    default: return pick({{Kind::Garden,45},{Kind::Sports,20},{Kind::Basins,20},{Kind::Terrace,15}});
    }
}

// Everything but the paving, the lights and the glass takes the light of the lamps around it.
void bake(Mesh& mesh,std::size_t first,const City& city,const std::vector<Lamp>& lamps) {
    for (std::size_t i=first;i<mesh.vertices.size();++i) {
        Vertex& v=mesh.vertices[i];
        float gain=1;
        switch (v.mat.surface) {
        case Surface::Plain: gain=1/3.6f; break; // The city material multiplies its glow.
        case Surface::Concrete: case Surface::Wall: case Surface::Metal: case Surface::Paint: case Surface::Rubber: case Surface::Foliage: case Surface::Rock: break;
        default: continue;
        }
        const V3 n=unit(v.n,Up);
        if (v.mat.glow>.5f || (n.z>.95f && v.p.z<city.landHeight(v.p.xy())+.2f)) continue;
        float sum=.16f; // What the glow of the city gives everywhere.
        for (const Lamp& lamp:lamps) {
            const V3 d=lamp.p-v.p;
            const float s=dot(d,d)/(lamp.radius*lamp.radius);
            if (s<1) sum+=lamp.power*(1-s)*(1-s)*(.4f+.6f*std::max(0.f,dot(n,unit(d,Up))));
        }
        v.mat.glow+=std::min(sum,2.f)*gain;
    }
}

} // namespace

void placeGeometry(Tile& out,const City& city,const Lot& lot,int detail) {
    std::vector<Lamp> lamps;
    const auto first=out.mesh.vertices.size();
    const Plot place{{out.mesh,pose(lot.base,lot.yaw)},city,lot.size*.5f,detail,lamps,lot.beneath ? lot.height : 1e9f};
    const auto key=[](float m) {return std::uint32_t(std::lround(m*4));};
    Rng rng{mixBits(lot.seed^key(lot.base.x)*73856093u^key(lot.base.y)*19349663u)};
    const Look look=lookOf(lot.zone);
    const int roll=rng.index(100);
    const Rng rest{rng.next()};
    for (float s:{-.5f,.5f}) place.lamp({place.h.x+6,s*place.h.y},7,20,.9f); // The street's own light on what faces it.
    if (lot.use==Lot::Use::Parking) carPark(place,lot.zone,look,rest);
    else switch (lot.beneath || lot.base.y>CityEdge ? static_cast<Kind>(lot.variant) : kindOf(lot.zone,roll)) {
    case Kind::Garden: garden(place,lot.zone,look,rest); break;
    case Kind::Sports: sports(place,lot.zone,look,rest); break;
    case Kind::Market: market(place,lot,look,rest); break;
    case Kind::Basins: basins(place,lot.zone,look,rest); break;
    case Kind::Terrace: terrace(place,lot.zone,look,rest); break;
    case Kind::Containers: containerYard(place,look,rest); break;
    case Kind::Scrap: scrapYard(place,lot.zone,look,rest); break;
    case Kind::Playground: playground(place,look,rest); break;
    case Kind::Allotments: allotments(place,look,rest); break;
    case Kind::Workshops: workshops(place,look,rest); break;
    case Kind::Skate: skatePark(place,look,rest); break;
    case Kind::Buses: busYard(place,look,rest); break;
    case Kind::Sorting: sortingYard(place,look,rest); break;
    case Kind::Shade: shadeGarden(place,look,rest); break;
    case Kind::Path: footpath(place,look); break;
    case Kind::Camp: camp(place,look,speedway::nearest(lot.base.xy()).offset<0,rest); break;
    case Kind::Karts: karts(place,look,rest); break;
    case Kind::Chargers: chargingStation(place,look,rest); break;
    case Kind::Motel: motel(place,look,rest); break;
    case Kind::Hoarding: hoarding(place,look,rest); break;
    case Kind::Airside: airside(place,rest); break;
    case Kind::Firehouse: firehouse(place,look,rest); break;
    case Kind::Taxis: taxiRank(place,look,rest); break;
    case Kind::Front: place.lay({},lot.size,paved(Cover::Flags,0x94938a,.62f),.008f); break;
    }
    bake(out.mesh,first,city,lamps);
}

void mural(Geo g,float width,float height,unsigned seed,int detail) {
    constexpr RGB sets[][5]{{0x1f3b57,0xe2703a,0xf2c14e,0xf4ead2,0x3f8f8a},{0x2b2d42,0xd94f5c,0xf6bd60,0x84a59d,0xf7ede2},
                            {0x14532d,0xf59e0b,0xf8f1dc,0x2a9d8f,0xb5432e},{0x3d2c5e,0xe76f91,0x6cc5d9,0xf9d56e,0xf3efe6}};
    const auto& set=sets[seed%4];
    const auto tone=[&](int i) {return Mat{set[i%5],.8f,0,.05f,Surface::Concrete};};
    const float w=width*.5f;
    if (detail>=2) return facePanel(g,{0,0,height*.5f},width,height,tone(int(seed>>4)));
    float depth=0;
    // A shape on the wall, seen from +X. Its corners run from the viewer's lower left the other way round.
    const auto fan=[&](V2 c,float r,float from,float to,int steps,Mat m) {
        for (int i=0;i<steps;++i) {
            const V2 a=c+dir(lerp(from,to,float(i)/float(steps)))*r,b=c+dir(lerp(from,to,float(i+1)/float(steps)))*r;
            g.tri({depth,c.x,c.y},{depth,a.x,a.y},{depth,b.x,b.y},m);
        }
    };
    const auto layer=[&] {depth+=.012f;};
    const int fine=detail ? 4 : 9;
    facePanel(g,{0,0,height*.5f},width,height,tone(0));
    layer();
    switch ((seed>>3)%3) {
    case 0: { // Quarter rounds on a grid, each turned its own way.
        const int ny=std::max(1,int(std::lround(width/1.5f))),nz=std::max(1,int(std::lround(height/1.5f)));
        const V2 cell{width/float(ny),height/float(nz)};
        const float r=std::min(cell.x,cell.y);
        for (int y=0;y<ny;++y) for (int z=0;z<nz;++z) {
            const unsigned n=mixBits(seed+unsigned(y*31+z*7));
            const V2 lo{-w+cell.x*float(y),cell.y*float(z)};
            if (n%4) facePanel(g,{depth,lo.x+cell.x*.5f,lo.y+cell.y*.5f},cell.x,cell.y,tone(int(n>>3)%5));
            const int turn=int(n>>8)%4;
            const V2 corner=lo+V2{turn==1 || turn==2 ? cell.x : 0.f,turn>1 ? cell.y : 0.f};
            depth+=.012f;
            fan(corner,r,float(turn)*Pi*.5f,float(turn+1)*Pi*.5f,std::max(2,fine/2),tone(int(n>>5)%5+1));
            depth-=.012f;
        }
        break;
    }
    case 1: { // A sun behind rows of hills.
        const float r=std::min(w*.7f,height*.36f),x=(seed&64 ? .25f : -.25f)*w;
        for (int i=0;i<3;++i) {
            fan({x,height*.56f},r*(1-.28f*float(i)),0,Tau,2*fine,tone(i+1));
            layer();
        }
        for (int row=0;row<3;++row) {
            const float base=height*(.46f-.15f*float(row)),rise=height*.16f;
            const int peaks=std::max(1,int(width/2.4f)+row%2);
            const float pitch=width/float(peaks);
            for (int i=0;i<peaks;++i) {
                const float a=-w+pitch*float(i);
                g.tri({depth,a,base},{depth,a+pitch,base},{depth,a+pitch*(row%2 ? .38f : .62f),base+rise},tone(row+2));
            }
            facePanel(g,{depth,0,base*.5f},width,base,tone(row+2));
            layer();
        }
        break;
    }
    default: { // Rainbows shoulder to shoulder.
        const int bows=std::max(1,int(std::lround(width/std::max(2.2f,height*.8f))));
        const float pitch=width/float(bows);
        for (int j=0;j<2;++j) for (int i=0;i<bows;++i) {
            const V2 foot{-w+pitch*(float(i)+.5f),height*.5f*float(1-j)};
            for (int ring=0;ring<4;++ring) {
                fan(foot,std::min(pitch*.5f,height*.48f)*(1-.23f*float(ring)),0,Pi,fine,tone(ring+1+i+j));
                depth+=.012f;
            }
            depth-=.048f;
        }
    }
    }
}

// Sites on this side of a street look down to it.
static constexpr float North=Pi*.5f,South=-Pi*.5f;
static constexpr LandUse place(Kind kind,V2 size,float height,int share=100) {return {Lot::Use::Court,std::uint8_t(kind),size,height,share};}
static constexpr LandUse cars(V2 size,int share=100) {return {Lot::Use::Parking,0,size,6,share};}
static constexpr LandUse house(V2 size,float height,int share) {return {Lot::Use::Infill,0,size,height,share};}
static constexpr LandUse lawn(V2 size,int variant,int share=100) {return {Lot::Use::Green,std::uint8_t(variant),size,14,share};}
static constexpr LandUse Planting[]{lawn({45,33},1,70),lawn({33,45},0,55),lawn({24,30},2,80),lawn({21,16},1),lawn({12,15},2)};
static constexpr float Setback=18.3f; // Street walls stand this far from the middle of the road.

// Trucks and customers need a lane to the street, everyone else a path.
static void connect(const OpenLand& land,const std::vector<Lot>& sites) {
    for (const Lot& site:sites) {
        const auto kind=static_cast<Kind>(site.variant);
        const bool walk=site.use==Lot::Use::Court && (kind==Kind::Sports || kind==Kind::Skate || kind==Kind::Shade || kind==Kind::Terrace || kind==Kind::Playground);
        if (std::min(site.size.x,site.size.y)<(walk ? 12.f : 7.f)) continue;
        Lot way{{{},{0,walk ? 2.6f : 6.4f},0,2.2f,Fixture::Solid,std::uint8_t(walk ? Kind::Path : Kind::Garden)}};
        way.use=walk ? Lot::Use::Court : Lot::Use::Alley;
        way.beneath=true;
        way.seed=mixBits(site.seed);
        land.connect(site,way);
    }
}

// Metres from the doors of a building to the sidewalk of the street they look at, or none.
static float forecourtDepth(const City& city,const Lot& wall) {
    const V2 front=dir(wall.yaw),foot=wall.base.xy()+front*(wall.size.x*.5f);
    const Hit street=city.sample({foot+front*9,Shelf});
    const float room=dot(street.p.xy()-foot,front)-street.halfWidth-1;
    return street.road<0 || room<1 || room>14 ? 0 : room;
}

// The yards of an island that lie in the grass, in an order that is the same on every Mac.
static std::vector<Lot> yardsOnTurf(const City& city,Zone zone) {
    std::vector<Lot> sites;
    for (const auto& [key,cell]:city.cells) for (const Lot& yard:cell.yards) {
        const V2 p=yard.base.xy();
        if (p.y<CityEdge || yard.zone!=zone || yard.beneath || yard.use==Lot::Use::Green || (yard.use==Lot::Use::Works && yard.variant==std::uint8_t(Works::Shed))) continue; // Halls have their lane.
        if (zone!=Zone::Speedway || speedway::grip(p)==speedway::TurfGrip) sites.push_back(yard);
    }
    for (const Lot& house:city.lots)
        if (house.base.y>CityEdge && house.zone==zone && house.use==Lot::Use::Infill && forecourtDepth(city,house)<=0) sites.push_back(house);
    std::sort(sites.begin(),sites.end(),[](const Lot& a,const Lot& b) {return a.base.x<b.base.x || (a.base.x==b.base.x && a.base.y<b.base.y);});
    return sites;
}

// Slabs from the sidewalk to the doors of a street wall, as in the city.
static void paveFronts(const OpenLand& land,Zone zone) {
    for (const Lot& wall:land.city.lots) {
        const float room=wall.base.y<CityEdge || wall.zone!=zone ? 0 : forecourtDepth(land.city,wall);
        if (room<=0) continue;
        const V2 middle=wall.base.xy()+dir(wall.yaw)*((wall.size.x+room)*.5f);
        Lot slabs{{{middle,land.city.landHeight(middle)},{room,wall.size.y+8},wall.yaw,.1f,Fixture::Solid,std::uint8_t(Kind::Front)}};
        slabs.use=Lot::Use::Court;
        slabs.zone=zone;
        slabs.beneath=true;
        land.city.cells.at(cellKey(cellCoord(middle.x),cellCoord(middle.y))).yards.push_back(slabs);
    }
}

// The race track on a race weekend.
static void speedwayLots(const OpenLand& land) {
    using speedway::WestRoad,speedway::NorthRoad,speedway::SouthRoad;
    for (const speedway::Site& field:speedway::Parking) land.keep({{field.center,Shelf},field.half*2.f});
    land.keep({{3590,3590,Shelf},{672,154}}); // The promenade of the main stand.
    // The first things behind the bridge, then camps along the northern shore with cars and a kart track between them.
    constexpr LandUse field=place(Kind::Camp,{72,76},8);
    const auto shore=[&](const LandUse& use,float x,float y=2760) {land.site(use,{x,y},North,1);};
    land.site(place(Kind::Hoarding,{18,30},10),{2518,2768},Pi,.5f);
    shore(place(Kind::Motel,{68,70},14),2568,2763);
    shore(place(Kind::Chargers,{44,46},12),2632,2775);
    for (int i=0;i<6;++i) shore(field,2699+82.f*float(i));
    for (int i=0;i<6;++i) shore(cars({64,62}),3186+68.f*float(i),2765);
    shore(place(Kind::Karts,{64,130},12),3625,2765);
    for (int i=0;i<3;++i) shore(field,3736+82.f*float(i));
    constexpr LandUse infield[]{place(Kind::Camp,{58,76},8,100),place(Kind::Camp,{50,58},8,100),place(Kind::Camp,{34,46},8,85),{Works::Trailers,{19,31.2f},4.2f,100},{Works::Trailers,{19,19.5f},4.2f,60}};
    for (const speedway::Site& ground:speedway::Campgrounds) land.fill({ground.center-ground.half,ground.center+ground.half,infield,South,5});
    // The fair inside the oval, where Plaza Row looks onto it.
    for (const auto& [use,at]:{std::pair{place(Kind::Market,{35,42},9),V2{3425,3226}},{place(Kind::Terrace,{20,30},8),V2{3418,3266}},{place(Kind::Playground,{30,36},6),V2{3423,3184}},
                               {place(Kind::Terrace,{20,30},8),V2{3410,3148}},{place(Kind::Sports,{40,58},8),V2{3462,3176}},{place(Kind::Market,{20,44},8),V2{3458,3232}},{place(Kind::Skate,{26,36},4),V2{3445,3278}}})
        for (float x=at.x;x<at.x+24 && !land.site(use,{x,at.y},Pi,1);x+=2) {}
    // Street walls along the approach and the western end of Grandstand Road.
    land.frontage({2506,NorthRoad},{2692,NorthRoad},Setback);
    land.frontage({WestRoad,3208},{WestRoad,3150},Setback);
    land.frontage({WestRoad,3664},{WestRoad,3246},Setback);
    land.frontage({WestRoad,3916},{WestRoad,3698},Setback);
    land.frontage({3006,SouthRoad},{2534,SouthRoad},Setback);
    land.frontage({2534,SouthRoad},{3140,SouthRoad},Setback);
    // Markets on both sides of the main stand. Opposite, the shuttle buses stop between more stalls, clear of the car park's gates.
    for (float x:{3043.f,3105.f,3167.f,3961.f,4022.f}) land.site(place(Kind::Market,{58,58},9),{x,3628},North,1);
    constexpr LandUse stops[]{place(Kind::Buses,{35,62},5),place(Kind::Market,{35,42},9),cars({35,56}),place(Kind::Terrace,{35,38},8),
                              place(Kind::Buses,{35,62},5),place(Kind::Hoarding,{30,18},10),cars({35,56}),place(Kind::Market,{35,42},9),place(Kind::Hoarding,{30,18},10)};
    float at=3154;
    for (int i=0;at<4030;++i) {
        const LandUse& use=stops[i%std::size(stops)];
        const float x=at+use.size.y*.5f;
        if (std::any_of(speedway::Gates.begin(),speedway::Gates.begin()+2,[&](V2 gate) {return std::abs(gate.x-x)<use.size.y*.5f+9;})) at+=3;
        else {
            land.site(use,{x,SouthRoad+Setback+use.size.x*.5f},South,.5f);
            at+=use.size.y+3;
        }
    }
    // Cars from the south-west park next to the big field, the second kart track lies between them and the camps.
    for (int i=0;i<4;++i) for (float y:{3772.f,3843.f}) land.site(cars({66,62}),{3110-67.f*float(i),y},South,1);
    land.site(place(Kind::Karts,{76,136},12),{2804,3776},South,1);
    constexpr LandUse show[]{place(Kind::Sports,{40,58},8,60),place(Kind::Terrace,{38,44},8,70),cars({46,60},100),cars({34,44},100),place(Kind::Terrace,{20,30},8)};
    constexpr LandUse paddocks[]{{Works::Shed,{36,64},13,45},cars({62,66},60),{Works::Panels,{25.5f,36},3.4f,35},{Works::Trailers,{19,31.2f},4.2f,35},house({21,27},10.8f,50),
                                 {Works::Cars,{33.2f,44},1.6f,40},{Works::Shed,{24,33},10,70},cars({34,44},70)};
    constexpr LandUse roadside[]{place(Kind::Market,{20,44},8,30),cars({20,52},50),place(Kind::Terrace,{20,30},8,50),place(Kind::Hoarding,{18,22},10,60),lawn({18,20},2)};
    constexpr LandUse fans[]{place(Kind::Camp,{58,76},8,60),cars({62,66},50),{Works::Shed,{36,64},13,25},place(Kind::Playground,{40,58},6,30),place(Kind::Sports,{44,62},8,35),
                             place(Kind::Camp,{50,58},8,70),cars({34,44},80),house({21,24},7.2f,40)};
    constexpr LandUse press[]{place(Kind::Camp,{58,76},8,45),{Works::Dish,{26,26},25,14},{Works::Panels,{36,60},3.4f,45},cars({46,60},50),{Works::Trailers,{19,31.2f},4.2f,45},
                              place(Kind::Camp,{50,58},8,55),{Works::Substation,{26,30},11,30},{Works::Dish,{16,16},16,12},cars({34,44},60)};
    for (const LandArea& area:std::initializer_list<LandArea>{
        {{2502,2857},{2692,2884},roadside,South,2},
        {{2696,2834},{3318,2860},roadside,South,3},{{3872,2834},{4140,2860},roadside,South,3},
        {{2698,2944},{2790,3148},paddocks,0,3},{{2534,3150},{2790,3208},paddocks,North,3},
        {{2534,3244},{2790,3508},fans,Pi,6},{{2534,3512},{3012,3640},fans,North,6},
        {{3010,3546},{3256,3600},show,North,4},{{3924,3546},{4080,3600},show,North,4},{{4080,3520},{4400,3662},fans,North,6},
        {{2534,3734},{3144,3990},fans,South,6},{{4036,3698},{4470,3990},paddocks,South,5},
        {{3980,2722},{4470,2960},fans,North,6},{{4440,2900},{4550,3700},press,Pi,5},
        {{2440,2790},{2474,3900},roadside,0,4},{{3150,3948},{4036,4012},fans,North,6}}) land.fill(area);
    connect(land,yardsOnTurf(land.city,Zone::Speedway));
    paveFronts(land,Zone::Speedway);
    for (const LandArea& area:std::initializer_list<LandArea>{
        {{2440,2716},{4440,2880},Planting,0,1.2f},{{2440,2880},{2800,3520},Planting,0,1.2f},{{4300,2860},{4550,3500},Planting,0,1.2f},
        {{2440,3500},{4550,4020},Planting,0,1.2f}}) land.fill(area);
}

static void skyportLots(const OpenLand& land) {
    using enum Lot::Use;

    using skyport::placed;
    for (V2 mast:skyport::Masts) land.keep({{mast,Shelf},{168,168}}); // The airships swing around them.
    land.keep({{-860,3306,Shelf},{110,34}}); // The ways onto the airship field and the eastern grass.
    land.keep({{1060,3306,Shelf},{110,34}});
    land.keep({{100,3240,Shelf},{36,190}}); // The tower's own drive.
    // Hotels and offices look over the runways from Airfield Road, and line both concourses and the way out.
    constexpr float airfieldRoad=placed(3520),perimeter=placed(4035);
    land.frontage({-776,airfieldRoad},{-436,airfieldRoad},Setback);
    land.frontage({-226,airfieldRoad},{430,airfieldRoad},Setback);
    land.frontage({636,airfieldRoad},{976,airfieldRoad},Setback);
    for (float x:{-800.f,1000.f}) {
        land.frontage({x,3166},{x,3400},Setback);
        land.frontage({x,3400},{x,3166},Setback);
    }
    land.frontage({-826,perimeter},{-1820,perimeter},Setback);
    land.frontage({1880,perimeter},{1026,perimeter},Setback);
    // The fence of the airfield along its road, open where the driving starts.
    for (V2 run:{V2{-776,-650},{-590,-440},{-430,-90},{-30,230},{290,440},{450,790},{850,976}}) {
        const int parts=std::max(1,int(std::lround((run.y-run.x)/96)));
        const float length=(run.y-run.x)/float(parts);
        for (int i=0;i<parts;++i) land.site(place(Kind::Airside,{20,length-1},4.8f),{run.x+length*(float(i)+.5f),airfieldRoad-29},North,1);
    }
    land.site(place(Kind::Firehouse,{40,46},16),{-560,perimeter+Setback+22},South,3);
    for (float x:{-70.f,270.f}) for (float back=36;back<76 && !land.site(place(Kind::Taxis,{26,58},9),{x,skyport::Arrivals.y-back},North,2);back+=5) {} // As close as the road allows.
    // Towers of the hotel chains, close to the terminal and seen from everywhere.
    constexpr LandUse chain{Building,0,{27,30},57.6f,100},smaller{Building,0,{24,30},43.2f,100};
    land.site(chain,{-122,3420},North,2);
    land.site(smaller,{330,3420},North,2);
    land.site(chain,{-690,3420},0,2);
    land.site(chain,{892,3420},Pi,2);
    constexpr LandUse stay[]{cars({62,66},70),place(Kind::Hoarding,{18,30},10,14),lawn({24,30},2,30),cars({46,60},90),cars({34,44}),place(Kind::Hoarding,{18,20},10,50),cars({20,44})};
    constexpr LandUse rental[]{cars({62,66},60),house({21,27},7.2f,45),cars({46,60},70),lawn({24,30},2,30),{Works::Cars,{16.6f,33},1.6f,25},cars({34,44},80)};
    constexpr LandUse cargo[]{{Works::Shed,{36,64},13,75},{Works::Trailers,{19,31.2f},4.2f,40},{Works::Stacks,{25.2f,12.8f},7.9f,20},{Works::Shed,{24,33},10,70},cars({34,44},60),{Works::Trailers,{19,19.5f},4.2f,70}};
    constexpr LandUse fuel[]{{Works::Tank,{30,30},15,80},{Works::Tank,{20,20},12,70},{Works::Sphere,{20,20},20,40},{Works::Trailers,{19,23.4f},4.2f,50},{Works::Tank,{12,12},9,60}};
    constexpr LandUse service[]{{Works::Shed,{26,44},11,60},cars({34,44},70),{Works::Substation,{26,30},11,40},{Works::Panels,{25.5f,36},3.4f,60},{Works::Shed,{20,28},9,80},{Works::Trailers,{19,19.5f},4.2f,60}};
    constexpr LandUse coast[]{{Works::Dish,{26,26},25,40},{Works::Panels,{36,60},3.4f,60},{Works::Panels,{25.5f,36},3.4f,70},{Works::Racks,{18,33},9.5f,20}};
    constexpr LandUse solar[]{{Works::Panels,{36,60},3.4f,85},{Works::Panels,{25.5f,36},3.4f,80},{Works::Panels,{15,24},3.4f,80}};
    for (const LandArea& area:std::initializer_list<LandArea>{
        {{-1960,3130},{-1640,3440},fuel,0,6},{{-1640,3080},{-1080,3230},stay,North,5},{{-1640,3380},{-1080,3480},rental,North,5},{{-1960,3440},{-1640,3500},cargo,South,6},{{-1640,3230},{-1080,3380},stay,North,5},{{-1080,3080},{-822,3470},stay,0,5},
        {{-782,3158},{-606,3480},rental,0,5},{{-440,3158},{-160,3480},stay,North,5},{{-230,3158},{430,3480},stay,North,5},{{620,3158},{982,3480},rental,0,5},
        {{1018,3080},{1420,3480},stay,Pi,5},{{1400,3080},{1960,3480},cargo,0,6},
        {{-1900,3506},{-822,3634},cargo,South,6},{{-782,3506},{982,3640},stay,North,5},{{1018,3506},{1960,3634},cargo,South,6},
        {{-1862,3668},{-1640,3890},service,South,6},{{-1216,3668},{-786,3890},service,South,6},{{-606,3668},{-430,3890},service,South,6},
        {{850,3668},{1016,3890},service,South,6},{{1550,3668},{1920,3890},service,South,6},
        {{-2040,3660},{-1890,4200},coast,0,6},{{1950,3660},{2060,4200},coast,Pi,6},{{-1880,4232},{1940,4300},coast,North,6},
        {{-1480,2640},{1480,2752},solar,South,4}}) land.fill(area);
    connect(land,yardsOnTurf(land.city,Zone::Skyport));
    paveFronts(land,Zone::Skyport);
    for (const LandArea& area:std::initializer_list<LandArea>{
        {{-2040,3060},{2050,3480},Planting,0,1.2f},{{-2040,3500},{2050,3900},Planting,0,1.2f},{{-2040,4230},{2050,4300},Planting,0,1.2f},
        {{-2040,3900},{-1890,4230},Planting,0,1.2f},{{1950,3900},{2060,4230},Planting,0,1.2f}}) land.fill(area);
}

void outskirtsLots(const OpenLand& land) {speedwayLots(land); skyportLots(land);}

// Go along every raised road and give the ground between its piers to what a city keeps there. Neighbouring
// bays share a use. Taller things stay out where the deck comes down, and the reserve of every other road holds.
void viaductLots(const OpenLand& land) {
    struct Beneath {Lot::Use use; std::uint8_t kind; float least,most,height; int share;};
    const auto parking=[](int share) {return Beneath{Lot::Use::Parking,0,16,44,4.9f,share};};
    const auto works=[](Works kind,float height,int share) {return Beneath{Lot::Use::Works,std::uint8_t(kind),19,19,height,share};};
    const auto court=[](Kind kind,int share) {
        constexpr auto use=Lot::Use::Court;
        const auto id=std::uint8_t(kind);
        switch (kind) {
        case Kind::Sports: return Beneath{use,id,16,29,5.9f,share};
        case Kind::Market: return Beneath{use,id,20,29,6.6f,share};
        case Kind::Workshops: return Beneath{use,id,20,29,6.f,share};
        case Kind::Skate: return Beneath{use,id,16,29,4.f,share};
        case Kind::Buses: return Beneath{use,id,16,36,4.4f,share};
        case Kind::Sorting: return Beneath{use,id,16,36,4.4f,share};
        default: return Beneath{use,std::uint8_t(Kind::Shade),8,29,2.8f,share};
        }
    };
    const auto mix=[&](Zone zone)->std::vector<Beneath> {
        switch (zone) {
        case Zone::Lantern: return {court(Kind::Market,35),court(Kind::Workshops,25),court(Kind::Sports,20),parking(20)};
        case Zone::WestQuay: return {parking(30),court(Kind::Skate,20),court(Kind::Workshops,20),court(Kind::Sports,15),court(Kind::Shade,15)};
        case Zone::Breakwater: return {works(Works::Trailers,4.2f,40),court(Kind::Workshops,25),court(Kind::Sorting,25),parking(10)};
        case Zone::Kiln: return {court(Kind::Workshops,30),court(Kind::Sorting,25),works(Works::Trailers,4.2f,20),court(Kind::Buses,15),parking(10)};
        case Zone::Helix: return {parking(35),court(Kind::Buses,20),court(Kind::Sports,20),court(Kind::Skate,10),court(Kind::Shade,15)};
        case Zone::Northline: return {parking(30),court(Kind::Sports,25),court(Kind::Shade,20),court(Kind::Workshops,15),court(Kind::Skate,10)};
        case Zone::Highbank: return {court(Kind::Shade,45),parking(35),court(Kind::Sports,20)};
        default: return {parking(40),court(Kind::Sports,20),court(Kind::Skate,15),court(Kind::Buses,15),court(Kind::Shade,10)};
        }
    };
    std::vector<Lot> placed;
    for (const Road& road:land.city.roads) {
        if (road.deck!=Deck::Viaduct) continue;
        const float pitch=road.kind==Street::Ramp ? 32.f : 38.f,reach=road.halfWidth+14; // Between two piers, see supports().
        for (float s=0;s<=road.length();s+=pitch) {
            const V3 deck=road.at(s);
            const V2 axis=unit(road.tangent(s).xy()),side=right(axis);
            const float headroom=deck.z-road.girder(deck.z)-.9f-.6f-land.city.landHeight(deck.xy());
            if (headroom<2.8f || waterAt(deck.xy())) continue;
            const std::vector<Beneath> uses=mix(zoneAt(deck.xy()));
            const auto patch=mixBits(unsigned(cellCoord(deck.x*.9f)+64)*73856093u^unsigned(cellCoord(deck.y*.9f)+64)*19349663u);
            std::size_t first=0;
            for (int draw=int(patch%100);first+1<uses.size() && (draw-=uses[first].share)>=0;) ++first;
            for (std::size_t i=0;i<=uses.size();++i) {
                const Beneath use=i<uses.size() ? uses[(first+i)%uses.size()] : court(Kind::Shade,0);
                if (use.height>headroom) continue;
                for (float width:{44.f,36.f,29.f,22.f,16.f,9.f}) {
                    if (width<use.least || width>use.most+4) continue;
                    // Planting also takes half a bay.
                    for (float shift:{0.f,-.5f,.5f}) for (float off=0;off+width*.5f<=reach;off=off>0 ? -off : 3-off) {
                        if (shift!=0 && i<uses.size()) break;
                        const V2 size{shift==0 ? pitch-6 : .5f*pitch-6,std::min(width,use.most)};
                        const bool across=use.use==Lot::Use::Works;
                        Lot lot{{{deck.xy()+axis*(shift*(.5f*pitch))+side*off,0},across ? V2{size.y,size.x} : size,heading(axis)+(across ? Pi*.5f : 0),use.height,Fixture::Solid,use.kind}};
                        lot.use=use.use;
                        lot.beneath=true;
                        lot.seed=siteSeed(lot.base.xy());
                        if (land.place(lot,.3f)) placed.push_back(lot);
                    }
                }
            }
        }
    }
    connect(land,placed);
}

} // namespace night

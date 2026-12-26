#include "NSGame.h"
#include "NSPanels.h"

namespace night {
namespace {

constexpr Mat Iron{0x2a3138,.55f,.45f}, Pale{0xd9ded9,.46f,.12f}, Safety{0xe0a52e,.48f,.2f};
constexpr Mat Cement=laid(Cover::Cast,0x949189,.76f);
constexpr Mat Amber=lit(0xffbd72,3), Cool=lit(0xd3e8ff,4), Red=lit(0xff3022,8), Line{0xe3b04a,.55f,0,.05f,Surface::Marking};
constexpr RGB Paints[]{0x2c5d73,0x9b4634,0xc9c6b8,0x3c6b58,0xb98231,0x4a5561,0x8c2f39,0x2f4a8a,0x7a8f9a,0xb5522c};
constexpr std::string_view Lines[]{"RIMEHOOK","SALTGLASS","VESPER LINE","WAKEBELL","FATHOMFOLD","KITE FREIGHT","TIDEMARK","NORTHERN"};

// Lamps stand at the foot of a wall. The first n of the last 2n corners drawn are its foot.
void wash(Geo g,int n,float glow) {
    for (auto corner=g.mesh.vertices.end()-2*n;n--;++corner) corner->mat.glow=glow;
}

// A flat sheet, seen from the side its normal points to.
void sheet(Geo g,V3 p,V3 n,float width,float height,Mat m,V2 repeat={1,1},float foot=0) {
    const V3 a=cross(Up,n)*(width*.5f),b=Up*(height*.5f);
    g.quad(p-a-b,p+a-b,p+a+b,p-a+b,m,repeat);
    if (foot>0) wash(g,2,foot);
}

void deck(Geo g,V3 p,V2 size,Mat m,V2 repeat={1,1}) {
    const V2 h=size*.5f;
    g.quad(p+V3{-h.x,-h.y,0},p+V3{h.x,-h.y,0},p+V3{h.x,h.y,0},p+V3{-h.x,h.y,0},m,repeat);
}

// Four walls and a lid from the foot up. Nobody sees the underside.
void hall(Geo g,V3 foot,V3 size,Mat wall,Mat lid,float grain=4,float glow=0) {
    const V3 mid=foot+Up*(size.z*.5f);
    for (float s:{-1.f,1.f}) {
        sheet(g,mid+V3{s*size.x*.5f,0,0},{s,0,0},size.y,size.z,wall,{size.y/grain,size.z/grain},glow);
        sheet(g,mid+V3{0,s*size.y*.5f,0},{0,s,0},size.x,size.z,wall,{size.x/grain,size.z/grain},glow);
    }
    deck(g,foot+Up*size.z,size.xy(),lid,size.xy()/grain);
}

// An eight-sided solid for anything round.
bool drum(Geo g,float radius,float height) {
    const V2 size=dir(Pi/8)*(2*radius);
    for (int i=0;i<4;++i) g.local({},(2*i+1)*Pi/8).fixture(size,height);
    return g.mesh.fixturesOnly();
}

void beacon(Geo g,V3 p,int detail) {
    const float r=detail==2 ? .5f : .22f;
    g.box(p,{r,r,r*1.3f},Red);
}

RGB lampColor(Zone zone) {return zone==Zone::Kiln ? 0xffb35c : zone==Zone::Helix ? 0x7fe9dc : 0xbfe2ff;}

// The lanes between the sites have no lamps of their own. Every site paints its edge, sets small
// lights into the ground along it, and a tall one carries a flood on a corner, no taller than itself.
void edging(Geo g,const Lot& lot,bool flood,int detail) {
    const V2 h=lot.size*.5f;
    const RGB color=lampColor(lot.zone);
    if (flood) {
        const float high=std::min(lot.height,13.f),turn=(lot.seed>>9)%4*Pi*.5f+Pi*.25f;
        const V2 corner{std::copysign(h.x+.6f,std::cos(turn)),std::copysign(h.y+.6f,std::sin(turn))};
        Geo post=g.local({corner,0},turn);
        if (!post.fixture({.7f,.7f},high) && !g.mesh.loose) {
            post.cone({},{0,0,high-.3f},.2f,.1f,Pale,detail==2 ? 3 : detail ? 4 : 8,false);
            for (float s:{-1.f,1.f}) {
                Geo head=post.local({s*.55f,0,high-.25f});
                if (detail<2) head.box({0,0,.1f},{1,.6f,.16f},Iron);
                head.quad({.48f,-.28f,0},{-.48f,-.28f,0},{-.48f,.28f,0},{.48f,.28f,0},lit(color,9));
            }
            lightPool(post,5+1.35f*high,color,.62f,10);
        }
    }
    if (g.mesh.fixturesOnly() || detail==2) return;
    for (int i=0;i<4;++i) {
        Geo side=g.local({},i*Pi*.5f);
        const float out=i%2 ? h.y : h.x,run=2*(i%2 ? h.x : h.y);
        deck(side,{out-.14f,0,.02f},{.16f,run},Line);
        const int n=std::max(1,int(run/(detail ? 14 : 7)));
        for (int k=0;k<n;++k) deck(side,{out+.28f,run*((k+.5f)/n-.5f),.02f},{detail ? .2f : .12f,detail ? 3.6f : 1.8f},lit(color,2.6f));
    }
}

// Boxes in stacks. Only faces in the open are drawn.
constexpr float BoxLength=12.2f,BoxWidth=2.44f,BoxHeight=2.6f,BoxRow=2.56f,BoxBay=12.6f;
void stacks(Geo g,const Lot& lot,float depth,int detail,bool level=false) {
    const int bays=int((lot.size.x+.4f)/BoxBay),rows=int(depth/BoxRow),most=std::max(1,int(lot.height/BoxHeight));
    const V2 corner{-.5f*BoxBay*(bays-1),-.5f*BoxRow*(rows-1)};
    auto pick=[&](int i,int j,int k) {return mixBits(lot.seed+unsigned(i*61+j*7+k*977));};
    auto high=[&](int i,int j) {
        return i<0 || j<0 || i>=bays || j>=rows ? 0 : level ? most : std::max(1,most-int(pick(i,j,0)%3));
    };
    for (int i=0;i<bays;++i) g.fixture({BoxLength,BoxRow*rows},BoxHeight*most,{corner.x+i*BoxBay,0,0});
    if (g.mesh.fixturesOnly()) return;
    for (int i=0;i<bays;++i) for (int j=0;j<rows;++j) {
        const V3 foot{corner.x+i*BoxBay,corner.y+j*BoxRow,0};
        if (detail==2) {
            if (j%2) continue;
            const int wide=std::min(2,rows-j);
            hall(g,foot+V3{0,BoxRow*.5f*(wide-1),0},{BoxLength,BoxRow*wide,BoxHeight*std::max(high(i,j),high(i,j+1))},
                 {Paints[pick(i,j,1)%std::size(Paints)],.5f,.2f,.05f},{Paints[pick(i,j,2)%std::size(Paints)],.5f,.2f,.03f},4,.16f);
            continue;
        }
        const int top=high(i,j);
        for (int k=0;k<top;++k) {
            const unsigned seed=pick(i,j,k+1);
            const RGB color=Paints[seed%std::size(Paints)];
            // The whole stack fades from the lit lane to the dark sky, one box after the other.
            const auto fade=[&](int n) {return lerp(.19f,.03f,float(n)/most);};
            const bool turned=seed>>9&1;
            const int s=turned ? -1 : 1; // Its doors look along +X or -X.
            const unsigned open=(high(i,j+s)<=k)|(high(i,j-s)<=k)<<1|(high(i+s,j)<=k)<<2|(high(i-s,j)<=k)<<3|(k==top-1)<<4;
            container(g.local(foot+Up*(k*BoxHeight),turned ? Pi : 0),BoxLength,color,open,{fade(k),fade(k+1)},
                      seed&256 ? Lines[(seed>>10)%std::size(Lines)] : std::string_view{},seed,detail);
        }
    }
}

// The yard crane straddles its block on rubber tires and works the lanes on both sides.
void yardCrane(Geo g,float span,float height,unsigned seed,int detail) {
    const float y=span*.5f;
    for (float s:{-1.f,1.f}) g.fixture({9.4f,1.5f},3,{0,s*y,0});
    if (g.mesh.fixturesOnly()) return;
    const Mat paint{seed&1 ? 0xd08a2cu : 0x3f7f8cu,.42f,.3f,.08f};
    for (float s:{-1.f,1.f}) {
        g.box({0,s*y,1.f},{9.4f,1.2f,1.3f},Iron);
        for (float x:{-3.4f,3.4f}) g.beam({x,s*y,1.5f},{x*.85f,s*y,height},.85f,.95f,paint);
        g.box({s*2.9f,0,height},{1.1f,span+2.2f,1.5f},paint);
        if (detail==2) continue;
        g.box({0,s*y,height*.55f},{5.8f,.5f,.6f},paint);
        sheet(g,{s*3.47f,0,height+.05f},{s,0,0},span*.8f,.22f,Amber);
        beacon(g,{s*2.9f,y,height+1},detail);
        for (float x:{-1.6f,1.6f}) g.box({x,s*(y-2.4f),height-.85f},{.9f,.7f,.2f},lit(0xfff0d2,7));
        lightPool(g.local({0,s*(y+3),0}),13,0xffdfae,.7f,10);
    }
}

// A yard crane's trolley with its cab, always bringing a box from one side of the block to the other.
void trolley(Geo g,float span,float height,unsigned seed,double time,int detail) {
    const float t=float(std::fmod(time/38+(seed%64)/64.,1.)),y=span*.3f*(2*(smooth(.06f,.44f,t)-smooth(.56f,.94f,t))-1);
    const float hook=height-2.2f-1.1f*(1-smooth(0,.06f,std::min({t,1-t,std::abs(t-.5f)})));
    g.box({0,y,height+1.2f},{6.6f,3.4f,1.2f},Iron);
    g.box({3.9f,y+2.4f,height-1.7f},{2,2.2f,2},Iron);
    g.box({0,y,hook},{12,2.2f,.4f},Safety);
    hall(g,{0,y,hook-2.85f},{BoxLength,BoxWidth,BoxHeight},{Paints[(seed>>3)%std::size(Paints)],.5f,.2f,.06f},Iron);
    if (detail) return;
    sheet(g,{4.92f,y+2.4f,height-1.6f},{1,0,0},1.8f,1.2f,Cool);
    for (float x:{-2.f,2.f}) g.beam({x,y,height+.6f},{x,y,hook},.1f,.1f,Iron);
}

float craneBay(const Lot& lot) {return lot.seed%2 ? BoxBay*.5f : BoxBay*-.5f;}
constexpr float PileCrane=50; // Meters behind the front edge of Pile Driver's deck.

// Trailers in their bays, some with the tractor still coupled.
void trailers(Geo g,const Lot& lot,int detail) {
    constexpr float pitch=3.9f;
    const int bays=int(lot.size.y/pitch);
    auto seed=[&](int i) {return i<bays ? mixBits(lot.seed+unsigned(i)) : 0u;};
    for (int i=0,from=0;i<=bays;++i) {
        if (seed(i)%6) continue;
        if (i>from) g.fixture({15.8f,pitch*(i-from)-1.3f},4,{-1.3f,pitch*(.5f*(from+i)-.5f*bays),0});
        from=i+1;
    }
    if (g.mesh.fixturesOnly()) return;
    const int level=detail>=2 ? 3 : detail; // Boxes are enough from the next district.
    for (int i=0;i<bays;++i) {
        const unsigned n=seed(i);
        const float y=pitch*(i+.5f-.5f*bays);
        if (!detail) deck(g,{0,y-pitch*.5f,.02f},{18,.14f},Line);
        if (n%6==0) continue;
        const auto worn=[](unsigned pick) {return mixColor(tint(Paints[pick%std::size(Paints)],.82f),0x4a4a48,.15f);}; // Years on the road.
        const RGB color=n&64 ? 0xd6d7d0u : worn(n>>8);
        // Boxes, tankers and flat beds, none of them parked quite in line.
        constexpr Load loads[]{Load::Tank,Load::Flat,Load::Box,Load::Curtain,Load::Cold,Load::Curtain};
        const bool coupled=n&128;
        Geo t=g.local({coupled ? 0.f : .18f*float((n>>24)%9),y,0});
        semiTrailer(t,loads[(n>>20)%6],color,Lines[(n>>16)%std::size(Lines)],n,level);
        if (coupled) truckCab(t,n>>27&3 ? worn(n>>12) : 0xd6d7d0u,n,true,level);
    }
}

// New cars off the ships, parked nose to tail in double rows.
void newCars(Geo g,const City& city,const Lot& lot,int detail) {
    constexpr float pitch=2.75f,block=16.6f;
    const int rows=std::max(1,int(lot.size.x/block)),n=int(lot.size.y/pitch);
    for (int r=0;r<rows;++r) {
        const float x=block*(r+.5f-.5f*rows);
        if (g.fixture({9.8f,pitch*n-.8f},1.4f,{x,0,0}) || g.mesh.loose) continue;
        const unsigned batch=mixBits(lot.seed+unsigned(r));
        for (int i=0;i<n;++i) for (float s:{-1.f,1.f}) {
            const RGB paint=Paints[(batch+unsigned(i/6))%std::size(Paints)];
            const V3 p{x+s*2.5f,pitch*(i+.5f-.5f*n),0};
            const TrafficCar car{.id=int(batch%997)+1,.color=paint,.style=int(batch%2)*3};
            if (detail>=2) parkedCar(g.local(p),city,car,detail);
            else trafficShell(g.local(p),car,detail ? 3 : 2);
        }
    }
}

// Steel shed with a row of north lights, truck doors at the front and its owner's name.
void shed(Geo g,const Lot& lot,int detail) {
    constexpr RGB cladding[]{0x4d6470,0x7d4a38,0xa9a493,0x3f5c55,0x8a6a3a,0x5a5f66};
    constexpr std::string_view names[]{"KILN WORKS","SALTGLASS STORES","RIMEHOOK COLD","WAKEBELL BOATS","BREAKWATER UNION","FATHOMFOLD CARGO","EAST QUAY MOTORS","HARBOUR STEEL"};
    const float rise=3,eave=lot.height-rise;
    if (g.fixture(lot.size,eave) || g.mesh.loose) return;
    const V2 h=lot.size*.5f;
    const RGB color=cladding[lot.seed%std::size(cladding)];
    const Mat wall{color,.55f,.2f,.02f},rib{tint(color,.8f),.55f,.2f,.02f},trim{tint(color,.55f),.6f,.25f,.02f},roof{tint(color,.55f),.6f,.25f,0,Surface::Metal};
    const Mat window=lot.seed&16 ? lit(0xffd39a,.9f) : lit(0xbfe2f2,.75f);
    const Mat strip=lot.seed&32 ? Amber : Cool;
    for (int i=0;i<4;++i) {
        // Every wall has a plinth, posts, a band of windows under the eaves and lamps that wash it.
        Geo side=g.local({},i*Pi*.5f);
        const float out=i%2 ? h.y : h.x,run=2*(i%2 ? h.x : h.y);
        sheet(side,{out,0,eave*.5f},{1,0,0},run,eave,wall,{1,1},.24f);
        if (detail==2) {
            sheet(side,{out+.05f,0,eave-1.1f},{1,0,0},run*.8f,.7f,window);
            continue;
        }
        sheet(side,{out+.04f,0,.45f},{1,0,0},run,.9f,Cement,{run/4,.25f},.5f);
        if (!detail) for (float y=-run*.5f+1;y<run*.5f-.4f;y+=1.7f) sheet(side,{out+.03f,y,eave*.5f},{1,0,0},.7f,eave,rib,{1,1},.2f);
        const int bays=std::max(2,int(run/8));
        for (int k=0;k<bays;++k) {
            const float y=run*((k+.5f)/bays-.5f),post=run*(float(k)/bays-.5f);
            sheet(side,{out+.05f,y,eave-1.15f},{1,0,0},run/bays-1.6f,.95f,mixBits(lot.seed+unsigned(k*5+i))%4 ? window : glass());
            if (detail) continue;
            if (k) side.box({out+.12f,post,eave*.5f},{.24f,.42f,eave},trim);
            if (k%2==0 && i) {
                side.box({out+.5f,y,4.2f},{1,.6f,.14f},Iron);
                side.quad({out+.95f,y-.24f,4.12f},{out+.1f,y-.24f,4.12f},{out+.1f,y+.24f,4.12f},{out+.95f,y+.24f,4.12f},lit(0xffe6bd,6));
                lightPool(side.local({out+.05f,y,2.7f},0,-Pi*.5f),2.9f,0xffd9a0,.45f,10);
                lightPool(side.local({out+1.2f,y,0}),6.5f,0xffd9a0,.6f,10);
            }
        }
    }
    const int teeth=std::max(2,int(lot.size.y/(detail==2 ? 18 : 9)));
    const float step=lot.size.y/teeth;
    for (int i=0;i<teeth;++i) {
        const float a=-h.y+step*i,b=a+step;
        g.quad({-h.x,a,eave},{h.x,a,eave},{h.x,b,eave+rise},{-h.x,b,eave+rise},roof,{lot.size.x/4,step/4});
        sheet(g,{0,b,eave+rise*.5f},{0,1,0},lot.size.x,rise,wall);
        sheet(g,{0,b+.03f,eave+rise*.55f},{0,1,0},lot.size.x-1.2f,rise*.62f,window);
        g.tri({h.x,a,eave},{h.x,b,eave},{h.x,b,eave+rise},wall);
        g.tri({-h.x,b,eave},{-h.x,a,eave},{-h.x,b,eave+rise},wall);
    }
    sheet(g,{h.x+.08f,0,eave-.25f},{1,0,0},lot.size.y,.18f,strip);
    if (detail==2) return;
    const auto name=names[(lot.seed>>8)%std::size(names)];
    const float tall=std::min(5.2f,eave-3);
    g.box({h.x+.7f,0,tall+.62f},{1.4f,lot.size.y*.94f,.14f},trim);
    sheet(g,{h.x+1.42f,0,tall+.62f},{1,0,0},lot.size.y*.94f,.1f,strip);
    words(g,{h.x+1.1f,0,tall+1.55f},{1,0,0},name,1.6f,lit(lot.seed&32 ? 0xffd9a0 : 0xd6ecff,2.6f));
    words(g,{0,h.y+.28f,eave*.52f},{0,1,0},name,1.5f,lettering(color));
    const int doors=std::max(1,int(lot.size.y/11));
    for (int i=0;i<doors;++i) {
        const float y=lot.size.y*((i+.5f)/doors-.5f);
        const bool open=mixBits(lot.seed+unsigned(i))%3==0;
        sheet(g,{h.x+.26f,y,tall*.5f+.1f},{1,0,0},5.9f,tall+.5f,Iron);
        sheet(g,{h.x+.29f,y,tall*.5f},{1,0,0},5.2f,tall,open ? lit(0xffc887,.8f) : Mat{tint(color,1.35f),.5f,.2f,.03f,Surface::Metal},{1.5f,1.5f},open ? 1.3f : .7f);
        lightPool(g.local({h.x+3,y,0}),open ? 9.f : 6.f,0xffc887,open ? 1.1f : .5f,10);
        if (detail) continue;
        g.box({h.x+.75f,y,tall+.48f},{.9f,1.6f,.1f},lit(0xfff0d2,5));
        for (float s:{-1.f,1.f}) g.box({h.x+.55f,y+s*3.2f,.6f},{.35f,.35f,1.2f},Safety);
        if (open) for (int k=0;k<3;++k) g.box({h.x+.32f,y-1.5f+1.4f*k,.6f+.3f*(k%2)},{.12f,1.1f,1.2f+.6f*(k%2)},Mat{0xa87f4e,.8f,0,.22f});
        const char digit[2]{char('1'+i%9),0};
        words(g,{h.x+.3f,y-3.9f,tall-.6f},{1,0,0},digit,1.1f,lettering(color));
    }
}

constexpr RGB Shells[]{0xd9d7cb,0xc7cfd0,0xb8a27c,0x8f5a40,0xdfe3de};
void tank(Geo g,const Lot& lot,int detail) {
    const float r=std::min(lot.size.x,lot.size.y)*.5f-1.2f,h=lot.height;
    if (drum(g,r,h)) return;
    const int sides=detail==2 ? 10 : detail ? 18 : 32;
    const RGB color=Shells[lot.seed%std::size(Shells)];
    const Mat skin{color,.42f,.12f,.03f},band{Paints[(lot.seed>>4)%std::size(Paints)],.45f,.15f,.06f};
    g.tube({},{0,0,h},r,skin,sides,false);
    wash(g,sides+1,.24f);
    g.cone({0,0,h},{0,0,h+r*.14f},r,.8f,skin,sides);
    g.tube({0,0,h*.72f},{0,0,h*.72f+1.3f},r+.05f,band,sides,false);
    g.tube({0,0,h-.3f},{0,0,h-.05f},r+.09f,lot.seed&64 ? Amber : lit(0x8fd8ff,2.4f),sides,false);
    if (detail==2) return;
    beacon(g,{0,0,h+r*.14f+.4f},detail);
    // Plate seams, and lamps on the ground all round.
    for (int i=1;i<4 && !detail;++i) g.tube({0,0,h*.18f*i},{0,0,h*.18f*i+.06f},r+.03f,{tint(color,.72f),.5f,.2f,.05f},sides,false);
    for (int i=0;i<(detail ? 2 : 4);++i) {
        const V2 at=dir(Tau*(i+.5f)/(detail ? 2 : 4)+.4f)*(r+.7f);
        if (!detail) g.box({at,.25f},{.5f,.5f,.5f},lit(0xffe6bd,5));
        lightPool(g.local({at,0}),r*.6f+2,0xffd9a0,detail ? .7f : .5f,10);
    }
    if (detail) return;
    // The stair winds a third of the way round under a lit rail.
    constexpr int flights=18;
    const float start=Tau*float(lot.seed%16)/16;
    auto at=[&](int i,float out) {return V3{dir(start+2.2f*i/flights)*(r+out),(h+.2f)*i/flights};};
    for (int i=0;i<flights;++i) {
        const V3 a=at(i,.95f),b=at(i+1,.95f);
        g.quad(a,b,b+Up*.28f,a+Up*.28f,Iron);
        g.quad(at(i,.05f),a,b,at(i+1,.05f),Iron);
        g.quad(a+Up*1.05f,b+Up*1.05f,b+Up*1.13f,a+Up*1.13f,Amber);
    }
    for (int i=0;i<24;++i) {
        const V3 a{dir(Tau*i/24)*(r-.2f),h},b{dir(Tau*(i+1)/24)*(r-.2f),h};
        g.beam(a+Up*1.05f,b+Up*1.05f,.07f,.07f,Pale);
        g.beam(a,a+Up*1.05f,.07f,.07f,Pale);
    }
    const char number[4]{'T',char('1'+lot.seed%9),char('0'+(lot.seed>>5)%10),0};
    for (int i=0;i<4;++i) {
        const V3 n{dir(Tau*i/4+.4f),0};
        words(g,n*(r+.22f)+Up*(h*.45f),n,number,2.6f,lettering(color));
    }
}

// Gas under pressure, in a ball on legs.
void sphere(Geo g,const Lot& lot,int detail) {
    const float r=std::min(lot.size.x,lot.size.y)*.5f-1.2f,z=r+3.4f;
    if (drum(g,r*.86f,z)) return;
    const Mat skin{0xdde2e0,.36f,.2f,.06f};
    g.ellipsoid({0,0,z},{r,r,r},skin,detail==2 ? 10 : detail ? 16 : 28,detail==2 ? 5 : detail ? 8 : 14);
    for (int i=0;i<8;++i) {
        const V3 p{dir(Tau*i/8)*(r*.92f),0};
        g.beam(p,p+Up*z,.5f,.5f,Pale);
        if (!detail) g.beam(p+Up*.4f,V3{dir(Tau*(i+1)/8)*(r*.92f),z-.6f},.12f,.12f,Iron);
    }
    if (detail==2) return;
    g.torus({0,0,z},Up,r+.1f,.14f,lit(0x8fd8ff,2.6f),detail ? 16 : 32,4);
    g.box({0,0,z+r+.6f},{2,2,1.2f},Iron);
    beacon(g,{0,0,z+r+1.5f},detail);
    lightPool(g,r+7,0xbfe6ff,.8f,10);
}

void silos(Geo g,const Lot& lot,int detail) {
    const float r=lot.size.x*.25f-.1f,h=lot.height-8;
    const int n=std::max(1,int(lot.size.y/(2*r)));
    if (g.fixture(lot.size,h) || g.mesh.loose) return;
    const Mat skin=laid(Cover::Cast,Shells[lot.seed%std::size(Shells)],.7f,.03f);
    const int sides=detail==2 ? 6 : detail ? 10 : 18;
    for (int i=0;i<n;++i) for (float s:{-1.f,1.f}) {
        const V3 p{s*r,2*r*(i+.5f-.5f*n),0};
        g.tube(p,p+Up*h,r,skin,sides,false);
        wash(g,sides+1,1.1f);
        g.cone(p+Up*h,p+Up*(h+1.6f),r,.8f,skin,sides);
        if (detail<2 && s>0) g.box(p+V3{r+.08f,0,h*.5f},{.1f,.14f,h*.9f},i%2 ? Amber : Cool);
    }
    const float run=2*r*n;
    hall(g,{0,0,h+1.6f},{3,run,2.6f},{0x55616b,.55f,.25f,.03f,Surface::Metal},Iron);
    const V3 lift{0,-run*.5f+2,h+1.6f};
    hall(g,lift,{4.4f,4.4f,6.4f},{0x55616b,.55f,.25f,.03f,Surface::Metal},Iron);
    beacon(g,lift+Up*7,detail);
    for (float s:{-1.f,1.f}) sheet(g,{s*1.54f,1,h+3.1f},{s,0,0},run-6,.7f,lit(0xffd39a,1.4f));
    if (detail==2) return;
    constexpr std::string_view goods[]{"GRAIN","CEMENT","SALT","MALT"};
    for (float s:{-1.f,1.f}) words(g,{s*(2*r+.1f),r*(n%2 ? 0 : 1),h*.7f},{s,0,0},goods[(lot.seed>>6)%4],2.2f,lettering(skin.color));
}

// Loose goods. A round-ended ridge with a rough foot, and a belt that feeds it from above.
void ridge(Geo g,V2 half,float height,Mat m,unsigned seed,int detail) {
    const int n=detail==2 ? 8 : detail ? 14 : 26;
    const float w=std::min(half.x,half.y),reach=half.y-w;
    auto at=[&](int i,float t) {
        const V2 d=dir(Tau*i/n);
        const float rough=1-.16f*t*float(mixBits(seed+unsigned(i%n)*13+unsigned(t*4)*131)%100)/100;
        return V3{d.x*half.x*t*rough,d.y*w*t*rough+(d.y>.01f ? reach : d.y<-.01f ? -reach : 0),height*(1-t)*(.94f+.12f*rough)};
    };
    constexpr float rings[]{1,.62f,.28f,.04f};
    for (int i=0;i<n;++i) for (int k=0;k<(detail==2 ? 1 : 3);++k) {
        const float a=rings[k],b=detail==2 ? rings[3] : rings[k+1];
        const V3 p=at(i,a),q=at(i+1,a),u=at(i+1,b),v=at(i,b);
        g.quad(p,q,u,v,m,V2{len(q-p),len(v-p)}/3.5f);
    }
}

void belt(Geo g,V3 a,V3 b,int detail) {
    const V3 run=b-a;
    g.beam(a,b,1.9f,1.7f,{0x5b6770,.55f,.3f,.03f,Surface::Metal});
    if (detail==2) return;
    const V3 side=unit(cross(Up,run))*.98f;
    for (float s:{-1.f,1.f}) {
        const V3 p=a+side*s+Up*.15f,q=b+side*s+Up*.15f;
        if (s>0) g.quad(q,p,p+Up*.4f,q+Up*.4f,lit(0xffd39a,1.3f));
        else g.quad(p,q,q+Up*.4f,p+Up*.4f,lit(0xffd39a,1.3f));
    }
}

void heap(Geo g,const Lot& lot,int detail) {
    constexpr Mat goods[]{{0x1d1f22,.55f,.1f,0,Surface::Rock},{0xd9dcda,.8f,0,.05f,Surface::Rock},{0xb0935f,.9f,0,0,Surface::Rock},
                          {0xd2b32c,.8f,0,.04f,Surface::Rock},{0x7c4230,.85f,0,0,Surface::Rock}};
    const V2 half=lot.size*.5f-V2{1.5f,1};
    g.fixture({half.x*1.5f,half.y*2-half.x*.6f},lot.height*.8f);
    const float top=lot.height+5,end=half.y-1;
    for (float y:{0.f,end}) for (float s:{-1.f,1.f}) g.fixture({.6f,.6f},top,{s*(half.x+.6f),y,0});
    if (g.mesh.fixturesOnly()) return;
    ridge(g,half,lot.height,goods[lot.seed%std::size(goods)],lot.seed,detail);
    belt(g,{0,-half.y*.4f,top},{0,end,top},detail);
    if (detail==2) return;
    for (float y:{0.f,end}) for (float s:{-1.f,1.f}) g.beam({s*(half.x+.6f),y,0},{s*.8f,y,top-.6f},.45f,.45f,Iron);
    g.cone({0,-half.y*.4f,top-.8f},{0,-half.y*.4f,lot.height},.3f,1.1f,goods[lot.seed%std::size(goods)],6,false);
    for (float s:{-1.f,1.f}) {
        if (!detail) g.box({s*(half.x+.6f),0,5.2f},{.8f,.8f,.3f},lit(0xffe6bd,7));
        lightPool(g.local({s*(half.x+1),0,0}),13,0xffc887,.7f,10);
    }
}

// Pressed cars in rows beside the loose heap, and the claw that sorts them.
void scrap(Geo g,const Lot& lot,int detail) {
    const V2 h=lot.size*.5f;
    const float w=h.y*.9f;
    g.fixture({h.x*.9f,w*1.5f},lot.height*.7f,{-h.x*.48f,0,0});
    const int n=int(lot.size.y/2.3f);
    g.fixture({4.4f,2.3f*n},4,{h.x-2.4f,0,0});
    g.fixture({3.4f,3.4f},3,{h.x*.32f,0,0});
    if (g.mesh.fixturesOnly()) return;
    ridge(g.local({-h.x*.48f,0,0}),{h.x*.5f,w},lot.height,{0x5d4a3f,.7f,.35f,.02f,Surface::Rock},lot.seed,detail);
    for (int i=0;i<n;++i) for (int k=0;k<3;++k) {
        const unsigned seed=mixBits(lot.seed+unsigned(i*3+k));
        if (detail==2 && (i%3 || k)) continue;
        const float wide=detail==2 ? 6.6f : 2.1f,tall=detail==2 ? 3.6f : 1.25f;
        const V3 p{h.x-2.4f+.002f*float(seed%200),2.3f*(i+.5f-.5f*n)+(detail==2 ? 2.2f : 0),1.27f*k};
        hall(g.local(p,.04f*float(int(seed%5)-2)),{},{4.2f,wide,tall},{Paints[(seed>>5)%std::size(Paints)],.6f,.35f,.05f},Iron,2,.12f);
    }
    const V3 foot{h.x*.32f,0,0},knee=foot+V3{-6,1,13},hand=foot+V3{-h.x*.7f,1.5f,9};
    g.box(foot+Up*1.3f,{3.4f,3.4f,2.6f},Safety);
    g.beam(foot+Up*2.5f,knee,.9f,1.1f,Safety);
    g.beam(knee,hand,.7f,.8f,Safety);
    if (detail==2) return;
    g.box(foot+V3{0,1.9f,3.4f},{2,1.4f,1.8f},glass());
    for (int i=0;i<5;++i) g.beam(hand,hand+V3{dir(Tau*i/5)*1.3f,-2.4f},.25f,.3f,Iron);
    g.box(knee,{.7f,.7f,.4f},lit(0xfff0d2,9));
    lightPool(g.local({h.x*.2f,0,0}),15,0xffc887,.9f,10);
}

// Rows of tilted panels above head height, with a full lane between the rows.
void panels(Geo g,const Lot& lot,int detail) {
    constexpr float pitch=10.5f,low=1.1f,high=3.3f,run=3.4f;
    const int rows=std::max(1,int((lot.size.x+6)/pitch));
    for (int i=0;i<rows;++i) {
        const float x=pitch*(i+.5f-.5f*rows);
        if (g.fixture({run,lot.size.y},high,{x,0,0}) || g.mesh.loose) continue;
        const float h=lot.size.y*.5f,a=x+run*.5f,b=x-run*.5f;
        const int bays=std::max(1,int(lot.size.y/6));
        g.quad({a,-h,low},{a,h,low},{b,h,high},{b,-h,high},{0x14284a,.16f,.45f,.02f,Surface::Glass},{float(bays*3),2});
        g.quad({b,-h,high-.05f},{b,h,high-.05f},{a,h,low-.05f},{a,-h,low-.05f},Iron);
        g.quad({a+.02f,-h,low-.1f},{a+.02f,h,low-.1f},{a+.02f,h,low+.02f},{a+.02f,-h,low+.02f},lit(0x4fd2ff,1.5f));
        if (detail==2) continue;
        for (int k=0;k<=bays;++k) {
            const float y=-h+lot.size.y*k/bays;
            g.beam({x,y,0},{x,y,.5f*(low+high)-.1f},.18f,.18f,Pale);
            if (detail || k==bays) continue;
            for (int q=0;q<3;++q) {
                const float at=y+lot.size.y/bays*q/3;
                g.quad({a,at,low+.02f},{a,at+.07f,low+.02f},{b,at+.07f,high+.02f},{b,at,high+.02f},Pale);
            }
        }
        if (!detail) g.quad({x+.04f,-h,.5f*(low+high)},{x+.04f,h,.5f*(low+high)},{x-.04f,h,.5f*(low+high)+.06f},{x-.04f,-h,.5f*(low+high)+.06f},Pale);
    }
}

// Food under glass, lit around the clock.
void glasshouse(Geo g,const Lot& lot,int detail) {
    constexpr RGB lamps[]{0xe04cff,0xff5fae,0xffb45c,0xb46bff};
    const RGB color=lamps[(lot.seed>>3)%std::size(lamps)];
    const float eave=lot.height-2.4f,h=lot.size.y*.5f;
    const int spans=std::max(1,int(lot.size.x/9));
    const float step=lot.size.x/spans;
    if (g.fixture(lot.size,eave) || g.mesh.loose) return;
    // Dark glass by day, the same glow as before at night.
    const RGB dim=tint(color,.53f); // A quarter of the light.
    const Mat pane{dim,.2f,.1f,2.5f},roof{dim,.2f,.1f,1.7f},end{dim,.2f,.1f,2.f};
    for (float s:{-1.f,1.f}) {
        sheet(g,{s*lot.size.x*.5f,0,eave*.5f},{s,0,0},lot.size.y,eave,pane);
        sheet(g,{0,s*h,eave*.5f},{0,s,0},lot.size.x,eave,end);
        sheet(g,{s*(lot.size.x*.5f+.04f),0,.35f},{s,0,0},lot.size.y,.7f,Cement);
        sheet(g,{0,s*(h+.04f),.35f},{0,s,0},lot.size.x,.7f,Cement);
    }
    const int ribs=detail==2 ? 0 : int(lot.size.y/(detail ? 9 : 3));
    for (int i=0;i<spans;++i) {
        const float a=-lot.size.x*.5f+step*i,b=a+step,c=(a+b)*.5f;
        g.quad({c,-h,lot.height},{a,-h,eave},{a,h,eave},{c,h,lot.height},roof);
        g.quad({b,-h,eave},{c,-h,lot.height},{c,h,lot.height},{b,h,eave},roof);
        g.tri({a,-h,eave},{b,-h,eave},{c,-h,lot.height},end);
        g.tri({b,h,eave},{a,h,eave},{c,h,lot.height},end);
        if (detail==2) continue;
        g.box({c,0,lot.height},{.22f,lot.size.y,.22f},Pale);
        g.box({a,0,eave},{.3f,lot.size.y,.24f},Pale);
        for (int k=0;k<=ribs;++k) {
            const float y=-h+lot.size.y*k/ribs;
            g.beam({a,y,eave+.05f},{c,y,lot.height+.05f},.1f,.1f,Pale);
            g.beam({b,y,eave+.05f},{c,y,lot.height+.05f},.1f,.1f,Pale);
        }
    }
    for (int k=0;k<=ribs && detail<2;++k) for (float s:{-1.f,1.f})
        g.box({s*(lot.size.x*.5f+.03f),-h+lot.size.y*k/ribs,eave*.5f},{.1f,.1f,eave},Pale);
    if (detail<2) for (float s:{-1.f,1.f}) lightPool(g.local({s*(lot.size.x*.5f+1),0,0}),12,color,.75f,10);
}

// A fenced switchyard. The fence is the wall, so nothing can get caught between the frames.
void substation(Geo g,const Lot& lot,int detail) {
    const V2 h=lot.size*.5f-V2{.5f,.5f};
    if (g.fixture(h*2,2.6f) || g.mesh.loose) return;
    const Mat body{0x6f7f7c,.5f,.25f,.03f},bush{0x8a4b35,.4f,.05f};
    for (float x:{-h.x*.62f,0.f,h.x*.62f}) {
        for (float y:{-h.y+2,0.f,h.y-2}) g.beam({x,y,0},{x,y,10},.45f,.45f,Pale);
        g.beam({x,-h.y+1,10},{x,h.y-1,10},.5f,.5f,Pale);
        if (detail==2) continue;
        for (int i=0;i<4;++i) g.cone({x,h.y*(.4f*i-.6f),9.7f},{x,h.y*(.4f*i-.6f),7.9f},.12f,.3f,bush,6);
        beacon(g,{x,-h.y+2,10.6f},detail);
    }
    if (detail<2) for (int i=0;i<4;++i) for (float s:{-1.f,1.f})
        g.beam({0,h.y*(.4f*i-.6f),7.9f},{s*h.x*.62f,h.y*(.4f*i-.6f),7.9f},.07f,.07f,Iron);
    for (float s:{-1.f,1.f}) {
        const V3 p{s*h.x*.31f,s*h.y*.3f,0};
        hall(g,p,{4.2f,3,3.8f},body,body);
        if (detail==2) continue;
        for (int i=0;i<5;++i) for (float q:{-1.f,1.f}) g.box(p+V3{-1.6f+.8f*i,q*1.9f,1.9f},{.35f,.8f,2.8f},body);
        for (int i=-1;i<=1;++i) g.cone(p+V3{1.3f*i,0,3.8f},p+V3{1.3f*i,0,5.9f},.3f,.12f,bush,6);
        g.box(p+V3{0,2.35f,1.4f},{.5f,.1f,.5f},lit(0xffd23c,2));
    }
    hall(g,{-h.x+3,h.y-3.4f,0},{4.4f,5.6f,3.2f},Cement,Iron);
    sheet(g,{-h.x+5.24f,h.y-3.4f,1.6f},{1,0,0},4,1.1f,lit(0xbfe6ff,1.6f));
    if (detail==2) return;
    lightPool(g,h.x+3,0xd3e8ff,.7f,10);
    // Mesh fence: posts, two rails and a stripe of warning light.
    for (float s:{-1.f,1.f}) {
        for (float z:{1.2f,2.5f}) {
            g.box({s*h.x,0,z},{.07f,2*h.y,.07f},Pale);
            g.box({0,s*h.y,z},{2*h.x,.07f,.07f},Pale);
        }
        if (detail) continue;
        for (float y=-h.y;y<=h.y;y+=3) g.box({s*h.x,y,1.3f},{.09f,.09f,2.6f},Pale);
        for (float x=-h.x;x<=h.x;x+=3) g.box({x,s*h.y,1.3f},{.09f,.09f,2.6f},Pale);
        sheet(g,{s*(h.x+.06f),0,1.7f},{s,0,0},1.2f,.8f,lit(0xffd23c,.9f));
    }
}

void turbines(Geo g,const Lot& lot,int detail) {
    const V2 h=lot.size*.5f;
    const float low=9,tall=lot.height;
    if (g.fixture(lot.size,tall) || g.mesh.loose) return;
    const Mat brick=laid(Cover::OldBrick,0x7c4938,.8f,.02f),lid{0x4b5358,.7f,.1f,0,Surface::Concrete};
    hall(g,{-5,0,0},{lot.size.x-10,lot.size.y,tall},brick,lid);
    hall(g,{h.x-5,0,0},{10,lot.size.y,low},{0x5f6a70,.6f,.2f,.02f,Surface::Metal},lid);
    const int bays=int(lot.size.y/8);
    for (int i=0;i<bays;++i) {
        const float y=lot.size.y*((i+.5f)/bays-.5f);
        for (float s:{-1.f,1.f}) {
            const float x=s>0 ? h.x-10 : -h.x,z=s>0 ? .5f*(low+tall)-.5f : tall*.5f,high=s>0 ? tall-low-5 : tall-8;
            sheet(g,{x+s*.05f,y,z},{s,0,0},4.4f,high,lit(0xffbf74,1.15f));
            if (detail) continue;
            for (int k=1;k<6;++k) g.box({x+s*.1f,y,z+high*(k/6.f-.5f)},{.12f,4.4f,.14f},Iron);
            for (float q:{-.75f,.75f}) g.box({x+s*.1f,y+q,z},{.12f,.12f,high},Iron);
        }
        if (detail==2) continue;
        for (float s:{-1.f,1.f}) g.box({s>0 ? h.x-9.8f : -h.x-.2f,y+4,tall*.5f+.6f},{.7f,1.1f,tall+1.2f},brick);
        hall(g,{-5,y,tall},{4,3,2.2f},Iron,Iron);
        sheet(g,{h.x+.05f,y,4.4f},{1,0,0},4,2.4f,i%3 ? lit(0xffd39a,.7f) : Iron);
    }
    for (float s:{-1.f,1.f}) words(g,{s>0 ? h.x-9.6f : -h.x-.7f,0,tall-2.2f},{s,0,0},"KILN POWER",4,lit(0xff8a3c,3.4f));
    if (detail==2) return;
    for (float y:{-h.y*.6f,h.y*.6f}) lightPool(g.local({h.x+5,y,0}),20,0xffbf74,1.1f,10);
}

void chimney(Geo g,const Lot& lot,int detail) {
    const float r=std::min(lot.size.x,lot.size.y)*.5f-1.4f,h=lot.height;
    if (drum(g,r+.8f,h)) return;
    const int sides=detail==2 ? 7 : detail ? 12 : 24;
    const Mat shaft=laid(Cover::Cast,0x9a9890,.75f,.03f),red{0xa8321f,.6f,0,.16f},white{0xe4e2d8,.6f,0,.14f};
    auto radius=[&](float t) {return r*(1-.42f*t);};
    auto ring=[&](float a,float b,Mat m,float grow) {g.cone({0,0,h*a},{0,0,h*b},radius(a)+grow,radius(b)+grow,m,sides,false);};
    ring(0,.66f,shaft,0);
    for (int i=0;i<5;++i) ring(.66f+.068f*i,.728f+.068f*i,i%2 ? white : red,0);
    g.cone({0,0,h},{0,0,h-.6f},radius(1),radius(1)-.7f,{0x15181b,.9f},sides,true);
    for (float t:{.4f,.66f,.985f}) {
        ring(t,t+.012f,lit(0xff4a2a,3.4f),.35f);
        if (detail==2) continue;
        for (int i=0;i<6;++i) beacon(g,{dir(Tau*i/6)*(radius(t)+.6f),h*t+1},detail);
    }
    if (detail==2) return;
    hall(g,{},{2*r+2,2*r+2,3},laid(Cover::OldBrick,0x7c4938,.8f,.02f),Iron);
    g.box({r*.79f,0,h*.5f},{.5f,.16f,h*.96f},Iron);
    lightPool(g,r+14,0xff9a52,.9f,10);
    if (detail) return;
    for (int i=1;i<12;++i) g.box({radius(i/12.f)+.4f,0,h*i/12},{.2f,.5f,.35f},Amber);
}

// The throat sits at three quarters of the height. The fill glows from below.
void cooling(Geo g,const Lot& lot,int detail) {
    const float r=std::min(lot.size.x,lot.size.y)*.5f-1.5f,h=lot.height,foot=6;
    if (drum(g,r,h)) return;
    const int sides=detail==2 ? 14 : detail ? 24 : 44,rings=detail==2 ? 4 : detail ? 7 : 12;
    const Mat skin=laid(Cover::Cast,0xa9a69c,.8f,.035f);
    const float throat=r*.57f,at=.75f*h,c=at/std::sqrt((r/throat)*(r/throat)-1);
    auto radius=[&](float z) {return throat*std::sqrt(1+(z-at)*(z-at)/(c*c));};
    for (int k=0;k<rings;++k) {
        const float a=foot+(h-foot)*k/rings,b=foot+(h-foot)*(k+1)/rings;
        g.cone({0,0,a},{0,0,b},radius(a),radius(b),skin,sides,false);
    }
    const Mat inside=lit(0xffa860,.55f);
    const float rim=radius(h),down=h*.86f,deep=radius(down)-.4f;
    for (int i=0;i<sides;++i) {
        const V2 p=dir(Tau*i/sides),q=dir(Tau*(i+1)/sides);
        g.quad({q*(rim-.4f),h},{p*(rim-.4f),h},{p*deep,down},{q*deep,down},{0x8d7a66,.8f,0,.3f});
        g.tri({0,0,down},{p*deep,down},{q*deep,down},inside);
        g.quad({p*rim,h},{q*rim,h},{q*(rim-.4f),h},{p*(rim-.4f),h},skin);
        if (detail==2) continue;
        g.beam({p*(r+.6f),0},{q*radius(foot),foot+.3f},.55f,.55f,Cement);
        g.beam({q*(r+.6f),0},{p*radius(foot),foot+.3f},.55f,.55f,Cement);
    }
    g.tube({0,0,.2f},{0,0,foot},r*.8f,lit(0xff9a52,.8f),sides,false);
    for (int i=0;i<8;++i) beacon(g,{dir(Tau*i/8)*(rim+.4f),h+.4f},detail);
    if (detail<2) for (float t:{.35f,.7f}) g.torus({0,0,h*t},Up,radius(h*t)+.1f,.12f,lit(0xff4a2a,2.2f),sides,3);
}

// Sidings with a few strings of wagons standing on them.
void wagons(Geo g,const City& city,const Lot& lot,int detail) {
    constexpr float gauge=5.4f,length=14.2f;
    const int tracks=std::max(1,int(lot.size.x/gauge)),n=int(lot.size.y/length);
    for (int t=0;t<tracks;++t) {
        // One unbroken string to a track. A gap between two others would be a trap.
        const float x=gauge*(t+.5f-.5f*tracks);
        const int from=int(mixBits(lot.seed+unsigned(t))%2),to=n-int(mixBits(lot.seed+unsigned(t+9))%2);
        g.fixture({3,length*(to-from)-.8f},4,{x,length*(.5f*(from+to)-.5f*n),0});
        if (g.mesh.fixturesOnly()) continue;
        if (detail<2) {
            groundPatch(g.local({x,0,0}),city,{},{3.4f,lot.size.y},{0x4a4642,.95f,0,0,Surface::Rock},3,.012f);
            for (float s:{-1.f,1.f}) deck(g,{x+s*.75f,0,.05f},{.09f,lot.size.y},steel(0xb9c2c8,.25f));
            if (!detail) for (float y=-lot.size.y*.5f+.6f;y<lot.size.y*.5f;y+=1.5f) deck(g,{x,y,.03f},{2.5f,.3f},{0x2e2a27,.9f});
        }
        for (int i=from;i<to;++i) {
            const unsigned k=mixBits(lot.seed+unsigned(t*97+i));
            freightWagon(g.local({x,length*(i+.5f-.5f*n),0},Pi*.5f),k%4==1 ? Load::Tank : k%4==2 ? Load::Open : Load::Box,Paints[(k>>4)%std::size(Paints)],k,detail);
        }
    }
}

// A ship high and dry between the legs of the big crane.
void slipway(Geo g,const Lot& lot,int detail) {
    const float length=lot.size.y-14,beam=26,span=lot.size.x-9,height=lot.height-8,rail=span*.5f;
    g.fixture({beam-2,length*.72f},16,{0,-length*.1f,0});
    g.fixture({beam*.5f,length*.18f},16,{0,length*.35f,0});
    for (float s:{-1.f,1.f}) g.fixture({3.4f,24},4,{s*rail,0,0});
    if (g.mesh.fixturesOnly()) return;
    const Mat red{0x7d3328,.62f,.1f,.03f,Surface::Metal},blue{0x1f4a63,.45f,.25f,.03f,Surface::Metal},primer{0x8b5344,.8f,.05f,.02f,Surface::Metal},plate{0x51443c,.8f,.1f,0,Surface::Metal};
    // Her skin runs from the stern at 0 to the stem at 1: a round bilge, a fine bow that flares, a raised counter over the screw.
    const auto keel=[](float t) {const float stern=smooth(.2f,0,t); return 1.7f+4.8f*stern+2.6f*std::pow(sat((t-.62f)/.38f),4.f);};
    const auto sheer=[](float t) {const float bow=sat((t-.68f)/.32f); return 15.5f+3.5f*bow*bow;};
    const auto skin=[&](float t,float z) {
        const float bow=sat((t-.62f)/.38f),stern=sat((.24f-t)/.24f),h=sat((z-keel(t))/(sheer(t)-keel(t))),turn=1-sat((z-keel(t))/2.6f);
        const float fore=1-std::pow(bow,lerp(1.9f,4.2f,h)),aft=1-lerp(.9f,.1f,smooth(0,.7f,h))*stern*stern;
        return V3{beam*.5f*fore*aft*(.80f+.20f*std::sqrt(1-turn*turn)),length*(t-.5f)+.22f*bow*bow*(z-8),z};
    };
    const int n=detail==2 ? 10 : detail ? 20 : 40;
    constexpr std::array<float,9> all{0,.06f,.16f,.34f,.65f,1,1.02f,1.5f,2};
    constexpr std::array<float,5> few{0,.34f,1,1.02f,2};
    const std::span<const float> rows=detail==2 ? std::span<const float>(few) : std::span<const float>(all);
    const auto high=[&](float t,float row) {return row>1.01f ? lerp(8.2f,sheer(t),(row-1.02f)/.98f) : lerp(keel(t),7.8f,row);};
    for (float s:{-1.f,1.f}) for (int i=0;i<n;++i) for (std::size_t j=0;j+1<rows.size();++j) {
        std::uint32_t k[4];
        const float middle=(float(i)+.5f)/float(n);
        const Mat& m=rows[j]==1 ? Pale : middle>.3f && middle<.4f ? primer : rows[j]<1 ? red : blue;
        for (int c=0;c<4;++c) {
            const float t=float(i+(c==1 || c==2))/float(n),z=high(t,rows[j+(c>1)]);
            const V3 v=skin(t,z),along=skin(t+.004f,z)-skin(t-.004f,z),up=skin(t,z+.1f)-skin(t,z-.1f),out=unit(cross(along,up));
            k[c]=g.vertex({s*v.x,v.y,v.z},{s*out.x,out.y,out.z},{v.y/4,v.z/4},m);
        }
        if (s>0) {g.face(k[0],k[1],k[2]); g.face(k[0],k[2],k[3]);}
        else {g.face(k[1],k[0],k[3]); g.face(k[1],k[3],k[2]);}
    }
    for (int i=0;i<n;++i) {
        const float t=float(i)/float(n),u=float(i+1)/float(n);
        const V3 p=skin(t,sheer(t)),q=skin(u,sheer(u));
        g.quad({-p.x,p.y,p.z},{p.x,p.y,p.z},{q.x,q.y,q.z},{-q.x,q.y,q.z},plate,{4,1});
        if (detail==2) continue;
        const V3 a=skin(t,keel(t)),b=skin(u,keel(u));
        g.quad({a.x,a.y,a.z},{-a.x,a.y,a.z},{-b.x,b.y,b.z},{b.x,b.y,b.z},red);
        const float wall=1.3f*smooth(.7f,.78f,t),next=1.3f*smooth(.7f,.78f,u);
        for (float s:{-1.f,1.f}) {
            const V3 c{s*p.x,p.y,p.z},d{s*q.x,q.y,q.z};
            if (next>0) { // The bulwark around the bow.
                g.quad(c,d,d+Up*next,c+Up*wall,blue);
                const V3 in{-.14f*s,0,0};
                g.quad(d+in,c+in,c+in+Up*wall,d+in+Up*next,blue);
                g.quad(c+Up*wall,d+Up*next,d+in+Up*next,c+in+Up*wall,blue);
            } else if (!detail) {
                for (float z:{.55f,1.1f}) g.beam(c+Up*z,d+Up*z,.06f,.06f,Pale);
                g.beam(c,c+Up*1.1f,.07f,.07f,Pale);
            }
        }
    }
    for (std::size_t j=0;j+1<rows.size();++j) { // The flat stern.
        const V3 p=skin(0,high(0,rows[j])),q=skin(0,high(0,rows[j+1]));
        g.quad({p.x,p.y,p.z},{-p.x,p.y,p.z},{-q.x,q.y,q.z},{q.x,q.y,q.z},rows[j]==1 ? Pale : rows[j]<1 ? red : blue);
    }
    const float aft=-length*.5f;
    if (detail<2) {
        g.ellipsoid({0,length*.5f-2.4f,5},{1.6f,5.2f,1.9f},red,detail ? 8 : 18,detail ? 5 : 10);
        // Shaft, screw and rudder.
        const Mat bronze{0xb98d48,.3f,.85f};
        g.cone({0,aft+19,3.9f},{0,aft+6.4f,3.9f},1.2f,.5f,red,detail ? 6 : 14);
        g.cone({0,aft+6.4f,3.9f},{0,aft+4.6f,3.9f},.5f,.16f,bronze,detail ? 6 : 14);
        for (int i=0;i<5;++i) {
            const float a=2*Pi*float(i)/5;
            const auto edge=[&](float r,float half,float pitch) {
                const V3 mid{r*std::cos(a),aft+5.6f,3.9f+r*std::sin(a)};
                return std::pair{mid-V3{-std::sin(a)*std::cos(pitch),std::sin(pitch),std::cos(a)*std::cos(pitch)}*half,mid+V3{-std::sin(a)*std::cos(pitch),std::sin(pitch),std::cos(a)*std::cos(pitch)}*half};
            };
            const std::array blade{edge(.35f,.3f,.95f),edge(1.1f,.66f,.65f),edge(1.65f,.6f,.45f),edge(1.9f,.2f,.4f)};
            for (std::size_t j=0;j+1<blade.size();++j) {
                g.quad(blade[j].first,blade[j].second,blade[j+1].second,blade[j+1].first,bronze);
                const V3 thick{0,.05f,0};
                g.quad(blade[j].second+thick,blade[j].first+thick,blade[j+1].first+thick,blade[j+1].second+thick,bronze);
            }
        }
        g.box({0,aft+2.2f,4.3f},{.5f,2.6f,4.6f},red);
        for (float s:{-1.f,1.f}) { // The anchors.
            const V3 at=skin(.93f,13.2f),ahead=skin(.94f,13.2f);
            Geo h=g.local({s*at.x,at.y,at.z},heading({s*(ahead.y-at.y),at.x-ahead.x}));
            h.torus({.05f,0,1.1f},{1,0,0},.55f,.16f,Iron,detail ? 8 : 16,detail ? 4 : 6);
            h.beam({.25f,0,-1.1f},{.3f,0,1.1f},.26f,.3f,Iron);
            for (float w:{-1.f,1.f}) h.beam({.25f,0,-1.2f},{.42f,w*1.1f,-.2f},.24f,.42f,Iron);
        }
    }
    const V3 house{0,-length*.34f,15.5f};
    Mat cabin{0xe2e4dd,.5f,.05f,1.5f,Surface::FacadeA};
    cabin.shelter=std::uint8_t(Cover::Plaster);
    hall(g,house,{21,14,15},cabin,Iron,42);
    hall(g,house+V3{0,1,15},{28,6,3.4f},Pale,Iron);
    sheet(g,house+V3{0,4.05f,16.9f},{0,1,0},26,1.3f,lit(0xffe0a8,1.5f));
    hall(g,house+V3{0,-10,0},{7,7,20},blue,Iron);
    if (detail<2) {
        sheet(g,house+V3{0,-13.55f,16},{0,-1,0},7,2,Safety);
        for (float s:{-1.f,1.f}) sheet(g,house+V3{s*3.55f,-10,16},{s,0,0},7,2,Safety);
        for (float x:{-1.8f,0.f,1.8f}) g.tube(house+V3{x,-10,20},house+V3{x,-10.5f,21.8f},.42f,Iron,detail ? 6 : 12);
        // Every floor of the house is a deck with a rail, the lowest one carries the lifeboats.
        for (int k=1;k<=5;++k) {
            const float z=3*float(k),wide=k==1 ? 25.4f : 23,deep=15.6f;
            g.box(house+V3{0,0,z},{wide,deep,.24f},Pale);
            if (!detail && k<5) for (float s:{-1.f,1.f}) for (float up:{.55f,1.05f}) {
                g.beam(house+V3{s*wide*.5f,-deep*.5f,z+up},house+V3{s*wide*.5f,deep*.5f,z+up},.05f,.05f,Pale);
                g.beam(house+V3{-wide*.5f,s*deep*.5f,z+up},house+V3{wide*.5f,s*deep*.5f,z+up},.05f,.05f,Pale);
            }
        }
        for (float s:{-1.f,1.f}) lifeboat(g.local(house+V3{s*11.6f,0,2.7f},Pi*.5f),detail);
        for (int i=0;i<=10;++i) g.box(house+V3{2.6f*float(i-5),4.08f,16.9f},{.14f,.1f,1.4f},Pale);
        g.box(house+V3{0,1,22},{.4f,.4f,7},Pale);
        for (float z:{21.4f,23.6f}) g.box(house+V3{0,1.2f,z},{z<22 ? 4.6f : 3,.3f,.3f},Pale);
        for (int i=0;i<5;++i) {
            const float y=-length*.2f+float(i)*length*.115f,run=length*.085f;
            g.box({0,y,16.05f},{19.8f,run+.8f,1.1f},plate);
            for (int k=0;k<4;++k) g.box({0,y+run*(.25f*float(k)-.375f),17.05f},{19,run*.25f-.16f,.9f},{0x7b5846,.7f,.1f,.02f,Surface::Metal});
            if (i%2) continue;
            // A deck crane, its jib at rest.
            const V3 foot{0,y+length*.0575f,15.5f};
            g.cone(foot,foot+Up*8,1.1f,.9f,Safety,detail ? 8 : 16);
            g.box(foot+V3{0,.2f,8.9f},{2.5f,3,2},Safety);
            sheet(g,foot+V3{0,1.72f,9.2f},{0,1,0},1.8f,.9f,glass());
            for (float x:{-.8f,.8f}) g.beam(foot+V3{x,1.6f,8.4f},foot+V3{x*.3f,14,5.6f},.3f,.5f,Safety);
        }
        for (float s:{-1.f,1.f}) words(g,{s*(skin(.53f,12.3f).x+.05f),length*.03f,12.3f},{s,0,0},"NORTHERN KITE",2.6f,{0xe9ece6,.5f,0,.12f});
        words(g,{0,aft-.05f,12.6f},{0,-1,0},"NORTHERN KITE",1.4f,{0xe9ece6,.5f,0,.12f});
        // Welders at work along the bilge.
        for (int i=0;i<5;++i) {
            const float s=i%2 ? 1.f : -1.f,y=length*(.17f*i-.36f);
            g.box({s*(beam*.5f+.3f),y,3+1.7f*(i%3)},{.3f,.3f,.3f},lit(0xbfe4ff,18));
            lightPool(g.local({s*(beam*.5f+2),y,0}),9,0x9fd4ff,.7f,10);
        }
    }
    if (!detail) for (int i=0;i<=14;++i) for (float s:{-1.f,1.f}) {
        const float t=.052f*float(i)+.06f,y=length*(t-.5f),stage=skin(t,6).x+1;
        g.beam({s*(beam*.5f+4.5f),y,0},{s*(skin(t,9).x-.1f),y,9},.3f,.3f,Mat{0x7a5a3a,.8f});
        if (keel(t)<1.8f) g.box({s*4,y,.85f},{2.2f,1.4f,1.7f},Cement);
        // A stage for the painters, on poles.
        g.box({s*stage,y+2,6},{1.6f,length*.052f,.12f},Safety);
        g.beam({s*(stage+.7f),y+2,0},{s*(stage+.7f),y+2,7.1f},.09f,.09f,Pale);
        g.beam({s*(stage+.7f),y+2-length*.026f,7.05f},{s*(stage+.7f),y+2+length*.026f,7.05f},.06f,.06f,Safety);
    }
    const Mat paint{0xc8922e,.42f,.3f,.09f};
    for (float s:{-1.f,1.f}) {
        const V3 crown{s*rail,0,height};
        g.box({s*rail,0,1},{3.4f,24,1.6f},Iron);
        for (float q:{-1.f,1.f}) g.beam({s*rail,q*10,1.6f},crown+V3{0,q*2.4f,0},2.4f,2.6f,paint);
        g.box({s*rail,0,height*.45f},{1.6f,12.6f,1.8f},paint);
        beacon(g,crown+Up*7,detail);
        words(g,{0,s*3.08f,height+2.6f},{0,s,0},"BREAKWATER YARD 900 T",3.4f,lit(0xffe2b8,1.5f));
        if (detail<2) sheet(g,{0,s*3.1f,height-.3f},{0,s,0},span,.35f,Cool);
    }
    hall(g,{0,0,height-.6f},{span+6,6,6},paint,Iron);
    g.quad({-rail,3,height-.6f},{rail,3,height-.6f},{rail,-3,height-.6f},{-rail,-3,height-.6f},Iron);
    // A finished section hangs over the forward hold.
    const V3 load{-6,0,30};
    if (detail==2) hall(g,load,{17,11,8},primer,plate);
    else {
        // Two floors with webs between them, two walls with ribs, and a strip of deck on each.
        for (float z:{.15f,1.75f}) g.box(load+Up*z,{17,11,.3f},primer);
        for (int i=0;i<5;++i) g.box(load+V3{0,2.6f*float(i-2),.95f},{16.8f,.2f,1.4f},plate);
        for (float s:{-1.f,1.f}) {
            g.box(load+V3{s*8.35f,0,4.9f},{.3f,11,6.2f},s>0 ? blue : primer);
            g.box(load+V3{s*6.6f,0,7.85f},{3.8f,11,.3f},plate);
            for (int i=0;i<7;++i) g.box(load+V3{s*7.8f,1.7f*float(i-3),4.8f},{.8f,.16f,5.8f},plate);
        }
    }
    for (float x:{-6.f,6.f}) for (float y:{-3.f,3.f}) g.beam(load+V3{x,y,8},{load.x+x,y*.5f,height-.6f},.16f,.16f,Iron);
}

// Computers fill the hall. Light runs through slits in its walls, fans cover the roof.
void racks(Geo g,const Lot& lot,int detail) {
    constexpr RGB glows[]{0x35e0ff,0x74f5a8,0xa98bff};
    constexpr std::string_view names[]{"HELIX CORE","DEEP THREAD","COLD ROOM","NIGHT INDEX"};
    const V2 h=lot.size*.5f;
    const float top=lot.height-1.7f;
    if (g.fixture(lot.size,top) || g.mesh.loose) return;
    const RGB color=glows[lot.seed%std::size(glows)];
    const Mat shell{0x36424c,.42f,.4f,.04f},lid{0x59636a,.7f,.1f,0,Surface::Concrete},fan{0x12181d,.6f,.3f};
    hall(g,{},{lot.size,top},shell,lid,4,.14f);
    for (int i=0;i<4;++i) {
        Geo side=g.local({},i*Pi*.5f);
        const float out=(i%2 ? h.y : h.x)+.04f,run=2*(i%2 ? h.x : h.y);
        sheet(side,{out,0,top-.5f},{1,0,0},run,.24f,lit(color,2.4f));
        const int n=std::max(2,int(run/(detail==2 ? 9 : 2.4f)));
        for (int k=0;k<n;++k) {
            const unsigned seed=mixBits(lot.seed+unsigned(k*7+i));
            const float high=(top-2.2f)*(.35f+.65f*float(seed%100)/100);
            sheet(side,{out,run*((k+.5f)/n-.5f),1+high*.5f},{1,0,0},detail==2 ? 1.1f : .3f,high,lit(color,.4f+1.3f*float(seed>>8&255)/255));
        }
        if (detail<2) lightPool(side.local({out+1,0,0}),9,color,.6f,10);
    }
    const int nx=std::max(1,int((lot.size.x-3)/5.2f)),ny=std::max(1,int((lot.size.y-3)/5.2f));
    for (int i=0;i<nx;++i) for (int j=0;j<ny;++j) {
        const V3 p{5.2f*(i+.5f-.5f*nx),5.2f*(j+.5f-.5f*ny),top};
        if (detail==2) {
            if ((i+j)%2==0) hall(g,p,{6,4.4f,1.5f},shell,fan);
            continue;
        }
        hall(g,p,{4.4f,4.4f,1.5f},shell,shell);
        g.tube(p+Up*1.5f,p+Up*1.62f,1.8f,fan,detail ? 6 : 14);
        if (!detail) g.tube(p+Up*1.5f,p+Up*1.6f,1.92f,lit(color,2.2f),14,false);
    }
    if (detail==2) return;
    words(g,{h.x+.1f,0,top*.62f},{1,0,0},names[(lot.seed>>6)%std::size(names)],2.2f,lit(0xeefcff,3));
}

// One of many antennas that all listen to the same spot in the sky.
void dish(Geo g,const Lot& lot,int detail) {
    const float r=std::min(lot.size.x,lot.size.y)*.5f-1,axle=lot.height-r*.72f;
    if (drum(g,r*.42f,axle-r*.3f)) return;
    const int sides=detail==2 ? 10 : detail ? 16 : 28,rings=detail==2 ? 1 : 3;
    const Mat shell{0xdfe3e0,.4f,.12f,.07f},ribs{0x8f9a9e,.5f,.3f,.03f};
    hall(g,{},{r*.84f,r*.84f,3.4f},Cement,Iron,4,.8f);
    g.cone({0,0,3.4f},{0,0,axle},r*.3f,r*.17f,shell,detail ? 6 : 12,false);
    // Local X looks along the beam.
    Geo bowl=g.local({0,0,axle},-2.2f-lot.yaw,.95f);
    const auto at=[&](int i,int k,float back) {
        const float reach=r*k/rings;
        const V2 d=dir(Tau*i/sides)*reach;
        return V3{r*.1f+.34f*reach*reach/r-back,d.x,d.y};
    };
    for (int k=0;k<rings;++k) for (int i=0;i<sides;++i) {
        if (k) bowl.quad(at(i,k,0),at(i+1,k,0),at(i+1,k+1,0),at(i,k+1,0),shell);
        else bowl.tri(at(0,0,0),at(i,1,0),at(i+1,1,0),shell);
        if (k) bowl.quad(at(i+1,k,.12f),at(i,k,.12f),at(i,k+1,.12f),at(i+1,k+1,.12f),ribs);
        else bowl.tri(at(0,0,.12f),at(i+1,1,.12f),at(i,1,.12f),ribs);
    }
    const V3 focus{r*.95f,0,0};
    bowl.torus({r*.44f,0,0},{1,0,0},r,detail==2 ? .3f : .12f,lit(0x7fe9ff,2.6f),sides,3);
    if (detail==2) return;
    for (int i=0;i<3;++i) bowl.beam(at(i*sides/3,rings,0),focus,.16f,.16f,Pale);
    bowl.box(focus,{1.1f,.9f,.9f},Iron);
    bowl.box(focus+V3{.7f,0,0},{.3f,.3f,.3f},Red);
    bowl.box({-r*.06f,0,0},{r*.3f,r*.5f,r*.5f},Iron);
    lightPool(g,r+3,0x9fe9ff,.7f,10);
    const char number[4]{'A',char('1'+lot.seed%9),char('0'+(lot.seed>>5)%10),0};
    if (!detail) words(g,{r*.43f,0,2},{1,0,0},number,1.4f,lit(0xeefcff,2));
}

// Empty bays, marked on the ground and numbered. Nothing here stops a car.
void bays(Geo g,const Lot& lot,int detail) {
    if (g.mesh.fixturesOnly() || detail==2) return;
    const Mat paint=lot.seed&1 ? Line : Mat{0xd9d9cd,.55f,0,.05f,Surface::Marking};
    const int nx=int(lot.size.x/BoxBay),ny=int(lot.size.y/3.2f);
    for (int j=0;j<=ny;++j) deck(g,{0,3.2f*(j-.5f*ny),.016f},{BoxBay*nx,.12f},paint);
    for (int i=0;i<=nx;++i) deck(g,{BoxBay*(i-.5f*nx),0,.016f},{.12f,3.2f*ny},paint);
    if (detail) return;
    for (int i=0;i<nx;++i) for (int j=0;j<ny;++j) {
        const unsigned n=mixBits(lot.seed+unsigned(i*17+j))%90+10;
        const char number[4]{char('A'+i),char('0'+n/10),char('0'+n%10),0};
        g.text({BoxBay*(i+.5f-.5f*nx),3.2f*(j+.5f-.5f*ny),.02f},{1,0,0},{0,-1,0},number,1.5f,{paint.color,.6f});
    }
}

// The places that carry the decks of the ramps on this side. X runs from the deck's front edge and Z from
// the ground at the toe, so the sea lies below zero. The slab rests on them at the given height.
constexpr float Sea=-Shelf;

// A car ferry at anchor. Cars land on her upper deck and drive off over the bow, below the bridge.
void ferry(Geo g,float top,float half,std::string_view name,int detail) {
    constexpr float beam=13.6f,house=112;
    g.fixture({148,2*beam-1},top-Sea+2,{72,0,Sea-2});
    for (float s:{-1.f,1.f}) g.fixture({12,3.2f},16,{house,s*(half+1.8f),top});
    g.roof({house,0,top+10.8f},{8,2*beam+6,3.4f});
    if (g.mesh.fixturesOnly()) return;
    const Mat paint{0x1b4a68,.38f,.22f,.05f,Surface::Metal},white{0xe2e5e0,.44f,.08f,.07f},window=lit(0xffdcae,1.5f);
    const std::array<Rib,6> ribs{{{-3,12.2f,13.2f,top},{8,13.1f,beam,top},{house,13.1f,beam,top},{132,10.2f,12.6f,top},{146,4.6f,8.4f,top},{156,.3f,2.6f,top}}};
    hull(g,ribs,Sea-1,paint,{0x39505a,.6f,.2f,0,Surface::Metal},detail==2 ? 1 : detail ? 3 : 7);
    // The stern door, closed, with her name above it.
    sheet(g,{-3.06f,0,0},{-1,0,0},15,7.4f,{0x26343d,.5f,.3f,.05f,Surface::Metal},{4,2},.4f);
    for (float s:{-1.f,1.f}) sheet(g,{-3.1f,s*8.1f,0},{-1,0,0},.7f,7.4f,Safety);
    sheet(g,{-3.1f,0,3.9f},{-1,0,0},17,.25f,Amber);
    words(g,{-3.14f,0,5.4f},{-1,0,0},name,1.9f,lit(0xfff1d4,2.6f));
    for (float s:{-1.f,1.f}) {
        const float y=s*(beam+.06f);
        sheet(g,{58,y,top-.55f},{0,s,0},106,1.1f,white);
        sheet(g,{58,y+s*.03f,top-1.3f},{0,s,0},106,.16f,Amber);
        for (float z:{top-2.9f,top-5.6f}) {
            if (detail==2) {sheet(g,{52,y,z},{0,s,0},92,.8f,window); continue;}
            for (int i=0;i<31;++i) sheet(g,{7+3*float(i),y,z},{0,s,0},1.7f,1.15f,i%7==3 ? glass() : window);
        }
        if (detail<2) words(g,{72,y+s*.04f,-1.6f},{0,s,0},name,3.4f,lit(0xf4f1e4,1.3f));
        hall(g,{house,s*(half+1.8f),top},{12,3.2f,16},white,Iron);
        g.cone({house+2,s*(half+1.8f),top+16},{house,s*(half+1.8f),top+21},1.6f,1.25f,paint,detail ? 6 : 14);
        g.cone({house+1.3f,s*(half+1.8f),top+17.8f},{house+.7f,s*(half+1.8f),top+19.2f},1.53f,1.44f,lit(0xff8a3c,1.6f),detail ? 6 : 14,false);
        if (detail==2) continue;
        // The side towers: a dark foot, seams between the storeys, windows one by one, a door and rails.
        const float in=s*(half+.16f),out=s*(half+3.44f);
        for (float x:{-6.04f,6.04f}) sheet(g,{house+x,s*(half+1.8f),top+.45f},{x>0 ? 1.f : -1.f,0,0},3.2f,.9f,paint);
        for (float w:{-1.f,1.f}) sheet(g,{house,w<0 ? in : out,top+.45f},{0,w*s,0},12,.9f,paint);
        for (float z:{4.4f,7.6f,14.1f}) {
            for (float w:{-1.f,1.f}) sheet(g,{house,w<0 ? in : out,top+z},{0,w*s,0},12,.07f,{0x8d979b,.6f});
            for (float x:{-6.04f,6.04f}) sheet(g,{house+x,s*(half+1.8f),top+z},{x>0 ? 1.f : -1.f,0,0},3.2f,.07f,{0x8d979b,.6f});
        }
        for (float z:{3.f,6.f,12.6f}) for (int i=0;i<5;++i) {
            const float x=house+1.8f*float(i-2);
            if (!detail) sheet(g,{x,out+s*.01f,top+z},{0,s,0},1.42f,1.22f,Pale);
            sheet(g,{x,out+s*.03f,top+z},{0,s,0},1.2f,1,(i+int(z))%4 ? window : glass());
        }
        sheet(g,{house-3.6f,in-s*.02f,top+1.25f},{0,-s,0},1.1f,2.2f,paint);
        sheet(g,{house-3.6f,in-s*.03f,top+2.75f},{0,-s,0},.7f,.16f,lit(0xffe2b8,4));
        words(g,{house+1.4f,in-s*.02f,top+4.f+1.6f},{0,-s,0},"2",1.5f,paint);
        if (!detail) {
            for (float z:{16.45f,16.95f}) for (float w:{.12f,3.48f}) g.beam({house-5.9f,s*(half+w),top+z},{house+5.9f,s*(half+w),top+z},.05f,.05f,Pale);
            for (int i=0;i<=8;++i) for (float w:{.12f,3.48f}) g.beam({house-5.9f+1.475f*float(i),s*(half+w),top+16},{house-5.9f+1.475f*float(i),s*(half+w),top+16.95f},.05f,.05f,Pale);
        }
        for (int i=0;i<7;++i) lifeboat(g.local({12+13*float(i),s*(beam-1.35f),top+.12f}),detail);
    }
    // The bridge from side to side, high enough for any car that is still in the air.
    g.box({house,0,top+10.8f},{8,2*beam+6,3.4f},white);
    for (float s:{-1.f,1.f}) {
        sheet(g,{house+s*4.05f,0,top+11.3f},{s,0,0},2*beam+4,1.3f,lit(0xbfe9ff,1.2f));
        sheet(g,{house+s*4.05f,0,top+9.4f},{s,0,0},2*half-3,.2f,Amber);
    }
    // Its roof stands over the panes, which have posts between them.
    g.box({house,0,top+12.6f},{9.2f,2*beam+7,.28f},white);
    if (detail<2) for (float s:{-1.f,1.f}) for (int i=0;i<=12;++i) g.box({house+s*4.1f,(2*beam+4)*(float(i)/12-.5f),top+11.3f},{.12f,.14f,1.4f},white);
    g.box({house,0,top+16},{.6f,.6f,7},Pale);
    if (detail<2) for (float z:{14.6f,17.2f}) g.box({house+.2f,0,top+z},{.5f,z<16 ? 5.2f : 3.4f,.32f},Pale);
    beacon(g,{house,0,top+19.8f},detail);
}

// A freight hall of three floors. Trucks dock along both sides and the deck is its roof.
void freightHall(Geo g,float top,float half,float length,int detail) {
    const float run=length-3,mid=length*.5f,wide=2*half-1;
    if (g.fixture({run,wide},top,{mid,0,0}) || g.mesh.loose) return;
    const Mat wall{0x3d5866,.55f,.2f,.06f,Surface::Metal},trim{0xd8d4c6,.5f,.1f,.08f};
    hall(g,{mid,0,0},{run,wide,top},wall,Iron,4,.9f);
    constexpr int bays=14;
    const float bay=run/bays;
    for (float s:{-1.f,1.f}) {
        const float y=s*wide*.5f;
        const V3 n{0,s,0};
        sheet(g,{mid,y+s*.04f,.7f},n,run,1.4f,Cement,{run/4,.4f},.5f);
        sheet(g,{mid,y+s*.05f,5.75f},n,run,.5f,Amber);
        // Two floors of offices look out over the docks.
        for (float z:{7.9f,11.2f}) {
            if (detail==2) {sheet(g,{mid,y+s*.05f,z},n,run-4,1.3f,lit(0xffdcae,.7f)); continue;}
            for (int i=0;i<2*bays;++i) sheet(g,{1.5f+bay*.5f*(i+.5f),y+s*.05f,z},n,bay*.5f-.9f,1.7f,
                                             mixBits(unsigned(i*7+int(z)))%5 ? lit(0xffdcae,1.1f) : glass());
        }
        for (int i=0;i<bays;++i) {
            const float x=1.5f+bay*(i+.5f);
            const bool open=mixBits(unsigned(i*13)+(s>0 ? 5u : 90u))%3==0;
            sheet(g,{x,y+s*.09f,3.2f},n,4.4f,3.8f,open ? lit(0xffc887,.9f) : Mat{0x7e97a3,.5f,.2f,.04f,Surface::Metal},{1.5f,1.5f},open ? 1.4f : .7f);
            if (detail==2) continue;
            g.box({x+.5f*bay,y+s*.2f,2.9f},{.5f,.4f,5.6f},trim);
            lightPool(g.local({x,y+s*3,0}),open ? 8.f : 5.f,0xffc887,open ? 1.f : .5f,10);
            if (detail) continue;
            for (float a:{-1.9f,1.9f}) g.box({x+a,y+s*.25f,.75f},{.35f,.5f,.8f},Iron);
            const char number[3]{char('0'+(i+1)/10),char('0'+(i+1)%10),0};
            words(g,{x,y+s*.12f,5.25f},n,number,.6f,lettering(0x3d5866));
        }
        words(g,{mid,y+s*.14f,13.4f},n,"GATE FREIGHT",1.5f,lit(0xffe2b8,2.6f));
    }
    for (float s:{-1.f,1.f}) {
        const float x=mid+s*(run*.5f+.06f);
        sheet(g,{x,0,8.2f},{s,0,0},wide-3,5.6f,Iron);
        words(g,{x+s*.05f,0,9.4f},{s,0,0},"GATE",2.4f,lit(0xffe2b8,3));
        words(g,{x+s*.05f,0,6.7f},{s,0,0},"FREIGHT",1.9f,lit(0xffb347,3));
    }
}

// Two boat houses, four pens each. The deck is their roof and +Y looks at the water.
void boatPens(Geo g,float top,float half,float length,int detail) {
    constexpr float pen=12.6f;
    for (int k=0;k<2;++k) {
        Geo house=g.local({length*(.25f+.5f*k),0,0});
        if (house.fixture({4*pen,2*half-3},top,{0,-1.2f,0})) continue;
        if (g.mesh.loose) return;
        const Mat wall{k ? 0x7a4334u : 0x35596au,.56f,.18f,.06f,Surface::Metal},trim{0xd8d4c6,.5f,.1f,.08f};
        const float back=-half+.6f,front=half-.5f,run=4*pen;
        sheet(house,{0,back,top*.5f},{0,-1,0},run,top,wall,{run/4,top/4},.8f);
        sheet(house,{0,back+.3f,top*.5f},{0,1,0},run,top,{0xb99a6c,.7f,0,.5f},{run/4,top/4},1.3f);
        for (float s:{-1.f,1.f}) sheet(house,{s*run*.5f,0,top*.5f},{s,0,0},2*half-1,top,wall,{half*.5f,top/4},.8f);
        house.box({0,front,top-.75f},{run,.5f,1.5f},trim);
        sheet(house,{0,front+.3f,top-1.6f},{0,1,0},run,.18f,Cool);
        words(house,{0,back-.06f,top-1.6f},{0,-1,0},"TWIN PENS",1.8f,lit(0xffe2b8,2));
        if (detail<2) { // The street side: a curb, a band below the name, ribs over the joints and a door for the crew.
            house.box({0,back-.04f,.3f},{run,.1f,.6f},Cement);
            house.box({0,back-.04f,top-2.8f},{run,.1f,.2f},trim);
            if (!detail) for (int i=0;i<24;++i) house.box({2.1f*(float(i)-11.5f),back-.03f,.5f*(top-2.3f)},{.16f,.06f,top-3.5f},wall);
            sheet(house,{4.2f,back-.1f,1.1f},{0,-1,0},1.5f,2.2f,trim);
            sheet(house,{4.2f,back-.11f,1.08f},{0,-1,0},1.24f,2.08f,Iron);
            sheet(house,{4.2f,back-.1f,2.45f},{0,-1,0},1.1f,.14f,lit(0xffe2b8,4));
        }
        const float end=k ? 1.f : -1.f;
        words(house,{end*(run*.5f+.31f),0,top*.55f},{end,0,0},"TWIN PENS",2.2f,lit(0xffe2b8,2.4f));
        for (int i=0;i<=4;++i) {
            const float x=pen*float(i-2);
            house.box({x,0,top*.5f},{.6f,2*half-1.4f,top},wall);
            if (detail==2) continue;
            // A curb of concrete below, and ribs over the joints of the sheets, but not across the name.
            house.box({x,0,.3f},{.64f,2*half-1.36f,.6f},Cement);
            if (!detail) for (float s:{-1.f,1.f}) if (std::abs(x+s)<run*.5f || s!=end) for (float y=back+1.4f;y<front-.6f;y+=2.4f) house.box({x+s*.315f,y,top*.5f},{.05f,.16f,top},wall);
        }
        for (int i=0;i<4;++i) {
            const float x=pen*(i-1.5f);
            const char number[2]{char('1'+4*k+i),0};
            words(house,{x,front+.28f,top-.75f},{0,1,0},number,1.2f,{0x1b2730,.6f});
            if (detail<2) house.box({x,1,top-.7f},{.4f,11,.16f},lit(0xfff0d2,5));
            // A launch on her cradle, bow to the water, and the rails she runs out on.
            Geo boat=house.local({x,-1.2f,1.5f},Pi*.5f);
            motorBoat(boat.local({.7f,0,0}),Paints[(4*k+i)*3%std::size(Paints)],detail);
            if (detail==2) continue;
            for (float a:{-4.f,2.f}) boat.box({a,0,-.9f},{.5f,3.8f,1.2f},Iron);
            for (float s:{-1.f,1.f}) deck(house,{x+s*1.1f,.5f*(front+17.5f),.025f},{.18f,17.5f-front},steel(0x8b9299,.4f));
            lightPool(house.local({x,front+2,0}),7,0xffdca8,.8f,10);
        }
    }
}

// The press hall of a newspaper, lit through the night. Its roof is the deck.
void printWorks(Geo g,float top,float half,float length,int detail) {
    const float run=length-2,mid=length*.5f,wide=2*half-1.2f;
    if (g.fixture({run,wide},top,{mid,0,0}) || g.mesh.loose) return;
    const Mat brick=laid(Cover::Brick,0x6f4236,.8f,.05f),frame{0x20282d,.5f,.4f},window=lit(0xffd6a0,.95f);
    hall(g,{mid,0,0},{run,wide,top},brick,Iron,4,.6f);
    constexpr int bays=16;
    const float bay=run/bays;
    for (float s:{-1.f,1.f}) {
        const float y=s*wide*.5f;
        for (int i=0;i<bays;++i) {
            const float x=1+bay*(i+.5f);
            sheet(g,{x,y+s*.05f,3.2f},{0,s,0},bay-1.5f,4.3f,window);
            // The presses behind the glass.
            sheet(g,{x,y+s*.08f,1.9f},{0,s,0},bay-2.6f,1.7f,frame);
            if (detail) continue;
            for (float a:{-.25f,.25f}) g.box({x+a*(bay-1.5f),y+s*.1f,3.2f},{.14f,.12f,4.3f},frame);
            for (float z:{2.7f,4.1f}) g.box({x,y+s*.1f,z},{bay-1.5f,.12f,.14f},frame);
        }
        sheet(g,{mid,y+s*.06f,6.4f},{0,s,0},run,1.25f,frame);
        if (detail<2) for (float a:{.18f,.5f,.82f}) words(g,{length*a,y+s*.12f,6.4f},{0,s,0},"LATE CITY FINAL",1,lit(0xffb347,3));
        if (detail<2) for (int i=0;i<bays;i+=2) lightPool(g.local({1+bay*(i+1),y+s*4,0}),7,0xffd6a0,.55f,10);
        // Reels of paper wait along the wall.
        if (detail<2) for (int i=0;i<18;++i)
            g.tube({9+5.2f*i,y+s*1.2f,.78f+(i%3==1 ? 1.45f : 0)},{11+5.2f*i,y+s*1.2f,.78f+(i%3==1 ? 1.45f : 0)},.76f,{0xe6dfcd,.8f},detail ? 6 : 12);
    }
    sheet(g,{.94f,0,5},{-1,0,0},wide-1,3,frame);
    words(g,{.86f,0,5},{-1,0,0},"NIGHT EDITION",2,lit(0xff5a3c,5));
}

// The name on a board under the front edge of a deck and along either side.
void boards(Geo g,float top,float half,float mid,std::string_view name,RGB color) {
    const float wide=float(name.size())+1.5f,z=top-1.25f;
    g.box({.4f,0,z},{.4f,wide,2.3f},Iron);
    words(g,{.17f,0,z},{-1,0,0},name,1.7f,lit(color,3));
    for (float s:{-1.f,1.f}) {
        g.box({mid,s*(half-.1f),z},{wide,.4f,2.3f},Iron);
        words(g,{mid,s*(half+.13f),z},{0,s,0},name,1.7f,lit(color,3));
    }
}

// A car park of four open floors. The deck is its roof.
void carPark(Geo g,float top,float half,float length,int detail) {
    constexpr int floors=4;
    constexpr float stall=2.9f;
    const float run=length-2,mid=length*.5f,wide=2*half-1,storey=top/floors;
    if (g.fixture({run,wide},top,{mid,0,0}) || g.mesh.loose) return;
    const Mat slab=laid(Cover::Cast,0xc2c1b8,.7f,.12f),core=laid(Cover::Cast,0x9c9a90,.8f,.1f);
    for (float s:{-1.f,1.f}) sheet(g,{mid,s*.4f,top*.5f},{0,s,0},run,top,core,{run/4,top/4},.75f);
    for (int k=0;k<floors;++k) {
        const float z=k*storey;
        if (k) g.box({mid,0,z-.15f},{run,wide,.3f},slab);
        for (float s:{-1.f,1.f}) {
            g.box({mid,s*(.5f*wide-.12f),z+.5f},{run,.24f,1},slab);
            sheet(g,{mid,s*.46f,z+storey-.55f},{0,s,0},run,.2f,lit(k%2 ? 0xd3e8ff : 0xffe2b0,3.4f));
            if (detail==2) continue;
            for (int i=0;i<int(run/stall);++i) {
                const unsigned seed=mixBits(unsigned(i*31+k*7)+(s>0 ? 900u : 0u));
                if (seed%5<2) continue;
                const RGB paint=Paints[(seed>>8)%std::size(Paints)];
                const V3 p{1+stall*(i+.5f),s*(.5f*wide-3.1f),z};
                trafficShell(g.local(p,s*Pi*.5f),{.id=int(seed%997)+1,.color=paint,.style=seed&16 ? 3 : 0},detail ? 3 : 2);
            }
        }
    }
    constexpr int bays=15;
    for (int i=0;i<=bays;++i) for (float s:{-1.f,1.f}) {
        const float x=1.3f+(run-.6f)*i/bays;
        g.box({x,s*(.5f*wide-.25f),top*.5f},{.6f,.6f,top},slab);
        if (detail<2 && i%3==1) lightPool(g.local({x,s*(.5f*wide+2.5f),0}),7,0xffe2b0,.6f,10);
    }
    for (float s:{-1.f,1.f}) {
        const float x=mid+s*(run*.5f+.05f);
        sheet(g,{x,0,top*.5f},{s,0,0},wide,top,{0x24566b,.55f,.1f,.05f,Surface::Concrete},{wide/4,top/4},.6f);
        words(g,{x+s*.06f,0,top*.66f},{s,0,0},"INLAND",2.6f,lit(0xfff1d4,3));
        words(g,{x+s*.06f,0,top*.40f},{s,0,0},"ECHO",2.6f,lit(0xfff1d4,3));
        sheet(g,{x+s*.05f,0,1.4f},{s,0,0},wide-2,.3f,Amber);
    }
}

// A rolling mill. A red hot strip runs the length of the hall, through one stand after the other.
void rollingMill(Geo g,float top,float half,float length,int detail) {
    constexpr float open=6.8f;
    constexpr int bays=10;
    const float run=length-2,mid=length*.5f,wide=2*half-1,bay=run/bays;
    if (g.fixture({run,wide},top,{mid,0,0}) || g.mesh.loose) return;
    const Mat cladding{0x55656b,.6f,.25f,.03f,Surface::Metal},brick=laid(Cover::OldBrick,0x7a4431,.85f,.2f),frame{0x2f6a5c,.5f,.3f,.12f},hot=lit(0xff5a1c,4.4f);
    hall(g,{mid,0,open},{run,wide,top-open},cladding,Iron,4,.4f);
    g.quad({1,.5f*wide,open},{1+run,.5f*wide,open},{1+run,-.5f*wide,open},{1,-.5f*wide,open},{0x2a1a14,.8f,0,.35f});
    for (float s:{-1.f,1.f}) {
        const float face=s*.5f*wide,y=face-s*2.4f;
        // The fire lights the wall behind the line.
        sheet(g,{mid,face-s*4.6f,open*.5f},{0,s,0},run,open,brick,{run/4,open/4},1.5f);
        deck(g,{mid,face-s*2.3f,.03f},{run,4.6f},{0x5a4034,.85f,0,.25f,Surface::Concrete},{run/4,1});
        g.box({mid,y,.62f},{run,1.9f,1.1f},Iron);
        g.box({mid,y,1.3f},{run,1.3f,.14f},hot);
        sheet(g,{mid,face+s*.05f,open+.25f},{0,s,0},run,.3f,Amber);
        sheet(g,{mid,face+s*.05f,top-1.5f},{0,s,0},run-4,1.2f,lit(0xffb981,.8f));
        for (int i=0;i<=bays;++i) g.box({1.4f+(run-.8f)*i/bays,face-s*.35f,open*.5f},{.8f,.7f,open},cladding);
        for (int i=0;i<bays;++i) {
            const float x=1+bay*(i+.5f);
            if (detail==2) {g.box({x,y,2.6f},{3,2.8f,5.2f},frame); continue;}
            for (float a:{-1.1f,1.1f}) g.box({x+a,y,2.5f},{.7f,2.8f,5},frame);
            g.box({x,y,4.8f},{3.1f,3,.9f},frame);
            for (float z:{1.95f,3.f}) g.tube({x,y-1.35f,z},{x,y+1.35f,z},.5f,steel(0xb9c0c4,.3f),detail ? 6 : 14);
            sheet(g,{x,y+s*1.42f,4.8f},{0,s,0},1.6f,.22f,Amber);
            if (i<bays-1) lightPool(g.local({x+.5f*bay,face+s*2.5f,0}),8,0xff7a35,.95f,10);
            if (!detail) for (float a=-.5f*bay+.6f;a<.5f*bay;a+=1.6f)
                if (std::abs(a)>1.8f) g.tube({x+a,y-1.05f,1.12f},{x+a,y+1.05f,1.12f},.13f,steel(0x8b9299,.4f),7);
        }
        words(g,{mid,face+s*.12f,9.6f},{0,s,0},"RIVET PRESS",2.2f,lit(0xffe2b8,2.6f));
    }
    for (float s:{-1.f,1.f}) {
        const float x=mid+s*(run*.5f+.05f);
        sheet(g,{x,0,open*.5f},{s,0,0},wide-1.4f,open,brick,{wide/4,open/4},.9f);
        words(g,{x+s*.06f,0,10.9f},{s,0,0},"RIVET",2.2f,lit(0xffe2b8,3));
        words(g,{x+s*.06f,0,8.4f},{s,0,0},"PRESS",2.2f,lit(0xff7a35,4));
    }
}

// A round-headed opening, seen from the side its normal points to.
void arch(Geo g,V3 foot,V3 n,float width,float height,Mat m,int steps) {
    const float r=width*.5f;
    const V3 middle=foot+Up*(height-r),across=cross(Up,n);
    sheet(g,foot+Up*((height-r)*.5f),n,width,height-r,m);
    const auto rim=[&](int i) {const V2 d=dir(Pi*i/steps)*r;return middle+across*d.x+Up*d.y;};
    for (int i=0;i<steps;++i) g.tri(middle,rim(i),rim(i+1),m);
}

// A long brick kiln with a fire in every chamber.
void brickKiln(Geo g,float top,float half,float length,int detail) {
    constexpr int bays=16;
    const float run=length-2,mid=length*.5f,wide=2*half-1,bay=run/bays;
    if (g.fixture({run,wide},top,{mid,0,0}) || g.mesh.loose) return;
    const Mat brick=laid(Cover::OldBrick,0x8f4d35,.85f,.05f),rim{0x55291d,.85f,0,.12f,Surface::Concrete};
    hall(g,{mid,0,0},{run,wide,top},brick,Iron,3,.7f);
    const int steps=detail==2 ? 3 : detail ? 5 : 10;
    for (float s:{-1.f,1.f}) {
        const float y=s*wide*.5f;
        const V3 n{0,s,0};
        for (float z:{5.45f,top-.25f}) g.box({mid,y+s*.1f,z},{run,.5f,.3f},rim);
        for (int i=0;i<bays;++i) {
            const float x=1+bay*(i+.5f);
            const unsigned seed=mixBits(unsigned(i*13)+(s>0 ? 5u : 90u));
            // Some chambers are cold, open for the next load.
            const bool cold=seed%4==0;
            arch(g,{x,y+s*.04f,0},n,5.4f,5.1f,rim,steps);
            arch(g,{x,y+s*.08f,0},n,4.2f,4.4f,cold ? Mat{0x20120d,.9f,0,.05f} : lit(seed&32 ? 0xff7a24 : 0xff9a3c,1.4f+.5f*float(seed>>8&3)),steps);
            if (detail<2) lightPool(g.local({x,y+s*2.6f,0}),cold ? 4.f : 7.f,0xff8a3c,cold ? .3f : .9f,10);
            // Fresh bricks on their pallets.
            if (!detail && seed&64) for (int k=0;k<2;++k)
                g.box({x-.8f+1.6f*k,y+s*2.4f,.75f},{1.3f,1.1f,1.3f},{tint(0xb5603c,.8f+.15f*k),.85f,0,.12f,Surface::Concrete});
        }
        words(g,{mid,y+s*.12f,6.3f},n,"CLAY SLIP",1.3f,lit(0xffe2b8,2.6f));
    }
    for (float s:{-1.f,1.f}) {
        const float x=mid+s*(run*.5f+.04f);
        for (float y:{-5.f,5.f}) {
            arch(g,{x,y,0},{s,0,0},6.6f,5.1f,rim,steps);
            arch(g,{x+s*.04f,y,0},{s,0,0},5.4f,4.4f,lit(0xff7a24,1.8f),steps);
        }
        words(g,{x+s*.1f,0,6.3f},{s,0,0},"CLAY SLIP",1.6f,lit(0xffe2b8,3));
    }
}

// The night buses sleep nose out below the deck, one to a bay.
void busDepot(Geo g,float top,float half,float length,int detail) {
    constexpr int bays=22;
    const float run=length-2,mid=length*.5f,wide=2*half-1,bay=run/bays;
    if (g.fixture({run,wide},top,{mid,0,0}) || g.mesh.loose) return;
    const Mat wall=laid(Cover::Plaster,0xb8b2a2,.8f,.1f),frame{0x1f5a55,.5f,.25f,.08f,Surface::Metal};
    for (float s:{-1.f,1.f}) {
        const float face=s*.5f*wide;
        const V3 n{0,s,0};
        sheet(g,{mid,s*.3f,top*.5f},n,run,top,wall,{run/4,top/4},1.1f);
        g.box({mid,face-s*.3f,top-.75f},{run,.6f,1.5f},frame);
        sheet(g,{mid,face-s*.8f,top-1.65f},n,run,.18f,Cool);
        words(g,{mid,face+s*.04f,top-.75f},n,"TICKET PUNCH",1.1f,lit(0xfff1d4,3));
        for (int i=0;i<=bays;i+=2) g.box({1+bay*i,face-s*.35f,.5f*top},{.5f,.7f,top},frame);
        for (int i=0;i<bays;++i) {
            const float x=1+bay*(i+.5f);
            const unsigned seed=mixBits(unsigned(i*13)+(s>0 ? 5u : 90u));
            if (detail<2 && i%2) lightPool(g.local({x,face+s*2.5f,0}),6,0xffe6bd,.6f,10);
            if (seed%6==0) continue; // Out on the night line.
            nightBus(g.local({x,face-s*1.1f,0},s*Pi*.5f),seed,detail);
        }
    }
    for (float s:{-1.f,1.f}) {
        const float x=mid+s*(run*.5f+.04f);
        sheet(g,{x,0,top*.5f},{s,0,0},wide,top,frame,{wide/4,top/4},.6f);
        words(g,{x+s*.05f,0,4.9f},{s,0,0},"TICKET",2.2f,lit(0xfff1d4,3));
        words(g,{x+s*.05f,0,2.4f},{s,0,0},"PUNCH",2.2f,lit(0xffb83a,3.4f));
    }
}

// Computers that pass on every call. The fans on their roof breathe below the deck.
void relayHall(Geo g,float top,float half,float length,int detail) {
    const Lot lot{{{},{length-2,2*half-1.4f},0,top+.08f}};
    racks(g.local({.5f*length,0,0}),lot,detail);
    if (g.mesh.fixturesOnly()) return;
    for (float s:{-1.f,1.f}) solidBox(g,{.5f*length+s*(.5f*length-1.5f),0,top-.85f},{1,2*half-3,1.7f},Cement);
    boards(g,top-1.8f,half-.2f,.5f*length,"FLINT RELAY",0x9ffcff);
}

// Round pressure tanks shoulder to shoulder. The deck rests on their domes.
constexpr int TankRow=7;
void pressureTank(Geo g,float top,int k,int detail) {
    Lot lot{{{},{20.6f,20.6f},0,top-1.28f}};
    lot.seed=unsigned(k)*21u+1;
    tank(g,lot,detail);
}

// Two night trains wait at a platform in the woods where their line ends. Columns on the platform carry the deck.
void sleeperPlatform(Geo g,float top,float half,float length,int detail) {
    const Mat paving{0xb0aea4,.75f,0,.22f,Surface::Concrete},blind=lit(0xffd59a,1.9f);
    constexpr float car=19;
    const int cars=int(length/car);
    const float run=cars*car,mid=.5f*length;
    // Platform with its columns, one lamp between each pair.
    solidBox(g,{mid,0,.5f},{length,4.6f,1},paving);
    for (int i=0;i<=int(length/9.5f);++i) solidBox(g,{.8f+(length-1.6f)*i/int(length/9.5f),0,.5f*(top+1)},{.7f,.7f,top-1},{0x39505a,.5f,.35f,.04f,Surface::Metal});
    // The station house closes the far end.
    solidBox(g,{length-.5f,0,.5f*top},{1,2*half-1,top},laid(Cover::Brick,0x7d3b2e,.8f,.08f));
    if (!g.mesh.fixturesOnly()) {
        for (float y:{-6.f,-2.f,2.f,6.f}) sheet(g,{length+.02f,y,3},{1,0,0},1.6f,2.6f,blind);
        boards(g,top,half,mid,"SLEEPER SPUR",0xffe2b8);
    }
    for (float s:{-1.f,1.f}) {
        const float y=s*5.2f;
        if (g.fixture({run-.6f,3.1f},4.2f,{mid,y,0}) || g.mesh.loose) continue;
        for (int i=0;i<cars;++i) {
            const float x=mid-.5f*run+car*(i+.5f);
            sleeperCoach(g.local({x,y,0}),unsigned(i*17+(s>0 ? 5 : 0)),detail);
        }
        // Her tail lamps look back at the ramp.
        for (float a:{-.95f,.95f}) g.box({mid-.5f*run+.32f,y+a,1.6f},{.12f,.3f,.3f},lit(0xff2a1c,6));
        if (detail==2) continue;
        for (float x=6;x<length-3;x+=9.5f) {
            g.box({x,s*1.9f,top-.35f},{5,.3f,.16f},Cool);
            lightPool(g.local({x,s*1.4f,1.f}),3.2f,0xffe6bd,.8f,10);
            lightPool(g.local({x,s*9,0}),6,0xffe6bd,.6f,10);
        }
        g.box({length-3,y,1},{.6f,2.6f,.5f},{0xb4372c,.6f,.1f,.1f});
        if (!detail) for (float r:{-.72f,.72f}) deck(g,{mid-20,y+r,.06f},{length+40,.09f},steel(0x9aa3aa,.35f));
    }
}

// Goods wagons wait on three tracks below a steel roof. The roof crosses the avenue between them as a bridge.
void wagonShed(Geo g,const City& city,float top,float half,int detail) {
    constexpr float from=57.2f,until=82.8f; // Clear of the avenue and its walks.
    const Mat steelwork{0x2f6a5c,.5f,.3f,.08f,Surface::Metal};
    for (auto [start,bay,bays]:{std::tuple{1.2f,14.f,4},std::tuple{until,13.f,2}}) {
        const float run=bay*bays,mid=start+.5f*run;
        for (int i=0;i<=bays;++i) {
            const float x=start+bay*i;
            for (float y:{.6f-half,-2.7f,2.7f,half-.6f}) solidBox(g,{x,y,.5f*top},{.7f,.7f,top},steelwork);
            if (!g.mesh.fixturesOnly()) g.box({x,0,top-.45f},{.6f,2*half-.8f,.9f},steelwork);
        }
        Lot lot{{{},{2*half-1.8f,run+2.7f},0,4}};
        lot.seed=32;
        wagons(g.local({mid,0,0},Pi*.5f),city,lot,detail);
        if (g.mesh.fixturesOnly()) continue;
        for (float s:{-1.f,1.f}) {
            g.box({mid,s*2.7f,top-.2f},{run-2,.3f,.16f},Cool);
            if (detail<2) for (int i=0;i<bays;++i) lightPool(g.local({start+bay*(i+.5f),s*(half+1),0}),9,0xdfeaff,.8f,10);
        }
    }
    if (g.mesh.fixturesOnly()) return;
    // A truss on both sides carries it over the traffic.
    constexpr float step=(until-from)/6;
    for (float s:{-1.f,1.f}) {
        const float y=s*(half-.5f),z=top-1.5f;
        g.beam({from,y,z},{until,y,z},.4f,.4f,steelwork);
        for (int i=0;i<6 && detail<2;++i) {
            const float x=from+step*i;
            g.beam({x,y,i%2 ? top-.2f : z},{x+step,y,i%2 ? z : top-.2f},.3f,.3f,steelwork);
        }
    }
    boards(g,top+.7f,half,.5f*(from+until),"STATION FREIGHT",0x9ff0d8);
}

// Two rows of grain bins, one letter of the mill's name on each. The street passes between them.
void grainMill(Geo g,float top,float half,int detail) {
    constexpr float pitch=6.7f,r=3.25f;
    constexpr std::string_view name="MILLRACE";
    const Mat shell=laid(Cover::Cast,0xcdb68c,.7f,.05f),band{0x7d3b2e,.7f,0,.1f,Surface::Concrete};
    const int sides=detail==2 ? 8 : detail ? 14 : 24;
    for (auto [from,count]:{std::pair{.1f,2},std::pair{29.f,12}}) {
        const float run=pitch*count,mid=from+.5f*run;
        if (g.fixture({run,4*r},top,{mid,0,0}) || g.mesh.loose) continue;
        g.box({mid,0,.5f*top},{run-.4f,4,top},band);
        for (int i=0;i<count;++i) for (float s:{-1.f,1.f}) {
            const V3 p{from+pitch*(i+.5f),s*(half-r-.1f),0};
            g.tube(p,p+Up*top,r,shell,sides,false);
            wash(g,sides+1,.9f);
            g.tube(p,p+Up*1.1f,r+.06f,band,sides,false);
            // Lamps in the grooves between the bins.
            if (i) g.box({from+pitch*i,s*(half-2.1f),.5f*top},{.16f,.2f,top-1.2f},Amber);
            if (detail<2) lightPool(g.local({p.x,s*(half+1.5f),0}),7,0xffc98a,.8f,10);
            const int k=s>0 ? i-2 : count-3-i;
            if (count<12 || k<0 || k>=int(name.size())) continue;
            words(g,p+V3{0,s*(r+.12f),.56f*top},{0,s,0},name.substr(k,1),3.4f,lit(0xfff0cf,3));
        }
    }
    if (!g.mesh.fixturesOnly()) boards(g,top,half,20,name,0xffd9a0);
}

// The ballast store. Loose stone in seven open bays, and the belt that fills them under the roof.
void ballastStore(Geo g,float top,float half,float length,int detail) {
    constexpr int bays=7;
    constexpr std::string_view goods[]{"BASALT","GRANITE","SAND","","LIMESTONE","FLINT","SLATE"};
    constexpr RGB stones[]{0x3a3f45,0x8a5a4c,0xb0935f,0x6d7378,0xd9dcda,0x57514a,0x46586a};
    const float bay=(length-2)/bays;
    for (int i=0;i<=bays;++i) solidBox(g,{1.2f+bay*i,0,.5f*top},{.9f,2*half-1,top},Cement);
    for (int i=0;i<bays;++i) {
        const float x=1.2f+bay*(i+.5f);
        const Mat stone{stones[i],.85f,0,.12f,Surface::Rock};
        if (g.fixture({bay-1,2*half-3},3.6f,{x,0,0}) || g.mesh.loose) continue;
        ridge(g.local({x,0,0}),{.5f*bay-.7f,half-.8f},4.9f,stone,unsigned(i)*37+5,detail);
        g.cone({x,0,top-1.5f},{x,0,4.6f},.3f,.9f,stone,6,false);
        for (float s:{-1.f,1.f}) {
            g.box({x,s*(half-2),top-.14f},{bay-3,.3f,.16f},lit(0xffe6bd,5));
            if (detail<2) lightPool(g.local({x,s*(half+1),0}),9,0xffd9a6,.9f,10);
            if (!goods[i].empty()) words(g,{x,s*(half-.17f),top-.75f},{0,s,0},goods[i],1,lit(0xfff0d2,2));
        }
    }
    if (g.mesh.fixturesOnly()) return;
    belt(g,{1.7f,0,top-.9f},{length-1,0,top-.9f},detail);
    for (float s:{-1.f,1.f}) g.box({.5f*length,s*(half-.45f),top-.7f},{length-.2f,.5f,1.4f},Iron);
    boards(g,top,half,.5f*length,"BALLAST CUT",0x8fd8ff);
}

// Where the sites go: theme by theme, large pieces first.
constexpr LandUse Boxes[]{
    {Works::Terminal,{50.4f,21.7f},17.6f,70},{Works::Stacks,{50.4f,15.4f},13.1f,100},{Works::Stacks,{25.2f,12.8f},10.5f,100},
    {Works::Trailers,{19,31.2f},4.2f,100},{Works::Stacks,{12.6f,10.3f},7.9f,100},{Works::Bays,{25.2f,12.8f},.1f,100},{Works::Bays,{12.6f,6.4f},.1f,100}};
constexpr LandUse Fuel[]{
    {Works::Tank,{30,30},15,75},{Works::Sphere,{20,20},20,60},{Works::Tank,{20,20},12,100},{Works::Silos,{14,36},28,50},
    {Works::Trailers,{19,23.4f},4.2f,60},{Works::Tank,{12,12},9,100}};
constexpr LandUse Bulk[]{
    {Works::Heap,{24,62},11,70},{Works::Shed,{34,54},13,60},{Works::Silos,{15,45},32,70},{Works::Heap,{20,34},8.5f,100},
    {Works::Shed,{24,33},10,80},{Works::Trailers,{19,23.4f},4.2f,100},{Works::Stacks,{12.6f,10.3f},5.3f,100}};
constexpr LandUse Salvage[]{
    {Works::Shed,{36,64},14,45},{Works::Scrap,{34,30},10,80},{Works::Heap,{20,40},8.5f,60},{Works::Scrap,{26,22},8,100},
    {Works::Shed,{20,28},9,70},{Works::Trailers,{19,19.5f},4.2f,100},{Works::Stacks,{12.6f,7.7f},5.3f,100}};
constexpr LandUse Power[]{
    {Works::Panels,{36,60},3.4f,70},{Works::Substation,{30,36},11,45},{Works::Panels,{25.5f,36},3.4f,100},{Works::Glasshouse,{27,48},7,80},
    {Works::Panels,{15,24},3.4f,100},{Works::Tank,{12,12},9,60}};
constexpr LandUse Research[]{
    {Works::Racks,{28,52},12,50},{Works::Dish,{26,26},25,45},{Works::Glasshouse,{27,36},7,45},{Works::Racks,{18,33},9.5f,60},
    {Works::Substation,{26,30},11,25},{Works::Panels,{25.5f,24},3.4f,40},{Works::Dish,{16,16},16,50}};
constexpr LandUse Depot[]{
    {Works::Shed,{36,64},13,60},{Works::Wagons,{16.2f,71},4.2f,70},{Works::Shed,{26,44},11,80},{Works::Trailers,{19,39},4.2f,70},
    {Works::Stacks,{25.2f,12.8f},7.9f,100},{Works::Trailers,{19,19.5f},4.2f,100},{Works::Stacks,{12.6f,7.7f},5.3f,100}};
// Nothing taller than a truck, for the ground under the decks and the open views across the island.
constexpr LandUse Low[]{
    {Works::Cars,{49.8f,55},1.6f,80},{Works::Trailers,{19,46.8f},4.2f,100},{Works::Panels,{25.5f,36},3.4f,60},{Works::Cars,{16.6f,33},1.6f,100},
    {Works::Trailers,{19,19.5f},4.2f,100},{Works::Stacks,{12.6f,10.3f},2.7f,100},{Works::Stacks,{12.6f,5.2f},2.7f,100},
    {Works::Bays,{37.8f,16},.1f,100},{Works::Bays,{12.6f,16},.1f,100},{Works::Bays,{12.6f,6.4f},.1f,100}};
// The quay by the garage: new cars off the ship, trailers and marked bays, low enough for the view of the bridge.
constexpr LandUse Wharf[]{
    {Works::Cars,{49.8f,55},1.6f,70},{Works::Trailers,{19,31.2f},4.2f,60},{Works::Cars,{33.2f,33},1.6f,80},{Works::Trailers,{19,19.5f},4.2f,60},
    {Works::Cars,{16.6f,22},1.6f,100},{Works::Stacks,{12.6f,10.3f},2.7f,100},{Works::Bays,{37.8f,16},.1f,100},{Works::Bays,{12.6f,16},.1f,100},
    {Works::Bays,{12.6f,6.4f},.1f,100}};

constexpr LandArea Areas[]{
    // Breakwater: boxes in the north-west, the shipyard's shops in the north-east, liquids and bulk in the south.
    {{-256,1050},{-40,1250},Boxes,0},{{42,1040},{258,1250},Depot,Pi*.5f},{{-256,1450},{-40,1660},Fuel,0},{{38,1450},{258,1660},Bulk,0},
    {{-376,1740},{232,1806},Boxes,0},{{-392,900},{330,936},Boxes,0},{{338,1050},{408,1730},Boxes,Pi*.5f},{{-394,1120},{-342,1740},Boxes,Pi*.5f},
    {{-394,1252},{408,1448},Low,0},
    // The Kiln coast: tanks, salvage yards and sidings, then the power station's own shore.
    {{2404,1290},{2692,1500},Bulk,0},{{2404,1500},{2692,2150},Fuel,0},{{2704,1270},{2884,2170},Salvage,0},
    {{2920,1880},{3192,2424},Power,0},{{2980,980},{3192,1380},Depot,0},{{2920,1380},{3192,1880},Bulk,0},
    {{2104,620},{2884,1290},Depot,Pi*.5f},{{2920,560},{3192,980},Power,0},
    {{1780,2210},{2920,2424},Depot,0},{{1290,1760},{2330,2230},Salvage,0},{{700,1030},{1500,1740},Bulk,0},{{1500,1030},{2404,1760},Fuel,0},
    {{2104,1760},{2404,2190},Bulk,0},
    // Helix: halls of computers, antennas and lit greenhouses among the towers.
    {{2104,-640},{2404,-220},Research,0},{{2440,-600},{2884,70},Research,Pi*.5f},{{2104,-170},{2570,180},Research,0},{{2104,190},{2884,560},Research,0},
    {{1700,-170},{2090,150},Research,Pi*.5f},{{2920,-1000},{3192,560},Research,0},
    // The flat ground behind the eastern expressway, up to the hills.
    {{3202,-600},{3322,560},Research,0},{{3202,560},{3322,2424},Power,0},
    // Between the belt road and the western edge.
    {{-3196,-374},{-3088,64},Depot,Pi*.5f},{{-3196,590},{-3092,1160},Power,0},
    {{-1180,1120},{-800,1310},Wharf,0},{{-1480,1290},{-800,1384},Wharf,0}};

// The landmarks stand by hand.
struct Place {Works works; V2 p,size; float height,yaw;};
constexpr Place places[]{
    {Works::Slipway,{140,1150},{94,166},66,0},
    {Works::Crane,{-330,1790},{23,33},55,0},{Works::Crane,{-250,1790},{23,33},55,0},{Works::Crane,{-170,1790},{23,33},55,0},
    {Works::Crane,{-90,1790},{23,33},55,0},{Works::Crane,{70,1790},{23,33},55,0},{Works::Crane,{150,1790},{23,33},55,0},
    {Works::Turbines,{3040,1480},{46,104},30,0},{Works::Chimney,{3088,1450},{12,12},118,0},{Works::Chimney,{3088,1510},{12,12},118,0},
    {Works::Cooling,{3150,1440},{66,66},82,0},{Works::Cooling,{3150,1525},{66,66},82,0},
    {Works::Heap,{3110,1610},{34,70},14,Pi*.5f},{Works::Substation,{3040,1400},{30,36},11,0},
    {Works::Chimney,{1150,1380},{12,12},52,0}}; // Clay Slip's kiln.

} // namespace

void eastsideLots(const OpenLand& land) {
    // A fast car flies far. Keep the whole line behind each lip open here, and the way in from the street.
    for (const Jump& jump:Jumps) {
        constexpr float beyond=700;
        if (jump.toe.x<-640) continue;
        land.keep({{jump.at(.5f*(beyond-jump.runup)).xy(),Shelf},{beyond+jump.runup+30,jump.width+12},heading(jump.direction)});
        const V2 way=jump.start().xy()-jump.entrance;
        land.keep({{jump.entrance+way*.5f,Shelf},{len(way),12},heading(way)});
    }
    // The landmarks first, before anything can take their place.
    for (const Place& p:places) land.site({p.works,p.size,p.height,100},p.p,p.yaw,6);
    for (const LandArea& area:Areas) land.fill(area);
    // Homes, courts and woods take the rest, on the same grid of lanes as in the west.
    for (float y=-2690-2*84;y<2420;y+=84) for (float x=-600;x<3322;x+=104) {
        const V2 lo{x+3.75f,std::max(y+3.75f,-2811.f)},hi{std::min(x+104,3326.f)-3.75f,std::min(y+84,2421.f)-3.75f};
        if (zoneAt((lo+hi)*.5f)!=Zone::Breakwater) settle(land,lo,hi);
    }
}

void eastsideMotion(Mesh& out,const City& city,V3 observer,double time,int detail,float daylight) {
    for (const Place& p:places) {
        if (p.works==Works::Cooling) steamColumn({out},{p.p,Shelf+p.height-6},observer,time,17,120,detail ? 9 : 18,.5f,daylight);
        if (p.works==Works::Chimney) steamColumn({out},{p.p,Shelf+p.height},observer,time*1.5,2.6f,80,detail ? 8 : 16,.5f,daylight);
    }
    // The yard cranes all work on the island.
    constexpr float range=620;
    if (std::abs(observer.x)>range+410 || std::abs(observer.y-1360)>range+470) return;
    for (int y=cellCoord(observer.y-range);y<=cellCoord(observer.y+range);++y) for (int x=cellCoord(observer.x-range);x<=cellCoord(observer.x+range);++x) {
        const auto cell=city.cells.find(cellKey(x,y));
        if (cell==city.cells.end()) continue;
        for (const Lot& lot:cell->second.yards) {
            if (lot.use!=Lot::Use::Works || static_cast<Works>(lot.variant)!=Works::Terminal) continue;
            const bool close=len2(lot.base.xy()-observer.xy())<150*150;
            trolley({out,pose(lot.base+V3{dir(lot.yaw)*craneBay(lot),0},lot.yaw)},lot.size.y-1.6f,lot.height-1,lot.seed,time,close && !detail ? 0 : 1);
        }
    }
    const Jump& piles=Jumps[13];
    trolley({out,pose({piles.at(piles.length+piles.landing.from+PileCrane).xy(),Shelf},heading(piles.direction))},piles.landing.width+9,34,4,time,detail);
}

float eastLanding(Geo g,const City& city,const Cell& cell,const Jump& j,int detail) {
    const Landing& to=j.landing;
    const float near=j.length+to.from,half=.5f*to.width,top=to.z-j.toe.z-Landing::slab;
    // A piece belongs to the tile under its middle.
    const auto mine=[&](float x) {
        const V2 p=j.at(near+x).xy();
        return cellCoord(p.x)==cell.x && cellCoord(p.y)==cell.y;
    };
    Geo place=g.local({near,0,0});
    switch (to.style) {
        case 10:
            if (mine(76)) ferry(place,top,half,"GAUGE RUN",detail);
            return near+150;
        case 11: {
            // Boxes to the slab, and fewer of them down the slope.
            float x=.5f*BoxBay;
            for (int k=0;;++k,x+=BoxBay) {
                float z,slope;
                if (!j.deck(near+x+.5f*BoxBay,z,slope)) break;
                const int high=int((z-j.toe.z-Landing::slab+.1f)/BoxHeight);
                if (high<1) break;
                // The deck crosses the motorway on its own.
                const auto clear=[&](float at) {
                    const Hit road=city.sample({j.at(near+at).xy(),16});
                    return !road.valid() || road.distance>city.roads[road.road].edgeRadius()+1.5f;
                };
                if (!mine(x) || !clear(x-.5f*BoxBay) || !clear(x) || !clear(x+.5f*BoxBay)) continue;
                Lot box{{{},{BoxBay,to.width},0,high*BoxHeight+.01f}};
                box.seed=mixBits(unsigned(k)+17);
                stacks(place.local({x,0,0}),box,to.width-1.5f,detail,true);
            }
            if (mine(PileCrane)) yardCrane(place.local({PileCrane,0,0}),to.width+9,34,4,detail);
            return near+x;
        }
        case 12: if (mine(.5f*to.length)) freightHall(place,top,half,to.length,detail); break;
        case 13: if (mine(.5f*to.length)) boatPens(place,top,half,to.length,detail); break;
        case 14: if (mine(.5f*to.length)) printWorks(place,top,half,to.length,detail); break;
        case 15: if (mine(.5f*to.length)) carPark(place,top,half,to.length,detail); break;
        case 16: if (mine(.5f*to.length)) rollingMill(place,top,half,to.length,detail); break;
        case 17: if (mine(.5f*to.length)) relayHall(place,top,half,to.length,detail); break;
        case 18:
            for (int k=0;k<TankRow;++k) if (const float x=to.length*(k+.5f)/TankRow; mine(x)) pressureTank(place.local({x,0,0}),top,k,detail);
            if (mine(.5f*to.length)) boards(place,top,half,.5f*to.length,"PRESSURE LOCK",0x9fe9ff);
            break;
        case 19: if (mine(.5f*to.length)) sleeperPlatform(place,top,half,to.length,detail); break;
        case 20: if (mine(.5f*to.length)) brickKiln(place,top,half,to.length,detail); break;
        case 21: if (mine(.5f*to.length)) busDepot(place,top,half,to.length,detail); break;
        case 22: if (mine(.5f*to.length)) wagonShed(place,city,top,half,detail); break;
        case 23: if (mine(.5f*to.length)) grainMill(place,top,half,detail); break;
        case 24: if (mine(.5f*to.length)) ballastStore(place,top,half,to.length,detail); break;
    }
    return near+to.length;
}

void worksGeometry(Tile& out,const City& city,const Lot& lot,int detail) {
    Geo g{out.mesh,pose(lot.base,lot.yaw)};
    const auto works=static_cast<Works>(lot.variant);
    if (!out.mesh.fixturesOnly() && works!=Works::Bays && works!=Works::Crane) {
        const bool rough=works==Works::Substation || works==Works::Heap || works==Works::Scrap || works==Works::Wagons;
        const Mat meadow{0x4a5c37,.95f,0,0,Surface::Rock},gravel{0x5a5349,.95f,0,0,Surface::Rock},slab{0x70767a,.66f,0,0,Surface::Concrete};
        groundPatch(g,city,{},lot.size,works==Works::Panels ? meadow : rough ? gravel : slab,4);
    }
    if (works!=Works::Bays && works!=Works::Crane && works<Works::Racks) edging(g,lot,lot.height>=5 && works<Works::Panels,detail);
    switch (works) {
        case Works::Stacks: stacks(g,lot,lot.size.y,detail); break;
        case Works::Terminal: {
            // The crane lifts one box over the highest stack.
            Lot block=lot;
            block.height-=7;
            stacks(g,block,lot.size.y-6.3f,detail);
            yardCrane(g.local({craneBay(lot),0,0}),lot.size.y-1.6f,lot.height-1,lot.seed,detail);
            break;
        }
        case Works::Trailers: trailers(g,lot,detail); break;
        case Works::Cars: newCars(g,city,lot,detail); break;
        case Works::Shed: shed(g,lot,detail); break;
        case Works::Tank: tank(g,lot,detail); break;
        case Works::Sphere: sphere(g,lot,detail); break;
        case Works::Silos: silos(g,lot,detail); break;
        case Works::Heap: heap(g,lot,detail); break;
        case Works::Scrap: scrap(g,lot,detail); break;
        case Works::Panels: panels(g,lot,detail); break;
        case Works::Glasshouse: glasshouse(g,lot,detail); break;
        case Works::Substation: substation(g,lot,detail); break;
        case Works::Turbines: turbines(g,lot,detail); break;
        case Works::Chimney: chimney(g,lot,detail); break;
        case Works::Cooling: cooling(g,lot,detail); break;
        case Works::Wagons: wagons(g,city,lot,detail); break;
        case Works::Crane: quayCrane(g,1+int(lot.seed%2)*-2,detail); break;
        case Works::Slipway: slipway(g,lot,detail); break;
        case Works::Racks: racks(g,lot,detail); break;
        case Works::Dish: dish(g,lot,detail); break;
        case Works::Bays: bays(g,lot,detail); break;
    }
}
} // namespace night

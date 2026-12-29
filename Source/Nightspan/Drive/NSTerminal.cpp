#include "NSMesh.h"
#include "NSSkyport.h"

// The Skyport terminal. Forty equal bays share one roof curve, so any cell can draw its own bays
// and the seams still meet. Bay coordinates run east (+x), into the building (+y) and up from the paving.
namespace night {
namespace {
using namespace skyport;

constexpr int BayCount=40;
constexpr float BayWidth=2*Terminal.half.x/BayCount, Half=.5f*BayWidth;
constexpr float Front=Terminal.center.y-Terminal.half.y, Depth=2*Terminal.half.y;
constexpr float Level=Departures.z-Shelf; // Upper floor above the paving.
constexpr float Kerbside=Departures.y+Departures.halfWidth-Front; // Edge of the upper road, seen from the glass.
constexpr float Shops=40, Gallery=Level+6.2f;
constexpr float NorthLean=2.6f, SouthLean=1.4f;
constexpr std::array<int,2> Passages{7,32}; // Open lanes under the building, from arrivals to the apron.
constexpr float PassageHalf=7.2f, PassageHeight=5.3f;

constexpr Mat shellWhite{0xc6cfd3,.36f,.42f,0,Surface::Metal};
constexpr Mat frame=steel(0x8d9ba3,.31f), dark=steel(0x26323b,.42f);
constexpr Mat timber{0xc99b66,.58f,0,.16f}, stone{0x9da3a5,.42f,0,.05f,Surface::Concrete};
constexpr Mat terrazzo{0xb3aea4,.19f,0,.34f,Surface::Concrete};
constexpr Mat belt=rubber(0x15181c);
constexpr Mat warm=lit(0xffd7a0,3.1f), cool=lit(0xc4ecff,2.6f), edgeLine=lit(0x74e4ff,5.2f);
constexpr Mat pane{0x5f8494,1,0,.17f,Surface::Shade};
constexpr V3 North{-1,0,0}, South{1,0,0}; // Reading directions on a wall that faces that way.

bool passage(int k) {return k==Passages[0] || k==Passages[1];}

// One long wing. It is highest at the middle doors, and its lip sweeps back towards both ends.
struct Roof {
    static constexpr float overhang=14;
    static float sweep(float x) {
        const float e=(x-Terminal.center.x)/(Terminal.half.x+overhang);
        return 1-e*e;
    }
    static float wave(float x) {return 1.3f*std::cos(Tau*(x-Terminal.center.x)/(8*BayWidth));}
    static float lip(float x) {return lerp(-17.f,-39.f,std::sqrt(std::max(0.f,sweep(x))));}
    static constexpr float eave=79, crest=.45f;
    static float height(float x,float y,bool under) {
        const float t=sat((y-lip(x))/(eave-lip(x))), s=sweep(x), w=wave(x);
        const float top=lerp(21.5f,35.f,s)+w;
        const float edge=t<crest ? lerp(17.6f,23.4f,s)+1.4f*w : lerp(16.4f,18.6f,s)+.4f*w;
        const float arc=t<crest ? std::sin(.5f*Pi*t/crest) : std::cos(.5f*Pi*(t-crest)/(1-crest));
        const float depth=.42f+1.25f*std::sin(Pi*t);
        return lerp(edge,top,arc)-(under ? depth : 0.f);
    }
    static V3 at(float x,float t,bool under) {
        const float y=lerp(lip(x),eave,t);
        return {x,y,height(x,y,under)};
    }
};

// World east coordinates with bay heights, so neighbours share every edge vertex.
void vault(Geo g,float a,float b,int nu,int nv,bool under,Mat finish) {
    const auto base=std::uint32_t(g.mesh.vertices.size());
    for (int i=0;i<=nu;++i) for (int j=0;j<=nv;++j) {
        const float x=lerp(a,b,float(i)/nu),t=float(j)/nv;
        const V3 p=Roof::at(x,t,under);
        const V3 du=Roof::at(x+.2f,t,under)-Roof::at(x-.2f,t,under);
        const V3 dv=Roof::at(x,std::min(1.f,t+.004f),under)-Roof::at(x,std::max(0.f,t-.004f),under);
        const V3 n=cross(du,dv);
        g.vertex(p,under ? -n : n,{x*.5f,p.y*.5f},finish);
        if (!i || !j) continue;
        const auto v=base+std::uint32_t(i*(nv+1)+j),w=v-std::uint32_t(nv+1);
        if (under) {
            g.face(w-1,v,v-1);
            g.face(w-1,w,v);
        } else {
            g.face(w-1,v-1,v);
            g.face(w-1,v,w);
        }
    }
}

// A band that follows the roof from lip to eave at one station.
void roofStrip(Geo g,float x,float half,float from,float to,int n,bool under,float lift,Mat finish) {
    for (int i=0;i<n;++i) {
        const V3 a=Roof::at(x,lerp(from,to,float(i)/n),under)+Up*lift;
        const V3 b=Roof::at(x,lerp(from,to,float(i+1)/n),under)+Up*lift;
        const V3 w{half,0,0};
        if (under) g.quad(a+w,a-w,b-w,b+w,finish);
        else g.quad(a-w,a+w,b+w,b-w,finish);
    }
}

void roof(Geo g,int k,float x,int detail) {
    const float a=x-Half-(k==0 ? Roof::overhang : 0),b=x+Half+(k==BayCount-1 ? Roof::overhang : 0);
    const int nu=detail==0 ? 4 : detail==1 ? 2 : 1,nv=detail==0 ? 18 : detail==1 ? 9 : 5;
    vault(g,a,b,nu,nv,false,shellWhite);
    vault(g,a,b,nu,nv,true,timber);
    // Fascia. A lit edge draws the whole sweep at night, from the road and from the city.
    for (int i=0;i<nu;++i) for (float t:{0.f,1.f}) {
        const float u=lerp(a,b,float(t>0 ? i+1 : i)/nu),v=lerp(a,b,float(t>0 ? i : i+1)/nu);
        const V3 p=Roof::at(u,t,true),q=Roof::at(v,t,true),r=Roof::at(v,t,false),s=Roof::at(u,t,false);
        g.quad(q,p,s,r,detail==2 ? edgeLine : frame);
        if (detail==2) continue;
        const V3 out{0,t>0 ? .03f : -.03f,0};
        g.quad(lerp(q,r,.34f)+out,lerp(p,s,.34f)+out,lerp(p,s,.66f)+out,lerp(q,r,.66f)+out,edgeLine);
    }
    for (float end:{-1.f,1.f}) {
        if (k!=(end<0 ? 0 : BayCount-1)) continue;
        const float u=end<0 ? a : b;
        for (int j=0;j<nv;++j) {
            const float t=float(end<0 ? j : j+1)/nv,w=float(end<0 ? j+1 : j)/nv;
            g.quad(Roof::at(u,w,true),Roof::at(u,t,true),Roof::at(u,t,false),Roof::at(u,w,false),
                   detail==2 ? edgeLine : frame);
        }
    }
    // Rooflights over the ribs let the hall glow through the top.
    roofStrip(g,x,detail==2 ? 1.1f : .8f,.16f,.86f,detail==0 ? 12 : detail==1 ? 6 : 3,false,.06f,lit(0xffe3ba,.62f));
    if (detail==2) return;
    const int n=detail ? 6 : 14;
    for (float s:{-.5f,.5f}) roofStrip(g,x+s*Half,.17f,.015f,.985f,n,true,-.05f,warm);
    if (detail) return;
    for (float s:{-.75f,-.25f,.25f,.75f}) roofStrip(g,x+s*Half,.06f,.01f,.99f,n,true,-.03f,dark);
    // The structural rib stands clear of the boards on every grid line.
    for (int i=0;i<n;++i) {
        const V3 p=Roof::at(x-Half,.01f+.98f*i/n,true)-Up*.26f,q=Roof::at(x-Half,.01f+.98f*(i+1)/n,true)-Up*.26f;
        g.beam(p,q,.42f,.62f,frame);
    }
}

// A trunk on the kerb line opens into four arms under the wing.
void tree(Geo g,float x,float y,float foot,int detail) {
    const float fork=foot+6.4f;
    const V3 base{x,y,foot},crown{x,y-.35f,fork};
    g.cone(base,crown,.52f,.36f,shellWhite,detail ? 6 : 14,false);
    for (float s:{-1.f,1.f}) for (float t:{-1.f,1.f}) {
        const float ex=x+s*4.6f,ey=y+(t<0 ? -7.4f : 5.2f);
        g.cone(crown-Up*.3f,{ex,ey,Roof::height(ex,ey,true)-.05f},.25f,.13f,shellWhite,detail ? 4 : 8,false);
    }
    if (detail) return;
    g.tube(crown-Up*.62f,crown+Up*.05f,.43f,dark,14);
    g.tube({x,y,foot+.02f},{x,y,foot+.34f},.72f,dark,14);
    g.tube({x,y,foot+.34f},{x,y,foot+.40f},.69f,edgeLine,14,false);
}

// Fins stand outside the panes. Panes only tint the hall behind them.
void curtain(Geo g,float x,float y,float lean,float sill,bool south,int detail) {
    const int n=detail ? 4 : 8;
    const float out=south ? 1.f : -1.f;
    auto head=[&](float u) {return Roof::height(u,y+out*lean,true);};
    for (int i=0;i<n;++i) {
        const float a=x-Half+BayWidth*i/n,b=x-Half+BayWidth*(i+1)/n;
        const V3 p{a,y,sill},q{b,y,sill},r{b,y+out*lean,head(b)},s{a,y+out*lean,head(a)};
        if (south) g.quad(q,p,s,r,pane);
        else g.quad(p,q,r,s,pane);
        if (!detail) {
            g.beam(p+V3{0,out*.16f,0},s+V3{0,out*.16f,0},.42f,.085f,frame);
            g.beam(p-V3{0,out*.34f,0},s-V3{0,out*.34f,0},.12f,.10f,dark);
        } else {
            const V3 w{.09f,0,0},o{0,out*.08f,0};
            g.quad(p-w+o,p+w+o,s+w+o,s-w+o,frame);
        }
    }
    const float low=std::min(head(x-Half),head(x+Half));
    const int rows=int((low-sill)/(detail ? 6.4f : 3.2f));
    for (int j=0;j<=rows;++j) {
        const float z=sill+j*(detail ? 6.4f : 3.2f),t=(z-sill)/(low-sill);
        const V3 p{x-Half,y+out*(lean*t+.05f),z},q=p+V3{BayWidth,0,0};
        if (detail) g.quad(p-Up*.05f,q-Up*.05f,q+Up*.05f,p+Up*.05f,frame);
        else g.beam(p,q,.13f,j ? .075f : .22f,frame);
    }
}

void crowd(Geo g,V3 low,V3 high,int count,unsigned seed,bool indoors=true) { // Outdoors a car can reach them.
    Rng rng{seed};
    for (int i=0;i<count;++i) {
        const V3 p{rng.range(low.x,high.x),rng.range(low.y,high.y),low.z};
        const float yaw=rng.range(0,Tau);
        if (!indoors) person(g.local(p,yaw),mixBits(seed+unsigned(i)*77));
        else traveller(g.local(p,yaw),mixBits(seed+unsigned(i)*77),true,true);
        if (rng.index(3)) continue;
        const Geo beside=g.local(p+V3{.7f,.5f,0},yaw+2.4f);
        if (!indoors) person(beside,mixBits(seed+unsigned(i)*77+9));
        else traveller(beside,mixBits(seed+unsigned(i)*77+9),true,true);
    }
}

void seats(Geo g,int count) {
    const float w=count*.62f;
    g.box({0,0,.32f},{.1f,w,.08f},frame);
    for (float s:{-1.f,1.f}) g.box({0,s*(w*.5f-.4f),.16f},{.5f,.07f,.32f},frame);
    for (int i=0;i<count;++i) {
        const float y=.62f*(i-.5f*(count-1));
        g.box({.02f,y,.43f},{.5f,.55f,.07f},{0x2f4a5a,.6f,0,.08f});
        g.beam({-.24f,y,.45f},{-.36f,y,.96f},.55f,.06f,{0x2f4a5a,.6f,0,.08f});
    }
}

struct Flight {std::string_view time,city,gate,note;};
constexpr std::array<Flight,8> Flights{{
    {"00:55","SOLACE BAY","A3","BOARDING"},{"01:10","NORRHAVN","A7","ON TIME"},
    {"01:20","CINDER KEYS","A1","ON TIME"},{"01:35","VANTAR","A9","DELAYED"},
    {"02:05","HIGH MERIDIAN","A6","ON TIME"},{"02:20","OLD CARDINE","A2","ON TIME"},
    {"02:45","TWELVE ISLES","MAST 1","AIRSHIP"},{"03:10","LOW ORBITAL","A5","ON TIME"}
}};

void flightBoard(Geo g,V3 read,bool arrivals) {
    const V3 out=cross(Up,read);
    g.box({},{std::abs(read.x)*10.6f+.3f,std::abs(read.y)*10.6f+.3f,4.1f},dark);
    const V3 at=out*.17f;
    g.text(at+Up*1.62f-read*3.1f,read,Up,arrivals ? "ARRIVALS" : "DEPARTURES",.62f,lit(0xffffff,1.7f));
    for (int i=0;i<6;++i) {
        const Flight& f=Flights[std::size_t(i+(arrivals ? 2 : 0))];
        const Mat ink=lit(f.note=="DELAYED" ? 0xff7a4cu : f.note=="BOARDING" ? 0x7dffc0u : 0xffc764u,1.9f);
        const V3 row=at+Up*(.96f-.48f*i);
        auto put=[&](std::string_view s,float from) {
            constexpr float h=.40f;
            g.text(row+read*(from+.29f*h*float(s.size())),read,Up,s,h,ink);
        };
        put(f.time,-5.f);
        put(f.city,-3.35f);
        put(f.gate,.62f);
        put(f.note,2.7f);
    }
}

// Desks face both queues, with a dark belt between them.
void checkIn(Geo g,int number,int detail) {
    const float length=17;
    g.box({0,0,.42f},{2.5f,length,.84f},{0xd8dad6,.35f,.05f,.16f});
    g.box({0,0,.86f},{1.2f,length,.05f},belt);
    g.box({0,0,4.15f},{3.4f,length+1,.34f},dark);
    for (float s:{-1.f,1.f}) {
        const V3 read=s<0 ? V3{0,1,0} : V3{0,-1,0};
        const V3 a{s*1.71f,-s*.5f*(length+1),3.98f},b{s*1.71f,s*.5f*(length+1),3.98f};
        g.quad(a,b,b+Up*.34f,a+Up*.34f,lit(number%2 ? 0x3ec9ffu : 0xff9f52u,1.5f));
        if (detail) continue;
        for (int i=0;i<5;++i) {
            const float y=(i-2)*3.3f;
            g.box({s*1.5f,y,.55f},{.62f,1.9f,1.1f},{0xeceae2,.3f,.05f,.2f});
            g.box({s*1.86f,y,.94f},{.05f,1.7f,.05f},cool);
            const V3 c{s*1.72f,y,3.42f};
            g.box(c-V3{s*.07f,0,0},{.08f,1.9f,.72f},dark);
            g.quad(c-read*.88f-Up*.3f,c+read*.88f-Up*.3f,c+read*.88f+Up*.3f,c-read*.88f+Up*.3f,
                   lit((i+number)%3 ? 0x1f7fb0u : 0xc2572fu,.8f));
            const std::string label=std::to_string(number*10+i+(s>0 ? 5 : 0));
            g.text(c+V3{s*.02f,0,0}+read*.02f,read,Up,label,.5f,lit(0xffffff,2));
        }
    }
    if (detail) return;
    for (float y:{-8.4f,8.4f}) for (float s:{-1.f,1.f}) g.box({s*1.2f,y,2.1f},{.16f,.16f,3.9f},frame);
}

// The upper hall, as deep as it looks. Shops close it at the back, with lounges above.
void hall(Geo g,int k,float x,int detail) {
    const unsigned seed=mixBits(unsigned(k)*7919u+31u);
    auto floor=[&](float y0,float y1,float z,Mat m) {
        g.quad({x-Half,y0,z},{x+Half,y0,z},{x+Half,y1,z},{x-Half,y1,z},m,{BayWidth/3,(y1-y0)/3});
    };
    floor(0,Depth,Level+.02f,terrazzo);
    // Lounge deck, open to the hall behind a glass rail.
    floor(Shops-3,Depth-13,Gallery,terrazzo);
    g.quad({x-Half,Shops-3,Gallery-.7f},{x+Half,Shops-3,Gallery-.7f},{x+Half,Shops-3,Gallery+.02f},{x-Half,Shops-3,Gallery+.02f},shellWhite);
    g.quad({x+Half,Shops-3,Gallery-.71f},{x-Half,Shops-3,Gallery-.71f},{x-Half,Depth-13,Gallery-.71f},{x+Half,Depth-13,Gallery-.71f},timber);
    g.quad({x-Half,Shops-3.02f,Gallery-.45f},{x+Half,Shops-3.02f,Gallery-.45f},{x+Half,Shops-3.02f,Gallery-.33f},{x-Half,Shops-3.02f,Gallery-.33f},edgeLine);
    g.box({x,Shops-2.95f,Gallery+1.1f},{BayWidth,.07f,.07f},frame);
    // Shop fronts to the hall, gate lounges behind them to the apron.
    constexpr std::array<int,8> tenants{8,10,9,13,11,8,12,9};
    const int fronts=detail ? 2 : 4;
    for (int i=0;i<fronts;++i) {
        const float w=BayWidth/fronts,u=x-Half+w*(i+.5f);
        const int room=tenants[(seed>>(3*i))%tenants.size()];
        g.interior({u,Shops,Level+2.35f},North,room,w-.5f,4.6f,2.6f);
        g.interior({u,Shops+.9f,Level+2.35f},South,(room+3)%16,w-.5f,4.6f,2.2f);
        g.interior({u,Shops+4,Gallery+2.1f},North,12+(int(seed>>i)&3),w-.5f,4.1f,2.f);
        if (detail) continue;
        for (float s:{0.f,.9f}) g.box({u-w*.5f,Shops+s+(s>0 ? .06f : -.06f),Level+2.6f},{.5f,.16f,5.2f},shellWhite);
        constexpr RGB signs[]{0xffb45c,0x6fe0ff,0xff6f91,0xb6ff9e};
        g.box({u,Shops-.24f,Level+4.92f},{w-1.6f,.18f,.36f},lit(signs[(seed>>(2*i))%4],1.6f));
    }
    g.quad({x-Half,Shops+.45f,Level+4.65f},{x+Half,Shops+.45f,Level+4.65f},{x+Half,Shops+.45f,Gallery-.7f},{x-Half,Shops+.45f,Gallery-.7f},shellWhite);
    g.quad({x-Half,Shops+4.02f,Gallery+4.1f},{x+Half,Shops+4.02f,Gallery+4.1f},
           {x+Half,Shops+4.02f,Roof::height(x+Half,Shops+4,true)},{x-Half,Shops+4.02f,Roof::height(x-Half,Shops+4,true)},timber);

    if (!passage(k)) checkIn(g.local({x-5.6f,19,Level}),k%9+1,detail);
    if (detail) return;
    g.box({x,24,Level+.03f},{BayWidth,.32f,.02f},lit(0xffe9c4,.7f));
    // Boards hang from the ribs, and trees fill the open half of alternate bays.
    if (k%2) {
        const float top=Roof::height(x+4.6f,11,true);
        for (float s:{-4.f,4.f}) g.tube({x+4.6f+s,11,Level+8.4f},{x+4.6f+s,11,top},.045f,dark,5,false);
        flightBoard(g.local({x+4.6f,11,Level+7}),North,k%4==1);
    } else {
        Geo bed=g.local({x+5.2f,26,Level});
        bed.tube({0,0,0},{0,0,.62f},2.1f,shellWhite,20);
        bed.tube({0,0,.5f},{0,0,.56f},2.13f,warm,20,false);
        bed.ellipsoid({0,0,.6f},{1.9f,1.9f,.22f},{0x3a2c20,.9f},14,4);
        bed.cone({0,0,.6f},{.2f,.1f,4.6f},.17f,.08f,{0x6b513b,.8f},7,false);
        for (int i=0;i<3;++i) bed.leafCluster({.2f+.7f*(i-1),.5f*(i%2),4.7f+.5f*(i%2)},{1.9f,1.8f,1.5f},0,0x5f8f4a,Rng{seed+unsigned(i)},0);
    }
    crowd(g,{x-Half+1,3,Level+.02f},{x+Half-1,34,0},9,seed);
    crowd(g,{x-Half+1,Shops+3,Level+.02f},{x+Half-1,Depth-3,0},3,seed+5);
    for (int i=0;i<3;++i) for (float s:{-1.f,1.f}) {
        Geo row=g.local({x+s*5.7f,Depth-5.5f-3.6f*i,Level+.02f},Pi*.5f);
        // One long bench each. The apron sees no more than the backs of the first row.
        row.box({.02f,0,.43f},{.5f,5.5f,.07f},{0x2f4a5a,.6f,0,.08f});
        row.beam({-.24f,0,.45f},{-.36f,0,.96f},5.5f,.06f,{0x2f4a5a,.6f,0,.08f});
    }
}

// Doors belong to the bay centre line of the entrance half. The leaves stand open behind the frame.
void entrance(Geo g,int number,bool upper) {
    constexpr float w=6.2f,h=3.5f;
    for (float s:{-1.f,1.f}) {
        g.box({s*w*.5f,-.55f,h*.5f},{.36f,1.7f,h},shellWhite);
        g.box({s*(w*.5f-.2f),-1.42f,h*.5f},{.05f,.05f,h},warm);
        const V3 a{s*1.5f-1.4f,.55f,.05f},b{s*1.5f+1.4f,.55f,.05f};
        g.quad(a,b,b+Up*2.9f,a+Up*2.9f,pane);
        g.box({s*1.5f,.55f,2.98f},{2.9f,.08f,.10f},frame);
        g.box({s*2.95f,.55f,1.5f},{.09f,.09f,2.95f},frame);
        g.box({s*.06f,.55f,1.5f},{.07f,.07f,2.95f},frame);
    }
    g.box({0,-.55f,h+.35f},{w+.36f,1.7f,.7f},shellWhite);
    g.box({0,-1.42f,h+.02f},{w-.4f,.07f,.06f},warm);
    const std::string label="DOOR "+std::to_string(number);
    g.text({0,-1.415f,h+.36f},North,Up,label,.5f,lit(upper ? 0x9fe9ffu : 0xffcf8au,2.2f));
}

// The lower front. Bags come off the belts behind the glass, straight onto the covered kerb.
void lowerFront(Tile& out,Geo g,int k,float x,int detail) {
    constexpr float top=6.2f,deep=21;
    const unsigned seed=mixBits(unsigned(k)*104729u+7u);
    // Forecourt slab of the upper level, with its soffit.
    const float edge=Kerbside+.04f;
    g.quad({x-Half,edge,Level+.012f},{x+Half,edge,Level+.012f},{x+Half,0,Level+.012f},{x-Half,0,Level+.012f},stone,{BayWidth/3,-edge/3});
    g.quad({x-Half,edge,Level-.85f},{x+Half,edge,Level-.85f},{x+Half,edge,Level+.012f},{x-Half,edge,Level+.012f},shellWhite);
    g.quad({x+Half,edge,Level-.85f},{x-Half,edge,Level-.85f},{x-Half,0,Level-.85f},{x+Half,0,Level-.85f},shellWhite);
    g.quad({x-Half,-.01f,top},{x+Half,-.01f,top},{x+Half,-.01f,Level},{x-Half,-.01f,Level},shellWhite);
    g.quad({x-Half,-.03f,top+.3f},{x+Half,-.03f,top+.3f},{x+Half,-.03f,top+.42f},{x-Half,-.03f,top+.42f},edgeLine);
    // Two continuous light lines under the slab.
    for (float y:{edge+2.6f,edge+7.2f}) {
        const float z=Level-.87f;
        g.quad({x+Half,y-.14f,z},{x-Half,y-.14f,z},{x-Half,y+.14f,z},{x+Half,y+.14f,z},warm);
    }
    // The lower forecourt falls from the back of the walk to the paving.
    constexpr std::array<V2,5> fall{{{2.14f,.176f},{2.9f,.12f},{3.4f,.058f},{3.95f,.018f},{-Kerbside,.014f}}};
    for (std::size_t i=1;i<fall.size();++i) {
        const V2 a=fall[i-1],b=fall[i];
        g.quad({x-Half,Kerbside+a.x,a.y},{x+Half,Kerbside+a.x,a.y},{x+Half,Kerbside+b.x,b.y},{x-Half,Kerbside+b.x,b.y},
               stone,{BayWidth/3,(b.x-a.x)/3});
    }
    if (!detail) {
        // Raised studs mark the edge of the road on the flush kerb.
        g.quad({x-Half,edge+.25f,Level+.02f},{x+Half,edge+.25f,Level+.02f},{x+Half,edge+.85f,Level+.02f},{x-Half,edge+.85f,Level+.02f},
               {0xe3b13c,.55f,0,.06f,Surface::Marking},{BayWidth*.5f,.3f});
        for (float y:{edge+3.f,edge+6.f,edge+9.f})
            g.quad({x-Half,y,Level+.016f},{x+Half,y,Level+.016f},{x+Half,y+.05f,Level+.016f},{x-Half,y+.05f,Level+.016f},dark);
    }
    if (detail<2) {
        out.lights.push_back({g.frame.point({x,edge+4.9f,Level-1}),0xffdcae,17,5200,-Up,66,Level-1});
        out.lights.push_back({g.frame.point({x,edge+1.5f,Level+10}),0xffe0b8,26,12500,-Up,60,10});
    }
    if (passage(k)) return;

    const int n=detail ? 4 : 8;
    for (int i=0;i<n;++i) {
        const float a=x-Half+BayWidth*i/n,b=a+BayWidth/n;
        g.quad({a,0,0},{b,0,0},{b,0,top},{a,0,top},pane);
        if (detail) g.quad({a-.08f,-.04f,0},{a+.08f,-.04f,0},{a+.08f,-.04f,top},{a-.08f,-.04f,top},frame);
        else g.box({a,-.08f,top*.5f},{.09f,.3f,top},frame);
    }
    if (!detail) for (float z:{.12f,3.6f}) g.box({x,-.05f,z},{BayWidth,.14f,z<1 ? .24f : .08f},frame);
    g.quad({x-Half,0,.02f},{x+Half,0,.02f},{x+Half,deep,.02f},{x-Half,deep,.02f},terrazzo,{BayWidth/3,deep/3});
    g.quad({x+Half,0,top},{x-Half,0,top},{x-Half,deep,top},{x+Half,deep,top},{0xd6d2c8,.6f,0,.12f});
    for (float y:{4.f,10.f,16.f})
        g.quad({x+Half,y-.2f,top-.03f},{x-Half,y-.2f,top-.03f},{x-Half,y+.2f,top-.03f},{x+Half,y+.2f,top-.03f},cool);
    constexpr std::array<int,4> rooms{13,9,2,12};
    for (int i=0;i<(detail ? 2 : 4);++i) {
        const float w=BayWidth/(detail ? 2 : 4);
        g.interior({x-Half+w*(i+.5f),deep,top*.5f},North,rooms[(seed>>(2*i))&3],w-.3f,top-.3f,2.3f);
    }
    if (detail) return;
    entrance(g.local({x+5.875f,0,0}),k+1,false);
    // A flat belt loop, half buried in the wall behind it.
    Geo loop=g.local({x-4.6f,14.2f,0});
    loop.box({0,0,.24f},{9.4f,4.2f,.48f},frame);
    loop.box({0,0,.5f},{9.2f,4.f,.05f},belt);
    loop.box({0,0,.62f},{6.6f,1.5f,.28f},{0xd8dad6,.35f,.05f,.16f});
    loop.box({0,0,2.2f},{.3f,.3f,3},frame);
    loop.box({0,-.02f,3.5f},{3.2f,.3f,1.1f},dark);
    const std::string label="BELT "+std::to_string(k%12+1);
    loop.text({0,-.19f,3.5f},North,Up,label,.62f,lit(0xffc764,2));
    Rng rng{seed};
    constexpr RGB bags[]{0x8a3b34,0x2d4f66,0x333842,0xa77f3e,0x57704d};
    for (int i=0;i<7;++i) {
        const float u=rng.range(-4.f,4.f),v=(i%2 ? 1.f : -1.f)*1.45f;
        loop.box({u,v,.69f},{rng.range(.5f,.8f),.45f,.32f},{bags[rng.index(5)],.5f,.05f,.08f},rng.range(-.4f,.4f));
    }
    crowd(g,{x-Half+1,2,.02f},{x+Half-1,11,0},6,seed);
}

void kerbFurniture(Geo g,int k,float x,int detail) {
    const float line=Kerbside+1.35f;
    crowd(g,{x-Half+1,-8.4f,Level+.02f},{x+Half-1,-3,0},4,mixBits(unsigned(k)+400u),false);
    if (!passage(k)) crowd(g,{x-Half+1,-6,.02f},{x+Half-1,-3,0},3,mixBits(unsigned(k)+900u),false);
    const bool open=!g.mesh.fixturesOnly();
    // A low lit wall and bollards at the doors keep cars off the walk.
    auto wall=[&](V3 c,V2 size) {
        constexpr float h=.62f;
        if (g.fixture(size,h,c) || !open) return;
        g.box(c+Up*(h*.5f),{size.x,size.y,h},stone);
        if (detail) return;
        g.box(c+Up*(h+.03f),{size.x+.1f,size.y+.1f,.06f},shellWhite);
        g.box(c+Up*(h-.06f),{size.x+.04f,size.y+.04f,.05f},warm);
    };
    for (float z:{0.f,Level}) {
        for (int end:{-1,1}) if (k==(end<0 ? 0 : BayCount-1)) wall({x+end*(Half-.3f),.5f*line,z},{.45f,-line-1});
        if (passage(k) && z==0) {
            for (float s:{-1.f,1.f}) {
                wall({x+s*(PassageHalf+1),.5f*line,0},{.45f,-line-.4f});
                wall({x+s*(.5f*(PassageHalf+1+Half)),line,0},{Half-PassageHalf-2.2f,.45f});
            }
            continue;
        }
        const float from=x-Half+.7f,to=x+Half-.7f,door=x+5.875f;
        if (passage(k)) wall({x,line,z},{to-from,.45f});
        else {
            wall({.5f*(from+door-3.4f),line,z},{door-3.4f-from,.45f});
            wall({.5f*(to+door+3.4f),line,z},{to-door-3.4f,.45f});
            for (int i=-2;i<=2;++i) {
                Geo post=g.local({door+1.15f*i,line,z});
                if (post.fixture({.24f,.24f},.95f) || !open || detail) continue;
                post.tube({0,0,0},{0,0,.92f},.11f,frame,8);
                post.tube({0,0,.74f},{0,0,.80f},.115f,warm,8,false);
            }
        }
        // Luggage trolleys, a bench and a help point sit back against the glass.
        Geo bench=g.local({x-3.2f,-1.9f,z},-Pi*.5f);
        if (!bench.fixture({.62f,5.7f},.98f,{},Fixture::Solid) && open && !detail) seats(bench,9);
        Geo post=g.local({x-9.4f,-2.2f,z});
        if (!post.fixture({.8f,.5f},2.5f) && open && detail<2) {
            post.box({0,0,1.25f},{.78f,.3f,2.5f},dark);
            post.quad({.33f,-.16f,.95f},{-.33f,-.16f,.95f},{-.33f,-.16f,2.3f},{.33f,-.16f,2.3f},lit(0x2f9ecb,1.1f));
            if (!detail) post.text({0,-.17f,2.05f},North,Up,"i",.42f,lit(0xffffff,3));
        }
    }
    if (!open || detail) return;
    // Stop letters over each half bay tell drivers where to pull in.
    for (float z:{0.f,Level}) {
        Geo sign=g.local({x-Half,line+1.f,z+(z>0 ? 4.4f : 4.1f)});
        sign.box({},{1.5f,.22f,1.5f},dark);
        const std::string label(1,char('A'+k%26));
        for (float s:{-1.f,1.f}) {
            const V3 read=s<0 ? North : South;
            sign.quad(V3{0,s*.12f,0}-read*.66f-Up*.66f,V3{0,s*.12f,0}+read*.66f-Up*.66f,
                      V3{0,s*.12f,0}+read*.66f+Up*.66f,V3{0,s*.12f,0}-read*.66f+Up*.66f,lit(z>0 ? 0x1d6f9bu : 0xb5702au,.9f));
            sign.text({0,s*.13f,0},read,Up,label,1.3f,lit(0xffffff,2.4f));
        }
    }
}

// Open lane below the hall, wide enough for two cars side by side.
void lane(Tile& out,Geo g,float x,int detail) {
    constexpr float w=PassageHalf,h=PassageHeight;
    if (detail==2) {
        for (float y:{-.02f,Depth+.02f}) {
            g.quad({x-w,y,h},{x+w,y,h},{x+w,y,h+.3f},{x-w,y,h+.3f},edgeLine);
            g.quad({x-w,y,0},{x+w,y,0},{x+w,y,h},{x-w,y,h},lit(0x5a4a38,.3f));
        }
        return;
    }
    const Mat lining{0xaeb6b8,.5f,.05f,.09f,Surface::Concrete},ceiling{0x5b656b,.6f,.1f,.05f,Surface::Metal};
    g.quad({x-w,0,.016f},{x+w,0,.016f},{x+w,Depth,.016f},{x-w,Depth,.016f},{0x6a6f72,.6f,0,.02f,Surface::Concrete},{2*w/3,Depth/3});
    g.quad({x+w,0,h},{x-w,0,h},{x-w,Depth,h},{x+w,Depth,h},ceiling,{w,Depth/2});
    for (float s:{-1.f,1.f}) {
        const V3 a{x+s*w,s<0 ? Depth : 0,0},b{x+s*w,s<0 ? 0 : Depth,0};
        g.quad(b,a,a+Up*h,b+Up*h,lining,{Depth/3,h/3});
        const V3 in{-s*.02f,0,0};
        g.quad(b+in+Up*1.1f,a+in+Up*1.1f,a+in+Up*1.35f,b+in+Up*1.35f,edgeLine);
        for (float y:{-.02f,Depth+.02f}) {
            const float a0=std::min(x+s*w,x+s*Half),b0=std::max(x+s*w,x+s*Half);
            g.quad({a0,y,0},{b0,y,0},{b0,y,Level},{a0,y,Level},shellWhite,{(b0-a0)*.5f,Level*.5f});
        }
        if (!detail) for (int i=0;i<6;++i) {
            const float y=5.5f+11.4f*i;
            g.box({x+s*(w-.06f),y,h*.5f},{.16f,.7f,h},frame);
        }
    }
    for (float y:{-.06f,Depth+.06f}) {
        const bool south=y>0;
        g.quad({x-w,y,h},{x+w,y,h},{x+w,y,Level},{x-w,y,Level},dark);
        const V3 read=south ? South : North;
        const V3 c{x,y+(south ? .03f : -.03f),h+.78f}; // Below the slab of the forecourt.
        g.text(c,read,Up,south ? "ARRIVALS" : "APRON",1.f,lit(0xffd27d,2.6f));
        g.box({x,y,h+.12f},{2*w,.2f,.14f},edgeLine);
    }
    for (int i=0;i<(detail ? 6 : 12);++i) {
        const float step=Depth/(detail ? 6 : 12),y=step*(i+.5f);
        for (float s:{-1.f,1.f}) g.box({x+s*3.4f,y,h-.06f},{.34f,step*.62f,.08f},cool);
    }
    for (float y:{12.f,34.f,56.f}) out.lights.push_back({g.frame.point({x,y,h-.3f}),0xd4efff,17,5200,-Up,68,h-.3f});
}

// Airside face. Bags leave through the shutters, passengers through the glass above.
void apronFront(Geo g,int k,float x,int detail) {
    if (!passage(k)) {
        g.quad({x+Half,Depth,0},{x-Half,Depth,0},{x-Half,Depth,Level-.4f},{x+Half,Depth,Level-.4f},{0x6d7a82,.46f,.4f,0,Surface::Metal},{BayWidth*.5f,Level*.5f});
        for (float s:{-.5f,.5f}) {
            const bool lift=(k+(s>0))%3==0;
            const float w=6.4f,h=4.6f,u=x+s*BayWidth*.5f;
            if (lift) g.interior({u,Depth+.03f,h*.5f},South,3,w,h,1.6f);
            else g.quad({u+w*.5f,Depth+.03f,0},{u-w*.5f,Depth+.03f,0},{u-w*.5f,Depth+.03f,h},{u+w*.5f,Depth+.03f,h},{0x9fa9ad,.5f,.4f,0,Surface::Metal},{w*.5f,h*.5f});
            if (detail) continue;
            for (int i=1;!lift && i<9;++i) g.box({u,Depth+.05f,.51f*i},{w,.05f,.05f},dark);
            for (float t:{-1.f,1.f}) {
                g.box({u+t*(w*.5f+.12f),Depth+.1f,h*.5f},{.24f,.24f,h},frame);
                g.box({u+t*(w*.5f+.12f),Depth+.26f,.5f},{.26f,.1f,1},{0xe3a92f,.5f,.1f,.1f,Surface::Marking});
            }
            g.box({u,Depth+.3f,h+.2f},{w+.6f,.7f,.24f},dark);
            g.box({u,Depth+.42f,h+.06f},{w-.4f,.16f,.06f},cool);
            const std::string label="B"+std::to_string(2*k+(s>0 ? 2 : 1));
            g.text({u,Depth+.05f,h+.85f},South,Up,label,.9f,lit(0xeaf6ff,1.4f));
        }
    }
    g.quad({x+Half,Depth+.02f,Level-.4f},{x-Half,Depth+.02f,Level-.4f},{x-Half,Depth+.02f,Level},{x+Half,Depth+.02f,Level},edgeLine);
}

// The glazed gables repeat the front fins across the depth of the hall.
void gable(Geo g,float x,float out,int detail) {
    const V3 read{0,-out,0};
    const int n=detail==0 ? 22 : detail==1 ? 11 : 4;
    for (int i=0;i<n;++i) {
        const float a=Depth*i/n,b=Depth*(i+1)/n;
        const float za=Roof::height(x,a,true),zb=Roof::height(x,b,true);
        const V3 p{x,a,Level},q{x,b,Level};
        if (detail==2) {
            g.quad(p,q,{x,b,zb},{x,a,za},lit(0xffd3a0,.52f));
            continue;
        }
        g.quad(p,q,{x,b,zb},{x,a,za},pane);
        g.box({x+out*.12f,a,(Level+za)*.5f},{.34f,.1f,za-Level},frame);
    }
    const V3 low{x+out*.02f,out>0 ? Depth : 0,0},far{x+out*.02f,out>0 ? 0 : Depth,0};
    g.quad(low,far,far+Up*Level,low+Up*Level,shellWhite,{Depth*.5f,Level*.5f});
    g.quad(low+Up*(Level-.6f)+V3{out*.02f,0,0},far+Up*(Level-.6f)+V3{out*.02f,0,0},far+Up*(Level-.4f)+V3{out*.02f,0,0},low+Up*(Level-.4f)+V3{out*.02f,0,0},edgeLine);
    g.text({x+out*.08f,Depth*.5f,Level*.5f-.2f},read,Up,"SKYPORT",3.6f,lit(0xe6faff,3.4f));
}

// Far away the glass is one warm band behind its fins, under the bright lip.
void silhouette(Geo g,int k,float x) {
    const Mat glow=lit(0xffd3a0,.55f),low=lit(0xffc98e,.42f);
    for (bool south:{false,true}) {
        const float y=south ? Depth : 0;
        const V3 e{south ? -Half : Half,0,0},c{x,y,0};
        const float z=Roof::height(x,y,true);
        g.quad(c-e+Up*Level,c+e+Up*Level,c+e+Up*z,c-e+Up*z,glow);
        const V3 lift{0,south ? .3f : -.3f,0};
        for (float s:{-.5f,0.f,.5f}) {
            const V3 m=c+e*(2*s)+lift,w=e*.03f;
            g.quad(m-w+Up*Level,m+w+Up*Level,m+w+Up*z,m-w+Up*z,dark);
        }
        if (!passage(k)) g.quad(c-e,c+e,c+e+Up*6.2f,c-e+Up*6.2f,south ? Mat{0x6d7a82,.46f,.4f} : low);
        g.quad(c-e+Up*6.2f+lift,c+e+Up*6.2f+lift,c+e+Up*Level+lift,c-e+Up*Level+lift,shellWhite);
    }
    g.quad({x-Half,Kerbside,Level},{x+Half,Kerbside,Level},{x+Half,0,Level},{x-Half,0,Level},stone);
    g.quad({x-Half,Kerbside,Level-.85f},{x+Half,Kerbside,Level-.85f},{x+Half,Kerbside,Level},{x-Half,Kerbside,Level},shellWhite);
}

// Above the gallery, follow the vault in short strips. Only the shell extends past the glass.
void upperSolids(Geo g,float x,float width,bool hallBelow) {
    const auto panel=[&](float a,float b,float bottom) {
        const float top=std::max(Roof::height(x,a,false),Roof::height(x,b,false));
        g.roof({x,.5f*(a+b),.5f*(bottom+top)},{width,std::abs(b-a),top-bottom});
    };
    const auto span=[&](float from,float to,bool enclosed) {
        const int n=int(std::ceil((to-from)/3.f));
        for (int i=0;i<n;++i) {
            const float a=lerp(from,to,float(i)/n),b=lerp(from,to,float(i+1)/n);
            panel(a,b,enclosed ? Gallery : std::min(Roof::height(x,a,true),Roof::height(x,b,true)));
        }
    };
    if (!hallBelow) return span(Roof::lip(x),Roof::eave,false);
    const auto glazing=[&](float y,float lean) {
        const float head=Roof::height(x,y+lean,true);
        for (int i=0;i<4;++i)
            panel(y+lean*i/4,y+lean*(i+1)/4,lerp(Level,head,i*.25f));
    };
    span(Roof::lip(x),-NorthLean,false);
    glazing(0,-NorthLean);
    span(0,Depth,true);
    glazing(Depth,SouthLean);
    span(Depth+SouthLean,Roof::eave,false);
}

void solids(Geo g,int k,float x) {
    if (passage(k)) {
        const float w=Half-PassageHalf;
        for (float s:{-1.f,1.f}) g.fixture({w,Depth},Gallery,{x+s*(PassageHalf+.5f*w),.5f*Depth,0});
        g.fixture({2*PassageHalf,Depth},Gallery-PassageHeight,{x,.5f*Depth,PassageHeight});
    } else g.fixture({BayWidth,Depth},Gallery,{x,.5f*Depth,0});
    for (float s:{-1.f,1.f}) {
        upperSolids(g,x+s*.5f*Half,Half,true);
        if (k!=(s<0 ? 0 : BayCount-1)) continue;
        // The lip turns sharply at the wing tips.
        constexpr float strip=Roof::overhang/4;
        for (int i=0;i<4;++i) upperSolids(g,x+s*(Half+(i+.5f)*strip),strip,false);
    }
    // Upper slab, so nothing taller than the lower road drives through its edge.
    g.fixture({BayWidth,-Kerbside},.8f,{x,.5f*Kerbside,Level-.85f});
    for (float y:{Kerbside+1.35f,Depth+8})
        g.fixture({1.05f,1.05f},y<0 ? 15.f : 6.f,{x-Half,y,0});
    if (k==BayCount-1) for (float y:{Kerbside+1.35f,Depth+8})
        g.fixture({1.05f,1.05f},y<0 ? 15.f : 6.f,{x+Half,y,0});
}

void terminal(Tile& out,const Cell& cell,int detail) {
    if (cell.y!=cellCoord(Terminal.center.y)) return;
    Geo g{out.mesh,{V3{0,Front,Shelf}}};
    for (int k=0;k<BayCount;++k) {
        const float x=Terminal.center.x-Terminal.half.x+BayWidth*(k+.5f);
        if (cellCoord(x)!=cell.x) continue;
        if (out.mesh.layout) {
            solids(g,k,x);
            kerbFurniture(g,k,x,detail);
            continue;
        }
        roof(g,k,x,detail);
        for (float end:{-1.f,1.f}) if (k==(end<0 ? 0 : BayCount-1)) gable(g,x+end*Half,end,detail);
        if (passage(k)) lane(out,g,x,detail);
        if (detail==2) {
            silhouette(g,k,x);
            continue;
        }
        hall(g,k,x,detail);
        lowerFront(out,g,k,x,detail);
        kerbFurniture(g,k,x,detail);
        apronFront(g,k,x,detail);
        curtain(g,x,0,NorthLean,Level,false,detail);
        curtain(g,x,Depth,SouthLean,Level,true,detail);
        if (!detail && !passage(k)) entrance(g.local({x+5.875f,0,Level}),k+1,true);
        for (int last=0;last<=int(k==BayCount-1);++last) {
            const float u=x-Half+last*BayWidth;
            g.cone({u,Kerbside+1.35f,0},{u,Kerbside+1.35f,Level-.8f},.52f,.46f,shellWhite,detail ? 6 : 14,false);
            tree(g,u,Kerbside+1.35f,Level,detail);
            g.cone({u,Depth+8,0},{u,Depth+8,Roof::height(u,Depth+8,true)},.52f,.34f,shellWhite,detail ? 6 : 14,false);
        }
    }
}

} // namespace

// Travellers behind the glass keep only their outline. Those on the kerb stand right beside the cars.
void traveller(Geo g,unsigned seed,bool outline,bool luggage) {
    constexpr RGB coats[]{0x38424e,0x7a4a35,0x8a8577,0x2f5560,0x5b3240,0xa88a55};
    constexpr RGB skins[]{0x8c5541,0xce9069,0xe0a981,0x754636};
    Rng rng{seed};
    const Mat coat{coats[rng.index(6)],.8f,0,.10f},legs{0x23262d,.8f,0,.05f},face{skins[rng.index(4)],.7f,0,.12f};
    const float s=rng.range(.93f,1.07f),step=rng.range(.02f,.17f);
    if (outline) {
        for (float side:{-1.f,1.f}) g.cone({side*step,side*.09f,0},{0,side*.08f,.8f*s},.06f,.09f,legs,3,false);
        g.cone({0,0,.76f*s},{0,0,1.36f*s},.18f,.23f,coat,5,false);
        g.cone({0,0,1.36f*s},{0,0,1.52f*s},.23f,.06f,coat,5,false);
        g.ellipsoid({0,0,1.63f*s},{.09f,.085f,.12f},seed%3 ? legs : face,5,3);
        if (luggage && rng.index(3)==0) g.box({-.12f,.46f,.36f},{.42f,.25f,.58f},{coats[rng.index(6)],.45f,.1f,.07f});
        return;
    }
    for (float side:{-1.f,1.f}) g.cone({side*step,side*.09f,0},{0,side*.08f,.86f*s},.055f,.085f,legs,5,false);
    g.cone({0,0,.78f*s},{0,0,1.34f*s},.17f,.20f,coat,7,false);
    g.cone({0,0,1.34f*s},{0,0,1.50f*s},.20f,.07f,coat,7);
    g.ellipsoid({.01f,0,1.62f*s},{.09f,.08f,.115f},face,7,4);
    g.ellipsoid({-.02f,0,1.66f*s},{.095f,.088f,.10f},legs,7,4);
    for (float side:{-1.f,1.f}) g.cone({0,side*.21f,1.38f*s},{.05f,side*.27f,.84f*s},.06f,.045f,coat,5,false);
    if (luggage && rng.index(3)) {
        const Mat hide{coats[rng.index(6)],.45f,.1f,.07f};
        g.box({-.12f,.46f,.36f},{.42f,.25f,.58f},hide);
        g.box({-.12f,.46f,.83f},{.05f,.2f,.36f},dark);
    }
}

void skyportBuildings(Tile& out,const City& city,const Cell& cell,int detail) {
    if (cell.y<cellCoord(Low.y)) return;
    terminal(out,cell,detail);
    airsideGeometry(out,city,cell,detail);
}

} // namespace night

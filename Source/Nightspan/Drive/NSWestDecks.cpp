#include "NSMesh.h"
#include <cctype>

// The places that carry the landing decks of the western ramps. X runs from the toe of the ramp, Y to its
// right and Z up from the quay. A lane stays open below each deck, for a car that comes down short.
namespace night {
namespace {

constexpr Mat Stone=laid(Cover::Stone,0xcfc4ad,.66f);
constexpr Mat Cement=laid(Cover::Cast,0xb9b7ae,.72f);
constexpr Mat Brass{0xdba545,.27f,.86f,.05f};
constexpr Mat Bronze{0xa8693a,.34f,.78f,.04f,Surface::Metal};
constexpr Mat Iron=steel(0x35424d,.45f);
constexpr Mat Zinc=steel(0x9eafb0,.42f);
constexpr Mat White{0xe6e8e6,.4f,.08f,.05f,Surface::Metal};
constexpr Mat Navy{0x17335c,.38f,.25f,.03f,Surface::Metal};
constexpr Mat Scarlet{0xb5322b,.42f,.2f,.04f,Surface::Metal};
constexpr Mat Safety{0xe0a51f,.42f,.3f,.05f,Surface::Metal};
constexpr Mat Timber{0x7b5a3c,.8f,0,.02f};
constexpr Mat Plank{0x9c7a52,.76f,0,.02f};
constexpr Mat Ink{0x14181d,.5f};
constexpr Mat Warm=lit(0xffc27a,2.6f);
constexpr Mat Cyan=lit(0x62dcff,2.6f);
constexpr Mat Rose=lit(0xff4f8b,2.8f);
constexpr Mat Mint=lit(0x7dffc4,2.8f);
constexpr Mat Alarm=lit(0xff3b2c,3.2f);

struct Site {
    Geo g;
    const City& city;
    const Cell& cell;
    const Jump& j;
    int detail;
    float near=j.length+j.landing.from,crest=near+j.landing.ease+j.landing.length;
    float top=j.landing.z-j.toe.z,under=top-Landing::slab;
    std::string name=[this] {
        std::string out;
        for (char c:j.name) out.push_back(char(std::toupper(static_cast<unsigned char>(c))));
        return out;
    }();

    bool plan() const {return g.mesh.layout!=nullptr;}
    V2 at(float s,float y) const {return j.toe.xy()+j.direction*s+right(j.direction)*y;}
    bool mine(float s) const {const V2 p=at(s,0);return cellCoord(p.x)==cell.x && cellCoord(p.y)==cell.y;}
    float ground(float s,float y) const {return std::max(-2.f,city.landHeight(at(s,y)))-j.toe.z;}
    // Whether something this long may stand there. Streets that pass below a deck stay open.
    bool free(float s,float y,float reach) const {
        for (float d:{-reach,0.f,reach}) {
            const Hit road=city.sample({at(s+d,y),6});
            if (road.valid() && road.distance<city.roads[road.road].edgeRadius()+1.5f) return false;
        }
        return true;
    }
    // The flat part of the deck in equal steps, each drawn by the tile that holds its middle.
    template<class Body> void bays(float pitch,Body body) const {
        const int n=std::max(1,int(std::round((crest-near)/pitch)));
        const float step=(crest-near)/n;
        for (int i=0;i<n;++i) if (const float s=near+step*(i+.5f); mine(s)) body(s,step,i);
    }
    // A sheet along the road that faces its own side, and one across it that faces a driver from the ramp or from behind.
    void flank(float a,float b,float y,float low,float high,float side,Mat m,V2 repeat,V2 offset={}) {
        if (side<0) std::swap(a,b);
        g.quad({b,y,low},{a,y,low},{a,y,high},{b,y,high},m,repeat,offset);
    }
    void across(float x,float half,float low,float high,float toward,Mat m,V2 repeat,V2 offset={}) {
        g.quad({x,-toward*half,low},{x,toward*half,low},{x,toward*half,high},{x,-toward*half,high},m,repeat,offset);
    }
    // A solid block with an even texture. It reaches into the ground when it stands on it.
    void block(V3 low,V3 high,Mat m,float grain=4) {
        const V3 size=high-low,c=(low+high)*.5f;
        if (g.fixture(size.xy(),size.z,{c.xy(),low.z})) return;
        for (float side:{-1.f,1.f}) {
            flank(low.x,high.x,side<0 ? low.y : high.y,low.z,high.z,side,m,{size.x/grain,size.z/grain});
            Geo turned=g.local({c.xy(),0});
            const float x=side*.5f*size.x,w=side*.5f*size.y;
            turned.quad({x,-w,low.z},{x,w,low.z},{x,w,high.z},{x,-w,high.z},m,{size.y/grain,size.z/grain});
        }
        g.quad({low.x,low.y,high.z},{high.x,low.y,high.z},{high.x,high.y,high.z},{low.x,high.y,high.z},m,{size.x/grain,size.y/grain});
        if (low.z>.5f) g.quad({low.x,high.y,low.z},{high.x,high.y,low.z},{high.x,low.y,low.z},{low.x,low.y,low.z},m,{size.x/grain,size.y/grain});
    }
    // The gaps between planks, over the deck and both of its slopes.
    void planks() {
        if (plan() || detail) return;
        for (float x=near+1,z,slope;j.deck(x,z,slope);x+=1) {
            if (!mine(x)) continue;
            const V3 a{x,-10.7f,z-j.toe.z+.008f},b{x,10.7f,a.z},run{.06f,0,.06f*slope};
            g.quad(a,a+run,b+run,b,{0x3d2c1d,.9f});
        }
    }
    // The same words on both faces of a beam across the road, `depth` thick.
    void fascia(float x,float z,float depth,std::string_view words,float height,Mat m,float aspect=.7f) {
        if (detail==2) return;
        for (float toward:{-1.f,1.f}) g.text({x+toward*(.5f*depth+.05f),0,z},{0,-toward,0},Up,words,height,m,aspect);
    }
    // Two posts from the ground to a height above the deck, just outside its walls.
    void posts(float x,V2 size,float high,Mat m,float y=12.5f) {
        for (float side:{-1.f,1.f}) {
            const float low=ground(x,side*y)-.3f;
            if (free(x,side*y,.5f*size.x)) block({x-.5f*size.x,side*y-.5f*size.y,low},{x+.5f*size.x,side*y+.5f*size.y,top+high},m);
            else block({x-.5f*size.x,side*y-.5f*size.y,under-.4f},{x+.5f*size.x,side*y+.5f*size.y,top+high},m);
        }
    }
};

// Sterling Vault: a bank of stone columns. The road leaves its roof through the ring of an open vault door.
void vault(Site& s) {
    Geo& g=s.g;
    s.bays(11,[&](float x,float step,int i) {
        for (float side:{-1.f,1.f}) {
            const float low=s.ground(x,side*8)-.3f;
            if (!s.free(x,side*8,.5f*step)) continue;
            s.block({x-.5f*step,std::min(side*5.2f,side*9.5f),low},{x+.5f*step,std::max(side*5.2f,side*9.5f),s.under},Stone);
            for (float dx:{-.25f,.25f}) {
                const float at=x+dx*step;
                if (g.fixture({1.2f,1.2f},s.under-low,{at,side*10.5f,low}) || s.detail==2) continue;
                g.cone({at,side*10.5f,low+.9f},{at,side*10.5f,s.under-.7f},.56f,.46f,Stone,s.detail ? 8 : 14,false);
                g.box({at,side*10.5f,low+.5f},{1.4f,1.4f,1},Stone);
                g.box({at,side*10.5f,s.under-.4f},{1.4f,1.3f,.8f},Stone);
            }
            if (s.plan()) continue;
            if (s.detail<2) {
                g.interior({x,side*9.53f,3.5f},{side,0,0},12+i%4,3.7f,4.6f,2.4f);
                s.flank(x-.5f*step,x+.5f*step,side*9.52f,.2f,.5f,side,Warm,{1,1});
            } else s.flank(x-2,x+2,side*9.55f,1.2f,5.8f,side,lit(0xffc27a,.9f),{1,1});
        }
    });
    const float x=s.crest-1.2f,z=s.top+4,r=13;
    if (s.mine(x)) {
        for (float side:{-1.f,1.f}) g.fixture({2.4f,1.9f},s.top+11,{x,side*12.7f,-.3f});
        if (!s.plan()) {
            const int sides=s.detail==2 ? 20 : s.detail ? 32 : 56;
            g.torus({x,0,z},{1,0,0},r,1.05f,Brass,sides,s.detail ? 6 : 10);
            for (float toward:{-1.f,1.f}) g.torus({x+toward*.95f,0,z},{1,0,0},r-.55f,.11f,Warm,sides,4);
            if (s.detail<2) for (int k=0;k<24;++k) {
                const V2 d=dir(Tau*(k+.5f)/24);
                g.tube({x-1.35f,d.x*r,z+d.y*r},{x+1.35f,d.x*r,z+d.y*r},.34f,Zinc,8);
            }
            if (s.detail<2) {
                g.box({x,0,z+r-3.6f},{2.3f,13.2f,2.1f},Ink);
                for (float toward:{-1.f,1.f}) g.text({x+toward*1.2f,0,z+r-3.6f},{0,-toward,0},Up,s.name,1.35f,Warm,.66f);
            }
        }
    }
    // The door itself stands wide open beside the deck.
    const V3 leaf{s.crest-16,-12.7f,s.top+4};
    if (!s.mine(leaf.x)) return;
    if (g.fixture({16,1.6f},18,{leaf.xy(),s.top-5})) return;
    const int sides=s.detail==2 ? 18 : s.detail ? 28 : 48;
    g.tube(leaf-V3{0,.75f,0},leaf+V3{0,.75f,0},10.6f,Zinc,sides);
    const V3 face=leaf+V3{0,.8f,0},out=leaf-V3{0,.8f,0};
    for (const V3& p:{face,out}) {
        g.torus(p,{0,1,0},9.6f,.42f,Brass,sides,6);
        if (s.detail==2) continue;
        g.torus(p,{0,1,0},6.2f,.2f,Warm,sides,4);
        const float lift=p.y>leaf.y ? .35f : -.35f;
        for (int k=0;k<5;++k) {
            const V2 d=dir(Tau*k/5+.3f);
            g.beam(p+V3{0,lift,0},p+V3{d.x*3.6f,lift,d.y*3.6f},.5f,.4f,Brass);
        }
        g.torus(p+V3{0,lift,0},{0,1,0},3.6f,.24f,Brass,sides,6);
    }
}

// Glass Matinee: a picture house. Its foyers run below the deck and the marquee spans the way down.
void cinema(Site& s) {
    Geo& g=s.g;
    constexpr Mat hall{0x2b2036,.5f,.1f,.03f,Surface::Concrete};
    s.bays(11,[&](float x,float step,int i) {
        for (float side:{-1.f,1.f}) {
            if (!s.free(x,side*8,.5f*step)) continue;
            const float low=s.ground(x,side*8)-.3f;
            s.block({x-.5f*step,std::min(side*5.2f,side*9.4f),low},{x+.5f*step,std::max(side*5.2f,side*9.4f),s.under},hall);
            if (s.plan()) continue;
            if (s.detail==2) {s.flank(x-4.8f,x+4.8f,side*9.45f,.4f,4,side,lit(0xff9d5c,.9f),{1,1});continue;}
            for (float dx:{-.25f,.25f}) g.interior({x+dx*step,side*9.45f,2.2f},{side,0,0},12+(i+(dx>0))%4,.5f*step-.3f,3.6f,2.8f);
            g.box({x,side*10.4f,4.55f},{step,2,.34f},Iron);
            g.quad({x-.5f*step,side*10.4f+.95f,4.37f},{x+.5f*step,side*10.4f+.95f,4.37f},{x+.5f*step,side*10.4f-.95f,4.37f},{x-.5f*step,side*10.4f-.95f,4.37f},lit(0xffd9a0,1.7f));
            s.flank(x-.5f*step,x+.5f*step,side*11.42f,4.42f,4.68f,side,i%2 ? Rose : Cyan,{1,1});
            g.poster({x,side*9.46f,6},{side,0,0},(i*3+(side>0))%8,3.6f,2.2f,3.2f);
        }
    });
    // Tall blades of neon mark the front corners.
    const float x=s.near+4;
    if (s.mine(x)) {
        constexpr std::string_view word="MATINEE";
        s.posts(x,{.9f,2},13.5f,hall,12.6f);
        if (!s.plan()) for (float side:{-1.f,1.f}) {
            for (float y:{-1.02f,1.02f}) g.box({x,side*12.6f+y,s.top+6.4f},{1,.08f,13.8f},Rose);
            g.box({x,side*12.6f,s.top+13.6f},{1.1f,2.2f,.2f},Rose);
            if (s.detail<2) for (std::size_t k=0;k<word.size();++k) for (float toward:{-1.f,1.f})
                g.text({x+toward*.5f,side*12.6f,s.top+12.2f-1.85f*k},{0,-toward,0},Up,word.substr(k,1),1.9f,lit(0xffe3bd,3),.8f);
        }
    }
    const float gate=s.crest-2;
    if (!s.mine(gate)) return;
    s.posts(gate,{1.6f,1.4f},8,hall);
    s.block({gate-1.6f,-13.4f,s.top+7},{gate+1.6f,13.4f,s.top+11},hall);
    if (s.plan()) return;
    for (float toward:{-1.f,1.f}) s.across(gate+toward*1.64f,12.8f,s.top+7.5f,s.top+10.5f,toward,lit(0xfff3da,1.5f),{1,1});
    s.fascia(gate,s.top+9.55f,3.34f,s.name,1.35f,Ink,.8f);
    s.fascia(gate,s.top+8.2f,3.34f,"NOW SHOWING - THE LONG WAY DOWN",.8f,{0x8c1f33,.5f},.72f);
    if (s.detail) return;
    for (int k=0;k<=26;++k) for (float toward:{-1.f,1.f}) for (float z:{7.25f,10.75f})
        g.box({gate+toward*1.66f,-13.f+k,s.top+z},{.12f,.24f,.24f},k%2 ? Warm : Rose);
}

// Tide Ledger: an office block with a notch for the road. A line of light draws the tide along its windows.
void offices(Site& s) {
    Geo& g=s.g;
    const Mat window{0x9ccbe6,.22f,.3f,1.15f,Surface::FacadeB},rooms{0xffcf9c,.24f,.24f,1.3f,Surface::FacadeB};
    constexpr float rise=8.4f,inner=11.5f,outer=13.8f;
    const float high=s.top+rise;
    s.bays(11,[&](float x,float step,int i) {
        if (!i) return; // The wings begin behind the first bay, clear of every flight.
        const float a=x-.5f*step,b=x+.5f*step;
        for (float side:{-1.f,1.f}) {
            const float low=s.free(x,side*12.6f,.5f*step) ? s.ground(x,side*12.6f)-.3f : s.under;
            if (g.fixture({step,outer-inner},high-low,{x,side*.5f*(inner+outer),low})) continue;
            const float u=step*i/60;
            s.flank(a,b,side*outer,low,high,side,i%3 ? window : rooms,{step/60,-(high-low)/83},{u,.9f});
            s.flank(a,b,side*inner,s.top-1,high,-side,rooms,{step/60,-(rise+1)/83},{u,.6f});
            g.quad({a,std::min(side*inner,side*outer),high},{b,std::min(side*inner,side*outer),high},{b,std::max(side*inner,side*outer),high},{a,std::max(side*inner,side*outer),high},Iron);
            if (s.detail==2) continue;
            g.box({b,side*(outer+.12f),.5f*(low+high)},{.34f,.3f,high-low},Zinc);
            for (float z:{s.top-.4f,high}) s.flank(a,b,side*(outer+.06f),z-.22f,z+.22f,side,Zinc,{2,1});
            constexpr int cuts=4;
            for (int k=0;k<cuts;++k) for (float y:{outer+.1f,inner-.1f}) {
                const float p=a+step*k/cuts,q=a+step*(k+1)/cuts;
                const auto tide=[&](float v) {return s.top+4.4f+2.1f*std::sin(v*.085f);};
                const float face=y>inner ? side : -side;
                V3 l{p,side*y,tide(p)},r{q,side*y,tide(q)};
                if (face>0) std::swap(l,r);
                g.quad(l,r,r+Up*.34f,l+Up*.34f,Cyan);
            }
        }
        if (i==1 && !s.plan()) for (float side:{-1.f,1.f}) g.box({a-.05f,side*.5f*(inner+outer),.5f*high},{.3f,outer-inner+.2f,high+.4f},Zinc);
    });
    // Two storeys bridge the road where it leaves the roof.
    const float x=s.crest-5;
    if (!s.mine(x)) return;
    const float low=s.top+rise,roof=low+7.2f;
    if (g.fixture({10,2*outer},roof-low,{x,0,low})) return;
    for (float toward:{-1.f,1.f}) {
        s.across(x+toward*5,outer,low,roof,toward,window,{2*outer/60,-(roof-low)/83},{.2f,.5f});
        s.flank(x-5,x+5,toward*outer,low,roof,toward,rooms,{10/60.f,-(roof-low)/83},{.1f,.5f});
        for (float z:{low+.15f,roof}) s.across(x+toward*5.08f,outer,z-.3f,z+.3f,toward,Zinc,{6,1});
    }
    g.quad({x-5,-outer,roof},{x+5,-outer,roof},{x+5,outer,roof},{x-5,outer,roof},Iron);
    g.quad({x-5,outer,low},{x+5,outer,low},{x+5,-outer,low},{x-5,-outer,low},lit(0xcfeeff,1.1f));
    s.fascia(x,low+3.7f,10.3f,s.name,2.6f,Cyan,.72f);
}

// Lost Pier: planks on rows of old piles, with lamps along both rails and two round lookouts at the end.
void pier(Site& s) {
    Geo& g=s.g;
    s.planks();
    s.bays(5.5f,[&](float x,float,int i) {
        const int sides=s.detail ? 5 : 8;
        if (s.free(x,0,1)) for (float y:{-10.3f,-5.4f,5.4f,10.3f}) {
            const float low=s.ground(x,y)-.3f;
            if (g.fixture({.7f,.7f},s.under-low,{x,y,low})) continue;
            g.cone({x,y,low},{x+(i%3-1)*.06f,y,s.under},.36f,.31f,Timber,sides,false);
            if (s.detail<2 && y>0==(i%2==0) && std::abs(y)<6) {
                const float far=std::copysign(10.3f,y);
                g.beam({x,y,low+1.1f},{x,far,s.under-1},.2f,.3f,Timber);
                g.beam({x+.25f,far,low+1.1f},{x+.25f,y,s.under-1},.2f,.3f,Timber);
            }
        }
        if (s.plan()) return;
        g.box({x,0,s.under-.3f},{.45f,22,.6f},Timber);
        if (s.detail==2) return;
        for (float side:{-1.f,1.f}) {
            // Rail posts, and a globe lamp on every fourth.
            g.box({x,side*11.16f,s.top+.1f},{.34f,.3f,2.2f},Plank);
            if (i%4!=1) continue;
            g.cone({x,side*11.3f,s.top+.6f},{x,side*11.3f,s.top+4.6f},.13f,.09f,Iron,6,false);
            g.ellipsoid({x,side*11.3f,s.top+4.9f},{.36f,.36f,.36f},Warm,8,5);
        }
    });
    const float x=s.crest-2;
    if (!s.mine(x)) return;
    for (float side:{-1.f,1.f}) {
        const float y=side*12.9f,low=s.ground(x,y)-.3f;
        if (g.fixture({2.4f,2.4f},s.top+8-low,{x,y,low})) continue;
        const int sides=s.detail==2 ? 6 : s.detail ? 8 : 14;
        g.tube({x,y,low},{x,y,s.top+4.4f},1.35f,Plank,sides,false);
        g.tube({x,y,s.top+4.4f},{x,y,s.top+6.4f},1.3f,Warm,sides,false);
        g.tube({x,y,s.top+4.1f},{x,y,s.top+4.5f},1.75f,White,sides);
        g.cone({x,y,s.top+6.4f},{x,y,s.top+9.4f},2.05f,.08f,Scarlet,sides,false);
        g.cone({x,y,s.top+6.41f},{x,y,s.top+6.2f},2.05f,1.2f,Scarlet,sides,false);
    }
    if (s.plan()) return;
    g.box({x,0,s.top+7.4f},{.5f,23.4f,1.9f},Plank);
    s.fascia(x,s.top+7.4f,.5f,s.name,1.5f,Warm,.86f);
    if (s.detail) return;
    for (int k=1;k<24;++k) {
        const float y=-11.4f+.95f*k;
        g.box({x-.4f,y,s.top+6.3f-.5f*std::sin(Pi*k/24)},{.16f,.16f,.2f},k%3 ? Warm : Rose);
    }
}

// Cinder Crates: the road runs along the top of a container yard, between stacks of uneven height.
void crates(Site& s) {
    Geo& g=s.g;
    constexpr RGB enamels[]{0xa8432f,0x2f6d8e,0xd08a2b,0x3f7d5a,0x7d8790,0x8a3f63,0x2c4d7c};
    constexpr float layer=2.59f;
    s.bays(6.3f,[&](float x,float,int i) {
        for (float side:{-1.f,1.f}) {
            const float y=side*12.6f;
            if (i<3 || !s.free(x,y,3)) continue;
            const std::uint32_t seed=mixBits(unsigned(i)*2654435761u+unsigned(side>0));
            const int layers=4+int(seed%3)-(i%5==0);
            if (g.fixture({6.06f,2.44f},layers*layer,{x,y,0})) continue;
            for (int k=0;k<layers;++k) {
                const RGB color=enamels[(seed>>(3*k))%7];
                freightBox(g.local({x+.12f*float(int(seed>>(2*k)&3)-1),y,layer*k}),side,color,false,std::max(1,s.detail));
            }
        }
    });
    // A yellow gantry holds one more box above the way down.
    const float x=s.crest-1;
    if (!s.mine(x)) return;
    s.posts(x,{1.3f,1.3f},12,Safety);
    s.block({x-.9f,-13.6f,s.top+12},{x+.9f,13.6f,s.top+13.8f},Safety);
    g.fixture({2.44f,6.06f},layer,{x,0,s.top+7});
    if (s.plan()) return;
    freightBox(g.local({x,0,s.top+7},Pi*.5f),1,0xa8432f,false,s.detail);
    for (float dx:{-1.f,1.f}) for (float y:{-2.6f,2.6f}) g.beam({x+dx,y,s.top+7+layer},{x+dx*.4f,y*.5f,s.top+12},.08f,.08f,Ink);
    s.fascia(x,s.top+12.9f,1.8f,s.name,1.35f,Ink,.9f);
    if (s.detail<2) for (float side:{-1.f,1.f}) g.box({x,side*13,s.top+14.1f},{.5f,.5f,.5f},Alarm);
}

// Night Catch: a fish market in two rows below the deck, under a fish of neon as long as a bus.
void market(Site& s) {
    Geo& g=s.g;
    constexpr std::array<std::string_view,8> goods{"SQUID","CRAB","TUNA","EEL","PRAWNS","COD","ICE","OYSTERS"};
    constexpr RGB awnings[]{0x2d6f86,0xb0453a,0xd9b25a,0x3b7a5b};
    s.bays(10,[&](float x,float step,int i) {
        for (float side:{-1.f,1.f}) {
            if (!s.free(x,side*8,.5f*step)) continue;
            const float low=s.ground(x,side*8)-.3f,wall=side*9.6f;
            s.block({x-.5f*step+.2f,std::min(side*5.4f,wall),low},{x+.5f*step-.2f,std::max(side*5.4f,wall),4.4f},White);
            if (s.plan()) continue;
            if (s.detail==2) {s.flank(x-4,x+4,wall+side*.06f,.6f,3.4f,side,lit(0xffc58a,.9f),{1,1});continue;}
            g.interior({x,wall+side*.05f,1.9f},{side,0,0},8+(i+(side>0))%4,step-1.2f,3,2.8f);
            const Mat cloth{awnings[(i+(side>0))%4],.7f,0,.05f};
            V3 a{x-.45f*step,wall,3.75f},b{x+.45f*step,wall,3.75f};
            const V3 fall{0,side*2.3f,-.75f};
            if (side>0) std::swap(a,b);
            g.quad(b+fall,a+fall,a,b,cloth);
            g.quad(a+fall,b+fall,b,a,cloth);
            g.text({x,wall+side*.1f,4},{side,0,0},Up,goods[std::size_t(i*2+(side>0))%8],.62f,side>0 ? Cyan : Warm);
            // Lanterns hang from the deck over the walk.
            if (!s.detail) for (float dx:{-.3f,0.f,.3f}) {
                const V3 p{x+dx*step,side*10.6f,s.under-3.4f-1.1f*std::abs(dx)*3};
                g.box(p+Up*.5f*(s.under-p.z),{.03f,.03f,s.under-p.z},Ink);
                g.ellipsoid(p,{.42f,.42f,.52f},lit(i%2 ? 0xff7a4a : 0xffc27a,2.4f),8,5);
            }
        }
    });
    const float x=s.crest-2;
    if (!s.mine(x)) return;
    s.posts(x,{1,1},17,Iron);
    if (s.plan()) return;
    for (float z:{8.f,17.f}) g.box({x,0,s.top+z},{.6f,25,.6f},Iron);
    // Body, tail, gill and eye, drawn once and seen from both sides.
    const auto line=[&](std::span<const V2> path,Mat m) {
        for (std::size_t k=1;k<path.size();++k) g.beam({x,path[k-1].x,s.top+12.5f+path[k-1].y},{x,path[k].x,s.top+12.5f+path[k].y},.5f,.26f,m);
    };
    std::vector<V2> body;
    const int cuts=s.detail==2 ? 6 : 14;
    for (int k=0;k<=2*cuts;++k) {
        const float t=float(k)/cuts,u=t<=1 ? t : 2-t;
        body.push_back({lerp(-9.6f,5.4f,u),(t<=1 ? 1.f : -1.f)*3.5f*std::pow(std::sin(Pi*std::min(1.f,.04f+.96f*u)),.72f)});
    }
    line(body,Cyan);
    const std::array<V2,5> tail{{{5.2f,.2f},{10,3.4f},{8.3f,0},{10,-3.4f},{5.2f,-.2f}}};
    line(tail,Rose);
    if (s.detail==2) return;
    const std::array<V2,4> gill{{{-5.6f,1.9f},{-4.9f,.7f},{-4.9f,-.7f},{-5.6f,-1.9f}}};
    line(gill,Rose);
    for (int k=0;k<3;++k) {
        const std::array<V2,3> scale{{{-2.6f+2.4f*k,1.5f},{-1.7f+2.4f*k,0},{-2.6f+2.4f*k,-1.5f}}};
        line(scale,Mint);
    }
    g.torus({x,-7.5f,s.top+13.4f},{1,0,0},.42f,.12f,Warm,12,4);
    s.fascia(x,s.top+8,.6f,s.name,1.1f,Warm,.9f);
}

// Ferry Wake: a car ferry on stilts. Cars fly in over the open bow and leave below the bridge.
void ferry(Site& s) {
    Geo& g=s.g;
    const float rail=s.top+2.4f,keel=1.9f,belt=s.top-1.6f;
    s.bays(5.5f,[&](float x,float step,int i) {
        const float a=x-.5f*step,b=x+.5f*step;
        // The bow narrows toward the front, the way a hull does.
        const auto out=[&](float v,float z) {
            const float t=sat((v-s.near)/26),bow=1-(1-t)*(1-t);
            return lerp(11.15f,lerp(11.3f,13.2f,bow),sat((z-keel)/(rail-keel)));
        };
        for (float side:{-1.f,1.f}) {
            g.fixture({step,1.2f},rail-s.top+.8f,{x,side*12.2f,s.top-.8f});
            if (s.plan()) continue;
            const auto plate=[&](float low,float high,Mat m,float lift=0) {
                V3 p{a,side*(out(a,low)+lift),low},q{b,side*(out(b,low)+lift),low},r{b,side*(out(b,high)+lift),high},t{a,side*(out(a,high)+lift),high};
                if (side>0) g.quad(q,p,t,r,m,{step/4,(high-low)/4});
                else g.quad(p,q,r,t,m,{step/4,(high-low)/4});
            };
            plate(keel,keel+1,Scarlet);
            plate(keel+1,belt,Navy);
            plate(belt,rail,White);
            if (s.detail<2) plate(belt-.12f,belt+.12f,Cyan,.03f);
            // The inside of the bulwark and its cap.
            s.flank(a,b,side*11.1f,s.top+.8f,rail,-side,White,{step/4,.5f});
            const float y0=side*11.1f,y1=side*(out(x,rail)+.1f);
            g.quad({a,std::min(y0,y1),rail},{b,std::min(y0,y1),rail},{b,std::max(y0,y1),rail},{a,std::max(y0,y1),rail},{0xb08a62,.62f});
            if (s.detail==2) continue;
            const V3 port{x,side*(out(x,belt+1.2f)+.02f),belt+1.2f};
            g.tube(port-V3{0,side*.1f,0},port+V3{0,side*.05f,0},.42f,Zinc,s.detail ? 6 : 12);
            g.tube(port,port+V3{0,side*.08f,0},.31f,Warm,s.detail ? 6 : 12);
        }
        // The bottom plate, with the passage lit from it.
        if (s.plan()) return;
        g.quad({a,11.15f,keel+.02f},{b,11.15f,keel+.02f},{b,5.6f,keel+2.6f},{a,5.6f,keel+2.6f},Scarlet);
        g.quad({a,-5.6f,keel+2.6f},{b,-5.6f,keel+2.6f},{b,-11.15f,keel+.02f},{a,-11.15f,keel+.02f},Scarlet);
        if (s.detail<2 && i%2) for (float side:{-1.f,1.f}) g.box({x,side*5.7f,keel+2.5f},{step*.7f,.16f,.12f},Warm);
    });
    // The bow is closed on both sides of the passage below the car deck.
    if (s.mine(s.near) && !s.plan()) for (float side:{-1.f,1.f}) {
        V3 in{s.near+.05f,side*5.6f,keel+2.6f},out{s.near+.05f,side*11.2f,keel};
        const float high=s.under;
        if (side>0) g.quad(out,in,{in.x,in.y,high},{out.x,out.y,high},Navy);
        else g.quad(in,out,{out.x,out.y,high},{in.x,in.y,high},Navy);
    }
    // Two bow doors stand open outside the line of flight.
    if (s.mine(s.near-3)) for (float side:{-1.f,1.f}) {
        if (g.fixture({7,.6f},s.top+1,{s.near-3.5f,side*13.1f,keel})) continue;
        const V3 hinge{s.near,side*11.4f,0},tip{s.near-7,side*13.4f,0};
        const auto leaf=[&](float low,float high,Mat outer) {
            const V3 a=hinge+Up*low,b=tip+Up*low,rise=Up*(high-low);
            g.quad(a,b,b+rise,a+rise,side>0 ? White : outer);
            g.quad(b,a,a+rise,b+rise,side>0 ? outer : White);
        };
        leaf(keel,keel+1,Scarlet);
        leaf(keel+1,belt,Navy);
        leaf(belt,rail,White);
        if (s.detail==2) continue;
        g.beam(tip+Up*rail,hinge+Up*rail,.3f,.3f,Cyan);
        for (float z:{keel,belt,rail-1.2f}) g.beam(hinge+Up*z,tip+Up*z,.34f,.3f,Zinc);
    }
    const float x=s.crest-4.5f;
    if (!s.mine(x)) return;
    const float low=s.top+7,deck=low+5.6f;
    for (float side:{-1.f,1.f}) s.block({x-4,std::min(side*11.4f,side*13.2f),s.top-1},{x+4,std::max(side*11.4f,side*13.2f),low},White);
    if (g.fixture({9,27.4f},5.6f,{x,0,low})) {
        g.fixture({6,17},3.2f,{x-.6f,0,deck});
        return;
    }
    Mat cabin{0xffdcae,.3f,.16f,1.2f,Surface::FacadeA};
    cabin.shelter=std::uint8_t(Cover::Plaster);
    for (float toward:{-1.f,1.f}) {
        s.across(x+toward*4.5f,13.7f,low,deck,toward,cabin,{27.4f/48,-2/12.f},{0,2/12.f});
        s.flank(x-4.5f,x+4.5f,toward*13.7f,low,deck,toward,cabin,{9/48.f,-2/12.f},{0,2/12.f});
        for (float z:{low,low+2.8f,deck}) s.across(x+toward*4.62f,13.8f,z-.32f,z+.32f,toward,White,{6,1});
    }
    g.quad({x-4.5f,13.7f,low},{x+4.5f,13.7f,low},{x+4.5f,-13.7f,low},{x-4.5f,-13.7f,low},lit(0xffe2b4,1.1f));
    g.quad({x-4.5f,-13.7f,deck},{x+4.5f,-13.7f,deck},{x+4.5f,13.7f,deck},{x-4.5f,13.7f,deck},Cement);
    // Wheelhouse, funnels and mast.
    g.box({x-.6f,0,deck+1.6f},{6,17,3.2f},White);
    g.box({x-.6f,0,deck+2},{6.2f,17.2f,1.2f},glass(0x1b3a4a));
    s.fascia(x-.6f,deck+3.9f,.4f,s.name,1.7f,Cyan,.8f);
    for (float side:{-1.f,1.f}) {
        const V3 foot{x+2.6f,side*10.8f,deck};
        const int sides=s.detail ? 8 : 16;
        g.cone(foot,foot+Up*6.4f,1.7f,1.4f,Scarlet,sides,false);
        g.tube(foot+Up*3.1f,foot+Up*4.5f,1.66f,White,sides,false);
        g.tube(foot+Up*6.4f,foot+Up*7.2f,1.45f,Ink,sides);
    }
    g.cone({x,0,deck+3.2f},{x,0,deck+11},.24f,.1f,White,6,false);
    if (s.detail<2) {
        g.box({x,0,deck+8},{.4f,4.6f,.3f},White);
        g.box({x,0,deck+11.1f},{.4f,.4f,.4f},Alarm);
    }
}

// Empty Bins: two rows of grain silos carry the road. It leaves below the loading chutes.
void silos(Site& s) {
    Geo& g=s.g;
    s.bays(7.5f,[&](float x,float,int i) {
        for (float side:{-1.f,1.f}) {
            const float y=side*7.7f,low=s.ground(x,y)-.3f;
            if (!s.free(x,y,3)) continue;
            if (g.fixture({5.8f,5.8f},s.under-low,{x,y,low})) continue;
            const Mat shell=laid(Cover::Cast,(i+(side>0))%4==1 ? 0xc9a27a : 0xc3c2b8,.7f);
            const int sides=s.detail==2 ? 8 : s.detail ? 12 : 22;
            g.cone({x,y,low},{x,y,s.under-1.2f},3.35f,3.35f,shell,sides,false);
            g.cone({x,y,s.under-1.2f},{x,y,s.under},3.35f,2.5f,Zinc,sides,false);
            if (s.detail==2) continue;
            for (float z:{3.4f,6.8f,10.2f}) if (z<s.under-1.4f) g.tube({x,y,z},{x,y,z+.16f},3.42f,Zinc,sides,false);
            const char digit[2]{char('0'+(i*2+(side>0))%10),0};
            g.text({x,side*(7.7f+3.5f),6.1f},{side,0,0},Up,std::string_view(digit,1),2.6f,{0x4a4f50,.7f},.8f);
            if (i%2) g.box({x,side*11.2f,.5f*s.under},{.5f,.12f,s.under-1},Warm);
        }
    });
    // An elevator tower on each side and the conveyor bridge between them.
    const float x=s.crest-2,low=s.top+9;
    if (!s.mine(x)) return;
    constexpr Mat sheet{0x8f9a96,.5f,.45f,.02f,Surface::Metal};
    s.posts(x,{4,2.3f},17,sheet,12.8f);
    s.block({x-1.8f,-13.8f,low},{x+1.8f,13.8f,low+3.4f},sheet);
    if (s.plan()) return;
    for (float toward:{-1.f,1.f}) s.across(x+toward*1.84f,11,low+2.2f,low+3,toward,Warm,{1,1});
    s.fascia(x,low+1.15f,3.7f,s.name,1.7f,lit(0xffe9c8,2.4f),.86f);
    for (float side:{-1.f,1.f}) {
        const float y=side*12.8f;
        g.cone({x,y,s.top+17},{x,y,s.top+19.4f},2.2f,.4f,Zinc,s.detail ? 4 : 8,false);
        g.box({x,y,s.top+19.5f},{.5f,.5f,.4f},Alarm);
        if (s.detail<2) for (float z=1;z<s.top+16;z+=4.2f) g.box({x-2.04f,y,z+1},{.1f,.9f,1.5f},Warm);
    }
    // Chutes end high above the road.
    const int sides=s.detail ? 6 : 12;
    for (float y:{-5.5f,0.f,5.5f}) {
        g.cone({x,y,low-1.1f},{x,y,low},.55f,1.5f,Safety,sides,false);
        g.tube({x,y,low-2.1f},{x,y,low-1.1f},.55f,Safety,sides);
    }
}

// Gate Watch: a toll gate in the sky, with a lookout at each end of its canopy.
void toll(Site& s) {
    Geo& g=s.g;
    constexpr Mat concrete=laid(Cover::Cast,0xd3d1c9,.66f,.02f);
    // Ribs of light run up both sides of the deck like the bars of a barrier.
    if (!s.plan() && s.detail<2) s.bays(5.5f,[&](float x,float,int i) {
        for (float side:{-1.f,1.f}) {
            g.beam({x-1.4f,side*11.14f,s.under-1.6f},{x+1.4f,side*11.14f,s.top+.8f},.16f,.9f,i%2 ? Scarlet : White);
            if (i%4==2) g.box({x,side*11.3f,s.top+1},{.3f,.3f,.3f},i%8==2 ? Alarm : Mint);
        }
    });
    const float x=s.crest-7,low=s.top+7.2f;
    if (!s.mine(x)) return;
    s.posts(x,{2.6f,2},14,concrete,12.8f);
    s.block({x-6,-13.9f,low},{x+6,13.9f,low+1.5f},concrete);
    if (s.plan()) return;
    g.quad({x-5.8f,13.6f,low-.02f},{x+5.8f,13.6f,low-.02f},{x+5.8f,-13.6f,low-.02f},{x-5.8f,-13.6f,low-.02f},lit(0xdff2ff,1.5f));
    for (float toward:{-1.f,1.f}) s.across(x+toward*6.04f,13.9f,low+.1f,low+.35f,toward,Cyan,{1,1});
    s.fascia(x,low+2.6f,.5f,s.name,1.9f,Cyan,.84f);
    g.box({x,0,low+2.6f},{.4f,19,2.2f},Iron);
    for (int k=-1;k<=1;++k) {
        const V3 p{x-6.1f,6.8f*k,low-.9f};
        g.box(p,{.3f,1.9f,1.7f},Ink);
        if (s.detail==2) continue;
        // An open lane: a green arrow that points down.
        g.box(p+V3{-.17f,0,.25f},{.05f,.26f,.8f},Mint);
        for (float side:{-1.f,1.f}) g.beam(p+V3{-.17f,0,-.55f},p+V3{-.17f,side*.55f,0},.05f,.24f,Mint);
    }
    for (float side:{-1.f,1.f}) {
        const V3 foot{x,side*12.8f,s.top+14};
        const int sides=s.detail ? 8 : 12;
        g.cone(foot,foot+Up*.9f,1.3f,2.5f,concrete,sides,false);
        g.cone(foot+Up*.9f,foot+Up*3.5f,2.5f,2.9f,{0xffd9a0,.2f,.2f,1.7f,Surface::Glass},sides,false);
        g.cone(foot+Up*3.5f,foot+Up*4.2f,3.3f,2.6f,Iron,sides);
        g.cone(foot+Up*4.2f,foot+Up*8.5f,.12f,.04f,White,5,false);
        g.box(foot+Up*8.6f,{.36f,.36f,.36f},Alarm);
        // The barrier arm stands up beside its lane.
        g.beam({x-7,side*11.3f,s.top+.9f},{x-9.2f,side*11.6f,s.top+6.6f},.18f,.18f,White);
        for (int k=0;k<3;++k) g.beam(lerp(V3{x-7,side*11.3f,s.top+.9f},V3{x-9.2f,side*11.6f,s.top+6.6f},.2f+.28f*k),
                                    lerp(V3{x-7,side*11.3f,s.top+.9f},V3{x-9.2f,side*11.6f,s.top+6.6f},.32f+.28f*k),.22f,.22f,Scarlet);
    }
}

// Mint Signal: a railway bridge without rails. Every signal on it shows clear.
void signals(Site& s) {
    Geo& g=s.g;
    constexpr Mat truss{0x2f5247,.46f,.5f,.02f,Surface::Metal};
    const float low=s.under-3;
    const auto head=[&](V3 p,float turn) {
        Geo lamp=g.local(p,turn);
        lamp.box({.12f,0,0},{.2f,1.3f,3.4f},Ink);
        if (s.detail==2) {lamp.box({-.02f,0,-.95f},{.1f,.8f,.8f},Mint);return;}
        const int sides=s.detail ? 6 : 12;
        for (int k=0;k<3;++k) {
            const float z=1.05f-1.05f*k;
            lamp.tube({.02f,0,z},{-.08f,0,z},.42f,k==2 ? Mint : Mat{k ? 0x4a3a16u : 0x461a17u,.4f},sides);
            lamp.box({-.24f,0,z+.44f},{.5f,.9f,.06f},Ink);
        }
    };
    s.bays(7.5f,[&](float x,float step,int i) {
        if (s.plan()) return;
        const float a=x-.5f*step,b=x+.5f*step;
        for (float side:{-1.f,1.f}) {
            const float y=side*10.7f;
            g.beam({a,y,low},{b,y,low},.5f,.5f,truss);
            g.beam({a,y,s.under-.1f},{x,y,low},.32f,.4f,truss);
            g.beam({x,y,low},{b,y,s.under-.1f},.32f,.4f,truss);
            if (s.detail<2) g.box({a,y,.5f*(low+s.under)},{.3f,.34f,3},truss);
        }
        if (s.detail<2) g.box({x,0,low},{.4f,21.4f,.4f},truss);
        const float side=i%2 ? 1.f : -1.f;
        if (i<8 || i%2) return;
        g.box({x,side*11.8f,s.top+2.2f},{.3f,.3f,6.6f},Iron);
        head({x,side*11.8f,s.top+7},0);
    });
    const float x=s.crest-2;
    if (!s.mine(x)) return;
    s.posts(x,{1.1f,1.1f},10.5f,truss);
    if (g.fixture({1.4f,26},1.8f,{x,0,s.top+8.8f})) return;
    for (float z:{8.8f,10.6f}) for (float dx:{-.6f,.6f}) g.box({x+dx,0,s.top+z},{.22f,26,.22f},truss);
    if (s.detail<2) for (int k=0;k<13;++k) for (float dx:{-.6f,.6f}) {
        const float y=-13.f+2*k;
        g.beam({x+dx,y,s.top+8.8f},{x+dx,y+1,s.top+10.6f},.14f,.14f,truss);
        g.beam({x+dx,y+1,s.top+10.6f},{x+dx,y+2,s.top+8.8f},.14f,.14f,truss);
    }
    for (float y:{-7.f,0.f,7.f}) head({x-1,y,s.top+12.6f},0);
    g.box({x-.75f,0,s.top+9.7f},{.12f,17,1.5f},Ink);
    g.box({x+.75f,0,s.top+9.7f},{.12f,17,1.5f},Ink);
    s.fascia(x,s.top+9.7f,1.66f,s.name,1.25f,Mint,.9f);
}

// Bronze Beam: a tower that never got its walls. A crane still holds the last girder over the way down.
void frame(Site& s) {
    Geo& g=s.g;
    s.bays(11,[&](float x,float step,int i) {
        const std::uint32_t seed=mixBits(unsigned(i)*40503u+7);
        for (float side:{-1.f,1.f}) {
            for (float y:{5.6f,12.4f}) {
                // The outer columns rise past the deck, no two bays to the same height.
                const float high=y>6 && i>3 ? s.top+2.5f+float((seed>>(side>0 ? 3 : 7))%5)*1.5f : s.under;
                if (!s.free(x,side*y,.6f)) continue;
                const float low=s.ground(x,side*y)-.3f;
                if (g.fixture({.9f,.9f},high-low,{x,side*y,low})) continue;
                g.box({x,side*y,.5f*(low+high)},{.16f,.8f,high-low},Bronze);
                for (float dx:{-.4f,.4f}) g.box({x+dx,side*y,.5f*(low+high)},{.12f,.8f,high-low},Bronze);
                if (s.detail<2 && high>s.top+4) g.box({x,side*y,high+.15f},{1.2f,1.2f,.3f},Safety);
            }
            if (s.plan() || s.detail==2) continue;
            for (float z:{3.4f,s.under-.35f}) {
                g.box({x,side*9,z},{.4f,7.2f,.5f},Bronze);
                g.box({x,side*12.4f,z},{step,.36f,.5f},Bronze);
            }
            // A few floors are down already, with work lights and sheets of steel on them.
            if (seed>>(side>0 ? 11 : 12)&1) {
                g.box({x,side*9,3.75f},{step,6.8f,.2f},Cement);
                g.box({x+2,side*8.6f,4.05f},{3,1.6f,.4f},Zinc);
                g.box({x-3,side*11.2f,4.9f},{.3f,.9f,.6f},lit(0xfff1cf,3));
            }
        }
    });
    // The crane stands beside the deck. Its boom reaches back over the end of it.
    const float mast=s.crest-26,y=-13.1f,high=s.top+31;
    if (s.mine(mast)) {
        const float low=s.ground(mast,y)-.3f;
        if (!g.fixture({1.7f,1.7f},high-low,{mast,y,low})) {
            for (float dx:{-.75f,.75f}) for (float dy:{-.75f,.75f}) g.box({mast+dx,y+dy,.5f*(low+high)},{.2f,.2f,high-low},Safety);
            if (s.detail<2) for (float z=low;z<high-2;z+=2.5f) {
                const float d=int((z-low)/2.5f)%2 ? .75f : -.75f;
                for (float dy:{-.75f,.75f}) g.beam({mast-d,y+dy,z},{mast+d,y+dy,z+2.5f},.1f,.1f,Safety);
                for (float dx:{-.75f,.75f}) g.beam({mast+dx,y-d,z},{mast+dx,y+d,z+2.5f},.1f,.1f,Safety);
            }
            const V3 hub{mast,y,high};
            const V3 hook{s.crest,0,high+1.4f},reach=unit(hook-(hub+Up*1.4f)),tip=hub+Up*1.4f+reach*44,tail=hub+Up*1.4f-reach*13;
            g.box(hub+V3{0,1.6f,.6f},{2,1.7f,2.2f},White);
            g.beam(tail,tip,.9f,.9f,Safety);
            g.beam(hub+Up*1.4f,hub+Up*8,.5f,.5f,Safety);
            for (const V3& end:{lerp(hub+Up*1.4f,tip,.72f),tail}) g.beam(hub+Up*8,end,.12f,.12f,Ink);
            g.box(tail-Up*1.2f,{2.6f,2.6f,2.4f},Cement);
            for (const V3& p:{tip,hub+Up*8.2f}) g.box(p+Up*.6f,{.5f,.5f,.5f},Alarm);
        }
    }
    const float x=s.crest;
    if (!s.mine(x-1)) return;
    if (g.fixture({1.2f,26},2.2f,{x,0,s.top+8.4f})) return;
    // The girder with the name, and its slings.
    const float z=s.top+9.5f;
    g.box({x,0,z},{.3f,26,2.2f},Bronze);
    for (float dz:{-1.1f,1.1f}) g.box({x,0,z+dz},{1.2f,26,.24f},Bronze);
    s.fascia(x,z,.3f,s.name,1.45f,lit(0xffd39a,2.6f),.9f);
    for (float side:{-1.f,1.f}) {
        g.beam({x,side*9,z+1.2f},{x,0,high-2},.1f,.1f,Ink);
        g.box({x,side*12.6f,z-1.4f},{.4f,.4f,.4f},Alarm);
    }
    g.beam({x,0,high-2},{x,0,high+1.2f},.12f,.12f,Ink);
}

// Fir Bend: a trestle of whole trunks between tall firs, with a gate of logs at its end.
void trestle(Site& s) {
    Geo& g=s.g;
    constexpr Mat trunk{0x6b4a30,.82f,0,.02f},cut{0xc79a63,.7f,0,.03f};
    s.planks();
    s.bays(8,[&](float x,float step,int i) {
        const int sides=s.detail ? 5 : 9;
        const bool stands=s.free(x,0,1);
        for (float side:{-1.f,1.f}) {
            for (float y:{5.6f,10.4f}) {
                const float low=s.ground(x,side*y)-.3f;
                if (!stands || g.fixture({.95f,.95f},s.under-low,{x,side*y,low})) continue;
                g.cone({x,side*(y+(y>6 ? .5f : 0)),low},{x,side*(y-(y>6 ? .6f : 0)),s.under-.4f},.46f,.36f,trunk,sides,false);
            }
            if (!s.plan() && stands && s.detail<2) {
                const float low=s.ground(x,side*8);
                for (float z:{low+1,low+.5f*(s.under-low)}) {
                    const float rise=.5f*(s.under-low)-1.4f;
                    g.beam({x,side*5.6f,z},{x,side*10.3f,z+rise},.24f,.34f,trunk);
                    g.beam({x+.3f,side*10.3f,z},{x+.3f,side*5.6f,z+rise},.24f,.34f,trunk);
                }
            }
            if (s.plan()) continue;
            g.tube({x-.5f*step,side*10.6f,s.under-.35f},{x+.5f*step,side*10.6f,s.under-.35f},.34f,trunk,sides,false);
            if (s.detail<2) g.tube({x-.5f*step,side*11.16f,s.top+1.02f},{x+.5f*step,side*11.16f,s.top+1.02f},.2f,cut,sides,false);
        }
        if (!s.plan()) g.tube({x,-11.6f,s.under-.75f},{x,11.6f,s.under-.75f},.36f,trunk,sides);
        // Firs stand close on both sides and look over the rail.
        for (float side:{-1.f,1.f}) {
            Rng rng{mixBits(unsigned(i)*977u+unsigned(side>0))};
            const V2 p{x+rng.range(-2.5f,2.5f),side*13.6f};
            if (i<2 || i%3==int(side>0) || !s.free(p.x,p.y,2)) continue;
            fir(g,{p,s.ground(p.x,p.y)},rng.range(17,24),s.detail,rng);
        }
    });
    const float x=s.crest-2;
    if (!s.mine(x)) return;
    const int sides=s.detail ? 7 : 14;
    for (float side:{-1.f,1.f}) {
        const float y=side*12.5f,low=s.ground(x,y)-.3f;
        if (g.fixture({1.7f,1.7f},s.top+9-low,{x,y,low})) continue;
        g.cone({x,y,low},{x,y,s.top+9.2f},.95f,.8f,trunk,sides);
        g.ellipsoid({x-1.2f,side*11.6f,s.top+5.4f},{.34f,.34f,.46f},Warm,8,5);
        g.beam({x,y,s.top+6.2f},{x-1.2f,side*11.6f,s.top+6},.12f,.12f,Iron);
    }
    if (s.plan()) return;
    for (float z:{7.4f,10.f}) {
        g.tube({x,-14.2f,s.top+z},{x,14.2f,s.top+z},.62f,trunk,sides,false);
        for (float side:{-1.f,1.f}) g.tube({x,side*14.2f,s.top+z},{x,side*14.24f,s.top+z},.62f,cut,sides);
    }
    g.box({x,0,s.top+8.7f},{.36f,17,1.7f},cut);
    s.fascia(x,s.top+8.7f,.36f,s.name,1.5f,Warm,1);
}

} // namespace

bool westCarries(const Jump& j) {
    switch (j.landing.style) {
    case 1: case 3: case 4: case 6: case 30: case 31: return true;
    default: return false;
    }
}

DeckPaint westPaint(const Jump& j,DeckPaint paint) {
    constexpr Mat boards{0x8d7152,.78f,0,.02f};
    if (j.landing.length<=0) return paint;
    switch (j.landing.style) {
    case 0: paint.shell={0x2f5247,.46f,.5f,.02f,Surface::Metal};paint.glow=Mint;break;
    case 1: paint.shell=laid(Cover::Cast,0xc3c2b8,.7f);paint.glow=Warm;break;
    case 2: paint.shell=laid(Cover::Cast,0xd3d1c9,.66f,.02f);paint.glow=Cyan;break;
    case 3: paint.shell=Stone;paint.trim=Brass;paint.glow=Warm;break;
    case 4: paint.shell={0x2b2036,.5f,.1f,.03f,Surface::Concrete};paint.glow=Rose;break;
    case 5: paint.shell=Zinc;paint.glow=Cyan;break;
    case 6: paint.road=boards;paint.shell=Plank;paint.trim=Timber;paint.soffit=Timber;paint.glow=Warm;break;
    case 7: paint.glow=lit(0xffa63a,2.4f);break;
    case 8: paint.shell={0x24505f,.44f,.3f,.03f,Surface::Metal};paint.glow=Cyan;break;
    case 9: paint.shell=White;paint.glow=Cyan;break;
    case 30: paint.shell=Bronze;paint.glow=Warm;break;
    case 31: paint.road=boards;paint.shell={0x6b4a30,.82f,0,.02f};paint.trim=Plank;paint.soffit=Timber;paint.glow=Warm;break;
    default: break;
    }
    return paint;
}

void westLanding(Geo g,const City& city,const Cell& cell,const Jump& j,int detail) {
    Site site{g,city,cell,j,detail};
    switch (j.landing.style) {
    case 0: signals(site);break;
    case 1: silos(site);break;
    case 2: toll(site);break;
    case 3: vault(site);break;
    case 4: cinema(site);break;
    case 5: offices(site);break;
    case 6: pier(site);break;
    case 7: crates(site);break;
    case 8: market(site);break;
    case 9: ferry(site);break;
    case 30: frame(site);break;
    case 31: trestle(site);break;
    default: break;
    }
}

} // namespace night

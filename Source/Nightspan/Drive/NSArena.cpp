#include "NSCoachwork.h"
#include "NSSpeedway.h"

// Everything that rises around the Speedway: stands and their crowd, pit building, race control, screens, masts and paddock.
// Frames start at the paving. Along the track, +x runs with the viewer's right hand reversed: seen from the track, x grows to the left.
namespace night {
namespace {

constexpr Mat shellWhite{0xc3cace,.36f,.12f}, shellDark{0x2a343b,.42f,.2f}, cladding{0x59646d,.45f,.42f,0,Surface::Metal};
constexpr Mat frame=steel(0x8a979f,.31f), dark=steel(0x20292f,.42f), black{0x0c1013,.5f,.1f};
constexpr Mat concrete=laid(Cover::Cast,0x918e87,.72f,.035f), paleConcrete=laid(Cover::Cast,0xaba8a0,.68f,.045f);
constexpr Mat warm=lit(0xffd7a0,3.1f), cold=lit(0xdcefff,3.4f), coral=lit(0xff3f55,5.f), ice=lit(0x9fe8ff,4.4f);
constexpr Mat pane{0x4f7180,1,0,.17f,Surface::Shade};
constexpr V3 Outward{1,0,0}, Inward{-1,0,0}; // Reading directions on a wall seen from behind the stands, and from the track.

// Section colours repeat along the stands, on the seats and over the stairs.
constexpr std::array<RGB,4> Sections{0xff3f55,0x26c8f2,0xf2f5f0,0xffb02e};

// The city's houses each run a pair of cars. The co-operative from West Quay keeps the number on Locker 814.
struct Team {std::string_view name; RGB color,ink; int number;};
constexpr std::array<Team,9> Teams{{
    {"VESPER",0x12a89f,0xffffff,7},{"KITE",0xd7263d,0xffffff,21},{"HELIX",0x6d45c0,0xffffff,33},
    {"WAKEBELL",0x1fa7c9,0xffffff,12},{"RIMEHOOK",0x2f62c8,0xffffff,40},{"SALTGLASS",0xc24a90,0xffffff,5},
    {"FATHOMFOLD",0xe8802a,0xffffff,68},{"THREE LADLES",0xa81e1a,0xffe2b0,3},{"WEST QUAY CO-OP",0xe9e6da,0xffffff,81}
}};
constexpr bool pale(const Team& team) {return team.color==0xe9e6da;}
// Daylight never falls on letters, so white ones need glow of their own or they turn dark grey by day.
constexpr Mat painted=lit(0xffffff,2.4f);
constexpr Mat lettering(const Team& team) {return pale(team) ? Mat{0x1b2429,.4f} : painted;}

// Two ribs bound a bay. Neighbours share a rib, so the bow of the front stretch closes without a seam.
struct Rib {V3 foot; V2 out;}; // Front edge on the paving, and the way in from there.
struct Bay {
    Rib a,b;
    unsigned seed=0;
    int index=0;
    bool first=false,last=false; // Ends of a run get a side wall.
    V3 at(float u,float y,float z) const {
        return lerp(a.foot+V3{a.out*y,z},b.foot+V3{b.out*y,z},u);
    }
    float width(float y) const {return len((at(1,y,0)-at(0,y,0)).xy());}
    Frame middle(float y=0,float z=0) const {
        const V3 p=at(0,y,z),q=at(1,y,z);
        return pose((p+q)*.5f,heading((q-p).xy()));
    }
};

struct Tier {
    int rows=0;
    float y=0,z=0,depth=.9f,rise=.42f,steepen=0; // Each row stands a little higher than the last.
    V2 row(float i) const {return {y+depth*i,z+rise*i+.5f*steepen*i*i};}
};

struct StandPlan {
    Tier lower,upper;
    bool roof=false;
    float back() const {return (upper.rows ? upper : lower).row(float((upper.rows ? upper : lower).rows)).x;}
    float top() const {return (upper.rows ? upper : lower).row(float((upper.rows ? upper : lower).rows)).y;}
};
// The outer wall rises with the banking, so the first row starts above its top and sees the cars.
constexpr StandPlan MainTiers{{17,2.6f,7.4f,.92f,.40f,.012f},{21,14.6f,22.2f,.88f,.60f,.006f},true};
constexpr StandPlan TurnTiers{{23,3.f,12.4f,.95f,.52f,.010f},{},false};
constexpr StandPlan BackTiers{{24,2.6f,3.4f,.92f,.44f,.010f},{},false};

void face(Geo g,const Bay& bay,float y0,float z0,float y1,float z1,Mat m,float u0=0,float u1=1,float repeat=.5f) {
    // Visible from the track and from above when the band climbs away from it.
    const float w=bay.width(y0)*(u1-u0),h=std::hypot(y1-y0,z1-z0);
    g.quad(bay.at(u0,y0,z0),bay.at(u1,y0,z0),bay.at(u1,y1,z1),bay.at(u0,y1,z1),m,{w*repeat,h*repeat});
}
void backFace(Geo g,const Bay& bay,float y0,float z0,float y1,float z1,Mat m,float u0=0,float u1=1,float repeat=.5f) {
    const float w=bay.width(y0)*(u1-u0),h=std::hypot(y1-y0,z1-z0);
    g.quad(bay.at(u1,y0,z0),bay.at(u0,y0,z0),bay.at(u0,y1,z1),bay.at(u1,y1,z1),m,{w*repeat,h*repeat});
}

// One spectator. The track only ever sees the front, a shoulder and the top of the head.
struct Seat {V3 p; V2 side,front; unsigned key; int far;}; // Rows count as 0 close, 1 or 2 far.
void spectator(Geo g,const Seat& seat,RGB shirt) {
    constexpr RGB skins[]{0x8c5541,0xce9069,0xe0a981,0x754636,0xb97c58};
    constexpr RGB hairs[]{0x1b1716,0x3b2a20,0x14161a,0x8a6b43,0xd8d6d0};
    const unsigned k=seat.key;
    const bool standing=k%5==0;
    const float s=.94f+.12f*float(k>>4&15)/15.f,lean=.05f*float(int(k>>8&7)-3)/3.f;
    const float hip=(standing ? .84f : .44f)*s,neck=hip+.56f*s,crown=neck+.29f*s;
    const V3 r{seat.side,0},f{seat.front,0},c=seat.p+r*lean;
    const float light=.07f+.05f*float(k>>12&3);
    const Mat coat{shirt,.8f,0,light},trousers{k&64 ? 0x2b3038u : 0x4b4a47u,.85f,0,.05f};
    const Mat skin{skins[(k>>16)%5],.7f,0,.10f},hair{k&2048 ? shirt : hairs[(k>>20)%5],.8f,0,.05f};
    if (seat.far) {
        g.quad(c-r*.20f+Up*(hip-.12f),c+r*.20f+Up*(hip-.12f),c+r*.23f+Up*neck,c-r*.23f+Up*neck,coat);
        if (seat.far==2) g.tri(c-r*.11f+Up*(crown-.03f),c+Up*(neck-.05f),c+r*.11f+Up*(crown-.03f),skin);
        else g.quad(c-r*.10f+Up*neck+f*.02f,c+r*.10f+Up*neck+f*.02f,c+r*.09f+Up*crown,c-r*.09f+Up*crown,skin);
        return;
    }
    // Both halves of the chest turn a little away from each other, which keeps a light and a dark side.
    const V3 low=c+f*.13f+Up*hip,high=c+f*.10f+Up*neck;
    g.quad(c-r*.17f+Up*hip,low,high,c-r*.23f+Up*(neck-.05f),coat);
    g.quad(low,c+r*.17f+Up*hip,c+r*.23f+Up*(neck-.05f),high,coat);
    if (standing) g.quad(c-r*.15f,c+r*.15f,c+r*.17f+f*.05f+Up*hip,c-r*.17f+f*.05f+Up*hip,trousers);
    else g.quad(c-r*.17f+f*.52f+Up*(hip+.02f),c+r*.17f+f*.52f+Up*(hip+.02f),c+r*.16f+f*.08f+Up*(hip+.12f),c-r*.16f+f*.08f+Up*(hip+.12f),trousers);
    const V3 chin=c+f*.07f+Up*(neck-.02f),brow=c+f*.08f+Up*(crown-.09f);
    g.quad(chin-r*.07f,chin+r*.07f,brow+r*.09f,brow-r*.09f,skin);
    g.quad(brow-r*.10f,brow+r*.10f,c-f*.06f+r*.09f+Up*(crown+.02f),c-f*.06f-r*.09f+Up*(crown+.02f),hair);
    if (k%7==1) for (float t:{-1.f,1.f}) { // Both arms up.
        const V3 a=c+r*(t*.22f)+Up*(neck-.06f),b=c+r*(t*.30f)+f*.12f+Up*(neck+.52f);
        g.quad(a-r*.045f,a+r*.045f,b+r*.035f,b-r*.035f,coat);
    } else if (k%11==3) { // A phone held up to the cars.
        const V3 a=c+r*.12f+f*.34f+Up*(neck+.02f);
        g.quad(a-r*.04f-Up*.07f,a+r*.04f-Up*.07f,a+r*.04f+Up*.07f,a-r*.04f+Up*.07f,lit(0xcfe6ff,1.6f));
    }
}

// Whole blocks lean towards one team, and everyone else wears what they own.
RGB shirtOf(unsigned block,unsigned key) {
    constexpr RGB plain[]{0x2c333c,0x6d6a64,0xb9b4a6,0x34506a,0x7a3b32,0x8a7a4e,0x4d5a4b,0xd3d0c8};
    return key%100<40 ? Teams[block%Teams.size()].color : plain[(key>>7)%8];
}

constexpr float Aisle=1.3f;

void tier(Geo g,const Bay& bay,const Tier& t,int detail,bool front) {
    const unsigned block=mixBits(bay.seed+(front ? 11u : 47u));
    const RGB section=Sections[std::size_t(bay.index/2)%Sections.size()];
    const Mat seatLine=lit(section,1.5f);
    if (detail==2) {
        // From afar the rows merge into bands, with the crowd's mean colour broken up by section.
        constexpr int bands=4,blocks=5;
        for (int j=0;j<bands;++j) {
            const V2 p=t.row(float(t.rows*j)/bands),q=t.row(float(t.rows*(j+1))/bands);
            for (int i=0;i<blocks;++i) {
                const unsigned k=mixBits(block+unsigned(j*blocks+i)*131u);
                const RGB tone=mixColor(0x57595a,shirtOf(block+unsigned(i/3),k),.24f+.16f*float(k>>9&3)/3.f);
                face(g,bay,p.x,p.y+.5f,q.x,q.y+.5f,{tone,.9f,0,.10f},float(i)/blocks,float(i+1)/blocks);
            }
        }
        return;
    }
    for (int i=0;i<t.rows;++i) {
        const V2 p=t.row(float(i)),q=t.row(float(i+1));
        face(g,bay,p.x,i ? t.row(float(i)).y-(p.y-t.row(float(i-1)).y) : p.y-.5f,p.x,p.y,concrete);
        face(g,bay,p.x,p.y,q.x,p.y,paleConcrete);
        const float w=bay.width(p.x),aisle=.5f*Aisle/w;
        // Seat backs carry a thin light, the rows glow between the people.
        face(g,bay,q.x-.10f,p.y+.10f,q.x-.05f,p.y+.36f,{tint(section,.55f),.5f,0,.10f},aisle,1-aisle);
        if (detail==0 || i%2==0) face(g,bay,q.x-.12f,p.y+(detail ? .30f : .36f),q.x-.12f,p.y+(detail ? .52f : .42f),seatLine,aisle,1-aisle);
        if (detail==0 && front) for (float side:{0.f,1.f}) {
            const float u0=side ? 1-aisle : 0,u1=side ? 1 : aisle;
            face(g,bay,p.x,p.y,p.x+.46f,p.y+.21f,concrete,u0,u1);
            face(g,bay,p.x+.02f,p.y+.02f,p.x+.05f,p.y+.05f,lit(0xffe2b0,1.6f),u0,u1);
        }
        const float pitch=detail ? 1.05f : front ? .60f : .68f;
        const int places=int((w-Aisle)/pitch);
        const V2 side=unit((bay.at(1,p.x,0)-bay.at(0,p.x,0)).xy()),facing=-1.f*unit(bay.a.out+bay.b.out);
        for (int s=0;s<places;++s) {
            const unsigned k=mixBits(block*31u+unsigned(i)*977u+unsigned(s)*59u);
            if (k%100>=88) continue;
            const float u=aisle+(1-2*aisle)*(float(s)+.5f)/float(places);
            const V3 at=bay.at(u,p.x+.52f,p.y)+V3{side*(.06f*float(int(k>>5&7)-3)/3.f),0};
            const RGB shirt=shirtOf(block+unsigned(s/9+i/7*3),k);
            if (!detail) {spectator(g,{at,side,facing,k,!front || i>8 ? 2 : i>3},shirt); continue;}
            const V3 r{side*.34f,0};
            const float h=.95f+.3f*float(k>>10&3)/3.f;
            g.quad(at-r+Up*.35f,at+r+Up*.35f,at+r*.5f+Up*h,at-r*.5f+Up*h,{mixColor(shirt,0x8a6250,.22f),.85f,0,.10f});
        }
    }
}

void rail(Geo g,V3 a,V3 b,int panels,Mat m=frame) {
    const V3 half=unit(b-a)*.028f,rise=Up*.028f,middle=Up*.55f;
    g.beam(a+Up*1.08f,b+Up*1.08f,.05f,.05f,m);
    g.quad(a+middle-rise,b+middle-rise,b+middle+rise,a+middle+rise,m);
    for (int i=0;i<=panels;++i) {
        const V3 p=lerp(a,b,float(i)/float(panels));
        g.quad(p-half,p+half,p+half+Up*1.08f,p-half+Up*1.08f,m);
    }
}

// The wing over the stand, thick over the masts and thin at its lit lip.
struct Wing {
    static constexpr float lip=1.2f,tail=41;
    static float y(float t) {return lerp(lip,tail,t);}
    static float under(float t) {return 42.8f-1.8f*t*t-2.2f*std::pow(std::max(0.f,1-2.2f*t),2.f);}
    static float over(float t) {return under(t)+.32f+2.f*std::pow(std::max(0.f,std::sin(Pi*std::pow(t,.72f))),1.2f);}
};

void wing(Geo g,const Bay& bay,int detail) {
    const int n=detail==0 ? 16 : detail==1 ? 8 : 4;
    for (int i=0;i<n;++i) {
        const float s=float(i)/n,t=float(i+1)/n;
        face(g,bay,Wing::y(s),Wing::over(s),Wing::y(t),Wing::over(t),shellWhite);
        // Every third band of the ceiling lets the sky through by day.
        const Mat under=i%3==1 && detail<2 ? Mat{0xd9e4e6,.4f,.1f,.20f} : Mat{0x77838a,.5f,.35f,.05f,Surface::Metal};
        backFace(g,bay,Wing::y(s),Wing::under(s),Wing::y(t),Wing::under(t),under);
    }
    face(g,bay,Wing::lip,Wing::under(0),Wing::lip,Wing::over(0),frame);
    face(g,bay,Wing::lip-.04f,Wing::under(0)+.06f,Wing::lip-.04f,Wing::over(0)-.05f,coral);
    backFace(g,bay,Wing::tail,Wing::under(1),Wing::tail,Wing::over(1),detail==2 ? ice : frame);
    if (detail<2) backFace(g,bay,Wing::tail+.04f,Wing::under(1)+.08f,Wing::tail+.04f,Wing::over(1)-.06f,ice);
    if (detail==2) return;
    // Light tubes follow the ceiling and point at the track.
    for (float u:{.25f,.75f}) for (int i=0;i<(detail ? 3 : 8);++i) {
        const float s=.04f+.88f*float(i)/(detail ? 3 : 8),t=.04f+.88f*float(i+1)/(detail ? 3 : 8),w=.12f/bay.width(10);
        g.quad(bay.at(u+w,Wing::y(s),Wing::under(s)-.05f),bay.at(u-w,Wing::y(s),Wing::under(s)-.05f),
               bay.at(u-w,Wing::y(t),Wing::under(t)-.05f),bay.at(u+w,Wing::y(t),Wing::under(t)-.05f),cold);
    }
    // Trusses under every rib and halfway between.
    const int m=detail ? 5 : 9;
    for (float u:{0.f,.5f}) for (int i=0;i<m;++i) {
        const float s=.02f+.96f*float(i)/m,t=.02f+.96f*float(i+1)/m;
        const auto drop=[](float v) {return .45f+1.5f*std::sin(Pi*v);};
        const V3 p=bay.at(u,Wing::y(s),Wing::under(s)-.12f),q=bay.at(u,Wing::y(t),Wing::under(t)-.12f);
        const V3 r=p-Up*drop(s),v=q-Up*drop(t);
        g.beam(r,v,.24f,.24f,frame);
        if (detail) continue;
        if (u==0) g.beam(p,q,.2f,.2f,frame);
        const V3 a=i%2 ? p : r,b=i%2 ? v : q,wide=unit(cross(b-a,cross(p-r,q-p)))*.07f;
        g.quad(a-wide,a+wide,b+wide,b-wide,frame);
    }
    // Floodlights on the lip, aimed down at the cars.
    const int lamps=detail ? 2 : 4;
    for (int i=0;i<lamps;++i) {
        const float u=(float(i)+.5f)/float(lamps);
        const V3 p=bay.at(u,Wing::lip+1.1f,Wing::under(.03f)-.75f);
        Geo head=g.local(p,heading(-1.f*unit(bay.a.out+bay.b.out)),-.62f);
        if (!detail) head.box({-.16f,0,0},{.3f,1.5f,.62f},dark);
        head.quad({.01f,-.7f,-.27f},{.01f,.7f,-.27f},{.01f,.7f,.27f},{.01f,-.7f,.27f},lit(0xe6f2ff,8));
    }
}

// Raked masts behind the stand hold the wing on stays.
void mast(Geo g,const Rib& rib,int detail) {
    auto at=[&](float y,float z) {return rib.foot+V3{rib.out*y,z};};
    const int sides=detail==0 ? 14 : detail==1 ? 7 : 4;
    const V3 foot=at(44.2f,0),head=at(35.5f,58);
    g.cone(foot,head,.85f,.38f,shellWhite,sides,detail<2);
    for (float t:{.10f,.42f,.70f}) g.tube(head,at(Wing::y(t),Wing::over(t)),detail==2 ? .14f : .075f,frame,detail ? 3 : 6,false);
    g.tube(head,at(Wing::tail-.4f,Wing::over(1)),detail==2 ? .14f : .075f,frame,detail ? 3 : 6,false);
    g.tube(at(42.2f,12),at(39.2f,36),.13f,frame,detail ? 3 : 6,false);
    if (detail==2) return;
    const V3 axis=unit(head-foot);
    g.tube(head-axis*1.4f,head-axis*.9f,.46f,coral,sides,false);
    g.ellipsoid(head+Up*.3f,{.26f,.26f,.34f},lit(0xff3524,5.5f),8,5);
    if (!detail) g.tube(foot,foot+axis*.8f,1.15f,paleConcrete,sides);
}

// Open floors behind the seats: bars, stairs and people between the slabs.
constexpr std::array<float,5> Floors{6.2f,12.2f,18.2f,24.2f,30.2f};
void rear(Geo g,const Bay& bay,int detail) {
    const float y=MainTiers.back(),edge=y+6.4f;
    const float w=bay.width(edge);
    if (detail==2) {
        backFace(g,bay,edge-1,0,edge-1,Wing::under(.9f),{0x3b444b,.6f,.2f,.04f});
        for (float z:Floors) backFace(g,bay,edge,z-.3f,edge,z+1.7f,lit(0xffd9a6,.20f),.04f,.96f);
        return;
    }
    // Ground floor and one window wall per storey, set back behind the walk.
    for (int f=0;f<=int(Floors.size());++f) {
        const float z=f ? Floors[std::size_t(f-1)] : 0,h=f<int(Floors.size()) ? Floors[std::size_t(f)]-z : MainTiers.top()+1.4f-z;
        backFace(g,bay,y,z,y,z+h,f%2 ? cladding : paleConcrete);
        const unsigned k=mixBits(bay.seed*7u+unsigned(f)*61u);
        const int shops=detail ? 1 : 2;
        for (int i=0;i<shops;++i) {
            if (f && (k>>i)%3==0) continue;
            Geo at=g.local(bay.middle(y+.05f,z));
            const float span=w/float(shops)-1.6f;
            at.interior({(float(i)-.5f*float(shops-1))*w/float(shops),0,1.75f},Outward*-1.f,f ? 8+int((k>>(3*i))%8) : 8+int((k>>(2*i))%4),span,f ? 2.9f : 3.3f,2.4f);
            if (detail) continue;
            at.box({(float(i)-.5f*float(shops-1))*w/float(shops),.22f,f ? 3.42f : 3.7f},{span,.3f,.34f},lit(Sections[(k>>(4*i+2))%4],1.5f));
        }
        if (!f) continue;
        face(g,bay,y,z,edge,z,paleConcrete);
        backFace(g,bay,y,z-.42f,edge,z-.42f,{0x6c767b,.7f,0,.10f});
        backFace(g,bay,edge,z-.42f,edge,z,shellWhite);
        backFace(g,bay,edge+.02f,z-.27f,edge+.02f,z-.16f,f%2 ? ice : warm);
        g.quad(bay.at(1,y+2.6f,z-.44f),bay.at(0,y+2.6f,z-.44f),bay.at(0,y+2.9f,z-.44f),bay.at(1,y+2.9f,z-.44f),warm);
        if (detail) continue;
        rail(g,bay.at(0,edge-.12f,z),bay.at(1,edge-.12f,z),7);
        for (int i=0;i<2;++i) {
            const unsigned v=mixBits(k+unsigned(i)*19u);
            if (v%3==0) traveller(g.local(bay.at(.1f+.8f*float(v>>8&255)/255.f,edge-.7f-2.6f*float(v>>16&7)/7.f,z),float(v&63)*.1f),v,true);
        }
    }
    // Slim columns on the rib, and a screen of angled fins on alternate bays.
    g.beam(bay.at(0,edge-.3f,0),bay.at(0,edge-.3f,Wing::under(.92f)),.44f,.7f,shellWhite);
    if (bay.index%2) {
        const int fins=detail ? 6 : 14;
        for (int i=1;i<fins;++i) {
            const float u=float(i)/float(fins);
            const V3 p=bay.at(u,edge+.5f,6.2f),q=bay.at(u,edge+.5f,Wing::under(.92f)-1.2f);
            const V3 deep{bay.a.out*.31f,0};
            g.quad(p-deep,p+deep,q+deep,q-deep,shellWhite);
        }
    } else {
        // Zigzag stairs with a lit handrail.
        for (int f=0;f<int(Floors.size());++f) {
            const float z0=f ? Floors[std::size_t(f-1)] : 0,z1=Floors[std::size_t(f)];
            const float u0=f%2 ? .84f : .16f,u1=1-u0;
            const V3 p=bay.at(u0,edge+1.1f,z0),q=bay.at(u1,edge+1.1f,z1);
            g.beam(p,q,1.7f,.26f,frame);
            g.beam(p+Up*1.05f+V3{bay.a.out*.8f,0},q+Up*1.05f+V3{bay.a.out*.8f,0},.07f,.10f,warm);
            const V3 land=bay.at(u1,edge+.5f,z1-.1f);
            g.local(land,heading(bay.middle().x.xy())).box({0,.4f,0},{2.6f,2.4f,.2f},frame);
        }
    }
}

void suites(Geo g,const Bay& bay,int detail) {
    const float y=MainTiers.lower.row(float(MainTiers.lower.rows)).x,z=MainTiers.lower.row(float(MainTiers.lower.rows)).y;
    const float ceiling=MainTiers.upper.z-1.5f,front=MainTiers.upper.y;
    face(g,bay,y,z,y+.02f,z+1.1f,paleConcrete);
    if (detail==2) {
        face(g,bay,y,z+1.1f,y,ceiling,lit(0xffdcae,.24f));
        face(g,bay,front,ceiling,front,ceiling+1.5f,lit(0x141a1f,.1f));
        return;
    }
    // Boxes with their own glass front, a bar at the back and people on the terrace.
    const int rooms=detail ? 2 : 3;
    Geo at=g.local(bay.middle(y,z));
    const float w=bay.width(y);
    for (int i=0;i<rooms;++i) {
        const unsigned k=mixBits(bay.seed*13u+unsigned(i));
        const float x=(float(i)-.5f*float(rooms-1))*w/float(rooms);
        at.interior({x,.9f,1.1f+.5f*(ceiling-z-1.1f)},Inward,12+int(k%4),w/float(rooms)-.25f,ceiling-z-1.1f,2.6f);
        if (!detail) at.box({x+.5f*w/float(rooms),.45f,.5f*(ceiling-z)},{.16f,.9f,ceiling-z},shellWhite);
    }
    backFace(g,bay,front,ceiling,y+1,ceiling,{0x8d969a,.6f,0,.14f});
    // The ribbon under the upper tier. Its picture runs in the moving layer.
    face(g,bay,front,ceiling,front,ceiling+1.5f,black);
    face(g,bay,front-.03f,ceiling+.02f,front-.03f,ceiling+.09f,coral);
    face(g,bay,front-.03f,ceiling+1.41f,front-.03f,ceiling+1.48f,coral);
    if (detail) return;
    rail(g,bay.at(0,front+.15f,MainTiers.upper.z-.1f),bay.at(1,front+.15f,MainTiers.upper.z-.1f),9);
    face(g,bay,front+.12f,MainTiers.upper.z,front+.12f,MainTiers.upper.z+.95f,pane);
}

// What stands below the first row. The main stand has bars along the promenade, the others an open steel frame.
void front(Geo g,const Bay& bay,const StandPlan& plan,int detail) {
    const Tier& low=plan.lower;
    const float parapet=low.z-1.9f;
    face(g,bay,0,parapet,0,low.z,shellWhite);
    face(g,bay,0,low.z,low.y,low.z,paleConcrete);
    backFace(g,bay,0,parapet,low.y+4,parapet,{0x6c767b,.7f,0,.12f});
    face(g,bay,-.04f,low.z-.30f,-.04f,low.z-.14f,ice);
    if (detail==2) {
        face(g,bay,3,0,3,parapet,plan.roof ? lit(0xffd3a0,.14f) : Mat{0x2a3136,.8f});
        return;
    }
    const float w=bay.width(0);
    Geo at=g.local(bay.middle());
    if (plan.roof) {
        const unsigned k=mixBits(bay.seed*3u+5u);
        const int shops=detail ? 1 : 2;
        face(g,bay,4.2f,0,4.2f,parapet,cladding);
        for (int i=0;i<shops;++i) {
            const float x=(float(i)-.5f*float(shops-1))*w/float(shops),span=w/float(shops)-1.2f;
            at.interior({x,4.1f,1.8f},Inward,8+int((k>>(3*i))%4),span,3.2f,2.6f);
            if (!detail) at.box({x,3.6f,3.66f},{span,1.1f,.22f},lit(Sections[(k>>(2*i+7))%4],1.1f));
        }
        g.quad(bay.at(1,1.4f,parapet-.02f),bay.at(0,1.4f,parapet-.02f),bay.at(0,1.8f,parapet-.02f),bay.at(1,1.8f,parapet-.02f),warm);
        for (float u:{0.f,.5f}) g.beam(bay.at(u,.35f,0),bay.at(u,.35f,parapet),.5f,.7f,concrete);
        if (!detail) for (int i=0;i<3;++i) {
            const unsigned v=mixBits(k+unsigned(i)*23u);
            traveller(g.local(bay.at(.12f+.76f*float(v>>8&255)/255.f,-1.5f-5.f*float(v>>16&15)/15.f,0),float(v&63)*.1f),v,v%4!=0);
        }
    } else for (float u:{0.f,.5f}) {
        g.beam(bay.at(u,.4f,0),bay.at(u,.4f,parapet),.34f,.34f,frame);
        if (!detail) g.beam(bay.at(u,.4f,.3f),bay.at(u+.5f,.4f,parapet-.2f),.14f,.14f,frame);
    }
    if (!detail) rail(g,bay.at(0,.12f,low.z),bay.at(1,.12f,low.z),10);
}

void sideWall(Geo g,const Bay& bay,const StandPlan& plan,bool first,int detail) {
    const float u=first ? 0.f : 1.f;
    auto strip=[&](V2 a,V2 b,float base0,float base1,Mat m) {
        V3 p=bay.at(u,a.x,base0),q=bay.at(u,b.x,base1),r=bay.at(u,b.x,b.y),s=bay.at(u,a.x,a.y);
        if (first) g.quad(q,p,s,r,m,{(b.x-a.x)*.5f,(a.y-base0)*.5f});
        else g.quad(p,q,r,s,m,{(b.x-a.x)*.5f,(a.y-base0)*.5f});
    };
    const int n=detail==2 ? 3 : 8;
    strip({0,plan.lower.z},{plan.lower.y,plan.lower.z},plan.lower.z-1.9f,plan.lower.z-1.9f,shellWhite);
    for (int i=0;i<n;++i) {
        const V2 a=plan.lower.row(float(plan.lower.rows*i)/float(n)),b=plan.lower.row(float(plan.lower.rows*(i+1))/float(n));
        strip(a+V2{0,1},b+V2{0,1},plan.roof || detail==2 ? 0 : a.y-1.4f,plan.roof || detail==2 ? 0 : b.y-1.4f,shellWhite);
        if (!plan.upper.rows) continue;
        const V2 c=plan.upper.row(float(plan.upper.rows*i)/float(n)),d=plan.upper.row(float(plan.upper.rows*(i+1))/float(n));
        const float under=plan.lower.row(float(plan.lower.rows)).y;
        strip(c+V2{0,1},d+V2{0,1},c.x<18 ? plan.upper.z-1.5f : under,d.x<18 ? plan.upper.z-1.5f : under,shellDark);
    }
    if (!plan.upper.rows) return;
    strip({18.2f,17},{plan.back()+.1f,17},0,0,shellWhite);
    const V3 out=unit(first ? bay.a.foot-bay.b.foot : bay.b.foot-bay.a.foot),read=cross(out,Up);
    auto on=[&](float y,float z,float off) {return bay.at(u,y,z)+out*off;};
    // Two light lines climb with the seats.
    for (const Tier* tier:{&plan.lower,&plan.upper}) for (int i=0;i<n;++i) {
        const V2 a=tier->row(float(tier->rows*i)/float(n)),b=tier->row(float(tier->rows*(i+1))/float(n));
        g.beam(on(a.x,a.y+.55f,.06f),on(b.x,b.y+.55f,.06f),.12f,.2f,tier==&plan.upper ? coral : ice);
    }
    g.beam(on(18.2f,17,.08f),on(plan.back(),17,.08f),.2f,.35f,frame);
    if (detail==2) return;
    g.text(on(26.6f,23.4f,.12f),read,Up,"SABLE",3.3f,lit(0xffffff,4.5f));
    g.text(on(26.6f,19.6f,.12f),read,Up,"SPEEDWAY",2.05f,coral);
    if (detail) return;
    for (int i=1;i<11;++i) {
        const float y=3.f*float(i),row=(y-plan.lower.y)/plan.lower.depth;
        g.beam(on(y,0,.01f),on(y,y<18 ? plan.lower.row(row).y+.3f : 16.8f,.01f),.05f,.04f,dark);
    }
    for (float z:{4.f,8.f,12.f}) g.beam(on(z<8 ? 0.f : (z-7.4f)*2.05f+2.6f,z,.01f),on(plan.back(),z,.01f),.05f,.04f,dark);
}

void grandstand(Tile& out,const Bay& bay,const StandPlan& plan,int detail) {
    Geo g{out.mesh};
    if (out.mesh.layout) {
        const float depth=plan.back()+.4f;
        g.local(bay.middle(.5f*depth)).fixture({bay.width(.5f*depth)+.3f,depth},plan.top());
        if (plan.roof) g.local(pose(bay.a.foot+V3{bay.a.out*44.f,0},heading(bay.a.out))).fixture({2.2f,2.2f},12);
        return;
    }
    if (out.mesh.loose) return;
    const Tier& low=plan.lower;
    front(g,bay,plan,detail);
    tier(g,bay,low,detail,true);
    if (plan.upper.rows) {
        suites(g,bay,detail);
        tier(g,bay,plan.upper,detail,false);
        rear(g,bay,detail);
    } else {
        // Low stands show their frame from behind.
        const float y=plan.back(),z=plan.top();
        backFace(g,bay,y+.12f,z-2.4f,y+.12f,z+1.3f,shellWhite);
        face(g,bay,y,z,y,z+1.3f,cladding);
        face(g,bay,y,z+1.3f,y+.12f,z+1.3f,cladding);
        backFace(g,bay,y+.16f,z+.9f,y+.16f,z+1.1f,ice);
        backFace(g,bay,low.y+1,low.z-.4f,y,z-.4f,{0x59646d,.7f,.1f,.05f});
        if (detail<2) for (float u:{0.f,.5f}) {
            for (int i=1;i<=4;++i) {
                const V2 p=low.row(float(low.rows*i)/4.f);
                g.beam(bay.at(u,p.x-.4f,0),bay.at(u,p.x-.4f,p.y-.4f),.3f,.3f,frame);
                if (detail) continue;
                const V2 q=low.row(float(low.rows*(i-1))/4.f);
                g.beam(bay.at(u,q.x-.2f,.4f),bay.at(u,p.x-.4f,p.y-.8f),.14f,.14f,frame);
            }
        }
    }
    if (plan.roof) {
        wing(g,bay,detail);
        if (bay.index%2==0) mast(g,bay.a,detail);
    }
    if (bay.first) sideWall(g,bay,plan,true,detail);
    if (bay.last) sideWall(g,bay,plan,false,detail);
}

bool owns(const Cell& cell,V2 p) {return cellCoord(p.x)==cell.x && cellCoord(p.y)==cell.y;}

// A station and an offset from the oval. Bays outside it run with the cars, bays in the infield against them.
Rib ribAt(float s,float u) {
    const Hit h=speedway::oval(s);
    const V2 side=right(h.tangent.xy());
    const V2 p=h.p.xy()+side*u;
    return {{p,Shelf+speedway::rise(p)},u>0 ? side : -side};
}

struct Run {speedway::Band band; const StandPlan* plan; int bays; unsigned seed;};
constexpr std::array<Run,4> Runs{{
    {speedway::MainStand,&MainTiers,36,11},{speedway::TurnOneStand,&TurnTiers,22,23},
    {speedway::TurnFourStand,&TurnTiers,22,37},{speedway::BackStand,&BackTiers,32,53}
}};

Bay standBay(const Run& run,int i) {
    const auto at=[&](int k) {return ribAt(lerp(run.band.s.from,run.band.s.to,float(k)/float(run.bays)),run.band.u.from);};
    return {at(i),at(i+1),mixBits(run.seed*1000u+unsigned(i)),i,i==0,i+1==run.bays};
}

void stands(Tile& out,const Cell& cell,int detail) {
    for (const Run& run:Runs) for (int i=0;i<run.bays;++i) {
        const Bay bay=standBay(run,i);
        if (owns(cell,bay.at(.5f,.5f*run.plan->back(),0).xy())) grandstand(out,bay,*run.plan,detail);
    }
}

} // namespace

// Garage cars share the player's own models, thinned out for the back of a pit box.
constexpr std::array<std::pair<Model,int>,4> ShowCars{{{Model::Vesper,1},{Model::SVJ,2},{Model::P1,3},{Model::Kestrel,0}}};
const Mesh& showCar(std::size_t i) {
    static const std::array<Mesh,ShowCars.size()> cars=[] {
        std::array<Mesh,ShowCars.size()> out;
        for (std::size_t k=0;k<out.size();++k) {
            const auto [model,finish]=ShowCars[k];
            const Vehicle at{.model=model};
            FleetMesh fleet=vehicleMesh(model,finish);
            out[k]=raceMesh(fleet.body,.13f);
            for (int w=0;w<4;++w) out[k].append(raceMesh(fleet.wheels[std::size_t(w)],.10f),wheelFrame(at,w));
        }
        return out;
    }();
    return cars[i];
}

namespace {

constexpr float GarageDepth=10.4f, Terrace=5.6f, PitRoof=14.6f;

void pitBay(Tile& out,const Bay& bay,int detail) {
    const std::size_t crew=std::size_t(bay.index/2);
    const Team& team=Teams[crew];
    Geo g{out.mesh},at=g.local(bay.middle());
    const float w=bay.width(0),half=.5f*w;
    const unsigned k=mixBits(bay.seed);
    const bool open=k%5!=0,car=open && bay.index%4==0;
    const V3 stall{(k&8 ? .25f : -.25f)*w,4.6f,0};
    if (out.mesh.layout) {
        at.fixture({w+.1f,14-GarageDepth},PitRoof,{0,.5f*(14+GarageDepth),0});
        at.fixture({w+.1f,GarageDepth+2},PitRoof-4.4f,{0,.5f*GarageDepth-1,4.4f});
        for (float s:{-1.f,1.f}) if (s<0 || bay.last) at.fixture({.5f,GarageDepth},4.4f,{s*half,.5f*GarageDepth,0});
        at.fixture({.8f,.9f},4.4f,{0,.45f,0});
        if (!open) at.fixture({w,.4f},4.4f,{0,.5f,0});
        if (car) at.fixture({2.1f,4.8f},1.2f,stall);
        return;
    }
    if (out.mesh.loose) return;
    const Mat body{team.color,.38f,.12f,.05f},line=lit(team.color,3.4f);
    // Decks, their lit edges and the roof blade.
    face(g,bay,-2,Terrace-.45f,-2,Terrace,shellWhite);
    face(g,bay,-2,Terrace,2.2f,Terrace,paleConcrete);
    backFace(g,bay,-2,Terrace-.45f,0,Terrace-.45f,{0x8d969a,.6f,0,.12f});
    face(g,bay,-2.04f,Terrace-.32f,-2.04f,Terrace-.18f,ice);
    face(g,bay,.2f,10,.2f,10.4f,shellWhite);
    face(g,bay,.2f,10.4f,3,10.4f,paleConcrete);
    backFace(g,bay,.2f,10,2.2f,10,{0x8d969a,.6f,0,.14f});
    face(g,bay,-5,PitRoof+1.1f,15,PitRoof,shellWhite);
    backFace(g,bay,-5,PitRoof+.75f,15,PitRoof-.35f,{0x77838a,.5f,.35f,.05f,Surface::Metal});
    face(g,bay,-5,PitRoof+.75f,-5,PitRoof+1.1f,coral);
    backFace(g,bay,15,PitRoof-.35f,15,PitRoof,ice);
    // Paddock side.
    backFace(g,bay,14,0,14,PitRoof,cladding);
    if (detail==2) {
        face(g,bay,0,0,0,4.4f,open ? lit(0xdfeaf2,.20f) : body);
        face(g,bay,-.9f,4.4f,-.9f,5.3f,body);
        face(g,bay,2.2f,Terrace,2.2f,10,lit(0xffdcae,.22f));
        face(g,bay,2.6f,10.4f,2.6f,PitRoof,lit(0xffdcae,.17f));
        backFace(g,bay,14.05f,6.6f,14.05f,8.8f,lit(0xffdcae,.20f));
        return;
    }
    // Garage front: piers, lintel and the team's board.
    for (float x:{-half,0.f,half}) {
        if (x==half && !bay.last) continue;
        at.box({x,.45f,2.2f},{.8f,.9f,4.4f},shellWhite);
        at.box({x,-.02f,2.2f},{.16f,.06f,3.6f},line);
    }
    face(g,bay,.1f,3.75f,.1f,4.4f,shellWhite);
    face(g,bay,-.9f,4.32f,-.9f,5.15f,black);
    face(g,bay,-.94f,4.32f,-.94f,4.40f,line);
    at.text({.6f,-.96f,4.78f},Inward,Up,team.name,.62f,lit(team.ink,2.6f));
    const std::string number=std::to_string(team.number);
    at.box({half-1.1f,-.93f,4.76f},{1.3f,.04f,.72f},lit(team.color,.8f));
    at.text({half-1.1f,-.97f,4.74f},Inward,Up,number,.66f,lit(0xffffff,2.4f));
    if (!open) {
        for (float s:{-1.f,1.f}) {
            at.quad({s*.5f*half-.5f*half+.4f,.5f,0},{s*.5f*half+.5f*half-.4f,.5f,0},{s*.5f*half+.5f*half-.4f,.5f,3.75f},{s*.5f*half-.5f*half+.4f,.5f,3.75f},body);
            if (!detail) for (int i=1;i<9;++i) at.box({s*.5f*half,.47f,3.75f*float(i)/9},{half-.8f,.05f,.05f},dark);
            at.text({s*.5f*half,.42f,1.9f},Inward,Up,number,2.1f,lit(0xffffff,.25f));
        }
    } else {
        const Mat wall{0xd5dadb,.5f,.05f,.16f};
        at.quad({-half,0,.02f},{half,0,.02f},{half,GarageDepth,.02f},{-half,GarageDepth,.02f},{0x9ea8ab,.18f,.02f,.05f,Surface::Concrete},{half,5});
        at.quad({-half,GarageDepth,0},{half,GarageDepth,0},{half,GarageDepth,4.2f},{-half,GarageDepth,4.2f},wall);
        at.quad({-half,GarageDepth-.02f,0},{half,GarageDepth-.02f,0},{half,GarageDepth-.02f,1.3f},{-half,GarageDepth-.02f,1.3f},body);
        at.quad({-half+.25f,0,0},{-half+.25f,GarageDepth,0},{-half+.25f,GarageDepth,4.2f},{-half+.25f,0,4.2f},wall);
        at.quad({half-.25f,GarageDepth,0},{half-.25f,0,0},{half-.25f,0,4.2f},{half-.25f,GarageDepth,4.2f},wall);
        at.quad({half,0,4.2f},{-half,0,4.2f},{-half,GarageDepth,4.2f},{half,GarageDepth,4.2f},{0x656e73,.7f,0,.05f});
        for (float y:{2.2f,5.2f,8.2f}) at.quad({half-1,y-.14f,4.12f},{-half+1,y-.14f,4.12f},{-half+1,y+.14f,4.12f},{half-1,y+.14f,4.12f},lit(0xeef6ff,4));
        at.text({0,GarageDepth-.06f,2.7f},Inward,Up,team.name,1.05f,lit(team.color,2.2f));
        if (!detail) {
            // Tool chests, timing stand, tyres on a rack and the crew.
            at.box({-.25f*w,GarageDepth-.5f,.55f},{4.2f,.8f,1.1f},{tint(team.color,.6f),.35f,.4f,.04f});
            for (int i=0;i<4;++i) at.box({-.25f*w-1.5f+float(i),GarageDepth-.92f,.55f},{.9f,.03f,.9f},steel(0xa8b2b8));
            for (int i=0;i<3;++i) at.box({.25f*w-1.2f+1.2f*float(i),GarageDepth-.1f,2.f},{1.05f,.06f,.62f},lit(i%2 ? 0x2f8cffu : 0x3dffb0u,1.1f));
            for (int i=0;i<4;++i) for (int j=0;j<2;++j)
                at.tube({.25f*w-1.3f+.74f*float(i),GarageDepth-.75f,.36f+.72f*float(j)},{.25f*w-1.3f+.74f*float(i),GarageDepth-.42f,.36f+.72f*float(j)},.34f,rubber(),12);
            for (int i=0;i<3;++i) {
                const unsigned v=mixBits(k+unsigned(i)*29u);
                traveller(at.local({stall.x*(i==2 ? -1.f : 1.f)+(i==0 ? 1.9f : -1.8f),3.2f+1.7f*float(i),0},float(v&63)*.1f),v,false);
            }
            if (car) at.mesh.append(showCar(crew%ShowCars.size()),at.frame.compose(pose(stall+Up*.02f,-.5f*Pi)));
            out.lights.push_back({at.frame.point({0,1.2f,3.9f}),0xe9f4ff,14,5200,unit(V3{at.frame.y.xy()*-.35f,-1}),66});
        }
    }
    // Suites on both upper floors.
    const int rooms=detail ? 1 : 2;
    for (int f=0;f<2;++f) for (int i=0;i<rooms;++i) {
        const float x=(float(i)-.5f*float(rooms-1))*w/float(rooms),y=f ? 3.f : 2.2f,z=f ? 10.4f : Terrace,h=f ? 3.8f : 4.4f;
        at.interior({x,y,z+.5f*h},Inward,12+int((k>>(2*i+4*f))%4),w/float(rooms)-.22f,h-.1f,2.5f);
        at.interior({-x,14.05f,z+2.1f},Outward,int((k>>(2*i+4*f+3))%4),w/float(rooms)-1.4f,2.2f,2.1f);
        if (!detail) at.box({x+.5f*w/float(rooms),y-.1f,z+.5f*h},{.14f,.3f,h},shellWhite);
    }
    for (float x:{-.27f*w,.27f*w}) {
        at.interior({x,14.05f,1.7f},Outward,14,3.4f,3.1f,1.8f);
        if (!detail) at.box({x,14.7f,3.6f},{4.4f,1.5f,.12f},shellWhite);
    }
    at.text({0,14.1f,4.7f},Outward,Up,team.name,.8f,lit(team.ink,1.9f));
    if (detail) return;
    face(g,bay,-1.95f,Terrace,-1.95f,Terrace+1.f,pane);
    rail(g,bay.at(0,-1.9f,Terrace),bay.at(1,-1.9f,Terrace),5);
    rail(g,bay.at(0,.35f,10.4f),bay.at(1,.35f,10.4f),5);
    for (int i=0;i<5;++i) {
        const unsigned v=mixBits(k+unsigned(i)*71u);
        const bool upper=i>2;
        traveller(at.local({w*(.9f*float(v>>8&255)/255.f-.45f),upper ? 1.3f : -.9f+1.4f*float(v>>16&7)/7.f,upper ? 10.4f : Terrace},float(v&63)*.1f),v,true);
    }
    g.beam(bay.at(0,-1.4f,Terrace),bay.at(0,-3.6f,PitRoof+.6f),.26f,.26f,shellWhite);
    if (k&2) at.box({0,8,PitRoof+1.2f},{3.6f,2.2f,1.5f},cladding);
}

// A glazed stair closes the pit building at either end.
void pitEnd(Tile& out,const Bay& bay,bool west,int detail) {
    Geo g{out.mesh},at=g.local(bay.middle());
    const float w=bay.width(0);
    if (at.fixture({w,15},PitRoof+2,{0,6.5f,0}) || out.mesh.fixturesOnly()) return;
    at.box({0,6.5f,.5f*PitRoof+1},{w-.5f,14.4f,PitRoof+2},glass(0x1b3946));
    for (float x:{-.5f,.5f}) for (float y:{-.8f,13.8f}) at.box({x*(w-.3f),y,.5f*PitRoof+1.1f},{.34f,.34f,PitRoof+2.2f},shellWhite);
    at.box({0,6,PitRoof+2.2f},{w+.5f,16.6f,.4f},shellWhite);
    at.box({0,-2.28f,PitRoof+2.2f},{w+.3f,.06f,.16f},coral);
    if (detail==2) return;
    for (int f=0;f<4;++f) {
        const float z0=3.8f*float(f),z1=z0+3.8f,s=f%2 ? -1.f : 1.f;
        for (float side:{-1.f,1.f}) {
            const float x=side*(.5f*w-.2f);
            at.beam({x,6-5.5f*s,z0+.2f},{x,6+5.5f*s,z1},.08f,.22f,warm);
        }
        at.box({0,6.5f,z1-.3f},{w-.34f,14.56f,.75f},shellWhite);
        at.box({0,6.5f,z1-.72f},{w-.36f,14.54f,.07f},warm);
    }
    for (float side:{-.5f,.5f}) for (int i=1;i<6;++i) at.box({side*(w-.4f),-.7f+2.4f*float(i),.5f*PitRoof+1},{.14f,.1f,PitRoof+2},frame);
    const float x=west ? .5f*w+.02f : -.5f*w-.02f;
    at.text({x,6,PitRoof-1.4f},{0,west ? -1.f : 1.f,0},Up,west ? "PIT IN" : "PIT OUT",1.7f,lit(0xffffff,2.6f));
}

void pits(Tile& out,const Cell& cell,int detail) {
    constexpr auto band=speedway::PitBuilding;
    constexpr int count=18;
    auto cut=[&](int i) { // Bays follow the pit boxes. The two stairs fill what is left.
        const float s=i==0 ? band.s.from : i==count+2 ? band.s.to : lerp(speedway::Pit::boxes.from,speedway::Pit::boxes.to,float(i-1)/count);
        return ribAt(s,band.u.from);
    };
    for (int i=0;i<count+2;++i) {
        // In the infield x runs against the cars, so the later station comes first.
        Bay bay{cut(i+1),cut(i),mixBits(7000u+unsigned(i)),i-1,false,i==1};
        if (!owns(cell,bay.at(.5f,6,0).xy())) continue;
        if (i==0 || i==count+1) pitEnd(out,bay,i==0,detail);
        else pitBay(out,bay,detail);
    }
}

// Race control. Two raked blades carry the lift and the position board, and hold the control decks out over the pit entry.
constexpr float ControlDeck=38;
Frame controlFrame() {
    const V2 c=speedway::Tower.center;
    return pose({c,speedway::Paving},heading(speedway::nearest(c).tangent.xy())); // +x with the cars, +y towards the track.
}
void raceControl(Tile& out,int detail) {
    Geo g{out.mesh,controlFrame()};
    if (g.fixture({20,17},6) || out.mesh.fixturesOnly()) {
        if (out.mesh.layout) g.fixture({12.6f,9},50,{0,-1,6});
        return;
    }
    // Podium.
    g.box({0,0,5.5f},{21,18,.7f},shellWhite);
    g.box({0,0,5.5f},{21.1f,18.1f,.14f},ice);
    for (int i=0;i<4;++i) {
        Geo wall=g.local({},.5f*Pi*float(i));
        const float depth=i%2 ? 9.4f : 7.9f,span=i%2 ? 15.8f : 18.8f; // Wall towards -y of its own frame.
        if (detail==2) wall.quad({-.5f*span,-depth,0},{.5f*span,-depth,0},{.5f*span,-depth,5.2f},{-.5f*span,-depth,5.2f},lit(0xffdcae,.24f));
        else for (int j=0;j<3;++j) {
            const float x=(float(j)-1)*span/3;
            wall.interior({x,-depth,2.6f},Inward,j==1 ? 13 : j,span/3-.24f,5,2.3f);
            wall.box({x+span/6,-depth,2.6f},{.24f,.3f,5.2f},frame);
        }
    }
    // Blades, broad at the foot and swept back to a point.
    const int n=detail==0 ? 14 : detail==1 ? 7 : 4;
    auto edge=[](float z) { // Front and rear edge of a blade.
        const float t=z/66;
        return V2{lerp(5.2f,1.6f,t)+3.2f*std::sin(Pi*t),lerp(-6.2f,-2.6f,t)-1.4f*t*t};
    };
    for (float s:{-1.f,1.f}) for (int j=0;j<n;++j) {
        const float a=66*float(j)/float(n),b=66*float(j+1)/float(n);
        const V2 p=edge(a),q=edge(b);
        const float in=s*4.1f,outer=s*5.3f;
        auto side=[&](float x,bool right) {
            if (right) g.quad({x,p.y,a},{x,p.x,a},{x,q.x,b},{x,q.y,b},shellWhite,{(p.x-p.y)*.5f,(b-a)*.5f});
            else g.quad({x,p.x,a},{x,p.y,a},{x,q.y,b},{x,q.x,b},shellWhite,{(p.x-p.y)*.5f,(b-a)*.5f});
        };
        side(std::max(in,outer),true);
        side(std::min(in,outer),false);
        const float lo=std::min(in,outer),hi=std::max(in,outer);
        g.quad({hi,p.x,a},{lo,p.x,a},{lo,q.x,b},{hi,q.x,b},shellWhite);
        g.quad({lo,p.y,a},{hi,p.y,a},{hi,q.y,b},{lo,q.y,b},shellWhite);
        const float mid=.5f*(lo+hi);
        g.quad({mid+.14f,p.x+.04f,a},{mid-.14f,p.x+.04f,a},{mid-.14f,q.x+.04f,b},{mid+.14f,q.x+.04f,b},coral);
    }
    g.box({0,-1.2f,29},{8.2f,5.6f,46},glass(0x16303d));
    for (int i=0;i<(detail==2 ? 6 : 12);++i) {
        const float z=8+44*float(i)/(detail==2 ? 6.f : 12.f);
        g.box({0,-1.2f,z},{8.26f,5.66f,detail==2 ? 1.1f : .5f},lit(i%4==1 ? 0xffc27au : 0xffe3b8u,.7f));
    }
    // Three decks with raked glass, the lowest one the smallest.
    const int sides=detail==0 ? 24 : detail==1 ? 12 : 8;
    auto rim=[&](int i,float grow) {
        const V2 d=dir(Tau*(float(i%sides)+.5f)/float(sides));
        return V2{d.x*(10.2f+grow),d.y*(8.2f+grow)+3.6f};
    };
    for (int f=0;f<3;++f) {
        const float z=ControlDeck+4.6f*float(f),grow=1.5f*float(f);
        for (int i=0;i<sides;++i) {
            // Clockwise from above, so each outward face winds the right way round.
            const V2 a=rim(i+1,grow),b=rim(i,grow),c=rim(i,grow+1.3f),d=rim(i+1,grow+1.3f);
            g.quad({a,z},{b,z},{b,z+.7f},{a,z+.7f},shellWhite);
            g.quad({a*1.004f,z+.22f},{b*1.004f,z+.22f},{b*1.004f,z+.40f},{a*1.004f,z+.40f},f==2 ? coral : ice);
            g.quad({a,z+.7f},{b,z+.7f},{c,z+4.6f},{d,z+4.6f},detail==2 ? lit(0x9fdcf0,.30f) : pane);
            const V2 m=rim(0,grow)*0.f+V2{0,3.6f};
            g.tri({m,z},{a,z},{b,z},{0x77838a,.5f,.2f,.10f});
            g.tri({m,z+.72f},{b,z+.72f},{a,z+.72f},{0x59646a,.6f,0,.10f});
            if (detail==2) continue;
            if (!detail || i%2==0) g.beam({b,z+.7f},{c,z+4.6f},.12f,.2f,frame);
            const V2 e=unit(a+b-m*2.f);
            Geo desk=g.local({(a+b)*.5f-e*1.4f,z+1.5f},heading(e));
            if (!detail) desk.box({-.1f,0,-.1f},{.8f,1.7f,.12f},dark);
            desk.quad({.1f,.7f,.05f},{.1f,-.7f,.05f},{.3f,-.7f,.75f},{.3f,.7f,.75f},lit(i%3 ? 0x42d2ffu : 0xffb45cu,1.5f));
        }
    }
    const float top=ControlDeck+13.8f;
    for (int i=0;i<sides;++i) {
        const V2 a=rim(i+1,5),b=rim(i,5);
        g.tri({V2{0,3.6f},top+1.2f},{b,top+.4f},{a,top+.4f},shellWhite);
        g.tri({V2{0,3.6f},top-.1f},{a,top},{b,top},{0x77838a,.5f,.2f,.12f});
        g.quad({a,top},{b,top},{b,top+.4f},{a,top+.4f},frame);
    }
    g.cone({0,-3.4f,60},{0,-3.4f,78},.4f,.1f,frame,detail ? 4 : 8);
    g.ellipsoid({0,-3.4f,78.3f},{.5f,.5f,.6f},lit(0xff3524,5.5f),detail ? 6 : 10,detail ? 3 : 5);
    // Position board on both flanks. The running order is drawn in the moving layer.
    for (float s:{-1.f,1.f}) {
        g.box({s*5.55f,.1f,22.5f},{.4f,6.6f,27},black);
        g.box({s*5.55f,.1f,36.2f},{.6f,6.8f,.4f},frame);
        g.box({s*5.55f,.1f,8.8f},{.6f,6.8f,.4f},frame);
    }
    if (detail==2) return;
    for (float s:{-1.f,1.f}) g.text({s*5.78f,.1f,37.f},{0,-s,0},Up,"RACE CONTROL",.55f,lit(0xffffff,2));
    for (float x:{-7.f,7.f}) out.lights.push_back({g.frame.point({x,9.6f,5}),0xffe0b4,14,3800,-Up,64});
}

// The start gantry crosses the track, the pit wall and the pit lane, and lands on the pit building.
constexpr float GantryLow=15.2f,GantryHigh=18.4f; // Lower and upper chords above Shelf.
constexpr std::array<float,3> GantryFeet{13.4f,-21.3f,-41.3f};
Frame gantryFrame() {
    const Hit h=speedway::oval(0);
    return pose({h.p.xy(),Shelf},heading(h.tangent.xy())); // +x with the cars, +y to the grandstand.
}
void gantry(Tile& out,int detail) {
    Geo g{out.mesh,gantryFrame()};
    if (out.mesh.layout) {
        for (float y:GantryFeet) g.fixture({y<-40 ? .7f : 2.6f,.8f},GantryLow+1,{0,y,0});
        return;
    }
    if (out.mesh.loose) return;
    const float from=GantryFeet[2]-.6f,to=GantryFeet[0]+.8f;
    for (float y:GantryFeet) {
        const bool slim=y<-40;
        for (float x:{-1.1f,1.1f}) g.beam({slim ? .25f*x : x,y,-.5f},{x,y,GantryLow},.5f,.55f,shellWhite);
        if (slim || detail==2) continue;
        for (int i=0;i<5;++i) g.beam({i%2 ? 1.1f : -1.1f,y,3*float(i)},{i%2 ? -1.1f : 1.1f,y,3*float(i+1)},.16f,.16f,frame);
        for (float x:{-1.4f,1.4f}) g.box({x,y,8},{.05f,.12f,13},coral);
    }
    for (float x:{-1.1f,1.1f}) for (float z:{GantryLow,GantryHigh}) g.beam({x,from,z},{x,to,z},.34f,.34f,shellWhite);
    const int bays=detail==0 ? 22 : detail==1 ? 11 : 0;
    for (int i=0;i<bays;++i) {
        const float a=lerp(from,to,float(i)/float(bays)),b=lerp(from,to,float(i+1)/float(bays));
        for (float x:{-1.1f,1.1f}) g.beam({x,a,i%2 ? GantryHigh : GantryLow},{x,b,i%2 ? GantryLow : GantryHigh},.14f,.14f,frame);
        if (!detail) g.beam({-1.1f,a,GantryLow},{1.1f,b,GantryLow},.1f,.1f,frame);
    }
    g.box({0,0,GantryHigh+2.7f},{.4f,22,3.2f},dark);
    for (float x:{-.8f,.8f}) for (float y:{-9.f,0.f,9.f}) g.beam({x,y,GantryHigh},{0,y,GantryHigh+2.6f},.14f,.14f,frame);
    // Chequered chord, then the screens. Both directions get one, and their picture is drawn in the moving layer.
    const int checks=detail==2 ? 0 : 38;
    for (float s:{-1.f,1.f}) {
        for (int i=0;i<checks;++i) for (int j=0;j<2;++j) {
            const float y=-10.6f+.56f*float(i),z=GantryLow-1.05f+.42f*float(j);
            const V3 a{s*1.62f,y,z},d{0,.56f*s,0};
            const V3 o=s<0 ? a+V3{0,.56f,0} : a;
            g.quad(o,o+d,o+d+Up*.42f,o+Up*.42f,(i+j)%2 ? Mat{0xf4f6f4,.4f,0,.8f} : black);
        }
        g.box({s*1.42f,0,GantryLow+2.f},{.34f,21.6f,5.1f},dark);
        g.box({s*1.42f,0,GantryLow+4.66f},{.5f,22,.18f},frame);
        g.box({s*1.42f,0,GantryLow-1.28f},{.5f,22,.18f},frame);
        const V3 read{0,-s,0};
        g.text({s*.26f,0,GantryHigh+2.7f},read,Up,"SABLE SPEEDWAY",2.5f,lit(0xffffff,4.2f));
        g.box({s*1.42f,-34,GantryLow+1.3f},{.34f,9,2.6f},lit(0x141a1f,.05f));
        g.text({s*1.61f,-34,GantryLow+1.3f},read,Up,s<0 ? "PIT LANE 60" : "PIT OUT",1.25f,lit(0xffb02e,2.8f));
    }
    if (detail==2) return;
    // Five lamps over the grid, dark between starts except for the green one that says the track is open.
    for (int i=0;i<5;++i) {
        const float y=-4.4f+2.2f*float(i);
        g.box({-2.0f,y,GantryLow-2.f},{.5f,1.5f,1.3f},black);
        g.beam({-1.4f,y,GantryLow-1.2f},{-2.f,y,GantryLow-1.5f},.12f,.12f,frame);
        for (float dy:{-.36f,.36f}) for (float dz:{-.3f,.3f})
            g.tube({-2.25f,y+dy,GantryLow-2+dz},{-2.29f,y+dy,GantryLow-2+dz},.23f,dz<0 ? lit(0x3dff9a,4.2f) : Mat{0x3a1013,.4f},detail ? 8 : 14);
    }
    for (float y:{-6.f,6.f}) out.lights.push_back({g.frame.point({0,y,GantryLow-1.4f}),0xeaf4ff,32,42000,-Up,60,11});
}

// Catch fence and light line on top of the outer wall.
Bay wallBay(float a,float b) {
    auto rib=[](float s) {
        const Hit h=speedway::oval(s);
        const V2 side=right(h.tangent.xy());
        const float top=h.p.z-std::tan(h.bank)*speedway::Oval::halfWidth+speedway::WallHeight;
        return Rib{{h.p.xy()+side*speedway::OuterWall,top},side};
    };
    return {rib(a),rib(b)};
}
constexpr float FenceHeight=4.3f;
constexpr int FencePanels=624;
Mat wallLight(float s) {return speedway::curve(s)>1/450.f ? lit(0xff3f55,2.3f) : lit(0x9fe8ff,1.9f);}

void catchFence(Tile& out,const Cell& cell,int detail) {
    const float pitch=speedway::lap()/FencePanels;
    Geo g{out.mesh};
    for (int i=0;i<FencePanels;++i) {
        const Bay bay=wallBay(pitch*float(i),pitch*float(i+1));
        if (!owns(cell,bay.at(.5f,0,0).xy())) continue;
        if (out.mesh.layout) {
            g.local(bay.middle(.22f)).fixture({pitch,.3f},FenceHeight);
            continue;
        }
        if (out.mesh.loose) continue;
        face(g,bay,-.03f,-.20f,-.03f,-.09f,wallLight(pitch*(float(i)+.5f)));
        if (detail==2) continue;
        const V3 foot=bay.at(0,.22f,0),knee=bay.at(0,.22f,FenceHeight-.9f),tip=bay.at(0,-.75f,FenceHeight);
        g.beam(foot,knee,.11f,.13f,frame);
        g.beam(knee,tip,.10f,.11f,frame);
        // The mesh is too fine to draw wire by wire, so it only greys what lies behind it.
        const Mat mesh{0x93a0a8,1,0,detail ? .16f : .11f,Surface::Shade};
        face(g,bay,.20f,0,.20f,FenceHeight-.9f,mesh);
        face(g,bay,.20f,FenceHeight-.9f,-.75f,FenceHeight,mesh);
        const int cables=detail ? 3 : 7;
        for (int j=0;j<cables;++j) {
            const float z=.35f+(FenceHeight-1.25f)*float(j)/float(cables-1),r=detail ? .03f : .018f;
            face(g,bay,.12f,z-r,.12f,z+r,steel(0xb4bfc6));
        }
        face(g,bay,-.77f,FenceHeight-.03f,-.77f,FenceHeight+.03f,steel(0xb4bfc6));
        if (!detail && i%2==0) g.beam(foot+Up*.1f+V3{bay.a.out*.9f,-1.f},knee,.07f,.07f,frame);
    }
}

// Tall masts with a rack of lamps each. Stations and offsets, outside of the oval first.
constexpr std::array<V2,35> Masts{{
    {410,20},{540,63},{680,63},{820,63},{960,31},{1100,31},{1240,31},{1380,31},{1500,24},{1640,57},{1800,57},{1960,57},{2120,57},
    {2260,24},{2370,31},{2510,31},{2650,31},{2790,31},{2930,63},{3070,63},{3210,63},{3340,20},
    {-245,-62},{-70,-62},{70,-62},{205,-62},{620,-36},{900,-36},{1180,-36},{1500,-36},{1700,-36},{2360,-36},{2570,-36},{2850,-36},{3130,-36}
}};
// Along the infield circuit in driving order, clear of the gravel. Where the mast stands, and the spot it lights.
constexpr std::array<std::array<V2,2>,10> CircuitMasts{{
    {speedway::from(431,-121),speedway::from(453,-112)},{speedway::from(464,-223),speedway::from(441,-228)},
    {speedway::from(543,-282),speedway::from(532,-303)},{speedway::from(560,-357),speedway::from(614,-370)}, // Hairpin.
    {speedway::from(497,-381),speedway::from(501,-405)},{speedway::from(386,-437),speedway::from(393,-460)},
    {speedway::from(282,-477),speedway::from(277,-453)},{speedway::from(170,-463),speedway::from(165,-487)},
    {speedway::from(55,-572),speedway::from(23,-550)},{speedway::from(-89,-589),speedway::from(-80,-611)} // Chicane, then the run to the oval.
}};
void lightMast(Tile& out,const Cell& cell,V2 p,V2 target,float height,int detail) {
    if (!owns(cell,p)) return;
    Geo g{out.mesh,pose({p,Shelf+speedway::rise(p)},heading(target-p))}; // +x towards the track.
    if (g.fixture({1.8f,1.8f},height) || out.mesh.fixturesOnly()) return;
    const int sides=detail==0 ? 14 : detail==1 ? 7 : 4;
    g.cone({0,0,-1},{0,0,height},.85f,.34f,shellWhite,sides,false);
    g.tube({0,0,height*.62f},{0,0,height*.62f+.5f},.58f,ice,sides,false);
    const float tilt=std::atan2(height,len(target-p)-2);
    Geo rack=g.local({1.1f,0,height-.4f},0,-tilt); // Its +x is the axis of the beams.
    const float hw=5.4f,hh=2.6f;
    rack.box({-.35f,0,0},{.16f,2*hw,.2f},frame);
    for (float z:{-hh,hh}) rack.beam({-.3f,-hw,z},{-.3f,hw,z},.2f,.2f,frame);
    for (float y:{-hw,hw}) rack.beam({-.3f,y,-hh},{-.3f,y,hh},.2f,.2f,frame);
    const int columns=detail==2 ? 3 : 7,rows=detail==2 ? 1 : 3;
    for (int i=0;i<columns;++i) for (int j=0;j<rows;++j) {
        const float y=hw*(2*(float(i)+.5f)/float(columns)-1),z=hh*(2*(float(j)+.5f)/float(rows)-1),r=detail==2 ? 1.2f : .55f;
        if (!detail) rack.cone({-.3f,y,z},{.05f,y,z},.28f,.66f,dark,8);
        rack.quad({.08f,y-r,z-r},{.08f,y+r,z-r},{.08f,y+r,z+r},{.08f,y-r,z+r},lit(0xe6f1ff,8));
    }
    if (detail==2) return;
    g.tube({-.1f,-.8f,height-1.8f},{-.1f,.8f,height-1.8f},.16f,frame,detail ? 4 : 8);
    if (!detail) {
        g.tube({0,0,-.6f},{0,0,.7f},1.5f,concrete,18);
        g.box({-.8f,0,1.6f},{.4f,.7f,1.4f},dark);
        for (float z=3;z<height-3;z+=1.6f) g.beam({-.62f+.3f*z/height,-.24f,z},{-.62f+.3f*z/height,.24f,z},.05f,.05f,frame);
    }
    const V3 aim=rack.frame.x;
    for (float s:{-1.f,1.f})
        out.lights.push_back({rack.frame.point({.4f,s*3,0}),0xe4efff,125,230000,unit(aim+g.frame.y*(s*.42f)),46,height});
}

// Only a few masts near the car can be real lights. This carries their glow over the oval and the infield circuit, so both shine from afar.
void floodlight(Tile& out,const Cell& cell,int detail) {
    if (out.mesh.fixturesOnly()) return;
    // Offset and share of the light.
    constexpr std::array<V2,12> lap{{{-34,0},{-20,.28f},{-17.5f,.34f},{-15,.45f},{-12.5f,.59f},{-10,.73f},{-7.5f,.87f},{-5,.92f},{-2.5f,.95f},{0,.97f},{3,1},{9.95f,.85f}}};
    constexpr std::array<V2,7> infield{{{-24,0},{-10,.4f},{-6,.9f},{0,1},{6,.9f},{10,.4f},{24,0}}};
    const float raise=detail==0 ? .05f : detail==1 ? .10f : .24f;
    Geo g{out.mesh};
    auto strip=[&](std::span<const V2> across,auto place) { // From one row to the next. place(row,column) gives the ground and the share.
        const auto first=std::uint32_t(out.mesh.vertices.size());
        for (int k=0;k<2;++k) for (V2 at:across) {
            const auto [p,share]=place(k,at);
            g.vertex(p+Up*raise,Up,{},glow(0xcfe2ff,.17f*share));
        }
        for (std::uint32_t j=0;j+1<across.size();++j) {
            const auto a=first+j,b=a+std::uint32_t(across.size());
            g.face(a,b,b+1);
            g.face(a,b+1,a+1);
        }
    };
    const float pitch=speedway::lap()/FencePanels;
    for (int i=0;i<FencePanels;++i) if (owns(cell,speedway::oval(pitch*(float(i)+.5f)).p.xy()))
        strip(lap,[&](int k,V2 at) {return std::pair{speedway::trackside(pitch*float(i+k),at.x),at.y};});
    const auto& rows=speedway::shoulders();
    const int stride=detail==2 ? 4 : 2,last=int(rows.size())-1;
    for (int i=0;i<last;i+=stride) {
        if (!owns(cell,rows[std::size_t(std::min(i/4*4+2,last))].p.xy())) continue;
        strip(infield,[&](int k,V2 at) {
            const auto& row=rows[std::size_t(std::min(i+k*stride,last))];
            // Rows would cross beyond the centre of a tight bend.
            const float room=.8f/std::max(.001f,std::abs(row.bend)),x=at.x*row.bend>0 ? clamp(at.x,-room,room) : at.x;
            const V2 p=row.p.xy()+row.side*x;
            // Fades in as the glow of the oval ends.
            return std::pair{V3{p,Shelf+speedway::rise(p)},at.y*sat((-8-speedway::nearest(p).offset)/26)};
        });
    }
}

// Lines of light on the ground. The twin of the wall's light runs along the apron, more of them draw the infield circuit,
// the banks of the lakes and the rings of the plaza. Paving breaks them, and only the ones around the lakes stand up a little.
struct Edge {V3 p; V2 side;}; // The side points to the right of the way the line runs.
struct Rail {std::vector<Edge> at; std::vector<Mat> lamp; float height=0;};
constexpr float ApronLight=-speedway::Apron-.5f;
bool apronLit(int panel) { // Whether grass begins right behind the apron.
    static const std::vector<char> lit=[] {
        std::vector<char> out;
        for (int i=0;i<FencePanels;++i)
            out.push_back(speedway::grip(speedway::trackside(speedway::lap()*float(i)/FencePanels,ApronLight-1).xy())==speedway::TurfGrip);
        return out;
    }();
    return lit[std::size_t((panel%FencePanels+FencePanels)%FencePanels)];
}
Edge apronEdge(float s,float u) {return {speedway::trackside(s,u),right(speedway::oval(s).tangent.xy())};}
const std::vector<Rail>& rails() {
    static const std::vector<Rail> made=[] {
        std::vector<Rail> out;
        const auto begin=[&](float height=0) {out.push_back({{},{},height});};
        const auto add=[&](Edge e,Mat lamp) {out.back().at.push_back(e); out.back().lamp.push_back(lamp);};
        const float pitch=speedway::lap()/FencePanels;
        begin();
        for (int i=0;i<=FencePanels;++i) {
            if (apronLit(i)) add(apronEdge(pitch*float(i),ApronLight),wallLight(pitch*(float(i)+.5f)));
            else if (!out.back().at.empty()) begin();
        }
        for (const auto& lake:speedway::Lakes) for (bool far:{false,true}) {
            begin(.12f);
            for (float s=lake.s.from;s<=lake.s.to;s+=6) add(apronEdge(s,speedway::LakeBank-(far ? speedway::lakeWidth(s) : 0.f)),ice);
        }
        for (std::size_t w:{0u,1u}) {
            begin();
            const float sign=w ? 1.f : -1.f;
            for (const auto& row:speedway::shoulders()) {
                const float x=speedway::CircuitHalfWidth+std::max(row.kerb[w],row.runoff[w])+row.gravel[w]+.1f;
                const V2 p=row.p.xy()+row.side*(sign*x);
                if (speedway::grip(p+row.side*sign)==speedway::TurfGrip)
                    add({{p,speedway::infield(p)},row.side},std::abs(row.bend)>1/130.f ? lit(0xff3f55,2.3f) : lit(0x9fe8ff,1.9f));
                else if (!out.back().at.empty()) begin();
            }
        }
        for (float r:{27.f,41.f,55.f,68.2f}) {
            begin();
            for (int i=0;i<=48;++i) {const V2 d=dir(Tau*float(i)/48); add({{speedway::Hologram+d*r,speedway::Paving},d*-1.f},ice);}
        }
        return out;
    }();
    return made;
}

void groundLines(Tile& out,const Cell& cell,int detail) {
    if (out.mesh.fixturesOnly()) return;
    Geo g{out.mesh};
    const float half=detail==0 ? .18f : detail==1 ? .28f : 1.f,raise=detail==0 ? .03f : detail==1 ? .05f : .14f;
    const std::size_t step=detail ? 2 : 1;
    for (const Rail& rail:rails()) {
        if (rail.at.size()<2) continue;
        const std::size_t last=rail.at.size()-1;
        const bool closed=len2(rail.at.front().p-rail.at.back().p)<.01f;
        for (std::size_t i=0;i<last;i+=step) {
            // Pairs stay together, as the farther details draw them in one piece.
            if (!owns(cell,rail.at[std::min(i/2*2+1,last)].p.xy())) continue;
            const std::size_t j=std::min(i+step,last);
            const Edge &a=rail.at[i],&b=rail.at[j];
            const Mat lamp=rail.lamp[i];
            const float top=raise+rail.height;
            const auto at=[](const Edge& e,float u,float z) {return e.p+V3{e.side*u,z};};
            g.quad(at(a,-half,top),at(b,-half,top),at(b,half,top),at(a,half,top),lamp);
            if (rail.height>0) {
                g.quad(at(a,-half,-.1f),at(b,-half,-.1f),at(b,-half,top),at(a,-half,top),lamp);
                g.quad(at(b,half,-.1f),at(a,half,-.1f),at(a,half,top),at(b,half,top),lamp);
            }
            if (detail==2) continue;
            // The glow on the ground fades out to both sides and at the ends.
            const auto first=std::uint32_t(out.mesh.vertices.size());
            for (std::size_t k:{i,j}) for (float u:{-3.f,0.f,3.f})
                g.vertex(at(rail.at[k],u,raise+.02f),Up,{},glow(lamp.color,u==0 && (closed || (k>0 && k<last)) ? .45f : 0.f));
            for (std::uint32_t k=first;k<first+2;++k) {
                g.face(k,k+3,k+4);
                g.face(k,k+4,k+1);
            }
        }
    }
}

// Blossom trees behind the lakes, lit from the ground. Nothing gets that far from the paving in a race, so they are only drawn.
void blossom(Geo g,unsigned seed,int detail) {
    Rng rng{seed};
    const float h=rng.range(6.f,8.f),turn=rng.range(0,Tau);
    const V3 lean{dir(rng.range(0,Tau))*.35f,h*.60f};
    lightPool(g,7.5f,0xff4fa0,.55f,detail==2 ? 6 : detail ? 9 : 16);
    constexpr Mat bark{0x5b4038,.8f,0,.12f};
    g.cone({0,0,-.1f},lean,.24f,.13f,bark,detail==2 ? 3 : detail ? 4 : 7,false);
    // The light comes from below, and the color of the crown survives the dark.
    const RGB pink=mixColor(0xff86bd,0xffd2e8,rng.value());
    const auto first=g.mesh.vertices.size();
    if (detail==2) g.leafCluster(Up*(h*.70f),{3.3f,3.3f,.30f*h},0,pink,Rng{rng.next()},detail,true);
    else for (int i=0,crowns=detail ? 3 : 6;i<crowns;++i) { // The last one crowns the ring of the others.
        const bool top=i+1==crowns;
        const V3 at{top ? lean.xy() : lean.xy()+dir(turn+2.4f*float(i))*rng.range(1.5f,2.1f),h*(top ? .82f : rng.range(.56f,.70f))};
        const float size=top ? 2.1f : rng.range(1.7f,2.3f);
        g.leafCluster(at,{size,size,.78f*size},0,pink,Rng{rng.next()},detail,true);
        if (!detail) g.cone(lean-Up*.3f,at,.11f,.04f,bark,4,false);
    }
    for (Vertex& v:std::span{g.mesh.vertices}.subspan(first)) if (v.mat.surface==Surface::Foliage)
        v.mat.glow=lerp(1.2f,.4f,sat((v.p.z-g.frame.origin.z)/h*1.8f-.8f));
}

// Arches of light from bank to bank, about 70 m apart. They grow towards the middle of a lake, and the water closes them to rings.
struct Arch {V3 foot,over; float height,s;}; // The foot on the near bank, the way to the far one, and the station.
const std::vector<Arch>& arches() {
    static const std::vector<Arch> made=[] {
        std::vector<Arch> out;
        for (const auto& lake:speedway::Lakes) for (int i=1,parts=int((lake.s.to-lake.s.from)/70);i<parts;++i) {
            const float s=lerp(lake.s.from,lake.s.to,float(i)/float(parts)),wide=speedway::lakeWidth(s);
            const V3 a=speedway::trackside(s,speedway::LakeBank+.7f),b=speedway::trackside(s,speedway::LakeBank-wide-.7f);
            out.push_back({a,b-a,.42f*wide,s});
        }
        return out;
    }();
    return made;
}
// One long face of an arch between two edges of its beam, each given across the arch and towards its middle.
void archFace(Geo g,const Arch& arch,int parts,V2 from,V2 to,Mat m) {
    const auto point=[&](float t) {return arch.foot+arch.over*(.5f-.5f*std::cos(Pi*t))+Up*(arch.height*std::sin(Pi*t));};
    const V3 side=unit(cross(arch.over,Up));
    for (int k=0;k<=parts;++k) {
        const float t=float(k)/float(parts);
        const V3 run=point(t+.01f)-point(t-.01f),in=unit(cross(run,side)),across=side*(to.x-from.x)+in*(to.y-from.y);
        const auto c=g.vertex(point(t)+side*from.x+in*from.y,cross(run,across),{},m);
        g.vertex(point(t)+side*to.x+in*to.y,cross(run,across),{},m);
        if (!k) continue;
        g.face(c-2,c,c+1);
        g.face(c-2,c+1,c-1);
    }
}
// Both sides of the beam carry a line of light.
void archLight(Geo g,const Arch& arch,int parts,float off,float half,Mat lamp) {
    archFace(g,arch,parts,{off,half},{off,-half},lamp);
    archFace(g,arch,parts,{-off,-half},{-off,half},lamp);
}

void lakeside(Tile& out,const Cell& cell,int detail) {
    if (out.mesh.fixturesOnly()) return;
    Geo g{out.mesh};
    unsigned seed=0;
    for (const auto& lake:speedway::Lakes) for (float s=lake.s.from+40;s<lake.s.to-30;s+=20) {
        const V3 p=speedway::trackside(s,speedway::LakeBank-speedway::lakeWidth(s)-7.5f);
        seed=mixBits(seed+7300u);
        if (owns(cell,p.xy())) blossom(g.local(p),seed,detail);
    }
    const int parts=detail==0 ? 28 : detail==1 ? 14 : 8;
    const float w=detail==2 ? .42f : .26f,h=detail==2 ? .5f : .4f;
    for (const Arch& arch:arches()) if (owns(cell,(arch.foot+arch.over*.5f).xy())) {
        const V2 corners[]{{-w,h},{w,h},{w,-h},{-w,-h}};
        for (int i=0;i<4;++i) archFace(g,arch,parts,corners[i],corners[(i+1)%4],shellWhite);
        archLight(g,arch,parts,w+.02f,.42f*h,ice);
    }
}

// Video walls in the infield. Offsets like the masts, then width, height and the bottom edge.
struct Wall {float s,u,width,height,foot;};
constexpr std::array<Wall,5> Walls{{
    {172,-66,40,17,13},{-215,-60,40,17,13},{690,-46,34,15,14},{-690,-46,34,15,14},{1690,-46,34,15,9}
}};
Frame wallFrame(const Wall& wall) { // Origin under the middle of the picture, which looks towards -y.
    const Hit h=speedway::oval(wall.s);
    const V2 side=right(h.tangent.xy()),p=h.p.xy()+side*wall.u;
    return pose({p,Shelf+speedway::rise(p)},heading(-1.f*h.tangent.xy()));
}
void videoWall(Tile& out,const Frame& at,const Wall& wall,std::string_view name,int detail) {
    Geo g{out.mesh,at};
    const float w=wall.width,z=wall.foot+.5f*wall.height;
    if (out.mesh.layout) {
        for (float s:{-1.f,1.f}) g.fixture({1.6f,3.4f},wall.foot+wall.height,{s*.32f*w,1.8f,0});
        return;
    }
    if (out.mesh.loose) return;
    g.box({0,.6f,z},{w+1.2f,1.f,wall.height+1.2f},dark);
    for (float s:{-1.f,1.f}) {
        g.box({0,.02f,z+s*.5f*(wall.height+.9f)},{w+1.4f,.2f,.22f},s>0 ? coral : ice);
        for (float y:{.9f,3.1f}) g.beam({s*.32f*w,y,-.4f},{s*.32f*w,y,wall.foot+wall.height*(y>2 ? .8f : 1)},.6f,.5f,shellWhite);
        if (detail==2) continue;
        for (int i=0;i<8;++i) {
            const float a=(wall.foot+wall.height*.8f)*float(i)/8,b=(wall.foot+wall.height*.8f)*float(i+1)/8;
            g.beam({s*.32f*w,i%2 ? .9f : 3.1f,a},{s*.32f*w,i%2 ? 3.1f : .9f,b},.2f,.2f,frame);
        }
    }
    // The back carries the name for everyone behind it.
    for (float q:{-.36f,.36f}) g.box({0,1.13f,z+q*wall.height},{w-2,.06f,.16f},q>0 ? coral : ice);
    g.text({0,1.16f,z},Outward,Up,name,.82f*w/float(name.size()),lit(0xffffff,2.4f));
    if (detail) return;
    for (int i=0;i<10;++i) g.box({w*(float(i)-4.5f)/10,1.05f,z},{.16f,.12f,wall.height},frame);
    for (float q:{-.47f,.47f}) g.box({0,1.5f,z+q*wall.height},{w,.9f,.12f},frame);
}

// The projector on the infield plaza. The picture above it is drawn in the moving layer.
void projector(Tile& out,int detail) {
    Geo g{out.mesh,pose({speedway::Hologram,speedway::Paving},0)};
    const int sides=detail==0 ? 64 : detail==1 ? 32 : 16;
    if (out.mesh.layout) {
        for (int i=0;i<4;++i) g.local({},.25f*Pi*float(i)).fixture({40,16},2.4f);
        return;
    }
    if (out.mesh.loose) return;
    for (int i=0;i<3;++i) {
        const float r=21-2.4f*float(i),z=.8f*float(i);
        g.tube({0,0,z-.1f},{0,0,z+.8f},r,i==1 ? cladding : shellWhite,sides);
        g.tube({0,0,z+.56f},{0,0,z+.68f},r+.03f,i==1 ? coral : ice,sides,false);
    }
    g.tube({0,0,2.4f},{0,0,2.46f},14.6f,black,sides);
    g.torus({0,0,2.5f},Up,14.2f,.34f,ice,sides,detail ? 4 : 8);
    g.torus({0,0,2.5f},Up,7.2f,.22f,ice,sides,detail ? 4 : 8);
    for (int i=0;i<8;++i) {
        Geo eye=g.local({dir(Tau*float(i)/8)*17.6f,1.8f},Tau*float(i)/8);
        eye.cone({0,0,0},{-.9f,0,2.9f},1.25f,.8f,dark,detail ? 6 : 16);
        eye.tube({-.92f,0,2.92f},{-.94f,0,2.98f},.66f,lit(0xc9f4ff,8),detail ? 6 : 16);
        if (detail==2) continue;
        for (float s:{-1.f,1.f}) eye.beam({.5f,s*1.25f,-.2f},{-.6f,s*.95f,2.2f},.18f,.3f,shellWhite);
    }
    if (detail<2) for (int i=0;i<4;++i)
        out.lights.push_back({g.frame.point({dir(Tau*(float(i)+.5f)/4)*24.f,7}),0x8fe4ff,34,15000,-Up,70});
}

// Paddock. Every team parks two transporters with an awning between them, and a glass house across the lane.
void transporter(Geo g,const Team& team,int detail) { // +x is the way it drives.
    if (g.fixture({17,2.6f},4.1f) || g.mesh.fixturesOnly()) return;
    // A pale sweep down each side of the trailer, and a line of light along its eaves.
    Geo rear=g.local({.52f,0,0});
    semiTrailer(rear,Load::Cold,team.color,team.name,unsigned(team.number),detail);
    truckCab(g.local({1.f,0,0}),pale(team) ? 0xe9ecec : team.color,unsigned(team.number),true,detail);
    for (float s:{-1.f,1.f}) {
        const float y=s*1.262f;
        V3 q[]{{1.9f,y,1.3f},{3.1f,y,1.3f},{4.4f,y,3.8f},{3.6f,y,3.8f}};
        if (s>0) std::swap(q[1],q[3]);
        rear.quad(q[0],q[1],q[2],q[3],pale(team) ? lacquer(0x35434b) : lacquer(0xe9ecec));
        if (detail<2) rear.box({-2.2f,s*1.27f,3.90f},{13.2f,.04f,.05f},lit(team.color,2.2f));
    }
}

void tyreStack(Geo g,int high,RGB cover,int detail) {
    if (g.fixture({.72f,.72f},.3f*float(high)) || g.mesh.fixturesOnly() || detail==2) return;
    for (int i=0;i<high;++i) {
        g.tube({0,0,.31f*float(i)+.02f},{0,0,.31f*float(i)+.29f},.35f,rubber(),detail ? 6 : 10);
        if (!detail && i==high-1) g.tube({0,0,.31f*float(i)+.12f},{0,0,.31f*float(i)+.19f},.352f,{cover,.6f,0,.05f},10,false);
    }
}

void teamAwning(Geo g,const Team& team,unsigned seed,int detail) { // Between two transporters, x across, open towards +y.
    const float w=6.2f,d=6.5f;
    if (g.mesh.layout) {
        for (float s:{-1.f,1.f}) g.fixture({.3f,.3f},4,{s*.5f*w,d,0});
    } else if (!g.mesh.loose) {
        const Mat cloth{team.color,.75f,0,.05f},under{mixColor(team.color,0xffffff,.55f),.8f,0,.16f};
        for (float s:{-1.f,1.f}) {
            const V3 eave{s*.5f*w,-d,3.6f},ridge{0,-d,4.5f},run{0,2*d,-.25f};
            if (s<0) {
                g.quad(eave,ridge,ridge+run,eave+run,cloth);
                g.quad(ridge-Up*.05f,eave-Up*.05f,eave+run-Up*.05f,ridge+run-Up*.05f,under);
            } else {
                g.quad(ridge,eave,eave+run,ridge+run,cloth);
                g.quad(eave-Up*.05f,ridge-Up*.05f,ridge+run-Up*.05f,eave+run-Up*.05f,under);
            }
            g.beam({s*.5f*w,d,0},{s*.5f*w,d,3.35f},.12f,.12f,frame);
        }
        g.box({0,0,4.05f},{.16f,2*d-1,.08f},lit(0xffecd0,3));
        if (detail<2) {
            g.box({0,d+.02f,3.5f},{w,.05f,.5f},cloth);
            g.text({0,d+.06f,3.5f},Outward,Up,team.name,.42f,lit(0xffffff,1.2f));
            g.box({0,-d+1,.5f},{3.4f,.8f,1},{0xb9c1c4,.4f,.4f});
            g.box({0,-d+.7f,1.7f},{2.2f,.08f,1.1f},lit(0x2f8cff,.8f));
        }
        if (!detail) for (int i=0;i<4;++i) {
            const unsigned v=mixBits(seed+unsigned(i)*17u);
            traveller(g.local({float(int(v&7))*.6f-2.1f,-3+2.4f*float(i),0},float(v>>4&63)*.1f),v,i<2);
        }
    }
    if (g.mesh.loose) return;
    for (int i=0;i<3;++i) tyreStack(g.local({-2.6f+.8f*float(i%2),2.2f+.85f*float(i),0}),4-(i&1),team.color,detail);
}

void teamHouse(Geo g,const Team& team,unsigned seed,int detail) { // Two glass floors and a roof terrace, open towards -y.
    const float w=15,d=8;
    if (g.fixture({w,d},7.2f) || g.mesh.fixturesOnly()) return;
    const Mat body{team.color,.35f,.15f,.03f};
    for (int f=0;f<3;++f) g.box({0,f==2 ? -.6f : 0,3.4f*float(f)+.12f},{w+(f==2 ? 1.2f : .2f),d+(f==2 ? 1.6f : .2f),.3f},f==2 ? shellWhite : dark);
    g.box({0,-.5f*d-1.42f,6.94f},{w+1.1f,.05f,.14f},lit(team.color,3));
    g.box({0,.5f*d-.1f,3.4f},{w,.3f,6.8f},cladding);
    for (float s:{-1.f,1.f}) {
        g.box({s*(.5f*w-.1f),.5f*d-1.2f,3.4f},{.34f,2.2f,6.8f},body);
        g.beam({s*(.5f*w+.1f),-.5f*d-1.3f,0},{s*(.5f*w+.1f),-.5f*d+.2f,6.9f},.24f,.6f,body);
    }
    for (int f=0;f<2;++f) {
        const float z=3.4f*float(f)+1.85f;
        if (detail==2) {
            g.box({0,-.5f*d+.4f,z},{w-.6f,.1f,2.9f},lit(0xffdcae,.24f));
            continue;
        }
        for (int i=0;i<3;++i) g.interior({(float(i)-1)*4.8f,-.5f*d+.3f,z},Inward,f ? 12+int(seed>>i&3) : 10+int(seed>>(2*i)&3)%6,4.6f,3,2.4f);
        for (float s:{-1.f,1.f}) g.interior({s*(.5f*w-.06f),-.9f,z},{0,-s,0},f ? 12+int(seed>>(f+3)&3) : 9,d-2.6f,3,2.4f);
    }
    if (detail==2) return;
    g.box({0,-.5f*d-.35f,3.62f},{9.4f,.24f,.9f},black);
    g.text({0,-.5f*d-.49f,3.6f},Inward,Up,team.name,.8f,lit(team.ink,2.6f));
    const std::string number=std::to_string(team.number);
    for (float s:{-1.f,1.f}) g.text({s*(.5f*w+.09f),.5f*d-1.2f,5.1f},{0,-s,0},Up,number,1.7f,lettering(team));
    g.text({0,.5f*d+.07f,5.3f},Outward,Up,team.name,1.f,painted);
    // Shade sails over the terrace.
    for (float x:{-3.8f,3.8f}) {
        const V3 a{x-3,-3.9f,9.3f},b{x+3,-3.9f,9.8f},c{x+3,2.4f,9.2f},e{x-3,2.4f,9.9f},top=(a+c)*.5f-Up*.35f;
        for (auto [p,q]:{std::pair{a,b},{b,c},{c,e},{e,a}}) g.tri(p,q,top,{team.color,.8f,0,.10f});
        for (V3 p:{a,b,c,e}) g.beam({p.xy(),7},p,.08f,.08f,frame);
    }
    if (detail) return;
    rail(g,{-.5f*w,-.5f*d-.1f,7},{.5f*w,-.5f*d-.1f,7},8);
    g.box({-4.6f,.5f*d+.08f,1.2f},{1.1f,.08f,2.2f},dark);
    g.box({-4.6f,.5f*d+.5f,2.6f},{1.8f,1,.1f},body);
    for (int i=0;i<3;++i) {
        g.box({1.6f+1.9f*float(i),.5f*d+.35f,.75f},{1.4f,.6f,1.1f},steel(0x9aa6ac));
        g.tube({1.6f+1.9f*float(i),.5f*d+.66f,.78f},{1.6f+1.9f*float(i),.5f*d+.69f,.78f},.4f,dark,12);
    }
    for (int i=0;i<3;++i) {
        const unsigned v=mixBits(seed+unsigned(i)*41u);
        traveller(g.local({(float(i)-1)*4+float(v&7)*.2f,-.5f*d-1.6f-float(v>>3&3)*.5f,0},float(v>>6&63)*.1f),v,false);
        traveller(g.local({(float(i)-1)*4.4f,-1.5f,6.96f},float(v>>12&63)*.1f),v+3,true);
    }
}

void lotLamp(Tile& out,V3 foot,float yaw,int detail) {
    Geo g{out.mesh,pose(foot,yaw)};
    if (g.fixture({.5f,.5f},11) || g.mesh.fixturesOnly()) return;
    g.cone({0,0,0},{0,0,11},.16f,.09f,frame,detail ? 4 : 10,false);
    for (float s:{-1.f,1.f}) {
        g.beam({0,0,10.8f},{0,s*2.2f,11.1f},.09f,.09f,frame);
        g.box({0,s*2.1f,11.05f},{.4f,1.3f,.12f},dark);
        g.quad({.16f,s*2.1f-.55f,10.98f},{-.16f,s*2.1f-.55f,10.98f},{-.16f,s*2.1f+.55f,10.98f},{.16f,s*2.1f+.55f,10.98f},lit(0xeaf3ff,6));
    }
    lightPool(g,15,0xcfe2ff,.16f,detail ? 10 : 20);
    if (detail<2) out.lights.push_back({foot+Up*10.6f,0xe4eeff,26,9000,-Up,66,10.6f});
}

void table(Geo g,unsigned seed,int detail) {
    if (g.fixture({1.1f,1.1f},1.08f) || g.mesh.fixturesOnly() || detail==2) return;
    const Mat shade{Teams[seed%Teams.size()].color,.8f,0,.07f};
    g.tube({0,0,0},{0,0,2.5f},.035f,frame,detail ? 4 : 8,false);
    g.tube({0,0,1.02f},{0,0,1.07f},.52f,{0xc9c6bb,.4f},detail ? 6 : 16);
    g.cone({0,0,2.25f},{0,0,2.85f},1.6f,.05f,shade,8,false);
    if (detail) return;
    for (int i=0;i<2+int(seed>>4&1);++i) {
        const float a=Tau*float(i)/3+float(seed&7);
        traveller(g.local({dir(a)*.95f,0},a+Pi),mixBits(seed+unsigned(i)),false);
    }
}

void planter(Geo g,unsigned seed,int detail) {
    if (g.fixture({3,3},.8f) || g.mesh.fixturesOnly()) return;
    g.cone({0,0,0},{0,0,.72f},1.3f,1.55f,paleConcrete,detail==2 ? 6 : detail ? 8 : 20);
    g.cone({0,0,.7f},{.15f,.1f,5},.16f,.08f,{0x5f4a38,.8f},detail ? 4 : 7,false);
    for (int i=0;i<(detail==2 ? 1 : 3);++i)
        g.leafCluster({.2f+.8f*float(i-1),.6f*float(i%2)-.2f,5+.6f*float(i%2)},{2.1f,2,1.7f},0,0x5d8a48,Rng{seed+unsigned(i)},detail);
    if (!detail) g.tube({0,0,.30f},{0,0,.36f},1.43f,warm,20,false);
}

void paddock(Tile& out,const Cell& cell,int detail) {
    const auto& site=speedway::Paddock;
    const auto spot=[&](V2 p,float yaw) {return Geo{out.mesh,pose({site.center+p,speedway::Paving},yaw)};};
    const auto here=[&](V2 p) {return owns(cell,site.center+p);};
    const float pitch=(2*site.half.x-24)/float(Teams.size());
    for (std::size_t i=0;i<Teams.size();++i) {
        const Team& team=Teams[i];
        const unsigned seed=mixBits(9100u+unsigned(i));
        const float x=-site.half.x+12+pitch*(float(i)+.5f);
        const V2 trucks{x-6,-site.half.y+12},house{x,site.half.y-19};
        for (float s:{-1.f,1.f}) {
            const V2 p=trucks+V2{s*4.6f,0};
            if (here(p)) transporter(spot(p,.5f*Pi),team,detail);
        }
        if (here(trucks)) teamAwning(spot(trucks,0),team,seed,detail);
        if (here(house)) teamHouse(spot(house,0),team,seed,detail);
        for (int k=0;k<4;++k) {
            const V2 p=k<2 ? house+V2{11*(k ? 1.f : -1.f),-1} : house+V2{k==2 ? -4.6f : 4.6f,-9.2f};
            if (!here(p)) continue;
            if (k==0) planter(spot(p,0),seed,detail);
            else if (k>1) table(spot(p,0),mixBits(seed+unsigned(k)),detail);
            else for (int j=0;j<3;++j) tyreStack(spot(p+V2{0,.9f*float(j)},0),3+j%2,team.color,detail);
        }
        const V2 cones=trucks+V2{9.5f,8},lamp{x+.5f*pitch-1,-7};
        if (here(cones)) for (int k=0;k<4;++k) {
            Geo g=spot(cones+V2{0,-3.f*float(k)},0);
            if (!g.fixture({.42f,.42f},.78f,{},Fixture::Cone) && !g.mesh.fixturesOnly() && detail<2) apronPiece(g,Fixture::Cone,0,detail);
        }
        if (i%2==0 && here(lamp)) lotLamp(out,{site.center+lamp,speedway::Paving},0,detail);
        if (detail || out.mesh.fixturesOnly() || !here({x,0})) continue;
        for (int k=0;k<5;++k) { // Crews on the lane.
            const unsigned v=mixBits(seed+unsigned(k)*53u);
            traveller(spot({x+34*float(v&255)/255.f-17,-4+7*float(v>>8&255)/255.f},float(v>>16&63)*.1f),v,k>1);
        }
    }
}

// Visitors' cars. Bays are painted here, so every car stands between its own lines.
constexpr float StallWidth=2.7f,StallDepth=5.2f,Module=17.8f;
// Cars drive in through every row, straight on from the gates in the field's north edge.
bool gateLane(const speedway::Site& site,V2 p) {
    return std::any_of(speedway::Gates.begin(),speedway::Gates.end(),[&](V2 gate) {
        return std::abs(p.x-gate.x)<9 && std::abs(gate.y-site.center.y+site.half.y)<60;
    });
}
void parkingField(Tile& out,const City& city,const Cell& cell,const speedway::Site& site,int detail) {
    constexpr RGB paints[]{0x20262c,0xc9cdcb,0x7d868c,0x8a2430,0x27476a,0x3b5a4a,0xb7a98a,0x51565c};
    const V2 low=site.center-site.half;
    const int modules=int(2*site.half.y/Module),stalls=int(2*site.half.x/StallWidth);
    const V2 origin{cell.x*CellSize,cell.y*CellSize};
    if (low.x>origin.x+CellSize || low.y>origin.y+CellSize || low.x+2*site.half.x<origin.x || low.y+2*site.half.y<origin.y) return;
    Geo world{out.mesh};
    const Mat paint{0xd6dbd8,.6f,0,.04f,Surface::Marking};
    for (int m=0;m<modules;++m) for (int side=0;side<2;++side) {
        const float y=low.y+Module*float(m)+(side ? Module-.5f*StallDepth : .5f*StallDepth);
        if (cellCoord(y)!=cell.y) continue;
        for (int i=std::max(0,int((origin.x-low.x)/StallWidth)-1);i<stalls;++i) {
            const V2 p{low.x+StallWidth*(float(i)+.5f),y};
            if (p.x>origin.x+CellSize) break;
            if (!owns(cell,p) || gateLane(site,p)) continue;
            if (!side && i%3==0 && !detail && !out.mesh.fixturesOnly()) { // The middle of the lane between two rows.
                const V3 a{p+V2{0,.5f*Module-.5f*StallDepth},Shelf+.012f};
                world.quad(a+V3{-1,-.06f,0},a+V3{1,-.06f,0},a+V3{1,.06f,0},a+V3{-1,.06f,0},paint,{2,.1f});
            }
            if (i%44<2) continue; // Ways across the rows.
            const unsigned k=mixBits(unsigned(i)*733u+unsigned(m*2+side)*7919u+unsigned(site.half.x));
            if (detail<2 && !out.mesh.fixturesOnly()) for (float s:{-1.f,1.f}) {
                if (s>0 && !gateLane(site,p+V2{StallWidth,0})) continue;
                const V3 a{p+V2{s*.5f*StallWidth,-.5f*StallDepth},Shelf+.012f};
                world.quad(a+V3{-.05f,0,0},a+V3{.05f,0,0},a+V3{.05f,StallDepth,0},a+V3{-.05f,StallDepth,0},paint,{.1f,3});
            }
            if (i%22==11 && !side && m%2==0) {
                const V3 foot{p-V2{.5f*StallWidth,.5f*StallDepth},Shelf};
                lotLamp(out,foot,0,detail);
                if (detail<2 && !out.mesh.fixturesOnly()) { // Everybody has to find their car again.
                    const char row[]{char('A'+m/2),char('1'+i/22%9)};
                    for (float s:{-1.f,1.f}) {
                        Geo sign=world.local(foot+Up*4.6f,s>0 ? 0 : Pi);
                        sign.box({.2f,0,0},{.06f,1.5f,1.5f},lit(0x1f6fe0,.9f));
                        sign.text({.24f,0,0},{0,-1,0},Up,{row,2},1.05f,lit(0xffffff,2.6f));
                    }
                }
            }
            // Fuller towards the stands, and in clumps where people arrived together.
            const float full=.92f-.05f*float(m)-.08f*float(mixBits(unsigned(i/9)*31u+unsigned(m)*97u)&3);
            if (float(k%1000)*.001f>full) continue;
            TrafficCar car;
            car.style=(k>>10)%8==0 ? 1 : (k>>10)%2 ? 3 : 0;
            car.color=paints[(k>>14)%8];
            const float yaw=(side!=0)==((k>>18)%5!=0) ? .5f*Pi : -.5f*Pi;
            parkedCar(world.local({p+V2{.12f*float(int(k>>20&3)-1),.2f*float(int(k>>22&3)-1)},Shelf},yaw),city,car,detail==1 && k%3 ? 2 : detail,false,k%9!=0);
        }
    }
}

// Behind the main stand: food, a race shop, tables and the gates.
void kiosk(Geo g,int kind,unsigned seed,int detail) { // Counter towards -y.
    struct Trade {std::string_view name; RGB color; int room;};
    constexpr std::array<Trade,8> trades{{
        {"THREE LADLES",0xb8231f,8},{"RACE SHOP",0x1d2226,10},{"FRIED FISH",0x2456a8,9},{"DOCK COFFEE",0x6b4a32,11},
        {"COLD DRINKS",0x168a86,8},{"TEAM CAPS",0xc9402f,10},{"NIGHT NOODLES",0xd08a22,9},{"PROGRAMS",0x5b3a96,11}
    }};
    const Trade& trade=trades[std::size_t(kind)%trades.size()];
    const float w=7.2f,d=3.2f;
    if (g.fixture({w,d},3.2f) || g.mesh.fixturesOnly()) return;
    const Mat body{trade.color,.42f,.2f,.03f,Surface::Metal},trim{0xe8e6de,.7f,0,.05f};
    g.box({0,.25f,1.5f},{w,d-.5f,3},body);
    g.box({0,0,3.1f},{w+.3f,d+.3f,.2f},dark);
    g.box({0,0,3.1f},{w+.34f,d+.34f,.08f},ice);
    if (detail==2) {
        g.quad({-.5f*w+.4f,-.5f*d+.48f,1},{.5f*w-.4f,-.5f*d+.48f,1},{.5f*w-.4f,-.5f*d+.48f,2.6f},{-.5f*w+.4f,-.5f*d+.48f,2.6f},lit(0xffd9a6,.5f));
        return;
    }
    g.interior({0,-.5f*d+.44f,1.78f},Inward,trade.room,w-.7f,1.7f,2.7f);
    g.box({0,-.5f*d+.1f,.92f},{w-.4f,.75f,.12f},{0xd8d4c8,.35f,.1f});
    g.box({0,-.5f*d+.35f,.45f},{w-.4f,.2f,.9f},trim);
    // Striped awning, menu boards under it and the name on the roof.
    const int stripes=detail ? 6 : 12;
    for (int i=0;i<stripes;++i) {
        const float a=-.5f*w+w*float(i)/float(stripes),b=a+w/float(stripes);
        g.quad({a,-.5f*d-1.5f,2.5f},{b,-.5f*d-1.5f,2.5f},{b,-.5f*d+.4f,3},{a,-.5f*d+.4f,3},i%2 ? trim : Mat{trade.color,.8f,0,.05f});
    }
    g.box({0,-.5f*d+.1f,3.75f},{w-.8f,.3f,1.05f},black);
    g.text({0,-.5f*d-.08f,3.74f},Inward,Up,trade.name,std::min(.86f,(w-1.4f)/(.6f*float(trade.name.size()))),lit(0xfff1d8,3));
    if (detail) return;
    // Back door, extractor and cold boxes.
    g.box({-2.2f,.5f*d+.02f,1.1f},{1,.06f,2.1f},dark);
    g.box({1.4f,.5f*d+.15f,2.2f},{1.2f,.3f,.9f},steel(0x9aa6ac));
    for (int i=0;i<4;++i) g.box({1.4f,.5f*d+.32f,1.9f+.2f*float(i)},{1.06f,.03f,.07f},black);
    for (int i=0;i<3;++i) g.box({.2f+1.1f*float(i),.5f*d+.36f,.42f},{1,.66f,.84f},i%2 ? trim : steel(0xb9c3c8));
    for (float s:{-1.f,1.f}) {
        g.text({s*(.5f*w+.02f),.25f,2},{0,-s,0},Up,trade.name,std::min(.5f,2.5f/(.58f*float(trade.name.size()))),painted);
        g.beam({s*(.5f*w-.1f),-.5f*d-1.45f,2.5f},{s*(.5f*w-.1f),-.5f*d+.3f,2.1f},.05f,.05f,frame);
        g.box({s*2.4f,-.5f*d+.38f,2.42f},{1.5f,.05f,.5f},lit(0xffc46a,1.4f));
    }
    const int queue=2+int(seed%4);
    for (int i=0;i<queue;++i) {
        const unsigned v=mixBits(seed+unsigned(i)*13u);
        traveller(g.local({.6f*float(int(seed>>5&3))-1+.18f*float(v&3),-.5f*d-1.1f-.85f*float(i),0},.5f*Pi+.12f*float(int(v>>3&7)-3)),v,i>1);
    }
}

void entryGate(Geo g,char letter,int detail) { // Walkway along y.
    if (g.mesh.layout) {
        for (float s:{-1.f,1.f}) g.fixture({1,1.4f},7,{s*8,0,0});
        for (int i=0;i<6;++i) g.fixture({.3f,1.6f},1.1f,{-5+2.f*float(i),0,0});
        return;
    }
    if (g.mesh.loose) return;
    for (float s:{-1.f,1.f}) {
        g.beam({s*8.6f,0,0},{s*7.4f,0,7.2f},1,1.3f,shellWhite);
        g.beam({s*8.05f,0,0},{s*6.85f,0,7.1f},.08f,1.34f,coral);
    }
    g.box({0,0,7.1f},{16,1.3f,1.5f},dark);
    g.box({0,0,6.3f},{16.2f,1.4f,.12f},ice);
    if (detail==2) return;
    std::string name="GATE ";
    name.push_back(letter);
    for (V3 read:{Inward,Outward}) {
        const V3 out=cross(Up,read);
        g.text(V3{0,0,7.1f}+out*.67f,read,Up,name,1.2f,lit(0xffffff,3));
    }
    for (int i=0;i<6;++i) {
        const float x=-5+2.f*float(i);
        g.box({x,0,.52f},{.28f,1.6f,1.04f},steel(0xa8b2b8));
        g.box({x,-.5f,1.06f},{.2f,.4f,.04f},lit(i%3==1 ? 0xffb02e : 0x3dff9a,3));
    }
}

void plaza(Tile& out,const Cell& cell,int detail) {
    const auto spot=[&](float s,float u) {
        const Rib rib=ribAt(s,u);
        return Geo{out.mesh,pose(rib.foot,heading(speedway::oval(s).tangent.xy()))};
    };
    for (int i=-9;i<=9;++i) {
        const float s=30.f*float(i);
        const unsigned seed=mixBits(5200u+unsigned(i+20));
        const bool gate=i%5==0;
        Geo g=spot(s,gate ? 104.f : 97.f);
        if (owns(cell,g.frame.origin.xy())) {
            if (gate) entryGate(g,char('A'+(i+5)/5),detail);
            else kiosk(g,i+9,seed,detail);
        }
        for (int k=0;k<3;++k) {
            Geo at=spot(s+11+4.f*float(k),84.f+3.5f*float(k%2));
            if (owns(cell,at.frame.origin.xy())) table(at,mixBits(seed+unsigned(k)),detail);
        }
        Geo tree=spot(s+15,78);
        if (owns(cell,tree.frame.origin.xy())) planter(tree,seed,detail);
        // Bulbs on a sagging wire between two poles.
        Geo wire=spot(s,88);
        if (!owns(cell,wire.frame.origin.xy()) || detail==2) continue;
        if (wire.fixture({.3f,.3f},6) || out.mesh.fixturesOnly()) continue;
        wire.tube({0,0,0},{0,0,6},.09f,frame,detail ? 4 : 8);
        const int bulbs=detail ? 8 : 20;
        for (int b=0;b<bulbs;++b) {
            const auto hang=[&](float t) {return V3{30*t,0,5.9f-1.3f*4*t*(1-t)};};
            const V3 p=hang(float(b)/float(bulbs)),q=hang(float(b+1)/float(bulbs)),m=(p+q)*.5f;
            wire.quad(p-Up*.012f,q-Up*.012f,q+Up*.012f,p+Up*.012f,dark);
            wire.box(m-Up*.08f,{.09f,.09f,.12f},lit(0xffcf8a,5));
        }
        if (!detail && i%2==0) out.lights.push_back({wire.frame.point({15,0,4.4f}),0xffcf8a,17,3400,-Up,70});
    }
}

// The moving layer: pictures, running text, flashes, flags, light on the wall and the hologram.
float cycle(double time,double period,double offset,unsigned* turn=nullptr) {
    const double t=time/period+offset,whole=std::floor(t);
    if (turn) *turn=unsigned(std::int64_t(whole));
    return float(t-whole);
}

struct Screen {
    Geo g; // Origin in the middle of the picture, which looks towards -y. The reader's left is +x.
    float w,h;
    void field(float left,float low,float right,float high,Mat m,float lift=.03f) { // Fractions of the picture, from the reader's lower left corner.
        const float a=(.5f-left)*w,b=(.5f-right)*w,c=(low-.5f)*h,d=(high-.5f)*h;
        g.quad({b,-lift,c},{a,-lift,c},{a,-lift,d},{b,-lift,d},m);
    }
    void words(std::string_view text,float left,float middle,float size,Mat ink,bool centered=false) { // Size as a share of the height.
        const float high=size*h,run=.58f*high*float(text.size());
        g.text({(.5f-left)*w-(centered ? 0 : .5f*run),-.09f,(middle-.5f)*h},Inward,Up,text,high,ink);
    }
};

// The order changes slowly, one place at a time.
std::array<int,Teams.size()> runningOrder(double time) {
    std::array<int,Teams.size()> order{};
    std::array<float,Teams.size()> pace{};
    for (std::size_t i=0;i<order.size();++i) {
        order[i]=int(i);
        pace[i]=float(i)*.55f+1.1f*std::sin(Tau*cycle(time,140+23*double(i),.37*double(i)));
    }
    std::sort(order.begin(),order.end(),[&](int a,int b) {return pace[std::size_t(a)]<pace[std::size_t(b)];});
    return order;
}

void leaderboard(Screen screen,double time) {
    const Mat white=lit(0xffffff,1.7f);
    screen.field(0,0,1,1,lit(0x0b1116,.6f),.01f);
    screen.field(0,.82f,1,1,lit(0xe5253c,.62f));
    screen.words("NIGHT RACE",.035f,.905f,.125f,white);
    const int lap=int(std::fmod(time/43,200.))+1;
    screen.words("LAP "+std::to_string(lap),.76f,.905f,.125f,white);
    const auto order=runningOrder(time);
    for (int i=0;i<5;++i) {
        const Team& team=Teams[std::size_t(order[std::size_t(i)])];
        const float z=.72f-.155f*float(i);
        if (i%2==0) screen.field(0,z-.077f,1,z+.077f,lit(0x18222a,.6f),.02f);
        screen.words(std::to_string(i+1),.04f,z,.13f,lit(0xffc93a,1.6f));
        screen.field(.105f,z-.05f,.125f,z+.05f,lit(team.color,1.1f));
        screen.words(std::to_string(team.number),.15f,z,.12f,white);
        screen.words(team.name,.27f,z,.12f,white);
        const int gap=i ? 180*i+int(90*std::sin(time*.21+i)) : 0;
        const std::string tail=std::to_string(gap%1000);
        screen.words(i ? "+"+std::to_string(gap/1000)+"."+std::string(3-tail.size(),'0')+tail : "LEADER",.76f,z,.10f,lit(0xbfd4de,1.4f));
    }
}

// The original sponsors have dedicated headlines. Other posters carry their own copy.
void campaignPicture(Screen screen,int which) {
    if (which<0 || which>=CampaignCount) return;
    struct Crop {float middle; RGB field; std::string_view name,line;};
    constexpr std::array<Crop,8> crops{{
        {.307f,0x7a2a78,"SALTGLASS","DRY ROOMS"},{.470f,0x0a6f78,"WAKEBELL","EVERY TIDE"},{.297f,0x24206e,"HELIX","READ THE SEA"},
        {.724f,0x9c1a16,"THREE LADLES","OPEN ALL NIGHT"},{.307f,0x1b3fa0,"RIMEHOOK","COLD CHAIN"},{.541f,0x3b1a5c,"VESPER","AFTER DARK"},
        {.459f,0xc25a12,"FATHOMFOLD","MADE FOR WIND"},{.246f,0xa3121c,"KITE","RIDE HOME"}
    }};
    if (which>=int(crops.size())) {
        // Center five 1:2 portraits without stretching the lettering to fill the wall.
        screen.field(0,0,1,1,black,.01f);
        const float width=std::min(screen.w/5,.5f*screen.h);
        for (int i=0;i<5;++i)
            screen.g.poster({float(2-i)*width,-.03f,0},Inward,(which+11*i)%CampaignCount,width,2*width,1.9f);
        return;
    }
    const Crop& crop=crops[std::size_t(which)];
    screen.field(0,0,1,1,lit(crop.field,.42f),.01f);
    constexpr float share=.54f;
    const float span=std::min(1.f,.5f*screen.h/(screen.w*share)),top=clamp(crop.middle-.5f*span,0,1-span);
    const V2 uv=campaignUV(which,{0,top}),end=campaignUV(which,{1,top+span});
    const float a=.5f*screen.w,b=(.5f-share)*screen.w,c=.5f*screen.h;
    screen.g.quad({a,-.03f,c},{b,-.03f,c},{b,-.03f,-c},{a,-.03f,-c},{0xffffff,.34f,0,1.9f,Surface::Display},end-uv,uv);
    const float room=(1-share-.06f)*screen.w,size=std::min(.24f,room/(.58f*float(crop.name.size())*screen.h));
    screen.words(crop.name,share+.03f,.56f,size,lit(0xffffff,2));
    screen.words(crop.line,share+.03f,.34f,std::min(.10f,room/(.58f*float(crop.line.size())*screen.h)),lit(0xffffff,1.1f));
}

// The oval as seen from the main stand, with the cars on it.
void trackPicture(Screen screen,double time) {
    static const std::array<V2,72> line=[] {
        std::array<V2,72> out;
        for (std::size_t i=0;i<out.size();++i) out[i]=speedway::oval(speedway::lap()*float(i)/float(out.size())).p.xy();
        return out;
    }();
    static const V2 middle=(line[0]+line[line.size()/2])*.5f;
    screen.field(0,0,1,1,lit(0x0b1116,.6f),.01f);
    const float scale=std::min(.60f*screen.w/1560,.74f*screen.h/620);
    const auto at=[&](V2 p) {return V3{-(p.x-middle.x)*scale-.17f*screen.w,-.05f,-(p.y-middle.y)*scale};};
    for (std::size_t i=0;i<line.size();++i) {
        const V3 a=at(line[i]),b=at(line[(i+1)%line.size()]);
        const V3 n=unit(cross(b-a,V3{0,1,0}))*(.016f*screen.h);
        screen.g.quad(a-n,b-n,b+n,a+n,lit(0xe8f2f6,1.1f));
    }
    const auto order=runningOrder(time);
    for (std::size_t i=0;i<order.size();++i) {
        const float s=float(std::fmod(time*82,double(speedway::lap())))-46.f*float(i);
        const V3 p=at(speedway::oval(s).p.xy())-V3{0,.05f,0};
        const float r=.030f*screen.h;
        screen.g.quad(p+V3{-r,0,0},p-Up*r,p+V3{r,0,0},p+Up*r,lit(Teams[std::size_t(order[i])].color,2.6f));
    }
    screen.words("SABLE",.035f,.74f,.12f,lit(0xffffff,2));
    screen.words("SPEEDWAY",.035f,.57f,.12f,lit(0xffffff,2));
    screen.words("3.77 KM",.035f,.36f,.11f,lit(0xffc93a,1.8f));
    screen.words("BANKED 24",.035f,.22f,.11f,lit(0xffc93a,1.8f));
}

void titlePicture(Screen screen,double time) {
    screen.field(0,0,1,1,lit(0xe5253c,.55f),.01f);
    // Dark slats run through in the driving direction.
    for (int i=0;i<4;++i) {
        const float x=cycle(time,7,.25*i)*1.3f-.15f,a=(.5f-x)*screen.w,b=a-.07f*screen.w,c=.5f*screen.h,lean=.10f*screen.w;
        if (std::min(b,b-lean)<-.5f*screen.w || a>.5f*screen.w) continue;
        screen.g.quad({b,-.02f,-c},{a,-.02f,-c},{a-lean,-.02f,c},{b-lean,-.02f,c},lit(0xa3121c,.5f));
    }
    const bool late=cycle(time,8,0)>.5f;
    screen.words(late ? "START" : "NIGHT",.5f,.68f,.30f,lit(0xffffff,2.2f),true);
    screen.words(late ? "00:40" : "RACE",.5f,.32f,.30f,lit(0xffffff,2.2f),true);
}

void picture(Screen screen,double time,int offset) {
    unsigned page;
    cycle(time,9,0,&page);
    switch ((page+unsigned(offset))%6) {
        case 0: case 3: leaderboard(screen,time); break;
        case 1: case 4: campaignPicture(screen,int((page+unsigned(offset)*5)%CampaignCount)); break;
        case 2: trackPicture(screen,time); break;
        default: titlePicture(screen,time);
    }
}

void gantryPicture(Screen screen,double time) {
    const auto order=runningOrder(time);
    screen.field(0,0,1,1,lit(0x0b1116,.6f),.01f);
    if (cycle(time,14,0)<.5f) {
        screen.field(0,.52f,1,1,lit(0xe5253c,.62f));
        screen.words("NIGHT RACE 00:40",.5f,.76f,.36f,lit(0xffffff,2.4f),true);
        for (int i=0;i<3;++i) {
            const Team& team=Teams[std::size_t(order[std::size_t(i)])];
            const float x=.02f+.33f*float(i);
            screen.words(std::to_string(i+1),x,.25f,.30f,lit(0xffc93a,2.2f));
            screen.field(x+.05f,.12f,x+.065f,.40f,lit(team.color,1.3f));
            screen.words(team.name.substr(0,8),x+.075f,.25f,std::min(.28f,.235f*screen.w/(.58f*float(std::min<std::size_t>(8,team.name.size()))*screen.h)),lit(0xffffff,1.9f));
        }
    } else {
        // Arrows run the way the cars go, seen from the seat of the first one.
        for (int i=0;i<6;++i) {
            const float t=cycle(time,2.4,double(i)/6);
            const float z=t*1.24f-.12f,r=.10f;
            if (z<.02f || z+.22f>.98f) continue;
            for (float s:{-1.f,1.f}) {
                const float x0=.5f+s*(.5f-.02f),x1=.5f+s*(.5f-r);
                const float a=(.5f-x0)*screen.w,b=(.5f-x1)*screen.w,c=(z-.5f)*screen.h,d=(z+.12f-.5f)*screen.h,k=.10f*screen.h;
                V3 q[]{{a,-.03f,c},{b,-.03f,d},{b,-.03f,d+k},{a,-.03f,c+k}};
                if (a>b) {std::swap(q[0],q[1]); std::swap(q[2],q[3]);}
                screen.g.quad(q[0],q[1],q[2],q[3],lit(0xe5253c,2.2f));
            }
        }
        screen.words("DRIVE TOWARDS",.5f,.68f,.30f,lit(0xffffff,2.2f),true);
        screen.words("THE LIGHTS",.5f,.30f,.30f,lit(0xffffff,2.2f),true);
    }
}

const std::vector<std::pair<Bay,const Run*>>& allBays() {
    static const std::vector<std::pair<Bay,const Run*>> bays=[] {
        std::vector<std::pair<Bay,const Run*>> out;
        for (const Run& run:Runs) for (int i=0;i<run.bays;++i) out.emplace_back(standBay(run,i),&run);
        return out;
    }();
    return bays;
}

V3 seatAt(const Bay& bay,const StandPlan& plan,unsigned k) {
    const Tier& t=plan.upper.rows && (k&3)>1 ? plan.upper : plan.lower;
    const V2 row=t.row(float((k>>2&255)%unsigned(t.rows)));
    return bay.at(.06f+.88f*float(k>>10&1023)/1023.f,row.x+.4f,row.y);
}

void crowdMotion(Geo g,V3 observer,double time,int detail) {
    const float reach=detail ? 210.f : 330.f;
    for (const auto& [bay,run]:allBays()) {
        const StandPlan& plan=*run->plan;
        const V3 middle=bay.at(.5f,12,plan.lower.z+6);
        const float d2=len2(middle-observer);
        if (d2>reach*reach) continue;
        const V3 side=unit(bay.at(1,0,0)-bay.at(0,0,0)),front{-1.f*bay.a.out,0};
        // Flashes, each one gone after a few frames.
        for (int j=0;j<(detail ? 3 : 7);++j) {
            unsigned turn;
            const float f=cycle(time,2.6,.143*j+.071*double(bay.seed%97),&turn);
            if (f>.028f) continue;
            const V3 p=seatAt(bay,plan,mixBits(bay.seed+turn*911u+unsigned(j)*37u))+Up*1.35f+front*.3f;
            for (float r:{.10f,.30f}) g.quad(p-side*r,p-Up*r,p+side*r,p+Up*r,lit(0xf2f8ff,r<.2f ? 16.f : 4.f));
        }
        if (d2>.36f*reach*reach) continue;
        // Light sticks sway in time. Every half minute a wave runs along the stand and lifts them.
        const RGB tone=Sections[std::size_t(bay.index/2)%Sections.size()];
        const float crest=cycle(time,26,.01*double(run->seed))*float(run->bays+24)-12;
        for (int j=0;j<(detail ? 9 : 22);++j) {
            const unsigned k=mixBits(bay.seed*5u+unsigned(j)*101u);
            const float along=float(bay.index)+float(k>>10&1023)/1023.f-crest,lift=std::exp(-along*along*.35f);
            const float sway=(.35f+.45f*lift)*std::sin(float(std::fmod(time*3.6+double(k>>20&15)*.12,double(Tau))));
            const V3 p=seatAt(bay,plan,k)+Up*(1.15f+.55f*lift)+front*.25f+side*(.12f*sway);
            const V3 stick=(side*std::sin(sway)+Up*std::cos(sway))*.46f;
            g.quad(p-side*.03f,p+side*.03f,p+side*.03f+stick,p-side*.03f+stick,lit(tone,2.4f+4*lift));
        }
        if (mixBits(bay.seed+3u)%3) continue;
        // A big flag on a pole, swung from the front rows.
        const unsigned k=mixBits(bay.seed+77u);
        const Team& team=Teams[k%Teams.size()];
        const float swing=.55f*std::sin(float(std::fmod(time*1.9+double(k&15),double(Tau))));
        const V2 row=plan.lower.row(3);
        const V3 foot=bay.at(.3f+.4f*float(k>>8&255)/255.f,row.x+.3f,row.y+1.1f),pole=side*std::sin(swing)+Up*std::cos(swing);
        const V3 fly=side*std::cos(swing)-Up*std::sin(swing);
        g.beam(foot,foot+pole*3.6f,.05f,.05f,frame);
        for (int i=0;i<5;++i) {
            const auto edge=[&](int n) {
                const float t=float(n)/5;
                return foot+fly*(2.7f*t)+front*(.34f*t*std::sin(float(std::fmod(time*7,double(Tau)))-5*t));
            };
            const V3 a=edge(i),b=edge(i+1);
            g.quad(a+pole*1.8f,b+pole*1.8f,b+pole*2.7f,a+pole*2.7f,{team.color,.7f,0,.16f});
            g.quad(a+pole*2.7f,b+pole*2.7f,b+pole*3.6f,a+pole*3.6f,{team.ink,.7f,0,.16f});
        }
    }
}

// Names run along the main stand under the upper tier, the same way as the cars.
void ribbon(Geo g,V3 observer,double time) {
    constexpr std::string_view copy="SABLE SPEEDWAY / VESPER / NIGHT RACE 00:40 / THREE LADLES / KITE / ONE SEAT FREE / RIMEHOOK / WAKEBELL / HELIX / ";
    constexpr float pitch=.92f;
    // The board steps by whole letters. A steady glide would smear in the temporal filter.
    const float lead=pitch*float(std::fmod(std::floor(time*4),double(copy.size())));
    const float y=MainTiers.upper.y-.06f,z=MainTiers.upper.z-.75f;
    const float w=allBays()[std::size_t(Runs[0].bays/2)].first.width(y); // One width for all bays, so that no letter falls between two.
    for (const auto& [bay,run]:allBays()) {
        if (run!=&Runs[0]) break;
        if (len2(bay.at(.5f,y,z)-observer)>430.f*430.f) continue;
        const float from=w*float(bay.index);
        const V3 read=unit(bay.at(0,y,0)-bay.at(1,y,0));
        // The first letter leads, so the text reads from the reader's left.
        const int last=int(std::floor((lead-from)/pitch-.5f)),first=int(std::ceil((lead-from-w)/pitch-.5f));
        for (int n=first;n<=last;++n) {
            const int size=int(copy.size());
            const char letter=copy[std::size_t((n%size+size)%size)];
            if (letter==' ') continue;
            const float u=(lead-(float(n)+.5f)*pitch-from)/w;
            g.text(bay.at(u,y,z),read,Up,{&letter,1},1.32f,letter=='/' ? coral : lit(0xffffff,3.2f),.66f);
        }
    }
}

void wallRunners(Geo g,V3 observer,double time) {
    const float lap=speedway::lap();
    constexpr int count=42;
    const float gap=lap/count,start=float(std::fmod(time*75,double(gap)));
    for (int i=0;i<count;++i) {
        const float s=gap*float(i)+start;
        const Bay head=wallBay(s,s+7);
        const float d2=len2(head.a.foot-observer);
        if (d2>1500.f*1500.f) continue;
        const float r=d2>400.f*400.f ? .16f : .075f;
        const Mat m=wallLight(s);
        for (int k=0;k<2;++k) {
            const Bay part=k ? head : wallBay(s-9,s);
            face(g,part,-.05f,-.145f-r,-.05f,-.145f+r,lit(m.color,k ? 10.f : 5.f));
        }
        const int panel=int(s/lap*FencePanels);
        if (!apronLit(panel-2) || !apronLit(panel-1) || !apronLit(panel) || !apronLit(panel+2)) continue;
        const Edge back=apronEdge(s-9,ApronLight),front=apronEdge(s+7,ApronLight);
        const auto at=[&](const Edge& e,float u) {return e.p+V3{e.side*(u*1.2f*r),d2>400.f*400.f ? .16f : .06f};};
        g.quad(at(back,-1),at(front,-1),at(front,1),at(back,1),lit(m.color,8));
    }
    // Every third runner lights the arches on its way past them.
    for (const Arch& arch:arches()) {
        const float d2=len2(arch.foot-observer),flash=std::exp(-float(std::fmod(time*75+lap-arch.s,double(3*gap)))*.022f);
        if (d2<900.f*900.f && flash>.06f) archLight(g,arch,d2<250.f*250.f ? 28 : 16,.30f,.2f+.12f*flash,lit(0x9fe8ff,4.4f+12*flash));
    }
}

// A racing car drawn in lines of light over the infield, 88 m long. It turns once a minute and can be seen from the city.
void hologram(Geo world,V3 observer,double time,float daylight) {
    const V3 plaza{speedway::Hologram,speedway::Paving};
    const float distance=len(plaza+Up*60-observer);
    if (distance>5200) return;
    const float power=lerp(1.9f,6.f,daylight),width=std::max(.17f,.00095f*distance);
    const auto beamOf=[&](RGB color,float glow) {return Mat{color,.5f,0,glow*power,Surface::Spill};};
    const auto stroke=[&](V3 a,V3 b,Mat m,float wide=1) {
        const V3 side=unit(cross(b-a,observer-a))*(.5f*width*wide);
        world.quad(a-side,a+side,b+side,b-side,m);
        // Added light drowns in a bright sky, so by day the main lines are solid.
        if (daylight>.05f && m.glow>.9f*power) world.quad(a-side,a+side,b+side,b-side,lit(m.color,12*daylight));
    };
    constexpr RGB blue=0x4fd8ff,red=0xff3f55;
    const bool near=distance<1300;
    constexpr float scale=18.7f;
    const float sway=std::sin(Tau*cycle(time,11,0));
    const Frame body=pose(plaza+Up*(60+1.4f*sway),Tau*cycle(time,60,0),radians(4)*std::sin(Tau*cycle(time,17,0)),radians(5)*sway);
    const auto put=[&](V3 p) {return body.point(p*scale);};

    // Twelve points around the body at each station from tail to nose.
    constexpr int around=12;
    const int stations=near ? 30 : 16;
    const auto ring=[&](float x) {
        const float hull=section(x,{{-2.35f,.90f},{-1.6f,1.f},{-.6f,.90f},{.5f,.92f},{1.45f,.99f},{2.1f,.84f},{2.38f,.52f}});
        const float deck=section(x,{{-2.35f,.80f},{-1.4f,.87f},{-.4f,.70f},{.7f,.60f},{1.45f,.68f},{2.1f,.42f},{2.38f,.24f}});
        const float roof=std::max(deck+.02f,section(x,{{-2.1f,.80f},{-1.3f,.96f},{-.3f,1.14f},{.25f,1.12f},{1.05f,.72f},{1.3f,.60f}}));
        const float cabin=section(x,{{-2.1f,.24f},{-1.f,.52f},{0,.64f},{.7f,.55f},{1.3f,.34f},{2.38f,.24f}});
        const float floor=section(x,{{-2.35f,.26f},{-1.7f,.10f},{1.9f,.08f},{2.38f,.14f}});
        std::array<V3,around> p;
        const V2 half[]{{hull*.90f,floor},{hull,lerp(floor,deck,.40f)},{hull*.96f,deck*.94f},{cabin+.10f,deck},{cabin*.92f,lerp(deck,roof,.55f)},{cabin*.62f,roof}};
        for (int i=0;i<6;++i) {
            p[std::size_t(i)]=put({x,half[i].x,half[i].y});
            p[std::size_t(around-1-i)]=put({x,-half[i].x,half[i].y});
        }
        return p;
    };
    const float scan=cycle(time,4.2,0)*5.6f-2.8f;
    std::array<V3,around> before{};
    for (int j=0;j<=stations;++j) {
        const float x=lerp(-2.35f,2.38f,float(j)/float(stations));
        const auto now=ring(x);
        const float bright=std::exp(-12*(x-scan)*(x-scan));
        for (std::size_t i=0;i<around;++i) {
            const std::size_t k=(i+1)%around;
            stroke(now[i],now[k],beamOf(blue,.55f+2.2f*bright),j==0 || j==stations ? 1.6f : .8f);
            if (!j) continue;
            const bool crease=i==1 || i==3 || i==5 || i==6 || i==8 || i==10;
            if (crease || near) stroke(before[i],now[i],beamOf(blue,crease ? 1.2f : .45f),crease ? 1.4f : .8f);
            world.quad(before[i],now[i],now[k],before[k],beamOf(blue,.035f+.10f*bright));
        }
        before=now;
    }
    // Wheels spin, in red.
    const int spokes=near ? 24 : 14;
    for (float x:{-1.46f,1.44f}) for (float s:{-1.f,1.f}) {
        const float turn=-Tau*cycle(time,1.3,0);
        const auto rim=[&](float a,float r) {return put({x+r*std::cos(a),s*1.01f,.355f+r*std::sin(a)});};
        for (int i=0;i<spokes;++i) {
            const float a=Tau*float(i)/float(spokes),b=Tau*float(i+1)/float(spokes);
            stroke(rim(a,.355f),rim(b,.355f),beamOf(red,1.9f),1.5f);
            if (near) stroke(rim(a,.23f),rim(b,.23f),beamOf(red,.8f));
        }
        for (int i=0;i<5;++i) stroke(rim(turn+Tau*float(i)/5,.05f),rim(turn+Tau*float(i)/5,.23f),beamOf(red,1.3f));
    }
    // Rear wing, tail light and two long beams from the nose.
    for (float z:{1.10f,1.16f}) for (float x:{-2.42f,-2.10f}) stroke(put({x,-.94f,z}),put({x,.94f,z}),beamOf(blue,1.4f),1.3f);
    for (float s:{-1.f,1.f}) {
        const V3 plate[]{put({-2.48f,s*.95f,.92f}),put({-2.04f,s*.95f,.98f}),put({-2.04f,s*.95f,1.20f}),put({-2.48f,s*.95f,1.24f})};
        for (int i=0;i<4;++i) stroke(plate[i],plate[(i+1)%4],beamOf(blue,1.4f),1.2f);
        stroke(put({-2.36f,s*.25f,.66f}),put({-2.36f,s*.86f,.66f}),beamOf(red,4),2.6f);
        stroke(put({2.20f,s*.50f,.36f}),put({2.02f,s*.78f,.40f}),beamOf(0xe8fbff,4),2.6f);
        const V3 lamp=put({2.18f,s*.62f,.37f});
        world.tri(lamp,put({4.7f,s*.42f,.05f}),put({4.7f,s*1.25f,.05f}),beamOf(0xbff0ff,.10f));
    }
    // The projector's rays, and rings that climb them.
    for (int i=0;i<8;++i) {
        const V2 d=dir(Tau*float(i)/8);
        const V3 eye=plaza+V3{d*16.7f,4.7f},top=plaza+V3{d*31.f,55};
        const V3 side=unit(cross(top-eye,observer-eye));
        world.quad(eye-side*.4f,eye+side*.4f,top+side*4.5f,top-side*4.5f,beamOf(blue,.045f));
    }
    const int arcs=near ? 48 : 28;
    for (int i=0;i<4;++i) {
        const float t=cycle(time,9,.25*i),r=lerp(17.f,33.f,t);
        for (int k=0;k<arcs;++k)
            stroke(plaza+V3{dir(Tau*float(k)/float(arcs))*r,5+50*t},plaza+V3{dir(Tau*float(k+1)/float(arcs))*r,5+50*t},beamOf(blue,1.1f*std::sin(Pi*t)));
    }
    // The name runs around below the car. Only the side that faces the viewer reads the right way round.
    constexpr std::string_view title="SABLE SPEEDWAY   NIGHT RACE 00:40   ";
    for (std::size_t i=0;i<title.size();++i) {
        if (title[i]==' ') continue;
        const float a=Tau*(cycle(time,75,0)-float(i)/float(title.size()));
        const V3 n{dir(a),0},p=plaza+n*42.f+Up*42;
        if (dot(n,observer-p)>0) world.text(p,cross(n,Up),Up,title.substr(i,1),9.5f,lit(0xc6f5ff,lerp(1.6f,14.f,daylight)),.62f);
    }
}

} // namespace

void arenaGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    const V2 center=cellCenter(cell.x,cell.y);
    if (center.x<speedway::Low.x-CellSize || center.x>speedway::High.x+CellSize ||
        center.y<speedway::Low.y-CellSize || center.y>speedway::High.y+CellSize) return;
    stands(out,cell,detail);
    pits(out,cell,detail);
    catchFence(out,cell,detail);
    floodlight(out,cell,detail);
    groundLines(out,cell,detail);
    lakeside(out,cell,detail);
    paddock(out,cell,detail);
    plaza(out,cell,detail);
    if (owns(cell,speedway::Tower.center)) raceControl(out,detail);
    if (owns(cell,speedway::Start)) gantry(out,detail);
    if (owns(cell,speedway::Hologram)) projector(out,detail);
    for (V2 site:Masts) {
        const Hit h=speedway::oval(site.x);
        lightMast(out,cell,h.p.xy()+right(h.tangent.xy())*site.y,h.p.xy(),site.y>0 ? 54.f : 46.f,detail);
    }
    for (const auto& [foot,spot]:CircuitMasts) lightMast(out,cell,foot,spot,46,detail);
    for (const Wall& wall:Walls) if (owns(cell,wallFrame(wall).origin.xy())) videoWall(out,wallFrame(wall),wall,"SABLE SPEEDWAY",detail);
    for (const auto& site:speedway::Parking) parkingField(out,city,cell,site,detail);
}

void arenaMotion(Mesh& out,V3 observer,double time,int detail,float daylight) {
    Geo g{out};
    hologram(g,observer,time,daylight);
    if (observer.x<speedway::Low.x-1200 || observer.x>speedway::High.x+1200 ||
        observer.y<speedway::Low.y-1200 || observer.y>speedway::High.y+1200) return;
    for (std::size_t i=0;i<Walls.size();++i) {
        const Wall& wall=Walls[i];
        static const std::array<Frame,Walls.size()> frames=[] {
            std::array<Frame,Walls.size()> made;
            for (std::size_t k=0;k<made.size();++k) made[k]=wallFrame(Walls[k]);
            return made;
        }();
        const Frame& at=frames[i];
        if (dot(observer-at.origin,at.y)<0 && len2(observer-at.origin)<1800.f*1800.f)
            picture({g.local(at).local(Up*(wall.foot+.5f*wall.height)),wall.width,wall.height},time,int(i));
    }
    static const Frame bridge=gantryFrame(),control=controlFrame();
    const float along=dot(observer-bridge.origin,bridge.x);
    if (len2(observer-bridge.origin)<900.f*900.f)
        for (float s:{-1.f,1.f}) if (along*s>0) gantryPicture({g.local(bridge).local({s*1.62f,0,GantryLow+2},s*.5f*Pi),21.2f,4.8f},time);
    if (len2(observer-control.origin)<1000.f*1000.f) {
        const auto order=runningOrder(time);
        const float side=dot(observer-control.origin,control.x)<0 ? -1.f : 1.f;
        Screen board{g.local(control).local({side*5.78f,.1f,22.5f},side*.5f*Pi),6.2f,26.4f};
        for (std::size_t i=0;i<order.size();++i) {
            const Team& team=Teams[std::size_t(order[i])];
            const float z=.945f-.111f*float(i);
            board.words(std::to_string(i+1),.05f,z,.070f,lit(0xffc93a,2.6f));
            board.field(.30f,z-.040f,.36f,z+.040f,lit(team.color,1.4f));
            board.words(std::to_string(team.number),.44f,z,.078f,lit(0xffffff,2.6f));
        }
    }
    // Letters take no daylight, so the name on the grass needs more light of its own by day.
    const V2 name=speedway::from(80,-235);
    if (daylight>.05f) g.text({name,speedway::infield(name)+.2f},{1,0,0},{0,-1,0},"SABLE SPEEDWAY",36,lit(0xe8e7de,12*daylight),.66f);
    ribbon(g,observer,time);
    crowdMotion(g,observer,time,detail);
    wallRunners(g,observer,time);
}

void lowStand(Tile& out,const Frame& at,float length,int rows,float low,int index,int bays,int detail) {
    const V3 reach=at.x*(.5f*length);
    const StandPlan plan{{rows,1.4f,low,.92f,.46f,.010f},{},false};
    grandstand(out,{{at.origin-reach,at.y.xy()},{at.origin+reach,at.y.xy()},mixBits(7300u+unsigned(index)),index,index==0,index+1==bays},plan,detail);
}

void videoBoard(Tile& out,const Frame& at,float width,float height,float foot,std::string_view name,int campaign,int detail) {
    videoWall(out,at,{0,0,width,height,foot},name,detail);
    if (!out.mesh.fixturesOnly()) campaignPicture({Geo{out.mesh,at}.local(Up*(foot+.5f*height)),width,height},campaign);
}

void foodStall(Geo g,int kind,unsigned seed,int detail) {kiosk(g,kind,seed,detail);}

} // namespace night

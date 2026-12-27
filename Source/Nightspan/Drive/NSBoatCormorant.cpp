#include "NSShipFittings.h"

namespace night {
using namespace ship;
namespace {

// The night ferry across the harbour. She never turns round: a ramp, a wheelhouse and a pair of screws at either end,
// cars in between, and a lit saloon on top where people wait with a coffee.
constexpr Mat Cream{0xece6d6,.48f}, Boot{0x1a1d20,.60f}, Iron{0x3a3f43,.60f,.3f}, Yellow{0xf0b71f,.55f}, Lane{0xe8e6da,.7f,0,.08f}, Rubber=rubber(0x17181a),
              Glow{0xffc98a,.22f,.05f,.75f}, Dim{0xc98f55,.24f,.05f,.40f}, Pane=glass(0x141d23,.5f), Tube=lit(0xfff0cf,2.4f), Room{0xe9d3a8,.75f,0,.62f},
              Slats{0x8a5a34,.65f}, Felt{0x2e5a52,.90f};
constexpr float Lanes=1.55f, Under=4.70f, Upper=4.92f, Floor2=5.14f, Eave=7.30f, Roof=7.44f, Cap=7.78f, End=17.8f;

Lines lines() {
    return {{{{-17.6f,0,-.25f},{-14.5f,0,-1.10f},{-10,0,-1.55f},{-5,0,-1.68f},{0,0,-1.70f},{5,0,-1.68f},{10,0,-1.55f},{14.5f,0,-1.10f},{17.6f,0,-.25f}}},
            {{{-17.65f,2.55f,.05f},{-14.5f,3.45f,-.55f},{-10,4.05f,-1.0f},{-5,4.25f,-1.15f},{0,4.28f,-1.18f},{5,4.25f,-1.15f},{10,4.05f,-1.0f},{14.5f,3.45f,-.55f},{17.65f,2.55f,.05f}}},
            {{{-End,3.32f,2.05f},{-14.5f,4.05f,2.38f},{-10,4.42f,2.55f},{-5,4.54f,2.58f},{0,4.56f,2.58f},{5,4.54f,2.58f},{10,4.42f,2.55f},{14.5f,4.05f,2.38f},{End,3.32f,2.05f}}},
            0,0};
}

// A lit window in a frame, flat on a wall that looks along OUT.
void window(Geo g,V3 p,V3 out,V2 size,Mat m,int detail) {
    const V3 across=unit(cross(Up,out));
    const auto pane=[&](V2 s,float lift,Mat with) {
        const V3 a=across*(.5f*s.x),b=Up*(.5f*s.y),c=p+out*lift;
        g.quad(c-a-b,c+a-b,c+a+b,c-a+b,with);
    };
    if (detail>1) return pane(size,.045f,m);
    pane(size+V2{.14f,.14f},detail ? .04f : .010f,Black);
    pane(size,detail ? .08f : .022f,m);
    if (!detail) g.box(p+out*.03f-Up*(.5f*size.y+.09f),{std::abs(across.x)*(size.x+.2f)+std::abs(out.x)*.08f,std::abs(across.y)*(size.x+.2f)+std::abs(out.y)*.08f,.035f},Alu);
}

// The bow and the starboard side of one end. The other three quarters are the same.
void quarter(Geo q,int detail) {
    // The house beside the lanes: stairs, crew and engine room casing.
    constexpr float in=3.08f,ex=4.22f,end=9.6f;
    const auto side=[&](V3 a,V3 b,Mat skin) {wall(q,{a,b,b+Up*(Under-Lanes),a+Up*(Under-Lanes)},{},{},skin,skin,1);};
    side({end,ex,Lanes},{0,ex,Lanes},Cream);
    side({0,in,Lanes},{end,in,Lanes},Cream);
    side({end,in,Lanes},{end,ex,Lanes},Cream);
    for (float x:{3.55f,5.05f,6.55f,8.05f}) window(q,{x,ex,3.45f},{0,1,0},{.98f,.86f},x>8 ? Dim : Glow,detail);
    if (detail<2) {
        for (float x:{2.2f,5.0f,6.4f}) window(q,{x,in,3.30f},{0,-1,0},{.92f,.72f},x<3 ? Dim : Glow,detail);
        door(q,{8.1f,in-.01f,Lanes},{0,-1,0},{.80f,1.95f},Mat{0x2f6f73,.5f},detail);
        door(q,{end+.01f,.5f*(in+ex),Lanes},{1,0,0},{.72f,1.95f},Mat{0x2f6f73,.5f},detail);
        q.box({end+.05f,.5f*(in+ex),Lanes+2.30f},{.10f,.46f,.10f},Tube);
        louvre(q,{3.6f,in-.005f,2.6f},{0,-1,0},{.95f,1.15f},detail ? 3 : 8,Iron);
        lifeRing(q,{9.05f,ex,3.45f},{0,1,0},detail);
        // A yellow guard along the lanes.
        q.box({4.8f,in-.05f,Lanes+.45f},{9.4f,.10f,.16f},Yellow);
    }
    // The deck above on its posts.
    const std::array<V3,5> plan{V3{11.9f,0,Under},{11.9f,2.2f,Under},{11.5f,4.32f,Under},{9.0f,4.58f,Under},{0,4.58f,Under}};
    slab(q,plan,Upper-Under,Cream,Mat{0x4d5a58,.88f},Ceiling);
    if (detail<2) for (V2 p:{V2{11.2f,4.02f},{11.45f,2.75f}}) q.tube({p,Lanes},{p,Under},.085f,Cream,detail ? 5 : 12,false);
    // Lights in rows over the cars.
    if (detail<2) for (float x:{1.6f,4.8f,8.0f,10.9f}) q.box({x,1.5f,Under-.03f},{1.5f,.16f,.06f},Tube);
    if (!detail) for (float x:{1.1f,6.4f}) for (float y:{.35f,2.65f}) q.box({x+2.2f,y,Under-.05f},{5.2f,.07f,.10f},Cream); // Beams and pipes.
    const float rim=4.42f;
    const std::array<V3,4> port{V3{0,rim,Upper},{8.95f,rim,Upper},{11.36f,4.16f,Upper},{11.46f,4.08f,Upper}};
    const std::array<V3,3> front{V3{11.60f,3.16f,Upper},{11.76f,2.12f,Upper},{11.76f,0,Upper}};
    rail(q,port,1.05f,3,1.5f,Cream,detail);
    rail(q,front,1.05f,3,1.3f,Cream,detail);
    if (detail<2) stairs(q,{14.35f,3.42f,Lanes},{11.62f,3.62f,Upper},.78f,Grip,Cream,detail);
    if (detail<2) {
        // Slatted benches for the crossing.
        for (V3 p:{V3{10.2f,1.55f,Upper},{8.8f,1.55f,Upper}}) {
            Geo at=q.local(p);
            for (float s:{-1.f,1.f}) at.box({0,s*.95f,.21f},{.46f,.07f,.42f},Iron);
            for (int k=0;k<(detail ? 1 : 4);++k) at.box({detail ? 0 : -.18f+.12f*float(k),0,.44f},{detail ? .46f : .09f,2.2f,.04f},Slats);
            for (int k=0;k<(detail ? 1 : 3);++k) at.box({-.25f-.02f*float(k),0,(detail ? .72f : .60f)+.12f*float(k)},{.035f,2.2f,detail ? .32f : .09f},Slats);
        }
        bitts(q,{15.6f,3.36f,Lanes},.05f,.42f,detail);
        bitts(q,{12.6f,3.86f,Lanes},-.1f,.36f,1);
        raft(q,{2.40f,2.72f,Roof},0,detail);
        vent(q,{3.25f,1.30f,Roof},.80f,Cream,detail);
        lifeRing(q,{1.75f,4.40f,Upper+.56f},{0,1,0},detail);
        floodlight(q,{11.82f,1.5f,Under+.02f},unit(V3{1,0,-.7f}),detail);
    }
    // The gate post that lifts the ramp.
    q.box({17.02f,2.95f,.5f*(Lanes+4.05f)},{.42f,.34f,4.05f-Lanes},Cream);
    if (detail<2) {
        q.tube({17.02f,2.69f,3.86f},{17.02f,2.95f,3.86f},.24f,Iron,detail ? 6 : 14);
        q.tube({17.17f,2.73f,4.04f},{18.72f,2.73f,3.02f},.024f,Alu,detail ? 3 : 5,false);
        q.box({17.02f,2.95f,4.11f},{.46f,.38f,.12f},Yellow);
        lamp(q,{17.02f,2.95f,4.17f},lit(0xffa21f,3),detail,.07f);
    }
}

// What crosses the middle line at one end.
void ramp(Geo f,int detail) {
    if (detail<2) f.box({End-.16f,0,1.70f},{.40f,6.5f,.42f},Iron);
    // The ramp, tipped up. X looks at the sea, Z runs up to its lip.
    const V3 along=unit(V3{1.05f,0,1.42f}),out{along.z,0,-along.x};
    Geo at=f.local(Frame{{17.88f,0,1.72f},out,{0,1,0},along});
    constexpr float l=1.76f,w=5.7f;
    at.box({0,0,.5f*l},{.12f,w,l},Iron);
    if (detail<2) {
        for (float s:{-1.f,1.f}) at.box({0,s*(.5f*w+.05f),.5f*l},{.24f,.10f,l},Yellow);
        for (int k=0;k<(detail ? 4 : 9);++k) at.box({.10f,lerp(-.43f,.43f,float(k)/(detail ? 3.f : 8.f))*w,.44f*l},{.09f,.07f,.86f*l},Boot);
        // Black and yellow along the lip.
        at.box({.03f,0,l-.09f},{.19f,w,.22f},Boot);
        for (int k=0;k<(detail ? 6 : 12);++k) {
            const float n=detail ? 6.f : 12.f,y=lerp(-.5f*w,.5f*w,(float(k)+.25f)/n),d=.5f*w/n,x=detail ? .17f : .137f;
            at.quad({x,y,l-.19f},{x,y+d,l-.19f},{x,y+1.5f*d,l+.01f},{x,y+.5f*d,l+.01f},Yellow);
        }
        for (float s:{-1.f,1.f}) at.tube({-.02f,s*2.2f,-.02f},{-.02f,s*2.75f,-.02f},.10f,Bronze,detail ? 5 : 10);
        if (!detail) for (int k=0;k<7;++k) at.box({-.07f,0,.16f+.22f*float(k)},{.03f,w-.3f,.04f},Alu);
    }
}

// A round wheelhouse that leans over the lanes. Its back stands against the saloon.
void pilot(Geo h,bool dark,int detail) {
    const std::array<V3,6> foot{V3{7.10f,0,Upper},{6.95f,.92f,Upper},{6.35f,1.66f,Upper},{5.35f,1.95f,Upper},{3.7f,1.95f,Upper},{3.7f,0,Upper}};
    std::array<V3,6> eave=foot;
    for (std::size_t i=0;i<eave.size();++i) eave[i]={foot[i].x+(i<3 ? .34f-.07f*float(i) : 0.f),foot[i].y,Cap};
    const V2 view{.36f,.90f};
    const std::array<Side,4> far{Side{{{0,1}},view},{{{0,1}},view},{{{0,1}},view},{{{0,.45f}},view}}; // One dark band from afar.
    const std::array<Side,4> glassed{Side{{{.04f,.96f}},view},{{{.04f,.96f}},view},{{{.05f,.95f}},view},{{{.06f,.42f}},view}};
    house(h,std::span(foot).first(5),std::span(eave).first(5),detail>1 ? far : glassed,Cream,Panel,detail,.07f,detail ? (dark ? Pane : Dim) : glass(0x141d23,.45f));
    h.quad({3.7f,0,Eave},{3.7f,0,Cap},{3.7f,1.95f,Cap},{3.7f,1.95f,Eave},Cream); // Over the roof of the saloon.
    const std::array<V3,6> lid{V3{7.85f,0,Cap},{7.66f,1.10f,Cap},{6.85f,1.98f,Cap},{5.45f,2.28f,Cap},{3.45f,2.28f,Cap},{3.45f,0,Cap}};
    slab(h,lid,.13f,Cream,Cream,detail ? Cream : Ceiling);
    if (detail>1) return;
    door(h,{4.45f,1.955f,Upper+.05f},{0,1,0},{.74f,1.95f},Mat{0x2f6f73,.5f},detail);
    h.box({4.45f,2.35f,Upper+.06f},{.95f,.80f,.12f},Grip); // Its step.
    if (detail) return;
    // A wiper on every pane that looks ahead.
    for (auto [i,s0,s1]:{std::tuple{std::size_t(0),.60f,.84f},std::tuple{std::size_t(1),.40f,.16f}}) {
        const V3 n=unit(cross(foot[i+1]-foot[i],eave[i]-foot[i]));
        const auto on=[&](float s,float t,float up) {return lerp(lerp(foot[i],foot[i+1],s),lerp(eave[i],eave[i+1],s),t)+n*up;};
        h.box(on(s0,.935f,.04f),{.09f,.10f,.08f},Boot);
        h.beam(on(s0,.92f,.07f),on(s1,.70f,.06f),.022f,.018f,Boot);
        h.beam(on(s1-.04f,.86f,.042f),on(s1+.04f,.46f,.042f),.030f,.018f,Boot);
    }
    const std::array<V3,6> ground{V3{7.04f,0,Floor2-.02f},{6.90f,.88f,Floor2-.02f},{6.31f,1.60f,Floor2-.02f},{5.33f,1.89f,Floor2-.02f},{3.72f,1.89f,Floor2-.02f},{3.72f,0,Floor2-.02f}};
    slab(h,ground,.02f,Floor,Floor,Floor);
    h.box({4.6f,1.0f,Cap-.02f},{1.2f,.07f,.03f},lit(0xff5a34,.8f)); // Red, to keep the eyes used to the dark.
}

void saloon(Geo h,int detail) {
    // Warm, wood and green felt, and open to look through.
    const std::array<V3,4> foot{V3{3.7f,0,Upper},{3.7f,3.0f,Upper},{-3.7f,3.0f,Upper},{-3.7f,0,Upper}};
    std::array<V3,4> eave=foot;
    for (V3& p:eave) p.z=Eave;
    const std::array<Side,3> sides{Side{},{{{.03f,.145f},{.17f,.285f},{.31f,.425f},{.575f,.69f},{.715f,.83f},{.855f,.97f}},{.32f,.80f}},Side{}};
    house(h,foot,eave,sides,Cream,Room,detail,.07f,detail ? Glow : glass(0x2a241c,.12f));
    const std::array<V3,4> lid{V3{3.70f,0,Eave},{3.70f,3.42f,Eave},{-3.70f,3.42f,Eave},{-3.70f,0,Eave}};
    slab(h,lid,Roof-Eave,Cream,Cream,detail ? Cream : Mat{0xf0e2c2,.8f,0,.60f});
    if (detail>1) return;
    door(h,{0,3.005f,Upper+.04f},{0,1,0},{.86f,1.98f},Mat{0x2f6f73,.5f},detail);
    h.box({0,3.05f,Upper+2.22f},{.62f,.08f,.10f},Tube);
    if (detail) return;
    h.box({0,1.46f,Upper+.02f},{7.24f,2.92f,.04f},Slats);
    for (float x:{-2.7f,-1.35f,1.35f,2.7f}) {
        h.box({x,.0f,Eave-.03f},{.9f,.24f,.05f},Tube);
        // Two benches back to back beside every window.
        for (float s:{-1.f,1.f}) {
            block(h,{x+s*.24f,2.05f,Upper+.38f},{.44f,1.55f,.12f},.04f,Felt);
            h.box({x+s*.24f,2.05f,Upper+.18f},{.34f,1.35f,.28f},Slats);
            h.beam({x+s*.05f,2.05f,Upper+.42f},{x+s*.02f,2.05f,Upper+1.02f},.05f,1.55f,Felt);
        }
    }
    // The bar.
    block(h,{0,.40f,Upper+.56f},{1.5f,.80f,1.05f},.03f,Slats);
    h.box({0,.42f,Upper+1.11f},{1.65f,.90f,.05f},Cream);
}

void stack(Watercraft& out,Geo h,Geo g,Mat paint,int detail) {
    // The funnel in the colours of the line, with a white band and a black top.
    const int n=detail==0 ? 12 : detail==1 ? 6 : 3;
    const auto ring=[&](float z,float grow) {
        std::vector<V3> p;
        for (int i=0;i<=n;++i) {const float a=Pi*float(i)/float(n); p.push_back({(1.25f+grow)*std::cos(a),(.78f+grow)*std::pow(std::sin(a),.85f),z});}
        p.front().y=p.back().y=0;
        return p;
    };
    const float z[]{Roof-.02f,8.95f,9.45f,9.95f,10.45f};
    const bool white=(paint.color&255)>190; // Then the band has the green of the doors.
    const Mat bands[]{paint,white ? Mat{0x2f6f73,.5f} : Cream,paint,Boot};
    for (int k=0;k<4;++k) prism(h,ring(z[k],k==3 ? .05f : 0),ring(z[k+1],k==3 ? .05f : 0),bands[k],k==3 ? Hollow : bands[k],Boot);
    if (detail<2) for (float x:{-.5f,0.f,.5f}) g.tube({x,0,10.40f},{x-.04f,0,10.86f},.15f,Iron,detail ? 5 : 12);
    // A mast at either end of the roof, the taller one ahead.
    const float top=12.62f;
    g.cone({2.75f,0,Roof},{2.45f,0,top},.17f,.055f,Cream,detail==0 ? 12 : detail==1 ? 6 : 3);
    g.cone({-2.75f,0,Roof},{-2.55f,0,11.2f},.13f,.05f,Cream,detail==0 ? 10 : detail==1 ? 5 : 3);
    if (detail>1) return;
    block(g,{2.98f,0,9.55f},{.85f,.62f,.07f},.02f,Cream);
    radar(out,{3.08f,0,9.58f},1.9f,White,detail);
    g.beam({2.75f,0,9.05f},{3.25f,0,9.52f},.06f,.08f,Cream);
    g.tube({2.53f,-1.25f,11.35f},{2.53f,1.25f,11.35f},.035f,Cream,detail ? 4 : 8);
    for (float y:{.55f,1.2f}) {
        h.tube({2.53f,y,11.35f},{2.60f,1.6f*y+.55f,Roof},.010f,Alu,3,false);
        whip(h,{2.53f,y,11.38f},y<1 ? .8f : 1.1f,detail);
    }
    lamp(g,{2.45f,0,top},Masthead,detail,.075f);
    lamp(g,{2.70f,0,10.5f},Masthead,detail,.06f);
    lamp(g,{-2.55f,0,11.18f},Masthead,detail,.06f);
    dome(h,{4.55f,1.35f,Cap+.13f},.26f,White,detail);
    horns(g,{5.75f,0,Cap+.13f},detail);
    for (float s:{1.f,-1.f}) {
        Geo at=g.local(V3{},s>0 ? 0 : Pi);
        searchlight(at,{6.9f,.95f,Cap+.13f},detail);
        searchlight(at,{6.9f,-.95f,Cap+.13f},detail);
    }
    flag(g,{-3.35f,0,Roof},2.6f,{1.3f,.8f},paint,detail);
}

void cars(Geo g,int detail) {
    struct Car {V3 p; RGB color; int style;};
    constexpr Car aboard[]{{{12.4f,-1.52f,Lanes},0xd8b13a,0},{{6.9f,1.52f,Lanes},0x2f6d8c,3},{{5.4f,-1.52f,Lanes},0xe7e1d6,1},{{-.4f,1.52f,Lanes},0xb7bcc0,2},
                           {{-6.6f,-1.52f,Lanes},0x9c2f2a,3},{{-7.4f,1.52f,Lanes},0x30363b,0},{{-13.2f,1.52f,Lanes},0x7fa38a,3}};
    for (const Car& car:aboard) {
        const bool open=std::abs(car.p.x)>9;
        if (detail>1 && !open) continue; // The house hides them.
        if (detail>1 || (detail && !open)) {
            g.box(car.p+Up*.60f,{4.2f,1.7f,.72f},Mat{car.color,.4f});
            g.box(car.p+V3{-.15f,0,1.18f},{2.1f,1.45f,.46f},Pane);
        }
        else trafficShell(g.local(car.p),{.color=car.color,.style=car.style},detail || !open ? 3 : 2);
    }
    if (detail>1) return;
    const float up=detail ? .03f : .010f;
    for (float y:{-2.72f,0.f,2.72f}) for (int k=0;k<(y==0 ? 11 : 1);++k)
        g.box({y==0 ? -15.f+3.f*float(k) : 0,y,Lanes+up},{y==0 ? 1.6f : 33.f,.10f,.012f},Lane);
}

void pods(Watercraft& out,int detail) {
    const Hull& row=hullOf(Vessel::Cormorant);
    for (float e:{-1.f,1.f}) for (float s:{-1.f,1.f}) {
        const V3 screw{-e*row.screw.x,s*row.screw.y,row.screw.z},hinge{e*16.35f,s*row.screw.y,-.25f};
        out.parts.push_back({e<0 ? Watercraft::Moves::Rudder : Watercraft::Moves::Foil,hinge,{},s}); // Only the stern pair steers.
        Geo at{out.parts.back().mesh};
        at.beam({0,0,.2f},detail>1 ? screw-hinge : V3{0,0,screw.z-hinge.z},.62f,.16f,Boot); // From afar one leg reaches the screw.
        if (detail<2) at.ellipsoid({e*.12f,0,screw.z-hinge.z},{.74f,.19f,.19f},Boot,detail ? 8 : 14,detail ? 3 : 8);
        if (!detail) for (float y:{-.09f,.09f}) at.box({0,y,-.45f},{.30f,.05f,.12f},Mat{0xb9bdb8,.8f}); // Zincs.
        propeller(out,screw,.58f,detail>1 ? 2 : 4,s*e,Bronze,detail,Watercraft::Moves::Screw,.66f);
        if (e>0) continue;
        out.parts.back().hinge=hinge;
        out.parts.back().steers=true;
    }
}

} // namespace

void cormorant(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh half;
    Geo h{half};
    const Lines hull=lines();
    if (detail>1) shell(h,hull,{{.12f,Red},{.46f,Boot},{9,paint}},6,1);
    else shell(h,hull,{{.12f,Red},{.36f,Boot},{.46f,Cream},{9,paint}},detail ? 14 : 32,detail ? 3 : 4);
    decking(h,hull,0,1,.16f,Cream,Cream,Grip,detail==0 ? 28 : detail==1 ? 12 : 4,[](float) {return Lanes;});
    if (detail<2) {
        // Rubber all along, and tyres where she leans on the piers.
        fender(h,hull,.02f,.98f,.42f,.13f,Rubber,detail ? 12 : 30,detail ? 3 : 5);
        for (float x:{-9.f,-6.f,-3.f,0.f,3.f,6.f,9.f}) tyreFender(h,hull.side(x,1.15f)+V3{0,.02f,0},{0,1,0},.42f,detail);
        const bool pale=(paint.color>>8&255)>120;
        const Mat ink=pale ? Mat{0x1b2730,.6f} : Mat{0xf4eedd,.6f,0,.35f};
        nameHull(g,hull,13.1f,1.18f,"CORMORANT",.60f,ink,detail ? .045f : .018f);
        if (!detail) for (float x:{-16.6f,16.6f}) nameHull(g,hull,x,.64f,"17",.20f,ink,.022f); // How deep she lies.
        for (float s:{-1.f,1.f}) words(g,{0,s*(4.22f+(detail ? .05f : .015f)),3.50f},{0,s,0},"PORT SABLE",.50f,Mat{paint.color,.5f});
    }
    // One end, twice.
    Mesh piece,fore;
    Geo q{piece},f{fore};
    quarter(q,detail);
    mirrorBody(f,piece);
    ramp(f,detail);
    Mesh cabin;
    pilot(Geo{cabin},true,detail);
    mirrorBody(f,cabin);
    out.body.append(fore);
    out.body.append(fore,pose({},Pi));
    saloon(h,detail);
    stack(out,h,g,paint,detail);
    mirrorBody(g,half);
    cars(g,detail);
    pods(out,detail);
    if (detail>1) return;
    sideLights(g,{5.05f,2.31f,Cap+.05f},detail);
    if (detail) return;
    // The forward wheelhouse has the helm tonight.
    const float x=hullOf(Vessel::Cormorant).eye.x-.10f;
    console(g,{x+.49f,0,Floor2},2.2f,5,Dash,0);
    helmWheel(out,{x+.52f,0,Floor2+1.10f},.22f,Leather,0);
    helmsman(out,{x,0,Floor2},0);
    chair(g,{x-.95f,.95f,Floor2},Leather,0);
    console(g.local({-x-.39f,0,Floor2},Pi),{},2.2f,2,Dash,0);
    struct Soul {V3 p; float yaw; unsigned seed;};
    for (const Soul& w:{Soul{{10.9f,-.9f,Upper},.2f,5},{{11.1f,.4f,Upper},-.3f,12},{{1.4f,4.0f,Upper},1.4f,21},{{-5.2f,-4.0f,Upper},-1.7f,8},{{-9.6f,.6f,Upper},2.9f,33},
                        {{-1.4f,.9f,Upper+.04f},.1f,17},{{.9f,-1.5f,Upper+.04f},2.0f,26},{{15.4f,.6f,Lanes},.1f,40}})
        traveller(g.local(w.p,w.yaw),w.seed,false);
}

} // namespace night

#include "NSShipFittings.h"

namespace night {
using namespace ship;
namespace {

constexpr Mat Skirt{0x17181a,.82f,0,0,Surface::Rubber}, Bag{0x1f2124,.70f,0,0,Surface::Rubber}, Raft=steel(0x8f979b,.5f), Grey{0x5d666b,.5f,.1f};
constexpr float Plate=1.14f, Floor1=1.37f;

// The edge of the raft from the middle of the stern to the middle of the bow, pushed outward by GROW.
constexpr float Stern=-5.75f, Bow=5.55f, Half=2.55f, Aft=.60f, Fore=1.70f;
constexpr float Way[]{Half-Aft,.5f*Pi*Aft,Bow-Fore-Stern-Aft,.5f*Pi*Fore,Half-Fore};
constexpr float Around=Way[0]+Way[1]+Way[2]+Way[3]+Way[4];
V3 edge(float s,float grow,float z) {
    V2 p,n;
    if (s<Way[0]) {p={Stern,s}; n={-1,0};}
    else if ((s-=Way[0])<Way[1]) {n=dir(Pi-s/Aft); p=V2{Stern+Aft,Half-Aft}+n*Aft;}
    else if ((s-=Way[1])<Way[2]) {n={0,1}; p={Stern+Aft+s,Half};}
    else if ((s-=Way[2])<Way[3]) {n=dir(.5f*Pi-s/Fore); p=V2{Bow-Fore,Half-Fore}+n*Fore;}
    else {n={1,0}; p={Bow,std::max(0.f,Half-Fore-(s-Way[3]))};}
    return {p+n*grow,z};
}

} // namespace

void griffon(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh half;
    Geo h{half};
    // A loop of rubber all around, and hanging from it the fingers, each one a scoop of its own.
    const int bag=detail==0 ? 56 : detail==1 ? 26 : 12;
    loft(h,Bag,bag,detail==0 ? 7 : detail==1 ? 4 : 2,[&](float u,float v) {
        const float a=lerp(-.40f*Pi,.62f*Pi,v);
        return edge(u*Around,.11f+.31f*std::cos(a),.69f+.30f*std::sin(a));
    });
    const int fingers=detail==0 ? 66 : detail==1 ? 26 : 0;
    for (int i=0;i<fingers;++i) loft(h,i%2 ? Skirt : Mat{0x1c1d20,.80f,0,0,Surface::Rubber},detail ? 2 : 4,detail ? 1 : 3,[&](float u,float v) {
        const float puff=std::sin(Pi*u);
        return edge((float(i)+u)*Around/float(fingers),lerp(.06f,.215f,std::pow(v,.7f))+(.03f+.05f*(1-v))*puff,lerp(.02f+.05f*(1-puff),.43f,v));
    });
    if (detail>1) loft(h,Skirt,bag,1,[&](float u,float v) {return edge(u*Around,lerp(.08f,.24f,v),lerp(.02f,.43f,v));});
    std::vector<V3> raft;
    for (int i=0;i<=bag;++i) raft.push_back(edge(Around*(1-float(i)/float(bag)),.0f,.90f));
    slab(h,raft,Plate-.90f,Raft,Grip,Bag);
    for (V3& p:raft) p.z=.40f;
    if (detail<2) {
        slab(h,raft,.02f,Bag,Bag,Hollow);
        loft(h,Bag,bag,1,[&](float u,float v) {return edge(u*Around,lerp(0.f,.206f,v),lerp(.41f,.405f,v));}); // Closes the loop below.
    }
    if (!detail) {
        // Seams of the loop, the patches over old wounds, and the bolts that hold it to the raft.
        for (int i=1;i<22;++i) loft(h,Mat{0x2b2e31,.8f,0,0,Surface::Rubber},1,5,[&](float u,float v) {
            const float a=lerp(-.22f*Pi,.52f*Pi,v);
            return edge(float(i)*Around/22+(u-.5f)*.045f,.11f+.318f*std::cos(a),.69f+.308f*std::sin(a));
        });
        for (int i=0;i<44;++i) {
            const V3 at=edge((float(i)+.5f)*Around/44,-.05f,Plate);
            h.box(at+Up*.008f,{.035f,.035f,.016f},Bright);
        }
    }

    // The cabin, narrow at the nose, and behind it the engine under its casing.
    const std::array<V3,6> foot{V3{4.90f,0,Plate},{4.77f,.72f,Plate},{4.17f,1.30f,Plate},{-2.0f,1.34f,Plate},{-2.1f,1.24f,Plate},{-2.1f,0,Plate}};
    const std::array<V3,6> eave{V3{3.67f,0,3.30f},{3.60f,.64f,3.30f},{3.17f,1.10f,3.30f},{-1.85f,1.16f,3.28f},{-1.95f,1.08f,3.28f},{-1.95f,0,3.28f}};
    const std::array<Side,5> sides{Side{{{.05f,.94f}},{.44f,.92f}},{{{.10f,.90f}},{.44f,.92f}},{{{.04f,.20f},{.27f,.42f},{.46f,.61f},{.65f,.80f}},{.47f,.88f}},{{},{}},{{},{}}};
    house(h,foot,eave,sides,paint,Panel,detail);
    const std::array<V3,5> roof{V3{3.89f,0,3.28f},{3.79f,.74f,3.28f},{3.27f,1.22f,3.28f},{-2.05f,1.26f,3.26f},{-2.05f,0,3.26f}};
    slab(h,roof,.08f,White,White,detail ? White : Ceiling);
    if (!detail) {
        const std::array<V3,5> room{V3{4.65f,0,Plate+.01f},{4.55f,.66f,Plate+.01f},{4.0f,1.22f,Plate+.01f},{-1.95f,1.24f,Plate+.01f},{-1.95f,0,Plate+.01f}};
        slab(h,room,Floor1-Plate-.01f,Floor,Floor,Floor);
    }
    const std::array<V3,5> bay{V3{-2.05f,0,Plate},{-2.05f,1.02f,Plate},{-4.35f,1.02f,Plate},{-4.75f,.55f,Plate},{-4.75f,0,Plate}};
    const std::array<V3,5> hood{V3{-1.97f,0,2.62f},{-1.97f,.82f,2.52f},{-4.2f,.78f,2.36f},{-4.55f,.45f,2.30f},{-4.55f,0,2.38f}};
    prism(h,bay,hood,paint,Grey,Grey);
    // Side bodies: boxes for cargo that also carry the seats on some of her sisters.
    const std::array<V2,2> run{V2{-5.0f,3.4f},V2{1.62f,2.50f}};
    const V3 mid{.5f*(run[0].x+run[0].y),.5f*(run[1].x+run[1].y),Plate+.31f};
    block(h,mid,{run[0].y-run[0].x,run[1].y-run[1].x,.62f},.10f,Grey);
    if (detail<2) {
        for (int i=0;i<(detail ? 3 : 5);++i) {
            const float x=run[0].x+.9f+(detail ? 3.2f : 1.62f)*float(i);
            block(h,{x,mid.y,Plate+.635f},{1.35f,.62f,.06f},.02f,Raft);
            if (detail) continue;
            for (float d:{-.4f,.4f}) h.box({x+d,mid.y+.33f,Plate+.655f},{.10f,.06f,.05f},Bright);
            h.box({x,2.512f,Plate+.32f},{1.30f,.02f,.34f},Mat{0x525a5f,.55f,.1f});
        }
        // Rails, cleats and the step up into the cabin.
        const std::array<V3,4> way{V3{5.38f,.05f,Plate},{5.30f,.95f,Plate},{4.75f,1.85f,Plate},{3.75f,2.36f,Plate}};
        rail(h,way,.85f,1,.95f,White,detail);
        pipe(h,{{2.4f,1.22f,3.42f},{-1.7f,1.20f,3.42f}},.018f,Bright,detail ? 3 : 6,1);
        if (!detail) for (float x:{2.3f,1.f,-.4f,-1.6f}) h.tube({x,1.14f,3.32f},{x,1.21f,3.42f},.014f,Bright,4,false);
        if (!detail) {
            // The door that slides back over the side box, its rail and its handle.
            const V3 away=unit(V3{0,1,.085f});
            const auto on=[&](float x,float z,float lift) {return V3{x,lerp(lerp(1.34f,1.30f,(x+2)/6.17f),lerp(1.16f,1.10f,(x+1.85f)/5.02f),(z-Plate)/2.15f),z}+away*lift;};
            const auto strip=[&](float x0,float x1,float z0,float z1,float lift,Mat m) {h.quad(on(x1,z0,lift),on(x0,z0,lift),on(x0,z1,lift),on(x1,z1,lift),m);};
            for (float x:{-1.86f,-.92f}) strip(x,x+.016f,1.80f,3.20f,.012f,Hollow);
            strip(-1.86f,-.904f,1.80f,1.816f,.012f,Hollow);
            h.beam(on(-1.9f,2.06f,.03f),on(.2f,2.06f,.03f),.03f,.03f,Bright);
            h.beam(on(-1.02f,1.92f,.045f),on(-1.02f,2.20f,.045f),.022f,.03f,Bright);
            // Wipers on the panes ahead, handholds up the shoulder and a step cut into the box.
            const V3 ahead=unit(V3{.87f,0,.50f});
            h.beam(V3{4.33f,.36f,2.05f}+ahead*.03f,V3{3.98f,.50f,2.72f}+ahead*.03f,.018f,.016f,Black);
            h.beam(V3{4.19f,.30f,2.28f}+ahead*.045f,V3{3.72f,.36f,3.12f}+ahead*.06f,.026f,.014f,Black);
            for (float z:{1.62f,1.98f,2.34f,2.70f}) pipe(h,{on(2.52f,z,0),on(2.52f,z,.07f),on(2.72f,z,.07f),on(2.72f,z,0)},.011f,Bright,5,1);
            // Louvres along the bow, out of which the lift air pushes her nose around.
            louvre(h,{4.55f,1.52f,Plate+.20f},unit(V3{.75f,.66f,0}),{.62f,.30f},5,Grey);
            // Life rings against the casing, a bottle against fire, a line in a coil.
            h.torus({-4.40f,.86f,1.72f},unit(V3{-.45f,.89f,.10f}),.24f,.055f,Mat{0xe8562a,.6f},16,6);
            coil(h,{4.86f,1.24f,Plate+.02f},.16f,0);
            // Hinges and latches of the casing, and the seams between its panels.
            for (float x:{-2.75f,-3.55f,-4.05f}) {
                h.box({x,.42f,2.47f+.075f*(x+3.f)},{.16f,.05f,.05f},Bright);
            }
        }
        cleat(h,{5.2f,.55f,Plate},.4f,detail);
        cleat(h,{-5.45f,2.0f,Plate},0,detail);
        louvre(h,{-3.1f,.925f,1.88f},{0,1,.13f},{1.5f,.72f},detail ? 3 : 8,Grey);
        // Lift air is drawn in through round grilles on top of the casing.
        h.tube({-2.62f,.42f,2.50f},{-2.62f,.42f,2.68f},.34f,Raft,detail ? 8 : 20);
        h.tube({-2.62f,.42f,2.68f},{-2.62f,.42f,2.69f},.30f,Hollow,detail ? 8 : 20);
        if (!detail) for (int k=-3;k<=3;++k) h.box({-2.62f,.42f+.085f*float(k),2.70f},{2*std::sqrt(.09f-.0072f*float(k*k)),.014f,.02f},Bright);
        pipe(h,{{-3.7f,.62f,2.38f},{-3.72f,.66f,2.75f},{-4.0f,.70f,2.95f}},.075f,Plastic,detail ? 4 : 10,detail ? 1 : 3);
    }
    mirrorBody(g,half);
    if (!detail) {
        // On the roof a hatch, a path that does not slip and the cooler.
        hatch(g,{2.35f,0,3.355f},{.62f,.62f},White,0);
        for (float s:{-1.f,1.f}) for (int k=0;k<5;++k) g.box({-1.55f+.95f*float(k),s*1.02f,3.354f+.0032f*float(k)},{.80f,.20f,.022f},Grip);
        block(g,{1.02f,-.62f,3.44f},{.62f,.52f,.20f},.04f,White);
        for (int k=-3;k<=3;++k) g.box({1.02f+.07f*float(k),-.62f,3.545f},{.022f,.40f,.014f},Hollow);
    }
    for (float s:{1.f,-1.f}) if (detail<2) {
        const V3 n=unit(V3{0,s,.085f}),read{s,0,0};
        g.text(V3{.35f,s*1.278f,1.89f}+n*.02f,read,cross(read,n),"RESCUE",.29f,lettering(paint.color),1.05f);
    }

    // The duct with its rolled lip, the hub on its struts and the vanes that steer in its wash.
    const V3 hub{-5.40f,0,2.35f};
    const int n=detail==0 ? 32 : detail==1 ? 14 : 8;
    g.cone(hub+V3{-.42f,0,0},hub+V3{.34f,0,0},1.07f,1.16f,paint,n,false);
    bore(g,hub+V3{-.42f,0,0},hub+V3{.34f,0,0},1.02f,1.05f,Black,n);
    g.torus(hub+V3{.34f,0,0},{1,0,0},1.105f,.07f,Raft,n,detail ? 4 : 8);
    g.torus(hub+V3{-.42f,0,0},{1,0,0},1.045f,.03f,Raft,n,detail ? 3 : 4);
    if (!detail) {
        // Ribs that keep the duct round, a guard of wire ahead of the blades and the seam of its two halves.
        for (float x:{-.24f,-.04f,.16f}) g.torus(hub+V3{x,0,0},{1,0,0},lerp(1.085f,1.145f,(x+.42f)/.76f),.020f,Grey,n,4);
        for (float r:{.38f,.62f,.86f}) g.torus(hub+V3{.40f,0,0},{1,0,0},r,.008f,Bright,24,3);
        for (int k=0;k<16;++k) {
            const V2 d=dir(Tau*(float(k)+.5f)/16);
            g.tube(hub+V3{.42f,.17f*d.x,.17f*d.y},hub+V3{.38f,1.08f*d.x,1.08f*d.y},.007f,Bright,3,false);
        }
        g.box(hub+V3{-.04f,0,1.15f},{.70f,.05f,.05f},Raft);
    }
    for (float s:{-1.f,1.f}) g.beam({hub.x,s*.75f,Plate},{hub.x,s*.80f,1.62f},.45f,.12f,Grey);
    propeller(out,hub,.99f,detail>1 ? 4 : 5,0,Black,detail,Watercraft::Moves::Fan,.34f);
    if (detail<2) {
        g.tube(hub+V3{.10f,0,0},hub+V3{.62f,0,0},.17f,Grey,detail ? 6 : 14);
        for (int k=0;k<4;++k) {
            const V2 d=dir(Tau*(.125f+.25f*float(k)));
            g.beam(hub+V3{.24f,.15f*d.x,.15f*d.y},hub+V3{.24f,1.06f*d.x,1.06f*d.y},.05f,.12f,Raft);
        }
        g.beam({-4.6f,0,2.15f},hub+V3{.5f,0,-.02f},.22f,.22f,Grey);
        g.beam({-6.03f,-1.0f,3.33f},{-6.03f,1.0f,3.33f},.10f,.06f,Raft);
        g.beam({-6.03f,-1.0f,1.37f},{-6.03f,1.0f,1.37f},.10f,.06f,Raft);
        for (float s:{-1.f,1.f}) {
            g.beam({-6.03f,s*1.0f,1.37f},{-6.03f,s*1.0f,3.33f},.10f,.06f,Raft);
            for (float z:{1.42f,3.28f}) g.beam({-5.80f,s*.55f,z+.05f},{-6.03f,s*.55f,z},.05f,.05f,Raft);
            g.beam({-5.80f,s*1.0f,Plate},{-6.03f,s*1.0f,1.4f},.09f,.06f,Raft);
        }
    }
    for (float y:{-.62f,0.f,.62f}) rudder(out,{-6.03f,y,3.30f},.52f,1.90f,paint,y<0 ? -1.f : y>0 ? 1.f : 0.f);
    if (detail>1) return;

    // On the roof: radar, lamps, blue light, horn and aerials.
    g.tube({.55f,0,3.34f},{.40f,0,4.02f},.05f,White,detail ? 4 : 8);
    for (float s:{-1.f,1.f}) g.tube({-.05f,s*.42f,3.34f},{.36f,0,3.92f},.03f,White,detail ? 3 : 6);
    radar(out,{.40f,0,3.78f},1.0f,White,detail);
    lamp(g,{.40f,0,4.18f},Masthead,detail,.05f);
    g.tube({.40f,0,4.0f},{.40f,0,4.2f},.02f,White,4);
    for (float s:{-1.f,1.f}) {
        searchlight(g,{3.1f,s*.70f,3.36f},detail);
        whip(g,{-1.6f,s*.95f,3.34f},1.55f,detail);
        g.cone({-.8f,s*.5f,3.35f},{-.8f,s*.5f,3.52f},.085f,.06f,lit(0x2f6bff,5),detail ? 5 : 12);
        floodlight(g,{-2.06f,s*.9f,3.18f},{-1,0,-.4f},detail);
    }
    sideLights(g,{3.1f,1.24f,3.22f},detail);
    lamp(g,{-6.03f,0,3.36f},Masthead,detail,.035f);
    horns(g,{1.6f,0,3.36f},detail);

    ship::raft(g,{-.55f,0,3.34f},.5f*Pi,detail);
    anchor(g,{5.60f,0,1.02f},{1,0,0},.42f,detail);
    if (detail) return;
    // Two seats at the front, benches along the sides, and the yoke.
    helmsman(out,{2.54f,-.45f,1.80f},0,true);
    helmWheel(out,{3.06f,-.45f,2.14f},.17f,Black,0);
    // Clear the lower rim and keep the forward corners inside the raked glass.
    console(g,{3.14f,0,Floor1-.16f},1.68f,4,Dash,0,0);
    for (float s:{-1.f,1.f}) {
        chair(g,{2.52f,s*.45f,Floor1-.26f},Cloth,0);
        block(g,{-.2f,s*.98f,Floor1+.22f},{3.2f,.42f,.44f},.05f,Cloth);
        block(g,{-.2f,s*1.14f,Floor1+.66f},{3.2f,.10f,.5f},.04f,Cloth);
        g.box({.4f,s*.5f,3.25f},{2.6f,.07f,.02f},lit(0xffe3bd,.9f));
    }
    traveller(g.local({4.50f,1.68f,Plate},-.6f),17,false);
}

} // namespace night

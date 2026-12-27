#include "NSShipFittings.h"

namespace night {
using namespace ship;
namespace {

constexpr Mat Hide=steel(0xa9b0b4,.50f), Cabin{0xc3c8ca,.46f,.25f}, Slash{0xd5381f,.42f}, Blue{0x173a7a,.42f}, Snow{0xf0f1ee,.42f};
constexpr float Well=.50f, House=1.66f; // The floors of the survivor well and of the wheelhouse.

Lines lines() {
    return {{{{-6.6f,0,-.70f},{-3.6f,0,-.78f},{-.6f,0,-.80f},{2.4f,0,-.72f},{4.9f,0,-.30f},{6.35f,0,.74f}}},
            {{{-6.6f,1.78f,-.20f},{-3.6f,1.84f,-.20f},{-.6f,1.80f,-.14f},{2.4f,1.52f,.04f},{4.9f,.82f,.36f},{6.35f,.05f,.76f}}},
            {{{-6.6f,1.96f,1.12f},{-3.6f,2.04f,1.14f},{-.6f,2.04f,1.22f},{2.4f,1.90f,1.38f},{5.0f,1.20f,1.58f},{6.85f,.10f,1.76f}}},
            .03f,.13f};
}

} // namespace

void response(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh half;
    Geo h{half};
    const Lines hull=lines();
    const int nu=detail==0 ? 34 : detail==1 ? 13 : 6;
    shell(h,hull,{{.04f,Mat{0x20262b,.7f}},{9,Hide}},nu,detail==0 ? 5 : detail==1 ? 2 : 1);
    // The foredeck lies flush, the well behind the wheelhouse is cut down for picking people up.
    const float fore=.60f,aft=.40f;
    const auto deck=[&](float u) {return hull.rail(u).z-.10f;};
    decking(h,hull,fore,1,.20f,Hide,Hide,Grip,detail ? 4 : 14,deck);
    decking(h,hull,aft,fore,.20f,Hide,Hide,Grip,detail ? 2 : 5,deck);
    decking(h,hull,.16f,aft,.20f,Hide,Hide,Grip,detail ? 2 : 6,[](float) {return Well;});
    decking(h,hull,.012f,.16f,.20f,Hide,Hide,Grip,detail ? 1 : 4,deck);
    stern(h,hull,.012f,deck(.012f),.20f,Hide,Hide);
    for (float u:{aft,.16f}) { // The steps down into the well.
        const V3 p=hull.rail(u);
        const float y=p.y-.20f,low=Well,high=deck(u);
        if (u==aft) h.quad({p.x,y,low},{p.x,0,low},{p.x,0,high},{p.x,y,high},Hide);
        else h.quad({p.x,0,low},{p.x,y,low},{p.x,y,high},{p.x,0,high},Hide);
    }
    // The foam collar in the boat's colour, in sections with straps between them.
    fender(h,hull,.004f,1,.17f,.18f,paint,detail==0 ? 34 : detail==1 ? 12 : 6,detail==0 ? 12 : detail==1 ? 6 : 4);
    if (!detail) for (int i=1;i<9;++i) {
        const float s=float(i)/9;
        const V3 p=hull.rail(s),q=hull.rail(s+.01f);
        const V2 along=unit((q-p).xy()),side{-along.y,along.x};
        const auto at=[&](float a,float w) {return p+V3{side*(.188f*std::cos(a))+along*w,-.17f+.188f*std::sin(a)};};
        for (int k=0;k<10;++k) {
            const float a=lerp(-1.9f,1.9f,float(k)/10),b=lerp(-1.9f,1.9f,float(k+1)/10);
            h.quad(at(b,-.02f),at(b,.02f),at(a,.02f),at(a,-.02f),Black);
        }
    }
    // Spray rails under the chine and the slanted stripe of the service.
    if (detail<2) {
        for (float v:{.24f,.38f}) strake(h,Hide,detail ? 6 : 20,[&](float t,float w) {return hull.point(t,2*w);},v,.05f,.94f,.075f,.05f);
        const float lift=detail ? .07f : .012f;
        const auto stripe=[&](float x,float w,Mat m) { // From the chine up under the collar.
            loft(h,m,3,detail ? 3 : 8,[&](float u,float v) {
                const float at=x+w*u;
                return hull.side(at+.42f*v,lerp(hull.chine(hull.station(at,.3f)).z+.03f,.93f,v))+V3{0,lift,0};
            });
        };
        stripe(3.05f,.86f,Slash);
        stripe(2.90f,.09f,Snow);
        stripe(2.66f,.18f,Blue);
        nameHull(g,hull,.55f,.56f,"COAST GUARD",.40f,Mat{0x15191d,.5f},lift+.006f);
        nameHull(g,hull,4.95f,.86f,"45617",.26f,Mat{0x15191d,.5f},lift+.006f);
    }

    // The low trunk of the survivor cabin ahead of the wheelhouse, with a hatch and small windows.
    const std::array<V3,5> trunk{V3{4.55f,0,1.36f},{4.45f,.62f,1.36f},{2.6f,1.28f,1.24f},{1.9f,1.34f,1.2f},{1.9f,0,1.2f}};
    const std::array<V3,5> lid{V3{4.05f,0,1.92f},{3.98f,.52f,1.92f},{2.6f,1.10f,2.04f},{1.9f,1.16f,2.06f},{1.9f,0,2.06f}};
    prism(h,trunk,lid,Cabin,Grip,Cabin);
    // The wheelhouse: its windscreen in three panes, long side windows and a door aft.
    const std::array<V3,6> foot{V3{2.62f,0,1.18f},{2.50f,.86f,1.18f},{1.86f,1.46f,1.16f},{-1.55f,1.50f,1.02f},{-1.60f,1.42f,1.02f},{-1.60f,0,1.02f}};
    const std::array<V3,6> eave{V3{1.86f,0,3.78f},{1.76f,.80f,3.78f},{1.30f,1.28f,3.78f},{-1.38f,1.32f,3.72f},{-1.42f,1.26f,3.72f},{-1.42f,0,3.72f}};
    const std::array<Side,5> sides{Side{{{.06f,.94f}},{.50f,.90f}},{{{.10f,.90f}},{.50f,.90f}},{{{.04f,.27f},{.31f,.56f},{.60f,.93f}},{.50f,.89f}},{{},{}},{{{.10f,.42f}},{.52f,.88f}}};
    house(h,foot,eave,sides,Cabin,Panel,detail);
    // Roof with an overhang, the floor inside and its lining.
    const std::array<V3,5> roof{V3{2.10f,0,3.76f},{1.98f,.90f,3.76f},{1.42f,1.42f,3.75f},{-1.72f,1.44f,3.70f},{-1.72f,0,3.70f}};
    slab(h,roof,.10f,Cabin,Cabin,detail ? Cabin : Ceiling);
    if (!detail) {
        const std::array<V3,5> room{V3{2.42f,0,House-.02f},{2.32f,.80f,House-.02f},{1.75f,1.38f,House-.02f},{-1.55f,1.42f,House-.02f},{-1.55f,0,House-.02f}};
        slab(h,room,.02f,Floor,Floor,Floor);
    }
    if (detail<2) {
        // Hand rails along the roof and up the sides, and the step beside the door.
        pipe(h,{{1.2f,1.30f,3.95f},{-1.3f,1.34f,3.90f}},.020f,Bright,detail ? 3 : 6,1);
        for (float x:{1.1f,.2f,-.6f,-1.25f}) h.tube({x,1.32f,3.80f},{x,1.32f,3.93f},.016f,Bright,4,false);
        pipe(h,{{1.7f,1.60f,2.25f},{-1.35f,1.62f,2.18f}},.020f,Bright,detail ? 3 : 6,1);
        if (!detail) for (float x:{1.6f,.6f,-.4f,-1.25f}) h.tube({x,1.38f,2.22f},{x,1.61f,2.22f},.016f,Bright,4,false);
        const std::array<V3,4> bow{hull.rail(.66f),hull.rail(.78f),hull.rail(.89f),hull.rail(.975f)};
        std::vector<V3> way;
        for (V3 p:bow) way.push_back({p.x,std::max(.05f,p.y-.09f),p.z});
        rail(h,way,.62f,1,1.0f,Alu,detail);
        cleat(h,hull.rail(.93f)+V3{-.05f,-.10f,.0f},.3f,detail);
        cleat(h,hull.rail(.06f)+V3{0,-.10f,0},0,detail);
        cleat(h,hull.rail(.52f)+V3{0,-.10f,0},0,detail);
        const auto flank=[&](float s,float t) { // The windows of the cabin below.
            const V3 n=unit(cross(trunk[2]-trunk[1],lid[1]-trunk[1]));
            return lerp(lerp(trunk[1],trunk[2],s),lerp(lid[1],lid[2],s),t)+n*.02f;
        };
        for (float s:{.20f,.58f}) h.quad(flank(s,.44f),flank(s+.28f,.44f),flank(s+.28f,.78f),flank(s,.78f),glass(0x16242e,.35f));
        // Engine room intakes and lockers beside the well.
        louvre(h,{hull.rail(.16f).x+.01f,.70f,.76f},{1,0,0},{.8f,.30f},5,Hide);
        louvre(h,{-1.61f,1.0f,1.45f},{-1,0,0},{.62f,.34f},5,Cabin);
        lifeRing(h,{-1.62f,.98f,2.05f},{-1,0,0},detail);
    }
    if (!detail) {
        // Wipers that hang from the brow, one for each pane ahead.
        const auto wiper=[&](std::size_t i,float s0,float s1) {
            const V3 n=unit(cross(foot[i+1]-foot[i],eave[i]-foot[i]));
            const auto on=[&](float s,float t,float up) {return lerp(lerp(foot[i],foot[i+1],s),lerp(eave[i],eave[i+1],s),t)+n*up;};
            h.box(on(s0,.925f,.03f),{.07f,.09f,.06f},Black);
            h.beam(on(s0,.92f,.055f),on(s1,.70f,.05f),.020f,.016f,Black);
            h.beam(on(s1-.06f,.84f,.035f),on(s1+.04f,.55f,.035f),.026f,.016f,Black);
        };
        wiper(0,.70f,.88f);
        wiper(1,.36f,.18f);
        // Trim tabs with their rams, exhausts, zincs and a step to climb back on board.
        h.box({-6.73f,1.40f,-.17f},{.28f,.42f,.022f},Alu);
        h.tube({-6.60f,1.40f,.16f},{-6.74f,1.40f,-.15f},.024f,Bright,8);
        h.box({-6.61f,1.40f,.17f},{.04f,.12f,.10f},Hide);
        h.tube({-6.58f,1.62f,.34f},{-6.70f,1.62f,.33f},.10f,Black,14,false);
        h.tube({-6.60f,1.62f,.34f},{-6.63f,1.62f,.34f},.135f,Bright,14);
        bore(h,{-6.70f,1.62f,.33f},{-6.62f,1.62f,.34f},.085f,.085f,Black,14);
        for (float z:{-.36f,-.12f}) h.box({-6.615f,.38f,z},{.04f,.10f,.20f},Mat{0xb9bdb8,.8f});
        for (float x:{-3.75f,-2.95f,-2.15f}) decal(h,hull,Black,{x-.15f,.46f},{x+.15f,.46f},{x+.15f,.53f},{x-.15f,.53f},1,1,.016f); // The well drains here.
        for (float x:{-5.2f,-4.9f}) {
            const V3 p=hull.side(x,.30f);
            h.tube(p-V3{0,.01f,0},p+V3{0,.022f,0},.045f,Bright,10);
            h.tube(p+V3{0,.02f,0},p+V3{0,.026f,0},.028f,Black,10);
        }
        // Grab rails and lashing rings around the well.
        for (float x:{-3.7f,-2.6f}) {
            const float y=hull.rail(hull.station(x,1)).y-.24f;
            pipe(h,{{x,y+.06f,.82f},{x,y,.82f},{x+.7f,y,.82f},{x+.7f,y+.06f,.82f}},.015f,Bright,6,1);
        }
        for (float x:{-3.4f,-2.2f}) h.torus({x,1.35f,Well+.012f},Up,.045f,.010f,Bright,10,4);
        // Bolts of the towing frame and vents of the engine room on the after deck.
        for (float x:{-4.45f,-5.35f}) h.box({x,1.55f,1.035f},{.16f,.13f,.03f},Alu);
        block(h,{-5.95f,1.42f,1.13f},{.42f,.26f,.22f},.03f,Hide);
        louvre(h,{-6.165f,1.42f,1.14f},{-1,0,0},{.20f,.14f},3,Hide);
    }
    mirrorBody(g,half);
    if (detail>1) {
        g.tube({-1.1f,0,3.8f},{-1.15f,0,5.6f},.05f,Alu,3);
        for (float s:{-1.f,1.f}) g.beam({-1.f,s*.8f,3.8f},{-1.f,s*.5f,4.75f},.08f,.08f,Alu);
        g.box({-.95f,0,4.85f},{.3f,1.2f,.16f},White);
        g.tube({5.35f,0,1.5f},{5.35f,0,2.15f},.08f,Alu,4);
        for (float s:{-1.f,1.f}) jet(out,{-6.55f,s*.85f,-.30f},.22f,s,detail);
        return;
    }

    // Door, hatch and the post for the towline.
    door(g,{-1.60f,.0f,1.06f},{-1,0,.07f},{.72f,1.95f},Cabin,detail);
    hatch(g,{3.15f,0,2.0f},{.62f,.62f},Cabin,detail);
    hatch(g,{-5.55f,0,1.02f},{.95f,1.6f},Hide,detail);
    g.tube({-3.95f,0,Well},{-3.95f,0,1.92f},.075f,Hide,detail ? 5 : 12);
    g.tube({-3.95f,-.30f,1.70f},{-3.95f,.30f,1.70f},.045f,Hide,detail ? 4 : 10);
    coil(g,{-3.2f,-1.1f,Well},.24f,detail);
    if (!detail) {
        winch(g,{-4.78f,0,1.02f},.17f,.86f,Hide,Mat{0xe3c22e,.8f},0); // The towline on its reel.
        // The basket for whoever cannot walk stands against the port side, a boat hook lies over it in its clips.
        const float side=-1.72f;
        pipe(g,{{-3.95f,side,.62f},{-1.85f,side,.62f},{-1.80f,side-.03f,.86f},{-1.85f,side-.05f,1.08f},{-3.95f,side-.05f,1.08f},{-4.0f,side-.03f,.86f},{-3.95f,side,.62f}},.022f,Orange,6,1);
        for (int k=1;k<8;++k) {
            const float x=-3.95f+.2625f*float(k);
            pipe(g,{{x,side,.62f},{x,side+.13f,.72f},{x,side+.11f,.98f},{x,side-.05f,1.08f}},.010f,Orange,4,1);
        }
        for (float x:{-3.4f,-2.3f}) g.beam({x-.04f,side+.135f,.70f},{x-.04f,side+.12f,1.0f},.06f,.012f,Black);
        // A bottle against fire beside the door, and its number on the roof for the helicopter.
        g.tube({-1.69f,-.56f,1.62f},{-1.69f,-.56f,1.98f},.062f,Mat{0xc22318,.4f},12);
        g.cone({-1.69f,-.56f,1.98f},{-1.69f,-.56f,2.03f},.062f,.02f,Black,12);
        g.box({-1.65f,-.56f,1.80f},{.10f,.15f,.03f},Bright);
        g.text({-.30f,0,3.838f},{0,1,0},{1,0,.016f},"45617",.34f,Mat{0x15191d,.5f});
        words(g,{-6.63f,0,.40f},{-1,0,0},"PORT SABLE",.15f,Mat{0x15191d,.5f});
        g.torus({6.51f,0,1.02f},{0,1,0},.055f,.014f,Bright,14,6); // The eye by which she is hauled up the ramp.
    }
    // The frame over the engine deck.
    for (float s:{-1.f,1.f}) {
        pipe(g,{{-4.45f,s*1.55f,1.05f},{-4.55f,s*1.45f,2.35f},{-4.55f,s*1.15f,2.55f}},.035f,Alu,detail ? 4 : 8,detail ? 1 : 3);
        pipe(g,{{-5.35f,s*1.55f,1.02f},{-4.55f,s*1.45f,2.35f}},.028f,Alu,detail ? 4 : 8,1);
        if (!detail) floodlight(g,{-4.62f,s*.8f,2.66f},{-1,0,-.5f},detail);
    }
    g.tube({-4.55f,-1.17f,2.55f},{-4.55f,1.17f,2.55f},.035f,Alu,detail ? 4 : 8);
    // The mount on the foredeck, empty, with its ring.
    g.tube({5.05f,0,1.45f},{5.05f,0,2.12f},.075f,Alu,detail ? 5 : 12);
    g.tube({5.05f,0,2.12f},{5.05f,0,2.16f},.13f,Alu,detail ? 5 : 12);
    if (!detail) for (int i=0;i<4;++i) {
        const V2 d=dir(Tau*(.125f+float(i)/4));
        g.beam({5.05f+d.x*.24f,d.y*.24f,1.47f},{5.05f+d.x*.06f,d.y*.06f,1.80f},.03f,.05f,Alu);
    }
    block(g,{6.15f,0,1.68f},{.34f,.26f,.16f},.03f,Alu);
    // The mast folds down aft. It carries the radar, the blue light and the lamps.
    for (float s:{-1.f,1.f}) {
        pipe(g,{{-.75f,s*.80f,3.82f},{-1.00f,s*.55f,4.72f},{-1.00f,0,4.72f}},.045f,Alu,detail ? 4 : 8,detail ? 1 : 3);
        g.tube({-1.35f,s*.80f,3.80f},{-1.00f,s*.55f,4.60f},.028f,Alu,detail ? 3 : 6);
        whip(g,{-1.35f,s*1.22f,3.80f},1.95f,detail);
        searchlight(g,{1.35f,s*.95f,3.84f},detail);
        floodlight(g,{-1.66f,s*1.0f,3.62f},{-1,0,-.5f},detail);
    }
    block(g,{-1.f,0,4.76f},{.60f,1.10f,.05f},.02f,Alu);
    radar(out,{-.92f,0,4.78f},1.25f,White,detail);
    pipe(g,{{-1.22f,0,4.78f},{-1.22f,0,5.62f}},.028f,Alu,detail ? 4 : 8,1);
    lamp(g,{-1.22f,0,5.62f},Masthead,detail,.05f);
    g.box({-1.22f,0,5.22f},{.05f,.80f,.04f},Alu);
    for (float s:{-1.f,1.f}) {
        g.tube({-1.22f,s*.36f,5.24f},{-1.22f,s*.36f,5.29f},.10f,Plastic,detail ? 5 : 12);
        g.cone({-1.22f,s*.36f,5.29f},{-1.22f,s*.36f,5.46f},.085f,.06f,lit(0x2f6bff,6),detail ? 5 : 12);
    }
    dome(g,{.35f,-.55f,3.84f},.20f,White,detail);
    dome(g,{.55f,.55f,3.84f},.12f,White,detail);
    horns(g,{1.55f,0,3.86f},detail);
    sideLights(g,{1.62f,1.37f,3.62f},detail);
    lamp(g,{-6.55f,0,1.11f},Masthead,detail,.04f);
    flag(g,{-1.55f,0,3.80f},1.05f,{.62f,.36f},Blue,detail);
    words(g,{-6.63f,0,.74f},{-1,0,0},"45617",.30f,Mat{0x15191d,.5f});

    for (float s:{-1.f,1.f}) jet(out,{-6.45f,s*.85f,-.30f},.21f,s,detail);
    if (detail) return;
    // Inside: the console across the front, two chairs ahead and two behind, a chart table and red lamps.
    console(g,{1.33f,0,House},1.50f,4,Dash,detail,.04f);
    helmWheel(out,{1.36f,.42f,House+1.10f},.19f,Black,detail);
    for (float s:{-1.f,1.f}) {
        block(g,{1.47f,s*.93f,House+.46f},{.30f,.35f,.92f},.03f,Dash);
        chair(g,{.10f,s*.62f,House},Cloth,detail);
        chair(g,{-.95f,s*.72f,House},Cloth,detail);
    }
    block(g,{-1.28f,-.98f,House+.45f},{.40f,.62f,.90f},.03f,Panel);
    screen(g.local(pose({.62f,0,3.63f},Pi,-.35f)),{.42f,.22f},1);
    for (float x:{.9f,-.6f}) g.box({x,0,3.74f},{.34f,.10f,.02f},lit(0xff3a22,1.1f));
    helmsman(out,{.84f,.42f,House},detail);
    traveller(g.local({-2.55f,.85f,Well},2.6f),41,false);
}

} // namespace night

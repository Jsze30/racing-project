#include "NSShipFittings.h"

namespace night {
using namespace ship;
namespace {

constexpr Mat Cream{0xe6e0cc,.42f}, Deckhand{0x6e3a2e,.82f}, Iron{0x26292c,.6f,.35f}, Buff{0xd9a93a,.45f};
constexpr float Sole=1.62f, Boatdeck=4.30f, Bridge=7.48f; // The working deck, the roof of the deckhouse and the floor of the bridge.

Lines lines() {
    return {{{{-13.7f,0,-.55f},{-10.4f,0,-1.75f},{-4,0,-2.65f},{2,0,-2.80f},{7.2f,0,-2.75f},{10.6f,0,-2.45f},{12.4f,0,-1.75f},{13.2f,0,-.35f}}},
            {{{-13.7f,3.95f,-.40f},{-10.4f,4.45f,-1.25f},{-4,4.60f,-2.05f},{2,4.45f,-2.15f},{7.2f,3.75f,-1.95f},{10.6f,2.35f,-1.55f},{12.4f,.95f,-.95f},{13.2f,.06f,-.30f}}},
            {{{-13.95f,4.45f,2.72f},{-10.5f,4.92f,2.72f},{-4,4.98f,2.78f},{2,4.98f,3.00f},{7.4f,4.72f,3.55f},{11.1f,3.55f,4.10f},{13.2f,1.85f,4.40f},{14.05f,.20f,4.50f}}},
            .22f,.10f};
}

} // namespace

void damen(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh half;
    Geo h{half};
    Mat sign=lettering(paint.color);
    sign.glow=std::min(sign.glow,.5f);
    const Lines hull=lines();
    const int nu=detail==0 ? 34 : detail==1 ? 14 : 6;
    shell(h,hull,{{.02f,Red},{.16f,White},{9,paint}},nu,detail==0 ? 5 : detail==1 ? 2 : 1);
    // The deck runs level aft and rises to the forecastle in front of the house.
    const float step=hull.station(6.3f,3.4f),bow=2.62f,inset=detail>1 ? .32f : .16f;
    const auto fore=[&](float u) {return bow+.95f*smooth(step,1,u);};
    decking(h,hull,.010f,step,inset,paint,Cream,Deckhand,detail ? 5 : 16,[](float) {return Sole;});
    stern(h,hull,.010f,Sole,inset,paint,Cream);
    decking(h,hull,step,1,inset,paint,Cream,Deckhand,detail ? 4 : 14,fore);
    const V3 rim=hull.rail(step);
    h.quad(hull.inside(rim,Sole,inset),{rim.x,0,Sole},{rim.x,0,bow},hull.inside(rim,bow,inset),Cream);
    // Rubber: a great roll around the bow with another below it, and one all along the sides.
    const int ring=detail==0 ? 10 : detail==1 ? 5 : 2;
    fender(h,hull,.60f,1,.42f,.42f,Tyre,detail==0 ? 26 : detail==1 ? 10 : 5,ring);
    if (detail<2) fender(h,hull,.70f,1,1.18f,.24f,Tyre,detail ? 8 : 20,ring);
    fender(h,hull,0,.60f,.34f,.19f,Tyre,detail ? 6 : 14,ring);
    if (detail<2) {
        // Tyres on chains along the sides, closer together at the shoulders.
        for (int i=0;i<(detail ? 5 : 10);++i) {
            const float x=lerp(-12.2f,6.8f,float(i)/(detail ? 4.f : 9.f));
            const V3 p=hull.side(x,1.45f);
            tyreFender(h,p+V3{0,.06f,0},{0,1,0},.46f,detail);
        }
        for (int i=0;i<(detail ? 2 : 3);++i) {
            const float s=lerp(.72f,.905f,float(i)/(detail ? 1.f : 2.f));
            const V3 p=hull.point(s,1.52f),q=hull.point(s+.01f,1.52f);
            tyreFender(h,p,V3{right(unit((q-p).xy())),0},.44f,detail);
        }
        for (float x:{-12.f,-9.4f,-5.f,-.5f,4.6f}) { // Freeing ports in the bulwark.
            const V3 p=hull.side(x,2.0f);
            h.box({p.x,p.y+.01f,1.92f},{.75f,.05f,.26f},Hollow);
        }
        nameHull(g,hull,8.3f,2.12f,"PORT SABLE",.42f,sign);
        bitts(h,{-11.6f,3.75f,Sole},0,.42f,detail);
        bitts(h,{-2.2f,4.35f,Sole},0,.38f,detail);
        bitts(h,{7.5f,3.65f,bow+.02f},.25f,.36f,detail);
    }

    // The deckhouse, the officers' deck above it and the bridge with a view all around.
    const std::array<V3,5> one{V3{7.6f,0,Sole-.1f},{7.4f,2.0f,Sole-.1f},{6.1f,3.15f,Sole-.1f},{-3.6f,3.15f,Sole-.1f},{-3.6f,0,Sole-.1f}};
    std::array<V3,5> top=one;
    for (V3& p:top) p.z=Boatdeck;
    const V2 low{.55f,.80f};
    const std::array<Side,4> cabins{Side{{{.14f,.46f},{.60f,.92f}},{.58f,.84f}},{{{.22f,.78f}},{.58f,.84f}},{{{.05f,.13f},{.18f,.26f},{.31f,.39f},{.62f,.70f}},low},{}};
    house(h,one,top,cabins,Cream,Panel,std::max(detail,1),0,Saloon);
    const std::array<V3,5> deck{V3{7.9f,0,Boatdeck},{7.7f,2.15f,Boatdeck},{6.25f,3.42f,Boatdeck},{-4.1f,3.42f,Boatdeck},{-4.1f,0,Boatdeck}};
    slab(h,deck,.12f,Cream,Deckhand,Cream);
    const float base=Boatdeck+.12f;
    const std::array<V3,5> two{V3{6.5f,0,base},{6.35f,1.7f,base},{5.2f,2.65f,base},{-.9f,2.65f,base},{-.9f,0,base}};
    std::array<V3,5> two1=two;
    for (V3& p:two1) p.z=7.22f;
    const std::array<Side,4> rooms{Side{{{.16f,.52f},{.62f,.94f}},{.50f,.80f}},{{{.22f,.78f}},{.50f,.80f}},{{{.08f,.20f},{.30f,.42f},{.52f,.64f}},{.50f,.80f}},{}};
    house(h,two,two1,rooms,Cream,Panel,std::max(detail,1));
    const std::array<V3,5> walk{V3{6.9f,0,7.22f},{6.7f,1.95f,7.22f},{5.35f,3.05f,7.22f},{-1.7f,3.05f,7.22f},{-1.7f,0,7.22f}};
    slab(h,walk,.14f,Cream,Deckhand,Cream);
    // Panes lean out against glare from the deck lights.
    const std::array<V3,6> foot{V3{5.35f,0,7.34f},{5.22f,1.10f,7.34f},{4.05f,2.12f,7.34f},{.55f,2.12f,7.34f},{-.75f,1.25f,7.34f},{-.80f,0,7.34f}};
    const std::array<V3,6> eave{V3{5.72f,0,9.98f},{5.58f,1.24f,9.98f},{4.26f,2.40f,9.98f},{.40f,2.40f,9.98f},{-1.02f,1.42f,9.98f},{-1.08f,0,9.98f}};
    const V2 view{.36f,.90f};
    const std::array<Side,5> panes{Side{{{.05f,.94f}},view},{{{.05f,.95f}},view},{{{.03f,.31f},{.35f,.64f},{.68f,.97f}},view},{{{.06f,.94f}},view},{{{.10f,.94f}},view}};
    const std::array<Side,5> far{Side{{{0,1}},view},{{{0,1}},view},{{{0,1}},view},{{{0,1}},view},{{{0,1}},view}}; // One dark band from afar.
    house(h,foot,eave,detail>1 ? far : panes,Cream,Panel,detail,.09f);
    const std::array<V3,6> roof{V3{6.10f,0,9.96f},{5.92f,1.42f,9.96f},{4.42f,2.72f,9.96f},{.25f,2.72f,9.96f},{-1.35f,1.62f,9.96f},{-1.42f,0,9.96f}};
    slab(h,roof,.16f,paint,Cream,detail ? Cream : Ceiling);
    if (!detail) {
        const std::array<V3,6> room{V3{5.24f,0,Bridge-.03f},{5.12f,1.04f,Bridge-.03f},{4.0f,2.03f,Bridge-.03f},{.58f,2.03f,Bridge-.03f},{-.66f,1.2f,Bridge-.03f},{-.7f,0,Bridge-.03f}};
        slab(h,room,.03f,Floor,Floor,Floor);
    }
    // Two funnels in the colour of the boat.
    const auto funnel=[&](float a,float b,Mat m,float out) {
        const auto cut=[&](float z) {
            const float t=(z-base)/4.6f,x=-2.75f-.35f*t;
            const float l=.92f-.12f*t+out,w=.56f-.06f*t+out;
            return std::array<V3,8>{V3{x+l,-w*.5f,z},{x+l,w*.5f,z},{x+l*.6f,w,z},{x-l*.6f,w,z},{x-l,w*.5f,z},{x-l,-w*.5f,z},{x-l*.6f,-w,z},{x+l*.6f,-w,z}};
        };
        const auto p=cut(a),q=cut(b);
        const V3 y{0,2.32f,0};
        for (std::size_t i=0;i<8;++i) h.quad(p[i]+y,p[(i+1)%8]+y,q[(i+1)%8]+y,q[i]+y,m);
        for (std::size_t i=1;i<7;++i) {
            h.tri(q[0]+y,q[i]+y,q[i+1]+y,m);
            if (out>0) h.tri(p[0]+y,p[i+1]+y,p[i]+y,m);
        }
    };
    funnel(base,9.0f,paint,0);
    funnel(9.0f,9.22f,Iron,0);
    if (detail<2) {
        funnel(7.55f,8.15f,White,.012f+.02f*float(detail));
        for (float x:{-.32f,.12f,.48f}) h.tube({-3.05f+x,2.32f,9.15f},{-3.2f+x,2.32f,9.72f},x<0 ? .17f : .10f,Iron,detail ? 5 : 12);
        louvre(h,{-2.86f,2.875f,5.6f},{0,1,0},{.85f,.9f},detail ? 2 : 7,Cream);
        // Rails around both upper decks and on the bow, and the ways up.
        const auto fence=[&](std::initializer_list<V3> way) {
            const std::vector<V3> p(way);
            rail(h,p,1.0f,2,1.25f,White,detail,.021f);
        };
        fence({{6.1f,3.32f,base},{-4.0f,3.32f,base},{-4.0f,.0f,base}});
        fence({{5.25f,2.95f,7.36f},{-1.6f,2.95f,7.36f},{-1.6f,.75f,7.36f}});
        ladder(h,{-3.62f,2.1f,Sole},{-3.62f,2.1f,base+.1f},{-1,0,0},Alu,detail);
        door(h,{1.5f,3.16f,Sole+.12f},{0,1,0},{.78f,1.9f},Cream,detail);
        lifeRing(h,{-.6f,3.16f,3.2f},{0,1,0},detail);
        lifeRing(h,{3.2f,2.66f,6.0f},{0,1,0},detail);
        raft(h,{-1.6f,1.55f,7.36f},0,detail);
        vent(h,{-1.9f,1.1f,base},1.1f,Cream,detail);
        for (float x:{-3.95f,7.55f}) floodlight(h,{x,x>0 ? 1.9f : 2.6f,x>0 ? 4.62f : 4.19f},{x>0 ? 1.f : -1.f,0,-.6f},detail);
        floodlight(h,{-1.42f,1.2f,9.84f},{-1,.2f,-.7f},detail);
        floodlight(h,{4.7f,2.75f,9.86f},{.5f,.7f,-.7f},detail);
        // Water cannons on the wings of the roof.
        const V3 gun{3.6f,2.05f,10.12f};
        h.tube(gun,gun+Up*.5f,.11f,Orange,detail ? 5 : 10);
        h.ellipsoid(gun+Up*.55f,{.17f,.17f,.17f},Orange,detail ? 5 : 10,detail ? 3 : 6);
        h.cone(gun+Up*.55f,gun+V3{1.25f,.18f,.98f},.12f,.065f,Orange,detail ? 5 : 10);
        h.tube(gun+V3{1.18f,.17f,.955f},gun+V3{1.32f,.19f,1.0f},.085f,Bright,detail ? 5 : 10);
        if (!detail) h.torus(gun+Up*.30f+V3{-.18f,0,0},{1,0,0},.14f,.014f,Bright,12,4);
        // The staple through which the line leaves over the bow.
        pipe(h,{{11.75f,.95f,fore(.88f)-.05f},{11.75f,.92f,4.55f},{11.75f,.55f,4.95f},{11.75f,0,5.0f}},.15f,Iron,detail ? 5 : 10,detail ? 1 : 4);
        h.beam({11.75f,.92f,4.3f},{10.6f,1.0f,fore(.82f)},.14f,.14f,Iron);
    }
    if (!detail) {
        // Ribs that stay the bulwark along the working deck.
        for (int i=0;i<16;++i) {
            const V3 edge=hull.rail(hull.station(-13.1f+1.24f*float(i),2.6f));
            h.beam(hull.inside(edge,Sole,inset)-V3{0,.10f,0},hull.inside(edge,edge.z-.05f,inset)-V3{0,.02f,0},.05f,.14f,Cream);
        }
        // Wipers on the panes ahead and on the one that watches the winch, and a rail below them to clean by.
        const auto wiper=[&](std::size_t i,float s0,float s1) {
            const V3 n=unit(cross(foot[i+1]-foot[i],eave[i]-foot[i]));
            const auto on=[&](float s,float t,float up) {return lerp(lerp(foot[i],foot[i+1],s),lerp(eave[i],eave[i+1],s),t)+n*up;};
            h.box(on(s0,.935f,.04f),{.09f,.10f,.08f},Black);
            h.beam(on(s0,.92f,.07f),on(s1,.70f,.06f),.022f,.018f,Black);
            h.beam(on(s1-.04f,.86f,.042f),on(s1+.04f,.46f,.042f),.030f,.018f,Black);
        };
        wiper(0,.60f,.82f);
        wiper(1,.34f,.18f);
        wiper(4,.40f,.62f);
        pipe(h,{{5.55f,.05f,8.18f},{5.42f,1.18f,8.18f},{4.20f,2.30f,8.18f},{.5f,2.32f,8.18f}},.020f,White,6,1);
        for (V3 p:{V3{5.46f,.9f,8.18f},V3{4.85f,1.72f,8.18f},V3{3.2f,2.30f,8.18f},V3{1.6f,2.31f,8.18f}}) h.tube(p-V3{.12f,p.x<4 ? .12f : .06f,0},p,.014f,White,5,false);
        // Draught marks fore and aft, seams of the plating, and a yellow line nobody crosses while the winch pulls.
        for (int i=0;i<2;++i) {
            const std::string_view mark[]{"38","42"};
            nameHull(g,hull,-13.1f,.42f+.42f*float(i),mark[i],.20f,sign,.02f);
            nameHull(g,hull,11.6f+.10f*float(i),.42f+.42f*float(i),mark[i],.20f,sign,.02f);
        }
        for (float x:{-10.6f,-7.2f,-3.8f,2.4f,6.6f}) decal(h,hull,Mat{tint(paint.color,.70f),.5f},{x,.20f},{x+.028f,.20f},{x+.028f,2.0f},{x,2.0f},1,6,.008f);
        const Mat line{0xe0b52c,.7f};
        h.box({-7.55f,.80f,Sole+.006f},{.10f,1.70f,.012f},line);
        h.box({-6.05f,1.70f,Sole+.006f},{3.10f,.10f,.012f},line);
    }
    // The skeg that keeps her straight, and the legs of the thrusters with their nozzles.
    if (detail<2) extrude(h,{{-3.5f,-2.55f},{9.5f,-2.45f},{8.2f,-3.75f},{-1.5f,-3.75f}},0,.18f,Red);
    mirrorBody(g,half);
    for (float s:{-1.f,1.f}) {
        const V3 hub{-10.5f,s*2.6f,-2.95f};
        g.tube(hub+Up*1.8f,hub+Up*1.0f,.62f,Red,detail==0 ? 14 : 5);
        out.parts.push_back({Watercraft::Moves::Rudder,hub,{},s});
        Geo pod{out.parts.back().mesh};
        const int n=detail==0 ? 24 : detail==1 ? 10 : 6;
        if (detail<2) pod.tube({0,0,1.1f},{.10f,0,.1f},.24f,Bronze,detail ? 5 : 10);
        pod.tube({.12f,0,0},{.75f,0,0},.26f,Bronze,detail ? 5 : 12);
        if (detail<2) pod.cone({.75f,0,0},{1.05f,0,0},.26f,.06f,Bronze,detail ? 5 : 12);
        pod.cone({-.42f,0,0},{.42f,0,0},1.02f,1.14f,Red,n,false);
        bore(pod,{-.42f,0,0},{.42f,0,0},.95f,1.10f,Bronze,n);
        if (!detail) {
            pod.torus({.42f,0,0},{1,0,0},1.12f,.03f,Bronze,n,4);
            pod.torus({-.42f,0,0},{1,0,0},.985f,.04f,Bronze,n,4);
            for (float y:{-1.f,1.f}) for (float z:{-.45f,.45f}) pod.box({0,y*.99f,z},{.34f,.10f,.14f},Mat{0xb9bdb8,.8f}); // Zincs.
        }
        propeller(out,hub,.90f,detail>1 ? 2 : 4,s,Bronze,detail,Watercraft::Moves::Screw,.75f);
    }
    // Winches fore and aft, and the mast.
    if (detail<2) winch(g,{9.0f,0,bow+.22f},.72f,1.9f,paint,Rope,detail);
    winch(g,{-6.1f,0,Sole},.80f,2.1f,paint,Rope,detail);
    if (detail>1) {
        g.cone({-.3f,0,10.1f},{-.6f,0,15.4f},.22f,.08f,Buff,4);
        return;
    }
    // The bridle over the bow, the towing hook and what lies on the deck aft.
    g.tube({9.6f,.35f,4.1f},{11.75f,.0f,4.78f},.05f,Rope,detail ? 3 : 6,false);
    for (float s:{-1.f,1.f}) {
        g.tube({-9.2f,s*.75f,Sole},{-9.2f,s*.75f,Sole+1.35f},.20f,Iron,detail ? 5 : 12);
        coil(g,{-8.2f,s*3.2f,Sole},.42f,detail);
        hatch(g,{-11.3f,s*1.5f,Sole},{.8f,.8f},Cream,detail);
    }
    g.tube({-9.2f,-1.2f,Sole+1.0f},{-9.2f,1.2f,Sole+1.0f},.13f,Iron,detail ? 5 : 12);
    g.tube({-13.55f,-1.6f,2.84f},{-13.55f,1.6f,2.84f},.14f,Bright,detail ? 5 : 12); // The roller on the stern.
    if (!detail) {
        // The hook that lets go by itself, on the crossbar, and a capstan for the crew's own lines.
        block(g,{-9.38f,0,Sole+1.0f},{.34f,.40f,.44f},.04f,Buff);
        pipe(g,{{-9.5f,0,Sole+1.12f},{-9.85f,0,Sole+1.10f},{-9.98f,0,Sole+.92f},{-9.80f,0,Sole+.82f}},.06f,Iron,8,3);
        g.tube({-9.62f,-.14f,Sole+1.10f},{-9.62f,.14f,Sole+1.10f},.035f,Bright,8);
        const V3 c{-12.6f,2.75f,Sole};
        g.tube(c,c+Up*.10f,.34f,paint,14);
        g.cone(c+Up*.10f,c+Up*.36f,.26f,.17f,Iron,14);
        g.cone(c+Up*.36f,c+Up*.60f,.17f,.27f,Iron,14);
        g.tube(c+Up*.60f,c+Up*.66f,.27f,Bright,14);
    }
    door(g,{-3.61f,-.9f,Sole+.12f},{-1,0,0},{.78f,1.9f},Cream,detail);
    door(g,{-.92f,0,base+.05f},{-1,0,0},{.75f,1.85f},Cream,detail);
    stairs(g,{-3.95f,1.3f,Sole},{-3.95f,-.5f,base},.7f,Iron,Alu,detail);
    hatch(g,{-2.8f,0,base},{1.5f,1.6f},Cream,detail);
    vent(g,{10.6f,-1.75f,3.0f},.9f,Cream,detail);
    vent(g,{10.6f,1.75f,3.0f},.9f,Cream,detail);
    words(g,{-14.0f,0,1.35f},{-1,0,0},"PORT SABLE",.38f,sign);
    // The mast with radar, masthead lights in a row for a tow, horns and aerials.
    for (float s:{-1.f,1.f}) g.tube({-.95f,s*.65f,10.1f},{-.55f,s*.08f,12.6f},.055f,Buff,detail ? 4 : 8);
    g.cone({.15f,0,10.1f},{-.55f,0,14.6f},.13f,.07f,Buff,detail ? 5 : 10);
    block(g,{.05f,0,11.55f},{1.0f,.62f,.06f},.02f,Buff);
    radar(out,{.18f,0,11.58f},1.9f,White,detail);
    block(g,{-.25f,0,12.75f},{.7f,.5f,.05f},.02f,Buff);
    radar(out,{-.18f,0,12.78f},1.1f,White,detail);
    g.tube({-.52f,-1.15f,13.55f},{-.52f,1.15f,13.55f},.035f,Buff,detail ? 3 : 6);
    for (float z:{13.7f,14.1f,14.5f}) lamp(g,{-.40f,0,z},Masthead,detail,.055f);
    for (float y:{-1.05f,-.5f,.5f,1.05f}) whip(g,{-.52f,y,13.56f},y*y>1 ? 1.75f : 1.1f,detail);
    dome(g,{1.8f,-1.3f,10.12f},.32f,White,detail);
    searchlight(g,{5.35f,1.0f,10.12f},detail);
    searchlight(g,{5.35f,-1.0f,10.12f},detail);
    horns(g,{4.5f,0,10.12f},detail);
    sideLights(g,{4.35f,2.80f,10.03f},detail);
    lamp(g,{-3.95f,0,base+1.05f},Masthead,detail,.05f);
    flag(g,{-13.6f,.0f,2.98f},1.7f,{1.1f,.7f},paint,detail);
    // Light on the deck.
    for (V3 p:{V3{-7.6f,0,Sole},{-11.2f,0,Sole},{9.6f,0,bow+.30f}}) lightPool(g.local(p),p.x>0 ? 2.3f : 3.6f,0xffefd2,1.5f,detail ? 8 : 20);
    if (detail) return;
    // The bridge inside. The helm looks ahead, a second one stands at the after windows for the winch.
    console(g,{4.03f,0,Bridge},1.7f,4,Dash,0);
    helmWheel(out,{4.06f,0,Bridge+1.10f},.19f,Black,0);
    helmsman(out,{3.54f,0,Bridge},0);
    for (float s:{-1.f,1.f}) {
        console(g.local({2.8f,s*1.12f,Bridge},s*.5f*Pi),{},1.5f,3,Dash,0);
        chair(g,{2.1f,s*.62f,Bridge},Leather,0);
        g.box({2.3f,s*1.5f,9.93f},{.9f,.10f,.02f},lit(0xff3a22,.9f));
    }
    console(g.local({.1f,.35f,Bridge},Pi),{},1.4f,2,Dash,0);
    screen(g.local(pose({5.15f,.62f,9.72f},Pi,-.35f)),{.46f,.26f},0);
    screen(g.local(pose({5.15f,-.62f,9.72f},Pi,-.35f)),{.46f,.26f},2);
    traveller(g.local({-7.9f,-1.7f,Sole},.4f),12,false);
    traveller(g.local({10.5f,1.2f,3.02f},2.4f),35,false);
}

} // namespace night

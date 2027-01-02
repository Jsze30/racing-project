#include "NSShipFittings.h"

namespace night {
using namespace ship;
namespace {

constexpr Mat Bone{0xd9d3bf,.62f}, Rust{0x7b3f1e,.92f}, Stain{0x9a6b45,.88f}, Galv=steel(0x8a9092,.58f), Net{0x2f6b55,.95f}, Boards{0x7d6145,.86f},
              Crate{0x2f63a8,.55f}, Ice{0xdcecf2,.30f}, Fish=steel(0x9fb2ba,.28f), Float{0xe8862a,.55f}, Mustard{0xc9962e,.55f};
constexpr float Sole=1.16f, Fore=2.72f, Bridge=4.56f;

Lines lines() {
    return {{{{-11.2f,0,-.60f},{-8.2f,0,-1.50f},{-3.4f,0,-2.05f},{1.6f,0,-2.30f},{6.2f,0,-2.40f},{9.3f,0,-2.05f},{11.1f,0,-.35f}}},
            {{{-11.2f,2.70f,-.35f},{-8.2f,3.00f,-.92f},{-3.4f,3.12f,-1.30f},{1.6f,3.02f,-1.40f},{6.2f,2.18f,-1.25f},{9.3f,.96f,-.80f},{11.1f,.05f,-.20f}}},
            {{{-11.5f,3.10f,2.06f},{-8.2f,3.42f,2.02f},{-3.4f,3.52f,2.06f},{1.6f,3.50f,2.40f},{6.2f,3.12f,3.26f},{9.7f,1.92f,3.98f},{12.35f,.10f,4.46f}}},
            .16f,.24f};
}

} // namespace

void rimehook(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh half;
    Geo h{half};
    const Lines hull=lines();
    Mat worn=paint;
    worn.surface=Surface::Plain;
    worn.rough=.56f;
    worn.metal=.06f;
    Mat sign=lettering(paint.color);
    sign.glow=0; // Painted by hand, not lit.
    const int nu=detail==0 ? 34 : detail==1 ? 14 : 7;
    shell(h,hull,{{.10f,Red},{.24f,Bone},{9,worn}},nu,detail==0 ? 6 : detail==1 ? 3 : 1);
    // The working deck aft, and the foredeck up behind a high bulwark.
    const float step=hull.station(6.6f,3.0f);
    decking(h,hull,.010f,step,.13f,Bone,Bone,Boards,detail ? 5 : 16,[](float) {return Sole;});
    stern(h,hull,.010f,Sole,.13f,Bone,Bone);
    decking(h,hull,step,1,.13f,Bone,Bone,Boards,detail ? 3 : 12,[&](float u) {return Fore+.55f*smooth(step,1,u);});
    const V3 rim=hull.rail(step);
    h.quad(hull.inside(rim,Sole,.13f),{rim.x,0,Sole},{rim.x,0,Fore},hull.inside(rim,Fore,.13f),Bone);
    fender(h,hull,0,1,.28f,.085f,Tyre,detail==0 ? 30 : detail==1 ? 12 : 6,detail==0 ? 6 : 3);
    if (detail<2) {
        const float lift=detail ? .06f : .010f;
        // Freeing ports, and the rust that runs down from everything made of iron.
        for (float x:{-9.8f,-7.0f,-4.2f,-1.4f}) {
            decal(h,hull,Hollow,{x-.38f,1.22f},{x+.38f,1.22f},{x+.38f,1.46f},{x-.38f,1.46f},1,1,lift+.006f);
            if (detail) continue;
            for (float d:{-.30f,.02f,.24f}) {
                const float l=.45f+.32f*patchy({x*3.1f+d*7,d*5},.7f);
                decal(h,hull,d<0 ? Rust : Stain,{x+d+.02f,1.22f-l},{x+d+.05f,1.22f-l},{x+d+.10f,1.22f},{x+d-.02f,1.22f},1,3,lift);
            }
        }
        if (!detail) {
            for (int i=0;i<26;++i) {
                const float x=-11.f+.83f*float(i)+.4f*patchy({float(i)*1.7f,3},.9f),top=hull.side(x,3.f).z-.42f,l=.28f+.75f*patchy({float(i)*2.3f,9},.8f);
                decal(h,hull,i%3 ? Stain : Rust,{x+.02f,top-l},{x+.05f,top-l},{x+.05f+.05f*float(i%2),top},{x-.03f,top},1,3,lift);
            }
            for (float x:{-10.4f,-5.6f,3.4f,7.6f}) decal(h,hull,Rust,{x-.5f,.26f},{x+.4f,.26f},{x+.12f,.52f},{x-.32f,.44f},2,1,lift);
        }
        nameHull(g,hull,-4.9f,.80f,"RIMEHOOK",.58f,sign,lift+.008f);
        nameHull(g,hull,8.6f,2.55f,"KR 208",.42f,sign,lift+.008f);
        // The mark of the company, a fish bent like a hook.
        decal(h,hull,sign,{4.35f,1.18f},{5.55f,1.12f},{5.75f,1.62f},{4.55f,1.60f},3,2,lift);
        decal(h,hull,sign,{5.55f,1.12f},{6.35f,1.42f},{6.36f,1.48f},{5.75f,1.62f},3,2,lift);
        decal(h,hull,sign,{3.72f,1.02f},{4.35f,1.32f},{4.42f,1.46f},{3.78f,1.78f},2,2,lift);
        decal(h,hull,Mat{paint.color,.6f},{5.72f,1.38f},{5.84f,1.38f},{5.84f,1.50f},{5.72f,1.50f},1,1,lift+.008f);
        for (float x:{-8.8f,-3.f,2.4f}) {
            const V3 p=hull.side(x,1.35f);
            tyreFender(h,p+V3{0,.04f,0},{0,1,0},.40f,detail);
        }
        bitts(h,{-10.3f,2.75f,Sole},0,.34f,detail);
        bitts(h,{8.9f,1.65f,Fore+.20f},.4f,.32f,detail);
        const V3 hawse=hull.side(9.7f,3.0f);
        anchor(h,hawse+V3{0,.02f,0},unit(V3{.45f,1,-.18f}),.72f,detail);
        if (!detail) decal(h,hull,Rust,{9.42f,1.55f},{9.62f,1.55f},{9.95f,2.6f},{9.50f,2.6f},2,4,lift);
    }

    // Deckhouse and wheelhouse, well forward, with the galley's funnel behind.
    const std::array<V3,5> house1{V3{7.0f,0,Sole-.05f},{6.9f,1.55f,Sole-.05f},{6.1f,2.36f,Sole-.05f},{.6f,2.40f,Sole-.05f},{.6f,0,Sole-.05f}};
    std::array<V3,5> up1{V3{6.9f,0,4.42f},{6.8f,1.52f,4.42f},{6.0f,2.32f,4.42f},{.6f,2.36f,4.36f},{.6f,0,4.40f}};
    house(h,house1,up1,std::array<Side,4>{Side{{{.20f,.45f},{.62f,.88f}},{.66f,.84f}},{},{{{.16f,.24f},{.36f,.44f},{.80f,.88f}},{.62f,.80f}},{}},Bone,Panel,std::max(1,detail),0,Saloon);
    const std::array<V3,5> flat{V3{7.2f,0,4.40f},{7.1f,1.66f,4.40f},{6.2f,2.55f,4.40f},{.2f,2.58f,4.36f},{.2f,0,4.38f}};
    slab(h,flat,.10f,worn,Boards,Bone);
    const std::array<V3,6> foot{V3{6.30f,0,4.46f},{6.18f,.82f,4.46f},{5.55f,1.62f,4.46f},{2.30f,1.66f,4.46f},{2.20f,1.50f,4.46f},{2.20f,0,4.46f}};
    const std::array<V3,6> eave{V3{6.52f,0,6.98f},{6.40f,.88f,6.98f},{5.70f,1.72f,6.98f},{2.24f,1.72f,6.92f},{2.14f,1.56f,6.92f},{2.14f,0,6.92f}};
    const V2 view{.42f,.86f};
    house(h,foot,eave,std::array<Side,5>{Side{{{0,.92f}},view},{{{.08f,.92f}},view},{{{.04f,.32f},{.38f,.66f}},view},{},{{{.14f,.54f}},view}},Bone,Boards,detail,.08f);
    const std::array<V3,6> roof{V3{6.92f,0,6.96f},{6.78f,1.0f,6.96f},{5.95f,1.98f,6.95f},{2.0f,1.98f,6.90f},{1.86f,1.8f,6.90f},{1.86f,0,6.90f}};
    slab(h,roof,.12f,worn,Bone,detail ? Bone : Panel);
    if (!detail) {
        const std::array<V3,5> room{V3{6.2f,0,Bridge-.01f},{6.1f,.78f,Bridge-.01f},{5.5f,1.55f,Bridge-.01f},{2.28f,1.58f,Bridge-.01f},{2.28f,0,Bridge-.01f}};
        slab(h,room,.01f,Boards,Boards,Boards);
    }
    if (detail<2) {
        const std::array<V3,4> walk{V3{6.95f,.05f,4.50f},{6.95f,1.55f,4.50f},{6.1f,2.46f,4.50f},{.32f,2.48f,4.48f}};
        rail(h,walk,.95f,2,1.3f,Galv,detail);
        door(h,{3.05f,1.69f,4.58f},{0,1,-.02f},{.72f,1.85f},Mat{0x8a4f2b,.6f},detail);
        door(h,{1.7f,2.41f,Sole+.12f},{0,1,.01f},{.76f,1.85f},worn,detail);
        lifeRing(h,{5.0f,2.40f,3.35f},{0,1,.01f},detail);
        lifeRing(h,{2.18f,1.05f,5.3f},{-1,0,0},detail);
        whip(h,{2.5f,1.5f,7.02f},3.2f,detail);
        vent(h,{8.0f,1.15f,Fore+.12f},.95f,worn,detail);
        if (!detail) for (float x:{5.9f,4.2f,1.2f}) { // Streaks under the scuppers of the upper deck.
            const float l=.5f+.5f*patchy({x,2},.8f);
            h.quad({x+.03f,2.425f,4.35f-l},{x-.03f,2.425f,4.35f-l},{x-.09f,2.405f,4.36f},{x+.07f,2.405f,4.36f},Rust);
        }
        // Floodlights over the deck, on the wheelhouse and on the gantry.
        floodlight(h,{1.82f,1.5f,6.78f},{-1,.1f,-.6f},detail);
        floodlight(h,{-9.35f,1.7f,6.10f},{1,0,-.8f},detail);
        floodlight(h,{6.78f,1.2f,6.89f},{1,.1f,-.6f},detail);
    }
    if (!detail) {
        // Ribs that stay the bulwark, with the pipe along them that everything is lashed to.
        std::vector<Sweep> pipeway;
        for (int i=0;i<17;++i) {
            const float x=-10.75f+1.02f*float(i),u=hull.station(x,1.9f);
            const V3 top=hull.rail(u),a=hull.inside(top,Sole,.13f),b=hull.inside(top,top.z-.04f,.13f);
            h.beam(a-V3{0,.10f,0},b-V3{0,.02f,0},.05f,.12f,Bone);
            const V3 c=hull.inside(top,Sole+.62f,.13f)-V3{0,.10f,0};
            pipeway.push_back({c,.022f,.022f});
        }
        sweep(h,pipeway,Galv,5,1);
        // Wipers on the panes ahead and a grab rail below them.
        const auto wiper=[&](std::size_t i,float s0,float s1) {
            const V3 n=unit(cross(foot[i+1]-foot[i],eave[i]-foot[i]));
            const auto on=[&](float s,float t,float up) {return lerp(lerp(foot[i],foot[i+1],s),lerp(eave[i],eave[i+1],s),t)+n*up;};
            h.box(on(s0,.90f,.04f),{.09f,.10f,.08f},Black);
            h.beam(on(s0,.89f,.07f),on(s1,.68f,.06f),.022f,.018f,Black);
            h.beam(on(s1-.05f,.82f,.042f),on(s1+.05f,.48f,.042f),.030f,.018f,Black);
        };
        wiper(0,.62f,.82f);
        wiper(1,.34f,.18f);
        pipe(h,{{6.40f,.10f,5.36f},{6.28f,.86f,5.36f},{5.68f,1.72f,5.36f},{3.6f,1.76f,5.36f}},.018f,Galv,6,1);
        // Seams of the plating, draught marks fore and aft, zincs under the counter.
        for (float x:{-8.0f,-5.8f,-2.2f,.6f,3.1f,6.8f}) decal(h,hull,Mat{tint(paint.color,.72f),.7f},{x,.27f},{x+.022f,.27f},{x+.022f,1.95f},{x,1.95f},1,7,.007f);
        for (int i=0;i<3;++i) {
            const std::string_view mark[]{"20","22","24"};
            nameHull(g,hull,-10.75f,.40f+.26f*float(i),mark[i],.13f,sign,.018f);
            nameHull(g,hull,10.35f+.10f*float(i),.46f+.30f*float(i),mark[i],.13f,sign,.018f);
        }
        for (float u:{.045f,.085f}) h.box(hull.point(u,.72f)-Up*.02f,{.42f,.16f,.09f},Mat{0xb9bdb8,.8f});
        h.box(hull.point(.40f,.80f)-Up*.01f,{.55f,.34f,.06f},Hollow); // Where the cooler drinks.
        for (int i=0;i<4;++i) h.box(hull.point(.40f,.80f)+V3{-.18f+.12f*float(i),0,-.045f},{.04f,.32f,.03f},Rust);
        // Chain from the windlass over the deck into the hawse pipe.
        const V3 from{9.44f,.40f,Fore+.72f},to{9.86f,1.42f,Fore+.42f};
        for (int i=0;i<11;++i) {
            const V3 p=lerp(from,to,float(i)/10)-Up*(.10f*std::sin(Pi*float(i)/10));
            h.torus(p,i%2 ? Up : unit(cross(to-from,Up)),.062f,.018f,Galv,8,4);
        }
        // Along the house: a conduit with its lamps, a locker with the fire hose, louvres of the engine casing.
        h.tube({5.85f,2.375f,4.16f},{.75f,2.41f,4.16f},.022f,Galv,6);
        for (float x:{5.0f,3.4f,2.4f}) {
            h.box({x,2.40f,4.10f},{.14f,.10f,.10f},Galv);
            h.box({x,2.425f,4.03f},{.10f,.08f,.05f},lit(0xffe0a8,2.2f));
        }
        block(h,{4.15f,2.44f,2.35f},{.56f,.16f,.66f},.02f,Mat{0xb3261c,.5f});
        h.torus({4.15f,2.525f,2.35f},{0,1,0},.19f,.035f,Bone,16,5);
        h.box({4.40f,2.53f,2.35f},{.03f,.03f,.12f},Galv);
        louvre(h,{.05f,.765f,3.75f},{0,1,0},{.74f,.62f},6,Bone);
    }
    // The gantry over the stern, and a gallows on each side with its door hung up.
    const float s0=-9.55f;
    h.beam({s0-.25f,2.88f,Sole},{s0,2.45f,6.05f},.34f,.26f,Mustard);
    h.beam({s0+1.75f,2.98f,Sole},{s0+.1f,2.52f,5.2f},.24f,.20f,Mustard);
    h.beam({s0,0,6.15f},{s0,2.55f,6.15f},.40f,.34f,Mustard);
    if (detail<2) {
        const std::array<V3,2> beam{V3{s0,.12f,6.32f},V3{s0,2.4f,6.32f}};
        rail(h,beam,.55f,0,1.1f,Mustard,detail,.022f);
        for (float y:{.95f,1.95f}) { // Blocks.
            h.tube({s0,y-.07f,5.68f},{s0,y+.07f,5.68f},.22f,Galv,detail ? 6 : 14);
            h.beam({s0,y,5.70f},{s0,y,6.0f},.10f,.16f,Rust);
        }
        // An otter board of planks and iron, with its chains.
        Geo at=h.local(V3{-10.3f,3.50f,2.75f},0,0,-.10f);
        block(at,{0,0,0},{1.9f,.12f,1.35f},.03f,Rust);
        if (!detail) {
            for (float z:{-.42f,0.f,.42f}) at.box({0,.075f,z},{1.84f,.05f,.34f},Boards);
            for (float x:{-.62f,.62f}) at.box({x,.115f,0},{.09f,.04f,1.34f},Galv);
            for (float x:{-.5f,.5f}) h.tube({-10.3f+x,3.42f,3.4f},{s0,2.52f,5.4f},.022f,Galv,4,false);
        }
        ladder(h,{s0-.22f,2.72f,Sole},{s0-.02f,2.36f,6.1f},{0,-1,0},Galv,detail);
    }
    mirrorBody(g,half);

    // The drum with the net wound on it, and the net that hangs up to the gantry.
    winch(g,{-7.0f,0,Sole},.98f,3.3f,Mustard,Net,detail);
    if (detail<2) {
        const int across=detail ? 5 : 15,down=detail ? 3 : 8;
        const auto hang=[&](float u,float v) {
            const V3 a=lerp(V3{-7.35f,-1.45f,Sole+1.85f},V3{-7.35f,1.45f,Sole+1.85f},u),b=lerp(V3{s0+.05f,-1.75f,5.72f},V3{s0+.05f,1.75f,5.72f},u);
            return lerp(a,b,v)-Up*(.95f*v*(1-v)*(1.2f+.35f*std::sin(9*u)))+V3{.12f*std::sin(13*u)*std::sin(Pi*v),0,0};
        };
        for (int i=0;i<=across;++i) for (int k=0;k<down;++k) {
            const float u=float(i)/float(across),a=float(k)/float(down),b=float(k+1)/float(down);
            g.tube(hang(u,a),hang(u,b),i%5 ? .012f : .024f,Net,3,false);
            if (i<across) g.tube(hang(u,b),hang(u+1.f/float(across),b),.012f,Net,3,false);
        }
        for (int i=0;i<(detail ? 4 : 9);++i) {
            const V3 p=hang((float(i)+.5f)/(detail ? 4.f : 9.f),.99f);
            g.ellipsoid(p-Up*.02f,{.13f,.13f,.13f},i%3 ? Float : Mat{0xd8d24a,.5f},detail ? 5 : 10,detail ? 3 : 6);
        }
    }
    // The mast behind the wheelhouse with its derrick.
    g.cone({1.25f,0,4.4f},{1.05f,0,12.0f},.16f,.07f,Mustard,detail>1 ? 4 : detail ? 6 : 12);
    g.cone({1.0f,0,5.6f},{-5.6f,0,8.6f},.11f,.06f,Mustard,detail>1 ? 4 : detail ? 5 : 10);
    propeller(out,{-10.4f,0,-1.42f},.82f,4,0,Bronze,detail);
    rudder(out,{-11.35f,0,-.52f},1.05f,1.95f,Red);
    if (detail<2) {
        g.tube({-8.9f,0,-1.42f},{-10.3f,0,-1.42f},.16f,Red,detail ? 5 : 10);
        extrude(g,{{-8.0f,-1.45f},{7.6f,-2.25f},{6.0f,-2.72f},{-9.2f,-2.74f},{-11.6f,-2.66f},{-11.6f,-2.52f},{-9.2f,-2.45f}},-.13f,.13f,Red);
    }
    if (detail>1) {
        g.box({.0f,0,5.4f},{1.2f,.9f,2.2f},worn);
        return;
    }
    for (V3 p:{V3{-5.5f,0,8.55f},V3{-2.2f,0,7.05f}}) g.tube(p,{1.08f,0,11.2f},.018f,Galv,detail ? 3 : 4,false);
    for (float s:{-1.f,1.f}) {
        g.tube({1.06f,0,11.4f},{.35f,s*2.45f,4.45f},.016f,Galv,detail ? 3 : 4,false);
        g.tube({1.06f,0,11.4f},{6.6f,s*1.5f,7.05f},.016f,Galv,detail ? 3 : 4,false);
    }
    g.tube({-5.45f,0,8.5f},{-4.9f,0,3.0f},.016f,Galv,3,false);
    g.torus({-4.9f,0,2.86f},{0,1,0},.13f,.035f,Rust,detail ? 6 : 12,4); // The hook she is named for.
    g.box({1.15f,0,9.0f},{.10f,2.0f,.08f},Mustard);
    radar(out,{1.45f,0,8.15f},1.6f,White,detail);
    g.beam({1.15f,0,8.1f},{1.75f,0,8.1f},.42f,.07f,Mustard);
    lamp(g,{1.05f,0,12.0f},Masthead,detail,.06f);
    lamp(g,{1.22f,0,10.4f},Starboard,detail,.07f); // Green over white: a trawler at work.
    lamp(g,{1.24f,0,9.75f},Masthead,detail,.07f);
    for (float y:{-.9f,.9f}) floodlight(g,{1.05f,y,8.88f},{-1,0,-1.1f},detail);
    dome(g,{4.6f,-.9f,7.06f},.30f,White,detail);
    searchlight(g,{6.3f,.7f,7.06f},detail);
    horns(g,{6.1f,-.6f,7.06f},detail);
    sideLights(g,{4.6f,2.04f,6.92f},detail);
    raft(g,{3.0f,0,7.02f},.5f*Pi,detail);
    // The funnel, sooty at the lip.
    block(g,{0.f,0,5.35f},{1.15f,.90f,1.95f},.10f,worn);
    block(g,{0.f,0,6.40f},{1.18f,.93f,.20f},.05f,Hollow);
    for (float y:{-.2f,.2f}) g.tube({-.05f,y,6.4f},{-.25f,y,6.95f},.10f,Rust,detail ? 5 : 10);
    if (!detail) for (float s:{-1.f,1.f}) words(g,{0,s*.462f,5.45f},{0,s,0},"R",.75f,sign);
    block(g,{.05f,0,2.9f},{1.1f,1.5f,3.4f},.06f,Bone);
    // Working deck: the trawl winch, the hatch to the hold, crates of fish under ice, ropes and buoys.
    winch(g,{-1.6f,0,Sole},.52f,1.7f,Galv,Mat{0x5a4a3a,.7f,.3f},detail);
    hatch(g,{-4.0f,0,Sole+.10f},{1.5f,1.5f},Mustard,detail);
    block(g,{-4.0f,0,Sole+.06f},{1.8f,1.8f,.16f},.02f,Rust);
    for (int i=0;i<(detail ? 5 : 11);++i) {
        const float x=-2.7f-.86f*float(i%4),z=Sole+.32f*float(i/4);
        const Geo at=g.local({x,-2.55f+.05f*float(i%3),z},.04f*float(i%3-1));
        Geo box=at;
        const Mat m=i%3==1 ? Mat{0xd8d9d2,.6f} : Crate;
        box.box({0,0,.02f},{.80f,.50f,.04f},m);
        for (float s:{-1.f,1.f}) {
            box.box({s*.385f,0,.15f},{.03f,.50f,.28f},m);
            box.box({0,s*.235f,.15f},{.74f,.03f,.28f},m);
        }
        box.box({0,0,.13f},{.73f,.43f,.18f},Ice);
        if (detail) continue;
        for (int k=0;k<6;++k) {
            const V3 p{-.28f+.11f*float(k),.03f*float(k%3-1),.235f};
            box.ellipsoid(p,{.042f,.17f,.030f},Fish,6,4);
            box.tri(p+V3{0,.16f,0},p+V3{.05f,.24f,.01f},p+V3{-.05f,.24f,.01f},Fish);
        }
    }
    for (int i=0;i<(detail ? 3 : 7);++i) {
        const V3 p{-8.9f+.36f*float(i%4),2.45f+.28f*float(i/4),Sole+.19f+.26f*float(i/4)};
        g.ellipsoid(p,{.19f,.19f,.19f},i%3==1 ? Mat{0xd8d24a,.5f} : Float,detail ? 6 : 12,detail ? 3 : 7);
    }
    coil(g,{-5.6f,2.6f,Sole},.36f,detail);
    coil(g,{-.6f,2.75f,Sole},.30f,detail);
    coil(g,{8.6f,-.6f,Fore+.16f},.34f,detail);
    hatch(g,{7.9f,0,Fore+.08f},{.8f,.8f},worn,detail);
    winch(g,{9.4f,0,Fore+.20f},.36f,.8f,Rust,Galv,detail);
    words(g,{-11.52f,0,1.55f},{-1,0,0},"RIMEHOOK",.42f,sign);
    words(g,{-11.44f,0,.98f},{-1,0,0},"PORT SABLE",.24f,sign);
    for (V3 p:{V3{-4.2f,0,Sole+.26f},{-8.6f,0,Sole}}) lightPool(g.local(p),3.0f,0xfff0cf,1.6f,detail ? 8 : 20);
    if (detail) return;
    // Inside the wheelhouse: a wooden wheel, two screens that glow, a mug and a chart.
    constexpr float wheelRadius=.27f;
    Crew pilot=skipperPose(false);
    pilot.hand[0].y=-wheelRadius;
    pilot.hand[1].y=wheelRadius;
    night::helmsman(out,{4.34f,0,Bridge+.02f},pilot,0);
    helmWheel(out,{4.86f,0,Bridge+1.12f},wheelRadius,Teak,0);
    console(g,{4.93f,0,Bridge},2.3f,4,Boards,0);
    chair(g,{3.55f,.75f,Bridge},Leather,0);
    block(g,{2.75f,-1.05f,Bridge+.45f},{.75f,.9f,.90f},.03f,Boards);
    g.box({2.75f,-1.05f,Bridge+.915f},{.62f,.72f,.012f},Mat{0xd8d2b4,.8f});
    g.tube({5.02f,-.98f,Bridge+.93f},{5.02f,-.98f,Bridge+1.04f},.042f,White,10);
    screen(g.local(pose({5.95f,-.45f,6.84f},Pi,-.35f)),{.40f,.24f},0);
    g.box({4.0f,0,6.86f},{.5f,.12f,.03f},lit(0xffe0a8,1.2f));
    traveller(g.local({-3.9f,-1.5f,Sole},2.2f),3,false);
    traveller(g.local({-2.6f,1.35f,Sole},-1.2f),44,false);
    // Two gulls that wait on the gantry.
    for (float y:{-1.3f,.4f}) {
        const V3 p{s0,y,7.00f};
        g.ellipsoid(p,{.19f,.085f,.09f},White,9,6);
        g.ellipsoid(p+V3{.15f,0,.11f},{.065f,.055f,.055f},White,8,5);
        g.cone(p+V3{.20f,0,.10f},p+V3{.29f,0,.08f},.018f,.004f,Float,5);
        for (float s:{-1.f,1.f}) {
            g.ellipsoid(p+V3{-.06f,s*.07f,.02f},{.18f,.03f,.06f},Mat{0x8f979c,.7f},7,4);
            g.tube(p+V3{.02f,s*.03f,-.13f},p+V3{.02f,s*.03f,-.05f},.008f,Float,3,false);
        }
    }
}

} // namespace night

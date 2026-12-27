#include "NSShipFittings.h"

namespace night {
using namespace ship;
namespace {

constexpr Mat Gun{0x1c1f21,.48f,.55f}, Brass=steel(0xb08a3e,.36f), Canvas{0x6f6a50,.92f};
constexpr float Bridge=2.98f;

Lines lines() {
    return {{{{-11.6f,0,-.52f},{-6.6f,0,-.78f},{-1.4f,0,-.95f},{4,0,-.98f},{8.8f,0,-.66f},{11.7f,0,.95f}}},
            {{{-11.6f,2.50f,-.22f},{-6.6f,2.70f,-.26f},{-1.4f,2.68f,-.16f},{4,2.18f,.16f},{8.8f,1.08f,.72f},{11.7f,.05f,1.30f}}},
            {{{-11.8f,2.78f,1.46f},{-6.6f,3.00f,1.50f},{-1.4f,3.12f,1.66f},{4,2.98f,1.98f},{8.9f,1.96f,2.42f},{12.6f,.10f,2.82f}}},
            .02f,.20f};
}

// Twin fifties in a ring that turns inside its tub.
void turret(Geo g,V3 p,float yaw,Mat tub,int detail) {
    const int n=detail==0 ? 22 : detail==1 ? 10 : 6;
    g.cone(p,p+Up*1.62f,.66f,.62f,tub,n,false);
    g.tube(p+Up*1.30f,p+Up*1.32f,.61f,Hollow,n);
    g.torus(p+Up*1.62f,Up,.62f,.045f,Gun,n,detail ? 3 : 5);
    if (detail>1) return;
    Geo at=g.local(p+Up*1.62f,yaw,.26f);
    for (float s:{-1.f,1.f}) {
        at.box({.18f,s*.17f,.30f},{.78f,.10f,.15f},Gun);
        at.tube({.55f,s*.17f,.32f},{1.12f,s*.17f,.32f},.045f,Gun,detail ? 4 : 8);
        at.tube({1.10f,s*.17f,.32f},{1.58f,s*.17f,.32f},.020f,Gun,detail ? 3 : 6);
        at.box({.12f,s*.33f,.26f},{.30f,.18f,.22f},Canvas);
        at.beam({-.05f,s*.40f,-.02f},{.12f,s*.17f,.24f},.05f,.05f,Gun);
        if (!detail) {
            at.tube({-.30f,s*.17f,.32f},{-.21f,s*.17f,.32f},.03f,Gun,6);
            for (int i=0;i<4;++i) at.torus({.66f+.12f*float(i),s*.17f,.32f},{1,0,0},.046f,.008f,Hollow,8,3);
        }
    }
    at.tube({.08f,0,-.30f},{.08f,0,.23f},.05f,Gun,detail ? 4 : 8);
    at.box({.08f,0,.22f},{.12f,.44f,.06f},Gun);
    at.torus({.60f,0,.48f},{1,0,0},.075f,.010f,Gun,detail ? 6 : 12,3);
    traveller(g.local(p+Up*.02f,yaw),unsigned(p.y>0 ? 5 : 8),detail>0);
}

// A torpedo tube on its saddles, trained outboard.
void tube(Geo g,V3 p,float yaw,Mat m,int detail) {
    Geo at=g.local(p,yaw);
    const int n=detail==0 ? 18 : detail==1 ? 8 : 5;
    at.tube({-2.9f,0,.46f},{2.9f,0,.46f},.30f,m,n);
    if (detail>1) return;
    at.ellipsoid({2.9f,0,.46f},{.22f,.295f,.295f},m,n,detail ? 4 : 8);
    at.cone({-2.9f,0,.46f},{-3.2f,0,.46f},.31f,.20f,m,n);
    for (float x:{-2.8f,-1.45f,0.f,1.45f,2.75f}) at.tube({x-.05f,0,.46f},{x+.05f,0,.46f},.33f,m,n);
    for (float x:{-1.9f,-.1f,1.8f}) extrude(at.local({x,0,0},.5f*Pi),{{-.30f,-.06f},{.30f,-.06f},{.22f,.30f},{-.22f,.30f}},-.05f,.05f,m);
    if (detail) return;
    at.tube({-.5f,0,.76f},{.3f,0,.76f},.07f,Gun,8);
    at.torus({-3.05f,0,.46f},{1,0,0},.17f,.02f,Brass,12,4);
    for (int i=0;i<8;++i) {
        const V2 d=dir(Tau*float(i)/8)*.26f;
        at.tube({2.98f,d.x,.46f+d.y},{3.06f,d.x,.46f+d.y},.018f,Gun,5);
    }
}

} // namespace

void elco(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh half;
    Geo h{half};
    const Lines hull=lines();
    // Everything above the water wears one coat, as it did in 1943, without a shine.
    const Mat coat{paint.color,.62f,.05f},dark{tint(paint.color,.66f),.70f,.04f},deck{tint(paint.color,.56f),.82f};
    const int nu=detail==0 ? 32 : detail==1 ? 13 : 6;
    shell(h,hull,{{.02f,Mat{0x5c231d,.72f}},{.10f,Mat{0x131517,.6f}},{9,coat}},nu,detail==0 ? 5 : detail==1 ? 2 : 1);
    loft(h,deck,nu,detail ? 1 : 3,[&](float u,float v) {const V3 p=hull.rail(u); return V3{p.x,p.y*(1-v),p.z+.10f*(1-(1-v)*(1-v))*sat(p.y)};});
    const auto on=[&](float x,float y) {const V3 p=hull.side(x,2.6f); const float v=1-std::abs(y)/std::max(.1f,p.y); return p.z+.10f*(1-(1-v)*(1-v))*sat(p.y);};
    if (detail<2) {
        const auto side=[&](float t,float v) {return hull.point(t,2*v);};
        strake(h,coat,detail ? 8 : 24,side,.99f,.0f,1,.075f,.07f);
        strake(h,coat,detail ? 6 : 20,side,.505f,.0f,.96f,.09f,.06f);
        strake(h,Mat{0x5c231d,.72f},detail ? 6 : 16,side,.27f,.0f,.86f,.06f,.05f);
        const float lift=detail ? .06f : .009f;
        const int k=detail ? 1 : 3;
        // Angular panels of a darker tone, a shark's grin at the bow and her number.
        decal(h,hull,dark,{-11.4f,.12f},{-8.2f,.12f},{-9.6f,1.38f},{-11.5f,1.38f},2*k,2*k,lift);
        decal(h,hull,dark,{-5.4f,.12f},{-.6f,.12f},{-2.6f,1.50f},{-4.2f,1.45f},2*k,2*k,lift);
        decal(h,hull,dark,{1.8f,.60f},{4.2f,.12f},{6.2f,1.95f},{4.4f,1.85f},2*k,2*k,lift);
        const V2 grin[]{{7.35f,1.18f},{8.7f,.84f},{10.1f,1.00f},{11.15f,1.42f}},lid[]{{7.35f,1.24f},{8.7f,1.42f},{10.1f,1.62f},{11.25f,1.82f}};
        const auto low=[&](float t) {const int i=std::min(2,int(t*3)); return lerp(grin[i],grin[i+1],t*3-float(i));};
        const auto high=[&](float t) {const int i=std::min(2,int(t*3)); return lerp(lid[i],lid[i+1],t*3-float(i));};
        for (int i=0;i<3;++i) {
            const float a=float(i)/3,b=float(i+1)/3;
            const V2 rim{0,.055f};
            decal(h,hull,Mat{0x101112,.6f},low(a)-rim,low(b)-rim,high(b)+rim,high(a)+rim,3,3,lift+.004f);
            decal(h,hull,Mat{0xa3201a,.55f},low(a),low(b),high(b),high(a),3,3,lift+.016f);
        }
        const int teeth=detail ? 5 : 9;
        for (int i=0;i<teeth;++i) {
            const float a=(float(i)+.25f)/float(teeth),b=a+.85f/float(teeth),m=.5f*(a+b);
            decal(h,hull,White,lerp(high(m),low(m),.46f),lerp(high(m),low(m),.45f)+V2{.02f,0},high(b),high(a),2,2,lift+.030f);
            if (b<.97f) decal(h,hull,White,low(a),low(b),lerp(low(m),high(m),.40f)+V2{.02f,0},lerp(low(m),high(m),.40f),2,2,lift+.030f);
        }
        decal(h,hull,White,{8.55f,1.72f},{9.1f,1.80f},{9.15f,2.08f},{8.65f,2.02f},1,1,lift+.012f);
        decal(h,hull,Mat{0x101112,.6f},{8.82f,1.80f},{9.02f,1.83f},{9.05f,1.99f},{8.86f,1.97f},1,1,lift+.020f);
        nameHull(g,hull,6.1f,1.42f,"PT 345",.62f,Mat{lettering(paint.color).color,.6f},detail ? .09f : .018f);
        // Cleats, chocks and stanchions with a single wire.
        for (float x:{-10.8f,-6.2f,-.4f,5.6f,10.2f}) cleat(h,{x,hull.side(x,2.6f).y-.18f,on(x,hull.side(x,2.6f).y-.18f)},0,detail);
        std::vector<V3> way;
        for (float x:{-11.5f,-9.f,-6.5f}) way.push_back({x,hull.side(x,2.6f).y-.10f,hull.side(x,2.6f).z});
        rail(h,way,.75f,1,1.3f,coat,detail,.014f);
        for (int i=0;i<3;++i) { // Exhausts through the transom, under their flaps.
            const V3 p{-11.72f,.62f+.72f*float(i),.42f+.02f*float(i)};
            h.tube(p+V3{.2f,0,0},p-V3{.26f,0,0},.13f,Gun,detail ? 5 : 12,false);
            h.tube(p-V3{.10f,0,0},p-V3{.11f,0,0},.125f,Hollow,detail ? 5 : 12);
        }
        h.box({-11.72f,0,1.36f},{.06f,5.4f,.10f},coat);
    }
    // The charthouse with its rounded front, the dayroom behind the bridge and the cockpit between them.
    const float base=1.62f;
    const std::array<V3,6> chart{V3{5.55f,0,base},{5.42f,.62f,base},{4.95f,1.12f,base},{4.2f,1.34f,base},{1.9f,1.40f,base},{1.9f,0,base}};
    const std::array<V3,6> top{V3{5.20f,0,3.30f},{5.08f,.58f,3.29f},{4.66f,1.02f,3.27f},{4.0f,1.22f,3.25f},{1.9f,1.30f,3.22f},{1.9f,0,3.34f}};
    prism(h,chart,top,coat,deck,coat);
    const std::array<V3,5> day{V3{-.20f,0,base-.1f},{-.20f,1.28f,base-.1f},{-5.3f,1.22f,base-.1f},{-5.5f,1.02f,base-.1f},{-5.5f,0,base-.1f}};
    const std::array<V3,5> lid{V3{-.20f,0,2.95f},{-.20f,1.14f,2.88f},{-5.1f,1.08f,2.80f},{-5.3f,.9f,2.78f},{-5.3f,0,2.86f}};
    prism(h,day,lid,coat,deck,coat);
    // The cockpit: a coaming with a flat windscreen on its front and a rounded lip.
    const std::array<V3,5> tub{V3{2.55f,0,base+.2f},{2.45f,1.05f,base+.2f},{2.0f,1.46f,base+.2f},{-.35f,1.50f,base},{-.35f,.62f,base}};
    std::array<V3,5> lip{V3{2.50f,0,3.92f},{2.40f,1.02f,3.92f},{1.95f,1.40f,3.92f},{-.35f,1.44f,3.72f},{-.35f,.62f,3.72f}};
    for (std::size_t i=0;i+1<tub.size();++i) {
        h.quad(tub[i],tub[i+1],lip[i+1],lip[i],coat);
        const auto in=[](V3 p,float z) {return V3{p.x-.06f*sat(p.x),std::max(0.f,p.y-(p.y>.7f ? .07f : 0.f)),z};};
        const V3 a=in(lip[i],Bridge),b=in(lip[i+1],Bridge),c=in(lip[i+1],lip[i+1].z),d=in(lip[i],lip[i].z);
        if (i<3) h.quad(b,a,d,c,dark);
        else h.quad(b,a,d,c,coat);
        h.quad(lip[i],lip[i+1],c,d,Gun);
        const V3 e{a.x,0,Bridge},f{b.x,0,Bridge};
        h.quad(e,a,b,f,deck);
    }
    if (detail<2) {
        const Mat pane=detail ? glass(0x24343c,.3f) : clear(50);
        const V3 a{2.47f,.03f,3.95f},b{2.38f,1.0f,3.95f},c{1.97f,1.38f,3.95f};
        for (auto [p,q]:{std::pair{a,b},std::pair{b,c}}) {
            const V3 up{-.10f,0,.42f};
            h.quad(p,q,q+up,p+up,pane);
            h.quad(q,p,p+up,q+up,pane);
            for (V3 k:{p,q}) h.tube(k-Up*.04f,k+up,.018f,Gun,detail ? 3 : 5);
            h.tube(p+up,q+up,.018f,Gun,detail ? 3 : 5);
        }
        for (float x:{4.5f,3.6f,2.7f}) porthole(h,{x,lerp(1.40f,1.22f,.55f)+.012f-.03f*sat(x-3.9f),2.55f},{x>4 ? .25f : 0.f,1,.08f},.13f,detail,false);
        for (float x:{-1.2f,-2.5f,-3.8f}) porthole(h,{x,1.188f,2.35f},{0,1,.10f},.13f,detail,false);
        vent(h,{4.1f,.85f,3.25f},.62f,coat,detail);
        vent(h,{-6.9f,1.55f,on(-6.9f,1.55f)},.72f,coat,detail);
        vent(h,{-9.4f,1.45f,on(-9.4f,1.45f)},.66f,coat,detail);
    }
    if (!detail) {
        // Depth charges on the quarter, in racks that let them roll over the side.
        for (float x:{-9.45f,-10.25f}) {
            const float y=2.16f,z=on(x,y);
            const V3 c{x,y,z+.33f};
            h.tube(c-V3{.33f,0,0},c+V3{.33f,0,0},.215f,dark,16);
            for (float s:{-1.f,1.f}) {
                h.torus(c+V3{s*.30f,0,0},{1,0,0},.215f,.016f,coat,16,4);
                h.tube(c+V3{s*.33f,0,0},c+V3{s*.345f,0,0},.10f,s>0 ? Brass : Gun,12);
                h.beam({x+s*.22f,y-.32f,z+.16f},{x+s*.22f,y+.36f,z+.05f},.05f,.06f,coat);
                h.beam({x+s*.22f,y-.30f,z-.02f},{x+s*.22f,y-.30f,z+.36f},.05f,.05f,coat);
                h.beam({x+s*.22f,y+.33f,z-.06f},{x+s*.22f,y+.33f,z+.24f},.05f,.05f,coat);
            }
            for (float a:{.35f*Pi,.62f*Pi}) h.beam(c+V3{-.25f,.222f*std::cos(a),.222f*std::sin(a)},c+V3{.25f,.222f*std::cos(a),.222f*std::sin(a)},.03f,.012f,Black);
        }
        // Lockers for the rounds that must lie ready.
        const auto locker=[&](V3 p,V3 size) {
            block(h,p,size,.02f,coat);
            h.box(p+V3{0,0,.5f*size.z-.05f},{size.x+.016f,size.y+.016f,.018f},dark);
            for (float d:{-.3f,.3f}) h.box(p+V3{d*size.x,.5f*size.y+.012f,.5f*size.z-.07f},{.05f,.03f,.09f},Gun);
        };
        locker({-6.25f,1.24f,on(-6.25f,1.24f)+.20f},{.64f,.40f,.46f});
        locker({-2.55f,.66f,3.04f},{.62f,.44f,.34f});
        // Handrails along the charthouse and the dayroom, treads of sanded paint on the deck.
        for (auto [a,b,y,z]:{std::tuple{4.05f,2.0f,1.335f,2.92f},std::tuple{-.6f,-4.9f,1.215f,2.66f}}) {
            h.tube({a,y,z},{b,y,z},.016f,coat,6);
            for (int i=0;i<4;++i) {const float x=lerp(a-.05f,b+.05f,float(i)/3); h.tube({x,y-.13f,z},{x,y,z},.012f,coat,5,false);}
        }
        const auto tread=[&](float x0,float x1,float y0,float y1) {
            const auto at=[&](float x,float y) {return V3{x,y,on(x,y)+.014f};};
            h.quad(at(x1,y0),at(x0,y0),at(x0,y1),at(x1,y1),Grip);
        };
        for (int i=0;i<5;++i) tread(-6.75f-.62f*float(i),-6.33f-.62f*float(i),1.52f,1.86f);
        for (int i=0;i<4;++i) tread(5.95f+.62f*float(i),6.37f+.62f*float(i),.95f,1.28f);
        for (float x:{-8.0f,5.75f,7.2f}) h.tube({x,.62f,on(x,.62f)-.02f},{x,.62f,on(x,.62f)+.012f},.075f,Brass,12); // Prisms and fillers.
        // Flaps and their rod over the exhausts, scoops for the coolers and zincs beside the shafts.
        h.tube({-11.86f,.45f,.66f},{-11.86f,2.25f,.72f},.018f,Gun,6);
        for (int i=0;i<3;++i) {
            const V3 p{-11.72f,.62f+.72f*float(i),.42f+.02f*float(i)};
            h.beam(p+V3{-.14f,0,.12f},p+V3{-.14f,0,.25f},.05f,.03f,Gun);
            h.torus(p-V3{.24f,0,0},{1,0,0},.132f,.014f,Gun,12,4);
            const V3 keel=hull.point(.30f+.05f*float(i),.45f);
            h.box(keel-Up*.02f,{.34f,.13f,.08f},Bronze);
            h.box(hull.point(.10f,.30f+.2f*float(i))-Up*.015f,{.30f,.09f,.06f},Mat{0xb9bdb8,.8f});
        }
        // Braces of the windscreen.
        for (float y:{.52f,1.36f}) h.tube({y>1 ? 1.87f : 2.30f,y,4.34f},{y>1 ? 1.70f : 2.10f,y,3.93f},.010f,Gun,5);
    }
    // Four tubes, angled out so that a torpedo clears the deck.
    tube(h,{4.7f,1.92f,1.98f},.12f,coat,detail);
    tube(h,{-4.6f,2.28f,1.62f},.10f,coat,detail);
    mirrorBody(g,half);
    // Starboard forward, port aft, so that each covers the other's blind side.
    turret(g,{-1.15f,1.02f,2.42f},.25f,coat,detail);
    turret(g,{-3.9f,-.95f,2.36f},Pi-.5f,coat,detail);
    for (float y:{-1.35f,0.f,1.35f}) {
        if (detail<2) {
            g.tube({-8.4f,y,-.70f},{-10.6f,y,-1.05f},.05f,Bronze,detail ? 4 : 8);
            g.beam({-10.3f,y,-.5f},{-10.35f,y,-1.0f},.05f,.12f,Bronze);
        }
        propeller(out,{-10.66f,y,-1.06f},.36f,3,y<0 ? -1.f : 1.f,Bronze,detail);
        rudder(out,{-11.25f,y,-.42f},.52f,.82f,Bronze,y<0 ? -1.f : 1.f);
    }
    // The mast, stepped behind the bridge, with the radar in its drum.
    g.cone({-.55f,-.35f,2.9f},{-.75f,-.35f,7.35f},.075f,.05f,coat,detail>1 ? 4 : detail ? 5 : 10);
    if (detail<2) for (float s:{-1.f,1.f}) g.tube({-1.75f,-.35f+s*.55f,2.9f},{-.70f,-.35f,5.6f},.035f,coat,detail ? 3 : 6);
    g.tube({-.75f,-.35f,7.35f},{-.75f,-.35f,7.92f},.40f,White,detail>1 ? 6 : detail ? 9 : 20);
    g.ellipsoid({-.75f,-.35f,7.92f},{.40f,.40f,.24f},White,detail>1 ? 6 : detail ? 9 : 20,detail ? 4 : 8);
    if (detail>1) return;
    g.tube({-.70f,-1.25f,6.35f},{-.70f,.55f,6.35f},.028f,coat,detail ? 3 : 6);
    if (!detail) {
        // Rungs up the mast, halyards from the yard and the whip that reaches the other squadrons.
        for (int i=0;i<10;++i) {
            const float t=.12f+.078f*float(i);
            const V3 p=lerp(V3{-.55f,-.35f,2.9f},V3{-.75f,-.35f,7.35f},t);
            g.tube(p-V3{0,.17f,0},p+V3{0,.17f,0},.012f,Gun,5);
        }
        for (float y:{-1.18f,-.98f,.46f}) g.tube({-.70f,y,6.35f},{-.40f,y>0 ? .70f : y,3.74f},.006f,Rope,3,false);
        for (float y:{-1.1f,.4f}) g.tube({-.70f,y,6.30f},{-.70f,y,6.24f},.035f,Gun,8);
        g.box({-.72f,-.35f,6.35f},{.12f,.16f,.10f},Gun);
        g.torus({-.75f,-.35f,7.40f},Up,.40f,.022f,coat,20,4);
    }
    lamp(g,{-.65f,-.35f,6.95f},Masthead,detail,.05f);
    for (float y:{-1.2f,.5f}) whip(g,{-.70f,y,6.36f},1.5f,detail);
    flag(g,{-.95f,-.35f,4.4f},1.8f,{1.15f,.68f},Mat{0x27406f,.7f},detail);
    searchlight(g,{1.3f,-1.39f,3.85f},detail);
    sideLights(g,{2.05f,1.52f,3.62f},detail);
    // The Oerlikon aft with its shield and drum, the smoke generator and the engine room hatches.
    {
        const V3 p{-8.6f,0,on(-8.6f,0)};
        g.cone(p,p+Up*1.12f,.30f,.12f,coat,detail ? 6 : 14);
        g.tube(p,p+Up*.05f,.62f,coat,detail ? 8 : 20);
        Geo at=g.local(p+Up*1.18f,Pi,.20f);
        at.box({.05f,0,0},{1.05f,.13f,.17f},Gun);
        at.cone({.55f,0,.02f},{1.95f,0,.02f},.045f,.026f,Gun,detail ? 4 : 8);
        at.tube({.05f,-.15f,.20f},{.05f,.15f,.20f},.17f,Gun,detail ? 6 : 14);
        for (float s:{-1.f,1.f}) {
            at.box({.42f,s*.36f,.14f},{.03f,.46f,.84f},coat);
            at.beam({-.45f,s*.05f,0},{-.72f,s*.17f,-.02f},.04f,.05f,Gun);
        }
        if (!detail) {
            at.torus({.05f,.155f,.20f},{0,1,0},.10f,.012f,Brass,12,3);
            at.box({.34f,0,.13f},{.02f,.06f,.06f},Brass);
        }
    }
    g.tube({-11.1f,1.35f,1.95f},{-11.1f,2.25f,1.95f},.22f,Mat{0xb9bdb8,.5f},detail ? 6 : 14);
    g.cone({-11.1f,1.35f,1.95f},{-11.25f,1.0f,1.80f},.06f,.03f,Gun,detail ? 4 : 8);
    for (float d:{-.25f,.25f}) g.box({-11.1f,1.8f+d,1.66f},{.40f,.08f,.18f},coat);
    hatch(g,{-6.7f,0,on(-6.7f,0)-.01f},{1.5f,1.5f},coat,detail);
    hatch(g,{6.7f,0,on(6.7f,0)-.01f},{.75f,.75f},coat,detail);
    hatch(g,{-10.2f,0,on(-10.2f,0)-.01f},{.7f,.7f},coat,detail);
    // A float of balsa on the foredeck, the anchor and the towing post.
    {
        const V3 c{8.15f,0,on(8.1f,0)+.12f};
        const int n=detail ? 8 : 24;
        for (int i=0;i<n;++i) {
            const auto at=[&](int k) {const V2 d=dir(Tau*float(k%n)/float(n)); return c+V3{.80f*d.x,.50f*d.y,0};};
            g.tube(at(i),at(i+1),i*4%n<n/4 ? .124f : .115f,i*4%n<n/4 ? Canvas : dark,detail ? 4 : 7,false);
        }
        if (!detail) for (int i=-3;i<=3;++i) g.beam(c+V3{.20f*float(i),-.42f,-.06f},c+V3{.20f*float(i),.42f,-.06f},.05f,.03f,Teak);
    }
    g.tube({9.9f,0,2.5f},{9.9f,0,3.0f},.10f,coat,detail ? 5 : 12);
    if (!detail) {
        g.tube({9.9f,-.18f,2.88f},{9.9f,.18f,2.88f},.03f,Gun,6);
        g.beam({10.4f,.22f,2.70f},{11.2f,.16f,2.80f},.06f,.06f,Gun);
        g.beam({11.15f,-.08f,2.80f},{11.2f,.38f,2.80f},.08f,.05f,Gun);
        coil(g,{9.3f,-.55f,on(9.3f,.5f)-.03f},.26f,0);
        coil(g,{-7.7f,1.9f,on(-7.7f,1.9f)-.02f},.28f,0);
        lifeRing(g,{-.33f,1.0f,3.36f},{-1,0,0},0);
        g.tube({12.42f,0,2.82f},{12.38f,0,3.75f},.018f,coat,6); // The jackstaff.
    }
    if (detail) return;
    // The bridge: dash with dials, wheel, throttles and a chart board. A second man keeps the lookout.
    extrude(g,{{1.94f,Bridge},{1.90f,3.72f},{2.10f,3.90f},{2.33f,3.89f},{2.33f,Bridge}},-.94f,.94f,dark);
    const V3 face=unit(V3{-.20f,0,.22f});
    for (int i=0;i<6;++i) {
        const V3 c{2.01f,-.82f+.24f*float(i),3.82f};
        g.tube(c,c+face*.022f,.082f,Black,14);
        g.tube(c+face*.022f,c+face*.026f,.068f,Mat{0xf2e6c0,.4f,0,.5f},14);
        g.torus(c+face*.024f,face,.074f,.008f,Brass,14,4);
        for (int k=0;k<7;++k) {
            const V2 d=dir(Pi*(-.2f+1.4f*float(k)/6));
            const V3 high=unit(cross(face,V3{0,1,0}));
            g.tube(c+face*.028f+V3{0,.054f*d.x,0}+high*(-.054f*d.y),c+face*.032f+V3{0,.054f*d.x,0}+high*(-.054f*d.y),.005f,Black,4);
        }
        g.beam(c+face*.034f,c+face*.034f+V3{.03f*std::sin(float(i)*1.7f),.045f*std::cos(float(i)*1.7f),.02f},.008f,.006f,lit(0xff5a2a,1));
    }
    for (int i=0;i<3;++i) {
        const V3 p{1.93f,.92f+.0f,3.60f+.05f*float(i)};
        g.beam(p-V3{0,.0f,0},p+V3{-.16f,.03f*float(i-1),.06f},.014f,.020f,Brass);
        g.ellipsoid(p+V3{-.17f,.03f*float(i-1),.065f},{.024f,.024f,.024f},Mat{0x8d1d18,.4f},8,4);
    }
    helmsman(out,{1.34f,.55f,Bridge},0);
    helmWheel(out,{1.86f,.55f,Bridge+1.10f},.21f,Teak,0);
    // The compass before her wheel, a voice pipe and the switches for smoke, engines and tubes.
    g.cone({2.19f,.55f,3.88f},{2.19f,.55f,4.0f},.115f,.10f,Brass,16);
    g.tube({2.19f,.55f,4.0f},{2.19f,.55f,4.006f},.088f,Mat{0x101418,.4f},16);
    for (int k=0;k<8;++k) {const V2 d=dir(Tau*float(k)/8); g.beam({2.19f+.05f*d.x,.55f+.05f*d.y,4.012f},{2.19f+.08f*d.x,.55f+.08f*d.y,4.012f},.010f,.006f,lit(k ? 0xffd9a0 : 0xff5a2a,1.1f));}
    g.torus({2.19f,.55f,4.008f},Up,.095f,.010f,Brass,16,5);
    pipe(g,{{2.22f,.12f,3.86f},{2.22f,.12f,4.04f},{2.10f,.12f,4.10f}},.022f,Brass,8,3);
    g.cone({2.12f,.12f,4.09f},{2.03f,.12f,4.13f},.024f,.052f,Brass,12,false);
    for (int k=0;k<6;++k) {
        const V3 p{1.925f,-.20f-.09f*float(k),3.52f};
        g.box(p,{.03f,.06f,.09f},Black);
        g.beam(p,p+V3{-.045f,0,k%2 ? .03f : -.03f},.012f,.012f,Brass);
    }
    g.local(pose({1.72f,-.55f,3.62f},Pi,.95f)).box({},{.03f,.60f,.42f},Canvas);
    traveller(g.local({.65f,-.85f,Bridge},.3f),29,false);
}

} // namespace night

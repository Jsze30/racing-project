#include "NSShipFittings.h"

namespace night {
using namespace ship;
namespace {

constexpr Mat Carbon{0x14181a,.34f,.35f}, Ash{0x8f8577,.7f}, Hideaway{0xd9d2c4,.7f}, Sofa{0xc7bfae,.85f};
constexpr float Sole=1.50f, Salon=2.62f; // The after deck and the floor behind the glass.

// Flat facets meet at a knuckle low on the side, and above it the topsides lean in to the deck.
Lines lines() {
    return {{{{-17.0f,0,-.70f},{-9,0,-.98f},{0,0,-1.10f},{8,0,-1.10f},{14.2f,0,-.95f},{17.9f,0,-.55f}}},
            {{{-17.0f,3.45f,-.12f},{-9,3.66f,-.14f},{0,3.50f,-.06f},{8,2.42f,.10f},{14.2f,.92f,.26f},{18.05f,.03f,.40f}}},
            {{{-17.2f,3.96f,1.22f},{-9,4.09f,1.30f},{0,4.05f,1.42f},{8,3.22f,1.62f},{14.4f,1.46f,1.86f},{18.3f,.04f,2.05f}}}};
}
Line edge() {
    return {{{-17.4f,3.72f,2.00f},{-9,3.82f,2.14f},{0,3.72f,2.34f},{8,2.86f,2.60f},{14.6f,1.20f,2.80f},{18.6f,.03f,2.94f}}};
}

} // namespace

void wally(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh half;
    Geo h{half};
    const Lines hull=lines();
    const Line top=edge();
    const int nu=detail==0 ? 30 : detail==1 ? 12 : 5;
    const auto deckLine=[&](float u,float in) {const V3 p=top(u); return V3{p.x,std::max(0.f,p.y-in),p.z};};
    shell(h,hull,{{.05f,Mat{0x101314,.6f}},{.10f,Bright},{9,paint}},nu,detail==0 ? 4 : detail==1 ? 2 : 1);
    loft(h,paint,nu,1,[&](float u,float v) {return lerp(hull.rail(u),top(u),v);});
    loft(h,paint,1,1,[&](float s,float v) {const V3 p=lerp(hull.rail(1),top(1),v); return V3{p.x,p.y*(1-s),p.z};});
    if (detail<2) loft(h,Black,nu,1,[&](float u,float v) { // The shadow line along the knuckle.
        return lerp(hull.rail(u),top(u),v*.035f)+V3{0,.012f+.02f*float(detail),0};
    });
    // The foredeck is one flush plane of teak inside a margin of paint, folded once along the middle.
    const float mid=.402f; // Where the house begins.
    const auto crown=[&](float u) {const V3 p=top(u); return V3{p.x,0,p.z+.045f*p.y};};
    loft(h,paint,nu,1,[&](float u,float v) {const float s=lerp(mid,1.f,u); return lerp(deckLine(s,0),lerp(crown(s),top(s),std::max(0.f,1-.42f/std::max(.03f,top(s).y))),v);});
    loft(h,Teak,nu,1,[&](float u,float v) {const float s=lerp(mid,.965f,u); return lerp(lerp(crown(s),top(s),std::max(0.f,1-.42f/std::max(.03f,top(s).y))),crown(s),v);});
    loft(h,Teak,2,1,[&](float u,float v) {const float s=lerp(.965f,1.f,u); return lerp(lerp(crown(s),top(s),std::max(0.f,1-.42f/std::max(.03f,top(s).y))),crown(s),v);});
    // The after deck lies low between bulwarks that fold inward in one sharp facet.
    const auto fold=[&](float u) {const V3 p=top(u); return V3{p.x,p.y-.46f,p.z-.10f};};
    loft(h,paint,detail ? 5 : 12,1,[&](float u,float v) {const float s=u*mid; return lerp(top(s),fold(s),v);});
    loft(h,Carbon,detail ? 5 : 12,1,[&](float u,float v) {const float s=u*mid; const V3 p=fold(s); return V3{p.x,p.y+.10f*v,lerp(p.z,Sole,v)};});
    loft(h,Teak,detail ? 5 : 12,1,[&](float u,float v) {const float s=u*mid; const V3 p=fold(s); return V3{p.x,(p.y+.10f)*(1-v),Sole};});
    const V3 end=fold(mid),heel=hull.rail(0),horn=top(0),bend=fold(0),low=lerp(heel,horn,(Sole-heel.z)/(horn.z-heel.z));
    h.quad(heel,{heel.x,0,heel.z},{bend.x,0,Sole},low,paint);
    h.quad(low,{bend.x,bend.y+.10f,Sole},bend,horn,paint);
    h.quad({end.x,end.y+.10f,Sole},{end.x,0,Sole},{end.x,0,end.z+.35f},{end.x,end.y+.10f,end.z+.10f},Carbon);
    if (!detail) {
        // Seams between the planks, straight fore and aft.
        for (float y=.14f;y<3.4f;y+=.14f) {
            float x0=-17.35f,x1=end.x-.02f;
            while (x0<x1 && fold(hull.station(x0,1.2f)).y+.06f<y) x0+=.4f;
            h.quad({x0,y-.006f,Sole+.008f},{x1,y-.006f,Sole+.008f},{x1,y+.006f,Sole+.008f},{x0,y+.006f,Sole+.008f},Caulk);
            if (y>2.6f) continue;
            float u=.99f;
            while (top(u).y-.46f<y) u-=.01f;
            constexpr int steps=6;
            const auto on=[&](float s,float w) {const V3 a=crown(s),b=top(s); const float q=(w)/std::max(.05f,b.y); return lerp(a,b,q)+Up*.008f;};
            for (int i=0;i<steps;++i) {
                const float a=lerp(mid,u,float(i)/steps),b=lerp(mid,u,float(i+1)/steps);
                h.quad(on(a,y-.006f),on(b,y-.006f),on(b,y+.006f),on(a,y+.006f),Caulk);
            }
        }
    }

    // The glass wedge. Three facets rise from the foredeck to a roof that is itself a blade.
    const auto on=[&](float x) {return top(hull.station(x,1.4f)).z-.02f;};
    const std::array<V3,6> foot{V3{9.7f,0,on(9.7f)+.02f},{8.3f,1.35f,on(8.3f)+.02f},{2.2f,2.62f,on(2.2f)},{-5.9f,2.86f,on(-5.9f)-.3f},{-6.9f,2.1f,Sole},{-6.9f,0,Sole}};
    const std::array<V3,6> eave{V3{1.55f,0,5.22f},{1.35f,.92f,5.18f},{.35f,1.72f,5.06f},{-5.5f,2.10f,4.72f},{-6.3f,1.62f,4.68f},{-6.3f,0,4.68f}};
    Mat smoked=glass(0x0d1518,.5f);
    smoked.shelter=178;
    const std::array<Side,5> panes{Side{{{.03f,.95f}},{.03f,.97f}},{{{.05f,.95f}},{.03f,.97f}},{{{.03f,.32f},{.345f,.655f},{.68f,.97f}},{.05f,.95f}},{{{.08f,.92f}},{.10f,.95f}},{{{.03f,.92f}},{.06f,.95f}}};
    house(h,foot,eave,panes,Carbon,Carbon,detail,.06f,smoked);
    std::array<V3,6> lid=eave;
    for (V3& p:lid) p.z+=.07f;
    prism(h,eave,lid,Carbon,paint,detail ? Carbon : Hideaway);
    // Intakes for the turbines: a tall mouth on either shoulder that runs out flat towards the stern.
    const auto scoop=[&](Geo to) {
        const std::array<V3,4> a{V3{-3.2f,3.02f,2.0f},{-3.2f,3.52f,2.0f},{-3.9f,3.42f,3.75f},{-3.9f,2.72f,3.75f}};
        const std::array<V3,4> b{V3{-9.6f,3.02f,1.95f},{-9.6f,3.36f,1.95f},{-9.6f,3.34f,2.18f},{-9.6f,3.02f,2.18f}};
        for (std::size_t i=1;i<4;++i) to.quad(a[i],b[i],b[(i+1)%4],a[(i+1)%4],i==2 ? paint : Carbon);
        to.quad(b[1],b[0],b[3],b[2],Carbon);
        // The mouth with its lip and the grille deep inside.
        const auto in=[&](std::size_t i) {const V3 c=(a[0]+a[1]+a[2]+a[3])*.25f; return lerp(a[i],c,.14f);};
        for (std::size_t i=0;i<4;++i) {
            const std::size_t k=(i+1)%4;
            to.quad(a[i],a[k],in(k),in(i),Carbon);
            if (detail<2) to.quad(in(i),in(k),in(k)-V3{.36f,0,0},in(i)-V3{.36f,0,0},Hollow);
        }
        const V3 back=detail<2 ? V3{-.36f,0,0} : V3{};
        to.quad(in(0)+back,in(1)+back,in(2)+back,in(3)+back,Hollow);
        if (!detail) for (int i=1;i<7;++i) to.beam(lerp(in(0),in(3),float(i)/7)-V3{.16f,0,0},lerp(in(1),in(2),float(i)/7)-V3{.16f,0,0},.10f,.018f,Bright);
    };
    scoop(h);
    // The stern: three big exhausts over the jets, a platform and steps down to it.
    const V3 rear=hull.rail(0);
    slab(h,std::array<V3,4>{V3{rear.x+.05f,0,.34f},{rear.x+.05f,3.3f,.34f},{rear.x-.18f,3.3f,.34f},{rear.x-.18f,0,.34f}},.10f,Carbon,Teak,Carbon);
    if (detail<2) {
        for (float y:{0.f,2.35f}) {
            const float w=y>0 ? .62f : .62f;
            h.box({rear.x-.02f,y>0 ? y : .5f*w,.98f},{.10f,y>0 ? 2*w : w,.46f},Bright);
            h.box({rear.x-.05f,y>0 ? y : .5f*(w-.05f),.98f},{.10f,y>0 ? 2*w-.10f : w-.05f,.36f},Hollow);
            if (!detail) for (float x:{-.3f,.0f,.3f}) if (y>0 || x>0) h.box({rear.x-.08f,y+x,.98f},{.09f,.02f,.35f},steel(0x6a5f55,.5f));
        }
        cleat(h,{-16.2f,3.45f,1.90f},0,detail);
        cleat(h,{15.2f,.75f,2.86f},.35f,detail);
        if (!detail) {
            // Slots for the lines, a strip of light under the fold and the hatches flush in the foredeck.
            for (float x:{-13.f,-9.f}) h.box({x,3.30f,Sole+.02f},{1.6f,.05f,.012f},lit(0xffd7a0,1.6f));
            const auto slot=[&](float x,float y,V2 size) {
                const float s=hull.station(x,1.4f);
                const V3 p=lerp(crown(s),top(s),y/top(s).y)+Up*.012f;
                block(h,p,{size.x,size.y,.03f},.01f,glass(0x0d1518,.5f));
            };
            slot(11.6f,.52f,{.8f,.62f});
            slot(13.2f,.40f,{.7f,.44f});
            nameHull(g,hull,-13.6f,.62f,"WALLY",.44f,Bright);
            nameHull(g,hull,13.2f,1.18f,"PS 0118",.17f,Bright);
            // Long raked panes in the topsides, one for each cabin, each in a thin bright frame.
            for (float x:{-3.6f,-.4f,2.8f,6.0f}) {
                const float z=.74f+.012f*(x+4);
                decal(h,hull,Bright,{x-.04f,z-.035f},{x+2.20f,z-.035f},{x+2.62f,z+.385f},{x+.38f,z+.385f},6,1,.010f);
                decal(h,hull,glass(0x0d1518,.55f),{x+.02f,z},{x+2.18f,z},{x+2.53f,z+.35f},{x+.37f,z+.35f},6,1,.020f);
            }
            // The boarding gate in the bulwark, fairleads, and the garage door for the tender in the quarter.
            const auto side=[&](float x,float v) {const float u=hull.station(x,1.3f); return lerp(hull.rail(u),top(u),v);};
            for (float x:{-11.4f,-10.2f}) h.beam(side(x,.07f)+V3{0,.006f,.002f},side(x,.97f)+V3{0,.006f,.002f},.022f,.012f,Black);
            for (float x:{-10.35f,-11.25f}) h.beam(side(x,.42f)+V3{-.05f,.012f,0},side(x,.42f)+V3{.05f,.012f,0},.030f,.05f,Bright);
            for (float x:{-15.6f,14.9f}) {
                const V3 a=side(x-.17f,.62f),b=side(x+.17f,.62f);
                h.beam(a+V3{0,.006f,0},b+V3{0,.006f,0},.05f,.13f,Bright);
                h.beam(lerp(a,b,.10f)+V3{0,.018f,.002f},lerp(a,b,.90f)+V3{0,.018f,.002f},.05f,.075f,Hollow);
            }
            for (int i=0;i<4;++i) { // Outlets just above the boot, stained steel.
                const V3 p=hull.side(-8.f+.34f*float(i),.42f);
                h.tube(p-V3{0,.02f,0},p+V3{0,.022f,0},.050f,Bright,12);
                h.tube(p+V3{0,.022f,0},p+V3{0,.030f,0},.034f,Hollow,10);
            }
            // Rails that throw the spray down, and the tunnel of the bow thruster.
            for (float t:{.34f,.68f}) {
                std::vector<Sweep> spray;
                for (int i=0;i<=18;++i) {const float u=lerp(.01f,.90f,float(i)/18),k=smooth(1,.8f,float(i)/18); spray.push_back({hull.point(u,t)-Up*.012f,.075f*k+.01f,.030f*k+.006f});}
                sweep(h,spray,Mat{0x101314,.6f},4,1,.5f);
            }
            for (float r:{.27f,.22f}) {
                const V3 p=hull.point(hull.station(13.6f,.3f),.72f),aim=unit(V3{0,1,-.35f});
                h.tube(p-aim*.05f,p+aim*(.018f+.10f*(.27f-r)),r,r>.25f ? Bright : Hollow,20);
            }
            for (int i=-1;i<2;++i) {const V3 p=hull.point(hull.station(13.6f,.3f),.72f)+unit(V3{0,1,-.35f})*.032f; h.beam(p+V3{.07f*float(i),-.07f,-.19f},p+V3{.07f*float(i),.07f,.19f},.018f,.018f,Bright);}
            // Foredeck: flush hatches of the anchor and sail lockers with their pulls, and the two capstans.
            const auto seat=[&](float x,float y) {const float s=hull.station(x,1.4f); return lerp(crown(s),top(s),y/std::max(.05f,top(s).y))+Up*.010f;};
            for (float x:{14.35f,16.0f}) h.beam(seat(x,0),seat(x,.46f*top(hull.station(x,1.4f)).y),.018f,.008f,Black);
            h.beam(seat(14.35f,.46f*top(hull.station(14.35f,1.4f)).y),seat(16.f,.46f*top(hull.station(16.f,1.4f)).y),.018f,.008f,Black);
            h.tube(seat(14.6f,.14f),seat(14.6f,.14f)+Up*.012f,.045f,Bright,12);
            const V3 cap=seat(13.85f,.95f*.46f);
            h.cone(cap-Up*.01f,cap+Up*.06f,.13f,.10f,Bright,16);
            h.cone(cap+Up*.06f,cap+Up*.20f,.075f,.10f,Bright,16);
            h.tube(cap+Up*.20f,cap+Up*.225f,.115f,Bright,16);
        }
        // Seats around the after deck.
        block(h,{-9.0f,1.9f,Sole+.22f},{2.6f,.95f,.44f},.06f,Carbon);
        block(h,{-9.0f,1.9f,Sole+.50f},{2.5f,.88f,.16f},.06f,Sofa);
        block(h,{-9.0f,2.42f,Sole+.72f},{2.5f,.20f,.55f},.06f,Sofa);
        block(h,{-14.6f,1.35f,Sole+.18f},{2.1f,1.7f,.36f},.06f,Carbon);
        block(h,{-14.6f,1.35f,Sole+.42f},{2.0f,1.6f,.16f},.06f,Sofa);
        block(h,{-13.75f,1.35f,Sole+.55f},{.34f,1.5f,.14f},.05f,Hideaway);
        if (!detail) {
            // Seams in the cushions, loose pillows, a towel, lanterns and the lights along the coaming.
            for (float x:{-9.62f,-9.0f,-8.38f}) h.box({x,1.88f,Sole+.583f},{.014f,.84f,.006f},Mat{0x8d8676,.9f});
            for (float x:{-15.1f,-14.6f,-14.1f}) h.box({x,1.35f,Sole+.503f},{.014f,1.56f,.006f},Mat{0x8d8676,.9f});
            for (float x:{-9.95f,-8.15f}) cushion(h.local({x,2.22f,Sole+.76f},.2f,0,.42f),{},{.46f,.15f,.42f},.06f,x<-9 ? paint : Hideaway,2);
            cushion(h,{-15.25f,1.55f,Sole+.518f},{.46f,1.05f,.035f},.012f,Mat{0x9db3b5,.92f},1);
            for (float y:{.30f,2.52f}) {
                h.box({-12.7f,y,Sole+.03f},{.24f,.24f,.05f},Carbon);
                h.box({-12.7f,y,Sole+.20f},{.13f,.13f,.26f},lit(0xffc885,1.5f));
                h.box({-12.7f,y,Sole+.36f},{.24f,.24f,.05f},Carbon);
                for (float a:{-.10f,.10f}) for (float b:{-.10f,.10f}) h.box({-12.7f+a,y+b,Sole+.20f},{.018f,.018f,.30f},Carbon);
            }
            for (int i=0;i<6;++i) {const V3 p=fold(hull.station(-16.4f+1.7f*float(i),1.2f)); h.box({p.x,p.y+.085f,Sole+.16f},{.18f,.02f,.05f},lit(0xffd7a0,1.7f));}
            // Name to port, number to starboard between the exhausts, trim flaps below them.
            cushion(h,{rear.x-.16f,2.95f,-.10f},{.62f,.86f,.050f},.016f,Bright,1);
            h.tube({rear.x-.02f,2.95f,.26f},{rear.x-.36f,2.95f,-.07f},.030f,Bright,8);
        }
    }
    mirrorBody(g,half);
    jet(out,{-17.02f,1.6f,-.42f},.30f,1,detail);
    jet(out,{-17.02f,-1.6f,-.42f},.30f,-1,detail);
    if (detail>1) return;
    block(g,{-9.0f,0,Sole+.60f},{1.8f,1.3f,.07f},.03f,Ash);
    g.tube({-9.0f,0,Sole},{-9.0f,0,Sole+.58f},.12f,Bright,detail ? 5 : 12);
    block(g,{17.35f,0,2.90f},{.55f,.05f,.10f},.02f,Bright); // The anchor's slot in the stem.
    sideLights(g,{7.0f,2.96f,2.66f},detail);
    lamp(g,{-17.25f,0,1.24f},Masthead,detail,.05f);
    if (!detail) {
        const float stern=hull.rail(0).x-.014f;
        g.text({stern,-1.18f,1.00f},{0,1,0},Up,"WALLY",.26f,Bright,.72f);
        g.text({stern,1.18f,1.00f},{0,1,0},Up,"118",.26f,Bright,.72f);
        // Lunch for two, just begun.
        block(g,{-9.0f,0,Sole+.645f},{.34f,.34f,.05f},.02f,Hideaway);
        for (int i=0;i<5;++i) {const V2 a=dir(1.26f*float(i)); g.ellipsoid({-9.0f+.08f*a.x,.08f*a.y,Sole+.70f},{.045f,.045f,.045f},Mat{i%2 ? 0xd98a26u : 0xb9c23au,.5f},8,6);}
        for (float s:{-1.f,1.f}) {
            g.tube({-8.95f,s*.42f,Sole+.636f},{-8.95f,s*.42f,Sole+.650f},.14f,White,18);
            g.cone({-8.70f,s*.30f,Sole+.71f},{-8.70f,s*.30f,Sole+.80f},.012f,.036f,glass(0xc8d8dc,.2f),10);
            g.tube({-8.70f,s*.30f,Sole+.636f},{-8.70f,s*.30f,Sole+.71f},.005f,Bright,5);
        }
        g.cone({-9.45f,.05f,Sole+.636f},{-9.45f,.05f,Sole+.86f},.085f,.11f,Bright,16);
        g.cone({-9.45f,.05f,Sole+.80f},{-9.50f,.10f,Sole+1.05f},.040f,.016f,Mat{0x1d3a24,.2f},10);
        // Roof: flush cells of glass, a hatch, domes and horns behind the blade.
        const auto crest=[](float x,float y) {return V3{x,y,lerp(4.76f,5.29f,sat((x+6.3f)/7.85f))-.055f*std::abs(y)/1.5f+.030f};};
        for (float s:{-1.f,1.f}) for (int i=0;i<4;++i) {
            const float a=-2.55f+.86f*float(i),b=a+.80f;
            g.quad(crest(a,s*.62f-.52f),crest(b,s*.62f-.52f),crest(b,s*.62f+.52f),crest(a,s*.62f+.52f),glass(0x101a2c,.45f));
            for (int k=1;k<4;++k) g.beam(crest(a+.02f,s*.62f-.52f+.26f*float(k))+Up*.008f,crest(b-.02f,s*.62f-.52f+.26f*float(k))+Up*.008f,.010f,.006f,Bright);
        }
        for (float s:{-1.f,1.f}) dome(g,{-4.75f,s*1.05f,4.84f},.21f,White,0);
        horns(g,{-5.6f,.35f,4.80f},0);
        // Wipers parked on the two front panes.
        for (float s:{-1.f,1.f}) {
            const auto pane=[&](float u,float v) {V3 p=lerp(lerp(foot[0],foot[1],u),lerp(eave[0],eave[1],u),v); p.y*=s; return p+V3{.045f,0,.075f};};
            g.beam(pane(.30f,.05f),pane(.42f,.34f),.035f,.022f,Black);
            g.beam(pane(.10f,.22f),pane(.80f,.42f),.030f,.030f,Black);
        }
    }
    // Radar blade and lamps on the edge of the roof.
    extrude(g,{{-4.3f,4.78f},{-3.0f,4.90f},{-3.9f,5.22f},{-4.35f,5.20f}},-.07f,.07f,Carbon);
    radar(out,{-3.55f,0,4.86f},1.2f,Carbon,detail);
    lamp(g,{-4.2f,0,5.21f},Masthead,detail,.045f);
    for (float s:{-1.f,1.f}) whip(g,{-5.7f,s*1.5f,4.78f},1.3f,detail);
    for (V3 p:{V3{-10.9f,0,Sole},{-2.4f,0,Salon}}) lightPool(g.local(p),2.6f,0xffd9a6,1.2f,detail ? 8 : 20);
    flag(g,{-17.1f,0,1.55f},1.3f,{.9f,.55f},paint,detail);
    if (detail) return;
    // Behind the glass: floor, helm and saloon under one roof.
    std::vector<V3> room;
    for (std::size_t i=0;i<foot.size();++i) room.push_back({lerp(foot[i].x,eave[i].x,.10f),.92f*foot[i].y,Salon-.02f});
    room[0].x=room[1].x=3.3f; // Ahead of that the foredeck runs on under the glass.
    room[1].y=2.2f;
    Mesh inside;
    slab(Geo{inside},room,.02f,Ash,Ash,Ash);
    mirrorBody(g,inside);
    console(g,{1.23f,0,Salon},2.5f,5,Carbon,0);
    helmWheel(out,{1.26f,0,Salon+1.10f},.19f,Leather,0);
    helmsman(out,{.74f,0,Salon},0);
    for (float s:{-1.f,1.f}) {
        chair(g,{-.1f,s*.75f,Salon},Leather,0);
        block(g,{-2.9f,s*1.75f,Salon+.24f},{3.0f,.75f,.44f},.06f,Sofa);
        block(g,{-2.9f,s*2.08f,Salon+.58f},{3.0f,.18f,.45f},.05f,Sofa);
        g.box({-2.4f,s*1.35f,4.74f},{5.4f,.05f,.02f},lit(0xffdcae,1.3f));
    }
    block(g,{-2.9f,0,Salon+.36f},{1.9f,1.0f,.06f},.03f,Bright);
    block(g,{-2.9f,0,Salon+.17f},{.9f,.5f,.32f},.04f,Carbon);
    screen(g.local(pose({-6.2f,0,3.7f},0)),{1.6f,.8f},1);
    traveller(g.local({-11.6f,-1.5f,Sole},.5f),22,false);
    traveller(g.local({-11.0f,-.9f,Sole},-2.4f),9,false);
}

} // namespace night

#include "NSShipFittings.h"

namespace night {
using namespace ship;
namespace {

constexpr float Bridge=2.94f;
constexpr Mat Dim=lit(0xff2a16,1.5f), Slot{0x08090a,.9f}, Mesh1{0x15181b,.75f,.2f};

// Every line runs over the same stations, and between two stations the plates are flat.
using Edge=std::array<V3,7>;
constexpr Edge Keel{V3{-15.3f,0,-.82f},{-9,0,-1.22f},{-2,0,-1.44f},{5,0,-1.38f},{11,0,-1.10f},{14.8f,0,-.74f},{16.6f,0,-.30f}};
constexpr Edge Chine{V3{-15.3f,3.40f,-.20f},{-9,3.72f,-.26f},{-2,3.60f,-.22f},{5,2.82f,-.06f},{11,1.62f,.06f},{14.8f,.62f,.14f},{16.8f,.02f,.20f}};
constexpr Edge Knuckle{V3{-15.7f,3.98f,.92f},{-9,4.30f,1.02f},{-2,4.22f,1.12f},{5,3.40f,1.20f},{11,2.00f,1.26f},{14.4f,.78f,1.30f},{16.1f,.02f,1.32f}};
constexpr Edge Sheer{V3{-15.1f,3.22f,2.10f},{-9,3.42f,2.28f},{-2,3.28f,2.46f},{5,2.46f,2.60f},{10.3f,1.36f,2.66f},{13.2f,.50f,2.64f},{14.6f,.02f,2.62f}};

Mat shade(Mat m,float k) {m.color=tint(m.color,k); return m;}

} // namespace

void nocturne(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh half;
    Geo h{half};
    // Radar paint: the livery without its gloss, one tone for every way a facet looks.
    const Mat coat{paint.color,.52f,.10f},high=shade(coat,1.34f),low=shade(coat,.70f),deck{tint(paint.color,.80f),.86f};
    const auto plates=[&](const Edge& a,const Edge& b,Mat m) {
        for (std::size_t i=0;i+1<a.size();++i) h.quad(a[i+1],a[i],b[i],b[i+1],m);
    };
    plates(Keel,Chine,Mat{0x111315,.7f});
    plates(Chine,Knuckle,low);
    plates(Knuckle,Sheer,coat);
    const auto ridge=[](std::size_t i) {return V3{Sheer[i].x,0,Sheer[i].z+.10f*sat(Sheer[i].y)};};
    for (std::size_t i=0;i+1<Sheer.size();++i) h.quad(Sheer[i+1],Sheer[i],ridge(i),ridge(i+1),i>4 ? high : deck);
    // The stem is hollow and leads under water.
    for (auto [a,b,m]:{std::tuple{Keel[6],Chine[6],low},std::tuple{Chine[6],Knuckle[6],low},std::tuple{Knuckle[6],Sheer[6],coat}}) h.quad({a.x,0,a.z},a,b,{b.x,0,b.z},m);
    // The stern with a dock for her own small boat behind two doors, shut.
    h.tri(Keel[0],{Chine[0].x,0,Chine[0].z},Chine[0],low);
    h.quad(Chine[0],{Chine[0].x,0,Chine[0].z},{Knuckle[0].x,0,Knuckle[0].z},Knuckle[0],low);
    h.quad(Knuckle[0],{Knuckle[0].x,0,Knuckle[0].z},{Sheer[0].x,0,ridge(0).z},Sheer[0],coat);
    // The house grows out of the deck without a step: a shell of twelve plates around the bridge.
    const std::array<V3,6> foot{V3{9.7f,0,2.62f},{8.3f,1.22f,2.58f},{3.0f,2.46f,2.50f},{-5.4f,2.72f,2.38f},{-8.6f,1.90f,2.30f},{-9.0f,0,2.36f}};
    const std::array<V3,6> eave{V3{3.05f,0,5.42f},{2.75f,.66f,5.38f},{1.05f,1.30f,5.50f},{-4.2f,1.42f,5.46f},{-6.4f,.96f,5.02f},{-6.7f,0,5.02f}};
    const V2 slit{.52f,.80f};
    const std::array<Side,5> sides{Side{{{0,.93f}},slit},{{{.06f,.94f}},slit},{{{.03f,.30f}},{.54f,.78f}},{{},{}},{{},{}}};
    Mat smoked=glass(0x241713,.55f);
    smoked.shelter=150;
    // Two finishes, so that the facets part even in the dark.
    for (std::size_t i=0;i+1<foot.size();++i) wall(h,{foot[i],foot[i+1],eave[i+1],eave[i]},sides[i].panes,sides[i].row,i%2 ? coat : high,Mat{0x1a1c1f,.85f},detail,.09f,smoked);
    std::array<V3,6> lid=eave;
    for (V3& p:lid) p.y=std::max(0.f,p.y-.25f),p.z+=.16f;
    prism(h,eave,lid,high,coat,Mat{0x1a1c1f,.85f});
    // The mast is a fin that hides its own radar. Only a window for the beam and a red line show.
    const std::array<V3,5> fin{V3{-1.0f,0,5.5f},{-1.6f,.70f,5.5f},{-4.0f,.80f,5.5f},{-5.2f,.42f,5.2f},{-5.4f,0,5.2f}};
    const std::array<V3,5> tip{V3{-3.0f,0,7.16f},{-3.2f,.22f,7.12f},{-4.3f,.24f,7.08f},{-5.0f,.12f,7.0f},{-5.05f,0,7.0f}};
    prism(h,fin,tip,coat,high,coat);
    if (detail<2) {
        const auto on=[&](const V3& a,const V3& b,const V3& c,const V3& d,float s,float t) {return lerp(lerp(a,b,s),lerp(d,c,s),t);};
        const auto inlay=[&](const V3& a,const V3& b,const V3& c,const V3& d,V2 s,V2 t,Mat m,float lift) {
            const V3 n=unit(cross(b-a,d-a))*lift;
            h.quad(on(a,b,c,d,s.x,t.x)+n,on(a,b,c,d,s.y,t.x)+n,on(a,b,c,d,s.y,t.y)+n,on(a,b,c,d,s.x,t.y)+n,m);
        };
        const float up=detail ? .03f : .012f;
        inlay(fin[1],fin[2],tip[2],tip[1],{.18f,.82f},{.38f,.72f},Slot,.03f);
        inlay(fin[1],fin[2],tip[2],tip[1],{.10f,.90f},{.84f,.88f},Dim,up);
        inlay(fin[0],fin[1],tip[1],tip[0],{.02f,.90f},{.38f,.72f},Slot,.03f);
        // Dim red slots along the knuckle, that say where she ends and no more.
        for (std::size_t i=0;i<6;++i) {
            const V3 a=lerp(Knuckle[i],Sheer[i],.10f),b=lerp(Knuckle[i+1],Sheer[i+1],.10f),c=lerp(Knuckle[i+1],Sheer[i+1],.135f),d=lerp(Knuckle[i],Sheer[i],.135f);
            inlay(b,a,d,c,{.22f,.60f},{0,1},Dim,up);
        }
        // Intakes under a sharp brow, a hatch for a gun that is not there, and vents along the shoulder.
        const auto side=[&](std::size_t i,V2 s,V2 t,Mat m,float lift) {inlay(Knuckle[i+1],Knuckle[i],Sheer[i],Sheer[i+1],s,t,m,lift);};
        side(1,{.30f,.86f},{.34f,.78f},Slot,up);
        side(0,{.20f,.60f},{.34f,.78f},Slot,up);
        if (!detail) {
            for (int k=0;k<9;++k) side(1,{.31f+.06f*float(k),.33f+.06f*float(k)},{.35f,.77f},shade(coat,1.15f),.03f);
            for (int k=0;k<6;++k) side(0,{.21f+.066f*float(k),.235f+.066f*float(k)},{.35f,.77f},shade(coat,1.15f),.03f);
            // Joints between the panels.
            for (std::size_t i:{std::size_t(1),std::size_t(2),std::size_t(3),std::size_t(4)}) {
                side(i,{.985f,.995f},{.02f,.98f},Slot,.010f);
                inlay(Chine[i+1],Chine[i],Knuckle[i],Knuckle[i+1],{.485f,.492f},{.05f,.95f},Slot,.010f);
            }
            for (std::size_t i=1;i<4;++i) inlay(foot[i],foot[i+1],eave[i+1],eave[i],{.44f,.448f},{.04f,.48f},Slot,.010f);
            inlay(foot[2],foot[3],eave[3],eave[2],{.40f,.92f},{.16f,.17f},Slot,.010f);
            inlay(foot[2],foot[3],eave[3],eave[2],{.52f,.88f},{.24f,.62f},shade(coat,1.12f),.010f); // Panel arrays instead of dishes.
            inlay(foot[2],foot[3],eave[3],eave[2],{.54f,.86f},{.27f,.59f},Slot,.018f);
            for (int k=0;k<5;++k) inlay(foot[2],foot[3],eave[3],eave[2],{.55f+.062f*float(k),.60f+.062f*float(k)},{.29f,.57f},Mesh1,.026f);
            const Mat trace=shade(coat,1.28f),dull=shade(coat,.62f);
            // Seams between the tiles that swallow radar, long ones and the short ones across.
            for (std::size_t i=1;i<5;++i) {
                side(i,{.03f,.97f},{.565f,.575f},Slot,i==3 ? .034f : .010f); // That plate bends across its diagonal.
                inlay(Chine[i+1],Chine[i],Knuckle[i],Knuckle[i+1],{.03f,.97f},{.55f,.562f},Slot,.010f);
                for (float s:{.17f,.33f,.66f,.83f}) inlay(Chine[i+1],Chine[i],Knuckle[i],Knuckle[i+1],{s,s+.004f},{.56f,.96f},Slot,.010f);
            }
            // A hatch in the flank with teeth for edges, so that no straight line looks back at a radar.
            const auto teeth=[&](const V3& a,const V3& b,const V3& c,const V3& d,V2 s,V2 t,int n,float depth) {
                const V3 out=unit(cross(b-a,d-a))*.016f;
                const float w=(s.y-s.x)/float(n);
                for (int k=0;k<n;++k) for (float edge:{t.x,t.y}) for (int turn=0;turn<2;++turn) {
                    const float from=s.x+w*(float(k)+.5f*float(turn)),to=from+.5f*w,za=edge+(turn ? depth : 0.f),zb=edge+(turn ? 0.f : depth);
                    h.quad(on(a,b,c,d,from,za)+out,on(a,b,c,d,to,zb)+out,on(a,b,c,d,to,zb+.014f)+out,on(a,b,c,d,from,za+.014f)+out,Slot);
                }
                for (float edge:{s.x,s.y}) inlay(a,b,c,d,{edge-.0016f,edge+.0016f},t,Slot,.014f);
            };
            teeth(Knuckle[3],Knuckle[2],Sheer[2],Sheer[3],{.14f,.40f},{.16f,.84f},4,.07f);
            teeth(foot[3],foot[4],eave[4],eave[3],{.30f,.66f},{.07f,.60f},3,.05f);
            inlay(foot[3],foot[4],eave[4],eave[3],{.33f,.37f},{.30f,.34f},trace,.030f);
            inlay(foot[3],foot[4],eave[4],eave[3],{.40f,.56f},{.68f,.70f},Dim,.016f);
            // The anchor sleeps in a pocket of the bow, rungs for a pilot are let into the quarter.
            side(4,{.42f,.62f},{.34f,.82f},Slot,.060f);
            side(4,{.45f,.59f},{.42f,.50f},dull,.090f);
            side(4,{.50f,.54f},{.42f,.78f},dull,.100f);
            for (int k=0;k<4;++k) {
                side(0,{.80f,.90f},{.14f+.20f*float(k),.24f+.20f*float(k)},Slot,.012f);
                side(0,{.81f,.89f},{.15f+.20f*float(k),.175f+.20f*float(k)},trace,.030f);
            }
            // Marks of her draught at both ends, and the grilles through which the jets breathe.
            for (std::size_t i:{std::size_t(0),std::size_t(4)}) for (int k=0;k<4;++k)
                inlay(Chine[i+1],Chine[i],Knuckle[i],Knuckle[i+1],{.90f,k%2 ? .915f : .93f},{.10f+.10f*float(k),.115f+.10f*float(k)},trace,.012f);
            inlay(Keel[1],Keel[0],Chine[0],Chine[1],{.18f,.62f},{.32f,.68f},Slot,.085f);
            for (int k=0;k<8;++k) inlay(Keel[1],Keel[0],Chine[0],Chine[1],{.19f+.055f*float(k),.205f+.055f*float(k)},{.32f,.68f},steel(0x51585e,.5f),.115f);
            // A path for the crew around the house, and lashing points in the after deck.
            for (std::size_t i=0;i<4;++i) inlay(Sheer[i+1],Sheer[i],ridge(i),ridge(i+1),{0,1},{.030f,.135f},Mat{tint(paint.color,.50f),.95f},.012f);
            for (float x:{-14.4f,-9.7f}) for (float y:{.55f,1.45f,2.35f}) {
                const float z=lerp(Sheer[0].z,Sheer[1].z,(x-Sheer[0].x)/(Sheer[1].x-Sheer[0].x))+.10f*(1-y/3.3f)+.006f;
                h.tube({x,y,z-.02f},{x,y,z+.004f},.075f,Slot,8);
                h.beam({x-.06f,y,z+.010f},{x+.06f,y,z+.010f},.022f,.012f,trace);
            }
            // Wipers, parked along the foot of the leaning panes.
            const V3 lean=unit(cross(foot[1]-foot[0],eave[0]-foot[0]))*.035f;
            h.beam(on(foot[0],foot[1],eave[1],eave[0],.54f,.495f)+lean,on(foot[0],foot[1],eave[1],eave[0],.30f,.532f)+lean,.022f,.018f,Slot);
            h.beam(on(foot[0],foot[1],eave[1],eave[0],.10f,.530f)+lean,on(foot[0],foot[1],eave[1],eave[0],.50f,.534f)+lean,.030f,.014f,Slot);
            // Aerials as blades on the roof, raked like everything else.
            for (float x:{.2f,-.7f}) extrude(h,{{x,5.58f},{x-.22f,5.98f},{x-.02f,5.98f},{x+.55f,5.58f}},.52f,.55f,dull);
        }
    }
    mirrorBody(g,half);
    for (float s:{-1.f,1.f}) {
        jet(out,{-15.32f,s*1.9f,-.44f},.36f,s,detail);
        // A tail plate over each jet keeps the wash low.
        if (detail<2) extrude(g,{{-15.2f,.10f},{-16.0f,.02f},{-15.95f,.16f},{-15.3f,.34f}},s*1.9f-.75f,s*1.9f+.75f,low);
    }
    // Rails that throw the spray flat, from the stern to where the stem leaves the water.
    if (detail<2) for (float s:{-1.f,1.f}) for (float t:{.42f,.74f}) for (std::size_t i=0;i<5;++i) {
        V3 a=lerp(Keel[i],Chine[i],t),b=lerp(Keel[i+1],Chine[i+1],t);
        a.y*=s;
        b.y*=s;
        if (!i) a=lerp(a,b,.01f);
        g.beam(a,b,.17f*(1-.12f*float(i)),.10f,Mat{0x1a1c1f,.65f});
    }
    if (detail>1) return;
    const float back=Sheer[0].x;
    // Doors of the dock with a red eye over them, and the name in grey on grey.
    for (float s:{-1.f,1.f}) {
        const auto rear=[&](float y,float t,float lift) {return lerp(V3{Knuckle[0].x,y,Knuckle[0].z},V3{back,y,Sheer[0].z},t)+V3{-lift,0,.5f*lift};};
        g.quad(rear(s>0 ? 1.5f : -.02f,.06f,.04f),rear(s>0 ? .02f : -1.5f,.06f,.04f),rear(s>0 ? .02f : -1.4f,.92f,.04f),rear(s>0 ? 1.4f : -.02f,.92f,.04f),Slot);
        g.quad(rear(s>0 ? 1.46f : -.05f,.09f,.07f),rear(s>0 ? .05f : -1.46f,.09f,.07f),rear(s>0 ? .05f : -1.36f,.88f,.07f),rear(s>0 ? 1.36f : -.05f,.88f,.07f),low);
        if (!detail) {
            // Beside the doors the exhaust leaves through slots, cooled until only a dull red is left. Below them a step.
            const auto pane=[&](float y0,float y1,float t0,float t1,float lift,Mat m) {
                const float a=s>0 ? y1 : -y0,b=s>0 ? y0 : -y1;
                g.quad(rear(a,t0,lift),rear(b,t0,lift),rear(b,t1,lift),rear(a,t1,lift),m);
            };
            pane(1.80f,3.02f,.26f,.76f,.012f,Slot);
            pane(1.86f,2.96f,.32f,.70f,.022f,lit(0x7a1608,.8f));
            for (int k=0;k<7;++k) pane(1.80f,3.02f,.27f+.070f*float(k),.305f+.070f*float(k),.050f,shade(coat,.8f));
            for (float y:{.10f,.72f,1.34f}) g.box(rear(s*y,.90f,.09f),{.05f,.14f,.05f},shade(coat,1.3f));
            g.box({-15.78f,s*.75f,.93f},{.36f,1.48f,.05f},low);
            g.box({-15.80f,s*.75f,.960f},{.28f,1.36f,.012f},Mat{tint(paint.color,.45f),.95f});
        }
        const auto word=[&](std::size_t i,float t,std::string_view w,float size) {
            V3 a=lerp(Knuckle[i],Sheer[i],t),b=lerp(Knuckle[i+1],Sheer[i+1],t),c=lerp(Knuckle[i],Sheer[i],t+.2f);
            for (V3* p:{&a,&b,&c}) p->y*=s;
            const V3 read=unit(b-a)*s,n=unit(cross(unit(c-a),read));
            g.text((a+b)*.5f+n*.06f,read,cross(read,n),w,size,Mat{mixColor(paint.color,lettering(paint.color).color,.5f),.7f});
        };
        word(3,.52f,"N-07",.56f);
        word(0,.235f,"NOCTURNE",.18f);
    }
    // The after deck is a pad for a drone that sleeps there with its arms folded out.
    const float pad=2.30f;
    const V3 mid{-12.1f,0,pad};
    for (int i=0;i<6;++i) {
        const V2 a=dir(Tau*float(i)/6),b=dir(Tau*float(i+1)/6);
        const auto at=[&](V2 d,float r) {const V2 q=mid.xy()+d*r; return V3{q,2.23f+.0295f*(q.x+15.1f)-.03f*std::abs(q.y)};}; // Along the camber.

        g.quad(at(a,1.95f),at(a,2.08f),at(b,2.08f),at(b,1.95f),Mat{0x6f757a,.7f});
        if (!detail) g.box(at(unit(a+b),1.62f),{.10f,.10f,.015f},Dim);
    }
    {
        Geo at=g.local(mid+Up*.06f,.12f);
        const Mat hide{0x1b1e21,.45f,.2f};
        const V3 nose{1.25f,0,.24f},tail{-.85f,0,.26f},peak{-.05f,0,.52f};
        for (float s:{-1.f,1.f}) {
            const V3 wing{-.35f,s*.80f,.22f},under{0,0,.10f};
            const auto put=[&](V3 a,V3 b,V3 c) {if (s>0) at.tri(a,b,c,hide); else at.tri(a,c,b,hide);};
            put(nose,wing,peak);
            put(wing,tail,peak);
            put(nose,under,wing);
            put(wing,under,tail);
            for (float x:{.62f,-.78f}) {
                const V3 hub{x,s*1.18f,.30f};
                at.beam({.45f*x,s*.30f,.24f},hub-Up*.04f,.09f,.05f,hide);
                at.torus(hub,Up,.40f,.030f,hide,detail ? 8 : 20,detail ? 3 : 5);
                if (!detail) {
                    at.tube(hub-Up*.06f,hub+Up*.03f,.06f,Plastic,8);
                    at.beam(hub+V3{-.34f,-.12f,.02f},hub+V3{.34f,.12f,.02f},.06f,.012f,Mesh1);
                    at.tube(hub-Up*.04f,hub-Up*.29f,.018f,Plastic,5);
                }
            }
        }
        at.box({.98f,0,.27f},{.12f,.18f,.035f},Dim);
    }
    // Low fairings where others carry a gun, a skylight, a rail that folds away.
    if (!detail) {
        hatch(g,{11.2f,0,2.76f},{.7f,.7f},coat,0);
        const std::array<V3,5> cap{V3{13.0f,0,2.62f},{12.6f,.42f,2.62f},{11.95f,.46f,2.64f},{11.8f,.3f,2.66f},{11.8f,0,2.66f}};
        std::array<V3,5> hat{V3{12.55f,0,2.92f},{12.4f,.18f,2.92f},{12.1f,.20f,2.92f},{12.0f,.14f,2.92f},{12.0f,0,2.92f}};
        Mesh knob;
        prism(Geo{knob},cap,hat,high,coat,coat);
        mirrorBody(g,knob);
        // Its shutter stands open tonight: a short barrel in a square sleeve.
        g.beam({12.40f,0,2.80f},{13.50f,0,2.90f},.15f,.13f,shade(coat,.8f));
        g.beam({13.45f,0,2.895f},{14.15f,0,2.960f},.075f,.075f,Slot);
        // The eye for heat and light on the brow of the roof.
        g.cone({1.55f,0,5.62f},{1.55f,0,5.74f},.20f,.16f,coat,8);
        g.ellipsoid({1.55f,0,5.86f},{.17f,.17f,.17f},shade(coat,.7f),8,6);
        g.tube({1.68f,.055f,5.88f},{1.735f,.055f,5.89f},.050f,glass(0x3b1420,.7f),10);
        g.tube({1.68f,-.065f,5.88f},{1.725f,-.065f,5.89f},.032f,glass(0x10303e,.7f),10);
    }
    g.box({15.95f,0,1.34f},{.30f,.08f,.05f},Dim);
    lamp(g,{-3.7f,0,7.12f},lit(0xff2a16,3),detail,.04f);
    sideLights(g,{2.2f,.80f,5.52f},detail);
    if (detail) return;
    // The bridge under red light: one curved console, helm in the middle, two seats behind.
    const std::array<V3,5> room{V3{8.6f,0,Bridge-.03f},{7.6f,1.0f,Bridge-.03f},{2.95f,2.20f,Bridge-.03f},{-5.0f,2.42f,Bridge-.03f},{-5.0f,0,Bridge-.03f}};
    Mesh inside;
    slab(Geo{inside},room,.03f,Floor,Floor,Floor);
    Geo{inside}.quad({-1.21f,2.2f,Bridge},{-1.21f,0,Bridge},{-1.21f,0,5.45f},{-1.21f,1.3f,5.45f},Mat{0x1a1c1f,.85f});
    Geo{inside}.quad({-1.2f,0,Bridge},{-1.2f,2.2f,Bridge},{-1.2f,1.3f,5.45f},{-1.2f,0,5.45f},Mat{0x1a1c1f,.85f});
    mirrorBody(g,inside);
    const V3 eye=hullOf(Vessel::Nocturne).eye;
    const V3 helm{eye.x-.06f,eye.y,Bridge+.02f};
    helmsman(out,helm,0);
    helmWheel(out,helm+V3{.52f,0,1.10f},.18f,Black,0);
    console(g,helm+V3{.50f,0,-.02f},1.8f,4,Dash,0);
    for (float s:{-1.f,1.f}) {
        chair(g,{2.2f,s*.85f,Bridge},Cloth,0);
        g.beam({2.6f,s*1.02f,5.33f},{-.9f,s*1.10f,5.42f},.05f,.02f,Dim);
        g.beam({6.4f,s*.95f,Bridge+.03f},{0,s*1.9f,Bridge+.03f},.04f,.02f,Dim);
    }
    chair(g,{2.9f,0,Bridge},Cloth,0);
}

} // namespace night

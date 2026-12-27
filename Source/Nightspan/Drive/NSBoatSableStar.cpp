#include "NSShipFittings.h"

namespace night {
using namespace ship;
namespace {

// 64 metres of somebody else's money. Four decks step back behind rounded fronts, each a long ribbon of lit glass under a
// deep eave. A helipad lies on the bow, a pool under the stars aft, and the beach club opens on the water.
constexpr Mat Hull0{0x14171b,.55f}, Gold=steel(0xc79a52,.22f), Pearl{0xf0f1ee,.24f}, Ribbon=glass(0x0c1318,.55f), Warm=lit(0xffdca6,2.2f),
              Glow{0xffcb8e,.22f,.05f,.75f}, Dimmed{0xd99a5c,.24f,.05f,.40f}, Cream{0xe9e2d3,.70f}, Taupe{0x9b8d7c,.75f}, Walnut{0x5a3a26,.40f},
              Pool{0x35c4d6,.06f,.1f,.9f}, Under=lit(0x39d6ff,3), Star=lit(0xffe2ae,3);
constexpr float Main=3.10f, Fore=4.75f, Upper=6.00f, Bridge=8.95f, Sun=11.75f, Top=14.15f, Trans=-28.7f;

Lines lines() {
    return {{{{-28.4f,0,-1.1f},{-23,0,-2.1f},{-12,0,-3.0f},{2,0,-3.15f},{14,0,-3.1f},{23,0,-2.9f},{28.6f,0,-2.2f},{31.0f,0,-.9f}}},
            {{{-28.4f,4.5f,-.55f},{-23,4.95f,-1.1f},{-12,5.2f,-1.95f},{2,5.2f,-2.1f},{14,4.5f,-1.9f},{23,2.75f,-1.5f},{28.6f,1.05f,-1.1f},{31.1f,.10f,-.7f}}},
            {{{-28.9f,5.3f,4.1f},{-23,5.6f,4.1f},{-12,5.75f,4.15f},{2,5.75f,4.35f},{14.5f,5.6f,5.1f},{24,4.55f,5.75f},{30,2.4f,6.2f},{33.0f,.14f,6.5f}}},
            .16f,.55f};
}

// Half a deck in plan: a round front from the middle line to the shoulder, straight sides, a square end.
std::vector<V3> plan(float tip,float shoulder,float half,float aft,float z,int n) {
    std::vector<V3> p;
    for (int i=0;i<=n;++i) {
        const float a=.5f*Pi*float(i)/float(n);
        p.push_back({shoulder+(tip-shoulder)*std::pow(std::max(0.f,std::cos(a)),.80f),half*std::pow(std::sin(a),.80f),z});
    }
    p.front().y=0;
    p.push_back({aft,half,z});
    p.push_back({aft,0,z});
    return p;
}

// Walls with one ribbon of dark glass all round and the rooms behind it, some of them lit.
void facade(Geo h,std::span<const V3> foot,std::span<const V3> eave,V2 row,float pane,unsigned seed,int detail) {
    Rng luck{seed};
    for (std::size_t i=0;i+1<foot.size();++i) {
        const V3 a=foot[i],b=foot[i+1],c=eave[i+1],d=eave[i];
        const float l=len(b-a);
        const bool last=i+2==foot.size();
        if (l<.05f) continue;
        const V2 r=last ? V2{.03f,.90f} : row; // Doors of glass open on the deck behind.
        const V3 n=unit(cross(b-a,d-a));
        const auto at=[&](float s,float t,float up=0) {return lerp(lerp(a,b,s),lerp(d,c,s),t)+n*up;};
        const auto part=[&](Mat m,float s0,float s1,float t0,float t1,float up=0) {h.quad(at(s0,t0,up),at(s1,t0,up),at(s1,t1,up),at(s0,t1,up),m);};
        part(Pearl,0,1,0,r.x);
        part(detail>1 ? Dimmed : Ribbon,0,1,r.x,r.y);
        part(Pearl,0,1,r.y,1);
        if (detail>1) continue;
        const int panes=std::max(1,int(std::lround(l/(detail ? 2*pane : pane))));
        const float in=.05f/l,high=.10f*(r.y-r.x);
        for (int k=0;k<panes;++k) {
            const float dice=luck.range(0,1);
            if (dice<.16f) continue;
            part(dice<.40f ? Dimmed : Glow,float(k)/float(panes)+in,float(k+1)/float(panes)-in,r.x+high,r.y-high,detail ? .045f : .014f);
        }
        if (detail) continue;
        h.beam(at(0,r.x,.02f),at(1,r.x,.02f),.04f,.035f,Gold);
    }
}

// An overhanging deck with teak on it, a line of light under its eave and glass and steel around its edge.
void deck(Geo h,float tip,float shoulder,float half,float aft,float z,int n,int detail,float railFrom,bool teak=true) {
    const auto low=plan(tip,shoulder,half,aft,z-.24f,n);
    slab(h,low,.24f,Pearl,teak && detail>1 ? Teak : Pearl,detail ? Pearl : Ceiling);
    if (detail>1) return;
    if (teak) {
        const auto mat=plan(tip-.55f,shoulder-.2f,half-.42f,aft+.35f,z+(detail ? .03f : .012f),n);
        for (std::size_t i=0;i+1<mat.size();++i) h.quad({mat[i].x,0,mat[i].z},mat[i],mat[i+1],{mat[i+1].x,0,mat[i+1].z},Teak);
    }
    for (std::size_t i=0;i+2<low.size();++i) {
        const V3 a=low[i],b=low[i+1];
        h.beam({a.x-.16f,.965f*a.y,a.z-.01f},{b.x-(i+3==low.size() ? 0.f : .16f),.965f*b.y,b.z-.01f},.06f,.03f,Warm);
        if (!detail) h.beam(a+Up*.12f+V3{.01f,.012f,0},b+Up*.12f+V3{.01f,.012f,0},.03f,.035f,Gold);
    }
    std::vector<V3> way;
    if (railFrom>=shoulder) for (int i=0;i<=n;++i) way.push_back({low[std::size_t(i)].x-.18f,std::max(0.f,low[std::size_t(i)].y-.16f),z});
    else way.push_back({railFrom,half-.16f,z});
    way.push_back({aft+.16f,half-.16f,z});
    way.push_back({aft+.16f,0,z});
    rail(h,way,1.02f,detail ? 1 : 2,2.1f,Bright,detail,.022f);
}

void sofa(Geo g,V3 p,float yaw,float length,int detail) {
    Geo at=g.local(p,yaw);
    block(at,{0,0,.18f},{.95f,length,.30f},.05f,Walnut);
    block(at,{.02f,0,.40f},{.88f,length-.08f,.18f},.06f,Cream);
    block(at,{-.38f,0,.62f},{.22f,length-.08f,.42f},.06f,Cream);
    if (detail) return;
    for (float s:{-1.f,1.f}) block(at.local({-.20f,s*(.5f*length-.35f),.62f},0,.35f),{},{.14f,.44f,.36f},.05f,Taupe);
}
void bed(Geo g,V3 p,float yaw,int detail) { // To lie in the sun.
    Geo at=g.local(p,yaw);
    block(at,{0,0,.16f},{1.95f,.74f,.10f},.03f,Walnut);
    block(at,{.25f,0,.27f},{1.40f,.68f,.12f},.04f,Cream);
    if (detail) return;
    block(at.local({-.68f,0,.42f},0,-.55f),{},{.72f,.68f,.12f},.04f,Cream);
    block(at.local({-.86f,0,.58f},0,-.55f),{},{.22f,.50f,.10f},.04f,Taupe);
}
void parasol(Geo g,V3 p,int detail) {
    g.tube(p,p+Up*2.35f,.035f,Bright,detail ? 4 : 8);
    g.cone(p+Up*2.05f,p+Up*2.50f,1.45f,.05f,Cream,8,true);
}
// The sign of the house: five points around a heart, seen from OUT.
void star(Geo g,V3 p,V3 out,float r,Mat m) {
    const V3 across=unit(cross(Up,out));
    const auto tip=[&](int k) {const float a=.5f*Pi+Pi*float(k)/5,d=k%2 ? .40f*r : r; return p+across*(d*std::cos(a))+Up*(d*std::sin(a));};
    for (int k=0;k<10;++k) {
        const V3 a=tip(k),b=tip((k+1)%10);
        if (dot(cross(a-p,b-p),out)>0) g.tri(p+out*.05f,a,b,m);
        else g.tri(p+out*.05f,b,a,m);
    }
}

void hullAndDecks(Geo h,Geo g,const Lines& hull,Mat paint,int detail) {
    const int nu=detail==0 ? 40 : detail==1 ? 16 : 7;
    shell(h,hull,{{.10f,Hull0},{.34f,Gold},{9,paint}},nu,detail==0 ? 6 : detail==1 ? 3 : 1);
    const float step=hull.station(12.6f,4.6f);
    decking(h,hull,0,step,.22f,Pearl,Pearl,Teak,detail ? 5 : 16,[](float) {return Main;});
    decking(h,hull,step,1,.22f,Pearl,Pearl,Pearl,detail ? 5 : 18,[](float) {return Fore;});
    const float ledge=hull.rail(step).y-.22f;
    h.quad({12.6f,ledge,Main},{12.6f,0,Main},{12.6f,0,Fore},{12.6f,ledge,Fore},Pearl);
    // The guests sleep behind a long window in the hull, and the owner behind a taller one.
    const auto windows=[&](float from,float to,float low,float high,float pane,unsigned seed) {
        const float lift=detail==0 ? .022f : detail==1 ? .06f : .24f;
        const int cuts=std::max(1,int((to-from)/(detail>1 ? 4.f : detail ? 2.9f : 1.6f)));
        decal(h,hull,detail>1 ? Dimmed : Ribbon,{from,low},{to,low},{to,high},{from,high},cuts,1,lift);
        if (detail>1) return;
        Rng luck{seed};
        const int n=int((to-from)/pane);
        for (int i=0;i<n;++i) {
            const float a=lerp(from,to,float(i)/float(n))+.10f,b=lerp(from,to,float(i+1)/float(n))-.10f,dice=luck.range(0,1);
            if (dice<.22f) continue;
            decal(h,hull,dice<.45f ? Dimmed : Glow,{a,low+.08f},{b,low+.08f},{b,high-.08f},{a,high-.08f},2,1,2.4f*lift);
        }
    };
    windows(-15.5f,9.5f,1.55f,2.30f,detail ? 3.1f : 1.55f,3);
    windows(11.0f,22.5f,2.35f,3.45f,detail ? 3.8f : 1.9f,8);
    if (detail<2) {
        fender(h,hull,.02f,.90f,2.95f,.07f,Gold,detail ? 10 : 32,detail ? 3 : 5);
        nameHull(g,hull,25.3f,4.55f,"SABLE STAR",.62f,lettering(paint.color));
        // The anchor of polished steel in its framed pocket, below the gold line.
        const float reach=.62f;
        decal(h,hull,Bright,{28.6f-reach,2.05f-reach},{28.6f+reach,2.05f-reach},{28.6f+reach,2.05f+reach},{28.6f-reach,2.05f+reach},3,3,.030f);
        decal(h,hull,Mat{0x0a0b0d,.92f},{28.6f-.52f,2.05f-.52f},{28.6f+.52f,2.05f-.52f},{28.6f+.52f,2.05f+.52f},{28.6f-.52f,2.05f+.52f},3,3,.060f);
        const auto iron=[&](float x,float z,float lift) {return hull.side(28.6f+x,2.05f+z)+V3{.3f*lift,lift,0};};
        h.beam(iron(0,.50f,.12f),iron(0,-.30f,.15f),.11f,.11f,Bright);
        for (float s:{-1.f,1.f}) {
            h.beam(iron(0,-.32f,.16f),iron(s*.36f,-.16f,.16f),.14f,.12f,Bright);
            h.beam(iron(s*.36f,-.20f,.16f),iron(s*.30f,.18f,.13f),.12f,.07f,Bright);
        }
        if (!detail) {
            // Draught in decimetres by the stem and the rudder, the thruster's sign and the door for the pilot.
            const Mat mark=lettering(paint.color);
            constexpr std::array<std::string_view,4> draught{"34","36","38","40"};
            for (std::size_t i=0;i<draught.size();++i) for (float x:{30.6f,-28.2f}) nameHull(g,hull,x,.62f+.42f*float(i),draught[i],.24f,mark);
            nameHull(g,hull,25.6f,.95f,"X",.42f,mark);
            const float a=-19.2f,b=-17.9f,low=1.38f,high=3.30f;
            for (const auto& seam:{std::array<V2,2>{V2{a,low},V2{b,low}},{V2{a,high},V2{b,high}},{V2{a,low},V2{a,high}},{V2{b,low},V2{b,high}}})
                h.beam(hull.side(seam[0].x,seam[0].y)+V3{0,.012f,0},hull.side(seam[1].x,seam[1].y)+V3{0,.012f,0},.030f,.030f,Hull0);
            h.beam(hull.side(b-.22f,2.15f)+V3{0,.03f,0},hull.side(b-.22f,2.45f)+V3{0,.03f,0},.05f,.05f,Bright);
            for (int i=0;i<5;++i) {const V3 p=hull.side(-24.6f+.55f*float(i),.86f); h.tube(p-V3{0,.03f,0},p+V3{0,.035f,0},.075f,Bright,10); h.tube(p+V3{0,.035f,0},p+V3{0,.045f,0},.050f,Mat{0x0a0b0d,.92f},8);}
        }
        for (float x:{-27.4f,-20.5f,8.f}) bitts(h,{x,hull.side(x,4).y-.62f,Main},0,.34f,detail);
        bitts(h,{27.4f,2.05f,Fore},.4f,.32f,detail);
    }

    // The platform on the water, its club behind it under the raised door, and a flight of steps on either side.
    const std::array<V3,4> swim{V3{Trans+.2f,0,.42f},{Trans+.2f,4.95f,.42f},{-30.95f,4.75f,.42f},{-30.95f,0,.42f}};
    slab(h,swim,.18f,Pearl,Teak,Hull0);
    if (detail<2) {
        h.box({-28.92f,1.35f,1.72f},{.10f,2.70f,2.25f},Walnut);
        h.box({-28.99f,1.30f,1.85f},{.05f,2.40f,1.55f},Glow);
        for (float y:{.05f,.95f,1.85f,2.62f}) h.box({-29.03f,y,1.75f},{.07f,.07f,2.15f},Walnut);
        h.box({-29.72f,1.45f,2.96f},{1.75f,2.90f,.12f},paint); // The door.
        h.box({-29.72f,1.38f,2.88f},{1.35f,.06f,.03f},Warm);
        for (float y:{2.78f}) h.tube({-30.4f,y,2.90f},{-29.0f,y,2.0f},.035f,Bright,detail ? 4 : 8);
        block(h,{-29.35f,.85f,1.05f},{.42f,1.70f,.92f},.04f,Walnut);
        h.box({-29.35f,.85f,1.53f},{.50f,1.75f,.05f},Pearl);
        bed(h,{-30.15f,3.55f,.60f},Pi,detail);
        stairs(h,{-30.35f,4.35f,.60f},{-28.75f,4.35f,Main},.95f,Teak,Pearl,detail);
        for (float y:{1.2f,3.6f}) h.box({Trans+.10f,y,-.18f},{.14f,.42f,.12f},Under);
        ladder(h,{-30.98f,2.2f,-1.0f},{-30.98f,2.2f,.60f},{-1,0,0},Bright,detail);
        words(g,{-30.63f,0,2.96f},{-1,0,0},"SABLE STAR",.10f,Gold);
    }
}

void helipad(Geo g,int detail) {
    constexpr V3 at{21.4f,0,Fore+.02f};
    if (detail>1) return;
    const float up=detail ? .03f : .012f;
    g.tube(at-Up*.02f,at+Up*up,3.25f,Mat{0x59636a,.85f},detail ? 14 : 40);
    // The ring, the letter and lamps along the edge.
    const int n=detail ? 14 : 40;
    const float z=at.z+(detail ? .06f : .022f);
    for (int i=0;i<n;++i) {
        const V2 a=dir(Tau*float(i)/float(n)),b=dir(Tau*float(i+1)/float(n));
        g.quad({at.xy()+a*2.72f,z},{at.xy()+a*2.95f,z},{at.xy()+b*2.95f,z},{at.xy()+b*2.72f,z},Mat{0xf4f2ea,.6f,0,.12f});
    }
    for (float s:{-1.f,1.f}) g.box({at.x,s*.78f,z},{2.5f,.34f,.02f},Mat{0xf2c230,.6f,0,.15f});
    g.box({at.x,0,z},{.34f,1.22f,.02f},Mat{0xf2c230,.6f,0,.15f});
    if (!detail) for (int i=0;i<12;++i) {const V2 d=dir(Tau*(float(i)+.5f)/12)*3.12f; g.tube({at.xy()+d,z-.01f},{at.xy()+d,z+.05f},.05f,lit(0x67ff9a,3),6);}
}

void houses(Geo h,int detail) {
    const int n=detail==0 ? 9 : detail==1 ? 5 : 3;
    const auto lift=[](std::vector<V3> p,float z) {for (V3& q:p) q.z=z; return p;};
    // Main deck: the saloon. Its front stands on the foredeck.
    facade(h,plan(15.6f,8.5f,4.40f,-15.5f,Main-.02f,n),lift(plan(15.1f,8.3f,4.36f,-15.5f,0,n),Upper-.22f),{.30f,.86f},1.9f,21,detail);
    deck(h,17.0f,9.6f,5.50f,-22.4f,Upper,n,detail,2);
    // Upper deck.
    facade(h,plan(13.4f,6.4f,4.00f,-10.5f,Upper-.02f,n),lift(plan(12.7f,6.1f,3.94f,-10.5f,0,n),Bridge-.22f),{.26f,.86f},1.8f,45,detail);
    deck(h,16.6f,8.6f,4.85f,-17.2f,Bridge,n,detail,20);
    // The roof over the bridge is the sun deck.
    deck(h,14.6f,7.2f,3.95f,-11.8f,Sun,n,detail,20);
    // Raked blades join the decks at either side.
    if (detail<2) {
        extrude(h,{{-12.6f,Upper-.2f},{-17.8f,Upper-.2f},{-15.6f,4.0f},{-10.6f,4.0f}},5.28f,5.46f,Pearl);
        extrude(h,{{-8.6f,Bridge-.2f},{-13.4f,Bridge-.2f},{-11.6f,Upper},{-7.2f,Upper}},4.62f,4.80f,Pearl);
        extrude(h,{{-4.2f,Sun-.2f},{-8.6f,Sun-.2f},{-7.0f,Bridge},{-3.0f,Bridge}},3.72f,3.90f,Pearl);
        if (!detail) for (V3 p:{V3{-14.2f,5.48f,4.9f},{-10.2f,4.82f,7.5f}}) star(h,p,{0,1,0},.42f,Gold);
    }
}

void bridge(Watercraft& out,Geo h,Geo g,int detail) {
    const std::array<V3,7> foot{V3{15.0f,0,Bridge-.02f},{14.7f,1.15f,Bridge-.02f},{13.5f,2.35f,Bridge-.02f},{11.4f,3.05f,Bridge-.02f},{7.2f,3.20f,Bridge-.02f},{-4.4f,3.20f,Bridge-.02f},{-4.4f,0,Bridge-.02f}};
    std::array<V3,7> eave=foot;
    for (std::size_t i=0;i<eave.size();++i) eave[i]={foot[i].x-(i<4 ? .75f-.12f*float(i) : 0.f),foot[i].y,Sun-.22f};
    const V2 view{.36f,.90f};
    std::array<Side,6> glassed{Side{{{.04f,.97f}},view},{{{.03f,.97f}},view},{{{.03f,.97f}},view},{{{.02f,.48f},{.52f,.98f}},view},
        {{{.02f,.13f},{.145f,.255f},{.27f,.38f},{.395f,.505f},{.52f,.63f},{.645f,.755f},{.77f,.88f}},{.30f,.88f}},{{{.05f,.60f}},{.05f,.90f}}};
    if (detail>1) glassed[3]={{{.02f,.98f}},view},glassed[4]={{{.02f,.88f}},{.30f,.88f}}; // One ribbon from afar.
    house(h,foot,eave,glassed,Pearl,Panel,detail,.08f,detail==0 ? glass(0x0c1318,.55f) : Dimmed);
    if (detail) return;
    // Wheelhouse, then a wall, then the captain's rooms with their light on.
    const std::array<V3,6> room{V3{14.85f,0,Bridge+.01f},{14.55f,1.08f,Bridge+.01f},{13.4f,2.25f,Bridge+.01f},{11.35f,2.95f,Bridge+.01f},{7.3f,3.10f,Bridge+.01f},{7.3f,0,Bridge+.01f}};
    slab(h,room,.015f,Floor,Floor,Floor);
    h.quad({7.4f,0,Bridge},{7.4f,3.12f,Bridge},{7.4f,3.12f,Sun-.24f},{7.4f,0,Sun-.24f},Walnut);
    h.quad({6.9f,3.10f,Bridge},{-4.3f,3.10f,Bridge},{-4.3f,3.10f,Sun-.24f},{6.9f,3.10f,Sun-.24f},Glow);
    h.quad({-4.3f,3.0f,Bridge},{-4.3f,0,Bridge},{-4.3f,0,Sun-.24f},{-4.3f,3.0f,Sun-.24f},Glow);
    const float x=hullOf(Vessel::SableStar).eye.x-.12f,floor=Bridge+.025f;
    console(g,{x+.49f,0,floor},3.6f,7,Dash,0);
    helmWheel(out,{x+.52f,0,floor+1.10f},.19f,Leather,0);
    Mesh man;
    skipper(Geo{man},false,0);
    out.parts.push_back({Watercraft::Moves::Crew,{x,0,floor},std::move(man)});
    for (float s:{-1.f,1.f}) {
        chair(g,{x-.7f,s*1.05f,floor},Leather,0);
        g.box({10.4f,s*1.4f,Sun-.26f},{3.2f,.08f,.02f},lit(0xff5a34,.8f));
        console(g.local({10.0f,s*2.05f,floor},s*.5f*Pi),{},1.9f,3,Dash,0);
    }
    sofa(g,{8.0f,0,floor},0,3.0f,0);
}

void outdoors(Geo h,Geo g,int detail) {
    if (detail>1) {
        g.box({-24.4f,0,Main+.35f},{5.2f,3.2f,.7f},Pool);
        return;
    }
    // The pool, with a glass front and steps, lit from below.
    const V3 pool{-24.6f,0,Main};
    for (float s:{-1.f,1.f}) {
        g.box(pool+V3{0,s*1.72f,.42f},{5.2f,.24f,.84f},Pearl);
        g.box(pool+V3{s*2.48f,0,.42f},{.24f,3.2f,.84f},Pearl);
        g.box(pool+V3{0,s*1.72f,.86f},{5.36f,.36f,.05f},Teak);
        g.box(pool+V3{s*2.48f,0,.86f},{.36f,3.08f,.05f},Teak);
    }
    g.box(pool+V3{0,0,.36f},{4.72f,3.2f,.72f},Pool);
    lightPool(g.local(pool+V3{0,0,.90f}),1.5f,0x5fe4ff,1.2f,detail ? 8 : 18);
    for (float y:{3.35f}) for (float x:{-26.6f,-25.1f,-23.6f}) bed(h,{x,y,Main+.02f},Pi*.5f,detail);
    // Under the eave of the upper deck: sofas and a table.
    sofa(h,{-19.2f,3.1f,Main+.02f},-.5f*Pi,3.0f,detail);
    sofa(g,{-17.0f,0,Main+.02f},Pi,3.4f,detail);
    block(g,{-18.7f,0,Main+.32f},{1.1f,1.9f,.10f},.03f,Walnut);
    g.box({-18.7f,0,Main+.15f},{.5f,1.1f,.28f},Pearl);
    // Dinner for ten on the upper terrace.
    const V3 dine{-15.0f,0,Upper+.02f};
    block(g,dine+V3{0,0,.72f},{4.2f,1.25f,.07f},.03f,Walnut);
    for (float x:{-1.3f,1.3f}) g.box(dine+V3{x,0,.35f},{.35f,.6f,.70f},Pearl);
    for (int i=0;i<(detail ? 2 : 5);++i) {
        const float x=lerp(-1.65f,1.65f,float(i)/(detail ? 1.f : 4.f));
        block(h,dine+V3{x,1.02f,.42f},{.52f,.50f,.14f},.04f,Cream);
        block(h,dine+V3{x,1.25f,.68f},{.52f,.10f,.46f},.04f,Cream);
        if (!detail) h.tube(dine+V3{x,1.02f,0},dine+V3{x,1.02f,.36f},.05f,Bright,6,false);
        if (!detail) h.ellipsoid(dine+V3{x,.34f,.80f},{.13f,.13f,.015f},Pearl,10,3);
    }
    if (!detail) for (float x:{-1.f,0.f,1.f}) g.tube(dine+V3{x,0,.755f},dine+V3{x,0,.92f},.04f,Warm,8);
    sofa(h,{-20.9f,2.9f,Upper+.02f},-.25f,2.4f,detail);
    // Bridge deck aft: a round of sofas.
    sofa(g,{-14.9f,0,Bridge+.02f},0,3.2f,detail);
    sofa(h,{-13.0f,3.1f,Bridge+.02f},-.5f*Pi,2.6f,detail);
    g.tube({-12.9f,0,Bridge+.02f},{-12.9f,0,Bridge+.45f},.62f,Walnut,detail ? 8 : 20);
    // The sofa ahead of the wheelhouse looks over the bow.
    for (float y:{1.5f}) sofa(h,{12.2f,y+1.2f,Upper+.02f},.75f,1.7f,detail);

    // Sun deck: a round tub ahead, beds beside it, a bar and the hard top.
    const V3 tub{8.8f,0,Sun};
    g.tube(tub,tub+Up*.72f,1.55f,Pearl,detail ? 12 : 32);
    g.torus(tub+Up*.74f,Up,1.42f,.13f,Teak,detail ? 12 : 32,detail ? 4 : 6);
    g.tube(tub+Up*.72f,tub+Up*.765f,1.32f,Pool,detail ? 12 : 32);
    bed(h,{11.0f,1.25f,Sun+.02f},Pi,detail);
    for (float x:{6.2f,4.4f}) bed(h,{x,2.75f,Sun+.02f},.5f*Pi,detail);
    block(g,{-.6f,0,Sun+.55f},{.75f,2.8f,1.06f},.05f,Walnut);
    g.box({-.6f,0,Sun+1.11f},{.92f,3.0f,.06f},Pearl);
    g.box({-1.02f,0,Sun+.95f},{.04f,2.7f,.05f},Warm);
    if (!detail) for (float y:{-1.05f,-.35f,.35f,1.05f}) {
        g.tube({-1.45f,y,Sun},{-1.45f,y,Sun+.70f},.04f,Bright,6);
        g.tube({-1.45f,y,Sun+.70f},{-1.45f,y,Sun+.80f},.20f,Cream,10);
    }
    for (float x:{-10.2f,-8.0f}) bed(h,{x,1.3f,Sun+.02f},Pi,detail);
    if (!detail) for (float s:{-1.f,1.f}) parasol(g,{-9.2f,s*2.75f,Sun},detail);
}

void mast(Watercraft& out,Geo h,Geo g,int detail) {
    // The hard top on two raked arches with a star on each, then the mast.
    const int n=detail==0 ? 8 : detail==1 ? 4 : 2;
    slab(h,plan(4.6f,1.4f,3.05f,-5.4f,Top-.20f,n),.20f,Pearl,Pearl,detail ? Pearl : Ceiling);
    extrude(h,{{1.6f,Top-.15f},{-2.6f,Top-.15f},{-5.6f,Sun-.02f},{-2.4f,Sun-.02f}},2.72f,2.95f,Pearl);
    if (detail>1) {
        g.cone({-1.6f,0,Top},{-2.6f,0,17.2f},.75f,.22f,Pearl,4);
        for (float s:{-1.f,1.f}) g.ellipsoid({-2.9f,s*1.75f,Top+.75f},{.7f,.7f,.75f},Pearl,5,2);
        return;
    }
    star(h,{-2.2f,2.98f,Sun+1.28f},{0,1,0},.52f,Star);
    h.tube({3.6f,2.1f,Sun},{3.9f,2.2f,Top-.18f},.055f,Bright,detail ? 4 : 8);
    for (float y:{.9f,2.1f}) h.box({-.2f,y,Top-.21f},{5.6f,.05f,.02f},Warm);
    extrude(g,{{.6f,Top},{-1.0f,Top+2.35f},{-2.5f,Top+2.35f},{-2.6f,Top}},-.36f,.36f,Pearl);
    block(g,{-1.6f,0,Top+2.42f},{1.9f,2.6f,.12f},.04f,Pearl);
    block(g,{-.55f,0,Top+1.45f},{1.5f,.7f,.08f},.03f,Pearl);
    radar(out,{-.05f,0,Top+1.49f},2.3f,White,detail);
    radar(out,{-1.1f,0,Top+2.48f},1.3f,White,detail);
    h.cone({-2.2f,1.05f,Top+2.46f},{-2.35f,1.10f,17.3f},.035f,.012f,White,detail ? 3 : 6);
    g.cone({-2.2f,0,Top+2.46f},{-2.3f,0,17.36f},.08f,.05f,Pearl,detail ? 5 : 10);
    lamp(g,{-2.3f,0,17.34f},Masthead,detail,.06f);
    lamp(g,{-.9f,0,Top+2.05f},Masthead,detail,.05f);
    dome(h,{-3.6f,1.85f,Top},.72f,Pearl,detail);
    dome(h,{1.9f,1.75f,Top},.40f,Pearl,detail);
    dome(h,{-1.9f,1.0f,Top+2.47f},.24f,Pearl,detail);
    horns(g,{2.9f,0,Top},detail);
    searchlight(h,{13.7f,.9f,Sun},detail);
    sideLights(g,{11.2f,3.68f,Sun-.52f},detail);
    lamp(g,{-28.75f,0,4.12f},Masthead,detail,.05f);
}

void below(Watercraft& out,Geo h,Geo g,int detail) {
    const Hull& row=hullOf(Vessel::SableStar);
    for (float s:{-1.f,1.f}) {
        propeller(out,{row.screw.x,s*row.screw.y,row.screw.z},.92f,detail>1 ? 3 : 5,s,Bronze,detail,Watercraft::Moves::Screw,.72f);
        rudder(out,{-29.7f,s*2.6f,-.9f},1.15f,2.15f,Hull0,s);
    }
    if (detail>1) return;
    h.box({-29.2f,2.6f,-.70f},{2.2f,.55f,.30f},Hull0);
    h.tube({-19.5f,2.35f,-2.05f},{row.screw.x+.1f,row.screw.y,row.screw.z},.13f,Alu,detail ? 4 : 10);
    h.beam({-26.7f,2.55f,-1.2f},{-27.0f,2.6f,-2.35f},.40f,.12f,Bronze);
    g.ellipsoid({30.4f,0,-1.75f},{2.1f,.62f,.80f},Hull0,detail ? 8 : 18,detail ? 5 : 9); // Bulb.
    h.beam({-1.5f,4.9f,-2.0f},{-1.7f,6.4f,-2.75f},1.3f,.12f,Hull0); // Stabilisers.
}

void people(Geo g) {
    struct Guest {V3 p; float yaw; unsigned seed;};
    for (const Guest& w:{Guest{{-20.6f,-1.2f,Main+.02f},.4f,3},{{-20.0f,-.5f,Main+.02f},3.6f,14},{{-29.9f,1.4f,.60f},2.9f,22},{{-1.9f,1.9f,Sun+.02f},-.4f,31},
                         {{5.6f,-1.2f,Sun+.02f},.6f,9},{{-16.3f,3.9f,Bridge+.02f},1.4f,17},{{26.2f,-.9f,Fore},.2f,35},{{-21.4f,-3.9f,Upper+.02f},-1.2f,26}})
        traveller(g.local(w.p,w.yaw),w.seed,false);
}

} // namespace

void sableStar(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh half;
    Geo h{half};
    const Lines hull=lines();
    hullAndDecks(h,g,hull,paint,detail);
    houses(h,detail);
    bridge(out,h,g,detail);
    outdoors(h,g,detail);
    mast(out,h,g,detail);
    below(out,h,g,detail);
    mirrorBody(g,half);
    helipad(g,detail);
    if (detail>1) return;
    winch(g,{28.6f,0,Fore},.42f,.9f,Pearl,Alu,detail);
    hatch(g,{25.6f,0,Fore},{1.0f,1.0f},Pearl,detail);
    flag(g,{32.0f,0,Fore},3.0f,{.8f,.5f},paint,detail);
    flag(g,{-28.7f,0,4.1f},2.1f,{1.7f,1.05f},Mat{0x1b3a6b,.7f},detail);
    if (!detail) people(g);
}

} // namespace night

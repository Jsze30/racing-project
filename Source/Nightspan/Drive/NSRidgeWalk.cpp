#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat ridgeCasting=steel(0x29464a,.43f);
constexpr Mat ridgeCopper=steel(0xc48449,.36f);
constexpr Mat ridgeGranite{0x999283,.74f,0,0,Surface::Concrete};
constexpr Mat ridgeCedar{0xaa5c34,.58f,0,.13f};
constexpr Mat ridgeOpal=lit(0xffca80,2.4f);

// A raised enamel corner. The open part of each mark faces the memorial.
void ridgeCorner(Geo g,float size,float side) {
    constexpr Mat white=lit(0xfff6df,1.12f);
    float t=size*.19f;
    g.box({0,0,t*.5f},{.246f,size,t},white);
    g.box({0,side*(size-t)*.5f,(size+t)*.5f},{.246f,t,size-t},white);
}

} // namespace

void ridgeStone(Geo g,float side,int detail) {
    if (g.fixture({.32f,.61f},1.39f,{},Fixture::Bollard,side<0 ? 1 : 2)) return;
    g.box({0,0,.22f},{.32f,.61f,.5f},ridgeGranite);
    g.box({0,0,.91f},{.21f,.55f,.9f},ridgeCasting);
    ridgeCorner(g.local({0,0,.76f}),.42f,side);
    if (detail) return;
    g.box({0,0,1.36f},{.27f,.59f,.045f},ridgeCopper);
    g.box({0,0,.49f},{.25f,.57f,.05f},ridgeCopper);
    g.box({.115f,0,1.295f},{.035f,.46f,.037f},ridgeOpal);
}

namespace {

// The old lamp shells have only one lens. Aim it down the incoming lane,
// keeping the mounting shoe between the rail and the spillway.
void ridgeSignal(Geo g,float aim,int index,int detail) {
    const float h=3.05f+.29f*index;
    if (g.fixture({.44f,.28f},h+.6f,{0,0,-.55f})) {
        g.fixture({.96f,.84f},.9f,{0,0,h-.45f});
        return;
    }
    g.box({0,0,.03f},{.44f,.28f,1.16f},ridgeGranite);
    g.box({0,0,h*.5f+.12f},{.19f,.18f,h-.24f},ridgeCasting);
    Geo shell=g.local({0,0,h},aim,-.065f);
    int n=detail ? 7 : 12;
    shell.cone({-.41f,0,0},{.18f,0,0},.15f,.37f,ridgeCasting,n);
    shell.tube({.18f,0,0},{.31f,0,0},.38f,ridgeCopper,n);
    shell.tube({.31f,0,0},{.34f,0,0},.303f,ridgeOpal,n);
    if (detail) return;
    shell.tube({.34f,0,0},{.351f,0,0},.186f,lit(0xffedae,4),n);
    for (float side:{-1.f,1.f}) {
        shell.beam({0,0,-.48f},{0,side*.35f,-.26f},.064f,.072f,ridgeCopper);
        shell.box({0,side*.35f,-.112f},{.088f,.07f,.33f},ridgeCopper);
    }
    shell.tube({0,-.413f,0},{0,.413f,0},.082f,ridgeCasting,8);
    g.box({0,0,.67f},{.25f,.24f,.15f},ridgeCopper);
    for (float z:{1.1f,1.28f}) g.box({0,0,z},{.201f,.194f,.073f},ridgeOpal);
}

// A faceted lantern with a flared rain hat. Four staves pass outside
// the two rings of the lens and carry the cap back to the socket.
void ridgeLantern(Geo g,int detail) {
    int n=detail ? 6 : 10;
    g.cone({0,0,-.94f},{0,0,.71f},.19f,.56f,ridgeCasting,n);
    g.cone({0,0,.7f},{0,0,2.37f},.48f,.61f,ridgeOpal,n);
    g.cone({0,0,2.36f},{0,0,2.73f},.85f,.29f,ridgeCasting,n);
    if (detail==2) return;
    for (int i=0;i<4;++i) {
        Geo stave=g.local({},i*Pi*.5f+Pi*.25f);
        stave.beam({.49f,0,.6f},{.64f,0,2.44f},.079f,.105f,ridgeCasting);
    }
    g.tube({0,0,2.31f},{0,0,2.39f},.86f,ridgeCopper,n);
    g.tube({0,0,.65f},{0,0,.79f},.58f,ridgeCopper,n);
    g.tube({0,0,-.29f},{0,0,-.19f},.39f,ridgeCopper,n);
    if (detail) return;
    for (float z:{1.19f,1.29f,1.88f,1.98f})
        g.tube({0,0,z},{0,0,z+.044f},.46f+z*.08f,ridgeCopper,n);
    g.cone({0,0,2.72f},{0,0,2.89f},.27f,.2f,ridgeCopper,n);
}

// Two unequal folds drain to the standard at the low point. Keep the
// undersides warm and the harbor edge open between the two standards.
void ridgeWing(Geo g,float x,float rise,int detail) {
    V3 a{0,.32f,3.18f},b{x,.32f,3.18f+rise};
    V3 c{x,2.33f,2.88f+rise},d{0,2.33f,2.88f};
    V3 lip=Up*.19f;
    if (x<0) {
        std::swap(a,b);
        std::swap(c,d);
    }
    g.quad(a+lip,b+lip,c+lip,d+lip,ridgeCasting);
    g.quad(a,d,c,b,ridgeCedar);
    g.quad(a,b,b+lip,a+lip,ridgeCopper);
    g.quad(c,d,d+lip,c+lip,ridgeCasting);
    if (x<0) g.quad(d,a,a+lip,d+lip,ridgeCopper);
    else g.quad(b,c,c+lip,b+lip,ridgeCopper);
    if (detail==2) return;
    g.beam(a,b,.068f,.066f,ridgeOpal);
    if (x<0) g.beam(d,a,.07f,.066f,ridgeOpal);
    else g.beam(b,c,.07f,.066f,ridgeOpal);
    if (detail) return;
    int ribs=int(std::abs(x)/.52f);
    for (int i=0;i<=ribs;++i) {
        float t=(i+.5f)/(ribs+1);
        g.beam(lerp(a,b,t),lerp(d,c,t),.071f,.11f,ridgeCasting);
    }
    for (float t:{.28f,.57f,.86f})
        g.beam(lerp(a,d,t)+lip,lerp(b,c,t)+lip,.043f,.051f,ridgeCopper);
}

void ridgeRefuge(Geo g,bool beacon,int detail) {
    float left=beacon ? -2.35f : -1.47f;
    float rightEnd=beacon ? 5.81f : 4.65f;
    float post=beacon ? 4.3f : 3.36f;
    float fold=beacon ? .91f : .46f;
    float rise=beacon ? .94f : .53f;
    if (g.mesh.layout) {
        for (float x:{0.f,post}) g.fixture({.39f,.36f},3.f,{x,1.79f,0});
        g.fixture({post-.42f,.54f},.51f,{post*.5f,1.69f,0});
        g.fixture({rightEnd-left,2.01f},rise+.71f,{(left+rightEnd)*.5f,1.325f,2.76f});
        if (beacon) g.fixture({1.72f,1.72f},3.82f,{0,1.79f,3.f});
        return;
    }
    ridgeWing(g,left,fold,detail);
    ridgeWing(g,rightEnd,rise,detail);
    if (beacon) ridgeLantern(g.local({0,1.79f,3.92f}),detail);
    for (float x:{0.f,post}) {
        Geo mast=g.local({x,1.79f,0});
        float h=2.97f+rise*x/rightEnd;
        mast.box({0,0,h*.5f-.01f},{.23f,.21f,h+.06f},ridgeCasting);
        if (detail==2) continue;
        mast.box({0,0,.35f},{.39f,.36f,.75f},ridgeGranite);
        mast.beam({0,.35f,h-.15f},{0,-1.42f,h+.116f},.18f,.2f,ridgeCasting);
        mast.beam({0,0,2.12f},{0,-1.15f,h+.07f},.115f,.15f,ridgeCopper);
        mast.box({0,-.117f,1.68f},{.077f,.042f,1.58f},ridgeOpal);
        if (detail) continue;
        mast.box({0,0,.754f},{.326f,.31f,.068f},ridgeCopper);
        mast.tube({-.164f,0,2.14f},{.164f,0,2.14f},.095f,ridgeCopper,8);
        const float slope=x==0 ? fold/-left : rise/rightEnd;
        mast.beam({0,0,1.82f},{x==0 ? -1.f : 1.f,0,h+.022f+slope},.14f,.15f,ridgeCasting);
    }
    if (detail==2) return;
    for (float x:{.65f,post-.65f})
        g.box({x,1.69f,.19f},{.24f,.45f,.42f},ridgeGranite);
    if (detail) g.box({post*.5f,1.69f,.44f},{post-.42f,.54f,.12f},ridgeCedar);
    else {
        for (float y:{1.51f,1.69f,1.87f})
            g.box({post*.5f,y,.442f},{post-.42f,.163f,.115f},ridgeCedar);
        g.box({post*.5f,1.49f,.378f},{post-1.3f,.043f,.038f},ridgeOpal);
    }
}

} // namespace

void ridgeWalkGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    for (Span span:cell.spans) {
        const Road& r=city.roads[span.road];
        if (r.kind!=Street::Ridge && !r.lookout()) continue;
        if (zoneAt(r.path[span.segment].xy())!=Zone::Highbank) continue;
        auto owns=[&](float s) {return s>=r.arc[span.segment] && s<r.arc[span.segment+1];};
        auto walk=[&](float s,float offset,float angle) {
            return Geo{out.mesh,pose(r.surface(s,r.halfWidth+offset)+Up*Road::lookoutRise,
                                     heading(r.tangent(s).xy())+angle)};
        };
        if (r.name=="Highbank Overlook") {
            float mid=r.length()*.5f;
            for (float side:{-1.f,1.f}) {
                float low=mid+side*31.5f;
                if (owns(low)) ridgeRefuge(walk(low,0,0),side<0,detail);
                if (detail==2) continue;
                for (float station:{21.f,25.f,39.f,46.f,53.f}) {
                    float s=mid+side*station;
                    if (owns(s)) ridgeStone(walk(s,1.67f,side<0 ? Pi+.51f : -.51f),side,detail);
                }
            }
        } else if (r.kind==Street::Ridge && !r.levelShoulder && detail<2) {
            const bool west=city.nodes[r.b].id=="P.PullIn";
            if (!west && city.nodes[r.a].id!="P.PullOut") continue;
            // Seat the shoe at the ends of the spillway chords in passSections.
            // Between them the drain cuts across the inside of each bend.
            float step=r.length()/std::max(1,int(r.length()/14.f));
            for (int i=0;i<4;++i) {
                if (west && i==1) continue; // Overlook advance board.
                float s=west ? r.length()-(7-2*i)*step : (4+2*i)*step;
                if (!owns(s)) continue;
                V3 p=r.surface(s,r.halfWidth+.71f);
                float angle=heading(r.tangent(s).xy());
                V3 approach=r.surface(s-30,r.laneOffset());
                ridgeSignal({out.mesh,pose(p,angle)},heading((approach-p).xy())-angle,i,detail);
            }
        }
    }
}

} // namespace night

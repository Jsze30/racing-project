#include "NSMesh.h"

namespace night {

void parkStripe(Geo g,const StuntPark& park,int detail,V2 a,V2 b,float width,Mat m);

std::span<const Jump> kilnKickers() {
    static constexpr std::array<Jump,4> ramps{{
        {"Kiln Summit",{84,78,0},{-1,0},34,20,28,1.12f,{},-1},
        {"Kiln Terrace",{78,134,0},{-1,0},28,18,22,.84f,{},-1},
        {"Kiln East",{-94,-98,0},{1,0},24,16,18,.76f,{},-1},
        {"Kiln West",{102,-128,0},{-1,0},30,18,24,.98f,{},-1}
    }};
    return ramps;
}

namespace {
constexpr float PipeY=-113;
}

float kilnRise(V2 p) {
    if (p.y>10) {
        // A lower L-shaped deck wraps the summit. Both levels share long
        // descents to the west apron and the loop lane.
        const float apron=smooth(-154,-104,p.x)*smooth(12,60,p.y);
        const float terrace=smooth(30,0,p.x)*smooth(178,148,p.y);
        const float summit=smooth(-20,-48,p.x)*smooth(122,96,p.y);
        return 14*apron*(terrace+summit);
    }
    if (p.y>=-44) return 0;

    // The pipe opens out around the opposing ramps. Its two rollers meet
    // the walls without a seam and leave a level runout for each jump.
    const float x=std::abs(p.x),y=std::abs(p.y-PipeY);
    const float floor=4*smooth(18,0,std::abs(p.x+22))+5.5f*smooth(18,0,std::abs(p.x-22));
    const float foot=20+14*smooth(28,52,x);
    const float wall=11*smooth(114,78,x)*smooth(66,52,y);
    return lerp(floor,wall,smooth(foot,50,y));
}

void kilnPaint(Geo g,const StuntPark& park,RGB color,int detail) {
    if (detail>=2) return;
    const Mat amber{color,.51f,0,.54f,Surface::Marking};
    constexpr Mat white{0xeee9d9,.56f,0,.19f,Surface::Marking};
    auto line=[&](V2 a,V2 b,float width,Mat m) {parkStripe(g,park,detail,a,b,width,m);};

    // Each landing has a broken white threshold and paired guides that
    // continue over the blind crest onto the west descent.
    auto landing=[&](float y,float start,float half) {
        for (float side:{-1.f,1.f}) {
            const float edge=y+half*side;
            line({start+18,edge},{start,edge},.65f,amber);
            line({start,edge},{-104,edge},.48f,white);
            line({-104,edge},{-142,edge},.65f,amber);
            for (int i=0;i<3;++i) {
                const float bar=edge-side*(2+2*i);
                line({start-2,bar},{start-9,bar},.9f,white);
            }
        }
    };
    landing(78,-48,14);
    landing(134,0,10);

    for (float side:{-1.f,1.f}) {
        const float rim=PipeY+51*side;
        line({-96,rim},{96,rim},.78f,amber);
        for (int i=-9;i<=9;++i) {
            const V2 mark{8.f*i,rim-2*side};
            line(mark,mark-V2{0,side*(i%3 ? 4.f : 10.f)},.45f,white);
        }
        for (float x:{-22.f,22.f}) {
            const V2 crest{x,PipeY+side*18};
            line(crest,crest-V2{0,side*9},.52f,white);
        }
    }
}

} // namespace night

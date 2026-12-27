#include "NSMesh.h"

namespace night {

void parkStripe(Geo g,const StuntPark& park,int detail,V2 a,V2 b,float width,Mat m);

namespace {

constexpr float PipeY=-152,PipeRim=62;
constexpr Jump LoopExitRamp{"Kiln Runout",{-46,-6.5f,0},{-1,0},24,24,20,.075f,{},-1};
constexpr Jump SummitRamp{"Kiln Summit",{128,98,0},{-1,0},50,26,40,.48f,{},-1};
constexpr Jump TerraceRamp{"Kiln Terrace",{110,172,0},{-1,0},40,22,32,.30f,{},-1};
constexpr Jump TraverseRamp{"Kiln Traverse",{-126,262,0},{.96f,.28f},44,24,36,.32f,{},-1};
constexpr Jump EastRamp{"Kiln East",{-138,PipeY+17,0},{1,0},36,20,30,.27f,{},-1};
constexpr Jump WestRamp{"Kiln West",{134,PipeY-17,0},{-1,0},30,20,24,.185f,{},-1};
constexpr Jump LowRamp{"Kiln Low",{118,-282,0},{-1,0},32,18,26,.16f,{},-1};
constexpr Jump HighRamp{"Kiln High",{-130,-348,0},{1,0},40,22,32,.61f,{},-1};

} // namespace

std::span<const Jump> kilnKickers() {
    static constexpr std::array ramps{LoopExitRamp,SummitRamp,TerraceRamp,TraverseRamp,EastRamp,WestRamp,LowRamp,HighRamp};
    return ramps;
}

float kilnRise(V2 p) {
    if (p.y>=234) {
        // A diagonal crossing leaves a wide turn at either end of the yard.
        const V2 d=p-TraverseRamp.toe.xy();
        const float s=dot(d,TraverseRamp.direction),across=std::abs(cross(TraverseRamp.direction,d));
        return 14*smooth(64,130,s)*smooth(286,206,s)*smooth(44,16,across);
    }
    if (p.y>20) {
        // Both westbound runs climb to the same shelf. The inner line steps
        // up again to a 34 m summit before the shared descent to the apron.
        const float shelf=16*smooth(54,4,p.x);
        const float summit=18*smooth(4,-40,p.x)*smooth(156,116,p.y);
        return (shelf+summit)*smooth(-192,-104,p.x)*smooth(20,80,p.y)*smooth(234,190,p.y);
    }
    if (p.y>=-50) {
        // Carry the loop lip into a broad second rise. Filling the back of
        // the kicker lets the reverse approach roll down to the loop.
        const float lip=LoopExitRamp.toe.x-LoopExitRamp.length;
        if (p.x>lip) return 0;
        const float h=lerp(LoopExitRamp.rise(LoopExitRamp.length),2.9f,smooth(lip,-138,p.x));
        const float outside=std::abs(p.y-LoopExitRamp.toe.y)-.5f*LoopExitRamp.width;
        return h*smooth(-228,-138,p.x)*smooth(9,0,outside);
    }
    if (p.y>=-254) {
        // Stagger the two lines across one low roller. The 19 m walls
        // flatten at their ends so riders can turn out in either direction.
        const float x=std::abs(p.x),y=std::abs(p.y-PipeY);
        const float roller=5.5f*smooth(64,0,x);
        const float rim=19*smooth(166,100,x)*smooth(102,PipeRim,y);
        return lerp(roller,rim,smooth(30,PipeRim,y));
    }
    if (p.y>=-308)
        return 5*smooth(54,0,p.x)*smooth(-152,-70,p.x)*smooth(26,12,std::abs(p.y-LowRamp.toe.y));
    return 25*smooth(-68,0,p.x)*smooth(174,84,p.x)*smooth(40,13,std::abs(p.y-HighRamp.toe.y));
}

void kilnPaint(Geo g,const StuntPark& park,RGB color,int detail) {
    if (detail>=2) return;
    const Mat amber{color,.51f,0,.54f,Surface::Marking};
    constexpr Mat white{0xeee9d9,.56f,0,.19f,Surface::Marking};
    auto line=[&](V2 a,V2 b,float width,Mat m) {parkStripe(g,park,detail,a,b,width,m);};

    // Extend the kicker's edge stripes across each landing. Broken white
    // thresholds leave the middle clear and visible over a blind crest.
    auto route=[&](const Jump& ramp,float threshold,float end) {
        for (float side:{-1.f,1.f}) {
            const float edge=side*(.5f*ramp.width-.65f);
            const auto at=[&](float s,float inset=0.f) {return ramp.at(s,edge-side*inset).xy();};
            line(at(ramp.length),at(threshold),.48f,amber);
            line(at(threshold),at(end-32),.48f,white);
            line(at(end-32),at(end),.65f,amber);
            for (float inset:{2.f,4.f,6.f})
                line(at(threshold+2,inset),at(threshold+9,inset),.9f,white);
        }
    };
    route(LoopExitRamp,92,168);
    route(SummitRamp,168,302);
    route(TerraceRamp,106,284);
    route(TraverseRamp,130,280);
    route(EastRamp,138,246);
    route(WestRamp,134,242);
    route(LowRamp,118,260);
    route(HighRamp,130,294);

    for (float side:{-1.f,1.f}) {
        const float rim=PipeY+PipeRim*side;
        line({-152,rim},{152,rim},.78f,amber);
        for (int i=-14;i<=14;++i) {
            const V2 mark{10.f*i,rim-2*side};
            line(mark,mark-V2{0,side*(i%3 ? 5.f : 15.f)},.45f,white);
        }
    }
}

} // namespace night

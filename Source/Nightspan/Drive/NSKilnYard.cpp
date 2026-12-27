#include "NSMesh.h"

namespace night {

void parkStripe(Geo g,const StuntPark& park,int detail,V2 a,V2 b,float width,Mat m);
void parkTurn(Geo g,const StuntPark& park,int detail,V2 from,V2 to,V2 forward,float span,Mat paint,bool joinLoop=false);
float parkBank(V2 p,V2 center,float radius,float side);

namespace {

constexpr float PipeY=-152,PipeRim=62;
constexpr float LoopTurn=168,DeckTurn=160,PipeTurn=176,LowTurn=165;
constexpr float LoopY=-6.5f,LedgeY=34,EntryY=LoopY-StuntPark::LaneShift;
constexpr V2 West{-1,0},East{1,0};
constexpr Jump LoopExitRamp{"Kiln Runout",{-46,LoopY,0},West,24,24,20,.105f,{},-1};
constexpr Jump SummitRamp{"Kiln Summit",{128,98,0},West,50,24,36,.36f,{},-1};
constexpr Jump TerraceRamp{"Kiln Terrace",{-124,172,0},East,40,24,32,.27f,{},-1};
constexpr Jump EastRamp{"Kiln East",{-138,PipeY+17,0},East,36,20,30,.27f,{},-1};
constexpr Jump WestRamp{"Kiln West",{134,PipeY-17,0},West,30,20,24,.185f,{},-1};
constexpr Jump LowRamp{"Kiln Low",{118,-282,0},West,32,20,26,.16f,{},-1};
constexpr Jump HighRamp{"Kiln High",{-130,-348,0},East,40,20,32,.43f,{},-1};

constexpr Jump TraverseRamp{"Kiln Traverse",{-126,262,0},{.96f,.28f},44,22,36,.295f,{},-1};
constexpr float NearTurn=-36,FarTurn=240,Offset=52,BackToe=188;
constexpr V2 diagonal(float along,float across) {
    return TraverseRamp.toe.xy()+TraverseRamp.direction*along+right(TraverseRamp.direction)*across;
}
constexpr Jump BackRamp{"Kiln Switchback",{diagonal(BackToe,Offset),0},-TraverseRamp.direction,34,22,26,.21f,{},-1};

// Keep the outgoing tangent flat so drivers can also join from the apron.
float turns(V2 p,float x,float westbound,float eastbound) {
    const float side=p.x<0 ? -1.f : 1.f;
    const float exit=side<0 ? eastbound : westbound;
    const V2 center{side*x,(westbound+eastbound)*.5f};
    return parkBank(p,center,std::abs(westbound-eastbound)*.5f,side)*smooth(10,32,std::abs(p.y-exit));
}

float traverse(V2 p) {
    const V2 d=p-TraverseRamp.toe.xy();
    const float s=dot(d,TraverseRamp.direction),t=cross(TraverseRamp.direction,d);
    // A step up on the outward run, then two rolling crests coming back.
    const float deck=(7*smooth(36,73,s)+6*smooth(93,129,s))*smooth(222,155,s);
    const float waves=4.5f*smooth(166,122,s)*smooth(42,84,s)+2.8f*smooth(-22,10,s)*smooth(64,28,s);
    const bool far=s>(NearTurn+FarTurn)*.5f;
    const float bank=parkBank({s,t},{far ? FarTurn : NearTurn,Offset*.5f},Offset*.5f,far ? 1.f : -1.f);
    return std::max({deck*smooth(27,13,std::abs(t)),waves*smooth(23,11,std::abs(t-Offset)),bank});
}

float decks(V2 p) {
    // The two landings share a hillside. Slow arrivals can climb all the
    // way from the first shelf to the summit, or traverse to the lower deck.
    const float high=(16*smooth(110,40,p.x)+18*smooth(30,-26,p.x))*smooth(-154,-52,p.x);
    const float low=16*smooth(-108,-28,p.x)*smooth(151,55,p.x);
    const float h=lerp(high,low,smooth(112,158,p.y))*smooth(48,83,p.y)*smooth(214,186,p.y);
    return std::max(h,turns(p,DeckTurn,SummitRamp.toe.y,TerraceRamp.toe.y));
}

float loopReturn(V2 p) {
    // The fast line continues straight into the reserved runout. Turn before
    // it for the balance ledge and rollers leading back to the loop.
    const float lip=LoopExitRamp.toe.x-LoopExitRamp.length;
    if (p.x<=lip && p.y<15) {
        const float h=lerp(LoopExitRamp.rise(LoopExitRamp.length),2.3f,smooth(lip,-108,p.x));
        return h*smooth(-165,-128,p.x)*smooth(21,12,std::abs(p.y-LoopY));
    }
    const float across=std::abs(p.y-LedgeY);
    const float ledge=3.5f*smooth(-154,-110,p.x)*smooth(26,-26,p.x)*smooth(14,5,across);
    const float rollers=3*smooth(10,40,p.x)*smooth(80,52,p.x)+2*smooth(72,98,p.x)*smooth(142,112,p.x);
    const float lane=p.x<0 ? LoopY : EntryY;
    const float side=p.x<0 ? -1.f : 1.f;
    const float bank=parkBank(p,{side*LoopTurn,(lane+LedgeY)*.5f},(LedgeY-lane)*.5f,side);
    return std::max({ledge,rollers*smooth(14,8,across),bank*smooth(15,34,p.y)*smooth(48,35,p.y)});
}

float halfPipe(V2 p) {
    // Both lines drop into the same channel. The narrow spine between
    // them runs out before the turns, and the walls stay open at both ends.
    const float x=std::abs(p.x),y=std::abs(p.y-PipeY);
    const float catches=(2.5f+2.8f*smooth(8,56,x))*smooth(116,73,x);
    const float spine=3.5f*smooth(11,3,y)*smooth(96,48,x);
    const float rim=19*smooth(166,100,x)*smooth(102,PipeRim,y);
    return std::max(lerp(catches+spine,rim,smooth(30,PipeRim,y)),
                    turns(p,PipeTurn,WestRamp.toe.y,EastRamp.toe.y));
}

} // namespace

std::span<const Jump> kilnKickers() {
    static constexpr std::array ramps{LoopExitRamp,SummitRamp,TerraceRamp,TraverseRamp,BackRamp,
                                      EastRamp,WestRamp,LowRamp,HighRamp};
    return ramps;
}

float kilnRise(V2 p) {
    if (p.y>=214) return traverse(p);
    if (p.y>48) return decks(p);
    if (p.y>=-50) return loopReturn(p);
    if (p.y>=-254) return halfPipe(p);

    // The short westbound pair of rollers sets up a longer eastbound jump.
    const float low=3.3f*smooth(98,54,p.x)*smooth(-32,10,p.x)+2.4f*smooth(-6,-56,p.x)*smooth(-137,-84,p.x);
    const float high=(12*smooth(-102,-53,p.x)+13*smooth(-46,12,p.x))*smooth(151,38,p.x);
    const float bank=turns(p,LowTurn,LowRamp.toe.y,HighRamp.toe.y)*smooth(-254,-268,p.y);
    return std::max({low*smooth(26,12,std::abs(p.y-LowRamp.toe.y)),
                     high*smooth(40,13,std::abs(p.y-HighRamp.toe.y)),bank});
}

void kilnPaint(Geo g,const StuntPark& park,RGB color,int detail) {
    if (detail>=2) return;
    const Mat amber{color,.51f,0,.54f,Surface::Marking};
    constexpr Mat white{0xeee9d9,.56f,0,.17f,Surface::Marking};
    auto line=[&](V2 a,V2 b,float width,Mat m) {parkStripe(g,park,detail,a,b,width,m);};
    auto bend=[&](V2 from,V2 to,V2 along,float span) {parkTurn(g,park,detail,from,to,along,span,amber);};
    // Pick the lane up at the last bend. White thresholds mark the catch,
    // then paired bars call out the turn before it disappears over a crest.
    auto route=[&](const Jump& ramp,float start,float threshold,float end) {
        for (float side:{-1.f,1.f}) {
            const float edge=side*(.5f*ramp.width-.65f);
            const auto at=[&](float s,float inset=0.f) {return ramp.at(s,edge-side*inset).xy();};
            if (start<-6) line(at(start),at(-6),.48f,amber);
            line(at(ramp.length),at(threshold),.48f,amber);
            line(at(threshold),at(end-32),.48f,white);
            line(at(end-32),at(end),.48f,amber);
            for (float inset:{2.f,4.f,6.f})
                line(at(threshold+2,inset),at(threshold+9,inset),.9f,white);
            for (float s:{end-37,end-32}) line(at(s,1),at(s,5),.84f,white);
        }
    };
    auto circuit=[&](const Jump& west,const Jump& east,float x,float westCatch,float eastCatch) {
        route(west,west.toe.x-x,westCatch,west.toe.x+x);
        route(east,-x-east.toe.x,eastCatch,x-east.toe.x);
        const float span=.5f*west.width-.65f;
        bend({-x,west.toe.y},{-x,east.toe.y},West,span);
        bend({x,east.toe.y},{x,west.toe.y},East,span);
    };
    circuit(SummitRamp,TerraceRamp,DeckTurn,88,96);
    circuit(WestRamp,EastRamp,PipeTurn,68,72);
    circuit(LowRamp,HighRamp,LowTurn,68,78);
    route(TraverseRamp,NearTurn,73,FarTurn);
    route(BackRamp,BackToe-FarTurn,BackToe-122,BackToe-NearTurn);
    bend(diagonal(FarTurn,0),diagonal(FarTurn,Offset),TraverseRamp.direction,10.35f);
    bend(diagonal(NearTurn,Offset),diagonal(NearTurn,0),BackRamp.direction,10.35f);

    route(LoopExitRamp,-6,56,LoopTurn+LoopExitRamp.toe.x);
    bend({-LoopTurn,LoopY},{-LoopTurn,LedgeY},West,11.35f);
    parkTurn(g,park,detail,{LoopTurn,LedgeY},{LoopTurn,EntryY},East,8,amber,true);
    for (float side:{-1.f,1.f}) {
        // Flare to meet the outer edges of the west runout without closing
        // the branch. The inner line of the fork leads to the balance ledge.
        line({-LoopTurn,LoopY+side*11.35f},{-park.half.x,LoopY+side*17},.48f,amber);
        line({-LoopTurn,LedgeY+side*11.35f},{-112,LedgeY+side*8},.48f,amber);
        line({-112,LedgeY+side*8},{LoopTurn,LedgeY+side*8},.48f,amber);
        line({-128,LedgeY+side*5},{-12,LedgeY+side*5},.55f,white);
        for (float x:{40.f,98.f}) line({x,LedgeY+side*3},{x,LedgeY+side*7},.8f,white);

        line({-81,PipeY+side*3},{81,PipeY+side*3},.58f,amber);
        const float rim=PipeY+PipeRim*side;
        line({-152,rim},{152,rim},.78f,amber);
        for (int i=-14;i<=14;++i) {
            const V2 mark{10.f*i,rim-2*side};
            line(mark,mark-V2{0,side*(i%3 ? 5.f : 15.f)},.45f,white);
        }
    }
}

} // namespace night

#include "NSMesh.h"

namespace night {

void parkStripe(Geo g,const StuntPark& park,int detail,V2 a,V2 b,float width,Mat m);
void parkTurn(Geo g,const StuntPark& park,int detail,V2 from,V2 to,V2 forward,float span,Mat paint,bool joinLoop=false);
float parkBank(V2 p,V2 center,float radius,float side);

namespace {

constexpr float EntryY=-6,ExitY=EntryY+StuntPark::LaneShift,ReturnY=-68;
constexpr float TerraceY=78,SpineY=44;
constexpr V2 WestTurn{-186,(ExitY+ReturnY)*.5f},EastTurn{208,(EntryY+ReturnY)*.5f};
constexpr V2 Bowl{-190,(TerraceY+SpineY)*.5f},EastPocket{226,Bowl.y};
constexpr float WestRadius=ExitY-WestTurn.y,EastRadius=EntryY-EastTurn.y;
constexpr float BowlRadius=TerraceY-Bowl.y;
constexpr V2 West{-1,0},East{1,0};

// All four avenue lips end 16 m before the edge of the street. A long
// approach gives the crossing its height without pitching fast cars skyward.
constexpr Jump Crossing{"Breakwater Crossing",{92,ExitY,0},West,62,20,24,.17f,{},-1};
constexpr Jump Return{"Breakwater Return",{-104,ReturnY,0},East,74,20,28,.16f,{},-1};
constexpr Jump Terrace{"Breakwater Terrace",{208,TerraceY,0},West,32,18,22,.255f,{},-1};
constexpr Jump BowlJump{"Breakwater Bowl",{78,TerraceY,5.5f},West,48,18,20,.145f,{},-1};
constexpr Jump Spine{"Breakwater Spine",{-99,SpineY,0},East,69,18,24,.16f,{},-1};

float landing(float x,float across) {
    return 4*smooth(16,42,x)*smooth(128,68,x)*smooth(22,11,std::abs(across));
}

} // namespace

std::span<const Jump> breakwaterKickers() {
    static constexpr std::array kickers{Crossing,Return,Terrace,BowlJump,Spine};
    return kickers;
}

float breakwaterRise(V2 p) {
    if (p.x>0) {
        if (p.y<0) {
            // Leave the approach perfectly level from the gate to the loop.
            const float turn=parkBank(p,EastTurn,EastRadius,1)*smooth(-16,-38,p.y);
            return std::max(landing(p.x,p.y-ReturnY),turn);
        }

        // The first terrace catches the short jump. A second shelf carries
        // the next launch over the traffic and straight into the bowl.
        const float step=4.25f*smooth(176,152,p.x)+(BowlJump.toe.z-4.25f)*smooth(126,94,p.x);
        const float deck=step*smooth(14,30,p.x)*smooth(24,11,std::abs(p.y-TerraceY));

        // On the way back, balance on the narrow flat top or use either flank.
        const float across=std::abs(p.y-SpineY);
        const float ledge=2.8f*smooth(102,136,p.x)*smooth(204,174,p.x)*smooth(14,5,across);
        const float pocket=parkBank(p,EastPocket,BowlRadius,1)*smooth(74,55,p.y);
        return std::max({deck,landing(p.x,across),ledge,pocket});
    }

    const float run=-p.x;
    const float turn=parkBank(p,WestTurn,WestRadius,-1)*smooth(38,22,p.y);
    const float crossing=landing(run,p.y-ExitY);
    if (p.y<=20) return std::max(turn,crossing);

    // A rounded end links the two halves of the bowl. The central spine
    // falls away before the turn so both lanes can carve the same wall.
    const float radius=len(V2{std::min(0.f,p.x-Bowl.x),p.y-Bowl.y});
    const float wall=7*smooth(76,148,run)*smooth(18,38,radius)*smooth(49,38,radius)*smooth(20,36,p.y);
    const float spine=3.4f*smooth(88,122,run)*smooth(190,154,run)*smooth(12,3,std::abs(p.y-Bowl.y));
    const float shelf=5.5f*smooth(16,42,run)*smooth(151,78,run)*smooth(22,10,std::abs(p.y-TerraceY));
    return std::max({turn,crossing,wall,spine,shelf});
}

void breakwaterPaint(Geo g,const StuntPark& park,RGB color,int detail) {
    if (detail>=2) return;
    const Mat teal{color,.51f,0,.54f,Surface::Marking};
    constexpr Mat white{0xe7e7d9,.56f,0,.17f,Surface::Marking};
    auto line=[&](V2 a,V2 b,float width,Mat m) {parkStripe(g,park,detail,a,b,width,m);};
    auto turn=[&](float x,float from,float to,V2 forward,float span) {
        parkTurn(g,park,detail,{x,from},{x,to},forward,span,teal);
    };
    auto straight=[&](float from,float to,float y,float span) {
        for (float side:{-1.f,1.f}) line({from,y+side*span},{to,y+side*span},.48f,teal);
    };
    // White pairs frame the catch and give a braking reference before each turn.
    auto receive=[&](const Jump& ramp,float end) {
        const float span=.5f*ramp.width-.65f;
        straight(ramp.direction.x*18,end,ramp.toe.y,span);
        for (float side:{-1.f,1.f}) for (float s:{46.f,50.f,122.f,126.f}) {
            const float edge=ramp.toe.y+side*span,x=ramp.direction.x*s;
            line({x,edge-side},{x,edge-side*5},.84f,white);
        }
    };

    receive(Crossing,WestTurn.x);
    turn(WestTurn.x,ExitY,ReturnY,West,9.35f);
    straight(WestTurn.x,Return.toe.x-6,ReturnY,9.35f);
    receive(Return,EastTurn.x);
    parkTurn(g,park,detail,{EastTurn.x,ReturnY},{EastTurn.x,EntryY},East,9.35f,teal,true);

    straight(Terrace.toe.x-Terrace.length,BowlJump.toe.x+6,TerraceY,8.35f);
    receive(BowlJump,Bowl.x);
    turn(Bowl.x,TerraceY,SpineY,West,8.35f);
    straight(Bowl.x,Spine.toe.x-6,SpineY,8.35f);
    receive(Spine,EastPocket.x);
    turn(EastPocket.x,SpineY,TerraceY,East,8.35f);
    straight(EastPocket.x,Terrace.toe.x+6,TerraceY,8.35f);
    for (float side:{-1.f,1.f}) {
        for (float x:{152.f,148.f,98.f,94.f})
            line({x,TerraceY+side*3},{x,TerraceY+side*7},.84f,white);
        line({-108,Bowl.y+side*3},{-170,Bowl.y+side*3},.53f,teal);
        line({119,SpineY+side*5},{189,SpineY+side*5},.53f,white);
    }
}

} // namespace night

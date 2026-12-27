#include "NSMesh.h"

namespace night {

void parkStripe(Geo g,const StuntPark& park,int detail,V2 a,V2 b,float width,Mat m);

namespace {

constexpr float EntryY=-6, ExitY=EntryY+StuntPark::LaneShift, ReturnY=-68;
constexpr V2 WestTurn{-186,(ExitY+ReturnY)*.5f}, EastTurn{194,(EntryY+ReturnY)*.5f};
constexpr float WestRadius=ExitY-WestTurn.y, EastRadius=EntryY-EastTurn.y;
constexpr float BankRim=20;
constexpr V2 Bowl{-222,78};
constexpr float BowlRim=20, BowlOuter=30;

// The outer bank continues onto both straights, with a flat apron inside.
// On the east side it fades out before crossing the loop's starting lane.
float bank(V2 p,V2 center,float radius,float side) {
    const float along=side*(p.x-center.x);
    if (along<=-52) return 0;
    const float offset=len(V2{std::max(0.f,along),p.y-center.y})-radius;
    return 8.5f*smooth(-52,0,along)*smooth(4,BankRim-1,offset)*smooth(32,BankRim+1,offset);
}

} // namespace

std::span<const Jump> breakwaterKickers() {
    static constexpr std::array<Jump,4> kickers{{
        {"Breakwater Crossing",{92,ExitY,0},{-1,0},32,20,20,.15f,{},-1},
        {"Breakwater Return",{-92,ReturnY,0},{1,0},32,20,20,.15f,{},-1},
        {"Breakwater Terrace",{238,Bowl.y,0},{-1,0},32,20,24,.8f,{},-1},
        {"Breakwater Bowl",{-54,Bowl.y,0},{-1,0},28,18,18,.54f,{},-1}
    }};
    return kickers;
}

float breakwaterRise(V2 p) {
    if (p.x>0) {
        if (p.y<0) return bank(p,EastTurn,EastRadius,1)*smooth(-18,-38,p.y);

        // Two shelves and a long descent to the avenue. The second takeoff
        // is across the street, on the same axis as the terrace.
        const float deck=8*smooth(152,128,p.x)+8*smooth(116,90,p.x);
        return deck*smooth(20,60,p.x)*smooth(32,13,std::abs(p.y-Bowl.y));
    }
    if (p.y<=Bowl.y-BowlOuter) return bank(p,WestTurn,WestRadius,-1);

    // The low landing rolls down between the walls into the closed end.
    const float radius=len(V2{std::min(0.f,p.x-Bowl.x),p.y-Bowl.y});
    const float deck=6*smooth(-104,-136,p.x)*smooth(-206,-166,p.x);
    const float wall=10*smooth(-98,-140,p.x)*smooth(BowlOuter,BowlRim+1,radius);
    return lerp(deck,wall,smooth(8,BowlRim-1,radius));
}

void breakwaterPaint(Geo g,const StuntPark& park,RGB color,int detail) {
    if (detail>=2) return;
    const Mat teal{color,.51f,0,.54f,Surface::Marking};
    constexpr Mat white{0xe7e7d9,.56f,0,.17f,Surface::Marking};
    auto line=[&](V2 a,V2 b,float width,Mat m) {parkStripe(g,park,detail,a,b,width,m);};
    auto arc=[&](V2 center,float radius,float start,float sweep,float width,Mat m) {
        const int steps=int(std::ceil(radius*std::abs(sweep)/2));
        V2 a=center+dir(start)*radius;
        for (int i=1;i<=steps;++i) {
            const V2 b=center+dir(start+sweep*i/steps)*radius;
            line(a,b,width,m);
            a=b;
        }
    };

    // Match the kicker edge paint where the west bend feeds the return.
    constexpr float guide=10.f-.65f;
    for (float side:{-1.f,1.f}) {
        const float out=ExitY+side*guide,back=ReturnY-side*guide;
        line({-22,out},{WestTurn.x,out},.48f,teal);
        arc(WestTurn,WestRadius+side*guide,Pi*.5f,Pi,.48f,teal);
        line({WestTurn.x,back},{-98,back},.48f,teal);
        line({22,back},{EastTurn.x,back},.48f,teal);
        arc(EastTurn,EastRadius+side*guide,-Pi*.5f,Pi*.62f,.48f,teal);
        for (float x:{66.f,70.f,134.f,138.f}) {
            line({-x,out-side*2},{-x,out-side*7},.84f,white);
            line({x,back+side*2},{x,back+side*7},.84f,white);
        }

        const float rim=WestTurn.y+side*(WestRadius+BankRim);
        line({WestTurn.x+48,rim},{WestTurn.x,rim},.72f,teal);

        const float edge=Bowl.y+13*side;
        line({152,edge},{24,edge},.62f,teal);
        for (float x:{126.f,119.f,88.f,85.f,65.f,62.f,-138.f,-141.f,-161.f,-164.f})
            line({x,Bowl.y+side*4},{x,Bowl.y+side*(x>0 ? 12 : 8)},.84f,white);

        const float wall=Bowl.y+side*BowlRim;
        line({-100,wall},{Bowl.x,wall},.72f,teal);
        for (float x=Bowl.x+8;x<=-104;x+=8)
            line({x,edge},{x-4,edge},.4f,white);
    }
    arc(WestTurn,WestRadius+BankRim,Pi*.5f,Pi,.72f,teal);
    line({EastTurn.x-48,ReturnY-BankRim},{EastTurn.x,ReturnY-BankRim},.72f,teal);
    arc(EastTurn,EastRadius+BankRim,-Pi*.5f,Pi*.5f,.72f,teal);
    arc(Bowl,BowlRim,Pi*.5f,Pi,.72f,teal);
    for (int i=0;i<5;++i) arc(Bowl,13,Pi*(.55f+i*.2f),Pi*.1f,.4f,white);
}

} // namespace night

#include "NSMesh.h"

namespace night {

void parkStripe(Geo g,const StuntPark& park,int detail,V2 a,V2 b,float width,Mat m);

namespace {

constexpr float TerraceY=-66, BowlY=72;
constexpr float BowlTurn=74, BowlRim=23, BowlOuter=36;

// The shorter wall leaves a level turn-in from the loop side of the yard.
constexpr float bowlStart(float side) {return side<0 ? -6.f : -30.f;}

} // namespace

std::span<const Jump> breakwaterKickers() {
    static constexpr std::array<Jump,2> kickers{{
        {"Breakwater Terrace",{78,TerraceY,0},{-1,0},32,20,26,1.04f,{},-1},
        {"Breakwater Bowl",{-76,BowlY,0},{1,0},26,16,20,.8f,{},-1}
    }};
    return kickers;
}

float breakwaterRise(V2 p) {
    if (p.y<TerraceY+40) {
        // Two climbs separated by a level shelf. The full landing runs from
        // x=-25 to -78 before rolling down to the western perimeter.
        const float climb=8*smooth(26,8,p.x)+10*smooth(-1,-25,p.x);
        return climb*smooth(-112,-78,p.x)*smooth(40,14,std::abs(p.y-TerraceY));
    }
    if (p.y<=BowlY-BowlOuter || p.x<=bowlStart(1)) return 0;

    // Continue the two banks around a common semicircle at the far end.
    const float y=p.y-BowlY;
    const float radius=p.x<=BowlTurn ? std::abs(y) : len(V2{p.x-BowlTurn,y});
    const float start=bowlStart(y);
    return 12*smooth(start,start+32,p.x)*smooth(8,BowlRim-1,radius)*smooth(BowlOuter,BowlRim+1,radius);
}

void breakwaterPaint(Geo g,const StuntPark& park,RGB color,int detail) {
    if (detail>=2) return;
    const Mat teal{color,.51f,0,.54f,Surface::Marking};
    constexpr Mat white{0xe7e7d9,.56f,0,.17f,Surface::Marking};
    auto line=[&](V2 a,V2 b,float width,Mat m) {parkStripe(g,park,detail,a,b,width,m);};

    for (float side:{-1.f,1.f}) {
        // Edge guides carry over both climbs. Paired bars pick out the
        // touchdown area from above without closing off the downhill exit.
        const float edge=TerraceY+13*side;
        line({24,edge},{-108,edge},.62f,teal);
        for (float x:{6.f,1.f,-29.f,-32.f,-71.f,-74.f})
            line({x,TerraceY+6*side},{x,TerraceY+12*side},.84f,white);

        const float start=bowlStart(side);
        line({start,BowlY+side*BowlRim},{BowlTurn,BowlY+side*BowlRim},.72f,teal);
        for (float x=BowlTurn-4;x>=start;x-=8)
            line({x,BowlY+side*15},{x+4,BowlY+side*15},.4f,white);
    }

    const V2 center{BowlTurn,BowlY};
    V2 a{0,-1};
    // Six dashes with a gap at each join to the straight banks.
    for (int i=1;i<=52;++i) {
        const V2 b=dir(Pi*(i/52.f-.5f));
        line(center+a*BowlRim,center+b*BowlRim,.72f,teal);
        if ((i-1)%8>=4) line(center+a*15,center+b*15,.4f,white);
        a=b;
    }
}

} // namespace night

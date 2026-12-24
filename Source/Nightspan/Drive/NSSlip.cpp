#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat salt{0xeee9d5,.48f,0,.105f,Surface::Marking};
constexpr Mat ochre{0xffb43f,.49f,0,.16f,Surface::Marking};
constexpr Mat marketBlue{0x298cb5,.53f,0,.12f,Surface::Marking};
constexpr Mat iron{0x344349,.45f,.57f};
constexpr V3 forward{1,0,0}, across{0,1,0};

// Sample the worn strip of the road paint texture, with the grain along the stroke.
void stroke(Geo g,V3 a,V3 b,V3 c,V3 d,Mat m,float length) {
    const float t=length/3.2f;
    g.panel(a,b,c,d,m,{.336f,0},{.336f,t},{.738f,t},{.738f,0});
}

void bar(Geo g,float x,float y,float length,float width,Mat m,float z=0) {
    const V3 p{x,y,z},u{length*.5f,0,0},v{0,width*.5f,0};
    if (m.surface!=Surface::Marking) g.quad(p-u-v,p+u-v,p+u+v,p-u+v,m);
    else if (length>=width) stroke(g,p-u-v,p+u-v,p+u+v,p-u+v,m,length);
    else stroke(g,p+u-v,p+u+v,p-u+v,p-u-v,m,width);
}

// Split heads leave a narrow sightline on the lip center even in the wet.
void head(Geo g,Mat paint) {
    for (float side:{-1.f,1.f}) {
        const V3 tip{1.35f,.07f*side,0},wing{-1.3f,1.51f*side,0};
        const V3 depth{.86f,0,0};
        const V3 a=side>0 ? tip : wing,b=side>0 ? wing : tip;
        stroke(g,a-depth,a,b,b-depth,paint,3.f);
    }
}

// Flush dock lights have two small glass ports separated by a load bearing rib.
void inset(Geo g,int detail,bool amber) {
    const Mat lens=amber ? lit(0xffa73b,6.f) : lit(0x75e6ff,5.f);
    if (detail) {
        bar(g,0,0,.54f,.126f,lens,.003f);
        return;
    }
    bar(g,0,0,.81f,.25f,iron,-.004f);
    for (float side:{-1.f,1.f}) {
        bar(g,.15f*side,0,.255f,.13f,lens,.003f);
        bar(g,.35f*side,0,.036f,.14f,steel(0x97a7a9));
    }
}

// Bin exchange pads sit outside the traffic lane. The white and blue forked
// fish match the incoming catch and empty bin stencils respectively.
void washPad(Geo g,bool returns) {
    for (float side:{-1.f,1.f}) {
        bar(g,0,side*1.38f,6.2f,.09f,marketBlue);
        for (float end:{-1.f,1.f})
            bar(g,3.05f*end,side*1.01f,.1f,.6f,salt);
    }
    g.text({-1.38f,0,0},across,forward,returns ? "EMPTIES" : "RIMEHOOK",.91f,salt,.31f);
    g.text({-2.31f,0,0},across,forward,returns ? "RETURN" : "ICE",.69f,marketBlue,.36f);
    const Mat ink=returns ? marketBlue : salt;
    g.quad({.9f,-.18f,0},{1.54f,-.51f,0},{1.54f,.51f,0},{.9f,.18f,0},ink);
    g.tri({1.62f,-.49f,0},{2.52f,0,0},{1.62f,.49f,0},ink);
    g.tri({.19f,-.54f,0},{.81f,0,0},{.42f,0,0},ink);
    g.tri({.42f,0,0},{.81f,0,0},{.19f,.54f,0},ink);
    bar(g,1.95f,-.095f,.13f,.13f,iron,.004f);
    // Slotted wash-down grate just beyond the pad.
    bar(g,3.56f,0,.36f,2.47f,iron,-.004f);
    for (int i=-8;i<=8;++i)
        bar(g,3.56f,.14f*i,.247f,.069f,Mat{0x141e24,.76f});
}

} // namespace

void slipGeometry(Tile& out,const City&,const Cell& cell,int detail) {
    constexpr auto& jump=Jumps[0];
    constexpr float edge=jump.width*.5f;
    constexpr float radius=35.f;
    constexpr float lip=jump.toe.y-jump.length;
    constexpr float entry=lip-880.f+radius,exit=lip-460.f-radius;
    if (out.mesh.layout || cell.x!=cellCoord(jump.toe.x) || cell.y<cellCoord(350.f) ||
        cell.y>cellCoord(884.f)) return;

    // All stations are in metres from the lip, projected down to the flat quay.
    // Both access turns and the straight lie in one column of streaming cells.
    const Frame frame{{jump.toe.x,lip,Shelf+.008f},{jump.direction,0},{right(jump.direction),0},Up};
    Geo lane{out.mesh,frame};
    const float lo=lip-(cell.y+1)*CellSize,hi=lip-cell.y*CellSize;
    auto owns=[&](float s){return s>lo && s<=hi;};
    auto stripe=[&](float a,float b,float offset,float width,Mat m) {
        a=std::max(lo,a);
        b=std::min(hi,b);
        if (b>a) bar(lane,(a+b)*.5f,offset,b-a,width,m);
    };

    // Follow the surveyed 35 m turns. End the paint on the shelf, before
    // the change in level at Shore Street and the existing crossing bars.
    for (float sign:{-1.f,1.f}) {
        const float s=sign<0 ? entry : exit;
        if (!owns(s)) continue;
        Geo bend=lane.local({s,-radius,0});
        auto point=[&](float angle,float offset) {
            return V3{V2{std::sin(angle),std::cos(angle)}*(radius+offset),0};
        };
        constexpr int steps=18;
        for (int i=0;i<steps;++i) {
            const float a=(i+(sign<0 ? -steps : 0))*Pi/(2*steps),b=a+Pi/(2*steps);
            for (float side:{-1.f,1.f}) {
                const float y=edge*side;
                stroke(bend,point(a,y-.09f),point(b,y-.09f),point(b,y+.09f),point(a,y+.09f),
                       salt,(radius+y)*(b-a));
                if (i%6==3) inset(bend.local(point(a,y+.34f*side),-a),detail,false);
            }
            if (i==4 || i==12) head(bend.local(point(a,0),-a),salt);
        }
        Geo gate=bend.local({sign*radius,0,0},-sign*Pi*.5f);
        for (float side:{-1.f,1.f}) {
            bar(gate,sign*9.5f,side*edge,19.f,.18f,salt);
            bar(gate,sign*9.5f,side*(edge+.32f),19.f,.24f,marketBlue);
            inset(gate.local({sign*17.7f,side*(edge+.67f),0}),detail,false);
        }
        head(gate.local({sign*5.f,0,0}),salt);
        if (detail<2)
            gate.text({sign*13.f,0,0},across,forward,sign<0 ? "BALLAST CUT" : "STOP",
                      3.4f,salt,sign<0 ? .107f : .2f);
    }

    for (float side:{-1.f,1.f}) {
        const float y=side*edge;
        stripe(entry,-50,y,.18f,salt);
        stripe(-50,-jump.length-.4f,y,.18f,ochre);
        stripe(36,exit,y,.18f,salt);
        // The final amber pair is still on concrete, clear of the wedge.
        for (float s:{-172.f,-156.f,-140.f,-124.f,-108.f,-92.f,-76.f,-60.f,-48.f,-40.f,-33.f,
                      36.f,50.f,70.f,90.f,110.f,130.f,146.f,162.f})
            if (owns(s)) inset(lane.local({s,y+.34f*side,0}),detail,s<0 ? s>=-50 : s>=70);
        for (int i=0;i<10;++i) {
            const float s=-46.f+i*1.34f;
            if (!owns(s)) continue;
            Geo hatch=lane.local({s,y+side*1.08f,0},side*.82f);
            bar(hatch,0,0,1.19f,.27f,ochre);
        }
    }

    // The leading pair of bars marks the exact distance back from the lip.
    constexpr std::string_view countdown[]{"150 M","100 M","50 M"};
    for (int i=0;i<3;++i) {
        const float s=-150.f+i*50.f;
        if (!owns(s)) continue;
        for (float side:{-1.f,1.f}) for (int j=0;j<3-i;++j)
            bar(lane,s-j*.77f,1.87f*side,.38f,.97f,ochre);
        if (detail<2) lane.text({s-2.f,0,0},across,forward,countdown[i],3.8f,salt,.13f);
    }
    for (float s:{-165.f,-130.f,-87.f,-66.f,-42.f,-37.f})
        if (owns(s)) head(lane.local({s,0,0}),s<-50 ? salt : ochre);
    if (detail<2 && owns(-119)) {
        lane.text({-119,0,0},across,forward,"MIN",3.6f,ochre,.16f);
        lane.text({-114,0,0},across,forward,"65 MPH",4.2f,salt,.14f);
    }
    if (!detail) {
        if (owns(-141)) washPad(lane.local({-141,-5.3f,0}),false);
        if (owns(92)) washPad(lane.local({92,-5.3f,0}),true);
    }

    // Paired range marks bracket the touchdown spread. Leave the middle
    // open so the driver can judge drift relative to both rails in flight.
    for (int i=0;i<=8;++i) {
        const float s=40.f+i*10.f;
        if (!owns(s)) continue;
        constexpr std::string_view marks[]{"40","60","80","100","120"};
        for (float side:{-1.f,1.f}) {
            bar(lane,s,side*(i%2 ? 2.12f : 1.82f),i%2 ? .19f : .38f,i%2 ? .54f : 1.14f,salt);
            if (!(i%2) && detail<2)
                lane.text({s,side*3.97f,0},across,forward,marks[i/2],2.8f,ochre,.19f);
        }
    }

    // Slow traffic peels left to Ballast. The dotted escape lane continues
    // straight for hard landings, ending well ahead of the Ladle barriers.
    if (detail<2 && owns(75)) lane.text({75,0,0},across,forward,"SLOW",4.3f,ochre,.19f);
    if (detail<2 && owns(132)) lane.text({132,0,0},across,forward,"BALLAST",4.1f,salt,.14f);
    if (owns(148)) head(lane.local({148,0,0},-.34f),salt);
    if (owns(165)) head(lane.local({165,0,0},-.42f),salt);
    for (int i=0;i<12;++i) {
        const float s=exit+6+i*10;
        for (float side:{-1.f,1.f}) {
            if (side<0 && i<2) continue;
            stripe(s,s+4,side*edge,.16f,ochre);
        }
    }
    for (float s:{240.f,268.f,286.f,296.f,302.f}) {
        if (!owns(s)) continue;
        for (float side:{-1.f,1.f}) bar(lane,s,side*1.59f,.44f,1.52f,ochre);
    }
}

} // namespace night

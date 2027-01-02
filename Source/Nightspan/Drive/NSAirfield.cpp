#include "NSMesh.h"
#include "NSSkyport.h"
#include "NSSpeedway.h"

namespace night {
namespace skyport {

static constexpr float LaneHalf=.5f*(Runways[1].a.y-Runways[0].a.y); // Runway centre to the middle line.

float Loop::turn() {
    static const float angle=std::acos((LaneHalf+flare)/(radius+flare));
    return angle;
}

V2 Loop::point(float s,float u,V2 quarter) {
    const float end=flare*turn();
    V2 p;
    if (s<end) {
        const float a=s/flare;
        p=V2{center-(radius+flare)*std::sin(turn()),LaneHalf+flare}+V2{std::sin(a),-std::cos(a)}*(flare-u);
    } else {
        p=V2{center,0}+dir(Pi*.5f+turn()-(s-end)/radius)*(radius+u);
    }
    return {p.x*quarter.x,middle+p.y*quarter.y};
}

float rise(V2 p) {
    const V2 d{std::abs(p.x)-Loop::center,std::abs(p.y-Loop::middle)};
    const float u=len(d)-Loop::radius;
    if (u<=-Loop::half || u>=Loop::half+Loop::verge) return 0;
    const float past=Pi*.5f+Loop::turn()-heading(d);
    if (past<=0) return 0;
    // The bank steepens toward the rim, so the faster line lies higher up.
    const float t=std::min(1.f,(u+Loop::half)/(2*Loop::half));
    return Loop::height*smooth(0,.75f,past)*t*t*smooth(Loop::verge,1.2f,u-Loop::half);
}

} // namespace skyport

namespace {
using namespace skyport;

constexpr Mat asphalt{0xc3c6ca,.42f,0,0,Surface::Asphalt};
constexpr Mat shoulder{0xacafb3,.5f,0,0,Surface::Asphalt};
constexpr Mat apron{0x6c6f71,.55f,-4.f-float(Cover::Count),0,Surface::Concrete},runway{0x6c6f71,.55f,-5.f-float(Cover::Count),0,Surface::Concrete};
constexpr Mat concrete{0x6c6f71,.55f,0,0,Surface::Concrete};
constexpr Mat soil{0x5b553b,.88f,0,0,Surface::Rock};
constexpr Mat white{0xe5e4d9,.42f,0,.065f,Surface::Marking};
constexpr Mat yellow{0xf0b02c,.42f,0,.07f,Surface::Marking};
constexpr Mat red{0xc23a2c,.44f,0,.05f,Surface::Marking};
constexpr Mat black{0x1d2024,.5f,0,0,Surface::Marking};
constexpr float paveLift=.004f,joinLift=.008f,paintLift=.012f; // Two grounds at one height would flicker.
constexpr float runwayHalf=.5f*Runway::width;
constexpr float taxiHalf=12,laneHalf=22;

float lattice(int x,int y) {
    return float(mixBits(std::uint32_t(x)*0x9e3779b9u^std::uint32_t(y)*0x85ebca6bu)>>8)*(1.f/16777216.f);
}

// Tires leave their rubber where they first touch down and spin up.
float rubber(V2 p) {
    float dark=0;
    for (const Runway& r:Runways) {
        const float across=std::abs(p.y-r.a.y);
        if (across>runwayHalf) continue;
        const float d=std::min(p.x-r.a.x,r.b.x-p.x);
        const float along=smooth(60,330,d)*smooth(1250,520,d);
        const float gear=std::exp(-(across-4.6f)*(across-4.6f)/30.f);
        dark=std::max(dark,(r.planes ? .92f : .72f)*along*gear*(.7f+.3f*patchy(p,61)));
        // Cars keep a pale groove along the rest of the empty pair.
        if (!r.planes) dark=std::max(dark,.24f*gear);
    }
    return dark;
}

// Fuel and hydraulics drip where the aircraft stop.
float oil(V2 p) {
    float soaked=.12f*smooth(.5f,.9f,patchy(p,17));
    for (const Stand& stand:Stands) {
        const Airframe& body=airframe(stand.craft);
        const V2 d=p-stand.nose-V2{0,body.nose};
        soaked=std::max(soaked,.85f-len(V2{d.x/19,d.y/26}));
    }
    return soaked;
}

enum class Finish : std::uint8_t {Paint,Pavement,Slab};

struct Patch {
    std::vector<V2> outline; // Convex, either winding.
    Mat mat;
    Finish finish=Finish::Paint;
    int detail=2; // Coarsest tile that still draws it.
    float lift=paintLift;
    V2 low{}; // Its corner, where the paver began with the first strip.
    bool along=false; // The strips run east.
};

// The whole plan is laid out once, then clipped to each streamed cell.
struct Plan {
    std::vector<Patch> patches;
    std::unordered_map<int,std::vector<int>> cells;

    void add(std::vector<V2> outline,Mat mat,int detail=2,Finish finish=Finish::Paint,float lift=paintLift) {
        float area=0;
        for (std::size_t i=1;i+1<outline.size();++i) area+=cross(outline[i]-outline[0],outline[i+1]-outline[0]);
        if (area<0) std::reverse(outline.begin(),outline.end());
        V2 lo=outline[0],hi=lo;
        for (V2 p:outline) {
            lo={std::min(lo.x,p.x),std::min(lo.y,p.y)};
            hi={std::max(hi.x,p.x),std::max(hi.y,p.y)};
        }
        for (int y=cellCoord(lo.y);y<=cellCoord(hi.y);++y)
            for (int x=cellCoord(lo.x);x<=cellCoord(hi.x);++x) cells[cellKey(x,y)].push_back(int(patches.size()));
        patches.push_back({std::move(outline),mat,finish,detail,lift,lo,hi.x-lo.x>hi.y-lo.y});
    }

    void box(V2 lo,V2 hi,Mat mat,int detail=2,Finish finish=Finish::Paint,float lift=paintLift) {
        add({lo,{hi.x,lo.y},hi,{lo.x,hi.y}},mat,detail,finish,lift);
    }

    void line(V2 a,V2 b,float width,Mat mat,int detail=1,float lift=paintLift) {
        const V2 side=right(unit(b-a))*(width*.5f);
        add({a-side,b-side,b+side,a+side},mat,detail,Finish::Paint,lift);
    }

    void stroke(const std::vector<V2>& path,float width,Mat mat,int detail=1,bool closed=false,float lift=paintLift) {
        const int n=int(path.size());
        auto side=[&](int i) {
            const V2 p=path[i];
            const V2 in=i ? unit(p-path[i-1]) : closed ? unit(p-path[n-2]) : unit(path[1]-p);
            const V2 out=i+1<n ? unit(path[i+1]-p) : closed ? unit(path[1]-p) : in;
            const V2 bisector=unit(in+out,in);
            return right(bisector)*(width*.5f/std::max(.4f,dot(bisector,in)));
        };
        for (int i=0;i+1<n;++i) {
            const V2 a=side(i),b=side(i+1);
            add({path[i]-a,path[i+1]-b,path[i+1]+b,path[i]+a},mat,detail,Finish::Paint,lift);
        }
    }

    // Fill the inside corner between two square edges with a sweeping radius.
    void fillet(V2 corner,V2 toward,float radius,Mat mat,Finish finish) {
        const V2 center=corner+toward*radius;
        constexpr int steps=8;
        for (int i=0;i<steps;++i) {
            auto at=[&](int k) {
                const float a=Pi*.5f*k/steps;
                return center-V2{toward.x*std::cos(a),toward.y*std::sin(a)}*radius;
            };
            add({corner,at(i),at(i+1)},mat,2,finish,joinLift);
        }
    }
};

// Runway numerals, drawn as strokes in a box 4 wide and 9 high.
std::vector<std::vector<V2>> numeral(char c) {
    auto arc=[](V2 center,V2 radii,float from,float to) {
        std::vector<V2> path;
        constexpr int steps=14;
        for (int i=0;i<=steps;++i) {
            const V2 d=dir(radians(lerp(from,to,float(i)/steps)));
            path.push_back(center+V2{d.x*radii.x,d.y*radii.y});
        }
        return path;
    };
    auto join=[](std::vector<V2> a,std::initializer_list<V2> b) {
        a.insert(a.end(),b);
        return a;
    };
    switch (c) {
        case '0': return {join(join(arc({0,2.4f},{1.45f,1.65f},0,180),{}),{{-1.45f,-2.4f}}),
                          join(arc({0,-2.4f},{1.45f,1.65f},180,360),{{1.45f,2.4f}})};
        case '2': return {join(arc({0,2.4f},{1.45f,1.65f},170,-35),{{-1.35f,-4.05f},{1.95f,-4.05f}})};
        case '7': return {{{-1.9f,4.05f},{1.45f,4.05f},{-.55f,-4.5f}}};
        case '9': return {arc({0,1.95f},{1.45f,2.1f},0,360),
                          join({{1.45f,1.95f},{1.45f,-2.4f}},{{1.1f,-3.55f},{0,-4.05f},{-1.f,-3.7f},{-1.45f,-2.8f}})};
        case 'L': return {{{-1.4f,4.5f},{-1.4f,-4.05f},{1.9f,-4.05f}}};
        case 'C': return {join({{1.45f,1.9f}},{}),join(arc({0,2.4f},{1.45f,1.65f},-10,180),{{-1.45f,-2.4f}}),
                          arc({0,-2.4f},{1.45f,1.65f},180,370)};
        case 'R': return {{{-1.4f,-4.5f},{-1.4f,4.5f}},
                          {{-1.4f,4.05f},{.2f,4.05f},{1.1f,3.7f},{1.45f,2.9f},{1.45f,1.5f},{1.1f,.65f},{.2f,.3f},{-1.4f,.3f}},
                          {{.1f,.3f},{1.65f,-4.5f}}};
        default: return {};
    }
}

void runwayPaint(Plan& plan,const Runway& r,std::string_view west,std::string_view east) {
    for (const bool first:{true,false}) {
        const V2 threshold=first ? r.a : r.b,ahead{first ? 1.f : -1.f,0};
        auto at=[&](float d,float across) {return threshold+ahead*d+right(ahead)*across;};
        auto bar=[&](float from,float to,float across,float width) {
            plan.box(at(from,across-width*.5f),at(to,across+width*.5f),white);
        };
        bar(0,2.4f,0,2*runwayHalf-2);
        for (int i=0;i<8;++i) for (float side:{-1.f,1.f}) bar(8,50,side*(2.7f+3.4f*i),1.8f);
        // Read from the approach: the number stands beyond its letter.
        const auto label=first ? west : east;
        auto glyph=[&](char c,float d,float across,float size) {
            for (auto path:numeral(c)) {
                if (path.size()<2) continue;
                for (V2& p:path) p=at(d+p.y*size,across+p.x*size);
                plan.stroke(path,.9f*size,white,2,len2(path.front()-path.back())<.01f);
            }
        };
        glyph(label[2],70,0,1.9f);
        glyph(label[0],98,-5.2f,1.9f);
        glyph(label[1],98,5.2f,1.9f);
        for (float side:{-1.f,1.f}) {
            bar(400,460,side*14,9);
            for (const auto& [d,bars]:{std::pair{180.f,3},std::pair{300.f,3},std::pair{560.f,2},std::pair{680.f,2},
                                       std::pair{800.f,1},std::pair{920.f,1}})
                for (int i=0;i<bars;++i) bar(d,d+22.5f,side*(11+3.3f*i),1.8f);
        }
    }
    for (float side:{-1.f,1.f}) {
        const float y=r.a.y+side*(runwayHalf-1.2f);
        plan.box({r.a.x,y-.5f},{r.b.x,y+.5f},white);
    }
    for (float x=r.a.x+130;x+36<r.b.x-125;x+=61) plan.box({x,r.a.y-.45f},{x+36.6f,r.a.y+.45f},white);
}

// Yellow centre line between black borders, as on pale concrete.
void guide(Plan& plan,const std::vector<V2>& path,bool border) {
    if (border) plan.stroke(path,.75f,black,0,false,.009f);
    plan.stroke(path,.32f,yellow);
}

void holdShort(Plan& plan,V2 center,V2 ahead,float half) {
    // Two solid lines on the taxiway side, two broken ones toward the runway.
    const V2 side=right(ahead);
    for (int i=0;i<4;++i) {
        const V2 p=center+ahead*(.9f*i);
        if (i<2) plan.line(p-side*half,p+side*half,.32f,yellow);
        else for (float s=-half;s<half;s+=1.8f) plan.line(p+side*s,p+side*std::min(half,s+.9f),.32f,yellow,0);
    }
}

void crossing(Plan& plan,float x,float north,float south,float half,float radius,Mat mat,Finish finish) {
    plan.box({x-half,north},{x+half,south},mat,2,finish,joinLift);
    for (float side:{-1.f,1.f}) {
        plan.fillet({x+side*half,north},{side,1},radius,mat,finish);
        plan.fillet({x+side*half,south},{side,-1},radius,mat,finish);
        plan.line({x+side*(half-.8f),north+radius},{x+side*(half-.8f),south-radius},.32f,yellow);
    }
}

std::vector<V2> ring(V2 center,float radius,int steps) {
    std::vector<V2> path;
    for (int i=0;i<=steps;++i) path.push_back(center+dir(Tau*i/steps)*radius);
    return path;
}

void rotorPads(Plan& plan) {
    constexpr Mat green{0x254b48,.58f,0,.03f,Surface::Marking},blue{0x243e54,.58f,0,.03f,Surface::Marking};
    constexpr Mat ivory{0xf3f1df,.42f,0,.24f,Surface::Marking},aqua{0x6ee5ec,.42f,0,.26f,Surface::Marking};
    constexpr float ink=paintLift+.008f; // The anti-skid coat is already at paintLift.
    auto surface=[&](V2 c,float r,float flat,Mat color) {
        plan.add({c+V2{-flat,-r},c+V2{flat,-r},c+V2{r,-flat},c+V2{r,flat},
                  c+V2{flat,r},c+V2{-flat,r},c+V2{-r,flat},c+V2{-r,-flat}},color);
    };
    auto headingMarks=[&](const CraftPad& pad,float scale) {
        const V2 ahead=dir(pad.yaw)*scale,wing=right(ahead)*3.2f;
        for (float y:{19.f,21.5f}) {
            const V2 p=pad.p.xy()+ahead*y;
            plan.stroke({p-wing,p+ahead*1.6f,p+wing},.8f*scale,yellow,2,false,ink);
        }
    };

    // The large octagon takes the tail of the heaviest helicopter with its hub over the H.
    constexpr V2 h=Helipad.p.xy();
    surface(h,27.5f,11.4f,green);
    plan.stroke(ring(h,16,80),1.2f,yellow,2,true,ink);
    for (float s:{-1.f,1.f}) plan.line(h+V2{s*4.5f,-7.5f},h+V2{s*4.5f,7.5f},3,ivory,2,ink);
    plan.box(h-V2{3,1.5f},h+V2{3,1.5f},ivory,2,Finish::Paint,ink);
    for (int i=0;i<8;++i) {
        const V2 d=dir(Helipad.yaw+i*Pi/4),side=right(d),edge=h+d*25.6f;
        plan.line(edge-side*9,edge+side*9,.56f,ivory,2,ink);
        if (i) plan.line(h+d*17.4f,h+d*(i%2 ? 19.2f : 21.f),i%2 ? .36f : .8f,ivory,1,ink);
    }
    headingMarks(Helipad,1);

    // Four corner brackets around the drone's aiming point.
    constexpr V2 d=DronePad.p.xy();
    surface(d,7,4.8f,blue);
    plan.stroke(ring(d,2.4f,4),.38f,ivory,2,true,ink);
    for (int i=0;i<4;++i) {
        const V2 a=dir(DronePad.yaw+i*Pi/2),b=right(a);
        plan.stroke({d+a*6+b*1.6f,d+a*6+b*4.3f,d+a*4.3f+b*6,d+a*1.6f+b*6},.34f,aqua,2,false,ink);
        plan.line(d+a*.45f,d+a*1.24f,.22f,aqua,1,ink);
        if (i) plan.line(d+a*3,d+a*4.4f,.32f,ivory,1,ink);
    }
    headingMarks(DronePad,.2f);

    // Leave a break in the safety hatching between the two pads.
    for (float s:{-1.f,1.f}) {
        const V2 p=d+V2{11,s*2};
        for (float x:{-1.6f,1.6f}) plan.line(p+V2{x,0},p+V2{x,s*11},.18f,yellow);
        for (int i=0;i<5;++i) {
            const V2 q=p+V2{0,s*(1.5f+2*i)};
            plan.line(q-V2{1.2f,1.2f},q+V2{1.2f,1.2f},.4f,yellow);
        }
    }
}

Plan layout() {
    Plan plan;
    constexpr Mat scuff{0x8c8f93,.4f,0,12,Surface::Asphalt};
    constexpr Mat scrub{runway.color,runway.rough,runway.metal-.62f,0,Surface::Concrete};
    using enum Finish;
    // Runways with their shoulders. Lateral strips carry the rubber and the wheel tracks.
    constexpr float bands[]{-37.5f,-30,-22,-14,-9,-4.6f,0,4.6f,9,14,22,30,37.5f};
    for (const Runway& r:Runways) {
        for (std::size_t i=0;i+1<std::size(bands);++i) {
            const bool edge=i==0 || i+2==std::size(bands);
            plan.box({r.a.x,r.a.y+bands[i]},{r.b.x,r.a.y+bands[i+1]},edge ? shoulder : runway,2,edge ? Pavement : Slab,paveLift);
        }
        for (float side:{-1.f,1.f}) {
            const float y=r.a.y+side*37.5f;
            plan.box({r.a.x,std::min(y,y+side*1.8f)},{r.b.x,std::max(y,y+side*1.8f)},soil,1,Pavement,.002f);
        }
        // Overrun with chevrons. On the empty pair it runs on into the loop.
        const float reach=r.planes ? 90 : 135;
        for (float side:{-1.f,1.f}) {
            const float x=side*r.b.x;
            plan.box({x,r.a.y-runwayHalf},{x+side*reach,r.a.y+runwayHalf},shoulder,2,Pavement,paveLift);
            for (float d=6;d<(r.planes ? 60 : 34);d+=26) for (float wing:{-1.f,1.f}) {
                const V2 tip{x+side*(d+24),r.a.y},tail{x+side*d,r.a.y+wing*24};
                plan.add({tip,tail,tail-V2{side*3.2f,0},tip-V2{side*3.2f,0}},yellow);
            }
        }
    }
    runwayPaint(plan,Runways[0],"09L","27R");
    runwayPaint(plan,Runways[1],"09C","27C");
    runwayPaint(plan,Runways[2],"09R","27L");

    // Between the empty pair.
    for (float x:InfieldLinks) {
        const float north=Runways[0].a.y+runwayHalf,south=Runways[1].a.y-runwayHalf;
        crossing(plan,x,north,south,20,34,asphalt,Pavement);
        guide(plan,{{x,north},{x,south}},false);
        holdShort(plan,{x,north+44},{0,-1},19);
        holdShort(plan,{x,south-44},{0,1},19);
    }
    for (float x:NorthLinks) {
        const float north=Runways[1].a.y+runwayHalf;
        crossing(plan,x,north,NorthLane-taxiHalf,14,11,asphalt,Pavement);
        guide(plan,{{x,north},{x,NorthLane}},false);
    }
    plan.box({-1000,NorthLane-taxiHalf},{1100,NorthLane+taxiHalf},asphalt,2,Pavement,paveLift);
    guide(plan,{{-1000,NorthLane},{1100,NorthLane}},false);
    plan.box({-1001.5f,NorthLane-taxiHalf-1.5f},{1100,NorthLane+taxiHalf+1.5f},soil,1,Pavement,.002f);
    for (float side:{-1.f,1.f}) plan.line({-1000,NorthLane+side*11.2f},{1100,NorthLane+side*11.2f},.3f,yellow);

    // Parallel taxiway, the crossings and runway 3's entries.
    const float field=Runways[2].a.y-runwayHalf;
    plan.box({-1760,Taxiway-22},{1760,Taxiway+22},shoulder,2,Pavement,.003f);
    plan.box({-1761.5f,Taxiway-23.5f},{1761.5f,Taxiway+23.5f},soil,1,Pavement,.002f);
    plan.box({-1700,Taxiway-15},{1700,Taxiway+15},asphalt,2,Pavement,paveLift);
    for (float side:{-1.f,1.f}) {
        plan.box({side*1700,Taxiway-15},{side*1752,Taxiway+15},asphalt,2,Pavement,paveLift);
        for (float d:{14.1f,14.7f}) plan.line({-1752,Taxiway+side*d},{1752,Taxiway+side*d},.28f,yellow);
    }
    guide(plan,{{-1752,Taxiway},{1752,Taxiway}},false);
    auto swing=[&](V2 corner,V2 from,V2 to,float radius,const Mat* rubbed=nullptr) {
        // A turn between two centre lines, tangent to both.
        const V2 center=corner+(from+to)*radius;
        const auto arc=[&](float r) {
            std::vector<V2> path;
            for (int i=0;i<=12;++i) {
                const float a=Pi*.5f*i/12;
                path.push_back(center-(to*std::cos(a)+from*std::sin(a))*r);
            }
            return path;
        };
        guide(plan,arc(radius),false);
        // Twin wheels scrub around the bend.
        if (rubbed) for (float d:{-3.3f,-2.5f,2.4f,3.2f}) plan.stroke(arc(radius+d),.42f,*rubbed,1,false,.009f);
    };
    for (float x:RunwayLinks) {
        crossing(plan,x,Taxiway+15,field,LinkHalf,28,asphalt,Pavement);
        guide(plan,{{x,Taxiway},{x,field+runwayHalf}},false);
        holdShort(plan,{x,field-24},{0,1},LinkHalf-1);
        for (float side:{-1.f,1.f}) {
            swing({x,Taxiway},{side,0},{0,1},38,&scuff);
            if (std::abs(x)<1600 || side*x<0) swing({x,Runways[2].a.y},{side,0},{0,-1},46);
        }
    }

    // Concrete aprons: the terminal, the hangars, the airship hangar and the lane that joins them.
    const float laneNorth=ApronLane-laneHalf,laneSouth=ApronLane+laneHalf;
    plan.box({-1700,laneNorth},{1640,laneSouth},apron,2,Slab,paveLift);
    const float gates=Terminal.center.y+Terminal.half.y;
    plan.box({-430,gates},{630,laneNorth},apron,2,Slab,paveLift);
    const float doors=Hangars[0].center.y+Hangars[0].half.y;
    const float apronEnd=Helipad.p.x+35;
    plan.box({Hangars[0].center.x-Hangars[0].half.x-20,doors},{apronEnd,laneNorth},apron,2,Slab,paveLift);
    // Keep service yards and trees out of the heavy helicopter's chase view beside the hangar.
    plan.box({Hangars[2].center.x+Hangars[2].half.x,doors-20},{apronEnd,doors},apron,2,Slab,paveLift);
    if (skyport::RotorcraftEnabled) rotorPads(plan);
    const Site shed=AirshipHangar;
    plan.box({shed.center.x-shed.half.x-10,shed.center.y+shed.half.y},{shed.center.x+shed.half.x+10,laneNorth},
             apron,2,Slab,paveLift);
    // Freight yards at both ends of the terminal, the airship hangar's mouth and the tower's forecourt.
    plan.box(placed(-785,4052),{-610,laneNorth},apron,2,Slab,paveLift);
    plan.box(placed(630,4052),{850,laneNorth},apron,2,Slab,paveLift);
    plan.box({shed.center.x+shed.half.x-1,shed.center.y-46},{shed.center.x+shed.half.x+80,laneNorth},apron,2,Slab,joinLift);
    for (int i=0;i<24;++i)
        plan.add({Tower.center,Tower.center+dir(Tau*i/24)*27,Tower.center+dir(Tau*(i+1)/24)*27},apron,2,Slab,paveLift);
    plan.box(placed(Tower.center.x-6,3530),{Tower.center.x+6,Tower.center.y-26},asphalt,2,Pavement,paveLift);
    // Short drives from the Perimeter Road to the airship hangar's side doors. The other hangars have a concrete forecourt.
    for (float x:{shed.center.x-82.5f,shed.center.x+67.5f})
        plan.box(placed(x-7,4046),{x+7,shed.center.y-shed.half.y},asphalt,2,Pavement,paveLift);
    guide(plan,{{-1690,ApronLane},{1630,ApronLane}},true);
    plan.line({-1700,laneSouth-.8f},{1640,laneSouth-.8f},.32f,yellow);
    for (float x:ApronLinks) {
        crossing(plan,x,laneSouth,Taxiway-15,LinkHalf,24,asphalt,Pavement);
        guide(plan,{{x,ApronLane},{x,Taxiway}},false);
        for (float side:{-1.f,1.f}) {
            swing({x,Taxiway},{side,0},{0,-1},38,&scuff);
            swing({x,ApronLane},{side,0},{0,1},38);
        }
    }
    for (const Stand& stand:Stands) {
        const Airframe& body=airframe(stand.craft);
        const float x=stand.nose.x,stop=stand.nose.y+4,tail=stand.nose.y+body.nose+body.tail;
        guide(plan,{{x,stop},{x,ApronLane}},true);
        for (float side:{-1.f,1.f}) swing({x,ApronLane},{side,0},{0,-1},36,&scrub);
        plan.line({x-3.5f,stop},{x+3.5f,stop},.5f,yellow);
        // A stain has more shape than the corners of the apron can tell.
        const V2 spill{x,stand.nose.y+body.nose};
        for (int i=0;i<12;++i) {
            const auto rim=[&](int k) {return spill+V2{std::cos(Tau*k/12)*17,std::sin(Tau*k/12)*23};};
            plan.add({spill,rim(i),rim(i+1)},apron,2,Slab,.007f);
        }
        // Red corners keep vehicles out from under the wings.
        for (float side:{-1.f,1.f}) {
            const float edge=x+side*std::min(43.f,body.halfSpan+6);
            plan.stroke({{edge-side*9,tail+6},{edge,tail+6},{edge,tail-5}},.3f,red);
            plan.stroke({{edge-side*9,stand.nose.y+2},{edge,stand.nose.y+2},{edge,stand.nose.y+13}},.3f,red);
        }
        // Black field with the stand number, read by an arriving crew.
        const V2 sign{x,tail+17};
        plan.box(sign-V2{4.6f,2.9f},sign+V2{4.6f,2.9f},black,1,Paint,.014f);
    }
    // Service road behind the tails, with the broken edges of an apron roadway.
    for (float y:{placed(4206),placed(4214)}) for (float x=-424;x<620;x+=4) plan.box({x,y-.12f},{x+2,y+.12f},white,0);
    for (float x=-420;x<620;x+=9) plan.box(placed(x,4209.92f),placed(x+3,4210.08f),white,0);
    for (const Site& hangar:Hangars) {
        const V2 door{hangar.center.x,doors};
        guide(plan,{door,{door.x,ApronLane}},true);
        for (float side:{-1.f,1.f}) swing({door.x,ApronLane},{side,0},{0,-1},36);
    }
    guide(plan,{{shed.center.x,shed.center.y+shed.half.y},{shed.center.x,ApronLane}},true);

    // Airship field: a pad under each mast, the swing circle and the lane to it.
    for (V2 mast:Masts) {
        for (int i=0;i<24;++i)
            plan.add({mast,mast+dir(Tau*i/24)*27,mast+dir(Tau*(i+1)/24)*27},apron,2,Slab,paveLift);
        for (int i=0;i<48;++i) {
            const V2 a=dir(Tau*i/48),b=dir(Tau*(i+1)/48);
            plan.add({mast+a*72,mast+b*72,mast+b*80,mast+a*80},shoulder,2,Pavement,paveLift);
        }
        plan.stroke(ring(mast,24,48),.5f,yellow,2,true);
        plan.stroke(ring(mast,76,72),.35f,yellow,1,true);
        for (int i=0;i<4;++i) plan.line(mast+dir(Tau*i/4)*8,mast+dir(Tau*i/4)*21,.5f,white);
        plan.box({mast.x-7,NorthLane+taxiHalf},{mast.x+7,mast.y-20},shoulder,2,Pavement,.003f);
        plan.box({mast.x-7,NorthLane-taxiHalf},{-990,NorthLane+taxiHalf},asphalt,2,Pavement,.0035f);
    }

    // Compass rose and handling circle on the open east pad.
    const V2 rose=placed(1230,3600);
    plan.box(rose-V2{170,100},rose+V2{170,100},apron,2,Slab,paveLift);
    plan.box({rose.x-60,NorthLane+taxiHalf},{rose.x-32,rose.y-100},asphalt,2,Pavement,paveLift);
    plan.box({1090,NorthLane-taxiHalf},{rose.x-32,NorthLane+taxiHalf},asphalt,2,Pavement,paveLift);
    plan.stroke(ring(rose,40,72),.6f,white,2,true);
    plan.stroke(ring(rose,30,60),.3f,white,1,true);
    plan.stroke(ring(rose,78,96),.45f,yellow,2,true);
    for (int i=0;i<36;++i) {
        const V2 d=dir(Tau*i/36);
        plan.line(rose+d*(i%9 ? i%3 ? 37.f : 34.f : 18.f),rose+d*40,i%9 ? .3f : .8f,i==27 ? red : white);
    }

    // Paving out to every lowered kerb, so a car never has to cross the turf to reach the field.
    constexpr float walk=10.2f; // Half an avenue and its walk.
    for (const Opening& gate:Openings) {
        const float half=gate.width*.5f;
        if (gate.p.y<placed(3600)) {
            const float edge=NorthLane+taxiHalf;
            plan.box({gate.p.x-half,edge-.5f},{gate.p.x+half,placed(3520)-walk},asphalt,2,Pavement,paveLift);
            for (float side:{-1.f,1.f}) plan.fillet({gate.p.x+side*half,edge},{side,1},16,asphalt,Pavement);
        } else if (gate.p.y>placed(4550)) {
            const float edge=Runways[2].a.y+37.5f;
            plan.box({gate.p.x-half,edge-.5f},{gate.p.x+half,placed(4600)-walk},shoulder,2,Pavement,paveLift);
            for (float side:{-1.f,1.f}) plan.fillet({gate.p.x+side*half,edge},{side,1},20,shoulder,Pavement);
        } else if (std::abs(gate.p.x)>1800) {
            const float side=gate.p.x<0 ? -1.f : 1.f,road=side<0 ? -1870+walk : 1930-walk;
            const float inner=gate.p.y>placed(4450) ? side*(1700+89) : side*1630;
            plan.box({std::min(road,inner),gate.p.y-half},{std::max(road,inner),gate.p.y+half},shoulder,2,Pavement,.003f);
        }
    }
    const float forecourt=placed(4035)+walk;
    for (const Site& hangar:Hangars)
        plan.box({hangar.center.x-13,forecourt},{hangar.center.x+13,hangar.center.y-hangar.half.y+1},apron,2,Slab,paveLift);
    plan.box({shed.center.x-20,forecourt},{shed.center.x+20,shed.center.y-shed.half.y+1},apron,2,Slab,paveLift);
    plan.box(placed(Masts[1].x+26,3683),placed(-800-walk,3697),shoulder,2,Pavement,.003f);
    plan.box(placed(1000+walk,3675),placed(rose.x-169,3700),apron,2,Slab,paveLift);
    return plan;
}

const Plan& plan() {
    static const Plan laid=layout();
    return laid;
}

// Cut a convex outline to an axis-aligned box.
void clip(std::vector<V2>& polygon,std::vector<V2>& scratch,V2 lo,V2 hi) {
    auto cut=[&](auto distance) {
        if (polygon.empty()) return;
        scratch.clear();
        V2 a=polygon.back();
        for (V2 b:polygon) {
            const float u=distance(a),v=distance(b);
            if (u*v<0) scratch.push_back(lerp(a,b,u/(u-v)));
            if (v>=0) scratch.push_back(b);
            a=b;
        }
        polygon.swap(scratch);
    };
    cut([&](V2 p){return p.x-lo.x;});
    cut([&](V2 p){return hi.x-p.x;});
    cut([&](V2 p){return p.y-lo.y;});
    cut([&](V2 p){return hi.y-p.y;});
}

V2 textureUV(const Cell& cell,V2 p,Surface surface) {
    const float scale=surface==Surface::Asphalt ? .25f : surface==Surface::Marking ? 1/3.2f :
                      surface==Surface::Rock ? TurfGrain : 1/6.4f;
    return (p-cellCenter(cell.x,cell.y))*scale;
}

Mat weathered(V2 p,const Patch& patch) {
    Mat mat=patch.mat;
    if (patch.finish==Finish::Paint) return mat;
    const float broad=patchy(p,93)-.5f,fine=patchy(p+V2{311,97},23)-.5f;
    mat.color=tint(mat.color,1+.13f*broad+.09f*fine);
    if (patch.finish==Finish::Slab) mat.metal-=.95f*(mat.metal==runway.metal ? rubber(p) : oil(p));
    else if (mat.surface==Surface::Asphalt && !patch.outline.empty()) {
        // Paved like a race track, in strips of 4 m with a seam between them, and without the cracks of a street.
        const V2 q=p-patch.low;
        mat.glow=12+.25f*(patch.along ? q.y : q.x);
        mat.metal=(patch.along ? p.x : p.y)/128;
    }
    return mat;
}

void paving(Geo g,const Cell& cell,int detail) {
    const auto it=plan().cells.find(cellKey(cell.x,cell.y));
    if (it==plan().cells.end()) return;
    const V2 origin{cell.x*CellSize,cell.y*CellSize};
    const int steps=detail==0 ? 8 : detail==1 ? 4 : 2;
    const float pitch=CellSize/steps;
    std::vector<V2> outline,piece,scratch;
    for (int id:it->second) {
        const Patch& patch=plan().patches[id];
        if (patch.detail<detail) continue;
        const bool paint=patch.finish==Finish::Paint;
        // Lines need more clearance from the pavement as depth precision drops.
        const float z=Shelf+patch.lift*(detail==2 ? 3.f : 1.f);
        outline=patch.outline;
        clip(outline,scratch,origin,origin+V2{CellSize,CellSize});
        auto fill=[&](const std::vector<V2>& p) {
            if (p.size()<3) return;
            const auto first=std::uint32_t(g.mesh.vertices.size());
            for (V2 q:p) g.vertex({q,z},Up,textureUV(cell,q,patch.mat.surface),weathered(q,patch));
            for (std::uint32_t i=2;i<p.size();++i) g.face(first,first+i-1,first+i);
        };
        if (outline.size()<3) continue;
        if (paint) {
            fill(outline);
            continue;
        }
        V2 lo=outline[0],hi=lo;
        for (V2 p:outline) {
            lo={std::min(lo.x,p.x),std::min(lo.y,p.y)};
            hi={std::max(hi.x,p.x),std::max(hi.y,p.y)};
        }
        const int x0=std::max(0,int((lo.x-origin.x)/pitch)),x1=std::min(steps-1,int((hi.x-origin.x)/pitch));
        const int y0=std::max(0,int((lo.y-origin.y)/pitch)),y1=std::min(steps-1,int((hi.y-origin.y)/pitch));
        for (int y=y0;y<=y1;++y) for (int x=x0;x<=x1;++x) {
            const V2 corner=origin+V2{x*pitch,y*pitch};
            piece=outline;
            clip(piece,scratch,corner,corner+V2{pitch,pitch});
            fill(piece);
        }
    }
}

void standNumbers(Geo g,const Cell& cell) {
    for (std::size_t i=0;i<Stands.size();++i) {
        const Airframe& body=airframe(Stands[i].craft);
        const V2 p{Stands[i].nose.x,Stands[i].nose.y+body.nose+body.tail+17};
        if (cellCoord(p.x)!=cell.x || cellCoord(p.y)!=cell.y) continue;
        g.text({p,Shelf+.022f},{1,0,0},{0,-1,0},"A"+std::to_string(i+1),4.4f,yellow,.7f);
    }
}

void loops(Tile& out,const Cell& cell,int detail) {
    const V2 middle=cellCenter(cell.x,cell.y);
    if (std::abs(middle.x)<1370 || middle.y>placed(3640)) return;
    Geo g{out.mesh};
    const int rows=detail==2 ? 32 : detail==1 ? 64 : 128;
    constexpr float fineU[]{-30,-25,-20,-15,-10,-5,0,5,10,15,20,25,30},coarseU[]{-30,-15,0,10,20,30};
    const std::span<const float> across=detail ? std::span<const float>(coarseU) : std::span<const float>(fineU);
    const float length=Loop::length(),step=length/rows,circle=Loop::flare*Loop::turn();
    for (V2 quarter:{V2{1,1},V2{1,-1},V2{-1,1},V2{-1,-1}}) {
        if (quarter.x*middle.x<0) continue;
        const bool flip=quarter.x*quarter.y>0;
        auto vertex=[&](float s,float u,Mat mat,float lift) {
            const V2 p=Loop::point(s,u,quarter);
            constexpr float e=.4f;
            const V3 normal{(rise(p-V2{e,0})-rise(p+V2{e,0}))/(2*e),(rise(p-V2{0,e})-rise(p+V2{0,e}))/(2*e),1};
            return g.vertex({p,Shelf+rise(p)+lift},unit(normal),textureUV(cell,p,mat.surface),mat);
        };
        auto strip=[&](float s0,float s1,float u0,float u1,auto mat,float lift) {
            const auto a=vertex(s0,u0,mat(s0,u0),lift);
            vertex(s1,u0,mat(s1,u0),lift);
            vertex(s1,u1,mat(s1,u1),lift);
            vertex(s0,u1,mat(s0,u1),lift);
            if (flip) {g.face(a,a+1,a+2);g.face(a,a+2,a+3);}
            else {g.face(a,a+2,a+1);g.face(a,a+3,a+2);}
        };
        auto plain=[](Mat mat) {return [mat](float,float) {return mat;};};
        for (int i=0;i<rows;++i) {
            const float s0=i*step,s1=(i+1)*step,mid=(s0+s1)*.5f;
            const V2 owner=Loop::point(mid,0,quarter);
            if (cellCoord(owner.x)!=cell.x || cellCoord(owner.y)!=cell.y) continue;
            if (!g.mesh.layout) {
                const float base=detail==2 ? .018f : .006f;
                auto pave=[&](float s,float u) {
                    const V2 p=Loop::point(s,u,quarter);
                    Mat mat=weathered(p,{{},asphalt,Finish::Pavement});
                    // The racing line darkens as it climbs the bank and drops to the exit.
                    const float line=lerp(-8.f,14.f,smooth(circle-60,circle+220,s));
                    mat.color=mixColor(mat.color,0x3a3d43,.34f*std::exp(-(u-line)*(u-line)/70));
                    mat.glow=12+.25f*(u+30);
                    mat.metal=s/128;
                    return mat;
                };
                for (std::size_t j=0;j+1<across.size();++j) strip(s0,s1,across[j],across[j+1],pave,base);
                const float ink=base+(detail==2 ? .02f : .008f);
                // Subdivide paint across the pavement's own rows, so it cannot sink into the bank.
                for (float edge:{-28.7f,28.7f}) strip(s0,s1,edge-.25f,edge+.25f,plain(white),ink);
                if (detail<2) strip(s0,s1,-.16f,.16f,plain(yellow),ink);
            }
            if (s0<circle) continue;
            // Turf bank behind the rim, then the wall along its crest.
            if (!g.mesh.layout) {
                constexpr float slope[]{30,31.4f,34.5f,37.5f,41,44};
                for (int j=0;j<5;++j)
                    strip(s0,s1,slope[j],slope[j+1],[&](float,float) {
                        return j ? MownGrass : concrete;
                    },.004f);
            }
            const int parts=detail==0 ? 2 : 1;
            for (int k=0;k<parts;++k) {
                const V2 p=Loop::point(lerp(s0,s1,float(k)/parts),30.5f,quarter);
                const V2 q=Loop::point(lerp(s0,s1,float(k+1)/parts),30.5f,quarter);
                const float height=smooth(.02f,1.6f,std::min(rise(p),rise(q)))*.95f;
                if (height<.12f) continue;
                const float z=Shelf+std::min(rise(p),rise(q))-.12f;
                Geo wall=g.local({(p+q)*.5f,z},heading(q-p));
                solidBox(wall,{0,0,.5f*height},{len(q-p)+.02f,.42f,height},concrete);
                if (g.mesh.layout) continue;
                const float inside=flip ? -1.f : 1.f;
                wall.box({0,inside*.22f,height-.09f},{len(q-p)+.02f,.035f,.075f},lit(0x48dcff,2.6f));
                if (detail<2 && (i+k)%2==0) {
                    // Lit arrows point through the turn.
                    const float way=1;
                    for (float x:{-.55f,.15f}) {
                        const float y=inside*.232f;
                        auto at=[&](float along,float up) {return V3{way*(x+along),y,height*.44f+up};};
                        const Mat arrow=lit(0xffc65a,3.2f);
                        for (float up:{-1.f,1.f}) {
                            const V3 a=at(0,up*.24f),b=at(.2f,up*.24f),c=at(.5f,0),d=at(.3f,0);
                            if ((up>0)==(inside>0)) wall.quad(a,d,c,b,arrow);
                            else wall.quad(a,b,c,d,arrow);
                        }
                    }
                }
            }
        }
    }
}

// Flush lamps down the middle of the paving, white on runways and green on the taxiways.
void insetLights(Geo g,const Cell& cell,int detail) {
    const V2 lo{cell.x*CellSize,cell.y*CellSize},hi=lo+V2{CellSize,CellSize};
    auto row=[&](float y,float from,float to,float pitch,Mat lamp) {
        if (y<lo.y || y>=hi.y) return;
        for (int i=int(std::ceil((std::max(from,lo.x)-from)/pitch));from+i*pitch<std::min(to,hi.x);++i) {
            const float x=from+i*pitch,r=detail==2 ? .34f : .13f,z=Shelf+(detail==2 ? .07f : .02f);
            if (!detail) g.box({x,y,z-.012f},{.52f,.52f,.02f},steel(0x4a5057));
            g.quad({x-r,y,z},{x,y-r,z},{x+r,y,z},{x,y+r,z},lamp);
        }
    };
    const float pitch=detail==2 ? 60 : 30;
    for (const Runway& r:Runways) row(r.a.y+.95f,r.a.x+15,r.b.x,pitch,lit(0xfff3dc,r.planes ? 7.f : 4.f));
    row(Taxiway+.5f,-1740,1740,pitch,lit(0x3dff9a,4));
    row(ApronLane+.6f,-1680,1620,pitch,lit(0x3dff9a,3));
    row(NorthLane+.5f,-990,1090,pitch,lit(0x3dff9a,3));
}

bool onStreet(const City& city,V2 p,float reach) {
    const Hit road=city.sample({p,Shelf});
    if (road.distance<road.halfWidth+reach && road.groundZ<Shelf+1) return true;
    // The rounded corners of a crossing lie outside both roads.
    const int column=cellCoord(p.x),row=cellCoord(p.y);
    for (int y=row-1;y<=row+1;++y) for (int x=column-1;x<=column+1;++x)
        if (const auto near=city.cells.find(cellKey(x,y)); near!=city.cells.end())
            for (int node:near->second.junctions) if (len(p-city.nodes[node].p.xy())<1.5f*city.mouth(node)) return true;
    return false;
}

void blades(Geo g,const City& city,const Cell& cell) {
    const bool raceground=zoneAt(cellCenter(cell.x,cell.y))==Zone::Speedway;
    constexpr float reach=.6f; // Keeps the widest tuft off the asphalt.
    auto infield=[&](V2 p) {
        if (std::any_of(night::Garages.begin(),night::Garages.end(),[&](const Garage& garage) {return garage.keeps(p);}) || onStreet(city,p,reach)) return false;
        // None on the lakes, nor on the 45 metres behind them, which no car sees from close by.
        const Hit h=speedway::nearest(p);
        const float wide=speedway::lakeWidth(h.s);
        return !(wide>0 && h.offset<speedway::LakeBank && h.offset>speedway::LakeBank-wide-45)
            && speedway::grip(p+V2{reach,0})==speedway::TurfGrip
            && speedway::grip(p+V2{-.5f*reach,.87f*reach})==speedway::TurfGrip
            && speedway::grip(p+V2{-.5f*reach,-.87f*reach})==speedway::TurfGrip && !yardPaved(city,p);
    };
    // The Speedway's infield is all grass, so it gets by with fewer tufts.
    grass(g,cell,raceground ? 1300 : 3000,[&](V2 p,float& z) {
        z=(raceground ? city.landHeight(p) : Shelf+rise(p))-.01f;
        return raceground ? infield(p) : airfieldGrass(city,p,reach);
    });
}
} // namespace

bool openAirfield(V2 p,float reach) {
    if (std::any_of(night::Garages.begin(),night::Garages.end(),[&](const Garage& garage) {return garage.keeps(p);})) return false;
    const int column=cellCoord(p.x),row=cellCoord(p.y);
    if (const auto it=plan().cells.find(cellKey(column,row)); it!=plan().cells.end()) for (int id:it->second) {
        const Patch& patch=plan().patches[id];
        if (patch.finish==Finish::Paint) continue;
        bool inside=true;
        const auto& o=patch.outline;
        for (std::size_t i=0;i<o.size() && inside;++i) {
            const V2 edge=o[(i+1)%o.size()]-o[i];
            inside=cross(edge,p-o[i])>=-reach*len(edge);
        }
        if (inside) return false;
    }
    auto within=[&](const Site& site) {
        return std::abs(p.x-site.center.x)<site.half.x+1 && std::abs(p.y-site.center.y)<site.half.y+1;
    };
    const Site forecourt{{Terminal.center.x,Departures.y+18},{Terminal.half.x,10}};
    if (within(forecourt) || within(Terminal) || within(AirshipHangar) || std::any_of(Hangars.begin(),Hangars.end(),within)) return false;
    const V2 d{std::abs(p.x)-Loop::center,std::abs(p.y-Loop::middle)};
    const float u=len(d)-Loop::radius;
    return !(std::abs(u)<32 && d.x>-120);
}

bool airfieldGrass(const City& city,V2 p,float reach) {
    return openAirfield(p,reach) && city.landHeight(p)==Shelf+rise(p) && !onStreet(city,p,reach) && !yardPaved(city,p);
}

void grass(Geo g,const Cell& cell,int tufts,const std::function<bool(V2,float&)>& grows) {
    Rng rng{mixBits(cellKey(cell.x,cell.y)^0x6b1d5u)};
    const V2 lo{cell.x*CellSize,cell.y*CellSize};
    for (int i=0;i<tufts;++i) {
        const V2 p=lo+V2{rng.value(),rng.value()}*CellSize;
        const float thick=patchy(p,19);
        const float size=rng.range(.09f,.19f)*(.8f+thick);
        float z;
        if (thick<.22f || !grows(p,z) || z<Shelf-1) continue;
        clump(g,{p,z},size,Picture::Tuft,rng,1);
    }
}

float patchy(V2 p,float scale) {
    p=p/scale;
    const float fx=std::floor(p.x),fy=std::floor(p.y);
    const int x=int(fx),y=int(fy);
    const float u=smooth(0,1,p.x-fx),v=smooth(0,1,p.y-fy);
    return lerp(lerp(lattice(x,y),lattice(x+1,y),u),lerp(lattice(x,y+1),lattice(x+1,y+1),u),v);
}

void airfieldGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    loops(out,cell,detail);
    Geo g{out.mesh};
    if (g.mesh.fixturesOnly()) return;
    paving(g,cell,detail);
    insetLights(g,cell,detail);
    if (detail<2) standNumbers(g,cell);
    if (!detail) blades(g,city,cell);
}

} // namespace night

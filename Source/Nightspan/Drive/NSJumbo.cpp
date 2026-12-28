#include "NSAirliner.h"

namespace night {
namespace {
using namespace airwork;

// Boeing's airport planning drawing gives distances from the nose. The origin is half way between the wing and body gear.
constexpr float Nose=33.35f;
constexpr float at(float fromNose) {return Nose-fromNose;}

struct Colours {
    std::string_view name,number;
    RGB crown,band,belly,fin,mark,letters,tip,cowl;
};
constexpr std::array<Colours,LiveryCount> Coats{{
    {"HELIX","PS-744",0xeceff1,0x0f6f86,0xa9b3ba,0x0f6f86,0xeceff1,0x0f6f86,0x0f6f86,0xeceff1},
    {"VESPER","PS-747",0x2b1d3a,0xd2506e,0x1b1426,0xd2506e,0x2b1d3a,0xf3dfe4,0xd2506e,0x2b1d3a},
    {"SALTGLASS","PS-748",0xe9e4d6,0x8fd6bf,0x1d5a58,0x1d5a58,0x8fd6bf,0x1d5a58,0x1d5a58,0xe9e4d6},
    {"RIMEHOOK","PS-741",0xe8ebec,0x1c3354,0xb4bcc2,0xe8ebec,0xd8662a,0x1c3354,0xd8662a,0xb4bcc2},
    {"KILN FREIGHT","PS-746",0x343b42,0xe0932a,0x9da4a8,0xe0932a,0x343b42,0xe0932a,0xe0932a,0x343b42}
}};

Ring jumboRing(float x) {
    const float n=Nose-x,round=blunt(n,1.7f);
    return {section(n,{{0,1.35f},{1.5f,1.92f},{4,2.46f},{7,2.9f},{10,3.13f},{14,3.25f},{44,3.25f},{48,3.12f},{53,2.6f},{58,1.92f},{64,1.f},{67.5f,.46f},{68.65f,.26f}})*blunt(n,2.2f)+.004f,
            lerp(5.56f,section(n,{{0,6.7f},{1.1f,7.25f},{2.9f,7.95f},{4.1f,8.5f},{5.9f,9.6f},{7.7f,10.02f},{10.7f,10.18f},{21,10.18f},{24.6f,9.98f},{29,9.5f},{33,9.45f},{61,9.42f},{67,9.12f},{68.65f,8.72f}}),round),
            section(n,{{0,5.55f},{8,5.6f},{44,5.6f},{53,6.6f},{60.4f,7.6f},{68.65f,8.46f}}),
            lerp(5.54f,section(n,{{0,4.6f},{1,4.15f},{3,3.42f},{5.5f,2.92f},{9,2.55f},{13,2.3f},{17,2.2f},{44,2.22f},{47,2.5f},{50,3.05f},{53.4f,3.95f},{60.4f,5.75f},{66,7.35f},{68.65f,8.18f}}),round)};
}
// The fairing over the wing box carries the body gear.
Ring keelRing(float x) {
    const float n=Nose-x,f=smooth(17.5f,24,n)*smooth(45.5f,38.5f,n);
    return {lerp(1.9f,3.78f,f),3.95f,3.5f,lerp(2.75f,2.02f,f),2.6f};
}

// Span station in metres along the wing, over the bend into the winglet.
V3 jumboWing(float s,float w,float side) {
    const auto out=[](float q){return section(q,{{0,0},{31.2f,31.2f},{31.9f,31.78f},{33.5f,32.35f}});};
    const auto high=[](float q){return section(q,{{0,3.05f},{3.3f,3.35f},{12.7f,4.75f},{31.2f,6.25f},{31.9f,6.62f},{33.5f,7.95f}});};
    const float lead=at(section(s,{{0,18.2f},{3.3f,21.2f},{12.7f,29.4f},{31.2f,46.2f},{31.9f,47.05f},{33.5f,49.3f}}));
    const float rear=at(section(s,{{0,35.8f},{3.3f,35.9f},{12.7f,38.6f},{31.2f,49.85f},{31.9f,50.2f},{33.5f,50.8f}}));
    const V2 span=unit(V2{out(s+.1f)-out(s-.1f),high(s+.1f)-high(s-.1f)});
    V3 p=airfoil({lead,out(s),high(s)},lead-rear,section(s,{{0,2.05f},{3.3f,1.9f},{12.7f,.9f},{31.2f,.33f},{33.5f,.13f}}),span,w,side,.56f);
    p.z+=section(s,{{0,.045f},{12.7f,.03f},{31.2f,-.02f},{33.5f,0}})*(p.x-lerp(rear,lead,.6f));
    return p;
}
V3 jumboTail(float s,float w,float side) {
    const float lead=at(lerp(58.1f,67.7f,s/11.08f)),rear=at(lerp(67.2f,69.9f,s/11.08f));
    return airfoil({lead,s,7.72f+.135f*s},lead-rear,lerp(.92f,.22f,s/11.08f),{.991f,.134f},w,side);
}
V3 jumboFin(float z,float w,float side) {
    const float lead=at(section(z,{{9,51.2f},{9.5f,53.6f},{10.1f,55.5f},{11,56.95f},{19.4f,66.5f}})),rear=at(lerp(66.3f,70.6f,(z-9)/10.4f));
    return airfoil({lead,0,z},lead-rear,lerp(1.16f,.36f,(z-9)/10.4f),{0,1},w,side);
}

V3 wingDoor(float u,float v) {return jumboWing(lerp(6.08f,3.75f,v),chordwise(lerp(.735f,.565f,u)),-1);}

// The line between the crown colour and the band, and the one below the band, as heights along the body.
V2 jumboLines(int livery,float n) {
    switch (livery) {
        case 1: {const float z=section(n,{{0,5.35f},{20,5.05f},{44,5.05f},{58,7.5f},{68,8.9f}}); return {z+.16f,z-.16f};}
        case 2: {const float z=section(n,{{0,5.3f},{9,4.55f},{22,4.25f},{36,4.75f},{48,6.1f},{58,8.6f},{63,9.8f}}); return {z+.4f,z};}
        case 3: return {6.52f,5.36f};
        case 4: return {4.72f,4.38f};
        default: return {section(n,{{0,4.72f},{34,4.72f},{44,5.3f},{53,7.6f},{60,9.9f}}),4.36f};
    }
}

void jumboBody(Geo g,int livery,int detail) {
    const Colours& c=Coats[std::size_t(livery)];
    const auto hull=loft(jumboRing),keel=loft(keelRing);
    const bool bare=livery==3;
    const std::array<Mat,3> mats{enamel(c.crown),enamel(c.band),bare ? steel(c.belly,.27f) : enamel(c.belly)};
    const auto turn=[](float x,float z){return girth(jumboRing(x),z);};
    // The openings of the wheel bays lie below this line.
    const auto bay=[](float x) {
        const float n=Nose-x,y=lerp(.76f,2.75f,smooth(12,22,n));
        // Ahead of the nose gear it runs down to the keel, and the paint closes under the chin.
        return lerp(1-std::asin(sat(y/std::max(.8f,jumboRing(x).half)))/Pi,.99f,smooth(3.9f,2.5f,n));
    };
    const auto line=[&](int j,float x) {
        if (j<=0) return 0.f;
        if (j>=4) return 1.f;
        const V2 z=jumboLines(livery,Nose-x);
        const float low=bay(x);
        return j==3 ? low : clamp(turn(x,j==1 ? z.x : z.y),.004f*j,low-.004f*(3-j)); // Never two on one another.
    };
    // From afar only the stations that carry the shape.
    const auto cuts=detail==2 ? std::vector<float>{at(68.65f),at(58),at(47),at(30),at(22),at(10.5f),at(7.2f),at(4.2f),at(1.2f),at(.2f),Nose}
        : detail==1 ? stations(at(68.65f),Nose,19,.2f,.72f,{at(8.2f),at(3.9f),at(35.4f),at(30.2f),at(1.1f),at(.2f)}) : stations(at(68.65f),Nose,38,.2f,.72f,{at(8.2f),at(3.9f),at(2.5f),at(1.f),at(.6f),at(.35f),at(.15f),at(.04f),at(35.4f),at(30.2f)});
    const auto pick=[&](int i,int j) -> const Mat* {
        const float n=Nose-.5f*(cuts[std::size_t(i)]+cuts[std::size_t(i)+1]);
        if (j==3 && !detail && ((n>3.9f && n<8.2f) || (n>30.2f && n<35.4f))) return nullptr;
        const V2 z=jumboLines(livery,n);
        const Ring r=jumboRing(Nose-n); // Toward the tip of the nose and the tail the hull shrinks past the lines.
        return &mats[std::size_t(clamp(float(j),r.top<z.y ? 2.f : r.top<z.x ? 1.f : 0.f,z.x<r.low ? 0.f : z.y<r.low ? 1.f : 2.f))];
    };
    plates(g,hull,cuts,4,line,100,detail==0 ? 34 : detail==1 ? 12 : 6,pick);
    g.tube({at(68.6f),0,8.45f},{at(69.05f),0,8.5f},.25f,Hot,detail ? 6 : 16);

    // Fairing with one opening on either side of the keel beam.
    const auto edge=[](float x,float y) {
        const Ring r=keelRing(x);
        return 1-std::asin(std::pow(sat(y/r.half),.5f*r.square))/Pi;
    };
    const auto ventral=stations(at(45.2f),at(17.8f),detail==0 ? 20 : detail==1 ? 8 : 4,.3f,.3f,{at(35.4f),at(30.2f)});
    const Mat shell=bare ? steel(0xa9b1b7,.3f) : enamel(tint(c.belly,.94f));
    plates(g,keel,ventral,4,[&](int j,float x) {
        return j<=0 ? .12f : j==1 ? .45f : j==2 ? edge(x,2.75f) : j==3 ? edge(x,.95f) : 1.f;
    },100,detail==0 ? 24 : detail==1 ? 8 : 4,[&](int i,int j) -> const Mat* {
        const float n=Nose-.5f*(ventral[std::size_t(i)]+ventral[std::size_t(i)+1]);
        return j==2 && !detail && n>30.2f && n<35.4f ? nullptr : &shell;
    });
    if (detail==2) {
        const Mat night=lit(0xa99a80,.35f);
        if (livery!=4) patch(g,hull,false,{V2{at(47),turn(at(47),6.1f)},{at(10.5f),turn(at(10.5f),6.1f)},{at(10.5f),turn(at(10.5f),5.86f)},{at(47),turn(at(47),5.86f)}},night,4,1,.13f);
        patch(g,hull,false,{V2{at(7.2f),turn(at(7.2f),9.f)},{at(4.4f),0},{at(4.4f),turn(at(4.4f),8.3f)},{at(7.2f),turn(at(7.2f),8.45f)}},glass(0x0f1b24),2,2,.04f);
        return;
    }

    // Flight deck glass: three panes a side under a brow.
    const auto corner=[&](float n,float z){return V2{at(n),turn(at(n),z)};};
    const Mat pane0=glass(0x0d1820,.6f);
    const int gu=detail ? 2 : 5;
    window(g,hull,{V2{at(5.42f),.022f},{at(4.32f),.026f},corner(4.72f,8.42f),corner(5.62f,9.07f)},pane0,gu,gu,.05f,.07f);
    window(g,hull,{corner(6.42f,9.12f),corner(5.76f,9.05f),corner(4.86f,8.36f),corner(5.95f,8.40f)},pane0,gu,gu,.05f,.04f);
    window(g,hull,{corner(7.25f,9.02f),corner(6.58f,9.10f),corner(6.10f,8.42f),corner(7.08f,8.48f)},pane0,gu,gu,.05f,.04f);

    // Cabin windows on both decks, dark or lit seat by seat. The freighter has none.
    const std::array<float,5> doors{9.4f,18.8f,30.6f,40.7f,55.f};
    if (livery!=4) {
        const float pitch=detail ? 1.02f : .51f;
        const auto row=[&](float from,float to,float z,std::span<const float> skip,int seed) {
            int i=seed;
            for (float n=from;n<to;n+=pitch,++i) {
                if (std::any_of(skip.begin(),skip.end(),[&](float d){return std::abs(d-n)<.72f;})) continue;
                const V2 p{at(n),turn(at(n),z)};
                const std::uint32_t seat=mixBits(std::uint32_t(i)*37u+5u);
                if (!detail) pane(g,hull,false,p,{.185f,.255f},{0xb9c0c4,.4f,.3f},8,.011f);
                pane(g,hull,false,p,detail ? V2{.26f,.17f} : V2{.125f,.185f},seat%7<4 ? lit(0xffdcac,seat%7==0 ? 1.1f : 1.8f) : glass(0x16232d,.4f),detail ? 4 : 8,.019f);
            }
        };
        row(1.95f,57.6f,5.98f,doors,1);
        row(9.2f,22.6f,8.5f,std::array{15.2f},400);
    }
    if (detail) return;
    const auto frame=[&](float n,float wide,float low,float high,float width=.045f) {
        hatch(g,hull,false,{at(n+.5f*wide),turn(at(n),high)},{at(n-.5f*wide),turn(at(n),low)},width);
    };
    for (float n : doors) {
        frame(n,1.12f,5.02f,6.98f,.05f);
        pane(g,hull,false,{at(n),turn(at(n),6.35f)},{.10f,.14f},glass(0x16232d,.4f),8,.02f);
        patch(g,hull,false,{V2{at(n+.17f),turn(at(n),5.92f)},{at(n-.17f),turn(at(n),5.92f)},{at(n-.17f),turn(at(n),5.84f)},{at(n+.17f),turn(at(n),5.84f)}},Alloy,1,1,.024f);
    }
    frame(15.2f,1.05f,7.86f,9.35f);
    frame(13.4f,2.7f,2.95f,4.55f,.05f); // Forward hold, then the aft and the bulk one.
    frame(44.6f,2.7f,3.05f,4.6f,.05f);
    frame(48.9f,1.1f,3.9f,4.9f,.05f);
    if (livery==4) frame(47.6f,3.4f,4.95f,8.05f,.07f);
    const Mat joint{tint(c.crown,livery==1 || livery==4 ? 1.35f : .80f),.5f};
    for (float n : {2.5f,8.7f,12.1f,17.4f,23.1f,28.6f,37.8f,42.6f,49.9f,56.8f,60.7f,64.4f}) seam(g,hull,false,{at(n),0},{at(n),bay(at(n))-.02f},.022f,joint,.022f);
    for (float z : {7.45f,4.95f}) for (float n=8.7f;n<49;n+=5.6f) seam(g,hull,false,{at(n+5.5f),turn(at(n+5.5f),z)},{at(n+.1f),turn(at(n+.1f),z)},.018f,joint,.012f);
    for (float n : {22.f,26.5f,39.5f,43.f}) seam(g,keel,false,{at(n),.45f},{at(n),1},.03f,Ink,.014f);
    seam(g,keel,false,{at(43.5f),.62f},{at(20),.62f},.025f,Ink,.014f);
    // Static ports, probes and drain masts.
    for (float n : {4.6f,5.1f}) {
        const V3 p=hull(at(n),turn(at(n),6.75f));
        g.beam(p,p+V3{.05f,.19f,0},.05f,.02f,Alloy);
        g.tube(p+V3{.0f,.19f,0},p+V3{.34f,.19f,0},.016f,Alloy,6);
    }
    for (float n : {6.4f,6.9f}) pane(g,hull,false,{at(n),turn(at(n),5.2f)},{.09f,.09f},Alloy,10,.018f);
}

void jumboLift(Aircraft& plane,Geo g,int livery,int detail) {
    const Colours& c=Coats[std::size_t(livery)];
    constexpr Mat top{0xaab3b9,.38f,.2f,0,Surface::Paint},under{0x98a2a9,.42f,.2f,0,Surface::Paint};
    const Mat tip=enamel(c.tip);
    const auto& w=jumboWing;
    const int nv=detail==0 ? 13 : detail==1 ? 5 : 2;
    const auto n=[&](float length){return std::max(1,int(std::ceil(length/(detail==0 ? 1.6f : detail==1 ? 4.5f : 9.f))));};
    // Flaps of two pieces and a vane on either side of the inboard aileron, and the outboard aileron.
    struct Piece {float a,b,hinge;};
    constexpr std::array<Piece,4> pieces{{{3.6f,10.7f,.76f},{10.7f,13.3f,1},{13.3f,22.3f,.75f},{23.2f,29.4f,.78f}}};
    if (detail==2) panelled(g,w,1.5f,31.2f,1.f,4,nv,top,under);
    else {
        panelled(g,w,1.5f,3.6f,1.f,2,nv,top,under);
        for (const Piece& p : std::span(pieces).subspan(detail ? 0 : 1)) panelled(g,w,p.a,p.b,p.hinge,n(p.b-p.a),nv,top,under);
        if (!detail) bayed(g,w,3.6f,10.7f,.76f,3.75f,6.08f,[](float){return chordwise(.565f);},[](float){return chordwise(.735f);},n(7),nv,top,under);
        panelled(g,w,22.3f,23.2f,1.f,1,nv,top,under);
        panelled(g,w,29.4f,31.2f,1.f,2,nv,top,under);
    }
    panelled(g,w,31.2f,33.5f,1.f,detail==0 ? 8 : detail==1 ? 3 : 1,nv,tip,tip);
    wingtip(g,w,33.5f,{-.06f,.03f,.09f},detail==0 ? 12 : 3,tip);

    if (detail==1) { // From afar the flaps are one piece, without vanes, spoilers or tracks.
        for (int i : {0,2}) {
            const Piece p=pieces[std::size_t(i)];
            control(plane,w,p.a,p.b,p.hinge,{.flap=-.62f},n(p.b-p.a),3,top,under);
            repivot(plane,slide(V2{-.98f,-.20f}*(i ? .78f : 1.f),.62f)); mirrorPart(plane);
        }
        control(plane,w,pieces[3].a,pieces[3].b,pieces[3].hinge,{.aileron=.36f},n(pieces[3].b-pieces[3].a),3,top,under);
        mirrorPart(plane);
    }
    if (!detail) {
        for (int i : {0,2}) {
            const Piece p=pieces[std::size_t(i)];
            constexpr float split=.895f;
            const float depth=i ? .78f : 1.f;
            const auto fore=clipped(w,split);
            const float cut=p.hinge/split; // The same hinge as a share of the clipped chord.
            Geo main=control(plane,fore,p.a,p.b,cut,{.flap=-.58f},n(p.b-p.a),7,top,under);
            // The blunt end where the last piece leaves, and the vane that hides in the wing until the flap slides out.
            skin(main,Dark,2,1,[&](float u,float v){const float s=lerp(p.a+.03f,p.b-.03f,u); return lerp(fore(s,1,1),fore(s,1,-1),v);});
            for (float side : {1.f,-1.f}) skin(main,top,n(p.b-p.a),6,[&](float u,float v) {
                const float s=lerp(p.a+.08f,p.b-.08f,u);
                const V3 back=(w(s,chordwise(p.hinge),1)+w(s,chordwise(p.hinge),-1))*.5f+V3{.05f,0,.02f};
                return back+V3{.62f*depth*(1-v),0,side*.075f*depth*std::sqrt(std::max(0.f,(1-v)))*std::sqrt(std::max(0.f,v*4*(1-.75f*v)))*1.0f+.10f*depth*v*(1-v)};
            },side<0);
            repivot(plane,slide(V2{-.98f,-.20f}*depth,.58f));
            mirrorPart(plane);
            control(plane,w,p.a,p.b,split,{.flap=-.96f},n(p.b-p.a),4,top,under);
            // It rides on the trailing edge of the main piece and turns further.
            const V2 arm{-(w(p.a,chordwise(p.hinge),1).x-w(p.a,chordwise(split),1).x)*.82f,0};
            const V2 swung=rotate(arm,.58f)-arm+V2{-.98f,-.20f}*depth+V2{-.16f,-.06f}*depth;
            repivot(plane,slide(swung,.96f));
            mirrorPart(plane);
        }
        const Piece p=pieces[3];
        control(plane,w,p.a,p.b,p.hinge,{.aileron=.36f},n(p.b-p.a),7,top,under);
        mirrorPart(plane);
        // Four spoiler panels ahead of the outboard flap work as the airbrake.
        const auto deck=[&](float s,float v){return w(s,v,1);};
        const float a=13.5f,b=22.1f,front=chordwise(.60f),back=chordwise(.735f);
        const V3 q0=deck(a,front),q1=deck(b,front);
        Geo brake=movingPart(plane,(q0+q1)*.5f,q1-q0,{.brake=.86f});
        for (int i=0;i<4;++i) {
            const float s0=lerp(a,b,i/4.f)+.05f,s1=lerp(a,b,(i+1)/4.f)-.05f;
            const auto plate=[&](float u,float v,float lift){const float s=lerp(s0,s1,u),t=lerp(front,back,v); return deck(s,t)+Up*lift;};
            skin(brake,Mat{0xb6bec3,.4f,.2f,0,Surface::Paint},2,2,[&](float u,float v){return plate(u,v,.045f);});
            skin(brake,Mat{0xc98f2e,.5f},2,2,[&](float u,float v){return plate(u,v,.012f);},true);
            for (int end=0;end<2;++end) {
                skin(brake,Dark,1,1,[&](float u,float v){return plate(u,float(end),lerp(.045f,.012f,v));},end==0);
                skin(brake,Dark,1,1,[&](float u,float v){return plate(float(end),u,lerp(.045f,.012f,v));},end==1);
            }
        }
        mirrorPart(plane);
        const auto low=[&](float s,float v){return w(s,v,-1);};
        for (float s : {5.4f,9.f,15.f,20.4f}) { // Flap tracks.
            const float chord=w(s,0,1).x-w(s,1,1).x;
            const V3 f=low(s,chordwise(.50f)),r=low(s,1);
            const float size=s<11 ? 1.f : .78f;
            canoe(g,under,f+V3{.4f,0,-.02f},r+V3{-.10f*chord,0,-.52f*size},.23f*size,.36f*size,14,12,.42f);
        }
        bay(g,wingDoor,3.85f);
        bayLeaf(plane,wingDoor,1.48f,under,2,2); mirrorPart(plane);
    }
    // Engines on their pylons.
    for (int i=0;i<2;++i) {
        const V3 e=i ? V3{at(32.16f),21,3.32f} : V3{at(23.01f),11.68f,2.45f};
        const Mat cowl=livery==3 ? steel(c.cowl,.25f) : enamel(c.cowl);
        turbofan(g.local(e),{4.25f,1.42f,1.17f,38},cowl,steel(0xd4dadd,.13f),detail);
        const V3 seat=w(e.y,chordwise(.10f),-1);
        const Fin pylon{{e.x-.95f,e.y,e.z+1.18f},{w(e.y,0,1).x+(i ? .7f : 1.f),e.y,seat.z+.34f},i ? 5.7f : 6.4f,i ? 3.7f : 5.f,.40f,.44f};
        fin(g,pylon,detail,cowl,cowl);
        if (!detail) {
            g.beam({e.x-1.55f,e.y+1.16f,e.z+.86f},{e.x-2.65f,e.y+1.18f,e.z+.92f},.05f,.42f,cowl); // Vortex strake.
            const V3 s=w(e.y,1,1);
            g.tube(s+V3{.1f,0,0},s-V3{.55f,0,.02f},.035f,Alloy,8); // Fuel jettison and static wicks further out.
        }
    }
    // Tailplane.
    const auto& h=jumboTail;
    const Mat pale=enamel(livery==1 || livery==4 ? c.crown : 0xc9cfd3);
    if (detail==2) panelled(g,h,.3f,11.08f,1.f,2,nv,pale,pale);
    else {
        panelled(g,h,.3f,1.5f,1.f,1,nv,pale,pale);
        panelled(g,h,1.5f,10.5f,.70f,n(9),nv,pale,pale);
        panelled(g,h,10.5f,11.08f,1.f,1,nv,pale,pale);
        control(plane,h,1.5f,10.5f,.70f,{.elevator=.40f},n(9),detail ? 3 : 7,pale,pale);
        mirrorPart(plane);
    }
    wingtip(g,h,11.08f,{-.04f,.12f,.02f},detail==0 ? 10 : 3,pale);
    if (detail) return;
    const auto deck=[&](float s,float v){return w(s,v,1);};
    const auto low=[&](float s,float v){return w(s,v,-1);};
    const Mat joint{0x7b858c,.55f};
    const auto c0=[](float share){return chordwise(share);};
    for (auto [a,b] : {std::pair{4.2f,11.2f},{11.9f,20.6f},{21.4f,30.6f}}) { // Leading edge flaps, spars and skins.
        seam(g,deck,false,{a,c0(.075f)},{b,c0(.075f)},.035f,joint);
        seam(g,low,true,{a,c0(.10f)},{b,c0(.10f)},.035f,joint);
        for (int i=0;i<=5;++i) {const float s=lerp(a,b,i/5.f); seam(g,deck,false,{s,.02f},{s,c0(.075f)},.025f,joint); seam(g,low,true,{s,.02f},{s,c0(.10f)},.025f,joint);}
    }
    for (float share : {.17f,.36f,.56f}) {seam(g,deck,false,{3.9f,c0(share)},{30.8f,c0(share)},.022f,joint); seam(g,low,true,{4.4f,c0(share)},{30.8f,c0(share)},.022f,joint);}
    for (float s : {3.6f,10.7f}) {seam(g,deck,false,{s,.02f},{s,c0(.75f)},.035f,joint); seam(g,low,true,{s,.02f},{s,c0(.75f)},.035f,joint);}
    for (float s : {7.f,11.4f,16.f,20.f,24.f,28.f}) {seam(g,deck,false,{s,c0(.17f)},{s,c0(.70f)},.022f,joint); seam(g,low,true,{s,c0(.17f)},{s,c0(.70f)},.022f,joint);}
    hatch(g,deck,false,{10.8f,c0(.76f)},{13.2f,.99f},.03f); hatch(g,low,true,{10.8f,c0(.76f)},{13.2f,.99f},.03f);
    for (int i=0;i<9;++i) pane(g,low,true,{8.2f+2.3f*i,c0(.30f)},{.26f,.16f},Mat{0x8b959c,.5f,.2f},12,.012f); // Tank covers.
    pane(g,deck,false,{4.1f,.075f},{.20f,.30f},lit(0xfff6de,2.6f),12,.02f);
    pane(g,deck,false,{4.7f,.075f},{.20f,.30f},lit(0xfff6de,2.6f),12,.02f);
    for (int i=0;i<5;++i) {const V3 e=w(29.6f+.36f*i,1,1); g.tube(e+V3{.05f,0,0},e-V3{.34f,0,.01f},.011f,Ink,4,false);}
    const auto deckTail=[&](float s,float v){return h(s,v,1);};
    seam(g,deckTail,false,{1.6f,c0(.12f)},{10.8f,c0(.12f)},.025f,joint);
    seam(g,deckTail,false,{1.6f,c0(.45f)},{10.8f,c0(.45f)},.02f,joint);
}

// A ring, waves, a star or flames on the fin, one for each house. Points are given in metres on the face of the fin.
void jumboMark(Geo g,int livery,float side,Mat ink) {
    const auto face=[&](V2 q) {
        const float z=q.y,lead=jumboFin(z,0,1).x,chord=lead-jumboFin(z,1,1).x;
        return jumboFin(z,chordwise(sat((lead-q.x)/chord)),side)+V3{0,-side*.03f,0};
    };
    const auto strip=[&](auto path,float wide,int n) { // Flat ribbon along a path.
        skin(g,ink,n,1,[&](float u,float v) {
            const V2 a=path(sat(u-.01f)),b=path(sat(u+.01f)),across=right(unit(b-a));
            return face(path(u)+across*(wide*(v-.5f)));
        },side<0);
    };
    const V2 mid{at(63.4f),14.2f};
    switch (livery) {
        case 0: for (int k=0;k<2;++k) strip([&](float u){return mid+V2{lerp(1.5f,-1.4f,u),lerp(-2.f,2.2f,u)}+V2{.8f,.55f}*(std::sin(Tau*u+k*Pi)*.85f);},.34f,30); break;
        case 1: for (int k=0;k<4;++k) {const V2 d=dir(Pi*k/4)*(k%2 ? .95f : 1.75f); strip([&](float u){return mid+d*(2*u-1);},.26f,2);} break;
        case 2: for (int k=0;k<3;++k) strip([&](float u){return mid+V2{lerp(2.1f,-1.5f,u)-.55f*k,-1.3f+1.05f*k+.30f*std::sin(Tau*1.5f*u)};},.36f,26); break;
        case 3: strip([&](float u){const V2 d=dir(lerp(-.35f*Pi,1.45f*Pi,u)); return mid+V2{d.x*1.15f,d.y*1.15f-.5f};},.42f,30);
                strip([&](float u){return mid+V2{lerp(.95f,-.55f,u)-.4f,lerp(.35f,2.2f,u)};},.42f,2); break;
        default: for (int k=0;k<3;++k) strip([&](float u){return mid+V2{1.f-k*.95f+.32f*std::sin(Pi*1.6f*u)-.9f*u,-1.8f+(2.6f+.7f*(k==1))*u};},.42f,18); break;
    }
}
} // namespace

void jumbo(Aircraft& plane,Mat,int livery,int detail) {
    const Colours& c=Coats[std::size_t(livery)];
    Mesh half;
    jumboBody({half},livery,detail);
    jumboLift(plane,{half},livery,detail);
    mirrorBody({plane.body},half);

    Geo g{plane.body};
    // Fin and rudder.
    const auto& f=jumboFin;
    const Mat tail=enamel(c.fin),lower=enamel(livery==3 ? c.band : c.fin);
    const int nv=detail==0 ? 13 : detail==1 ? 5 : 2;
    if (detail==2) panelled(g,f,9.f,19.4f,1.f,3,nv,tail,tail);
    else {
        panelled(g,f,9.f,9.75f,1.f,2,nv,lower,lower);
        panelled(g,f,9.75f,18.7f,.70f,detail ? 3 : 10,nv,tail,tail);
        panelled(g,f,18.7f,19.4f,1.f,1,nv,tail,tail);
        control(plane,f,9.75f,18.7f,.70f,{.rudder=.42f},detail ? 3 : 10,detail ? 3 : 7,tail,tail);
        for (float side : {-1.f,1.f}) jumboMark(g,livery,side,enamel(c.mark));
    }
    wingtip(g,f,19.4f,{-.05f,0,.14f},detail==0 ? 12 : 3,tail);

    const auto hull=loft(jumboRing);
    if (detail<2) {
        const Mat ink{c.letters,.35f,.05f};
        const float size=livery==4 ? 2.05f : livery==3 ? 1.1f : 1.55f,step=.66f*size,center=livery==4 ? 31.f : 16.6f+.5f*step*c.name.size();
        const float z=livery==4 ? 7.f : livery==3 ? 7.48f : 7.28f;
        lettering(g,jumboRing,at(center),z,size,c.name,ink,6);
        lettering(g,jumboRing,at(53.6f),livery==0 ? 8.1f : 7.7f,.62f,c.number,livery==0 ? Mat{0xeceff1,.4f} : ink,3);
    }
    if (!detail) { // Doors of the wheel bays. They hang open while the gear is down. From afar the bays stay shut.
        const Mat belly=livery==3 ? steel(c.belly,.27f) : enamel(c.belly);
        const auto keel=loft(keelRing);
        const auto noseDoor=[&](float u,float v) {
            const float x=lerp(at(8.19f),at(3.91f),u),y=lerp(.758f,.002f,v);
            return hull(x,1-std::asin(sat(y/jumboRing(x).half))/Pi);
        };
        const auto bodyDoor=[&](float u,float v) {
            const float x=lerp(at(35.39f),at(30.21f),u);
            const Ring r=keelRing(x);
            return keel(x,1-std::asin(std::pow(sat(lerp(2.745f,.955f,v)/r.half),.5f*r.square))/Pi);
        };
        bayLeaf(plane,noseDoor,1.62f,belly,8,3); mirrorPart(plane);
        bayLeaf(plane,bodyDoor,1.5f,belly,6,5); mirrorPart(plane);
        Mesh side;
        bay({side},noseDoor,4.75f,true); bay({side},bodyDoor,4.7f);
        mirrorBody(g,side);
    }
    if (!detail) {
        const Mat joint{tint(c.fin,.72f),.5f};
        for (float side : {-1.f,1.f}) {
            const auto face=[&](float s,float v){return f(s,v,side);};
            seam(g,face,side<0,{10.6f,chordwise(.10f)},{19.1f,chordwise(.10f)},.025f,joint);
            for (float z : {11.4f,17.6f}) seam(g,face,side<0,{z,.05f},{z,chordwise(.68f)},.022f,joint);
        }
        // Aerials along the crown and the keel, beacons and the light on the tail cone.
        for (float n : {12.f,24.5f,36.f}) faired(g,{at(n),0,hull(at(n),0).z-.05f},{at(n+.25f),0,hull(at(n),0).z+.42f},.42f,.05f,{0xe6eaec,.4f});
        for (float n : {14.5f,49.5f}) faired(g,{at(n),0,hull(at(n),1).z+.05f},{at(n+.25f),0,hull(at(n),1).z-.38f},.40f,.05f,{0xe6eaec,.4f});
        canoe(g,enamel(c.crown),{at(26.6f),0,9.7f},{at(30.2f),0,9.42f},.42f,.26f,14,12,.7f); // Satellite dome.
        g.ellipsoid({at(33),0,9.47f},{.16f,.12f,.12f},glass(0xb23222,.3f),12,6);
        g.ellipsoid({at(26),0,2.02f},{.16f,.12f,.10f},glass(0xb23222,.3f),12,6);
        for (float side : {-1.f,1.f}) g.ellipsoid({at(47.0f),side*31.80f,6.53f},{.20f,.07f,.09f},glass(side<0 ? 0xb72e24 : 0x218561,.35f),12,6);
        g.ellipsoid({at(69.04f),0,8.86f},{.10f,.06f,.06f},lit(0xf4f6ff,1.2f),10,5);
    }

    // Eighteen wheels: a pair in front, two bogies under the wing that fold inward and two under the body that fold forward.
    constexpr float r=.62f,width=.47f;
    plane.legs={{{at(7.75f),0,3.75f},1.78f,{}},{{1.53f,-5.5f,3.4f},.5f*Pi,{},{-1,0,0}},{{1.53f,5.5f,3.4f},.5f*Pi,{},{1,0,0}},
                {{-1.54f,-1.9f,3.7f},.5f*Pi,{}},{{-1.54f,1.9f,3.7f},.5f*Pi,{}}};
    truck({plane.legs[0].mesh},{3.75f,r,.43f,1,0,.91f,.13f,0xfff6de},0,detail);
    for (int i : {1,2}) truck({plane.legs[std::size_t(i)].mesh},{3.4f,r,width,2,1.47f,1.12f,.17f},i==1 ? -1.f : 1.f,detail);
    for (int i : {3,4}) truck({plane.legs[std::size_t(i)].mesh},{3.7f,r,width,2,1.47f,1.12f,.17f},0,detail);
}

constinit const Fittings JumboFit{
    .lamp={25.75f,0,2.35f},.jets={{{4.5f,11.68f,2.45f}}},.nozzle=.62f,
    .tip={-13.45f,31.80f,6.53f},.tail={-35.69f,0,8.86f},
    .eye={27.1f,0,8.95f},.main={1.53f,5.5f,3.4f},.noseRadius=.62f,.mainRadius=.62f,.halfWidth=.62f,
    .paint=0xeceff1,.burner=0,.draw=jumbo,.muzzle={1.53f,16.20f,5.10f},
    .nose={25.6f,0,3.75f},.coats={0x2b1d3a,0xe9e4d6,0xb4bcc2,0x343b42},.crew=false,
};

} // namespace night

#include "NSAirliner.h"

namespace night {
namespace {
using namespace airwork;

// Production Concorde: 61.66 m long, 25.6 m across, wheelbase 18.19 m, track 7.72 m. Distances count from the tip of the nose.
constexpr float Nose=38.5f;
constexpr float at(float fromNose) {return Nose-fromNose;}
constexpr float Joint=7.6f; // The nose droops ahead of this station.

struct Colours {
    std::string_view name,number;
    RGB crown,band,belly,nose,fin,foot,stripe,letters;
};
constexpr std::array<Colours,LiveryCount> Coats{{
    {"HELIX","PS-201",0xf1f1ee,0xf1f1ee,0xf1f1ee,0xf1f1ee,0xf1f1ee,0x17375c,0xb7312c,0x17375c},
    {"VESPER","PS-202",0x2b1d3a,0xd2506e,0x2b1d3a,0x2b1d3a,0x2b1d3a,0xd2506e,0xf3dfe4,0xf3dfe4},
    {"SALTGLASS","PS-203",0xe9e4d6,0x1d5a58,0xe9e4d6,0xe9e4d6,0x1d5a58,0x1d5a58,0x8fd6bf,0x1d5a58},
    {"RIMEHOOK","PS-002",0xf0f0ec,0xa52825,0xf0f0ec,0xf0f0ec,0xf0f0ec,0x1c3354,0xf0f0ec,0x1c3354},
    {"KILN","PS-205",0xaab2b6,0x23282d,0xaab2b6,0x23282d,0xe0932a,0x23282d,0xaab2b6,0x23282d}
}};

float bodyHalf(float n) {
    return section(n,{{0,.012f},{.5f,.085f},{2,.26f},{4,.49f},{6,.71f},{8,.92f},{10,1.11f},{13,1.33f},{16,1.44f},{46,1.44f},{50,1.30f},{54,.95f},{58,.52f},{61,.15f},{61.66f,.03f}});
}
Ring concordeRing(float x) {
    const float n=Nose-x;
    return {bodyHalf(n),section(n,{{0,4.995f},{.5f,5.08f},{2,5.26f},{4,5.52f},{6,5.79f},{7.6f,5.70f},{8.2f,5.80f},{9.9f,6.93f},{10.6f,7.08f},{12.5f,7.28f},{15.5f,7.41f},{46,7.41f},{51,7.31f},{57,6.95f},{61.66f,6.47f}}),
            section(n,{{0,4.98f},{6,5.12f},{12,5.6f},{16,5.75f},{45,5.75f},{52,6.05f},{61.66f,6.44f}}),
            section(n,{{0,4.965f},{.5f,4.90f},{2,4.77f},{4,4.62f},{6,4.48f},{8,4.36f},{11,4.2f},{15,4.09f},{46,4.09f},{50,4.38f},{55,5.2f},{60,6.12f},{61.66f,6.40f}})};
}
// With the visor up the nose runs in one line to the roof of the flight deck. The visor sits above a sill, in front of the windscreen.
constexpr float Brow=5.75f,Roof=9.95f; // Where the visor begins and ends.
Ring visorRing(float x) {
    Ring r=concordeRing(x);
    r.top=std::max(r.top,section(Nose-x,{{5.7f,5.77f},{6.1f,5.83f},{9.9f,6.95f},{10.05f,6.97f}}));
    return r;
}
float sill(float x) {return girth(visorRing(x),section(Nose-x,{{Brow,5.74f},{Roof,6.36f}}));}
// The windscreen and the well the visor sinks into, from the centre line to the sill.
V3 screen(float x,float v) {
    const V3 edge=loft(visorRing)(x,sill(x));
    return loft([&](float){return Ring{edge.y-.05f,concordeRing(x).top-.015f,edge.z-.05f,edge.z-1};})(x,.5f*v);
}
V3 browLine(float x,float v) {return v<.5f ? screen(x,2*v) : loft(visorRing)(x,lerp(sill(x),1.f,2*v-1));} // Around the hull at one station, well and all.
void browed(Geo g,float from,float to,Mat m,int nu,int nv) { // Everything of the hull between two stations beside and below the visor.
    const auto hull=loft(visorRing);
    skin(g,m,nu,nv,[&](float u,float v){return screen(lerp(from,to,u),v);});
    skin(g,m,nu,1,[&](float u,float v){const float x=lerp(from,to,u); return lerp(screen(x,1),hull(x,sill(x)),v);});
    skin(g,m,nu,2*nv,[&](float u,float v){const float x=lerp(from,to,u); return hull(x,lerp(sill(x),1.f,v));});
}

// Slender ogival wing with a drooped leading edge, washed out to the tip.
V3 concordeWing(float y,float v,float side) {
    const float lead=at(section(y,{{.8f,14.f},{1.4f,18.9f},{1.9f,21.6f},{2.8f,25.f},{4.9f,31.2f},{7.9f,37.4f},{10.6f,42.5f},{11.8f,45.f},{12.4f,46.7f},{12.8f,48.8f}}));
    const float chord=lead-at(section(y,{{0,51.2f},{7,50.9f},{12.8f,50.2f}}));
    V3 p=airfoil({lead,y,section(y,{{0,4.64f},{4,4.62f},{8,4.44f},{12.8f,3.98f}})},chord,section(y,{{0,.96f},{2,.86f},{5,.62f},{9,.36f},{12.8f,.07f}}),{1,0},v,side,.55f);
    const float c=1-std::cos(.5f*Pi*sat(v)),fall=std::max(0.f,1-c/.30f);
    p.z-=section(y,{{1.4f,0},{2.6f,.20f},{6,.46f},{9.5f,.50f},{12.8f,.10f}})*fall*fall+.007f*chord*c*c;
    return p;
}
float finLead(float z) {return at(section(z,{{6.6f,45.5f},{7.3f,48.2f},{7.8f,49.8f},{8.8f,51.4f},{12.2f,55.9f}}));}
V3 concordeFin(float z,float v,float side) {
    const float lead=finLead(z),rear=at(lerp(58.15f,59.05f,(z-6.6f)/5.6f));
    return airfoil({lead,0,z},lead-rear,lerp(.46f,.11f,(z-6.6f)/5.6f),{0,1},v,side);
}

// Two engines in one box. T runs around it from the top over the outside.
constexpr float PodMid=5.5f,PodTop=4.62f;
V3 podSkin(float n,float t,float inset) {
    const float low=section(n,{{40,2.78f},{44,2.70f},{48,2.82f},{51.2f,3.02f}})+inset,half=section(n,{{40,1.34f},{44,1.38f},{50,1.36f},{51.2f,1.30f}})-inset;
    const float top=section(n,{{40,PodTop},{43,4.5f},{47,4.36f},{51.2f,4.2f}})-inset,high=.5f*(top-low);
    const V2 d=dir(Tau*t);
    const float norm=std::pow(std::pow(std::abs(d.x),9.f)+std::pow(std::abs(d.y),9.f),-1/9.f);
    const float z=low+high*(1+d.x*norm);
    // The upper lip leans forward over the lower one.
    return {at(n)+1.25f*sat((z-2.78f)/1.8f)*smooth(43.5f,40,n),PodMid+half*d.y*norm,z};
}
constexpr std::array<float,2> Engines{4.84f,6.16f};

void olympus(Geo g,int detail) { // Secondary nozzle with its two buckets, the primary one inside, axis at the origin and the exit at -X.
    const int sides=detail==0 ? 30 : detail==1 ? 12 : 5;
    const Mat burnt=steel(0x6d655c,.42f),pale=steel(0x9b9890,.34f);
    const auto lap=[&](Mat m,V2 a,V2 b,int n=1){lathe(g,m,n,sides,[&](float u){return lerp(a,b,u);},true);};
    lap(pale,{.95f,.66f},{0,.655f},detail ? 1 : 3);
    lap(burnt,{0,.655f},{-.62f,.60f});
    lap(steel(0x2c2724,.6f),{-.62f,.60f},{-.62f,.565f});
    lap(steel(0x4a423c,.55f),{-.62f,.565f},{.5f,.60f});
    g.cone({.5f,0,0},{.501f,0,0},.61f,.61f,{0x0b0908,.8f},sides);
    if (detail==2) return;
    lathe(g,Hot,2,sides,[&](float u){return V2{.5f-.62f*u,.47f-.07f*u};},true);
    lathe(g,steel(0x35302c,.6f),1,sides,[&](float u){return V2{-.12f+.55f*u,.39f+.04f*u};},true);
    g.cone({.30f,0,0},{.301f,0,0},.44f,.44f,{0x140d0a,.8f},sides);
    if (detail) return;
    for (int i=0;i<16;++i) { // Petals of the primary nozzle and the ribs of the shroud.
        const V2 d=dir(Tau*(i+.5f)/16);
        g.beam({.45f,d.x*.478f,d.y*.478f},{-.10f,d.x*.41f,d.y*.41f},.05f,.018f,burnt);
    }
    for (float x : {.62f,.06f,-.56f}) g.torus({x,0,0},{1,0,0},x>0 ? .662f : .612f,.016f,burnt,sides,5);
    for (float s : {-1.f,1.f}) { // Hinges and the split of the buckets.
        g.tube({-.05f,.67f*s,-.12f},{-.05f,.67f*s,.12f},.055f,pale,10);
        g.beam({-.05f,.665f*s,0},{-.60f,.612f*s,0},.02f,.03f,Dark);
    }
    g.torus({.32f,0,0},{1,0,0},.27f,.018f,steel(0x7d6a55,.5f),20,5);
}

void concordeBody(Geo g,int livery,int detail) {
    const Colours& c=Coats[std::size_t(livery)];
    const auto hull=loft(concordeRing);
    const bool bare=livery==4;
    const std::array<Mat,3> mats{bare ? steel(c.crown,.26f) : enamel(c.crown),enamel(c.band),bare ? steel(c.belly,.26f) : enamel(c.belly)};
    const auto turn=[](float n,float z){return girth(concordeRing(at(n)),z);};
    const auto bay=[](float x){return 1-std::asin(sat(.43f/std::max(.6f,concordeRing(x).half)))/Pi;};
    // From afar the nose and the visor are one piece with the rest.
    const auto closed=[](float x){return x>at(Roof) && x<at(Brow) ? visorRing(x) : concordeRing(x);};
    const auto cuts=detail==2 ? std::vector<float>{at(61.64f),at(56),at(49),at(32),at(16),at(12.5f),at(Roof),at(Joint),at(Brow),at(2.5f),at(.01f)}
        : stations(at(61.64f),at(Roof),detail==0 ? 50 : 18,.45f,.3f,{at(20.7f),at(15.4f)});
    const Mat cone=enamel(c.nose);
    plates(g,loft(closed),cuts,4,[&](int j,float x) {
        const float n=Nose-x,low=bay(x);
        if (j<=0) return 0.f;
        if (j>=4) return 1.f;
        if (j==3) return low;
        // The band thins out toward the cockpit and the tail.
        const float wide=.31f*smooth(10.2f,13,n)*(livery==0 ? 0.f : 1.f)*smooth(57,50,n);
        const float middle=6.17f+.35f*smooth(46,58,n);
        return std::min(low,girth(closed(x),middle+(j==1 ? wide : -wide)));
    },100,detail==0 ? 32 : detail==1 ? 14 : 6,[&](int i,int j) -> const Mat* {
        const float n=Nose-.5f*(cuts[std::size_t(i)]+cuts[std::size_t(i)+1]);
        if (n<Joint) return &cone;
        return j==3 && !detail && n>15.4f && n<20.7f ? nullptr : &mats[std::size_t(std::min(j,2))];
    });
    if (detail==2) {
        patch(g,loft(closed),false,{V2{at(9.7f),0},{at(7.2f),0},{at(8.f),sill(at(8))},{at(11.4f),turn(11.4f,6.5f)}},glass(0x0d1820,.6f),2,2,.05f);
        return;
    }
    browed(g,at(Roof),at(Joint),mats[0],detail ? 3 : 8,detail ? 5 : 10);
    bulkhead(g,browLine,at(Joint),true,{0x5d666c,.6f,.2f},detail ? 8 : 24);

    // The windscreen behind the visor, and the two side windows further back.
    const Mat dark=glass(0x0d1820,.6f);
    const auto corner=[&](float n,float z){return V2{at(n),turn(n,z)};};
    const int gu=detail ? 2 : 4;
    window(g,screen,{V2{at(9.72f),.05f},{at(8.42f),.05f},{at(8.42f),.46f},{at(9.72f),.46f}},dark,gu,gu,.035f);
    window(g,screen,{V2{at(9.72f),.54f},{at(8.42f),.54f},{at(8.42f),.92f},{at(9.72f),.92f}},dark,gu,gu,.035f);
    window(g,hull,{corner(10.75f,6.86f),corner(10.02f,6.77f),corner(9.96f,6.42f),corner(10.72f,6.48f)},dark,gu,gu,.035f);
    window(g,hull,{corner(11.5f,6.90f),corner(10.92f,6.87f),corner(10.90f,6.49f),corner(11.42f,6.54f)},dark,gu,gu,.035f);
    // Cabin windows no larger than a hand.
    constexpr std::array<float,3> doors{12.7f,28.2f,45.2f};
    int i=0;
    for (float n=14.1f;n<47.4f;n+=detail ? 1.04f : .52f,++i) {
        if (std::any_of(doors.begin(),doors.end(),[&](float d){return std::abs(d-n)<.55f;})) continue;
        const V2 p{at(n),turn(n,6.2f)};
        const std::uint32_t seat=mixBits(std::uint32_t(i)*53u+9u);
        if (!detail) pane(g,hull,false,p,{.12f,.155f},{0x6d767c,.4f,.3f},8,.010f);
        pane(g,hull,false,p,detail ? V2{.15f,.10f} : V2{.078f,.108f},seat%6<4 ? lit(0xffdcac,1.9f) : glass(0x16232d,.4f),detail ? 4 : 8,.018f);
    }
    if (detail) return;
    const Mat joint{tint(c.crown,livery==1 ? 1.45f : .78f),.5f};
    for (float n : doors) {
        hatch(g,hull,false,{at(n+.40f),turn(n,6.62f)},{at(n-.40f),turn(n,4.9f)},.028f);
        pane(g,hull,false,{at(n),turn(n,6.2f)},{.07f,.09f},glass(0x16232d,.4f),8,.018f);
    }
    for (float n : {13.6f,19.9f,24.3f,31.6f,35.8f,40.2f,48.4f,52.6f,56.4f}) seam(g,hull,false,{at(n),0},{at(n),bay(at(n))},.02f,joint,.012f);
    for (float v : {.16f,.33f}) seam(g,hull,false,{at(56),v},{at(12.4f),v},.018f,joint,.012f);
    for (float n : {11.3f,11.6f}) pane(g,hull,false,{at(n),turn(n,5.2f)},{.07f,.07f},Alloy,10,.016f);
    // Strakes beside the cockpit keep the flow on the fin.
    const V3 a=hull(at(10.4f),turn(10.4f,5.55f)),b=hull(at(11.9f),turn(11.9f,5.5f));
for (float d : {1.f,-1.f}) {const V3 h=Up*(.012f*d),tip=b+V3{0,.26f,0}; d>0 ? g.tri(a+h,tip+h,b+h,mats[0]) : g.tri(a+h,b+h,tip+h,mats[0]);}
}

void concordeLift(Aircraft& plane,Geo g,int livery,int detail) {
    const Colours& c=Coats[std::size_t(livery)];
    const bool bare=livery==4;
    const Mat top=bare ? steel(c.crown,.27f) : enamel(0xeeefec),under=bare ? steel(0x9aa2a6,.3f) : enamel(0xe3e5e3);
    const auto& w=concordeWing;
    const int nv=detail==0 ? 20 : detail==1 ? 8 : 4;
    const auto n=[&](float length){return std::max(1,int(std::ceil(length/(detail==0 ? .6f : detail==1 ? 1.8f : 4.f))));};
    // The hinge is a straight line across the changing chord.
    const auto hinge=[](float y) {const float lead=concordeWing(y,0,1).x,rear=concordeWing(y,1,1).x; return 1-lerp(2.25f,1.35f,sat((y-1.6f)/10.8f))/(lead-rear);};
    const auto share=[](float y,float n0){const float lead=concordeWing(y,0,1).x,rear=concordeWing(y,1,1).x; return chordwise((lead-at(n0))/(lead-rear));};
    // Three elevons a side, the outer two in one piece from afar.
    struct Elevon {float a,b; Travel t;};
    const std::array<Elevon,3> elevons{{{1.62f,4.02f,{.elevator=.30f,.aileron=.10f}},{7.05f,detail ? 12.25f : 9.75f,{.elevator=.28f,.aileron=.26f}},{9.75f,12.25f,{.elevator=.26f,.aileron=.28f}}}};
    if (detail==2) panelled(g,w,.5f,12.8f,1.f,6,nv,top,under);
    else {
        panelled(g,w,.5f,1.62f,1.f,n(1.4f),nv,top,under);
        if (detail) panelled(g,w,1.62f,4.02f,hinge,n(3),nv,top,under);
        else bayed(g,w,1.62f,4.02f,hinge,1.68f,3.96f,[&](float y){return share(y,37.f);},[&](float y){return share(y,39.75f);},n(3),nv,top,under);
        panelled(g,w,4.02f,7.05f,1.f,n(3),nv,top,under);
        panelled(g,w,7.05f,9.75f,hinge,n(3),nv,top,under);
        panelled(g,w,9.75f,12.25f,hinge,n(3),nv,top,under);
        panelled(g,w,12.25f,12.8f,1.f,detail ? 2 : 5,nv,top,under);
        for (const Elevon& e : std::span(elevons).first(detail ? 2 : 3)) {
            control(plane,w,e.a,e.b,hinge,e.t,n(e.b-e.a),detail ? 2 : 5,top,under);
            mirrorPart(plane);
        }
    }
    // The engine box hangs under the wing. Its front is open to two ducts.
    const int around=detail==0 ? 40 : detail==1 ? 20 : 8;
    skin(g,under,detail==0 ? 14 : detail==1 ? 5 : 2,around,[&](float u,float t){return podSkin(lerp(40.f,51.2f,u),t,0);},true);
    skin(g,Pale,1,around,[&](float u,float t){return podSkin(40,t,.045f*u);});
    skin(g,{0x3b434a,.5f,.3f},detail ? 1 : 3,around,[&](float u,float t){return podSkin(lerp(40.f,43.6f,u),t,.045f);});
    skin(g,{0x07090b,.8f},1,around,[&](float u,float t){V3 p=podSkin(43.6f,t,.045f); return lerp(p,V3{p.x,PodMid,3.65f},u);});
    skin(g,Hot,1,around,[&](float u,float t){V3 p=podSkin(51.2f,t,0); return lerp(p,V3{p.x,PodMid,3.62f},u);},true);
    for (float y : Engines) olympus(g.local(V3{at(51.3f),y,3.63f}),detail);
    if (detail) return;
    // Wall between the ducts, its edge swept with the lips.
    const V3 s0{at(40.1f),PodMid,2.80f},s1{at(40.1f)+1.22f,PodMid,PodTop-.06f},back{3.5f,0,0};
    g.quad(s0-V3{0,.05f,0},s1-V3{0,.05f,0},s1-V3{0,.05f,0}-back,s0-V3{0,.05f,0}-back,under);
    g.quad(s1+V3{0,.05f,0},s0+V3{0,.05f,0},s0+V3{0,.05f,0}-back,s1+V3{0,.05f,0}-back,under);
    g.quad(s0+V3{0,.05f,0},s1+V3{0,.05f,0},s1-V3{0,.05f,0},s0-V3{0,.05f,0},Pale);
    // The ramps in the roof of the ducts come down with power.
    Geo ramp=movingPart(plane,{at(40.f)+.95f,PodMid,4.44f},{0,1,0},{.power=-.13f});
    for (float y : Engines) ramp.beam({at(40.f)+.95f,y,4.42f},{at(40.f)-1.35f,y,4.02f},1.17f,.05f,steel(0x8a9298,.35f));
    mirrorPart(plane);
    // Well of the main gear and its door.
    const auto low=[&](float y,float v){return w(y,v,-1);};
    const auto door=[&](float u,float v){const float y=lerp(3.96f,1.68f,v); return low(y,share(y,lerp(39.75f,37.f,u)));};
    bay(g,door,4.74f);
    bayLeaf(plane,door,1.52f,under,4,4,.045f);
    mirrorPart(plane);
    const Mat joint{bare ? 0x747c80u : 0xaeb3b4u,.55f};
    const auto deck=[&](float y,float v){return w(y,v,1);};
    for (float x : {27.f,30.4f,33.6f,36.6f,39.6f,42.4f,45.2f,47.6f}) { // Spars, straight across from the root to the leading edge.
        float tip=1.7f;
        while (tip<12.3f && w(tip,0,1).x>at(x)+.35f) tip+=.1f;
        const auto line=[&](const auto& face,bool flip,float from,float to) {
            const int parts=std::max(2,int((to-from)/.8f));
            for (int i=0;i<parts;++i) {const float a=lerp(from,to,float(i)/parts),b=lerp(from,to,float(i+1)/parts); seam(g,face,flip,{a,share(a,x)},{b,share(b,x)},.02f,joint,.012f);}
        };
        line(deck,false,1.6f,tip);
        if (x<37 || x>47) line(low,true,1.7f,std::max(2.f,tip-.55f)); // It ends before the droop of the leading edge.
    }
    for (float y : {2.6f,4.1f,5.5f,7.f,8.6f,10.2f}) {seam(g,deck,false,{y,.10f},{y,chordwise(hinge(y))-.015f},.02f,joint,.012f); if (y<4.f || y>7) seam(g,low,true,{y,.10f},{y,chordwise(hinge(y))-.015f},.02f,joint,.012f);}
    for (float y : {1.62f,4.02f}) for (const auto& [face,flip] : {std::pair{1.f,false},{-1.f,true}}) seam(g,[&](float u,float v){return w(u,v,face);},flip,{y,.02f},{y,chordwise(hinge(y))-.01f},.03f,joint,.012f); // Over the joints of the panel with the bay.
    for (int i=0;i<12;++i) seam(g,low,true,{1.9f+.85f*i,.02f},{1.9f+.85f*i,.13f},.03f,Ink,.014f); // The segments of the leading edge show from below.
    for (float y : {8.2f,9.3f,10.3f,11.6f}) canoe(g,under,low(y,chordwise(hinge(y)-.10f))+V3{0,0,.03f},low(y,chordwise(hinge(y)+.02f))-Up*.05f,.11f,.17f,10,10,.45f); // Elevon jacks.
    for (float n0 : {43.f,45.4f,48.6f}) for (int i=0;i<18;++i) { // Cowl doors.
        const float a=.13f+.74f*i/18,b=.13f+.74f*(i+1)/18;
        const auto p=[&](float t,float d){return podSkin(n0+d,t,-.012f);};
        g.quad(p(a,.012f),p(a,-.012f),p(b,-.012f),p(b,.012f),Ink);
    }
    pane(g,deck,false,{1.72f,.10f},{.09f,.13f},lit(0xfff6de,2.4f),12,.02f);
}
} // namespace

void concorde(Aircraft& plane,Mat,int livery,int detail) {
    const Colours& c=Coats[std::size_t(livery)];
    Mesh half;
    concordeBody({half},livery,detail);
    concordeLift(plane,{half},livery,detail);
    mirrorBody({plane.body},half);

    Geo g{plane.body};
    const bool bare=livery==4;
    const auto both=[&](Geo to,const auto& draw) {
        Mesh side;
        draw(Geo{side});
        mirrorBody(to,side);
    };
    const auto hull=loft(concordeRing),visor=loft(visorRing);
    // The nose hangs 12.5 degrees low while the gear is down, so the crew sees the runway.
    const Mat cone=enamel(c.nose);
    const auto noseSkin=[&](Geo to) {
        const float rear=at(Joint)+.012f;
        browed(to,rear,at(Brow),cone,detail ? 2 : 6,detail ? 5 : 10);
        const auto cuts=stations(at(Brow),Nose,detail ? 6 : 16,.2f,.6f);
        plates(to,hull,cuts,1,[](int j,float){return float(j);},100,detail ? 10 : 24,[&](int,int){return &cone;});
        bulkhead(to,browLine,rear,false,{0x5d666c,.6f,.2f},detail ? 8 : 24);
    };
    const auto visorSkin=[&](Geo to) {
        const Mat view=glass(0x14222c,.6f);
        const auto shell=[&](float x,float v){return visor(x,v*sill(x));};
        const float front=at(Brow),rear=at(Roof);
        skin(to,cone,detail ? 4 : 12,detail ? 5 : 12,[&](float u,float v){return shell(lerp(rear,front,u),v);});
        skin(to,Dark,detail ? 4 : 12,detail ? 5 : 12,[&](float u,float v){return shell(lerp(rear,front,u),v)-Up*.03f;},true);
        const int gu=detail ? 2 : 5;
        window(to,shell,{V2{at(9.80f),.05f},{at(6.75f),.06f},{at(6.95f),.47f},{at(9.80f),.47f}},view,gu,gu,.03f,.018f);
        window(to,shell,{V2{at(9.80f),.54f},{at(7.05f),.54f},{at(7.75f),.92f},{at(9.80f),.93f}},view,gu,gu,.03f,.018f);
    };
    if (detail<2) {
        Geo probe=bayDoor(plane,{at(7.75f),0,5.15f},{0,1,0},.218f);
        both(probe,noseSkin);
        probe.tube({Nose-.25f,0,4.98f},{Nose+.95f,0,4.98f},.022f,Alloy,detail ? 5 : 10);
        if (!detail) for (float s : {-1.f,1.f}) {
            const V3 p{at(4.6f),s*.55f,4.95f};
            probe.tube(p,p+V3{.05f,s*.15f,-.05f},.015f,Alloy,6);
            probe.tube(p+V3{0,s*.15f,-.05f},p+V3{.32f,s*.15f,-.05f},.013f,Alloy,6);
        }
        // The visor sinks into the nose at the same time.
        constexpr float dip=.08f;
        both(bayDoor(plane,V3{at(8),0,6.1f}+slide({1.5f,-1.55f},-dip),{0,1,0},dip),visorSkin);
    }

    // Fin with a rudder in two pieces.
    const auto& f=concordeFin;
    const Mat fin=enamel(c.fin),foot=enamel(c.foot),stripe=enamel(c.stripe);
    const auto hinge=[](float z){const float lead=finLead(z),rear=concordeFin(z,1,1).x; return (lead-at(lerp(55.75f,57.5f,(z-7.4f)/4.6f)))/(lead-rear);};
    const int nv=detail==0 ? 16 : detail==1 ? 7 : 3;
    struct Zone {float a,b; Mat m;};
    const std::array<Zone,4> zones{{{7.42f,9.1f,foot},{9.1f,9.32f,stripe},{9.32f,9.62f,foot},{9.62f,12.02f,fin}}};
    panelled(g,f,6.7f,7.42f,1.f,detail ? 1 : 4,nv,foot,foot);
    if (detail==2) {panelled(g,f,7.42f,9.62f,1.f,1,nv,foot,foot); panelled(g,f,9.62f,12.2f,1.f,1,nv,fin,fin);}
    else {
        for (const Zone& z : zones) {
            const int nz=std::max(1,int((z.b-z.a)*(detail ? .8f : 3.f)));
            panelled(g,f,z.a,z.b,hinge,nz,nv,z.m,z.m);
        }
        panelled(g,f,12.02f,12.2f,1.f,1,nv,fin,fin);
        control(plane,f,7.42f,9.7f,hinge,{.rudder=.42f},detail ? 2 : 5,detail ? 2 : 6,foot,foot);
        control(plane,f,9.7f,12.02f,hinge,{.rudder=.42f},detail ? 2 : 5,detail ? 2 : 6,fin,fin);
    }
    wingtip(g,f,12.2f,{-.03f,0,.05f},detail==0 ? 10 : 3,fin);

    if (detail<2) {
        const Mat ink{c.letters,.35f,.05f};
        lettering(g,concordeRing,at(19.2f),6.86f,.52f,c.name,ink,4,.018f);
        lettering(g,concordeRing,at(49.6f),6.85f,.36f,c.number,ink,3,.018f);
    }
    if (!detail) {
        const auto noseDoor=[&](float u,float v) {
            const float x=lerp(at(20.69f),at(15.41f),u),y=lerp(.428f,.002f,v);
            return hull(x,1-std::asin(sat(y/concordeRing(x).half))/Pi);
        };
        bayLeaf(plane,noseDoor,1.65f,bare ? steel(c.belly,.26f) : enamel(c.belly),8,2,.04f);
        mirrorPart(plane);
        both(g,[&](Geo to){bay(to,noseDoor,5.25f,true);});
    }
    if (!detail) {
        const Mat joint{tint(c.fin,livery==1 ? 1.45f : .74f),.5f};
        for (float side : {-1.f,1.f}) {
            const auto face=[&](float z,float v){return f(z,v,side);};
            for (float z : {8.4f,10.4f,11.3f}) seam(g,face,side<0,{z,.06f},{z,chordwise(hinge(z))-.02f},.018f,joint,.012f);
            const V3 jack=f(8.5f,chordwise(hinge(8.5f)),side);
            canoe(g,foot,jack+V3{.7f,0,0},jack-V3{.55f,0,0},.09f,.10f,8,8,.5f);
            g.ellipsoid({at(48.6f),side*12.62f,3.98f},{.18f,.05f,.05f},glass(side<0 ? 0xb72e24 : 0x218561,.35f),12,6);
        }
        for (float n : {21.f,30.f}) faired(g,{at(n),0,7.36f},{at(n+.2f),0,7.78f},.38f,.045f,enamel(c.crown));
        for (float n : {23.f,33.f}) faired(g,{at(n),0,4.14f},{at(n+.2f),0,3.76f},.36f,.045f,enamel(c.belly));
        g.ellipsoid({at(26),0,7.42f},{.14f,.10f,.10f},glass(0xb23222,.3f),12,6);
        g.ellipsoid({at(34.4f),0,4.08f},{.14f,.10f,.09f},glass(0xb23222,.3f),12,6);
        g.ellipsoid({at(61.62f),0,6.44f},{.10f,.05f,.05f},lit(0xf4f6ff,1.2f),10,5);
        g.tube({at(61.4f),0,6.32f},{at(61.9f),0,6.33f},.03f,Alloy,8); // Fuel jettison.
    }

    // Tall legs: a pair in front that folds forward, two bogies that fold inward and the little bumper under the tail.
    plane.legs={{{at(20.31f),0,4.55f},1.60f,{}},{{0,-3.86f,4.62f},1.72f,{},{-1,0,0}},{{0,3.86f,4.62f},1.72f,{},{1,0,0}},{{at(56.2f),0,5.7f},-1.45f,{}}};
    truck({plane.legs[0].mesh},{4.55f,.395f,.27f,1,0,.52f,.10f,0xfff6de},0,detail);
    truck({plane.legs[1].mesh},{4.62f,.60f,.40f,2,1.67f,.68f,.145f},-1,detail);
    truck({plane.legs[2].mesh},{4.62f,.60f,.40f,2,1.67f,.68f,.145f},1,detail);
    Geo bumper{plane.legs[3].mesh};
    bumper.tube({0,0,.1f},{-.35f,0,-1.45f},.055f,Pale,detail ? 5 : 10);
    if (detail<2) {
        bumper.tube({.75f,0,-.05f},{-.22f,0,-.95f},.035f,Pale,detail ? 4 : 8);
        for (float s : {-1.f,1.f}) tire(bumper,{-.35f,.11f*s,-1.45f},.20f,.13f,1);
    }
}

constinit const Fittings ConcordeFit{
    .lamp={18.35f,0,2.95f},.jets={{{-13.42f,4.84f,3.63f},{-13.42f,6.16f,3.63f}}},.nozzle=.55f,
    .tip={-10.1f,12.62f,3.98f},.tail={-23.12f,0,6.44f},
    .eye={28.3f,0,6.72f},.main={0,3.86f,4.62f},.noseRadius=.395f,.mainRadius=.60f,.halfWidth=.55f,
    .paint=0xf1f1ee,.burner=0xff8a3c,.draw=concorde,.muzzle={4.35f,6.40f,4.07f},
    .nose={18.19f,0,4.55f},.coats={0x2b1d3a,0xe9e4d6,0xa52825,0xaab2b6},.crew=false,
};

} // namespace night

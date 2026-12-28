#include "NSAirliner.h"

namespace night {
namespace {
using namespace airwork;

// Port Sable's own container carrier: a lifting body that runs out into 76 m of wing, with ten electric fans along its back edge.
struct Colours {
    std::string_view name,number;
    RGB crown,belly,accent,fin,mark,letters;
};
constexpr std::array<Colours,LiveryCount> Coats{{
    {"CUMULUS","PS-900",0xd9dfe2,0xaebac1,0x1f5a78,0xd9dfe2,0x1f5a78,0x1f5a78},
    {"VESPER","PS-901",0x2b1d3a,0x1b1426,0xd2506e,0xd2506e,0xf3dfe4,0xf3dfe4},
    {"KILN FREIGHT","PS-902",0xe0932a,0x343b42,0x343b42,0x343b42,0xe0932a,0x2a2f34},
    {"RIMEHOOK","PS-903",0xf0f0ec,0x1c3354,0xd8662a,0xd8662a,0xf0f0ec,0x1c3354},
    {"SALTGLASS","PS-904",0x1d5a58,0xe9e4d6,0x8fd6bf,0xe9e4d6,0x1d5a58,0xe9e4d6}
}};
constexpr RGB Glow=0x6ee7ff;
constexpr float Tip=42,Hinge=-19.2f,Tail=-21.8f; // Span station of the wing tip, then the line and the end of the elevator.

float leadLine(float s) {return section(s,{{0,26},{1.5f,25.7f},{3,24.8f},{4.5f,23.1f},{6,20.7f},{8,16.6f},{10.6f,11.6f},{14,6.6f},{20,1.2f},{28,-4.5f},{36,-10.2f},{38,-12.4f},{Tip,-17.4f}});}
float rearLine(float s) {
    const float wing=s<20 ? lerp(-15.f,-11.6f,(s-10.6f)/9.4f) : lerp(-11.6f,-19.2f,(s-20)/(Tip-20));
    return lerp(Tail,wing,smooth(9.75f,11.3f,s));
}
// One surface from the centre line over the body and the wing to the end of the winglet.
V3 cloud(float s,float v,float side) {
    const auto out=[](float q){return section(q,{{0,0},{35.8f,35.8f},{37.4f,37.1f},{38.8f,37.7f},{Tip,38}});};
    const auto high=[](float q){return section(q,{{0,5},{4,5.03f},{8,5.45f},{10.6f,5.95f},{20,6.95f},{35.8f,8.48f},{37.4f,8.85f},{38.8f,9.7f},{Tip,12.6f}});};
    const float lead=leadLine(s),q=std::max(.1f,s);
    const V2 span=unit(V2{out(q+.1f)-out(q-.1f),high(q+.1f)-high(q-.1f)});
    return airfoil({lead,out(s),high(s)},lead-rearLine(s),section(s,{{0,7.7f},{3,7.4f},{6,6.5f},{8,5.3f},{10.6f,3.7f},{14,2.5f},{20,1.7f},{30,.95f},{36,.55f},{Tip,.22f}}),s<4 ? V2{1,0} : span,v,side,.56f);
}
float chordAt(float s,float x) {const float lead=leadLine(s); return chordwise(sat((lead-x)/(lead-rearLine(s))));} // The v where the skin passes a station.
V3 deck(float s,float v) {return cloud(s,v,1);}
V3 keel(float s,float v) {return cloud(s,v,-1);}
V3 keelAt(float x,float y) {return keel(y,chordAt(y,x));}

// Wheel bays: a half one on the centre line and a long one on each side for two bogies.
constexpr float NoseIn=12.5f,NoseOut=16.35f,NoseWide=.84f,MainLong=5.7f,MainIn=3.45f,MainOut=5.55f;
V3 noseDoor(float u,float v) {return keelAt(lerp(NoseIn,NoseOut,u),lerp(NoseWide,.002f,v));}
V3 mainBay(float u,float v) {return keelAt(lerp(-MainLong,MainLong,u),lerp(MainOut,MainIn,v));}

// The fans sit in one shelf on the back of the body.
constexpr int Fans=5;
constexpr float Lip=-9.4f,Wall=-18.5f,Axis=6.70f,Pitch=1.8f,Shelf=9.1f;
float shelfTop(float x) {return section(-x,{{9.4f,8.62f},{11,8.92f},{14,8.66f},{18.5f,7.66f}});}
V3 shelf(float u,float x,float lower) { // U runs from the centre line to the root of the fin.
    const float z=shelfTop(x)-lower;
    return {x,u*(Shelf+.23f*(z-5.2f)),z};
}

V3 finSkin(float t,float v,float side) { // T is the height. The pair leans outward.
    const float k=(t-5.f)/9.f,lead=section(t,{{5,-5.6f},{7,-7.9f},{9,-9.9f},{14,-16.3f}});
    return airfoil({lead,lerp(9.1f,11.2f,k),t},lead-lerp(-19.6f,-21.6f,k),lerp(1.05f,.34f,k),{.227f,.974f},v,side);
}

void bladeDisc(Geo g,float r,int blades,float facing,Mat m,int detail) { // Seen from +X, or from behind with a facing of -1.
    g.cone({0,0,0},{.001f*facing,0,0},r,r,{0x07090b,.8f},detail ? 10 : 24);
    for (int i=0;i<blades;++i) {
        const float a=Tau*i/blades,w=Tau/blades;
        const auto p=[&](float q,float turn,float x){const V2 d=dir(a+turn*w)*(q*r); return V3{facing*x,d.x,d.y};};
        const V3 q0=p(.28f,-.40f,.05f),q1=p(.98f,-.05f,.05f),q2=p(.98f,.50f,.16f),q3=p(.28f,.30f,.20f);
        facing>0 ? g.quad(q0,q1,q2,q3,m) : g.quad(q3,q2,q1,q0,m);
    }
    lathe(g,Alloy,detail ? 2 : 6,detail ? 8 : 18,[&](float u){return V2{facing*.55f*r*(1-u),.30f*r*std::sqrt(sat(u*(2-u)))+.001f};},facing>0);
}

void drive(Geo g,int detail) { // The shelf with its intake in front and five nozzles behind.
    const Mat dark{0x2b333a,.45f,.35f},black{0x090c0f,.8f},shell{0x3a444c,.4f,.3f,0,Surface::Paint};
    const int nu=detail==0 ? 10 : detail==1 ? 4 : 2,nv=detail==0 ? 12 : detail==1 ? 4 : 2;
    const float lip=detail==2 ? .4f : .18f;
    const auto middle=[](V3 p){const float v=chordAt(p.y,p.x); return .5f*(deck(p.y,v).z+keel(p.y,v).z);}; // Walls end inside the body.
    skin(g,shell,nu,detail==2 ? 3 : nv,[&](float u,float v){return shelf(u,detail==2 ? section(v,{{0,Lip},{1/3.f,-11},{2/3.f,-14},{1,Wall}}) : lerp(Lip,Wall,v),0);});
    skin(g,Pale,nu,detail ? 1 : 5,[&](float u,float v){const float a=Pi*v; return shelf(u,Lip,.5f*lip*(1-std::cos(a)))+V3{.13f*std::sin(a),0,0};},true); // Bright lip.
    skin(g,dark,nu,2,[&](float u,float v){return shelf(u,lerp(Lip,Lip-3.2f,v),lip);},true);
    skin(g,black,nu,1,[&](float u,float v){const V3 p=shelf(u,Lip-3.2f,.1f); return V3{p.x,p.y,lerp(p.z,middle(p),v)};},true);
    skin(g,dark,nu,2,[&](float u,float v){const V3 p=shelf(u,Wall,0); return V3{p.x,p.y,lerp(p.z,middle(p),v)};});
    if (detail==2) {
        const V3 a{Wall-.05f,.2f,6.f},b{Wall-.05f,8.8f,6.f},h{0,0,1.3f};
        g.quad(a,a+h,b+h,b,lit(0x1f4a55,.6f)); return;
    }
    const int sides=detail ? 12 : 30;
    for (int i=0;i<Fans;++i) {
        const float y=Pitch*(i+.5f);
        const float front=cloud(y,chordAt(y,Lip-3.f),1).z;
        Geo in=g.local(V3{Lip-3.05f,y,lerp(front,shelfTop(Lip-3.f)-.18f,.5f)});
        bladeDisc(in,.86f,detail ? 7 : 15,1,steel(0x707a83,.28f),detail);
        if (i<Fans-1) { // Splitters between the intakes.
            const float z=cloud(y+.5f*Pitch,chordAt(y+.5f*Pitch,Lip-1.2f),1).z-.2f;
            faired(g,{Lip-1.7f,y+.5f*Pitch,z},{Lip-1.3f,y+.5f*Pitch,shelfTop(Lip-1.7f)-.3f},1.5f,.16f,shell,detail ? 6 : 12);
        }
        Geo n=g.local(V3{Wall,y,Axis});
        const auto lap=[&](Mat m,V2 a,V2 b){lathe(n,m,1,sides,[&](float u){return lerp(a,b,u);},true);};
        lap(shell,{.05f,.86f},{-.62f,.80f}); lap(Pale,{-.62f,.80f},{-.66f,.77f}); lap(Pale,{-.66f,.77f},{-.62f,.74f}); lap(dark,{-.62f,.74f},{-.06f,.76f});
        lap(lit(Glow,2.2f),{-.30f,.745f},{-.22f,.745f});
        bladeDisc(n.local(V3{-.05f,0,0}),.76f,detail ? 6 : 11,-1,steel(0x59656e,.3f),detail);
    }
}

void cloudBody(Aircraft& plane,Geo g,int livery,int detail) {
    const Colours& c=Coats[std::size_t(livery)];
    const Mat top=enamel(c.crown),under=enamel(c.belly),accent=enamel(c.accent);
    const int nv=detail==0 ? 26 : detail==1 ? 10 : 5;
    constexpr float Side=6.4f;
    const auto end=[](float s){return chordAt(s,Hinge);};
    // The body out to beside the main gear. The bays are left open below.
    if (detail==2) {
        for (auto [a,b] : {std::pair{0.f,3.f},{3.f,Side}}) {skin(g,top,1,nv,[&](float u,float v){return deck(lerp(a,b,u),v);}); skin(g,under,1,nv,[&](float u,float v){return keel(lerp(a,b,u),v);},true);}
    } else {
        skin(g,top,detail ? 5 : 14,nv,[&](float u,float v){const float s=Side*u; return deck(s,v*end(s));});
        const std::array<float,7> cuts{0,NoseWide,2.f,MainIn,MainOut,6.f,Side};
        plates(g,keel,cuts,6,[&](int j,float s) {
            constexpr std::array<float,5> x{NoseOut,NoseIn,MainLong,-MainLong,Hinge};
            return j==0 ? 0.f : j==6 ? end(s) : j==5 ? chordAt(s,-12.f) : chordAt(s,x[std::size_t(j)-1]);
        },detail ? 1.3f : .5f,detail ? 10 : 34,[&](int i,int j) -> const Mat* {
            return !detail && ((i==0 && j==1) || (i==3 && j==3)) ? nullptr : &under;
        },true);
        skin(g,Dark,detail ? 5 : 14,1,[&](float u,float v){const float s=Side*u; return lerp(deck(s,end(s)),keel(s,end(s)),v);});
    }
    const auto n=[&](float length){return std::max(1,int(std::ceil(length/(detail==0 ? .8f : detail==1 ? 2.8f : 8.f))));};
    const auto rise=[&](float s) {const float lead=leadLine(s); return (lead-Hinge)/(lead-Tail);};
    const auto flap=[](float s) {const float chord=leadLine(s)-rearLine(s); return 1-2.6f/chord;};
    const auto outer=[](float s) {const float chord=leadLine(s)-rearLine(s); return 1-lerp(2.3f,1.35f,(s-20.6f)/14.4f)/chord;};
    if (detail==2) {
        for (auto [a,b] : {std::pair{Side,8.8f},{8.8f,11.3f},{11.3f,20.f},{20.f,31.5f}}) panelled(g,cloud,a,b,1.f,1,nv,top,under);
        panelled(g,cloud,31.5f,Tip,1.f,3,2,accent,accent);
    } else {
        panelled(g,cloud,Side,8.7f,rise,n(2.4f),nv,top,under);
        panelled(g,cloud,8.7f,11.3f,1.f,n(4.f),nv,top,under);
        panelled(g,cloud,11.3f,20.2f,flap,n(7),nv,top,under);
        panelled(g,cloud,20.2f,20.6f,1.f,1,nv,top,under);
        panelled(g,cloud,20.6f,31.5f,outer,n(7),nv,top,under);
        panelled(g,cloud,31.5f,35.f,outer,n(2.4f),nv,accent,accent);
        panelled(g,cloud,35.f,Tip,1.f,detail ? 4 : 14,detail ? 6 : 14,accent,accent);
        // The elevator runs under all ten nozzles.
        control(plane,cloud,.04f,8.66f,rise,{.elevator=.34f},n(7),detail ? 2 : 5,top,under); mirrorPart(plane);
        control(plane,cloud,11.3f,20.2f,flap,{.flap=-.60f},n(7),detail ? 2 : 6,top,under);
        repivot(plane,slide(V2{-.9f,-.22f},.60f)); mirrorPart(plane);
        control(plane,cloud,20.6f,35.f,outer,{.elevator=.12f,.aileron=.38f},n(9),detail ? 2 : 6,top,under); mirrorPart(plane);
    }
    wingtip(g,cloud,Tip,{-.05f,0,.12f},detail==0 ? 12 : 3,accent);
    drive(g,detail);

    // Two leaning fins close the shelf.
    const Mat fin=enamel(c.fin);
    const int fv=detail==0 ? 14 : detail==1 ? 6 : 3;
    if (detail==2) panelled(g,finSkin,5.66f,14.f,1.f,2,fv,fin,fin);
    else {
        panelled(g,finSkin,5.66f,7.9f,1.f,detail ? 1 : 3,fv,fin,fin);
        panelled(g,finSkin,7.9f,13.3f,.70f,detail ? 2 : 5,fv,fin,fin);
        panelled(g,finSkin,13.3f,14.f,1.f,1,fv,fin,fin);
        control(plane,finSkin,7.9f,13.3f,.70f,{.rudder=.44f},detail ? 2 : 4,detail ? 2 : 6,fin,fin); mirrorPart(plane);
    }
    wingtip(g,finSkin,14.f,{-.05f,.02f,.12f},detail==0 ? 10 : 3,fin);

    // A band of glass across the brow, no higher than a person, gives away the size.
    const Mat dark=glass(0x0d1820,.6f);
    const auto back=[](float s,float d){return chordwise(d/(leadLine(s)-rearLine(s)));};
    if (detail==2) {skin(g,dark,2,1,[&](float u,float v){const float s=4.4f*u; return deck(s,back(s,lerp(2.f,3.2f,v)))+Up*.06f;});}
    else {
    constexpr std::array<float,6> posts{.0f,.86f,1.74f,2.64f,3.56f,4.5f};
    for (std::size_t i=0;i+1<posts.size();++i) {
        const float a=posts[i]+.06f,b=posts[i+1]-.06f;
        window(g,deck,{V2{a,back(a,2.02f)},{b,back(b,2.02f)},{b,back(b,3.1f)},{a,back(a,3.1f)}},dark,detail ? 1 : 3,detail ? 1 : 3,.05f,.03f);
    }
    }

    if (!detail) { // From afar the bays stay shut.
        bay(g,noseDoor,4.15f,true);
        bayLeaf(plane,noseDoor,1.6f,under,6,1); mirrorPart(plane);
        bay(g,mainBay,6.2f);
        bayLeaf(plane,[](float u,float v){return mainBay(u,.499f*v);},1.6f,under,6,2); mirrorPart(plane);
        bayLeaf(plane,[](float u,float v){return mainBay(1-u,1-.499f*v);},1.6f,under,6,2); mirrorPart(plane);
    }

    // Paint: a broad stripe down each side of the back and bars across the wing, above and below.
    const auto stripe=[&](const auto& face,bool flip,float s0,float s1,float x0,float x1,Mat m,float lift) {
        skin(g,m,detail ? 1 : 3,detail==0 ? 40 : detail==1 ? 8 : 5,[&](float u,float v) {
            const float s=lerp(s0,s1,u),t=chordAt(s,lerp(std::min(x0,leadLine(s)-1.5f),x1,v));
            return face(s,t)+facing(face,s,t,flip)*lift;
        },flip);
    };
    const float raised=detail==0 ? .02f : detail==1 ? .06f : .14f; // Fewer steps cut deeper into the curve.
    stripe(deck,false,5.35f,6.35f,25,-8.6f,accent,detail==2 ? .14f : .035f);
    if (detail<2) stripe(deck,false,6.75f,6.95f,25,-8.6f,accent,.035f);
    for (float s : {27.4f,29.4f}) {
        overlay(g,accent,deck,false,{s,detail==2 ? .12f : .004f},{s+1.1f,chordwise(.80f)},detail ? 1 : 2,detail==0 ? 14 : detail==1 ? 9 : 4,raised);
        overlay(g,accent,keel,true,{s,detail==2 ? .12f : .004f},{s+1.1f,chordwise(.80f)},detail ? 1 : 2,detail==0 ? 14 : detail==1 ? 9 : 4,raised);
    }
    // Lights along the chines, the running gear of a harbour at night.
    stripe(keel,true,7.4f,7.52f,14.5f,-13.5f,lit(Glow,1.5f),detail==2 ? .14f : .05f);
    if (detail) return;

    const Mat joint{tint(c.crown,livery==1 ? 1.45f : .80f),.5f},low{tint(c.belly,livery==0 || livery==4 ? .78f : 1.45f),.5f};
    const auto across=[&](const auto& face,bool flip,float x,float s0,float s1,float width,Mat m,float lift) { // A line at one station.
        float tip=s1;
        while (tip>s0 && leadLine(tip)<x+.12f) tip-=.05f;
        const int parts=std::max(2,int((tip-s0)/.35f));
        const auto stop=[&](int i){const float t=float(i)/parts; return lerp(s0,tip,t*(2-t));}; // Closer together where the line reaches the leading edge.
        for (int i=0;i<parts;++i) {const float a=stop(i),b=stop(i+1); seam(g,face,flip,{a,chordAt(a,x)},{b,chordAt(b,x)},width,m,lift);}
    };
    const auto lengthwise=[&](const auto& face,bool flip,float s,float x0,float x1,float width,Mat m,float lift) {
        seam(g,face,flip,{s,chordAt(s,x0)},{s,chordAt(s,x1)},width,m,lift);
    };
    // The whole chin swings up for loading. Hinges on the brow, latches below.
    for (int i=0;i<12;++i) {const float a=.56f*i,b=.56f*(i+1); seam(g,deck,false,{a,back(a,1.35f)},{b,back(b,1.35f)},.10f,Ink,.03f);}
    constexpr float Chin=18.4f,Flank=7.05f; // The two lines meet on the flank.
    const auto curl=[&](int i){const float t=i/8.f,s=lerp(6.72f,Flank,t*(2-t)); return V2{s,chordAt(s,lerp(leadLine(6.72f)-1.35f,Chin,t))};};
    for (int i=0;i<8;++i) seam(g,deck,false,curl(i),curl(i+1),.10f,Ink,.03f);
    seam(g,deck,false,curl(8),{Flank,0},.10f,Ink,.03f);
    seam(g,keel,true,{Flank,0},{Flank,chordAt(Flank,Chin)},.10f,Ink,.03f);
    across(keel,true,Chin,0,7.4f,.10f,Ink,.03f);
    for (float s : {.9f,2.7f,4.5f}) {const V3 p=deck(s,back(s,1.35f)); g.beam(p+V3{.35f,0,.0f},p+V3{-.35f,0,.16f},.22f,.10f,Alloy);}
    for (float s : {1.6f,3.2f,4.8f}) pane(g,keel,true,{s,chordAt(s,18.7f)},{.16f,.10f},Alloy,8,.03f);
    // Three pairs of belly doors, each as wide as a container is long, with striped sills.
    for (float x : {9.9f,3.7f,-2.5f,-8.7f}) across(keel,true,x,0,2.95f,.09f,Ink,.03f);
    lengthwise(keel,true,2.95f,9.9f,-8.7f,.09f,Ink,.03f);
    lengthwise(keel,true,.012f,9.9f,-8.7f,.05f,Ink,.03f);
    for (int i=0;i<31;++i) {
        const float x=9.75f-.6f*i;
        skin(g,Mat{0xe3b13a,.5f},1,1,[&](float u,float v){const float s=lerp(3.02f,3.24f,u); return keel(s,chordAt(s,x-.3f*v-.18f*u))-Up*.02f;},true);
    }
    for (float x : {14.f,8.f,2.f,-4.f}) across(deck,false,x,0,20.f,.03f,joint,.012f);
    for (float s : {2.2f,4.3f,8.2f}) lengthwise(deck,false,s,17.f,-8.8f,.03f,joint,.012f);
    for (float x : {11.2f,-10.4f,-15.f}) across(keel,true,x,0,15.f,.03f,low,.012f);
    for (float s : {6.4f,8.7f,11.3f,14.f,17.f,20.4f,24.f,32.f}) seam(g,keel,true,{s,.03f},{s,chordwise(s<8.8f ? .93f : s<20.3f ? .84f : .78f)},.03f,low,.012f);
    for (float s : {6.4f,11.3f,14.f,17.f,20.4f,24.f,32.f}) seam(g,deck,false,{s,.03f},{s,chordwise(s<20.3f ? .84f : .78f)},.03f,joint,.012f);
    for (float share : {.14f,.62f}) for (auto [a,b] : {std::pair{11.f,20.f},{20.f,27.f},{31.f,34.8f}}) {seam(g,deck,false,{a,chordwise(share)},{b,chordwise(share)},.03f,joint,.012f); seam(g,keel,true,{a,chordwise(share)},{b,chordwise(share)},.03f,low,.012f);}
    // Heat from the batteries leaves through grilles on the back.
    for (float s : {1.f,3.1f}) for (int k=0;k<7;++k) {
        const float x=-1.5f-.62f*k;
        skin(g,k%2 ? Mat{0x20262b,.6f,.2f} : Mat{0x2c343a,.6f,.2f},2,1,[&](float u,float v){const float t=lerp(s,s+1.5f,u); return deck(t,chordAt(t,x-.5f*v))+Up*.016f;});
    }
    for (float s : {12.2f,15.3f,18.4f}) canoe(g,under,keelAt(-6.2f-.9f*(18.4f-s)*.36f,s)+V3{0,0,.02f},cloud(s,1,-1)+V3{.1f,0,-.12f},.14f,.26f,12,10,.45f);
    for (float s : {24.f,28.f,32.f}) canoe(g,under,keel(s,chordwise(.70f)),keel(s,.99f)-Up*.02f,.08f,.13f,10,10,.45f);
    for (float s : {11.6f,12.2f}) pane(g,deck,false,{s,.10f},{.22f,.30f},lit(0xfff6de,2.6f),12,.03f);
    for (float s : {6.f,7.f}) lengthwise(keel,true,s,9.62f,7.68f,.05f,Ink,.03f); // The crew's door.
    for (float x : {9.6f,7.7f}) across(keel,true,x,6.f,7.f,.05f,Ink,.03f);
    pane(g,keel,true,{6.5f,chordAt(6.5f,8.65f)},{.14f,.14f},glass(0x16232d,.4f),10,.03f);
}
} // namespace

void cumulus(Aircraft& plane,Mat,int livery,int detail) {
    const Colours& c=Coats[std::size_t(livery)];
    Mesh half;
    cloudBody(plane,{half},livery,detail);
    mirrorBody({plane.body},half);

    Geo g{plane.body};
    if (detail<2) {
        // Names across the back and under both wings. A face here spans both sides, so nothing reads backwards.
        const auto whole=[](float side) {
            return [side](float y,float v){V3 p=cloud(std::abs(y),v,side); if (y<0) p.y=-p.y; return p;};
        };
        const auto text=[&](float side,float y,float x,float height,std::string_view word,Mat m,int bands) {
            const float s=std::abs(y),chord=leadLine(s)-rearLine(s),share=(leadLine(s)-x)/chord;
            const float reach=chordwise(sat(share+.5f*height/chord))-chordwise(sat(share-.5f*height/chord));
            script(g,whole(side),side<0,{y,chordwise(share)},{side*.66f*height,0},{0,-reach},word,m,bands,.03f);
        };
        const Mat ink{c.letters,.35f,.05f},pale=enamel(livery==2 ? c.crown : livery==3 ? 0xf0f0ec : livery==1 ? c.accent : livery==4 ? c.crown : c.letters);
        text(1,0,11.2f,std::min(2.2f,15.f/c.name.size()),c.name,ink,6); // It fits between the stripes.
        text(-1,0,-11.6f,2.3f,"PORT SABLE",pale,6);
        text(-1,16.2f,-2.1f,3.f,c.number,pale,5); // Under the port wing as the ground sees it.
        text(-1,-16.2f,-2.1f,3.f,c.number,pale,5);
    }
    {
        const Mat mark=enamel(c.mark);
        for (float port : {-1.f,1.f}) for (float face : {-1.f,1.f}) { // Three rising bars on the fins.
            const auto skinned=[&](float t,float v){V3 p=finSkin(t,v,face); p.y*=port; return p;};
            for (int k=0;k<3;++k) overlay(g,mark,skinned,face*port<0,{9.f+1.05f*k,detail==2 ? .2f : .05f},{9.55f+1.05f*k,chordwise(.67f)},detail ? 1 : 2,detail==0 ? 12 : detail==1 ? 5 : 2,detail==0 ? .02f : detail==1 ? .04f : .10f);
        }
    }
    if (!detail) {
        for (float side : {-1.f,1.f}) {
            g.ellipsoid({-18.6f,side*38.02f,12.2f},{.34f,.08f,.12f},glass(side<0 ? 0xb72e24 : 0x218561,.35f),12,6);
            g.tube({21.6f,side*4.6f,4.6f},{22.5f,side*4.9f,4.6f},.03f,Alloy,6);
        }
        for (float x : {4.f,-1.f}) faired(g,{x,0,deck(0,chordAt(0,x)).z-.05f},{x-.3f,0,deck(0,chordAt(0,x)).z+.75f},.65f,.08f,enamel(c.crown));
        g.ellipsoid({7.5f,0,deck(0,chordAt(0,7.5f)).z+.04f},{.22f,.16f,.16f},glass(0xb23222,.3f),12,6);
        g.ellipsoid({-9.6f,0,keelAt(-9.6f,0).z-.03f},{.22f,.16f,.16f},glass(0xb23222,.3f),12,6);
    }

    // A wide pair in front that folds aft, and two bogies in line on each side that fold away from each other.
    constexpr float r=.65f;
    plane.legs={{{15.5f,0,2.95f},-1.5f,{}}};
    truck({plane.legs[0].mesh},{2.95f,r,.44f,1,0,.98f,.15f,0xf4f6ff},0,detail);
    for (float side : {-1.f,1.f}) for (float x : {1.75f,-1.75f}) {
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{{x,side*4.5f,4.3f},x>0 ? .5f*Pi : -.5f*Pi,{}});
        truck({leg.mesh},{4.3f,r,.46f,2,1.46f,1.08f,.18f},0,detail);
    }
}

constinit const Fittings CumulusFit{
    .lamp={15.7f,0,1.9f},.jets={{{-19.15f,4.5f,6.70f}}},.nozzle=.74f,
    .tip={-18.6f,38.02f,12.2f},.tail={-21.7f,0,5.f},
    .eye={22.9f,.0f,7.1f},.main={1.75f,4.5f,4.3f},.noseRadius=.65f,.mainRadius=.65f,.halfWidth=4.3f,
    .paint=0xd9dfe2,.burner=Glow,.draw=cumulus,.muzzle={-.22f,22.86f,7.17f},
    .nose={15.5f,0,2.95f},.coats={0x2b1d3a,0xe0932a,0xf0f0ec,0x1d5a58},.crew=false,
};

} // namespace night

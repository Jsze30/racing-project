#include "NSAircut.h"

// Stations taken from a plan and photographs. One surface blends the wing, the crew's hump and two buried pairs of engines.
namespace night {
namespace {
using namespace airwork;

constexpr float Mid=10.8f,Long=20.65f,Tip=26.2f; // Metres from the nose back to the main wheels, to the centre of the tail, and half the span.
constexpr Mat Hollow{0x07090b,.9f},Bay{0xbfc4bd,.6f,.1f},Chalk{0xc6cbc8,.5f,.12f},Chrome=steel(0xdde4e5,.14f),Scorched=steel(0x4b443f,.5f),Tape{0x5b6168,.6f,.1f};
struct Shape {int d; int operator()(int near,int middle,int far) const {return d==0 ? near : d==1 ? middle : far;}};

// ---- Plan. s is metres from the centre line, a metres back from the nose.
float leadAt(float s) {return .6935f*s;}
float trailAt(float s) { // Straight runs between sharp corners.
    constexpr std::array<V2,6> at{{{0,Long},{4.15f,17.8f},{7.15f,19.8f},{13.65f,15.f},{22.3f,21.03f},{Tip,18.25f}}};
    std::size_t i=1;
    while (i+1<at.size() && s>at[i].x) ++i;
    return lerp(at[i-1].y,at[i].y,(s-at[i-1].x)/(at[i].x-at[i-1].x));
}
float shareAt(float s,float a) {return (a-leadAt(s))/(trailAt(s)-leadAt(s));}

// ---- Heights over the paving.
float middle(float s,float c) {return 2.84f-.22f*c*(1-s/Tip)+.012f*s;}
float swell(float c) {return 2.88f*std::pow(sat(c),.6f)*(1-sat(c));}
float swellLow(float c) {return 2.28f*std::pow(sat(c),.45f)*(1-sat(c)*(.55f+.45f*sat(c)));}
float plainTop(float s,float c) {
    return middle(s,c)+swell(c)*section(s,{{0,.74f},{7.15f,.72f},{10.5f,.52f},{13.65f,.37f},{22.3f,.22f},{25.5f,.06f},{Tip,.004f}});
}
float crownAt(float a) {
    return section(a,{{0,2.84f},{.4f,2.98f},{.8f,3.12f},{1.5f,3.36f},{2.05f,3.62f},{2.55f,3.92f},{3.05f,4.17f},{3.7f,4.36f},{4.6f,4.47f},{6,4.52f},{7.5f,4.52f},
        {9.5f,4.47f},{10.8f,4.41f},{12.3f,4.21f},{13.7f,3.93f},{15.1f,3.60f},{16.6f,3.29f},{18,3.01f},{19.5f,2.78f},{Long,2.62f}});
}
float bellyAt(float a) {
    return section(a,{{0,2.84f},{.4f,2.55f},{.8f,2.33f},{1.5f,2.07f},{2.2f,1.90f},{2.9f,1.72f},{4.4f,1.52f},{6.5f,1.46f},{8,1.50f},{10.8f,1.60f},{13.7f,1.84f},
        {15.9f,2.08f},{17.3f,2.31f},{19.5f,2.50f},{Long,2.62f}});
}
float hump(float a,float s) {
    const float extra=std::max(0.f,crownAt(a)-plainTop(0,a/Long));
    const float w=section(a,{{0,.3f},{.8f,1.05f},{1.5f,1.62f},{2.2f,2.05f},{2.9f,2.4f},{4.4f,2.8f},{7,2.95f},{13,2.9f},{18,2.6f},{Long,2.f}});
    const float t=sat(std::abs(s)/w);
    return extra*std::pow(1-std::pow(t,2.2f),1.45f);
}
V3 shell(float s,float v,float side) {
    const float c=1-std::cos(.5f*Pi*sat(v)),y=std::abs(s),a=lerp(leadAt(y),trailAt(y),c);
    if (side>0) return {Mid-a,s,plainTop(y,c)+hump(a,y)};
    const float wide=.5f+.5f*std::cos(Pi*sat(y/10.2f));
    const float wing=middle(y,c)-swellLow(c)*section(y,{{0,.7f},{7.15f,.55f},{10.5f,.40f},{13.65f,.29f},{22.3f,.17f},{25.5f,.05f},{Tip,.004f}});
    return {Mid-a,s,lerp(wing,bellyAt(c*Long)+.012f*y,wide)};
}
V3 deck(float a,float s) {return shell(s,chordwise(sat(shareAt(s,a))),1);}
V3 belly(float a,float s) {return shell(s,chordwise(sat(shareAt(s,a))),-1);}

// ---- Engine housings over the wing. t runs from beside the hump outward.
constexpr float In=2.42f,Out=6.02f;
float zigzag(float t,float teeth) {t*=teeth; return 1-std::abs(2*(t-std::floor(t))-1);}
float lipAt(float t) {return 6.05f+.62f*zigzag(t,2);}
float rearAt(float t) {return 14.75f+.95f*std::abs(2*t-1);}
V3 housing(float a,float t) {
    const float s=lerp(In,Out,t),q=std::abs(2*t-1);
    const float h=section(a,{{6,.90f},{7.2f,.97f},{8.6f,.95f},{10.2f,.84f},{12.f,.60f},{13.5f,.40f},{14.75f,.27f},{15.7f,.21f}});
    return deck(a,s)+Up*(h*std::pow(std::max(0.f,1-std::pow(q,2.6f)),lerp(.62f,1.25f,smooth(7.6f,12.5f,a)))-.006f);
}

// ---- Hinges, straight across the kinks of the plan.
float hingeTail(float s) {return shareAt(s,18.35f);}
float hingeIn(float s) {return shareAt(s,17.55f-.731f*(s-5.7f));}
float hingeOut(float s) {return shareAt(s,12.35f+.655f*(s-12.95f));}

void wings(Aircraft& plane,Mesh& half,Mat paint,int detail) {
    const Shape n{detail};
    Mesh sheet;
    Geo w{sheet};
    const auto run=[&](float a,float b,const auto& hinge,int nu,int nv){panelled(w,shell,a,b,hinge,nu,nv,paint,paint,Mat{0x1a1d20,.8f});};
    if (detail==2) {
        for (auto [a,b,nu,nv] : {std::tuple{0.f,1.6f,1,11},{1.6f,4.15f,1,8},{4.15f,7.15f,1,5},{7.15f,13.65f,1,4},{13.65f,22.3f,1,3},{22.3f,Tip,1,2}}) run(a,b,1.f,nu,nv);
    } else {
        run(0.f,2.7f,hingeTail,n(14,5,0),n(74,20,0));
        run(2.7f,4.15f,1.f,n(6,2,0),n(74,14,0));
        run(4.15f,7.15f,1.f,n(8,2,0),n(48,12,0));
        run(7.15f,10.2f,hingeIn,n(6,1,0),n(28,7,0));
        run(10.2f,13.2f,hingeIn,n(6,1,0),n(28,7,0));
        run(13.2f,13.65f,1.f,1,n(26,7,0));
        run(13.65f,14.5f,1.f,n(2,1,0),n(26,7,0));
        run(14.5f,18.f,hingeOut,n(5,1,0),n(22,6,0));
        run(18.f,21.7f,hingeOut,n(5,1,0),n(22,6,0));
        run(21.7f,22.3f,1.f,1,n(22,6,0));
        run(22.3f,Tip-.02f,1.f,n(10,3,0),n(18,5,0));
        // Bays: the nose leg folds back, the bogies fold in under the engines.
        Geo g{half};
        const Mesh lid=carve(sheet,prism(2,{{Mid-4.15f,-.1f},{Mid-1.35f,-.1f},{Mid-1.35f,.46f},{Mid-4.15f,.46f}}),-Up);
        bay(g,lid,Up*.62f,Bay,Bay);
        leaf(bayDoor(plane,{Mid-2.7f,.46f,belly(2.7f,.46f).z},{1,0,0},1.5f),lid,.03f,Bay);
        mirrorPart(plane);
        const auto near=prism(2,{{-1.22f,3.9f},{1.22f,3.9f},{1.22f,5.12f},{-1.22f,5.12f}}),far=prism(2,{{-1.22f,5.12f},{1.22f,5.12f},{1.22f,6.5f},{-1.22f,6.5f}});
        const Mesh inner=carve(sheet,near,-Up),outer=carve(sheet,far,-Up);
        bay(g,inner,Up*1.12f,Bay,Bay,[&](V3 a,V3 b){return along(near)(a,b) && (a.y<5.119f || b.y<5.119f);});
        bay(g,outer,Up*1.12f,Bay,Bay,[&](V3 a,V3 b){return along(far)(a,b) && (a.y>5.121f || b.y>5.121f);});
        leaf(bayDoor(plane,{0,3.9f,belly(Mid,3.9f).z},{-1,0,0},1.45f),inner,.035f,Bay);
        mirrorPart(plane);
        leaf(bayDoor(plane,{0,6.5f,belly(Mid,6.5f).z},{1,0,0},1.52f),outer,.035f,Bay);
        mirrorPart(plane);
    }
    // The crew looks out over a wrap-around windscreen.
    Geo g{half};
    const auto window=[&](std::initializer_list<V2> corners) {
        Mesh piece=carve(sheet,prism(2,corners),Up,painted);
        if (!detail) eachRim(piece,[&](const Vertex& a,const Vertex& b) {
            const V3 in=unit(cross(a.n,b.p-a.p))*.035f;
            g.quad(a.p+a.n*.006f,b.p+b.n*.006f,b.p+in+b.n*.006f,a.p+in+a.n*.006f,Mat{0x24282b,.55f,.1f});
        });
        finish(piece,glass(0x10181c,.6f));
        half.append(piece);
    };
    window({{Mid-1.62f,.05f},{Mid-2.84f,.05f},{Mid-3.02f,.62f},{Mid-3.24f,.90f},{Mid-2.36f,1.26f},{Mid-1.86f,.82f}});
    window({{Mid-3.36f,.98f},{Mid-4.28f,1.24f},{Mid-4.22f,1.60f},{Mid-3.3f,1.62f},{Mid-2.5f,1.36f}});
    half.append(sheet);
}

void surfaces(Aircraft& plane,Mat paint,int detail) {
    const Shape n{detail};
    if (detail==2) return;
    const auto top=[](float s,float v){return shell(s,v,1);};
    const auto low=[](float s,float v){return shell(s,v,-1);};
    const auto lines=[&](Geo g,float a,float b,const auto& hinge,std::initializer_list<float> ribs) {
        if (detail) return;
        for (float s : ribs) {
            groove(g,top,false,{{s,chordwise(hinge(s)+.02f)},{s,.985f}},.03f);
            groove(g,low,true,{{s,chordwise(hinge(s)+.02f)},{s,.985f}},.03f);
        }
        const auto along=[&](float s){return chordwise(lerp(hinge(s),1.f,.55f));};
        groove(g,top,false,{{a+.04f,along(a)},{b-.04f,along(b)}},.03f,Tape);
    };
    lines(control(plane,shell,.02f,2.7f,hingeTail,{.elevator=.2f},n(6,2,1),n(6,2,1),paint,paint),.02f,2.7f,hingeTail,{});
    mirrorPart(plane);
    lines(control(plane,shell,7.15f,10.2f,hingeIn,{.elevator=.4f,.aileron=.16f,.flap=-.12f},n(5,2,1),n(6,2,1),paint,paint),7.15f,10.2f,hingeIn,{8.2f});
    mirrorPart(plane);
    lines(control(plane,shell,10.2f,13.2f,hingeIn,{.elevator=.4f,.aileron=.24f,.flap=-.12f},n(5,2,1),n(6,2,1),paint,paint),10.2f,13.2f,hingeIn,{11.7f});
    mirrorPart(plane);
    lines(control(plane,shell,14.5f,18.f,hingeOut,{.elevator=.3f,.aileron=.4f},n(5,2,1),n(6,2,1),paint,paint),14.5f,18.f,hingeOut,{16.2f});
    mirrorPart(plane);
    // The outer pair splits like a clam. It rests a little open and works against the wind on one side to turn her.
    const auto centre=[](float s,float v){return (shell(s,v,1)+shell(s,v,-1))*.5f;};
    const auto cut=[](float s){return chordwise(hingeOut(s)+.02f);};
    constexpr float from=18.03f,to=21.67f,rest=.07f;
    for (float side : {1.f,-1.f}) {
        const V3 p=centre(from,cut(from)),q=centre(to,cut(to)),axis=unit(q-p);
        const Geo part=movingPart(plane,p,axis,{.rudder=side*rest,.brake=side*.95f});
        const auto turned=[&](V3 v){const float r=side*rest; return v*std::cos(r)+cross(axis,v)*std::sin(r)+axis*(dot(axis,v)*(1-std::cos(r)));};
        Geo g=part.local(Frame{p,turned({1,0,0}),turned({0,1,0}),turned(Up)}).local(-p);
        const auto at=[&](float s,float v,float in){const float t=lerp(cut(s),1.f,v); return lerp(shell(s,t,side),centre(s,t),in);};
        skin(g,paint,n(5,2,1),n(5,2,1),[&](float u,float v){return at(lerp(from,to,u),v,0);},side<0);
        skin(g,Mat{0x9aa095,.6f,.1f},n(5,2,1),n(5,2,1),[&](float u,float v){return at(lerp(from,to,u),v,.96f);},side>0);
        skin(g,paint,n(5,2,1),1,[&](float u,float v){return at(lerp(from,to,u),0,v*.96f);},side>0);
        for (int end=0;end<2;++end) skin(g,paint,n(5,2,1),1,[&](float u,float v){return at(end ? to : from,u,v*.96f);},(end==1)==(side>0));
        if (!detail) {
            for (float s : {18.9f,19.8f,20.7f}) g.beam(at(s,.06f,.9f),at(s,.86f,.9f),.05f,.05f,Bay);
            for (float s : {19.2f,20.4f}) g.tube(at(s,.02f,1.f),at(s,.45f,.9f),.022f,Chrome,6);
            const auto face=[&](float s,float v){return at(s,v,0);};
            groove(g,face,side<0,{{19.85f,.05f},{19.85f,.97f}},.03f);
        }
        mirrorPart(plane);
    }
}

void engines(Aircraft& plane,Mesh& half,Mat paint,int detail) {
    const Shape n{detail};
    Geo g{half};
    const int across=n(28,10,4);
    const auto from=[](float u,float t){const float a=lipAt(t); return lerp(a,rearAt(t),u);};
    skin(g,paint,n(30,10,5),across,[&](float u,float v){return housing(from(u,v),v);},true);
    // Behind the sawtooth lip two ducts dive to the engines.
    const auto lining=[&](float a,float t){return housing(a,lerp(.012f,.988f,t))-Up*(.05f+.10f*smooth(6.6f,8.8f,a));};
    skin(g,Mat{0x23272b,.7f,.1f},n(6,2,1),across,[&](float u,float v){return lining(lerp(lipAt(v)+.004f,8.8f,u),v);});
    skin(g,tone(paint,.8f),1,across,[&](float u,float v){return lerp(housing(lipAt(v),v),lining(lipAt(v)+.004f,v),u);});
    skin(g,Hollow,1,across,[&](float u,float v){return lerp(deck(8.75f,lerp(In,Out,v)),lining(8.75f,v),u);},true);
    const auto floor=[](float a,float t){return deck(a,lerp(In,Out,t));};
    overlay(g,Mat{0x101316,.85f},floor,true,{6.75f,.03f},{8.75f,.97f},n(6,2,1),n(10,4,2),.02f);
    if (detail<2) {
        const float t=.5f;
        const V3 a=floor(6.55f,t),b=floor(8.75f,t),c=lining(8.75f,t),d=lining(6.55f,t);
        for (float s : {-1.f,1.f}) {
            const V3 o{0,s*.05f,0};
            const V3 fore{.16f,0,0};
            const auto wall=[&](V3 p,V3 q,V3 r,V3 z,Mat m){s>0 ? g.quad(p,q,r,z,m) : g.quad(z,r,q,p,m);};
            wall(a+o,b+o,c+o,d+o,Mat{0x2b3034,.6f});
            wall(a+fore,a+o,d+o,d+fore,paint);
        }
        // A second, lower lip swallows the slow air along the skin.
        const auto scoop=[&](float a,float t){return floor(a,t)+Up*(.13f*std::pow(std::max(0.f,1-std::pow(std::abs(2*t-1),8.f)),.5f));};
        const auto edge=[](float t){return 5.62f+.34f*zigzag(t,4);};
        const int fine=n(32,12,4);
        skin(g,paint,n(3,1,1),fine,[&](float u,float v){return scoop(lerp(edge(v),6.95f,u),v)+Up*(.02f*u);},true);
        skin(g,Hollow,1,fine,[&](float u,float v){const V3 p=scoop(edge(v),v); return lerp(p,V3{p.x-.02f,p.y,floor(edge(v)+.02f,v).z},u);});
    }
    // Flat exhausts end short of the wing, so that nothing hot shows from below.
    skin(g,Hollow,1,across,[&](float u,float v){const float a=rearAt(v); return lerp(housing(a,v),deck(a,lerp(In,Out,v))+Up*.004f,u);},true);
    if (detail<2) {
        const auto trough=[&](float u,float t){const float s=lerp(2.95f,5.5f,t),q=(s-In)/(Out-In); return deck(lerp(rearAt(q)+.02f,trailAt(s)-.45f,u),s);};
        for (auto [a,b,m] : {std::tuple{0.f,.4f,Scorched},{.4f,.72f,tone(Scorched,.8f)},{.72f,1.f,tone(paint,.72f)}})
            overlay(g,m,trough,true,{a,0},{b,1},2,n(14,6,1),.014f);
        for (float t : {0.f,1.f}) { // Low fences beside it.
            const auto wall=[&](float u,float v){return trough(u,t)+Up*(.15f*(1-u)*v);};
            for (bool back : {false,true}) skin(g,tone(paint,.8f),3,1,[&](float u,float v){return wall(u,v)+V3{0,back ? -.02f : .02f,0};},back);
        }
        if (!detail) for (float t : {.25f,.5f,.75f}) groove(g,trough,true,{{.02f,t},{.96f,t}},.03f,Ink,.024f);
    }
    // Doors on top that let the engines breathe on the ground.
    if (detail) return;
    for (float t : {.27f,.70f}) {
        const float a=7.45f;
        const auto roof=[&](float u,float v){return housing(lerp(a,a+.95f,u),lerp(t-.115f,t+.115f,v))+Up*.012f;};
        overlay(g,Hollow,roof,true,{0,0},{1,1},3,4,.004f);
        const V3 pivot=roof(0,.5f);
        Mesh lid;
        Geo l{lid};
        skin(l,paint,3,4,[&](float u,float v){return roof(u,v)+Up*.012f;},true);
        leaf(bayDoor(plane,pivot,{0,1,0},.85f),lid,.02f,Bay);
        mirrorPart(plane);
    }
}

void details(Mesh& half,Mat paint,int detail) {
    if (detail) return;
    Geo g{half};
    const auto top=[](float a,float s){return deck(a,s);};
    const auto low=[](float a,float s){return belly(a,s);};
    // The leading edge: a strip of absorber in lengths, and the tape along it.
    for (bool under : {false,true}) {
        const auto edge=[&](float s,float d){return shell(s,chordwise(sat(d/(trailAt(s)-leadAt(s)))),under ? -1.f : 1.f);};
        groove(g,edge,under,{{.75f,1.05f},{24.3f,1.05f}},.05f,Tape);
        groove(g,edge,under,{{1.1f,.78f},{24.6f,.78f}},.03f);
        for (float s : {2.2f,5.4f,8.6f,11.8f,15.f,18.2f,21.4f,24.6f}) groove(g,edge,under,{{s,.03f},{s-.55f,1.05f}},.05f);
    }
    const auto both=[&](std::initializer_list<V2> path,float width,Mat m) {
        groove(g,top,true,path,width,m);
    };
    // Tape over the joints of the big upper panels.
    both({{17.6f,5.75f},{15.6f,6.05f},{12.7f,7.7f},{9.3f,7.7f},{7.3f,8.4f}},.09f,Tape);
    both({{17.1f,6.2f},{13.f,11.9f}},.09f,Tape);
    both({{12.75f,7.9f},{11.6f,13.f}},.05f,Tape);
    both({{12.05f,13.2f},{17.3f,21.2f},{16.4f,22.2f}},.09f,Tape);
    both({{11.7f,13.f},{12.05f,13.2f}},.05f,Tape);
    both({{16.2f,3.f},{16.f,5.6f}},.02f,Ink);
    for (float a : {4.75f,7.f,9.4f,12.4f,15.2f}) both({{a,0},{a,2.2f}},.03f,Ink);
    both({{4.75f,.75f},{18.f,.75f}},.03f,Ink);
    both({{4.75f,2.2f},{12.4f,2.4f},{17.4f,1.7f}},.03f,Ink);
    for (float a : {8.2f,9.4f,10.4f,11.4f,12.9f,14.2f}) { // Diamond hatches along the back.
        groove(g,top,true,{{a-.24f,.02f},{a,.24f},{a+.24f,.02f}},.022f);
        if (a>12) groove(g,top,true,{{a-.2f,1.2f},{a,1.4f},{a+.2f,1.2f},{a,1.f},{a-.2f,1.2f}},.022f);
    }
    for (auto [s,c] : {std::pair{.33f,.55f},{1.f,.45f}}) outline(g,top,true,{4.85f,s-.5f*c+.05f},{5.65f,s+.5f*c},.02f); // Escape hatches.
    // The refuelling mouth and air data ports.
    outline(g,top,true,{8.75f,.02f},{9.2f,.3f},.02f,Tape);
    for (auto [a,s] : {std::pair{1.05f,.35f},{1.75f,1.55f},{2.05f,1.75f}}) pane(g,top,true,{a,s},{.06f,.06f},Mat{0x16181a,.5f},12,.008f);
    // Underneath: weapon bays with sawtooth ends, access panels and the bays of the crew.
    for (auto [a,b,s] : {std::tuple{6.2f,13.6f,.04f},{6.2f,13.6f,1.55f},{6.2f,13.6f,3.1f}}) groove(g,low,false,{{a,s},{b,s}},.04f);
    for (float a : {6.2f,13.6f}) for (int i=0;i<6;++i) {
        const float s=.04f+.51f*i;
        groove(g,low,false,{{a,s},{a+(a<10 ? -.3f : .3f),s+.255f},{a,s+.51f}},.035f);
    }
    for (float a : {4.7f,15.4f}) groove(g,low,false,{{a,0},{a,5.f}},.03f);
    groove(g,low,false,{{4.7f,5.f},{6.f,7.4f},{13.4f,7.4f},{15.4f,5.f}},.04f,Tape);
    groove(g,low,false,{{15.4f,5.f},{12.05f,13.2f},{17.3f,21.2f}},.05f,Tape);
    for (auto [a,s] : {std::pair{3.7f,1.7f},{7.4f,6.8f},{9.f,8.8f},{12.6f,8.f},{12.2f,11.f},{14.6f,3.f}}) {
        groove(g,low,false,{{a-.3f,s},{a,s+.3f},{a+.3f,s},{a,s-.3f},{a-.3f,s}},.022f);
    }
    for (float a : {4.8f,6.98f,9.38f}) rivets(g,top,true,{a+.09f,.1f},{a+.09f,2.1f},22,.012f,tone(paint,.8f));
    rivets(g,low,false,{6.4f,1.49f},{13.4f,1.49f},60,.012f,tone(paint,.8f));
    rivets(g,low,false,{6.4f,1.61f},{13.4f,1.61f},60,.012f,tone(paint,.8f));
}

void gear(Aircraft& plane,const Fittings& fit,int detail) {
    const Shape n{detail};
    const auto wheel=[&](Geo g,V3 at,float r,float w) {
        if (detail==2) return g.tube(at-V3{0,.5f*w,0},at+V3{0,.5f*w,0},r,rubber(),7);
        tire(g,at,r,w,detail);
    };
    {
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{fit.nose,-1.58f,{}});
        Geo g{leg.mesh};
        const float r=fit.noseRadius,hub=r-fit.nose.z;
        for (float s : {-1.f,1.f}) wheel(g,{0,s*.21f,hub},r,.24f);
        g.tube({0,-.25f,hub},{0,.25f,hub},.05f,Alloy,8);
        g.tube({0,0,hub},{0,0,.55f*hub},.065f,Chrome,n(14,6,4));
        g.tube({0,0,.62f*hub},{0,0,.12f},.10f,Chalk,n(16,7,4));
        if (detail<2) {
            g.tube({0,-.47f,.04f},{0,.47f,.04f},.07f,Chalk,10);
            g.tube({-1.25f,0,.12f},{-.05f,0,.45f*hub},.045f,Chalk,8);
            g.beam({.24f,0,.78f*hub},{.04f,0,.62f*hub},.11f,.035f,Chalk);
            g.beam({.24f,0,.78f*hub},{.04f,0,.95f*hub},.11f,.035f,Chalk);
            for (auto [y,z] : {std::pair{-.17f,.42f},{.17f,.42f},{0.f,.30f}}) {
                g.cone({.08f,y,z*hub},{.18f,y,z*hub},.055f,.095f,Dark,12);
                g.cone({.18f,y,z*hub},{.185f,y,z*hub},.085f,.085f,lit(0xfff6de,3),12);
            }
        }
    }
    for (float side : {-1.f,1.f}) {
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{{fit.main.x,side*fit.main.y,fit.main.z},1.70f,{},{side,0,0}});
        Geo g{leg.mesh};
        const float r=fit.mainRadius,hub=r-fit.main.z;
        for (float x : {-.58f,.58f}) {
            for (float s : {-1.f,1.f}) wheel(g,{x,s*.40f,hub},r,.36f);
            g.tube({x,-.42f,hub},{x,.42f,hub},.065f,Alloy,8);
        }
        g.beam({-.68f,0,hub},{.68f,0,hub},.2f,.22f,Chalk);
        g.tube({0,0,hub},{0,0,.5f*hub},.09f,Chrome,n(16,6,4));
        g.tube({0,0,.6f*hub},{0,0,.1f},.14f,Chalk,n(18,8,4));
        if (detail==2) continue;
        g.tube({-1.2f,0,.05f},{1.2f,0,.05f},.09f,Chalk,12);
        for (float x : {-.95f,.95f}) g.tube({x,0,.05f},{0,0,.45f*hub},.05f,Chalk,8);
        g.tube({0,-side*1.3f,.3f},{0,-side*.05f,.42f*hub},.05f,Chrome,8);
        g.beam({.3f,0,.75f*hub},{.05f,0,.6f*hub},.13f,.04f,Chalk);
        g.beam({.3f,0,.75f*hub},{.05f,0,.96f*hub},.13f,.04f,Chalk);
        if (!detail) for (float s : {-1.f,1.f}) g.tube({s*.13f,.06f,0},{s*.12f,.05f,.95f*hub},.014f,rubber(),5,false);
    }
}

// ---- Schemes. Each pattern is the distance inside it, in metres, on the plan.
float fold(float t) {t-=std::floor(t); return std::abs(t-.5f);} // From 0 in the middle of a repeat to a half at its ends.
void scheme(Aircraft& plane,int livery,int detail) {
    const float grain=detail==0 ? .6f : detail==1 ? 2.2f : 12.f;
    const auto lay=[&](Mat m,const auto& field){dye(plane,m,field,grain);};
    // How far a point lies behind the leading edge and ahead of the trailing one.
    const auto fromLead=[](V3 p){return Mid-p.x-leadAt(std::abs(p.y));};
    const auto fromTrail=[](V3 p){return trailAt(std::abs(p.y))-(Mid-p.x);};
    const auto rim=[=](float lead,float trail){return [=](V3 p,V3){return .8f*std::max(lead-fromLead(p),trail-fromTrail(p));};};
    if (livery==0) {
        lay(Mat{0x33383e,.5f,.18f,0,Surface::Paint},rim(1.02f,.95f));
    } else if (livery==1) { // Vesper: midnight with nested violet darts.
        const Mat violet=enamel(0x5b3a86),pale=enamel(0xb9a7d6);
        lay(violet,[=](V3 p,V3 n){return n.z>0 ? span(fromLead(p),2.2f,3.7f) : Nowhere;});
        if (detail<2) lay(pale,[=](V3 p,V3 n){return n.z>0 ? span(fromLead(p),4.05f,4.3f) : Nowhere;});
        lay(violet,[=](V3 p,V3 n){return n.z>0 ? span(fromLead(p),4.65f,5.1f) : Nowhere;});
        lay(enamel(0x15121c),rim(1.f,.5f));
    } else if (livery==2) { // Saltglass: sea green over white, split by a sawtooth.
        const Mat teal=enamel(0x14706c),foam=enamel(0x7fc4b8);
        const auto tooth=[=](V3 p,float at){return .7f*(fromLead(p)-at-2.2f*fold(std::abs(p.y)/4.4f));};
        lay(foam,[=](V3 p,V3 n){return n.z>0 ? tooth(p,4.f) : -1.f;});
        lay(teal,[=](V3 p,V3 n){return n.z>0 ? tooth(p,4.55f) : -1.f;});
        lay(enamel(0x2b3336),rim(1.02f,-1.f));
    } else if (livery==3) { // Kiln Freight: sand and rust in straight shards.
        const auto shard=[](V3 p,float size,float skew,float shift){return size*(.23f-fold((p.x*skew+std::abs(p.y)*.9f+shift)/size));};
        lay(enamel(0x8a5a3a),[=](V3 p,V3){return Both{shard(p,8.5f,.62f,2.f),shard(p,13.f,-.85f,1.f)+1.2f};});
        lay(enamel(0x4d4438),[=](V3 p,V3){return Both{shard(p,11.f,-.62f,5.f)-.3f,shard(p,17.f,.9f,4.f)+.7f};});
        lay(enamel(0x3a342d),rim(1.02f,.5f));
    } else { // Rimehook: arctic white with a black nose and signal tips.
        lay(enamel(0x9fb0ba),[](V3 p,V3){return 4.2f*(.22f-fold((p.x*.8f+std::abs(p.y)*.55f)/9.f))+1.1f*std::sin(p.x*.7f)*std::cos(p.y*.5f);});
        lay(enamel(0xe06a22),[](V3 p,V3){return std::abs(p.y)-21.9f;});
        lay(enamel(0x23282d),[](V3 p,V3){return std::max(std::abs(p.y)-24.9f,p.x-Mid+1.2f);});
    }
}

void markings(Aircraft& plane,int livery,int detail) {
    if (detail==2) return;
    constexpr std::array<std::string_view,LiveryCount> name{"82-1066","VS 220","SG 402","KF 58","RH 19"};
    Geo g{plane.body};
    const Mat ink=livery==0 ? Mat{0x6d747b,.6f} : livery==1 ? Mat{0xc9bcdf,.5f} : livery==3 ? Mat{0x2f2a25,.6f} : Mat{0x23282d,.55f};
    for (float side : {-1.f,1.f}) {
        const auto top=[&](float a,float s){V3 p=deck(a,s); p.y*=side; return p;};
        // Read from beside the nose, on the flank of the hump.
        script(g,top,side>0,{4.4f,2.05f},{-side*.17f,0},{0,-.26f},name[std::size_t(livery)],ink,2,.02f);
        if (!detail) script(g,top,side>0,{6.4f,8.2f},{-side*.13f,0},{0,-.16f},"NO STEP",ink,2,.02f);
    }
}

} // namespace

void b2(Aircraft& plane,Mat paint,int livery,int detail) {
    Mesh half;
    wings(plane,half,paint,detail);
    engines(plane,half,paint,detail);
    surfaces(plane,paint,detail);
    details(half,paint,detail);
    Geo g{plane.body};
    mirrorBody(g,half);
    scheme(plane,livery,detail);
    markings(plane,livery,detail);
    if (detail<2) for (float side : {-1.f,1.f}) {
        V3 p=shell(25.3f,.03f,1);
        p.y*=side;
        g.ellipsoid(p,{.12f,.12f,.05f},glass(side>0 ? 0x148367 : 0xb32c26,.36f),detail ? 6 : 14,detail ? 4 : 6);
    }
    gear(plane,B2Fit,detail);
}

constinit const Fittings B2Fit{
    .lamp={8.9f,0,1.55f},.jets={{{-4.5f,4.2f,3.3f}}},.nozzle=.45f,
    .tip={-7.4f,26.1f,3.13f},.tail={-9.8f,0,2.62f},
    .eye={7.5f,0,3.72f},.main={0,6.1f,2.1f},.noseRadius=.4f,.mainRadius=.5f,.halfWidth=.95f,
    .paint=0x3c4147,.burner=0,.draw=b2,.muzzle={3.85f,10.48f,2.97f},
    .nose={9.05f,0,2.3f},
    .coats={0x1d1926,0xe4e8e4,0xc2a27a,0xe8ecec},.crew=false,
};

} // namespace night

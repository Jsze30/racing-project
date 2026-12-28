#include "NSAircut.h"

// Stations taken from a three-view drawing. The engines sit in mid wing, the hull rides between two sharp chines.
namespace night {
namespace {
using namespace airwork;

constexpr float Nose=21.9f,Tail=-9.81f,Tip=8.47f;
constexpr Mat Hollow{0x07090b,.9f},Titanium=steel(0x8b8781,.42f),Burnt=steel(0x5d5049,.5f),Scorched=steel(0x3b3633,.56f);
constexpr Mat Bay{0xa9b0a4,.62f,.12f},Silver{0x8f9393,.55f,.45f,0,Surface::Rubber},Warning{0x9c2a22,.6f},Stencil{0xb9bdbd,.6f};

float plank(float x) {return 1.80f+.016f*(6.4f-x);} // Height of the wing's middle.

// ---- Wings, one inboard and one outboard of the engine. s is metres from the centre line.
float leadIn(float s) {return section(s,{{.6f,8.72f},{1.87f,6.4f},{3.2f,3.97f},{3.6f,3.24f}});}
float trailIn(float s) {return section(s,{{.6f,-8.56f},{2.73f,-8.f},{3.35f,-7.f},{3.6f,-6.9f}});}
float leadOut(float s) {
    return section(s,{{4.6f,4.3f},{5.01f,4.2f},{5.26f,3.69f},{5.6f,2.67f},{5.83f,1.64f},{5.98f,.62f},{6.07f,-.41f},{6.13f,-1.4f},
                      {6.41f,-1.94f},{6.96f,-2.96f},{7.52f,-3.99f},{8.06f,-5.01f},{8.24f,-5.42f},{8.4f,-5.78f},{8.47f,-6.1f}});
}
float trailOut(float s) {
    return section(s,{{4.6f,-6.4f},{5.1f,-6.62f},{5.57f,-7.36f},{7.68f,-6.89f},{8.17f,-6.56f},{8.38f,-6.32f},{8.47f,-6.13f}});
}
float bulge(float c) {return 4*c*(1-c);}
V3 blade(float s,float v,float side,float lead,float trail,float depth) {
    const float c=1-std::cos(.5f*Pi*sat(v)),x=lerp(lead,trail,c);
    return {x,s,plank(x)+side*(.5f*depth+.006f)*bulge(c)};
}
float rootDepth(float s) {return lerp(.46f,.36f,sat((s-.6f)/2.9f));}
V3 inner(float s,float v,float side) {return blade(s,v,side,leadIn(s),trailIn(s),rootDepth(s));}
V3 outer(float s,float v,float side) {
    V3 p=blade(s,v,side,leadOut(s),trailOut(s),section(s,{{4.6f,.42f},{5.2f,.30f},{6.1f,.20f},{8.2f,.075f},{8.47f,.02f}}));
    const float c=1-std::cos(.5f*Pi*sat(v));
    p.z-=.13f*smooth(6.2f,8.4f,s)*(1-c)*(1-c); // The leading edge droops towards the tip.
    return p;
}
float share(float x,float lead,float trail) {return (lead-x)/(lead-trail);}
float hingeIn(float s) {return share(lerp(-6.56f,-6.2f,(s-1.1f)/1.75f),leadIn(s),trailIn(s));}
float hingeOut(float s) {return share(lerp(-5.62f,-5.1f,(s-5.28f)/2.02f),leadOut(s),trailOut(s));}

// ---- Hull. v runs from the centre line to the chine.
float wide(float x) {
    return section(x,{{Tail,.02f},{-9.62f,.2f},{-9.1f,.37f},{-8.6f,.50f},{-8.08f,.62f},{-7.4f,.80f},{-6.4f,1.f},{-5,1.35f},{0,1.5f},{4,1.62f},
        {6.4f,1.87f},{12.6f,1.87f},{13.5f,1.86f},{14.35f,1.81f},{15.2f,1.75f},{16.06f,1.66f},{16.9f,1.55f},{17.76f,1.42f},{18.6f,1.25f},
        {19.47f,1.03f},{20.3f,.78f},{21.17f,.45f},{21.6f,.23f},{Nose,.015f}});
}
float spine(float x) {
    return section(x,{{Tail,2.42f},{-9.5f,2.53f},{-8.8f,2.65f},{-8,2.73f},{-6.5f,2.83f},{-4.5f,2.89f},{13,2.89f},{14.3f,2.85f},{15.5f,2.72f},
        {16.5f,2.58f},{17.4f,2.47f},{18.2f,2.40f},{19,2.30f},{19.77f,2.18f},{20.54f,2.03f},{21.31f,1.82f},{Nose,1.665f}});
}
float barrel(float x) {
    return section(x,{{Tail,.02f},{-9.62f,.2f},{-9.1f,.37f},{-8.6f,.50f},{-8,.62f},{-7,.78f},{-4,.85f},{14,.85f},{15.2f,.84f},{16,.81f},
        {16.9f,.76f},{17.8f,.68f},{18.6f,.60f},{19.5f,.48f},{20.3f,.34f},{21.17f,.17f},{Nose,.01f}});
}
float level(float x) {
    return section(x,{{Tail,2.40f},{-8.6f,2.30f},{-7,plank(-7)},{6.4f,1.80f},{15,1.77f},{17.5f,1.74f},{19,1.71f},{20.5f,1.685f},{Nose,1.65f}});
}
// Where the hull meets the wing it ends just under the wing's skin.
float seat(float x) {
    const float s=wide(x);
    return s<.6f ? 0 : std::max(0.f,.5f*rootDepth(s)*bulge(sat(share(x,leadIn(s),trailIn(s))))-.012f);
}
V3 crown(float x,float v) {
    const float R=barrel(x),top=spine(x),flat=smooth(-8.6f,-6.2f,x);
    constexpr float bend=1.012f,part=.42f;
    if (v<=part) {
        const float a=bend*v/part;
        return {x,v==0 ? 0.f : R*std::sin(a),top-R*(1-std::cos(a))};
    }
    const V2 p{R*std::sin(bend),top-R*(1-std::cos(bend))},q{wide(x),level(x)+seat(x)};
    const float t=(v-part)/(1-part),l=len(q-p);
    const V2 a=dir(-bend)*l,b=lerp(V2{0,-1},unit(V2{1,-.13f}),flat)*l;
    const float t2=t*t,t3=t2*t;
    const V2 r=p*(2*t3-3*t2+1)+a*(t3-2*t2+t)+q*(3*t2-2*t3)+b*(t3-t2);
    return {x,r.x,r.y};
}
V3 keel(float x,float v) {
    const float low=section(x,{{Tail,2.38f},{-9.57f,2.28f},{-8.8f,2.08f},{-8,1.86f},{-7.26f,1.66f},{-6.48f,1.46f},{-5,1.29f},{0,1.25f},{17,1.24f},
        {18.2f,1.25f},{19,1.27f},{19.77f,1.31f},{20.54f,1.40f},{21.31f,1.52f},{Nose,1.635f}});
    const float edge=level(x)-seat(x),flat=smooth(-8.6f,-6.2f,x),a=.5f*Pi*v;
    const V2 bowl{v,std::pow(std::abs(v),2.2f)},round{std::sin(a),1-std::cos(a)};
    const V2 q=lerp(round,bowl,flat);
    return {x,v==0 ? 0.f : wide(x)*q.x,lerp(low,edge,q.y)};
}

// ---- Engine case, round about an axis that toes in and droops towards the inlet. a is a turn from the top outward.
V3 around(float x,float r,float a) {
    const float y=section(x,{{-6.9f,4.20f},{0,4.23f},{4.3f,4.12f},{5.9f,4.05f}}),z=section(x,{{-6.9f,2.34f},{-4,2.28f},{0,2.14f},{4.3f,1.98f},{5.9f,1.87f}});
    const V2 d=dir(Tau*a);
    return {x+.12f*d.x*smooth(2.4f,4.3f,x)*(1-smooth(4.4f,5.2f,x)),y+r*d.y,z+r*d.x};
}
float girthAt(float x) {
    return section(x,{{-6.9f,.735f},{-5.76f,.865f},{-4.2f,.93f},{-2,.945f},{0,.925f},{2,.89f},{3.4f,.82f},{4.3f,.745f}});
}
V3 casing(float x,float a) {return around(x,girthAt(x),a);}

// ---- Canopies: one low fairing over both cockpits.
V3 hump(float x,float v) {
    const float w=section(x,{{13.3f,.05f},{13.8f,.28f},{14.6f,.42f},{15.5f,.5f},{16.5f,.51f},{17.1f,.47f},{17.6f,.34f},{18.05f,.03f}});
    const float h=section(x,{{13.3f,2.885f},{13.8f,2.915f},{14.4f,2.955f},{15.14f,3.f},{15.9f,3.02f},{16.7f,2.97f},{17.3f,2.86f},{17.7f,2.64f},{18.05f,2.41f}});
    const float R=barrel(x),foot=spine(x)-R+std::sqrt(std::max(0.f,R*R-w*w))-.025f,a=1.39f*v;
    return {x,v==0 ? 0.f : w*std::sin(a)/.9837f,lerp(foot,h,(std::cos(a)-.1798f)/.8202f)};
}

struct Shape {int d; int operator()(int near,int middle,int far) const {return d==0 ? near : d==1 ? middle : far;}};

// Teeth of radar-absorbing wedges along an edge, drawn in the plane of the skin.
template<class P>
void teeth(Geo g,const P& p,bool flip,V2 a,V2 b,V2 rise,int count,Mat m) {
    groove(g,p,flip,{a+rise,b+rise},.028f,m);
    for (int i=0;i<count;++i) {
        const V2 q=lerp(a,b,float(i)/count),r=lerp(a,b,(i+.5f)/count),s=lerp(a,b,(i+1.f)/count);
        groove(g,p,flip,{q,r+rise,s},.02f,m,.014f);
    }
}

void hull(Aircraft& plane,Mesh& half,Mat paint,int detail) {
    const Shape n{detail};
    Geo g{half};
    for (auto [a,b,steps] : {std::tuple{Tail,-5.f,n(18,6,3)},{-5.f,6.4f,n(12,4,2)},{6.4f,13.f,n(8,2,1)},{13.f,Nose,n(40,10,4)}}) {
        skin(g,paint,steps,n(22,8,4),[&](float u,float v){return crown(lerp(a,b,u),v);});
        skin(g,paint,steps,n(9,4,1),[&](float u,float v){return keel(lerp(a,b,u),v);},true);
    }
    if (detail<2) {
        // Nose gear, then the wheel wells under the engines' inner wing.
        const Mesh lid=carve(half,prism(2,{{12.05f,-.1f},{14.1f,-.1f},{14.1f,.3f},{12.05f,.3f}}),-Up);
        bay(g,lid,Up*.78f,Bay,Bay);
        leaf(bayDoor(plane,{13,.3f,keel(13,.16f).z},{1,0,0},1.52f),lid,.025f,Bay);
        mirrorPart(plane);
        const Mesh well=carve(half,prism(2,{{-.6f,.42f},{.6f,.42f},{.6f,1.3f},{-.6f,1.3f}}),-Up);
        carve(half,prism(2,{{-.24f,1.3f},{.24f,1.3f},{.24f,1.6f},{-.24f,1.6f}}),-Up);
        bay(g,well,Up*.46f,Bay,Bay,[](V3 a,V3 b){return a.y<1.299f || b.y<1.299f;});
        for (float x : {-.6f,.24f}) { // The leg passes between these two.
            const auto sill=[](float at){return keel(at,1.3f/wide(at));};
            const V3 a=sill(x),b=sill(x+.36f);
            g.quad(a,b,b+Up*.46f,a+Up*.46f,Bay);
        }
        leaf(bayDoor(plane,{0,.42f,keel(0,.28f).z},{-1,0,0},1.6f),well,.03f,Bay);
        mirrorPart(plane);
    }
    if (detail==0) {
        for (auto [a,b] : {std::pair{15.05f,15.92f},{16.2f,17.62f}}) {
            const Mesh deck=carve(half,prism(2,{{a,-.1f},{b,-.1f},{b,.37f},{a,.37f}}),Up);
            bay(g,deck,Up*-.8f,Mat{0x23292c,.7f},Mat{0x14181b,.8f});
        }
    }
    // Canopy fairing with its panes cut out of it.
    Mesh top;
    skin({top},paint,n(56,16,5),n(14,5,2),[&](float u,float v){return hump(lerp(13.3f,18.05f,u),v);});
    const Mat pane_=detail ? glass(0x0c1216,.6f) : clear(92);
    const auto window=[&](const std::vector<Side>& hole) {
        Mesh piece=carve(top,hole,{},painted);
        if (detail==0) eachRim(piece,[&](const Vertex& a,const Vertex& b) { // The seal around the glass has some depth.
            const V3 in=a.n*-.022f,wide_=unit(cross(a.n,b.p-a.p))*.02f;
            g.quad(a.p+a.n*.004f,b.p+b.n*.004f,b.p+wide_+b.n*.004f,a.p+wide_+a.n*.004f,Mat{0x2a2724,.5f,.2f});
            g.quad(a.p,b.p,b.p+in,a.p+in,Ink);
        });
        finish(piece,pane_);
        half.append(piece);
    };
    if (detail<2) window(prism(2,{{17.88f,.03f},{17.36f,.03f},{17.36f,.41f},{17.6f,.30f}}));
    if (detail<2) window(prism(1,{{17.28f,2.52f},{17.16f,2.79f},{16.66f,2.86f},{16.56f,2.56f}}));
    if (detail<2) window(prism(2,{{15.86f,.13f},{15.48f,.13f},{15.46f,.36f},{15.8f,.38f}}));
    half.append(top);
    if (detail==2) return;
    if (!detail) { // Lining, seen through the panes.
        finish(top,Mat{0x22272a,.85f});
        for (auto& v : top.vertices) {v.p-=v.n*.02f; v.n=-v.n;}
        for (std::size_t i=0;i<top.indices.size();i+=3) std::swap(top.indices[i+1],top.indices[i+2]);
        half.append(top);
    }
    const Mat line=detail ? Mat{0x0b0c0e,.7f} : Ink;
    for (float x : {15.f,16.02f,16.3f}) groove(g,hump,false,{{x,0},{x,.93f}},.018f,line,.006f);
    groove(g,hump,false,{{17.4f,.93f},{15.f,.93f}},.018f,line,.006f);
    if (detail) return;
    // Frames, chine joints and hatches.
    const Mat faint=tone(paint,1.6f,.04f);
    for (float x : {19.9f,18.55f,18.25f,14.6f,12.7f,10.6f,8.7f,6.4f}) {
        groove(g,crown,false,{{x,x>18 ? 0.f : .45f},{x,1}},.02f);
        groove(g,keel,true,{{x,0},{x,.98f}},.02f);
    }
    for (float x : {3.6f,.8f,-2.f,-4.6f}) groove(g,crown,false,{{x,0},{x,.72f}},.02f);
    for (float x : {4.f,2.f,-1.6f,-4.f}) groove(g,keel,true,{{x,0},{x,.86f}},.02f);
    for (float x : {-6.f,-7.4f,-8.6f}) {
        groove(g,crown,false,{{x,0},{x,.95f}},.02f);
        groove(g,keel,true,{{x,0},{x,.95f}},.02f);
    }
    groove(g,crown,false,{{18.2f,.45f},{6.4f,.45f},{-5.5f,.45f}},.018f);
    groove(g,crown,false,{{18.4f,.93f},{6.5f,.93f}},.018f,faint);
    groove(g,keel,true,{{18.4f,.5f},{14.2f,.5f},{6.4f,.5f},{1,.42f}},.018f);
    for (float x=17.8f;x>6.6f;x-=.62f) groove(g,crown,false,{{x,.935f},{x-.31f,.985f},{x-.62f,.935f}},.014f,faint);
    outline(g,crown,false,{12.f,0},{10.9f,.13f},.02f);
    groove(g,crown,false,{{11.45f,0},{11.45f,.13f}},.016f);
    outline(g,crown,false,{-1.7f,0},{-2.75f,.17f},.022f);
    groove(g,crown,false,{{-1.7f,0},{-1.52f,.09f},{-1.7f,.17f}},.022f);
    pane(g,crown,false,{13.05f,0},{.17f,.17f},glass(0x101a20,.5f),18,.008f); // Star tracker.
    for (auto [x,v] : {std::pair{10.2f,.16f},{9.4f,.16f},{16.4f,.2f}}) {
        overlay(g,glass(0x0f171b,.5f),keel,true,{x-.26f,v-.08f},{x+.26f,v+.08f},2,2,.008f);
        outline(g,keel,true,{x-.29f,v-.10f},{x+.29f,v+.10f},.03f,Titanium,.012f);
    }
    for (float x : {17.2f,12.7f,9.f,3.6f}) rivets(g,crown,false,{x+.05f,.02f},{x+.05f,.44f},16,.009f,faint);
    for (float v : {.2f,.43f}) rivets(g,crown,false,{12.4f,v},{6.6f,v},46,.009f,faint);
}

void wings(Aircraft& plane,Mesh& half,Mat paint,int detail) {
    const Shape n{detail};
    Geo g{half};
    const int chord=n(18,8,2);
    const Mat under=paint,cove=Scorched;
    // Inboard, with the elevon between the hull and the engine.
    Mesh sheet;
    Geo w{sheet};
    if (detail==2) panelled(w,inner,.6f,3.55f,1.f,3,3,paint,under);
    else {
        panelled(w,inner,.6f,1.1f,1.f,1,chord,paint,under);
        panelled(w,inner,1.1f,2.85f,hingeIn,n(8,3,1),chord,paint,under,cove);
        panelled(w,inner,2.85f,3.55f,1.f,n(4,2,1),chord,paint,under);
        carve(sheet,prism(2,{{-.6f,.42f},{.6f,.42f},{.6f,1.3f},{-.6f,1.3f}}),-Up);
        const Mesh slot=carve(sheet,prism(2,{{-.24f,1.3f},{.24f,1.3f},{.24f,2.74f},{-.24f,2.74f}}),-Up);
        bay(g,slot,Up*.19f,Bay,Bay,[](V3 a,V3 b){return a.y>1.301f || b.y>1.301f;});
        leaf(bayDoor(plane,{0,2.74f,inner(2.74f,.5f,-1).z},{1,0,0},1.38f),slot,.02f,Bay);
        mirrorPart(plane);
    }
    half.append(sheet);
    if (detail==2) {
        panelled(g,outer,4.6f,6.13f,1.f,3,2,paint,under);
        panelled(g,outer,6.13f,Tip,1.f,4,2,paint,under);
        return;
    }
    panelled(g,outer,4.6f,5.28f,1.f,n(4,2,1),chord,paint,under);
    panelled(g,outer,5.28f,6.13f,hingeOut,n(12,4,1),chord,paint,under,cove);
    panelled(g,outer,6.13f,7.3f,hingeOut,n(4,2,1),chord,paint,under,cove);
    panelled(g,outer,7.3f,Tip,1.f,n(12,5,1),chord,paint,under);
    wingtip(g,outer,Tip,{0,.02f,0},n(12,3,1),paint);
    const auto inTop=[](float s,float v){return inner(s,v,1);};
    const auto inLow=[](float s,float v){return inner(s,v,-1);};
    const auto outTop=[](float s,float v){return outer(s,v,1);};
    const auto outLow=[](float s,float v){return outer(s,v,-1);};
    {
        Geo e=control(plane,inner,1.1f,2.85f,hingeIn,{.elevator=.36f,.aileron=.26f},n(6,2,1),n(6,3,1),paint,under);
        if (!detail) for (float s : {1.6f,2.25f}) groove(e,inTop,false,{{s,chordwise(hingeIn(s)+.02f)},{s,.99f}},.016f);
        if (!detail) teeth(e,inTop,false,{1.16f,.995f},{2.7f,.995f},{0,-.035f},8,tone(paint,1.7f));
        mirrorPart(plane);
    }
    {
        Geo e=control(plane,outer,5.28f,7.3f,hingeOut,{.elevator=.36f,.aileron=.30f},n(8,3,1),n(6,3,1),paint,under);
        if (!detail) for (float s : {5.95f,6.6f}) groove(e,outTop,false,{{s,chordwise(hingeOut(s)+.03f)},{s,.99f}},.016f);
        mirrorPart(plane);
    }
    if (detail) return;
    // The middle of the wing is corrugated along the wind, so that it can grow with the heat.
    const auto ribs=[&](const auto& p,bool flip,float a,float b,auto from,auto to) {
        const int waves=int(std::round((b-a)/.105f));
        skin(g,paint,waves*4,5,[&](float u,float v) {
            const float s=lerp(a,b,u),t=lerp(from(s),to(s),v);
            return p(s,t)+Up*((flip ? -1.f : 1.f)*(.010f-.0075f*std::cos(Tau*waves*u)));
        },flip);
    };
    const auto at=[](float x,float lead,float trail){return chordwise(share(x,lead,trail));};
    const auto fore=[&](float s){return at(leadIn(s)-1.25f,leadIn(s),trailIn(s));};
    const auto aft=[&](float s){return chordwise(hingeIn(s)-.018f);};
    ribs(inTop,false,1.95f,3.2f,fore,aft);
    ribs(inLow,true,2.80f,3.2f,fore,aft);
    const auto foreOut=[&](float s){return at(leadOut(s)-.62f,leadOut(s),trailOut(s));};
    const auto aftOut=[&](float s){return chordwise(hingeOut(s)-.03f);};
    ribs(outTop,false,6.2f,7.2f,foreOut,aftOut);
    ribs(outLow,true,6.2f,7.2f,foreOut,aftOut);
    const Mat faint=tone(paint,1.7f,.04f);
    for (bool low : {false,true}) {
        const auto in=[&](float s,float v){return inner(s,v,low ? -1.f : 1.f);};
        const auto out=[&](float s,float v){return outer(s,v,low ? -1.f : 1.f);};
        // Wedges set into the leading edges, given as station and metres aft of the edge.
        const auto near=[&](float s,float d){return in(s,at(leadIn(s)-d,leadIn(s),trailIn(s)));};
        const auto far=[&](float s,float d){return out(s,at(leadOut(s)-d,leadOut(s),trailOut(s)));};
        teeth(g,near,low,{1.95f,.05f},{3.25f,.05f},{0,1.0f},5,faint);
        teeth(g,far,low,{6.2f,.04f},{8.05f,.04f},{0,.46f},10,faint);
        groove(g,far,low,{{5.3f,1.5f},{5.72f,1.5f},{6.0f,1.1f}},.018f);
        for (float x : {1.2f,.4f}) groove(g,out,low,{{5.16f,at(x,leadOut(5.16f),trailOut(5.16f))},{5.8f,at(x,leadOut(5.8f),trailOut(5.8f))}},.02f);
        groove(g,out,low,{{5.2f,at(-1.45f,leadOut(5.2f),trailOut(5.2f))},{6.1f,at(-1.45f,leadOut(6.1f),trailOut(6.1f))}},.02f);
    }
}

void engine(Mesh& half,Mat paint,int detail) {
    const Shape n{detail};
    Geo g{half};
    const int sides=n(44,14,6);
    const auto shell=[&](float a,float b,int steps,Mat m) {
        skin(g,m,steps,sides,[&](float u,float v){return casing(lerp(a,b,u),v);});
    };
    shell(-4.3f,4.3f,n(26,7,3),paint);
    if (detail) for (auto [a,b,m] : {std::tuple{-4.84f,-4.3f,Scorched},{-5.76f,-4.84f,tone(Titanium,.6f)}}) shell(a,b,1,m);
    else {
        // Suck-in doors: hinged at the front, open while the engine breathes slowly.
        constexpr int doors=14;
        for (int i=0;i<doors;++i) {
            const float a=float(i)/doors,b=a+.72f/doors,c=float(i+1)/doors;
            const auto at=[&](float u,float t,float sink){const float x=lerp(-4.84f,-4.3f,u); return around(x,girthAt(x)-sink,t);};
            skin(g,paint,1,1,[&](float u,float v){return at(u,lerp(b,c,v),0);});
            skin(g,Scorched,2,2,[&](float u,float v){return at(u,lerp(a,b,v),.14f*(1-u));});
            skin(g,Hollow,2,1,[&](float u,float v){return at(u,a,.14f*(1-u)*v);},false);
            skin(g,Hollow,2,1,[&](float u,float v){return at(u,b,.14f*(1-u)*v);},true);
            skin(g,Hollow,1,2,[&](float u,float v){return at(0,lerp(a,b,v),.14f*u);});
        }
        shell(-5.05f,-4.84f,1,paint);
        shell(-5.40f,-5.05f,1,tone(Titanium,.62f));
        shell(-5.76f,-5.40f,1,tone(Titanium,.5f));
    }
    // Rolled lip and the duct behind it.
    const auto lip=[&](float u,float v) {
        const float a=Pi*u,x=4.3f+.035f*std::sin(a);
        return around(x,.7275f+.0175f*std::cos(a),v);
    };
    if (detail<2) skin(g,Titanium,n(6,2,1),sides,[&](float u,float v){return lip(1-u,v);},true);
    skin(g,Mat{0x15181a,.7f},n(6,2,1),sides,[&](float u,float v) {
        const float x=lerp(2.2f,4.3f,u);
        return around(x,section(x,{{2.2f,.655f},{2.9f,.66f},{3.5f,.695f},{4.3f,detail==2 ? .745f : .71f}}),v);
    },true);
    skin(g,Hollow,1,sides,[&](float u,float v){return around(2.2f,.66f*u,v);},true);
    // The spike moves in flight. Its bleed slots drink the slow air off the cone.
    const auto spike=[](float x,float a) {
        return around(x,section(5.9f-x,{{0,.004f},{1.6f,.43f},{2.35f,.56f},{2.85f,.585f},{3.7f,.50f}}),a);
    };
    for (auto [a,b,m] : {std::tuple{2.2f,3.3f,tone(Titanium,.4f)},{3.3f,3.62f,detail ? Scorched : tone(Titanium,.55f)},{3.62f,5.62f,paint},{5.62f,5.9f,Titanium}})
        skin(g,m,n(b-a>1 ? 9 : 3,b-a>1 ? 2 : 1,1),n(30,10,5),[&](float u,float v){return spike(lerp(a,b,u),v);});
    // Nozzle: loose flaps that the flow sets, over a shroud and the afterburner's own petals.
    constexpr int flaps=12;
    for (int i=0;i<(detail==2 ? 1 : flaps);++i) {
        const float a=detail==2 ? 0.f : (i+.035f)/flaps,b=detail==2 ? 1.f : (i+.965f)/flaps;
        const int k=detail==2 ? sides : n(4,1,1);
        for (auto [x0,x1,m] : {std::tuple{-6.2f,-5.76f,Scorched},{-6.62f,-6.2f,Burnt},{-6.9f,-6.62f,tone(Titanium,.8f)}})
            skin(g,m,1,k,[&](float u,float v){return casing(lerp(x0,x1,u),lerp(a,b,v));});
        const auto inside=[&](float x,float v){return around(x,girthAt(x)-.035f,lerp(a,b,v));};
        skin(g,Scorched,2,k,[&](float u,float v){return inside(lerp(-6.9f,-5.7f,u),v);},true);
        skin(g,Burnt,1,k,[&](float u,float v){return lerp(inside(-6.9f,v),casing(-6.9f,lerp(a,b,v)),u);});
        if (detail==0) for (float s : {a,b}) skin(g,Scorched,1,1,[&](float u,float v) {
            const float x=lerp(-6.9f,-5.76f,u);
            return around(x,girthAt(x)-.035f*v,s);
        },s==a);
    }
    if (detail<2) for (bool in : {false,true}) // A dark sleeve keeps daylight out of the slits between them.
        skin(g,Hollow,1,sides,[&](float u,float v){const float x=lerp(-6.8f,-5.72f,u); return around(x,girthAt(x)-(in ? .019f : .016f),v);},in);
    const auto inward=[&](float a,float ra,float b,float rb,Mat m,int steps) {
        skin(g,m,steps,sides,[&](float u,float v){return around(lerp(a,b,u),lerp(ra,rb,u),v);},true);
    };
    inward(-5.7f,.83f,-5.f,.66f,Scorched,1);
    skin(g,Hollow,1,sides,[&](float u,float v){return around(-5.f,.66f*(1-u),v);},true);
    if (detail==2) return;
    skin(g,tone(Burnt,.8f),2,n(28,12,1),[&](float u,float v){return around(lerp(-5.62f,-4.9f,u),lerp(.50f,.60f,u),v);});
    skin(g,Hollow,2,n(28,12,1),[&](float u,float v){return around(lerp(-5.62f,-4.95f,u),lerp(.47f,.56f,u),v);},true);
    skin(g,Mat{0x0b0c0e,.9f},1,n(28,12,1),[&](float u,float v){return around(-4.95f,lerp(.565f,0.f,u),v);},true);
    skin(g,Titanium,1,n(28,12,1),[&](float u,float v){return around(-5.62f,lerp(.47f,.50f,u),v);});
    if (detail) return;
    for (float r : {.18f,.32f,.46f}) for (float s : {0.f,.03f}) // Flame holders.
        skin(g,Burnt,1,28,[&](float u,float v){return around(-4.98f-s,r+.03f*u,v);});
    for (int i=0;i<8;++i) {
        const V3 a=around(-4.99f,.05f,i/8.f),b=around(-4.99f,.54f,i/8.f);
        g.beam(a,b,.025f,.03f,Burnt);
    }
    // Joints, bypass louvres and the rings that hold the case together.
    for (float x : {3.75f,3.1f,-.1f,-3.7f,-4.27f,-4.87f}) groove(g,casing,false,{{x,0},{x,.5f},{x,1}},.022f);
    for (float a : {.03f,.47f}) groove(g,casing,false,{{3.1f,a},{-3.7f,a}},.02f);
    for (float a : {-.10f,-.035f,.035f,.10f,.38f,.62f}) {
        overlay(g,Scorched,casing,false,{2.12f,a-.024f},{2.45f,a+.024f},1,3,.006f);
        for (int i=0;i<4;++i) groove(g,casing,false,{{2.17f+.077f*i,a-.022f},{2.17f+.077f*i,a+.022f}},.026f,Titanium,.02f);
    }
    for (float a : {-.085f,0.f,.085f}) {
        overlay(g,Hollow,casing,false,{.95f,a-.028f},{1.75f,a+.028f},1,3,.006f);
        for (int i=0;i<9;++i) groove(g,casing,false,{{1.f+.0875f*i,a-.026f},{1.f+.0875f*i,a+.026f}},.03f,tone(paint,1.25f),.02f);
    }
    const Mat faint=tone(paint,1.6f,.04f);
    for (float x : {3.7f,-.16f,-3.64f}) rivets(g,casing,false,{x,0},{x,1},44,.009f,faint);
    outline(g,casing,false,{-.6f,.52f},{-2.9f,.60f},.018f);
    outline(g,casing,false,{-.6f,.40f},{-2.9f,.48f},.018f);
    for (int i=0;i<12;++i) { // Bleed slots of the spike.
        const float a=(i+.2f)/12,b=(i+.8f)/12;
        groove(g,spike,false,{{3.4f,a},{3.4f,b}},.03f,Hollow,.006f);
        groove(g,spike,false,{{3.52f,a},{3.52f,b}},.03f,Hollow,.006f);
    }
}

// The fins lean inward and turn as a whole on a fixed stub.
constexpr float Break=3.5f,FinTop=5.64f;
constexpr float finY(float z) {return 4.22f-.268f*(z-3.25f);}
const Fin Paddle{{-3.17f,finY(Break),Break},{-5.01f,finY(FinTop),FinTop},4.78f,2.46f,.17f,.06f};
void fins(Aircraft& plane,Mesh& half,Mat paint,int detail) {
    const Shape n{detail};
    Geo g{half};
    const Fin stub{{-2.7f,finY(2.95f),2.95f},{-3.15f,finY(Break-.02f),Break-.02f},4.2f,4.76f,.2f,.172f};
    wing(g,stub,n(3,1,1),n(16,7,2),paint,paint);
    const auto lid=[&](Geo to,const Fin& f,float u,bool up) {
        skin(to,paint,n(16,7,2),1,[&](float c,float t){return lerp(f(u,c,1),f(u,c,-1),t);},up);
    };
    lid(g,stub,1,true);
    const V3 foot{-6.f,finY(Break),Break};
    Geo f=movingPart(plane,foot,{0,.2588f,-.9659f},{.rudder=.35f});
    fin(f,Paddle,detail,paint,paint,n(4,2,1));
    if (detail==2) return mirrorPart(plane);
    lid(f,Paddle,0,false);
    f.tube(foot-V3{0,-.01f,.12f},foot+V3{0,-.02f,.1f},.055f,Titanium,8);
    if (!detail) {
        const Mat faint=tone(paint,1.7f,.04f);
        for (float side : {-1.f,1.f}) {
            const auto face=[&](float u,float v){return Paddle(u,v,side);};
            groove(f,face,side<0,{{.02f,.30f},{.97f,.33f}},.018f);
            groove(f,face,side<0,{{.03f,.80f},{.97f,.78f}},.018f);
            for (float u : {.28f,.62f}) groove(f,face,side<0,{{u,.30f},{u,.80f}},.018f);
            for (int i=0;i<9;++i) groove(f,face,side<0,{{lerp(.04f,.95f,i/9.f),.80f},{lerp(.04f,.95f,(i+.5f)/9),.985f},{lerp(.04f,.95f,(i+1)/9.f),.80f}},.014f,faint);
            rivets(f,face,side<0,{.05f,.55f},{.95f,.55f},26,.008f,faint);
        }
    }
    mirrorPart(plane);
}

void gear(Aircraft& plane,const Fittings& fit,int detail) {
    const Mat white{0xc4cac8,.45f,.12f},chrome=steel(0xdde4e5,.14f);
    const auto wheel=[&](Geo g,V3 at,float r,float w) {
        if (detail) return g.tube(at-V3{0,.5f*w,0},at+V3{0,.5f*w,0},r,Silver,detail==1 ? 11 : 7);
        Mesh m;
        tire({m},at,r,w,detail);
        for (auto& v : m.vertices) if (v.mat.surface==Surface::Rubber) v.mat=Silver; // Aluminium in the rubber against the heat.
        g.mesh.append(m,g.frame);
    };
    {
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{fit.nose,1.55f,{}});
        Geo g{leg.mesh};
        const float r=fit.noseRadius,hub=r-fit.nose.z;
        if (detail==2) wheel(g,{0,0,hub},r,.47f);
        else for (float s : {-1.f,1.f}) wheel(g,{0,s*.15f,hub},r,.17f);
        g.tube({0,-.2f,hub},{0,.2f,hub},.045f,Alloy,8);
        g.tube({0,0,hub},{0,0,.55f*hub},.05f,chrome,Shape{detail}(12,6,4));
        g.tube({0,0,.62f*hub},{0,0,.1f},.085f,white,Shape{detail}(14,6,4));
        if (detail<2) {
            g.tube({0,-.31f,.05f},{0,.31f,.05f},.05f,white,8);
            g.tube({.75f,0,.05f},{.05f,0,.45f*hub},.04f,white,8);
            g.beam({-.2f,0,.78f*hub},{-.03f,0,.6f*hub},.09f,.03f,white);
            g.beam({-.2f,0,.78f*hub},{-.03f,0,.95f*hub},.09f,.03f,white);
            for (float s : {-1.f,1.f}) {
                g.cone({.08f,s*.13f,.42f*hub},{.17f,s*.13f,.42f*hub},.05f,.085f,Dark,12);
                g.cone({.17f,s*.13f,.42f*hub},{.175f,s*.13f,.42f*hub},.075f,.075f,lit(0xfff6de,3),12);
            }
        }
    }
    for (float side : {-1.f,1.f}) {
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{{fit.main.x,side*fit.main.y,fit.main.z},1.68f,{},{side,0,0}});
        Geo g{leg.mesh};
        const float r=fit.mainRadius,hub=r-fit.main.z;
        if (detail==2) wheel(g,{0,0,hub},r,.69f);
        else for (float s : {-1.f,0.f,1.f}) wheel(g,{0,s*.245f,hub},r,.2f);
        g.tube({0,-.36f,hub},{0,.36f,hub},.055f,Alloy,8);
        g.tube({0,-side*.122f,hub},{0,0,.5f*hub},.065f,chrome,Shape{detail}(12,6,4));
        g.tube({0,-side*.06f,.68f*hub},{0,0,.04f},.095f,white,Shape{detail}(16,6,4));
        if (detail==2) continue;
        g.tube({-.3f,0,.02f},{.3f,0,.02f},.075f,white,10);
        g.tube({.2f,0,-.04f},{.03f,-side*.02f,.5f*hub},.035f,white,8);
        g.tube({-.2f,0,-.04f},{-.03f,-side*.02f,.5f*hub},.035f,white,8);
        g.tube({0,-side*.5f,-.04f},{0,-side*.05f,.42f*hub},.04f,chrome,8);
        g.beam({-.24f,-side*.05f,.72f*hub},{-.05f,-side*.03f,.55f*hub},.1f,.035f,white);
        g.beam({-.24f,-side*.05f,.72f*hub},{-.05f,-side*.1f,.92f*hub},.1f,.035f,white);
        if (!detail) for (float s : {-1.f,1.f}) g.tube({.08f,s*.06f,0},{.075f,-side*.1f+s*.05f,.93f*hub},.01f,rubber(),5,false);
    }
}

// ---- Schemes. Each pattern is the distance inside it, in metres.
// Straight-edged shards, the same from above and from the side.
Both splinter(V3 p,float size,float skew,float shift) {
    const float a=p.x*.82f+std::abs(p.y)*skew+p.z*.7f+shift,b=p.x*.35f-p.y*1.05f+p.z*.4f+shift*1.7f;
    const auto wave=[&](float t){t=t/size; return (std::abs(t-std::floor(t)-.5f)-.25f)*size;};
    return {wave(a),wave(b*.8f)+.1f*size};
}
void scheme(Aircraft& plane,int livery,int detail) {
    const float grain=detail==0 ? .4f : detail==1 ? 1.2f : 9.f;
    const auto dye=[&](Aircraft& to,Mat m,const auto& field,float fine=0){airwork::dye(to,m,field,fine>0 && !detail ? fine : grain);};
    const Mat black{0x15171b,.56f,.19f,0,Surface::Paint},white=enamel(0xe6e7e2);
    const auto edges=[](V3 p,V3) { // Chines, leading edges and the nose, where the composite wedges sit.
        const float y=std::abs(p.y);
        float f=p.x-19.1f;
        if (p.x>6.2f && p.z<2.2f) f=std::max(f,y-wide(p.x)+.24f);
        if (y<3.3f && p.z<2.3f) f=std::max(f,(p.x-leadIn(std::max(y,1.87f))+.95f)*.5f);
        if (y>5.1f && p.z<2.35f) f=std::max(f,(p.x-leadOut(y)+.55f)*.6f);
        return p.x>5.05f && y>3 ? 1.f : f;
    };
    const auto tail=[](float a,float b){return [=](V3 p,V3){return p.z>3.51f ? span(p.z,a,b) : Nowhere;};};
    if (livery==1) { // As she left the shed: bare titanium with black edges.
        const Mat metal{0x9a9fa3,.38f,.72f,0,Surface::Paint};
        dye(plane,metal,[](V3,V3){return 1.f;});
        dye(plane,black,edges);
        dye(plane,black,[](V3 p,V3){return p.z>3.4f ? std::max(p.x+3.9f+(p.z-3.5f)*.86f,-7.05f-p.x) : -1.f;});
        dye(plane,enamel(0xb0352b),tail(4.62f,4.86f));
    } else if (livery==2) { // Saltglass research: white above, dark below, a teal band between.
        const Mat teal=enamel(0x14706c),slate=enamel(0x232a30);
        dye(plane,slate,[](V3 p,V3 n){return std::abs(p.y)<3.2f && p.x>-9 && p.z<3 ? level(p.x)+.02f-p.z : n.z<-.2f ? .5f : -.5f;});
        dye(plane,teal,[](V3 p,V3 n) {
            if (n.z<.05f || std::abs(p.y)>wide(p.x)+.01f || p.x<6.4f) return Nowhere;
            return span(std::abs(p.y),wide(p.x)*.70f,wide(p.x)*.86f);
        },.3f);
        dye(plane,slate,edges);
        dye(plane,teal,tail(4.05f,4.75f));
        dye(plane,slate,tail(4.85f,4.97f));
        dye(plane,slate,[](V3 p,V3){return p.z>3.5f ? p.z-5.3f : -1.f;});
    } else if (livery==3) { // Rimehook chase ship: charcoal with signal orange.
        const Mat orange=enamel(0xe06a22);
        dye(plane,orange,[](V3 p,V3) {
            const float y=std::abs(p.y);
            if (p.z>3.5f) return Both{p.z-4.08f,1};
            if (y>3 && y<5.4f && p.x>1.5f) return span(p.x,2.55f,4.9f);
            return y<2 ? span(p.x,18.3f,19.8f) : Both{y-6.95f,1};
        });
        dye(plane,white,[](V3 p,V3) {
            const float y=std::abs(p.y);
            if (p.z>3.5f) return span(p.z,3.92f,4.08f);
            if (y>3 && y<5.4f && p.x>1.5f) return span(p.x,2.35f,2.55f);
            return y<2 ? span(p.x,18.12f,18.3f) : span(y,6.78f,6.95f);
        },.3f);
    } else if (livery==4) { // Splinter over the sea.
        dye(plane,enamel(0x2f4450),[](V3 p,V3){return splinter(p,6.2f,.9f,.6f);});
        if (detail<2) dye(plane,enamel(0x9fb2b6),[](V3 p,V3){return splinter(p,8.f,-.7f,2.9f);});
        dye(plane,enamel(0x1a2126),[](V3 p,V3){return std::max(p.x-20.2f,p.z>3.5f ? p.z-5.35f : -1.f);});
    }
}
void markings(Aircraft& plane,std::size_t rudder,int livery,int detail) {
    constexpr std::array<std::string_view,LiveryCount> number{"17974","64-01","SG 831","RH 07","PS 962"};
    const Mat ink=livery==0 ? Mat{0xc9ccca,.6f} : livery==4 ? Mat{0x10161a,.6f} : livery==3 ? Mat{0xf1f1ec,.5f} : Mat{0xf0f1ee,.5f};
    for (std::size_t i : {rudder,rudder+1}) {
        auto& part=plane.parts[i];
        Geo g{part.mesh,pose(-part.pivot,0)};
        const float port=i==rudder ? 1.f : -1.f;
        for (float face : {-1.f,1.f}) {
            const float u=.42f,z=lerp(Break,FinTop,u);
            const V3 up=unit(V3{0,-.268f*port,1}),read{port*face>0 ? 1.f : -1.f,0,0},out=cross(up,read);
            V3 p=(Paddle(u,.62f,1)+Paddle(u,.62f,-1))*.5f;
            p.y*=port;
            p.z=z;
            g.text(p+out*.082f,read,up,number[std::size_t(livery)],.46f,ink,.62f);
        }
    }
    if (detail) return;
    Geo g{plane.body};
    for (float side : {-1.f,1.f}) {
        const auto deck=[&](float x,float v){V3 p=crown(x,v); p.y*=side; return p;};
        const auto low=[&](float x,float v){V3 p=keel(x,v); p.y*=side; return p;};
        // Red lines mark where nobody may step.
        groove(g,deck,side<0,{{17.9f,.80f},{13.f,.80f},{6.9f,.80f}},.028f,Warning,.017f);
        groove(g,deck,side<0,{{6.9f,.80f},{6.9f,.5f},{3.f,.5f}},.028f,Warning,.017f);
        const float along=side*.115f;
        script(g,deck,side<0,{12.2f,.72f},{along,0},{0,-.07f},"NO STEP",Warning,2,.013f);
        script(g,deck,side<0,{16.35f,.74f},{along*.8f,0},{0,-.05f},"RESCUE",Stencil,2,.013f);
        const V3 mouth=low(15,.3f);
        g.tube(mouth+Up*.02f,mouth-Up*.012f,.09f,Titanium,12);
        for (float x : {7.6f,5.2f}) {
            const V3 p=low(x,.0f);
            if (side>0) faired(g,p+Up*.02f,p+V3{-.1f,0,-.26f},.22f,.03f,Dark,10);
        }
    }
    g.cone({21.86f,0,1.65f},{22.55f,0,1.62f},.045f,.022f,Titanium,12);
    g.tube({22.55f,0,1.62f},{22.9f,0,1.605f},.013f,Pale,8);
    g.tube({22.2f,0,1.635f},{22.32f,-.1f,1.56f},.012f,Pale,6);
    for (float z : {2.36f,2.44f}) g.tube({-9.78f,0,z},{-9.9f,0,z},.022f,Titanium,8);
}

} // namespace

void sr71(Aircraft& plane,Mat paint,int livery,int detail) {
    Mesh half;
    hull(plane,half,paint,detail);
    wings(plane,half,paint,detail);
    engine(half,paint,detail);
    const std::size_t rudder=plane.parts.size();
    fins(plane,half,paint,detail);
    Geo g{plane.body};
    mirrorBody(g,half);
    scheme(plane,livery,detail);
    if (detail<2) markings(plane,rudder,livery,detail);
    if (detail==0) { // The officer behind the pilot.
        Geo seat_=g.local({15.38f,0,2.62f});
        chair(seat_.local({-.05f,0,-.62f}),.4f,{0x20262d,.81f},Dark,0);
        seat_.ellipsoid({0,0,0},{.15f,.14f,.15f},{0xd6dbd5,.32f,.13f},14,8);
        seat_.ellipsoid({.05f,0,.005f},{.118f,.142f,.085f},glass(0x102536,.58f),14,6);
        seat_.ellipsoid({0,0,-.36f},{.17f,.23f,.24f},{0xb8763a,.8f},12,6);
    }
    for (float side : {-1.f,1.f}) if (detail<2)
        g.ellipsoid({-6.02f,side*8.43f,plank(-6)-.02f},{.14f,.045f,.036f},glass(side>0 ? 0x148367 : 0xb32c26,.36f),detail ? 6 : 14,detail ? 4 : 6);
    gear(plane,SR71Fit,detail);
}

constinit const Fittings SR71Fit{
    .lamp={12.6f,0,1.1f},.jets={{{-6.9f,4.20f,2.34f}}},.nozzle=.6f,
    .tip={-6.02f,8.45f,1.98f},.tail={-9.85f,0,2.4f},
    .eye={16.62f,0,2.68f},.main={0,2.5f,1.86f},.noseRadius=.32f,.mainRadius=.36f,.halfWidth=.6f,
    .paint=0x15171b,.burner=0xff8a3c,.draw=sr71,.muzzle={1.33f,5.93f,1.89f},
    .nose={12.28f,0,1.75f},
    .coats={0x9a9fa3,0xe6e7e2,0x363b42,0x64808a},
};

} // namespace night

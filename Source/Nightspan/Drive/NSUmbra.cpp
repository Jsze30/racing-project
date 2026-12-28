#include "NSAircut.h"

// She rides on her own shock wave: a needle that widens into a creased delta, with one wedge of an intake under the belly.
namespace night {
namespace {
using namespace airwork;

constexpr float Nose=17,Tail=-11,Fold=4.6f,Aft=-6.6f,Box=2.f; // The delta ends behind Aft, only the engine box goes on.
constexpr Mat Hollow{0x07080b,.9f},Bay{0x9a9f9c,.6f,.12f},Titanium=steel(0x8d8983,.36f),Burnt=steel(0x5a4c46,.5f),Scorched=steel(0x35302e,.58f);
constexpr Mat Chalk{0xb9bfbd,.5f,.12f},Chrome=steel(0xdde4e5,.14f);
const Mat Ember=lit(0xff6a22,4.5f);
struct Shape {int d; int operator()(int near,int middle,int far) const {return d==0 ? near : d==1 ? middle : far;}};

// ---- Body as two height fields between sharp chines.
float wide(float x) {return section(x,{{Aft,Fold},{-3,3.5f},{0,2.65f},{4,1.72f},{8,1.04f},{12,.52f},{15,.19f},{Nose,.012f}});}
float edge(float x) {return section(x,{{Tail,2.62f},{Aft,2.50f},{0,2.45f},{8,2.42f},{Nose,2.38f}});}
float spine(float x) {
    return section(x,{{Tail,2.76f},{-9.3f,3.08f},{Aft,3.36f},{-3,3.56f},{1,3.68f},{4.4f,3.72f},{6.2f,3.66f},{7.4f,3.50f},{8.6f,3.20f},{9.6f,2.99f},{11.5f,2.80f},{14,2.60f},{Nose,2.40f}});
}
float keelAt(float x) {return section(x,{{Tail,2.68f},{-9.6f,2.25f},{-8,1.92f},{-5,1.78f},{0,1.72f},{4,1.78f},{8,1.95f},{12,2.14f},{Nose,2.36f}});}
float high(float x,float y) {
    const float t=sat(std::abs(y)/wide(x)),round=smooth(11.5f,7.5f,x)*(1-.72f*smooth(3.f,-3.f,x));
    const float wheel=.17f*smooth(1.5f,-.4f,x)*smooth(-4.4f,-2.4f,x)*smooth(.62f,.12f,std::abs(std::abs(y)-1.95f)); // Room for a folded main wheel.
    return edge(x)+(spine(x)-edge(x))*lerp(std::pow(1-t,1.45f),std::pow(1-t*t,1.9f),round)+wheel;
}
float low(float x,float y) {return edge(x)-(edge(x)-keelAt(x))*std::pow(1-sat(std::abs(y)/wide(x)),1.35f);}
float reach(float x) {return x>Aft-.0005f ? wide(x) : section(x,{{Tail,1.75f},{-9.3f,Box},{Aft,Box}});}
V3 crown(float x,float t) {const float y=reach(x)*t; return {x,y,high(x,y)};}
V3 belly(float x,float t) {const float y=reach(x)*t; return {x,y,low(x,y)};}
V3 roof(float x,float y) {return {x,y,high(x,y)};}

// The wings behind the last full rib thin out to a straight edge, and their tips fold.
V3 wingAt(float s,float v,float side) {
    const float c=1-std::cos(.5f*Pi*sat(v)),x=lerp(Aft,-9.25f,c);
    return {x,s,lerp(side>0 ? high(Aft,s) : low(Aft,s),2.47f,c)};
}
V3 tipAt(float s,float v,float side) {
    const float u=(s-Fold)/2.f,c=1-std::cos(.5f*Pi*sat(v)),x=lerp(lerp(Aft+.1f,-9.f,u),lerp(-9.25f,-10.f,u),c);
    return {x,s,lerp(2.49f,2.38f,u)+side*lerp(.075f,.012f,u)*4*c*(1-c)};
}
const Fin Blade{{-5.4f,1.80f,2.72f},{-8.5f,2.62f,4.88f},4.1f,1.55f,.17f,.06f};

// The engine under the belly. q runs from the keel up the side.
float floorAt(float x) {return section(x,{{-10.3f,1.72f},{-8.6f,1.34f},{-6,1.10f},{-2,1.03f},{2.4f,1.12f}});}
V3 cowl(float x,float q) {
    const float half=section(x,{{-10.3f,1.72f},{-7,1.62f},{-2,1.45f},{2.4f,1.30f}}),a=.5f*Pi*q;
    const float y=q<=0 ? 0.f : half*std::pow(std::sin(a),.30f),up=std::pow(std::max(0.f,std::cos(a)),.30f);
    return {x,y,lerp(low(x,y)+.03f,floorAt(x),up)};
}
float lipAt(float q) {return .75f+1.55f*sat(cowl(2.f,q).y/1.3f)+.35f*smooth(.55f,1.f,q);}
float endAt(float q) {return -10.3f+.45f*sat(cowl(-10.f,q).y/1.7f);}

void hull(Aircraft& plane,Mesh& half,Mat paint,int detail) {
    const Shape n{detail};
    Mesh sheet;
    Geo w{sheet};
    for (auto [a,b,steps] : {std::tuple{Tail,-9.3f,n(5,2,1)},{-9.3f,Aft-.001f,n(7,3,1)},{Aft,1.f,n(30,6,3)},{1.f,10.f,n(30,10,5)},{10.f,Nose,n(18,6,3)}}) {
        skin(w,paint,steps,n(20,8,4),[&](float u,float v){return crown(lerp(a,b,u),v);});
        skin(w,a<-6.7f ? Burnt : paint,steps,n(14,6,2),[&](float u,float v){return belly(lerp(a,b,u),v);},true);
    }
    Geo g{half};
    skin(g,paint,n(10,4,1),1,[&](float u,float v){const float x=lerp(Tail,Aft-.001f,u); return lerp(crown(x,1),belly(x,1),v);}); // Sides of the engine box.
    skin(g,Burnt,1,n(8,3,1),[&](float u,float v){return lerp(crown(Tail,v),belly(Tail,v),u);},true);
    if (detail<2) {
        const Mesh lid=carve(sheet,prism(2,{{4.7f,-.1f},{7.35f,-.1f},{7.35f,.33f},{4.7f,.33f}}),-Up);
        bay(g,lid,Up*.85f,Bay,Bay);
        leaf(bayDoor(plane,{6.f,.33f,low(6.f,.33f)},{1,0,0},1.5f),lid,.025f,Bay);
        mirrorPart(plane);
        const Mesh well=carve(sheet,prism(2,{{-2.75f,1.66f},{.45f,1.66f},{.45f,2.24f},{-2.75f,2.24f}}),-Up);
        const auto lift=[](V3 p){return V3{p.x,p.y,std::min(p.z+.62f,high(p.x,p.y)-.02f)};};
        eachRim(well,[&](const Vertex& a,const Vertex& b){g.quad(a.p,b.p,lift(b.p),lift(a.p),Bay);});
        Mesh ceiling=well;
        finish(ceiling,Bay);
        for (auto& v : ceiling.vertices) v.p=lift(v.p);
        half.append(ceiling);
        leaf(bayDoor(plane,{-1.15f,2.24f,low(-1.15f,2.24f)},{1,0,0},1.45f),well,.025f,Bay);
        mirrorPart(plane);
    }
    // Slit windows of gold film in the crease of the nose.
    const auto window=[&](std::initializer_list<V2> corners) {
        Mesh piece=carve(sheet,prism(2,corners),Up,painted);
        if (!detail) eachRim(piece,[&](const Vertex& a,const Vertex& b) {
            const V3 in=unit(cross(a.n,b.p-a.p))*.028f;
            g.quad(a.p+a.n*.005f,b.p+b.n*.005f,b.p+in+b.n*.005f,a.p+in+a.n*.005f,Titanium);
        });
        finish(piece,glass(0x3a2a14,.78f));
        half.append(piece);
    };
    const std::initializer_list<V2> front{{8.62f,.03f},{7.62f,.03f},{7.36f,.36f},{8.02f,.50f},{8.5f,.24f}},side{{7.86f,.56f},{7.22f,.42f},{6.2f,.50f},{6.1f,.66f},{7.4f,.70f}};
    window(front);
    window(side);
    half.append(sheet);
    if (detail==2) return;
    // Ceramic tiles: long joints that fan out with the delta, crossed by chevrons.
    const Mat line=detail ? Mat{0x0b0c10,.7f} : Ink;
    for (float x : {12.6f,3.6f,-3.2f}) groove(g,crown,false,{{x-.5f,0},{x,.35f},{x-.7f,1}},.03f,line);
    if (detail) return;
    Mesh lines; // None runs over the glass.
    Geo l{lines};
    for (float t : {.18f,.40f,.62f,.82f}) groove(l,crown,false,{{t<.5f ? 11.5f : 9.f,t},{-6.5f,t}},.018f);
    for (float x=10.8f;x>-6.f;x-=.95f) {
        const float t=x>6 ? .40f : .18f;
        groove(l,crown,false,{{x,t},{x-.35f,.62f},{x-.75f,.98f}},.014f);
    }
    for (float x : {5.4f,2.2f,-.6f,-3.4f,-6.f,-8.6f}) outline(l,crown,false,{x,.02f},{x-1.3f,.15f},.018f);
    for (float x=13.4f;x>-6.f;x-=1.2f) groove(l,belly,true,{{x,x<2.6f ? .62f : 0.f},{x-.5f,.98f}},.016f);
    for (float t : {.66f,.84f}) groove(l,belly,true,{{9.f,t},{-6.5f,t}},.018f);
    for (float x : {12.f,9.8f}) rivets(l,crown,false,{x,.05f},{x-.4f,.92f},14,.008f,tone(paint,1.7f));
    for (float t : {.17f,.41f}) rivets(l,crown,false,{4.f,t},{-6.3f,t},70,.008f,tone(paint,1.7f));
    for (auto corners : {front,side}) carve(lines,prism(2,corners));
    half.append(lines);
    // Cooled edge of bare metal along both chines.
    const auto rim=[&](float x,float d){const float s=std::max(0.f,wide(x)-d); return V3{x,s,high(x,s)};};
    const auto rimLow=[&](float x,float d){const float s=std::max(0.f,wide(x)-d); return V3{x,s,low(x,s)};};
    overlay(g,Titanium,rim,true,{16.6f,.001f},{-6.55f,.10f},60,1,.006f);
    overlay(g,Titanium,rimLow,false,{16.6f,.001f},{-6.55f,.10f},60,1,.006f);
    g.cone({16.7f,0,2.385f},{17.45f,0,2.375f},.05f,.012f,Titanium,14);
    for (float s : {-1.f,1.f}) if (s>0) g.tube({14.6f,.2f,2.44f},{15.0f,.36f,2.44f},.014f,Titanium,6);
}

void engine(Aircraft& plane,Mesh& half,Mat paint,int detail) {
    const Shape n{detail};
    Geo g{half};
    const int around=n(20,9,5);
    const auto inner=[](float x,float q){V3 p=cowl(x,q); const float in=.045f+.05f*smooth(1.f,-1.f,x)*smooth(-10.f,-9.f,x); p.y*=1-in/1.45f; p.z+=in*(1-q); return p;};
    skin(g,paint,n(20,8,4),around,[&](float u,float v){return cowl(lerp(endAt(v),lipAt(v),u),v);},true);
    skin(g,tone(Titanium,.6f),n(6,2,1),around,[&](float u,float v){return inner(lerp(-1.8f,lipAt(v)-.03f,u),v);});
    skin(g,Titanium,1,around,[&](float u,float v){return lerp(cowl(lipAt(v),v),inner(lipAt(v)-.03f,v),u);},true);
    skin(g,Hollow,1,around,[&](float u,float v){const V3 p=inner(-1.8f,v); return lerp(p,V3{p.x,p.y,low(-1.8f,p.y)},u);},true);
    // The roof of the duct bends the air down in two steps.
    const auto ramp=[](float x,float t){const float y=1.24f*t; return V3{x,y,low(x,y)-section(x,{{-1.8f,.34f},{.2f,.30f},{1.4f,.16f},{2.6f,.02f}})};};
    skin(g,tone(Titanium,.75f),n(8,3,1),n(6,2,1),[&](float u,float v){return ramp(lerp(-1.8f,2.6f,u),v);},true);
    // Out at the back it opens into half a nozzle. The tail of the body is the other half.
    skin(g,Scorched,n(4,2,1),around,[&](float u,float v){return inner(lerp(endAt(v)+.02f,-8.6f,u),v);});
    skin(g,Titanium,1,around,[&](float u,float v){return lerp(cowl(endAt(v),v),inner(endAt(v)+.02f,v),u);});
    skin(g,Hollow,1,around,[&](float u,float v){const V3 p=inner(-8.6f,v); return lerp(p,V3{p.x,p.y,low(-8.6f,p.y)},u);});
    for (int i=0;i<(detail==2 ? 1 : 3);++i) { // Fuel bars glow inside.
        const float z=1.45f+.14f*i;
        g.quad({-8.62f,0,z+.045f},{-8.62f,1.42f,z+.045f},{-8.62f,1.42f,z},{-8.62f,0,z},lit(0xff7a30,1.8f));
    }
    if (detail==2) return;
    const Mat bar=Mat{0x2a2826,.6f,.4f};
    for (float y : {.42f,.84f}) g.beam({-8.7f,y,1.36f},{-8.7f,y,1.85f},.05f,.03f,bar);
    g.beam({1.5f,0,1.12f},{1.9f,0,1.74f},.05f,.04f,Titanium);
    if (!detail) {
        for (float x : {.2f,-1.6f,-3.4f,-5.2f,-7.f,-8.4f}) groove(g,cowl,true,{{x,0},{x,.985f}},.022f);
        for (float q : {.12f,.5f}) groove(g,cowl,true,{{-.3f,q},{-8.4f,q}},.018f);
        for (float x : {-9.2f,-9.7f}) groove(g,belly,true,{{x,0},{x,.98f}},.022f);
        for (float x : {.0f,-1.8f,-5.4f}) rivets(g,cowl,true,{x,.03f},{x,.97f},40,.009f,tone(paint,1.7f));
    }
    // Petals under the tail open with the thrust.
    for (float a : {.03f,.62f}) {
        const float b=a+.56f;
        const auto at=[&](float u,float t){const float y=lerp(a,b,t)*1.6f; return V3{lerp(-9.55f,-10.9f,u),y,low(-9.55f,y)+lerp(-.035f,.50f*(low(-10.9f,y)-low(-9.55f,y)),u)};};
        Geo p=movingPart(plane,at(0,.5f),{0,1,0},{.power=-.13f});
        for (bool top : {false,true}) skin(p,top ? Scorched : Burnt,n(3,1,1),2,[&](float u,float v){return at(u,v)+Up*(top ? .022f : 0.f);},top);
        skin(p,Titanium,1,2,[&](float u,float v){return at(1,v)+Up*(.022f*(1-u));},true);
        for (float e : {0.f,1.f}) skin(p,Titanium,n(3,1,1),1,[&](float u,float v){return at(u,e)+Up*(.022f*v);},e==0);
        mirrorPart(plane);
    }
}

void wings(Aircraft& plane,Mesh& half,Mat paint,int detail) {
    const Shape n{detail};
    Geo g{half};
    if (detail==2) panelled(g,wingAt,Box,Fold,1.f,2,2,paint,paint);
    else {
        constexpr float hinge=.36f;
        panelled(g,wingAt,Box-.03f,3.3f,hinge,n(4,2,1),n(6,3,1),paint,paint,Scorched);
        panelled(g,wingAt,3.3f,Fold,hinge,n(4,2,1),n(6,3,1),paint,paint,Scorched);
        const auto top=[](float s,float v){return wingAt(s,v,1);};
        const auto under=[](float s,float v){return wingAt(s,v,-1);};
        for (auto [a,b,roll] : {std::tuple{Box,3.3f,.16f},{3.3f,Fold,.34f}}) {
            Geo e=control(plane,wingAt,a,b,hinge,{.elevator=.42f,.aileron=roll,.flap=-.16f},n(4,2,1),n(5,2,1),paint,paint);
            if (!detail) for (bool low_ : {false,true}) {
                const float s=.5f*(a+b);
                if (low_) groove(e,under,true,{{s,chordwise(hinge+.06f)},{s,.98f}},.018f);
                else groove(e,top,false,{{s,chordwise(hinge+.06f)},{s,.98f}},.018f);
            }
            mirrorPart(plane);
        }
        skin(g,Scorched,1,n(6,3,1),[&](float u,float v){return lerp(wingAt(Fold,v*chordwise(hinge),1),wingAt(Fold,v*chordwise(hinge),-1),u);},true);
    }
    { // Raised on the ground, level in the air.
        const V3 pivot{-8,Fold,2.49f};
        Geo t=detail==2 ? movingPart(plane,pivot,{1,0,0},{.gear=0}) : bayDoor(plane,pivot,{1,0,0},.92f);
        wing(t,tipAt,n(6,3,1),n(12,6,2),paint,paint,Fold+.012f,Fold+2);
        if (detail<2) {
            skin(t,Titanium,n(12,6,2),1,[&](float c,float v){return lerp(tipAt(Fold+.012f,c,1),tipAt(Fold+.012f,c,-1),v);});
            wingtip(t,tipAt,Fold+2,{0,.015f,0},n(12,5,2),Titanium);
            t.tube({-7.f,Fold,2.49f},{-9.f,Fold,2.49f},.06f,Titanium,10);
        }
        if (!detail) for (bool under : {false,true}) {
            const auto face=[&](float s,float v){return tipAt(s,v,under ? -1.f : 1.f);};
            groove(t,face,under,{{Fold+.1f,.5f},{Fold+1.9f,.5f}},.018f);
            groove(t,face,under,{{Fold+.95f,.05f},{Fold+.75f,.95f}},.018f);
            groove(t,face,under,{{Fold+.05f,.2f},{Fold+1.95f,.2f}},.03f,Titanium);
        }
        mirrorPart(plane);
    }
    // Two blades for fins, their rear thirds hinged.
    if (detail==2) return fin(g,Blade,2,paint,paint);
    constexpr float cut=.66f;
    panelled(g,Blade,0.f,.16f,1.f,1,n(14,6,2),paint,paint);
    panelled(g,Blade,.16f,.86f,cut,n(3,1,1),n(10,4,2),paint,paint,Scorched);
    panelled(g,Blade,.86f,1.f,1.f,1,n(14,6,2),paint,paint);
    wingtip(g,Blade,1.f,unit(Blade.tip-Blade.root)*.02f,n(12,5,2),Titanium);
    Geo r=control(plane,Blade,.16f,.86f,cut,{.rudder=.45f,.brake=-.5f},n(3,1,1),n(5,2,1),paint,paint);
    if (!detail) for (float side : {-1.f,1.f}) {
        const auto face=[&](float u,float v){return Blade(u,v,side);};
        groove(r,face,side<0,{{.5f,chordwise(cut+.05f)},{.5f,.98f}},.018f);
        groove(g,face,side<0,{{.18f,.24f},{.96f,.24f}},.03f,Titanium);
        groove(g,face,side<0,{{.5f,.05f},{.5f,chordwise(cut-.02f)}},.018f);
    }
    mirrorPart(plane);
}

// Seams that let the heat out. Their covers lie shut at idle and lift with the power, so that the embers below show.
void seams(Aircraft& plane,Mesh& half,Mat paint,int detail) {
    Geo g{half};
    struct Slit {V2 from,to;};
    constexpr std::array<Slit,7> slits{{{{11.2f,.27f},{6.4f,.80f}},{{5.8f,.90f},{1.f,1.74f}},{{.5f,1.86f},{-5.9f,3.62f}},
                                       {{.9f,.42f},{-2.4f,.60f}},{{-2.8f,.62f},{-6.2f,.80f}},{{-6.7f,.84f},{-9.9f,1.02f}},{{-6.9f,1.45f},{-9.9f,1.55f}}}};
    for (const Slit& slit : slits) {
        const V2 along=unit(slit.to-slit.from),out{-along.y,along.x}; // Outward, away from the centre line.
        const float sign=out.y>0 ? 1.f : -1.f,width=.105f;
        const auto at=[&](float u,float d){const V2 q=lerp(slit.from,slit.to,u)+out*(sign*d); return roof(q.x,q.y);};
        const int steps=detail==0 ? 24 : detail==1 ? 4 : 1;
        overlay(g,Ember,at,true,{.004f,.008f},{.996f,width+.016f},steps,1,.016f);
        if (detail==2) continue;
        const V3 a=at(0,0)+Up*.012f,b=at(1,0)+Up*.012f;
        Geo c=movingPart(plane,(a+b)*.5f,a-b,{.power=1.15f});
        const auto lid=[&](float u,float d){return at(u,d)+Up*.030f;};
        const Mat cover=tone(paint,1.18f);
        skin(c,cover,steps,1,[&](float u,float v){return lid(u,width*v);},true);
        skin(c,Mat{0x7a2c12,.5f,0,.6f},steps,1,[&](float u,float v){return lid(u,width*v)-Up*.006f;});
        if (!detail) {
            for (int i=1;i<8;++i) c.beam(lid(i/8.f,.01f)+Up*.003f,lid(i/8.f,width-.01f)+Up*.003f,.012f,.006f,Titanium);
            groove(g,at,true,{{0,-.03f},{1,-.03f}},.022f,Titanium,.014f);
        }
        mirrorPart(plane);
    }
}

void gear(Aircraft& plane,const Fittings& fit,int detail) {
    const Shape n{detail};
    const auto wheel=[&](Geo g,V3 at,float r,float w) {
        if (detail==2) return g.tube(at-V3{0,.5f*w,0},at+V3{0,.5f*w,0},r,rubber(),7);
        tire(g,at,r,w,detail);
    };
    {
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{fit.nose,-1.55f,{}});
        Geo g{leg.mesh};
        const float r=fit.noseRadius,hub=r-fit.nose.z;
        for (float s : {-1.f,1.f}) wheel(g,{0,s*.14f,hub},r,.16f);
        g.tube({0,-.18f,hub},{0,.18f,hub},.04f,Alloy,8);
        g.tube({0,0,hub},{0,0,.55f*hub},.05f,Chrome,n(12,6,4));
        g.tube({0,0,.62f*hub},{0,0,.1f},.08f,Chalk,n(14,6,4));
        if (detail<2) {
            g.tube({0,-.34f,.04f},{0,.34f,.04f},.05f,Chalk,8);
            g.tube({-.95f,0,.1f},{-.04f,0,.45f*hub},.035f,Chalk,8);
            g.beam({.2f,0,.78f*hub},{.03f,0,.62f*hub},.09f,.03f,Chalk);
            g.beam({.2f,0,.78f*hub},{.03f,0,.95f*hub},.09f,.03f,Chalk);
            g.tube({.075f,-.13f,.40f*hub},{.075f,.13f,.40f*hub},.022f,Alloy,8);
            for (float s : {-1.f,1.f}) {
                g.cone({.07f,s*.13f,.40f*hub},{.16f,s*.13f,.40f*hub},.045f,.08f,Dark,12);
                g.cone({.16f,s*.13f,.40f*hub},{.165f,s*.13f,.40f*hub},.07f,.07f,lit(0xfff6de,3),12);
            }
        }
    }
    for (float side : {-1.f,1.f}) {
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{{fit.main.x,side*fit.main.y,fit.main.z},-1.70f,{}});
        Geo g{leg.mesh};
        const float r=fit.mainRadius,hub=r-fit.main.z;
        wheel(g,{0,0,hub},r,.30f);
        const float in=-side*.22f;
        g.tube({0,side*.04f,hub},{0,in-side*.04f,hub},.055f,Alloy,8);
        g.tube({0,in,hub-.03f},{0,in,.5f*hub},.06f,Chrome,n(14,6,4));
        g.tube({0,in,.58f*hub},{0,in,.1f},.09f,Chalk,n(16,7,4));
        if (detail==2) continue;
        g.tube({0,-side*.30f,.04f},{0,side*.06f,.04f},.065f,Chalk,10);
        g.tube({-1.05f,in,.14f},{-.05f,in,.45f*hub},.04f,Chalk,8);
        g.beam({.22f,in,.75f*hub},{.03f,in,.6f*hub},.1f,.032f,Chalk);
        g.beam({.22f,in,.75f*hub},{.03f,in,.94f*hub},.1f,.032f,Chalk);
        if (!detail) g.tube({.09f,in+.05f,0},{.08f,in+.04f,.95f*hub},.011f,rubber(),5,false);
    }
}

// ---- Schemes. Each pattern is the distance inside it, in metres.
void scheme(Aircraft& plane,int livery,int detail) {
    const float grain=detail==0 ? .4f : detail==1 ? 1.4f : 9.f;
    const auto lay=[&](Mat m,const auto& field){dye(plane,m,field,grain);};
    const auto under=[](V3 p,V3 n){return p.x>Aft ? edge(p.x)-.004f-p.z : n.z<-.15f ? .5f : -.5f;};
    const auto dart=[](V3 p,float from,float to,float lean){const float x=p.x+std::abs(p.y)*lean; return span(x,from,to);};
    if (livery==0) { // Two blacks, the hot parts duller.
        lay(Mat{0x101116,.62f,.1f,0,Surface::Paint},[=](V3 p,V3 n){return std::max(under(p,n),p.x-12.4f+std::abs(p.y));});
    } else if (livery==1) { // Helix test ship: bone white over black.
        lay(enamel(0x17191f),[=](V3 p,V3 n){return std::max({under(p,n),p.x-9.4f+1.4f*std::abs(p.y),p.z>3.2f && std::abs(p.y)>1.5f ? p.z-4.35f : -1.f});});
        lay(enamel(0xd8452c),[=](V3 p,V3 n){return n.z>-.1f && p.z>edge(p.x) ? dart(p,8.2f,8.75f,1.4f) : Nowhere;});
    } else if (livery==2) { // Kiln Freight: copper that cools to brown.
        for (auto [from,to] : {std::pair{-30.f,-4.6f},{2.2f,5.2f}}) lay(enamel(0x6b3a26),[=,a=from,b=to](V3 p,V3){return dart(p,a,b,.9f);});
        for (auto [from,to] : {std::pair{-30.f,-8.2f},{11.f,30.f}}) lay(enamel(0x2a1c1a),[=,a=from,b=to](V3 p,V3){return dart(p,a,b,.9f);});
        lay(enamel(0x2a1c1a),under);
    } else if (livery==3) { // Vesper: night violet with thin lilac darts.
        for (float at : {9.f,4.f,-1.f,-6.f}) lay(enamel(0xb9a7d6),[=](V3 p,V3 n){return n.z>.05f ? dart(p,at,at+.22f,1.3f) : Nowhere;});
        lay(enamel(0x120f1a),under);
    } else { // Rimehook: ice over steel blue with an orange nose.
        const auto shard=[](V3 p,float size,float lean,float shift){const float t=(p.x+std::abs(p.y)*lean+shift)/size; return size*(.2f-std::abs(t-std::floor(t)-.5f));};
        lay(enamel(0x55707f),[=](V3 p,V3){return .7f*shard(p,5.2f,1.5f,0.f);});
        lay(enamel(0x2b3a45),under);
        lay(enamel(0xe06a22),[=](V3 p,V3){return std::max(p.x-12.6f,p.z>3.4f && std::abs(p.y)>1.5f ? p.z-4.3f : -1.f);});
    }
}
void markings(Aircraft& plane,int livery,int detail) {
    if (detail==2) return;
    constexpr std::array<std::string_view,LiveryCount> name{"UX-7","HX 07","KF 71","VS 7","RH 70"};
    const Mat ink=livery==1 || livery==4 ? Mat{0x1d2126,.55f} : Mat{0xa9adb4,.55f};
    Geo g{plane.body};
    for (float side : {-1.f,1.f}) {
        const auto top=[&](float x,float y){V3 p=roof(x,y); p.y*=side; return p;};
        script(g,top,side<0,{4.6f,.72f},{side*.17f,0},{0,-.24f},name[std::size_t(livery)],ink,2,.02f);
        if (!detail) script(g,top,side<0,{-3.4f,2.4f},{side*.10f,0},{0,-.13f},"NO STEP",ink,2,.02f);
    }
}

} // namespace

void umbra(Aircraft& plane,Mat paint,int livery,int detail) {
    Mesh half;
    hull(plane,half,paint,detail);
    engine(plane,half,paint,detail);
    wings(plane,half,paint,detail);
    seams(plane,half,paint,detail);
    Geo g{plane.body};
    mirrorBody(g,half);
    scheme(plane,livery,detail);
    markings(plane,livery,detail);
    gear(plane,UmbraFit,detail);
}

constinit const Fittings UmbraFit{
    .lamp={7.4f,0,1.55f},.jets={{{-10.3f,.8f,2.0f}}},.nozzle=.42f,
    .tip={-9.5f,6.55f,2.4f},.tail={-11.f,0,2.72f},
    .eye={6.4f,0,3.36f},.main={0,1.95f,2.28f},.noseRadius=.31f,.mainRadius=.37f,.halfWidth=.6f,
    .paint=0x1c1d24,.burner=0xff8a3c,.draw=umbra,.muzzle={.36f,2.64f,2.45f},
    .nose={7.1f,0,2.25f},
    .coats={0xe2ddd0,0xb06a3e,0x3a2a5a,0xd9e4ea},
};

} // namespace night

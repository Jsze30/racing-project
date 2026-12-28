#include "NSAircut.h"
#include "NSCoachwork.h"

namespace night {
namespace {
using namespace airwork;

constexpr Mat champagne=steel(0xe5bf79,.26f), brass=steel(0xa6753e,.31f);
constexpr Mat graphite=steel(0x34343c,.36f), ceramic{0x12141b,.46f,.34f}, recess{0x06070b,.82f};
constexpr Mat amberLine=lit(0xff9c35,2.1f), violetLine=lit(0xac7cff,2.45f);

// The sides and the belly have finishes of their own, a shade off graphite and ceramic, so that a livery can change them.
constexpr Mat flank=steel(0x35353d,.36f), belly{0x13151c,.46f,.34f}, slot{0x12141c,.46f,.34f}, Primer{0xa9b2b0,.58f,.12f};
struct Shape {int d; int operator()(int near,int middle,int far) const {return d==0 ? near : d==1 ? middle : far;}};
int rows(float length,float density) {return std::max(1,int(std::ceil(length*density-.01f)));}

float keelWidth(float x) {
    return section(x,{{-4.75f,1.27f},{-3,1.58f},{-.5f,1.76f},{2,1.52f},{3.35f,1.22f},{4.03f,.57f}});
}

float keelTop(float x) {
    return section(x,{{-4.75f,3.46f},{-3.4f,3.58f},{-1.6f,3.29f},{0,3.03f},
                      {1.75f,2.86f},{3.35f,2.49f},{4.03f,2.16f}});
}

V3 sundogDeck(float x,float v) {
    const float top=keelTop(x);
    return {x,v*keelWidth(x),top-(top-2.02f)*(.48f+.21f*v*v)*v*v};
}

void sundogKeel(Geo g,Mat paint,int detail) {
    const Shape n{detail};
    const float density=detail==0 ? 5.f : detail==1 ? .8f : .1f;
    const int arc=n(15,5,2);
    const auto bottom=[](float x) {
        return V3{x,keelWidth(x)*.74f,1.15f+.23f*smooth(-3,-4.75f,x)+.54f*smooth(3.35f,4.03f,x)};
    };
    const auto chine=[](float x){return V3{x,.96f*keelWidth(x),1.75f+.14f*smooth(3.35f,4.03f,x)};};
    const std::vector<float> ends=detail==0 ? std::vector{-4.42f,-4.38f,-3.88f,-3.83f,-2.18f,-2.14f,1.22f,3.35f,3.93f,4.03f} :
                                  detail==1 ? std::vector{-4.40f,-3.88f,-2.16f,1.22f,3.35f,3.93f,4.03f} : std::vector{-3.88f,1.22f,3.35f,4.03f};
    float start=-4.75f;
    for (float end : ends) {
        const int steps=rows(end-start,density);
        const auto station=[&](float u){return lerp(start,end,u);};
        const Mat panel=end-start<.06f ? recess : end==-3.88f ? brass : end==4.03f && detail<2 ? champagne : paint;
        skin(g,panel,steps,arc,[&](float u,float v){return sundogDeck(station(u),v);});
        skin(g,flank,steps,1,[&](float u,float v) {
            const float x=station(u);
            return lerp(sundogDeck(x,1),chine(x),v);
        });
        skin(g,flank,steps,1,[&](float u,float v) {
            const float x=station(u);
            return lerp(chine(x),bottom(x),v);
        });
        skin(g,belly,steps,1,[&](float u,float v) {
            V3 p=bottom(station(u));
            p.y*=1-v;
            return p;
        });
        start=end;
    }
    for (float x : {-4.75f,4.03f}) {
        const V3 mid{x,0,1.95f};
        const auto fan=[&](V3 a,V3 b,Mat m) {
            if (x<0) g.tri(mid,a,b,m);
            else g.tri(mid,b,a,m);
        };
        for (int i=0;i<arc;++i) fan(sundogDeck(x,float(i)/arc),sundogDeck(x,float(i+1)/arc),paint);
        fan(sundogDeck(x,1),chine(x),flank);
        fan(chine(x),bottom(x),flank);
        fan(bottom(x),{x,0,bottom(x).z},belly);
    }
    // Heat extractor follows the crown between the two tail roots.
    const auto cover=[&](float a,float b,float lo,float hi,float lift,Mat m) {
        skin(g,m,n(12,3,1),n(5,2,1),[&](float u,float v) {
            return sundogDeck(lerp(a,b,u),lerp(lo,hi,v))+Up*lift;
        });
    };
    cover(-3.76f,-1.42f,0,.46f,.023f,recess);
    if (detail==2) return;
    cover(-3.76f,-1.42f,.46f,.49f,.023f,champagne);
    for (int i=0;i<8;i+=n(1,2,1)) {
        const float x=-3.7f+.28f*i;
        const auto slat=[&](float u,float v,float h) {
            return sundogDeck(x+.18f*u+.07f*v,.44f*v)+Up*lerp(-.01f,.105f-.095f*u,h);
        };
        skin(g,i==0 ? brass : graphite,n(2,1,1),n(5,2,1),[&](float u,float v){return slat(u,v,1);});
        skin(g,ceramic,n(2,1,1),1,[&](float u,float v){return slat(u,1,1-v);});
        if (!detail) skin(g,ceramic,5,1,[&](float u,float v){return slat(0,u,.78f*(1-v));});
        if (!detail || i==0) skin(g,i==0 ? violetLine : brass,n(5,2,1),1,[&](float u,float v){return slat(0,u,1-.22f*v);});
    }
}

void sundogCanopy(Geo g,int detail) {
    const Shape n{detail};
    const auto bubble=[](float x,float v) {
        const float w=section(x,{{-1.22f,.21f},{-.44f,.79f},{.86f,.94f},{2.03f,.85f},{3.25f,.51f},{3.78f,.14f}});
        const float roof=section(x,{{-1.22f,3.04f},{-.42f,3.59f},{.48f,3.84f},{1.15f,3.88f},
                                    {1.69f,3.81f},{2.65f,3.38f},{3.47f,2.69f},{3.78f,2.19f}});
        const float angle=1.48f*v;
        const float y=w*std::sin(angle);
        const float sill=sundogDeck(x,w/keelWidth(x)).z-.15f;
        return V3{x,y,lerp(sill,roof,std::cos(angle))};
    };
    Mat smoked=detail ? glass(0x1c1826,.61f) : clear(92);
    if (!detail) smoked.color=0x261f35;
    if (!detail) {
        const float seat=pilotEye(skyport::Craft::Sundog).z-.50f;
        const auto deck=[&](float x,float v) {
            const V3 roof=bubble(x,.86f*v);
            V3 p=sundogDeck(x,roof.y/keelWidth(x));
            const float rise=smooth(-.32f,.84f,x)*smooth(3.3f,2.16f,x)*(1-v*v*v*v);
            p.z=std::min(roof.z-.012f,lerp(p.z+.024f,seat,rise));
            return p;
        };
        skin(g,ceramic,30,10,[&](float u,float v){return deck(lerp(-.39f,3.43f,u),v);});
        // Twin brass-edged consoles taper into the instrument shroud.
        const auto console=[&](float u,float v) {
            return deck(.31f+2.14f*u,.30f+.26f*v)+Up*(.006f+(.097f-.072f*v)*std::sin(Pi*u));
        };
        skin(g,brass,14,1,[&](float u,float v){return console(u,.18f*v);});
        skin(g,graphite,14,3,[&](float u,float v){return console(u,.18f+.82f*v);});
        // The frames from the seat, and what is stowed behind it.
        const auto within=[&](float x,float v){const V3 p=bubble(x,v); return V3{p.x,std::max(0.f,p.y-.012f),p.z-.012f};};
        for (V2 x : {V2{-1.1f,-.39f},V2{.12f,.20f},V2{2.09f,2.15f},V2{3.43f,3.70f}}) skin(g,graphite,3,14,[&](float u,float v){return within(lerp(x.x,x.y,u),.80f*v);},true);
        skin(g,graphite,30,2,[&](float u,float v){return within(lerp(-.9f,3.6f,u),.795f+.16f*v);},true);
        for (float y : {.13f,.36f}) {
            const V3 a=deck(-.16f,y/.8f)+Up*.075f;
            g.tube(a,a+V3{.34f,0,.02f},.068f,y<.2f ? Mat{0xc9d3d6,.35f} : Mat{0xd2901c,.45f},14);
            g.ellipsoid(a+V3{.34f,0,.02f},{.05f,.068f,.068f},Alloy,12,6);
            g.box(a+V3{.17f,0,.01f},{.03f,.15f,.15f},Dark);
        }
        g.beam(deck(.56f,0)+Up*.02f,deck(.56f,0)+Up*.52f,.62f,.05f,graphite); // The frame the seat hangs on.
        g.tube(deck(.50f,.0f)+Up*.44f,deck(.50f,.42f)+Up*.44f,.022f,champagne,8);
    }
    const std::vector<float> ends=detail==0 ? std::vector{-.54f,-.48f,-.39f,.12f,.20f,2.09f,2.15f,3.43f,3.53f,3.78f} :
                                  detail==1 ? std::vector{-.48f,.12f,.20f,2.09f,2.15f,3.43f,3.78f} : std::vector{-.48f,1.2f,3.43f,3.78f};
    const float density=detail==0 ? 7.f : detail==1 ? 2.f : .1f;
    float start=-1.22f;
    for (float end : ends) {
        const Mat face=end==ends.front() || end==3.78f ? graphite : end==-.48f ? recess :
                       end-start<.12f ? champagne : smoked;
        const int steps=rows(end-start,density);
        float lo=0;
        for (float hi : {.795f,.831f,.927f,1.f}) {
            if (detail && hi==.831f) continue;
            if (detail==2 && hi==.927f) continue;
            const Mat m=hi==.795f ? face : hi==.927f || detail==2 ? champagne : ceramic;
            skin(g,m,steps,lo==0 ? n(14,5,2) : 1,[&](float u,float v) {
                return bubble(lerp(start,end,u),lerp(lo,hi,v));
            });
            lo=hi;
        }
        start=end;
    }
}

// Clockwise around one fork from the inboard chamfer. The same perimeter turns into
// the inlet lip at the front and the louvred outlet under the stabiliser.
constexpr V2 tineSection[]={
    {.025f,.76f},{.145f,.935f},{.28f,1},{.68f,.94f},{.89f,.75f},{1,.57f},
    {.985f,.49f},{.935f,.43f},{.895f,.16f},{.795f,0},{.16f,0},{.035f,.22f},
    {0,.51f},{.004f,.595f},{.025f,.76f}
};

V3 tinePoint(float x,V2 p) {
    const float inner=section(x,{{-5.36f,1.43f},{-3.2f,1.14f},{0,.84f},{3.45f,.87f},
                                 {4.65f,1.13f},{7,1.39f},{8.65f,1.46f}});
    const float outer=section(x,{{-5.36f,2.93f},{-3.6f,3.38f},{-.7f,3.83f},{2.4f,3.54f},
                                 {4.7f,3.04f},{7,2.54f},{8.65f,2.27f}});
    const float low=1.21f+.59f*smooth(-2.05f,-5.36f,x)+.61f*smooth(.30f,8.65f,x);
    const float high=section(x,{{-5.36f,2.62f},{-3.35f,3.04f},{-1.3f,3.19f},{1.85f,2.93f},
                                {5.63f,2.66f},{7.88f,2.49f},{8.65f,2.39f}});
    return {x,lerp(inner,outer,p.x),lerp(low,high,p.y)};
}

// One of the panels between two corners of the section, with the crown a little arched.
V3 tineSkin(float x,std::size_t i,float v) {
    V2 p=lerp(tineSection[i],tineSection[i+1],v);
    if (i==2) p.y+=.112f*v*(1-v)*smooth(-5.36f,-5.2f,x)*smooth(8.65f,8.41f,x);
    return tinePoint(x,p);
}

void sundogDuct(Geo g,bool inlet,int detail) {
    const float x=inlet ? 8.65f : -5.36f;
    const float sense=inlet ? 1.f : -1.f;
    const V3 center=tinePoint(x,{.5f,.5f});
    const auto wall=[&](V3 a,V3 b,V3 c,V3 d,Mat m) {
        if (inlet) g.quad(d,c,b,a,m);
        else g.quad(a,b,c,d,m);
    };
    const auto ring=[&](float scale,float depth,V2 uv) {
        return lerp(center,tinePoint(x,uv),scale)-V3{sense*depth,0,0};
    };
    const float depth=detail ? inlet ? .71f : .49f : inlet ? 1.30f : .80f;
    constexpr std::array<std::size_t,8> broad{0,2,3,5,8,9,10,14};
    for (std::size_t i=1;i<(detail==2 ? broad.size() : std::size(tineSection));++i) {
        const V2 a=tineSection[detail==2 ? broad[i-1] : i-1],b=tineSection[detail==2 ? broad[i] : i];
        const auto strip=[&](float s,float z,float t,float w,Mat m) {
            wall(ring(s,z,a),ring(s,z,b),ring(t,w,b),ring(t,w,a),m);
        };
        if (detail==2) { // From afar a rim and a dark throat.
            strip(1,0,.80f,0,champagne);
            const V3 p=ring(.80f,0,a),q=ring(.80f,0,b);
            if (inlet) g.tri(center,q,p,recess);
            else g.tri(center,p,q,recess);
            continue;
        }
        strip(1,0,.88f,0,inlet ? champagne : graphite);
        strip(.88f,0,.79f,.025f,inlet ? brass : champagne);
        strip(.79f,.025f,.75f,.083f,graphite);
        strip(.75f,.083f,.69f,depth,ceramic);
        const V3 p=ring(.69f,depth,a),q=ring(.69f,depth,b);
        if (inlet) g.tri(ring(0,depth,a),q,p,recess);
        else g.tri(ring(0,depth,a),p,q,recess);
    }
    const float width=inlet ? .46f : .86f;
    if (detail==2) {
        g.box(center+V3{.01f*sense,0,0},{.02f,width*.95f,inlet ? .04f : .10f},amberLine);
        return;
    }
    if (!detail) {
        // Behind the glowing bars: guide vanes, then the first ring of blades or the hot grid.
        for (int k=0;k<7;++k) {
            const float y=width*(k-3)/7.2f;
            g.box(center+V3{-.62f*sense,y,0},{.26f,.012f,inlet ? .40f : .60f},graphite);
        }
        const V3 hub=center-V3{sense*(depth-.05f),0,0};
        if (inlet) {
            const Geo f=g.local(hub);
            for (int k=0;k<16;++k) {
                const V2 p=dir(Tau*k/16),q=dir(Tau*(k+.7f)/16);
                Geo{f}.quad({.02f,p.x*.07f,p.y*.07f},{.02f,p.x*.27f,p.y*.27f},{-.03f,q.x*.27f,q.y*.27f},{-.03f,q.x*.07f,q.y*.07f},k%2 ? champagne : brass);
            }
            lathe(f,champagne,6,16,[](float u){return V2{.15f*(1-u*u),.08f*std::sqrt(sat(u*(2-u)))+.001f};},true);
        } else for (int k=0;k<9;++k) g.box(hub+V3{0,width*(k-4)/9.f,0},{.03f,.05f,.52f},k%2 ? steel(0x8a6a52,.4f) : brass);
    }
    const int count=inlet ? 3 : 4;
    for (int i=0;i<count;++i) {
        const float z=(i-.5f*(count-1))*(inlet ? .093f : .105f);
        const V3 at=center+V3{-.19f*sense,0,z};
        g.box(at,{.20f,width,.035f},graphite);
        if (i==1 || (!inlet && i==2))
            g.box(at+V3{.105f*sense,0,0},{.015f,width*.95f,.029f},amberLine);
    }
    if (detail!=2) for (float side : {-1.f,1.f})
        g.box(center+V3{-.31f*sense,width*side*.34f,0},{.11f,.027f,inlet ? .39f : .54f},brass);
}

void sundogTine(Geo g,Mat paint,int detail) {
    Mat satin=paint;
    satin.color=mixColor(paint.color,0x92877b,.22f);
    satin.rough=.39f;
    satin.metal=.48f;
    const std::vector<float> ends=detail==0 ? std::vector{-5.20f,-4.74f,-4.69f,-3.21f,-3.17f,-2.05f,-.88f,-.83f,.30f,1.86f,1.91f,3.44f,3.49f,5.38f,5.43f,7.64f,7.69f,8.41f,8.65f} :
                                  detail==1 ? std::vector{-5.20f,-4.74f,-3.21f,-2.05f,.30f,1.86f,3.44f,5.38f,7.64f,8.41f,8.65f} :
                                              std::vector{-5.20f,-4.74f,-3.21f,.30f,1.86f,3.44f,5.38f,8.41f,8.65f};
    const float density=detail==0 ? 5.f : detail==1 ? .65f : .1f;
    float start=-5.36f;
    for (float end : ends) {
        const int steps=rows(end-start,density);
        const bool gap=end-start<.06f;
        const bool gold=end==-4.74f || end==1.86f || end==5.38f || end==8.41f;
        const Mat crown=gold ? champagne : end==7.64f || end==-3.21f ? satin : paint;
        const Mat finishes[]={brass,champagne,crown,gold ? brass : paint,satin,flank,amberLine,
                              belly,flank,belly,flank,belly,amberLine,flank};
        static_assert(std::size(finishes)+1==std::size(tineSection));
        const auto lamp=[&](std::size_t i){return i==6 || i==12;};
        const bool light=end==7.64f || end==3.44f || end==-4.74f || end==8.41f;
        if (detail==2) { // Seven broad panels.
            constexpr std::array<std::size_t,8> corner{0,2,3,5,8,9,10,14};
            for (std::size_t k=0;k+1<corner.size();++k) {
                const std::size_t i=corner[k];
                const Mat m=i==0 ? champagne : i==2 || i==3 ? finishes[i] : i==5 && light ? amberLine : i==9 ? belly : flank;
                skin(g,m,steps,1,[&](float u,float v){return tinePoint(lerp(start,end,u),lerp(tineSection[i],tineSection[corner[k+1]],v));});
            }
            start=end;
            continue;
        }
        for (std::size_t i=0;i<std::size(finishes);++i) {
            const auto surface=[&](float u,float v){return tineSkin(lerp(start,end,u),i,v);};
            const Mat m=gap ? recess : lamp(i) && !light ? recess : finishes[i];
            skin(g,m,steps,i==2 ? detail ? 2 : 5 : 1,surface);
            if (!detail && i==2 && end==3.44f) {
                // Recessed vents on the inboard shoulders of the fork.
                const auto vent=[&](float u,float v,float lift) {
                    return surface(.105f+.70f*u+.076f*v,.20f+.60f*v)+Up*lift;
                };
                skin(g,recess,steps,4,[&](float u,float v){return vent(u,v,.015f);});
                for (int k=0;k<5;++k) {
                    const auto slat=[&](float u,float v){return vent(.04f+.19f*k+.12f*u,v,lerp(.075f,.018f,u));};
                    skin(g,k==0 ? brass : satin,1,4,slat);
                    skin(g,graphite,1,4,[&](float u,float v){return slat(u,v)-Up*.004f;},true);
                }
            }
        }
        start=end;
    }
    sundogDuct(g,true,detail);
    sundogDuct(g,false,detail);
}

float foilThickness(float t) {
    return section(t,{{0,.14f},{.07f,.66f},{.30f,1},{.69f,.61f},{.75f,.57f},{1,.12f}});
}

// The planes by their station outwards or upwards, the share of the chord and the side: 1 is the upper or inboard face.
V3 shoulder(float u,float v,float sign) {
    const float lead=lerp(4.21f,-2.94f,u)+.41f*u*(1-u);
    const float rear=lerp(-4.49f,-4.04f,u)-1.89f*u*(1-u);
    const float z=lerp(2.17f,2.34f,u)-.46f*u*(1-u);
    return V3{lerp(lead,rear,v),lerp(2.76f,6.34f,u),
              z+(.105f*v*(1-v)+sign*lerp(.41f,.076f,u)*foilThickness(v))};
}
V3 fin(float u,float v,float sign) {
    const float lead=lerp(-.74f,-4.87f,u);
    const float y=lerp(1.81f,3.19f,u)+.12f*u*(1-u);
    const float h=sign*lerp(.19f,.043f,u)*foilThickness(v);
    return V3{lead-lerp(4.43f,.92f,u)*v,y-h,lerp(2.49f,4.5f,u)};
}
// Forward thrust vanes stand outboard of the two intake throats.
V3 vane(float u,float v,float sign) {
    const float h=sign*lerp(.09f,.036f,u)*foilThickness(v);
    return V3{lerp(6.96f,5.21f,u)-lerp(2.81f,1.09f,u)*v,
              lerp(2.28f,3.77f,u)-h*.49f,lerp(2.23f,2.98f,u)+h};
}
// Where the fixed skin ends, and the notch under it that has room for the round nose of what turns there.
constexpr float Seam=.73f;
template<class P>
auto deeper(const P& at) {
    return [&at](float u) {
        const V3 fore=at(u,0,0),aft=at(u,1,0);
        return Seam-.5f*len(at(u,Seam,1)-at(u,Seam,-1))/len(aft-fore);
    };
}
constexpr V2 wingCut{.25f,.955f},finCut{.25f,.93f};
constexpr float wingSplit=.60f,vaneSplit=.44f;

// Span runs outwards, chord runs aft. Between the two stations of the cut the chord ends at the seam.
template<class P>
void sundogFoil(Geo g,const P& point,Mat paint,Mat edge,int detail,V2 whole={0,1},V2 cut={}) {
    const Shape n{detail};
    const float width=len(point(1,0,0)-point(0,0,0));
    for (V2 part : {V2{whole.x,cut.x},cut,V2{cut.y,whole.y}}) {
        const bool open=part.x==cut.x && part.y==cut.y;
        if (cut.y<=0) {if (part.y!=whole.y) continue; part=whole;}
        if (part.y<=part.x) continue;
        const int spans=std::max(1,int(std::lround(n(10,4,width>7 ? 2 : 1)*(part.y-part.x))));
        const auto at=[&](float u,float c,float side){return point(lerp(part.x,part.y,u),c,side);};
        const auto face=[&](float chord,Mat m,bool reverse) {
            skin(g,m,spans,1,[&](float u,float v){return at(u,chord,2*v-1);},reverse);
        };
        face(0,brass,false);
        if (!open || cut.y<=0) face(1,edge,true);
        float from=0;
        for (float to : {.068f,.105f,.67f,Seam,.93f,1.f}) {
            if (detail==2 && (to==.068f || to==.67f)) continue;
            if (open && cut.y>0 && to>Seam) break;
            const int steps=to==.67f ? n(8,3,1) : to==.93f ? n(3,1,1) : 1;
            const Mat m=to==.068f ? champagne : to==.105f ? detail==2 ? champagne : brass : to==.67f ? paint :
                        to==Seam ? detail==2 ? paint : slot : to==.93f ? flank : edge;
            for (float sign : {-1.f,1.f}) skin(g,sign<0 && (to==.67f || to==Seam || to==.93f) ? belly : m,spans,steps,[&](float u,float v) {
                return at(u,lerp(from,to,v),sign);
            },sign<0);
            for (float end : {0.f,1.f}) {
                if (end==0 ? part.x!=whole.x || detail==2 : part.y!=whole.y) continue;
                skin(g,end==1 ? brass : ceramic,steps,1,[&](float u,float v) {
                    return at(end,lerp(from,to,u),2*v-1);
                },end==0);
            }
            from=to;
        }
    }
}

void sundogPlanes(Aircraft& plane,Geo g,Mat paint,int detail) {
    const Shape n{detail};
    const bool solid=detail==2;
    sundogFoil(g,shoulder,paint,brass,detail,{0,1},solid ? V2{} : wingCut);
    sundogFoil(g,fin,paint,violetLine,detail,{0,1},solid ? V2{} : finCut);
    sundogFoil(g,vane,flank,amberLine,detail,{0,solid ? 1.f : vaneSplit});
    const auto stripe=[&](float a,float b,float start,float end,Mat m) {
        skin(g,m,n(2,1,1),n(13,3,1),[&](float u,float v) {
            const float t=lerp(start,end,v);
            return shoulder(lerp(a,b,u)-.06f*t,t,1)+Up*.018f;
        });
    };
    if (!solid) {
        stripe(.86f,.92f,.105f,.67f,champagne);
        stripe(.94f,.958f,.105f,.67f,champagne);
    }
    if (detail==0) for (float u : {.42f,.46f,.50f})
        stripe(u,u+.022f,.48f,.63f,brass);
    // Opposite faces carry matching cut lines across the gold tip.
    if (!solid) for (float sign : {-1.f,1.f}) {
        for (float start : {.73f,.86f}) {
            skin(g,start==.73f ? brass : champagne,n(2,1,1),n(14,3,1),[&](float u,float v) {
                const float t=lerp(.105f,.67f,v);
                return fin(start+.07f*u-.12f*t,t,sign)+V3{0,-.009f*sign,0};
            },sign<0);
        }
    }
    if (solid) return;

    const auto wingHinge=deeper(shoulder),finHinge=deeper(fin);
    notch(g,shoulder,wingCut.x,wingCut.y,wingHinge,n(12,4,1),recess);
    notch(g,fin,finCut.x,finCut.y,finHinge,n(8,2,1),recess);
    const int round=n(6,3,1);
    struct Leaf {float a,b; Travel travel;};
    for (const Leaf& l : {Leaf{wingCut.x+.002f,wingSplit-.001f,{.elevator=.24f,.aileron=.18f,.flap=-.55f,.brake=-.25f}},
                          Leaf{wingSplit+.001f,wingCut.y-.002f,{.elevator=.28f,.aileron=.46f,.flap=-.15f,.brake=.35f}}}) {
        Geo e=hinged(plane,shoulder,l.a,l.b,wingHinge,l.travel,n(8,2,1),{{.93f,flank,belly,n(4,1,1)},{1,brass,brass,1}},graphite,round);
        if (!detail) {
            const auto u=[&](float t){return lerp(l.a,l.b,t);};
            for (float side : {1.f,-1.f}) {
                const auto skinOf=[&](float s,float c){return shoulder(s,c,side);};
                groove(e,skinOf,side<0,{{u(.5f),.785f},{u(.5f),.925f}},.013f);
                rivets(e,skinOf,side<0,{u(.03f),.79f},{u(.97f),.79f},34,.0065f,graphite);
                if (side>0) outline(e,skinOf,false,{u(.60f),.81f},{u(.88f),.90f},.011f);
            }
            for (int i=0;i<4;++i) { // Static wicks.
                const V3 p=shoulder(u(.2f+.2f*i),1,0);
                e.tube(p+V3{.02f,0,0},p-V3{.16f,0,.004f},.0035f,Dark,4,false);
            }
        }
        mirrorPart(plane);
    }
    Geo r=hinged(plane,fin,finCut.x+.003f,finCut.y-.003f,finHinge,{.rudder=.5f,.brake=-.32f},n(8,2,1),{{.93f,flank,flank,n(4,1,1)},{1,violetLine,violetLine,1}},graphite,round);
    if (!detail) for (float side : {1.f,-1.f}) {
        const auto skinOf=[&](float s,float c){return fin(s,c,side);};
        groove(r,skinOf,side<0,{{.56f,.79f},{.56f,.925f}},.012f);
        rivets(r,skinOf,side<0,{.27f,.795f},{.90f,.795f},26,.0055f,champagne);
    }
    mirrorPart(plane);

    // The outer half of each vane turns on a spindle.
    const V3 spindle=vane(vaneSplit,.46f,0);
    Geo c=movingPart(plane,spindle,unit(vane(1,.46f,0)-spindle),{.elevator=-.32f,.aileron=-.12f,.flap=.10f,.brake=.55f});
    sundogFoil(c,vane,flank,amberLine,detail,{vaneSplit+.012f,1});
    if (!detail) {
        const V3 out=unit(vane(1,.46f,0)-spindle);
        c.tube(spindle-out*.04f,spindle+out*.05f,.055f,champagne,14);
        for (float side : {1.f,-1.f}) rivets(c,[&](float s,float ch){return vane(s,ch,side);},side<0,{.48f,.14f},{.97f,.14f},20,.0055f,champagne);
    }
    mirrorPart(plane);
}

// A panel on each shoulder rises behind the vents.
void sundogBrake(Aircraft& plane,Mesh& half,int detail) {
    constexpr V2 low{-.70f,1.80f},high{.20f,2.58f};
    const auto hole=[&](float gap) {
        auto sides=prism(2,{{low.x+gap,low.y+gap},{high.x-gap,low.y+gap},{high.x-gap,high.y-gap},{low.x+gap,high.y-gap}});
        sides.push_back({Up,2.6f});
        return sides;
    };
    Mesh cover=carve(half,hole(0),Up,painted);
    if (cover.indices.empty()) return;
    bay({half},cover,-Up*.17f,graphite,recess);
    const Mesh lid=detail ? cover : carve(cover,hole(.014f));
    float top=0;
    for (const auto& v : lid.vertices) if (std::abs(v.p.x-high.x)<.02f) top=std::max(top,v.p.z);
    Geo b=movingPart(plane,{high.x,.5f*(low.y+high.y),top-.02f},{0,1,0},{.brake=.95f});
    leaf(b,lid,.03f,graphite);
    if (!detail) {
        for (float y : {1.93f,2.45f}) b.beam({-.58f,y,top-.085f},{.10f,y,top-.075f},.03f,.04f,brass);
        b.tube({-.40f,2.19f,top-.085f},{-.02f,2.19f,top-.11f},.032f,champagne,10);
        b.tube({-.06f,2.19f,top-.107f},{.12f,2.19f,top-.12f},.020f,Pale,10);
    }
    mirrorPart(plane);
}

// Panel joints, fasteners and access covers, seen from a few metres.
V3 wingTop(float x,float y) {
    const float u=sat((std::abs(y)-2.76f)/3.58f),fore=shoulder(u,0,0).x,aft=shoulder(u,1,0).x;
    V3 p=shoulder(u,sat((fore-x)/(fore-aft)),1);
    p.y=y;
    return p;
}
void sundogPanels(Geo g,Mat paint) {
    const Mat line=paint.color>0x808080 ? tone(paint,.55f,.2f) : Mat{0x4b4f5a,.6f,.1f},head=paint.color>0x808080 ? tone(paint,.7f) : Mat{0x5a5e68,.4f,.3f};
    const auto crown=[](float x,float v){return tineSkin(x,2,v);};
    const auto cheek=[](float x,float v){return tineSkin(x,3,v);};
    const auto low=[](float x,float v){return tineSkin(x,9,v);};
    const auto keelSide=[](float x,float v){return tineSkin(x,7,v);};
    for (float x : {-4.2f,-2.6f,-1.5f,.95f,2.7f,4.4f,6.5f}) {
        groove(g,crown,false,{{x,.02f},{x,.98f}},.012f,line);
        groove(g,cheek,false,{{x,.02f},{x,.98f}},.012f,line);
        groove(g,keelSide,false,{{x,.02f},{x,.98f}},.012f,line);
        groove(g,low,false,{{x,.02f},{x,x<.4f && x>-2.1f ? .02f : .98f}},.012f,line);
    }
    for (float x : {-4.62f,-3.10f,-.76f,1.97f,3.56f,5.50f,7.76f}) {
        rivets(g,crown,false,{x,.04f},{x,.96f},16,.0065f,head);
        rivets(g,cheek,false,{x,.05f},{x,.95f},9,.0065f,head);
    }
    outline(g,crown,false,{4.62f,.20f},{5.20f,.75f},.012f,line);
    outline(g,crown,false,{6.70f,.22f},{7.35f,.80f},.012f,line);
    outline(g,cheek,false,{1.15f,.15f},{1.70f,.85f},.012f,line);
    outline(g,crown,false,{-2.45f,.12f},{-1.65f,.62f},.012f,line);
    rivets(g,crown,false,{-2.40f,.17f},{-1.70f,.17f},12,.0065f,head);
    rivets(g,crown,false,{-2.40f,.57f},{-1.70f,.57f},12,.0065f,head);
    for (float x : {4.75f,5.07f}) for (float v : {.27f,.68f}) { // Quarter-turn latches.
        const V3 p=crown(x,v);
        g.cone(p,p+Up*.007f,.022f,.020f,champagne,10);
        g.box(p+Up*.0075f,{.030f,.006f,.003f},recess,.7f);
    }
    for (float x : {-3.1f,-1.2f,3.55f}) groove(g,sundogDeck,false,{{x,x<0 ? .54f : .05f},{x,.98f}},.012f,line);
    outline(g,sundogDeck,false,{-3.4f,.60f},{-2.4f,.90f},.012f,line);
    rivets(g,sundogDeck,false,{-3.76f,.54f},{-1.42f,.54f},36,.0065f,head);
    rivets(g,sundogDeck,false,{3.60f,.05f},{3.60f,.95f},18,.0065f,head);
    for (float side : {1.f,-1.f}) {
        const auto wing=[&](float u,float c){return shoulder(u,c,side);};
        const Mat ink=side>0 ? line : Mat{0x4b4f5a,.6f,.1f};
        for (float u : {.42f,.60f,.78f}) groove(g,wing,side<0,{{u,.11f},{u,.66f}},.012f,ink);
        groove(g,wing,side<0,{{.27f,.36f},{.95f,.36f}},.012f,ink);
        rivets(g,wing,side<0,{.27f,.655f},{.95f,.655f},56,.0065f,head);
        rivets(g,wing,side<0,{.30f,.118f},{.96f,.118f},56,.0065f,head);
        const auto tail=[&](float u,float c){return fin(u,c,side);};
        groove(g,tail,side<0,{{.48f,.11f},{.48f,.66f}},.011f,line);
        rivets(g,tail,side<0,{.28f,.655f},{.94f,.655f},30,.0055f,head);
        rivets(g,tail,side<0,{.30f,.12f},{.96f,.12f},36,.0055f,head);
    }
    // Brass around the wheel doors.
    outline(g,low,false,{-2.09f,(tineSection[9].x-(2.465f-tinePoint(-2.09f,{0,0}).y)/(tinePoint(-2.09f,{1,0}).y-tinePoint(-2.09f,{0,0}).y))/(tineSection[9].x-tineSection[10].x)},
            {.34f,(tineSection[9].x-(1.815f-tinePoint(.34f,{0,0}).y)/(tinePoint(.34f,{1,0}).y-tinePoint(.34f,{0,0}).y))/(tineSection[9].x-tineSection[10].x)},.02f,brass);
    // Formation strips, the landing lamps, two probes and an aerial.
    overlay(g,lit(0xb7e08c,.8f),cheek,false,{-2.95f,.62f},{-2.35f,.78f},4,1,.012f);
    airwork::pane(g,[](float u,float c){return shoulder(u,c,1);},false,{.30f,.034f},{.030f,.020f},lit(0xf4f7ff,1.8f),14,.014f);
    for (float x : {7.0f,6.2f}) {
        const V3 p=tineSkin(x,0,.5f);
        g.beam(p+V3{0,.02f,0},p-V3{0,.085f,0},.05f,.016f,champagne);
        g.cone(p+V3{-.03f,-.085f,0},p+V3{.19f,-.085f,0},.014f,.006f,champagne,10);
    }
}

// ---- Schemes. Each pattern is the distance inside it, in metres.
struct Look {
    std::string_view number,house;
    Mat ink;
    Mat gold,copper,side,under; // What becomes of champagne, brass, the flanks and the belly.
    RGB line,edge;              // The amber and the violet lights.
};
constexpr std::array<Look,LiveryCount> Looks{{
    {"SD 81","SUNDOG",{0xe5bf79,.35f},champagne,brass,flank,belly,0xff9c35,0xac7cff},
    {"HALO 22","PARHELION",{0x3c4a63,.4f},steel(0xcfd6dc,.22f),steel(0x9db2c8,.26f),{0xb9bec6,.32f,.14f,0,Surface::Paint},{0x8f979f,.42f,.12f,0,Surface::Paint},0x9fdcff,0xffb45a},
    {"WASP 3","STING RACING",{0x141416,.4f},{0xf1b21a,.27f,.22f,0,Surface::Paint},steel(0x3a3a3e,.3f),lacquer(0x1a1a1d),{0x141416,.5f,.1f,0,Surface::Paint},0xd8ff48,0xffe066},
    {"FR 61","FROSTLINE",{0xe4602a,.5f},{0x8fa6b4,.5f,.1f,0,Surface::Paint},{0x40596a,.5f,.1f,0,Surface::Paint},{0x8299a6,.5f,.1f,0,Surface::Paint},{0xc3d0d6,.55f,.05f,0,Surface::Paint},0xbfeaff,0x6fd0ff},
    {"WATCH 12","HARBOR WATCH",{0xf2f4f2,.4f},lacquer(0x1d48a6),lacquer(0xd9e84a),lacquer(0x18397f),{0xdfe4e6,.4f,.1f,0,Surface::Paint},0x5a9bff,0xff4a4a}
}};
bool onTine(V3 p) {return std::abs(p.y)>.80f && std::abs(p.y)<tinePoint(p.x,{1,0}).y+.03f && !(p.x<-1.2f && p.z>3.12f);}
bool onFin(V3 p) {return p.x<-1.4f && p.z>3.13f && std::abs(p.y)>1.9f;}

void sundogScheme(Aircraft& plane,int livery,int detail) {
    if (livery==0) return;
    const Look& look=Looks[std::size_t(livery)];
    refinish(plane,flank.color,look.side);
    refinish(plane,belly.color,look.under);
    refinish(plane,slot.color,look.side);
    refinish(plane,amberLine.color,lit(look.line,2.1f));
    refinish(plane,violetLine.color,lit(look.edge,2.3f));
    const auto trims=[&]{refinish(plane,champagne.color,look.gold); refinish(plane,brass.color,look.copper);};
    const float grain=detail==0 ? .6f : detail==1 ? livery==3 ? 10.f : 5.f : 60.f;
    const auto flat=[&](RGB color,const auto& field){dye(plane,Mat{color,.32f,.08f,0,Surface::Paint},field,grain);};
    if (livery==1) { // A halo in the colors of ice around the cockpit, its two mock suns and a wider arc over the wings.
        const auto ring=[](float from,float to){return [=](V3 p,V3 n){return n.z<.05f || onFin(p) ? Nowhere : span(len(V2{p.x-1.35f,p.y}),from,to);};};
        flat(0xe2613f,ring(2.55f,2.80f));
        flat(0xf4b544,ring(2.80f,3.08f));
        flat(0x4f8fc7,ring(3.08f,3.34f));
        if (detail<2) {
            flat(0xf4b544,ring(5.35f,5.55f));
            flat(0x4f8fc7,ring(5.55f,5.68f));
            flat(0xfff3cf,[](V3 p,V3 n){return n.z>.05f ? .46f-len(V2{p.x-1.35f,std::abs(p.y)-2.95f}) : -1.f;});
        }
        flat(0xf4b544,[](V3 p,V3){return onFin(p) ? p.z-3.95f : -1.f;});
        trims();
    } else if (livery==2) { // Wasp: black bands lean back across yellow, more of them towards the tail.
        trims();
        flat(0x141416,[](V3 p,V3 n) {
            if (n.z<-.1f || onFin(p)) return -1.f;
            const float x=7.6f-p.x-.42f*std::abs(p.y),t=x/1.45f;
            const float plate=std::max(std::abs(p.x+2.72f)-.26f,std::abs(std::abs(p.y)-5.05f)-.64f); // The number stands on plain yellow.
            return std::min((.17f+.012f*x-std::abs(t-std::floor(t)-.5f))*1.45f,p.z<2.62f ? plate : 9.f);
        });
        flat(0x141416,[](V3 p,V3){return onFin(p) ? span(p.z,3.62f,4.02f) : Nowhere;});
    } else if (livery==3) { // Splinters of ice.
        const auto shard=[](float size,float skew,float shift,float more){return [=](V3 p,V3 n) {
            const auto wave=[&](float t){t/=size; return (.25f-std::abs(t-std::floor(t)-.5f))*size;};
            return n.z<-.35f ? Nowhere : Both{wave(p.x*.82f+p.y*skew+.6f*p.z+shift)+more*size,wave(p.x*.34f-p.y*1.05f+.5f*p.z+1.6f*shift)+.13f*size};
        };};
        trims();
        flat(0x9db4c1,shard(3.9f,.9f,.6f,.04f));
        flat(0x4d6a7d,shard(4.7f,-.75f,2.7f,-.03f));
        if (!detail) flat(0x22323e,shard(5.6f,.35f,4.4f,-.09f));
        flat(0xe4602a,[](V3 p,V3){return onFin(p) ? p.z-4.02f : -1.f;});
    } else { // The harbor watch: white, with two rows of blue and lime blocks along the forks.
        trims();
        constexpr RGB blue=0x1d48a6,lime=0xd9e84a;
        constexpr float block=.78f;
        const auto row=[](bool odd){return [=](V3 p,V3 n) {
            if (n.z<.05f || !onTine(p) || p.x<-3.0f || p.x>5.6f) return -1.f;
            const float s=p.x/block-.5f*odd,wave=(.25f-std::abs(s*.5f-std::floor(s*.5f)-.5f))*2*block;
            const float mid=std::lerp(tinePoint(p.x,{0,0}).y,tinePoint(p.x,{1,0}).y,.50f),y=std::abs(p.y)-mid;
            const float a=y>0 ? wave : -wave;
            return std::min(a,.42f-std::abs(y));
        };};
        flat(lime,[](V3 p,V3 n) {
            if (n.z<.05f || !onTine(p) || p.x<-3.0f || p.x>5.6f) return -1.f;
            const float mid=std::lerp(tinePoint(p.x,{0,0}).y,tinePoint(p.x,{1,0}).y,.50f);
            return .42f-std::abs(std::abs(p.y)-mid);
        });
        if (detail<2) flat(blue,row(false));
        flat(blue,[](V3 p,V3 n){return n.z<.05f || onTine(p) || onFin(p) || std::abs(p.y)<3.f ? Nowhere : span(p.x+1.25f*(std::abs(p.y)-3.f),1.05f,1.95f);});
        flat(blue,[](V3 p,V3){return std::min({p.z-3.05f,std::abs(p.y)-1.75f,-1.3f-p.x});});
    }
}

void sundogLettering(Aircraft& plane,int livery,int detail) {
    if (detail==2) return;
    const Look& look=Looks[std::size_t(livery)];
    const Mat red{0xd23a20,.5f};
    Geo g{plane.body};
    for (float side : {-1.f,1.f}) {
        const bool port=side<0;
        // Read from behind, across the wing ahead of the seam.
        const float size=.28f,step=.60f*size;
        script(g,[&](float a,float b){return wingTop(b,a);},true,{side*5.05f,-2.86f},{step,0},{0,size},look.number,livery==4 ? Mat{0x18397f,.4f} : look.ink,detail ? 2 : 4,.020f);
        const auto tail=[&](float x,float u) {
            const float lead=lerp(-.74f,-4.87f,u),c=(lead-x)/lerp(4.43f,.92f,u);
            V3 p=fin(u,c,-1);
            p.y*=side;
            return p;
        };
        script(g,tail,!port,{-3.72f,.46f},{side*.165f,0},{0,.115f},look.number,livery==2 ? Mat{0x141416,.4f} : look.ink,2,.014f);
        if (detail) continue;
        const auto cheek=[&](float x,float v){V3 p=tineSkin(x,3,v); p.y*=side; return p;};
        const auto low=[&](float x,float v){V3 p=tineSkin(x,4,v); p.y*=side; return p;};
        script(g,cheek,port,{3.98f,.40f},{side*.105f,0},{0,-.34f},look.house,livery==4 ? Mat{0x18397f,.4f} : look.ink,3,.014f);
        script(g,low,port,{7.75f,.50f},{side*.044f,0},{0,-.22f},"ION INTAKE",red,2,.012f);
        script(g,cheek,port,{6.55f,.50f},{side*.044f,0},{0,-.13f},"DANGER",red,2,.012f);
        script(g,cheek,port,{-1.2f,.45f},{side*.034f,0},{0,-.10f},"EXTERNAL POWER 270 V",look.ink,2,.012f);
        script(g,[&](float a,float b){return wingTop(b,a);},true,{side*4.02f,-3.02f},{.045f,0},{0,.07f},"NO STEP",livery==4 ? Mat{0x18397f,.4f} : look.ink,2,.014f);
        script(g,[&](float x,float v){V3 p=sundogDeck(x,v); p.y*=side; return p;},port,{2.72f,.90f},{side*.040f,0},{0,-.05f},"RESCUE",Mat{0xd2901c,.5f},2,.012f);
    }
}

void sundogNozzle(Geo g,int detail) {
    constexpr int sides=12;
    constexpr Mat nickel=steel(0x827973,.29f),burnt=steel(0x534357,.42f);
    constexpr Mat liner=steel(0x554774,.36f);
    // Flat top and bottom. Radii measure to a flat, including the clear bore.
    const auto corner=[](int i,float x,float r) {
        const V2 d=dir(Tau*((i%sides)+.5f)/sides)*(r/std::cos(Pi/sides));
        return V3{x,d.y,2.36f+d.x};
    };
    for (int i=0;i<sides;++i) {
        const auto band=[&](float x,float r,float nextX,float nextR,Mat m) {
            g.quad(corner(i,x,r),corner(i+1,x,r),corner(i+1,nextX,nextR),corner(i,nextX,nextR),m);
        };
        if (detail==2) {
            band(-4.74f,1.0f,-4.88f,1.14f,champagne);
            band(-4.88f,1.14f,-6.08f,1.03f,graphite);
            band(-6.08f,1.03f,-6.15f,.91f,champagne);
            band(-6.15f,.91f,-5.27f,.60f,burnt);
            g.tri(corner(i,-5.27f,.60f),corner(i+1,-5.27f,.60f),{-5.27f,0,2.36f},recess);
            continue;
        }
        band(-4.74f,1.0f,-4.76f,1.14f,graphite);
        band(-4.76f,1.14f,-4.88f,1.14f,champagne);
        band(-4.88f,1.14f,-4.97f,1.08f,brass);
        band(-4.97f,1.08f,-5.94f,1.01f,ceramic);
        band(-5.94f,1.01f,-6.08f,1.03f,nickel);
        band(-6.08f,1.03f,-6.15f,.99f,brass);
        band(-6.15f,.99f,-6.15f,.91f,champagne);
        band(-6.15f,.91f,-6.06f,.91f,burnt);
        band(-6.06f,.91f,-5.97f,.884f,liner);
        band(-5.97f,.884f,-5.61f,.81f,i%2 ? burnt : graphite);
        band(-5.61f,.81f,-5.57f,.75f,nickel);
        if (detail) {
            band(-5.57f,.75f,-4.96f,.40f,ceramic);
            g.tri(corner(i,-4.96f,.40f),corner(i+1,-4.96f,.40f),{-4.96f,0,2.36f},recess);
        } else {
        band(-5.57f,.75f,-5.27f,.69f,ceramic);
        // The cold liner stays metallic. The flight mesh supplies all of the engine light.
        band(-5.27f,.69f,-5.22f,.61f,liner);
        band(-5.22f,.61f,-4.92f,.57f,burnt);
        band(-4.92f,.57f,-4.92f,.37f,i%2 ? graphite : ceramic);
        band(-4.92f,.37f,-4.96f,.29f,nickel);
        g.tri(corner(i,-4.96f,.29f),corner(i+1,-4.96f,.29f),{-4.91f,0,2.36f},recess);
        }

        const auto tile=[&](float x,float r,float t) {
            return lerp(corner(i,x,r),corner(i+1,x,r),t);
        };
        const V3 a=tile(-4.95f,1.129f,.03f),b=tile(-4.95f,1.129f,.97f);
        const V3 c=tile(-6.02f,1.054f,.89f),d=tile(-6.02f,1.054f,.11f);
        const V3 down=unit(V3{0,-a.y-b.y,4.72f-a.z-b.z})*.06f;
        g.quad(a,b,c,d,i%3==0 ? nickel : graphite);
        g.quad(a+down,b+down,b,a,burnt);
        g.quad(b+down,c+down,c,b,ceramic);
        g.quad(c+down,d+down,d,c,brass);
        g.quad(d+down,a+down,a,d,ceramic);
        if (detail==0) {
            g.beam(tile(-5.04f,1.13f,.5f),tile(-5.81f,1.076f,.5f),.062f,.047f,nickel);
            for (float t : {.18f,.82f})
                g.tube(tile(-5.08f,1.132f,t)+down,tile(-5.08f,1.132f,t),.033f,brass,8);
            for (float t : {.14f,.51f,.88f})
                g.tube(tile(-5.91f,.87f,t),tile(-5.63f,.803f,t),.017f,nickel,5);
        }
    }
}

} // namespace

void sundog(Aircraft& plane,Mat paint,int livery,int detail) {
    const Shape n{detail};
    Mesh rightHalf;
    Geo half{rightHalf};
    sundogKeel(half,paint,detail);
    sundogTine(half,paint,detail);
    if (detail<2) {
        wheelBay(plane,rightHalf,{1.22f,0},{3.35f,.38f},1.5f,.98f,Primer);
        wheelBay(plane,rightHalf,{-2.05f,1.85f},{.30f,2.43f},1.5f,1.02f,Primer);
        half.tube({0,1.85f,1.90f},{0,2.43f,1.90f},.055f,graphite,n(10,5,3)); // The legs hang on these.
        sundogBrake(plane,rightHalf,detail);
    }
    sundogCanopy(half,detail);
    sundogPlanes(plane,half,paint,detail);
    if (!detail) {
        sundogPanels(half,paint);
        plumbing(half,{1.22f,0,1.18f},{3.35f,.38f,2.10f});
        plumbing(half,{-2.05f,1.85f,1.24f},{.30f,2.43f,2.20f});
    }
    mirrorBody({plane.body},rightHalf);
    sundogNozzle({plane.body},detail);
    sundogScheme(plane,livery,detail);
    sundogLettering(plane,livery,detail);
    if (!detail) flightDeck({plane.body,pose(SundogFit.eye,0)},Looks[std::size_t(livery)].line,.40f);
    for (float side : {-1.f,1.f}) {
        const V3 tip{-3.30f,side*6.34f,2.34f};
        Geo{plane.body}.ellipsoid(tip,{.19f,.06f,.085f},glass(side>0 ? 0x16c785 : 0xf13629,.32f),n(16,6,3),n(8,3,2));
    }
}

constinit const Fittings SundogFit{{3.10f,0,1.73f},{{{-6.15f,0,2.36f}}},.91f,{-3.30f,6.34f,2.34f},{-5.8f,0,3.2f},
    {1.45f,0,3.53f},{0,2.25f,1.82f},.28f,.37f,.91f,0x20232b,0x9c57ff,sundog,{1.20f,4.48f,2.10f},
    {},{},{0xece9e1,0xf1b21a,0xdfe6e9,0xeef0ee}};

} // namespace night

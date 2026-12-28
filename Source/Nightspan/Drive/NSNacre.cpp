#include "NSAircut.h"
#include "NSCoachwork.h"

namespace night {
namespace {
using namespace airwork;

constexpr Mat indigo=lacquer(0x222650), enamelBlue=lacquer(0x344569);
constexpr Mat nacreRim=steel(0xb1c9d5,.22f), graphite=steel(0x313749,.37f);
constexpr Mat recess{0x0b111e,.56f,.18f}, aqua=lit(0x57edff,1.65f);
constexpr Mat Primer{0xa9b2b0,.58f,.12f};
float sq(float x) {return x*x;}
struct Shape {int d; int operator()(int near,int middle,int far) const {return d==0 ? near : d==1 ? middle : far;}};
constexpr V3 tipCenter{-5.17f,9.4f,3.94f};
constexpr V3 outlet{-2.95f,3.20f,3.49f};

float prow(float y) {
    return section(y,{{0,7.4f},{.35f,7.35f},{1.65f,6.48f},{3.2f,5.52f},{4.95f,4.87f},
        {6.6f,3.32f},{7.9f,1.14f},{8.72f,-1.16f},{9.2f,-3.22f},{9.4f,-4.94f}});
}

float scallop(float y) {
    return section(y,{{0,-4.58f},{.36f,-4.35f},{1.65f,-2.28f},{2.65f,.08f},{3.2f,.38f},
        {4.25f,-.58f},{5.4f,-1.42f},{7.4f,-2.58f},{8.65f,-3.84f},{9.4f,-5.4f}});
}

// Distance back along the section is quadratic so the upper and lower skins meet on a round nose.
float chordAt(float x,float y) {
    const float fore=prow(y);
    return std::sqrt(sat((fore-x)/(fore-scallop(y))));
}

V3 nacreFoil(float y,float q,bool upper=true) {
    const float waterline=section(y,{{0,2.54f},{.7f,2.51f},{1.65f,2.31f},{2.58f,1.79f},{3.2f,1.72f},
        {4.1f,2.11f},{4.95f,2.46f},{6.1f,2.38f},{7.45f,2.08f},{8.35f,2.40f},{9.f,3.16f},{9.4f,3.87f}});
    const float depth=section(y,{{0,1.09f},{.65f,1.02f},{1.65f,.78f},{2.55f,.38f},{3.2f,.33f},
        {4.9f,.54f},{6.8f,.34f},{8.4f,.21f},{9.4f,.064f}});
    const float c=q*q;
    const float camber=.14f*c-.16f*(1-c)*smooth(4.9f,7.4f,prow(y));
    const float halfDepth=2.85f*q*(1-c)*(1-.27f*c)*depth+.027f*c;
    const float keel=1+.32f*(1-smooth(1.3f,2.6f,y));
    return {lerp(prow(y),scallop(y),c),y,waterline+camber+(upper ? halfDepth : -halfDepth*keel)};
}

V3 deckAt(float x,float y) {
    return nacreFoil(y,chordAt(x,y));
}

// The same skin by the share of the chord. Side runs from the lower face, -1, to the upper one.
V3 wingAt(float y,float c,float side) {
    const float q=std::sqrt(sat(c));
    return lerp(nacreFoil(y,q,false),nacreFoil(y,q),.5f+.5f*side);
}
V3 topAt(float x,float y) {V3 p=deckAt(x,std::abs(y)); p.y=y; return p;}
V3 bellyAt(float x,float y) {V3 p=nacreFoil(std::abs(y),chordAt(x,std::abs(y)),false); p.y=y; return p;}

// The elevons and the drag rudders in the raised tips turn behind the old seam, the flap under the tail behind its own.
// The fixed skin reaches back to that seam. The notch under it is as much deeper as the round noses need.
constexpr float Seam=.88f;
constexpr V2 elevons{4.95f,8.35f},tips{8.46f,9.10f},flaps{.62f,1.58f};
constexpr float split=6.58f;
float flapSeam(float y) {return std::sqrt(1-.84f/(prow(y)-scallop(y)));}
float deeper(float y,float q) {
    const float chord=prow(y)-scallop(y),thick=nacreFoil(y,q).z-nacreFoil(y,q,false).z;
    return q*q-.5f*thick/chord;
}
float hinge(float y) {return deeper(y,Seam);}
float flapHinge(float y) {return deeper(y,flapSeam(y));}

void nacreWing(Geo g,Mat paint,int detail) {
    const Shape n{detail};
    Mat shade=paint;
    shade.color=mixColor(paint.color,indigo.color,.23f);
    shade.rough=.39f;
    Mat leading=paint;
    leading.color=mixColor(paint.color,0xd4edf2,.18f);
    leading.rough=.21f;
    leading.metal=.36f;
    const auto closed=[](float){return 1.f;};
    const auto seam=[](float){return Seam;};
    const auto tail=flapSeam;

    // Five swept, undercut louvers. Carry their sweep back into the upper skin so
    // each lip joins the shoulder at the same span stations as its recess.
    const auto panel=[&](float a,float b,int spans,Mat face,float dip0,float dip1,const auto& rear) {
        const bool whole=rear(a)>=1,outer=a>=4.95f;
        const auto sample=[&](float u,float q) {
            const float s=lerp(a,b,u);
            const float bank=sat((s-1.65f)/3.3f);
            const float skew=4*bank*(1-bank)*.34f*sat((q-.075f)/.30f)*sat((.71f-q)/.335f);
            V3 p=nacreFoil(s+skew,q);
            const float t=sat((q-.075f)/.30f);
            p.z-=lerp(dip0,dip1,u)*4*t*(1-t);
            return p;
        };
        // The chord between two lines that run from the root of the outer wing to its tip, and the cap that ends it there.
        const auto patch=[&](const auto& from,const auto& to,int count,Mat m) {
            const auto at=[&](float u,float v) {
                const float y=lerp(a,b,u),t=sat((y-4.95f)/4.45f);
                return sample(u,lerp(from(y,t*t),to(y,t*t),v));
            };
            skin(g,m,spans,count,at);
            if (b==9.4f) for (int i=0;i<count;++i) g.tri(at(1,(i+1.f)/count),at(1,float(i)/count),tipCenter,nacreRim);
        };
        const auto band=[&](V2 root,V2 tip,int count,Mat m) {
            patch([=](float,float t){return lerp(root.x,tip.x,t);},[=](float,float t){return lerp(root.y,tip.y,t);},count,m);
        };
        const auto rest=[&](V2 from,float to,int count,Mat m) { // Back to the hinge, or to a line ahead of the edge.
            patch([=](float,float t){return lerp(from.x,from.y,t);},[&](float y,float){return std::min(to,rear(y));},count,m);
        };
        if (detail==2) {
            band({0,.075f},{0,.075f},1,leading);
            band({.075f,.375f},{.075f,.51f},1,face);
            if (outer) band({.375f,.426f},{.51f,.80f},1,indigo);
            rest(outer ? V2{.426f,.80f} : V2{.375f,.51f},.985f,1,paint);
            rest({.985f,.985f},1,1,indigo);
        } else {
            band({0,.075f},{0,.075f},n(3,1,1),leading);
            band({.075f,.375f},{.075f,.51f},n(8,outer ? 3 : 2,1),face);
            if (outer) {
                band({.375f,.418f},{.51f,.78f},n(3,1,1),indigo);
                band({.418f,.426f},{.78f,.808f},1,nacreRim);
                band({.426f,.71f},{.808f,.856f},n(5,2,1),paint);
            } else band({.375f,.71f},{.51f,.856f},n(6,2,1),paint);
            rest({.71f,.856f},Seam,n(4,1,1),paint);
            if (whole || rear(a)!=Seam) rest({Seam,Seam},.979f,n(3,1,1),paint);
            if (whole) rest({.979f,.979f},1,1,indigo);
        }
        const auto lower=[&](float u,float v) {
            const float y=lerp(a,b,u);
            return nacreFoil(y,v*rear(y),false);
        };
        const int rows=n(12,3,2);
        skin(g,indigo,spans,rows,lower,true);
        if (b==9.4f) for (int i=0;i<rows;++i) g.tri(lower(1,float(i)/rows),lower(1,(i+1.f)/rows),tipCenter,nacreRim);
        if (whole) skin(g,graphite,spans,1,[&](float u,float v) {
            const float y=lerp(a,b,u);
            return lerp(nacreFoil(y,1,false),nacreFoil(y,1),v);
        },true);
    };
    if (detail==2) {
        for (V2 y : {V2{0,.95f},V2{.95f,1.65f},V2{1.65f,3.2f},V2{3.2f,4.95f},V2{4.95f,6.58f},V2{6.58f,8.35f},V2{8.35f,9.4f}})
            panel(y.x,y.y,1,paint,0,0,closed);
        for (int i=0;i<5;++i) {
            const float y=1.68f+.66f*i;
            skin(g,recess,1,1,[&](float u,float v){return nacreFoil(y+.17f*u+.30f*v,.11f+.24f*v)+Up*.02f;});
        }
        return;
    }
    panel(0,.34f,n(3,1,1),paint,0,0,closed);
    panel(.34f,flaps.x,n(3,1,1),paint,0,0,closed);
    panel(flaps.x,flaps.y,n(7,2,1),paint,0,0,tail);
    panel(flaps.y,1.65f,1,paint,0,0,closed);
    for (int i=0;i<5;++i) {
        const float start=1.65f+.66f*i;
        const float depth=.12f-.009f*i;
        panel(start,start+.10f,1,recess,0,depth,closed);
        panel(start+.10f,start+.16f,1,aqua,depth,.032f,closed);
        panel(start+.16f,start+.20f,1,nacreRim,.032f,0,closed);
        panel(start+.20f,start+.66f,n(4,1,1),paint,0,0,closed);
    }
    panel(4.95f,6.58f,n(8,2,1),paint,0,0,seam);
    panel(6.58f,8.35f,n(8,2,1),paint,0,0,seam);
    panel(8.35f,tips.x,1,paint,0,0,closed);
    panel(tips.x,tips.y,n(5,2,1),paint,0,0,seam);
    panel(tips.y,9.4f,n(4,1,1),paint,0,0,closed);
    g.tri(nacreFoil(9.4f,1,false),nacreFoil(9.4f,1),tipCenter,nacreRim);
    notch(g,wingAt,elevons.x,elevons.y,hinge,n(16,4,1),recess);
    notch(g,wingAt,tips.x,tips.y,hinge,n(5,2,1),recess);
    notch(g,wingAt,flaps.x,flaps.y,flapHinge,n(7,2,1),recess);
}

void nacreSurfaces(Aircraft& plane,Mesh& half,Mat paint,int detail) {
    const Shape n{detail};
    Mat shade=paint;
    shade.color=mixColor(paint.color,indigo.color,.23f);
    shade.rough=.39f;
    const int round=n(6,3,1);
    const float edge=.958f; // The dark trailing edge, .979 of the old skin's quadratic chord.
    struct Leaf {float a,b; Travel travel; int along;};
    for (const Leaf& l : {Leaf{elevons.x+.001f,split-.002f,{.elevator=.30f,.aileron=.24f,.flap=-.36f,.brake=-.20f},n(9,2,1)},
                          Leaf{split+.002f,elevons.y-.001f,{.elevator=.26f,.aileron=.46f,.brake=.38f},n(9,2,1)}}) {
        Geo e=hinged(plane,wingAt,l.a,l.b,hinge,l.travel,l.along,{{edge,shade,indigo,n(4,1,1)},{1,indigo,indigo,1}},graphite,round);
        if (!detail) {
            const auto top=[&](float y,float c){return wingAt(y,c,1);};
            const auto under=[&](float y,float c){return wingAt(y,c,-1);};
            const auto y=[&](float t){return lerp(l.a,l.b,t);};
            groove(e,top,true,{{y(.5f),.826f},{y(.5f),edge-.004f}},.013f);
            groove(e,under,false,{{y(.5f),.826f},{y(.5f),edge-.004f}},.013f);
            outline(e,top,true,{y(.62f),.852f},{y(.88f),.915f},.011f);
            rivets(e,top,true,{y(.03f),.832f},{y(.97f),.832f},40,.0065f,graphite);
            rivets(e,under,false,{y(.03f),.832f},{y(.97f),.832f},40,.0065f,graphite);
            for (int i=0;i<4;++i) { // Static wicks.
                const V3 p=wingAt(y(.56f+.12f*i),1,0);
                e.tube(p+V3{.02f,0,0},p-V3{.16f,0,.004f},.0035f,Dark,4,false);
            }
        }
        mirrorPart(plane);
    }
    Geo r=hinged(plane,wingAt,tips.x+.001f,tips.y-.001f,hinge,{.rudder=.55f,.brake=-.42f},n(6,2,1),{{edge,shade,indigo,n(3,1,1)},{1,nacreRim,nacreRim,1}},graphite,round);
    if (!detail) rivets(r,[](float y,float c){return wingAt(y,c,1);},true,{8.49f,.845f},{9.05f,.845f},10,.0055f,graphite);
    mirrorPart(plane);
    Geo f=hinged(plane,wingAt,flaps.x+.004f,flaps.y-.004f,flapHinge,{.elevator=.16f,.flap=-.50f,.brake=.34f},n(7,2,1),{{.985f,shade,indigo,n(4,1,1)},{1,indigo,indigo,1}},graphite,round);
    if (!detail) rivets(f,[](float y,float c){return wingAt(y,c,1);},true,{.66f,.955f},{1.53f,.955f},16,.0065f,graphite);
    mirrorPart(plane);

    // Two leaves of the back rise into the wind behind the canopy.
    constexpr V2 low{-1.55f,.80f},high{-.55f,1.36f};
    const auto hole=[&](float gap) {
        auto sides=prism(2,{{low.x+gap,low.y+gap},{high.x-gap,low.y+gap},{high.x-gap,high.y-gap},{low.x+gap,high.y-gap}});
        sides.push_back({Up,topAt(high.x,high.y).z-.25f});
        return sides;
    };
    Mesh cover=carve(half,hole(0),Up,painted);
    if (cover.indices.empty()) return;
    bay({half},cover,-Up*.16f,graphite,recess);
    const Mesh lid=detail ? cover : carve(cover,hole(.014f));
    const V3 pivot{high.x,.5f*(low.y+high.y),topAt(high.x,.5f*(low.y+high.y)).z-.02f};
    Geo b=movingPart(plane,pivot,{0,1,0},{.brake=.95f});
    leaf(b,lid,.03f,graphite);
    if (!detail) {
        for (float y : {.92f,1.24f}) {
            const V3 a=topAt(low.x+.14f,y)-Up*.045f,c=topAt(high.x-.10f,y)-Up*.045f;
            b.beam(a,c,.03f,.035f,nacreRim);
        }
        const V3 a=topAt(-1.25f,1.08f)-Up*.05f,c=topAt(-.66f,1.08f)-Up*.10f;
        b.tube(a,lerp(a,c,.55f),.030f,nacreRim,10);
        b.tube(lerp(a,c,.5f),c,.019f,Pale,10);
    }
    mirrorPart(plane);
}

// A pair of swept saddles holds each annulus clear of the wing. Their roots
// follow the airfoil and the heads terminate inside the wall of the duct.
void nacreSaddles(Geo g,Mat paint,int detail) {
    for (float side : {-1.f,1.f}) {
        const auto saddle=[&](float u,float v) {
            const V2 d=dir(Tau*u);
            const float waist=4*v*(1-v);
            const float rootX=side<0 ? .30f : 1.14f;
            const float x=lerp(rootX,-.55f,v)+d.x*(lerp(1.39f,.99f,v)-.13f*waist);
            const float y=outlet.y+side*lerp(1.49f,.86f,v)+d.y*(.9f+.1f*d.x)*(lerp(.25f,.12f,v)-.065f*waist);
            const float offset=.86f*side+d.y*(.9f+.1f*d.x)*.12f;
            const float head=outlet.z-std::sqrt(1.10f*1.10f-offset*offset);
            const float foot=deckAt(rootX+1.39f*d.x,outlet.y+side*1.49f+d.y*(.9f+.1f*d.x)*.25f).z;
            return V3{x,y,lerp(foot-.075f,head,v)};
        };
        const int sides=detail==0 ? 24 : detail==1 ? 10 : 5;
        skin(g,paint,sides,detail==0 ? 6 : detail==1 ? 2 : 1,[&](float u,float v){return saddle(u,(detail==2 ? 1.f : .68f)*v);});
        if (detail<2) skin(g,graphite,sides,detail ? 1 : 2,[&](float u,float v){return saddle(u,.68f+.32f*v);});
    }
}

// The outside of the cowl by its station and the angle from its crown.
V2 jacket(float x,float angle) {
    const float radius=section(x,{{-2.16f,1.105f},{-1.70f,1.18f},{-.12f,1.262f},
        {.72f,1.244f},{1.08f,1.22f}});
    return {x,radius+.024f*std::sin(angle)*smooth(-2.16f,-.9f,x)*smooth(1.08f,.35f,x)};
}
V3 nacreRing(float x,float radius,float angle) {
    return {x,outlet.y+radius*std::sin(angle),outlet.z+radius*std::cos(angle)};
}

// Where the paint of a cowl gives way to the dark ceramic.
float cowlEdge(float angle) {return -1.32f-.60f*std::cos(angle+.36f);}

void nacreDuct(Geo g,Mat paint,int detail) {
    const int sides=detail==0 ? 52 : detail==1 ? 18 : 14;
    const auto shell=[&](Mat m,int rows,const auto& profile,bool inside=false) {
        skin(g,m,rows,sides,[&](float u,float v) {
            const float angle=Tau*v;
            const V2 p=profile(u,angle);
            return nacreRing(p.x,p.y,angle);
        },inside);
    };
    const auto band=[&](Mat m,V2 a,V2 b,bool inside=false) {
        shell(m,1,[&](float u,float){return lerp(a,b,u);},inside);
    };

    // The cowl extends aft over the crown. Its diagonal cut reveals a band
    // of dark ceramic on the underside, then a row of separate nozzle petals.
    const auto cowl=[&](Mat m,float a,float b,int rows) {
        shell(m,rows,[&](float u,float angle) {
            const float cut=cowlEdge(angle);
            const float x=lerp(a<0 ? -2.16f : cut+a,b>1 ? .81f : cut+b,u);
            return jacket(x,angle);
        });
    };
    if (detail==2) { // From afar: the cowl, its lip and the bore.
        cowl(indigo,-1,0,1);
        cowl(paint,0,2,1);
        band(nacreRim,{.81f,1.24f},{1.24f,1.08f});
        band(recess,{outlet.x,.86f},{1.24f,1.08f},true);
        band(graphite,{outlet.x,.88f},{-2.16f,1.105f});
        return;
    }
    cowl(indigo,-1,0,detail ? 2 : 6);
    cowl(nacreRim,0,.05f,1);
    if (!detail) cowl(recess,.05f,.08f,1);
    cowl(paint,detail ? .05f : .08f,2,detail ? 2 : 8);
    const auto collar=[&](float a,float b,Mat m) {
        shell(m,1,[&](float u,float angle){return jacket(lerp(a,b,u),angle);});
    };
    if (!detail) collar(.81f,.845f,recess);
    collar(detail ? .81f : .845f,.91f,nacreRim);
    collar(.91f,1.08f,indigo);

    // Rolled bellmouth, machined inlet and uninterrupted sight line to the exit.
    shell(nacreRim,detail ? 3 : 10,[](float u,float) {
        return V2{1.08f+.18f*std::sin(Pi*u),1.07f+.15f*std::cos(Pi*u)};
    });
    if (detail) {
        band(graphite,{.782f,.84f},{1.08f,.92f},true);
        band(recess,{-2.30f,.80f},{.782f,.84f},true);
        band(graphite,{outlet.x,.86f},{-2.30f,.80f},true);
    } else {
    band(graphite,{.88f,.875f},{1.08f,.92f},true);
    // Cold anodized rings leave the through-duct dark until the engine lights.
    band(steel(0x62bfce,.27f),{.782f,.84f},{.88f,.875f},true);
    band(recess,{.48f,.82f},{.782f,.84f},true);
    band(graphite,{.40f,.82f},{.48f,.82f},true);
    band(recess,{-1.78f,.775f},{.40f,.82f},true);
    band(graphite,{-2.30f,.80f},{-1.78f,.775f},true);
    band(steel(0x4192a5,.32f),{-2.40f,.81f},{-2.30f,.80f},true);
    band(steel(0x50526a),{-2.86f,.85f},{-2.40f,.81f},true);
    band(nacreRim,{outlet.x,.86f},{-2.86f,.85f},true);
    }
    band(nacreRim,{outlet.x,.86f},{outlet.x,.936f});
    band(graphite,{outlet.x,.936f},{-2.84f,.986f});
    band(recess,{-2.84f,.986f},{-2.23f,1.065f});
    band(nacreRim,{-2.23f,1.065f},{-2.16f,1.105f});

    for (int i=0;i<16;++i) {
        const float base=Tau*i/16;
        // Fold the flanks of each petal back into the nozzle. A narrow gap
        // leaves the darker continuous liner visible between neighbouring folds.
        const auto petal=[&](float u,float v) {
            const float t=std::abs(2*v-1);
            const float x=lerp(-2.90f+.09f*t,-2.20f-.06f*t,u);
            const float r=.948f+.115f*u-.032f*t*t+.046f*std::sin(Pi*u);
            return nacreRing(x,r,base+(.95f*v+.025f)*Tau/16+.06f*u);
        };
        skin(g,i%2 ? steel(0x738098,.29f) : steel(0x4d586f,.42f),detail ? 1 : 4,detail ? 2 : 4,petal);
        if (!detail) for (bool intake : {true,false}) {
            // Sweep the vanes through the light at the inlet, leaving the bore open.
            const auto vane=[&](float u,float v) {
                const float x=intake ? lerp(-.52f,.38f,u) : lerp(-2.84f,-2.43f,u);
                const float r=intake ? lerp(.801f,.82f,u) : lerp(.848f,.813f,u);
                const float height=(intake ? .118f : .052f)*std::sin(Pi*v)*std::sin(Pi*u);
                return nacreRing(x,r-height+.004f,base+.31f*u+.124f*v);
            };
            skin(g,graphite,6,2,[&](float u,float v){return vane(u,.48f*v);},true);
            skin(g,nacreRim,6,1,[&](float u,float v){return vane(u,.48f+.17f*v);},true);
            skin(g,enamelBlue,6,2,[&](float u,float v){return vane(u,.65f+.35f*v);},true);
        }
    }
}

void nacreGlass(Geo g,Mat paint,int detail) {
    // The hoop leans aft at the crown and hooks forward at the sill. Both ends
    // of the bead run under the deck, with the gasket following the compound curve.
    const auto bead=[](float station,float v) {
        const float angle=.5f*Pi*v;
        const float spread=std::sin(angle);
        const float x=station+.69f*spread*spread*smooth(-1.2f,1.55f,station)*smooth(5.9f,2.1f,station);
        const float width=section(x,{{-1.2f,.19f},{.3f,.69f},{2.35f,1.095f},{3.55f,1.13f},
            {4.85f,.986f},{5.92f,.68f},{6.65f,.17f}});
        const float crown=section(x,{{-1.2f,3.10f},{0,3.68f},{1.55f,4.39f},{2.63f,4.72f},
            {3.35f,4.80f},{4.3f,4.70f},{5.38f,4.29f},{6.21f,3.72f},{6.65f,3.08f}});
        const float rise=std::max(.018f,crown-deckAt(x,0).z+.075f);
        V3 p=deckAt(x,width*spread);
        p.z+=rise*std::cos(angle)-.075f;
        return p;
    };
    const int steps=detail==0 ? 14 : detail==1 ? 5 : 2;
    if (!detail) {
        // Raise the seat plinth above the blended wing and roll it down to the sill.
        const float seat=pilotEye(skyport::Craft::Nacre).z-.52f;
        const auto deck=[&](float x,float v) {
            const V3 roof=bead(x,.89f*v);
            V3 p=deckAt(roof.x,roof.y);
            const float rise=smooth(1.35f,2.7f,p.x)*smooth(5.77f,4.35f,p.x)*(1-v*v*v*v);
            p.z=std::min(roof.z-.012f,lerp(p.z+.028f,seat,rise));
            return p;
        };
        skin(g,recess,32,10,[&](float u,float v){return deck(lerp(-.18f,5.97f,u),v);});
        constexpr float strip[]{.20f,.28f,.30f,.52f};
        for (int i=0;i<3;++i) {
            const Mat finish=i==0 ? graphite : i==1 ? aqua : indigo;
            skin(g,finish,18,3,[&](float u,float v) {
                const float t=lerp(strip[i],strip[i+1],v);
                return deck(2.16f+2.37f*u,t)+Up*((.133f-.17f*t)*std::sin(Pi*u));
            });
        }
        // The long shelf behind the seat: oxygen, a strapped bag and the frames that carry the glass.
        for (float x : {.25f,.80f,1.35f}) {
            const V3 a=deck(x,0);
            g.tube(a+V3{0,0,.09f},a+V3{0,.20f,.085f},.085f,x>1 ? Mat{0xd2901c,.45f} : Mat{0xc9d3d6,.35f},16);
            g.ellipsoid(a+V3{0,.20f,.085f},{.085f,.06f,.085f},Alloy,14,7);
            g.box(a+V3{0,.10f,.10f},{.035f,.035f,.19f},Dark);
        }
        g.box(deck(1.92f,0)+Up*.13f,{.44f,.50f,.24f},Mat{0x4a5560,.85f},.86f);
        g.box(deck(1.92f,0)+Up*.13f,{.05f,.52f,.26f},Mat{0xd2901c,.7f},.86f);
        for (float x : {-.05f,.55f,1.10f}) for (int k=0;k<5;++k) g.beam(deck(x,.34f+.13f*k)+Up*.012f,deck(x,.47f+.13f*k)+Up*.012f,.05f,.035f,graphite);
    }
    if (!detail) {
        // The frames from the seat.
        const auto within=[&](float x,float v){const V3 p=bead(x,v); return V3{p.x,std::max(0.f,p.y-.012f),p.z-.012f};};
        for (V2 x : {V2{-1.0f,-.18f},V2{1.42f,1.61f},V2{5.97f,6.5f}}) skin(g,graphite,4,14,[&](float u,float v){return within(lerp(x.x,x.y,u),.84f*v);},true);
        skin(g,graphite,36,2,[&](float u,float v){return within(lerp(-.9f,6.4f,u),.835f+.12f*v);},true);
    }
    const auto pane=[&](float start,float end,int rows,Mat m) {
        if (detail==2) {
            skin(g,m,rows,steps,[&](float u,float v){return bead(lerp(start,end,u),v);});
            return;
        }
        const auto line=[&](float a,float b,int spans,Mat finish) {
            skin(g,finish,rows,spans,[&](float u,float v){return bead(lerp(start,end,u),lerp(a,b,v));});
        };
        line(0,.835f,steps,m);
        line(.835f,.867f,1,recess);
        line(.867f,.904f,1,nacreRim);
        line(.904f,1,detail ? 1 : 2,indigo);
    };
    if (detail==2) {
        pane(-1.2f,-.2f,1,paint);
        pane(-.2f,5.97f,3,glass(0x0c2836,.38f));
        pane(5.97f,6.65f,1,indigo);
        return;
    }
    if (detail) {
        pane(-1.2f,-.18f,2,paint);
        pane(-.18f,1.42f,3,glass(0x10243b,.47f));
        pane(1.42f,1.61f,1,paint);
        pane(1.61f,5.97f,6,glass(0x0c2836,.38f));
        pane(5.97f,6.06f,1,nacreRim);
        pane(6.06f,6.65f,2,indigo);
        return;
    }
    pane(-1.2f,-.25f,steps/2,paint);
    pane(-.25f,-.18f,1,nacreRim);
    Mat glazing=clear(92);
    glazing.color=0x0c2836;
    pane(-.18f,1.42f,steps,glazing);
    pane(1.42f,1.47f,1,graphite);
    pane(1.47f,1.57f,1,paint);
    pane(1.57f,1.61f,1,nacreRim);
    pane(1.61f,5.97f,2*steps,glazing);
    pane(5.97f,6.06f,1,nacreRim);
    pane(6.06f,6.65f,steps/2,indigo);
}

void nacreTrim(Geo g,int detail) {
    const Shape n{detail};
    // Dorsal heat exchanger. The central ridge tapers into the aft point.
    const auto spine=[](float u,float v) {
        const float x=lerp(-4.31f,.64f,u);
        const float width=section(u,{{0,.11f},{.38f,.49f},{.77f,.68f},{1,.48f}});
        V3 p=deckAt(x,width*v);
        p.z+=(.18f-.12f*v*v)*std::sin(Pi*u)-.048f*v*v-.024f;
        return p;
    };
    skin(g,indigo,n(24,8,3),n(6,3,1),spine);
    if (detail==2) return;
    for (int i=0;i<7;++i) {
        const float row=.25f+.062f*i;
        const auto slat=[&](float a,float b,Mat m,float lift) {
            skin(g,m,1,n(5,2,1),[&](float u,float v) {
                const float s=row+lerp(a,b,u)+.033f*v;
                return spine(s,.18f+.50f*v)+Up*(.009f+lift*(1-u));
            });
        };
        slat(0,.032f,recess,0);
        slat(.032f,.039f,nacreRim,0);
        if (!detail) slat(.012f,.032f,graphite,.035f);
    }
    // Hinge shoes just ahead of the joints.
    for (float y : {5.23f,6.31f,6.85f,8.04f}) {
        const V3 p=nacreFoil(y,.883f)+V3{.17f,0,0};
        g.ellipsoid(p,{.19f,.058f,.053f},graphite,n(12,6,3),n(6,3,2));
    }
    if (detail) return;
    for (int i=0;i<3;++i) {
        skin(g,i==0 ? enamelBlue : nacreRim,2,5,[&](float u,float v) {
            const float y=5.40f+.12f*i+.068f*u+.21f*v;
            return nacreFoil(y,.62f+(.17f-.032f*i)*v)+Up*.012f;
        });
    }
}

// Panel joints, fasteners and access covers, seen from a few metres.
void nacrePanels(Geo g,Mat paint) {
    const Mat line=tone(paint,.55f,.2f),head=tone(paint,.72f);
    const auto cowl=[](float x,float angle){const V2 p=jacket(x,angle); return nacreRing(p.x,p.y,angle);};
    groove(g,topAt,false,{{6.72f,.02f},{6.45f,.80f},{5.75f,1.62f}},.012f,line);
    groove(g,topAt,false,{{4.4f,1.36f},{4.1f,1.75f},{4.0f,2.6f}},.012f,line);
    groove(g,topAt,false,{{2.0f,1.40f},{1.9f,1.62f}},.012f,line);
    groove(g,topAt,false,{{-.42f,.80f},{-.42f,1.45f}},.012f,line);
    groove(g,topAt,false,{{-1.72f,.60f},{-1.72f,1.45f}},.012f,line);
    for (float y : {5.0f,6.58f,8.30f}) groove(g,topAt,false,{{nacreFoil(y,.45f+.22f*sat((y-4.95f)/3.4f)).x,y},{nacreFoil(y,.87f).x,y}},.012f,line);
    rivets(g,topAt,false,{6.66f,.04f},{6.40f,.78f},18,.0065f,head);
    rivets(g,topAt,false,{-.48f,.82f},{-.48f,1.44f},16,.0065f,head);
    outline(g,topAt,false,{4.95f,1.35f},{4.45f,1.75f},.012f,line);
    outline(g,topAt,false,{1.35f,5.00f},{.65f,5.45f},.012f,line);
    rivets(g,topAt,false,{1.30f,5.06f},{.70f,5.06f},14,.0065f,head);
    rivets(g,topAt,false,{1.30f,5.39f},{.70f,5.39f},14,.0065f,head);
    for (float y : {5.02f,6.56f,6.62f,8.27f}) {
        const float a=nacreFoil(y,.86f).x,b=nacreFoil(y,.86f).x+1.1f*(1-.12f*(y-5));
        rivets(g,topAt,false,{a,y+.03f},{b,y+.03f},20,.006f,head);
    }
    // A long oval of seams around the wing box, then the belly.
    for (float y : {2.3f,3.9f,5.6f,7.3f}) groove(g,bellyAt,true,{{prow(y)-.5f,y},{lerp(prow(y),scallop(y),.74f),y}},.013f,Ink);
    for (float q : {.42f,.72f}) groove(g,[=](float y,float c){return nacreFoil(y,c,false);},false,{{1.75f,q},{4.0f,q},{8.3f,q}},.013f,Ink);
    for (float x : {5.75f,-1.6f}) groove(g,bellyAt,true,{{x,.02f},{x,.90f}},.013f,Ink);
    outline(g,bellyAt,true,{4.0f,.72f},{3.1f,1.22f},.012f,Ink);
    outline(g,bellyAt,true,{-1.75f,.30f},{-2.55f,.75f},.012f,Ink);
    // Around the wheel doors.
    groove(g,bellyAt,true,{{5.23f,0},{5.23f,.35f},{2.81f,.35f},{2.81f,0}},.018f,Ink);
    outline(g,bellyAt,true,{2.35f,.94f},{-.54f,1.66f},.018f,Ink);
    rivets(g,bellyAt,true,{5.68f,.04f},{5.68f,.90f},12,.0065f,graphite);
    // Under the keel: two blade aerials, a drain and the approach lamps.
    for (float x : {2.35f,-2.7f}) {
        const V3 p=bellyAt(x,.02f);
        faired(g,p+Up*.03f,p+V3{-.12f,0,-.17f},.17f,.024f,graphite);
    }
    faired(g,bellyAt(-1.9f,1.0f)+Up*.03f,bellyAt(-1.9f,1.0f)+V3{-.06f,0,-.11f},.07f,.016f,nacreRim);
    airwork::pane(g,bellyAt,true,{5.55f,.52f},{.13f,.10f},lit(0xf4f7ff,1.6f),16,.014f);
    // Cowl doors with latches, an oil cover and a small scoop.
    for (float x : {.40f,-.62f}) groove(g,cowl,false,{{x,-2.35f},{x,0},{x,2.35f}},.012f,line);
    for (float a : {-2.35f,2.35f}) groove(g,cowl,false,{{.40f,a},{-.62f,a}},.012f,line);
    groove(g,cowl,false,{{.40f,0},{-.62f,0}},.012f,line);
    rivets(g,cowl,false,{.46f,-2.3f},{.46f,2.3f},40,.0065f,head);
    rivets(g,cowl,false,{-.68f,-1.2f},{-.68f,1.2f},22,.0065f,head);
    outline(g,cowl,false,{.18f,.62f},{-.14f,.88f},.011f,line);
    outline(g,cowl,false,{.18f,-.88f},{-.14f,-.62f},.011f,line);
    for (float a : {-.07f,.07f}) for (float x : {.28f,-.11f,-.50f}) {
        const V3 p=cowl(x,a),out=unit(p-V3{p.x,outlet.y,outlet.z});
        g.beam(p-out*.004f+V3{.035f,0,0},p-out*.004f-V3{.035f,0,0},.05f,.018f,nacreRim);
    }
    // Landing lamps in the leading edge, formation strips, two probes and a red beacon either side of the keel.
    for (float y : {.62f,.86f}) airwork::pane(g,[](float yy,float q){return nacreFoil(yy,q);},false,{y,.055f},{.085f,.030f},lit(0xf4f7ff,1.8f),14,.014f);
    overlay(g,lit(0xb7e08c,.8f),topAt,false,{-.05f,1.44f},{.55f,1.50f},4,1,.012f);
    overlay(g,lit(0xb7e08c,.8f),[](float y,float q){return nacreFoil(y,q);},false,{8.62f,.61f},{8.86f,.645f},4,2,.012f);
    for (float y : {.30f,.42f}) {
        const V3 p=nacreFoil(y,.20f,false);
        g.beam(p+Up*.02f,p-Up*.09f,.05f,.016f,nacreRim); g.cone(p+V3{-.03f,0,-.09f},p+V3{.20f,0,-.10f},.014f,.006f,nacreRim,10);
    }
}

// Levered legs. The main ones fold forward, so their braces stand ahead of them and lift into the bay.
void nacreLegs(Aircraft& plane,int detail) {
    constexpr Mat white{0xc3cdd1,.40f,.22f},chrome=steel(0xdde4e5,.14f);
    const Shape n{detail};
    for (float side : {0.f,-1.f,1.f}) {
        const bool nose=side==0;
        const V3 pivot=nose ? NacreFit.lamp : V3{NacreFit.main.x,side*NacreFit.main.y,NacreFit.main.z};
        const float r=nose ? NacreFit.noseRadius : NacreFit.mainRadius,ahead=nose ? -1.f : 1.f,in=nose ? 1.f : -side;
        auto& leg=plane.legs.emplace_back(Aircraft::Leg{pivot,ahead*.5f*Pi,{}});
        Geo g{leg.mesh};
        const V3 hub{0,0,r-pivot.z},axle=hub+V3{0,in*.58f*r,0};
        const auto post=[&](float t){return V3{0,in*.58f*r,hub.z*t};};
        const int round=n(14,7,4);
        tire(g,hub,r,.60f*r,detail);
        g.tube(hub,axle+V3{0,in*.12f*r,0},.17f*r,Alloy,round);
        if (detail==2) {g.tube(post(0),axle,.20f*r,white,round,false); continue;}
        g.tube(post(-.10f),post(.60f),.235f*r,white,round);
        g.tube(post(.58f),post(1),.165f*r,chrome,round,false);
        g.tube({0,-in*.30f*r,.02f},{0,in*1.15f*r,.02f},.18f*r,Alloy,n(12,6,4));
        // The brace and its lock, and the scissors that keep the wheel straight.
        const V3 high{ahead*.30f*pivot.z,in*.58f*r,.05f},low=post(.44f),bend=lerp(high,low,.5f);
        g.tube(high,bend,.095f*r,white,n(10,5,4));
        g.tube(bend,low,.080f*r,chrome,n(10,5,4));
        const V3 knee=post(.76f)+V3{-ahead*.52f*r,0,0};
        g.beam(post(.60f),knee,.20f*r,.06f*r,white);
        g.beam(knee,post(.95f),.20f*r,.06f*r,white);
        if (detail) continue;
        for (float t : {.10f,.34f,.585f}) g.tube(post(t-.012f),post(t+.012f),.275f*r,Dark,14);
        g.tube(post(.93f),post(1.09f),.235f*r,white,14);
        for (int k=0;k<8;++k) { // Lightening holes around the hub.
            const V2 d=dir(Tau*k/8)*(.36f*r);
            const V3 p=hub+V3{d.x,-in*.302f*r,d.y};
            g.cone(p,p-V3{0,in*.004f,0},.075f*r,.068f*r,Dark,8);
        }
        g.tube(bend-V3{0,.13f*r,0},bend+V3{0,.13f*r,0},.13f*r,Alloy,10);
        g.tube(knee-V3{0,.13f*r,0},knee+V3{0,.13f*r,0},.09f*r,Alloy,10);
        for (float w : {-.10f,.10f}) { // Brake lines, clipped to the post.
            const V3 off{-ahead*.25f*r,w*r,0};
            g.tube(post(.02f)+off,post(.58f)+off,.028f*r,Dark,6,false);
            g.tube(post(.58f)+off,post(.97f)+off*.8f,.028f*r,steel(0xb98a4a,.3f),6,false);
        }
        g.box(post(.22f)+V3{ahead*.25f*r,0,0},{.06f*r,.24f*r,.16f},Mat{0xd2901c,.5f});
        if (!nose) continue;
        g.tube({.09f,in*.58f*r,-.30f},{.20f,in*.58f*r,-.30f},.085f,Dark,16);
        g.tube({.20f,in*.58f*r,-.30f},{.206f,in*.58f*r,-.30f},.073f,lit(0xfff6de,3),16);
    }
}

// Paint patterns, by the metres inside them. The rest of a scheme is what refinish() made of the trims.
bool onCowl(V3 p) {return std::abs(len(V2{std::abs(p.y)-outlet.y,p.z-outlet.z})-1.19f)<.13f && p.x<1.05f;}
float oval(V2 p,V2 at,V2 half,float turn) {
    const V2 d=p-at,c=dir(turn),q{(d.x*c.x+d.y*c.y)/half.x,(d.y*c.x-d.x*c.y)/half.y};
    return (1-len(q))*half.y;
}
void nacreScheme(Aircraft& plane,Mat paint,int livery,int detail) {
    if (livery==0) return;
    const float grain=detail==0 ? livery==4 ? 1.7f : .7f : detail==1 ? livery==4 ? 6.f : 4.f : 60.f;
    const auto lay=[&](RGB color,const auto& field,float rough=.30f){dye(plane,Mat{color,rough,.16f,0,Surface::Paint},field,grain,paint.color);};
    const auto flat=[&](RGB color,const auto& field,bool sharp=false){dye(plane,Mat{color,.30f,.10f,0,Surface::Paint},field,sharp && detail ? 1.f : grain);};
    if (livery==1) { // The orca: black above, white below, an eye patch beside the canopy and a gray saddle behind it.
        constexpr RGB white=0xeef0ee;
        flat(white,[](V3 p,V3 n) {
            if (n.z>-.12f || onCowl(p)) return -1.f;
            const float y=std::abs(p.y);
            const float keel=section(p.x,{{-4.4f,.10f},{-2.8f,.45f},{-1.2f,1.9f},{.2f,2.5f},{1.6f,1.35f},{3.4f,1.15f},{5.0f,1.9f},{6.4f,1.5f},{7.4f,.5f}})-y;
            const float palm=oval({p.x,y},{.55f,6.1f},{1.9f,.95f},2.15f);
            return std::max(keel,palm);
        });
        if (detail==2) return;
        flat(white,[](V3 p,V3 n){return n.z>.1f && !onCowl(p) ? oval({p.x,std::abs(p.y)},{3.72f,1.98f},{.98f,.33f},2.85f) : -1.f;},true);
        lay(0x747b82,[](V3 p,V3 n) {
            if (n.z<.1f || onCowl(p) || p.z>4.1f) return -1.f;
            const float y=std::abs(p.y);
            return std::min(oval({p.x,y},{-.9f,1.15f},{1.75f,1.05f},2.5f),.35f+y-.0f*p.x);
        });
        flat(white,[](V3 p,V3){return onCowl(p) ? 2.62f-p.z+.18f*p.x : -1.f;});
    } else if (livery==2) { // The whale shark: a pale belly under slate teal. Its spots and lines are decals.
        flat(0xd9e2d6,[](V3 p,V3 n){return onCowl(p) ? -1.f : -1.5f*(n.z+.22f);});
    } else if (livery==3) { // The coast rescue: white, with broad bands across cowls and wings.
        constexpr RGB orange=0xe2451b,navy=0x1b2a49,yellow=0xf4c21d;
        const auto across=[](float from,float to){return [=](V3 p,V3 n){return onCowl(p) || n.z<-.25f ? Nowhere : span(std::abs(p.y)+.30f*p.x,from,to);};};
        flat(orange,across(5.55f,6.95f));
        if (detail<2) flat(navy,across(7.10f,7.28f));
        flat(yellow,[](V3 p,V3){return std::abs(p.y)-8.42f;});
        if (detail<2) flat(orange,[](V3 p,V3){return onCowl(p) ? span(p.x,-.10f,.60f) : Nowhere;},true);
        if (!detail) flat(navy,[](V3 p,V3){return onCowl(p) ? span(p.x,-.26f,-.18f) : Nowhere;});
    } else { // The koi: ivory with drifting patches of vermilion and black, different on either side.
        // Cut finer than the patches, or the narrow strips below the gills would each take one color.
        dye(plane,Mat{0xf0e7d3,.30f,.10f,0,Surface::Paint},[](V3 p,V3 n){return onCowl(p) ? -1.f : -1.5f*(n.z+.2f);},detail ? grain : .8f);
        const auto drift=[](float size,float sx,float sy,float level){return [=](V3 p,V3 n) {
            const float x=p.x/size+sx+.45f*p.z,y=p.y/size+sy;
            // Between the rings of a cowl, or above the belly line.
            const float inside=onCowl(p) || onCowl(p-V3{.1f,0,0}) ? std::min(.83f-p.x,p.x-.03f-cowlEdge(std::atan2(std::abs(p.y)-outlet.y,p.z-outlet.z))) : 1.5f*(n.z+.2f);
            return Both{inside,size*.42f*(std::sin(x+1.1f*std::sin(.8f*y+sx))+std::sin(1.15f*y-.55f*x+sy)+.4f*std::sin(2.1f*x+1.7f*y)-level)};
        };};
        flat(0xd63a17,drift(1.35f,.4f,1.2f,.38f));
        flat(0x17171b,drift(1.05f,2.9f,4.4f,1.02f));
    }
}

struct Look {std::string_view number,house; Mat ink; Mat trim,rim; Mat glow;};
constexpr std::array<Look,LiveryCount> Looks{{
    {"NC 21","NACRE",{0x222650,.4f},indigo,nacreRim,aqua},
    {"ORCA 9","NIGHT TIDE",{0xeef0ee,.4f},lacquer(0x08090c),steel(0x59626b,.3f),lit(0xe6f6ff,1.5f)},
    {"RT 44","REEF SURVEY",{0xe6efe2,.4f},lacquer(0x15323d),nacreRim,lit(0x7dffd6,1.5f)},
    {"RESCUE 7","HARBOR RESCUE",{0x1b2a49,.4f},lacquer(0xd8421c),steel(0xd4dadd,.24f),lit(0xffd27a,1.6f)},
    {"KOI 3","LANTERN POND",{0x17171b,.4f},lacquer(0x1b1a1e),steel(0xd9ae5f,.26f),lit(0xff6a3a,1.6f)}
}};

// The spots and lines of a whale shark, laid on the finished skin.
void nacreSpots(Geo g,int detail) {
    const Mat pale{0xdfe9df,.34f,.1f};
    const int sides=detail ? 5 : 8;
    const auto disc=[&](const auto& at,float x,float y,float r) {
        const V3 mid=at(x,y);
        const V3 a=at(x+.05f,y)-mid,b=at(x,y+.05f)-mid,n=unit(cross(a,b)),out=n.z<0 ? -n : n;
        const float lean=.05f/len(b); // Round on the slopes too.
        const auto rim=[&](int i){const V2 d=dir(Tau*i/sides)*r; return at(x+d.x,y+d.y*lean)+out*.012f;};
        for (int i=0;i<sides;++i) g.tri(mid+out*.014f,rim(n.z<0 ? i+1 : i),rim(n.z<0 ? i : i+1),pale);
    };
    for (int row=0;row<16;++row) for (int k=0;k<24;++k) {
        const float y=.32f+.52f*row,x=6.6f-.56f*k-(row%2)*.28f;
        const float wide=.066f+.030f*float((row*7+k*5)%4),fore=prow(y),aft=scallop(y);
        const float q=chordAt(x,y);
        if (x>fore-.35f || x<aft+.3f || (y>4.8f && q>.86f) || (y>4.7f && std::abs(q-lerp(.40f,.66f,sq((y-4.95f)/3.4f)))<.07f)) continue;
        if (y>1.5f && y<5.f && q<.41f) continue; // The gills.
        if (y<1.45f && x>-1.75f && x<6.5f) continue; // Canopy, brakes.
        if (y<1.65f && x<-1.45f) continue; // Spine and flap.
        if (y>1.3f && y<5.0f && x<1.75f && x>-1.6f) continue; // Under the cowls.
        for (float side : {-1.f,1.f}) disc([&](float a,float b){return topAt(a,side*b);},x,y,wide);
    }
}
void nacreLettering(Aircraft& plane,int livery,int detail) {
    if (detail==2) return;
    const Look& look=Looks[std::size_t(livery)];
    const Mat red{0xd23a20,.5f};
    Geo g{plane.body};
    for (float side : {-1.f,1.f}) {
        // Read from behind, across the wing ahead of the elevons.
        const float size=livery==3 ? .50f : .42f,step=.60f*size;
        const auto wing=[&](float a,float b){const float y=6.30f*side+a; return topAt(.95f-.95f*(std::abs(y)-5.4f)+b,y);};
        script(g,wing,true,{0,0},{step,0},{0,size},look.number,look.ink,detail ? 2 : 4,.014f);
        if (detail) continue;
        const auto cowl=[&](float a,float x){const float t=1.62f+a; const V2 r=jacket(x,t); V3 p=nacreRing(r.x,r.y,t); p.y*=side; return p;};
        // On the outside of the cowl, read from the side.
        const auto flank=[&](float a,float b){return cowl(-b,a);};
        script(g,flank,side>0,{-.08f,.16f},{side*.105f,0},{0,.13f},look.house,livery==1 ? Mat{0x9aa3aa,.4f} : look.ink,2,.014f);
        script(g,flank,side>0,{.50f,-.20f},{side*.040f,0},{0,.055f},"ION INTAKE",red,2,.012f);
        script(g,[&](float a,float b){return topAt(b,a);},true,{side*1.72f,-1.95f},{.05f,0},{0,.075f},"NO STEP",look.ink,2,.014f);
        script(g,[&](float a,float b){return topAt(b,a);},true,{side*1.55f,3.05f},{.036f,0},{0,.06f},"RESCUE",Mat{0xd2901c,.5f},2,.014f);
    }
}

} // namespace

void nacre(Aircraft& plane,Mat paint,int livery,int detail) {
    const Look& look=Looks[std::size_t(livery)];
    Mesh half;
    Geo body{half};
    nacreWing(body,paint,detail);
    if (detail<2) {
        if (!detail) groove(body,bellyAt,true,{{5.22f,.005f},{2.82f,.005f}},.009f,Ink); // Goes with the door.
        wheelBay(plane,half,{2.82f,0},{5.22f,.34f},1.95f,.92f,Primer);
        wheelBay(plane,half,{-.53f,.95f},{2.34f,1.65f},2.15f,.74f,Primer);
        nacreSurfaces(plane,half,paint,detail);
    }
    nacreSaddles(body,paint,detail);
    nacreDuct(body,paint,detail);
    nacreGlass(body,paint,detail);
    nacreTrim(body,detail);
    if (!detail) {
        nacrePanels(body,paint);
        plumbing(body,{2.82f,0,1.25f},{5.22f,.34f,2.10f});
        plumbing(body,{.30f,.95f,1.62f},{2.34f,1.65f,2.16f});
    }
    mirrorBody({plane.body},half);
    if (livery) {
        refinish(plane,indigo.color,look.trim);
        refinish(plane,nacreRim.color,look.rim);
        refinish(plane,aqua.color,look.glow);
    }
    nacreScheme(plane,paint,livery,detail);
    if (livery==2 && detail<2) nacreSpots({plane.body},detail);
    nacreLettering(plane,livery,detail);
    nacreLegs(plane,detail);
    if (!detail) {
        flightDeck({plane.body,pose(NacreFit.eye,0)},look.glow.color,.44f);
        for (float side : {-1.f,1.f}) Geo{plane.body}.tube({4.11f,side*.38f,4.43f},{4.09f,side*.40f,4.66f},.009f,Dark,6); // The mirrors hang from the glass.
    }
    const Shape n{detail};
    for (float side : {-1.f,1.f}) {
        const V3 lens{-5.12f,side*9.34f,3.96f};
        const int sides=n(16,6,3);
        if (detail<2) Geo{plane.body}.ellipsoid(lens-Up*.037f,{.215f,.06f,.098f},graphite,sides,sides/2);
        Geo{plane.body}.ellipsoid(lens,{.186f,.059f,.081f},lit(side>0 ? 0x43ffbc : 0xff3346,2.1f),sides,n(8,3,2));
    }
}

constinit const Fittings NacreFit{{4.70f,0,1.72f},{{{-2.95f,3.20f,3.49f}}},.86f,{-5.12f,9.34f,3.96f},{-4.3f,0,2.4f},
    {3.55f,0,4.40f},{0,1.30f,1.88f},.27f,.36f,.86f,0xa2d9ed,0x35edff,nacre,{3.66f,6.58f,2.27f},
    {},{},{0x16181d,0x2f6577,0xf2f2ec,0xf4ecda}};

} // namespace night

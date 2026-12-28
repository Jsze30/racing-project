#include "NSAirwork.h"

namespace night {
namespace {
using skyport::Craft;
using skyport::Kind;
using namespace airwork;

constexpr Mat Carbon{0x212733,.36f,.38f},Seal=rubber(0x10151c),Titanium=steel(0x69727b),Copper=steel(0xce733e);
constexpr Mat Optic=glass(0x16374d),Running=lit(0xff422b,2.6f);
constexpr V3 Forward{1,0,0},Across{0,1,0};
constexpr float Sides[]{-1,1};

// The eye is the outer face of the lens. Tip lights live on fixed motor bells or duct lips.
constexpr float lensRadius(Craft craft) {
    if (craft==Craft::Avata2 || craft==Craft::Mavic3Pro) return .066f;
    if (craft==Craft::Inspire3 || craft==Craft::FlyCart30) return .054f;
    if (craft==Craft::DJIFPV) return .073f;
    const Kind kind=skyport::airframe(craft).kind;
    return kind==Kind::Hauler ? .091f : kind==Kind::Scout ? .103f : .048f;
}
// Drone IDs straddle the helicopters. Keep fittings dense and independent of the wire order.
constexpr auto DroneSlots=[] {
    std::array<int,std::size_t(Craft::Count)> slots{};
    int next=0;
    for (Craft craft : skyport::Fleet) if (skyport::drone(craft)) slots[std::size_t(craft)]=next++;
    return slots;
}();
constexpr auto Drones=[] {
    std::array<Fittings,skyport::familySize(skyport::Family::Drone)> fleet{};
    const auto fit=[&](Craft craft,V3 eye,V3 tip,V3 tail,RGB paint,std::array<RGB,4> coats) {
        auto& f=fleet[DroneSlots[std::size_t(craft)]];
        f.eye=eye;
        const float r=lensRadius(craft);
        f.lamp=eye+V3{-.53f,0,-1.30f}*r;
        f.muzzle=eye+V3{.25f,1.48f,-.28f}*r;
        f.tip=tip;
        f.tail=tail;
        f.paint=paint;
        f.coats=coats;
        f.crew=false;
    };
    fit(Craft::Redshift,{.78f,0,.19f},{.71f,.57f,.20f},{-.62f,0,.195f},0xef3527,{0x193047,0xffefcc,0x6751c6,0x11c2b5});
    fit(Craft::Razorfish,{.71f,0,.20f},{.50f,.82f,.20f},{-.65f,0,.23f},0x15b7ce,{0x2e2544,0xe6e8eb,0xb82042,0xb2d831});
    fit(Craft::Helior,{.38f,0,.15f},{.80f,.58f,.28f},{-1.382f,0,.16f},0xeae6d7,{0x183536,0xffa124,0x2759be,0xd82568});
    fit(Craft::Crossbolt,{.86f,0,.19f},{.71f,.67f,.19f},{-.80f,0,.20f},0xfbb521,{0x262842,0xd6e8ed,0xc42b30,0x56d183});
    fit(Craft::Firetail,{.73f,0,.22f},{.55f,.80f,.22f},{-.48f,0,.22f},0xee5a2b,{0x332039,0xe6e7da,0x396ab9,0x87dfc0});
    fit(Craft::Ionwing,{.93f,0,.23f},{.04f,1.07f,.26f},{-.82f,0,.25f},0x734edc,{0x13232d,0xd4dce3,0xa42049,0xe5b447});
    fit(Craft::Kickflip,{.38f,0,.20f},{.41f,.46f,.21f},{-.34f,0,.18f},0xc1ee32,{0x2a2e40,0xf1ede1,0xd42679,0x14bba7});
    fit(Craft::Pinwheel,{.35f,0,.21f},{.4f,.78f,.25f},{-.34f,0,.20f},0xe43b77,{0x172a44,0xf3dfb9,0x7048c7,0x51cdaa});
    fit(Craft::Sidewinder,{.56f,0,.20f},{0,.179f,.203f},{-.55f,0,.22f},0xf37222,{0x193934,0xf6efd8,0x902f7b,0x74d7e4});
    fit(Craft::Tumbler,{.49f,0,.23f},{.5f,.63f,.22f},{-.45f,0,.24f},0x1785d2,{0x342441,0xe5ebeb,0xc93326,0xc7df29});
    fit(Craft::Spinel,{.37f,0,.235f},{0,1.07f,.31f},{-.36f,0,.24f},0x983bb6,{0x202936,0xe2e3d8,0xf15b31,0x27baad});
    fit(Craft::Jackknife,{.58f,0,.225f},{.50f,.82f,.22f},{-.57f,0,.22f},0x24cb97,{0x1d2342,0xdee9e2,0xc02849,0xf5cd39});
    fit(Craft::Glasswing,{.73f,0,.34f},{.66f,.99f,.47f},{-.71f,0,.45f},0xecebdc,{0x152433,0xe49928,0xa74454,0x278e8a});
    fit(Craft::Aperture,{.55f,0,.32f},{0,1.10f,.68f},{-.55f,0,.65f},0x384659,{0x412738,0xdee6df,0xd8512b,0x578c76});
    fit(Craft::Nightjar,{.91f,0,.40f},{.69f,1.35f,.44f},{-.9f,0,.45f},0x243951,{0x3c2949,0xe2e5e6,0xb42039,0xd2a655});
    fit(Craft::Periscope,{.57f,0,.435f},{.59f,1.06f,.575f},{-.50f,0,.43f},0xe8ad32,{0x282f37,0xe4ebea,0x3953a4,0x37bb98});
    fit(Craft::Farsight,{1.12f,0,.45f},{0,1.035f,.59f},{-.99f,0,.52f},0x409b9d,{0x21283c,0xe9e1d0,0xd93826,0xc5d865});
    fit(Craft::Echolot,{.74f,0,.36f},{.61f,1.33f,.68f},{-1.466f,0,.578f},0x3358b2,{0x2e2639,0xeddfc7,0xad2756,0x40c790});
    fit(Craft::Portage,{.81f,0,.80f},{.8f,1.47f,.96f},{-.74f,0,.82f},0xff6326,{0x21393e,0xe8e7df,0x4146a7,0xfece49});
    fit(Craft::Trestle,{1.55f,0,1.16f},{1.72f,1.45f,1.22f},{-1.50f,0,1.16f},0xf6ba36,{0x2e3a48,0xdce6e2,0xb52c29,0x397c9e});
    fit(Craft::Windlass,{.87f,0,1.14f},{0,1.52f,1.19f},{-.76f,0,1.16f},0xd93e2b,{0x332b38,0xe4d9c1,0x4356ae,0x529e8b});
    fit(Craft::Cistern,{1.33f,0,1.03f},{.55f,1.76f,1.12f},{-1.29f,0,1.06f},0x29a78d,{0x222d38,0xf0e6da,0xab203e,0xebb024});
    fit(Craft::Boxcar,{1.48f,0,1.01f},{0,1.2f,1.06f},{-1.46f,0,1.01f},0x356cb0,{0x30313c,0xe2e6da,0xc33e24,0xb4c843});
    fit(Craft::Mammoth,{1.18f,0,1.32f},{.745f,1.91f,1.40f},{-1.13f,0,1.33f},0xe48c27,{0x22323c,0xc3cec8,0x932c34,0x3d9388});
    fit(Craft::Avata2,{.646f,0,.318f},{.332f,.761f,.17f},{-.607f,0,.306f},0x646c71,{0x19243a,0xe5e5df,0xa52832,0x48bab4});
    fit(Craft::Mavic3Pro,{.497f,0,.152f},{.574f,.717f,.158f},{-.499f,0,.265f},0x929798,{0x20252d,0xe7e4da,0x2f6176,0xd3a454});
    fit(Craft::Inspire3,{.824f,0,.819f},{.812f,.956f,.483f},{-.819f,0,.798f},0x555c61,{0x192734,0xf2efe8,0x902731,0x508574});
    fit(Craft::DJIFPV,{.486f,0,.378f},{.496f,.64f,.242f},{-.50f,0,.363f},0x515b62,{0x282336,0xedf1e9,0xe03627,0xb8e347});
    fit(Craft::Mark5,{.367f,0,.17f},{.377f,.519f,.071f},{-.332f,0,.143f},0xff7020,{0x5925a0,0xf0eee6,0xe52765,0x27d599});
    fit(Craft::FlyCart30,{.523f,0,.671f},{.713f,.992f,.623f},{-.544f,0,.662f},0x4f585d,{0x233041,0xe4e3d7,0xc84227,0xebb226});
    return fleet;
}();

// Separate laminations wrap the two faces of a swept and twisted blade. Mirror the pitch with the direction of travel.
void blades(Geo g,float radius,float turn,int count,Mat surface,Mat tips,int detail) {
    const int strips=detail==0 ? 7 : detail==1 ? 4 : 2;
    for (int i=0;i<count;++i) {
        Geo blade=g.local(V3{},Tau*i/count+turn*.37f);
        const auto foil=[&](float u,float v,float side) {
            const float chord=(.13f+.10f*std::sin(Pi*u)-.07f*u*u)*(count>3 ? 1.12f : 1);
            const float pitch=.55f-.39f*u;
            const V3 p=airfoil({.45f*chord,.075f+.913f*u,0},chord,.13f*chord,{1,0},v,side);
            // propFrame applies -turn about Up, so +Y travels toward +X for positive turn.
            return V3{turn*(p.x*std::cos(pitch)-.094f*u*u*u),p.y,p.z+p.x*std::sin(pitch)}*radius;
        };
        const auto band=[&](float lo,float hi,int n,Mat mat) {
            for (float side : Sides) skin(blade,mat,n,strips,[&](float u,float v){return foil(lerp(lo,hi,u),v,side);},side*turn<0);
        };
        band(0,.83f,detail==0 ? 7 : detail==1 ? 4 : 2,surface);
        band(.83f,1,detail==0 ? 3 : 1,tips);
        if (!detail) wingtip(blade,foil,1,Across*(.006f*radius),strips,tips);
    }
}

// A rolled intake lip, dark throat and lower wear strip. Radius is the outer envelope, including the guard.
void shroud(Geo g,float radius,Mat shell,Mat trim,int detail) {
    const int steps=detail==0 ? 48 : detail==1 ? 24 : 14;
    const auto strip=[&](float r0,float h0,float r1,float h1,Mat mat) {
        skin(g,mat,steps,1,[&](float u,float v) {
            return V3{dir(Tau*u)*lerp(r0,r1,v),lerp(h0,h1,v)}*radius;
        });
    };
    strip(.97f,-.29f,1,.04f,shell);
    strip(1,.04f,.97f,.115f,trim);
    strip(.97f,.115f,.895f,.10f,shell);
    strip(.895f,.10f,.86f,.02f,Titanium);
    strip(.86f,.02f,.89f,-.29f,Carbon);
    strip(.89f,-.29f,.97f,-.29f,Seal);
    if (!detail) {
        strip(.972f,-.28f,.977f,-.23f,Carbon);
        for (int i=0;i<4;++i) {
            Geo rib=g.local(V3{},Pi*.5f*i+.42f);
            rib.beam(V3{.12f,0,-.21f}*radius,V3{.92f,0,-.23f}*radius,.047f*radius,.063f*radius,Carbon);
            rib.tube(V3{.933f,0,.105f}*radius,V3{.933f,0,.114f}*radius,.019f*radius,Alloy,6);
        }
    }
}

void motor(Aircraft& out,V3 hub,float radius,float turn,int count,Mat paint,Mat trim,int detail,bool duct,bool inverted,
           const Mat* bladePaint=nullptr) {
    const float r=duct ? .82f*radius : radius;
    const V3 shaft=Up*(inverted ? -r : r);
    const int n=detail==0 ? 18 : detail==1 ? 10 : 6;
    Geo g{out.body,pose(hub,0)};
    if (duct) shroud(g,radius,paint,trim,detail);
    g.cone(shaft*-.365f,shaft*-.26f,.135f*r,.192f*r,Carbon,n);
    g.tube(shaft*-.26f,shaft*-.065f,.18f*r,detail ? paint : Copper,n);
    g.cone(shaft*-.069f,shaft*-.031f,.18f*r,.115f*r,trim,n);
    g.tube(shaft*-.05f,shaft*.042f,.109f*r,Titanium,n);
    g.cone(shaft*.042f,shaft*.085f,.11f*r,.057f*r,paint,n);
    if (!detail) {
        g.tube(shaft*-.257f,shaft*-.19f,.19f*r,paint,n);
        g.tube(shaft*.082f,shaft*.1f,.046f*r,Alloy,6);
        for (int i=0;i<9;++i) {
            const V3 rim{dir(Tau*i/9)*(.18f*r),0};
            g.beam(rim-shaft*.21f,rotateZ(rim,.18f)-shaft*.055f,.05f*r,.026f*r,Carbon);
        }
    }
    auto& prop=out.props.emplace_back(Aircraft::Prop{hub,turn,{},false,Up});
    prop.radius=r;
    prop.blades=count;
    prop.tip=trim.color;
    prop.phase=turn*.37f;
    if (bladePaint) prop.blade=bladePaint->color;
    blades({prop.mesh},r,turn,count,bladePaint ? *bladePaint : Carbon,trim,detail);
}

// A removable upper cowl with a separate lower tray. The waist can sit far forward on a camera pod
// or near the tail on a pointed sprinter. All the paint breaks follow the moulded surface.
void cowl(Geo g,V3 size,float waist,float square,Mat paint,Mat trim,int livery,int detail) {
    const auto body=loft([&](float u) {
        const float w=section(u,{{0,.35f},{waist*.5f,.79f},{waist,1},{waist+(1-waist)*.66f,.83f},{1,.38f}});
        const float h=section(u,{{0,.34f},{waist,.98f},{.5f+.5f*waist,.84f},{1,.44f}});
        return Ring{.5f*w*size.y,.55f*h*size.z,0,-.45f*w*size.z,square};
    });
    const std::array<float,6> cuts{0,.10f,waist,.75f,.93f,1};
    for (float s : Sides) {
        const auto point=[&](float u,float v) {
            V3 p=body(u,v);
            return V3{(u-.5f)*size.x,s*p.y,p.z};
        };
        const auto line=[&](int j,float u) {
            switch (j) {
            case 0: return 0.f;
            case 1: return .09f+.07f*u;
            case 2: return .36f+.06f*std::sin(5*u);
            case 3: return .52f;
            default: return 1.f;
            }
        };
        plates(g,point,cuts,4,line,detail==0 ? .08f : detail==1 ? .19f : 1,detail==0 ? 14 : detail==1 ? 8 : 4,
            [&](int i,int j)->const Mat* {
                if (j==3) return &Carbon;
                if (i==0) return &Titanium;
                if (j==2) return livery==2 ? &Carbon : &trim;
                if (j==0 && (livery==1 || livery==4)) return &trim;
                if (j==1 && ((livery==3 && i==2) || (livery==4 && s<0))) return &Carbon;
                return &paint;
            },s<0);
        for (float u : {0.f,1.f}) {
            const V3 center{(u-.5f)*size.x,0,0};
            const int n=detail==0 ? 14 : 8;
            for (int i=0;i<n;++i) {
                V3 a=point(u,float(i)/n),b=point(u,float(i+1)/n);
                if ((u>0)==(s>0)) std::swap(a,b);
                g.tri(center,a,b,Carbon);
            }
        }
        if (detail) continue;
        for (float u : {.10f,.75f,.93f}) seam(g,point,s<0,{u,.01f},{u,.64f},.005f,Seal,.002f);
        for (int i=0;i<5;++i) {
            const float u=.16f+.038f*i;
            overlay(g,Carbon,point,s<0,{u,.165f},{u+.019f,.305f},1,4,.002f);
        }
        rivets(g,point,s<0,{.14f,.46f},{.9f,.46f},6,.005f,Alloy,.002f);
    }
}

void boom(Geo g,V3 root,V3 hub,float width,Mat paint,Mat trim,int detail) {
    g.beam(root,hub,width,.57f*width,Carbon);
    if (detail==2) return;
    const V3 a=lerp(root,hub,.18f),b=lerp(root,hub,.84f);
    g.beam(a,b,width*1.045f,width*.64f,paint);
    g.beam(lerp(root,hub,.75f),b,width*1.095f,width*.69f,trim);
    if (detail) return;
    const V3 side=unit(cross(Up,hub-root)),rise=unit(cross(hub-root,side));
    for (float s : Sides) {
        const V3 d=rise*(.325f*width)+side*(.30f*s*width);
        g.tube(root+d,hub+d,.052f*width,s>0 ? Copper : Seal,6);
    }
    for (float t : {.21f,.69f}) {
        const V3 p=lerp(root,hub,t)+rise*(.32f*width);
        g.tube(p,p+rise*(.05f*width),.087f*width,Alloy,6);
    }
}

// A low equipment case, rubber cross straps and exposed charge indicator on the aft face.
void pack(Geo body,V3 center,V3 size,Mat paint,Mat trim,int detail) {
    Geo g=body.local(center);
    const float x=.5f*size.x,y=.5f*size.y,z=.5f*size.z;
    g.box({},size,Carbon);
    g.box({0,0,.78f*z},{1.96f*x,1.98f*y,.54f*z},paint);
    for (float s : Sides) {
        g.box({s*x*.6f,0,0},{.22f*x,2.04f*y,2.18f*z},Seal);
        g.box({s*x*.6f,0,z*1.1f},{.17f*x,.65f*y,.08f*z},trim);
    }
    if (detail) return;
    // A paired chevron embossed into the centre of the battery lid.
    for (float t : Sides) for (float s : Sides) {
        const V3 a{(.13f*t-.10f)*x,s*.54f*y,1.055f*z},b{(.13f*t+.15f)*x,0,1.055f*z};
        g.beam(a,b,.095f*y,.011f,trim);
    }
    for (int k=0;k<4;++k) g.box({-x,.29f*y*(k-1.5f),0},{.012f,.19f*y,.36f*z},lit(0x86ffe2,1.25f));
    for (float s : Sides) {
        g.box({0,s*y,0},{.84f*x,.012f,.56f*z},Titanium);
        for (int k=-2;k<=2;++k) g.box({.13f*k*x,s*(y+.006f),0},{.062f*x,.006f,.44f*z},Seal);
    }
}

void skids(Geo g,float length,float halfTrack,float top,float rootY,float r,Mat paint,int detail) {
    const int n=detail==0 ? 12 : 6;
    for (float s : Sides) {
        const V3 a{-.5f*length,s*halfTrack,r},b{.5f*length,s*halfTrack,r};
        g.tube(a,b,r,Carbon,n);
        g.tube(b-Forward*(r*.4f),b+V3{r*2.8f,0,r*1.64f},r*.93f,paint,n);
        for (float sign : Sides) {
            const V3 foot{length*.36f*sign,s*halfTrack,r},base{length*.265f*sign,s*rootY,top};
            g.tube(foot,base,r*.78f,Titanium,n);
            g.tube(lerp(foot,base,.54f),base,r*1.09f,paint,n);
            if (!detail) {
                g.tube(foot,lerp(foot,base,.18f),r*.97f,Seal,n);
                g.tube(lerp(foot,base,.48f),lerp(foot,base,.54f),r*.95f,Alloy,n);
            }
        }
    }
}

void cameraPod(Geo g,V3 eye,float r,Mat paint,int detail) {
    const int n=detail==0 ? 24 : detail==1 ? 12 : 6;
    const auto p=[&](float x) {return eye+Forward*(r*x);};
    g.ellipsoid(p(-1.38f),V3{1.19f,1.36f,1.31f}*r,paint,n,n/2);
    g.tube(p(-1),p(-.15f),r,Carbon,n);
    g.cone(p(-.16f),p(-.03f),r,r*.85f,Titanium,n);
    g.tube(p(-.04f),eye,r*.81f,Optic,n);
    if (detail) return;
    g.torus(p(-.02f),Forward,r*.77f,.041f*r,Alloy,n,5);
    g.tube(eye,p(.015f),r*.54f,glass(0x0b1724),n);
    g.ellipsoid(p(.012f)+V3{0,-.19f,.21f}*r,V3{.03f,.10f,.06f}*r,lit(0x60e4fe,.84f),8,4);
}

void armamentAndLights(Geo g,const Fittings& fit,float r,Mat paint,Mat trim,int detail) {
    const int n=detail ? 6 : 12;
    for (float s : Sides) {
        // Two short barrels tucked into the cheeks of the camera mount.
        const V3 p=fit.gun(s)-Forward*(.71f*r);
        g.beam(p-Forward*(1.7f*r)-Across*(.85f*r*s),p-Forward*(.34f*r),r*.91f,r*.91f,Carbon);
        g.tube(p-Forward*(1.27f*r),p,.46f*r,paint,n);
        g.tube(p,p+Forward*(.67f*r),.29f*r,Titanium,n);
        if (detail<2) {
            g.tube(p+Forward*(.45f*r),p+Forward*(.69f*r),.32f*r,Alloy,n);
            g.tube(p+Forward*(.69f*r),p+Forward*(.71f*r),.207f*r,Seal,n);
        }
        if (!detail) for (int j=1;j<=3;++j) {
            const V3 a=p-Forward*(r*.21f*j);
            g.tube(a,a+Forward*(r*.084f),r*.482f,Carbon,n);
        }
        const V3 lamp{fit.tip.x,s*fit.tip.y,fit.tip.z};
        g.ellipsoid(lamp,{r*.39f,r*.28f,r*.31f},lit(s>0 ? 0x31ff94 : 0xff3526,2.2f),n,n/2);
    }
    g.box(fit.lamp-Forward*(.47f*r),V3{1,.74f,.58f}*r,Carbon);
    g.box(fit.lamp,{.016f,.62f*r,.29f*r},lit(0xe4fcff,2.5f));
    g.box(fit.tail+Forward*r,{2.15f*r,2.44f*r,1.13f*r},Carbon);
    g.box(fit.tail,{.24f*r,2.54f*r,.53f*r},Running);
    if (!detail) for (float s : Sides)
        g.box(fit.tail+Across*(.87f*s*r),{.28f*r,.14f*r,.62f*r},trim);
}

// A moulded spine. Station heights are absolute so the bottom can sweep up around a camera
// even when the battery needs a broad, level deck. All four paint breaks follow the skin.
void spine(Geo g,std::initializer_list<V2> widths,std::initializer_list<V2> crowns,std::initializer_list<V2> keels,
           float square,Mat paint,Mat trim,int finish,int detail) {
    const float aft=widths.begin()->x,fore=(widths.end()-1)->x;
    const auto ring=[&](float x) {
        const float top=section(x,crowns),low=section(x,keels);
        return Ring{section(x,widths),top,lerp(low,top,.45f),low,square};
    };
    const auto body=loft(ring);
    const int steps=detail==0 ? 22 : detail==1 ? 12 : 7;
    for (float s : Sides) {
        const auto point=[&](float u,float v) {
            V3 p=body(lerp(aft,fore,u),v);
            p.y*=s;
            return p;
        };
        const float stripe=finish==3 ? .30f : .39f;
        const float cuts[]{0,.115f,stripe,.435f,.61f,1};
        const Mat panels[]{finish==1 ? trim : paint,finish==4 && s<0 ? Carbon : paint,
                           finish==0 ? Titanium : trim,finish==2 ? Carbon : paint,Carbon};
        for (int j=0;j<5;++j) {
            const float a=cuts[j],b=cuts[j+1];
            const int n=std::max(1,int(std::ceil((b-a)*steps)));
            const auto panel=[&](float u,float v){return point(u,lerp(a,b,v));};
            skin(g,panels[j],steps,n,panel,s<0);
            for (float u : {0.f,1.f}) {
                const float x=lerp(aft,fore,u);
                const V3 center{x,0,ring(x).mid};
                for (int i=0;i<n;++i) {
                    V3 p=panel(u,float(i)/n),q=panel(u,float(i+1)/n);
                    if ((u>0)==(s>0)) std::swap(p,q);
                    g.tri(center,p,q,Carbon);
                }
            }
        }
        if (detail) continue;
        seam(g,point,s<0,{.49f,0},{.49f,.58f},.006f,Seal,.0025f);
        seam(g,point,s<0,{.82f,0},{.82f,.61f},.005f,Seal,.0025f);
        rivets(g,point,s<0,{.52f,.52f},{.80f,.52f},4,.007f,Alloy,.002f);
        for (int i=0;i<6;++i) {
            const float u=.17f+.032f*i;
            overlay(g,Seal,point,s<0,{u,.18f},{u+.015f,.29f},1,4,.003f);
        }
    }
}

// The black hex socket is smaller than its countersunk washer.
void screw(Geo g,V3 base,V3 normal,float r,int detail) {
    const V3 stem=normal*r;
    if (detail==2) {
        const V3 x=Forward*r,y=cross(stem,Forward),cap=base+stem*.28f;
        g.quad(cap+x,cap+y,cap-x,cap-y,Alloy);
        return;
    }
    g.cone(base-stem*.25f,base+stem*.28f,r,r*.82f,Alloy,detail ? 6 : 10);
    if (!detail) g.tube(base+stem*.26f,base+stem*.33f,r*.49f,Seal,6);
}

// The given point is on the cover glass. Keep the dark bezel legible even on the smallest model.
void sensor(Geo g,V3 face,V3 direction,float r,int detail) {
    const int n=detail==0 ? 16 : detail==1 ? 10 : 6;
    const V3 d=unit(direction)*r;
    g.cone(face-d*1.4f,face-d*.14f,1.19f*r,r,Seal,n);
    g.tube(face-d*.15f,face,.81f*r,Optic,n);
    if (!detail) {
        g.tube(face,face+d*.04f,.56f*r,glass(0x0f172a),n);
        g.torus(face-d*.093f,unit(d),.87f*r,.056f*r,Titanium,n,5);
        g.ellipsoid(face+d*.045f+Up*(.29f*r),V3{.075f,.17f,.097f}*r,lit(0x8ce7ff,.75f),8,4);
    }
}
} // namespace

const Fittings& droneFittings(Craft craft) {
    return Drones[DroneSlots[std::size_t(craft)]];
}

void drawDrone(Aircraft& out,Craft craft,Mat paint,int livery,int detail) {
    const auto& fit=droneFittings(craft);
    const auto& type=skyport::airframe(craft);
    const bool heavy=type.kind==Kind::Hauler,scout=type.kind==Kind::Scout;
    const float lens=lensRadius(craft);
    const RGB stripes[]{heavy ? 0xf4efe0u : scout ? 0x51e5eeu : 0xffe479u,0xff6135,0x24558b,0xf8e9c0,0x212837};
    constexpr RGB accents[]{0xff712f,0xf15b31,0x18628b,0xffedc2,0x192638};
    const int finish=std::clamp(livery,0,LiveryCount-1);
    const Mat trim=enamel(type.original ? stripes[finish] : accents[finish]);
    const int n=detail==0 ? 16 : detail==1 ? 9 : 6;
    Geo g{out.body};
    cameraPod(g,fit.eye,lens,type.original ? paint : Carbon,detail);
    armamentAndLights(g,fit,lens,paint,trim,detail);

    const auto shell=[&](V3 center,V3 size,float waist,float square) {
        cowl(g.local(center),size,waist,square,paint,trim,livery,detail);
    };
    const auto arm=[&](V3 root,V3 end,float width) {boom(g,root,end,width,paint,trim,detail);};
    const auto axle=[&](V3 hub,float r,float turn,int count,bool duct=false,bool inverted=false) {
        motor(out,hub,r,turn,count,paint,trim,detail,duct,inverted);
        return hub+Up*((inverted ? .267f : -.267f)*r*(duct ? .82f : 1));
    };
    // One pair across the frame, with opposite hands. Roots and hubs are given on the starboard side.
    const auto pair=[&](V3 root,V3 hub,float r,float width,float hand,int count,bool duct=false,bool inverted=false) {
        for (float s : Sides) {
            const V3 end=axle({hub.x,s*hub.y,hub.z},r,s*hand,count,duct,inverted);
            arm({root.x,s*root.y,root.z},end,width);
        }
    };
    const auto cell=[&](V3 center,V3 size){pack(g,center,size,paint,trim,detail);};
    const auto rails=[&](float length,float y,float top,float base,float radius) {
        skids(g,length,y,top,base,radius,paint,detail);
    };
    const auto feet=[&](float x,float y,float z,float width) {
        for (float s : Sides) for (float t : Sides) {
            const V3 top{t*x,s*y,z},pad{t*(x+.4f*width),s*(y+.58f*width),.19f*width};
            g.beam(top,pad,.59f*width,.57f*width,Carbon);
            g.box(pad,{1.35f*width,.82f*width,.38f*width},Seal);
            if (!detail) g.beam(lerp(pad,top,.28f),lerp(pad,top,.53f),.64f*width,.62f*width,trim);
        }
    };
    const auto whip=[&](V3 base,V3 tip,float r) {
        g.tube(base,tip,r,Carbon,detail ? 5 : 9);
        g.tube(lerp(base,tip,.74f),tip,2*r,trim,detail ? 5 : 9);
        g.tube(base,lerp(base,tip,.22f),2.4f*r,Titanium,detail ? 5 : 9);
    };
    const auto fairing=[&](V3 root,V3 tip,float chord,float end,float depth) {
        const Fin blade{root,tip,chord,end,depth,.35f*depth};
        const int steps=detail==0 ? 12 : detail==1 ? 6 : 2;
        const bool port=tip.y<root.y && tip.z-root.z<std::abs(tip.y-root.y);
        wing(g,blade,1,steps,port ? Carbon : paint,port ? paint : Carbon,0,.83f);
        wing(g,blade,1,steps,trim,trim,.83f,1);
        if (!detail) wingtip(g,blade,1,unit(tip-root)*(.11f*depth),steps,trim);
    };
    const auto turret=[&](V3 center,float radius,float top) {
        g.tube(center,{center.x,center.y,top},.54f*radius,Titanium,n);
        g.tube(center+Up*(.67f*radius),center+Up*(.94f*radius),.82f*radius,Carbon,n);
        g.ellipsoid(center,V3{1,1,.9f}*radius,paint,n,n/2);
        for (float s : Sides) {
            const V3 p=center+Across*(s*radius);
            g.tube(center,p,.43f*radius,Carbon,n);
            g.tube(p,p+Across*(.11f*s*radius),.28f*radius,Alloy,n);
            g.beam(p,center+V3{0,s*.61f*radius,.99f*radius},.21f*radius,.21f*radius,Carbon);
        }
    };
    const auto container=[&](V3 center,V3 size,Mat color,std::string_view label) {
        Geo crate=g.local(center);
        const float x=size.x*.5f,y=size.y*.5f,z=size.z*.5f;
        crate.box({},size,color);
        for (float s : Sides) {
            crate.box({0,0,s*z},{size.x+.04f,size.y+.04f,.058f},Titanium);
            for (float t : Sides) crate.box({x*s,y*t,0},{.068f,.068f,size.z+.07f},Carbon);
            if (detail==2) continue;
            for (int i=-3;i<=3;++i) crate.box({.238f*x*i,s*y,0},{.043f,.035f,size.z-.05f},color);
            crate.box({.52f*x*s,0,0},{.065f,size.y+.056f,size.z+.074f},trim);
            crate.box({x*s,0,0},{.03f,.93f*y,.65f*z},Carbon);
            if (!detail) {
                crate.text({(x+.018f)*s,0,0},-s*Across,Up,label,.30f*z,tape);
                for (float t : Sides) {
                    const V3 p{x*s,.695f*y*t,0};
                    crate.tube(p-Up*(.85f*z),p+Up*(.85f*z),.019f,Alloy,8);
                    crate.box(p-Up*(.51f*z),{.066f,.046f,.095f},Seal);
                }
            }
        }
    };
    switch (craft) {
    // Sprint
    case Craft::Redshift:
        // Needle nose, stretched X and two raked stabilisers flanking the rear light.
        shell({.06f,0,.19f},{1.34f,.33f,.24f},.36f,2.5f);
        pair({.22f,.08f,.16f},{.71f,.51f,.272f},.35f,.105f,1,3);
        pair({-.17f,.08f,.16f},{-.71f,.51f,.272f},.35f,.105f,-1,3);
        for (float s : Sides) {
            fairing({-.17f,s*.085f,.24f},{-.52f,s*.135f,.45f},.36f,.16f,.038f);
            g.beam({.53f,s*.106f,.176f},{-.41f,s*.157f,.15f},.042f,.048f,Carbon);
        }
        g.ellipsoid({.27f,0,.27f},{.27f,.099f,.076f},Optic,n,n/2);
        feet(.30f,.086f,.15f,.083f);
        break;
    case Craft::Razorfish:
        // Outboard front motors clear the camera. The raised rear pair hangs from a swept fork.
        shell({0,0,.21f},{1.30f,.405f,.273f},.62f,3);
        pair({.31f,.085f,.18f},{.50f,.76f,.27f},.37f,.134f,1,2);
        pair({-.06f,.12f,.2f},{-.71f,.52f,.33f},.37f,.11f,-1,3);
        for (float s : Sides) {
            fairing({.37f,s*.13f,.185f},{.54f,s*.69f,.168f},.44f,.12f,.066f);
            g.tube({-.44f,s*.10f,.215f},{-.71f,s*.52f,.23f},.023f,Alloy,n);
        }
        fairing({-.20f,0,.27f},{-.66f,0,.47f},.35f,.115f,.042f);
        rails(.64f,.18f,.15f,.094f,.024f);
        break;
    case Craft::Helior:
        // Two in-line five-blade fans straddled by a raised bridge and outriggers below the inlets.
        shell({-.02f,0,.167f},{.68f,.46f,.22f},.55f,3.6f);
        for (float s : Sides) {
            const V3 bell=axle({.8f*s,0,.28f},.59f,s,5,true);
            arm({.14f*s,0,.134f},bell,.127f);
            for (float t : Sides) {
                arm({0,t*.132f,.14f},{s*.56f,t*.50f,.15f},.084f);
                g.tube({0,t*.174f,.15f},{s*.33f,t*.27f,.273f},.035f,trim,n);
            }
            fairing({.17f,s*.165f,.19f},{-.08f,s*.18f,.51f},.36f,.18f,.044f);
        }
        g.beam({-.14f,-.18f,.486f},{-.14f,.18f,.486f},.086f,.029f,paint);
        rails(.64f,.34f,.132f,.15f,.027f);
        break;
    case Craft::Crossbolt:
        // H-frame twin keels with two full-width crossbars and a removable spine battery.
        shell({.01f,0,.19f},{1.55f,.34f,.21f},.42f,4);
        for (float s : Sides) {
            pair({s*.71f,0,.17f},{s*.71f,.60f,.27f},.41f,.122f,s,2);
            g.tube({-.75f,s*.26f,.157f},{.75f,s*.26f,.157f},.043f,Carbon,n);
            g.beam({-.52f,s*.26f,.193f},{.47f,s*.26f,.193f},.06f,.024f,trim);
            arm({0,s*.09f,.169f},{0,s*.26f,.157f},.13f);
        }
        cell({-.09f,0,.323f},{.75f,.217f,.132f});
        whip({-.48f,0,.268f},{-.77f,0,.425f},.01f);
        feet(.59f,.26f,.152f,.1f);
        break;
    case Craft::Firetail: {
        // Y frame. A coaxial rear pair shares the same bearing block above and below the tail boom.
        shell({.09f,0,.221f},{1.14f,.42f,.255f},.56f,2.25f);
        pair({.12f,.14f,.18f},{.55f,.73f,.30f},.40f,.138f,1,3);
        const V3 upper=axle({-.83f,0,.34f},.45f,1,2),lower=axle({-.83f,0,.10f},.45f,-1,2,false,true);
        g.tube(lower,upper,.091f,paint,n);
        for (float s : Sides) {
            arm({-.09f,s*.15f,.20f},{-.83f,s*.048f,.22f},.093f);
            fairing({.23f,s*.12f,.245f},{-.195f,s*.27f,.529f},.43f,.155f,.041f);
        }
        rails(.68f,.215f,.19f,.1f,.023f);
        break;
    }
    case Craft::Ionwing:
        // Swept delta over a low six-motor lattice.
        shell({.03f,0,.227f},{1.68f,.48f,.294f},.35f,2);
        pair({.40f,.13f,.20f},{.78f,.52f,.32f},.38f,.11f,1,3);
        pair({.03f,.15f,.21f},{.04f,1.01f,.34f},.38f,.11f,-1,3);
        pair({-.34f,.14f,.21f},{-.66f,.64f,.34f},.38f,.11f,1,3);
        for (float s : Sides) {
            fairing({.58f,0,.178f},{-.29f,s*1.03f,.191f},1.25f,.25f,.11f);
            fairing({-.06f,s*.18f,.285f},{-.425f,s*.22f,.565f},.42f,.23f,.05f);
        }
        g.ellipsoid({.19f,0,.342f},{.36f,.117f,.074f},Optic,n,n/2);
        feet(.38f,.17f,.155f,.105f);
        break;
    // Freestyle
    case Craft::Kickflip:
        // Bare true X, exposed two-storey board stack, standoffs and a top-mounted cell.
        for (float t : Sides) {
            pair({0,0,.16f},{.41f*t,.41f,.27f},.30f,.086f,t,3);
            g.box({0,0,.195f+t*.068f},{.62f,.254f,.028f},paint);
            for (float s : Sides) {
                const V3 base{t*.245f,s*.096f,.108f};
                g.tube(base,base+Up*.173f,.017f,trim,n);
                if (!detail) g.tube(base+Up*.169f,base+Up*.182f,.013f,Alloy,6);
            }
            whip({-.21f,t*.08f,.243f},{-.48f,t*.188f,.454f},.009f);
        }
        g.box({.01f,0,.195f},{.49f,.199f,.112f},Carbon);
        if (!detail) for (int i=0;i<3;++i) g.box({.015f,0,.154f+.04f*i},{.37f,.225f,.012f},steel(0x478579));
        cell({.042f,0,.355f},{.39f,.18f,.15f});
        feet(.194f,.194f,.167f,.075f);
        break;
    case Craft::Pinwheel:
        // Four tangent guards with a camera pod suspended in the gap between the front inlets.
        for (float t : Sides) {
            pair({t*.08f,.06f,.16f},{t*.4f,.4f,.25f},.39f,.099f,t,4,true);
            g.box({t*.399f,0,.204f},{.14f,.09f,.077f},trim);
            for (float s : Sides) {
                g.tube({.4f*s,t*.4f,.04f},{.4f*s,t*.4f,.154f},.032f,Carbon,n);
                g.cone({.4f*s,t*.4f,0},{.4f*s,t*.4f,.059f},.051f,.041f,Seal,n);
            }
        }
        shell({-.015f,0,.202f},{.635f,.288f,.185f},.48f,3);
        g.ellipsoid({0,0,.31f},{.217f,.15f,.134f},paint,n,n/2);
        g.tube({0,0,.425f},{0,0,.448f},.084f,trim,n);
        break;
    case Craft::Sidewinder:
        // Diagonally opposite motors step forward together. A transverse cell balances the skew frame.
        shell({-.017f,0,.207f},{1.04f,.324f,.211f},.53f,3.6f);
        for (float s : Sides) {
            arm({.24f*s,.09f*s,.177f},axle({.65f*s,.43f*s,.301f},.34f,1,3),.109f);
            arm({.06f*s,-.1f*s,.177f},axle({.38f*s,-.55f*s,.286f},.34f,-1,3),.109f);
            g.beam({-.22f*s,.113f*s,.193f},{.217f*s,.212f*s,.204f},.047f,.075f,trim);
        }
        pack(g.local(V3{},.5f*Pi-.25f),{0,0,.352f},{.50f,.23f,.14f},paint,trim,detail);
        whip({-.41f,0,.261f},{-.61f,0,.493f},.011f);
        rails(.65f,.167f,.145f,.081f,.024f);
        break;
    case Craft::Tumbler:
        // Underslung props, roll hoops above the canopy and a clear channel for the landing runners.
        for (float s : Sides) {
            pair({.16f*s,.08f,.26f},{.5f*s,.57f,.145f},.36f,.114f,s,3,false,true);
            const V3 a{-.29f,.119f*s,.22f},b{.34f,.119f*s,.22f};
            V3 prev=a;
            for (int i=1;i<=n;++i) {
                const V3 p=bezier(a,a+V3{0,.082f*s,.355f},b+V3{0,.082f*s,.355f},b,float(i)/n);
                g.tube(prev,p,.019f,i>n/3 && i<=2*n/3 ? trim : paint,6,false);
                prev=p;
            }
        }
        shell({-.01f,0,.245f},{.86f,.345f,.252f},.46f,2.7f);
        cell({.02f,0,.346f},{.41f,.221f,.135f});
        rails(.68f,.145f,.208f,.10f,.025f);
        break;
    case Craft::Spinel:
        // Six shrouds around a faceted central electronics tower.
        pair({0,.12f,.214f},{0,.72f,.31f},.358f,.104f,-1,4,true);
        for (float t : Sides) pair({t*.1f,.06f,.214f},{t*.62f,.36f,.31f},.358f,.104f,1,4,true);
        g.cone({0,0,.11f},{0,0,.282f},.193f,.319f,Carbon,6);
        g.cone({0,0,.28f},{0,0,.339f},.316f,.305f,trim,6);
        g.cone({0,0,.338f},{0,0,.492f},.306f,.166f,paint,6);
        g.cone({0,0,.49f},{0,0,.56f},.152f,.11f,Optic,6);
        if (!detail) for (int i=0;i<6;++i) {
            const V2 d=dir(Tau*i/6);
            g.tube({d*.306f,.34f},{d*.166f,.491f},.008f,Alloy,6);
        }
        feet(.162f,.094f,.15f,.09f);
        break;
    case Craft::Jackknife:
        // Double-jointed folding booms leave the forward field of view clear.
        shell({-.02f,0,.222f},{1.045f,.357f,.223f},.42f,3.9f);
        for (float s : Sides) {
            const V3 elbow{-.07f,s*.455f,.207f};
            arm({.285f,s*.104f,.18f},elbow,.113f);
            arm(elbow,axle({.50f,s*.76f,.30f},.35f,s,3),.102f);
            arm({-.23f,s*.118f,.19f},axle({-.68f,s*.42f,.31f},.35f,-s,3),.113f);
            g.tube(elbow-Up*.051f,elbow+Up*.056f,.079f,Titanium,n);
            g.tube(elbow+Up*.056f,elbow+Up*.076f,.054f,trim,n);
            whip({-.26f,s*.077f,.285f},{-.443f,s*.118f,.476f},.011f);
        }
        cell({.08f,0,.362f},{.40f,.175f,.118f});
        feet(.29f,.097f,.19f,.084f);
        break;
    // Scout
    case Craft::Glasswing:
        // Low gimbal under an arched back and a wide front wishbone.
        shell({-.04f,0,.457f},{1.31f,.534f,.366f},.61f,2.2f);
        turret({.49f,0,.341f},.188f,.466f);
        pair({.21f,.128f,.42f},{.66f,.91f,.565f},.46f,.175f,1,2);
        pair({-.19f,.145f,.418f},{-.64f,.69f,.565f},.46f,.151f,-1,2);
        for (float s : Sides) {
            arm({-.12f,s*.175f,.38f},{.54f,s*.696f,.434f},.081f);
            g.ellipsoid({-.115f,s*.155f,.57f},{.32f,.081f,.079f},Optic,n,n/2);
        }
        whip({-.36f,0,.57f},{-.57f,0,.737f},.014f);
        rails(1,.376f,.38f,.153f,.035f);
        break;
    case Craft::Aperture:
        // Dedicated cinema platform. Trussed outriggers keep the long lens clear of the legs.
        pair({0,.23f,.626f},{0,1.03f,.77f},.43f,.144f,-1,3);
        for (float t : Sides) pair({t*.22f,.13f,.626f},{t*.88f,.515f,.77f},.43f,.144f,1,3);
        g.cone({0,0,.53f},{0,0,.694f},.36f,.444f,Carbon,6);
        g.cone({0,0,.694f},{0,0,.795f},.444f,.389f,paint,6);
        g.tube({0,0,.79f},{0,0,.819f},.36f,trim,6);
        cell({-.031f,0,.903f},{.51f,.339f,.207f});
        arm({-.25f,0,.62f},{-.53f,0,.65f},.158f);
        turret({.197f,0,.32f},.218f,.579f);
        g.tube({.26f,0,.32f},{.478f,0,.32f},.154f,Carbon,n);
        for (float s : Sides) {
            arm({0,s*.647f,.63f},{.53f,s*.332f,.63f},.064f);
            arm({0,s*.647f,.63f},{-.53f,s*.332f,.63f},.064f);
            g.tube({0,s*.219f,.64f},{0,s*.78f,.063f},.044f,paint,n);
            g.tube({-.48f,s*.78f,.039f},{.48f,s*.78f,.039f},.039f,Seal,n);
            for (float t : Sides) g.tube({t*.23f,s*.18f,.595f},{t*.39f,s*.78f,.04f},.019f,Titanium,n);
        }
        break;
    case Craft::Nightjar:
        // Reconnaissance wing with two aft-swept vertical tails and buried camera.
        shell({-.046f,0,.43f},{1.69f,.502f,.369f},.61f,2.4f);
        pair({.33f,.11f,.39f},{.69f,1.27f,.54f},.48f,.138f,1,2);
        pair({-.23f,.14f,.41f},{-.92f,.94f,.58f},.48f,.145f,-1,2);
        for (float s : Sides) {
            fairing({.614f,0,.391f},{-.35f,1.68f*s,.401f},1.22f,.285f,.128f);
            fairing({-.52f,.247f*s,.398f},{-1.036f,.412f*s,.777f},.505f,.259f,.061f);
            arm({-.19f,.28f*s,.384f},{-.976f,.29f*s,.417f},.11f);
            if (!detail) g.beam({-.285f,1.44f*s,.42f},{-.41f,1.65f*s,.418f},.032f,.012f,trim);
        }
        g.ellipsoid({.24f,0,.546f},{.372f,.192f,.106f},Optic,n,n/2);
        rails(1.19f,.335f,.367f,.135f,.033f);
        break;
    case Craft::Periscope:
        // A telescoping panoramic head, with four optical windows above the shrouds.
        shell({0,0,.438f},{.961f,.52f,.344f},.492f,4);
        for (float t : Sides) pair({.162f*t,.132f,.429f},{.59f*t,.64f,.575f},.43f,.16f,t,5,true);
        g.cone({0,0,.52f},{0,0,.734f},.21f,.093f,paint,n);
        g.tube({0,0,.714f},{0,0,1.06f},.066f,Alloy,n);
        g.tube({0,0,.728f},{0,0,.855f},.088f,Carbon,n);
        g.tube({0,0,.851f},{0,0,.89f},.096f,trim,n);
        g.cone({0,0,.993f},{0,0,1.056f},.102f,.209f,paint,n);
        g.tube({0,0,1.056f},{0,0,1.18f},.21f,Carbon,n);
        g.cone({0,0,1.18f},{0,0,1.238f},.214f,.16f,paint,n);
        for (int i=0;i<4;++i) cameraPod(g.local(V3{},i*Pi*.5f),{.25f,0,1.119f},.045f,trim,detail);
        rails(.823f,.375f,.392f,.131f,.035f);
        break;
    case Craft::Farsight:
        // Straight side spars, six motors and a long stereoscopic mapping head under the bow.
        shell({.025f,0,.531f},{1.98f,.518f,.32f},.41f,3.7f);
        for (float s : Sides) {
            arm({-1.11f,s*.82f,.543f},{1.11f,s*.82f,.543f},.106f);
            pair({.57f*s,.147f,.487f},{1.11f*s,.82f,.66f},.44f,.125f,1,2);
            g.tube({.69f,s*.166f,.46f},{.874f,s*.484f,.34f},.031f,Titanium,n);
            cameraPod(g,{1.014f,s*.477f,.34f},.074f,paint,detail);
            whip({-.693f,s*.121f,.603f},{-.97f,s*.179f,.898f},.015f);
        }
        pair({0,.164f,.507f},{0,.96f,.69f},.44f,.14f,-1,2);
        g.box({.85f,0,.345f},{.19f,.976f,.148f},Carbon);
        cell({-.222f,0,.718f},{.8f,.332f,.156f});
        rails(1.49f,.41f,.472f,.156f,.037f);
        break;
    case Craft::Echolot:
        // Triangular guard layout around the scanning dish, with a short rangefinder underneath.
        shell({.05f,0,.523f},{1.08f,.52f,.393f},.63f,2.4f);
        pair({.21f,.14f,.48f},{.61f,.83f,.68f},.51f,.155f,1,4,true);
        arm({-.23f,0,.461f},axle({-.97f,0,.68f},.51f,1,5,true),.194f);
        turret({.486f,0,.365f},.18f,.54f);
        g.tube({-.063f,0,.637f},{-.063f,0,.816f},.098f,Carbon,n);
        g.cone({-.063f,0,.774f},{-.063f,0,.87f},.139f,.33f,paint,n*2);
        g.tube({-.063f,0,.87f},{-.063f,0,.922f},.331f,Optic,n*2);
        g.cone({-.063f,0,.922f},{-.063f,0,.967f},.331f,.235f,trim,n*2);
        if (!detail) for (int i=0;i<8;++i) {
            const V2 p=V2{-.063f,0}+dir(Tau*i/8)*.325f;
            g.tube({p,.866f},{p,.927f},.011f,Carbon,6);
        }
        rails(.942f,.415f,.458f,.158f,.04f);
        break;
    // Hauler
    case Craft::Portage:
        // Last-mile parcel shuttle. The short grab rails clip into the roof of the insulated case.
        shell({-.015f,0,.816f},{1.43f,.736f,.366f},.47f,4);
        for (float s : Sides) {
            pair({.28f*s,.185f,.748f},{.8f*s,.95f,.96f},.53f,.202f,s,5,true);
            g.beam({s*.265f,-.363f,.641f},{s*.265f,.363f,.641f},.094f,.126f,Carbon);
            g.box({0,s*.355f,.612f},{.694f,.07f,.078f},trim);
        }
        cell({-.09f,0,1.025f},{.714f,.362f,.20f});
        container({0,0,.375f},{.998f,.632f,.427f},enamel(0xe1d9c3),"PORT");
        rails(1.24f,.575f,.774f,.325f,.039f);
        break;
    case Craft::Trestle:
        // A pair of full-length lattice girders, four stations on each, suspending a pipe bundle.
        g.box({0,0,1.16f},{2.88f,.57f,.266f},paint);
        for (float s : Sides) {
            pair({1.18f*s,.171f,1.16f},{1.72f*s,1.37f,1.32f},.49f,.171f,s,3);
            pair({.41f*s,.171f,1.16f},{.57f*s,1.37f,1.32f},.49f,.171f,-s,3);
            for (float z : {.911f,1.162f}) g.tube({-1.73f,s*1.37f,z},{1.73f,s*1.37f,z},.044f,paint,n);
            for (int i=0;i<12;++i) {
                const float x=-1.72f+i*(3.44f/12);
                g.beam({x,s*1.37f,i%2 ? .91f : 1.16f},{x+3.44f/12,s*1.37f,i%2 ? 1.16f : .91f},.048f,.056f,Alloy);
            }
            for (float t : Sides) {
                arm({s*.69f,t*.156f,1.146f},{s*.982f,t*.891f,.057f},.11f);
                g.box({s*.982f,t*.891f,.046f},{.37f,.153f,.092f},Seal);
                g.tube({s*.798f,t*.246f,1.077f},{s*.798f,t*.426f,.298f},.025f,Titanium,n);
            }
            cell({s*.711f,0,1.384f},{.953f,.45f,.259f});
            g.box({s*.798f,0,.287f},{.142f,.92f,.069f},trim);
            g.box({s*.798f,0,.858f},{.142f,.92f,.069f},Carbon);
            for (float t : Sides) g.box({s*.798f,t*.435f,.57f},{.142f,.044f,.54f},trim);
        }
        for (int row=0;row<2;++row) for (int i=-1;i<=1;++i) {
            const V3 a{-1.53f,i*.262f,.445f+row*.26f},b{1.53f,a.y,a.z};
            g.tube(a,b,.126f,Alloy,n);
            if (!detail) for (float s : Sides) {
                const V3 p=a+Forward*(1.53f+s*1.53f);
                g.tube(p,p+Forward*(.003f*s),.103f,Seal,n);
                g.tube(p-Forward*(.155f*s),p-Forward*(.097f*s),.13f,Copper,n);
            }
        }
        break;
    case Craft::Windlass:
        // Open hoist bay and drum with a stowed lifting hook below a compact hex frame.
        shell({.015f,0,1.164f},{1.50f,.938f,.46f},.48f,3.2f);
        pair({0,.34f,1.125f},{0,1.42f,1.31f},.57f,.204f,-1,3);
        for (float s : Sides) {
            pair({.447f*s,.203f,1.122f},{1.24f*s,.71f,1.31f},.57f,.202f,1,3);
            g.box({0,.302f*s,.886f},{.46f,.108f,.465f},paint);
            g.tube({0,.205f*s,.8f},{0,.281f*s,.8f},.228f,Carbon,n);
            g.tube({0,.331f*s,.8f},{0,.397f*s,.8f},.103f,Alloy,n);
            g.tube({0,s*.063f,.764f},{0,s*.036f,.478f},.024f,Carbon,n);
            whip({-.377f,s*.154f,1.315f},{-.635f,s*.232f,1.695f},.022f);
        }
        g.tube({0,-.216f,.8f},{0,.216f,.8f},.172f,Titanium,n);
        if (!detail) for (int i=-5;i<=5;++i) g.torus({0,.036f*i,.8f},Across,.174f,.017f,Alloy,n,5);
        g.cone({0,0,.366f},{0,0,.549f},.068f,.114f,trim,n);
        for (int i=0;i<n;++i) {
            const auto hook=[](float u) {
                const V2 p=dir(1.62f+4.72f*u);
                return V3{.114f*p.x,0,.256f+.131f*p.y};
            };
            g.cone(hook(float(i)/n),hook(float(i+1)/n),.042f-.027f*i/n,.042f-.027f*(i+1)/n,Alloy,8);
        }
        rails(1.49f,.793f,1.105f,.252f,.054f);
        break;
    case Craft::Cistern:
        // A polished pressure vessel strapped below a butterfly frame. Fill neck and feed lines run aft.
        shell({-.026f,0,1.055f},{2.48f,.63f,.317f},.49f,3.8f);
        for (float s : Sides) {
            pair({.717f*s,.144f,1.026f},{1.51f*s,.70f,1.22f},.47f,.174f,s,3);
            pair({.255f*s,.201f,1.03f},{.55f*s,1.68f,1.22f},.47f,.177f,-s,3);
            g.ellipsoid({.768f*s,0,.551f},{.39f,.39f,.39f},Alloy,n*2,n);
            g.tube({.494f*s,0,.551f},{.588f*s,0,.551f},.404f,paint,n*2);
            g.box({.54f*s,0,.934f},{.136f,.62f,.115f},Carbon);
            g.tube({-.99f,.099f*s,.751f},{-.99f,s*.102f,1.062f},.045f,Copper,n);
            g.tube({-.99f,.098f*s,1.042f},{-.621f,.098f*s,1.336f},.043f,Copper,n);
        }
        g.tube({-.77f,0,.551f},{.77f,0,.551f},.39f,Alloy,n*2,false);
        g.tube({-1.1f,0,.551f},{-1.22f,0,.551f},.167f,Titanium,n);
        g.torus({-1.257f,0,.551f},Forward,.104f,.019f,trim,n,6);
        g.tube({-1.208f,0,.551f},{-1.258f,0,.551f},.035f,Carbon,n);
        for (float s : Sides) g.tube({-1.257f,0,.551f},{-1.257f,s*.105f,.551f},.015f,trim,6);
        cell({-.18f,0,1.32f},{1.018f,.459f,.303f});
        rails(1.85f,.79f,1,.275f,.046f);
        break;
    case Craft::Boxcar:
        // Three crossmembers and a pair of independent freight lockers on a sliding bed.
        g.box({0,0,1.006f},{2.80f,.64f,.21f},Carbon);
        pair({0,.224f,1.028f},{0,1.10f,1.185f},.62f,.233f,-1,2);
        for (float s : Sides) {
            pair({1.19f*s,.201f,1.006f},{1.44f*s,1.10f,1.185f},.62f,.208f,1,2);
            g.box({0,s*.363f,.912f},{2.73f,.094f,.143f},paint);
            g.box({0,s*.405f,.903f},{2.68f,.03f,.053f},trim);
            container({s*.608f,0,.545f},{1.143f,.815f,.627f},s>0 ? paint : enamel(0xb1b9b6),s>0 ? "AX" : "BX");
            cell({s*.622f,0,1.22f},{1.05f,.464f,.266f});
        }
        rails(2.51f,.701f,.952f,.389f,.053f);
        break;
    case Craft::Mammoth:
        // Octagonal lift ring with eight broad rotors and a reinforced underslung pallet.
        g.cone({0,0,1.125f},{0,0,1.377f},.856f,1.022f,Carbon,8);
        g.cone({0,0,1.377f},{0,0,1.571f},1.022f,.772f,paint,8);
        g.tube({0,0,1.572f},{0,0,1.618f},.787f,trim,8);
        g.cone({0,0,1.619f},{0,0,1.862f},.63f,.342f,paint,8);
        g.tube({0,0,1.86f},{0,0,1.906f},.304f,Optic,8);
        for (float s : Sides) {
            pair({.62f*s,.257f,1.31f},{1.80f*s,.745f,1.537f},.63f,.245f,s,4);
            pair({.257f*s,.62f,1.31f},{.745f*s,1.8f,1.537f},.63f,.245f,-s,4);
            g.box({.921f*s,0,1.327f},{.342f,.46f,.249f},paint);
            g.box({0,.624f*s,.238f},{1.989f,.138f,.138f},Carbon);
            for (float t : Sides) {
                const V3 top{.65f*s,.48f*t,1.274f},foot{1.133f*s,1.133f*t,.086f};
                g.tube(top,foot,.078f,Titanium,n);
                g.tube(top,lerp(top,foot,.58f),.108f,paint,n);
                g.cone({foot.x,foot.y,0},foot,.164f,.13f,Seal,n);
                g.tube(top,{.912f*s,.617f*t,.24f},.039f,Alloy,n);
                g.box({.91f*s,.619f*t,.25f},{.15f,.193f,.192f},trim);
            }
        }
        container({0,0,.715f},{1.691f,1.092f,.771f},enamel(0x657579),"LIFT");
        if (!detail) for (int i=0;i<8;++i) {
            Geo hatch=g.local(V3{},Tau*i/8);
            hatch.tube({.69f,0,1.609f},{.69f,0,1.646f},.037f,Alloy,6);
            hatch.beam({.598f,0,1.644f},{.383f,0,1.836f},.075f,.023f,Carbon);
        }
        break;
    case Craft::Avata2:
        // Four almost tangent rings with a rub rail across each waist. The battery rides above
        // the discs with rear-facing fisheyes either side of its release latch.
        spine(g,{{-.59f,.107f},{-.45f,.173f},{.15f,.187f},{.39f,.151f},{.56f,.107f}},
                {{-.59f,.361f},{-.42f,.415f},{.19f,.46f},{.44f,.426f},{.56f,.406f}},
                {{-.59f,.227f},{-.28f,.184f},{.28f,.197f},{.56f,.253f}},3.8f,paint,trim,finish,detail);
        g.box({-.034f,0,.156f},{.92f,.246f,.121f},Carbon);
        for (float s : Sides) {
            const V3 rib{0,.577f*s,.143f};
            g.beam({0,.084f*s,.134f},rib,.063f,.047f,Carbon);
            g.beam({-.177f,.716f*s,.154f},{.177f,.716f*s,.154f},.036f,.083f,paint);
            g.box({0,.738f*s,.162f},{.204f,.017f,.046f},trim);
            g.beam(rib,{0,.709f*s,.165f},.059f,.05f,Carbon);
            for (float t : Sides) {
                const V3 hub{.332f*t,.438f*s,.17f};
                motor(out,hub,.327f,s*t,3,paint,trim,detail,true,false);
                g.beam({.31f*t,.089f*s,.125f},hub-Up*.074f,.069f,.048f,Carbon);
                g.beam({.14f*t,.546f*s,.095f},rib,.042f,.044f,Carbon);
                g.box({.332f*t,.438f*s,.043f},{.093f,.092f,.086f},Seal);
                screw(g,{.164f*t,.716f*s,.196f},Up,.011f,detail);
            }
            g.beam({.36f,.14f*s,.282f},{.567f,.102f*s,.332f},.054f,.153f,paint);
            const V3 pivot{.556f,.133f*s,.327f};
            g.tube({.556f,0,.327f},pivot,.056f,Carbon,n);
            screw(g,pivot,Across*s,.026f,detail);
            sensor(g,{-.603f,s*.108f,.244f},{-1,.24f*s,-.35f},.038f,detail);
            if (detail<2) {
                g.box({-.424f,s*.166f,.316f},{.185f,.035f,.09f},Carbon);
                g.box({-.434f,s*.185f,.32f},{.121f,.011f,.051f},trim);
                g.box({.493f,s*.107f,.404f},{.121f,.047f,.023f},trim);
                g.tube({-.155f,s*.116f,.095f},{.153f,s*.116f,.095f},.013f,Seal,n);
            }
        }
        if (!detail) {
            g.tube({-.102f,0,.427f},{-.102f,0,.455f},.041f,Seal,n);
            g.torus({-.102f,0,.456f},Up,.023f,.004f,Alloy,n,5);
            for (int i=0;i<4;++i) g.box({-.188f,(i-1.5f)*.026f,.444f},{.025f,.012f,.012f},lit(0x91ffd9,1.7f));
        }
        break;
    case Craft::Mavic3Pro:
        // Broad front shoulders, tucked rear hinges, and two telephotos over the wide lens.
        spine(g,{{-.488f,.12f},{-.276f,.179f},{.13f,.179f},{.307f,.201f},{.443f,.117f}},
                {{-.488f,.328f},{-.231f,.403f},{.12f,.447f},{.31f,.429f},{.443f,.39f}},
                {{-.488f,.166f},{-.224f,.094f},{.094f,.11f},{.258f,.258f},{.443f,.302f}},
                3.4f,paint,trim,finish,detail);
        g.box({.381f,0,.228f},{.157f,.228f,.127f},Carbon);
        g.tube({.332f,0,.241f},{.332f,0,.316f},.075f,Titanium,n);
        for (float s : Sides) {
            const V3 pivot{.373f,.128f*s,.209f};
            g.tube({.373f,0,.209f},pivot,.042f,Dark,n);
            screw(g,pivot,Across*s,.017f,detail);
            sensor(g,{.496f,.053f*s,.242f},Forward,s>0 ? .043f : .038f,detail);
            sensor(g,{.414f,.154f*s,.356f},{1,.61f*s,0},.042f,detail);
            sensor(g,{-.478f,.127f*s,.334f},{-1,.55f*s,.24f},.033f,detail);
            for (float t : Sides) {
                const V3 root=t>0 ? V3{.247f,.167f*s,.287f} : V3{-.152f,.143f*s,.211f};
                const V3 hub=t>0 ? V3{.574f,.669f*s,.39f} : V3{-.574f,.569f*s,.445f};
                const V3 end=axle(hub,.534f,t*s,2);
                g.tube(root-Up*.064f,root+Up*.053f,.082f,paint,n);
                g.tube(root+Up*.053f,root+Up*.058f,.066f,Carbon,n);
                screw(g,root+Up*.058f,Up,.026f,detail);
                g.beam(root,end,.115f,.079f,paint);
                g.beam(lerp(root,end,.71f),lerp(root,end,.776f),.118f,.083f,trim);
                if (detail<2) {
                    g.beam(root-Up*.041f,end-Up*.041f,.08f,.016f,Carbon);
                    g.tube(lerp(root,end,.81f),end,.059f,paint,n);
                }
            }
            // Antennas in the two long forward legs and short rubber shoes under the battery.
            const V3 foot{.53f,.663f*s,.017f};
            g.beam(foot,{.585f,.67f*s,.226f},.089f,.094f,paint);
            g.box(foot,{.139f,.084f,.034f},Seal);
            g.box({-.284f,.102f*s,.075f},{.149f,.061f,.105f},paint);
            g.box({-.284f,.102f*s,.016f},{.154f,.065f,.032f},Seal);
            if (detail<2) {
                g.box({-.269f,.177f*s,.249f},{.132f,.019f,.083f},Seal);
                g.box({-.269f,.188f*s,.249f},{.101f,.01f,.054f},Titanium);
                g.box({.559f,.709f*s,.101f},{.063f,.009f,.018f},Carbon);
            }
        }
        if (!detail) {
            g.box({.455f,0,.301f},{.032f,.141f,.026f},Carbon);
            g.text({.472f,0,.301f},-Across,Up,"HASSELBLAD",.017f,tape);
            for (int i=0;i<4;++i) g.box({-.491f,(i-1.5f)*.032f,.204f},{.013f,.017f,.016f},lit(0x94ffd0,1.5f));
        }
        break;
    case Craft::Inspire3:
        // Long twin spars, each carried on a pair of parallel links. In the landing stance
        // the four motor pylons reach the ground and frame the separate X9 gimbal.
        spine(g,{{-.804f,.154f},{-.52f,.227f},{.08f,.181f},{.41f,.227f},{.754f,.096f}},
                {{-.804f,.91f},{-.427f,1.016f},{.262f,1.096f},{.544f,1.054f},{.754f,.92f}},
                {{-.804f,.716f},{-.382f,.604f},{.273f,.62f},{.754f,.781f}},2.85f,paint,trim,finish,detail);
        g.tube({.334f,0,.49f},{.334f,0,.703f},.101f,Carbon,n);
        g.tube({.334f,0,.558f},{.334f,0,.607f},.149f,Titanium,n);
        g.tube({.334f,0,.524f},{.334f,0,.556f},.131f,trim,n);
        g.box({.354f,0,.321f},{.281f,.274f,.266f},Dark);
        g.tube({.466f,0,.321f},{.708f,0,.321f},.137f,Seal,n);
        g.tube({.586f,0,.321f},{.62f,0,.321f},.143f,Titanium,n);
        sensor(g,{.737f,0,.321f},Forward,.111f,detail);
        // Front and rear RTK antenna covers sit nearly flush with the spine.
        g.ellipsoid({-.557f,0,.986f},{.103f,.096f,.03f},Carbon,n,n/2);
        g.ellipsoid({.44f,0,1.055f},{.103f,.096f,.034f},Carbon,n,n/2);
        for (float s : Sides) {
            const V3 pivot{.33f,.183f*s,.321f},outer{0,.956f*s,.662f};
            g.tube({.33f,0,.321f},pivot,.086f,Carbon,n);
            g.beam(pivot,{.33f,.073f*s,.517f},.051f,.064f,Carbon);
            screw(g,pivot,s*Across,.032f,detail);
            g.tube({-.755f,.956f*s,.662f},{.755f,.956f*s,.662f},.059f,Carbon,n);
            g.box(outer,{.257f,.161f,.157f},paint);
            sensor(g,outer+Across*(.112f*s),Across*s,.041f,detail);
            g.box({-.528f,.116f*s,.805f},{.487f,.211f,.297f},tone(paint,.78f));
            g.box({-.764f,.116f*s,.823f},{.061f,.194f,.202f},Carbon);
            for (float t : Sides) {
                const V3 hinge{.112f*t,.177f*s,.861f},joint=outer+Forward*(.066f*t);
                g.tube(hinge,joint,.049f,Carbon,n);
                g.tube(hinge,lerp(hinge,joint,.20f),.068f,paint,n);
                g.tube(lerp(hinge,joint,.77f),joint,.057f,Titanium,n);
                const V3 hub{.755f*t,.956f*s,.856f};
                const V3 end=axle(hub,.718f,t*s,2);
                const V3 foot{.64f*t,.958f*s,.031f};
                g.tube(end,{end.x,end.y,.493f},.093f,paint,n);
                g.beam({end.x,end.y,.536f},foot,.084f,.128f,Carbon);
                g.beam({end.x,end.y,.536f},lerp(end,foot,.54f),.096f,.144f,paint);
                g.box(foot,{.264f,.127f,.062f},Seal);
                g.box(foot+Up*.041f,{.196f,.102f,.036f},paint);
                sensor(g,end+V3{.112f*t,0,-.094f},Forward*t,.041f,detail);
                if (detail<2) {
                    g.tube(joint+Forward*(.065f*t),joint+Forward*(.131f*t),.068f,trim,n);
                    g.tube(hinge-Up*.135f,joint-Up*.087f,.021f,Alloy,n);
                    g.tube(joint-Up*.09f,joint,.028f,Dark,n);
                    g.tube(end-Forward*(.145f*t),end-Forward*(.234f*t),.072f,Titanium,n);
                    screw(g,foot+Up*.061f,Up,.014f,detail);
                    screw(g,{.092f*t,1.037f*s,.662f},s*Across,.023f,detail);
                }
            }
            if (!detail) {
                g.text({-.499f,.224f*s,.814f},s*Forward,Up,"TB51",.046f,tape);
                for (int i=0;i<4;++i) g.box({-.795f,(.092f+.022f*i)*s,.866f},{.016f,.013f,.029f},lit(0x96ffd7,1.2f));
            }
        }
        if (!detail) for (int i=0;i<14;++i) {
            const V3 a{.496f+.006f*i,0,.321f};
            g.tube(a,a+Forward*.003f,.14f,Dark,n);
        }
        break;
    case Craft::DJIFPV:
        // The battery forms the heel. The teardrop canopy and swept high rear motors
        // give this quad a nose-down stance even when the lens is level.
        spine(g,{{-.478f,.132f},{-.291f,.209f},{-.031f,.252f},{.215f,.205f},{.393f,.12f}},
                {{-.478f,.47f},{-.234f,.647f},{.053f,.683f},{.226f,.632f},{.393f,.529f}},
                {{-.478f,.254f},{-.212f,.135f},{.181f,.147f},{.393f,.279f}},2.26f,paint,trim,finish,detail);
        g.ellipsoid({.097f,0,.594f},{.32f,.222f,.226f},finish ? paint : glass(0x303d43),n*2,n);
        g.box({-.25f,0,.179f},{.409f,.317f,.287f},Carbon);
        g.box({-.272f,0,.038f},{.369f,.322f,.076f},Seal);
        g.box({-.455f,0,.166f},{.048f,.281f,.206f},paint);
        for (float s : Sides) {
            const V3 front=axle({.46f,.64f*s,.467f},.418f,s,3);
            const V3 back=axle({-.46f,.64f*s,.714f},.418f,-s,3);
            arm({.187f,.123f*s,.239f},front,.129f);
            arm({-.189f,.136f*s,.353f},back,.147f);
            const V3 foot{.41f,.65f*s,.022f};
            g.beam(front,foot,.093f,.11f,paint);
            g.box(foot,{.168f,.093f,.044f},Seal);
            g.beam(back,back-Up*.136f,.097f,.116f,Carbon);
            g.box(back-Up*.134f,{.097f,.094f,.026f},Running);
            // The twin running lights sweep over the forward obstacle sensors.
            const V3 brow{.353f,.17f*s,.542f},browEnd{.41f,.059f*s,.502f};
            g.beam(brow,browEnd,.052f,.075f,Seal);
            g.beam(brow+Forward*.026f,browEnd+Forward*.026f,.018f,.027f,lit(finish ? trim.color : 0x50ffe0,2.15f));
            g.beam(brow,{.14f,.211f*s,.607f},.063f,.081f,Carbon);
            sensor(g,{.348f,.162f*s,.275f},{1,.44f*s,0},.041f,detail);
            g.tube({.367f,0,.378f},{.367f,.146f*s,.378f},.061f,Carbon,n);
            screw(g,{.367f,.146f*s,.378f},s*Across,.027f,detail);
            if (detail<2) {
                g.box({-.35f,.158f*s,.165f},{.133f,.026f,.083f},paint);
                g.beam({.464f,.652f*s,.203f},{.456f,.652f*s,.154f},.101f,.106f,Carbon);
                g.tube({-.36f,.159f*s,.362f},{-.457f,.093f*s,.385f},.023f,Seal,n);
                for (int i=0;i<4;++i) g.box({-.38f+.022f*i,.187f*s,.464f+.012f*i},{.011f,.03f,.073f},Seal);
            }
        }
        if (!detail) {
            g.tube({-.471f,0,.192f},{-.486f,0,.192f},.045f,Carbon,n);
            for (int i=0;i<4;++i) g.box({-.481f,.036f*(i-1.5f),.11f},{.014f,.023f,.016f},lit(0x79ffa3,1.4f));
        }
        break;
    case Craft::Mark5:
        // Squashed X with an exposed controller stack between carbon plates, an O3 cage
        // up front and a strapped LiPo. The motor pads double as soft landing shoes.
        g.box({-.011f,0,.082f},{.594f,.177f,.016f},Carbon);
        g.box({-.022f,0,.249f},{.547f,.172f,.015f},Carbon);
        g.box({.028f,0,.062f},{.303f,.195f,.023f},Titanium);
        for (int i=0;i<3;++i) {
            const float z=.116f+.043f*i;
            g.box({.039f,0,z},{.173f,.16f,.013f},i==1 ? Mat{0x23514c} : Dark);
            g.box({.035f,0,z+.012f},{.068f,.075f,.016f},Seal);
            if (!detail) for (float s : Sides) for (int k=0;k<6;++k)
                g.box({-.032f+.024f*k,.075f*s,z+.005f},{.014f,.012f,.017f},Copper);
        }
        g.box({-.179f,0,.164f},{.169f,.127f,.079f},Titanium);
        cell({-.048f,0,.358f},{.39f,.169f,.194f});
        g.box({.274f,0,.179f},{.081f,.137f,.112f},Seal);
        g.tube({-.291f,0,.208f},{-.503f,0,.429f},.015f,Seal,n);
        g.cone({-.462f,0,.386f},{-.535f,0,.464f},.029f,.038f,paint,n);
        g.ellipsoid({-.535f,0,.464f},{.037f,.037f,.035f},Carbon,n,n/2);
        for (float s : Sides) {
            g.beam({.165f,.081f*s,.092f},{.266f,.083f*s,.217f},.03f,.077f,paint);
            g.beam({.195f,.081f*s,.238f},{.299f,.083f*s,.208f},.03f,.043f,paint);
            g.tube({.28f,0,.17f},{.28f,.096f*s,.17f},.044f,paint,n);
            screw(g,{.28f,.097f*s,.17f},s*Across,.023f,detail);
            whip({-.257f,.067f*s,.188f},{-.423f,.195f*s,.316f},.007f);
            for (float x : {-.257f,-.081f,.14f,.212f}) {
                const V3 post{x,.071f*s,.089f};
                g.tube(post,post+Up*.155f,.012f,paint,n);
                screw(g,post+Up*.167f,Up,.013f,detail);
            }
            for (float t : Sides) {
                const V3 hub{.377f*t,.447f*s,.177f},root{.063f*t,.024f*s,.066f};
                const V3 pad{hub.x,hub.y,.068f};
                motor(out,hub,.336f,s*t,3,paint,finish ? trim : Pale,detail,false,false,&paint);
                g.beam(root,pad,.085f,.026f,Carbon);
                g.tube(pad-Up*.022f,pad+Up*.025f,.079f,paint,n);
                g.cone({pad.x,pad.y,0},pad-Up*.019f,.036f,.061f,Seal,n);
                g.beam(lerp(root,pad,.47f),lerp(root,pad,.62f),.091f,.034f,paint);
                if (detail<2) {
                    const V3 lift=Up*.026f;
                    for (int k=-1;k<=1;++k) {
                        const V3 a=lerp(root,pad,.16f)+lift+Across*(k*.013f);
                        g.tube(a,pad+lift,.005f,k ? Seal : Copper,6);
                    }
                    screw(g,lerp(root,pad,.26f)+Up*.014f,Up,.013f,detail);
                    screw(g,pad+V3{0,.065f*s,.025f},Up,.009f,detail);
                }
            }
            if (detail<2) {
                const V3 socket{-.244f,.067f*s,.272f},bend{-.343f,.093f*s,.329f};
                const Mat jacket=s>0 ? enamel(0xd93523) : Seal;
                g.tube(socket,bend,.013f,jacket,n);
                g.tube(bend,{-.231f,s*.068f,.392f},.013f,jacket,n);
                g.box(socket,{.042f,.035f,.061f},enamel(0xf3b32c));
                g.text({-.043f,.087f*s,.397f},s*Forward,Up,"6S",.033f,tape);
            }
        }
        break;
    case Craft::FlyCart30:
        // Four coaxial drive units. A diagonal carbon tube enters the fixed centre collar
        // between the two counter-rotating blades. Keep the cargo cage inboard of the lower discs.
        spine(g,{{-.531f,.122f},{-.371f,.214f},{-.032f,.235f},{.298f,.207f},{.454f,.142f}},
                {{-.531f,.715f},{-.231f,.79f},{.206f,.801f},{.454f,.744f}},
                {{-.531f,.553f},{-.235f,.479f},{.217f,.486f},{.454f,.581f}},4.2f,paint,trim,finish,detail);
        rails(1.04f,.374f,.563f,.178f,.029f);
        g.box({0,0,.265f},{.649f,.463f,.351f},rubber(0x303840));
        g.box({0,0,.443f},{.676f,.479f,.051f},paint);
        g.box({0,0,.097f},{.672f,.484f,.035f},Titanium);
        g.box({0,0,.482f},{.462f,.358f,.066f},Carbon);
        // Opposed upper and lower radars and paired RTK receivers on short masts.
        for (float t : Sides) {
            const V3 radar=t>0 ? V3{.33f,0,.794f} : V3{-.44f,0,.512f};
            g.tube(radar-Up*(t*.063f),radar+Up*(t*.017f),.13f,Dark,n);
            g.cone(radar+Up*(t*.016f),radar+Up*(t*.055f),.132f,.096f,paint,n);
            g.tube(radar+Up*(t*.055f),radar+Up*(t*.062f),.092f,Seal,n);
            g.box({.326f*t,0,.27f},{.021f,.338f,.195f},Carbon);
            g.box({.339f*t,0,.27f},{.018f,.237f,.069f},trim);
            for (float s : Sides) {
                const V3 mast{.713f*t,.855f*s,.623f},root{.21f*t,.164f*s,.63f};
                axle(mast+Up*.21f,.6875f,t*s,2);
                axle(mast-Up*.21f,.6875f,-t*s,2,false,true);
                g.tube(mast-Up*.048f,mast+Up*.048f,.139f,Carbon,n);
                g.tube(root,mast,.049f,Carbon,n);
                g.tube(root,lerp(root,mast,.27f),.072f,paint,n);
                g.tube(lerp(root,mast,.24f),lerp(root,mast,.31f),.074f,trim,n);
                g.tube(lerp(root,mast,.76f),mast,.059f,Titanium,n);
                const V3 hinge=lerp(root,mast,.16f);
                g.tube(hinge-Up*.076f,hinge+Up*.076f,.057f,Carbon,n);
                screw(g,hinge+Up*.076f,Up,.024f,detail);
                const V3 edge{.309f*t,.228f*s,.259f};
                g.box(edge,{.04f,.042f,.348f},Titanium);
                g.box(edge+Up*.125f,{.058f,.053f,.085f},Seal);
                if (detail<2) {
                    g.box(edge+Up*.13f,{.044f,.059f,.04f},trim);
                    g.tube(lerp(root,mast,.67f),lerp(root,mast,.704f),.054f,Alloy,n);
                    g.tube(root+Up*.052f,mast+Up*.052f,.012f,Seal,n);
                    screw(g,edge+Across*(.021f*s),s*Across,.012f,detail);
                }
            }
        }
        for (float s : Sides) {
            sensor(g,{.473f,.132f*s,.638f},{1,.3f*s,-.08f},.035f,detail);
            const V3 post{-.066f,.159f*s,.752f};
            g.tube(post,post+Up*.156f,.023f,Carbon,n);
            g.cone(post+Up*.135f,post+Up*.176f,.054f,.069f,Titanium,n);
            g.ellipsoid(post+Up*.173f,{.069f,.069f,.024f},paint,n,n/2);
            g.box({-.089f,.135f*s,.737f},{.432f,.21f,.168f},tone(paint,.77f));
            g.box({-.085f,.235f*s,.749f},{.211f,.029f,.048f},Seal);
            if (detail==2) continue;
            g.box({0,.235f*s,.269f},{.311f,.02f,.117f},paint);
            if (!detail) {
                g.text({0,.246f*s,.267f},s*Forward,Up,"FLYCART 30",.041f,tape);
                for (int i=0;i<4;++i) g.box({-.137f+.034f*i,.25f*s,.749f},{.019f,.008f,.012f},lit(0xb0ff83,1.6f));
            }
        }
        break;
    default: break;
    }
}

} // namespace night

#include "NSAircut.h"
#include "NSCoachwork.h"

namespace night {
namespace {

using airwork::tone;

constexpr Mat FalconSeal{0x222b32,.54f};
constexpr Mat FalconTrim{0x394856,.36f,.22f,0,Surface::Paint};
constexpr Mat FalconAlloy=steel(0xaab1b3,.32f);
constexpr int FalconHullArcs=22,FalconDeckArcs=5;

// One quadrant, from the centreline to the chine. The round engine case flattens
// out into the wing glove, then contracts to a circular section at the radome.
V3 falconHull(float x,float v,float side) {
    const float breadth=section(x,{{-4.40f,.663f},{-4,.74f},{-3.45f,.89f},{-2.7f,1.06f},
        {-1.58f,1.16f},{-.80f,1.36f},{1.34f,1.40f},{2.27f,1.37f},{2.86f,1.25f},{3.96f,.89f},
        {4.9f,.68f},{5.7f,.565f},{6.72f,.435f},{7.4f,.368f},{8.18f,.25f},{8.85f,.082f},{9.06f,.027f}});
    const float waist=section(x,{{-4.4f,1.8f},{-2,1.85f},{1,1.84f},{4,1.79f},{6.72f,1.73f},{9.06f,1.49f}});
    const float crown=side>0 ? section(x,{{-4.4f,2.463f},{-3,2.53f},{-1.8f,2.54f},{1.23f,2.50f},
        {3.06f,2.57f},{4.38f,2.39f},{5.62f,2.26f},{6.72f,2.145f},{7.7f,1.96f},{8.55f,1.73f},{9.06f,1.517f}})
        : section(x,{{-4.4f,1.137f},{-3.1f,1.04f},{-1.85f,.96f},{-.56f,.821f},{.84f,.80f},
        {1.9f,.92f},{2.85f,1.32f},{3.94f,1.56f},{4.82f,1.565f},{5.78f,1.414f},{6.72f,1.325f},
        {7.74f,1.334f},{8.56f,1.39f},{9.06f,1.463f}});
    const float blend=smooth(-4.4f,-1.7f,x)*(1-smooth(5.4f,6.72f,x));
    const float a=.5f*Pi*v;
    const float c=v==1 ? 0.f : std::cos(a);
    const float shoulder=section(x,{{-4.4f,1},{-3,1.64f},{-1.6f,2.75f},{.6f,4.75f},
        {2.45f,5.35f},{4.1f,2.52f},{5.2f,1.43f},{6.72f,1}});
    const float doors=side<0 ? smooth(-1.26f,-.45f,x)*(1-smooth(.90f,1.96f,x)) : 0.f;
    const float profile=lerp(c,std::pow(c,shoulder-1.32f*doors),blend*.91f);
    return {x,breadth*std::sin(a),lerp(waist,crown,profile)};
}

float falconSill(float x) {
    constexpr float end=float(FalconDeckArcs)/FalconHullArcs;
    return section(x,{{3.02f,.02f},{3.37f,end},{3.82f,.33f},{4.78f,.448f},
        {5.38f,.472f},{5.94f,.40f},{6.28f,.249f},{6.32f,end},{6.46f,.028f}});
}

void falconFuselage(Geo g,Mat paint,int detail) {
    const int arcs=detail==0 ? FalconHullArcs : detail==1 ? 8 : 5;
    const Mat radome{0x626e78,.51f,.09f};
    for (float side : {-1.f,1.f}) {
        const Mat enamel=side>0 ? paint : tone(paint,1.14f);
        const auto panel=[&](float begin,float end,int steps,Mat finish) {
            skin(g,finish,steps,arcs,[&](float u,float v) {
                return falconHull(lerp(begin,end,u),v,side);
            },side<0);
        };
        panel(-4.4f,-4.23f,2,steel(0x6f706e,.47f));
        panel(-4.23f,-3.48f,detail==0 ? 5 : detail==1 ? 2 : 1,tone(enamel,.89f,.06f));
        panel(-3.48f,3.37f,detail==0 ? 40 : detail==1 ? 12 : 7,enamel);
        const Mat forward=tone(enamel,1.065f);
        if (detail==0) {
            if (side>0) {
                // The deck replaces the hull under the glass and shares its edge with the sill.
                for (bool deck : {false,true}) {
                    const int count=deck ? FalconDeckArcs : arcs-FalconDeckArcs;
                    skin(g,deck ? Mat{0x181e23,.78f} : forward,24,count,[&](float u,float v) {
                        const float x=lerp(3.37f,6.32f,u),sill=falconSill(x);
                        V3 p=falconHull(x,deck ? sill*v : lerp(sill,1.f,v),1);
                        if (deck) p.z-=.16f*(1-v*v)*smooth(3.37f,4.18f,x)*smooth(6.32f,5.72f,x);
                        return p;
                    });
                }
            } else panel(3.37f,6.32f,24,forward);
            panel(6.32f,6.692f,3,forward);
        } else panel(3.37f,6.692f,detail==1 ? 6 : 4,forward);
        panel(6.692f,6.72f,1,FalconSeal);
        panel(6.72f,9.06f,detail==0 ? 18 : detail==1 ? 6 : 4,radome);
        if (detail) continue;
        const Mat seam=tone(enamel,.72f,.09f);
        const auto trace=[&](float x0,float x1,float v0,float v1,int nx,int nv,Mat material) {
            skin(g,material,nx,nv,[&](float u,float v) {
                const float angle=lerp(v0,v1,v);
                const V3 p=falconHull(lerp(x0,x1,u),angle,side);
                return p+V3{0,angle,side*(1-angle)}*.007f;
            },side<0);
        };
        for (float x : {-3.48f,-1.52f,.56f,2.27f,3.32f})
            trace(x,x+.029f,0,.94f,1,arcs,seam);
        trace(-3.48f,2.27f,.195f,.209f,36,1,seam);
        trace(-1.52f,2.27f,.43f,.442f,24,1,seam);
        if (side>0) {
            // Flush spine panels and the recessed dorsal fuel door.
            for (float x : {1.40f,2.f}) trace(x,x+.04f,0,.133f,1,4,FalconTrim);
            trace(1.44f,2.f,.116f,.133f,5,1,FalconTrim);
            trace(1.44f,2.f,0,.116f,5,4,tone(paint,.81f,.09f));
            for (float x : {-1.25f,-.86f,-.47f}) {
                trace(x,x+.14f,.265f,.348f,2,3,tone(paint,.77f,.08f));
                trace(x+.14f,x+.18f,.265f,.348f,1,3,FalconTrim);
            }
        }
    }
}

// A single uninterrupted forward bubble. The bow is behind the pilot's head.
void falconCanopy(Geo g,Mat paint,int detail) {
    const int arcs=detail==0 ? 20 : detail==1 ? 8 : 4;
    const auto canopy=[](float x,float v) {
        const float top=section(x,{{3.02f,2.52f},{3.56f,2.685f},{4.15f,2.84f},{4.80f,2.91f},
            {5.26f,2.875f},{5.78f,2.705f},{6.16f,2.46f},{6.46f,2.125f}});
        const V3 rim=falconHull(x,falconSill(x),1);
        const float angle=1.77f*v;
        return V3{x,rim.y*std::sin(angle)/std::sin(1.77f),
            lerp(rim.z-.027f,top,(std::cos(angle)-std::cos(1.77f))/(1-std::cos(1.77f)))};
    };
    const auto band=[&](float x0,float x1,int steps,Mat material) {
        skin(g,material,steps,arcs,[&](float u,float v){return canopy(lerp(x0,x1,u),v*.87f);});
        skin(g,FalconSeal,steps,1,[&](float u,float v){return canopy(lerp(x0,x1,u),.87f+.026f*v);});
        skin(g,paint,steps,3,[&](float u,float v){return canopy(lerp(x0,x1,u),.896f+.104f*v);});
    };
    Mat smoke=clear(92);
    smoke.color=0x25221b;
    band(3.02f,3.37f,4,paint);
    band(3.37f,4.09f,detail ? 3 : 11,detail ? glass(0x393d40,.6f) : smoke);
    band(4.09f,4.12f,1,FalconSeal);
    band(4.12f,4.22f,2,paint);
    band(4.22f,4.245f,1,FalconSeal);
    band(4.245f,6.29f,detail==0 ? 30 : detail==1 ? 9 : 5,detail ? glass(0x514939,.68f) : smoke);
    band(6.29f,6.32f,1,FalconSeal);
    band(6.32f,6.46f,4,paint);
    if (detail==0) for (int i=0;i<11;++i)
        g.ellipsoid(canopy(3.64f+i*.229f,.935f),{.011f,.008f,.011f},FalconAlloy,6,3);
}

// The inlet has a shallow roof under the splitter and a much deeper lower arc.
// Use the same D-section on both sides of the rolled lip and down the throat.
void falconIntake(Geo g,Mat paint,int detail) {
    const int arcs=detail==0 ? 36 : detail==1 ? 14 : 8;
    const auto duct=[](float x,float width,float roof,float floor,float v) {
        const float c=std::cos(Pi*v),s=v==1 ? 0.f : std::sin(Pi*v);
        const float level=lerp(floor,roof,.695f);
        const float shape=c>0 ? c*(1.42f-.42f*c*c) : c;
        return V3{x+.105f*c*smooth(4.18f,4.72f,x),width*s,
                  level+(c>0 ? roof-level : level-floor)*shape};
    };
    const Mat underside=tone(paint,1.14f);
    const auto scoop=[&](float x,float v) {
        const float width=section(x,{{.45f,.48f},{1.5f,.70f},{2.73f,.731f},{4,.675f},{4.72f,.645f}});
        const float roof=section(x,{{.45f,1.57f},{2.7f,1.84f},{3.87f,1.74f},{4.46f,1.532f},{4.72f,1.46f}});
        const float floor=section(x,{{.45f,.88f},{1.52f,.79f},{2.49f,.82f},{4,.90f},{4.72f,.913f}});
        return duct(x,width,roof,floor,v);
    };
    const auto casing=[&](float a,float b,int steps,Mat finish) {
        skin(g,finish,steps,arcs,[&](float u,float v){return scoop(lerp(a,b,u),v);});
    };
    casing(.45f,4.41f,detail==0 ? 23 : 7,underside);
    casing(4.41f,4.45f,1,tone(paint,.65f,.1f));
    casing(4.45f,4.72f,detail ? 1 : 3,tone(paint,1.03f,-.04f));
    const auto lip=[&](float u,float v) {
        const float t=.5f-.5f*std::cos(Pi*u);
        return duct(4.72f+.043f*std::sin(Pi*u),.645f-.059f*t,1.46f-.047f*t,.913f+.061f*t,v);
    };
    skin(g,FalconAlloy,detail ? 2 : 4,arcs,[&](float u,float v){return lip(.57f*u,v);});
    skin(g,steel(0x62696c,.45f),detail ? 2 : 4,arcs,[&](float u,float v){return lip(.57f+.43f*u,v);});
    const auto throat=[&](float u,float v) {
        return duct(4.72f-1.46f*u,.586f-.118f*u,1.413f-.022f*u,.974f+.125f*u*u,v);
    };
    skin(g,Mat{0x4b5358,.69f},3,arcs,[&](float u,float v){return throat(.13f*u,v);});
    skin(g,Mat{0x272f34,.78f},2,arcs,[&](float u,float v){return throat(.13f+.19f*u,v);});
    skin(g,Mat{0x10151b,.86f},3,arcs,[&](float u,float v){return throat(.32f+.68f*u,v);});
    for (int i=0;i<arcs;++i)
        g.tri({3.26f,0,1.26f},throat(1,float(i+1)/arcs),throat(1,float(i)/arcs),Mat{0x080b0d,.98f});
}

// Full circumference. A dark backing sleeve shows between the overlapping
// external turkey feathers, with pale heat shields down inside the nozzle.
void falconNozzle(Geo g,int detail) {
    constexpr int petals=16;
    const int slices=detail ? 1 : 5;
    const int around=petals*slices;
    const auto point=[](float x,float r,float angle) {
        return V3{x,r*std::sin(angle),1.8f+r*std::cos(angle)};
    };
    const auto ring=[&](V2 start,V2 end,Mat m) {
        skin(g,m,1,around,[&](float u,float v) {
            const V2 p=lerp(start,end,u);
            return point(p.x,p.y,Tau*v);
        });
    };
    ring({-4.43f,.652f},{-4.4f,.663f},steel(0x393938));
    ring({-4.51f,.651f},{-4.43f,.652f},steel(0x918678));
    ring({-5.1f,.535f},{-4.51f,.651f},detail ? steel(0x716a62,.42f) : steel(0x373333,.51f));
    ring({-5.1f,.49f},{-5.1f,.535f},steel(0x938477));
    ring({-4.5f,.422f},{-5.1f,.49f},Mat{0x50443c,.66f,.32f});
    ring({-4.04f,.46f},{-4.5f,.422f},Mat{0x201c1a,.71f});
    if (!detail) for (int i=0;i<petals;++i) {
        const auto plate=[&](float u,float v) {
            const float t=.5f-std::abs(v-.5f);
            const float x=-5.095f+.564f*u+.098f*std::max(0.f,.25f-t)*(1-u);
            const float radius=.535f+.197f*(x+5.1f)+.007f+.012f*t;
            return point(x,radius,Tau*(i+.04f+.92f*v)/petals);
        };
        skin(g,steel(i%2 ? 0x81786d : 0x706b67,.4f),2,slices,plate);
        for (float edge : {0.f,1.f})
            skin(g,steel(0x484440,.52f),2,1,[&](float u,float v) {
                const V3 p=plate(u,edge);
                return lerp(p,V3{p.x,0,1.8f},v*.032f);
            },edge==0);
        skin(g,steel(0xa39885,.41f),1,slices,[&](float u,float v) {
            return lerp(point(-5.1f,.53f,Tau*(i+.04f+.92f*v)/petals),plate(0,v),u);
        });
        skin(g,steel(0x57504b),1,slices,[&](float u,float v) {
            return lerp(plate(1,v),point(-4.51f,.647f,Tau*(i+.04f+.92f*v)/petals),u);
        });
        skin(g,Mat{0x998778,.62f,.18f},2,slices,[&](float u,float v) {
            return point(-4.51f-.58f*u,.418f+.066f*u,Tau*(i+.07f+.86f*v)/petals);
        });
        for (float v : {.19f,.81f})
            g.ellipsoid(plate(.855f,v),{.017f,.012f,.012f},FalconAlloy,7,4);
        const float a=Tau*i/petals;
        g.tube(point(-4.09f,.09f,a),point(-4.13f,.45f,a+.12f),.012f,steel(0x423831),5,false);
    }
    g.tube({-4.045f,0,1.80f},{-4.0f,0,1.80f},.47f,Mat{0x0b0b0c,.89f},around);
    if (detail==0) for (float r : {.12f,.24f,.36f})
        g.torus({-4.15f,0,1.8f},{1,0,0},r,.014f,steel(0x574938),48,6);
}

// Span runs outwards, chord aft. Keep a finite trailing edge and wrap the end
// faces separately so a control surface never borrows normals from its cap.
template<class Sample>
void falconFoil(Geo g,const Sample& sample,int spans,int chords,Mat top,Mat bottom) {
    for (float side : {-1.f,1.f}) {
        skin(g,side>0 ? top : bottom,spans,chords,[&](float u,float v) {
            return sample(u,v*v,side);
        },side<0);
    }
    for (float edge : {0.f,1.f}) {
        skin(g,edge==0 ? top : FalconTrim,spans,1,[&](float u,float v) {
            return sample(u,edge,2*v-1);
        },edge>0);
        skin(g,top,chords,1,[&](float u,float v) {
            return sample(edge,u*u,2*v-1);
        },edge==0);
    }
}

float falconProfile(float chord,float depth) {
    return .004f+depth*std::sqrt(chord)*(1-chord)*(1.52f-.55f*chord);
}

void falconWings(Aircraft& plane,Geo g,Geo rear,Geo body,Mat paint,int livery,int detail,const airwork::Coat& coat) {
    const int n=detail==0 ? 22 : detail==1 ? 8 : 4;
    const Mat belly=tone(paint,1.125f);
    constexpr float flapStart=.103f,flapEnd=.728f,flapDepth=.56f;
    const auto chord=[](float span){return 4.35f-3.49f*span;};
    const auto cuts=[&](float span) {
        const float width=chord(span),slat=.55f-.40f*span;
        return std::array{0.f,(slat-.016f)/width,(slat+.016f)/width,
                          1-(flapDepth+.024f)/width,1-(flapDepth-.024f)/width,1.f};
    };
    const auto wing=[&](float u,float c,float side) {
        const float y=lerp(.77f,4.91f,u);
        const float h=falconProfile(c,lerp(.172f,.043f,u));
        const float wash=.045f*u*u*(c-.4f);
        return V3{chord(u)*(1-c)-1.55f,y,1.841f-.022f*u+wash+side*h};
    };
    // Cut the sweep and the straight flaperon hinge into the skin. Their widths
    // stay constant in metres as the chord narrows.
    const Mat joint=tone(paint,.57f,.12f);
    const Mat leading=tone(paint,1.08f,-.045f),flap=tone(paint,.85f,.07f);
    const auto panels=[&](float start,float end,int spans,bool movable) {
        const auto band=[&](int i,int steps,Mat upper,Mat lower) {
            const auto point=[&](float u,float v,float side) {
                const float span=lerp(start,end,u);
                const auto edges=cuts(span);
                const float c=lerp(edges[i],edges[i+1],i==0 ? v*v : v);
                V3 p=wing(span,c,side);
                if (movable && i>=3) p.z-=side*.006f*(4*u*(1-u))*(i==3 ? v : 1-v);
                return p;
            };
            for (float side : {-1.f,1.f})
                skin(g,side>0 ? upper : lower,spans,steps,[&](float u,float v){return point(u,v,side);},side<0);
            if (start==0) skin(g,upper,steps,1,[&](float u,float v){return point(0,u,2*v-1);},true);
            if (end==1) skin(g,upper,steps,1,[&](float u,float v){return point(1,u,2*v-1);});
        };
        band(0,detail ? 2 : 6,leading,belly);
        band(1,1,joint,joint);
        band(2,detail ? 3 : 9,paint,belly);
        band(3,1,movable ? joint : paint,movable ? joint : belly);
        band(4,detail ? 1 : 4,movable ? flap : paint,movable ? paint : belly);
        for (float edge : {0.f,1.f})
            skin(g,edge==0 ? leading : FalconTrim,spans,1,[&](float u,float v) {
                return wing(lerp(start,end,u),edge,2*v-1);
            },edge>0);
    };
    if (detail==2) falconFoil(g,wing,n,n,paint,belly);
    else {
        panels(0,flapStart,detail ? 1 : 3,false);
        panels(flapStart,flapEnd,detail ? 3 : 13,true);
        panels(flapEnd,1,detail ? 1 : 5,false);
    }
    const auto tail=[](float u,float c,float side) {
        const float y=.94f+2.04f*u;
        const float lead=-2.61f-1.76f*u;
        const float rear=-5.18f+.219f*std::max(0.f,(u-.87f)/.13f);
        return V3{lerp(lead,rear,c),y,1.755f-.352f*u+side*falconProfile(c,lerp(.13f,.036f,u))};
    };
    falconFoil(rear,tail,detail ? 3 : 16,n,tone(paint,.94f,.035f),belly);
    const auto strake=[](float u,float c,float side) {
        const float h=side*falconProfile(c,.053f-.029f*u);
        return V3{lerp(-1.07f-.42f*u,-2.60f+.005f*u,c),.54f+.231f*u+h,1.34f-.79f*u+.292f*h+.20f*u*c};
    };
    falconFoil(body,strake,detail ? 1 : 3,detail ? 3 : 10,belly,belly);

    // Root booms carry the two halves of the closed clamshell airbrakes.
    const auto boom=[](float u,float c,float side) {
        const float x=lerp(1.32f,-4.92f,c);
        const float inner=section(x,{{-4.92f,.94f},{-4.21f,.72f},{-3.33f,.54f},{1.32f,.45f}});
        const float outer=section(x,{{-4.92f,1.072f},{-4.48f,1.126f},{-1.56f,1.17f},{1.32f,1.26f}});
        const float depth=section(x,{{-4.92f,.025f},{-4.22f,.127f},{-2.4f,.197f},{-.53f,.206f},{1.32f,.106f}});
        return V3{x,lerp(inner,outer,u),1.78f+.066f*c*(1-c)+side*depth*(1-.58f*u*u)};
    };
    Mesh booms;
    falconFoil({booms},boom,detail ? 2 : 8,detail ? 9 : 34,paint,belly);
    airwork::houses(booms,livery,detail,paint.color,coat);
    if (detail<2) { // Their ends open like a clam, one half up and one down.
        constexpr float hinge=-3.975f,middle=1.788f;
        constexpr Mat inside{0xb4bcb8,.62f,.1f};
        Mesh petals=airwork::carve(booms,airwork::prism(2,{{hinge,.3f},{hinge,1.5f},{-5.4f,1.5f},{-5.4f,.3f}}));
        const V3 a{hinge,.656f,middle},b{hinge,1.140f,middle},c{-4.915f,1.072f,middle},d{-4.915f,.94f,middle};
        for (float side : {1.f,-1.f}) {
            const Mesh shell=airwork::carve(petals,std::vector<airwork::Side>{{Up*side,side*middle}});
            Geo p=movingPart(plane,{hinge,.9f,middle+side*.10f},{0,1,0},{.brake=side*.85f});
            p.mesh.append(shell,p.frame);
            const V3 lip=Up*(side*.004f);
            if (side>0) p.quad(a+lip,b+lip,c+lip,d+lip,inside);
            else p.quad(d+lip,c+lip,b+lip,a+lip,inside);
            mirrorPart(plane);
        }
        body.quad(a-Up*.12f,a+Up*.12f,b+Up*.08f,b-Up*.08f,FalconSeal);
    }
    body.mesh.append(booms,body.frame);
    // Rounded tip fairing, clear of the red and green position lenses.
    g.ellipsoid({-1.09f,4.912f,1.82f},{.809f,.068f,.071f},FalconTrim,detail ? 8 : 24,detail ? 4 : 10);
    if (detail) return;
    const Mat line=tone(paint,.70f,.09f);
    for (float side : {1.f,-1.f}) {
        const V3 lift=Up*(side*.006f);
        for (float border : {flapStart,flapEnd})
            skin(g,joint,1,4,[&](float u,float v) {
                const float span=border+.008f*(u-.5f);
                return wing(span,1-flapDepth*(1-v)/chord(span),side)+lift;
            },side<0);
        for (float span : {.49f,flapEnd})
            skin(g,line,1,8,[&](float u,float v) {
                const float s=span+.006f*(u-.5f);
                const auto edges=cuts(s);
                return wing(s,lerp(edges[2],edges[3],v),side)+lift;
            },side<0);
        for (float c : {.34f,.56f}) skin(g,line,24,1,[&](float u,float v) { // Spars.
            const float s=lerp(.02f,.97f,u);
            return wing(s,c+.022f*v/chord(s),side)+lift;
        },side<0);
        skin(rear,line,15,1,[&](float u,float v) {
            return tail(.10f+.89f*u,.13f+.018f*v,side)+lift;
        },side<0);
        skin(body,joint,7,1,[&](float u,float v) {
                return boom(u,.69f+v*.006f,side)+lift;
            },side<0);
    }
    for (float u : {.34f,.69f,.943f}) {
        const V3 p=wing(u,1,0);
        g.tube(p,p+V3{-.16f,0,-.008f},.006f,FalconSeal,5);
    }
    for (float u : {.63f,.76f,.86f}) {
        const V3 p=tail(u,1,0);
        rear.tube(p,p+V3{-.15f,0,0},.006f,FalconSeal,5);
    }
}

// Only the starboard face of the centre fin and its broad dorsal fillet.
// Their caps return to the mirror plane.
void falconTail(Geo g,Mat paint,int detail) {
    const int n=detail==0 ? 22 : detail==1 ? 8 : 4;
    const auto fairing=[](float x,float v) {
        const float width=section(x,{{-4.68f,.12f},{-4.27f,.157f},{-3.32f,.187f},{-1.75f,.19f},{-.48f,.106f},{.1f,.017f}});
        const float top=section(x,{{-4.68f,2.88f},{-4.35f,2.925f},{-2.37f,2.94f},{-1.86f,2.907f},
            {-.93f,2.681f},{.1f,2.47f}});
        const float low=section(x,{{-4.68f,2.56f},{-4.14f,2.50f},{-3.52f,2.28f},{.1f,2.33f}});
        const float c=std::cos(Pi*v);
        return V3{x,v==1 ? 0.f : width*std::sin(Pi*v)*(1+.34f*c*c),lerp(low,top,.5f+.5f*c)};
    };
    skin(g,paint,n+5,n,[&](float u,float v){return fairing(lerp(-4.68f,.10f,u),v);});
    for (int i=0;i<n;++i)
        g.tri({-4.68f,0,2.72f},fairing(-4.68f,float(i)/n),fairing(-4.68f,float(i+1)/n),FalconTrim);

    const auto blade=[](float u,float c) {
        const float lead=lerp(-1.88f,-4.39f,u);
        const float rear=lerp(-4.365f,-5.56f,u);
        return V3{lerp(lead,rear,c),falconProfile(c,lerp(.154f,.047f,u)),lerp(2.77f,4.9f,u)};
    };
    const auto panel=[&](float lo,float hi,float start,float end,int steps,Mat finish) {
        skin(g,finish,detail ? 1 : 4,steps,[&](float u,float v) {
            const float chord=lerp(std::sqrt(start),std::sqrt(end),v);
            return blade(lerp(lo,hi,u),chord*chord);
        },true);
    };
    panel(0,.917f,0,.704f,n,paint);
    panel(0,.917f,.704f,.716f,1,FalconSeal);
    panel(0,.917f,.716f,1,detail ? 2 : 7,tone(paint,.925f));
    panel(.917f,.926f,0,1,n,FalconSeal);
    panel(.926f,.97f,0,1,n,FalconTrim);
    panel(.97f,.981f,0,1,n,tone(paint,1.41f));
    panel(.981f,1,0,1,n,FalconTrim);
    for (float edge : {0.f,1.f}) {
        skin(g,edge==1 ? FalconTrim : paint,detail ? 2 : 8,1,[&](float u,float v) {
            V3 p=blade(u,edge);
            p.y*=v;
            return p;
        },edge==0);
        skin(g,FalconTrim,n,1,[&](float u,float v) {
            V3 p=blade(edge,u*u);
            p.y*=v;
            return p;
        },edge==1);
    }
    if (detail) return;
    for (float u : {.255f,.625f})
        skin(g,tone(paint,.67f),1,n,[&](float a,float b) {
            return blade(u+.005f*a,.015f+.686f*b*b)+V3{0,.003f,0};
        },true);
    for (float x : {-4.22f,-3.64f,-2.52f,-1.81f})
        skin(g,FalconTrim,1,n,[&](float u,float v) {
            return fairing(x+.015f*u,v*.61f)+V3{0,.003f*v,.004f*(1-v)};
        });
    g.ellipsoid({-4.35f,.132f,2.745f},{.23f,.031f,.046f},FalconAlloy,12,6);
    for (float u : {.46f,.672f,.827f}) {
        const V3 p=blade(u,1);
        g.tube(p,p+V3{-.155f,0,0},.005f,FalconSeal,5);
    }
}

} // namespace

void f16(Aircraft& plane,Mat paint,int livery,int detail) {
    Geo g{plane.body};
    Mesh half,sheet,tail,fin;
    Geo starboard{half};
    falconFuselage(starboard,paint,detail);
    falconCanopy(starboard,paint,detail);
    if (!detail) airwork::lined(half,{3,-.1f,2.1f},{6.5f,.75f,3},.003f,FalconSeal);
    Mesh intake;
    falconIntake({intake},paint,detail);
    constexpr V2 bayLow{-.34f,.34f},bayHigh{1.38f,.88f};
    // The intake runs out inside the hull, where it would show in the main wheel bay.
    if (detail<2) airwork::carve(intake,airwork::prism(2,{bayLow,{bayHigh.x,bayLow.y},bayHigh,{bayLow.x,bayHigh.y}}));
    half.append(intake);
    constexpr airwork::Coat coat{9.5f,-5.56f,4.98f,{2.95f,4.9f},.8f};
    falconTail({fin},paint,detail);
    airwork::houses(half,livery,detail,paint.color,coat);
    falconWings(plane,{sheet},{tail},starboard,paint,livery,detail,coat);
    for (Mesh* part : {&sheet,&tail,&fin}) airwork::houses(*part,livery,detail,paint.color,coat);
    airwork::swing(plane,tail,{-4.15f,.94f,1.755f},{0,2.04f,-.352f},{.elevator=.42f,.aileron=.2f});
    if (detail<2) {
        const Mat cove=tone(paint,.42f,.2f);
        airwork::sawn(plane,sheet,airwork::prism(2,{{-.99f,1.196f},{-.99f,3.784f},{-2.6f,3.784f},{-2.6f,1.196f}}),
                      {-.99f,1.196f,1.839f},{-.99f,3.784f,1.834f},{.028f,.028f},{.aileron=.36f,.flap=-.4f},cove);
        mirrorPart(plane);
        // The fin is half a shell, so its rudder gets its other face here.
        airwork::sawn(plane,fin,airwork::prism(1,{{-3.784f,2.96f},{-5.09f,4.70f},{-7,4.70f},{-7,2.96f}}),
                      {-3.784f,0,2.96f},{-5.09f,0,4.70f},{.05f,.022f},{.rudder=.5f},cove);
        Mesh& rudder=plane.parts.back().mesh;
        rudder.append(airwork::mirrored(rudder));
        constexpr Mat white{0xb9c0bd,.6f,.1f};
        airwork::wheelBay(plane,half,{2.94f,0},{4.22f,.15f},.98f,.075f,white);
        airwork::wheelBay(plane,half,bayLow,bayHigh,1.25f,.40f,white,false);
    }
    half.append(sheet);
    half.append(fin);
    mirrorBody(g,half);
    if (!detail) airwork::tailCode(g,{-3.62f,.062f,3.62f},Up,livery,2,.26f);

    falconNozzle(g,detail);
    const int sides=detail==0 ? 20 : detail==1 ? 8 : 6;
    if (detail<2) g.beam({4.44f,0,.968f},{4.57f,0,1.425f},.032f,.078f,steel(0x717a7e,.48f));
    g.ellipsoid({4.52f,0,1.512f},{.34f,.23f,.097f},FalconSeal,sides,6);
    g.ellipsoid({4.57f,0,1.511f},{.276f,.53f,.023f},tone(paint,1.14f),sides,6);
    g.cone({9.052f,0,1.49f},{9.19f,0,1.49f},.031f,.016f,FalconAlloy,sides);
    g.cone({9.19f,0,1.49f},{9.50f,0,1.49f},.016f,.006f,steel(0x767b7c),sides);
    g.ellipsoid({-4.674f,0,2.798f},{.044f,.069f,.056f},glass(0xe5e2ce),sides,6);
    for (float side : {-1.f,1.f}) {
        const Mat lens=glass(side>0 ? 0x159374 : 0xb42c25,.31f);
        g.ellipsoid({-.49f,side*4.94f,1.82f},{.126f,.04f,.049f},lens,sides,8);
        g.ellipsoid({4.27f,side*.801f,1.79f},{.149f,.061f,.041f},lens,sides,6);
    }
}

constinit const Fittings F16Fit{{4,0,1.02f},{{{-5.10f,0,1.80f}}},.49f,{-.49f,4.94f,1.82f},{-4.7f,0,2.7f},
    {4.92f,0,2.65f},{0,.53f,1.27f},.23f,.34f,.49f,0x788795,0xff8d43,f16,{1.67f,2.49f,1.82f}};

} // namespace night

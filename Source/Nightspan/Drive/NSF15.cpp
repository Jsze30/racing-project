#include "NSAircraft.h"
#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat EagleJoint{0x3d4852,.59f}, EagleSeal{0x151e25,.56f}, EagleStrip{0xd6d6af,.46f};
constexpr Mat EagleBurner=steel(0x544e4b,.48f), EagleRib=steel(0x948d80,.36f);

Mat eagleTone(Mat paint,float value) {
    paint.color=tint(paint.color,value);
    return paint;
}

// A narrow strip following the skin between stations.
template<class Path>
void eagleLine(Geo g,Mat finish,int steps,Path path,float width=.016f) {
    V3 last=path(0);
    for (int i=1;i<=steps;++i) {
        const V3 next=path(float(i)/steps);
        g.beam(last,next,width,width,finish);
        last=next;
    }
}

// The forebody narrows behind the cockpit, then spreads into the saddle between the engines.
V3 eagleBody(float x,float angle) {
    const float width=section(x,{{-5.63f,.077f},{-4.3f,.46f},{-2.1f,.89f},{1.8f,1.03f},{3.6f,.82f},
                                 {5,.653f},{6.9f,.637f},{8.5f,.62f},{9.57f,.586f},{10.5f,.45f},{11.45f,.189f},{11.9f,.009f}});
    const float top=section(x,{{-5.63f,2.21f},{-3.6f,2.61f},{-1.6f,2.89f},{2.4f,3.04f},{4.32f,3.24f},
                               {5.15f,3.11f},{6.94f,2.91f},{8.51f,2.86f},{9.57f,2.62f},{10.8f,2.22f},{11.9f,1.75f}});
    const float base=section(x,{{-5.63f,2.08f},{-3.5f,1.63f},{.3f,1.35f},{4.4f,1.48f},{5.42f,1.5f},
                                {7.9f,1.52f},{9.57f,1.49f},{10.8f,1.53f},{11.9f,1.73f}});
    const float boxiness=.29f*smooth(9.62f,7.4f,x)*smooth(-5.63f,-1.4f,x);
    const float s=std::sin(angle),c=std::cos(angle);
    return {x,width*s*(1+boxiness*c*c),lerp(base,top,.5f+.5f*c*(1+boxiness*s*s))};
}

void eagleSpine(Geo g,Mat paint,int detail) {
    const int rings=detail==0 ? 24 : detail==1 ? 16 : 10;
    const auto shell=[&](float rear,float front,int steps,Mat finish) {
        skin(g,finish,steps,rings,[&](float u,float v) {
            return eagleBody(lerp(rear,front,u),Pi*v);
        });
    };
    shell(-5.63f,9.54f,detail==0 ? 68 : detail==1 ? 36 : 23,paint);
    shell(9.54f,9.57f,1,EagleJoint);
    shell(9.57f,11.9f,rings/2,eagleTone(paint,.79f));
    for (float x : {-5.63f,11.9f}) {
        const V3 middle=(eagleBody(x,0)+eagleBody(x,Pi))*.5f;
        for (int i=0;i<rings;++i) {
            const V3 a=eagleBody(x,Pi*i/rings),b=eagleBody(x,Pi*(i+1)/rings);
            if (x>0) g.tri(middle,b,a,EagleRib);
            else g.tri(middle,a,b,EagleJoint);
        }
    }

    // The canopy has a raised sill and a swept bow at the break in the windshield.
    const auto canopy=[](float x,float t) {
        const float width=section(x,{{4.32f,.065f},{4.76f,.35f},{5.63f,.463f},{6.76f,.495f},
                                     {7.56f,.458f},{8.23f,.312f},{8.74f,.032f}});
        const float crown=section(x,{{4.32f,3.21f},{4.73f,3.4f},{5.8f,3.60f},{6.75f,3.68f},
                                     {7.24f,3.63f},{7.62f,3.48f},{8.74f,2.75f}});
        const float rail=section(x,{{4.32f,3.05f},{5.6f,2.91f},{7.6f,2.77f},{8.74f,2.71f}});
        const float a=t*1.63f;
        return V3{x,width*std::sin(a),lerp(rail,crown,std::cos(a))};
    };
    const int bows=detail==0 ? 16 : detail==1 ? 10 : 6;
    const auto pane=[&](float rear,float front,int steps,Mat finish,float outset) {
        skin(g,finish,steps,bows,[&](float u,float v) {
            const float x=lerp(rear,front,u);
            const float rake=.163f*v*v*smooth(6.8f,7.56f,x)*smooth(8.6f,7.65f,x);
            return canopy(x+rake,v)+V3{0,std::sin(v*Pi*.5f),std::cos(v*Pi*.5f)}*outset;
        });
    };
    pane(4.32f,4.61f,4,paint,0);
    pane(4.61f,4.66f,1,EagleSeal,0);
    pane(4.66f,7.53f,bows*2,glass(0x233d4b,.65f),0);
    pane(7.53f,7.61f,3,EagleSeal,0);
    pane(7.61f,8.74f,bows,glass(0x344e58,.61f),0);
    pane(7.54f,7.6f,2,paint,.012f);
    skin(g,paint,bows*3,2,[&](float u,float v) {
        const V3 p=canopy(lerp(4.32f,8.74f,u),1);
        return p+V3{0,.025f*v,-.32f*v};
    });
    eagleLine(g,EagleSeal,bows*3,[&](float u){return canopy(lerp(4.6f,8.69f,u),1);},.043f);
    if (detail==2) return;
    eagleLine(g,paint,bows,[&](float u) {
        return canopy(lerp(7.58f,8.67f,u),.44f+.32f*u);
    },.03f);

    // Flush dorsal air brake, with a reveal following the shoulder on each side.
    const auto brake=[](float u,float v,float lift) {
        const float x=lerp(.66f,3.82f,u);
        const float edge=section(u,{{0,.48f},{.05f,.627f},{.71f,.625f},{.95f,.504f},{1,.415f}});
        return eagleBody(x,edge*v)+Up*lift;
    };
    skin(g,eagleTone(paint,.93f),24,8,[&](float u,float v){return brake(u,v,.017f);});
    eagleLine(g,EagleJoint,28,[&](float u){return brake(u,1,.018f);},.022f);
    for (float u : {0.f,1.f}) eagleLine(g,EagleJoint,8,[&](float v){return brake(u,v,.018f);},.022f);
    for (float x : {6.67f,8.39f,8.84f})
        eagleLine(g,EagleJoint,16,[&](float v){return eagleBody(x,lerp(.99f,2.59f,v));},.012f);
    for (float angle : {1.42f,2.16f})
        eagleLine(g,EagleJoint,17,[&](float u){return eagleBody(lerp(6.67f,9.54f,u),angle);},.012f);
    eagleLine(g,EagleStrip,8,[](float u){return eagleBody(lerp(7.18f,8.14f,u),1.83f);},.059f);
}

// Top centre, outside, keel, inside. A rounded rectangle at the splitter transitions
// to a circular titanium shroud aft. Only the lip projects forward of station 3.6.
V3 eagleDuct(float x,float t) {
    const float cy=section(x,{{-4.82f,.73f},{-2.1f,.81f},{.72f,.995f},{2.9f,1.055f},{4.32f,1.13f}});
    const float ry=section(x,{{-4.82f,.628f},{-3.5f,.705f},{-.4f,.81f},{1.67f,.737f},{3.5f,.528f},{4.32f,.421f}});
    const float top=section(x,{{-4.82f,2.778f},{-3.57f,2.91f},{.4f,2.88f},{3.08f,2.79f},{4.32f,2.79f}});
    const float base=section(x,{{-4.82f,1.522f},{-3.43f,1.32f},{-.34f,1.238f},{1.62f,1.265f},{3.82f,1.47f},{4.32f,1.52f}});
    const V2 d=dir(Tau*t);
    const float flat=smooth(-4.68f,3.6f,x);
    const float roundness=lerp(2.f,26.f,flat);
    const float norm=std::pow(std::pow(std::abs(d.x),roundness)+std::pow(std::abs(d.y),roundness),-1.f/roundness);
    const float vertical=d.x*norm,lateral=d.y*norm;
    const float rake=sat((x-3.6f)/.72f)*(.97f+.97f*vertical);
    return {x+rake,cy+ry*lateral,lerp(base,top,.5f+.5f*vertical)};
}

void eagleIntake(Geo g,Mat paint,int detail) {
    const int sides=detail==0 ? 40 : detail==1 ? 24 : 16;
    const auto fairing=[&](float rear,float front,int n,Mat finish) {
        skin(g,finish,n,sides,[&](float u,float v){return eagleDuct(lerp(rear,front,u),v);});
    };
    fairing(-4.82f,-4.5f,3,steel(0x706e69,.4f));
    fairing(-4.5f,-3.32f,sides/4,steel(0x918e87,.41f));
    fairing(-3.32f,3.6f,sides,paint);
    fairing(3.6f,4.32f,5,eagleTone(paint,.96f));

    const auto aperture=[](float v,float inset,float back) {
        const V3 p=eagleDuct(4.32f,v);
        return V3{p.x-back,lerp(p.y,1.13f,inset/.421f),lerp(p.z,2.155f,inset/.635f)};
    };
    // The intake rim is rolled inward. Its inner ceiling drops through two ramp angles.
    skin(g,steel(0x81878a,.38f),2,sides,[&](float u,float v) {
        return aperture(v,.047f*u,.058f*u*u);
    });
    const auto throat=[&](float u,float v) {
        const V3 a=aperture(v,.047f,.058f);
        const float h=(a.z-1.567f)/1.176f;
        const float drop=.155f*sat(2*u)+.244f*sat(2*u-1);
        return V3{lerp(a.x,3.25f,u),lerp(a.y,1.10f,.1f*u),a.z-drop*h+.051f*u};
    };
    for (int i=0;i<2;++i)
        skin(g,i==0 ? steel(0x4e5357,.59f) : EagleSeal,2,sides,[&](float u,float v) {
            return throat((i+u)*.5f,v);
        });
    for (int i=0;i<sides;++i)
        g.tri({3.25f,1.1f,1.98f},throat(1,float(i+1)/sides),throat(1,float(i)/sides),{0x070b0e});
    if (detail==2) return;
    for (float x : {-4.52f,-4.15f,-3.34f,-2.23f,1.68f,3.59f})
        eagleLine(g,EagleJoint,sides,[&](float v){return eagleDuct(x,v);},.018f);
    for (int i=0;i<9;++i) {
        const float x=3.676f+.032f*i;
        eagleLine(g,EagleJoint,6,[&](float v){return eagleDuct(x,lerp(-.093f,.093f,v));},.032f);
    }
    for (float v : {.36f,.555f}) eagleLine(g,EagleJoint,16,[&](float u) {
        return eagleDuct(lerp(-.32f,1.68f,u),v);
    });
    eagleLine(g,EagleJoint,12,[](float v){return eagleDuct(-.32f,lerp(.36f,.555f,v));});
}

// Each station stores trailing x, distance along the span, leading x. The hinge
// stays straight across chord changes. The two skins meet on finite edge faces.
template<class SurfacePoint>
void eagleFoil(Geo g,Mat paint,int detail,std::initializer_list<V3> stations,
               SurfacePoint point,float hingeDepth,bool vertical) {
    const int chord=detail==0 ? 16 : detail==1 ? 9 : 5;
    const auto edge=[&](V3 a,float u,float side) {
        const float depth=lerp(a.x,a.z,u);
        return point(depth,a.y,u,side);
    };
    // Sample the caps and skins on identical chord lines, including the hinge.
    const auto panels=[&](auto draw) {
        if (hingeDepth>0) {
            draw(0.f,-.004f,chord/3,eagleTone(paint,.93f));
            draw(-.004f,.004f,1,EagleJoint);
            draw(.004f,1.f,chord,paint);
        } else draw(0.f,1.f,chord,paint);
    };
    const auto chordPoint=[&](V3 station,float from,float to,float u,float side) {
        const float split=std::min(.48f,hingeDepth/(station.z-station.x));
        const float lo=from==0 ? 0 : split+from;
        const float hi=to==1 ? 1 : split+to;
        return edge(station,sat(lerp(lo,hi,u)),side);
    };
    const auto closeEnd=[&](V3 at,bool tip) {
        panels([&](float from,float to,int steps,Mat finish) {
            skin(g,eagleTone(finish,.85f),steps,1,[&](float u,float v) {
                return chordPoint(at,from,to,u,2*v-1);
            },tip!=vertical);
        });
    };
    closeEnd(*stations.begin(),false);
    closeEnd(*(stations.end()-1),true);
    for (auto it=stations.begin()+1;it!=stations.end();++it) {
        const V3 a=it[-1],b=*it;
        const int span=std::max(1,int(std::ceil((b.y-a.y)*(detail==0 ? 6 : detail==1 ? 3 : 1))));
        for (float side : {-1.f,1.f}) {
            const bool reverse=(side<0)!=vertical;
            panels([&](float from,float to,int steps,Mat finish) {
                skin(g,finish,steps,span,[&](float u,float v) {
                    return chordPoint(lerp(a,b,v),from,to,u,side);
                },reverse);
            });
            if (detail==0 && side>0 && it!=stations.begin()+1) {
                eagleLine(g,EagleJoint,chord,[&](float u){return edge(a,u,side);},.012f);
            }
        }
        for (float u : {0.f,1.f})
            skin(g,eagleTone(paint,.84f),span,1,[&](float v,float w) {
                return edge(lerp(a,b,v),u,2*w-1);
            },(u==0)!=vertical);
    }
}

void eaglePlanes(Geo g,Mat paint,int detail) {
    // A low anhedral and a little washout at the clipped tip.
    const auto wing=[](float x,float y,float u,float side) {
        const float s=sat((y-1.47f)/5.03f);
        const float center=2.604f-.15f*s+.023f*(1-u)-.018f*s*u;
        const float h=lerp(.146f,.036f,s)*u*std::sqrt(1-u)*2.6f+.011f;
        return V3{x,y,center+side*h};
    };
    eagleFoil(g,paint,detail,{{-3.14f,1.33f,2.99f},{-3.14f,2.02f,2.49f},{-3.15f,3.94f,.57f},
                             {-3.57f,5.76f,-1.25f},{-2.67f,6.39f,-1.88f},{-2.31f,6.5f,-2.05f}},
              wing,.664f,false);
    if (detail<2) {
        // Aileron and inboard flap end faces, and the leading edge panel break.
        for (float y : {2.12f,3.93f,5.73f}) {
            const float rear=-3.14f-.233f*std::max(0.f,y-3.94f);
            for (float side : {-1.f,1.f})
                eagleLine(g,EagleJoint,5,[&](float t) {
                    return wing(rear+.66f*t,y,.66f*t/(4.51f-y-rear),side);
                },.023f);
        }
        eagleLine(g,EagleJoint,24,[&](float t) {
            const float y=lerp(2.02f,6.17f,t),x=4.51f-y;
            const float rear=y<3.94f ? -3.14f : y<5.76f ? -3.15f-.23f*(y-3.94f) : -3.57f+1.429f*(y-5.76f);
            return wing(x-.285f,y,1-.285f/(x-rear),1);
        });
        eagleLine(g,EagleStrip,6,[&](float u) {
            const float y=lerp(5.94f,6.29f,u);
            return wing(4.51f-y-.19f,y,.84f,1);
        },.045f);
    }
    g.cone({-2.15f,6.441f,2.45f},{-1.83f,6.45f,2.45f},.059f,.046f,paint,10);

    // All-moving stabilator. The second leading edge projects ahead of the dogtooth.
    const auto stab=[](float x,float y,float u,float side) {
        const float h=(.119f-.026f*(y-1.76f))*u*std::sqrt(1-u)*2.6f+.009f;
        return V3{x,y,2.13f-.04f*(y-1.76f)+side*h};
    };
    eagleFoil(g,paint,detail,{{-7.18f,1.77f,-3.91f},{-7.34f,2.72f,-5.16f},{-7.34f,2.74f,-4.77f},
                             {-7.54f,3.94f,-6.24f},{-7.02f,4.27f,-6.63f},{-6.87f,4.3f,-6.77f}},
              stab,0,false);

    const auto fin=[](float x,float z,float u,float side) {
        const float h=lerp(.104f,.024f,sat((z-2.31f)/3.15f))*u*std::sqrt(1-u)*2.6f+.01f;
        return V3{x,1.735f+side*h,z};
    };
    eagleFoil(g,paint,detail,{{-6.25f,2.20f,-2.82f},{-6.27f,2.86f,-3.34f},{-6.37f,4.39f,-4.52f},
                             {-6.45f,5.28f,-5.19f},{-6.45f,5.465f,-5.34f}},
              fin,.606f,true);
    if (detail<2) {
        for (float side : {-1.f,1.f}) {
            eagleLine(g,EagleJoint,15,[&](float u) {
                return fin(lerp(-6.44f,-5.17f,u),5.255f,u,side);
            },.024f);
            eagleLine(g,EagleStrip,12,[&](float u) {
                return fin(lerp(-5.54f,-4.73f,u),3.08f,lerp(.26f,.55f,u),side);
            },.052f);
            const V3 link=fin(-5.81f,3.16f,.17f,side);
            g.ellipsoid(link,{.275f,.044f,.059f},paint,12,6);
        }
    }
}

// The tail booms run past the exhausts, tapering to flat points between the
// stabilators. Forward of the wing they form the short intake shoulders.
void eagleBoom(Geo g,Mat paint,int detail) {
    const auto contour=[](float x,float v) {
        const float half=section(x,{{-7.19f,.014f},{-6.24f,.189f},{-4.21f,.302f},{-2.42f,.432f},
                                    {1.52f,.435f},{2.78f,.263f},{3.54f,.035f}});
        const float offset=section(x,{{-7.19f,1.76f},{-5.2f,1.69f},{-3.1f,1.62f},{1.16f,1.59f},{3.54f,1.493f}});
        const float high=section(x,{{-7.19f,2.16f},{-6.28f,2.48f},{-4.4f,2.595f},{-2.72f,2.73f},
                                    {1.37f,2.76f},{2.8f,2.705f},{3.54f,2.633f}});
        const float low=section(x,{{-7.19f,2.117f},{-5.38f,1.93f},{-3.56f,1.95f},{-2.14f,2.29f},
                                   {1.6f,2.32f},{2.9f,2.49f},{3.54f,2.59f}});
        const V2 d=dir(Tau*v);
        return V3{x,offset+half*d.y,lerp(low,high,.5f+.5f*d.x)};
    };
    const int n=detail==0 ? 20 : detail==1 ? 12 : 8;
    skin(g,paint,n*2,n,[&](float u,float v) {return contour(lerp(-7.19f,3.54f,u),v);});
    for (float x : {-7.19f,3.54f}) {
        const V3 center=(contour(x,0)+contour(x,.5f))*.5f;
        for (int i=0;i<n;++i) {
            const V3 a=contour(x,float(i)/n),b=contour(x,float(i+1)/n);
            if (x>0) g.tri(center,b,a,paint);
            else g.tri(center,a,b,EagleJoint);
        }
    }
    if (detail<2) {
        for (float x : {-6.23f,-4.02f,-2.91f,2.38f})
            eagleLine(g,EagleJoint,n,[&](float v){return contour(x,v);});
        eagleLine(g,EagleStrip,7,[&](float u){return contour(lerp(-5.4f,-4.74f,u),.25f);},.046f);
        g.ellipsoid({-6.86f,1.79f,2.147f},{.171f,.054f,.041f},steel(0x676266),12,6);
    }
}

V3 eagleJet(float x,float r,float turns) {
    const V2 d=dir(Tau*turns);
    return {x,.73f+r*d.y,2.15f+r*d.x};
}

void eagleNozzle(Geo g,int detail) {
    constexpr Mat inner{0x1c1a1a,.78f,.19f},black{0x08090b,.82f};
    constexpr int petals=15;
    const int sides=petals*(detail==0 ? 4 : detail==1 ? 2 : 1);
    // Follow the section from the outside of the fairing over the lip, back
    // into the nozzle throat. Each fold has its own hard edge.
    const auto band=[&](V2 rear,V2 front,Mat finish) {
        skin(g,finish,1,sides,[&](float u,float v) {
            const V2 pos=lerp(rear,front,u);
            return eagleJet(pos.x,pos.y,v);
        });
    };
    band({-4.95f,.617f},{-4.82f,.628f},EagleBurner);
    band({-4.98f,.621f},{-4.95f,.617f},EagleRib);
    band({-5.19f,.576f},{-4.98f,.621f},steel(0x403e3b,.37f));
    band({-5.32f,.548f},{-5.19f,.576f},EagleRib);
    band({-5.55f,.454f},{-5.32f,.548f},EagleBurner);
    band({-6.10f,.464f},{-5.55f,.454f},steel(0x48413e,.49f));
    band({-6.10f,.435f},{-6.10f,.464f},EagleRib);
    band({-5.56f,.397f},{-6.10f,.435f},steel(0x605854,.65f));
    band({-5.02f,.465f},{-5.56f,.397f},inner);
    for (int j=0;j<sides;++j)
        g.tri({-5.02f,.73f,2.15f},eagleJet(-5.02f,.465f,float(j)/sides),
              eagleJet(-5.02f,.465f,float(j+1)/sides),black);
    if (detail==2) return;
    for (int i=0;i<petals;++i) {
        const float t=float(i)/petals;
        const auto plate=[&](V2 rear,V2 front,float half,Mat finish) {
            skin(g,finish,1,detail==0 ? 4 : 2,[&](float u,float v) {
                const V2 pos=lerp(rear,front,u);
                return eagleJet(pos.x,pos.y,t+(2*v-1)*half/petals);
            });
        };
        plate({-6.085f,.477f},{-5.535f,.468f},.414f,steel(i%3==0 ? 0x817269 : 0x706860,.47f));
        plate({-6.09f,.433f},{-5.57f,.378f},.395f,steel(0x857a70,.65f));
        const V3 socket=eagleJet(-5.28f,.589f,t),pin=eagleJet(-5.87f,.507f,t);
        g.beam(socket,pin,.039f,.042f,EagleRib);
        g.beam(eagleJet(-5.02f,.626f,t),socket,.089f,.071f,EagleBurner);
        if (detail==0) {
            for (float sign : {-1.f,1.f}) {
                const V3 lug=eagleJet(-5.57f,.491f,t+sign*.021f);
                g.tube(socket,lug,.013f,EagleRib,6,false);
                g.beam(lug,pin,.021f,.023f,EagleBurner);
            }
            g.tube(eagleJet(-5.87f,.506f,t-.011f),eagleJet(-5.87f,.506f,t+.011f),.025f,EagleRib,8);
            g.tube(eagleJet(-5.27f,.602f,t-.012f),eagleJet(-5.27f,.602f,t+.012f),.035f,EagleRib,8);
            g.beam(eagleJet(-4.84f,.629f,t),eagleJet(-4.98f,.629f,t),.025f,.024f,EagleJoint);
            g.beam(eagleJet(-5.047f,.18f,t),eagleJet(-5.047f,.45f,t),.018f,.017f,inner);
        }
    }
    g.torus({-5.05f,.73f,2.15f},{1,0,0},.26f,.02f,inner,sides,6);
}

} // namespace

void f15(Geo g,Mat paint,int detail) {
    Mesh half;
    Geo starboard{half};
    eagleSpine(starboard,paint,detail);
    eagleIntake(starboard,paint,detail);
    eagleBoom(starboard,paint,detail);
    eaglePlanes(starboard,paint,detail);
    eagleNozzle(starboard,detail);

    // Mod Eagle greys. Soften the boundary across the shoulders and retain the
    // light base coat on the underside, even when the preview paint changes.
    const RGB accent=mixColor(paint.color,0x4a627b,.5f);
    for (auto& vertex : half.vertices) {
        if (vertex.mat.color!=paint.color || vertex.mat.surface!=paint.surface) continue;
        const auto [x,y,z]=vertex.p;
        const float patch=std::sin(1.54f*x+.95f*y)+.68f*std::cos(2.55f*y-.63f*x)
                         +.36f*std::sin(4*x+2.7f*y)+.31f*std::cos(4*z+2*y);
        const float exposure=smooth(1.91f,2.47f,z)*smooth(-.66f,.18f,vertex.n.z);
        vertex.mat.color=mixColor(paint.color,accent,smooth(-.34f,.38f,patch)*exposure);
    }
    mirrorBody(g,half);
    for (float side : {-1.f,1.f}) {
        // The port fin has a larger fairing than the starboard mass balance.
        const float r=side<0 ? .092f : .058f;
        const V3 p{-6.45f,1.735f*side,5.508f};
        g.tube(p,p+V3{1.02f,0,0},r,paint,12,false);
        g.cone(p+V3{1.02f,0,0},p+V3{1.359f,0,0},r,.012f,eagleTone(paint,.84f),12);
        g.cone(p-V3{.061f,0,0},p,.84f*r,r,EagleJoint,12);
        g.ellipsoid({-1.81f,6.45f*side,2.45f},{.091f,.049f,.047f},
                    glass(side<0 ? 0xb72e24 : 0x218561,.35f),12,6);
    }
}

} // namespace night

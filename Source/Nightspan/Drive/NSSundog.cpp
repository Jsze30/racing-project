#include "NSAircraft.h"
#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat champagne=steel(0xe5bf79,.26f), brass=steel(0xa6753e,.31f);
constexpr Mat graphite=steel(0x34343c,.36f), ceramic{0x12141b,.46f,.34f}, recess{0x06070b,.82f};
constexpr Mat amberLine=lit(0xff9c35,2.1f), violetLine=lit(0xac7cff,2.45f);

// Leave the lower skin open over each wheel's sweep. The nose bay straddles the mirror plane.
void sundogBay(Geo g,float aft,float fore,float y,float half,float ceiling,int detail) {
    const bool nose=y==0;
    const float lo=nose ? 0 : y-half,hi=y+half;
    const float lip=nose ? 1.15f : 1.21f;
    const V3 a{aft,lo,lip},b{fore,lo,lip},c{fore,hi,lip},d{aft,hi,lip};
    const V3 h=Up*(ceiling-lip);
    g.quad(a+h,d+h,c+h,b+h,recess);
    g.quad(a,d,d+h,a+h,graphite);
    g.quad(c,b,b+h,c+h,graphite);
    g.quad(d,c,c+h,d+h,ceramic);
    if (!nose) g.quad(b,a,a+h,b+h,ceramic);
    if (detail==2) return;
    for (int i=0;i<5;++i) {
        const float x=lerp(aft+.08f,fore-.08f,i*.25f);
        g.box({x,(lo+hi)*.5f,ceiling-.02f},{.045f,hi-lo,.04f},graphite);
    }
    g.beam(d,c,.046f,.036f,brass);
    if (!nose) g.beam(a,b,.046f,.036f,brass);
}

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
    const int density=detail==0 ? 5 : detail==1 ? 3 : 1;
    const auto bottom=[](float x) {
        return V3{x,keelWidth(x)*.74f,1.15f+.23f*smooth(-3,-4.75f,x)+.54f*smooth(3.35f,4.03f,x)};
    };
    const auto chine=[](float x){return V3{x,.96f*keelWidth(x),1.75f+.14f*smooth(3.35f,4.03f,x)};};
    float start=-4.75f;
    for (float end : {-4.42f,-4.38f,-3.88f,-3.83f,-2.18f,-2.14f,1.22f,3.35f,3.93f,4.03f}) {
        const int n=int(std::ceil((end-start)*density));
        const auto station=[&](float u){return lerp(start,end,u);};
        const Mat panel=end-start<.06f ? recess : end==-3.88f ? brass : end==4.03f ? champagne : paint;
        skin(g,panel,n,3*density,[&](float u,float v){return sundogDeck(station(u),v);});
        skin(g,ceramic,n,1,[&](float u,float v) {
            const float x=station(u);
            return lerp(sundogDeck(x,1),chine(x),v);
        });
        skin(g,graphite,n,1,[&](float u,float v) {
            const float x=station(u);
            return lerp(chine(x),bottom(x),v);
        });
        skin(g,ceramic,n,1,[&](float u,float v) {
            V3 p=bottom(station(u));
            p.y=lerp(p.y,end==3.35f ? .38f : 0.f,v);
            return p;
        });
        start=end;
    }
    sundogBay(g,1.22f,3.35f,0,.38f,2.16f,detail);
    for (float x : {-4.75f,4.03f}) {
        const V3 mid{x,0,1.95f};
        const auto fan=[&](V3 a,V3 b,Mat m) {
            if (x<0) g.tri(mid,a,b,m);
            else g.tri(mid,b,a,m);
        };
        const int n=3*density;
        for (int i=0;i<n;++i) fan(sundogDeck(x,float(i)/n),sundogDeck(x,float(i+1)/n),paint);
        fan(sundogDeck(x,1),chine(x),graphite);
        fan(chine(x),bottom(x),graphite);
        fan(bottom(x),{x,0,bottom(x).z},ceramic);
    }
    // Heat extractor follows the crown between the two tail roots.
    const auto cover=[&](float a,float b,float lo,float hi,float lift,Mat m) {
        skin(g,m,std::max(1,int(std::ceil((b-a)*density))),density,[&](float u,float v) {
            return sundogDeck(lerp(a,b,u),lerp(lo,hi,v))+Up*lift;
        });
    };
    cover(-3.76f,-1.42f,0,.46f,.023f,recess);
    cover(-3.76f,-1.42f,.46f,.49f,.023f,champagne);
    for (int i=0;i<8;++i) {
        const float x=-3.7f+.28f*i;
        const auto slat=[&](float u,float v,float h) {
            return sundogDeck(x+.18f*u+.07f*v,.44f*v)+Up*lerp(-.01f,.105f-.095f*u,h);
        };
        skin(g,i==0 ? brass : graphite,2,density,[&](float u,float v){return slat(u,v,1);});
        skin(g,ceramic,2,1,[&](float u,float v){return slat(u,1,1-v);});
        skin(g,ceramic,density,1,[&](float u,float v){return slat(0,u,.78f*(1-v));});
        skin(g,i==0 ? violetLine : brass,density,1,[&](float u,float v){return slat(0,u,1-.22f*v);});
    }
}

void sundogCanopy(Geo g,int detail) {
    const int density=detail==0 ? 7 : detail==1 ? 4 : 2;
    const auto bubble=[](float x,float v) {
        const float w=section(x,{{-1.22f,.21f},{-.44f,.79f},{.86f,.94f},{2.03f,.85f},{3.25f,.51f},{3.78f,.14f}});
        const float roof=section(x,{{-1.22f,3.04f},{-.42f,3.59f},{.48f,3.84f},{1.15f,3.88f},
                                    {1.69f,3.81f},{2.65f,3.38f},{3.47f,2.69f},{3.78f,2.19f}});
        const float angle=1.48f*v;
        const float y=w*std::sin(angle);
        const float sill=sundogDeck(x,w/keelWidth(x)).z-.15f;
        return V3{x,y,lerp(sill,roof,std::cos(angle))};
    };
    Mat smoked=detail ? glass(0x261f35,.61f) : clear(92);
    smoked.color=0x261f35;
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
            return deck(.31f+2.14f*u,.30f+.26f*v)+Up*((.097f-.072f*v)*std::sin(Pi*u));
        };
        skin(g,brass,14,1,[&](float u,float v){return console(u,.18f*v);});
        skin(g,graphite,14,3,[&](float u,float v){return console(u,.18f+.82f*v);});
    }
    float start=-1.22f;
    for (float end : {-.54f,-.48f,-.39f,.12f,.20f,2.09f,2.15f,3.43f,3.53f,3.78f}) {
        const Mat face=end==-.54f || end==3.78f ? graphite : end==-.48f ? recess :
                       end-start<.12f ? champagne : smoked;
        const int n=int(std::ceil((end-start)*density));
        float lo=0;
        for (float hi : {.795f,.831f,.927f,1.f}) {
            const Mat m=hi==.795f ? face : hi==.927f ? champagne : ceramic;
            skin(g,m,n,lo==0 ? 2*density : 1,[&](float u,float v) {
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
    const float depth=inlet ? .71f : .49f;
    for (std::size_t i=1;i<std::size(tineSection);++i) {
        const V2 a=tineSection[i-1],b=tineSection[i];
        const auto strip=[&](float s,float z,float t,float w,Mat m) {
            wall(ring(s,z,a),ring(s,z,b),ring(t,w,b),ring(t,w,a),m);
        };
        strip(1,0,.88f,0,inlet ? champagne : graphite);
        strip(.88f,0,.79f,.025f,inlet ? brass : champagne);
        strip(.79f,.025f,.75f,.083f,graphite);
        strip(.75f,.083f,.69f,depth,ceramic);
        const V3 p=ring(.69f,depth,a),q=ring(.69f,depth,b);
        if (inlet) g.tri(ring(0,depth,a),q,p,recess);
        else g.tri(ring(0,depth,a),p,q,recess);
    }
    const float width=inlet ? .46f : .86f;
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
    const int density=detail==0 ? 5 : detail==1 ? 2 : 1;
    Mat satin=paint;
    satin.color=mixColor(paint.color,0x92877b,.22f);
    satin.rough=.39f;
    satin.metal=.48f;
    float start=-5.36f;
    for (float end : {-5.20f,-4.74f,-4.69f,-3.21f,-3.17f,-2.05f,-.88f,-.83f,.30f,
                      1.86f,1.91f,3.44f,3.49f,5.38f,5.43f,7.64f,7.69f,8.41f,8.65f}) {
        const int n=int(std::ceil((end-start)*density));
        const bool gap=end-start<.06f;
        const bool gold=end==-4.74f || end==1.86f || end==5.38f || end==8.41f;
        const Mat crown=gold ? champagne : end==7.64f || end==-3.21f ? satin : paint;
        const Mat finishes[]={brass,champagne,crown,gold ? brass : paint,satin,graphite,amberLine,
                              ceramic,graphite,ceramic,graphite,ceramic,amberLine,graphite};
        static_assert(std::size(finishes)+1==std::size(tineSection));
        for (std::size_t i=0;i<std::size(finishes);++i) {
            const auto surface=[&](float u,float v) {
                const float x=lerp(start,end,u);
                V2 p=lerp(tineSection[i],tineSection[i+1],v);
                if (i==2) p.y+=.112f*v*(1-v)*smooth(-5.36f,-5.2f,x)*smooth(8.65f,8.41f,x);
                return tinePoint(x,p);
            };
            if (i==9 && start>=-2.05f && end<=.30f) {
                for (int side=0;side<2;++side) {
                    skin(g,ceramic,n,1,[&](float u,float v) {
                        V3 p=surface(u,float(side));
                        p.y=side ? lerp(1.82f,p.y,v) : lerp(p.y,2.68f,v);
                        return p;
                    });
                }
                continue;
            }
            const bool lamp=i==6 || i==12;
            const bool light=lamp && (end==7.64f || end==3.44f || end==-4.74f || end==8.41f);
            const Mat m=gap ? recess : lamp && !light ? recess : finishes[i];
            skin(g,m,n,i==2 ? density : 1,surface);
            if (!detail && i==2 && end==3.44f) {
                // Recessed vents on the inboard shoulders of the fork.
                const auto vent=[&](float u,float v,float lift) {
                    return surface(.105f+.70f*u+.076f*v,.20f+.60f*v)+Up*lift;
                };
                skin(g,recess,n,4,[&](float u,float v){return vent(u,v,.015f);});
                for (int k=0;k<5;++k) {
                    skin(g,k==0 ? brass : satin,1,4,[&](float u,float v) {
                        return vent(.04f+.19f*k+.12f*u,v,lerp(.075f,.015f,u));
                    });
                }
            }
        }
        start=end;
    }
    sundogBay(g,-2.05f,.30f,2.25f,.43f,2.31f,detail);
    sundogDuct(g,true,detail);
    sundogDuct(g,false,detail);
}

// Span runs outwards, chord runs aft. The movable edge has its own closed leading face.
template<class Point>
void sundogFoil(Geo g,const Point& point,Mat paint,Mat edge,int detail) {
    const int n=detail==0 ? 10 : detail==1 ? 5 : 2;
    const auto endFace=[&](float chord,Mat m,bool reverse) {
        skin(g,m,n,1,[&](float u,float v){return point(u,chord,2*v-1);},reverse);
    };
    endFace(0,brass,false);
    endFace(.73f,ceramic,true);
    endFace(.742f,graphite,false);
    endFace(1,edge,true);
    float from=0;
    for (float to : {.068f,.105f,.67f,.73f,.742f,.93f,1.f}) {
        if (to!=.742f) {
            const int steps=std::max(1,int(std::ceil(2*n*(to-from))));
            const Mat m=to==.068f ? champagne : to==.105f ? brass : to==.67f ? paint :
                        to==.73f ? ceramic : to==.93f ? graphite : edge;
            for (float sign : {-1.f,1.f}) {
                skin(g,sign<0 && to==.67f ? ceramic : m,n,steps,[&](float u,float v) {
                    return point(u,lerp(from,to,v),sign);
                },sign<0);
            }
            for (float span : {0.f,1.f}) {
                skin(g,span==1 ? brass : ceramic,steps,1,[&](float u,float v) {
                    return point(span,lerp(from,to,u),2*v-1);
                },span==0);
            }
        }
        from=to;
    }
    for (float u : {.19f,.52f,.84f})
        g.tube(point(u,.695f,0),point(u,.78f,0),.032f,brass,detail ? 5 : 9);
}

float foilThickness(float t) {
    return section(t,{{0,.14f},{.07f,.66f},{.30f,1},{.69f,.61f},{.75f,.57f},{1,.12f}});
}

void sundogPlanes(Geo g,Mat paint,int detail) {
    const auto shoulder=[](float u,float v,float sign) {
        const float lead=lerp(4.21f,-2.94f,u)+.41f*u*(1-u);
        const float rear=lerp(-4.49f,-4.04f,u)-1.89f*u*(1-u);
        const float z=lerp(2.17f,2.34f,u)-.46f*u*(1-u);
        return V3{lerp(lead,rear,v),lerp(2.76f,6.34f,u),
                  z+(.105f*v*(1-v)+sign*lerp(.41f,.076f,u)*foilThickness(v))};
    };
    sundogFoil(g,shoulder,paint,brass,detail);
    const auto stripe=[&](float a,float b,float start,float end,Mat m) {
        skin(g,m,2,detail==0 ? 13 : 5,[&](float u,float v) {
            const float t=lerp(start,end,v);
            return shoulder(lerp(a,b,u)-.06f*t,t,1)+Up*.018f;
        });
    };
    stripe(.86f,.92f,.105f,.67f,champagne);
    stripe(.94f,.958f,.105f,.67f,champagne);
    if (detail==0) for (float u : {.42f,.46f,.50f})
        stripe(u,u+.022f,.48f,.63f,brass);

    const auto rudder=[](float u,float v,float sign) {
        const float lead=lerp(-.74f,-4.87f,u);
        const float y=lerp(1.81f,3.19f,u)+.12f*u*(1-u);
        const float h=sign*lerp(.19f,.043f,u)*foilThickness(v);
        return V3{lead-lerp(4.43f,.92f,u)*v,y-h,lerp(2.49f,4.5f,u)};
    };
    sundogFoil(g,rudder,paint,violetLine,detail);
    // Opposite faces carry matching cut lines across the gold tip.
    for (float sign : {-1.f,1.f}) {
        for (float start : {.73f,.86f}) {
            skin(g,start==.73f ? brass : champagne,2,detail==0 ? 14 : 6,[&](float u,float v) {
                const float t=lerp(.105f,.67f,v);
                return rudder(start+.07f*u-.12f*t,t,sign)+V3{0,-.009f*sign,0};
            },sign<0);
        }
    }
    // Forward thrust vanes stand outboard of the two intake throats.
    const auto vane=[](float u,float v,float sign) {
        const float h=sign*lerp(.09f,.036f,u)*foilThickness(v);
        return V3{lerp(6.96f,5.21f,u)-lerp(2.81f,1.09f,u)*v,
                  lerp(2.28f,3.77f,u)-h*.49f,lerp(2.23f,2.98f,u)+h};
    };
    sundogFoil(g,vane,graphite,amberLine,detail);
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
        band(-4.33f,1.03f,-4.76f,1.14f,graphite);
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
        band(-5.57f,.75f,-5.27f,.69f,ceramic);
        // The cold liner stays metallic. The flight mesh supplies all of the engine light.
        band(-5.27f,.69f,-5.22f,.61f,liner);
        band(-5.22f,.61f,-4.92f,.57f,burnt);
        band(-4.92f,.57f,-4.92f,.37f,i%2 ? graphite : ceramic);
        band(-4.92f,.37f,-4.96f,.29f,nickel);
        g.tri(corner(i,-4.96f,.29f),corner(i+1,-4.96f,.29f),{-4.91f,0,2.36f},recess);
        if (detail==2) continue;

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

void sundog(Geo g,Mat paint,int detail) {
    Mesh rightHalf;
    Geo half{rightHalf};
    sundogKeel(half,paint,detail);
    sundogCanopy(half,detail);
    sundogTine(half,paint,detail);
    sundogPlanes(half,paint,detail);
    mirrorBody(g,rightHalf);
    sundogNozzle(g,detail);
    for (float side : {-1.f,1.f}) {
        const V3 tip{-3.30f,side*6.34f,2.34f};
        g.ellipsoid(tip,{.19f,.06f,.085f},glass(side>0 ? 0x16c785 : 0xf13629,.32f),
                    detail==0 ? 16 : 8,detail==0 ? 8 : 4);
    }
}

} // namespace night

#include "NSAircraft.h"
#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat indigo=lacquer(0x222650), enamelBlue=lacquer(0x344569);
constexpr Mat nacreRim=steel(0xb1c9d5,.22f), graphite=steel(0x313749,.37f);
constexpr Mat recess{0x0b111e,.56f,.18f}, aqua=lit(0x57edff,1.65f);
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

// A wheel well replaces a rectangle of the lower skin. Both long walls share the
// same chord samples as the adjoining strips, including the centreline nose bay.
void nacreBelly(Geo g,int detail,float a,float b,int spans,bool bay) {
    const int steps=detail==0 ? 9 : detail==1 ? 5 : 3;
    const auto bounds=[](float y) {
        if (y>=2.46f) return V2{.38f,.74f};
        const float mainShare=smooth(.34f,.95f,y);
        const float fade=smooth(1.65f,2.46f,y);
        const float front=chordAt(lerp(5.22f,2.34f,mainShare),y);
        const float rear=chordAt(lerp(2.82f,-.53f,mainShare),y);
        return lerp(V2{front,rear},V2{.38f,.74f},fade);
    };
    const auto floor=[&](float u,float v) {
        const float y=lerp(a,b,u);
        const V2 limits=bounds(y);
        return nacreFoil(y,lerp(limits.x,limits.y,v),false);
    };
    if (b==9.4f) {
        for (const auto range : {V2{0,.38f},V2{.38f,.74f},V2{.74f,1}}) {
            V3 last=nacreFoil(b,range.x,false);
            for (int i=1;i<=steps;++i) {
                const V3 next=nacreFoil(b,lerp(range.x,range.y,float(i)/steps),false);
                g.tri(last,next,tipCenter,nacreRim);
                last=next;
            }
        }
    }
    for (bool front : {true,false}) {
        skin(g,indigo,spans,steps,[&](float u,float v) {
            const float y=lerp(a,b,u);
            const V2 limits=bounds(y);
            return nacreFoil(y,front ? limits.x*v : lerp(limits.y,1.f,v),false);
        },true);
    }
    if (!bay) {
        skin(g,indigo,spans,steps,floor,true);
        return;
    }
    const auto well=[&](float u,float v,float rise) {
        V3 p=floor(u,v);
        p.z=lerp(p.z,2.42f,rise);
        return p;
    };
    skin(g,recess,spans,steps,[&](float u,float v){return well(u,v,1);},true);
    for (float end : {0.f,1.f}) {
        skin(g,graphite,spans,1,[&](float u,float v){return well(u,end,v);},end==0);
        if (a!=0 || end!=0)
            skin(g,graphite,steps,1,[&](float u,float v){return well(end,u,v);},end!=0);
    }
    if (!detail) for (float v : {.12f,.38f,.64f,.9f})
        g.beam(well(0,v,1),well(1,v,1),.048f,.064f,graphite);
}

void nacreWing(Geo g,Mat paint,int detail) {
    const int steps=detail==0 ? 8 : detail==1 ? 5 : 3;
    Mat shade=paint;
    shade.color=mixColor(paint.color,indigo.color,.23f);
    shade.rough=.39f;
    Mat leading=paint;
    leading.color=mixColor(paint.color,0xd4edf2,.18f);
    leading.rough=.21f;
    leading.metal=.36f;

    // Five swept, undercut louvers. Carry their sweep back into the upper skin so
    // each lip joins the shoulder at the same span stations as its recess.
    const auto panel=[&](float a,float b,int spans,Mat face,float dip0,float dip1,bool flap) {
        nacreBelly(g,detail,a,b,spans,a==0 || a==.95f);
        const auto sample=[&](float u,float q) {
            const float s=lerp(a,b,u);
            const float bank=sat((s-1.65f)/3.3f);
            const float skew=4*bank*(1-bank)*.34f*sat((q-.075f)/.30f)*sat((.71f-q)/.335f);
            V3 p=nacreFoil(s+skew,q);
            const float t=sat((q-.075f)/.30f);
            p.z-=lerp(dip0,dip1,u)*4*t*(1-t);
            return p;
        };
        // Keep the widening tip inlay in the same skin at every detail level.
        const auto band=[&](V2 root,V2 tip,int count,Mat m) {
            const auto patch=[&](float u,float v) {
                const float t=sat((lerp(a,b,u)-4.95f)/4.45f);
                const V2 limits=lerp(root,tip,t*t);
                return sample(u,lerp(limits.x,limits.y,v));
            };
            skin(g,m,spans,count,patch);
            if (b==9.4f) {
                V3 last=patch(1,0);
                for (int i=1;i<=count;++i) {
                    const V3 next=patch(1,float(i)/count);
                    g.tri(next,last,tipCenter,nacreRim);
                    last=next;
                }
            }
        };
        const bool outer=a>=4.95f;
        band({0,.075f},{0,.075f},detail ? 1 : 3,leading);
        band({.075f,.375f},{.075f,.51f},steps,face);
        band({.375f,.418f},{.51f,.78f},steps/2,outer ? indigo : paint);
        band({.418f,.426f},{.78f,.808f},1,outer ? nacreRim : paint);
        band({.426f,.71f},{.808f,.856f},steps/2,paint);
        band({.71f,.88f},{.856f,.88f},steps/2,paint);
        band({.88f,.886f},{.88f,.886f},1,flap ? recess : paint);
        band({.886f,.979f},{.886f,.979f},steps/2,flap ? shade : paint);
        band({.979f,1},{.979f,1},1,indigo);
        skin(g,graphite,spans,1,[&](float u,float v) {
            const float y=lerp(a,b,u);
            return lerp(nacreFoil(y,1,false),nacreFoil(y,1),v);
        },true);
    };
    panel(0,.34f,steps,paint,0,0,false);
    panel(.34f,.95f,steps,paint,0,0,false);
    panel(.95f,1.65f,steps,paint,0,0,false);
    for (int i=0;i<5;++i) {
        const float start=1.65f+.66f*i;
        const float depth=.12f-.009f*i;
        panel(start,start+.10f,1,recess,0,depth,false);
        panel(start+.10f,start+.16f,1,aqua,depth,.032f,false);
        panel(start+.16f,start+.20f,1,nacreRim,.032f,0,false);
        panel(start+.20f,start+.66f,steps/2,paint,0,0,false);
    }
    panel(4.95f,6.58f,steps+2,paint,0,0,true);
    panel(6.58f,8.35f,steps+2,paint,0,0,true);
    panel(8.35f,9.4f,2*steps,paint,0,0,false);
    g.tri(nacreFoil(9.4f,1,false),nacreFoil(9.4f,1),tipCenter,nacreRim);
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
        const int sides=detail==0 ? 24 : detail==1 ? 16 : 10;
        skin(g,paint,sides,detail ? 3 : 6,[&](float u,float v){return saddle(u,.68f*v);});
        skin(g,graphite,sides,2,[&](float u,float v){return saddle(u,.68f+.32f*v);});
    }
}

V3 nacreRing(float x,float radius,float angle) {
    return {x,outlet.y+radius*std::sin(angle),outlet.z+radius*std::cos(angle)};
}

void nacreDuct(Geo g,Mat paint,int detail) {
    const int sides=detail==0 ? 64 : detail==1 ? 40 : 24;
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
    const auto jacket=[](float x,float angle) {
        const float radius=section(x,{{-2.16f,1.105f},{-1.70f,1.18f},{-.12f,1.262f},
            {.72f,1.244f},{1.08f,1.22f}});
        return V2{x,radius+.024f*std::sin(angle)*smooth(-2.16f,-.9f,x)*smooth(1.08f,.35f,x)};
    };
    const auto cowl=[&](Mat m,float a,float b,int rows) {
        shell(m,rows,[&](float u,float angle) {
            const float cut=-1.32f-.60f*std::cos(angle+.36f);
            const float x=lerp(a<0 ? -2.16f : cut+a,b>1 ? .81f : cut+b,u);
            return jacket(x,angle);
        });
    };
    cowl(indigo,-1,0,detail ? 3 : 6);
    cowl(nacreRim,0,.05f,1);
    cowl(recess,.05f,.08f,1);
    cowl(paint,.08f,2,detail ? 5 : 10);
    const auto collar=[&](float a,float b,Mat m) {
        shell(m,1,[&](float u,float angle){return jacket(lerp(a,b,u),angle);});
    };
    collar(.81f,.845f,recess);
    collar(.845f,.91f,nacreRim);
    collar(.91f,1.08f,indigo);

    // Rolled bellmouth, machined inlet and uninterrupted sight line to the exit.
    shell(nacreRim,detail ? 5 : 10,[](float u,float) {
        return V2{1.08f+.18f*std::sin(Pi*u),1.07f+.15f*std::cos(Pi*u)};
    });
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
    band(nacreRim,{outlet.x,.86f},{outlet.x,.936f});
    band(graphite,{outlet.x,.936f},{-2.84f,.986f});
    band(recess,{-2.84f,.986f},{-2.23f,1.065f});
    band(nacreRim,{-2.23f,1.065f},{-2.16f,1.105f});

    if (detail==2) return;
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
        skin(g,i%2 ? steel(0x738098,.29f) : steel(0x4d586f,.42f),detail ? 2 : 5,4,petal);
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
    const int steps=detail==0 ? 14 : detail==1 ? 9 : 5;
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
        skin(g,recess,44,12,[&](float u,float v){return deck(lerp(-.18f,5.97f,u),v);});
        constexpr float strip[]{.20f,.28f,.30f,.52f};
        for (int i=0;i<3;++i) {
            const Mat finish=i==0 ? graphite : i==1 ? aqua : indigo;
            skin(g,finish,18,3,[&](float u,float v) {
                const float t=lerp(strip[i],strip[i+1],v);
                return deck(2.16f+2.37f*u,t)+Up*((.133f-.17f*t)*std::sin(Pi*u));
            });
        }
    }
    const auto pane=[&](float start,float end,int rows,Mat m) {
        const auto line=[&](float a,float b,int spans,Mat finish) {
            skin(g,finish,rows,spans,[&](float u,float v){return bead(lerp(start,end,u),lerp(a,b,v));});
        };
        line(0,.835f,steps,m);
        line(.835f,.867f,1,recess);
        line(.867f,.904f,1,nacreRim);
        line(.904f,1,2,indigo);
    };
    pane(-1.2f,-.25f,steps/2,paint);
    pane(-.25f,-.18f,1,nacreRim);
    Mat glazing=clear(92);
    glazing.color=0x103447;
    pane(-.18f,1.42f,steps,detail ? glass(0x10243b,.47f) : glazing);
    pane(1.42f,1.47f,1,graphite);
    pane(1.47f,1.57f,1,paint);
    pane(1.57f,1.61f,1,nacreRim);
    pane(1.61f,5.97f,2*steps,detail ? glass(0x103447,.38f) : glazing);
    pane(5.97f,6.06f,1,nacreRim);
    pane(6.06f,6.65f,steps/2,indigo);
}

void nacreTrim(Geo g,int detail) {
    const int steps=detail==0 ? 24 : detail==1 ? 14 : 8;
    // Dorsal heat exchanger. The central ridge tapers into the aft point.
    const auto spine=[](float u,float v) {
        const float x=lerp(-4.31f,.64f,u);
        const float width=section(u,{{0,.11f},{.38f,.49f},{.77f,.68f},{1,.48f}});
        V3 p=deckAt(x,width*v);
        p.z+=(.18f-.12f*v*v)*std::sin(Pi*u)-.048f*v*v-.024f;
        return p;
    };
    skin(g,indigo,steps,6,spine);
    if (detail==2) return;
    for (int i=0;i<7;++i) {
        const float row=.25f+.062f*i;
        const auto slat=[&](float a,float b,Mat m) {
            skin(g,m,1,5,[&](float u,float v) {
                const float s=row+lerp(a,b,u)+.033f*v;
                return spine(s,.18f+.50f*v)+Up*.009f;
            });
        };
        slat(0,.032f,recess);
        slat(.032f,.039f,nacreRim);
    }

    // Split elevons with two hinge shoes per leaf and a short witness line.
    for (float y : {4.95f,6.58f,8.35f}) {
        skin(g,recess,1,5,[&](float u,float v) {
            return nacreFoil(y+.024f*(u-.5f),.88f+.12f*v)+Up*.009f;
        });
    }
    for (float y : {5.23f,6.31f,6.85f,8.04f}) {
        const V3 p=nacreFoil(y,.883f);
        g.ellipsoid(p,{.21f,.062f,.057f},graphite,detail ? 8 : 12,detail ? 4 : 6);
    }
    if (detail) return;
    for (int i=0;i<3;++i) {
        skin(g,i==0 ? enamelBlue : nacreRim,2,5,[&](float u,float v) {
            const float y=5.40f+.12f*i+.068f*u+.21f*v;
            return nacreFoil(y,.62f+(.17f-.032f*i)*v)+Up*.012f;
        });
    }
}

} // namespace

void nacre(Geo g,Mat paint,int detail) {
    Mesh half;
    Geo body{half};
    nacreWing(body,paint,detail);
    nacreSaddles(body,paint,detail);
    nacreDuct(body,paint,detail);
    nacreGlass(body,paint,detail);
    nacreTrim(body,detail);
    mirrorBody(g,half);

    for (float side : {-1.f,1.f}) {
        const V3 lens{-5.12f,side*9.34f,3.96f};
        const int sides=detail ? 10 : 16;
        g.ellipsoid(lens-Up*.037f,{.215f,.06f,.098f},graphite,sides,sides/2);
        g.ellipsoid(lens,{.186f,.059f,.081f},lit(side>0 ? 0x43ffbc : 0xff3346,2.1f),sides,sides/2);
    }
}

} // namespace night

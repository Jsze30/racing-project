#include "NSOutboard.h"

// Midge, made up for Port Sable: an electric foil bike for one. A narrow float carries it at rest. The shell hangs above it
// like the thorax of an insect, with the cells of its battery glowing in the gap and two short wings to lean on.
namespace night {
namespace {

constexpr Mat black{0x12161a,.42f}, carbon{0x20262b,.26f,.34f}, pad{0x272d33,.78f}, alloy=steel(0xaab4ba,.24f), pit{0x06080a,.8f};
constexpr Mat edge=lit(0x24e3f2,3.4f), cell=lit(0x18b9d2,1.7f), faint{0x1d6f7c,.3f,0,.6f};

constexpr std::array<V3,8> Ridge{{{-1.22f,0,.850f},{-.86f,0,.755f},{-.46f,0,.662f},{-.08f,0,.690f},{.28f,0,.800f},{.68f,0,.725f},{1.10f,0,.520f},{1.46f,0,.330f}}};
constexpr std::array<V3,8> Shoulder{{{-1.21f,.042f,.822f},{-.86f,.112f,.706f},{-.46f,.118f,.622f},{-.08f,.122f,.630f},{.26f,.172f,.700f},{.66f,.170f,.590f},{1.08f,.112f,.412f},{1.47f,.010f,.315f}}};
constexpr std::array<V3,8> Waist{{{-1.18f,.030f,.790f},{-.84f,.088f,.620f},{-.46f,.110f,.510f},{-.08f,.128f,.440f},{.26f,.146f,.420f},{.66f,.150f,.345f},{1.08f,.106f,.290f},{1.46f,.010f,.300f}}};
constexpr std::array<V3,8> Belly{{{-1.16f,0,.775f},{-.83f,0,.585f},{-.46f,0,.450f},{-.08f,0,.340f},{.26f,0,.275f},{.66f,0,.215f},{1.08f,0,.215f},{1.44f,0,.290f}}};

constexpr std::array<V3,7> Keel{{{-1.18f,0,-.050f},{-.80f,0,-.150f},{-.25f,0,-.190f},{.35f,0,-.185f},{.90f,0,-.130f},{1.30f,0,-.010f},{1.52f,0,.130f}}};
constexpr std::array<V3,7> Chine{{{-1.18f,.060f,-.005f},{-.80f,.135f,-.015f},{-.25f,.172f,-.010f},{.35f,.165f,.000f},{.90f,.112f,.030f},{1.30f,.048f,.085f},{1.54f,0,.150f}}};
constexpr std::array<V3,7> Brim{{{-1.20f,.045f,.095f},{-.80f,.108f,.125f},{-.25f,.140f,.135f},{.35f,.130f,.140f},{.90f,.084f,.160f},{1.30f,.034f,.180f},{1.55f,0,.185f}}};

constexpr float PegX=-.40f,PegZ=.165f;
constexpr V3 MidgePod{.425f,0,.842f},MidgeLook{-.8f,0,.6f};
constexpr Frame MidgeFace{MidgePod+MidgeLook*.036f,{0,1,0},{-.6f,0,-.8f},MidgeLook};

// A foil with a round nose, its tips swept and turned down. X counts from its middle.
void foil(Geo g,float half,float chord,float sweepBack,float droop,Mat m,int detail) {
    const int n=detail==0 ? 14 : detail==1 ? 6 : 3;
    for (bool under:{false,true}) patch(g,m,n,detail==0 ? 6 : 2,[&](float u,float v) {
        const float k=std::pow(u,2.2f),c=chord*(1-.62f*k),x=.5f*c-c*v-sweepBack*k;
        const float thick=.13f*c*std::sqrt(std::max(0.f,v))*(1-v)*1.9f;
        return V3{x,half*u,-droop*k*u+(under ? -.35f*thick : thick)};
    },under);
}

} // namespace

void midgeDisplay(Geo g,const Boat& boat,std::string_view mph) {
    Geo s=g.local(MidgeFace);
    s.text({-.010f,-.004f,.009f},{1,0,0},{0,-1,0},mph,.030f,lit(0xe9fdff,2.6f),.62f);
    s.text({.033f,-.007f,.009f},{1,0,0},{0,-1,0},"MPH",.011f,lit(0x9fd6ff,2),.62f);
    const int filled=int(std::lround(7*sat(std::abs(boat.power))));
    const Mat active=boat.power<0 ? lit(0xffb567,2.2f) : edge;
    for (int i=0;i<7;++i) {
        const float x=-.047f+.014f*i;
        s.quad({x,.014f,.009f},{x+.010f,.014f,.009f},{x+.010f,.018f,.009f},{x,.018f,.009f},i<filled ? active : faint);
    }
}

void midge(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    const int n=detail==0 ? 40 : detail==1 ? 16 : 7,k=detail==0 ? 5 : detail==1 ? 2 : 1,sides=detail==0 ? 12 : 6;
    const auto lines=[](const auto& a,const auto& b,float swell) {
        return [&a,&b,swell](float t,float v) {V3 p=lerp(curve(a,t),curve(b,t),v); p.y+=swell*std::sin(Pi*v)*std::min(1.f,p.y/.10f); return p;};
    };
    const auto under=lines(Belly,Waist,.010f),flank=lines(Waist,Shoulder,.012f),back=lines(Shoulder,Ridge,.010f);
    const auto bottom=lines(Keel,Chine,.004f),side=lines(Chine,Brim,.006f);
    bothSides(g,[&](Geo h) {
        patch(h,black,n,k,under,true);
        patch(h,paint,n,k,flank,true);
        patch(h,paint,n,k+1,back,true);
        patch(h,paint,n,k,bottom,true);
        patch(h,carbon,n,k,side,true);
        patch(h,black,n,k,[&](float t,float v) {const V3 p=curve(Brim,t); return V3{p.x,p.y*(1-v),p.z+.018f*std::sin(.5f*Pi*v)};},true);
        // Every fold of the shell carries a thread of light.
        const float lift=detail==2 ? .040f : .009f;
        band(h,edge,detail==0 ? 34 : detail==1 ? 14 : 5,1,flank,.03f,.97f,[](float) {return .92f;},[](float) {return 1.f;},lift);
        band(h,edge,detail==0 ? 34 : detail==1 ? 14 : 5,1,side,.03f,.97f,[](float) {return .01f;},[](float) {return .12f;},lift);
        // Wing on the tail of the float: thin, dihedral, its trailing edge alight.
        const auto wing=[&](float u,float v,float up) {
            const float x=lerp(lerp(-.42f,-.98f,std::pow(u,.8f)),lerp(-.98f,-1.20f,u),v);
            return V3{x,lerp(.105f,.455f,u),lerp(.080f,.205f,u*u)+up*(1-u*.7f)*std::max(.35f,std::sin(Pi*std::min(1.f,.10f+v)))};
        };
        patch(h,paint,detail==0 ? 10 : 4,detail==0 ? 4 : 1,[&](float u,float v) {return wing(u,v,.018f);});
        patch(h,carbon,detail==0 ? 10 : 4,detail==0 ? 4 : 1,[&](float u,float v) {return wing(u,v,-.010f);},true);
        if (detail<2) {
            patch(h,edge,detail ? 4 : 10,1,[&](float u,float v) {return wing(lerp(.05f,1.f,u),1,.006f)+V3{-.012f*v,0,.007f-.014f*v};});
            // Swingarm from shell to float, and the peg with its heel guard.
            sweep(h,{{{-.42f,.055f,.500f},.028f,.050f},{{-.66f,.062f,.330f},.022f,.040f},{{-.92f,.050f,.110f},.028f,.046f}},alloy,sides,detail ? 1 : 3,.4f);
            pipe(h,{{PegX,.10f,PegZ-.030f},{PegX,.285f,PegZ-.016f}},.016f,alloy,sides,1);
            sweep(h,{{{PegX-.16f,.128f,PegZ+.01f},.007f,.028f},{{PegX-.11f,.130f,PegZ+.075f},.008f,.052f},{{PegX+.04f,.136f,PegZ+.030f},.007f,.026f}},carbon,8,detail ? 1 : 3,.3f);
        }
        if (detail==0) {
            for (int i=0;i<5;++i) h.tube({PegX-.004f,.165f+.027f*float(i),PegZ-.006f},{PegX+.004f,.165f+.027f*float(i),PegZ-.004f},.018f,pad,8);
            // Gills behind the shoulder and the panel joint around the battery door.
            for (int i=0;i<4;++i) band(h,pit,4,1,flank,.565f+.026f*float(i),.578f+.026f*float(i),[](float) {return .26f;},[](float) {return .72f;},.007f);
            band(h,black,14,1,back,.66f,.93f,[](float) {return .30f;},[](float u) {return .42f-.06f*u;},.007f);
            // Slit lamp in the brow.
            band(h,lit(0xeaf6ff,3.6f),6,1,back,.835f,.935f,[](float u) {return .10f+.03f*u;},[](float u) {return .34f-.10f*u;},.010f);
        }
    });
    if (detail<2) {
        // Dark belly on the float, and the collars its two legs go through.
        bothSides(g,[&](Geo h) {
            band(h,carbon,detail ? 14 : 34,detail ? 1 : 2,bottom,0,.955f,[](float) {return 0.f;},[](float u) {return .60f-.18f*u;},detail ? .014f : .008f);
            if (detail==0) {
                strake(h,black,20,bottom,.62f,.02f,.78f,.018f,.012f);
                for (int i=0;i<3;++i) band(h,pit,3,1,side,.36f+.030f*float(i),.378f+.030f*float(i),[](float) {return .34f;},[](float) {return .80f;},.007f);
                for (int i=0;i<4;++i) {const Frame f=onHull(back,.56f+.115f*float(i),.90f-.16f*float(i%2)); h.tube(f.origin,f.origin+f.z*.006f,.0075f,alloy,6);}
            }
        });
        for (V3 p:{V3{-.40f,.030f,-.165f},V3{.915f,.026f,-.118f}})
            sweep(g,{{{p.x,0,p.z+.045f},p.y+.016f,.150f},{{p.x-.004f,0,p.z-.020f},p.y+.010f,.132f},{{p.x-.008f,0,p.z-.050f},p.y,.112f}},black,sides,1,.2f,{1,0,0});
        // Damper between shell and float, its coil in the color of the shell.
        const V3 foot{-.80f,0,.120f},top{-.635f,0,.500f},run=unit(top-foot),wide{0,1,0},rise=cross(run,wide);
        g.tube(foot,lerp(foot,top,.55f),.021f,black,sides);
        g.tube(foot,top,.010f,alloy,sides);
        std::vector<Sweep> coil;
        const int turns=detail ? 5*6 : 6*10;
        for (int i=0;i<=turns;++i) {
            const V2 a=dir(Tau*float(i)/(detail ? 6.f : 10.f));
            coil.push_back({lerp(foot,top,lerp(.20f,.88f,float(i)/float(turns)))+wide*(.034f*a.x)+rise*(.034f*a.y),.0062f,.0062f});
        }
        sweep(g,coil,paint,detail ? 3 : 5,1);
        for (float t:{.18f,.90f}) g.tube(lerp(foot,top,t-.012f),lerp(foot,top,t+.012f),.041f,black,sides);
    }
    if (detail==0) {
        for (bool port:{false,true}) lettering(g,side,.72f,.52f,"PS 0918",.046f,Mat{0xc9d2d6,.4f},.66f,port);
        // Charging port on the nose of the float, cable from the cells up to the shell.
        g.tube({.93f,0,.172f},{.93f,0,.184f},.030f,black,16);
        g.torus({.93f,0,.184f},Up,.027f,.004f,edge,18,5);
        for (float s:{-1.f,1.f}) pipe(g,{{.14f,.045f*s,.215f},{.22f,.055f*s,.250f},{.23f,.050f*s,.310f},{.16f,.045f*s,.345f}},.010f,s>0 ? Mat{0xe07a22,.5f} : black,6,4);
        // Seams across the saddle.
        for (float u:{.30f,.40f,.50f,.60f}) {
            std::vector<Sweep> stitch;
            for (int i=0;i<=8;++i) {const float v=float(i)/8,w=2*v-1; const float t=lerp(.175f,.545f,u-.05f*w*w),a=lerp(-.70f,.70f,v); V3 p=back(t,1-std::abs(a)); p.y=std::copysign(p.y,a); p.z+=.017f+.012f*(1-a*a)*std::sin(Pi*(u-.05f*w*w)); stitch.push_back({p,.0035f,.0035f});}
            sweep(g,stitch,black,5,1,0,{1,0,0});
        }
    }
    // Closed stern of the float with a lamp across it, and the tail lamp under the seat.
    bothSides(g,[&](Geo h) {transom(h,black,k,1,bottom); transom(h,black,k,1,side);});
    if (detail<2) {
        cushion(g,{-1.196f,0,.060f},{.022f,.070f,.018f},.006f,lit(0xff2b20,3),detail ? 0 : 1);
        cushion(g,{-1.218f,0,.824f},{.018f,.060f,.016f},.006f,lit(0xff2b20,3.4f),detail ? 0 : 1);
    }
    // Battery in the gap: a dark cradle, the cells behind bars.
    cushion(g,{-.13f,0,.205f},{.62f,.150f,.130f},.030f,black,detail==0 ? 2 : 0);
    if (detail<2) {
        for (float s:{-1.f,1.f}) for (int i=0;i<6;++i)
            cushion(g,{-.375f+.098f*float(i),s*.077f,.210f},{.062f,.014f,.076f},.005f,i<5 ? cell : faint,detail ? 0 : 1);
        g.beam({-.38f,0,.27f},{-.30f,0,.48f},.07f,.09f,alloy); // Posts that carry the shell.
    } else g.box({-.25f,0,.34f},{.10f,.07f,.30f},black);
    sweep(g,{{{.52f,0,.10f},.085f,.24f},{{.55f,0,.20f},.080f,.20f},{{.56f,0,.30f},.095f,.22f}},carbon,sides,detail ? 1 : 2,.3f,{1,0,0});

    // Saddle and tail pad.
    const auto seat=[&](float u,float v) {
        const float t=lerp(.175f,.545f,u),w=lerp(-.86f,.86f,v);
        V3 p=back(t,1-std::abs(w));
        p.y=std::copysign(p.y,w);
        p.z+=.016f+.012f*(1-w*w)*std::sin(Pi*u);
        return p;
    };
    patch(g,pad,detail==0 ? 18 : detail==1 ? 8 : 3,detail==0 ? 10 : 4,seat);
    if (detail==0) for (float w:{.10f,.90f}) {
        std::vector<Sweep> seam;
        for (int i=0;i<=16;++i) seam.push_back({seat(float(i)/16,w)+Up*.001f,.0035f,.0035f});
        sweep(g,seam,edge,5,1);
    }

    // Clip-ons, a small speed and power display, and a fly screen.
    bothSides(g,[&](Geo h) {
        pipe(h,{{.40f,.03f,.800f},{.40f,.13f,.842f},{.36f,.23f,.850f},{.31f,.345f,.838f}},.0125f,alloy,sides-2,detail ? 1 : 3);
        pipe(h,{{.338f,.265f,.848f},{.302f,.375f,.836f}},.0185f,pad,sides-2,1);
        if (detail==0) {
            pipe(h,{{.385f,.215f,.846f},{.395f,.27f,.842f},{.360f,.36f,.832f}},.006f,alloy,6,3);
            cushion(h,{.372f,.195f,.858f},{.050f,.055f,.030f},.008f,black,1);
            h.cone({.302f,.375f,.836f},{.299f,.384f,.835f},.021f,.018f,edge,10);
        }
    });
    if (detail<2) {
        cushion(g,MidgePod,{.040f,.130f,.060f},.012f,black,detail ? 1 : 2);
        g.local(MidgeFace).quad({-.052f,-.022f,0},{.052f,-.022f,0},{.052f,.022f,0},{-.052f,.022f,0},Mat{0x07222a,.2f,0,.7f});
        patch(g,clear(70),detail ? 4 : 10,detail ? 2 : 5,[](float u,float v) {
            const float a=lerp(-1.25f,1.25f,u);
            return V3{lerp(.62f,.47f,v)+.070f*std::cos(a),(.125f-.035f*v)*std::sin(a)/.95f,lerp(.745f,.945f,v)-.050f*(1-std::cos(a))};
        });
        if (detail==0) for (bool port:{false,true}) lettering(g,flank,.765f,.46f,"MIDGE",.072f,Mat{0xf4f7f8,.35f},.80f,port);
    }

    // Main strut with the drive pod in a ring, and the big foil.
    const Mat wet{0x2b3238,.22f,.45f};
    sweep(g,{{{-.40f,0,-.12f},.020f,.110f},{{-.43f,0,-.45f},.015f,.080f},{{-.45f,0,-.76f},.014f,.075f}},wet,detail==0 ? 14 : 6,detail==0 ? 3 : 1,0,{1,0,0});
    sweep(g,{{{-.16f,0,-.770f},.006f,.006f},{{-.22f,0,-.770f},.032f,.032f},{{-.36f,0,-.770f},.045f,.045f},{{-.58f,0,-.770f},.036f,.036f}},wet,sides,detail==0 ? 3 : 1);
    bothSides(g.local({-.36f,0,-.770f}),[&](Geo h) {foil(h,.455f,.175f,.085f,.060f,wet,detail);});
    if (detail<2) for (float s:{-1.f,1.f}) cushion(g,{-.470f,.440f*s,-.828f},{.055f,.012f,.010f},.004f,edge,detail ? 0 : 1);
    if (detail==0) g.torus({-.640f,0,-.770f},{1,0,0},.112f,.008f,wet,26,6);
    if (detail==0) for (int i=0;i<3;++i) {const V2 a=dir(.5f*Pi+Tau*float(i)/3); g.beam({-.61f,a.x*.03f,-.770f+a.y*.03f},{-.638f,a.x*.108f,-.770f+a.y*.108f},.010f,.022f,wet);}
    Watercraft::Part screw{Watercraft::Moves::Screw,{-.615f,0,-.770f},{}};
    propeller({screw.mesh},3,.100f,.60f,.24f,alloy,detail);
    if (detail<2) Geo{screw.mesh}.cone({.01f,0,0},{-.045f,0,0},.030f,.006f,alloy,sides);
    out.parts.push_back(std::move(screw));

    // The front leg steers, foil and all.
    Watercraft::Part front{Watercraft::Moves::Rudder,{.92f,0,-.06f},{}};
    Geo f{front.mesh};
    sweep(f,{{{0,0,.02f},.016f,.060f},{{-.03f,0,-.35f},.012f,.050f},{{-.05f,0,-.665f},.011f,.045f}},wet,detail==0 ? 12 : 6,detail==0 ? 3 : 1,0,{1,0,0});
    sweep(f,{{{.055f,0,-.675f},.004f,.004f},{{.01f,0,-.675f},.020f,.020f},{{-.13f,0,-.675f},.008f,.008f}},wet,sides,detail==0 ? 3 : 1);
    bothSides(f.local({-.03f,0,-.675f}),[&](Geo h) {foil(h,.275f,.110f,.045f,-.030f,wet,detail);});
    out.parts.push_back(std::move(front));

    Crew c;
    c.hip={-.40f,0,.775f};
    c.chest={-.115f,0,1.205f};
    c.hand={V3{.320f,-.320f,.848f},V3{.320f,.320f,.848f}};
    c.foot={V3{PegX-.04f,-.225f,PegZ+.006f},V3{PegX-.04f,.225f,PegZ+.006f}};
    c.knees=.28f;
    c.helmet=true;
    c.vest=0x14b7cc;
    helmsman(out,{},c,detail);
}

} // namespace night

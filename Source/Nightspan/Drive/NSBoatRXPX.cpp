#include "NSOutboard.h"

// Sea-Doo RXP-X 325: 3.32 m long and 1.25 m wide, on its deep T3-R hull.
namespace night {
namespace {

constexpr Mat black{0x14171a,.52f}, trim{0x1b1f23,.66f}, gloss{0x0b0d10,.16f,.30f}, grey{0x4b5157,.74f}, pit{0x07090b,.85f};
constexpr Mat mat{0x33393e,.86f}, metal=steel(0x9aa3aa,.30f), silver{0x68717a,.24f,.45f};

// Lime with green as in the launch colors, white on red and a hot red on everything else.
RGB accentOf(RGB paint) {
    const float r=float(paint>>16&255),g=float(paint>>8&255),b=float(paint&255);
    if (g>1.25f*r && g>1.2f*b) return 0xc4ea2a;
    return r>1.8f*g ? 0xf1f1ec : 0xea3f1c;
}

constexpr std::array<V3,10> Keel{{{-1.50f,0,-.215f},{-1.25f,0,-.225f},{-.75f,0,-.25f},{-.2f,0,-.275f},{.35f,0,-.28f},{.80f,0,-.268f},{1.14f,0,-.205f},{1.38f,0,-.105f},{1.53f,0,.005f},{1.61f,0,.085f}}};
constexpr std::array<V3,10> Chine{{{-1.50f,.485f,-.085f},{-1.25f,.505f,-.09f},{-.75f,.52f,-.092f},{-.2f,.52f,-.088f},{.35f,.50f,-.072f},{.80f,.435f,-.042f},{1.14f,.325f,-.004f},{1.38f,.205f,.035f},{1.55f,.085f,.068f},{1.61f,0,.085f}}};
constexpr std::array<V3,10> Side{{{-1.51f,.545f,.128f},{-1.25f,.585f,.128f},{-.75f,.606f,.128f},{-.2f,.610f,.128f},{.35f,.598f,.128f},{.80f,.540f,.130f},{1.16f,.425f,.138f},{1.43f,.285f,.150f},{1.62f,.130f,.162f},{1.69f,0,.166f}}};
constexpr std::array<V3,10> Rail{{{-1.545f,.555f,.158f},{-1.25f,.605f,.158f},{-.75f,.623f,.158f},{-.2f,.625f,.158f},{.35f,.615f,.158f},{.80f,.565f,.166f},{1.16f,.455f,.192f},{1.45f,.315f,.215f},{1.67f,.150f,.232f},{1.75f,0,.238f}}};
constexpr std::array<V3,10> Lip{{{-1.525f,.530f,.196f},{-1.25f,.585f,.192f},{-.75f,.606f,.190f},{-.2f,.608f,.190f},{.35f,.596f,.194f},{.80f,.535f,.214f},{1.13f,.420f,.258f},{1.38f,.285f,.296f},{1.56f,.135f,.318f},{1.61f,0,.324f}}};
constexpr std::array<V3,10> Crest{{{-1.45f,.430f,.288f},{-1.20f,.455f,.325f},{-.75f,.445f,.362f},{-.22f,.500f,.232f},{.30f,.470f,.290f},{.72f,.375f,.392f},{1.02f,.305f,.420f},{1.24f,.215f,.420f},{1.42f,.105f,.402f},{1.48f,0,.394f}}};

V3 bottom(float t,float v) {return lerp(curve(Keel,t),curve(Chine,t),v);}
V3 side(float t,float v) {
    V3 p=lerp(curve(Chine,t),curve(Side,t),v);
    p.y+=.016f*std::sin(Pi*v)*smooth(1,.8f,t); // A soft barrel, then a hollow bow.
    return p;
}
V3 deckEdge(float t,float v) { // The flat, folded shoulder between bumper and crest.
    V3 p=lerp(curve(Lip,t),curve(Crest,t),v);
    p.z+=.018f*std::sin(Pi*v)*smooth(.45f,.75f,t);
    return p;
}
float crestAt(float x) { // Where on the lines the crest stands at this X.
    float a=0,b=1;
    for (int i=0;i<16;++i) {
        const float m=.5f*(a+b);
        (curve(Crest,m).x<x ? a : b)=m;
    }
    return .5f*(a+b);
}
float well(float x) {return section(x,{{-.74f,.350f},{-.60f,.150f},{-.45f,.098f},{.30f,.098f},{.52f,.135f},{.70f,.37f}});}
float saddle(float x) {return section(x,{{-1.02f,.40f},{-.62f,.53f},{-.40f,.500f},{-.24f,.474f},{-.10f,.468f},{.03f,.500f},{.17f,.585f},{.30f,.635f},{.44f,.655f},{.60f,.670f}});}
float thigh(float x) {return section(x,{{-1.02f,.205f},{-.55f,.170f},{-.24f,.138f},{.02f,.128f},{.22f,.142f},{.42f,.165f},{.60f,.180f}});}

// The saddle from its crown over the edge of the pad down to the footwell.
V3 pad(float x,float v) {
    const float a=.5f*Pi*v;
    return {x,thigh(x)*std::sin(a),saddle(x)-.040f*(1-std::cos(a))};
}
V3 flankOf(float x,float v) {
    const V3 a=pad(x,1);
    const float foot=section(x,{{-1.02f,.30f},{-.45f,.262f},{.25f,.262f},{.60f,.30f}});
    V3 p=lerp(a,V3{x,foot,well(x)-.012f},v);
    p.y-=.030f*std::sin(Pi*v)*smooth(-.8f,-.3f,x);
    return p;
}

constexpr std::array<V3,8> Ridge{{{.50f,0,.662f},{.66f,0,.690f},{.82f,0,.697f},{.98f,0,.668f},{1.14f,0,.612f},{1.30f,0,.535f},{1.42f,0,.462f},{1.50f,0,.405f}}};
constexpr std::array<V3,8> Fold{{{.50f,.115f,.648f},{.66f,.140f,.672f},{.82f,.150f,.672f},{.98f,.142f,.640f},{1.14f,.120f,.582f},{1.30f,.088f,.505f},{1.42f,.052f,.438f},{1.50f,.012f,.402f}}};
constexpr std::array<V3,8> Brow{{{.50f,.205f,.590f},{.66f,.240f,.594f},{.82f,.258f,.576f},{.98f,.256f,.540f},{1.14f,.232f,.492f},{1.30f,.176f,.440f},{1.42f,.102f,.408f},{1.51f,.018f,.392f}}};
constexpr std::array<V3,8> Foot{{{.50f,.285f,.300f},{.66f,.330f,.350f},{.82f,.325f,.385f},{.98f,.298f,.398f},{1.14f,.252f,.402f},{1.30f,.186f,.402f},{1.42f,.110f,.396f},{1.51f,.020f,.384f}}};

void hullOfIt(Geo g,Mat paint,RGB accent,int detail) {
    const int n=detail==0 ? 44 : detail==1 ? 18 : 6;
    const int k=detail==0 ? 5 : detail==1 ? 2 : 1;
    patch(g,paint,n,k,bottom,true);
    patch(g,paint,n,k,side,true);
    if (detail==0) {
        // Three steps of the deep V, and a dark chine that throws the spray down.
        strake(g,paint,22,bottom,.34f,0,.80f,.034f,.016f);
        strake(g,paint,22,bottom,.66f,0,.84f,.036f,.016f);
        strake(g,trim,26,side,.02f,0,.93f,.020f,.020f);
        band(g,Mat{tint(paint.color,.42f),.25f,.4f},26,1,side,.02f,.90f,[](float) {return .20f;},[](float u) {return .26f+.12f*u;},.008f);
    }
    // Bumper all around, with a step in its face.
    const auto lower=[&](float t,float v) {return lerp(curve(Side,t),curve(Rail,t),v);};
    const auto upper=[&](float t,float v) {return lerp(curve(Rail,t),curve(Lip,t),v);};
    patch(g,black,n,1,lower,true);
    patch(g,black,n,detail ? 1 : 2,upper,true);
    if (detail==0) {
        band(g,trim,36,1,upper,.02f,.62f,[](float) {return .20f;},[](float) {return .62f;},.004f);
        for (float t:{.045f,.30f,.745f}) {
            const Frame f=onHull(upper,t,.55f);
            g.tube(f.origin,f.origin+f.z*.009f,.011f,gloss,8);
        }
    }
    patch(g,paint,n,detail==0 ? 4 : detail==1 ? 2 : 1,deckEdge,true);
    if (detail<2) {
        // Tread panel on the rear shoulder in three cuts, a line of accent around it.
        for (int i=0;i<3;++i) {
            const float a=.115f+.052f*float(i);
            band(g,mat,4,1,deckEdge,a,a+.047f,[&](float u) {return .30f+.12f*(float(i)+u)/3;},[&](float u) {return .86f-.16f*(float(i)+u)/3;});
        }
        band(g,Mat{accent,.36f},14,1,deckEdge,.10f,.33f,[](float u) {return .90f+.06f*u-.02f;},[](float u) {return .96f+.02f*u;},.007f);
        // A dark arrow along the bow.
        band(g,Mat{tint(paint.color,.55f),.24f,.4f},14,1,deckEdge,.56f,.88f,[](float u) {return .10f+.30f*u;},[](float u) {return .22f+.22f*u;},.007f);
    }
    // Transom: hull, then the bumper that wraps around the stern.
    // The enamel ends at the bumper. Below it the pump sits in a dark tunnel.
    transom(g,paint,k,detail==0 ? 6 : 1,bottom);
    transom(g,paint,k,detail==0 ? 6 : 1,side);
    transom(g,black,1,detail==0 ? 6 : 1,lower);
    transom(g,black,detail ? 1 : 2,detail==0 ? 6 : 1,upper);
    if (detail<2) {
        patch(g,pit,1,detail ? 4 : 8,[](float u,float v) {const float a=.5f*Pi*(1-v); return V3{-1.516f,.165f*std::cos(a)*(1-u),lerp(-.105f+.150f*std::sin(a),-.105f,u)};},true);
        patch(g,pit,1,1,[](float u,float v) {return V3{-1.516f,.165f*v,lerp(-.200f+.115f*v,-.105f,u)};});
    }
    // Boarding deck between the shoulders, a little dished.
    const auto stern=[&](float u,float v) {
        const float t=lerp(0.f,crestAt(-.66f),u);
        const V3 c=curve(Crest,t);
        return V3{c.x,c.y*(1-v),c.z-.030f*smooth(0,.16f,v)};
    };
    patch(g,black,detail<2 ? 12 : 3,detail==0 ? 6 : detail==1 ? 3 : 1,stern,true);
    const auto lip=[&](float u,float v) { // From the lip of the bumper up to that deck.
        const V3 a=curve(Lip,0),b=curve(Crest,0);
        const V3 p=lerp(a,b,u);
        return V3{p.x,p.y*v,p.z-.030f*u*smooth(1,.84f,v)};
    };
    patch(g,trim,detail ? 1 : 3,detail==0 ? 6 : 2,lip);
}

void footwells(Geo g,Mat paint,int detail) {
    const int n=detail==0 ? 26 : detail==1 ? 11 : 5;
    const float back=-.68f,front=.70f;
    const auto wall=[&](float u,float v) {
        const float x=lerp(back,front,u);
        const V3 c=curve(Crest,crestAt(x));
        const float z=std::min(well(x),c.z);
        return V3{x,c.y-.045f*v,lerp(c.z,z,v)};
    };
    const auto floor=[&](float u,float v) {
        const float x=lerp(back,front,u);
        const V3 c=wall(u,1);
        const float inner=section(x,{{-1.02f,.30f},{-.45f,.262f},{.25f,.262f},{.60f,.30f}});
        return lerp(c,V3{x,std::min(inner-.012f,c.y),c.z},v);
    };
    patch(g,paint,n,detail ? 1 : 3,wall,true);
    patch(g,trim,n,detail ? 1 : 2,floor,true);
    if (detail==0) for (int i=0;i<13;++i) { // Ribs of the mat under the boots.
        const float x=-.40f+.056f*float(i),z=well(x);
        const float a=.276f,b=curve(Crest,crestAt(x)).y-.055f;
        g.beam({x,a,z+.006f},{x,b,z+.006f},.026f,.014f,mat);
    }
}

void seatOfIt(Geo g,Mat accent,int detail) {
    const int n=detail==0 ? 34 : detail==1 ? 14 : 5,k=detail==0 ? 6 : detail==1 ? 3 : 1;
    const auto span=[](float a,float b,auto f) {return [=](float u,float v) {return f(lerp(a,b,u),v);};};
    patch(g,black,n,k,span(-1.02f,.60f,[](float x,float v) {return flankOf(x,1-v);}),true);
    // Grey suede in the saddle, black grip towards the tank.
    patch(g,grey,n*2/3,k,span(-.42f,.16f,[](float x,float v) {return pad(x,1-v);}),true);
    patch(g,trim,n/3+1,k,span(.16f,.60f,[](float x,float v) {return pad(x,1-v);}),true);
    patch(g,trim,n/3+1,k,span(-1.02f,-.42f,[](float x,float v) {return pad(x,1-v);}),true);
    const auto back=[&](float u,float v) {const V3 p=flankOf(-1.02f,1-u); return V3{p.x,p.y*v,p.z};}; // Closes the hump aft.
    patch(g,black,2,2,back);
    if (detail<2) {
        // Piping along the edge, two seams across and the knee pocket below.
        std::vector<Sweep> cord;
        const int s=detail ? 6 : 18;
        for (int i=0;i<=s;++i) {const V3 p=pad(lerp(-.40f,.50f,float(i)/float(s)),.96f); cord.push_back({p+V3{0,.001f,.001f},.0045f,.0045f});}
        sweep(g,cord,accent,detail ? 4 : 6,1);
    }
    if (detail==0) {
        for (float x:{-.27f,.13f}) {
            std::vector<Sweep> seam;
            for (int i=0;i<=8;++i) seam.push_back({pad(x+.05f*float(i*i)/64,.94f*float(i)/8)+Up*.001f,.0035f,.0035f});
            sweep(g,seam,black,5,1,0,{1,0,0});
        }
        patch(g,grey,14,4,[](float u,float v) {
            const float x=lerp(-.36f,.30f,u),lift=.012f*std::sin(Pi*sat(u))*std::sin(Pi*v);
            return flankOf(x,.62f-.50f*v)+V3{0,.004f+lift,0};
        },true);
        g.text(flankOf(-.60f,.45f)+V3{0,.014f,0},{1,0,0},unit(V3{0,-.25f,1}),"X",.13f,mat,.9f);
    }
}

// Backrest that holds the rider under power.
void bolster(Geo g,Mat accent,int detail) {
    const int sides=detail==0 ? 20 : detail==1 ? 10 : 6,steps=detail==0 ? 4 : detail==1 ? 2 : 1;
    sweep(g,{{{-.735f,0,.628f},.085f,.012f},{{-.66f,0,.612f},.150f,.036f},{{-.54f,0,.590f},.178f,.066f},{{-.44f,0,.576f},.180f,.082f},{{-.395f,0,.568f},.170f,.080f}},accent,sides,steps,.38f);
    sweep(g,{{{-.420f,0,.566f},.166f,.074f},{{-.375f,0,.560f},.160f,.070f},{{-.348f,0,.552f},.130f,.050f}},grey,sides,steps,.38f);
    if (detail==0) {
        cushion(g,{-.61f,0,.560f},{.30f,.20f,.09f},.03f,black,2);
        pipe(g,{{-.70f,-.075f,.565f},{-.79f,-.080f,.545f},{-.815f,0,.540f},{-.79f,.080f,.545f},{-.70f,.075f,.565f}},.011f,trim,8,4);
    }
}

void hood(Geo g,Mat accent,int detail) {
    const int n=detail==0 ? 24 : detail==1 ? 11 : 6,k=detail==0 ? 4 : detail==1 ? 2 : 1;
    const auto spine=[](float t,float v) {return lerp(curve(Fold,t),curve(Ridge,t),v);};
    const auto cheek=[](float t,float v) {V3 p=lerp(curve(Brow,t),curve(Fold,t),v); p.z-=.010f*std::sin(Pi*v); return p;};
    const auto skirt=[](float t,float v) {V3 p=lerp(curve(Foot,t),curve(Brow,t),v); p.y+=.020f*std::sin(Pi*v)*(1-t); return p;};
    patch(g,silver,n,k,spine,true);
    patch(g,gloss,n,k,cheek,true);
    patch(g,black,n,k,skirt,true);
    const auto bulkhead=[&](float u,float v) {const std::array<V3,4> e{{Foot[0],Brow[0],Fold[0],Ridge[0]}}; const V3 p=curve(e,u); return V3{p.x,p.y*v,p.z};};
    patch(g,black,detail<2 ? 6 : 3,detail ? 1 : 3,bulkhead);
    // The side panel in the second color runs from the knee to the nose, thick enough to cast a shadow.
    const auto panelLine=[&](float u,float v,float lift) {
        const float t=lerp(.0f,.62f,u);
        const float low=lerp(.20f,.10f,u)+.0f,high=lerp(.92f,.36f,std::pow(u,1.4f));
        const Frame f=onHull(skirt,t,lerp(low,high,v));
        return f.origin+f.z*lift+V3{-.10f*(1-u)*(1-u)*(1-.6f*v),0,0};
    };
    patch(g,accent,detail==0 ? 16 : detail==1 ? 7 : 3,detail==0 ? 4 : 1,[&](float u,float v) {return panelLine(u,v,detail==2 ? .040f : .022f);},true);
    if (detail<2) for (float edge:{0.f,1.f})
        patch(g,accent,detail==0 ? 16 : 7,1,[&](float u,float v) {return panelLine(u,edge,edge>0 ? .022f*(1-v) : .022f*v);},true);
    if (detail==2) return;
    // Scoop on the hood with its dark throat, vents in the cheeks and a lamp in each nostril.
    patch(g,gloss,detail ? 4 : 10,k,[&](float u,float v) {
        const float t=lerp(.40f,.80f,u);
        const Frame f=onHull(spine,t,lerp(.18f,1.f,v));
        return f.origin+Up*(.004f+.022f*std::sin(Pi*std::min(1.f,.18f+u))*smooth(0,.35f,v));
    },true);
    band(g,pit,detail ? 3 : 8,1,cheek,.44f,.74f,[](float u) {return .30f+.10f*u;},[](float u) {return .62f-.14f*u;},.008f);
    band(g,lit(0xdfeaff,2.2f),detail ? 3 : 8,1,cheek,.66f,.90f,[](float) {return .16f;},[](float u) {return .30f-.08f*u;},.011f);
    // Wind deflector, a thin blade that rises toward the rider.
    const auto blade=[&](float u,float v,float under) {
        const float y=.165f*(1-v),rise=std::pow(1-u,1.5f);
        return V3{lerp(.70f,.94f,u)+.05f*(1-v)*(1-u),y,lerp(.678f,.692f,1-u)-.020f*(1-v)*(1-v)+.072f*rise-under};
    };
    patch(g,glass(0x15191d,.4f),detail ? 3 : 8,k,[&](float u,float v) {return blade(u,v,0);},true);
    patch(g,black,detail ? 3 : 8,k,[&](float u,float v) {return blade(u,v,.007f);});
    patch(g,black,1,k,[&](float u,float v) {return blade(0,v,.007f*(1-u));},true);
}

// Mirror pod on its stalk, with glass that looks back at the rider.
void mirror(Geo g,int detail) {
    const int sides=detail==0 ? 14 : 8,steps=detail==0 ? 3 : 1;
    sweep(g,{{{.700f,.352f,.634f},.068f,.034f},{{.735f,.354f,.634f},.073f,.038f},{{.83f,.335f,.622f},.062f,.036f},{{.95f,.290f,.596f},.036f,.022f},{{1.03f,.255f,.570f},.010f,.008f}},black,sides,steps,.35f);
    sweep(g,{{{.78f,.225f,.600f},.040f,.018f},{{.80f,.290f,.616f},.034f,.016f}},black,8,1,.3f);
    if (detail==0) sweep(g,{{{.6995f,.352f,.634f},.058f,.026f},{{.690f,.352f,.634f},.056f,.024f}},glass(0x7f95a3,.85f),14,1,.35f);
}

constexpr Frame ScreenFace{{.372f,0,.800f},{0,1,0},{-.8f,0,-.6f},{-.6f,0,.8f}};

void controls(Geo g,Mat accent,int detail) {
    const int sides=detail==0 ? 12 : detail==1 ? 6 : 4;
    // Neck, clamp and the screen in its pod.
    sweep(g,{{{.52f,0,.655f},.062f,.050f},{{.46f,0,.715f},.050f,.042f},{{.405f,0,.765f},.046f,.030f}},black,sides,detail ? 1 : 3,.4f);
    if (detail<2) {
        cushion(g,{.425f,0,.790f},{.10f,.20f,.038f},.014f,trim,detail ? 1 : 2);
        Geo s=g.local(ScreenFace);
        cushion(s,{0,0,-.004f},{.176f,.074f,.020f},.007f,gloss,detail ? 1 : 2);
        s.quad({-.078f,-.028f,.0145f},{.078f,-.028f,.0145f},{.078f,.028f,.0145f},{-.078f,.028f,.0145f},{0x0b1c26,.2f,0,.6f});
    }
    bothSides(g,[&](Geo h) {
        pipe(h,{{.395f,0,.778f},{.385f,.10f,.790f},{.355f,.20f,.800f},{.320f,.29f,.792f},{.290f,.405f,.776f}},.0135f,trim,detail==0 ? 8 : 5,detail==0 ? 4 : 1);
        pipe(h,{{.330f,.262f,.796f},{.308f,.335f,.787f},{.286f,.420f,.774f}},.0195f,accent,detail==0 ? 10 : 5,detail==0 ? 3 : 1);
        if (detail==2) return;
        h.cone({.286f,.420f,.774f},{.283f,.431f,.7725f},.024f,.021f,accent,sides);
        cushion(h,{.358f,.205f,.802f},{.070f,.085f,.046f},.014f,black,detail ? 1 : 2);
        if (detail) return;
        pipe(h,{{.372f,.225f,.796f},{.392f,.28f,.790f},{.372f,.36f,.782f},{.350f,.395f,.778f}},.0065f,metal,6,4); // Throttle and brake lever.
        for (int i=0;i<3;++i) h.tube({.330f,.186f+.018f*float(i),.812f},{.322f,.186f+.018f*float(i),.816f},.0065f,i==1 ? Mat{0xd8302a,.4f} : metal,8);
        pipe(h,{{.40f,.17f,.786f},{.45f,.12f,.760f},{.47f,.05f,.725f}},.006f,black,6,3);
    });
    if (detail==0) { // Shut off cord to the vest.
        pipe(g,{{.345f,-.18f,.790f},{.25f,-.20f,.700f},{.12f,-.15f,.700f},{.02f,-.10f,.765f}},.005f,Mat{0xd8302a,.5f},6,5);
    }
}

void stern(Geo g,int detail) {
    // Sponsons bolted to the hull.
    const auto plate=[&](float u,float v) { // From its upper root around the blade to the lower one.
        const float x=lerp(-1.40f,-.60f,u),fat=smooth(0,.10f,u)*smooth(1,.62f,u);
        const float t=crestAt(x);
        const std::array<V3,4> rim{{{x,0,.092f},{x,.052f*fat+.004f,.060f},{x,.060f*fat+.004f,-.030f},{x,0,-.070f}}};
        const V3 p=curve(rim,v);
        const float z=p.z*lerp(.45f,1.f,fat)+.010f*(1-fat);
        const float high=sat((z+.088f)/.216f);
        return V3{x,side(t,high).y+p.y,z};
    };
    patch(g,black,detail==0 ? 18 : 7,detail==0 ? 8 : 3,plate);
    if (detail==0) for (float x:{-1.24f,-1.09f,-.94f,-.80f}) {
        const float y=side(crestAt(x),.5f).y+.054f*smooth(.62f,1,1-(x+1.40f)/.80f+.38f);
        g.tube({x,y-.010f,.012f},{x,y+.012f,.012f},.013f,metal,8);
        g.tube({x,y+.012f,.012f},{x,y+.020f,.012f},.007f,pit,6);
    }
    if (detail==2) return;
    // Trim tab under the transom, and the grate the pump draws through.
    cushion(g,{-1.46f,.33f,-.140f},{.20f,.17f,.034f},.010f,black,detail ? 0 : 2);
    band(g,pit,detail ? 4 : 12,1,bottom,.255f,.435f,[](float) {return 0.f;},[](float u) {return .20f*std::sin(Pi*(.12f+.76f*u));},.009f);
    if (detail==0) {
        for (float v:{.035f,.085f,.135f}) {
            std::vector<Sweep> rib;
            for (int i=0;i<=8;++i) {const Frame f=onHull(bottom,lerp(.245f,.445f,float(i)/8),v); rib.push_back({f.origin+f.z*.013f,.0065f,.009f});}
            sweep(g,rib,metal,6,1);
        }
        for (float y:{.275f,.385f}) g.tube({-1.545f,y,-.140f},{-1.551f,y,-.140f},.010f,metal,6);
        for (float x:{-1.42f,-1.18f}) g.tube({x,.095f,-.234f},{x,.095f,-.241f},.011f,metal,6);
        cushion(g,{-1.30f,.052f,-.240f},{.38f,.020f,.020f},.006f,black,1);
        // Drain plug in its flange and a folding step below the bumper.
        g.tube({-1.498f,.235f,-.045f},{-1.510f,.235f,-.045f},.030f,trim,12);
        g.tube({-1.510f,.235f,-.045f},{-1.522f,.235f,-.045f},.017f,black,6);
        g.tube({-1.512f,.30f,.103f},{-1.512f,.46f,.103f},.011f,trim,8);
        for (float y:{.31f,.45f}) cushion(g,{-1.512f,y,.104f},{.030f,.034f,.036f},.008f,black,1);
    }
    // Tread mats with their cuts, and the ring mounts for the luggage.
    for (int i=0;i<3;++i) {
        const float a=.045f+.125f*float(i);
        cushion(g,{-1.315f+.20f*float(i),a*.0f+.265f,.294f+.018f*float(i)},{.185f,.21f,.018f},.006f,mat,detail ? 0 : 1);
    }
    cushion(g,{-1.20f,.0f,.300f},{.42f,.24f,.020f},.007f,trim,1);
    if (detail==0) {
        g.torus({-1.08f,.11f,.316f},Up,.040f,.007f,trim,18,6);
        g.tube({-1.08f,.11f,.300f},{-1.08f,.11f,.317f},.030f,black,14);
    }
}

} // namespace

void rxpXDisplay(Geo g,const Boat& boat,std::string_view mph) {
    Geo s=g.local(ScreenFace);
    s.text({-.012f,-.004f,.024f},{1,0,0},{0,-1,0},mph,.044f,lit(0xeaf6ff,2.4f),.62f);
    s.text({.052f,-.012f,.024f},{1,0,0},{0,-1,0},"MPH",.013f,lit(0x9fd6ff,2),.62f);
    const RGB color=boat.power<0 ? 0xffb567 : accentOf(boatColor(boat.vessel,boat.livery));
    const int filled=int(std::lround(9*sat(std::abs(boat.power))));
    for (int i=0;i<9;++i) {
        const float x=-.072f+.016f*i;
        s.quad({x,.019f,.0225f},{x+.012f,.019f,.0225f},{x+.012f,.025f,.0225f},{x,.025f,.0225f},
               i<filled ? lit(color,2.2f) : lit(0x31424c,.4f));
    }
}

void rxpX(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    const Mat accent{accentOf(paint.color),.34f};
    bothSides(g,[&](Geo h) {
        hullOfIt(h,paint,accent.color,detail);
        footwells(h,paint,detail);
        seatOfIt(h,accent,detail);
        hood(h,accent,detail);
        if (detail<2) mirror(h,detail);
        stern(h,detail);
    });
    bolster(g,accent,detail);
    controls(g,accent,detail);
    if (detail<2) {
        const RGB ink=mixColor(accent.color,0x101214,(accent.color==0xf1f1ec || accent.color==0xc4ea2a) ? 0.f : .15f);
        for (bool port:{false,true}) {
            lettering(g,side,.475f,.60f,"SEA-DOO",.115f,Mat{ink,.4f},.84f,port,detail ? .012f : .010f);
            if (detail==0) {
                lettering(g,deckEdge,.075f,.52f,"RXP-X",.055f,Mat{0x101317,.4f},.72f,port);
            }
        }
        if (detail==0) {
            sideLight(g,{1.30f,.375f,.236f},.5f,0x18e06a,detail);
            sideLight(g,{1.30f,-.375f,.236f},-.5f,0xff2a22,detail);
            // Tow eye in the bow and grab handle at the stern.
            for (bool port:{false,true}) lettering(g,side,.735f,.70f,"PS 7312 K",.066f,Mat{ink,.4f},.66f,port);
            g.text({-1.519f,-.345f,.035f},{0,1,0},Up,"RXP-X",.075f,Mat{ink,.4f},.72f);
            g.text({-1.519f,.345f,.035f},{0,1,0},Up,"325",.075f,Mat{ink,.4f},.72f);
            g.torus({1.668f,0,.120f},{0,1,0},.017f,.005f,metal,12,6);
            pipe(g,{{-1.50f,-.15f,.262f},{-1.545f,-.13f,.272f},{-1.545f,.13f,.272f},{-1.50f,.15f,.262f}},.012f,trim,8,3);
        }
    }

    // Jet pump: ride plate and tunnel stay, the nozzle steers.
    g.box({-1.30f,0,-.225f},{.42f,.24f,.022f},black);
    if (detail<2) {
        g.tube({-1.44f,0,-.120f},{-1.53f,0,-.120f},.105f,trim,detail ? 10 : 20);
        g.tube({-1.53f,0,-.120f},{-1.532f,0,-.120f},.085f,pit,detail ? 10 : 20);
        for (float s:{-1.f,1.f}) g.beam({-1.46f,.115f*s,-.06f},{-1.60f,.110f*s,-.015f},.018f,.05f,black);
        // Reverse bucket folded up over the nozzle.
        patch(g,black,detail ? 4 : 10,detail ? 2 : 5,[](float u,float v) {
            const float a=lerp(-1.15f,1.15f,u),b=lerp(.25f,1.05f,v);
            return V3{-1.56f-.070f*std::sin(b),.125f*std::sin(a),-.085f+.115f*std::cos(b)*std::cos(.6f*a)};
        });
    }
    Watercraft::Part nozzle{Watercraft::Moves::Rudder,{-1.535f,0,-.120f},{}};
    Geo j{nozzle.mesh};
    const int sides=detail==0 ? 18 : detail==1 ? 9 : 5;
    j.cone({.01f,0,0},{-.115f,0,0},.082f,.058f,metal,sides,false);
    j.cone({-.115f,0,0},{-.02f,0,0},.050f,.060f,pit,sides,false); // Seen from behind one looks into it.
    j.cone({-.110f,0,0},{-.115f,0,0},.058f,.050f,metal,sides,false);
    if (detail==0) {
        for (float s:{-1.f,1.f}) j.box({-.045f,.078f*s,0},{.06f,.016f,.05f},trim);
        j.tube({-.03f,0,-.088f},{-.03f,0,.088f},.011f,trim,8);
    }
    out.parts.push_back(std::move(nozzle));

    // The rider sits low, knees in the pockets.
    Crew c;
    c.hip={-.215f,0,.565f};
    c.chest={-.020f,0,1.010f};
    c.hand={V3{.300f,-.345f,.788f},V3{.300f,.345f,.788f}};
    c.foot={V3{.060f,-.345f,.112f},V3{.060f,.345f,.112f}};
    c.knees=.45f;
    c.helmet=true;
    c.vest=accent.color==0xf1f1ec ? 0xb3261f : accent.color;
    helmsman(out,{},c,detail);
}

} // namespace night

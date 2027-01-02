#include "NSOutboard.h"

namespace night {
namespace {

constexpr Mat skinTone{0xc08a68,.62f,0,.05f}, glove{0x15181c,.74f}, sole=rubber(0x22262b), strap{0x14171b,.7f}, buckle{0x0b0d10,.35f};

// The joint between two bones of these lengths, on the side of POLE.
V3 bend(V3 a,V3 b,V3 pole,float upper,float lower) {
    const V3 way=b-a;
    const float d=std::min(len(way),.999f*(upper+lower));
    const V3 x=unit(way,Up);
    const float along=(d*d+upper*upper-lower*lower)/(2*d);
    return a+x*along+unit(pole-x*dot(pole,x),{0,1,0})*std::sqrt(std::max(0.f,upper*upper-along*along));
}

void limb(Geo g,V3 a,V3 joint,V3 b,std::array<float,5> r,Mat m,int sides,int steps) {
    const V3 up=unit(cross(joint-a,b-joint),{0,1,0});
    if (sides<5) return sweep(g,{{a,r[0],r[0]},{joint,r[2]*1.15f,r[2]*1.15f},{b,r[4],r[4]}},m,sides,1,0,up);
    sweep(g,{{a,r[0],r[0]},{lerp(a,joint,.5f),r[1],r[1]},{joint,r[2],r[2]},{lerp(joint,b,.45f),r[3],r[3]},{b,r[4],r[4]}},m,sides,steps,0,up);
}

// The glove's local Z follows the grip towards the thumb, Y points out of the palm.
// Bend the pattern along each rim before reflecting the left hand.
V3 helmGlove(Geo g,const Frame& grip,float radius,float side) {
    Mesh hand;
    steeringGlove({hand});
    if (radius>0) for (auto& v:hand.vertices) {
        const float y=std::sqrt(std::max(0.f,radius*radius-v.p.z*v.p.z));
        v.p.y+=y-radius;
        v.n=unit(v.n+Up*(v.n.y*v.p.z/std::max(y,.001f)));
    }
    if (side<0) for (std::size_t j=0;j<hand.indices.size();j+=3)
        std::swap(hand.indices[j],hand.indices[j+1]);
    g.mesh.append(hand,g.frame.compose(grip));
    return grip.point({-.078f,.030f,-.009f});
}

void crewFigure(Geo g,const Crew& c,int detail,const std::array<Frame,2>* grips,float radius) {
    const int sides=detail==0 ? 10 : detail==1 ? 7 : 3,steps=detail==0 ? 2 : 1;
    const Mat suit{c.suit,.55f,0,.04f},vest{c.vest,.66f,0,.07f},accent{c.vest,.6f,0,.05f};
    // The trunk stands between hip and neck and looks ahead.
    const V3 spine=unit(c.chest-c.hip,Up);
    const float h=len(c.chest-c.hip);
    const Frame trunk{c.hip,unit(cross(V3{0,1,0},spine)),{0,1,0},spine};
    Geo t=g.local(trunk);
    const V3 ahead{1,0,0};
    if (detail==2) sweep(t,{{{-.01f,0,-.10f},.130f,.090f},{{0,0,h-.09f},.190f,.130f},{{-.002f,0,h+.070f},.090f,.070f}},vest,6,1,0,ahead);
    else sweep(t,{{{-.01f,0,-.10f},.110f,.070f},{{-.012f,0,-.05f},.158f,.108f},{{-.004f,0,.06f},.160f,.108f},{{0,0,.20f},.142f,.096f},{{0,0,.34f},.160f,.106f},{{-.008f,0,h-.06f},.176f,.098f},
             {{-.012f,0,h},.104f,.070f},{{-.002f,0,h+(grips ? .006f : .055f)},.064f,.066f}},suit,sides+2,steps,.08f,ahead);
    // Life jacket: a thick shell from the waist to the shoulders, open at the neck.
    if (detail<2) {
        sweep(t,{{{.002f,0,.115f},.165f,.112f},{{.003f,0,.13f},.184f,.134f},{{.004f,0,.27f},.186f,.142f},{{.002f,0,.40f},.192f,.142f},{{-.006f,0,h-.055f},.180f,.122f},{{-.010f,0,h-.012f},.118f,.088f}},vest,sides+4,steps,.18f,ahead);
        if (detail==0) {
            for (float z:{.20f,.31f}) {
                sweep(t,{{{.004f,0,z-.018f},.190f,.144f},{{.004f,0,z+.018f},.192f,.147f}},strap,sides+4,1,.18f,ahead);
                cushion(t,{.152f,0,z},{.018f,.058f,.040f},.006f,buckle,1);
            }
            pipe(t,{{-.112f,-.050f,h-.070f},{-.146f,-.040f,h-.064f},{-.146f,.040f,h-.064f},{-.112f,.050f,h-.070f}},.0075f,strap,6,3); // To haul him out by.
            for (float s:{-1.f,1.f}) {
                cushion(t,{.128f,.088f*s,.255f},{.040f,.105f,.080f},.012f,Mat{tint(vest.color,.86f),.7f},1);
                cushion(t,{.112f,.100f*s,h-.115f},{.030f,.052f,.016f},.005f,tape,1);
            }
            cushion(t,{-.142f,0,h-.150f},{.020f,.190f,.030f},.008f,tape,1);
        }
    }

    for (int i=0;i<2;++i) {
        const float s=i ? 1.f : -1.f;
        // Arm from the shoulder to a fist around the grip.
        const V3 top=trunk.point({-.008f,.176f*s,h-.062f});
        const V3 wrist=grips ? helmGlove(g,(*grips)[i],radius,s) : c.hand[i]+unit(top-c.hand[i])*.075f;
        const V3 elbow=bend(top,wrist,{-.25f,.65f*s,-1},.295f,.265f);
        limb(g,top,elbow,wrist,{.064f,.055f,.044f,.042f,.029f},suit,sides,detail<2 ? steps+1 : 1);
        if (detail<2) g.ellipsoid(top-V3{0,.012f*s,.004f},{.074f,.074f,.074f},suit,sides,detail ? 4 : 6);
        if (grips) {
            const auto at=[&](float d) {return wrist+unit(elbow-wrist)*d;};
            sweep(g,{{at(-.014f),.031f,.033f},{at(.006f),.039f,.038f},{at(.048f),.044f,.043f},
                     {at(.062f),.042f,.041f}},glove,14,2);
            sweep(g,{{at(.008f),.040f,.040f},{at(.032f),.044f,.044f}},strap,14,1);
            sweep(g,{{at(.046f),.045f,.044f},{at(.049f),.045f,.044f}},accent,14,1);
        } else if (detail<2) {
            sweep(g,{{lerp(elbow,wrist,.80f),.041f,.041f},{wrist,.036f,.036f},{lerp(wrist,c.hand[i],.7f),.047f,.034f},{c.hand[i]+V3{.022f,0,.008f},.046f,.030f},{c.hand[i]+V3{.034f,0,-.008f},.036f,.018f}},glove,sides-2,steps);
            if (detail==0) for (int k=0;k<4;++k) { // Fingers fold over the grip.
                const float y=(float(k)-1.5f)*.021f;
                pipe(g,{c.hand[i]+V3{.012f,y,.030f},c.hand[i]+V3{.036f,y,.016f},c.hand[i]+V3{.034f,y,-.014f},c.hand[i]+V3{.010f,y,-.026f}},.0115f,glove,6,2);
            }
        } else g.ellipsoid(c.hand[i],{.05f,.045f,.04f},glove,4,3);
        // Leg down to a flat shoe.
        const V3 hip=trunk.point({0,.088f*s,-.045f}),ankle=c.foot[i]+Up*.085f;
        const V3 knee=bend(hip,ankle,{1,s*std::tan(c.knees),.15f},.435f,.425f);
        limb(g,hip,knee,ankle,{.088f,.080f,.060f,.058f,.041f},suit,sides,detail<2 ? steps+1 : 1);
        if (detail<2) g.ellipsoid(hip-V3{.030f,.004f*s,-.030f},{.100f,.086f,.108f},suit,sides,detail ? 4 : 6);
        const V3 toe=unit(V3{(knee-hip).xy(),0},{1,0,0});
        const V3 run=unit(lerp(toe,V3{1,0,0},.45f));
        if (detail<2) {
            sweep(g,{{c.foot[i]-run*.078f+Up*.042f,.030f,.036f},{c.foot[i]-run*.03f+Up*.052f,.040f,.050f},{c.foot[i]+run*.07f+Up*.040f,.046f,.036f},{c.foot[i]+run*.155f+Up*.027f,.042f,.023f},{c.foot[i]+run*.185f+Up*.022f,.022f,.014f}},glove,sides-2,steps,.25f);
            sweep(g,{{c.foot[i]-run*.088f+Up*.009f,.030f,.009f},{c.foot[i]+run*.07f+Up*.009f,.050f,.009f},{c.foot[i]+run*.194f+Up*.011f,.030f,.009f}},sole,8,steps,.6f);
        } else g.beam(c.foot[i]-run*.08f+Up*.035f,c.foot[i]+run*.18f+Up*.035f,.085f,.07f,glove);
    }

    if (grips) return;

    // Head.
    Geo head=g.local(c.chest+V3{.020f,0,.165f},c.glance);
    if (detail==2) {
        head.ellipsoid({0,0,0},{.108f,.088f,.128f},c.helmet ? vest : skinTone,6,4);
        if (!c.helmet) head.ellipsoid({-.01f,0,.065f},{.110f,.092f,.080f},Mat{mixColor(c.suit,0xffffff,.82f),.8f},6,3);
        return;
    }
    sweep(g,{{c.chest-V3{.012f,0,.03f},.050f,.050f},{c.chest+V3{.012f,0,.10f},.050f,.052f}},c.helmet ? suit : skinTone,sides,1,0,ahead);
    if (c.helmet) {
        // Open face helmet with a peak, goggles below it.
        head.ellipsoid({-.006f,0,.018f},{.132f,.108f,.128f},lacquer(c.vest),sides+6,detail ? 6 : 10);
        head.ellipsoid({.030f,0,-.036f},{.090f,.074f,.092f},skinTone,sides+2,detail ? 5 : 8);
        cushion(head,{.098f,0,.014f},{.050f,.156f,.060f},.022f,strap,detail ? 1 : 2);
        cushion(head,{.112f,0,.014f},{.040f,.138f,.044f},.018f,glass(0x3a6a86,.6f),detail ? 1 : 2);
        sweep(head,{{{.070f,0,.078f},.098f,.012f},{{.130f,0,.082f},.088f,.008f},{{.176f,0,.070f},.060f,.004f}},strap,10,steps,.3f);
        if (detail==0) {
            const auto shell=[](float a,float b,float lift) { // Round from ahead, up from the rim.
                return V3{-.006f+(.132f+lift)*std::cos(a)*std::cos(b),(.108f+lift)*std::sin(a)*std::cos(b),.018f+(.128f+lift)*std::sin(b)};
            };
            patch(head,strap,22,1,[&](float u,float v) {return shell(lerp(.62f,Tau-.62f,u),lerp(-.16f,.12f,v),.008f);}); // Goggles.
            const Mat stripe{c.suit,.3f};
            for (float s:{-1.f,1.f}) {
                patch(head,stripe,14,1,[&](float u,float v) {const float b=lerp(.62f,Pi-.20f,u),y=s*.036f+lerp(-.011f,.011f,v); return V3{-.006f+.140f*std::cos(b),y,.018f+.136f*std::sin(b)*std::sqrt(1-y*y/.0135f)};});
                for (int i=0;i<2;++i) head.ellipsoid(shell(s*(.95f+.75f*float(i)),.72f,-.002f),{.026f,.011f,.010f},strap,8,4); // Vents.
            }
        }
        for (float s:{-1.f,1.f}) cushion(head,{-.004f,.100f*s,-.040f},{.080f,.026f,.090f},.012f,lacquer(c.vest),1);
        return;
    }
    // Face, hair under a cap, sunglasses.
    sweep(head,{{{.008f,0,-.118f},.022f,.026f},{{.012f,0,-.100f},.044f,.056f},{{.006f,0,-.055f},.064f,.078f},{{.002f,0,.01f},.074f,.092f},{{-.004f,0,.06f},.072f,.090f},{{-.008f,0,.108f},.040f,.050f},{{-.008f,0,.118f},.010f,.012f}},
          skinTone,sides+2,steps,.05f,ahead);
    const Mat cap{mixColor(c.suit,0xffffff,.82f),.8f};
    sweep(head,{{{-.006f,0,.030f},.080f,.100f},{{-.008f,0,.070f},.079f,.098f},{{-.010f,0,.108f},.054f,.068f},{{-.010f,0,.124f},.014f,.018f}},cap,sides+2,steps,.05f,ahead);
    sweep(head,{{{.066f,0,.040f},.070f,.010f},{{.130f,0,.034f},.062f,.006f},{{.168f,0,.022f},.036f,.004f}},accent,8,steps,.3f);
    sweep(head,{{{-.050f,0,-.052f},.050f,.030f},{{-.042f,0,-.01f},.076f,.052f},{{-.030f,0,.034f},.078f,.070f}},Mat{0x2a1d15,.8f},sides,1,0,ahead);
    if (detail==0) {
        cushion(head,{.084f,0,.006f},{.022f,.128f,.034f},.009f,glass(0x10161c,.6f),1);
        head.cone({.086f,0,.0f},{.112f,0,-.026f},.007f,.013f,skinTone,6);
        for (float s:{-1.f,1.f}) {
            head.ellipsoid({-.004f,.075f*s,-.012f},{.020f,.010f,.030f},skinTone,8,4);
            head.beam({.080f,.066f*s,.010f},{-.004f,.078f*s,.010f},.004f,.007f,buckle);
        }
        cushion(head,{.075f,0,-.066f},{.014f,.040f,.007f},.003f,Mat{0x8d5344,.6f},1);
    }
}

} // namespace

// Grips of a wheel: standing .52 m ahead and 1.10 m up, seated .52 m ahead and .34 m above the seat, 19 cm to either side.
Crew skipperPose(bool seated) {
    Crew c;
    if (seated) {
        c.hip={-.02f,0,.10f};
        c.chest={-.10f,0,.58f};
        c.hand={V3{.52f,-.19f,.34f},V3{.52f,.19f,.34f}};
        c.foot={V3{.56f,-.15f,-.42f},V3{.56f,.15f,-.42f}};
    } else {
        c.hip={-.06f,0,.955f};
        c.chest={.0f,0,1.445f};
        c.hand={V3{.52f,-.19f,1.10f},V3{.52f,.19f,1.10f}};
        c.foot={V3{-.16f,-.17f,0},V3{.05f,.16f,0}};
    }
    return c;
}

void crew(Geo g,const Crew& c,int detail) {
    crewFigure(g,c,detail,nullptr,0);
}

void helmsman(Watercraft& out,V3 seat,const Crew& c,int detail) {
    out.helmsman=c;
    Watercraft::Part part{Watercraft::Moves::Crew,seat,{}};
    crew({part.mesh},c,detail);
    out.parts.push_back(std::move(part));
}

void skipper(Geo g,bool seated,int detail) {
    crew(g,skipperPose(seated),detail);
}

void addHelmBody(Watercraft& out,Vessel vessel) {
    using Moves=Watercraft::Moves;
    const auto driver=std::find_if(out.parts.begin(),out.parts.end(),[](const auto& p) {return p.how==Moves::Crew;});
    if (driver==out.parts.end()) return;
    const V3 seat=driver->pivot,eye=hullOf(vessel).eye-seat;
    const bool seated=eye.z<1.f;
    Crew c=out.helmsman.value_or(skipperPose(seated));
    // Stock seats and racing buckets. Jockey seats and saddles have their own poses.
    if (seated && (!out.helmsman || c.helmet)) {
        c.chest.x=clamp(eye.x-.10f,-.10f,.015f);
        c.hip.z=.12f;
        for (V3& foot:c.foot) {
            switch (vessel) {
                case Vessel::Mystic: case Vessel::Hydroplane: foot.x=.67f;foot.z=-.175f;break;
                case Vessel::Selkie: foot.z=-.26f;break;
                case Vessel::Ion: foot.z=-.22f;break;
                case Vessel::Griffon: foot={.235f,foot.y,-.43f};break;
                case Vessel::Airboat: foot={.54f,foot.y,-.437f};break;
                case Vessel::Cigarette: foot.z=-.445f;break;
                case Vessel::Ember: foot={.56f,foot.y,-.37f};break;
                default: break;
            }
        }
    }

    // Sailing boats have a wheel at each rail. Find the one in front of the active crew member.
    const Watercraft::Part* wheel=nullptr;
    for (const auto& part:out.parts) if (part.how==Moves::Wheel &&
        (!wheel || len2(part.pivot-seat)<len2(wheel->pivot-seat))) wheel=&part;
    std::array<Frame,2> grips;
    float radius=0;
    V3 center{};
    float rake=0;
    if (wheel) {
        center=wheel->pivot-seat;
        if (vessel!=Vessel::Gondola && vessel!=Vessel::Selkie && vessel!=Vessel::Ion) {
            // The outside of the rim gives both its radius and its setback from the hub.
            float outer=0;
            for (const auto& v:wheel->mesh.vertices) {
                const float r=v.p.y*v.p.y+v.p.z*v.p.z;
                if (r>outer) {outer=r;center.x=wheel->pivot.x-seat.x+v.p.x;}
            }
            radius=std::sqrt(outer)-.016f;
        }
    } else {
        // These four raked wheels are integral to the console. Offsets are relative to the seat.
        switch (vessel) {
            case Vessel::MasterCraft: center={.515f,0,.305f};radius=.175f;rake=.62f;break;
            case Vessel::Constable: center={.505f,0,.315f};radius=.175f;rake=.42f;break;
            case Vessel::Whaler: center={.515f,0,.880f};radius=.200f;rake=.38f;break;
            case Vessel::Zodiac: center={.495f,0,.080f};radius=.155f;rake=.42f;break;
            default: break;
        }
        center+=V3{-std::cos(rake),0,std::sin(rake)}*.030f;
    }
    for (int i=0;i<2;++i) {
        const float side=i ? 1.f : -1.f;
        const V3 outboard{0,side,0};
        if (radius>0) {
            // Reach higher on the big yacht wheel and low-mounted consoles.
            const float angle=radius>.30f ? .70f : rake>0 ? .37f : .15f;
            const V3 axis{std::cos(rake),0,-std::sin(rake)},up{std::sin(rake),0,std::cos(rake)};
            const V3 radial=outboard*std::cos(angle)+up*std::sin(angle);
            grips[i]={center+radial*radius,axis,radial,up*std::cos(angle)-outboard*std::sin(angle)};
        } else if (vessel==Vessel::Selkie || vessel==Vessel::Ion) {
            grips[i]={center+outboard*.194f+Up*.006f,{1,0,0},outboard,Up};
        } else if (vessel==Vessel::Airboat && !i) {
            grips[i]={c.hand[i],{1,0,0},outboard,Up};
        } else {
            // Bars run across the palm with each thumb pointing inboard.
            V3 p=c.hand[i],along=outboard;
            if (vessel==Vessel::Airboat) p+=V3{.02f,-.045f,0};
            else if (vessel==Vessel::Gondola) {p=center+outboard*.19f;along+=V3{-.16f,0,-.18f};}
            else if (vessel==Vessel::RXPX || vessel==Vessel::Midge) {
                p.z-=.004f;
                along+=V3{-.30f,0,-.12f};
            }
            const V3 forward=unit(cross(along,Up))*side;
            grips[i]={p,forward,unit(cross(forward,along))*side,-unit(along)};
        }
    }
    Watercraft::Part body{Moves::CrewBody,seat,{}};
    crewFigure({body.mesh},c,0,&grips,radius);
    out.parts.push_back(std::move(body));
}

} // namespace night

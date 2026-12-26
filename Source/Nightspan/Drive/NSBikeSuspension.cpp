#include "NSCoachwork.h"

namespace night {
namespace {

constexpr V3 along{1,0,0}, across{0,1,0}, pivot{-.10f,0,.41f};
constexpr Mat graphite=steel(0x333940,.44f), alloy=steel(0x83898c,.35f);
constexpr Mat polished=steel(0xd6d6cc,.20f), bronze=steel(0xb78a4c,.31f);
constexpr Mat carbon{0x1d2128,.36f,.28f}, seal=rubber(0x111418);

bool singleArm(Model model) {
    switch (model) {
    case Model::H2R: case Model::H2SX: case Model::Panigale: case Model::Streetfighter:
    case Model::SuperDuke: case Model::SpeedTriple: case Model::Brutale:
    case Model::Diavel: case Model::Rocket: return true;
    default: return false;
    }
}

void fastener(Geo g,V3 p,V3 out,float radius) {
    g.tube(p-.002f*out,p+.003f*out,radius,polished,8);
    g.tube(p+.003f*out,p+.005f*out,radius*.55f,graphite,6);
}

// NSWheels spins the rotors and NSMoving carries the jaws. Pick up the
// outboard faces of those jaws without bridging the disc slots.
V3 brakeLug(bool front,float side,float end) {
    const V2 d=dir(radians(front?160.f:21.f)+end*(front?.29f:.23f));
    return (front?.133f:.093f)*V3{d.x,0,d.y}+(front?.073f:.087f)*side*across;
}

void mudguard(Geo g,const Spec& s) {
    const float width=s.bikeSection(true);
    const bool longTail=s.category=="Sport touring" || s.category=="Adventure" || s.category=="Cruiser";
    const bool composite=s.model==Model::R1M || s.model==Model::M1000RR || s.model==Model::H2R ||
                         s.model==Model::Panigale;
    const auto shell=[&](float u,float v,float depth) {
        const float angle=lerp((longTail?-1.24f:-.99f)+.24f*v*v,.78f-.27f*v*v,u);
        const float wrap=v*(1.28f-.32f*u+.13f*std::sin(Pi*u));
        const float shoulder=width+.011f+depth;
        const float r=s.frontRadius-width+shoulder*std::cos(wrap);
        return V3{r*std::sin(angle),shoulder*std::sin(wrap),r*std::cos(angle)};
    };
    Mesh half;
    const Mat paint=lacquer(s.model==Model::Lightning?0x17191b:s.color);
    skin({half},composite?carbon:paint,16,3,[&](float u,float t){return shell(u,.68f*t,.004f);});
    skin({half},composite?paint:carbon,16,2,[&](float u,float t){return shell(u,.68f+.32f*t,.004f);});
    skin({half},seal,16,5,[&](float u,float t){return shell(u,t,0);},true);
    skin({half},graphite,16,1,[&](float u,float t){return shell(u,1,.004f*(1-t));});
    for (float end:{0.f,1.f})
        skin({half},carbon,5,1,[&](float t,float v){return shell(end,t,.004f*v);},end==0);

    // A pair of triangular stays connects the rolled edge to the axle casting.
    const V3 toe{-.032f,width+.047f,.090f};
    for (float u:{.20f,.47f})
        Geo{half}.beam(shell(u,1,.002f),toe,.012f,.022f,carbon);
    mirrorBody(g,half);
}

void lowerFork(Geo g,const Spec& s,float spacing,V3 axis) {
    mudguard(g,s);
    g.tube(-spacing*across,spacing*across,.018f,alloy,12,false);
    for (float side:{-1.f,1.f}) {
        const V3 out=side*across,axle=spacing*out;
        g.tube(axle-.028f*out,axle+.027f*out,.031f,graphite,12);
        fastener(g,axle+.027f*out,out,.019f);
        g.cone(axle,axle+.115f*axis,.030f,.024f,graphite,12,false);
        g.tube(axle+.105f*axis,axle+.119f*axis,.027f,alloy,12);
        fastener(g,axle+.091f*axis+.024f*out,out,.007f);
        for (float end:{-1.f,1.f}) {
            const V3 lug=brakeLug(true,side,end);
            g.beam(axle+(.046f-.039f*end)*axis,lug,.019f,.023f,graphite);
            g.tube(lug-.008f*out,lug+.009f*out,.012f,alloy,9);
            fastener(g,lug+.009f*out,out,.006f);
        }
    }
}

void forks(Geo g,const Spec& s,const Frame& hub,float steer,Mesh& lower) {
    const Frame stem=bikeHeadstock(s).compose(pose({},steer));
    const V3 head=stem.origin;
    const float spacing=s.bikeSection(true)+.047f;
    if (lower.empty()) lowerFork({lower},s,spacing,stem.z);
    g.mesh.append(lower,g.frame.compose(hub));

    // Hub yaw is about the axle center. Keep both sliders parallel to the
    // wheel plane through the fender, then meet the raked bar sockets above it.
    const V3 axis=hub.vector(stem.z);
    const float rise=std::max(s.frontRadius+.050f,(head.z-hub.origin.z-.190f)/axis.z);
    const V3 bridge=hub.origin+rise*axis;
    const Mat outer=s.model==Model::Rocket || s.model==Model::ZX14 || s.model==Model::SuperAdventure
                    ?graphite:steel(0xd4a144,.26f);
    g.tube(bridge-spacing*hub.y,bridge+spacing*hub.y,.021f,graphite,10);
    g.tube(bridge,stem.point({0,0,-.107f}),.031f,graphite,10);
    for (float side:{-1.f,1.f}) {
        const V3 out=side*hub.y,axle=hub.origin+spacing*out,seat=bridge+spacing*out;
        const V3 top=stem.point({s.electric?0.f:.006f,.096f*side,-.087f});
        const V3 lip=seat-.201f*axis;
        g.tube(axle+.116f*axis,lip+.010f*axis,.0215f,polished,12,false);
        g.tube(lip,seat,.027f,outer,12,false);
        g.tube(lip-.009f*axis,lip+.009f*axis,.029f,seal,12);
        g.tube(lip+.009f*axis,lip+.027f*axis,.030f,outer,12,false);
        g.tube(seat-.023f*axis,seat+.019f*axis,.034f,graphite,12);
        g.tube(seat,top,.027f,outer,12,false);
        const V3 start=hub.point(brakeLug(true,side,-1));
        const V3 eye=lip+.031f*out-.026f*hub.x;
        g.tube(start,eye,.004f,seal,6,false);
        g.tube(eye,seat+.028f*out,.004f,seal,6,false);
        g.tube(lip+.021f*out,eye,.006f,graphite,7);
    }
}

constexpr float pinionRadius=.044f;

void sprocket(Geo g,float line,float radius,Mat finish) {
    const V3 center=-line*across;
    const float inner=radius-.022f;
    g.tube(center+.014f*across,center-.011f*across,.042f,graphite,16);
    const auto rim=[&](float u,float r,float y) {
        const V2 d=dir(Tau*u);
        return center+V3{r*d.x,y,r*d.y};
    };
    for (float side:{-1.f,1.f})
        skin(g,finish,32,1,[&](float u,float t){return rim(u,lerp(inner,radius,t),side*.004f);},side<0);
    skin(g,graphite,32,1,[&](float u,float t){return rim(u,inner,.008f*t-.004f);});
    skin(g,bronze,32,1,[&](float u,float t){return rim(u,radius,.008f*t-.004f);},true);
    for (int i=0;i<6;++i) {
        const float u=float(i)/6;
        g.beam(rim(u,.032f,0),rim(u+.038f,inner+.004f,0),.008f,.018f,finish);
        fastener(g,rim(u,.034f,-.011f),-across,.006f);
    }
}

// In the swingarm frame the axle is the origin and the drive pinion is on
// the pivot axis. Both straight runs meet both pitch circles tangentially.
void chain(Geo g,float length,float line,float rear) {
    constexpr float front=pinionRadius, pitch=.015875f;
    const V3 hub=-line*across,drive=hub+length*along;
    g.tube(drive+.040f*across,drive,.026f,alloy,12,false);
    g.tube(drive+.005f*across,drive-.005f*across,front,graphite,16);
    fastener(g,drive-.005f*across,-across,.018f);
    const float angle=std::acos((rear-front)/length);
    const auto normal=[](float a){return V3{std::cos(a),0,std::sin(a)};};
    const auto link=[&](V3 a,V3 b,V3 n,V3 m) {
        const V3 edge=.007f*across;
        const V3 p=a+.005f*n,q=b+.005f*m,r=b-.005f*m,t=a-.005f*n;
        g.quad(p-edge,q-edge,q+edge,p+edge,graphite);
        g.quad(t+edge,r+edge,r-edge,t-edge,graphite);
        g.quad(t+edge,p+edge,q+edge,r+edge,alloy);
        g.quad(t-edge,r-edge,q-edge,p-edge,graphite);
        const V3 plate=.0075f*across;
        g.quad(lerp(t,r,.07f)-plate,lerp(t,r,.93f)-plate,
               lerp(p,q,.93f)-plate,lerp(p,q,.07f)-plate,bronze);
    };
    for (float side:{-1.f,1.f}) {
        const V3 n=normal(side*angle);
        const V3 a=hub+rear*n,b=drive+front*n;
        const int count=int(len(b-a)/pitch+.5f);
        for (int i=0;i<count;++i) {
            const V3 p=lerp(a,b,float(i)/count),q=lerp(a,b,float(i+1)/count);
            if (side>0) link(p,q,n,n);
            else link(q,p,n,n);
        }
    }
    const auto wrap=[&](V3 center,float radius,float start,float end,int count) {
        V3 n=normal(start);
        for (int i=1;i<=count;++i) {
            const V3 m=normal(lerp(start,end,float(i)/count));
            link(center+radius*n,center+radius*m,n,m);
            n=m;
        }
    };
    wrap(drive,front,angle,-angle,8);
    wrap(hub,rear,-angle,angle-Tau,int((Tau-2*angle)*rear/pitch+.5f));
}

// A closed, bevelled casting sweeps from the axle block to the pivot.
// The single-sided beam has a deeper web and the sprocket runs outside it.
void armBeam(Geo g,float length,float width,float side,Model model) {
    const bool single=singleArm(model);
    const bool braced=model==Model::Lightning;
    const Mat finish=braced?steel(0xc1c2c5,.31f):
                     model==Model::R1M || model==Model::RSV4 || model==Model::Fireblade
                     ?steel(0x959b9f,.39f):graphite;
    const V3 out=side*across;
    const float thickness=single?.023f:.016f;
    const auto station=[&](float x,float y,float z,float h,float recess=0.f) {
        const V3 c=x*along+y*out+z*Up;
        const float w=thickness-recess;
        return std::array{
            c+V3{0,w,h-.009f},c+V3{0,w-.006f,h},c+V3{0,.006f-w,h},c+V3{0,-w,h-.009f},
            c+V3{0,-w,.009f-h},c+V3{0,.006f-w,-h},c+V3{0,w-.006f,-h},c+V3{0,w,.009f-h}
        };
    };
    const auto cap=[&](const auto& ring,bool reverse) {
        for (int i=1;i<=3;++i) {
            if (reverse) g.quad(ring[i-1],ring[8-i],ring[7-i],ring[i],finish);
            else g.quad(ring[i-1],ring[i],ring[7-i],ring[8-i],finish);
        }
    };
    const auto sweep=[&](const auto& sections) {
        for (std::size_t i=1;i<sections.size();++i) {
            const auto& a=sections[i-1];
            const auto& b=sections[i];
            for (std::size_t j=0;j<a.size();++j) {
                const auto k=(j+1)%a.size();
                g.quad(a[j],a[k],b[k],b[j],j==1?alloy:finish);
            }
        }
        cap(sections.front(),true);
        cap(sections.back(),false);
    };
    // On a twin arm the left beam stays outboard of the drive pinion.
    const float inset=side<0 && !single?0.f:.022f;
    if (braced) {
        // The LS-218 carries the shock on an arch over the chain run.
        sweep(std::array{
            station(-.030f,width,0,.032f),station(.077f,width,.004f,.036f),
            station(.19f,width,.002f,.026f),station(.36f,width,.005f,.027f),
            station(length-.111f,width,.006f,.038f),station(length,width-inset,0,.038f)
        });
        sweep(std::array{
            station(.021f,width,.006f,.020f,.002f),station(.125f,width,.056f,.033f,.002f),
            station(.243f,width,.111f,.026f,.002f),station(.315f,width,.138f,.026f,.002f),
            station(.371f,width,.145f,.026f,.002f),station(.435f,width,.132f,.029f,.002f),
            station(.505f,width,.091f,.032f,.002f),station(length-.034f,width-.7f*inset,.017f,.027f,.002f)
        });
    } else {
        const float deep=single?.073f:.058f;
        sweep(std::array{
            station(-.008f,width,0,.026f),station(.106f,width,.006f,.032f),
            station(.42f*length,width,.026f,deep*.79f),station(length-.162f,width,.035f,deep),
            station(length-.071f,width-.7f*inset,.018f,.054f),station(length,width-inset,0,.026f)
        });
        const V3 rib=(width+thickness)*out;
        g.beam(rib+.047f*along,rib+.42f*length*along+.042f*Up,.005f,.010f,alloy);
        g.beam(rib+.42f*length*along+.042f*Up,rib+(length-.162f)*along+.068f*Up,.005f,.010f,alloy);
    }
    g.tube((width-.023f)*out,(width+thickness+.004f)*out,single?.055f:.035f,graphite,16);
    fastener(g,(width+thickness+.004f)*out,out,single?.032f:.021f);
}

void shaft(Geo g,float length,float width) {
    const V3 hub=-width*across,drive=hub+length*along;
    g.cone(hub,drive,.044f,.056f,graphite,14);
    g.tube(drive-.082f*along,drive-.063f*along,.058f,alloy,12);
    g.beam(hub+.049f*Up,drive+.020f*Up,.050f,.043f,graphite);
    g.cone(hub+.048f*across,hub,.077f,.108f,graphite,22);
    g.cone(hub,hub-.032f*across,.108f,.074f,alloy,22);
    g.tube(hub-.032f*across,hub-.043f*across,.065f,graphite,20);
    fastener(g,hub-.043f*across,-across,.030f);
    for (int i=0;i<8;++i) {
        const V2 d=.083f*dir(Tau*i/8);
        fastener(g,hub+V3{d.x,-.023f,d.y},-across,.006f);
    }
}

void rearCarrier(Geo g,bool single) {
    // The reaction plate is concentric with the spindle, even on the open
    // side of a cantilever wheel. Keep it in the same unspun frame as the jaw.
    const V3 axle=.094f*across;
    g.tube(.074f*across,axle+.010f*across,.028f,graphite,12);
    if (single) fastener(g,axle+.010f*across,across,.020f);
    for (float end:{-1.f,1.f}) {
        const V3 lug=brakeLug(false,1,end);
        g.beam(axle,lug,.014f,.020f,alloy);
        g.tube(lug-.007f*across,lug+.007f*across,.011f,graphite,8);
        fastener(g,lug+.007f*across,across,.006f);
    }
    if (single) g.tube(brakeLug(false,1,1),axle,.004f,seal,6,false);
}

void rearArm(Geo g,Geo driven,const Spec& s,float length,float width,float line,V3 foot) {
    const bool single=singleArm(s.model);
    const V3 drive=length*along;
    const float right=single?.098f:width;
    const float left=width+.004f;
    g.tube(drive-left*across,drive+right*across,.038f,graphite,14);
    if (!single) fastener(g,drive-left*across,-across,.022f);
    fastener(g,drive+right*across,across,.022f);
    g.tube(-(single?line:left)*across,right*across,.022f,alloy,12,false);
    if (s.model==Model::Rocket) {
        shaft(g,length,width);
    } else {
        armBeam(g,length,width,-1,s.model);
        if (!single) armBeam(g,length,width,1,s.model);
        // On the LS-218 the motor pinion drives the rear wheel directly.
        const bool direct=s.model==Model::Lightning;
        const float radius=direct?pinionRadius*s.finalDrive:.106f;
        chain(g,length,line,radius);
        sprocket(driven,line,radius,direct?graphite:alloy);
    }

    // The yoke crosses in front of the tire, tying the shock eye into both
    // pivot bearings while leaving the right side of a single arm open.
    const V3 brace=foot-.013f*Up;
    g.beam(brace-width*across,brace+right*across,.065f,.045f,graphite);
    if (s.model==Model::Lightning) {
        // Short carbon guard fixed to the arch, concentric with the moving wheel.
        const auto guard=[&](float u,float v) {
            const float side=2*v-1;
            const float a=lerp(.30f,1.10f-.13f*side*side,u);
            const float radius=s.rearRadius+.022f+.024f*u*u-.028f*side*side;
            return V3{radius*std::cos(a),.089f*side,radius*std::sin(a)};
        };
        skin(g,carbon,10,8,guard,true);
        for (float side:{0.f,1.f})
            g.beam(guard(.19f,side),brace+(2*side-1)*width*across,.016f,.018f,graphite);
    }
    if (single) g.beam(brace+right*across,drive+(right-.018f)*across,.042f,.066f,graphite);
    for (float side:{-1.f,1.f})
        g.beam(foot+.025f*side*across,foot+.025f*side*across+.036f*Up,.012f,.034f,alloy);
    if (!single) {
        const V3 clip=.072f*along+width*across+.022f*Up;
        const V3 guide=foot+width*across+.060f*Up;
        g.tube(clip,guide,.004f,seal,6,false);
        g.tube(guide,drive+right*across,.004f,seal,6,false);
    }
}

constexpr float shockLength=.29f;

void damper(Geo g,Mat spring) {
    const V3 top=shockLength*Up;
    for (V3 eye:{V3{},top}) {
        g.tube(eye-.032f*across,eye+.032f*across,.020f,graphite,10);
        fastener(g,eye+.032f*across,across,.010f);
    }
    g.tube({},top,.012f,polished,10,false);
    g.tube(.123f*Up,top,.024f,graphite,12);
    for (float z:{.037f,shockLength-.037f})
        g.tube((z-.008f)*Up,(z+.008f)*Up,.044f,bronze,14);
    skin(g,spring,60,6,[](float u,float t) {
        const V2 d=dir(6*Tau*u),section=.006f*dir(Tau*t);
        return V3{(.035f+section.x)*d,lerp(.046f,shockLength-.046f,u)+section.y};
    });
}

} // namespace

void bikeSuspension(Geo g,const Vehicle& v) {
    switch (v.model) {
    case Model::Kite: return kiteSuspension(g,v);
    case Model::Wraith: return wraithSuspension(g,v);
    case Model::Marlin: return marlinSuspension(g,v);
    case Model::Aster: return asterSuspension(g,v);
    case Model::Brontide: return brontideSuspension(g,v);
    case Model::GoldWing: return goldWingSuspension(g,v);
    default: break;
    }
    const Spec& s=spec(v.model);
    if (!s.bike) return;
    static thread_local std::array<std::array<Mesh,5>,ModelCount> parts;
    auto& [lower,arm,carrier,driven,spring]=parts[static_cast<std::size_t>(s.model)];
    const Vehicle local{.model=v.model,.wheels=v.wheels};
    forks(g,s,wheelCarrier(local,0),v.wheels[0].steer,lower);

    const Frame rear=wheelCarrier(local,2);
    const bool single=singleArm(s.model);
    const float width=s.bikeSection(false)+(single?.033f:.046f);
    const float line=s.model==Model::Rocket?width:width+(single?.039f:-.030f);
    const float length=len(pivot-V3{-.5f*s.wheelbase,0,s.rearRadius});
    const V3 foot=s.model==Model::Lightning?V3{.344f,0,.155f}:V3{length-.163f,0,.035f};
    if (arm.empty()) {
        rearArm({arm},{driven},s,length,width,line,foot);
        rearCarrier({carrier},single);
        damper({spring},s.model==Model::Lightning?Mat{0x184fac,.31f,.44f}:
                       s.model==Model::SuperDuke || s.model==Model::SuperAdventure
                       ?Mat{0xf06c20,.34f,.4f}:Mat{0xf6bb36,.31f,.46f});
    }
    // The solver moves the axle vertically. Fit the cached span exactly to
    // both live endpoints, leaving the sprocket and brake plate circular.
    const V3 span=pivot-rear.origin;
    const Frame swing{rear.origin,span/length,across,unit(cross(span,across))};
    g.mesh.append(arm,g.frame.compose(swing));
    g.mesh.append(carrier,g.frame.compose(rear));
    if (!single) g.tube(rear.point(brakeLug(false,1,1)),swing.point({.072f,width,.022f}),.004f,seal,6,false);
    if (!driven.empty()) g.mesh.append(driven,g.frame.compose(wheelFrame(local,2)));

    const V3 eye=swing.point(foot+.032f*Up);
    const V3 anchor{-.135f,0,s.seatHeight-.115f};
    for (float side:{-1.f,1.f}) {
        const V3 rail{-.19f*s.wheelbase,.083f*side,s.seatHeight-.052f};
        g.beam(anchor+.026f*side*across,rail,.026f,.038f,graphite);
    }
    const V3 rod=anchor-eye;
    const Frame shock{eye,unit(cross(across,rod)),across,rod/shockLength};
    g.mesh.append(spring,g.frame.compose(shock));
}

} // namespace night

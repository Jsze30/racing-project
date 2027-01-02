#include "NSAirwork.h"

#include <numeric>
#include <optional>

namespace night {
namespace {

using skyport::Craft;
constexpr Mat padding{0x23282e,.86f}, seal=rubber(0x101419), well{0x080e14,.65f};
constexpr Mat alloy=steel(0x7e8992,.46f), frameMetal{0x393f46,.47f,.48f,.055f};
constexpr Mat keyCap{0x4b545a,.59f,.13f,.09f}, legend{0xc6d1cc,.48f,.18f,.16f};

enum class Grip : std::uint8_t {Stick, Ring, Side, Yoke};
enum class Power : std::uint8_t {Console, Pedestal, Panel, Overhead, Collective};
// How a cockpit is built around the seat. One with two seats mirrors about the middle of the plane, to the right of the captain.
struct Office {
    float width=.443f,top=-.182f;  // Half the glare shield, and the height of its edge.
    float rise=0,droop=.088f;      // Of the edge in the middle, and toward the walls.
    bool round=false;              // Follows a round hull instead of running flat.
    float sill=-.15f;              // Where the walls end beside the pilot.
    Mat shield=padding,face=frameMetal,wall=padding;
    Mat trim=steel(0x75838c,.45f),light=lit(0x78edbe,.65f);
    Grip grip=Grip::Stick;
    Power power=Power::Console;
    int levers=1;
    float root=-.930f;             // Of a stick on the floor. Higher where no gauge stands behind its grip.
    float middle=0;
    bool bare=false;               // Steel tubes instead of padded walls.
    float brow=0;                  // Lower edge of a roof above the windscreen, if there is one.
    V2 bow{};                      // How far ahead and how high a canopy bow crowns, if there is one.
    Mat frame{0x3d454c,.6f,.2f};   // Of the windows.
};

Office office(Craft craft) {
    Office o;
    const auto& type=skyport::airframe(craft);
    const Fittings& fit=fittings(craft);
    o.middle=-pilotEye(craft).y;
    if (skyport::helicopter(craft)) {
        // The eye socket sets the seat spacing, including the single-seat ships.
        const bool heavy=type.kind==skyport::Kind::Heavy;
        o.width=o.middle+(heavy ? .49f : .44f);
        o.power=Power::Collective;
        o.root=-.965f;
        o.top=-.221f;
        o.sill=-.35f;
        o.droop=heavy ? .07f : .129f;
        o.brow=heavy ? .38f : .36f;
        o.frame={0x414a50,.51f,.32f};
        o.face={0x272e35,.58f,.14f};
        o.shield={0x161d24,.82f};
        o.light=lit(0x79e2ff,.78f);
        if (type.kind==skyport::Kind::Light) {
            o.light=lit(0xffc476,.75f);
            o.wall={0x4e4943,.8f};
            o.face={0x3c4346,.59f};
        } else if (type.kind==skyport::Kind::Sport) {
            o.wall={0x252c35,.71f};
            o.brow=.345f;
        } else if (heavy) {
            o.frame={0x535b55,.6f,.15f};
            o.face={0x333b35,.6f};
            o.wall={0x424941,.77f};
            o.light=lit(0x95f7b4,.72f);
        }
        return o;
    }
    if (type.original) {
        o.trim=lacquer(fit.paint);
        o.light=lit(fit.burner ? fit.burner : 0x78e0ed,.75f);
    } else if (type.engine==skyport::Engine::Piston) o.light=lit(0xffb45e,.7f);
    switch (craft) {
    case Craft::F15: o.trim=steel(0x8b908b,.52f); o.wall={0x4a5354,.8f}; o.levers=2; break;
    case Craft::F16: o.width=.394f; o.rise=.019f; o.trim=steel(0x505d67); o.grip=Grip::Side; break;
    case Craft::F22: o.trim=steel(0x9e947e); o.light=lit(0x86cfdb,.72f); o.grip=Grip::Side; o.levers=2; break;
    case Craft::F35: o.width=.42f; o.light=lit(0x8bd1ef,.69f); o.grip=Grip::Side; break;
    case Craft::Scythe: o.width=.51f; o.trim=lacquer(0xff421b); o.light=lit(0xff8f51,.83f); break;
    case Craft::Nacre: o.width=.565f; o.rise=-.012f; o.trim=lacquer(0xa2d9ed); o.light=lit(0x57edff,.78f); o.wall={0x9fa9b4,.7f}; o.face={0x4a5563,.5f,.2f}; o.grip=Grip::Side; break;
    case Craft::Sundog: o.width=.59f; o.trim=steel(0xe5bf79); o.light=lit(0xffc575,.82f); o.wall={0x4a2c1e,.72f}; o.shield={0x2c201b,.8f}; break;
    case Craft::A10: o.face={0x3f4a41,.62f,.1f}; o.wall={0x4c574a,.7f}; o.levers=2; break;
    case Craft::SR71: o.width=.40f; o.face={0x14171b,.7f}; o.wall={0x1b2024,.8f}; o.trim=steel(0x4c5359,.5f); o.light=lit(0xffb45e,.7f); o.levers=2; break;
    case Craft::B2: o.width=1.12f; o.face={0x22282f,.55f,.3f}; o.power=Power::Pedestal; o.levers=4; break;
    case Craft::Mustang: o.width=.37f; o.top=-.092f; o.droop=.175f; o.round=true; o.sill=-.25f; o.shield={0x171b17,.8f}; o.face={0x181b19,.72f}; o.wall={0x5d6a35,.72f}; break;
    case Craft::Corsair: o.width=.45f; o.top=-.128f; o.droop=.215f; o.round=true; o.sill=-.30f; o.shield={0x15181a,.8f}; o.face={0x2c3a2b,.7f}; o.wall={0x3d4d3a,.75f}; break;
    case Craft::Shrike: o.width=.44f; o.top=-.205f; o.droop=.14f; o.round=true; o.sill=-.27f; o.face={0x2a2f35,.6f,.2f}; o.wall={0x4b5148,.7f}; o.grip=Grip::Ring; o.levers=2; break;
    case Craft::Extra: o.width=.36f; o.top=-.125f; o.droop=.165f; o.round=true; o.sill=-.30f; o.shield={0x1c1f22,.7f}; o.face={0x24282c,.35f,.3f}; o.wall={0xb9bec2,.5f}; o.trim=lacquer(0xe8ebee); o.bare=true; break;
    case Craft::Jester: o.width=.36f; o.top=-.125f; o.droop=.17f; o.round=true; o.sill=-.30f; o.shield={0x2a1512,.6f}; o.face={0xd8cfb8,.45f}; o.wall={0xd8cfb8,.5f}; o.bare=true; break;
    case Craft::Beaver: o.width=.66f; o.sill=-.16f; o.shield={0x15171a,.85f}; o.face={0x2c3136,.75f}; o.wall={0x8b8371,.75f}; o.grip=Grip::Yoke; o.power=Power::Panel; o.levers=3; break;
    case Craft::Petrel: o.width=.74f; o.face={0xb7bdb9,.5f}; o.wall={0xa7a89c,.7f}; o.shield={0x24474c,.75f}; o.grip=Grip::Yoke; o.power=Power::Overhead; o.levers=2; break;
    case Craft::Jumbo: o.width=1.12f; o.face={0x655f55,.7f}; o.wall={0x857d6f,.75f}; o.shield={0x3a3732,.85f}; o.grip=Grip::Yoke; o.power=Power::Pedestal; o.levers=4; break;
    case Craft::Concorde: o.width=.98f; o.face={0x3b4a4d,.65f}; o.wall={0x5d696b,.75f}; o.light=lit(0xffb45e,.7f); o.grip=Grip::Yoke; o.power=Power::Pedestal; o.levers=4; break;
    case Craft::Hercules: o.width=1.16f; o.face={0x3a4038,.7f}; o.wall={0x5b6455,.75f}; o.shield={0x20241f,.85f}; o.grip=Grip::Yoke; o.power=Power::Pedestal; o.levers=4; break;
    case Craft::Cumulus: o.width=1.2f; o.droop=.05f; o.face={0xcfd4d6,.5f}; o.wall={0xc3c9cc,.65f}; o.shield={0x5b6a76,.8f}; o.grip=Grip::Side; o.power=Power::Pedestal; o.levers=2; break;
    case Craft::Umbra: o.width=.40f; o.face={0x17191d,.5f,.3f}; o.wall={0x22252a,.7f}; o.levers=2; break;
    case Craft::Harrow: o.width=.52f; o.face={0x2f362f,.7f}; o.wall={0x424a40,.75f}; o.power=Power::Collective; break;
    case Craft::Solace: o.width=.76f; o.droop=.06f; o.face={0x6b4a33,.35f}; o.wall={0xc9bda6,.7f}; o.shield={0x3a2c24,.8f}; o.grip=Grip::Side; o.power=Power::Pedestal; o.levers=2; break;
    case Craft::Wisp: o.width=.36f; o.droop=.06f; o.face={0x202226,.5f}; o.grip=Grip::Yoke; break;
    case Craft::Corona: o.width=.50f; o.droop=.05f; o.face={0x2a2f3a,.45f,.2f}; o.wall={0x59606f,.7f}; o.levers=1; break;
    default: break;
    }
    switch (craft) {
    case Craft::Mustang: o.bow={.74f,.335f}; o.frame={0x77848a,.45f,.35f}; break;
    case Craft::Corsair: o.bow={.70f,.365f}; o.frame={0x2b3f63,.5f,.2f}; break;
    case Craft::Shrike: o.bow={.78f,.320f}; o.frame={0x4d565c,.5f,.3f}; break;
    case Craft::F15: o.bow={.80f,.315f}; o.frame={0x59636a,.55f,.2f}; break;
    case Craft::Scythe: o.bow={.66f,.335f}; o.frame={0x4a545e,.45f,.35f}; break;
    case Craft::Sundog: o.bow={.82f,.325f}; o.frame=steel(0xc99a4e,.4f); break;
    case Craft::A10: o.bow={.68f,.340f}; o.frame={0x5b6a5e,.6f,.1f}; break;
    case Craft::SR71: o.brow=.345f; o.frame={0x56626c,.6f,.2f}; o.wall={0x47525b,.8f}; break;
    case Craft::Umbra: o.brow=.335f; o.frame={0x6b665f,.55f,.3f}; o.wall={0x504e4c,.75f}; break;
    case Craft::Beaver: o.brow=.375f; o.frame={0x8b8371,.6f}; break;
    case Craft::Petrel: o.brow=.375f; o.frame={0x96a09c,.6f}; break;
    case Craft::Solace: o.brow=.365f; o.frame={0xb0a48d,.6f}; break;
    case Craft::B2: o.brow=.360f; o.frame={0x5e6973,.6f,.2f}; o.wall={0x4b555f,.75f}; break;
    case Craft::Concorde: o.brow=.300f; o.frame={0x4c5759,.6f,.2f}; break;
    case Craft::Harrow: o.frame={0x6a767a,.6f,.2f}; break;
    case Craft::Hercules: o.brow=.385f; o.frame={0x596351,.6f,.2f}; break;
    case Craft::Cumulus: o.brow=.330f; o.frame={0xc3c9cc,.6f}; break;
    case Craft::Jumbo: o.brow=.385f; o.frame={0x7b7466,.7f}; break;
    default: break;
    }
    if (o.grip==Grip::Ring) o.root=-.915f;
    else if (o.round || craft==Craft::F15 || craft==Craft::Sundog || craft==Craft::Corona || craft==Craft::Umbra) o.root=-.898f;
    return o;
}

// Instrument coordinates are in the inclined panel, with the pilot on the -X side.
void inlay(Geo g,V3 p,float width,float height,Mat finish) {
    const V3 y{0,width*.5f,0},z=Up*(height*.5f);
    g.quad(p-y-z,p-y+z,p+y+z,p+y-z,finish);
}

// A clipped face with a flared bevel running back to its mounting plane.
void bezel(Geo g,float width,float height,float depth,float cut,Mat face,Mat edge) {
    const float w=.5f*width,h=.5f*height;
    const V3 rim[]={{0,-w,-h+cut},{0,-w,h-cut},{0,-w+cut,h},{0,w-cut,h},
                    {0,w,h-cut},{0,w,-h+cut},{0,w-cut,-h},{0,-w+cut,-h}};
    const auto foot=[&](V3 p) {
        const float flare=std::min(.004f,depth*.5f);
        return V3{depth,p.y*(1+flare/w),p.z*(1+flare/h)};
    };
    for (int i=0;i<8;++i) {
        const V3 a=rim[i],b=rim[(i+1)%8];
        g.tri({},a,b,face);
        g.quad(a,foot(a),foot(b),b,edge);
    }
}

void fastener(Geo g,V3 p) {
    g.cone(p,p-V3{.0016f,0,0},.004f,.0032f,alloy,10);
    inlay(g,p-V3{.0018f,0,0},.0045f,.0012f,well);
}

void dial(Geo g,float radius) {
    g.tube({}, {-.006f,0,0},radius+.004f,alloy,24);
    g.cone({-.006f,0,0},{-.025f,0,0},radius,radius*.86f,seal,24);
    for (int i=0;i<12;++i) {
        const V2 radial=dir(i*Tau/12);
        const V3 spoke{0,radial.x,radial.y};
        g.tube(spoke*radius-V3{.007f,0,0},spoke*(radius*.86f)-V3{.023f,0,0},.0014f,frameMetal,5,false);
    }
    g.tube({-.025f,0,0},{-.026f,0,0},radius*.7f,keyCap,20);
    inlay(g,{-.0264f,0,radius*.42f},.0025f,radius*.48f,legend);
}

void outlet(Geo g,float radius,Mat trim) {
    g.tube({.009f,0,0},{-.005f,0,0},radius,frameMetal,32);
    g.torus({-.005f,0,0},{1,0,0},radius-.003f,.0035f,trim,32,8);
    g.tube({-.005f,0,0},{-.006f,0,0},radius-.006f,well,32);
    for (int i=-3;i<=3;++i) {
        const float z=i*radius*.21f,r=radius-.006f;
        const float y=std::sqrt(r*r-z*z);
        g.beam({-.008f,-y,z},{-.008f,y,z},.006f,.0024f,frameMetal);
    }
    g.box({-.012f,0,0},{.007f,.007f,radius*.8f},trim);
}

constexpr float LensFace=-.002f;
constexpr float LensRoughness=.86f; // The same matte finish covers the screen and its moving horizon.
constexpr bool splitDisplay(float width) {return width>.24f;}

void display(Geo g,float width,float height,V2 lensHalf,Mat trim,Mat light,bool keys) {
    const float w=.5f*width,h=.5f*height;
    bezel(g,width,height,.018f,.013f,frameMetal,seal);
    const float x=lensHalf.x,y=lensHalf.y;
    bezel(g.local({-.001f,0,0}),2*x+.005f,2*y+.005f,.001f,.006f,trim,well);
    const Mat lens{mixColor(0x060b14,light.color,.075f),LensRoughness,0,.15f};
    bezel(g.local({LensFace,0,0}),2*x,2*y,.001f,.005f,lens,seal);
    inlay(g,{-.0024f,0,y-.004f},2*x-.012f,.003f,well);
    inlay(g,{-.0024f,0,-y+.003f},2*x-.012f,.001f,frameMetal);
    // Flush panels carry soft keys along the glass edge, with separate left and right panes on the wide units.
    if (!keys) {
        const Mat backlight{light.color,.32f,.14f,.19f};
        if (splitDisplay(width)) inlay(g,{-.0024f,0,0},.003f,2*y-.012f,well);
        for (float s : {-1.f,1.f}) for (int i=-2;i<=2;++i) {
            const V3 key{-.0025f,s*(x-.009f),i*y*.35f};
            inlay(g,key,.012f,.015f,frameMetal);
            inlay(g,key-V3{.0004f,0,0},.006f,.0017f,backlight);
        }
    }
    for (float s : {-1.f,1.f}) {
        if (keys) {
            for (int i=-2;i<=2;++i) {
                const V3 top{-.004f,i*x*.4f,s*(h-.008f)};
                const V3 side{-.004f,s*(w-.008f),i*y*.4f};
                g.box(top,{.008f,.014f,.009f},keyCap);
                g.box(side,{.008f,.009f,.014f},keyCap);
                inlay(g,top-V3{.0045f,0,0},.006f,.0015f,legend);
            }
        }
        for (float t : {-1.f,1.f})
            fastener(g,keys ? V3{0,s*(w-.012f),t*(h-.011f)} : V3{0,s*(w-.0045f),t*h*.7f});
    }
    inlay(g,{-.0025f,-x+.022f,y-.004f},.026f,.0018f,light);
}

// Raised key field and recessed strip above it, flanked by rotary controls.
void keypad(Geo g,Mat light) {
    bezel(g,.17f,.149f,.023f,.012f,frameMetal,seal);
    bezel(g.local({-.003f,0,.049f}),.143f,.031f,.003f,.005f,well,keyCap);
    for (int i=0;i<4;++i)
        inlay(g,{-.0035f,-.056f+i*.031f,.049f},.018f,.0024f,i==0 ? light : keyCap);
    for (int row=0;row<4;++row) for (int col=-1;col<=1;++col) {
        Geo key=g.local({-.007f,.026f*col,.015f-.022f*row});
        bezel(key,.020f,.016f,.007f,.003f,row==3 ? seal : keyCap,well);
        inlay(key,{-.0005f,0,0},.007f,.002f,legend);
    }
    for (float s : {-1.f,1.f}) {
        dial(g.local({0,s*.059f,.005f}),.014f);
        dial(g.local({0,s*.059f,-.041f}),.012f);
    }
}

// Roll lowers the right wing, so the horizon rises on the right. Split the
// circular face at the horizon chord so neither color can escape the rim.
void attitude(Geo g,float r,const Airfield::Flight& plane,Mat ink) {
    Geo ball=g.local(V3{},0,0,-plane.roll);
    const float pitch=degrees(plane.pitch);
    const float cut=std::acos(clamp(-pitch/25,-1,1));
    const auto band=[&](float start,float end,Mat color) {
        const int count=int(std::ceil((end-start)*18/Pi));
        V2 a=dir(start)*r;
        for (int i=1;i<=count;++i) {
            const V2 b=dir(i==count ? end : lerp(start,end,float(i)/count))*r;
            const float span=std::max(0.f,b.y);
            ball.quad({0,-span,b.x},{0,-a.y,a.x},{0,a.y,a.x},{0,span,b.x},color);
            a=b;
        }
    };
    band(0,cut,Mat{0x226597,LensRoughness,0,.95f});
    band(cut,Pi,Mat{0x754327,LensRoughness,0,.88f});
    constexpr Mat white=lit(0xe1f2f6,1.55f),gold=lit(0xffbf45,1.85f);
    for (int angle=-90;angle<=90;angle+=5) {
        const float z=(angle-pitch)/25;
        if (std::abs(z)>.95f) continue;
        const float half=std::sqrt(1-z*z);
        const float span=angle==0 ? half : std::min(half-.06f,angle%10==0 ? .32f : .15f);
        inlay(ball,{-.0003f,0,z*r},2*r*span,r*(angle==0 ? .047f : .032f),white);
    }
    for (int angle : {-60,-45,-30,-20,-10,0,10,20,30,45,60}) {
        Geo tick=g.local(V3{},0,0,radians(float(angle)));
        inlay(tick,{0,0,1.1f*r},.044f*r,(angle%30==0 ? .15f : .08f)*r,ink);
    }
    ball.tri({-.0006f,-.11f*r,.81f*r},{-.0006f,0,r},{-.0006f,.11f*r,.81f*r},white);
    // A dark keyline keeps the fixed wings distinct as the ladder passes behind them.
    for (float s : {-1.f,1.f}) {
        inlay(g,{-.0009f,s*.55f*r,0},.65f*r,.14f*r,well);
        inlay(g,{-.0012f,s*.55f*r,0},.58f*r,.075f*r,gold);
        inlay(g,{-.0012f,s*.30f*r,-.10f*r},.08f*r,.13f*r,gold);
    }
    inlay(g,{-.0009f,0,0},.19f*r,.19f*r,well);
    inlay(g,{-.0012f,0,0},.12f*r,.12f*r,gold);
}

void readout(Geo g,float width,float height,std::string_view label,std::string_view value,Mat ink) {
    constexpr V3 across{0,1,0};
    g.text(Up*(height*.58f),across,Up,label,height*.59f,ink);
    g.text(-Up*(height*.24f),across,Up,value,std::min(height,width/(.58f*value.size())),lit(0xe9f6ff,1.55f));
}

std::string miles(const Airfield::Flight& plane) {return std::to_string(std::lround(plane.speed*(3600.f/MetersPerMile)));}

void primary(Geo g,V2 size,const Airfield::Flight& plane,Mat ink) {
    const bool narrow=size.x<1.45f*size.y;
    const float lift=narrow ? .013f : 0.f;
    const float radius=.82f*(size.y-lift);
    attitude(g.local(Up*lift),radius,plane,ink);
    const float offset=narrow ? size.x*.5f : .5f*(size.x+radius);
    const float width=narrow ? size.x-.004f : size.x-radius-.004f;
    const float height=narrow ? .015f : std::min(.023f,width*.34f);
    const float z=narrow ? lift-size.y : 0.f;
    readout(g.local({0,-offset,z}),width,height,"MPH",miles(plane),ink);
    readout(g.local({0,offset,z}),width,height,"FT",std::to_string(std::lround(plane.p.z/MetersPerFoot)),ink);
}

// A pair of adjacent gauges on the wide units, or one per satellite screen.
void powerAndLoad(Geo g,V2 size,const Airfield::Flight& plane,float load,float side,Mat ink) {
    const float w=side==0 ? size.x*.5f : size.x;
    for (float s : {-1.f,1.f}) {
        if (side!=0 && s!=side) continue;
        Geo gauge=g.local({0,side==0 ? s*w : 0,0});
        const float power=sat(plane.power);
        const long tenths=std::lround(load*10);
        const std::string number=s<0 ? std::to_string(std::lround(power*100))+"%" :
            (tenths<0 ? "-" : "")+std::to_string(std::abs(tenths)/10)+"."+std::to_string(std::abs(tenths)%10);
        readout(gauge.local(Up*(size.y*.17f)),1.85f*w,std::min(.031f,w*.72f),s<0 ? "PWR" : "G",number,ink);
        // The load scale extends four bars below zero and nine above.
        for (int i=0;i<13;++i) {
            const float y=(i-6)*w*.135f;
            const bool on=s<0 ? i+.5f<13*power : i<4 ? load<i-3.5f : load>i-3.5f;
            inlay(gauge,{0,y,-size.y*.56f},.102f*w,.18f*size.y,on ? ink : keyCap);
        }
        if (s>0) inlay(gauge,{0,-.3375f*w,-size.y*.56f},.026f*w,.29f*size.y,ink);
    }
}

// A round instrument with a white needle. Without a plane it draws the case and the scale, with one only what moves.
void clock(Geo g,float r,const float* turn,Mat ink,float second=-1) {
    if (!turn) {
        const int sides=r<.03f ? 18 : 26;
        g.tube({.012f,0,0},{-.004f,0,0},r+.006f,seal,sides,false);
        g.torus({-.004f,0,0},{1,0,0},r+.002f,.0032f,alloy,sides,5);
        g.tube({-.004f,0,0},{-.0046f,0,0},r,Mat{0x0a0c0e,.5f},sides);
        for (int i=0;i<=24;i+=r<.03f ? 2 : 1) {
            Geo tick=g.local({-.005f,0,0},0,0,radians(-135.f+i*11.25f));
            const bool major=i%4==0;
            inlay(tick,{0,0,(major ? .86f : .9f)*r},major ? .0034f : .0017f,(major ? .17f : .09f)*r,Mat{0xe8eadf,.5f,.1f,.42f});
        }
        inlay(g,{-.005f,0,-.55f*r},.5f*r,.014f*r,legend);
        return;
    }
    const auto hand=[&](float share,float length,float width,Mat m,float lift) {
        Geo needle=g.local({-.0062f-lift,0,0},0,0,radians(lerp(-135.f,135.f,sat(share))));
        needle.quad({0,-width,-.16f*r},{0,-.35f*width,length*r},{0,.35f*width,length*r},{0,width,-.16f*r},m);
    };
    if (second>=0) hand(second,.52f,.0034f,ink,0);
    hand(*turn,.82f,.0026f,lit(0xf3f1e4,1.1f),.0006f);
    g.tube({-.0060f,0,0},{-.0082f,0,0},.10f*r,seal,14);
}

// The six dials every pilot learned on, and the power gauge beside them.
void sixPack(Geo panel,Mat ink,const Airfield::Flight* plane,float load,bool wide,float drop=0) {
    const float r=wide ? .041f : .037f,step=2.3f*r;
    const float top=plane ? skyport::airframe(plane->craft).top : 1.f;
    const auto place=[&](int col,int row){return panel.local({-.010f,(col-1)*step,-.040f-r-row*step});};
    if (!plane) {
        for (int row=0;row<2;++row) for (int col=0;col<3;++col) clock(place(col,row),r,nullptr,ink);
        for (float s : {-1.f,1.f}) for (int row=0;row<2;++row) clock(panel.local({-.008f,s*(1.98f*step),-.073f-drop-row*.078f}),.027f,nullptr,ink);
        for (int i=-3;i<=3;++i) {
            Geo knob=panel.local({-.004f,i*.052f,-.040f-r-1.72f*step});
            knob.tube({},{-.022f,0,0},.0055f,alloy,8);
            knob.ellipsoid({-.026f,0,0},{.008f,.009f,.009f},i==0 ? Mat{0xa52218,.4f} : seal,10,6);
        }
        return;
    }
    const float level=plane->p.z/MetersPerFoot,course=plane->yaw/Tau;
    const std::array<float,6> hands{plane->speed/(1.15f*top),0,std::fmod(level,1000.f)/1000.f,
                                    (load+4)/14,course-std::floor(course),.5f+plane->climb/60.f};
    for (int i=0;i<6;++i) {
        Geo at=place(i%3,i/3);
        if (i==1) attitude(at.local({-.0055f,0,0}),.84f*r,*plane,ink);
        else clock(at,r,&hands[std::size_t(i)],ink,i==2 ? sat(level/12000.f) : -1.f);
    }
    const std::array<float,4> side{sat(plane->power),.35f+.5f*sat(plane->power),.72f,.2f+.6f*sat(plane->power)};
    for (int i=0;i<4;++i) clock(panel.local({-.008f,(i<2 ? -1.f : 1.f)*(1.98f*step),-.073f-drop-(i%2)*.078f}),.027f,&side[std::size_t(i)],ink);
}

// A plan view for the last few metres of a landing. The dot moves with
// ground velocity in the pilot's axes. The outer marks are 10 m/s.
void hoverDisplay(Geo g,const Office& o,const Airfield::Flight* plane) {
    constexpr V2 lens{.087f,.071f};
    Geo plot=g.local({LensFace-.0008f,-.04f,0});
    if (!plane) {
        display(g,.21f,.178f,lens,o.trim,o.light,true);
        constexpr Mat line=lit(0x608294,.62f);
        inlay(plot,{},.078f,.0015f,line);
        inlay(plot,{},.0015f,.078f,line);
        for (float sign : {-1.f,1.f}) for (float tick : {.019f,.038f}) {
            inlay(plot,{0,sign*tick,0},.0015f,.009f,line);
            inlay(plot,{0,0,sign*tick},.009f,.0015f,line);
        }
        plot.text({0,0,.052f},{0,1,0},Up,"DRIFT",.012f,o.light);
        return;
    }
    const V2 drift=rotate(plane->velocity.xy(),-plane->yaw);
    const V3 dotAt=V3{0,drift.y,drift.x}*(.038f/std::max(10.f,len(drift)));
    inlay(plot,dotAt-V3{.0007f,0,0},.011f,.011f,well);
    inlay(plot,dotAt-V3{.0011f,0,0},.007f,.007f,lit(0xffc357,2.f));
    const Mat ink=lit(o.light.color,1.45f);
    const auto percent=std::to_string(std::lround(100*sat(plane->power)))+"%";
    readout(plot.local({0,.084f,.03f}),.073f,.022f,"PWR",percent,ink);
    readout(plot.local({0,.084f,-.025f}),.073f,.022f,"FT/S",std::to_string(std::lround(plane->climb/MetersPerFoot)),ink);
}

void instruments(Geo panel,Craft craft,const Office& o,const Airfield::Flight* plane,float load) {
    const Mat trim=o.trim,light=o.light;
    const Mat ink=lit(light.color,1.45f);
    const auto screen=[&](Geo g,float width,float height,Mat edge,bool keys,bool main=true,float side=0) {
        const float border=keys ? .018f : .009f;
        const V2 lens{.5f*width-border,.5f*height-border};
        if (!plane) return display(g,width,height,lens,edge,light,keys);
        const float margin=keys ? .003f : .018f;
        const V2 size{lens.x-margin,lens.y-.008f};
        Geo glassFace=g.local({LensFace-.0008f,0,0});
        if (splitDisplay(width)) {
            const float offset=.5f*(size.x+.004f);
            const V2 pane{size.x-offset,size.y};
            primary(glassFace.local({0,-offset,0}),pane,*plane,ink);
            powerAndLoad(glassFace.local({0,offset,0}),pane,*plane,load,0,ink);
        } else if (main) primary(glassFace,size,*plane,ink);
        else powerAndLoad(glassFace,size,*plane,load,side,ink);
    };
    // A small round gauge that follows the engines from its resting point.
    const auto gauge=[&](Geo g,float r,float rest) {
        const float share=plane ? lerp(rest,1.f,.6f*sat(plane->power)) : 0.f;
        clock(g,r,plane ? &share : nullptr,light);
    };
    if (skyport::helicopter(craft)) {
        const auto kind=skyport::airframe(craft).kind;
        const bool analog=craft==Craft::Bell47 || craft==Craft::Bell206 || craft==Craft::Skycrane || craft==Craft::Mi26;
        const auto at=[&](float y) {return panel.local({-.016f,y,-.133f});};
        if (analog) {
            sixPack(panel,light,plane,load,false);
            hoverDisplay(at(o.middle),o,plane);
        } else {
            const bool keys=kind!=skyport::Kind::Sport;
            screen(at(-.113f),.231f,.184f,trim,keys);
            hoverDisplay(at(.121f),o,plane);
        }
        if (!plane) {
            outlet(at(-.316f),.04f,trim);
            for (float y : {-.343f,-.289f}) dial(panel.local({0,y,-.205f}),.014f);
        }
        if (o.middle>0) {
            // Keep a separate set for the other seat, with the radios in
            // between on the wider rescue and heavy flight decks.
            if (kind==skyport::Kind::Heavy) sixPack(panel.local({0,2*o.middle,0}),light,plane,load,true);
            else screen(at(2*o.middle),.31f,.177f,trim,true);
            if (!plane && !analog && o.middle>.38f) keypad(at(o.middle),light);
        }
        return;
    }
    switch (craft) {
    case Craft::F15:
        screen(panel.local({-.016f,-.177f,-.123f}),.153f,.148f,alloy,true);
        if (plane) break;
        keypad(panel.local({-.021f,0,-.113f}),light);
        outlet(panel.local({-.007f,.146f,-.107f}),.045f,alloy);
        outlet(panel.local({-.007f,.238f,-.107f}),.036f,alloy);
        break;
    case Craft::F16:
        if (!plane) keypad(panel.local({-.022f,0,-.106f}),light);
        for (float s : {-1.f,1.f})
            screen(panel.local({-.014f,s*.18f,-.132f}),.158f,.157f,trim,true,s<0);
        break;
    case Craft::F22:
        screen(panel.local({-.017f,0,-.121f}),.217f,.157f,trim,true);
        for (float s : {-1.f,1.f})
            screen(panel.local({-.012f,s*.197f,-.132f}),.151f,.143f,alloy,true,false,s);
        break;
    case Craft::F35:
        screen(panel.local({-.015f,0,-.131f}),.531f,.179f,trim,false);
        if (plane) break;
        for (float s : {-1.f,1.f}) dial(panel.local({0,s*.294f,-.094f}),.017f);
        break;
    case Craft::Scythe:
        screen(panel.local({-.017f,0,-.114f}),.15f,.159f,trim,false);
        for (float s : {-1.f,1.f})
            screen(panel.local({-.015f,.195f*s,-.126f},0,0,.115f*s),.203f,.134f,trim,false,false,s);
        break;
    case Craft::Nacre:
        screen(panel.local({-.014f,0,-.119f}),.429f,.157f,trim,false);
        if (plane) break;
        for (float s : {-1.f,1.f}) outlet(panel.local({0,.278f*s,-.12f}),.041f,trim);
        break;
    case Craft::Sundog:
        if (!plane) outlet(panel.local({0,0,-.103f}),.053f,trim);
        for (float s : {-1.f,1.f})
            screen(panel.local({-.017f,s*.183f,-.12f}),.229f,.141f,trim,false,s<0);
        break;
    case Craft::A10:
        for (float s : {-1.f,1.f}) screen(panel.local({-.016f,s*.17f,-.126f}),.170f,.156f,trim,true,s<0);
        for (int i=0;i<4;++i) gauge(panel.local({-.008f,(i%2 ? 1.f : -1.f)*.034f,-.080f-(i/2)*.076f}),.028f,.3f+.15f*float(i%3));
        break;
    case Craft::Mustang: case Craft::Corsair: case Craft::SR71:
        sixPack(panel.local({0,0,craft==Craft::SR71 ? .006f : -.004f}),light,plane,load,false,o.round ? .036f : 0.f);
        break;
    case Craft::Extra:
        screen(panel.local({-.014f,0,-.116f}),.172f,.136f,trim,false);
        for (float s : {-1.f,1.f}) gauge(panel.local({-.008f,s*.147f,-.118f}),.038f,s<0 ? .1f : .5f);
        break;
    case Craft::Jester:
        // One big round face with everything on it.
        if (!plane) {
            panel.tube({.01f,0,-.125f},{-.016f,0,-.125f},.114f,trim,40);
            panel.tube({-.016f,0,-.125f},{-.0165f,0,-.125f},.104f,Mat{0x0b1016,.3f},40);
        } else {
            Geo face=panel.local({-.018f,0,-.103f});
            attitude(face,.064f,*plane,ink);
            readout(face.local({0,0,-.086f}),.09f,.018f,"MPH",miles(*plane),ink);
        }
        break;
    case Craft::Beaver:
        sixPack(panel,light,plane,load,true);
        if (plane) break;
        keypad(panel.local({-.018f,o.middle,-.215f}),light);
        for (int i=0;i<4;++i) clock(panel.local({-.008f,2*o.middle+(i%2 ? .05f : -.05f),-.085f-(i/2)*.105f}),.042f,nullptr,light);
        break;
    case Craft::Petrel:
        screen(panel.local({-.014f,-.02f,-.126f}),.25f,.165f,trim,false);
        for (int i=0;i<4;++i) gauge(panel.local({-.008f,o.middle+(i%2 ? .042f : -.042f),-.075f-(i/2)*.090f}),.034f,.35f+.1f*float(i%3));
        screen(panel.local({-.014f,2*o.middle+.02f,-.126f}),.25f,.165f,trim,false);
        break;
    case Craft::Concorde: case Craft::Hercules: {
        const bool four=craft==Craft::Concorde;
        for (float y : {0.f,2*o.middle}) {
            if (four) sixPack(panel.local({0,y,0}),light,plane,load,false);
            else for (float s : {-1.f,1.f}) screen(panel.local({-.016f,y+s*.095f,-.125f}),.176f,.160f,trim,true,s<0,1);
        }
        // Four engines, a column of small dials for each.
        for (int row=0;row<3;++row) for (int col=0;col<4;++col)
            gauge(panel.local({-.008f,o.middle+(col-1.5f)*.056f,-.048f-row*.054f}),.021f,.25f+.15f*float(row));
        break;
    }
    case Craft::Cumulus: {
        // One screen from wall to wall.
        const float width=2*o.middle+.56f;
        Geo wide=panel.local({-.014f,o.middle,-.118f});
        const V2 lens{.5f*width-.012f,.074f};
        if (!plane) {
            display(wide,width,.17f,lens,trim,light,false);
            break;
        }
        Geo glassFace=wide.local({LensFace-.0008f,0,0});
        for (float s : {-1.f,1.f}) primary(glassFace.local({0,s*o.middle,0}),{.215f,.066f},*plane,ink);
        powerAndLoad(glassFace,{.19f,.066f},*plane,load,0,ink);
        break;
    }
    case Craft::Jumbo: case Craft::B2:
        for (float y : {0.f,2*o.middle}) for (float s : {-1.f,1.f})
            screen(panel.local({-.016f,y+s*.095f,-.125f}),.176f,.168f,trim,true,s<0,1);
        screen(panel.local({-.016f,o.middle,-.098f}),.176f,.118f,trim,true,false,-1);
        for (int i=0;i<3;++i) gauge(panel.local({-.010f,.5f*o.middle+.050f,-.065f-.058f*i}),.022f,.4f);
        break;
    case Craft::Solace:
        for (float y : {0.f,2*o.middle}) screen(panel.local({-.014f,y,-.118f}),.29f,.172f,trim,false);
        screen(panel.local({-.014f,o.middle,-.092f}),.15f,.120f,trim,false,false,-1);
        break;
    case Craft::Umbra:
        screen(panel.local({-.016f,0,-.112f}),.42f,.126f,trim,false);
        break;
    case Craft::Harrow:
        for (float s : {-1.f,1.f}) screen(panel.local({-.016f,s*.155f,-.134f}),.176f,.190f,trim,true,s<0,1);
        for (int i=0;i<3;++i) gauge(panel.local({-.008f,0,-.062f-.066f*i}),.027f,.35f+.2f*i);
        break;
    case Craft::Wisp:
        // The round display sits in the middle of the wheel, see controls.
        for (float s : {-1.f,1.f}) gauge(panel.local({-.008f,s*.212f,-.068f}),.034f,s<0 ? .1f : .5f);
        break;
    case Craft::Corona:
        // A slim screen bent around the seat.
        screen(panel.local({-.020f,0,-.090f}),.236f,.112f,trim,false);
        for (float s : {-1.f,1.f}) screen(panel.local({-.046f,s*.222f,-.090f},s*-.24f),.205f,.112f,trim,false,false,s);
        break;
    default:
        for (float s : {-1.f,1.f}) screen(panel.local({-.016f,s*.112f,craft==Craft::Shrike ? -.110f : -.126f}),.186f,craft==Craft::Shrike ? .138f : .156f,trim,!skyport::airframe(craft).original,s<0);
        break;
    }
}

// Height of the glare shield's edge.
float shoulder(Craft craft,const Office& o,float y) {
    if (o.round) return -o.droop*(y/o.width)*(y/o.width);
    if (craft==Craft::Scythe || craft==Craft::F22) return -.079f*sat((y-.266f)/(o.width-.266f));
    return o.rise*(1-smooth(.076f,.157f,y))-o.droop*smooth(o.width-.19f,o.width,y);
}

// One half of the glare shield, including the rolled lip and the panel underneath.
void coaming(Geo g,Craft craft,const Office& o) {
    const float width=o.width;
    const Mat trim=o.trim,light=o.light;
    const auto shoulder=[&](float y){return night::shoulder(craft,o,y);};
    const auto lip=[&](float u,float a) {
        const float y=width*u;
        return V3{-.032f*std::sin(a),y,shoulder(y)+.016f*(std::cos(a)-1)};
    };
    skin(g,o.shield,6,40,[&](float u,float v) {
        const float x=u*(.45f-.32f*v*v);
        return V3{x,v*width,shoulder(v*width)-.16f*x};
    });
    skin(g,o.face,40,1,[&](float u,float v) {
        return lerp(lip(u,Pi),V3{0,width*u,-.41f},v);
    });
    const auto band=[&](float a,float b,Mat m,int n) {
        skin(g,m,40,n,[&](float u,float v){return lip(u,lerp(a,b,v));});
    };
    band(0,1.48f,o.shield,7);
    band(1.48f,1.64f,trim,1);
    band(1.64f,Pi,seal,6);

    if (o.round || o.middle>0 || skyport::helicopter(craft)) return;
    // Demister and a bank of switches tucked under the outer end of the shield.
    Geo vent=g.local({.085f,.20f,-.0136f},0,-std::atan(.16f));
    vent.box({},{.046f,.093f,.004f},seal);
    for (int i=-2;i<=2;++i)
        vent.box({.007f*i,0,.002f},{.002f,.083f,.002f},frameMetal);
    const float y=lerp(.3f,width,.43f);
    Geo bank=g.local({-.013f,y,shoulder(y)-.094f});
    bezel(bank,.059f,.108f,.014f,.008f,seal,frameMetal);
    fastener(bank,{0,.017f,.043f});
    fastener(bank,{0,-.017f,.043f});
    for (int i=-1;i<=1;++i)
        inlay(bank,{-.0006f,i*.015f,.026f},.010f,.006f,i==0 ? light : keyCap);
    dial(bank.local({0,0,-.009f}),.016f);
    inlay(bank,{-.0005f,0,-.041f},.025f,.002f,legend);
}

// The head-up display in the frame of the eye: a leaning pane whose symbols lie exactly over the world behind them.
struct Pane {
    float half,low,high=.060f; // At the glass.
    static constexpr float Far=.80f,Lean=.22f;
    V3 at(V2 slope) const { // Where the view with this slope to the right and up meets the glass.
        const float x=.9985f*(Far+Lean*low)/(1+Lean*slope.y); // A hair in front of the glass.
        return {x,slope.x*x,slope.y*x};
    }
    V3 rim(float side,float z) const {return {Far-Lean*(z-low),side*half,z};}
};

std::optional<Pane> headUp(Craft craft,const Office& o) {
    switch (craft) {
    case Craft::F15: case Craft::F22: case Craft::A10: return Pane{.112f,o.top-.004f};
    case Craft::F16: return Pane{.106f,o.top+.014f};
    case Craft::Scythe: return Pane{.128f,o.top-.004f,.056f};
    default: return {};
    }
}

void combiner(Geo g,const Pane& pane) {
    const Mat edge{0x759994,.23f,.37f,.09f};
    const auto rim=[&](float s,float z){return pane.rim(s,z);};
    const float notch=.024f;
    const V3 a=rim(-1,pane.low),b=rim(-1,pane.high-notch),e=rim(1,pane.high-notch),f=rim(1,pane.low);
    const V3 in{0,notch,0},c=rim(-1,pane.high)+in,d=rim(1,pane.high)-in;
    g.quad(a,b,e,f,clear(2));
    g.quad(b,c,d,e,clear(2));
    for (const auto& [p,q] : {std::pair{a,b},{b,c},{c,d},{d,e},{e,f}}) g.tube(p,q,.0010f,edge,6,false);
    for (float s : {-1.f,1.f}) {
        const V3 foot=rim(s,pane.low);
        g.cone(foot,rim(s,pane.low+.075f),.009f,.004f,seal,10);
        g.box(foot+Up*.012f,{.038f,.022f,.040f},frameMetal);
    }
    g.box({.745f,0,pane.low+.002f},{.10f,1.7f*pane.half,.026f},seal);
    g.box({.745f,0,pane.low+.016f},{.066f,1.3f*pane.half,.004f},{0x233e41,.14f,.46f});
}

// Speed, height, the ladder of the horizon and where the plane is really going.
void symbols(Geo g,const Pane& pane,const Airfield::Flight& plane,float load) {
    constexpr Mat green=lit(0x00d23c,1.1f);
    const V2 low{-(pane.half-.012f)/Pane::Far,pane.low/Pane::Far+.035f},high{-low.x,pane.high/Pane::Far-.012f};
    const auto stroke=[&](V2 a,V2 b,float side) {
        // Keep what lies on the glass.
        float from=0,to=1;
        const V2 d=b-a;
        for (const auto& [start,run,least,most] : {std::array{a.x,d.x,-side,side},std::array{a.y,d.y,low.y,high.y}}) {
            if (std::abs(run)<1e-6f) {if (start<least || start>most) return; continue;}
            const float in=(least-start)/run,out=(most-start)/run;
            from=std::max(from,std::min(in,out)); to=std::min(to,std::max(in,out));
        }
        if ((to-from)*len(d)<.004f) return;
        const V2 p=a+d*from,q=a+d*to,half=V2{-d.y,d.x}*(.0022f/std::max(1e-5f,len(d)));
        g.quad(pane.at(p-half),pane.at(p+half),pane.at(q+half),pane.at(q-half),green);
    };
    const float line=high.y-.017f; // Of the digits, which the ladder passes between.
    const V2 across=dir(plane.roll),rise{-across.y,across.x};
    for (int angle=-90;angle<=90;angle+=5) {
        const float v=radians(float(angle))-plane.pitch;
        if (std::abs(v)>.5f) continue;
        for (float s : {-1.f,1.f}) {
            const float inner=s*.030f,outer=s*(angle==0 ? .16f : .062f);
            const auto point=[&](float u,float up){return across*u+rise*up;};
            const float side=high.x-(point(outer,v).y>line-.022f ? .092f : .070f);
            stroke(point(inner,v),point(outer,v),side);
            if (angle!=0) stroke(point(outer,v),point(outer,v+(angle>0 ? -.012f : .012f)),side);
        }
    }
    const Frame body=plane.frame();
    const float ahead=std::max(1.f,dot(plane.velocity,body.x));
    if (plane.speed>15) {
        const V2 path{clamp(dot(plane.velocity,body.y)/ahead,low.x+.03f,high.x-.03f),clamp(dot(plane.velocity,body.z)/ahead,low.y+.02f,high.y-.02f)};
        for (int i=0;i<10;++i) stroke(path+dir(i*Tau/10)*.0085f,path+dir((i+1)*Tau/10)*.0085f,high.x);
        for (float s : {-1.f,1.f}) stroke(path+V2{s*.0085f,0},path+V2{s*.022f,0},high.x);
        stroke(path+V2{0,.0085f},path+V2{0,.017f},high.x);
    }
    constexpr V3 right{0,1,0};
    const auto write=[&](V2 p,std::string_view value,float height){g.text(pane.at(p)-V3{.0006f,0,0},right,Up,value,height,green);};
    write({low.x+.034f,line},miles(plane),.0270f);
    const std::string height=std::to_string(std::lround(plane.p.z/MetersPerFoot));
    write({high.x-.008f-.0098f*float(height.size()),line},height,.0270f);
    const long tenths=std::lround(std::abs(load)*10);
    write({low.x+.034f,low.y+.014f},(load<-.05f ? "-" : "")+std::to_string(tenths/10)+"."+std::to_string(tenths%10)+"G",.0210f);
}

// A reflector sight: a ring of light on a small pane.
void gunsight(Geo g,const Office& o) {
    const Pane pane{.050f,std::max(-.105f,o.top+.026f),.046f};
    const V3 a=pane.rim(-1,pane.low),b=pane.rim(-1,pane.high),c=pane.rim(1,pane.high),d=pane.rim(1,pane.low);
    g.quad(a,b,c,d,clear(3));
    for (const auto& [p,q] : {std::pair{a,b},{b,c},{c,d}}) g.tube(p,q,.0016f,frameMetal,6,false);
    g.box({.755f,0,.5f*(pane.low+o.top-.03f)},{.13f,.088f,pane.low+.03f-o.top},seal);
    g.tube({.725f,0,pane.low-.010f},{.725f,0,pane.low+.006f},.030f,frameMetal,20);
    g.tube({.725f,0,pane.low+.006f},{.725f,0,pane.low+.0068f},.024f,glass(0x2b1c10),20);
    g.torus({.687f,0,pane.low-.022f},{1,0,0},.018f,.004f,o.trim,16,6);
    constexpr Mat amber=lit(0xff9c38,1.9f);
    const float level=.0f;
    for (int i=0;i<28;++i) {
        const V2 p=dir(i*Tau/28),q=dir((i+.72f)*Tau/28);
        constexpr float R=.034f,W=.0019f;
        const V2 lift{0,level};
        g.quad(pane.at(p*(R+W)+lift),pane.at(p*(R-W)+lift),pane.at(q*(R-W)+lift),pane.at(q*(R+W)+lift),amber);
    }
    for (int i=0;i<4;++i) {
        const V2 p=dir(i*Tau/4),n{-p.y,p.x};
        g.quad(pane.at(p*.028f+n*.0009f),pane.at(p*.018f+n*.0009f),pane.at(p*.018f-n*.0009f),pane.at(p*.028f-n*.0009f),amber);
    }
    const V2 r{.0016f,0},u{0,.0016f};
    g.quad(pane.at(-r-u),pane.at(u-r),pane.at(r+u),pane.at(r-u),amber);
}

// Along the rail beside the pilot, from 0 at the elbow to 1 at the panel.
V3 railing(const Office& o,float u) {
    const float t=std::max(u,0.f);
    return {.15f+.61f*u,o.width+.014f-.036f*t*t,lerp(o.sill,o.top-o.droop,t)};
}

float shelfHeight(const Office& o) {return std::min(o.sill,o.top-o.droop)-.20f;}

void sidewall(Geo g,const Office& o,bool helicopter) {
    const float width=o.width,end=o.top-o.droop;
    const Mat trim=o.trim,hide=o.wall;
    const auto sill=[&](float u){return railing(o,u);};
    constexpr float Back=-.55f,Floor=-.98f,Aft=-1.15f; // The last one is a station of the sill.
    const float y=width+.018f;
    g.quad({Back,0,Floor},{1.05f,0,Floor},{1.05f,y,Floor},{Back,y,Floor},{0x15181b,.9f});
    g.quad({Back,y,Floor},{.15f,y,Floor},{.15f,y,o.sill},{Back,y,o.sill},hide);
    g.quad({.15f,y,Floor},{1.05f,y,Floor},{1.05f,y,end-.1f},{.15f,y,o.sill},hide);
    g.quad({1.05f,0,Floor},{1.05f,0,1.4f*end-.06f},{1.05f,y,1.4f*end-.06f},{1.05f,y,Floor},seal);
    if (o.bare) {
        // A frame of welded tubes with the skin right behind it.
        const auto low=[&](float u){return V3{.15f+.61f*u,width,-.80f};};
        for (int i=0;i<4;++i) {
            const float a=lerp(Aft,1.f,i/4.f),b=lerp(Aft,1.f,(i+1)/4.f);
            g.tube(sill(a),sill(b),.013f,trim,10,false);
            g.tube(low(a),low(b),.011f,trim,8,false);
            g.tube(i%2 ? sill(a) : low(a),i%2 ? low(b) : sill(b),.010f,trim,8,false);
            g.tube(sill(b),low(b),.010f,trim,8,false);
        }
        return;
    }
    // Recessed seams between padded leather sections. Return the padding under the rail.
    skin(g,seal,16,1,[&](float u,float v){return sill(u)-Up*(.46f*(1-v));});
    for (int i=0;i<5;++i) {
        skin(g,hide,6,5,[&](float u,float v) {
            const V3 p=sill((i+.018f+.964f*u)*.2f);
            const float bulge=.009f*std::sin(Pi*u)+.012f*std::sin(Pi*v);
            return p-V3{0,.004f+bulge,.39f*(1-v)+.036f};
        });
    }
    for (int i=-1;i<10;++i) {
        const V3 a=sill(i<0 ? Aft : i*.1f),b=sill((i+1)*.1f);
        g.beam(a,b,.052f,.046f,frameMetal);
        g.tube(a+Up*.021f,b+Up*.021f,.011f,seal,8,false);
        const V3 piping{0,-.026f,.013f};
        g.tube(a+piping,b+piping,.003f,trim,6,false);
    }
    // A console with switches under each arm.
    const float inner=width-.150f,shelf=shelfHeight(o);
    g.box({.02f,.5f*(inner+width),.5f*(shelf+Floor)},{.92f,width-inner,shelf-Floor},seal);
    if (!helicopter) {
        // Return the padding behind the elbow and enclose the aft end of the rail.
        for (int i=0;i<4;++i) {
            skin(g,hide,6,5,[&](float u,float v) {
                const V3 p=sill(Aft*(1-(i+.018f+.964f*u)*.25f));
                return p-V3{0,.008f+.012f*std::sin(Pi*u)*std::sin(Pi*v),.39f*(1-v)+.036f};
            });
        }
        g.beam(sill(Aft),sill(Aft)+V3{0,0,-.41f},.044f,.055f,frameMetal);
        // Splice the straight seal to the descending front section without an open mitre.
        g.box(sill(0),{.035f,.057f,.051f},o.frame);
        g.ellipsoid(sill(0)+Up*.020f,{.024f,.013f,.013f},seal,10,6);
        for (float u : {-.95f,-.38f,0.f,.37f,.77f}) {
            const V3 at=sill(u)-V3{0,.024f,.008f};
            g.tube(at,at-V3{0,.007f,0},.005f,alloy,8);
        }
        // The latch is bolted to the rail. Its grip hangs below the sight line.
        Geo latch=g.local({-.185f,width-.025f,o.sill-.045f});
        latch.box({},{.105f,.035f,.079f},o.frame);
        latch.tube({},{0,-.031f,0},.023f,alloy,16);
        latch.beam({0,-.028f,0},{.108f,-.034f,-.020f},.014f,.017f,o.trim);
        latch.tube({.05f,-.031f,-.009f},{.118f,-.035f,-.022f},.012f,seal,10);
        latch.tube({0,-.031f,0},{0,-.035f,0},.009f,keyCap,8);
        return;
    }
    for (int row=0;row<7;++row) for (int col=0;col<3;++col)
        g.box({-.32f+.085f*row,inner+.032f+.036f*col,shelf+.004f},{.040f,.018f,.012f},(row*3+col)%5==0 ? trim : keyCap);
}

V3 sideStickPivot(const Office& o) {
    return {.47f,o.middle>0 ? -std::min(.38f,o.width-o.middle-.08f) : o.width-.075f,-.345f};
}

// A removable switch panel. The same mounting pattern takes toggles or lit pushbuttons.
void switchPanel(Geo g,const Office& o,std::string_view label,bool toggles) {
    bezel(g,.196f,.098f,.024f,.008f,frameMetal,seal);
    for (float s : {-1.f,1.f}) {
        for (float t : {-1.f,1.f}) fastener(g,{0,s*.088f,t*.039f});
        inlay(g,{-.0006f,s*.057f,.035f},.044f,.0015f,legend);
    }
    g.text({-.001f,0,.035f},{0,1,0},Up,label,.011f,legend);
    dial(g.local({0,-.060f,-.006f}),.018f);
    for (int i=0;i<3;++i) {
        Geo key=g.local({0,-.014f+.038f*i,-.012f});
        inlay(key,{-.0006f,0,.028f},.022f,.004f,i==0 ? o.light : keyCap);
        if (toggles) {
            key.tube({},{-.007f,0,0},.011f,alloy,8);
            key.tube({-.007f,0,0},{-.024f,0,i==1 ? -.009f : .009f},.0035f,legend,8);
        } else {
            key.box({-.003f,0,0},{.007f,.032f,.036f},well);
            key.box({-.008f,0,0},{.006f,.026f,.030f},keyCap);
            inlay(key,{-.0115f,0,.004f},.014f,.003f,i==2 ? o.light : legend);
        }
    }
}

void consoles(Geo eye,Geo middle,Craft craft,const Office& o) {
    const auto& type=skyport::airframe(craft);
    const bool vintage=type.engine==skyport::Engine::Piston || craft==Craft::SR71 || craft==Craft::Hercules || craft==Craft::Concorde;
    const float shelf=shelfHeight(o);
    for (float s : {-1.f,1.f}) {
        const float y=s*(o.width-.078f);
        if (o.bare) {
            // Bolt a small switch box between the longerons of the aerobatic planes.
            middle.box({.228f,s*(o.width-.026f),o.sill-.128f},{.21f,.066f,.112f},seal);
            switchPanel(middle.local({.228f,s*(o.width-.061f),o.sill-.125f},s*Pi*.5f,-.23f),o,s<0 ? "POWER" : "RADIO",true);
            continue;
        }
        // Cant the legends and switches towards the pilot. Back the inclined plate all the way to the wall.
        Geo bank=middle.local({.127f,s*(o.width-.062f),o.sill-.122f},s*Pi*.5f,-.38f);
        bank.box({.05f,0,0},{.078f,.19f,.092f},seal);
        switchPanel(bank,o,s<0 ? "LIGHTS" : "AUDIO",vintage || s<0);
        Geo deck=middle.local({0,y,shelf});
        deck.box({.048f,0,.006f},{.85f,.142f,.012f},o.face);
        if (o.power==Power::Collective && s<0) {
            // The lift lever travels through the inboard edge of the left console.
            deck.box({.204f,.060f,.014f},{.258f,.034f,.006f},well);
            for (float t : {-1.f,1.f})
                deck.box({.204f,.060f+.019f*t,.018f},{.258f,.005f,.012f},alloy);
        } else {
            const bool electric=type.engine==skyport::Engine::Ion || type.engine==skyport::Engine::Electric;
            switchPanel(deck.local({.17f,0,.032f},s*Pi*.5f,-Pi*.5f),o,s>0 ? "NAV" : electric ? "POWER" : "FUEL",vintage);
        }
        // Padded elbow rest, edge binding and rear breaker panel.
        deck.box({-.066f,0,.026f},{.21f,.112f,.028f},seal);
        deck.ellipsoid({-.066f,0,.039f},{.114f,.055f,.021f},o.shield,20,8);
        for (float t : {-1.f,1.f})
            deck.tube({-.365f,t*.067f,.014f},{.47f,t*.067f,.014f},.003f,o.trim,6);
        for (int i=0;i<4;++i) for (float t : {-1.f,1.f}) {
            const V3 p{-.342f+i*.043f,t*.027f,.012f};
            deck.tube(p,p+Up*.009f,.014f,frameMetal,8);
            deck.tube(p+Up*.009f,p+Up*.017f,.009f,seal,8);
        }
    }
    if (o.grip==Grip::Stick || o.grip==Grip::Ring) {
        const V3 pivot{.525f,0,o.root};
        eye.tube({.525f,0,-.98f},pivot,.069f,frameMetal,16);
        eye.cone(pivot,pivot+Up*.027f,.060f,.047f,seal,16);
        eye.torus(pivot+Up*.005f,Up,.061f,.003f,alloy,18,5);
    } else if (o.grip==Grip::Side) {
        // The first fold sits on the console. The last encloses the pivot at full stick travel.
        const V3 pivot=sideStickPivot(o);
        Geo stick=eye.local(pivot);
        const float rise=pivot.z-shelf;
        // The captain of a wide cabin has an inboard armrest clear of the outer wall.
        const float depth=o.middle>0 ? shelf+.98f : .20f;
        stick.box({0,0,-rise-.5f*depth},{.164f,.119f,depth},seal);
        stick.box({0,0,-rise+.012f},{.164f,.122f,.024f},o.face);
        stick.tube({0,0,-rise+.024f},{0,0,-rise+.030f},.052f,alloy,20);
        for (int i=0;i<4;++i) {
            const float z=lerp(-rise+.030f,0.f,i*.25f),next=lerp(-rise+.030f,0.f,(i+1)*.25f);
            const float r=.043f-.006f*i;
            stick.cone(Up*z,Up*((z+next)*.5f),r,r+.004f,seal,20,false);
            stick.cone(Up*((z+next)*.5f),Up*next,r+.004f,r-.006f,seal,20,i==3);
        }
        stick.ellipsoid({}, {.019f,.019f,.011f},seal,16,6);
        for (float s : {-1.f,1.f}) for (float t : {-1.f,1.f})
            fastener(stick.local({0,0,-rise+.024f},0,-Pi*.5f),{0,t*.046f,s*.067f});
    }
    if (o.power==Power::Pedestal) {
        // Separate gates on the common throttle quadrant. The radio panels sit aft of the lever travel.
        middle.box({.40f,0,-.73f},{.62f,.30f,.52f},o.face);
        for (int i=0;i<2;++i)
            switchPanel(middle.local({.172f+.126f*i,0,-.447f},0,-Pi*.5f),o,i ? "COMM" : "NAV",vintage);
        Geo quadrant=middle.local({.55f,0,-.47f});
        quadrant.box({0,0,.012f},{.184f,.238f,.024f},frameMetal);
        for (int i=0;i<o.levers;++i) {
            const float y=(i-.5f*(o.levers-1))*.050f;
            quadrant.box({0,y,.025f},{.131f,.025f,.004f},well);
            for (float s : {-1.f,1.f})
                quadrant.box({0,y+.016f*s,.028f},{.134f,.004f,.009f},alloy);
        }
        for (float s : {-1.f,1.f}) {
            middle.tube({.10f,.139f*s,-.467f},{.69f,.139f*s,-.467f},.006f,o.trim,8);
            for (int i=-3;i<=3;++i)
                quadrant.box({.018f*i,s*.105f,.025f},{.003f,.012f,.003f},i==3 ? o.light : legend);
        }
    } else if (o.power==Power::Overhead) {
        middle.box({.60f,0,.49f},{.20f,.19f,.14f},o.face);
        for (float s : {-1.f,1.f}) {
            middle.box({.60f,s*.031f,.419f},{.118f,.025f,.004f},well);
            middle.tube({.51f,s*.082f,.416f},{.69f,s*.082f,.416f},.006f,alloy,8);
        }
    } else if (o.power==Power::Console) {
        // The lever pivots are under the slotted quadrant. The marks span idle to full power.
        Geo gate=eye.local({.46f,-(o.width-.085f),-.37f});
        gate.box({0,0,-.127f},{.242f,.131f,.226f},seal);
        if (o.bare) gate.beam({0,0,-.217f},{-.12f,-.082f,-.43f},.034f,.040f,o.trim);
        gate.box({0,0,-.010f},{.238f,.128f,.020f},o.face);
        for (int i=0;i<o.levers;++i) {
            const float y=(i-.5f*(o.levers-1))*.036f;
            gate.box({.004f,y,.001f},{.096f,.022f,.003f},well);
            for (float s : {-1.f,1.f})
                gate.box({.004f,y+s*.013f,.003f},{.098f,.003f,.006f},alloy);
        }
        for (int i=-4;i<=4;++i)
            gate.box({.004f+i*.01f,.048f,.0006f},{.002f,i%4 ? .009f : .016f,.001f},i==4 ? o.light : legend);
        for (float s : {-1.f,1.f}) {
            Geo plate=gate.local({.082f*s,0,.001f},0,-Pi*.5f);
            dial(plate,.015f);
            for (float t : {-1.f,1.f}) fastener(plate,{0,t*.048f,.022f*s});
        }
    }
}

// The seat of the pilot and the wall behind it.
void seat(Geo g,Craft craft,const Office& o,bool occupied=true) {
    const Mat cloth{0x2c332c,.9f};
    if (!skyport::helicopter(craft)) {
        const bool cabin=o.middle>0;
        const Mat cushion=cabin || o.bare ? o.wall : cloth;
        airwork::chair(g.local({0,0,-.75f}),.44f,cushion,frameMetal,0);
        g.beam({-.30f,0,-.69f},{-.452f,0,.063f},.32f,.042f,seal);
        // Shoulder webbing, adjuster buckles and the lap belt lie on the cushions.
        const Mat belt=o.bare ? Mat{0xa82e20,.86f} : cabin ? padding : Mat{0x726f54,.86f};
        for (float s : {-1.f,1.f}) {
            const V3 shoulder{-.286f,s*.095f,-.052f},hip{-.159f,s*.132f,-.666f};
            g.beam({-.414f,s*.095f,-.056f},shoulder,.045f,.007f,belt);
            g.beam(shoulder,hip,.045f,.008f,belt);
            Geo slide=g.local(lerp(shoulder,hip,.32f),0,.20f);
            slide.box({},{.013f,.056f,.037f},alloy);
            slide.box({.008f,0,0},{.006f,.042f,.019f},belt);
            if (!occupied) g.beam(hip,{.076f,s*.022f,-.664f},.046f,.008f,belt);
            g.beam({-.47f,s*.17f,-.62f},{-.47f,s*.17f,-.074f},.027f,.04f,frameMetal);
            const V3 heel{.748f,s*.122f,-.965f},toe{.802f,s*.122f,-.832f};
            g.beam(heel,toe,.102f,.015f,frameMetal);
            g.beam(toe,{.915f,toe.y,-.98f},.023f,.025f,seal);
            for (int i=1;i<5;++i) {
                const V3 step=lerp(heel,toe,.2f*i)-V3{.009f,0,0};
                g.tube(step-V3{0,.048f,0},step+V3{0,.048f,0},.004f,alloy,6);
            }
        }
        if (occupied) return;
        g.tube({.075f,0,-.675f},{.075f,0,-.65f},.037f,alloy,16);
        g.tube({.075f,0,-.65f},{.075f,0,-.646f},.029f,seal,16);
        g.box({.075f,0,-.643f},{.015f,.041f,.009f},{0x9e3026,.6f});
        return;
    }
    g.box({-.02f,0,-.76f},{.50f,.46f,.14f},cloth);
    g.box({-.34f,0,-.44f},{.13f,.46f,.70f},cloth);
    g.box({-.36f,0,-.02f},{.10f,.27f,.20f},seal);
    for (float s : {-1.f,1.f}) g.beam({-.27f,s*.10f,-.06f},{-.10f,s*.10f,-.66f},.045f,.008f,Mat{0x6a6650,.8f});
}

// The right half of a canopy bow that stands on the rails, with the posts of a flat windscreen ahead of it.
void canopyBow(Geo g,Craft craft,const Office& o) {
    const V3 foot=railing(o,.66f)-Up*.035f;
    const auto arch=[&](float u,float inset) {
        const float a=.5f*Pi*u;
        return V3{lerp(o.bow.x,foot.x,u*u),(foot.y-inset)*std::sin(a),foot.z+(o.bow.y-foot.z-inset)*std::cos(a)};
    };
    constexpr float Wide=.017f;
    skin(g,o.frame,30,1,[&](float u,float v){return arch(u,v*Wide);});
    skin(g,o.frame,30,1,[&](float u,float v){return arch(u,Wide)+V3{.026f*v,0,0};});
    if (craft==Craft::Scythe) skin(g,o.trim,30,1,[&](float u,float v){return arch(u,Wide*(.4f+.3f*v))-V3{.0007f,0,0};});
    const bool flat=craft==Craft::Mustang || craft==Craft::Corsair || craft==Craft::Shrike || craft==Craft::A10;
    if (flat) g.beam({1.05f,craft==Craft::A10 ? .235f : .21f,craft==Craft::A10 ? -.34f : o.top-(craft==Craft::Shrike ? .16f : .05f)},arch(.40f,.5f*Wide)+V3{.012f,0,0},.020f,.013f,o.frame);
}

// Half of the wraparound windscreen. The header rolls into a padded
// headliner, with a narrow painted return just outside the rubber seal.
void helicopterWindows(Geo g,Craft craft,const Office& o) {
    const auto kind=skyport::airframe(craft).kind;
    const bool heavy=kind==skyport::Kind::Heavy;
    const auto rim=[&](float t) {
        const float bend=heavy ? smooth(.65f,1,t) : t*t;
        return V3{.80f-.255f*bend,o.width*t,o.brow-.044f*bend};
    };
    skin(g,o.wall,24,5,[&](float u,float v) {
        const V3 front=rim(u);
        return V3{lerp(front.x,-.55f,v),front.y,front.z+.02f+.075f*smooth(0,.45f,v)};
    },true);
    skin(g,o.frame,24,6,[&](float u,float v) {
        return rim(u)+V3{.031f*std::cos(Pi*v),0,.026f*(1-std::sin(Pi*v))};
    },true);
    skin(g,o.trim,24,1,[&](float u,float v) {
        return rim(u)+V3{.028f,0,.01f-.022f*v};
    });
    for (int i=0;i<16;++i) {
        const V3 a=rim(i/16.f),b=rim((i+1)/16.f);
        g.tube(a,b,.009f,seal,8,false);
    }
    const V3 corner=rim(1),foot=railing(o,1);
    g.beam(foot,corner,heavy ? .065f : .043f,.049f,o.frame);
    g.beam(corner,{-.55f,o.width,corner.z+.09f},.052f,.063f,o.wall);
    g.beam({-.29f,o.width,o.sill},{-.32f,o.width,corner.z+.09f},.06f,.074f,o.frame);
    g.box({-.43f,o.width,.035f},{.25f,.044f,.81f},o.wall);
    for (float x : {-.024f,.024f}) {
        const V3 edge{x,-.012f,0};
        g.tube(foot+edge,corner+edge,.008f,seal,8);
    }
    // A grip on the door pillar and two clamps on the inboard face.
    const V3 low=lerp(foot,corner,.41f),high=lerp(foot,corner,.71f);
    const V3 reach{-.046f,-.035f,0};
    for (V3 end : {low,high}) {
        g.tube(end,end+reach,.009f,alloy,8);
        g.tube(end+reach,end+reach*1.12f,.013f,o.trim,10);
    }
    g.tube(low+reach,high+reach,.010f,seal,10);
    if (heavy || kind==skyport::Kind::Rescue) {
        g.beam({.27f,o.width,o.sill},{.195f,o.width,corner.z+.05f},.034f,.037f,o.frame);
    }
    // Mirrored banks of guarded overhead switches behind the header.
    Geo bank=g.local({.634f,.077f,o.brow+.007f},0,radians(34));
    bezel(bank,.145f,.104f,.064f,.009f,o.face,seal);
    for (int i=0;i<5;++i) {
        const float y=(i-2)*.026f;
        bank.box({-.003f,y,-.018f},{.008f,.019f,.033f},seal);
        bank.box({-.008f,y,-.016f},{.006f,.015f,.021f},i==4 ? Mat{0xb83220,.51f} : keyCap);
        inlay(bank,{-.0115f,y,-.012f},.009f,.003f,i%3==0 ? o.light : legend);
        inlay(bank,{-.0006f,y,.018f},.016f,.003f,legend);
    }
    for (float y : {-.067f,.067f}) fastener(bank,{0,y,.04f});
}

// The deck rolls in towards the back of the seat. Keep the bow behind the wing sight line.
void aftDeck(Geo g,Craft craft,const Office& o) {
    const float width=o.width+.014f,level=o.sill+.04f;
    const bool framed=o.bow.x>0 || craft==Craft::F16;
    const float narrow=framed ? .76f : .58f;
    const auto deck=[&](float u,float v) {
        return V3{-.54f-.41f*u,width*lerp(1.f,narrow,u)*v,level-.028f*v*v-.042f*u};
    };
    skin(g,o.shield,5,10,deck,true);
    for (int i=0;i<6;++i) {
        const float a=i/6.f,b=(i+1)/6.f;
        g.tube(deck(a,1),deck(b,1),.021f,o.frame,8,false);
        g.beam(deck(a,1)+Up*.014f,deck(b,1)+Up*.014f,.009f,.008f,o.trim);
    }
    // A flush access hatch with louvres underneath the canopy hinge.
    Geo hatch=g.local({-.706f,.126f,level-.017f},0,.102f);
    hatch.box({},{.246f,.161f,.012f},frameMetal);
    for (int i=0;i<7;++i) hatch.box({(i-3)*.026f,0,.007f},{.012f,.106f,.004f},seal);
    if (!framed) return; // A one-piece bubble has no crossing member.
    const auto hoop=[&](float t) {
        const V3 foot=deck(1,1);
        const float a=t*.5f*Pi;
        return V3{foot.x+.12f*std::cos(a),foot.y*std::sin(a),lerp(foot.z,.25f,std::cos(a))};
    };
    for (int i=0;i<18;++i) {
        const V3 a=hoop(i/18.f),b=hoop((i+1)/18.f);
        g.tube(a,b,.014f,o.frame,10,false);
        g.tube(a+V3{.012f,0,0},b+V3{.012f,0,0},.005f,seal,8,false);
    }
}

// The right half of the windows of a cabin, including the overhead lining and window seals.
void windowFrames(Geo g,Craft craft,const Office& o) {
    if (skyport::helicopter(craft)) return helicopterWindows(g,craft,o);
    const float brow=o.brow,width=o.width+.02f;
    const Mat metal=o.frame;
    const auto front=[&](float y) {return .90f-.26f*smooth(.4f*width,width,y);}; // The windscreen wraps around toward the sides.
    skin(g,metal,12,1,[&](float u,float v) {
        const float y=u*width;
        return V3{front(y)-.10f-.01f*v,y,brow+.05f*v};
    });
    skin(g,metal,12,1,[&](float u,float v) {
        const float y=u*width;
        return V3{front(y)-.10f+.05f*(1-v),y,brow+.035f*(1-v)};
    });
    // Leave eyebrow windows beside the centre spine, with a curved padded return above the side glass.
    const auto liner=[&](float u,float v) {
        return V3{lerp(-.55f,.49f-.14f*v*v,u),width*v,brow+.124f-.084f*v*v*v};
    };
    skin(g,o.wall,4,18,liner,true);
    for (int i=0;i<12;++i) {
        const V3 a=liner(1,i/12.f),b=liner(1,(i+1)/12.f);
        g.tube(a,b,.016f,metal,8,false);
        g.tube(a-Up*.013f,b-Up*.013f,.006f,seal,8,false);
    }
    g.beam(liner(0,.75f),liner(1,.75f),.022f,.014f,metal);
    g.beam({-.30f,width,o.sill},{-.30f,width,brow+.04f},.054f,.055f,metal);
    g.tube({-.277f,width-.018f,o.sill},{-.277f,width-.018f,brow+.03f},.008f,seal,8);
    g.tube({-.29f,width-.016f,brow+.008f},{.56f,width-.016f,brow+.008f},.008f,seal,8);
    // Grab handle and its two bosses on the rear doorpost.
    for (float z : {-.015f,.174f}) {
        g.tube({-.32f,width,z},{-.32f,width-.025f,z},.025f,metal,12);
        g.tube({-.32f,width-.025f,z},{-.32f,width-.068f,z},.011f,alloy,10);
    }
    g.tube({-.32f,width-.068f,-.027f},{-.32f,width-.068f,.186f},.014f,seal,12);
    g.beam({front(width)-.08f,width,brow+.03f},{-.32f,width,brow+.03f},.04f,.045f,metal);
    g.quad({-.55f,width,o.sill},{-.30f,width,o.sill},{-.30f,width,brow+.25f},{-.55f,width,brow+.25f},o.wall);
    const auto post=[&](float y,float wide) {
        g.beam({front(y)+.10f,y,o.top-.09f},{front(y)-.075f,y*.97f,brow+.03f},wide,.045f,metal);
    };
    const auto side=[&](float x,float wide){g.beam({x,width,o.sill-.02f},{x-.05f,width,brow+.03f},.04f,wide,metal);};
    switch (craft) {
    case Craft::Hercules:
        for (float y : {.31f,.69f,1.03f}) post(y,.030f);
        // A second row of panes above the first.
        for (int i=0;i<8;++i) {
            const float a=width*i/8,b=width*(i+1)/8;
            g.beam({front(a)-.035f,a,.205f},{front(b)-.035f,b,.205f},.03f,.026f,metal);
        }
        for (float x : {.44f,.14f}) side(x,.034f);
        g.beam({.62f,width,.205f},{-.30f,width,.205f},.03f,.026f,metal);
        break;
    case Craft::Concorde:
        post(.82f,.065f);
        for (float x : {.40f,.10f}) side(x,.060f);
        break;
    case Craft::Jumbo: post(.98f,.055f); side(.26f,.060f); break;
    case Craft::B2: post(.96f,.045f); side(.20f,.050f); break;
    case Craft::Beaver: post(.60f,.026f); side(.22f,.035f); break;
    case Craft::Petrel: post(.68f,.028f); side(.22f,.035f); break;
    case Craft::Solace: post(.70f,.026f); break;
    case Craft::SR71: post(.36f,.020f); side(.12f,.050f); break;
    case Craft::Umbra: post(.33f,.030f); side(.10f,.070f); break;
    default: break;
    }
    // Switches overhead, on a spine between the seats.
    if (o.middle==0) return;
    g.box({.25f,.05f,brow+.062f},{1.12f,.10f,.074f},metal);
    g.box({.14f,.11f,brow+.075f},{.68f,.22f,.114f},o.face);
    g.tube({-.20f,.217f,brow+.018f},{.48f,.217f,brow+.018f},.008f,seal,8);
    Geo vent=g.local({-.115f,.11f,brow+.017f},0,.5f*Pi);
    outlet(vent,.049f,o.trim);
    for (int i=0;i<5;++i) {
        const float y=.038f+.036f*i;
        g.box({-.027f,y,brow+.015f},{.028f,.027f,.012f},seal);
        g.box({-.027f,y,brow+.008f},{.016f,.019f,.003f},i==2 ? o.light : keyCap);
    }
}

// The same sage coveralls and webbing as the crew seen through the canopy.
constexpr Mat flightSuit{0x424e49,.78f},webbing{0x9d936f,.72f},leather{0x303438,.54f,0,.07f};
constexpr V3 flightShoulder(float s) {return {-.048f,.178f*s,-.222f};}

// Only the captain's seat is occupied. Keep the lap, pockets and boots in the fixed mesh.
void seatedPilot(Geo eye,const Office& o) {
    const bool column=o.grip==Grip::Stick || o.grip==Grip::Ring;
    eye.ellipsoid({-.082f,0,-.406f},{.139f,.184f,.265f},flightSuit,16,10);
    eye.ellipsoid({-.024f,0,-.589f},{.15f,.17f,.098f},flightSuit,16,8);
    for (float s : {-1.f,1.f}) {
        eye.ellipsoid(flightShoulder(s),{.080f,.070f,.074f},flightSuit,12,6);
        const V3 hip{.006f,.085f*s,-.594f},knee{.411f,(column ? .148f : .108f)*s,-.540f};
        // The sole follows the sloping tread of the rudder pedal.
        const Frame boot=pose({.730f,.122f*s,-.958f},0,1.185f);
        const V3 ankle=boot.point({.030f,0,.097f});
        const V3 along=unit(knee-hip),across=unit(cross(Up,along));
        Geo leg=eye.local(Frame{hip,along,across,cross(along,across)});
        const float length=len(knee-hip);
        const auto fabric=[&](float u,float angle,float lift) {
            const V2 d=dir(angle);
            const float fold=.005f*std::sin(42*u+1.6f*d.x)*smooth(.52f,.81f,u);
            const float r=lerp(.088f,.061f,u)+fold+lift;
            return V3{length*u,r*d.x,(r+.004f)*d.y};
        };
        skin(leg,flightSuit,14,16,[&](float u,float v){return fabric(u,Tau*v,0);},true);
        // Sewn-on thigh pocket with a zip across the flap.
        skin(leg,Mat{0x515e56,.84f},6,8,[&](float u,float v) {
            const float tuck=std::min({u,v,1-u,1-v});
            return fabric(.34f+.35f*u,.5f*Pi+(v-.5f)*1.34f,lerp(-.002f,.008f,sat(8*tuck)));
        },true);
        skin(leg,padding,1,8,[&](float u,float v){return fabric(.393f+.020f*u,.5f*Pi+(v-.5f),.009f);},true);
        const V3 zip=fabric(.403f,.5f*Pi-.34f*s,.010f);
        leg.box(zip,{.012f,.017f,.006f},alloy);
        leg.beam(zip,zip+V3{.028f,-.008f*s,0},.008f,.003f,webbing);
        eye.ellipsoid(knee,{.066f,.061f,.064f},flightSuit,12,6);
        eye.cone(knee,ankle,.058f,.041f,flightSuit,12,false);
        eye.tube(lerp(knee,ankle,.76f),ankle,.049f,leather,12);
        Geo shoe=eye.local(boot);
        shoe.box({.086f,0,0},{.185f,.094f,.014f},seal);
        shoe.ellipsoid({.075f,0,.059f},{.104f,.053f,.060f},leather,12,6);
        eye.beam({-.050f,.186f*s,-.563f},{.066f,.087f*s,-.494f},.046f,.009f,webbing);
        eye.beam({.066f,.087f*s,-.494f},{.083f,0,-.500f},.046f,.009f,webbing);
    }
    eye.tube({.083f,0,-.506f},{.083f,0,-.490f},.033f,alloy,16);
    eye.tube({.083f,0,-.490f},{.083f,0,-.486f},.026f,seal,16);
    eye.box({.083f,0,-.484f},{.013f,.035f,.006f},{0x9e3026,.6f});
}

// The steering glove closes around local Z. Reflect the pattern once, including its winding.
const Mesh& flightGlove(float s) {
    static thread_local std::array<Mesh,2> gloves;
    Mesh& glove=gloves[s>0];
    if (glove.empty()) {
        steeringGlove({glove});
        if (s<0) {
            for (auto& v : glove.vertices) {v.p.y=-v.p.y; v.n.y=-v.n.y;}
            for (std::size_t i=0;i<glove.indices.size();i+=3) std::swap(glove.indices[i],glove.indices[i+1]);
        }
    }
    return glove;
}

// Gather the sleeve under the gauntlet. Only its frame changes with the controls.
const Mesh& flightSleeve() {
    static const Mesh sleeve=[] {
        Mesh mesh;
        Geo g{mesh};
        skin(g,flightSuit,12,12,[](float u,float v) {
            const V2 d=dir(Tau*v);
            const float fold=.004f*std::sin(35*u+1.7f*d.x)*(1-smooth(.05f,.55f,u));
            const float r=.043f+.013f*std::sin(2.44f*u)+fold;
            return V3{.040f+.246f*u,r*d.x,.94f*r*d.y};
        },true);
        g.cone({-.015f,0,0},{.056f,0,0},.034f,.047f,leather,12);
        g.cone({.003f,0,0},{.030f,0,0},.040f,.045f,seal,12);
        g.tube({.035f,0,0},{.037f,0,0},.0445f,webbing,12,false);
        g.box({.017f,0,.042f},{.023f,.029f,.006f},leather);
        g.tube({.017f,0,.044f},{.017f,0,.046f},.005f,alloy,8);
        return mesh;
    }();
    return sleeve;
}

void flightArm(Geo eye,float s,const Frame& grip) {
    eye.mesh.append(flightGlove(s),eye.frame.compose(grip));
    const V3 wrist=grip.point({-.078f,.030f*s,-.009f}),top=flightShoulder(s);
    // Let the shoulder follow a long reach. Ease the arm span toward .601 m,
    // just short of full extension, while the sleeve stays sewn to the torso.
    const V3 reach=wrist-top;
    const float excess=std::max(0.f,len(reach)-.565f);
    const V3 socket=top+unit(reach)*(excess*excess/(excess+.036f));
    // Tuck the elbow in by the console, swing out around the thigh with a centre stick.
    const float out=lerp(.53f,-.30f,smooth(.08f,.37f,s*wrist.y));
    const V3 elbow=elbowPosition(socket,wrist,{-.10f,s*out,-1},.318f,.286f);
    eye.cone(top,elbow,.067f,.051f,flightSuit,10,false);
    eye.ellipsoid(elbow,{.053f,.053f,.053f},flightSuit,10,5);
    const V3 along=unit(elbow-wrist),across=unit(cross(Up,along));
    const Frame forearm{wrist,(elbow-wrist)/.286f,across,cross(along,across)};
    eye.mesh.append(flightSleeve(),eye.frame.compose(forearm));
}

// Stick or yoke, thrust levers and warning lamps, wherever the pilot's hands have put them.
void controls(Geo eye,const Frame& slope,Craft craft,const Office& o,const Airfield::Flight& plane,const Airfield::Pilot& pilot) {
    const auto& type=skyport::airframe(craft);
    const bool helicopter=skyport::helicopter(craft);
    const float pull=clamp(helicopter ? pilot.stick.y : plane.surfaces.elevator,-1,1);
    const float right=clamp(helicopter ? pilot.stick.x : plane.surfaces.aileron,-1,1),power=sat(plane.power);
    const auto handle=[&](const Frame& mount,float scale) { // A grip standing on its root, with a trigger and a red button.
        Geo g=eye.local(mount);
        g.cone({},{.004f*scale,0,.045f*scale},.019f*scale,.016f*scale,seal,10);
        g.cone({.004f*scale,0,.045f*scale},{-.004f*scale,0,.115f*scale},.016f*scale,.021f*scale,seal,10,false);
        g.ellipsoid({-.004f*scale,0,.115f*scale},{.024f*scale,.022f*scale,.018f*scale},seal,10,6);
        g.tube({-.016f*scale,.008f*scale,.124f*scale},{-.022f*scale,.008f*scale,.134f*scale},.0055f*scale,Mat{0xc42a1c,.4f},8);
        g.box({.022f*scale,0,.088f*scale},{.010f*scale,.008f*scale,.024f*scale},alloy);
        if (!helicopter) {
            const float s=o.power==Power::Pedestal ? -1.f : 1.f;
            const float yaw=o.grip==Grip::Side ? .35f*s : -.44f*s;
            flightArm(eye,s,mount.compose(pose({.003f*scale,0,.042f*scale},yaw)));
        }
    };
    switch (o.grip) {
    case Grip::Stick: case Grip::Ring: {
        const Frame stick=pose({.525f,0,o.root},0,.12f*pull,.15f*right);
        Geo g=eye.local(stick);
        g.tube({},{0,0,.49f},.013f,o.grip==Grip::Ring ? alloy : frameMetal,10,false);
        g.cone({0,0,.02f},{0,0,.12f},.050f,.018f,seal,12);
        if (o.grip==Grip::Ring) {
            g.torus({0,0,.555f},{1,0,0},.056f,.014f,seal,20,8);
            g.box({0,0,.558f},{.016f,.100f,.016f},alloy);
            g.tube({-.012f,-.030f,.562f},{-.020f,-.030f,.562f},.007f,Mat{0xc42a1c,.4f},8);
            flightArm(eye,1,stick.compose(pose({0,.049f,.542f},-.32f)));
        } else handle(stick.compose(pose({0,0,.475f},0)),1);
        break;
    }
    case Grip::Side:
        handle(pose(sideStickPivot(o),0,.16f*pull,.20f*right),1.05f);
        break;
    case Grip::Yoke: {
        const bool wheel=craft==Craft::Wisp;
        for (float seat : {0.f,2*o.middle}) {
            const V3 hub{.560f-.040f*pull,seat,wheel ? -.262f : -.392f};
            eye.tube({hub.x+.10f,seat,hub.z-(wheel ? 0 : .01f)},hub,.017f,seal,12);
            if (!wheel) eye.tube({hub.x+.05f,seat,-.95f},{hub.x+.05f,seat,hub.z},.020f,seal,10,false);
            const Frame yoke=pose(hub,0,0,(wheel ? .95f : .38f)*right);
            Geo g=eye.local(yoke);
            g.box({-.004f,0,0},{.040f,.080f,.050f},seal);
            const float reach=wheel ? .150f : .172f;
            for (float s : {-1.f,1.f}) {
                g.tube({-.004f,s*.03f,0},{-.010f,s*reach,-.006f},.0105f,wheel ? o.trim : seal,10);
                const V3 base{-.010f,s*reach,wheel ? -.054f : -.012f};
                const V3 tip{-.022f,s*(reach+.018f),wheel ? .048f : .090f};
                g.tube(base,tip,.017f,padding,10);
                g.ellipsoid(tip,{.017f,.017f,.011f},o.trim,10,6);
                if (seat==0) {
                    const V3 axis=unit(tip-base),across=unit(cross(axis,{1,0,0}));
                    flightArm(eye,s,yoke.compose({lerp(base,tip,.35f),cross(across,axis),across,axis}));
                }
            }
            if (wheel) {
                g.tube({-.02f,0,.02f},{-.036f,0,.02f},.098f,o.trim,36);
                g.tube({-.036f,0,.02f},{-.0365f,0,.02f},.089f,Mat{0x0b1016,.3f},36);
                Geo face=eye.local(hub+V3{-.038f,0,.026f});
                attitude(face,.054f,plane,lit(o.light.color,1.45f));
                readout(face.local({0,0,-.072f}),.07f,.015f,"MPH",miles(plane),lit(o.light.color,1.45f));
            }
            if (o.middle==0) break;
        }
        break;
    }
    }
    const auto lever=[&](V3 foot,V3 knob,Mat m,float r) {
        eye.beam(foot,knob,.007f,.018f,alloy);
        eye.ellipsoid(knob,{r,r*.9f,r},m,10,6);
    };
    for (int i=0;i<o.levers;++i) {
        const float at=i-.5f*(o.levers-1);
        switch (o.power) {
        case Power::Console: {
            const float offset=at*.036f;
            const V3 center{.405f+.13f*power,-(o.width-.085f),-.245f};
            const V3 knob=center+V3{0,offset,0},foot{.46f,knob.y,-.44f};
            if (type.engine==skyport::Engine::Piston) lever(foot,knob,i==0 && o.bare ? o.trim : seal,.0175f);
            else {
                eye.beam(foot,knob,.010f,.020f,alloy);
                const V3 half{0,o.levers==1 ? .045f : .017f,0};
                eye.tube(knob-half,knob+half,.019f,seal,12);
            }
            if (i==0 && o.grip!=Grip::Yoke) flightArm(eye,-1,pose(center-V3{0,.013f,0},0,0,.5f*Pi));
            break;
        }
        case Power::Pedestal: {
            const float y=o.middle+at*.050f;
            const V3 knob{.49f+.095f*power,y,-.352f};
            eye.beam({.56f,y,-.50f},knob,.010f,.022f,alloy);
            eye.box(knob,{.030f,.043f,.026f},craft==Craft::Solace || craft==Craft::Cumulus ? o.trim : keyCap);
            // The captain reaches across the nearest pair of thrust levers.
            if (i==0 && o.grip!=Grip::Yoke) flightArm(eye,1,pose(knob+V3{0,.038f,0},0,0,-.5f*Pi));
            break;
        }
        case Power::Panel: { // Throttle, propeller and mixture.
            const float y=o.middle+at*.060f;
            const V3 foot{.70f,y,o.top+.004f};
            lever(foot,foot+V3{-.135f+(i==0 ? .095f*power : .07f),0,.036f},Mat{i==0 ? 0x17191cu : i==1 ? 0x2358a6u : 0xb4261au,.4f},.0165f);
            break;
        }
        case Power::Overhead: {
            const float y=o.middle+at*.062f;
            lever({.60f,y,.43f},{.55f+.11f*power,y,.285f},o.trim,.019f);
            break;
        }
        case Power::Collective: {
            const float lift=helicopter ? .5f*(1+pilot.throttle-pilot.brake) : power;
            const V3 foot{.02f,o.middle-(o.width-.13f),-.62f},knob{.47f,foot.y+.02f,-.315f+.10f*lift};
            eye.tube(foot,knob,.014f,frameMetal,10,false);
            eye.tube(lerp(foot,knob,.80f),knob,.020f,seal,12);
            eye.box(knob+V3{.012f,0,.006f},{.045f,.05f,.035f},keyCap);
            if (!helicopter) {
                const V3 axis=unit(knob-foot),forward=unit(cross(axis,Up));
                flightArm(eye,-1,{knob-axis*.070f,forward,cross(axis,forward),axis});
            }
            break;
        }
        }
    }
    // The gear and the two ways to lose the wing, in the corner of the eye.
    Geo panel=eye.local(slope);
    const auto lamp=[&](float y,std::string_view word,RGB color,bool on) {
        Geo g=panel.local({-.004f,y,shoulder(craft,o,std::abs(y-o.middle))+.0125f});
        g.box({.010f,0,-.002f},{.024f,.056f,.021f},seal);
        inlay(g,{-.0025f,0,0},.050f,.016f,on ? lit(color,1.9f) : well);
        g.text({-.0032f,0,0},{0,1,0},Up,word,.0135f,on ? Mat{0x05080a,.8f} : Mat{0x88949c,.6f,0,.16f});
    };
    if (helicopter) {
        lamp(-.15f,"GND",0x70dbff,pilot.grounded);
        lamp(.128f,"HOV",0x43f58a,!pilot.grounded && plane.speed<.75f && plane.damage<1);
        lamp(.190f,"ENG",plane.damage>=1 ? 0xff3b26 : 0xffa526,plane.damage>0);
        return;
    }
    const bool moving=plane.stow>.02f && plane.stow<.98f;
    lamp(-.150f,"GEAR",moving ? 0xffa526 : 0x43f58a,plane.stow<.98f);
    lamp(.128f,"STALL",0xff3b26,pilot.stall);
    lamp(.190f,"SPEED",0xffa526,plane.speed>1.01f*type.top);
}

// What the pilot sees of the own plane: the nose, the wings and, from inside, the frames of the canopy. The glass goes. Some
// hulls run closed over the seat with the panes laid on, so there only the skin that looks toward the eye stays.
void ownPlane(Mesh& out,Craft craft,int livery) {
    const Office o=office(craft);
    const bool closed=craft==Craft::Jumbo || craft==Craft::Concorde || craft==Craft::Hercules || craft==Craft::Cumulus;
    const Mesh hull=aircraft(craft,livery,1).body;
    const float tipStart=.93f*wingTip(craft).y;
    const V3 eye=pilotEye(craft);
    // Backs of the skin would be black, so they become a lining that faces the pilot, darker below his eye. Over the drooping
    // nose the eye would be below the skin, so that keeps its paint and its light. One choice a triangle: the host refuses a
    // mesh with a triangle of two surfaces.
    enum class Face {Outer,Turned,Lower,Upper};
    const auto lined=[&](Vertex v,Face face) {
        if (face>=Face::Lower) {
            v.n=-v.n;
            v.mat=face==Face::Lower ? o.shield : o.frame;
        }
        return v;
    };
    std::array<std::vector<std::uint32_t>,4> kept;
    for (auto& side : kept) side.assign(hull.vertices.size(),~0u);
    const auto keep=[&](std::uint32_t i,Face face) {
        std::uint32_t& at=kept[std::size_t(face)][i];
        if (at==~0u) {
            at=std::uint32_t(out.vertices.size());
            out.vertices.push_back(lined(hull.vertices[i],face));
        }
        return at;
    };
    const auto triangle=[&](std::uint32_t a,std::uint32_t b,std::uint32_t c,Face face) {
        if (face!=Face::Outer) std::swap(b,c);
        out.indices.insert(out.indices.end(),{a,b,c});
    };
    // The windscreen of these stands on an open rim, through which the pilot would look into the nose.
    const bool open=craft==Craft::Extra || craft==Craft::Jester;
    // The cockpit brings its own roof or bow, thinner than the real one, because the pilot has to see where he goes. So every
    // separate piece around his head goes as a whole, or its foot would be left standing.
    const float reach=std::max(.8f,o.width+.25f);
    const bool roofed=o.brow>0 || o.bow.x>0;
    const float front=closed ? 1.5f : craft==Craft::Beaver ? 1.05f : 2.6f; // Where the nose begins.
    std::vector<std::uint32_t> piece(hull.vertices.size());
    std::iota(piece.begin(),piece.end(),0u);
    const auto root=[&](std::uint32_t i) {
        while (piece[i]!=i) i=piece[i]=piece[piece[i]];
        return i;
    };
    for (std::size_t i=0;i<hull.indices.size();i+=3)
        for (std::size_t j=1;j<3;++j) piece[root(hull.indices[i+j])]=root(hull.indices[i]);
    // A wing panel or lift strut can start beside the seat. Preserve its inboard end with the rest of
    // the piece, even when the triangles at the attachment would fall inside the cut under the panel.
    std::vector<char> frame(hull.vertices.size(),roofed),outboard(hull.vertices.size(),true);
    std::vector<float> highest(hull.vertices.size(),-9),span(hull.vertices.size());
    for (std::uint32_t i=0;i<hull.vertices.size();++i) {
        const V3 at=hull.vertices[i].p-eye;
        const float across=std::abs(at.y-o.middle);
        const std::uint32_t whole=root(i);
        if (at.x<-2.6f || at.x>front+.6f || across>reach+.6f || at.z<-.75f) frame[whole]=false;
        highest[whole]=std::max(highest[whole],at.z);
        if (across<o.width-.065f) outboard[whole]=false;
        span[whole]=std::max(span[whole],across);
    }
    for (std::size_t i=0;i<hull.indices.size();i+=3) {
        const std::uint32_t* corner=&hull.indices[i];
        const auto whole=root(corner[0]);
        const bool external=outboard[whole] && span[whole]>reach+.35f;
        if (!external && frame[whole] && highest[whole]>=-.12f) continue;
        std::array<V3,3> p;
        for (std::size_t j=0;j<3;++j) p[j]=hull.vertices[corner[j]].p-eye;
        const Surface surface=hull.vertices[corner[0]].mat.surface;
        // Keep the coloured lenses at the tips, never the opaque exterior windscreen.
        if (surface==Surface::Pane || (surface==Surface::Glass && std::abs(p[0].y-o.middle)<tipStart)) continue;
        const bool nose=open && std::min({p[0].x,p[1].x,p[2].x})>.6f && std::max({p[0].z,p[1].z,p[2].z})<.1f;
        const V3 mid=(p[0]+p[1]+p[2])/3;
        // Farther out one looks at closed bodies, whose backs stay hidden, but along the nose from inside.
        const bool far=std::min({len2(p[0]),len2(p[1]),len2(p[2])})>9 && (mid.x<0 || std::abs(mid.y-o.middle)>1);
        const bool inside=dot(cross(p[1]-p[0],p[2]-p[0]),p[0])>=0;
        if (external) {
            if (!inside) triangle(keep(corner[0],Face::Outer),keep(corner[1],Face::Outer),keep(corner[2],Face::Outer),Face::Outer);
            continue;
        }
        if ((closed || nose || far) && inside) continue;
        // A nose that droops from the windscreen shows only as far as one sees it from above, and of these that is a sliver.
        if ((craft==Craft::Umbra || craft==Craft::Solace || craft==Craft::B2) && mid.x>.45f && std::abs(mid.y-o.middle)<1.3f) continue;
        if (inside && o.brow>0 && craft!=Craft::Beaver && mid.x>.45f) continue;
        if (std::abs(mid.y-o.middle)<o.width-.06f && mid.x>-1.4f && mid.x<.45f && mid.z<(mid.x<0 ? 0 : o.sill+.06f)) continue;
        const bool low=std::max({p[0].z,p[1].z,p[2].z})<-.05f;
        const bool aside=std::min({p[0].y,p[1].y,p[2].y})>o.middle+reach || std::max({p[0].y,p[1].y,p[2].y})<o.middle-reach;
        const float top=std::max({p[0].z,p[1].z,p[2].z});
        const bool wing=craft==Craft::Beaver && std::max({std::abs(p[0].y-o.middle),std::abs(p[1].y-o.middle),std::abs(p[2].y-o.middle)})>reach+.6f;
        if (roofed && std::min({p[0].x,p[1].x,p[2].x})<front && (closed || std::max({p[0].x,p[1].x,p[2].x})>-1.6f) &&
            top>(closed ? -.05f : 0.f) && !aside && !wing) continue;
        const float up=(hull.vertices[corner[0]].n.z+hull.vertices[corner[1]].n.z+hull.vertices[corner[2]].n.z)/3;
        const Face face=!inside ? Face::Outer : mid.x>.9f && up>.2f ? Face::Turned : mid.z<0 ? Face::Lower : Face::Upper;
        // Up to here the cockpit itself fills the space below the sills, and further out behind the panel.
        const float ahead=std::max({p[0].z,p[1].z,p[2].z})<-.40f ? 1.06f : .72f;
        const int behind=(p[0].x<ahead)+(p[1].x<ahead)+(p[2].x<ahead);
        if (!low || aside || !behind || std::max({p[0].x,p[1].x,p[2].x})<-1.5f) {
            triangle(keep(corner[0],face),keep(corner[1],face),keep(corner[2],face),face);
            continue;
        }
        if (behind==3) continue;
        // Cut what reaches in under the panel.
        std::array<std::uint32_t,4> rim{};
        std::size_t count=0;
        for (std::size_t j=0;j<3;++j) {
            const std::size_t k=(j+1)%3;
            if (p[j].x>=ahead) rim[count++]=keep(corner[j],face);
            if ((p[j].x<ahead)==(p[k].x<ahead)) continue;
            const float t=(ahead-p[j].x)/(p[k].x-p[j].x);
            const Vertex &a=hull.vertices[corner[j]],&b=hull.vertices[corner[k]];
            Vertex cut=a;
            cut.p=lerp(a.p,b.p,t); cut.n=lerp(a.n,b.n,t); cut.uv=lerp(a.uv,b.uv,t);
            rim[count++]=std::uint32_t(out.vertices.size());
            out.vertices.push_back(lined(cut,face));
        }
        for (std::size_t j=2;j<count;++j) triangle(rim[0],rim[j-1],rim[j],face);
    }
    // A plain nose in its own paint from the panel to a ridge ahead: where it ends, half its width there and its shoulders.
    struct Nose {float ahead,high,foot,wide,drop; int round;};
    std::optional<Nose> nose;
    if (craft==Craft::Beaver) nose=Nose{1.50f,-.040f,.62f,.62f,.36f,3};
    if (craft==Craft::Umbra) nose=Nose{4.9f,-.54f,.46f,.10f,.10f,1};
    if (craft==Craft::Solace) nose=Nose{3.4f,-.50f,.52f,.34f,.22f,2};
    if (nose) {
        const Vertex* paint=nullptr;
        for (const Vertex& v : hull.vertices)
            if (std::abs(v.p.x-eye.x-nose->ahead)<.45f && v.mat.surface!=Surface::Glass && v.mat.surface!=Surface::Pane && (!paint || v.p.z>paint->p.z)) paint=&v;
        if (paint) skin(Geo{out,pose(eye+V3{0,o.middle,0},0)},paint->mat,20,8,[&](float u,float v) {
            const float side=2*u-1,fall=nose->drop*std::pow(std::abs(side),float(nose->round));
            return V3{lerp(.78f,nose->ahead,v),side*lerp(nose->foot,nose->wide,v),lerp(o.top-.05f-.5f*fall,nose->high-fall,nose->round==3 ? std::sin(.5f*Pi*v) : v)};
        },true);
    }
}

Frame panelSlope(const Office& o) {return pose({.695f,0,o.top},0,-.205f);}

} // namespace

Mesh planeCockpit(Craft craft,int livery) {
    Mesh out;
    if (!skyport::flyable(craft) || skyport::drone(craft)) return out;
    Office o=office(craft);
    if (skyport::helicopter(craft)) o.trim=lacquer(planeColor(craft,livery));
    Geo eye{out,pose(pilotEye(craft),0)},middle=eye.local({0,o.middle,0});
    const Frame slope=panelSlope(o);
    instruments(eye.local(slope),craft,o,nullptr,0);

    Mesh half;
    Geo right{half};
    sidewall(right,o,skyport::helicopter(craft));
    coaming(right.local(slope),craft,o);
    if (o.brow>0) windowFrames(right,craft,o);
    else if (craft!=Craft::Harrow) aftDeck(right,craft,o);
    if (o.bow.x>0) canopyBow(right,craft,o);
    mirrorBody(middle,half);
    if (skyport::helicopter(craft)) {
        if (skyport::airframe(craft).kind==skyport::Kind::Heavy)
            middle.beam({1.04f,0,o.top-.125f},{.8f,0,o.brow},.042f,.05f,o.frame);
    } else if (o.brow>0 && craft!=Craft::Cumulus && craft!=Craft::Umbra) {
        const float wide=craft==Craft::SR71 ? .012f : craft==Craft::Jumbo || craft==Craft::Concorde || craft==Craft::B2 ? .05f : .028f;
        middle.beam({craft==Craft::Beaver ? .75f : 1.f,0,o.top-.09f},{.82f,0,o.brow+.025f},wide,.045f,o.frame);
    }
    const float y=o.width+.02f,wall=o.brow>0 ? o.brow+.25f : o.sill+.04f;
    middle.quad({-.55f,-y,-.98f},{-.55f,y,-.98f},{-.55f,y,wall},{-.55f,-y,wall},o.brow>0 ? o.wall : seal);
    seat(eye,craft,o);
    if (!skyport::helicopter(craft)) seatedPilot(eye,o);
    if (o.middle>0) seat(eye.local({0,2*o.middle,0}),craft,o,false);

    if (const auto pane=headUp(craft,o)) combiner(eye,*pane);
    if (craft==Craft::Mustang || craft==Craft::Corsair || craft==Craft::Shrike) gunsight(eye,o);
    if (!skyport::helicopter(craft)) {
        if (o.brow>0 && o.middle>0) {
            const bool transport=skyport::airframe(craft).kind==skyport::Kind::Big;
            constexpr std::string_view labels[]={"CABIN","PUMPS","START","ICE","ELEC","APU"};
            constexpr std::string_view utility[]={"LIGHTS","PUMP","START","HEAT","ELEC","RADIO"};
            for (float s : {-1.f,1.f}) for (int i=0;i<3;++i) {
                Geo overhead=middle.local({.072f+.142f*i,s*.108f,o.brow+.001f},0,Pi*.5f);
                switchPanel(overhead,o,(transport ? labels : utility)[i+(s>0 ? 3 : 0)],i!=0);
            }
        }
        consoles(eye,middle,craft,o);
        ownPlane(out,craft,livery);
    }
    return out;
}

void planeInstruments(Mesh& mesh,const Airfield::Flight& plane,const Airfield::Pilot& pilot) {
    if (!skyport::flyable(plane.craft) || skyport::drone(plane.craft)) return;
    const Office o=office(plane.craft);
    Geo eye{mesh,pose(pilotEye(plane.craft),0)};
    const Frame slope=panelSlope(o);
    instruments(eye.local(slope),plane.craft,o,&plane,pilot.load);
    controls(eye,slope,plane.craft,o,plane,pilot);
    if (const auto pane=headUp(plane.craft,o)) symbols(eye,*pane,plane,pilot.load);
}

} // namespace night

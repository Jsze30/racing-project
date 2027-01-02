#include "NSCoachwork.h"

namespace night {
namespace {

float rakeAngle(const Spec& s) { return s.electric?.344f:.357f; }

bool upright(const Spec& s) {
    if (s.seatHeight<=0) return s.electric || s.model==Model::GoldWing;
    return s.category=="Sport touring" || s.category=="Adventure" ||
           s.category=="Naked" || s.category=="Cruiser";
}

} // namespace

Frame bikeHeadstock(const Spec& s) {
    if (s.seatHeight>0)
        return pose({.5f*s.wheelbase-.26f,0,s.seatHeight+(upright(s)?.235f:.175f)},0,rakeAngle(s));
    if (s.model==Model::GoldWing) return pose({.510f,0,1.019f},0,rakeAngle(s));
    return pose(s.electric?V3{.525f,0,.975f}:V3{.445f,0,.992f},0,rakeAngle(s));
}

namespace {

constexpr V3 forwardAxis{1,0,0}, rightAxis{0,1,0};
constexpr Mat hide{0x272a31,.55f}, suede{0x16191f,.84f}, screen{0x080f16,.23f};
constexpr Mat satin=steel(0x838993,.41f), gunmetal=steel(0x353b46,.38f);
constexpr Mat machined{0xb5bfca,.24f,.78f,.074f}, graphite{0x454c57,.32f,.54f,.11f};
constexpr Mat dialInk=lit(0xe8f0ed,1.65f), dialRed=lit(0xff5238,2.1f);

RGB cabinTrim(const Spec& s) {
    switch (s.model) {
    case Model::Alba: return 0xb99c76;
    case Model::Vesper: return 0x31a8a0;
    case Model::Halcyon: return 0xbd8256;
    case Model::P1: return 0xff741c;
    case Model::MissionS: return 0xd84743;
    case Model::SVJ: return 0xb4d940;
    case Model::Monarch: return 0xc38a58;
    case Model::Relay: return 0x89deff;
    case Model::Meridian: return 0xe8c18d;
    case Model::Parallax: return 0x9cdfff;
    case Model::Marlin: return 0xffb53d;
    case Model::Aster: return 0x48d6ae;
    case Model::Stingray: return 0xc32738;
    case Model::GoldWing: return 0xcab69a;
    case Model::Chiron: return 0xc8aa83;
    case Model::Jesko: return 0xd0e854;
    case Model::Huayra: return 0xd0ad78;
    case Model::LaFerrari: return 0xffc529;
    case Model::Nevera: return 0x5acbde;
    case Model::Valkyrie: return 0xd4ed42;
    case Model::AMGOne: return 0x29d2c2;
    case Model::McLarenF1: return 0xb43328;
    case Model::Revuelto: return 0xff8b29;
    case Model::FordGT: return 0x528dd1;
    case Model::GT3RS: return 0xe01d34;
    case Model::F40: return 0xdf2821;
    case Model::GTR: return 0xcd2038;
    case Model::LFA: return 0xc5cdd5;
    case Model::H2R: case Model::H2SX: case Model::ZX14: return 0x75c637;
    case Model::M1000RR: case Model::S1000XR: return 0x389ae6;
    case Model::Hayabusa: return 0xd09558;
    case Model::SuperDuke: case Model::SuperAdventure: return 0xff7017;
    case Model::Ego: case Model::Lightning: return 0x38d2e4;
    case Model::Civic: return 0xe44e40;
    case Model::RAV4: return 0xf38b41;
    case Model::Model3: return 0x93b9ed;
    case Model::Vale: return 0x68debe;
    case Model::Alder: return 0xd7d77d;
    case Model::Headland: return 0xe5ba88;
    default: return s.color;
    }
}

bool sportTrim(const Spec& s) {
    return !s.bike && ((s.model>=Model::P1 && s.model<=Model::Stingray) || (s.real && !everyday(s.model)));
}

bool highSeat(const Spec& s) {
    return s.model==Model::RAV4 || s.model==Model::Alder || s.model==Model::Headland;
}

Mat upholstery(const Spec& s) {
    switch (s.model) {
    case Model::Civic: return {0x34373f,.84f};
    case Model::RAV4: return {0x51473e,.57f};
    case Model::Model3: return {0xb6b7b2,.74f};
    case Model::Vale: return {0x977466,.47f};
    case Model::Alder: return {0x42534e,.81f};
    case Model::Headland: return {0x884d30,.52f};
    default: return hide;
    }
}

bool gated(const Spec& s) { return s.model==Model::McLarenF1 || s.model==Model::F40; }
bool fiveDials(const Spec& s) { return s.model==Model::MissionS || s.model==Model::GT3RS; }
bool angular(const Spec& s) { return s.model==Model::SVJ || s.model==Model::Revuelto; }
bool twinDials(const Spec& s) {
    return s.model==Model::GoldWing || s.model==Model::Hayabusa || s.model==Model::ZX14 ||
           s.model==Model::Huayra || s.model==Model::F40;
}

bool shiftLights(const Spec& s) {
    return s.model==Model::P1 || s.model==Model::Peregrine || s.model==Model::LaFerrari || s.model==Model::LFA;
}
bool revRibbon(const Spec& s) { return angular(s) || s.model==Model::Gannet || s.model==Model::FordGT; }
bool loadGauges(const Spec& s) { return s.model==Model::Halcyon || s.model==Model::Parallax; }

bool centerDial(const Spec& s) {
    return s.model==Model::Kite || s.model==Model::Kestrel || shiftLights(s) ||
           s.model==Model::Monarch || s.model==Model::Stingray || s.model==Model::H2R ||
           s.model==Model::GTR || s.model==Model::McLarenF1 || s.model==Model::Chiron;
}

bool racePanel(const Spec& s) {
    if (s.seatHeight>0) return !s.electric && !twinDials(s) && !centerDial(s);
    return s.model==Model::Caldera || s.model==Model::Tern || s.model==Model::Brontide ||
           s.model==Model::Jesko || s.model==Model::Valkyrie || s.model==Model::AMGOne;
}

bool trackWheel(const Spec& s) {
    return s.model==Model::Gannet || s.model==Model::Caldera || s.model==Model::Tern ||
           s.model==Model::Valkyrie || s.model==Model::AMGOne || s.model==Model::FordGT;
}

bool splitPower(const Spec& s) {
    return s.model==Model::Relay || s.model==Model::Meridian || s.model==Model::Marlin ||
           s.model==Model::Nevera || (s.seatHeight>0 && s.electric);
}

Mat cabinThread(const Spec& s) {
    return {sportTrim(s)?cabinTrim(s):mixColor(0x85817a,cabinTrim(s),.38f),.62f,0,sportTrim(s)?.5f:.19f};
}

// The section axis runs from a to b. Its local X points toward the front of the pad.
Frame sectionFrame(V3 a,V3 b,V3 front) {
    V3 z=unit(b-a), y=unit(cross(z,front));
    return {a,cross(y,z),y,z};
}

Geo along(Geo g,V3 a,V3 b,V3 front=forwardAxis) {
    return g.local(sectionFrame(a,b,front));
}

// Ring points progress counterclockwise around the section axis. Share the seam and
// derive normals across sections so the rounded shoulders catch moving light.
template<class Point,class Finish>
void ringSurface(Geo g,int sides,int rows,Point point,Finish finish,bool caps=true,
                 V3 startAxis=Up,V3 endAxis=Up) {
    auto base=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for (int j=0;j<rows;++j) {
        for (int i=0;i<sides;++i) {
            int next=(i+1)%sides;
            V3 around=point(next,j)-point((i+sides-1)%sides,j);
            int above=j==rows-1 ? (caps?j:1) : j+1;
            int below=j==0 ? (caps?0:rows-2) : j-1;
            V3 rise=point(i,above)-point(i,below);
            g.vertex(point(i,j),cross(around,rise),{float(i)/sides,float(j)/(rows-1)},finish(i,j));
            if (j==0) continue;
            auto a=base+(j-1)*sides+i, b=base+(j-1)*sides+next;
            g.face(a,b,b+sides);
            g.face(a,b+sides,a+sides);
        }
    }
    if (!caps) return;
    for (int j : {0,rows-1}) {
        auto start=static_cast<std::uint32_t>(g.mesh.vertices.size());
        for (int i=0;i<sides;++i) {
            V3 p=point(i,j);
            g.vertex(p,j==0 ? -startAxis : endAxis,p.xy(),finish(i,j));
        }
        for (int i=1;i<sides-1;++i)
            g.face(start,start+i+(j==0),start+i+(j!=0));
    }
}

V3 padPoint(std::array<float,4> row,float angle,float square) {
    auto [z,x,depth,width]=row;
    V2 d=dir(angle);
    return {x+depth*d.x*(1+square*d.y*d.y),width*d.y*(1+square*d.x*d.x),z};
}

// Rows hold height, fore/aft displacement, depth radius and width radius.
void padded(Geo g,Mat m,std::initializer_list<std::array<float,4>> rows,
            int sides=12,float square=.24f) {
    auto point=[&](int i,int j) {
        return padPoint(rows.begin()[j],Tau*i/sides,square);
    };
    ringSurface(g,sides,int(rows.size()),point,[m](int,int){return m;});
}

// Face is at the supplied point, oriented toward the driver's eye (-X).
void bezel(Geo g,V3 p,float w,float h,float depth,Mat m,float bevel=.004f,int sides=16) {
    const float a=h*.5f,b=w*.5f;
    padded(g.local(Frame{p,Up,rightAxis,-forwardAxis}),m,
        {{-depth,0,a,b},{-bevel,0,a,b},{0,0,a-bevel,b-bevel}},sides,.46f);
}

void ink(Geo g,V3 p,float w,float h,Mat m) {
    V3 y=rightAxis*(.5f*w), z=Up*(.5f*h);
    g.quad(p-y-z,p-y+z,p+y+z,p+y-z,m);
}

void legend(Geo g,V3 p,std::string_view label,float height,Mat m=dialInk) {
    g.text(p,rightAxis,Up,label,height,m);
}

constexpr Mat digits=lit(0xf1fafc,3.4f), amber=lit(0xffb767,3.1f);
constexpr Mat aqua=lit(0x60e4de,2.9f), unlitSegment{0x304152,.42f,.12f,.38f};

// The face sits behind a dark reveal and a turned lip. Its crown stays
// behind the lettering plane even when the rim stands proud of the ink.
void recessedFace(Geo g,V3 p,float w,float h,Mat face,Mat trim,int sides=24,float square=.46f) {
    const auto center=g.vertex(p,-forwardAxis,{},face);
    for (int i=0;i<sides;++i) {
        const float angle=Tau*i/sides;
        const V2 d=dir(angle);
        const V3 r=padPoint({0,0,.5f*h,.5f*w},angle,square);
        const V3 radial=unit(V3{0,h*d.y*(1+square-3*square*d.x*d.x),
                                 w*d.x*(1+square-3*square*d.y*d.y)});
        const V3 edge=p+V3{0,r.y,r.x};
        auto row=[&](float offset,float depth,V3 normal,Mat m) {
            return g.vertex(edge+radial*offset+forwardAxis*depth,normal,d,m);
        };
        const auto a=row(-.0015f,.0008f,radial*.064f-forwardAxis,face);
        row(-.0012f,-.0014f,-radial,suede);
        row(-.0003f,-.0026f,-radial-forwardAxis,trim);
        row( .0015f,-.0026f,radial*.3f-forwardAxis,trim);
        row( .0025f,-.0015f,radial-forwardAxis,graphite);
        row( .0025f,.010f,radial,gunmetal);
        const auto stride=static_cast<std::uint32_t>(g.mesh.vertices.size())-a;
        const auto b=i+1==sides?center+1:a+stride;
        g.face(center,a,b);
        for (std::uint32_t j=1;j<stride;++j) {
            g.face(a+j-1,a+j,b+j);
            g.face(a+j-1,b+j,b+j-1);
        }
    }
}

constexpr Mat smoked{0x101c26,.23f,.19f,.16f};

bool unfaired(const Spec& s) {
    return s.seatHeight>0 && (s.category=="Naked" || s.category=="Cruiser");
}

// Static glass and live ink share a local coordinate system on each display.
Frame centerScreen(const Spec& s) {
    const V3 deck{s.eye.x,0,s.eye.z};
    switch (s.model) {
    case Model::Civic: return pose(deck+V3{.639f,0,-.243f},.10f,-.24f);
    case Model::RAV4: return pose(deck+V3{.608f,0,-.261f},.12f,-.25f);
    case Model::Model3: return pose(deck+V3{.615f,0,-.279f},.21f,-.26f);
    case Model::Vale: return pose(deck+V3{.637f,0,-.262f},.30f,-.32f);
    case Model::Alder: return pose(deck+V3{.600f,0,-.336f},.11f,-.32f);
    default: return pose(deck+V3{.642f,0,-.267f},.085f,-.26f);
    }
}

Frame clusterMount(const Spec& s) {
    if (s.model==Model::Model3) return centerScreen(s);
    if (everyday(s.model)) {
        const float drop=s.model==Model::Vale?.260f:highSeat(s)?.279f:.270f;
        return pose(s.eye+V3{.684f,0,-drop},0,-.367f);
    }
    if (s.seatHeight>0) {
        // Fit under the screen's curved shoulders while keeping the numbers
        // above the handlebar clamp. The live dials use this same frame.
        const V3 stem=bikeHeadstock(s).origin;
        const auto mount=[&](float reach,float rise,float size=1.f) {
            Frame f=pose(stem+V3{reach,0,rise},0,unfaired(s)?-.49f:-.39f);
            f.x*=size;
            f.y*=size;
            f.z*=size;
            return f;
        };
        switch (s.model) {
        case Model::H2R: return mount(.070f,.042f,.80f);
        case Model::Panigale: return mount(.108f,.041f,.90f);
        case Model::M1000RR: return mount(.096f,.045f,.89f);
        case Model::R1M: return mount(.122f,.038f,.92f);
        case Model::Fireblade: return mount(.125f,.025f,.96f);
        case Model::RSV4: return mount(.152f,.068f,.96f);
        case Model::GSXR: return mount(.085f,.032f,.84f);
        case Model::Hayabusa: return mount(.100f,.042f,.76f);
        case Model::ZX14: return mount(.093f,.038f,.74f);
        case Model::Ego: return mount(.077f,.063f,.78f);
        case Model::Lightning: return mount(.097f,.072f,.88f);
        case Model::H2SX: return mount(.105f,.044f);
        case Model::S1000XR: return mount(.145f,.077f);
        default: return unfaired(s)?mount(.118f,.087f):mount(.180f,.098f);
        }
    }
    if (s.model==Model::GoldWing) return pose({.651f,0,1.104f},0,-.332f);
    if (s.bike) {
        // Fit the live face over the lens in each original instrument pod.
        // The Kite has an open cradle underneath its curved screen.
        const auto face=[](V3 center,float pitch,float depth,float size,float drop=0.f) {
            Frame f=pose(center,0,pitch);
            f.origin-=depth*f.x+drop*f.z;
            f.x*=size;
            f.y*=size;
            f.z*=size;
            return f;
        };
        switch (s.model) {
        case Model::Marlin: return face({.679f,0,1.022f},-.394f,.011f,.86f);
        case Model::Brontide: return face({.684f,0,1.001f},-.35f,.033f,.84f);
        case Model::Aster: return face({.674f,0,1.050f},-.394f,.007f,.85f,.010f);
        case Model::Wraith: return face({.674f,0,1.050f},-.394f,.008f,.93f,.012f);
        default: return face({.594f,0,1.044f},-.394f,0,.90f);
        }
    }
    const float drop=trackWheel(s)?.276f:s.model==Model::Kestrel?.263f:.257f;
    return pose(s.eye+V3{.683f,0,-drop},0,-.365f);
}

Frame dialMount(const Spec& s,bool speedometer=false) {
    if (everyday(s.model))
        return pose({-.012f,(speedometer?1.f:-1.f)*(s.model==Model::Alder?.096f:.104f),0},0);
    if (twinDials(s)) {
        const float offset=s.model==Model::GoldWing?.144f:.129f;
        return pose({-.014f,speedometer?-offset:offset,0},0);
    }
    if (fiveDials(s)) return pose({-.028f,0,0},0);
    return pose(s.bike?V3{-.014f,-.043f,0}:V3{-.016f,0,0},0);
}

float dialRadius(const Spec& s) {
    if (everyday(s.model)) return s.model==Model::RAV4?.052f:.047f;
    if (s.model==Model::GoldWing) return .058f;
    if (s.model==Model::Stingray || twinDials(s)) return .054f;
    return s.bike?.051f:fiveDials(s)?.055f:.059f;
}

int speedScale(const Spec& s) {
    if (everyday(s.model)) return 160;
    return s.model==Model::Chiron?300:s.model==Model::GoldWing?160:s.bike?200:240;
}

V3 dialDirection(float value,const Spec& s,bool speedometer) {
    const float range=speedometer?float(speedScale(s)):1000*std::ceil(s.redline*.001f);
    V2 d=dir(radians(220-260*value/range));
    return {0,d.x,d.y};
}

void instrumentDial(Geo mount,const Spec& s,bool speedometer=false) {
    Geo g=mount.local(dialMount(s,speedometer));
    float radius=dialRadius(s);
    const Mat scale=s.model==Model::Monarch?lit(0xffeac9,1.9f):dialInk;
    const Mat rim=shiftLights(s) || s.model==Model::Monarch?steel(cabinTrim(s)):machined;
    g.tube({.021f,0,0},{.003f,0,0},radius+.005f,gunmetal,48);
    recessedFace(g,{},2*radius,2*radius,smoked,rim,48,0);
    const int ticks=speedometer?speedScale(s)/4:int(std::ceil(s.redline*.001f))*5;
    const int labelStep=(s.model==Model::GoldWing || (!s.bike && !speedometer))?5:10;
    for (int i=0;i<=ticks;++i) {
        const bool major=i%5==0;
        V3 n=dialDirection(i*(speedometer?4.f:200.f),s,speedometer);
        V3 tangent=cross(forwardAxis,n)*(radius*(major?.019f:.008f));
        V3 a=n*(radius*.93f)-forwardAxis*.001f;
        V3 b=a-n*(radius*(major?.128f:.066f));
        Mat m=!speedometer && i*200>=s.redline-600 ? dialRed : shiftLights(s) && !major ? amber : scale;
        g.quad(a-tangent,b-tangent,b+tangent,a+tangent,m);
        if (i%labelStep==0 || (speedometer && i==ticks))
            legend(g,n*(radius*.635f)-forwardAxis*.0015f,std::to_string(speedometer?i*4:i/5),
                   radius*(speedometer?.177f:.202f),m);
    }
    if (speedometer) {
        legend(g,{-.001f,0,-radius*.42f},"MPH",radius*.18f,scale);
    } else {
        legend(g,{-.001f,0,-radius*.34f},"x1000",radius*.16f,scale);
        legend(g,{-.001f,0,-radius*.52f},"RPM",radius*.16f,dialRed);
    }
    g.tube({0,0,0},{-.006f,0,0},radius*.112f,satin,16);
    g.tube({-.006f,0,0},{-.007f,0,0},radius*.082f,gunmetal,16);
}

void needle(Geo g,const Spec& s,float value,bool speedometer=false) {
    V3 n=dialDirection(value,s,speedometer),t=cross(forwardAxis,n);
    V3 root=-forwardAxis*.0035f;
    V3 a=root-n*(dialRadius(s)*.19f),b=root+n*(dialRadius(s)*.89f);
    g.quad(a-t*.0022f,a+t*.0022f,b+t*.0008f,b-t*.0008f,lit(s.model==Model::P1?0xff8b24:0xff4023,5));
}

// Stagger the instrument tubes so each polished rim tucks behind its neighbour.
V3 missionDial(float side,bool outer) {
    return outer?V3{-.007f,side*.148f,-.018f}:V3{-.017f,side*.089f,-.006f};
}

void missionCluster(Geo g,const Spec& s) {
    instrumentDial(g,s);
    for (float side : {-1.f,1.f}) {
        for (bool outer : {false,true}) {
            Geo pod=g.local(missionDial(side,outer));
            float r=outer?.028f:.039f;
            pod.tube({.043f,0,0},{.003f,0,0},r+.004f,graphite,40);
            recessedFace(pod,{},2*r,2*r,smoked,machined,40,0);
            if (outer) {
                legend(pod,{-.001f,0,.004f},side<0?"BRK":"THR",.012f);
            } else {
                legend(pod,{-.001f,0,-.017f},side<0?"GEAR":"MPH",.013f);
                ink(pod,{-.001f,0,.027f},.018f,.0015f,dialRed);
            }
        }
    }
}

// Place the numbers and their live segments on the same calibrated path.
V3 revStrip(const Spec& s,float t) {
    const float x=2*t-1;
    if (s.bike) {
        float z=.022f-.009f*x*x;
        if (s.model==Model::R1M || s.model==Model::GSXR || s.model==Model::Fireblade)
            z=.009f+.013f*smooth(0,.38f,t);
        else if (s.seatHeight>0 && upright(s)) z=.019f;
        return {-.008f,.083f*x,z};
    }
    if (s.model==Model::Tern) return {-.008f,.123f*x,.033f-.024f*std::abs(x)};
    if (s.model==Model::Caldera) return {-.008f,.108f*x,.018f+.009f*smooth(.15f,.37f,t)};
    const float ramp=sat(1.f-t*2.5f);
    const float crown=s.model==Model::Gannet?.034f:.038f;
    return {-.008f,.216f*(t-.5f),crown-(crown+.001f)*ramp*ramp-.017f*smooth(.68f,1.f,t)};
}

void raceFace(Geo g,const Spec& s) {
    const int thousands=int(std::ceil(s.redline*.001f));
    for (int i=0;i<=thousands;i+=s.bike?2:1) {
        V3 p=revStrip(s,float(i)/thousands)+Up*(s.bike?.012f:revRibbon(s)?.015f:.014f);
        legend(g,p,std::to_string(i),s.bike?.010f:.012f,i*1000>=.92f*s.redline?dialRed:dialInk);
    }
    const float span=s.bike?.061f:.086f;
    const float label=s.bike?-.031f:-.034f;
    legend(g,{-.008f,-span,label},"RPM",.012f);
    legend(g,{-.008f,span,label},"MPH",revRibbon(s)?.014f:.012f);
    for (float side : {-1.f,1.f}) {
        if (revRibbon(s)) {
            // Leave the top of the gear window open for the rev strip.
            V3 a{-.008f,.028f*side,.021f},b{-.008f,.028f*side,-.022f};
            V3 c{-.008f,.015f*side,-.039f};
            g.beam(a,b,.002f,.002f,amber);
            g.beam(b,c,.002f,.002f,amber);
            g.beam(c,{-.008f,0,-.039f},.002f,.002f,amber);
        } else {
            const float y=side*(s.bike?.021f:.032f);
            ink(g,{-.008f,y,-.012f},.0017f,s.bike?.037f:.043f,steel(cabinTrim(s)));
        }
        if (s.model==Model::Gannet || s.model==Model::Caldera)
            legend(g,{-.008f,side*.128f,-.027f},side<0?"BRK":"THR",.010f);
    }
}

void powerFace(Geo g,const Spec& s) {
    const bool jade=s.model==Model::Meridian;
    const float span=s.bike?.068f:jade?.098f:.108f;
    for (float side : {-1.f,1.f}) {
        legend(g,{-.008f,side*span,s.bike?-.026f:-.032f},side<0?"REGEN":"POWER",
               s.bike?.010f:.012f,side<0?aqua:lit(cabinTrim(s),2));
        ink(g,{-.008f,side*.023f,s.bike?-.026f:-.032f},.0015f,.011f,graphite);
    }
    legend(g,{-.008f,.007f,s.bike?-.026f:-.032f},"MPH",.012f);
}

void pairedClocks(Geo g,const Spec& s) {
    recessedFace(g,{-.006f,0,0},.154f,.100f,screen,satin);
    ink(g,{-.007f,-.025f,0},.0014f,.066f,unlitSegment);
    legend(g,{-.007f,-.048f,-.021f},"GEAR",.012f);
    legend(g,{-.007f,.023f,-.021f},"MPH",.012f);
    for (bool speedometer : {true,false}) {
        instrumentDial(g,s,speedometer);
        Geo clock=g.local(dialMount(s,speedometer));
        clock.torus({-.002f,0,0},forwardAxis,dialRadius(s)+.003f,.0018f,steel(cabinTrim(s)),48,5);
    }
}

// The two mechanical faces share their scales with the needles. The hybrid
// and V6 use the full width for a single low display under the wheel rim.
void everydayCluster(Geo g,const Spec& s) {
    const bool hybrid=s.model==Model::Vale, v6=s.model==Model::Headland;
    const bool broad=hybrid || v6;
    const float width=broad?.356f:.344f,height=broad?.119f:.143f;
    const Mat trim=hybrid?machined:v6?steel(0xa98762):graphite;
    bezel(g,{},width,height,.136f,hide,.008f,24);
    recessedFace(g,{-.005f,0,0},width-.017f,height-.014f,smoked,trim,32);
    if (!broad) {
        for (float side : {-1.f,1.f}) {
            const V3 top{-.026f,side*.128f,.064f};
            g.beam({-.026f,0,.070f},top,.045f,.011f,suede);
            g.beam(top,{-.011f,side*.168f,.013f},.043f,.011f,suede);
        }
        instrumentDial(g,s);
        if (s.model!=Model::Alder) instrumentDial(g,s,true);
        else {
            // A bank indicator. The fixed pointer stays with the body.
            Geo bank=g.local({-.008f,.096f,0});
            recessedFace(bank,{0,0,0},.092f,.092f,screen,satin,32,0);
            for (int j=-3;j<=3;++j)
                ink(bank.local(V3{},0,0,radians(j*10.f)),{-.002f,0,.039f},.002f,.006f,j?dialInk:amber);
            legend(bank,{-.002f,0,-.027f},"ROLL",.012f);
        }
        legend(g,{-.007f,0,-.017f},"MPH",.014f);
    } else {
        const Mat tone=lit(cabinTrim(s),1.9f);
        legend(g,{-.007f,0,-.034f},"MPH",.014f);
        if (hybrid) {
            legend(g,{-.007f,-.099f,-.007f},"CHARGE",.014f,tone);
            legend(g,{-.007f,.099f,-.007f},"POWER",.014f);
        } else {
            legend(g,{-.007f,-.102f,-.012f},"RPM",.014f,tone);
            legend(g,{-.007f,.099f,-.012f},"GEAR",.014f,tone);
            for (int i=0;i<=s.redline/1000;++i)
                legend(g,{-.007f,.252f*(i*1000/s.redline-.5f),.018f},std::to_string(i),.012f);
        }
    }
}

void carCluster(Geo g,const Spec& s) {
    if (everyday(s.model)) {
        if (s.model!=Model::Model3) everydayCluster(g,s);
        return;
    }
    const bool gt=s.model==Model::Alba;
    const bool jet=revRibbon(s) || racePanel(s) || s.model==Model::Parallax;
    const float width=gt?.48f:s.model==Model::Tern?.358f:.395f;
    const float height=gt?.116f:splitPower(s)?.135f:.153f;
    bezel(g,{},width,height,.126f,hide,.009f,jet?8:16);
    bezel(g,{-.003f,0,0},width-.023f,height-.018f,.011f,graphite,.004f,jet?8:16);
    if (!fiveDials(s) && !twinDials(s)) {
        const Mat trim=gt || splitPower(s) || racePanel(s)?steel(cabinTrim(s)):satin;
        recessedFace(g,{-.0056f,0,0},width-.032f,height-.026f,smoked,trim);
    }
    // A double return on the top edge shields the inclined glass from the sky.
    for (float side : {-1.f,1.f}) {
        V3 top{-.034f,side*width*.41f,height*.46f};
        V3 mid{-.034f,0,height*.48f};
        g.beam(top,{-.014f,side*width*.486f,.009f},.03f,.01f,hide);
        g.beam(top,mid,.043f,.009f,hide);
        if (s.model==Model::Stingray) {
            const Mat cord{cabinTrim(s),.41f,.18f,.46f};
            const V3 corner=top-.022f*forwardAxis;
            g.beam(corner,mid-.022f*forwardAxis,.004f,.004f,cord);
            ink(g,{-.008f,.082f*side,.052f},.074f,.003f,cord);
            g.beam(corner,{-.031f,side*width*.486f,.009f},.004f,.004f,cord);
            for (int j=0;j<3;++j)
                ink(g,{-.007f,side*(.130f+j*.008f),.015f-j*.003f},.004f,.034f-j*.006f,cord);
        } else {
            g.beam(top-forwardAxis*.022f,mid-forwardAxis*.022f,.002f,.003f,gunmetal);
        }
    }
    if (fiveDials(s)) {
        missionCluster(g,s);
    } else if (twinDials(s)) {
        pairedClocks(g,s);
    } else if (revRibbon(s) || racePanel(s)) {
        raceFace(g,s);
    } else if (splitPower(s)) {
        powerFace(g,s);
    } else if (centerDial(s)) {
        instrumentDial(g,s,s.model==Model::Chiron);
        legend(g,{-.007f,-.095f,-.023f},"GEAR",.014f);
        legend(g,{-.007f,.100f,-.023f},s.model==Model::Chiron?"RPM":"MPH",.014f);
        if (s.model==Model::Monarch) {
            for (float side : {-1.f,1.f}) {
                Geo wing=g.local({-.007f,.099f*side,.041f});
                for (int j=0;j<3;++j)
                    ink(wing,{0,side*.005f*j,-.004f*j},.061f-.012f*j,.0015f,steel(cabinTrim(s)));
            }
        }
        if (shiftLights(s))
            for (float side : {-1.f,1.f}) {
                ink(g,{-.007f,side*.098f,-.012f},.050f,.0014f,amber);
                for (int i=0;i<3;++i)
                    ink(g,{-.007f,side*(.135f+i*.006f),0},.0025f,.029f-i*.007f,graphite);
            }
    } else {
        legend(g,{-.007f,.054f,-.009f},"MPH",.014f);
        ink(g,{-.007f,-.041f,-.009f},.0015f,.027f,unlitSegment);
        if (s.model==Model::Alba) {
            legend(g,{-.007f,-.108f,-.004f},"REGEN",.014f);
            legend(g,{-.007f,.108f,-.004f},"POWER",.014f);
        } else if (loadGauges(s)) {
            for (float side : {-1.f,1.f})
                legend(g,{-.007f,side*.111f,-.031f},side<0?"L LOAD":"R LOAD",.012f);
        } else {
            for (int i=0;i<=s.redline/1000;++i) {
                float y=(i*1000/s.redline-.5f)*.236f;
                legend(g,{-.007f,y,.015f-.55f*y*y},std::to_string(i),.011f);
            }
        }
    }
}

void bikeCluster(Geo g,const Spec& s) {
    if (twinDials(s)) {
        // The two spun rims overlap the shoulders of a recessed central display.
        const float width=s.model==Model::GoldWing?.432f:.390f;
        bezel(g,{},width,.141f,.039f,suede,.008f,24);
        bezel(g,{-.003f,0,0},width-.011f,.133f,.011f,graphite,.004f,24);
        pairedClocks(g,s);
    } else if (racePanel(s) || splitPower(s)) {
        const bool ev=s.electric;
        if (s.seatHeight>0) bezel(g,{},.241f,.116f,.052f,ev?steel(0x124762):graphite,.008f,ev?16:8);
        bezel(g,{-.003f,0,0},.226f,.103f,.013f,suede,.003f);
        recessedFace(g,{-.0056f,0,0},.210f,.090f,smoked,steel(cabinTrim(s)));
        if (ev) powerFace(g,s);
        else raceFace(g,s);
    } else if (s.electric) {
        const bool lab=s.model==Model::Aster;
        if (s.seatHeight>0) bezel(g,{},.244f,.116f,.067f,steel(s.color),.009f);
        bezel(g,{-.002f,0,0},.225f,.098f,.014f,lab?steel(0x122943):gunmetal);
        recessedFace(g,{-.0056f,0,0},.214f,.09f,smoked,lab?Mat{cabinTrim(s),.31f,.38f,.72f}:machined);
        legend(g,{-.007f,0,-.023f},"MPH",.012f);
        legend(g,{-.007f,-.057f,-.023f},"GEAR",.011f);
        legend(g,{-.007f,.061f,-.023f},"RPM",.011f);
    } else {
        bezel(g,{},.23f,.12f,.048f,gunmetal,.009f);
        instrumentDial(g,s);
        recessedFace(g,{-.0056f,.057f,0},.081f,.091f,smoked,satin);
        legend(g,{-.007f,.057f,.003f},"MPH",.011f);
        legend(g,{-.007f,.046f,-.018f},"GEAR",.011f);
        ink(g,{-.007f,.057f,-.006f},.06f,.0014f,dialRed);
    }
}

// Separate the requested drive from recovery actually delivered by the tires.
void powerWings(Geo g,const Spec& s,const Vehicle& v) {
    const Mat drive=lit(cabinTrim(s),3.1f);
    for (float side : {-1.f,1.f}) {
        const float load=side<0?v.regeneration:v.accelDemand;
        const int count=s.bike?10:16;
        for (int i=0;i<count;++i) {
            const float t=(i+.5f)/count;
            const Mat light=load<t?unlitSegment:side<0?aqua:drive;
            if (s.model==Model::Relay) {
                const float a=lerp(-.16f,1.18f,t);
                Geo tick=g.local({-.008f,.069f*side,-.008f},0,0,-side*a);
                ink(tick,{0,.053f*side,0},i%4?.014f:.022f,.0032f,light);
            } else if (s.model==Model::Meridian || s.model==Model::Nevera) {
                ink(g,{-.008f,side*(.052f+.090f*t),.003f+.027f*t*t},.004f,.009f+.021f*t,light);
            } else {
                ink(g,{-.008f,side*(.044f+.045f*t),.002f+.018f*t},.0032f,.011f+.013f*t,light);
            }
        }
    }
}

void electricScale(Geo g,const Vehicle& v,bool wide) {
    const float demand=v.regeneration>0?-v.regeneration:v.accelDemand;
    const int count=18;
    for (int i=-count;i<=count;++i) {
        bool active=i<0 ? i>=demand*count-.5f : i<=demand*count+.5f;
        Mat m=i==0 ? dialInk : !active ? unlitSegment : i<0 ? aqua : amber;
        float height=i%6?.009f:.015f;
        if (wide) {
            const float y=i*.007f;
            ink(g,{-.007f,y,.024f-.32f*y*y},.0053f,height,m);
        } else {
            Geo arc=g.local({-.007f,0,-.117f},0,0,i*.029f);
            ink(arc,{0,0,.147f},.0032f,height,m);
        }
    }
}

// The center screen and its live bars share the same driver-facing plane.
Frame stingrayScreen() {
    return pose({.579f,-.003f,-.280f},.44f,-.382f);
}

void everydayReadout(Geo g,const Spec& s,const Vehicle& v,std::string_view speed) {
    const bool stepped=s.model==Model::Headland || s.model==Model::RAV4;
    const std::string gear=v.parking?"P":v.gear<0?"R":stepped?"D"+std::to_string(v.gear):"D";
    const Mat tint=lit(cabinTrim(s),2.4f),selector=v.gear<0?dialRed:tint;
    if (s.model==Model::Model3) {
        // The upper left of the centre tablet is the driver's only speedometer.
        legend(g,{-.008f,-.080f,.038f},speed,.056f,digits);
        legend(g,{-.008f,-.080f,.001f},"MPH",.015f);
        legend(g,{-.008f,-.139f,.049f},gear,.022f,selector);
        const float load=v.regeneration>0?-v.regeneration:v.accelDemand;
        const float length=.057f*std::abs(load);
        ink(g,{-.007f,-.08f,-.022f},.116f,.003f,unlitSegment);
        if (length>.0001f)
            ink(g,{-.008f,-.08f+std::copysign(.5f*length,load),-.022f},length,.003f,load<0?aqua:digits);
        ink(g,{-.009f,-.08f,-.022f},.0015f,.007f,dialInk);
    } else if (s.model==Model::Vale) {
        electricScale(g,v,true);
        legend(g,{-.008f,0,-.008f},speed,.041f,digits);
        legend(g,{-.008f,-.099f,-.029f},gear,.020f,selector);
    } else if (s.model==Model::Headland) {
        for (int i=0;i<40;++i) {
            const float t=(i+.5f)/40;
            ink(g,{-.008f,.252f*(t-.5f),.035f},.005f,.010f,
                v.rpm<t*s.redline?unlitSegment:t>.91f?dialRed:tint);
        }
        legend(g,{-.008f,-.102f,-.032f},std::to_string(std::lround(v.rpm)),.020f,dialInk);
        legend(g,{-.008f,.099f,-.032f},gear,.022f,selector);
        legend(g,{-.008f,0,-.009f},speed,.041f,digits);
    } else {
        needle(g.local(dialMount(s)),s,v.rpm);
        if (s.model!=Model::Alder) needle(g.local(dialMount(s,true)),s,std::min(v.mph(),float(speedScale(s))),true);
        else {
            Geo horizon=g.local({-.012f,.096f,0},0,0,-v.roll);
            ink(horizon,{},.068f,.002f,tint);
            horizon.tri({0,-.004f,.024f},{0,0,.034f},{0,.004f,.024f},tint);
        }
        legend(g,{-.008f,0,.012f},speed,.041f,digits);
        legend(g,{-.008f,0,-.037f},gear,.020f,selector);
    }
}

void liveInstruments(Geo g,const Spec& s,const Vehicle& v) {
    const std::string speed=std::to_string(std::lround(v.mph()));
    if (everyday(s.model)) {
        everydayReadout(g,s,v,speed);
        return;
    }
    const std::string gear=v.gear<0?"R":s.electric?"D":std::to_string(v.gear);
    const Mat gearInk=v.gear<0 || (!s.electric && v.rpm>=.93f*s.redline)?dialRed:amber;
    if (twinDials(s)) {
        needle(g.local(dialMount(s,true)),s,std::min(v.mph(),float(speedScale(s))),true);
        needle(g.local(dialMount(s)),s,v.rpm);
        legend(g,{-.008f,-.048f,.009f},gear,.033f,gearInk);
        legend(g,{-.008f,.023f,.009f},speed,.039f,digits);
        return;
    }
    if (splitPower(s)) {
        powerWings(g,s,v);
        legend(g,{-.008f,0,s.bike?.004f:.006f},speed,s.bike?.036f:.044f,digits);
        legend(g,{-.008f,-.014f,s.bike?-.026f:-.032f},gear,.014f,
               v.gear<0?dialRed:lit(cabinTrim(s),2.7f));
        return;
    }
    if (s.model==Model::Gannet || s.model==Model::Caldera) {
        for (float side : {-1.f,1.f}) {
            const float load=side<0?v.brakeDemand:v.accelDemand;
            for (int i=0;i<8;++i)
                ink(g,{-.008f,side*.128f,-.014f+i*.006f},.018f-i*.001f,.004f,
                    load*8<i+.5f?unlitSegment:side<0?dialRed:lit(cabinTrim(s),2.7f));
        }
    }
    if (racePanel(s) || revRibbon(s)) {
        const bool ribbon=revRibbon(s);
        const int count=4*int(std::ceil(s.redline*.001f));
        const Mat fill=ribbon?amber:s.model==Model::Tern?aqua:
                       s.seatHeight>0?lit(mixColor(cabinTrim(s),dialInk.color,.40f),2.1f):dialInk;
        for (int i=0;i<count;++i) {
            const V3 a=revStrip(s,(i+.10f)/count),b=revStrip(s,(i+.90f)/count);
            const V3 h=Up*((i%4?.004f:.006f)+(ribbon?.001f:0));
            const Mat m=(i+1)*250>=.92f*s.redline?dialRed:fill;
            g.quad(a-h,a+h,b+h,b-h,v.rpm>=(i+.5f)*250?m:unlitSegment);
        }
        const float span=s.bike?.061f:.086f;
        legend(g,{-.008f,-span,ribbon?-.016f:-.011f},std::to_string(std::lround(v.rpm)),
               s.bike?.018f:ribbon?.019f:.022f,dialInk);
        legend(g,{-.008f,0,ribbon?-.006f:-.009f},gear,s.bike?.037f:.045f,gearInk);
        legend(g,{-.008f,span,-.009f},speed,s.bike?.030f:ribbon?.036f:.034f,digits);
        return;
    }
    if (fiveDials(s)) {
        needle(g.local(dialMount(s)),s,v.rpm);
        for (float side : {-1.f,1.f}) {
            legend(g,missionDial(side,false)+V3{-.001f,0,.006f},side<0?gear:speed,.032f,side<0?gearInk:digits);
            Geo pod=g.local(missionDial(side,true));
            const float demand=side<0?v.brakeDemand:v.accelDemand;
            // Only the lower arc clears both the adjacent dial and the wheel rim.
            for (int i=0;i<15;++i) {
                Geo tick=pod.local(V3{},0,0,(7-i)*.15f);
                ink(tick,{-.001f,0,-.018f},.0019f,.005f,
                    demand*15<i+.5f?unlitSegment:side<0?dialRed:aqua);
            }
        }
        return;
    }
    if (centerDial(s)) {
        const bool speedDial=s.model==Model::Chiron;
        needle(g.local(dialMount(s)),s,speedDial?v.mph():v.rpm,speedDial);
        if (shiftLights(s)) {
            for (int i=-5;i<=5;++i) {
                Geo light=g.local(dialMount(s)).local(V3{},0,0,i*.139f);
                Mat m=std::abs(i)<=1?dialRed:std::abs(i)<=3?amber:aqua;
                float threshold=.94f-.04f*std::abs(i);
                ink(light,{0,0,.064f},.006f,.003f,v.rpm>=s.redline*threshold?m:unlitSegment);
            }
        }
        if (s.bike) {
            legend(g,{-.007f,.057f,.022f},speed,.034f,digits);
            legend(g,{-.007f,.076f,-.019f},gear,.028f,gearInk);
        } else {
            if (speedDial) legend(g,{-.007f,.100f,.005f},std::to_string(std::lround(v.rpm)),.023f,digits);
            else legend(g,{-.007f,.100f,.005f},speed,.034f,digits);
            legend(g,{-.007f,-.095f,.005f},gear,.036f,gearInk);
        }
        return;
    }
    const std::string rpm=std::to_string(std::lround(v.rpm));
    if (s.model==Model::Vesper) {
        for (int i=0;i<=s.redline/250;++i) {
            float t=i*250/s.redline;
            float y=(t-.5f)*.236f;
            Mat m=t>=.92f?dialRed:t>=.78f?amber:aqua;
            ink(g,{-.007f,y,.034f-.55f*y*y},.0046f,i%4?.013f:.019f,
                v.rpm>=s.redline*t?m:unlitSegment);
        }
    } else if (loadGauges(s)) {
        for (int j=0;j<25;++j) {
            float t=(j+.5f)/25;
            Mat active=t>.9f?dialRed:lit(0xb4caff,2.8f);
            ink(g,{-.007f,(j-12)*.006f,.026f},.0043f,j%6?.006f:.011f,
                v.rpm>=s.redline*t?active:unlitSegment);
        }
        for (int i=0;i<2;++i) {
            float load=(v.wheels[i].load+v.wheels[i+2].load)/(s.mass*Gravity);
            for (int j=0;j<9;++j)
                ink(g,{-.007f,(2*i-1)*(.105f+.002f*j),-.014f+j*.007f},
                    .031f-.0017f*j,.0043f,load*9>j+.5f?amber:unlitSegment);
        }
    } else {
        electricScale(g,v,s.model==Model::Alba);
    }
    if (s.bike) {
        legend(g,{-.007f,0,-.001f},speed,.037f,digits);
        legend(g,{-.007f,-.057f,-.005f},gear,.026f,gearInk);
        legend(g,{-.007f,.061f,-.008f},rpm,.015f,aqua);
    } else {
        legend(g,{-.007f,0,-.008f},speed,.039f,digits);
        legend(g,{-.007f,-.058f,-.009f},gear,.03f,gearInk);
        legend(g,{-.007f,0,-.031f},"RPM "+rpm,.016f,dialInk);
    }
}

bool yoke(const Spec& s) {
    return s.model==Model::Vesper || loadGauges(s) || splitPower(s) || trackWheel(s) || s.model==Model::Stingray;
}

Frame columnMount(const Spec& s) {
    if (everyday(s.model)) {
        if (highSeat(s)) return pose(s.eye+V3{s.model==Model::Headland?.478f:.468f,0,-.283f},0,-.445f);
        return pose(s.eye+V3{s.model==Model::Model3?.486f:.475f,0,-.272f},0,-.37f);
    }
    const float drop=s.model==Model::Stingray?.253f:yoke(s)?.265f:.276f;
    return pose(s.eye+V3{.472f,0,-drop},0,-.39f);
}

void column(Geo g,const Spec& s) {
    if (s.model==Model::Model3) {
        g.tube({.024f,0,0},{.045f,0,0},.033f,gunmetal,24);
        // Flatten the shroud under the continuous vent across the white dash.
        padded(g.local(Frame{{},Up,rightAxis,-forwardAxis}),hide,
               {{-.270f,-.053f,.046f,.078f},{-.146f,-.047f,.037f,.070f},
                {-.084f,-.015f,.033f,.051f},{-.044f,0,.030f,.031f}},16,.39f);
        return;
    }
    g.cone({.021f,0,0},{.305f,0,0},.028f,.052f,suede,24);
    g.tube({.032f,0,0},{.044f,0,0},.033f,gunmetal,24);
    if (everyday(s.model)) {
        for (float side : {-1.f,1.f}) {
            const V3 bend{.108f,.105f*side,.015f},tip{.080f,.198f*side,.024f};
            g.tube({.115f,0,0},bend,.009f,gunmetal,10);
            g.cone(bend,tip,.010f,.015f,hide,16);
            g.tube(lerp(bend,tip,.72f),lerp(bend,tip,.75f),.0142f,machined,16,false);
            g.tube(tip,tip+side*rightAxis*.003f,.012f,suede,12);
        }
        if (s.model!=Model::Civic) return;
    }
    if (s.electric || gated(s)) return;
    for (float side : {-1.f,1.f}) {
        g.beam({.06f,0,0},{.056f,side*.115f,.01f},.012f,.016f,gunmetal);
        Geo paddle=g.local({.052f,side*.126f,fiveDials(s)?-.006f:.011f},0,0,side*.18f);
        const bool jet=angular(s) || s.model==Model::Caldera;
        bezel(paddle,{},.03f,jet?.14f:.119f,.01f,jet?graphite:Mat{0x9ea9b1,.31f,.72f,.09f},.003f);
        legend(paddle,{-.001f,0,jet?.05f:.04f},side>0?"+":"-",.021f,jet?dialInk:Mat(0xd9e2e0));
        if (jet) ink(paddle,{-.001f,0,.034f},.017f,.002f,Mat{cabinTrim(s),.42f,0,.45f});
        for (int i=-4;i<=4;++i)
            ink(paddle,{-.001f,0,i*.005f},.016f,.0015f,gunmetal);
    }
}

void thumbwheel(Geo g,V3 p) {
    // The recessed ends disappear through the slot in the spoke.
    for (int i=-5;i<=5;++i) {
        V2 d=dir(i*.23f);
        const V3 q=p+V3{.009f-.011f*d.x,0,.011f*d.y};
        const float depth=i%2?.001f:0.f;
        const V3 edge=q-forwardAxis*depth;
        auto a=g.vertex(edge-.0055f*rightAxis,{-d.x,0,d.y},{},i%2?machined:gunmetal);
        g.vertex(edge+.0055f*rightAxis,{-d.x,0,d.y},{},i%2?machined:gunmetal);
        if (i>-5) {
            g.face(a-2,a,a+1);
            g.face(a-2,a+1,a-1);
        }
    }
}

void spokeControls(Geo g,float side,const Spec& s) {
    const bool sport=sportTrim(s);
    V3 center{-.015f,side*(sport?.104f:.107f),-.019f};
    if (trackWheel(s)) {
        // A detented thumb selector and its fixed index on each spoke.
        Geo dial=g.local(center);
        const Mat trim=side>0?steel(cabinTrim(s)):machined;
        dial.cone({.018f,0,0},{},.023f,.021f,suede,20);
        for (int i=-4;i<=4;++i) {
            Geo tick=dial.local(V3{},0,0,i*.48f);
            ink(tick,{-.0004f,0,.018f},.0014f,i%2?.002f:.004f,dialInk);
        }
        dial.cone({},{-.007f,0,0},.015f,.013f,trim,16);
        dial.tube({-.007f,0,0},{-.009f,0,0},.0105f,gunmetal,12);
        Geo knob=dial.local(V3{},0,0,side*.48f);
        bezel(knob,{-.012f,0,0},.008f,.024f,.006f,graphite,.0015f,8);
        ink(knob,{-.0125f,0,.006f},.002f,.007f,side>0?amber:dialInk);
        return;
    }
    bezel(g,center,.065f,.042f,.02f,sport?suede:hide,.004f,angular(s)?8:12);
    ink(g,center-forwardAxis*.0005f,.014f,.023f,screen);
    thumbwheel(g,center-forwardAxis*.003f);
    for (int i : {-1,1}) {
        V3 p=center+V3{-.003f,side*i*.017f,0};
        bezel(g,p,.015f,.024f,.006f,graphite,.001f,8);
        legend(g,p-forwardAxis*.001f,i>0?"+":"-",.012f,dialInk);
    }
}

constexpr int rimSegments=56;

V3 steeringRim(bool squared,float angle,float offset=0) {
    const V2 p=dir(angle);
    const float k=squared?.46f:0.f;
    return {0,((squared?.163f:.169f)+offset)*p.x*(1+k*p.y*p.y),
              ((squared?.144f:.169f)+offset)*p.y*(1+k*p.x*p.x)};
}

void hornPad(Geo g,const Spec& s,V3 p,float w,float h,Mat leather,Mat trim,int sides=16,float square=.46f) {
    recessedFace(g,p,w,h,leather,trim,sides,square);
    const Mat thread=cabinThread(s);
    auto seam=[&](int i) {
        const V3 q=padPoint({0,0,.42f*h,.42f*w},Tau*i/sides,square);
        return p+V3{.00015f,q.y,q.x};
    };
    for (int i=0;i<sides;++i) {
        const V3 a=seam(i),b=seam(i+1);
        const V3 across=unit(cross(forwardAxis,b-a))*.00055f;
        const int count=std::max(1,int(std::round(len(b-a)/.008f)));
        for (int j=0;j<count;++j) {
            const V3 start=lerp(a,b,(j+.16f)/count),end=lerp(a,b,(j+.84f)/count);
            g.quad(start-across,start+across,end+across,end-across,thread);
        }
    }
}

void wheelHub(Geo g,const Spec& s,Mat leather,Mat accent) {
    const bool p1=s.model==Model::P1, jet=angular(s);
    for (float side : {-1.f,1.f}) {
        // Recess the lower fork into the rim and wrap a satin edge around the spokes.
        V3 root{0,.023f*side,-.033f},foot{0,(jet?.062f:.036f)*side,jet?-.156f:-.165f};
        g.beam(root,foot,.017f,.016f,gunmetal);
        g.beam(root-forwardAxis*.008f,foot-forwardAxis*.008f,.003f,.004f,jet?accent:machined);
        g.beam({.006f,0,-.011f},{0,.167f*side,-.026f},.022f,.039f,graphite);
        g.beam({-.01f,.033f*side,-.032f},{-.012f,.152f*side,-.045f},.005f,.004f,jet?accent:machined);
        if (gated(s)) continue;
        if (p1) {
            V3 p{-.015f,side*.104f,-.019f};
            g.cone(p+.012f*forwardAxis,p,.023f,.019f,gunmetal,24);
            g.torus(p,forwardAxis,.016f,.0013f,machined,24,6);
            g.cone(p,p-.004f*forwardAxis,.014f,.012f,side<0?Mat{0x237bd0,.3f,.12f,.35f}:accent,20);
            for (int i=-1;i<=1;++i)
                ink(g,p+V3{-.0045f,i*.004f,0},.0015f,.009f,suede);
        } else {
            spokeControls(g,side,s);
        }
    }
    if (fiveDials(s) || gated(s)) {
        Geo pad=g.local({-.026f,0,-.012f});
        pad.cone({.05f,0,0},{},.06f,.053f,graphite,40);
        pad.torus({},forwardAxis,.05f,.002f,machined,40,6);
        hornPad(pad,s,{-.005f,0,0},.088f,.088f,leather,accent,32,0);
    } else {
        int sides=jet?8:24;
        bezel(g,{-.023f,0,-.009f},.139f,.096f,.057f,graphite,.009f,sides);
        hornPad(g,s,{-.031f,0,-.009f},.113f,.073f,leather,jet?machined:accent,sides);
        for (float side : {-1.f,1.f}) {
            V3 bolt{-.021f,side*.066f,-.014f};
            g.tube(bolt+.012f*forwardAxis,bolt,.0043f,machined,12);
            g.tube(bolt,bolt-.0005f*forwardAxis,.0024f,suede,6);
        }
    }
}

void everydayHub(Geo g,const Spec& s,Mat leather,Mat accent) {
    const bool ev=s.model==Model::Model3,split=s.model==Model::Civic || s.model==Model::Vale;
    const bool broad=s.model==Model::RAV4 || s.model==Model::Headland;
    const Mat trim=s.model==Model::Headland?steel(0xbfa88b):ev?graphite:machined;
    for (float side : {-1.f,1.f}) {
        const V3 inner{.006f,0,-.010f},outer{0,.166f*side,ev?-.009f:-.028f};
        g.beam(inner,outer,.023f,.041f,gunmetal);
        g.beam({-.008f,.045f*side,-.032f},outer+V3{-.010f,0,-.018f},.005f,.005f,trim);
        Geo keys=g.local({-.015f,.107f*side,ev?-.010f:-.021f});
        if (ev || s.model==Model::Vale) {
            bezel(keys,{},ev?.048f:.064f,.034f,.018f,suede);
            if (!ev) recessedFace(keys,{-.002f,0,0},.056f,.028f,gunmetal,trim,16);
            thumbwheel(keys,{-.004f,0,0});
            for (float k : {-1.f,1.f}) {
                const V3 p{-.004f,k*.016f,0};
                for (float j : {-1.f,1.f})
                    keys.beam(p,p+V3{0,-k*.004f,j*.004f},.0014f,.0014f,dialInk);
            }
        } else if (s.model==Model::RAV4 || s.model==Model::Alder) {
            // A four-way pad with an inset confirmation key on each spoke.
            const bool round=s.model==Model::RAV4;
            bezel(keys,{},.059f,.049f,.021f,suede,.004f,round?16:8);
            recessedFace(keys,{-.002f,0,0},.044f,.044f,gunmetal,round?graphite:accent,
                         round?20:8,round?0.f:.42f);
            keys.cone({-.001f,0,0},{-.006f,0,0},.011f,.009f,hide,12);
            legend(keys,{-.0065f,0,0},"OK",.008f);
            for (int i=0;i<4;++i) {
                Geo arrow=keys.local(V3{},0,0,i*Pi*.5f);
                arrow.tri({-.003f,-.003f,.014f},{-.003f,0,.018f},{-.003f,.003f,.014f},dialInk);
            }
        } else if (s.model==Model::Headland) {
            bezel(keys,{},.064f,.042f,.020f,suede);
            for (int i : {-1,1}) {
                const V3 key{-.004f,0,i*.009f};
                bezel(keys,key,.050f,.016f,.008f,graphite,.0015f,12);
                for (float k : {-1.f,1.f})
                    legend(keys,key+V3{-.0006f,k*.015f,0},i>0?(k>0?"+":"-"):(k>0?">":"<"),.010f);
            }
            ink(keys,{-.003f,0,0},.043f,.0015f,trim);
        } else spokeControls(g,side,s);
        if (ev || s.model==Model::Vale) continue;
        const V3 root{.003f,.038f*side,-.038f};
        const V3 foot{0,(broad?.064f:.025f)*side,broad?-.156f:-.166f};
        g.beam(root,foot,broad?.029f:.020f,.019f,leather);
        g.beam(root-.011f*forwardAxis,foot-.011f*forwardAxis,.004f,.007f,trim);
    }
    if (ev || s.model==Model::Vale)
        g.beam({0,0,-.033f},{0,0,-.167f},.021f,.022f,trim);
    const int sides=broad?12:24;
    const float width=broad?.147f:split?.117f:.132f,height=split?.111f:.095f;
    bezel(g,{-.023f,0,-.012f},width,height,.053f,gunmetal,.006f,sides);
    hornPad(g,s,{-.030f,0,-.012f},width-.018f,height-.017f,leather,trim,sides,split?.08f:.45f);
    const auto mark=s.model==Model::Civic?"CIVIC":s.model==Model::RAV4?"RAV4":ev?"T E S L A":
                    s.model==Model::Vale?"VALE":s.model==Model::Alder?"ALDER":"HEADLAND";
    legend(g,{-.031f,0,-.012f},mark,.015f,machined);
    if (!ev) ink(g,{-.031f,0,-.025f},broad?.045f:.027f,.002f,accent);
}

void steering(Geo g,const Spec& s) {
    const bool squared=yoke(s);
    const float halfWidth=steeringRim(squared,0).y, halfHeight=steeringRim(squared,Pi*.5f).z;
    const Mat accent{cabinTrim(s),.43f,.15f,sportTrim(s)?.53f:.28f};
    auto grip=[&](int i,int j) {
        V2 d=dir(i*Tau/10);
        return steeringRim(squared,(j%rimSegments)*Tau/rimSegments,.0175f*d.x)-forwardAxis*(.019f*d.y);
    };
    const bool touring=s.model==Model::Alba;
    const RGB hideColor=s.model==Model::Monarch?0x512535u:s.model==Model::Meridian?0x294139u:
                        s.model==Model::Tern?0x163537u:touring?0x655044u:sportTrim(s)?0x2c3036u:0x424752u;
    const Mat leather{everyday(s.model)?mixColor(0x202126,upholstery(s).color,.28f):hideColor,
                      sportTrim(s)?.72f:.47f,.025f,.16f};
    const Mat palm{touring?0x46382eu:0x282d36u,squared?.74f:.61f,0,.17f};
    auto finish=[&](int i,int j) {
        const int sector=j%28;
        const bool wrap=sector<=6 || sector>=23;
        if (i==4 || i==5) return Mat{0x171b23,.74f,.01f,.11f};
        return wrap?palm:leather;
    };
    ringSurface(g,10,rimSegments+1,grip,finish,false);
    // Lay two stitches per facet on the inside shoulder of the leather.
    for (int i=0;i<rimSegments;++i) {
        const V3 a=grip(3,i),b=grip(3,i+1);
        const V3 c=grip(4,i),d=grip(4,i+1);
        auto thread=[&](float t,float inset) {
            return lerp(lerp(a,b,t),lerp(c,d,t),inset)-forwardAxis*.00045f;
        };
        for (int j=0;j<2;++j) {
            if (!s.electric && !everyday(s.model) && i+j==rimSegments/4) continue; // Leave room for the center stripe.
            const float t=j*.5f;
            g.quad(thread(t,.53f),thread(t+.11f,.53f),thread(t+.405f,0),thread(t+.295f,0),accent);
        }
    }
    if (everyday(s.model)) {
        everydayHub(g,s,leather,accent);
        return;
    }
    if (!s.electric) {
        g.tube({0,-.007f,halfHeight},{0,.007f,halfHeight},.0202f,accent,14,false);
        for (float side : {-1.f,1.f})
            g.tube({0,side*.007f,halfHeight},{0,side*.009f,halfHeight},.0202f,machined,14,false);
    }
    if (sportTrim(s) && !squared) {
        wheelHub(g,s,leather,accent);
        return;
    }
    const float drop=s.model==Model::Stingray?.016f:.006f;
    for (float side : {-1.f,1.f}) {
        g.beam({.009f,0,-.008f},{0,side*halfWidth,-.026f},.022f,.04f,graphite);
        g.beam({-.003f,.042f*side,-.031f},{-.011f,.156f*side,-.046f},.006f,.005f,machined);
        V3 bolt{-.008f,.068f*side,-.016f};
        g.cone(bolt+.004f*forwardAxis,bolt,.005f,.004f,machined,8);
        g.tube(bolt+.001f*forwardAxis,bolt-.0005f*forwardAxis,.0023f,suede,6);
        spokeControls(g,side,s);
        if (s.model==Model::Tern) {
            const V3 knee{0,.085f*side,-.081f},foot{0,.119f*side,-.134f};
            g.beam({0,.031f*side,-.026f},knee,.016f,.017f,graphite);
            g.beam(knee,foot,.016f,.017f,graphite);
            g.beam(knee-.008f*forwardAxis,foot-.008f*forwardAxis,.003f,.005f,accent);
        } else if (s.model==Model::Stingray) {
            const V3 root{0,.047f*side,-.023f},toe{0,.088f*side,-.136f};
            g.beam(root,toe,.019f,.015f,gunmetal);
            g.beam(root-.009f*forwardAxis,toe-.009f*forwardAxis,.004f,.006f,machined);
        } else if (squared) {
            g.beam({0,.026f*side,-.038f},{0,.071f*side,-halfHeight},.018f,.018f,gunmetal);
        }
    }
    if (!squared)
        g.beam({0,0,-.02f},{0,0,-halfHeight},.034f,.019f,satin);
    bezel(g,{-.023f,0,-drop},.126f,.092f,.058f,graphite,.009f);
    const bool track=trackWheel(s);
    hornPad(g,s,{-.030f,0,-drop},.106f,.072f,leather,
            touring || splitPower(s)?steel(cabinTrim(s)):satin,track?8:16);
    if (track) {
        // Expose the quick release collar and six recessed hex pockets.
        Geo collar=g.local({-.031f,0,-drop});
        collar.cone({.004f,0,0},{-.002f,0,0},.026f,.024f,gunmetal,24);
        collar.tube({-.002f,0,0},{-.003f,0,0},.014f,accent,16);
        collar.tube({-.003f,0,0},{-.004f,0,0},.011f,suede,12);
        for (int i=0;i<6;++i) {
            Geo screw=collar.local(V3{},0,0,Tau*i/6);
            screw.tube({-.002f,0,.019f},{-.003f,0,.019f},.0035f,machined,8);
            screw.tube({-.003f,0,.019f},{-.0035f,0,.019f},.0019f,screen,6);
        }
        return;
    }
    if (s.model==Model::Stingray) {
        for (float side : {-1.f,1.f}) {
            g.beam({-.032f,0,-.027f},{-.032f,.037f*side,-.013f},.003f,.004f,machined);
            g.beam({-.032f,0,-.021f},{-.032f,.024f*side,-.012f},.002f,.002f,accent);
        }
        return;
    }
    if (splitPower(s)) return;
    const auto badge=s.model==Model::Parallax?"PARALLAX":s.name;
    legend(g,{-.031f,0,-drop},badge,.014f,Mat{0xc3c9cb,.31f,.62f,.23f});
}

void bucketSeat(Geo g,const Spec& s,bool rear) {
    const bool touring=s.model==Model::Alba;
    Mat facing=touring?Mat{0x907561,.69f}:Mat{0x383a40,.78f};
    if (s.model==Model::Monarch) facing=Mat{0x622b34,.55f};
    if (s.model==Model::Meridian) facing=Mat{0xb0a48e,.56f};
    if (gated(s) && !rear) facing=Mat{cabinTrim(s),.71f};
    if (s.model==Model::Chiron) facing=Mat{0x9b643d,.49f};
    if (s.model==Model::Huayra) facing=Mat{0x632d21,.52f};
    if (everyday(s.model)) facing=upholstery(s);
    Mat shell=touring?Mat{0x483d37,.6f}:gunmetal;
    const float breadth=rear?.216f:.25f;
    for (float side : {-1.f,1.f}) {
        float base=everyday(s.model)?(highSeat(s)?-.244f:-.174f):touring?(rear?-.15f:-.18f):-.096f;
        g.box({0,side*.126f,(base-.048f)*.5f},{.388f,.036f,-base-.048f},gunmetal);
    }
    padded(g,shell,{{-.073f,0,.196f,breadth-.02f},{-.02f,0,.248f,breadth},
                    {.038f,.025f,.217f,breadth-.012f}},12,.42f);
    padded(g,facing,{{.008f,0,.222f,.179f},{.059f,.018f,.22f,.167f},
                     {.072f,.025f,.19f,.153f}},12,.43f);
    Geo back=g.local({-.16f,0,.012f},0,highSeat(s)?.135f:touring?.172f:.256f);
    padded(back,shell,{{0,0,.048f,breadth*.9f},{.21f,-.012f,.052f,breadth*.89f},
                      {.401f,0,.046f,breadth},{.462f,0,.04f,breadth*.85f},
                      {.503f,0,.029f,.118f}},12,.36f);
    padded(back.local({.046f,0,0}),facing,
          {{.035f,0,.026f,.126f},{.171f,0,.044f,.16f},{.33f,0,.037f,.151f},
           {.424f,-.009f,.029f,.167f},{.46f,-.01f,.019f,.132f}},12,.4f);
    for (float side : {-1.f,1.f}) {
        if (!rear) {
            Geo bolster=back.local({.046f,.191f*side,0});
            padded(bolster,hide,{{.044f,0,.048f,.043f},{.144f,.024f,.082f,.052f},
                {.29f,.012f,.067f,.043f},{.386f,0,.058f,.058f},{.448f,-.029f,.038f,.036f}});
            g.ellipsoid({.021f,.197f*side,.056f},{.218f,.054f,.067f},hide,12,6);
            for (int j=0;j<3;++j) {
                constexpr V3 seam[]={{.09f,0,.105f},{.108f,0,.144f},{.081f,0,.29f},{.058f,0,.386f}};
                bolster.tube(seam[j],seam[j+1],.0022f,cabinTrim(s),6,false);
            }
        }
        if (s.model!=Model::Model3) {
            const float y=.067f*side;
            back.tube({0,y,.467f},{0,y,.558f},.011f,satin,10);
            back.tube({0,y,.493f},{0,y,.509f},.019f,suede,10);
            back.tube({0,y,.514f},{0,y,.534f},.016f,gunmetal,10);
        }
    }
    if (everyday(s.model)) {
        // A shaped map pocket, tucked into the rear shell at the bottom and sides.
        padded(back.local({-.043f,0,0}),hide,{{.067f,0,.014f,.135f},{.179f,0,.038f,.168f},
               {.272f,0,.039f,.169f},{.279f,0,.030f,.165f}},12,.43f);
        for (int i=4;i<8;++i) {
            const auto stitch=[](int j) {
                return padPoint({.269f,-.043f,.039f,.169f},Tau*j/12,.43f);
            };
            back.beam(stitch(i),stitch(i+1),.0025f,.0025f,cabinThread(s));
        }
        if (s.model==Model::Model3) {
            padded(back,facing,{{.404f,.022f,.045f,.183f},{.489f,.019f,.039f,.132f},
                   {.53f,.017f,.047f,.112f},{.632f,.017f,.06f,.119f},
                   {.679f,.005f,.034f,.092f}},16,.38f);
            return;
        }
    }
    if (sportTrim(s) || trackWheel(s)) {
        // Carry the bucket's structural spine right into the head restraint.
        padded(back,shell,{{.427f,-.005f,.034f,.174f},{.487f,.001f,.036f,.142f},
                          {.536f,.006f,.041f,.119f},{.615f,.009f,.039f,.109f}},16,.4f);
    }
    padded(back.local({.02f,0,0}),touring || everyday(s.model)?facing:hide,
          {{.518f,0,.044f,.094f},{.535f,0,.064f,.13f},{.643f,.006f,.056f,.119f},
           {.672f,.005f,.046f,.106f},{.683f,0,.031f,.087f}},16,.4f);
    if (!rear && !sportTrim(s) && !everyday(s.model))
        legend(back.local({.081f,0,.596f},Pi),{},s.name,.019f,Mat(cabinTrim(s)));
}

void passengerBench(Geo g,const Spec& s,bool third) {
    const Mat fabric=upholstery(s);
    const float width=third?.538f:.612f;
    padded(g,hide,{{highSeat(s)?-.196f:-.124f,0,.166f,width-.061f},
           {-.076f,0,.183f,width-.027f},{-.021f,0,.225f,width},{.02f,0,.216f,width}},16,.46f);
    Geo back=g.local({-.171f,0,0},0,highSeat(s)?.188f:.246f);
    padded(back,hide,{{0,0,.042f,width},{.355f,0,.052f,width-.009f},{.462f,0,.027f,width-.047f}},16,.46f);
    for (int i=-1;i<=1;++i) {
        const float y=i*width*.636f;
        padded(g.local({0,y,0}),fabric,{{0,0,.197f,width*.323f},{.042f,.012f,.192f,width*.296f}},12,.45f);
        padded(back.local({.039f,y,0}),fabric,{{.024f,0,.032f,width*.314f},{.345f,0,.027f,width*.30f},
               {.442f,-.007f,.017f,width*.27f}},12,.44f);
        if (i!=0) {
            // Follow the outer shoulder and let the webbing disappear into the cushion.
            const Mat belt{0x25272b,.83f};
            const float outer=y+i*width*.211f;
            const V3 upper{.050f,outer,.438f},lower{.073f,outer,.027f};
            back.beam({-.013f,outer,.461f},upper,.043f,.004f,belt);
            back.beam(upper,{.068f,outer,.335f},.043f,.004f,belt);
            back.beam({.068f,outer,.335f},lower,.043f,.004f,belt);
            const V3 latch{-.082f,i*width*.318f,.043f};
            g.box(latch,{.046f,.033f,.045f},suede);
            g.box(latch+V3{.01f,0,.023f},{.017f,.026f,.004f},Mat{0x9b3025,.56f});
        }
        Geo rest=back.local({0,y,i==0?-.056f:0.f});
        for (float side : {-1.f,1.f})
            rest.tube({0,side*.058f,.438f},{0,side*.058f,.519f},.006f,satin,8);
        padded(rest,fabric,{{.492f,0,.033f,.095f},{.515f,0,.049f,.113f},
               {.586f,.006f,.042f,.113f},{.610f,.003f,.028f,.089f}},12,.4f);
    }
}

void lowerDoor(Geo g,const Spec& s,float fore) {
    const bool road=everyday(s.model);
    const Mat trim=road?satin:steel(cabinTrim(s));
    const Mat facing=road?upholstery(s):hide;
    // Recess the speaker behind a turned lip, just clear of the kick panel.
    Geo speaker=g.local({-.012f,.337f*fore,-.104f});
    const float radius=road?.076f:.064f;
    bezel(speaker,{},radius*2+.025f,radius*2+.025f,.021f,suede,.007f,24);
    recessedFace(speaker,{-.003f,0,0},radius*2,radius*2,screen,trim,24,0);
    for (int i=-8;i<=8;++i) {
        const float t=i*.106f;
        ink(speaker,{-.004f,0,t*radius},1.84f*radius*std::sqrt(1-t*t),.002f,graphite);
    }
    // The lower bin is open at the top. Its swept front clears the grille.
    const float height=road?.11f:.076f;
    const V3 a{-.061f,-.298f*fore,-.18f},b{-.061f,.159f*fore,-.18f};
    const V3 c=b+V3{0,.049f*fore,height},d=a+V3{0,-.042f*fore,height};
    g.box({-.029f,-.067f*fore,-.18f},{.066f,.465f,.012f},suede);
    g.beam(a,b,.011f,.015f,hide);
    if (fore>0) g.quad(a,d,c,b,facing);
    else g.quad(b,c,d,a,facing);
    g.beam(d,c,.017f,.014f,hide);
    g.beam(d-forwardAxis*.009f,c-forwardAxis*.009f,.002f,.002f,road?graphite:cabinThread(s));
    for (float end : {-1.f,1.f}) {
        const V3 low=end<0?a:b,top=end<0?d:c;
        const V3 inset{.065f,0,0};
        if (end*fore>0) g.quad(low,top,top+inset,low+inset,hide);
        else g.quad(low+inset,top+inset,top,low,hide);
        g.beam(top,top+inset,.016f,.014f,hide);
    }
}

void doorTrim(Geo g,const Spec& s,bool cockpit) {
    // The door's local +Y runs along the sill, -X faces into the cabin.
    bezel(g,{},1.2f,.414f,.086f,hide,.024f);
    bezel(g,{-.006f,.014f,.039f},1.052f,.218f,.024f,suede,.009f);
    // The sill runs forward on the left and aft on the right.
    const float fore=g.frame.y.x>0?1.f:-1.f;
    if (cockpit) lowerDoor(g,s,fore);
    if (everyday(s.model)) {
        const Mat finish=upholstery(s),strip=lit(cabinTrim(s),.8f);
        const bool touring=s.model==Model::Headland || s.model==Model::Vale;
        const Mat grip=touring?finish:hide;
        const Mat edge=touring?steel(0xb9a590):satin;
        for (bool rear : {false,true}) {
            Geo panel=g.local({0,rear?-.871f*fore:0,0});
            const float span=rear?.478f:.974f;
            if (rear) bezel(panel,{},.536f,.414f,.070f,hide,.023f);
            bezel(panel,{-.009f,0,.031f},span,.161f,.023f,finish,.011f);
            const V3 a{-.013f,-.45f*span*fore,.115f},b{-.013f,.45f*span*fore,.133f};
            panel.beam(a+V3{.008f,0,.005f},b+V3{.008f,0,.005f},.015f,.020f,hide);
            panel.beam(a,b,.003f,.003f,strip);
            panel.beam(a+Up*.012f,b+Up*.012f,.005f,.005f,edge);
            const float reach=rear?.116f:.247f;
            panel.beam({-.044f,-reach*fore,-.042f},{-.044f,reach*fore,-.042f},.083f,.046f,grip);
            Geo pull=panel.local({-.016f,reach*fore,.081f});
            bezel(pull,{},.144f,.048f,.014f,screen,.005f,12);
            pull.beam({-.008f,-.047f*fore,.005f},{-.021f,.046f*fore,-.004f},.011f,.014f,edge);
            pull.beam({-.018f,.043f*fore,0},{-.052f,.006f*fore,-.116f},.026f,.028f,grip);
            const int count=rear || fore<0?1:4;
            for (int i=0;i<count;++i) {
                const V3 key{-.058f+(i%2)*.023f,(reach-.069f-.039f*(i/2))*fore,-.017f};
                panel.box(key,{.019f,.031f,.009f},gunmetal);
                panel.box(key+V3{0,.009f*fore,.005f},{.012f,.003f,.002f},satin);
            }
        }
        return;
    }
    const Mat trim=steel(cabinTrim(s));
    g.beam({-.011f,.52f*fore,.15f},{-.011f,-.51f*fore,.125f},.006f,.006f,trim);
    padded(g,hide,{{-.068f,-.034f,.029f,.234f},{-.045f,-.046f,.05f,.272f},
                   {-.022f,-.045f,.049f,.267f},{-.014f,-.041f,.044f,.241f}},16,.47f);
    const V3 root{-.022f,.304f*fore,.096f},elbow{-.074f,.158f*fore,-.032f};
    bezel(g,root,.081f,.067f,.024f,gunmetal);
    g.beam(root,elbow,.031f,.043f,hide);
    g.beam(root-V3{.017f,0,0},elbow-V3{.019f,0,0},.012f,.009f,satin);
    recessedFace(g,{-.013f,.17f*fore,.087f},.151f,.047f,screen,graphite,16);
    g.beam({-.017f,.227f*fore,.081f},{-.033f,.121f*fore,.092f},.015f,.013f,satin);
    g.box({-.061f,.063f*fore,-.014f},{.043f,.098f,.009f},suede);
    for (int i=0;i<2;++i) {
        const V3 key{-.062f,(.083f-i*.041f)*fore,-.008f};
        g.box(key,{.031f,.031f,.009f},gunmetal);
        g.box(key+V3{0,.009f*fore,.005f},{.018f,.004f,.002f},satin);
    }
}

void louvers(Geo g,float span,float pitch,int count,float tabWidth) {
    for (int i=-count/2;i<=count/2;++i) {
        const V3 y=rightAxis*(span*(.5f-.012f*i*i));
        const V3 lip{-.009f,0,i*pitch};
        const V3 back=lip+V3{.01f,0,.0045f};
        const V3 edge=lip+V3{.001f,0,.0015f};
        g.quad(lip-y,edge-y,edge+y,lip+y,graphite);
        g.quad(edge-y,back-y,back+y,edge+y,gunmetal);
        g.tri(lip-y,back-y,edge-y,gunmetal);
        g.tri(lip+y,edge+y,back+y,gunmetal);
    }
    g.box({-.012f,0,0},{.009f,tabWidth,.009f},machined);
    ink(g,{-.017f,0,0},tabWidth-.004f,.0055f,hide);
    for (int i=-2;i<=2;++i)
        ink(g,{-.0175f,.003f*i,0},.001f,.004f,graphite);
}

void roundVent(Geo g) {
    g.cone({.068f,0,0},{},.051f,.045f,hide,32);
    g.tube({}, {-.002f,0,0},.04f,screen,32);
    g.torus({-.002f,0,0},forwardAxis,.041f,.0025f,machined,32,6);
    g.torus({-.003f,0,0},forwardAxis,.036f,.0015f,gunmetal,32,5);
    louvers(g.local({-.002f,0,0}),.068f,.011f,5,.022f);
}

void jetVent(Geo g) {
    // Turn the six-sided moulding sideways to give the duct flat upper and lower lips.
    Geo duct=g.local(V3{},0,0,Pi*.5f);
    bezel(duct,{},.068f,.104f,.064f,graphite,.004f,6);
    bezel(duct,{-.002f,0,0},.057f,.093f,.007f,satin,.001f,6);
    bezel(duct,{-.003f,0,0},.052f,.088f,.006f,screen,.001f,6);
    louvers(g.local({-.003f,0,0}),.071f,.011f,3,.019f);
}

void rotaryControl(Geo g,float r,Mat trim) {
    g.cone({.002f,0,0},{-.005f,0,0},r+.003f,r,gunmetal,24);
    g.tube({-.005f,0,0},{-.013f,0,0},r,machined,24);
    g.tube({-.013f,0,0},{-.015f,0,0},r-.002f,suede,24);
    for (int i=0;i<20;++i) {
        Geo knurl=g.local(V3{},0,0,Tau*i/20);
        knurl.box({-.009f,0,r},{.0065f,.0015f,.0008f},graphite);
    }
    ink(g,{-.0155f,0,r*.56f},.002f,r*.42f,trim);
}

void stingrayConsole(Geo deck,const Spec& s) {
    Geo tablet=deck.local(stingrayScreen());
    bezel(tablet,{},.224f,.136f,.081f,hide,.008f,16);
    recessedFace(tablet,{-.003f,0,0},.202f,.110f,screen,graphite);
    for (float side : {-1.f,1.f}) {
        legend(tablet,{-.004f,.054f,.021f*side},side>0?"THROTTLE":"BRAKE",.013f);
        ink(tablet,{-.004f,-.036f,.021f*side},.103f,.016f,smoked);
    }
    Geo slot=tablet.local({.009f,0,-.095f});
    bezel(slot,{},.201f,.053f,.123f,gunmetal,.004f);
    bezel(slot,{-.002f,0,0},.178f,.035f,.018f,screen,.002f);
    louvers(slot.local({-.002f,0,0}),.160f,.008f,3,.031f);

    // A continuous raised divider rolls toward the driver. Both edges and
    // the rockers follow its incline all the way back to the armrest.
    const V3 aft{.195f,.068f,-.448f},forward{.710f,.156f,-.235f};
    const float span=len(forward-aft);
    Geo bridge=along(deck,aft,forward,{0,.43f,-1});
    padded(bridge,hide,{{0,.026f,.039f,.032f},{.083f,.037f,.053f,.035f},
           {span-.062f,.090f,.106f,.038f},{span,.087f,.096f,.042f}},12,.46f);
    Geo bank=bridge.local({-.018f,0,.5f*span});
    bezel(bank,{},.052f,span-.041f,.027f,suede,.004f);
    for (float side : {-1.f,1.f}) {
        bank.box({0,side*.025f,0},{.006f,.004f,span-.059f},satin);
        bank.box({.002f,side*.029f,0},{.003f,.002f,span-.066f},cabinThread(s));
    }
    for (int j=-8;j<=8;++j) {
        const bool temp=std::abs(j)==6,fan=j==0;
        const float z=.027f*j;
        Geo key=bank.local({-.004f,0,z});
        bezel(key,{},.039f,.024f,.008f,temp || fan?graphite:hide,.002f,8);
        if (temp || fan) {
            key.tube({-.001f,-.017f,0},{-.001f,.017f,0},.004f,machined,8);
            ink(key,{-.001f,0,.007f},.016f,.002f,temp?dialRed:dialInk);
            ink(key,{-.001f,0,-.007f},.016f,.002f,temp?lit(0x4098eb,2):dialInk);
        } else if (std::abs(j)==8 || std::abs(j)==4) {
            for (int k=-1;k<=1;++k) {
                ink(key,{-.0005f,.005f*k,.006f},.003f,.002f,unlitSegment);
                ink(key,{-.0005f,.005f*k,-.002f},.0016f,.008f,dialInk);
            }
        } else if (std::abs(j)==2) {
            legend(key,{-.0006f,0,0},j>0?"AUTO":"A/C",.009f);
        } else {
            ink(key,{-.0005f,0,0},.011f,.002f,dialInk);
            if (j==7 || j==-5 || j==1) ink(key,{-.0006f,0,0},.002f,.011f,dialInk);
        }
    }
    // Push/pull transmission keys alongside the mode dial.
    Geo tunnel=deck.local({.431f,-.031f,-.445f},0,-Pi*.5f);
    bezel(tunnel,{},.134f,.253f,.090f,hide,.007f);
    rotaryControl(tunnel.local({-.003f,.021f,0}),.031f,dialRed);
    for (int i=0;i<4;++i) {
        Geo key=tunnel.local({-.004f,-.038f,.068f-.043f*i});
        bezel(key,{},.034f,.037f,.012f,graphite,.003f,8);
        legend(key,{-.001f,0,0},std::string_view("PRND").substr(i,1),.015f);
        if (i%2) key.box({-.004f,0,.015f},{.012f,.03f,.004f},machined);
    }
}

void sportConsole(Geo g,const Spec& s) {
    const bool jet=angular(s), p1=shiftLights(s) || s.model==Model::Huayra;
    const Mat trim{cabinTrim(s),.34f,.35f,.26f};
    Geo stack=g.local({.373f,0,-.368f},.123f,-.47f);
    bezel(stack,{},jet?.256f:.216f,.25f,.164f,jet?graphite:hide,.012f,jet?8:20);
    if (splitPower(s) || s.model==Model::Monarch) {
        // A floating metal bridge spans the full-width air channel.
        const bool ice=s.model==Model::Relay;
        const Mat metal=steel(cabinTrim(s));
        bezel(stack,{-.005f,0,.062f},.193f,.058f,.016f,screen);
        louvers(stack.local({-.005f,0,.062f}),.173f,.012f,3,.027f);
        for (float side : {-1.f,1.f}) {
            V3 top{-.006f,side*.090f,.048f},hip{-.027f,side*.064f,-.013f};
            stack.beam(top,hip,.008f,.007f,metal);
            stack.beam(hip,{-.004f,side*.031f,-.102f},.008f,.007f,metal);
        }
        bezel(stack,{-.011f,0,-.016f},.143f,.058f,.022f,graphite,.006f,ice?8:20);
        for (float side : {-1.f,1.f}) {
            Geo paddle=stack.local({-.015f,side*.046f,-.016f},side*.14f);
            bezel(paddle,{},.021f,.041f,.014f,metal,.002f,12);
            for (int i=-2;i<=2;++i) ink(paddle,{-.0005f,0,.004f*i},.013f,.0014f,gunmetal);
        }
        Geo hub=stack.local({-.012f,0,-.016f});
        hub.torus({-.003f,0,0},forwardAxis,.025f,.0018f,metal,24,6);
        rotaryControl(hub,.020f,ice?lit(cabinTrim(s),2):amber);
    } else if (trackWheel(s)) {
        const bool open=s.model==Model::Tern;
        bezel(stack,{-.004f,0,.051f},.192f,.094f,.025f,graphite,.007f,8);
        for (int i=-2;i<=2;++i) {
            Geo lever=stack.local({-.008f,i*.034f,.048f});
            bezel(lever,{},.026f,.052f,.014f,suede,.003f,8);
            lever.tube({-.001f,-.012f,0},{-.001f,.012f,0},.007f,machined,10);
            const V3 end{-.026f,0,i==0?.014f:-.014f};
            lever.tube({},end,.0035f,gunmetal,8);
            lever.tube(end-.008f*rightAxis,end+.008f*rightAxis,.005f,i==0?trim:satin,10);
            ink(lever,{-.001f,0,.019f},.012f,.002f,i==0?lit(cabinTrim(s),2.1f):dialInk);
        }
        for (float side : {-1.f,1.f}) {
            Geo control=stack.local({-.005f,side*.053f,-.048f});
            if (open) rotaryControl(control,.021f,aqua);
            else jetVent(control);
        }
    } else if (jet) {
        for (int i=-1;i<=1;++i)
            jetVent(stack.local({-.012f,i*.101f,.072f}));
        bezel(stack,{-.005f,0,.003f},.216f,.047f,.015f,suede,.004f,8);
        for (int i=-3;i<=3;++i) {
            Geo toggle=stack.local({-.006f,i*.028f,0});
            bezel(toggle,{},.021f,.026f,.006f,screen,.001f,8);
            toggle.beam({0,0,-.005f},{-.018f,0,.003f},.006f,.006f,satin);
            toggle.box({-.017f,0,.003f},{.007f,.014f,.006f},machined);
            ink(toggle,{-.001f,0,.016f},.009f,.0015f,dialInk);
        }
        // Hinged ignition guard, with an exposed cross pin and side cheeks.
        Geo guard=stack.local({-.006f,0,-.069f});
        bezel(guard,{},.082f,.071f,.014f,gunmetal,.005f,8);
        bezel(guard,{-.016f,0,0},.062f,.06f,.021f,lacquer(0xe23122),.006f,8);
        guard.tube({-.01f,-.031f,.025f},{-.01f,.031f,.025f},.004f,satin,12);
        for (float side : {-1.f,1.f})
            guard.beam({-.011f,.026f*side,.022f},{-.014f,.026f*side,-.02f},.006f,.013f,steel(0xb71d13));
        legend(guard,{-.017f,0,-.006f},"START",.011f,dialInk);
    } else if (p1) {
        for (float side : {-1.f,1.f}) {
            roundVent(stack.local({-.01f,side*.05f,.065f}));
            stack.beam({-.003f,.087f*side,.024f},{-.003f,.07f*side,-.106f},.004f,.005f,trim);
        }
        bezel(stack,{-.004f,0,-.048f},.135f,.124f,.017f,graphite,.005f);
        bezel(stack,{-.006f,0,-.022f},.114f,.045f,.008f,screen,.002f);
        for (int i=-1;i<=1;++i) {
            float r=i==0?.019f:.014f;
            Geo dial=stack.local({-.005f,i*.042f,-.073f});
            dial.torus({-.005f,0,0},forwardAxis,r+.002f,.0016f,trim,24,5);
            rotaryControl(dial,r,amber);
        }
    } else {
        bezel(stack,{-.005f,0,.066f},.213f,.054f,.023f,gunmetal);
        bezel(stack,{-.007f,0,.066f},.201f,.042f,.012f,screen,.002f);
        louvers(stack.local({-.007f,0,.066f}),.188f,.011f,3,.027f);
        bezel(stack,{-.005f,0,-.003f},.196f,.051f,.017f,graphite);
        for (int i=-2;i<=2;++i)
            rotaryControl(stack.local({-.006f,i*.036f,-.003f}),.013f,i==0?dialRed:dialInk);
        for (float side : {-1.f,1.f})
            stack.beam({-.002f,.088f*side,-.036f},{-.002f,.068f*side,-.109f},.006f,.009f,machined);
    }
}

void gearLever(Geo g,const Spec& s) {
    g.box({0,0,-.006f},{.118f,.093f,.014f},machined);
    for (int i=-1;i<=1;++i) g.box({0,.024f*i,.002f},{.091f,.008f,.002f},suede);
    g.box({0,0,.0022f},{.009f,.069f,.002f},suede);
    g.tube({},{-.017f,0,.113f},.007f,machined,12);
    g.ellipsoid({-.017f,0,.119f},{.024f,.024f,.027f},s.model==Model::F40?hide:machined,16,8);
}

V2 screenSize(const Spec& s) {
    switch (s.model) {
    case Model::Civic: return {.215f,.125f};
    case Model::RAV4: return {.237f,.161f};
    case Model::Model3: return {.354f,.218f};
    case Model::Vale: return {.297f,.116f};
    case Model::Alder: return {.183f,.263f};
    default: return {.317f,.140f};
    }
}

// A steering preview on the EV's otherwise uninterrupted glass dash.
// Draw the two tire paths in perspective around a fixed rear axle.
void drivePreview(Geo g,float steer) {
    const float bend=clamp(steer*2.3f,-1.f,1.f);
    for (float side : {-1.f,1.f}) {
        auto edge=[&](float t) {
            return V3{-.008f,side*lerp(.054f,.012f,t)+.048f*t*t*bend,lerp(-.063f,.057f,t)};
        };
        const V3 w=rightAxis*.0014f;
        for (int i=0;i<12;++i) {
            const V3 a=edge(i/12.f),b=edge((i+1)/12.f);
            g.quad(a-w,b-w,b+w,a+w,lit(0x82b6f4,1.6f));
        }
    }
    ink(g,{-.009f,0,-.041f},.036f,.026f,dialInk);
    ink(g,{-.010f,0,-.037f},.029f,.010f,smoked);
    for (float side : {-1.f,1.f})
        ink(g,{-.010f,side*.012f,-.049f},.010f,.003f,dialRed);
}

Geo bearingTape(Geo g,const Spec& s) {
    return s.model==Model::Alder?g.local({0,0,.073f}):g;
}

Geo loadDiagram(Geo g,const Spec& s) {
    return s.model==Model::Alder?g.local({0,0,-.014f}):g;
}

void liveScreen(Geo g,const Spec& s,const Vehicle& v) {
    const Mat tone=lit(cabinTrim(s),2.1f);
    if (s.model==Model::Model3) {
        drivePreview(g.local({0,.076f,0}),v.columnAngle);
        legend(g,{-.008f,-.08f,-.050f},v.regeneration>0?"REGEN":"DRIVE",.014f,
               v.regeneration>0?aqua:dialInk);
        return;
    }
    if (s.model==Model::RAV4 || s.model==Model::Alder) {
        // Compare each contact load to its own static corner weight.
        Geo diagram=loadDiagram(g,s);
        const float span=s.model==Model::Alder?.045f:.061f;
        for (int i=0;i<4;++i) {
            const float share=i<2?s.frontWeight:1.f-s.frontWeight;
            const float load=v.wheels[i].load/(.5f*s.mass*Gravity*share);
            for (int j=0;j<8;++j)
                ink(diagram,{-.008f,i%2?span:-span,(i<2?.009f:-.036f)+(j-3.5f)*.004f},.023f,.0028f,
                    load*4<j+.5f?unlitSegment:j>5?amber:tone);
        }
        if (s.model==Model::RAV4) return;
    }
    // The map's east is yaw zero. Slide the tape past the fixed index
    // continuously across north, including when the car turns in reverse.
    constexpr std::string_view headings[]{"N","NE","E","SE","S","SW","W","NW"};
    Geo tapeFace=bearingTape(g,s);
    const float bearing=degrees(wrapAngle(v.yaw))+450.f;
    const float span=screenSize(s).x*.36f;
    const int nearest=int(std::lround(bearing/15.f));
    for (int i=nearest-4;i<=nearest+4;++i) {
        const float t=(15*i-bearing)/60.f;
        if (std::abs(t)>1) continue;
        ink(tapeFace,{-.008f,t*span,.004f},.0016f,i%3?.005f:.010f,i%3?unlitSegment:dialInk);
        if (i%3==0) legend(tapeFace,{-.008f,t*span,.019f},headings[i/3%8],.015f,dialInk);
    }
    legend(tapeFace,{-.008f,0,-.019f},std::to_string(int(std::lround(bearing))%360),.025f,tone);
}

void displayGlass(Geo g,const Spec& s) {
    const auto [width,height]=screenSize(s);
    const bool tall=s.model==Model::Alder;
    const Mat rim=s.model==Model::RAV4?steel(cabinTrim(s)):s.model==Model::Vale?machined:graphite;
    bezel(g,{},width,height,.036f,hide,.004f,24);
    recessedFace(g,{-.005f,0,0},width-.012f,height-.012f,screen,rim,32);
    g.box({.081f,0,-.037f},{.124f,width*.70f,height*.46f},suede);
    if (s.model==Model::Model3) {
        ink(g,{-.007f,0,0},.001f,.154f,unlitSegment);
        return;
    }
    if (s.model==Model::Civic || s.model==Model::RAV4) {
        // Keep the hardware outside the moving compass and load bars.
        const bool twin=s.model==Model::RAV4;
        for (float side : {-1.f,1.f}) {
            if (!twin && side>0) continue;
            Geo rail=g.local({.002f,side*(.5f*width+.012f),0});
            bezel(rail,{},.037f,height-.009f,.032f,hide,.004f,12);
            rotaryControl(rail.local({-.002f,0,twin?-.039f:-.031f}),twin?.014f:.011f,dialInk);
            for (int i=0;i<3;++i) {
                const V3 p{-.002f,0,(twin?.043f:.032f)-i*(twin?.023f:.017f)};
                bezel(rail,p,.023f,twin?.019f:.014f,.005f,gunmetal,.0015f,8);
                ink(rail,p-.0005f*forwardAxis,.010f,.0016f,i==0?dialInk:satin);
            }
        }
    }
    if (s.model==Model::RAV4 || tall) {
        Geo diagram=loadDiagram(g,s);
        legend(diagram,{-.007f,0,.043f},"WHEEL LOAD",.014f,dialInk);
        ink(diagram,{-.007f,0,-.0135f},.005f,.045f,graphite);
        for (float z : {.009f,-.036f})
            ink(diagram,{-.007f,0,z},tall?.062f:.094f,.003f,graphite);
        if (!tall) return;
        ink(g,{-.007f,0,-.073f},.116f,.001f,unlitSegment);
        for (float side : {-1.f,1.f})
            rotaryControl(g.local({-.008f,side*.049f,-.096f}),.013f,dialInk);
    }
    bearingTape(g,s).tri({-.009f,-.004f,.037f},{-.009f,.004f,.037f},{-.009f,0,.030f},lit(cabinTrim(s),2.f));
}

void everydayConsole(Geo g,const Spec& s) {
    const bool ev=s.model==Model::Model3,large=s.model==Model::Headland;
    // A low twin charging tray below the floating display, or a raised
    // console with a leather gaiter and a knurled automatic selector.
    Geo top=g.local({.072f,0,-.449f});
    const Mat edge=large?steel(0xb4a088):machined;
    top.box({0,0,-.003f},{.438f,.173f,.010f},gunmetal);
    if (ev) {
        for (float side : {-1.f,1.f}) {
            top.box({.102f,side*.042f,.003f},{.191f,.076f,.004f},suede);
            top.box({.016f,side*.042f,.007f},{.008f,.077f,.009f},graphite);
        }
    } else if (large || s.model==Model::Vale) {
        for (int i=0;i<4;++i) {
            const V3 key{.155f-.039f*i,0,.007f};
            top.box(key,{.034f,.055f,.012f},i==1?graphite:hide);
            top.text(key+Up*.007f,rightAxis,forwardAxis,std::string_view("PRND").substr(i,1),.016f,dialInk);
        }
    } else {
        Geo stick=top.local({.092f,0,.003f});
        padded(stick,suede,{{0,0,.067f,.044f},{.026f,0,.045f,.031f},{.054f,0,.018f,.016f}},16,.43f);
        stick.tube({0,0,.047f},{0,0,.091f},.012f,edge,16);
        padded(stick,hide,{{.077f,0,.022f,.024f},{.115f,.005f,.037f,.034f},
               {.128f,.005f,.033f,.029f},{.132f,.005f,.023f,.021f}},16,.4f);
        stick.beam({-.026f,-.026f,.112f},{-.026f,.026f,.112f},.005f,.008f,edge);
    }
    for (float side : {-1.f,1.f}) {
        const V3 cup{-.057f,side*.041f,.003f};
        top.tube(cup,cup+.003f*Up,.035f,screen,24);
        top.torus(cup+.003f*Up,Up,.036f,.002f,edge,24,5);
    }
    padded(top.local({-.207f,0,0}),upholstery(s),
           {{-.034f,0,.088f,.098f},{.025f,0,.083f,.095f},{.038f,0,.071f,.084f}},16,.435f);
    if (ev || s.model==Model::Alder) return;
    Geo climate=g.local({.354f,0,-.417f},.08f,-.36f);
    bezel(climate,{},.261f,.079f,.146f,hide,.008f);
    for (float side : {-1.f,1.f}) {
        Geo dial=climate.local({-.003f,.094f*side,0});
        rotaryControl(dial,.023f,dialInk);
        for (int i=-4;i<=4;++i) {
            Geo tick=dial.local(V3{},0,0,.49f*i);
            ink(tick,{.002f,0,.029f},.002f,.004f,i==-4?lit(0x65aef4,1.6f):i==4?dialRed:satin);
        }
        for (int i=0;i<3;++i) {
            const V3 key{-.003f,side*(.012f+.021f*i),0};
            bezel(climate,key,.019f,.027f,.008f,gunmetal,.002f,8);
            const V3 lamp=key+V3{-.001f,0,.008f};
            ink(climate,lamp,.008f,.002f,i==2?dialInk:unlitSegment);
            legend(climate,key+V3{-.001f,0,-.003f},i==0?(side<0?"-":"+"):i==1?(side<0?"AC":"FAN"):
                   (side<0?"AUTO":"SYNC"),.006f);
        }
    }
}

void console(Geo deck,const Spec& s,float floorZ) {
    if (s.model==Model::McLarenF1) {
        // The driver's legs straddle the centerline. The lever and switch
        // banks sit on the two narrow sills ahead of the passenger seats.
        for (float side : {-1.f,1.f}) {
            Geo sill=deck.local({.342f,.304f*side,-.453f});
            padded(sill,hide,{{floorZ+.453f,0,.313f,.056f},{-.026f,0,.289f,.059f},
                   {0,.003f,.26f,.052f}},16,.42f);
            roundVent(deck.local({.687f,.293f*side,-.306f},side*.21f,-.31f));
            for (int i=0;i<4;++i) {
                V3 p{.091f+i*.039f,0,.002f};
                sill.box(p,{.031f,.038f,.008f},graphite);
                sill.box(p+.005f*Up,{.003f,.02f,.003f},i==0?dialRed:machined);
            }
            if (side>0) gearLever(sill,s);
        }
        return;
    }
    Geo g=deck.local({.227f,0,0});
    padded(g,gunmetal,{{floorZ,0,.504f,.122f},{-.545f,-.04f,.475f,.114f},
           {-.471f,.008f,.413f,.092f},{-.452f,.017f,.375f,.084f}},16,.44f);
    for (float side : {-1.f,1.f})
        g.beam({-.202f,.076f*side,-.457f},{.264f,.076f*side,-.457f},.005f,.008f,steel(cabinTrim(s)));
    if (everyday(s.model)) {
        everydayConsole(g,s);
        return;
    }
    if (s.model==Model::Stingray) {
        stingrayConsole(deck,s);
        return;
    }
    if (s.model==Model::F40 || s.model==Model::Huayra) gearLever(g.local({.095f,0,-.452f}),s);
    if (sportTrim(s)) {
        sportConsole(g,s);
        return;
    }
    Geo stack=g.local({.363f,0,-.373f},0,-.41f);
    bezel(stack,{},.213f,.245f,.177f,graphite,.012f);
    bezel(stack,{-.006f,0,.041f},.184f,.118f,.012f,screen);
    louvers(stack.local({-.006f,0,.042f}),.159f,.016f,5,.036f);
    for (int i=-1;i<=1;++i) {
        V3 p{-.022f,i*.055f,-.064f};
        stack.tube(p+forwardAxis*.024f,p,.021f,machined,16);
        stack.tube(p,p-forwardAxis*.004f,.018f,suede,16);
        ink(stack,p+V3{-.005f,0,.013f},.002f,.007f,dialInk);
    }
    g.tube({.102f,0,-.47f},{.102f,0,-.423f},.044f,satin,20);
    g.tube({.102f,0,-.423f},{.102f,0,-.421f},.04f,screen,20);
    g.text({.102f,0,-.42f},rightAxis,forwardAxis,"DRIVE",.014f,dialInk);
}

constexpr Mat mirrorFeed{0xffffff,.34f,0,.45f,Surface::Display};

void rearViewMirror(Geo deck,const Spec& s,float header) {
    const bool open=s.model==Model::Tern;
    const float reach=everyday(s.model)?(highSeat(s)?.354f:.318f):.254f;
    const float height=.047f+.32f*header, drop=header-height;
    Geo mount=open?deck.local({.776f,-.056f,-.134f},.29f,-.12f)
                  :deck.local({reach,s.eye.y+(everyday(s.model)?reach*.354f:.09f),height});
    if (open) {
        padded(mount,gunmetal,{{-.144f,.023f,.027f,.074f},{-.107f,.019f,.021f,.061f},
                               {-.037f,.010f,.010f,.028f},{-.018f,.006f,.008f,.019f}},12,.42f);
    } else {
        padded(mount,hide,{{.012f,.005f,.004f,.008f},{.017f,.005f,.003f,.005f},
                           {drop-.005f,.004f,.004f,.006f},{drop-.003f,.003f,.007f,.013f},
                           {drop+.002f,.003f,.008f,.014f}},10,.4f);
        mount.tube({.005f,0,.016f},{.005f,0,.018f},.0055f,graphite,12);
    }
    Geo mirror=open?mount:mount.local(V3{},.04f,.06f);
    const float w=open?.109f:everyday(s.model)?reach*.189f:.048f,h=w*.25f;
    const int steps=yoke(s)?1:3;
    const Mat trim{mixColor(graphite.color,cabinTrim(s),.44f),.31f,.63f,.23f};
    auto point=[&](int i,int j) {
        constexpr float depth[]={.011f,.008f,.002f,.0005f};
        constexpr float radius[]={.0025f,.0045f,.0045f,.0032f};
        const int corner=i/(steps+1);
        const V2 d=dir((corner+float(i%(steps+1))/steps)*Pi*.5f);
        return V3{depth[j],(corner<2?1:-1)*(w-.001f)+radius[j]*d.y,
                           (corner==0 || corner==3?1:-1)*(h-.001f)+radius[j]*d.x};
    };
    ringSurface(mirror,4*(steps+1),4,point,[&](int,int j) {
        return j==3?screen:j==2?trim:suede;
    },true,-forwardAxis,-forwardAxis);
    ink(mirror,{0,w-.01f,-h-.0013f},.003f,.0008f,aqua);
    mirror.panel({0,-w,h},{0,w,h},{0,w,-h},{0,-w,-h},mirrorFeed,{1,0},{0,0},{0,1},{1,1});
}

// The exterior shell is hidden in first person. Carry the door caps around
// the footwells and up to the header, leaving an open aperture for the road.
float cabinFloor(const Spec& s) {
    if (everyday(s.model)) return highSeat(s)?-.90f:-.825f;
    return s.model==Model::Alba?-.878f:-.746f;
}

// The exterior shell is absent in first person. Continue the sill out to
// the tail and join the rear glass surround to both roof rails and the tub.
void rearWindow(Geo deck,const Spec& s,float width,float back,float roof,float belt,float rise) {
    const bool utility=highSeat(s),road=everyday(s.model);
    const bool coupe=road || s.model==Model::Alba || s.model==Model::GTR || s.model==Model::Monarch;
    const float tail=s.nose-s.length-s.eye.x+.095f;
    const float rail=width-.024f;
    const Mat liner=road?Mat{mixColor(0x292b32,upholstery(s).color,.23f),.83f}:hide;
    if (!utility) {
        const Mat paint=lacquer(s.color);
        // Crown the haunches above the rear axle. A central inset separates
        // the engine cover from the shoulders on the mid-engine cars.
        auto lid=[&](float u,float v) {
            const float y=2*v-1,arc=4*u*(1-u);
            const float shoulder=smooth(.47f,.82f,std::abs(y));
            const float crown=coupe?.043f:.087f;
            return V3{lerp(tail,back+.012f,u),y*lerp(.463f*s.width,width+.05f,u),
                      belt-.013f-.064f*(1-u)+arc*(crown+shoulder*.042f)};
        };
        skin(deck,paint,10,16,lid);
        if (!coupe) {
            for (int i=1;i<9;++i) {
                const float u=i*.1f;
                deck.beam(lid(u,.29f),lid(u,.71f),.047f,.019f,gunmetal);
                deck.beam(lid(u,.29f)+Up*.009f,lid(u,.71f)+Up*.009f,.029f,.005f,suede);
            }
        }
    }
    if (s.model==Model::Tern) return;

    // A raked opening with clipped corners. The central pane stays clear
    // like the windshield. Only the seal, reveal and heater lines are drawn.
    const float low=coupe?.105f:.30f,high=coupe?.89f:.83f;
    const float span=coupe?.83f:.65f;
    auto edge=[&](float y,float t) {
        return V3{lerp(back,roof,t),y*lerp(width,rail,t),lerp(belt,rise,t)};
    };
    deck.beam({roof,-rail,rise},{roof,rail,rise},.076f,.05f,liner);
    deck.beam({back,-width,belt},{back,width,belt},.078f,.055f,hide);
    for (float side : {-1.f,1.f}) {
        const V3 outer[]={edge(0,0),edge(.90f*side,0),edge(side,0),
                          edge(side,1),edge(.87f*side,1),edge(0,1)};
        const V3 inner[]={edge(0,low),edge((span-.065f)*side,low),edge(span*side,low+.098f),
                          edge((span-.075f)*side,high-.115f),edge((span-.16f)*side,high),edge(0,high)};
        const V3 depth{-.031f,0,.004f};
        for (int i=0;i<5;++i) {
            const V3 a=inner[i],b=inner[i+1];
            if (side>0) {
                deck.quad(outer[i],outer[i+1],b,a,liner);
                deck.quad(a,b,b+depth,a+depth,suede);
            } else {
                deck.quad(outer[i+1],outer[i],a,b,liner);
                deck.quad(b,a,a+depth,b+depth,suede);
            }
            deck.tube(a,b,.010f,graphite,8,false);
            deck.tube(a+depth,b+depth,.007f,rubber(),8,false);
        }
        deck.beam(outer[2],outer[3],.087f,utility?.098f:coupe?.152f:.124f,liner);
    }
    for (int i=1;i<6;++i) {
        const float t=lerp(low,high,i/6.f);
        const V3 p=edge(span,t)+V3{-.027f,0,.003f};
        deck.beam({p.x,-p.y,p.z},p,.0012f,.0012f,Mat{0x685142,.65f});
    }
}

void everydayLining(Geo deck,const Spec& s,float width,float brow,float rise) {
    const bool utility=highSeat(s),third=s.model==Model::Headland,sky=s.model==Model::Model3;
    const float floorZ=cabinFloor(s),rail=width-.024f;
    const float back=third?-2.09f:utility?-1.73f:-.55f*s.wheelbase;
    const float roof=back+(utility?.105f:.49f);
    const float belt=-.238f,post=-.15f*s.wheelbase;
    const Mat liner=sky?Mat{0x555961,.84f}:suede;
    const Mat fabric{mixColor(0x292b32,upholstery(s).color,.23f),.83f};
    const float span=brow-roof;
    deck.box({(.86f+back)*.5f,0,floorZ},{.86f-back,2*width,.044f},suede);
    deck.box({back,0,(belt+floorZ)*.5f},{.065f,2*width,belt-floorZ},fabric);
    if (!utility)
        deck.box({back+.198f,0,belt-.025f},{.40f,2*width,.053f},suede);
    if (sky) {
        deck.quad({roof,rail,rise+.016f},{brow,rail,rise+.016f},
                  {brow,-rail,rise+.016f},{roof,-rail,rise+.016f},glass(0x334050,.22f));
        deck.box({post,0,rise},{.106f,2*rail,.045f},liner);
    } else {
        deck.box({(brow+roof)*.5f,0,rise+.021f},{span+.01f,2*rail,.035f},liner);
    }
    rearWindow(deck,s,width,back,roof,belt,rise);
    for (float side : {-1.f,1.f}) {
        const float y=width*side,edge=rail*side;
        deck.box({(.86f+back)*.5f,y+.026f*side,(belt+floorZ)*.5f},
                 {.86f-back,.041f,belt-floorZ},hide);
        deck.beam({-.506f,y,-.234f},{back,y,belt},.092f,.055f,hide);
        deck.beam({brow,edge,rise},{roof,edge,rise},sky?.164f:.077f,.066f,liner);
        if (utility) deck.beam({-1.12f,edge,rise},{-1.18f,edge,belt},.06f,.085f,liner);
        const float drop=rise-.132f;
        deck.box({post,edge,(rise+belt)*.5f},{.106f,.054f,rise-belt+.012f},liner);
        deck.box({post,edge-.029f*side,drop},{.075f,.013f,.101f},hide);
        // Adjustable shoulder guide, return webbing and the latch plate.
        const float strap=edge-.04f*side;
        deck.box({post,strap,drop},{.061f,.018f,.023f},gunmetal);
        deck.box({post,strap,(drop+floorZ)*.5f},{.044f,.004f,drop-floorZ},suede);
        deck.box({post,strap-.005f*side,-.19f},{.056f,.012f,.023f},graphite);
        deck.box({post+.038f,strap-.005f*side,-.19f},{.023f,.005f,.018f},satin);
        if (sky) continue;
        for (float x : {.026f,-.774f}) {
            if (side<0 && x>0) continue;
            const V3 grip{x,edge-.052f*side,rise-.059f};
            for (float end : {-1.f,1.f}) {
                const V3 bolt{x+.101f*end,edge-.019f*side,rise-.021f};
                deck.box(bolt,{.038f,.043f,.029f},fabric);
                deck.tube(bolt,grip+.084f*end*forwardAxis,.012f,fabric,10);
            }
            deck.tube(grip-.086f*forwardAxis,grip+.086f*forwardAxis,.013f,fabric,12);
        }
    }
}

bool rearRow(const Spec& s) {
    return s.model==Model::Alba || s.model==Model::GTR;
}

void sportLining(Geo deck,const Spec& s,float width,float brow,float rise,float back) {
    const bool open=s.model==Model::Tern,center=s.model==Model::McLarenF1;
    const float roof=rearRow(s)?-1.017f:center?-.593f:-.481f;
    const float belt=open?-.249f:-.225f,floor=cabinFloor(s),rail=width-.024f;
    deck.box({back,0,.5f*(floor+belt)},{.048f,2*width+.026f,belt-floor},suede);
    rearWindow(deck,s,width,back,roof,belt,rise);
    if (rearRow(s)) {
        const float end=s.model==Model::Alba?-1.036f:-.46f;
        deck.box({(back+end)*.5f,0,floor},{end-back,2*width,.044f},suede);
        deck.box({back+.129f,0,belt-.02f},{.259f,2*width,.048f},hide);
        if (s.model==Model::GTR)
            for (float side : {-1.f,1.f})
                bucketSeat(deck.local({-.71f,.344f*side,-.65f}),s,true);
    }
    if (!open)
        deck.box({(brow+roof)*.5f,0,rise+.021f},{brow-roof+.008f,rail*2,.035f},Mat{0x34353b,.87f});
    for (float side : {-1.f,1.f}) {
        const float edge=side*rail;
        const float post=rearRow(s)?-.397f:center?-.485f:-.368f;
        const float guide=open?-.19f:rise-.126f;
        if (!open) {
            // Let the side glass narrow behind the shoulders. The seatbelt
            // guide sits on the moulded return, just inside the rubber seal.
            const V3 head{post+.058f,edge,rise},foot{post-.019f,edge,belt};
            deck.beam(head,foot,.073f,rearRow(s)?.089f:.128f,hide);
            const V3 seal=forwardAxis*(rearRow(s)?.045f:.061f);
            deck.beam(head+seal,foot+seal,.045f,.014f,suede);
            if (rearRow(s)) {
                deck.beam({post,edge,belt},{back,edge,belt},.093f,.065f,hide);
                deck.beam({post,edge,rise},{roof,edge,rise},.078f,.066f,hide);
                deck.box({(post+back)*.5f,edge,(belt+floor)*.5f},
                         {post-back,.047f,belt-floor},suede);
            } else {
                deck.box({(post+back)*.5f,edge,(rise+belt)*.5f},
                         {post-back,.057f,rise-belt},hide);
            }
        } else {
            deck.box({post,edge,-.231f},{.108f,.117f,.116f},gunmetal);
        }
        const float y=edge-side*.053f;
        const V3 top{post+.031f,y,guide},bottom{post+.146f,y,floor+.062f};
        deck.box(top+rightAxis*(side*.014f),{.085f,.046f,.061f},suede);
        deck.box(top,{.059f,.021f,.016f},satin);
        deck.box(bottom,{.078f,.088f,.076f},gunmetal);
        Geo strap=along(deck,bottom,top,side*rightAxis);
        const float length=len(top-bottom);
        strap.box({0,0,length*.5f},{.005f,.046f,length},Mat{0x34353c,.83f});
        for (float hem : {-.019f,.019f})
            strap.box({-.003f,hem,length*.5f},{.001f,.002f,length},graphite);
        const float stop=.49f*length;
        strap.box({-.006f,0,stop},{.012f,.055f,.035f},suede);
        strap.box({-.008f,side*.041f,stop},{.005f,.031f,.021f},machined);
        strap.box({-.011f,side*.045f,stop},{.002f,.011f,.009f},suede);
    }
}

void headliner(Geo deck,const Spec& s,float rail,float brow,float rise) {
    const bool road=everyday(s.model),sky=s.model==Model::Model3;
    const Mat fabric{sky?0x73777cu:road?0x49494bu:0x34353du,.88f};
    const Mat binding{mixColor(fabric.color,cabinTrim(s),.15f),.68f};
    Geo ceiling=deck.local(Frame{{brow,0,rise},Up,rightAxis,-forwardAxis});
    const float span=std::min(.36f,rail-.185f);
    for (float side : {-1.f,1.f}) {
        const float y=side*(rail*.553f);
        Geo visor=ceiling.local({-.019f,y,.121f});
        bezel(visor,{},span,.139f,.032f,fabric,.009f);
        bezel(visor,{-.001f,0,.004f},span-.027f,.108f,.009f,binding);
        bezel(visor,{-.002f,0,.004f},span-.032f,.103f,.006f,fabric);
        const float out=side*(span*.5f-.035f);
        for (float pin : {out,-out}) {
            visor.tube({-.004f,pin-.021f,-.065f},{-.004f,pin+.021f,-.065f},.007f,graphite,8);
            visor.box({.006f,pin,-.068f},{.029f,.026f,.022f},hide);
        }
        if (road || s.model==Model::Alba) {
            bezel(visor,{-.005f,0,.004f},.16f,.078f,.007f,suede);
            bezel(visor,{-.007f,0,.004f},.151f,.069f,.008f,fabric);
            ink(visor,{-.008f,0,.03f},.041f,.003f,satin);
        }
        const float seam=side*(rail-(sky?.084f:.043f));
        const float end=road?.15f*s.wheelbase:.355f;
        deck.beam({brow,seam,rise-.004f},{-end,seam,rise-.004f},.032f,.025f,fabric);
        deck.tube({brow,seam,rise-.016f},{-end,seam,rise-.016f},.0021f,binding,6,false);
    }
    // Flush map lights and two rocker switches between the folded visors.
    Geo panel=ceiling.local({-.018f,0,.105f});
    bezel(panel,{},.181f,.145f,.043f,hide,.011f);
    bezel(panel,{-.002f,0,0},.159f,.121f,.009f,gunmetal);
    for (float side : {-1.f,1.f}) {
        Geo lamp=panel.local({-.004f,side*.046f,.016f});
        recessedFace(lamp,{},.043f,.043f,Mat{0xb6b6ab,.35f,0,.11f},satin,16,0);
        for (int i=-2;i<=2;++i) ink(lamp,{-.001f,0,i*.006f},.026f,.001f,graphite);
        bezel(lamp,{-.002f,0,-.047f},.046f,.025f,.009f,suede,.002f,8);
        ink(lamp,{-.003f,0,-.042f},.019f,.0015f,satin);
    }
}

// Roll the roof binding down into the A pillar. The flat cut at the end
// of the rail is inside the moulding, even from the opposite seat.
void roofCorner(Geo deck,const Spec& s,V3 top,V3 foot,float brow,float side) {
    const Mat weave{0x373841,.73f,0,.09f};
    const float start=everyday(s.model)?brow-.016f:s.model==Model::McLarenF1?-.598f:-.486f;
    const V3 rear{start,top.y,top.z};
    const float length=top.x-start;
    padded(along(deck,rear,top,Up),suede,
           {{0,0,.028f,.038f},{length-.067f,0,.029f,.039f},
            {length-.013f,-.005f,.033f,.035f},{length+.019f,-.017f,.028f,.031f},
            {length+.047f,-.033f,.017f,.023f}},12,.44f);
    // An upholstered triangular return rounds off the square junction
    // between the side rail and the windscreen header.
    const V3 corner{brow,top.y,top.z-.021f};
    const V3 startSeal=corner-side*.174f*rightAxis;
    V3 prev=startSeal;
    for (int i=1;i<=8;++i) {
        const V3 p=bezier(startSeal,corner,corner,top-Up*.021f,i/8.f);
        if (side>0) deck.tri(corner,p,prev,hide);
        else deck.tri(corner,prev,p,hide);
        deck.tube(prev,p,.007f,hide,8,false);
        prev=p;
    }
    const V3 axis=unit(top-foot);
    const float span=len(top-foot);
    padded(along(deck,foot,top,side*rightAxis),weave,
           {{0,0,.043f,.05f},{.079f,0,.028f,.032f},{span*.67f,0,.024f,.024f},
            {span-.057f,0,.026f,.026f},{span,0,.032f,.028f}},12,.45f);
    const V3 edge{0,-.024f*side,.009f};
    deck.beam(foot+edge,top+edge,.009f,.028f,suede);
    deck.beam(foot+edge+Up*.013f,top+edge+Up*.013f,.006f,.006f,graphite);
    const V3 lip=unit(cross(rightAxis,axis));
    deck.tube(foot-.029f*lip,top-.029f*lip,.006f,rubber(),8);
    deck.tube(rear-Up*.03f,top-Up*.03f,.006f,rubber(),8);
}

// A painted return above the door card and a continuous inner tub down to
// the carpet. The bare metal wraps forward under the mirror and meets the wing.
void doorShoulder(Geo deck,const Spec& s,float width,float side,float back) {
    const bool open=s.model==Model::Tern;
    const float floor=cabinFloor(s);
    const float span=.966f-back;
    const float skinY=width+.050f;
    const Mat body=lacquer(s.color);
    auto point=[&](float u,float v) {
        const float arc=std::sin(Pi*u);
        const float y=skinY+arc*(.455f*s.width-skinY);
        const float lip=lerp(-.224f,-.255f,u)+(open?.032f:.014f)*arc;
        return V3{back+span*u,side*lerp(width+.012f,y,v),
                  lip+v*(.026f-.042f*v)};
    };
    skin(deck,body,12,5,point,side<0);
    skin(deck,body,12,3,[&](float u,float v) {
        return point(u,1)+V3{0,side*.018f*v,-.174f*v};
    },side<0);
    for (int i=0;i<12;++i) {
        const V3 a=point(i/12.f,0),b=point((i+1)/12.f,0);
        deck.tube(a,b,open?.014f:.010f,open?graphite:suede,8,false);
        const V3 step{0,-side*.009f,-.009f};
        deck.beam(a+step,b+step,.005f,.004f,open?machined:cabinThread(s));
        const V3 lowA{a.x,side*(width-.005f),floor},lowB{b.x,side*(width-.005f),floor};
        if (side>0) deck.quad(a,lowA,lowB,b,hide);
        else deck.quad(b,lowB,lowA,a,hide);
    }
}

void windshieldTrim(Geo deck,const Spec& s,float width) {
    const bool open=s.model==Model::Tern;
    const float back=rearRow(s)?-1.34f:s.model==Model::McLarenF1?-.62f:-.48f;
    const float brow=everyday(s.model)?(highSeat(s)?.324f:.288f):.224f;
    const float rise=s.height-s.eye.z-.052f;
    const float rail=width-.024f;
    const Mat welt{cabinTrim(s),.34f,.42f,.17f};
    if (open) {
        // A frameless deflector. Only the polished cut edge catches the sky.
        auto rim=[&](float t) {
            const float r=t*t;
            return V3{.807f-.326f*r,rail*t,-.106f-.118f*r*r};
        };
        skin(deck,glass(0x79c9c7,.21f),40,2,[&](float u,float v) {
            return rim(2*u-1)+V3{.004f*v,0,-.002f*v*v};
        });
        for (float side : {-1.f,1.f}) {
            const V3 base=rim(side);
            deck.beam(base,base+V3{.033f,side*.019f,-.046f},.019f,.017f,graphite);
            deck.tube(base-.004f*side*rightAxis,base+.009f*side*rightAxis,.006f,machined,10);
        }
    } else {
        deck.beam({brow,-rail,rise},{brow,rail,rise},.091f,.045f,suede);
        headliner(deck,s,rail,brow,rise);
    }
    if (everyday(s.model)) everydayLining(deck,s,width,brow,rise);
    else sportLining(deck,s,width,brow,rise,back);
    rearViewMirror(deck,s,rise-.0225f);
    for (float side : {-1.f,1.f}) {
        doorShoulder(deck,s,width,side,back);
        V3 foot{.966f,side*(width+.012f),-.266f};
        if (!open) {
            // The corner of the roof projects beyond the header. Sweep the
            // pillar forward so its shoe lands on the cowl, clear of the mirror.
            const V3 top{brow+(highSeat(s)?.080f:.176f),side*rail,rise};
            roofCorner(deck,s,top,foot,brow,side);
        }
        deck.beam(foot,{-.512f,side*width,-.234f},.097f,.055f,hide);
        deck.beam(foot-.047f*side*rightAxis,{-.512f,side*(width-.047f),-.234f},.006f,.004f,welt);
        // Carry the end vents in a shaped dash return.
        const float inset=side*(width-.081f);
        padded(deck.local({.762f,inset,0}),hide,
            {{cabinFloor(s),.024f,.151f,.083f},{-.511f,.009f,.164f,.093f},
             {-.422f,0,.184f,.102f},{-.351f,0,.196f,.104f},
             {-.305f,0,.188f,.104f},{-.265f,.017f,.159f,.093f},
             {-.237f,.032f,.097f,.068f}},20,.47f);
        if (everyday(s.model)) {
            // The tweeter faces inboard from the sail at the foot of the pillar.
            Geo sail=deck.local({.738f,side*(width-.008f),-.233f},side*.73f,-.37f);
            bezel(sail,{},.093f,.066f,.052f,hide,.009f,12);
            recessedFace(sail,{-.003f,0,0},.055f,.055f,suede,
                         s.model==Model::Headland || s.model==Model::Vale?satin:graphite,20,0);
            for (int i=-4;i<=4;++i)
                ink(sail,{-.004f,0,i*.005f},.046f*std::sqrt(1-i*i*.045f),.002f,gunmetal);
        }
        if (s.model==Model::Model3) continue;
        Geo vent=deck.local({.563f,inset,-.354f},side*.057f,-.033f);
        bezel(vent,{.003f,0,0},.158f,.127f,.093f,hide,.011f,20);
        if (shiftLights(s) || open || s.model==Model::Huayra || gated(s) || s.model==Model::Alder) {
            roundVent(vent);
            continue;
        }
        if (angular(s)) {
            jetVent(vent);
            continue;
        }
        recessedFace(vent,{},.119f,.075f,screen,graphite,20);
        louvers(vent,.101f,.012f,5,.026f);
    }
    // A recessed demister grille and the parked wiper at the base of the glass.
    deck.box({.90f,0,-.276f},{.208f,2*width,.057f},suede);
    if (open) return;
    for (int i=-34;i<=34;++i) {
        if (std::abs(i)==12) continue;
        const V3 p{.939f,i*width*.026f,-.247f};
        const V3 a{.024f,i*.00019f,0},b{0,.004f,0};
        deck.quad(p-a-b,p+a-b,p+a+b,p-a+b,Mat{0x0c0e12,.77f});
        const V3 lip=p-a+V3{-.002f,0,.001f};
        deck.quad(lip-b,p-a-b,p-a+b,lip+b,graphite);
    }
    deck.beam({.974f,-.46f,-.242f},{.978f,.32f,-.244f},.014f,.012f,gunmetal);
    deck.beam({.97f,-.061f,-.235f},{.99f,.51f,-.246f},.011f,.009f,suede);
    deck.tube({.99f,.51f,-.255f},{.99f,.51f,-.239f},.015f,gunmetal,12);
}

void hood(Geo deck,const Spec& s,float width,bool panoramic,bool open) {
    // A shallow painted crown carries moving reflections over each wheel.
    const float reach=s.nose-s.eye.x-1.005f;
    const float fall=std::max(.048f,s.eye.z-s.head.z-.302f);
    const float axle=(s.wheelbase*.5f-s.eye.x-.961f)/reach;
    auto crown=[&](float u,float t) {
        const float y=std::abs(t);
        const float x=.961f+reach*u-.132f*t*t*u*u;
        const float span=lerp(width+.050f,.475f*s.width,smooth(0,axle,u))-.042f*smooth(.76f,1.f,u);
        const float distance=std::abs(u-axle)/(u<axle?axle:1.f-axle);
        const float peak=1-smooth(0,1,distance);
        float arch=smooth(.46f,.87f,y)-smooth(.87f,1.f,y);
        float bulge=s.model==Model::Alba?.016f:s.model==Model::Vesper?.050f:.034f;
        if (everyday(s.model)) {
            // Join the parked wiper to the lid's crown and then to the lamps.
            // The taller utility bodies carry a pronounced shoulder over the axle.
            const float mid=(s.panelCenter.x-s.eye.x-.961f)/reach;
            const float center=section(u,{{0,-.259f},{mid,s.panelCenter.z-s.eye.z},{1,s.head.z+.048f-s.eye.z}});
            const float crease=1-smooth(.012f,.132f,std::abs(std::abs(t)-(.71f+.083f*u)));
            const float form=highSeat(s)?.047f:s.model==Model::Model3?.011f:.027f;
            const float relief=form*(.72f*arch+.28f*crease)*peak;
            return V3{x,t*span,center+relief-.012f*t*t};
        } else if (fiveDials(s)) {
            arch=smooth(.56f,.82f,std::abs(t))-smooth(.86f,1.f,std::abs(t));
            bulge=.074f;
        } else if (angular(s)) {
            arch=sat((std::abs(t)-.36f)*2.1f)-sat((std::abs(t)-.87f)/.13f);
            bulge=.025f;
        } else if (shiftLights(s)) {
            bulge=.060f;
        } else if (s.model==Model::Parallax) {
            arch-=.85f*(smooth(.21f,.44f,std::abs(t))-smooth(.44f,.62f,std::abs(t)));
            bulge=.082f;
        } else if (panoramic) {
            // Anchor the fender crowns at the actual axle. The center of the
            // bonnet stays low enough to see the road between the wheel pods.
            const float valley=1-smooth(0,.18f,std::abs(y-.51f));
            const float pod=smooth(.53f,.87f,y)-smooth(.9f,1,y);
            const float clearance=2*s.frontRadius+.047f-s.eye.z+.259f+fall*axle*axle;
            float lift=pod*(.014f+clearance*peak);
            if (s.model==Model::Stingray) {
                const float ridge=1-smooth(0,.12f,std::abs(y-.81f));
                lift+=(.055f*ridge-.031f*valley)*peak;
            } else if (s.model==Model::Monarch) {
                const float dome=1-smooth(0,.22f,std::abs(y-.242f));
                lift+=peak*(.057f*dome-.025f*valley);
            } else if (s.model==Model::Caldera) {
                lift+=(.043f*pod-.102f*valley)*peak;
            } else if (s.model==Model::Relay) {
                lift-=.085f*valley*peak;
            } else if (s.model==Model::Meridian) {
                lift+=(.026f*(1-smooth(0,.32f,y))-.057f*valley)*peak;
            } else if (s.model==Model::Tern) {
                lift+=(.034f*pod-.044f*valley)*peak;
            } else {
                lift+=(.022f*pod-.024f*valley)*peak;
            }
            return V3{x,t*span,-.259f-fall*u*u-.012f*t*t+lift};
        }
        const float center=-.259f-fall*u*u;
        const float clearance=2*s.frontRadius+.045f-s.eye.z-center;
        return V3{x,t*span,center-.012f*t*t+arch*(.016f+std::max(bulge,clearance)*peak)};
    };
    constexpr int rows=12,half=24;
    const int seam=s.panelHalf.y>0?std::clamp(int(std::round(half*s.panelHalf.y/(.475f*s.width))),1,half-1):
                   fiveDials(s)?13:angular(s)?11:15;
    // Keep both shut lines on the fenders when the physical lid lifts away.
    const int removed=open?2*seam-1:0;
    const int stride=2*half+1-removed;
    const auto base=static_cast<std::uint32_t>(deck.mesh.vertices.size());
    for (int i=0;i<=rows;++i) {
        for (int j=-half;j<=half;++j) {
            if (open && std::abs(j)<seam) continue;
            float u=float(i)/rows,t=float(j)/half;
            V3 du=crown(u+.001f,t)-crown(u-.001f,t);
            V3 dt=crown(u,t+.001f)-crown(u,t-.001f);
            auto k=deck.vertex(crown(u,t),cross(du,dt),{u,t},lacquer(s.color));
            if (i && j>-half && !(open && j==seam)) {
                deck.face(k-stride-1,k-1,k);
                deck.face(k-stride-1,k,k-stride);
            }
        }
    }
    // Seat each blade on a mesh row so it follows the fender under pitch.
    // Work in the deck's transformed coordinates just like the crown vertices.
    Geo world{deck.mesh};
    auto vertex=[&](int i,int j) -> const Vertex& {
        return deck.mesh.vertices[base+i*stride+half+j-(j>0?removed:0)];
    };
    if (open) {
        // A dark molded tray with sloping returns to the fenders and nose.
        auto floor=[&](int i,int side) {
            const V3 rim=vertex(i,side*seam).p;
            return lerp(rim,vertex(i,-side*seam).p,.10f)-deck.frame.z*.16f;
        };
        for (int i=0;i<rows;++i) {
            world.quad(floor(i,-1),floor(i+1,-1),floor(i+1,1),floor(i,1),Mat{0x0c0e12,.84f});
            for (int side : {-1,1}) {
                const int a=side>0?i:i+1,b=side>0?i+1:i;
                world.quad(vertex(a,side*seam).p,floor(a,side),floor(b,side),vertex(b,side*seam).p,suede);
            }
        }
        world.quad(vertex(0,seam).p,vertex(0,-seam).p,floor(0,-1),floor(0,1),suede);
        world.quad(vertex(rows,-seam).p,vertex(rows,seam).p,floor(rows,1),floor(rows,-1),suede);
    }
    const int center=int(std::round(axle*rows));
    for (int side : {-1,1}) {
        auto surface=[&](int i,int j) {
            const auto& v=vertex(i,side*j);
            return v.p+v.n*.0016f;
        };
        // A fine shut line separates the lid from the rolled fender edge.
        for (int i=0;i<rows;++i) {
            const V3 a=surface(i,seam),b=surface(i+1,seam);
            world.tube(a,b,.0018f,suede,5,false);
            const V3 edge=surface(i,half),next=surface(i+1,half);
            const V3 fold=deck.frame.vector({0,side*.009f,-.075f});
            if (side>0) world.quad(edge,next,next+fold,edge+fold,lacquer(s.color));
            else world.quad(next,edge,edge+fold,next+fold,lacquer(s.color));
        }
        if (!panoramic || s.model==Model::Stingray) continue;
        if (s.electric) {
            const int rail=s.model==Model::Relay?16:seam==14?13:14;
            if (open && rail<seam) continue;
            for (int i=1;i<rows-2;++i) {
                V3 a=surface(i,rail),b=surface(i+1,rail);
                world.tube(a,b,.0035f,steel(cabinTrim(s)),6,false);
            }
        } else {
            const int inner=s.model==Model::Monarch?9:s.model==Model::Tern?16:18;
            const int count=s.model==Model::Caldera?4:3;
            for (int i=center-1;i<center-1+count;++i) {
                for (int j=open?std::max(inner,seam):inner;j<inner+3;++j) {
                    V3 a=surface(i,j),b=surface(i,j+1);
                    V3 c=lerp(b,surface(i+1,j+1),.36f),d=lerp(a,surface(i+1,j),.36f);
                    if (side<0) { std::swap(a,b); std::swap(c,d); }
                    world.quad(a,d,c,b,suede);
                    world.beam(a,b,.009f,.005f,graphite);
                }
            }
        }
    }
}

void everydayDash(Geo deck,const Spec& s,float width) {
    const Mat light=lit(cabinTrim(s),.93f);
    Geo band=deck.local({.632f,0,-.349f},0,-.228f);
    if (s.model==Model::Civic) {
        // A continuous hexagonal vent. Draw the three shared edges of each
        // cell once, with the knobs and the polished rails standing proud.
        Geo mesh=band.local({0,.211f,0});
        bezel(mesh,{},.776f,.061f,.095f,screen,.003f,32);
        constexpr float radius=.007f,pitch=.01212436f;
        for (int j=-1;j<=1;++j) {
            for (int i=-29;i<=29;++i) {
                const V3 p{-.001f,(i+(j?.5f:0.f))*pitch,j*1.5f*radius};
                for (int edge=0;edge<3;++edge) {
                    const V2 d=dir((edge+.5f)*Pi/3);
                    const V3 a=p+V3{0,d.x,d.y}*radius;
                    const V2 e=dir((edge+1.5f)*Pi/3);
                    const V3 b=p+V3{0,e.x,e.y}*radius;
                    const V3 n=unit(cross(forwardAxis,b-a))*.00072f;
                    mesh.quad(a-n,a+n,b+n,b-n,graphite);
                }
            }
        }
        Geo hazard=mesh.local({-.008f,-.211f,0});
        bezel(hazard,{},.045f,.039f,.012f,hide,.003f,12);
        for (int i=0;i<3;++i) {
            Geo edge=hazard.local(V3{},0,0,i*Tau/3);
            edge.quad({-.001f,-.0121f,-.007f},{-.001f,-.0078f,-.0045f},
                      {-.001f,.0078f,-.0045f},{-.001f,.0121f,-.007f},dialRed);
        }
        for (float side : {-1.f,1.f}) {
            mesh.box({-.001f,0,.023f*side},{.009f,.732f,.003f},satin);
            const V3 tab{-.011f,-.211f+.092f*side,0};
            mesh.tube(tab+.011f*forwardAxis,tab,.008f,gunmetal,12);
            mesh.box(tab,{.007f,.029f,.010f},machined);
        }
    } else if (s.model==Model::Model3) {
        const float span=width*1.87f;
        bezel(band,{},span,.092f,.128f,upholstery(s),.005f,32);
        bezel(band,{-.003f,0,.027f},span-.036f,.019f,.018f,screen,.002f,32);
        ink(band,{-.005f,0,.016f},span-.085f,.0025f,light);
    } else if (s.model==Model::RAV4) {
        Geo shelf=band.local({0,.365f,-.010f});
        bezel(shelf,{},.429f,.103f,.123f,upholstery(s),.009f);
        recessedFace(shelf,{-.004f,0,.005f},.378f,.065f,suede,steel(cabinTrim(s)));
        shelf.box({-.022f,0,-.028f},{.051f,.340f,.010f},hide);
        ink(shelf,{-.049f,0,-.028f},.33f,.003f,light);
        for (float side : {-1.f,1.f}) {
            Geo vent=band.local({-.019f,.064f*side,-.016f});
            bezel(vent,{},.122f,.038f,.115f,gunmetal);
            bezel(vent,{-.002f,0,0},.111f,.032f,.007f,screen,.002f);
            louvers(vent.local({-.002f,0,0}),.101f,.009f,3,.026f);
        }
    } else if (s.model==Model::Alder) {
        for (float side : {-1.f,1.f}) {
            Geo vent=band.local({-.025f,.144f*side,.018f});
            roundVent(vent);
            vent.torus({-.005f,0,0},forwardAxis,.046f,.0015f,light,32,5);
            for (int i=-3;i<=3;++i) {
                Geo rib=vent.local(V3{},0,0,i*.24f);
                rib.box({-.002f,side*.044f,0},{.007f,.003f,.003f},satin);
            }
        }
    } else if (s.model==Model::Vale) {
        // A curved leather return under the glass, traced by a fine light strip.
        const auto edge=[](float t) { return bezier({.616f,-.171f,-.331f},{.597f,.198f,-.438f},
                                                  {.656f,.398f,-.283f},{.673f,.61f,-.306f},t); };
        const auto ribbon=[&](V2 top,V2 bottom,Mat finish) {
            skin(deck,finish,20,1,[&](float u,float v) {
                const V2 p=lerp(top,bottom,v);
                return edge(u)+V3{p.x,0,p.y};
            });
        };
        const Mat leather=upholstery(s);
        ribbon({.100f,.018f},{-.045f,.018f},leather);
        ribbon({-.045f,.018f},{-.051f,.013f},leather);
        ribbon({-.051f,.013f},{-.051f,.010f},light);
        ribbon({-.051f,.010f},{-.051f,.005f},leather);
        ribbon({-.051f,.005f},{-.047f,.003f},gunmetal);
        ribbon({-.047f,.003f},{-.047f,-.002f},screen);
        ribbon({-.047f,-.002f},{-.052f,-.002f},gunmetal);
        ribbon({-.052f,-.002f},{-.052f,-.004f},satin);
        ribbon({-.052f,-.004f},{-.047f,-.004f},gunmetal);
        ribbon({-.047f,-.004f},{-.047f,-.009f},screen);
        ribbon({-.047f,-.009f},{-.051f,-.011f},gunmetal);
        ribbon({-.051f,-.011f},{-.046f,-.017f},leather);
        ribbon({-.046f,-.017f},{.100f,-.017f},leather);
        for (float end : {0.f,1.f})
            deck.box(edge(end)+V3{.024f,0,0},{.153f,.004f,.037f},gunmetal);
    } else {
        Geo veneer=band.local({0,.240f,-.008f});
        bezel(veneer,{},.827f,.095f,.106f,Mat{0x543628,.47f},.008f,32);
        for (int i=-4;i<=4;++i)
            veneer.beam({-.001f,-.367f,i*.007f},{-.001f,.365f,i*.007f+.003f*std::sin(2.f*i)},
                        .001f,.001f,i%3?Mat{0x684835}:Mat{0x44271a});
        ink(veneer,{-.002f,0,.036f},.727f,.002f,light);
        for (float side : {-1.f,1.f}) {
            Geo vent=band.local({-.018f,.077f*side,-.003f});
            bezel(vent,{},.146f,.047f,.120f,gunmetal);
            louvers(vent,.127f,.010f,3,.024f);
        }
    }
}

void dashSkin(Geo g,const Spec& s,float width,float floorZ,bool cockpit) {
    Mat leather{s.model==Model::Alba?0x57463au:sportTrim(s)?0x22252bu:0x343841u,.61f,0,.11f};
    if (s.model==Model::Monarch) leather={0x512935,.52f,0,.13f};
    if (s.model==Model::Meridian) leather={0x1e3934,.51f,0,.13f};
    if (s.model==Model::Tern) leather={0x172c31,.64f,0,.12f};
    if (s.model==Model::Relay) leather={0x142132,.64f,0,.14f};
    if (s.model==Model::Chiron) leather={0x252337,.47f,0,.12f};
    if (s.model==Model::Huayra) leather={0x49241d,.53f,0,.12f};
    if (s.model==Model::F40) leather=suede;
    if (everyday(s.model)) leather={mixColor(0x20232a,upholstery(s).color,.15f),.69f,0,.1f};
    const Mat thread=cabinThread(s);
    const std::array<float,4> lower{-.434f,-.021f,.152f,width};
    const std::array<float,4> upper{-.337f,0,.125f,width};
    const std::array<float,4> shoulder{-.278f,.02f,.13f,width*.94f};
    const std::array<float,4> crown{-.249f,.012f,.084f,width*.84f};
    constexpr int sides=20;
    constexpr float square=.47f;
    const std::array<float,4> knee{-.531f,0,.118f,width};
    padded(g,leather,{{floorZ,0,.119f,width*.97f},knee,
           lower,upper,shoulder,crown},sides,square);
    if (cockpit && s.model!=Model::McLarenF1) {
        // Trace the glovebox shut line across the same two facets as the
        // knee pad so that the far edge stays flush in a sideways glance.
        auto edge=[&](const std::array<float,4>& row,float u) {
            const int i=u<1?10:9;
            return lerp(padPoint(row,Tau*i/sides,square),padPoint(row,Tau*(i-1)/sides,square),
                        u-(10-i))-forwardAxis*.001f;
        };
        for (const auto& row : {lower,knee}) {
            const V3 mid=edge(row,1);
            g.tube(edge(row,.65f),mid,.002f,suede,6,false);
            g.tube(mid,edge(row,1.81f),.002f,suede,6,false);
        }
        for (float u : {.65f,1.81f})
            g.tube(edge(lower,u),edge(knee,u),.002f,suede,6,false);
        Geo pull=g.local(lerp(edge(lower,1.23f),edge(knee,1.23f),.31f)-forwardAxis*.004f,.06f,.51f);
        bezel(pull,{},.108f,.027f,.017f,suede);
        if (s.model!=Model::Model3) ink(pull,{-.001f,0,.003f},.076f,.004f,satin);
    }

    // Seat the chamfered inlay in the same leather sections, including the
    // turn back toward each door. Both returns tuck under the surface.
    auto inlay=[&](int i) {
        const float a=Tau*i/sides;
        const V3 top=padPoint(upper,a,square),base=padPoint(lower,a,square);
        const V3 center=lerp(top,base,.2f);
        const V3 rise=(top-base)/(top.z-base.z);
        const V3 lip=center-forwardAxis*.0035f,back=center+forwardAxis*.0015f;
        return std::array{back+rise*.0035f,lip+rise*.002f,lip-rise*.002f,back-rise*.0035f};
    };
    const Mat trim=steel(cabinTrim(s));
    auto start=inlay(7);
    g.quad(start[3],start[2],start[1],start[0],gunmetal);
    for (int i=7;i<13;++i) {
        const auto next=inlay(i+1);
        for (int j=0;j<3;++j)
            g.quad(start[j],start[j+1],next[j+1],next[j],j==2?gunmetal:trim);
        start=next;

        // Follow the sloped shoulder of the leather, just below the turned edge.
        const float a=Tau*i/sides,b=Tau*(i+1)/sides;
        const V3 top=padPoint(crown,a,square),end=padPoint(crown,b,square);
        const V3 low=padPoint(shoulder,a,square),tip=padPoint(shoulder,b,square);
        const int stitches=int(len(end-top)/.009f);
        // Split at the same diagonal as ringSurface.
        auto seam=[&](float u,float drop) {
            V3 p=u+drop<=1 ? top+(end-top)*u+(low-top)*drop
                           : tip+(low-tip)*(1-u)+(end-tip)*(1-drop);
            return p+V3{-.0006f,0,.0006f};
        };
        for (int j=0;j<stitches;++j) {
            const float u=float(j)/stitches,v=(j+.64f)/stitches;
            g.quad(seam(u,.28f),seam(v,.28f),seam(v,.23f),seam(u,.23f),thread);
            if (sportTrim(s))
                g.quad(seam(u,.44f),seam(v,.44f),seam(v,.39f),seam(u,.39f),thread);
        }
    }
    g.quad(start[0],start[1],start[2],start[3],gunmetal);
}

void rolloverHoops(Geo deck,const Spec& s,float width) {
    deck.box({-.419f,0,-.285f},{.23f,2*width,.116f},suede);
    for (float side : {-1.f,1.f}) {
        Geo hoop=deck.local({-.351f,side*s.eye.y,s.height-s.eye.z-.167f});
        constexpr float radius=.132f;
        for (float leg : {-radius,radius}) {
            hoop.tube({0,leg,-.20f},{0,leg,.016f},.019f,graphite,12,false);
            hoop.tube({0,leg,-.16f},{0,leg,-.136f},.028f,gunmetal,12);
        }
        skin(hoop,graphite,20,12,[](float u,float v) {
            const V2 d=dir(Pi*u),sectionDir=dir(Tau*v);
            const float r=radius+.019f*sectionDir.x;
            return V3{.019f*sectionDir.y,r*d.x,.016f+r*d.y};
        });
    }
}

float frontSeatZ(const Spec& s) {
    return s.model==Model::Alba?-.68f:everyday(s.model)?-.656f:-.632f;
}

// Floor, seats, doors, dashboard and instruments, around the driver's eye.
void furnishings(Geo g,const Spec& s,float sideWidth,bool cockpit) {
    Geo deck=g.local({s.eye.x,0,s.eye.z});
    const bool gt=s.model==Model::Alba;
    const float floorZ=cabinFloor(s);
    const bool center=s.model==Model::McLarenF1;
    if (!everyday(s.model))
        deck.box({gt?-.049f:center?.058f:.145f,0,floorZ},{gt?1.974f:center?1.384f:1.21f,2*sideWidth,.044f},suede);
    if (center) bucketSeat(deck.local({.046f,0,frontSeatZ(s)}),s,false);
    if (everyday(s.model)) {
        passengerBench(deck.local({-.28f*s.wheelbase,0,-.686f}),s,false);
        if (s.model==Model::Headland) passengerBench(deck.local({-1.478f,0,-.700f}),s,true);
    }
    for (float side : {-1.f,1.f}) {
        if (!center && (side<0 || s.eye.y<-.25f))
            bucketSeat(deck.local({.046f,side*(-s.eye.y),frontSeatZ(s)}),s,false);
        if (center) bucketSeat(deck.local({-.231f,side*.468f,-.646f}),s,true);
        if (gt) bucketSeat(deck.local({-.729f,side*.352f,-.71f}),s,true);
        doorTrim(deck.local({.094f,side*sideWidth,gt?-.483f:yoke(s)?-.471f:-.441f},side*Pi*.5f),s,cockpit);
        if (!cockpit) continue;
        const float seatY=side*(center?.468f:-s.eye.y);
        const V3 latch{center?-.225f:.014f,seatY-side*(center?.20f:.226f),frontSeatZ(s)+.119f};
        deck.beam(latch-V3{.044f,0,.139f},latch,.028f,.024f,gunmetal);
        deck.box(latch,{.057f,.034f,.073f},hide);
        deck.box(latch+Up*.037f,{.038f,.022f,.006f},Mat{0xaa3630,.55f});
        const float half=center?.173f:.186f;
        Geo mat=deck.local({.438f,seatY,floorZ+.027f});
        padded(mat,Mat{0x24252b,.92f},{{-.006f,0,.258f,half},{0,0,.254f,half-.003f}},20,.48f);
        for (int i=0;i<20;++i) {
            const auto hem=[&](int j) {return padPoint({0,0,.244f,half-.012f},Tau*j/20,.48f);};
            mat.tube(hem(i),hem(i+1),.0025f,hide,6,false);
        }
        for (int i=-4;i<=4;++i)
            mat.box({.081f+i*.017f,0,.001f},{.008f,.245f,.004f},rubber());
    }
    // Pull the dash skin forward below the binnacle to clear the bottom
    // edge of the inclined display, then wrap the ends back to the doors.
    dashSkin(deck.local({.831f,0,0}),s,sideWidth,floorZ,cockpit);
    if (everyday(s.model)) {
        everydayDash(deck,s,sideWidth);
        displayGlass(g.local(centerScreen(s)),s);
    }
    console(deck,s,floorZ);
    carCluster(g.local(clusterMount(s)),s);
    column(g.local(columnMount(s)),s);
}

bool panoramic(const Spec& s) {
    return trackWheel(s) || splitPower(s) || s.model==Model::Monarch || s.model==Model::Stingray;
}

float cabinWidth(const Spec& s) {
    if (everyday(s.model)) return s.width*.387f;
    if (s.model==Model::McLarenF1) return .736f;
    return panoramic(s)?s.width*(s.model==Model::Caldera?.328f:.354f):s.model==Model::Alba?.733f:yoke(s)?.614f:.698f;
}

void carInterior(Geo g,const Spec& s,bool open) {
    Geo deck=g.local({s.eye.x,0,s.eye.z});
    const float sideWidth=cabinWidth(s);
    windshieldTrim(deck,s,sideWidth);
    if (s.model==Model::Tern) rolloverHoops(deck,s,sideWidth);
    hood(deck,s,sideWidth,panoramic(s),open);
    furnishings(g,s,sideWidth,true);
    if (s.model==Model::McLarenF1 || everyday(s.model)) return;
    Geo vent=deck.local({.703f,-s.eye.y,-.307f},.064f,-.285f);
    if (angular(s) || s.model==Model::Parallax || s.model==Model::Caldera) {
        for (float side : {-1.f,1.f})
            jetVent(vent.local({0,.053f*side,0}));
    } else if (!shiftLights(s) && s.model!=Model::Huayra) {
        bezel(vent,{},.301f,.054f,.072f,suede,.005f);
        louvers(vent,.259f,.011f,3,.033f);
    }
}

V3 riderHip(const Spec& s) {
    if (s.seatHeight>0) return {-.19f*s.wheelbase,0,s.seatHeight+.096f};
    if (s.model==Model::GoldWing) return {-.238f,0,.842f};
    return s.electric?V3{-.256f,0,.851f}:V3{-.289f,0,.91f};
}

// Both the control hardware and the rider use this swept grip frame.
Frame handHold(const Spec& s,float side) {
    if (s.seatHeight>0) {
        // Pull the grips back on long frames so the outside elbow can
        // still follow the steering head through a low-speed turn.
        const bool cruiser=s.category=="Cruiser", high=upright(s);
        const float reach=cruiser?.549f:high?.615f:.697f;
        const float span=cruiser?.357f:high?.328f:.283f;
        const float rise=cruiser?.094f:high?.08f:.049f;
        return pose({riderHip(s).x+reach,side*span,bikeHeadstock(s).origin.z+rise},
                    side*(cruiser?.43f:high?.32f:.23f),0,side*(high?.06f:.13f));
    }
    if (s.model==Model::GoldWing) return pose({.318f,.375f*side,1.025f},side*.39f,0,side*.06f);
    if (s.model==Model::Marlin) return pose({.450f,.301f*side,1.016f},side*.34f,0,side*.08f);
    return s.electric ? pose({.46f,.313f*side,1.021f},side*.38f,0,side*.06f)
                      : pose({.443f,.278f*side,1.047f},side*.22f,0,side*.13f);
}

void switchgear(Geo g,const Spec& s,float side) {
    const V3 out=rightAxis*side;
    g.tube(-.068f*out,.065f*out,.017f,rubber(),12,false);
    g.tube(out*.064f,out*.076f,.018f,gunmetal,10);
    g.tube(out*.076f,out*.078f,.012f,satin,8);
    g.cone(-.069f*out,-.062f*out,.025f,.016f,graphite,12,false);
    Geo housing=along(g,-.106f*out,{});
    padded(housing,hide,{{0,0,.024f,.024f},{.004f,0,.03f,.029f},
           {.034f,0,.03f,.029f},{.039f,0,.025f,.025f}},12,.13f);

    // Set the switch faces into a common rubber gaiter under the thumb.
    Geo pod=g.local(-.086f*out,0,-.55f);
    bezel(pod,{-.032f,0,0},.033f,.029f,.012f,suede,.002f,8);
    const Mat mark=s.model==Model::Marlin?amber:s.electric?aqua:dialInk;
    if (side>0) {
        Geo rocker=pod.local({-.036f,0,0},0,-.14f);
        bezel(rocker,{},.027f,.024f,.009f,s.electric?graphite:Mat{0xc53728,.36f},.0025f,12);
        auto arc=[](int i,float r) {
            V2 d=dir(.61f+i*(Tau-1.22f)/12);
            return V3{-.0004f,r*d.y,r*d.x-.0007f};
        };
        for (int i=0;i<12;++i)
            rocker.quad(arc(i,.006f),arc(i+1,.006f),arc(i+1,.0045f),arc(i,.0045f),mark);
        ink(rocker,{-.0004f,0,.004f},.0017f,.006f,mark);
    } else {
        thumbwheel(pod.local(V3{},0,0,Pi*.5f),{-.034f,0,0});
        for (float h : {-1.f,1.f})
            pod.tri({-.0324f,.010f*h,-.003f*h},{-.0324f,.010f*h,.003f*h},{-.0324f,.0137f*h,0},mark);
    }
    bezel(g.local({-.023f,-.085f*side,-.026f},0,.47f),{},.023f,.013f,.019f,gunmetal,.002f,8);

    // The touring DCT has shift paddles under the left pod, no clutch lever.
    if (s.model==Model::GoldWing && side<0) {
        for (float direction : {-1.f,1.f}) {
            Geo paddle=g.local({.023f,.093f,direction*.024f},0,-direction*.44f);
            bezel(paddle,{},.045f,.016f,.016f,graphite,.002f,8);
            legend(paddle,{-.0005f,0,0},direction>0?"+":"-",.011f);
        }
        return;
    }

    if (s.seatHeight>0 && s.electric && side<0) return;
    V3 pivot{.056f,-.102f*side,.003f}, bend{.074f,-.051f*side,0};
    V3 tip{.068f,side*(s.model==Model::GoldWing?.046f:s.electric?.026f:.059f),-.013f};
    g.beam(-.11f*out,pivot,.019f,.025f,gunmetal);
    g.tube(pivot-.015f*Up,pivot+.014f*Up,.013f,machined,12);
    g.tube(pivot+.014f*Up,pivot+.017f*Up,.008f,graphite,6);
    g.beam(pivot,bend,.017f,.01f,satin);
    g.cone(bend,tip,.009f,.005f,satin,8);
    g.ellipsoid(tip,{.009f,.009f,.009f},satin,8,4);
    if (side>0 && !s.electric) {
        const V3 tank{.052f,-.119f,.022f};
        g.beam(pivot,tank,.012f,.009f,gunmetal);
        // Keep the cup upright despite the downward sweep of the grip.
        const Frame hand=handHold(s,side);
        Geo cup=along(g,tank,tank+V3{hand.x.z,hand.y.z,hand.z.z});
        if (s.model==Model::GoldWing) {
            padded(cup,gunmetal,{{-.018f,0,.016f,.031f},{-.010f,0,.020f,.034f},
                   {.023f,0,.021f,.034f},{.026f,0,.019f,.032f}},12,.46f);
            padded(cup,graphite,{{.025f,0,.021f,.034f},{.029f,0,.021f,.034f},
                   {.031f,0,.019f,.032f}},12,.46f);
            for (float y : {-.024f,.024f}) {
                cup.tube({0,y,.031f},{0,y,.032f},.0042f,satin,10);
                cup.box({0,y,.0321f},{.005f,.0012f,.0003f},suede,.22f);
            }
            for (int i=-2;i<=2;++i) cup.box({i*.005f,0,.0314f},{.002f,.031f,.001f},gunmetal);
            return;
        }
        cup.cone({0,0,-.005f},{0,0,.004f},.015f,.021f,graphite,16);
        cup.cone({0,0,.004f},{0,0,.028f},.021f,.022f,Mat{0xd29451,.32f,.03f,.17f},16,false);
        cup.cone({0,0,.028f},{0,0,.040f},.022f,.0225f,Mat{0xefdfbe,.42f,.03f,.13f},16,false);
        // Wrap both fill marks around the facets of the tapered reservoir.
        for (float z : {.013f,.032f}) {
            auto tick=[&](int i,float h) {
                return V3{dir(Pi+i*Tau/16)*(.0214f+(h-.004f)/24),h};
            };
            for (int i=-1;i<1;++i)
                cup.quad(tick(i,z),tick(i+1,z),tick(i+1,z+.0016f),tick(i,z+.0016f),hide);
        }
        // Fluted screw cap with a rolled shoulder and an inset top.
        auto lid=[](int i,int j) {
            constexpr float z[]={.039f,.046f,.049f,.048f};
            constexpr float r[]={.0235f,.025f,.021f,.016f};
            return V3{dir(Tau*i/24)*(r[j]-(j==1 && i%2?.002f:0.f)),z[j]};
        };
        ringSurface(cup,24,4,lid,[](int i,int j) {
            return j==3 || (j<2 && i%2)?suede:gunmetal;
        });
    }
}

Frame barTurn(const Spec& s,float angle) {
    const Frame pivot=bikeHeadstock(s);
    return pivot.compose(pose({},angle)).compose(pose({},0,-rakeAngle(s)))
                .compose(pose(-pivot.origin,0));
}

// The Gold Wing already carries the twin clocks, windscreen and fairing.
// Mount only the rider-facing switch panel and speaker grilles on that shell.
void touringControls(Geo g,const Spec& s) {
    const Mat paint=lacquer(s.color);
    Geo cover=g.local({.340f,0,.952f},0,-1.34f);
    bezel(cover,{},.255f,.247f,.096f,paint,.012f,20);
    bezel(cover,{-.004f,0,0},.215f,.236f,.014f,gunmetal,.006f,16);
    recessedFace(cover,{-.008f,0,.023f},.181f,.161f,hide,satin,12);
    rotaryControl(cover.local({-.013f,0,.030f}),.028f,dialInk);
    for (float side : {-1.f,1.f}) {
        Geo grille=g.local({.539f,.253f*side,1.034f},side*.18f,-.32f,side*.31f);
        bezel(grille,{},.105f,.123f,.065f,gunmetal,.007f,12);
        recessedFace(grille,{-.003f,0,0},.087f,.101f,suede,satin,12);
        for (int j=-6;j<=6;++j) {
            const float h=j*.0065f;
            const float w=.036f-.00038f*j*j;
            grille.beam({-.005f,-w,h},{-.005f,w,h},.002f,.0025f,graphite);
        }
    }
}

void clusterStay(Geo g,const Frame& pivot,const Frame& mount,float side) {
    const V3 anchor=mount.point({.035f,.067f*side,-.026f});
    g.tube(pivot.point({0,.064f*side,-.074f}),anchor,.012f,gunmetal,12);
}

void bars(Geo g,const Spec& s) {
    const Frame pivot=bikeHeadstock(s);
    const Mat finish{s.model==Model::Brontide?0xc59249u:s.electric?s.color:0x969d9fu,.3f,.76f,.07f};
    Geo clamp=g.local(pivot);
    // Mill a waist between the steering stem and each fork boss.
    auto bridge=[](int i,int j) {
        constexpr V2 section[]={{0,.042f},{.018f,.040f},{.043f,.033f},{.054f,.032f},
                                {.085f,.040f},{.103f,.040f},{.12f,.034f},{.132f,.017f}};
        const auto [y,r]=section[std::abs(j-7)];
        const V2 profile[]={{r,.016f},{r,-.013f},{r-.006f,-.019f},{.006f-r,-.019f},
                            {-r,-.013f},{-r,.016f},{.005f-r,.021f},{.01f-r,.022f},
                            {r-.01f,.022f},{r-.005f,.021f}};
        return V3{profile[i].x,j<7?-y:y,profile[i].y};
    };
    ringSurface(clamp,10,15,bridge,[&](int i,int) {
        return i==6 || i==9 ? (s.electric?finish:satin) : graphite;
    },true,rightAxis,rightAxis);
    clamp.cone({0,0,.021f},{0,0,.026f},.032f,.029f,suede,16);
    // Electric machines carry a sealed steering stem.
    if (s.electric) {
        padded(clamp,finish,{{.025f,0,.026f,.026f},{.031f,0,.022f,.022f},
                             {.032f,0,.019f,.019f}},16,0);
        // Opposed holes for a pin spanner.
        for (float side : {-1.f,1.f}) {
            const V3 pin{.008f*side,.010f*side,.0323f};
            clamp.cone(pin-.001f*Up,pin,.004f,.0024f,suede,6);
        }
    } else {
        auto nut=[](int i,int j) {
            constexpr float z[]={.025f,.025f,.034f,.036f,.036f,.034f,.025f};
            constexpr float r[]={.010f,.023f,.023f,.019f,.012f,.010f,.010f};
            const float flat=(j==1 || j==2) && i%2 ? .8660254f : 1.f;
            return V3{dir(Tau*i/12)*(r[j]*flat),z[j]};
        };
        ringSurface(clamp,12,7,nut,[](int,int j){return j>=5 || j==0?suede:machined;},false);
    }
    for (float side : {-1.f,1.f}) {
        Frame hand=handHold(s,side);
        V3 bolt{s.electric?0.f:.006f,.096f*side,0};
        clamp.tube(bolt-.108f*Up,bolt+.026f*Up,.03f,finish,16);
        clamp.cone(bolt+.026f*Up,bolt+.031f*Up,.025f,.021f,gunmetal,12);
        clamp.tube(bolt+.031f*Up,bolt+.036f*Up,.014f,
                   Mat{s.model==Model::Marlin?0xdf8d46u:s.electric?0x578c92u:0xc19454u,.29f,.73f,.14f},6);
        clamp.tube(bolt+.036f*Up,bolt+.038f*Up,.008f,machined,10);
        clamp.box(bolt+.0383f*Up,{.012f,.002f,.001f},suede,side*.61f);
        clamp.beam(bolt+V3{-.022f,0,.0265f},bolt+V3{-.029f,0,.0265f},.002f,.0015f,hide);

        // Sweep the clip-on outboard of the adjuster and into the grip socket.
        const V3 block=pivot.point({.012f,.116f*side,-.005f});
        const V3 riser=hand.point({0,-.151f*side,0});
        const V3 socket=hand.point({0,-.101f*side,0});
        const V3 a=lerp(riser,block,.44f),b=lerp(riser,socket,.52f);
        auto elbow=[&](float t){return lerp(lerp(a,riser,t),lerp(riser,b,t),t);};
        const V3 path[]={block,a,elbow(.33f),elbow(.67f),b,socket};
        auto bend=[&](int i,int j) {
            constexpr float radius[]={.021f,.017f,.016f,.015f,.015f,.015f};
            const V3 axis=unit(path[std::min(j+1,5)]-path[std::max(j-1,0)]);
            const V3 y=unit(cross(axis,forwardAxis));
            const V2 d=dir(Tau*i/10);
            return path[j]+radius[j]*(d.x*cross(y,axis)+d.y*y);
        };
        ringSurface(g,10,6,bend,[&](int,int j){return (s.electric && j<4) || s.model==Model::GoldWing?finish:gunmetal;},
                    true,unit(riser-block),hand.y*side);
        g.cone(hand.point({0,-.121f*side,0}),hand.point({0,-.105f*side,0}),.014f,.018f,finish,10,false);
        g.tube(pivot.point(bolt-.082f*Up),hand.point({.04f,-.102f*side,0}),.005f,suede,6,false);
        switchgear(g.local(hand),s,side);
    }
}


V3 footRest(const Spec& s,float side) {
    if (s.seatHeight>0) {
        const bool cruiser=s.category=="Cruiser", high=upright(s);
        const float reach=cruiser?.38f:high?.149f:.056f;
        const float width=(cruiser?.151f:.137f)+s.bikeSection(false);
        return {riderHip(s).x+reach,side*width,s.seatHeight-(cruiser?.489f:high?.513f:.467f)};
    }
    if (s.model==Model::GoldWing) return {.041f,.302f*side,.255f};
    return s.electric?V3{-.105f,.235f*side,.305f}:V3{-.213f,.233f*side,.363f};
}

void pegs(Geo g,const Spec& s) {
    for (float side : {-1.f,1.f}) {
        V3 p=footRest(s,side), out=rightAxis*side;
        V3 mount=p-.059f*out;
        g.beam(mount,mount+V3{-.112f,-.051f*side,.064f},.026f,.038f,gunmetal);
        g.beam(mount,mount+V3{.052f,-.057f*side,.132f},.021f,.028f,satin);
        if (s.model==Model::GoldWing) {
            Geo step=g.local(p);
            padded(step,satin,{{-.017f,0,.057f,.060f},{-.01f,0,.067f,.066f},{.004f,0,.066f,.066f}},12,.4f);
            for (int j=-3;j<=3;++j)
                step.box({j*.015f,0,.008f},{.012f,.117f-.004f*j*j,.009f},rubber());
            continue;
        }
        g.tube(mount,p+.05f*out,.013f,gunmetal,10);
        g.tube(p+.05f*out,p+.056f*out,.016f,satin,10);
    }
}

constexpr Mat suit{0x252934,.56f}, armor{0x11151d,.35f,.08f}, welt{0xdcd7c5,.48f};

constexpr Mat gloveHide{0x303139,.43f,0,.16f}, gloveGrip{0x191b22,.69f,0,.12f};
constexpr Mat gloveEdge{0x515461,.51f,0,.17f}, threadTan{0xc09264,.54f,0,.27f};
constexpr V3 driverWrist{-.078f,.03f,-.009f};

// Sew along the actual edges of the loft so the thread follows flexion at each joint.
template<class Point>
void gloveSeam(Geo g,Point point,int edge,int first,int last) {
    auto raised=[&](int j,float width) {
        const V3 p=point(edge,j);
        const V3 across=unit(point(edge+1,j)-point(edge-1,j));
        const V3 normal=unit(cross(across,point(edge,j+1)-point(edge,j-1)));
        return p+normal*.00055f+across*width;
    };
    for (int j=first;j<last;++j) {
        auto strip=[&](float a,float b,float w,float half,Mat m) {
            auto at=[&](float u,float v) {return lerp(raised(j,v),raised(j+1,v),u);};
            g.quad(at(a,w-half),at(a,w+half),at(b,w+half),at(b,w-half),m);
        };
        strip(0,1,0,.00092f,gloveEdge);
        strip(.1f,.72f,-.0021f,.00042f,threadTan);
    }
}

// Sweep the four fingers around the outer shoulder and behind the rim.
// The thumb comes up the driver's side, resting just above the switch pod.
void gloveDigit(Geo g,std::span<const std::array<float,4>> rows,bool thumb) {
    const int count=int(rows.size()), sides=thumb?12:6;
    auto center=[&](int j) {
        const auto& p=rows[j];
        return V3{p[0],p[1],p[2]};
    };
    auto tangent=[&](int j) {
        return unit(center(std::min(count-1,j+1))-center(std::max(0,j-1)));
    };
    auto point=[&](int i,int j) {
        const V3 axis=tangent(j), out=unit(cross(thumb?rightAxis:Up,axis));
        const V2 d=dir(i*Tau/sides);
        return center(j)+rows[j][3]*(out*d.x+cross(axis,out)*(d.y*(thumb?1.f:.91f)));
    };
    auto finish=[&](int i,int j) {
        if (thumb) return i>=4 && i<=7 ? gloveHide : gloveGrip;
        if ((i>=2 && i<=4) || j==3 || j==6) return gloveGrip;
        return gloveHide;
    };
    ringSurface(g,sides,count,point,finish,true,tangent(0),tangent(count-1));
    if (thumb) gloveSeam(g,point,7,1,count-2);
}

} // namespace

void steeringGlove(Geo g) {
    // Right hand, relative to the rim centreline. Broad at the metacarpals,
    // flattened against the leather, with a lower heel on the little finger side.
    constexpr V3 centers[]={
        driverWrist-.014f*forwardAxis,driverWrist,{-.066f,.026f,-.002f},
        {-.053f,.021f,.003f},{-.038f,.019f,.008f},{-.026f,.022f,.012f},
        {-.016f,.028f,.014f},{-.007f,.031f,.015f},{.001f,.031f,.015f}};
    constexpr V2 radii[]={{.023f,.026f},{.029f,.033f},{.030f,.039f},
        {.031f,.043f},{.029f,.046f},{.025f,.047f},{.019f,.046f},{.014f,.043f},{.009f,.037f}};
    auto palm=[&](int i,int j) {
        const V2 d=dir(Tau*i/16);
        return centers[j]+V3{0,radii[j].x*d.x*(1+.23f*d.y*d.y),
                             radii[j].y*d.y*(1+.23f*d.x*d.x)};
    };
    ringSurface(g,16,int(std::size(centers)),palm,[](int i,int j) {
        if (i>=6 && i<=12) return gloveGrip;
        return j==2 || j==6 ? gloveGrip : gloveHide;
    },true,forwardAxis,forwardAxis);
    gloveSeam(g,palm,5,1,7);

    constexpr float heights[]={.046f,.023f,.001f,-.019f};
    constexpr float sizes[]={1.f,1.03f,.96f,.85f};
    for (int i=0;i<4;++i) {
        const float z=heights[i], r=.0122f*sizes[i], tip=.018f-.002f*i;
        const std::array<float,4> finger[]={
            {-.021f,.031f,z-.004f,r},{-.007f,.032f,z,r*1.07f},{.004f,.031f,z,r},
            {.014f,.026f,z-.001f,r*.91f},{.023f,.019f,z-.002f,r*.97f},
            {.029f,.006f,z-.003f,r*.92f},{.029f,-.004f,z-.004f,r*.81f},
            {.024f,-tip+.004f,z-.005f,r*.84f},{.019f,-tip,z-.005f,r*.64f},
            {.016f,-tip-.002f,z-.005f,r*.33f}};
        gloveDigit(g,finger,false);
    }
    constexpr std::array<float,4> thumb[]={
        {-.071f,.021f,-.009f,.018f},{-.060f,.011f,.001f,.022f},
        {-.051f,.002f,.011f,.023f},{-.044f,-.007f,.021f,.021f},
        {-.036f,-.014f,.029f,.018f},{-.031f,-.018f,.037f,.0155f},
        {-.027f,-.020f,.043f,.014f},{-.023f,-.022f,.049f,.0148f},
        {-.018f,-.023f,.056f,.0135f},{-.013f,-.023f,.061f,.010f},
        {-.010f,-.022f,.064f,.005f}};
    gloveDigit(g,thumb,true);
}

namespace {

// Bend the flat pattern onto the same polygonal centreline as the wheel.
// Mirror once, including winding and the inverse-transpose of the bend.
const Mesh& fittedGlove(bool squared,float side) {
    static thread_local std::array<Mesh,4> gloves;
    Mesh& glove=gloves[2*int(squared)+int(side>0)];
    if (!glove.empty()) return glove;
    steeringGlove({glove});
    std::array<V3,rimSegments/4+1> rim;
    for (int i=0;i<=rimSegments/4;++i) rim[i]=steeringRim(squared,i*Tau/rimSegments);
    for (auto& v:glove.vertices) {
        const float h=std::abs(v.p.z);
        int i=1;
        while (i<rimSegments/4 && rim[i].z<h) ++i;
        const V3 a=rim[i-1], b=rim[i];
        const float slope=(b.y-a.y)/(b.z-a.z);
        v.p.y=side*(a.y+(h-a.z)*slope+v.p.y);
        v.n=unit(V3{v.n.x,side*v.n.y,v.n.z-v.n.y*(v.p.z<0?-slope:slope)});
    }
    if (side<0)
        for (std::size_t i=0;i<glove.indices.size();i+=3)
            std::swap(glove.indices[i],glove.indices[i+1]);
    return glove;
}

const Mesh& driverSleeve() {
    static thread_local Mesh sleeve;
    if (!sleeve.empty()) return sleeve;
    Geo g{sleeve};
    // Z runs from the wrist to the elbow. Gather the cloth under a rolled cuff.
    padded(g,suit,{{.045f,0,.037f,.032f},{.056f,0,.043f,.038f},
        {.068f,-.002f,.046f,.043f},{.076f,0,.043f,.042f},
        {.091f,.001f,.05f,.045f},{.106f,0,.048f,.044f},
        {.178f,0,.058f,.052f},{.244f,0,.056f,.05f},{.277f,0,.046f,.042f}},10,.09f);
    padded(g,gloveGrip,{{-.019f,0,.023f,.021f},{-.011f,0,.034f,.031f},
        {-.004f,0,.039f,.034f},{.014f,0,.038f,.034f},
        {.057f,0,.046f,.041f},{.061f,0,.044f,.039f}},12,.16f);
    padded(g,gloveHide,{{.002f,0,.038f,.034f},{.005f,0,.041f,.037f},
        {.031f,0,.045f,.04f},{.034f,0,.042f,.038f}},16,.16f);
    padded(g,threadTan,{{.045f,0,.0445f,.0398f},{.047f,0,.0449f,.0401f}},12,.16f);

    // West Quay's chipped white square, sewn into the sloping wrist strap.
    const Mat cotton{0xd5ceba,.55f,0,.23f};
    auto stitch=[&](float y,float z,float w,float h) {
        auto p=[](float u,float v) {return V3{.0417f+.154f*(v-.005f),u,v};};
        g.quad(p(y,z),p(y+w,z),p(y+w,z+h),p(y,z+h),cotton);
    };
    stitch(-.009f,.009f,.0027f,.018f);
    stitch(-.0063f,.009f,.0108f,.0027f);
    stitch(-.0063f,.0243f,.0153f,.0027f);
    stitch(.0063f,.0135f,.0027f,.0108f);
    return sleeve;
}

// Fold wheel travel into alternating strokes. The middle of each stroke
// tracks the rim one to one, with a parabolic ease at each handover.
float steeringStroke(float travel) {
    constexpr float quarter=1.33f, ease=.39f;
    const float phase=std::remainder(travel,4*quarter);
    const float distance=quarter-std::abs(std::abs(phase)-quarter);
    const float end=std::max(0.f,distance-(quarter-ease));
    return std::copysign(distance-end*end/(2*ease),phase);
}

float shuffleAngle(float turn,float side) {
    // The lowering hand releases first. Stagger subsequent changes of grip
    // so the hands don't reverse together. Unwinding retraces the same path.
    float angle=steeringStroke(turn);
    if (turn*side>.95f) {
        const float pull=-steeringStroke(turn+side*.22f);
        angle=lerp(angle,pull,smooth(.95f,2.48f,std::abs(turn)));
    }
    // Let the rim slide through the lowering palm as it approaches the knee.
    // Keep the rising hand and the first part of each stroke locked to the rim.
    const float slip=std::max(0.f,side*angle-.22f);
    return angle-side*slip*slip/(2*.92f);
}

} // namespace

V3 elbowPosition(V3 shoulder,V3 wrist,V3 down,float upper,float lower) {
    const V3 reach=unit(wrist-shoulder);
    const float d=len(wrist-shoulder);
    const float axial=(d*d+upper*upper-lower*lower)/(2*d);
    const V3 bend=unit(down-reach*dot(reach,down));
    return shoulder+reach*axial+bend*std::sqrt(std::max(0.f,upper*upper-axial*axial));
}

namespace {

// A part of the body with rows like a pad, smooth between them. Angle 0 is the front of the pad, Pi its back.
struct Limb {
    std::vector<std::array<float,4>> rows;
    float square=.1f;
    V3 at(float angle,float z) const {
        std::size_t i=1;
        while (i+1<rows.size() && rows[i][0]<z) ++i;
        const float span=rows[i][0]-rows[i-1][0],t=sat((z-rows[i-1][0])/span);
        std::array<float,4> row{z};
        for (int k=1;k<4;++k) {
            const auto slope=[&](std::size_t j) {
                const auto &a=rows[j?j-1:0],&b=rows[std::min(j+1,rows.size()-1)];
                return (b[k]-a[k])/(b[0]-a[0])*span;
            };
            const float a=rows[i-1][k],b=rows[i][k];
            row[k]=a+t*t*(3-2*t)*(b-a)+t*(1-t)*((1-t)*slope(i-1)-t*slope(i));
        }
        return padPoint(row,angle,square);
    }
    V3 off(float angle,float z,float lift) const { // Straight off the skin, also where a shoulder slopes.
        return at(angle,z)+unit(cross(at(angle+.03f,z)-at(angle-.03f,z),at(angle,z+.004f)-at(angle,z-.004f)))*lift;
    }
};

void leather(Geo g,const Limb& limb,Mat m,int sides,int cuts=2) {
    const int rows=(int(limb.rows.size())-1)*cuts+1;
    ringSurface(g,sides,rows,[&](int i,int j) {
        const std::size_t k=std::min<std::size_t>(j/cuts,limb.rows.size()-2);
        return limb.at(Tau*i/sides,lerp(limb.rows[k][0],limb.rows[k+1][0],float(j-int(k)*cuts)/cuts));
    },[m](int,int) {return m;});
}

// A piece sewn onto the leather: around an angle, from the lower edge to the upper one, both given from side to side.
template<class Low,class High>
void sewn(Geo g,const Limb& limb,Mat m,float angle,float half,Low low,High high,float lift) {
    const float wide=len(limb.at(angle+half,low(0))-limb.at(angle-half,low(0))),tall=len(limb.at(angle,high(0))-limb.at(angle,low(0)));
    // As many steps as the curve below it takes. A longer facet would dip below the leather.
    const auto steps=[&](auto at) {
        const auto dips=[&](int n) {
            for (int i=0;i<n;++i) if (len(at((i+.5f)/n)-.5f*(at(float(i)/n)+at((i+1.f)/n)))>std::min(.002f,.5f*lift)) return true;
            return false;
        };
        int n=1;
        while (n<12 && dips(n)) ++n;
        return n+2;
    };
    const int nu=steps([&](float t) {return limb.at(angle+half*(2*t-1),low(0));}),nv=steps([&](float t) {return limb.at(angle,lerp(low(0),high(0),t));});
    const auto inset=[fold=.0015f+.6f*lift](float t,int n,float size) { // The outer steps are the folded edge.
        const float x=t*n,rim=std::min(.3f,fold/size);
        return x<1 ? rim*x : x>n-1 ? 1-rim*(n-x) : lerp(rim,1-rim,(x-1)/(n-2));
    };
    skin(g,m,nu,nv,[&](float u,float v) {
        const float edge=std::min({u*nu,(1-u)*nu,v*nv,(1-v)*nv,1.f}),a=2*inset(u,nu,wide)-1;
        return limb.off(angle+half*a,lerp(low(a),high(a),inset(v,nv,tall)),lerp(-.003f,lift,edge));
    });
}

// Folds of the leather where a joint bends it, one above the other. They run out to both sides.
void creases(Geo g,const Limb& limb,float angle,float half,float z,float step,int n,float slant=0) {
    for (int i=0;i<n;++i)
        skin(g,suit,5,2,[&](float u,float v) {
            const float a=2*u-1;
            return limb.off(angle+half*(1-.12f*(i%2))*a,z+step*(i+(v-.5f)*(1-.6f*a*a))+slant*a,.24f*step*std::sin(Pi*v)*(1-a*a)-.003f);
        });
}

void ridingBoot(Geo g,float side) {
    // Local origin rests against the peg under the ball of the foot. The heel is a block of its own.
    padded(g.local({.010f,0,0}),rubber(),{{.014f,0,.108f,.046f},{.020f,0,.118f,.051f},{.036f,0,.117f,.050f}},16,.30f);
    padded(g.local({-.112f,0,0}),rubber(),{{-.002f,0,.036f,.036f},{.004f,0,.041f,.040f},{.040f,0,.043f,.041f}},12,.36f);
    padded(g,suede,{{.031f,-.014f,.136f,.050f},{.050f,-.014f,.139f,.051f},{.068f,-.022f,.128f,.050f},
           {.084f,-.040f,.106f,.049f},{.104f,-.062f,.080f,.047f},{.137f,-.076f,.062f,.046f},{.150f,-.078f,.056f,.044f}},16,.20f);
    // Toe slider, heel cup, and the hinge at the ankle.
    g.ellipsoid({.066f,.040f*side,.050f},{.048f,.013f,.021f},gunmetal,10,5);
    g.ellipsoid({-.126f,0,.066f},{.031f,.041f,.034f},armor,12,6);
    const V3 ankle{-.077f,.043f*side,.108f};
    g.tube(ankle-side*.009f*rightAxis,ankle+side*.008f*rightAxis,.026f,armor,12);
    g.tube(ankle+side*.008f*rightAxis,ankle+side*.010f*rightAxis,.013f,gunmetal,10);
}

Frame riderFoot(const Spec& s,float side) {
    const bool level=s.model==Model::GoldWing || s.category=="Cruiser";
    return pose(footRest(s,side),side*.067f,level?0:upright(s)?-.12f:-.24f);
}

constexpr V3 riderAnkle{-.077f,0,.104f}; // From the ball of the foot.

V3 riderKnee(const Spec& s,float side) {
    if (s.seatHeight>0) {
        const V3 hip=riderHip(s)+V3{0,.105f*side,0};
        const V3 ankle=riderFoot(s,side).point(riderAnkle);
        return elbowPosition(hip,ankle,{1,.19f*side,0},.422f,.431f);
    }
    if (s.model==Model::GoldWing) return {.119f,.261f*side,.669f};
    return s.electric?V3{.105f,.218f*side,.647f}:V3{.047f,.216f*side,.698f};
}

void riderLeg(Geo g,Geo calf,Geo foot,const Spec& s,V3 hip,float side) {
    const V3 knee=riderKnee(s,side),ankle=riderFoot(s,side).point(riderAnkle);
    ridingBoot(foot.local(riderFoot(s,side)),side);
    const Mat panel{s.color,.45f};
    const float outside=-.5f*Pi*side,l=len(knee-hip),h=len(knee-ankle); // Seen along the leg.
    const auto flat=[](float z) {return [z](float) {return z;};};
    const Geo thigh=along(g,hip,knee,Up);
    const Limb upper{{{-.066f,-.010f,.046f,.044f},{-.030f,-.004f,.084f,.074f},{.03f,.002f,.100f,.085f},{.30f*l,.006f,.098f,.084f},
        {.58f*l,.007f,.084f,.072f},{.84f*l,.002f,.070f,.062f},{l,0,.063f,.059f}},.10f};
    leather(thigh,upper,suit,14);
    sewn(thigh,upper,panel,outside,.40f,[&](float u) {return (.24f-.05f*u*u)*l;},[&](float u) {return (.74f+.05f*u*side)*l;},.003f);
    sewn(thigh,upper,hide,outside+side*.86f,.34f,flat(.20f*l),flat(.70f*l),.003f);
    const Geo shin=along(calf,ankle,knee);
    const Limb lower{{{-.029f,0,.050f,.046f},{.03f,0,.053f,.046f},{.22f*h,-.004f,.060f,.052f},{.48f*h,-.013f,.070f,.060f},
        {.70f*h,-.012f,.066f,.058f},{h,0,.056f,.053f}},.08f};
    leather(shin,lower,hide,14,1);
    // The shaft of the boot: a hard shin and calf, a soft gusset between them, and a strip that lamps find from behind.
    sewn(shin,lower,armor,0,1.05f,flat(.03f),[&](float u) {return (.68f-.05f*u*u)*h;},.009f);
    sewn(shin,lower,armor,Pi,.95f,flat(.05f),[&](float u) {return (.60f-.04f*u*u)*h;},.008f);
    sewn(shin,lower,tape,Pi,.62f,flat(.40f*h),flat(.43f*h),.011f);
    calf.ellipsoid(knee,{.074f,.063f,.072f},suit,12,6);
    calf.ellipsoid(knee+V3{.030f,.016f*side,-.006f},{.054f,.055f,.074f},armor,12,6);
    calf.ellipsoid(knee+V3{.036f,.063f*side,-.012f},{.040f,.018f,.046f},panel,10,5);
}

void gauntlet(Geo g,float side) {
    // Cut the right glove in grip space, then reflect the whole pattern.
    const auto first=g.mesh.indices.size();
    g.frame.y*=side;
    constexpr std::array<float,4> hand[]={
        {-.086f,.019f,.019f,.026f},{-.066f,.022f,.027f,.034f},
        {-.052f,.022f,.026f,.040f},{-.042f,.023f,.024f,.044f},
        {-.031f,.023f,.024f,.048f},{-.018f,.029f,.019f,.049f},
        {-.006f,.032f,.014f,.046f},{.006f,.031f,.013f,.041f}};
    auto palm=[&](int i,int j) {
        V3 p=padPoint(hand[j],Tau*i/12,.32f);
        return V3{p.z,-p.y,p.x+.10f*p.y};
    };
    ringSurface(g,12,int(std::size(hand)),palm,[](int i,int j) {
        return (i>=3 && i<=9) || j==3 ? gloveGrip : gloveHide;
    },true,forwardAxis,forwardAxis);
    gloveSeam(g,palm,2,1,5);
    gloveSeam(g,palm,10,2,5);

    // Work in the XZ plane around the grip. The pinky closes first and the
    // thumb comes back under the bar to meet the index finger.
    Geo across=g.local(Frame{{},forwardAxis,Up,-rightAxis});
    constexpr V3 fingers[]={{.034f,.0138f,0},{.011f,.014f,-.004f},
                            {-.011f,.0132f,0},{-.031f,.012f,.010f}};
    for (auto [y,r,tip] : fingers) {
        // Move the smaller pads in so each rests on the same grip radius.
        const float inset=.014f-r;
        const std::array<float,4> finger[]={
            {-.012f,.032f,y,r},{.004f,.032f,y,r},{.019f,.024f-inset,y,r*.97f},
            {.028f-inset,.012f,y,r*.96f},{.030f-inset,-.004f,y,r*.96f},
            {.024f-inset,-.019f,y,r*.85f},{tip+.006f,-.029f+inset,y,r*.80f},
            {tip,-.028f+inset,y,r*.43f}};
        gloveDigit(across,finger,false);
    }
    const std::array<float,4> thumb[]={
        {.005f,-.044f,-.030f,.006f},{-.005f,-.044f,-.031f,.012f},
        {-.017f,-.045f,-.027f,.014f},{-.028f,-.043f,-.015f,.015f},
        {-.035f,-.039f,.001f,.018f},{-.042f,-.030f,.013f,.021f},
        {-.054f,-.019f,.022f,.017f}};
    gloveDigit(g,thumb,true);

    // A scalloped knuckle shell with a recessed channel above its rubber
    // skirt. The crest steps back and down toward the little finger.
    constexpr V3 ridge[]={
        {-.009f,-.047f,.040f},{-.008f,-.044f,.050f},{-.006f,-.034f,.058f},
        {-.006f,-.023f,.054f},{-.005f,-.011f,.060f},{-.008f,0,.053f},
        {-.010f,.011f,.057f},{-.014f,.021f,.049f},{-.017f,.031f,.052f},
        {-.020f,.040f,.044f},{-.021f,.044f,.035f}};
    auto shell=[&](int i,int j) {
        constexpr V2 section[]={{0,0},{.014f,-.003f},{.021f,-.012f},{.017f,-.022f},
            {-.018f,-.022f},{-.023f,-.015f},{-.022f,-.009f},{-.018f,-.006f},
            {-.017f,-.003f},{-.012f,-.001f}};
        const float scale=std::min(1.f,.51f+.28f*std::min(j,10-j));
        V2 p=section[i]*scale;
        return ridge[j]+V3{p.x,0,p.y};
    };
    ringSurface(g,10,int(std::size(ridge)),shell,[](int i,int j) {
        if (i>=3 && i<=5) return gloveGrip;
        if (i==7) return suede;
        return i==6 || j==0 || j==10 ? gloveEdge : armor;
    },true,rightAxis,rightAxis);
    if (side<0)
        for (auto i=first;i<g.mesh.indices.size();i+=3)
            std::swap(g.mesh.indices[i],g.mesh.indices[i+1]);
}

V3 riderShoulders(const Spec& s,bool cockpit=false) {
    if (cockpit) {
        // Leave room to look down past the chest, even when the camera
        // rocks back under acceleration. Sit upright on the long tourer.
        const float back=s.electric?.175f:.205f;
        return {std::max(riderHip(s).x+.025f,s.eye.x-back),0,s.eye.z-.136f};
    }
    if (s.seatHeight>0) {
        const float lean=s.category=="Cruiser"?.26f:upright(s)?.39f:.61f;
        const V3 torso{.402f*std::sin(lean),0,.402f*std::cos(lean)};
        return riderHip(s)+torso;
    }
    if (s.model==Model::GoldWing) return {-.151f,0,1.221f};
    if (s.electric) return {-.092f,0,1.217f};
    return {-.066f,0,1.244f};
}

Frame riderSpine(const Spec& s,float steer,bool cockpit=false) {
    // The outer shoulder follows the long clip-on at parking lock. Keep a
    // bend in both elbows through the turn without moving the hips or helmet.
    const float twist=steer*(s.model==Model::GoldWing?1.12f:upright(s)?1.08f:.46f);
    return sectionFrame(riderHip(s),riderShoulders(s,cockpit),{dir(twist),0});
}

// Shoulder, elbow and wrist.
std::array<V3,3> armPose(const Spec& s,float steer,float side,bool cockpit=false) {
    const V3 shoulder=riderShoulders(s,cockpit)+riderSpine(s,steer,cockpit).y*(.198f*side);
    const V3 wrist=barTurn(s,steer).compose(handHold(s,side)).point({-.063f,0,.022f});
    // Bend outward and down in the plane of the reach.
    const float upper=(s.model==Model::GoldWing || s.category=="Cruiser")?.341f:.313f;
    return {shoulder,elbowPosition(shoulder,wrist,{0,side*.45f,-1},upper,.277f),wrist};
}

V3 riderHead(const Spec& s) {
    // Keep the helmet above the rotating collar, with the neck entering
    // behind the chin bar. The cockpit eye is independently framed.
    return riderShoulders(s)+(upright(s)?V3{.032f,0,.201f}:V3{.055f,0,.193f});
}

void riderArm(Geo g,Geo fore,const Spec& s,float steer,float side,bool cockpit=false) {
    const auto [shoulder,elbow,wrist]=armPose(s,steer,side,cockpit);
    const float upper=len(elbow-shoulder);
    constexpr float lower=.277f;
    if (cockpit) {
        // Keep the two sections in their own joint frames. A length change
        // at parking lock stretches the leather, never the reach of the hand.
        static thread_local std::array<std::array<Mesh,2>,ModelCount> sleeves;
        auto& [cuffMesh,armMesh]=sleeves[static_cast<int>(s.model)];
        if (cuffMesh.empty()) {
            // One continuous loft from the wrist strap through the flared
            // guard to the gathered sleeve. Echo the rider's back chevron.
            const Mat stripe{s.color,.45f};
            const std::pair<std::array<float,4>,Mat> rows[]={
                {{-.018f,0,.022f,.026f},gloveGrip},{{-.006f,0,.033f,.034f},gloveGrip},
                {{.006f,0,.035f,.036f},gloveGrip},{{.010f,0,.033f,.034f},gloveGrip},
                {{.014f,0,.039f,.039f},gloveHide},{{.032f,0,.042f,.041f},gloveHide},
                {{.036f,0,.038f,.038f},gloveGrip},{{.043f,0,.039f,.039f},gloveGrip},
                {{.054f,.002f,.045f,.043f},armor},{{.055f,.002f,.045f,.043f},stripe},
                {{.066f,.003f,.049f,.046f},stripe},{{.067f,.003f,.049f,.046f},armor},
                {{.071f,.003f,.050f,.047f},armor},{{.072f,.003f,.050f,.047f},welt},
                {{.075f,.003f,.050f,.047f},welt},{{.076f,.003f,.050f,.047f},armor},
                {{.098f,.002f,.053f,.051f},armor},{{.105f,0,.048f,.047f},gloveGrip},
                {{.121f,0,.051f,.048f},suit},{{.129f,-.002f,.047f,.046f},suit},
                {{.144f,0,.054f,.051f},suit},{{.207f,.004f,.062f,.058f},suit},
                {{.218f,.002f,.059f,.056f},suit},{{.226f,0,.060f,.058f},hide},
                {{.232f,0,.058f,.056f},hide},{{.241f,.001f,.061f,.058f},suit},
                {{.252f,0,.056f,.054f},suit},{{lower,0,.052f,.051f},suit}};
            auto panel=[&](int i,int j) {
                V3 p=padPoint(rows[j].first,Tau*i/16,.18f);
                if (p.z>.05f && p.z<.11f) p.z+=.008f*(1-std::abs(p.y)*32);
                return p;
            };
            Geo cuff{cuffMesh};
            ringSurface(cuff,16,int(std::size(rows)),panel,[&](int,int j){return rows[j].second;});
            for (int edge : {2,14}) {
                gloveSeam(cuff,panel,edge,4,5);
                gloveSeam(cuff,panel,edge,18,int(std::size(rows))-2);
            }

            // The shoulder pad runs into a stitched yoke above the flex folds.
            Geo arm{armMesh};
            const Limb leatherSleeve{{{-.074f,0,.009f,.011f},{-.066f,0,.035f,.038f},
                {-.055f,0,.048f,.053f},{-.028f,0,.071f,.072f},
                {.018f,0,.086f,.082f},{.083f,.005f,.079f,.075f},{.153f,0,.071f,.067f},
                {.229f,0,.061f,.059f},{.277f,0,.057f,.056f},{.313f,0,.052f,.051f}},.14f};
            leather(arm,leatherSleeve,suit,20);
            const auto edge=[](float z) {return [z](float u){return z-.023f*u*u;};};
            sewn(arm,leatherSleeve,armor,0,1.74f,edge(-.005f),edge(.086f),.007f);
            sewn(arm,leatherSleeve,stripe,0,1.74f,edge(.087f),edge(.119f),.004f);
            sewn(arm,leatherSleeve,welt,0,1.74f,edge(.124f),edge(.130f),.003f);
            creases(arm,leatherSleeve,0,1.1f,.214f,.021f,4);
        }
        Frame cuff=sectionFrame(wrist,elbow,Up);
        cuff.z*=len(elbow-wrist)/lower;
        fore.mesh.append(cuffMesh,fore.local(cuff).frame);
        Frame arm=sectionFrame(shoulder,elbow,Up+forwardAxis);
        arm.z*=upper/.313f;
        g.mesh.append(armMesh,g.local(arm).frame);
        fore.ellipsoid(elbow,{.065f,.061f,.063f},armor,18,10);
        return;
    }
    Geo sleeve=along(g,shoulder,elbow,Up);
    padded(sleeve,suit,{{-.048f,0,.05f,.052f},{.013f,0,.088f,.081f},
        {.087f,.005f,.08f,.074f},{.164f,0,.069f,.065f},
        {.24f,0,.059f,.055f},{upper,0,.056f,.054f}});
    padded(sleeve,Mat(s.color,.43f),{{.072f,.004f,.085f,.079f},{.113f,.004f,.081f,.074f}});
    sleeve.cone({0,0,.12f},{0,0,.131f},.079f,.077f,welt,12,false);
    g.ellipsoid(shoulder+V3{-.008f,side*.021f,.009f},{.092f,.071f,.063f},armor,12,6);
    fore.ellipsoid(elbow,{.068f,.06f,.066f},armor,12,6);
    Geo forearm=along(fore,elbow,wrist,Up);
    padded(forearm,hide,{{0,0,.054f,.051f},{.056f,.006f,.065f,.06f},
           {.139f,.005f,.055f,.051f},{.232f,0,.037f,.037f},{lower,0,.036f,.033f}});
    padded(forearm,armor,{{.163f,.003f,.057f,.054f},{.188f,.003f,.055f,.051f},
           {.253f,0,.041f,.042f},{.284f,0,.039f,.038f}},12,.31f);
    forearm.cone({.003f,0,.178f},{.003f,0,.19f},.058f,.056f,Mat(s.color),12,false);
}


void fullFace(Geo g,const Spec& s) {
    const Mat shell=lacquer(s.electric?0x45494c:0xece3cf);
    const Limb shape{{{-.127f,.043f,.106f,.084f},{-.116f,.035f,.126f,.103f},
        {-.084f,.017f,.144f,.119f},{-.047f,.004f,.148f,.126f},
        {.008f,.001f,.147f,.129f},{.056f,-.005f,.141f,.122f},
        {.093f,-.013f,.123f,.107f},{.124f,-.016f,.093f,.082f},
        {.144f,-.017f,.051f,.047f},{.15f,-.017f,.022f,.02f}},.065f};
    // The rim rises toward the nape and leaves the neck free.
    const auto shellRing=[](Geo at,Mat m,std::span<const std::array<float,4>> rows,int sides,float square) {
        ringSurface(at,sides,int(rows.size()),[&](int i,int j) {
            V3 p=padPoint(rows[j],Tau*i/sides,square);
            const float back=sat(-p.x/.12f);
            p.z+=.066f*back*back*smooth(.02f,-.120f,rows[j][0]);
            return p;
        },[m](int,int) {return m;});
    };
    shellRing(g,shell,shape.rows,28,shape.square);
    shellRing(g,armor,std::array<std::array<float,4>,3>{{{-.134f,.046f,.1f,.081f},{-.127f,.043f,.113f,.093f},{-.12f,.04f,.118f,.097f}}},20,.12f);

    // The crown flattens at the hinges so both ends tuck inside the pivot caps.
    auto visor=[](float u,float v) {
        const float t=2*u-1, h=2*v-1;
        const V2 a=dir(t*1.61f);
        const float crown=(.009f-.007f*t*t)*(1-h*h);
        return V3{(.160f-.007f*h+crown)*a.x,(.134f+crown)*a.y,
                  .008f-.003f*t*t+h*(.046f-.029f*t*t)};
    };
    skin(g,glass(s.electric?0x13363e:0x192d47,.29f),24,6,visor);
    // A polished cut edge turns into the rubber seal, then returns through the shell.
    for (float edge : {-1.f,1.f}) {
        auto lip=[&](float u,float w) {
            const V3 p=visor(u,edge>0?1.f:0.f);
            return p+(.0025f*edge*Up-.002f*V3{unit(p.xy()),0})*w;
        };
        skin(g,glass(0x638697,.44f),24,1,lip,edge<0);
        skin(g,rubber(0x171b21),24,2,[&](float u,float w) {
            const V3 p=lip(u,1);
            return p+Up*(edge*.006f*w)-V3{p.xy(),0}*(.16f*w*w*w*w);
        },edge<0);
    }
    for (float side : {-1.f,1.f}) {
        V3 p{-.006f,.125f*side,.004f},out=rightAxis*side;
        g.tube(p-.01f*out,p+.013f*out,.029f,armor,14);
        g.tube(p+.013f*out,p+.014f*out,.019f,steel(s.color),14);
        g.tube(p+.014f*out,p+.016f*out,.009f,satin,6);
        g.beam({.149f,.018f*side,-.084f},{.12f,.086f*side,-.079f},.015f,.015f,armor);
    }
    // A lip behind the crown and a stripe over it, from the nape to the visor. Anything more looks like a face from behind.
    const Mat stripe{s.color,.32f};
    sewn(g,shape,shell,Pi,.80f,[](float u) {return .030f+.050f*u*u;},[](float u) {return .104f-.006f*u*u;},.012f);
    sewn(g,shape,stripe,Pi,.23f,[](float) {return -.050f;},[](float) {return .034f;},.004f);
    sewn(g,shape,stripe,Pi,.25f,[](float u) {return .026f+.004f*u*u;},[](float) {return .110f;},.0155f);
    sewn(g,shape,stripe,Pi,.23f,[](float) {return .097f;},[](float) {return .1495f;},.006f);
    sewn(g,shape,stripe,0,.23f,[](float) {return .072f;},[](float) {return .1495f;},.005f);
}

// Round the last few millimetres of fabric under the chin. Carry two
// curved flat-felled seams over the shoulders, clear of the moving arms.
void cockpitCollar(Geo torso,Limb& body) {
    const auto [z,x,depth,width]=body.rows.back();
    body.rows.push_back({z+.0019f,x,depth*.74f,width*.76f});
    body.rows.push_back({z+.0031f,x,depth*.41f,width*.43f});
    body.rows.push_back({z+.0035f,x,.0006f,.0009f});
    for (float side : {-1.f,1.f}) {
        auto seam=[&](float t) {
            const float a=lerp(.49f,Pi-.49f,t);
            return body.off(side*a,z-.024f+.018f*std::sin(a),.0006f);
        };
        for (int i=0;i<24;++i) {
            const V3 a=seam(i/24.f),b=seam((i+1)/24.f);
            torso.tube(a,b,.0014f,gloveGrip,6,false);
            torso.tube(a+Up*.0013f,lerp(a,b,.63f)+Up*.0013f,.0004f,gloveEdge,5,false);
        }
    }
}

void jacket(Geo torso,const Spec& s,bool cockpit=false) {
    const float h=len(riderShoulders(s)-riderHip(s));
    if (cockpit) torso.frame.z*=len(riderShoulders(s,true)-riderHip(s))/h;
    const Mat panel{s.color,.45f};
    const auto flat=[](float z) {return [z](float) {return z;};};
    // Belt, waist, ribs, and the shoulders that slope up to the neck. The arms begin inside.
    Limb trunk{{{-.050f,.004f,.088f,.134f},{.010f,0,.114f,.164f},{.070f,0,.109f,.156f},{.130f,-.003f,.105f,.152f},
        {.205f,-.007f,.113f,.164f},{.275f,-.012f,.122f,.181f},{h-.055f,-.012f,.126f,.197f},{h-.010f,-.008f,.120f,.204f},
        {h+.026f,-.004f,.100f,.184f},{h+.050f,-.004f,.080f,.140f},{h+.068f,-.006f,.066f,.098f},{h+.080f,-.008f,.058f,.076f}},.17f};
    if (cockpit) {
        // Finish the shoulder line under the chin without a raised collar
        // or an exposed neck when the rider checks either side.
        trunk.rows[trunk.rows.size()-2]={h+.058f,-.005f,.052f,.095f};
        trunk.rows.back()={h+.062f,-.005f,.023f,.052f};
        cockpitCollar(torso,trunk);
    }
    leather(torso,trunk,suit,24);
    for (int i=0;i<4;++i) // The back stretches in ribs above the belt.
        sewn(torso,trunk,hide,Pi,.78f-.03f*i,flat(.022f+.022f*i),flat(.039f+.022f*i),.006f);
    // Scales over the spine.
    const float step=(h-.150f)/6;
    for (int i=0;i<6;++i) {
        const float z=.122f+step*i;
        const auto edge=[z](float at) {return [z,at](float u) {return z+at-.013f*(1-u*u);};};
        sewn(torso,trunk,armor,Pi,.25f+.028f*i-.006f*i*i,edge(0),edge(step-.005f),.012f);
    }
    for (float side : {-1.f,1.f}) {
        creases(torso,trunk,Pi-1.30f*side,.50f,.085f,.034f,3,-.014f*side);
        // Yoke, its reflective hem, the soft flank and the chest.
        const float back=Pi-.93f*side;
        const auto hem=[&](float at) {return [&,at](float u) {return h-.078f+at-.030f*u*side;};};
        sewn(torso,trunk,panel,back,.50f,hem(0),[&](float u) {return h+.034f+.016f*u*side;},.0045f);
        sewn(torso,trunk,tape,back,.50f,hem(-.019f),hem(-.007f),.0045f);
        sewn(torso,trunk,hide,.5f*Pi*side,.46f,flat(.180f),flat(h-.135f),.003f);
        sewn(torso,trunk,panel,.72f*side,.44f,[&](float u) {return h-.150f+.030f*u*side;},flat(h-.020f),.0045f);
    }
    sewn(torso,trunk,satin,0,.040f,flat(.030f),flat(h+(cockpit?.043f:.062f)),.007f);
    if (cockpit) return;
    padded(torso,suede,{{h+.056f,-.005f,.068f,.090f},{h+.072f,-.010f,.067f,.080f},{h+.092f,-.018f,.063f,.071f},{h+.096f,-.020f,.058f,.066f}},16,.10f);
}

// Shoulder position relative to the neutral eye. Both the sleeve cap and
// the elbow solver follow this point when the driver changes grips.
V3 driverShoulder(float side) { return {-.119f,.161f*side,-.237f}; }

void driverTorso(Geo driver,bool cockpit) {
    // Recline from the hips into the backrest. The outer collar falls away
    // to the sleeve heads instead of presenting a shelf under the chin.
    Limb chest{{{-.62f,-.02f,.13f,.17f},{-.50f,-.052f,.121f,.171f},
        {-.37f,-.075f,.106f,.168f},{-.289f,-.094f,.103f,.17f},
        {-.23f,-.112f,.086f,.174f},{-.202f,-.119f,.073f,.152f},
        {-.179f,-.119f,.062f,.104f},{-.166f,-.13f,.052f,.073f},
        {-.16f,-.137f,.032f,.054f}},.11f};
    if (cockpit) cockpitCollar(driver,chest);
    leather(driver,chest,suit,24);
    if (!cockpit)
        padded(driver,suede,{{-.184f,-.119f,.062f,.073f},{-.139f,-.11f,.061f,.064f},
                             {-.086f,-.099f,.055f,.06f}},16,.12f);
    sewn(driver,chest,gloveGrip,0,.068f,[](float){return -.488f;},[](float){return -.178f;},.002f);
    for (float side : {-1.f,1.f}) {
        const auto yokeEdge=[side](float u){return -.276f-.031f*side*u;};
        sewn(driver,chest,gloveHide,.91f*side,.60f,yokeEdge,[](float){return -.206f;},.003f);
    }
}

void driverLap(Geo driver,const Spec& s) {
    const bool touring=highSeat(s) || s.model==Model::Alba;
    const float floor=cabinFloor(s);
    const float seat=frontSeatZ(s);
    for (float side : {-1.f,1.f}) {
        const V3 hip{.028f,.086f*side,seat+.124f};
        const V3 knee{touring?.397f:.421f,side*(s.model==Model::Valkyrie?.108f:.112f),-.514f};
        const V3 ankle{touring?.539f:.575f,.101f*side,floor+.095f};
        const float length=len(knee-hip);
        Geo leg=along(driver,hip,knee,Up);
        padded(leg,suit,{{-.061f,0,.058f,.068f},{.036f,0,.088f,.084f},
            {.132f,0,.078f,.074f},{length-.10f,0,.067f,.065f},
            {length-.036f,.004f,.064f,.060f},{length,0,.062f,.055f}},12,.15f);
        leg.beam({.064f,side*.057f,.066f},{.047f,side*.046f,length-.041f},.004f,.004f,gloveEdge);
        driver.ellipsoid(knee,{.063f,.057f,.064f},suit,12,6);
        driver.cone(knee,ankle,.056f,.039f,suit,12);
        driver.ellipsoid(ankle+V3{.031f,0,-.020f},{.103f,.047f,.048f},gloveGrip,12,6);
    }
}

void upperSleeves(Geo driver,const Spec& s,const std::array<Frame,CabinControlCount>& frames) {
    // Meet each moving forearm at the elbow, including during a handover.
    for (float side : {-1.f,1.f}) {
        const V3 elbow=frames[side<0?2:4].point({0,0,.277f})-s.eye;
        const V3 shoulder=driverShoulder(side);
        const float length=len(elbow-shoulder);
        Geo sleeve=along(driver,shoulder,elbow,side*rightAxis);
        // A rounded sleeve cap pivots inside the shoulder seam as the
        // hands exchange grips. The last two folds overlap the forearm.
        padded(sleeve,suit,{{-.043f,-.009f,.032f,.033f},{-.021f,-.004f,.052f,.052f},
            {.006f,0,.057f,.058f},{.047f,0,.055f,.057f},{.099f,.001f,.052f,.054f},
            {length-.095f,0,.049f,.05f},{length-.054f,0,.046f,.046f},
            {length-.036f,0,.05f,.049f},{length-.018f,0,.048f,.047f},
            {length+.009f,0,.049f,.047f},{length+.035f,0,.034f,.032f}},14,.08f);
        driver.ellipsoid(elbow,{.048f,.048f,.047f},suit,12,7);
    }
}

std::array<Frame,CabinControlCount> localControls(const Spec& s,float columnAngle) {
    const bool squared=yoke(s);
    // Compact yokes use progressive steer-by-wire travel.
    const float ratio=s.model==Model::Headland?16.f:s.model==Model::RAV4?14.5f:
                      s.model==Model::Alder?13.5f:s.model==Model::Vale?14.8f:
                      s.model==Model::Civic?12.4f:s.model==Model::Model3?10.3f:
                      s.model==Model::Alba?14.f:12.f;
    const float turn=squared?.56f*std::atan(15.f*columnAngle):columnAngle*ratio;
    const Frame mount=columnMount(s);
    std::array<Frame,CabinControlCount> frames;
    frames[0]=mount.compose(pose({},0,0,turn));

    const float wristOffset=steeringRim(squared,0).y+driverWrist.y;
    std::size_t i=1;
    for (float side : {-1.f,1.f}) {
        const float angle=squared?turn:shuffleAngle(turn,side);
        const Frame grip=mount.compose(pose({},0,0,angle));
        frames[i++]=grip;
        const V3 wrist=grip.point({driverWrist.x,side*wristOffset,driverWrist.z});

        // Swing the elbow outside the thigh as the grip comes down.
        const V3 shoulder=s.eye+driverShoulder(side);
        const float outward=lerp(.15f,.29f,smooth(-.15f,.70f,side*angle));
        const V3 elbow=elbowPosition(shoulder,wrist,{0,outward*side,-1},.306f,.277f);
        frames[i++]=sectionFrame(wrist,elbow,Up);
    }
    return frames;
}

const Mesh& steeringControls(const Spec& s,bool held=true) {
    // Only the pose changes. Keep the rounded grips and their controls indexed.
    static thread_local std::array<std::array<Mesh,ModelCount>,2> controls;
    Mesh& part=controls[held][static_cast<int>(s.model)];
    if (part.empty()) {
        if (s.bike) {
            bars({part},s);
            if (held) for (float side : {-1.f,1.f})
                gauntlet({part,handHold(s,side)},side);
        } else steering({part},s);
    }
    return part;
}

// Centres of the right-hand glass or camera lens on the exterior body meshes.
V3 outsideGlass(const Spec& s) {
    switch (s.model) {
    case Model::Kestrel: return {.480f,.954f,.831f};
    case Model::Alba: return {.709f,.994f,.991f};
    case Model::Vesper: return {.398f,.922f,.889f};
    case Model::Halcyon: return {.447f,.949f,.923f};
    case Model::P1: return {.505f,1.034f,.846f};
    case Model::MissionS: return {.399f,.941f,.882f};
    case Model::SVJ: return {.370f,1.011f,.850f};
    case Model::Gannet: return {.342f,.901f,.802f};
    case Model::Monarch: return {.203f,.917f,.854f};
    case Model::Relay: return {.312f,.940f,.765f};
    case Model::Peregrine: return {.431f,.912f,.854f};
    case Model::Caldera: return {.309f,.891f,.750f};
    case Model::Meridian: return {.330f,.958f,.813f};
    case Model::Tern: return {.125f,.899f,.761f};
    case Model::Parallax: return {.249f,.904f,.747f};
    case Model::Stingray: return {.331f,.871f,.932f};
    case Model::Chiron: return {.378f,.980f,.918f};
    case Model::Jesko: return {.225f,1.051f,.910f};
    case Model::Huayra: return {1.172f,1.085f,1.002f};
    case Model::LaFerrari: return {.722f,.949f,.850f};
    case Model::Nevera: return {.370f,1.011f,.952f};
    case Model::Valkyrie: return {.718f,.944f,.523f};
    case Model::AMGOne: return {.478f,1.009f,.896f};
    case Model::McLarenF1: return {.856f,.956f,.880f};
    case Model::Revuelto: return {.530f,1.002f,.890f};
    case Model::FordGT: return {.522f,.999f,.835f};
    case Model::GT3RS: return {.241f,.909f,.959f};
    case Model::F40: return {.604f,.911f,.818f};
    case Model::GTR: return {.214f,.981f,1.058f};
    case Model::LFA: return {.280f,.961f,.944f};
    case Model::Civic: return {.513f,.965f,.982f};
    case Model::RAV4: return {.358f,1.024f,1.199f};
    case Model::Model3: return {.391f,.955f,1.017f};
    case Model::Vale: return {.434f,.968f,1.017f};
    case Model::Alder: return {.493f,.957f,1.092f};
    case Model::Headland: return {.514f,1.086f,1.299f};
    default: return {s.eye.x+.44f,.5f*s.width,s.eye.z-.13f};
    }
}

void cabinMirrorPod(Geo deck,const Spec& s,int finish,int side,bool wing) {
    const Model model=s.model;
    const bool center=model==Model::McLarenF1;
    const bool farDoor=wing && (side>0 || center);
    const bool track=trackWheel(s) || angular(s), tall=highSeat(s);
    const bool classic=gated(s) || model==Model::Huayra || model==Model::Monarch;
    const float width=cabinWidth(s);
    // The forward displays sit about 34 degrees either side of the driver.
    const float offset=wing?clamp(.47f*s.width+s.eye.y,.53f,.61f):
                       center?.492f:tall?.600f:track?.548f:.577f;
    const float drop=wing?offset*.316f:model==Model::Model3?.145f:
                     everyday(model)?.158f:center?.149f:track?.166f:.183f;
    V3 at{offset/.675f-.050f,s.eye.y+side*offset,-drop};
    float yaw=side*(wing?.43f:.56f);
    if (farDoor) {
        // Keep the whole face behind the cockpit pillar and above the door trim.
        const V3 glass=outsideGlass(s);
        at={std::min(glass.x-s.eye.x,.61f),side*glass.y,clamp(glass.z-s.eye.z,-.158f,-.052f)};
        yaw=.70f*std::atan2(at.y-s.eye.y,at.x+.050f);
    }
    const float w=offset*(tall?.164f:track?.149f:.157f),h=w*9/16;
    const float depth=wing?(track?.063f:.082f):.034f;
    Geo pod=deck.local(at,yaw,wing?-.118f:-.166f);
    const Mat enamel=lacquer(paintColor(model,finish));
    const Mat cap=wing && model!=Model::Civic?enamel:track?gunmetal:hide;
    const Mat trim=classic?machined:steel(mixColor(0x656d78,cabinTrim(s),track?.74f:.33f));
    if (wing) {
        // Taper the swept arm into a pivot behind the lower inner corner.
        const V3 root{at.x+(farDoor?.105f:-.105f),side*(width+.034f),-.255f};
        const V3 pivot=pod.frame.point({depth*.48f,-side*w*.50f,-h*.76f})-deck.frame.origin;
        const float span=len(pivot-root);
        Geo arm=along(deck,root,pivot,Up);
        padded(arm,classic?satin:gunmetal,{{0,0,.026f,.044f},{.025f,-.003f,.019f,.035f},
            {span*.52f,-.009f,.011f,.019f},{span-.016f,-.002f,.010f,.016f},
            {span,0,.017f,.023f}},12,.38f);
        deck.ellipsoid(pivot,{.023f,.024f,.019f},graphite,12,6);
    } else {
        Geo shoe=deck.local({at.x+.029f,at.y,0},yaw);
        const float neck=-drop-h*.74f;
        padded(shoe,suede,{{-.277f,0,.045f,.096f},{-.246f,0,.039f,.082f},
            {-.235f,0,.025f,.059f},{neck-.010f,-.012f,.011f,.034f},
            {neck,-.014f,.012f,.046f}},16,.44f);
        shoe.tube({-.014f,-.049f,neck},{-.014f,.049f,neck},.012f,trim,12);
    }
    // Rounded or clipped corners, with a rolled cap, cut metal ring and
    // recessed black seal. Use the same perimeter for the image and bezel.
    const int steps=track?1:4,count=4*(steps+1);
    const float radius=h*(wing?(classic?.63f:.45f):track?.23f:.29f);
    auto contour=[&](int i,float x,float margin) {
        const int corner=i/(steps+1);
        const V2 d=dir((corner+float(i%(steps+1))/steps)*Pi*.5f);
        return V3{x,(corner<2?1:-1)*(w-radius)+(radius+margin)*d.y,
                    (corner==0 || corner==3?1:-1)*(h-radius)+(radius+margin)*d.x};
    };
    auto shell=[&](int i,int j) {
        const float x[]={depth,depth*.82f,depth*.36f,.004f,.001f};
        constexpr float margin[]={-.008f,.002f,.011f,.011f,.008f};
        return contour(i,x[j],margin[j]);
    };
    ringSurface(pod,count,5,shell,[&](int,int){return cap;},true,-forwardAxis,-forwardAxis);
    auto seal=[&](int i,int j) {
        constexpr float x[]={.002f,-.001f,-.002f,-.0005f,.0006f};
        constexpr float margin[]={.008f,.007f,.005f,.001f,-.001f};
        return contour(i,x[j],margin[j]);
    };
    ringSurface(pod,count,5,seal,[&](int,int j){return j<2?trim:screen;},false);
    const auto hub=pod.vertex({},-forwardAxis,{.5f,.5f},mirrorFeed);
    for (int i=0;i<count;++i) {
        const V3 p=contour(i,0,0);
        const auto edge=pod.vertex(p,-forwardAxis,{.5f-.5f*p.y/w,.5f-.5f*p.z/h},mirrorFeed);
        pod.face(hub,edge,i+1==count?hub+1:edge+1);
    }
}

} // namespace

Mesh sideMirror(Model model,int finish,int side,bool intact) {
    const Spec& s=spec(model);
    if (s.bike) return {};
    Mesh result;
    Geo deck{result,pose({s.eye.x,0,s.eye.z},0)};
    // Both faces share this side's Display section and its single live texture.
    if (side>0 || model==Model::McLarenF1) cabinMirrorPod(deck,s,finish,side,false);
    if (intact) cabinMirrorPod(deck,s,finish,side,true);
    return result;
}

void cabin(Geo g,const Spec& s,bool open) {
    if (s.bike) {
        // The shell carries the tank, pegs and glass on every bike.
        if (s.seatHeight>0) return;
        if (s.model==Model::GoldWing) {
            touringControls(g,s);
            return;
        }
        const Frame mount=clusterMount(s);
        bikeCluster(g.local(mount),s);
        if (s.model==Model::Kite)
            for (float side : {-1.f,1.f}) clusterStay(g,bikeHeadstock(s),mount,side);
    } else {
        carInterior(g,s,open);
        Geo driver=g.local(s.eye);
        driverTorso(driver,true);
        driverLap(driver,s);
    }
}

void occupied(Geo g,const Spec& s,int finish) {
    // Some canopies are smaller than the cabin the driver looks out of. Move the seats in there a little.
    float width=cabinWidth(s);
    V3 shift{};
    if (s.model==Model::Caldera) shift={-.17f,.17f,-.10f}, width=.47f;
    if (s.model==Model::Parallax) shift={-.14f,.03f,-.04f}, width=.58f;
    // The door trim extends 86 mm beyond this half-width. Leave it inside
    // the Monarch's recessed intakes and the Relay's tapered central tub.
    if (s.model==Model::Monarch) width=.61f;
    if (s.model==Model::Relay) width=.50f;
    if (s.model==Model::Valkyrie) width=.435f;
    if (s.model==Model::LaFerrari) width=.62f;
    if (highSeat(s)) shift.x=-.075f;
    Spec fitted=s;
    fitted.eye+=shift;
    const auto first=g.mesh.vertices.size();
    furnishings(g,fitted,width,false);
    if (everyday(s.model)) {
        // The exterior floor narrows between the rear wheel housings.
        Geo deck=g.local({fitted.eye.x,0,fitted.eye.z+cabinFloor(fitted)});
        deck.box({.145f,0,0},{1.21f,2*width,.044f},suede);
        const float length=s.model==Model::Headland?1.27f:.66f;
        deck.box({-.460f-length*.5f,0,0},{length,1.15f,.044f},suede);
        // The outside shell has its own raked windshield and removable lid.
        // Tuck the dash forward of the column under the cowl without lowering
        // the seats, and transform the normals by the inverse transpose.
        const float start=columnMount(fitted).origin.x;
        const float scale=highSeat(s)?.72f:.84f;
        const float slope=s.model==Model::RAV4?.40f:highSeat(s)?.245f:s.model==Model::Model3?.14f:.065f;
        for (auto& vertex : std::span(g.mesh.vertices).subspan(first)) {
            const float reach=vertex.p.x-start;
            if (reach<=0) continue;
            vertex.p.x=start+scale*reach;
            vertex.p.z-=slope*reach;
            vertex.n.x=(vertex.n.x+slope*vertex.n.z)/scale;
            vertex.n=unit(vertex.n);
        }
    }
    const auto parts=cabinControls(s.model,finish);
    auto frames=cabinControlFrames({.model=s.model});
    for (std::size_t i=0;i<parts.size();++i) {
        frames[i].origin+=shift;
        g.mesh.append(parts[i],g.local(frames[i]).frame);
    }
    Geo driver=g.local(fitted.eye);
    driverTorso(driver,false);
    upperSleeves(driver,fitted,frames);
    fullFace(driver.local({-.075f,0,-.028f}),s);
    if (s.model==Model::Valkyrie) fitValkyrieCabin(std::span(g.mesh.vertices).subspan(first));
}

// Local meshes and world frames share the original draw order: wheel, then
// each glove and its sleeve from left to right. Only the frames change in motion.
std::array<Mesh,CabinControlCount> cabinControls(Model model,int finish) {
    const Spec& s=spec(model);
    if (s.bike) return {};
    const bool squared=yoke(s);
    std::array<Mesh,CabinControlCount> parts{steeringControls(s),
        fittedGlove(squared,-1),driverSleeve(),fittedGlove(squared,1),driverSleeve()};
    if (finish) for (auto& part : parts) repaint(part,s.color,paintColor(model,finish));
    return parts;
}

std::array<Frame,CabinControlCount> cabinControlFrames(const Vehicle& v) {
    const Spec& s=spec(v.model);
    if (s.bike) return {};
    auto frames=localControls(s,v.columnAngle);
    const Frame body=v.body();
    for (auto& f : frames) f=body.compose(f);
    return frames;
}

void liveCabin(Geo g,const Vehicle& v,bool cockpit) {
    const Spec& s=spec(v.model);
    if (cockpit || s.model==Model::GoldWing || s.seatHeight>0) liveInstruments(g.local(clusterMount(s)),s,v);
    if (cockpit && !s.bike) upperSleeves(g.local(s.eye),s,localControls(s,v.columnAngle));
    if (cockpit && everyday(s.model)) liveScreen(g.local(centerScreen(s)),s,v);
    if (cockpit && s.model==Model::Stingray) {
        Geo tablet=g.local({s.eye.x,0,s.eye.z}).local(stingrayScreen());
        for (float side : {-1.f,1.f}) {
            const float load=side>0?v.accelDemand:v.brakeDemand;
            for (int i=0;i<16;++i)
                ink(tablet,{-.005f,.009f-.006f*i,.021f*side},.0046f,.013f,
                    load*16<i+.5f?unlitSegment:side>0?dialInk:dialRed);
        }
    }
    if (!s.bike) return;

    const float steer=v.wheels[0].steer;
    const bool apart=v.rider.off() || (!cockpit && v.rider.loose()); // riderParts draws them.
    g.mesh.append(steeringControls(s,!apart),g.local(barTurn(s,steer)).frame);
    if (apart) return;
    static thread_local std::array<std::array<Mesh,2>,ModelCount> jackets;
    Mesh& coat=jackets[static_cast<int>(s.model)][cockpit];
    if (coat.empty()) jacket({coat},s,cockpit);
    g.mesh.append(coat,g.local(riderSpine(s,steer,cockpit)).frame);
    for (float side : {-1.f,1.f}) riderArm(g,g,s,steer,side,cockpit);
}

void saddle(Geo g,const Spec& s) {
    pegs(g,s);
    if (s.model!=Model::GoldWing && s.seatHeight<=0) return;
    const Frame mount=clusterMount(s);
    bikeCluster(g.local(mount),s);
    if (s.seatHeight>0)
        for (float side : {-1.f,1.f}) clusterStay(g,bikeHeadstock(s),mount,side);
}

void rider(Geo hips,Geo head,std::span<const Geo,6> legs,const Spec& s) {
    const V3 hip=riderHip(s),shoulder=riderShoulders(s),face=riderHead(s);
    hips.ellipsoid(hip-V3{.020f,0,.008f},{.119f,.156f,.093f},suit,18,8);
    for (float side : {-1.f,1.f}) hips.ellipsoid(hip+V3{-.028f,.062f*side,-.026f},{.112f,.095f,.094f},suit,14,7);
    head.cone(shoulder,face-.018f*forwardAxis,.061f,.055f,hide,14); // Turns with the head, down into the collar.
    fullFace(head.local(face,0,upright(s)?-.028f:-.065f),s);
    for (int i=0;i<2;++i) {
        const float side=i?1.f:-1.f;
        riderLeg(legs[i],legs[2+i],legs[4+i],s,hip+V3{0,.105f*side,0},side);
    }
}

Rider::Pose saddlePose(const Vehicle& v) {
    const Spec& s=spec(v.model);
    const Frame body=v.body();
    Rider::Pose out;
    const auto put=[&](int joint,V3 p) {out[joint]=body.point(p);};
    const V3 hips=riderHip(s),bow=cross(Up,{v.rider.sway,0});
    const auto bent=[&](V3 p,float f) {Frame lean; turnBody(lean,bow*f); return hips+lean.vector(p-hips);};
    put(4,bent(riderShoulders(s),1)+bent(riderHead(s),1.6f)-bent(riderShoulders(s),1.6f));
    for (int i=0;i<2;++i) {
        const float side=i?1.f:-1.f,down=smooth(0,1,side*v.rider.foot);
        const auto [shoulder,elbow,wrist]=armPose(s,v.wheels[0].steer,side);
        const V3 hip=hips+V3{0,.105f*side,0},knee=riderKnee(s,side),reach=bent(shoulder,1);
        const Frame foot=riderFoot(s,side);
        const V3 peg=foot.point(riderAnkle),toe=foot.point({.105f,0,.045f})-peg;
        // On tiptoe beside the motorcycle, around the peg.
        const V3 ankle=lerp(peg,{hip.x+.05f,side*std::max(.33f,std::abs(peg.y)+.08f),.155f},down)+V3{0,.24f*side*down*(1-down),0};
        put(i,hip);
        put(2+i,reach);
        put(5+i,elbowPosition(reach,wrist,{0,side*.45f,-1},len(elbow-shoulder),len(wrist-elbow)));
        put(7+i,wrist);
        put(9+i,elbowPosition(hip,ankle,lerp(knee-hip,{1,side*.5f,0},down),len(knee-hip),len(knee-peg)));
        put(11+i,ankle);
        put(13+i,ankle+unit(lerp(toe,{.150f,.02f*side,-.115f},down))*len(toe));
    }
    return out;
}

// The same rider in parts that are rigid by themselves, each in its frame of riderFrames.
std::array<Mesh,Rider::Parts> riderParts(Model model,int finish) {
    const Spec& s=spec(model);
    const auto frames=riderFrames(saddlePose({.model=model}));
    std::array<Mesh,Rider::Parts> parts;
    const auto in=[&](int i) {
        const Frame& f=frames[i];
        const auto across=[&](V3 v) {return V3{dot(f.x,v),dot(f.y,v),dot(f.z,v)};};
        return Geo{parts[i],{across(-f.origin),across(forwardAxis),across(rightAxis),across(Up)}};
    };
    const Geo legs[]{in(7),in(8),in(9),in(10),in(11),in(12)};
    rider(in(0),in(2),legs,s);
    jacket(in(1).local(riderSpine(s,0)),s);
    for (int i=0;i<2;++i) {
        const float side=i?1.f:-1.f;
        riderArm(in(3+i),in(5+i),s,0,side);
        gauntlet(in(5+i).local(barTurn(s,0).compose(handHold(s,side))),side);
    }
    if (finish) for (auto& part:parts) repaint(part,s.color,paintColor(model,finish));
    return parts;
}

} // namespace night

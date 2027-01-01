#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat cladding{0x272c30,.47f,.16f}, graphite{0x161a1e,.3f,.28f}, shadow{0x07090c,.79f};
constexpr Mat seal=rubber(0x0c0e11), felt=rubber(0x191a1e);
constexpr Mat alloy=steel(0xa9b0b5,.39f), chrome=steel(0xd7dee1,.2f), gunmetal=steel(0x525961,.36f);
constexpr Mat ruby{0x671020,.18f,.36f}, tailRed=lit(0xf21b13,2.35f), white=lit(0xeaf5ff,4.2f);
constexpr V3 ahead{1,0,0}, outward{0,1,0};
constexpr float front=2.221f, rear=-2.298f, axle=1.345f, archHalf=.497f;
constexpr float scuttle=.725f, hatch=-2.19f, hinge=.77f, latch=2.158f;
constexpr float header=.158f, spoiler=-1.887f;

template<class Path>
void trim(Geo g,Mat m,int count,Path path,float radius) {
    V3 a=path(0.f);
    for(int i=1;i<=count;++i) {
        const V3 b=path(float(i)/count);
        g.tube(a,b,radius,m,5,false);
        a=b;
    }
}

// Keep the axle sections square. Only the overhangs wrap around the lamp housings.
V3 station(float x,float y,float z) {
    const float f=smooth(1.85f,front,x)*(.214f*y*y+.062f*smooth(.704f,.874f,y));
    const float r=smooth(-1.85f,rear,x)*(.151f*y*y+.078f*smooth(.694f,.883f,y));
    return {x-f+r,y,z};
}

float breadth(float x) {
    return section(x,{{rear,.862f},{-2.03f,.892f},{-axle,.901f},{-.92f,.894f},
        {-.23f,.878f},{.58f,.883f},{axle,.901f},{1.82f,.89f},{front,.851f}});
}

float shoulder(float x) {
    return section(x,{{rear,1.148f},{-1.95f,1.123f},{-axle,1.074f},{-.8f,1.031f},
        {.47f,1.001f},{axle,1.019f},{1.73f,1.009f},{front,.985f}});
}

float floorAt(float x) {
    return .277f+.108f*smooth(-1.86f,rear,x)+.044f*smooth(1.86f,front,x);
}

float rocker(float x) {
    return .437f+.16f*smooth(-1.85f,rear,x)+.114f*smooth(1.85f,front,x);
}

V3 flank(float x,float z) {
    const float t=sat((z-floorAt(x))/(shoulder(x)-floorAt(x)));
    const float press=section(t,{{0,-.059f},{.096f,-.021f},{.194f,-.01f},{.23f,-.024f},
        {.315f,-.014f},{.39f,-.029f},{.71f,-.006f},{.918f,0},{.954f,-.006f},{1,0}});
    return station(x,breadth(x)+press*smooth(2.19f,1.82f,std::abs(x)),z);
}

// Keep both folds of the shoulder at the same height over the arches and doors.
void upperFlank(Geo g,Mat paint,int steps,int rows,auto lower) {
    for(bool top:{false,true}) skin(g,paint,steps,top?4:rows,[&](float u,float v){
        const auto [x,z]=lower(u);
        const float high=shoulder(x),crease=lerp(floorAt(x),high,.918f);
        return flank(x,top?lerp(crease,high,v):lerp(z,crease,v));
    },true);
}

void wheelArch(Geo g,Mat paint,bool steering) {
    const float center=steering?axle:-axle,inner=steering?.436f:.621f;
    // Each pair of points follows a corner of the opening and the matching fold on its flare.
    constexpr V2 cut[]={{-.43f,.277f},{-.427f,.551f},{-.397f,.641f},{-.26f,.81f},
        {-.176f,.858f},{0,.872f},{.176f,.858f},{.26f,.81f},{.397f,.641f},{.427f,.551f},{.43f,.277f}};
    constexpr V2 outer[]={{-archHalf,.277f},{-archHalf,.565f},{-.461f,.675f},{-.303f,.866f},
        {-.196f,.925f},{0,.937f},{.196f,.925f},{.303f,.866f},{.461f,.675f},{archHalf,.565f},{archHalf,.277f}};
    const auto rim=[&](int i,float u,float v) {
        const V2 a=lerp(cut[i],cut[i+1],u),b=lerp(outer[i],outer[i+1],u);
        const V2 p=lerp(a,b,v);
        V3 lip=flank(center+p.x,p.y);
        lip.y=lerp(.927f-.045f*smooth(.44f,.277f,p.y),lip.y,smooth(.57f,1,v));
        return lip;
    };
    for(int i=0;i<10;++i) {
        if(i!=0 && i!=9) upperFlank(g,paint,4,4,[&](float u){
            const V2 p=lerp(outer[i],outer[i+1],u);
            return V2{center+p.x,p.y};
        });
        for(auto [a,b]:{V2{0,.57f},V2{.57f,1}}) skin(g,cladding,4,2,[&](float u,float v){
            return rim(i,u,lerp(a,b,v));
        },true);
        const auto well=[&](float u,float y){V3 p=rim(i,u,0); p.y=y; return p;};
        skin(g,graphite,4,1,[&](float u,float v){return rim(i,u,0)-outward*(.03f*v);});
        skin(g,felt,4,1,[&](float u,float v){return lerp(rim(i,u,0)-outward*.03f,well(u,inner),v);});
        g.tri({center,inner,.459f},well(0,inner),well(1,inner),felt);
    }
    g.tri({center,inner,.459f},{center+.43f,inner,.277f},{center-.43f,inner,.277f},felt);
    skin(g,felt,1,1,[&](float u,float v){return V3{center+lerp(-.43f,.43f,u),inner*v,.277f};},true);
    for(int i:{0,9}) skin(g,cladding,3,1,[&](float u,float v){
        const V3 lip=rim(i,i==0?0.f:1.f,u);
        return V3{lip.x,lip.y*v,lip.z};
    },i>0);
}

void lowerBody(Geo g,Mat paint) {
    wheelArch(g,paint,true);
    wheelArch(g,paint,false);
    for(auto [a,b]:{V2{rear,-axle-archHalf},V2{-axle+archHalf,axle-archHalf},V2{axle+archHalf,front}}) {
        const int steps=b-a>1?32:14;
        upperFlank(g,paint,steps,10,[&](float u){
            const float x=lerp(a,b,u);
            return V2{x,rocker(x)};
        });
        skin(g,cladding,steps,5,[&](float u,float v){
            const float x=lerp(a,b,u);
            return flank(x,lerp(floorAt(x),rocker(x),v));
        },true);
        skin(g,graphite,steps,12,[&](float u,float v){
            const float x=lerp(a,b,u);
            return station(x,v*flank(x,floorAt(x)).y,floorAt(x));
        },true);
        trim(g,seal,steps,[&](float u){
            const float x=lerp(a,b,u);
            return flank(x,rocker(x))+outward*.002f;
        },.004f);
    }
    for(bool back:{false,true}) trim(g,seal,12,[&](float u){
        const float x=lerp(back?rear:front,(back?-1.f:1.f)*(axle+.461f),u);
        return flank(x,lerp(back?.749f:.84f,.675f,u))+outward*.002f;
    },.003f);
    skin(g,gunmetal,18,2,[](float u,float v){
        const float x=lerp(-.814f,.814f,u),z=.333f+.023f*v+.032f*smooth(.53f,.82f,std::abs(x));
        return flank(x,z)+outward*.006f;
    },true);
}

V3 belt(float x) {
    const float y=section(x,{{hatch,.781f},{-1.35f,.818f},{-.13f,.823f},{scuttle,.797f}});
    const float z=section(x,{{hatch,1.178f},{-1.6f,1.157f},{-1.22f,1.113f},{-.16f,1.072f},{scuttle,1.063f}});
    return station(x,y,z);
}

V3 deck(float x,float v) {
    const bool back=x<0;
    const float y=back?lerp(.724f,.781f,(x-rear)/(hatch-rear)):
        section(x,{{scuttle,.797f},{hinge,.69f},{1.22f,.687f},{1.81f,.66f},{latch,.586f},{front,.574f}});
    const float crown=back?lerp(1.148f,1.195f,(x-rear)/(hatch-rear)):
        section(x,{{scuttle,1.08f},{hinge,1.093f},{1.135f,1.103f},{1.68f,1.073f},{latch,1.006f},{front,.985f}});
    const float roll=back?smooth(rear,hatch,x):smooth(front,latch,x);
    const float rise=smooth(hinge,1.28f,x)*smooth(latch,1.83f,x);
    const float rib=section(v,{{0,0},{.52f,-.004f},{.73f,.004f},{.803f,.026f},{.96f,.018f},{1,.016f}});
    return station(x,y*v,crown-.017f*v*v*roll+rise*rib);
}

V3 wing(float x,float v) {
    const V3 a=x>=scuttle||x<=hatch?deck(x,1):belt(x);
    const float h=shoulder(x),y=lerp(a.y,breadth(x),v);
    const float lift=.034f*smooth(1.91f,1.51f,x)*smooth(.715f,1.204f,x);
    const float fold=section(v,{{0,0},{.31f,.009f},{.68f,.021f+lift},{.81f,.018f+lift},{1,0}});
    return station(x,y,lerp(a.z,h,v)+fold*smooth(rear,hatch,x)*smooth(front,latch,x));
}

void shoulders(Geo g,Mat paint) {
    for(auto [a,b]:{V2{rear,hatch},V2{hatch,-1.8f},V2{-1.8f,-.8f},V2{-.8f,scuttle},
                    V2{scuttle,hinge},V2{hinge,latch},V2{latch,front}}) {
        const int n=std::max(4,int((b-a)*27));
        skin(g,paint,n,9,[&](float u,float v){return wing(lerp(a,b,u),v);});
        if(b<=hatch || a==scuttle || a==latch)
            skin(g,a==scuttle?graphite:paint,n,16,[&](float u,float v){return deck(lerp(a,b,u),v);});
    }
}

void bonnet(Geo g,Mat paint) {
    const auto lid=[](float u,float v){return deck(lerp(hinge,latch,u),v);};
    const auto lining=[&](float u,float v){return lid(u,v)-Up*(.021f+.015f*std::sin(Pi*u)*(1-v*v));};
    skin(g,paint,36,20,lid);
    skin(g,graphite,18,10,lining,true);
    skin(g,seal,36,1,[&](float u,float v){return lerp(lid(u,1),lining(u,1),v);});
    trim(g,seal,36,[&](float u){return lid(u,1);},.003f);
    for(float end:{0.f,1.f}) {
        skin(g,seal,20,1,[&](float u,float v){return lerp(lid(end,u),lining(end,u),v);},end>0);
        trim(g,seal,20,[&](float v){return lid(end,v);},.003f);
        trim(g,cladding,12,[&](float u){return lining(.14f+.68f*u,lerp(.15f+.68f*end,.47f,u));},.011f);
    }
}


V3 roof(float x,float v) {
    const float y=section(x,{{spoiler,.662f},{-1.28f,.681f},{-.49f,.685f},{header,.666f}});
    const float z=section(x,{{spoiler,1.622f},{-1.53f,1.653f},{-.63f,1.665f},{-.28f,1.66f},{header,1.628f}});
    return {x+.084f*(1-v*v)*smooth(-.48f,header,x),v*y,z-.027f*v*v-.021f*v*v*v*v*v*v};
}

V3 sideWindow(float base,float top,float v) {
    return lerp(belt(base),roof(top,1),v)+outward*(.084f*v*(1-v));
}

V3 screen(bool back,float u,float v) {
    const V3 a=deck(back?hatch:scuttle,v),b=roof(back?spoiler:header,v);
    const float bow=(back?-.084f:.128f)*(1-v*v);
    return lerp(a,b,u)+V3{bow,.084f*v,.035f*(1-v*v)}*(u*(1-u));
}

void glasshouse(Geo g,Mat paint) {
    skin(g,paint,32,14,[](float u,float v){return roof(lerp(spoiler,header,u),v);});
    for(bool back:{false,true}) {
        const auto patch=[&](float a,float b,float c,float d,Mat m,int n,int k){
            skin(g,m,n,k,[&](float u,float v){return screen(back,lerp(a,b,u),lerp(c,d,v));},!back);
        };
        const float width=back?.899f:.932f;
        patch(0,.078f,0,width,graphite,2,17);
        patch(.078f,.956f,0,width,clear(back?137:80),13,17);
        patch(.956f,1,0,width,seal,2,17);
        patch(0,1,width,width+.022f,seal,17,1);
        patch(0,1,width+.022f,1,back?graphite:paint,17,3);
        trim(g,seal,18,[&](float v){return screen(back,0,v);},.005f);
        trim(g,seal,16,[&](float u){return screen(back,u,width);},.004f);
    }
    // Each mullion has a separate foot and head, including the swept quarter-light and black rear pillar.
    const auto strip=[&](V2 a,V2 b,Mat m,int n,bool window=false,float kick=0.f){
        const auto point=[&](float u,float v){
            V2 x=lerp(a,b,u);
            const float rise=kick*smooth(.78f,0,u);
            const float t=v<.046f?lerp(0.f,.046f+rise,v/.046f):v+rise*sat((.89f-v)/.844f);
            V3 p=sideWindow(x.x,x.y,t);
            if(window) p.y-=.008f*smooth(0,.046f,std::min(u,1-u))*smooth(0,.046f,v)*smooth(.93f,.89f,v);
            return p;
        };
        for(auto [lo,hi]:{V2{0,.046f},V2{.046f,.89f},V2{.89f,.93f},V2{.93f,1}}) {
            Mat finish=m;
            if(lo==.93f) finish=paint;
            else if(window && lo!=.046f) finish=seal;
            if(kick && lo==0) finish=paint;
            skin(g,finish,n,hi-lo>.5f?9:kick && lo==0?5:2,[&](float u,float v){return point(u,lerp(lo,hi,v));},true);
        }
        if(window) for(float u:{0.f,1.f})
            trim(g,seal,10,[&](float v){return point(u,v*.92f);},.008f);
        trim(g,graphite,n,[&](float u){return point(u,.046f)+outward*.006f;},.007f);
        trim(g,alloy,n,[&](float u){return point(u,.916f)+outward*.005f;},.0055f);
    };
    constexpr V2 backEdge{hatch,spoiler},quarter{-1.982f,-1.734f},post{-1.31f,-1.386f};
    constexpr V2 rearDoor{-1.198f,-1.235f},aftB{-.256f,-.364f},foreB{-.126f,-.217f};
    constexpr V2 frontDoor{.618f,.084f},corner{scuttle,header};
    strip(backEdge,quarter,graphite,6);
    strip(quarter,post,clear(155),14,true,.26f);
    strip(post,rearDoor,graphite,3);
    strip(rearDoor,aftB,clear(127),18,true);
    strip(aftB,foreB,graphite,3);
    strip(foreB,frontDoor,clear(89),16,true);
    strip(frontDoor,corner,paint,4);
    for(V2 x:{V2{-1.242f,-1.272f},V2{-.181f,-.289f}}) {
        trim(g,seal,11,[&](float v){return sideWindow(x.x,x.y,v)+outward*.003f;},.0035f);
        trim(g,seal,5,[&](float v){return roof(x.y,1-.121f*v)+Up*.002f;},.003f);
    }
    for(float v:{.851f,.89f}) trim(g,seal,28,[&](float u){
        return roof(lerp(spoiler,header,u),v);
    },.003f);
    // Separate raised rails, with daylight between the two end castings.
    const auto rail=[](float u,float v){
        const float x=lerp(-1.765f,.031f,u);
        V3 p=roof(x,.84f);
        p.z=1.742f-.042f*(2*u-1)*(2*u-1)-.033f*v;
        return p;
    };
    for(int i=0;i<14;++i) g.beam(rail(i/14.f,.5f),rail((i+1)/14.f,.5f),.045f,.033f,graphite);
    for(float u:{0.f,1.f}) {
        const float d=u>0?-1.f:1.f;
        const float x=rail(u,1).x;
        const V3 base=roof(x-.045f*d,.84f),toe=roof(x+.145f*d,.84f);
        g.beam(base,toe,.074f,.021f,seal);
        g.beam(base+ahead*(.011f*d),rail(u+.041f*d,.5f),.057f,.041f,cladding);
        g.beam(rail(u+.04f*d,.74f),toe-ahead*(.012f*d),.056f,.03f,cladding);
    }
}

void doorFurniture(Geo g,Mat paint) {
    for(float cut:{-1.242f,-.181f,.817f}) {
        const auto edge=[&](float u){
            const float x=cut< -1?section(u,{{0,-.825f},{.253f,-.831f},{.61f,-.957f},{.84f,-1.121f},{1,cut}}):
                cut+.026f*std::sin(Pi*u);
            return flank(x,lerp(.443f,shoulder(x),u))+outward*.003f;
        };
        trim(g,seal,22,edge,.0036f);
        if(cut>0) {
            trim(g,seal,8,[&](float u){return wing(cut,lerp(1.f,.45f,u));},.0036f);
            trim(g,seal,9,[&](float u){return wing(lerp(cut,scuttle,u),.45f*(1-u));},.0036f);
        } else trim(g,seal,10,[&](float u){return wing(cut,u);},.0036f);
    }
    for(float x:{-1.027f,-.023f}) {
        V3 p=flank(x,shoulder(x)-.071f);
        g.ellipsoid(p,{.1f,.009f,.038f},graphite,14,6);
        g.ellipsoid(p+outward*.003f,{.09f,.009f,.03f},paint,12,6);
        for(float d:{-1.f,1.f}) g.beam(p+ahead*(d*.079f),p+ahead*(d*.068f)+outward*.033f,.028f,.021f,paint);
        g.ellipsoid(p+outward*.031f,{.088f,.017f,.015f},paint,16,6);
        g.beam(p+V3{-.065f,.043f,.002f},p+V3{-.062f,.043f,.002f},.009f,.016f,seal);
    }
    const V3 foot=wing(.493f,.66f);
    g.ellipsoid(foot,{.086f,.039f,.021f},seal,12,6);
    g.beam(foot,{.463f,.936f,1.143f},.062f,.043f,graphite);
    g.beam({.463f,.935f,1.141f},{.416f,1.006f,1.16f},.056f,.041f,graphite);
    const auto shell=[](float u,float v){
        const float a=Tau*v,f=std::sqrt(1-.984f*u*u);
        const float c=std::cos(a)*f,s=std::sin(a)*f;
        return V3{.358f+.138f*u+.029f*c,1.024f+.111f*c,1.199f+.067f*s+.011f*c};
    };
    for(float k:{0.f,.5f}) skin(g,k?graphite:paint,9,12,[&](float u,float v){return shell(u,k+.5f*v);},true);
    const V3 center{.358f,1.024f,1.199f};
    const auto rim=[&](float v){return lerp(center,shell(0,v),.881f)+ahead*.005f;};
    for(int i=0;i<24;++i) {
        const float a=i/24.f,b=(i+1)/24.f;
        g.quad(shell(0,a),rim(a),rim(b),shell(0,b),seal);
        g.tri(center+ahead*.003f,rim(b),rim(a),glass(0xa6bcc7,.83f));
        g.tri({.501f,1.024f,1.199f},shell(1,a),shell(1,b),graphite);
    }
    // Smoked indicator wrapping onto the leading edge of the mirror cap.
    const auto repeater=[&](float u,float v,float lift){
        return shell(.21f+.764f*u,.981f+.036f*v)+unit(outward+ahead*u)*lift;
    };
    skin(g,gunmetal,10,2,[&](float u,float v){return repeater(u,v,.002f);},true);
    skin(g,alloy,10,1,[&](float u,float v){return repeater(.04f+.92f*u,.27f+.46f*v,.004f);},true);
}

void fuelDoor(Geo g) {
    // The driver's side flap fits between the flare and the end of the lamp.
    trim(g,seal,24,[](float t){
        const V2 d=dir(Tau*t);
        const auto corner=[](float a){return std::copysign(std::sqrt(std::abs(a)),a);};
        V3 p=flank(-1.751f+.076f*corner(d.x),.941f+.07f*corner(d.y));
        p.y=-p.y-.002f;
        return p;
    },.0028f);
}

void wipers(Geo g) {
    for(float side:{-1.f,1.f}) {
        const auto blade=[&](float u){
            const float span=side<0?lerp(.023f,.893f,u):lerp(-.082f,.644f,u);
            V3 p=screen(false,(side<0?.066f:.102f)+.032f*u,std::abs(span));
            p.y*=span<0?-side:side;
            return p+V3{.005f,0,.006f};
        };
        const V3 foot=screen(false,.021f,side<0?.213f:.659f);
        const V3 mount{foot.x,side*foot.y,foot.z};
        trim(g,seal,12,blade,.007f);
        g.tube(mount,mount+Up*.019f,.015f,cladding,8);
        g.beam(mount+Up*.016f,blade(.52f)+Up*.006f,.016f,.009f,graphite);
    }
    const auto rearBlade=[](float u){return screen(true,.153f+.04f*u,.144f+.61f*u)-ahead*.016f;};
    const V3 pivot=screen(true,.038f,0);
    g.tube(pivot+ahead*.012f,pivot-ahead*.031f,.023f,graphite,12);
    g.beam(pivot-ahead*.026f,rearBlade(.47f)-ahead*.004f,.02f,.016f,graphite);
    trim(g,seal,10,rearBlade,.008f);
}


void engineBay(Geo g) {
    const auto rim=[](float u,float v){return deck(lerp(hinge,latch,u),v)-Up*.02f;};
    const auto well=[](float u,float v){return V3{lerp(.874f,1.98f,u),.415f*v,.553f};};
    for(float end:{0.f,1.f}) {
        skin(g,graphite,20,1,[&](float u,float v){return rim(end,u)+Up*(.02f*v);},end>0);
        skin(g,cladding,14,3,[&](float u,float v){return lerp(rim(end,u),well(end,u),v);},end==0);
        trim(g,seal,12,[&](float u){return rim(end,u);},.014f);
    }
    skin(g,graphite,36,1,[&](float u,float v){return rim(u,1)+Up*(.02f*v);});
    skin(g,graphite,22,4,[&](float u,float v){return lerp(rim(u,1),well(u,1),v);},true);
    trim(g,seal,22,[&](float u){return rim(u,1);},.013f);
    skin(g,shadow,3,2,well);
    g.box({1.349f,.17f,.727f},{.476f,.34f,.313f},gunmetal);
    g.box({1.358f,.166f,.898f},{.395f,.332f,.103f},graphite);
    g.box({1.351f,.167f,.952f},{.139f,.334f,.016f},cladding);
    for(int i=0;i<6;++i) g.box({1.302f+i*.019f,.169f,.96f},{.008f,.304f,.009f},gunmetal);
    for(float y:{.077f,.225f}) {
        g.tube({1.509f,y,.84f},{1.602f,y,.878f},.047f,cladding,9);
        g.tube({1.602f,y,.878f},{1.715f,y,.649f},.046f,cladding,9);
    }
    g.box({1.922f,.193f,.693f},{.064f,.387f,.288f},graphite);
    g.beam({1.944f,0,.859f},{1.944f,.417f,.859f},.071f,.043f,gunmetal);
    g.box({1.147f,.427f,.854f},{.297f,.19f,.135f},cladding);
    g.tube({1.023f,.435f,.897f},{1.023f,.435f,.946f},.043f,alloy,12);
    for(int i=0;i<5;++i) g.box({1.12f+i*.034f,.427f,.926f},{.011f,.163f,.01f},graphite);
    g.tube({1.297f,.373f,.879f},{1.71f,.379f,.777f},.025f,seal,8);
}

void grille(Geo g,Mat paint) {
    constexpr V2 edge[]={{.397f,.458f},{.501f,.551f},{.547f,.612f},{.463f,.841f},{.39f,.899f}};
    const auto face=[](float y,float z,float depth){
        return station(front,y,z)+ahead*depth;
    };
    const auto surround=[&](V2 p,float u,float inset,float depth){
        return face((p.x-inset)*u,lerp(p.y,.6785f,2.1f*inset),depth);
    };
    const auto band=[&](float lo,float hi,Mat m){
        skin(g,m,26,3,[&](float u,float v){return face(.851f*u,lerp(lo,hi,v),0);});
    };
    band(.321f,.458f,cladding);
    band(.899f,.985f,paint);
    // The lip folds into a deep aperture. No painted sheet behind the grille.
    for(int i=0;i<4;++i) {
        const auto border=[&](float v){return lerp(edge[i],edge[i+1],v);};
        skin(g,i==0?cladding:paint,12,5,[&](float u,float v){
            const V2 p=border(v);
            return face(lerp(p.x,.851f,u),p.y,0);
        });
        skin(g,graphite,2,5,[&](float u,float v){
            return surround(border(v),1,.033f*u,.024f*u);
        },true);
        skin(g,cladding,2,5,[&](float u,float v){
            return surround(border(v),1,.033f+.02f*u,lerp(.024f,-.063f,u));
        },true);
        skin(g,shadow,12,3,[&](float u,float v){
            return surround(border(v),u,.053f,-.063f);
        });
    }
    for(int i:{0,4}) {
        const V2 p=edge[i];
        for(int j=0;j<2;++j) skin(g,j?cladding:graphite,14,1,[&](float u,float v){
            float reach=j?.033f+.02f*v:.033f*v;
            return surround(p,u,reach,j?lerp(.024f,-.063f,v):.024f*v);
        },i==4);
    }
    // Diamond lattice behind the heavy transverse bridge.
    for(int row=0;row<8;++row) {
        const float z=.499f+row*.05f;
        const float reach=section(z,{{.476f,.355f},{.617f,.478f},{.808f,.415f},{.86f,.34f}});
        for(int j=0;j<10;++j) {
            const float y=.049f*j;
            if(y+.049f>reach) break;
            const float dz=((j+row)%2?.023f:-.023f);
            g.beam(face(y,z+dz,-.027f),face(y+.049f,z-dz,-.027f),.011f,.012f,cladding);
        }
    }
    for(float z:{.553f,.645f,.818f}) skin(g,graphite,12,1,[&](float u,float v){
        return face((z<.61f?.464f:z<.8f?.492f:.439f)*u,z+.018f*v,-.014f+.013f*v);
    });
    const auto bridge=[&](float u,float v){
        return face(.501f*u,.685f+.034f*u*u+v*(.093f-.028f*u),.034f-.012f*u*u);
    };
    skin(g,graphite,16,2,bridge);
    for(float t:{0.f,1.f}) skin(g,t?gunmetal:cladding,16,1,[&](float u,float v){
        return bridge(u,t)-ahead*(.079f*v);
    },t==0);
    trim(g,gunmetal,14,[&](float u){return bridge(u,.84f)+ahead*.002f;},.004f);
}

void headlamp(Geo g,V3 socket) {
    const auto lens=[](float u,float v,float depth){
        const float y=lerp(.42f,.851f,u);
        const float low=section(u,{{0,.898f},{.19f,.844f},{.47f,.816f},{.782f,.835f},{1,.908f}});
        const float high=section(u,{{0,.923f},{.59f,.959f},{1,.982f}});
        return station(front,y,lerp(low,high,v))+ahead*depth;
    };
    skin(g,glass(0x202c38,.45f),22,5,[&](float u,float v){return lens(u,v,.008f);});
    for(float t:{0.f,1.f}) {
        skin(g,graphite,22,1,[&](float u,float v){return lens(u,t,.008f*v);},t>0);
        skin(g,graphite,5,1,[&](float u,float v){return lens(t,u,.008f*v);},t==0);
        trim(g,seal,22,[&](float u){return lens(u,t,.009f);},.005f);
    }
    skin(g,chrome,22,2,[&](float u,float v){return lens(u,.045f+.176f*v,.011f);});
    skin(g,white,20,1,[&](float u,float v){return lens(.038f+.85f*u,.092f+.102f*v,.014f);});
    skin(g,white,12,1,[&](float u,float v){return lens(.053f+.429f*u,.797f+.085f*v,.014f);});
    const V3 axis=unit(V3{1,.282f,.012f});
    for(int i=0;i<2;++i) {
        const V3 p=i?lens(.424f,.542f,.016f):socket;
        const float r=i?.034f:.042f;
        g.cone(p-axis*.017f,p+axis*.003f,r*1.15f,r,gunmetal,16);
        g.torus(p+axis*.004f,axis,r*.892f,.004f,chrome,18,5);
        g.cone(p+axis*.003f,p+axis*.011f,r*.8f,r*.59f,glass(0x94b9d2),16);
        g.tube(p+axis*.011f,p+axis*.013f,r*.53f,i?alloy:lit(0xfff9e8,9),16);
    }
    for(int i=0;i<5;++i) {
        const float a=.828f+i*.03f;
        skin(g,lit(0xff8b20,.9f),2,1,[&](float u,float v){return lens(a+.019f*u,.28f+.51f*v,.013f);});
    }
    skin(g,graphite,12,3,[](float u,float v){
        const float x=lerp(2.005f,front,u);
        return flank(x,lerp(.978f-.07f*u,.989f-.007f*u,v))+outward*.004f;
    },true);
    trim(g,lit(0xff8b20,.8f),10,[](float u){
        return flank(lerp(2.039f,front,u),.977f-.032f*u)+outward*.008f;
    },.005f);
}

void foglamp(Geo g) {
    const auto niche=[](float u,float v,float depth){
        const float lo=section(v,{{0,.563f},{.25f,.608f},{1,.585f}});
        const float hi=section(v,{{0,.793f},{.55f,.824f},{1,.761f}});
        return station(front,lerp(lo,hi,u),.453f+.304f*v+.023f*u)+ahead*depth;
    };
    skin(g,graphite,11,8,[&](float u,float v){return niche(u,v,.01f);});
    for(float k:{0.f,1.f}) {
        skin(g,cladding,11,1,[&](float u,float v){return niche(u,k,.01f*v);},k>0);
        skin(g,cladding,8,1,[&](float u,float v){return niche(k,u,.01f*v);},k==0);
        trim(g,cladding,10,[&](float v){return niche(k,v,.01f);},.013f);
    }
    const V3 p=niche(.48f,.441f,.027f),axis=unit(V3{1,.32f,0});
    g.cone(p-axis*.026f,p,.091f,.077f,shadow,18);
    g.torus(p,axis,.069f,.008f,gunmetal,20,6);
    g.cone(p,p+axis*.008f,.053f,.044f,chrome,16);
    g.tube(p+axis*.008f,p+axis*.011f,.042f,lit(0xfff1cf,1.2f),16);
    for(float v:{.816f,.898f})
        trim(g,cladding,7,[&](float u){return niche(.105f+.79f*u,v,.014f);},.006f);
}


V3 tail(float y,float z) {
    const float relief=.046f*smooth(.687f,.756f,z)*smooth(.966f,.914f,z)*smooth(.365f,.208f,y);
    const float bumper=.053f*smooth(.385f,.521f,z)*smooth(.7f,.597f,z)*smooth(.862f,.572f,y);
    return station(rear,y,z)+ahead*(relief-bumper);
}

void liftgate(Geo g,Mat paint) {
    for(auto [lo,hi]:{V2{.385f,.597f},V2{.597f,.676f},V2{.676f,.756f},V2{.756f,.914f},
                      V2{.914f,.966f},V2{.966f,1.148f}})
        skin(g,lo<.597f?cladding:paint,28,5,[&](float u,float v){
            return tail(.862f*u,lerp(lo,hi,v));
        },true);
    trim(g,seal,28,[](float u){return tail(.862f*u,.597f);},.004f);
    trim(g,seal,20,[](float u){
        return tail(.524f*u,.669f+.013f*u*u)-ahead*.002f;
    },.0035f);
    trim(g,seal,18,[](float u){
        const float y=section(u,{{0,.524f},{.092f,.577f},{.64f,.617f},{1,.625f}});
        return tail(y,.682f+.466f*u)-ahead*.003f;
    },.0035f);
    trim(g,seal,10,[](float u){
        const float x=lerp(rear,hatch,u);
        return deck(x,lerp(.625f/.724f,1.f,u));
    },.0035f);
    skin(g,graphite,18,2,[](float u,float v){
        return tail(.478f*u,.936f+.055f*v+.039f*u*u)-ahead*.011f;
    },true);
    skin(g,alloy,18,2,[](float u,float v){
        return tail(.481f*u,.974f+.027f*v+.039f*u*u)-ahead*.017f;
    },true);
    skin(g,graphite,14,2,[](float u,float v){
        return tail(.518f*u,.6f+.036f*v)-ahead*.004f;
    },true);
    for(int i=0;i<9;++i) {
        float y=.038f+i*.056f;
        g.beam(tail(y,.603f)-ahead*.006f,tail(y,.63f)-ahead*.006f,.009f,.006f,cladding);
    }
    const auto reflector=[](float u,float v){
        return tail(.625f+.187f*u,.486f+.043f*u+(.044f-.016f*u)*v);
    };
    skin(g,shadow,10,2,[&](float u,float v){return reflector(u,v)-ahead*.005f;},true);
    skin(g,ruby,10,2,[&](float u,float v){return reflector(.061f+.884f*u,.153f+.689f*v)-ahead*.009f;},true);
    trim(g,lit(0xce1d17,.64f),10,[&](float u){return reflector(.072f+.861f*u,.54f)-ahead*.012f;},.005f);
}

V3 tailLamp(float u,float v,float depth) {
    const float low=section(u,{{0,1.013f},{.204f,.993f},{.478f,.986f},{.56f,.958f},{.86f,.968f},{1,1.016f}});
    const float high=section(u,{{0,1.056f},{.295f,1.098f},{.622f,1.123f},{1,1.118f}});
    return tail(.323f+.539f*u,lerp(low,high,v))-ahead*depth;
}

void rearLamps(Geo g) {
    const auto strip=[&](float a,float b,float c,float d,Mat m,float depth){
        skin(g,m,std::max(2,int((b-a)*26)),2,[&](float u,float v){
            return tailLamp(lerp(a,b,u),lerp(c,d,v),depth);
        },true);
    };
    strip(0,1,0,1,graphite,.01f);
    strip(.02f,.986f,.052f,.96f,ruby,.013f);
    for(float k:{0.f,1.f}) {
        skin(g,graphite,24,1,[&](float u,float v){return tailLamp(u,k,.01f*v);},k==0);
        skin(g,graphite,3,1,[&](float u,float v){return tailLamp(k,u,.01f*v);},k>0);
        trim(g,seal,24,[&](float u){return tailLamp(u,k,.011f);},.004f);
    }
    strip(.04f,1,.766f,.899f,tailRed,.017f);
    strip(.545f,.934f,.096f,.208f,tailRed,.017f);
    strip(.889f,.934f,.208f,.766f,tailRed,.017f);
    strip(.14f,.471f,.164f,.569f,alloy,.016f);
    strip(.803f,.881f,.284f,.554f,{0xad5223,.23f,.28f},.016f);
    for(int j=0;j<4;++j) {
        const float u=.81f+.018f*j;
        strip(u,u+.008f,.308f,.53f,glass(0xdc8832),.019f);
    }
    for(int j=0;j<7;++j) {
        const float u=.15f+.044f*j;
        strip(u,u+.009f,.198f,.532f,chrome,.019f);
    }
    trim(g,seal,4,[](float u){return tailLamp(.557f,u,.019f);},.004f);
    const auto side=[](float u,float v){
        const float x=lerp(rear,-1.844f,u);
        return flank(x,lerp(1.016f+.071f*u,1.118f-.019f*u,v));
    };
    skin(g,ruby,16,3,[&](float u,float v){return side(u,v)+outward*.006f;},true);
    skin(g,tailRed,16,1,[&](float u,float v){return side(u,.7f+.17f*v)+outward*.01f;},true);
    skin(g,ruby,1,3,[&](float u,float v){
        return lerp(tailLamp(1,v,.01f),side(0,v)+outward*.006f,u);
    },true);
    skin(g,tailRed,1,1,[&](float u,float v){
        return lerp(tailLamp(1,.766f+.133f*v,.017f),side(0,.7f+.17f*v)+outward*.01f,u);
    },true);
}

void skidPlate(Geo g,bool back) {
    const auto guard=[&](float u,float v){
        const float y=lerp(back?.48f:.535f,back?.538f:.439f,v)*u;
        const float z=(back?.299f:.289f)+(back?.181f:.152f)*v+.026f*smooth(.73f,1,u);
        if(back) return tail(y,z)-ahead*(.021f*smooth(.458f,.37f,z)+.006f);
        return station(front,y,z)+ahead*(.038f-.017f*v*v);
    };
    skin(g,alloy,18,8,guard,back);
    for(float k:{0.f,1.f}) skin(g,gunmetal,18,1,[&](float u,float v){
        return guard(u,k)+ahead*((back?1.f:-1.f)*v*(k?.058f:.304f));
    },back!=(k==0));
    skin(g,gunmetal,8,1,[&](float u,float v){
        return guard(1,u)+ahead*((back?1.f:-1.f)*v*lerp(.304f,.058f,u));
    },!back);
    for(float a:{.114f,.365f,.621f}) {
        skin(g,gunmetal,2,6,[&](float u,float v){
            return guard(a+.118f*u,.084f+.606f*v)+ahead*(back?-.004f:.004f);
        },back);
        const V3 bolt=guard(a+.06f,.852f);
        g.tube(bolt,bolt+ahead*(back?-.007f:.007f),.009f,gunmetal,6);
    }
}

void exhaustTip(Geo g,const Spec& s) {
    const V3 p=s.tailpipe;
    const float r=s.outlet;
    g.cone(p+ahead*.116f,p+ahead*.073f,r*.9f,r+.006f,alloy,18,false);
    g.tube(p+ahead*.073f,p,r+.006f,chrome,18,false);
    g.torus(p,ahead,r+.003f,.003f,chrome,18,5);
    g.tube(p+ahead*.073f,p,r,shadow,18,false);
    g.tube(p+ahead*.075f,p+ahead*.073f,r,shadow,16);
}

V3 blade(float u,float v,float t) {
    V3 p=roof(spoiler,v);
    return p+V3{-(.279f-.074f*v*v)*u,.056f*u*v,.024f*std::sin(Pi*u)-.013f*u-t*(.052f-.018f*u)};
}

void roofSpoiler(Geo g,Mat paint) {
    for(float k:{0.f,1.f}) {
        skin(g,k?graphite:paint,7,16,[&](float u,float v){return blade(u,v,k);},k==0);
        skin(g,k?graphite:seal,16,1,[&](float u,float v){return blade(k,u,v);},k==0);
    }
    skin(g,paint,7,2,[&](float u,float v){return blade(u,1,v);},true);
    skin(g,graphite,8,2,[](float u,float v){return blade(1,.33f*u,v)-ahead*.004f;});
    skin(g,ruby,8,2,[](float u,float v){return blade(1,.311f*u,.124f+.74f*v)-ahead*.007f;});
    const auto fin=[](float u,float v){
        const float x=lerp(-1.644f,-1.443f,u),rise=section(u,{{0,0},{.157f,.08f},{.38f,.069f},{1,0}});
        const float y=.002f+.029f*std::sin(Pi*u)*(1-v*v);
        return V3{x,y,roof(x,0).z-.004f+v*(.006f+rise)};
    };
    skin(g,paint,14,4,fin,true);
    skin(g,paint,14,1,[&](float u,float v){
        V3 p=fin(u,1);
        p.y*=v;
        return p;
    });
}

} // namespace

void rav4(Geo g,const Spec& s,Mesh* hood) {
    Mesh body,panel;
    Geo half{body};
    const Mat paint=lacquer(s.color);
    lowerBody(half,paint);
    shoulders(half,paint);
    glasshouse(half,paint);
    doorFurniture(half,paint);
    grille(half,paint);
    headlamp(half,s.head);
    foglamp(half);
    liftgate(half,paint);
    rearLamps(half);
    roofSpoiler(half,paint);
    skidPlate(half,false);
    skidPlate(half,true);
    exhaustTip(half,s);
    if(hood) engineBay(half);
    bonnet({panel},paint);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,panel);

    fuelDoor(g);
    wipers(g);
    g.box(s.plate+ahead*.033f,{.038f,.418f,.171f},graphite);
    g.box(s.plate+V3{.018f,0,.091f},{.041f,.432f,.013f},cladding);
    g.tube(s.plate+V3{0,0,.088f},s.plate+V3{-.009f,0,.088f},.009f,glass(),10);
    g.text({2.259f,0,.731f},-outward,Up,"TOYOTA",.047f,alloy,.84f);
    g.text({-2.309f,0,1.054f},outward,Up,"TOYOTA",.031f,chrome,.79f);
    g.text({-2.274f,-.47f,.768f},unit(V3{-.142f,1,0}),Up,"RAV4",.043f,chrome,.83f);
    g.text({-2.274f,.47f,.768f},unit(V3{.142f,1,0}),Up,"ADVENTURE",.023f,chrome,.79f);
    g.text({-2.274f,.47f,.735f},unit(V3{.142f,1,0}),Up,"AWD",.021f,alloy,.87f);
}

void rav4Lamps(Geo g,Mat brake,bool reversing) {
    for(float side:{-1.f,1.f}) {
        const auto cell=[&](float a,float b,float c,float d,Mat finish){
            const auto point=[&](float u,float v){
                V3 p=tailLamp(u,v,.023f);
                p.y*=side;
                return p;
            };
            if(side>0) std::swap(a,b);
            g.quad(point(a,c),point(b,c),point(b,d),point(a,d),finish);
        };
        for(int i=0;i<6;++i) {
            const float u=.574f+.037f*i;
            cell(u,u+.032f,.306f,.662f,brake);
        }
        if(reversing) for(int i=0;i<4;++i) {
            const float u=.164f+i*.071f;
            cell(u,u+.071f,.212f,.528f,lit(0xfff8e9,6));
        }
    }
    skin(g,brake,12,1,[](float u,float v){
        return blade(1,lerp(-.294f,.294f,u),.219f+.564f*v)-ahead*.01f;
    });
}

} // namespace night

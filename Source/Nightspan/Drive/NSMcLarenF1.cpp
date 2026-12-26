#include "NSCoachwork.h"

namespace night {
namespace {

constexpr float tail=-1.958f, nose=2.329f, axle=1.359f;
constexpr float rearCut=.394f, frontCut=.361f;
constexpr float quarter=-.84f, pillar=.86f, hinge=1.105f, latch=2.125f;
constexpr float rearDoor=-axle+rearCut, frontDoor=axle-frontCut;
constexpr V3 ahead{1,0,0}, across{0,1,0};
constexpr Mat seal=rubber(0x0c1013), liner=rubber(0x181a1c);
constexpr Mat shadow{0x040609,.81f}, graphite{0x22272d,.32f,.38f};
constexpr Mat alloy=steel(0x9ba4ac,.27f), polished=steel(0xe4edf0,.16f);
constexpr Mat ruby{0x8c0c16,.16f,.27f,.14f}, amber{0xe86009,.22f,.29f,.22f};
constexpr Mat pane=glass(0x172532);
constexpr V3 head{1.921f,.605f,.532f};

template<class Path>
void trace(Geo g,Mat m,int count,Path path,float radius=.0027f) {
    auto a=path(0.f);
    for(int i=1;i<=count;++i) {
        const V3 b=path(float(i)/count);
        g.tube(a,b,radius,m,4,false);
        a=b;
    }
}

// The bumper wraps begin beyond the wheel openings. Keep the hubs at +/-1.359.
V3 station(float x,float y,float z) {
    const float f=smooth(axle+frontCut,nose,x), b=smooth(-axle-rearCut,tail,x);
    return {x-f*(.223f*y*y+.099f*smooth(.699f,.89f,y))
             +b*(.045f*y*y+.079f*smooth(.739f,.916f,y)),y,z};
}

float breadth(float x) {
    return section(x,{{tail,.877f},{-1.69f,.904f},{-axle,.910f},{-.99f,.898f},
        {-.58f,.878f},{.19f,.868f},{.81f,.891f},{axle,.906f},{1.746f,.902f},{nose,.852f}});
}

float shoulder(float x) {
    return section(x,{{tail,.779f},{-1.775f,.809f},{-axle,.821f},{-.981f,.818f},
        {-.62f,.795f},{.18f,.704f},{.67f,.683f},{1.014f,.701f},{axle,.723f},
        {1.61f,.702f},{1.828f,.616f},{2.094f,.459f},{nose,.301f}});
}

float sill(float x) {
    return .126f+.084f*smooth(-1.734f,tail,x)-.012f*smooth(1.83f,nose,x);
}

V3 side(float x,float z) {
    const float v=sat((z-sill(x))/(shoulder(x)-sill(x)));
    const float recess=section(v,{{0,.041f},{.08f,.019f},{.21f,.012f},{.72f,0},{1,.008f}});
    return station(x,breadth(x)-recess,z);
}

V3 bonnet(float x,float v) {
    const float y=v*section(x,{{hinge,.422f},{1.469f,.388f},{2.057f,.274f},
                                {latch,.234f},{nose,.225f}});
    const float h=section(x,{{hinge,.693f},{1.406f,.646f},{1.807f,.559f},
                            {latch,.436f},{nose,.348f}});
    const float spine=.014f*smooth(2.062f,1.305f,x)*(1-smooth(.03f,.61f,v));
    return station(x,y,h+spine-.012f*v*v);
}

// Glass edges also form the boundaries of the roof, cowl and quarter panels.
V3 screen(float u,float v) {
    const float x=lerp(1.06f-.20f*v*v,.324f-.074f*v*v,u);
    const float z=lerp(.727f+.024f*v*v,1.087f-.036f*v*v,u)+.186f*u*(1-u);
    return {x,v*lerp(.718f,.538f,u),z};
}

V3 rearScreen(float u,float v) {
    const float x=lerp(-1.112f+.272f*v*v,-.321f+.041f*v*v,u);
    const float z=lerp(.889f-.036f*v*v,1.101f-.04f*v*v,u)+.058f*u*(1-u);
    return {x,v*lerp(.692f,.538f,u),z};
}

V3 roof(float u,float v) {
    return lerp(rearScreen(1,v),screen(1,v),u)+Up*(.067f*u*(1-u));
}

V3 belt(float x) {
    return {x,section(x,{{quarter,.692f},{-.21f,.757f},{.428f,.766f},{pillar,.718f}}),
        section(x,{{quarter,.853f},{-.39f,.834f},{.34f,.765f},{.685f,.742f},{pillar,.751f}})};
}

V3 window(float x,float v) {
    V3 top;
    if(x<-.28f) top=rearScreen((x-quarter)/.56f,1);
    else if(x>.25f) top=screen((pillar-x)/.61f,1);
    else top=roof((x+.28f)/.53f,1);
    const auto low=belt(x);
    return lerp(low,top,v)+across*((top.z-low.z)*.28f*v*(1-v));
}

V3 deck(float x,float v) {
    const float h=section(x,{{tail,.841f},{-1.868f,.876f},{-1.555f,.881f},{-1.15f,.889f}});
    return station(x,v*.476f,h-.014f*v*v);
}

V3 inner(float x) {
    if(x<=-1.15f) return deck(x,1);
    if(x<quarter) return lerp(deck(-1.15f,1),rearScreen(0,1),(x+1.15f)/.31f);
    if(x<=pillar) return belt(x);
    if(x<hinge) return lerp(screen(0,1),bonnet(hinge,1),(x-pillar)/(hinge-pillar));
    return bonnet(x,1);
}

V3 wing(float x,float v) {
    const V3 a=inner(x);
    const float z=shoulder(x), y=lerp(a.y,breadth(x)-.008f,v);
    const float swell=smooth(.79f,1.36f,x)*smooth(nose,1.686f,x);
    const float peak=lerp(std::max(a.z,z),z,swell)+.047f*swell+.025f*smooth(-.5f,-1.4f,x);
    const float h=section(v,{{0,a.z},{.18f,lerp(a.z,peak,.15f)},{.58f,peak},
                               {.84f,lerp(peak,z,.23f)},{.96f,lerp(peak,z,.59f)},{1,z}});
    return station(x,y,h);
}

void frontLid(Geo g,Mat paint) {
    const auto top=[](float u,float v){return bonnet(lerp(hinge,latch,u),v);};
    const auto base=[&](float u,float v){return top(u,v)-Up*(.021f+.019f*u*(1-u));};
    skin(g,paint,20,10,top);
    skin(g,graphite,12,6,base,true);
    skin(g,seal,20,1,[&](float u,float v){return lerp(top(u,1),base(u,1),v);});
    for(float u:{0.f,1.f}) {
        skin(g,seal,10,1,[&](float t,float v){return lerp(top(u,t),base(u,t),v);},u>0);
        trace(g,seal,10,[&](float t){return top(u,t);});
    }
    trace(g,seal,20,[&](float u){return top(u,1);});
    trace(g,liner,10,[&](float u){return base(u,.72f-.42f*u);},.009f);
    // Narrow NACA-style relief at the base of the single wiper.
    const auto duct=[&](float u,float v){
        return top(.036f+.142f*u,v*(.358f-.294f*u))+Up*(.003f+.022f*(1-u)*(1-v*v));
    };
    skin(g,graphite,4,5,duct);
    skin(g,shadow,5,1,[&](float u,float v){return lerp(top(.036f,u*.358f),duct(0,u),v);});
}

void bulkhead(Geo g) {
    const auto bay=[](float u,float v,float t) {
        const auto p=bonnet(lerp(hinge,latch,u),v);
        return lerp(p,V3{1.26f+.738f*u,.245f*v,.287f},t);
    };
    skin(g,liner,8,3,[&](float u,float v){return bay(u,v,1);});
    skin(g,graphite,20,2,[&](float u,float v){return bay(u,1,v);},true);
    for(float end:{0.f,1.f}) {
        skin(g,graphite,10,2,[&](float u,float v){return bay(end,u,v);},end==0);
        trace(g,seal,10,[&](float t){return bay(end,t,.086f);},.009f);
    }
    for(int i=0;i<5;++i) {
        const float y=.03f+.044f*i;
        g.beam({1.29f,y,.288f},{1.93f,y,.288f},.017f,.012f,graphite);
    }
    g.beam({1.22f,.311f,.55f},{1.93f,.243f,.402f},.027f,.032f,alloy);
}

void arch(Geo g,Mat paint,bool front) {
    const float center=front?axle:-axle, cut=front?frontCut:rearCut;
    const float spring=front?.352f:.376f, depth=front?.433f:.577f;
    const auto xAt=[&](float u){return center-cut*std::cos(Pi*u);};
    const auto lip=[&](float u){return side(xAt(u),spring+(cut-.012f)*std::sin(Pi*u));};
    skin(g,paint,32,3,[&](float u,float v){
        const float x=xAt(u);
        return side(x,lerp(lip(u).z,shoulder(x),v));
    },true);
    const auto returnAt=[&](V3 p,float t){
        p.y=lerp(p.y,depth,t);
        if(front) p.z-=.087f*smooth(.682f,.433f,p.y)*smooth(spring,.703f,p.z);
        return p;
    };
    skin(g,paint,32,1,[&](float u,float v){return returnAt(lip(u),v*.044f);});
    skin(g,liner,32,front?5:1,[&](float u,float v){return returnAt(lip(u),lerp(.044f,1.f,v));});
    const V3 hub{center,depth,spring};
    for(int i=0;i<32;++i)
        g.tri(hub,returnAt(lip(i/32.f),1),returnAt(lip((i+1)/32.f),1),liner);
    g.quad({center-cut,depth,.126f},{center-cut,depth,spring},
           {center+cut,depth,spring},{center+cut,depth,.126f},liner);
    for(float sign:{-1.f,1.f}) {
        const float x=center+cut*sign;
        skin(g,liner,5,1,[&](float u,float v){
            return returnAt(side(x,lerp(sill(x),spring,u)),v);
        },sign>0);
    }
    skin(g,graphite,1,1,[&](float u,float v){return V3{lerp(center-cut,center+cut,u),depth*v,.126f};},true);
}

// Running across the two triangular scoops, the long blade stays at the original
// body width while the door skin turns sharply inwards at its leading edge.
V3 inlet(float u,float v) {
    const float x=lerp(lerp(-.788f,-.61f,v),lerp(.251f,.841f,v),u);
    const float top=.762f-.222f*u+.028f*u*(1-u);
    const float low=.516f-.271f*u-.059f*u*(1-u);
    V3 p=side(x,lerp(low,top,v));
    const float roll=section(v,{{0,0},{.12f,.71f},{.44f,1},{.79f,.86f},{1,0}});
    const float scoop=section(u,{{0,0},{.32f,.12f},{.77f,.67f},{.909f,1},{1,0}});
    // The occupied car's inner door trim extends to 822 mm off center.
    p.y-=std::max(0.f,p.y-.828f)*roll*scoop;
    return p;
}

void doors(Geo g,Mat paint) {
    const auto surround=[](int part,float u,float v){
        if(part==1) return inlet(u,v);
        const bool front=part==2;
        const V3 p=inlet(front?1.f:0.f,v);
        const float x=lerp(p.x,front?frontDoor:rearDoor,front?u:1-u);
        const float z=lerp(.331f,.577f,v);
        return side(x,lerp(p.z,z,front?u:1-u));
    };
    const auto skirt=[&](int part,float u,float v){
        const V3 p=surround(part,u,0);
        return side(p.x,lerp(sill(p.x),p.z,v));
    };
    const auto upper=[&](int part,float u,float v){
        const V3 p=surround(part,u,1);
        return side(p.x,lerp(p.z,shoulder(p.x),v));
    };
    for(int part=0;part<3;++part) {
        const int count=part==1?24:7;
        if(part!=1) skin(g,paint,count,8,[&](float u,float v){return surround(part,u,v);},true);
        const auto trim=[&](float u){return .061f/(surround(part,u,0).z-.126f);};
        skin(g,graphite,count,2,[&](float u,float v){return skirt(part,u,v*trim(u));},true);
        skin(g,paint,count,5,[&](float u,float v){return skirt(part,u,lerp(trim(u),1.f,v));},true);
        skin(g,paint,count,4,[&](float u,float v){return upper(part,u,v);},true);
        skin(g,graphite,count,1,[&](float u,float v){
            auto p=skirt(part,u,0);
            p.y*=v;
            return p;
        },true);
    }
    skin(g,paint,22,12,[](float u,float v){return inlet(.909f*u,v);},true);
    skin(g,shadow,4,12,[](float u,float v){return inlet(.909f+.091f*u,v);},true);
    for(int i=1;i<5;++i) {
        const float v=i/5.f;
        g.beam(inlet(.921f,v),inlet(.983f,v),.005f,.005f,graphite);
    }
    const auto blade=[](float u,float v){
        const float x=lerp(-.455f,.695f,u);
        const float z=lerp(.621f,.363f,u)+v*.024f;
        return side(x,z)+across*(.003f+.023f*smooth(0,.64f,u)*(1-v*v));
    };
    skin(g,paint,15,4,blade,true);
    for(float v:{0.f,1.f}) skin(g,v>0?paint:graphite,15,1,[&](float u,float t){
        return blade(u,v)-across*(t*(.005f+.074f*smooth(0,.82f,u)));
    },v>0);
    g.quad(blade(1,0),blade(1,1),blade(1,1)-across*.079f,blade(1,0)-across*.079f,graphite);

    // Butterfly door, including the seam across the raised intake strake.
    trace(g,seal,4,[&](float t){return skirt(1,1,t);});
    trace(g,seal,18,[&](float t){return inlet(1-.782f*t,t);});
    trace(g,seal,5,[&](float t){return upper(1,.218f,t);});
    trace(g,seal,6,[&](float t){return wing(-.294f,t);});
    trace(g,seal,3,[&](float t){return blade(.418f-.036f*t,t);});
    trace(g,seal,7,[&](float t){return upper(2,0,t);});
    trace(g,seal,5,[&](float t){return wing(.841f,t);});
    trace(g,seal,7,[&](float t){return surround(0,t,1);});
    trace(g,seal,3,[](float t){return side(lerp(rearDoor,-1.013f,t),lerp(.577f,.559f,t));});
    trace(g,seal,3,[](float t){return side(lerp(frontDoor,1.074f,t),lerp(.577f,.566f,t));});
    trace(g,seal,6,[&](float t){return surround(2,t,1);});
    trace(g,seal,9,[&](float t){return inlet(t,0);},.0019f);
    const V3 handle=wing(-.405f,.58f);
    g.ellipsoid(handle,{.042f,.019f,.008f},seal,12,5);
    g.ellipsoid(handle+Up*.005f,{.035f,.015f,.009f},alloy,10,4);
    const auto signal=side(.949f,.584f);
    g.tube(signal,signal+across*.006f,.023f,seal,12);
    g.ellipsoid(signal+across*.008f,{.018f,.007f,.018f},amber,12,4);
}

void flanks(Geo g,Mat paint) {
    for(bool front:{false,true}) {
        arch(g,paint,front);
        const float start=front?axle+frontCut:tail, end=front?nose:-axle-rearCut;
        skin(g,paint,13,8,[&](float u,float v){
            const float x=lerp(start,end,u);
            return side(x,lerp(sill(x),shoulder(x),v));
        },true);
        skin(g,graphite,13,1,[&](float u,float v){
            const float x=lerp(start,end,u);
            const auto p=side(x,sill(x));
            return station(x,p.y*v,p.z);
        },true);
    }
    doors(g,paint);
    const auto strip=[&](float a,float b,int count){
        skin(g,paint,count,10,[&](float u,float v){
            return wing(lerp(a,b,u),v);
        });
    };
    strip(tail,-axle-rearCut,9);
    strip(-axle-rearCut,-1.15f,25);
    strip(-1.15f,rearDoor,7);
    strip(rearDoor,quarter,4);
    strip(quarter,pillar,30);
    strip(pillar,frontDoor,5);
    strip(frontDoor,hinge,4);
    strip(hinge,axle+frontCut,16);
    strip(latch,nose,8);
    skin(g,paint,5,12,[](float u,float v){return lerp(screen(0,v),bonnet(hinge,v),u);});
    skin(g,paint,8,10,[](float u,float v){return bonnet(lerp(latch,nose,u),v);});
    skin(g,paint,14,9,[](float u,float v){return deck(lerp(tail,-1.15f,u),v);});
    skin(g,paint,6,12,[](float u,float v){return lerp(deck(-1.15f,v),rearScreen(0,v),u);});
}

void canopy(Geo g,Mat paint) {
    const auto wind=[&](float a,float b,float c,float d,Mat m,int n,int k){
        skin(g,m,n,k,[&](float u,float v){return screen(lerp(a,b,u),lerp(c,d,v));},true);
    };
    wind(.058f,.947f,0,.936f,pane,14,16);
    wind(0,.058f,0,.936f,graphite,2,16);
    wind(.947f,1,0,.936f,seal,2,16);
    wind(0,1,.936f,.953f,seal,16,1);
    wind(0,1,.953f,1,paint,16,3);
    skin(g,paint,12,14,roof);
    trace(g,seal,15,[](float v){return roof(1,v);});
    trace(g,seal,12,[](float u){return roof(lerp(.297f,1.f,u),.515f);});
    trace(g,seal,7,[](float v){return roof(.297f,lerp(.515f,1.f,v));});

    // The upper door hinge meets a swept black mullion. The winding window
    // occupies only the lower part of the larger fixed glass surround.
    const auto glazing=[&](float a,float b,float c,float d,Mat m,int count){
        skin(g,m,count,6,[&](float u,float v){
            const float t=lerp(c,d,v);
            const float x=lerp(a,b,u);
            return window(x+.173f*t*smooth(-.745f,-.33f,x)*smooth(.59f,-.25f,x),t);
        },true);
    };
    glazing(quarter,-.746f,0,1,paint,4);
    glazing(-.746f,-.723f,0,1,seal,2);
    glazing(-.326f,-.253f,0,1,seal,3);
    glazing(.752f,.78f,0,1,seal,2);
    glazing(.78f,pillar,0,1,paint,3);
    for(bool front:{false,true}) {
        const float a=front?-.253f:-.723f, b=front?.752f:-.326f;
        const int n=front?23:12;
        glazing(a,b,0,.059f,seal,n);
        glazing(a,b,.059f,.928f,pane,n);
        glazing(a,b,.928f,1,seal,n);
    }
    trace(g,graphite,8,[](float v){return window(-.294f+.173f*v,v);},.004f);
    trace(g,seal,20,[](float u){
        const auto p=bezier({-.219f,0,.06f},{-.192f,0,.567f},{-.162f,0,.58f},{-.113f,0,.581f},u);
        return window(p.x,p.z)+across*.003f;
    },.008f);
    trace(g,seal,20,[](float u){
        const float x=lerp(-.113f,.449f,u);
        const float z=.968f-.027f*u-.178f*std::pow(u,4.f);
        const auto base=window(x,0);
        return window(x,sat((z-base.z)/(window(x,1).z-base.z)))+across*.003f;
    },.008f);

    // Twin glazed engine inspection panels straddle the painted airbox.
    const auto back=[&](float a,float b,float c,float d,Mat m,int n,int k){
        skin(g,m,n,k,[&](float u,float v){return rearScreen(lerp(a,b,u),lerp(c,d,v));});
    };
    back(0,1,0,.324f,paint,14,6);
    back(0,1,.324f,.348f,seal,14,1);
    back(.051f,.906f,.348f,.906f,pane,12,10);
    back(0,.051f,.348f,.906f,seal,2,10);
    back(.906f,1,.348f,.906f,seal,2,10);
    back(0,1,.906f,.926f,seal,14,1);
    back(0,1,.926f,1,paint,14,3);
    for(int i=0;i<3;++i) {
        const float a=.112f+.294f*i;
        skin(g,shadow,5,2,[&](float u,float v){
            return rearScreen(a+.205f*u,.259f+.045f*v)+Up*.003f;
        });
    }
    const auto scoop=[](float u,float v){
        const auto base=roof(.884f*u,v*lerp(.324f,.276f,u));
        return base+Up*((1.14f-base.z)*smooth(0,.83f,u)*(1-v*v*v*v));
    };
    skin(g,paint,12,9,scoop);
    skin(g,shadow,9,2,[&](float u,float v){
        return lerp(roof(.884f,.276f*u),scoop(1,u),v);
    });
    trace(g,paint,9,[&](float v){return scoop(1,v);},.0038f);
    const auto cap=wing(-.891f,.27f);
    const V3 normal=unit(V3{-.21f,.34f,1});
    g.tube(cap-normal*.014f,cap+normal*.009f,.052f,seal,16);
    g.tube(cap+normal*.009f,cap+normal*.013f,.044f,graphite,16);
    g.tube(cap+normal*.013f,cap+normal*.016f,.012f,alloy,8);
}

void mirrors(Geo g,Mat paint) {
    const auto foot=wing(.944f,.625f);
    const V3 base{.923f,.936f,.839f};
    g.ellipsoid(foot,{.059f,.037f,.018f},seal,12,5);
    g.cone(foot,base,.033f,.021f,paint,10);
    g.cone(foot+Up*.009f,base-Up*.019f,.035f,.024f,graphite,10);
    const auto shell=[](float u,float v){
        const float a=Tau*v;
        const float extent=std::sqrt(std::max(0.f,1-u*u));
        const float y=extent*.086f*std::cos(a);
        const float z=extent*.062f*std::sin(a);
        return V3{.859f+.158f*u+.22f*y,.956f+y,.88f+z-.012f*u};
    };
    skin(g,paint,8,16,shell,true);
    const V3 center{.856f,.956f,.88f};
    for(int i=0;i<16;++i) {
        const V3 a=shell(0,i/16.f),b=shell(0,(i+1)/16.f);
        const V3 c=lerp(a-ahead*.004f,center,.104f),d=lerp(b-ahead*.004f,center,.104f);
        g.quad(b,a,c,d,seal);
        g.tri(center,d,c,glass(0x9fb5c2,.83f));
    }
}

void rearCover(Geo g,Mat paint) {
    const auto engine=[](float u,float v,float h){
        return rearScreen(u,v)-Up*h;
    };
    skin(g,graphite,9,6,[&](float u,float v){return engine(u,.328f+.601f*v,.093f);});
    for(float edge:{0.f,1.f}) {
        skin(g,seal,6,1,[&](float u,float v){
            return engine(edge,.327f+.61f*u,.099f*v);
        },edge==0);
        skin(g,seal,9,1,[&](float u,float v){
            return engine(u,.327f+.61f*edge,.099f*v);
        },edge>0);
    }
    for(int i=0;i<6;++i) {
        const float t=.136f+i*.123f;
        g.beam(engine(t,.376f,.055f),engine(t,.796f,.062f),.047f,.04f,steel(0x877044));
        g.tube(engine(t,.4f,.033f),engine(t,.69f,.043f),.014f,alloy,8);
    }
    g.beam(engine(.08f,.733f,.032f),engine(.91f,.733f,.032f),.068f,.032f,graphite);
    // Flush brake flap and the transverse cooling grille forward of it.
    for(float x:{-1.92f,-1.678f}) trace(g,seal,9,[&](float v){return deck(x,v);});
    trace(g,seal,9,[](float u){return deck(lerp(-1.92f,-1.15f,u),1);});
    skin(g,shadow,9,8,[](float u,float v){return deck(lerp(-1.639f,-1.339f,u),.478f*v)+Up*.003f;});
    for(int i=0;i<8;++i) {
        const float x=-1.624f+.037f*i;
        trace(g,graphite,3,[&](float v){return deck(x,.478f*v)+Up*.009f;},.006f);
    }
    for(float y:{.588f,.786f}) {
        skin(g,shadow,6,2,[&](float u,float v){return deck(-1.627f+.409f*u,y+.126f*v)+Up*.003f;});
        trace(g,alloy,6,[&](float u){return deck(-1.627f+.409f*u,y+.065f)+Up*.005f;},.002f);
    }
    const auto scoop=[](float u,float v) {
        return deck(-1.318f+.168f*u,.472f*v)+Up*(.036f*(1-u)*(1-v*v*v));
    };
    skin(g,paint,6,5,scoop);
    skin(g,shadow,5,1,[&](float u,float v){return lerp(deck(-1.318f,.472f*u),scoop(0,u),v);},true);
}

// Two projectors set down into the long, swept recess of each front wing.
void headlights(Geo g,Mat paint) {
    const auto inside=[](float u){return .218f+.134f*u;};
    const auto outside=[](float u){return .904f-.086f*u*u;};
    const auto light=[&](float u,float v) {
        const float x=lerp(axle+frontCut,latch,u);
        return wing(x,lerp(inside(u),outside(u),v));
    };
    // Use the same curved cut line on the painted wing and the recess.
    const auto arc=[](float edge,float t){
        const float corners=.056f*(smooth(.18f,0,t)+smooth(.82f,1,t));
        return lerp(.166f-.097f*t*(1-t)+corners,.91f-.059f*t-corners,edge);
    };
    for(float edge:{0.f,1.f}) {
        skin(g,paint,15,4,[&](float u,float v) {
            const float t=edge==0?lerp(0.f,inside(u),v):lerp(outside(u),1.f,v);
            return wing(lerp(axle+frontCut,latch,u),t);
        });
        skin(g,paint,4,10,[&](float u,float v){
            const float cut=arc(edge,v);
            return light(edge==0?u*cut:lerp(cut,1.f,u),v);
        });
    }
    const auto pocket=[&](float u,float v) {
        return light(lerp(arc(0,v),arc(1,v),u),v);
    };
    const auto bowl=[&](float u,float v){
        return pocket(.064f+.883f*u,.047f+.908f*v)-Up*lerp(.166f,.052f,u);
    };
    skin(g,graphite,10,7,bowl);
    for(float edge:{0.f,1.f}) {
        skin(g,glass(0x1a2027),12,3,[&](float u,float v){
            return lerp(pocket(u,edge),bowl(u,edge),v);
        },edge>0);
        skin(g,glass(0x151a23),10,3,[&](float u,float v){
            return lerp(pocket(edge,u),bowl(edge,u),v);
        },edge==0);
        trace(g,seal,12,[&](float u){return pocket(u,edge);},.004f);
        trace(g,seal,10,[&](float u){return pocket(edge,u);},.004f);
    }
    const auto lens=[&](V3 p,float r,Mat m){
        const V3 axis=unit(V3{1,.038f,.315f});
        g.cone(p-axis*.106f,p-axis*.01f,r*1.04f,r,graphite,16,false);
        g.cone(p-axis*.01f,p,r,r*.91f,polished,16,false);
        g.cone(p,p+axis*.01f,r*.91f,r*.69f,glass(0x586478),16);
        g.cone(p+axis*.01f,p+axis*.016f,r*.68f,r*.46f,m,16);
        g.torus(p,axis,r*.93f,.003f,alloy,16,4);
    };
    lens(head,.064f,lit(0xfff4da,4.6f));
    lens(head+V3{-.037f,.135f,.007f},.062f,lit(0xfff6dc,1.35f));

    const auto marker=[](float u,float v) {
        const float x=2.184f+.062f*u-.021f*v;
        return wing(x,lerp(.393f,.744f,v))+Up*.005f;
    };
    skin(g,seal,4,10,marker);
    for(bool clearEnd:{false,true}) {
        skin(g,clearEnd?alloy:amber,4,6,[&](float u,float v) {
            const float t=clearEnd?.716f+.241f*v:.048f+.656f*v;
            return marker(.152f+.704f*u,t)+Up*(.003f+.022f*u*(1-u));
        });
    }
}

V3 endTop(bool front,float y) {
    const float x=front?nose:tail;
    const auto a=inner(x);
    if(y<a.y) return front?bonnet(x,y/a.y):deck(x,y/a.y);
    return wing(x,(y-a.y)/(breadth(x)-.008f-a.y));
}

V3 bumper(bool front,float y,float z) {
    const float x=front?nose:tail;
    const float outer=smooth(.775f,breadth(x)-.008f,y);
    const float wy=lerp(y,side(x,z).y-(breadth(x)-.008f-y),outer);
    V3 p=station(x,wy,z);
    if(front) p.x-=(1-outer)*(.019f*smooth(.21f,.114f,z)+.007f*smooth(.31f,.349f,z));
    else p.x+=(1-outer)*(.034f*smooth(.478f,.21f,z)+.012f*smooth(.756f,.841f,z));
    return p;
}

V3 apron(float y,float z) {
    const float depth=smooth(.506f,.467f,y)*smooth(.382f,.354f,z);
    return bumper(false,y,z)+ahead*(.113f*depth);
}

// The center of the tail opens continuously across the grille. The two front
// intakes are separate, with a full-width upper lip joining the painted nose.
void fascia(Geo g,Mat paint,bool front) {
    const float x=front?nose:tail, z=front?.232f:.651f, r=front?.058f:.102f;
    const float lo=front?.284f:0.f, hi=front?.782f:.784f;
    const float limit=breadth(x)-.008f;
    const V3 inward=ahead*(front?-.102f:.078f);
    const auto height=[&](float y){
        const float d=sat(std::max(front?lo+r-y:0.f,y-hi+r)/r);
        return r*std::sqrt(1-d*d);
    };
    const auto opening=[&](float u,float v){
        const float y=lerp(lo,hi,.5f-.5f*std::cos(Pi*u));
        return bumper(front,y,z+(2*v-1)*height(y));
    };
    const auto mouth=[&](float u,float v,float t){
        const auto p=opening(u,v);
        return p+inward*t+Up*((z-p.z)*t*.198f);
    };
    for(bool upper:{false,true}) {
        const float edge=upper?1.f:0.f;
        const float start=front||upper?lo:hi-r;
        skin(g,paint,front||upper?32:10,upper?5:8,[&](float u,float v){
            const float y=lerp(start,hi,.5f-.5f*std::cos(Pi*u));
            const float h=height(y);
            if(upper) return lerp(bumper(front,y,z+h),endTop(front,y),v);
            return bumper(front,y,lerp(sill(x),z-h,v));
        },!front);
        skin(g,front?paint:graphite,32,2,[&](float u,float v){
            return mouth(u,edge,v*.217f);
        },front==upper);
        skin(g,liner,32,2,[&](float u,float v){
            return mouth(u,edge,lerp(.217f,1.f,v));
        },front==upper);
    }
    skin(g,shadow,32,2,[&](float u,float v){return mouth(u,v,1);},!front);
    for(bool outer:{false,true}) {
        if(!front&&!outer) continue;
        const float a=outer?hi:0.f, b=outer?limit:lo;
        skin(g,paint,10,8,[&](float u,float v){
            const float y=lerp(a,b,u);
            return bumper(front,y,lerp(sill(x),z,v));
        },!front);
        skin(g,paint,10,5,[&](float u,float v){
            const float y=lerp(a,b,u);
            return lerp(bumper(front,y,z),endTop(front,y),v);
        },!front);
    }
    if(front) {
        skin(g,graphite,22,1,[&](float u,float v){
            const float y=limit*u;
            const V3 lip=station(nose,side(nose,sill(nose)).y*u,sill(nose)-.008f);
            return lerp(lip,bumper(true,y,sill(nose)),v);
        });
        const auto divider=[&](float v){return mouth(.321f,v,.147f);};
        g.beam(divider(0),divider(1),.035f,.026f,paint);
        for(int i=0;i<6;++i) {
            const float u=.361f+.08f*i;
            g.beam(mouth(u,0,.84f),mouth(u,1,.84f),.007f,.007f,graphite);
        }
        trace(g,seal,16,[](float t){return endTop(true,.844f*t);});
        trace(g,shadow,9,[](float t){return bumper(true,.417f+.296f*t,.143f)+ahead*.012f;},.009f);
        trace(g,seal,8,[](float t){
            const float q=lerp(1.712f,nose,t);
            return side(q,lerp(.425f,.301f,t));
        });
    }
}

void lowerTail(Geo g,Mat paint) {
    // The upper edge of the exhaust recess rolls back under the twin slot rows.
    for(int i=0;i<3;++i) {
        constexpr float cuts[]={0,.467f,.506f,.682f};
        const auto span=[&](Mat m,float a,float b,int n){
            skin(g,m,i==1?4:10,n,[&](float u,float v){
                return apron(lerp(cuts[i],cuts[i+1],u),lerp(a,b,v));
            },true);
        };
        span(i==0?shadow:i==1?graphite:paint,.21f,.354f,5);
        span(i==0?graphite:paint,.354f,.382f,3);
        span(paint,.382f,.549f,6);
    }
    for(float z:{.431f,.492f}) {
        for(float start:{.037f,.436f}) {
            const auto slot=[&](float u,float v) {
                const float y=start+.321f*u;
                const float h=.018f*std::sqrt(1-std::pow(sat((std::abs(u-.5f)-.443f)/.057f),2.f));
                return apron(y,z+(v*2-1)*h)-ahead*.008f;
            };
            skin(g,shadow,18,2,slot,true);
            trace(g,graphite,12,[&](float u){return slot(u,1);},.003f);
            trace(g,alloy,12,[&](float u){return slot(u,0);},.002f);
        }
    }
    for(float y:{.124f,.225f}) {
        const V3 tip{-1.947f,y,.29f};
        g.tube(tip+ahead*.152f,tip,.041f,steel(0x67615c,.31f),16,false);
        g.tube(tip+ahead*.042f,tip+ahead*.002f,.036f,shadow,16);
        g.torus(tip,ahead,.0385f,.0027f,alloy,16,4);
    }
    const auto ramp=[](float u,float v) {
        return V3{lerp(-1.932f,-1.458f,u),v*lerp(.491f,.456f,u),.109f+.094f*(1-u)*(1-u)+.006f*v*v};
    };
    skin(g,graphite,7,6,ramp,true);
    skin(g,liner,6,1,[&](float u,float v){return lerp(ramp(0,u),apron(.491f*u,.214f),v);},true);
    for(float t:{.622f,1.f}) {
        const auto fin=[&](float u,float v){
            return ramp(u,t)-Up*(.086f*v*(1-u));
        };
        skin(g,graphite,6,1,fin);
        skin(g,liner,6,1,fin,true);
        trace(g,graphite,5,[&](float u){return fin(u,1);},.004f);
    }
}

void tailLights(Geo g) {
    // Black grille bars, short vertical stays and two circular lamp buckets.
    for(int i=-3;i<=3;++i) {
        const float z=.651f+i*.025f;
        g.beam({-1.923f,0,z},{-1.917f,.471f,z},.011f,.006f,graphite);
    }
    for(float y:{.213f,.412f})
        g.beam({-1.913f,y,.56f},{-1.913f,y,.742f},.009f,.008f,graphite);
    for(float y:{.525f,.69f}) {
        const V3 p{y<.6f?-1.932f:-1.919f,y,.651f};
        g.cone(p+ahead*.077f,p+ahead*.008f,.085f,.077f,seal,20);
        g.torus(p+ahead*.005f,ahead,.073f,.005f,graphite,20,5);
        g.tube(p+ahead*.011f,p,.068f,y<.6f?ruby:amber,20);
        if(y>.6f) {
            g.cone(p,p-ahead*.009f,.062f,.04f,Mat{0xf6700b,.24f,.29f,.32f},20);
            g.torus(p-ahead*.008f,ahead,.041f,.002f,amber,16,4);
        }
    }
    trace(g,seal,12,[](float u){return wing(lerp(tail,-1.15f,u),.076f);});
    trace(g,seal,8,[](float u){
        const float x=lerp(tail,-1.666f,u);
        return side(x,lerp(.779f,.6155f,u));
    });
}

} // namespace

void mclarenF1(Geo g,const Spec& s,Mesh* hood) {
    const Mat paint=lacquer(s.color);
    Mesh body,panel;
    Geo half{body};
    flanks(half,paint);
    canopy(half,paint);
    rearCover(half,paint);
    mirrors(half,paint);
    headlights(half,paint);
    fascia(half,paint,true);
    fascia(half,paint,false);
    lowerTail(half,paint);
    tailLights(half);
    if(hood) bulkhead(half);
    frontLid({panel},paint);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,panel);
    g.box({-1.93f,0,.651f},{.031f,.349f,.133f},graphite);
    trace(g,seal,18,[](float u){
        const float v=lerp(-.841f,.674f,u);
        V3 p=screen(.088f-.034f*u,std::abs(v));
        p.y=std::copysign(p.y,v);
        return p+Up*.006f;
    },.006f);
    g.beam(screen(.029f,.44f)+Up*.007f,screen(.071f,.091f)+Up*.014f,.016f,.01f,graphite);
}

void mclarenF1Lamps(Geo g,Mat brake,bool reversing) {
    for(float sign:{-1.f,1.f}) {
        const V3 p{-1.932f,sign*.525f,.651f};
        g.cone(p,p-ahead*.009f,.062f,.043f,brake,20);
        g.torus(p-ahead*.009f,ahead,.042f,.002f,ruby,16,4);
        for(float z:{.431f,.492f}) {
            const Mat m=z>.46f&&sign>0?(reversing?lit(0xfff6e9,6):alloy):ruby;
            skin(g,m,6,2,[&](float u,float v){
                const float y=.654f+.099f*u;
                V3 a=apron(y,z+(v-.5f)*(.031f-.014f*smooth(.83f,1,u)))-ahead*.012f;
                a.y*=sign;
                return a;
            },sign>0);
        }
    }
}

} // namespace night
